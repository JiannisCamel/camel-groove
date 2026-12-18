/* SPDX-License-Identifier: GPL-3.0-only */
/* Kompania accompaniment: a chop sounds, is damped short by the palm, the
 * strum spreads the strings, level 0 is silent, and no instrument emits
 * non-finite or unbounded output. Instrument 2 (E-Guitar, draft breakbeat)
 * device 2A port: accents are strummed root+fifth power chords that
 * ring, plain notes palm-muted root chugs, one fixed amp. */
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
        /* Guitar is measured before the SYNTH 3 mixer seating (-level
         * on the breakbeat bus); allow its internal amp headroom here. */
        assert(peak(buf, 44100) > 0.02f && peak(buf, 44100) < 2.0f);
        assert(rms(buf, 4410) > 0.005f);                    /* the first 100 ms speak */
        if (instr < 2) {        /* acoustic palm; guitar accent rings (v14) */
            assert(rms(buf + 22050, 22050) < rms(buf, 4410) * 0.05f);
            assert(!kompania_active(&k));
        }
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
    /* the accent follows the strum but tapered (0.94 on the fifth):
     * the opening speaks at once, yet the fill-in still rises above
     * it -- a full 1.0 fifth failed this acoustic check */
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


    /* down/up balance at the same velocity: the tapered up accent
     * must not make the offbeat chop louder or much quieter than the
     * down chop, at any guard cap, on either instrument. Energy is
     * averaged over five chords (480 ms RMS each) so one excitation
     * noise draw cannot decide it. The baglamas cap-1 fifth alone
     * is inherently lighter than its root, hence the wider floor. */
    {
        static const uint8_t chords[5][3] = {
            {50, 53, 57}, {48, 52, 55}, {55, 58, 62}, {45, 49, 52}, {52, 56, 59}
        };
        int cap, up, c;
        /* acoustic instruments only: on the E-Guitar down/up are accent
         * vs chug by design, deliberately unbalanced (checked below) */
        for (instr = 0; instr < 2; instr++)
            for (cap = 1; cap <= 3; cap++) {
                double energy[2] = {0.0, 0.0};
                for (up = 0; up < 2; up++)
                    for (c = 0; c < 5; c++) {
                        float r;
                        kompania_init(&k);
                        kompania_set(&k, KOMP_INSTR, (uint8_t)instr);
                        kompania_voice_cap(&k, cap);
                        memset(buf, 0, sizeof buf);
                        kompania_chop(&k, chords[c], 0.82f, up);
                        kompania_render_add(&k, buf, 21168);
                        r = rms(buf, 21168);
                        energy[up] += (double)r * r;
                    }
                {
                    double ratio = sqrt(energy[1] / energy[0]);
                    assert(ratio < 1.08);
                    assert(ratio > (cap == 3 ? 0.92 : cap == 2 ? 0.88 : 0.75));
                }
            }
    }

    /* guard caps keep the strings the strum direction accents:
     * down cap1 root / cap2 root+third, up cap1 fifth / cap2 fifth+third */
    {
        static const int want[2][3][3] = {   /* [up][cap][voice] gate>0 */
            {{1,0,0},{1,1,0},{1,1,1}},
            {{0,0,1},{0,1,1},{1,1,1}},
        };
        int up, cap, v;
        for (up = 0; up < 2; up++)
            for (cap = 1; cap <= 3; cap++) {
                kompania_init(&k);
                kompania_voice_cap(&k, cap);
                kompania_chop(&k, chord, 0.95f, up);
                for (v = 0; v < KOMP_VOICES; v++)
                    assert((k.voice[v].gate_left > 0) == want[up][cap-1][v]);
            }
        /* guard stepping down mid-ring palms by the last direction */
        kompania_init(&k);
        kompania_chop(&k, chord, 0.95f, 1);          /* up: fifth leads */
        kompania_voice_cap(&k, 1);
        assert(k.voice[2].gate_left > 0 && k.voice[0].gate_left == 0 &&
               k.voice[1].gate_left == 0);
    }

    /* E-Guitar (instrument 2) full-rate common renderer (prototype
     * 2026-12-18): accent = root+fifth power chord that rings,
     * plain = palm-muted root chug. The chug is dead by 150 ms,
     * the accent still rings there. Same code host/emulator/device. */
    {
        float acc_tail, chug_tail, acc_crest[2];
        int i;
        for (i = 0; i < 2; i++) {           /* 0 = chug, 1 = accent */
            kompania_init(&k);
            kompania_set(&k, KOMP_INSTR, 2);
            assert(kompania_get(&k, KOMP_INSTR) == 2);
            memset(buf, 0, sizeof buf);
            kompania_guitar(&k, 50, i ? 0.95f : 0.72f, i ? 2 : 1, 0);
            assert(kompania_active(&k));
            kompania_render_add(&k, buf, 22050);
            assert(peak(buf, 22050) > 0.1f && peak(buf, 22050) < 2.0f);
            assert(rms(buf, 4410) > 0.02f);         /* speaks at once */
            if (i)
                acc_tail = rms(buf + 6615, 6615);   /* 150..300 ms */
            else
                chug_tail = rms(buf + 6615, 6615);
        }
        assert(chug_tail < acc_tail * 0.35f);       /* palm per note */

        /* dens/damp pots do NOT bend the guitar (one fixed amp):
         * same render at both pot ends */
        for (i = 0; i < 2; i++) {
            kompania_init(&k);
            kompania_set(&k, KOMP_INSTR, 2);
            kompania_set(&k, KOMP_DENS, i ? 127 : 0);
            kompania_set(&k, KOMP_DAMP, i ? 127 : 0);
            memset(buf, 0, sizeof buf);
            kompania_guitar(&k, 50, 0.95f, 1, 0);
            kompania_render_add(&k, buf, 4410);
            acc_crest[i] = rms(buf, 4410);
        }
        assert(acc_crest[1] == acc_crest[0]);

        /* cap 1: a power chord retains its root (the fifth is not
         * started, so it cannot steal/fade the root) and still speaks */
        kompania_init(&k);
        kompania_set(&k, KOMP_INSTR, 2);
        kompania_voice_cap(&k, 1);
        kompania_guitar(&k, 50, 0.95f, 2, 0);
        assert(kompania_active(&k));
        memset(buf, 0, sizeof buf);
        kompania_render_add(&k, buf, 4410);
        assert(rms(buf, 4410) > 0.02f);

        /* low register root (MIDI 36, longest full-rate line) speaks */
        kompania_init(&k);
        kompania_set(&k, KOMP_INSTR, 2);
        kompania_guitar(&k, 36, 0.9f, 2, 0);
        memset(buf, 0, sizeof buf);
        kompania_render_add(&k, buf, 22050);
        assert(peak(buf, 22050) > 0.1f && peak(buf, 22050) < 2.0f);
        assert(rms(buf, 4410) > 0.02f);

        /* chop delegates: down = accent, up = chug; level 0 silent */
        kompania_init(&k);
        kompania_set(&k, KOMP_INSTR, 2);
        kompania_chop(&k, chord, 0.9f, 0);
        assert(kompania_active(&k));
        kompania_init(&k);
        kompania_set(&k, KOMP_INSTR, 2);
        kompania_chop(&k, chord, 0.9f, 1);
        assert(kompania_active(&k));
        kompania_set(&k, KOMP_LEVEL, 0);
        memset(buf, 0, sizeof buf);
        kompania_guitar(&k, 50, 0.95f, 1, 0);
        kompania_render_add(&k, buf, 22050);
        assert(peak(buf, 22050) == 0.0f && !kompania_active(&k));
    }

    /* E-Guitar SYNTH 3 Edit knobs (2026-12-18, Jiannis: cutoff/reso/
     * ENV were dead on the Edit page because preset 8 bypasses
     * synth3_render): every knob must move the sound audibly, centre
     * + LEVEL 127 is the approved seating. Fresh state per render,
     * same chord; brightness = diff/rms. */
    {
        static float ref[22050];
        float r_centre, r_lo, r_hi, d_centre, d_lo, d_hi;
        int i;
        #define TONE_RENDER(c, r, e, m, l) do { \
            kompania_init(&k); \
            kompania_set(&k, KOMP_INSTR, 2); \
            kompania_guitar_tone(&k, c, r, e, m, l); \
            memset(buf, 0, sizeof buf); \
            kompania_guitar(&k, 40, 0.90f, 2, 0); \
            kompania_render_add(&k, buf, 22050); \
        } while (0)
        TONE_RENDER(64, 64, 64, 64, 127);
        memcpy(ref, buf, sizeof ref);
        r_centre = rms(buf, 22050);
        { double sd = 0; for (i = 1; i < 22050; i++) { double d = buf[i] - buf[i-1]; sd += d * d; } d_centre = (float)(sqrt(sd / 22049) / r_centre); }
        assert(r_centre > 0.1f);
        /* CUTOFF: closed is much darker/quieter, open brighter */
        TONE_RENDER(0, 64, 64, 64, 127); r_lo = rms(buf, 22050);
        { double sd = 0; for (i = 1; i < 22050; i++) { double d = buf[i] - buf[i-1]; sd += d * d; } d_lo = (float)(sqrt(sd / 22049) / r_lo); }
        TONE_RENDER(127, 64, 64, 64, 127); r_hi = rms(buf, 22050);
        { double sd = 0; for (i = 1; i < 22050; i++) { double d = buf[i] - buf[i-1]; sd += d * d; } d_hi = (float)(sqrt(sd / 22049) / r_hi); }
        assert(r_lo < r_centre * 0.6f && d_lo < d_centre * 0.4f);
        assert(d_hi > d_centre * 1.1f);
        /* RESO: peak grows with the knob */
        TONE_RENDER(64, 0, 64, 64, 127); r_lo = rms(buf, 22050);
        TONE_RENDER(64, 127, 64, 64, 127); r_hi = rms(buf, 22050);
        assert(r_lo < r_centre && r_hi > r_centre * 1.15f);
        /* ENV: both directions move the attack away from centre */
        TONE_RENDER(64, 64, 0, 64, 127);
        assert(memcmp(buf, ref, sizeof ref) != 0);
        assert(rms(buf, 4410) < rms(ref, 4410));
        TONE_RENDER(64, 64, 127, 64, 127);
        assert(memcmp(buf, ref, sizeof ref) != 0);
        assert(rms(buf, 4410) > rms(ref, 4410));
        /* MOD: drive -- cleaner/quieter down, hotter and more
         * compressed (lower crest) up */
        TONE_RENDER(64, 64, 64, 0, 127); r_lo = rms(buf, 22050);
        assert(r_lo < r_centre * 0.65f);
        assert(peak(buf, 22050) / r_lo > peak(ref, 22050) / r_centre);
        TONE_RENDER(64, 64, 64, 127, 127); r_hi = rms(buf, 22050);
        assert(peak(buf, 22050) / r_hi < peak(ref, 22050) / r_centre * 0.8f);
        /* LEVEL: seats the guitar, 0 is silent */
        TONE_RENDER(64, 64, 64, 64, 64);
        assert(rms(buf, 22050) > r_centre * 0.45f &&
               rms(buf, 22050) < r_centre * 0.55f);
        TONE_RENDER(64, 64, 64, 64, 0);
        assert(peak(buf, 22050) == 0.0f);
        #undef TONE_RENDER
    }

    puts("kompania: chop, strum, palm damp, level, pots, e-guitar, tone knobs OK");
    return 0;
}
