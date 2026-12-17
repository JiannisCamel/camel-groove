/* SPDX-License-Identifier: GPL-3.0-only */
/* Kompania accompaniment: see kompania.h. Float maths only, no libm. */
#include "kompania.h"
#include "fastmath.h"

#define KOMP_SR 44100.0f

typedef struct {
    float body_fc, body_q;          /* the wooden box */
    float body_mix;                 /* how much of the box in the output */
    float t60;                      /* the string's ring, seconds to -60 dB */
    float pick;                     /* the plectrum's brightness, 0..1 */
    float damp;                     /* how fast the highs die, 0..1 */
    int transpose;                  /* the instrument's register */
    float gate;                     /* palm-gate length, relative to Komp Damp */
    float gain;                     /* level compensation between instruments */
    int strum;                      /* samples between strings */
} komp_preset_t;

static const komp_preset_t PRESETS[KOMP_INSTRUMENTS] = {
    /* Kithara: warm and deep, a broad strum and a longer ring under the
     * palm -- but with enough pick and box in the mids to be heard as
     * strings in the full mix, not only as a low thump under kick and bass
     * (the 0.2.8 voicing put ~95% of its energy at 100-300 Hz, exactly
     * where the bass and bouzouki already live, and it vanished). */
    {320.0f, 1.0f, 0.90f, 1.9f, 0.25f, 0.45f, 0, 1.18f, 0.72f, 330},  /* 0.2.36: pick/gain up -- was 10-12 dB under the lead */
    /* Baglamas: an octave up, small and bright, a tight strum and the
     * shortest chop. The register, gate and body are deliberately far from
     * the kithara's: at the same pitch the two were too easy to confuse
     * under the bouzouki, drums and bass. */
    {1050.0f, 1.4f, 0.25f, 0.55f, 0.85f, 0.60f, 12, 0.52f, 1.35f, 110},  /* 0.2.43: +4 dB, pick HF tamed (0.92->0.85; 0.78 went duller than kithara) */
};

static float norm(uint8_t v) { return (float)v * (1.0f / 127.0f); }
/* Level's curve: x^1.25 to the same 0.8 maximum. The 0.2.8 square law
 * left the default 80 at gain 0.32 -- measured 12 dB under the rest of
 * the mix and 9 dB under the bouzouki, on the same steps as kick, bass
 * and melody, so in playback it was buried even though the preview chop
 * in silence was plain to hear. This curve puts the default (and a
 * stored) 80 at 0.45, +3 dB, so existing projects gain too; with the
 * clearer kithara voicing above, the measured accompaniment in the
 * full mix rises from 12 dB under the rest to about 8 dB under it:
 * clearly present, still underneath the bouzouki. kompania_get inverts it. */
static float level_from_pot(uint8_t v)
{
    float x = norm(v);
    return x <= 0.0f ? 0.0f : fm_powf(x, 1.25f) * 0.8f;
}
static float note_hz(uint8_t n) { return 440.0f * fm_exp2f(((float)n - 69.0f) / 12.0f); }

static void body_coeffs(komp_voice_t *v, float fc, float q)
{
    /* peaking body, as the lead pluck (0.2.36): colour, not a lowpass */
    float w0 = 6.28318530718f * fc / KOMP_SR;
    float cw = fm_cosf(w0), alpha = fm_sinf(w0) / (2.0f * q);
    float A = 2.0f, a0 = 1.0f + alpha / A;
    v->body_b0 = (1.0f + alpha * A) / a0;
    v->body_b1 = (-2.0f * cw) / a0;
    v->body_b2 = (1.0f - alpha * A) / a0;
    v->body_a1 = (-2.0f * cw) / a0;
    v->body_a2 = (1.0f - alpha / A) / a0;
}

static uint32_t rng_next(uint32_t *r)
{
    uint32_t x = *r ? *r : 0x2545F491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *r = x;
    return x;
}

