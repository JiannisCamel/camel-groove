/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X audio engine; see engine.h. */
#include "engine.h"
#include "plat.h"
#include "../dsp/drum808.h"
#include "../dsp/bass303.h"
#include "../dsp/synth3.h"
#include "../dsp/fxbus.h"
#include "../dsp/master.h"
#include "../dsp/fastmath.h"
#include "../dsp/synthva.h"
#include "../dsp/synthfm.h"
#include "../dsp/pluck.h"
#include "../dsp/kompania.h"
#include "../dsp/oneshot.h"

#define POOL X0X_POOL

/* time per stage of the render, in plat_cycles() units (the CPU's cycles, or the 24 MHz timer):
 * running totals (wrapping; the PERF screen takes differences) and the frames rendered. */
volatile uint32_t eng_prof[ENG_PROF_N], eng_prof_frames;
#define PROF_T(v) uint32_t v = plat_cycles()
#define PROF_ADD(k, t0) (eng_prof[k] += plat_cycles() - (t0))

#ifdef X0X_HOST
volatile uint32_t host_synth2_note_on_calls;
volatile uint32_t host_synth2_note_on_pass;
volatile uint32_t host_synth2_voice_peak;
#endif

/* ---------------------------------------------------------------- state --- */
seq_t seq;
volatile uint8_t eng_step[NTRACKS];
volatile uint16_t eng_peak[NPARTS];
volatile uint8_t eng_hit[NKIT][NDRUM];
int16_t eng_scope[SCOPE_N];
volatile uint32_t eng_scope_w;

static drum808_t d808 POOL;
static bass303_t b303[1] POOL;             /* only 303 A remains a TB-303 DSP instance */
/* Synth 1 is a dedicated bass synth with its own eight-patch FM bank. */
static synthfm_t camel_fm POOL;
/* Synth 2 is a genuinely independent voice bank; its engine and preset do not
 * share note state, envelopes, phase, or preset state with Synth 1. */
static synthva_t camel2_va POOL;
static synthfm_t camel2_fm POOL;
/* Synth 2's third engine, plucked strings: NOT in the pool (the two
 * delay lines are 2,800 B in .bss; RAM headroom is ~1.9 KiB at 0.2.19). */
static pluck_t camel2_pluck;
/* The kompania: the rebetiko song's accompaniment strings (dsp/kompania.h),
 * also .bss, also not in the pool. It sounds only on a rebetiko pattern
 * while Synth 2 is the plucked strings; its pots are Synth 2's 12..15.
 * (v8: no separate breakbeat guitar layer -- the electric character
 * is inside the Synth 2 E-Guitar/Prodigy voice itself.) */
static kompania_t komp;
/* the one-shots: in the pool like the perf16 state */
static oneshot_t oneshot POOL;
static volatile uint8_t os_level POOL, os_root POOL, os_rev POOL, os_dly POOL;
static volatile uint8_t os_scale;   /* OS_SCALE_*: .bss, the pool is full */
/* ---- REC LOOP (0.2.21): one-shot throws recorded into a 1-4 bar loop,
 * quantized to the sequencer's 16th grid, played back with it (the
 * RhinoTiger-style performance looper, our own design). Session only:
 * the events live in the pool, never in the project (no format change,
 * nothing to migrate; a power-off forgets the loop). Compact events,
 * 2 bytes each: pos 7 bits (a 4-bar zeibekiko loop is 72 steps),
 * type 2 (white down / white up / throw kinds 0-7 / throw kinds 8-10,
 * the last three only on HOME 808 MIX's eleven black keys), sound 4,
 * throw kind 3 (kinds 8-10 stored as kind-8 under type 3).
 * 96 events = 192 pool bytes; RAM cost is the handful of state bytes
 * below. Recording a white key records its down and up, so a hold
 * replays as an evolving hold, not a frozen retrigger. REC again
 * overdubs a new layer over the loop; CLEAR wipes it. */
#define OSL_MAXEV 96
#define OSL_EV(pos, type, sound, kind) \
    ((uint16_t)((pos) & 127u) | (uint16_t)((type) << 7) | \
     (uint16_t)(((sound) & 15u) << 9) | (uint16_t)(((kind) & 7u) << 13))
static uint16_t osl_ev[OSL_MAXEV] POOL;
static uint8_t osl_new[OSL_MAXEV / 8] POOL;  /* throws captured this pass: the live
                                              * throw already sounds on their step, so
                                              * the loop must not fire them again there */
static uint8_t osl_mode;              /* 0 idle, 1 armed, 2 recording */
static uint8_t osl_n;                 /* events stored */
static uint8_t osl_len;               /* loop length, steps (0 = none yet) */
static uint8_t osl_bars_cfg = 2;      /* the BARS knob: next recording */
static uint8_t osl_play = 1;          /* the PLAY knob: 0 = loop muted */
static uint8_t osl_full;              /* the event list filled up */
static uint16_t osl_rec_held;         /* sounds whose down this pass recorded */
static uint16_t osl_play_held;        /* sounds the loop is holding now */
static uint16_t osl_live_held;        /* sounds the player's keys hold now */
static uint32_t osl_abs;              /* clock steps fired (next step's index) */
static uint32_t osl_origin;           /* abs index of loop step 0 */
static uint32_t osl_rec_end;          /* abs index recording stops at */
static uint8_t osl_realign;           /* PLAY pressed: loop restarts at step 0 */
static uint8_t osl_was_playing;
static volatile uint8_t osl_st_state, osl_st_count, osl_st_bars, osl_st_pos, osl_st_full;
static volatile uint32_t osl_st_held;  /* play-held bits 0-15, live-held bits 16-31 */
static void osl_publish(void)
{
    osl_st_state = (uint8_t)(osl_mode == 1 ? OSL_ARMED : osl_mode == 2 ? OSL_RECORDING :
                             !osl_n ? OSL_EMPTY : osl_play ? OSL_PLAYING : OSL_MUTED);
    osl_st_count = osl_n;
    osl_st_bars = osl_bars_cfg;
    osl_st_full = osl_full;
    osl_st_held = (uint32_t)osl_play_held | (uint32_t)osl_live_held << 16;
}
int engine_oneshot_loop_state(void) { return osl_st_state; }
int engine_oneshot_loop_count(void) { return osl_st_count; }
int engine_oneshot_loop_bars(void) { return osl_st_bars; }
int engine_oneshot_loop_pos(void) { return osl_st_pos; }
int engine_oneshot_loop_full(void) { return osl_st_full; }
int engine_oneshot_held(void) { return (int)osl_st_held; }
/* One hold schedule per sound, two possible owners: the player's live
 * key and the loop's replay. Ownership is refcounted by the two held
 * masks: only the FIRST down and the LAST up reach oneshot_key. A down
 * from the second owner must not restart the schedule (oneshot_key
 * down replaces it, resetting the hold's evolution), and an up from
 * one owner while the other still holds must not stop the repeats --
 * e.g. holding ARP live over the loop's own ARP hold, then
 * letting go, leaves the loop's hold playing, and vice versa. A tap
 * over the other owner's hold adds no extra hit; the hold just
 * continues. Throws are separate: a throw still takes over a hold of
 * the same sound, as before. */
static void osl_held_key(int sound, int down, int from_loop,
                         uint32_t delay, uint32_t step, uint32_t swing, int parity,
                         int bar_pos)
{
    uint16_t bit = (uint16_t)(1u << (sound & 15));
    uint16_t *mine = from_loop ? &osl_play_held : &osl_live_held;
    uint16_t other = from_loop ? osl_live_held : osl_play_held;
    if (down) {
        if (*mine & bit)
            return;                   /* already ours: no restart */
        *mine = (uint16_t)(*mine | bit);
        if (other & bit) {
            osl_publish();
            return;                   /* shared: the hold continues */
        }
    } else {
        *mine = (uint16_t)(*mine & ~bit);
        if (other & bit) {
            osl_publish();
            return;                   /* the other owner still holds */
        }
    }
    oneshot_key(&oneshot, sound, down, delay, step, swing, parity, bar_pos);
    osl_publish();
}
/* CLEAR and STOP are the player's panic buttons: they also let go of a
 * live-held one-shot, whose key-up may have been lost when the REC state
 * changed under the held key -- otherwise its repeats play on over the
 * clear, the stop and every later track. Mute keeps the live hold. */
static void osl_release_all_held(void)
{
    int i;
    uint32_t step = seq_step_q8(&seq, RATE_16) >> 8;
    for (i = 0; i < 16; i++)
        if ((osl_play_held | osl_live_held) & (1u << i))
            oneshot_key(&oneshot, i, 0, 0, step, 0, 0, -1);
    osl_play_held = 0;
    osl_live_held = 0;
    osl_publish();
}
/* stop the loop's held repeats (mute), unless the player is holding
 * that sound live -- their hold is theirs (the same refcount as
 * osl_held_key: the last owner lets go) */
static void osl_release_held(void)
{
    int i;
    uint32_t step = seq_step_q8(&seq, RATE_16) >> 8;
    for (i = 0; i < 16; i++)
        if ((osl_play_held & (1u << i)) && !(osl_live_held & (1u << i)))
            oneshot_key(&oneshot, i, 0, 0, step, 0, 0, -1);
    osl_play_held = 0;
    osl_publish();
}
/* store an event; its index, or -1 when the list cannot take it. A down
 * or a throw is refused while the room left is only what the recorded
 * holds still need for their ups: a full loop must never lose an up, or
 * the replayed hold repeats forever with no way to let go. */
static int osl_add(int pos, int type, int sound, int kind)
{
    uint16_t ev = OSL_EV((unsigned)pos, (unsigned)type, (unsigned)sound, (unsigned)kind);
    int i, ups = 0;
    for (i = 0; i < osl_n; i++)
        if (osl_ev[i] == ev)
            return i;                 /* already there (an overdub repeat) */
    if (type != 1) {
        uint16_t held = osl_rec_held;
        while (held) { ups += held & 1u; held = (uint16_t)(held >> 1); }
        if (type == 0 && !(osl_rec_held & (1u << (sound & 15))))
            ups++;                    /* this down's own up, still to come */
        if (osl_n + 1 + ups > OSL_MAXEV) {
            osl_full = 1;
            return -1;
        }
    } else if (osl_n >= OSL_MAXEV) {
        osl_full = 1;
        return -1;
    }
    osl_ev[osl_n] = ev;
    return osl_n++;
}
static void osl_new_clear(void)
{
    int i;
    for (i = 0; i < OSL_MAXEV / 8; i++)
        osl_new[i] = 0;
}
/* a live one-shot key/throw, from drain: record it if the loop is
 * recording (or armed and this hit lands on the starting barline) */
/* noinline: per-key/per-step work, not per-sample (target budget) */
__attribute__((noinline)) static void osl_capture(int type, int sound, int kind, int back)
{
    /* the step this hit is quantized to; back: it sounded on the step that
     * just fired (a press just after it), so it belongs to that step */
    uint32_t next = osl_abs - (uint32_t)(back != 0);
    int pos;
    if (!seq.playing || !osl_len)
        return;
    if (osl_mode == 1) {              /* armed: only the barline hit counts */
        int len = seq_part_len(&seq, TRK_CLOCK);
        if (seq.t[TRK_CLOCK].started && seq.t[TRK_CLOCK].pos != len - 1 &&
            !(back && seq.t[TRK_CLOCK].pos == 0))
            return;
        pos = osl_n ? (int)((next - osl_origin) % osl_len) : 0;
    } else if (osl_mode == 2) {
        if (next >= osl_rec_end)
            return;
        pos = (int)((next - osl_origin) % osl_len);
    } else
        return;
    if (type == 0) {                  /* white down */
        if (osl_add(pos, 0, sound, 0) >= 0)
            osl_rec_held = (uint16_t)(osl_rec_held | (1u << (sound & 15)));
    } else if (type == 1) {           /* white up: only a recorded down's */
        if ((osl_rec_held & (1u << (sound & 15))) &&
            osl_add(pos, 1, sound, 0) >= 0)
            osl_rec_held = (uint16_t)(osl_rec_held & ~(1u << (sound & 15)));
    } else {                          /* throw: mark it, so the loop does not
                                       * fire it again on the step the live
                                       * throw is already quantized to */
        int idx = osl_add(pos, kind >= 8 ? 3 : 2, sound, kind >= 8 ? kind - 8 : kind);
        if (idx >= 0)
            osl_new[idx >> 3] = (uint8_t)(osl_new[idx >> 3] | (1u << (idx & 7)));
    }
    osl_publish();
}
static void osl_finish_recording(void)
{
    int i;
    /* a sound still held at the loop's end gets its up on the last step,
     * so the replayed hold cannot repeat forever */
    for (i = 0; i < 16; i++)
        if (osl_rec_held & (1u << i))
            osl_add(osl_len - 1, 1, i, 0);
    osl_rec_held = 0;
    osl_mode = 0;
    osl_new_clear();                  /* from the next pass the loop fires them */
    osl_publish();
}
/* the clock track fired step p (s_step): arm/record/playback advance */
__attribute__((noinline)) static void osl_step(int p)
{
    uint32_t cur = osl_abs++;
    int pos, i;
    if (osl_realign && p == 0) {
        osl_origin = cur;
        osl_realign = 0;
    }
    if (osl_mode == 1 && p == 0) {    /* the barline: recording starts */
        int bar = seq_part_len(&seq, TRK_CLOCK);
        if (bar < 4 || bar > 18)
            bar = 16;
        if (!osl_n) {                 /* a fresh loop takes the BARS knob */
            osl_len = (uint8_t)(bar * osl_bars_cfg);
            osl_origin = cur;
            osl_full = 0;
        }
        osl_rec_end = cur + osl_len;
        osl_mode = 2;                 /* rec_held: a barline hit may already be in */
        osl_publish();
    }
    if (osl_mode == 2 && cur >= osl_rec_end)
        osl_finish_recording();
    if (!osl_len || !osl_n) {
        osl_st_pos = 0;
        return;
    }
    pos = (int)((cur - osl_origin) % osl_len);
    osl_st_pos = (uint8_t)pos;
    if (!osl_play)
        return;                       /* muted: the loop waits, in time */
    {
        uint32_t step = seq_step_q8(&seq, RATE_16) >> 8;
        uint32_t swing = seq_swing_q8(&seq) >> 8;
        for (i = 0; i < osl_n; i++) {
            uint16_t ev = osl_ev[i];
            int type, sound;
            if ((ev & 127u) != (unsigned)pos)
                continue;
            type = (ev >> 7) & 3;
            sound = (ev >> 9) & 15;
            if (type >= 2 && osl_mode == 2 && (osl_new[i >> 3] & (1u << (i & 7))))
                continue;             /* captured this pass: the live throw
                                       * is sounding on this very step */
            oneshot_set_key(&oneshot, os_root, os_scale);
            if (type >= 2)
                oneshot_throw(&oneshot, ((ev >> 13) & 7) + (type == 3 ? 8 : 0),
                              sound, 0, step, swing, pos & 1);
            else
                osl_held_key(sound, type == 0, 1, 0, step, swing, p & 1, p);
        }
    }
}
/* the 1-SHOT REC knobs, through the command queue (drain): action
 * 0 clear, 1 arm, 2 cancel arm/recording, 3 BARS (value 1-4),
 * 4 PLAY on/off (value) */
__attribute__((noinline)) static void osl_control(int action, int value)
{
    switch (action) {
    case 0:
        osl_release_all_held();
        osl_n = 0;
        osl_len = 0;
        osl_mode = 0;
        osl_full = 0;
        osl_rec_held = 0;
        osl_new_clear();
        break;
    case 1:
        if (!osl_mode) {
            int bar = seq_part_len(&seq, TRK_CLOCK);
            if (bar < 4 || bar > 18)
                bar = 16;
            if (!osl_len)
                osl_len = (uint8_t)(bar * osl_bars_cfg);
            osl_rec_held = 0;
            osl_new_clear();
            osl_mode = 1;
        }
        break;
    case 2:
        if (osl_mode == 2)
            osl_finish_recording();   /* cancel = keep what was played */
        else {
            osl_mode = 0;
            osl_new_clear();
        }
        break;
    case 3:
        osl_bars_cfg = (uint8_t)(value < 1 ? 1 : value > 4 ? 4 : value);
        if (!osl_n && !osl_mode)
            osl_len = 0;              /* the next recording re-measures */
        break;
    case 4:
        osl_play = (uint8_t)(value != 0);
        if (!osl_play)
            osl_release_held();
        break;
    default:
        break;
    }
    osl_publish();
}
static int komp_preview;                        /* frames a preview chop may ring while stopped */
#define KOMP_POT0 12                    /* Synth 2 sound pots 12..15: the kompania's */
static volatile uint8_t camel2_engine;    /* 0 = VA, 1 = FM, 2 = plucked strings */
static uint8_t camel2_preset;
static uint8_t camel_synth_preset;

#ifdef X0X_HOST
uint8_t engine_host_synth1_param(int i)
{
    return synthfm_get(&camel_fm, i);
}
uint8_t engine_host_synth2_pluck_param(int i)
{
    return pluck_get(&camel2_pluck, i);
}
int engine_host_komp_instrument(void)
{
    return kompania_get(&komp, KOMP_INSTR);
}
#endif
static synth3_t camel3 POOL;            /* Synth 3, in BREAK's old pool room */
#ifdef X0X_HOST
/* host-test only: is any voice of melodic lane b gated on right now?
 * (stuck-preview scenarios: a released preview must read 0) */
int engine_host_voice_gate(int b)
{
    int i;
    switch (b) {
    case 0: return b303[0].gate != 0;
    case 1:
        for (i = 0; i < SYNTHFM_VOICES; i++)
            if (camel_fm.voice[i].gate) return 1;
        return 0;
    case 2:
        for (i = 0; i < SYNTHVA_VOICES; i++)
            if (camel2_va.voice[i].gate) return 1;
        for (i = 0; i < SYNTHFM_VOICES; i++)
            if (camel2_fm.voice[i].gate) return 1;
        for (i = 0; i < PLUCK_VOICES; i++)
            if (camel2_pluck.voice[i].gate) return 1;
        return 0;
    case 3:
        for (i = 0; i < SYNTH3_VOICES; i++)
            if (camel3.voice[i].gate) return 1;
        return 0;
    default: return 0;
    }
}
#endif
static fxbus_t fx POOL;
static master_t mst;
#define DLY_LEN 88200
static int16_t dly_buf[DLY_LEN] POOL;
static motion_t mot;
static const sound_t *mot_base_snd;    /* the knobs' own values (the project's mirror) */
static uint8_t mot_playing;
static volatile uint8_t mot_on = 1;
static uint8_t mot_was_on = 1;
void engine_motion_enable(int on) { mot_on = (uint8_t)(on != 0); }   /* the ISR releases the knobs */
static volatile uint8_t mot_release_req;
void engine_motion_reset(void) { mot_release_req = 1; }   /* lanes changed under it (undo): knobs back */

