/* SPDX-License-Identifier: GPL-3.0-only */
/* firmware/src/mirror.c: the screen-mirroring streamer against a reference viewer (the
 * decoder below, as web/mirror parses: DATA chunks unpacked on their own, records
 * reassembled, desync until a chunk starts with 0xA7). The UI is simulated as its three
 * regions blitted whole on a repair redraw, from a test screen. Checked: nothing sent
 * without a viewer; HELLO/BYE/timeout; the first chunk after HELLO/RESYNC/palette-full
 * starts with 0xA7; RLE round-trip incl. run/literal edges and clipping; palette add,
 * exactly 256, and overflow restart; chunking (<=77 stream bytes, two USB bulk packets), seq wrap, the 1 ms
 * attempt rate, a refused send keeping its seq and retrying next tick at
 * full chunk size (0.2.27: no pace collapse -- a host whose bulk transfers
 * take 2-8 ms still gets its full drain rate, PLAY load sustained); drop+repair convergence of a
 * literal-heavy full frame (and of a screen that changes mid-convergence) to the exact
 * screen, by 60x2 segment diff; a 257th colour approximated from the palette, not a
 * restart; and a RESYNC storm held to one restart per 500 ms. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define MIR_NAME "CAMEL GROOVE TEST"
#define MIR_STATS 1
#include "../../firmware/src/mirror.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

/* ---------------------------------------------------------- the viewer --- */
static uint16_t vfb[240 * 240], vpal[256];
static uint8_t vset[256];
static uint32_t v_chunks, v_bytes, v_gaps, v_err, v_hellos, v_a7_chunks, v_max_seq;
static int v_sync, v_seq_init, v_expect_a7, v_a7_ok, v_saw_wrap;
static uint32_t v_seq_expect, v_state, v_x, v_y, v_w, v_h, v_pos, v_left, v_idx, v_lo;
static uint8_t last_hello[64];
static uint32_t last_hello_n, wire_bytes, wire_frames;
static int wire_refuse;
static uint32_t now_ms = 1000;
static int wire_slow;                 /* a slow host: refuse 2 of 3 DATA chunks */
static uint32_t wire_slow_n;
static int wire_pkt;                  /* a queued-USB host model (0.2.27) */
static uint32_t wire_pkt_ms = 1;      /* ms per 64-byte bulk packet drained */
static uint32_t wire_lat_ms;          /* transfer completion latency before draining */
static uint32_t wire_q_pkts;          /* USB-MIDI packets queued on the device */
static uint32_t wire_q_ready;         /* when the head of the queue starts draining */
static uint32_t wire_q_last;          /* last drain accounting time */
static char last_stats[96];           /* the cmd 17 reply, captured */

static void v_plot(uint32_t idx)
{
    if (!vset[idx])
        v_err++;                              /* an index used before its 0xA6 */
    if (v_pos < v_w * v_h)
        vfb[(v_y + v_pos / v_w) * 240u + v_x + v_pos % v_w] = vpal[idx];
    v_pos++;
}
static void v_feed(uint8_t b)
{
    switch (v_state) {
    case 0:
        if (b == 0xA7u) {
            memset(vpal, 0, sizeof vpal);
            memset(vset, 0, sizeof vset);
        } else if (b == 0xA6u)
            v_state = 1;
        else if (b == 0xA5u)
            v_state = 4;
        else
            v_err++;
        break;
    case 1: v_idx = b; v_state = 2; break;
    case 2: v_lo = b; v_state = 3; break;
    case 3:
        vpal[v_idx] = (uint16_t)(v_lo | (uint32_t)b << 8);
        vset[v_idx] = 1;
        v_state = 0;
        break;
    case 4: v_x = b; v_state = 5; break;
    case 5: v_y = b; v_state = 6; break;
    case 6: v_w = b + 1u; v_state = 7; break;
    case 7:
        v_h = b + 1u;
        v_pos = 0;
        if (v_x + v_w > 240u || v_y + v_h > 240u)
            v_err++;
        v_state = 8;
        break;
    case 8:
        v_left = b < 128u ? b + 1u : b - 127u;
        v_state = b < 128u ? 9 : 10;
        break;
    case 9:
        v_plot(b);
        if (--v_left == 0)
            v_state = v_pos == v_w * v_h ? 0 : 8;
        else if (v_pos >= v_w * v_h) {
            v_err++;
            v_state = 0;
        }
        break;
    default:
        while (v_left--)
            v_plot(b);
        if (v_pos > v_w * v_h)
            v_err++;
        v_state = v_pos >= v_w * v_h ? 0 : 8;
        break;
    }
}

