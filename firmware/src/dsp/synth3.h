/* SPDX-License-Identifier: GPL-3.0-only */
/* Camel Groove SYNTH 3 (0.2.19): the fifth part, replacing BREAK. One sound
 * family for all eight presets (the prototype renders in
 * work/synth3-renders): two detuned harmonic oscillators + a sine sub an
 * octave below + FM (phase modulation) into a resonant 2-pole lowpass with
 * a cutoff envelope, then an amp ADSR. No samples. Four voices; the lane is
 * mono like the other melodic lanes, live/MIDI keys may stack chords (the
 * TECHNO PAD preset). The four knobs are the same on every preset -- CUTOFF,
 * RESO, ENV, MOD. There is ONE knob set here (the current values);
 * remembering them per preset is the sound mirror's job (ui.c pref_set
 * stores/recalls them in T_S3's spare voice slots), so the DSP, the
 * screen and the saved project can never disagree about a knob. */
#pragma once
#include <stdint.h>
#define SYNTH3_VOICES 4
#define SYNTH3_PRESETS 8
enum { S3_PRESET, S3_CUTOFF, S3_RESO, S3_ENV, S3_MOD, S3_LEVEL, S3_NPARAMS };
typedef struct {
    float ph1, ph2, ph3, ph4, phfm, freq, tfreq, vel;
    float env, fenv, ic1, ic2, age_s;
    uint8_t note, gate, active, stage;
    uint32_t age;
} synth3_voice_t;
typedef struct {
    synth3_voice_t voice[SYNTH3_VOICES];
    uint8_t preset;
    uint8_t knob[4];                      /* CUTOFF/RESO/ENV/MOD, current */
    uint8_t voice_cap;                    /* overload guard: max sounding voices (0.2.26) */
    float level;
    uint32_t age;
} synth3_t;
void synth3_init(synth3_t *s);
void synth3_set(synth3_t *s, int param, int value);   /* S3_*; knobs are the current set */
int synth3_get(const synth3_t *s, int param);
const char *synth3_preset_name(int preset);
void synth3_note_on(synth3_t *s, int note, int accent, int slide);
void synth3_note_off(synth3_t *s, int note);
void synth3_all_off(synth3_t *s);
int synth3_active(const synth3_t *s);
void synth3_voice_cap(synth3_t *s, int max_voices); /* guard: release oldest past the cap */
int synth3_shed_tails(synth3_t *s, float env_max); /* guard: end ungated tails below env_max; gated voices untouched; returns count */
void synth3_render(synth3_t *s, float *out, int n);   /* WRITES mono */
