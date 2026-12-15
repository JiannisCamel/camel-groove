/* SPDX-License-Identifier: GPL-3.0-only */
/* Screen mirroring: the FM-1's 240x240 panel, streamed to a viewer page on the computer over
 * USB-MIDI SysEx, so the screen can be seen large (and read by the computer's tools) while
 * playing. Like announce.c (the screen as text), nothing is built or sent while no viewer
 * listens: the lcd hooks below cost one flag check, and a DAW on the same port never sees a
 * byte. The viewer is web/mirror (its parser is the other half of this protocol).
 *
 * SysEx, F0 7D 4D 52 cmd ... F7 ("MR"; announce is "SR", the editor and backup have their own):
 *   viewer -> device   1 HELLO ver       listen (again every ~2 s: a viewer not heard for 5 s is gone);
 *                                        ver=2 (0.2.48) understands the 0xA8 rect below, ver=1
 *                                        (an old viewer page) is sent the old 0xA5 rects only
 *                      2 BYE             stop
 *                      3 RESYNC          the stream was lost: start over (below)
 *                      4 STATS           answer with the counters (below)
 *   device -> viewer   1 HELLO ver=3, name   "CAMEL GROOVE <version>", ASCII to the F7
 *                      17 STATS, ASCII   "CH n RF n RP n DF n RG n PL n" (chunks sent,
 *                                        refusals, repair rounds, deferred blits,
 *                                        ring bytes now, palette entries)
 *                      18 PAGE           a page change is coming (0.2.48): the viewer
 *                                        holds presentation until the stream goes
 *                                        quiet (~60 ms) or ~350 ms pass, then shows
 *                                        the whole page at once instead of strips.
 *                                        An old viewer ignores the unknown cmd.
 *                      16 DATA seq, pack7(stream)   seq 0..127 cyclic; <= 112 stream bytes a chunk
 *                                                   (a few more to swallow a 0xA7 run, below),
 *                                                   each chunk pack7 on its own (never split a
 *                                                   pack7 group between chunks)
 * The binary stream is records, cut anywhere between DATA chunks (the viewer reassembles; a
 * seq gap makes it ask for RESYNC):
 *   0xA5 x y w-1 h-1 <RLE>   a rect, row-major, exactly w*h pixels, strictly inside 240x240.
 *                             RLE tokens: tag < 128 = a literal run of tag+1 palette indices
 *                             following; tag >= 128 = the next index repeated tag-127 times
 *                             (so a run is at most 128 pixels either way). Sent only to a
 *                             ver=1 viewer (0.2.48 keeps both encoder paths).
 *   0xA8 x y w-1 h-1 <tok>   the same rect for a ver>=2 viewer (0.2.48). A token tag is
 *                             2 bits of type over 6 bits of length-1 (1..64 pixels):
 *                               0 lit4: ceil(len/2) bytes of nibbles, high first, each a
 *                                 position 0..15 in a 16-entry move-to-front table of
 *                                 palette indices; every pixel moves its index to the
 *                                 front, on both sides, in stream order.
 *                               1 rep: one palette index byte, repeated len times; the
 *                                 index moves to the MTF front (inserted if absent,
 *                                 the 16th entry falling off).
 *                               2 copy: no payload; len pixels copied from the row above
 *                                 the destination, pixel by pixel (so a copy may cross
 *                                 a row boundary; the encoder only emits it where the
 *                                 row above is inside the same rect). The MTF table is
 *                                 NOT updated by a copy.
 *                               3 lit8: len palette index bytes, each moving to the MTF
 *                                 front in order (this is how a new index enters it).
 *                             The MTF table resets to 0,1,...,15 at every 0xA7, exactly
 *                             as the palette does, and is updated only by emitted
 *                             tokens: a strip that does not fit the ring is rolled
 *                             back whole and leaves the table untouched (the encoder
 *                             works on a local copy and commits it only on success),
 *                             so encoder and viewer tables can never drift apart.
 *   0xA9 x y w-1 h-1 <tok>   the same rect for a ver>=3 viewer (0.2.49). A token tag is
 *                             3 bits of type over 5 bits of length-1 (1..32 pixels):
 *                             types 0-3 are 0xA8's lit4/rep/copy/lit8 with the shorter
 *                             length, and type 4 is lz: two payload bytes, a distance
 *                             back into this same rect (dist-1, little-endian, 1..959),
 *                             copied pixel by pixel from the pixels already decoded
 *                             (overlap allowed, as in any LZ77). The MTF table is NOT
 *                             updated by an lz token, exactly as for copy. A ver>=3
 *                             viewer also gets near-colour snapping in the palette
 *                             (a new colour within a shade of an existing entry --
 *                             weighted 565 distance <= 8, at most ~9/255 a channel --
 *                             takes that entry instead of a new one: anti-aliased
 *                             fringes and gradients collapse into runs and copies).
 *   0xA6 idx lo hi            palette entry idx = RGB565 (unswapped, little-endian). The palette
 *                             holds 256 entries, indices stable until a reset; an entry is
 *                             always sent before a rect uses its index.
 *   0xA7                      palette reset: every entry black again, indices start over,
 *                             and the 0xA8 MTF table resets to 0,1,...,15.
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
 * (a scope, a playhead) encode at most every 33 ms, the newest state
 * winning through the segment-diff repair. Nothing stale is ever queued
 * for seconds: the ring holds at most ~0.64 KB of repair plus the
 * header/knobs reserve, whatever the host does. Diagnostics: the viewer
 * asks cmd 4 every 2 s and the device answers cmd 17 with ASCII counters
 * (chunks, refusals, repairs, deferred, ring, palette), shown on the
 * viewer page, so a stutter report carries numbers from both ends.
 * 0.2.46: PLAY still stuttered on the real device (2026-12-14), in bursts.
 * The caps above were the burst: small main updates at most every 50 ms
 * (20 fps for the playhead/scope), and while playing a repair round at
 * most every 250 ms, only after a 100 ms lull or 600 ms of dirty age, so
 * deferred segments waited and the picture jumped. Now: small main cap
 * 33 ms (~30 fps), repair while playing every 100 ms (dirty age 250 ms,
 * lull 50 ms), mir_tick may send a second chunk in the same tick while
 * the ring backlog is over 224 B after the first (the wire queue's
 * 64-packet refusal still bounds what queues ahead of MIDI; a refusal is
 * retried next tick as before), and a partial chunk waits 2 ms, not 4.
 * No new RAM, no protocol change; sound and functions untouched.
 * 0.2.47: 0.2.46 was much better on the device (54-86 fps) but a page
 * change still crawled and the picture felt unstable: a whole new page
 * is kilobytes of changed segments, yet repair encoded at most
 * 448-640 B a round and rounds while playing were capped 100 ms apart
 * after a 50 ms lull / 250 ms dirty age -- ~5 KB/s of supply, so the
 * old page lingered in strips for well over a second (host model:
 * 1812 ms to converge, >5% stale for 1780 ms). Now a large change
 * (24k+ pixels offered within 64 ms, or 32+ dirty bands off PLAY) enters a
 * burst: repair rounds start as soon as the ring has 384 B free (no
 * lull/age/playing cap), each round may encode up to 896 B, up to
 * four chunks may leave in one tick while the backlog is over 77 B
 * (the wire queue's refusal still bounds what queues ahead of MIDI),
 * and small main updates defer until the page has landed (newest
 * state repaired in, never queued stale). The burst extends while
 * 16+ bands stay dirty and ends when the screen has converged, with
 * a hard 1.5 s cap from the trigger: playback load alone must never
 * keep the burst (and its repair rate) alive indefinitely.
 * +16 B state, no protocol change; sound and functions untouched.
 *
 * 0.2.48: the 0.2.47 burst almost never triggered on the real device,
 * especially in PLAY: mir_offered only counted rects of 4096+ pixels
 * and wanted 24576 px in 64 ms, but ui.c sends the main area in
 * 240x6 blits (1440 px, ignored) and header+knobs total 24480 px --
 * under the threshold; the dirty-bands path excluded PLAY. The host
 * sim blitted whole regions, so it showed 0.6 s where the real UI
 * (page change during PLAY) still had 12122 stale pixels at 1.6 s.
 * Now ui.c says so explicitly: mir_page_change() from
 * page_transition_cleanup, before the draw, starts the burst and sends
 * cmd 18 so the viewer holds presentation and shows the page whole.
 * The offered-pixels heuristic stays only as a secondary trigger for
 * large non-page changes; dirty>=32 bands must NOT open the burst in
 * PLAY (a deferred playhead column alone is 69 dirty bands).
 * Measured on the real setup, the host drains only 6.3-9.5 KB/s
 * of stream (82-124 chunks/s) while PLAY demanded ~13-15.8 KB/s and a
 * page change 12.8-19.3 KB (1.35-3.06 s at that drain); literal indices
 * and their tags were 67-71% of the stream, a PLAY step's rect alone was
 * ~1971 B (it cannot fit the 1024 B ring whole), and repair sweeps of
 * 2.9-3.6 KB stole the drain from the incremental updates. So the stream
 * itself shrinks: the 0xA8 rect above (row-copy + lit4-MTF tokens,
 * measured -29..-40% on a page change and -33% on PLAY against 0xA5 on
 * the same content), ui.c's changed-column blocks narrow 8 px -> 4 px
 * (a PLAY step's rect ~17% smaller again), and repair while playing is
 * paced to at most 224 B encoded per round (448 B while 32+ bands are
 * dirty, a page still landing after its burst) and a round at most
 * every 200 ms outside a burst, so it mops up without stealing the drain;
 * stale segments converge at the stop or in the next burst. In a burst
 * repair strips may be 8 bands tall (16 rows, still 960 pixels), so the
 * row-copy has more rows to copy from while a page lands. The small-main
 * cap stays 33 ms: 50 ms read as bursts on the device in 0.2.46, and the
 * cheaper stream is the lever that does not regress that. +16 B of MTF
 * table and ~180 B of ui.c column hashes; sound and functions untouched.
 *
 * 0.2.49: 0.2.48 was much better on the device but still laggy: at the
 * measured 6.3-9.5 KB/s drain a page is 8-11 KB (0.9-1.7 s), the ring
 * and wire queues held 47-142 ms of picture ahead of a knob turn, the
 * viewer's presentation hold added exactly 350 ms to a saturated page
 * change, and a page still landing at the burst's 1.5 s hard cap fell
 * to 2.24 KB/s of repair supply. Measured on 30 real UI screens
 * (scenario screenshots, repair-shaped strips): the 0xA9 lz token
 * (back-reference into the same rect, hash-bucket search, +512 B) and
 * near-colour snapping together take a full frame 9042 -> ~7100 B
 * (-21%, snap error at most ~9/255 a channel, mean ~1.3). Queue
 * targets shrink (main backlog 224 -> 112 B, repair fill 896/448 ->
 * 512/256 B, wire bound 32 -> 16 packets: 16-61 ms less queue ahead
 * of a knob), repair while playing is 112 B every 100 ms (224 B while
 * a page lands: same drain share, smoother tail), the burst's repair
 * supply now runs until the page converges (3 s cap) while the
 * small-main deferral still ends at 1.5 s, the viewer hold is
 * 180/30 ms, and a backlog of 161+ B leaves in one 161 B chunk (four
 * bulk packets): if the host bottleneck is per SysEx message that
 * doubles throughput, if per bulk packet it changes nothing but the
 * message rate -- the viewer's chunks/s and chunkBytesAvg in the next
 * device test say which. Clock waits behind at most one chunk, so a
 * big chunk can delay it 16-24 ms at the measured drain; big chunks
 * only leave while a backlog exists. Sound/functions untouched.
 *
 * 0.2.50: on the device a steady screen and PLAY alone were smooth,
 * but changing page during PLAY stuck the two pages together until
 * STOP. The viewer hold (180 ms) presented a page that needs
 * 0.7-1.4 s to arrive, in strips over the old one; the small-main
 * deferral ended at 1.5 s (or at dirty<16, which clears at encode
 * time, not delivery) while the page still landed, so meters/scope/
 * playhead stole ring room and drain and invalidated segments the
 * repair was sending. Now a landing page has absolute priority:
 * small updates in every region defer until it has landed (dirty
 * converged AND ring drained, 3 s cap), repair fills the ring to
 * 768 B in a burst, and cmd 19 LANDED tells the viewer to present
 * the whole new page at once (viewer holds the old page whole until
 * then, quiet 120 ms / max 2.5 s fallback).
 *
 * How it fits: the UI redraws in three regions (header, main, knobs) and sends only the
 * rectangles that changed (ui.c's row/column hashes: a playhead step is its old and new
 * columns, a knob detent its arc and value), so the lcd hooks encode each blit/fill as it
 * happens, in strips, into a 1024-byte ring; mir_tick attempts a DATA chunk every 1 ms, and a
 * second in the same tick while the backlog is over 224 B (~77-154 KB/s of
 * stream: a full frame is 13-25 KB, a playhead step well under 1 KB). A
 * chunk is 180 USB bytes and the SysEx queue sits ahead of MIDI notes/clock, so the rate
 * is bounded by clock jitter, not the wire: mir_wire_send refuses while the USB queue
 * still holds the last chunk, and ep1_tx lets MIDI out between SysEx chunks, so a clock
 * packet waits behind at most the queued chunks (~3 ms a chunk at one 64-byte bulk packet per ms, less
 * when the host polls faster) and a slow host simply slows the stream, seq intact.
 * A strip that does not fit the ring is dropped whole (tentative write, rolled back) and
 * its 2-row bands are marked dirty. Under a backlog the main area coalesces instead of
 * queueing stale frames: a main blit that finds the ring busy is deferred (its bands
 * dirty) and only the newest state is ever sent; header and knobs, the parts a hand is
 * moving, encode first and ring room is reserved for them. When the ring has drained,
 * mir_redraw() forces the UI to draw all three regions again and the encoder diffs that
 * frame against what the viewer holds, in 60x2 segments (a hash each): only changed
 * segments go out, merged horizontally and sent top to bottom (0.2.48; down a
 * column before, so a page crawled left to right), and the screen converges
 * segment by segment. Repair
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
 * RAM: ring 1024 + palette 512 + segment hashes 960 + MRU 48 + MTF 16 + dirty bands 16
 * + state ~72 = ~2.65 KB, all .bss. */
