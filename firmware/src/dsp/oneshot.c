/* SPDX-License-Identifier: GPL-3.0-only */
/* One-shot performance loops: see oneshot.h. Layered subtractive core
 * (0.2.29): main waveform + aux layer in its own waveform + sine sub /
 * noise breath through a 2-pole SVF with a cutoff envelope, optional
 * soft-clip drive, tempo-aware gates in sequencer steps, hard gate
 * ends, choke groups (bass, top). FM only as a short attack transient
 * (index <= 0.9, tau 20-50 ms) on FMPLUCK, dark and lowpassed.
 * Patterns are in bar coordinates and rotate to the bar on a press.
 * Short-gesture rules inspired by RhinoTiger's one-shots (GPL-3.0);
 * code and voicings are our own. */
#include "oneshot.h"
#include "fastmath.h"

#define OS_SR 44100.0f
#define OS_INV_SR (1.0f / 44100.0f)

enum { W_SAW, W_PULSE, W_SQUARE, W_SUB, W_NOISE, W_MEMB, W_FM };
enum { F_LP, F_BP, F_HP };
enum { CLS_BASS, CLS_CHORD, CLS_ARP, CLS_MELODIC, CLS_PERC };
enum { CH_NONE, CH_BASS, CH_TOP };

typedef struct {
    int8_t semi;            /* register over the root, semitones */
    uint8_t wave, cls, choke, fmode;
    uint16_t gate12;        /* gate length, twelfths of a 16th step */
    uint16_t atk12;         /* attack, twelfths of a step (0 = ~1 ms) */
    uint8_t sustain;        /* sustain level % (0 = percussive) */
    uint8_t tau_pct;        /* envelope tau, % of the gate */
    float fc0, fc1;         /* filter cutoff start / end, Hz */
    float damp;             /* SVF damping: 1.4 plain, 0.55 resonant */
    float drive;            /* soft-clip drive (1 = clean) */
    float width;            /* pulse width */
    float noise, nlp, nhp;  /* noise layer mix / lowpass coeff / hp share */
    int8_t aux_semi;        /* chord tone semitones (127 = none) */
    uint8_t aux_wave;       /* the aux layer's own waveform (layered) */
    int8_t aux_detune;      /* aux detune, cents (unison thickening) */
    float aux_level, sub_level;
    int8_t glide_from;      /* pitch start, semitones over target */
    uint16_t glide_ms;
    float fm_ratio, fm_idx; /* FM transient (idx <= 0.9) */
    uint16_t fm_tau_ms;     /* 20..50 */
    float pan, level;
    float lfo_hz, lfo_depth;/* vibrato (SPRSHOOK / ANSWER) */
    float evo_filter, evo_pan; /* hold-evolution amounts 0..1 */
    uint8_t burst;          /* clap-style retriggered attack */
} os_patch_t;

static const char *const OS_NAMES[OS_NSOUNDS] = {
    "BASSWALK", "DARKARP", "SPRSHOOK", "FMPLUCK", "DRIVMONO", "GATECHD", "ANSWER", "KICKFILL",
    "PERCHATS", "RUMBLE", "ROLLING", "ACIDSOFT", "ACID", "PULSE", "ACIDRUN", "SUBDRIVE"
};
static const char *const OS_THROW_NAMES[OS_NTHROW_ALL] = {
    "TRIPLET", "CLIMB", "FALL", "RISER", "DOWN", "LONG", "PUSH", "STUTTER",
    "BOUNCE", "WAVE", "ROLL"
};
const char *oneshot_name(int i) { return OS_NAMES[i & 15]; }
const char *oneshot_throw_name(int i)
{
    i %= OS_NTHROW_ALL;
    return OS_THROW_NAMES[i < 0 ? i + OS_NTHROW_ALL : i];
}

/* The sixteen loops: the user's own sixteen picks (2026-12-23),
 * in the order he sent them, each implemented by its type/name from
 * the candidate file he chose -- walking bass, dark minor arp,
 * sparse hook, dark FM pluck, driven mono line, gated chord, melody
 * answer, kick fill, perc hats, rumble kick, rolling bass, soft
 * acid bass, ACID and PULSE exact from live, acid run, sub drive.
 * No shuffled old patches: every patch below is its own voicing
 * (ACID/PULSE deliberately the live ones). Layered core as before:
 * main + aux + sub/noise through the SVF, patterns in bar
 * coordinates, root/scale follow, held loops repeat evolving.
 * Levels seated by solo render measurement (bar RMS one family). */
