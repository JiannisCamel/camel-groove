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
    /* E-Guitar (draft breakbeat): no wooden box -- the body peak is the
     * cabinet presence at 2.6 kHz, kept low in the mix (0.30) so the
     * string/pick speaks; the amp after the strings does the shaping.
     * Bright pick, highs damped like a wound string, an octave above the
     * written riff (see kompania.h), a ~1 ms pick spread across the
     * power chord instead of a strum. gate/gain: the palm gate is
     * per note in kompania_guitar, not this field. */
    {2600.0f, 0.8f, 0.30f, 1.05f, 0.92f, 0.60f, 12, 1.0f, 1.2f, 40},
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

/* The E-Guitar amp's state, in voice[2]'s scratch fields (that string
 * never sounds on the guitar: root+fifth only). RAM-neutral on purpose
 * -- see kompania.h. hp_x/hp_y: amp input highpass; cab_y: cabinet
 * lowpass; dc_x/dc_y: DC block after the asymmetric clip; pick: the
 * pick-noise envelope (voice[2].env). */
#define AMP_HP_X(s)  ((s)->voice[2].body_x1)
#define AMP_HP_Y(s)  ((s)->voice[2].body_x2)
#define AMP_CAB_Y(s) ((s)->voice[2].body_y1)
#define AMP_DC_X(s)  ((s)->voice[2].body_y2)
#define AMP_DC_Y(s)  ((s)->voice[2].body_b0)
#define AMP_PICK(s)  ((s)->voice[2].env)

static void amp_reset(kompania_t *s)
{
    AMP_HP_X(s) = AMP_HP_Y(s) = AMP_CAB_Y(s) = 0.0f;
    AMP_DC_X(s) = AMP_DC_Y(s) = AMP_PICK(s) = 0.0f;
    s->voice[2].active = 0;
    s->voice[2].gate_left = 0;
    s->voice[2].delay_left = 0;
}

static void load_instrument(kompania_t *s, int i)
{
    int v;
    if (i < 0)
        i = 0;
    if (i >= KOMP_INSTRUMENTS)
        i = KOMP_INSTRUMENTS - 1;
    s->instrument = i;
    for (v = 0; v < KOMP_VOICES; v++)
        body_coeffs(&s->voice[v], PRESETS[i].body_fc, PRESETS[i].body_q);
    if (i == 2)
        amp_reset(s);           /* no stale chop string / amp state */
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
            if (s->instrument == 2)
                amp_reset(s);   /* the amp tail dies with the level too */
        }
        break;
    case KOMP_INSTR: load_instrument(s, v); break;   /* clamped in load */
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
 * burst at the fundamental, so the chord has body under the chop).
 * t60_scale / pick_add are the guitar's per-note palm/pick (a chug's
 * string dies fast and speaks brighter than a ringing accent); the
 * chop path passes 1/0, which is sample-identical to the old excite. */
