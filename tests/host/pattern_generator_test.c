/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "seq/pattern.h"

static const uint16_t scales[7] = {
    0x0AB5u, 0x05ADu, 0x06ADu, 0x056Bu, 0x0295u, 0x0255u, 0x05B3u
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
    for (; i < NSTEPS; ++i) assert(bstep_gate(&p->step[i]) == G_REST);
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

    /* Rebetiko: zeibekiko 9/8 drums, Hijaz melody, root bass, 303 A silenced. */
    {
        pattern_t p, q;
        uint8_t seed_notes[2] = {50, 54};   /* D3, F#3: Hijaz on D */
        unsigned i;
        memset(&p, 0, sizeof p);
        pattern_generate_rebetiko(&p, 2, 6, 0x12345678u, seed_notes, 2);
        /* Drums: 18 steps, kick on the group starts, snare on the push. */
        assert(p.drum[0].len == 18);
        for (i = 0; i < 4; i++)
            assert(sm_get(p.drum[0].hit[0], (int)(i * 4)));
        assert(sm_get(p.drum[0].hit[1], 10));
        assert(sm_get(p.drum[0].hit[1], 16));
        for (i = 1; i < 18; i += 2)
            assert(sm_get(p.drum[0].hit[10], (int)i));
        /* Melody: 18 steps, Hijaz on D, the phrase starts with the seed notes. */
        assert(p.bass[2].len == 18);
        assert(p.bass[2].step[0].note == 50);
        assert(p.bass[2].step[1].note == 54);
        assert(p.bass[2].gen.root == 2 && p.bass[2].gen.scale == 6);
        check_phrase(&p.bass[2], 2, 6, 18);
        /* Bass: Synth 1 follows the harmony — each group start is that
         * group's chord root, the last push leans home on the fifth. */
        assert(p.bass[1].len == 18);
        assert(p.komp & 1u);
        assert(bstep_gate(&p.bass[1].step[0]) == G_NOTE && p.bass[1].step[0].note == 38);
        for (i = 0; i < 4; i++) {
            uint8_t notes[3], pc;
            pattern_rebetiko_chord(&p, (int)i, notes, &pc);
            assert(notes[0] >= 48 && notes[0] <= 59);
            assert(notes[1] > notes[0] && notes[2] > notes[1] && notes[2] <= 67);
            assert((notes[0] % 12) == pc);
            assert(bstep_gate(&p.bass[1].step[i * 4]) == G_NOTE &&
                   p.bass[1].step[i * 4].note == 36 + pc);
        }
        assert(p.bass[1].step[16].note == 45);
        /* The 303 A lane is silenced. */
        for (i = 0; i < NSTEPS; i++)
            assert(bstep_gate(&p.bass[0].step[i]) == G_REST);
        /* Determinism: the same seed notes give the same song. */
        memset(&q, 0, sizeof q);
        pattern_generate_rebetiko(&q, 2, 6, 0x12345678u, seed_notes, 2);
        assert(memcmp(&p, &q, sizeof p) == 0);
        /* The same notes in another key follow the first note's pitch class. */
        memset(&q, 0, sizeof q);
        {
            uint8_t other[2] = {55, 59};   /* G3, B3 */
            pattern_generate_rebetiko(&q, 0, 6, 0x12345678u, other, 2);
        }
        assert(q.bass[2].gen.root == 7);
        assert(q.bass[2].step[0].note == 55);
        assert(memcmp(&p.bass[2], &q.bass[2], sizeof p.bass[2]) != 0);
        /* No seed notes: the given root is used. */
        memset(&q, 0, sizeof q);
        pattern_generate_rebetiko(&q, 9, 6, 0x12345678u, NULL, 0);
        assert(q.bass[2].gen.root == 9);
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
            if (bstep_gate(&q.bass[1].step[i * 4]) == G_NOTE)
                assert(q.bass[1].step[i * 4].note == 36 + pc);
            assert(bstep_gate(&q.bass[1].step[i * 4]) ==
                   bstep_gate(&p.bass[1].step[i * 4]));
        }
    }
    puts("rebetiko pattern generator: zeibekiko, hijaz, seed, determinism, mutate OK");
    return 0;
}