/* Overload guard, graded (0.2.26; thresholds as CPU draft5/intro5;
 * shedding order reworked draft6 part C, ChatGPT audit: protect the
 * approved sounds). Dense AUTO tracks on the real FM-1 sat at
 * ~75-95% of a core and crossed 100% with a PERF16 stack / one-shots
 * on top. Three levels with hysteresis; the order is now strictly
 * lower-priority first -- one-shot voices, ungated release tails
 * (808 + the mono FM/SYNTH 3 lanes), PERF16 extras -- and only then
 * the approved 303 / Prodigy (Synth 2 VA, never shed here at all) /
 * bouzouki-kompania:
 *   L1 (avg >70% or a block >82%): one-shots 4->2 voices, PERF16
 *      cost budget 18 (heavy extras SPRING/SHIMMER/PITCH/PHASER/
 *      FLANGE shed; filter/echo/dub/drive/cheap movers stay), 808
 *      tails end at -70 dB, ungated FM/SYNTH 3 tails below -40 dB
 *      end. SYNTH 3 stays 4 voices and kompania stays 3 strings:
 *      L1 must not thin a stacked chord or a chop (the old L1 cut
 *      both, audibly, at a level a healthy dense track can sit in).
 *   L2 (avg >80% or a block >88%): one-shots ->1, PERF16 budget
 *      10, 808 tails -50 dB, ungated tails below -30 dB end,
 *      SYNTH 3 ->3 (stacked live chords only; the mono lane never
 *      notices). Kompania stays 3 strings and the 303 keeps its
 *      full oversampling: the old L2 303-lite step is gone.
 *   L3 (avg >86% or a block >94%): genuine emergency, the old
 *      last resort whole -- 303 lite (no oversampling), SYNTH 3
 *      ->1, kompania ->1 string, one-shots 1, PERF16 budget 4
 *      (filter + echo class), 808 tails -40 dB, ungated tails
 *      below -25 dB end. If L1/L2 shedding is not enough the load
 *      crosses into L3 on the next block and this row applies;
 *      that escalation, not an early cut, is the safety net.
 * Predictive pre-arm (draft6 part C): the section derivation at an
 * arrangement barline (jam_bar/pattern_apply_section_phase in
 * sequencer.c, every bar under AUTO) spikes inside the downbeat
 * block, after guard_apply has already run for that block. When
 * the guard is already at L1 (load proven high) and the clock
 * track is on its last or first step of an arrangement bar whose
 * barline will derive (AUTO, a queued section/fill, a fill
 * restoring, or a long-loop phase advance), the low-priority
 * shedding alone steps up to the L2 row for those two steps and
 * restores after. It never pre-arms from L0 (a healthy track
 * would dip its one-shots/PERF stack every bar for nothing) and
 * never into L3 (no 303-lite/kompania/SYNTH 3 cap change is ever
 * predictive; those follow the measured level only). It reads
 * sequencer state only -- no edit, timing or pattern write -- so
 * it cannot disturb edits or the grid; a wrong guess costs two
 * steps of thinner one-shots/PERF extras, nothing musical.
 * Upgrades are immediate; downgrades always step down one level at a
 * time after a calm stretch (L3->L2: 2 s under 84% avg / 90% block;
 * L2->L1: 3 s under 65% avg and block; L1->L0: 3 s under 70% avg).
 * Full calm does not jump L3/L2 straight to L0: a short break before a
 * dense drop would otherwise restore every voice and the full 303,
 * then shed them again on the first overloaded block. Stepping down
 * keeps the L2 protection through that return; sustained calm
 * still reaches L0 (about 8 s from L3, 6 s from L2).
 * engine_guard_active() keeps its old meaning (L2+, GUARD on the
 * PERF screen); engine_guard_level() shows L1 too. The pre-arm
 * does not move either: they report the measured level.
 * Off during the PERF test, which measures the full cost. The platform
 * reports each block's load after rendering it (engine_load, same
 * context as engine_render); changes apply at the next block. */
/* CPU draft5 (Jiannis device rebetiko build overload, PERF worst
 * 88.5% avg / 173% peak with guard off in test): engage earlier.
 * A build turnaround spikes inside one block; waiting for avg 85 /
 * block 92 meant the interference was already heard. L1 sheds only
 * low-priority voices now, so it can start at 70/82. Thresholds
 * unchanged in draft6 part C. */
#define GUARD_L1_AVG 70u
#define GUARD_L1_LAST 82u
#define GUARD_ON_LAST 88u
#define GUARD_ON_AVG 80u
#define GUARD_L3_AVG 86u
#define GUARD_L3_LAST 94u
#define GUARD_OFF 65u
#define GUARD_CALM_FRAMES (3u * 44100u)
#define GUARD_L3_CALM_FRAMES (2u * 44100u)
extern float drum808_quiet;
/* one row per level: os/s3/komp voice caps, 303-lite, PERF16 cost
 * budget (pf_guard_held_at), 808 tail floor, ungated-tail envelope
 * floor. The single source for guard_apply, the PERF budget and
 * the host test -- keep the table in the comment above in sync. */
typedef struct {
    uint8_t os_cap, s3_cap, komp_cap, lite303, perf_budget;
    float quiet808, tail_env;
} guard_row_t;
static const guard_row_t GUARD_TABLE[4] = {
    {4, 4, 3, 0, 99, 3.2e-5f, 0.0f},    /* L0: full quality */
    {2, 4, 3, 0, 18, 3.2e-4f, 0.010f},  /* L1: low-priority only */
    {1, 3, 3, 0, 10, 3.2e-3f, 0.032f},  /* L2: + SYNTH 3 chord cap */
    {1, 1, 1, 1, 4,  1.0e-2f, 0.056f},  /* L3: emergency, 303 lite */
};
static uint8_t guard_level, guard_applied, guard_applied_eff;
static uint8_t guard_eff_level;         /* low-priority row in force (pre-arm) */
static uint8_t guard_enabled = 1;
static uint32_t guard_avg_q8, guard_calm;
volatile uint32_t eng_guard_count;
void engine_guard_enable(int on) { guard_enabled = (uint8_t)(on != 0); }
int engine_guard_active(void) { return guard_level >= 2; }
int engine_guard_level(void) { return guard_level; }
float engine_fx_dl_wb(void) { return fx.dl_wb; }
int engine_fx_dl_ping(void) { return fx.dl_ping; }
#ifdef X0X_HOST
void engine_host_guard_caps(int level, int *os_cap, int *s3_cap,
                            int *komp_cap, int *lite303, int *perf_budget,
                            float *tail_env)
{
    const guard_row_t *r = &GUARD_TABLE[level < 0 ? 0 : level > 3 ? 3 : level];
    *os_cap = r->os_cap; *s3_cap = r->s3_cap; *komp_cap = r->komp_cap;
    *lite303 = r->lite303; *perf_budget = r->perf_budget;
    *tail_env = r->tail_env;
}
#endif
/* pre-arm policy, pure: only L1 steps its low-priority shedding up
 * to L2, only near a deriving arrangement barline (see above) */
static int guard_prearm_at(int level, int near_barline, int derivation)
{
    return (level == 1 && near_barline && derivation) ? 2 : level;
}
#ifdef X0X_HOST
int engine_host_guard_prearm(int level, int near_barline, int derivation)
{
    return guard_prearm_at(level, near_barline, derivation);
}
#endif
static int guard_effective_level(void)
{
    const pattern_t *p;
    int len, pos, derivation;
    if (!guard_enabled || guard_level != 1)
        return guard_level;
    if (!seq.playing || seq.song_on || !seq.t[TRK_CLOCK].started)
        return guard_level;             /* song bars derive nothing here */
    p = &seq.pat[seq.ppat[TRK_CLOCK]];
    if (!(p->komp & KOMP_ARRANGE))
        return guard_level;
    /* will jam_bar derive at this barline? AUTO (0x20) derives every
     * bar, a queued section/fill (0x10) and a fill restoring (0x40)
     * derive once, a hand-held long loop derives per phase */
    derivation = (seq.jam & 0x70u) != 0 || pattern_loop_bars(p) > 1;
    len = seq_part_len(&seq, TRK_CLOCK);
    pos = seq.t[TRK_CLOCK].pos;
    /* last step before the barline + first step after it (the
     * derivation and the downbeat notes land in that step); a very
     * short clock pattern would make the window most of the bar */
    return guard_prearm_at(guard_level,
                           len >= 8 && (pos == 0 || pos >= len - 1),
                           derivation);
}
void engine_load(uint32_t pct, uint32_t frames)
{
    int want = 0;
    guard_avg_q8 = (guard_avg_q8 * 15u + pct * 256u) / 16u;
    if (!guard_enabled) {
        guard_level = 0;
        guard_calm = 0;
        return;
    }
    if (pct > GUARD_L3_LAST || guard_avg_q8 > GUARD_L3_AVG * 256u)
        want = 3;
    else if (pct > GUARD_ON_LAST || guard_avg_q8 > GUARD_ON_AVG * 256u)
        want = 2;
    else if (pct > GUARD_L1_LAST || guard_avg_q8 > GUARD_L1_AVG * 256u)
        want = 1;
    if (want > guard_level) {
        if (guard_level < 2 && want >= 2)
            eng_guard_count++;            /* the L2 step, as counted before */
        guard_level = (uint8_t)want;
        guard_calm = 0;
    } else if (guard_level == 3 && pct < 90u && guard_avg_q8 < 84u * 256u) {
        /* one step at a time, even in full calm (see above) */
        if ((guard_calm += frames) >= GUARD_L3_CALM_FRAMES) {
            guard_level = 2;
            guard_calm = 0;
        }
    } else if (guard_level == 2 && pct < GUARD_OFF && guard_avg_q8 < GUARD_OFF * 256u) {
        if ((guard_calm += frames) >= GUARD_CALM_FRAMES) {
            guard_level = 1;
            guard_calm = 0;
        }
    } else if (guard_level == 1 && guard_avg_q8 < 70u * 256u) {
        if ((guard_calm += frames) >= GUARD_CALM_FRAMES) {
            guard_level = 0;
            guard_calm = 0;
        }
    } else if (guard_level > 0) {
        guard_calm = 0;                   /* in the hysteresis band: hold */
    }
}
static void guard_apply(void)
{
    const guard_row_t *real = &GUARD_TABLE[guard_level];
    const guard_row_t *low;
    guard_eff_level = (uint8_t)guard_effective_level();
    low = &GUARD_TABLE[guard_eff_level];
    if (guard_level != guard_applied || guard_eff_level != guard_applied_eff) {
        guard_applied = guard_level;
        guard_applied_eff = guard_eff_level;
        /* approved sounds follow the measured level only, never the
         * pre-arm: 303 lite at L3, kompania 3 strings through L2,
         * SYNTH 3 cap 4 at L1 / 3 at L2 (chords only) */
        bass303_set_lite(&b303[0], real->lite303);
        synth3_voice_cap(&camel3, real->s3_cap);
        kompania_voice_cap(&komp, real->komp_cap);
        /* low-priority shedding follows the effective (pre-armed) row */
        oneshot_voice_cap(&oneshot, low->os_cap);
        drum808_quiet = low->quiet808;
    }
    /* tails cross the floor as they decay, so shed every block while
     * engaged, not only on a level change; gated voices never shed,
     * and the Synth 2 VA (Prodigy) / pluck (bouzouki) lanes are not
     * touched here at all */
    if (low->tail_env > 0.0f) {
        synthfm_shed_tails(&camel_fm, low->tail_env);
        synthfm_shed_tails(&camel2_fm, low->tail_env);
        synth3_shed_tails(&camel3, low->tail_env);
    }
}

/* mixer: per part Level, Rev send, Dly send (a drum machine's add to its voices' own sends) */
static const x0x_param_t MIX_P[MX_NPARAMS] = {{"LEVEL", 127, 100, 0}, {"REV", 127, 0, 0}, {"DLY", 127, 0, 0},
                                               {"PAN", 127, 64, 0}, {"FILTER", 127, 64, 0}};
static const char *const S3_PRESET_NAMES[SYNTH3_PRESETS] = {
    "ACID LEAD", "TECHNO PAD", "TECHNO STAB", "ACID LINE", "TECHNO PLUCK", "ROLLING BASS", "TECHNO BASS", "CHORD STAB"};
static const x0x_param_t S3_P[S3_NPARAMS] = {
    {"Preset", SYNTH3_PRESETS - 1, 0, S3_PRESET_NAMES}, {"CUTOFF", 127, 64, 0},
    {"RESO", 127, 64, 0}, {"ENV", 127, 64, 0}, {"MOD", 127, 64, 0}, {"LEVEL", 127, 114, 0}};
static const char *const VA_PRESET_NAMES[] = {"Hard Saw", "Acid Pulse", "Resonant Stab", "Rave PWM", "Industrial Bite", "Sub Square", "Detuned Lead", "Short Pluck", "Dub Stab"};
static const char *const FM_PRESET_NAMES[] = {"FM Rumble Bass", "Metallic Stab", "Acid FM", "Digital Rave", "Industrial Clang", "Sub FM", "FM Lead", "Hard Digital"};
static const char *const SYNTH_ENGINE_NAMES[] = {"VA", "FM", "PLUCK"};
static const x0x_param_t SYNTH_ENGINE_P = {"Engine", 2, 0, SYNTH_ENGINE_NAMES};
static const x0x_param_t VA_PRESET_P = {"Preset", SYNTHVA_PRESETS - 1, 0, VA_PRESET_NAMES};
static const x0x_param_t FM_PRESET_P = {"Preset", 7, 0, FM_PRESET_NAMES};
static const char *const PLUCK_PRESET_NAMES[] = {"Bouzouki", "Tzouras", "Baglamas", "Kithara", "E-Guitar"};
static const x0x_param_t PLUCK_PRESET_P = {"Instrument", 4, 0, PLUCK_PRESET_NAMES};
static const x0x_param_t PLUCK_P[PLUCK_NPARAMS] = {
    /* defaults = the Bouzouki preset the screen names (0.2.36) */
    {"Body", 127, 55, 0}, {"Pick", 127, 84, 0}, {"Damp", 127, 40, 0},
    {"Sustain", 127, 95, 0}, {"Volume", 127, 92, 0}
};
/* the kompania's pots (Synth 2's 12..15, whatever engine Synth 2 runs) */
static const char *const KOMP_INSTR_NAMES[] = {"Kithara", "Baglamas"};
static const x0x_param_t KOMP_P[KOMP_NPARAMS] = {
    {"Komp Lev", 127, 80, 0}, {"Instrument", 1, 0, KOMP_INSTR_NAMES},
    /* on the E-Guitar: Chop Dens = amp drive, Komp Damp = palm mute */
    {"Chop Dens", 127, 48, 0}, {"Komp Damp", 127, 64, 0}
};
static const x0x_param_t VA_P[SYNTHVA_NPARAMS] = {
    /* defaults = the Acid Pulse preset the screen names (0.2.36:
     * was a different, dull sound under that label) */
    {"Cutoff",127,96,0}, {"Reso",127,64,0}, {"Attack",127,0,0},
    {"Decay",127,30,0}, {"Sustain",127,76,0}, {"Release",127,12,0},
    {"OscMix",127,127,0}, {"Detune",127,3,0}, {"Volume",127,76,0},
    {"Pulse",127,38,0}
};
static const x0x_param_t FM_P[SYNTHFM_NPARAMS] = {
    /* defaults = Sub FM (ratio pot 4 -> ratio 1, harmonic) */
    {"Ratio",127,4,0}, {"Index",127,39,0}, {"Feedback",127,2,0},
    {"Attack",127,0,0}, {"Decay",127,44,0}, {"Sustain",127,112,0},
    {"Release",127,14,0}, {"Volume",127,100,0}
};
static const char *const BASS_PRESET_NAMES[SYNTHFM_BASS_PRESETS] = {
    "Deep Round", "Pure Sub", "Acid Bite", "Rubber FM",
    "Reese Drive", "Pluck Bass", "Dark Growl", "Long Sub",
    "Clean Sub", "Dub Round", "Analog Punch"
};
static const x0x_param_t BASS_PRESET_P = {"Bass", SYNTHFM_BASS_PRESETS - 1, 10, BASS_PRESET_NAMES};
static const x0x_param_t BASS_FM_P[SYNTHFM_NPARAMS] = {
    {"Harmonics",127,78,0}, {"Bite",127,92,0}, {"Growl",127,38,0},
    {"Attack",127,0,0}, {"Decay",127,40,0}, {"Sustain",127,88,0},
    {"Release",127,16,0}, {"Volume",127,127,0}
};
static const x0x_param_t FM_RESERVED_P = {"Unused", 0, 0, 0};
static const char *const PART_NAMES[NPARTS] = {"808", "303 A", "SYNTH 1", "SYNTH 2", "SYNTH 3"};
static float mix_level[NPARTS], mix_rev[NPARTS], mix_dly[NPARTS];
/* pan: a balance law. Centre is full level on both sides (a centred mix is the mono one exactly);
 * turning toward a side fades the other out along a quarter cosine, the near side stays at 1 */
static float mix_pl[NPARTS] = {1, 1, 1, 1, 1}, mix_pr[NPARTS] = {1, 1, 1, 1, 1};
/* the HOME MIXER's DJ filter, one per part: 64 = off (bypassed sample-exact),
 * below a lowpass closing down, above a highpass opening up. One-pole state
 * per part and side; the coefficient glides (~120 ms) so turns sweep. */
static float mix_filt[NPARTS] = {64, 64, 64, 64, 64};        /* knob, gliding */
static float mix_filt_tgt[NPARTS] = {64, 64, 64, 64, 64};
static float mix_filt_lp[NPARTS][4] POOL;                     /* lowpass state (pool: RAM floor) */

/* ------------------------------------------------------- command queue --- */
/* uint32 commands, single producer (main loop) / single consumer (audio ISR):
 * type:4 | a:8 | b:8 | c:12 */
enum { C_PARAM_T0 = 0, C_DRUM = 8, C_BON, C_BOFF, C_KOMP, C_OS, C_PREV, C_NOP };
#define CQ 1024u
static uint32_t cq[CQ];
static volatile uint32_t cq_w, cq_r;

static void cq_put(uint32_t type, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t w = cq_w;
    if (w - cq_r >= CQ)
        return;                        /* full: drop (a param flood; the mirror still has it) */
    cq[w % CQ] = (type << 28) | ((a & 0xFFu) << 20) | ((b & 0xFFu) << 12) | (c & 0xFFFu);
    __asm__ volatile("" ::: "memory");
    cq_w = w + 1;
}

/* ------------------------------------------------------------ params --- */
/* Return fxbus.h's parameter at T_FX's voice v, index i (engine.h), or -1 if there is none. */
static int fx_param_at(int v, int i)
{
    const int k = v * NPARAMS_MAX + i;
    return v >= 0 && i >= 0 && i < NPARAMS_MAX && k < fxbus_nparams() ? k : -1;
}

int engine_nvoices(int t)
{
    switch (t) {
    case T_808: return D8_NUM + 1;
    case T_303: return NSEQ_BASS - 1;   /* 303 A, Synth 1, Synth 2 (Synth 3 is T_S3) */
    case T_FX: return (fxbus_nparams() + NPARAMS_MAX - 1) / NPARAMS_MAX;
    case T_MIX: return NPARTS;
    default: return 1;
    }
}

int engine_nparams(int t, int v)
{
    switch (t) {
    case T_808: return drum808_nparams(v);
    case T_303: return v == 0 ? bass303_nparams() : v == 1 ? SYNTHFM_NPARAMS + 1 : NPARAMS_MAX;
    case T_S3: return S3_NPARAMS;                        /* Preset, CUTOFF, RESO, ENV, MOD, LEVEL */
    case T_FX: {
        const int n = fxbus_nparams() - v * NPARAMS_MAX;
        return v < 0 || n < 0 ? 0 : n > NPARAMS_MAX ? NPARAMS_MAX : n;
    }
    case T_MIX: return MX_NPARAMS;                       /* every part: Level, Rev send, Dly send */
    case T_MST: return master_nparams();
    default: return 0;
    }
}

/* Synth 2's descriptor for an explicit engine (0 VA, 1 FM, 2 pluck).
 * 0.2.43: restore/sanitize must clamp by the SAVED engine in the
 * project being loaded, not camel2_engine (the previous project's
 * engine, updated asynchronously by the ISR) -- a VA preset 8 was
 * clamped to 3 when the running engine was still pluck. */
const x0x_param_t *engine_param_synth2(int eng, int i)
{
    if (i == SYNTHVA_NPARAMS) return &SYNTH_ENGINE_P;
    if (i == SYNTHVA_NPARAMS + 1) {
        if (eng == 2) return &PLUCK_PRESET_P;
        return eng == 1 ? &FM_PRESET_P : &VA_PRESET_P;
    }
    if (i >= KOMP_POT0 && i < KOMP_POT0 + KOMP_NPARAMS) return &KOMP_P[i - KOMP_POT0];
    if (i < 0 || i >= SYNTHVA_NPARAMS) return 0;
    if (eng == 2) return i < PLUCK_NPARAMS ? &PLUCK_P[i] : &FM_RESERVED_P;
    if (eng == 1) return i < SYNTHFM_NPARAMS ? &FM_P[i] : &FM_RESERVED_P;
    return &VA_P[i];
}

