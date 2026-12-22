/* SPDX-License-Identifier: GPL-3.0-only */
/* 0.2.26 CPU pass: golden audio tolerance + guard voice caps.
 * The golden RMS/peak values were captured from the 0.2.25 code with
 * this exact render script (4 stacked notes, 0.5 s gate + 0.5 s
 * release). The control-rate coefficients and Chebyshev harmonics must
 * stay within 0.5% RMS / 1% peak of them -- same sound, less CPU.
 * 0.2.35: DUB PAD detune 14->8c and SWEET LINE Q 3.0->2.2 revoiced
 * (tuned/clean defaults), so presets 1/3 goldens recaptured.
 * 0.2.36: SYNTH 3 presets re-voiced by measurement (seated gains,
 * raised cutoffs, h4 added, true SVF g): all goldens recaptured.
 * 0.2.39: SYNTH 3 is a techno synthesizer bank (ACID LEAD/TECHNO
 * PAD/STAB/ACID LINE/TECHNO PLUCK/ROLLING BASS/TECHNO BASS/CHORD
 * STAB): all eight goldens recaptured.
 * 0.2.40: PolyBLEP saw/pulse + chord stacks + drive (child-organ
 * additive stack removed): all eight goldens recaptured. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "synth3.h"
#include "synthfm.h"
#include "kompania.h"
#include "oneshot.h"
#include "synthfm.h"
#include "pluck.h"
#include "fastmath.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s\n", msg); fails++; } } while (0)

/* 0.2.43: four stacked voices compensate 1/sqrt(4) and the chord
 * presets (1/2/7) trim x0.82, so these goldens are half (chord:
 * 0.41x) the 0.2.42 values -- intended, not drift. */
static const float GOLD_RMS[8] = {0.047262f, 0.061575f, 0.015664f, 0.045473f,
                                  0.024548f, 0.110352f, 0.068063f, 0.023562f};
static const float GOLD_PEAK[8] = {0.339179f, 0.308206f, 0.502933f, 0.390463f,
                                   0.667397f, 0.524883f, 0.569539f, 0.474371f};

/* ---- draft5 CPU optimisations vs the reference formulas they replaced,
 * computed here in the test: the rendered audio/buffers must stay
 * within a tight tolerance of the old maths, not merely within the
 * loose RMS/peak goldens above. ---- */

/* SynthFM clean basses: Clean Sub harmonics were three fm_sinf calls
 * (sin th, sin 2th, sin 3th), now identities from one sin/cos pair;
 * Dub Round's soft clip was a divide x/(1+0.55|x|), now rsqrt^2.
 * The reference below is the old formula in float with fm_sinf and
 * the same envelope/lowpass/gain staging as synthfm_render_clean,
 * so the tight tolerance isolates the identity/rsqrt change itself
 * (a double/libm reference would instead measure ~2e-4 of float
 * staging drift over 1 s, which predates the optimisation). */
static void check_clean_bass(int preset, const char *name, double tol)
{
    static float out[44100];
    synthfm_t s;
    float harm, bite, growl, inc, phase = 0, env = 0, lp = 0;
    float a_step, d_step, r_step;
    double max_diff = 0, sum_diff = 0;
    int stage = 1, i;
    synthfm_init(&s);
    synthfm_load_bass_preset(&s, preset);
    synthfm_note_on(&s, 36, 100);
    harm = (s.ratio - 0.5f) / 15.5f;
    bite = fm_sqrtf(s.index / 7.0f);
    growl = s.feedback / 0.8f;
    inc = s.voice[0].freq / SYNTHFM_SR;
    if (inc > 0.45f) inc = 0.45f;
    a_step = 1.0f / (s.attack * SYNTHFM_SR + 1.0f);
    d_step = 1.0f / (s.decay * SYNTHFM_SR + 1.0f);
    r_step = 1.0f / (s.release * SYNTHFM_SR + 1.0f);
    synthfm_render(&s, out, 22050);       /* 0.5 s gate + 0.5 s release */
    synthfm_all_off(&s);
    synthfm_render(&s, out + 22050, 22050);
    for (i = 0; i < 44100; i++) {
        float th, x, sample, ref;
        double diff;
        if (i < 22050) {
            if (stage == 1) {
                env += (1.0f - env) * a_step;
                if (env >= 0.9995f) { env = 1.0f; stage = 2; }
            } else if (stage == 2) {
                env += (s.sustain - env) * d_step;
                if (env <= s.sustain + 0.0005f) { env = s.sustain; stage = 3; }
            }
        } else {
            stage = 4;
            env -= env * r_step;
            if (env < 0.001f) { env = 0; stage = 0; }
        }
        if (!stage) {                     /* tail expired: silence */
            diff = fabs((double)out[i]);
            if (diff > max_diff) max_diff = diff;
            sum_diff += diff * diff;
            continue;
        }
        th = phase * 6.28318530718f;
        if (preset == 8) {                /* Clean Sub, old 3-sine form */
            x = fm_sinf(th) + harm * 0.55f * fm_sinf(2.0f * th) +
                harm * harm * 0.18f * fm_sinf(3.0f * th);
            x *= 0.92f / (1.0f + 0.30f * harm);
            lp += (x - lp) * (0.035f + bite * 0.10f);
            sample = lp * 1.12f;
        } else {                          /* Dub Round, old divide form */
            float dub_d = 1.0f + growl * 1.6f, dub_g = 1.0f + 0.35f * growl;
            x = fm_sinf(th) + (0.10f + 0.38f * harm) * env * fm_sinf(2.0f * th) +
                0.05f * fm_sinf(3.0f * th);
            x *= dub_d;
            x = x / (1.0f + 0.55f * fm_fabsf(x)) * dub_g;
            lp += (x - lp) * (0.022f + bite * 0.05f);
            sample = lp * 0.72f;
        }
        ref = sample * env * (100.0f / 127.0f) * s.volume;
        diff = fabs((double)out[i] - (double)ref);
        if (diff > max_diff) max_diff = diff;
        sum_diff += diff * diff;
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
    }
    printf("%s vs reference: max diff %.3g rms diff %.3g (tol %.3g)\n",
           name, max_diff, sqrt(sum_diff / 44100), tol);
    CHECK(max_diff < tol, "clean bass identity/rsqrt drift");
}

