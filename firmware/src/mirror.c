/* SPDX-License-Identifier: GPL-3.0-only */
/* Screen mirroring: the FM-1's 240x240 panel, streamed to a viewer page on the computer over
 * USB-MIDI SysEx, so the screen can be seen large (and read by the computer's tools) while
 * playing. Like announce.c (the screen as text), nothing is built or sent while no viewer
 * listens: the lcd hooks below cost one flag check, and a DAW on the same port never sees a
 * byte. The viewer is web/mirror (its parser is the other half of this protocol).
 *
 * SysEx, F0 7D 4D 52 cmd ... F7 ("MR"; announce is "SR", the editor and backup have their own):
 *   viewer -> device   1 HELLO ver=1     listen (again every ~2 s: a viewer not heard for 5 s is gone)
 *                      2 BYE             stop
 *                      3 RESYNC          the stream was lost: start over (below)
 *                      4 STATS           answer with the counters (below)
 *   device -> viewer   1 HELLO ver=1, name   "CAMEL GROOVE <version>", ASCII to the F7
 *                      17 STATS, ASCII   "CH n RF n RP n DF n RG n PL n" (chunks sent,
 *                                        refusals, repair rounds, deferred blits,
 *                                        ring bytes now, palette entries)
 *                      16 DATA seq, pack7(stream)   seq 0..127 cyclic; <= 112 stream bytes a chunk
 *                                                   (a few more to swallow a 0xA7 run, below),
 *                                                   each chunk pack7 on its own (never split a
 *                                                   pack7 group between chunks)
 * The binary stream is records, cut anywhere between DATA chunks (the viewer reassembles; a
 * seq gap makes it ask for RESYNC):
 *   0xA5 x y w-1 h-1 <RLE>   a rect, row-major, exactly w*h pixels, strictly inside 240x240.
 *                             RLE tokens: tag < 128 = a literal run of tag+1 palette indices
 *                             following; tag >= 128 = the next index repeated tag-127 times
 *                             (so a run is at most 128 pixels either way).
 *   0xA6 idx lo hi            palette entry idx = RGB565 (unswapped, little-endian). The palette
 *                             holds 256 entries, indices stable until a reset; an entry is
 *                             always sent before a rect uses its index.
 *   0xA7                      palette reset: every entry black again, indices start over.
 * RESYNC, the first HELLO and an internal palette overflow all flush the send ring: the next
 * DATA chunk then starts with 0xA7 as its first stream byte, and a forced full redraw
 * follows. That is the viewer's resync point: it ignores chunks until one starts with 0xA7,
 * then resets its parser and palette and takes the stream from there -- including when it
 * thought it was in sync (an internal overflow truncates the old stream mid-record). So a
 * chunk must start with 0xA7 only for a restart: mir_tick takes a run of 0xA7 stream
 * bytes whole into the current chunk rather than let the next one start with a 0xA7 that
 * is really stream data (palette entry 167 is A6 A7 A7 A7).
 * (Chunks already handed to the USB queue cannot be taken back; the viewer ignores those
 * too, they do not start with 0xA7.)
 *
 * Real hardware still stuttered where the host models did not (0.2.12-0.2.26,
 * reported again on 0.2.26: PLAY freezes, not smooth at all). The models all
 * assumed the host drains the USB queue within a millisecond or two; a real
 * Windows/WebMIDI stack can take several ms to complete a bulk transfer and
 * resubmit, and the old adaptive pace made that fatal: one refusal shrank
 * the chunk to 35 B, the next stretched the interval to 5 ms, and recovery
 * needed 48 accepted chunks in a row -- so any host slower than ~2 ms a
 * chunk collapsed the stream to ~7 KB/s, below the PLAY load, for good:
 * permanent backlog, coalescing, repair rounds a second apart, a picture
 * that moves in bursts. 0.2.27 removes the pace collapse: chunks are always
 * the full packet-aligned 77 B, a refused chunk is simply retried at the
 * next millisecond tick, and the wire queue may hold two chunks (the
 * includer's mir_wire_send threshold), so throughput is whatever the host
 * actually drains, latency included, and never less. MIDI still goes out
 * between chunks (ep1_tx), so clock waits behind at most the queued bulk
 * packets, and only while a viewer is connected. The repair round is also
 * smaller while playback updates are recent (its encode runs on the main
 * loop, between the chunks), the segment hash and the strip scan are
 * cheaper, and mir_tick runs again right after each UI frame. Coalescing:
 * a repair round encodes at most 640 B, and small fast main-area updates
 * (a scope, a playhead) encode at most every 50 ms, the newest state
 * winning through the segment-diff repair. Nothing stale is ever queued
 * for seconds: the ring holds at most ~0.64 KB of repair plus the
 * header/knobs reserve, whatever the host does. Diagnostics: the viewer
 * asks cmd 4 every 2 s and the device answers cmd 17 with ASCII counters
 * (chunks, refusals, repairs, deferred, ring, palette), shown on the
 * viewer page, so a stutter report carries numbers from both ends.
 *
 * How it fits: the UI redraws in three regions (header, main, knobs) and sends only the
 * rectangles that changed (ui.c's row/column hashes: a playhead step is its old and new
 * columns, a knob detent its arc and value), so the lcd hooks encode each blit/fill as it
 * happens, in strips, into a 1024-byte ring; mir_tick sends one DATA chunk every 2 ms
 * (~56 KB/s of stream: a full frame is 13-25 KB, a playhead step well under 1 KB). A
 * chunk is 180 USB bytes and the SysEx queue sits ahead of MIDI notes/clock, so the rate
 * is bounded by clock jitter, not the wire: mir_wire_send refuses while the USB queue
 * still holds the last chunk, and ep1_tx lets MIDI out between SysEx chunks, so a clock
 * packet waits behind at most one chunk (~3 ms at one 64-byte bulk packet per ms, less
 * when the host polls faster) and a slow host simply slows the stream, seq intact.
 * A strip that does not fit the ring is dropped whole (tentative write, rolled back) and
 * its 2-row bands are marked dirty. Under a backlog the main area coalesces instead of
 * queueing stale frames: a main blit that finds the ring busy is deferred (its bands
 * dirty) and only the newest state is ever sent; header and knobs, the parts a hand is
 * moving, encode first and ring room is reserved for them. When the ring has drained,
 * mir_redraw() forces the UI to draw all three regions again and the encoder diffs that
 * frame against what the viewer holds, in 60x2 segments (a hash each): only changed
 * segments go out, merged down a column, so a repair round sends the playhead's segment
 * column, not whole 240-wide bands, and the screen converges segment by segment. Repair
 * yields to live playback (it waits for a lull, or for dirty bands to age) so it cannot
 * starve the incremental updates it is repairing. A segment is skipped only if it still
 * hashes to what the viewer was sent: the screen may have changed in it since, and that
 * frame's blit is the first news of it.
 * While a repair frame is expected, only full-width blits are taken as that frame; anything
 * else (a fill, a one-shot text box) ends the repair and marks everything dirty.
 * The palette never restarts the stream: past 256 colours (a tour of every page and theme
 * accumulates them) a new colour takes its nearest palette entry, a shade off at most,
 * instead of flushing everything for a full frame. RESYNC likewise cannot storm: one
 * restart per 500 ms at most, the viewer's retry comes after that anyway.
 *
 * The includer supplies:
 *   mir_wire_send(p, n)   one complete F0..F7 message to the host; 0 = sent, else not sent
 *                         at all (no room: retried later, the seq is not spent)
 *   mir_redraw()          draw the whole screen again at the next frame, without blanking
 *                         it (ui_mirror_redraw: the blit hashes reset, no black fill)
 * and calls mir_frame() with each received SysEx (the bytes between F0 and F7), mir_tick()
 * from its main loop, and mir_blit()/mir_fill() from its lcd hooks. Options before the
 * #include: MIR_NAME (the HELLO answer), MIR_DATA (a section for its RAM).
 * RAM: ring 1024 + palette 512 + segment hashes 960 + MRU 48 + dirty bands 16 + state ~64
 * = ~2.6 KB, all .bss. */