#ifndef MIR_NAME
#define MIR_NAME "CAMEL GROOVE"
#endif
#ifndef MIR_DATA
#define MIR_DATA                              /* where its RAM goes (zeroed at start) */
#endif
#define MIR_VER 3u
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
#define MIR_MAIN_BACKLOG 112u                 /* ring busier than this: main coalesces (defer)
                                               * (0.2.49: 224 held 24-36 ms of picture
                                               * ahead of the next update at the measured
                                               * drain; 112 halves that, inventory with
                                               * the wire queue stays over ~230 B) */
#define MIR_EXTRA_BACKLOG 224u                /* a second chunk in one tick only over this */
#define MIR_CHUNK_BIG 161u                    /* backlog chunk (0.2.49): 161 stream ->
                                               * 184 pack7 -> 191 SysEx -> 64 USB-MIDI
                                               * packets -> exactly four bulk packets.
                                               * Sent only while 161+ B are queued: if
                                               * the host bottleneck is per SysEx
                                               * message this doubles throughput, if
                                               * per bulk packet it is neutral. */
#define MIR_KNOB_BACKLOG 640u                 /* header/knobs encode until the ring is this full */
#define MIR_WIRE_MAX_PKTS 16u                 /* includer's mir_wire_send refuses while more
                                               * than this many USB-MIDI packets are queued
                                               * (0.2.48: 64 let 3 chunks / 6 bulk packets
                                               * queue ahead of MIDI clock, ~12 ms;
                                               * 0.2.49: 16, one chunk of slack, ep1_tx
                                               * puts up to 4 MIDI packets first in a
                                               * bulk when not mid-SysEx) */