const x0x_param_t *engine_param(int t, int v, int i)
{
    switch (t) {
    case T_808: return drum808_param(v, i);
    case T_303:
        if (v == 0) return bass303_param(i);
        if (v == 1) {
            if (i == SYNTHFM_NPARAMS) return &BASS_PRESET_P;
            return i >= 0 && i < SYNTHFM_NPARAMS ? &BASS_FM_P[i] : 0;
        }
        return engine_param_synth2(camel2_engine, i);
    case T_S3: return (i >= 0 && i < S3_NPARAMS) ? &S3_P[i] : 0;
    case T_FX: return fxbus_param(fx_param_at(v, i));
    case T_MIX: return (i >= 0 && i < MX_NPARAMS) ? &MIX_P[i] : 0;
    case T_MST: return master_param(i);
    default: return 0;
    }
}

static const char *const N808[D8_NUM + 1] = {"BD", "SD", "LT", "MT", "HT", "RS", "CP", "CB", "CY", "OH", "CH", "KIT"};

const char *engine_voice_name(int t, int v)
{
    switch (t) {
    case T_808: return (v >= 0 && v <= D8_NUM) ? N808[v] : "";
    case T_303: return v == 0 ? "303 A" : v == 1 ? "SYNTH 1" : "SYNTH 2";
    case T_MIX: return (v >= 0 && v < NPARTS) ? PART_NAMES[v] : "";
    case T_S3: return "SYNTH 3";
    case T_FX: return "FX";
    case T_MST: return "MASTER";
    default: return "";
    }
}

static void apply_param(int t, int v, int i, int val)    /* ISR */
{
    switch (t) {
    case T_808: drum808_set(&d808, v, i, val); break;
    case T_303:
        if (v == 0) {
            bass303_set(&b303[0], i, val);
        } else if (v == 1) {
            if (i == SYNTHFM_NPARAMS) {
                camel_synth_preset = (uint8_t)(val >= SYNTHFM_BASS_PRESETS ? SYNTHFM_BASS_PRESETS - 1 : val);
                synthfm_load_bass_preset(&camel_fm, camel_synth_preset);
            } else if (i >= 0 && i < SYNTHFM_NPARAMS) {
                synthfm_set(&camel_fm, i, (uint8_t)val);
            }
        } else if (v == 2) {
            if (i >= KOMP_POT0 && i < KOMP_POT0 + KOMP_NPARAMS) {
                kompania_set(&komp, i - KOMP_POT0, (uint8_t)val);
            } else if (i == SYNTHVA_NPARAMS) {
                camel2_engine = (uint8_t)(val > 2 ? 2 : val);
                synthva_all_off(&camel2_va); synthfm_all_off(&camel2_fm); pluck_all_off(&camel2_pluck);
                /* the kompania is its own instrument: changing the lead's
                 * engine does not silence the accompaniment */
                if (camel2_engine == 2) pluck_load_instrument(&camel2_pluck, camel2_preset >= PLUCK_INSTRUMENTS ? 0 : camel2_preset) /* E-Guitar=4 must load (was clamped to Kithara: no electric guitar heard) */;
                else if (camel2_engine) synthfm_load_preset(&camel2_fm, camel2_preset);
                else synthva_load_preset(&camel2_va, camel2_preset);
            } else if (i == SYNTHVA_NPARAMS + 1) {
                camel2_preset = (uint8_t)(camel2_engine == 2 ? (val >= PLUCK_INSTRUMENTS ? PLUCK_INSTRUMENTS - 1 : val) :
                                  camel2_engine == 1 ? (val > 7 ? 7 : val) :
                                  (val > SYNTHVA_PRESETS - 1 ? SYNTHVA_PRESETS - 1 : val));
                if (camel2_engine == 2) pluck_load_instrument(&camel2_pluck, camel2_preset);
                else if (camel2_engine) synthfm_load_preset(&camel2_fm, camel2_preset);
                else synthva_load_preset(&camel2_va, camel2_preset);
            } else if (camel2_engine == 2) pluck_set(&camel2_pluck, i, (uint8_t)val);
            else if (camel2_engine) synthfm_set(&camel2_fm, i, (uint8_t)val);
            else synthva_set(&camel2_va, i, (uint8_t)val);
        }
        break;
    case T_S3: synth3_set(&camel3, i, val); break;
    case T_FX: fxbus_set(&fx, fx_param_at(v, i), val); break;
    case T_MIX:
        if (v < 0 || v >= NPARTS)
            break;
        val = val < 0 ? 0 : val > 127 ? 127 : val;   /* a project holds up to 255, the CQ up to 4095 */
        if (i == MX_LEVEL)
            mix_level[v] = (float)val * (float)val / (100.0f * 100.0f);     /* 100 = unity, square law */
        else if (i == MX_REV)
            mix_rev[v] = (float)val / 127.0f;
        else if (i == MX_DLY)
            mix_dly[v] = (float)val / 127.0f;
        else if (i == MX_PAN)
            x0x_pan_gains(val, &mix_pl[v], &mix_pr[v]);
        else if (i == MX_FILTER)
            mix_filt_tgt[v] = (float)val;
        break;
    case T_MST: master_set(&mst, i, val); break;
    default: break;
    }
}

void engine_set(int t, int v, int i, int val) { cq_put((uint32_t)t, (uint32_t)v, (uint32_t)i, (uint32_t)val); }

/* FREEZE, straight to the delay (a byte the ISR reads): the loop sustains
 * what it holds instead of taking new input, so FREEZE is not just ECHO with
 * more feedback. perf_apply_fx (ui.c) owns the on/off with the held key. */
void engine_perf_freeze(int on) { fxbus_set_freeze(&fx, on); }

/* The 16 performance effects (0.2.17, the user's layout, replacing the
 * 0.2.15 REPEAT/WASH/FREEZE/REVERSE/TAPE/RISER/STAIRS/GATE he rejected):
 *   ECHO SPRING PHASER CHORUS / LOW HIGH FLANGE BAND /
 *   SHIMMER DRIVE CRUSH DUB / TREMOLO PAN PITCH SUB DROP
 * on the master output, over the whole system. Hold = on, release = off,
 * double-tap = latch (ui.c), stackable. LOW/HIGH/FLANGE/BAND/DUB keep their
 * 0.2.16 smooth musical moves; every new effect likewise glides in and out
 * (~120 ms in, ~90 ms out, one-pole amounts) -- nothing steps, nothing is
 * dry or abrupt (the 0.2.15 lesson). Character follows the prototype
 * renders in work/fx-candidates-renders (rebetiko + techno).
 *
 * No new RAM to speak of: the capture ring is still the delay line's last
 * 8,192 samples (186 ms; the delay gets 80,008 instead of 88,200), always
 * capturing the post-master mono sum (pre-effect), and the state is a few
 * dozen words in the pool. SPRING/SHIMMER/PITCH read the ring (mono
 * additive over the untouched stereo dry, so kick/bass stay clean);
 * PHASER/CHORUS/FLANGE modulate taps/stages per side. With nothing held
 * the output is untouched, sample for sample, apart from the capture store.
 * Knobs (runtime, ui.c): WET scales every effect, TONE the filter corners
 * and drive/crush colour, DEPTH the modulation/drive/sub strength, SPACE
 * the echo/spring/shimmer/dub amount. ECHO and DUB work the send delay
 * (perf_delay_control). */
#define PERF16_CAP 8192u
static volatile uint8_t pf_cfg[4] POOL;   /* WET, TONE, DEPTH, SPACE (ui.c pushes; 0 = fully down) */
void engine_perf_cfg(int wet, int tone, int depth, int space)
{
    /* 0 is a real knob position (fully down), never "unset": the defaults
     * are seeded in engine_init, so a knob at 0 means 0. */
    pf_cfg[0] = (uint8_t)(wet < 0 ? 0 : wet > 127 ? 127 : wet);
    pf_cfg[1] = (uint8_t)(tone < 0 ? 0 : tone > 127 ? 127 : tone);
    pf_cfg[2] = (uint8_t)(depth < 0 ? 0 : depth > 127 ? 127 : depth);
    pf_cfg[3] = (uint8_t)(space < 0 ? 0 : space > 127 ? 127 : space);
}
static struct {
    uint32_t wpos;                    /* capture write position (samples, wrapping) */
    float amt[16];                    /* per-effect smooth amount 0..1 (glide in/out) */
    float low_amt, high_amt, band_amt, fl_mix;   /* 0.2.16 filter/flange amounts */
    float lp1_l, lp1_r, lp2_l, lp2_r; /* LOW filter states */
    float hp_l, hp_r, hp2_l, hp2_r;   /* HIGH filter states (2-pole) */
    float bp_l, bp_r, bp2_l, bp2_r;   /* BAND filter states (own, not shared) */
    float fl_lp_l, fl_lp_r;           /* FLANGE tap tone (TONE knob) */
    float fl_ph, ch_ph, ph_ph, tr_ph; /* FLANGE/CHORUS/PHASER/TREMOLO+PAN LFO phases */
    float ph_x[2][4], ph_y[2][4];     /* PHASER allpass states */
    float echo_lp, spring_lp, spring_ap1, spring_ap2, shim_lp;
    float crush_hold_l, crush_hold_r, crush_lp_l, crush_lp_r;
    uint32_t crush_cnt;
    uint32_t pitch_pos_q8;            /* PITCH/SHIMMER granular read position */
    float sub_ph, sub_t, sub_env;
    uint32_t sub_cnt;
    uint16_t prev;
    uint8_t dl_owned, dl_time_owned;  /* ECHO/DUB are working the send delay */
} perf16 POOL;
static int16_t *perf16_ring(void) { return dly_buf + (DLY_LEN - PERF16_CAP); }
static float perf16_at(uint32_t pos)   /* one captured sample, -1..1 */
{
    return (float)perf16_ring()[pos & (PERF16_CAP - 1u)] * (1.0f / 22937.0f);
}
static float perf16_tap(float delay)   /* interpolated tap, delay in samples */
{
    uint32_t d = (uint32_t)delay;
    float a = perf16_at(perf16.wpos - d);
    return a + (perf16_at(perf16.wpos - d - 1u) - a) * (delay - (float)d);
}
static float pf_ramp(float m, float tgt, float step)
{
    if (tgt > m) { m += step; return m > tgt ? tgt : m; }
    m -= step; return m < tgt ? tgt : m;
}
/* granular octave-up read (PITCH, and SHIMMER's halo): two heads half a
 * 4096-sample window apart, triangle gains, reading at twice the speed */
static float perf16_octave(void)
{
    uint32_t pos = perf16.pitch_pos_q8 >> 8;
    float fr = (float)(perf16.pitch_pos_q8 & 255u) * (1.0f / 256.0f);
    float a = perf16_at(pos), b = perf16_at(pos + 2048u);
    float t = (float)(pos & 4095u) * (1.0f / 4096.0f);
    float ga = t < 0.5f ? t * 2.0f : 2.0f - t * 2.0f;
    a += (perf16_at(pos + 1u) - a) * fr;
    b += (perf16_at(pos + 2049u) - b) * fr;
    return a * ga + b * (1.0f - ga);
}
/* ECHO and DUB work the fxbus send delay, gliding with their amounts
 * (which already carry the WET knob and the ~120/90 ms in/out glide), so
 * nothing steps: SPACE scales how hard the throw lands, DEPTH the echo's
 * feedback. The base is the project's own saved values (mot_base_snd);
 * when both amounts fall away everything is restored exactly. ECHO also
 * sets the division to 1/8. (7) for its dotted eighth and restores the
 * saved division after. Called once a block, before the sample loop; the
 * delay it sets is heard from the next block (fxbus ran already). */
static int pf_base(int t, int v, int i, int def)
{
    return mot_base_snd ? mot_base_snd->v[t][v][i] : def;
}
static void perf_delay_control(float depth, float space)
{
    float ea = perf16.amt[0], da = perf16.amt[11];
    float sf = 0.35f + 0.83f * space;          /* SPACE: 1.0 at its default */
    int p;
    if (ea < 0.001f && da < 0.001f) {
        if (perf16.dl_owned) {
            perf16.dl_owned = 0;
            fxbus_set(&fx, FX_DL_FDBK, pf_base(T_FX, 0, FX_DL_FDBK, 52));
            fxbus_set(&fx, FX_DL_LEVEL, pf_base(T_FX, 0, FX_DL_LEVEL, 85));
            if (perf16.dl_time_owned) {
                perf16.dl_time_owned = 0;
                fxbus_set(&fx, FX_DL_TIME, pf_base(T_FX, 0, FX_DL_TIME, 7));
            }
            for (p = 0; p < NPARTS; p++)
                mix_dly[p] = pf_base(T_MIX, p, MX_DLY, 0) * (1.0f / 127.0f);
        }
        return;
    }
    perf16.dl_owned = 1;
    if (ea >= 0.001f && !perf16.dl_time_owned) {
        perf16.dl_time_owned = 1;
        fxbus_set(&fx, FX_DL_TIME, 7);         /* 1/8. : the dotted eighth */
    } else if (ea < 0.001f && perf16.dl_time_owned) {
        perf16.dl_time_owned = 0;
        fxbus_set(&fx, FX_DL_TIME, pf_base(T_FX, 0, FX_DL_TIME, 7));
    }
    {
        float bf = pf_base(T_FX, 0, FX_DL_FDBK, 52) * (0.85f / 127.0f);
        float bl = pf_base(T_FX, 0, FX_DL_LEVEL, 85) * (1.2f / 127.0f);
        float tf = bf, tl = bl, f, l;
        float ef = 0.45f + 0.35f * depth, df = 104.0f * (0.85f / 127.0f);
        float el = 1.0f * sf, dl = 1.2f * sf;
        if (ef > tf) tf = bf + (ef - bf) * ea;
        if (df > tf) tf = bf + (df - bf) * da > tf ? bf + (df - bf) * da : tf;
        if (el > tl) tl = bl + (el - bl) * ea;
        if (dl > tl) tl = bl + (dl - bl) * da > tl ? bl + (dl - bl) * da : tl;
        f = tf; l = tl;
        fx.dl_fdbk = f;
        fx.dl_level = l;
    }
    for (p = 0; p < NPARTS; p++) {
        float base = pf_base(T_MIX, p, MX_DLY, 0) * (1.0f / 127.0f);
        float amt = ea, tgt = (105.0f / 127.0f) * sf;
        if (p >= PART_303A && da > amt) { amt = da; tgt = (120.0f / 127.0f) * sf; }
        mix_dly[p] = tgt > base ? base + (tgt - base) * amt : base;
    }
}
/* Guard budget on the PERF16 stack (0.2.26, cost-weighted in 0.2.28).
 * The old cap counted effects (L2: 4, L3: 2) and kept the three filters
 * first, so a stack of cheap effects (TREMOLO/PAN/SUB/CRUSH) was shed
 * while a heavy trio (SPRING+SHIMMER+PITCH) passed untouched, and L3
 * could leave LOW+HIGH -- two filters and nothing musical. Now each
 * effect carries a rough cost weight and L2/L3 are weight budgets
 * (10 / 4), spent in musical priority order: a filter gesture first,
 * then ECHO/DUB, the other filters, DRIVE, the cheap movers, and the
 * granular/tap-heavy SPRING/SHIMMER/PITCH last. An effect that does not
 * fit is skipped and cheaper ones behind it may still sound; the first
 * held effect always sounds, so holding only PITCH at L3 keeps PITCH
 * instead of silence. The held/latched state is untouched; amounts
 * glide out/in smoothly as the level moves, and the full stack returns
 * when the guard steps down (hysteresis). Draft6 part C: the budget
 * comes from GUARD_TABLE and now starts at L1 (18: heavy extras shed
 * before any approved voice is touched; L2 10, L3 4 as before), and
 * the live call uses the effective (pre-armed) level. */
