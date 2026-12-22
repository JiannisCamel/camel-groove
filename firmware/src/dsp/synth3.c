/* SPDX-License-Identifier: GPL-3.0-only */
/* SYNTH 3: see synth3.h. Preset fields: detune cents, sub level,
 * FM index/ratio/decay, amp A/D/S/R, cutoff base+env Hz and env decay, Q,
 * glide, vibrato. 0.2.40: PolyBLEP saw/pulse techno bank (was additive sine stack =
 * child organ), fast attacks, resonant filter envelopes, no vibrato,
 * no string/pluck body. Ethnic colour comes from the Hijaz line the
 * generator writes, never from a guitar-like timbre; the plucked strings
 * live only in Synth 2/kompania for techno rebetiko. */
#include "synth3.h"
#include "fastmath.h"

#define SR 44100.0f
typedef struct {
    float detune, sub, fm_idx, fm_ratio, fm_dec;
    float a, d, s, r;
    float cut, cut_env, cut_dec, q;
    float glide, vib_hz, vib_cents, vib_delay;
    float h2, h3, h4, h5, gain;
} preset_t;
static const preset_t PRE[SYNTH3_PRESETS] = {
    /* ACID LEAD: detuned saw stack, resonant env, short glide, no vibrato */
                      {11,.12f, .70f, 2, .10f, .002f,.16f,.34f,.08f, 1700,3200,.13f,3.20f, .030f,0,0,0,       .50f,.34f,.24f,.18f,.52f},
    /* TECHNO PAD: electronic chord pad, filter LFO (preset 1 in render) */
                      {13,.14f, .35f, 2, .30f, .06f,.30f,.48f,.28f,  1500,1600,.50f,1.40f, .010f,0,0,0,       .42f,.24f,.15f,.09f,.56f},
    /* TECHNO STAB: short bright FM/saw hit */
                      {11,.08f, 1.10f, 3, .05f, .0015f,.12f,0,.04f,  1500,3800,.08f,2.80f,.002f,0,0,0,       .52f,.36f,.24f,.18f,.54f},
    /* ACID LINE: narrow resonant line, MOD sets the glide */
                      {5, .16f, .60f, 2, .08f, .002f,.10f,.30f,.05f,  1600,3000,.09f,3.60f,.045f,0,0,0,       .46f,.28f,.17f,.11f,.58f},
    /* TECHNO PLUCK: short electronic synth pluck, not a string body */
                      {5, .08f, 2.60f, 3, .08f, .0012f,.24f,0,.04f,  1500,3000,.12f,1.90f,.002f,0,0,0,       .50f,.34f,.22f,.16f,.54f},
    /* ROLLING BASS: sustained electronic bass for 16th figures */
                      {3, .34f, .85f, 2, .10f, .002f,.16f,.58f,.06f,  620,1100,.09f,2.30f,.012f,0,0,0,       .48f,.30f,.18f,.12f,.60f},
    /* TECHNO BASS: tight sub punch */
                      {2, .38f, 1.10f, 2, .05f, .0015f,.08f,.30f,.035f,500,1000,.05f,2.40f,.003f,0,0,0,       .46f,.28f,.16f,.10f,.64f},
    /* CHORD STAB: minor-safe electronic chord top, bright and short */
                      {8, .08f, 1.15f, 2, .16f, .002f,.30f,.10f,.16f, 1300,2400,.18f,1.70f,.002f,0,0,0,       .50f,.33f,.22f,.16f,.50f},
};
static const char *const NAMES[SYNTH3_PRESETS] = {
    "ACID LEAD", "TECHNO PAD", "TECHNO STAB", "ACID LINE", "TECHNO PLUCK",
    "ROLLING BASS", "TECHNO BASS", "CHORD STAB"
};
const char *synth3_preset_name(int p) { return p >= 0 && p < SYNTH3_PRESETS ? NAMES[p] : ""; }

