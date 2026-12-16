/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X sequencer: runs in the audio ISR, sample accurate.
 *
 * The engine renders a block like this:
 *     while (n) {
 *         k = seq_until_event(&seq, n);       // samples until the next due event (>= 1)
 *         render k samples;
 *         seq_advance(&seq, k, &sink);        // moves time, fires the events now due
 *         n -= k;
 *     }
 * so a step lands on its exact sample, and engine code never sees time.
 *
 * Five parts, each with its own step counter (lengths and rates may differ):
 * 808, 303 A, Synth 1, Synth 2, Synth 3. Each part plays its own
 * pattern (ppat[part]); track t is part t. The clock-source part's length defines the bar: cued
 * patterns (or the next one of a chain, or the song's next bar) start when it wraps, and a
 * part whose pattern changed restarts on step 1 while the others keep running.
 *
 * Song: one entry per bar, each part's pattern and the part mutes. song_on plays it (and
 * loops); song_on + song_rec writes the live state (cues, mutes) into it from song_start on.
 *
 * Clock: internal (BPM) or external (24 ppqn MIDI clock, fed with seq_ext_clock()).
 *
 * Swing delays every second 16th (shuffle: 0 = straight, 100 = 75 %).
 *
 * Swing must never move a part off the beat, however it is turned while playing. So each step has a
 * grid slot, where it falls with no swing; an odd step plays late by the swing, an even one on its
 * slot; and the next step is always scheduled from this step's slot, never from when this step
 * played. A step's lateness then can't carry over to the step after: neither a swing changed between
 * two steps nor two odd steps in a row (a random 303) can leave a part off its grid. To get back to
 * the grid, each part remembers the offset it gave its pending step (swing_delay) and undoes exactly
 * that, rather than working it out again from the current swing, which goes wrong whenever the swing
 * has changed since.
 *
 * Which steps are odd follows the order a part plays them: forward and ping-pong count by position
 * (an odd-length pattern keeps the same groove on every pass), reverse from the step it starts on,
 * random by the steps played since the start. The internal and the external clock use the same
 * rule, so the two agree.
 *
 * 303 semantics (as the TB-303 and Open303's sequencer):
 *   NOTE  plays; the gate falls at half the step, unless the step slides (BS_SLIDE)
 *         or the next step is a TIE, in which case it is held through.
 *   TIE   continues the sounding note (no retrigger); same gate rule.
 *   slide a NOTE following a step with BS_SLIDE glides from the held note
 *         (note_on with slide = 1, envelopes not retriggered).
 *   REST  releases.
 */
#pragma once
#include <stdint.h>
#include "pattern.h"

#define FS 44100u
#define TRK_DRUM 0                    /* + kit: legacy drum slots during the Synth 2 migration */
/* The bar/swing clock is independent of drum-machine identity; the surviving 808 is its source. */
#define TRK_CLOCK TRK_DRUM
#define TRK_BASS0 NKIT
#define NTRACKS (NKIT + NSEQ_BASS)
/* mute bits: kit k voice v = k * NDRUM + v; then the melodic parts */
#define MUTE_BASS0 (NKIT * NDRUM)

/* the mute bits of part p (a drum machine: all its voices) */
static inline uint32_t seq_part_mask(int p)
{
    return p < NKIT ? ((1u << NDRUM) - 1u) << (p * NDRUM) : 1u << (MUTE_BASS0 + p - NKIT);
}

#define NSONG 192
#define SEQ_CH_OFF 0xFFu
/* a step's chance (the T_PROB lanes): 1-100 = that percentage, PROB_COND + k = the cycle k in the order
 * 1:2 2:2 1:3 2:3 3:3 1:4 ... 8:8 (A:B: on the A-th of every B passes of the part's pattern) */
#define PROB_COND 101
#define PROB_NCOND 35                    /* 2 + 3 + ... + 8 */
static inline void prob_cond(int k, int *a, int *b)
{
    int n = 2;
    while (k >= n) {
        k -= n;
        n++;
    }
    *a = k + 1;
    *b = n;
}
#define SONG_REP(b) (((b)->mute >> 5) + 1)    /* a bar plays 1-8 times: mute's bits 5-7 (the parts use 0-4) */
typedef struct {
    uint8_t pat[NTRACKS];             /* each part's pattern */
    uint8_t mute;                     /* bit p = part p muted */
} song_bar_t;
typedef struct {
    uint16_t len;                     /* bars; 0 = empty */
    uint8_t rsv[2];
    song_bar_t bar[NSONG];
} song_t;

typedef struct {
    int (*drum)(void *ctx, int kit, int voice, float vel);      /* 0: the hit did not play (its chance) */
    int (*bass_on)(void *ctx, int part, int note, int accent, int slide);   /* 0 = probability said no: no MIDI */
    void (*bass_off)(void *ctx, int part);
    void (*midi)(void *ctx, uint8_t status, uint8_t d1, uint8_t d2);   /* clock / transport / notes out */
    void (*step)(void *ctx, int part, int step);                        /* UI playhead (optional) */
    void *ctx;
    /* Synth 2 / Synth 3 lanes are routed separately (their own DSP). */
    int (*synth2_on)(void *ctx, int note, int accent, int slide);
    void (*synth2_off)(void *ctx);
    int (*synth3_on)(void *ctx, int note, int accent, int slide);
    void (*synth3_off)(void *ctx);
} seq_sink_t;

typedef struct {                      /* one part's runtime */
    uint8_t pos;                      /* current step */
    int8_t pp_dir;                    /* ping-pong direction */
    uint8_t started;                  /* the first step has fired since start */
    uint8_t sounding;                 /* 303: a note is held */
    uint8_t held_note;
    uint8_t odd;                      /* the last step fired was odd, counted from the start (kept for
                                       * every part; only a random 303 reads it, as its positions don't
                                       * tell its order) */
    uint32_t to_next;                 /* samples to the next step (Q8 fraction) */
    uint32_t swing_delay;             /* how long after its grid slot the next step plays, Q8 (see Swing) */
    uint32_t step_len;                /* the step playing: its length, Q8 (to_next when it fired) */
    uint32_t to_off;                  /* 303: samples to the gate falling, Q8; 0 = none */
    uint32_t rng;                     /* DIR_RANDOM and auto-mutate */
    uint16_t bars;                    /* wraps since the pattern started (auto-mutate) */
    uint8_t ext_ticks;                /* external clock: ticks into this step */
} seq_track_t;

typedef struct {
    pattern_t *pat;                   /* NPAT patterns (the project's) */
    song_t *song;                     /* the project's song (may be 0) */
    volatile uint8_t playing;         /* 1 = running */
    volatile uint8_t ppat[NTRACKS];   /* the pattern each part plays */
    volatile uint8_t pcue[NTRACKS];   /* each part's cued pattern (0xFF = none) */
    volatile uint8_t chain_a, chain_b;/* chain range (whole patterns); a == b = no chain */
    volatile uint8_t song_on;         /* 1 = the song decides the patterns, bar by bar */
    volatile uint8_t song_rec;        /* with song_on: write the live state into the song */
    volatile uint16_t song_pos;       /* bar playing */
    volatile uint16_t song_start;     /* bar PLAY starts at */
    volatile uint8_t ext;             /* 1 = following an external clock */
    volatile uint8_t send_clock;      /* 1 = emit MIDI clock + transport when internal */
    volatile uint8_t send_notes;      /* 1 = echo the sequence on MIDI, on each part's channel */
    volatile uint8_t ch[NTRACKS];     /* each part's MIDI channel, 0-15 (in and out); SEQ_CH_OFF = none */
    uint8_t song_rep;                 /* the song bar playing: its passes still to play (SONG_REP) */
    volatile uint32_t mute;           /* MUTE_* bits */
    volatile uint32_t vmute;          /* drum tracks muted on their own (bit k * NDRUM + v): kept apart from
                                       * the part mutes, which the song and HOME set as a whole */
    const uint16_t *pat_mute;         /* per-pattern closed mixer, NPAT packed words (bits 0-4 channels,
                                       * bits 5-15 drum tracks), the project's; 0 = none (perf bench) */
    volatile uint16_t perf16;         /* the 16 performance effects held/latched (FX16_* bits): the UI
                                       * sets them, the engine's perf16_process reads them. Runtime
                                       * only: never saved, never in a pattern. (Was perf+perf2, two
                                       * bytes: same size, so no RAM moves.) */
    volatile uint8_t jam;             /* sections/AUTO (0.2.17), in rep_step's old byte (the
                                       * struct's size is load-bearing): bits 0-1 section
                                       * playing, 2-3 section queued, 4 queued valid,
                                       * 5 AUTO on (stage/bars: pattern rsv[1]),
                                       * 6 a fill bar is playing (plain next bar) */
    volatile uint8_t accent_q7;       /* drum velocity of a non-accented hit, of 127 */
    float bpm;                        /* internal tempo (UI writes; read per step) */
    float ext_bpm;                    /* tempo measured from the external clock */
    float ext_bpm_steady;             /* the same over whole beats, moved only past 0.4 %: the effects' (0 = none yet) */
    uint32_t ext_beat;                /* samples in the beat being measured, and its clocks so far */
    uint8_t ext_nbeat;
    seq_track_t t[NTRACKS];           /* TRK_DRUM, TRK_BASS0.. */
    uint32_t clk_to_next;             /* internal: samples to the next MIDI clock, Q8 */
    uint32_t ext_since;               /* samples since the last external clock (tempo estimate) */
    uint32_t ext_period;              /* smoothed samples per external clock, Q8 */
    volatile uint32_t ext_pending;    /* external clocks received, not yet consumed */
    volatile uint8_t req_start, req_stop, req_cont; /* transport requests from the UI / MIDI */
    volatile uint8_t req_sync;        /* a tap: back to the quarter's start (seq_sync) */
    uint32_t mut_rng[NSEQ_BASS];          /* auto-mutate random streams */
    uint8_t bass_notes_out[NSEQ_BASS];    /* note echoed on MIDI + 1 (0 = none: note 0 is a note
                                           * too), for the note off */
    uint8_t bass_ch_out[NSEQ_BASS];       /* the channel that note went out on: a channel change
                                           * (or OFF) while it sounds must not strand it */
    volatile uint32_t runtime_gen;        /* bumped by the ISR when it writes the project itself
                                           * (AUTO sections, auto-mutate, song record): the undo
                                           * history must not take those for user gestures */
} seq_t;

/* The 16 performance effects (the one PERFX page of V_FX, 0.2.15, replacing
 * PERFX+PERFX2; 0.2.17 the user's layout): white keys 1-16 in four rows —
 * ECHO/SPRING/PHASER/CHORUS, LOW/HIGH/FLANGE/BAND, SHIMMER/DRIVE/CRUSH/DUB,
 * TREMOLO/PAN/PITCH/SUB DROP — over the whole system, hold = on, release =
 * off smoothly, a double
 * tap latches. The black keys stay one-shot drums. The audio lives in
 * engine.c (perf16_process); nothing here is saved. Own implementation of the
 * behaviour (RhinoTiger-inspired layout, no code taken). */
/* 0.2.17 layout (the user's rows): ECHO SPRING PHASER CHORUS / LOW HIGH
 * FLANGE BAND / SHIMMER DRIVE CRUSH DUB / TREMOLO PAN PITCH SUB DROP.
 * LOW/HIGH/FLANGE/BAND/DUB keep their 0.2.15/16 bits and smooth moves. */
enum { FX16_ECHO = 1u << 0, FX16_SPRING = 1u << 1, FX16_PHASER = 1u << 2, FX16_CHORUS = 1u << 3,
       FX16_LOW = 1u << 4, FX16_HIGH = 1u << 5, FX16_FLANGE = 1u << 6, FX16_BAND = 1u << 7,
       FX16_SHIMMER = 1u << 8, FX16_DRIVE = 1u << 9, FX16_CRUSH = 1u << 10, FX16_DUB = 1u << 11,
       FX16_TREMOLO = 1u << 12, FX16_PAN = 1u << 13, FX16_PITCH = 1u << 14, FX16_SUB = 1u << 15 };

void seq_init(seq_t *s, pattern_t *patterns);
uint32_t seq_until_event(seq_t *s, uint32_t n);
void seq_advance(seq_t *s, uint32_t k, const seq_sink_t *o);

/* main loop / MIDI side (all are flag writes picked up at the next block) */
void seq_start(seq_t *s);             /* from step 1 of the current (or cued) pattern */
void seq_stop(seq_t *s);
void seq_continue(seq_t *s);
void seq_sync(seq_t *s);              /* a tap: every part to the clock source's nearest quarter, now */
void seq_ext_clock(seq_t *s);         /* one 24-ppqn tick (USB MIDI 0xF8) */
void seq_cue(seq_t *s, int pattern);  /* every part, at the end of the bar (now, if stopped) */
void seq_cue_part(seq_t *s, int part, int pattern);
void seq_chain(seq_t *s, int a, int b);
int seq_cue_of(const seq_t *s, int part);   /* the part's cued pattern, or -1 */
int seq_part_muted(const seq_t *s, int part);
void seq_apply_pat_mutes(seq_t *s);   /* the playing patterns' own mixer mutes into mute/vmute */

/* steps of one part's rate, in samples Q8 (no swing) at the current tempo */
uint32_t seq_step_q8(const seq_t *s, int rate);
uint32_t seq_swing_q8(const seq_t *s);   /* the odd 16th's lateness, Q8 samples (one-shot grid) */
float seq_tempo(const seq_t *s);      /* the tempo in effect (internal or measured) */
float seq_tempo_steady(const seq_t *s);   /* the same, held steady on an external clock: for the delay's time */
int seq_part_len(const seq_t *s, int t);         /* steps in part t's pattern */
int seq_next_step(seq_t *s, int t, int p);       /* the step after p (direction; no commit) */

/* Sections / AUTO (0.2.17): the player calls a section (pattern.h SEC_*) and it
 * lands at the next bar line while the loop runs; calling the section already
 * playing queues its fill bar instead. A manual call switches AUTO off (the
 * player is in charge again). AUTO evolves the arrangement by itself --
 * intro/theme/answer/ending (rebetiko) or intro/build/drop/break (techno),
 * fills on the last bar before a change -- until switched off or a section is
 * called by hand. Stopped, a call applies at once. Song playback pauses both
 * (the song's bars decide). Runtime only: never saved. */
void seq_jam_call(seq_t *s, int section);
void seq_jam_reset(seq_t *s, int section);    /* a fresh arrangement: this section, no queue, AUTO off */
void seq_jam_restart_intro(seq_t *s, int auto_on); /* generated while playing: intro from the downbeat, full bars */
void seq_jam_auto(seq_t *s, int on);
int seq_jam_section(const seq_t *s);          /* SEC_* playing */
int seq_jam_pending(const seq_t *s);          /* SEC_* queued, or -1 */
int seq_jam_auto_on(const seq_t *s);