static void load_instrument(kompania_t *s, int i)
{
    int v;
    s->instrument = i;
    for (v = 0; v < KOMP_VOICES; v++)
        body_coeffs(&s->voice[v], PRESETS[i].body_fc, PRESETS[i].body_q);
}

void kompania_init(kompania_t *s)
{
    int v, k;
    if (!s)
        return;
    for (v = 0; v < KOMP_VOICES; v++) {
        komp_voice_t *pv = &s->voice[v];
        for (k = 0; k < KOMP_LINE; k++)
            pv->line[k] = 0;
        pv->pos = 0;
        pv->len_f = 100.0f;
        pv->ap_x = pv->ap_y = pv->ap_prev = 0.0f;
        pv->ap_a = 0.0f;
        pv->g = 0.988f;
        pv->env = 0.0f;
        pv->body_x1 = pv->body_x2 = pv->body_y1 = pv->body_y2 = 0.0f;
        pv->delay_left = pv->gate_left = 0;
        pv->note = pv->active = 0;
    }
    s->voice_cap = KOMP_VOICES;
    s->last_up = 0;
    s->level = level_from_pot(80);
    s->damp = norm(64);
    s->dens = 48;
    s->rng = 0x2545F491u;
    load_instrument(s, 0);
}

void kompania_set(kompania_t *s, int p, uint8_t v)
{
    if (!s)
        return;
    switch (p) {
    case KOMP_LEVEL:
        s->level = level_from_pot(v);
        if (s->level <= 0.0f) {           /* level 0: the chord dies now (0.2.32 fix kept:
                                           * render returns early at level 0, so without
                                           * this the voices froze mid-ring and the stale
                                           * chord resumed when level rose) */
            int i;
            for (i = 0; i < KOMP_VOICES; i++) {
                s->voice[i].active = 0;
                s->voice[i].env = 0.0f;
                s->voice[i].gate_left = 0;
                s->voice[i].delay_left = 0;
            }
        }
        break;
    case KOMP_INSTR: load_instrument(s, v > 0 ? 1 : 0); break;
    case KOMP_DENS: s->dens = v; break;
    case KOMP_DAMP: s->damp = norm(v); break;
    default: break;
    }
}

uint8_t kompania_get(const kompania_t *s, int p)
{
    float x = 0.0f;
    if (!s)
        return 0;
    switch (p) {
    case KOMP_LEVEL: x = s->level <= 0.0f ? 0.0f : fm_powf(s->level / 0.8f, 0.8f); break;
    case KOMP_INSTR: return (uint8_t)s->instrument;
    case KOMP_DENS: return s->dens;
    case KOMP_DAMP: x = s->damp; break;
    default: return 0;
    }
    return (uint8_t)(fm_clampf(x, 0.0f, 1.0f) * 127.0f + 0.5f);
}

/* excite one string of the chord (the lead's recipe: pick noise + a sine
 * burst at the fundamental, so the chord has body under the chop) */
