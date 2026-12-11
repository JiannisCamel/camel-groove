/* SPDX-License-Identifier: GPL-3.0-only */
#include "synthfm.h"
#include "fastmath.h"
static const uint8_t presets[SYNTHFM_PRESETS][SYNTHFM_NPARAMS] = {
    {  8,  82, 18, 0, 34, 92, 14,127}, /* FM Rumble Bass */
    {  4, 112, 42, 0, 28, 38, 10,127}, /* Metallic Stab */
    {  1,  78, 18, 0, 36, 82, 12,127}, /* Acid FM */
    { 12,  76, 54, 0, 52, 78, 18,127}, /* Digital Rave */
    { 32, 120, 92, 0, 68, 64, 28,127}, /* Industrial Clang */
    {  2,  28,  4, 0, 44,112, 14,127}, /* Sub FM */
    { 16,  56, 30, 0, 72, 88, 36,127}, /* FM Lead */
    { 64, 104, 76, 0, 30, 58, 10,127}  /* Hard Digital */
};
static const char *const names[SYNTHFM_PRESETS] = {"FM Rumble Bass","Metallic Stab","Acid FM","Digital Rave","Industrial Clang","Sub FM","FM Lead","Hard Digital"};
/* Dedicated Synth 1 bass bank: eight FM patches plus three clean basses,
 * all voiced for the low register; Synth 2 keeps its own VA/FM bank. */
static const uint8_t bass_presets[SYNTHFM_BASS_PRESETS][SYNTHFM_NPARAMS] = {
    {  2,  18,  2,  0, 52,112, 18,127}, /* Deep Round */
    {  1,  10,  0,  0, 68,127, 12,127}, /* Pure Sub */
    {  3,  74, 12,  0, 38, 96, 16,127}, /* Acid Bite */
    {  6,  58, 24,  0, 44,104, 22,127}, /* Rubber FM */
    {  8,  92, 48,  0, 56, 88, 30,127}, /* Reese Drive */
    {  2,  34,  6,  0, 24, 72, 14,127}, /* Pluck Bass */
    {  4, 108, 64,  0, 72, 80, 26,127}, /* Dark Growl */
    {  1,  46,  4,  0, 88,127, 38,127}, /* Long Sub */
    /* Clean basses: same eight pots, reinterpreted by bass_mode --
     * Harmonics/Bite/Growl become harmonic warmth / brightness /
     * drive-or-resonance. No samples, no tables. */
    { 48, 20,  0,  4, 60,105, 30,127}, /* Clean Sub: sine + gentle 2nd/3rd harmonic */
    { 40, 30, 24,  6, 80,120, 64,127}, /* Dub Round: warm, long, soft saturation */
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
    case SYNTHFM_RATIO: s->ratio = 0.5f + x * 15.5f; break;
    case SYNTHFM_INDEX: s->index = x * 12.0f; break;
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
    case SYNTHFM_RATIO: x=(s->ratio-0.5f)/15.5f; break;
    case SYNTHFM_INDEX: x=s->index/12.0f; break;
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
    for (i=0;i<SYNTHFM_VOICES;i++) { synthfm_voice_t *v=&s->voice[i]; v->carrier_phase=v->mod_phase=v->env=v->last_mod=v->freq=v->velocity=v->lp=0.0f; v->note=v->gate=v->active=v->stage=0; v->age=0; }
    s->age=0; s->bass_mode=0; synthfm_load_preset(s,0);
}
void synthfm_note_on(synthfm_t *s, uint8_t note, uint8_t velocity)
{
    int i, pick=0; uint32_t oldest=0xffffffffu;
    if (!s) return;
    if (!velocity) { synthfm_note_off(s,note); return; }
    for (i=0;i<SYNTHFM_VOICES;i++) { synthfm_voice_t *v=&s->voice[i]; if (v->active && v->note==note) { pick=i; oldest=0; break; } if (!v->active) { pick=i; oldest=0; break; } if (v->age<oldest) { oldest=v->age; pick=i; } }
    { synthfm_voice_t *v=&s->voice[pick]; v->note=note; v->freq=hz(note); v->velocity=norm(velocity); v->env=0.0f; v->gate=v->active=1; v->stage=1; v->last_mod=0.0f; if (s->bass_mode) { v->carrier_phase=0.0f; v->lp=0.0f; } v->age=++s->age; }
}
void synthfm_note_off(synthfm_t *s, uint8_t note) { int i; if(!s)return; for(i=0;i<SYNTHFM_VOICES;i++) if(s->voice[i].active && s->voice[i].note==note) s->voice[i].gate=0; }
void synthfm_all_off(synthfm_t *s) { int i; if(!s)return; for(i=0;i<SYNTHFM_VOICES;i++) s->voice[i].gate=0; }
/* Clean basses (presets 9-11): same envelope/mix as the FM path, but the
 * oscillator is a sine/sub or saw-plus-sub voice. Separate noinline render
 * so the target-cost budget measures this deliberate addition on its own. */
