/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X audio engine: the five parts (808, 303 A, Synth 1, Synth 2, Synth 3), the mixer, the send FX and the master, driven by
 * the sequencer. engine_render() runs in the audio ISR; everything else is called
 * from the main loop and reaches the ISR only through the command queue, so the
 * engines' state is only ever touched by one context.
 *
 * Parameters are addressed as (target, voice, index) -> pot value, the same triple
 * the UI pages, the project file and the command queue use:
 *   T_808           voice = track 0..10 or kit (= 11)
 *   T_303           voice = 0 / 1 / 2 (303 A / bass Synth 1 / VA-FM Synth 2)
 *   T_S3            voice 0: Synth 3 (preset, CUTOFF/RESO/ENV/MOD, level) --
 *                   BREAK's old target slot, so the sound layout does not move
 *   T_FX            fxbus.h params (reverb, delay, master drive / comp), 16 a voice: param k is voice
 *                   k / 16, index k % 16 (voice 0: the first 16; voice 1: TAPE, and those added since)
 *   T_MIX           voice = part 0..5: Level, Rev send, Dly send (drums: on top of the per-voice sends)
 *   T_MST           voice 0: master filter + limiter
 */
#pragma once
#include <stdint.h>
#include "../dsp/x0x_param.h"
#include "../seq/sequencer.h"
#include "../seq/motion.h"

enum { T_808, T_303, T_S3, T_FX, T_MIX, T_MST, NTARGETS };
#define T_PROB NTARGETS                /* a lane's pseudo-target: a step's chance, 5..100 % (not in sound_t);
                                        * voice = part << 4 | drum track (0 on the 303s and the break) */
enum { PART_808, PART_303A, PART_SYNTH, PART_SYNTH2, PART_SYNTH3, NPARTS };
/* Compatibility alias: the former second 303 slot is now the dedicated Synth 1 bass part. */
#define PART_303B PART_SYNTH
/* T_MIX, per part: level, reverb send, delay send, pan (64 = centre),
 * DJ filter (64 = off, below lowpass, above highpass; the HOME MIXER knob) */
enum { MX_LEVEL, MX_REV, MX_DLY, MX_PAN, MX_FILTER, MX_NPARAMS };
#define NVOICES_MAX 12                 /* a drum machine: 11 tracks + the kit */
#define NPARAMS_MAX 16                 /* params per (target, voice) */
#define FX_VOICE(k) ((k) / NPARAMS_MAX)   /* T_FX's voice and index of fxbus.h's parameter k */
#define FX_INDEX(k) ((k) % NPARAMS_MAX)

/* the sound of a project: every pot of every engine, mirrored here by the main loop */
typedef struct {
    uint8_t v[NTARGETS][NVOICES_MAX][NPARAMS_MAX];
} sound_t;

extern seq_t seq;                      /* the sequencer (its pattern pointer is the project's) */
#ifdef X0X_HOST
uint8_t engine_host_synth1_param(int i);   /* host-test inspection only */
uint8_t engine_host_synth2_pluck_param(int i);   /* host-test inspection only */
int engine_host_voice_gate(int b);   /* host-test only: a voice of melodic lane b is gated on */
int engine_host_komp_instrument(void);   /* host-test only: the kompania instrument the engine plays */
/* host-test only: feed a sine through perf16_process with `held` effects
 * and count output zero crossings in the second half; *peak gets the peak */
int engine_host_perf16_sine(float freq, unsigned held, float vol, float *peak);
/* host-test only: like the sine above, but captures the settled tail
 * (the last `max` frames of a `seconds`-long run) into out_l/out_r;
 * returns frames captured. For frequency-response measurement. */
int engine_host_perf16_capture(float freq, unsigned held, float vol, float seconds,
                               float *out_l, float *out_r, int max);