#ifndef MIR_NAME
#define MIR_NAME "CAMEL GROOVE"
#endif
#ifndef MIR_DATA
#define MIR_DATA                              /* where its RAM goes (zeroed at start) */
#endif
#define MIR_VER 1u
#define MIR_H0 0x7Du
#define MIR_H1 0x4Du
#define MIR_H2 0x52u
#define MIR_GONE_MS 5000u
#define MIR_CHUNK 77u                         /* stream bytes in one DATA chunk, fastest pace:
                                               * 77 stream -> 88 pack7 -> 95 SysEx -> 32 USB-MIDI
                                               * packets -> exactly two 64-byte bulk packets.
                                               * (0.2.13's 112 B needed three bulk packets, so a
                                               * host polling once a millisecond could never take
                                               * a chunk every 2 ms: refusals, pace oscillation,
                                               * freezes on PLAY. Packet-aligned chunks settle.) */
#define MIR_CHUNK_MS 1u                       /* attempt a chunk every millisecond tick;
                                               * the wire queue's refusal is the only
                                               * throttle (0.2.27: no pace collapse) */
#define MIR_RING 1024u
#define MIR_REPAIR_FREE 768u                  /* ring room before a repair redraw is asked for */
#define MIR_BANDS 120u                        /* dirty bands of 2 rows: 20, 158 and 240 are even,
                                               * so header/main/knobs never share a band */
#define MIR_SEGS 4u                           /* segments across a band: 60x2 each, hashed */
#define MIR_MAIN_BACKLOG 224u                 /* ring busier than this: main coalesces (defer) */
#define MIR_KNOB_BACKLOG 640u                 /* header/knobs encode until the ring is this full */
enum { MIR_HELLO = 1, MIR_BYE = 2, MIR_RESYNC = 3, MIR_STATS_CMD = 4, MIR_DATA_CMD = 16, MIR_STATS_REPLY = 17 };

static int mir_wire_send(const uint8_t *p, uint32_t n);
static void mir_redraw(void);

static struct {
    uint32_t heard;                           /* the last HELLO */
    uint32_t last_send;                       /* the last DATA chunk (the rate limit) */
    uint32_t armed_t;                         /* when the repair redraw was asked for */
    uint32_t now;                             /* the last mir_tick time (blits have no clock) */
    uint32_t last_main;                       /* the last main-area blit offered (playback?) */
    uint32_t dirty_since;                     /* when the dirty bands first appeared */
    uint32_t restart_t;                       /* the last restart (RESYNC storm guard) */
    uint32_t last_main_enc;                   /* the last small main update encoded (50 ms cap) */
    uint32_t last_repair;                     /* the last repair round (rate cap in PLAY) */
    uint8_t playing;                          /* includer: sequencer playing (repair cap) */
    uint64_t dirty[2];                        /* bands the viewer may have stale (2 rows each) */
    uint16_t head, tail, used;                /* the ring, in MIR_RING */
    uint16_t pal_n;                           /* palette entries in use, 0..256 */
    uint8_t on, halt, armed, seq;
    uint32_t nonce;                           /* viewer session nonce (0.2.43) */
    uint32_t st_chunks, st_refusals, st_repairs, st_deferred;  /* cmd 17 counters, always on */
} mir MIR_DATA;
static uint8_t mir_ring[MIR_RING] MIR_DATA;
static uint16_t mir_pal[256] MIR_DATA;        /* RGB565 unswapped, as sent in 0xA6 */
static uint16_t mir_mru_col[16] MIR_DATA;     /* the last colours used, newest first: most
                                               * pixels hit here, the rest scan the palette */
