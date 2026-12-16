/* SPDX-License-Identifier: GPL-3.0-only */
/* One-shot performance loops for CAMEL GROOVE (0.2.29).
 *
 * Sixteen layered synthesized techno-ethnic loops -- no samples, no
 * instrument names, no Hijaz phrases, no drum set: SUBDUB, RUMBLE,
 * ACID, ETHBASS, STAB, DARKCHD, ARP, ETHARP, PLUCK, HOOK, PULSE,
 * OCTARP, BACKCHD, ETHLINE, SPARK, SWELL. Each voice layers a main
 * waveform + an aux layer in its own waveform (chord tone, octave or
 * detuned unison) + a sine sub and/or a breath of noise through a
 * 2-pole SVF with a cutoff envelope, so every loop carries energy in
 * two or three bands and is not masked out by the playing track
 * (0.2.28's sparse drum-like loops measured RMS 0.018-0.067 against
 * 0.11 for the sustained ones and some were inaudible in the mix).
 * Gates are tempo-aware, in sequencer steps; FM only as a short
 * attack transient (PLUCK). Melodic material is natural minor over
 * the root (ROOT FOLLOW tracks the song) with rare flat-2/flat-6
 * ethnic accents, not a rebetiko phrase book.
 *
 * Behaviour:
 *   - patterns live in bar coordinates: while the sequencer plays, a
 *     tap is quantized to the nearest 16th and the loop rotates to
 *     the bar, so offbeat/backbeat points land musically whenever
 *     the key is pressed (first hit at most 3 steps after the
 *     quantized press; the long pads DARKCHD/SWELL start at the
 *     press); stopped, it starts at once. Hits land on the swung
 *     grid; a tap plays one full cycle, holding repeats evolving
 *     over an 8-repeat cycle (filter, velocity, pan, FM index, class
 *     transpose: bass/chord minor progression, arp/melodic walk);
 *   - the black keys throw the last white loop's sound in a rhythm
 *     (triplet, climb, fall, riser, down, long, push, stutter; HOME's
 *     808 MIX fills all eleven black keys, adding bounce, wave, roll).
 *
 * The short-gesture rules are inspired by RhinoTiger's performance
 * one-shots (GPL-3.0); the code and voicings here are our own. Four
 * voices, stolen oldest-first; state lives in the pool. */
#pragma once
#include <stdint.h>

#define OS_NSOUNDS 16
/* scale ids, TB-3PO numbering (seq/tb3po.c SCALES, gen.scale) */
enum { OS_SCALE_MIN, OS_SCALE_PHRY, OS_SCALE_HARM, OS_SCALE_MPEN,
       OS_SCALE_DOR, OS_SCALE_MAJ, OS_SCALE_HIJ, OS_SCALE_OUSAK,
       OS_SCALE_RAST, OS_SCALE_SABAH, OS_SCALE_HIJKAR, OS_NSCALES };
#define OS_NTHROW 8        /* the throws on the ordinary 1-SHOT pages */
#define OS_NTHROW_ALL 11   /* HOME 808 MIX: every black key throws */
#define OS_VOICES 4
#define OS_SCHED 6

typedef struct {
    float ph, ph_aux, ph_sub, ph_m; /* oscillator phases, turns */
    float freq, freq_tgt, glide_k;  /* pitch and its one-pole glide */
    float blep_k;                   /* polyBLEP edge width (sr / freq) */
    float width;                    /* pulse width */
    float ratio, idx, idx_k;        /* FM transient: ratio, index, decay */
    float env, env_k, sustain;      /* amplitude envelope */
    float atk, atk_step;            /* attack ramp 0..1 */
    float noise, nlp, nhp, noise_lp;/* noise layer mix / shaping */
    float aux_ratio, aux_level;     /* chord tone (same waveform) */
    float sub_level;                /* sine an octave under */
    float f0, f1, fenv, fenv_k;     /* SVF cutoff: start, end, env */
    float damp, sv_low, sv_band;    /* SVF damping and state */
    float drive, drive_comp;        /* soft clip (bass / stab) */
    float lfo_ph, lfo_inc, lfo_depth;
    float dc_x, dc_y;               /* DC blocker */
    float pan_l, pan_r, level;
    float last_l, last_r;           /* last sample out (the steal fade) */
    float fade_l, fade_r;           /* a stolen voice's tail, fading out */
    uint16_t fade_n;                /* samples of tail left */
    uint32_t t, gate_left;          /* samples since trigger; gate left */
    uint16_t burst_t;               /* clap burst counter */
    uint8_t sound, active, wave, fmode, choke_group, choked, burst, aux_wave;
    uint32_t age;
} os_voice_t;

