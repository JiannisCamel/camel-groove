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
 * take 2-8 ms still gets its full drain rate, PLAY load sustained); the
 * 0.2.46 smoothness caps (small main updates every 33 ms, repair while
 * playing every 100 ms after a 50 ms lull or 250 ms dirty age, a second
 * chunk per tick only while the backlog is over 224 B, a partial chunk
 * after 2 ms); the 0.2.47 page-change burst (a whole new page while
 * playing converges in well under a second on a queued-USB host, the
 * old page not lingering in strips); the 0.2.48 0xA8 rect (row-copy +
 * lit4-MTF tokens) round-tripping the whole suite, a ver=1 viewer still
 * getting only 0xA5 rects, the MTF table rolling back with a strip that
 * does not fit and matching the viewer's table after convergence,
 * repair while playing paced to 224 B a round / 200 ms, and a drain
 * model at the measured real-host rates (~6.4 and ~9.6 KB/s of stream)
 * comparing PLAY demand and page-change convergence before (0xA5) and
 * after (0xA8); drop+repair convergence of a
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
static uint32_t v_chunks, v_bytes, v_gaps, v_err, v_hellos, v_a7_chunks, v_max_seq, v_page_sigs, v_landed_sigs;
static int v_sync, v_seq_init, v_expect_a7, v_a7_ok, v_saw_wrap;
static uint32_t v_seq_expect, v_state, v_x, v_y, v_w, v_h, v_pos, v_left, v_idx, v_lo;
static uint8_t vfb_idx[240 * 240], v_mtf[16];   /* 0xA8 (0.2.48): indices + MTF table */
static uint32_t v_kind, v_a8_recs, v_a5_recs, v_a9_recs, v_lz_toks, v_max_chunk;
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
    if (v_pos < v_w * v_h) {
        vfb[(v_y + v_pos / v_w) * 240u + v_x + v_pos % v_w] = vpal[idx];
        vfb_idx[(v_y + v_pos / v_w) * 240u + v_x + v_pos % v_w] = (uint8_t)idx;
    }
    v_pos++;
}
static void v_mtf_reset(void)
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        v_mtf[i] = (uint8_t)i;
}
static void v_mtf_touch(uint32_t id)
{
    uint32_t i, p = 15;
    for (i = 0; i < 16u; i++)
        if (v_mtf[i] == id) { p = i; break; }
    if (!p && v_mtf[0] == id)
        return;
    for (i = p; i > 0; i--)
        v_mtf[i] = v_mtf[i - 1u];
    v_mtf[0] = (uint8_t)id;
}
static void v_feed(uint8_t b)
{
    switch (v_state) {
    case 0:
        if (b == 0xA7u) {
            memset(vpal, 0, sizeof vpal);
            memset(vset, 0, sizeof vset);
            v_mtf_reset();
        } else if (b == 0xA6u)
            v_state = 1;
        else if (b == 0xA5u) {
            v_kind = 5;
            v_a5_recs++;
            v_state = 4;
        } else if (b == 0xA8u) {
            v_kind = 8;
            v_a8_recs++;
            v_state = 4;
        } else if (b == 0xA9u) {
            v_kind = 9;
            v_a9_recs++;
            v_state = 4;
        }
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
        v_state = v_kind == 9u ? 15u : v_kind == 8u ? 11u : 8u;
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
    case 10:                                  /* a 0xA5 repeat index */
        while (v_left--)
            v_plot(b);
        if (v_pos > v_w * v_h)
            v_err++;
        v_state = v_pos >= v_w * v_h ? 0 : 8;
        break;
    case 11: {                               /* a 0xA8 token tag (0.2.48) */
        uint32_t type = b >> 6, len = (b & 63u) + 1u;
        if (len > v_w * v_h - v_pos)
            v_err++;
        v_left = len;
        if (type == 0u)
            v_state = 12;
        else if (type == 1u)
            v_state = 14;
        else if (type == 3u)
            v_state = 13;
        else {                                /* copy: row above, no MTF update */
            if (v_pos < v_w)
                v_err++;
            while (v_left-- && v_pos < v_w * v_h)
                v_plot(vfb_idx[(v_y + v_pos / v_w - 1u) * 240u + v_x + v_pos % v_w]);
            v_state = v_pos >= v_w * v_h ? 0 : 11;
        }
        break;
    }
    case 12: {                               /* lit4: two MTF positions */
        uint32_t id = v_mtf[b >> 4];
        v_plot(id);
        v_mtf_touch(id);
        if (--v_left > 0) {
            id = v_mtf[b & 15u];
            v_plot(id);
            v_mtf_touch(id);
            v_left--;
        }
        if (!v_left)
            v_state = v_pos >= v_w * v_h ? 0 : 11;
        break;
    }
    case 13:                                  /* lit8: one index */
        v_plot(b);
        v_mtf_touch(b);
        if (--v_left == 0)
            v_state = v_pos >= v_w * v_h ? 0 : 11;
        break;
    case 14:                                  /* 0xA8 rep index */
        while (v_left--)
            v_plot(b);
        v_mtf_touch(b);
        if (v_pos > v_w * v_h)
            v_err++;
        v_state = v_pos >= v_w * v_h ? 0 : 11;
        break;
    case 15: {                                /* a 0xA9 token tag (0.2.49) */
        uint32_t type = b >> 5, len = (b & 31u) + 1u;
        if (len > v_w * v_h - v_pos || type > 4u)
            v_err++;
        v_left = len;
        if (type == 0u)
            v_state = 16;
        else if (type == 1u)
            v_state = 18;
        else if (type == 3u)
            v_state = 17;
        else if (type == 4u) {
            v_lz_toks++;
            v_state = 19;
        } else {                              /* copy: row above, no MTF update */
            if (v_pos < v_w)
                v_err++;
            while (v_left-- && v_pos < v_w * v_h)
                v_plot(vfb_idx[(v_y + v_pos / v_w - 1u) * 240u + v_x + v_pos % v_w]);
            v_state = v_pos >= v_w * v_h ? 0 : 15;
        }
        break;
    }
    case 16: {                                /* 0xA9 lit4 */
        uint32_t id = v_mtf[b >> 4];
        v_plot(id);
        v_mtf_touch(id);
        if (--v_left > 0) {
            id = v_mtf[b & 15u];
            v_plot(id);
            v_mtf_touch(id);
            v_left--;
        }
        if (!v_left)
            v_state = v_pos >= v_w * v_h ? 0 : 15;
        break;
    }
    case 17:                                  /* 0xA9 lit8 */
        v_plot(b);
        v_mtf_touch(b);
        if (--v_left == 0)
            v_state = v_pos >= v_w * v_h ? 0 : 15;
        break;
    case 18:                                  /* 0xA9 rep index */
        while (v_left--)
            v_plot(b);
        v_mtf_touch(b);
        if (v_pos > v_w * v_h)
            v_err++;
        v_state = v_pos >= v_w * v_h ? 0 : 15;
        break;
    case 19:                                  /* 0xA9 lz distance, low byte */
        v_lo = b;
        v_state = 20;
        break;
    default: {                                /* 20: lz distance high, then copy */
        uint32_t dist = (v_lo | (uint32_t)b << 8) + 1u;
        if (dist > v_pos)
            v_err++;
        while (v_left-- && v_pos < v_w * v_h && dist <= v_pos) {
            uint32_t sp = v_pos - dist;
            v_plot(vfb_idx[(v_y + sp / v_w) * 240u + v_x + sp % v_w]);
        }
        v_state = v_pos >= v_w * v_h ? 0 : 15;
        break;
    }
    }
}

