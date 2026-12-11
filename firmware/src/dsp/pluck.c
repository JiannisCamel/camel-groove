/* SPDX-License-Identifier: GPL-3.0-only */
/* Plucked strings: see pluck.h. Float maths only, no libm (fastmath.h). */
#include "pluck.h"
#include "fastmath.h"

typedef struct {
    const char *name;
    int8_t transpose;               /* semitones from the played note */
    float body_fc;                  /* the wooden box: its resonance, Hz */
    float body_q;
    float t60;                      /* the string's ring: seconds to -60 dB */
    float pick;                     /* the plectrum's brightness, 0..1 */
    float damp;                     /* how fast the highs die, 0..1 */
} pluck_preset_t;

static const pluck_preset_t PRESETS[PLUCK_INSTRUMENTS] = {
    /* Bouzouki: D3-A3-D4. Polish (2026-12-10): the box is warmer and fuller
     * (420 Hz, a broader Q), the pick is softer (less first-difference snap),
     * the highs live longer (less damping) and the ring is a little longer.
     * Only t60 / body_fc / body_q are read from here; pick / damp are the
     * pots' defaults below (kept in sync). */
    {"Bouzouki", 0, 420.0f, 1.3f, 2.3f, 0.60f, 0.45f},
    /* Tzouras: a smaller bouzouki, an octave up, shorter and brighter. */
    {"Tzouras", 12, 420.0f, 1.8f, 1.6f, 0.95f, 0.65f},
    /* Baglamas: the smallest, highest and brightest, the shortest ring. */
    {"Baglamas", 12, 540.0f, 2.0f, 1.2f, 1.0f, 0.75f},
    /* Guitar: an octave down, warm, the box at ~210 Hz, the longest ring. */
    {"Kithara", -12, 210.0f, 1.2f, 3.0f, 0.55f, 0.35f},
};

static const uint8_t PRESET_POTS[PLUCK_INSTRUMENTS][PLUCK_NPARAMS] = {
    {100, 76, 57, 95, 110},         /* Bouzouki (polish: more body, softer pick, less damp, more sustain) */
    {96, 121, 82, 76, 110},         /* Tzouras */
    {102, 127, 95, 64, 110},        /* Baglamas */
    {70, 70, 44, 108, 110},         /* Kithara */
};

static float norm(uint8_t v) { return (float)v * (1.0f / 127.0f); }
float pluck_line_hz(uint8_t n) { return 440.0f * fm_exp2f(((float)n - 69.0f) / 12.0f); }

/* a resonant lowpass (RBJ cookbook) for the body, from its frequency and Q */
static void body_coeffs(pluck_voice_t *v, float fc, float q)
{
    float w0 = 6.28318530718f * fc / PLUCK_SR;
    float cw = fm_cosf(w0), alpha = fm_sinf(w0) / (2.0f * q), a0 = 1.0f + alpha;
    float b0 = (1.0f - cw) * 0.5f;
    v->body_b0 = b0 / a0;
    v->body_b1 = (1.0f - cw) / a0;
    v->body_b2 = b0 / a0;
    v->body_a1 = -2.0f * cw / a0;
    v->body_a2 = (1.0f - alpha) / a0;
}

