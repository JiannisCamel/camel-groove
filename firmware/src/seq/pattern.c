/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X pattern defaults. */
#include "pattern.h"
#include "tb3po.h"
#include "dsp/drum808.h"          /* the drum rows' names (D8_BD, D8_SD, ...) */

static const uint8_t BRK_DEFAULTS[BRK_NSET] = {
    25, 60, 20, 50,                   /* complexity, anchor, roll, fill */
    10, 0, 5, 0,                      /* retrig 2x 3x 4x 8x */
    2, 0, 2, 2,                       /* phrase 4 bars, B chance 0, A length 1 bar, B length 1 bar */
};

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
        for (i = 0; i < NSTEPS; i++) {
            bp->step[i].note = (uint8_t)(12 * (bp->gen.base_oct + 1) + bp->gen.root);
            bp->step[i].flags = G_REST;
        }
    }
    p->brk.steps = 0;                 /* the break is silent until switched on */
    for (i = 0; i < BRK_NSET; i++)
        p->brk.set[i] = BRK_DEFAULTS[i];
    p->brk.slot_a = 0;                /* the built-in bank's first two: the groove, and the fill for B */
    p->brk.slot_b = 1;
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

static const uint16_t melodic_scales[7] = {
    0x0AB5u, /* major:         0 2 4 5 7 9 11 */
    0x05ADu, /* natural minor: 0 2 3 5 7 8 10 */
    0x06ADu, /* dorian:        0 2 3 5 7 9 10 */
    0x056Bu, /* phrygian:      0 1 3 5 7 8 10 */
    0x0295u, /* minor pent.:   0 3 5 7 10 */
    0x0255u, /* major pent.:   0 2 4 7 9 */
    0x05B3u, /* hijaz:         0 1 4 5 7 8 10 (rebetiko) */
};

void pattern_generate_melodic(bpart_t *part, uint8_t root, uint8_t scale,
                              uint8_t density, uint8_t complexity,
                              uint8_t octave_range, uint32_t seed)
{
    uint32_t r = seed;
    int i, len, count = 0, previous = -1;
    uint16_t mask;
    int scale_notes = 0;
    if (!part) return;
    if (root > 11) root = 0;
    if (scale > 6) scale = 0;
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

/* Zeibekiko 9/8 = 18 sixteenths, groups 4+4+4+6. The backbone: the kick on
 * the group starts, the snare on the push of the 3rd and 4th groups, the
 * closed hat on the off-sixteenths, an open hat into the next bar, and a tom
 * run up the last group's tail. A new groove, not a variation: the pattern is
 * cleared first (the 4/4 generator above keeps the user's backbone instead). */
void pattern_generate_zeibekiko_drums(dpart_t *p, uint32_t seed)
{
    static const uint8_t kick_at[4] = {0, 4, 8, 12};
    uint32_t r = seed;
    int i, row;
    if (!p)
        return;
    p->len = 18;
    for (row = 0; row < NDRUM; row++)
        for (i = 0; i < NSW; i++)
            p->hit[row][i] = 0;
    for (i = 0; i < 4; i++)
        sm_set(p->hit[D8_BD], kick_at[i]);
    sm_set(p->hit[D8_SD], 10);
    sm_set(p->hit[D8_SD], 16);
    sm_set(p->hit[D8_CP], 8);
    for (i = 1; i < 18; i += 2)
        sm_set(p->hit[D8_CH], i);
    sm_set(p->hit[D8_OH], 17);
    sm_set(p->hit[D8_LT], 14);
    sm_set(p->hit[D8_MT], 15);
    sm_set(p->hit[D8_HT], 16);
    /* the seed's variations: an extra kick, a rim tick, a dropped hat */
    if ((drum_rng(&r) % 100u) < 40u)
        sm_set(p->hit[D8_BD], 2);
    if ((drum_rng(&r) % 100u) < 30u)
        sm_set(p->hit[D8_BD], 6);
    if ((drum_rng(&r) % 100u) < 35u)
        sm_set(p->hit[D8_RS], 11);
    if ((drum_rng(&r) % 100u) < 25u) {
        int h = 1 + 2 * (int)(drum_rng(&r) % 9u);
        p->hit[D8_CH][h >> 5] &= ~(1u << (h & 31));
    }
    /* Accents follow the group starts. */
    for (i = 0; i < NSW; ++i)
        p->accent[i] = 0;
    for (i = 0; i < 18; i += 4)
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
            (melodic_rng(r) % 100u) < 55u) {
            mel->step[i + 1].note = mel->step[i].note;
            mel->step[i + 1].flags = G_NOTE;
        }
    }
}

/* TB-3PO and melodic scale numbering differ, and gen.scale is stored in TB-3PO
 * numbering (so the screen shows it right with TB3PO_SCALE_NAMES):
 *   TB-3PO:  0=MIN 1=PHRY 2=HARM 3=MPEN 4=DOR 5=MAJ 6=HIJ
 *   melodic: 0=Major 1=nat.minor 2=Dorian 3=Phrygian 4=min.pent 5=maj.pent 6=Hijaz
 * HARM has no melodic twin, so it maps to natural minor (the closest). An
 * out-of-range value falls back to Hijaz, as the rebetiko path did before. */
static uint8_t tb_to_melodic_scale(uint8_t tb)
{
    static const uint8_t map[7] = {1, 3, 1, 4, 2, 0, 6};
    return tb < 7 ? map[tb] : 6;
}

