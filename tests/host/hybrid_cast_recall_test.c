/* SPDX-License-Identifier: GPL-3.0-only */
/* Hybrid cast recall test (ChatGPT audit 2026-12-20, round 2).
 *
 * Spec (round 3): an OLD saved pattern (live-generated, exact seed
 * record) recalls its base cast exactly; a HYBRID-BORN pattern
 * (complement seed marker) recalls its generation seating exactly.
 * Generation keeps the approved seating.
 *
 * This program dumps a hash of the whole auto_vary_t cast for every
 * style/world over many seeds, in one of three modes:
 *   gen            cast as generation draws it
 *   recall-old     ui.c cast_apply for an old pattern:
 *                  pattern_hybrid_cast_recall(1) around derivation
 *   recall-hybrid  ui.c cast_apply for a hybrid-born pattern:
 *                  pattern_hybrid_cast_recall(0), as generation
 * Hybrid code is unconditional from 0.2.65. Expected relations
 * (verified against the round-4 draft / live base builds):
 *   recall-old    == live 0.2.64 base gen (old patterns untouched)
 *   recall-hybrid == gen                  (hybrid-born exact)
 *   gen           != base gen             (seating applies, techno
 *                                          and breakbeat; rebetiko
 *                                          cast hash stays equal)
 * The ui.c mixer-trim half of the seating is restore-guarded in
 * auto_apply_vary and covered by the pattern-cast scenario's mixer
 * level expectations in the combined host build. */
#include <stdio.h>
#include <string.h>
#include "seq/pattern.h"

static uint32_t fnv(const void *p, size_t n, uint32_t h)
{
    const unsigned char *b = (const unsigned char *)p;
    size_t i;
    for (i = 0; i < n; i++) {
        h ^= b[i];
        h *= 16777619u;
    }
    return h;
}

int main(int argc, char **argv)
{
    int recall = argc > 1 && !strcmp(argv[1], "recall-old");
    const char *mode = argc > 1 ? argv[1] : "gen";
    (void)recall;   /* base build: no gate to raise */
    int style, world, k;
    uint32_t h_tec = 2166136261u, h_brk = 2166136261u, h_reb = 2166136261u;
    long n_tec = 0, n_brk = 0, n_reb = 0;
    long gen_seated_tec = 0;   /* techno casts with hybrid 303 volume */
    if (recall)
        pattern_hybrid_cast_recall(1);
    for (k = 0; k < 2000; k++) {
        uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1) ^ 0xC0FFEEu;
        auto_vary_t v;
        for (style = 0; style < NTEC_STYLE; style++) {
            pattern_auto_vary_style(seed, style, &v);
            if (style < TEC_BREAK) {
                h_tec = fnv(&v, sizeof v, h_tec);
                n_tec++;
                if (v.p303[7] == 112)
                    gen_seated_tec++;
            } else {
                h_brk = fnv(&v, sizeof v, h_brk);
                n_brk++;
            }
        }
        for (world = 0; world < NWORLD; world++) {
            pattern_auto_vary_world(seed, world, &v);
            h_reb = fnv(&v, sizeof v, h_reb);
            n_reb++;
        }
    }
    if (recall)
        pattern_hybrid_cast_recall(0);
    printf("mode=%s techno casts=%ld hash=%08x breakbeat casts=%ld hash=%08x "
           "rebetiko casts=%ld hash=%08x techno303vol112=%ld\n",
           mode, n_tec, h_tec, n_brk, h_brk,
           n_reb, h_reb, gen_seated_tec);
    return 0;
}