/* host-test only: the guard's PERF16 stack budget at a level (0..3) */
unsigned engine_host_guard_held(unsigned held, int level);
/* host-test only: the guard table row at a level (0..3): one-shot /
 * SYNTH 3 / kompania voice caps, 303-lite on/off, PERF16 cost budget,
 * and the ungated-tail envelope floor shed at that level */
void engine_host_guard_caps(int level, int *os_cap, int *s3_cap,
                            int *komp_cap, int *lite303, int *perf_budget,
                            float *tail_env);
/* host-test only: predictive pre-arm policy (draft6 part C): the
 * effective low-priority shedding level near an arrangement barline */
int engine_host_guard_prearm(int level, int near_barline, int derivation);
#endif
/* render stages (the PERF screen): 808, 303 A, Synth 1, Synth 2, Synth 3, FX, MASTER, SEQ */
enum { PR_808, PR_303A, PR_303B, PR_SYNTH2, PR_SYNTH3, PR_FX, PR_MST, PR_SEQ, PR_MIX, ENG_PROF_N };
extern volatile uint32_t eng_prof[ENG_PROF_N], eng_prof_frames;
extern volatile uint32_t eng_prof_ticks[2];   /* 808, SYNTH 3 in 24 MHz ticks (core 1's work) */
void engine_motion_enable(int on);                          /* off: lanes do not play (the PERF test) */
void engine_motion_reset(void);                             /* lanes replaced (undo): knobs to their own values */
/* overload guard (engine.c): the platform reports each block's load after rendering it */
void engine_load(uint32_t pct, uint32_t frames);           /* ISR, after engine_render */
void engine_guard_enable(int on);                           /* off: full quality always (the PERF test) */
int engine_guard_active(void);   /* L2+ (the audible step) */
int engine_guard_level(void);    /* 0..3 graded guard (0.2.26) */
float engine_fx_dl_wb(void);                                /* ping-pong: an echo's share on the other side */
int engine_fx_dl_ping(void);                                /* ping-pong on (PING WIDTH above 0) */
extern volatile uint32_t eng_guard_count;                   /* times it engaged (PERF screen) */
extern volatile uint8_t eng_step[NTRACKS];   /* playheads for the UI */
extern volatile uint16_t eng_peak[NPARTS];   /* part meters, Q15, decaying (UI) */
extern volatile uint8_t eng_hit[NKIT][NDRUM]; /* each drum track's last hit, 255 = full velocity (the UI lets it fall) */
#define SCOPE_N 256u
extern int16_t eng_scope[SCOPE_N];     /* the last output samples, for the screen */
extern volatile uint32_t eng_scope_w;

void engine_init(pattern_t *patterns, song_t *song, lane_t *lanes, const sound_t *base);
void engine_render(int32_t *out_lr, uint32_t n);   /* ISR: n stereo frames, 24-bit in int32 */

/* parameter descriptors (UI) */
int engine_nvoices(int target);
int engine_nparams(int target, int voice);
const x0x_param_t *engine_param(int target, int voice, int i);
const x0x_param_t *engine_param_synth2(int eng, int i);  /* by explicit Synth 2 engine (restore) */
const char *engine_voice_name(int target, int voice);

/* main loop -> ISR */
void engine_set(int target, int voice, int i, int value);   /* queued; the sound_t mirror is the caller's */
void engine_out_loud(int on);          /* 1: the output at the codec's full scale (6 dB hotter than Felucca's) */
void engine_usb_full(int on);          /* 1: engine_render at full level, engine_volume the MASTER knob after */
void engine_volume(int32_t *out_lr, uint32_t n);   /* ISR, after engine_render (and the USB tap) */
void engine_apply_sound(const sound_t *s);                  /* queue every value (load, init) */
void engine_sound_defaults(sound_t *s);                     /* each engine's power-on values */
void engine_sound_centre_drum_pans(sound_t *s);             /* every drum voice's PAN (its last pot) to centre */
void engine_drum(int kit, int voice, float vel);            /* play now (keys) */
void engine_kompania_preview(void);
void engine_preview_note(int part);   /* v20: SYNTH 2/3 preset+filter knob feedback */
/* one-shots (dsp/oneshot.h): white keys on HOME's ONESHOT page, MIX and FX;
 * quantized to the next 16th while playing, at once while stopped. The
 * config is runtime only (not saved): level/rev/dly 0..127, root a MIDI
 * note, scale OS_SCALE_* (the song's scale, 0.2.44 root/scale follow) */