static uint16_t pf_guard_held_at(uint16_t held, int level)
{
    /* priority: LOW ECHO DUB HIGH DRIVE BAND CHORUS TREMOLO PAN SUB
     * CRUSH FLANGE PHASER SPRING SHIMMER PITCH */
    static const uint8_t prio[16] = {4, 0, 11, 5, 9, 7, 3, 12,
                                     13, 15, 10, 6, 2, 1, 8, 14};
    /* cost by effect index: ECHO SPRING PHASER CHORUS LOW HIGH FLANGE
     * BAND SHIMMER DRIVE CRUSH DUB TREMOLO PAN PITCH SUB */
    static const uint8_t cost[16] = {3, 5, 4, 4, 1, 1, 4, 1,
                                     6, 2, 1, 3, 1, 1, 6, 1};
    int budget = GUARD_TABLE[level < 0 ? 0 : level > 3 ? 3 : level].perf_budget;
    int i, spent = 0, kept = 0;
    uint16_t out = 0;
    if (budget >= 99)
        return held;
    for (i = 0; i < 16; i++) {
        int fx = prio[i];
        if (!(held & (1u << fx)))
            continue;
        if (kept && spent + cost[fx] > budget)
            continue;                       /* too heavy now; try cheaper */
        out = (uint16_t)(out | (1u << fx));
        spent += cost[fx];
        kept++;
    }
    return out;
}
static uint16_t pf_guard_held(uint16_t held)
{
    /* effective level: the barline pre-arm sheds PERF16 extras early */
    return pf_guard_held_at(held, guard_eff_level);
}
#ifdef X0X_HOST
unsigned engine_host_guard_held(unsigned held, int level)
{
    return pf_guard_held_at((uint16_t)held, level);
}
#endif
__attribute__((noinline)) static void perf16_process(float *out_l, float *out_r, uint32_t n, float vol)
{
    uint16_t held = pf_guard_held(seq.perf16);
    float bpm = seq_tempo_steady(&seq);
    float wet = pf_cfg[0] * (1.0f / 127.0f);
    float tone = pf_cfg[1] * (1.0f / 127.0f);
    float depth = pf_cfg[2] * (1.0f / 127.0f);
    float space = pf_cfg[3] * (1.0f / 127.0f);
    uint32_t i, step16, echo_dly;
    if (bpm < 20.0f)
        bpm = 120.0f;
    step16 = (uint32_t)(44100.0f * 60.0f / bpm / 4.0f);
    echo_dly = step16 * 3u;                    /* dotted eighth */
    if (echo_dly > 3800u)
        echo_dly = 3800u;
    if ((held & FX16_SUB) && !(perf16.prev & FX16_SUB)) {
        perf16.sub_t = 0.0f;                   /* the drop starts on the press */
        perf16.sub_cnt = 0;
    }
    perf16.prev = held;
    /* Idle fast path (0.2.26): nothing held, every amount settled to
     * zero, no sub tail -- capture only. This was 16 amount glides +
     * 4 filter/flange glides + every effect's branch test per sample,
     * always, on the serial tail of core 0. The output is untouched,
     * sample for sample, exactly as before. */
    if (!held && perf16.sub_env <= 0.001f &&
        perf16.low_amt + perf16.high_amt + perf16.band_amt + perf16.fl_mix <= 0.001f) {
        int k, idle = 1;
        for (k = 0; k < 16; k++)
            if (perf16.amt[k] != 0.0f)
                idle = 0;
        if (idle) {
            int16_t *ring = perf16_ring();
            if (perf16.dl_owned)
                perf_delay_control(depth, space);   /* restore the send delay once */
            for (i = 0; i < n; i++) {
                float v = (out_l[i] + out_r[i]) * 0.5f * 22937.0f;
                ring[perf16.wpos & (PERF16_CAP - 1u)] =
                    (int16_t)(v > 32767.0f ? 32767.0f : v < -32767.0f ? -32767.0f : v);
                perf16.wpos++;
            }
            return;
        }
    }
    perf_delay_control(depth, space);
    {
        /* Filter corners from TONE, applied at once (0.2.23): the ONE
         * glide is the amount mix below. Before, three glides stacked
         * -- amount tau 378 ms, a q^2 corner sweep on the same amount,
         * and the mix -- so LOW needed 1.37 s and HIGH 0.94 s to reach
         * 90% of their attenuation and felt dead (measured, sine at
         * 6.4 kHz / 100 Hz). RhinoTiger glides depth once; so do we. */
        /* 0.2.36: LOW/HIGH stronger and more musical -- deeper corners,
         * and the corner itself sweeps with the amount (the filter
         * closes/opens as the key lands, ~120 ms, instead of only
         * crossfading to a fixed corner). */
        /* draft-filters (Jiannis ear: HIGH/LOW too abrupt): corners sit
         * higher/gentler and sweep only a little with the amount; the
         * smoothstep mix below does the musical move, not a corner jump. */
        float a_low = (0.046f + 0.046f * tone) *
                      (1.22f - 0.22f * (perf16.low_amt > 1.0f ? 1.0f : perf16.low_amt));
        float a_high = (0.052f + 0.052f * tone) *
                       (0.72f + 0.28f * (perf16.high_amt > 1.0f ? 1.0f : perf16.high_amt));
        float a_band = 0.071f + 0.071f * tone;
        float crush_step = 8.0f + (1.0f - tone) * 56.0f;    /* quantize levels */
        float crush_inv = 1.0f / crush_step;
        uint32_t crush_hold = 3u + (uint32_t)(depth * 11.0f);
        int16_t *ring = perf16_ring();
        uint32_t base;
        /* Control rate (0.2.26): amounts and LFOs update every 16
         * samples with the compounded glide coefficient (the same
         * ~120 ms in / ~90 ms out), held between ticks. Amount steps
         * are <=0.004 -- no zipper -- and the LFO sines (phaser had
         * two identical ones) run 16x less often. */
        for (base = 0; base < n; base += 16u) {
        uint32_t m = n - base > 16u ? 16u : n - base, ci;
        float pf_gl = 0.55f, pf_gr = 0.55f, pf_ch_dly = 950.0f;
        float pf_fl_dly = 150.0f, pf_tr_s = 0.0f;
        int k;
        for (k = 0; k < 16; k++) {
            float tgt = (held >> k) & 1u ? wet : 0.0f;
            perf16.amt[k] += (tgt - perf16.amt[k]) *
                             ((held >> k) & 1u ? 0.0030357f : 0.0039925f);
            if (perf16.amt[k] < 0.0005f && !((held >> k) & 1u))
                perf16.amt[k] = 0.0f;
        }
        perf16.fl_mix += (((held & FX16_FLANGE) ? wet : 0.0f) - perf16.fl_mix) *
                         ((held & FX16_FLANGE) ? 0.0030357f : 0.0039925f); /* was linear 0.004/16: full in ~23 ms, abrupt */
        /* filters glide slower than the rest (~200/150 ms tau) and the
         * mix is smoothstepped below: no sudden bite on press/release */
        perf16.low_amt += (((held & FX16_LOW) ? wet : 0.0f) - perf16.low_amt) *
                          ((held & FX16_LOW) ? 0.00182f : 0.00242f);
        perf16.high_amt += (((held & FX16_HIGH) ? wet : 0.0f) - perf16.high_amt) *
                           ((held & FX16_HIGH) ? 0.00182f : 0.00242f);
        perf16.band_amt += (((held & FX16_BAND) ? wet : 0.0f) - perf16.band_amt) *
                           ((held & FX16_BAND) ? 0.00182f : 0.00242f);
        if (!held) {                      /* snap tails so the idle path can engage */
            if (perf16.low_amt < 0.0005f) perf16.low_amt = 0.0f;
            if (perf16.high_amt < 0.0005f) perf16.high_amt = 0.0f;
            if (perf16.band_amt < 0.0005f) perf16.band_amt = 0.0f;
            if (perf16.fl_mix < 0.0005f) perf16.fl_mix = 0.0f;
            if (perf16.sub_env < 0.002f) perf16.sub_env = 0.0f;
        }
        if (perf16.amt[2] > 0.001f) {    /* PHASER LFO, one sine for both sides */
            float sn;
            perf16.ph_ph += 16.0f * 0.35f * (1.0f / 44100.0f);
            if (perf16.ph_ph >= 1.0f) perf16.ph_ph -= 1.0f;
            sn = fm_sinf(perf16.ph_ph * 6.2831853f);
            pf_gl = 0.55f + 0.35f * depth * sn;
            pf_gr = 0.55f - 0.35f * depth * sn;
        }
        if (perf16.amt[3] > 0.001f) {    /* CHORUS LFO */
            perf16.ch_ph += 16.0f * 0.55f * (1.0f / 44100.0f);
            if (perf16.ch_ph >= 1.0f) perf16.ch_ph -= 1.0f;
            pf_ch_dly = 950.0f + 380.0f * depth * fm_sinf(perf16.ch_ph * 6.2831853f);
        }
        if (perf16.fl_mix > 0.001f) {    /* FLANGE LFO */
            perf16.fl_ph += 16.0f * 0.18f * (1.0f / 44100.0f);
            if (perf16.fl_ph >= 1.0f) perf16.fl_ph -= 1.0f;
            pf_fl_dly = 150.0f + (30.0f + 55.0f * depth) * fm_sinf(perf16.fl_ph * 6.2831853f);
        }
        if (perf16.amt[12] > 0.001f || perf16.amt[13] > 0.001f) {  /* TREMOLO/PAN LFO */
            perf16.tr_ph += 16.0f * (bpm * (1.0f / 30.0f)) * (1.0f / 44100.0f);
            if (perf16.tr_ph >= 1.0f) perf16.tr_ph -= 1.0f;
            pf_tr_s = fm_sinf(perf16.tr_ph * 6.2831853f);
        }
        for (ci = 0; ci < m; ci++) {
        i = base + ci;
        float l = out_l[i], r = out_r[i], mono = (l + r) * 0.5f, v;
        v = mono * 22937.0f;
        ring[perf16.wpos & (PERF16_CAP - 1u)] =
            (int16_t)(v > 32767.0f ? 32767.0f : v < -32767.0f ? -32767.0f : v);
        perf16.wpos++;
        /* ---- DRIVE: warm soft clip, makeup so it fattens, not just loudens
         * (measured +5.0 dB RMS at 0.50 makeup; 0.42 lands near +3.5 dB) ---- */
        if (perf16.amt[9] > 0.001f) {
            /* DEPTH 0 is unity (small-signal): makeup 1/1.35 cancels the
             * curve's slope at g = 1, gliding to the seated 0.42 at full
             * depth. (Was a fixed 0.42: DEPTH 0 still dropped ~5 dB.) */
            float g = 1.0f + 2.4f * depth, m = perf16.amt[9];
            float mk = 0.7407f - 0.4257f * depth;  /* 0.2.43: -2.5 dB at full depth (was +3.5 dB RMS) */
            float dl = l * g, dr = r * g;
            dl = dl > 1.4f ? 1.4f : dl < -1.4f ? -1.4f : dl;
            dr = dr > 1.4f ? 1.4f : dr < -1.4f ? -1.4f : dr;
            dl = dl * (1.35f - 0.22f * dl * dl) * mk;
            dr = dr * (1.35f - 0.22f * dr * dr) * mk;
            l += (dl - l) * m;
            r += (dr - r) * m;
        }
        /* ---- CRUSH: held + quantized, smoothed so it crunches, not clicks ---- */
        if (perf16.amt[10] > 0.001f) {
            float m = perf16.amt[10];
            if (++perf16.crush_cnt >= crush_hold) {
                perf16.crush_cnt = 0;
                perf16.crush_hold_l = (float)(int)(l * crush_step) * crush_inv;
                perf16.crush_hold_r = (float)(int)(r * crush_step) * crush_inv;
            }
            perf16.crush_lp_l += 0.35f * (perf16.crush_hold_l - perf16.crush_lp_l);
            perf16.crush_lp_r += 0.35f * (perf16.crush_hold_r - perf16.crush_lp_r);
            l += (perf16.crush_lp_l * 1.15f - l) * m;
            r += (perf16.crush_lp_r * 1.15f - r) * m;
        }
        /* ---- PHASER: four modulated allpasses a side, opposite phase ---- */
        if (perf16.amt[2] > 0.001f) {
            float m = perf16.amt[2], gl = pf_gl, gr = pf_gr, xl = l, xr = r;
            int st;
            for (st = 0; st < 4; st++) {
                float yl = -gl * xl + perf16.ph_x[0][st] + gl * perf16.ph_y[0][st];
                float yr = -gr * xr + perf16.ph_x[1][st] + gr * perf16.ph_y[1][st];
                perf16.ph_x[0][st] = xl; perf16.ph_y[0][st] = yl; xl = yl;
                perf16.ph_x[1][st] = xr; perf16.ph_y[1][st] = yr; xr = yr;
            }
            l += ((l + xl) * 0.62f - l) * m;
            r += ((r + xr) * 0.62f - r) * m;
        }
        /* ---- CHORUS: slow modulated taps, opposite phase, gentle width ---- */
        if (perf16.amt[3] > 0.001f) {
            float m = perf16.amt[3], dly = pf_ch_dly;
            l += (perf16_tap(dly) * 0.85f - l * 0.15f) * m * 0.72f;   /* was 0.55: measured only +0.2 dB, barely there */
            r += (perf16_tap(1900.0f - dly) * 0.85f - r * 0.15f) * m * 0.72f;
        }
        /* ---- FLANGE: as 0.2.16 (modulated interpolated tap, smooth) ---- */
        if (perf16.fl_mix > 0.001f) {
            /* TONE works the tap's brightness (it did nothing here):
             * centre is the old sound, below blends to a darkened tap,
             * above adds the tap's highs back with emphasis. */
            float dly = pf_fl_dly, a_l, a_r, m = perf16.fl_mix, tb = tone * 2.0f - 1.0f;
            a_l = perf16_tap(dly);
            a_r = perf16_tap(300.0f - dly);
            perf16.fl_lp_l += 0.25f * (a_l - perf16.fl_lp_l);
            perf16.fl_lp_r += 0.25f * (a_r - perf16.fl_lp_r);
            if (tb < 0.0f) {
                a_l += (perf16.fl_lp_l - a_l) * -tb;
                a_r += (perf16.fl_lp_r - a_r) * -tb;
            } else {
                a_l += (a_l - perf16.fl_lp_l) * tb * 0.8f;
                a_r += (a_r - perf16.fl_lp_r) * tb * 0.8f;
            }
            l += ((l * 0.72f + a_l * 0.78f) - l) * m;
            r += ((r * 0.72f + a_r * 0.78f) - r) * m;
        }
        /* ---- FILTER row: smooth common mixes, ~120 ms in / ~90 ms out
         * like every other effect. LOW/HIGH share one mix (the larger
         * amount) into the dry; BAND then crossfades from THAT result
         * by its own amount, fed by it. Before, BAND's presence switched
         * the output mix to band_amt alone with LOW/HIGH applied at full
         * strength inside -- pressing BAND over a held LOW (or releasing
         * LOW under a held BAND) stepped instead of gliding. All three
         * held at full is the same chain as before. ---- */
        if (perf16.low_amt + perf16.high_amt + perf16.band_amt > 0.001f) {
            float fl = l, fr = r, dl0 = l, dr0 = r;
            float m = perf16.low_amt > perf16.high_amt ? perf16.low_amt : perf16.high_amt;
            if (perf16.low_amt > 0.001f) {
                float a = a_low;
                perf16.lp1_l += a * (fl - perf16.lp1_l);
                perf16.lp2_l += a * (perf16.lp1_l - perf16.lp2_l);
                perf16.lp1_r += a * (fr - perf16.lp1_r);
                perf16.lp2_r += a * (perf16.lp1_r - perf16.lp2_r);
                fl = perf16.lp2_l * 1.05f + (perf16.lp1_l - perf16.lp2_l) * 0.30f;  /* gentler resonance bump */
                fr = perf16.lp2_r * 1.05f + (perf16.lp1_r - perf16.lp2_r) * 0.30f;
            }
            if (perf16.high_amt > 0.001f) {   /* makeup 1.3: passband ~+2 dB (1.8 jumped +5) */
                float a = a_high;
                perf16.hp_l += a * (fl - perf16.hp_l);
                perf16.hp2_l += a * ((fl - perf16.hp_l) - perf16.hp2_l);
                perf16.hp_r += a * (fr - perf16.hp_r);
                perf16.hp2_r += a * ((fr - perf16.hp_r) - perf16.hp2_r);
                fl = ((fl - perf16.hp_l) - perf16.hp2_l) * 1.25f;  /* was 1.8: passband jumped +4 dB, abrupt */
                fr = ((fr - perf16.hp_r) - perf16.hp2_r) * 1.25f;
            }
            /* 0.2.43: LOW+HIGH together left ~-24 dB (near silence);
             * keep a dry residue scaled by the smaller amount. */
            if (perf16.low_amt > 0.001f && perf16.high_amt > 0.001f)
                m -= 0.18f * (perf16.low_amt < perf16.high_amt
                                  ? perf16.low_amt : perf16.high_amt);
            m = m * m * (3.0f - 2.0f * m);    /* smoothstep: soft start/end */
            l = dl0 + (fl - dl0) * m;         /* the common LOW/HIGH mix */
            r = dr0 + (fr - dr0) * m;
            if (perf16.band_amt > 0.001f) {   /* bp2 0.045: lows cut ~9 dB at 100 Hz (0.018 let them through) */
                float a = a_band, bl, br;
                perf16.bp_l += a * (l - perf16.bp_l);
                perf16.bp2_l += 0.045f * (l - perf16.bp2_l);
                perf16.bp_r += a * (r - perf16.bp_r);
                perf16.bp2_r += 0.045f * (r - perf16.bp2_r);
                bl = (perf16.bp_l - perf16.bp2_l) * 1.9f;  /* was 2.6: peak +3.7..5.5 dB, shouted */
                br = (perf16.bp_r - perf16.bp2_r) * 1.9f;
                bl = bl > 1.0f ? 1.0f : bl < -1.0f ? -1.0f : bl * (1.5f - 0.5f * bl * bl);
                br = br > 1.0f ? 1.0f : br < -1.0f ? -1.0f : br * (1.5f - 0.5f * br * br);
                { float bm = perf16.band_amt * perf16.band_amt *
                             (3.0f - 2.0f * perf16.band_amt);
                  l += (bl - l) * bm;
                  r += (br - r) * bm; }
            }
        }
        /* ---- ECHO: a true dotted eighth from the fxbus send delay
         * (perf_delay_control below, once a block): the capture ring is
         * only 186 ms, so a tap from it could never be a dotted eighth
         * below ~430 BPM -- it was an 86 ms slapback wearing the name.
         * The send delay's division 7 is 1/8. at any tempo, it runs
         * pre-master (volume and limiter apply), and its feedback gives
         * the repeats. DUB works the same delay, harder. ---- */
        /* ---- SPRING: irregular taps through allpass diffusion, bright boing
         * over the dry (the bouzouki's own amp spring) ---- */
        if (perf16.amt[1] > 0.001f) {
            float tap = perf16_at(perf16.wpos - 613u) * 0.50f +
                        perf16_at(perf16.wpos - 1429u) * 0.42f +
                        perf16_at(perf16.wpos - 2711u) * 0.34f +
                        perf16_at(perf16.wpos - 4397u) * 0.26f +
                        perf16_at(perf16.wpos - 6121u) * 0.18f;
            float ap, add;
            ap = -0.55f * tap + perf16.spring_ap1;
            perf16.spring_ap1 = tap + 0.55f * ap;
            tap = -0.45f * ap + perf16.spring_ap2;
            perf16.spring_ap2 = ap + 0.45f * tap;
            perf16.spring_lp += 0.08f * (tap - perf16.spring_lp);
            add = (tap - perf16.spring_lp * 0.7f) * perf16.amt[1] *
                  (0.30f + 0.70f * space) * 0.68f;   /* SPACE floor: 0 still rings; 0.2.43 level down */
            l += add;
            r += add * 0.9f;
        }
        /* ---- PITCH / SHIMMER: granular octave up; PITCH blends it in,
         * SHIMMER adds its halo with a quiet echo tail ---- */
        if (perf16.amt[14] > 0.001f || perf16.amt[8] > 0.001f) {
            float oct;
            perf16.pitch_pos_q8 += 512u;       /* twice the speed: an octave */
            /* The read head gains a sample a sample on the write head, so
             * its lag shrinks: when the far head (pos + 2048) would catch
             * the writer, jump back exactly one 4096 window. The jump is a
             * whole window, so the triangle crossfade phase is unchanged
             * and there is no click. (The old test reset whenever the lag
             * exceeded 3584 -- including right after its own reset to
             * 4096 -- so the head was re-pinned every sample and PITCH
             * never actually rose an octave.) A stale/overshot lag (the
             * effect was off a long while) re-seeds at 4096. */
            if ((perf16.wpos - (perf16.pitch_pos_q8 >> 8)) <= 2304u)
                perf16.pitch_pos_q8 -= 4096u << 8;
            else if ((perf16.wpos - (perf16.pitch_pos_q8 >> 8)) > PERF16_CAP - 512u)
                perf16.pitch_pos_q8 = (perf16.wpos - 4096u) << 8;
            oct = perf16_octave();
            if (perf16.amt[14] > 0.001f) {   /* 0.2.36: stronger octave, dry body kept under it */
                float m = perf16.amt[14] * (0.55f + 0.45f * depth);
                l = l * (1.0f - m * 0.8f) + oct * 1.15f * m;  /* was 1.5: peak 0.68 vs dry 0.40 */
                r = r * (1.0f - m * 0.8f) + oct * 1.15f * m;
            }
            if (perf16.amt[8] > 0.001f) {
                float add;
                perf16.shim_lp += 0.06f * (oct - perf16.shim_lp);
                add = ((oct - perf16.shim_lp) * 0.50f +  /* was 0.64: peak 0.64-0.69 */
                       perf16_at(perf16.wpos - (echo_dly > 3800u ? 3800u : echo_dly)) * 0.18f) *
                      perf16.amt[8] * (0.30f + 0.70f * space);   /* SPACE floor, as SPRING */
                l += add;
                r += add * 0.92f;
            }
        }
        /* ---- TREMOLO / PAN: one LFO family, musical rates from the tempo ---- */
        if (perf16.amt[12] > 0.001f || perf16.amt[13] > 0.001f) {
            float s = pf_tr_s;            /* 8ths LFO, control rate above */
            if (perf16.amt[12] > 0.001f) {   /* 0.2.36: deeper dip, makeup keeps the body */
                float d = 0.5f - 0.5f * s;
                float g = (1.0f - perf16.amt[12] * depth * 0.92f * d * (0.6f + 0.4f * d)) *
                          (1.0f + 0.18f * perf16.amt[12]);
                l *= g;
                r *= g;
            }
            if (perf16.amt[13] > 0.001f) {   /* 0.2.36: opposite side lifts, power stays */
                float p = s * perf16.amt[13] * depth;
                float pl = p > 0.0f ? p : 0.0f, pr = p < 0.0f ? -p : 0.0f;
                l *= 1.0f - pl * 0.92f + pr * 0.38f;
                r *= 1.0f - pr * 0.92f + pl * 0.38f;
            }
        }
        /* ---- SUB DROP: a sine that falls 120 -> 38 Hz, retriggered every
         * beat while held, soft attack, long tail ---- */
        if ((held & FX16_SUB) || perf16.sub_env > 0.001f) {
            float freq, add;
            if (held & FX16_SUB) {
                if (++perf16.sub_cnt >= step16 * 4u) {
                    perf16.sub_cnt = 0;
                    perf16.sub_t = 0.0f;
                }
                perf16.sub_env += (1.0f - perf16.sub_env) * 0.001f;
            } else
                perf16.sub_env *= 0.99995f;
            perf16.sub_t += 1.0f / 44100.0f;
            freq = 38.0f + 82.0f * (perf16.sub_t < 0.45f ?
                   (1.0f - perf16.sub_t * 2.2f) * (1.0f - perf16.sub_t * 2.2f) : 0.0f);
            perf16.sub_ph += freq * (1.0f / 44100.0f);
            if (perf16.sub_ph >= 1.0f) perf16.sub_ph -= 1.0f;
            /* vol: the master volume the dry already went through -- the
             * sub is generated here, after the master, so without it the
             * drop stayed full level with the MASTER knob down. (USB FULL
             * passes vol = 1 and engine_volume applies the knob after.) */
            /* 0.2.36: a real drop -- louder, decaying per beat, the dry
             * ducks under it; the old flat sine stepped down at 0.9 s. */
            {
                float dec = perf16.sub_t < 0.7f ?
                            1.0f - 0.55f * perf16.sub_t * (1.0f / 0.7f) : 0.45f;
                float duck = 1.0f - 0.30f * perf16.sub_env * dec * wet;
                add = fm_sinf(perf16.sub_ph * 6.2831853f) * perf16.sub_env *
                      (0.10f + 0.20f * depth) * wet * vol * dec;  /* was 0.12+0.26: peak 0.66 */
                l = l * duck + add;
                r = r * duck + add;
            }
        }
        /* soft ceiling, only while an effect is actually sounding: the
         * master limiter ran before this stage, so stacked effects could
         * push past it into the hard clamp. A knee at 0.89 (the limiter's
         * own) bending to ~1.05; untouched when nothing is held. */
        {   /* ceiling while held OR while any release tail still sounds */
            int tail = held || perf16.sub_env > 0.001f ||
                       perf16.fl_mix > 0.001f || perf16.low_amt > 0.001f ||
                       perf16.high_amt > 0.001f || perf16.band_amt > 0.001f;
            int kk;
            for (kk = 0; kk < 16 && !tail; kk++)
                if (perf16.amt[kk] > 0.001f) tail = 1;
            if (tail) {
            float al = l < 0.0f ? -l : l, ar = r < 0.0f ? -r : r;
            if (al > 0.89f) { float x = (al - 0.89f) * 6.25f; l = (l < 0.0f ? -1.0f : 1.0f) * (0.89f + 0.16f * x / (1.0f + x)); }
            if (ar > 0.89f) { float x = (ar - 0.89f) * 6.25f; r = (r < 0.0f ? -1.0f : 1.0f) * (0.89f + 0.16f * x / (1.0f + x)); }
            }
        }
        out_l[i] = l;
        out_r[i] = r;
        }
        }
    }
}