typedef struct {
    int32_t next_in;                /* samples until the next hit */
    uint32_t step;                  /* one 16th, samples */
    uint16_t swing;                 /* the odd 16th's lateness, samples */
    uint16_t pos12;                 /* grid position of the last hit, twelfths
                                     * of a step from an even step (swing) */
    uint8_t sound, kind;            /* kind: 0 = white-key loop, 1..11 = throw + 1 */
    uint8_t count, total;           /* loop hits fired / in the loop (throws: hits) */
    uint8_t rep;                    /* loop repeats so far (the hold evolution) */
    uint8_t active, held, fired;    /* hits fired this cycle (rotation) */
} os_sched_t;

typedef struct {
    os_voice_t voice[OS_VOICES];
    os_sched_t sched[OS_SCHED];
    uint32_t rng, age, triggers;
    uint8_t root;                   /* root MIDI note the loops hang on */
    uint8_t voice_cap;              /* overload guard: max sounding voices */
    uint8_t last;                   /* the last white sound (the throws' sound) */
    uint8_t scale;                  /* OS_SCALE_*: the song's scale (in the pad byte) */
    float last_freq;                /* the last triggered carrier frequency */
} oneshot_t;

void oneshot_init(oneshot_t *s);
void oneshot_set_root(oneshot_t *s, int root_midi);   /* root only, scale kept */
/* the song's key: root MIDI note + OS_SCALE_*; read at every hit, so
 * held loops and the REC LOOP follow a root/scale change at once */
void oneshot_set_key(oneshot_t *s, int root_midi, int scale);
/* a white key: down schedules the loop after `delay` samples (the engine
 * quantizes it to the nearest 16th) and repeats it while held, on the
 * swung grid: `swing` is the odd 16th's lateness in samples, `parity`
 * the quantized step's parity, and `bar_pos` that step's position in the
 * bar (0..17, -1 while stopped). Patterns live in bar coordinates, so
 * while playing the loop is rotated to the bar: the first hit is the
 * pattern's next musical point (offbeat stabs land on offbeats, the
 * backbeat chord on the backbeat) whenever the key is pressed, at most
 * a few steps later; the two long pads (DARKCHD, SWELL) start at the
 * press. Stopped, the loop starts at its first hit at once. Up stops
 * the repeats (a tap released before its first hit still plays once) */
void oneshot_key(oneshot_t *s, int sound, int down, uint32_t delay, uint32_t step,
                 uint32_t swing, int parity, int bar_pos);
/* a black key: throw `sound` in rhythm `kind` (0..OS_NTHROW_ALL-1), first hit
 * after `delay` samples, `step` = one 16th, swing/parity as oneshot_key */
void oneshot_throw(oneshot_t *s, int kind, int sound, uint32_t delay, uint32_t step,
                   uint32_t swing, int parity);
int oneshot_active(const oneshot_t *s);          /* a voice or a schedule lives */
void oneshot_voice_cap(oneshot_t *s, int max_voices);
uint32_t oneshot_triggers(const oneshot_t *s);   /* hits fired since init (tests) */
int oneshot_last(const oneshot_t *s);
/* adds into the dry stereo pair and the mono reverb/delay sends */
void oneshot_render_add(oneshot_t *s, float *dry_l, float *dry_r, float *rev, float *dly,
                        float rev_g, float dly_g, int n);
const char *oneshot_name(int i);
const char *oneshot_throw_name(int i);