void synth3_init(synth3_t *s)
{
    int i, j;
    for (i = 0; i < SYNTH3_VOICES; i++) {
        synth3_voice_t *v = &s->voice[i];
        v->ph1 = v->ph2 = v->ph3 = v->ph4 = v->phfm = v->freq = v->tfreq = v->vel = 0;
        v->env = v->fenv = v->ic1 = v->ic2 = v->age_s = 0;
        v->note = v->gate = v->active = v->stage = 0;
        v->age = 0;
    }
    s->preset = 0;
    s->voice_cap = SYNTH3_VOICES;
    s->age = 0;
    s->level = 0.9f;
    for (j = 0; j < 4; j++)
        s->knob[j] = 64;                  /* centre = the preset as rendered */
    (void)i;
}

void synth3_set(synth3_t *s, int param, int value)
{
    if (value < 0) value = 0;
    if (value > 127) value = 127;
    if (param == S3_PRESET) {
        int old_preset;
        if (value >= SYNTH3_PRESETS) value = SYNTH3_PRESETS - 1;
        old_preset = s->preset;
        s->preset = (uint8_t)value;       /* knobs: ui.c recalls the preset's set */
        if (value != old_preset) {
            /* Stack phases only advance on presets that read them
             * (CPU draft5), so a held note switched into a chord
             * preset (1/2/7) would resume ph3/ph4 from a stale,
             * frozen phase unrelated to the sounding root -- and
             * preset 0 reads ph3 as the hoover detune, a different
             * role from the chord's minor third. Reset a newly
             * activated (or role-changed) stack phase to the root
             * phase of each sounding voice, the coherent relation
             * a fresh note starts from. Chord->chord keeps ph3/ph4
             * running (continuity), inactive voices are untouched. */
            int old_ph3 = old_preset == 0 ? 1 :
                (old_preset == 1 || old_preset == 2 || old_preset == 7) ? 2 : 0;
            int new_ph3 = value == 0 ? 1 :
                (value == 1 || value == 2 || value == 7) ? 2 : 0;
            int old_ph4 = old_ph3 == 2, new_ph4 = new_ph3 == 2, i;
            if (old_ph3 != new_ph3 || (!old_ph4 && new_ph4))
                for (i = 0; i < SYNTH3_VOICES; i++) {
                    synth3_voice_t *v = &s->voice[i];
                    float root;
                    if (!v->active)
                        continue;
                    root = v->ph1 - (float)(int)v->ph1;  /* ph1 keeps 2 turns for the sub */
                    if (old_ph3 != new_ph3 && new_ph3)
                        v->ph3 = root;
                    if (!old_ph4 && new_ph4)
                        v->ph4 = root;
                }
        }
    } else if (param >= S3_CUTOFF && param <= S3_MOD) {
        s->knob[param - S3_CUTOFF] = (uint8_t)value;
    } else if (param == S3_LEVEL) {
        s->level = (float)value * (1.0f / 127.0f);
    }
}
int synth3_get(const synth3_t *s, int param)
{
    if (param == S3_PRESET) return s->preset;
    if (param >= S3_CUTOFF && param <= S3_MOD) return s->knob[param - S3_CUTOFF];
    if (param == S3_LEVEL) return (int)(s->level * 127.0f + 0.5f);
    return 0;
}

static float note_hz(int n) { return 440.0f * fm_exp2f(((float)n - 69.0f) * (1.0f / 12.0f)); }