static int mir_wire_send(const uint8_t *p, uint32_t n)
{
    uint8_t raw[192];  /* 112 + a swallowed 0xA7 run (mirror.c) */
    uint32_t i, m = 0, acc = 0, nb = 0;
    if (wire_refuse)
        return -1;
    if (wire_slow && n > 5u && p[4] == MIR_DATA_CMD && (++wire_slow_n % 3u))
        return -1;
    if (wire_pkt && n > 5u && p[4] == MIR_DATA_CMD) {
        /* the device queue holds USB-MIDI packets; the host drains one
         * 64-byte bulk packet (16 packets) every wire_pkt_ms, starting
         * wire_lat_ms after the queue was empty. mir_wire_send refuses
         * when more than 64 packets are already queued (x0x.c). */
        uint32_t pkts = (n + 2u) / 3u;
        if (wire_q_pkts && now_ms > wire_q_ready) {
            uint32_t drained = (now_ms - wire_q_last) * 16u / wire_pkt_ms;
            if (drained > wire_q_pkts)
                drained = wire_q_pkts;
            wire_q_pkts -= drained;
            wire_q_last = now_ms;
        }
        if (wire_q_pkts > 64u)
            return -1;
        if (!wire_q_pkts) {
            wire_q_ready = now_ms + wire_lat_ms;
            wire_q_last = wire_q_ready;
        }
        wire_q_pkts += pkts;
    }
    wire_bytes += n;
    wire_frames++;
    if (n < 6u || p[0] != 0xF0 || p[1] != 0x7D || p[2] != 0x4D || p[3] != 0x52 || p[n - 1] != 0xF7) {
        v_err++;
        return 0;
    }
    for (i = 1; i + 1u < n; i++)
        if (p[i] >= 0x80u)
            v_err++;                          /* SysEx body bytes are 7-bit */
    if (p[4] == MIR_HELLO) {
        v_hellos++;
        memcpy(last_hello, p, n < sizeof last_hello ? n : sizeof last_hello);
        last_hello_n = n;
        return 0;
    }
    if (p[4] == MIR_STATS_REPLY) {
        uint32_t k = n - 6u < sizeof last_stats - 1u ? n - 6u : sizeof last_stats - 1u;
        memcpy(last_stats, p + 5, k);
        last_stats[k] = 0;
        return 0;
    }
    if (p[4] != MIR_DATA_CMD || n < 8u || p[5] > 127u) {
        v_err++;
        return 0;
    }
    for (i = 6; i + 1u < n; i++) {            /* unpack7, this chunk on its own */
        acc |= (uint32_t)(p[i] & 0x7Fu) << nb;
        nb += 7u;
        if (nb >= 8u) {
            if (m < sizeof raw)
                raw[m] = (uint8_t)acc;
            m++;
            acc >>= 8;
            nb -= 8u;
        }
    }
    if (m > 77u + 48u)                /* 77, plus a swallowed 0xA7 run (mirror.c) */
        v_err++;
    v_chunks++;
    v_bytes += m;
    if (m && raw[0] == 0xA7u)
        v_a7_chunks++;
    if (v_expect_a7) {
        v_a7_ok = m > 0 && raw[0] == 0xA7u;
        v_expect_a7 = 0;
    }
    if (v_seq_init && p[5] != v_seq_expect) {
        v_gaps++;
        v_sync = 0;
    }
    if (v_seq_init && v_seq_expect == 0 && p[5] == 0 && v_max_seq == 127u)
        v_saw_wrap = 1;
    if (p[5] > v_max_seq)
        v_max_seq = p[5];
    v_seq_init = 1;
    v_seq_expect = (p[5] + 1u) & 127u;
    if (m && raw[0] == 0xA7u) {               /* a restart chunk: reset, in sync or not */
        v_sync = 1;
        v_state = 0;
    } else if (!v_sync)
        return 0;                             /* desync: ignored until 0xA7 starts a chunk */
    for (i = 0; i < m && i < sizeof raw; i++)
        v_feed(raw[i]);
    return 0;
}

