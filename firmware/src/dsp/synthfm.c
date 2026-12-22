/* SPDX-License-Identifier: GPL-3.0-only */
#include "synthfm.h"
#include "fastmath.h"
static const uint8_t presets[SYNTHFM_PRESETS][SYNTHFM_NPARAMS] = {
    {   4,  55, 10,  0, 34, 92, 14,100}, /* FM Rumble Bass */
    {  12,  84, 20,  0, 28, 38, 10,110}, /* Metallic Stab */
    {  12,  73, 10,  0, 36, 82, 12,100}, /* Acid FM */
    {  12,  75, 24,  0, 52, 78, 18,100}, /* Digital Rave */
    {  29,  70, 48,  0, 68, 64, 28, 96}, /* Industrial Clang */
    {   4,  46,  4,  0, 30, 52, 12,104}, /* Sub FM: punchy, sustain cut, no flute stop (0.2.40) */
    {   4,  64,  8,  0, 38, 42, 14,104}, /* FM Lead: ratio~1 full harmonics, was ratio-2 hollow toy organ (0.2.40) */
    {  62,  86, 40,  0, 30, 58, 10,104}  /* Hard Digital */
};
static const char *const names[SYNTHFM_PRESETS] = {"FM Rumble Bass","Metallic Stab","Acid FM","Digital Rave","Industrial Clang","Sub FM","FM Lead","Hard Digital"};
/* Dedicated Synth 1 bass bank: eight FM patches plus three clean basses,
 * all voiced for the low register; Synth 2 keeps its own VA/FM bank. */