/* The kompania's chords. In Hijaz the song moves the way rebetiko does:
 * i, the flat-II colour, iv, the major dominant V and flat-VII. In the other
 * scales the candidates are the scale's own triads. The chord of a group is
 * the candidate the group's melody notes agree with most, with the song's
 * gravity as a prior: it starts on i, and the last group leans to V or home. */
typedef struct { int8_t root, third, fifth; } chord_t;
static const chord_t HIJAZ_CHORDS[5] = {
    {0, 3, 7},                      /* i */
    {1, 5, 8},                      /* bII */
    {5, 8, 12},                     /* iv */
    {7, 11, 14},                    /* V (major: the hijaz dominant) */
    {10, 14, 17},                   /* bVII */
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
        int from = g * 4, to = g == 3 ? 18 : from + 4, c, s, best = -1000;
        chosen = prev;
        for (c = 0; c < nc; c++) {
            int score = 0, first = 1;
            if (g == 0 && c == 0)
                score += 8;                     /* the song starts at home */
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
    for (g = 0; g < 4; g++)
        pattern_rebetiko_chord(p, g, notes, &pc[g]);
    if (rewrite) {
        bas->len = 18;
        bas->rate = RATE_16;
        bas->dir = DIR_FWD;
        bas->transpose = 24;
        for (i = 0; i < NSTEPS; i++) {
            bas->step[i].note = (uint8_t)(36 + pc[0]);
            bas->step[i].flags = G_REST;
        }
        for (g = 0; g < 4; g++) {
            bas->step[g * 4].note = (uint8_t)(36 + pc[g]);
            bas->step[g * 4].flags = G_NOTE | (g == 0 ? BS_ACCENT : 0);
        }
        bas->step[14].note = (uint8_t)(36 + pc[3] + 7 > 50 ? 36 + pc[3] - 5 : 36 + pc[3] + 7);
        bas->step[14].flags = G_NOTE;
        bas->step[16].note = (uint8_t)(36 + pc[0] + 7 > 50 ? 36 + pc[0] - 5 : 36 + pc[0] + 7);
        bas->step[16].flags = G_NOTE;
        if (r && (melodic_rng(r) % 100u) < 40u) {   /* an octave pop, sometimes */
            bas->step[6].note = (uint8_t)(48 + pc[1]);
            bas->step[6].flags = G_NOTE;
        }
    } else {
        static const uint8_t at[6] = {0, 4, 8, 12, 14, 16};
        for (i = 0; i < 6; i++) {
            int s = at[i];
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

void pattern_generate_rebetiko(pattern_t *p, uint8_t root, uint8_t scale, uint32_t seed,
                               const uint8_t *seed_notes, int n_seed)
{
    uint32_t r = seed;
    int i;
    if (!p)
        return;
    if (root > 11)
        root = 0;
    if (scale > 6)
        scale = 6;
    /* The seed notes set the root (their first note's pitch class) and the
     * random stream, so the same notes always continue the same way. */
    if (n_seed > 0 && seed_notes) {
        root = (uint8_t)(seed_notes[0] % 12);
        for (i = 0; i < n_seed; i++)
            r = r * 2654435761u + (uint32_t)seed_notes[i] + 0x9E3779B9u;
        if (n_seed > 2)
            n_seed = 2;
    } else {
        n_seed = 0;
    }
    /* Drums: zeibekiko. */
    pattern_generate_zeibekiko_drums(&p->drum[0], r);
    p->komp = 1;                        /* a rebetiko song: the kompania may accompany it */
    /* Melody: Hijaz on the Synth 2 lane (bass[2]). */
    {
        bpart_t *mel = &p->bass[2];
        mel->len = 18;
        mel->rate = RATE_16;
        mel->dir = DIR_FWD;
        mel->transpose = 24;
        /* The REBETIKO page's DENS knob: a fresh pattern's default is 70
         * (tb3po_defaults), so the default density moves 72 -> 70. */
        pattern_generate_melodic(mel, root, tb_to_melodic_scale(scale), mel->gen.density, 60, 2, r);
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
    /* Bass: Synth 1 follows the harmony, group by group (rebetiko_bass_line). */
    {
        bpart_t *bas = &p->bass[1];
        rebetiko_bass_line(p, &r, 1);
        bas->gen.root = root;
        bas->gen.scale = scale;
        bas->gen.seed = r;
    }
    /* The 303 A lane is silenced: the rebetiko is its own song, not a layer
     * over whatever acid line the pattern had. The UI asks first (ui.c: OCT+ on
     * the REBETIKO page), so this only runs with an empty lane or a yes; the
     * whole generation is one undo step, so HOME + REC brings the line back. */
    for (i = 0; i < NSTEPS; i++)
        p->bass[0].step[i].flags = G_REST;
}

void pattern_mutate_rebetiko(pattern_t *p, uint32_t seed)
{
    uint32_t r = seed;
    if (!p)
        return;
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
            if (note > 95)
                note = (uint8_t)(note - 12);
            if (note < 48)
                note = (uint8_t)(note + 12);
            mel->step[i].note = note;
        }
    }
    pattern_mutate_drums(&p->drum[0], seed, 18);
    rebetiko_tremolo(&p->bass[2], &r);
    rebetiko_bass_line(p, &r, 0);       /* the bass follows the mutated harmony */
    p->komp |= 1u;
}