/* ------------------------------------------------------------ the device --- */
static uint16_t screen[240 * 240];            /* byte-swapped, as the canvas holds it */

static int redraw_req, redraw_count;
static void mir_redraw(void)
{
    redraw_req = 1;
    redraw_count++;
}
static uint16_t swap16(uint16_t c) { return (uint16_t)((c >> 8) | (c << 8)); }
static void set_px(uint32_t x, uint32_t y, uint16_t c) { screen[y * 240u + x] = swap16(c); }
static void regions(void)                     /* ui_frame's three blits, whole */
{
    mir_blit(0, 0, 240, 20, screen, 240);
    mir_blit(0, 20, 240, 138, screen + 20u * 240u, 240);
    mir_blit(0, 158, 240, 82, screen + 158u * 240u, 240);
}
static void send_cmd(uint8_t cmd)
{
    uint8_t f[5] = {MIR_H0, MIR_H1, MIR_H2, cmd, MIR_VER};
    mir_frame(f, cmd == MIR_HELLO ? 5u : 4u, now_ms);
}
static void viewer_reset(void)                /* a fresh viewer page */
{
    memset(vfb, 0, sizeof vfb);
    memset(vpal, 0, sizeof vpal);
    memset(vset, 0, sizeof vset);
    v_chunks = v_bytes = v_gaps = v_err = v_hellos = v_a7_chunks = v_max_seq = 0;
    v_sync = v_seq_init = v_saw_wrap = 0;
    v_state = 0;
    v_expect_a7 = 1;
    v_a7_ok = 0;
}
/* run the main loop 1 ms at a time (HELLO every 2 s, repair redraws serviced) until the
 * viewer holds the whole screen and the ring is empty; ms taken, or -1 */
static int drive(int max_ms, int hello)
{
    int i;
    for (i = 0; i < max_ms; i++) {
        now_ms++;
        if (hello && now_ms % 2000u == 0)
            send_cmd(MIR_HELLO);
        mir_tick(now_ms);
        if (redraw_req) {
            redraw_req = 0;
            regions();
        }
        if (!mir.dirty[0] && !mir.dirty[1] && !mir.used && !mir.armed && !redraw_req &&
            v_state == 0)
            return i;
    }
    return -1;
}
static int screen_matches(const char *what)
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++)
        if (vfb[i] != swap16(screen[i])) {
            printf("FAIL %s: pixel %u,%u viewer %04X screen %04X\n", what, i % 240u, i / 240u,
                   vfb[i], swap16(screen[i]));
            fails++;
            return 0;
        }
    if (v_err || v_gaps) {
        printf("FAIL %s: viewer errors %u gaps %u\n", what, v_err, v_gaps);
        fails++;
        return 0;
    }
    return 1;
}
static uint16_t pal_color(uint32_t i)         /* distinct RGB565 colours */
{
    return (uint16_t)(((i & 31u) << 11) | ((i & 63u) << 5) | ((i * 7u) & 31u) | (i << 1));
}
static void pattern_blocks(uint32_t ncolors)  /* blocks and runs, ncolors colours */
{
    uint32_t x, y;
    for (y = 0; y < 240u; y++)
        for (x = 0; x < 240u; x++)
            set_px(x, y, pal_color((x / 8u + y / 8u * 3u) % ncolors));
}
static void pattern_checker(void)             /* literal-heavy: two colours alternating */
{
    uint32_t x, y;
    for (y = 0; y < 240u; y++)
        for (x = 0; x < 240u; x++)
            set_px(x, y, (x + y) & 1u ? 0xFFFFu : 0x001Fu);
}