static const os_patch_t OS_PATCH[OS_NSOUNDS] = {
    /* 1 BASSWALK (18-BASSWALK): walking bass, syncopated steps 0/2/5/7/10/13, notes climb 0/0/3/0/7/5; saw + octave aux + sub */
    { .semi=-12, .wave=W_SAW, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=18, .atk12=0, .sustain=0, .tau_pct=50, .fc0=2600, .fc1=900,
      .damp=0.95f, .drive=1.6f, .width=0.5f, .noise=0.03f, .nlp=0.25f, .nhp=0.2f,
      .aux_semi=12, .aux_wave=W_PULSE, .aux_detune=0, .aux_level=0.22f, .sub_level=0.35f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.48f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.8f, .evo_pan=0.15f, .burst=0 },
    /* 2 DARKARP (13-ARP-MINOR-DARK): 16th arp descending 12/7/3/0 then 10/7/3/0, second half 12..15/12/10/7; dark saw, lowpass shut */
    { .semi=0, .wave=W_SAW, .cls=CLS_ARP, .choke=CH_NONE, .fmode=F_LP,
      .gate12=11, .atk12=0, .sustain=25, .tau_pct=65, .fc0=750, .fc1=400,
      .damp=1.25f, .drive=1.0f, .width=0.5f, .noise=0.0f, .nlp=0.3f, .nhp=0.3f,
      .aux_semi=-12, .aux_wave=W_SQUARE, .aux_detune=0, .aux_level=0.28f, .sub_level=0.1f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.15f, .level=0.34f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.7f, .evo_pan=0.5f, .burst=0 },
    /* 3 SPRSHOOK (15-LINE-SPARSE-HOOK): sparse long hook 0/-2/-5/-9/-5 on steps 0/3/6/10/12; square lead, glide, slow vibrato, dark */
    { .semi=12, .wave=W_SQUARE, .cls=CLS_MELODIC, .choke=CH_NONE, .fmode=F_LP,
      .gate12=20, .atk12=1, .sustain=0, .tau_pct=55, .fc0=950, .fc1=600,
      .damp=1.1f, .drive=1.0f, .width=0.5f, .noise=0.0f, .nlp=0.3f, .nhp=0.3f,
      .aux_semi=0, .aux_wave=W_SAW, .aux_detune=-6, .aux_level=0.35f, .sub_level=0.12f,
      .glide_from=-2, .glide_ms=70,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.1f, .level=0.34f,
      .lfo_hz=4.5, .lfo_depth=0.12, .evo_filter=0.5f, .evo_pan=0.4f, .burst=0 },
    /* 4 FMPLUCK: dark FM pluck, NO bell character -- harmonic ratio 2,
     * short pluck gate/envelope, lowpass shut, square sub-octave aux;
     * notes 0/3/7/3/0 steps 0/3/6/10/12 (same white key 4) */
    { .semi=0, .wave=W_FM, .cls=CLS_MELODIC, .choke=CH_NONE, .fmode=F_LP,
      .gate12=18, .atk12=0, .sustain=0, .tau_pct=38, .fc0=950, .fc1=420,
      .damp=1.1f, .drive=1.2f, .width=0.5f, .noise=0.03f, .nlp=0.25f, .nhp=0.2f,
      .aux_semi=-12, .aux_wave=W_SQUARE, .aux_detune=0, .aux_level=0.22f, .sub_level=0.18f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=2.0f, .fm_idx=0.55f, .fm_tau_ms=30, .pan=0.1f, .level=0.50f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.6f, .evo_pan=0.4f, .burst=0 },
    /* 5 DRIVMONO (17-LINE-DRIVE-MONO): mono eighth line 0/0/3/0/0/10/7/3, heavy drive, filter shut, unison saw + sub */
    { .semi=-12, .wave=W_SAW, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=16, .atk12=0, .sustain=0, .tau_pct=70, .fc0=1150, .fc1=520,
      .damp=0.9f, .drive=3.2f, .width=0.5f, .noise=0.02f, .nlp=0.2f, .nhp=0.1f,
      .aux_semi=0, .aux_wave=W_SAW, .aux_detune=5, .aux_level=0.35f, .sub_level=0.38f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.46f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.7f, .evo_pan=0.1f, .burst=0 },
    /* 6 GATECHD (27-FX-GATE-CHORD): dark minor chord gated every 16th, velocity 100/90/80/45 per beat; square + saw third + sub */
    { .semi=-12, .wave=W_SQUARE, .cls=CLS_CHORD, .choke=CH_NONE, .fmode=F_LP,
      .gate12=7, .atk12=0, .sustain=0, .tau_pct=80, .fc0=700, .fc1=380,
      .damp=1.2f, .drive=1.3f, .width=0.5f, .noise=0.01f, .nlp=0.2f, .nhp=0.1f,
      .aux_semi=3, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.55f, .sub_level=0.3f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.42f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.6f, .evo_pan=0.25f, .burst=0 },
    /* 7 ANSWER (23-MELODY-ANSWER): silence first half, answer 0/3/5/3 on steps 8/10/12/14; bright saw + pulse octave, glide */
    { .semi=7, .wave=W_SAW, .cls=CLS_MELODIC, .choke=CH_NONE, .fmode=F_LP,
      .gate12=20, .atk12=0, .sustain=15, .tau_pct=55, .fc0=3600, .fc1=1700,
      .damp=0.95f, .drive=1.1f, .width=0.5f, .noise=0.02f, .nlp=0.35f, .nhp=0.4f,
      .aux_semi=12, .aux_wave=W_PULSE, .aux_detune=0, .aux_level=0.25f, .sub_level=0.1f,
      .glide_from=-2, .glide_ms=45,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.2f, .level=0.52f,
      .lfo_hz=5.0, .lfo_depth=0.08, .evo_filter=0.6f, .evo_pan=0.4f, .burst=0 },
    /* 8 KICKFILL (25-FILL-KICK): membrane kick on quarters, extra fill hits 14/15/15.5 at bar end; pitch drop, click noise */
    { .semi=-12, .wave=W_MEMB, .cls=CLS_PERC, .choke=CH_BASS, .fmode=F_LP,
      .gate12=18, .atk12=0, .sustain=0, .tau_pct=52, .fc0=700, .fc1=200,
      .damp=1.0f, .drive=1.8f, .width=0.5f, .noise=0.14f, .nlp=0.08f, .nhp=0.0f,
      .aux_semi=0, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.16f, .sub_level=0.34f,
      .glide_from=12, .glide_ms=42,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.46f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.5f, .evo_pan=0.1f, .burst=0 },
    /* 9 PERCHATS (27-PERC-HATS): hats every 16th, open offbeat accent (step 2/6/10/14), closed ghosts between; pure highpassed noise, no pitched layer */
    { .semi=24, .wave=W_NOISE, .cls=CLS_PERC, .choke=CH_TOP, .fmode=F_HP,
      .gate12=6, .atk12=0, .sustain=0, .tau_pct=42, .fc0=6200, .fc1=5200,
      .damp=1.25f, .drive=1.0f, .width=0.5f, .noise=0.0f, .nlp=0.5f, .nhp=0.9f,
      .aux_semi=127, .aux_wave=W_PULSE, .aux_detune=0, .aux_level=0.0f, .sub_level=0.0f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.1f, .level=0.34f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.8f, .evo_pan=0.5f, .burst=0 },
    /* 10 RUMBLE (29-RUMBLE-KICK): kick + long rumble tail on quarters only; deep membrane, sine aux + heavy sub, filter shut */
    { .semi=-12, .wave=W_MEMB, .cls=CLS_PERC, .choke=CH_BASS, .fmode=F_LP,
      .gate12=44, .atk12=0, .sustain=8, .tau_pct=58, .fc0=450, .fc1=130,
      .damp=1.1f, .drive=2.0f, .width=0.5f, .noise=0.05f, .nlp=0.05f, .nhp=0.0f,
      .aux_semi=0, .aux_wave=W_SUB, .aux_detune=0, .aux_level=0.42f, .sub_level=0.55f,
      .glide_from=7, .glide_ms=75,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.3f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.5f, .evo_pan=0.05f, .burst=0 },
    /* 11 ROLLING (02-BASS-ROLLING): rolling 16th bass, three hits then a gap each beat, octave pops on 6/14; saw unison + sub */
    { .semi=-12, .wave=W_SAW, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=9, .atk12=0, .sustain=0, .tau_pct=62, .fc0=2100, .fc1=900,
      .damp=0.95f, .drive=1.7f, .width=0.5f, .noise=0.02f, .nlp=0.25f, .nhp=0.15f,
      .aux_semi=0, .aux_wave=W_SAW, .aux_detune=-7, .aux_level=0.3f, .sub_level=0.34f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.46f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.8f, .evo_pan=0.1f, .burst=0 },
    /* 12 ACIDSOFT (05-BASS-ACIDSOFT): soft acid eighth line 0/12/3/10/0/12/15/10, gentle resonance, slide into notes */
    { .semi=-12, .wave=W_SAW, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=11, .atk12=0, .sustain=0, .tau_pct=60, .fc0=3000, .fc1=1200,
      .damp=0.78f, .drive=1.35f, .width=0.5f, .noise=0.01f, .nlp=0.3f, .nhp=0.25f,
      .aux_semi=12, .aux_wave=W_SQUARE, .aux_detune=4, .aux_level=0.18f, .sub_level=0.26f,
      .glide_from=-3, .glide_ms=55,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.1f, .level=0.5f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.9f, .evo_pan=0.2f, .burst=0 },
    /* 13 ACID (03-ACID): live ACID patch exact, unchanged */
    { .semi=-5, .wave=W_SAW, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=11, .atk12=0, .sustain=0, .tau_pct=62, .fc0=3800, .fc1=800,
      .damp=0.55f, .drive=2.2f, .width=0.5f, .noise=0.02f, .nlp=0.3f, .nhp=0.3f,
      .aux_semi=12, .aux_wave=W_SQUARE, .aux_detune=8, .aux_level=0.3f, .sub_level=0.4f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.15f, .level=0.44f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=1.0f, .evo_pan=0.25f, .burst=0 },
    /* 14 PULSE (11-PULSE): live PULSE patch exact, unchanged */
    { .semi=12, .wave=W_PULSE, .cls=CLS_CHORD, .choke=CH_TOP, .fmode=F_LP,
      .gate12=11, .atk12=0, .sustain=0, .tau_pct=55, .fc0=7200, .fc1=2200,
      .damp=0.9f, .drive=1.3f, .width=0.18f, .noise=0.03f, .nlp=0.35f, .nhp=0.4f,
      .aux_semi=3, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.4f, .sub_level=0.22f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.3f, .level=0.553f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.8f, .evo_pan=0.6f, .burst=0 },
    /* 15 ACIDRUN (02-ACIDRUN): acid run syncopated 0/3/0/10/7/12 steps 0/3/6/8/11/14, brighter and harder than ACID, sliding */
    { .semi=-5, .wave=W_SAW, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=9, .atk12=0, .sustain=0, .tau_pct=58, .fc0=4300, .fc1=1150,
      .damp=0.65f, .drive=2.6f, .width=0.5f, .noise=0.03f, .nlp=0.35f, .nhp=0.35f,
      .aux_semi=12, .aux_wave=W_PULSE, .aux_detune=-6, .aux_level=0.25f, .sub_level=0.3f,
      .glide_from=-5, .glide_ms=70,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.15f, .level=0.58f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=1.0f, .evo_pan=0.3f, .burst=0 },
    /* 16 SUBDRIVE (11-SUBDRIVE): hard driven sub on quarters +14, third up at 12; sine sub + saw octave, heavy drive, dark */
    { .semi=-12, .wave=W_SUB, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=30, .atk12=0, .sustain=0, .tau_pct=52, .fc0=1300, .fc1=450,
      .damp=1.15f, .drive=2.9f, .width=0.5f, .noise=0.02f, .nlp=0.08f, .nhp=0.0f,
      .aux_semi=12, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.3f, .sub_level=0.2f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.46f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.7f, .evo_pan=0.1f, .burst=0 },
};