#ifdef X0X_HOST
/* perf16 sine test (tests/host/perf16_test.c): PITCH on a 220 Hz sine must
 * come out an octave up (~880 crossings/s), SHIMMER likewise, SUB DROP
 * must follow the master volume, WET 0 must mean no effect. */
int engine_host_perf16_sine(float freq, unsigned held, float vol, float *peak)
{
    static float l[256], r[256];
    int i, b, crossings = 0;
    float prev = 0.0f, pk = 0.0f;
    uint8_t *z = (uint8_t *)&perf16;
    for (i = 0; i < (int)sizeof perf16; i++)
        z[i] = 0;
    seq.perf16 = (uint16_t)held;
    if (!fx.dbuf)                    /* ECHO/DUB work the send delay */
        fxbus_init(&fx, dly_buf, DLY_LEN - PERF16_CAP);
    for (b = 0; b < 44100 / 256; b++) {
        for (i = 0; i < 256; i++) {
            float ph = freq * (float)(b * 256 + i) * (1.0f / 44100.0f);
            l[i] = r[i] = 0.4f * fm_sin_turns(ph);
        }
        perf16_process(l, r, 256, vol);
        if (b >= 44100 / 512) {                  /* second half: settled */
            for (i = 0; i < 256; i++) {
                if ((prev < 0.0f && l[i] >= 0.0f) || (prev > 0.0f && l[i] <= 0.0f))
                    crossings++;
                if (fm_fabsf(l[i]) > pk)
                    pk = fm_fabsf(l[i]);
                prev = l[i];
            }
        }
    }
    seq.perf16 = 0;
    if (peak)
        *peak = pk;
    return crossings;                            /* per ~0.5 s */
}
/* capture variant for tests/host/perf16_response_test.c: the filter
 * amounts glide with tau ~378 ms, so a response measurement needs a
 * couple of seconds to settle before the tail is taken. */
int engine_host_perf16_capture(float freq, unsigned held, float vol, float seconds,
                               float *out_l, float *out_r, int max)
{
    static float l[256], r[256];
    int i, b, blocks = (int)(seconds * 44100.0f / 256.0f), got = 0;
    uint8_t *z = (uint8_t *)&perf16;
    for (i = 0; i < (int)sizeof perf16; i++)
        z[i] = 0;
    seq.perf16 = (uint16_t)held;
    if (!fx.dbuf)
        fxbus_init(&fx, dly_buf, DLY_LEN - PERF16_CAP);
    for (b = 0; b < blocks; b++) {
        for (i = 0; i < 256; i++) {
            float ph = freq * (float)(b * 256 + i) * (1.0f / 44100.0f);
            l[i] = r[i] = 0.4f * fm_sin_turns(ph);
        }
        perf16_process(l, r, 256, vol);
        if (b >= blocks - (max + 255) / 256) {
            for (i = 0; i < 256 && got < max; i++, got++) {
                out_l[got] = l[i];
                out_r[got] = r[i];
            }
        }
    }
    seq.perf16 = 0;
    return got;
}
#endif

/* the output's scale: Felucca's -6 dBFS ceiling of the 24-bit codec (2^22), or its full scale (LOUD); the
 * clamp keeps an over from wrapping (normal: the codec's own full scale, as before) */
static volatile float out_scale = 4194303.0f, out_lim = 2.0f;
void engine_out_loud(int on)
{
    out_scale = on ? 8388607.0f : 4194303.0f;
    out_lim = on ? 1.0f : 2.0f;
}

/* USB AUDIO FULL (#12): the render at full level, for the USB tap, and the MASTER knob after it, for
 * the speaker, headphones and line out (with the master's ~10 ms glide). The limiter then works at
 * full level too: turned down, the FM-1 plays what it sends, quieter. */
static volatile int usb_full;
static float vol_after = -1.0f;
void engine_usb_full(int on) { usb_full = on; }

void engine_volume(int32_t *out_lr, uint32_t n)
{
    float vol = (float)plat_master() / 4096.0f, v = vol_after < 0.0f ? vol : vol_after;
    uint32_t i;
    if (!usb_full) {
        vol_after = -1.0f;
        return;
    }
    for (i = 0; i < n; i++) {
        if (v != vol) {
            v += (vol - v) * 0.0022651f;
            if (fm_fabsf(vol - v) < 1e-5f)
                v = vol;
        }
        out_lr[2u * i] = (int32_t)((float)out_lr[2u * i] * v);
        out_lr[2u * i + 1u] = (int32_t)((float)out_lr[2u * i + 1u] * v);
    }
    vol_after = v;
}

void engine_sound_defaults(sound_t *s)
{
    int t, v, i;
    uint8_t *z = (uint8_t *)s;
    for (i = 0; i < (int)sizeof *s; i++)
        z[i] = 0;
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t) && v < NVOICES_MAX; v++)
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++) {
                const x0x_param_t *p = engine_param(t, v, i);
                s->v[t][v][i] = p ? p->def : 0;
            }
    /* the factory mix, balanced by tools/mix_report.py: the 808 sits under,
     * the 303 sings sweet and round (0.2.21: the user found the old RAT
     * acid scream too sharp to sit with ethnic techno / techno rebetiko),
     * Synth 3 leads with a little space; the master squeezes and pumps.
     * Each engine's own voicing (its pot defaults) is left as its original;
     * only these are Camel Groove's. Saved projects keep their own pots:
     * this is the new-project voicing only, no format change. */
    s->v[T_MIX][PART_808][MX_LEVEL] = 112;
    s->v[T_808][D8_KIT][0] = 127;                    /* kit level */
    s->v[T_MIX][PART_SYNTH2][MX_LEVEL] = 100;
    s->v[T_MIX][PART_SYNTH2][MX_DLY] = 60;
    s->v[T_MIX][PART_SYNTH2][MX_REV] = 12;
    s->v[T_MIX][PART_SYNTH3][MX_LEVEL] = 100;
    s->v[T_MIX][PART_SYNTH3][MX_REV] = 18;
    s->v[T_MIX][PART_SYNTH3][MX_DLY] = 24;
    /* Synth 3's per-preset knob memory (CUTOFF/RESO/ENV/MOD x 8 presets)
     * lives in T_S3's unused voice slots; centre = the preset as rendered */
    for (v = 1; v <= 2; v++)
        for (i = 0; i < NPARAMS_MAX; i++)
            s->v[T_S3][v][i] = 64;
    for (i = 0; i < SYNTHVA_NPARAMS; i++)
        s->v[T_303][2][i] = VA_P[i].def;
    for (i = 0; i < SYNTHFM_NPARAMS; i++)
        s->v[T_303][1][i] = BASS_FM_P[i].def;
    s->v[T_303][1][SYNTHFM_NPARAMS] = 10;   /* Analog Punch: clean, firm, dry bass */
    s->v[T_303][2][SYNTHVA_NPARAMS] = SYNTH_ENGINE_P.def;
    s->v[T_303][2][SYNTHVA_NPARAMS + 1] = 1;
    for (v = 0; v < NBASS; v++) {                    /* sweet 303 (0.2.21): round, still acid */
        if (v == 1) {
            s->v[T_MIX][PART_303A + v][MX_LEVEL] = 96;
            s->v[T_MIX][PART_303A + v][MX_DLY] = 0;
            s->v[T_MIX][PART_303A + v][MX_REV] = 0;
            continue;
        }
        /* Was cutoff 48 / reso 100 / envmod 85 / accent 100 / RAT 45: a
         * screaming acid line (solo centroid 2215 Hz) that fought the
         * bouzouki. Now the resonance and the envelope sweep are tamed,
         * the accent is a nudge not a bark, and a little Soft drive warms
         * instead of the RAT's fizz (centroid ~1170 Hz, same Hijaz line).
         * The acid is still there -- turn RESO/ENVMOD up and it bites --
         * it just starts sweet. Volume/mix rebalanced for the un-squashed
         * peak the Soft drive leaves. */
        s->v[T_303][v][BASS303_CUTOFF] = 46;
        s->v[T_303][v][BASS303_RESO] = 68;
        s->v[T_303][v][BASS303_ENVMOD] = 60;
        s->v[T_303][v][BASS303_DECAY] = 70;
        s->v[T_303][v][BASS303_ACCENT] = 65;
        s->v[T_303][v][BASS303_VOLUME] = 106;   /* 0.2.36: peak 0.85 -> ~0.63 */
        s->v[T_303][v][BASS303_DRIVE] = 16;
        s->v[T_303][v][BASS303_DRVTYPE] = 1;         /* Soft, not RAT */
        s->v[T_MIX][PART_303A + v][MX_LEVEL] = 72;
        s->v[T_MIX][PART_303A + v][MX_DLY] = v ? 60 : 48;   /* 303A: 48 (was 80, too wet) */
        s->v[T_MIX][PART_303A + v][MX_REV] = 12;
    }
    s->v[T_FX][0][FX_DL_TYPE] = 1;                   /* tape delay, dotted eighths */
    s->v[T_MST][0][MST_RATIO] = 4;                   /* 4:1 */
    s->v[T_MST][0][MST_THRESH] = 72;                 /* -21 dB (0.2.43: was -24) */
    s->v[T_MST][0][MST_MAKEUP] = 72;                 /* 0.2.43: was 85/+16 dB, limiter always on; 65 measured too quiet */
    s->v[T_MST][0][MST_ATTACK] = 85;                 /* 10 ms: faster grabbed each kick hard enough to click */
    s->v[T_MST][0][MST_RELEASE] = 58;                /* 100 ms: it breathes with the beat */
    s->v[T_MST][0][MST_PUMP] = 21;                   /* 4 dB of kick-keyed pump */
    s->v[T_MST][0][MST_COMP1] = 88;                  /* the one-knob COMP's nearest to the squash above */
    s->v[T_FX][1][0] = (uint8_t)(16 + s->v[T_FX][0][FX_DL_WEAR] * 111 / 127);   /* TAPE (ui.c R_TAPE): on, its wear */
}

void engine_sound_centre_drum_pans(sound_t *s)
{
    int t, v;
    for (t = T_808; t <= T_808; t++)
        for (v = 0; v < NDRUM && v < NVOICES_MAX; v++) {
            int i = engine_nparams(t, v) - 1;           /* PAN is every voice's last pot */
            const x0x_param_t *p = engine_param(t, v, i);
            if (p && p->def == 64 && p->max == 127)
                s->v[t][v][i] = 64;
        }
}

void engine_apply_sound(const sound_t *s)
{
    int t, v, i;
    engine_set(T_MST, 0, MST_COMP1, s->v[T_MST][0][MST_COMP1]);
    engine_set(T_MST, 0, MST_DJF, s->v[T_MST][0][MST_DJF]);

    /* Load Synth 1's preset before restoring its eight saved parameter values.
     * The preset command loads factory values and would otherwise overwrite edits. */
    engine_set(T_303, 1, SYNTHFM_NPARAMS, s->v[T_303][1][SYNTHFM_NPARAMS]);

    /* The same for Synth 2: its engine and preset first (the preset load resets
     * the pots to factory defaults), then its saved parameter values. Before this
     * fix the pots were sent before the engine/preset, so a saved PLUCK tweak
     * was lost on every load. */
    engine_set(T_303, 2, SYNTHVA_NPARAMS, s->v[T_303][2][SYNTHVA_NPARAMS]);
    engine_set(T_303, 2, SYNTHVA_NPARAMS + 1, s->v[T_303][2][SYNTHVA_NPARAMS + 1]);

    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < engine_nvoices(t) && v < NVOICES_MAX; v++)
            for (i = 0; i < engine_nparams(t, v) && i < NPARAMS_MAX; i++)
                if ((t != T_MST || i < MST_COMP1) &&
                    !(t == T_303 && v == 1 && i == SYNTHFM_NPARAMS) &&
                    !(t == T_303 && v == 2 && (i == SYNTHVA_NPARAMS || i == SYNTHVA_NPARAMS + 1)))
                    engine_set(t, v, i, s->v[t][v][i]);
}

void engine_drum(int kit, int voice, float vel)
{
    cq_put(C_DRUM, (uint32_t)kit, (uint32_t)voice, (uint32_t)(vel * 4095.0f));
}
void engine_bass_on(int part, int note, int accent, int slide)
{
    cq_put(C_BON, (uint32_t)part, (uint32_t)note, (uint32_t)((accent ? 1 : 0) | (slide ? 2 : 0)));
}
void engine_bass_off(int part) { cq_put(C_BOFF, (uint32_t)part, 0, 0); }
void engine_kompania_preview(void) { cq_put(C_KOMP, 0, 0, 0); }
/* v20: one preview note on SYNTH 2 (part 2) or SYNTH 3 (part 3) so a
 * preset/filter knob turn is heard at once -- in breakbeat the SYNTH 3
 * lane is sparse and quiet, so its preset knob seemed dead (Jiannis). */
void engine_preview_note(int part) { cq_put(C_PREV, (uint32_t)part, 0, 0); }
static int prev_frames, prev_part;
/* one-shots: a = sound (or throw kind), b = 0 key up / 1 key down / 2 throw,
 * c = the throw's sound. The quantization is worked out in the ISR (drain),
 * where the sequencer's grid is known exactly. */
void engine_oneshot_key(int sound, int down) { cq_put(C_OS, (uint32_t)sound, (uint32_t)(down != 0), 0); }
void engine_oneshot_loop(int action, int value) { cq_put(C_OS, (uint32_t)action, 3, (uint32_t)value); }
void engine_oneshot_throw(int kind, int sound) { cq_put(C_OS, (uint32_t)kind, 2, (uint32_t)sound); }
void engine_oneshot_cfg(int level, int root_midi, int scale, int rev, int dly)
{
    os_level = (uint8_t)(level < 0 ? 0 : level > 127 ? 127 : level);
    os_root = (uint8_t)(root_midi < 0 ? 0 : root_midi > 127 ? 127 : root_midi);
    os_scale = (uint8_t)(scale < 0 || scale >= OS_NSCALES ? OS_SCALE_MIN : scale);
    os_rev = (uint8_t)(rev < 0 ? 0 : rev > 127 ? 127 : rev);
    os_dly = (uint8_t)(dly < 0 ? 0 : dly > 127 ? 127 : dly);
}
uint32_t engine_oneshot_triggers(void) { return oneshot_triggers(&oneshot); }
int engine_oneshot_active(void) { return oneshot_active(&oneshot); }

/* ------------------------------------------------------- sequencer sink --- */
/* probability: each part's (and drum track's) chance on the step playing now, set by its T_PROB lane
 * before the step fires (motion_step runs first); 100 = always */
static uint8_t prob[NPARTS][NDRUM];
static uint32_t prob_rng = 0x2545F491u;
static int prob_skip(int part, int v)                 /* ISR: 1 = this hit does not play */
{
    uint32_t p = prob[part][v];
    if (p > 100u && p < PROB_COND + PROB_NCOND) {      /* A:B: the A-th of every B passes (seq_track_t.bars) */
        int a, b;
        prob_cond((int)p - PROB_COND, &a, &b);
        return (int)(seq.t[part].bars % (uint32_t)b) != a - 1;
    }
    if (p >= 100u)
        return 0;
    prob_rng ^= prob_rng << 13;
    prob_rng ^= prob_rng >> 17;
    prob_rng ^= prob_rng << 5;
    return prob_rng % 100u >= p;
}
static void s_drum(void *x, int kit, int v, float vel);
static int s_drum_seq(void *x, int kit, int v, float vel)
{
    if (prob_skip(kit, v))
        return 0;
    s_drum(x, kit, v, vel);
    return 1;
}
static void s_drum(void *x, int kit, int v, float vel)
{
    (void)x;
    if (v == 0)                          /* BD (both kits' track 1): the master's PUMP key */
        master_key(&mst, 0, vel);
    if ((unsigned)kit < NKIT && (unsigned)v < NDRUM)   /* MIX's drum pages: the track's meter jumps */
        eng_hit[kit][v] = (uint8_t)(vel >= 1.0f ? 255 : (int)(vel * 255.0f));
    if (kit == 0) {
        float vv = vel >= 0.999f ? 1.0f : vel * (D8_VEL_NORMAL / (88.0f / 127.0f));
        /* DARBUKA draft: on a darbuka-born rebetiko pattern the
         * LT/HT rows are membrane DUM/TEK, not toms. Every other
         * pattern (old saved, techno, breakbeat) triggers the
         * tom voices exactly as before. */
        if ((v == D8_LT || v == D8_HT) &&
            pattern_is_reb_darbuka(&seq.pat[seq.ppat[PART_808]]))
            drum808_trigger_darbuka(&d808, v, vv);
        else
            drum808_trigger(&d808, v, vv);
    }
}
static void camel_bass_on(int p, int note, int acc, int sl)
{
    if (p < 0 || p > 1)                          /* b303 has two slots (0, 1); p == 2 is Synth 2's */
        return;
    if (p == 1) {
        synthfm_note_on(&camel_fm, (uint8_t)note, (uint8_t)(acc ? 120 : 100));
    }
    else
        bass303_note_on(&b303[p], note, acc, sl);
}
static void camel_bass_note_off(int p, int note)
{
    if (p < 0 || p > 1)
        return;
    if (p == 1) {
        synthfm_note_off(&camel_fm, (uint8_t)note);
    }
    else
        bass303_note_off(&b303[p]);
}
static void camel_bass_off(int p)
{
    if (p < 0 || p > 1)
        return;
    if (p == 1) {
        synthfm_all_off(&camel_fm);
    }
    else
        bass303_note_off(&b303[p]);
}

