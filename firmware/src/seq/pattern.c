/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X pattern defaults. */
#include "pattern.h"
#include "tb3po.h"
#include "dsp/drum808.h"          /* the drum rows' names (D8_BD, D8_SD, ...) */

void pattern_init(pattern_t *p, uint32_t seed_a, uint32_t seed_b)
{
    uint32_t i, b;
    uint8_t *z = (uint8_t *)p;
    for (i = 0; i < sizeof *p; i++)
        z[i] = 0;
    for (i = 0; i < NKIT; i++) {
        p->drum[i].len = 16;
        p->drum[i].rate = RATE_16;
    }
    for (b = 0; b < NSEQ_BASS; b++) {
        bpart_t *bp = &p->bass[b];
        bp->len = 16;
        bp->rate = RATE_16;
        bp->dir = DIR_FWD;
        bp->transpose = 24;
        tb3po_defaults(&bp->gen, b == 0 ? seed_a : seed_b ^ (0x9E3779B9u * (uint32_t)b));
        if (b)
            bp->gen.base_oct = 2;     /* VA synth sits an octave above the acid bass by default */
        if (b == 3)
            bp->gen.scale = 6;        /* Synth 3: Hijaz by default (techno synth line) */
        for (i = 0; i < NSTEPS; i++) {
            bp->step[i].note = (uint8_t)(12 * (bp->gen.base_oct + 1) + bp->gen.root);
            bp->step[i].flags = G_REST;
        }
    }
}


/* A small, allocation-free generator. It favours the root on strong beats,
 * keeps notes in the selected scale, and introduces rests, accents and slides.
 * The seed makes a generated phrase reproducible and easy to save in a project. */
static uint32_t melodic_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0x6D2B79F5u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static const uint16_t melodic_scales[11] = {
    0x0AB5u, /* major:         0 2 4 5 7 9 11 */
    0x05ADu, /* natural minor: 0 2 3 5 7 8 10 */
    0x06ADu, /* dorian:        0 2 3 5 7 9 10 */
    0x05ABu, /* phrygian:      0 1 3 5 7 8 10 */
    0x04A9u, /* minor pent.:   0 3 5 7 10 */
    0x0295u, /* major pent.:   0 2 4 7 9 */
    0x05B3u, /* hijaz:         0 1 4 5 7 8 10 (rebetiko) */
    0x05ABu, /* ousak:         0 1 3 5 7 8 10 (dromos) */
    0x06B5u, /* rast:          0 2 4 5 7 9 10 (dromos) */
    0x059Du, /* sabah:         0 2 3 4 7 8 10 (dromos) */
    0x09B3u, /* hijazkar:      0 1 4 5 7 8 11 (dromos) */
};


/* Long-loop draw (0.2.38): 1/2/4 bars, larger preferred. Hash of the
 * generation seed only -- no RNG stream is consumed, so the material
 * and cast drawn for a seed are exactly as before. */
static uint8_t loop_draw_code(uint32_t seed)
{
    /* DRAFT3 longer melody (Jiannis): every NEW generated track, all
     * genres, runs the full 4-bar cycle -- 64 steps techno/breakbeat/
     * hasapiko, 72 zeibekiko -- and the lead walks a melodic arc over
     * the four bars (loop_phase_overlay). Old saved patterns keep the
     * code they were saved with and play exactly as before. */
    (void)seed;
    return 3;
}
int pattern_loop_bars(const pattern_t *p)
{
    int code = p ? (p->drum[0].rsv[1] & 3) : 0;
    if (p && (p->komp & KOMP_ARRANGE) && (p->rsv[0] & PAT_LOOP8) && code == 3)
        return 8; /* >64: 128 techno/break/hasapiko, 144 zeibekiko */
    return code == 3 ? 4 : code == 2 ? 2 : 1;
}
int pattern_loop_phase(const pattern_t *p)
{
    int ph = p ? ((p->drum[0].rsv[1] >> 2) & 3) : 0;
    if (p && pattern_loop_bars(p) == 8 && (p->rsv[0] & PAT_PHASE_HI)) ph += 4;
    return ph;
}
static void loop_set_phase(pattern_t *p, int phase)
{
    p->drum[0].rsv[1] = (uint8_t)((p->drum[0].rsv[1] &
                                   (3u | REB_DARBUKA_RSV1 |
                                    REB_TECHNO2_RSV1 | 0xC0u)) |
                                  ((unsigned)(phase & 3) << 2));
    p->rsv[0] = (uint8_t)((p->rsv[0] & ~PAT_PHASE_HI) |
                          (phase & 4 ? PAT_PHASE_HI : 0));
}

/* DRAFT HASAPIKO (Jiannis 2026-12-17, idea 4): the HASAPIKO ACID
 * world plays true hasapiko 2/4 -- a 16-sixteenth phrase (two 2/4
 * bars) instead of the zeibekiko 18. The stored THEME/ANSWER keep
 * their 18-step slots (steps 19-36 / 37-54) so the edit store, lock
 * and project format do not move; only the playing window, drums,
 * bass, kompania chops and cadences shrink to 16. Flag: drum[0]
 * rsv[0] bit 2 (ethnic style lives in bits 0-1). */
#define REB_HASAPIKO 4u
int pattern_is_hasapiko(const pattern_t *p)
{
    return p && (p->komp & KOMP_REBETIKO) &&
           (p->drum[0].rsv[0] & REB_HASAPIKO) != 0;
}
int pattern_is_reb_remix(const pattern_t *p)
{
    return p && (p->komp & KOMP_REBETIKO) &&
           (p->drum[0].rsv[0] & REB_REMIX) != 0;
}
int pattern_is_reb_darbuka(const pattern_t *p)
{
    return p && (p->komp & KOMP_REBETIKO) &&
           (p->drum[0].rsv[1] & REB_DARBUKA_RSV1) != 0;
}
int pattern_is_reb_techno2(const pattern_t *p)
{
    return p && (p->komp & KOMP_REBETIKO) &&
           (p->drum[0].rsv[1] & REB_TECHNO2_RSV1) != 0;
}
int pattern_reb_303_role(const pattern_t *p)
{
    return p ? (p->drum[0].rsv[1] >> 6) & 3 : REB_303_ACID;
}
/* TWO TURNTABLES marker: see pattern.h. The techno deck's seed and
 * tonic live on its own lanes (303 + Synth 1, gen.scale 0 = MIN);
 * nothing in the techno derivation may read the melody lane, the
 * stored theme, the world or the dromos. */
int pattern_is_reb_two_deck(const pattern_t *p)
{
    return p && (p->komp & (KOMP_REBETIKO | KOMP_ARRANGE)) ==
                    (KOMP_REBETIKO | KOMP_ARRANGE) &&
           pattern_is_reb_techno2(p) &&
           p->bass[0].gen.scale == 0 && p->bass[1].gen.scale == 0 &&
           p->bass[0].gen.root <= 11 &&
           p->bass[0].gen.root == p->bass[1].gen.root &&
           p->bass[0].gen.seed != 0 &&
           p->bass[0].gen.seed == p->bass[1].gen.seed;
}
static uint32_t tech_draw(const pattern_t *p, uint32_t salt)
{
    uint32_t h = p->bass[0].gen.seed ^ (salt * 0x9E3779B9u) ^ 0x7EC0DEC1u;
    h ^= h >> 16; h *= 0x7FEB352Du;
    h ^= h >> 15; h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}
int pattern_is_reb_deck10(const pattern_t *p)
{   /* GREEK10 marker in unused Synth 3 gen fields (old patterns:
     * density/slide are tb3po defaults, never this pair) */
    return pattern_is_reb_two_deck(p) && p->bass[3].gen.density == 0xD3 &&
           p->bass[3].gen.slide == 0x3C;
}
int pattern_reb_deck10_style(const pattern_t *p)
{
    int st = p->bass[3].gen.accent ^ 0x5A;
    return (st == TEC_ACID || st == TEC_DUB || st == TEC_MINIMAL ||
            st == TEC_MODULATION) ? st : TEC_MINIMAL;
}
static void apply_techno(pattern_t *p, int section, int fill);
static int tech_root(const pattern_t *p)
{
    return p->bass[0].gen.root % 12;
}
/* Role draw: pure hash of the generation seed. Acid lead is the
 * minority (about 1 in 5); bass/soft/sparse share the rest, so the
 * 303 is not acid in almost every track (Jiannis 2026-12-23). */
static uint8_t reb_303_role_draw(uint32_t seed)
{
    uint32_t h = (seed ^ 0x303BEEFu) * 2654435761u;
    h ^= h >> 16;
    h %= 20u;
    return (uint8_t)(h < 7u ? REB_303_ACID
                     : h < 12u ? REB_303_BASS
                     : h < 16u ? REB_303_SOFT : REB_303_SPARSE);
    /* acid 35 / bass 25 / rolling-dark 20 / sparse 20: real acid
     * heard sometimes, never in every track (Jiannis 2026-12-23) */
}
int pattern_is_reb_long_greek(const pattern_t *p)
{
    return p && (p->komp & KOMP_REBETIKO) &&
           (p->drum[0].rsv[0] & REB_LONG_GREEK) != 0;
}
int pattern_is_reb_central_sparse(const pattern_t *p)
{
    return p && (p->komp & KOMP_REBETIKO) &&
           (p->drum[0].rsv[0] & REB_CENTRAL_SPARSE) != 0;
}
/* Central-sparse draw: a pure hash of the generation seed -- no RNG
 * stream is consumed, so cast/tempo/drums/material for a code are
 * exactly the remix-slow draft's; only the central bouzouki windows
 * of a drawn track are contained. Percentages are the central
 * draft's reb_sparse_draw: sparse only where it is fast (Jiannis:
 * slow tracks are OK as they are) -- hasapiko mostly, fast PIRAEUS
 * often, SMYRNA rarely, ZEIBEKIKO DUB never. */
static uint32_t reb_sparse_hash(uint32_t seed)
{
    uint32_t h = (seed ^ 0x53504152u) * 2654435761u;   /* "SPAR" */
    h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15;
    return h;
}
static int reb_len(const pattern_t *p)
{
    return pattern_is_hasapiko(p) ? 16 : 18;
}
/* DRAFT8: world in rsv[0] bits 0-1 (old projects read 0=PIRAEUS),
 * bit 2 stays HASAPIKO. No format/size change. */
static int reb_world(const pattern_t *p)
{
    return p ? (p->drum[0].rsv[0] & 3) : 0;
}
int pattern_reb_world(const pattern_t *p)
{
    if (!p || !(p->komp & KOMP_REBETIKO))
        return -1;
    return pattern_is_hasapiko(p) ? 3 : reb_world(p);
}

/* 0.2.36 phrase generator (clean-room, general arranging principles only:
 * harmony first, one small motif repeated, variation only at phrase
 * boundaries, a cadence home). The old generator picked every note
 * independently: ~77% density, >50% leaps of 5+ semitones, no motif.
 * Now an 8-step motif (rhythm + stepwise contour) is drawn once and
 * repeated A A A B over a i-bII-i-V Hijaz progression (other scales:
 * i-ii-i-V scale triads): strong steps snap to the cell's chord tones,
 * weak steps keep the motif's passing notes, the B cell ends on the
 * root. Density chooses the motif's notes per 8 steps, so a lead at
 * density ~50 sounds ~50% with real pauses. */
static const uint8_t motif_rhythm[6][8] = {
    /* notes-per-8 templates, 8 variants each (bit = step in the cell).
     * DRAFT variety (seeds.md sec.9 D): 4 -> 8 variants; the sparse
     * rows were the duplicate-theme bottleneck. Original 4 first. */
    {0x51, 0x45, 0x49, 0x29, 0x15, 0x61, 0x89, 0x23},   /* 3 notes */
    {0x55, 0x59, 0x65, 0x53, 0x35, 0x95, 0x69, 0x4B},   /* 4 notes */
    {0x5D, 0x75, 0x6D, 0x5B, 0x3D, 0x6B, 0xD5, 0xB5},   /* 5 notes */
    {0x7D, 0xDD, 0xF5, 0x7B, 0x77, 0x6F, 0x5F, 0xDB},   /* 6 notes */
    {0xFD, 0xF7, 0xDF, 0xFE, 0xFB, 0xEF, 0xBF, 0x7F},   /* 7 notes: every missing step */
    {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF},   /* 8 notes (density 100) */
};
void pattern_generate_melodic(bpart_t *part, uint8_t root, uint8_t scale,
                              uint8_t density, uint8_t complexity,
                              uint8_t octave_range, uint32_t seed)
{
    /* DRAFT variety (seeds.md sec.9 C): hash-mix the seed -- raw xorshift
     * low bits correlate the motif with the root/world draws made from
     * the same seed. Stored gen.seed stays the caller's seed. */
    uint32_t r = seed * 2654435761u;
    int i, len, cell, ncells, ndeg = 0, per8, tmpl;
    int deg[12], motif_deg[8], motif_pos[8], nmotif = 0, dcur, dlo, dhi, droot;
    uint16_t mask;
    /* progression per 8-step cell: chord-root semitone + chord tones.
     * Hijaz: i {0,4,7} - bII {1,5,8} - i - V {7,11,14}. */
    static const int8_t prog_hijaz[4][4] = {
        {0, 0, 4, 7}, {1, 1, 5, 8}, {0, 0, 4, 7}, {7, 7, 0, 7}};  /* V cell: melody stays in Hijaz (root/5th over the dominant; the kompania's V has the major 3rd) */
    r ^= r >> 16;
    if (!part) return;
    if (root > 11) root = 0;
    if (scale > 10) scale = 0;
    if (density > 100) density = 100;
    if (complexity > 100) complexity = 100;
    if (octave_range < 1) octave_range = 1;
    if (octave_range > 4) octave_range = 4;
    len = part->len;
    if (len < 1 || len > NSTEPS) len = 16;
    mask = melodic_scales[scale];
    for (i = 0; i < 12; ++i)
        if (mask & (1u << i)) deg[ndeg++] = i;
    if (!ndeg) return;
    for (i = 0; i < NSTEPS; ++i) {
        part->step[i].note = (uint8_t)(60 + root);
        part->step[i].flags = G_REST;
    }
    part->gen.root = root;
    part->gen.scale = scale;
    part->gen.density = density;
    part->gen.oct_range = octave_range;
    part->gen.seed = seed;
    if (!density) return;               /* density zero is a true mute */
    per8 = (density * 8 + 50) / 100;
    if (per8 < 3) per8 = 3;
    if (per8 > 6 && density < 88) per8 = 6;
    if (per8 > 8) per8 = 8;
    tmpl = motif_rhythm[per8 - 3][melodic_rng(&r) & 7u];
    if (complexity > 70 && (melodic_rng(&r) & 1u))
        tmpl = (tmpl & 0x55) | ((tmpl << 1) & 0xAA);  /* syncopated variant */
    for (i = 0; i < 8; i++)
        if (tmpl & (1 << i)) motif_pos[nmotif++] = i;
    /* the motif's contour: a stepwise walk around the register centre.
     * Degree index d maps to deg[d % ndeg] + 12 * (d / ndeg); the root
     * degree droot sits at 48 + root + 12 * (octave_range - 1) for
     * octave_range 1, centred for wider ranges. */
    droot = ndeg * (octave_range - 1);
    if (octave_range > 1) droot = ndeg;         /* centre of the range */
    dlo = 0;
    dhi = ndeg * octave_range;
    dcur = droot;
    for (i = 0; i < nmotif; i++) {
        uint32_t rv = melodic_rng(&r);
        int mv;
        if (i == 0) {
            mv = (int)(rv % 3u) - 1;            /* start on/near the root */
            if (mv < 0) mv = 0;
            dcur = droot + mv * 2;              /* root or the third */
        } else {
            int roll = (int)(rv % 100u);
            if (roll < 55) mv = (rv & 0x100u) ? 1 : -1;         /* stepwise */
            else if (roll < 80) mv = (rv & 0x100u) ? 2 : -2;    /* a third */
            else if (roll < 92) mv = 0;                          /* repeat */
            else mv = (rv & 0x100u) ? 3 : -3;                    /* rare leap */
            if (complexity < 30 && mv > 2) mv = 2;
            if (complexity < 30 && mv < -2) mv = -2;
            /* DRAFT dromoi phrasing: each dromos leans on its own
             * characteristic degrees (index into the scale), so OUSAK
             * speaks differently from PHRY though the notes match.
             * HIJ b2/maj3, OUSAK min3/5th, RAST maj3/6th,
             * SABAH min3/b4, HIJKAR b2/maj7. Pull only when near. */
            if (scale >= 6 && scale <= 10 && (rv % 100u) < 38u) {
                static const int8_t ch[5][2] = {{1,2},{2,4},{2,5},{2,3},{1,6}};
                int t1 = droot + ch[scale - 6][0], t2 = droot + ch[scale - 6][1];
                int tgt = (dcur + mv - t1 < t2 - dcur - mv) ? t1 : t2;
                if (tgt - (dcur + mv) >= -2 && tgt - (dcur + mv) <= 2)
                    mv = tgt - dcur;
            }
            /* gravity: far from centre, walk back */
            if (dcur > droot + ndeg / 2 && mv > 0) mv = -mv;
            if (dcur < droot - ndeg / 2 && mv < 0) mv = -mv;
            dcur += mv;
            if (dcur < dlo) dcur = dlo + (dlo - dcur);
            if (dcur > dhi) dcur = dhi - (dcur - dhi);
            if (dcur < dlo) dcur = dlo;
            if (dcur > dhi) dcur = dhi;
        }
        motif_deg[i] = dcur;
    }
    ncells = (len + 7) / 8;
    for (cell = 0; cell < ncells; cell++) {
        int is_b = (cell % 4) == 3 || cell == ncells - 1;
        int chord[3], j;
        if (scale == 6) {
            const int8_t *pr = prog_hijaz[cell % 4];
            chord[0] = pr[1]; chord[1] = pr[2]; chord[2] = pr[3];
        } else {
            /* progression per dromos, not one shape for all:
             * OUSAK i-iv-i-v, RAST I-IV-I-v, SABAH i-III-i-v,
             * HIJKAR i-bII-i-V; others keep i-ii-i-V */
            static const uint8_t prog_all[5][4] = {
                {0,1,0,4},{0,3,0,4},{0,3,0,4},{0,2,0,4},{0,1,0,4}};
            static const uint8_t prog_deg[4] = {0, 1, 0, 4};
            int k = (scale >= 6 && scale <= 10
                         ? prog_all[scale - 6][cell % 4]
                         : prog_deg[cell % 4]) % ndeg;
            chord[0] = deg[k];
            chord[1] = deg[(k + 2) % ndeg];
            chord[2] = deg[(k + 4) % ndeg];
        }
        for (j = 0; j < nmotif; j++) {
            int pos = cell * 8 + motif_pos[j];
            int d = motif_deg[j], semi, note;
            if (pos >= len) break;
            /* DRAFT QUALITY phrase variation: a repeated A cell is not
             * a photocopy -- its last note may step aside, the third
             * cell answers a degree higher/lower in the middle, and
             * the B cell may thin one middle note so the cadence
             * breathes. Same motif, living phrase. */
            if (!is_b && cell > 0 && j == nmotif - 1 &&
                (melodic_rng(&r) % 100u) < 30u)
                d += (r & 0x40u) ? 1 : -1;
            /* A-A-B (18 steps): the second A answers, not photocopies --
             * one middle note steps a degree aside (measured AA
             * identical 84% in OUSAK/RAST before this) */
            if (cell == 1 && j == nmotif / 2 && nmotif > 3 &&
                (melodic_rng(&r) % 100u) < 45u)
                d += (r & 0x40u) ? 1 : -1;
            if (cell == 2 && j > 0 && j < nmotif - 1 &&
                (melodic_rng(&r) % 100u) < 45u)
                d += (r & 0x40u) ? 1 : -1;
            if (is_b && nmotif > 3 && j == nmotif / 2 &&
                (melodic_rng(&r) % 100u) < 35u)
                continue;               /* B cell breathes before home */
            if (is_b && j == nmotif - 1)
                d = droot;                      /* cadence: home on the root */
            else if (is_b && j == nmotif - 2 && nmotif > 2) {
                /* approach home the dromos way: HIJ/OUSAK from b2,
                 * RAST from 2, SABAH from min3, HIJKAR from maj7 below */
                static const int8_t appr[5] = {1, 1, 1, 1, -1};
                d = droot + (scale >= 6 && scale <= 10 ? appr[scale - 6] : 1);
            }
            semi = deg[((d % ndeg) + ndeg) % ndeg] + 12 * (d / ndeg);
            if (motif_pos[j] == 0 && !(is_b && j >= nmotif - 2)) {  /* cell head = chord tone; mid-cell keeps the stepwise motif */
                /* strong step: snap to the nearest chord tone (harmony
                 * first), keeping the motif's register */
                int best = semi, bd = 99, o, c;
                for (o = -12; o <= 12; o += 12)
                    for (c = 0; c < 3; c++) {
                        int cand = chord[c] + o + 12 * (semi / 12);
                        int dd = cand > semi ? cand - semi : semi - cand;
                        if (dd < bd) { bd = dd; best = cand; }
                    }
                semi = best;
            }
            note = 48 + root + semi;
            if (note < 36) note += 12;
            if (note > 95) note -= 12;
            part->step[pos].note = (uint8_t)note;
            part->step[pos].flags = G_NOTE;
            if (motif_pos[j] == 0)
                part->step[pos].flags |= BS_ACCENT;
            else if ((melodic_rng(&r) % 100u) < (unsigned)(complexity / 4))
                part->step[pos].flags |= BS_ACCENT;
            if (j + 1 < nmotif && motif_pos[j + 1] == motif_pos[j] + 1 &&
                (melodic_rng(&r) % 100u) < (unsigned)(complexity / 6))
                part->step[pos].flags |= BS_SLIDE;
        }
    }
    /* the phrase's last step always lands home, whatever the template.
     * DRAFT A-A-B: in the 18-step zeibekiko phrase the B is the last
     * two steps -- approach note in the dromos' own voice, then home
     * -- so the ending is smooth by construction (was smooth only
     * 67%: the B cell's approach note fell past step 18). */
    if (len >= 8) {
        int home = 48 + root + 12 * (octave_range > 1 ? 1 : 0);
        part->step[len - 1].note = (uint8_t)home;
        part->step[len - 1].flags = G_NOTE | BS_ACCENT;
        if (len == 18 && scale >= 6 && scale <= 10) {
            static const int8_t appr_semi[5] = {1, 1, 2, 2, -1};
            part->step[len - 2].note =
                (uint8_t)(home + appr_semi[scale - 6]);
            part->step[len - 2].flags = G_NOTE;
        }
    }
}


/* Ethnic techno only (0.2.38): the independent-note Hijaz generator
 * the user liked in 0.2.26/0.2.34, restored verbatim. The phrase
 * generator above stays for techno rebetiko, whose generation is
 * untouched; ethnic techno is acid techno rhythm with the 303 line
 * in front, not a phrase/string arrangement. */
static void ethnic_generate_melodic(bpart_t *part, uint8_t root, uint8_t scale,
                              uint8_t density, uint8_t complexity,
                              uint8_t octave_range, uint32_t seed)
{
    uint32_t r = seed;
    int i, len, count = 0, previous = -1;
    uint16_t mask;
    int scale_notes = 0;
    if (!part) return;
    if (root > 11) root = 0;
    if (scale > 10) scale = 0;
    if (density > 100) density = 100;
    if (complexity > 100) complexity = 100;
    if (octave_range < 1) octave_range = 1;
    if (octave_range > 4) octave_range = 4;
    len = part->len;
    if (len < 1 || len > NSTEPS) len = 16;
    mask = melodic_scales[scale];
    for (i = 0; i < 12; ++i)
        if (mask & (1u << i)) ++scale_notes;
    if (!scale_notes) return;
    for (i = 0; i < NSTEPS; ++i) {
        part->step[i].note = (uint8_t)(60 + root);
        part->step[i].flags = G_REST;
    }
    for (i = 0; i < len; ++i) {
        uint32_t rv = melodic_rng(&r);
        int strong = ((i & 3) == 0);
        /* Density zero is a true mute. Complexity adds syncopation on the
         * off-beats; at zero complexity those positions are deliberately
         * less likely, while high complexity can push them above the base
         * density. */
        int chance = density ? (int)density + (strong ? 18 : 0) +
                     ((i & 1) ? ((int)complexity * 16 / 100 - 8) : 0) : 0;
        int degree, semitone = 0, octave;
        if (chance > 100) chance = 100;
        if (chance < 0) chance = 0;
        if ((int)(rv % 100u) >= chance) continue;
        /* Pick a scale degree; higher complexity widens the melodic leap range. */
        degree = (int)((rv >> 8) % (unsigned)(complexity > 65 ? scale_notes * 2 :
                                                   complexity > 30 ? scale_notes + scale_notes / 2 : scale_notes));
        octave = degree / scale_notes;
        degree %= scale_notes;
        if (octave >= octave_range) octave = (int)((rv >> 20) % octave_range);
        for (semitone = 0; semitone < 12; ++semitone) {
            if (mask & (1u << semitone)) {
                if (!degree) break;
                --degree;
            }
        }
        semitone = (semitone + root) % 12;
        if (strong && (rv & 0xFFFFu) < 0x4000u) semitone = root;
        part->step[i].note = (uint8_t)(48 + octave * 12 + semitone);
        part->step[i].flags = G_NOTE;
        if (((rv >> 16) % 100u) < (unsigned)(complexity / 3u))
            part->step[i].flags |= BS_ACCENT;
        if (i + 1 < len && ((rv >> 24) % 100u) < (unsigned)(complexity / 5u))
            part->step[i].flags |= BS_SLIDE;
        if (previous >= 0 && part->step[i].note == part->step[previous].note &&
            ((rv >> 4) & 3u) == 0)
            part->step[i].flags = G_REST;
        else { previous = i; ++count; }
    }
    /* Never return a completely empty phrase when density is non-zero. */
    if (!count && density) {
        part->step[0].note = (uint8_t)(48 + root);
        part->step[0].flags = G_NOTE | BS_ACCENT;
    }
    part->gen.root = root;
    part->gen.scale = scale;
    part->gen.density = density;
    part->gen.oct_range = octave_range;
    part->gen.seed = seed;
}


/* 808 groove generation is deliberately outside the audio path: it runs only when
 * requested from the UI. The first two rows (kick/snare) are the musical anchors;
 * the remaining voices create or mutate hats, clap, toms and cymbals around them. */
static uint32_t drum_rng(uint32_t *s)
{
    uint32_t x = *s ? *s : 0xA341316Cu;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x;
    return x;
}

static int drum_has_hits(const dpart_t *p, int row)
{
    return sm_any(p->hit[row]);
}

static void drum_default_backbone(dpart_t *p)
{
    int i, len = p->len;
    if (len < 1 || len > NSTEPS) len = 16;
    if (!drum_has_hits(p, 0))
        for (i = 0; i < len; i += 4) sm_set(p->hit[0], i);
    if (!drum_has_hits(p, 1))
        for (i = 4; i < len; i += 8) sm_set(p->hit[1], i);
}

void pattern_generate_drums(dpart_t *p, uint32_t seed)
{
    int i, row, len;
    uint32_t r = seed;
    if (!p) return;
    len = p->len;
    if (len < 1 || len > NSTEPS) len = p->len = 16;
    /* Keep any user-written kick and snare positions. If absent, establish a
     * familiar four-on-the-floor / backbeat foundation. */
    drum_default_backbone(p);
    for (row = 2; row < NDRUM; ++row) {
        /* Start from the existing part as a reference, but thin non-anchor rows
         * slightly before adding complementary events. */
        for (i = 0; i < NSTEPS; ++i) {
            uint32_t rv = drum_rng(&r);
            int on = sm_get(p->hit[row], i);
            int chance;
            if (i >= len) {
                if (on) p->hit[row][i >> 5] &= ~(1u << (i & 31));
                continue;
            }
            if (on) {
                if ((rv % 100u) < 12u) p->hit[row][i >> 5] &= ~(1u << (i & 31));
            } else {
                /* hats are busier; cymbals and toms are accents, not a wall. */
                chance = row == 7 ? 52 : row == 8 ? 13 : row == 5 || row == 6 ? 12 : 7;
                if ((i & 3) == 0) chance += 8;
                if ((rv % 100u) < (unsigned)chance) sm_set(p->hit[row], i);
            }
        }
    }
    /* Accents follow strong kick/snare positions; other voices remain softer. */
    for (i = 0; i < NSW; ++i) p->accent[i] = 0;
    for (i = 0; i < len; ++i)
        if (sm_get(p->hit[0], i) || sm_get(p->hit[1], i))
            if ((i & 3) == 0) sm_set(p->accent, i);
}

void pattern_mutate_drums(dpart_t *p, uint32_t seed, uint8_t amount)
{
    int i, row, len;
    uint32_t r = seed;
    if (!p) return;
    if (amount < 1) amount = 1;
    if (amount > 60) amount = 60;
    len = p->len;
    if (len < 1 || len > NSTEPS) len = p->len = 16;
    drum_default_backbone(p);
    for (row = 2; row < NDRUM; ++row) {
        for (i = 0; i < len; ++i) {
            uint32_t rv = drum_rng(&r);
            int on = sm_get(p->hit[row], i);
            /* Keep the downbeat hat and only vary a controlled fraction of the
             * supporting rhythm. The amount is the percent chance per step. */
            if (row == 7 && (i & 3) == 0) continue;
            if ((rv % 100u) < amount) {
                if (on) p->hit[row][i >> 5] &= ~(1u << (i & 31));
                else sm_set(p->hit[row], i);
            }
        }
    }
    /* Never randomize away the backbone: restore anchors only if the pattern
     * did not already contain them. Existing authored positions are untouched. */
    drum_default_backbone(p);
}

/* TECHNO REBETIKO drums (0.2.19, the user's call; 0.2.21 the techno beat
 * leads): zeibekiko 9/8 = 18 sixteenths, groups 4+4+4+6, but the groove
 * is techno first and the Greek melody follows it -- four-on-the-floor
 * kick on the group starts AND on the last group's push (step 16), so
 * the floor never limps through the long group; clap/snare backbeat,
 * closed hats on every 16th, open hats on the offbeats, rim/cowbell on
 * the zeibekiko accents and a tom run up the last group's tail. At the
 * 124 BPM the AUTO sets (ui.c) the kick is a techno pulse; the 9/8
 * grouping lives in the accents, the push and the melody. Cleared
 * first, a new groove not a variation. */
void pattern_generate_zeibekiko_drums(dpart_t *p, uint32_t seed)
{
    static const uint8_t kick_at[5] = {0, 4, 8, 12, 16};
    uint32_t r = seed;
    int i, row;
    if (!p)
        return;
    p->len = 18;
    p->rate = RATE_16;                  /* 0.2.43: a user-set drum rate must not carry into the song */
    for (row = 0; row < NDRUM; row++)
        p->hit[row][0] = 0;             /* word 1 holds the edit store (0.2.36) */
    for (i = 0; i < 5; i++)
        sm_set(p->hit[D8_BD], kick_at[i]);    /* four floor + the push at 16 */
    sm_set(p->hit[D8_SD], 4);                 /* techno backbeat inside the 9/8 */
    sm_set(p->hit[D8_SD], 12);
    sm_set(p->hit[D8_SD], 16);                /* the zeibekiko push, on the kick */
    sm_set(p->hit[D8_CP], 4);
    sm_set(p->hit[D8_CP], 12);
    for (i = 0; i < 18; i++)
        sm_set(p->hit[D8_CH], i);             /* hats on every 16th */
    sm_set(p->hit[D8_OH], 2);                 /* open hats on the offbeats */
    sm_set(p->hit[D8_OH], 6);
    sm_set(p->hit[D8_OH], 10);
    sm_set(p->hit[D8_OH], 14);
    sm_set(p->hit[D8_OH], 17);
    sm_set(p->hit[D8_RS], 0);                 /* zeibekiko accents over the groove */
    sm_set(p->hit[D8_CB], 8);
    sm_set(p->hit[D8_CB], 11);
    sm_set(p->hit[D8_LT], 14);
    sm_set(p->hit[D8_MT], 15);
    sm_set(p->hit[D8_HT], 16);
    /* the seed's variations (0.2.23: wider, so two AUTO presses do not
     * groove identically): extra kicks, rim/cowbell colour, hat holes,
     * clap-or-snare emphasis, a crash into the phrase, tom colour */
    if ((drum_rng(&r) % 100u) < 40u)
        sm_set(p->hit[D8_BD], 2);
    if ((drum_rng(&r) % 100u) < 30u)
        sm_set(p->hit[D8_BD], 6);
    if ((drum_rng(&r) % 100u) < 25u)
        sm_set(p->hit[D8_BD], 10);
    if ((drum_rng(&r) % 100u) < 35u)
        sm_set(p->hit[D8_RS], 11);
    if ((drum_rng(&r) % 100u) < 30u)
        sm_set(p->hit[D8_RS], 4);
    if ((drum_rng(&r) % 100u) < 30u)
        sm_set(p->hit[D8_CB], 15);
    if ((drum_rng(&r) % 100u) < 25u) {        /* clap-led backbeat */
        p->hit[D8_SD][0] &= ~(1u << 4);
        sm_set(p->hit[D8_CP], 16);
    }
    if ((drum_rng(&r) % 100u) < 20u)
        sm_set(p->hit[D8_CY], 0);
    if ((drum_rng(&r) % 100u) < 30u) {        /* sparser hats: drop the odd 16ths of a group */
        int g = (int)(drum_rng(&r) % 4u) * 4, h;
        for (h = g + 1; h < g + 4 && h < 18; h += 2)
            p->hit[D8_CH][h >> 5] &= ~(1u << (h & 31));
    }
    if ((drum_rng(&r) % 100u) < 25u) {
        int h = 1 + 2 * (int)(drum_rng(&r) % 9u);
        p->hit[D8_CH][h >> 5] &= ~(1u << (h & 31));
    }
    if ((drum_rng(&r) % 100u) < 35u)          /* open hat answers earlier */
        sm_set(p->hit[D8_OH], 15);
    /* Accents follow the group starts. */
    for (i = 0; i < NSW; ++i)
        p->accent[i] = 0;
    for (i = 0; i < 18; i += 4)
        sm_set(p->accent, i);
}

/* HASAPIKO drums (draft): true 2/4, two bars of 8 sixteenths.
 * Dum on each beat (kick 0/4/8/12, techno floor), tek on beat 2
 * (snare/clap 4/12), the hasapiko tek-a lift on the offbeats
 * (rim/cowbell 6/14, ghost 7/15 sometimes), hats every 16th,
 * open hats on the offbeats, a small tom turn into the repeat.
 * No zeibekiko push at step 16 -- the phrase is 16 steps. */
void pattern_generate_hasapiko_drums(dpart_t *p, uint32_t seed)
{
    uint32_t r = seed;
    int i, row;
    if (!p)
        return;
    p->len = 16;
    p->rate = RATE_16;
    for (row = 0; row < NDRUM; row++)
        p->hit[row][0] = 0;             /* word 1 holds the edit store */
    for (i = 0; i < 16; i += 4)
        sm_set(p->hit[D8_BD], i);       /* dum: every beat */
    sm_set(p->hit[D8_SD], 4);           /* tek: beat 2 of each 2/4 bar */
    sm_set(p->hit[D8_SD], 12);
    sm_set(p->hit[D8_CP], 4);
    sm_set(p->hit[D8_CP], 12);
    for (i = 0; i < 16; i++)
        sm_set(p->hit[D8_CH], i);
    sm_set(p->hit[D8_OH], 2);
    sm_set(p->hit[D8_OH], 6);
    sm_set(p->hit[D8_OH], 10);
    sm_set(p->hit[D8_OH], 14);
    sm_set(p->hit[D8_RS], 0);           /* bar-head accent */
    sm_set(p->hit[D8_CB], 6);           /* tek-a lift */
    sm_set(p->hit[D8_CB], 14);
    sm_set(p->hit[D8_LT], 14);
    sm_set(p->hit[D8_HT], 15);
    if ((drum_rng(&r) % 100u) < 40u)
        sm_set(p->hit[D8_BD], 7);       /* push into bar 2 */
    if ((drum_rng(&r) % 100u) < 35u)
        sm_set(p->hit[D8_BD], 10);
    if ((drum_rng(&r) % 100u) < 35u)
        sm_set(p->hit[D8_RS], 7);       /* ghost tek */
    if ((drum_rng(&r) % 100u) < 30u)
        sm_set(p->hit[D8_RS], 15);
    if ((drum_rng(&r) % 100u) < 30u)
        sm_set(p->hit[D8_CB], 2);
    if ((drum_rng(&r) % 100u) < 25u) {  /* clap-led second bar */
        p->hit[D8_SD][0] &= ~(1u << 12);
        sm_set(p->hit[D8_CP], 14);
    }
    if ((drum_rng(&r) % 100u) < 20u)
        sm_set(p->hit[D8_CY], 0);
    if ((drum_rng(&r) % 100u) < 30u) {  /* sparser hats, one bar */
        int g = (int)(drum_rng(&r) & 1u) * 8, h;
        for (h = g + 1; h < g + 8; h += 2)
            p->hit[D8_CH][h >> 5] &= ~(1u << (h & 31));
    }
    for (i = 0; i < NSW; ++i)
        p->accent[i] = 0;
    for (i = 0; i < 16; i += 4)
        sm_set(p->accent, i);
}

/* Bouzouki tremolo: a note followed by two rests is re-plucked, so a held note
 * keeps ringing instead of dying. The generator's density leaves few rests,
 * so this only touches the long notes. */
static void rebetiko_tremolo(bpart_t *mel, uint32_t *r)
{
    int i, len;
    if (!mel || !r)
        return;
    len = mel->len;
    if (len < 1 || len > NSTEPS)
        len = 16;
    for (i = 0; i + 2 < len; i++) {
        if (bstep_gate(&mel->step[i]) == G_NOTE &&
            bstep_gate(&mel->step[i + 1]) == G_REST &&
            bstep_gate(&mel->step[i + 2]) == G_REST &&
            (i + 3 >= len || bstep_gate(&mel->step[i + 3]) == G_REST) &&
            (melodic_rng(r) % 100u) < 12u) {
            mel->step[i + 2].note = mel->step[i].note;
            mel->step[i + 2].flags = G_NOTE;
        }
    }
}

/* CENTRAL-SPARSE phrasing (Jiannis: the bouzouki is a fast instrument
 * and the fast tracks sound like slight chaos -- some tracks more
 * contained, longer notes and rests, only in the central windows).
 * A kept note rings on through ties (gate ~2-3 steps) and still
 * leaves a rest breath before the next note. */
static void reb_sparse_ties(bstep_t *st, int len)
{
    int i, j;
    for (i = 0; i < len; i++) {
        if (bstep_gate(&st[i]) != G_NOTE)
            continue;
        for (j = i + 1; j < len && j - i <= 2; j++) {
            if (bstep_gate(&st[j]) != G_REST)
                break;
            if (j + 1 >= len || bstep_gate(&st[j + 1]) != G_REST)
                break;                  /* keep one rest breath */
            st[j].note = st[i].note;
            st[j].flags = G_TIE;
        }
    }
}
/* Thin a central THEME/ANSWER playing window in place (the stored
 * material is never touched): group heads and the cadence
 * approach+home stay, one drawn group may keep a gap-2 pair so the
 * motif still speaks, everything closer than 3 steps to the last
 * kept note goes. Target 6-7 notes/18 (zeibekiko) or 5-6/16
 * (hasapiko), against ~10/18 and ~9.8/16 in the slow draft. */
static void reb_sparse_thin_window(bpart_t *mel, int len, uint32_t h)
{
    /* Jiannis 2026-12-23: middle fuller, not one string -- 7-8
     * notes, but spaced (gap>=2) and tied below, so the bouzouki
     * speaks slower over the longer pattern, Greek phrase intact */
    int target = 7 + (int)((h >> 8) & 1u);
    int pair_group = (int)((h >> 4) % 3u);
    int kept = 0, last = -10, i;
    for (i = 0; i < len; i++) {
        int forced, gap, score, keep;
        if (bstep_gate(&mel->step[i]) != G_NOTE)
            continue;
        forced = i >= len - 2;
        gap = i - last;
        score = (i % 4 == 0 ? 3 : 0) +
                ((mel->step[i].flags & BS_ACCENT) ? 2 : 0) +
                ((i % 2) == 0 ? 1 : 0);
        keep = forced ||
               (kept < target - 2 &&
                (gap >= 2 || (gap == 1 && i / 4 == pair_group &&
                              score >= 3)));
        if (keep) {
            kept++;
            last = i;
        } else {
            mel->step[i].flags = G_REST;
        }
    }
    reb_sparse_ties(mel->step, len);
}

/* TB-3PO and melodic scale numbering differ, and gen.scale is stored in TB-3PO
 * numbering (so the screen shows it right with TB3PO_SCALE_NAMES):
 *   TB-3PO:  0=MIN 1=PHRY 2=HARM 3=MPEN 4=DOR 5=MAJ 6=HIJ
 *   melodic: 0=Major 1=nat.minor 2=Dorian 3=Phrygian 4=min.pent 5=maj.pent 6=Hijaz
 * HARM has no melodic twin, so it maps to natural minor (the closest). An
 * out-of-range value falls back to Hijaz, as the rebetiko path did before. */
static uint8_t tb_to_melodic_scale(uint8_t tb)
{
    static const uint8_t map[11] = {1, 3, 1, 4, 2, 0, 6, 7, 8, 9, 10};
    return tb < 11 ? map[tb] : 6;
}

/* The kompania's chords. In Hijaz the song moves the way rebetiko does:
 * i, the flat-II colour, iv, the major dominant V and flat-VII. In the other
 * scales the candidates are the scale's own triads. The chord of a group is
 * the candidate the group's melody notes agree with most, with the song's
 * gravity as a prior: it starts on i, and the last group leans to V or home. */
typedef struct { int8_t root, third, fifth; } chord_t;
static const chord_t HIJAZ_CHORDS[5] = {
    {0, 4, 7},                      /* i: Hijaz tonic has the major 3rd (0.2.36: was {0,3,7}, clashing with the melody's 4) */
    {1, 5, 8},                      /* bII */
    {5, 8, 12},                     /* iv */
    {7, 11, 14},                    /* V (major: the hijaz dominant) */
    {10, 14, 17},                   /* bVII */
};

/* DRAFT: a chord table per dromos (generic scale triads gave odd
 * Sabah ii / Hijazkar V with a wrong fifth). Order = progression
 * candidates: tonic, colour, subdominant-ish, dominant, extra. */
static const chord_t DROMOS_CHORDS[4][5] = {
    {{0,3,7},{5,8,12},{3,7,10},{7,10,14},{10,14,17}},   /* OUSAK */
    {{0,4,7},{5,9,12},{2,5,9},{7,10,14},{9,12,16}},     /* RAST */
    {{0,3,7},{3,7,10},{5,8,12},{7,10,14},{8,12,15}},    /* SABAH */
    {{0,4,7},{1,5,8},{5,8,12},{7,11,14},{11,14,17}},    /* HIJKAR */
};
static int rebetiko_chords(const pattern_t *p, chord_t out[5])
{
    uint8_t scale = tb_to_melodic_scale(p->bass[2].gen.scale);
    int i, n = 0;
    if (scale == 6) {
        for (i = 0; i < 5; i++)
            out[n++] = HIJAZ_CHORDS[i];
        return n;
    }
    if (scale >= 7 && scale <= 10) {
        for (i = 0; i < 5; i++)
            out[n++] = DROMOS_CHORDS[scale - 7][i];
        return n;
    }
    {
        uint16_t mask = melodic_scales[scale];
        uint8_t deg[12];
        int d, ndeg = 0;
        static const uint8_t want[5] = {0, 1, 3, 4, 6};
        for (d = 0; d < 12; d++)
            if ((mask >> d) & 1u)
                deg[ndeg++] = (uint8_t)d;
        for (i = 0; i < 5; i++) {
            int k = want[i];
            if (k >= ndeg)
                continue;
            out[n].root = (int8_t)deg[k];
            out[n].third = (int8_t)(deg[(k + 2) % ndeg] + (k + 2 >= ndeg ? 12 : 0));
            out[n].fifth = (int8_t)(deg[(k + 4) % ndeg] + (k + 4 >= ndeg ? 12 : 0));
            n++;
        }
    }
    return n;
}

void pattern_rebetiko_chord(const pattern_t *p, int group, uint8_t notes[3], uint8_t *bass_pc)
{
    chord_t cand[5];
    int nc, g, prev = 0, chosen = 0;
    uint8_t root;
    if (!p || !notes)
        return;
    if (group < 0)
        group = 0;
    if (group > 3)
        group = 3;
    root = (uint8_t)(p->bass[2].gen.root % 12);
    nc = rebetiko_chords(p, cand);
    /* all four groups in order, so the repeat bonus has a previous chord */
    for (g = 0; g <= group; g++) {
        int from = g * 4, to = g == 3 ? reb_len(p) : from + 4, c, s, best = -1000;
        chosen = prev;
        for (c = 0; c < nc; c++) {
            int score = 0, first = 1;
            if (g == 0 && c == 0)
                score += 8;                     /* the song starts at home */
            {   /* 0.2.36 harmony first: i-bII-i-V across the four groups;
                 * the melody (generated over the same progression) agrees,
                 * this prior keeps bass/kompania on the progression even
                 * where the phrase rests */
                /* candidate order above: 0 tonic, 1 colour, 3 dominant */
                static const int8_t prog_cand[4] = {0, 1, 0, 3};
                uint8_t mscale = tb_to_melodic_scale(p->bass[2].gen.scale);
                if (nc == 5 && mscale >= 7 && mscale <= 10) {
                    /* DRAFT harmony per dromos: Hijaz above stays exactly
                     * as approved; the other four get their own route
                     * (prior only -- melody agreement below can still
                     * overrule it, so no route is forced):
                     *   OUSAK  i - iv - III - v   (lyrical minor lift)
                     *   RAST   I - ii - IV - v    (bright, open)
                     *   SABAH  i - VI - iv - v    (dramatic fall)
                     *   HIJKAR i - bII - vii - V  (leading-tone pull)
                     * Primary +5, secondary +3, last group also keeps the
                     * dominant lean below; secondary there is each
                     * dromos's extra chord (VII/vi/VI/vii). */
                    static const int8_t route[4][4][2] = {
                        {{0,0},{1,2},{2,0},{3,4}},   /* OUSAK */
                        {{0,0},{2,1},{1,4},{3,4}},   /* RAST */
                        {{0,0},{4,1},{2,1},{3,4}},   /* SABAH */
                        {{0,0},{1,2},{4,1},{3,4}},   /* HIJKAR */
                    };
                    if (c == route[mscale - 7][g][0])
                        score += (int[]){8, 7, 11, 13}[mscale - 7]; /* GREEK7: route holds under per-song generated window */
                    else if (g > 0 && c == route[mscale - 7][g][1])
                        score += 4;
                } else if (nc == 5 && c == prog_cand[g])
                    score += 7;
            }
            if (g == 3 && c == 3)
                score += 4;                     /* the last group leans to the dominant */
            if (g == 3 && c == 0)
                score += 2;
            if (g > 0 && c == prev)
                score += 2;                     /* harmony does not jump every group */
            for (s = from; s < to && s < NSTEPS; s++) {
                int rel, w;
                if (bstep_gate(&p->bass[2].step[s]) != G_NOTE)
                    continue;
                rel = ((int)p->bass[2].step[s].note - (int)root) % 12;
                if (rel < 0)
                    rel += 12;
                w = first ? 2 : 1;
                first = 0;
                if (rel == cand[c].root % 12)
                    score += 3 * w;
                else if (rel == cand[c].third % 12)
                    score += 3 * w;
                else if (rel == cand[c].fifth % 12)
                    score += 2 * w;
                else if (rel == (cand[c].root + 1) % 12 || rel == (cand[c].third + 1) % 12)
                    score -= w;                 /* a semitone rub against a chord tone */
            }
            if (score > best) {
                best = score;
                chosen = c;
            }
        }
        prev = chosen;
    }
    {
        int rpc = (root + cand[chosen].root) % 12;
        int base = 48 + rpc;                    /* the kompania's register */
        notes[0] = (uint8_t)base;
        notes[1] = (uint8_t)(base + (cand[chosen].third - cand[chosen].root));
        notes[2] = (uint8_t)(base + (cand[chosen].fifth - cand[chosen].root));
        if (bass_pc)
            *bass_pc = (uint8_t)rpc;
    }
}

/* The Synth 1 bass follows the song: each group's chord root on the group
 * start, the fifth on the last group's tail and push (the push leans back
 * home), and sometimes an octave pop in the second group. The same chord
 * derivation as the kompania, so bass, accompaniment and melody move as one
 * song. rewrite = 1 writes the whole line (a new song); rewrite = 0 only
 * re-pitches the notes already there (a mutate: the user's rhythm edits to
 * the bass line stay, the harmony follows the mutated melody). */
static void rebetiko_bass_line(pattern_t *p, uint32_t *r, int rewrite)
{
    bpart_t *bas = &p->bass[1];
    uint8_t pc[4], notes[3];
    int g, i;
    if (rewrite && pattern_is_reb_two_deck(p)) {
        /* TWO TURNTABLES Synth 1: a techno bass line of its own --
         * six rhythm families on the continuous 16-step techno grid
         * (phase-aware, so it never follows the Greek bar), its own
         * minor movement over the 4-bar cycle (pedal / bVII lift /
         * bVI-bVII), root/fifth/octave/b7 only. It reads neither
         * the kompania chords nor the melody: muting the Greek
         * channel leaves this line exactly as it is. Audible in
         * every section (the section only thins the ending's last
         * step, in apply_rebetiko); no fifth/octave pedal figure. */
        int len = reb_len(p), ph = pattern_loop_phase(p);
        int root = tech_root(p);
        int fam = (int)(tech_draw(p, 21) % 6u);
        if (pattern_is_hasapiko(p) && fam == 4) fam = 0; /* no sub wall at 124-127 */
        int prog = (int)(tech_draw(p, 22) % 3u);
        int off = prog == 1 ? (ph == 3 ? -2 : 0)
                : prog == 2 ? (ph == 2 ? -4 : ph == 3 ? -2 : 0) : 0;
        bas->len = (uint8_t)len;
        bas->rate = RATE_16;
        bas->dir = DIR_FWD;
        bas->transpose = 24;
        for (i = 0; i < 18; i++) {
            bas->step[i].note = (uint8_t)(36 + root);
            bas->step[i].flags = G_REST;
        }
        for (i = 0; i < len; i++) {
            int gp = ph * len + i, m = gp & 15, on, rel = 0, nt;
            on = fam == 0 ? (m % 4 == 2 || m == 15)
               : fam == 1 ? (m % 2 == 0 && m != 6 && m != 14)
               : fam == 2 ? (m % 4 == 0 || m % 8 == 6 || m == 11)
               : fam == 3 ? (m % 4 == 0 || (m % 4 == 2 && (m / 4) % 2 == 1))
               : fam == 4 ? (m % 2 == 0 || m % 4 == 3)
                          : (m == 2 || m == 10 || m == 15);
            if ((fam == 1 || fam == 4) && m == 12)
                rel = 12;                   /* octave lift */
            else if ((fam == 0 || fam == 2) && (m == 11 || m == 15))
                rel = 7;                    /* fifth push */
            else if ((fam == 3 || fam == 5) && m == 15)
                rel = 10;                   /* b7: dark minor colour */
            else if (fam == 4 && m == 7)
                rel = 3;                    /* minor third, short */
            nt = 36 + root + off + rel;
            if (nt > 50) nt -= 12;
            if (nt < 33) nt += 12;
            bas->step[i].note = (uint8_t)nt;
            bas->step[i].flags = (uint8_t)(on ? G_NOTE |
                (m % 4 == 0 && !pattern_is_hasapiko(p) ? BS_ACCENT : 0) : G_REST);
        }
        return;
    }
    for (g = 0; g < 4; g++)
        pattern_rebetiko_chord(p, g, notes, &pc[g]);
    if (rewrite) {
        bas->len = (uint8_t)reb_len(p);
        bas->rate = RATE_16;
        bas->dir = DIR_FWD;
        bas->transpose = 24;
        for (i = 0; i < 18; i++) {      /* steps 33-64: the edit store */
            bas->step[i].note = (uint8_t)(36 + pc[0]);
            bas->step[i].flags = G_REST;
        }
        /* techno rebetiko (0.2.21: the techno beat leads): a rolling
         * 16th bass under the song, the chord root of each zeibekiko
         * group, accents on the group starts -- the floor drives at
         * techno pace while the harmony and the bouzouki follow it */
        for (i = 0; i < reb_len(p); i++) {
            g = i >= 12 ? 3 : i / 4;
            bas->step[i].note = (uint8_t)(36 + pc[g]);
            bas->step[i].flags = (uint8_t)(G_NOTE | (!(i & 3) ? BS_ACCENT : 0));
        }
        bas->step[14].note = (uint8_t)(36 + pc[3] + 7 > 50 ? 36 + pc[3] - 5 : 36 + pc[3] + 7);
        bas->step[14].flags = G_NOTE;
        if (reb_len(p) == 18) {         /* zeibekiko push; hasapiko lands home at 15 */
            bas->step[16].note = (uint8_t)(36 + pc[0] + 7 > 50 ? 36 + pc[0] - 5 : 36 + pc[0] + 7);
            bas->step[16].flags = G_NOTE;
        } else {
            bas->step[15].note = (uint8_t)(36 + pc[0]);
            bas->step[15].flags = G_NOTE;
        }
        if (pattern_is_reb_techno2(p)) {
            /* TECHNO2 bass: a dancefloor family per track, locked to
             * the continuous kick grid (phase-aware), not the same
             * rolling root line every song. The Greek harmony still
             * comes from pc[g]; the rhythm is techno. */
            uint32_t bh = (p->bass[2].gen.seed ^ 0xBA55u) * 2654435761u;
            int fam, ph = pattern_loop_phase(p);
            bh ^= bh >> 16;
            fam = (int)(bh % 4u); /* MINIMAL (Jiannis 2026-12-23) */
            for (i = 0; i < reb_len(p); i++) {
                int gp = ph * reb_len(p) + i;
                /* AUDIBLE MINIMAL bass (Jiannis 2026-12-24: intro/
                 * ending were kick + bouzouki only). Still minimal
                 * -- one tonic, techno rhythm -- but a real line
                 * in EVERY section, 5-7 notes a bar:
                 * 0 offbeat 8ths + push, 1 rolling 8ths with a
                 * breath, 2 syncopated quarter/offbeat/push,
                 * 3 quarter + answering offbeats. */
                int on = fam == 0 ? (gp % 4 == 2 || gp % 16 == 15)
                       : fam == 1 ? (gp % 2 == 0 && gp % 16 != 6 &&
                                     gp % 16 != 14)
                       : fam == 2 ? (gp % 4 == 0 || gp % 8 == 6 ||
                                     gp % 16 == 11)
                                  : (gp % 4 == 0 ||
                                     (gp % 4 == 2 && (gp / 4) % 2 == 1));
                /* TECHNO background, not Greek accompaniment:
                 * tonic pedal only (pc[0]), octave/fifth techno
                 * moves; the bouzouki channel alone carries the
                 * Greek harmony (Jiannis 2026-12-23). */
                bas->step[i].note = (uint8_t)(36 + pc[0]);
                if (fam == 1 && gp % 16 == 12)
                    bas->step[i].note = (uint8_t)(48 + pc[0]); /* octave lift */
                else if ((gp % 16 == 11 || gp % 16 == 15) && fam != 1)
                    bas->step[i].note =
                        (uint8_t)(36 + pc[0] + 7 > 50 ? 36 + pc[0] - 5
                                                      : 36 + pc[0] + 7);
                else if (gp % 16 == 4 && fam != 0)
                    bas->step[i].note =
                        (uint8_t)(36 + pc[0] + 7 > 50 ? 36 + pc[0] - 5
                                                      : 36 + pc[0] + 7);
                bas->step[i].flags = (uint8_t)(on ? G_NOTE |
                    (gp % 4 == 0 ? BS_ACCENT : 0) : G_REST);
            }
        } else         if (r && (melodic_rng(r) % 100u) < 40u) {   /* an octave pop, sometimes */
            bas->step[6].note = (uint8_t)(48 + pc[1]);
            bas->step[6].flags = G_NOTE;
        }
    } else {
        static const uint8_t at[6] = {0, 4, 8, 12, 14, 16};
        for (i = 0; i < 6; i++) {
            int s = at[i];
            if (s >= reb_len(p))
                continue;
            if (bstep_gate(&bas->step[s]) != G_NOTE)
                continue;
            if (s <= 12)
                bas->step[s].note = (uint8_t)(36 + pc[s / 4]);
            else if (s == 14)
                bas->step[s].note = (uint8_t)(36 + pc[3] + 7 > 50 ? 36 + pc[3] - 5 : 36 + pc[3] + 7);
            else
                bas->step[s].note = (uint8_t)(36 + pc[0] + 7 > 50 ? 36 + pc[0] - 5 : 36 + pc[0] + 7);
        }
    }
}

static void rebetiko_answer(pattern_t *p);
static void edit_init(pattern_t *p);   /* per-section edit store, below */
void pattern_generate_rebetiko(pattern_t *p, uint8_t root, uint8_t scale, uint32_t seed,
                               const uint8_t *seed_notes, int n_seed)
{
    pattern_generate_rebetiko_world(p, root, scale, seed, seed_notes, n_seed, -1);
}
void pattern_generate_rebetiko_world(pattern_t *p, uint8_t root, uint8_t scale, uint32_t seed,
                                     const uint8_t *seed_notes, int n_seed, int world)
{
    uint32_t r = seed;
    int i;
    if (!p)
        return;
    if (root > 11)
        root = 0;
    if (scale > 10)
        scale = 6;
    /* The seed notes set the root (their first note's pitch class) and the
     * random stream, so the same notes always continue the same way. */
    if (n_seed > 0 && seed_notes) {
        if (n_seed > 2)
            n_seed = 2;                   /* clamp BEFORE reading: the caller's array
                                           * holds at most the two seed notes */
        root = (uint8_t)(seed_notes[0] % 12);
        for (i = 0; i < n_seed; i++)
            r = r * 2654435761u + (uint32_t)seed_notes[i] + 0x9E3779B9u;
    } else {
        n_seed = 0;
    }
    for (i = 0; i < NSEQ_BASS; i++)
        p->bass[i].gen.mutate_bars = 0;  /* 0.2.43: a new song, no auto-mutate left over */
    /* TWO TURNTABLES: the techno deck's own seed, drawn from the
     * generation seed only -- never from the Greek seed notes, the
     * world or the dromos, so the same Greek piece can sit over a
     * different techno record and vice versa. */
    {
        uint32_t ts = (seed ^ 0x7EC0DEC1u) * 2654435761u;
        ts ^= ts >> 16; ts *= 0x7FEB352Du; ts ^= ts >> 15;
        if (!ts) ts = 0x7EC0DEC1u;
        p->bass[0].gen.seed = ts;
        p->bass[1].gen.seed = ts;
    }
    /* Greek channel window length: zeibekiko 9/8, or true hasapiko
     * 2/4 in that world. The drum rows themselves are written by
     * the techno deck in apply_rebetiko -- no Greek drum figure is
     * generated at all for a new track. */
    p->komp = KOMP_REBETIKO | KOMP_ARRANGE;
    p->rsv[0] = PAT_LOOP8;
    p->drum[0].rsv[0] = (uint8_t)((world < 0 ? 0 : world > 3 ? 3 : world) |
                                  (world == 3 ? REB_HASAPIKO : 0) |
                                  REB_REMIX | REB_LONG_GREEK);
    p->drum[0].len = (uint8_t)(world == 3 ? 16 : 18);
    p->drum[0].rate = RATE_16;
    for (i = 0; i < NDRUM; i++)
        p->drum[0].hit[i][0] = 0;       /* word 1 holds the edit store */
    p->drum[0].accent[0] = 0;
    p->drum[0].rsv[1] = (uint8_t)(loop_draw_code(r) |
                                  REB_TECHNO2_RSV1 |
                                  (reb_303_role_draw(p->bass[0].gen.seed) << 6));
                                  /* long loop, phase 0; new track:
                                   * two-deck techno recipe (NO darbuka
                                   * bit), 303 role in bits 6-7 */
    p->komp = KOMP_REBETIKO | KOMP_ARRANGE;   /* a rebetiko song, with sections (below) */
    /* Melody: Hijaz on the Synth 2 lane (bass[2]). */
    {
        bpart_t *mel = &p->bass[2];
        mel->len = (uint8_t)reb_len(p);
        mel->rate = RATE_16;
        mel->dir = DIR_FWD;
        mel->transpose = 24;
        /* The REBETIKO page's DENS knob: a fresh pattern's default is 70
         * (tb3po_defaults), so the default density moves 72 -> 70.
         * AUTO variety (0.2.23): the drawn density/complexity/octave
         * spread around the knob, so phrases breathe differently each
         * press; the knob then shows the drawn density. */
        {
            uint32_t vr = r ^ 0xA53A9D01u;
            /* 0.2.36: the lead breathes -- the DENS knob (drawn around
             * for AUTO variety) maps into a 42-58% phrase density with
             * real pauses, never the old 77% wall of notes. */
            int dens = (int)mel->gen.density + (int)(melodic_rng(&vr) % 17u) - 8;
            int cplx = 34 + (int)(melodic_rng(&vr) % 34u);
            int octs = 2;
            if (dens < 30) dens = 30;
            if (dens > 100) dens = 100;
            dens = 34 + (dens - 30) * 30 / 70;  /* 34-64%: world density is audible now (was compressed 40-52) */
            pattern_generate_melodic(mel, root, tb_to_melodic_scale(scale),
                                     (uint8_t)dens, (uint8_t)cplx, (uint8_t)octs, r);
        }
        /* The phrase starts with the user's notes. */
        for (i = 0; i < n_seed; i++) {
            mel->step[i].note = seed_notes[i];
            mel->step[i].flags = G_NOTE | (i == 0 ? BS_ACCENT : 0);
        }
        mel->gen.root = root;
        mel->gen.scale = scale;
        mel->gen.seed = r;
        rebetiko_tremolo(mel, &r);
    }
    /* TWO TURNTABLES marker (pattern.h): the techno lanes carry
     * the deck's tonic and MIN scale; the Greek lane above keeps
     * its dromos. Set before the bass line so it derives as techno. */
    p->bass[0].gen.root = root;
    p->bass[0].gen.scale = 0;           /* MIN: the techno deck's key */
    p->bass[1].gen.root = root;
    p->bass[1].gen.scale = 0;
    /* Bass: Synth 1 is the techno deck's bass (rebetiko_bass_line
     * two-deck branch), not a harmony follower. */
    rebetiko_bass_line(p, &r, 1);
    /* The 303 A and Synth 3 lanes are techno layers of the same
     * deck (rebetiko_techno_layers two-deck branch, derived per
     * section in apply_rebetiko). The UI still asks first when the
     * 303 lane has notes (ui.c: OCT+ on the REBETIKO page), and the
     * whole generation is one undo step, so HOME + REC brings it back. */
    p->bass[3].gen.root = root;
    p->bass[3].gen.scale = 0;
    p->bass[3].gen.seed = r;            /* cast seed lane (ui.c) */
    {   /* GREEK10: Deck A style drawn from the techno seed only --
         * serious minimal/dark club styles, no ethnic/break/energy */
        unsigned roll = (p->bass[0].gen.seed >> 9) % 100u;
        int st = roll < 35 ? TEC_MINIMAL : roll < 60 ? TEC_DUB :
                 roll < 85 ? TEC_ACID : TEC_MODULATION;
        p->bass[3].gen.density = 0xD3;
        p->bass[3].gen.slide = 0x3C;
        p->bass[3].gen.accent = (uint8_t)(st ^ 0x5A);
    }
    /* Sections (0.2.17): the melody just written is the THEME, stored at steps
     * 19-36; the ANSWER (its mirror + cadence) at steps 37-54. The window
     * starts on the INTRO: the player (or AUTO) calls the theme when ready.
     * Steps 55-64 stay rests. */
    for (i = 0; i < 18; i++)
        p->bass[2].step[18 + i] = p->bass[2].step[i];
    rebetiko_answer(p);
    for (i = 54; i < NSTEPS; i++) {
        p->bass[2].step[i].note = (uint8_t)(60 + root);
        p->bass[2].step[i].flags = G_REST;
    }
    edit_init(p);                       /* a new song: no section edits yet */
    pattern_apply_section(p, SEC_INTRO, 0);
}

void pattern_mutate_rebetiko(pattern_t *p, uint32_t seed)
{
    uint32_t r = seed;
    if (!p)
        return;
    if ((p->komp & (KOMP_ARRANGE | KOMP_TECHNO)) == KOMP_ARRANGE) {
        /* an arrangement: mutate the stored THEME (steps 19-36), re-derive the
         * ANSWER, and re-apply the section playing, so the jam continues from
         * the new motif at once. The first two theme steps stay the anchor. */
        bpart_t *mel = &p->bass[2];
        int i, d, ndeg = 0;
        uint8_t root = (uint8_t)(mel->gen.root % 12);
        uint8_t deg[12];
        uint16_t mask = melodic_scales[tb_to_melodic_scale(mel->gen.scale)];
        for (d = 0; d < 12; d++)
            if ((mask >> d) & 1u)
                deg[ndeg++] = (uint8_t)d;
        for (i = 20; i < 36; i++) {
            uint8_t oct, note;
            if (bstep_gate(&mel->step[i]) != G_NOTE)
                continue;
            if ((melodic_rng(&r) % 100u) >= 25u)
                continue;
            oct = (uint8_t)(mel->step[i].note / 12) * 12;
            note = (uint8_t)(oct + root + deg[melodic_rng(&r) % (uint32_t)ndeg]);
            /* fold into the melody range, however high the old note was:
             * one -12 left up to 130 from a 127 note (oct 120 + root +
             * degree), past the MIDI range the lanes are trusted to hold */
            while (note > 95)
                note = (uint8_t)(note - 12);
            while (note < 48)
                note = (uint8_t)(note + 12);
            mel->step[i].note = note > 127 ? 127 : note;
        }
        mel->gen.seed ^= seed | 1u;    /* Greek turns move; a two-deck
                                        * track's techno deck stays put */
        p->komp &= ~(KOMP_EDITSTORE | KOMP_FILLWIN | KOMP_WINOK);  /* mutate = new material */
        rebetiko_answer(p);
        pattern_apply_section(p, p->rsv[0] & 3u, 0);   /* rsv[0] bit 2 is PAT_WIN_DIRTY */
        return;
    }
    /* The melody is mutated in its own range, not with the 303's low notes:
     * each note has a 25% chance to move to another degree of the melody's own
     * scale (derived from the scale's mask) in the same octave. The first two
     * steps are the phrase's anchor (the user's seed notes when given) and are
     * kept. The rhythm is kept. */
    {
        bpart_t *mel = &p->bass[2];
        int i, len = mel->len, d, ndeg = 0;
        uint8_t root = (uint8_t)(mel->gen.root % 12);
        uint8_t deg[12];
        uint16_t mask = melodic_scales[tb_to_melodic_scale(mel->gen.scale)];
        for (d = 0; d < 12; d++)
            if ((mask >> d) & 1u)
                deg[ndeg++] = (uint8_t)d;
        if (len < 1 || len > NSTEPS)
            len = 16;
        for (i = 2; i < len; i++) {
            uint8_t oct, note;
            if (bstep_gate(&mel->step[i]) != G_NOTE)
                continue;
            if ((melodic_rng(&r) % 100u) >= 25u)
                continue;
            oct = (uint8_t)(mel->step[i].note / 12) * 12;
            note = (uint8_t)(oct + root + deg[melodic_rng(&r) % (uint32_t)ndeg]);
            /* fold into the melody range, however high the old note was:
             * one -12 left up to 130 from a 127 note (oct 120 + root +
             * degree), past the MIDI range the lanes are trusted to hold */
            while (note > 95)
                note = (uint8_t)(note - 12);
            while (note < 48)
                note = (uint8_t)(note + 12);
            mel->step[i].note = note > 127 ? 127 : note;
        }
    }
    pattern_mutate_drums(&p->drum[0], seed, (uint8_t)reb_len(p));
    rebetiko_tremolo(&p->bass[2], &r);
    rebetiko_bass_line(p, &r, 0);       /* the bass follows the mutated harmony */
    p->komp |= 1u;
}

/* ---------------------------------------------------------- sections --- */
/* Phase C (0.2.17): jam sections + AUTO. See pattern.h. Everything here runs
 * at a bar line from the sequencer (or at once from the UI while stopped):
 * bounded copies of at most 32 steps a lane, no allocation, no division. */

static int snap_scale(int note, int root, uint16_t mask)
{
    int d, out = note;
    for (d = 0; d <= 6; d++) {
        int pc = ((note + d - root) % 12 + 12) % 12;
        if ((mask >> pc) & 1u) { out = note + d; break; }
        pc = ((note - d - root) % 12 + 12) % 12;
        if ((mask >> pc) & 1u) { out = note - d; break; }
    }
    /* the ANSWER mirrors the THEME around the root: an extreme theme note
     * mirrors below 0 (or above 127) and wrapped in the byte lane */
    return out < 0 ? 0 : out > 127 ? 127 : out;
}

static void drum_clear_row(dpart_t *d, int row, int from, int n)
{
    int i;
    for (i = from; i < from + n; i++)
        d->hit[row][i >> 5] &= ~(1u << (i & 31));
}

/* DRAFT QUALITY variant hash: from the stored THEME's notes, not
 * the generator seed -- a locked melody must derive the identical
 * intro/answer/ending turns after a regenerate (lock-rebetiko) */
static uint32_t theme_hash(const pattern_t *p)
{
    uint32_t h = 2166136261u;
    int i;
    for (i = 18; i < 36; i++) {
        h = (h ^ p->bass[2].step[i].note) * 16777619u;
        h = (h ^ p->bass[2].step[i].flags) * 16777619u;
    }
    return h;
}

/* DRAFT TURNS: independent, well-mixed draws per section turn. The old
 * variant picks read raw FNV bits and only swapped a few cadence notes
 * on a fixed rhythm, so every ending still sounded like the same turn.
 * Each salt below draws rhythm, placement and contour separately; the
 * draw stays a pure function of the stored theme, so a locked melody
 * keeps its turns and a song code recreates the same sections. */
static uint32_t reb_draw(const pattern_t *p, uint32_t salt)
{
    uint32_t h = theme_hash(p) ^ (salt * 0x9E3779B9u);
    h ^= h >> 16; h *= 0x7FEB352Du;
    h ^= h >> 15; h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

/* HYBRID MELODY (production from 0.2.65; device-tested as the
 * 0.2.64-HYBRID3 draft): a small counts/Markov continuation learned from THIS
 * song's THEME intervals, proposing only the ANSWER contour (steps
 * 37-48). The existing generator keeps seed, genre, world, dromos,
 * rhythm, density, cadence, instruments and sound. Hard vetoes here:
 * notes only in the dromos, bouzouki range, leaps of at most four
 * scale degrees, no three identical notes in a row, group heads on
 * root/third/fifth, and an approach note before the unchanged
 * cadence. No allocation and no static state; the transition counts
 * live on the stack for the duration of one generation. */
static int hybrid_note_degree(int note, int base, const uint8_t *deg, int ndeg)
{
    int rel = note - base, oct = 0, pc, i;
    while (rel >= 12) { rel -= 12; oct++; }
    while (rel < 0) { rel += 12; oct--; }
    pc = rel;
    for (i = 0; i < ndeg; i++)
        if (deg[i] == pc)
            return oct * ndeg + i;
    return 99;
}
static int hybrid_degree_note(int pos, int base, const uint8_t *deg, int ndeg)
{
    int oct = 0;
    while (pos >= ndeg) { pos -= ndeg; oct++; }
    while (pos < 0) { pos += ndeg; oct--; }
    return base + deg[pos] + 12 * oct;
}
static void hybrid_answer(pattern_t *p, int base)
{
    bpart_t *mel = &p->bass[2];
    int root = mel->gen.root % 12;
    int scale = tb_to_melodic_scale(mel->gen.scale);
    uint16_t mask = melodic_scales[scale];
    uint8_t deg[12], counts[9][9];
    int8_t theme_deg[18], old_deg[12];
    int ndeg = 0, i, j, prev_theme = 99, prev_iv = 0;
    int prev_deg = 0, run = 0, diffs = 0, started = 0, notes_seen = 0;
    int ph_dir = 0, ph_range = 0, ph_final = 0, ph_last = 99;
    int motif_iv[4] = {0, 0, 0, 0};
    uint32_t r = reb_draw(p, 77) ^ mel->gen.seed;
    static const uint8_t prior[9] = {2, 6, 16, 30, 18, 30, 16, 6, 2};
    static const int8_t ch[5][2] = {{1,2},{2,4},{2,5},{2,3},{1,6}};
    const int8_t *chr = ch[scale >= 6 && scale <= 10 ? scale - 6 : 0];
    int approach = scale == 10 ? -1 : 1;
    (void)root;
    for (i = 0; i < 12; i++)
        if (mask & (1u << i))
            deg[ndeg++] = (uint8_t)i;
    if (ndeg < 5)
        return;
    for (i = 0; i < 9; i++)
        for (j = 0; j < 9; j++)
            counts[i][j] = 0;
    /* Learn this song's interval habits from its own theme: which
     * move tends to follow which move, in scale degrees. */
    for (i = 0; i < 18; i++) {
        int d = 99;
        if (bstep_gate(&mel->step[18 + i]) == G_NOTE)
            d = hybrid_note_degree(mel->step[18 + i].note, base, deg, ndeg);
        theme_deg[i] = (int8_t)(d > 90 ? 99 : d);
        if (d < 90 && prev_theme < 90) {
            int iv = d - prev_theme;
            if (iv < -4) iv = -4;
            if (iv > 4) iv = 4;
            /* Jiannis: learn from the BUILD, not the sparse intro --
             * the theme's denser second half counts double/triple */
            counts[prev_iv + 4][iv + 4] = (uint8_t)(counts[prev_iv + 4][iv + 4] +
                (i >= 12 ? 3 : i >= 6 ? 2 : 1) > 15 ? 15 :
                counts[prev_iv + 4][iv + 4] + (i >= 12 ? 3 : i >= 6 ? 2 : 1));
            prev_iv = iv;
        }
        if (d < 90)
            prev_theme = d;
    }
    {   /* phrase-aware (ChatGPT 14): direction, range, opening motif
         * and final gesture of the THEME phrase, from its own notes */
        int first = 99, last = 99, lo = 99, hi = -99, pv = 99, nv = 0, up = 0, dn = 0;
        for (i = 0; i < 18; i++) {
            int d = theme_deg[i];
            if (d > 90) continue;
            if (first > 90) first = d;
            if (d < lo) lo = d;
            if (d > hi) hi = d;
            if (pv < 90) {
                int iv = d - pv;
                if (iv > 4) iv = 4;
                if (iv < -4) iv = -4;
                if (nv >= 1 && nv <= 4) motif_iv[nv - 1] = iv;
                if (iv > 0) up++; else if (iv < 0) dn++;
                ph_final = iv;
            }
            pv = d; last = d; nv++;
        }
        ph_last = last;
        if (nv >= 2) {
            ph_range = hi - lo;
            ph_dir = (last > first && up >= dn) ? 1 :
                     (last < first && dn >= up) ? -1 : 0;
        }
    }
    for (i = 0; i < 12; i++) {
        int d = 99;
        if (bstep_gate(&mel->step[36 + i]) == G_NOTE)
            d = hybrid_note_degree(mel->step[36 + i].note, base, deg, ndeg);
        old_deg[i] = (int8_t)(d > 90 ? 99 : d);
    }
    for (i = 0; i < 12; i++) {
        bstep_t *dst = &mel->step[36 + i];
        int chosen;
        if (bstep_gate(dst) != G_NOTE)
            continue;
        if (!started) {
            /* DRAFT3 theme-answer relation: the answer opens near
             * where the THEME ended (its last note, turned by its
             * final gesture), not on an unrelated mirror anchor --
             * the ear hears one phrase handing over to the next.
             * The old anchor still wins when it is already close. */
            chosen = old_deg[i] < 90 ? old_deg[i] : 0;
            if (ph_last < 90 && (chosen - ph_last > 3 ||
                                 ph_last - chosen > 3))
                chosen = ph_last + (chosen > ph_last ? 2 : -2) +
                         (ph_final > 0 ? 1 : ph_final < 0 ? -1 : 0);
            while (chosen > 10)
                chosen -= ndeg;         /* fold, keep the pitch class */
            while (chosen < -4)
                chosen += ndeg;
            while (hybrid_degree_note(chosen, base, deg, ndeg) > 84)
                chosen -= ndeg;
            while (hybrid_degree_note(chosen, base, deg, ndeg) < 48)
                chosen += ndeg;
            started = 1;
            run = 1;
        } else if (i == 11) {
            /* Approach the unchanged cadence in the dromos' voice. */
            static const int8_t homeward[4] = {0, 4, 0, 7};
            int best = prev_deg, bd = 99;
            for (j = 0; j < 4; j++) {
                int cand = j == 0 ? approach : homeward[j];
                int dd = cand > prev_deg ? cand - prev_deg : prev_deg - cand;
                if (dd <= 4 && dd < bd) { bd = dd; best = cand; }
            }
            if (bd == 99)
                best = prev_deg + (prev_deg > approach ? -2 : 2);
            if (best == prev_deg && run >= 2)
                best = prev_deg + (prev_deg > approach ? -1 : 1);
            chosen = best;
            run = chosen == prev_deg ? run + 1 : 1;
        } else {
            int weights[9], total = 0, roll, iv;
            for (iv = -4; iv <= 4; iv++) {
                int target = prev_deg + iv;
                int note = hybrid_degree_note(target, base, deg, ndeg);
                int mod = ((target % ndeg) + ndeg) % ndeg;
                int w = prior[iv + 4] + counts[prev_iv + 4][iv + 4] * 24;
                if (prev_iv && iv == -prev_iv)
                    w += 12;            /* answer turns back */
                if ((iv >= 3 || iv <= -3) &&
                    ((prev_iv >= 2 && iv > 0) || (prev_iv <= -2 && iv < 0)))
                    w /= 4;             /* no runaway leaps */
                if (prev_deg > 4 && iv > 0) w /= 3;
                if (prev_deg < -2 && iv < 0) w /= 3;
                /* gradual answer by NOTE COUNT, not step index: a
                 * sparse rhythm opens slowly, a dense one sooner
                 * (Jiannis + ChatGPT 14). Close at first, freer as
                 * the answer grows. */
                if (notes_seen < 4 && (iv >= 2 || iv <= -2)) w /= 4;
                if (notes_seen < 4 && iv >= -1 && iv <= 1) w += 10;
                if (notes_seen >= 7 && (iv == 2 || iv == -2)) w += 8;
                /* phrase direction: continue the theme's direction
                 * early, turn back toward home late */
                if (ph_dir && notes_seen < 5 &&
                    ((ph_dir > 0 && iv > 0) || (ph_dir < 0 && iv < 0))) w += 6;
                if (ph_dir && notes_seen >= 7 &&
                    ((ph_dir > 0 && iv < 0) || (ph_dir < 0 && iv > 0))) w += 6;
                /* range: a wide theme gets a calmer answer, a narrow
                 * theme may open wider */
                if (ph_range >= 7 && (iv >= 3 || iv <= -3)) w /= 2;
                if (ph_range <= 3 && notes_seen >= 4 &&
                    (iv == 2 || iv == -2)) w += 6;
                /* motif: the theme's opening intervals, sequenced */
                if (motif_iv[notes_seen & 3] &&
                    iv == motif_iv[notes_seen & 3]) w += 10;
                /* final gesture: answer it from the other side */
                if (i >= 9 && ph_final &&
                    ((ph_final > 0 && iv < 0) || (ph_final < 0 && iv > 0)))
                    w += 8;
                if (target >= 0 && target <= 4) w += 6;
                if (mod == chr[0] || mod == chr[1]) w += 14;
                if (mod == 0 || mod == 4) w += 8;
                if ((i & 3) == 0) {     /* zeibekiko/hasapiko group head */
                    if (mod == 0 || mod == 2 || mod == 4) w += 24;
                    else w = w / 3 + 1;
                }
                if (i >= 6 && diffs < 2 &&
                    (target == theme_deg[i] || target == old_deg[i]))
                    w = 1;              /* not a photocopy */
                /* Hard vetoes last, so no bonus can resurrect them. */
                if (target < -4 || target > 10 || note < 48 || note > 84)
                    w = 0;
                if (iv == 0 && run >= 2)
                    w = 0;              /* never three identical notes */
                if ((iv == 4 || iv == -4) && (i & 3))
                    w = 0;              /* widest leap only on a group head */
                weights[iv + 4] = w;
                total += w;
            }
            if (total <= 0) {
                chosen = prev_deg + (prev_deg > 2 ? -1 : 1);
            } else {
                roll = (int)(melodic_rng(&r) % (uint32_t)total);
                chosen = prev_deg;
                for (iv = -4; iv <= 4; iv++) {
                    if (roll < weights[iv + 4]) { chosen = prev_deg + iv; break; }
                    roll -= weights[iv + 4];
                }
            }
            run = chosen == prev_deg ? run + 1 : 1;
        }
        if (chosen != theme_deg[i] && chosen != old_deg[i])
            diffs++;
        notes_seen++;
        prev_iv = chosen - prev_deg;
        if (prev_iv < -4) prev_iv = -4;
        if (prev_iv > 4) prev_iv = 4;
        prev_deg = chosen;
        dst->note = (uint8_t)hybrid_degree_note(chosen, base, deg, ndeg);
    }
}

/* HYBRID TECHNO/BREAKBEAT (production from 0.2.65): the 303's
 * second stored bar (steps 49-64)
 * becomes a counts/Markov continuation of its own first bar
 * (steps 33-48), exactly as the rebetiko ANSWER continues the
 * THEME. Chosen lane, deliberately: the 303 is the audible melodic
 * line in both genres and stays electronic; Synth 2 (techno stab /
 * breakbeat Prodigy preset 4), Synth 1, SYNTH 3, drums, rhythm,
 * flags (accent/slide), cast and levels are untouched here.
 * Vetoes: in-scale only, stored 303 register 48-59, leaps of at
 * most four scale degrees (widest only on a beat head), never
 * three identical notes, strong steps lean root/third/fifth, the
 * opening anchor and the final cadence note stay as generated.
 * No allocation/static state; counts live on the stack. */
static void hybrid_tb_303(pattern_t *p, int root, int scale, int style,
                          uint32_t seed)
{
    bpart_t *a = &p->bass[0];
    int base = 48 + root;
    uint16_t mask = melodic_scales[scale];
    uint8_t deg[12], counts[9][9];
    int8_t theme_deg[16], old_deg[16];
    int ndeg = 0, i, j, prev_theme = 99, prev_iv = 0;
    int prev_deg = 0, run = 0, diffs = 0, started = 0, last_note = -1, first_note = -1, second_last = -1;
    int notes_seen = 0, ph_dir = 0, ph_range = 0, ph_final = 0;
    int motif_iv[4] = {0, 0, 0, 0};
    uint32_t r = seed ^ 0x48544231u ^ ((uint32_t)style << 12);
    static const uint8_t prior[9] = {2, 6, 20, 38, 10, 38, 20, 6, 2};
    /* characteristic degree per melodic scale used here:
     * 1 minor b3, 2 dorian 6th, 3 phrygian b2, 6 hijaz b2/maj3 */
    int chr = scale == 6 ? 1 : scale == 3 ? 1 : scale == 2 ? 5 : 2;
    for (i = 0; i < 12; i++)
        if (mask & (1u << i))
            deg[ndeg++] = (uint8_t)i;
    if (ndeg < 5)
        return;
    for (i = 0; i < 9; i++)
        for (j = 0; j < 9; j++)
            counts[i][j] = 0;
    for (i = 0; i < 16; i++) {
        int d = 99;
        if (bstep_gate(&a->step[32 + i]) == G_NOTE)
            d = hybrid_note_degree(a->step[32 + i].note, base, deg, ndeg);
        theme_deg[i] = (int8_t)(d > 90 ? 99 : d);
        if (d < 90 && prev_theme < 90) {
            int iv = d - prev_theme;
            if (iv < -4) iv = -4;
            if (iv > 4) iv = 4;
            counts[prev_iv + 4][iv + 4] = (uint8_t)(counts[prev_iv + 4][iv + 4] +
                (i >= 10 ? 3 : i >= 5 ? 2 : 1) > 15 ? 15 :
                counts[prev_iv + 4][iv + 4] + (i >= 10 ? 3 : i >= 5 ? 2 : 1));
            prev_iv = iv;
        }
        if (d < 90)
            prev_theme = d;
    }
    for (i = 0; i < 16; i++) {
        int d = 99;
        if (bstep_gate(&a->step[48 + i]) == G_NOTE) {
            d = hybrid_note_degree(a->step[48 + i].note, base, deg, ndeg);
            second_last = last_note;
            last_note = i;
        }
        old_deg[i] = (int8_t)(d > 90 ? 99 : d);
    }
    {   /* phrase-aware (ChatGPT 14), as the rebetiko ANSWER */
        int first = 99, last = 99, lo = 99, hi = -99, pv = 99, nv = 0, up = 0, dn = 0;
        for (i = 0; i < 16; i++) {
            int d = theme_deg[i];
            if (d > 90) continue;
            if (first > 90) first = d;
            if (d < lo) lo = d;
            if (d > hi) hi = d;
            if (pv < 90) {
                int iv = d - pv;
                if (iv > 4) iv = 4;
                if (iv < -4) iv = -4;
                if (nv >= 1 && nv <= 4) motif_iv[nv - 1] = iv;
                if (iv > 0) up++; else if (iv < 0) dn++;
                ph_final = iv;
            }
            pv = d; last = d; nv++;
        }
        if (nv >= 2) {
            ph_range = hi - lo;
            ph_dir = (last > first && up >= dn) ? 1 :
                     (last < first && dn >= up) ? -1 : 0;
        }
    }
    if (last_note < 2)
        return;                 /* too sparse to continue honestly */
    prev_iv = 0;
    for (i = 0; i < 16; i++) {
        bstep_t *dst = &a->step[48 + i];
        int chosen;
        if (bstep_gate(dst) != G_NOTE)
            continue;
        if (!started) {
            chosen = old_deg[i] < 90 ? old_deg[i] : 0;
            while (hybrid_degree_note(chosen, base, deg, ndeg) < 48)
                chosen += ndeg;         /* fold, keep the pitch class */
            while (hybrid_degree_note(chosen, base, deg, ndeg) > 59)
                chosen -= ndeg;
            started = 1;
            first_note = i;
            run = 1;
            if (prev_theme < 90) {
                prev_iv = chosen - prev_theme;
                if (prev_iv < -4) prev_iv = -4;
                if (prev_iv > 4) prev_iv = 4;
            }
        } else if (i == last_note) {
            chosen = old_deg[i];        /* cadence home, unchanged */
            while (hybrid_degree_note(chosen, base, deg, ndeg) < 48)
                chosen += ndeg;
            while (hybrid_degree_note(chosen, base, deg, ndeg) > 59)
                chosen -= ndeg;
            if (chosen == prev_deg && run >= 2) {
                if (hybrid_degree_note(chosen + ndeg, base, deg, ndeg) <= 59)
                    chosen += ndeg;
                else if (hybrid_degree_note(chosen - ndeg, base, deg, ndeg) >= 48)
                    chosen -= ndeg;
            }
            run = chosen == prev_deg ? run + 1 : 1;
        } else {
            int weights[9], total = 0, roll, iv;
            for (iv = -4; iv <= 4; iv++) {
                int target = prev_deg + iv;
                int note = hybrid_degree_note(target, base, deg, ndeg);
                int mod = ((target % ndeg) + ndeg) % ndeg;
                int w = prior[iv + 4] + counts[prev_iv + 4][iv + 4] * 24;
                if (prev_iv && iv == -prev_iv)
                    w += 12;
                if ((iv >= 3 || iv <= -3) &&
                    ((prev_iv >= 2 && iv > 0) || (prev_iv <= -2 && iv < 0)))
                    w /= 4;
                if (prev_deg > 3 && iv > 0) w /= 3;
                if (prev_deg < -2 && iv < 0) w /= 3;
                /* gradual opening by note count (ChatGPT 14) */
                if (notes_seen < 4 && (iv >= 2 || iv <= -2)) w /= 4;
                if (notes_seen < 4 && iv >= -1 && iv <= 1) w += 10;
                if (notes_seen >= 7 && (iv == 2 || iv == -2)) w += 8;
                if (ph_dir && notes_seen < 5 &&
                    ((ph_dir > 0 && iv > 0) || (ph_dir < 0 && iv < 0))) w += 6;
                if (ph_dir && notes_seen >= 7 &&
                    ((ph_dir > 0 && iv < 0) || (ph_dir < 0 && iv > 0))) w += 6;
                if (ph_range >= 6 && (iv >= 3 || iv <= -3)) w /= 2;
                if (ph_range <= 3 && notes_seen >= 4 &&
                    (iv == 2 || iv == -2)) w += 6;
                if (motif_iv[notes_seen & 3] &&
                    iv == motif_iv[notes_seen & 3]) w += 10;
                if (i == second_last && ph_final &&
                    ((ph_final > 0 && iv < 0) || (ph_final < 0 && iv > 0)))
                    w += 8;
                if (target >= -1 && target <= 4) w += 6;
                if (mod == chr) w += 14;
                if (mod == 0 || mod == 4) w += 8;
                if ((i & 3) == 0) {
                    if (mod == 0 || mod == 2 || mod == 4) w += 24;
                    else w = w / 3 + 1;
                }
                if (diffs < 2 && (target == theme_deg[i] ||
                                  target == old_deg[i]))
                    w = 1;              /* not a photocopy */
                if (note < 48 || note > 59)
                    w = 0;
                if (iv == 0 && run >= 2)
                    w = 0;
                if (i == second_last && old_deg[last_note] < 90 &&
                    note == hybrid_degree_note(old_deg[last_note], base,
                                               deg, ndeg))
                    w = 0;      /* cadence must not make a triple */
                if ((iv == 4 || iv == -4) && (i & 3))
                    w = 0;
                weights[iv + 4] = w;
                total += w;
            }
            if (total <= 0) {
                chosen = prev_deg + (prev_deg > 2 ? -1 : 1);
            } else {
                roll = (int)(melodic_rng(&r) % (uint32_t)total);
                chosen = prev_deg;
                for (iv = -4; iv <= 4; iv++) {
                    if (roll < weights[iv + 4]) { chosen = prev_deg + iv; break; }
                    roll -= weights[iv + 4];
                }
            }
            run = chosen == prev_deg ? run + 1 : 1;
        }
        if (chosen != theme_deg[i] && chosen != old_deg[i])
            diffs++;
        notes_seen++;
        if (started && i != first_note && old_deg[i] < 90) {
            int iv = chosen - prev_deg;
            if (iv < -4) iv = -4;
            if (iv > 4) iv = 4;
            prev_iv = iv;
        }
        prev_deg = chosen;
        dst->note = (uint8_t)hybrid_degree_note(chosen, base, deg, ndeg);
    }
}

/* the ANSWER from the THEME: the motif's rhythm, its contour mirrored around
 * the root for three groups, then a cadence home in the last group */
static void rebetiko_answer(pattern_t *p)
{
    bpart_t *mel = &p->bass[2];
    int root = mel->gen.root % 12, i, base;
    uint16_t mask = melodic_scales[tb_to_melodic_scale(mel->gen.scale)];
    /* DRAFT TURNS: eight cadence turns with their own rhythms (-1 = a
     * rest), drawn per song; step 16 always lands home on the root */
    static const int8_t cad[8][6] = {
        {8, 7, 5, 4, 0, 0},   {7, -1, 8, 7, 0, -1},
        {10, 8, -1, 7, 0, 12}, {5, 7, 8, -1, 0, 0},
        {12, 10, 8, 7, 0, -1}, {4, 5, 7, 8, 0, 0},
        {8, -1, 5, 7, 0, 7},  {7, 5, 4, 5, 0, -1}};
    int8_t cdb[6];
    const int8_t *cd = cdb;
    { int ci; for (ci = 0; ci < 6; ci++) cdb[ci] = cad[reb_draw(p, 21) & 7u][ci]; }
    int mode = (int)(reb_draw(p, 22) % 5u);
    base = 60 + root;
    if (base > 66)
        base -= 12;
    for (i = 0; i < 12; i++) {
        bstep_t *dst = &mel->step[36 + i];
        /* DRAFT TURNS: the answer is not always the same mirror --
         * mirror, mirror with the last group folded an octave, the
         * theme sequenced a degree up, each group read backwards and
         * mirrored, or mirror then plain theme a degree down */
        int src = mode == 3 ? (i & ~3) + (3 - (i & 3)) : i;
        *dst = mel->step[18 + i];       /* the theme's rhythm */
        if (bstep_gate(&mel->step[18 + src]) == G_NOTE) {
            int n = mel->step[18 + src].note;
            if (mode == 2)
                n = snap_scale(n + 2, root, mask);
            else if (mode == 4 && i >= 6)
                n = snap_scale(n - 2, root, mask);
            else {
                n = snap_scale(2 * base - n, root, mask);
                if (mode == 1 && i >= 8)
                    n += n <= 72 ? 12 : -12;
            }
            while (n < 36) n += 12;   /* fold by octaves, never clamp:
                                       * clamp changed the pitch class
                                       * (79 out-of-dromos melody notes) */
            while (n > 96) n -= 12;
            dst->note = (uint8_t)n;
            dst->flags = (uint8_t)((dst->flags & ~3u) | G_NOTE);
        } else if (mode == 3) {
            dst->flags = (uint8_t)((dst->flags & ~3u) | G_REST);
        }
    }
    hybrid_answer(p, base);             /* hybrid ANSWER, see above */
    if (reb_len(p) == 16) {             /* hasapiko: cadence 12-15, home on 15 */
        for (i = 0; i < 4; i++) {
            bstep_t *dst = &mel->step[48 + i];
            int deg = cd[i + 2];
            if (deg < 0) {
                dst->note = (uint8_t)base;
                dst->flags = G_REST;
            } else {
                dst->note = (uint8_t)snap_scale(base + deg, root, mask);
                dst->flags = (uint8_t)(G_NOTE | (i == 2 ? BS_ACCENT : 0));
            }
        }
        mel->step[51].note = (uint8_t)base;     /* always home, last 2/4 step */
        mel->step[51].flags = G_NOTE | BS_ACCENT;
        mel->step[52].flags = G_REST;
        mel->step[53].flags = G_REST;
        return;
    }
    {   /* cadence family: classic / sparse / tremolo home / ascending */
        int cfam = (int)(reb_draw(p, 64) & 3u);
        static const int8_t cf[4][6] = {
            {0, 0, 0, 0, 0, 0}, {-1, 8, -1, 4, 0, -1},
            {7, -1, 0, 0, 0, -1}, {4, 5, 7, 8, 0, 12}};
        if (cfam)
            for (i = 0; i < 6; i++)
                if (cf[cfam][i] || cfam == 1)
                    cdb[i] = cf[cfam][i];
    }
    for (i = 0; i < 6; i++) {
        bstep_t *dst = &mel->step[48 + i];
        if (cd[i] < 0) {
            dst->note = (uint8_t)base;
            dst->flags = G_REST;
        } else {
            dst->note = (uint8_t)snap_scale(base + cd[i], root, mask);
            dst->flags = (uint8_t)(G_NOTE | (i == 4 ? BS_ACCENT : 0));
        }
    }
}


/* The techno layers of a techno-rebetiko song (0.2.19), derived per section
 * like the drums and the following bass, so they always agree with the
 * melody window: a sparse Hijaz 303 line on the offbeats and Synth 3
 * answering with chord stabs between the bouzouki's phrases. INTRO keeps
 * only a pulse, ENDING lands home; THEME/ANSWER carry the full mix. */
/* TWO TURNTABLES techno deck: 303 + Synth 3. Serious minimal/dark
 * club techno of its own: a seeded minor motif (root/b3/5/b7/8ve)
 * that is NOT learned from the bouzouki, rhythm masks on the
 * continuous 16-step techno grid, the 303 role per track (acid
 * only sometimes), Synth 3 a dark stab/rolling figure with its
 * own motif, never answering the bouzouki's pauses and never
 * playing a kompania chord. Section sync only: intro/ending
 * sparser, theme builds, answer drops. Audible in every section. */
static void tech_deck_layers(pattern_t *p, int section)
{
    /* 303 FIX (Jiannis 2026-12-24: "to 303 den vgazei sosto ixo,
     * to exeis kai akolouthei san baso to bouzouki"). Diagnosis of
     * the old line: the BASS role (25% of tracks) played 36+root
     * on even steps -- literally a second bass; every other role
     * collapsed its motif to {0,3,7,12} and pulsed on the offbeat
     * (gp%4==2), the same step as the Synth 1 bass and the open
     * hat, dark-seated and loud (110-122). It read as a bass
     * following the tonic, never as an acid line. Slides were set
     * on steps whose NEXT step rested, so they only held the note
     * longer (BS_SLIDE slides into the next step).
     * Now, two-deck only: the 303 is always the techno deck's
     * acid line -- its own seeded minor motif with the full
     * degrees {0,3,5,7,10,12,15} and octave jumps, a syncopated
     * 16-step rhythm mask (not the bass's offbeat), accents and
     * slides only into a following note, mid register above the
     * Synth 1 bass (which alone carries the low end). Roles now
     * only change density/brightness: acid full, ex-bass rolling,
     * soft darker/sparser, sparse half. Synth 3 steps back to a
     * sparse dark stab so one lead speaks. Nothing reads the
     * Greek channel; sync is tempo + section only. */
    static const int8_t deg[7] = {0, 3, 5, 7, 10, 12, 15};
    /* acid rhythm masks, bit = step in the 16-step techno bar:
     * syncopated, rests built in, never a plain offbeat pulse */
    static const uint16_t amask[8] = {
        0x4A4D, /* 0 2 3 6 9 11 14    */
        0xA94A, /* 1 3 6 8 11 13 15   */
        0x552D, /* 0 2 3 5 8 10 12 14 */
        0x8B45, /* 0 2 6 8 9 11 15    */
        0x6A49, /* 0 3 6 9 11 13 14   */
        0xD24C, /* 2 3 6 9 12 14 15   */
        0x49AD, /* 0 2 3 5 7 11 14    */
        0xA659  /* 0 3 4 6 9 10 13 15 */
    };
    bpart_t *a = &p->bass[0], *s3 = &p->bass[3];
    int root = tech_root(p), len = reb_len(p), ph = pattern_loop_phase(p);
    int role = pattern_reb_303_role(p), i, j, di = 0;
    int8_t motif[16], motif3[16];
    uint8_t on303[18], note303[18];
    uint32_t mh = tech_draw(p, 31), mh3 = tech_draw(p, 41);
    uint32_t ah = tech_draw(p, 34);
    uint16_t rmask = amask[tech_draw(p, 32) % 8u];
    int var = (int)(tech_draw(p, 33) % 4u);
    int base = 48; /* +root: tonic pitch class, motif octaves lift it */
    a->len = (uint8_t)len; a->rate = RATE_16; a->dir = DIR_FWD; a->transpose = 24;
    s3->len = (uint8_t)len; s3->rate = RATE_16; s3->dir = DIR_FWD; s3->transpose = 24;
    for (i = 0; i < NSTEPS; i++) {
        a->step[i].note = (uint8_t)(48 + root);
        a->step[i].flags = G_REST;
        s3->step[i].note = (uint8_t)(60 + root);
        s3->step[i].flags = G_REST;
    }
    for (j = 0; j < 16; j++) {          /* own minor motif walk */
        uint32_t h;
        mh = mh * 1664525u + 1013904223u;
        h = mh >> 16;
        if (j == 0) di = 0;
        else if (h % 11u == 0u) di = di >= 4 ? di - 4 : di + 4;
        else if (h % 7u < 2u) ;         /* repeat degree, sometimes */
        else if (h % 4u < 2u) di += (h & 0x100u) ? 2 : 1;
        else di -= (h & 0x100u) ? 2 : 1;
        if (di < 0) di = 1;
        if (di > 6) di = 5;
        if (j == 8) di = (int)((h >> 4) % 3u);
        motif[j] = deg[di];
    }
    di = 2;
    for (j = 0; j < 16; j++) {          /* Synth 3's own figure */
        uint32_t h;
        mh3 = mh3 * 1664525u + 1013904223u;
        h = mh3 >> 16;
        if (j == 0) di = 2;
        else if (h % 5u < 2u) ;
        else if (h & 0x100u) di += 1;
        else di -= 1;
        if (di < 0) di = 0;
        if (di > 5) di = 5;
        motif3[j] = deg[di];
    }
    for (i = 0; i < len; i++) {
        int gp = ph * len + i, mi = gp & 15, on, iv = motif[mi];
        if (ph & 1) {                   /* cycle variation */
            if (var == 1) iv = motif[15 - mi];
            else if (var == 2 && iv >= 12) iv -= 12;
            else if (var == 3) iv = motif[(mi + 4) & 15];
        }
        on = (rmask >> mi) & 1u;
        if (role == REB_303_BASS)       /* rolling: mask rotated */
            on = (rmask >> ((mi + 5) & 15)) & 1u;
        else if (role == REB_303_SOFT)
            on = on && (mi % 2 == 0 || mi == 3 || mi == 11);
        else if (role == REB_303_SPARSE)
            on = on && (mi % 4 != 2) && ((ah >> mi) & 1u);
        if (section == SEC_INTRO)
            on = on && (mi == 0 || mi == 3 || mi == 6 || mi == 9 || mi == 11);
        else if (section == SEC_THEME)
            on = on && mi != 15;
        else if (section == SEC_ANSWER)
            on = on || mi == 15 ||
                 (role != REB_303_SPARSE && mi % 8 == 7);
        else if (section == SEC_ENDING)
            on = (i == len - 2) ||
                 (on && (mi == 0 || mi == 3 || mi == 6 || mi == 11));
        if (section == SEC_ENDING && i == len - 1)
            on = 0;
        on303[i] = (uint8_t)on;
        {   int nt = base + root + iv;
            if (section == SEC_ENDING && i == len - 2)
                nt = base + root;       /* landing home */
            if (nt > 74) nt -= 12;
            if (nt < 48) nt += 12;
            note303[i] = (uint8_t)nt;
        }
    }
    for (i = 0; i < len; i++) {
        int gp = ph * len + i, mi = gp & 15, on3;
        if (on303[i]) {
            int slide = i + 1 < len && on303[i + 1] &&
                        note303[i + 1] != note303[i] &&
                        ((ah >> ((mi + 7) & 15)) & 1u);
            a->step[i].note = note303[i];
            a->step[i].flags = (uint8_t)(G_NOTE |
                (((ah >> mi) & 1u) && mi % 2 == 0 ? BS_ACCENT : 0) |
                (slide ? BS_SLIDE : 0));
        }
        /* Synth 3: sparse dark stab behind the acid line */
        on3 = section == SEC_INTRO ? (gp % 16 == 6)
            : section == SEC_ENDING ? (gp % 16 == 6 || i == len - 2)
            : section == SEC_THEME ? (gp % 16 == 6 || gp % 16 == 14)
            : (gp % 16 == 6 || gp % 16 == 11 || gp % 16 == 14);
        if (section == SEC_ENDING && i == len - 1)
            on3 = 0;
        if (on3) {
            int nt = 55 + root + motif3[(mi + 8) & 15];
            if (nt > 74) nt -= 12;
            s3->step[i].note = (uint8_t)nt;
            s3->step[i].flags = (uint8_t)(G_NOTE | BS_ACCENT);
        }
    }
}

/* TWO TURNTABLES techno deck: 808 drums. A serious minimal/dark
 * club groove on the continuous 16-step techno grid (phase-aware:
 * the kick runs every 4 steps across the Greek window, it does
 * not follow the zeibekiko/hasapiko bar): four-on-the-floor kick
 * in every section, hat families, backbeat families (clap only in
 * some tracks/sections), rare rim tick, plain techno toms only as
 * a turnaround/fill. No darbuka/toumbeleki, no cowbell, no Latin
 * figure, no crash. Section sync only for intensity. */
static void tech_deck_drums(pattern_t *p, int section, int fill)
{
    dpart_t *dr = &p->drum[0];
    int len = reb_len(p), ph = pattern_loop_phase(p), k, row;
    int w = (int)(tech_draw(p, 11) % 20u);
    int bf = w < 7 ? 0 : w < 9 ? 1 : w < 11 ? 2 : w < 14 ? 3
           : w < 15 ? 4 : w < 17 ? 5 : w < 19 ? 6 : 7;
    int gf = (int)(tech_draw(p, 12) % 4u);      /* hat family */
    int ifam = (int)(tech_draw(p, 13) % 5u);    /* intro opening */
    int rim = (int)(tech_draw(p, 14) % 3u);
    uint32_t ghost = tech_draw(p, 15);
    for (row = 0; row < NDRUM; row++)
        drum_clear_row(dr, row, 0, len);
    for (k = 0; k < len; k++) {
        int gp = ph * len + k, m = gp & 15, bb = (m % 8 == 4);
        dr->accent[k >> 5] &= ~(1u << (k & 31));
        if (gp % 4 == 0) {                      /* the floor */
            sm_set(dr->hit[D8_BD], k);
            sm_set(dr->accent, k);
        }
        /* closed hats */
        if (section == SEC_INTRO) {
            int on = ifam == 0 ? (m % 4 == 2 || m == 0)
                   : ifam == 1 ? (m % 4 == 2)
                   : ifam == 2 ? (m % 4 == 2 || (m % 4 == 0 && ((ghost >> m) & 1u)))
                   : ifam == 3 ? (m % 4 == 0)
                               : (m % 2 == 0 && m != 14 && m != 10);
            if (on) sm_set(dr->hit[D8_CH], k);
        } else if (section == SEC_THEME) {
            if ((gf == 3 ? (m % 4 == 2 || m == 14) : (m % 2 == 0)) ||
                (m % 8 == 7 && ((ghost >> m) & 1u)))
                sm_set(dr->hit[D8_CH], k);
        } else if (section == SEC_ANSWER) {
            int on = gf == 1 ? (m != 3)                 /* driving 16ths */
                   : gf == 2 ? ((m % 2 == 0 && m != 2) || m % 8 == 7) /* breathes, above theme */
                             : (m % 2 == 0 || m % 8 == 7);
            if (on) sm_set(dr->hit[D8_CH], k);
        } else if (m % 4 == 2 && k < len - 2) {         /* ending */
            sm_set(dr->hit[D8_CH], k);
        }
        /* open hats: offbeats, sparse in minimal families */
        if (section == SEC_ANSWER) {
            if (gf == 3 ? (m == 6) : (m % 4 == 2))
                sm_set(dr->hit[D8_OH], k);
        } else if (section == SEC_THEME) {
            if (m == 14 || (gf == 1 && m % 8 == 6))
                sm_set(dr->hit[D8_OH], k);
        } else if (section == SEC_INTRO && ifam == 0 && m == 14) {
            sm_set(dr->hit[D8_OH], k);
        }
        /* backbeat: snare/clap families, claps only sometimes */
        if (section == SEC_INTRO) {
            if (bf == 7 && bb) sm_set(dr->hit[D8_CP], k);
            else if (bf == 1 && m == 12) sm_set(dr->hit[D8_CP], k);
            else if (bf == 0 && m == 12) sm_set(dr->hit[D8_SD], k);
            else if (bf == 6 && m == 15) sm_set(dr->hit[D8_SD], k);
        } else if (section == SEC_THEME) {
            if (bf == 1 || bf == 7) { if (bb) sm_set(dr->hit[D8_CP], k); }
            else if (bf != 3 && bb) sm_set(dr->hit[D8_SD], k);
            if (bf == 6 && m == 15) sm_set(dr->hit[D8_SD], k);
        } else if (section == SEC_ANSWER) {
            if (bf == 3) { if (m == 4) sm_set(dr->hit[D8_SD], k); }
            else if (bf == 1) { if (bb) sm_set(dr->hit[D8_CP], k); }
            else if (bf == 2) {
                if (bb) { sm_set(dr->hit[D8_SD], k); sm_set(dr->hit[D8_CP], k); }
            } else if (bf == 5) { if (m == 4) sm_set(dr->hit[D8_SD], k); }
            else if (bb) sm_set(dr->hit[D8_SD], k);
            if (bf == 4 && m == 14) sm_set(dr->hit[D8_CP], k);
            if (bf == 6 && m == 15) sm_set(dr->hit[D8_SD], k);
            if (rim == 0 && m == 11) sm_set(dr->hit[D8_RS], k);
            else if (rim == 1 && m == 3) sm_set(dr->hit[D8_RS], k);
            if (m == 14 && (tech_draw(p, 16) & 1u))
                sm_set(dr->hit[D8_LT], k);      /* techno tom turn */
        } else {                                /* ending landing */
            if (m == 4)
                sm_set(dr->hit[bf == 1 ? D8_CP : D8_SD], k);
        }
    }
    if (fill) {         /* club fills, kick floor untouched */
        int ff = (int)(tech_draw(p, 17 + (uint32_t)section) % 4u);
        if (ff == 0) {
            for (k = len - 4; k < len; k++) sm_set(dr->hit[D8_SD], k);
        } else if (ff == 1) {
            for (k = len - 6; k < len; k++) sm_set(dr->hit[D8_CH], k);
            sm_set(dr->hit[D8_OH], len - 1);
        } else if (ff == 2) {
            sm_set(dr->hit[D8_LT], len - 4);
            sm_set(dr->hit[D8_MT], len - 3);
            sm_set(dr->hit[D8_HT], len - 2);
            sm_set(dr->hit[D8_SD], len - 1);
        } else {
            drum_clear_row(dr, D8_CH, len - 2, 2);
            drum_clear_row(dr, D8_SD, len - 2, 2);
            drum_clear_row(dr, D8_CP, len - 2, 2);
            sm_set(dr->hit[D8_SD], len - 4);
        }
    }
}

static void rebetiko_techno_layers(pattern_t *p, int section)
{
    if (pattern_is_reb_two_deck(p)) {
        tech_deck_layers(p, section);   /* no chord/melody read at all */
        return;
    }
    /* DRAFT QUALITY: three 303 answer placements per song */
    static const uint8_t at_tab[3][5] = {
        {2, 6, 10, 14, 16}, {3, 7, 11, 14, 16}, {2, 5, 9, 13, 16}};
    const uint8_t *at = at_tab[reb_draw(p, 31) % 3u];
    bpart_t *a = &p->bass[0], *s3 = &p->bass[3];
    uint8_t pc[4], notes[3];
    int root = p->bass[2].gen.root % 12, g, i;
    for (g = 0; g < 4; g++)
        pattern_rebetiko_chord(p, g, notes, &pc[g]);
    a->len = (uint8_t)reb_len(p); a->rate = RATE_16; a->dir = DIR_FWD; a->transpose = 24;
    s3->len = (uint8_t)reb_len(p); s3->rate = RATE_16; s3->dir = DIR_FWD; s3->transpose = 24;
    for (i = 0; i < NSTEPS; i++) {
        a->step[i].note = (uint8_t)(48 + root);
        a->step[i].flags = G_REST;
        s3->step[i].note = (uint8_t)(60 + root);
        s3->step[i].flags = G_REST;
    }
    if (pattern_is_reb_techno2(p)) {
        /* TECHNO2 layers (Jiannis 2026-12-23: danceable techno
         * first, bouzouki inside/behind the remix, rhythm techno):
         * a real acid 303 line and a techno SYNTH 3 figure on the
         * continuous kick grid, families drawn per track. Notes
         * stay in the song's harmony (chord root, fifth, octave,
         * the Hijaz flat second as colour), so the Greek song is
         * inside the techno, not replaced by it. */
        /* HYBRID 303 MOTIF (Jiannis 2026-12-23: "to 303 kanei
         * panta sxedon ton idio xarakteristiko ixo kai tin idia
         * melodia kai akolouthia -- me to AI pou exoume valei na
         * diavazei sosta, na min paizei ta idia sinexeia").
         * Diagnosis: notes came from ONE fixed interval table
         * indexed by step, 4 rhythm families, accent/slide always
         * on the same steps -- every track the same characteristic
         * line. Now the hybrid mechanism learns the bouzouki
         * theme's movements (interval histogram of the stored
         * theme window) and answers with its OWN motif: a seeded
         * walk over minor degrees biased by those movements,
         * 12 rhythm masks, accent/slide drawn per track, second
         * half of the cycle a variation (mirror / octave fold /
         * degree shift). Sections distinct: INTRO sparse (303
         * silent or one push, SYNTH 3 silent), THEME build at
         * half density, ANSWER drop full motif, ENDING one
         * landing push. Names INTRO/THEME/ANSWER/ENDING as
         * before. Two decks stay: bouzouki Greek on top, club
         * techno below, tonic sequencer. */
        static const int8_t deg[7] = {0, 3, 5, 7, 10, 12, 15};
        static const uint16_t mask12[12] = {
            0xAAAA, 0x4444, 0x6D6D, 0x9249, 0x5555, 0xDB6D,
            0x4924, 0xB6B6, 0x6DB6, 0x2492, 0xEDB6, 0x5A5A};
        int len = reb_len(p), ph = pattern_loop_phase(p);
        int role = pattern_reb_303_role(p);
        int8_t motif[16];
        uint32_t mh = reb_draw(p, 201), ah = reb_draw(p, 202);
        uint16_t rmask = mask12[reb_draw(p, 203) % 12u];
        int var = (int)(reb_draw(p, 204) % 4u);
        int intro_push = (int)(reb_draw(p, 205) % 5u); /* 0,1 silent */
        {   /* learn theme movements: count up/down/same in window */
            int up = 1, dn = 1, same = 2, prev = -1, j;
            int di = 0;
            for (j = 18; j < 18 + len; j++) {
                if (bstep_gate(&p->bass[2].step[j]) != G_NOTE) continue;
                if (prev >= 0) {
                    int d = p->bass[2].step[j].note - prev;
                    if (d > 0) up++; else if (d < 0) dn++; else same++;
                }
                prev = p->bass[2].step[j].note;
            }
            for (j = 0; j < 16; j++) {
                uint32_t h;
                mh = mh * 1664525u + 1013904223u;
                h = mh >> 16;
                if (j == 0) di = 0;
                else if (h % (uint32_t)(up + dn + same) < (uint32_t)same)
                    ;                       /* repeat degree */
                else if (h % (uint32_t)(up + dn) < (uint32_t)up)
                    di += (h & 0x100u) ? 2 : 1;
                else
                    di -= (h & 0x100u) ? 2 : 1;
                if (di < 0) di = 0;
                if (di > 6) di = 6;
                if (j == 8) di = (int)((h >> 4) % 3u); /* re-anchor */
                motif[j] = deg[di];
            }
        }
        for (i = 0; i < len; i++) {
            int gp = ph * len + i;
            int mi = gp & 15;
            int on303, on3;
            int iv = motif[mi];
            iv = iv >= 12 ? 12 : iv >= 7 ? 7 : iv >= 3 ? 3 : 0; /* MINIMAL tonic */
            if (ph & 1) {                   /* cycle variation */
                if (var == 1) iv = motif[15 - mi];        /* mirror */
                else if (var == 2 && iv >= 12) iv -= 12;  /* fold */
                else if (var == 3) iv = deg[(mi + 3) & 6] == iv
                    ? iv : motif[(mi + 4) & 15];          /* rotate */
            }
            /* AUDIBLE MINIMAL (Jiannis 2026-12-24): the 303 motif
             * plays in EVERY section -- intro and ending included,
             * offbeat-led so the kick floor stays clear, denser in
             * the answer, never a screech wall. (void)intro_push:
             * the old silent-intro draw no longer gates anything. */
            (void)intro_push;
            if (section == SEC_INTRO || section == SEC_ENDING)
                on303 = (gp % 4 == 2) ||
                        (role == REB_303_ACID && gp % 16 == 15) ||
                        (section == SEC_ENDING && i == len - 2);
            else if (role == REB_303_SPARSE)
                on303 = section == SEC_THEME ? (gp % 4 == 2)
                        : (gp % 4 == 2 || gp % 16 == 14);
            else if (role == REB_303_BASS)
                on303 = section == SEC_THEME
                        ? (gp % 4 == 2 || gp % 16 == 14)
                        : (gp % 2 == 0);   /* rolling acid-bass 8ths */
            else if (role == REB_303_SOFT)
                on303 = section == SEC_THEME
                        ? (gp % 4 == 2 || gp % 8 == 7)
                        : (gp % 4 == 2 || gp % 8 == 3 || gp % 8 == 7);
            else /* ACID: motif every bar, slide push, no wall */
                on303 = section == SEC_THEME
                        ? (gp % 4 == 2 || gp % 16 == 15)
                        : (gp % 4 == 3 || gp % 16 == 2 ||
                           (((rmask >> mi) & 1u) && gp % 8 == 6));
            if (section == SEC_ENDING && i == len - 1)
                on303 = 0;                  /* land, then air */
            if (on303) {
                int nt;
                if (role == REB_303_BASS)
                    nt = 36 + root + (iv >= 12 ? 12 : iv >= 7 ? 7 : 0);
                else if (role == REB_303_SOFT)
                    nt = 48 + root + (iv > 12 ? iv - 12 : iv); /* mid: audible */
                else if (role == REB_303_SPARSE)
                    nt = 48 + root + (i == len - 2 ? 0 : iv);
                else
                    nt = 48 + root + iv;
                if (nt > 71) nt -= 12;
                a->step[i].note = (uint8_t)nt;
                a->step[i].flags = (uint8_t)(G_NOTE |
                    (role != REB_303_BASS &&
                     ((ah >> mi) & 1u) && gp % 4 == 2 ? BS_ACCENT : 0) |
                    (role == REB_303_ACID &&
                     ((ah >> (mi ^ 5)) & 1u) && gp % 4 == 3
                         ? BS_SLIDE : 0) |
                    (role == REB_303_SOFT && gp % 8 == 7
                         ? BS_SLIDE : 0));
            }
            /* SYNTH 3 AUDIBLE in every section (2026-12-24):
             * dark short stab / rolling figure in the MID
             * register, interleaved with the 303 offbeats (one
             * lead at a time), notes answer the motif. Acid
             * role: SYNTH 3 is the rolling figure (8ths in the
             * answer); other roles: syncopated stab. */
            if (role == REB_303_ACID)
                on3 = section == SEC_ANSWER ? (gp % 2 == 1)
                    : section == SEC_THEME ? (gp % 4 == 2)
                    : (gp % 8 == 2 || gp % 8 == 6);
            else
                on3 = section == SEC_ANSWER
                        ? (gp % 8 == 3 || gp % 8 == 6 || gp % 16 == 11)
                    : section == SEC_THEME
                        ? (gp % 8 == 3 || gp % 8 == 6)
                        : (gp % 8 == 6 || gp % 16 == 3);
            if (section == SEC_ENDING && i == len - 2)
                on3 = 1;                    /* landing stab */
            if (section == SEC_ENDING && i == len - 1)
                on3 = 0;
            if (on3) {
                int nt = 55 + root + (motif[(mi + 8) & 15] > 10
                                      ? 7 : motif[(mi + 8) & 15]);
                if (nt > 74) nt -= 12;
                s3->step[i].note = (uint8_t)nt;
                s3->step[i].flags = (uint8_t)(G_NOTE | BS_ACCENT);
            }
        }
        return;
    }
    if (section == SEC_ENDING) {
        /* DRAFT TURNS: the ending stab and the 303 push land in a
         * different place per song, not always step 16 alone */
        static const uint8_t stab_at[4] = {16, 12, 14, 16};
        static const uint8_t push_at[4] = {17, 15, 14, 17};
        uint32_t d = reb_draw(p, 32);
        int s = stab_at[d & 3u];
        if (s >= reb_len(p)) s = 12;    /* hasapiko ending stab inside 2/4 */
        s3->step[s].note = (uint8_t)(60 + root);
        s3->step[s].flags = G_NOTE | BS_ACCENT;
        if (d & 4u) {                   /* some endings answer twice */
            int s2 = s == 16 ? 12 : reb_len(p) == 16 ? 14 : 16;
            s3->step[s2].note = (uint8_t)(60 + pc[3]);
            if (s3->step[s2].note > 71)
                s3->step[s2].note = (uint8_t)(s3->step[s2].note - 12);
            s3->step[s2].flags = G_NOTE;
        }
        if (d & 8u) {                   /* some endings keep a 303 push */
            int sp = push_at[(d >> 4) & 3u];
            if (sp >= reb_len(p)) sp = 15;
            a->step[sp].note = (uint8_t)(48 + root);
            a->step[sp].flags = G_NOTE;
        }
        return;
    }
    for (i = 0; i < 5; i++) {
        int s = at[i];
        if (s >= reb_len(p)) s = 15;    /* hasapiko push home */
        g = s >= 12 ? 3 : s / 4;
        if (section != SEC_INTRO || s == 10) {
            a->step[s].note = (uint8_t)(48 + pc[g]);
            a->step[s].flags = (uint8_t)(G_NOTE | (s == 14 ? BS_SLIDE : 0));
        }
    }
    {   /* 0.2.36: Synth 3 answers in the bouzouki's actual pauses
         * (one lead at a time), on even steps, chord root of the group.
         * INTRO one answer, THEME up to three, ANSWER up to five. */
        int want = section == SEC_INTRO ? 1 : section == SEC_THEME ? 3 : 5;
        if (section != SEC_INTRO && (reb_draw(p, 33) & 1u))
            want--;                     /* some songs answer sparser */
        int got = 0, s;
        for (s = 2; s < reb_len(p) && got < want; s++) {  /* pauses, wherever they fall */
            if (bstep_gate(&p->bass[2].step[s]) == G_NOTE)
                continue;
            g = s >= 12 ? 3 : s / 4;
            s3->step[s].note = (uint8_t)(60 + pc[g]);
            if (s3->step[s].note > 71)
                s3->step[s].note = (uint8_t)(s3->step[s].note - 12);
            s3->step[s].flags = (uint8_t)(G_NOTE | (got == 0 ? BS_ACCENT : 0));
            got++;
        }
    }
    if (section == SEC_THEME || section == SEC_ANSWER) {
        int push = reb_len(p) - 1;
        a->step[push].note = (uint8_t)(48 + root);
        a->step[push].flags = G_NOTE;          /* the push back to the top */
    }
}

/* TECHNO2 drum variety (Jiannis 2026-12-23: claps in EVERY song and
 * every stage, same intro every time -- "thelo techno, to bouzouki
 * tha kratisei ton elliniko charaktira kai apo piso olo to ypoloipo
 * techno; ta claps merikes fores orea, ochi se kathe tragoudi").
 * Pure hash of the generation seed, no storage, no RNG stream: a
 * locked 808 keeps its family, old live patterns (techno2 bit clear)
 * never reach this. Backbeat family bf, weighted /20:
 *   0 snare 7, 1 clap 2, 2 snare+clap stack in drop 2,
 *   3 minimal (snare drop only) 3, 4 snare + clap push 1,
 *   5 hat-led (half snare drop) 2, 6 ghost snare 2,
 *   7 clap intro/build -> snare drop 1.
 * Clap sounds in the drop of ~1 track in 4, in the intro of ~1 in 20.
 * Intro family ifam 0..4: how the intro drums open (see hats below). */
static void reb_techno2_drum_families(const pattern_t *p, int *bf,
                                      int *ifam)
{
    uint32_t h = (p->bass[2].gen.seed ^ 0xC1A9D00Du) * 2654435761u;
    int w;
    h ^= h >> 15;
    w = (int)(h % 20u);
    *bf = w < 7 ? 0 : w < 9 ? 1 : w < 11 ? 2 : w < 14 ? 3
          : w < 15 ? 4 : w < 17 ? 5 : w < 19 ? 6 : 7;
    *ifam = (int)((h >> 8) % 5u);
}


/* GREEK7 DRAFT (Jiannis 2026-12-25): the 2-phrase table that
 * replaced the per-song Greek generation in 0.2.70 is removed.
 * The bouzouki window is again the stored theme/answer generated
 * for THIS song from the dromos rules (pattern_generate_melodic +
 * hybrid answer + cadence), intro/ending whole, centre contained,
 * and melody_arc walks it through the 8 phases (144 steps
 * zeibekiko, 128 hasapiko) with question/answer/climax/turnaround
 * -- as in the liked draft-303-variety of 2026-12-23. Bouzouki
 * lane only; sound, level 112, kompania and the techno deck are
 * untouched; old saved patterns play exactly as before. */

/* GREEK8 DRAFT (Jiannis 2026-12-25): GREEK7 worlds/style are right
 * and much better, but the bouzouki stays the SAME in all four
 * sections while the techno instruments change -- intro is a copy
 * of the theme window and ending a copy of the answer window
 * (measured 86-88% / 93-96% same-step, ~9-11 notes/bar everywhere).
 * Old behaviour he remembers: the bouzouki itself fills and empties.
 * Shape ONLY the bouzouki playing window, last in apply_rebetiko,
 * after drums/bass/303/Synth 3/kompania have derived exactly as
 * before, so the techno deck and the hybrid interaction are
 * bit-identical. Stored theme/answer material is never touched;
 * draws come from reb_draw (theme hash), so LOCK Synth 2 keeps the
 * exact shaped phrase and a song code recreates it. Old saved
 * patterns (two-deck marker clear) never reach this.
 *   INTRO  taximi presentation: ~6 notes, lower register, long
 *          ties, sparse first half arriving fuller, the dromos'
 *          characteristic interval stated early, 2 accents.
 *   THEME  build/fill, contained: 7-8 spaced notes with ties
 *          (middle slower/sparser, never empty), head accents.
 *   ANSWER climax: fullest window, diplopenia re-plucks filling
 *          rests (less on contained fast tracks), second half
 *          lifted a register, most accents.
 *   ENDING emptying: ~5 notes, emptier second half, descending
 *          contour home to a long accented tonic, 1 accent. */
static void greek8_shape_section(pattern_t *p, int section, int base,
                                 int root, uint16_t mask)
{
    bpart_t *mel = &p->bass[2];
    int len = reb_len(p), i, kept;
    uint32_t d = reb_draw(p, 301u + (uint32_t)section);
    if (section == SEC_ANSWER) {
        int contained = pattern_is_reb_central_sparse(p);
        for (i = 0; i < len; i++)
            mel->step[i].flags &= (uint8_t)~BS_ACCENT;
        for (i = 1; i < len; i++) {
            if (bstep_gate(&mel->step[i]) == G_REST &&
                bstep_gate(&mel->step[i - 1]) == G_NOTE &&
                (i & 1) && (!contained || i >= len / 2) &&
                ((d >> (i & 15)) & 1u)) {
                mel->step[i].note = mel->step[i - 1].note;
                mel->step[i].flags = G_NOTE;   /* diplopenia fill */
            }
        }
        for (i = len / 2; i < len; i++)
            if (bstep_gate(&mel->step[i]) == G_NOTE &&
                mel->step[i].note <= 74 && ((d >> 16) & 3u) != 0)
                mel->step[i].note = (uint8_t)(mel->step[i].note + 12);
        for (i = 0; i < len; i += 4)
            if (bstep_gate(&mel->step[i]) == G_NOTE)
                mel->step[i].flags |= BS_ACCENT;
        if (bstep_gate(&mel->step[12]) == G_NOTE)
            mel->step[12].flags |= BS_ACCENT;  /* climax head */
        return;
    }
    if (section == SEC_THEME) {
        reb_sparse_thin_window(mel, len, reb_sparse_hash(mel->gen.seed));
        for (i = 0; i < len; i++) {
            mel->step[i].flags &= (uint8_t)~BS_ACCENT;
            if ((i % 4) == 0 && bstep_gate(&mel->step[i]) == G_NOTE)
                mel->step[i].flags |= BS_ACCENT;
        }
        return;
    }
    /* INTRO / ENDING: thin to a target, opposite halves.
     * GREEK11 (Jiannis: intro always enters the same style): the
     * intro now has six drawn families per track -- 0 taximi low
     * sparse, 1 high bright entry fuller, 2 fast diplopenia run-in,
     * 3 slow long ties very sparse, 4 straight rhythmic medium,
     * 5 descending call high to low. Greek character and the
     * dromos characteristic stay; register, density and speed feel
     * change track to track. Ending shaping is unchanged. */
    {
        static const int8_t intro_target[6] = {5, 7, 9, 4, 7, 6};
        int istyle = section == SEC_INTRO
                   ? (int)(reb_draw(p, 310u) % 6u) : 0;
        /* GREEK13 (Jiannis 2026-12-25): GREEK12 discarded whole --
         * back to GREEK11 exactly. Intro family 1 (high bright
         * entry, notes lifted +12 -- the "piano" of Intro 2) is
         * replaced by family 3 (slow long ties, the intro type he
         * liked). Everything else is GREEK11 byte-identical. */
        if (istyle == 1)
            istyle = 3;
        int target = section == SEC_INTRO ? intro_target[istyle] : 5;
        int score[18];
        for (i = 0; i < len; i++) {
            score[i] = -100;
            if (bstep_gate(&mel->step[i]) != G_NOTE)
                continue;
            score[i] = ((i % 4) == 0 ? 6 : 0) + ((i & 1) ? 0 : 2) +
                       (int)((d >> (i & 15)) & 3u);
            if (section == SEC_INTRO) {
                if (istyle == 0)
                    score[i] += i >= len / 2 ? 5 : -2; /* arrives fuller */
                else if (istyle == 1)
                    score[i] += (int)mel->step[i].note / 6; /* high entry */
                else if (istyle == 2)
                    score[i] += i < len / 2 ? 4 : 0;    /* fast run-in */
                else if (istyle == 3)
                    score[i] += (i % 4) == 0 ? 6 : -4;  /* slow, on heads */
                else if (istyle == 4)
                    score[i] += (i % 4) == 2 ? 5 : 0;   /* straight offbeat */
                else
                    score[i] += i < len / 2
                        ? (int)mel->step[i].note / 6 : 0; /* descending call */
            }
            else
                score[i] += i < len / 2 ? 5 : -3;   /* empties out */
            if (i == 0)
                score[i] += 20;
            if (i == len - 2)
                score[i] += section == SEC_ENDING ? 20 : 8;
        }
        kept = 0;
        for (i = 0; i < len; i++)
            if (bstep_gate(&mel->step[i]) == G_NOTE)
                kept++;
        while (kept > target) {
            int worst = -1;
            for (i = 0; i < len; i++)
                if (bstep_gate(&mel->step[i]) == G_NOTE &&
                    (worst < 0 || score[i] < score[worst]))
                    worst = i;
            if (worst < 0)
                break;
            mel->step[worst].flags = G_REST;
            kept--;
        }
        for (i = 0; i < len; i++) {
            mel->step[i].flags &= (uint8_t)~BS_ACCENT;
            if (bstep_gate(&mel->step[i]) != G_NOTE)
                continue;
            if (section == SEC_INTRO && istyle == 1) {
                if (mel->step[i].note <= 74 && (i & 1) == 0)
                    mel->step[i].note = (uint8_t)(mel->step[i].note + 12);
            } else if (section == SEC_INTRO && istyle == 5) {
                if (i < len / 2 && mel->step[i].note <= 74)
                    mel->step[i].note = (uint8_t)(mel->step[i].note + 12);
                else if (i >= len / 2 && mel->step[i].note > base + 12)
                    mel->step[i].note = (uint8_t)(mel->step[i].note - 12);
            } else if (section == SEC_INTRO &&
                       (istyle == 2 || istyle == 4)) {
                if (mel->step[i].note > base + 17)
                    mel->step[i].note = (uint8_t)(mel->step[i].note - 12);
            } else if (mel->step[i].note > base + 12)
                mel->step[i].note = (uint8_t)(mel->step[i].note - 12);
        }
        if (section == SEC_INTRO && istyle == 2) {
            /* fast family: diplopenia re-plucks fill the rests */
            for (i = 1; i < len; i++)
                if (i < len / 2 && bstep_gate(&mel->step[i]) == G_REST &&
                    bstep_gate(&mel->step[i - 1]) == G_NOTE && (i & 1)) {
                    mel->step[i].note = mel->step[i - 1].note;
                    mel->step[i].flags = G_NOTE;
                }
        }
        if (section == SEC_INTRO) {
            /* characteristic interval of the dromos, stated early at
             * a drawn place: Hijaz b2->3, Ousak b2->1, Rast 3->6,
             * Sabah b3/b4 rub, Hijazkar 7->1 (semitone offsets,
             * snapped into the dromos). */
            static const int8_t chr_deg[5][2] = {
                {1, 4}, {1, 0}, {4, 9}, {3, 4}, {11, 12}};
            int mscale = tb_to_melodic_scale(mel->gen.scale);
            int at = 2 + (int)((d >> 20) % 3u) * 2;   /* 2, 4 or 6 */
            if (istyle == 1 || istyle == 4)
                at = len / 2;               /* stated later, not always early */
            if (mscale >= 6 && mscale <= 10 && at + 2 < len) {
                mel->step[at].note = (uint8_t)snap_scale(
                    base + chr_deg[mscale - 6][0], root, mask);
                mel->step[at].flags = G_NOTE;
                mel->step[at + 2].note = (uint8_t)snap_scale(
                    base + chr_deg[mscale - 6][1], root, mask);
                mel->step[at + 2].flags = G_NOTE;
            }
            if (bstep_gate(&mel->step[0]) != G_NOTE) {
                mel->step[0].note = (uint8_t)base;
                mel->step[0].flags = G_NOTE;
            }
            if (istyle != 3)
                mel->step[0].flags |= BS_ACCENT;
            if (istyle == 4) {
                for (i = 2; i < len; i += 4)
                    if (bstep_gate(&mel->step[i]) == G_NOTE)
                        mel->step[i].flags |= BS_ACCENT;
            } else if (bstep_gate(&mel->step[len - 2]) == G_NOTE)
                mel->step[len - 2].flags |= BS_ACCENT;
        } else {
            /* descending way home: kept notes take a drawn
             * descending degree road into the tonic (positions and
             * rhythm stay this song's, so endings still differ). */
            static const int8_t road[4][5] = {
                {8, 7, 5, 2, 0}, {10, 7, 5, 1, 0},
                {8, 7, 4, 2, 0}, {7, 5, 4, 2, 0}};
            const int8_t *rd = road[(d >> 20) & 3u];
            int pos[18], n = 0, k;
            for (i = 0; i < len; i++)
                if (bstep_gate(&mel->step[i]) == G_NOTE)
                    pos[n++] = i;
            for (k = 0; k < n; k++) {
                /* stored note under a descending ceiling: this
                 * song's own pitches, emptied and walked home --
                 * not one fixed road for every ending */
                int deg = n <= 1 ? 0
                        : rd[(k * 4) / (n - 1 > 0 ? n - 1 : 1)];
                int ceil = snap_scale(base + deg, root, mask);
                if (k == n - 1)
                    mel->step[pos[k]].note = (uint8_t)base;
                else if (mel->step[pos[k]].note > ceil)
                    mel->step[pos[k]].note = (uint8_t)ceil;
                mel->step[pos[k]].flags = G_NOTE;
            }
            mel->step[len - 2].note = (uint8_t)base;
            mel->step[len - 2].flags = G_NOTE | BS_ACCENT;
            mel->step[len - 1].flags = G_REST;
        }
        if (section != SEC_INTRO || istyle == 0 || istyle == 3 ||
            istyle == 5)
            reb_sparse_ties(mel->step, len); /* long held notes ring */
    }
}


/* GREEK10 Deck A: the PURE TECHNO genre engine, literally. A temp
 * pattern is generated by pattern_generate_techno (same seed/root/
 * style as a TECHNO-mode track) and derived by apply_techno for the
 * shared section; the Greek bar window (18/16 steps) then slices the
 * techno sequence at its global step, so over time the techno deck
 * plays exactly the pure-techno sequence -- own drums, 303, Synth 1
 * bass and Synth 3, own sections. Only the pure-techno Synth 2 stab
 * lane is absent: that lane is the bouzouki. Nothing here reads the
 * Greek notes, rhythm, world or dromos. */
static void pure_tech_deck(pattern_t *p, int section, int fill)
{
    pattern_t t;
    int len = reb_len(p), ph = pattern_loop_phase(p), i, row, lane;
    uint32_t seed = p->bass[0].gen.seed;
    pattern_init(&t, seed, seed ^ 0x9E3779B9u);
    pattern_generate_techno(&t, (uint8_t)tech_root(p), seed,
                            (uint8_t)pattern_reb_deck10_style(p));
    t.drum[0].rsv[1] = (uint8_t)((t.drum[0].rsv[1] & ~3u) |
                                 (p->drum[0].rsv[1] & 3u)); /* loop bars */
    apply_techno(&t, section, fill);
    for (row = 0; row < NDRUM; row++)
        for (i = 0; i < len; i++) {
            int g = (ph * len + i) & 15;
            if ((t.drum[0].hit[row][g >> 5] >> (g & 31)) & 1u)
                sm_set(p->drum[0].hit[row], i);
            else
                p->drum[0].hit[row][i >> 5] &= ~(1u << (i & 31));
        }
    for (i = 0; i < len; i++) {
        int g = (ph * len + i) & 15;
        if ((t.drum[0].accent[g >> 5] >> (g & 31)) & 1u)
            sm_set(p->drum[0].accent, i);
        else
            p->drum[0].accent[i >> 5] &= ~(1u << (i & 31));
    }
    p->drum[0].len = (uint8_t)len;
    for (lane = 0; lane < 4; lane++) {
        int ll;
        if (lane == 2)
            continue;                    /* bouzouki lane: Greek deck */
        ll = t.bass[lane].len ? t.bass[lane].len : 16;
        for (i = 0; i < len; i++)
            p->bass[lane].step[i] = t.bass[lane].step[(ph * len + i) % ll];
        p->bass[lane].len = (uint8_t)len;
        p->bass[lane].rate = RATE_16;
    }
}
void pattern_deck10_vary(const pattern_t *p, auto_vary_t *v)
{   /* Deck A cast = pure TECHNO cast for its style/seed; Greek
     * bouzouki/kompania fields stay exactly as the world seated */
    auto_vary_t t;
    int i;
    if (!pattern_is_reb_deck10(p))
        return;
    pattern_auto_vary_style(p->bass[0].gen.seed,
                            pattern_reb_deck10_style(p), &t);
    v->style = t.style;
    v->tempo = t.tempo > 127 ? 127 : t.tempo; /* master clock cap */
    v->s1_preset = t.s1_preset;
    v->s3_preset = t.s3_preset;
    /* GREEK11 (Jiannis 2026-12-25 recordings): the bright chord-stack
     * Synth 3 presets read as a piano playing along in the ANSWER
     * (TECHNO STAB 2 / CHORD STAB 7: short bright minor chord hits).
     * In the two-deck mix only, revoice them -- patterns, notes,
     * levels and the pure TECHNO genre are untouched: STAB becomes
     * the single resonant ACID LINE (3), CHORD STAB the slow-attack
     * TECHNO PAD (1) behind the bouzouki. No piano, no extra string
     * pretending; the techno deck keeps its identity. */
    if (v->s3_preset == 2) v->s3_preset = 3;
    else if (v->s3_preset == 7) v->s3_preset = 1;
    for (i = 0; i < 4; i++) v->s3_knob[i] = t.s3_knob[i];
    for (i = 0; i < 12; i++) v->p303[i] = t.p303[i];
    for (i = 0; i < 17; i++) v->kit[i] = t.kit[i];
    v->p303_rev = t.p303_rev;
    v->p303_dly = t.p303_dly;
}
static void apply_rebetiko(pattern_t *p, int section, int fill)
{
    bpart_t *mel = &p->bass[2];
    dpart_t *dr = &p->drum[0];
    int root = mel->gen.root % 12, i, base;
    uint16_t mask = melodic_scales[tb_to_melodic_scale(mel->gen.scale)];
    uint32_t r = mel->gen.seed ^ (uint32_t)(section * 0x85EBCA6Bu);
    base = 60 + root;
    if (base > 66)
        base -= 12;
    mel->len = (uint8_t)reb_len(p);    /* 18 zeibekiko, 16 hasapiko 2/4 */
    mel->rate = RATE_16;
    mel->dir = DIR_FWD;
    if (section == SEC_THEME || section == SEC_ANSWER) {
        int from = section == SEC_THEME ? 18 : 36;
        for (i = 0; i < reb_len(p); i++)
            mel->step[i] = mel->step[from + i];
        if (section == SEC_THEME) {
            /* DRAFT TURNS: the build's last group turns differently
             * per song (window only -- the stored theme is intact):
             * plain, thinned to a push home, tremolo re-plucks, the
             * group folded an octave, sequenced a degree up, or a
             * short cadence replacing the tail */
            int mode = (int)(reb_draw(p, 41) % 8u);
            /* central-sparse: no mode guard here -- the turn modes
             * feed the bass/303/Synth 3 derivation, which must stay
             * exactly remix-slow; the thinning at the end of
             * apply_rebetiko contains the bouzouki window itself */
            if (mode == 1) {
                for (i = 13; i < reb_len(p) - 1; i += 2)
                    mel->step[i].flags = G_REST;
                mel->step[reb_len(p) - 1].note = (uint8_t)snap_scale(base + 7, root, mask);
                mel->step[reb_len(p) - 1].flags = G_NOTE;
            } else if (mode == 2) {
                for (i = 12; i + 1 < reb_len(p); i += 2)
                    if (bstep_gate(&mel->step[i]) == G_NOTE &&
                        bstep_gate(&mel->step[i + 1]) == G_REST) {
                        mel->step[i + 1] = mel->step[i];
                        mel->step[i + 1].flags = G_NOTE;
                    }
            } else if (mode == 3) {
                for (i = 12; i < reb_len(p); i++)
                    if (bstep_gate(&mel->step[i]) == G_NOTE)
                        mel->step[i].note = (uint8_t)(
                            mel->step[i].note >= 60 ? mel->step[i].note - 12
                                                    : mel->step[i].note + 12);
            } else if (mode == 4) {
                for (i = 12; i < reb_len(p) - 1; i++)
                    if (bstep_gate(&mel->step[i]) == G_NOTE)
                        mel->step[i].note = (uint8_t)snap_scale(
                            mel->step[i].note + 2, root, mask);
                mel->step[reb_len(p) - 1].note = (uint8_t)base;
                mel->step[reb_len(p) - 1].flags = G_NOTE | BS_ACCENT;
            } else if (mode == 5) {
                static const int8_t tail[4] = {8, 7, 5, 0};
                int at = reb_len(p) - 4;
                for (i = 0; i < 4; i++) {
                    mel->step[at + i].note =
                        (uint8_t)snap_scale(base + tail[i], root, mask);
                    mel->step[at + i].flags =
                        (uint8_t)(G_NOTE | (i == 3 ? BS_ACCENT : 0));
                }
            } else if (mode == 6) {
                for (i = 10; i < reb_len(p) - 2; i += 3) mel->step[i].flags = G_REST;
                mel->step[reb_len(p)-1].note = (uint8_t)snap_scale(base + 5, root, mask);
                mel->step[reb_len(p)-1].flags = G_NOTE;
            } else if (mode == 7) {
                for (i = 12; i < reb_len(p) - 1; i++) if (bstep_gate(&mel->step[i]) == G_NOTE) mel->step[i].note = (uint8_t)snap_scale(mel->step[i].note - 2, root, mask);
                mel->step[reb_len(p)-1].note = (uint8_t)base; mel->step[reb_len(p)-1].flags = G_NOTE | BS_ACCENT;
            }
        }
    } else if (section == SEC_INTRO) {
        /* INTRO FAMILIES (Jiannis: same intro every track is tiring):
         * eight audibly different openings -- density, entry point,
         * rhythm and contour all change, not just a few notes.
         * 0 sparse root call, 1 stairs up, 2 stairs down from high,
         * 3 tremolo groups, 4 syncopated offbeats (no step 0 melody),
         * 5 octave call, 6 characteristic-note walk, 7 late push
         * (silent start, dense arrival). Degrees snap into the dromos;
         * one note may come from the theme head so it stays this song. */
        static const int8_t fam_at[8][7] = {
            {0, 12, 16, -1, -1, -1, -1}, {0, 4, 8, 12, 14, 16, -1},
            {0, 4, 8, 12, 16, -1, -1},  {0, 1, 2, 8, 9, 10, 16},
            {2, 6, 10, 14, 17, -1, -1}, {0, 8, 12, 16, -1, -1, -1},
            {0, 3, 7, 11, 15, -1, -1},  {10, 12, 14, 15, 16, 17, -1}};
        static const int8_t fam_deg[8][7] = {
            {0, 7, 0, 0, 0, 0, 0},   {0, 4, 5, 7, 8, 12, 0},
            {12, 10, 8, 7, 0, 0, 0}, {7, 7, 7, 5, 5, 5, 0},
            {8, 7, 5, 4, 0, 0, 0},   {0, 12, 7, 0, 0, 0, 0},
            {0, 1, 4, 5, 7, 0, 0},   {5, 7, 8, 7, 5, 0, 0}};
        uint32_t d = reb_draw(p, 60);
        int fam = (int)(d & 7u), k;
        int shift = (int)((d >> 3) & 1u) ? 12 : 0;  /* register variant */
        for (i = 0; i < reb_len(p); i++) {
            mel->step[i].note = (uint8_t)base;
            mel->step[i].flags = G_REST;
        }
        for (k = 0; k < 7; k++) {
            int at = fam_at[fam][k];
            if (at < 0 || at >= reb_len(p))
                continue;
            if (at > 8 && at < 12 && fam != 3)
                continue;   /* group 3 harmony stays sparse (HIJKAR) */
            /* Stairs families 1/2 (ChatGPT audit): actually play
             * fam_deg -- ascending 0,4,5,7,8,12 / descending
             * 12,10,8,7,0 -- snapped into the dromos, landing on
             * the root (octave root going up) at the cadence step
             * (16 zeibekiko, 14 hasapiko). The old code ignored
             * fam_deg ((void) cast) and played arbitrary theme
             * notes with a register shift, so the "stairs" neither
             * ascended nor descended. No shift/variant may break
             * the contour (guards below). */
            if (fam == 1 || fam == 2) {
                int deg = fam_deg[fam][k];
                if (at == reb_len(p) - 2)
                    deg = fam == 1 ? 12 : 0;   /* cadence home */
                mel->step[at].note =
                    (uint8_t)snap_scale(base + deg, root, mask);
                mel->step[at].flags =
                    (uint8_t)(G_NOTE | (k == 0 ? BS_ACCENT : 0));
                continue;
            }
            /* theme's own notes, family rhythm: harmony stays the
             * song's. */
            {
                int src = at, j;
                if (bstep_gate(&mel->step[18 + src]) != G_NOTE) {
                    if (at == 8) { mel->step[at].note = (uint8_t)base;
                        mel->step[at].flags = G_NOTE; continue; }
                    src = -1;
                    for (j = (at & ~3); j < (at & ~3) + 4 && j < reb_len(p); j++)
                        if (bstep_gate(&mel->step[18 + j]) == G_NOTE) { src = j; break; }
                }
                if (src >= 0)
                    mel->step[at].note = mel->step[18 + src].note;
                else if (at == 0 || at == 16)
                    mel->step[at].note = (uint8_t)base;
                else
                    continue;   /* rest: rhythm varies with the theme */
            }
            if (shift && k > 0 && mel->step[at].note <= 72 &&
                ((d >> (5 + k)) & 1u))
                mel->step[at].note = (uint8_t)(mel->step[at].note + 12);
            mel->step[at].flags =
                (uint8_t)(G_NOTE | (k == 0 ? BS_ACCENT : 0));
        }
        if ((fam == 1 || fam == 2) &&
            bstep_gate(&mel->step[reb_len(p) - 2]) != G_NOTE) {
            /* hasapiko stairs-down has no fam_at step at 14: the
             * cadence root still lands there */
            mel->step[reb_len(p) - 2].note =
                (uint8_t)(fam == 1 ? base + 12 : base);
            mel->step[reb_len(p) - 2].flags = G_NOTE;
        }
        if (fam != 1 && fam != 2) {   /* stairs contour stays pure */
            /* within-family rhythm variant: echo or drop a middle note */
            uint32_t vd = reb_draw(p, 65);
            if (vd & 1u) {
                int at = 5 + (int)((vd >> 1) % 8u);
                if (at > 8 && at < 12) at = 12;
                if (at < reb_len(p) &&
                    bstep_gate(&mel->step[at]) != G_NOTE &&
                    bstep_gate(&mel->step[at - 1]) == G_NOTE) {
                    mel->step[at].note = mel->step[at - 1].note;
                    mel->step[at].flags = G_NOTE;
                }
            } else if ((vd & 6u) == 2u) {
                int at = 4 + (int)((vd >> 3) % 8u);
                if (at < reb_len(p) - 2)
                    mel->step[at].flags = G_REST;
            }
            if ((vd >> 6) & 1u) {   /* extra theme note, family intact */
                static const uint8_t extra_at[6] = {3, 5, 7, 13, 15, 17};
                int at = extra_at[(vd >> 7) % 6u];
                if (at < reb_len(p) &&
                    bstep_gate(&mel->step[18 + at]) == G_NOTE) {
                    mel->step[at].note = mel->step[18 + at].note;
                    mel->step[at].flags = G_NOTE;
                }
            }
        }
        if (bstep_gate(&mel->step[0]) != G_NOTE && fam != 4 && fam != 7) {
            mel->step[0].note = (uint8_t)base;
            mel->step[0].flags = G_NOTE | BS_ACCENT;
        }
    } else {                                   /* ENDING: home, a new way */
        /* DRAFT TURNS: no fixed ending any more. The opening fragment
         * (theme head / theme tail / answer head / sparse root), its
         * length, the middle call's place, degree and echo, the
         * cadence contour AND its rhythm (rests inside it), and the
         * final step are all drawn separately per song. Step 16
         * always lands home on the root, accented. */
        static const int8_t cad_tab[8][6] = {
            {12, 10, 8, 7, 0, 0},  {12, -1, 8, 7, 0, -1},
            {10, 8, 5, 4, 0, 12},  {8, 7, -1, 5, 0, 0},
            {12, 10, 7, 8, 0, -1}, {5, 4, 7, 8, 0, 7},
            {10, -1, 10, 7, 0, 0}, {7, 8, 10, 8, 0, -1}};
        /* DRAFT: cadences in each dromos' own voice (approach note
         * before home differs: HIJ 4/1, OUSAK 3/1, RAST 4/2,
         * SABAH 4/3, HIJKAR 11/1) */
        static const int8_t cad_drom[5][4][6] = {
            {{12,10,8,4,0,-1},{8,7,5,1,0,0},{12,8,5,4,0,7},{10,8,7,1,0,-1}},
            {{12,10,8,3,0,-1},{7,8,5,3,0,0},{10,8,7,1,0,7},{8,5,3,1,0,-1}},
            {{12,10,9,4,0,-1},{9,7,5,2,0,0},{12,9,7,4,0,7},{10,9,5,2,0,-1}},
            {{12,10,8,4,0,-1},{8,7,4,3,0,0},{10,8,7,4,0,7},{7,4,3,2,0,-1}},
            {{12,11,8,4,0,-1},{8,7,5,1,0,0},{12,10,8,11,0,7},{11,-1,8,4,0,-1}}};
        static const uint8_t call_at[4] = {6, 8, 9, 10};
        static const int8_t call_deg[4] = {7, 8, 5, 10};
        uint32_t d = reb_draw(p, 43);
        int mscale = tb_to_melodic_scale(mel->gen.scale);
        const int8_t *cad = (mscale >= 6 && mscale <= 10)
            ? cad_drom[mscale - 6][d & 3u] : cad_tab[d & 7u];
        int frag = (int)((d >> 3) & 3u);
        int frag_len = 2 + (int)((d >> 5) % 3u);
        int call = call_at[(d >> 7) & 3u];
        int echo = (int)((d >> 9) % 3u);       /* 0 none, 1 +1, 2 +2 */
        for (i = 0; i < reb_len(p); i++) {
            mel->step[i].note = (uint8_t)base;
            mel->step[i].flags = G_REST;
        }
        if (frag == 3) {                        /* sparse: root, then colour */
            mel->step[0].note = (uint8_t)base;
            mel->step[0].flags = G_NOTE | BS_ACCENT;
            mel->step[3].note =
                (uint8_t)snap_scale(base + call_deg[(d >> 11) & 3u], root, mask);
            mel->step[3].flags = G_NOTE;
        } else {
            int from = frag == 0 ? 18 : frag == 1 ? 30 : 36;
            for (i = 0; i < frag_len; i++)
                mel->step[i] = mel->step[from + i];
            if (bstep_gate(&mel->step[0]) != G_NOTE) {
                mel->step[0].note = (uint8_t)base;
                mel->step[0].flags = G_NOTE | BS_ACCENT;
            }
        }
        mel->step[call].note = (uint8_t)snap_scale(
            base + call_deg[(d >> 13) & 3u] + ((d >> 15) & 1u ? 12 : 0),
            root, mask);
        mel->step[call].flags = G_NOTE;
        if (echo && call + echo < 12) {
            mel->step[call + echo].note = mel->step[call].note;
            mel->step[call + echo].flags = G_NOTE;
        }
        if ((d >> 16) & 1u) {                   /* a breath before the cadence */
            int at = reb_len(p) - 7;
            mel->step[at].note =
                (uint8_t)snap_scale(base + 7, root, mask);
            mel->step[at].flags = G_NOTE;
        }
        for (i = 0; i < 6; i++) {               /* cadence ends the phrase */
            int at = reb_len(p) - 6 + i;
            if (cad[i] < 0)
                continue;                       /* rest inside the turn */
            mel->step[at].note =
                (uint8_t)snap_scale(base + cad[i], root, mask);
            mel->step[at].flags =
                (uint8_t)(G_NOTE | (i == 4 ? BS_ACCENT : 0));
        }
        mel->step[reb_len(p) - 2].note = (uint8_t)base;  /* home, accented */
        mel->step[reb_len(p) - 2].flags = G_NOTE | BS_ACCENT;
        /* ENDING FAMILIES (Jiannis): eight different ways home --
         * 0 classic cadence, 1 early home + echoes, 2 ascending,
         * 3 tremolo home, 4 sparse single landing, 5 long descent,
         * 6 call-response, 7 double home (octave). Step 16 (len-2)
         * always lands on the root; everything before it differs. */
        {
            static const int8_t ef_at[8][7] = {
                {0, 6, 12, 13, 14, 15, 16}, {0, 4, 8, 12, 16, -1, -1},
                {0, 4, 8, 12, 14, 15, 16}, {0, 8, 12, 13, 14, 16, -1},
                {4, 16, -1, -1, -1, -1, -1}, {0, 3, 6, 9, 12, 14, 16},
                {0, 2, 6, 8, 12, 16, -1},  {0, 6, 12, 14, 16, -1, -1}};
            static const int8_t ef_deg[8][7] = {
                {0, 7, 8, 7, 5, 4, 0},  {7, 0, 5, 0, 12, 0, 0},
                {0, 4, 5, 7, 8, 11, 0}, {0, 7, 0, 0, 0, 0, 0},
                {10, 0, 0, 0, 0, 0, 0}, {12, 10, 8, 7, 5, 4, 0},
                {7, 7, 5, 5, 4, 0, 0},  {0, 8, 0, 7, 12, 0, 0}};
            uint32_t ed = reb_draw(p, 63);
            int fam = (int)(ed & 7u), k;
            for (i = 0; i < reb_len(p); i++) {
                mel->step[i].note = (uint8_t)base;
                mel->step[i].flags = G_REST;
            }
            for (k = 0; k < 7; k++) {
                int at = ef_at[fam][k];
                if (at < 0)
                    continue;
                if (at >= reb_len(p))
                    at = reb_len(p) - 2;
                if ((fam == 0 || fam == 2 || fam == 5 || fam == 6) &&
                    at < reb_len(p) &&
                    bstep_gate(&mel->step[36 + at]) == G_NOTE)
                    mel->step[at].note = mel->step[36 + at].note;
                else
                    mel->step[at].note = (uint8_t)snap_scale(
                        base + ef_deg[fam][k], root, mask);
                mel->step[at].flags = (uint8_t)(G_NOTE |
                    (at == reb_len(p) - 2 ? BS_ACCENT : 0));
            }
            mel->step[reb_len(p) - 2].note =
                (uint8_t)(fam == 7 || fam == 1 ? base + 12 : base);
            mel->step[reb_len(p) - 2].flags = G_NOTE | BS_ACCENT;
            {   /* within-family variant: echo / drop / final echo */
                uint32_t vd = reb_draw(p, 66);
                if ((vd & 3u) == 0 && reb_len(p) == 18) {
                    mel->step[17].note = (uint8_t)base;
                    mel->step[17].flags = G_NOTE;
                } else if ((vd & 3u) == 1) {
                    int at = 5 + (int)((vd >> 2) % 7u);
                    if (bstep_gate(&mel->step[at]) != G_NOTE &&
                        bstep_gate(&mel->step[at - 1]) == G_NOTE) {
                        mel->step[at].note = mel->step[at - 1].note;
                        mel->step[at].flags = G_NOTE;
                    }
                } else if ((vd & 3u) == 2) {
                    int at = 3 + (int)((vd >> 2) % 9u);
                    if (at != reb_len(p) - 2)
                        mel->step[at].flags = G_REST;
                }
            }
        }
    }
    /* drums: zeibekiko 9/8 or hasapiko 2/4, thinned/filled per section */
    if (pattern_is_hasapiko(p))
        pattern_generate_hasapiko_drums(dr, r);
    else {
        pattern_generate_zeibekiko_drums(dr, r);
        /* DRAFT8 world personality (THEME/ANSWER): same 9/8 heads,
         * different accompaniment -- PIRAEUS firm rim/baglamas push,
         * SMYRNA breathes (hat holes, light rim), DUB sparse/deep. */
        if (section == SEC_THEME || section == SEC_ANSWER) {
            int w = reb_world(p);
            uint32_t d = reb_draw(p, 47);
            if (w == 0) {
                sm_set(dr->hit[D8_RS], 11);
                if (d & 1u) sm_set(dr->hit[D8_CB], 15);
                dr->hit[D8_OH][0] &= ~(1u << 6);
            } else if (w == 1) {
                for (i = 1; i < 18; i += 4)
                    dr->hit[D8_CH][0] &= ~(1u << i);
                sm_set(dr->hit[D8_RS], 7);
                sm_set(dr->hit[D8_CB], 6);
                dr->hit[D8_CP][0] &= ~(1u << 12);
            } else if (w == 2) {
                for (i = 1; i < 18; i += 2)
                    dr->hit[D8_CH][0] &= ~(1u << i);
                dr->hit[D8_CP][0] = 0;
                dr->hit[D8_SD][0] &= ~(1u << 4);
                dr->hit[D8_BD][0] &= ~(1u << 8);
                dr->hit[D8_OH][0] &= ~((1u << 2) | (1u << 6) | (1u << 10));
                if (d & 1u) sm_set(dr->hit[D8_LT], 11);
            }
        }
    }
    if (section == SEC_INTRO) {
        /* Intro drums follow the intro family: kick/hat density and
         * entry change with the melody family, not one fixed groove. */
        int row, fam = (int)(((mel->gen.seed * 2654435761u) >> 5) & 7u); /* drums follow groove seed: 808 lock holds */
        static const uint8_t kick_at[8][4] = {
            {0, 12, 255, 255}, {0, 8, 12, 16}, {0, 12, 16, 255},
            {0, 8, 16, 255},   {2, 10, 14, 255}, {0, 12, 255, 255},
            {0, 7, 11, 16},    {10, 12, 14, 16}};
        for (row = 0; row < NDRUM; row++)
            drum_clear_row(dr, row, 0, reb_len(p));
        for (i = 0; i < 4; i++)
            if (kick_at[fam][i] < reb_len(p))
                sm_set(dr->hit[D8_BD], kick_at[fam][i]);
        if (fam == 3 || fam == 7) {          /* dense hats */
            for (i = 0; i < reb_len(p); i++)
                sm_set(dr->hit[D8_CH], i);
        } else if (fam == 0 || fam == 4) {   /* sparse hats */
            for (i = 0; i < reb_len(p); i += 4)
                sm_set(dr->hit[D8_CH], i);
        } else {
            for (i = (fam == 6 ? 1 : 0); i < reb_len(p); i += 2)
                sm_set(dr->hit[D8_CH], i);
        }
        sm_set(dr->hit[D8_BD], reb_len(p) - 2);   /* push home always */
        sm_set(dr->hit[D8_RS], fam == 4 ? 6 : fam == 7 ? 10 : 0);
        if (fam == 1 || fam == 6)
            sm_set(dr->hit[D8_CB], fam == 1 ? 8 : 11);
        if (fam == 2 || fam == 5)
            sm_set(dr->hit[D8_OH], 14);
        if (fam == 3)
            sm_set(dr->hit[D8_SD], 8);
    } else if (section == SEC_ENDING) {
        /* DRAFT TURNS: the break's drums turn too -- extra kick,
         * snare/rim landing, hat parity and open-hat place per song */
        static const uint8_t kick_at[4] = {12, 8, 12, 14};
        static const uint8_t oh_at[4] = {17, 15, 17, 11};
        uint32_t d = reb_draw(p, 44);
        int row;
        for (row = 0; row < NDRUM; row++)
            drum_clear_row(dr, row, 0, reb_len(p));
        sm_set(dr->hit[D8_BD], 0);
        sm_set(dr->hit[D8_BD], kick_at[d & 3u]);
        if ((d & 4u) && reb_len(p) == 18)
            sm_set(dr->hit[D8_BD], 16);
        if (d & 8u)
            sm_set(dr->hit[D8_RS], 14);
        sm_set(dr->hit[D8_SD], reb_len(p) == 16 ? 14 : (d & 16u) ? 15 : 16);
        if ((d & 96u) != 96u) {
            int oh = oh_at[(d >> 7) & 3u];
            sm_set(dr->hit[D8_OH], oh >= reb_len(p) ? 15 : oh);
        }
        {   /* ending family sets hat density: sparse/tremolo/dense */
            int efam = (int)(reb_draw(p, 63) & 7u);
            if (efam == 4) {
                sm_set(dr->hit[D8_CH], 0);
                sm_set(dr->hit[D8_CH], reb_len(p) - 2);
            } else if (efam == 3 || efam == 5) {
                for (i = 0; i < reb_len(p); i++)
                    sm_set(dr->hit[D8_CH], i);
            } else {
                for (i = (int)((d >> 9) & 1u); i < reb_len(p);
                     i += (d & 1024u) ? 3 : 2)
                    sm_set(dr->hit[D8_CH], i);
            }
            if (efam == 1)
                sm_set(dr->hit[D8_BD], 8);
            if (efam == 6) {
                sm_set(dr->hit[D8_CP], 2);
                sm_set(dr->hit[D8_CP], 8);
            }
        }
        if (d & 2048u)
            sm_set(dr->hit[D8_CB], 9);
    }
    if (fill) {   /* DRAFT8: four fill families, world-tinted */
        int last = reb_len(p) - 1;
        switch ((reb_draw(p, 48) + (uint32_t)reb_world(p)) & 3u) {
        case 0:
            sm_set(dr->hit[D8_SD], last - 3); sm_set(dr->hit[D8_SD], last - 2);
            sm_set(dr->hit[D8_LT], last - 3); sm_set(dr->hit[D8_MT], last - 2);
            sm_set(dr->hit[D8_HT], last - 1); break;
        case 1:
            sm_set(dr->hit[D8_RS], last - 4); sm_set(dr->hit[D8_LT], last - 3);
            sm_set(dr->hit[D8_MT], last - 2); sm_set(dr->hit[D8_SD], last - 1); break;
        case 2:
            sm_set(dr->hit[D8_SD], last - 5); sm_set(dr->hit[D8_SD], last - 3);
            sm_set(dr->hit[D8_CB], last - 2); sm_set(dr->hit[D8_HT], last - 1); break;
        default:
            sm_set(dr->hit[D8_CB], last - 4); sm_set(dr->hit[D8_RS], last - 2);
            sm_set(dr->hit[D8_LT], last - 1); break;
        }
        sm_set(dr->hit[D8_BD], last);
    }
    if (pattern_is_reb_remix(p)) {
        /* REMIX recipe drums (ChatGPT): the kick floor never leaves
         * -- INTRO/ENDING/world thinning included -- cowbell out,
         * toumbeleki DUM (LT) / TEK (HT) on the existing tom
         * voices, MT silent. Exact rows, so no latin colour and
         * no random extra kicks blur the floor. Fill snare/rim
         * gestures above stay; only BD/CB/LT/MT/HT are re-seated.
         * DARBUKA tracks (rsv[1] bit 4, new tracks only) re-seat
         * the same rows with the membrane figure instead: kick
         * CONTINUOUS every 4 steps over the 72-step cycle in
         * every section (no gap, no fill kick), rim/cowbell out,
         * DUM (LT row) / TEK (HT row) full in THEME/ANSWER, a
         * discreet subset in INTRO, sparse and stopping before
         * the close in ENDING. Hats/snare/clap derive exactly as
         * remix-slow; the fill's snare gesture stays, its rim/tom
         * gestures are cleared with the rows. Old saved patterns
         * (bit clear) take the remix branch below, unchanged. */
        static const uint8_t dum_z[3] = {0, 8, 16};
        static const uint8_t dum_h[2] = {0, 8};
        static const uint8_t tek[4] = {2, 6, 10, 14};
        int len = reb_len(p), k;
        drum_clear_row(dr, D8_BD, 0, len);
        drum_clear_row(dr, D8_CB, 0, len);
        drum_clear_row(dr, D8_LT, 0, len);
        drum_clear_row(dr, D8_MT, 0, len);
        drum_clear_row(dr, D8_HT, 0, len);
        if (pattern_is_reb_darbuka(p)) {
            /* full figure (0-indexed steps, ChatGPT) */
            static const uint8_t dz[3] = {2, 8, 14};
            static const uint8_t tz[4] = {4, 6, 12, 16};
            static const uint8_t dh[2] = {2, 8};
            static const uint8_t th[4] = {3, 6, 11, 14};
            const uint8_t *dum = len == 18 ? dz : dh;
            const uint8_t *tekd = len == 18 ? tz : th;
            int nd = len == 18 ? 3 : 2, nt = 4;
            drum_clear_row(dr, D8_RS, 0, len);  /* no rim/latin */
            /* CONTINUOUS four-on-the-floor (Jiannis 2026-12-22,
             * from his recording: the 0,4,8,12-only kick left a
             * 6-step gap 12->next 0 in the 18-step zeibekiko bar
             * -- "diakoptis se ena simio, thelo sinexomeno").
             * The kick is one hit every 4 steps CONTINUOUSLY over
             * the 72-step cycle, it does not follow the Greek
             * bar: even phases 0,4,8,12,16, odd phases 2,6,10,14
             * (next hit at 0 of the following bar, again 4 steps).
             * 72 % 4 == 0 and every AUTO section lasts an even
             * number of bars, so the pulse never jumps at the
             * loop or section line; a hand-called section keeps
             * the next phase instead of resetting (sequencer.c).
             * Hasapiko (16) is 0,4,8,12 in every phase. Accents
             * sit exactly on the kick, equal weight every hit. */
            {
                int ph = pattern_loop_phase(p);
                for (k = 0; k < len; k++) {
                    int g = ph * len + k;
                    dr->accent[k >> 5] &= ~(1u << (k & 31));
                    if (g % 4 == 0) {
                        sm_set(dr->hit[D8_BD], k);
                        sm_set(dr->accent, k);
                    }
                }
                if (pattern_is_reb_techno2(p)) {
                    /* TECHNO2 (Jiannis: techno track with bouzouki,
                     * emphasise the techno rhythm; 2026-12-23: NOT
                     * claps in every song/stage, NOT the same intro
                     * every time). The bouzouki keeps the Greek
                     * character; everything behind it is techno, but
                     * the techno drums change per track: eight
                     * backbeat families (reb_techno2_drum_families),
                     * clap only in some tracks/sections, intro opens
                     * five different ways. Continuous kick grid,
                     * straight, no Latin. gf keeps the hat groove:
                     * 0 classic, 1 driving (accented offbeats),
                     * 2 build breathes, 3 sparse build hats. */
                    int gf = (int)(((p->bass[2].gen.seed * 2654435761u) >> 24) & 3u); /* seed-drawn: a locked 808 groove keeps its family */
                    int bf, ifam;
                    reb_techno2_drum_families(p, &bf, &ifam);
                    drum_clear_row(dr, D8_SD, 0, len);
                    drum_clear_row(dr, D8_CP, 0, len);
                    drum_clear_row(dr, D8_OH, 0, len);
                    for (k = 0; k < len; k++) {
                        int g = ph * len + k;
                        int bb = g % 8 == 4;   /* beats 2 and 4 */
                        /* open hat: intro shape follows ifam, build/
                         * drop full except minimal (drop only) */
                        /* MINIMAL TECHNO drums: kick floor stays,
                         * open hat rare, backbeat half in drop
                         * only, no clap, no ghosts. */
                        if ((section == SEC_ANSWER && g % 8 == 6) ||
                            (section == SEC_THEME && g % 16 == 14))
                            sm_set(dr->hit[D8_OH], k);
                        if (section == SEC_ANSWER && g % 16 == 4)
                            sm_set(dr->hit[D8_SD], k);
                        (void)bb; (void)bf; (void)ifam; (void)gf;
                    }
                } else if (section == SEC_THEME || section == SEC_ANSWER) {
                    /* Techno layer on the SAME continuous grid, so
                     * nothing pulls the ear back to the Greek bar
                     * head: snare/clap backbeat on beats 2 and 4
                     * of the floor, open hat on every offbeat.
                     * Bouzouki + darbuka stay Greek 9/8 above it.
                     * INTRO/ENDING keep their thinned hats/snare. */
                    drum_clear_row(dr, D8_SD, 0, len);
                    drum_clear_row(dr, D8_CP, 0, len);
                    drum_clear_row(dr, D8_OH, 0, len);
                    for (k = 0; k < len; k++) {
                        int g = ph * len + k;
                        if (g % 8 == 4) {
                            sm_set(dr->hit[D8_SD], k);
                            sm_set(dr->hit[D8_CP], k);
                        }
                        if (g % 4 == 2)
                            sm_set(dr->hit[D8_OH], k);
                    }
                }
            }
            if (section == SEC_INTRO) {         /* discreet subset */
                sm_set(dr->hit[D8_LT], dum[1]);         /* DUM 8 */
                sm_set(dr->hit[D8_HT], tekd[1]);        /* TEK 6 */
            } else if (section == SEC_ENDING) { /* sparse, stops
                                                 * before the close */
                sm_set(dr->hit[D8_LT], dum[0]);         /* DUM 2 */
                sm_set(dr->hit[D8_HT], tekd[0]);        /* TEK 4/3 */
                if (len == 18)
                    sm_set(dr->hit[D8_HT], tekd[1]);    /* TEK 6 */
            } else if (pattern_is_reb_techno2(p)) {
                /* MINIMAL: one discreet DUM, Greek pulse only */
                sm_set(dr->hit[D8_LT], dum[1]);
            } else {                            /* BUILD/DROP full */
                for (k = 0; k < nd; k++) sm_set(dr->hit[D8_LT], dum[k]);
                for (k = 0; k < nt; k++) sm_set(dr->hit[D8_HT], tekd[k]);
            }
            if (pattern_is_reb_techno2(p)) {
                /* TECHNO2 hats/fill: the rhythm the ear follows is
                 * techno -- closed hats on the grid (8ths intro/
                 * ending, 16ths build/drop), open hats already on
                 * the offbeats above, snare/clap backbeat, a techno
                 * snare fill. No rim/cowbell/tom-run Latin gestures:
                 * those rows stay cleared (LT/HT are the darbuka). */
                int ph = pattern_loop_phase(p);
                drum_clear_row(dr, D8_CH, 0, len);
                drum_clear_row(dr, D8_CY, 0, len);
                drum_clear_row(dr, D8_MT, 0, len);
                {
                    int gf = (int)(((p->bass[2].gen.seed * 2654435761u) >> 24) & 3u); /* seed-drawn: a locked 808 groove keeps its family */
                    int bf, ifam;
                    reb_techno2_drum_families(p, &bf, &ifam);
                    for (k = 0; k < len; k++) {
                        int gp = ph * len + k;
                        int full = section == SEC_ANSWER ||
                            (section == SEC_THEME && gf != 3 &&
                             bf != 3);
                        /* ghost bits from the theme hash: the raw
                         * seed low bits are structured and made
                         * every intro alike */
                        uint32_t hh = reb_draw(p, gp < 32 ? 90u : 91u);
                        int ghost = (int)((hh >> (gp & 31)) & 1u);
                        /* build/drop: seed-drawn ghost gaps on odd
                         * 16ths (ChatGPT audit); hat-led drop full
                         * 16ths, minimal build plain 8ths */
                        if (section == SEC_THEME ||
                            section == SEC_ANSWER) {
                            /* MINIMAL: 8th hats, one ghost */
                            if (gp % 2 == 0 ||
                                (section == SEC_ANSWER &&
                                 gp % 8 == 7 && ghost))
                                sm_set(dr->hit[D8_CH], k);
                            (void)full;
                        } else if (section == SEC_INTRO) {
                            /* five intro openings (Jiannis: not the
                             * same intro every time): 0 8ths+ghosts,
                             * 1 offbeat hats only, 2 ghost 16ths,
                             * 3 hat on the kick only, 4 dry 8ths */
                            int on = (gp % 4 == 2); /* MINIMAL intro */
                            if (k == (int)((p->bass[2].gen.seed * 2654435761u >> 9) %
                                           (uint32_t)len))
                                sm_set(dr->hit[D8_RS], k);
                            (void)ifam; (void)ghost;
                            if (on)
                                sm_set(dr->hit[D8_CH], k);
                        } else if (gp % 4 == 0) {   /* MINIMAL ending */
                            sm_set(dr->hit[D8_CH], k);
                        }
                        if (gf == 2 && section == SEC_THEME &&
                            gp % 8 == 3)
                            dr->hit[D8_CH][k >> 5] &=
                                ~(1u << (k & 31));  /* build breathes */
                    }
                }
                /* MINIMAL: no crash */
                if (fill) {
                    /* varied club fills, not the same dry snare roll
                     * (Jiannis 2026-12-23): six families by seed +
                     * section, section names unchanged */
                    int ff = 4; /* MINIMAL fill: breath, no roll */
                    (void)reb_draw;
                    if (ff == 0) {          /* snare roll */
                        for (k = len - 4; k < len; k++) sm_set(dr->hit[D8_SD], k);
                        sm_set(dr->hit[D8_OH], len - 1);
                    } else if (ff == 1) {   /* clap build */
                        for (k = len - 6; k < len; k += 2) sm_set(dr->hit[D8_CP], k);
                        sm_set(dr->hit[D8_CP], len - 1);
                        sm_set(dr->hit[D8_CY], len - 1);
                    } else if (ff == 2) {   /* hat burst + open lift */
                        for (k = len - 8; k < len; k++) sm_set(dr->hit[D8_CH], k);
                        sm_set(dr->hit[D8_OH], len - 2);
                        sm_set(dr->hit[D8_OH], len - 1);
                    } else if (ff == 3) {   /* kick gallop push */
                        sm_set(dr->hit[D8_BD], len - 3);
                        sm_set(dr->hit[D8_BD], len - 1);
                        sm_set(dr->hit[D8_SD], len - 2);
                    } else if (ff == 4) {   /* gap then crash: drop breathes */
                        drum_clear_row(dr, D8_CH, len - 2, 2);
                        drum_clear_row(dr, D8_SD, len - 2, 2);
                        drum_clear_row(dr, D8_CP, len - 2, 2);
                        sm_set(dr->hit[D8_SD], len - 4);
                    } else {                /* snare+clap staircase */
                        sm_set(dr->hit[D8_SD], len - 6);
                        sm_set(dr->hit[D8_SD], len - 4);
                        sm_set(dr->hit[D8_CP], len - 3);
                        sm_set(dr->hit[D8_CP], len - 2);
                        sm_set(dr->hit[D8_SD], len - 1);
                        sm_set(dr->hit[D8_OH], len - 1);
                    }
                }
            }
        } else {
            for (k = 0; k < len; k += 4)
                sm_set(dr->hit[D8_BD], k);      /* 0,4,8,12(,16) */
            if (len == 18) {
                for (k = 0; k < 3; k++) sm_set(dr->hit[D8_LT], dum_z[k]);
            } else {
                for (k = 0; k < 2; k++) sm_set(dr->hit[D8_LT], dum_h[k]);
            }
            for (k = 0; k < 4; k++) sm_set(dr->hit[D8_HT], tek[k]);
            if (fill)
                sm_set(dr->hit[D8_BD], len - 1); /* fill push home stays */
        }
    }
    if (pattern_is_reb_deck10(p))
        pure_tech_deck(p, section, fill); /* Deck A: pure TECHNO engine */
    else {
        if (pattern_is_reb_two_deck(p))
            tech_deck_drums(p, section, fill);  /* whole drum window: techno */
        /* bass: two-deck techno line, or the live harmony follower */
        {
            uint32_t br = r;
            rebetiko_bass_line(p, &br, 1);
            if (pattern_is_reb_two_deck(p) && section != SEC_ANSWER) {
                int ph = pattern_loop_phase(p), len = reb_len(p), bi;
                for (bi = 0; bi < len; bi++) {
                    int m = (ph * len + bi) & 15;
                    int keep = section == SEC_INTRO ? (m == 2 || m == 6 || m == 10 || m == 14)
                             : section == SEC_THEME ? (!(m & 1) || m == 15)
                             : (m == 0 || m == 2 || m == 10);
                    if (!keep) p->bass[1].step[bi].flags = G_REST;
                }
                if (section == SEC_ENDING) {
                    p->bass[1].step[len - 2].note = (uint8_t)(36 + tech_root(p));
                    p->bass[1].step[len - 2].flags = G_NOTE | BS_ACCENT;
                }
            }
            rebetiko_techno_layers(p, section);   /* 303 + Synth 3 over the song */
            if (pattern_is_reb_techno2(p)) {
                /* AUDIBLE MINIMAL (2026-12-24): the techno bass line
                 * plays whole in intro/theme/ending too -- thinning
                 * it to 3 roots left kick + bouzouki alone. Only the
                 * ending's last step rests, after the landing. */
                if (section == SEC_ENDING)
                    p->bass[1].step[reb_len(p) - 1].flags = G_REST;
            } else if (section == SEC_INTRO || section == SEC_ENDING) {
                /* sparse root; DRAFT TURNS: the middle step is drawn
                 * (4/8/12, or none in the ending) instead of always 8 */
                static const uint8_t mid_at[4] = {8, 4, 12, 8};
                uint32_t d = reb_draw(p, section == SEC_INTRO ? 45 : 46);
                int mid = mid_at[d & 3u];
                if (section == SEC_ENDING && (d & 4u))
                    mid = -1;
                for (i = 0; i < reb_len(p); i++) {
                    int keep = i == 0 || i == mid || i == reb_len(p) - 2;
                    /* intro sparse like intro: bass root only, no
                     * offbeat techno bass yet (Jiannis 2026-12-23) */
                    if (!keep)
                        p->bass[1].step[i].flags = G_REST;
                    else
                        /* root only: fifth/octave moves on global step
                         * became whole-loop pedal (annoying WAV) */
                        p->bass[1].step[i].note = (uint8_t)(36 + root);
                }
                if (section == SEC_ENDING)
                    p->bass[1].step[reb_len(p) - 2].note = (uint8_t)(36 + root);
            } else if (section == SEC_THEME) {
                /* THEME (build): 8th bass + the push; the rolling 16ths
                 * are the ANSWER's (drop) drive, prepared not constant */
                for (i = 1; i < reb_len(p); i += 2)
                    if (i != reb_len(p) - 1)
                        p->bass[1].step[i].flags = G_REST;
            }
        }
    }
    if (pattern_is_reb_central_sparse(p) &&
        (section == SEC_THEME || section == SEC_ANSWER)) {
        /* CENTRAL sparse, LAST: contained bouzouki only in the
         * central build/drop windows. Drums, bass and the 303/Synth 3
         * layers above already derived exactly as remix-slow from
         * the full window, so nothing but the bouzouki window
         * changes. INTRO/ENDING stay FULL original, note-for-note.
         * ANSWER also gets the contained cadence breath. User
         * section edits still land over this (apply_raw). */
        reb_sparse_thin_window(mel, reb_len(p),
                               reb_sparse_hash(mel->gen.seed));
        if (section == SEC_ANSWER) {
            int len = reb_len(p);
            if (len == 16) {
                mel->step[12].flags = G_REST;
                mel->step[13].flags = G_REST;
            } else {
                if (bstep_gate(&mel->step[12]) != G_NOTE &&
                    bstep_gate(&mel->step[14]) == G_NOTE)
                    mel->step[12] = mel->step[14];
                mel->step[13].flags = G_REST;
                mel->step[14].flags = G_REST;
                mel->step[15].flags = G_REST;
                mel->step[17].flags = G_REST;
            }
            reb_sparse_ties(mel->step, len);
        }
    }
    if ((pattern_is_reb_darbuka(p) || pattern_is_reb_two_deck(p)) &&
        (section == SEC_INTRO || section == SEC_ENDING)) {
        /* Jiannis correction: intro/ending are the ORIGINAL FULL
         * bouzouki window, note-for-note from the stored theme
         * (intro) / answer (ending). The old intro/ending families
         * played only 3-7 notes, sparser than the thinned centre,
         * so it sounded reversed. Only the centre thins. */
        int from = section == SEC_INTRO ? 18 : 36;
        for (i = 0; i < reb_len(p); i++)
            mel->step[i] = mel->step[from + i];
        if (section == SEC_ENDING) {
            mel->step[reb_len(p) - 2].note = (uint8_t)base;
            mel->step[reb_len(p) - 2].flags = G_NOTE | BS_ACCENT;
            mel->step[reb_len(p) - 1].flags = G_REST;
        }
    }
    /* GREEK8: bouzouki fills/empties per section, last, window only */
    if (pattern_is_reb_two_deck(p) && pattern_is_reb_long_greek(p))
        greek8_shape_section(p, section, base, root, mask);
}

static void apply_techno(pattern_t *p, int section, int fill)
{
    /* 0.2.38: the 0.2.26 masks restored -- INTRO is full (stored BD/CH
     * groove, Synth 2 line whole, 303/Synth 3 on the quarters), not
     * the sparse 0.2.37 dub intro. Techno names for the shared section numbers: BUILD is SEC_THEME,
     * DROP is SEC_ANSWER (ui.c SEC_N_TEC). The densities below are
     * written in techno terms -- BUILD rises, DROP is full -- they were
     * inverted (the drop played the build's sparse line and vice versa). */
    const int build = section == SEC_THEME, drop = section == SEC_ANSWER;
    dpart_t *dr = &p->drum[0];
    int row, i;
    dr->len = 16;
    dr->rate = RATE_16;
    for (row = 0; row < NDRUM; row++) {
        drum_clear_row(dr, row, 0, 16);
        for (i = 0; i < 16; i++)
            if (sm_get(dr->hit[row], 16 + i)) {
                int keep = drop ||
                    (section == SEC_INTRO && (row == D8_BD || row == D8_CH)) ||
                    (build &&
                     (row == D8_BD || row == D8_CH || row == D8_OH || row == D8_SD)) ||
                    (section == SEC_ENDING &&
                     (row == D8_CH || row == D8_OH));
                if (keep)
                    sm_set(dr->hit[row], i);
            }
    }
    {   /* DRAFT QUALITY section turns, drawn per track from the
         * 303 lane's seed: build roll / fill / masks below are not
         * the identical gesture every song */
        unsigned hv = (unsigned)(p->bass[0].gen.seed >> 8);
        if (build) {
            int from = 10 + (int)(hv % 3u) + (int)((hv >> 2) & 1u);
            if (from > 13) from = 13;
            for (i = from; i < 16; i++)
                sm_set(dr->hit[D8_SD], i);
            sm_set(dr->hit[D8_OH], (hv & 4u) ? 14 : 15);
            if (hv & 8u)
                sm_set(dr->hit[D8_BD], 14);
        }
        if (fill) {
            switch ((hv >> 4) % 5u) {
            case 0:
                for (i = 12; i < 16; i++)
                    sm_set(dr->hit[D8_SD], i);
                sm_set(dr->hit[D8_LT], 14);
                sm_set(dr->hit[D8_HT], 15);
                sm_set(dr->hit[D8_OH], 15);
                break;
            case 1:
                sm_set(dr->hit[D8_HT], 12);
                sm_set(dr->hit[D8_MT], 13);
                sm_set(dr->hit[D8_LT], 14);
                sm_set(dr->hit[D8_SD], 15);
                sm_set(dr->hit[D8_OH], 15);
                break;
            case 3:
                sm_set(dr->hit[D8_CP], 12); sm_set(dr->hit[D8_SD], 13);
                sm_set(dr->hit[D8_CP], 14); sm_set(dr->hit[D8_OH], 15); break;
            default:
                sm_set(dr->hit[D8_BD], 14);
                sm_set(dr->hit[D8_BD], 15);
                sm_set(dr->hit[D8_CP], 15);
                sm_set(dr->hit[D8_OH], 14);
                break;
            }
        }
    }
    /* Synth 2 section density (0.2.42): figure-aware. INTRO/DROP play
     * the whole drawn figure, BUILD keeps every other hit of it and
     * BREAK only each bar's last hit -- the old mask kept step 2
     * (BUILD) / step 10 (BREAK) whatever the figure was, which put
     * the same beep back in those sections. */
    {
        int s2keep[32];
        int bar, seen, last;
        for (i = 0; i < 32; i++)
            s2keep[i] = section == SEC_INTRO || drop;
        if (build) {
            for (bar = 0; bar < 2; bar++) {
                seen = 0;
                for (i = 0; i < 16; i++)
                    if (bstep_gate(&p->bass[2].step[32 + bar * 16 + i]) == G_NOTE) {
                        if (!((seen + (int)((p->bass[0].gen.seed >> 12) & 1u)) & 1))
                            s2keep[bar * 16 + i] = 1;
                        seen++;
                    }
            }
        } else if (section == SEC_ENDING) {
            for (bar = 0; bar < 2; bar++) {
                last = -1;
                for (i = 0; i < 16; i++)
                    if (bstep_gate(&p->bass[2].step[32 + bar * 16 + i]) == G_NOTE &&
                        (last < 0 || ((p->bass[0].gen.seed >> 13) & 1u)))
                        last = bar * 16 + i;  /* break: first or last hit */
                if (last >= 0)
                    s2keep[last] = 1;
            }
        }
        for (i = 0; i < 32; i++)
            p->bass[2].step[i] = p->bass[2].step[32 + i],
            p->bass[2].step[i].flags = s2keep[i] ? p->bass[2].step[i].flags : G_REST;
        /* 0.2.43 loop-1: the lanes play 16 steps, so bar 2's stab hits
         * used to vanish whole. Fold them into bar 1 (section mask
         * respected), so a 1-bar loop still carries the figure. */
        if (pattern_loop_bars(p) == 1)
            for (i = 0; i < 16; i++)
                if (s2keep[16 + i] &&
                    bstep_gate(&p->bass[2].step[i]) != G_NOTE &&
                    bstep_gate(&p->bass[2].step[16 + i]) == G_NOTE)
                    p->bass[2].step[i] = p->bass[2].step[16 + i];
        /* 0.2.43: a silent/sparse figure must not leave DROP empty --
         * the drop is the full section. Floor: two answering stabs a
         * bar (the stored note), only when the figure gave <2 hits. */
        if (drop) {
            int bar, hits = 0;
            for (i = 0; i < 32; i++)
                if (bstep_gate(&p->bass[2].step[i]) == G_NOTE)
                    hits++;
            if (hits < 2)
                for (bar = 0; bar < 2; bar++) {
                    int note = 48 + (p->bass[2].gen.root % 12);
                    p->bass[2].step[bar * 16 + 6].note = (uint8_t)note;
                    p->bass[2].step[bar * 16 + 6].flags = G_NOTE;
                    p->bass[2].step[bar * 16 + 14].note = (uint8_t)note;
                    p->bass[2].step[bar * 16 + 14].flags = G_NOTE;
                }
        }
    }
    /* 303 (window 32 from storage 32..63), Synth 1 (16 from 16..31):
     * density per section, the lines themselves stored */
    for (i = 0; i < 32; i++) {
        int keep303 = build || drop ? !(i & 1) :
                      section == SEC_INTRO
                          ? (i & 3) == (int)((p->bass[0].gen.seed >> 14) & 1u) * 2
                          : (i & 3) == 2 - (int)((p->bass[0].gen.seed >> 15) & 1u) * 2;
                      /* 0.2.42 intro: 303 on 8ths, was quarters --
                       * measured -39..-45 dB solo, inaudible; the
                       * intro still holds, it is just audible */
        if (drop)
            keep303 = 1;                       /* DROP: the whole acid line */
        p->bass[0].step[i] = p->bass[0].step[32 + i];
        if (!keep303)
            p->bass[0].step[i].flags = G_REST;
    }
    for (i = 0; i < 16; i++) {
        int keep = drop || ((build || section == SEC_INTRO) && !(i & 3));
        /* Synth 1: full in DROP, quarters in BUILD and (0.2.42)
         * INTRO -- the intro had no bass at all and sounded empty;
         * BREAK stays bass-free */
        p->bass[1].step[i] = p->bass[1].step[16 + i];
        if (!keep)
            p->bass[1].step[i].flags = G_REST;
    }
    /* Synth 3 (stored 32..63 like the 303/Synth 2): the techno synth line over
     * the groove -- sparse in INTRO, answering in BUILD, full in DROP,
     * offbeat stabs in BREAK */
    for (i = 0; i < 32; i++) {
        int keep3 = drop || build ? 1 :
                    section == SEC_INTRO
                        ? (((p->bass[0].gen.seed >> 16) & 1u) ? !(i & 15) : !(i & 7))
                        : (i & 15) == 8;
                    /* 0.2.42 intro: both stored pad hits (0 and 8),
                     * was bar-head only -- SYNTH 3 was buried */
        p->bass[3].step[i] = p->bass[3].step[32 + i];
        if (!keep3)
            p->bass[3].step[i].flags = G_REST;
    }
    /* short loop (drawn 1 bar): melodic lanes play 16 steps; 2/4-bar
     * loops play the full 32-step lines (4-bar turns around after two
     * phase-varied passes = 64 steps) */
    p->bass[0].len = (uint8_t)(pattern_loop_bars(p) == 1 ? 16 : 32);
    p->bass[1].len = 16;
    p->bass[2].len = p->bass[0].len;
    p->bass[3].len = p->bass[0].len;
    /* INTRO/BREAK FAMILIES (Jiannis, all genres): eight openings and
     * eight breaks per track -- entry point, density and which lane
     * leads all change. Window only; stored material intact, sounds
     * and cast untouched. Breakbeat shares this section engine, so
     * its intro/break vary the same way (Prodigy lane = bass[2]). */
    if (section == SEC_INTRO || section == SEC_ENDING) {
        uint32_t hv = p->bass[0].gen.seed * 2654435761u;
        int fam = (int)((hv >> (section == SEC_INTRO ? 5 : 11)) & 7u);
        if (section == SEC_INTRO) {
            if (fam == 1) {            /* late entry: drums first */
                for (i = 0; i < 16; i++) {
                    p->bass[0].step[i].flags = G_REST;
                    p->bass[2].step[i].flags = G_REST;
                    p->bass[3].step[i].flags = G_REST;
                }
            } else if (fam == 2) {     /* sparse: quarters only */
                for (i = 0; i < 32; i++) {
                    if (i & 3) p->bass[0].step[i].flags = G_REST;
                    if (i & 7) p->bass[2].step[i].flags = G_REST;
                }
            } else if (fam == 3) {     /* dense from the top */
                for (i = 0; i < 32; i += 2)
                    if (bstep_gate(&p->bass[0].step[32 + i]) == G_NOTE)
                        p->bass[0].step[i] = p->bass[0].step[32 + i];

            } else if (fam == 4) {     /* syncopated 303 */
                for (i = 0; i < 32; i++) {
                    p->bass[0].step[i].flags = G_REST;
                    if ((i & 7) == 2 || (i & 7) == 6)
                        if (bstep_gate(&p->bass[0].step[32 + i]) == G_NOTE)
                            p->bass[0].step[i] = p->bass[0].step[32 + i];
                }
            } else if (fam == 5) {     /* pad-led */
                for (i = 0; i < 32; i++) {
                    if ((i & 3) == 0 &&
                        bstep_gate(&p->bass[3].step[32 + i]) == G_NOTE)
                        p->bass[3].step[i] = p->bass[3].step[32 + i];
                    if (i & 7) p->bass[0].step[i].flags = G_REST;
                }
            } else if (fam == 6) {     /* stab/Prodigy-led, bass offbeat */
                for (i = 0; i < 32; i++)
                    if (i & 3) p->bass[0].step[i].flags = G_REST;
                for (i = 0; i < 16; i++)
                    p->bass[1].step[i].flags =
                        (i & 3) == 2 ? p->bass[1].step[i].flags : G_REST;
            } else if (fam == 7) {     /* build-up inside the intro */
                for (i = 0; i < 8; i++) {
                    p->bass[0].step[i].flags = G_REST;
                    p->bass[2].step[i].flags = G_REST;
                }
                for (i = 16; i < 32; i += 2)
                    if (bstep_gate(&p->bass[0].step[32 + i]) == G_NOTE)
                        p->bass[0].step[i] = p->bass[0].step[32 + i];
            }
            /* fam 0 = classic intro, unchanged */
        } else {                       /* BREAK / ENDING */
            if (fam == 1) {            /* hats + one stab only */
                for (i = 0; i < 32; i++) {
                    p->bass[0].step[i].flags = G_REST;
                    p->bass[3].step[i].flags = G_REST;
                    if (i != 8) p->bass[2].step[i].flags = G_REST;
                }
            } else if (fam == 2) {     /* rim/clap call */
                sm_set(dr->hit[D8_RS], 3); sm_set(dr->hit[D8_RS], 11);
                sm_set(dr->hit[D8_CP], 7); sm_set(dr->hit[D8_CP], 15);
            } else if (fam == 3) {     /* kick+bass return halfway */
                sm_set(dr->hit[D8_BD], 10); sm_set(dr->hit[D8_BD], 12);
                for (i = 8; i < 16; i += 4)
                    if (bstep_gate(&p->bass[1].step[16 + i]) == G_NOTE)
                        p->bass[1].step[i] = p->bass[1].step[16 + i];
            } else if (fam == 4) {     /* tom descent */
                sm_set(dr->hit[D8_HT], 8); sm_set(dr->hit[D8_MT], 10);
                sm_set(dr->hit[D8_LT], 12); sm_set(dr->hit[D8_SD], 14);
            } else if (fam == 5) {     /* sparse landing */
                for (i = 0; i < 16; i++)
                    if (i != 0 && i != 8)
                        dr->hit[D8_CH][0] &= ~(1u << i);
                sm_set(dr->hit[D8_OH], 15);
            } else if (fam == 6) {     /* dense hats + figure */
                for (i = 0; i < 16; i++)
                    sm_set(dr->hit[D8_CH], i);
                for (i = 0; i < 32; i++)
                    if (bstep_gate(&p->bass[2].step[32 + i]) == G_NOTE)
                        p->bass[2].step[i] = p->bass[2].step[32 + i];
            } else if (fam == 7) {     /* early silence, final stab */
                for (i = 8; i < 32; i++) {
                    p->bass[0].step[i].flags = G_REST;
                    p->bass[2].step[i].flags = G_REST;
                    p->bass[3].step[i].flags = G_REST;
                }
                for (i = 8; i < 16; i++)
                    dr->hit[D8_CH][0] &= ~(1u << i);
                if (bstep_gate(&p->bass[2].step[32 + 15]) == G_NOTE)
                    p->bass[2].step[15] = p->bass[2].step[32 + 15];
                sm_set(dr->hit[D8_OH], 15);
            }
        }
    }
}


/* Per-section user edits (0.2.36): the window is re-derived from the
 * stored material at every section change, so an edit made in DROP or
 * BREAK used to vanish when the section changed and came back. Now the
 * edits are captured as a small delta list before leaving a section
 * and re-applied on return -- permanently, per section, both modes,
 * saved in the project with the pattern. The list lives in spare
 * bytes no section derivation touches: Synth 1 steps 33-64 (64 B) and
 * the drum rows'/accent's steps 33-64 bits (48 B). Entry (3 B): lane
 * (0 drums, 1-4 bass lanes, 5 accent), section, step, value (note+
 * flags, or drum row+on). 36 entries; beyond that the oldest other-
 * section edits drop first. Generation/mutate reset the list. */
#define EDIT_BYTES 112
#define EDIT_MAX 36
static uint8_t edit_byte(const pattern_t *p, int i)
{
    if (i < 64) {
        const bstep_t *st = &p->bass[1].step[32 + i / 2];
        return i & 1 ? st->flags : st->note;
    }
    i -= 64;
    if (i < NDRUM * 4)
        return (uint8_t)(p->drum[0].hit[i / 4][1] >> (8 * (i % 4)));
    i -= NDRUM * 4;
    return (uint8_t)(p->drum[0].accent[1] >> (8 * i));
}
static void edit_put(pattern_t *p, int i, uint8_t v)
{
    if (i < 64) {
        bstep_t *st = &p->bass[1].step[32 + i / 2];
        if (i & 1) st->flags = v; else st->note = v;
        return;
    }
    i -= 64;
    if (i < NDRUM * 4) {
        uint32_t *w = &p->drum[0].hit[i / 4][1];
        *w = (*w & ~(0xFFu << (8 * (i % 4)))) | ((uint32_t)v << (8 * (i % 4)));
        return;
    }
    i -= NDRUM * 4;
    p->drum[0].accent[1] = (p->drum[0].accent[1] & ~(0xFFu << (8 * i))) |
                           ((uint32_t)v << (8 * i));
}
static int edit_count(const pattern_t *p)
{
    if (!(p->komp & KOMP_EDITSTORE) || edit_byte(p, 0) != 'E' ||
        edit_byte(p, 1) != 'D')
        return -1;
    return edit_byte(p, 2) > EDIT_MAX ? EDIT_MAX : edit_byte(p, 2);
}
static void edit_init(pattern_t *p)
{
    int i;
    for (i = 0; i < EDIT_BYTES; i++)
        edit_put(p, i, 0);
    edit_put(p, 0, 'E');
    edit_put(p, 1, 'D');
    p->komp |= KOMP_EDITSTORE;
    p->komp &= ~(KOMP_FILLWIN | KOMP_WINOK);
}
/* Long-loop phase variation (0.2.38): bars after the first inside the
 * same section. Deterministic turnaround colour only -- drum colour/
 * fill, accents, an octave colour on a lane -- never a new cast, a
 * new section or a different harmony. Phase 0 is the plain section,
 * exactly as generated. User edits are applied over this (apply_raw),
 * and edit capture diffs against it, so edits survive every phase. */

/* DRAFT3 longer melody: the lead lane walks a 64-step arc over the
 * 4-bar cycle instead of repeating one bar. Phase 0 states the phrase,
 * phase 1 answers it (second half moves in scale), phase 2 opens it
 * (first half moves further, direction drawn per track), phase 3
 * turns it home (descends, tail resolves to the root, turnaround
 * notes in the rests when the section is not sparse). Pure function
 * of the stored material + seed: no new storage, no per-sample cost,
 * user edits still land over it (apply_raw). Each genre's own lead:
 * bouzouki (rebetiko bass[2]), 303 (techno bass[0]), Prodigy riff
 * (breakbeat bass[2], root chugs stay home, chord moves walk).
 * MODULATION is exempt: its phrase repeats exactly by design and the
 * generated filter lane is the movement. */
static void melody_arc(pattern_t *p, int section, int phase)
{
    int techno = (p->komp & KOMP_TECHNO) != 0;
    int style = techno ? pattern_ethnic_style(p) : -1;
    int lane, n, root, lo, hi, i, ndeg = 0, dir;
    uint8_t deg[12];
    uint16_t mask;
    bpart_t *b;
    if (style == TEC_MODULATION)
        return;
    lane = (techno && style != TEC_BREAK && style != TEC_BREAK_SOFT) ? 0 : 2;
    b = &p->bass[lane];
    n = techno ? 32 : reb_len(p);
    root = b->gen.root % 12;
    if (techno && lane == 0) {
        mask = melodic_scales[tb_to_melodic_scale(b->gen.scale)];
        lo = 48; hi = 59;
    } else if (techno) {                /* Prodigy riff: phrygian moves */
        mask = melodic_scales[3];
        lo = 36; hi = 67;
    } else {                            /* bouzouki in its dromos */
        mask = melodic_scales[tb_to_melodic_scale(b->gen.scale)];
        lo = 48; hi = 88;
    }
    for (i = 0; i < 12; i++)
        if (mask & (1u << i))
            deg[ndeg++] = (uint8_t)i;
    if (ndeg < 5)
        return;
    dir = ((b->gen.seed >> 13) & 1u) ? 1 : -1;  /* rise-first or fall-first */
    for (i = 0; i < n; i++) {
        int shift, d, note;
        if (bstep_gate(&b->step[i]) != G_NOTE)
            continue;
        if (techno && lane == 2 && (b->step[i].note % 12) == root &&
            b->step[i].note < 60) {
            /* Prodigy root chugs stay home; bar 3 lifts the tail
             * chugs an octave so an all-root riff still arcs */
            if (((phase & 3) == 2 && i >= n - 8) ||
                ((phase & 3) == 1 && i >= n / 2 && (i & 3) == 2) ||
                (phase >= 4 && i >= n / 2 && (i & 3) == 2))
                b->step[i].note = (uint8_t)(b->step[i].note + 12);
            continue;
        }
        if ((phase & 3) == 1)
            shift = i >= n / 2 ? dir : 0;
        else if ((phase & 3) == 2)
            /* rebetiko verse opens wider in bar 3 (still dromos
             * degrees only): first half +2, second half +1 */
            shift = i < n / 2 ? 2 * dir : dir;
        else
            shift = i >= n - 4 ? 0 : -dir;
        if (phase >= 4 && (phase & 3) != 3) shift += dir; /* second cycle walks further */
        if (!shift)
            continue;
        d = hybrid_note_degree(b->step[i].note, 48 + root, deg, ndeg);
        if (d >= 90)
            continue;                   /* off-scale note: leave it */
        note = hybrid_degree_note(d + shift, 48 + root, deg, ndeg);
        while (note > hi) note -= 12;
        while (note < lo) note += 12;
        b->step[i].note = (uint8_t)note;
    }
    if ((phase & 3) == 3 && section != SEC_INTRO && section != SEC_ENDING) {
        /* turnaround: last steps walk home to the root */
        int tail[3] = { n - 3, n - 2, n - 1 };
        int home = techno && lane == 0 ? 48 + root :
                   techno ? 48 + root : 60 + root;
        if (home > hi) home -= 12;
        for (i = 0; i < 3; i++) {
            if (bstep_gate(&b->step[tail[i]]) == G_NOTE && i < 2)
                continue;
            if (i < 2 && pattern_is_reb_central_sparse(p))
                continue;   /* contained track: the breath before
                             * home stays a breath in every phase */
            b->step[tail[i]].note = (uint8_t)(i == 2 ? home :
                hybrid_degree_note(dir > 0 ? 2 - i : 1 + i,
                                   48 + root, deg, ndeg) +
                (techno ? 0 : 12));
            while (b->step[tail[i]].note > hi)
                b->step[tail[i]].note = (uint8_t)(b->step[tail[i]].note - 12);
            b->step[tail[i]].flags = (uint8_t)(G_NOTE |
                (i == 2 ? BS_ACCENT : 0));
        }
    }
}
static void loop_phase_overlay(pattern_t *p, int section, int phase)
{
    dpart_t *dr = &p->drum[0];
    int i;
    /* 0.2.43 section-aware: no snare push in INTRO/BREAK (techno) or
     * INTRO/ENDING (rebetiko), no fill roll there either -- the sparse
     * sections stay sparse in every phase. */
    int sparse = section == SEC_INTRO || section == SEC_ENDING;
    if (!phase)
        return;
    melody_arc(p, section, phase);
    phase = phase >= 4 ? (phase == 7 ? 3 : phase == 5 ? 2 : 1) : phase; /* fill only phase 7 */      /* DRAFT3: 64-step lead arc */
    if (p->komp & KOMP_TECHNO) {
        if (phase == 1) {
            if (!sparse)
                sm_set(dr->hit[D8_SD], 14);
            sm_set(dr->hit[D8_OH], 15);
            for (i = 24; i < 32; i++) {
                if (bstep_gate(&p->bass[0].step[i]) == G_NOTE)
                    p->bass[0].step[i].flags |= BS_ACCENT;
                if (bstep_gate(&p->bass[3].step[i]) == G_NOTE)
                    p->bass[3].step[i].flags |= BS_ACCENT;
            }
        } else if (phase == 2) {
            sm_set(dr->hit[D8_OH], 6);
            sm_set(dr->hit[D8_OH], 14);
            for (i = 1; i < 16; i += 2)
                dr->hit[D8_CH][0] &= ~(1u << i);   /* hats breathe */
            for (i = 0; i < 32; i++)   /* 0.2.43: both bars fold, not bar 2 only */
                if (bstep_gate(&p->bass[2].step[i]) == G_NOTE)
                    /* 0.2.42: fold inside the stab's 36-62 register
                     * (was >=60, tuned for the old 60-71 beep; with
                     * the lower figure it pushed bar 2 back up high) */
                    p->bass[2].step[i].note = (uint8_t)(
                        p->bass[2].step[i].note >= 50
                            ? p->bass[2].step[i].note - 12
                            : p->bass[2].step[i].note + 12);
        } else if (!sparse) {
            for (i = 12; i < 16; i++)
                sm_set(dr->hit[D8_SD], i);
            sm_set(dr->hit[D8_LT], 14);
            sm_set(dr->hit[D8_HT], 15);
            sm_set(dr->hit[D8_OH], 15);
            for (i = 24; i < 32; i++)
                if (bstep_gate(&p->bass[0].step[i]) == G_NOTE &&
                    p->bass[0].step[i].note <= 59)
                    p->bass[0].step[i].note =
                        (uint8_t)(p->bass[0].step[i].note + 12);
        }
    } else {
        /* DARBUKA: the phase overlay adds no drums -- no cowbell/
         * rim colour, no phase-3 tom run or push kick; the clean
         * kick and the DUM/TEK figure stay exact in every phase.
         * Melody arc/tremolo/octave and accents below still run. */
        int darb = pattern_is_reb_darbuka(p) || pattern_is_reb_two_deck(p);
        if (phase == 1) {
            if (!darb) {
                sm_set(dr->hit[D8_CB], 8);
                sm_set(dr->hit[D8_OH], 14);
            } /* darbuka: OH14 would land on the continuous kick */
            if (!sparse && !pattern_is_reb_central_sparse(p) &&
                bstep_gate(&p->bass[2].step[12]) == G_NOTE &&
                bstep_gate(&p->bass[2].step[13]) == G_REST) {
                p->bass[2].step[13] = p->bass[2].step[12];  /* tremolo (central windows only on contained tracks;
                 * INTRO/ENDING stay full original in every phase) */
                p->bass[2].step[13].flags = G_NOTE;
            }
            if (!pattern_is_reb_deck10(p))
                for (i = 0; i < reb_len(p); i++)
                    if (bstep_gate(&p->bass[3].step[i]) == G_NOTE)
                        p->bass[3].step[i].flags |= BS_ACCENT;
        } else if (phase == 2) {
            if (!darb) {
                sm_set(dr->hit[D8_RS], 11);
                sm_set(dr->hit[D8_CB], 15);
            }
            for (i = 12; i < reb_len(p); i++)
                if (bstep_gate(&p->bass[2].step[i]) == G_NOTE)
                    p->bass[2].step[i].note = (uint8_t)(
                        p->bass[2].step[i].note <= 83
                            ? p->bass[2].step[i].note + 12
                            : p->bass[2].step[i].note - 12);
        } else if (!sparse) {          /* 0.2.43: no fill in INTRO/ENDING */
            int last = reb_len(p) - 1;
            if (!darb) {               /* darbuka: no fill drums at all */
                sm_set(dr->hit[D8_SD], last - 3);
                sm_set(dr->hit[D8_SD], last - 2);
                sm_set(dr->hit[D8_LT], last - 3);
                sm_set(dr->hit[D8_MT], last - 2);
                sm_set(dr->hit[D8_HT], last - 1);
                sm_set(dr->hit[D8_BD], last);
            }
            for (i = last - 1; i < reb_len(p); i++)
                if (bstep_gate(&p->bass[2].step[i]) == G_NOTE)
                    p->bass[2].step[i].flags |= BS_ACCENT;
        }
    }
}
static void apply_raw(pattern_t *p, int section, int fill, int with_edits)
{
    int i, n;
    if (p->komp & KOMP_TECHNO)
        apply_techno(p, section, fill);
    else
        apply_rebetiko(p, section, fill);
    loop_phase_overlay(p, section, pattern_loop_phase(p));
    /* GREEK13 (Jiannis diagnosis 2026-12-25): the "piano" is the
     * bouzouki itself when it goes very high or very low; in the
     * middle register the bouzouki is achieved and must not be
     * ruined. Last generated step, before user edits: fold every
     * two-deck bouzouki note outside the middle band
     * base..base+12 (the band GREEK11 intro/ending already used)
     * back into it by octaves. Pitch class, rhythm, accents,
     * sound and level 112 unchanged; techno deck and kompania
     * untouched; user edits still land over this. */
    if (!(p->komp & KOMP_TECHNO) && pattern_is_reb_two_deck(p) &&
        pattern_is_reb_long_greek(p)) {
        int root = p->bass[2].gen.root % 12;
        int base = 60 + root;
        if (base > 66)
            base -= 12;
        for (i = 0; i < reb_len(p); i++) {
            if (bstep_gate(&p->bass[2].step[i]) != G_NOTE)
                continue;
            while (p->bass[2].step[i].note > base + 12)
                p->bass[2].step[i].note =
                    (uint8_t)(p->bass[2].step[i].note - 12);
            while (p->bass[2].step[i].note < base)
                p->bass[2].step[i].note =
                    (uint8_t)(p->bass[2].step[i].note + 12);
        }
    }
    if (!with_edits || (n = edit_count(p)) < 0)
        return;
    for (i = 0; i < n; i++) {
        int b0 = edit_byte(p, 4 + i * 3), b1 = edit_byte(p, 5 + i * 3);
        int b2 = edit_byte(p, 6 + i * 3);
        int lane = b0 >> 5, sec = (b0 >> 3) & 3;
        int step = ((b0 & 7) << 3) | (b1 >> 5);
        int val = ((b1 & 31) << 8) | b2;
        if (sec != section)
            continue;
        if (lane == 0) {                        /* drum row on/off */
            int row = val >> 1;
            if (row < NDRUM && step < 32) {
                if (val & 1) sm_set(p->drum[0].hit[row], step);
                else p->drum[0].hit[row][step >> 5] &= ~(1u << (step & 31));
            }
        } else if (lane == 5) {                 /* accent on/off */
            if (step < 32) {
                if (val & 1) sm_set(p->drum[0].accent, step);
                else p->drum[0].accent[step >> 5] &= ~(1u << (step & 31));
            }
        } else if (lane >= 1 && lane <= 4 && step < NSTEPS) {
            p->bass[lane - 1].step[step].note = (uint8_t)(val >> 4);
            p->bass[lane - 1].step[step].flags = (uint8_t)(val & 15);
        }
    }
}
/* capture the window's edits against the derived base of the section
 * playing (fill-aware), replacing that section's old entries */
static void edit_capture(pattern_t *p)
{
    pattern_t base;
    uint8_t ent[EDIT_MAX][3], dif[EDIT_MAX][3], oldent[EDIT_MAX][3];
    int n = 0, nd = 0, no = 0, old, i, lane, step, cur = p->rsv[0] & 3;
    int techno = (p->komp & KOMP_TECHNO) != 0;
    if ((old = edit_count(p)) < 0) {
        edit_init(p);                   /* first switch: nothing captured yet */
        return;
    }
    base = *p;
    apply_raw(&base, cur, (p->komp & KOMP_FILLWIN) != 0, 0);
    /* 0.2.43 fair capacity: the store holds EDIT_MAX (36) edits in
     * all. Diffs are collected step-first (no lane eats the whole
     * store), then merged: this section's first 18, up to 6 from
     * each other section, then the rest -- one busy section can no
     * longer evict every other section's edits. */
    for (step = 0; step < 32 && nd < EDIT_MAX; step++) {
        for (lane = 0; lane <= 5 && nd < EDIT_MAX; lane++) {
        int nsteps = techno ? (lane == 2 || lane == 0 || lane == 5 ? 16
                               : pattern_loop_bars(p) == 1 ? 16 : 32)
                            : reb_len(p);
        if (step < nsteps) {
            int val = -1;
            if (lane == 0) {
                int row;
                for (row = 0; row < NDRUM && nd < EDIT_MAX; row++) {
                    int on = sm_get(p->drum[0].hit[row], step);
                    if (on != sm_get(base.drum[0].hit[row], step)) {
                        val = (row << 1) | on;
                        dif[nd][0] = (uint8_t)((lane << 5) | (cur << 3) | (step >> 3));
                        dif[nd][1] = (uint8_t)(((step & 7) << 5) | (val >> 8));
                        dif[nd][2] = (uint8_t)val;
                        nd++;
                    }
                }
                continue;
            } else if (lane == 5) {
                int on = sm_get(p->drum[0].accent, step);
                if (on == sm_get(base.drum[0].accent, step))
                    continue;
                val = on;
            } else {
                const bstep_t *a = &p->bass[lane - 1].step[step];
                const bstep_t *b = &base.bass[lane - 1].step[step];
                if (a->note == b->note && a->flags == b->flags)
                    continue;
                val = (a->note << 4) | (a->flags & 15);
            }
            dif[nd][0] = (uint8_t)((lane << 5) | (cur << 3) | (step >> 3));
            dif[nd][1] = (uint8_t)(((step & 7) << 5) | (val >> 8));
            dif[nd][2] = (uint8_t)val;
            nd++;
        }
        }
    }
    for (i = 0; i < old && no < EDIT_MAX; i++) {
        int b0 = edit_byte(p, 4 + i * 3);
        if (((b0 >> 3) & 3) == cur)
            continue;                   /* replaced by the fresh diff */
        oldent[no][0] = (uint8_t)b0;
        oldent[no][1] = edit_byte(p, 5 + i * 3);
        oldent[no][2] = edit_byte(p, 6 + i * 3);
        no++;
    }
    {   /* merge fair: 18 this section, 6 each other, then the rest */
        int sec, pass;
        uint32_t taken[(EDIT_MAX + 31) / 32] = {0};   /* bitset, not int[36]: 136 B less stack */
        for (i = 0; i < nd && n < 18; i++, n++) {
            ent[n][0] = dif[i][0]; ent[n][1] = dif[i][1]; ent[n][2] = dif[i][2];
        }
        for (pass = 0; pass < 2; pass++) {
            for (sec = 0; sec < 4; sec++) {
                int quota = pass ? EDIT_MAX : 6, got = 0;
                if (sec == cur)
                    continue;
                for (i = 0; i < no && n < EDIT_MAX && got < quota; i++) {
                    if ((taken[i >> 5] >> (i & 31)) & 1u ||
                        ((oldent[i][0] >> 3) & 3) != sec)
                        continue;
                    taken[i >> 5] |= 1u << (i & 31); got++;
                    ent[n][0] = oldent[i][0]; ent[n][1] = oldent[i][1];
                    ent[n][2] = oldent[i][2]; n++;
                }
            }
            if (pass == 0)              /* this section's rest, then pass 2 */
                for (i = 18; i < nd && n < EDIT_MAX; i++, n++) {
                    ent[n][0] = dif[i][0]; ent[n][1] = dif[i][1];
                    ent[n][2] = dif[i][2];
                }
        }
    }
    edit_put(p, 0, 'E');
    edit_put(p, 1, 'D');
    edit_put(p, 2, (uint8_t)n);
    edit_put(p, 3, 0);
    for (i = 0; i < n; i++) {
        edit_put(p, 4 + i * 3, ent[i][0]);
        edit_put(p, 5 + i * 3, ent[i][1]);
        edit_put(p, 6 + i * 3, ent[i][2]);
    }
    p->rsv[0] = (uint8_t)(p->rsv[0] & ~PAT_WIN_DIRTY);   /* window == derived + store now */
}

int pattern_section_edit_count(const pattern_t *p, int section)
{
    int n = p ? edit_count(p) : -1, i, c = 0;
    if (n < 0)
        return 0;
    for (i = 0; i < n; i++)
        if (((edit_byte(p, 4 + i * 3) >> 3) & 3) == (section & 3))
            c++;
    return c;
}
void pattern_capture_edits(pattern_t *p)
{
    /* A clean window is already the derived section plus the stored
     * edits: capturing it again would only re-derive the same diff
     * (a whole pattern copy + apply_raw) for nothing. */
    if (p && (p->komp & KOMP_ARRANGE) && (p->komp & KOMP_WINOK) &&
        pattern_window_dirty(p))
        edit_capture(p);
}

void pattern_apply_section_phase(pattern_t *p, int section, int fill, int phase)
{
    if (!p || !(p->komp & KOMP_ARRANGE))
        return;
    if (section < 0)
        section = 0;
    if (section >= NSEC)
        section = NSEC - 1;
    if ((p->komp & KOMP_WINOK) && pattern_window_dirty(p))
        edit_capture(p);                /* the leaving section/phase's edits stay */
    else if (edit_count(p) < 0)
        edit_init(p);                   /* generation/load/corrupt store: start the store
                                         * (also when clean: a lost store must restart,
                                         * or no later edit could ever be captured) */
    loop_set_phase(p, phase);
    apply_raw(p, section, fill, 1);
    p->komp |= KOMP_WINOK;
    p->rsv[0] = (uint8_t)(section | (p->rsv[0] & (PAT_LOOP8 | PAT_PHASE_HI)));
    if (fill) p->komp |= KOMP_FILLWIN;
    else p->komp &= ~KOMP_FILLWIN;
}
void pattern_apply_section(pattern_t *p, int section, int fill)
{
    pattern_apply_section_phase(p, section, fill,
                                p ? pattern_loop_phase(p) : 0);
}

int pattern_ethnic_style(const pattern_t *p)
{
    int s = p ? (p->drum[0].rsv[0] & 7) : ETH_DUB;
    return s < NTEC_STYLE ? s : TEC_ACID;
}

/* scale masks in TB-3PO numbering (gen.scale), bit = pitch class */
static const uint16_t follow_scales[11] = {
    0x05ADu, /* MIN */ 0x05ABu, /* PHRY */ 0x09ADu, /* HARM */
    0x04A9u, /* MPEN */ 0x06ADu, /* DOR */ 0x0AB5u, /* MAJ */
    0x05B3u, /* HIJ */ 0x05ABu, /* OUSAK */ 0x06B5u, /* RAST */
    0x059Du, /* SABAH */ 0x09B3u, /* HIJKAR */
};
void pattern_follow_key(const pattern_t *song, const bpart_t *const lanes[NSEQ_BASS],
                        int *root_pc, int *scale_tb)
{
    static const int8_t lane_w[NSEQ_BASS] = {3, 4, 2, 2}; /* 303, bass, S2, S3 */
    static const int8_t prior[7] = {3, 2, 1, 0, 2, 1, 2}; /* MIN first */
    int w[12] = {0}, total = 0, notes = 0, b, i, r, sc;
    int best = -1000000, broot = 9, bscale = 0;
    if (song && pattern_is_reb_two_deck(song)) {
        *root_pc = song->bass[0].gen.root;   /* techno deck tonic, MIN */
        *scale_tb = 0;
        return;
    }
    if (song && (song->komp & KOMP_TECHNO) &&
        song->bass[0].gen.root <= 11 && song->bass[0].gen.scale <= 10) {
        *root_pc = song->bass[0].gen.root;
        *scale_tb = song->bass[0].gen.scale;
        return;
    }
    if (song && (song->komp & KOMP_REBETIKO) &&
        song->bass[2].gen.root <= 11 && song->bass[2].gen.scale <= 10) {
        *root_pc = song->bass[2].gen.root;
        *scale_tb = song->bass[2].gen.scale;
        return;
    }
    for (b = 0; b < NSEQ_BASS; b++) {
        const bpart_t *bp = lanes ? lanes[b] : 0;
        int len;
        if (!bp)
            continue;
        len = bp->len < 1 ? 1 : bp->len > NSTEPS ? NSTEPS : bp->len;
        for (i = 0; i < len; i++) {
            int pc, wt;
            if (bstep_gate(&bp->step[i]) != G_NOTE)
                continue;
            pc = (bp->step[i].note + bp->transpose - 24) % 12;
            if (pc < 0) pc += 12;
            wt = lane_w[b] * ((i & 3) == 0 ? 2 : 1) +
                 (bp->step[i].flags & BS_ACCENT ? 1 : 0);
            w[pc] += wt;
            total += wt;
            notes++;
        }
    }
    if (notes >= 3) {
        for (r = 0; r < 12; r++)
            for (sc = 0; sc < 7; sc++) {
                int score = prior[sc] + 2 * w[r] + w[(r + 7) % 12];
                for (i = 0; i < 12; i++)
                    score += w[i] * ((follow_scales[sc] >> ((i - r + 12) % 12)) & 1u
                                         ? 2 : -3);
                /* a generator hint breaks ties, never overrules notes */
                if (song && song->bass[2].gen.root == r &&
                    song->bass[2].gen.scale == sc)
                    score += 2;
                if (score > best) {
                    best = score;
                    broot = r;
                    bscale = sc;
                }
            }
        *root_pc = broot;
        *scale_tb = bscale;
        return;
    }
    (void)total;
    if (song && song->bass[2].gen.root <= 11 && song->bass[2].gen.scale <= 10) {
        *root_pc = song->bass[2].gen.root;
        *scale_tb = song->bass[2].gen.scale;
        return;
    }
    *root_pc = 9;                   /* A minor, the generator default */
    *scale_tb = 0;
}

/* DRAFT3 music identities. Each techno style now has its own 303
 * density/complexity, phrase shaping, drum colour, synth roles and
 * 303 filter window (auto_vary_ethnic below), instead of one line
 * with five names. The 303 VOICE is untouched -- only the notes,
 * accents, slides and pot seating the generator writes. */
int pattern_acid_family(uint32_t seed, int style)
{
    uint32_t h;
    if (style != TEC_ACID)
        return -1;
    h = (seed ^ 0xAC1DF00Du) * 2654435761u;
    h ^= h >> 16;
    return (int)(h % 3u);               /* rolling / syncopated / driving */
}

/* MODULATION filter curve: one generated motion lane sweeping the
 * 303 cutoff over the 32-step window. Four shapes (slow swell,
 * double swell, late opening, stepped plateaus), all inside the
 * clean 34..96 pot range -- the filter sings, it never screams,
 * and drive stays Soft/low in the cast. Pure function of the seed
 * stored on the 303 lane, so ui.c recognises its own lane. */
void pattern_modulation_curve(uint32_t seed, uint8_t val[32])
{
    uint32_t h = (seed ^ 0x40D0CA7Eu) * 2654435761u;
    int shape, lo, hi, i;
    h ^= h >> 16;
    shape = (int)(h & 3u);
    lo = 34 + (int)((h >> 4) % 12u);            /* 34..45 */
    hi = 82 + (int)((h >> 9) % 15u);            /* 82..96 */
    for (i = 0; i < 32; i++) {
        int t;                                  /* 0..31 phase */
        switch (shape) {
        case 0:  t = i < 16 ? i * 2 : (31 - i) * 2; break;      /* swell */
        case 1:  t = (i & 15) < 8 ? (i & 15) * 4
                                   : (15 - (i & 15)) * 4; break; /* double */
        case 2:  t = i; break;                                  /* late: opens all bar */
        default: t = (i / 8) * 10; if (t > 31) t = 31; break;   /* steps */
        }
        if (t < 0) t = 0;
        if (t > 31) t = 31;
        val[i] = (uint8_t)(lo + (hi - lo) * t / 31);
    }
    if (shape == 3) {                   /* plateaus land back home */
        for (i = 28; i < 32; i++)
            val[i] = (uint8_t)(lo + (hi - lo) / 4);
    }
}

/* Shape the generated 303 bar (steps 0..15; the echo/hybrid below
 * carry it into bar 2) into the style's phrase identity. Notes stay
 * in the stored 48..59 register and in scale (snapping only ever
 * chooses root/fifth/octave or keeps the generated note). */
static void techno_303_shape(bpart_t *a, int base, int root, int style,
                             int fam, uint32_t seed)
{
    int i, root_note = 48 + root;
    int fifth = root_note + 7 > 59 ? root_note - 5 : root_note + 7;
    uint32_t r = seed ^ 0x3035A9Eu ^ ((uint32_t)style << 8);
    if (style == TEC_ACID && fam == 0) {
        /* rolling: a continuous line -- rests on even steps are
         * filled with the previous note (slide into the next), so
         * the phrase rolls over the kick instead of stopping. */
        int prev = root_note;
        for (i = 0; i < 16; i++) {
            if (bstep_gate(&a->step[base + i]) == G_NOTE) {
                prev = a->step[base + i].note;
                if (i + 1 < 16 && bstep_gate(&a->step[base + i + 1]) != G_NOTE &&
                    (drum_rng(&r) % 100u) < 55u)
                    a->step[base + i].flags |= BS_SLIDE;
            } else if (!(i & 1) || (drum_rng(&r) % 100u) < 45u) {
                a->step[base + i].note = (uint8_t)prev;
                a->step[base + i].flags = G_NOTE;
            }
        }
    } else if (style == TEC_ACID && fam == 1) {
        /* syncopated: downbeats (except the bar head) mostly rest,
         * the offbeats carry accented notes. */
        for (i = 1; i < 16; i++) {
            if ((i & 3) == 0 && (drum_rng(&r) % 100u) < 65u)
                a->step[base + i].flags = G_REST;
            if ((i & 3) == 2) {
                if (bstep_gate(&a->step[base + i]) != G_NOTE &&
                    (drum_rng(&r) % 100u) < 70u) {
                    a->step[base + i].note = (uint8_t)((i & 4) ? fifth : root_note);
                    a->step[base + i].flags = G_NOTE;
                }
                if (bstep_gate(&a->step[base + i]) == G_NOTE)
                    a->step[base + i].flags |= BS_ACCENT;
            }
        }
        a->step[base].note = (uint8_t)root_note;
        a->step[base].flags = G_NOTE | BS_ACCENT;
    } else if (style == TEC_ACID) {
        /* driving: root-heavy quarters, accented, an octave/fifth
         * push at the bar tail. */
        for (i = 0; i < 16; i += 4) {
            a->step[base + i].note = (uint8_t)root_note;
            a->step[base + i].flags = G_NOTE | BS_ACCENT;
        }
        if (bstep_gate(&a->step[base + 14]) != G_NOTE ||
            (drum_rng(&r) % 100u) < 50u) {
            a->step[base + 14].note = (uint8_t)fifth;
            a->step[base + 14].flags = G_NOTE | BS_ACCENT;
        }
    } else if (style == TEC_DUB) {
        /* dub: sparse and long -- odd 16ths mostly rest, slides
         * carry what remains, accents rare. */
        for (i = 0; i < 16; i++) {
            if ((i & 1) && (drum_rng(&r) % 100u) < 50u)
                a->step[base + i].flags = G_REST;
            if (bstep_gate(&a->step[base + i]) == G_NOTE) {
                if ((drum_rng(&r) % 100u) < 45u)
                    a->step[base + i].flags |= BS_SLIDE;
                if (i && (drum_rng(&r) % 100u) < 60u)
                    a->step[base + i].flags &= (uint8_t)~BS_ACCENT;
            }
        }
    } else if (style == TEC_MINIMAL || style == TEC_MODULATION) {
        /* minimal/modulation: root and fifth only -- the movement
         * is rhythm (minimal) or the filter lane (modulation),
         * never a busy melody. Modulation keeps its density: the
         * repeating complex phrase is rhythm + accent + filter. */
        for (i = 0; i < 16; i++) {
            int rel;
            if (bstep_gate(&a->step[base + i]) != G_NOTE)
                continue;
            rel = ((int)a->step[base + i].note - root) % 12;
            if (rel < 0) rel += 12;
            if (rel != 0 && rel != 7)
                a->step[base + i].note = (uint8_t)(rel >= 5 && rel <= 9
                                            ? fifth : root_note);
            if (style == TEC_MINIMAL && (i & 1) &&
                (drum_rng(&r) % 100u) < 55u)
                a->step[base + i].flags = G_REST;
        }
        a->step[base].note = (uint8_t)root_note;
        a->step[base].flags = G_NOTE | BS_ACCENT;
    } else if (style == TEC_ETHNIC) {
        /* ethnic: Hijaz colour notes (flat-2 / major-3rd) get the
         * accents, so the dromos speaks inside the techno grid. */
        for (i = 0; i < 16; i++) {
            int rel;
            if (bstep_gate(&a->step[base + i]) != G_NOTE)
                continue;
            rel = ((int)a->step[base + i].note - root) % 12;
            if (rel < 0) rel += 12;
            if (rel == 1 || rel == 4)
                a->step[base + i].flags |= BS_ACCENT;
        }
    }
    /* breakbeat: shaped after the riff below (303 supports it) */
}

/* Ethnic techno (0.2.38): the 0.2.26/0.2.34 base the user liked,
 * restored -- Hijaz independent-note lines (303 density 48-77 in
 * front, Synth 2 22-49, Synth 3 30-59, both +12), zeibekiko
 * rim/cowbell figures inside the techno grid, the drawn bass
 * figures, and the full 0.2.26 section masks. What changed from
 * 0.2.26 is only the cast (auto_vary_ethnic below): electronic
 * VA/FM + SYNTH 3 techno bank (0.2.39: stab/acid lead/acid line/
 * pad/chord stab), no plucked strings, no Dub Stab. Storage layout as before (drums/Synth 1 steps 17-32,
 * 303/Synth 2/Synth 3 steps 33-64, INTRO in the window, held). */
void pattern_generate_techno(pattern_t *p, uint8_t root, uint32_t seed, uint8_t style)
{
    uint32_t r = seed;
    int i, row;
    dpart_t *dr;
    if (!p)
        return;
    if (root > 11)
        root = 0;
    if (style >= NTEC_STYLE) style = TEC_ACID;  /* 0.2.41 techno styles:
                                        * acid/dub/energy/ethnic, all electronic */
    for (i = 0; i < NSEQ_BASS; i++)
        p->bass[i].gen.mutate_bars = 0;  /* 0.2.43: a new track, no auto-mutate left over */
    dr = &p->drum[0];
    dr->rsv[0] = style;
    p->rsv[0] = PAT_LOOP8;
    dr->rsv[1] = loop_draw_code(seed);   /* long loop, phase 0 */
    dr->len = 16;
    dr->rate = RATE_16;
    for (row = 0; row < NDRUM; row++)
        for (i = 0; i < NSW; i++)
            dr->hit[row][i] = 0;
    for (i = 0; i < NSW; i++)
        dr->accent[i] = 0;
    /* the full groove, stored at steps 17-32 (index 16..31) */
    for (i = 0; i < 16; i += 4) {
        sm_set(dr->hit[D8_BD], 16 + i);
        sm_set(dr->accent, i);
        sm_set(dr->accent, 16 + i);
    }
    /* AUTO variety (0.2.23): the groove's cast is drawn from the seed --
     * before this, 32 seeds made only 4 distinct drum patterns. The
     * four-on-the-floor and the backbeat stay; everything around them
     * (hat density, open hats, clap/snare balance, ethnic rim/cowbell
     * figure, tom/crash colour, extra kick) changes per press. */
    {
        uint32_t vr = r ^ 0x3C6EF372u;
        /* DRAFT3 drum identity: acid hats drive (rolling = 16ths),
         * dub/minimal/modulation hats breathe on 8ths, ethnic
         * offbeat open hats; the draw is kept for stream shape. */
        int hats = style == TEC_ENERGY ? 1 :
                   (style == TEC_DUB || style == TEC_MINIMAL ||
                    style == TEC_MODULATION) ? 0 :
                   style == TEC_ACID ? (pattern_acid_family(seed, style) == 0
                                        ? 1 : 2) :
                   (int)(drum_rng(&vr) % 3u);
        if (style == TEC_ACID || style == TEC_DUB ||
            style == TEC_MODULATION)
            (void)(drum_rng(&vr) % 3u);  /* stream shape kept */
        (void)(drum_rng(&vr) % 3u);  /* draw kept, figure removed 0.2.41 */
        sm_set(dr->hit[D8_SD], 16 + 4);
        sm_set(dr->hit[D8_SD], 16 + 12);
        if ((drum_rng(&vr) % 100u) < 70u)
            sm_set(dr->hit[D8_CP], 16 + 12);
        if ((drum_rng(&vr) % 100u) < 35u)
            sm_set(dr->hit[D8_CP], 16 + 4);
        if ((drum_rng(&vr) % 100u) < 25u)              /* ghost snare */
            sm_set(dr->hit[D8_SD], 16 + 15);
        for (i = 0; i < 16; i++) {
            int on = hats == 0 ? !(i & 1) :
                     hats == 1 ? (!(i & 1) || (drum_rng(&vr) % 100u) < 45u) :
                                 (i & 3) == 2 || !(i & 3);
            if (on)
                sm_set(dr->hit[D8_CH], 16 + i);
        }
        sm_set(dr->hit[D8_OH], 16 + 2);
        if ((drum_rng(&vr) % 100u) < 75u)
            sm_set(dr->hit[D8_OH], 16 + 10);
        if ((drum_rng(&vr) % 100u) < 55u)
            sm_set(dr->hit[D8_OH], 16 + 14);
        if ((drum_rng(&vr) % 100u) < 30u)
            sm_set(dr->hit[D8_OH], 16 + 6);
        if ((drum_rng(&vr) % 100u) < 50u)
            sm_set(dr->hit[D8_BD], 16 + 14);   /* the push into the next bar */
        if ((drum_rng(&vr) % 100u) < 25u)
            sm_set(dr->hit[D8_BD], 16 + 7);
        if ((drum_rng(&vr) % 100u) < 20u)
            sm_set(dr->hit[D8_CY], 16 + 0);
        if ((drum_rng(&vr) % 100u) < 60u) {
            sm_set(dr->hit[D8_LT], 16 + 14);
            sm_set(dr->hit[D8_HT], 16 + 15);
        }
        if ((drum_rng(&vr) % 100u) < 30u)
            sm_set(dr->hit[D8_MT], 16 + 11);
        /* 0.2.41: no zeibekiko rim/cowbell figure in ethnic -- that
         * colour plus swing read as tsifteteli. One sparse rim push. */
        if ((drum_rng(&vr) % 100u) < 40u)
            sm_set(dr->hit[D8_RS], 16 + 14);
    }
    {   /* DRAFT3 style drum colour over the shared groove */
        uint32_t cr = seed ^ 0xD20C010u ^ ((uint32_t)style << 8);
        if (style == TEC_ACID) {
            int fam = pattern_acid_family(seed, style);
            if (fam == 2) {             /* driving: push + clap stack */
                sm_set(dr->hit[D8_BD], 16 + 14);
                sm_set(dr->hit[D8_CP], 16 + 4);
                sm_set(dr->hit[D8_CP], 16 + 12);
            } else if (fam == 1) {      /* syncopated: rim offbeats */
                sm_set(dr->hit[D8_RS], 16 + 3);
                sm_set(dr->hit[D8_RS], 16 + 11);
                dr->hit[D8_BD][0] &= ~(1u << (16 + 7));
            } else {                    /* rolling: open-hat offbeats */
                sm_set(dr->hit[D8_OH], 16 + 6);
                sm_set(dr->hit[D8_OH], 16 + 14);
            }
        } else if (style == TEC_DUB) {
            /* dub: no tom/crash colour, one rim echo, long spaces */
            for (i = 0; i < 16; i++) {
                dr->hit[D8_LT][0] &= ~(1u << (16 + i));
                dr->hit[D8_MT][0] &= ~(1u << (16 + i));
                dr->hit[D8_HT][0] &= ~(1u << (16 + i));
                dr->hit[D8_CY][0] &= ~(1u << (16 + i));
            }
            dr->hit[D8_BD][0] &= ~(1u << (16 + 7));
            if ((drum_rng(&cr) % 100u) < 60u)
                sm_set(dr->hit[D8_RS], 16 + 11);
        } else if (style == TEC_ETHNIC) {
            /* ethnic: open hats on every offbeat, one sparse
             * cowbell colour (never a zeibekiko figure) */
            sm_set(dr->hit[D8_OH], 16 + 2);
            sm_set(dr->hit[D8_OH], 16 + 6);
            sm_set(dr->hit[D8_OH], 16 + 10);
            sm_set(dr->hit[D8_OH], 16 + 14);
            if ((drum_rng(&cr) % 100u) < 45u)
                sm_set(dr->hit[D8_CB], 16 + 11);
        } else if (style == TEC_MODULATION) {
            /* modulation: steady floor, the filter is the movement
             * -- no toms/crash/clap stack competing with it */
            for (i = 0; i < 16; i++) {
                dr->hit[D8_LT][0] &= ~(1u << (16 + i));
                dr->hit[D8_MT][0] &= ~(1u << (16 + i));
                dr->hit[D8_HT][0] &= ~(1u << (16 + i));
                dr->hit[D8_CY][0] &= ~(1u << (16 + i));
                dr->hit[D8_CP][0] &= ~(1u << (16 + i));
            }
            dr->hit[D8_BD][0] &= ~(1u << (16 + 7));
            sm_set(dr->hit[D8_OH], 16 + 2);
            sm_set(dr->hit[D8_OH], 16 + 10);
        }
    }
    if (style == TEC_MINIMAL) {
        /* minimal drums: four-floor, offbeat hats, one colour hit;
         * no toms/crash/clap stack, clean and sparse */
        for (row = 0; row < NDRUM; row++)
            for (i = 0; i < 16; i++)
                if (row != D8_BD && row != D8_CH && row != D8_SD)
                    dr->hit[row][0] &= ~(1u << (16 + i));
        for (i = 0; i < 16; i++)
            if (!((i & 3) == 2))
                dr->hit[D8_CH][0] &= ~(1u << (16 + i));
        dr->hit[D8_BD][0] &= ~((1u << (16 + 7)) | (1u << (16 + 14)));
        sm_set(dr->hit[D8_OH], 16 + 14);
        if ((seed >> 7) & 1u)
            sm_set(dr->hit[D8_RS], 16 + 11);
        else
            sm_set(dr->hit[D8_CP], 16 + 12);
    }
    if (style == TEC_BREAK || style == TEC_BREAK_SOFT) {
        /* DRAFT BREAKBEAT drums: broken, not four-on-the-floor.
         * Kick syncopated around a backbeat snare, hats driving,
         * ghost snare / tom colour. Soft: fewer kicks, no ghosts,
         * hats on 8ths. Own stream; stored groove 17-32, so the
         * sections derive as usual (INTRO kick+hats, BUILD +snare,
         * DROP all, BREAK hats). */
        static const uint16_t bd_t[8] = {
            (uint16_t)((1u<<0)|(1u<<7)|(1u<<10)),
            (uint16_t)((1u<<0)|(1u<<10)|(1u<<14)),
            (uint16_t)((1u<<0)|(1u<<6)|(1u<<10)),
            (uint16_t)((1u<<0)|(1u<<7)|(1u<<12)|(1u<<14)),
            (uint16_t)((1u<<0)|(1u<<3)|(1u<<10)),
            (uint16_t)((1u<<0)|(1u<<8)|(1u<<11)|(1u<<14)),
            (uint16_t)((1u<<0)|(1u<<5)|(1u<<10)|(1u<<13)),
            (uint16_t)((1u<<0)|(1u<<7)|(1u<<9)|(1u<<14))};
        static const uint16_t bd_s[10] = {   /* DRAFT9: soft 6->10 templates */
            (uint16_t)((1u<<0)|(1u<<10)),
            (uint16_t)((1u<<0)|(1u<<7)),
            (uint16_t)((1u<<0)|(1u<<8)|(1u<<14)),
            (uint16_t)((1u<<0)|(1u<<10)|(1u<<14)),
            (uint16_t)((1u<<0)|(1u<<6)|(1u<<12)),
            (uint16_t)((1u<<0)|(1u<<9)),
            (uint16_t)((1u<<0)|(1u<<3)|(1u<<10)),
            (uint16_t)((1u<<0)|(1u<<11)|(1u<<14)),
            (uint16_t)((1u<<0)|(1u<<6)|(1u<<11)),
            (uint16_t)((1u<<0)|(1u<<8)|(1u<<13))};
        uint32_t br = seed ^ 0xB12EA57u;
        int soft = style == TEC_BREAK_SOFT;
        uint16_t bd = soft ? bd_s[drum_rng(&br) % 10u]
                           : bd_t[drum_rng(&br) & 7u];
        for (row = 0; row < NDRUM; row++)
            for (i = 0; i < 16; i++)
                dr->hit[row][0] &= ~(1u << (16 + i));
        for (i = 0; i < 16; i++) {
            if (bd & (uint16_t)(1u << i)) {
                sm_set(dr->hit[D8_BD], 16 + i);
                sm_set(dr->accent, 16 + i);
            }
            if (soft ? !(i & 1) : 1)
                sm_set(dr->hit[D8_CH], 16 + i);
        }
        sm_set(dr->hit[D8_SD], 16 + 4);
        sm_set(dr->hit[D8_SD], 16 + 12);
        sm_set(dr->accent, 16 + 4);
        sm_set(dr->accent, 16 + 12);
        if (!soft) {
            if ((drum_rng(&br) % 100u) < 70u)
                sm_set(dr->hit[D8_CP], 16 + 12);
            if ((drum_rng(&br) % 100u) < 45u)
                sm_set(dr->hit[D8_SD], 16 + 15);   /* ghost */
            if ((drum_rng(&br) % 100u) < 35u)
                sm_set(dr->hit[D8_SD], 16 + 3);    /* ghost */
            if ((drum_rng(&br) % 100u) < 50u) {
                sm_set(dr->hit[D8_LT], 16 + 14);
                sm_set(dr->hit[D8_HT], 16 + 15);
            }
            if ((drum_rng(&br) % 100u) < 40u)
                sm_set(dr->hit[D8_RS], 16 + 11);
        }
        if (soft) {   /* DRAFT9 soft colour: sparse rim/tom/ghost, own stream */
            uint32_t sr2 = seed ^ 0x50F7C010u;
            if ((drum_rng(&sr2) % 100u) < 45u) sm_set(dr->hit[D8_RS], 16 + 11);
            if ((drum_rng(&sr2) % 100u) < 35u) sm_set(dr->hit[D8_LT], 16 + 14);
            if ((drum_rng(&sr2) % 100u) < 30u) sm_set(dr->hit[D8_SD], 16 + 15);
            if ((drum_rng(&sr2) % 100u) < 30u) sm_set(dr->hit[D8_CP], 16 + 12);
            if ((drum_rng(&sr2) % 100u) < 25u) sm_set(dr->hit[D8_OH], 16 + 6);
        }
        sm_set(dr->hit[D8_OH], 16 + 2);
        if ((drum_rng(&br) % 100u) < (soft ? 40u : 75u))
            sm_set(dr->hit[D8_OH], 16 + 10);
        if (!soft && (drum_rng(&br) % 100u) < 55u)
            sm_set(dr->hit[D8_OH], 16 + 14);
        if ((drum_rng(&br) % 100u) < 25u)
            sm_set(dr->hit[D8_CY], 16 + 0);
    }
    /* 303: a 32-step minor acid line, stored at steps 33-64 */
    {
        bpart_t *a = &p->bass[0];
        a->len = 32;
        a->rate = RATE_16;
        a->dir = DIR_FWD;
        a->transpose = 24;
        /* 0.2.41: clean TECHNO -- no ethnic/Hijaz. Minor mostly,
         * dorian/phrygian colour by seed hash (no RNG stream change). */
        {
        static const uint8_t tscale[5] = {1, 1, 1, 2, 3};
        static const uint8_t tlabel[5] = {0, 0, 0, 4, 1};  /* TB3PO MIN/DOR/PHRY */
        int tsc = (int)((seed >> 9) % 5u);
        int fam = pattern_acid_family(seed, style);
        /* DRAFT3 density/complexity per style identity: acid
         * families rolling dense / syncopated sparse-complex /
         * driving firm; dub sparse-long; ethnic Hijaz mid;
         * minimal very sparse; modulation dense-but-root/fifth
         * (shaped below). Breakbeat density as approved. */
        int dens = style == TEC_MINIMAL ? 12 + (int)(drum_rng(&r) % 11u) :
                   style == TEC_DUB ? 24 + (int)(drum_rng(&r) % 13u) :
                   style == TEC_ENERGY ? 50 + (int)(drum_rng(&r) % 19u) :
                   style == TEC_BREAK ? 32 + (int)(drum_rng(&r) % 15u) :
                   style == TEC_BREAK_SOFT ? 20 + (int)(drum_rng(&r) % 11u) :
                   style == TEC_MODULATION ? 52 + (int)(drum_rng(&r) % 15u) :
                   style == TEC_ETHNIC ? 38 + (int)(drum_rng(&r) % 15u) :
                   fam == 0 ? 55 + (int)(drum_rng(&r) % 14u) :
                   fam == 1 ? 34 + (int)(drum_rng(&r) % 13u) :
                              46 + (int)(drum_rng(&r) % 13u);
        int cplx = style == TEC_MINIMAL ? 20 + (int)(drum_rng(&r) % 21u) :
                   style == TEC_DUB ? 25 + (int)(drum_rng(&r) % 21u) :
                   style == TEC_MODULATION ? 65 + (int)(drum_rng(&r) % 21u) :
                   style == TEC_ETHNIC ? 45 + (int)(drum_rng(&r) % 21u) :
                   fam == 0 ? 35 + (int)(drum_rng(&r) % 21u) :
                   fam == 1 ? 70 + (int)(drum_rng(&r) % 21u) :
                   fam == 2 ? 50 + (int)(drum_rng(&r) % 21u) :
                              45 + (int)(drum_rng(&r) % 31u);
        ethnic_generate_melodic(a, root, style == TEC_ETHNIC ? 6 : tscale[tsc],
                                (uint8_t)dens, (uint8_t)cplx, 1, r);
        techno_303_shape(a, 0, root, style, fam, seed);
        {   /* DRAFT QUALITY: bar 2 echoes bar 1's rhythm (a motif
             * the ear can follow) with octave turns, instead of 16
             * unrelated notes. Some tracks stay free (25%). */
            uint32_t er = seed ^ 0xEC40u;
            /* acid families and modulation always repeat the
             * phrase rhythm; modulation repeats it EXACTLY (no
             * octave turns, no hybrid answer below) -- the filter
             * lane is what moves. Others keep the 75% echo. */
            if (style == TEC_ACID || style == TEC_MODULATION ||
                (drum_rng(&er) % 100u) < 75u) {
                for (i = 0; i < 16; i++) {
                    a->step[16 + i] = a->step[i];
                    if (bstep_gate(&a->step[16 + i]) == G_NOTE &&
                        (drum_rng(&er) % 100u) < 25u)
                        a->step[16 + i].note = (uint8_t)(
                            a->step[16 + i].note > 53
                                ? a->step[16 + i].note - 12
                                : a->step[16 + i].note + 12);
                }
                a->step[31].note = (uint8_t)(48 + root);
                a->step[31].flags = G_NOTE;   /* turnaround home, modulation too */
            } else
                techno_303_shape(a, 16, root, style, fam, seed ^ 0xB2u);
        }
        for (i = 0; i < 32; i++) {
            a->step[32 + i] = a->step[i];
            if (bstep_gate(&a->step[32 + i]) == G_NOTE && a->step[32 + i].note > 59)
                a->step[32 + i].note = (uint8_t)(a->step[32 + i].note - 12);
        }
        hybrid_tb_303(p, root, style == TEC_ETHNIC ? 6 : tscale[tsc],
                      style, seed);   /* hybrid 303 answers, modulation too */
        a->gen.root = root;
        a->gen.scale = style == TEC_ETHNIC ? 6 : tlabel[tsc];
        a->gen.seed = r;
        }
    }
    /* Synth 1: root 8ths with the fifth's push, stored at steps 17-32 */
    {
        bpart_t *b = &p->bass[1];
        b->len = 16;
        b->rate = RATE_16;
        b->dir = DIR_FWD;
        b->transpose = 24;
        for (i = 0; i < NSTEPS; i++) {
            b->step[i].note = (uint8_t)(36 + root);
            b->step[i].flags = G_REST;
        }
        {
            /* DRAFT9: 8 Synth1 phrases, style bags (own stream; the
             * old figure draw from r is kept so other lanes stay put).
             * Dub/Energy no longer locked to one figure. */
            static const uint16_t s1fig[8] = {
                0x5555u, 0xFFFFu, 0x4444u, 0x5549u,
                0x4141u, 0x8545u, 0x4101u, 0x7777u};
            /* DRAFT3 S1 roles: acid rhythmic, dub/minimal/
             * modulation sub (sparse figures), ethnic answer,
             * breakbeat syncopated (rewritten below) */
            static const uint8_t s1bag[8][8] = {
                {0,3,4,5,0,3,7,4}, {2,6,3,4,6,2,5,6},
                {1,7,0,5,7,1,3,7}, {0,4,3,6,0,5,4,3},
                {1,7,3,5,1,7,5,3}, {2,6,4,2,6,0,4,6}, {2,6,2,4,6,2,6,4},
                {0,3,4,5,7,3,0,4}};  /* modulation: audible rolling bass, not sub-sparse */
            uint32_t s1r = seed ^ 0x51BA5509u ^ ((uint32_t)style << 8);
            uint16_t s1m;
            (void)(style == TEC_ENERGY || style == TEC_DUB ? 0 : (int)(drum_rng(&r) % 3u));
            s1m = s1fig[s1bag[style][drum_rng(&s1r) & 7u]];
            for (i = 0; i < 16; i++) {
                if (!(s1m & (uint16_t)(1u << i)))
                    continue;
                b->step[16 + i].note = (uint8_t)(36 + root);
                b->step[16 + i].flags = (uint8_t)(G_NOTE | (!(i & 3) ? BS_ACCENT : 0));
            }
            b->step[16 + 0].note = (uint8_t)(36 + root);   /* bass lands home */
            b->step[16 + 0].flags = G_NOTE | BS_ACCENT;
        }
        b->step[16 + 14].note = (uint8_t)(36 + root + 7 > 50 ? 36 + root - 5 : 36 + root + 7);
        b->step[16 + 14].flags = G_NOTE;
        if ((drum_rng(&r) % 100u) < 50u) {
            b->step[16 + 6].note = (uint8_t)(48 + root);
            b->step[16 + 6].flags = G_NOTE;
        }
        /* DRAFT3 S1 role seating: sub styles stay low and rooted
         * (no octave pop, fifth push only sometimes); ethnic S1
         * answers with a fourth/fifth move mid-bar; acid S1 is
         * rhythmic (offbeat root guaranteed). Breakbeat S1 is
         * rewritten with the riff below. */
        if (style == TEC_DUB || style == TEC_MINIMAL ||
            style == TEC_MODULATION) {
            if (b->step[16 + 6].note == (uint8_t)(48 + root))
                b->step[16 + 6].note = (uint8_t)(36 + root);
            if (style != TEC_MODULATION &&
                (seed >> 5 & 1u))
                b->step[16 + 14].note = (uint8_t)(36 + root);
        } else if (style == TEC_ETHNIC) {
            int mv = (seed >> 6 & 1u) ? 5 : 7;
            int nt = 36 + root + mv;
            if (nt > 50) nt -= 12;
            b->step[16 + 10].note = (uint8_t)nt;
            b->step[16 + 10].flags = G_NOTE;
        } else if (style == TEC_ACID) {
            if (bstep_gate(&b->step[16 + 6]) != G_NOTE) {
                b->step[16 + 6].note = (uint8_t)(36 + root);
                b->step[16 + 6].flags = G_NOTE;
            }
        }
        b->gen.root = root;
        b->gen.scale = 0;
        b->gen.seed = r;
    }
    /* Synth 2 (0.2.42): the stab is drawn per track, not fixed.
     * 0.2.41 put the same hits (steps 2/10/14, both bars, note
     * 60+root, Resonant Stab/Sub Square) on every track -- the
     * identical high beep-beep the user rejected. Now each press
     * draws one of 16 two-bar rhythmic figures (silent and
     * one-hit figures included; dub sparse/dark, energy denser),
     * a pitch scheme (root/fifth/fourth/b7, minor colour outside
     * the ethnic/Hijaz style where b3 would clash), a lower
     * register (base folded to 45-55, notes folded to 36-62,
     * was 60-71) and per-hit thinning/accents, plus an occasional
     * extra answering hit. Preset variety is in auto_vary_ethnic.
     * Own RNG stream, and the six draws the old block took from r
     * are still taken, so drums/303/bass/SYNTH 3 (and rebetiko,
     * a separate generator) stay bit-identical. Stored 33-64. */
    {
        /* figures: bit = step within the bar, bar 0 then bar 1 */
        static const uint16_t fig[16][2] = {
            {0, 0},                                            /* silent */
            {0, (uint16_t)(1u << 14)},                         /* answer only */
            {(uint16_t)(1u << 10), (uint16_t)(1u << 6)},       /* sparse a */
            {(uint16_t)(1u << 3), (uint16_t)(1u << 11)},       /* sparse b */
            {(uint16_t)(1u << 6), (uint16_t)(1u << 14)},       /* sparse c */
            {(uint16_t)((1u << 6) | (1u << 14)),
             (uint16_t)((1u << 6) | (1u << 14))},              /* offbeat pair */
            {(uint16_t)((1u << 2) | (1u << 10)),
             (uint16_t)((1u << 6) | (1u << 14))},              /* offbeat swap */
            {(uint16_t)((1u << 3) | (1u << 10)),
             (uint16_t)((1u << 3) | (1u << 12))},              /* syncopated a */
            {(uint16_t)((1u << 2) | (1u << 7) | (1u << 10)),
             (uint16_t)((1u << 2) | (1u << 7) | (1u << 13))},  /* gallop */
            {(uint16_t)((1u << 12) | (1u << 14)),
             (uint16_t)((1u << 10) | (1u << 15))},             /* late answer */
            {(uint16_t)((1u << 1) | (1u << 9)),
             (uint16_t)((1u << 1) | (1u << 9) | (1u << 14))},  /* early push */
            {(uint16_t)(1u << 6),
             (uint16_t)((1u << 10) | (1u << 14))},             /* phrase */
            {(uint16_t)((1u << 2) | (1u << 6) | (1u << 10) | (1u << 14)),
             (uint16_t)((1u << 2) | (1u << 6) | (1u << 10) | (1u << 14))},
                                                               /* dense offbeat */
            {(uint16_t)((1u << 2) | (1u << 7) | (1u << 10) | (1u << 15)),
             (uint16_t)((1u << 2) | (1u << 7) | (1u << 11) | (1u << 14))},
                                                               /* dense syncopated */
            {(uint16_t)((1u << 2) | (1u << 8) | (1u << 14)),
             (uint16_t)((1u << 2) | (1u << 8) | (1u << 11))},  /* tresillo-ish */
            {(uint16_t)((1u << 0) | (1u << 6) | (1u << 12)),
             (uint16_t)((1u << 0) | (1u << 6) | (1u << 10))}   /* bar-head stab */
        };
        /* weighted figure bags per style (TEC_ACID/DUB/ENERGY/ETHNIC) */
        /* DRAFT3 S2 stab role: acid answers often (no silent
         * figure), dub/minimal sparse, modulation sparsest --
         * the 303 and its filter lane lead there */
        static const uint8_t bag[8][16] = {
            {5, 6, 7, 8, 9, 10, 14, 7, 6, 11, 13, 12, 8, 11, 6, 13},
            {0, 0, 1, 2, 3, 4, 11, 2, 4, 5, 7, 15, 3, 11, 6, 9},
            {12, 13, 8, 5, 6, 14, 12, 7, 10, 9, 13, 8, 5, 11, 12, 11},
            {0, 2, 11, 5, 6, 14, 7, 4, 9, 3, 8, 11, 6, 15, 10, 13},
            {12, 13, 8, 5, 6, 14, 12, 7, 10, 9, 13, 8, 5, 11, 12, 11},
            {0, 2, 3, 11, 5, 6, 7, 8, 9, 10, 14, 7, 6, 11, 4, 13},
            {0, 1, 2, 3, 4, 11, 0, 2, 4, 1, 3, 11, 0, 2, 4, 7},
            {5, 6, 7, 11, 12, 10, 14, 13, 7, 11, 5, 9, 12, 6, 10, 13}  /* modulation answers */
        };
        /* pitch schemes (semitones, cycled per hit); 0-3 are safe
         * over Hijaz, 4-7 add the minor third for the other styles */
        static const int8_t scheme[8][4] = {
            {0, 0, 7, 0}, {7, 0, 10, 0}, {-5, 0, 7, 10}, {0, 10, 7, -5},
            {0, 3, 0, 10}, {3, 0, 7, 3}, {10, 3, 0, 7}, {0, 7, 3, 10}
        };
        static const uint8_t extra_pos[6] = {1, 3, 6, 9, 11, 14};
        bpart_t *s2 = &p->bass[2];
        uint32_t sr = seed ^ 0x5A17C42Bu ^ ((uint32_t)style << 16);
        int bar, step, hitno = 0, base, f, sch, thin, first = -1;
        for (i = 0; i < 6; i++)
            (void)drum_rng(&r);        /* keep the other lanes identical */
        s2->len = 32; s2->rate = RATE_16; s2->dir = DIR_FWD; s2->transpose = 24;
        base = 48 + root;
        if (base > 55)
            base -= 12;                /* fold: base 45-55, not 60-71 */
        if (style == TEC_DUB && (drum_rng(&sr) % 100u) < 40u)
            base -= 12;                /* dub sits darker/lower */
        for (i = 0; i < NSTEPS; i++) {
            s2->step[i].note = (uint8_t)base;
            s2->step[i].flags = G_REST;
        }
        f = bag[style][drum_rng(&sr) & 15u];
        sch = (int)(drum_rng(&sr) %
                    (style == TEC_ETHNIC || style == TEC_MINIMAL ? 4u : 8u));
        thin = style == TEC_MODULATION ? 84 :
               style == TEC_MINIMAL ? 64 : style == TEC_DUB ? 72 :
               style == TEC_ENERGY ? 96 :
               style == TEC_BREAK ? 96 :
               style == TEC_ACID ? 92 : 84;
        for (bar = 0; bar < 2; bar++)
            for (step = 0; step < 16; step++) {
                int note;
                if (!(fig[f][bar] & (uint16_t)(1u << step)))
                    continue;
                if (first < 0)
                    first = 32 + bar * 16 + step;
                if ((drum_rng(&sr) % 100u) >= (unsigned)thin)
                    continue;          /* thinned out this press */
                note = base + scheme[sch][hitno & 3];
                if ((drum_rng(&sr) % 100u) < 10u)
                    note -= 12;        /* occasional octave-down hit */
                while (note > 62) note -= 12;
                while (note < 36) note += 12;
                s2->step[32 + bar * 16 + step].note = (uint8_t)note;
                s2->step[32 + bar * 16 + step].flags =
                    (uint8_t)(G_NOTE |
                              ((hitno == 0 && (drum_rng(&sr) % 100u) < 70u) ||
                               (drum_rng(&sr) % 100u) < 25u ? BS_ACCENT : 0));
                hitno++;
            }
        if (f != 0 && hitno == 0 && first >= 0) {
            /* thinning ate a sparse figure whole: keep its first hit
             * (silence is the silent figure's job, drawn on purpose) */
            s2->step[first].note = (uint8_t)(base < 36 ? base + 12 : base);
            s2->step[first].flags = G_NOTE | BS_ACCENT;
            hitno = 1;
        }
        if (f != 0 && (drum_rng(&sr) % 100u) < 35u) {
            /* one extra answering hit, off the figure's grid */
            int pos = 32 + (int)(drum_rng(&sr) & 1u) * 16 +
                      extra_pos[drum_rng(&sr) % 6u];
            int note = base + scheme[sch][hitno & 3];
            if (bstep_gate(&s2->step[pos]) != G_NOTE) {
                while (note > 62) note -= 12;
                while (note < 36) note += 12;
                s2->step[pos].note = (uint8_t)note;
                s2->step[pos].flags = G_NOTE;
            }
        }
        s2->gen.root = root; s2->gen.scale = 0; s2->gen.seed = r;
    }
    /* SYNTH 3 (0.2.41): pad/chord-stab only -- bar-head root chords,
     * no melodic line, no acid lead. Stored at steps 33-64. */
    {
        bpart_t *s3 = &p->bass[3];
        int bar;
        s3->len = 32; s3->rate = RATE_16; s3->dir = DIR_FWD; s3->transpose = 24;
        for (i = 0; i < NSTEPS; i++) {
            s3->step[i].note = (uint8_t)(48 + root);
            s3->step[i].flags = G_REST;
        }
        {   /* DRAFT9: 8 Synth3 answer phrases (own stream; old two
             * draws from r kept). Chord answers, still no lead line. */
            static const uint16_t s3fig[8][2] = {
                {0x0101u,0x0101u},{0x0101u,0x4101u},{0x0041u,0x0101u},
                {0x0401u,0x0041u},{0x0100u,0x4101u},{0x4041u,0x0101u},
                {0x0041u,0x4041u},{0x0101u,0x0401u}};
            /* DRAFT3 S3 role: acid chord-stab answers, dub/
             * minimal/modulation pad (bar heads), ethnic answers */
            static const uint8_t s3bag[8][8] = {
                {5,3,1,6,2,5,3,6},{4,2,1,4,6,3,4,0},
                {5,3,1,6,5,3,7,1},{2,4,6,0,3,2,7,4},
                {1,3,5,6,1,3,5,6},{4,2,0,6,4,2,0,6},{4,0,2,4,6,0,4,2},
                {5,3,1,6,2,5,7,3}};  /* modulation: chord answers, not root pads */
            uint32_t s3r = seed ^ 0x53A35E09u ^ ((uint32_t)style << 8);
            int f3 = s3bag[style][drum_rng(&s3r) & 7u], st;
            (void)drum_rng(&r); (void)drum_rng(&r);
            for (bar = 0; bar < 2; bar++)
                for (st = 0; st < 16; st++) {
                    if (!(s3fig[f3][bar] & (uint16_t)(1u << st)))
                        continue;
                    /* pad styles stay on the root; acid answers
                     * with the fifth; ethnic answers in Hijaz
                     * colour (flat-2 at the tail) */
                    s3->step[32 + bar * 16 + st].note =
                        (uint8_t)(48 + root +
                            (style == TEC_ETHNIC && st == 14 ? 1 :
                             style == TEC_DUB || style == TEC_MINIMAL ? 0 :
                             (st == 8 && bar ? 7 : st == 10 ? 7 : 0)));
                    s3->step[32 + bar * 16 + st].flags = G_NOTE;
                }
        }
        s3->gen.root = root; s3->gen.scale = 0; s3->gen.seed = r;
    }
    if (style == TEC_BREAK || style == TEC_BREAK_SOFT) {
        /* DRAFT BREAKBEAT guitar riff on the Synth 2 lane: the
         * E-Guitar power chord (root+fifth, pluck.c) LOW on the
         * root, palm-mute chugs between accented chord moves --
         * heavy-metal riff, not an acid line. Root-heavy: the
         * moves land on bar heads / the 10 push (b2 phrygian,
         * b3, b7, octave), the chugs stay home. Aggressive:
         * gallop chug groups; soft: sparse 8th chugs, cleaner.
         * Stored 33-64, sections derive (intro plays it whole:
         * the guitar is the first thing heard). */
        static const int8_t move_n[8][2] = {
            {0,1},{0,3},{3,0},{0,10},{8,7},{0,12},{1,0},{10,3}};
        /* v8: the v4 dense riff exactly -- it IS the Prodigy
         * character Jiannis liked; no sparse/separate-guitar riff. */
        static const uint16_t riff_a[4] = {
            (uint16_t)0x57D7u, (uint16_t)0xD757u,
            (uint16_t)0x7777u, (uint16_t)0x5DD7u};
        static const uint16_t riff_s[4] = {
            (uint16_t)0x4545u, (uint16_t)0x4145u,
            (uint16_t)0x4541u, (uint16_t)0x1115u};
        uint32_t gr = seed ^ 0x6717A12u;
        int soft = style == TEC_BREAK_SOFT;
        int base = 48 + root, rn = (int)(drum_rng(&gr) & 7u); /* v4: above bass, audible on small speakers */
        uint16_t rm = soft ? riff_s[drum_rng(&gr) & 3u]
                           : riff_a[drum_rng(&gr) & 3u];
        if (base > 55) base -= 12;   /* guitar strings: 45-55 + fifth, bass stays below */
        for (i = 0; i < 32; i++) {
            int step = i & 15, bar = i >> 4, note = base, acc = 0;
            p->bass[2].step[32 + i].note = (uint8_t)base;
            p->bass[2].step[32 + i].flags = G_REST;
            if (!(rm & (uint16_t)(1u << step)))
                continue;
            if (bar && (drum_rng(&gr) % 100u) < (soft ? 20u : 12u))
                continue;              /* bar 2 breathes a little */
            if (step == 0 || step == 8 || step == 10) {
                note = base + move_n[rn][step == 0 ? 0 : 1];
                acc = 1;               /* the chord move, let it ring */
            }
            p->bass[2].step[32 + i].note = (uint8_t)note;
            p->bass[2].step[32 + i].flags =
                (uint8_t)(G_NOTE | (acc ? BS_ACCENT : 0));
        }
        {   /* DRAFT3 riff variations: bar 1 is the approved riff
             * exactly; bar 2 turns one of four ways per track --
             * same, tail chug fill, gallop drop, or a different
             * chord move at the 10 push. Prodigy preset, shape
             * and mixer are untouched; only notes/rhythm turn. */
            uint32_t vh = (seed ^ 0xB12FFu) * 2654435761u;
            int vf;
            vh ^= vh >> 16;
            vf = (int)(vh & 3u);
            if (vf == 1) {
                for (i = 12; i < 16; i++) {
                    if (soft && (i & 1))
                        continue;
                    p->bass[2].step[32 + 16 + i].note = (uint8_t)base;
                    p->bass[2].step[32 + 16 + i].flags =
                        (uint8_t)(G_NOTE | (i == 12 ? BS_ACCENT : 0));
                }
            } else if (vf == 2) {
                p->bass[2].step[32 + 16 + 5].flags = G_REST;
                p->bass[2].step[32 + 16 + 13].flags = G_REST;
                p->bass[2].step[32 + 16 + 14].note =
                    (uint8_t)(base + move_n[rn][1]);
                p->bass[2].step[32 + 16 + 14].flags = G_NOTE | BS_ACCENT;
            } else if (vf == 3) {
                p->bass[2].step[32 + 16 + 8].note = (uint8_t)base;
                p->bass[2].step[32 + 16 + 8].flags = G_NOTE | BS_ACCENT;
                p->bass[2].step[32 + 16 + 10].note =
                    (uint8_t)(base + move_n[(rn + 3) & 7][1]);
                p->bass[2].step[32 + 16 + 10].flags = G_NOTE | BS_ACCENT;
            }
        }
        /* DRAFT8 Synth 1: four syncopated phrases (Prodigy lane
         * above untouched), soft thins the gallop steps */
        {
            static const uint16_t b1[4] = {
                (uint16_t)((1u<<0)|(1u<<7)|(1u<<10)|(1u<<14)),
                (uint16_t)((1u<<0)|(1u<<6)|(1u<<10)),
                (uint16_t)((1u<<0)|(1u<<8)|(1u<<11)|(1u<<14)),
                (uint16_t)((1u<<0)|(1u<<3)|(1u<<10)|(1u<<14))};
            static const uint16_t b1s[7] = {   /* DRAFT9 soft: distinct even thinned */
                (uint16_t)((1u<<0)|(1u<<10)|(1u<<14)),
                (uint16_t)((1u<<0)|(1u<<6)|(1u<<10)),
                (uint16_t)((1u<<0)|(1u<<8)|(1u<<11)),
                (uint16_t)((1u<<0)|(1u<<10)),
                (uint16_t)((1u<<0)|(1u<<6)|(1u<<14)),
                (uint16_t)((1u<<0)|(1u<<11)|(1u<<14)),
                (uint16_t)((1u<<0)|(1u<<8)|(1u<<14))};
            uint16_t m = soft ? b1s[drum_rng(&gr) % 7u] : b1[drum_rng(&gr) & 3u];
            for (i = 0; i < 16; i++) {
                int on = (m & (uint16_t)(1u << i)) && !(soft && (i == 3 || i == 7));
                /* DRAFT3: S1's 10 push follows the riff's chord
                 * move pitch class, so bass and guitar turn
                 * together; other steps as before */
                int deg = i == 14 ? 7 : i == 11 ? 10 : i == 6 ? 7 :
                          i == 10 ? move_n[rn][1] % 12 : 0;
                int note = 36 + root + deg;
                if (note > 50) note -= 12;
                p->bass[1].step[16 + i].note = (uint8_t)note;
                p->bass[1].step[16 + i].flags =
                    on ? (uint8_t)(G_NOTE | (i == 0 ? BS_ACCENT : 0)) : (uint8_t)G_REST;
            }
        }
        /* DRAFT8 SYNTH 3: six stab-answer phrases */
        {
            static const uint16_t s3m[6] = {
                (uint16_t)((1u<<0)|(1u<<6)|(1u<<10)|(1u<<14)),
                (uint16_t)((1u<<0)|(1u<<3)|(1u<<10)),
                (uint16_t)((1u<<6)|(1u<<10)|(1u<<14)),
                (uint16_t)((1u<<0)|(1u<<10)|(1u<<15)),
                (uint16_t)((1u<<3)|(1u<<6)|(1u<<12)),
                (uint16_t)((1u<<0)|(1u<<7)|(1u<<14))};
            uint16_t m = s3m[drum_rng(&gr) % 6u];
            for (i = 0; i < 32; i++) {
                int step = i & 15;
                int on = (m & (uint16_t)(1u << step)) && !(soft && step == 15);
                p->bass[3].step[32 + i].note =
                    (uint8_t)(48 + root + (step == 10 || step == 12 ? 7 : 0));
                p->bass[3].step[32 + i].flags =
                    on ? (uint8_t)(G_NOTE | (step == 0 || step == 10 ? BS_ACCENT : 0)) : (uint8_t)G_REST;
            }
        }
        {   /* DRAFT3 303 supporting: the acid line steps aside
             * where the guitar's accented chord moves land
             * (0/8/10, both bars) and answers in the gaps --
             * breakbeat is guitar-led, 303 behind it (its pots
             * are already capped in the cast). */
            static const uint8_t mv_at[3] = {0, 8, 10};
            int bar, k;
            for (bar = 0; bar < 2; bar++)
                for (k = 0; k < 3; k++) {
                    int at = 32 + bar * 16 + mv_at[k];
                    if (bstep_gate(&p->bass[2].step[at]) == G_NOTE &&
                        (p->bass[2].step[at].flags & BS_ACCENT))
                        p->bass[0].step[at].flags = G_REST;
                }
        }
    }
    p->komp = KOMP_ARRANGE | KOMP_TECHNO;
    p->swing = 0;
    edit_init(p);                       /* a new track: no section edits yet */
    pattern_apply_section(p, SEC_INTRO, 0);
}

/* ------------------------------------------------------ AUTO variety --- */
/* See pattern.h. kit[] order: BD tone/decay/tune/attack/drive, SD
 * tone/snappy/decay/tune, tom sound, rim sound, clap sound, CH
 * tune/decay, OH decay, CB tune, kit accent. Ranges are musical, not
 * wild: the track must still sound like Camel Groove, just not like
 * the previous press. */
static uint32_t vary_rng(uint32_t *s) { return melodic_rng(s); }
static int vary_pick(uint32_t *r, const uint8_t *tab, int n)
{
    return tab[vary_rng(r) % (uint32_t)n];
}
static int vary_range(uint32_t *r, int lo, int hi)   /* inclusive */
{
    return lo + (int)(vary_rng(r) % (uint32_t)(hi - lo + 1));
}
/* Cast algorithm version (see pattern.h): 0 draft, 1 live hybrid,
 * 2 pre-hybrid. ui.c sets it around recall derivation only;
 * generation is always the draft algorithm. The first 8 combos of
 * every style row below ARE the live table, in live order, so an
 * old pattern's combo index (draw & 7) lands on its own cast. */
static int cast_version;
void pattern_cast_version(int version)
{
    cast_version = version < 0 ? 0 : version > 5 ? 5 : version;
}
static const uint8_t cast_combos[8][16][3] = {
    {   /* acid */ {10,1,1},{8,2,7},{1,7,2},{10,0,1},{7,2,7},{5,1,7},{0,7,1},{9,3,2},
        {8,1,2},{0,2,1},{10,7,7},{1,0,7},{9,7,1},{5,3,1},{7,1,2},{8,0,2} },
    {   /* dub */ {9,8,1},{1,5,7},{0,8,7},{9,7,1},{7,5,1},{5,2,7},{0,7,7},{1,8,2},
        {9,2,1},{8,8,7},{0,5,1},{1,7,1},{7,8,1},{9,5,7},{5,8,1},{0,2,7} },
    {   /* energy (old saved patterns only) */ {10,0,2},{8,3,7},{10,1,2},{5,7,7},{10,6,2},{9,0,7},{1,2,2},{7,7,1},
        {10,2,7},{8,6,1},{0,0,2},{5,0,7},{9,3,2},{1,3,7},{7,0,2},{10,7,2} },
    {   /* ethnic: SYNTH 3 non-chord only */ {9,2,0},{8,5,3},{10,7,4},{0,3,0},{9,5,3},{8,2,4},{1,7,0},{10,6,3},
        {7,2,3},{5,7,0},{0,5,4},{9,6,4},{8,3,3},{1,5,0},{10,2,4},{7,7,3} },
    {   /* breakbeat aggressive: Prodigy 4 always */ {10,4,2},{8,4,7},{7,4,1},{5,4,2},{9,4,7},{8,4,2},{1,4,7},{0,4,2},
        {10,4,1},{7,4,7},{5,4,1},{9,4,2},{8,4,1},{0,4,7},{1,4,2},{10,4,7} },
    {   /* breakbeat soft */ {9,4,1},{8,4,7},{0,4,2},{7,4,7},{1,4,1},{8,4,2},{5,4,7},{0,4,1},
        {9,4,2},{7,4,1},{10,4,1},{1,4,7},{5,4,2},{0,4,7},{9,4,7},{8,4,1} },
    {   /* minimal: sub/round bass, dark short stab, pad behind */
        {1,8,1},{9,5,1},{0,8,7},{7,7,1},{8,5,7},{1,2,1},{9,8,7},{0,7,1},
        {7,5,1},{8,8,1},{1,7,7},{9,2,7},{0,5,1},{7,8,7},{8,7,1},{1,5,1} },
    {   /* modulation: sub S1, short/dark S2 answer, pad/chord S3
         * behind -- the 303 phrase + filter lane are the lead */
        {1,7,1},{9,8,7},{0,5,1},{7,2,7},{8,7,1},{1,8,7},{9,5,1},{0,2,1},
        {7,8,1},{8,5,7},{1,2,1},{9,7,7},{0,8,1},{7,5,7},{8,2,1},{1,7,7} }
};
/* Ethnic techno AUTO cast (0.2.39): the 0.2.26 draw order and ranges
 * (tempo 124-134, swing, form, Synth 3 knobs, Synth 1 cast, 303 pots,
 * kit character), with a techno cast only. Synth 2: VA Resonant
 * Stab (2) / Sub Square (5) / Detuned Lead (6) or FM Sub FM (5) /
 * FM Lead (6) -- never PLUCK, never the 0.2.37 Dub Stab (VA 8).
 * SYNTH 3 is a techno synthesizer bank (0.2.39) and ethnic draws only
 * TECHNO STAB (2) / ACID LEAD (0) / ACID LINE (3) / TECHNO PAD (1) /
 * CHORD STAB (7). Kompania silent (level 0): no guitar/string
 * accompaniment in ethnic techno; strings are kompania/rebetiko only.
 * The 303 pots keep the 0.2.26 sweet-acid caps, tune centred and
 * volume seated so the acid line is in front deterministically. */
static void auto_vary_ethnic(uint32_t seed, auto_vary_t *o, uint32_t r, int force_style)
{
    /* Matched cast combos (0.2.42): Synth 1 bass + Synth 2 stab +
     * SYNTH 3 pad/stab are drawn as one curated combination per
     * style, not three independent rolls that can clash -- a bright
     * stab (Hard Saw/Rave PWM) sits over a round/sub bass with the
     * pad behind it, a dark stab (Dub Stab/Sub Square) gets a
     * firmer bass and the chord stab filling the top, Short Pluck
     * pairs with a clean sub. All three synthesizers play on every
     * track (the Synth 2 figure itself is sometimes silent, drawn
     * in pattern_generate_techno). 8 combos per style, 32 in all.
     * Entry: {Synth 1 bass, Synth 2 VA, SYNTH 3}.
     * Synth 1: 0 Deep Round, 1 Pure Sub, 5 Pluck Bass, 7 Long Sub,
     * 8 Clean Sub, 9 Dub Round, 10 Analog Punch (never the harsh
     * Acid Bite/Rubber FM/Reese Drive/Dark Growl from AUTO).
     * Synth 2: 0 Hard Saw, 1 Acid Pulse, 2 Resonant Stab, 3 Rave
     * PWM, 5 Sub Square, 7 Short Pluck, 8 Dub Stab (dub only);
     * half-step gate + short releases keep even the high-sustain
     * ones a dry stab, no organ. SYNTH 3: 1 TECHNO PAD,
     * 2 TECHNO STAB, 7 CHORD STAB (bar-head layer, no rival line).
     * The combo index reuses the old SYNTH 3 draw and the old
     * Synth 1 / Synth 2 draws are still taken, so tempo, 303, kit
     * and every other cast draw stay bit-identical to 0.2.41. */
    static const uint8_t fm[3] = {2, 5, 2};      /* kept for draw shape, VA forced */
    int combo;
    (void)seed;
    {   /* 0.2.41 styles: acid 35 / dub 25 / energy 25 / ethnic 15.
         * DRAFT BREAKBEAT is its own genre (JAM white 9), forced
         * here; white 7 techno and its CG-T codes are untouched. */
        int roll = (int)(vary_rng(&r) % 100u);
        if (cast_version) {
            /* live algorithm exactly (old patterns recall as
             * saved): acid 30 / dub 25 / ethnic 20 / minimal 25 */
            o->style = (uint8_t)(roll < 30 ? TEC_ACID : roll < 55 ? TEC_DUB :
                                 roll < 75 ? TEC_ETHNIC : TEC_MINIMAL);
        } else {
            /* DRAFT3 five techno styles: acid 25 / dub 20 /
             * ethnic 15 / minimal 20 / modulation 20. Energy
             * stays removed; old saved energy patterns recall. */
            o->style = (uint8_t)(roll < 25 ? TEC_ACID : roll < 45 ? TEC_DUB :
                                 roll < 60 ? TEC_ETHNIC :
                                 roll < 80 ? TEC_MINIMAL : TEC_MODULATION);
        }
        if (force_style >= 0)
            o->style = (uint8_t)force_style;
    }
    o->tempo = (uint8_t)(o->style == TEC_MINIMAL ? vary_range(&r, 122, 128) :
                         o->style == TEC_DUB ? vary_range(&r, 118, 124) :
                         o->style == TEC_ENERGY ? vary_range(&r, 130, 136) :  /* cap: never psy-adjacent */
                         o->style == TEC_ETHNIC ? vary_range(&r, 124, 130) :
                         o->style == TEC_BREAK ? vary_range(&r, 132, 139) :
                         o->style == TEC_BREAK_SOFT ? vary_range(&r, 124, 131) :
                         o->style == TEC_MODULATION ? vary_range(&r, 124, 131) :
                                                  vary_range(&r, 126, 132));
    if (!cast_version && o->style == TEC_ACID) {
        /* DRAFT3: about one Acid generation in five runs hot,
         * 134-138 BPM (seed hash, no stream change; still never
         * psy-adjacent -- the phrase families carry it). */
        uint32_t th = (seed ^ 0xAC1D7E40u) * 2654435761u;
        th ^= th >> 16;
        if (th % 100u < 20u)
            o->tempo = (uint8_t)(134 + (th >> 8) % 5u);
    }
    o->swing = (uint8_t)vary_range(&r, 0, 4);   /* 0.2.41 techno grid */
    o->form = (uint8_t)(vary_rng(&r) & 3u);
    if (cast_version) {
        /* live algorithm exactly: the combo is this draw & 7, over
         * the first 8 combos (the live table) */
        combo = (int)(vary_rng(&r) & 7u);
    } else {
        (void)vary_rng(&r);   /* same draw count, stream unchanged */
        /* draft: 16 curated combos/style by seed hash, then
         * pattern_cast_track re-scores them against the track;
         * guardrails in table (techno VA, no strings; ethnic S3
         * non-chord; breakbeat Prodigy 4; minimal dark/clean) */
        uint32_t ch = (seed ^ 0xCA57u) * 2654435761u;
        ch ^= ch >> 16;
        combo = (int)(ch & 15u);
    }
    o->s3_preset = cast_combos[o->style][combo][2];
    o->s3_knob[0] = (uint8_t)vary_range(&r, 60, 98);   /* DRAFT8 wider electronic shaping */
    o->s3_knob[1] = (uint8_t)vary_range(&r, 30, 78);
    o->s3_knob[2] = (uint8_t)vary_range(&r, 22, 72);
    o->s3_knob[3] = (uint8_t)vary_range(&r, 8, 64);
    (void)vary_rng(&r);                        /* old Synth 1 draw, kept */
    o->s1_preset = cast_combos[o->style][combo][0];
    (void)fm;
    if (vary_rng(&r) % 100u < 70u) {
        (void)vary_rng(&r);                    /* old Synth 2 draw, kept */
    } else {
        (void)vary_rng(&r);
        (void)vary_rng(&r);
    }
    o->s2_engine = 0;                          /* VA stab only */
    o->s2_preset = cast_combos[o->style][combo][1];
    o->komp[0] = 0;                            /* kompania silent in ethnic */
    (void)vary_range(&r, 48, 76);              /* keep the 0.2.26 draw order */
    o->komp[1] = (uint8_t)(vary_rng(&r) & 1u);
    o->komp[2] = (uint8_t)vary_range(&r, 20, 60);
    o->komp[3] = (uint8_t)vary_range(&r, 52, 92);
    o->p303[0] = (uint8_t)vary_range(&r, 48, 86);      /* Cutoff */
    o->p303[1] = (uint8_t)vary_range(&r, 28, 68);      /* Reso */
    o->p303[2] = (uint8_t)vary_range(&r, 28, 64);      /* EnvMod */
    o->p303[3] = (uint8_t)vary_range(&r, 36, 78);      /* Decay */
    o->p303[4] = (uint8_t)vary_range(&r, 30, 64);      /* Accent */
    o->p303[5] = (uint8_t)(vary_rng(&r) % 100u < 30u); /* Wave: saw mostly */
    o->p303[6] = 64;                                   /* Tune centred */
    o->p303[7] = 104;                                  /* Volume seated */
    if (cast_version) {   /* live: RAT rare and low, as saved */
        if (vary_rng(&r) % 100u < 8u) {
            o->p303[9] = 2;
            o->p303[8] = (uint8_t)vary_range(&r, 4, 16);
        } else {
            o->p303[9] = 1;
            o->p303[8] = (uint8_t)vary_range(&r, 0, 30);
        }
    } else {
        (void)vary_rng(&r);
        o->p303[9] = 1;        /* Soft only: clean, no distortion */
        o->p303[8] = (uint8_t)vary_range(&r, 0, o->style == TEC_MINIMAL ? 8 : 16);
    }
    o->p303[10] = (uint8_t)vary_range(&r, 10, 48);     /* Slide */
    o->p303[11] = (uint8_t)vary_range(&r, 2, 30);      /* AccDec */
    o->kit[0] = (uint8_t)vary_range(&r, 28, 66);       /* BD tone */
    o->kit[1] = (uint8_t)vary_range(&r, 62, 112);      /* BD decay */
    o->kit[2] = (uint8_t)vary_range(&r, 52, 76);       /* BD tune */
    o->kit[3] = (uint8_t)vary_range(&r, 10, 46);       /* BD attack */
    o->kit[4] = (uint8_t)(vary_rng(&r) % 100u < 25u ? vary_range(&r, 6, 28) : 0);  /* BD drive */
    o->kit[5] = (uint8_t)vary_range(&r, 44, 88);       /* SD tone */
    o->kit[6] = (uint8_t)vary_range(&r, 62, 112);      /* SD snappy */
    o->kit[7] = (uint8_t)vary_range(&r, 76, 122);      /* SD decay */
    o->kit[8] = (uint8_t)vary_range(&r, 52, 78);       /* SD tune */
    o->kit[9] = (uint8_t)(vary_rng(&r) & 1u);          /* tom sound */
    o->kit[10] = (uint8_t)(vary_rng(&r) & 1u);         /* rim sound */
    o->kit[11] = (uint8_t)(vary_rng(&r) & 1u);         /* clap sound */
    o->kit[12] = (uint8_t)vary_range(&r, 50, 82);      /* CH tune */
    o->kit[13] = (uint8_t)vary_range(&r, 30, 68);      /* CH decay */
    o->kit[14] = (uint8_t)vary_range(&r, 52, 98);      /* OH decay */
    o->kit[15] = (uint8_t)vary_range(&r, 50, 80);      /* CB tune */
    o->kit[16] = (uint8_t)vary_range(&r, 92, 118);     /* kit accent */
    /* Synth 2 sends (0.2.42): drawn low and per track -- the fixed
     * reverb 14 / delay 28 seating gave every stab the same wet
     * guitar-like echo tail. Now mostly dry, dub a little wetter,
     * and one press in five completely dry. Drawn last, so no
     * other cast draw moves. */
    o->s2_rev = (uint8_t)(o->style == TEC_DUB ? vary_range(&r, 3, 10) :
                          o->style == TEC_ENERGY ? vary_range(&r, 0, 5) :
                          o->style == TEC_ETHNIC ? vary_range(&r, 0, 8) :
                                                   vary_range(&r, 0, 7));
    o->s2_dly = (uint8_t)(o->style == TEC_DUB ? vary_range(&r, 6, 18) :
                          o->style == TEC_ENERGY ? vary_range(&r, 0, 7) :
                                                   vary_range(&r, 2, 12));
    if (vary_rng(&r) % 100u < 20u) {
        o->s2_rev = 0;
        o->s2_dly = 0;
    }
    {   /* 303 echo drawn per track (Jiannis 2026-12-24: the fixed
         * delay 42 / reverb 14 seating gave every techno track --
         * modulation above all -- the same echo tail). Own hash
         * stream: no cast draw moves. Modulation runs wetter and
         * wider, dry-ish to spacious; other styles vary around the
         * old seating; breakbeat keeps its approved sends in ui.c. */
        uint32_t er2 = (seed ^ 0x303EC40u) * 2654435761u;
        er2 ^= er2 >> 16;
        if (o->style == TEC_MODULATION) {
            o->p303_dly = (uint8_t)(18u + er2 % 41u);        /* 18..58 */
            o->p303_rev = (uint8_t)(6u + (er2 >> 8) % 19u);  /* 6..24 */
        } else {
            o->p303_dly = (uint8_t)(28u + er2 % 25u);        /* 28..52 */
            o->p303_rev = (uint8_t)(8u + (er2 >> 8) % 13u);  /* 8..20 */
        }
    }
    {   /* DRAFT QUALITY Synth 2 shaping (Jiannis: preset + filters/
         * envelope/FX together per track, more sounds): the drawn
         * preset is shaped by style-aware offsets, so the same
         * Resonant Stab is dark/short on one track and bright/long
         * on the next. Sustain only ever eased down (no organ),
         * attack stays near zero except dub swells. Separate hash
         * stream: no cast draw above moves. */
        uint32_t sr2 = seed ^ 0x52F00Du;
        int dub = o->style == TEC_DUB, en = o->style == TEC_ENERGY;
        o->s2_shape[0] = (int8_t)(dub ? vary_range(&sr2, -30, 4) :
                                  en ? vary_range(&sr2, -6, 18) :
                                       vary_range(&sr2, -18, 14));   /* cutoff */
        o->s2_shape[1] = (int8_t)(cast_version ? vary_range(&sr2, -16, 20)
                                       : vary_range(&sr2, -14, 12)); /* reso */
        o->s2_shape[2] = (int8_t)(dub ? vary_range(&sr2, 0, 14) : 0);/* attack */
        o->s2_shape[3] = (int8_t)(dub ? vary_range(&sr2, 0, 30) :
                                       vary_range(&sr2, -8, 18));    /* decay */
        o->s2_shape[4] = (int8_t)vary_range(&sr2, -22, 6);           /* sustain down */
        o->s2_shape[5] = (int8_t)vary_range(&sr2, -4, 16);           /* release */
        o->s2_shape[6] = (int8_t)vary_range(&sr2, 0, 14);            /* detune up */
        o->s2_shape[7] = (int8_t)vary_range(&sr2, -16, 16);          /* pulse width */
        o->s2_pan = (int8_t)vary_range(&sr2, -14, 14);
        o->s2_filt = (int8_t)(cast_version ? vary_range(&sr2, -10, 10)
                                   : vary_range(&sr2, -8, 6)); /* DJ filter */
    }
    if (o->style == TEC_BREAK || o->style == TEC_BREAK_SOFT) {
        /* DRAFT BREAKBEAT cast: Synth 2 = E-Guitar pluck (preset 4).
         * s2_shape[0] carries the distortion drive offset over the
         * BODY pot (ui.c applies it for the guitar), shape[3] the
         * palm-mute DAMP offset. Aggressive: drive up, 303 pots
         * forward, kit accent/snappy up. Soft: drive down (cleaner
         * guitar), 303 seated, kit eased. Separate hash stream. */
        uint32_t br2 = seed ^ 0xB12EA57u;
        int soft = o->style == TEC_BREAK_SOFT;
        o->s2_engine = 2;
        o->s2_preset = 4;
        o->s2_shape[0] = (int8_t)(soft ? vary_range(&br2, -34, -16)
                                       : vary_range(&br2, 26, 46));
        o->s2_shape[3] = (int8_t)(soft ? vary_range(&br2, -18, -4)
                                       : vary_range(&br2, 4, 22));
        o->s2_rev = (uint8_t)vary_range(&br2, 0, soft ? 8 : 4);
        o->s2_dly = (uint8_t)vary_range(&br2, 0, soft ? 10 : 6);
        /* 303 seated BEHIND the guitar in both styles (it was
         * pushed forward and read as acid with guitar behind):
         * cutoff/reso/env/accent capped, volume down, no RAT. */
        if (o->p303[0] > (soft ? 44 : 54)) o->p303[0] = (uint8_t)(soft ? 44 : 54);
        if (o->p303[1] > (soft ? 30 : 40)) o->p303[1] = (uint8_t)(soft ? 30 : 40);
        if (o->p303[2] > (soft ? 34 : 44)) o->p303[2] = (uint8_t)(soft ? 34 : 44);
        if (o->p303[4] > (soft ? 34 : 44)) o->p303[4] = (uint8_t)(soft ? 34 : 44);
        o->p303[7] = (uint8_t)(soft ? 108 : 114);  /* v8: v4 303 level restored */
        /* v8: NO separate guitar. The electric character lives
         * inside the Synth 2 E-Guitar/Prodigy voice itself;
         * kompania stays silent here (komp[0] = 0 above). */
        o->p303[9] = 1;                            /* Soft drive only */
        if (o->p303[8] > 14) o->p303[8] = 14;
        if (!soft) {
            o->kit[4] = (uint8_t)vary_range(&br2, 10, 34);  /* BD drive */
            o->kit[6] = (uint8_t)vary_range(&br2, 78, 112); /* SD snappy */
            o->kit[16] = (uint8_t)vary_range(&br2, 104, 122); /* accent */
        } else {
            o->kit[16] = (uint8_t)vary_range(&br2, 92, 108);
        }
    }
    if (cast_version != 2) {   /* draft + live hybrid seating; pre-hybrid recall never */
        /* HYBRID CAST SEATING: the chosen sound brings
         * its shaping. SYNTH 3 knobs are seated per preset instead
         * of one random range for all (a PAD drawn bright/long and
         * a STAB drawn dark/short both bury the lane); bright
         * Synth 2 stabs are capped, dark ones lifted; the techno
         * 303 volume is seated forward. Approved presets only,
         * no new sounds; breakbeat Prodigy (Synth 2 preset 4,
         * its shape offsets and mixer 49/61 in ui.c) untouched,
         * breakbeat 303 volume untouched. Clamps only: no RNG
         * draw moves, so cast/tempo/kit stay as drawn. */
        static const uint8_t s3lo[8][4] = {
            {75,40,22,8},{48,18,45,8},{72,35,18,8},{70,35,22,8},
            {65,25,15,8},{60,30,22,8},{65,30,22,8},{65,25,18,8}};
        static const uint8_t s3hi[8][4] = {
            {98,78,60,48},{72,45,72,40},{98,65,45,48},{95,70,55,48},
            {90,60,50,40},{90,65,60,48},{92,65,55,48},{90,55,48,40}};
        int k;
        for (k = 0; k < 4; k++) {
            if (o->s3_knob[k] < s3lo[o->s3_preset][k])
                o->s3_knob[k] = s3lo[o->s3_preset][k];
            if (o->s3_knob[k] > s3hi[o->s3_preset][k])
                o->s3_knob[k] = s3hi[o->s3_preset][k];
        }
        if (o->style < TEC_BREAK || o->style == TEC_MINIMAL ||
            o->style == TEC_MODULATION) {
            if ((o->s2_preset == 0 || o->s2_preset == 3) &&
                o->s2_shape[0] > 6)
                o->s2_shape[0] = 6;         /* bright stab: cap cutoff */
            if ((o->s2_preset == 0 || o->s2_preset == 3) &&
                o->s2_shape[1] > 10)
                o->s2_shape[1] = 10;        /* and resonance */
            if ((o->s2_preset == 5 || o->s2_preset == 8) &&
                o->s2_shape[0] < -6)
                o->s2_shape[0] = -6;        /* dark stab: lift cutoff */
            if (o->s2_shape[4] > 0)
                o->s2_shape[4] = 0;         /* sustain never up: no organ */
            if (!cast_version) {  /* draft clean caps; live recall exact */
                if (o->s2_shape[0] > 10) o->s2_shape[0] = 10;
                if (o->s2_shape[1] > 12) o->s2_shape[1] = 12;
                if (o->p303[8] > 16) o->p303[8] = 16;
                o->p303[9] = 1;             /* Soft, clean, no RAT */
            }
            if (o->style == TEC_MINIMAL) {  /* minimal: darker, cleaner */
                if (o->s2_shape[0] > 0) o->s2_shape[0] = 0;
                if (o->p303[0] > 58) o->p303[0] = 58;
                if (o->p303[1] > 36) o->p303[1] = 36;
            }
            if (!cast_version) {
                /* DRAFT3 303 filter character per style (pots:
                 * cutoff/reso/envmod/decay/accent/slide; clamps
                 * only, no draw moves, voice untouched, drive
                 * Soft and low -- clean, no distortion):
                 * acid bright/biting, dub dark/long, ethnic mid,
                 * minimal darkest, modulation resonant around
                 * the lane's sweep. Breakbeat caps above stand. */
                static const uint8_t fw[5][6][2] = {
                    {{62,86},{44,68},{40,64},{42,78},{42,64},{24,48}}, /* acid */
                    {{34,54},{28,44},{28,44},{52,78},{30,46},{18,40}}, /* dub */
                    {{52,72},{36,56},{36,56},{40,68},{36,56},{16,42}}, /* ethnic */
                    {{30,50},{28,36},{28,40},{36,58},{30,44},{10,32}}, /* minimal */
                    {{52,66},{48,68},{34,52},{44,70},{38,58},{28,48}}  /* modulation */
                };
                static const uint8_t fidx[6] = {0, 1, 2, 3, 4, 10};
                /* the generic draw ranges above, remapped into
                 * the style window (a clamp alone could never
                 * seat dub below the generic cutoff floor) */
                static const uint8_t gen[6][2] = {
                    {48,86},{28,68},{28,64},{36,78},{30,64},{10,48}};
                int row = o->style == TEC_ACID ? 0 :
                          o->style == TEC_DUB ? 1 :
                          o->style == TEC_ETHNIC ? 2 :
                          o->style == TEC_MINIMAL ? 3 :
                          o->style == TEC_MODULATION ? 4 : -1;
                if (row >= 0) {
                    int k2;
                    for (k2 = 0; k2 < 6; k2++) {
                        uint8_t *pot = &o->p303[fidx[k2]];
                        int v = *pot;
                        if (v < gen[k2][0]) v = gen[k2][0];
                        if (v > gen[k2][1]) v = gen[k2][1];
                        *pot = (uint8_t)(fw[row][k2][0] +
                            (v - gen[k2][0]) *
                            (fw[row][k2][1] - fw[row][k2][0]) /
                            (gen[k2][1] - gen[k2][0]));
                    }
                    if (o->p303[8] > 12) o->p303[8] = 12;
                }
                if (o->style == TEC_MINIMAL) {  /* dry answers */
                    if (o->s2_rev > 4) o->s2_rev = 4;
                    if (o->s2_dly > 6) o->s2_dly = 6;
                }
                if (o->style == TEC_MODULATION) {  /* audible space, varied */
                    if (o->s2_rev < 3) o->s2_rev = 3;
                    if (o->s2_rev > 10) o->s2_rev = 10;
                    if (o->s2_dly < 4) o->s2_dly = 4;
                    if (o->s2_dly > 16) o->s2_dly = 16;
                }
            }
            o->p303[7] = 112;               /* 303 forward in techno */
            o->p303[6] = 64;                /* tune centred, in tune */
        }
    }
}


const char *const WORLD_NAMES[NWORLD] = {"PIRAEUS", "SMYRNA", "ZEIBEKIKO DUB", "HASAPIKO ACID"};
uint8_t pattern_world_dromos(int world)
{
    static const uint8_t d[NWORLD] = {6, 8, 7, 9}; /* HIJ RAST OUSAK SABAH */
    return d[world < 0 ? 0 : world >= NWORLD ? NWORLD - 1 : world];
}
void pattern_world_apply(auto_vary_t *v, int world, uint32_t seed)
{
    /* "WORL": separate stream, cast draws untouched. DRAFT variety
     * (seeds.md sec.9 B): hash-mixed -- raw xorshift low bits made
     * SMYRNA tempo even-only (116/118/120, never 117/119/121). */
    uint32_t r = (seed ^ 0x574F524Cu) * 2654435761u;
    r ^= r >> 16;
    if (!v) return;
    if (world < 0) world = 0;
    if (world >= NWORLD) world = NWORLD - 1;
    v->world = (uint8_t)world;
    /* TWO TURNTABLES (cast 5): the world seats the GREEK channel
     * only (tempo sync, density, swing, kompania). The techno
     * deck's cast -- Synth 1/3 presets and knobs, 303 pots, kit --
     * is saved here and restored below, so no world can re-voice
     * the techno record. Cast 4 and older keep live behaviour. */
    {
        uint8_t s1 = v->s1_preset, s3 = v->s3_preset;
        uint8_t s3k[4], p303[12], kit[17];
        int i;
        for (i = 0; i < 4; i++) s3k[i] = v->s3_knob[i];
        for (i = 0; i < 12; i++) p303[i] = v->p303[i];
        for (i = 0; i < 17; i++) kit[i] = v->kit[i];
        (void)s1; (void)s3; (void)s3k; (void)p303; (void)kit;
    switch (world) {
    case 0: /* PIRAEUS: today's approved seating, named */
        v->tempo = (uint8_t)(cast_version >= 3 ? vary_range(&r, 118, 124)  /* remix slower (Jiannis 2026-12-22) */
                                               : vary_range(&r, 124, 128));
        v->density = (uint8_t)vary_range(&r, 62, 70);
        if (v->swing > 10) v->swing = 10;       /* straight, driving */
        v->komp[1] = (uint8_t)(vary_rng(&r) % 100u < 85u); /* baglamas-led */
        if (v->komp[2] < 30) v->komp[2] = 30;
        break;
    case 1: /* SMYRNA: brighter, sparser, pluck behind (PAD is a minor
               stack: it rubs Rast's major third), kompania lighter */
        v->tempo = (uint8_t)(cast_version >= 3 ? vary_range(&r, 112, 118)
                                               : vary_range(&r, 116, 121));
        v->density = (uint8_t)vary_range(&r, 46, 56);
        v->s3_preset = 4;                       /* TECHNO PLUCK */
        v->swing = (uint8_t)vary_range(&r, 6, 16);
        v->komp[3] = (uint8_t)vary_range(&r, 70, 95);   /* ringing damp */
        v->komp[1] = (uint8_t)(vary_rng(&r) % 100u < 30u); /* guitar answers */
        if (v->komp[0] > 58) v->komp[0] = 58;
        break;
    case 2: /* ZEIBEKIKO DUB: slow, sparse, deep bass */
        v->tempo = (uint8_t)(cast_version >= 3 ? vary_range(&r, 106, 112)
                                               : vary_range(&r, 110, 116));
        v->density = (uint8_t)vary_range(&r, 40, 50);
        v->s1_preset = 1;                       /* Pure Sub */
        v->s3_preset = 1;                       /* PAD ok: Ousak minor */
        v->swing = (uint8_t)vary_range(&r, 10, 24);   /* dub lean */
        v->kit[1] = (uint8_t)vary_range(&r, 90, 120); /* long kick */
        v->kit[7] = (uint8_t)vary_range(&r, 90, 122); /* long snare tail */
        v->komp[1] = (uint8_t)(vary_rng(&r) % 100u < 30u); /* guitar, sparse */
        if (v->komp[0] > 52) v->komp[0] = 52;
        if (v->komp[2] > 32) v->komp[2] = 32;   /* sparse chops */
        break;
    default: /* HASAPIKO ACID: fast, dense, 303 pots forward (caps kept) */
        v->tempo = (uint8_t)(cast_version >= 3 ? vary_range(&r, 124, 127)  /* max 127 (Jiannis 2026-12-23) */
                                               : vary_range(&r, 132, 140));
        v->density = (uint8_t)vary_range(&r, 80, 92);
        v->swing = 0;                           /* hasapiko push: straight */
        v->kit[16] = (uint8_t)vary_range(&r, 104, 122); /* kit accent up */
        if (v->p303[1] < 44) v->p303[1] = 44;   /* reso, within reb cap 56 */
        if (v->p303[2] < 40) v->p303[2] = 40;   /* envmod, within cap 52 */
        if (v->komp[2] < 44) v->komp[2] = 44;   /* busy chops */
        break;
    }
    if (cast_version >= 3) {   /* remix recipe caps over every world */
        if (v->s3_preset == 4) v->s3_preset = 3; /* no TECHNO PLUCK */
        v->komp[1] = 1;                          /* baglamas kompania: Greek, not Mexican guitar (Jiannis 2026-12-23) */
        if (v->komp[0] < 48) v->komp[0] = 48;
        if (v->komp[0] > 56) v->komp[0] = 56;
        if (v->komp[2] < 20) v->komp[2] = 20;
        if (v->komp[2] > 28) v->komp[2] = 28;
    }
    if (cast_version == 4) {   /* TECHNO2: real techno SYNTH 3 voice per world;
                                * Greek bouzouki/kompania/swing/density
                                * exactly as live 0.2.68 (Jiannis:
                                * Greek untouched, rest techno) */
        static const uint8_t s3_t2[8] = {3, 5, 6, 3, 3, 5, 6, 5}; /* dark only, no stab/piano */
        v->s3_preset = (uint8_t)vary_pick(&r, s3_t2, 8);
        if (world == 2) {      /* dub world: bass variety, not always sub */
            static const uint8_t s1_dub[4] = {1, 9, 9, 8}; /* Dark Growl(6) banned: bell */
            v->s1_preset = (uint8_t)vary_pick(&r, s1_dub, 4);
        }
        if (world == 3 && v->p303[1] < 52) v->p303[1] = 52; /* hasapiko acid forward */
    }
        if (cast_version == 5) {
            int i;
            v->s1_preset = s1; v->s3_preset = s3;
            for (i = 0; i < 4; i++) v->s3_knob[i] = s3k[i];
            for (i = 0; i < 12; i++) v->p303[i] = p303[i];
            for (i = 0; i < 17; i++) v->kit[i] = kit[i];
            if (v->tempo > 127) v->tempo = 127;  /* max 127, every world */
        }
    }
}

void pattern_auto_vary(uint32_t seed, int techno, auto_vary_t *o)
{
    static const uint8_t roots[12] = {2, 7, 9, 4, 5, 0, 11, 1, 6, 8, 3, 10}; /* DRAFT: all 12 roots (C#/F#/Ab added, duplicates out) */
    /* AUTO balance (0.2.25): the cast is deliberately smooth. The master
     * never clipped (measured peak ~0.40, 0% clip); what sounded harsh
     * was individual parts jumping out -- FM-bell basses, metallic/rave
     * Synth 2, wide-open SYNTH 3 / 303 resonance. So AUTO only draws
     * clean/round basses and mild lead/stab voices; the harsh presets
     * stay in the banks for hand-picking. Variety still comes from
     * tempo, root, kit, groove, form and the pattern itself. */
    static const uint8_t s3_reb[8] = {4, 4, 1, 3, 4, 1, 3, 4};        /* draft reb S3 behind strings */
    static const uint8_t s3_remix[8] = {3, 3, 1, 3, 3, 1, 3, 3};      /* remix: pad/acid-line, no TECHNO PLUCK */
    static const uint8_t s3_reb_old[6] = {4, 4, 1, 4, 3, 1};        /* live table, old recall */
    /* Synth 1: Analog Punch/Clean Sub/Dub Round/Deep Round/Pure Sub/
     * Long Sub/Pluck Bass only -- never Acid Bite(2), Reese Drive(4),
     * Dark Growl(6) or Rubber FM(3) from AUTO. */
    static const uint8_t s1_cast[10] = {10, 8, 9, 0, 8, 9, 1, 7, 5, 10};
    static const uint8_t pluck_reb[16] = {0,0,0,0,0,0,0,0,0,0,1,1,1,1,2,2}; /* draft bouzouki 62.5/tzouras 25/baglamas 12.5 */
    static const uint8_t pluck_reb_old[8] = {0,0,0,0,0,0,0,1};      /* live bouzouki 87.5/tzouras 12.5 */
    uint32_t r = seed ^ (techno ? 0x51ED270Bu : 0x9E3779B9u);
    int i;
    if (!o)
        return;
    o->root = (uint8_t)vary_pick(&r, roots, 12);
    o->style = 0;
    o->world = 0; o->dromos = 6; o->density = 62;
    if (techno) {                              /* ethnic techno: its own cast (0.2.38);
                                                * the rebetiko draws below are untouched */
        auto_vary_ethnic(seed, o, r, -1);
        return;
    }
    o->tempo = (uint8_t)(cast_version >= 3 ? vary_range(&r, 116, 124)  /* remix base; world table overrides */
                                           : vary_range(&r, 120, 128));
    o->swing = (uint8_t)(vary_rng(&r) % 4u == 0 ? vary_range(&r, 8, 22) : vary_range(&r, 0, 8));
    o->form = (uint8_t)(vary_rng(&r) & 3u);
    o->s3_preset = (uint8_t)(cast_version >= 3 ? vary_pick(&r, s3_remix, 8)
                             : cast_version ? vary_pick(&r, s3_reb_old, 6)
                                          : vary_pick(&r, s3_reb, 8));
    o->s3_knob[0] = (uint8_t)(techno ? vary_range(&r, 48, 82) : vary_range(&r, 38, 72)); /* reb S3 behind strings */
    o->s3_knob[1] = (uint8_t)(techno ? vary_range(&r, 18, 58) : vary_range(&r, 12, 52));
    o->s3_knob[2] = (uint8_t)vary_range(&r, 30, 68);   /* ENV    (was 38-92) */
    o->s3_knob[3] = (uint8_t)vary_range(&r, 12, 52);   /* MOD    (was 25-90) */
    o->s1_preset = (uint8_t)vary_pick(&r, s1_cast, 10);
    /* rebetiko: the strings lead (ethnic techno returned above) */
    o->s2_engine = 2;
    o->s2_preset = (uint8_t)(cast_version == 1 || cast_version == 2
                                          ? vary_pick(&r, pluck_reb_old, 8)
                                          : vary_pick(&r, pluck_reb, 16));
    if (cast_version >= 3)
        o->s2_preset = 0;   /* remix: bouzouki always (draw kept) */
    if (o->s2_preset > 3) o->s2_preset = 0;  /* rebetiko strings only, never E-Guitar */
    o->komp[0] = (uint8_t)(cast_version >= 3 ? vary_range(&r, 48, 56)
                                             : vary_range(&r, 48, 76));
    o->komp[1] = (uint8_t)(vary_rng(&r) % 100u < (techno ? 50u : 75u)); /* reb kompania baglamas 75% */
    if (cast_version >= 3)
        o->komp[1] = 1;   /* baglamas kompania behind bouzouki (draw kept) */
    o->komp[2] = (uint8_t)(cast_version >= 3 ? vary_range(&r, 20, 28)
                                             : vary_range(&r, 20, 44));
    o->komp[3] = (uint8_t)vary_range(&r, 52, 92);      /* damp */
    /* 303: sweet and seated in the mix (0.2.25 caps; was reso to 92,
     * accent to 88, RAT 22% -- the line jumped out over the strings) */
    o->p303[0] = (uint8_t)(techno ? vary_range(&r, 48, 86) : vary_range(&r, 42, 80)); /* reb 303 seated */
    o->p303[1] = (uint8_t)(techno ? vary_range(&r, 28, 68) : vary_range(&r, 22, 56));  /* Reso */
    o->p303[2] = (uint8_t)vary_range(&r, 28, 64);      /* EnvMod */
    o->p303[3] = (uint8_t)vary_range(&r, 36, 78);      /* Decay */
    o->p303[4] = (uint8_t)(techno ? vary_range(&r, 30, 64) : vary_range(&r, 24, 58)); /* Accent */
    o->p303[5] = (uint8_t)(vary_rng(&r) % 100u < (techno ? 30u : 15u)); /* Wave: saw mostly */
    o->p303[6] = 64;                                   /* Tune: centred, in tune with strings (0.2.35) */
    o->p303[7] = 104;                                  /* Volume: deterministic AUTO level */
    if (cast_version == 1 || cast_version == 2) {   /* live drive draw */
        if (vary_rng(&r) % 100u < 3u) {
            o->p303[9] = 2;
            o->p303[8] = (uint8_t)vary_range(&r, 4, 16);
        } else {
            o->p303[9] = 1;
            o->p303[8] = (uint8_t)vary_range(&r, 0, 30);
        }
    } else {
        (void)vary_rng(&r);
        o->p303[9] = 1;        /* Soft only, clean */
        o->p303[8] = (uint8_t)vary_range(&r, 0, 12);
    }
    o->p303[10] = (uint8_t)vary_range(&r, 10, 48);     /* Slide */
    o->p303[11] = (uint8_t)vary_range(&r, 2, 30);      /* AccDec */
    o->kit[0] = (uint8_t)vary_range(&r, 28, 66);       /* BD tone */
    o->kit[1] = (uint8_t)vary_range(&r, 62, 112);      /* BD decay */
    o->kit[2] = (uint8_t)vary_range(&r, 52, 76);       /* BD tune */
    o->kit[3] = (uint8_t)vary_range(&r, 10, 46);       /* BD attack */
    o->kit[4] = (uint8_t)(vary_rng(&r) % 100u < 25u ? vary_range(&r, 6, 28) : 0);  /* BD drive, gentler (0.2.25) */
    o->kit[5] = (uint8_t)vary_range(&r, 44, 88);       /* SD tone */
    o->kit[6] = (uint8_t)vary_range(&r, 62, 112);      /* SD snappy */
    o->kit[7] = (uint8_t)vary_range(&r, 76, 122);      /* SD decay */
    o->kit[8] = (uint8_t)vary_range(&r, 52, 78);       /* SD tune */
    o->kit[9] = (uint8_t)(vary_rng(&r) & 1u);          /* tom sound */
    o->kit[10] = (uint8_t)(vary_rng(&r) & 1u);         /* rim sound */
    o->kit[11] = (uint8_t)(vary_rng(&r) & 1u);         /* clap sound */
    if (cast_version >= 3)
        o->kit[9] = o->kit[10] = o->kit[11] = 0; /* TOM/RIM/CLAP, never CONGA/CLAVE/MARAC */
    o->kit[12] = (uint8_t)vary_range(&r, 50, 82);      /* CH tune */
    o->kit[13] = (uint8_t)vary_range(&r, 30, 68);      /* CH decay */
    o->kit[14] = (uint8_t)vary_range(&r, 52, 98);      /* OH decay */
    o->kit[15] = (uint8_t)vary_range(&r, 50, 80);      /* CB tune */
    o->kit[16] = (uint8_t)vary_range(&r, 92, 118);     /* kit accent, capped (0.2.25) */
    if (cast_version >= 4) {   /* TECHNO2 / TWO-DECK cast (Jiannis 2026-12-23):
                                * the remix cast was seated so smooth
                                * that every track sounded the same --
                                * sub bass, pad/acid-line, 303 behind.
                                * Separate hash stream: every draw
                                * above stays, only the seating widens
                                * to real techno voices. Bouzouki and
                                * its shape are untouched. */
        /* serious dark techno (Jiannis 2026-12-23: not happy/whatever):
         * dark basses (Deep/Dark Growl/Dub/Reese/Sub), SYNTH 3 mostly
         * acid-line/rolling/techno-bass/stab, acid lead rare */
        /* SERIOUS TECHNO (Jiannis 2026-12-23): bouzouki channel is
         * the only Greek/kompania voice; every other channel is
         * serious dark techno, so muting bouzouki leaves pure
         * techno. No ACID LEAD hoover / PAD / PLUCK / CHORD STAB
         * (trumpet/sax/Casio read), no bright bass (Reese/Analog
         * Punch/Acid Bite/Rubber/Pluck). SYNTH 3 dark short only,
         * seated low: cutoff knob 22-40 + ENV 16-38 puts the stab
         * filter around 300-500 Hz, short env, mid focus. */
        static const uint8_t s1_t2[10] = {9, 10, 8, 9, 0, 10, 9, 8, 9, 0}; /* Dub/Analog Punch/Clean Sub/Deep: audible minimal; Dark Growl(6)+Long Sub(7) banned */
        static const uint8_t s3_t2[8] = {3, 5, 6, 3, 3, 5, 6, 5};
        uint32_t tr = (seed ^ 0x7EC420u) * 2654435761u;
        tr ^= tr >> 16;
        o->s1_preset = (uint8_t)vary_pick(&tr, s1_t2, 10);
        o->s3_preset = (uint8_t)vary_pick(&tr, s3_t2, 8);
        o->s3_knob[0] = (uint8_t)vary_range(&tr, 22, 40);  /* CUTOFF low: stab ~300-500 Hz */
        o->s3_knob[1] = (uint8_t)vary_range(&tr, 24, 44);  /* RESO 20-30% region */
        o->s3_knob[2] = (uint8_t)vary_range(&tr, 16, 38);  /* ENV short */
        o->s3_knob[3] = (uint8_t)vary_range(&tr, 8, 36);   /* MOD low bite */
        o->p303[0] = (uint8_t)vary_range(&tr, 38, 62);     /* 303 dark; acid role lifted in cast */
        o->p303[1] = (uint8_t)vary_range(&tr, 26, 52);
        o->p303[2] = (uint8_t)vary_range(&tr, 28, 58);
        o->p303[3] = (uint8_t)vary_range(&tr, 34, 68);
        o->p303[4] = (uint8_t)vary_range(&tr, 30, 60);
        o->p303[5] = (uint8_t)(vary_rng(&tr) % 100u < 40u);
        o->p303[8] = (uint8_t)vary_range(&tr, 0, 14);      /* soft drive, low */
        o->p303[10] = (uint8_t)vary_range(&tr, 10, 40);    /* slide */
        o->kit[0] = (uint8_t)vary_range(&tr, 34, 78);      /* BD tone wider */
        o->kit[1] = (uint8_t)vary_range(&tr, 70, 122);     /* BD decay */
        o->kit[3] = (uint8_t)vary_range(&tr, 18, 58);      /* BD attack */
        o->kit[4] = (uint8_t)(vary_rng(&tr) % 100u < 45u
                                  ? vary_range(&tr, 8, 34) : 0);
        o->kit[6] = (uint8_t)vary_range(&tr, 72, 120);     /* SD snappy */
        o->kit[12] = (uint8_t)vary_range(&tr, 36, 72);     /* CH tune dark */
        o->kit[13] = (uint8_t)vary_range(&tr, 24, 76);     /* CH decay */
        o->kit[14] = (uint8_t)vary_range(&tr, 58, 108);    /* OH decay */
        o->kit[16] = (uint8_t)vary_range(&tr, 100, 124);   /* kit accent */
    }
    {   /* DRAFT WORLDS: random world + random dromos on every AUTO
         * techno-rebetiko press (Jiannis 2026-12-16: not always the
         * same kind). Separate hash stream: every cast draw above
         * stays bit-identical; only tempo/density/world seating and
         * the dromos change. Dromos 6..10 = HIJ/OUSAK/RAST/SABAH/HIJKAR. */
        /* DRAFT variety (seeds.md sec.9 B): hash-mixed -- the raw
         * stream's low bits locked root<->world (12/48 cells only:
         * E/Bb always DUB, Eb/B always HASAPIKO, C always PIRAEUS). */
        uint32_t wr = (seed ^ 0xD20A05u) * 2654435761u;
        int world;
        wr ^= wr >> 16;
        world = (int)(vary_rng(&wr) % NWORLD);
        (void)vary_rng(&wr);   /* draw kept: cast stream unchanged */
        /* World selection clarity (Jiannis 2026-12-24): a world always
         * plays its own dromos -- PIRAEUS Hijaz, SMYRNA Rast, ZEIBEKIKO
         * DUB Ousak, HASAPIKO Sabah. The old independent dromos draw
         * made PIRAEUS RAST / SMYRNA HIJ banners that read as the
         * worlds being mixed up. HIJKAR stays a manual SCALE choice. */
        o->dromos = pattern_world_dromos(world);
        pattern_world_apply(o, world, seed);
        /* minor PAD stack rubs major-third dromoi (HIJ/RAST/HIJKAR):
         * swap to TECHNO PLUCK there; OUSAK/SABAH keep the pad */
        if (o->s3_preset == 1 &&
            (o->dromos == 6 || o->dromos == 8 || o->dromos == 10))
            o->s3_preset = cast_version >= 3 ? 3 : 4;
    }
    {   /* DRAFT QUALITY: rebetiko strings FX shaping per song --
         * reverb/delay sends drawn around the praised seating
         * instead of fixed 14/40 every track */
        uint32_t fr = seed ^ 0xF17E5u;
        o->s2_rev = (uint8_t)vary_range(&fr, 2, 8);
        o->s2_dly = (uint8_t)vary_range(&fr, 0, 6);  /* draft7 dry bouzouki: no audible echo while playing */
        o->s2_pan = (int8_t)(cast_version == 1 || cast_version == 2
                                          ? vary_range(&fr, -8, 8)
                                          : vary_range(&fr, -10, 10));
        o->s2_filt = (int8_t)(cast_version == 1 || cast_version == 2
                                          ? 0 : vary_range(&fr, -6, 4));
        for (i = 0; i < 8; i++)
            o->s2_shape[i] = 0;
        if (cast_version >= 4) {   /* achieved bouzouki sound exact: pan 54, no DJ filter offset */
            o->s2_pan = 0;
            o->s2_filt = 0;
        }
        if (cast_version != 1 && cast_version != 2 &&
            (o->s2_preset == 1 || o->s2_preset == 2)) {
            /* tzouras/baglamas shaped; bouzouki 0 approved, untouched */
            o->s2_shape[0] = (int8_t)vary_range(&fr, -10, 10);
            o->s2_shape[1] = (int8_t)vary_range(&fr, -8, 12);
            o->s2_shape[3] = (int8_t)vary_range(&fr, -10, 10);
        }
    }
    (void)i;
}

void pattern_auto_vary_break(uint32_t seed, auto_vary_t *o)
{
    static const uint8_t roots[12] = {2, 7, 9, 4, 5, 0, 11, 1, 6, 8, 3, 10};
    uint32_t r = seed ^ 0x51ED270Bu;
    uint32_t hr = (seed ^ 0xB12EA57u) * 2654435761u;
    int soft;
    if (!o)
        return;
    hr ^= hr >> 16;
    soft = (hr % 100u) < 40u;          /* ~40% soft, 60% aggressive */
    o->root = (uint8_t)vary_pick(&r, roots, 12);
    o->style = 0;
    o->world = 0; o->dromos = 6; o->density = 62;
    auto_vary_ethnic(seed, o, r, soft ? TEC_BREAK_SOFT : TEC_BREAK);
}

/* DRAFT pattern-cast: same draws as pattern_auto_vary(seed, 1) /
 * pattern_auto_vary_break, but the style is the pattern's stored one,
 * so recalling a saved breakbeat can never draw a techno cast (and a
 * saved soft breakbeat keeps its soft seating, Prodigy 61 not 49). */
void pattern_auto_vary_style(uint32_t seed, int style, auto_vary_t *o)
{
    static const uint8_t roots[12] = {2, 7, 9, 4, 5, 0, 11, 1, 6, 8, 3, 10};
    uint32_t r = seed ^ 0x51ED270Bu;
    if (!o)
        return;
    if (style < 0 || style >= NTEC_STYLE)
        style = TEC_ACID;
    o->root = (uint8_t)vary_pick(&r, roots, 12);
    o->style = 0;
    o->world = 0; o->dromos = 6; o->density = 62;
    auto_vary_ethnic(seed, o, r, style);
}

/* DRAFT pattern-cast: see pattern.h. Generation seats the random
 * world inside pattern_auto_vary, then (forced-world press only)
 * pattern_world_apply over it; recall repeats exactly that. */
void pattern_auto_vary_world(uint32_t seed, int world, auto_vary_t *o)
{
    if (!o)
        return;
    pattern_auto_vary(seed, 0, o);
    if (world >= 0 && world < NWORLD && o->world != (uint8_t)world)
        pattern_world_apply(o, world, seed);
    if (world >= 0 && world < NWORLD)
        o->dromos = pattern_world_dromos(world);   /* forced world: its dromos */
}

/* Track-aware cast scoring (ChatGPT 15, draft only). Features come
 * from the STORED lanes (techno: drums/Synth1 steps 16-31, 303/
 * Synth2/SYNTH3 steps 32-63; rebetiko: theme+answer steps 18-47),
 * never the section window, so generation and recall of the same
 * draft-born pattern score identically. Dense / high / busy tracks
 * get darker, shorter casts; sparse / low tracks may shine. The
 * seed is only a tie-break jitter, so variety survives. */
static int cast_feat(const pattern_t *p, int techno, int *density,
                     int *reg, int *move, int *drum_e)
{
    int i, n = 0, nreg = 0, sum = 0, mv = 0, pv = -1, hits = 0;
    if (techno) {
        int row;
        for (row = 0; row < NDRUM; row++)
            for (i = 16; i < 32; i++)
                if (sm_get(p->drum[0].hit[row], i))
                    hits++;
        for (i = 32; i < 64; i++) {
            if (bstep_gate(&p->bass[0].step[i]) == G_NOTE) {
                int nt = p->bass[0].step[i].note;
                n++; nreg++; sum += nt;
                if (pv >= 0) mv += nt > pv ? nt - pv : pv - nt;
                pv = nt;
            }
            if (bstep_gate(&p->bass[2].step[i]) == G_NOTE)
                n++;
        }
        *density = n;                    /* of 64 possible */
        *drum_e = hits;                  /* stored groove hits */
    } else {
        for (i = 18; i < 48; i++) {
            if (bstep_gate(&p->bass[2].step[i]) == G_NOTE) {
                int nt = p->bass[2].step[i].note;
                n++; nreg++; sum += nt;
                if (pv >= 0) mv += nt > pv ? nt - pv : pv - nt;
                pv = nt;
            }
        }
        *density = n * 2;                /* scale to techno-ish */
        *drum_e = 40;                    /* zeibekiko groove: fixed */
    }
    *reg = nreg ? sum / nreg : 54;
    *move = mv;
    return n;
}
void pattern_cast_track(const pattern_t *p, auto_vary_t *v, int techno,
                        uint32_t seed)
{
    int density, reg, move, drum_e, c, best = -100000, best_c = -1;
    /* brightness/firmness character per preset (0 dark .. 3 bright) */
    static const int8_t s1_ch[11] = {1,0,-1,-1,-1,2,-1,0,1,1,2};
    static const int8_t s2_ch[9] = {3,2,1,3,0,0,2,1,0};  /* VA; 4=Prodigy */
    static const int8_t s3_ch[8] = {2,0,1,2,1,1,1,1};
    if (!p || !v || cast_version == 1 || cast_version == 2)
        return;                          /* old patterns: untouched */
    cast_feat(p, techno, &density, &reg, &move, &drum_e);
    if (!techno) {
        /* rebetiko: strings only, never an electronic lead.
         * DRAFT3 movement input: the theme+answer movement the
         * generator (or the player's seed notes) actually wrote
         * chooses the string cast -- a busy, leaping theme keeps
         * the approved bouzouki in front with the kompania
         * chopping less behind it; a sparse, still theme may hand
         * the lead to tzouras/baglamas with livelier chops.
         * World seating (SYNTH3/Synth1) is not undone here. */
        int sparse = density <= 28 && reg <= 63;
        int busy = density >= 34 || reg >= 68 || move >= 48;
        uint32_t h = (seed ^ 0x57A1u) * 2654435761u;
        h ^= h >> 16;
        if (busy)
            v->s2_preset = 0;            /* bouzouki carries it */
        else if (sparse && move <= 33 && (h % 100u) < 65u)
            v->s2_preset = (uint8_t)((h >> 8) % 3u == 0 ? 2 : 1);
        else if (move <= 26 && (h % 100u) < 40u)
            v->s2_preset = 1;            /* still theme: tzouras */
        if (v->s2_preset == 0) {         /* approved sound untouched */
            int k;
            for (k = 0; k < 8; k++)
                v->s2_shape[k] = 0;
        }
        /* kompania follows the movement too: busy melody, fewer
         * chops and guitar behind; still melody, baglamas chops
         * may lift (inside the drawn caps) */
        if (busy) {
            if (v->komp[2] > 30) v->komp[2] = 30;
            v->komp[1] = 0;              /* kithara behind */
            if (v->s3_knob[0] > 56) v->s3_knob[0] = 56;
        } else if (sparse && move <= 33) {
            v->komp[1] = 1;              /* baglamas chops */
            if (v->komp[2] < 32) v->komp[2] = 32;
            if (v->komp[2] > 44) v->komp[2] = 44;
        }
        if (density >= 34 && v->s2_filt > 0)
            v->s2_filt = 0;              /* clean, no extra edge */
        if (cast_version >= 3) {         /* remix recipe, final word */
            int k;
            v->s2_preset = 0;            /* bouzouki, approved shape */
            for (k = 0; k < 8; k++)
                v->s2_shape[k] = 0;
            v->komp[1] = 1;              /* baglamas, final word */
            if (v->komp[0] < 48) v->komp[0] = 48;
            if (v->komp[0] > 56) v->komp[0] = 56;
            if (v->komp[2] < 20) v->komp[2] = 20;
            if (v->komp[2] > 28) v->komp[2] = 28;
            if (v->s3_preset == 4) v->s3_preset = 3;
            v->kit[9] = v->kit[10] = v->kit[11] = 0;
            if (cast_version >= 4) {  /* TECHNO2 / TWO-DECK final word */
                /* 303 role pots (Jiannis: not acid in every track).
                 * Acid keeps the forward pots; bass/soft/sparse seat
                 * the 303 dark and round, whatever world drew. */
                int role = pattern_reb_303_role(p);
                if (role == REB_303_BASS) {
                    /* acid-bass: squelch low, short decay, no sustain
                     * trumpet; heard as techno bass */
                    v->p303[0] = 56; v->p303[1] = 42; v->p303[2] = 50;
                    v->p303[3] = 30; v->p303[4] = 44; v->p303[8] = 6; v->p303[10] = 14;
                    v->s1_preset = 1;  /* Pure Sub under the 303 bass */
                } else if (role == REB_303_SOFT) {
                    /* rolling dark acid */
                    v->p303[0] = 62; v->p303[1] = 46; v->p303[2] = 54;
                    v->p303[3] = 34; v->p303[4] = 48; v->p303[8] = 6; v->p303[10] = 18;
                } else if (role == REB_303_SPARSE) {
                    v->p303[0] = 66; v->p303[1] = 52; v->p303[2] = 56;
                    v->p303[3] = 38; v->p303[4] = 52; v->p303[8] = 8; v->p303[10] = 24;
                } else {
                    /* REAL ACID (Jiannis 2026-12-23): restore the
                     * biting 303 heard sometimes in techno tracks.
                     * High reso/envmod/accent, SHORT decay so it
                     * squelches instead of sustaining like a trumpet,
                     * saw, soft drive. */
                    v->p303[0] = 68; v->p303[1] = 54; v->p303[2] = 60;
                    v->p303[3] = 44; v->p303[4] = 58; v->p303[5] = 0;
                    v->p303[8] = 8; v->p303[9] = 1; v->p303[10] = 28;
                    v->p303[11] = 18;
                }
                /* SERIOUS TECHNO final word: dark short SYNTH 3
                 * only (2 stab / 3 acid-line / 5 rolling / 6
                 * techno-bass); ACID LEAD hoover, PAD, PLUCK and
                 * CHORD STAB never seat here. Knobs clamped low
                 * whatever world drew. Dark bass only. 303 dark
                 * except the acid role, which alone may bite. */
                if (v->s3_preset == 0 || v->s3_preset == 1 ||
                    v->s3_preset == 4 || v->s3_preset == 7)
                    v->s3_preset = 6; /* techno bass: stab read as piano (Jiannis) */
                if (v->s3_knob[0] > 40) v->s3_knob[0] = 40;
                if (v->s3_knob[1] > 44) v->s3_knob[1] = 44;
                if (v->s3_knob[2] > 38) v->s3_knob[2] = 38;
                if (v->s3_knob[3] > 36) v->s3_knob[3] = 36;
                if (v->s1_preset == 2 || v->s1_preset == 3 ||
                    v->s1_preset == 4 || v->s1_preset == 5 ||
                    v->s1_preset == 6 || v->s1_preset == 7)
                    v->s1_preset = 9; /* Dub Round, dark; Analog Punch(10) stays: present, dry */
                if (role == REB_303_ACID) {
                    if (v->p303[0] < 64) v->p303[0] = 64;
                    if (v->p303[0] > 74) v->p303[0] = 74; /* no screech */
                    if (v->p303[1] < 48) v->p303[1] = 48;
                    if (v->p303[2] < 58) v->p303[2] = 58;
                    if (v->p303[3] > 44) v->p303[3] = 44; /* short: squelch, not trumpet */
                    if (v->p303[8] > 16) v->p303[8] = 16;
                }
                /* CURATED GENERATOR (research 2026-12-23: techno
                 * is a sound-palette genre -- kick+bass one body,
                 * short resonant stab, acid filter movement, one
                 * lead role at a time, mono low end). The
                 * generator itself only picks fitting sounds:
                 * acid 303 leads -> SYNTH 3 short stab behind;
                 * 303 bass -> sub under it, stab only (no second
                 * bass voice fighting the kick); rolling 303 ->
                 * acid-line answer; sparse 303 -> rolling SYNTH 3
                 * carries the techno. No Casio/trumpet/sax voice
                 * (lead/pad/pluck/chord) can be drawn at all. */
                /* AUDIBLE MINIMAL (2026-12-24): SYNTH 3 is a
                 * dark short stab / rolling figure in the mid
                 * register, chosen by the 303's role so only one
                 * lead speaks: acid 303 -> rolling figure behind;
                 * bass/soft 303 -> dark stab; sparse 303 ->
                 * acid-line carries. Never pad/pluck/chord/lead
                 * (Casio/piano/bell reads), knobs dark-seated. */
                /* measured: TECHNO STAB (decay .12, sustain 0)
                 * solo RMS -45 dB even seated full -- a tick, not
                 * a voice. ROLLING BASS sustains, so bass/soft
                 * roles get the rolling figure; the stab only
                 * sits behind the acid 303 at rolling density. */
                v->s3_preset = role == REB_303_ACID ? 2
                             : role == REB_303_SPARSE ? 3 : 5;
                /* knob seating measured solo 2026-12-24: cutoff
                 * 36-40 put the stab filter near 300 Hz, RMS
                 * -46 dB, inaudible. 50-58 opens it to the dark
                 * mid band; ENV/MOD up so the stab speaks. */
                if (v->s3_knob[0] < 50) v->s3_knob[0] = 50;
                if (v->s3_knob[0] > 58) v->s3_knob[0] = 58;
                if (v->s3_knob[1] < 44) v->s3_knob[1] = 44;
                if (v->s3_knob[1] > 56) v->s3_knob[1] = 56;
                if (v->s3_knob[2] < 48) v->s3_knob[2] = 48;
                if (v->s3_knob[2] > 60) v->s3_knob[2] = 60;
                if (v->s3_knob[3] < 36) v->s3_knob[3] = 36;
                if (v->s3_knob[3] > 52) v->s3_knob[3] = 52;
                v->p303[7] = 112;           /* 303 volume seated forward */
                if (pattern_is_reb_two_deck(p)) {
                    /* 303 FIX two-deck: always an acid line, never
                     * a dark bass. Bright enough to squelch, short
                     * decay, accent/slide alive; ex-bass role is
                     * rolling acid and Synth 1 keeps the low end
                     * (no Pure Sub forced under a 303 bass). Synth 3
                     * dark stab behind, never a second acid line. */
                    if (role == REB_303_SOFT) {
                        v->p303[0] = 62; v->p303[1] = 50; v->p303[2] = 56;
                        v->p303[3] = 40; v->p303[4] = 52; v->p303[8] = 6;
                        v->p303[10] = 22;
                    } else if (role == REB_303_SPARSE) {
                        v->p303[0] = 68; v->p303[1] = 54; v->p303[2] = 60;
                        v->p303[3] = 42; v->p303[4] = 56; v->p303[8] = 8;
                        v->p303[10] = 26;
                    } else {            /* acid + rolling (ex-bass) */
                        v->p303[0] = 70; v->p303[1] = 56; v->p303[2] = 62;
                        v->p303[3] = 36; v->p303[4] = 58; v->p303[5] = 0;
                        v->p303[8] = 8; v->p303[9] = 1; v->p303[10] = 28;
                        v->p303[11] = 18;
                    }
                    v->p303[7] = 112;   /* acid voice forward; mixer seats it */
                    v->s3_preset = role == REB_303_SPARSE ? 5 : 2;
                    if (v->s1_preset == 1 && role == REB_303_BASS)
                        v->s1_preset = 9; /* Dub Round bass, own job */
                }
            }
        }
        return;
    }
    {
        /* target brightness: busy/high/energetic -> darker cast */
        int target = 4;
        if (density >= 34) target--;
        if (density >= 44) target--;
        if (density <= 20) target++;
        if (reg >= 56) target--;
        if (reg <= 50) target++;
        if (move >= 90) target--;
        if (drum_e >= 70) target--;
        if (drum_e <= 40) target++;
        if (v->style == TEC_MINIMAL && target > 2) target = 2;
        if (v->style == TEC_MODULATION && target > 3) target = 3;
        if (v->style == TEC_DUB && target > 3) target = 3;
        if (v->style == TEC_ACID && target < 3) target = 3;
        if (target < 0) target = 0;
        if (target > 6) target = 6;
        for (c = 0; c < 16; c++) {
            const uint8_t *cb = cast_combos[v->style][c];
            int bright = s1_ch[cb[0]] + s3_ch[cb[2]] +
                         ((v->style == TEC_BREAK || v->style == TEC_BREAK_SOFT)
                              ? 1 : s2_ch[cb[1]]);
            int d = bright > target ? bright - target : target - bright;
            uint32_t h = (seed ^ (0xCA57u + (uint32_t)c * 0x9E37u)) *
                         2654435761u;
            int score;
            h ^= h >> 16;
            score = -d * 6 + (int)(h % 29u);    /* seed tie-break: variety survives */
            if (score > best) { best = score; best_c = c; }
        }
        if (best_c >= 0) {
            v->s1_preset = cast_combos[v->style][best_c][0];
            v->s3_preset = cast_combos[v->style][best_c][2];
            if ((v->style == TEC_BREAK || v->style == TEC_BREAK_SOFT)) {
                v->s2_engine = 2;        /* Prodigy, always */
                v->s2_preset = 4;        /* shape/mixer untouched */
            } else {
                v->s2_engine = 0;        /* VA only: no strings */
                v->s2_preset = cast_combos[v->style][best_c][1];
            }
        }
        /* filter shaping follows the track, inside clean caps */
        if (!((v->style == TEC_BREAK || v->style == TEC_BREAK_SOFT))) {
            int cut = (int)v->s2_shape[0];
            if (density >= 38) cut -= 6;
            else if (density <= 20) cut += 5;
            if (reg >= 57) cut -= 4;
            else if (reg <= 49) cut += 4;
            if (cut > 10) cut = 10;
            if (cut < -18) cut = -18;
            if ((v->s2_preset == 0 || v->s2_preset == 3) && cut > 6)
                cut = 6;                 /* bright stab cap */
            if ((v->style == TEC_MINIMAL ||
                 v->style == TEC_MODULATION) && cut > 0)
                cut = 0;
            v->s2_shape[0] = (int8_t)cut;
            if (v->s2_shape[1] > 12) v->s2_shape[1] = 12;
            if (v->s2_shape[4] > 0) v->s2_shape[4] = 0;
            if (v->s2_filt > 6) v->s2_filt = 6;
            if (v->s2_filt < -8) v->s2_filt = -8;
        }
        v->p303[9] = 1;                  /* 303 Soft, clean, always */
        if (v->p303[8] > 16) v->p303[8] = 16;
    }
}
