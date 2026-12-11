/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X pattern model: 32 patterns, each holding the 808, three melodic parts and the break.
 *
 * Plain data, no pointers, so a pattern copies with an assignment and the project
 * stores the bytes. The UI edits these in place from the main loop while the
 * sequencer reads them in the audio ISR: every field the sequencer reads is a
 * single byte or an aligned 32-bit word, so a read never sees half a write. A drum row is
 * two words (steps 1-32, 33-64): sm_get / sm_flip below. */
#pragma once
#include <stdint.h>

#define NPAT 32
#define NSTEPS 64
#define NSW (NSTEPS / 32)            /* 32-bit words in a row of steps */
#define NDRUM 11                     /* tracks per drum machine: the 11 black keys */
#define NKIT 1                       /* one drum machine remains: 808 */
#define NBASS 2                      /* two audio melodic slots: 303 A and dedicated Synth 1 bass */
#define NSEQ_BASS 3                  /* sequenced melodic lanes: 303 A, Synth 1, Synth 2 */

enum { RATE_16, RATE_16T, RATE_32, RATE_8T, NRATES };      /* step length */
enum { DIR_FWD, DIR_REV, DIR_PINGPONG, DIR_RANDOM, NDIRS };  /* 303 playback direction */
enum { G_REST, G_NOTE, G_TIE };                             /* 303 step gate */

/* 303 step: one byte of note, one of flags */
#define BS_GATE_MASK 0x03u
#define BS_ACCENT 0x04u
#define BS_SLIDE 0x08u                /* slide INTO the next step (303 semantics) */
typedef struct {
    uint8_t note;                     /* MIDI note */
    uint8_t flags;                    /* gate | BS_ACCENT | BS_SLIDE */
} bstep_t;

/* TB-3PO settings of one 303 line: the line is reproducible from these and the seed */
typedef struct {
    uint8_t density, accent, slide;   /* probabilities 0..100 % */
    uint8_t oct_range;                /* 1..3 */
    uint8_t root;                     /* 0 = C .. 11 = B */
    uint8_t scale;                    /* tb3po.h SCALES */
    uint8_t base_oct;                 /* octave of the root: note = 12 * (base_oct + 1) + root */
    uint8_t mutate_bars;              /* auto-mutate every N bars, 0 = off */
    uint32_t seed;
} tb3po_cfg_t;

typedef struct {
    bstep_t step[NSTEPS];
    uint8_t len;                      /* 1..64 */
    uint8_t rate;                     /* RATE_* */
    uint8_t dir;                      /* DIR_* */
    uint8_t transpose;                /* semitones + 24 (24 = none), applied when played */
    tb3po_cfg_t gen;
} bpart_t;

typedef struct {
    uint32_t hit[NDRUM][NSW];         /* step s (sm_get): the instrument plays */
    uint32_t accent[NSW];             /* the total-accent row */
    uint8_t len;                      /* 1..64 */
    uint8_t rate;
    uint8_t rsv[2];
} dpart_t;

/* BREAK: the generator's settings (dsp/breaks.h) and the steps it may play on */
enum { BRK_COMPLEX, BRK_ANCHOR, BRK_ROLL, BRK_FILL, BRK_R2, BRK_R3, BRK_R4, BRK_R8,
       BRK_PHRASE, BRK_BCHANCE, BRK_ALEN, BRK_BLEN, BRK_NSET };
typedef struct {
    uint32_t steps;                   /* bit s = the break may sound on 16th s of the bar */
    uint8_t set[BRK_NSET];            /* breaks.h param values, in BRK_* order */
    uint8_t slot_a, slot_b;           /* loop A / B: the built-in bank, then the user slots (engine_brk_slot_names) */
    uint8_t rsv[2];
    uint8_t slice[16];                /* per 16th: 0 = the generator chooses, 1..8 = loop A's slice 1..8 */
} brkpart_t;

typedef struct {
    dpart_t drum[NKIT];
    bpart_t bass[NSEQ_BASS];
    brkpart_t brk;
    uint8_t swing;                    /* 0..100: 0 = straight (50 %), 100 = 75 % shuffle */
    uint8_t komp;                     /* bit 0: a rebetiko song (the kompania may accompany it) */
    uint8_t rsv[2];
} pattern_t;

static inline int bstep_gate(const bstep_t *s) { return s->flags & BS_GATE_MASK; }

/* a row of steps (NSW words): step s */
static inline int sm_get(const uint32_t *m, int s) { return (int)((m[s >> 5] >> (s & 31)) & 1u); }
static inline void sm_flip(uint32_t *m, int s) { m[s >> 5] ^= 1u << (s & 31); }
static inline void sm_set(uint32_t *m, int s) { m[s >> 5] |= 1u << (s & 31); }
static inline int sm_any(const uint32_t *m)
{
    uint32_t a = 0;
    int k;
    for (k = 0; k < NSW; k++)
        a |= m[k];
    return a != 0;
}

/* default empty pattern: 16 steps, straight, 303 lines empty with TB-3PO defaults */
void pattern_init(pattern_t *p, uint32_t seed_a, uint32_t seed_b);

/* Deterministic melodic generator for the two future synth lanes. The generated
 * notes use the existing bpart_t step representation, so the sequencer can play
 * them without changing its timing or MIDI path. scale: 0 major, 1 natural minor,
 * 2 dorian, 3 phrygian, 4 minor pentatonic, 5 major pentatonic, 6 hijaz (rebetiko). */
void pattern_generate_melodic(bpart_t *part, uint8_t root, uint8_t scale,
                              uint8_t density, uint8_t complexity,
                              uint8_t octave_range, uint32_t seed);
/* Allocation-free 808 groove generator. New patterns retain the current kick/snare
 * backbone; mutation makes a restrained variation of the current drum pattern. */
void pattern_generate_drums(dpart_t *part, uint32_t seed);
void pattern_mutate_drums(dpart_t *part, uint32_t seed, uint8_t amount);
/* Rebetiko (one page): a whole song, not a variation. Zeibekiko 9/8 drums
 * (18 sixteenths, groups 4+4+4+6), a melody on the Synth 2 lane in the given
 * scale (6 = Hijaz, the rebetiko scale), and a
 * root bass line on the Synth 1 lane; the 303 A lane is silenced (the rebetiko
 * is its own song). The UI asks first when that lane has notes (ui.c: OCT+ on
 * the REBETIKO page), so this only clears it with an empty lane or a yes.
 * seed_notes, when given, are the phrase's first notes and set its root: the
 * user plays 1-2 notes, the generator continues from them. The same seed
 * notes always continue the same way. */
void pattern_generate_zeibekiko_drums(dpart_t *part, uint32_t seed);
void pattern_generate_rebetiko(pattern_t *p, uint8_t root, uint8_t scale, uint32_t seed,
                               const uint8_t *seed_notes, int n_seed);
void pattern_mutate_rebetiko(pattern_t *p, uint32_t seed);
/* The kompania's harmony: the chord of one zeibekiko group (0..3, the groups
 * are steps 0-3, 4-7, 8-11, 12-17), derived from the melody lane's notes in
 * that group and the song's root/scale, so the accompaniment (engine.c) and
 * the following bass (below) always agree, and both follow the user's edits
 * to the melody. notes[3] is the chord voiced for the kompania strings
 * (root around MIDI 48-59, third and fifth above); *bass_pc, when given, is
 * the chord root's pitch class for the Synth 1 bass. */
void pattern_rebetiko_chord(const pattern_t *p, int group, uint8_t notes[3], uint8_t *bass_pc);