static int s_bon(void *x, int p, int note, int acc, int sl)
{
    (void)x;
    if (prob_skip(PART_303A + p, 0)) {                /* skipped: a rest, and */
        camel_bass_off(p);                            /* no MIDI note either */
        return 0;
    }
    camel_bass_on(p, note, acc, sl);
    return 1;
}
static void s_boff(void *x, int p) { (void)x; camel_bass_off(p); }
static int s_synth2_on(void *x, int note, int acc, int sl)
{
    (void)x; (void)sl;
#ifdef X0X_HOST
    host_synth2_note_on_calls++;
#endif
    if (prob_skip(PART_SYNTH2, 0)) {
        synthva_all_off(&camel2_va); synthfm_all_off(&camel2_fm); pluck_all_off(&camel2_pluck);
        return 0;
    }
#ifdef X0X_HOST
    host_synth2_note_on_pass++;
#endif
    if (camel2_engine == 2) {
        pluck_note_on(&camel2_pluck, (uint8_t)note, (uint8_t)(acc ? 120 : 100), sl);
#ifdef X0X_HOST
        if (host_synth2_voice_peak < PLUCK_VOICES)
            host_synth2_voice_peak = PLUCK_VOICES;
#endif
    } else if (camel2_engine) {
        synthfm_note_on(&camel2_fm, (uint8_t)note, (uint8_t)(acc ? 120 : 100));
    } else {
        synthva_note_on(&camel2_va, (uint8_t)note, (uint8_t)(acc ? 120 : 100));
#ifdef X0X_HOST
        {
            int i;
            uint32_t active = 0;
            for (i = 0; i < SYNTHVA_VOICES; i++)
                if (camel2_va.voice[i].active) active++;
            if (active > host_synth2_voice_peak)
                host_synth2_voice_peak = active;
        }
#endif
    }
    return 1;
}
static void s_synth2_note_off(int note)
{
    if (camel2_engine == 2) pluck_note_off(&camel2_pluck, (uint8_t)note);
    else if (camel2_engine) synthfm_note_off(&camel2_fm, (uint8_t)note);
    else synthva_note_off(&camel2_va, (uint8_t)note);
}
static void s_synth2_off(void *x)
{
    (void)x;
    synthva_all_off(&camel2_va); synthfm_all_off(&camel2_fm); pluck_all_off(&camel2_pluck);
}

static int s_synth3_on(void *x, int note, int acc, int sl)
{
    (void)x;
    if (prob_skip(PART_SYNTH3, 0)) {
        synth3_all_off(&camel3);
        return 0;
    }
    synth3_note_on(&camel3, note, acc, sl);
    return 1;
}
static void s_synth3_note_off(int note) { synth3_note_off(&camel3, note); }
static void s_synth3_off(void *x) { (void)x; synth3_all_off(&camel3); }
static void s_midi(void *x, uint8_t st, uint8_t d1, uint8_t d2)
{
    uint32_t cin = st >= 0xF0 ? 0x0Fu : (uint32_t)(st >> 4);
    (void)x;
    plat_midi_out(cin | ((uint32_t)st << 8) | ((uint32_t)d1 << 16) | ((uint32_t)d2 << 24));
}
/* the kompania's chop on a melody-lane step: only on a rebetiko song (the
 * pattern's komp flag, an 18-step melody) and while the Synth 2 part is not
 * muted. It deliberately does NOT require Synth 2 to be the plucked
 * strings: the accompaniment is its own instrument, and gating it on the
 * lead's engine made the whole KOMPANIA page silently do nothing whenever
 * the lead was VA/FM. The chops sit on the zeibekiko groups (2+2+2+3
 * eighths = steps 0,4,8,12, and the last group's push at 16); Chop Dens
 * adds further chops one step at a time (see the table), so even a small
 * turn changes the rhythm. The chord is the group's harmony, derived from
 * the melody itself (pattern.c), so the accompaniment follows the song and
 * the user's edits to it. */
static void kompania_step(int p)
{
    const pattern_t *pat;
    uint8_t notes[KOMP_VOICES];
    float vel;
    int up = 0;
    if (kompania_get(&komp, KOMP_LEVEL) == 0 || !seq.playing)
        return;
    if ((seq.mute | seq.vmute) & (1u << (MUTE_BASS0 + 2)))
        return;
    pat = &seq.pat[seq.ppat[TRK_BASS0 + 2]];
    if (!(pat->komp & 1u) || (pat->bass[2].len != 18 && pat->bass[2].len != 16))
        return;
    /* 0.2.36 section roles, same flow as ethnic: INTRO sparse chops
     * (0/12), THEME builds, ANSWER full, ENDING only the cadence.
     * DRAFT HASAPIKO 2/4 (16 steps): down chops on every beat
     * 0/4/8/12, up tek-a chops on 2/6/10/14 by Chop Dens below. */
    if (pat->komp & KOMP_ARRANGE) {
        int sec = pat->rsv[0] & 3;
        int last = pat->bass[2].len - 2;
        if (sec == 0 && p != 0 && p != 12 && p != last)
            return;
        if (sec == 3 && p != 0 && p != last)
            return;
    }
    if (p == 0 || p == 4 || p == 8 || p == 12)
        vel = 0.82f;                                /* group starts, under the lead */
    else if (p == 16 && pat->bass[2].len == 18)
        vel = 0.78f;                                /* the last group's push */
    else {
        /* Chop Dens, graduated: extra chops join one at a time as the knob
         * rises (tail, offbeats, pushes, then the in-between steps), each
         * with its own threshold, so the rhythm audibly fills in across
         * the whole travel instead of jumping at three points. */
        static const struct { uint8_t step, at, vel; } extra[] = {
            {14, 12, 60}, {2, 24, 55}, {6, 36, 55}, {10, 48, 55},
            {7, 60, 50}, {11, 72, 50}, {15, 84, 50}, {3, 96, 45},
            {5, 104, 45}, {9, 112, 45}, {13, 120, 45}, {17, 127, 45},
        };
        int i, found = 0;
        for (i = 0; i < (int)(sizeof extra / sizeof extra[0]); i++)
            if (p == extra[i].step && komp.dens >= extra[i].at) {
                vel = (float)extra[i].vel * 0.01f;
                up = 1;
                found = 1;
                break;
            }
        if (!found)
            return;
    }
    pattern_rebetiko_chord(pat, p / 4, notes, 0);
    kompania_chop(&komp, notes, vel, up);
}

static void s_step(void *x, int t, int p)
{
    (void)x;
    eng_step[t] = (uint8_t)p;
    if (t == TRK_CLOCK)
        osl_step(p);                  /* the one-shot REC LOOP's grid */
    if (t == TRK_BASS0 + 2)
        kompania_step(p);
    if (mot_on)
        motion_step(&mot, t, seq.ppat[t], p, seq_next_step(&seq, t, p), seq_part_len(&seq, t));
}

/* --------------------------------------------------------------- motion --- */
static int mot_base(void *x, int t, int v, int i)
{
    (void)x;
    if (t == T_PROB)
        return 100;                                   /* a chance lane: always */
    if (t < 0 || t >= NTARGETS || v < 0 || v >= NVOICES_MAX || i < 0 || i >= NPARAMS_MAX)
        return 0;                                     /* a corrupt lane reads nothing */
    return mot_base_snd ? mot_base_snd->v[t][v][i] : 0;
}
static void cc_motion(int t, int v, int i, int val);
static void mot_apply(void *x, int t, int v, int i, int val)
{
    (void)x;
    if (t == T_PROB) {
        if ((v >> 4) < NPARTS && (v & 15) < NDRUM)
            prob[v >> 4][v & 15] = (uint8_t)val;
    } else if (t >= 0 && t < NTARGETS && v >= 0 && v < NVOICES_MAX && i >= 0 && i < NPARAMS_MAX) {
        apply_param(t, v, i, val);
        cc_motion(t, v, i, val);                      /* CC OUT ALL: what the lane plays goes out too */
    }
}

int engine_motion_part(int t, int v)
{
    switch (t) {
    case T_808: return PART_808;
    case T_303: return v >= 0 && v < NSEQ_BASS ? PART_303A + v : PART_808;
    case T_S3: return PART_SYNTH3;
    case T_MIX: return v < NPARTS ? v : PART_808;
    case T_PROB: return (v >> 4) < NPARTS ? v >> 4 : PART_808;
    default: return PART_808;                     /* FX, master: the bar */
    }
}
int engine_motion_value(int k) { return motion_value(&mot, k); }
void engine_motion_rec(int k) { motion_req_rec(&mot, k); }
void engine_motion_hold(int k) { motion_req_hold(&mot, k); }
static const seq_sink_t SINK = {s_drum_seq, s_bon, s_boff, s_midi, s_step, 0, s_synth2_on, s_synth2_off, s_synth3_on, s_synth3_off};

/* ------------------------------------------------------------- MIDI CC --- */
/* The fixed CC map (engine.h). A part's CCs on its own channel, the mixer's, the FX's and the master's on
 * MIX MIDI CH. In: the ISR passes each CC to the main loop through a ring (ui.c midicc.c sets it as its
 * knob). Out: the main loop sends what is changed by hand, the ISR what the lanes play (ALL), notes first. */
static const uint8_t BASS_CC[BASS303_NPARAMS] = {16, 17, 18, 19, 20, 21, 24, 25, 22, 26, 23, 27};
static const uint8_t VA_CC[SYNTHVA_NPARAMS] = {16, 17, 18, 19, 20, 21, 24, 25, 22, 26};
static const uint8_t BASS_SYNTH_CC[SYNTHFM_NPARAMS] = {16, 17, 18, 19, 20, 21, 24, 22};
/* each drum voice's Level, Tune and Decay pots (255: none); tests/host/midicc_test.c checks them by name */
#define NO_POT 255u
static const uint8_t DRUM_POT[NKIT][NDRUM][3] = {
    {{0, 3, 2}, {0, 3, 4}, {0, 1, 2}, {0, 1, 2}, {0, 1, 2}, {0, 1, 2}, {0, 1, 2}, {0, 1, 2}, {0, 2, 1},
     {0, 2, 1}, {0, 1, 2}}};
static const uint8_t DRUM_CC0[3] = {102, 20, 70};       /* voice 1's Level, Tune, Decay; voice k: + k */
static const uint8_t KIT_ACCENT[NKIT] = {1};            /* the 808 kit's Accent pot */
static const uint8_t MIX_CC[MX_NPARAMS] = {7, 91, 93, 10, 85};   /* level, sends, pan, DJ filter (85: 74 is cutoff/decay) */
#define MIX_LEVEL_CC 102                                /* MIX MIDI CH: the parts' levels, 102-106 */
static const struct { uint8_t cc, t, v, i; } MIXCH_MAP[] = {   /* MIX MIDI CH; the aliases last */
    {16, T_FX, 0, FX_DRIVE},       {17, T_MST, 0, MST_COMP1},    {18, T_MST, 0, MST_PUMP},
    {19, T_MST, 0, MST_DJF},       {71, T_MST, 0, MST_RESO},     {20, T_FX, 0, FX_RV_DECAY},
    {21, T_FX, 0, FX_RV_TONE},     {22, T_FX, 0, FX_DL_TIME},    {23, T_FX, 0, FX_DL_FDBK},
    {24, T_FX, 0, FX_DL_TONE},     {25, T_FX, 1, 0},             {74, T_MST, 0, MST_DJF}};
#define MIXCH_SENT 11                                   /* the entries before the aliases */
static volatile uint8_t cc_mode POOL, cc_mix POOL;      /* CC OUT; MIX MIDI CH 0-15 (SEQ_CH_OFF: none) */
void engine_cc_config(int mode, int mix_ch)
{
    cc_mode = (uint8_t)mode;
    cc_mix = (uint8_t)mix_ch;
}
int engine_cc_chan(int role) { return role < NPARTS ? seq.ch[role] : cc_mix; }

int engine_cc_param(int role, int cc, int *t, int *v, int *i)
{
    uint32_t k;
    int p = -1, kit;
    *v = 0;
    if (role < NPARTS)
        for (k = 0; k < MX_NPARAMS; k++)
            if (MIX_CC[k] == cc) {
                *t = T_MIX;
                *v = role;
                *i = (int)k;
                return 1;
            }
    switch (role) {
    case PART_808:
        kit = 0;
        *t = T_808;
        if (cc == 12) {
            *v = NDRUM;
            *i = KIT_ACCENT[kit];
            return 1;
        }
        for (k = 0; k < 3; k++)
            if (cc >= DRUM_CC0[k] && cc < DRUM_CC0[k] + NDRUM && DRUM_POT[kit][cc - DRUM_CC0[k]][k] != NO_POT) {
                *v = cc - DRUM_CC0[k];
                *i = DRUM_POT[kit][*v][k];
                return 1;
            }
        return 0;
    case PART_303A:
    case PART_303B:
    case PART_SYNTH2:
        *t = T_303;
        *v = role - PART_303A;
        if (*v == 0) {
            p = cc == 74 ? BASS303_CUTOFF : cc == 71 ? BASS303_RESO : cc == 75 ? BASS303_DECAY : -1;
            for (k = 0; p < 0 && k < BASS303_NPARAMS; k++) if (BASS_CC[k] == cc) p = (int)k;
        } else if (*v == 1) {
            p = -1;
            for (k = 0; k < SYNTHFM_NPARAMS; k++) if (BASS_SYNTH_CC[k] == cc) p = (int)k;
        } else {
            p = cc == 75 ? SYNTHVA_DECAY : -1;
            for (k = 0; p < 0 && k < SYNTHVA_NPARAMS; k++) if (VA_CC[k] == cc) p = (int)k;
        }
        *i = p;
        return p >= 0;
    case PART_SYNTH3:
        *t = T_S3;
        *i = cc == 16 || cc == 74 ? S3_CUTOFF : cc == 17 || cc == 71 ? S3_RESO :
             cc == 18 ? S3_ENV : cc == 19 ? S3_MOD : cc == 20 ? S3_PRESET : -1;
        return *i >= 0;
    default:
        if (cc >= MIX_LEVEL_CC && cc < MIX_LEVEL_CC + NPARTS) {
            *t = T_MIX;
            *v = cc - MIX_LEVEL_CC;
            *i = MX_LEVEL;
            return 1;
        }
        for (k = 0; k < sizeof MIXCH_MAP / sizeof MIXCH_MAP[0]; k++)
            if (MIXCH_MAP[k].cc == cc) {
                *t = MIXCH_MAP[k].t;
                *v = MIXCH_MAP[k].v;
                *i = MIXCH_MAP[k].i;
                return 1;
            }
        return 0;
    }
}

int engine_cc_of(int t, int v, int i, int *role)
{
    uint32_t k;
    switch (t) {
    case T_MIX:
        *role = v;
        return v >= 0 && v < NPARTS && i >= 0 && i < MX_NPARAMS ? MIX_CC[i] : -1;
    case T_303:
        *role = PART_303A + v;
        if (v == 0) return i >= 0 && i < BASS303_NPARAMS ? BASS_CC[i] : -1;
        if (v == 1) return i >= 0 && i < SYNTHFM_NPARAMS ? BASS_SYNTH_CC[i] : -1;
        return i >= 0 && i < SYNTHVA_NPARAMS ? VA_CC[i] : -1;
    case T_808: {
        int kit = 0;
        *role = PART_808;
        if (v == NDRUM)
            return i == KIT_ACCENT[kit] ? 12 : -1;
        if (v < 0 || v >= NDRUM)
            return -1;
        for (k = 0; k < 3; k++)
            if (DRUM_POT[kit][v][k] == i)
                return DRUM_CC0[k] + v;
        return -1;
    }
    case T_S3:
        *role = PART_SYNTH3;
        return i == S3_CUTOFF ? 16 : i == S3_RESO ? 17 : i == S3_ENV ? 18 :
               i == S3_MOD ? 19 : i == S3_PRESET ? 20 : -1;
    default:
        *role = NPARTS;
        for (k = 0; k < MIXCH_SENT; k++)
            if (MIXCH_MAP[k].t == t && MIXCH_MAP[k].v == v && MIXCH_MAP[k].i == i)
                return MIXCH_MAP[k].cc;
        return -1;
    }
}

static int cc_scaled(int t, int v, int i, int val)       /* a pot's value as 0..127 */
{
    const x0x_param_t *d = engine_param(t, v, i);
    int max = d && d->max ? d->max : 127;
    return (val * 127 + max / 2) / max;
}
static void cc_put(int ch, int cc, int val, int isr)
{
    uint32_t pkt = 0x0Bu | (uint32_t)(0xB0 | ch) << 8 | (uint32_t)cc << 16 | (uint32_t)val << 24;
    if (isr)
        plat_midi_out(pkt);
    else
        plat_midi_out_main(pkt);
}
/* a parameter's CC out, on its part's channel or MIX MIDI CH (a part's level also on MIX MIDI CH's 102-106):
 * the packets sent, 0 none */
static int cc_out(int t, int v, int i, int val, uint32_t *key, int isr)
{
    int role, cc = engine_cc_of(t, v, i, &role), ch, x, n = 0;
    if (cc < 0)
        return 0;
    x = cc_scaled(t, v, i, val);
    x = x < 0 ? 0 : x > 127 ? 127 : x;
    ch = engine_cc_chan(role);
    if (ch < 16) {
        cc_put(ch, cc, x, isr);
        *key = (uint32_t)ch << 16 | (uint32_t)cc << 8 | (uint32_t)x;
        n++;
    }
    if (t == T_MIX && i == MX_LEVEL && cc_mix < 16) {
        cc_put(cc_mix, MIX_LEVEL_CC + v, x, isr);
        if (!n)
            *key = (uint32_t)cc_mix << 16 | (uint32_t)(MIX_LEVEL_CC + v) << 8 | (uint32_t)x;
        n++;
    }
    return n;
}
#define CC_ROOM 16                                      /* the out queue keeps this much for the notes */
int engine_cc_send(int t, int v, int i, int val)
{
    uint32_t key;
    if (cc_mode == CC_OUT_OFF || plat_midi_out_room() < CC_ROOM + 2)
        return 0;
    return cc_out(t, v, i, val, &key, 0);
}

/* ALL: the lanes' CCs, at most CC_LANES_BLOCK a block and only with room for the notes left; the last
 * CC_ECHO_N sent, so a DAW sending them back is not taken for a hand on the knob */
#define CC_LANES_BLOCK 4
#define CC_ECHO_N 16u
static uint8_t cc_lanes_sent POOL;
static volatile uint32_t cc_echo[CC_ECHO_N] POOL;
static uint8_t cc_echo_w POOL;
static void cc_motion(int t, int v, int i, int val)    /* ISR */
{
    uint32_t key = 0;
    int n;
    if (cc_mode != CC_OUT_ALL || cc_lanes_sent + (t == T_MIX && i == MX_LEVEL ? 2 : 1) > CC_LANES_BLOCK ||
        plat_midi_out_room() < CC_ROOM + 2)
        return;                                         /* (a level goes out twice: its part's 7 and 102-106) */
    n = cc_out(t, v, i, val, &key, 1);
    if (n) {
        cc_lanes_sent = (uint8_t)(cc_lanes_sent + n);
        cc_echo[cc_echo_w++ % CC_ECHO_N] = key | 1u << 24;
    }
}
int engine_cc_echo(uint32_t pkt)
{
    uint32_t key = (pkt >> 8 & 15u) << 16 | (pkt >> 16 & 0x7Fu) << 8 | (pkt >> 24 & 0x7Fu) | 1u << 24, k;
    if (cc_mode != CC_OUT_ALL)
        return 0;
    for (k = 0; k < CC_ECHO_N; k++)
        if (cc_echo[k] == key)
            return 1;
    return 0;
}