static uint8_t mir_mru_idx[16] MIR_DATA;
static uint8_t mir_mru_n MIR_DATA;
static uint16_t mir_seg_hash[MIR_BANDS][MIR_SEGS] MIR_DATA;  /* what the viewer holds, per 60x2 segment */
static uint32_t mir_seg_valid[MIR_BANDS * MIR_SEGS / 32u] MIR_DATA;  /* ...and whether that is known */
#ifdef MIR_STATS
/* host/test only (never in the firmware build): what the streamer was offered, took,
 * dropped and repaired, so playback load is measured, not guessed */
static struct {
    uint32_t blits, blit_px, enc_px, strips_ok, strips_drop, bytes_enc, repairs,
        restarts, pal_full, chunks, ring_max, deferred, idx_calls, pal_approx, px_hdr, px_main, px_knob, n_hdr, n_main, n_knob, bytes_inc, bytes_rep, bytes_hdr, bytes_main, bytes_knob,
        refusals;
} mir_stats;
#define MIR_STAT(f, n) (mir_stats.f += (uint32_t)(n))
#else
#define MIR_STAT(f, n) ((void)0)
#endif

static void mir_dirty_all(void)
{
    if (!mir.dirty[0] && !mir.dirty[1])
        mir.dirty_since = mir.now;
    mir.dirty[0] = ~(uint64_t)0;
    mir.dirty[1] = ((uint64_t)1 << (MIR_BANDS - 64u)) - 1u;   /* bands 64..119, no more */
}
static void mir_dirty_rows(uint32_t y, uint32_t h)
{
    uint32_t b, b1 = (y + h - 1u) >> 1;
    if (!mir.dirty[0] && !mir.dirty[1])
        mir.dirty_since = mir.now;
    for (b = y >> 1; b <= b1; b++)
        mir.dirty[b >> 6] |= (uint64_t)1 << (b & 63u);
}
static void mir_band_done(uint32_t y)
{
    uint32_t b = y >> 1;
    mir.dirty[b >> 6] &= ~((uint64_t)1 << (b & 63u));
}

/* one stream byte into the ring: 0 = in, -1 = the ring is full */
static int mir_put(uint8_t b)
{
    if (mir.used >= MIR_RING)
        return -1;
    mir_ring[mir.tail] = b;
    if (++mir.tail >= MIR_RING)
        mir.tail = 0;
    mir.used++;
#ifdef MIR_STATS
    if (mir.used > mir_stats.ring_max)
        mir_stats.ring_max = mir.used;
#endif
    return 0;
}

/* start over: the ring flushed, 0xA7 its first byte (so the next DATA chunk starts with it),
 * the palette empty, every band dirty, encoding held until the repair redraw. The seq is not
 * reset: it counts chunks sent, and the viewer resyncs on the 0xA7, not on the seq. */
static void mir_restart(void)
{
    mir.head = mir.tail = mir.used = 0;
    mir.pal_n = 0;
    mir_mru_n = 0;
    mir.armed = 0;
    mir.halt = 1;
    mir.restart_t = mir.now;
    {   uint32_t i;
        for (i = 0; i < MIR_BANDS * MIR_SEGS / 32u; i++)
            mir_seg_valid[i] = 0;
    }
    mir.dirty[0] = mir.dirty[1] = 0;          /* dirty_all stamps dirty_since from now */
    MIR_STAT(restarts, 1);
    mir_dirty_all();
    mir_put(0xA7u);                           /* the ring was just flushed: it fits */
}

static void mir_stop(void)
{
    mir.on = 0;
    mir.halt = mir.armed = 0;
    mir.head = mir.tail = mir.used = 0;
    mir.dirty[0] = mir.dirty[1] = 0;
}

/* a colour's palette index, adding it (and its 0xA6 record) if new: -1 = the ring is full.
 * Past 256 colours the nearest entry stands in (the MRU caches the mapping): a shade off,
 * never a stream restart for one colour too many. */