static void excite(kompania_t *s, komp_voice_t *v, float vel)
{
    const komp_preset_t *pr = &PRESETS[s->instrument];
    float f = note_hz((uint8_t)(v->note + pr->transpose));
    float len_f = KOMP_SR / f - 0.22f, prev = 0.0f, blend = pr->pick;  /* tuning compensation (0.2.36) */
    int ni, i;
    if (len_f < 8.0f)
        len_f = 8.0f;
    if (len_f > (float)(KOMP_LINE - 2))
        len_f = (float)(KOMP_LINE - 2);
    ni = (int)len_f;
    v->len_f = len_f;
    {   /* allpass coeff once, at excitation (0.2.26: was a divide/sample) */
        float frac = len_f - (float)ni;
        v->ap_a = (1.0f - frac) / (1.0f + frac);
    }
    v->pos = ni;
    v->ap_x = v->ap_y = v->ap_prev = 0.0f;
    v->body_x1 = v->body_x2 = v->body_y1 = v->body_y2 = 0.0f;
    {
        float burst_step = 6.28318530718f / (float)ni;   /* no divide per sample */
    for (i = 0; i < ni; i++) {
        float e = (float)(((int32_t)(rng_next(&s->rng) >> 17) & 0x7FFF) - 16384) * (1.0f / 16384.0f);
        float d = e - prev;
        float x = e * (1.0f - blend) + d * blend;
        x += 0.15f * fm_sinf(burst_step * (float)i);
        prev = e;
        /* 0.2.25: a little excitation headroom (0.90); the seated level
         * comes from the preset gains + AUTO caps. Solo peak at the
         * default level was 0.63/0.76 (kithara/baglamas). */
        v->line[i] = (int16_t)(fm_clampf(x * vel * 0.55f /* 0.2.35: no int16 excitation clipping */, -1.0f, 1.0f) * 32767.0f);
    }
    }
    for (; i < KOMP_LINE; i++)
        v->line[i] = 0;
    {
        float t60 = pr->t60 * (1.0f - 0.55f * s->damp) * (1.0f - 0.3f * pr->damp);
        if (t60 < 0.15f)
            t60 = 0.15f;
        v->g = fm_expf(-6.907755279f / (f * t60));
    }
    if (v->g < 0.90f)
        v->g = 0.90f;
    if (v->g > 0.9995f)
        v->g = 0.9995f;
    v->env = 0.0f;
    v->active = 1;
}

/* Guard string priority by strum direction (draft): notes are root,
 * third, fifth. A down-strum accents the bass side, so cap 2 keeps
 * root+third and cap 1 the root; an up-strum accents the treble side,
 * so cap 2 keeps fifth+third and cap 1 the fifth (the Synth 1 bass
 * already carries the root). The third -- the chord's quality -- is
 * kept at cap 2 either way. rank 0 = first struck, most important. */
static int komp_rank(int v, int up) { return up ? (KOMP_VOICES - 1 - v) : v; }

void kompania_chop(kompania_t *s, const uint8_t notes[KOMP_VOICES], float velocity, int up)
{
    int v;
    float vel;
    if (!s || !notes || s->level <= 0.0f)
        return;
    s->last_up = (uint8_t)(up != 0);
    vel = 0.35f + 0.55f * fm_clampf(velocity, 0.0f, 1.0f);
    for (v = 0; v < KOMP_VOICES; v++) {
        int order = komp_rank(v, up);     /* the strum's direction */
        if (order >= s->voice_cap) {      /* guard: fewer strings per chop */
            s->voice[v].gate_left = 0;    /* palm down on the excess */
            continue;
        }
        komp_voice_t *pv = &s->voice[v];
        pv->note = notes[v];
        /* The accent follows the strum, but an up-strum is the lighter
         * offbeat chop: fifth/third/root taper 0.94/0.90/0.85 instead
         * of a full 1.0 on the fifth, which measured +14..18% on the
         * opening samples and buried the chord's fill-in (the old
         * strum test's acoustic check). The down-strum keeps the
         * approved 1.0/0.85/0.85 exactly. Same-velocity RMS over
         * 480 ms then matches down within 0.15 dB at cap 3 on both
         * instruments, and the opening no longer dominates. */
        excite(s, pv, vel * (up ? (order == 0 ? 0.94f : order == 1 ? 0.90f : 0.85f)
                                : (order == 0 ? 1.0f : 0.85f)));
        pv->delay_left = order * PRESETS[s->instrument].strum;
        /* the palm: the chord rings, then is damped. DAMP shortens both;
         * the baglamas's own gate is much shorter than the kithara's. */
        /* a wide gate range (0.42 s ringing .. 0.035 s clipped, before the
         * instrument's own gate) so Damp is obvious at both ends */
        pv->gate_left = (int32_t)((0.42f - 0.385f * s->damp) *
                                  PRESETS[s->instrument].gate * KOMP_SR);
    }
}

