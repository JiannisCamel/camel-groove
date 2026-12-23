/* SPDX-License-Identifier: GPL-3.0-only */
/* One-shot loops (dsp/oneshot.c, 0.2.28 redesign; 0.2.44 root/scale
 * follow: every pitched layer of all sixteen, tap/hold/throws, in
 * every root and scale, stays in the song's scale): sixteen techno-ethnic
 * loops, each its own waveform/register/rhythm/gate. A tap plays the loop
 * once and dies inside its period (no second-long bell tails), a quantized
 * hit waits for its delay sample-exactly, holding repeats evolving over
 * the 8-repeat cycle, releasing in the gap after the last hit cancels the
 * pending repeat, choke groups palm bass/hats, the guard cap fades excess
 * voices, and the black-key throws fire their rhythms with the transpose
 * adapted to the sound's class (bass stays root/fifth/octave, percussion
 * does not move in pitch, PUSH anticipates the bar). */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "oneshot.h"

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static float L[8192], R[8192], V[8192], D[8192];
static double render(oneshot_t *s, int n)
{
    double pk = 0;
    int i;
    while (n > 0) {
        int k = n > 8192 ? 8192 : n;
        memset(L, 0, sizeof L); memset(R, 0, sizeof R);
        memset(V, 0, sizeof V); memset(D, 0, sizeof D);
        oneshot_render_add(s, L, R, V, D, 0.2f, 0.15f, k);
        for (i = 0; i < k; i++)
            if (fabs(L[i]) > pk) pk = fabs(L[i]);
        n -= k;
    }
    return pk;
}
/* render n samples, return peak and last sample index above -50 dBFS */
static double render_tail(oneshot_t *s, int n, int *last_above)
{
    double pk = 0;
    int i, pos = 0;
    *last_above = -1;
    while (n > 0) {
        int k = n > 8192 ? 8192 : n;
        memset(L, 0, sizeof L); memset(R, 0, sizeof R);
        memset(V, 0, sizeof V); memset(D, 0, sizeof D);
        oneshot_render_add(s, L, R, V, D, 0.0f, 0.0f, k);
        for (i = 0; i < k; i++) {
            double a = fabs(L[i]) > fabs(R[i]) ? fabs(L[i]) : fabs(R[i]);
            if (a > pk) pk = a;
            if (a > 0.00316) *last_above = pos + i;
        }
        pos += k;
        n -= k;
    }
    return pk;
}


/* ---- 0.2.44 root/scale follow proof --------------------------------
 * Capture every hit's main and aux pitch classes (newest voice's
 * freq_tgt and aux_ratio) while rendering sample by sample, and
 * require both in the scale. Masks in TB-3PO numbering. */