static int mir_index(uint16_t c)
{
    uint32_t i;
    MIR_STAT(idx_calls, 1);
    int idx = -1;
    if (mir_mru_n && mir_mru_col[0] == c)
        return mir_mru_idx[0];                /* a run of one colour: the common case */
    for (i = 1; i < mir_mru_n; i++)
        if (mir_mru_col[i] == c) {            /* in the MRU: move it to the front */
            idx = mir_mru_idx[i];
            for (; i > 0; i--) {
                mir_mru_col[i] = mir_mru_col[i - 1u];
                mir_mru_idx[i] = mir_mru_idx[i - 1u];
            }
            mir_mru_col[0] = c;
            mir_mru_idx[0] = (uint8_t)idx;
            return idx;
        }
    for (i = 0; i < mir.pal_n; i++)
        if (mir_pal[i] == c) {
            idx = (int)i;
            break;
        }
    if (idx < 0 && mir.pal_n >= 256u) {
        uint32_t best = ~0u;
        MIR_STAT(pal_approx, 1);
        for (i = 0; i < 256u; i++) {          /* nearest in 565, green weighed as the eye does */
            int dr = (int)(c >> 11) - (int)(mir_pal[i] >> 11);
            int dg = (int)((c >> 5) & 63u) - (int)((mir_pal[i] >> 5) & 63u);
            int db = (int)(c & 31u) - (int)(mir_pal[i] & 31u);
            uint32_t d = (uint32_t)(dr * dr * 4 + dg * dg + db * db * 4);
            if (d < best) {
                best = d;
                idx = (int)i;
            }
        }
    }
    if (idx < 0) {
        idx = mir.pal_n;
        if (mir_put(0xA6u) || mir_put((uint8_t)idx) || mir_put((uint8_t)c) || mir_put((uint8_t)(c >> 8)))
            return -1;
        mir_pal[idx] = c;
        mir.pal_n++;
    }
    i = mir_mru_n < 16u ? mir_mru_n : 15u;    /* into the MRU, newest first */
    for (; i > 0; i--) {
        mir_mru_col[i] = mir_mru_col[i - 1u];
        mir_mru_idx[i] = mir_mru_idx[i - 1u];
    }
    mir_mru_col[0] = c;
    mir_mru_idx[0] = (uint8_t)idx;
    if (mir_mru_n < 16u)
        mir_mru_n++;
    return idx;
}

/* RLE out: a literal run (tag = count-1) and a repeat (tag = 127+count), -1 = ring full */
static int mir_lit(const uint8_t *buf, uint32_t n)
{
    uint32_t i;
    if (!n)
        return 0;
    if (mir_put((uint8_t)(n - 1u)))
        return -1;
    for (i = 0; i < n; i++)
        if (mir_put(buf[i]))
            return -1;
    return 0;
}
static int mir_rep(int idx, uint32_t run)
{
    return mir_put((uint8_t)(127u + run)) || mir_put((uint8_t)idx) ? -1 : 0;
}

/* one strip of a blit (px byte-swapped, stride in pixels) or, px = 0, of a fill (colour c
 * unswapped), written tentatively: 0 = in the ring, -1 = did not fit (rolled back).
 * Palette additions go in first, then the rect record; the indices are buffered (a strip
 * is at most 960 pixels, mir_rect sees to that) so the pixels are scanned once, not twice. */
static int mir_strip(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px,
                     uint32_t stride, uint16_t c)
{
    uint16_t tail0 = mir.tail, used0 = mir.used, pal0 = mir.pal_n;
    uint32_t i, j, run = 0, lit = 0, n = w * h;
    int prev = -1, rc = -1;
    uint8_t litbuf[128], idxbuf[960];
    MIR_STAT(enc_px, n);
    if (n > sizeof idxbuf || MIR_RING - mir.used < 8u) {
        MIR_STAT(strips_drop, 1);
        return -1;                            /* no room for any rect: do not even scan */
    }
    if (!px) {                                /* a fill: one colour, runs of 128 */
        int idx = mir_index(c);
        if (idx < 0)
            goto fail;
        if (mir_put(0xA5u) || mir_put((uint8_t)x) || mir_put((uint8_t)y) ||
            mir_put((uint8_t)(w - 1u)) || mir_put((uint8_t)(h - 1u)))
            goto fail;
        while (n) {
            uint32_t k = n > 128u ? 128u : n;
            if (mir_rep(idx, k))
                goto fail;
            n -= k;
        }
    } else {
        {   uint16_t prevc = 0;               /* a run of one colour skips the lookup */
            int previ = -1;
            for (j = 0; j < h; j++)           /* the scan: palette records, then indices */
                for (i = 0; i < w; i++) {
                    uint16_t sw = px[j * stride + i];
                    uint16_t c = (uint16_t)((sw >> 8) | (sw << 8));
                    int idx = c == prevc && previ >= 0 ? previ : mir_index(c);
                    if (idx < 0)
                        goto fail;
                    prevc = c;
                    previ = idx;
                    idxbuf[j * w + i] = (uint8_t)idx;
                }
        }
        if (mir_put(0xA5u) || mir_put((uint8_t)x) || mir_put((uint8_t)y) ||
            mir_put((uint8_t)(w - 1u)) || mir_put((uint8_t)(h - 1u)))
            goto fail;
        for (i = 0; i < n; i++) {             /* the RLE, runs of 3+ repeated */
            int idx = idxbuf[i];
            if (idx == prev && run < 128u) {
                run++;
                continue;
            }
            if (run >= 3u) {
                if (mir_lit(litbuf, lit) || mir_rep(prev, run))
                    goto fail;
                lit = 0;
            } else
                while (run) {                 /* 1-2 of a colour: literals */
                    litbuf[lit++] = (uint8_t)prev;
                    run--;
                    if (lit == 128u) {
                        if (mir_lit(litbuf, lit))
                            goto fail;
                        lit = 0;
                    }
                }
            prev = idx;
            run = 1;
        }
        if (run >= 3u) {
            if (mir_lit(litbuf, lit) || mir_rep(prev, run))
                goto fail;
            lit = 0;
        } else
            while (run) {
                litbuf[lit++] = (uint8_t)prev;
                run--;
                if (lit == 128u) {
                    if (mir_lit(litbuf, lit))
                        goto fail;
                    lit = 0;
                }
            }
        if (mir_lit(litbuf, lit))
            goto fail;
    }
    MIR_STAT(strips_ok, 1);
    MIR_STAT(bytes_enc, mir.used - used0);
#ifdef MIR_STATS
    if (mir.armed) mir_stats.bytes_rep += mir.used - used0;
    else {
        mir_stats.bytes_inc += mir.used - used0;
        if (y + h <= 20u) mir_stats.bytes_hdr += mir.used - used0;
        else if (y >= 158u) mir_stats.bytes_knob += mir.used - used0;
        else mir_stats.bytes_main += mir.used - used0;
    }
#endif
    return 0;
fail:
    MIR_STAT(strips_drop, 1);
    mir.tail = tail0;
    mir.used = used0;
    mir.pal_n = pal0;
    mir_mru_n = 0;                            /* it may name rolled-back palette entries */
    return rc;
}

