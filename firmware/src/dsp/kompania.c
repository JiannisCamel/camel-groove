/* SPDX-License-Identifier: GPL-3.0-only */
/* Kompania accompaniment: see kompania.h. Float maths only, no libm. */
#include "kompania.h"
#include "fastmath.h"
#include "guitar_arena.h"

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
    /* E-Guitar (draft breakbeat) v17: the v14 sample 4 Jiannis picked
     * (guitar-4-metal-tight-dark, checks/guitar_samples_v14.py), with
     * the ChatGPT v16 transfer corrections: the string output is the
     * read (ap), not the loop feedback (y); the DI gain is calibrated
     * from the same-performance proof (checks/proof_guitar_v17.py),
     * not 0.55; and the string loop runs at half rate so the low
     * register (MIDI 36..59 for the generated phrase) fits the
     * 384 line without octave folding. String, DI colour and amp live
     * in the full-rate renderer below with the script's own
     * coefficients; of this preset only gain (mix seating) and strum
     * (~7 ms, the script's 0.007 s) are used. */
    {2800.0f, 1.0f, 0.22f, 1.60f, 0.98f, 0.55f, 0, 1.0f, 1.30f, 309},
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

/* the script's clip(): rational, asymmetric (asym 0.25) */
static float gclip(float x, float drive)
{
    float y = x * drive;
    float ay = y < 0.0f ? -y : y;
    return y / (1.0f + ay * (y < 0.0f ? 1.25f : 0.75f));
}


/* ===== Full-rate common guitar renderer (prototype 2026-12-18) =====
 * One renderer for emulator, host and FM-1: the balance exact-A
 * algorithm (full-rate Karplus-Strong, second polarization, pickup
 * comb, separate pick transient, 81-tap 4x oversampled clips, C+ cone
 * 0.22@2300 / 0.36@3300, final gclip 1.80, makeup 3.60) with Q15
 * string/pick storage and float32 maths. No double, no libm, no
 * half-rate branch. Declared approximations vs exact-A double:
 *  - excitation/pick noise is sum-of-three-uniforms (unit variance)
 *    instead of Box-Muller gaussian;
 *  - the pick transient is generated on the fly with a fixed gain
 *    (median peak matched to the peak-normalised reference, measured
 *    over 300 bursts) instead of pre-rendered peak normalisation;
 *  - a stolen item fades 5 ms in place and the new note starts after
 *    the fade, instead of overlapping fade copies (5 ms later attack
 *    on steals only);
 *  - string/comb storage is Q15, amp/clip state float32.
 * State lives in the guitar arena (guitar_arena.h): pool overlay with
 * io_buf/lz_head/perf buffers, no function removed. */