void engine_oneshot_key(int sound, int down);
void engine_oneshot_throw(int kind, int sound);
void engine_oneshot_cfg(int level, int root_midi, int scale, int rev, int dly);
uint32_t engine_oneshot_triggers(void);   /* hits fired (host tests) */
int engine_oneshot_active(void);
/* the one-shot REC LOOP (0.2.21): throws/taps/holds recorded into a
 * 1-4 bar loop on the sequencer's grid, played back with it. Session
 * only (pool events, never saved). action: 0 clear, 1 arm (recording
 * starts at the next barline; REC again overdubs), 2 cancel, 3 BARS
 * (value 1-4), 4 PLAY on/off (value; off = muted, in time). */
void engine_oneshot_loop(int action, int value);
enum { OSL_EMPTY, OSL_ARMED, OSL_RECORDING, OSL_PLAYING, OSL_MUTED };
int engine_oneshot_loop_state(void);      /* OSL_* */
int engine_oneshot_loop_count(void);      /* events stored */
int engine_oneshot_loop_bars(void);       /* the BARS knob, 1-4 */
int engine_oneshot_loop_pos(void);        /* loop step playing, 0.. */
int engine_oneshot_loop_full(void);       /* the event list filled up */
int engine_oneshot_held(void);            /* held masks: loop bits 0-15, live bits 16-31 */
void engine_perf_freeze(int on);                             /* FREEZE: cut the delay input (UI) */
void engine_perf_cfg(int wet, int tone, int depth, int space); /* the PERFX page's knobs (runtime) */                         /* one chop now (KOMPANIA knob feedback) */
void engine_bass_on(int part, int note, int accent, int slide);
void engine_bass_off(int part);
/* motion (seq/motion.h): lanes play into the engine, never into the sound_t mirror */
int engine_motion_part(int target, int voice);              /* the part a parameter's lane follows */
int engine_motion_value(int lane);                          /* what the lane plays now, -1 none */
void engine_motion_rec(int lane);                           /* record a pass from the next step */
void engine_motion_hold(int lane);                          /* the knob wins for a pass */
float engine_gr_db(void);                                   /* master compressor gain reduction (UI meter) */
void engine_master_format(int i, char *buf);                /* a master pot in its unit */
/* MIDI CC (the fixed map: docs/MANUAL.md section 16). A role is a part (PART_*), its CCs on its own channel,
 * or CC_ROLE_MIX: the mixer, the FX and the master, on MIX MIDI CH */
enum { CC_OUT_OFF, CC_OUT_KNOBS, CC_OUT_ALL };
#define CC_ROLE_MIX NPARTS
void engine_cc_config(int mode, int mix_ch);               /* CC OUT; MIX MIDI CH 0-15, SEQ_CH_OFF = none */
int engine_cc_chan(int role);                               /* the role's channel 0-15, SEQ_CH_OFF = none */
int engine_cc_param(int role, int cc, int *t, int *v, int *i);   /* what the CC sets: 1, its pot; 0 nothing */
int engine_cc_of(int t, int v, int i, int *role);           /* the CC a pot sends (never an alias), -1 none */
int engine_cc_send(int t, int v, int i, int val);           /* main loop: the pot's CC out (CC OUT on, room
                                                             * left for the notes): packets sent */
int engine_cc_take(uint32_t *pkt);                          /* main loop: a CC that came in (USB-MIDI), 0 none */
int engine_cc_echo(uint32_t pkt);                           /* 1: a CC the lanes just sent (ALL), come back */