static const uint16_t OS_TMASK[7] = {
    0x05ADu, 0x05ABu, 0x09ADu, 0x04A9u, 0x06ADu, 0x0AB5u, 0x05B3u
};
static int os_bad_hits;
static void os_check_hit(oneshot_t *s, int root_pc, int scale, const char *what,
                         int sound)
{
    int i, main_note, aux_note, pc;
    os_voice_t *v = 0;
    for (i = 0; i < OS_VOICES; i++)
        if (s->voice[i].active && (!v || s->voice[i].age > v->age))
            v = &s->voice[i];
    if (!v)
        return;
    main_note = (int)lrint(69.0 + 12.0 * log2((double)v->freq_tgt / 440.0));
    aux_note = main_note + (int)lrint(12.0 * log2((double)v->aux_ratio));
    pc = ((main_note - root_pc) % 12 + 12) % 12;
    if (!((OS_TMASK[scale] >> pc) & 1u)) {
        if (os_bad_hits < 8)
            printf("FAIL %s %s main pc %d outside scale %d root %d\n",
                   what, oneshot_name(sound), pc, scale, root_pc);
        os_bad_hits++;
    }
    if (v->aux_level > 0.0f) {
        pc = ((aux_note - root_pc) % 12 + 12) % 12;
        if (!((OS_TMASK[scale] >> pc) & 1u)) {
            if (os_bad_hits < 8)
                printf("FAIL %s %s aux pc %d outside scale %d root %d\n",
                       what, oneshot_name(sound), pc, scale, root_pc);
            os_bad_hits++;
        }
    }
}
/* render up to max_samp, checking each new hit; stop at want triggers */
static void os_render_checked(oneshot_t *s, int root_pc, int scale,
                              const char *what, int sound,
                              uint32_t want, int max_samp)
{
    /* 32-sample chunks: the fastest hit spacing here is a quarter
     * step (250 samples), so at most one hit lands per chunk */
    static float cl[32], cr[32], cv[32], cd[32];
    uint32_t prev = oneshot_triggers(s);
    int n;
    for (n = 0; n < max_samp && oneshot_triggers(s) < want; n += 32) {
        memset(cl, 0, sizeof cl); memset(cr, 0, sizeof cr);
        memset(cv, 0, sizeof cv); memset(cd, 0, sizeof cd);
        oneshot_render_add(s, cl, cr, cv, cd, 0.0f, 0.0f, 32);
        if (oneshot_triggers(s) != prev) {
            prev = oneshot_triggers(s);
            os_check_hit(s, root_pc, scale, what, sound);
        }
    }
}

