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
     * 0.2.55 cleaner string (pots only, measured on the host): less pick
     * snap, a little more body and damping -- the attack's noise ratio
     * fell ~10% and harmonics 2-8 rose ~1.5-3 dB against the fundamental
     * at the same level, so the string reads clearer, less sine-like.
     * Only t60 / body_fc / body_q are read from here; pick / damp are the
     * pots' defaults below (kept in sync). */
    {"Bouzouki", 0, 420.0f, 1.3f, 2.3f, 0.60f, 0.33f},   /* draft: sharper/live, less filtered */
    /* Tzouras: a smaller bouzouki, an octave up, shorter and brighter. */
    {"Tzouras", 12, 760.0f, 1.8f, 1.6f, 0.79f, 0.46f},   /* 0.2.36: smaller box, higher resonance */
    /* Baglamas: the smallest, highest and brightest, the shortest ring.
     * 0.2.55: the same cleaner-string pots as the bouzouki (less pick
     * snap, more body/damping; attack noise ratio -9% at D5, level kept). */
    {"Baglamas", 12, 920.0f, 1.4f, 1.2f, 0.68f, 0.61f},
    /* Guitar: an octave down, warm, the box at ~210 Hz, the longest ring. */
    {"Kithara", -12, 260.0f, 1.2f, 3.0f, 0.60f, 0.28f},
    /* E-Guitar (draft breakbeat): synthesized electric guitar, no
     * samples -- the same Karplus string through a distortion
     * waveshaper + cabinet lowpass in pluck_render. Body resonance
     * is the cabinet presence; BODY pot = drive amount. */
    {"E-Guitar", 0, 2300.0f, 1.0f, 1.15f, 0.92f, 0.62f}, /* v10 ChatGPT exact: body 2300 Hz Q1.0 */
};

static const uint8_t PRESET_POTS[PLUCK_INSTRUMENTS][PLUCK_NPARAMS] = {
    {48, 82, 46, 88, 100},    /* Bouzouki draft: less body filter, more pick, highs live, level kept */
    {50, 100, 58, 80, 110},        /* Tzouras */
    {56, 86, 78, 70, 93},          /* Baglamas 0.2.55: cleaner string (was 48/104/66/70/96) */
    {45, 76, 36, 108, 90},         /* Kithara */
    {78, 112, 72, 58, 96},         /* E-Guitar v4: pick forward, level seated in band */
};

static float norm(uint8_t v) { return (float)v * (1.0f / 127.0f); }
float pluck_line_hz(uint8_t n) { return 440.0f * fm_exp2f(((float)n - 69.0f) / 12.0f); }

/* 0.2.36: the body is a peaking biquad (RBJ), not a lowpass. The old
 * resonant lowpass at 420 Hz with mix 0.79 cut every harmonic above
 * the box: the bouzouki measured as a near-sine (2nd harmonic
 * -33..-56 dB, centroid = f0). A peaking body colours the string
 * without replacing it; +6 dB at the box resonance. */
static void body_coeffs(pluck_voice_t *v, float fc, float q)
{
    float w0 = 6.28318530718f * fc / PLUCK_SR;
    float cw = fm_cosf(w0), alpha = fm_sinf(w0) / (2.0f * q);
    float A = 2.0f;                     /* +6 dB */
    float a0 = 1.0f + alpha / A;
    v->body_b0 = (1.0f + alpha * A) / a0;
    v->body_b1 = (-2.0f * cw) / a0;
    v->body_b2 = (1.0f - alpha * A) / a0;
    v->body_a1 = (-2.0f * cw) / a0;
    v->body_a2 = (1.0f - alpha / A) / a0;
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
        v->ap_a = 0.0f; v->ap_len = -1.0f;
        v->g = 0.988f;
        v->env = 0.0f;
        v->body_x1 = v->body_x2 = v->body_y1 = v->body_y2 = 0.0f;
        v->note = v->active = v->gate = v->accent = 0;
        v->age = 0;
    }
    s->age = 0;
    s->cab_y = s->hp_x = s->hp_y = 0.0f;
    s->rng = 0x2545F491u;
    pluck_load_instrument(s, 0);
}

/* excite one voice's string: noise with a first difference (the plectrum), over
 * the part of the line the note uses. The two voices are the double course. */
