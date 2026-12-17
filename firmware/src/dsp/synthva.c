/* SPDX-License-Identifier: GPL-3.0-only */
#include "synthva.h"
#include "fastmath.h"

/* Compact preset bank. Values use the same 0..127 scale as X0X pots. */
static const uint8_t presets[SYNTHVA_PRESETS][SYNTHVA_NPARAMS] = {
    { 116,  22,  0, 34, 96, 18,   0,  4, 100, 64}, /* Hard Saw */
    {  96,  64,  0, 30, 76, 12, 127,  3,  76, 38}, /* Acid Pulse */
    {  98,  72,  0, 34, 30,  8,  72,  0, 104, 44}, /* Resonant Stab: short, bright, no organ sustain (0.2.40) */
    { 108,  34,  0, 48, 88, 22, 127,  8,  64, 52}, /* Rave PWM (0.2.43 trim down) */
    { 127,  80,  0, 22, 64,  9,  24,  2, 127, 64}, /* Industrial Bite */
    {  88,  36,  0, 30, 38, 10,  64,  0, 100, 40}, /* Sub Square (0.2.43 trim up): saw/square techno stab, was 50% square organ sustain (0.2.40) */
    { 118,  56,  0, 42, 46, 16,  24, 18, 100, 52}, /* Detuned Lead: alive saw, sustain cut (0.2.40) */
    { 120,  28,  0, 42,  0, 12,   0,  0,  96, 64}, /* Short Pluck */
    {  62,  40,  0, 68,  0, 40,  90, 10,  90, 56}  /* Dub Stab (0.2.37, appended; 0.2.43 trim down) */
};
static const char *const preset_names[SYNTHVA_PRESETS] = {
    "Hard Saw", "Acid Pulse", "Resonant Stab", "Rave PWM",
    "Industrial Bite", "Sub Square", "Detuned Lead", "Short Pluck", "Dub Stab"
};
static float note_hz(uint8_t n) { return 440.0f * fm_exp2f(((float)n - 69.0f) * (1.0f / 12.0f)); }
static float norm(uint8_t v) { return (float)v * (1.0f / 127.0f); }
/* inv_dt = 1/dt, hoisted per voice per render (0.2.26: was a divide
 * per PolyBLEP call, three calls per voice per sample) */
