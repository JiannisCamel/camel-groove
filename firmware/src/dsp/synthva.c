/* SPDX-License-Identifier: GPL-3.0-only */
#include "synthva.h"
#include "fastmath.h"

/* Compact preset bank. Values use the same 0..127 scale as X0X pots. */
static const uint8_t presets[SYNTHVA_PRESETS][SYNTHVA_NPARAMS] = {
    {116, 22, 0, 34, 96, 18,   0,  4, 127, 64}, /* Hard Saw */
    { 76,108, 0, 30, 76, 12, 127,  3, 127, 22}, /* Acid Pulse */
    { 94,112, 0, 26, 24, 10,  88,  0, 127, 48}, /* Resonant Stab */
    {108, 34, 0, 48, 88, 22, 127, 26, 127, 38}, /* Rave PWM */
    {127,118, 0, 22, 42,  9,  48,  2, 127, 92}, /* Industrial Bite */
    { 38, 12, 0, 38,112, 14, 127,  0, 127, 16}, /* Sub Square */
    {104, 52, 0, 62, 84, 28,  18, 58, 127, 64}, /* Detuned Lead */
    {120, 28, 0, 42,  0, 12,   0,  0, 127, 64}  /* Short Pluck */
};
static const char *const preset_names[SYNTHVA_PRESETS] = {
    "Hard Saw", "Acid Pulse", "Resonant Stab", "Rave PWM",
    "Industrial Bite", "Sub Square", "Detuned Lead", "Short Pluck"
};
static float note_hz(uint8_t n) { return 440.0f * fm_exp2f(((float)n - 69.0f) * (1.0f / 12.0f)); }
static float norm(uint8_t v) { return (float)v * (1.0f / 127.0f); }
static float poly_blep(float t, float dt)
{
    if (dt <= 0.0f) return 0.0f;
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
void synthva_init(synthva_t *s)
{
    int i;
    if (!s) return;
    for (i=0;i<SYNTHVA_VOICES;i++) {
        synthva_voice_t *v=&s->voice[i];
        v->phase_a=v->phase_b=v->env=v->filter=v->freq=v->velocity=0.0f;
        v->note=0; v->gate=v->active=v->env_stage=0; v->age=0;
    }
    s->age=0;
    synthva_load_preset(s, 0);
}
void synthva_set(synthva_t *s, int p, uint8_t v)
{
    float x;
    if (!s || p < 0 || p >= SYNTHVA_NPARAMS) return;
    x=norm(v);
    switch(p) {
    case SYNTHVA_CUTOFF: s->cutoff=0.015f + x*0.965f; break;
    case SYNTHVA_RESONANCE: s->resonance=x*0.92f; break;
    case SYNTHVA_ATTACK: s->attack=0.001f + x*x*1.8f; break;
    case SYNTHVA_DECAY: s->decay=0.008f + x*x*2.5f; break;
    case SYNTHVA_SUSTAIN: s->sustain=x; break;
    case SYNTHVA_RELEASE: s->release=0.008f + x*x*3.0f; break;
    case SYNTHVA_OSC_MIX: s->osc_mix=x; break;
    case SYNTHVA_DETUNE: s->detune=x*0.035f; break;
    case SYNTHVA_VOLUME: s->volume=x*0.55f; break;
    case SYNTHVA_PULSE: s->pulse=0.08f + x*0.84f; break;
    }
}
uint8_t synthva_get(const synthva_t *s, int p)
{
    float x=0.0f;
    if (!s || p<0 || p>=SYNTHVA_NPARAMS) return 0;
    switch(p) {
    case SYNTHVA_CUTOFF: x=(s->cutoff-0.015f)/0.965f; break;
    case SYNTHVA_RESONANCE: x=s->resonance/0.92f; break;
    case SYNTHVA_ATTACK: x=fm_sqrtf((s->attack-0.001f)/1.8f); break;
    case SYNTHVA_DECAY: x=fm_sqrtf((s->decay-0.008f)/2.5f); break;
    case SYNTHVA_SUSTAIN: x=s->sustain; break;
    case SYNTHVA_RELEASE: x=fm_sqrtf((s->release-0.008f)/3.0f); break;
    case SYNTHVA_OSC_MIX: x=s->osc_mix; break;
    case SYNTHVA_DETUNE: x=s->detune/0.035f; break;
    case SYNTHVA_VOLUME: x=s->volume/0.55f; break;
    case SYNTHVA_PULSE: x=(s->pulse-0.08f)/0.84f; break;
    }
    return (uint8_t)(fm_clampf(x,0.0f,1.0f)*127.0f+0.5f);
}
int synthva_preset_count(void) { return SYNTHVA_PRESETS; }
const char *synthva_preset_name(int p) { return p>=0 && p<SYNTHVA_PRESETS ? preset_names[p] : ""; }
void synthva_load_preset(synthva_t *s, int p)
{
    int i;
    if (!s || p<0 || p>=SYNTHVA_PRESETS) return;
    for(i=0;i<SYNTHVA_NPARAMS;i++) synthva_set(s,i,presets[p][i]);
}
void synthva_note_on(synthva_t *s, uint8_t note, uint8_t velocity)
{
    int i, pick=0; uint32_t oldest=0xffffffffu;
    if (!s || velocity==0) { if(s) synthva_note_off(s,note); return; }
    for (i=0;i<SYNTHVA_VOICES;i++) {
        synthva_voice_t *v=&s->voice[i];
        if (v->active && v->note==note) { pick=i; oldest=0; break; }
        if (!v->active) { pick=i; oldest=0; break; }
        if (v->age < oldest) { oldest=v->age; pick=i; }
    }
    { synthva_voice_t *v=&s->voice[pick]; v->note=note; v->freq=note_hz(note); v->velocity=norm(velocity); v->env=0.0f; v->gate=1; v->active=1; v->env_stage=1; v->age=++s->age; }
}
void synthva_note_off(synthva_t *s, uint8_t note)
{ int i; if(!s)return; for(i=0;i<SYNTHVA_VOICES;i++) if(s->voice[i].active && s->voice[i].note==note) s->voice[i].gate=0; }
void synthva_all_off(synthva_t *s)
{ int i; if(!s)return; for(i=0;i<SYNTHVA_VOICES;i++) s->voice[i].gate=0; }
void synthva_render(synthva_t *s, float *out, int n)
{
    int i,j;
    if (!s || !out || n<=0) return;
    for (i=0;i<n;i++) {
        float mix=0.0f;
        int active=0;
        for(j=0;j<SYNTHVA_VOICES;j++) {
            synthva_voice_t *v=&s->voice[j]; float a,b,x,inc,fc,k;
            if (!v->active) continue;
            active++;
            /* Four-stage ADSR. Stage 1=attack, 2=decay, 3=sustain, 4=release. */
            if (v->gate) {
                if (v->env_stage == 1) {
                    float step=1.0f/(s->attack*SYNTHVA_SR+1.0f);
                    v->env += (1.0f-v->env)*step;
                    if (v->env >= 0.9995f) { v->env=1.0f; v->env_stage=2; }
                } else if (v->env_stage == 2) {
                    float step=1.0f/(s->decay*SYNTHVA_SR+1.0f);
                    v->env += (s->sustain-v->env)*step;
                    if (v->env <= s->sustain+0.0005f) { v->env=s->sustain; v->env_stage=3; }
                } else if (v->env_stage != 3) {
                    v->env_stage=1;
                }
            } else {
                v->env_stage=4;
                { float release_step=1.0f/(s->release*SYNTHVA_SR+1.0f);
                  v->env -= v->env*release_step; }
                if (v->env<0.00008f) { v->env=0.0f; v->active=0; v->env_stage=0; continue; }
            }
            inc=v->freq/SYNTHVA_SR;
            if(inc>0.45f) inc=0.45f;
            a=v->phase_a; b=v->phase_b;
            /* PolyBLEP saw and pulse reduce aliasing without tables or extra memory. */
            x=2.0f*a-1.0f-poly_blep(a,inc);
            { float pw=s->pulse; float sq=(b<pw)?1.0f:-1.0f; sq += poly_blep(b,inc); { float t=b-pw; if(t<0.0f)t+=1.0f; sq -= poly_blep(t,inc); } x=(1.0f-s->osc_mix)*x+s->osc_mix*sq; }
            v->phase_a += inc; if(v->phase_a>=1.0f)v->phase_a-=1.0f;
            v->phase_b += inc*(1.0f+s->detune); if(v->phase_b>=1.0f)v->phase_b-=1.0f;
            fc=fm_clampf(s->cutoff,0.01f,0.98f);
            k=fc*fc*0.22f;
            /* Stable one-pole low-pass with a modest resonant feedback emphasis. */
            { float y=x-v->filter*(0.15f+s->resonance*0.75f); v->filter += (y-v->filter)*k; }
            mix += v->filter*v->env*v->velocity;
        }
        out[i]=active ? mix*s->volume*(1.0f/(float)active) : 0.0f;
    }
}