__attribute__((noinline)) static void synthfm_render_clean(synthfm_t *s, float *out, int n)
{
    int i,j; float harm=(s->ratio-0.5f)/15.5f, bite=s->index/12.0f, growl=s->feedback/0.8f;
    for(i=0;i<n;i++) { float mix=0.0f; int active=0;
        for(j=0;j<SYNTHFM_VOICES;j++) { synthfm_voice_t *v=&s->voice[j]; float sample, step, inc, th, x;
            if(!v->active)continue;
            active++;
            if(v->gate) {
                if(v->stage==1) { step=1.0f/(s->attack*SYNTHFM_SR+1.0f); v->env+=(1.0f-v->env)*step; if(v->env>=0.9995f){v->env=1.0f;v->stage=2;} }
                else if(v->stage==2) { step=1.0f/(s->decay*SYNTHFM_SR+1.0f); v->env+=(s->sustain-v->env)*step; if(v->env<=s->sustain+0.0005f){v->env=s->sustain;v->stage=3;} }
            } else { v->stage=4; step=1.0f/(s->release*SYNTHFM_SR+1.0f); v->env-=v->env*step; if(v->env<0.00008f){v->env=0.0f;v->active=0;v->stage=0;continue;} }
            inc=v->freq/SYNTHFM_SR; if(inc>0.45f)inc=0.45f;
            th=v->carrier_phase*6.28318530718f;
            if (s->bass_mode==1) {          /* Clean Sub */
                x=fm_sinf(th) + harm*0.55f*fm_sinf(2.0f*th) + harm*harm*0.18f*fm_sinf(3.0f*th);
                x*=0.92f/(1.0f+0.30f*harm);
                v->lp += (x-v->lp)*(0.035f+bite*0.10f);
                sample=v->lp*1.12f;
            } else if (s->bass_mode==2) {   /* Dub Round */
                float d=1.0f+growl*1.6f;
                x=fm_sinf(th) + (0.10f+0.38f*harm)*v->env*fm_sinf(2.0f*th) + 0.05f*fm_sinf(3.0f*th);
                x*=d; x=x/(1.0f+0.55f*(x<0.0f?-x:x))*(1.0f+0.35f*growl);
                v->lp += (x-v->lp)*(0.022f+bite*0.05f);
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
                sample=v->lp*2.45f;
            }
            v->carrier_phase+=inc;
            if(v->carrier_phase>=1.0f)v->carrier_phase-=1.0f;
            mix+=sample*v->env*v->velocity;
        }
        out[i]=active ? mix*s->volume*(1.0f/(float)active) : 0.0f;
    }
}
void synthfm_render(synthfm_t *s, float *out, int n)
{
    int i,j; if(!s || !out || n<=0)return;
    if (s->bass_mode) { synthfm_render_clean(s,out,n); return; }
    for(i=0;i<n;i++) { float mix=0.0f; int active=0;
        for(j=0;j<SYNTHFM_VOICES;j++) { synthfm_voice_t *v=&s->voice[j]; float mod, sample, step, inc;
            if(!v->active)continue;
            active++;
            if(v->gate) {
                if(v->stage==1) { step=1.0f/(s->attack*SYNTHFM_SR+1.0f); v->env+=(1.0f-v->env)*step; if(v->env>=0.9995f){v->env=1.0f;v->stage=2;} }
                else if(v->stage==2) { step=1.0f/(s->decay*SYNTHFM_SR+1.0f); v->env+=(s->sustain-v->env)*step; if(v->env<=s->sustain+0.0005f){v->env=s->sustain;v->stage=3;} }
            } else { v->stage=4; step=1.0f/(s->release*SYNTHFM_SR+1.0f); v->env-=v->env*step; if(v->env<0.00008f){v->env=0.0f;v->active=0;v->stage=0;continue;} }
            inc=v->freq/SYNTHFM_SR; if(inc>0.45f)inc=0.45f;
            mod=fm_sinf(v->mod_phase*6.28318530718f + v->last_mod*s->feedback)*s->index;
            sample=fm_sinf(v->carrier_phase*6.28318530718f + mod);
            v->last_mod=mod; v->mod_phase+=inc*s->ratio; v->carrier_phase+=inc;
            if(v->mod_phase>=1.0f)v->mod_phase-=fm_floorf(v->mod_phase);
            if(v->carrier_phase>=1.0f)v->carrier_phase-=1.0f;
            mix+=sample*v->env*v->velocity;
        }
        out[i]=active ? mix*s->volume*(1.0f/(float)active) : 0.0f;
    }
}