/* a 60x2 segment's content hash (px byte-swapped at the segment, or a fill colour) */
static uint16_t mir_hash_seg(const uint16_t *px, uint32_t stride, uint16_t c)
{
    uint32_t h = 2166136261u, i, j;
    uint16_t sw = (uint16_t)((c >> 8) | (c << 8));
    for (j = 0; j < 2u; j++)                  /* two pixels a step: half the multiplies
                                               * of the per-pixel FNV, same change sense */
        for (i = 0; i < 60u; i += 2u) {
            uint32_t pair = px ? (uint32_t)px[j * stride + i] |
                                 ((uint32_t)px[j * stride + i + 1u] << 16)
                               : (uint32_t)sw | ((uint32_t)sw << 16);
            h = (h ^ pair) * 16777619u;
            h ^= h >> 13;
        }
    return (uint16_t)(h ^ (h >> 16));
}
static int mir_seg_known(uint32_t band, uint32_t seg, uint16_t hash)
{
    uint32_t k = band * MIR_SEGS + seg;
    return (mir_seg_valid[k >> 5] >> (k & 31u)) & 1u && mir_seg_hash[band][seg] == hash;
}
static void mir_seg_sent(uint32_t band, uint32_t seg, uint16_t hash)
{
    uint32_t k = band * MIR_SEGS + seg;
    mir_seg_valid[k >> 5] |= (uint32_t)1 << (k & 31u);
    mir_seg_hash[band][seg] = hash;
}
/* An incremental blit overwrites part of a segment (a playhead column, a message box's
 * last row): the viewer's segment is then neither the stored hash nor the new content
 * whole, and if the screen later returns to the stored content a repair diff would skip
 * it and leave the overwritten part stale. Invalidate every segment the blit touches;
 * a strip that lands on whole segments revalidates them (mir_rect), a repair round
 * revalidates the rest. Deferred/halted blits do not touch the viewer: no invalidation. */
static void mir_invalidate(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    uint32_t b, seg;
    for (b = y >> 1; b <= (y + h - 1u) >> 1; b++)
        for (seg = x / 60u; seg <= (x + w - 1u) / 60u; seg++) {
            uint32_t k = b * MIR_SEGS + seg;
            mir_seg_valid[k >> 5] &= ~((uint32_t)1 << (k & 31u));
        }
}

/* a full-width blit of a repair frame: diff it in 60x2 segments against what the viewer
 * holds and send only the changed segments, merged down each segment column. Segments
 * that do not fit stay dirty for the next round; the ones already sent are known by hash
 * and skipped then, so rounds always make progress and never re-send the top. Main-area
 * segments leave ring room for the knobs strip that follows in the same frame. */
static void mir_repair_rect(uint32_t y, uint32_t h, const uint16_t *px, uint32_t stride,
                            uint16_t c)
{
    uint32_t bands = h >> 1, b, seg;
    uint16_t hashes[69][MIR_SEGS];
    uint8_t mask[69];
    int main_area = y >= 20u && y < 158u;
    int knobs_dirty = 0;
    for (b = 79u; b < MIR_BANDS; b++)         /* the knobs strip's bands */
        if ((mir.dirty[b >> 6] >> (b & 63u)) & 1u)
            knobs_dirty = 1;
    for (b = 0; b < bands; b++) {
        mask[b] = 0;
        for (seg = 0; seg < MIR_SEGS; seg++) {
            const uint16_t *sp = px ? px + b * 2u * stride + seg * 60u : 0;
            hashes[b][seg] = mir_hash_seg(sp, stride, c);
            if (!mir_seg_known((y >> 1) + b, seg, hashes[b][seg]))
                mask[b] |= (uint8_t)(1u << seg);
        }
    }
    for (seg = 0; seg < MIR_SEGS; seg++) {
        b = 0;
        while (b < bands) {
            uint32_t b0, strip;
            if (!(mask[b] & (1u << seg))) {
                b++;
                continue;
            }
            b0 = b;
            while (b < bands && (mask[b] & (1u << seg)))
                b++;
            for (strip = b0; strip < b;) {    /* the run, in strips of at most 8 rows */
                uint32_t nb = b - strip > 4u ? 4u : b - strip, k;
                int rc;
                if (mir.used > (mir.now - mir.last_main < 1000u ? 448u : 640u) ||
                    (main_area && knobs_dirty && mir.used > 384u))
                    break;                    /* a repair round encodes at most 640 B
                                               * (448 while playback updates are recent:
                                               * a shorter encode block on the main loop)
                                               * (less with knobs waiting): the rest
                                               * coalesces into the next round, newest
                                               * state only, never a stale queue */
                rc = mir_strip(seg * 60u, y + strip * 2u, 60u, nb * 2u,
                               px ? px + strip * 2u * stride + seg * 60u : 0, stride, c);
                if (rc && nb > 1u) {          /* too big as it stands: one band at a time */
                    nb = 1;
                    rc = mir_strip(seg * 60u, y + strip * 2u, 60u, 2u,
                                   px ? px + strip * 2u * stride + seg * 60u : 0, stride, c);
                }
                if (rc)
                    break;
                for (k = 0; k < nb; k++) {
                    mir_seg_sent((y >> 1) + strip + k, seg, hashes[strip + k][seg]);
                    mask[strip + k] &= (uint8_t)~(1u << seg);
                }
                strip += nb;
            }
        }
    }
    for (b = 0; b < bands; b++)
        if (mask[b])
            mir_dirty_rows(y + b * 2u, 2u);
        else
            mir_band_done(y + b * 2u);
}

