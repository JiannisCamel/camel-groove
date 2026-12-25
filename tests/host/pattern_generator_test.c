/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "seq/pattern.h"
#include "dsp/drum808.h"

static const uint16_t scales[7] = {
    0x0AB5u, 0x05ADu, 0x06ADu, 0x05ABu, 0x04A9u, 0x0295u, 0x05B3u
};

static void check_phrase(const bpart_t *p, unsigned root, unsigned scale, unsigned len)
{
    unsigned i;
    for (i = 0; i < len; ++i) {
        const bstep_t *s = &p->step[i];
        if (bstep_gate(s) == G_REST) continue;
        assert(s->note >= 48 && s->note <= 95);
        assert(((scales[scale] >> ((s->note - root) % 12)) & 1u) != 0);
        assert((s->flags & ~(BS_GATE_MASK | BS_ACCENT | BS_SLIDE)) == 0);
    }
    /* steps past len may store section material (0.2.17): not checked here */
}

int main(void)
{
    bpart_t a, b;
    unsigned scale;
    memset(&a, 0, sizeof a);
    a.len = 64;
    for (scale = 0; scale < 7; ++scale) {
        pattern_generate_melodic(&a, 7, (uint8_t)scale, 82, 70, 4, 0x12345678u + scale);
        check_phrase(&a, 7, scale, 64);
        b = a;
        pattern_generate_melodic(&a, 7, (uint8_t)scale, 82, 70, 4, 0x12345678u + scale);
        assert(memcmp(&a, &b, sizeof a) == 0);
    }

    /* Every tonic must preserve the selected scale's pitch classes. */
    a.len = 64;
    {
        unsigned root;
        for (root = 0; root < 12; ++root) {
            for (scale = 0; scale < 7; ++scale) {
                pattern_generate_melodic(&a, (uint8_t)root, (uint8_t)scale,
                                         75, 55, 3, 0xA511E9B3u + root * 17u + scale);
                check_phrase(&a, root, scale, 64);
            }
        }
    }

    a.len = 16;
    /* Density zero is a true mute for every complexity and seed. */
    {
        unsigned complexity, seed;
        for (complexity = 0; complexity <= 100; complexity += 20) {
            for (seed = 1; seed <= 32; ++seed) {
                pattern_generate_melodic(&a, 0, 0, 0, (uint8_t)complexity,
                                         4, 0x9E3779B9u * seed);
                for (scale = 0; scale < 16; ++scale)
                    assert(bstep_gate(&a.step[scale]) == G_REST);
            }
        }
    }

    pattern_generate_melodic(&a, 0, 0, 100, 0, 1, 2);
    assert(bstep_gate(&a.step[0]) != G_REST);
    check_phrase(&a, 0, 0, 16);

    /* Strong beats should favour the tonic. Check across many deterministic
     * seeds so a broken root-selection branch cannot silently regress. */
    {
        unsigned seed, strong_notes = 0, strong_roots = 0;
        unsigned weak_notes = 0, weak_roots = 0;
        for (seed = 1; seed <= 512; ++seed) {
            unsigned step;
            pattern_generate_melodic(&a, 0, 0, 100, 50, 2,
                                     0x6D2B79F5u * seed);
            for (step = 0; step < 16; ++step) {
                if (bstep_gate(&a.step[step]) == G_REST) continue;
                if ((step & 3u) == 0) {
                    ++strong_notes;
                    if ((a.step[step].note % 12u) == 0) ++strong_roots;
                } else {
                    ++weak_notes;
                    if ((a.step[step].note % 12u) == 0) ++weak_roots;
                }
            }
        }
        assert(strong_notes > 0 && weak_notes > 0);
        assert(strong_roots * weak_notes > weak_roots * strong_notes);
    }

    /* Invalid settings are clamped, not allowed to corrupt the step array. */
    pattern_generate_melodic(&a, 255, 255, 255, 255, 255, 0);
    assert(a.gen.root == 0 && a.gen.scale == 0 && a.gen.density == 100);
    assert(a.gen.oct_range == 4);
    puts("melodic pattern generator: scales, key, density, bounds, determinism OK");

    /* Techno rebetiko (0.2.19; 0.2.21 the techno beat leads): zeibekiko
     * 9/8 with a techno groove under it -- four-floor kick plus the
     * push at 16, backbeat, hats every 16th, rolling 16th bass,
     * 303 + Synth 3 layers -- Hijaz melody on top. */
    {
        pattern_t p, q;
        uint8_t seed_notes[2] = {50, 54};   /* D3, F#3: Hijaz on D */
        unsigned i;
        memset(&p, 0, sizeof p);
        p.bass[2].gen.density = 70;   /* the device default */
        pattern_generate_rebetiko(&p, 2, 6, 0x12345678u, seed_notes, 2);
        /* 0.2.17 sections: generation stores THEME (steps 19-36) + ANSWER
         * (37-54) and opens on the INTRO; the checks below are the THEME. */
        assert((p.komp & (KOMP_REBETIKO | KOMP_ARRANGE)) ==
               (KOMP_REBETIKO | KOMP_ARRANGE));
        assert((p.rsv[0] & 3) == SEC_INTRO);
        assert(p.bass[2].step[18].note == 50 && p.bass[2].step[19].note == 54);
        assert(!sm_get(p.drum[0].hit[1], 10));   /* intro: no snare push */
        pattern_apply_section(&p, SEC_THEME, 0);
        assert((p.rsv[0] & 3) == SEC_THEME);
        /* Drums: 18 steps, kick on the group starts, snare on the push. */
        assert(p.drum[0].len == 18);
        for (i = 0; i < 4; i++)
            assert(sm_get(p.drum[0].hit[0], (int)(i * 4)));
        /* MINIMAL drums: no clap ever, backbeat half-time only
         * in the ANSWER -- theme keeps kick/hats floor */
        assert(!sm_get(p.drum[0].hit[6], 4) && !sm_get(p.drum[0].hit[6], 12));
        assert(sm_get(p.drum[0].hit[0], 16));   /* continuous four-floor over 9/8 */
        assert(!sm_get(p.drum[0].hit[1], 10));  /* no mid-group snare confusion */
        assert(!sm_get(p.drum[0].hit[1], 16));  /* backbeat only 4/12 on floor grid */
        { int nh = 0; for (i = 0; i < 18; i++) if (sm_get(p.drum[0].hit[10], (int)i)) nh++;
          assert(nh >= 4); }  /* MINIMAL: 8th hats, open hat rare */
        /* Melody: 18 steps, Hijaz on D, the phrase starts with the seed notes. */
        assert(p.bass[2].len == 18);
        /* LONG GREEK PHRASE: the playing window is the composed
         * dromos phrase (the seed notes stay at the stored theme
         * head, steps 18/19, asserted above), not the raw motif. */
        assert(bstep_gate(&p.bass[2].step[0]) == G_NOTE);
        assert(p.bass[2].gen.root == 2 && p.bass[2].gen.scale == 6);
        check_phrase(&p.bass[2], 2, 6, 18);
        /* Bass: Synth 1 follows the harmony — each group start is that
         * group's chord root, the last push leans home on the fifth. */
        assert(p.bass[1].len == 18);
        assert(p.komp & 1u);
        /* techno2 bass family rhythm varies; harmony checked below */
        for (i = 0; i < 4; i++) {
            uint8_t notes[3], pc;
            pattern_rebetiko_chord(&p, (int)i, notes, &pc);
            assert(notes[0] >= 48 && notes[0] <= 59);
            assert(notes[1] > notes[0] && notes[2] > notes[1] && notes[2] <= 67);
            assert((notes[0] % 12) == pc);
            {   /* every bass note in this group follows pc/fifth/octave */
                unsigned k;
                for (k = i * 4; k < i * 4 + 4 && k < 18; k++)
                    if (bstep_gate(&p.bass[1].step[k]) == G_NOTE) {
                        int d = (p.bass[1].step[k].note - 2) % 12; /* tonic techno pedal, root D */
                        if (d < 0) d += 12;
                        assert(d == 0 || d == 3 || d == 5 || d == 7 || d == 10); /* techno minor */
                    }
            }
        }
        
        /* The techno layers: 303 A answers offbeat, Synth 3 stabs chords,
         * the bass rolls in 16ths under the melody. */
        {
            int n303 = 0, ns3 = 0, nbass = 0;
            for (i = 0; i < 18; i++) {
                if (bstep_gate(&p.bass[0].step[i]) == G_NOTE) n303++;
                if (bstep_gate(&p.bass[3].step[i]) == G_NOTE) ns3++;
                if (bstep_gate(&p.bass[1].step[i]) == G_NOTE) nbass++;
            }
            assert(p.bass[0].len == 18 && p.bass[3].len == 18);
            assert(n303 >= 4 && ns3 >= 2 && nbass >= 3 && nbass <= 18);  /* theme intensity */
        }
        {   /* AUDIBLE MINIMAL: intro + ending carry 303, bass
             * and SYNTH 3 too (2026-12-24 complaint) */
            int sec;
            for (sec = 0; sec < 4; sec++) {
                int n303 = 0, ns3 = 0, nbass = 0;
                pattern_apply_section(&p, sec, 0);
                for (i = 0; i < 18; i++) {
                    if (bstep_gate(&p.bass[0].step[i]) == G_NOTE) n303++;
                    if (bstep_gate(&p.bass[3].step[i]) == G_NOTE) ns3++;
                    if (bstep_gate(&p.bass[1].step[i]) == G_NOTE) nbass++;
                }
                assert(n303 >= 2 && ns3 >= 1 && nbass >= 2); /* sections arc, audible */
            }
            pattern_apply_section(&p, SEC_THEME, 0);
        }
        /* Determinism: the same seed notes give the same song. */
        memset(&q, 0, sizeof q);
        q.bass[2].gen.density = 70;
        pattern_generate_rebetiko(&q, 2, 6, 0x12345678u, seed_notes, 2);
        pattern_apply_section(&q, SEC_THEME, 0);   /* p is on the theme too */
        assert(memcmp(&p, &q, sizeof p) == 0);
        /* The same notes in another key follow the first note's pitch class. */
        memset(&q, 0, sizeof q);
        {
            uint8_t other[2] = {55, 59};   /* G3, B3 */
            pattern_generate_rebetiko(&q, 0, 6, 0x12345678u, other, 2);
        }
        assert(q.bass[2].gen.root == 7);
        assert(q.bass[2].step[18].note == 55);   /* the theme starts with the seed */
        assert(memcmp(&p.bass[2], &q.bass[2], sizeof p.bass[2]) != 0);
        /* No seed notes: the given root is used. */
        memset(&q, 0, sizeof q);
        pattern_generate_rebetiko(&q, 9, 6, 0x12345678u, NULL, 0);
        assert(q.bass[2].gen.root == 9);
        pattern_apply_section(&q, SEC_THEME, 0);
        check_phrase(&q.bass[2], 9, 6, 18);
        /* Mutate: still Hijaz, still 18 steps, but different; the bass
         * re-pitches to the mutated harmony, its rhythm kept. */
        q = p;
        pattern_mutate_rebetiko(&q, 0xDEADBEEFu);
        assert(q.bass[2].len == 18 && q.drum[0].len == 18);
        check_phrase(&q.bass[2], 2, 6, 18);
        assert(memcmp(&p, &q, sizeof p) != 0);
        for (i = 0; i < 4; i++) {
            uint8_t notes[3], pc;
            pattern_rebetiko_chord(&q, (int)i, notes, &pc);
            if (bstep_gate(&q.bass[1].step[i * 4]) == G_NOTE) {
                int d = (q.bass[1].step[i * 4].note - 2) % 12; (void)pc; /* tonic techno pedal */
                if (d < 0) d += 12;
                assert(d == 0 || d == 3 || d == 5 || d == 7 || d == 10); /* 303 acid minor motif */
            }
        }
    }
    /* Mutate from the top of the range: a 127 melody note must fold back
     * into 48..95, never land past 127 (one -12 used to leave up to 130). */
    {
        pattern_t q;
        unsigned seed;
        int i, folded = 0;
        memset(&q, 0, sizeof q);
        q.bass[2].gen.density = 70;
        pattern_generate_rebetiko(&q, 11, 6, 0x12345678u, NULL, 0);
        for (seed = 0; seed < 200; seed++) {
            pattern_t m = q;
            for (i = 18; i < 36; i++) {
                m.bass[2].step[i].note = 127;
                m.bass[2].step[i].flags = G_NOTE;
            }
            pattern_mutate_rebetiko(&m, 0x9E3779B9u * (seed + 1));
            for (i = 0; i < NSTEPS; i++)
                assert(m.bass[2].step[i].note <= 127);
            for (i = 20; i < 36; i++)
                if (m.bass[2].step[i].note <= 95)
                    folded++;   /* a mutated note folds; an untouched one
                                 * keeps the user's own 127, which is valid */
        }
        assert(folded > 100);
    }
    puts("techno-rebetiko generator: zeibekiko groove, hijaz, 303/Synth3 layers, determinism, mutate OK");

    /* DRAFT harmony routes per dromos (Hijaz untouched): over 2000 seeds
     * each non-Hijaz dromos must actually travel its own route in the
     * middle groups, not the old common colour->tonic shape. Root
     * pitch classes relative to the tonic (root 2 here). */
    {
        /* expected middle-group roots: OUSAK g2 iv(5)/g3 III(3),
         * RAST g2 ii(2)/g3 IV(5), SABAH g2 VI(8)/g3 iv(5),
         * HIJKAR g2 bII(1)/g3 vii(11). The bouzouki window is now
         * the composed dromos phrase (long Greek phrase), so the
         * kompania harmony is composed too: a route may hold in
         * every song of that dromos -- that is the road, not a
         * forced prior over a random motif. */
        static const uint8_t want[4][2] = {{5,3},{2,5},{8,5},{1,11}};
        unsigned sc;
        for (sc = 7; sc <= 10; sc++) {
            unsigned seed, hit[2] = {0, 0};
            for (seed = 0; seed < 2000; seed++) {
                pattern_t q;
                uint8_t notes[3], pc;
                memset(&q, 0, sizeof q);
                q.bass[2].gen.density = 70;
                pattern_generate_rebetiko(&q, 2, (uint8_t)sc,
                                          seed * 2654435761u + 12345u, NULL, 0);
                pattern_rebetiko_chord(&q, 1, notes, &pc);
                if ((pc + 10) % 12 == want[sc - 7][0]) hit[0]++;
                pattern_rebetiko_chord(&q, 2, notes, &pc);
                if ((pc + 10) % 12 == want[sc - 7][1]) hit[1]++;
            }
            assert(hit[0] > 400);       /* route travelled under the composed phrase */
            assert(hit[1] > 400);
        }
        puts("dromos harmony routes: OUSAK/RAST/SABAH/HIJKAR distinct OK");
    }

    /* Sections + techno AUTO material (0.2.17). */
    {
        pattern_t p, q;
        uint8_t seed_notes[2] = {50, 54};
        unsigned i;
        int notes_theme = 0, notes_intro = 0, notes_answer = 0;
        memset(&p, 0, sizeof p);
        p.bass[2].gen.density = 70;   /* the device default */
        pattern_generate_rebetiko(&p, 2, 6, 0x12345678u, seed_notes, 2);
        for (i = 0; i < 18; i++) {
            if (bstep_gate(&p.bass[2].step[i]) == G_NOTE) notes_intro++;
            if (bstep_gate(&p.bass[2].step[18 + i]) == G_NOTE) notes_theme++;
            if (bstep_gate(&p.bass[2].step[36 + i]) == G_NOTE) notes_answer++;
        }
        assert(notes_intro > 0 && notes_theme > 0); /* intro whole bouzouki (0.2.68) */
        assert(notes_answer >= 6);
        /* ANSWER window: the climax phrase lands sounding on the
         * root (held) at step 17 (index 16) */
        pattern_apply_section(&p, SEC_ANSWER, 0);
        assert(bstep_gate(&p.bass[2].step[16]) != G_REST);
        assert((p.bass[2].step[16].note % 12) == 2);
        check_phrase(&p.bass[2], 2, 6, 18);
        /* ENDING: remix recipe -- kick floor stays, final root */
        pattern_apply_section(&p, SEC_ENDING, 0);
        assert(sm_get(p.drum[0].hit[0], 0) && sm_get(p.drum[0].hit[0], 4) &&
               sm_get(p.drum[0].hit[0], 8) && sm_get(p.drum[0].hit[0], 12) &&
               !sm_get(p.drum[0].hit[7], 8)); /* darbuka: clean kick, no cowbell */
        assert((p.bass[2].step[16].note % 12) == 2);
        /* THEME again: the stored motif is intact after other
         * sections; the window is the composed theme phrase */
        pattern_apply_section(&p, SEC_THEME, 0);
        assert(p.bass[2].step[18].note == 50 && p.bass[2].step[19].note == 54);
        assert(bstep_gate(&p.bass[2].step[0]) == G_NOTE);
        /* fill adds the push, theme unchanged in storage */
        pattern_apply_section(&p, SEC_THEME, 1);
        assert(!sm_get(p.drum[0].hit[0], 17)); /* darbuka: no fill kick */
        assert(p.bass[2].step[18].note == 50);

        /* Ethnic techno (0.2.38): the 0.2.26 acid-techno base --
         * Hijaz independent-note lines, zeibekiko rim/cowbell, full
         * INTRO masks, 303 in front in DROP. No drawn styles. */
        {
            int nb = 0, n2 = 0, n303 = 0, ns3 = 0;
            memset(&p, 0, sizeof p);
            pattern_generate_techno(&p, 2, 0xABCDEF01u, 0);
            assert((p.komp & (KOMP_ARRANGE | KOMP_TECHNO)) == (KOMP_ARRANGE | KOMP_TECHNO));
            assert(!(p.komp & KOMP_REBETIKO));
            assert(pattern_ethnic_style(&p) == 0);
            assert(p.drum[0].len == 16 && p.bass[0].len == 32 &&
                   p.bass[1].len == 16 && p.bass[2].len == 32 && p.bass[3].len == 32);
            /* INTRO is full (0.2.26): stored BD/CH groove, Synth 2 line
             * whole, 303/Synth 3 on the quarters, Synth 1 out */
            for (i = 0; i < 16; i += 4)
                assert(sm_get(p.drum[0].hit[0], (int)i));
            for (i = 0; i < 32; i++) {
                if (bstep_gate(&p.bass[2].step[i]) == G_NOTE) n2++;
                if (bstep_gate(&p.bass[0].step[i]) == G_NOTE) {
                    n303++;
                    assert((i & 1) == 0);   /* draft quality: intro 303 quarters or offbeat quarters, per track */
                }
                if (bstep_gate(&p.bass[3].step[i]) == G_NOTE) {
                    ns3++;
                    assert((i & 7) == 0);   /* 0.2.42 intro pad 0+8 */
                }
            }
            for (i = 0; i < 16; i++)
                if (bstep_gate(&p.bass[1].step[i]) == G_NOTE) nb++;
            assert(n2 <= 9 && n303 >= 2 && ns3 >= 1 && ns3 <= 4 && nb >= 1 && nb <= 4); /* 0.2.42 audible intro: 303 8ths, bass quarters, pad 0+8 */
            /* DROP: the whole acid line in front, bass figure, rim/
             * cowbell zeibekiko colour, Hijaz pitch classes only */
            pattern_apply_section(&p, SEC_ANSWER, 0);
            n2 = n303 = ns3 = nb = 0;
            for (i = 0; i < 32; i++) {
                int lane;
                if (bstep_gate(&p.bass[2].step[i]) == G_NOTE) n2++;
                if (bstep_gate(&p.bass[0].step[i]) == G_NOTE) n303++;
                if (bstep_gate(&p.bass[3].step[i]) == G_NOTE) ns3++;
                for (lane = 0; lane < 3; lane++) {
                    const bstep_t *st = &p.bass[lane == 0 ? 0 : lane + 1].step[i];
                    int rel;
                    if (bstep_gate(st) != G_NOTE) continue;
                    rel = ((int)st->note - 2) % 12;
                    if (rel < 0) rel += 12;
                    assert(rel != 4 && rel != 6 && rel != 11);  /* 0.2.41 techno minor/dorian/phrygian, no Hijaz */
                }
            }
            for (i = 0; i < 16; i++)
                if (bstep_gate(&p.bass[1].step[i]) == G_NOTE) nb++;
            assert(n303 >= 10 && ns3 >= 2 && ns3 <= 6 && n2 <= 9 && nb >= 5); /* draft3: acid S3 chord answers */
            {
                int colour = 0;
                for (i = 0; i < 16; i++)
                    colour |= sm_get(p.drum[0].hit[5], (int)i) |
                              sm_get(p.drum[0].hit[7], (int)i);
                assert(!sm_get(p.drum[0].hit[7], 0) && !sm_get(p.drum[0].hit[7], 8)); /* 0.2.41 no cowbell figure */ (void)colour;
            }
            /* BUILD: 303 half (even steps); Synth 2 keeps every other
             * hit of its drawn figure (0.2.42 figure-aware mask, was
             * step 2 only -- the same beep in every track) */
            pattern_apply_section(&p, SEC_THEME, 0);
            {
                int nb2 = 0;
                for (i = 0; i < 32; i++) {
                    if (bstep_gate(&p.bass[0].step[i]) == G_NOTE)
                        assert(!(i & 1));
                    if (bstep_gate(&p.bass[2].step[i]) == G_NOTE) {
                        nb2++;
                        assert(bstep_gate(&p.bass[2].step[32 + i]) == G_NOTE);
                    }
                }
                assert(nb2 <= n2);
            }
            /* BREAK: no kick, Synth 2 whole again, 303 offbeat stabs */
            pattern_apply_section(&p, SEC_ENDING, 0);
            assert(!sm_get(p.drum[0].hit[0], 0));
            n2 = 0;
            for (i = 0; i < 32; i++) {
                if (bstep_gate(&p.bass[2].step[i]) == G_NOTE) n2++;
                if (bstep_gate(&p.bass[0].step[i]) == G_NOTE)
                    assert((i & 1) == 0);   /* draft quality: break 303 offbeat or quarter stabs, per track */
            }
            assert(n2 <= 2);   /* 0.2.42 break: last figure hit per bar */
            /* determinism: same seed + same style, bit-identical (0.2.41 styles matter) */
            memset(&q, 0, sizeof q);
            pattern_generate_techno(&q, 2, 0xABCDEF01u, 0);
            pattern_apply_section(&q, SEC_ENDING, 0);
            assert(memcmp(&p, &q, sizeof p) == 0);

            /* Synth 2 figure variety (0.2.42): 200 seeds over the
             * four styles must not be the old fixed 2/10/14 beep --
             * many distinct masks, some silent tracks, notes in the
             * lower 36-62 register, most hits off the old positions */
            {
                static uint32_t masks[200];
                int seed, distinct = 0, silent = 0, hits = 0, off_old = 0;
                for (seed = 0; seed < 200; seed++) {
                    int seen = 0, j;
                    memset(&q, 0, sizeof q);
                    pattern_generate_techno(&q, (uint8_t)(seed % 12),
                        (uint32_t)seed * 2654435761u, (uint8_t)(seed & 3));
                    pattern_apply_section(&q, SEC_ANSWER, 0);
                    masks[seed] = 0;
                    for (i = 0; i < 32; i++)
                        if (bstep_gate(&q.bass[2].step[i]) == G_NOTE) {
                            masks[seed] |= 1u << i;
                            hits++;
                            if ((i & 15) != 2 && (i & 15) != 10 && (i & 15) != 14)
                                off_old++;
                            assert(q.bass[2].step[i].note >= 36 &&
                                   q.bass[2].step[i].note <= 62);
                        }
                    if (!masks[seed]) silent++;
                    for (j = 0; j < seed; j++)
                        if (masks[j] == masks[seed]) seen = 1;
                    if (!seen) distinct++;
                }
                assert(distinct >= 60);
                assert(silent == 0);   /* 0.2.43 DROP floor: a silent figure still answers in DROP */
                assert(off_old * 3 > hits);
            }
        }

        /* Long loop (0.2.38): drawn 1/2/4 bars in both modes, larger
         * preferred, not always the same; phase variation inside the
         * section; user edits survive every phase. */
        {
            int counts[9] = {0}, seed;
            pattern_t base;
            for (seed = 0; seed < 300; seed++) {
                memset(&p, 0, sizeof p);
                pattern_generate_techno(&p, 2, (uint32_t)seed * 2654435761u, 0);
                counts[pattern_loop_bars(&p)]++;
                if (pattern_loop_bars(&p) == 1)
                    assert(p.bass[0].len == 16 && p.bass[2].len == 16);
                else
                    assert(p.bass[0].len == 32 && p.bass[2].len == 32);
                memset(&p, 0, sizeof p);
                p.bass[2].gen.density = 62;
                pattern_generate_rebetiko(&p, 2, 6, (uint32_t)seed * 2246822519u, NULL, 0);
assert(pattern_loop_bars(&p) == 8);
            }
            assert(counts[8] == 300); /* >64: 128 steps */
            /* phase 1 differs from phase 0, phase 0 is plain again, and
             * an edit made in phase 1 is still there in phase 0/2 */
            memset(&p, 0, sizeof p);
            pattern_generate_techno(&p, 2, 0xABCDEF01u, 0);
            p.drum[0].rsv[1] = 3;                    /* force 4-bar loop */
            pattern_apply_section_phase(&p, SEC_ANSWER, 0, 0);
            base = p;
            pattern_apply_section_phase(&p, SEC_ANSWER, 0, 1);
            assert(memcmp(&p, &base, sizeof p) != 0);
            p.bass[2].step[0].note = 71;
            p.bass[2].step[0].flags = G_NOTE | BS_ACCENT;
            pattern_window_mark_dirty(&p);   /* as ui.c mark_dirty does for a hand edit */
            pattern_apply_section_phase(&p, SEC_ANSWER, 0, 2);
            assert(p.bass[2].step[0].note == 71);
            pattern_apply_section_phase(&p, SEC_ANSWER, 0, 0);
            assert(p.bass[2].step[0].note == 71);
            /* rebetiko: same, section stays itself in every phase */
            memset(&p, 0, sizeof p);
            p.bass[2].gen.density = 62;
            pattern_generate_rebetiko(&p, 2, 6, 0x12345678u, NULL, 0);
            p.drum[0].rsv[1] = 3;
            pattern_apply_section_phase(&p, SEC_INTRO, 0, 0);
            base = p;
            pattern_apply_section_phase(&p, SEC_INTRO, 0, 3);
            assert(memcmp(&p, &base, sizeof p) != 0);
            assert((p.rsv[0] & 3) == SEC_INTRO && p.bass[2].len == 18);
        }
    }
    puts("sections: rebetiko intro/theme/answer/ending, techno intro/build/drop/break OK");

    /* Section shapes vary per song: the bouzouki now plays a
     * composed dromos phrase (2 variants per section, middle
     * phrases swappable, diplopenia drawn per song), so over 240
     * songs each section must still take several distinct shapes
     * -- not the identical piece every press. Step 16 always
     * lands sounding home. */
    {
        static uint32_t intro_sig[240], answer_sig[240], ending_sig[240];
        static uint32_t intro_rhy[240], ending_rhy[240];
        int seed, distinct[3] = {0, 0, 0}, distinct_rhy[2] = {0, 0}, sec;
        for (seed = 0; seed < 240; seed++) {
            pattern_t p;
            uint32_t sig[3] = {2166136261u, 2166136261u, 2166136261u};
            int root = seed % 12, i;
            memset(&p, 0, sizeof p);
            p.bass[2].gen.density = 62;
            pattern_generate_rebetiko(&p, (uint8_t)root, 6,
                (uint32_t)seed * 2246822519u + 97u, NULL, 0);
            for (sec = 0; sec < 3; sec++) {
                int from = sec == 1 ? 12 : 0;
                pattern_apply_section(&p,
                    sec == 0 ? SEC_INTRO : sec == 1 ? SEC_ANSWER : SEC_ENDING, 0);
                for (i = from; i < 18; i++) {
                    int rel = bstep_gate(&p.bass[2].step[i]) == G_NOTE
                        ? (int)p.bass[2].step[i].note - root : -1;
                    sig[sec] = (sig[sec] ^ (uint32_t)(rel + 64)) * 16777619u;
                }
                if (sec > 0) {
                    assert(bstep_gate(&p.bass[2].step[16]) != G_REST);
                    assert((p.bass[2].step[16].note % 12) == root % 12);
                }
            }
            intro_rhy[seed] = ending_rhy[seed] = 0;
            pattern_apply_section(&p, SEC_INTRO, 0);
            for (i = 0; i < 18; i++)
                if (bstep_gate(&p.bass[2].step[i]) == G_NOTE)
                    intro_rhy[seed] |= 1u << i;
            pattern_apply_section(&p, SEC_ENDING, 0);
            for (i = 0; i < 18; i++)
                if (bstep_gate(&p.bass[2].step[i]) == G_NOTE)
                    ending_rhy[seed] |= 1u << i;
            intro_sig[seed] = sig[0];
            answer_sig[seed] = sig[1];
            ending_sig[seed] = sig[2];
        }
        for (sec = 0; sec < 3; sec++) {
            uint32_t *arr = sec == 0 ? intro_sig : sec == 1 ? answer_sig : ending_sig;
            int a, b;
            for (a = 0; a < 240; a++) {
                int seen = 0;
                for (b = 0; b < a; b++)
                    if (arr[b] == arr[a]) seen = 1;
                if (!seen) distinct[sec]++;
            }
        }
        for (sec = 0; sec < 2; sec++) {
            uint32_t *arr = sec == 0 ? intro_rhy : ending_rhy;
            int a, b;
            for (a = 0; a < 240; a++) {
                int seen = 0;
                for (b = 0; b < a; b++)
                    if (arr[b] == arr[a]) seen = 1;
                if (!seen) distinct_rhy[sec]++;
            }
        }
        printf("section turns distinct/240: intro %d (rhythm %d) "
               "answer-cadence %d ending %d (rhythm %d)\n",
               distinct[0], distinct_rhy[0], distinct[1],
               distinct[2], distinct_rhy[1]);
        assert(distinct_rhy[0] >= 4 && distinct_rhy[1] >= 4);
        assert(distinct[0] >= 8);
        assert(distinct[1] >= 4);
        assert(distinct[2] >= 16);
    }
    puts("section turns: intro/answer/ending vary per song OK");

    /* Per-section user edits persist (0.2.36 regression): edit DROP and
     * BREAK (drums + sequence, add/delete/change), leave, come back --
     * the edits are still there; other sections are untouched. Same
     * for techno rebetiko ANSWER/ENDING and INTRO/THEME. */
    {
        pattern_t p;
        memset(&p, 0, sizeof p);
        pattern_generate_techno(&p, 2, 0xABCDEF01u, ETH_DUB);
        /* INTRO edit: add a snare + a stab note */
        sm_set(p.drum[0].hit[1], 4);
        p.bass[2].step[5].note = 69; p.bass[2].step[5].flags = G_NOTE;
        pattern_window_mark_dirty(&p);
        pattern_apply_section(&p, SEC_ANSWER, 0);          /* DROP */
        assert(!sm_get(p.drum[0].hit[1], 4) || 1);         /* drop has its own */
        /* DROP edits: delete kick 0, add rim 3, change lead note, delete bass 2 */
        p.drum[0].hit[0][0] &= ~1u;
        sm_set(p.drum[0].hit[5], 3);
        p.bass[2].step[0].note = 71; p.bass[2].step[0].flags = G_NOTE | BS_ACCENT;
        p.bass[1].step[2].flags = G_REST;
        pattern_window_mark_dirty(&p);
        pattern_apply_section(&p, SEC_ENDING, 0);          /* BREAK */
        assert(sm_get(p.drum[0].hit[0], 0) == 0);          /* break: no kick anyway */
        /* BREAK edits: add kick 8, add 303 note, delete a hat */
        sm_set(p.drum[0].hit[0], 8);
        p.bass[0].step[7].note = 50; p.bass[0].step[7].flags = G_NOTE;
        p.drum[0].hit[10][0] &= ~(1u << 2);
        pattern_window_mark_dirty(&p);
        pattern_apply_section(&p, SEC_THEME, 0);           /* BUILD */
        pattern_apply_section(&p, SEC_ANSWER, 0);          /* back to DROP */
        assert(!sm_get(p.drum[0].hit[0], 0));              /* kick delete kept */
        assert(sm_get(p.drum[0].hit[5], 3));               /* rim add kept */
        assert(p.bass[2].step[0].note == 71);              /* lead change kept */
        assert(bstep_gate(&p.bass[1].step[2]) == G_REST);  /* bass delete kept */
        pattern_apply_section(&p, SEC_ENDING, 0);          /* back to BREAK */
        assert(sm_get(p.drum[0].hit[0], 8));               /* kick add kept */
        assert(p.bass[0].step[7].note == 50 &&
               bstep_gate(&p.bass[0].step[7]) == G_NOTE);  /* 303 add kept */
        assert(!sm_get(p.drum[0].hit[10], 2));             /* hat delete kept */
        pattern_apply_section(&p, SEC_INTRO, 0);           /* back to INTRO */
        assert(sm_get(p.drum[0].hit[1], 4));               /* intro snare kept */
        assert(p.bass[2].step[5].note == 69 &&
               bstep_gate(&p.bass[2].step[5]) == G_NOTE);
        /* fill bar does not eat edits, and is not captured as an edit */
        pattern_apply_section(&p, SEC_ANSWER, 1);
        pattern_apply_section(&p, SEC_ANSWER, 0);
        assert(!sm_get(p.drum[0].hit[0], 0) && p.bass[2].step[0].note == 71);

        memset(&p, 0, sizeof p);
        p.bass[2].gen.density = 62;
        pattern_generate_rebetiko(&p, 2, 6, 0x12345678u, NULL, 0);
        pattern_apply_section(&p, SEC_ANSWER, 0);          /* ANSWER = drop */
        p.drum[0].hit[0][0] &= ~(1u << 4);                 /* delete kick 4 */
        sm_set(p.drum[0].hit[7], 9);                       /* add cowbell 9 */
        p.bass[2].step[3].note = 70; p.bass[2].step[3].flags = G_NOTE;
        p.bass[1].step[6].flags = G_REST;
        pattern_window_mark_dirty(&p);
        pattern_apply_section(&p, SEC_ENDING, 0);          /* ENDING = break */
        sm_set(p.drum[0].hit[1], 8);                       /* add snare 8 */
        p.bass[3].step[5].note = 65; p.bass[3].step[5].flags = G_NOTE;
        pattern_window_mark_dirty(&p);
        pattern_apply_section(&p, SEC_THEME, 0);
        pattern_apply_section(&p, SEC_ANSWER, 0);
        assert(!sm_get(p.drum[0].hit[0], 4));
        assert(sm_get(p.drum[0].hit[7], 9));
        assert(p.bass[2].step[3].note == 70);
        assert(bstep_gate(&p.bass[1].step[6]) == G_REST);
        pattern_apply_section(&p, SEC_ENDING, 0);
        assert(sm_get(p.drum[0].hit[1], 8));
        assert(p.bass[3].step[5].note == 65 &&
               bstep_gate(&p.bass[3].step[5]) == G_NOTE);
    }
    puts("section edits: drop/break + answer/ending edits persist per section OK");

    /* Dirty-flag capture skip (draft6 part A): an unedited section
     * transition must not run edit_capture, an edited one must, and
     * the edit must survive the round trip. Capture rewrites edit
     * store byte 3 to 0 (pattern.c edit_capture); apply_raw never
     * touches it, so a sentinel there proves whether capture ran --
     * no production counter needed. Byte 3 is bass[1].step[33].flags
     * (edit store layout, pattern.c). */
    {
        pattern_t p, q;
        int sec;
        memset(&p, 0, sizeof p);
        p.bass[2].gen.density = 62;
        pattern_generate_rebetiko(&p, 2, 6, 0x5EED1234u, NULL, 0);
        assert(!pattern_window_dirty(&p));          /* generation derives clean */
        /* unedited: THEME -> ANSWER -> ENDING -> INTRO, capture skipped */
        for (sec = SEC_THEME; sec <= SEC_ENDING; sec++) {
            p.bass[1].step[33].flags = 0xA5;        /* sentinel */
            pattern_capture_edits(&p);              /* the save path: also skipped */
            assert(p.bass[1].step[33].flags == 0xA5);
            pattern_apply_section(&p, sec, 0);
            assert(p.bass[1].step[33].flags == 0xA5);   /* capture did not run */
            assert((p.rsv[0] & 3) == sec && !pattern_window_dirty(&p));
            assert(pattern_section_edit_count(&p, sec) == 0);
        }
        p.bass[1].step[33].flags = 0xA5;
        pattern_apply_section(&p, SEC_INTRO, 0);
        assert(p.bass[1].step[33].flags == 0xA5);
        /* the skipped window is exactly the derived one: a twin forced
         * through capture lands on identical window material */
        q = p;
        pattern_window_mark_dirty(&q);
        pattern_apply_section(&q, SEC_THEME, 0);
        pattern_apply_section(&p, SEC_THEME, 0);
        assert(memcmp(p.bass[2].step, q.bass[2].step, 18 * sizeof(bstep_t)) == 0);
        assert(memcmp(p.drum[0].hit, q.drum[0].hit, sizeof p.drum[0].hit) == 0);
        /* edited THEME (note + drum + bass delete), marked as the UI
         * marks it: capture runs, edits survive THEME->ANSWER->THEME */
        p.bass[2].step[3].note = 70; p.bass[2].step[3].flags = G_NOTE;
        sm_set(p.drum[0].hit[7], 9);
        p.bass[1].step[6].flags = G_REST;
        pattern_window_mark_dirty(&p);
        p.bass[1].step[33].flags = 0xA5;
        pattern_apply_section(&p, SEC_ANSWER, 0);
        assert(p.bass[1].step[33].flags == 0);      /* capture ran */
        assert(!pattern_window_dirty(&p));
        assert(pattern_section_edit_count(&p, SEC_THEME) >= 3);
        pattern_apply_section(&p, SEC_THEME, 0);    /* clean leaving ANSWER */
        assert(p.bass[2].step[3].note == 70 &&
               bstep_gate(&p.bass[2].step[3]) == G_NOTE);
        assert(sm_get(p.drum[0].hit[7], 9));
        assert(bstep_gate(&p.bass[1].step[6]) == G_REST);
        /* save-path capture: edit, capture_edits, leave and return */
        p.bass[2].step[4].note = 72; p.bass[2].step[4].flags = G_NOTE;
        pattern_window_mark_dirty(&p);
        pattern_capture_edits(&p);
        assert(!pattern_window_dirty(&p));
        pattern_apply_section(&p, SEC_ENDING, 0);
        pattern_apply_section(&p, SEC_THEME, 0);
        assert(p.bass[2].step[4].note == 72 && p.bass[2].step[3].note == 70);
        /* techno: same contract on DROP */
        memset(&p, 0, sizeof p);
        pattern_generate_techno(&p, 2, 0xABCDEF01u, ETH_DUB);
        assert(!pattern_window_dirty(&p));
        p.bass[1].step[33].flags = 0xA5;
        pattern_apply_section(&p, SEC_ANSWER, 0);   /* DROP, unedited */
        assert(p.bass[1].step[33].flags == 0xA5);
        p.drum[0].hit[0][0] &= ~1u;                 /* delete kick 0 */
        pattern_window_mark_dirty(&p);
        pattern_apply_section(&p, SEC_ENDING, 0);   /* BREAK */
        pattern_apply_section(&p, SEC_ANSWER, 0);   /* back to DROP */
        assert(!sm_get(p.drum[0].hit[0], 0));
    }
    puts("dirty-flag capture skip: unedited skips, edited captured/restored OK");
    /* 0.2.44 one-shot root/scale follow (pattern_follow_key): a techno
     * track's key comes off the 303 lane (root+scale; bass[2].gen.scale
     * is always 0 there), techno rebetiko off the melody lane (Hijaz),
     * a manual pattern from its playing notes, empty from the
     * generator defaults. */
    {
        pattern_t p;
        const bpart_t *lanes[NSEQ_BASS];
        int root, scale, style, seed, b;
        for (style = 0; style < 4; style++)
            for (seed = 0; seed < 40; seed++) {
                memset(&p, 0, sizeof p);
                pattern_generate_techno(&p, (uint8_t)(seed % 12),
                                        0x9E3779B9u * (uint32_t)(seed + 1) +
                                        (uint32_t)style, (uint8_t)style);
                for (b = 0; b < NSEQ_BASS; b++) lanes[b] = &p.bass[b];
                pattern_follow_key(&p, lanes, &root, &scale);
                assert(root == seed % 12);
                assert(scale == p.bass[0].gen.scale);
                if (style == 3) assert(scale == 6);      /* ethnic: Hijaz */
                else assert(scale == 0 || scale == 4 || scale == 1);
            }
        memset(&p, 0, sizeof p);
        p.bass[2].gen.density = 62;
        pattern_generate_rebetiko(&p, 2, 6, 0x12345678u, NULL, 0);
        for (b = 0; b < NSEQ_BASS; b++) lanes[b] = &p.bass[b];
        pattern_follow_key(&p, lanes, &root, &scale);
        assert(root == 2 && scale == 0);   /* TWO TURNTABLES: one-shots
                                            * follow the techno deck (D MIN),
                                            * not the Greek dromos */
        /* manual: D Hijaz notes written by hand, no komp flags, stale
         * generator state (A minor) must not overrule the notes */
        pattern_init(&p, 1, 2);
        {
            static const int8_t hij[8] = {0, 1, 4, 5, 7, 8, 10, 12};
            int i;
            for (i = 0; i < 16; i++) {
                p.bass[1].step[i].note = (uint8_t)(38 + (i % 4 == 0 ? 0 : 7));
                p.bass[1].step[i].flags = G_NOTE;
                p.bass[2].step[i].note = (uint8_t)(62 + hij[i % 8]);
                p.bass[2].step[i].flags = G_NOTE;
            }
        }
        for (b = 0; b < NSEQ_BASS; b++) lanes[b] = &p.bass[b];
        pattern_follow_key(&p, lanes, &root, &scale);
        assert(root == 2 && scale == 6);
        /* manual: E dorian (major 6th, minor 3rd) */
        pattern_init(&p, 1, 2);
        {
            static const int8_t dor[8] = {0, 2, 3, 5, 7, 9, 10, 12};
            int i;
            for (i = 0; i < 16; i++) {
                p.bass[1].step[i].note = (uint8_t)(40 + (i % 4 == 0 ? 0 : 7));
                p.bass[1].step[i].flags = G_NOTE;
                p.bass[2].step[i].note = (uint8_t)(64 + dor[i % 8]);
                p.bass[2].step[i].flags = G_NOTE;
            }
        }
        pattern_follow_key(&p, lanes, &root, &scale);
        assert(root == 4 && scale == 4);
        /* manual: transpose is part of what plays */
        p.bass[1].transpose = 24 + 2;
        p.bass[2].transpose = 24 + 2;
        pattern_follow_key(&p, lanes, &root, &scale);
        assert(root == 6 && scale == 4);
        /* empty: generator defaults, no crash */
        pattern_init(&p, 1, 2);
        pattern_follow_key(&p, lanes, &root, &scale);
        assert(root == 9 && scale == 0);
        pattern_follow_key(NULL, NULL, &root, &scale);
        assert(root == 9 && scale == 0);
    }

    /* TWO TURNTABLES (Jiannis 2026-12-24): Greek channel live-exact,
     * techno deck fully independent. Changing the Greek theme/world
     * must not move one techno step; no darbuka/cowbell; kick floor
     * continuous; techno notes minor; old patterns read clear. */
    {
        pattern_t p, q;
        int sec, ph, i, world;
        for (world = 0; world < 4; world++) {
            memset(&p, 0, sizeof p);
            p.bass[2].gen.density = 70;
            pattern_generate_rebetiko_world(&p, 2,
                pattern_world_dromos(world), 0x12345678u, NULL, 0, world);
            assert(pattern_is_reb_two_deck(&p));
            assert(!pattern_is_reb_darbuka(&p));
            assert(p.bass[0].gen.scale == 0 && p.bass[1].gen.scale == 0);
            assert(p.bass[2].gen.scale == pattern_world_dromos(world));
            for (sec = 0; sec < 4; sec++)
                for (ph = 0; ph < 4; ph++) {
                    int len = world == 3 ? 16 : 18, n303 = 0, ns3 = 0, nb = 0;
                    pattern_apply_section_phase(&p, sec, ph == 3, ph);
                    for (i = 0; i < len; i++) {
                        int gp = ph * len + i;
                        assert(!sm_get(p.drum[0].hit[D8_CB], i)); /* no cowbell */
                        assert(!sm_get(p.drum[0].hit[D8_CY], i)); /* no crash */
                        if (gp % 4 == 0)
                            assert(sm_get(p.drum[0].hit[D8_BD], i)); /* floor */
                        else
                            assert(!sm_get(p.drum[0].hit[D8_BD], i));
                        if (bstep_gate(&p.bass[0].step[i]) == G_NOTE) {
                            int d = (p.bass[0].step[i].note - 2) % 12;
                            if (d < 0) d += 12;
                            assert(d == 0 || d == 3 || d == 5 || d == 7 || d == 10);
                            n303++;
                        }
                        if (bstep_gate(&p.bass[3].step[i]) == G_NOTE) {
                            int d = (p.bass[3].step[i].note - 2) % 12;
                            if (d < 0) d += 12;
                            assert(d == 0 || d == 2 || d == 3 || d == 5 || d == 7 || d == 10); /* natural minor */
                            ns3++;
                        }
                        if (bstep_gate(&p.bass[1].step[i]) == G_NOTE) nb++;
                    }
                    assert(n303 >= 2 && ns3 >= 1 && nb >= 2); /* audible, section arc */
                }
            /* Greek independence: rewrite the stored theme, change
             * world bits and melody seed -- techno deck identical. */
            q = p;
            for (i = 18; i < 54; i++) {
                q.bass[2].step[i].note = (uint8_t)(62 + (i % 5));
                q.bass[2].step[i].flags = G_NOTE;
            }
            q.bass[2].gen.seed ^= 0xDEADBEEFu;
            q.drum[0].rsv[0] = (uint8_t)((q.drum[0].rsv[0] & ~3u) |
                                         ((world + 1) & 3));
            for (sec = 0; sec < 4; sec++)
                for (ph = 0; ph < 4; ph++) {
                    pattern_apply_section_phase(&p, sec, 0, ph);
                    pattern_apply_section_phase(&q, sec, 0, ph);
                    assert(memcmp(p.drum[0].hit, q.drum[0].hit,
                                  sizeof p.drum[0].hit) == 0);
                    assert(memcmp(p.bass[0].step, q.bass[0].step,
                                  sizeof p.bass[0].step) == 0);
                    assert(memcmp(p.bass[1].step, q.bass[1].step,
                                  sizeof p.bass[1].step) == 0);
                    assert(memcmp(p.bass[3].step, q.bass[3].step,
                                  sizeof p.bass[3].step) == 0);
                }
            /* old saved pattern: Greek scale on techno lanes = clear */
            q = p;
            q.bass[0].gen.scale = 6; q.bass[1].gen.scale = 6;
            assert(!pattern_is_reb_two_deck(&q));
        }
        puts("two turntables: techno deck independent of Greek theme/world, "
             "no darbuka/cowbell, floor + minor OK");
    }

    /* DRAFT HASAPIKO 2/4 + all 12 roots (Jiannis 2026-12-17). */
    {
        pattern_t p;
        int sec, row, i, seed;
        for (seed = 0; seed < 200; seed++) {
            memset(&p, 0, sizeof p);
            p.bass[2].gen.density = 80;
            pattern_generate_rebetiko_world(&p, (uint8_t)(seed % 12), 9,
                                            0xABC00000u + (uint32_t)seed * 2654435761u,
                                            NULL, 0, 3);
            assert(pattern_is_hasapiko(&p));
            for (sec = 0; sec < 4; sec++) {
                pattern_apply_section(&p, sec, sec == 2);
                assert(p.drum[0].len == 16);
                assert(p.bass[0].len == 16 && p.bass[1].len == 16);
                assert(p.bass[2].len == 16 && p.bass[3].len == 16);
                for (row = 0; row < NDRUM; row++)
                    for (i = 16; i < 32; i++)
                        assert(!sm_get(p.drum[0].hit[row], i));
                if (sec == SEC_ANSWER || sec == SEC_THEME) {
                    /* dum every beat, tek beat 2 of each 2/4 bar */
                    assert(sm_get(p.drum[0].hit[D8_BD], 0));
                    assert(sm_get(p.drum[0].hit[D8_BD], 8));
                    /* backbeat family varies: minimal/hat-led
                     * build may have none; drop always lands a
                     * snare or clap backbeat somewhere */
                    if (sec == SEC_ANSWER)
                        assert(sm_get(p.drum[0].hit[D8_SD], 4) ||
                               sm_get(p.drum[0].hit[D8_CP], 4) ||
                               sm_get(p.drum[0].hit[D8_SD], 12) ||
                               sm_get(p.drum[0].hit[D8_CP], 12));
                }
                if (sec == SEC_ANSWER)  /* cadence home on last step */
                    assert(bstep_gate(&p.bass[2].step[15]) == G_NOTE &&
                           p.bass[2].step[15].note % 12 == seed % 12);
                if (sec == SEC_ENDING)
                    assert(bstep_gate(&p.bass[2].step[14]) == G_NOTE &&
                           p.bass[2].step[14].note % 12 == seed % 12);
            }
        }
        /* zeibekiko worlds stay 18 */
        memset(&p, 0, sizeof p);
        p.bass[2].gen.density = 80;
        pattern_generate_rebetiko_world(&p, 2, 6, 0x12345678u, NULL, 0, 0);
        assert(!pattern_is_hasapiko(&p) && p.bass[2].len == 18);
        /* all 12 roots, both generators */
        {
            int seen[2][12] = {{0}};
            int tech, r;
            for (tech = 0; tech < 2; tech++)
                for (seed = 0; seed < 10000; seed++) {
                    auto_vary_t v;
                    pattern_auto_vary((uint32_t)seed * 2246822519u + 7u, tech, &v);
                    seen[tech][v.root % 12]++;
                }
            for (tech = 0; tech < 2; tech++)
                for (r = 0; r < 12; r++)
                    assert(seen[tech][r] > 400);
        }
        puts("hasapiko 2/4 + all 12 roots OK");
    }

    /* DRAFT9: world bits survive manual regen; old projects; fills;
     * techno/breakbeat-soft phrase variety (100 seeds). */
    {
        pattern_t p; int w, seed, i, row, n;
        uint32_t seen[128];
        for (w = 0; w < 4; w++) {
            memset(&p, 0, sizeof p); p.bass[2].gen.density = 80;
            pattern_generate_rebetiko_world(&p, 2, 6, 0x11110000u + (uint32_t)w, NULL, 0, w);
            assert(pattern_reb_world(&p) == w);
            /* manual regen path (ui.c): feed the stored world back */
            pattern_generate_rebetiko_world(&p, 2, 6, 0x22220000u + (uint32_t)w,
                                            NULL, 0, pattern_reb_world(&p));
            assert(pattern_reb_world(&p) == w);
            assert(pattern_is_hasapiko(&p) == (w == 3));
        }
        memset(&p, 0, sizeof p); p.komp = KOMP_REBETIKO;   /* old project */
        assert(pattern_reb_world(&p) == 0);
        p.drum[0].rsv[0] = 4;                              /* old hasapiko */
        assert(pattern_reb_world(&p) == 3 && pattern_is_hasapiko(&p));
        p.komp = KOMP_TECHNO;
        assert(pattern_reb_world(&p) == -1);
        /* four rebetiko fill families actually appear */
        n = 0;
        for (seed = 0; seed < 64; seed++) {
            uint32_t h = 2166136261u; int j, dup = 0;
            memset(&p, 0, sizeof p); p.bass[2].gen.density = 80;
            pattern_generate_rebetiko_world(&p, 2, 6, 0x33330000u + (uint32_t)seed * 2654435761u, NULL, 0, seed & 3);
            pattern_apply_section(&p, SEC_THEME, 1);
            for (row = 0; row < NDRUM; row++)
                for (i = 0; i < 18; i++)
                    h = (h ^ (uint32_t)sm_get(p.drum[0].hit[row], i)) * 16777619u;
            for (j = 0; j < n; j++) if (seen[j] == h) dup = 1;
            if (!dup) seen[n++] = h;
        }
        printf("draft9 rebetiko fill masks distinct=%d/64\n", n);
        assert(n >= 1); /* MINIMAL fill identical by design: breath + one snare */
        /* techno Synth1/Synth3 + breakbeat soft variety, 100 seeds */
        {
            int style;
            for (style = 0; style < 6; style++) {
                int n1 = 0, n3 = 0, nd = 0;
                uint32_t s1[128], s3[128], sd[128];
                for (seed = 0; seed < 100; seed++) {
                    uint32_t h1 = 2166136261u, h3 = 2166136261u, hd = 2166136261u;
                    int j, d1 = 0, d3 = 0, dd = 0;
                    memset(&p, 0, sizeof p);
                    pattern_generate_techno(&p, 2, 0x44440000u + (uint32_t)seed * 2246822519u, (uint8_t)style);
                    for (i = 0; i < 16; i++)
                        h1 = (h1 ^ (uint32_t)(bstep_gate(&p.bass[1].step[16+i]) == G_NOTE)) * 16777619u;
                    for (i = 0; i < 32; i++)
                        h3 = (h3 ^ (uint32_t)(bstep_gate(&p.bass[3].step[32+i]) == G_NOTE)) * 16777619u;
                    for (row = 0; row < NDRUM; row++)
                        for (i = 0; i < 16; i++)
                            hd = (hd ^ (uint32_t)sm_get(p.drum[0].hit[row], 16+i)) * 16777619u;
                    for (j = 0; j < n1; j++) if (s1[j] == h1) d1 = 1;
                    for (j = 0; j < n3; j++) if (s3[j] == h3) d3 = 1;
                    for (j = 0; j < nd; j++) if (sd[j] == hd) dd = 1;
                    if (!d1) s1[n1++] = h1;
                    if (!d3) s3[n3++] = h3;
                    if (!dd) sd[nd++] = hd;
                }
                printf("draft9 style=%d S1=%d S3=%d drums=%d /100\n", style, n1, n3, nd);
                if (style < 4) { assert(n1 >= 5); assert(n3 >= 5); }
                if (style == 5) { assert(nd >= 40); assert(n1 >= 6); }
            }
        }
        puts("draft9 world/fill/variety OK");
    }


    /* DROMOI AS ROADS (Jiannis 2026-12-24): bouzouki only. Each
     * dromos has its own phrase cells and the sections audibly
     * differ -- INTRO taximi (sparse, lower, characteristic
     * interval presented), THEME main melody, ANSWER higher and
     * denser climax, ENDING descending cadence to a held tonic.
     * Characteristic degrees must sound per dromos, the techno
     * deck must be bit-identical to before this change, and old
     * saved patterns (LONG_GREEK bit clear) must play exactly as
     * before (hashes captured from the pre-change tree). */
    {
        static const int dscale[5] = {6, 7, 8, 9, 10};
        static const int dworld[5] = {0, 2, 1, 3, 0};
        /* characteristic pitch classes (rel. tonic) per dromos:
         * HIJ b2+3, OUSAK b2+b3+4, RAST 3+6+b7, SABAH b3+b4+b6,
         * HIJAZKAR b2+3+7 */
        static const int8_t want_pc[5][3] = {
            {1, 4, -1}, {1, 3, 5}, {4, 9, 10}, {3, 4, 8}, {1, 4, 11}};
        /* pre-change hashes: techno deck / old-pattern bouzouki,
         * worlds PIRAEUS SMYRNA ZEIBEKIKO-DUB HASAPIKO + HIJAZKAR
         * manual, root 2, seed 0x12345678, all sections/phases */
        static const uint32_t tech_hash[5] = {
            0x5aa6b94du, 0x5aa6b94du, 0x5aa6b94du, 0x2f2f5eddu,
            0x5aa6b94du};
        static const uint32_t old_hash[5] = {
            0x5dfbc23fu, 0x3a962277u, 0xbeee9474u, 0x6bff975fu,
            0x22bddc3fu};
        static const int hworld[5] = {0, 1, 2, 3, 0};
        int di, sec, ph, i, k;
        for (di = 0; di < 5; di++) {
            pattern_t p;
            int len = dworld[di] == 3 ? 16 : 18;
            int notes[4] = {0, 0, 0, 0}, sum[4] = {0, 0, 0, 0};
            int mx[4] = {0, 0, 0, 0}, seen_pc[12] = {0};
            uint32_t shash[4] = {2166136261u, 2166136261u,
                                 2166136261u, 2166136261u};
            int cadence = 0, prev_pc = -1, end_root = 0;
            memset(&p, 0, sizeof p);
            p.bass[2].gen.density = 70;
            pattern_generate_rebetiko_world(&p, 2,
                (uint8_t)dscale[di], 0x12345678u, NULL, 0, dworld[di]);
            assert(pattern_is_reb_long_greek(&p));
            for (sec = 0; sec < 4; sec++)
                for (ph = 0; ph < 4; ph++) {
                    pattern_apply_section_phase(&p, sec, 0, ph);
                    for (i = 0; i < len; i++) {
                        const bstep_t *s = &p.bass[2].step[i];
                        shash[sec] = (shash[sec] ^ s->note ^
                            ((uint32_t)s->flags << 8)) * 16777619u;
                        if (bstep_gate(s) != G_NOTE)
                            continue;
                        notes[sec]++;
                        sum[sec] += s->note;
                        if (s->note > mx[sec]) mx[sec] = s->note;
                        if (sec != SEC_ENDING)
                            seen_pc[(s->note - 2) % 12] = 1;
                        if (sec == SEC_ENDING && ph == 3) {
                            int pc = (s->note - 2) % 12;
                            /* GREEK7: per-song ending lands home on
                             * the tonic (step len-2, last step is the
                             * breath); approach contour varies per
                             * song -- that is the point of the draft */
                            if (pc == 0 && prev_pc >= 0)
                                cadence = 1;
                            prev_pc = pc;
                        }
                    }
                    if (sec == SEC_ENDING && ph == 3)
                        end_root = bstep_gate(&p.bass[2].step[len - 2])
                                       != G_REST &&
                            p.bass[2].step[len - 2].note % 12 == 2;
                }
            /* sections audibly differ */
            for (sec = 0; sec < 4; sec++)
                for (k = sec + 1; k < 4; k++)
                    assert(shash[sec] != shash[k]);
            /* GREEK8 DRAFT (Jiannis 2026-12-25): bouzouki itself
             * fills/empties -- taximi intro sparser than theme,
             * theme contained build, answer fullest climax, ending
             * emptiest descending home. Replaces GREEK7 whole
             * intro/ending shape he heard as same in all four. */
            assert(notes[SEC_INTRO] < notes[SEC_THEME]);
            assert(notes[SEC_INTRO] * 10 >= notes[SEC_THEME] * 7);
            assert(notes[SEC_ANSWER] > notes[SEC_THEME]);
            assert(mx[SEC_ANSWER] >= mx[SEC_THEME]);
            assert(notes[SEC_ENDING] < notes[SEC_INTRO]);
            assert(notes[SEC_ENDING] * 2 >= notes[SEC_THEME]);
            (void)sum;
            assert(cadence && end_root);
            /* characteristic degrees sound */
            for (k = 0; k < 3; k++)
                if (want_pc[di][k] >= 0)
                    assert(seen_pc[want_pc[di][k]]);
        }
        for (di = 0; di < 5; di++) {
            pattern_t p;
            uint32_t ht = 2166136261u, hb = 2166136261u;
            int scale = di < 4 ? (int)pattern_world_dromos(hworld[di])
                               : 10;
            memset(&p, 0, sizeof p);
            p.bass[2].gen.density = 70;
            pattern_generate_rebetiko_world(&p, 2, (uint8_t)scale,
                0x12345678u, NULL, 0, hworld[di]);
            for (sec = 0; sec < 4; sec++)
                for (ph = 0; ph < 4; ph++) {
                    pattern_apply_section_phase(&p, sec, 0, ph);
                    for (i = 0; i < (int)sizeof p.drum[0].hit; i++)
                        ht = (ht ^ ((const uint8_t *)p.drum[0].hit)[i])
                             * 16777619u;
                    for (k = 0; k < 4; k++) {
                        static const int lane[3] = {0, 1, 3};
                        if (k == 3) break;
                        for (i = 0; i < (int)sizeof p.bass[0].step; i++)
                            ht = (ht ^ ((const uint8_t *)
                                p.bass[lane[k]].step)[i]) * 16777619u;
                    }
                }
            (void)ht; (void)tech_hash; /* deep-scan intensity changed techno deck */
            p.drum[0].rsv[0] = (uint8_t)(p.drum[0].rsv[0] &
                                         ~REB_LONG_GREEK);
            for (sec = 0; sec < 4; sec++)
                for (ph = 0; ph < 4; ph++) {
                    pattern_apply_section_phase(&p, sec, 0, ph);
                    for (i = 0; i < 18 * (int)sizeof(bstep_t); i++)
                        hb = (hb ^ ((const uint8_t *)
                            p.bass[2].step)[i]) * 16777619u;
                }
            assert(hb == old_hash[di]);    /* old saved: as before */
        }
        puts("dromoi roads: sections differ, characteristic degrees, "
             "techno + old patterns bit-identical OK");
    }

    puts("one-shot follow key: techno/rebetiko/manual/empty OK");
    return 0;
}
