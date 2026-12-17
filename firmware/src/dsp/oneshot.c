/* SPDX-License-Identifier: GPL-3.0-only */
/* One-shot performance loops: see oneshot.h. Layered subtractive core
 * (0.2.29): main waveform + aux layer in its own waveform + sine sub /
 * noise breath through a 2-pole SVF with a cutoff envelope, optional
 * soft-clip drive, tempo-aware gates in sequencer steps, hard gate
 * ends, choke groups (bass, top). FM only as a short attack transient
 * (index <= 0.9, tau 20-50 ms) on PLUCK, so nothing rings like a bell.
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
    float lfo_hz, lfo_depth;/* vibrato (HOOK / SWELL) */
    float evo_filter, evo_pan; /* hold-evolution amounts 0..1 */
    uint8_t burst;          /* clap-style retriggered attack */
} os_patch_t;

static const char *const OS_NAMES[OS_NSOUNDS] = {
    "SUBDUB", "KICKFIL", "ACID", "ETHBASS", "STAB", "DARKCHD", "ARP", "ETHARP",
    "PLUCK", "HOOK", "PULSE", "OCTARP", "SNRROLL", "TOMFILL", "HATFILL", "SWELL"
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

/* The sixteen loops (0.2.29): every sound is a layered synth loop --
 * main waveform + an aux layer in its own waveform (chord tone, octave
 * or detuned unison) + a sine sub and/or a breath of noise -- so each
 * one carries energy in two or three bands and survives masking by the
 * kick, bass and hats of the playing track. The five drum-like loops
 * of 0.2.28 (HATS, SHAKER, CLAP, TOMS, RIM: sparse, short, RMS 0.018-
 * 0.067 against 0.11 for the sustained loops, inaudible in the mix)
 * are replaced by synth loops in the same rhythmic roles: PULSE
 * (offbeat chord), OCTARP (16th octave arp), BACKCHD (backbeat chord
 * rhythm), ETHLINE (descending eighth-note line, flat-2 colour),
 * SPARK. Per the user's addition, four of the sixteen are drum FX
 * fills instead (KICKFIL, SNRROLL, TOMFILL, HATFILL) -- kick/snare/
 * tom/hat gestures that fill the bar's end, each still layered over
 * a synth body/sub so the fill reads in the mix; the other twelve
 * are synth loops. Patterns are written in bar
 * coordinates and rotated to the bar on a press (see oneshot_key), so
 * offbeats/backbeats land right whenever the key goes down; no
 * pattern gap exceeds 4 steps, so the first hit is never more than
 * 3 steps after the quantized press. Levels seated by measurement
 * (work/oneshots-0.2.29): solo bar RMS in one narrow family and the
 * in-mix stem within a few dB across all sixteen. */
static const os_patch_t OS_PATCH[OS_NSOUNDS] = {
    /* 1 SUBDUB: sine sub + saw harmonic an octave up, dub spacing */
    { .semi=-12, .wave=W_SUB, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=30, .atk12=0, .sustain=0, .tau_pct=55, .fc0=900, .fc1=220,
      .damp=1.2f, .drive=1.4f, .width=0.5f, .noise=0.02f, .nlp=0.06f, .nhp=0.0f,
      .aux_semi=12, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.20f, .sub_level=0,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.399f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.7f, .evo_pan=0.1f, .burst=0 },
    /* 2 KICKFIL: drum fill -- membrane kick + saw skin + sub, beats
     * plus a double-kick fill at the bar's end */
    { .semi=-12, .wave=W_MEMB, .cls=CLS_PERC, .choke=CH_BASS, .fmode=F_LP,
      .gate12=16, .atk12=0, .sustain=0, .tau_pct=48, .fc0=1200, .fc1=280,
      .damp=1.0f, .drive=1.6f, .width=0.5f, .noise=0.16f, .nlp=0.08f, .nhp=0.0f,
      .aux_semi=0, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.22f, .sub_level=0.30f,
      .glide_from=12, .glide_ms=55,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.439f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.6f, .evo_pan=0.1f, .burst=0 },
    /* 3 ACID: saw + detuned square unison + sub, resonant envelope */
    { .semi=-5, .wave=W_SAW, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=11, .atk12=0, .sustain=0, .tau_pct=62, .fc0=3800, .fc1=800,
      .damp=0.55f, .drive=2.2f, .width=0.5f, .noise=0.02f, .nlp=0.3f, .nhp=0.3f,
      .aux_semi=12, .aux_wave=W_SQUARE, .aux_detune=8, .aux_level=0.30f, .sub_level=0.40f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.15f, .level=0.440f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=1.0f, .evo_pan=0.25f, .burst=0 },
    /* 4 ETHBASS: narrow pulse + saw fifth + sub, flat-2/flat-6 accents */
    { .semi=-10, .wave=W_PULSE, .cls=CLS_BASS, .choke=CH_BASS, .fmode=F_LP,
      .gate12=14, .atk12=0, .sustain=0, .tau_pct=58, .fc0=2400, .fc1=850,
      .damp=0.8f, .drive=1.5f, .width=0.25f, .noise=0.03f, .nlp=0.25f, .nhp=0.2f,
      .aux_semi=7, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.25f, .sub_level=0.30f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.15f, .level=0.502f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.9f, .evo_pan=0.25f, .burst=0 },
    /* 5 STAB: saw minor chord + pulse third + sub, on the offbeats */
    { .semi=7, .wave=W_SAW, .cls=CLS_CHORD, .choke=CH_NONE, .fmode=F_LP,
      .gate12=10, .atk12=0, .sustain=0, .tau_pct=55, .fc0=6500, .fc1=1500,
      .damp=0.9f, .drive=1.8f, .width=0.5f, .noise=0.04f, .nlp=0.35f, .nhp=0.4f,
      .aux_semi=3, .aux_wave=W_PULSE, .aux_detune=0, .aux_level=0.60f, .sub_level=0.25f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.604f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.9f, .evo_pan=0.4f, .burst=0 },
    /* 6 DARKCHD: square root+flat-7 + saw layer + sub, long and dark */
    { .semi=5, .wave=W_SQUARE, .cls=CLS_CHORD, .choke=CH_NONE, .fmode=F_LP,
      .gate12=84, .atk12=3, .sustain=55, .tau_pct=70, .fc0=2100, .fc1=650,
      .damp=1.1f, .drive=1.1f, .width=0.5f, .noise=0.02f, .nlp=0.15f, .nhp=0.1f,
      .aux_semi=10, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.45f, .sub_level=0.20f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.30f, .level=0.188f,  /* 0.2.43 trim up */
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.8f, .evo_pan=0.3f, .burst=0 },
    /* 7 ARP: saw 16ths + pulse octave layer, minor arpeggio */
    { .semi=12, .wave=W_SAW, .cls=CLS_ARP, .choke=CH_NONE, .fmode=F_LP,
      .gate12=8, .atk12=0, .sustain=0, .tau_pct=58, .fc0=4500, .fc1=1700,
      .damp=0.85f, .drive=1.0f, .width=0.5f, .noise=0.0f, .nlp=0.3f, .nhp=0.3f,
      .aux_semi=12, .aux_wave=W_PULSE, .aux_detune=0, .aux_level=0.30f, .sub_level=0.10f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.25f, .level=0.431f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=1.0f, .evo_pan=0.7f, .burst=0 },
    /* 8 ETHARP: thin pulse + square fifth + sub, syncopated, high */
    { .semi=17, .wave=W_PULSE, .cls=CLS_ARP, .choke=CH_NONE, .fmode=F_LP,
      .gate12=13, .atk12=0, .sustain=0, .tau_pct=55, .fc0=6000, .fc1=1800,
      .damp=1.0f, .drive=1.0f, .width=0.18f, .noise=0.03f, .nlp=0.4f, .nhp=0.5f,
      .aux_semi=7, .aux_wave=W_SQUARE, .aux_detune=0, .aux_level=0.30f, .sub_level=0.12f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.35f, .level=0.322f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.9f, .evo_pan=0.7f, .burst=0 },
    /* 9 PLUCK: FM transient only + saw octave whisper + sub */
    { .semi=7, .wave=W_FM, .cls=CLS_MELODIC, .choke=CH_NONE, .fmode=F_LP,
      .gate12=24, .atk12=0, .sustain=0, .tau_pct=45, .fc0=3800, .fc1=1200,
      .damp=1.0f, .drive=1.0f, .width=0.5f, .noise=0.08f, .nlp=0.35f, .nhp=0.4f,
      .aux_semi=12, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.15f, .sub_level=0.18f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=2.0f, .fm_idx=0.85f, .fm_tau_ms=35, .pan=0.35f, .level=0.307f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.7f, .evo_pan=0.5f, .burst=0 },
    /* 10 HOOK: square lead + detuned saw unison + sub, glide, vibrato */
    { .semi=19, .wave=W_SQUARE, .cls=CLS_MELODIC, .choke=CH_NONE, .fmode=F_LP,
      .gate12=26, .atk12=1, .sustain=45, .tau_pct=80, .fc0=2800, .fc1=1900,
      .damp=1.0f, .drive=1.0f, .width=0.5f, .noise=0.0f, .nlp=0.3f, .nhp=0.3f,
      .aux_semi=0, .aux_wave=W_SAW, .aux_detune=-7, .aux_level=0.40f, .sub_level=0.15f,
      .glide_from=-2, .glide_ms=60,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.20f, .level=0.191f,
      .lfo_hz=5.5f, .lfo_depth=0.18f, .evo_filter=0.6f, .evo_pan=0.5f, .burst=0 },
    /* 11 PULSE: offbeat synth chord, high thin pulse + saw third, half-bar */
    { .semi=12, .wave=W_PULSE, .cls=CLS_CHORD, .choke=CH_TOP, .fmode=F_LP,
      .gate12=11, .atk12=0, .sustain=0, .tau_pct=55, .fc0=7200, .fc1=2200,
      .damp=0.9f, .drive=1.3f, .width=0.18f, .noise=0.03f, .nlp=0.35f, .nhp=0.4f,
      .aux_semi=3, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.40f, .sub_level=0.22f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.30f, .level=0.553f,  /* 0.2.43 trim up */
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.8f, .evo_pan=0.6f, .burst=0 },
    /* 12 OCTARP: soft square 16ths alternating octaves + pulse fifth */
    { .semi=5, .wave=W_SQUARE, .cls=CLS_ARP, .choke=CH_TOP, .fmode=F_LP,
      .gate12=7, .atk12=0, .sustain=0, .tau_pct=55, .fc0=3000, .fc1=1300,
      .damp=1.0f, .drive=1.0f, .width=0.5f, .noise=0.0f, .nlp=0.3f, .nhp=0.3f,
      .aux_semi=7, .aux_wave=W_PULSE, .aux_detune=0, .aux_level=0.25f, .sub_level=0.10f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.334f,  /* 0.2.43 OCTARP centred */
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.8f, .evo_pan=0.6f, .burst=0 },
    /* 13 SNRROLL: drum fill -- bandpassed noise snare + square body +
     * sub, eighth-note roll accelerating into 32nds at the bar's end */
    { .semi=19, .wave=W_NOISE, .cls=CLS_PERC, .choke=CH_NONE, .fmode=F_BP,
      .gate12=9, .atk12=0, .sustain=0, .tau_pct=50, .fc0=1900, .fc1=1500,
      .damp=0.8f, .drive=1.2f, .width=0.5f, .noise=0.0f, .nlp=0.5f, .nhp=0.9f,
      .aux_semi=-7, .aux_wave=W_SQUARE, .aux_detune=0, .aux_level=0.35f, .sub_level=0.15f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.10f, .level=1.046f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.7f, .evo_pan=0.5f, .burst=0 },
    /* 14 TOMFILL: drum fill -- descending membrane toms + saw layer +
     * sub, eighth notes down the minor scale, extra hit at the end */
    { .semi=5, .wave=W_MEMB, .cls=CLS_PERC, .choke=CH_NONE, .fmode=F_LP,
      .gate12=15, .atk12=0, .sustain=0, .tau_pct=50, .fc0=1500, .fc1=420,
      .damp=1.0f, .drive=1.3f, .width=0.5f, .noise=0.10f, .nlp=0.12f, .nhp=0.1f,
      .aux_semi=0, .aux_wave=W_SAW, .aux_detune=0, .aux_level=0.30f, .sub_level=0.20f,
      .glide_from=7, .glide_ms=45,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.0f, .level=0.378f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.7f, .evo_pan=0.5f, .burst=0 },
    /* 15 HATFILL: drum fill -- highpassed noise hat bursts over a
     * pitched pulse layer (so the burst reads in the mix), half-bar */
    { .semi=24, .wave=W_NOISE, .cls=CLS_PERC, .choke=CH_TOP, .fmode=F_HP,
      .gate12=6, .atk12=0, .sustain=0, .tau_pct=45, .fc0=7000, .fc1=6000,
      .damp=1.1f, .drive=1.0f, .width=0.5f, .noise=0.0f, .nlp=0.5f, .nhp=0.9f,
      .aux_semi=-12, .aux_wave=W_PULSE, .aux_detune=0, .aux_level=0.28f, .sub_level=0.0f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=-0.15f, .level=0.234f,
      .lfo_hz=0, .lfo_depth=0, .evo_filter=0.9f, .evo_pan=0.6f, .burst=0 },
    /* 16 SWELL: saw fifth + pulse layer + sub, slow attack, whole bar */
    { .semi=12, .wave=W_SAW, .cls=CLS_CHORD, .choke=CH_NONE, .fmode=F_LP,
      .gate12=180, .atk12=48, .sustain=70, .tau_pct=90, .fc0=620, .fc1=2900,
      .damp=1.1f, .drive=1.0f, .width=0.5f, .noise=0.0f, .nlp=0.3f, .nhp=0.3f,
      .aux_semi=7, .aux_wave=W_PULSE, .aux_detune=0, .aux_level=0.50f, .sub_level=0.18f,
      .glide_from=0, .glide_ms=0,
      .fm_ratio=1, .fm_idx=0, .fm_tau_ms=30, .pan=0.20f, .level=0.141f,  /* 0.2.43 trim up */
      .lfo_hz=0.7f, .lfo_depth=0.06f, .evo_filter=0.9f, .evo_pan=0.4f, .burst=0 },
};

/* Each loop's hits in BAR coordinates: {offset in twelfths of a 16th,
 * semitones over the patch register, velocity %, gate %, pan x10}.
 * While the sequencer plays, a press is quantized to the nearest 16th
 * and the loop is rotated to the bar (oneshot_key): the first hit is
 * the pattern's next point, so STAB/PULSE always land on offbeats and
 * BACKCHD's accents on the backbeat, whenever the key goes down. A
 * tap plays one full cycle from that point (wrapping past the
 * barline, still in phase); holding repeats it evolving; throws fire
 * single hits. DARKCHD and SWELL are the long pads: they start at the
 * press instead of waiting for their bar point. */
#define OS_PAT_MAX 16
typedef struct { int16_t off12; int8_t semi, vel, gate_pct, pan10; } os_pat_hit_t;
#define H(step, semi, vel, gate, pan) { (step) * 12, semi, vel, gate, pan }
static const os_pat_hit_t OS_PATTERN[OS_NSOUNDS][OS_PAT_MAX] = {
    { H(0,0,100,100,0), H(3,0,62,70,0), H(6,0,82,85,0), H(10,-2,92,95,0),
      H(14,3,72,80,0) },                                                          /* SUBDUB */
    { H(0,0,100,100,0), H(4,0,92,95,0), H(8,0,100,100,0), H(12,0,94,95,0),
      H(14,0,88,90,0), H(15,7,96,90,1), { 15*12+6, 7, 104, 95, 0 } },             /* KICKFIL */
    { H(0,0,100,100,0), H(3,0,82,90,0), H(6,3,94,100,0), H(10,0,86,90,0),
      H(12,10,96,100,0), H(14,12,80,85,0) },                                      /* ACID */
    { H(0,0,100,100,0), H(2,0,78,85,0), H(5,1,90,95,0), H(7,0,84,90,0),
      H(10,8,92,100,0), H(13,7,80,90,0) },                                        /* ETHBASS */
    { H(2,0,100,100,0), H(6,0,96,100,0), H(7,3,54,60,2), H(10,0,100,100,0),
      H(14,0,96,100,0) },                                                         /* STAB offbeats */
    { H(0,0,100,100,0), H(8,-4,88,95,0) },                                        /* DARKCHD pad */
    { H(0,0,95,100,-2), H(1,3,72,90,-1), H(2,7,86,100,0), H(3,12,76,90,1),
      H(4,10,92,100,2), H(5,7,72,90,1), H(6,3,86,100,0), H(7,5,74,90,-1),
      H(8,0,95,100,-2), H(9,3,72,90,-1), H(10,7,86,100,0), H(11,15,80,90,1),
      H(12,12,94,100,2), H(13,10,74,90,1), H(14,7,86,100,0), H(15,3,72,90,-1) }, /* ARP */
    { H(0,0,96,100,0), H(3,1,84,90,1), H(6,7,92,100,2), H(8,8,87,95,1),
      H(11,12,94,100,0), H(14,10,82,90,-1) },                                     /* ETHARP */
    { H(0,0,100,100,0), H(4,7,86,90,1), H(7,3,92,95,0), H(10,7,70,80,1),
      H(12,10,96,100,-1) },                                                       /* PLUCK */
    { H(0,0,100,100,0), H(3,-2,90,90,1), H(6,0,72,80,0), H(8,3,96,100,-1),
      H(11,0,92,95,0) },                                                          /* HOOK */
    { H(2,0,100,100,0), H(4,3,58,65,1), H(6,0,96,100,0) },                       /* PULSE (half) */
    { H(0,0,92,100,-1), H(1,12,70,85,1), H(2,3,84,95,-1), H(3,12,70,85,1),
      H(4,7,90,100,-1), H(5,12,70,85,1), H(6,10,84,95,-1), H(7,12,74,85,1) },    /* OCTARP (half) */
    { H(0,0,52,80,-2), H(2,0,58,80,-1), H(4,0,64,85,0), H(6,0,70,85,1),
      H(8,0,76,90,-1), H(10,0,82,90,0), H(12,2,88,90,1), H(13,3,94,85,0),
      H(14,4,100,80,-1), { 14*12+6, 4, 96, 75, 0 }, H(15,5,104,80,1),
      { 15*12+6, 5, 108, 85, 0 } },                                               /* SNRROLL */
    { H(0,7,78,95,-3), H(2,5,84,95,-2), H(4,3,88,100,-1), H(6,0,92,100,0),
      H(8,-2,96,100,1), H(10,-5,100,105,2), H(12,-7,104,105,3), H(14,-10,108,110,3),
      H(15,-12,100,100,0) },                                                      /* TOMFILL */
    { H(0,0,96,100,0), { 6, 0, 62, 70, 1 }, H(1,3,78,85,0), H(2,0,96,100,-1),
      { 2*12+6, 3, 62, 70, 0 }, H(3,7,82,85,1), H(4,0,100,100,0), H(5,3,78,85,-1),
      H(6,7,92,95,0), { 6*12+6, 10, 70, 75, 1 }, H(7,12,104,100,0) },            /* HATFILL (half) */
    { H(0,0,100,100,0) },                                                         /* SWELL pad */
};
#undef H
static const uint8_t OS_PATTERN_N[OS_NSOUNDS] =
    {5, 7, 6, 6, 5, 2, 16, 6, 5, 5, 3, 8, 12, 9, 11, 1};
static const uint16_t OS_PATTERN_LEN12[OS_NSOUNDS] = /* loop period, twelfths */
    {192, 192, 192, 192, 192, 192, 192, 192, 192, 192, 96, 96, 192, 192, 96, 192};
/* the long pads start at the press; every other loop rotates to the bar */
static const uint8_t OS_PAD[OS_NSOUNDS] =
    {0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};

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
    s->last = 6;                    /* ARP until a white key says otherwise */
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
 * proxy level*env*atk; kick/bass-class hits (CH_BASS: SUBDUB, KICKFIL,
 * ACID, ETHBASS) are the groove's floor, so they are protected x4;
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
 * whatever the patch register (ACID sits on the fifth, ETHBASS on the
 * 2nd: adding root/fifth intervals to the patch note used to land on
 * the 2nd/6th); chord/arp/melodic throws move by scale degrees from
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