/* a rect in strips (at most 960 pixels, taller when narrow: fewer rect records), split
 * on 2-row band boundaries. A strip that does not fit is split in half (rows, then
 * columns) before it is dropped and its bands marked dirty, so progress never depends on
 * one big strip fitting; with the ring nearly full the rest coalesces into a repair
 * round instead of being scanned and dropped strip by strip. A strip that lands on
 * whole segments records their hashes, so a later repair diff skips them. */
static void mir_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px,
                     uint32_t stride, uint16_t c)
{
    if (mir.armed && x == 0 && w == 240u && !(y & 1u) && !(h & 1u)) {
        while (h > 138u) {                    /* a region is at most 138 rows; chunk the rest */
            mir_repair_rect(y, 138u, px, stride, c);
            y += 138u;
            h -= 138u;
            if (px)
                px += 138u * stride;
        }
        mir_repair_rect(y, h, px, stride, c);
        return;
    }
    while (h) {
        uint32_t maxrows = 960u / w, sh;
        int rc;
        if (maxrows > 16u)
            maxrows = 16u;
        if (!maxrows)
            maxrows = 1;
        sh = h < maxrows ? h : maxrows;
        if ((y & 1u) && sh > 1u)
            sh = 1;                           /* align the rest to 2-row bands */
        else if (sh > 2u && (sh & 1u))
            sh--;
        if (MIR_RING - mir.used < 96u && w * h > 512u) {
            mir_dirty_rows(y, h);             /* ring busy: coalesce, do not scan+drop */
            MIR_STAT(deferred, 1);
            return;
        }
        if ((rc = mir_strip(x, y, w, sh, px, stride, c)) == 0) {
            if (!(x % 60u) && !(w % 60u) && !(y & 1u) && !(sh & 1u)) {
                uint32_t b, seg;
                for (b = 0; b < sh / 2u; b++)
                    for (seg = x / 60u; seg < (x + w) / 60u; seg++)
                        mir_seg_sent((y >> 1) + b, seg,
                                     mir_hash_seg(px ? px + b * 2u * stride +
                                                            (seg * 60u - x) : 0, stride, c));
                if (x == 0 && w == 240u)
                    for (b = 0; b < sh / 2u; b++)
                        mir_band_done(y + b * 2u);
            }
        } else if (sh > 2u) {                 /* too big for the ring as it stands: halves */
            uint32_t h1 = sh / 2u;
            if (h1 & 1u)
                h1--;
            mir_rect(x, y, w, h1, px, stride, c);
            mir_rect(x, y + h1, w, sh - h1, px ? px + h1 * stride : 0, stride, c);
        } else if (w > 60u) {
            uint32_t hw = w / 2u;
            mir_rect(x, y, hw, sh, px, stride, c);
            mir_rect(x + hw, y, w - hw, sh, px ? px + hw : 0, stride, c);
            mir_dirty_rows(y, sh);            /* halves landed, but no whole band: repair it
                                               * whole later (the palette is warm by then) */
        } else
            mir_dirty_rows(y, sh);
        y += sh;
        h -= sh;
        if (px)
            px += sh * stride;
    }
}

/* Coalescing: with the ring busy, a main-area update defers to a segment-diff repair of
 * the newest state instead of queueing a frame that is already stale; header and knobs
 * (what a hand is moving) encode until the ring is nearly full. 1 = deferred. */
static int mir_defer(uint32_t y, uint32_t w, uint32_t h)
{
    if (y >= 20u && y < 158u) {
        mir.last_main = mir.now;
        /* small fast main updates (scope, playhead, meters) at most every
         * 50 ms: between them only the newest state is repaired in, so a
         * 60 fps redraw cannot saturate a slow host. A page change (big)
         * and the header/knobs a hand is moving are never capped. */
        if (w * h <= 8192u && mir.now != mir.last_main_enc &&
            mir.now - mir.last_main_enc < 50u) {   /* (one frame's burst goes whole) */
            MIR_STAT(deferred, 1); mir.st_deferred++;
            return 1;
        }
        if (mir.used > MIR_MAIN_BACKLOG) {
            MIR_STAT(deferred, 1); mir.st_deferred++;
            return 1;
        }
    } else if (mir.used > MIR_KNOB_BACKLOG && w * h > 1024u) {
        MIR_STAT(deferred, 1); mir.st_deferred++;
        return 1;
    }
    return 0;
}

static void mir_set_playing(int playing) { mir.playing = (uint8_t)(playing != 0); }

