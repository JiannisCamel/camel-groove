/* SPDX-License-Identifier: GPL-3.0-only */
/* Plucked-string voice for CAMEL XOX: a Karplus-Strong string with a body.
 *
 * A plain Karplus-Strong line (what REBTECH's bouzouki was) sounds thin: no
 * body, no pick, one string. This one adds what makes a bouzouki sound like a
 * bouzouki, within the FM-1's RAM:
 *   - two strings per note (a double course, ~5 cents apart: the beating of a
 *     real bouzouki/baglamas pair), so the engine is a monophonic lead;
 *   - a fractional-delay allpass, so the pitch is in tune (an integer-only line
 *     is up to 25 cents off at the top of the range);
 *   - a pick: the excitation is noise with a first difference (a plectrum's
 *     bright snap), blended by the PICK pot;
 *   - a body: a resonant lowpass biquad (the instrument's wooden box), its
 *     frequency and resonance per instrument, its amount on the BODY pot;
 *   - a loop gain per instrument (SUSTAIN) and a loop damping (DAMP): high
 *     strings die first, as on a real string.
 *
 * Memory: two delay lines of 700 int16 samples (covers C2, 65 Hz, so the
 * guitar's low E is in tune) = 2,800 B in .bss, deliberately NOT in the pool.
 * No samples anywhere: the string is synthesized from noise + the loop. */
#pragma once
#include <stdint.h>

#define PLUCK_VOICES 2
#define PLUCK_LINE 700
#define PLUCK_SR 44100.0f
#define PLUCK_INSTRUMENTS 5  /* + E-Guitar (draft breakbeat) */

enum { PLUCK_BODY, PLUCK_PICK, PLUCK_DAMP, PLUCK_SUSTAIN, PLUCK_VOLUME, PLUCK_NPARAMS };

typedef struct {
    int16_t line[PLUCK_LINE];
    int32_t pos;                    /* write position */
    float len_f, target_len_f;      /* delay length, samples (float: the allpass tunes it) */
    float ap_x, ap_y;               /* fractional-delay allpass state */
    float ap_a, ap_len;             /* cached allpass coeff + the len it was for (0.2.26) */
    float ap_prev;                  /* loop lowpass: the previous allpass output */
    float g;                        /* loop gain (damping + sustain) */
    float env;                      /* output level: ramps up on a pluck, down on release */
    float body_x1, body_x2, body_y1, body_y2;   /* body biquad state */
    float body_b0, body_b1, body_b2, body_a1, body_a2;   /* body biquad coefficients */
    uint8_t note, active, gate, accent;   /* accent: E-Guitar release length (fits padding) */
    uint32_t age;
} pluck_voice_t;

typedef struct {
    pluck_voice_t voice[PLUCK_VOICES];
    float body, pick, damp, sustain, volume;
    float cab_y;                      /* E-Guitar cabinet lowpass state */
    float hp_x, hp_y;                 /* E-Guitar amp input highpass (tight chug) */
    int instrument;
    uint32_t age, rng;
} pluck_t;

void pluck_init(pluck_t *s);
void pluck_note_on(pluck_t *s, uint8_t note, uint8_t velocity, int slide);
void pluck_note_off(pluck_t *s, uint8_t note);
void pluck_all_off(pluck_t *s);
void pluck_render(pluck_t *s, float *out, int n);
int pluck_active(const pluck_t *s);       /* any string ringing (mixer skip, 0.2.26) */
void pluck_set(pluck_t *s, int param, uint8_t value);
uint8_t pluck_get(const pluck_t *s, int param);
int pluck_instrument_count(void);
const char *pluck_instrument_name(int i);
uint8_t pluck_preset_value(int preset, int param);
void pluck_load_instrument(pluck_t *s, int i);
float pluck_line_hz(uint8_t note);  /* the frequency a note's delay line is tuned to */
