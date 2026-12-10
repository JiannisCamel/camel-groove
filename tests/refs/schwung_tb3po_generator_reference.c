/* SPDX-License-Identifier: GPL-3.0-only
 * Minimal host-test reference extracted verbatim from the generator portion
 * of charlesvestal/schwung-tb3po/src/dsp/tb3po.c at commit
 * f49d81d05d1e29ae37728a08e30f193892be3bc9.
 * Kept minimal so the XOX host test can compare generator output without
 * compiling the plugin's device persistence, MIDI, and pthread integration.
 * Upstream source: https://github.com/charlesvestal/schwung-tb3po/blob/f49d81d05d1e29ae37728a08e30f193892be3bc9/src/dsp/tb3po.c
 * Original project is GPL-3.0; this derived test reference remains GPL-3.0.
 */
#include <stdint.h>
#include <string.h>

#define MAX_STEPS 32
#define STEP_REST 0
#define STEP_NOTE 1
#define STEP_ACCENT 2
#define STEP_SLIDE 3

typedef struct { const char *name; int degrees[12]; int len; } scale_t;
static const scale_t SCALES[] = {
    { "Minor",     {0, 2, 3, 5, 7, 8, 10}, 7 },
    { "Phrygian",  {0, 1, 3, 5, 7, 8, 10}, 7 },
    { "HarmMinor", {0, 2, 3, 5, 7, 8, 11}, 7 },
    { "MinPent",   {0, 3, 5, 7, 10, 0, 0}, 5 },
    { "Dorian",    {0, 2, 3, 5, 7, 9, 10}, 7 },
    { "Major",     {0, 2, 4, 5, 7, 9, 11}, 7 }
};
#define NUM_SCALES ((int)(sizeof(SCALES) / sizeof(SCALES[0])))

typedef struct tb3po_slot {
    uint32_t rng;
    uint8_t steps[MAX_STEPS], degrees[MAX_STEPS], octaves[MAX_STEPS];
    int length, position, direction, pingpong_dir;
    float density, accent, slide;
    int octave_range, root, scale;
    float gate;
    int channel, transpose;
    int last_note_on, last_note_on_ch, portamento_on;
    long gate_samples_remaining;
    uint32_t seed;
    int current_bank, pending_recall;
    uint8_t bank_steps[8][MAX_STEPS], bank_degrees[8][MAX_STEPS], bank_octaves[8][MAX_STEPS];
    uint8_t bank_filled[8];
    int bank_lengths[8];
    uint8_t undo_steps[MAX_STEPS], undo_degrees[MAX_STEPS], undo_octaves[MAX_STEPS];
    int undo_valid, ui_current_step;
} tb3po_slot_t;

static uint32_t rng_next_u32(tb3po_slot_t *s) {
    uint32_t x = s->rng;
    if (x == 0) x = 1;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s->rng = x;
    return x;
}
static float rng_next_f(tb3po_slot_t *s) {
    return (float)(rng_next_u32(s) & 0xFFFFFF) / (float)0x1000000;
}
static void slot_init_defaults(tb3po_slot_t *s) {
    memset(s, 0, sizeof(*s));
    s->rng = 0xBEEF; s->seed = 0xBEEF; s->length = 16;
    s->density = 0.7f; s->accent = 0.4f; s->slide = 0.25f;
    s->octave_range = 2; s->root = 9; s->scale = 0; s->gate = 0.5f;
    s->channel = 1; s->last_note_on = -1; s->position = s->length - 1;
    s->pingpong_dir = 1; s->pending_recall = -1;
    for (int b = 0; b < 8; b++) s->bank_lengths[b] = s->length;
}
static void generate_pattern(tb3po_slot_t *s, uint32_t seed) {
    s->rng = seed ? seed : 1;
    const scale_t *sc = &SCALES[s->scale];
    for (int i = 0; i < s->length; i++) {
        if (rng_next_f(s) > s->density) { s->steps[i] = STEP_REST; continue; }
        int on_beat = (i % 4 == 0), degree;
        if (on_beat && rng_next_f(s) < 0.35f) degree = 0;
        else { degree = (int)(rng_next_f(s) * (float)sc->len); if (degree >= sc->len) degree = sc->len - 1; }
        s->degrees[i] = (uint8_t)degree;
        int oct = (int)(rng_next_f(s) * (float)s->octave_range);
        if (oct >= s->octave_range) oct = s->octave_range - 1;
        s->octaves[i] = (uint8_t)oct;
        int kind = STEP_NOTE;
        if (rng_next_f(s) < s->accent) kind = STEP_ACCENT;
        if (rng_next_f(s) < s->slide) kind = STEP_SLIDE;
        s->steps[i] = (uint8_t)kind;
    }
    for (int i = 0; i < s->length; i++) {
        int nxt = (i + 1) % s->length;
        if (s->steps[i] == STEP_SLIDE && s->steps[nxt] == STEP_REST) s->steps[i] = STEP_NOTE;
    }
    int any = 0;
    for (int i = 0; i < s->length; i++) if (s->steps[i] != STEP_REST) { any = 1; break; }
    if (!any) { s->steps[0] = STEP_NOTE; s->degrees[0] = 0; s->octaves[0] = 0; }
}
static int note_for_step(const tb3po_slot_t *s, int i) {
    const scale_t *sc = &SCALES[s->scale];
    int base = 24 + s->root;
    int note = base + sc->degrees[s->degrees[i]] + 12 * s->octaves[i] + s->transpose;
    if (note < 0) note = 0;
    if (note > 127) note = 127;
    return note;
}

static void mutate_pattern(tb3po_slot_t *s) {
    const scale_t *sc = &SCALES[s->scale];
    for (int i = 0; i < s->length; i++) {
        if (rng_next_f(s) >= 0.25f) continue;
        if (rng_next_f(s) < 0.5f) {
            if (rng_next_f(s) > s->density) s->steps[i] = STEP_REST;
            else {
                int kind = STEP_NOTE;
                if (rng_next_f(s) < s->accent) kind = STEP_ACCENT;
                if (rng_next_f(s) < s->slide) kind = STEP_SLIDE;
                s->steps[i] = (uint8_t)kind;
            }
        } else {
            int degree = (int)(rng_next_f(s) * (float)sc->len);
            if (degree >= sc->len) degree = sc->len - 1;
            s->degrees[i] = (uint8_t)degree;
            int oct = (int)(rng_next_f(s) * (float)s->octave_range);
            if (oct >= s->octave_range) oct = s->octave_range - 1;
            s->octaves[i] = (uint8_t)oct;
        }
    }
}