#define FR_BUF 680            /* > MIDI 36 period 674.3 + interp */
#define FR_ITEMS 3
typedef struct {
    int16_t buf[FR_BUF];
    int16_t comb[64];
    float n_f, g, prev;
    int32_t age, gate, ring;
    uint16_t wpos, pd, cpos;
    uint8_t active, palm;
} fr_string_t;
typedef struct {
    fr_string_t main_s, pol_s;
    float pol_env, palm_env;
    int32_t delay, ring, age, fade_left;
    uint32_t seq;
    float pend_vel, pend_detune;
    int32_t pend_delay, pend_ring;
    uint8_t active, has_pol, pending, pend_note, pend_palm, pend_pick;
} fr_item_t;
typedef struct {
    float hp_x1, hp_x2, hp_y1, hp_y2, lp_x1, lp_x2, lp_y1, lp_y2;
    float env, gain;
    int32_t pos;
    uint8_t active;
} fr_pick_t;
typedef struct { float x1, x2, y1, y2; } fr_bq_t;
typedef struct {
    float xh[32];
    float ch[128];
    int32_t xp, cp;
} fr_clip_t;
typedef struct {
    fr_item_t items[FR_ITEMS];
    fr_pick_t picks[4];
    fr_clip_t clips[2];
    fr_bq_t f[7];
    float lp_x, lp_y, dc_x, dc_y;
    int16_t noise_q[128];
    uint32_t seq_ctr;
} fr_state_t;
_Static_assert(sizeof(fr_state_t) <= GUITAR_ARENA_SIZE, "guitar state fits arena");
#ifdef X0X_HOST
#define FR_POOL
#else
#define FR_POOL __attribute__((section(".pool")))
#endif
static uint8_t fr_arena[GUITAR_ARENA_SIZE] __attribute__((aligned(4))) FR_POOL;
static volatile uint8_t fr_borrowed, fr_ack, fr_active_shadow;
uint8_t *guitar_arena(void) { return fr_arena; }
static fr_state_t *fr(void) { return (fr_state_t *)fr_arena; }
static void fr_reset(void)
{
    uint32_t i;
    for (i = 0; i < sizeof(fr_state_t); i++)
        fr_arena[i] = 0;
    fr_active_shadow = 0;
}
void guitar_arena_borrow(void)
{
    fr_borrowed = 1;
    fr_ack = 0;
#ifndef X0X_HOST
    if (fr_active_shadow) {
        /* let the audio render see the borrow and stop touching the
         * arena before the caller reuses it (save/load/perf only,
         * transport stopped; the cap only guards a stopped ISR) */
        uint32_t spin;
        for (spin = 0; spin < 5000000u && !fr_ack; spin++)
            ;
    }
#endif
    fr_active_shadow = 0;
}
static float fr_gauss(kompania_t *s)
{
    float e = 0.0f;
    int k;
    for (k = 0; k < 3; k++)
        e += (float)(((int32_t)(rng_next(&s->rng) >> 17) & 0x7FFF) - 16384) *
             (1.0f / 16384.0f);
    return e;
}
static int16_t fr_q15(float x)
{
    return (int16_t)(fm_clampf(x, -1.0f, 1.0f) * 32767.0f);
}
static void fr_excite(kompania_t *s, fr_string_t *st, int note, float vel,
                      int palm, float detune, int32_t ring)
{
    fr_state_t *F = fr();
    float f = note_hz((uint8_t)note) * fm_exp2f(detune * (1.0f / 1200.0f));
    float n_f = KOMP_SR / f, a, sm = 0.0f, peak = 0.0f, t60;
    int exc_len = (int)(n_f + 0.999f) + 2;
    int d = (int)(0.13f * n_f), w = (int)(0.12f * n_f), i;
    if (d < 1) d = 1;
    if (w < 3) w = 3;
    if (exc_len > FR_BUF) exc_len = FR_BUF;
    for (i = 0; i <= d; i++)
        F->noise_q[i & 127] = fr_q15(fr_gauss(s) * 0.25f);
    a = 0.62f - 0.48f * vel;
    if (a < 0.08f) a = 0.08f;
    for (i = 0; i < exc_len; i++) {
        float e = (float)F->noise_q[i & 127] * 4.0f * (1.0f / 32768.0f);
        float ahead = (float)F->noise_q[(i + d) & 127] * 4.0f * (1.0f / 32768.0f);
        float comb, pulse = 0.0f, exc;
        F->noise_q[(i + d + 1) & 127] = fr_q15(fr_gauss(s) * 0.25f);
        comb = e - 0.72f * ahead;
        sm = (1.0f - a) * comb + a * sm;
        if (i < w) {
            float sn = fm_sinf(3.14159265f * (float)i / (float)(w - 1));
            pulse = 0.55f * sn * sn * (palm ? 0.5f : 1.0f);
        }
        exc = sm + pulse;
        st->buf[i] = fr_q15(exc * 0.5f);
        if (fm_fabsf(exc) > peak) peak = fm_fabsf(exc);
    }
    for (; i < FR_BUF; i++)
        st->buf[i] = 0;
    if (peak > 0.0f) {
        float scale = vel / (peak * 0.5f);
        for (i = 0; i < exc_len; i++)
            st->buf[i] = fr_q15((float)st->buf[i] * (1.0f / 32768.0f) * scale);
    }
    for (i = 0; i < 64; i++)
        st->comb[i] = 0;
    st->wpos = (uint16_t)(exc_len % FR_BUF);
    st->n_f = n_f;
    st->prev = 0.0f;
    t60 = palm ? 0.38f : 380.0f / f;
    if (t60 > 3.2f) t60 = 3.2f;
    st->g = fm_expf(-6.9077553f / (f * t60));
    st->pd = (uint16_t)(0.08f * n_f);
    if (st->pd < 1) st->pd = 1;
    st->cpos = 0;
    st->gate = (int32_t)((palm ? 0.45f : 0.70f) * KOMP_SR);
    st->ring = ring;
    st->age = 0;
    st->palm = (uint8_t)palm;
    st->active = 1;
}
static float fr_string_sample(fr_string_t *st, float palm_env)
{
    float fr_frac, x, y, out;
    int ni, idx;
    if (!st->active || st->age >= st->ring) { st->active = 0; return 0.0f; }
    ni = (int)st->n_f;
    fr_frac = st->n_f - (float)ni;
    idx = (int)st->wpos - ni - 1;
    while (idx < 0) idx += FR_BUF;
    x = (float)st->buf[idx] * (1.0f / 32768.0f) * fr_frac +
        (float)st->buf[idx + 1 >= FR_BUF ? 0 : idx + 1] * (1.0f / 32768.0f) *
        (1.0f - fr_frac);
    y = st->g * ((st->palm ? 0.52f : 0.76f) * x +
                 (st->palm ? 0.48f : 0.24f) * st->prev);
    st->prev = x;
    st->buf[st->wpos] = fr_q15(y);
    st->wpos = (uint16_t)(st->wpos + 1 >= FR_BUF ? 0 : st->wpos + 1);
    out = x - 0.45f * (st->age >= st->pd ?
              (float)st->comb[(st->cpos - st->pd) & 63] * (1.0f / 32768.0f) : 0.0f);
    st->comb[st->cpos & 63] = fr_q15(x);
    st->cpos++;
    if (st->palm)
        out *= palm_env;
    if (st->age > st->gate) {
        int32_t m = (int32_t)(0.08f * KOMP_SR);
        if (st->age >= st->gate + m) out = 0.0f;
        else out *= 1.0f - (float)(st->age - st->gate) / (float)(m - 1);
    }
    st->age++;
    return out;
}
static void fr_pick_start(kompania_t *s, float vel, int palm)
{
    fr_state_t *F = fr();
    fr_pick_t *p = 0;
    int i;
    (void)s;
    for (i = 0; i < 4; i++) if (!F->picks[i].active) { p = &F->picks[i]; break; }
    if (!p) p = &F->picks[0];
    *p = (fr_pick_t){0};
    p->env = 1.0f;
    /* fixed gain: median peak of the filtered burst is 0.961 of the
     * peak-normalised reference (300-burst measurement), so this lands
     * the median pick peak on the reference 0.09/0.045 * vel */
    p->gain = (palm ? 0.045f : 0.09f) * vel * (1.0f / 0.961f);
    p->active = 1;
}
static float fr_pick_sample(kompania_t *s, fr_pick_t *p)
{
    float v, y;
    if (!p->active) return 0.0f;
    v = fr_gauss(s) * p->env;
    p->env *= 0.992472f;               /* exp(-1/(0.003*44100)) */
    y = 0.78493942f * v - 1.56987885f * p->hp_x1 + 0.78493942f * p->hp_x2 +
        1.52308027f * p->hp_y1 - 0.61667743f * p->hp_y2;
    p->hp_x2 = p->hp_x1; p->hp_x1 = v; p->hp_y2 = p->hp_y1; p->hp_y1 = y; v = y;
    y = 0.16008914f * v + 0.32017829f * p->lp_x1 + 0.16008914f * p->lp_x2 +
        0.59437295f * p->lp_y1 - 0.23472953f * p->lp_y2;
    p->lp_x2 = p->lp_x1; p->lp_x1 = v; p->lp_y2 = p->lp_y1; p->lp_y1 = y;
    if (++p->pos >= 706) p->active = 0;
    return y * p->gain;
}
static void fr_item_excite(kompania_t *s, fr_item_t *it, int note, float vel,
                           int palm, float detune, int32_t delay, int pick,
                           int32_t ring)
{
    fr_state_t *F = fr();
    it->delay = delay; it->ring = ring; it->age = 0; it->active = 1;
    it->fade_left = 0; it->pending = 0;
    it->seq = ++F->seq_ctr;
    it->pol_env = 1.0f;
    it->palm_env = 1.0f;
    fr_excite(s, &it->main_s, note, vel, palm, detune, ring);
    it->has_pol = (uint8_t)!palm;
    if (!palm)
        fr_excite(s, &it->pol_s, note, vel * 0.55f, 0, detune + 4.0f, ring);
    else
        it->pol_s.active = 0;
    if (pick) fr_pick_start(s, vel, palm);
    fr_active_shadow = 1;
}
static void fr_string_event(kompania_t *s, int note, float vel, int palm,
                            float detune, int32_t delay, int pick, int32_t ring)
{
    fr_state_t *F = fr();
    int cap = s->voice_cap < 1 ? 1 : s->voice_cap > FR_ITEMS ? FR_ITEMS : s->voice_cap;
    int i, idx = -1;
    fr_item_t *it;
    for (i = 0; i < cap; i++)
        if (!F->items[i].active || F->items[i].age >= F->items[i].ring) { idx = i; break; }
    if (idx < 0) {
        idx = 0;
        for (i = 1; i < cap; i++)
            if (F->items[i].seq < F->items[idx].seq) idx = i;
        it = &F->items[idx];
        if (it->active && it->fade_left <= 0) {
            /* steal: 5 ms fade in place, new note right after */
            it->pending = 1;
            it->pend_note = (uint8_t)note;
            it->pend_vel = vel;
            it->pend_palm = (uint8_t)palm;
            it->pend_detune = detune;
            it->pend_delay = delay;
            it->pend_pick = (uint8_t)pick;
            it->pend_ring = ring;
            it->fade_left = 220;
            it->seq = ++F->seq_ctr;
            if (pick) fr_pick_start(s, vel, palm);
            fr_active_shadow = 1;
            return;
        }
    }
    fr_item_excite(s, &F->items[idx], note, vel, palm, detune, delay, pick, ring);
}
static void fr_event(kompania_t *s, int note, float vel, int mode)
{
    if (fr_borrowed) { fr_reset(); fr_borrowed = 0; }
    if (vel > s->gtr_state[4])            /* filter ENV trigger */
        s->gtr_state[4] = vel;
    if (mode == 2) {
        fr_string_event(s, note, vel, 0, 0.0f, 0, 1, (int32_t)(1.8f * KOMP_SR));
        if (s->voice_cap >= 2)
            fr_string_event(s, note + 7, vel * 0.92f, 0, 2.0f, 309, 0,
                            (int32_t)(1.8f * KOMP_SR));
    } else if (mode == 1) {
        fr_string_event(s, note, vel, 1, 0.0f, 0, 1, (int32_t)(0.5f * KOMP_SR));
    } else {
        fr_string_event(s, note, vel, 0, 0.0f, 0, 1, (int32_t)(0.9f * KOMP_SR));
    }
}
static float fr_item_sample(kompania_t *s, fr_item_t *it)
{
    float v;
    if (!it->active) return 0.0f;
    if (it->delay > 0) { it->delay--; return 0.0f; }
    v = fr_string_sample(&it->main_s, it->palm_env);
    if (it->has_pol)
        v += 0.38f * it->pol_env * fr_string_sample(&it->pol_s, 1.0f);
    it->pol_env *= 0.9999352f;         /* exp(-1/(0.35*44100)) */
    it->palm_env = 0.22f + (it->palm_env - 0.22f) * 0.999547f;
    it->age++;
    if (it->fade_left > 0) {
        v *= (float)it->fade_left * (1.0f / 220.0f);
        if (--it->fade_left == 0) {
            if (it->pending) {
                fr_item_excite(s, it, it->pend_note, it->pend_vel,
                               it->pend_palm, it->pend_detune, it->pend_delay,
                               0, it->pend_ring);
            } else
                it->active = 0;
        }
        return v;
    }
    if (it->age >= it->ring) it->active = 0;
    return v;
}
static float fr_bq(fr_bq_t *st, float x, float b0, float b1, float b2,
                   float a1, float a2)
{
    float y = b0 * x + b1 * st->x1 + b2 * st->x2 - a1 * st->y1 - a2 * st->y2;
    st->x2 = st->x1; st->x1 = x; st->y2 = st->y1; st->y1 = y;
    return y;
}
static const float fr_h[81] = {
    -3.5799115460860894e-19f,-0.00028264938737265766f,-0.0005257919547148049f,-0.00047541697858832777f,
    9.272602642876294e-19f,0.0007316285045817494f,0.0012546327197924256f,0.0010630798060446978f,
    -1.7472804912656683e-18f,-0.0014830129221081734f,-0.002447708509862423f,-0.002006531460210681f,
    2.803559321018067e-18f,0.002651272574439645f,0.004278788808733225f,0.003438489744439721f,
    -4.045988116590318e-18f,-0.004394791088998318f,-0.006995819043368101f,-0.005554971285164356f,
    5.3912075449572366e-18f,0.006966729182749987f,0.011012870818376541f,0.008698813617229462f,
    -6.730639604168428e-18f,-0.010855771601200104f,-0.017172133550047874f,-0.013606373220682144f,
    7.943245850321151e-18f,0.01724308542907238f,0.027647431939840317f,0.022320836782455444f,
    -8.911163799474564e-18f,-0.030033588409423828f,-0.05047110468149185f,-0.043494436889886856f,
    9.535783596444993e-18f,0.07413570582866669f,0.1583690196275711f,0.22490814328193665f,
    0.2501591444015503f,0.22490814328193665f,0.1583690196275711f,0.07413570582866669f,
    9.535783596444993e-18f,-0.043494436889886856f,-0.05047110468149185f,-0.030033588409423828f,
    -8.911163799474564e-18f,0.022320836782455444f,0.027647431939840317f,0.01724308542907238f,
    7.943245850321151e-18f,-0.013606373220682144f,-0.017172133550047874f,-0.010855771601200104f,
    -6.730639604168428e-18f,0.008698813617229462f,0.011012870818376541f,0.006966729182749987f,
    5.3912075449572366e-18f,-0.005554971285164356f,-0.006995819043368101f,-0.004394791088998318f,
    -4.045988116590318e-18f,0.003438489744439721f,0.004278788808733225f,0.002651272574439645f,
    2.803559321018067e-18f,-0.002006531460210681f,-0.002447708509862423f,-0.0014830129221081734f,
    -1.7472804912656683e-18f,0.0010630798060446978f,0.0012546327197924256f,0.0007316285045817494f,
    9.272602642876294e-19f,-0.00047541697858832777f,-0.0005257919547148049f,-0.00028264938737265766f,
    -3.5799115460860894e-19f,
};
static float fr_clip_os(fr_clip_t *c, float x, float drive)
{
    float y = 0.0f;
    int j, k, m;
    c->xh[c->xp & 31] = x; c->xp++;
    for (j = 0; j < 4; j++) {
        float u = 0.0f, v;
        for (k = 0; j + 4 * k < 81; k++)
            u += 4.0f * fr_h[j + 4 * k] * c->xh[(c->xp - 1 - k) & 31];
        v = u * drive;
        v = v / (1.0f + fm_fabsf(v) * (1.0f - 0.25f * (v < 0.0f ? -1.0f : 1.0f)));
        c->ch[c->cp & 127] = v; c->cp++;
    }
    for (m = 0; m < 81; m++)
        y += fr_h[m] * c->ch[(c->cp - 1 - m) & 127];
    return y;
}
static int fr_active(void)
{
    fr_state_t *F;
    int i;
    if (fr_borrowed) return fr_active_shadow;
    F = fr();
    for (i = 0; i < FR_ITEMS; i++) if (F->items[i].active) return 1;
    for (i = 0; i < 4; i++) if (F->picks[i].active) return 1;
    return 0;
}
static void fr_all_off(void)
{
    fr_state_t *F;
    int i;
    fr_active_shadow = 0;
    fr_ack = 1;
    if (fr_borrowed) return;
    F = fr();
    for (i = 0; i < FR_ITEMS; i++) { F->items[i].active = 0; F->items[i].pending = 0; }
    for (i = 0; i < 4; i++) F->picks[i].active = 0;
}
static void fr_render(kompania_t *s, float *out, int n, float out_gain)
{
    fr_state_t *F;
    int i, v, cb;
    /* SYNTH 3 tone knobs (gtr_state): the speaker lowpass f[2] is an
     * RBJ LP at 5600 Hz Q0.707 exactly, so CUTOFF/RESO/ENV move that
     * one biquad and centre keeps the approved coefficients and gain exactly.
     * Coefficients glide at control rate (16 samples) like synth3. */
    float *gt = s->gtr_state;
    int tone_on = gt[0] != 64.0f || gt[1] != 64.0f || gt[2] != 64.0f;
    float drive_mul = gt[3] == 64.0f ? 1.0f
                    : fm_exp2f((gt[3] - 64.0f) * (1.0f / 32.0f));
    float makeup = drive_mul == 1.0f && gt[7] == 1.0f
                 ? out_gain * 3.60f
                 : out_gain * gt[7] * 3.60f /
                   (0.75f + 0.25f * drive_mul);
    if (fr_borrowed) { fr_ack = 1; return; }
    F = fr();
    for (cb = 0; cb < n; cb += 16) {
        int m = n - cb > 16 ? 16 : n - cb;
        float sb0 = 0.10017405f, sb1 = 0.20034811f, sb2 = 0.10017405f;
        float sa1 = -0.92715371f, sa2 = 0.32784993f;
        if (tone_on) {
            float d = gt[0] - 64.0f;
            float logfc = 12.451211f + (d < 0.0f ? d * (1.0f / 16.0f)
                                                  : d * (1.0f / 36.0f))
                        + (gt[2] - 64.0f) * (1.0f / 64.0f) * 1.6f * gt[4];
            float qt = gt[1] <= 64.0f
                     ? 0.5f + gt[1] * (0.20710678f / 64.0f)
                     : 0.70710678f * fm_exp2f((gt[1] - 64.0f) *
                                              (1.0f / 18.0f));
            float fc, w, cw, alpha, a0;
            if (logfc < 7.965784f) logfc = 7.965784f;   /* 250 Hz */
            if (logfc > 13.772589f) logfc = 13.772589f; /* 14 kHz */
            if (qt > 7.0f) qt = 7.0f;
            gt[5] += (logfc - gt[5]) * 0.25f;
            gt[6] += (qt - gt[6]) * 0.25f;
            fc = fm_exp2f(gt[5]);
            w = 6.28318530718f * fc / KOMP_SR;
            cw = fm_cosf(w);
            alpha = fm_sinf(w) / (2.0f * gt[6]);
            a0 = 1.0f + alpha;
            sb0 = (1.0f - cw) * 0.5f / a0;
            sb1 = (1.0f - cw) / a0;
            sb2 = sb0;
            sa1 = (-2.0f * cw) / a0;
            sa2 = (1.0f - alpha) / a0;
        }
        gt[4] *= 0.99799f;                /* ENV decay ~180 ms */
    for (i = cb; i < cb + m; i++) {
        float di = 0.0f, x, y, base;
        uint8_t q = s->canon_head;
        while (q != s->canon_tail) {
            if (--s->canon[q].left <= 0) {
                uint8_t cn = s->canon[q].note, cm = s->canon[q].mode;
                float cv = s->canon[q].vel;
                s->canon_head = (uint8_t)((q + 1) & 15);
                fr_event(s, cn, cv, cm);
                q = s->canon_head;
            } else
                q = (uint8_t)((q + 1) & 15);
        }
        for (v = 0; v < FR_ITEMS; v++) di += fr_item_sample(s, &F->items[v]);
        for (v = 0; v < 4; v++) di += fr_pick_sample(s, &F->picks[v]);
        x = di * 0.62f;
        x = fr_bq(&F->f[0], x, 0.98947746f, -1.97895492f, 0.98947746f,
                  -1.97884419f, 0.97906565f);
        x = x - 0.30f * fr_bq(&F->f[1], x, 0.01864483f, 0.0f, -0.01864483f,
                               -1.96156300f, 0.96271034f);
        y = fr_clip_os(&F->clips[0], drive_mul == 1.0f ? x : x * drive_mul, 1.25f);
        { float yy = 0.31295616f * (y + F->lp_x) + 0.37408768f * F->lp_y;
          F->lp_x = y; F->lp_y = yy; y = yy; }
        y = fr_clip_os(&F->clips[1], y, 1.58f);
        y = tone_on ? fr_bq(&F->f[2], y, sb0, sb1, sb2, sa1, sa2)
                    : fr_bq(&F->f[2], y, 0.10017405f, 0.20034811f,
                            0.10017405f, -0.92715371f, 0.32784993f);
        base = y;
        y = base
          + 0.22f * fr_bq(&F->f[3], base, 0.14187351f, 0.0f, -0.14187351f,
                          -1.62492588f, 0.71625299f)
          + 0.36f * fr_bq(&F->f[4], base, 0.19323202f, 0.0f, -0.19323202f,
                          -1.43845300f, 0.61353595f)
          + 0.20f * fr_bq(&F->f[5], base, 0.06032889f, 0.0f, -0.06032889f,
                          -1.86391285f, 0.87934223f);
        y = y - 0.1587f * fr_bq(&F->f[6], y, 0.05874738f, 0.0f, -0.05874738f,
                                -1.87315064f, 0.88250524f);
        { float yy = y - F->dc_x + 0.995f * F->dc_y;
          F->dc_x = y; F->dc_y = yy; y = yy; }
        y = gclip(y, 1.80f);
        out[i] += y * makeup;
    }
    }
    fr_active_shadow = (uint8_t)fr_active();
}