static void mir_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px,
                     uint32_t stride)
{
    if (!mir.on || !w || !h || x >= 240u || y >= 240u)
        return;
    if (x + w > 240u)
        w = 240u - x;
    if (y + h > 240u)
        h = 240u - y;
    MIR_STAT(blits, 1);
    MIR_STAT(blit_px, w * h);
#ifdef MIR_STATS
    if (y + h <= 20u) { mir_stats.px_hdr += w * h; mir_stats.n_hdr++; }
    else if (y >= 158u) { mir_stats.px_knob += w * h; mir_stats.n_knob++; }
    else { mir_stats.px_main += w * h; mir_stats.n_main++; }
#endif
    if (mir.halt) {
        mir_dirty_rows(y, h);
        return;
    }
    if (mir.armed && !(x == 0 && w == 240u)) {
        mir.armed = 0;                        /* not the repair frame: everything is suspect */
        mir_dirty_all();
    }
    if (!mir.armed && mir_defer(y, w, h)) {
        mir_dirty_rows(y, h);
        return;
    }
    if (!mir.armed)
        mir_invalidate(x, y, w, h);
    if (!mir.armed && y >= 20u && y < 158u) {
        mir.last_main = mir.now;              /* incremental main updates only: a repair
                                               * frame must not look like playback */
        if (w * h <= 8192u)
            mir.last_main_enc = mir.now;
    }
    mir_rect(x, y, w, h, px, stride, 0);
    if (mir.armed && y + h >= 240u)
        mir.armed = 0;                        /* the knobs strip ends the repair frame */
}

static void mir_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    if (!mir.on || !w || !h || x >= 240u || y >= 240u)
        return;
    if (x + w > 240u)
        w = 240u - x;
    if (y + h > 240u)
        h = 240u - y;
    if (mir.halt) {
        mir_dirty_rows(y, h);
        return;
    }
    if (mir.armed) {                          /* a fill is never part of the repair frame */
        mir.armed = 0;
        mir_dirty_all();
    }
    if (mir_defer(y, w, h)) {
        mir_dirty_rows(y, h);
        return;
    }
    mir_invalidate(x, y, w, h);
    mir_rect(x, y, w, h, 0, 0, c);
}

/* 8-to-7, LSB first (ota.c's pack7, its own copy: the host and the test have no ota.c) */
static uint32_t mir_pack7(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 8u;
        while (nb >= 7u) {
            out[o++] = (uint8_t)(acc & 0x7Fu);
            acc >>= 7;
            nb -= 7u;
        }
    }
    if (nb)
        out[o++] = (uint8_t)(acc & 0x7Fu);
    return o;
}

static void mir_hello(void)
{
    uint8_t f[8 + sizeof MIR_NAME];
    uint32_t n = 0, i;
    f[n++] = 0xF0;
    f[n++] = MIR_H0;
    f[n++] = MIR_H1;
    f[n++] = MIR_H2;
    f[n++] = MIR_HELLO;
    f[n++] = MIR_VER;
    for (i = 0; MIR_NAME[i]; i++)
        f[n++] = (uint8_t)MIR_NAME[i] & 0x7Fu;
    f[n++] = 0xF7;
    mir_wire_send(f, n);                      /* no room: the viewer's next HELLO asks again */
}

static void mir_tick(uint32_t now)
{
    mir.now = now;
    if (!mir.on)
        return;
    if (now - mir.heard > MIR_GONE_MS) {
        mir_stop();
        return;
    }
    if (mir.armed && now - mir.armed_t > 250u) {
        mir.armed = 0;                        /* the repair frame never came whole */
        mir_dirty_all();
    }
    /* 0.2.27: always the full 77 B chunk, attempted every millisecond
     * tick; a refusal (the USB queue still holds the queued chunks) is
     * retried at the next tick and never shrinks the chunk or stretches
     * the interval -- that pace collapse is what froze PLAY on a host
     * whose bulk transfers take a few ms to complete (see the header).
     * A partial chunk waits until it is worth a bulk packet or 4 ms
     * have passed, so a trickle does not spend a transfer per byte. */
    if (mir.used && (int32_t)(now - mir.last_send) >= (int32_t)MIR_CHUNK_MS &&
        (mir.used >= 35u || (int32_t)(now - mir.last_send) >= 4)) {
        uint8_t raw[MIR_CHUNK + 48u], f[8 + ((MIR_CHUNK + 48u) * 8u + 6u) / 7u];
        uint32_t n = mir.used > MIR_CHUNK ? MIR_CHUNK : mir.used, i, head = mir.head, m = 0;
        while (mir.used > n && n < MIR_CHUNK + 48u &&
               mir_ring[(head + n) % MIR_RING] == 0xA7u)
            n++;                              /* the next chunk must not start with a data
                                               * 0xA7: only a restart chunk starts with it.
                                               * A run of them (palette entry 167 is A6 A7
                                               * A7 A7) is taken whole into this chunk:
                                               * shortening by one would still leave the
                                               * next chunk starting with 0xA7 data, and
                                               * the viewer would reset its palette. */
        for (i = 0; i < n; i++) {
            raw[i] = mir_ring[head];
            if (++head >= MIR_RING)
                head = 0;
        }
        f[m++] = 0xF0;
        f[m++] = MIR_H0;
        f[m++] = MIR_H1;
        f[m++] = MIR_H2;
        f[m++] = MIR_DATA_CMD;
        f[m++] = mir.seq;
        m += mir_pack7(raw, n, f + m);
        f[m++] = 0xF7;
        if (mir_wire_send(f, m) == 0) {
            mir.head = (uint16_t)head;
            mir.used = (uint16_t)(mir.used - n);
            mir.seq = (uint8_t)((mir.seq + 1u) & 127u);
            MIR_STAT(chunks, 1);
            mir.st_chunks++;
        } else {                              /* the host has not drained the queue yet:
                                               * retry next tick, seq intact, no collapse */
            MIR_STAT(refusals, 1);
            mir.st_refusals++;
        }
        mir.last_send = now;
    }
    /* Repair yields to live playback: while incremental main-area updates keep arriving
     * (a playhead step every ~120 ms) it waits for a lull, or for the dirty bands to age
     * past 600 ms, so repair rounds cannot fill the ring, make the next step defer, and
     * sustain themselves. A restart (halt) repairs at once; a static screen (no main
     * updates for 100 ms) converges round after round without waiting. */
    /* Repair rounds are rate-capped while the sequencer plays (0.2.27:
     * with 1 ms chunks the ring drains fast and uncapped rounds stormed
     * -- 48/s, each re-hashing whole regions on the main loop and
     * re-sending segments the next playhead step invalidates; the
     * incremental stream carries PLAY, repair only mops up). A restart
     * (halt) and a static screen still converge round after round. */
    if ((mir.dirty[0] | mir.dirty[1]) && !mir.armed && MIR_RING - mir.used >= MIR_REPAIR_FREE &&
        (mir.halt || ((now - mir.last_main > 100u || now - mir.dirty_since > 600u) &&
                      (!mir.playing || now - mir.last_repair >= 250u)))) {
        mir.halt = 0;
        mir.armed = 1;
        mir.armed_t = now;
        mir.last_repair = now;
        mir.dirty_since = now;                /* serviced: the age clock starts over */
        MIR_STAT(repairs, 1);
        mir.st_repairs++;
        mir_redraw();
    }
}

