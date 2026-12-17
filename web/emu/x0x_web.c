/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X in the browser: the host simulator (host/x0x_host.c: the whole app, UI, sequencer, engines,
 * against a simulated FM-1) compiled to WebAssembly and run in an AudioWorklet. The worklet asks
 * for audio; producing it advances the device's clock one millisecond at a time, which runs the
 * engine every 256 samples (the I2S half buffer) and the UI every 16 ms, as on the FM-1. The page
 * sends input, and reads the screen, the lights and the saved objects back through these exports.
 *
 *   web/emu/build.sh   ->  build/emu/x0x.wasm (+ the page) */
#include <stdint.h>

static void web_audio(const int32_t *blk, uint32_t n);
#include "../../host/x0x_host.c"

#undef __attribute__

/* output ring, stereo float, filled by run_ms, drained by web_render */
#define RING 4096u
static float ring[RING * 2];
static uint32_t ring_w, ring_r;
static void web_audio(const int32_t *blk, uint32_t n)
{
    uint32_t k;
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_w++ % RING) * 2u;
        ring[i] = (float)blk[2 * k] / 8388608.0f;
        ring[i + 1] = (float)blk[2 * k + 1] / 8388608.0f;
    }
}

static float out_l[1024], out_r[1024];
__attribute__((used, visibility("default"))) float *web_out_l(void) { return out_l; }
__attribute__((used, visibility("default"))) float *web_out_r(void) { return out_r; }

/* n frames (<= 1024) into out_l / out_r: the device runs until they exist */
__attribute__((used, visibility("default"))) void web_render(uint32_t n)
{
    uint32_t k;
    if (n > 1024u)
        n = 1024u;
    while (ring_w - ring_r < n)
        run_ms(1);
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r++ % RING) * 2u;
        out_l[k] = ring[i];
        out_r[k] = ring[i + 1];
    }
}

__attribute__((used, visibility("default"))) void web_boot(void) { boot(); }

/* the screen reader (announce.c): the page hands the device a reader's SysEx (between F0 and F7) and takes
 * what it says back, whole F0..F7 frames, from web_said_buf (web_said_len bytes; web_said_clear when read) */
static uint8_t said_buf[4096], sx_in[64];
static uint32_t said_n;
static void web_said(const uint8_t *p, uint32_t n)
{
    if (said_n + n <= sizeof said_buf) {
        memcpy(said_buf + said_n, p, n);
        said_n += n;
    }
}
__attribute__((used, visibility("default"))) uint8_t *web_said_buf(void) { return said_buf; }
__attribute__((used, visibility("default"))) uint32_t web_said_len(void) { return said_n; }
__attribute__((used, visibility("default"))) void web_said_clear(void) { said_n = 0; }
__attribute__((used, visibility("default"))) uint8_t *web_sysex_in(void) { return sx_in; }
__attribute__((used, visibility("default"))) void web_sysex(uint32_t n) { ann_frame(sx_in, n > sizeof sx_in ? sizeof sx_in : n, now_ms); }
__attribute__((used, visibility("default"))) void web_buttons(uint32_t m) { held_btn = m & ((1u << NB) - 1u); }
__attribute__((used, visibility("default"))) void web_song_code(int code, int genre)
{
    if (code < 0 || code > 9999 || (genre != 1 && genre != 2))
        return;                     /* ui_song_code checks again; never trust the page */
    ui_song_code(code, genre);
}
__attribute__((used, visibility("default"))) void web_keys(uint32_t m) { set_keys(m & ((1u << NKEYS) - 1u)); }  /* 0.2.43: key timing/edges, not just the mask */
__attribute__((used, visibility("default"))) void web_enc(int role, int32_t n)
{
    if (role < 0 || role >= NE)
        return;
    if (n > 1024)
        n = 1024;
    else if (n < -1024)
        n = -1024;
    enc_acc[role] += n;             /* bounded input, bounded sum: no int32 overflow */
    if (enc_acc[role] > 100000)
        enc_acc[role] = 100000;
    else if (enc_acc[role] < -100000)
        enc_acc[role] = -100000;
}
__attribute__((used, visibility("default"))) void web_master(uint32_t v) { master = v > 4096u ? 4096u : v; }
__attribute__((used, visibility("default"))) uint32_t web_lit_buttons(void) { return lit_btn; }
__attribute__((used, visibility("default"))) uint32_t web_lit_keys(void) { return lit_keys; }
__attribute__((used, visibility("default"))) uint32_t web_dim_keys(void) { return dim_keys & ~lit_keys; }
__attribute__((used, visibility("default"))) uint16_t *web_fb(void) { return fb; }
__attribute__((used, visibility("default"))) uint32_t web_blits(void) { return blits; }
__attribute__((used, visibility("default"))) uint32_t web_now(void) { return now_ms; }

/* MIDI export (web/emu/export.js): capture the notes the sequencer sends out.
 * Notes out is a project setting and may be off; while recording it is forced
 * on and restored after, so the .mid has the parts whatever the setting says.
 * (Saving during a take would save it on.) The ring lives in host/x0x_host.c;
 * the worklet drains it through web_midi_buf/count/clear. */
static int web_midi_prev_notes = -1;
__attribute__((used, visibility("default"))) void web_midi_set(int on)
{
    if (on && !web_midi_on) {
        web_midi_prev_notes = seq.send_notes;
        seq.send_notes = 1;
        web_midi_r = web_midi_w;
    } else if (!on && web_midi_on && web_midi_prev_notes >= 0) {
        seq.send_notes = (uint8_t)web_midi_prev_notes;
        web_midi_prev_notes = -1;
    }
    web_midi_on = on ? 1 : 0;
}
__attribute__((used, visibility("default"))) uint64_t *web_midi_buf(void) { return web_midi_ring; }
__attribute__((used, visibility("default"))) uint32_t web_midi_count(void) { return web_midi_w - web_midi_r; }
__attribute__((used, visibility("default"))) uint32_t web_midi_head(void) { return web_midi_r; }
__attribute__((used, visibility("default"))) void web_midi_clear(void) { web_midi_r = web_midi_w; }
__attribute__((used, visibility("default"))) uint32_t web_cpu(void) { return cpu_pct; }

/* saved objects: the page keeps them (localStorage) and gives them back before boot.
 * Object ids are range-checked and lengths clamped to PLAT_STORE_MAX (3840) here,
 * so a corrupt page value can never write past store[obj] or set a wild length. */
__attribute__((used, visibility("default"))) uint8_t *web_store(uint32_t obj) { return obj < OBJ_NOBJ ? store[obj] : 0; }
__attribute__((used, visibility("default"))) int web_store_len(uint32_t obj) { return obj < OBJ_NOBJ ? store_len[obj] : -1; }
__attribute__((used, visibility("default"))) void web_store_set_len(uint32_t obj, int n)
{
    if (obj < OBJ_NOBJ)
        store_len[obj] = n < 0 ? -1 : n > (int)PLAT_STORE_MAX ? (int)PLAT_STORE_MAX : n;
}
__attribute__((used, visibility("default"))) uint32_t web_store_writes(void) { return store_writes; }
__attribute__((used, visibility("default"))) uint32_t web_nobj(void) { return OBJ_NOBJ; }
__attribute__((used, visibility("default"))) uint32_t web_store_max(void) { return PLAT_STORE_MAX; }