/* the CCs that came in, for the main loop (raw USB-MIDI packets); full, the newest is dropped */
#define CC_INQ 32u
static volatile uint32_t cc_inq[CC_INQ] POOL;
static volatile uint8_t cc_in_w POOL, cc_in_r POOL;
static void cc_in_put(uint32_t pkt)
{
    uint8_t w = cc_in_w;
    if ((uint8_t)(w - cc_in_r) >= CC_INQ)
        return;
    cc_inq[w % CC_INQ] = pkt;
    __asm__ volatile("" ::: "memory");
    cc_in_w = (uint8_t)(w + 1u);
}
int engine_cc_take(uint32_t *pkt)
{
    uint8_t r = cc_in_r;
    if (r == cc_in_w)
        return 0;
    *pkt = cc_inq[r % CC_INQ];
    __asm__ volatile("" ::: "memory");
    cc_in_r = (uint8_t)(r + 1u);
    return 1;
}

/* ---------------------------------------------------------------- MIDI in --- */
/* Notes held from MIDI, per melodic part: a small stack (note + 1, so
 * note 0 is held like any other), the channel they came in on, and how
 * many. Overlapping notes slide (legato); releasing the top falls back
 * to the note still held under it instead of going silent, and a
 * channel change while notes are held does not strand them (their
 * note-offs are still accepted on the old channel). */
#define BASS_HELD_MAX 4
static uint8_t bass_held[NSEQ_BASS][BASS_HELD_MAX];
static uint8_t bass_held_src[NSEQ_BASS][BASS_HELD_MAX];  /* 0 = USB, 1 = TRS jack (0.2.43) */
static uint8_t bass_held_n[NSEQ_BASS];
static uint8_t bass_held_ch[NSEQ_BASS];

static void midi_note_on_part(int k, int note, int acc, int slide)
{
    if (k < NBASS) camel_bass_on(k, note, acc, slide);
    else if (k == 2) s_synth2_on(0, note, acc, slide);
    else s_synth3_on(0, note, acc, slide);
}
static void midi_note_off_part(int k, int note)
{
    if (k < NBASS) camel_bass_note_off(k, note);
    else if (k == 2) s_synth2_note_off(note);
    else s_synth3_note_off(note);
}
static void midi_all_off_part(int k)
{
    if (k < NBASS) camel_bass_off(k);
    else if (k == 2) s_synth2_off(0);
    else s_synth3_off(0);
}

static void midi_in(uint32_t pkt)
{
    uint8_t st = (uint8_t)(pkt >> 8), d1 = (uint8_t)(pkt >> 16) & 0x7F, d2 = (uint8_t)(pkt >> 24) & 0x7F;
    uint8_t ch = st & 0x0F, ty = st & 0xF0;
    uint8_t src = (uint8_t)((pkt >> 4) & 0xFu) ? 1 : 0;   /* cable: 0 USB, 1 TRS */
    int k, v;
    switch (st) {
    case 0xF8: seq_ext_clock(&seq); return;
    case 0xFA: seq_start(&seq); return;
    case 0xFB: seq_continue(&seq); return;
    case 0xFC: seq_stop(&seq); return;
    default: break;
    }
    if (ty == 0xB0) {
        if (d1 == 120 || d1 == 123) {                   /* all sound / notes off: the part's MIDI-held notes */
            for (k = 0; k < NSEQ_BASS; k++)
                if ((seq.ch[TRK_BASS0 + k] == ch ||
                     (bass_held_n[k] && bass_held_ch[k] == ch)) && bass_held_n[k]) {
                    midi_all_off_part(k);
                    bass_held_n[k] = 0;
                }
        } else
            cc_in_put(pkt);                             /* the main loop's (ui.c midicc.c) */
        return;
    }
    if (ty == 0x90 && d2 == 0)
        ty = 0x80;
    for (k = 0; k < NKIT; k++)                          /* each part on its own channel (GLO): the 808
                                                         * on GM drum notes (the same map the sequencer
                                                         * sends: BD SD LT MT HT RS CP CB CY OH CH --
                                                         * was the 909 map, so CB/CY/OH/CH played the
                                                         * wrong voices from a GM controller) */
        if (seq.ch[k] == ch && ty == 0x90) {
            static const uint8_t GM8[NDRUM] = {36, 38, 41, 45, 50, 37, 39, 56, 49, 46, 42};
            for (v = 0; v < NDRUM; v++)
                if (GM8[v] == d1)
                    s_drum(0, k, v, (float)d2 / 127.0f);
        }
    for (k = 0; k < NSEQ_BASS; k++) {                   /* the melodic parts: overlapping notes slide */
        int mine = seq.ch[TRK_BASS0 + k] == ch ||
                   (bass_held_n[k] && bass_held_ch[k] == ch);
        int j, at = -1;
        if (!mine)
            continue;
        for (j = 0; j < bass_held_n[k]; j++)
            if (bass_held[k][j] == (uint8_t)(d1 + 1u) &&
                (at < 0 || bass_held_src[k][j] == src))
                at = j;                   /* same note both cables: own source first */
        if (ty == 0x90) {
            int slide = bass_held_n[k] > 0 && at != bass_held_n[k] - 1;
            if (at >= 0) {                              /* already held: to the top */
                for (j = at; j + 1 < bass_held_n[k]; j++) {
                    bass_held[k][j] = bass_held[k][j + 1];
                    bass_held_src[k][j] = bass_held_src[k][j + 1];
                }
                bass_held_n[k]--;
            }
            if (bass_held_n[k] >= BASS_HELD_MAX) {      /* full: the oldest falls off */
                for (j = 0; j + 1 < BASS_HELD_MAX; j++) {
                    bass_held[k][j] = bass_held[k][j + 1];
                    bass_held_src[k][j] = bass_held_src[k][j + 1];
                }
                bass_held_n[k] = BASS_HELD_MAX - 1;
            }
            bass_held_src[k][bass_held_n[k]] = src;
            bass_held[k][bass_held_n[k]++] = (uint8_t)(d1 + 1u);
            bass_held_ch[k] = ch;
            midi_note_on_part(k, d1, d2 >= 100, slide);
        } else if (ty == 0x80 && at >= 0) {
            int was_top = at == bass_held_n[k] - 1;
            for (j = at; j + 1 < bass_held_n[k]; j++) {
                bass_held[k][j] = bass_held[k][j + 1];
                bass_held_src[k][j] = bass_held_src[k][j + 1];
            }
            bass_held_n[k]--;
            if (k == 0 && was_top && bass_held_n[k])
                /* the mono 303: fall back to the note still held under it */
                midi_note_on_part(k, bass_held[k][bass_held_n[k] - 1] - 1, 0, 1);
            else if (k == 0 && !was_top)
                ;                       /* not sounding; the stack just forgets it */
            else
                midi_note_off_part(k, d1);   /* poly parts: every held note sounds */
        }
    }
}

/* ---------------------------------------------------------------- render --- */
static void drain(void)
{
    uint32_t r = cq_r, pkt;
    int guard = 64, cguard = CQ;              /* the CQ loop had no bound (the MIDI loop has 64) */
    while (r != cq_w && cguard-- > 0) {
        uint32_t c = cq[r % CQ], type = c >> 28, a = (c >> 20) & 0xFFu, b = (c >> 12) & 0xFFu, v = c & 0xFFFu;
        r++;
        if (type < 8u)
            apply_param((int)type, (int)a, (int)b, (int)v);
        else if (type == C_DRUM)
            s_drum(0, (int)a, (int)b, (float)v / 4095.0f);
        else if (type == C_BON && a < NSEQ_BASS) {
            if (a < NBASS) camel_bass_on((int)a, (int)b, (int)(v & 1u), (int)((v >> 1) & 1u));
            else if (a == 2) s_synth2_on(0, (int)b, (int)(v & 1u), (int)((v >> 1) & 1u));
            else s_synth3_on(0, (int)b, (int)(v & 1u), (int)((v >> 1) & 1u));
        } else if (type == C_BOFF && a < NSEQ_BASS) {
            if (a < NBASS) camel_bass_off((int)a);
            else if (a == 2) s_synth2_off(0);
            else s_synth3_off(0);
        }
        else if (type == C_OS) {
            /* quantized to the NEAREST 16th of the drum track's grid (swing
             * included) while playing; at once while stopped. A press in
             * the first ~45% after a step sounds on that step -- quantizing
             * it to the next one put every on-the-beat tap a whole 16th
             * late, which is what "not in the rhythm" felt like. The REC
             * LOOP captures it on the step it sounded on (back).
             * An external clock arms to_next only on its ticks: past two
             * steps it is not a grid, so fall back to one step from now. */
            uint32_t step = seq_step_q8(&seq, RATE_16) >> 8, delay = 0;
            uint32_t swing = seq_swing_q8(&seq) >> 8;
            int parity = 0, back = 0, bar_pos = -1;  /* -1: stopped, no bar phase */
            if (seq.playing) {
                uint32_t tn = seq.t[TRK_CLOCK].to_next;
                int len = seq_part_len(&seq, TRK_CLOCK);
                int pos = seq.t[TRK_CLOCK].pos;
                if (tn != 0xFFFFFFFFu && (tn >> 8) <= step * 2u) {
                    delay = tn >> 8;
                    if (seq.t[TRK_CLOCK].started && delay > step * 11u / 20u) {
                        delay = 0;              /* just after a step: on it */
                        back = 1;
                        parity = pos & 1;
                        bar_pos = pos;
                    } else {
                        parity = ((pos + 1) % len) & 1;
                        bar_pos = (pos + 1) % len;
                    }
                } else {
                    delay = step;
                    parity = ((pos + 1) % len) & 1;
                    bar_pos = (pos + 1) % len;
                }
            }
            oneshot_set_key(&oneshot, os_root, os_scale);   /* clamped in oneshot_set_key */
            if (b == 3)
                osl_control((int)a, (int)v);       /* the REC LOOP knobs */
            else if (b == 2) {
                osl_capture(2, (int)v, (int)a, back);
                oneshot_throw(&oneshot, (int)a, (int)v, delay, step, swing, parity);
            } else {
                osl_capture(b ? 0 : 1, (int)a, 0, back);
                osl_held_key((int)a, (int)b, 0, delay, step, swing, parity, bar_pos);
            }
        } else if (type == C_KOMP) {
            /* KOMPANIA knob feedback: one chop of the current song's first
             * chord (or a plain D chord when there is no song yet), so the
             * instrument/level/damp is heard the moment the knob turns,
             * playing or stopped. */
            const pattern_t *pat = &seq.pat[seq.ppat[TRK_BASS0 + 2]];
            uint8_t notes[KOMP_VOICES];
            if (pat->bass[2].len == 18 || pat->bass[2].len == 16)
                pattern_rebetiko_chord(pat, 0, notes, 0);
            else { notes[0] = 50; notes[1] = 54; notes[2] = 57; }
            kompania_chop(&komp, notes, 0.9f, 0);
            komp_preview = 22050;                   /* ~0.5 s: let it ring stopped */
        } else if (type == C_PREV) {
            prev_part = (int)a;
            prev_frames = 15435;                    /* ~0.35 s gate */
            if (a == 2) {
                if (camel2_engine == 2) pluck_note_on(&camel2_pluck, 57, 120, 0);
                else if (camel2_engine) synthfm_note_on(&camel2_fm, 57, 120);
                else synthva_note_on(&camel2_va, 57, 120);
            } else
                synth3_note_on(&camel3, 60, 1, 0);
        }
    }
    cq_r = r;
    {   /* 0.2.43 USB disconnect: release only the notes USB was
         * holding (their note-offs will never come); TRS-held and
         * sequencer notes play on. */
        static int usb_was;
        int usb_now = plat_usb_midi_connected();
        if (usb_was && !usb_now) {
            int k, j;
            for (k = 0; k < NSEQ_BASS; k++) {
                int w = 0;
                for (j = 0; j < bass_held_n[k]; j++) {
                    if (bass_held_src[k][j] == 0) {
                        if (k != 0)
                            midi_note_off_part(k, bass_held[k][j] - 1);
                    } else {
                        bass_held[k][w] = bass_held[k][j];
                        bass_held_src[k][w] = bass_held_src[k][j];
                        w++;
                    }
                }
                if (k == 0 && w < bass_held_n[k]) {
                    if (w)
                        midi_note_on_part(k, bass_held[k][w - 1] - 1, 0, 1);
                    else
                        midi_all_off_part(k);
                }
                bass_held_n[k] = (uint8_t)w;
            }
        }
        usb_was = usb_now;
    }
    while (guard-- && plat_midi_in(&pkt))
        midi_in(pkt);
}

static float part_peak[NPARTS];
/* dry into L and R by the part's pan; the sends stay mono (the reverb and delay make the width) */
/* a mix gain that glides to its target (one pole, ~10 ms) instead of stepping each block, which
 * zippered on quick turns of LEVEL, PAN or a send. cur < 0: never used, takes the target at once
 * (no fade-in at boot); settled, cur IS the target, so the product is the unsmoothed one exactly */
