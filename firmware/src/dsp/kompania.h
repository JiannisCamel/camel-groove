/* SPDX-License-Identifier: GPL-3.0-only */
/* Kompania accompaniment for CAMEL GROOVE: the second plucked voice of the
 * rebetiko song. While the bouzouki (Synth 2 PLUCK) plays the melody, this
 * plays the rhythm chops underneath it, as the guitar or baglamas does in a
 * real kompania: a three-note chord, strummed, damped short.
 *
 * It is its own small engine, not a second pluck_t, because RAM is tight
 * (.bss had ~5.4 KB free): three voices with 384-sample lines (the chord
 * register is MIDI 48..67, so 384 samples covers the lowest root) instead
 * of the lead's two 700-sample lines. ~2.6 KB in .bss, nothing in the pool.
 * The string model is the lead's (Karplus-Strong + fractional-delay allpass
 * + body biquad + pick noise), voiced for chops: shorter ring, a gate that
 * damps the chord like a palm on the strings, and a strum (the three
 * strings speak a few ms apart, down on the beat, up on the offbeat).
 * No samples: synthesized, like every rebetiko instrument here.
 *
 * Instrument 2 (draft breakbeat) is a separate electric guitar on this
 * same path, NOT the Synth 2 lead: the lead keeps the loud Prodigy-style
 * synth riff Jiannis liked, and this voice adds the real guitar under it
 * (as Prodigy had both). v17: the v14 sample 4 he picked
 * (checks/guitar_samples_v14.py, guitar-4-metal-tight-dark) with the
 * ChatGPT v16 transfer corrections -- string output is the read (ap),
 * not the loop feedback (y); DI gain proof-calibrated (0.668, not
 * 0.55); string loop at half rate so the generated MIDI 36..59
 * phrase fits inside the 384 line without octave folding.
 * Accent = strummed root+fifth power chord, plain = palm root.
 * KOMP_LEVEL seats it after the amp; dens/damp pots do not bend it
 * (one fixed amp). DI/amp state reuses the body-coefficient fields +
 * gtr_state[8]; body_x1/body_y1 carry the half-rate interp state. */
#pragma once
#include <stdint.h>

#define KOMP_VOICES 3
#define KOMP_LINE 384
#define KOMP_INSTRUMENTS 3  /* 0 Kithara, 1 Baglamas, 2 E-Guitar (draft) */

enum { KOMP_LEVEL, KOMP_INSTR, KOMP_DENS, KOMP_DAMP, KOMP_NPARAMS };

typedef struct {
    int16_t line[KOMP_LINE];
    int32_t pos;
    float len_f;
    float ap_x, ap_y, ap_prev;
    float ap_a;                     /* allpass coeff, set at excitation (0.2.26) */
    float g;                        /* loop gain (damping + sustain) */
    float env;                      /* output level: ramps up, damped down */
    float body_x1, body_x2, body_y1, body_y2;
    union {                         /* body coeffs; on the E-Guitar these
                                     * 15 floats (3 voices) are DI/amp
                                     * filter state scratch (v16) */
        struct { float body_b0, body_b1, body_b2, body_a1, body_a2; };
        float body_c[5];
    };
    int32_t delay_left;             /* strum: samples until this string speaks */
    int32_t gate_left;              /* samples until the palm damps it */
    uint32_t age;                   /* E-Guitar: samples since excitation (steal oldest) */
    int32_t fade_left;              /* E-Guitar steal: 5 ms fade before reuse */
    float fade_start, pending_vel;
    uint8_t note, active, palm;     /* palm: E-Guitar palm-muted string */
    uint8_t pending_note, pending_mode; /* mode 0 open, 1 palm, 2 chord string; 255 none */
    int32_t pending_delay;
} komp_voice_t;

typedef struct {
    komp_voice_t voice[KOMP_VOICES];
    float level, damp;
    uint8_t dens;                   /* chop density pot (the engine reads it) */
    uint8_t voice_cap;              /* overload guard: strings per chop (0.2.26) */
    uint8_t last_up;                /* last chop's strum direction (guard palm) */
    int instrument;                 /* 0 = Kithara, 1 = Baglamas, 2 = E-Guitar */
    uint32_t rng;
    float gtr_state[8];             /* E-Guitar SYNTH 3 tone controls
                                     * (2026-12-18): [0..3] CUTOFF/RESO/
                                     * ENV/MOD knobs, [4] filter-env
                                     * state, [5] log2 cutoff (gliding),
                                     * [6] Q (gliding), [7] LEVEL gain.
                                     * Reuses the old v16 amp scratch:
                                     * no new RAM/pool. Centre 64/64/64/64
                                     * and LEVEL 127 = approved sound. */
    /* Guitar C canon: sequencer events repeat one bar later, exactly
     * as the approved C render overlapped its 14-eighth phrase every
     * 8 eighths. Small fixed queue, no allocation. */
    struct { int32_t left; float vel; uint8_t note, mode; } canon[16];
    uint8_t canon_head, canon_tail;
} kompania_t;

void kompania_init(kompania_t *s);
void kompania_set(kompania_t *s, int param, uint8_t value);
uint8_t kompania_get(const kompania_t *s, int param);
/* one chop: the chord's three notes, strummed (up = offbeat up-strum).
 * On the E-Guitar this delegates to kompania_guitar(notes[0], accent=!up),
 * so the rebetiko chop path and the knob preview stay safe on it. */
void kompania_chop(kompania_t *s, const uint8_t notes[KOMP_VOICES], float velocity, int up);
/* one electric-guitar event (instrument 2 only), Guitar C modes:
 * 0 = open single, 1 = palm single, 2 = root+fifth power chord.
 * canon_delay > 0 schedules one exact repeat that many samples later
 * (sequencer breakbeat only; live/preview pass 0). */
void kompania_guitar(kompania_t *s, uint8_t note, float velocity, int mode,
                     int32_t canon_delay);
/* SYNTH 3 Edit knobs for the E-Guitar (preset 8 routes here, so the
 * synth3 filter never saw them and the knobs were dead): CUTOFF/RESO/
 * ENV move the amp's speaker lowpass, MOD is amp drive, LEVEL seats
 * the guitar. Centre (64,64,64,64) + LEVEL 127 keeps the approved
 * balance/full-rate coefficients and gain exactly. */
void kompania_guitar_tone(kompania_t *s, int cutoff, int reso, int env,
                          int mod, int level);
void kompania_all_off(kompania_t *s);
int kompania_active(const kompania_t *s);
void kompania_voice_cap(kompania_t *s, int max_voices);
/* adds into out (the lead's buffer: the kompania is part of Synth 2's part) */
void kompania_render_add(kompania_t *s, float *out, int n);