static float poly_blep(float t, float dt, float inv_dt)
{
    if (dt <= 0.0f) return 0.0f;
    if (t < dt) { t *= inv_dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) * inv_dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
void synthva_init(synthva_t *s)
{
    int i;
    if (!s) return;
    for (i=0;i<SYNTHVA_VOICES;i++) {
        synthva_voice_t *v=&s->voice[i];
        v->phase_a=v->phase_b=v->env=v->filter=v->filter2=v->freq=v->velocity=0.0f;
        v->note=0; v->gate=v->active=v->env_stage=0; v->age=0;
    }
    s->age=0;
    synthva_load_preset(s, 0);
}
void synthva_set(synthva_t *s, int p, uint8_t v)
{
    float x;
    if (!s || p < 0 || p >= SYNTHVA_NPARAMS) return;
    if (v > 127) v = 127;   /* a pot is 0..127: past it resonance passed 0.92
                             * and the filter feedback could run away */
    x=norm(v);
    switch(p) {
    case SYNTHVA_CUTOFF: s->cutoff=150.0f*fm_exp2f(x*6.32f); s->cutoff_pot=v; break; /* exp 150 Hz..12 kHz (0.2.36) */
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
    case SYNTHVA_CUTOFF: return s->cutoff_pot;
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
uint8_t synthva_preset_value(int p, int i)
{
    return p >= 0 && p < SYNTHVA_PRESETS && i >= 0 && i < SYNTHVA_NPARAMS ? presets[p][i] : 0;
}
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
    /* two passes: same note first (an inactive slot earlier in the
     * array must not duplicate a sounding note), then free, then oldest */
    for (i=0;i<SYNTHVA_VOICES;i++)
        if (s->voice[i].active && s->voice[i].note==note) { pick=i; oldest=0; break; }
    if (oldest)
        for (i=0;i<SYNTHVA_VOICES;i++) {
            synthva_voice_t *v=&s->voice[i];
            if (!v->active) { pick=i; break; }
            if (v->age < oldest) { oldest=v->age; pick=i; }
        }
    { synthva_voice_t *v=&s->voice[pick]; v->note=note; v->freq=note_hz(note); v->velocity=norm(velocity); v->env=0.0f; v->gate=1; v->active=1; v->env_stage=1; v->age=++s->age; }
}
void synthva_note_off(synthva_t *s, uint8_t note)
{ int i; if(!s)return; for(i=0;i<SYNTHVA_VOICES;i++) if(s->voice[i].active && s->voice[i].note==note) s->voice[i].gate=0; }
void synthva_all_off(synthva_t *s)
{ int i; if(!s)return; for(i=0;i<SYNTHVA_VOICES;i++) s->voice[i].gate=0; }
int synthva_active(const synthva_t *s)
{
    int j;
    if (!s) return 0;
    for (j=0;j<SYNTHVA_VOICES;j++)
        if (s->voice[j].active) return 1;
    return 0;
}
void synthva_render(synthva_t *s, float *out, int n)
{
    int i,j;
    /* 0.2.26: envelope steps / filter coeff / per-voice inc hoisted --
     * they were divides per voice per sample */
    float a_step, d_step, r_step, g, a1, a2, a3, det_a, det_b;
    float v_inc[SYNTHVA_VOICES], v_inv[SYNTHVA_VOICES];
    if (!s || !out || n<=0) return;
    a_step=1.0f/(s->attack*SYNTHVA_SR+1.0f);
    d_step=1.0f/(s->decay*SYNTHVA_SR+1.0f);
    r_step=1.0f/(s->release*SYNTHVA_SR+1.0f);
    /* 0.2.36: a real 2-pole TPT SVF. The old one-pole with feedback
     * had no resonance peak at all (reso up = thinner/quieter) and a
     * ~1-3.3 kHz ceiling: every VA preset dull. Q from resonance,
     * gain compensation so reso does not eat the level. */
    {
        float fc = fm_clampf(s->cutoff, 60.0f, 12000.0f);
        float q = 0.6f + s->resonance * 6.0f;
        g = fm_tanf(3.14159265f * fc / SYNTHVA_SR);
        a1 = 1.0f / (1.0f + g * (g + 1.0f / q));
        a2 = g * a1;
        a3 = g * a2;
    }
    det_a = 1.0f - s->detune * 0.5f;    /* symmetric detune: the pair */
    det_b = 1.0f + s->detune * 0.5f;    /* stays centred on pitch */
    for(j=0;j<SYNTHVA_VOICES;j++) {
        float inc=s->voice[j].freq/SYNTHVA_SR;
        if(inc>0.45f) inc=0.45f;
        v_inc[j]=inc;
        v_inv[j]=inc>0.0f ? 1.0f/inc : 0.0f;
    }
    for (i=0;i<n;i++) {
        float mix=0.0f;
        int active=0;
        for(j=0;j<SYNTHVA_VOICES;j++) {
            synthva_voice_t *v=&s->voice[j]; float a,b,x,inc;
            if (!v->active) continue;
            active++;
            /* Four-stage ADSR. Stage 1=attack, 2=decay, 3=sustain, 4=release. */
            if (v->gate) {
                if (v->env_stage == 1) {
                    v->env += (1.0f-v->env)*a_step;
                    if (v->env >= 0.9995f) { v->env=1.0f; v->env_stage=2; }
                } else if (v->env_stage == 2) {
                    v->env += (s->sustain-v->env)*d_step;
                    if (v->env <= s->sustain+0.0005f) { v->env=s->sustain; v->env_stage=3; }
                } else if (v->env_stage != 3) {
                    v->env_stage=1;
                }
            } else {
                v->env_stage=4;
                v->env -= v->env*r_step;
                if (v->env<0.00008f) { v->env=0.0f; v->active=0; v->env_stage=0; continue; }
            }
            inc=v_inc[j];
            a=v->phase_a; b=v->phase_b;
            /* PolyBLEP saw and pulse reduce aliasing without tables or extra memory. */
            x=2.0f*a-1.0f-poly_blep(a,inc,v_inv[j]);
            { float pw=s->pulse; float sq=(b<pw)?1.0f:-1.0f; sq += poly_blep(b,inc,v_inv[j]); { float t=b-pw; if(t<0.0f)t+=1.0f; sq -= poly_blep(t,inc,v_inv[j]); }
              sq -= (2.0f*pw-1.0f);   /* pulse DC removal: duty != 0.5 ate headroom (DC to -0.20) */
              x=(1.0f-s->osc_mix)*x+s->osc_mix*sq; }
            v->phase_a += inc*det_a; if(v->phase_a>=1.0f)v->phase_a-=1.0f;
            v->phase_b += inc*det_b; if(v->phase_b>=1.0f)v->phase_b-=1.0f;
            { float v3=x-v->filter2; float v1=a1*v->filter+a2*v3;
              float v2=v->filter2+a2*v->filter+a3*v3;
              v->filter=2.0f*v1-v->filter; v->filter2=2.0f*v2-v->filter2;
              mix += v2*v->env*v->velocity; }
        }
        /* 0.2.40: 1/sqrt(active), not 1/active -- inaudible release tails
         * ducked new notes then swelled +9..11 dB when they expired */
        { static const float inv_sqrt[9]={0,1,.7071f,.5774f,.5f,.4472f,.4082f,.378f,.3536f};
          out[i]=active ? mix*s->volume*inv_sqrt[active<8?active:8] : 0.0f; }
    }
}