enum { MIR_HELLO = 1, MIR_BYE = 2, MIR_RESYNC = 3, MIR_STATS_CMD = 4, MIR_DATA_CMD = 16, MIR_STATS_REPLY = 17, MIR_PAGE_CMD = 18, MIR_LANDED_CMD = 19 };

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
    uint32_t last_main_enc;                   /* the last small main update encoded (33 ms cap) */
    uint32_t last_repair;                     /* the last repair round (rate cap in PLAY) */
    uint32_t page_until;                      /* burst supply deadline: a page is landing */
    uint32_t page_defer_until;                /* small-main deferral deadline (0.2.49:
                                               * supply may run to 3 s, deferral 1.5 s) */
    uint32_t page_t0;                         /* the large-change accumulation window */
    uint32_t page_px;                         /* pixels offered in that window */
    uint32_t page_start;                      /* burst trigger (1.5 s hard cap) */
    uint32_t page_sig_t;                      /* when the cmd 18 signal was first owed */
    uint8_t page_sig;                         /* cmd 18 owed to the viewer (wire refused) */
    uint8_t playing;                          /* includer: sequencer playing (repair cap) */
    uint8_t viewer_ver;                       /* the viewer's HELLO version: >=2 gets 0xA8 */
    uint16_t repair_budget;                   /* this repair round's encode budget (0.2.49:
                                               * playing, no burst, no restart: 112 B, or
                                               * 224 B while 32+ bands are dirty -- a page
                                               * still landing after its burst; 0 = unpaced) */
    uint16_t repair_enc;                      /* bytes encoded by the current repair round */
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
static uint8_t mir_mtf[16] MIR_DATA;          /* the 0xA8 move-to-front table (0.2.48):
                                               * palette indices, front first; reset with
                                               * the palette at 0xA7, updated only by
                                               * emitted tokens (see the header) */
static int16_t mir_lz_bucket[64][4] MIR_DATA; /* 0xA9 lz search (0.2.49): last 4 strip
                                               * positions per 4-pixel hash bucket,
                                               * rebuilt per strip; +512 B */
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

static uint32_t mir_dirty_bands(void)
{
    uint32_t n = 0, i;
    for (i = 0; i < 2u; i++) {
        uint64_t d = mir.dirty[i];
        while (d) { d &= d - 1u; n++; }
    }
    return n;
}
static int mir_burst(void)                    /* a page change is landing (0.2.47) */
{
    return mir.page_until && (int32_t)(mir.now - mir.page_until) < 0;
}
static int mir_burst_defer(void)              /* small main updates still wait (0.2.49:
                                               * the deferral ends at 1.5 s even while
                                               * the repair supply runs on to 3 s, so
                                               * the playhead is not starved by a page
                                               * that takes the whole supply window) */
{
    return mir.page_defer_until && (int32_t)(mir.now - mir.page_defer_until) < 0;
}
static void mir_burst_start(void)
{
    if (!mir_burst())
        mir.page_start = mir.now;
    mir.page_until = mir.now + 1000u;
    if ((int32_t)(mir.page_until - (mir.page_start + 3000u)) > 0)
        mir.page_until = mir.page_start + 3000u;
    mir.page_defer_until = mir.now + 3000u;   /* 0.2.50: deferral runs until the
                                               * page has landed (dirty converged
                                               * AND ring drained, mir_tick), capped
                                               * with the supply at 3 s -- ending it
                                               * at 1.5 s let PLAY updates steal the
                                               * drain mid-landing on the device */
    if ((int32_t)(mir.page_defer_until - (mir.page_start + 3000u)) > 0)
        mir.page_defer_until = mir.page_start + 3000u;
}
/* A page change offers many large rects in one UI frame (or a few);
 * small playback updates never reach the threshold. */