/* Each loop's hits in BAR coordinates: {offset in twelfths of a 16th,
 * semitones over the patch register, velocity %, gate %, pan x10}.
 * While the sequencer plays, a press is quantized to the nearest 16th
 * and the loop is rotated to the bar (oneshot_key): the first hit is
 * the pattern's next point, so PULSE/PERCHATS always land on offbeats and
 * ANSWER only answers in the bar's second half, whenever the key
 * goes down. A tap plays one full cycle from that point (wrapping
 * past the barline, still in phase); holding repeats it evolving;
 * throws fire single hits. No pad starts at the press now. */
#define OS_PAT_MAX 16
typedef struct { int16_t off12; int8_t semi, vel, gate_pct, pan10; } os_pat_hit_t;
#define H(step, semi, vel, gate, pan) { (step) * 12, semi, vel, gate, pan }
static const os_pat_hit_t OS_PATTERN[OS_NSOUNDS][OS_PAT_MAX] = {
    { H(0,0,100,100,0), H(2,0,86,90,0), H(5,3,94,100,0), H(7,0,88,92,0),
      H(10,7,96,100,0), H(13,5,90,95,0) },                                        /* BASSWALK */
    { H(0,12,94,100,-2), H(1,7,76,90,-1), H(2,3,86,95,0), H(3,0,78,90,1),
      H(4,10,92,100,2), H(5,7,76,90,1), H(6,3,86,95,0), H(7,0,78,90,-1),
      H(8,12,94,100,-2), H(9,7,76,90,-1), H(10,3,86,95,0), H(11,0,78,90,1),
      H(12,15,96,100,2), H(13,12,80,90,1), H(14,10,88,95,0), H(15,7,80,90,-1) }, /* DARKARP */
    { H(0,0,100,100,0), H(3,-2,90,95,1), H(6,-5,96,100,-1),
      H(10,-9,88,95,0), H(12,-5,94,100,0) },                                      /* SPRSHOOK */
    { H(0,0,100,100,0), H(3,3,90,95,1), H(6,7,96,100,0),
      H(10,3,88,95,-1), H(12,0,94,100,0) },                                       /* FMPLUCK */
    { H(0,0,100,100,0), H(2,0,88,92,0), H(4,3,96,100,0), H(6,0,90,92,0),
      H(8,0,100,100,0), H(10,10,94,100,0), H(12,7,92,98,0), H(14,3,90,95,0) },   /* DRIVMONO */
    { H(0,0,100,100,0), H(1,0,90,90,0), H(2,0,80,85,0), H(3,7,45,70,0),
      H(4,0,100,100,0), H(5,0,90,90,0), H(6,0,80,85,0), H(7,7,45,70,0),
      H(8,0,100,100,0), H(9,0,90,90,0), H(10,0,80,85,0), H(11,7,45,70,0),
      H(12,0,100,100,0), H(13,0,90,90,0), H(14,0,80,85,0), H(15,7,45,70,0) },    /* GATECHD */
    { H(8,0,96,100,0), H(10,3,88,95,1), H(12,5,100,100,0),
      H(14,3,90,95,-1) },                                                         /* ANSWER */
    { H(0,0,100,100,0), H(4,0,94,98,0), H(8,0,100,100,0), H(12,0,96,98,0),
      H(14,0,92,95,0), H(15,0,100,100,0), { 15*12+6, 0, 104, 100, 0 } },          /* KICKFILL */
    { H(0,0,42,70,-1), H(1,0,55,80,1), H(2,0,100,120,0), H(3,0,58,85,-1),
      H(4,0,42,70,1), H(5,0,55,80,-1), H(6,0,100,120,0), H(7,0,58,85,1) },       /* PERCHATS (half) */
    { H(0,0,100,100,0), H(4,0,96,100,0), H(8,0,100,100,0),
      H(12,0,96,100,0) },                                                         /* RUMBLE */
    { H(0,0,98,95,0), H(1,0,78,85,0), H(2,0,88,90,0),
      H(4,0,98,95,0), H(5,0,78,85,0), H(6,12,92,95,0),
      H(8,0,98,95,0), H(9,0,78,85,0), H(10,0,88,90,0),
      H(12,0,98,95,0), H(13,0,78,85,0), H(14,12,92,95,0) },                       /* ROLLING */
    { H(0,0,98,100,0), H(2,12,88,95,0), H(4,3,94,100,0), H(6,10,86,95,0),
      H(8,0,98,100,0), H(10,12,88,95,0), H(12,15,94,100,0), H(14,10,86,95,0) },   /* ACIDSOFT */
    { H(0,0,100,100,0), H(3,0,82,90,0), H(6,3,94,100,0), H(10,0,86,90,0),
      H(12,10,96,100,0), H(14,12,80,85,0) },                                      /* ACID (live) */
    { H(2,0,100,100,0), H(4,3,58,65,1), H(6,0,96,100,0) },                       /* PULSE (live, half) */
    { H(0,0,100,100,0), H(3,3,90,95,0), H(6,0,94,100,0), H(8,10,96,100,0),
      H(11,7,88,95,0), H(14,12,98,100,0) },                                       /* ACIDRUN */
    { H(0,0,102,105,0), H(4,0,96,100,0), H(8,0,102,105,0),
      H(12,3,98,100,0), H(14,0,100,105,0) },                                      /* SUBDRIVE */
};
#undef H
static const uint8_t OS_PATTERN_N[OS_NSOUNDS] =
    {6, 16, 5, 5, 8, 16, 4, 7, 8, 4, 12, 8, 6, 3, 6, 5};