static void excite(pluck_t *s, pluck_voice_t *v, float vel, float detune)
{
    float f = pluck_line_hz(v->note) * detune;
    float len_f = clamp_len(PLUCK_SR / f - (s->instrument == 0 || s->instrument == 4 ? 0.16f : 0.22f)), prev = 0.0f, blend = s->instrument == 4 ? s->pick * 0.62f : s->pick; /* v4: audible pick scrape, not synth swell */  /* -0.22: loop-LP delay compensation, was flat to -15c high */
    /* draft5 human pick: acoustic courses only (never preset 4/Prodigy).
     * Velocity brightens the plectrum, and each stroke varies +-6% so
     * repeated notes do not machine-gun. No extra voice or RAM. */
    if (s->instrument != 4) {
        float human = 0.94f + 0.12f * (float)(rng_next(&s->rng) >> 24) * (1.0f / 255.0f);
        blend *= (0.82f + 0.36f * vel) * human;
        if (blend > 1.0f) blend = 1.0f;
    }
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
    v->ap_len = -1.0f;              /* allpass coeff recomputed on first render */
    {
        float burst_step = 6.28318530718f / (float)ni;   /* 0.2.26: no divide per sample */
        /* CPU draft5: sine burst by recurrence, not fm_sinf per sample.
         * Same burst within the recurrence's sine error (up to ~0.0012
         * on the longest line, scaled by burst_amp/gain to a couple of
         * int16 LSB in the buffer; cpu_opt_test checks it against the
         * old fm_sinf formula); note-on is the spike that lands on a
         * step boundary in a dense rebetiko build. */
        float burst_sin = 0.0f, burst_sin_prev = -fm_sinf(burst_step);
        float burst_k = 2.0f * fm_cosf(burst_step);
        float burst_amp = s->instrument == 4 ? 0.07f : s->instrument == 0 ? 0.10f : 0.15f;
        float gain = vel * 0.55f * (ni < 90 ? 1.35f : ni < 140 ? 1.18f : 1.0f);
        float sm = 0.0f;            /* E-Guitar excitation smoothing */
    for (i = 0; i < ni; i++) {
        float e = (float)(((int32_t)(rng_next(&s->rng) >> 17) & 0x7FFF) - 16384) * (1.0f / 16384.0f);
        float d = e - prev;         /* the pick's snap: bright */
        float x = e * (1.0f - blend) + d * blend;
        /* a sine burst at the fundamental: white noise alone spreads its energy
         * over every harmonic, so the fundamental comes out ~16% of the noise.
         * The burst puts the string's body under the pick (a real plucked
         * string's fundamental is strong); the noise still gives the attack. */
        x += burst_amp * burst_sin; /* v8: less organ fundamental, pick speaks */
        { float ns = burst_k * burst_sin - burst_sin_prev;
          burst_sin_prev = burst_sin; burst_sin = ns; }
        prev = e;
        if (s->instrument == 4) {   /* wound-string pick: smoothed
                                     * excitation, attack without
                                     * the 10 kHz fizz centroid the
                                     * chug retriggers measured */
            sm += 0.34f * (x - sm); /* v10 ChatGPT exact: smoothing 0.34 */
            x = sm * 1.25f;        /* v10 ChatGPT exact: excitation gain 1.25 */
        }
        /* 0.2.25: a little excitation headroom (0.90) + softer pick and
         * volume 84; solo peak was 0.66-0.74, RMS 0.20-0.29. */
        v->line[i] = (int16_t)(fm_clampf(x * gain, -1.0f, 1.0f) * 32767.0f);
    }
    }
    for (; i < PLUCK_LINE; i++)
        v->line[i] = 0;
    /* the loop gain from a target T60 (the time to -60 dB) at this note's
     * frequency: g = exp(-6.9 / (f * T60)). The decay time is then the same on
     * every note, and SUSTAIN / DAMP move it; the loop's lowpass still kills
     * the highs first (the pluck's character). */
    {
        float t60 = PRESETS[s->instrument].t60 * (0.5f + s->sustain) * (1.0f - 0.4f * s->damp);
        /* f from above: same note/detune, no second exp2 at note-on */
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
            int vn = note + (s->instrument == 4 && v ? 7 : 0);
            float f = pluck_line_hz((uint8_t)(vn > 127 ? 127 : vn)) *
                      (v ? (s->instrument == 4 ? 1.0005f : 1.0015f) : 1.0f);
            pv->target_len_f = clamp_len(PLUCK_SR / f - (s->instrument == 0 || s->instrument == 4 ? 0.16f : 0.22f));
            pv->note = (uint8_t)(vn > 127 ? 127 : vn);
        }
        return;
    }
    for (v = 0; v < PLUCK_VOICES; v++) {
        pluck_voice_t *pv = &s->voice[v];
        /* E-Guitar is a power chord, not a double course: root +
         * fifth through one distortion amp (the intermodulation
         * is the heavy-metal crunch). Other strings keep the
         * detuned pair. */
        int vn = note + (s->instrument == 4 && v ? 7 : 0);
        pv->note = (uint8_t)(vn > 127 ? 127 : vn);
        /* v10 ChatGPT exact: fifth 0.90, detune 1.0005 (tight
         * power chord, not chorus/organ). Other strings keep
         * the 1.0015 double-course detune. */
        pv->accent = (uint8_t)(velocity >= 110);
        {
            /* draft5: second string of the course is never a perfect clone:
             * 94-100% level, 1.0012-1.0018 detune. Preset 4 untouched. */
            float course_vel = 1.0f, course_detune = 1.0015f;
            if (s->instrument != 4 && v) {
                uint32_t h = rng_next(&s->rng);
                course_vel = 0.94f + 0.06f * (float)(h >> 24) * (1.0f / 255.0f);
                course_detune = 1.0012f + 0.0006f * (float)((h >> 16) & 0xFFu) * (1.0f / 255.0f);
            }
            excite(s, pv, vel * (s->instrument == 4 && v ? 0.90f : course_vel),
                   v ? (s->instrument == 4 ? 1.0005f : course_detune) : 1.0f);
        }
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
        if (pv->active && (pv->note == note ||
                           (s->instrument == 4 && pv->note == note + 7)))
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

int pluck_active(const pluck_t *s)
{
    int v;
    if (!s)
        return 0;
    for (v = 0; v < PLUCK_VOICES; v++)
        if (s->voice[v].active)
            return 1;
    return 0;
}

void pluck_render(pluck_t *s, float *out, int n)
{
    int i, v;
    float dry_mix, body_mix;
    if (!s || !out || n <= 0)
        return;
    if (s->instrument == 4) { dry_mix = 0.68f; body_mix = 0.32f; } /* v10 ChatGPT exact: dry/body 68/32 */
    else { dry_mix = 1.0f - s->body; body_mix = s->body; }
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
                pv->env += s->instrument == 4 ? 1.0f / 55.0f : s->instrument == 0 ? 1.0f / 90.0f : 1.0f / 220.0f;
                if (pv->env > 1.0f)
                    pv->env = 1.0f;
            } else if (!pv->gate) {
                pv->env *= s->instrument == 4 ? (pv->accent ? 0.999f : 0.9945f) : 0.999f; /* v10 ChatGPT exact: accent release 0.999, plain palm chug 0.9945 */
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
            /* fractional delay: a first-order allpass, a = (1-frac)/(1+frac).
             * 0.2.26: the divide is cached -- len_f only moves on a slide,
             * so a ringing string recomputes it never (was per sample). */
            {
                float a;
                if (pv->len_f != pv->ap_len) {
                    float frac = pv->len_f - (float)ni;
                    pv->ap_a = (1.0f - frac) / (1.0f + frac);
                    pv->ap_len = pv->len_f;
                }
                a = pv->ap_a;
                ap = a * x + pv->ap_x - a * pv->ap_y;
                pv->ap_x = x;
                pv->ap_y = ap;
            }
            /* the loop's lowpass: a gentle average of this and the last sample
             * (the highs die first), times the loop gain (the string's ring).
             * Polish (2026-12-10): 0.6/0.4 instead of 0.5/0.5 — the harmonics
             * survive longer, so the note stays woody instead of going sine
             * after ~200 ms. */
            lp = s->instrument == 4 ? 0.78f * ap + 0.22f * pv->ap_prev : /* v10 ChatGPT exact loop 0.78/0.22 */ s->instrument == 0 ? 0.84f * ap + 0.16f * pv->ap_prev : 0.78f * ap + 0.22f * pv->ap_prev;  /* 0.2.36: highs live longer (was 0.6/0.4) */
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
            mix += (y * dry_mix + body * body_mix) * pv->env;
        }
        if (s->instrument == 4) {
            /* E-Guitar amp: BODY pot = drive (soft tracks seat it
             * low = cleaner, aggressive high = distortion), a
             * rational soft-clip waveshaper, then a one-pole
             * cabinet lowpass so the fizz stays in the box. */
            /* tight metal amp: input highpass (~100 Hz, palm
             * chugs stay percussive, no mud into the clipper),
             * asymmetric high-gain soft clip (even harmonics),
             * cabinet that keeps presence (the old 0.35 pole
             * sat at ~2.5 kHz and buried the guitar behind
             * the 303 -- measured -13 dB in the mix). */
            float drive = 1.6f + s->body * 10.0f;
            float hp = 0.986f * (s->hp_y + mix - s->hp_x);
            float pick = mix - s->hp_x; /* v4: pick/chug transient */
            float x, ax;
            s->hp_x = mix;
            s->hp_y = hp;
            x = (hp + 0.46f * pick) * drive; /* v10 ChatGPT exact: pick transient 0.46 */
            ax = x < 0.0f ? -x : x;
            /* v8: genuinely asymmetric knees (was odd-symmetric):
             * even harmonics = amp, not organ; level matched. */
            x = x / (1.0f + ax * (x >= 0.0f ? 0.72f : 1.00f));
            s->cab_y += 0.62f * (x - s->cab_y);
            out[i] = (s->cab_y + 0.28f * (x - s->cab_y)) * s->volume * 0.96f; /* presence shelf; v10 ChatGPT calibrated output (preset level = v8, mixer does the -9 dB) */
        } else
            out[i] = mix * s->volume;
    }
}