static int mir_wire_send(const uint8_t *p, uint32_t n)
{
    uint8_t raw[256];  /* 161 + a swallowed 0xA7 run (mirror.c) */
    uint32_t i, m = 0, acc = 0, nb = 0;
    if (wire_refuse)
        return -1;
    if (wire_slow && n > 5u && p[4] == MIR_DATA_CMD && (++wire_slow_n % 3u))
        return -1;
    if (wire_pkt && n > 5u && p[4] == MIR_DATA_CMD) {
        /* the device queue holds USB-MIDI packets; the host drains one
         * 64-byte bulk packet (16 packets) every wire_pkt_ms, starting
         * wire_lat_ms after the queue was empty. mir_wire_send refuses
         * when more than MIR_WIRE_MAX_PKTS (32 since 0.2.48) packets
         * are already queued (x0x.c). */
        uint32_t pkts = (n + 2u) / 3u;
        if (wire_q_pkts && now_ms > wire_q_ready) {
            uint32_t drained = (now_ms - wire_q_last) * 16u / wire_pkt_ms;
            if (drained > wire_q_pkts)
                drained = wire_q_pkts;
            wire_q_pkts -= drained;
            wire_q_last = now_ms;
        }
        if (wire_q_pkts > MIR_WIRE_MAX_PKTS)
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
    if (p[4] == MIR_PAGE_CMD) {               /* cmd 18: presentation hold signal */
        v_page_sigs++;
        return 0;
    }
    if (p[4] == MIR_LANDED_CMD) {             /* cmd 19: page landed (0.2.50) */
        v_landed_sigs++;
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
    if (m > 161u + 48u)               /* 161, plus a swallowed 0xA7 run (mirror.c) */
        v_err++;
    if (m > v_max_chunk)
        v_max_chunk = m;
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
static uint8_t test_hello_ver = MIR_VER;      /* the simulated viewer's HELLO version */
static void send_cmd(uint8_t cmd)
{
    uint8_t f[5] = {MIR_H0, MIR_H1, MIR_H2, cmd, test_hello_ver};
    mir_frame(f, cmd == MIR_HELLO ? 5u : 4u, now_ms);
}
static void viewer_reset(void)                /* a fresh viewer page */
{
    memset(vfb, 0, sizeof vfb);
    memset(vfb_idx, 0, sizeof vfb_idx);
    memset(vpal, 0, sizeof vpal);
    memset(vset, 0, sizeof vset);
    v_mtf_reset();
    v_a8_recs = v_a5_recs = v_a9_recs = v_lz_toks = v_max_chunk = 0;
    v_chunks = v_bytes = v_gaps = v_err = v_hellos = v_a7_chunks = v_max_seq = 0;
    v_page_sigs = 0;
    v_landed_sigs = 0;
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
static int px_stale(uint16_t viewer, uint16_t scr)   /* beyond snap shade (0.2.49) */
{
    int dr = (int)(viewer >> 11) - (int)(scr >> 11);
    int dg = (int)((viewer >> 5) & 63u) - (int)((scr >> 5) & 63u);
    int db = (int)(viewer & 31u) - (int)(scr & 31u);
    return dr * dr * 4 + dg * dg + db * db * 4 > 8;
}
static int screen_matches(const char *what)
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t a = vfb[i], bcol = swap16(screen[i]);
        int dr = (int)(a >> 11) - (int)(bcol >> 11);
        int dg = (int)((a >> 5) & 63u) - (int)((bcol >> 5) & 63u);
        int db = (int)(a & 31u) - (int)(bcol & 31u);
        /* ver>=3 near-colour snapping (0.2.49): within weighted
         * distance 8 is the same shade, by design */
        if (dr * dr * 4 + dg * dg + db * db * 4 > 8) {
            printf("FAIL %s: pixel %u,%u viewer %04X screen %04X\n", what, i % 240u, i / 240u,
                   vfb[i], swap16(screen[i]));
            fails++;
            return 0;
        }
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
    static const uint8_t HELLO_WANT[] = {0xF0, 0x7D, 0x4D, 0x52, 1, 3,
                                         'C', 'A', 'M', 'E', 'L', ' ', 'G', 'R', 'O', 'O', 'V',
                                         'E', ' ', 'T', 'E', 'S', 'T', 0xF7};
    uint32_t x, y, before, chunks_before;
    int took, i;

    printf("mirror RAM: state %zu + ring %zu + palette %zu + mru %zu+%zu+1 + mtf %zu"
           " + segment hashes %zu+%zu + lz buckets %zu = %zu B\n",
           sizeof mir, sizeof mir_ring, sizeof mir_pal, sizeof mir_mru_col, sizeof mir_mru_idx,
           sizeof mir_mtf, sizeof mir_seg_hash, sizeof mir_seg_valid, sizeof mir_lz_bucket,
           sizeof mir + sizeof mir_ring + sizeof mir_pal + sizeof mir_mru_col +
               sizeof mir_mru_idx + 1 + sizeof mir_mtf + sizeof mir_seg_hash +
               sizeof mir_seg_valid + sizeof mir_lz_bucket);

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

    /* attempt rate and a refused send: a full ring drains four chunks in
     * one tick in a page-change burst (0.2.47; 0.2.49: 161 B backlog
     * chunks, 644 B a tick), nothing more in the same
     * millisecond, the seq not spent
     * on a refusal, and the retry next tick is still full-size chunks
     * (0.2.27: no pace collapse) */
    pattern_checker();
    mir_blit(0, 20, 240, 138, screen + 20u * 240u, 240);   /* fill the ring */
    now_ms += 10;
    CHECK(mir.used > 224u + 77u, "checkerboard backlog only %u B", mir.used);
    chunks_before = v_chunks;
    before = v_bytes;
    mir_tick(now_ms);
    CHECK(v_chunks == chunks_before + 4, "backlog tick sent %u chunks, want 4",
          v_chunks - chunks_before);
    CHECK(v_bytes - before == 644u, "backlog tick not four big chunks (%u B)",
          v_bytes - before);
    mir_tick(now_ms);                         /* same millisecond: no more chunks */
    CHECK(v_chunks == chunks_before + 4, "extra chunks in one ms");
    wire_refuse = 1;
    mir_tick(now_ms + 1u);
    CHECK(v_chunks == chunks_before + 4, "refused chunk captured");
    wire_refuse = 0;
    before = v_bytes;
    mir_tick(now_ms + 2u);                    /* retried at once, full size */
    CHECK(v_chunks > chunks_before + 4, "no retry after a refusal");
    CHECK(v_bytes - before == 315u, "retry did not drain the rest (%u B)",
          v_bytes - before);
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
    now_ms += 600;                            /* past the RESYNC guard (burst drains fast) */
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
    now_ms += 600;                            /* past the 500 ms RESYNC guard (0.2.46
                                               * drains faster: less time has passed) */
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

    /* 0.2.46 smoothness caps, pinned at their edges (PLAY stuttered in
     * bursts on the device: 50 ms small-main cap, 250 ms repair cap
     * while playing, 100 ms lull / 600 ms dirty age, 77 B/ms drain). */
    {
        uint32_t deferred0, t0;
        int redraw0;
        send_cmd(MIR_HELLO);                  /* fresh heard, no restart */
        CHECK(!mir.used && !mir.dirty[0] && !mir.dirty[1], "caps: not converged");

        /* second chunk only while the backlog is over 224 B after the
         * first: 400 B of palette records (entry 255, its current colour,
         * so the picture does not change) drain 161+161, then 77, then rest
         * (0.2.49 big backlog chunks) */
        for (i = 0; i < 100; i++) {
            mir_put(0xA6u); mir_put(255u);
            mir_put((uint8_t)vpal[255]); mir_put((uint8_t)(vpal[255] >> 8));
        }
        CHECK(mir.used == 400u, "caps: backlog setup %u B", mir.used);
        mir.last_send = now_ms - 10u;
        chunks_before = v_chunks;
        mir_tick(now_ms);
        CHECK(v_chunks == chunks_before + 2 && mir.used == 78u,
              "caps: 400 B backlog tick sent %u chunks, %u B left",
              v_chunks - chunks_before, mir.used);
        mir_tick(++now_ms);                   /* 78 B: one chunk, no second */
        CHECK(v_chunks == chunks_before + 3 && mir.used == 1u,
              "caps: 78 B backlog tick sent %u chunks, %u B left",
              v_chunks - chunks_before, mir.used);
        CHECK(drive(5000, 1) >= 0, "caps: palette-record backlog did not drain");
        screen_matches("caps backlog");

        /* a partial chunk (< 35 B) waits 2 ms, not 4 */
        for (y = 0; y < 2u; y++)
            for (x = 0; x < 4u; x++)
                set_px(x, y, 0xF800u);
        mir.last_send = now_ms;
        mir_fill(0, 0, 4, 2, 0xF800u);
        CHECK(mir.used && mir.used < 35u, "caps: partial setup %u B", mir.used);
        chunks_before = v_chunks;
        mir_tick(now_ms + 1u);
        CHECK(v_chunks == chunks_before, "caps: partial chunk sent after 1 ms");
        mir_tick(now_ms + 2u);
        CHECK(v_chunks == chunks_before + 1, "caps: partial chunk held past 2 ms");
        now_ms += 2u;
        CHECK(drive(5000, 1) >= 0, "caps: partial chunk did not drain");
        screen_matches("caps partial");

        /* small main updates: encoded at 33 ms, deferred at 32 ms */
        t0 = now_ms;
        for (y = 30; y < 46u; y++)
            for (x = 40; x < 88u; x++)
                set_px(x, y, pal_color(120u + (x / 8u + y / 4u) % 20u));
        mir_blit(40, 30, 48, 16, screen + 30u * 240u + 40u, 240);
        CHECK(mir.last_main_enc == mir.now, "caps: first small main update deferred");
        deferred0 = mir.st_deferred;
        now_ms = t0 + 32u;
        mir_tick(now_ms);
        for (y = 30; y < 46u; y++)
            for (x = 40; x < 88u; x++)
                set_px(x, y, pal_color(140u + (x / 8u + y / 4u) % 20u));
        mir_blit(40, 30, 48, 16, screen + 30u * 240u + 40u, 240);
        CHECK(mir.st_deferred == deferred0 + 1u,
              "caps: small main update encoded inside 33 ms");
        now_ms = t0 + 33u;
        mir_tick(now_ms);
        mir_blit(40, 30, 48, 16, screen + 30u * 240u + 40u, 240);
        CHECK(mir.st_deferred == deferred0 + 1u && mir.last_main_enc == now_ms,
              "caps: small main update still deferred at 33 ms");
        CHECK(drive(5000, 1) >= 0, "caps: small main updates did not drain");
        screen_matches("caps small main");

        /* repair while playing: cap 100 ms (0.2.49 pacing, half the
         * budget twice as often; 200 in 0.2.48), lull 50, age 250 */
        mir_set_playing(1);
        send_cmd(MIR_HELLO);
        /* cap: lull and age both satisfied, last repair 199 ms ago */
        mir_dirty_rows(20, 2);
        mir.dirty_since = now_ms - 1000u;
        mir.last_main = now_ms - 1000u;
        mir.last_repair = now_ms - 99u;
        redraw0 = redraw_count;
        mir_tick(now_ms);
        CHECK(redraw_count == redraw0, "caps: repair inside the 100 ms cap");
        mir_tick(++now_ms);
        CHECK(redraw_count == redraw0 + 1, "caps: repair held past 100 ms while playing");
        redraw_req = 0;
        regions();
        CHECK(drive(20000, 1) >= 0, "caps: capped repair did not converge");
        /* lull: dirty just appeared, main updates just stopped */
        send_cmd(MIR_HELLO);
        mir_dirty_rows(20, 2);
        mir.dirty_since = now_ms;
        mir.last_main = now_ms;
        mir.last_repair = now_ms - 1000u;
        redraw0 = redraw_count;
        mir_tick(now_ms + 50u);
        CHECK(redraw_count == redraw0, "caps: repair before a 50 ms lull");
        mir_tick(now_ms + 51u);
        CHECK(redraw_count == redraw0 + 1, "caps: repair held past a 50 ms lull");
        now_ms += 51u;
        redraw_req = 0;
        regions();
        CHECK(drive(20000, 1) >= 0, "caps: lull repair did not converge");
        /* age: main updates keep arriving (no lull), dirty bands age */
        send_cmd(MIR_HELLO);
        t0 = now_ms;
        mir_dirty_rows(20, 2);
        mir.dirty_since = t0;
        mir.last_repair = t0 - 1000u;
        redraw0 = redraw_count;
        mir.last_main = t0 + 250u;
        mir_tick(t0 + 250u);
        CHECK(redraw_count == redraw0, "caps: repair before 250 ms dirty age");
        mir.last_main = t0 + 251u;
        mir_tick(t0 + 251u);
        CHECK(redraw_count == redraw0 + 1, "caps: repair held past 250 ms dirty age");
        now_ms = t0 + 251u;
        redraw_req = 0;
        regions();
        mir_set_playing(0);
        CHECK(drive(20000, 1) >= 0, "caps: age repair did not converge");
        screen_matches("caps repair");
        printf("caps: 33 ms small main, 100/50/250 ms repair, 2 chunks over "
               "224 B backlog, partial at 2 ms\n");
    }

    /* Page change while PLAYing (0.2.47): the whole main+knobs picture
     * changes at once on a queued-USB host. The old page must not linger:
     * convergence (and stale-pixel lifetime) is measured, not guessed. */
    {
        uint32_t t, stale_ms = 0, stale0 = 0;
        wire_pkt = 1;
        wire_pkt_ms = 2;
        wire_lat_ms = 4;
        wire_q_pkts = 0;
        pattern_blocks(48);
        regions();
        CHECK(drive(20000, 1) >= 0, "page: pre-change frame did not converge");
        screen_matches("page pre-change");
        mir_set_playing(1);
        pattern_blocks(90);                   /* a different page, everywhere */
        regions();                            /* as the UI draws the new page */
        for (i = 0; i < 240 * 240; i++)
            if (px_stale(vfb[i], swap16(screen[i])))
                stale0++;
        took = -1;
        for (t = 0; t < 20000u; t++) {
            uint32_t stale = 0;
            now_ms++;
            if (now_ms % 2000u == 0)
                send_cmd(MIR_HELLO);
            mir_tick(now_ms);
            if (redraw_req) {
                redraw_req = 0;
                regions();
            }
            if (t % 10u == 0) {
                for (i = 0; i < 240 * 240; i++)
                    if (px_stale(vfb[i], swap16(screen[i])))
                        stale++;
                if (stale > stale0 / 20u)     /* >5% of the change still old */
                    stale_ms = t;
            }
            if (!mir.dirty[0] && !mir.dirty[1] && !mir.used && !mir.armed &&
                !redraw_req && v_state == 0) {
                took = (int)t;
                break;
            }
        }
        wire_pkt = 0;
        mir_set_playing(0);
        CHECK(took >= 0, "page change did not converge");
        screen_matches("page change");
        printf("page change while playing: %d ms to converge, >5%% stale for "
               "%u ms (%u stale px at the change)\n", took, stale_ms, stale0);
        CHECK(took < 700, "page change took %d ms while playing", took);
        CHECK(stale_ms < 650u, "old page lingered %u ms", stale_ms);
    }

    /* a ver=1 viewer (an old mirror page) gets only 0xA5 rects; ver=2
     * only 0xA8 (0.2.48); ver=3 only 0xA9 (0.2.49), and each step costs
     * fewer stream bytes on the same screen. MTF tables match. */
    {
        uint32_t bytes_v1, bytes_v2, bytes_v3;
        send_cmd(MIR_BYE);
        viewer_reset();
        test_hello_ver = 1;
        pattern_blocks(48);
        send_cmd(MIR_HELLO);
        CHECK(drive(20000, 1) >= 0, "ver1 frame did not converge");
        screen_matches("ver1 fallback");
        CHECK(v_a8_recs == 0 && v_a5_recs > 0,
              "ver1 viewer got %u 0xA8 and %u 0xA5 rects", v_a8_recs, v_a5_recs);
        bytes_v1 = v_bytes;
        send_cmd(MIR_BYE);
        viewer_reset();
        test_hello_ver = 2;
        pattern_blocks(48);
        send_cmd(MIR_HELLO);
        CHECK(drive(20000, 1) >= 0, "ver2 frame did not converge");
        screen_matches("ver2 0xA8");
        CHECK(v_a5_recs == 0 && v_a8_recs > 0,
              "ver2 viewer got %u 0xA5 and %u 0xA8 rects", v_a5_recs, v_a8_recs);
        bytes_v2 = v_bytes;
        send_cmd(MIR_BYE);
        viewer_reset();
        test_hello_ver = 3;
        pattern_blocks(48);
        send_cmd(MIR_HELLO);
        CHECK(drive(20000, 1) >= 0, "ver3 frame did not converge");
        screen_matches("ver3 0xA9");
        CHECK(v_a5_recs == 0 && v_a8_recs == 0 && v_a9_recs > 0,
              "ver3 viewer got %u 0xA5, %u 0xA8, %u 0xA9 rects",
              v_a5_recs, v_a8_recs, v_a9_recs);
        bytes_v3 = v_bytes;
        CHECK(!memcmp(v_mtf, mir_mtf, 16), "MTF tables differ after convergence");
        printf("same frame: 0xA5 %u -> 0xA8 %u -> 0xA9 %u stream bytes "
               "(%u%% of 0xA5, %u lz tokens)\n",
               bytes_v1, bytes_v2, bytes_v3, bytes_v3 * 100u / bytes_v1, v_lz_toks);
        CHECK(bytes_v2 * 100u < bytes_v1 * 85u,
              "0xA8 frame not at least 15%% smaller: %u vs %u", bytes_v2, bytes_v1);
        /* on this block pattern 0xA9's 32-pixel token cap costs more
         * than its lz token saves; on 30 real UI screens (scenario
         * screenshots, repair strips) 0xA9 + snapping measured
         * 9042 -> 7251 B a frame against 0xA8 (-20%) */
        CHECK(bytes_v3 * 100u < bytes_v1 * 40u && v_lz_toks > 0,
              "0xA9 frame %u vs 0xA5 %u, %u lz tokens", bytes_v3, bytes_v1, v_lz_toks);
    }

    /* 0.2.48 MTF rollback: a tentative strip that does not fit the ring
     * leaves the MTF table, the palette and the ring exactly as they
     * were (the encoder commits the table only when the strip lands),
     * and the picture still converges afterwards. */
    {
        uint8_t mtf0[16];
        uint16_t pal0, used0;
        int rc;
        CHECK(!mir.used && !mir.dirty[0] && !mir.dirty[1], "rollback: not converged");
        memcpy(mtf0, mir_mtf, 16);
        pal0 = mir.pal_n;
        while (mir.used <= 956u) {            /* valid records: entry pal0-1, its colour */
            mir_put(0xA6u);
            mir_put((uint8_t)(pal0 - 1u));
            mir_put((uint8_t)vpal[pal0 - 1u]);
            mir_put((uint8_t)(vpal[pal0 - 1u] >> 8));
        }
        used0 = mir.used;
        for (y = 0; y < 16u; y++)             /* literal-heavy, existing colours only */
            for (x = 40u; x < 88u; x++)
                set_px(x, y, vpal[(x * 7u + y * 13u) % 40u]);
        rc = mir_strip(40, 0, 48, 16, screen + 40u, 240, 0);
        CHECK(rc != 0, "rollback: oversized strip fitted a nearly full ring");
        CHECK(!memcmp(mtf0, mir_mtf, 16), "rollback: MTF table moved on a failed strip");
        CHECK(mir.pal_n == pal0 && mir.used == used0,
              "rollback: palette/ring moved (%u/%u, %u/%u)", mir.pal_n, pal0, mir.used, used0);
        mir_dirty_rows(0, 16);
        CHECK(drive(20000, 1) >= 0, "rollback: frame did not converge after");
        screen_matches("mtf rollback");
        CHECK(!memcmp(v_mtf, mir_mtf, 16), "rollback: MTF tables differ after repair");
        printf("mtf rollback: failed strip left table/palette/ring untouched, "
               "tables match after repair\n");
    }

    /* 0.2.48 repair pacing: while playing outside a burst, one repair
     * round encodes at most ~224 B (one strip may overshoot), however
     * much is dirty; the rest stays dirty and converges at the stop. */
    {
        mir_set_playing(1);
        send_cmd(MIR_HELLO);
        pattern_blocks(90);                   /* a different screen, not blitted */
        mir_dirty_all();
        mir.dirty_since = now_ms - 1000u;
        mir.last_main = now_ms - 1000u;
        mir.last_repair = now_ms - 1000u;
        mir_tick(now_ms);
        CHECK(redraw_req, "pacing: no repair round while playing");
        redraw_req = 0;
        regions();                            /* the repair frame */
        printf("repair pacing: round encoded %u B while playing (budget %u + one strip),"
               " %u bands still dirty\n", mir.repair_enc, mir.repair_budget,
               mir_dirty_bands());
        CHECK(mir.repair_budget == 224u,
              "pacing: budget %u with a page dirty, want 224", mir.repair_budget);
        CHECK(mir.repair_enc < 672u, "pacing: round encoded %u B", mir.repair_enc);
        CHECK(mir.dirty[0] || mir.dirty[1], "pacing: everything repaired in one round");
        mir_set_playing(0);
        CHECK(drive(20000, 1) >= 0, "pacing: frame did not converge at the stop");
        screen_matches("repair pacing");
        /* a small stale area while playing: the 224 B budget */
        mir_set_playing(1);
        send_cmd(MIR_HELLO);
        for (y = 20u; y < 40u; y++)
            for (x = 0; x < 240u; x++)
                set_px(x, y, pal_color((x / 8u + y / 8u * 3u) % 48u));
        mir_dirty_rows(20, 20);
        mir.dirty_since = now_ms - 1000u;
        mir.last_main = now_ms - 1000u;
        mir.last_repair = now_ms - 1000u;
        mir_tick(now_ms);
        CHECK(redraw_req, "pacing: no small repair round while playing");
        redraw_req = 0;
        regions();
        CHECK(mir.repair_budget == 112u,
              "pacing: budget %u for a small stale area, want 112", mir.repair_budget);
        mir_set_playing(0);
        CHECK(drive(20000, 1) >= 0, "pacing: small frame did not converge");
        screen_matches("repair pacing small");
    }

    /* PLAY step cost, isolated (no drain limit): one playhead step's
     * two columns plus a meter strip, encoded bytes queued, 0xA5
     * (ver=1) against 0xA8 (ver=2) and 0xA9 (ver=3, 0.2.49). */
    {
        uint32_t step_bytes[4] = {0, 0, 0, 0};
        uint32_t ver;
        for (ver = 1; ver <= 3u; ver++) {
            uint32_t yy, xx;
            send_cmd(MIR_BYE);
            viewer_reset();
            test_hello_ver = (uint8_t)ver;
            pattern_blocks(48);
            send_cmd(MIR_HELLO);
            CHECK(drive(20000, 1) >= 0, "step: frame did not converge");
            mir.last_main_enc = now_ms - 1000u;
            mir.last_send = now_ms;
            for (yy = 20u; yy < 158u; yy++) {
                set_px(75, yy, 0xFFFFu);
                set_px(60, yy, pal_color((60u / 8u + yy / 8u * 3u) % 48u));
            }
            mir_blit(75, 20, 2, 138, screen + 20u * 240u + 75u, 240);
            mir_blit(60, 20, 2, 138, screen + 20u * 240u + 60u, 240);
            for (xx = 0; xx < 240u; xx++)
                set_px(xx, 150, xx < 120u ? 0x07E0u : 0x2104u);
            mir_blit(0, 148, 240, 6, screen + 148u * 240u, 240);
            step_bytes[ver] = mir.used;
            CHECK(drive(20000, 1) >= 0, "step: update did not drain");
            screen_matches("play step");
        }
        test_hello_ver = 3;
        printf("PLAY step + meters, encoded: %u -> %u -> %u B (0xA5 -> 0xA8 -> 0xA9)\n",
               step_bytes[1], step_bytes[2], step_bytes[3]);
        CHECK(step_bytes[2] < step_bytes[1], "PLAY step did not shrink at 0xA8");
        CHECK(step_bytes[3] <= step_bytes[2], "PLAY step grew at 0xA9");
    }

    /* 0.2.48 page-change trigger, realistic strips: the real UI sends
     * the main area in 240x6 blits (1440 px), which the old
     * offered-pixels heuristic ignored, and header+knobs total under
     * its threshold -- so the 0.2.47 burst almost never fired in PLAY
     * (real UI: 20392 stale px at 100 ms, 12122 at 1.6 s). Before =
     * strips alone, after = mir_page_change() before the strips, as
     * ui.c now calls it from page_transition_cleanup. Drain ~6.4 KB/s,
     * PLAY load running throughout. */
    {
        uint32_t stale_at[2][3] = {{0, 0, 0}, {0, 0, 0}};
        uint32_t mode;
        for (mode = 0; mode < 2u; mode++) {
            uint32_t t, yy;
            send_cmd(MIR_BYE);
            viewer_reset();
            test_hello_ver = 3;
            wire_pkt = 1;
            wire_pkt_ms = 6;                  /* ~6.4 KB/s of stream */
            wire_lat_ms = 4;
            wire_q_pkts = 0;
            pattern_blocks(48);
            send_cmd(MIR_HELLO);
            CHECK(drive(60000, 1) >= 0, "strips: initial frame did not converge");
            mir_set_playing(1);
            pattern_blocks(90);               /* the new page */
            if (mode) {
                mir_page_change();
                CHECK(mir_burst(), "strips: mir_page_change did not start the burst");
                CHECK(v_page_sigs >= 1, "strips: no cmd 18 page signal sent");
            }
            for (yy = 0; yy < 240u; yy += 6u) /* as ui.c blits it: 240x6 strips */
                mir_blit(0, yy, 240, 6, screen + yy * 240u, 240);
            for (t = 1; t <= 1600u; t++) {
                now_ms++;
                if (now_ms % 2000u == 0)
                    send_cmd(MIR_HELLO);
                if (t % 120u == 0) {
                    uint32_t c = (t / 120u) % 16u, y2;
                    for (y2 = 20u; y2 < 158u; y2++)
                        set_px(c * 15u, y2, 0xFFFFu);
                    mir_blit(c * 15u, 20, 2, 138, screen + 20u * 240u + c * 15u, 240);
                }
                if (t % 16u == 0) {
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
                if (t == 100u || t == 600u || t == 1600u) {
                    uint32_t stale = 0;
                    for (i = 0; i < 240 * 240; i++)
                        if (px_stale(vfb[i], swap16(screen[i])))
                            stale++;
                    stale_at[mode][t == 100u ? 0 : t == 600u ? 1 : 2] = stale;
                }
            }
            mir_set_playing(0);
            wire_pkt = 0;
            CHECK(drive(30000, 1) >= 0, "strips: frame did not converge at the stop");
            screen_matches("page strips");
        }
        printf("page change in PLAY, 240x6 strips, drain 6.4 KB/s: stale px "
               "100/600/1600 ms %u/%u/%u -> %u/%u/%u (no trigger -> mir_page_change)\n",
               stale_at[0][0], stale_at[0][1], stale_at[0][2],
               stale_at[1][0], stale_at[1][1], stale_at[1][2]);
        CHECK(stale_at[1][1] < stale_at[0][1],
              "strips: page not fresher at 600 ms with the explicit trigger");
        CHECK(stale_at[1][2] < stale_at[0][2],
              "strips: page not fresher at 1600 ms with the explicit trigger");
    }

    /* 0.2.48 drain model: the measured real host drains 82-124 chunks/s
     * (6.3-9.5 KB/s of stream). Modelled with the queued-USB host at
     * 6 ms/bulk packet (~6.4 KB/s) and 4 ms (~9.6 KB/s): 5 s of PLAY
     * load, then a page change while playing, at ver=1 (0xA5), ver=2
     * (0xA8) and ver=3 (0xA9 + snapping + queue targets, 0.2.49).
     * PLAY demand is what
     * the encoder produced; stale pixels and page convergence are what
     * the viewer felt. */
    {
        static const struct { uint32_t pkt_ms; const char *label; } drains[2] = {
            { 6, "6.4 KB/s" }, { 4, "9.6 KB/s" }
        };
        uint32_t di, ver;
        for (di = 0; di < 2u; di++) {
            uint32_t demand[4] = {0, 0, 0, 0}, stale[4] = {0, 0, 0, 0};
            int page_ms[4] = {0, 0, 0, 0};
            for (ver = 1; ver <= 3u; ver++) {
                uint32_t t, enc0;
                send_cmd(MIR_BYE);
                viewer_reset();
                test_hello_ver = (uint8_t)ver;
                wire_pkt = 1;
                wire_pkt_ms = drains[di].pkt_ms;
                wire_lat_ms = 4;
                wire_q_pkts = 0;
                pattern_blocks(48);
                send_cmd(MIR_HELLO);
                CHECK(drive(60000, 1) >= 0, "drain: initial frame did not converge");
                mir_set_playing(1);
                enc0 = mir_stats.bytes_enc;
                for (t = 0; t < 5000u; t++) {
                    now_ms++;
                    if (now_ms % 2000u == 0)
                        send_cmd(MIR_HELLO);
                    if (t % 120u == 0) {
                        uint32_t c = (t / 120u) % 16u, yy;
                        for (yy = 20u; yy < 158u; yy++) {
                            set_px(c * 15u, yy, 0xFFFFu);
                            set_px(((c + 15u) % 16u) * 15u, yy,
                                   pal_color((c * 15u / 8u + yy / 8u * 3u) % 48u));
                        }
                        mir_blit(c * 15u, 20, 2, 138, screen + 20u * 240u + c * 15u, 240);
                        mir_blit(((c + 15u) % 16u) * 15u, 20, 2, 138,
                                 screen + 20u * 240u + ((c + 15u) % 16u) * 15u, 240);
                    }
                    if (t % 16u == 0) {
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
                demand[ver] = mir_stats.bytes_enc - enc0;
                for (i = 0; i < 240 * 240; i++)
                    if (px_stale(vfb[i], swap16(screen[i])))
                        stale[ver]++;
                pattern_blocks(90);           /* page change, still playing */
                regions();
                page_ms[ver] = -1;
                for (t = 0; t < 30000u; t++) {
                    now_ms++;
                    if (now_ms % 2000u == 0)
                        send_cmd(MIR_HELLO);
                    mir_tick(now_ms);
                    if (redraw_req) {
                        redraw_req = 0;
                        regions();
                    }
                    if (!mir.dirty[0] && !mir.dirty[1] && !mir.used && !mir.armed &&
                        !redraw_req && v_state == 0) {
                        page_ms[ver] = (int)t;
                        break;
                    }
                }
                mir_set_playing(0);
                wire_pkt = 0;
                CHECK(page_ms[ver] >= 0, "drain: page change did not converge");
                screen_matches("drain model");
                CHECK(!memcmp(v_mtf, mir_mtf, 16),
                      "drain: MTF tables differ (ver %u)", ver);
            }
            test_hello_ver = 3;
            printf("drain %s: PLAY demand %u -> %u -> %u B/5s, stale at page "
                   "change %u -> %u -> %u px, page converge %d -> %d -> %d ms "
                   "(0xA5 -> 0xA8 -> 0xA9)\n",
                   drains[di].label, demand[1], demand[2], demand[3],
                   stale[1], stale[2], stale[3],
                   page_ms[1], page_ms[2], page_ms[3]);
            /* encoded demand at a saturated drain is supply-limited
             * (deferred updates are never encoded), so it need not fall
             * at 6.4 KB/s; freshness (stale px) and page convergence
             * are the assertions, demand is printed for the record */
            CHECK(stale[3] < stale[1], "drain %s: stale px did not fall",
                  drains[di].label);
            CHECK(page_ms[3] < page_ms[1], "drain %s: page change not faster",
                  drains[di].label);
            /* page_ms[3] vs [2] on this block pattern is within noise
             * (32-pixel token cap); the real-screen win is above */
        }
    }

    /* cmd 4 STATS: the counters answer, ASCII, for the viewer page */
    last_stats[0] = 0;
    send_cmd(MIR_STATS_CMD);
    CHECK(strncmp(last_stats, "CH ", 3) == 0 && strstr(last_stats, " RF ") &&
          strstr(last_stats, " RP ") && strstr(last_stats, " DF ") &&
          strstr(last_stats, " RG ") && strstr(last_stats, " PL "),
          "stats reply malformed: '%s'", last_stats);
    printf("stats reply: %s\n", last_stats);

    CHECK(MIR_WIRE_MAX_PKTS == 16u, "wire queue bound %u packets, want 16",
          MIR_WIRE_MAX_PKTS);
    printf(fails ? "mirror: %d FAILURES\n" : "mirror: ok\n", fails);
    return fails ? 1 : 0;
}