void kompania_all_off(kompania_t *s)
{
    int v;
    if (!s)
        return;
    for (v = 0; v < KOMP_VOICES; v++)
        s->voice[v].gate_left = 0;      /* the palm comes down: a fast fade */
}

int kompania_active(const kompania_t *s)
{
    int v;
    if (!s)
        return 0;
    for (v = 0; v < KOMP_VOICES; v++)
        if (s->voice[v].active)
            return 1;
    return 0;
}

/* Overload guard (0.2.26): fewer strings per chop; excess strings get
 * the palm (gate_left = 0, the ~40 ms fade) at once. */
void kompania_voice_cap(kompania_t *s, int max_voices)
{
    int v;
    if (!s)
        return;
    if (max_voices < 1) max_voices = 1;
    if (max_voices > KOMP_VOICES) max_voices = KOMP_VOICES;
    s->voice_cap = (uint8_t)max_voices;
    for (v = 0; v < KOMP_VOICES; v++)
        if (komp_rank(v, s->last_up) >= max_voices)
            s->voice[v].gate_left = 0;    /* palm the strings this direction drops */
}

void kompania_render_add(kompania_t *s, float *out, int n)
{
    int i, v;
    float body_mix, dry_mix, out_gain;
    if (!s || !out || n <= 0 || s->level <= 0.0f)
        return;
    body_mix = PRESETS[s->instrument].body_mix;
    dry_mix = 1.0f - body_mix;
    out_gain = s->level * 1.2f * PRESETS[s->instrument].gain;
    for (i = 0; i < n; i++) {
        float mix = 0.0f;
        for (v = 0; v < KOMP_VOICES; v++) {
            komp_voice_t *pv = &s->voice[v];
            float x, ap, lp, y, body;
            int ni, r;
            if (!pv->active)
                continue;
            if (pv->delay_left > 0) {   /* the strum has not reached this string */
                pv->delay_left--;
                continue;
            }
            if (pv->gate_left > 0) {
                pv->gate_left--;
                if (pv->env < 1.0f) {
                    pv->env += 1.0f / 110.0f;       /* ~2.5 ms attack: a chop, not a swell */
                    if (pv->env > 1.0f)
                        pv->env = 1.0f;
                }
            } else {
                pv->env *= 0.994f;                  /* the palm: ~40 ms to silence */
                if (pv->env < 0.0005f) {
                    pv->env = 0.0f;
                    pv->active = 0;
                    continue;
                }
            }
            ni = (int)pv->len_f;
            r = pv->pos - ni;
            if (r < 0)
                r += KOMP_LINE;
            x = (float)pv->line[r] * (1.0f / 32768.0f);
            {
                float a = pv->ap_a;       /* set at excitation, no divide here */
                ap = a * x + pv->ap_x - a * pv->ap_y;
                pv->ap_x = x;
                pv->ap_y = ap;
            }
            lp = 0.78f * ap + 0.22f * pv->ap_prev;
            pv->ap_prev = ap;
            y = lp * pv->g;
            pv->line[pv->pos] = (int16_t)(fm_clampf(y, -1.0f, 1.0f) * 32767.0f);
            pv->pos++;
            if (pv->pos >= KOMP_LINE)
                pv->pos = 0;
            body = pv->body_b0 * y + pv->body_b1 * pv->body_x1 + pv->body_b2 * pv->body_x2 -
                   pv->body_a1 * pv->body_y1 - pv->body_a2 * pv->body_y2;
            pv->body_x2 = pv->body_x1;
            pv->body_x1 = y;
            pv->body_y2 = pv->body_y1;
            pv->body_y1 = body;
            mix += (y * dry_mix + body * body_mix) * pv->env;
        }
        out[i] += mix * out_gain;
    }
}