/* Excitation buffers: the sine burst at the fundamental was
 * burst_amp * fm_sinf(2pi*i/ni) per sample, now a float recurrence.
 * The recurrence's own sine error is NOT <1e-4 on long lines: the
 * audit measured up to ~0.00116 at ni=698 (the longest pluck line);
 * at ni=382 (the longest kompania line) it is ~0.0019. Scaled by
 * burst_amp (0.10 pluck / 0.15 kompania) and the excitation gain,
 * that is a few int16 LSB in the buffer (plus truncation) -- the
 * honest tolerances below, checked sample by
 * sample against the old formula with the same RNG stream, at the
 * lowest and highest MIDI notes (longest/shortest lines). */
static uint32_t rng_next_ref(uint32_t *r)
{
    uint32_t x = *r ? *r : 0x2545F491u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *r = x;
    return x;
}
static double clamp_ref(double x, double lo, double hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

static void check_pluck_excitation(int note)
{
    pluck_t p;
    uint32_t rng;
    double vel = 0.45 + 0.55 * (100.0 / 127.0);
    int v;
    pluck_init(&p);                       /* Bouzouki */
    rng = p.rng;
    pluck_note_on(&p, (uint8_t)note, 100, 0);
    for (v = 0; v < PLUCK_VOICES; v++) {
        double course_vel = 1.0, detune = 1.0, vel_v, blend, human, gain, prev = 0;
        float len_f;
        int ni, i, max_lsb = 0;
        uint32_t h;
        if (v) {                          /* second string of the course */
            h = rng_next_ref(&rng);
            course_vel = 0.94 + 0.06 * (double)(h >> 24) * (1.0 / 255.0);
            detune = 1.0012 + 0.0006 * (double)((h >> 16) & 0xFFu) * (1.0 / 255.0);
        }
        vel_v = vel * course_vel;
        h = rng_next_ref(&rng);           /* human pick stroke */
        human = 0.94 + 0.12 * (double)(h >> 24) * (1.0 / 255.0);
        blend = (pluck_preset_value(0, PLUCK_PICK) / 127.0) *
                (0.82 + 0.36 * vel_v) * human;
        if (blend > 1.0) blend = 1.0;
        len_f = (float)clamp_ref(PLUCK_SR / (pluck_line_hz((uint8_t)note) * detune) - 0.16,
                                 8.0, PLUCK_LINE - 2);
        ni = (int)len_f;
        gain = vel_v * 0.55 * (ni < 90 ? 1.35 : ni < 140 ? 1.18 : 1.0);
        for (i = 0; i < ni; i++) {
            double e = (double)(((int32_t)(rng_next_ref(&rng) >> 17) & 0x7FFF) - 16384) *
                       (1.0 / 16384.0);
            double x = e * (1.0 - blend) + (e - prev) * blend +
                       0.10 * sin(6.283185307179586 * i / ni);   /* old fm_sinf burst */
            int ref = (int)(clamp_ref(x * gain, -1.0, 1.0) * 32767.0);
            int d = abs((int)p.voice[v].line[i] - ref);
            if (d > max_lsb) max_lsb = d;
            prev = e;
        }
        printf("pluck excitation note %d voice %d ni %d: max buffer diff %d LSB (tol 4)\n",
               note, v, ni, max_lsb);
        CHECK(ni == (int)p.voice[v].len_f, "pluck excitation ni mismatch");
        CHECK(max_lsb <= 4, "pluck excitation recurrence drift");
    }
}

static void check_kompania_excitation(int note)
{
    kompania_t k;
    uint32_t rng;
    uint8_t notes[KOMP_VOICES];
    double vel = 0.35 + 0.55;             /* chop velocity 1.0 */
    int v;
    kompania_init(&k);                    /* Kithara: pick 0.25, burst 0.15 */
    rng = k.rng;
    notes[0] = notes[1] = notes[2] = (uint8_t)note;
    kompania_chop(&k, notes, 1.0f, 0);
    for (v = 0; v < KOMP_VOICES; v++) {
        double vel_v = vel * (v ? 0.85 : 1.0), gain = vel_v * 0.55, prev = 0;
        double f = 440.0 * pow(2.0, (note - 69) / 12.0);
        int ni = (int)clamp_ref(44100.0 / f - 0.22, 8.0, KOMP_LINE - 2);
        int i, max_lsb = 0;
        for (i = 0; i < ni; i++) {
            double e = (double)(((int32_t)(rng_next_ref(&rng) >> 17) & 0x7FFF) - 16384) *
                       (1.0 / 16384.0);
            double x = e * (1.0 - 0.25) + (e - prev) * 0.25 +
                       0.15 * sin(6.283185307179586 * i / ni);   /* old fm_sinf burst */
            int ref = (int)(clamp_ref(x * gain, -1.0, 1.0) * 32767.0);
            int d = abs((int)k.voice[v].line[i] - ref);
            if (d > max_lsb) max_lsb = d;
            prev = e;
        }
        printf("kompania excitation note %d voice %d ni %d: max buffer diff %d LSB (tol 6)\n",
               note, v, ni, max_lsb);
        CHECK(ni == (int)k.voice[v].len_f, "kompania excitation ni mismatch");
        CHECK(max_lsb <= 6, "kompania excitation recurrence drift");
    }
}

int main(void)
{
    static float acc[44100];
    int pr, i;
    for (pr = 0; pr < 8; pr++) {
        synth3_t s3;
        double sum = 0, peak = 0, rms;
        int got = 0;
        synth3_init(&s3);
        synth3_set(&s3, S3_PRESET, pr);
        synth3_note_on(&s3, 50, 1, 0);
        synth3_note_on(&s3, 54, 0, 0);
        synth3_note_on(&s3, 57, 0, 0);
        synth3_note_on(&s3, 62, 1, 0);
        while (got < 44100) {
            int n = 44100 - got > 256 ? 256 : 44100 - got;
            synth3_render(&s3, acc + got, n);
            got += n;
            if (got == 22050)
                synth3_all_off(&s3);
        }
        for (i = 0; i < 44100; i++) {
            double a = fabs((double)acc[i]);
            sum += (double)acc[i] * acc[i];
            if (a > peak) peak = a;
        }
        rms = sqrt(sum / 44100);
        printf("preset %d rms %.6f (gold %.6f) peak %.6f (gold %.6f)\n",
               pr, rms, GOLD_RMS[pr], peak, GOLD_PEAK[pr]);
        CHECK(fabs(rms - GOLD_RMS[pr]) < GOLD_RMS[pr] * 0.005, "synth3 rms drift");
        CHECK(fabs(peak - GOLD_PEAK[pr]) < GOLD_PEAK[pr] * 0.01, "synth3 peak drift");
    }
    /* guard caps: SYNTH 3 excess voices fast-release, new notes steal */
    {
        synth3_t s3;
        float buf[256];
        int sounding = 0, v;
        synth3_init(&s3);
        synth3_set(&s3, S3_PRESET, 1);          /* TECHNO PAD: long release */
        synth3_note_on(&s3, 50, 1, 0);
        synth3_note_on(&s3, 54, 0, 0);
        synth3_note_on(&s3, 57, 0, 0);
        synth3_note_on(&s3, 62, 0, 0);
        synth3_voice_cap(&s3, 2);
        for (i = 0; i < 200; i++)
            synth3_render(&s3, buf, 256);       /* ~1.16 s: guard fades done */
        for (v = 0; v < SYNTH3_VOICES; v++)
            if (s3.voice[v].active)
                sounding++;
        CHECK(sounding == 2, "synth3 cap leaves 2 voices");
        synth3_note_on(&s3, 65, 1, 0);          /* steals, does not add a 3rd */
        sounding = 0;
        for (v = 0; v < SYNTH3_VOICES; v++)
            if (s3.voice[v].active && s3.voice[v].stage != 5)
                sounding++;
        CHECK(sounding == 2, "synth3 cap steals past the cap");
        synth3_voice_cap(&s3, 4);
    }
    /* kompania cap: fewer strings per chop */
    {
        kompania_t kp;
        uint8_t notes[3] = {50, 54, 57};
        kompania_init(&kp);
        kompania_voice_cap(&kp, 1);
        kompania_chop(&kp, notes, 0.9f, 0);
        CHECK(kp.voice[0].active && kp.voice[0].gate_left > 0, "kompania root rings");
        CHECK(kp.voice[1].gate_left == 0 && kp.voice[2].gate_left == 0,
              "kompania excess strings palmed");
        kompania_voice_cap(&kp, 3);
    }
    /* one-shot cap: excess voices fade fast */
    {
        oneshot_t os;
        static float l[256], r[256], rev[256], dly[256];
        int snd, active = 0, v;
        oneshot_init(&os);
        for (snd = 0; snd < 16; snd += 4)
            oneshot_key(&os, snd, 1, 0, 5512, 0, 0, -1);   /* bar_pos: stopped (new one-shots) */
        oneshot_render_add(&os, l, r, rev, dly, 0.2f, 0.2f, 256);
        oneshot_voice_cap(&os, 1);
        for (v = 0; v < OS_VOICES; v++)
            if (os.voice[v].active && os.voice[v].env_k > 0.997f)
                active++;
        CHECK(active <= 1, "oneshot cap fades excess voices");
        oneshot_voice_cap(&os, 4);
    }
    /* draft5 identities/rsqrt/recurrence vs reference formulas */
    check_clean_bass(8, "Clean Sub", 1e-6);
    check_clean_bass(9, "Dub Round", 1e-5);
    check_pluck_excitation(0);            /* lowest note: longest line */
    check_pluck_excitation(127);          /* highest note: shortest line */
    check_kompania_excitation(0);
    check_kompania_excitation(127);
    /* guard tail shed (draft6 part C): ungated tails below the floor
     * end, gated voices and louder tails never do -- at any floor */
    {
        synth3_t s3;
        synthfm_t fm;
        synth3_init(&s3);
        synth3_note_on(&s3, 50, 1, 0);          /* gated, quiet env */
        synth3_note_on(&s3, 54, 0, 0);          /* ungated, quiet env */
        synth3_note_on(&s3, 57, 0, 0);          /* ungated, louder env */
        s3.voice[0].env = 0.005f;
        s3.voice[1].env = 0.005f; s3.voice[1].gate = 0;
        s3.voice[2].env = 0.020f; s3.voice[2].gate = 0;
        CHECK(synth3_shed_tails(&s3, 0.010f) == 1, "synth3 tail shed count");
        CHECK(s3.voice[0].active && s3.voice[0].gate,
              "synth3 gated voice shed");
        CHECK(!s3.voice[1].active, "synth3 quiet tail kept");
        CHECK(s3.voice[2].active, "synth3 louder tail shed early");
        CHECK(synth3_shed_tails(&s3, 0.056f) == 1 &&
              !s3.voice[2].active && s3.voice[0].active,
              "synth3 L3 floor still spares gated");
        synthfm_init(&fm);
        synthfm_note_on(&fm, 50, 100);
        synthfm_note_on(&fm, 54, 100);
        synthfm_note_on(&fm, 57, 100);
        fm.voice[0].env = 0.005f;               /* gated */
        fm.voice[1].env = 0.005f; fm.voice[1].gate = 0;
        fm.voice[2].env = 0.020f; fm.voice[2].gate = 0;
        CHECK(synthfm_shed_tails(&fm, 0.010f) == 1, "synthfm tail shed count");
        CHECK(fm.voice[0].active && fm.voice[0].gate,
              "synthfm gated voice shed");
        CHECK(!fm.voice[1].active && fm.voice[2].active,
              "synthfm tail floor wrong side");
        CHECK(synthfm_shed_tails(&fm, 0.0f) == 0, "synthfm zero floor sheds");
    }
    if (fails) {
        printf("cpu_opt: %d FAIL\n", fails);
        return 1;
    }
    printf("cpu_opt: ok (golden tolerance, guard caps, identity/rsqrt/recurrence vs reference)\n");
    return 0;
}