void synth3_note_on(synth3_t *s, int note, int accent, int slide)
{
    int i, pick = -1;
    uint32_t oldest = 0xFFFFFFFFu;
    if (note < 1) note = 1;
    if (note > 127) note = 127;
    if (slide) {                          /* glide the newest sounding voice */
        for (i = 0; i < SYNTH3_VOICES; i++)
            if (s->voice[i].active && s->voice[i].gate &&
                (pick < 0 || s->voice[i].age > s->voice[pick].age))
                pick = i;
        if (pick >= 0) {
            synth3_voice_t *v = &s->voice[pick];
            v->note = (uint8_t)note;
            v->tfreq = note_hz(note);
            v->age = ++s->age;
            return;
        }
    }
    {
        int sounding = 0;
        for (i = 0; i < SYNTH3_VOICES; i++)
            if (s->voice[i].active && s->voice[i].stage != 5)
                sounding++;
        /* same note first (an earlier free slot must not duplicate it),
         * then a free slot under the cap, then steal: a voice already
         * in fast guard release (stage 5) before the oldest sounding.
         * Inactive slots are never steal victims past the cap. */
        for (i = 0; i < SYNTH3_VOICES && pick < 0; i++)
            if (s->voice[i].active && s->voice[i].note == note)
                pick = i;
        if (pick < 0 && sounding < s->voice_cap)
            for (i = 0; i < SYNTH3_VOICES && pick < 0; i++)
                if (!s->voice[i].active)
                    pick = i;
        if (pick < 0)
            for (i = 0; i < SYNTH3_VOICES; i++) {
                synth3_voice_t *v = &s->voice[i];
                if (v->active && v->stage == 5 && v->age < oldest) {
                    oldest = v->age;
                    pick = i;
                }
            }
        if (pick < 0)
            for (i = 0; i < SYNTH3_VOICES; i++) {
                synth3_voice_t *v = &s->voice[i];
                if (v->active && v->age < oldest) {
                    oldest = v->age;
                    pick = i;
                }
            }
        if (pick < 0)
            pick = 0;                     /* no active voice at all */
    }
    {
        synth3_voice_t *v = &s->voice[pick];
        v->note = (uint8_t)note;
        v->freq = v->tfreq = note_hz(note);
        v->vel = accent ? 1.0f : 0.78f;
        /* retrigger/steal micro-fade: start from a fraction of the old
         * envelope instead of dropping to zero in one sample (a click
         * on a sounding voice); the attack stage takes it from there */
        v->env = v->active ? v->env * 0.35f : 0;
        v->fenv = 1.0f;
        v->gate = 1;
        v->active = 1;
        v->stage = 1;
        v->age_s = 0;
        v->age = ++s->age;
    }
}
void synth3_note_off(synth3_t *s, int note)
{
    int i;
    for (i = 0; i < SYNTH3_VOICES; i++)
        if (s->voice[i].active && s->voice[i].note == note)
            s->voice[i].gate = 0;
}
void synth3_all_off(synth3_t *s)
{
    int i;
    for (i = 0; i < SYNTH3_VOICES; i++)
        s->voice[i].gate = 0;
}
int synth3_active(const synth3_t *s)
{
    int i;
    for (i = 0; i < SYNTH3_VOICES; i++)
        if (s->voice[i].active)
            return 1;
    return 0;
}
/* Overload guard (0.2.26): cap the sounding voices. Excess oldest voices
 * take a fast ~25 ms release (stage 5) instead of the preset's own long
 * release, so the CPU actually comes back; new notes steal past the cap.
 * The lane is mono, so a cap of 2-3 only ever touches stacked live chords. */
void synth3_voice_cap(synth3_t *s, int max_voices)
{
    int i, sounding = 0;
    if (max_voices < 1) max_voices = 1;
    if (max_voices > SYNTH3_VOICES) max_voices = SYNTH3_VOICES;
    s->voice_cap = (uint8_t)max_voices;
    for (i = 0; i < SYNTH3_VOICES; i++)
        if (s->voice[i].active && s->voice[i].stage != 5)
            sounding++;
    while (sounding > max_voices) {
        int pick = -1;
        for (i = 0; i < SYNTH3_VOICES; i++)
            if (s->voice[i].active && s->voice[i].stage != 5 &&
                (pick < 0 || s->voice[i].age < s->voice[pick].age))
                pick = i;
        if (pick < 0)
            break;
        s->voice[pick].gate = 0;
        s->voice[pick].stage = 5;         /* fast guard release */
        sounding--;
    }
}
/* Overload guard, draft6 part C: release tails are shed before the voice
 * cap ever touches a gated chord. Only an ungated voice whose envelope
 * has already fallen below env_max ends here; a gated voice never does,
 * at any threshold (the cap in synth3_voice_cap is a separate, later
 * step). Called once a block while the guard is engaged. */
