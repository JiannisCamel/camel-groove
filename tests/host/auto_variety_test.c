/* SPDX-License-Identifier: GPL-3.0-only */
/* AUTO variety measurement: 32 seeds per kind through
 * pattern_auto_vary + the generators, counting how different the
 * tracks really are. Prints the distributions; checks the spread
 * stays wide and the identity holds (rebetiko: plucked strings lead,
 * tempo 120-128; ethnic techno 0.2.38: the 0.2.26 acid base,
 * electronic cast only -- Synth 2 VA Resonant Stab/Sub Square/
 * Detuned Lead or FM Sub FM/FM Lead (never PLUCK, never Dub Stab),
 * SYNTH 3 techno bank TECHNO STAB/ACID LEAD/ACID LINE/TECHNO PAD/
 * CHORD STAB (0.2.39),
 * tempo 126-134). */
#include <stdio.h>
#include <string.h>
#include "seq/pattern.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static pattern_t P[32];
static int distinct_drum(void)
{
    int d = 0, i, j;
    for (i = 0; i < 32; i++) {
        int seen = 0;
        for (j = 0; j < i; j++)
            if (!memcmp(P[i].drum, P[j].drum, sizeof P[i].drum))
                seen = 1;
        if (!seen)
            d++;
    }
    return d;
}
static int distinct_u8(const uint8_t *v, int n, int max)
{
    static uint8_t seen[256];
    int i, d = 0;
    memset(seen, 0, sizeof seen);
    for (i = 0; i < n; i++)
        if (v[i] <= max && !seen[v[i]]) { seen[v[i]] = 1; d++; }
    return d;
}

