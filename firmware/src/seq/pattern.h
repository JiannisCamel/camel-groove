/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X pattern model: 32 patterns, each holding the 808 and four melodic parts
 * (303 A, Synth 1, Synth 2, Synth 3 -- Synth 3 replaced BREAK in 0.2.19).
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
#define NSEQ_BASS 4                  /* sequenced melodic lanes: 303 A, Synth 1, Synth 2, Synth 3 */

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

typedef struct {
    dpart_t drum[NKIT];
    bpart_t bass[NSEQ_BASS];
    uint8_t swing;                    /* 0..100: 0 = straight (50 %), 100 = 75 % shuffle */
    uint8_t komp;                     /* bit 0: a rebetiko song (the kompania may accompany it);
                                       * bit 1: a section arrangement is stored in the lanes'
                                       * spare steps (pattern_apply_section); bit 2: techno */
    uint8_t rsv[2];                   /* rsv[0]: bits 0-1 the section in the playing window
                                       * (0..3), bit 2 PAT_WIN_DIRTY (below); rsv[1]: the
                                       * AUTO stage/bars (sequencer.c) */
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
/* Rebetiko (one page): a whole song, not a variation -- TECHNO REBETIKO
 * since 0.2.19: zeibekiko 9/8 (18 sixteenths, groups 4+4+4+6) with a techno
 * groove underneath (four-on-the-floor kick on the group starts, backbeat
 * clap, hats on every 16th, open-hat offbeats), a melody on the Synth 2 lane
 * in the given scale (6 = Hijaz), a rolling Synth 1 bass following the
 * harmony, and techno layers on the 303 A (sparse Hijaz offbeats) and
 * Synth 3 (chord stabs answering the melody). The UI asks first when the
 * 303 lane has notes (ui.c: OCT+ on
 * the REBETIKO page), so this only clears it with an empty lane or a yes.
 * seed_notes, when given, are the phrase's first notes and set its root: the
 * user plays 1-2 notes, the generator continues from them. The same seed
 * notes always continue the same way. */
void pattern_generate_zeibekiko_drums(dpart_t *part, uint32_t seed);
/* DRAFT HASAPIKO: true 2/4 drums (16 sixteenths = two 2/4 bars),
 * not zeibekiko 9/8. pattern_is_hasapiko reads the flag stored in
 * drum[0].rsv[0] bit 2 (ethnic style uses bits 0-1 only). */
void pattern_generate_hasapiko_drums(dpart_t *part, uint32_t seed);
int pattern_is_hasapiko(const pattern_t *p);
/* DRAFT REBETIKO REMIX (ChatGPT report, Jiannis 2026-12-22): new
 * techno-rebetiko patterns carry drum[0].rsv[0] bit 3 (world bits
 * 0-1, hasapiko bit 2): stable four-on-the-floor kick in every
 * section, no cowbell, toumbeleki DUM/TEK on the tom voices.
 * Old saved patterns read clear and derive exactly as live. */
#define REB_REMIX 8u
int pattern_is_reb_remix(const pattern_t *p);
/* DRAFT REBETIKO SLOWDRUMS (Jiannis 2026-12-22 20:56): some/fast NEW
 * remix tracks carry drum[0].rsv[0] bit 7 -- the bouzouki is contained
 * ONLY in the central THEME/ANSWER windows (build/drop). The stored
 * theme/answer stay FULL original, so INTRO/ENDING derive whole,
 * note-for-note as the remix-slow draft, and drums/bass/Synth 3/
 * kompania/cast/tempo are exactly remix-slow. Bit 7 is free in
 * live/remix-slow (bits 0-1 world, 2 hasapiko, 3 remix; ethnic style
 * reads bits 0-2 only). Bits 4-6 (16/32/64) are deliberately NOT
 * reused: the intermediate sparse/toumbeleki/central drafts used
 * them, so patterns saved by those drafts -- and live/slow saved
 * patterns -- read bit 7 clear and play exactly as before, with no
 * retroactive thinning. */
#define REB_CENTRAL_SPARSE 128u
/* LONG GREEK PHRASE (Jiannis 2026-12-24): new two-deck tracks carry
 * rsv[0] bit 4 -- bouzouki plays one composed 72-step Greek phrase
 * (64 hasapiko) over the 4 loop phases, Greek rhythm, turnaround
 * home; no central thinning, no melody-arc note moving. Old saved
 * patterns read clear and play exactly as before. */
#define REB_LONG_GREEK 16u
int pattern_is_reb_long_greek(const pattern_t *p);
int pattern_is_reb_central_sparse(const pattern_t *p);
/* DRAFT REBETIKO DARBUKA (Jiannis 2026-12-22, ChatGPT specs): NEW
 * techno-rebetiko tracks carry drum[0].rsv[1] bit 4 -- a synthetic
 * membrane darbuka (DUM on the LT row, TEK on the HT row, engine.c
 * routes those hits to drum808's membrane voice) with its own
 * DUM/TEK figure and a strictly clean four-on-the-floor kick
 * (0/4/8/12, no push/fill kick, every section). rsv[1] bits 0-1
 * are the loop length and bits 2-3 the phase, so bit 4 is free in
 * live/slowdrums and every earlier draft: old saved patterns read
 * clear and derive/play exactly as before (tom toumbeleki, levels
 * 38/30). loop_set_phase preserves it. */
#define REB_DARBUKA_RSV1 16u
int pattern_is_reb_darbuka(const pattern_t *p);
/* DRAFT TECHNO-REBETIKO 2 (Jiannis 2026-12-23: live 0.2.68 heard
 * Greek but not techno, some tracks Cuban/Latin, bass/synth always
 * the same): NEW tracks carry drum[0].rsv[1] bit 5 -- a real techno
 * layer over the Greek song (acid 303 line, techno SYNTH 3 figures,
 * varied bass families/presets, straight grid, techno hats, kompania
 * seated behind). Bouzouki/darbuka/continuous kick/intro-ending whole
 * unchanged. Old saved patterns read clear and play exactly as live. */
#define REB_TECHNO2_RSV1 32u
int pattern_is_reb_techno2(const pattern_t *p);
/* TECHNO2 v2 (Jiannis 2026-12-23: bouzouki played well, do not bury
 * it; 303 too loud/acid in almost every track): the 303 gets a ROLE
 * per track, stored in drum[0].rsv[1] bits 6-7 (free in every saved
 * pattern; loop_set_phase preserves them). Only some tracks are acid
 * lead; others use the 303 as the bass, soft/low, or sparse. */
#define REB_303_ACID 0
#define REB_303_BASS 1
#define REB_303_SOFT 2
#define REB_303_SPARSE 3
int pattern_reb_303_role(const pattern_t *p);
/* DRAFT TWO TURNTABLES (Jiannis 2026-12-24, strict; base live
 * 0.2.69 + SOLO/TECHNO audit fixes only): the bouzouki + kompania
 * channel plays the Greek piece only, exactly as live; EVERY other
 * part (808, 303, Synth 1, Synth 3) is a separate techno deck --
 * techno sounds, rhythms and patterns, its own minor material and
 * its own seed, never following the Greek notes, chords, dromos,
 * harmony or Greek rhythm (no darbuka/toumbeleki figure, no
 * harmony-following bass, no chord-following synth, no motif
 * learned from the bouzouki). The decks sync only tempo, section
 * (intro/theme/answer/ending) and the tonic pitch class, so the
 * two records do not clash. No storage bit was free, so the marker
 * is the techno lanes themselves: a two-deck track stores its
 * techno seed in BOTH the 303 and Synth 1 lanes with gen.scale = 0
 * (MIN) and one shared root; every older generated rebetiko track
 * stored the Greek dromos (6..10) there, so old saved patterns
 * read clear and derive exactly as live. New tracks do not set
 * the darbuka bit (LT/HT are plain techno toms again). */
int pattern_is_reb_two_deck(const pattern_t *p);
int pattern_is_reb_deck10(const pattern_t *p); /* GREEK10 pure-techno deck */
int pattern_reb_deck10_style(const pattern_t *p);
/* DRAFT9: stored rebetiko world 0-3, or -1 when not rebetiko
 * (manual regen preserves it; old projects read 0=PIRAEUS). */
int pattern_reb_world(const pattern_t *p);
void pattern_generate_rebetiko_world(pattern_t *p, uint8_t root, uint8_t scale,
                                     uint32_t seed, const uint8_t *seed_notes,
                                     int n_seed, int world);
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

/* Sections (0.2.17, Phase C jam + AUTO): one pattern holds a whole arrangement and the
 * playing window is rewritten from the stored material at a bar line, so the player calls
 * sections live while the loop runs -- never a fixed song playing itself unless AUTO is on.
 * Rebetiko (komp bits 0+1): the melody lane's steps 19-36 store the THEME (the motif,
 * editable there), steps 37-54 the ANSWER; the window (steps 1-18, len 18) is the section
 * playing: INTRO (sparse, from the theme), THEME, ANSWER, ENDING (a cadence derived from
 * the theme). Drums and the following bass are re-derived per section; the kompania
 * follows the window as before. Techno (komp bits 1+2): the full groove is stored in the
 * drum rows' steps 17-32, the 303/Synth 2/Synth 3 lines in steps 33-64, the Synth 1 bass in
 * steps 17-32; the windows (drums/bass 16, 303/Synth 2/Synth 3 32) play INTRO / BUILD / DROP /
 * BREAK. fill adds the bar's fill (tom/snare run, answer push) on top of the section. */
enum { SEC_INTRO, SEC_THEME, SEC_ANSWER, SEC_ENDING, NSEC };   /* techno: INTRO BUILD DROP BREAK */
#define KOMP_REBETIKO 1u
#define KOMP_ARRANGE  2u
#define KOMP_TECHNO   4u
#define KOMP_FORM_SHIFT 3u            /* komp bits 3-4: the AUTO form variant (0.2.23);
                                       * 0 = the original form, so old projects play as before */
#define KOMP_FORM_MASK  (3u << KOMP_FORM_SHIFT)
#define KOMP_EDITSTORE 32u            /* bit 5: per-section user edits are stored
                                       * (delta list in spare steps, pattern.c) */
#define KOMP_FILLWIN   64u            /* bit 6: the window currently shows a fill bar */
#define KOMP_WINOK    128u            /* bit 7: the window is a derived section
                                       * (edits in it may be captured on leaving) */
#define PAT_LOOP8 8u
#define PAT_PHASE_HI 16u
#define PAT_WIN_DIRTY 4u              /* rsv[0] bit 2: the playing window may differ from
                                       * the derived section + stored edits, so leaving it
                                       * must run edit_capture (pattern.c). Clear only when
                                       * pattern_apply_section_phase has just derived the
                                       * window, or edit_capture has just stored it; every
                                       * other write path marks it (ui.c mark_dirty covers
                                       * all UI/knob/note/drum/MIDI-CC edits, sequencer.c
                                       * auto-mutate, project.c load/sanitize, editor.c
                                       * debug POKE) -- when in doubt, mark it: a needless
                                       * capture costs a bar-line burst, a missed one
                                       * loses the player's section edits. Saved with the
                                       * pattern, so a dirty window stays dirty over a
                                       * save/reload; old projects read clear (rsv[0] was
                                       * the plain section) and load marks them anyway. */
void pattern_apply_section(pattern_t *p, int section, int fill);
static inline void pattern_window_mark_dirty(pattern_t *p)
{
    if (p)
        p->rsv[0] = (uint8_t)(p->rsv[0] | PAT_WIN_DIRTY);
}
static inline int pattern_window_dirty(const pattern_t *p)
{
    return p && (p->rsv[0] & PAT_WIN_DIRTY) != 0;
}
/* Long loop (0.2.38): a generated track draws its loop length --
 * 1, 2 or 4 bars (ethnic 16/32/64 steps, rebetiko 18/36/72 zeibekiko
 * steps), larger preferred (20/35/45%). The stored material, cast and
 * seating are unchanged; bars after the first carry a deterministic
 * phase variation (turnaround colour/fill, accents, octave colour)
 * inside the same section, so the exact loop only turns around after
 * the drawn length. Encoded in drum[0].rsv[1] (bits 0-1 length code,
 * bits 2-3 phase; 0 = an old project, plays as before). Per-section
 * user edits are captured against the phase playing and re-applied
 * over every phase. */
int pattern_loop_bars(const pattern_t *p);    /* 1, 2 or 4 */
int pattern_loop_phase(const pattern_t *p);   /* 0..loop_bars-1 */
void pattern_apply_section_phase(pattern_t *p, int section, int fill, int phase);
/* capture the playing window's edits into the per-section store now
 * (project_save calls this: an edit saved without a section change
 * must survive stop/save/reload too) */
void pattern_capture_edits(pattern_t *p);
/* Own sections, safe form (draft3): user edits per section are MIDI/
 * note events in the existing delta store (max 36 events total across
 * the four sections, saved with the pattern/project, no audio, no new
 * storage). This counts one section's stored events for the JAM mark. */
int pattern_section_edit_count(const pattern_t *p, int section);
/* Ethnic techno (0.2.38): the 0.2.26/0.2.34 acid-techno base restored
 * (Hijaz independent-note lines, 303 in front, zeibekiko rim/cowbell
 * figures, full INTRO masks) with an electronic cast only -- no
 * plucked strings, no Dub Stab; SYNTH 3 techno bank only (0.2.39). The style argument and
 * ETH_* values are kept for call compatibility (0.2.37 projects/host
 * scripts); generation ignores them and stores 0. */
/* DRAFT BREAKBEAT (Jiannis 2026-12-17): breakbeat/industrial,
 * Prodigy-style -- broken drums (no four-on-the-floor), 303 attack,
 * synthesized electric-guitar distortion riff (PLUCK E-Guitar, no
 * samples). Two flavours drawn per press: aggressive and soft
 * (moderate tempo, sparser, cleaner guitar), so it is not always
 * fast/aggressive. Stored like the other styles in drum[0].rsv[0]. */
enum { TEC_ACID, TEC_DUB, TEC_ENERGY, TEC_ETHNIC, TEC_BREAK,
       TEC_BREAK_SOFT, TEC_MINIMAL, TEC_MODULATION, NTEC_STYLE };
/* DRAFT3 music: MODULATION is the fifth techno style (value 7, the
 * last free style code in drum[0].rsv[0] bits 0-2): a complex 303
 * phrase that repeats exactly while one generated filter-motion
 * lane (motion.c, 72 B in the existing lane pool) sweeps its
 * cutoff. Energy (2) stays only so old saved patterns recall. */
#define ETH_DUB TEC_ACID
#define NETH_STYLE NTEC_STYLE
/* One press, a whole ethnic-techno track in this pattern (808 groove,
 * Synth 1 bass figure, Synth 2 electronic stabs/lead, Synth 3 techno
 * synth line, acid 303 line, sections stored as above, INTRO in the window
 * and held). The UI asks first when the pattern has notes. */
void pattern_generate_techno(pattern_t *p, uint8_t root, uint32_t seed, uint8_t style);
int pattern_ethnic_style(const pattern_t *p);   /* ETH_* stored in the pattern */
/* DRAFT3: the Acid phrase family a seed draws (0 rolling,
 * 1 syncopated, 2 driving; -1 for other styles) and the MODULATION
 * filter curve: 32 cutoff-pot values (clean range, never a scream)
 * for the 303 window steps, a pure function of the seed the lane
 * was generated from, so ui.c can tell its own generated lane from
 * a lane the player recorded. */
int pattern_acid_family(uint32_t seed, int style);
void pattern_modulation_curve(uint32_t seed, uint8_t val[32]);

/* The playing song's key for the one-shot loops (0.2.44): root pitch
 * class 0..11 and scale in TB-3PO numbering (gen.scale: 0 MIN 1 PHRY
 * 2 HARM 3 MPEN 4 DOR 5 MAJ 6 HIJ). A generated track knows its key:
 * techno stores root+scale on the 303 lane (bass[0] -- the Synth 2
 * lane's gen.scale is always 0 there, which is why reading the key
 * off bass[2] alone could never follow the scale), techno rebetiko
 * on the melody lane (bass[2], Hijaz for AUTO). A manual pattern is
 * read from the notes actually playing (lanes: the four melodic
 * lanes as sequenced, transpose included; bass lanes and downbeats
 * weigh most), scored against every root/scale; with too few notes
 * it falls back to the melody lane's generator root/scale, then to
 * A minor. song may be NULL (manual lanes only). */
void pattern_follow_key(const pattern_t *song, const bpart_t *const lanes[NSEQ_BASS],
                        int *root_pc, int *scale_tb);

/* AUTO variety (0.2.23): one press used to make near-identical tracks --
 * same tempo, same root, same presets, same kit every time (measured:
 * 4 distinct techno drum patterns in 32 seeds, 1 root, 1 tempo, 1 preset
 * set). pattern_auto_vary draws the whole cast from the seed: root,
 * tempo, swing, section-form variant, Synth 3 / Synth 1 / Synth 2
 * presets (Synth 2 stays on the plucked strings for rebetiko; ethnic
 * techno is electronic VA/FM only), kompania, 303 knob settings and the
 * 808 kit's character. The identity stays: Hijaz, zeibekiko/techno
 * groove, sweet-leaning 303. Pure function of the seed, so a host test
 * can measure the distribution; ui.c applies it through pref_set. */
typedef struct {
    uint8_t root;                     /* 0..11 */
    uint8_t tempo;                    /* BPM: rebetiko 120..128, ethnic 124..134 */
    uint8_t swing;                    /* pattern swing 0..100 (drawn small) */
    uint8_t form;                     /* AUTO section-form variant 0..3 */
    uint8_t s3_preset;                /* Synth 3 preset 0..7 */
    uint8_t s3_knob[4];               /* CUTOFF RESO ENV MOD */
    uint8_t s1_preset;                /* Synth 1 bass preset 0..10 */
    uint8_t s2_engine;                /* Synth 2: 0 VA, 1 FM, 2 PLUCK */
    uint8_t s2_preset;                /* preset/instrument within the engine */
    uint8_t komp[4];                  /* kompania: level, instrument, chop density, damp */
    uint8_t p303[12];                 /* 303 pots by BASS303_* index (tune/volume: 255 = leave) */
    uint8_t kit[17];                  /* 808 character, order in pattern.c */
    uint8_t style;                    /* techno style TEC_* (0.2.41) */
    uint8_t s2_rev;                   /* Synth 2 reverb send, techno (0.2.42) */
    uint8_t s2_dly;                   /* Synth 2 delay send, techno (0.2.42) */
    uint8_t p303_rev;                 /* 303 reverb send, drawn per track */
    uint8_t p303_dly;                 /* 303 delay/echo send, drawn per track
                                       * (was fixed 42 on every techno track) */
    uint8_t world;                    /* rebetiko world 0..3 (draft worlds) */
    uint8_t dromos;                   /* rebetiko scale 6..10 HIJ..HIJKAR */
    uint8_t density;                  /* rebetiko melody density by world */
    int8_t s2_shape[8];               /* DRAFT QUALITY Synth 2 shaping offsets
                                       * over the preset: cutoff, reso, attack,
                                       * decay, sustain, release, detune, pulse
                                       * -- one preset, many sounds per track */
    int8_t s2_pan;                    /* Synth 2 pan offset per track */
    int8_t s2_filt;                   /* Synth 2 DJ-filter offset per track */
} auto_vary_t;
void pattern_auto_vary(uint32_t seed, int techno, auto_vary_t *out);
void pattern_deck10_vary(const pattern_t *p, auto_vary_t *v);
/* DRAFT BREAKBEAT: the JAM white 9 genre -- aggressive/soft drawn
 * 60/40, moderate tempo, E-Guitar cast. White 7 techno is untouched. */
void pattern_auto_vary_break(uint32_t seed, auto_vary_t *out);
/* DRAFT pattern-cast: the techno/breakbeat cast for a KNOWN stored style
 * (pattern recall: the pattern remembers its genre, so its instruments
 * come back with it instead of whatever genre was generated last). */
void pattern_auto_vary_style(uint32_t seed, int style, auto_vary_t *out);
/* DRAFT pattern-cast: the techno-rebetiko cast for a KNOWN stored
 * world, exactly as generation seated it. pattern_auto_vary already
 * applied the drawn world (and the minor-PAD swap after it), so the
 * stored world is applied again ONLY when it differs from the drawn
 * one -- the forced-world press. Applying it unconditionally seated
 * the ZEIBEKIKO DUB minor PAD (s3 preset 1) over the TECHNO PLUCK
 * generation had swapped in for a major-third dromos: 1,475 of
 * 10,000 codes recalled a different Synth 3 than they generated
 * with (Jiannis 2026-12-19: the sound changed on pattern return). */
void pattern_auto_vary_world(uint32_t seed, int world, auto_vary_t *out);
/* Cast algorithm version (ChatGPT audit of the intro/ending draft):
 * the draft widened the cast from 8 to 16 combos/style, so recall
 * must know which algorithm GENERATED a saved pattern, or a live
 * pattern would come back with different instruments. ui.c encodes
 * the version in the existing pat_cast_seed marker (no new storage)
 * and sets it here around derivation:
 *   0 = this draft (16 combos, track-aware scoring, clean filters)
 *   1 = live 0.2.65/0.2.66 hybrid-born (8 combos, hybrid seating)
 *   2 = pre-hybrid (8 combos, no hybrid seating)
 *   3 = rebetiko remix recipe (bouzouki always, kithara kompania
 *       20-28/48-56, no TECHNO PLUCK, no CONGA/CLAVE/MARAC kit);
 *       techno derivation never runs version 3.
 * Rebetiko AUTO generation runs version 3; techno version 0. */
void pattern_cast_version(int version);
/* Track-aware cast (draft): after generation (and identically on
 * recall of a draft-born pattern, from its stored lanes) score the
 * 16 curated combos against this track's density / register /
 * movement / drum energy and seat the best fit, seed as tie-break.
 * Guardrails: 303 untouched, breakbeat Prodigy preset 4 and its
 * shape untouched, bouzouki shape zero, techno VA only (no
 * strings), rebetiko strings only (no electronic lead), clean
 * filter caps. No-op for old cast versions. */
void pattern_cast_track(const pattern_t *p, auto_vary_t *v, int techno,
                        uint32_t seed);
/* Factory worlds (draft): setting tables only, no new sound engine.
 * 0 PIRAEUS/Hijaz, 1 SMYRNA/Rast, 2 ZEIBEKIKO DUB/Ousak,
 * 3 HASAPIKO ACID/Sabah. pattern_world_apply seats tempo/density/
 * kompania/cast biases on an auto_vary draw; the canonical dromos
 * is returned by pattern_world_dromos. */
#define NWORLD 4
extern const char *const WORLD_NAMES[NWORLD];
uint8_t pattern_world_dromos(int world);
void pattern_world_apply(auto_vary_t *v, int world, uint32_t seed);