int main(void)
{
    static const uint8_t HELLO_WANT[] = {0xF0, 0x7D, 0x4D, 0x52, 1, 1,
                                         'C', 'A', 'M', 'E', 'L', ' ', 'G', 'R', 'O', 'O', 'V',
                                         'E', ' ', 'T', 'E', 'S', 'T', 0xF7};
    uint32_t x, y, before, chunks_before;
    int took, i;

    printf("mirror RAM: state %zu + ring %zu + palette %zu + mru %zu+%zu+1 + segment"
           " hashes %zu+%zu = %zu B\n",
           sizeof mir, sizeof mir_ring, sizeof mir_pal, sizeof mir_mru_col, sizeof mir_mru_idx,
           sizeof mir_seg_hash, sizeof mir_seg_valid,
           sizeof mir + sizeof mir_ring + sizeof mir_pal + sizeof mir_mru_col +
               sizeof mir_mru_idx + 1 + sizeof mir_seg_hash + sizeof mir_seg_valid);

    /* no viewer: not a byte, whatever is drawn */
    pattern_blocks(64);
    regions();
    mir_fill(0, 0, 240, 240, 0x1234u);
    for (i = 0; i < 100; i++)
        mir_tick(++now_ms);
    CHECK(wire_bytes == 0, "bytes sent with no viewer: %u", wire_bytes);
    CHECK(mir_frame((const uint8_t *)"\x7D\x53\x52\x01\x01", 5, now_ms) == 0,
          "announce frame taken as mirror");
    CHECK(mir_frame((const uint8_t *)"\x7D\x4D\x52\x63", 4, now_ms) == 1 && wire_bytes == 0,
          "unknown mirror cmd answered");

    /* HELLO: the reply, then a full frame from a 0xA7 chunk */
    viewer_reset();
    send_cmd(MIR_HELLO);
    CHECK(last_hello_n == sizeof HELLO_WANT && !memcmp(last_hello, HELLO_WANT, sizeof HELLO_WANT),
          "HELLO reply format");
    took = drive(10000, 1);
    CHECK(took >= 0, "initial frame did not converge");
    CHECK(v_a7_ok, "first DATA chunk after HELLO does not start with 0xA7");
    screen_matches("initial frame");
    printf("initial frame: %d ms, %u chunks, %u stream bytes, %d repair redraws\n", took,
           v_chunks, v_bytes, redraw_count);

    /* a repeated HELLO while on: a reply, no restart, no redraw, no DATA */
    before = wire_frames;
    chunks_before = v_chunks;
    i = redraw_count;
    send_cmd(MIR_HELLO);
    CHECK(wire_frames == before + 1 && v_hellos >= 2, "repeated HELLO not answered");
    drive(50, 0);
    CHECK(v_chunks == chunks_before && redraw_count == i,
          "repeated HELLO restarted the stream");

    /* incremental: a small rect, a fill, RLE edges, clipping, the corner pixel */
    for (y = 30; y < 46u; y++)
        for (x = 40; x < 88u; x++)
            set_px(x, y, pal_color(100u + (x + y) % 20u));
    mir_blit(40, 30, 48, 16, screen + 30u * 240u + 40u, 240);
    for (y = 100; y < 130u; y++)
        for (x = 10; x < 70u; x++)
            set_px(x, y, 0xF800u);
    mir_fill(10, 100, 60, 30, 0xF800u);
    {   /* runs of 128/129, alternating, 3/2/1: one 240x4 rect */
        static uint16_t tmp[240 * 4];
        for (x = 0; x < 240u; x++) {
            tmp[x] = swap16(x < 128u ? 0x1111u : 0x2222u);
            tmp[240u + x] = swap16(x < 129u ? 0x3333u : 0x4444u);
            tmp[480u + x] = swap16(x & 1u ? 0x5555u : 0x6666u);
            tmp[720u + x] = swap16(x % 6u < 3u ? 0x7777u : x % 6u < 5u ? 0x1234u : 0x5678u);
        }
        for (y = 0; y < 4u; y++)
            for (x = 0; x < 240u; x++)
                screen[(200u + y) * 240u + x] = tmp[y * 240u + x];
        mir_blit(0, 200, 240, 4, tmp, 240);
    }
    {   /* clipped at the right and bottom edges (stride wider than the clip) */
        static uint16_t tmp[20 * 8];
        for (i = 0; i < 20 * 8; i++)
            tmp[i] = swap16(pal_color(150u + (uint32_t)i % 10u));
        for (y = 0; y < 4u; y++)
            for (x = 0; x < 10u; x++)
                screen[(236u + y) * 240u + 230u + x] = tmp[y * 20u + x];
        mir_blit(230, 236, 20, 8, tmp, 20);
    }
    set_px(239, 239, 0xFFFFu);
    mir_blit(239, 239, 1, 1, screen + 239u * 240u + 239u, 240);
    CHECK(drive(5000, 1) >= 0, "incremental updates did not drain");
    screen_matches("incremental");

    /* RESYNC with data still queued: flushed, next chunk starts with 0xA7, full frame */
    pattern_blocks(40);
    regions();                                /* queued, not yet sent */
    now_ms += 600;                            /* the viewer's RESYNC retry, past the guard */
    v_sync = 0;                               /* the viewer lost it */
    v_expect_a7 = 1;
    v_a7_ok = 0;
    send_cmd(MIR_RESYNC);
    CHECK(drive(10000, 1) >= 0, "resync frame did not converge");
    CHECK(v_a7_ok, "first DATA chunk after RESYNC does not start with 0xA7");
    screen_matches("resync");

    /* attempt rate and a refused send: 1 chunk / ms, the seq not spent on a
     * refusal, and the retry next tick is still a full-size chunk (0.2.27:
     * no pace collapse) */
    pattern_checker();
    mir_blit(0, 20, 240, 138, screen + 20u * 240u, 240);   /* fill the ring */
    now_ms += 10;
    chunks_before = v_chunks;
    before = v_bytes;
    mir_tick(now_ms);
    CHECK(v_chunks == chunks_before + 1, "no chunk at the attempt rate");
    CHECK(v_bytes - before == 77u, "chunk not full size (%u B)", v_bytes - before);
    mir_tick(now_ms);                         /* same millisecond: no second chunk */
    CHECK(v_chunks == chunks_before + 1, "two chunks in one ms");
    wire_refuse = 1;
    mir_tick(now_ms + 1u);
    CHECK(v_chunks == chunks_before + 1, "refused chunk captured");
    wire_refuse = 0;
    before = v_bytes;
    mir_tick(now_ms + 2u);                    /* retried at once, full size */
    CHECK(v_chunks == chunks_before + 2, "no retry after a refusal");
    CHECK(v_bytes - before == 77u, "retry chunk shrank (%u B)", v_bytes - before);
    now_ms += 2u;
    before = v_a7_chunks;
    CHECK(drive(20000, 1) >= 0, "checkerboard frame did not converge");
    CHECK(v_a7_chunks == before, "a normal chunk started with 0xA7");
    screen_matches("checkerboard");
    CHECK(v_saw_wrap, "seq never wrapped 127 -> 0");
    printf("checkerboard: %u chunks total, %u stream bytes\n", v_chunks, v_bytes);

    /* the screen changes mid-convergence: repaired bands must not stay stale */
    pattern_checker();
    v_sync = 0;
    v_expect_a7 = 1;
    send_cmd(MIR_RESYNC);
    drive(300, 1);                            /* part-way: some bands repaired, some dirty */
    pattern_blocks(90);                       /* the screen changes everywhere */
    regions();                                /* as the UI's next frame would draw it */
    CHECK(drive(20000, 1) >= 0, "mid-convergence change did not converge");
    CHECK(v_a7_ok, "resync chunk did not start with 0xA7 (mid-convergence)");
    screen_matches("mid-convergence change");

    /* exactly 256 colours, then one more: approximated, never a restart */
    for (y = 0; y < 240u; y++)
        for (x = 0; x < 240u; x++)
            set_px(x, y, (uint16_t)(((y * 240u + x) * 256u / 57600u) * 257u));
    v_sync = 0;
    v_expect_a7 = 1;
    send_cmd(MIR_RESYNC);
    CHECK(drive(20000, 1) >= 0, "256-colour frame did not converge");
    screen_matches("256 colours");
    CHECK(mir.pal_n == 256u, "palette holds %u, want 256", mir.pal_n);
    before = v_a7_chunks;
    for (y = 0; y < 4u; y++)
        for (x = 0; x < 4u; x++)
            set_px(x, y, 0x0001u);
    mir_fill(0, 0, 4, 4, 0x0001u);            /* the 257th colour: nearest entry (black) */
    CHECK(!mir.halt, "palette overflow halted encoding");
    CHECK(drive(20000, 1) >= 0, "palette-approx update did not drain");
    CHECK(v_a7_chunks == before, "palette overflow restarted the stream");
    CHECK(vfb[0] == 0, "257th colour approximated to %04X, want nearest (0000)", vfb[0]);
    /* a RESYNC storm: three in a row restart once (the viewer's retry is ~600 ms out) */
    pattern_blocks(50);
    v_sync = 0;
    v_expect_a7 = 1;
    v_a7_ok = 0;
    now_ms += 600;                            /* past the 500 ms guard from the last restart */
    before = mir_stats.restarts;
    send_cmd(MIR_RESYNC);
    send_cmd(MIR_RESYNC);
    send_cmd(MIR_RESYNC);
    CHECK(mir_stats.restarts == before + 1, "RESYNC storm restarted %u times",
          mir_stats.restarts - before);
    CHECK(drive(20000, 1) >= 0, "resync after palette approx did not converge");
    CHECK(v_a7_ok, "resync chunk did not start with 0xA7 (palette approx)");
    screen_matches("palette approx resync");

    /* BYE: silence, whatever is drawn */
    send_cmd(MIR_BYE);
    before = wire_bytes;
    regions();
    mir_fill(0, 0, 240, 240, 0xFFFFu);
    for (i = 0; i < 200; i++)
        mir_tick(++now_ms);
    CHECK(wire_bytes == before && !mir.on, "bytes after BYE");

    /* timeout: 5 s without HELLO, then silence; a new HELLO starts over at seq 0 */
    viewer_reset();
    pattern_blocks(30);
    send_cmd(MIR_HELLO);
    CHECK(drive(10000, 1) >= 0, "frame after BYE did not converge");
    screen_matches("after BYE");
    for (i = 0; i < 6000; i++)                /* no HELLO: gone after 5 s */
        mir_tick(++now_ms);
    CHECK(!mir.on, "viewer not timed out");
    before = wire_bytes;
    regions();
    for (i = 0; i < 100; i++)
        mir_tick(++now_ms);
    CHECK(wire_bytes == before, "bytes after timeout");
    viewer_reset();
    send_cmd(MIR_HELLO);
    CHECK(drive(10000, 1) >= 0, "frame after timeout did not converge");
    CHECK(v_a7_ok, "first chunk after timeout+HELLO does not start with 0xA7");
    screen_matches("after timeout");

    /* a slow host (real hardware, 0.2.12): most chunks refused at first.
     * The pace backs off, chunks shrink, and the screen still converges
     * exactly, seq intact, with no stale queue building up. */
    wire_slow = 1;
    wire_slow_n = 0;
    pattern_blocks(48);
    regions();
    before = mir_stats.refusals;
    took = drive(60000, 1);
    wire_slow = 0;
    CHECK(took >= 0, "slow-host frame did not converge");
    CHECK(mir_stats.refusals > before, "slow host never refused a chunk");
    screen_matches("slow host");
    printf("slow host: %d ms, %u refusals\n", took, mir_stats.refusals - before);

    /* Queued-USB hosts (the real PLAY freeze, 0.2.27): bulk packets drain
     * every 1/2/4 ms with 0/4/8 ms completion latency. The old pace
     * collapsed to ~7 KB/s on anything slower than ~2 ms a chunk; now the
     * frame converges at the host's own drain rate, refusals harmless. */
    {
        static const struct { uint32_t pkt_ms, lat_ms; int bound_ms; } hosts[4] = {
            { 1, 0, 3000 }, { 2, 4, 6000 }, { 4, 4, 12000 }, { 2, 8, 8000 }
        };
        uint32_t hi;
        for (hi = 0; hi < 4u; hi++) {
            wire_pkt = 1;
            wire_pkt_ms = hosts[hi].pkt_ms;
            wire_lat_ms = hosts[hi].lat_ms;
            wire_q_pkts = 0;
            pattern_blocks(64);
            regions();
            before = mir_stats.refusals;
            took = drive(60000, 1);
            wire_pkt = 0;
            CHECK(took >= 0 && took < hosts[hi].bound_ms,
                  "host pkt %u ms lat %u ms: frame took %d ms",
                  hosts[hi].pkt_ms, hosts[hi].lat_ms, took);
            screen_matches("queued host");
            printf("queued host (pkt %u ms, lat %u ms): %d ms, %u refusals\n",
                   hosts[hi].pkt_ms, hosts[hi].lat_ms, took,
                   mir_stats.refusals - before);
        }
    }

    /* Sustained PLAY-like load on a 2 ms/packet, 4 ms-latency host (the
     * 0.2.26 freeze conditions): a playhead column + header every 120 ms,
     * a meter strip every 16 ms, for 10 s. The viewer must stay close
     * (stale pixels bounded) and converge exactly when playback stops --
     * throughput must not collapse below the load. */
    {
        uint32_t t, stale = 0, sent0;
        wire_pkt = 1;
        wire_pkt_ms = 2;
        wire_lat_ms = 4;
        wire_q_pkts = 0;
        pattern_blocks(48);
        regions();
        CHECK(drive(20000, 1) >= 0, "pre-load frame did not converge");
        sent0 = v_bytes;
        mir_set_playing(1);
        for (t = 0; t < 10000u; t++) {
            now_ms++;
            if (now_ms % 2000u == 0)
                send_cmd(MIR_HELLO);
            if (t % 120u == 0) {              /* playhead step: old+new columns */
                uint32_t c = (t / 120u) % 16u, yy;
                for (yy = 20u; yy < 158u; yy++) {
                    set_px(c * 15u, yy, 0xFFFFu);
                    set_px(((c + 15u) % 16u) * 15u, yy, pal_color((c * 15u / 8u + yy / 8u * 3u) % 48u));
                }
                mir_blit(c * 15u, 20, 2, 138, screen + 20u * 240u + c * 15u, 240);
                mir_blit(((c + 15u) % 16u) * 15u, 20, 2, 138,
                         screen + 20u * 240u + ((c + 15u) % 16u) * 15u, 240);
            }
            if (t % 16u == 0) {               /* meters: a strip that changes */
                uint32_t xx, lvl = (t / 16u * 37u) % 200u;
                for (xx = 0; xx < 240u; xx++)
                    set_px(xx, 150, xx < lvl ? 0x07E0u : 0x2104u);
                mir_blit(0, 148, 240, 6, screen + 148u * 240u, 240);
            }
            mir_tick(now_ms);
            if (redraw_req) {
                redraw_req = 0;
                regions();
            }
        }
        for (i = 0; i < 240 * 240; i++)
            if (vfb[i] != swap16(screen[i]))
                stale++;
        printf("PLAY load on slow host: %u B sent in 10 s, %u stale px at stop\n",
               v_bytes - sent0, stale);
        CHECK(v_bytes - sent0 > 60000u, "throughput collapsed: %u B in 10 s",
              v_bytes - sent0);
        CHECK(stale < 20000u, "viewer fell far behind: %u stale px", stale);
        mir_set_playing(0);
        took = drive(20000, 1);
        wire_pkt = 0;
        CHECK(took >= 0, "post-load frame did not converge");
        screen_matches("post-load");
    }

    /* cmd 4 STATS: the counters answer, ASCII, for the viewer page */
    last_stats[0] = 0;
    send_cmd(MIR_STATS_CMD);
    CHECK(strncmp(last_stats, "CH ", 3) == 0 && strstr(last_stats, " RF ") &&
          strstr(last_stats, " RP ") && strstr(last_stats, " DF ") &&
          strstr(last_stats, " RG ") && strstr(last_stats, " PL "),
          "stats reply malformed: '%s'", last_stats);
    printf("stats reply: %s\n", last_stats);

    printf(fails ? "mirror: %d FAILURES\n" : "mirror: ok\n", fails);
    return fails ? 1 : 0;
}