typedef struct { float cur, tgt; } glide_t;
#define GLIDE_A 0.0022651f                                /* 1 - exp(-1 / (10 ms * 44.1 kHz)) */
static void glide_set(glide_t *g, float t)
{
    g->tgt = t;
    if (g->cur < 0.0f)
        g->cur = t;
}
/* each part's gains: dry left and right, its reverb and delay sends, and (drums) the voices' own sends */
enum { GL_L, GL_R, GL_REV, GL_DLY, GL_VREV, GL_VDLY, GL_N };
static glide_t mix_glide[NPARTS][GL_N] = {
    {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
    {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
    {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}};
static void mix_targets(int p, float g)                     /* g: the part level */
{
    glide_set(&mix_glide[p][GL_L], g * mix_pl[p]);
    glide_set(&mix_glide[p][GL_R], g * mix_pr[p]);
    glide_set(&mix_glide[p][GL_REV], g * mix_rev[p]);
    glide_set(&mix_glide[p][GL_DLY], g * mix_dly[p]);
    glide_set(&mix_glide[p][GL_VREV], g);
    glide_set(&mix_glide[p][GL_VDLY], g);
}

#if X0X_DEBUG
/* development: what one block cost, for the worst-block record (main_fm1.c render_block) */
volatile uint32_t eng_dbg_wait, eng_dbg_nsub;  /* 24 MHz ticks waiting for core 1, stretches */
#endif

/* the mix of one stretch between two events: dry left and right, the reverb and delay sends;
 * t0..tr the 808's scratch, kbuf Synth 3's */
static float dry_l[256], dry_r[256], rev[256], dly[256], t0[256], t1[256], t2[256], tr[256], kbuf[256], synth2_buf[256];

/* the HOME MIXER DJ filter on one buffer of part p (see mix_filt above).
 * Centre (60..68) is a true bypass; the state still tracks the input so
 * engaging the highpass does not click. */
static void __attribute__((noinline)) dj_filter(int p, int chan, float *buf, uint32_t n)
{
    float cur = mix_filt[p], tgt = mix_filt_tgt[p], fc, x, a, lp;
    uint32_t i;
    /* The glide advances once per part per block, by the block's actual
     * length (tau ~120 ms): chan 0 is each part's first buffer. The 808
     * runs four buffers (L, R, two sends) -- advancing in each made its
     * sweep four times too fast and put L and R at different corners. */
    if (chan == 0 && cur != tgt) {   /* CPU draft5: no expf when settled */
        cur += (tgt - cur) * (1.0f - fm_expf(-(float)n * (1.0f / (0.120f * 44100.0f))));
        if (fm_fabsf(tgt - cur) < 0.05f)
            cur = tgt;
        mix_filt[p] = cur;
    }
    lp = mix_filt_lp[p][chan];
    if (cur >= 60.0f && cur <= 68.0f) {       /* off: exact bypass, state tracks */
        if (n)
            mix_filt_lp[p][chan] = buf[n - 1];
        return;
    }
    if (cur < 60.0f) {                        /* lowpass closing down */
        fc = 12000.0f * fm_exp2f((cur - 60.0f) * 0.1f);
        x = 6.2831853f * fc * (1.0f / 44100.0f);
        a = x / (1.0f + x);
        for (i = 0; i < n; i++) {
            lp += (buf[i] - lp) * a;
            buf[i] = lp;
        }
    } else {                                  /* highpass opening up */
        fc = 80.0f * fm_exp2f((cur - 68.0f) * (1.0f / 12.0f));
        x = 6.2831853f * fc * (1.0f / 44100.0f);
        a = x / (1.0f + x);
        for (i = 0; i < n; i++) {
            lp += (buf[i] - lp) * a;
            buf[i] -= lp;
        }
    }
    mix_filt_lp[p][chan] = lp;
}

/* the second core's job (or the first's, after its own part, with one core): the 808 into t0..tr
 * and Synth 3 into kbuf; arg bit 8: not timed (the cycle counter is the first core's). Nothing
 * here is mixed: the first core does that afterwards, in one core's order */
static int s3_silent_now = 1;
static int s2_idle = 1;
static uint8_t d808_was_active;
/* 808 + SYNTH 3 stage times in 24 MHz ticks (eng_prof_ticks), measured
 * on whichever core runs the job: the cycle counter is core 0's, so the
 * old code timed nothing on core 1 and billed core 0's wait to the 808
 * (SYNTH 3 read 0% with two cores). Ticks are wall time on both cores. */
volatile uint32_t eng_prof_ticks[2];          /* [0] 808, [1] SYNTH 3 */
static void core2_job(uint32_t arg)
{
    uint32_t n = arg & 0xFFu ? arg & 0xFFu : 256u, i, pt = plat_ticks24();
    (void)arg;
    d808_was_active = (uint8_t)drum808_active(&d808);
    if (d808_was_active) {                                /* silent, it does nothing (and is not mixed) */
        for (i = 0; i < n; i++)
            t0[i] = t1[i] = t2[i] = tr[i] = 0.0f;
        drum808_render_st(&d808, t0, tr, t1, t2, (int)n);
    } else
        drum808_pan_settle(&d808);
    eng_prof_ticks[0] += plat_ticks24() - pt;
    pt = plat_ticks24();
    s3_silent_now = !synth3_active(&camel3);
    if (!s3_silent_now)
        synth3_render(&camel3, kbuf, (int)n);
    eng_prof_ticks[1] += plat_ticks24() - pt;
}

/* Fused mixer (0.2.26): one pass per part instead of five (dry L, dry R,
 * rev, dly, meter each re-read the part buffer). The glide evolution and
 * the order of adds into each destination are exactly add_glide's, so a
 * settled or gliding mix is sample-identical; the meter reads every
 * second sample (a UI peak, not audio). mix_targets() first. */
__attribute__((noinline)) static void mix_mono_to(int p, const float *src, uint32_t n,
                                                float *dl, float *dr, float *rv, float *dy)
{
    glide_t *gl = mix_glide[p];
    float cl = gl[GL_L].cur, tl = gl[GL_L].tgt;
    float cr = gl[GL_R].cur, tr_ = gl[GL_R].tgt;
    float cv = gl[GL_REV].cur, tv = gl[GL_REV].tgt;
    float cd = gl[GL_DLY].cur, td = gl[GL_DLY].tgt;
    float pk = part_peak[p], g = mix_level[p];
    uint32_t i;
    if (cl == tl && cr == tr_ && cv == tv && cd == td) {
        for (i = 0; i < n; i++) {
            float x = src[i];
            if (cl != 0.0f) dl[i] += x * cl;
            if (cr != 0.0f) dr[i] += x * cr;
            if (cv != 0.0f) rv[i] += x * cv;
            if (cd != 0.0f) dy[i] += x * cd;
            if (!(i & 1u)) {
                float a = fm_fabsf(x) * g;
                if (a > pk) pk = a;
            }
        }
    } else {
        for (i = 0; i < n; i++) {
            float x = src[i];
            if (cl != tl) cl += (tl - cl) * GLIDE_A;
            if (cr != tr_) cr += (tr_ - cr) * GLIDE_A;
            if (cv != tv) cv += (tv - cv) * GLIDE_A;
            if (cd != td) cd += (td - cd) * GLIDE_A;
            dl[i] += x * cl;
            dr[i] += x * cr;
            rv[i] += x * cv;
            dy[i] += x * cd;
            if (!(i & 1u)) {
                float a = fm_fabsf(x) * g;
                if (a > pk) pk = a;
            }
        }
        if (fm_fabsf(tl - cl) < 1e-5f) cl = tl;
        if (fm_fabsf(tr_ - cr) < 1e-5f) cr = tr_;
        if (fm_fabsf(tv - cv) < 1e-5f) cv = tv;
        if (fm_fabsf(td - cd) < 1e-5f) cd = td;
        gl[GL_L].cur = cl; gl[GL_R].cur = cr;
        gl[GL_REV].cur = cv; gl[GL_DLY].cur = cd;
    }
    part_peak[p] = pk;
}
static void mix_mono(int p, const float *src, uint32_t n)
{
    mix_mono_to(p, src, n, dry_l, dry_r, rev, dly);
}
/* the 808's fused mix: dry L/R, the voices' own sends, the mono kit
 * sends and the meter in one pass (was seven passes over the buffers) */
__attribute__((noinline)) static void mix_808(uint32_t n)
{
    const int p = PART_808;
    glide_t *gl = mix_glide[p];
    float c[GL_N], t[GL_N], pk = part_peak[p], g = mix_level[p];
    int k, settled = 1;
    uint32_t i;
    for (k = 0; k < GL_N; k++) {
        c[k] = gl[k].cur;
        t[k] = gl[k].tgt;
        if (c[k] != t[k])
            settled = 0;
    }
    for (i = 0; i < n; i++) {
        float l = t0[i], r = tr[i], mono = (l + r) * 0.5f;
        if (!settled)
            for (k = 0; k < GL_N; k++)
                if (c[k] != t[k])
                    c[k] += (t[k] - c[k]) * GLIDE_A;
        dry_l[i] += l * c[GL_L];
        dry_r[i] += r * c[GL_R];
        rev[i] += t1[i] * c[GL_VREV];
        dly[i] += t2[i] * c[GL_VDLY];
        rev[i] += mono * c[GL_REV];
        dly[i] += mono * c[GL_DLY];
        if (!(i & 1u)) {
            float a = fm_fabsf(mono) * g;
            if (a > pk) pk = a;
        }
    }
    if (!settled)
        for (k = 0; k < GL_N; k++) {
            if (fm_fabsf(t[k] - c[k]) < 1e-5f)
                c[k] = t[k];
            gl[k].cur = c[k];
        }
    part_peak[p] = pk;
}


/* ---- GREEK9 literal two-deck mixer (Jiannis 2026-12-25: two separate
 * tracks mixed on a mixer, since yesterday). Only on a two-deck
 * techno-rebetiko pattern; every other genre takes the exact live path.
 * Techno deck (808, 303, Synth 1, Synth 3, one-shots): dry/sends into
 * dry_l/dry_r/rev/dly and through fxbus exactly as live -- its glue
 * detector now reads techno only. Greek deck (Synth 2 bouzouki +
 * kompania): own dry/sends (t0/tr/t1/t2, the 808 scratch, free by then)
 * and its own FX return below, fixed level. The decks meet only at the
 * master sum, whose compressor detector is keyed by the techno deck
 * (master_process_st_keyed); the limiter on the sum is safety only.
 * Sync is tempo/section/phase only, as before; generation decks and
 * hybrid/kompania interaction are untouched.
 * The Greek return's ring is carved from the tail of the shared delay
 * line: techno keeps the first 61,440 samples (1.39 s; its dotted-8th
 * and ping-pong taps read the same history, sample for sample), Greek
 * gets the next 18,568 (421 ms). No new RAM/pool: state is 12 bytes. */
#define G9_TECH_DLEN 61440
#define G9_GLEN ((int)(DLY_LEN - PERF16_CAP - G9_TECH_DLEN))
static int g9_w;
static float g9_lp, g9_hp;
static uint8_t g9_on;
static int two_deck_now(void)
{
    return pattern_is_reb_two_deck(&seq.pat[seq.ppat[TRK_CLOCK]]);
}
/* enter/leave two-deck: partition or restore the delay line, clearing the
 * Greek segment both ways so no Greek echo leaks into a later genre's
 * techno delay (or the reverse). Once per transition, never per block. */
static void g9_set_deck(int td)
{
    int i;
    if (td == g9_on)
        return;
    for (i = 0; i < G9_GLEN; i++)
        dly_buf[G9_TECH_DLEN + i] = 0;
    g9_w = 0;
    g9_lp = g9_hp = 0.0f;
    fx.dlen = td ? G9_TECH_DLEN : DLY_LEN - PERF16_CAP;
    if (fx.w >= fx.dlen)
        fx.w %= fx.dlen;
    if (fx.dl_clear_pos >= fx.dlen)
        fx.dl_clear_pos = -1;
    g9_on = (uint8_t)td;
}
/* Greek FX return in place on gl/gr: dotted-8th tape-style echo (the same
 * division/feedback/level pots the bouzouki was seated with) plus a small
 * feedback-tap reverb, both from the Greek ring only. Fixed deck level:
 * fx.volume, the same gain fxbus applies to the techno deck. */
static void greek_fx(float *gl, float *gr, const float *grev, const float *gdly, uint32_t n)
{
    int16_t *buf = dly_buf + G9_TECH_DLEN;
    int off = (int)(fx.dl_time_ms * 44.1f);
    float fb = fx.dl_fdbk * (1.15f / 0.85f);
    float tc = (0.06f + fx.dl_tone * 0.6f) * 0.85f;
    float vol = fx.volume, dlvl = fx.dl_level, rvl = fx.rv_level * 0.30f;
    uint32_t i;
    if (off < 2000) off = 2000;
    if (off > G9_GLEN - 512) off = G9_GLEN - 512;
    for (i = 0; i < n; i++) {
        int w = g9_w;
        float y = (float)buf[(w - off + G9_GLEN) % G9_GLEN] * (1.0f / 2048.0f);
        float y2 = 2 * off < G9_GLEN
                 ? (float)buf[(w - 2 * off + G9_GLEN) % G9_GLEN] * (1.0f / 2048.0f) : y;
        float rl = ((float)buf[(w - 2711 + G9_GLEN) % G9_GLEN] +
                    (float)buf[(w - 6151 + G9_GLEN) % G9_GLEN]) * (0.5f / 2048.0f);
        float rr = ((float)buf[(w - 4093 + G9_GLEN) % G9_GLEN] +
                    (float)buf[(w - 9239 + G9_GLEN) % G9_GLEN]) * (0.5f / 2048.0f);
        float in = fx.dl_freeze ? 0.0f : gdly[i] + grev[i] * 0.6f;
        int32_t k;
        g9_hp += (in - g9_hp) * 0.02f;              /* ~140 Hz send HPF */
        in -= g9_hp;
        g9_lp += (y * fb - g9_lp) * tc;             /* darkening feedback */
        if (fm_fabsf(g9_lp) < 1e-20f) g9_lp = 0.0f;
        k = (int32_t)((in + g9_lp + (rl + rr) * 0.18f) * 2048.0f);
        if (k > 32767) k = 32767;
        if (k < -32767) k = -32767;
        buf[w] = (int16_t)k;
        g9_w = w + 1 >= G9_GLEN ? 0 : w + 1;
        gl[i] = (gl[i] + y * dlvl + rl * rvl) * vol;
        gr[i] = (gr[i] + y2 * dlvl + rr * rvl) * vol;
    }
}

/* one stretch: the 303 / Synth parts render here while the second core renders the 808 and Synth 3. */
static void render_sub(float *out_l, float *out_r, uint32_t n)
{
    float *bb[NBASS] = {out_l, out_r};
    int idle[NBASS], b;
    uint32_t arg = n & 0xFFu, i, pt;
    if (prev_frames > 0 && (prev_frames -= (int)n) <= 0) {
        if (prev_part == 2) s_synth2_note_off(57);
        else synth3_note_off(&camel3, 60);
    }
    int td = two_deck_now();
    int on2;
    g9_set_deck(td);
    on2 = plat_cpu2_run(core2_job, arg | 0x100u);
    for (i = 0; i < n; i++)
        dry_l[i] = dry_r[i] = rev[i] = dly[i] = 0.0f;
    for (b = 0; b < NBASS; b++) {
        PROF_T(pb);
        if (b == 1) {
            /* silent Synth 1: no render, no mix (0.2.26; was rendered
             * and mixed as zeros every block) */
            idle[b] = !synthfm_active(&camel_fm);
            if (!idle[b])
                synthfm_render(&camel_fm, bb[b], (int)n);
        } else {
            idle[b] = b303[b].idle;                       /* idle: the render writes zeros */
            bass303_render(&b303[b], bb[b], (int)n);
        }
        PROF_ADD(PR_303A + b, pb);
    }
    {
        PROF_T(ps2);
        int lead_active = camel2_engine == 2 ? pluck_active(&camel2_pluck)
                        : camel2_engine ? synthfm_active(&camel2_fm)
                        : synthva_active(&camel2_va);
        s2_idle = !lead_active && !kompania_active(&komp);
        if (!s2_idle) {
            if (lead_active) {
                if (camel2_engine == 2) pluck_render(&camel2_pluck, synth2_buf, (int)n);
                else if (camel2_engine) synthfm_render(&camel2_fm, synth2_buf, (int)n);
                else synthva_render(&camel2_va, synth2_buf, (int)n);
            } else
                for (i = 0; i < n; i++)
                    synth2_buf[i] = 0.0f;   /* kompania alone into the part */
        }
        if (kompania_active(&komp)) {
            if (!seq.playing && komp_preview <= 0)
                kompania_all_off(&komp);    /* stopped: the palm comes down */
            if (komp_preview > 0)
                komp_preview -= (int)n;
            kompania_render_add(&komp, synth2_buf, (int)n);
        }
        PROF_ADD(PR_SYNTH2, ps2);
    }
    pt = plat_cycles();
#if X0X_DEBUG
    eng_dbg_nsub++;
    {
        uint32_t w0 = plat_ticks24();
        int failed = on2 && plat_cpu2_wait();
        eng_dbg_wait += plat_ticks24() - w0;
        if (failed)
            on2 = 0;
    }
    if (!on2)
#else
    if (!on2 || plat_cpu2_wait())
#endif
        core2_job(arg);                                   /* one core (or the second failed): here */
    (void)pt;   /* the wait is not a stage: 808/SYNTH 3 time themselves in ticks */
    {
        PROF_T(pmix);
    if (d808_was_active) {
        dj_filter(PART_808, 0, t0, n);
        dj_filter(PART_808, 1, tr, n);
        dj_filter(PART_808, 2, t1, n);
        dj_filter(PART_808, 3, t2, n);
        mix_targets(PART_808, mix_level[PART_808]);
        mix_808(n);
    }
    for (b = 0; b < NBASS; b++) {
        int p = PART_303A + b;
        if (idle[b])
            continue;
        dj_filter(p, 0, bb[b], n);
        mix_targets(p, mix_level[p]);
        mix_mono(p, bb[b], n);
    }
    if (!s2_idle && !td) {
        const int p = PART_SYNTH2;
        dj_filter(p, 0, synth2_buf, n);
        mix_targets(p, mix_level[p]);
        mix_mono(p, synth2_buf, n);
    }
    if (!s3_silent_now) {
        dj_filter(PART_SYNTH3, 0, kbuf, n);
        mix_targets(PART_SYNTH3, mix_level[PART_SYNTH3]);
        mix_mono(PART_SYNTH3, kbuf, n);
    }
        PROF_ADD(PR_MIX, pmix);
    }
    if (oneshot_active(&oneshot)) {
        /* a held loop / REC LOOP follows a root/scale change (new AUTO
         * track, song bar) at its next hit, not at the next key press */
        oneshot_set_key(&oneshot, os_root, os_scale);
        /* the one-shots sit on top of the mix, into the same sends; the
         * level knob's 100 is a performance level, not unity over the band */
        float g = os_level * 0.0090f;   /* DRAFT QUALITY: LEVEL 100 = 0.90, seated IN the band (was 1.20 over it; Jiannis: one-shots jumped out louder than the track). Patch levels normalized to one RMS/peak family in oneshot.c. LEVEL 0 is silent */
        uint32_t i2;
        for (i2 = 0; i2 < n; i2++)
            t0[i2] = tr[i2] = 0.0f;          /* the 808's scratch, free by now */
        oneshot_render_add(&oneshot, t0, tr, rev, dly,
                           g * (float)os_rev / 127.0f, g * (float)os_dly / 127.0f, (int)n);
        for (i2 = 0; i2 < n; i2++) {
            dry_l[i2] += t0[i2] * g;
            dry_r[i2] += tr[i2] * g;
        }
    }
    if (td) {
        /* Greek deck: own dry/sends in the 808 scratch (free now), own
         * return, fixed level. Runs even when Synth 2 is idle so the
         * echo/reverb tail decays on its own deck. */
        for (i = 0; i < n; i++)
            t0[i] = tr[i] = t1[i] = t2[i] = 0.0f;
        if (!s2_idle) {
            dj_filter(PART_SYNTH2, 0, synth2_buf, n);
            mix_targets(PART_SYNTH2, mix_level[PART_SYNTH2]);
            mix_mono_to(PART_SYNTH2, synth2_buf, n, t0, tr, t1, t2);
        }
        greek_fx(t0, tr, t1, t2, n);
    }
    {
        PROF_T(pf);
        fxbus_process_st(&fx, dry_l, dry_r, rev, dly, out_l, out_r, (int)n);
        PROF_ADD(PR_FX, pf);
    }
}

void engine_render(int32_t *out_lr, uint32_t n)
{
    static float out_l[256], out_r[256];
    uint32_t done = 0, i;
    float vol = usb_full ? 1.0f : (float)plat_master() / 4096.0f;   /* (FULL: engine_volume) */
    int p;
    if (n > 256u)
        n = 256u;
    eng_prof_frames += n;
    cc_lanes_sent = 0;
    if ((mot_was_on && !mot_on) || mot_release_req) {   /* motion off, or its lanes replaced: knobs back */
        mot_release_req = 0;
        motion_release(&mot);
    }
    mot_was_on = mot_on;
    guard_apply();
    if (seq.playing && !osl_was_playing)
        osl_realign = 1;              /* PLAY: the loop starts from its top */
    if (!seq.playing && osl_was_playing) {
        if (osl_mode == 2)
            osl_finish_recording();   /* STOP ends the take, keeps it */
        osl_release_all_held();       /* STOP: every one-shot hold lets go */
        fxbus_clear_delay_tail(&fx);  /* stop: no old echo repeats */
    }
    osl_was_playing = seq.playing;
    {
        PROF_T(pt);
        drain();
        if (mot_on)
            motion_tick(&mot, n);
        fxbus_set_bpm(&fx, seq_tempo_steady(&seq));   /* (an external clock's, held steady: #51) */
        seq_advance(&seq, 0, &SINK);
        PROF_ADD(PR_SEQ, pt);
    }
    while (done < n) {
        uint32_t k = seq_until_event(&seq, n - done);
        render_sub(out_l + done, out_r + done, k);
        if (g9_on) {
            /* two decks meet at the mixer master: sum into the (free)
             * dry buffers, compressor keyed by the techno deck alone */
            uint32_t j;
            PROF_T(pt2);
            for (j = 0; j < k; j++) {
                dry_l[j] = out_l[done + j] + t0[j];
                dry_r[j] = out_r[done + j] + tr[j];
            }
            master_process_st_keyed(&mst, out_l + done, out_r + done,
                                    dry_l, dry_r, (int)k, vol);
            for (j = 0; j < k; j++) {
                out_l[done + j] = dry_l[j];
                out_r[done + j] = dry_r[j];
            }
            PROF_ADD(PR_MST, pt2);
        }
        {
            PROF_T(pt);
            seq_advance(&seq, k, &SINK);
            PROF_ADD(PR_SEQ, pt);
        }
        done += k;
    }
    if (mot_playing && !seq.playing)                     /* stopped: every knob back to its own value */
        motion_release(&mot);
    mot_playing = seq.playing;
    {
        PROF_T(pt);
        if (!g9_on)
            master_process_st(&mst, out_l, out_r, (int)n, vol);
        perf16_process(out_l, out_r, n, vol);  /* the 16 effects: capture always, alter only while held */
        PROF_ADD(PR_MST, pt);
    }
    for (i = 0; i < n; i++) {
        float l = out_l[i], r = out_r[i];            /* (out_scale: NORMAL 2^22, Felucca's; LOUD 2^23) */
        l = l > out_lim ? out_lim : l < -out_lim ? -out_lim : l;
        r = r > out_lim ? out_lim : r < -out_lim ? -out_lim : r;
        out_lr[2u * i] = (int32_t)(l * out_scale);
        out_lr[2u * i + 1u] = (int32_t)(r * out_scale);
        if (i & 1u)
            eng_scope[eng_scope_w++ & (SCOPE_N - 1u)] = (int16_t)((out_l[i] + out_r[i]) * 16383.5f);
    }
    for (p = 0; p < NPARTS; p++) {                      /* meters: peak hold, ~300 ms decay at the UI */
        uint32_t q = (uint32_t)(fm_minf(part_peak[p], 1.0f) * 32767.0f);
        if (q > eng_peak[p])
            eng_peak[p] = (uint16_t)q;
        part_peak[p] = 0.0f;
    }
}

float engine_gr_db(void) { return mst.gr_view; }
void engine_master_format(int i, char *buf) { master_format(&mst, i, buf); }

void engine_init(pattern_t *patterns, song_t *song, lane_t *lanes, const sound_t *base)
{
    int p;
#ifdef X0X_HOST
    host_synth2_note_on_calls = 0;
    host_synth2_note_on_pass = 0;
    host_synth2_voice_peak = 0;
#endif
    for (p = 0; p < NPARTS * NDRUM; p++)
        prob[p / NDRUM][p % NDRUM] = 100;             /* every step plays, until a lane says */
    drum808_init(&d808);
    bass303_init(&b303[0]);
    synthfm_init(&camel_fm);
    synthfm_load_bass_preset(&camel_fm, 10);
    synthva_init(&camel2_va);
    synthva_load_preset(&camel2_va, 1);
    synthfm_init(&camel2_fm);
    synthfm_load_preset(&camel2_fm, 1);
    pluck_init(&camel2_pluck);
    kompania_init(&komp);
    oneshot_init(&oneshot);
    os_level = 100; os_root = 50; os_rev = 24; os_dly = 18;
    osl_mode = 0; osl_n = 0; osl_len = 0; osl_bars_cfg = 2; osl_play = 1;
    osl_full = 0; osl_rec_held = osl_play_held = osl_live_held = 0;
    osl_abs = osl_origin = osl_rec_end = 0; osl_realign = 0; osl_was_playing = 0;
    osl_st_pos = 0;
    osl_publish();
    pf_cfg[0] = 127; pf_cfg[1] = 64; pf_cfg[2] = 100; pf_cfg[3] = 100;
    camel2_engine = 0;
    camel2_preset = 1;
    camel_synth_preset = 0;
    synth3_init(&camel3);
    fxbus_init(&fx, dly_buf, DLY_LEN - PERF16_CAP);  /* the tail is the effects' capture ring */
    master_init(&mst);
    seq_init(&seq, patterns);
    seq.song = song;
    motion_init(&mot, lanes);
    mot.base = mot_base;
    mot.apply = mot_apply;
    mot_base_snd = base;
    for (p = 0; p < NPARTS; p++) {
        mix_level[p] = 1.0f;
        mix_rev[p] = mix_dly[p] = 0.0f;
    }
}
