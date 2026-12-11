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
 *   device -> viewer   1 HELLO ver=1, name   "CAMEL GROOVE <version>", ASCII to the F7
 *                      16 DATA seq, pack7(stream)   seq 0..127 cyclic; <= 112 stream bytes a chunk,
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
 * chunk must start with 0xA7 only for a restart: mir_tick shortens a chunk by a byte rather
 * than let the next one start with a 0xA7 that is really stream data (a palette index, say).
 * (Chunks already handed to the USB queue cannot be taken back; the viewer ignores those
 * too, they do not start with 0xA7.)
 *
 * How it fits: the UI already redraws in three regions (header, main, knobs) and only what
 * changed (ui.c's blit hashes), so the lcd hooks encode each blit/fill as it happens, in
 * strips of at most 4 rows, into a 1536-byte ring; mir_tick sends one DATA chunk every 3 ms
 * (~37 KB/s of stream: a full frame is 13-21 KB, a playhead step a few hundred bytes). A
 * strip that does not fit the ring is dropped whole (tentative write, rolled back) and its
 * 2-row bands are marked dirty; when the ring has drained enough, mir_redraw() forces the
 * UI to draw all three regions again and the encoder takes only the dirty bands from that
 * frame, so each repair round fills the ring with bands the viewer still needs and the
 * screen converges band by band instead of re-sending the top and starving the bottom. A
 * clean band is skipped only if its content still hashes to what the viewer was sent: the
 * screen may have changed in a band since it was repaired, and that frame's blit is the
 * first news of it.
 * While a repair frame is expected, only full-width blits are taken as that frame; anything
 * else (a fill, a one-shot text box) ends the repair and marks everything dirty.
 *
 * The includer supplies:
 *   mir_wire_send(p, n)   one complete F0..F7 message to the host; 0 = sent, else not sent
 *                         at all (no room: retried later, the seq is not spent)
 *   mir_redraw()          draw the whole screen again at the next frame, without blanking
 *                         it (ui_mirror_redraw: the blit hashes reset, no black fill)
 * and calls mir_frame() with each received SysEx (the bytes between F0 and F7), mir_tick()
 * from its main loop, and mir_blit()/mir_fill() from its lcd hooks. Options before the
 * #include: MIR_NAME (the HELLO answer), MIR_DATA (a section for its RAM).
 * RAM: ring 1536 + palette 512 + band hashes 240 + MRU 48 + dirty bands 16 + state ~40
 * = ~2.4 KB,
 * all .bss (the pool's spare above its 8 KiB floor is only ~1.2 KB; .bss had ~2.9 KB free). */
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
#define MIR_CHUNK 112u                        /* stream bytes in one DATA chunk */
#define MIR_RING 1536u
#define MIR_REPAIR_FREE 640u                  /* ring room before a repair redraw is asked for:
                                               * a 2-row strip is at most ~490 stream bytes, so
                                               * a round always lands at least one whole band */
#define MIR_BANDS 120u                        /* dirty bands of 2 rows: 20, 158 and 240 are even,
                                               * so header/main/knobs never share a band */
enum { MIR_HELLO = 1, MIR_BYE = 2, MIR_RESYNC = 3, MIR_DATA_CMD = 16 };

static int mir_wire_send(const uint8_t *p, uint32_t n);
static void mir_redraw(void);

static struct {
    uint32_t heard;                           /* the last HELLO */
    uint32_t last_send;                       /* the last DATA chunk (the 3 ms rate limit) */
    uint32_t armed_t;                         /* when the repair redraw was asked for */
    uint64_t dirty[2];                        /* bands the viewer may have stale (2 rows each) */
    uint16_t head, tail, used;                /* the ring, in MIR_RING */
    uint16_t pal_n;                           /* palette entries in use, 0..256 */
    uint8_t on, halt, armed, seq;
} mir MIR_DATA;
static uint8_t mir_ring[MIR_RING] MIR_DATA;
static uint16_t mir_pal[256] MIR_DATA;        /* RGB565 unswapped, as sent in 0xA6 */
static uint16_t mir_mru_col[16] MIR_DATA;     /* the last colours used, newest first: most
                                               * pixels hit here, the rest scan the palette */
static uint8_t mir_mru_idx[16] MIR_DATA;
static uint8_t mir_mru_n MIR_DATA;
static uint16_t mir_band_hash[MIR_BANDS] MIR_DATA;   /* what the viewer holds, per 2-row band */

static void mir_dirty_all(void)
{
    mir.dirty[0] = ~(uint64_t)0;
    mir.dirty[1] = ((uint64_t)1 << (MIR_BANDS - 64u)) - 1u;   /* bands 64..119, no more */
}
static void mir_dirty_rows(uint32_t y, uint32_t h)
{
    uint32_t b, b1 = (y + h - 1u) >> 1;
    for (b = y >> 1; b <= b1; b++)
        mir.dirty[b >> 6] |= (uint64_t)1 << (b & 63u);
}
static int mir_band_dirty(uint32_t y)         /* the 2-row band starting at even y */
{
    uint32_t b = y >> 1;
    return (int)((mir.dirty[b >> 6] >> (b & 63u)) & 1u);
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

/* a colour's palette index, adding it (and its 0xA6 record) if new: -1 = the ring is full,
 * -2 = the palette is full (256 colours: the caller restarts the stream) */
static int mir_index(uint16_t c)
{
    uint32_t i;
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
    if (idx < 0) {
        if (mir.pal_n >= 256u)
            return -2;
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
 * unswapped), written tentatively: 0 = in the ring, -1 = did not fit (rolled back),
 * -2 = the palette filled (rolled back; the caller restarts). Palette additions go in first,
 * then the rect record: two passes over the pixels, so no index buffer is needed. */
static int mir_strip(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px,
                     uint32_t stride, uint16_t c)
{
    uint16_t tail0 = mir.tail, used0 = mir.used, pal0 = mir.pal_n;
    uint32_t i, j, run = 0, lit = 0;
    int idx, prev = -1, rc;
    uint8_t litbuf[128];
    if (MIR_RING - mir.used < 8u)
        return -1;                            /* no room for any rect: do not even scan */
    if (!px) {                                /* pass 1, a fill: one colour */
        rc = mir_index(c);
        if (rc < 0)
            goto fail;
    } else
        for (j = 0; j < h; j++)               /* pass 1: every colour in the palette */
            for (i = 0; i < w; i++) {
                uint16_t sw = px[j * stride + i];
                rc = mir_index((uint16_t)((sw >> 8) | (sw << 8)));
                if (rc < 0)
                    goto fail;
            }
    if (mir_put(0xA5u) || mir_put((uint8_t)x) || mir_put((uint8_t)y) ||
        mir_put((uint8_t)(w - 1u)) || mir_put((uint8_t)(h - 1u))) {
        rc = -1;
        goto fail;
    }
    for (j = 0; j < h; j++)                  /* pass 2: the RLE, runs of 3+ repeated */
        for (i = 0; i < w; i++) {
            uint16_t sw = px ? px[j * stride + i] : (uint16_t)((c >> 8) | (c << 8));
            idx = mir_index((uint16_t)((sw >> 8) | (sw << 8)));   /* in the palette: cannot fail */
            if (idx == prev && run < 128u) {
                run++;
                continue;
            }
            if (run >= 3u) {
                if (mir_lit(litbuf, lit) || mir_rep(prev, run))
                    goto full;
                lit = 0;
            } else
                while (run) {                 /* 1-2 of a colour: literals */
                    litbuf[lit++] = (uint8_t)prev;
                    run--;
                    if (lit == 128u) {
                        if (mir_lit(litbuf, lit))
                            goto full;
                        lit = 0;
                    }
                }
            prev = idx;
            run = 1;
        }
    if (run >= 3u) {
        if (mir_lit(litbuf, lit) || mir_rep(prev, run))
            goto full;
        lit = 0;
    } else
        while (run) {
            litbuf[lit++] = (uint8_t)prev;
            run--;
            if (lit == 128u) {
                if (mir_lit(litbuf, lit))
                    goto full;
                lit = 0;
            }
        }
    if (mir_lit(litbuf, lit))
        goto full;
    return 0;
full:
    rc = -1;
fail:
    mir.tail = tail0;
    mir.used = used0;
    mir.pal_n = pal0;
    mir_mru_n = 0;                            /* it may name rolled-back palette entries */
    return rc;
}

/* a 2-row band's content hash (px byte-swapped at the band's first row, or a fill colour) */
static uint16_t mir_hash_band(const uint16_t *px, uint32_t stride, uint16_t c)
{
    uint32_t h = 2166136261u, i, j;
    uint16_t sw = (uint16_t)((c >> 8) | (c << 8));
    for (j = 0; j < 2u; j++)
        for (i = 0; i < 240u; i++)
            h = (h ^ (px ? px[j * stride + i] : sw)) * 16777619u;
    return (uint16_t)(h ^ (h >> 16));
}

/* a rect in strips of at most 4 rows, split on 2-row band boundaries. In a repair frame only
 * dirty bands are taken (clean ones are already right on the viewer); a strip that does not
 * fit is split in half (rows, then columns) before it is dropped and its bands marked dirty,
 * so progress never depends on one big strip fitting. A full-width strip that lands clears
 * its bands: the viewer has that content whole. */
static void mir_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px,
                     uint32_t stride, uint16_t c)
{
    while (h) {
        uint32_t sh = 4u - (y & 3u);
        int rc;
        if (sh > h)
            sh = h;
        if (mir.armed && x == 0 && w == 240u && !(y & 1u) && (sh == 2u || sh == 4u) &&
            !mir_band_dirty(y) && mir_band_hash[y >> 1] == mir_hash_band(px, stride, c) &&
            (sh < 4u || (!mir_band_dirty(y + 2u) &&
                         mir_band_hash[(y + 2u) >> 1] ==
                             mir_hash_band(px ? px + 2u * stride : 0, stride, c)))) {
            /* clean bands of the repair frame, unchanged since the viewer got them: skip */
        } else if ((rc = mir_strip(x, y, w, sh, px, stride, c)) == 0) {
            if (x == 0 && w == 240u && !(y & 1u)) {
                if (sh >= 2u) {
                    mir_band_done(y);
                    mir_band_hash[y >> 1] = mir_hash_band(px, stride, c);
                }
                if (sh >= 4u) {
                    mir_band_done(y + 2u);
                    mir_band_hash[(y + 2u) >> 1] =
                        mir_hash_band(px ? px + 2u * stride : 0, stride, c);
                }
            }
        } else if (rc == -2) {
            mir_restart();                    /* palette full: flush, 0xA7, redraw all */
            return;
        } else if (sh > 2u) {                 /* too big for the ring as it stands: halves */
            mir_rect(x, y, w, 2u, px, stride, c);
            if (mir.halt)
                return;
            mir_rect(x, y + 2u, w, sh - 2u, px ? px + 2u * stride : 0, stride, c);
            if (mir.halt)
                return;
        } else if (w > 60u) {
            uint32_t hw = w / 2u;
            mir_rect(x, y, hw, sh, px, stride, c);
            if (mir.halt)
                return;
            mir_rect(x + hw, y, w - hw, sh, px ? px + hw : 0, stride, c);
            if (mir.halt)
                return;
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

static void mir_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px,
                     uint32_t stride)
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
    if (mir.armed && !(x == 0 && w == 240u)) {
        mir.armed = 0;                        /* not the repair frame: everything is suspect */
        mir_dirty_all();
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
    if (mir.used && (int32_t)(now - mir.last_send) >= 3) {
        uint8_t raw[MIR_CHUNK], f[8 + (MIR_CHUNK * 8u + 6u) / 7u];
        uint32_t n = mir.used > MIR_CHUNK ? MIR_CHUNK : mir.used, i, head = mir.head, m = 0;
        if (mir.used > n && mir_ring[(head + n) % MIR_RING] == 0xA7u)
            n--;                              /* the next chunk must not start with a data
                                               * 0xA7: only a restart chunk starts with it */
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
        }
        mir.last_send = now;                  /* sent or refused: the next try in 3 ms */
    }
    if ((mir.dirty[0] | mir.dirty[1]) && !mir.armed && MIR_RING - mir.used >= MIR_REPAIR_FREE) {
        mir.halt = 0;
        mir.armed = 1;
        mir.armed_t = now;
        mir_redraw();
    }
}

/* a received SysEx (between F0 and F7): 1 if it was the viewer's */
static int mir_frame(const uint8_t *p, uint32_t n, uint32_t now)
{
    if (n < 4u || p[0] != MIR_H0 || p[1] != MIR_H1 || p[2] != MIR_H2)
        return 0;
    switch (p[3]) {
    case MIR_HELLO:
        if (!mir.on) {                        /* a new viewer: the whole screen, from 0xA7 */
            mir.on = 1;
            mir.seq = 0;
            mir.last_send = now - 3u;
            mir_restart();
        }
        mir.heard = now;
        mir_hello();
        break;
    case MIR_BYE:
        mir_stop();
        break;
    case MIR_RESYNC:
        if (mir.on)
            mir_restart();
        break;
    default:
        break;
    }
    return 1;
}