static const uint16_t OS_PATTERN_LEN12[OS_NSOUNDS] = /* loop period, twelfths */
    {192, 192, 192, 192, 192, 192, 192, 192, 96, 192, 192, 192, 192, 96, 192, 192};
/* no pad starts at the press; every loop rotates to the bar */
static const uint8_t OS_PAD[OS_NSOUNDS] =
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

/* ---- root/scale follow (0.2.44) -----------------------------------
 * The loops were written in natural minor over the root, with flat-2/
 * flat-6 accents, and the hold evolution transposed bass/chord loops
 * through a minor progression (i VI VII III) while arp/melodic loops
 * walked minor degrees. Over techno rebetiko (Hijaz: major 3rd, flat
 * 2nd) the minor thirds clashed, over dorian/phrygian TECHNO the
 * flat-6/flat-2 accents fell outside, and a held loop changing root
 * under the playing track read as wandering off the music -- the
 * user's report. Now every pitched layer is snapped into the song's
 * scale at fire time (main, aux chord tone and glide start; the sub
 * is the main note an octave down), bass/chord holds stay on the
 * tonic (filter/velocity/pan still evolve), and arp/melodic walks
 * and throws move by scale degrees. Root/scale are read per hit, so
 * a held loop or the REC LOOP adapts the moment the track changes.
 * Scale masks in TB-3PO numbering, bit = pitch class over the root. */
static const uint16_t OS_SCALE_MASK[OS_NSCALES] = {
    0x05ADu, /* MIN:  0 2 3 5 7 8 10 */
    0x05ABu, /* PHRY: 0 1 3 5 7 8 10 */
    0x09ADu, /* HARM: 0 2 3 5 7 8 11 */
    0x04A9u, /* MPEN: 0 3 5 7 10 */
    0x06ADu, /* DOR:  0 2 3 5 7 9 10 */
    0x0AB5u, /* MAJ:  0 2 4 5 7 9 11 */
    0x05B3u, /* HIJ:  0 1 4 5 7 8 10 (major 3rd, flat 2nd) */
    0x05ABu, /* OUSAK: 0 1 3 5 7 8 10 */
    0x06B5u, /* RAST:  0 2 4 5 7 9 10 */
    0x059Du, /* SABAH: 0 2 3 4 7 8 10 */
    0x09B3u, /* HIJKAR: 0 1 4 5 7 8 11 */
};
static uint16_t os_mask(const oneshot_t *s)
{
    return OS_SCALE_MASK[s->scale < OS_NSCALES ? s->scale : OS_SCALE_MIN];
}
/* nearest scale tone to a semitone offset over the root, register
 * kept; ties go down (flat-6 over major-6, root over 2nd in minor,
 * flat-2 over 2nd in Hijaz -- the ethnic side of every tie) */
static int os_snap(int off, uint16_t mask)
{
    int d;
    for (d = 0; d <= 6; d++) {
        int lo = off - d, hi = off + d;
        if (mask & (uint16_t)(1u << (((lo % 12) + 12) % 12)))
            return lo;
        if (d && (mask & (uint16_t)(1u << (((hi % 12) + 12) % 12))))
            return hi;
    }
    return off;                     /* unreachable: every mask has tones */
}
/* move a snapped offset by scale degrees (diatonic transpose) */
static int os_degree_shift(int off, int deg, uint16_t mask)
{
    int oct = off / 12, pc = off % 12, idx = 0, n = 0, i, total;
    if (pc < 0) { pc += 12; oct--; }
    for (i = 0; i < 12; i++)
        if (mask & (uint16_t)(1u << i)) {
            if (i < pc) idx++;
            n++;
        }
    total = oct * n + idx + deg;
    oct = total / n;
    idx = total % n;
    if (idx < 0) { idx += n; oct--; }
    for (i = 0; i < 12; i++)
        if ((mask & (uint16_t)(1u << i)) && idx-- == 0)
            return oct * 12 + i;
    return off;                     /* unreachable */
}

void oneshot_init(oneshot_t *s)
{
    int i, j;
    for (i = 0; i < OS_VOICES; i++) {
        uint8_t *z = (uint8_t *)&s->voice[i];
        for (j = 0; j < (int)sizeof s->voice[i]; j++)
            z[j] = 0;
    }
    for (i = 0; i < OS_SCHED; i++)
        s->sched[i].active = 0;
    s->rng = 0x2B7E1516u;
    s->age = 0;
    s->triggers = 0;
    s->root = 50;                   /* D3 */
    s->scale = OS_SCALE_MIN;        /* until FOLLOW says otherwise */
    s->voice_cap = OS_VOICES;
    s->last = 6;                    /* ANSWER until a white key says otherwise */
    s->last_freq = 0.0f;
}

void oneshot_set_root(oneshot_t *s, int root_midi)
{
    s->root = (uint8_t)(root_midi < 36 ? 36 : root_midi > 72 ? 72 : root_midi);
}
void oneshot_set_key(oneshot_t *s, int root_midi, int scale)
{
    oneshot_set_root(s, root_midi);
    s->scale = (uint8_t)(scale < 0 || scale >= OS_NSCALES ? OS_SCALE_MIN : scale);
}

int oneshot_last(const oneshot_t *s) { return s->last; }
uint32_t oneshot_triggers(const oneshot_t *s) { return s->triggers; }

/* Steal/choke victim score (draft): lower = sacrifice first. Loudness
 * proxy level*env*atk; kick/bass-class hits (CH_BASS: the bass/kick loops) are the groove's floor, so they are protected x4;
 * an already-choked voice goes first; a hit younger than ~50 ms is
 * protected so a fresh accent is not stolen by the next 16th. Age is
 * only a tie-break. Inactive voices are never victims: stealing one
 * would let sounding voices exceed the guard cap. */
static float os_victim_score(const oneshot_t *s, const os_voice_t *v)
{
    float score = v->level * (0.15f + v->env) * (0.25f + 0.75f * v->atk);
    if (v->choke_group == CH_BASS)
        score *= 4.0f;
    if (v->choked)
        score *= 0.2f;
    else if (v->t < 2205u)
        score += 2.0f;
    score -= (float)(s->age - v->age) * 1e-6f;
    return score;
}
static os_voice_t *os_victim(oneshot_t *s, int skip_choked_fast)
{
    os_voice_t *v = 0;
    float best = 0.0f;
    int i;
    for (i = 0; i < OS_VOICES; i++) {
        os_voice_t *o = &s->voice[i];
        float score;
        if (!o->active)
            continue;
        if (skip_choked_fast && o->choked && o->env_k <= 0.997f)
            continue;                     /* already fading out fast */
        score = os_victim_score(s, o);
        if (!v || score < best) {
            v = o;
            best = score;
        }
    }
    return v;
}

/* Overload guard: cap sounding one-shots; excess least-important
 * voices choke fast instead of ringing out, new hits steal past
 * the cap (active voices only, see os_victim_score). */
void oneshot_voice_cap(oneshot_t *s, int max_voices)
{
    int i, sounding = 0;
    if (!s)
        return;
    if (max_voices < 1) max_voices = 1;
    if (max_voices > OS_VOICES) max_voices = OS_VOICES;
    s->voice_cap = (uint8_t)max_voices;
    for (i = 0; i < OS_VOICES; i++)
        if (s->voice[i].active)
            sounding++;
    while (sounding > max_voices) {
        os_voice_t *v = os_victim(s, 1);
        if (!v)
            break;
        v->choked = 1;
        v->env_k = 0.997f;                /* fast guard fade */
        sounding--;
    }
}