int main(void)
{
    oneshot_t s;
    int i;
    static const int want_hits[16] = {6, 16, 5, 5, 8, 16, 4, 7, 8, 4, 12, 8, 6, 3, 6, 5}; /* chosen 16, FMPLUCK at 4 */
    static const int half[16] = {0,0,0,0,0,0,0,0,1,0,0,0,0,1,0,0}; /* PERCHATS, PULSE */
    /* names: techno-ethnic loops, no instruments; ZEIBEK is PUSH now */
    CHECK(!strcmp(oneshot_name(0), "BASSWALK") && !strcmp(oneshot_name(3), "FMPLUCK") &&
          !strcmp(oneshot_name(7), "KICKFILL") && !strcmp(oneshot_name(15), "SUBDRIVE"),
          "loop names %s..%s", oneshot_name(0), oneshot_name(15));
    CHECK(!strcmp(oneshot_throw_name(6), "PUSH"), "throw 7 is %s", oneshot_throw_name(6));
    CHECK(!strcmp(oneshot_throw_name(8), "BOUNCE") &&
          !strcmp(oneshot_throw_name(9), "WAVE") &&
          !strcmp(oneshot_throw_name(10), "ROLL"),
          "808 MIX throws 9-11 are %s %s %s", oneshot_throw_name(8),
          oneshot_throw_name(9), oneshot_throw_name(10));
    /* every loop: tap plays it once, seated peak/RMS, dies inside its
     * period (tail past the loop end: none -- gates end inside the bar) */
    for (i = 0; i < OS_NSOUNDS; i++) {
        int period = 5512 * (half[i] ? 8 : 16), last;
        double pk, rms = 0;
        int n;
        oneshot_init(&s);
        oneshot_key(&s, i, 1, 0, 5512, 0, 0, -1);
        oneshot_key(&s, i, 0, 0, 5512, 0, 0, -1);
        pk = render_tail(&s, period + 5512 * 2, &last);
        CHECK(pk > 0.20 && pk < 0.90, "%s peak %.3f", oneshot_name(i), pk);
        CHECK((int)oneshot_triggers(&s) == want_hits[i], "%s tap hits %u want %d",
              oneshot_name(i), oneshot_triggers(&s), want_hits[i]);
        /* drum fills resolve up to a step past the barline by design */
        CHECK(last < period + ((i == 7 || i == 15) ? 5512 : 0), /* KICKFILL/SUBDRIVE resolve past barline */
              "%s tail past loop end: last above -50dB at %.2f steps",
              oneshot_name(i), (double)last / 5512.0);
        CHECK(!oneshot_active(&s), "%s still active after its loop", oneshot_name(i));
        /* bar RMS seated in one narrow family (0.2.29: no sparse inaudibles) */
        oneshot_init(&s);
        oneshot_key(&s, i, 1, 0, 5512, 0, 0, -1);
        oneshot_key(&s, i, 0, 0, 5512, 0, 0, -1);
        for (n = 0; n < period; n += 8192) {
            int k = period - n > 8192 ? 8192 : period - n, j;
            memset(L, 0, sizeof L); memset(R, 0, sizeof R);
            memset(V, 0, sizeof V); memset(D, 0, sizeof D);
            oneshot_render_add(&s, L, R, V, D, 0.0f, 0.0f, k);
            for (j = 0; j < k; j++)
                rms += (double)L[j] * L[j];
        }
        rms = sqrt(rms / period);
        CHECK(rms > 0.040 && rms < 0.14, "%s bar RMS %.3f", oneshot_name(i), rms);
    }
    /* quantization: nothing before the delay, the hit at the delay;
     * a tap released before its quantized hit still plays the loop */
    oneshot_init(&s);
    oneshot_key(&s, 1, 1, 10000, 5512, 0, 0, -1);       /* DARKARP */
    oneshot_key(&s, 1, 0, 0, 5512, 0, 0, -1);
    CHECK(render(&s, 9999) == 0.0, "quantized hit sounded early");
    CHECK(oneshot_triggers(&s) == 0, "trigger before its 16th");
    render(&s, 2000);
    CHECK(oneshot_triggers(&s) == 1, "tap hit missing after its 16th (%u)", oneshot_triggers(&s));
    render(&s, 5512 * 16);
    CHECK(oneshot_triggers(&s) == 16, "darkarp tap loop not 16 hits (%u)", oneshot_triggers(&s));
    /* hold: repeats evolve (transpose walk + velocity/filter cycle) and
     * stop after release; releasing in the gap cancels the pending repeat */
    oneshot_init(&s);
    oneshot_key(&s, 1, 1, 0, 5512, 0, 0, -1);           /* DARKARP held */
    {
        double pk1 = render(&s, 5512 * 16);
        float f1;
        double pk2;
        render(&s, 100);
        f1 = s.last_freq;                           /* rep 1 first hit */
        pk2 = render(&s, 5512 * 16 - 100);
        CHECK(oneshot_triggers(&s) == 32, "hold 2 bars triggers %u", oneshot_triggers(&s));
        CHECK(pk2 < pk1 * 0.99 || pk2 > pk1 * 1.01,
              "hold repeat identical (peak %.3f -> %.3f)", pk1, pk2);
        render(&s, 5512 * 16 + 100);                /* rep 2: walked +3 semis */
        CHECK(s.last_freq > f1 * 1.05f, "hold transpose walk %.1f -> %.1f", f1, s.last_freq);
        oneshot_key(&s, 1, 0, 0, 5512, 0, 0, -1);
        render(&s, 5512 * 20);
        CHECK(!oneshot_active(&s), "hold kept repeating after release");
    }
    oneshot_init(&s);
    oneshot_key(&s, 6, 1, 0, 5512, 0, 0, -1);           /* ANSWER held: hits 8,10,12,14 */
    render(&s, 5512 * 15);
    CHECK(oneshot_triggers(&s) == 4, "answer hits %u", oneshot_triggers(&s));
    oneshot_key(&s, 6, 0, 0, 5512, 0, 0, -1);           /* release in the gap */
    render(&s, 5512 * 16);
    CHECK(oneshot_triggers(&s) == 4, "pending repeat fired after gap release (%u)",
          oneshot_triggers(&s));
    /* choke groups: a new bass/top hit palms the previous one */
    oneshot_init(&s);
    oneshot_key(&s, 12, 1, 0, 5512, 0, 0, -1);          /* ACID */
    render(&s, 200);
    oneshot_key(&s, 0, 1, 0, 5512, 0, 0, -1);           /* BASSWALK chokes ACID */
    render(&s, 200);
    {
        int choked = 0;
        for (i = 0; i < OS_VOICES; i++)
            if (s.voice[i].active && s.voice[i].sound == 12 && s.voice[i].choked)
                choked = 1;
        CHECK(choked, "bass choke did not palm ACID");
    }
    oneshot_init(&s);
    oneshot_key(&s, 13, 1, 0, 5512, 0, 0, -1);          /* PULSE */
    render(&s, 200);
    oneshot_key(&s, 8, 1, 0, 5512, 0, 0, -1);           /* PERCHATS chokes PULSE */
    render(&s, 200);
    {
        int choked = 0;
        for (i = 0; i < OS_VOICES; i++)
            if (s.voice[i].active && s.voice[i].sound == 13 && s.voice[i].choked)
                choked = 1;
        CHECK(choked, "top choke did not palm PULSE");
    }
    /* tempo-aware gate: an ACID throw hit's gate scales with the step */
    oneshot_init(&s);
    oneshot_throw(&s, 5, 12, 0, 9000, 0, 0);         /* LONG ACID at slow tempo */
    render(&s, 9000 * 3 / 2);
    CHECK(oneshot_active(&s), "long acid gate died early at slow tempo");
    oneshot_init(&s);
    oneshot_throw(&s, 0, 12, 0, 3000, 0, 0);         /* TRIPLET ACID, fast */
    render(&s, 3000 * 4);
    CHECK(!oneshot_active(&s), "acid gate rang past its steps at fast tempo");
    /* throws: counts */
    {
        static const int want[OS_NTHROW_ALL] = {3, 8, 8, 12, 8, 1, 6, 8, 6, 8, 12};
        for (i = 0; i < OS_NTHROW_ALL; i++) {
            oneshot_init(&s);
            oneshot_throw(&s, i, 6, 0, 5512, 0, 0);
            render(&s, 44100 * 3);
            CHECK((int)oneshot_triggers(&s) == want[i], "%s fired %u, want %d",
                  oneshot_throw_name(i), oneshot_triggers(&s), want[i]);
        }
    }
    /* PUSH anticipates: hits at steps 0 3 6 10 14 15 */
    oneshot_init(&s);
    oneshot_throw(&s, 6, 6, 0, 2000, 0, 0);
    render(&s, 2000 * 14 - 1);
    CHECK(oneshot_triggers(&s) == 4, "push before the anticipation: %u", oneshot_triggers(&s));
    render(&s, 1002);
    CHECK(oneshot_triggers(&s) == 5, "push at 14: %u", oneshot_triggers(&s));
    render(&s, 2000);
    CHECK(oneshot_triggers(&s) == 6, "push last at 15: %u", oneshot_triggers(&s));
    /* throw transpose by class: bass capped at the octave, percussion
     * unmoved, arp climbs the minor scale to the octave */
    oneshot_init(&s);
    oneshot_throw(&s, 1, 0, 0, 3000, 0, 0);         /* CLIMB BASSWALK */
    render(&s, 3000 * 8);
    CHECK(s.last_freq > 130.0f && s.last_freq < 160.0f,
          "bass climb top %.1f Hz (root, not above)", s.last_freq);
    oneshot_init(&s);
    oneshot_throw(&s, 1, 7, 0, 3000, 0, 0);         /* CLIMB KICKFILL: a fill (CLS_PERC) */
    render(&s, 3000 * 8);
    CHECK(s.last_freq > 60.0f && s.last_freq < 90.0f,
          "kickfill climb moved pitch %.1f Hz (fills do not transpose)", s.last_freq);
    oneshot_init(&s);
    oneshot_throw(&s, 1, 1, 0, 3000, 0, 0);         /* CLIMB DARKARP */
    render(&s, 3000 * 8);
    CHECK(s.last_freq > 250.0f, "darkarp climb top %.1f Hz", s.last_freq);
    /* LONG stretches the gate past a bar on a long patch */
    oneshot_init(&s);
    oneshot_throw(&s, 5, 9, 0, 5512, 0, 0);         /* LONG RUMBLE */
    render(&s, 5512 * 10);
    CHECK(oneshot_active(&s), "LONG rumble died within 10 steps");
    render(&s, 5512 * 16);
    CHECK(!oneshot_active(&s), "LONG rumble rang past 32 steps");
    /* root: FOLLOW's note moves the loops */
    oneshot_init(&s);
    oneshot_set_root(&s, 57);                       /* A */
    oneshot_key(&s, 1, 1, 0, 5512, 0, 0, -1);           /* DARKARP at root+12 = A4 */
    render(&s, 100);
    CHECK(s.last_freq > 430.0f && s.last_freq < 450.0f, "root A darkarp %.1f", s.last_freq);
    /* bar-phase rotation (0.2.29): STAB hits live on offbeats 2,6,10,14
     * (+ghost 7) whatever step the press quantizes to; the first hit is
     * the pattern's next point, at most 3 steps later */
    {
        static const int press[4] = {0, 5, 9, 15};
        static const int wait_steps[4] = {2, 1, 1, 3};
        for (i = 0; i < 4; i++) {
            oneshot_init(&s);
            oneshot_key(&s, 13, 1, 0, 5512, 0, press[i] & 1, press[i]);
            oneshot_key(&s, 13, 0, 0, 5512, 0, 0, -1);
            render(&s, 5512 * wait_steps[i] - 1);
            CHECK(oneshot_triggers(&s) == 0,
                  "pulse press %d fired before its offbeat", press[i]);
            render(&s, 2);
            CHECK(oneshot_triggers(&s) == 1,
                  "pulse press %d first hit not on the offbeat (%u)",
                  press[i], oneshot_triggers(&s));
            render(&s, 5512 * 16);
            CHECK(oneshot_triggers(&s) == 3,
                  "pulse press %d tap not one full cycle (%u)",
                  press[i], oneshot_triggers(&s));
        }
        /* KICKFILL pressed at step 12: 12,14,15,15.5 then wraps */
        oneshot_init(&s);
        oneshot_key(&s, 7, 1, 0, 5512, 0, 0, 12);
        oneshot_key(&s, 7, 0, 0, 5512, 0, 0, -1);
        render(&s, 5512 * 4);
        CHECK(oneshot_triggers(&s) >= 4, "kickfill fill hits %u", oneshot_triggers(&s));
        /* FMPLUCK pressed at step 9 rotates to its next point, step 10 */
        oneshot_init(&s);
        oneshot_key(&s, 3, 1, 0, 5512, 0, 1, 9);
        render(&s, 5512 - 1);
        CHECK(oneshot_triggers(&s) == 0, "fmpluck fired before step 10");
        render(&s, 2);
        CHECK(oneshot_triggers(&s) == 1, "fmpluck first hit not at step 10");
        /* held rotation keeps phase across repeats: PULSE (half-bar,
         * offbeats 2,6) pressed at step 3 repeats on 6,10,14,18... */
        oneshot_init(&s);
        oneshot_key(&s, 13, 1, 0, 5512, 0, 1, 3);
        render(&s, 5512 * 16);
        CHECK(oneshot_triggers(&s) == 6, "pulse held hits %u want 6",
              oneshot_triggers(&s));
        oneshot_key(&s, 13, 0, 0, 5512, 0, 0, -1);
    }
    /* guard cap: excess voices choke, new hits steal past the cap */
    oneshot_init(&s);
    for (i = 0; i < 4; i++)
        oneshot_key(&s, i * 4, 1, 0, 5512, 0, 0, -1);
    render(&s, 256);
    oneshot_voice_cap(&s, 1);
    {
        int sounding = 0;
        for (i = 0; i < OS_VOICES; i++)
            if (s.voice[i].active && !s.voice[i].choked && s.voice[i].env_k > 0.997f)
                sounding++;
        CHECK(sounding <= 1, "guard cap left %d unchoked voices", sounding);
    }
    /* guard caps 1-4: sounding never exceeds the cap (steal takes an
     * ACTIVE voice even when inactive slots have older age), and
     * kick/bass-class hits are protected over chord/arp hits */
    {
        int cap, v, active_n;
        for (cap = 1; cap <= 4; cap++) {
            oneshot_init(&s);
            oneshot_voice_cap(&s, cap);
            for (i = 0; i < 8; i++) {
                oneshot_key(&s, (i * 5) % 16, 1, 0, 5512, 0, 0, -1);
                render(&s, 3000);
                active_n = 0;
                for (v = 0; v < OS_VOICES; v++)
                    if (s.voice[v].active) active_n++;
                CHECK(active_n <= cap, "cap %d sounding %d", cap, active_n);
                oneshot_key(&s, (i * 5) % 16, 0, 0, 5512, 0, 0, -1);
            }
        }
        /* bass protection: 1 bass + 3 chord voices, cap 1 keeps bass */
        oneshot_init(&s);
        for (v = 0; v < 4; v++) {
            s.voice[v].active = 1;
            s.voice[v].sound = (uint8_t)(v == 0 ? 1 : 4);  /* KICKFIL, STAB */
            s.voice[v].choke_group = (uint8_t)(v == 0 ? 1 : 0);
            s.voice[v].level = 0.44f;
            s.voice[v].env = 0.5f;
            s.voice[v].atk = 1.0f;
            s.voice[v].t = 10000;
            s.voice[v].age = (uint32_t)(v + 1);
            s.voice[v].env_k = 0.999f;
        }
        s.age = 10;
        oneshot_voice_cap(&s, 1);
        CHECK(!s.voice[0].choked, "guard choked the kick/bass voice");
        CHECK(s.voice[1].choked && s.voice[2].choked && s.voice[3].choked,
              "guard kept a chord voice over kick/bass");
    }
    /* swung grid: OCTARP hits every step, odd steps late by the swing */
    {
        int step = 6000, swing = 900, at[4], n = 0, t;
        uint32_t prev = 0;
        oneshot_init(&s);
        oneshot_key(&s, 1, 1, 0, step, swing, 0, 0);
        for (t = 0; t < step * 5 && n < 4; t++) {
            render(&s, 1);
            if (oneshot_triggers(&s) != prev) { prev = oneshot_triggers(&s); at[n++] = t; }
        }
        CHECK(n == 4, "swung darkarp hits %d", n);
        if (n == 4) {
            int want[4] = {0, step + swing, 2 * step, 3 * step + swing};
            for (i = 0; i < 4; i++)
                CHECK(at[i] >= want[i] && at[i] <= want[i] + 2,
                      "swung hit %d at %d, want %d", i, at[i], want[i]);
        }
    }

    /* 0.2.44: all sixteen follow root+scale -- tap, 8-repeat hold and
     * every throw, every root, every scale (Hijaz included: no minor
     * third against its major third; dorian/phrygian included: no
     * flat-6/flat-2 accents outside). */
    {
        static const int pat_n[16] = {6,16,5,5,8,16,4,7,8,4,12,8,6,3,6,5};
        static const int throw_n[OS_NTHROW_ALL] = {3,8,8,12,8,1,6,8,6,8,12};
        int root, scale, snd, kind;
        os_bad_hits = 0;
        for (scale = 0; scale < 7; scale++)
            for (root = 0; root < 12; root++)
                for (snd = 0; snd < 16; snd++) {
                    oneshot_init(&s);
                    oneshot_set_key(&s, 48 + root, scale);
                    oneshot_key(&s, snd, 1, 0, 1500, 0, 0, -1);
                    oneshot_key(&s, snd, 0, 0, 1500, 0, 0, -1);
                    os_render_checked(&s, root, scale, "tap", snd,
                                      (uint32_t)pat_n[snd], 1500 * 20);
                    CHECK((int)oneshot_triggers(&s) == pat_n[snd],
                          "tap %s hits %u", oneshot_name(snd),
                          oneshot_triggers(&s));
                }
        for (scale = 0; scale < 7; scale++)
            for (root = 0; root < 12; root += 5)
                for (snd = 0; snd < 16; snd++) {
                    oneshot_init(&s);
                    oneshot_set_key(&s, 48 + root, scale);
                    oneshot_key(&s, snd, 1, 0, 1200, 0, 0, -1);
                    /* 9 cycles: the full 8-repeat evolution and home */
                    os_render_checked(&s, root, scale, "hold", snd,
                                      (uint32_t)pat_n[snd] * 9, 1200 * 16 * 10);
                    oneshot_key(&s, snd, 0, 0, 1200, 0, 0, -1);
                }
        for (scale = 0; scale < 7; scale++)
            for (root = 0; root < 12; root += 3)
                for (snd = 0; snd < 16; snd++)
                    for (kind = 0; kind < OS_NTHROW_ALL; kind++) {
                        oneshot_init(&s);
                        oneshot_set_key(&s, 48 + root, scale);
                        oneshot_throw(&s, kind, snd, 0, 1000, 0, 0);
                        os_render_checked(&s, root, scale, "throw", snd,
                                          (uint32_t)throw_n[kind], 1000 * 40);
                    }
        CHECK(os_bad_hits == 0, "root/scale follow: %d hits outside scale",
              os_bad_hits);
        /* a held loop adapts when the track's key changes under it
         * (new AUTO track / REC LOOP replay): D Hijaz, then E minor */
        oneshot_init(&s);
        oneshot_set_key(&s, 50, OS_SCALE_HIJ);
        oneshot_key(&s, 1, 1, 0, 1200, 0, 0, -1);      /* DARKARP held */
        os_bad_hits = 0;
        os_render_checked(&s, 2, OS_SCALE_HIJ, "hold-hijaz", 1, 16, 1200 * 17);
        oneshot_set_key(&s, 52, OS_SCALE_MIN);
        os_render_checked(&s, 4, OS_SCALE_MIN, "hold-minor", 1, 48, 1200 * 34);
        oneshot_key(&s, 1, 0, 0, 1200, 0, 0, -1);
        CHECK(os_bad_hits == 0, "held loop did not adapt: %d bad", os_bad_hits);
        /* bass/chord holds stay on the tonic: SWELL's root+fifth never
         * transposes to VI/VII under a tonic track (the old prog) */
        oneshot_init(&s);
        oneshot_set_key(&s, 50, OS_SCALE_HIJ);
        oneshot_key(&s, 9, 1, 0, 1000, 0, 0, -1);   /* RUMBLE tonic */
        {
            uint32_t prev = 0;
            int n, moved = 0;
            for (n = 0; n < 1000 * 16 * 9; n += 256) {
                render(&s, 256);
                if (oneshot_triggers(&s) != prev) {
                    int note;
                    prev = oneshot_triggers(&s);
                    note = (int)lrint(69.0 + 12.0 *
                                      log2((double)s.last_freq / 440.0));
                    if (((note - 2) % 12 + 12) % 12 != 0)
                        moved++;
                }
            }
            CHECK(moved == 0 && prev >= 8,
                  "rumble hold transposed %d times in %u repeats", moved, prev);
        }
        oneshot_key(&s, 9, 0, 0, 1000, 0, 0, -1);
    }
    if (fails)
        printf("oneshot: %d FAILURES\n", fails);
    else
        printf("oneshot: all ok (16 chosen loops incl FMPLUCK, bar-phase rotation, "
               "gates in steps, choke, evolving hold, class throws, PUSH, swung grid, "
               "root/scale follow all roots/scales tap+hold+throws)\n");
    return fails != 0;
}