static void amp_reset(kompania_t *s)
{
    int i;
    for (i = 0; i < KOMP_VOICES; i++) {
        s->voice[i].active = 0;
        s->voice[i].gate_left = 0;
        s->voice[i].delay_left = 0;
        s->voice[i].fade_left = 0;
        s->voice[i].pending_mode = 255;
        s->voice[i].age = 0;
    }
    s->canon_head = s->canon_tail = 0;
    s->gtr_state[4] = 0.0f;     /* tone env/glide restart; knobs persist */
    s->gtr_state[5] = 12.451211f;
    s->gtr_state[6] = 0.70710678f;
    if (fr_borrowed) {          /* arena is the borrower's right now;
                                 * the next guitar event resets it */
        fr_active_shadow = 0;
        fr_ack = 1;
        return;
    }
    fr_reset();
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
        amp_reset(s);           /* no stale chop string / DI-amp state */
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
        pv->note = pv->active = pv->palm = 0;
        pv->age = 0; pv->fade_left = 0; pv->pending_mode = 255;
    }
    s->voice_cap = KOMP_VOICES;
    s->last_up = 0;
    s->level = level_from_pot(80);
    s->damp = norm(64);
    s->dens = 48;
    s->rng = 0x2545F491u;
    s->gtr_state[0] = s->gtr_state[1] = 64.0f;   /* tone knobs centred */
    s->gtr_state[2] = s->gtr_state[3] = 64.0f;
    s->gtr_state[4] = 0.0f;
    s->gtr_state[5] = 12.451211f;                 /* log2(5600) */
    s->gtr_state[6] = 0.70710678f;
    s->gtr_state[7] = 1.0f;                       /* LEVEL 127 */
    s->canon_head = s->canon_tail = 0;
    load_instrument(s, 0);
}