static const uint8_t bass_presets[SYNTHFM_BASS_PRESETS][SYNTHFM_NPARAMS] = {
    {   4,  30,  2,  0, 52,112, 18,104}, /* Deep Round: ratio~1 */
    {   4,  34,  0,  0, 44, 76, 12,104}, /* Pure Sub */
    {  12,  71,  8,  0, 38, 96, 16,104}, /* Acid Bite */
    {  12,  62, 12,  0, 44,104, 22,104}, /* Rubber FM */
    {  12,  68, 16,  0, 56, 88, 30,100}, /* Reese Drive */
    {   4,  42,  6,  0, 24, 72, 14,127}, /* Pluck Bass: ratio~1, cleaner index */
    {  12,  79, 28,  0, 72, 80, 26,100}, /* Dark Growl */
    {   4,  36,  4,  0, 52, 76, 18,104}, /* Long Sub: no pedal wash (0.2.40) */
    /* Clean basses: same eight pots, reinterpreted by bass_mode --
     * Harmonics/Bite/Growl become harmonic warmth / brightness /
     * drive-or-resonance. No samples, no tables. */
    { 56, 24,  0,  4, 44, 68, 16,127}, /* Clean Sub */
    { 52, 34, 24,  6, 52, 72, 24,127}, /* Dub Round: warm, no organ pedal (0.2.40) */
    { 78, 92, 38,  0, 40, 88, 16,127}  /* Analog Punch: firm saw + sub, present and dry */
};
static const char *const bass_names[SYNTHFM_BASS_PRESETS] = {
    "Deep Round", "Pure Sub", "Acid Bite", "Rubber FM",
    "Reese Drive", "Pluck Bass", "Dark Growl", "Long Sub",
    "Clean Sub", "Dub Round", "Analog Punch"
};
static float norm(uint8_t v) { return (float)v * (1.0f / 127.0f); }
static float hz(uint8_t n) { return 440.0f * fm_exp2f(((float)n - 69.0f) / 12.0f); }
void synthfm_set(synthfm_t *s, int p, uint8_t v)
{
    float x;
    if (!s || p < 0 || p >= SYNTHFM_NPARAMS) return;
    x = norm(v);
    switch (p) {
    case SYNTHFM_RATIO: {
        /* 0.2.36: snap to musical ratios. The raw mapping never landed
         * on an integer (pot 4 -> 0.988, pot 12 -> 1.965), so nearly
         * every FM preset was inharmonic by construction -- the
         * "out of tune / strange" the user heard. Clean basses
         * reinterpret the pot as harmonics: no snap there. */
        float ratio = 0.5f + x * 15.5f;
        if (!s->bass_mode) {
            static const float musical[14] = {0.5f,1.0f,1.5f,2.0f,2.5f,3.0f,
                4.0f,5.0f,6.0f,7.0f,8.0f,10.0f,12.0f,16.0f};
            int i, best = 0;
            float bd = 1e9f;
            for (i = 0; i < 14; i++) {
                float d = ratio > musical[i] ? ratio / musical[i]
                                             : musical[i] / ratio;
                if (d < bd) { bd = d; best = i; }
            }
            ratio = musical[best];
        }
        s->ratio = ratio;
        s->ratio_pot = v;
        break;
    }
    /* index: x^2 curve to 7 (was linear to 12: clang at every setting) */
    case SYNTHFM_INDEX: s->index = x * x * 7.0f; break;
    case SYNTHFM_FEEDBACK: s->feedback = x * 0.8f; break;
    case SYNTHFM_ATTACK: s->attack = 0.001f + x*x*2.0f; break;
    case SYNTHFM_DECAY: s->decay = 0.008f + x*x*3.0f; break;
    case SYNTHFM_SUSTAIN: s->sustain = x; break;
    case SYNTHFM_RELEASE: s->release = 0.008f + x*x*4.0f; break;
    case SYNTHFM_VOLUME: s->volume = x * 0.55f; break;
    }
}
uint8_t synthfm_get(const synthfm_t *s, int p)
{
    float x = 0.0f;
    if (!s || p < 0 || p >= SYNTHFM_NPARAMS) return 0;
    switch (p) {
    case SYNTHFM_RATIO: return s->ratio_pot;
    case SYNTHFM_INDEX: x=fm_sqrtf(s->index/7.0f); break;
    case SYNTHFM_FEEDBACK: x=s->feedback/0.8f; break;
    case SYNTHFM_ATTACK: x=fm_sqrtf((s->attack-0.001f)/2.0f); break;
    case SYNTHFM_DECAY: x=fm_sqrtf((s->decay-0.008f)/3.0f); break;
    case SYNTHFM_SUSTAIN: x=s->sustain; break;
    case SYNTHFM_RELEASE: x=fm_sqrtf((s->release-0.008f)/4.0f); break;
    case SYNTHFM_VOLUME: x=s->volume/0.55f; break;
    }
    return (uint8_t)(fm_clampf(x,0.0f,1.0f)*127.0f+0.5f);
}
int synthfm_preset_count(void) { return SYNTHFM_PRESETS; }
const char *synthfm_preset_name(int p) { return p>=0 && p<SYNTHFM_PRESETS ? names[p] : ""; }
uint8_t synthfm_preset_value(int p, int i)
{
    return p >= 0 && p < SYNTHFM_PRESETS && i >= 0 && i < SYNTHFM_NPARAMS ? presets[p][i] : 0;
}
void synthfm_load_preset(synthfm_t *s, int p) { int i; if (!s || p<0 || p>=SYNTHFM_PRESETS) return; s->bass_mode=0; for(i=0;i<SYNTHFM_NPARAMS;i++) synthfm_set(s,i,presets[p][i]); }
int synthfm_bass_preset_count(void) { return SYNTHFM_BASS_PRESETS; }
const char *synthfm_bass_preset_name(int p) { return p >= 0 && p < SYNTHFM_BASS_PRESETS ? bass_names[p] : ""; }
uint8_t synthfm_bass_preset_value(int p, int i)
{
    return p >= 0 && p < SYNTHFM_BASS_PRESETS && i >= 0 && i < SYNTHFM_NPARAMS ? bass_presets[p][i] : 0;
}
void synthfm_load_bass_preset(synthfm_t *s, int p)
{
    int i;
    if (!s || p < 0 || p >= SYNTHFM_BASS_PRESETS) return;
    s->bass_mode = (uint8_t)(p >= 8 ? p - 7 : 0);
    for (i = 0; i < SYNTHFM_NPARAMS; i++) synthfm_set(s, i, bass_presets[p][i]);
}
void synthfm_init(synthfm_t *s)
{
    int i; if (!s) return;
    for (i=0;i<SYNTHFM_VOICES;i++) { synthfm_voice_t *v=&s->voice[i]; v->carrier_phase=v->mod_phase=v->env=v->last_mod=v->freq=v->velocity=v->lp=v->dc=0.0f; v->note=v->gate=v->active=v->stage=0; v->age=0; }
    s->age=0; s->bass_mode=0; synthfm_load_preset(s,0);
}
void synthfm_note_on(synthfm_t *s, uint8_t note, uint8_t velocity)
{
    int i, pick=0; uint32_t oldest=0xffffffffu;
    if (!s) return;
    if (!velocity) { synthfm_note_off(s,note); return; }
    /* two passes: same note first (no duplicate from an earlier free
     * slot), then free, then oldest active */
    for (i=0;i<SYNTHFM_VOICES;i++) if (s->voice[i].active && s->voice[i].note==note) { pick=i; oldest=0; break; }
    if (oldest) for (i=0;i<SYNTHFM_VOICES;i++) { synthfm_voice_t *v=&s->voice[i]; if (!v->active) { pick=i; break; } if (v->age<oldest) { oldest=v->age; pick=i; } }
    { synthfm_voice_t *v=&s->voice[pick]; v->note=note; v->freq=hz(note); v->velocity=norm(velocity); v->env=0.0f; v->gate=v->active=1; v->stage=1; v->last_mod=0.0f; if (s->bass_mode) { v->carrier_phase=0.0f; v->lp=0.0f; } v->age=++s->age; }
}
void synthfm_note_off(synthfm_t *s, uint8_t note) { int i; if(!s)return; for(i=0;i<SYNTHFM_VOICES;i++) if(s->voice[i].active && s->voice[i].note==note) s->voice[i].gate=0; }
void synthfm_all_off(synthfm_t *s) { int i; if(!s)return; for(i=0;i<SYNTHFM_VOICES;i++) s->voice[i].gate=0; }
/* Clean basses (presets 9-11): same envelope/mix as the FM path, but the
 * oscillator is a sine/sub or saw-plus-sub voice. Separate noinline render
 * so the target-cost budget measures this deliberate addition on its own. */
