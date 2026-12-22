/* SPDX-License-Identifier: GPL-3.0-only */
/* Cast version recall test (ChatGPT audits 2026-12-20 + intro/
 * ending draft audit 2). Modes:
 *   gen            draft algorithm (16 combos)
 *   recall-live    live 0.2.65/0.2.66 hybrid-born (8 combos,
 *                  hybrid seating) -- tuples must equal live golden
 *   recall-old     pre-hybrid (8 combos, no hybrid seating)
 * Golden tuple hashes are asserted in auto_variety_test.c; this
 * program dumps whole-cast hashes per mode for cross-tree checks.
 * The ui.c mixer/SYNTH3-level half is restore-guarded in
 * auto_apply_vary (live recall SYNTH 3 level 127, draft 112). */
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
    int live = argc > 1 && !strcmp(argv[1], "recall-live");
    const char *mode = argc > 1 ? argv[1] : "gen";
    (void)recall;   /* base build: no gate to raise */
    int style, world, k;
    uint32_t h_tec = 2166136261u, h_brk = 2166136261u, h_reb = 2166136261u;
    long n_tec = 0, n_brk = 0, n_reb = 0;
    long gen_seated_tec = 0;   /* techno casts with hybrid 303 volume */
    if (recall)
        pattern_cast_version(2);
    if (live)
        pattern_cast_version(1);
    for (k = 0; k < 2000; k++) {
        uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1) ^ 0xC0FFEEu;
        auto_vary_t v;
        for (style = 0; style < NTEC_STYLE; style++) {
            pattern_auto_vary_style(seed, style, &v);
            /* Breakbeat is only TEC_BREAK/TEC_BREAK_SOFT; TEC_MINIMAL
             * (and any later techno style) sits after them in the
             * enum and must count as techno, not breakbeat. */
            if (style != TEC_BREAK && style != TEC_BREAK_SOFT) {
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
    if (recall || live)
        pattern_cast_version(0);
    printf("mode=%s techno casts=%ld hash=%08x breakbeat casts=%ld hash=%08x "
           "rebetiko casts=%ld hash=%08x techno303vol112=%ld\n",
           mode, n_tec, h_tec, n_brk, h_brk,
           n_reb, h_reb, gen_seated_tec);
    return 0;
}