static float clamp_len(float len)
{
    if (len < 8.0f)
        return 8.0f;
    if (len > (float)(PLUCK_LINE - 2))
        return (float)(PLUCK_LINE - 2);
    return len;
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

void pluck_set(pluck_t *s, int p, uint8_t v)
{
    float x;
    if (!s || p < 0 || p >= PLUCK_NPARAMS)
        return;
    x = norm(v);
    switch (p) {
    case PLUCK_BODY: s->body = x; break;
    case PLUCK_PICK: s->pick = x; break;
    case PLUCK_DAMP: s->damp = x; break;
    case PLUCK_SUSTAIN: s->sustain = x; break;
    case PLUCK_VOLUME: s->volume = x * 0.6f; break;
    }
}

uint8_t pluck_get(const pluck_t *s, int p)
{
    float x = 0.0f;
    if (!s || p < 0 || p >= PLUCK_NPARAMS)
        return 0;
    switch (p) {
    case PLUCK_BODY: x = s->body; break;
    case PLUCK_PICK: x = s->pick; break;
    case PLUCK_DAMP: x = s->damp; break;
    case PLUCK_SUSTAIN: x = s->sustain; break;
    case PLUCK_VOLUME: x = s->volume / 0.6f; break;
    }
    return (uint8_t)(fm_clampf(x, 0.0f, 1.0f) * 127.0f + 0.5f);
}

int pluck_instrument_count(void) { return PLUCK_INSTRUMENTS; }
const char *pluck_instrument_name(int i)
{
    return i >= 0 && i < PLUCK_INSTRUMENTS ? PRESETS[i].name : "";
}
uint8_t pluck_preset_value(int preset, int param)
{
    return preset >= 0 && preset < PLUCK_INSTRUMENTS && param >= 0 && param < PLUCK_NPARAMS ?
           PRESET_POTS[preset][param] : 0;
}

void pluck_load_instrument(pluck_t *s, int i)
{
    int p;
    if (!s || i < 0 || i >= PLUCK_INSTRUMENTS)
        return;
    s->instrument = i;
    for (p = 0; p < PLUCK_NPARAMS; p++)
        pluck_set(s, p, PRESET_POTS[i][p]);
    /* the body resonance follows the instrument (the BODY pot is its amount) */
    for (p = 0; p < PLUCK_VOICES; p++)
        body_coeffs(&s->voice[p], PRESETS[i].body_fc, PRESETS[i].body_q);
}

void pluck_init(pluck_t *s)
{
    int i;
    if (!s)
        return;
    for (i = 0; i < PLUCK_VOICES; i++) {
        pluck_voice_t *v = &s->voice[i];
        int k;
        for (k = 0; k < PLUCK_LINE; k++)
            v->line[k] = 0;
        v->pos = 0;
        v->len_f = v->target_len_f = 100.0f;
        v->ap_x = v->ap_y = v->ap_prev = 0.0f;
        v->g = 0.988f;
        v->env = 0.0f;
        v->body_x1 = v->body_x2 = v->body_y1 = v->body_y2 = 0.0f;
        v->note = v->active = v->gate = 0;
        v->age = 0;
    }
    s->age = 0;
    s->rng = 0x2545F491u;
    pluck_load_instrument(s, 0);
}

/* excite one voice's string: noise with a first difference (the plectrum), over
 * the part of the line the note uses. The two voices are the double course. */
static void excite(pluck_t *s, pluck_voice_t *v, float vel, float detune)
{
    float f = pluck_line_hz(v->note) * detune;
    float len_f = clamp_len(PLUCK_SR / f), prev = 0.0f, blend = s->pick;
    int ni = (int)len_f, i;
    if (ni < 8)
        ni = 8;
    if (ni > PLUCK_LINE - 2)
        ni = PLUCK_LINE - 2;
    v->len_f = v->target_len_f = len_f;
    /* the write pointer starts ni ahead of the read pointer, so the first read
     * is the excited segment (otherwise the loop would overwrite it unheard) */
    v->pos = ni;
    v->ap_x = v->ap_y = v->ap_prev = 0.0f;
    for (i = 0; i < ni; i++) {
        float e = (float)(((int32_t)(rng_next(&s->rng) >> 17) & 0x7FFF) - 16384) * (1.0f / 16384.0f);
        float d = e - prev;         /* the pick's snap: bright */
        float x = e * (1.0f - blend) + d * blend;
        /* a sine burst at the fundamental: white noise alone spreads its energy
         * over every harmonic, so the fundamental comes out ~16% of the noise.
         * The burst puts the string's body under the pick (a real plucked
         * string's fundamental is strong); the noise still gives the attack. */
        x += 0.6f * fm_sinf(6.28318530718f * (float)i / (float)ni);
        prev = e;
        v->line[i] = (int16_t)(fm_clampf(x * vel, -1.0f, 1.0f) * 32767.0f);
    }
    for (; i < PLUCK_LINE; i++)
        v->line[i] = 0;
    /* the loop gain from a target T60 (the time to -60 dB) at this note's
     * frequency: g = exp(-6.9 / (f * T60)). The decay time is then the same on
     * every note, and SUSTAIN / DAMP move it; the loop's lowpass still kills
     * the highs first (the pluck's character). */
    {
        float t60 = PRESETS[s->instrument].t60 * (0.5f + s->sustain) * (1.0f - 0.4f * s->damp);
        float f = pluck_line_hz(v->note) * detune;
        if (t60 < 0.2f)
            t60 = 0.2f;
        v->g = fm_expf(-6.907755279f / (f * t60));
    }
    if (v->g < 0.90f)
        v->g = 0.90f;
    if (v->g > 0.9995f)
        v->g = 0.9995f;
    v->env = 0.0f;
    v->gate = v->active = 1;
    v->age = ++s->age;
}

void pluck_note_on(pluck_t *s, uint8_t note, uint8_t velocity, int slide)
{
    int v;
    float vel;
    if (!s)
        return;
    if (!velocity) {
        pluck_note_off(s, note);
        return;
    }
    vel = 0.45f + 0.55f * norm(velocity);
    /* The transposed note, clamped: Kithara -12 on a note under 12 (or
     * Tzouras/Baglamas +12 over 115) wrapped a uint8 (244-255 / 128+). */
    {
        int tn = (int)note + PRESETS[s->instrument].transpose;
        tn = tn < 0 ? 0 : tn > 127 ? 127 : tn;
        note = (uint8_t)tn;
    }
    /* a slide: the sounding string glides to the new note, no new pluck */
    if (slide && s->voice[0].active && s->voice[0].gate) {
        for (v = 0; v < PLUCK_VOICES; v++) {
            pluck_voice_t *pv = &s->voice[v];
            float f = pluck_line_hz(note) *
                      (v ? 1.0040f : 1.0f);
            pv->target_len_f = clamp_len(PLUCK_SR / f);
            pv->note = note;
        }
        return;
    }
    for (v = 0; v < PLUCK_VOICES; v++) {
        pluck_voice_t *pv = &s->voice[v];
        pv->note = note;
        excite(s, pv, vel, v ? 1.0040f : 1.0f);
    }
}

void pluck_note_off(pluck_t *s, uint8_t note)
{
    int v;
    int tn;
    if (!s)
        return;
    tn = (int)note + PRESETS[s->instrument].transpose;   /* clamped, as in note_on */
    tn = tn < 0 ? 0 : tn > 127 ? 127 : tn;
    note = (uint8_t)tn;
    for (v = 0; v < PLUCK_VOICES; v++) {
        pluck_voice_t *pv = &s->voice[v];
        if (pv->active && pv->note == note)
            pv->gate = 0;
    }
}

void pluck_all_off(pluck_t *s)
{
    int v;
    if (!s)
        return;
    for (v = 0; v < PLUCK_VOICES; v++)
        s->voice[v].gate = 0;
}

void pluck_render(pluck_t *s, float *out, int n)
{
    int i, v;
    if (!s || !out || n <= 0)
        return;
    for (i = 0; i < n; i++) {
        float mix = 0.0f;
        for (v = 0; v < PLUCK_VOICES; v++) {
            pluck_voice_t *pv = &s->voice[v];
            float x, ap, lp, y, body;
            int ni, r;
            if (!pv->active)
                continue;
            /* the pluck's attack: 5 ms up, so a stolen string never clicks */
            if (pv->gate && pv->env < 1.0f) {
                pv->env += 1.0f / 220.0f;
                if (pv->env > 1.0f)
                    pv->env = 1.0f;
            } else if (!pv->gate) {
                pv->env *= 0.999f;              /* release: ~100 ms to silence */
                if (pv->env < 0.0005f) {
                    pv->env = 0.0f;
                    pv->active = 0;
                    continue;
                }
            }
            /* the slide: the delay length glides to its target */
            if (pv->len_f != pv->target_len_f) {
                float d = pv->target_len_f - pv->len_f;
                pv->len_f += d * 0.004f;
                if (d > -0.01f && d < 0.01f)
                    pv->len_f = pv->target_len_f;
            }
            /* the delay length, clamped so the fractional part stays in
             * [0, 1): a negative frac makes the allpass below unstable */
            pv->len_f = clamp_len(pv->len_f);
            ni = (int)pv->len_f;
            r = pv->pos - ni;
            if (r < 0)
                r += PLUCK_LINE;
            x = (float)pv->line[r] * (1.0f / 32768.0f);
            /* fractional delay: a first-order allpass, a = (1-frac)/(1+frac) */
            {
                float frac = pv->len_f - (float)ni, a = (1.0f - frac) / (1.0f + frac);
                ap = a * x + pv->ap_x - a * pv->ap_y;
                pv->ap_x = x;
                pv->ap_y = ap;
            }
            /* the loop's lowpass: a gentle average of this and the last sample
             * (the highs die first), times the loop gain (the string's ring).
             * Polish (2026-12-10): 0.6/0.4 instead of 0.5/0.5 — the harmonics
             * survive longer, so the note stays woody instead of going sine
             * after ~200 ms. */
            lp = 0.6f * ap + 0.4f * pv->ap_prev;
            pv->ap_prev = ap;
            y = lp * pv->g;
            pv->line[pv->pos] = (int16_t)(fm_clampf(y, -1.0f, 1.0f) * 32767.0f);
            pv->pos++;
            if (pv->pos >= PLUCK_LINE)
                pv->pos = 0;
            /* the body: a resonant lowpass, mixed by the BODY pot (0 = the bare
             * string, 1 = the box). The two voices stay at equal level: a balance
             * factor here cost a multiply in the inner loop and pushed
             * engine_render over its target budget; the 7-cent detune already
             * gives the double course its shimmer. */
            body = pv->body_b0 * y + pv->body_b1 * pv->body_x1 + pv->body_b2 * pv->body_x2 -
                   pv->body_a1 * pv->body_y1 - pv->body_a2 * pv->body_y2;
            pv->body_x2 = pv->body_x1;
            pv->body_x1 = y;
            pv->body_y2 = pv->body_y1;
            pv->body_y1 = body;
            mix += (y * (1.0f - s->body) + body * s->body) * pv->env;
        }
        out[i] = mix * s->volume;
    }
}