void kompania_guitar_tone(kompania_t *s, int cutoff, int reso, int env,
                          int mod, int level)
{
    if (!s)
        return;
    s->gtr_state[0] = (float)(cutoff < 0 ? 0 : cutoff > 127 ? 127 : cutoff);
    s->gtr_state[1] = (float)(reso < 0 ? 0 : reso > 127 ? 127 : reso);
    s->gtr_state[2] = (float)(env < 0 ? 0 : env > 127 ? 127 : env);
    s->gtr_state[3] = (float)(mod < 0 ? 0 : mod > 127 ? 127 : mod);
    s->gtr_state[7] = (float)(level < 0 ? 0 : level > 127 ? 127 : level) /
                      127.0f;   /* division: 127/127 = 1 exactly */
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
 * Kompania instruments 0/1 only -- the E-Guitar is the fr_* renderer below. */
static void excite(kompania_t *s, komp_voice_t *v, float vel)
{
    const komp_preset_t *pr = &PRESETS[s->instrument];
    float f = note_hz((uint8_t)(v->note + pr->transpose));
    float len_f = KOMP_SR / f - 0.22f, prev = 0.0f;
    float blend = pr->pick;         /* tuning compensation (0.2.36) */
    int ni, i;
    if (len_f < 8.0f)
        len_f = 8.0f;
    if (len_f > (float)(KOMP_LINE - 2))
        len_f = (float)(KOMP_LINE - 2);
    ni = (int)len_f;
    v->len_f = len_f;
    {   /* allpass coeff once, at excitation (0.2.26: was a divide/sample) */
        v->ap_a = len_f - (float)ni;   /* linear-read fraction (script) */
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
    v->palm = 0;
    v->active = 1;
}

/* Guard string priority by strum direction (draft): notes are root,
 * third, fifth. A down-strum accents the bass side, so cap 2 keeps
 * root+third and cap 1 the root; an up-strum accents the treble side,
 * so cap 2 keeps fifth+third and cap 1 the fifth (the Synth 1 bass
 * already carries the root). The third -- the chord's quality -- is
 * kept at cap 2 either way. rank 0 = first struck, most important. */
static int komp_rank(int v, int up) { return up ? (KOMP_VOICES - 1 - v) : v; }

void kompania_guitar(kompania_t *s, uint8_t note, float velocity, int mode,
                     int32_t canon_delay)
{
    if (!s || s->level <= 0.0f || s->instrument != 2)
        return;
    s->last_up = 0;
    fr_event(s, note, fm_clampf(velocity, 0.0f, 1.0f), mode);
    if (canon_delay > 0) {
        uint8_t next = (uint8_t)((s->canon_tail + 1) & 15);
        if (next != s->canon_head) {    /* queue full: drop, never block */
            s->canon[s->canon_tail].left = canon_delay;
            s->canon[s->canon_tail].vel = velocity * 0.38f; /* C2: canon is a quiet echo layer, not a second guitar (Jiannis: too many heavy layers) */
            s->canon[s->canon_tail].note = note;
            s->canon[s->canon_tail].mode = (uint8_t)mode;
            s->canon_tail = next;
        }
    }
}

void kompania_chop(kompania_t *s, const uint8_t notes[KOMP_VOICES], float velocity, int up)
{
    int v;
    float vel;
    if (!s || !notes || s->level <= 0.0f)
        return;
    if (s->instrument == 2) {           /* guitar: down = accent, up = chug */
        kompania_guitar(s, notes[0], velocity, up ? 1 : 2, 0);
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
    if (s->instrument == 2) {
        s->gtr_state[4] = 0.0f;
        fr_all_off();
        s->canon_head = s->canon_tail = 0;
        for (v = 0; v < KOMP_VOICES; v++) {
            s->voice[v].pending_mode = 255;
            s->voice[v].fade_left = 0;
        }
    }
}

int kompania_active(const kompania_t *s)
{
    int v;
    if (s && s->instrument == 2 && (fr_active() || s->canon_head != s->canon_tail)) return 1;
    if (!s)
        return 0;
    for (v = 0; v < KOMP_VOICES; v++)
        if (s->voice[v].active || s->voice[v].pending_mode != 255)
            return 1;
    return s->canon_head != s->canon_tail;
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
    if (s->instrument == 2 && !fr_borrowed) {
        fr_state_t *F = fr();
        for (v = max_voices; v < FR_ITEMS; v++)
            if (F->items[v].active && F->items[v].fade_left <= 0) {
                F->items[v].pending = 0;
                F->items[v].fade_left = 220;
            }
    }
}

void kompania_render_add(kompania_t *s, float *out, int n)
{
    int i, v;
    float body_mix, dry_mix, out_gain;
    if (!s || !out || n <= 0 || s->level <= 0.0f)
        return;
    out_gain = s->level * 1.2f * PRESETS[s->instrument].gain;
    if (s->instrument == 2) {          /* E-Guitar: full-rate common
                                        * renderer, same code everywhere */
        fr_render(s, out, n, out_gain);
        return;
    }
    body_mix = PRESETS[s->instrument].body_mix;
    dry_mix = 1.0f - body_mix;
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
                    pv->env += 1.0f / 110.0f;       /* ~2.5 ms chop swell */
                    if (pv->env > 1.0f)
                        pv->env = 1.0f;
                }
            } else {
                pv->env *= 0.994f;      /* palm fade */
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
                float x1 = (float)pv->line[(r + 1) % KOMP_LINE] *
                           (1.0f / 32768.0f);
                ap = x + pv->ap_a * (x1 - x);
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