/* cmd 17: the counters as ASCII, so the viewer page can show them and a
 * stutter report carries device-side numbers (refusals climbing fast =
 * the host drains slowly; repairs/deferred climbing = the picture is
 * coalescing; ring near 1024 = backlog). No printf: six small numbers. */
static void mir_stats_reply(void)
{
    uint8_t f[96];
    uint32_t n = 0, i;
    static const char *const tag[6] = { "CH ", " RF ", " RP ", " DF ", " RG ", " PL " };
    uint32_t val[6];
    val[0] = mir.st_chunks; val[1] = mir.st_refusals; val[2] = mir.st_repairs;
    val[3] = mir.st_deferred; val[4] = mir.used; val[5] = mir.pal_n;
    f[n++] = 0xF0; f[n++] = MIR_H0; f[n++] = MIR_H1; f[n++] = MIR_H2;
    f[n++] = MIR_STATS_REPLY;
    for (i = 0; i < 6u; i++) {
        const char *t = tag[i];
        uint32_t v = val[i];
        char dig[10];
        uint32_t d = 0;
        while (*t)
            f[n++] = (uint8_t)*t++;
        do { dig[d++] = (char)('0' + v % 10u); v /= 10u; } while (v);
        while (d)
            f[n++] = (uint8_t)dig[--d];
    }
    f[n++] = 0xF7;
    mir_wire_send(f, n);                      /* no room: the viewer asks again in 2 s */
}

/* a received SysEx (between F0 and F7): 1 if it was the viewer's */
static int mir_frame(const uint8_t *p, uint32_t n, uint32_t now)
{
    if (n < 4u || p[0] != MIR_H0 || p[1] != MIR_H1 || p[2] != MIR_H2)
        return 0;
    mir.now = now;
    switch (p[3]) {
    case MIR_HELLO: {
        /* 0.2.43 reconnect: HELLO carries a viewer session nonce
         * (bytes after the version). A new nonce -- page reload, port
         * change, a second viewer -- restarts the stream even while
         * mir.on, instead of the new viewer staring at a stale
         * incremental stream. Old viewers (no nonce) keep the old
         * behaviour. The 2 s HELLO repeats the same nonce. */
        uint32_t nonce = 0;
        int fresh;
        if (n >= 9u)
            nonce = (uint32_t)(p[5] & 0x7Fu) | ((uint32_t)(p[6] & 0x7Fu) << 7) |
                    ((uint32_t)(p[7] & 0x7Fu) << 14) | ((uint32_t)(p[8] & 0x7Fu) << 21);
        fresh = !mir.on || (nonce && nonce != mir.nonce);
        if (nonce)
            mir.nonce = nonce;
        if (fresh) {                          /* a new viewer: the whole screen, from 0xA7 */
            mir.on = 1;
            mir.seq = 0;
            mir.st_chunks = mir.st_refusals = mir.st_repairs = mir.st_deferred = 0;
            mir.last_main_enc = 0;
            mir.last_send = now - MIR_CHUNK_MS;
            mir_restart();
        }
        }
        mir.heard = now;
        mir_hello();
        break;
    case MIR_BYE:
        mir_stop();
        break;
    case MIR_STATS_CMD:
        if (mir.on)
            mir_stats_reply();
        break;
    case MIR_RESYNC:
        /* one restart per 500 ms: a viewer that lost the stream retries after ~600 ms,
         * and a restart already streaming its full frame must not be flushed by the
         * retry that was queued before its 0xA7 chunk arrived */
        if (mir.on && now - mir.restart_t >= 500u)
            mir_restart();
        break;
    default:
        break;
    }
    return 1;
}