int oneshot_active(const oneshot_t *s)
{
    int i;
    for (i = 0; i < OS_VOICES; i++)
        if (s->voice[i].active)
            return 1;
    for (i = 0; i < OS_SCHED; i++)
        if (s->sched[i].active)
            return 1;
    return 0;
}

static float midi_hz(float note) { return 440.0f * fm_exp2f((note - 69.0f) * (1.0f / 12.0f)); }

/* cutoff Hz to SVF coefficient (rational approx of 2 sin(pi fc / sr)) */
static float os_svf_f(float fc, float damp)
{
    float a = fc * (6.2831853f * OS_INV_SR);
    float f = a / (1.0f + a * 0.35f);
    float fmax = 1.9f - damp;
    if (f > fmax) f = fmax;
    if (f < 0.002f) f = 0.002f;
    return f;
}

typedef struct {
    float vel, pan_shift, cutoff_mult, idx_mult;
    int deg_shift, long_hit;
} os_evo_t;

/* fire one hit now. semi = semitones over the patch register (pattern
 * note, or a throw's absolute target for bass), evo->deg_shift moves
 * it by scale degrees; the result, the aux chord tone and the glide
 * start are snapped into the song's scale. gate_pct scales the gate. */
__attribute__((noinline)) static void os_fire(oneshot_t *s, int sound, int semi,
                                              int gate_pct, const os_evo_t *evo,
                                              uint32_t step)
{
    const os_patch_t *p = &OS_PATCH[sound & 15];
    os_voice_t *v = 0;
    float note, pan, gate_samp, tau_samp;
    int i;
    if (!step)
        step = 5512u;               /* ~120 BPM 16th while stopped/unknown */
    {
        int sounding = 0;
        for (i = 0; i < OS_VOICES; i++)
            if (s->voice[i].active)
                sounding++;
        if (sounding < s->voice_cap)
            for (i = 0; i < OS_VOICES; i++)
                if (!s->voice[i].active) { v = &s->voice[i]; break; }
    }
    if (!v)                         /* steal past the guard cap: least
                                     * important ACTIVE voice only -- an
                                     * inactive slot's old age must not
                                     * win, or sounding voices pass the cap */
        v = os_victim(s, 0);
    if (!v)                         /* no active voice at all (cap >= 1
                                     * makes this unreachable in practice) */
        v = &s->voice[0];
    /* choke group: a new bass/hat hit palms the previous one down */
    if (p->choke != CH_NONE)
        for (i = 0; i < OS_VOICES; i++) {
            os_voice_t *o = &s->voice[i];
            if (o != v && o->active && o->choke_group == p->choke && !o->choked) {
                o->choked = 1;
                if (o->gate_left > 512u)
                    o->gate_left = 512u;
            }
        }
    /* steal fade: the old voice tail rings down over ~6 ms, squared curve */
    v->fade_l = v->active ? v->last_l : 0.0f;
    v->fade_r = v->active ? v->last_r : 0.0f;
    v->fade_n = v->active ? 256 : 0;
    {
        uint16_t mask = os_mask(s);
        int off = os_snap(p->semi + semi, mask);
        if (evo->deg_shift)
            off = os_degree_shift(off, evo->deg_shift, mask);
        note = (float)s->root + (float)off;
        v->freq_tgt = midi_hz(note);
        v->freq = midi_hz((float)s->root +
                          (float)os_snap(off + p->glide_from, mask));
        /* the aux chord tone, snapped on its own: a minor-third aux
         * becomes the scale's third (major over Hijaz), a fifth stays
         * a fifth, an octave stays an octave */
        v->aux_ratio = p->aux_semi == 127 ? 1.0f
            : fm_exp2f((float)(os_snap(off + p->aux_semi, mask) - off) *
                           (1.0f / 12.0f) +
                       (float)p->aux_detune * (1.0f / 1200.0f));
    }
    v->glide_k = p->glide_ms ? 1.0f - fm_expf(-3.0f / ((float)p->glide_ms * 44.1f)) : 1.0f;
    v->blep_k = OS_SR / (v->freq_tgt > 20.0f ? v->freq_tgt : 20.0f);
    v->ph = 0.0f;
    v->ph_aux = 0.0f;
    v->ph_sub = 0.0f;
    v->ph_m = 0.0f;
    v->width = p->width;
    v->ratio = p->fm_ratio;
    v->idx = p->fm_idx * evo->idx_mult;
    if (v->idx > 0.9f)
        v->idx = 0.9f;              /* FM is a transient, never a bell */
    v->idx_k = fm_expf(-1.0f / ((float)p->fm_tau_ms * 44.1f));
    gate_samp = (float)p->gate12 * (float)step * (1.0f / 12.0f) *
                (float)gate_pct * 0.01f;
    if (evo->long_hit)
        gate_samp *= 3.0f;
    if (gate_samp < 256.0f)
        gate_samp = 256.0f;
    tau_samp = gate_samp * (float)p->tau_pct * 0.01f;
    v->env = 0.0f;
    v->sustain = evo->long_hit && p->sustain < 40 ? 0.4f : (float)p->sustain * 0.01f;
    v->env_k = fm_expf(-1.0f / tau_samp);
    v->atk = 0.0f;
    {
        float atk_samp = (float)p->atk12 * (float)step * (1.0f / 12.0f);
        if (evo->long_hit)
            atk_samp *= 3.0f;
        v->atk_step = 1.0f / (atk_samp + 44.0f);   /* at least ~1 ms */
    }
    v->noise = p->noise;
    v->nlp = p->nlp;
    v->nhp = p->nhp;
    v->noise_lp = 0.0f;
    v->aux_level = p->aux_level;
    v->aux_wave = p->aux_wave;
    v->sub_level = p->sub_level;
    v->f0 = os_svf_f(p->fc0 * evo->cutoff_mult, p->damp);
    v->f1 = os_svf_f(p->fc1 * evo->cutoff_mult, p->damp);
    v->fenv = 1.0f;
    v->fenv_k = fm_expf(-1.0f / (gate_samp * 0.5f));
    v->damp = p->damp;
    v->sv_low = 0.0f;
    v->sv_band = 0.0f;
    v->drive = p->drive;
    v->drive_comp = 1.0f / fm_sqrtf(p->drive);
    v->lfo_ph = 0.0f;
    v->lfo_inc = p->lfo_hz * OS_INV_SR;
    v->lfo_depth = p->lfo_depth;
    v->dc_x = 0.0f;
    v->dc_y = 0.0f;
    pan = p->pan + evo->pan_shift;
    pan = pan < -1.0f ? -1.0f : pan > 1.0f ? 1.0f : pan;
    v->pan_l = pan > 0.0f ? fm_cosf(pan * 1.5707963f) : 1.0f;
    v->pan_r = pan < 0.0f ? fm_cosf(pan * 1.5707963f) : 1.0f;
    v->level = p->level * evo->vel;
    v->t = 0;
    v->gate_left = (uint32_t)gate_samp;
    v->burst_t = 0;
    v->burst = p->burst;
    v->wave = p->wave;
    v->fmode = p->fmode;
    v->choke_group = p->choke;
    v->choked = 0;
    v->sound = (uint8_t)sound;
    v->active = 1;
    v->age = ++s->age;
    s->triggers++;
    s->last_freq = v->freq_tgt;
}

