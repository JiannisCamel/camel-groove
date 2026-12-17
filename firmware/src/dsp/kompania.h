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
 * No samples: synthesized, like every rebetiko instrument here. */
#pragma once
#include <stdint.h>

#define KOMP_VOICES 3
#define KOMP_LINE 384
#define KOMP_INSTRUMENTS 2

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
    float body_b0, body_b1, body_b2, body_a1, body_a2;
    int32_t delay_left;             /* strum: samples until this string speaks */
    int32_t gate_left;              /* samples until the palm damps it */
    uint8_t note, active;
} komp_voice_t;

typedef struct {
    komp_voice_t voice[KOMP_VOICES];
    float level, damp;
    uint8_t dens;                   /* chop density pot (the engine reads it) */
    uint8_t voice_cap;              /* overload guard: strings per chop (0.2.26) */
    uint8_t last_up;                /* last chop's strum direction (guard palm) */
    int instrument;                 /* 0 = Kithara, 1 = Baglamas */
    uint32_t rng;
} kompania_t;

void kompania_init(kompania_t *s);
void kompania_set(kompania_t *s, int param, uint8_t value);
uint8_t kompania_get(const kompania_t *s, int param);
/* one chop: the chord's three notes, strummed (up = offbeat up-strum) */
void kompania_chop(kompania_t *s, const uint8_t notes[KOMP_VOICES], float velocity, int up);
void kompania_all_off(kompania_t *s);
int kompania_active(const kompania_t *s);
void kompania_voice_cap(kompania_t *s, int max_voices);
/* adds into out (the lead's buffer: the kompania is part of Synth 2's part) */
void kompania_render_add(kompania_t *s, float *out, int n);
