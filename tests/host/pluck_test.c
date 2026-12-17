/* SPDX-License-Identifier: GPL-3.0-only */
/* Plucked strings: every instrument is in tune, rings and then dies, the
 * release is silent, and nothing clips or goes non-finite. */
#include <stdio.h>
#include <math.h>
#include "firmware/src/dsp/pluck.h"

static int finite_block(const float *b, int n)
{
    int i;
    for (i = 0; i < n; i++)
        if (!isfinite(b[i]) || fabsf(b[i]) > 1.0f)
            return 0;
    return 1;
}

/* the sounded pitch by autocorrelation (zero crossings count the harmonics,
 * not the fundamental, on a bright pluck) */
static float pitch_hz(const float *b, int n)
{
    int lag, best_lag = 0;
    float best = 0.0f;
    for (lag = 37; lag <= 1100 && lag < n / 2; lag++) {
        float c = 0.0f, e = 0.0f;
        int i;
        for (i = 0; i + lag < n; i += 4) {
            c += b[i] * b[i + lag];
            e += b[i] * b[i];
        }
        if (e > 0.0f)
            c /= e;
        if (c > best) {
            best = c;
            best_lag = lag;
        }
    }
    return best_lag ? 44100.0f / (float)best_lag : 0.0f;
}

static float peak(const float *b, int n)
{
    float p = 0.0f;
    int i;
    for (i = 0; i < n; i++)
        if (fabsf(b[i]) > p)
            p = fabsf(b[i]);
    return p;
}

static float rms(const float *b, int n)
{
    double s = 0.0;
    int i;
    for (i = 0; i < n; i++)
        s += (double)b[i] * (double)b[i];
    return (float)sqrt(s / (double)n);
}

int main(void)
{
    pluck_t s;
    float b[4096];
    int i, inst, note;
    pluck_init(&s);
    if (pluck_instrument_count() != PLUCK_INSTRUMENTS)
        return 1;
    for (i = 0; i < PLUCK_INSTRUMENTS; i++)
        if (!pluck_instrument_name(i)[0])
            return 2;
    if (pluck_instrument_name(99)[0])
        return 3;
    /* every instrument, three notes: in tune, audible, decaying, finite */
    for (inst = 0; inst < PLUCK_INSTRUMENTS; inst++) {
        for (note = 50; note <= 74; note += 12) {
            float f0, p0;
            pluck_load_instrument(&s, inst);
            pluck_note_on(&s, (uint8_t)note, 110, 0);
            pluck_render(&s, b, 4096);
            if (!finite_block(b, 4096))
                return 4;
            p0 = peak(b, 4096);
            if (p0 < 0.03f) {
                printf("pluck: inst %d note %d: attack peak %.4f < 0.03\n",
                       inst, note, p0);
                return 5;               /* the pluck must be heard */
            }
            /* the pitch, measured after the attack has settled */
            pluck_render(&s, b, 4096);
            f0 = pitch_hz(b + 1024, 2048);
            {
                float want = pluck_line_hz((uint8_t)note);
                /* the transposed note, within a semitone (the double course
                 * beats, so the crossing count is approximate) */
                if (inst == 1 || inst == 2)
                    want *= 2.0f;
                if (inst == 3)
                    want *= 0.5f;
                if (inst == 4 && f0 < want * 0.94f)
                    want *= 0.5f;   /* E-Guitar power chord root+fifth:
                                     * autocorrelation may lock to the
                                     * subharmonic of the pair */
                if (f0 < want * 0.94f || f0 > want * 1.06f) {
                    printf("pluck: inst %d note %d: pitch %.1f Hz, want %.1f Hz\n",
                           inst, note, f0, want);
                    return 6;
                }
            }
            /* the decay: a real plucked string dies in 0.1-3 s (faster up high).
             * Measure T20 on the RMS (the peak collapses with the harmonics in
             * the first 100 ms; the RMS follows the string's energy). */
            {
                float r0 = rms(b, 4096), t20 = -1.0f;
                int w;
                for (w = 0; w < 20; w++) {
                    float rw;
                    pluck_render(&s, b, 4096);
                    rw = rms(b, 4096);
                    if (t20 < 0.0f && rw < r0 * 0.1f)
                        t20 = (float)(w + 1) * 4096.0f / 44100.0f;
                }
                if (t20 < 0.1f || t20 > 3.0f) {
                    printf("pluck: inst %d note %d: T20 %.2f s (rms %.4f)\n",
                           inst, note, t20, r0);
                    return 7;
                }
            }
            if (!finite_block(b, 4096))
                return 8;
            pluck_note_off(&s, (uint8_t)note);
            for (i = 0; i < 20; i++)
                pluck_render(&s, b, 4096);
            if (peak(b, 4096) > 0.001f)
                return 9;               /* the release must end in silence */
            if (s.voice[0].active || s.voice[1].active)
                return 10;
        }
    }
    /* a slide glides without a new pluck: the pitch moves, the string rings on */
    pluck_load_instrument(&s, 0);
    pluck_note_on(&s, 62, 110, 0);
    pluck_render(&s, b, 2048);
    pluck_note_on(&s, 67, 110, 1);
    pluck_render(&s, b, 4096);
    if (!finite_block(b, 4096) || peak(b, 4096) < 0.02f)
        return 11;
    /* a stolen note never clicks: the peak stays bounded across the steal */
    pluck_note_on(&s, 50, 127, 0);
    pluck_render(&s, b, 512);
    pluck_note_on(&s, 74, 127, 0);
    pluck_render(&s, b, 4096);
    if (!finite_block(b, 4096))
        return 12;
    pluck_all_off(&s);
    for (i = 0; i < 20; i++)
        pluck_render(&s, b, 4096);
    if (s.voice[0].active || s.voice[1].active)
        return 13;
    /* the pots round-trip */
    pluck_set(&s, PLUCK_BODY, 127);
    pluck_set(&s, PLUCK_PICK, 0);
    if (pluck_get(&s, PLUCK_BODY) < 126 || pluck_get(&s, PLUCK_PICK) > 1)
        return 14;
    pluck_note_on(&s, 127, 127, 0);
    pluck_render(&s, b, 1024);
    if (!finite_block(b, 1024))
        return 15;
    puts("pluck: ok (4 instruments, tuning, decay, release, slide, steal, bounds)");
    return 0;
}