/* hold evolution over an 8-repeat cycle, per patch class */
static void os_evolution(const os_patch_t *p, int rep, os_evo_t *evo)
{
    static const float cut_cyc[8] = {1.0f, 1.35f, 0.85f, 1.7f, 1.1f, 2.0f, 0.95f, 1.5f};
    static const float vel_cyc[8] = {1.0f, 0.92f, 1.05f, 0.88f, 1.0f, 0.95f, 1.08f, 0.90f};
    static const float pan_cyc[8] = {-0.10f, 0.0f, 0.10f, 0.20f, 0.10f, 0.0f, -0.10f, -0.20f};
    static const float idx_cyc[8] = {1.0f, 1.2f, 0.8f, 1.35f, 0.9f, 1.5f, 0.85f, 1.15f};
    /* arp/melodic: a walk by scale degrees, home again by the cycle's
     * end. Bass/chord holds do NOT transpose (0.2.44): the old minor
     * progression moved the whole loop to VI/VII/III roots under a
     * track that stayed on the tonic -- the wandering the user heard.
     * Their evolution is filter/velocity/pan, on the tonic. */
    static const int8_t walk[8] = {0, 0, 2, 1, 0, 3, 2, 0};
    int r = rep & 7;
    evo->cutoff_mult = 1.0f + p->evo_filter * (cut_cyc[r] - 1.0f);
    evo->vel = vel_cyc[r];
    evo->pan_shift = p->evo_pan * pan_cyc[r] * 2.0f;
    evo->idx_mult = idx_cyc[r];
    evo->long_hit = 0;
    if (p->cls == CLS_ARP || p->cls == CLS_MELODIC)
        evo->deg_shift = walk[r];
    else
        evo->deg_shift = 0;         /* bass/chord on the tonic; fills stay */
}

static void os_fire_pattern(oneshot_t *s, const os_sched_t *e)
{
    const os_pat_hit_t *h = &OS_PATTERN[e->sound][e->count];
    os_evo_t evo;
    os_evolution(&OS_PATCH[e->sound], e->rep, &evo);
    evo.vel *= (float)h->vel * 0.01f;
    evo.pan_shift += (float)h->pan10 * 0.1f;
    os_fire(s, e->sound, h->semi, h->gate_pct, &evo, e->step);
}

/* throws: the transpose follows the sound's class, in the song's
 * scale (0.2.44). Bass throws land on root/fifth/octave OF THE ROOT,
 * whatever the patch register (ACID sits on the fifth: adding
 * root/fifth intervals to the patch note used to land on the 2nd/6th); chord/arp/melodic throws move by scale degrees from
 * the patch note; percussion does not move in pitch at all (filter,
 * velocity and pan carry it), its tuned layer snapped like the rest. */
static int os_throw_semi(const os_patch_t *p, int degree, int *deg_shift)
{
    /* bass targets as offsets over the root: root, fifth, octave */
    static const int8_t bass_map[9] = {-12, -12, -5, -5, 0, 0, 0, 0, 0};
    *deg_shift = 0;
    if (p->cls == CLS_PERC)
        return 0;
    if (p->cls == CLS_BASS) {
        int target = degree < 0 ? (degree < -4 ? -24 : -17)
                                : bass_map[degree > 8 ? 8 : degree];
        return target - p->semi;
    }
    *deg_shift = p->cls == CLS_CHORD && degree > 7 ? 7 : degree;
    return 0;
}

static void os_fire_throw(oneshot_t *s, const os_sched_t *e)
{
    const os_patch_t *p = &OS_PATCH[e->sound];
    int kind = e->kind - 1, n = e->count, degree = 0, gate_pct = 100;
    os_evo_t evo;
    os_evolution(p, n, &evo);       /* throws evolve like hold repeats */
    evo.deg_shift = 0;
    switch (kind) {
    case 0: degree = n * 2; evo.vel = n == 0 ? 1.0f : 0.8f;
            evo.pan_shift = (float)(n - 1) * 0.25f; break;          /* TRIPLET */
    case 1: degree = n; evo.vel = 0.72f + 0.04f * (float)n;
            evo.pan_shift = -0.4f + 0.11f * (float)n; break;        /* CLIMB */
    case 2: degree = 7 - n; evo.vel = 1.0f - 0.04f * (float)n;
            evo.pan_shift = 0.4f - 0.11f * (float)n; break;         /* FALL */
    case 3: degree = n / 2; evo.vel = 0.55f + 0.045f * (float)n;
            evo.pan_shift = -0.5f + 0.09f * (float)n;
            gate_pct = 60 + 5 * n; break;                           /* RISER */
    case 4: degree = 4 - n; evo.vel = 1.0f - 0.07f * (float)n;
            evo.pan_shift = 0.3f - 0.08f * (float)n; break;         /* DOWN */
    case 5: evo.long_hit = 1; evo.vel = 1.0f; evo.pan_shift = 0.0f; break; /* LONG */
    case 6: { static const int8_t push_deg[6] = {0, 0, 2, 0, 4, 7}; /* PUSH */
              degree = push_deg[n % 6];
              evo.vel = n == 5 ? 1.05f : n == 0 ? 1.0f : 0.85f;
              evo.pan_shift = (float)(n - 2) * 0.12f; } break;
    case 7: degree = n == 7 ? 7 : 0; evo.vel = 1.0f - 0.08f * (float)n;
            evo.pan_shift = (n & 1) ? 0.3f : -0.3f;
            gate_pct = 55; break;                                   /* STUTTER */
    case 8: { static const int8_t bounce_deg[6] = {0, 7, 4, 7, 2, 7}; /* BOUNCE */
              degree = bounce_deg[n % 6];
              evo.vel = n == 0 || n == 5 ? 1.0f : 0.82f;
              evo.pan_shift = (n & 1) ? 0.28f : -0.28f;
              gate_pct = 70; } break;
    case 9: { static const int8_t wave_deg[8] = {0, 2, 4, 7, 4, 2, 0, 2}; /* WAVE */
              degree = wave_deg[n % 8];
              evo.vel = 0.78f + 0.035f * (float)(n < 4 ? n : 7 - n);
              evo.pan_shift = -0.42f + 0.12f * (float)n; } break;
    default: degree = (n & 3) == 3 ? 7 : 0;                         /* ROLL */
             evo.vel = 0.62f + 0.035f * (float)n;
             evo.pan_shift = (n & 1) ? 0.18f : -0.18f;
             gate_pct = 55; break;
    }
    os_fire(s, e->sound, os_throw_semi(p, degree, &evo.deg_shift),
            gate_pct, &evo, e->step);
}

/* the swing lateness at a grid position (twelfths of a step from an even
 * step): the full swing on an odd step, half of it on the half-step, none
 * elsewhere (triplets stay straight, as the sequencer's do) */
static int32_t os_swing_at(const os_sched_t *e, uint32_t pos12)
{
    uint32_t m = pos12 % 24u;
    if (m == 12u)
        return (int32_t)e->swing;
    if (m == 6u || m == 18u)
        return (int32_t)e->swing / 2;
    return 0;
}

/* samples from the hit just fired (e->count already counts it) to the next:
 * the rhythm in twelfths of a 16th, corrected by the swing difference
 * between the two landing positions, so repeats and throw hits land on
 * the same swung grid as the drums */