int synth3_shed_tails(synth3_t *s, float env_max)
{
    int i, n = 0;
    if (!s || env_max <= 0.0f)
        return 0;
    for (i = 0; i < SYNTH3_VOICES; i++) {
        synth3_voice_t *v = &s->voice[i];
        if (v->active && !v->gate && v->env < env_max) {
            v->env = 0;
            v->active = 0;
            v->stage = 0;
            n++;
        }
    }
    return n;
}

/* 0.2.40: real PolyBLEP saw + pulse oscillators. The old additive
 * sine stack (partials 1-5, drawbar recipe) was the child-organ /
 * laterna sound the user kept hearing, especially when ethnic knob
 * draws closed the filter and left sine+sub. A saw keeps its edge
 * through the resonant filter envelope -- alive techno, anti-aliased. */
static float poly_blep3(float t, float dt)
{
    if (dt <= 0.0f) return 0.0f;
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static float osc(const preset_t *p, float ph, float fm, float inc)
{
    float x = ph + fm;
    x -= (float)(int)x; if (x < 0) x += 1.0f;
    float saw = 2.0f * x - 1.0f - poly_blep3(x, inc);
    float pw = 0.32f + 0.3f * p->h3;          /* narrow-ish pulse body */
    float sq = (x < pw) ? 1.0f : -1.0f;
    sq += poly_blep3(x, inc);
    { float t = x - pw; if (t < 0) t += 1.0f; sq -= poly_blep3(t, inc); }
    sq -= (2.0f * pw - 1.0f);
    return 0.72f * saw + 0.42f * sq;
}

/* 0.2.26 CPU pass: everything slow runs at control rate (every 16
 * samples, 0.36 ms) instead of per sample per voice -- the SVF
 * coefficients (two divides), the FM decay expf, the vibrato exp2f/sine
 * and the TECHNO PAD filter LFO. Envelope/glide steps are hoisted out of
 * the loop (their divides were per sample per voice). The oscillator,
 * filter state and envelopes still run per sample, so the sound is the
 * same within golden tolerance; only coefficient stair-steps at 2.76 kHz
 * on values that move over tens of ms. */
#define S3_CTRL 16
void synth3_render(synth3_t *s, float *out, int n)
{
    const preset_t *p = &PRE[s->preset];
    const uint8_t *kb = s->knob;
    /* knobs: centre 64 = the preset as rendered in the prototype */
    float cut_mul = fm_exp2f(((float)kb[0] - 64.0f) * (1.0f / 11.0f));  /* 0.2.40 wider travel: drive must not hide the knob */
    float q = p->q * fm_exp2f(((float)kb[1] - 64.0f) * (1.0f / 32.0f));
    float env_amt, mod, det, glide_a, fm_idx, vib_c, cut_dec;
    float a_step, d_step, r_step, fenv_k, inv_q, gain;
    int base, i, j;
    if (q < 0.5f) q = 0.5f;
    if (q > 8.0f) q = 8.0f;
    env_amt = (float)kb[2] * (2.0f / 127.0f);
    mod = (float)kb[3] * (1.0f / 127.0f);          /* 0..1, centre .5 */
    det = fm_exp2f(p->detune * (1.0f / 1200.0f));
    glide_a = p->glide > 0.001f ? 1.0f / (p->glide * SR) : 1.0f;
    fm_idx = p->fm_idx; vib_c = p->vib_cents; cut_dec = p->cut_dec;
    switch (s->preset) {
    case 0: fm_idx = p->fm_idx * (0.6f + 0.8f * mod); break; /* ACID LEAD: MOD = FM bite */
    case 1: det = fm_exp2f(p->detune * (0.3f + 1.4f * mod) * (1.0f / 1200.0f)); break;
    case 3: glide_a = 1.0f / ((0.004f + mod * 0.09f) * SR); break;
    case 5: fm_idx = p->fm_idx * mod * 2.0f;
            glide_a = 1.0f / ((0.002f + mod * 0.05f) * SR); break;
    case 6: cut_dec = p->cut_dec * (0.3f + 1.4f * mod); break;
    default: fm_idx = p->fm_idx * mod * 2.0f; break;    /* stab, pluck: FM bite */
    }
    /* hoisted per-render coefficients (were divides per sample per voice) */
    a_step = 6.0f / (p->a * SR + 6.0f);
    d_step = 6.0f / (p->d * SR + 6.0f);
    r_step = 6.0f / (p->r * SR + 6.0f);
    fenv_k = 1.0f / (cut_dec * SR + 1.0f);
    inv_q = 1.0f / q;
    gain = p->gain * s->level;
    /* 0.2.43 chord voice-count compensation: PAD/STAB/CHORD stack
     * root+3rd+5th oscillators and ran hot against the single-line
     * presets; active stacked voices compensate 1/sqrt(n) below. */
    if (s->preset == 1 || s->preset == 2 || s->preset == 7)
        gain *= 0.82f;
    if (!synth3_active(s)) {
        for (i = 0; i < n; i++)
            out[i] = 0.0f;
        return;
    }
    for (base = 0; base < n; base += S3_CTRL) {
        int m = n - base > S3_CTRL ? S3_CTRL : n - base;
        /* control-rate values, held for this chunk */
        float c_a1[SYNTH3_VOICES], c_a2[SYNTH3_VOICES], c_a3[SYNTH3_VOICES];
        float c_vib[SYNTH3_VOICES], c_fm[SYNTH3_VOICES];
        for (j = 0; j < SYNTH3_VOICES; j++) {
            synth3_voice_t *v = &s->voice[j];
            float fc, g;
            c_vib[j] = 1.0f;
            c_fm[j] = 0.0f;
            c_a1[j] = c_a2[j] = c_a3[j] = 0.0f;
            if (!v->active)
                continue;
            if (s->preset == 1)            /* TECHNO PAD: slow LFO on the filter */
                v->fenv = 0.5f + 0.5f * fm_sin_turns(v->age_s * (0.05f + 0.3f * mod));
            fc = (p->cut + p->cut_env * env_amt * v->fenv) * cut_mul;
            if (fc < 60.0f) fc = 60.0f;
            if (fc > 9000.0f) fc = 9000.0f;
            g = fm_tanf(3.14159265f * fc / SR);  /* 0.2.36: true SVF g (was x/(1+x): real cutoff far below nominal, dull) */
            c_a1[j] = 1.0f / (1.0f + g * (g + inv_q));
            c_a2[j] = g * c_a1[j];
            c_a3[j] = g * c_a2[j];
            if (p->vib_hz > 0 && vib_c > 0 && v->age_s > p->vib_delay) {
                float depth = vib_c * (1.0f / 1200.0f);
                float ramp = (v->age_s - p->vib_delay) * 4.0f;
                if (ramp > 1.0f) ramp = 1.0f;
                c_vib[j] = fm_exp2f(depth * ramp * fm_sin_turns(v->age_s * p->vib_hz));
            }
            c_fm[j] = fm_idx * (0.25f + 0.75f * v->fenv) *
                      fm_expf(-v->age_s / (p->fm_dec + 0.001f)) *
                      (1.0f / 6.2831853f);
        }
        for (i = 0; i < m; i++) {
            float mix = 0;
            int active = 0;
            for (j = 0; j < SYNTH3_VOICES; j++) {
                synth3_voice_t *v = &s->voice[j];
                float inc, fm, x, v1, v2, v3;
                if (!v->active)
                    continue;
                active++;
                v->age_s += 1.0f / SR;
                /* amp ADSR (exponential approach, 1 A, 2 D, 3 S, 4 R, 5 guard) */
                if (v->stage == 5) {
                    v->env -= v->env * 0.001f;      /* ~23 ms tau guard fade */
                    if (v->env < 0.001f) { v->env = 0; v->active = 0; v->stage = 0; continue; }
                } else if (v->gate) {
                    if (v->stage == 1) {
                        v->env += (1.0f - v->env) * a_step;
                        if (v->env > 0.999f) { v->env = 1.0f; v->stage = 2; }
                    } else if (v->stage == 2) {
                        v->env += (p->s - v->env) * d_step;
                        if (fm_fabsf(v->env - p->s) < 0.001f) { v->env = p->s; v->stage = 3; }
                    }
                } else {
                    v->stage = 4;
                    v->env -= v->env * r_step;
                    if (v->env < 0.001f) { v->env = 0; v->active = 0; v->stage = 0; continue; }
                }
                v->fenv -= v->fenv * fenv_k;
                v->freq += (v->tfreq - v->freq) * glide_a;
                inc = v->freq * (1.0f / SR) * c_vib[j];
                v->phfm += inc * p->fm_ratio;
                if (v->phfm >= 1.0f) v->phfm -= (float)(int)v->phfm;
                fm = c_fm[j] * fm_sin_turns(v->phfm);
                /* 0.2.40 deep techno characters, not names: PAD/STAB/CHORD
                 * are real minor-chord stacks (root+minor3+fifth saws,
                 * rave/dub stab), ACID LEAD is a hoover pair (detune both
                 * ways), everything gets soft drive saturation into the
                 * filter and stabs/pluck a noise transient. */
                x = 0.58f * osc(p, v->ph1, fm, inc) + 0.36f * osc(p, v->ph2, fm, inc * det) +
                    p->sub * fm_sin_turns(v->ph1 * 0.5f);
                if (s->preset == 1 || s->preset == 2 || s->preset == 7) {
                    x += 0.34f * osc(p, v->ph3, fm, inc * 1.1892f);
                    x += 0.30f * osc(p, v->ph4, fm, inc * 1.4983f);
                } else if (s->preset == 0) {
                    x += 0.30f * osc(p, v->ph3, fm, inc / det);   /* hoover */
                }
                if ((s->preset == 2 || s->preset == 4 || s->preset == 7) && v->age_s < 0.008f) {
                    uint32_t h = (uint32_t)(v->age_s * 44100.0f) * 2654435761u + v->age;
                    x += 0.35f * (1.0f - v->age_s * 125.0f) *
                         ((float)((h >> 9) & 1023u) * (1.0f / 512.0f) - 1.0f);
                }
                { /* drive: reciprocal by rsqrt^2 (rel ~1e-5, golden-safe),
                   * not a hardware divide per voice per sample (CPU draft5) */
                    float rr = fm_rsqrtf(1.0f + fm_fabsf(x) * 0.9f);
                    x = x * 1.6f * rr * rr;
                }
                v->ph1 += inc;
                if (v->ph1 >= 2.0f) v->ph1 -= 2.0f;      /* sub reads ph1/2: keep 2 turns */
                v->ph2 += inc * det;
                if (v->ph2 >= 1.0f) v->ph2 -= (float)(int)v->ph2;
                /* only advance the stack phases this preset reads */
                if (s->preset == 0 || s->preset == 1 || s->preset == 2 || s->preset == 7) {
                    v->ph3 += inc * 1.1892f;
                    if (v->ph3 >= 1.0f) v->ph3 -= (float)(int)v->ph3;
                }
                if (s->preset == 1 || s->preset == 2 || s->preset == 7) {
                    v->ph4 += inc * 1.4983f;
                    if (v->ph4 >= 1.0f) v->ph4 -= (float)(int)v->ph4;
                }
                /* resonant lowpass (TPT state-variable, lowpass tap) */
                v3 = x - v->ic2;
                v1 = c_a1[j] * v->ic1 + c_a2[j] * v3;
                v2 = v->ic2 + c_a2[j] * v->ic1 + c_a3[j] * v3;
                v->ic1 = 2.0f * v1 - v->ic1;
                v->ic2 = 2.0f * v2 - v->ic2;
                mix += v2 * v->env * v->vel;
            }
            out[base + i] = active ? mix * gain *
                (active == 1 ? 1.0f : active == 2 ? 0.7071f :
                 active == 3 ? 0.5774f : 0.5f) : 0.0f;
        }
    }
}