static void mir_offered(uint32_t w, uint32_t h)
{
    uint32_t area = w * h;
    if (area < 4096u)
        return;
    if (mir.now - mir.page_t0 > 64u) {
        mir.page_t0 = mir.now;
        mir.page_px = 0;
    }
    mir.page_px += area;
    if (mir.page_px >= 24576u)
        mir_burst_start();
}

static int mir_page_signal(void)              /* cmd 18 on the wire: 0 = sent */
{
    static const uint8_t f[6] = {0xF0, MIR_H0, MIR_H1, MIR_H2, MIR_PAGE_CMD, 0xF7};
    return mir_wire_send(f, sizeof f);
}
/* ui.c says a page/view/context change is about to draw (0.2.48, from
 * page_transition_cleanup, before the draw): start the page-change
 * burst explicitly instead of guessing from offered rect sizes (the
 * real UI's 240x6 main blits never reached the heuristic threshold,
 * so the burst almost never fired in PLAY), and tell the viewer to
 * hold presentation until the page has landed. The signal goes on the
 * wire ahead of the new page's chunks; if the wire queue refuses it,
 * mir_tick retries it before sending more DATA (bounded: the hold is
 * cosmetic, the stream must not stall for it). */
static void mir_page_change(void)
{
    if (!mir.on)
        return;
    mir_burst_start();
    if (mir_page_signal() != 0 && !mir.page_sig) {
        mir.page_sig = 1;
        mir.page_sig_t = mir.now;
    }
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
    {   uint32_t i;
        for (i = 0; i < 16u; i++)
            mir_mtf[i] = (uint8_t)i;          /* the viewer's table resets at the 0xA7 */
    }
    mir.armed = 0;
    mir.page_until = 0;
    mir.page_defer_until = 0;
    mir.page_sig = 0;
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
    mir.page_until = 0;
    mir.page_defer_until = 0;
    mir.page_sig = 0;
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
    if (idx < 0 && mir.viewer_ver >= 3u && mir.pal_n) {
        /* near-colour snapping (0.2.49, ver>=3 only so old viewers keep
         * the exact picture): a colour within a shade of an existing
         * entry takes it -- anti-aliased fringes and gradient steps
         * collapse into runs, row-copies and lz matches. Weighted 565
         * distance <= 8 is at most ~9/255 a channel, mean ~1.3 on real
         * screens; measured with the lz token at -21% of a full frame. */
        uint32_t best = ~0u;
        int bi = -1;
        for (i = 0; i < mir.pal_n; i++) {
            int dr = (int)(c >> 11) - (int)(mir_pal[i] >> 11);
            int dg = (int)((c >> 5) & 63u) - (int)((mir_pal[i] >> 5) & 63u);
            int db = (int)(c & 31u) - (int)(mir_pal[i] & 31u);
            uint32_t d = (uint32_t)(dr * dr * 4 + dg * dg + db * db * 4);
            if (d < best) {
                best = d;
                bi = (int)i;
            }
        }
        if (best <= 8u) {
            MIR_STAT(pal_approx, 1);
            idx = bi;
        }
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

/* the 0xA8 MTF table, on a local copy while a strip encodes: the global
 * table is committed only when the whole strip lands in the ring, so a
 * rolled-back strip leaves encoder and viewer tables identical (the
 * palette records roll back with the ring; the table must too). */
static int mir_mtf_pos(const uint8_t *mtf, int idx)
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        if (mtf[i] == idx)
            return (int)i;
    return -1;
}
static void mir_mtf_touch(uint8_t *mtf, int idx)
{
    int pos = mir_mtf_pos(mtf, idx), i;
    if (pos == 0)
        return;
    if (pos < 0)
        pos = 15;                             /* new index: in at the front, last falls off */
    for (i = pos; i > 0; i--)
        mtf[i] = mtf[i - 1];
    mtf[0] = (uint8_t)idx;
}
/* a literal run stops before a pixel worth a copy (>=4 from the row above)
 * or a repeat (>=3 of one index): the thresholds where those tokens beat
 * lit4's half byte a pixel plus a fresh tag */
static int mir_a8_trigger(const uint8_t *idx, uint32_t n, uint32_t w, uint32_t i)
{
    if (i + 2u < n && idx[i] == idx[i + 1u] && idx[i] == idx[i + 2u])
        return 1;
    if (i >= w && i + 3u < n && idx[i] == idx[i - w] && idx[i + 1u] == idx[i + 1u - w] &&
        idx[i + 2u] == idx[i + 2u - w] && idx[i + 3u] == idx[i + 3u - w])
        return 1;
    return 0;
}
/* one 0xA8 rect record (header + tokens) for idxbuf's w*h indices, or for
 * a fill (idxbuf = 0, one index): 0 = in the ring and the MTF table
 * committed, -1 = the ring filled (the caller rolls the ring back; the
 * table was never touched). Greedy tokens: copy where the row above
 * repeats, rep for a run, else literals -- lit4 while the indices are in
 * the MTF table, lit8 to bring new ones in. */
static int mir_strip_a8(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                        const uint8_t *idxbuf, int fill_idx)
{
    uint8_t mtf[16];
    uint32_t i, n = w * h, pos = 0;
    for (i = 0; i < 16u; i++)
        mtf[i] = mir_mtf[i];
    if (mir_put(0xA8u) || mir_put((uint8_t)x) || mir_put((uint8_t)y) ||
        mir_put((uint8_t)(w - 1u)) || mir_put((uint8_t)(h - 1u)))
        return -1;
    if (!idxbuf) {                            /* a fill: rep tokens of at most 64 */
        while (n) {
            uint32_t k = n > 64u ? 64u : n;
            if (mir_put((uint8_t)((1u << 6) | (k - 1u))) || mir_put((uint8_t)fill_idx))
                return -1;
            mir_mtf_touch(mtf, fill_idx);
            n -= k;
        }
    } else {
        while (pos < n) {
            uint32_t copy = 0, run = 1;
            if (pos >= w)
                while (pos + copy < n && copy < 64u &&
                       idxbuf[pos + copy] == idxbuf[pos + copy - w])
                    copy++;
            while (pos + run < n && run < 64u && idxbuf[pos + run] == idxbuf[pos])
                run++;
            if (copy >= 4u && copy + 2u >= run) {
                if (mir_put((uint8_t)((2u << 6) | (copy - 1u))))
                    return -1;
                pos += copy;                  /* a copy does not update the table */
                continue;
            }
            if (run >= 3u) {
                if (mir_put((uint8_t)((1u << 6) | (run - 1u))) ||
                    mir_put(idxbuf[pos]))
                    return -1;
                mir_mtf_touch(mtf, idxbuf[pos]);
                pos += run;
                continue;
            }
            if (mir_mtf_pos(mtf, idxbuf[pos]) >= 0) {
                /* lit4: while the indices stay in the table (simulated,
                 * as the viewer's table moves with every pixel) */
                uint8_t sim[16];
                uint32_t len = 0, k;
                for (i = 0; i < 16u; i++)
                    sim[i] = mtf[i];
                while (pos + len < n && len < 64u &&
                       !(len && mir_a8_trigger(idxbuf, n, w, pos + len)) &&
                       mir_mtf_pos(sim, idxbuf[pos + len]) >= 0) {
                    mir_mtf_touch(sim, idxbuf[pos + len]);
                    len++;
                }
                if (mir_put((uint8_t)(len - 1u)))   /* type 0: the tag is len-1 */
                    return -1;
                for (k = 0; k < len; k += 2u) {
                    uint32_t hi = (uint32_t)mir_mtf_pos(mtf, idxbuf[pos + k]);
                    uint32_t lo = 0;
                    mir_mtf_touch(mtf, idxbuf[pos + k]);
                    if (k + 1u < len) {
                        lo = (uint32_t)mir_mtf_pos(mtf, idxbuf[pos + k + 1u]);
                        mir_mtf_touch(mtf, idxbuf[pos + k + 1u]);
                    }
                    if (mir_put((uint8_t)((hi << 4) | lo)))
                        return -1;
                }
                pos += len;
            } else {
                /* lit8: new indices enter the table; run on through an
                 * isolated in-table pixel or two (a fresh lit4 tag would
                 * cost more), stop where four in-table pixels in a row
                 * make lit4 clearly cheaper, at a trigger, or at 64 */
                uint8_t sim[16];
                uint32_t len = 0, k;
                for (i = 0; i < 16u; i++)
                    sim[i] = mtf[i];
                while (pos + len < n && len < 64u &&
                       !(len && mir_a8_trigger(idxbuf, n, w, pos + len))) {
                    if (len && pos + len + 3u < n &&
                        mir_mtf_pos(sim, idxbuf[pos + len]) >= 0 &&
                        mir_mtf_pos(sim, idxbuf[pos + len + 1u]) >= 0 &&
                        mir_mtf_pos(sim, idxbuf[pos + len + 2u]) >= 0 &&
                        mir_mtf_pos(sim, idxbuf[pos + len + 3u]) >= 0)
                        break;
                    mir_mtf_touch(sim, idxbuf[pos + len]);
                    len++;
                }
                if (mir_put((uint8_t)((3u << 6) | (len - 1u))))
                    return -1;
                for (k = 0; k < len; k++) {
                    if (mir_put(idxbuf[pos + k]))
                        return -1;
                    mir_mtf_touch(mtf, idxbuf[pos + k]);
                }
                pos += len;
            }
        }
    }
    for (i = 0; i < 16u; i++)
        mir_mtf[i] = mtf[i];                  /* the strip landed: commit the table */
    return 0;
}

/* one 0xA9 rect record (0.2.49, ver>=3): 0xA8's tokens with a 3-bit
 * type over a 5-bit length (1..32), plus type 4, lz: a back-reference
 * into this same rect (distance payload, copied pixel by pixel by the
 * viewer from pixels already decoded, overlap allowed). The UI repeats
 * itself constantly -- grid cells, glyphs, knob arcs -- at distances
 * the row-copy cannot reach; measured on real screens the lz token
 * with near-colour snapping takes a full frame about a fifth smaller
 * again. Search: 64 hash buckets of the last 4 positions of each
 * 4-pixel sequence, inserted as the encoder advances (every position,
 * not just token starts, so a match may begin inside a literal run
 * already emitted). MTF commit/rollback exactly as 0xA8; an lz token
 * does not update the table. */
static uint32_t mir_lz_hash(const uint8_t *idx, uint32_t pos)
{
    return ((uint32_t)idx[pos] * 251u + (uint32_t)idx[pos + 1u] * 11u +
            (uint32_t)idx[pos + 2u] * 5u + idx[pos + 3u]) & 63u;
}
static int mir_strip_a9(uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                        const uint8_t *idxbuf, int fill_idx)
{
    uint8_t mtf[16];
    uint32_t i, n = w * h, pos = 0, inserted = 0;
    for (i = 0; i < 16u; i++)
        mtf[i] = mir_mtf[i];
    for (i = 0; i < 64u; i++)
        mir_lz_bucket[i][0] = mir_lz_bucket[i][1] =
            mir_lz_bucket[i][2] = mir_lz_bucket[i][3] = -1;
    if (mir_put(0xA9u) || mir_put((uint8_t)x) || mir_put((uint8_t)y) ||
        mir_put((uint8_t)(w - 1u)) || mir_put((uint8_t)(h - 1u)))
        return -1;
    if (!idxbuf) {                            /* a fill: rep tokens of at most 32 */
        while (n) {
            uint32_t k = n > 32u ? 32u : n;
            if (mir_put((uint8_t)((1u << 5) | (k - 1u))) || mir_put((uint8_t)fill_idx))
                return -1;
            mir_mtf_touch(mtf, fill_idx);
            n -= k;
        }
    } else {
        while (pos < n) {
            uint32_t copy = 0, run = 1, lzlen = 0, lzdist = 0;
            while (inserted < pos) {          /* every earlier position is findable */
                if (inserted + 3u < n) {
                    int16_t *bk = mir_lz_bucket[mir_lz_hash(idxbuf, inserted)];
                    bk[3] = bk[2]; bk[2] = bk[1]; bk[1] = bk[0];
                    bk[0] = (int16_t)inserted;
                }
                inserted++;
            }
            if (pos >= w)
                while (pos + copy < n && copy < 32u &&
                       idxbuf[pos + copy] == idxbuf[pos + copy - w])
                    copy++;
            while (pos + run < n && run < 32u && idxbuf[pos + run] == idxbuf[pos])
                run++;
            if (pos >= 4u && pos + 4u <= n) {
                const int16_t *bk = mir_lz_bucket[mir_lz_hash(idxbuf, pos)];
                uint32_t ci;
                for (ci = 0; ci < 4u; ci++) {
                    uint32_t sp, l;
                    if (bk[ci] < 0)
                        continue;
                    sp = (uint32_t)bk[ci];
                    if (sp >= pos || idxbuf[sp] != idxbuf[pos] ||
                        idxbuf[sp + 1u] != idxbuf[pos + 1u] ||
                        idxbuf[sp + 2u] != idxbuf[pos + 2u] ||
                        idxbuf[sp + 3u] != idxbuf[pos + 3u])
                        continue;
                    l = 4u;
                    while (pos + l < n && l < 32u && idxbuf[sp + l] == idxbuf[pos + l])
                        l++;
                    if (l > lzlen) {
                        lzlen = l;
                        lzdist = pos - sp;
                    }
                }
            }
            if (lzlen >= 6u && lzlen > copy + 4u && lzlen > run + 4u) {
                if (mir_put((uint8_t)((4u << 5) | (lzlen - 1u))) ||
                    mir_put((uint8_t)((lzdist - 1u) & 0xFFu)) ||
                    mir_put((uint8_t)((lzdist - 1u) >> 8)))
                    return -1;
                pos += lzlen;                 /* an lz token does not update the table */
                continue;
            }
            if (copy >= 4u && copy + 2u >= run) {
                if (mir_put((uint8_t)((2u << 5) | (copy - 1u))))
                    return -1;
                pos += copy;
                continue;
            }
            if (run >= 3u) {
                if (mir_put((uint8_t)((1u << 5) | (run - 1u))) ||
                    mir_put(idxbuf[pos]))
                    return -1;
                mir_mtf_touch(mtf, idxbuf[pos]);
                pos += run;
                continue;
            }
            if (mir_mtf_pos(mtf, idxbuf[pos]) >= 0) {
                uint8_t sim[16];
                uint32_t len = 0, k;
                for (i = 0; i < 16u; i++)
                    sim[i] = mtf[i];
                while (pos + len < n && len < 32u &&
                       !(len && mir_a8_trigger(idxbuf, n, w, pos + len)) &&
                       mir_mtf_pos(sim, idxbuf[pos + len]) >= 0) {
                    mir_mtf_touch(sim, idxbuf[pos + len]);
                    len++;
                }
                if (mir_put((uint8_t)(len - 1u)))   /* type 0: the tag is len-1 */
                    return -1;
                for (k = 0; k < len; k += 2u) {
                    uint32_t hi = (uint32_t)mir_mtf_pos(mtf, idxbuf[pos + k]);
                    uint32_t lo = 0;
                    mir_mtf_touch(mtf, idxbuf[pos + k]);
                    if (k + 1u < len) {
                        lo = (uint32_t)mir_mtf_pos(mtf, idxbuf[pos + k + 1u]);
                        mir_mtf_touch(mtf, idxbuf[pos + k + 1u]);
                    }
                    if (mir_put((uint8_t)((hi << 4) | lo)))
                        return -1;
                }
                pos += len;
            } else {
                uint8_t sim[16];
                uint32_t len = 0, k;
                for (i = 0; i < 16u; i++)
                    sim[i] = mtf[i];
                while (pos + len < n && len < 32u &&
                       !(len && mir_a8_trigger(idxbuf, n, w, pos + len))) {
                    if (len && pos + len + 3u < n &&
                        mir_mtf_pos(sim, idxbuf[pos + len]) >= 0 &&
                        mir_mtf_pos(sim, idxbuf[pos + len + 1u]) >= 0 &&
                        mir_mtf_pos(sim, idxbuf[pos + len + 2u]) >= 0 &&
                        mir_mtf_pos(sim, idxbuf[pos + len + 3u]) >= 0)
                        break;
                    mir_mtf_touch(sim, idxbuf[pos + len]);
                    len++;
                }
                if (mir_put((uint8_t)((3u << 5) | (len - 1u))))
                    return -1;
                for (k = 0; k < len; k++) {
                    if (mir_put(idxbuf[pos + k]))
                        return -1;
                    mir_mtf_touch(mtf, idxbuf[pos + k]);
                }
                pos += len;
            }
        }
    }
    for (i = 0; i < 16u; i++)
        mir_mtf[i] = mtf[i];                  /* the strip landed: commit the table */
    return 0;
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
        if (mir.viewer_ver >= 3u) {           /* 0xA9 rep tokens (0.2.49) */
            if (mir_strip_a9(x, y, w, h, 0, idx))
                goto fail;
            n = 0;
        } else if (mir.viewer_ver >= 2u) {    /* 0xA8 rep tokens (0.2.48) */
            if (mir_strip_a8(x, y, w, h, 0, idx))
                goto fail;
            n = 0;
        } else {
            if (mir_put(0xA5u) || mir_put((uint8_t)x) || mir_put((uint8_t)y) ||
                mir_put((uint8_t)(w - 1u)) || mir_put((uint8_t)(h - 1u)))
                goto fail;
            while (n) {
                uint32_t k = n > 128u ? 128u : n;
                if (mir_rep(idx, k))
                    goto fail;
                n -= k;
            }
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
        if (mir.viewer_ver >= 3u) {           /* 0xA9 tokens (0.2.49) */
            if (mir_strip_a9(x, y, w, h, idxbuf, 0))
                goto fail;
            goto landed;
        }
        if (mir.viewer_ver >= 2u) {           /* 0xA8 tokens (0.2.48); a ver=1 viewer
                                               * keeps the 0xA5 RLE below, byte for byte */
            if (mir_strip_a8(x, y, w, h, idxbuf, 0))
                goto fail;
            goto landed;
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
landed:
    if (mir.armed && mir.repair_enc < 60000u)
        mir.repair_enc = (uint16_t)(mir.repair_enc + (mir.used - used0));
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
    /* the MTF table needs no rollback: mir_strip_a8 commits it only when
     * the whole strip lands, so a failed strip never moved it */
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
 * holds and send only the changed segments, row-major with horizontal merging (0.2.48). Segments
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
    /* Row-major (0.2.48): slabs of bands top to bottom, changed
     * segments merged horizontally within the slab, so a landing page
     * appears top-down instead of crawling left to right in segment
     * columns. A slab is at most 8 rows (16 in a burst); a merged run
     * is at most 960 pixels (120x8, or 60x16 in a burst), because the
     * first full-width row-major attempt (240x4 strips) cost +29%
     * stream bytes against the old column strips: the first row of a
     * wide strip is literal-heavy and churns the MTF table, while a
     * tall narrow strip copies row after row. Segments unchanged in
     * some rows of the slab ride along when their column changed in
     * another row (the union mask). */
    b = 0;
    while (b < bands) {
        uint32_t maxnb = mir_burst() ? 8u : 4u, nb, k, uni = 0, widest = 0;
        int stop = 0;
        if (!mask[b]) {
            b++;
            continue;
        }
        nb = bands - b > maxnb ? maxnb : bands - b;
        while (nb > 1u && !mask[b + nb - 1u])
            nb--;                             /* no trailing empty bands */
        uni = 0;
        for (k = 0; k < nb; k++)
            uni |= mask[b + k];
        widest = 960u / (60u * nb * 2u);      /* segments a merged run may span */
        if (!widest)
            widest = 1;
        for (seg = 0; seg < MIR_SEGS && !stop;) {
            uint32_t s0, b1, runmask, rc_nb;
            int rc;
            if (!(uni & (1u << seg))) {
                seg++;
                continue;
            }
            s0 = seg;
            while (seg < MIR_SEGS && seg - s0 < widest && (uni & (1u << seg)))
                seg++;
            runmask = ((1u << (seg - s0)) - 1u) << s0;
            b1 = 0;                           /* first band of the slab where this run
                                               * actually changed: a strip (or its
                                               * one-band fallback) starting above it
                                               * would resend known segments and
                                               * never reach the pending bands */
            while (b1 < nb && !(mask[b + b1] & runmask))
                b1++;
            rc_nb = nb - b1;
            if (mir.repair_budget && mir.repair_enc >= mir.repair_budget) {
                stop = 1;
                break;                        /* paced repair while playing (0.2.49):
                                               * at most 112 B a round outside a
                                               * burst (224 B while a page is still
                                               * landing, 32+ bands dirty), rounds
                                               * 100 ms apart -- the 0.2.48 drain
                                               * share at half the lump, so repair
                                               * cannot steal the drain from the
                                               * incremental stream; the rest stays
                                               * dirty and converges at the stop or
                                               * in the next burst. One strip may
                                               * overshoot the budget: progress is
                                               * never zero. */
            }
            if (mir.used > (mir_burst() ? 768u :
                            mir.now - mir.last_main < 1000u ? 256u : 640u) ||
                (main_area && knobs_dirty && mir.used > (mir_burst() ? 640u : 256u))) {
                stop = 1;
                break;                        /* a repair round encodes at most 640 B
                                               * (256 while playback updates are recent,
                                               * 512 in a page-change burst: 0.2.49
                                               * queue targets -- every queued byte is
                                               * 0.11-0.16 ms of latency at the measured
                                               * drain, and 896 B held 94-142 ms of
                                               * picture ahead of a knob turn; the
                                               * refill trigger keeps the drain fed)
                                               * (less with knobs waiting): the rest
                                               * coalesces into the next round, newest
                                               * state only, never a stale queue */
            }
            rc = mir_strip(s0 * 60u, y + (b + b1) * 2u, (seg - s0) * 60u, rc_nb * 2u,
                           px ? px + (b + b1) * 2u * stride + s0 * 60u : 0, stride, c);
            if (rc && rc_nb > 1u) {           /* too big as it stands: one band */
                rc_nb = 1;
                rc = mir_strip(s0 * 60u, y + (b + b1) * 2u, (seg - s0) * 60u, 2u,
                               px ? px + (b + b1) * 2u * stride + s0 * 60u : 0, stride, c);
            }
            if (rc) {
                stop = 1;                     /* ring full: the rest stays dirty */
                break;
            }
            for (k = 0; k < rc_nb; k++) {
                uint32_t sg;
                for (sg = s0; sg < seg; sg++) {
                    mir_seg_sent((y >> 1) + b + b1 + k, sg, hashes[b + b1 + k][sg]);
                    mask[b + b1 + k] &= (uint8_t)~(1u << sg);
                }
            }
            if (rc_nb < nb - b1)
                stop = 1;                     /* partial strip: next round continues */
        }
        if (stop)
            break;
        b += nb;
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
    if (w > 120u) {                           /* strip geometry (0.2.49): a wide rect
                                               * in 120-wide halves -- taller strips
                                               * copy row after row and the lz window
                                               * sees repeated shapes; measured -8%
                                               * on page blits, no protocol change.
                                               * 120 is two repair segments, so hash
                                               * recording stays aligned. */
        mir_rect(x, y, 120u, h, px, stride, c);
        mir_rect(x + 120u, y, w - 120u, h, px ? px + 120u : 0, stride, c);
        return;
    }
    while (h) {
        uint32_t maxrows = 960u / w, sh;
        int rc;
        if (maxrows > 32u)                    /* narrow rects taller (0.2.49): fewer
                                               * rect records, longer copy/lz runs */
            maxrows = 32u;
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
    if (w * h <= 8192u && mir_burst_defer()) {  /* 0.2.50: a page landing has
                                               * absolute priority -- small updates
                                               * in EVERY region (meters, scope,
                                               * playhead, header, knobs) wait,
                                               * newest state repaired in after;
                                               * the page's own strips defer too
                                               * and arrive by segment-diff repair,
                                               * which is the cheapest encoding */
        MIR_STAT(deferred, 1); mir.st_deferred++;
        return 1;
    }
    if (y >= 20u && y < 158u) {
        mir.last_main = mir.now;
        /* small fast main updates (scope, playhead, meters) at most every
         * 33 ms (~30 fps, 0.2.46; 50 ms read as bursts on PLAY): between
         * them only the newest state is repaired in, so a
         * 60 fps redraw cannot saturate a slow host. A page change (big)
         * and the header/knobs a hand is moving are never capped. */
        if (w * h <= 8192u && mir.now != mir.last_main_enc &&
            mir.now - mir.last_main_enc < 33u) {   /* (one frame's burst goes whole) */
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
    if (!mir.armed)
        mir_offered(w, h);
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
    if (!mir.armed)
        mir_offered(w, h);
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
     * A partial chunk waits until it is worth a bulk packet or 2 ms
     * have passed (0.2.46; 4 ms added visible lag to a trickle), so a
     * trickle does not spend a transfer per byte.
     * 0.2.46: a second chunk may follow in the same tick while the ring
     * backlog is still over MIR_MAIN_BACKLOG (224 B) after the first, so
     * a backlog drains at up to 154 B/ms instead of queueing stale
     * picture behind a 77 B/ms gate. The wire queue's 64-packet refusal
     * still bounds what sits ahead of MIDI notes/clock: if the queue is
     * full the second chunk is simply refused and retried next tick,
     * seq intact. A refused first chunk ends the tick (the queue is
     * full; a second attempt could only refuse too). */
    if (mir.page_sig) {                       /* cmd 18 owed: it must reach the viewer
                                               * before the new page's chunks, so DATA
                                               * waits for it -- but at most 50 ms */
        if (mir_page_signal() == 0 || now - mir.page_sig_t > 50u)
            mir.page_sig = 0;
        else
            return;                           /* retry next tick; repair arming below
                                               * also waits, the draw is in the ring */
    }
    if (mir.used && (int32_t)(now - mir.last_send) >= (int32_t)MIR_CHUNK_MS &&
        (mir.used >= 35u || (int32_t)(now - mir.last_send) >= 2)) {
        uint32_t attempt, max_attempt = mir_burst() ? 4u : 2u;
        for (attempt = 0; attempt < max_attempt; attempt++) {
            uint8_t raw[MIR_CHUNK_BIG + 48u], f[8 + ((MIR_CHUNK_BIG + 48u) * 8u + 6u) / 7u];
            uint32_t n, i, head = mir.head, m = 0;
            uint32_t chunk_max = mir.used >= MIR_CHUNK_BIG ? MIR_CHUNK_BIG : MIR_CHUNK;
            if (attempt && mir.used <= (mir_burst() ? 77u : MIR_EXTRA_BACKLOG))
                break;                        /* extra chunks: backlog drain only
                                               * (page burst: down to one chunk) */
            n = mir.used > chunk_max ? chunk_max : mir.used;
            while (mir.used > n && n < chunk_max + 48u &&
                   mir_ring[(head + n) % MIR_RING] == 0xA7u)
                n++;                          /* the next chunk must not start with a data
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
            } else {                          /* the host has not drained the queue yet:
                                               * retry next tick, seq intact, no collapse */
                MIR_STAT(refusals, 1);
                mir.st_refusals++;
                break;
            }
        }
        mir.last_send = now;
    }
    /* Repair yields to live playback: while incremental main-area updates keep arriving
     * (a playhead step every ~120 ms) it waits for a lull, or for the dirty bands to age
     * past 250 ms (0.2.46; 600 ms left deferred segments stale and the picture moved in
     * bursts), so repair rounds cannot fill the ring, make the next step defer, and
     * sustain themselves. A restart (halt) repairs at once; a static screen (no main
     * updates for 50 ms) converges round after round without waiting. */
    /* Repair rounds are rate-capped while the sequencer plays (0.2.27:
     * with 1 ms chunks the ring drains fast and uncapped rounds stormed
     * -- 48/s, each re-hashing whole regions on the main loop and
     * re-sending segments the next playhead step invalidates; the
     * incremental stream carries PLAY, repair only mops up). 0.2.46:
     * the cap was 100 ms, not 250 -- at 250 the mop-up itself arrived in
     * bursts a quarter-second apart. 0.2.48: at the measured real drain
     * (6.3-9.5 KB/s) a 448 B round every 100 ms is up to 4.5 KB/s of
     * repair competing with PLAY itself, so while playing outside a
     * burst a round encodes at most 224 B (448 B while 32+ bands are
     * dirty: a page still landing after its 1.5 s burst must not crawl
     * at mop-up rate) and rounds are at most every 200 ms
     * (<=1.12 KB/s of mop-up, <=2.24 KB/s finishing a page); the
     * incremental stream, now a
     * third cheaper, keeps the freshness, and stale segments converge
     * at the stop or in the next burst. A restart (halt), a burst and a
     * static screen still converge round after round, unpaced. */
    if ((mir.dirty[0] | mir.dirty[1]) && mir_dirty_bands() >= 32u && !mir_burst() &&
        (mir.halt || !mir.playing)) {         /* a big stale area (not PLAY load) */
        mir.page_start = now;
        mir.page_until = now + 1000u;
        if (!mir_burst_defer())
            mir.page_defer_until = now + 3000u;
    }
    if (mir.page_defer_until && mir_dirty_bands() < 16u && mir.used < 112u) {
        static const uint8_t f[6] = {0xF0, MIR_H0, MIR_H1, MIR_H2, MIR_LANDED_CMD, 0xF7};
        mir.page_defer_until = 0;             /* 0.2.50: the page has LANDED --
                                               * dirty converged AND the ring has
                                               * drained to the viewer (dirty alone
                                               * clears at encode time, up to a
                                               * second before delivery at the real
                                               * drain): tell the viewer (cmd 19) to
                                               * present the whole new page now,
                                               * and small updates go again. The
                                               * signal queues behind the DATA
                                               * chunks on the wire, so it cannot
                                               * overtake the page it announces. */
        mir.page_until = 0;
        mir_wire_send(f, sizeof f);           /* refused: viewer quiet/max fallback */
    }
    if (mir_burst() && mir_dirty_bands() >= 16u) {
        mir.page_until = now + 400u;          /* still landing: keep the supply, */
        if ((int32_t)(mir.page_until - (mir.page_start + 3000u)) > 0)
            mir.page_until = mir.page_start + 3000u;   /* 0.2.49: 3 s cap, not 1.5:
                                               * a page still landing at 1.5 s fell
                                               * to 2.24 KB/s of repair supply and
                                               * its tail took seconds; the small-main
                                               * deferral still ends at 1.5 s */
    }
    if (!(mir.dirty[0] | mir.dirty[1]))
        mir.page_until = 0;                   /* converged: back to calm pacing */
    if ((mir.dirty[0] | mir.dirty[1]) && !mir.armed &&
        MIR_RING - mir.used >= (mir_burst() ? 512u : MIR_REPAIR_FREE) &&
        (mir.halt || mir_burst() ||
         ((now - mir.last_main > 50u || now - mir.dirty_since > 250u) &&
          (!mir.playing || now - mir.last_repair >= 100u)))) {
        mir.repair_budget = mir.playing && !mir_burst() && !mir.halt
            ? (uint16_t)(mir_dirty_bands() >= 32u ? 224u : 112u) : 0;
        mir.repair_enc = 0;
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
        uint8_t ver = n >= 5u ? p[4] : 1u;    /* 0.2.48: ver>=2 understands 0xA8;
                                               * an old viewer (ver=1, or no version
                                               * byte at all) keeps the 0xA5 stream */
        int fresh;
        if (n >= 9u)
            nonce = (uint32_t)(p[5] & 0x7Fu) | ((uint32_t)(p[6] & 0x7Fu) << 7) |
                    ((uint32_t)(p[7] & 0x7Fu) << 14) | ((uint32_t)(p[8] & 0x7Fu) << 21);
        fresh = !mir.on || (nonce && nonce != mir.nonce) || ver != mir.viewer_ver;
        if (nonce)
            mir.nonce = nonce;
        mir.viewer_ver = ver;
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