static uint32_t os_interval(os_sched_t *e)
{
    uint32_t step = e->step ? e->step : 5512u;      /* ~120 BPM 16th */
    uint32_t d12;
    int32_t iv;
    if (e->kind == 0) {
        /* e->count already advanced past the hit just fired (wrapping);
         * the interval is to the next pattern point, across the period
         * boundary when the cycle wraps */
        int prev = e->count ? e->count - 1 : e->total - 1;
        int32_t d = (int32_t)OS_PATTERN[e->sound][e->count].off12 -
                    (int32_t)OS_PATTERN[e->sound][prev].off12;
        if (d <= 0)
            d += (int32_t)OS_PATTERN_LEN12[e->sound];
        d12 = (uint32_t)d;
    } else switch (e->kind - 1) {
    case 0: d12 = 8; break;                        /* TRIPLET: 3 in 2 steps */
    case 3: d12 = e->count < 2 ? 12u : e->count < 5 ? 6u : 3u; break;  /* RISER speeds up */
    case 4: d12 = 12u + 6u * (uint32_t)e->count; break;            /* DOWN slows down */
    case 6: { static const uint8_t push_iv[5] = {36, 36, 48, 48, 12};
              d12 = push_iv[(e->count - 1) % 5]; } break;  /* PUSH: 0 3 6 10 14 15 */
    case 7: d12 = 6; break;                        /* STUTTER: 32nds */
    case 8: d12 = 6; break;                        /* BOUNCE: 32nds */
    case 10: d12 = 3; break;                       /* ROLL: 64ths */
    default: d12 = 12; break;                      /* CLIMB, FALL, LONG */
    }
    iv = (int32_t)(step * d12 / 12u) +
         os_swing_at(e, (uint32_t)e->pos12 + d12) - os_swing_at(e, e->pos12);
    e->pos12 = (uint16_t)(e->pos12 + d12);
    return iv < 64 ? 64u : (uint32_t)iv;
}

static os_sched_t *os_sched_new(oneshot_t *s)
{
    int i;
    for (i = 0; i < OS_SCHED; i++)
        if (!s->sched[i].active)
            return &s->sched[i];
    return &s->sched[0];                            /* full: take the first */
}

void oneshot_key(oneshot_t *s, int sound, int down, uint32_t delay, uint32_t step,
                 uint32_t swing, int parity, int bar_pos)
{
    int i;
    sound &= 15;
    if (!down) {
        for (i = 0; i < OS_SCHED; i++) {
            os_sched_t *e = &s->sched[i];
            if (e->active && e->kind == 0 && e->sound == sound) {
                e->held = 0;                        /* the cycle finishes; no repeat */
                if (e->fired == 0 && e->rep > 0)
                    e->active = 0;                  /* released in the gap after
                                                     * the last hit: the pending
                                                     * repeat never starts */
            }
        }
        return;
    }
    s->last = (uint8_t)sound;
    for (i = 0; i < OS_SCHED; i++)                  /* a re-press replaces its schedule */
        if (s->sched[i].active && s->sched[i].kind == 0 && s->sched[i].sound == sound)
            s->sched[i].active = 0;
    {
        os_sched_t *e = os_sched_new(s);
        int start = 0;
        uint32_t pos12 = (uint32_t)(parity ? 12 : 0);
        if (bar_pos >= 0 && !OS_PAD[sound]) {
            /* rotate to the bar: the pattern lives in bar coordinates,
             * so the first hit is its next point at/after the quantized
             * press step (offbeats stay offbeats, backbeat accents stay
             * on the backbeat, whenever the key goes down). Patterns
             * have no gap over 4 steps, so this waits at most 3 steps
             * past the quantized press. The delay grows by that wait,
             * swing-corrected between the two landing steps. */
            uint32_t period = OS_PATTERN_LEN12[sound];
            uint32_t press12 = (uint32_t)(bar_pos * 12) % period;
            uint32_t wait12;
            start = 0;   /* wraps to the first point past the barline */
            for (i = 0; i < OS_PATTERN_N[sound]; i++)
                if ((uint32_t)OS_PATTERN[sound][i].off12 >= press12) {
                    start = i;
                    break;
                }
            wait12 = (uint32_t)OS_PATTERN[sound][start].off12 + period - press12;
            if (wait12 >= period)
                wait12 -= period;
            if (wait12 && step) {
                int32_t sw = 0;
                e->swing = (uint16_t)(swing > 60000u ? 60000u : swing);
                sw = os_swing_at(e, (uint32_t)(bar_pos * 12) + wait12) -
                     os_swing_at(e, (uint32_t)(bar_pos * 12));
                delay = (uint32_t)((int32_t)delay +
                                   (int32_t)(step * wait12 / 12u) + sw);
            }
            pos12 = (uint32_t)(bar_pos * 12) + wait12;
        }
        e->next_in = (int32_t)delay;
        e->step = step;
        e->swing = (uint16_t)(swing > 60000u ? 60000u : swing);
        e->pos12 = (uint16_t)pos12;
        e->sound = (uint8_t)sound;
        e->kind = 0;
        e->count = (uint8_t)start;
        e->fired = 0;
        e->total = OS_PATTERN_N[sound];
        e->rep = 0;
        e->held = 1;
        e->active = 1;
    }
}

void oneshot_throw(oneshot_t *s, int kind, int sound, uint32_t delay, uint32_t step,
                   uint32_t swing, int parity)
{
    static const uint8_t total[OS_NTHROW_ALL] = {3, 8, 8, 12, 8, 1, 6, 8, 6, 8, 12};
    os_sched_t *e;
    int i;
    kind %= OS_NTHROW_ALL;
    if (kind < 0)
        kind += OS_NTHROW_ALL;
    sound &= 15;
    for (i = 0; i < OS_SCHED; i++)                  /* a throw takes over from a hold of the same sound */
        if (s->sched[i].active && s->sched[i].kind == 0 && s->sched[i].sound == sound)
            s->sched[i].active = 0;
    e = os_sched_new(s);
    e->next_in = (int32_t)delay;
    e->step = step;
    e->swing = (uint16_t)(swing > 60000u ? 60000u : swing);
    e->pos12 = (uint16_t)(parity ? 12 : 0);
    e->sound = (uint8_t)sound;
    e->kind = (uint8_t)(kind + 1);
    e->count = 0;
    e->fired = 0;
    e->total = total[kind];
    e->held = 0;
    e->active = 1;
}

/* noinline: firing a hit (pitch maths, patch setup) must not live inside
 * the per-sample render loop, neither for the CPU nor for the budget model */
__attribute__((noinline)) static void os_sched_tick(oneshot_t *s)
{
    int i;
    for (i = 0; i < OS_SCHED; i++) {
        os_sched_t *e = &s->sched[i];
        if (!e->active)
            continue;
        if (e->next_in > 0) {
            e->next_in--;
            continue;
        }
        if (e->kind == 0)
            os_fire_pattern(s, e);
        else
            os_fire_throw(s, e);
        e->fired++;
        e->count++;
        if (e->kind == 0 && e->count >= e->total)
            e->count = 0;                           /* wrap: still in bar phase */
        if (e->fired >= e->total) {
            if (e->kind == 0 && e->held) {          /* repeat the loop, evolved */
                e->next_in = (int32_t)os_interval(e) - 1;
                e->fired = 0;
                e->rep++;
            } else
                e->active = 0;
        } else
            e->next_in = (int32_t)os_interval(e) - 1;
    }
}

