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
 * (as Prodigy had both). Two strings only -- a root+fifth power chord on
 * accents, a palm-muted root chug on plain notes -- through an asymmetric
 * distortion amp + cabinet in kompania_render_add. It sounds an octave
 * above the written riff (preset transpose +12, root folded to the
 * 44..55 window first, so sounding root 56..67): clear of the bass and
 * the lead synth, and in tune on the 384-sample line, which cannot hold
 * the riff's lowest roots (44/45) at pitch. Pots for the guitar:
 * KOMP_LEVEL = level, KOMP_DENS = amp drive, KOMP_DAMP = palm mute.
 * The amp state reuses voice[2]'s body/envelope fields as scratch (the
 * guitar never sounds that string): RAM headroom is ~2 KiB with a 2 KiB
 * floor in tools/build.py, so the guitar adds no .bss at all. */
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
    int instrument;                 /* 0 = Kithara, 1 = Baglamas, 2 = E-Guitar */
    uint32_t rng;
} kompania_t;

void kompania_init(kompania_t *s);
void kompania_set(kompania_t *s, int param, uint8_t value);
uint8_t kompania_get(const kompania_t *s, int param);
/* one chop: the chord's three notes, strummed (up = offbeat up-strum).
 * On the E-Guitar this delegates to kompania_guitar(notes[0], accent=!up),
 * so the rebetiko chop path and the knob preview stay safe on it. */
void kompania_chop(kompania_t *s, const uint8_t notes[KOMP_VOICES], float velocity, int up);
/* one electric-guitar note (instrument 2 only): accent = root+fifth power
 * chord left to ring, plain = palm-muted root chug. The palm gate, the
 * string ring and the pick are per note; KOMP_DAMP moves both gates. */
void kompania_guitar(kompania_t *s, uint8_t note, float velocity, int accent);
void kompania_all_off(kompania_t *s);
int kompania_active(const kompania_t *s);
void kompania_voice_cap(kompania_t *s, int max_voices);
/* adds into out (the lead's buffer: the kompania is part of Synth 2's part) */
void kompania_render_add(kompania_t *s, float *out, int n);