static void excite_ex(kompania_t *s, komp_voice_t *v, float vel,
                      float t60_scale, float pick_add)
{
    const komp_preset_t *pr = &PRESETS[s->instrument];
    float f = note_hz((uint8_t)(v->note + pr->transpose));
    float len_f = KOMP_SR / f - 0.22f, prev = 0.0f;
    float blend = fm_clampf(pr->pick + pick_add, 0.0f, 1.0f);  /* tuning compensation (0.2.36) */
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
        /* CPU draft5: sine burst by recurrence (see pluck.c) -- a chop
         * excites 3 strings on the step, exactly the build spike. */
        float burst_sin = 0.0f, burst_sin_prev = -fm_sinf(burst_step);
        float burst_k = 2.0f * fm_cosf(burst_step);
        float burst_amp = s->instrument == 2 ? 0.06f : 0.15f;
        float gain = vel * 0.55f;
        float sm = 0.0f;            /* E-Guitar excitation smoothing */
    for (i = 0; i < ni; i++) {
        float e = (float)(((int32_t)(rng_next(&s->rng) >> 17) & 0x7FFF) - 16384) * (1.0f / 16384.0f);
        float d = e - prev;
        float x = e * (1.0f - blend) + d * blend;
        /* guitar: less sine burst (the amp's intermodulation supplies
         * the body; a strong fundamental read as organ, not string) */
        x += burst_amp * burst_sin;
        { float ns = burst_k * burst_sin - burst_sin_prev;
          burst_sin_prev = burst_sin; burst_sin = ns; }
        prev = e;
        if (s->instrument == 2) {   /* wound-string pick: smoothed
                                     * excitation, attack without the
                                     * 10 kHz fizz the pluck guitar
                                     * measured before its smoothing */
            sm += 0.55f * (x - sm);
            x = sm * 1.30f;
        }
        /* 0.2.25: a little excitation headroom (0.90); the seated level
         * comes from the preset gains + AUTO caps. Solo peak at the
         * default level was 0.63/0.76 (kithara/baglamas). */
        v->line[i] = (int16_t)(fm_clampf(x * gain, -1.0f, 1.0f) * 32767.0f);
    }
    }
    /* CPU draft5: no tail zeroing -- write pointer leads read by ni,
     * tail is overwritten before it is read; no slide in kompania.
     * Bit-exact, removes up to ~300 writes per string at the chop. */
    {
        float t60 = pr->t60 * (1.0f - 0.55f * s->damp) * (1.0f - 0.3f * pr->damp) * t60_scale;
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

static void excite(kompania_t *s, komp_voice_t *v, float vel)
{
    excite_ex(s, v, vel, 1.0f, 0.0f);
}

/* One electric-guitar note. Accent: root+fifth power chord through the
 * one amp (the intermodulation is the crunch), left to ring. Plain:
 * root only, palm-muted -- a shorter gate AND a faster-dying string
 * (t60 x0.32, brighter pick), so the chug is a percussive thock, not
 * just a quieter chord. KOMP_DAMP moves both gates (default pot 64:
 * accent ~290 ms, chug ~77 ms before the ~40 ms palm fade; the drawn
 * breakbeat damp range 52..92 keeps accent 240..310 ms, chug 65..82 ms).
 * The guard cap sheds the fifth first (cap 1 = root chug/accent root),
 * never the root. Voice[2] stays silent: its fields are the amp state. */
void kompania_guitar(kompania_t *s, uint8_t note, float velocity, int accent)
{
    int v, root = note;
    float vel;
    if (!s || s->level <= 0.0f || s->instrument != 2)
        return;
    s->last_up = 0;                     /* guard: root first, fifth next */
    /* one guitar position: fold the written note to 44..55 (pitch class
     * kept, octave moves land back on the root), sounding 56..67 with
     * the preset's +12 -- in tune on the 384 line, clear of the lead */
    while (root < 44)
        root += 12;
    while (root > 55)
        root -= 12;
    vel = 0.35f + 0.55f * fm_clampf(velocity, 0.0f, 1.0f);
    s->voice[2].active = 0;
    s->voice[2].gate_left = 0;
    s->voice[2].delay_left = 0;
    for (v = 0; v < 2; v++) {
        komp_voice_t *pv = &s->voice[v];
        if ((v == 1 && !accent) || v >= s->voice_cap) {
            pv->gate_left = 0;          /* palm: chug drops the fifth */
            continue;
        }
        pv->note = (uint8_t)(root + (v ? 7 : 0));   /* root, fifth */
        excite_ex(s, pv, vel * (v ? 0.82f : 1.0f) * (accent ? 1.0f : 0.92f),
                  accent ? 1.0f : 0.32f,           /* palm: string dies */
                  accent ? 0.03f : 0.06f);         /* chug pick brighter */
        pv->delay_left = v * PRESETS[2].strum;     /* pick crosses ~1 ms */
        /* v6: longer ring (ChatGPT) -- accent ~500 ms at damp pot
         * 48, chug ~135 ms, before the palm fade */
        pv->gate_left = (int32_t)((accent ? 0.66f - 0.42f * s->damp
                                          : 0.19f - 0.14f * s->damp) *
                                  KOMP_SR);
    }
    AMP_PICK(s) = vel * (accent ? 0.55f : 0.42f);  /* pick scrape, in amp */
}

void kompania_chop(kompania_t *s, const uint8_t notes[KOMP_VOICES], float velocity, int up)
{
    int v;
    float vel;
    if (!s || !notes || s->level <= 0.0f)
        return;
    if (s->instrument == 2) {           /* guitar: down = accent, up = chug */
        kompania_guitar(s, notes[0], velocity, !up);
        return;
    }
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
    if (s->instrument == 2)
        AMP_PICK(s) = 0.0f;             /* no pick scrape after the stop */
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
    int guitar, nvoices;
    float lp_a, lp_b, attack_inc, drive;
    if (!s || !out || n <= 0 || s->level <= 0.0f)
        return;
    guitar = s->instrument == 2;
    nvoices = guitar ? 2 : KOMP_VOICES; /* voice[2] is the amp state */
    /* guitar string: highs live longer (brighter wound string) and the
     * attack is a pick, not a chop swell. Constants selected, not
     * computed, so instruments 0/1 stay sample-identical. */
    lp_a = guitar ? 0.84f : 0.78f;
    lp_b = guitar ? 0.16f : 0.22f;
    attack_inc = guitar ? 1.0f / 55.0f : 1.0f / 110.0f;
    /* amp drive from the Chop Dens pot (its guitar meaning): the drawn
     * breakbeat range 20..60 gives 3.4..5.7 (crunch..heavy), the pot's
     * ends 2.2 (clean-ish) .. 9.7 (full distortion) */
    drive = 2.2f + (float)s->dens * (7.5f / 127.0f);
    body_mix = PRESETS[s->instrument].body_mix;
    dry_mix = 1.0f - body_mix;
    out_gain = s->level * 1.2f * PRESETS[s->instrument].gain;
    for (i = 0; i < n; i++) {
        float mix = 0.0f;
        for (v = 0; v < nvoices; v++) {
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
                    pv->env += attack_inc;          /* ~2.5 ms chop / ~1.2 ms pick */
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
            lp = lp_a * ap + lp_b * pv->ap_prev;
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
        if (guitar) {
            /* The amp: input highpass ~100 Hz (tight palm chug, no mud
             * into the clipper), pick transient + pick-scrape noise,
             * asymmetric high-gain soft clip (the hp*|hp| term bends one
             * side harder: even harmonics, the tube-amp crunch -- the
             * pluck E-Guitar's recipe, voiced stronger here because this
             * voice must read as guitar beside the lead synth, not as
             * another synth), DC block for the asymmetry's offset, then
             * a cabinet lowpass with a presence shelf so the pick stays
             * audible on small speakers. Level (out_gain) sits AFTER the
             * amp: Komp Lev seats the guitar without changing its drive. */
            float in = mix, hp, x, ax, y, dc;
            if (AMP_PICK(s) > 0.002f) {
                float nz = (float)(((int32_t)(rng_next(&s->rng) >> 17) & 0x7FFF) - 16384) *
                           (1.0f / 16384.0f);
                in += nz * AMP_PICK(s) * 0.35f;
                AMP_PICK(s) *= 0.965f;      /* ~3 ms scrape */
            }
            hp = 0.986f * (AMP_HP_Y(s) + in - AMP_HP_X(s));
            x = (hp + 0.32f * (in - AMP_HP_X(s)) +
                 0.30f * hp * (hp < 0.0f ? -hp : hp)) * drive;
            AMP_HP_X(s) = in;
            AMP_HP_Y(s) = hp;
            ax = x < 0.0f ? -x : x;
            y = x / (1.0f + 0.58f * ax);
            dc = 0.995f * (AMP_DC_Y(s) + y - AMP_DC_X(s));
            AMP_DC_X(s) = y;
            AMP_DC_Y(s) = dc;
            AMP_CAB_Y(s) += 0.58f * (dc - AMP_CAB_Y(s));
            out[i] += (AMP_CAB_Y(s) + 0.30f * (dc - AMP_CAB_Y(s))) *
                      out_gain * 1.05f; /* v7: guitar forward, was buried */
        } else
            out[i] += mix * out_gain;
    }
}