/* polyBLEP edge correction at phase t (0..1), edge width dt = 1/blep_k */
static float os_blep(float t, float blep_k)
{
    float dt = 1.0f / blep_k;
    if (t < dt) {
        float u = t * blep_k;
        return u + u - u * u - 1.0f;
    }
    if (t > 1.0f - dt) {
        float u = (t - 1.0f) * blep_k;
        return u * u + u + u + 1.0f;
    }
    return 0.0f;
}

static float os_wave(const os_voice_t *v, int wave, float ph, float nz)
{
    switch (wave) {
    case W_SAW:
        return 2.0f * ph - 1.0f - os_blep(ph, v->blep_k);
    case W_PULSE:
    case W_SQUARE: {
        float w = v->width;
        float x = ph < w ? 1.0f - w : -w;
        float t2 = ph - w;
        if (t2 < 0.0f)
            t2 += 1.0f;
        return (x + os_blep(ph, v->blep_k) - os_blep(t2, v->blep_k)) * 1.6f;
    }
    case W_SUB:
        return fm_sin_turns(ph) + 0.18f * fm_sin_turns(ph * 2.0f);
    case W_NOISE:
        return nz;
    case W_FM:
        return fm_sin_turns(ph + fm_sin_turns(v->ph_m) * v->idx * 0.15915494f);
    default:                                        /* W_MEMB */
        return fm_sin_turns(ph);
    }
}

__attribute__((noinline)) void oneshot_render_add(oneshot_t *s, float *dry_l, float *dry_r,
                                                  float *rev, float *dly,
                                                  float rev_g, float dly_g, int n)
{
    int i, vi, any_sched = 0, any_voice = 0;
    for (i = 0; i < OS_SCHED; i++)
        any_sched |= s->sched[i].active;
    for (i = 0; i < OS_VOICES; i++)
        any_voice |= s->voice[i].active;
    if (!any_sched && !any_voice)
        return;
    if (!any_voice && any_sched) {                  /* waiting for a quantized hit: skip ahead */
        int32_t soon = 0x7FFFFFFF;
        for (i = 0; i < OS_SCHED; i++)
            if (s->sched[i].active && s->sched[i].next_in < soon)
                soon = s->sched[i].next_in;
        if (soon >= n) {
            for (i = 0; i < OS_SCHED; i++)
                if (s->sched[i].active)
                    s->sched[i].next_in -= n;
            return;
        }
    }
    for (i = 0; i < n; i++) {
        float l = 0.0f, r = 0.0f;
        if (any_sched)
            os_sched_tick(s);
        for (vi = 0; vi < OS_VOICES; vi++) {
            os_voice_t *v = &s->voice[vi];
            float nz, x, f, high, gain, freq;
            if (!v->active)
                continue;
            v->t++;
            if (v->gate_left)
                v->gate_left--;
            v->freq += (v->freq_tgt - v->freq) * v->glide_k;
            freq = v->freq;
            if (v->lfo_depth > 0.0f) {
                v->lfo_ph += v->lfo_inc;
                if (v->lfo_ph >= 1.0f)
                    v->lfo_ph -= 1.0f;
                freq *= 1.0f + fm_sin_turns(v->lfo_ph) * v->lfo_depth * 0.0578f;
            }
            if (v->atk < 1.0f) {
                v->atk += v->atk_step;
                v->env = v->atk < 1.0f ? v->atk : 1.0f;
            } else if (v->choked) {
                v->env *= 0.997f;                   /* choke / guard palm */
            } else {
                v->env = v->sustain + (v->env - v->sustain) * v->env_k;
            }
            if (!v->gate_left || (v->atk >= 1.0f && v->sustain == 0.0f &&
                                  v->env < 0.0005f)) {
                v->active = 0;
                continue;
            }
            s->rng ^= s->rng << 13;
            s->rng ^= s->rng >> 17;
            s->rng ^= s->rng << 5;
            nz = (float)(int32_t)(s->rng >> 9) * (1.0f / 4194304.0f) - 1.0f;
            v->ph += freq * OS_INV_SR;
            if (v->ph >= 1.0f)
                v->ph -= (float)(int)v->ph;
            if (v->wave == W_FM) {
                v->ph_m += freq * v->ratio * OS_INV_SR;
                if (v->ph_m >= 1.0f)
                    v->ph_m -= (float)(int)v->ph_m;
                v->idx *= v->idx_k;                 /* transient only */
            }
            x = os_wave(v, v->wave, v->ph, nz);
            if (v->aux_level > 0.0f) {
                v->ph_aux += freq * v->aux_ratio * OS_INV_SR;
                if (v->ph_aux >= 1.0f)
                    v->ph_aux -= (float)(int)v->ph_aux;
                x += os_wave(v, v->aux_wave, v->ph_aux, nz) * v->aux_level;
            }
            if (v->sub_level > 0.0f) {
                v->ph_sub += freq * 0.5f * OS_INV_SR;
                if (v->ph_sub >= 1.0f)
                    v->ph_sub -= (float)(int)v->ph_sub;
                x += fm_sin_turns(v->ph_sub) * v->sub_level;
            }
            if (v->noise > 0.0f) {
                v->noise_lp += v->nlp * (nz - v->noise_lp);
                x += (v->noise_lp + (nz - v->noise_lp) * v->nhp) * v->noise;
            }
            if (v->drive > 1.0f) {                  /* soft clip, Pade tanh */
                float d = x * v->drive;
                x = d * (27.0f + d * d) / (27.0f + 9.0f * d * d) * v->drive_comp;
            }
            /* 2-pole SVF, cutoff envelope interpolates f0 -> f1 */
            f = v->f1 + (v->f0 - v->f1) * v->fenv;
            v->fenv *= v->fenv_k;
            v->sv_low += f * v->sv_band;
            high = x - v->sv_low - v->damp * v->sv_band;
            v->sv_band += f * high;
            x = v->fmode == F_LP ? v->sv_low
              : v->fmode == F_BP ? v->sv_band * v->damp : high;
            gain = v->env * v->level;
            if (v->gate_left < 512u)                /* hard gate, no click */
                gain *= (float)v->gate_left * (1.0f / 512.0f);
            if (v->burst && v->t < 1584u) {         /* clap: 3 bursts, 12 ms */
                float u = 1.0f - (float)v->burst_t * (1.0f / 528.0f);
                gain *= 0.30f + 0.70f * u * u;
                if (++v->burst_t >= 528u)
                    v->burst_t = 0;
            }
            x *= gain;
            /* DC blocker (pulse/square/chord offsets) */
            v->dc_y = x - v->dc_x + 0.995f * v->dc_y;
            v->dc_x = x;
            x = v->dc_y;
            v->last_l = x * v->pan_l;
            v->last_r = x * v->pan_r;
            l += v->last_l;
            r += v->last_r;
            if (v->fade_n) {                        /* the stolen tail, ~6 ms */
                float g = (float)v->fade_n * (1.0f / 256.0f); g *= g;
                l += v->fade_l * g;
                r += v->fade_r * g;
                v->fade_n--;
            }
        }
        dry_l[i] += l;
        dry_r[i] += r;
        rev[i] += (l + r) * 0.5f * rev_g;
        dly[i] += (l + r) * 0.5f * dly_g;
    }
}
