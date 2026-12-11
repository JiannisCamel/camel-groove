/* SPDX-License-Identifier: GPL-3.0-only */
/* Kompania accompaniment: a chop sounds, is damped short by the palm, the
 * strum spreads the strings, level 0 is silent, and nothing clips or goes
 * non-finite on either instrument. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "firmware/src/dsp/kompania.h"

static float buf[44100];

static float peak(const float *b, int n)
{
    float m = 0.0f;
    int i;
    for (i = 0; i < n; i++)
        if (fabsf(b[i]) > m)
            m = fabsf(b[i]);
    return m;
}

static float rms(const float *b, int n)
{
    double s = 0.0;
    int i;
    for (i = 0; i < n; i++)
        s += (double)b[i] * b[i];
    return (float)sqrt(s / n);
}

int main(void)
{
    kompania_t k;
    static const uint8_t chord[3] = {50, 53, 57};   /* D minor: the hijaz i on D */
    int instr;

    for (instr = 0; instr < KOMP_INSTRUMENTS; instr++) {
        kompania_init(&k);
        kompania_set(&k, KOMP_INSTR, (uint8_t)instr);
        assert(kompania_get(&k, KOMP_INSTR) == instr);
        assert(!kompania_active(&k));
        memset(buf, 0, sizeof buf);
        kompania_chop(&k, chord, 0.95f, 0);
        assert(kompania_active(&k));
        kompania_render_add(&k, buf, 44100);
        /* audible, finite, no clip; the palm damps it well inside a second */
        assert(peak(buf, 44100) > 0.02f && peak(buf, 44100) < 1.0f);
        assert(rms(buf, 4410) > 0.005f);                    /* the first 100 ms speak */
        assert(rms(buf + 22050, 22050) < rms(buf, 4410) * 0.05f);
        assert(!kompania_active(&k));
    }

    /* the strum: an up-strum's first string is the top note, so the very
     * first samples carry only it; a down-strum starts on the root. Both
     * speak at once (no silent gap), the chord fills in over ~10 ms. */
    kompania_init(&k);
    memset(buf, 0, sizeof buf);
    kompania_chop(&k, chord, 0.95f, 1);
    kompania_render_add(&k, buf, 4410);
    assert(peak(buf, 200) > 0.001f);
    assert(rms(buf + 1000, 3410) > rms(buf, 200));

    /* level 0: silent, and a chop does not even start */
    kompania_init(&k);
    kompania_set(&k, KOMP_LEVEL, 0);
    memset(buf, 0, sizeof buf);
    kompania_chop(&k, chord, 0.95f, 0);
    kompania_render_add(&k, buf, 44100);
    assert(peak(buf, 44100) == 0.0f);
    assert(!kompania_active(&k));

    /* pots round-trip */
    kompania_init(&k);
    kompania_set(&k, KOMP_LEVEL, 80);
    kompania_set(&k, KOMP_DENS, 96);
    kompania_set(&k, KOMP_DAMP, 32);
    assert(kompania_get(&k, KOMP_LEVEL) == 80);
    assert(kompania_get(&k, KOMP_DENS) == 96);
    assert(kompania_get(&k, KOMP_DAMP) == 32);

    /* all_off: the palm comes down, silence follows quickly */
    kompania_init(&k);
    memset(buf, 0, sizeof buf);
    kompania_chop(&k, chord, 0.95f, 0);
    kompania_render_add(&k, buf, 4410);
    kompania_all_off(&k);
    memset(buf, 0, sizeof buf);
    kompania_render_add(&k, buf, 44100);
    assert(rms(buf + 22050, 22050) < 0.0005f);
    assert(!kompania_active(&k));

    puts("kompania: chop, strum, palm damp, level, pots OK");
    return 0;
}
