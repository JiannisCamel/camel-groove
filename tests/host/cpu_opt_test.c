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
#include <math.h>
#include "synth3.h"
#include "kompania.h"
#include "oneshot.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL %s\n", msg); fails++; } } while (0)

/* 0.2.43: four stacked voices compensate 1/sqrt(4) and the chord
 * presets (1/2/7) trim x0.82, so these goldens are half (chord:
 * 0.41x) the 0.2.42 values -- intended, not drift. */
static const float GOLD_RMS[8] = {0.047262f, 0.061575f, 0.015664f, 0.045473f,
                                  0.024548f, 0.110352f, 0.068063f, 0.023562f};
static const float GOLD_PEAK[8] = {0.339179f, 0.308206f, 0.502933f, 0.390463f,
                                   0.667397f, 0.524883f, 0.569539f, 0.474371f};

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
    if (fails) {
        printf("cpu_opt: %d FAIL\n", fails);
        return 1;
    }
    printf("cpu_opt: ok (golden tolerance, guard caps)\n");
    return 0;
}
