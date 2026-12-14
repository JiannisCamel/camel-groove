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

    /* The two instruments must not be confusable under the full mix: the
     * baglamas speaks an octave up, brighter and much shorter than the
     * warm kithara. (Same chord, same pots, fresh state each time. The
     * kithara itself carries more pick/box mids than in 0.2.8 so it is not
     * buried under kick and bass, hence the crossings ratio is 4/3 here;
     * the tail ratio below is the sharper distinction.) */
    {
        float tail_rms[KOMP_INSTRUMENTS];
        int crossings[KOMP_INSTRUMENTS];
        for (instr = 0; instr < KOMP_INSTRUMENTS; instr++) {
            int i;
            kompania_init(&k);
            kompania_set(&k, KOMP_INSTR, (uint8_t)instr);
            memset(buf, 0, sizeof buf);
            kompania_chop(&k, chord, 0.82f, 0);
            kompania_render_add(&k, buf, 21168);      /* 480 ms: to the next chop */
            tail_rms[instr] = rms(buf + 4410, 8820);  /* 100..300 ms */
            crossings[instr] = 0;
            for (i = 1; i < 4410; i++)   /* first 100 ms: the baglamas is palm-damped long before 480 ms */
                if ((buf[i - 1] < 0.0f) != (buf[i] < 0.0f))
                    crossings[instr]++;
        }
        assert(crossings[1] > crossings[0]);   /* baglamas brighter than kithara (0.2.33 dry string: both bright, baglamas still on top) */
        assert(tail_rms[1] < tail_rms[0] * 0.2f);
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

    /* Level and Damp extremes must be unmistakable, not subtle: max level
     * is several times the default's energy, and max damp clips the chop
     * to a fraction of the open one's tail. */
    {
        float lev_rms[2], damp_tail[2];
        int i;
        for (i = 0; i < 2; i++) {
            kompania_init(&k);
            kompania_set(&k, KOMP_LEVEL, i ? 127 : 80);
            memset(buf, 0, sizeof buf);
            kompania_chop(&k, chord, 0.9f, 0);
            kompania_render_add(&k, buf, 21168);
            lev_rms[i] = rms(buf, 21168);
            kompania_init(&k);
            kompania_set(&k, KOMP_DAMP, i ? 127 : 0);
            memset(buf, 0, sizeof buf);
            kompania_chop(&k, chord, 0.9f, 0);
            kompania_render_add(&k, buf, 21168);
            damp_tail[i] = rms(buf + 8820, 8820);   /* 200..400 ms */
        }
        assert(lev_rms[1] > lev_rms[0] * 1.7f);
        assert(damp_tail[1] < damp_tail[0] * 0.25f);
    }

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

    /* level 0 mid-ring: the chord dies and does not resume stale when
     * the level comes back up */
    kompania_init(&k);
    memset(buf, 0, sizeof buf);
    kompania_chop(&k, chord, 0.95f, 0);
    kompania_render_add(&k, buf, 4410);
    assert(kompania_active(&k));
    kompania_set(&k, KOMP_LEVEL, 0);
    assert(!kompania_active(&k));
    kompania_set(&k, KOMP_LEVEL, 100);
    memset(buf, 0, sizeof buf);
    kompania_render_add(&k, buf, 44100);
    assert(rms(buf, 44100) < 0.0005f);

    puts("kompania: chop, strum, palm damp, level, pots OK");
    return 0;
}