int main(void)
{
    int tech, i;
    for (tech = 0; tech < 2; tech++) {
        uint8_t root[32], tempo[32], swing[32], form[32], s3[32], s1[32], s2e[32], s2p[32];
        int combo[32], dry = 0;
        int tmin = 999, tmax = 0, drums;
        for (i = 0; i < 32; i++) {
            auto_vary_t v;
            uint32_t seed = 0x12340000u + (uint32_t)i * 2654435761u;
            pattern_auto_vary(seed, tech, &v);
            root[i] = v.root; tempo[i] = v.tempo; swing[i] = v.swing; form[i] = v.form;
            s3[i] = v.s3_preset; s1[i] = v.s1_preset; s2e[i] = v.s2_engine; s2p[i] = v.s2_preset;
            combo[i] = v.s1_preset * 100 + v.s2_preset * 10 + v.s3_preset;
            if (tech && !v.s2_rev && !v.s2_dly) dry++;
            if (v.tempo < tmin) tmin = v.tempo;
            if (v.tempo > tmax) tmax = v.tempo;
            CHECK(v.root < 12 && v.form < 4 && v.s3_preset < 8 && v.s1_preset < 11,
                  "vary out of range tech=%d i=%d", tech, i);
            if (tech) {
                CHECK(v.style < 4, "techno style range i=%d", i);
                CHECK(v.tempo >= 118 && v.tempo <= 140,
                      "techno tempo %d outside 118-140 i=%d", v.tempo, i);
                CHECK(v.s2_engine == 0 && v.s2_preset != 4 && /* draft quality: Detuned Lead 6 in cast */
                      v.s2_preset <= 8,
                      "techno Synth 2 not VA stab cast (eng %d preset %d i=%d)",
                      v.s2_engine, v.s2_preset, i);
                /* 0.2.42: sends drawn low/dry, never the old fixed 14/28 */
                CHECK(v.s2_rev <= 10 && v.s2_dly <= 18,
                      "techno Synth 2 sends too wet rev %d dly %d i=%d",
                      v.s2_rev, v.s2_dly, i);
                CHECK(v.swing <= 4, "ethnic swing %d tsifteteli i=%d", v.swing, i);
                /* 0.2.43: ethnic SYNTH 3 is non-chord (0/3/4) so no minor
                 * third fights the Hijaz major third; other styles keep
                 * the pad/stab/chord bar-head layer (1/2/7) */
                if (v.style == TEC_ETHNIC)
                    CHECK(v.s3_preset == 0 || v.s3_preset == 3 || v.s3_preset == 4,
                          "ethnic Synth 3 preset %d is a chord stack i=%d", v.s3_preset, i);
                else
                    CHECK(v.s3_preset == 1 || v.s3_preset == 2 || v.s3_preset == 7,
                          "techno Synth 3 preset %d not techno cast i=%d", v.s3_preset, i);
                CHECK(v.komp[0] == 0, "ethnic kompania must be silent i=%d", i);
            }
            if (!tech)
                CHECK(v.s2_engine == 2, "rebetiko Synth 2 must stay plucked strings (i=%d)", i);
            /* AUTO balance (0.2.25): no harsh cast, capped knobs */
            CHECK(v.s1_preset != 2 && v.s1_preset != 3 && v.s1_preset != 4 && v.s1_preset != 6,
                  "AUTO Synth 1 harsh preset %d tech=%d i=%d", v.s1_preset, tech, i);
            if (tech && v.s2_engine == 0)
                CHECK(v.s2_preset != 4 && /* draft quality: Detuned Lead 6 in cast */ v.s2_preset <= 8,
                      "AUTO Synth 2 VA preset %d outside techno cast i=%d", v.s2_preset, i);
            if (v.s2_engine == 1)
                CHECK(v.s2_preset == 5 || v.s2_preset == 6,
                      "AUTO Synth 2 FM harsh preset %d i=%d", v.s2_preset, i);
            CHECK(v.s3_knob[0] <= (tech ? 98 : 82) && v.s3_knob[1] <= (tech ? 78 : 64) && v.s3_knob[2] <= 72 && v.s3_knob[3] <= 72,
                  "AUTO SYNTH 3 knobs over cap tech=%d i=%d", tech, i);
            CHECK(v.p303[1] <= 68 && v.p303[4] <= 64 && v.p303[0] <= 86,
                  "AUTO 303 over cap tech=%d i=%d", tech, i);
            CHECK(v.p303[9] != 2 || v.p303[8] <= 16, "AUTO 303 RAT too hot i=%d", i);
            CHECK(v.komp[0] <= 76 && v.komp[2] <= 60, "AUTO kompania over cap i=%d", i);
            pattern_init(&P[i], 1, 2);
            P[i].bass[2].gen.density = 70;
            if (tech)
                pattern_generate_techno(&P[i], v.root, seed, v.style);
            else
                pattern_generate_rebetiko(&P[i], v.root, v.dromos, seed, 0, 0);
            P[i].swing = v.swing;
            P[i].komp |= (uint8_t)(v.form << KOMP_FORM_SHIFT);
            /* count the full groove (DROP/ANSWER), not the sparse intro
             * window generation opens on (0.2.36) */
            pattern_apply_section(&P[i], SEC_ANSWER, 0);
        }
        drums = distinct_drum();
        printf("%s 32 AUTO: roots %d, tempos %d (%d-%d BPM), swing %d, forms %d, "
               "S3 presets %d, S1 presets %d, S2 engines %d, S2 presets %d, drum patterns %d\n",
               tech ? "ETHNIC TECHNO " : "TECHNO REBETIKO",
               distinct_u8(root, 32, 11), distinct_u8(tempo, 32, 255), tmin, tmax,
               distinct_u8(swing, 32, 100), distinct_u8(form, 32, 3),
               distinct_u8(s3, 32, 7), distinct_u8(s1, 32, 10),
               distinct_u8(s2e, 32, 2), distinct_u8(s2p, 32, 8), drums);
        CHECK(distinct_u8(root, 32, 11) >= 6, "roots too few tech=%d", tech);
        CHECK(distinct_u8(tempo, 32, 255) >= 6, "tempos too few tech=%d", tech);
        CHECK(distinct_u8(form, 32, 3) >= 3, "forms too few tech=%d", tech);
        CHECK(distinct_u8(s3, 32, 7) >= 3, "S3 presets too few tech=%d", tech);
        CHECK(distinct_u8(s1, 32, 10) >= 5, "S1 presets too few tech=%d", tech);
        CHECK(drums >= 24, "drum patterns too few tech=%d (%d/32)", tech, drums);
        if (tech) {
            int dc = 0, a, b;
            for (a = 0; a < 32; a++) {
                int seen = 0;
                for (b = 0; b < a; b++)
                    if (combo[b] == combo[a]) seen = 1;
                if (!seen) dc++;
            }
            printf("techno cast combos distinct %d/32, dry Synth 2 sends %d/32\n", dc, dry);
            CHECK(tmin >= 118 && tmax <= 140, "techno tempo range %d-%d", tmin, tmax);
            CHECK(distinct_u8(s2p, 32, 8) >= 4, "techno Synth 2 stab presets too few"); /* 0.2.42 VA cast */
            CHECK(dc >= 12, "techno matched cast combos too few (%d/32)", dc);
        } else {
            CHECK(tmin >= 110 && tmax <= 140, "rebetiko world tempo range %d-%d", tmin, tmax);
            CHECK(distinct_u8(s2p, 32, 3) >= 2, "rebetiko instruments too few");
        }
    }
    {   /* DRAFT WORLDS: 1000 AUTO draws cover all 4 worlds + 5 dromoi,
         * each world inside its tempo/density table, canonical dromos */
        int wc[4] = {0,0,0,0}, dc[5] = {0,0,0,0,0}, k;
        static const uint8_t tlo[4] = {124,116,110,132}, thi[4] = {128,121,116,140};
        static const uint8_t dlo[4] = {62,46,40,80}, dhi[4] = {70,56,50,92};
        for (k = 0; k < 1000; k++) {
            auto_vary_t v;
            pattern_auto_vary(0x9E3779B9u * (uint32_t)(k + 1), 0, &v);
            CHECK(v.world < 4 && v.dromos >= 6 && v.dromos <= 10, "world/dromos range k=%d", k);
            if (v.world < 4) {
                wc[v.world]++;
                CHECK(v.tempo >= tlo[v.world] && v.tempo <= thi[v.world],
                      "world %d tempo %d", v.world, v.tempo);
                CHECK(v.density >= dlo[v.world] && v.density <= dhi[v.world],
                      "world %d density %d", v.world, v.density);
            }
            if (v.dromos >= 6 && v.dromos <= 10) dc[v.dromos - 6]++;
            CHECK(!(v.s3_preset == 1 && (v.dromos == 6 || v.dromos == 8 || v.dromos == 10)),
                  "minor PAD over major-third dromos %d k=%d", v.dromos, k);
        }
        printf("worlds/1000: PIRAEUS %d SMYRNA %d DUB %d HASAPIKO %d; "
               "dromoi HIJ %d OUSAK %d RAST %d SABAH %d HIJKAR %d\n",
               wc[0], wc[1], wc[2], wc[3], dc[0], dc[1], dc[2], dc[3], dc[4]);
        for (k = 0; k < 4; k++) CHECK(wc[k] > 150, "world %d too rare %d", k, wc[k]);
        for (k = 0; k < 5; k++) CHECK(dc[k] > 100, "dromos %d too rare %d", k, dc[k]);
        CHECK(pattern_world_dromos(0) == 6 && pattern_world_dromos(1) == 8 &&
              pattern_world_dromos(2) == 7 && pattern_world_dromos(3) == 9,
              "canonical world dromoi");
    }
    {   /* loop-length draw (0.2.43): 20/35/45 over 400 seeds; the old
         * (h>>24)%100 roll biased it to roughly 9/38/53 */
        int cnt[3] = {0, 0, 0}, k;
        static pattern_t q;
        for (k = 0; k < 400; k++) {
            pattern_init(&q, 1, 2);
            pattern_generate_techno(&q, 2, 0x9E3779B9u * (uint32_t)(k + 1), TEC_ACID);
            cnt[(q.drum[0].rsv[1] & 3) - 1]++;   /* codes 1/2/3 = 1/2/4 bars */
        }
        printf("loop codes over 400 seeds: %d/%d/%d (target 80/140/180)\n",
               cnt[0], cnt[1], cnt[2]);
        CHECK(cnt[0] > 55 && cnt[0] < 105, "loop code 0 count %d", cnt[0]);
        CHECK(cnt[1] > 110 && cnt[1] < 170, "loop code 1 count %d", cnt[1]);
        CHECK(cnt[2] > 145 && cnt[2] < 215, "loop code 2 count %d", cnt[2]);
    }
    {   /* DRAFT pattern-cast: forcing the pattern's stored style
         * reproduces the exact cast generation drew (techno and
         * breakbeat), and a forced breakbeat always seats the
         * Prodigy preset 4 -- an old saved pattern can never recall
         * the wrong genre's instruments. */
        int k;
        for (k = 0; k < 200; k++) {
            uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1);
            auto_vary_t a, b;
            pattern_auto_vary(seed, 1, &a);
            pattern_auto_vary_style(seed, a.style, &b);
            CHECK(a.s1_preset == b.s1_preset && a.s2_engine == b.s2_engine &&
                  a.s2_preset == b.s2_preset && a.s3_preset == b.s3_preset &&
                  !memcmp(a.kit, b.kit, sizeof a.kit) && a.style == b.style,
                  "techno cast recall differs k=%d", k);
            pattern_auto_vary_break(seed, &a);
            pattern_auto_vary_style(seed, a.style, &b);
            CHECK(a.s1_preset == b.s1_preset && a.s2_engine == b.s2_engine &&
                  a.s2_preset == b.s2_preset && a.s3_preset == b.s3_preset &&
                  !memcmp(a.kit, b.kit, sizeof a.kit) && a.style == b.style,
                  "breakbeat cast recall differs k=%d", k);
            pattern_auto_vary_style(seed, TEC_BREAK, &b);
            CHECK(b.s2_engine == 2 && b.s2_preset == 4,
                  "forced breakbeat cast not Prodigy k=%d", k);
            pattern_auto_vary_style(seed, TEC_BREAK_SOFT, &b);
            CHECK(b.s2_engine == 2 && b.s2_preset == 4,
                  "forced soft breakbeat cast not Prodigy k=%d", k);
        }
        /* rebetiko recall: the stored world's cast is byte-identical
         * to generation's, random and forced world alike. The old
         * unconditional world re-apply seated the DUB minor PAD over
         * generation's TECHNO PLUCK swap on major-third dromoi
         * (1,475/10,000 codes): the sound changed on pattern return. */
        for (k = 0; k < 1000; k++) {
            uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1);
            auto_vary_t a, b;
            int w;
            pattern_auto_vary(seed, 0, &a);
            pattern_auto_vary_world(seed, a.world, &b);
            CHECK(!memcmp(&a, &b, sizeof a),
                  "rebetiko cast recall differs k=%d world=%d s3 %d->%d",
                  k, a.world, a.s3_preset, b.s3_preset);
            for (w = 0; w < 4; w++) {
                pattern_auto_vary(seed, 0, &a);
                if (a.world != w)
                    pattern_world_apply(&a, w, seed);
                pattern_auto_vary_world(seed, w, &b);
                CHECK(!memcmp(&a, &b, sizeof a),
                      "forced-world cast recall differs k=%d w=%d", k, w);
            }
        }
        printf("pattern-cast recall: exact cast, forced style/world OK\n");
    }
    if (fails)
        printf("auto variety: %d FAILURES\n", fails);
    else
        printf("auto variety: spread wide, identity kept OK\n");
    return fails != 0;
}