int synthfm_active(const synthfm_t *s)
{
    int j;
    if (!s) return 0;
    for (j=0;j<SYNTHFM_VOICES;j++)
        if (s->voice[j].active) return 1;
    return 0;
}
/* Overload guard, draft6 part C: release tails are shed before any gated
 * (approved) voice is touched. Only an ungated voice whose envelope has
 * already fallen below env_max ends here; a gated voice never does, at
 * any threshold. Called once a block while the guard is engaged, so a
 * tail that crosses the floor mid-release stops costing CPU then. */
int synthfm_shed_tails(synthfm_t *s, float env_max)
{
    int j, n = 0;
    if (!s || env_max <= 0.0f) return 0;
    for (j = 0; j < SYNTHFM_VOICES; j++) {
        synthfm_voice_t *v = &s->voice[j];
        if (v->active && !v->gate && v->env < env_max) {
            v->env = 0.0f; v->active = 0; v->stage = 0; n++;
        }
    }
    return n;
}
__attribute__((noinline)) static void synthfm_render_clean(synthfm_t *s, float *out, int n)
{
    int i,j; float harm=(s->ratio-0.5f)/15.5f, bite=fm_sqrtf(s->index/7.0f), growl=s->feedback/0.8f;
    /* 0.2.26: envelope steps + voicing coefficients hoisted per render
     * (divides were per voice per sample) */
    float a_step=1.0f/(s->attack*SYNTHFM_SR+1.0f);
    float d_step=1.0f/(s->decay*SYNTHFM_SR+1.0f);
    float r_step=1.0f/(s->release*SYNTHFM_SR+1.0f);
    float clean_gain=0.92f/(1.0f+0.30f*harm);
    float clean_lp=0.035f+bite*0.10f, dub_lp=0.022f+bite*0.05f;
    float dub_d=1.0f+growl*1.6f, dub_g=1.0f+0.35f*growl;
    float v_inc[SYNTHFM_VOICES];
    for(j=0;j<SYNTHFM_VOICES;j++) {
        float inc=s->voice[j].freq/SYNTHFM_SR;
        v_inc[j]=inc>0.45f ? 0.45f : inc;
    }
    for(i=0;i<n;i++) { float mix=0.0f; int active=0;
        for(j=0;j<SYNTHFM_VOICES;j++) { synthfm_voice_t *v=&s->voice[j]; float sample, inc, th, x;
            if(!v->active)continue;
            active++;
            if(v->gate) {
                if(v->stage==1) { v->env+=(1.0f-v->env)*a_step; if(v->env>=0.9995f){v->env=1.0f;v->stage=2;} }
                else if(v->stage==2) { v->env+=(s->sustain-v->env)*d_step; if(v->env<=s->sustain+0.0005f){v->env=s->sustain;v->stage=3;} }
            } else { v->stage=4; v->env-=v->env*r_step; if(v->env<0.001f /* CPU draft5: -60dB tail expiry, was -82dB stacked tails */){v->env=0.0f;v->active=0;v->stage=0;continue;} }
            inc=v_inc[j];
            th=v->carrier_phase*6.28318530718f;
            if (s->bass_mode==1) {          /* Clean Sub: harmonics by identity, 2 polys not 3 */
                float sn=fm_sinf(th), cs=fm_cosf(th);
                x=sn + harm*0.55f*(2.0f*sn*cs) + harm*harm*0.18f*(sn*(3.0f-4.0f*sn*sn));
                x*=clean_gain;
                v->lp += (x-v->lp)*clean_lp;
                sample=v->lp*1.12f;
            } else if (s->bass_mode==2) {   /* Dub Round */
                float sn=fm_sinf(th), cs=fm_cosf(th), rr;
                x=sn + (0.10f+0.38f*harm)*v->env*(2.0f*sn*cs) + 0.05f*(sn*(3.0f-4.0f*sn*sn));
                x*=dub_d; rr=fm_rsqrtf(1.0f+0.55f*(x<0.0f?-x:x)); x=x*rr*rr*dub_g;
                v->lp += (x-v->lp)*dub_lp;
                sample=v->lp*0.72f;
            } else {                        /* Analog Punch */
                float a=v->carrier_phase, saw=2.0f*a-1.0f, fc, k, y;
                if (a<inc) { float t=a/inc; saw-=t+t-t*t-1.0f; }
                else if (a>1.0f-inc) { float t=(a-1.0f)/inc; saw-=t*t+t+t+1.0f; }
                x=0.62f*saw + 0.72f*fm_sinf(th);
                fc=90.0f + harm*320.0f + v->env*v->env*bite*800.0f;
                k=fc*6.28318530718f/SYNTHFM_SR; if(k>0.85f)k=0.85f;
                y=x - v->lp*(growl*0.55f);
                v->lp += (y-v->lp)*k;
                sample=v->lp*2.0f; /* 0.2.35: less hot, cleaner in AUTO mix */
            }
            v->carrier_phase+=inc;
            if(v->carrier_phase>=1.0f)v->carrier_phase-=1.0f;
            mix+=sample*v->env*v->velocity;
        }
        { static const float inv_sqrt[5]={0,1,.7071f,.5774f,.5f}; out[i]=active ? mix*s->volume*inv_sqrt[active<4?active:4] : 0.0f; } /* 0.2.40 1/sqrt(active) */
    }
}
void synthfm_render(synthfm_t *s, float *out, int n)
{
    int i,j;
    float a_step, d_step, r_step;
    float v_inc[SYNTHFM_VOICES];
    if(!s || !out || n<=0)return;
    if (s->bass_mode) { synthfm_render_clean(s,out,n); return; }
    a_step=1.0f/(s->attack*SYNTHFM_SR+1.0f);
    d_step=1.0f/(s->decay*SYNTHFM_SR+1.0f);
    r_step=1.0f/(s->release*SYNTHFM_SR+1.0f);
    for(j=0;j<SYNTHFM_VOICES;j++) {
        float inc=s->voice[j].freq/SYNTHFM_SR;
        v_inc[j]=inc>0.45f ? 0.45f : inc;
    }
    for(i=0;i<n;i++) { float mix=0.0f; int active=0;
        for(j=0;j<SYNTHFM_VOICES;j++) { synthfm_voice_t *v=&s->voice[j]; float mod, sample, inc;
            if(!v->active)continue;
            active++;
            if(v->gate) {
                if(v->stage==1) { v->env+=(1.0f-v->env)*a_step; if(v->env>=0.9995f){v->env=1.0f;v->stage=2;} }
                else if(v->stage==2) { v->env+=(s->sustain-v->env)*d_step; if(v->env<=s->sustain+0.0005f){v->env=s->sustain;v->stage=3;} }
            } else { v->stage=4; v->env-=v->env*r_step; if(v->env<0.001f /* CPU draft5: -60dB tail expiry, was -82dB stacked tails */){v->env=0.0f;v->active=0;v->stage=0;continue;} }
            inc=v_inc[j];
            /* index envelope: the clang decays with the note instead of
             * sustaining at full brightness (0.2.36) */
            /* 0.2.43 HF cap: above ~1.3 kHz the index folds back
             * (Hard Digital at high notes sprayed aliasing HF) */
            { float hf = inc > 0.03f ? 0.03f / inc : 1.0f;
              mod=fm_sinf(v->mod_phase*6.28318530718f + v->last_mod*s->feedback)
                * s->index * hf * (0.25f + 0.75f * v->env); }
            sample=fm_sinf(v->carrier_phase*6.28318530718f + mod);
            /* post lowpass ~9 kHz (sidebands no longer fold from
             * Nyquist) + DC blocker ~20 Hz (ratio-1 basses' near-DC
             * wobble ate headroom and pumped the master) */
            v->lp += (sample - v->lp) * 0.72f;
            sample = v->lp - v->dc;
            v->dc += (v->lp - v->dc) * 0.0028f;
            v->last_mod=mod; v->mod_phase+=inc*s->ratio; v->carrier_phase+=inc;
            if(v->mod_phase>=1.0f)v->mod_phase-=fm_floorf(v->mod_phase);
            if(v->carrier_phase>=1.0f)v->carrier_phase-=1.0f;
            mix+=sample*v->env*v->velocity;
        }
        { static const float inv_sqrt[5]={0,1,.7071f,.5774f,.5f}; out[i]=active ? mix*s->volume*inv_sqrt[active<4?active:4] : 0.0f; } /* 0.2.40 1/sqrt(active) */
    }
}
