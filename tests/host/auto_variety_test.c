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
                /* exact AUTO styles: Acid/Dub/Ethnic/Minimal/
                 * Modulation, never Energy (or breakbeat) */
                CHECK(v.style == TEC_ACID || v.style == TEC_DUB ||
                      v.style == TEC_ETHNIC || v.style == TEC_MINIMAL ||
                      v.style == TEC_MODULATION,
                      "techno AUTO style %d not a techno style i=%d",
                      v.style, i);
                if (v.style == TEC_MINIMAL)
                    CHECK(v.tempo >= 122 && v.tempo <= 128,
                          "minimal tempo %d outside 122-128 i=%d", v.tempo, i);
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
                else if (v.style == TEC_MINIMAL ||
                         v.style == TEC_MODULATION)
                    CHECK(v.s3_preset == 1 || v.s3_preset == 7,
                          "minimal/modulation Synth 3 preset %d not pad/chord i=%d", v.s3_preset, i);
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
        /* remix recipe fixes kick/toms/cowbell in rebetiko: drum
         * variety now lives in hats/snare/rim/clap (22/32 measured) */
        CHECK(drums >= (tech ? 24 : 14), /* minimal drums: 15/32 measured */
              "drum patterns too few tech=%d (%d/32)", tech, drums);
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
    {   /* DRAFT WORLDS: 1000 AUTO draws cover all 4 worlds, each in its
         * own canonical dromos (HIJKAR is manual-only since 2026-12-24),
         * each world inside its tempo/density table, canonical dromos */
        int wc[4] = {0,0,0,0}, dc[5] = {0,0,0,0,0}, k;
        static const uint8_t tlo[4] = {124,116,110,132}, thi[4] = {128,121,116,140};
        static const uint8_t dlo[4] = {62,46,40,80}, dhi[4] = {70,56,50,92};
        for (k = 0; k < 1000; k++) {
            auto_vary_t v;
            pattern_auto_vary(0x9E3779B9u * (uint32_t)(k + 1), 0, &v);
            CHECK(v.world < 4 && v.dromos >= 6 && v.dromos <= 10, "world/dromos range k=%d", k);
            CHECK(v.world >= 4 || v.dromos == pattern_world_dromos(v.world),
                  "world %d dromos %d not canonical k=%d", v.world, v.dromos, k);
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
        for (k = 0; k < 4; k++) CHECK(dc[k] > 100, "dromos %d too rare %d", k, dc[k]);
        CHECK(dc[4] == 0, "HIJKAR in AUTO draws %d (manual only)", dc[4]);
        CHECK(pattern_world_dromos(0) == 6 && pattern_world_dromos(1) == 8 &&
              pattern_world_dromos(2) == 7 && pattern_world_dromos(3) == 9,
              "canonical world dromoi");
    }
    {   /* DRAFT3 longer melody: every new track, all genres, is the
         * full 4-bar / 64-step cycle (72 zeibekiko) */
        int k;
        static pattern_t q;
        for (k = 0; k < 400; k++) {
            pattern_init(&q, 1, 2);
            pattern_generate_techno(&q, 2, 0x9E3779B9u * (uint32_t)(k + 1), TEC_ACID);
            CHECK((q.drum[0].rsv[1] & 3) == 3, "techno loop code %d", q.drum[0].rsv[1] & 3);
            pattern_init(&q, 1, 2);
            pattern_generate_techno(&q, 2, 0x9E3779B9u * (uint32_t)(k + 1), TEC_BREAK);
            CHECK((q.drum[0].rsv[1] & 3) == 3, "breakbeat loop code %d", q.drum[0].rsv[1] & 3);
        }
        printf("loop code: always 4 bars / 64 steps (draft3)\n");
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
                if (a.world != w) {
                    pattern_world_apply(&a, w, seed);
                    a.dromos = pattern_world_dromos(w); /* ui.c forced world */
                }
                pattern_auto_vary_world(seed, w, &b);
                CHECK(!memcmp(&a, &b, sizeof a),
                      "forced-world cast recall differs k=%d w=%d", k, w);
            }
        }
        printf("pattern-cast recall: exact cast, forced style/world OK\n");
    }
    {   /* exact style distribution over 10000 AUTO draws:
         * acid 25 / dub 20 / ethnic 15 / minimal 20 / modulation 20,
         * and about one Acid in five at 134-138 BPM */
        int cnt[8] = {0,0,0,0,0,0,0,0}, k, acid_fast = 0;
        for (k = 0; k < 10000; k++) {
            auto_vary_t v;
            pattern_auto_vary(0x9E3779B9u * (uint32_t)(k + 1) ^ 0x51EDu, 1, &v);
            if (v.style < 8) cnt[v.style]++;
            CHECK(v.style != TEC_ENERGY, "AUTO drew Energy k=%d", k);
            if (v.style == TEC_ACID) {
                CHECK(v.tempo >= 126 && v.tempo <= 138,
                      "acid tempo %d outside 126-138 k=%d", v.tempo, k);
                if (v.tempo >= 134) acid_fast++;
            }
            if (v.style == TEC_MODULATION)
                CHECK(v.tempo >= 124 && v.tempo <= 131,
                      "modulation tempo %d outside 124-131 k=%d",
                      v.tempo, k);
            /* 303 filter character per style, clean always */
            CHECK(v.p303[9] == 1 && v.p303[8] <= 16,
                  "303 not clean style=%d k=%d", v.style, k);
            if (v.style == TEC_ACID)
                CHECK(v.p303[0] >= 62 && v.p303[1] >= 44,
                      "acid filter not bright k=%d", k);
            if (v.style == TEC_DUB)
                CHECK(v.p303[0] <= 54 && v.p303[1] <= 44,
                      "dub filter not dark k=%d", k);
            if (v.style == TEC_MINIMAL)
                CHECK(v.p303[0] <= 50 && v.p303[1] <= 36,
                      "minimal filter not darkest k=%d", k);
            if (v.style == TEC_MODULATION)
                CHECK(v.p303[1] >= 48 && v.p303[0] >= 52 &&
                      v.p303[0] <= 66,
                      "modulation filter not resonant-centred k=%d", k);
        }
        printf("AUTO styles/10000: Acid %d (fast %d) Dub %d Energy %d "
               "Ethnic %d Break %d BreakSoft %d Minimal %d "
               "Modulation %d\n",
               cnt[0], acid_fast, cnt[1], cnt[2], cnt[3], cnt[4],
               cnt[5], cnt[6], cnt[7]);
        CHECK(cnt[TEC_ACID] > 2200 && cnt[TEC_ACID] < 2800 &&
              cnt[TEC_DUB] > 1700 && cnt[TEC_DUB] < 2300 &&
              cnt[TEC_ETHNIC] > 1200 && cnt[TEC_ETHNIC] < 1800 &&
              cnt[TEC_MINIMAL] > 1700 && cnt[TEC_MINIMAL] < 2300 &&
              cnt[TEC_MODULATION] > 1700 && cnt[TEC_MODULATION] < 2300 &&
              cnt[TEC_ENERGY] == 0 && cnt[TEC_BREAK] == 0 &&
              cnt[TEC_BREAK_SOFT] == 0, "AUTO style distribution off");
        CHECK(acid_fast > cnt[TEC_ACID] / 7 &&
              acid_fast < cnt[TEC_ACID] / 3,
              "acid fast share off: %d/%d", acid_fast, cnt[TEC_ACID]);
    }
    {   /* cast algorithm versions (ChatGPT audit 2): live tuples
         * preserved exactly. Golden hashes measured on the live
         * 0.2.66 algorithm (2000 seeds, styles 0-5 + 4 worlds);
         * breakbeat Prodigy shape offsets are live behaviour here
         * (mixer-only is a separate pending decision). */
        int ver, style, world, k;
        static const uint32_t want_t[3] = {0x378da934u, 0xa8d00620u, 0xa8d00620u};
        static const uint32_t want_r[3] = {0xfb68b815u, 0xe3ef7789u, 0xe3ef7789u}; /* canonical world dromoi 2026-12-24 */
        for (ver = 0; ver < 3; ver++) {
            uint32_t ht = 2166136261u, hr = 2166136261u;
            pattern_cast_version(ver);
            for (k = 0; k < 2000; k++) {
                uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1) ^ 0xC0FFEEu;
                auto_vary_t v;
                for (style = 0; style < 6; style++) {
                    unsigned char t[4]; int j;
                    memset(&v, 0, sizeof v);
                    pattern_auto_vary_style(seed, style, &v);
                    t[0] = v.s1_preset; t[1] = v.s2_engine;
                    t[2] = v.s2_preset; t[3] = v.s3_preset;
                    for (j = 0; j < 4; j++) { ht ^= t[j]; ht *= 16777619u; }
                }
                for (world = 0; world < NWORLD; world++) {
                    unsigned char t[4]; int j;
                    memset(&v, 0, sizeof v);
                    pattern_auto_vary_world(seed, world, &v);
                    t[0] = v.s1_preset; t[1] = v.s2_engine;
                    t[2] = v.s2_preset; t[3] = v.s3_preset;
                    for (j = 0; j < 4; j++) { hr ^= t[j]; hr *= 16777619u; }
                }
            }
            printf("cast version %d tuples techno=%08x reb=%08x\n", ver, ht, hr);
            CHECK(ht == want_t[ver] && hr == want_r[ver],
                  "cast version %d tuple hash moved", ver);
        }
        pattern_cast_version(0);
    }
    {   /* track-aware cast (ChatGPT 15): guardrails + variety */
        int style, k, distinct[8] = {0,0,0,0,0,0,0,0};
        static unsigned char seen[8][11][9][8];
        memset(seen, 0, sizeof seen);
        for (style = 0; style < 8; style++) {
            for (k = 0; k < 300; k++) {
                uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1) ^ (uint32_t)(style * 7919);
                auto_vary_t v;
                static pattern_t q;
                pattern_auto_vary_style(seed, style, &v);
                pattern_init(&q, 1, 2);
                pattern_generate_techno(&q, v.root, seed, (uint8_t)style);
                pattern_cast_track(&q, &v, 1, seed);
                if (style == TEC_BREAK || style == TEC_BREAK_SOFT)
                    CHECK(v.s2_engine == 2 && v.s2_preset == 4,
                          "breakbeat cast not Prodigy style=%d k=%d", style, k);
                else
                    CHECK(v.s2_engine == 0,
                          "techno cast has strings style=%d k=%d", style, k);
                if (style == TEC_ETHNIC)
                    CHECK(v.s3_preset == 0 || v.s3_preset == 3 || v.s3_preset == 4,
                          "ethnic track cast chord S3 %d k=%d", v.s3_preset, k);
                CHECK(v.p303[9] == 1 && v.p303[8] <= 16,
                      "track cast 303 not clean style=%d k=%d", style, k);
                CHECK(v.s2_shape[1] <= 12 && v.s2_filt >= -8 && v.s2_filt <= 6,
                      "track cast filter over clean cap style=%d k=%d", style, k);
                if (v.s1_preset < 11 && v.s2_preset < 9 && v.s3_preset < 8 &&
                    !seen[style][v.s1_preset][v.s2_preset][v.s3_preset]) {
                    seen[style][v.s1_preset][v.s2_preset][v.s3_preset] = 1;
                    distinct[style]++;
                }
            }
            printf("track cast style %d distinct combos %d/300\n",
                   style, distinct[style]);
            CHECK(distinct[style] >= 8,
                  "track cast collapsed style=%d distinct=%d", style, distinct[style]);
        }
        /* rebetiko: strings only, bouzouki shape zero */
        for (k = 0; k < 300; k++) {
            uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1);
            auto_vary_t v;
            static pattern_t q;
            int j;
            pattern_auto_vary(seed, 0, &v);
            pattern_init(&q, 1, 2);
            q.bass[2].gen.density = v.density;
            pattern_generate_rebetiko_world(&q, v.root, v.dromos, seed, 0, 0, v.world);
            pattern_cast_track(&q, &v, 0, seed);
            CHECK(v.s2_engine == 2 && v.s2_preset <= 2,
                  "rebetiko track cast not strings k=%d preset=%d", k, v.s2_preset);
            if (v.s2_preset == 0)
                for (j = 0; j < 8; j++)
                    CHECK(v.s2_shape[j] == 0, "bouzouki shape moved k=%d", k);
        }
    }
    {   /* rebetiko stairs families 1/2 (ChatGPT audit 3): fam from
         * the same theme hash the firmware uses (replicated here),
         * contour must ascend/descend and land on the root */
        int k, n1 = 0, n2 = 0;
        for (k = 0; k < 600; k++) {
            uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1) ^ 0x57A125u;
            auto_vary_t v;
            static pattern_t q;
            uint32_t h = 2166136261u, d;
            int i, fam, len, prev = -1, root;
            pattern_auto_vary(seed, 0, &v);
            pattern_init(&q, 1, 2);
            q.bass[2].gen.density = v.density;
            pattern_generate_rebetiko_world(&q, v.root, v.dromos, seed, 0, 0, v.world);
            for (i = 18; i < 36; i++) {
                h = (h ^ q.bass[2].step[i].note) * 16777619u;
                h = (h ^ q.bass[2].step[i].flags) * 16777619u;
            }
            d = h ^ (60u * 0x9E3779B9u);
            d ^= d >> 16; d *= 0x7FEB352Du;
            d ^= d >> 15; d *= 0x846CA68Bu;
            d ^= d >> 16;
            fam = (int)(d & 7u);
            if (fam != 1 && fam != 2)
                continue;
            if (pattern_is_reb_darbuka(&q))
                continue; /* new recipe: intro is full theme, no stairs */
            pattern_apply_section(&q, SEC_INTRO, 0);
            len = pattern_is_hasapiko(&q) ? 16 : 18;
            root = q.bass[2].gen.root % 12;
            for (i = 0; i < len; i++) {
                int nt;
                if (bstep_gate(&q.bass[2].step[i]) != G_NOTE)
                    continue;
                nt = q.bass[2].step[i].note;
                if (prev >= 0) {
                    if (fam == 1)
                        CHECK(nt >= prev, "stairs up descends k=%d step=%d %d->%d",
                              k, i, prev, nt);
                    else
                        CHECK(nt <= prev, "stairs down ascends k=%d step=%d %d->%d",
                              k, i, prev, nt);
                }
                prev = nt;
            }
            CHECK(bstep_gate(&q.bass[2].step[len - 2]) == G_NOTE &&
                  q.bass[2].step[len - 2].note % 12 == root,
                  "stairs cadence not root k=%d fam=%d", k, fam);
            if (fam == 1) n1++; else n2++;
        }
        printf("stairs families checked: up %d down %d\n", n1, n2);
        /* darbuka recipe intro is full theme: stairs families retired */
        CHECK(n1 == 0 && n2 == 0, "stairs still present %d/%d", n1, n2);
    }
    {   /* draft3 style identities: acid families, modulation
         * repeat + curve, density order, breakbeat support,
         * rebetiko movement cast */
        static pattern_t q;
        int k, i;
        double fam_d[3] = {0,0,0}, fam_off[3] = {0,0,0};
        int fam_n[3] = {0,0,0};
        double dens[8] = {0,0,0,0,0,0,0,0};
        for (k = 0; k < 600; k++) {
            uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1) ^ 0xAC1Du;
            auto_vary_t v;
            int f = pattern_acid_family(seed, TEC_ACID);
            CHECK(f >= 0 && f < 3, "acid family %d", f);
            pattern_auto_vary_style(seed, TEC_ACID, &v);
            pattern_init(&q, 1, 2);
            pattern_generate_techno(&q, v.root, seed, TEC_ACID);
            fam_n[f]++;
            for (i = 0; i < 32; i++)
                if (bstep_gate(&q.bass[0].step[32 + i]) == G_NOTE) {
                    fam_d[f]++;
                    if ((i & 3) == 2) fam_off[f]++;
                }
        }
        for (i = 0; i < 3; i++) {
            fam_d[i] /= fam_n[i];
            fam_off[i] /= fam_n[i];
            printf("acid family %d n=%d 303 %.1f/32 offbeat %.1f\n",
                   i, fam_n[i], fam_d[i], fam_off[i]);
            CHECK(fam_n[i] > 120, "acid family %d too rare", i);
        }
        CHECK(fam_d[0] > fam_d[2] && fam_d[2] > fam_d[1],
              "acid family density order rolling>driving>syncopated");
        CHECK(fam_off[1] > fam_off[2],
              "syncopated offbeats not above driving");
        {   /* modulation: varied answer phrase, minor notes, clean curve */
            int rep = 0, n = 200;
            for (k = 0; k < n; k++) {
                uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1);
                auto_vary_t v;
                uint8_t curve[32];
                int lo = 255, hi = 0;
                pattern_auto_vary_style(seed, TEC_MODULATION, &v);
                pattern_init(&q, 1, 2);
                pattern_generate_techno(&q, v.root, seed,
                                        TEC_MODULATION);
                if (!memcmp(&q.bass[0].step[32], &q.bass[0].step[48],
                            16 * sizeof(bstep_t)))
                    rep++;
                for (i = 0; i < 32; i++)
                    if (bstep_gate(&q.bass[0].step[32 + i]) == G_NOTE) {
                        int rel = ((int)q.bass[0].step[32 + i].note -
                                   v.root) % 12;
                        if (rel < 0) rel += 12;
                        CHECK(rel != 4 && rel != 6 && rel != 11,
                              "modulation note outside MIN/DOR/PHRY rel=%d", rel);
                    }
                pattern_modulation_curve(q.bass[0].gen.seed, curve);
                for (i = 0; i < 32; i++) {
                    if (curve[i] < lo) lo = curve[i];
                    if (curve[i] > hi) hi = curve[i];
                    CHECK(curve[i] >= 34 && curve[i] <= 96,
                          "modulation curve %d outside clean range",
                          curve[i]);
                }
                CHECK(hi - lo >= 30, "modulation curve too flat");
            }
            printf("modulation exact repeat %d/%d (varied answers)\n", rep, n);
            CHECK(rep < n / 2, "modulation phrase still exact-repeats %d/%d", rep, n);
        }
        {   /* density order: minimal/dub sparse, acid/modulation
             * dense; synth roles present in every style */
            int style;
            for (style = 0; style < 8; style++) {
                double s2 = 0;
                for (k = 0; k < 200; k++) {
                    uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1) ^
                                    (uint32_t)(style * 7919);
                    auto_vary_t v;
                    pattern_auto_vary_style(seed, style, &v);
                    pattern_init(&q, 1, 2);
                    pattern_generate_techno(&q, v.root, seed,
                                            (uint8_t)style);
                    for (i = 0; i < 32; i++) {
                        if (bstep_gate(&q.bass[0].step[32 + i]) ==
                            G_NOTE)
                            dens[style]++;
                        if (bstep_gate(&q.bass[2].step[32 + i]) ==
                            G_NOTE)
                            s2++;
                    }
                }
                dens[style] /= 200;
                printf("style %d 303 %.1f/32 s2 %.1f/32\n",
                       style, dens[style], s2 / 200);
            }
            CHECK(dens[TEC_MINIMAL] < dens[TEC_DUB] &&
                  dens[TEC_DUB] < dens[TEC_ETHNIC] &&
                  dens[TEC_ETHNIC] < dens[TEC_ACID],
                  "303 density order minimal<dub<ethnic<acid");
            CHECK(dens[TEC_MODULATION] > 16,
                  "modulation phrase not complex/dense");
        }
        {   /* breakbeat: 303 never on an accented guitar move,
             * riff bar 2 varies */
            int under = 0, diff = 0, n = 300, bar, j;
            for (k = 0; k < n; k++) {
                uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1);
                auto_vary_t v;
                int style = (k & 1) ? TEC_BREAK_SOFT : TEC_BREAK;
                pattern_auto_vary_style(seed, style, &v);
                pattern_init(&q, 1, 2);
                pattern_generate_techno(&q, v.root, seed,
                                        (uint8_t)style);
                for (bar = 0; bar < 2; bar++)
                    for (j = 0; j < 3; j++) {
                        int at = 32 + bar * 16 +
                                 (j == 0 ? 0 : j == 1 ? 8 : 10);
                        if (bstep_gate(&q.bass[2].step[at]) == G_NOTE &&
                            (q.bass[2].step[at].flags & 4) &&
                            bstep_gate(&q.bass[0].step[at]) == G_NOTE)
                            under++;
                    }
                if (memcmp(&q.bass[2].step[32], &q.bass[2].step[48],
                           16 * sizeof(bstep_t)))
                    diff++;
            }
            printf("breakbeat 303 under guitar moves %d, riff "
                   "bar2 differs %d/%d\n", under, diff, n);
            CHECK(under == 0, "303 fights the guitar move");
            CHECK(diff > n / 2, "riff bar 2 rarely varies");
        }
        {   /* rebetiko movement cast: busy -> bouzouki (shape
             * zero), strings only; answer opens near theme end */
            int busy_n = 0, busy_b = 0, alt = 0, near = 0, ans = 0;
            for (k = 0; k < 600; k++) {
                uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1);
                auto_vary_t v;
                int n = 0, pv = -1, mv = 0, reg = 0, last = -1;
                int first_ans = -1;
                pattern_auto_vary(seed, 0, &v);
                pattern_init(&q, 1, 2);
                q.bass[2].gen.density = v.density;
                pattern_generate_rebetiko_world(&q, v.root, v.dromos,
                                                seed, 0, 0, v.world);
                for (i = 18; i < 48; i++)
                    if (bstep_gate(&q.bass[2].step[i]) == G_NOTE) {
                        int nt = q.bass[2].step[i].note;
                        n++; reg += nt;
                        if (pv >= 0)
                            mv += nt > pv ? nt - pv : pv - nt;
                        pv = nt;
                        if (i < 36) last = nt;
                        else if (first_ans < 0) first_ans = nt;
                    }
                if (last >= 0 && first_ans >= 0) {
                    int d = first_ans > last ? first_ans - last
                                             : last - first_ans;
                    ans++;
                    if (d <= 5) near++;
                }
                {
                    int busy = n * 2 >= 34 || reg / n >= 68 || mv >= 48;
                    pattern_cast_track(&q, &v, 0, seed);
                    CHECK(v.s2_engine == 2 && v.s2_preset <= 2,
                          "rebetiko lead not strings preset=%d",
                          v.s2_preset);
                    if (v.s2_preset == 0)
                        for (i = 0; i < 8; i++)
                            CHECK(v.s2_shape[i] == 0,
                                  "bouzouki shape touched");
                    if (busy) {
                        busy_n++;
                        if (v.s2_preset == 0) busy_b++;
                    } else if (v.s2_preset != 0)
                        alt++;
                }
            }
            printf("rebetiko busy->bouzouki %d/%d alt %d answer "
                   "near theme end %d/%d\n", busy_b, busy_n, alt,
                   near, ans);
            CHECK(busy_b == busy_n, "busy theme not bouzouki");
            CHECK(alt > 20, "tzouras/baglamas never cast");
            CHECK(near > ans * 3 / 5,
                  "answer rarely opens near theme end");
        }
    }
    {   /* rebetiko remix recipe (cast version 3): bouzouki always,
         * kithara kompania 20-28/48-56, no TECHNO PLUCK (4), no
         * CONGA/CLAVE/MARAC kit, stable kick + DUM/TEK, no cowbell
         * in every section; old patterns (bit clear) untouched. */
        int k, sec, worlds = 0, sparse_n = 0;
        long sparse_win = 0, full_win = 0;
        long sec_notes[4] = {0,0,0,0}; int sec_tracks[4] = {0,0,0,0};
        int tempo_max = 0;
        pattern_cast_version(3);
        for (k = 0; k < 400; k++) {
            uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1);
            auto_vary_t v;
            pattern_t q;
            pattern_auto_vary(seed, 0, &v);
            pattern_init(&q, 1, 2);
            q.bass[2].gen.density = v.density;
            pattern_generate_rebetiko_world(&q, v.root, v.dromos,
                                            seed, 0, 0, v.world);
            pattern_cast_track(&q, &v, 0, seed);
            CHECK(v.s2_preset == 0, "remix lead not bouzouki %d", v.s2_preset);
            CHECK(v.s3_preset != 4, "remix TECHNO PLUCK");
            CHECK(v.komp[1] == 1 && v.komp[0] >= 48 && v.komp[0] <= 56 &&
                  v.komp[2] >= 20 && v.komp[2] <= 28,
                  "remix kompania %d %d %d", v.komp[0], v.komp[1], v.komp[2]);
            CHECK(!v.kit[9] && !v.kit[10] && !v.kit[11], "remix latin kit");
            {   static const uint8_t rlo[4] = {118,112,106,124};
                static const uint8_t rhi[4] = {124,118,112,130};
                CHECK(v.world < 4 && v.tempo >= rlo[v.world] &&
                      v.tempo <= rhi[v.world],
                      "remix slower tempo world %d %d", v.world, v.tempo); }
            CHECK(v.tempo <= 130, "tempo cap 130 exceeded %d", v.tempo);
            if (v.tempo > tempo_max) tempo_max = v.tempo;
            { int sec3, st3, len3 = pattern_is_hasapiko(&q) ? 16 : 18;
              for (sec3 = 0; sec3 < 4; sec3++) { pattern_t d3 = q;
                pattern_apply_section(&d3, sec3, 0);
                for (st3 = 0; st3 < len3; st3++)
                  if (bstep_gate(&d3.bass[2].step[st3]) == G_NOTE) sec_notes[sec3]++;
                sec_tracks[sec3]++; } }
            CHECK(pattern_is_reb_remix(&q), "remix bit not set");
            /* slowdrums: only bit 7 is new; the intermediate drafts'
             * bits 16/32/64 stay clear on new tracks, so their saved
             * patterns (and live/slow ones) read clear here. Cast
             * above already proved slow-exact for sparse tracks too:
             * bouzouki, kompania 48-56/20-28, no TECHNO PLUCK. */
            CHECK(!(q.drum[0].rsv[0] & 0x70u), "old draft bits set %d",
                  q.drum[0].rsv[0]);
            if (pattern_is_reb_central_sparse(&q)) {
                /* sparse only fast: DUB never, tempo >= 115 */
                CHECK(v.tempo >= 115, "sparse slow tempo %d", v.tempo);
                CHECK(v.world != 2, "sparse DUB");
                sparse_n++;
                {   /* stored theme/answer FULL; intro/ending and
                     * every other lane/drums identical to the same
                     * track with the bit clear, in all 4 phases;
                     * central windows thinned, bouzouki only */
                    int len = pattern_is_hasapiko(&q) ? 16 : 18, st;
                    int th = 0, an = 0, sec2, ph, lane, row;
                    for (st = 0; st < len; st++) {
                        if (bstep_gate(&q.bass[2].step[18 + st]) == G_NOTE) th++;
                        if (bstep_gate(&q.bass[2].step[36 + st]) == G_NOTE) an++;
                    }
                    CHECK(th >= 7 && an >= 7,
                          "stored not full theme %d answer %d", th, an);
                    for (sec2 = 0; sec2 < 4; sec2++)
                        for (ph = 0; ph < 4; ph++) {
                            pattern_t a = q, b = q;
                            int na = 0, nb = 0;
                            b.drum[0].rsv[0] &=
                                (uint8_t)~REB_CENTRAL_SPARSE;
                            a.drum[0].rsv[1] = (uint8_t)(
                                (a.drum[0].rsv[1] &
                                 (3u | REB_DARBUKA_RSV1)) | (ph << 2));
                            b.drum[0].rsv[1] = a.drum[0].rsv[1];
                            pattern_apply_section(&a, sec2, 0);
                            pattern_apply_section(&b, sec2, 0);
                            for (lane = 0; lane < 4; lane++)
                                for (st = 0; st < len; st++) {
                                    if (lane == 2 &&
                                        (sec2 == 1 || sec2 == 2))
                                        continue;
                                    CHECK(a.bass[lane].step[st].note ==
                                          b.bass[lane].step[st].note &&
                                          a.bass[lane].step[st].flags ==
                                          b.bass[lane].step[st].flags,
                                          "slow-exact lane%d sec%d ph%d st%d",
                                          lane, sec2, ph, st);
                                }
                            for (row = 0; row < NDRUM; row++)
                                for (st = 0; st < len; st++)
                                    CHECK(sm_get(a.drum[0].hit[row], st) ==
                                          sm_get(b.drum[0].hit[row], st),
                                          "drums differ row%d sec%d ph%d st%d",
                                          row, sec2, ph, st);
                            if (sec2 == 1 || sec2 == 2) {
                                for (st = 0; st < len; st++) {
                                    if (bstep_gate(&a.bass[2].step[st])
                                            == G_NOTE) na++;
                                    if (bstep_gate(&b.bass[2].step[st])
                                            == G_NOTE) nb++;
                                }
                                CHECK(na >= 3 && na <= 8 && na <= nb,
                                      "central count sec%d ph%d %d vs %d",
                                      sec2, ph, na, nb);
                                if (!ph) {
                                    sparse_win += na; full_win += nb;
                                }
                            }
                        }
                }
            }
            worlds |= 1 << v.world;
            /* DARBUKA draft: new tracks carry rsv[1] bit 4; kick
             * CONTINUOUS every 4 steps over the 72-step cycle
             * ((ph*len+st)%4==0, accent on the kick, techno
             * backbeat/offbeat on the same grid in THEME/ANSWER)
             * and the membrane
             * DUM/TEK figure exact in every section and phase,
             * rim/cowbell/MT silent. Intro discreet subset, ending
             * sparse stopping before the close. */
            CHECK(pattern_is_reb_darbuka(&q), "darbuka bit not set");
            for (sec = 0; sec < 4; sec++) {
                int len = pattern_is_hasapiko(&q) ? 16 : 18, st, ph;
                for (ph = 0; ph < 4; ph++) {
                    pattern_t d = q;
                    d.drum[0].rsv[1] = (uint8_t)(
                        (d.drum[0].rsv[1] & (3u | REB_DARBUKA_RSV1)) |
                        (ph << 2));
                    pattern_apply_section(&d, sec, ph == 3);
                    for (st = 0; st < len; st++) {
                        int dum, tek;
                        if (sec == 0) {          /* INTRO subset */
                            dum = st == 8; tek = st == 6;
                        } else if (sec == 3) {   /* ENDING sparse */
                            dum = st == 2;
                            tek = len == 18 ? (st == 4 || st == 6)
                                            : st == 3;
                        } else if (len == 18) {  /* zeibekiko full */
                            dum = st == 2 || st == 8 || st == 14;
                            tek = st == 4 || st == 6 || st == 12 ||
                                  st == 16;
                        } else {                 /* hasapiko full */
                            dum = st == 2 || st == 8;
                            tek = st == 3 || st == 6 || st == 11 ||
                                  st == 14;
                        }
                        CHECK(sm_get(d.drum[0].hit[0], st) ==
                              ((ph * len + st) % 4 == 0),
                              "darbuka kick sec%d ph%d step%d",
                              sec, ph, st);
                        CHECK(sm_get(d.drum[0].accent, st) ==
                              ((ph * len + st) % 4 == 0),
                              "darbuka accent sec%d ph%d step%d",
                              sec, ph, st);
                        if (sec == 1 || sec == 2) {
                            CHECK(sm_get(d.drum[0].hit[1], st) ==
                                  ((ph * len + st) % 8 == 4),
                                  "darbuka snare sec%d ph%d step%d",
                                  sec, ph, st);
                            CHECK(sm_get(d.drum[0].hit[9], st) ==
                                  ((ph * len + st) % 4 == 2),
                                  "darbuka ohat sec%d ph%d step%d",
                                  sec, ph, st);
                        }
                        CHECK(!sm_get(d.drum[0].hit[7], st),
                              "darbuka cowbell");
                        CHECK(!sm_get(d.drum[0].hit[5], st),
                              "darbuka rim");
                        CHECK(!sm_get(d.drum[0].hit[3], st),
                              "darbuka MT");
                        CHECK(sm_get(d.drum[0].hit[2], st) == dum,
                              "darbuka DUM sec%d ph%d step%d",
                              sec, ph, st);
                        CHECK(sm_get(d.drum[0].hit[4], st) == tek,
                              "darbuka TEK sec%d ph%d step%d",
                              sec, ph, st);
                    }
                }
            }
            if (k < 8) {
                /* old saved (bit clear) = exactly remix-slow drums */
                int len = pattern_is_hasapiko(&q) ? 16 : 18, st;
                pattern_t o = q;
                o.drum[0].rsv[1] &= (uint8_t)~REB_DARBUKA_RSV1;
                CHECK(!pattern_is_reb_darbuka(&o), "old bit reads set");
                for (sec = 0; sec < 4; sec++) {
                    pattern_t d = o;
                    pattern_apply_section(&d, sec, 0);
                    for (st = 0; st < len; st++) {
                        CHECK(sm_get(d.drum[0].hit[0], st) ==
                              (st % 4 == 0), "old kick step%d", st);
                        CHECK(sm_get(d.drum[0].hit[2], st) ==
                              (len == 18 ? (st == 0 || st == 8 ||
                                            st == 16)
                                         : (st == 0 || st == 8)),
                              "old DUM step%d", st);
                        CHECK(sm_get(d.drum[0].hit[4], st) ==
                              (st == 2 || st == 6 || st == 10 ||
                               st == 14), "old TEK step%d", st);
                    }
                }
            }
            if (fails > 20) break;
        }
        pattern_cast_version(0);
        CHECK(worlds == 15, "remix worlds %d", worlds);
        CHECK(sparse_n > 0 && sparse_n < 320, /* central-sparse rare in minimal draft */
              "sparse share %d/400 not fast-only portion", sparse_n);
        CHECK(sparse_win < full_win, "central not thinned %ld vs %ld",
              sparse_win, full_win);
        printf("bouzouki notes/track intro %.2f build %.2f drop %.2f ending %.2f tempo_max %d\n",
               (double)sec_notes[0]/sec_tracks[0], (double)sec_notes[1]/sec_tracks[1],
               (double)sec_notes[2]/sec_tracks[2], (double)sec_notes[3]/sec_tracks[3], tempo_max);
        CHECK(sec_notes[0] > sec_notes[1] && sec_notes[3] > sec_notes[2],
              "intro/ending not fuller than centre %ld %ld %ld %ld",
              sec_notes[0], sec_notes[1], sec_notes[2], sec_notes[3]);
        CHECK(tempo_max <= 130, "tempo_max %d > 130", tempo_max);
        printf("rebetiko remix recipe OK (400 seeds, 4 sections, "
               "central-sparse %d/400, central notes %ld vs full %ld)\n",
               sparse_n, sparse_win, full_win);
    }
    {   /* TECHNO2 drum variety (Jiannis 2026-12-23: claps in every
         * song/stage, same intro): 400 tracks, clap share per
         * section, intro drum distinctness, dark cast sanity. */
        int k, sec, clap_sec[4] = {0,0,0,0}, snare_sec[4] = {0,0,0,0};
        int role_n[4] = {0,0,0,0}, acid_notes = 0, tonic_bass = 0, bass_notes = 0;
        int intro_seen = 0, dark_dromos = 0;
        static uint32_t intro_sig[400];
        static uint32_t sig303[400]; int sec303[4]={0,0,0,0}, intro_s3=0, uniq303=0;
        pattern_cast_version(4);
        for (k = 0; k < 400; k++) {
            uint32_t seed = 0x9E3779B9u * (uint32_t)(k + 1);
            auto_vary_t v;
            pattern_t q;
            pattern_auto_vary(seed, 0, &v);
            if (v.dromos == 6 || v.dromos == 7 || v.dromos == 9)
                dark_dromos++;
            pattern_init(&q, 1, 2);
            q.bass[2].gen.density = v.density;
            pattern_generate_rebetiko_world(&q, v.root, v.dromos,
                                            seed, 0, 0, v.world);
            pattern_cast_track(&q, &v, 0, seed);
            CHECK(pattern_is_reb_techno2(&q), "techno2 bit not set");
            /* SERIOUS TECHNO: dark short SYNTH 3 only, low knobs,
             * dark bass only, 303 dark except acid role, kompania
             * guitar-only behind bouzouki. */
            CHECK(v.s3_preset == 2 || v.s3_preset == 3 ||
                  v.s3_preset == 5, /* audible minimal: stab/acid-line/rolling, never techno-bass */
                  "serious s3 preset %d", v.s3_preset);
            CHECK(v.s3_knob[0] >= 50 && v.s3_knob[0] <= 58 &&
                  v.s3_knob[1] >= 44 && v.s3_knob[1] <= 56 &&
                  v.s3_knob[2] >= 48 && v.s3_knob[2] <= 60 &&
                  v.s3_knob[3] >= 36 && v.s3_knob[3] <= 52,
                  "serious s3 knobs %d %d %d %d", v.s3_knob[0],
                  v.s3_knob[1], v.s3_knob[2], v.s3_knob[3]);
            CHECK(v.s1_preset == 0 || v.s1_preset == 1 ||
                  v.s1_preset == 8 || v.s1_preset == 9 ||
                  v.s1_preset == 10, /* Dark Growl(6)/Long Sub(7) banned */
                  "serious bass preset %d", v.s1_preset);
            CHECK(v.komp[1] == 1 && v.komp[0] >= 48 && v.komp[0] <= 56 &&
                  v.komp[2] >= 20 && v.komp[2] <= 28, /* Greek kompania live */
                  "serious kompania %d %d %d", v.komp[0], v.komp[1],
                  v.komp[2]);
            role_n[pattern_reb_303_role(&q)]++;
            if (pattern_reb_303_role(&q) == 0)
                CHECK(v.p303[0] >= 64 && v.p303[0] <= 74 && v.p303[1] >= 48 && /* audible, no screech */
                      v.p303[2] >= 58 && v.p303[3] <= 44,
                      "acid 303 not biting/short cut %d reso %d env %d dec %d",
                      v.p303[0], v.p303[1], v.p303[2], v.p303[3]);
            else
                CHECK(v.p303[0] >= 52 && v.p303[3] <= 44,
                      "303 role %d inaudible/trumpet cut %d dec %d",
                      pattern_reb_303_role(&q), v.p303[0], v.p303[3]);
            for (sec = 0; sec < 4; sec++) {
                pattern_t d = q;
                int len = pattern_is_hasapiko(&q) ? 16 : 18, st;
                int has_cp = 0, has_sd = 0;
                uint32_t sig = 2166136261u;
                pattern_apply_section(&d, sec, 0);
                for (st = 0; st < len; st++) {
                    if (sm_get(d.drum[0].hit[6], st)) has_cp = 1;
                    if (sm_get(d.drum[0].hit[1], st)) has_sd = 1;
                    if (sec == 0) {
                        int row;
                        for (row = 0; row < NDRUM; row++) {
                            sig ^= (uint32_t)sm_get(d.drum[0].hit[row], st)
                                   + (uint32_t)(row * 31 + st);
                            sig *= 16777619u;
                        }
                    }
                }
                { int st2; for (st2=0;st2<len;st2++){
                    if (d.bass[0].step[st2].flags & 1) sec303[sec]++;
                    if (sec==0 && (d.bass[3].step[st2].flags & 1)) intro_s3++;
                    if (sec==2){ sig ^= (uint32_t)((d.bass[0].step[st2].flags&1)?(d.bass[0].step[st2].note%12+12-v.root%12)%12+1:0)+st2*17u; sig*=16777619u; }
                  } if (sec==2) sig303[k]=sig; }
                clap_sec[sec] += has_cp;
                snare_sec[sec] += has_sd;
                if (sec == 2) {
                    for (st = 0; st < len; st++) {
                        if (d.bass[0].step[st].flags & 1) acid_notes++;
                        if (d.bass[1].step[st].flags & 1) {
                            bass_notes++;
                            if (d.bass[1].step[st].note % 12 == v.root % 12 ||
                                d.bass[1].step[st].note % 12 == (v.root + 7) % 12)
                                tonic_bass++;
                        }
                    }
                }
                if (sec == 0)
                    intro_sig[k] = sig;
            }
        }
        pattern_cast_version(0);
        {   int i2, j2;
            for (i2 = 0; i2 < 400; i2++) {
                int seen = 0;
                for (j2 = 0; j2 < i2; j2++)
                    if (intro_sig[j2] == intro_sig[i2]) seen = 1;
                if (!seen) intro_seen++;
            } }
        printf("techno2 drums 400: clap intro %d%% build %d%% drop %d%% "
               "ending %d%%; snare intro %d%% build %d%% drop %d%%; "
               "intro drum patterns distinct %d/400; dark dromos %d/400\n",
               clap_sec[0] * 100 / 400, clap_sec[1] * 100 / 400,
               clap_sec[2] * 100 / 400, clap_sec[3] * 100 / 400,
               snare_sec[0] * 100 / 400, snare_sec[1] * 100 / 400,
               snare_sec[2] * 100 / 400, intro_seen, dark_dromos);
        CHECK(clap_sec[0] < 60, "clap intro %d/400 too often", clap_sec[0]);
        CHECK(clap_sec[2] == 0,
              "clap drop %d/400 minimal has no clap", clap_sec[2]);
        CHECK(clap_sec[3] == 0, "clap ending %d", clap_sec[3]);
        CHECK(snare_sec[2] > 280, "snare drop %d/400 too rare", snare_sec[2]);
        CHECK(intro_seen > 25, "intro drums distinct %d/400 minimal families", intro_seen);
        CHECK(dark_dromos > 150 && dark_dromos < 350, /* all dromoi live, Rast/Hijkar back */
              "dark dromos %d/400", dark_dromos);
        printf("303 roles acid %d bass %d rolling %d sparse %d /400; "
               "303 notes/drop %.2f; tonic bass %d/%d\n",
               role_n[0], role_n[1], role_n[2], role_n[3],
               acid_notes / 400.0, tonic_bass, bass_notes);
        CHECK(role_n[0] > 90 && role_n[0] < 200, "acid share %d/400", role_n[0]);
        CHECK(role_n[1] > 50 && role_n[2] > 40 && role_n[3] > 40,
              "303 variety %d %d %d", role_n[1], role_n[2], role_n[3]);
        { int i2,j2; for(i2=0;i2<400;i2++){int seen=0;for(j2=0;j2<i2;j2++)if(sig303[j2]==sig303[i2])seen=1;if(!seen)uniq303++;} }
        printf("303 hybrid motif distinct %d/400; notes intro %.2f theme %.2f drop %.2f ending %.2f; intro SYNTH3 notes %d\n",
               uniq303, sec303[0]/400.0, sec303[1]/400.0, sec303[2]/400.0, sec303[3]/400.0, intro_s3);
        CHECK(uniq303 > 280, "303 motif distinct %d/400 too same", uniq303);
        /* AUDIBLE MINIMAL (2026-12-24): 303 + SYNTH 3 play in
         * intro and ending too, answer densest. */
        CHECK(sec303[0] > 1200 && intro_s3 > 800, "intro 303/s3 inaudible %d %d", sec303[0], intro_s3);
        CHECK(sec303[1] < sec303[2] && sec303[3] > 1200, "sections not distinct/audible %d %d %d", sec303[1], sec303[2], sec303[3]);
        CHECK(tonic_bass * 100 >= bass_notes * 95,
              "bass not tonic techno %d/%d", tonic_bass, bass_notes);
    }
    if (fails)
        printf("auto variety: %d FAILURES\n", fails);
    else
        printf("auto variety: spread wide, identity kept OK\n");
    return fails != 0;
}
