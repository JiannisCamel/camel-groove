/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <math.h>
#include "firmware/src/dsp/synthva.h"
static int finite_block(const float *b, int n) { int i; for(i=0;i<n;i++) if(!isfinite(b[i]) || fabsf(b[i])>2.0f) return 0; return 1; }
int main(void) {
    synthva_t s; float b[2048]; int i,nonzero=0,active=0;
    synthva_init(&s);
    if(synthva_preset_count()!=SYNTHVA_PRESETS || !synthva_preset_name(0)[0] || synthva_preset_name(99)[0]) return 1;
    for(i=0;i<SYNTHVA_PRESETS;i++) {
        if(!synthva_preset_name(i)[0]) return 2;
        synthva_load_preset(&s,i);
        if(s.cutoff<100.0f || s.cutoff>13000.0f || s.pulse<0.07f || s.pulse>0.93f) return 3;
    }
    synthva_load_preset(&s,0);
    synthva_note_on(&s,60,100); synthva_render(&s,b,512);
    for(i=0;i<512;i++) if(fabsf(b[i])>1e-7f) nonzero++;
    if(nonzero<400 || !finite_block(b,512)) return 4;
    synthva_note_off(&s,60); synthva_render(&s,b,512);
    for(i=0;i<4;i++) synthva_note_on(&s,(uint8_t)(60+i*3),100);
    synthva_render(&s,b,512); synthva_note_on(&s,80,100); /* voice-steal path */
    synthva_all_off(&s);
    for(i=0;i<80;i++) { synthva_render(&s,b,2048); if(!finite_block(b,2048)) return 5; }
    for(i=0;i<SYNTHVA_VOICES;i++) active += s.voice[i].active != 0;
    if(active) return 6;
    synthva_set(&s,SYNTHVA_RESONANCE,127); synthva_set(&s,SYNTHVA_CUTOFF,127);
    synthva_note_on(&s,127,127); synthva_render(&s,b,2048);
    if(!finite_block(b,2048)) return 7;
    if(synthva_get(&s,SYNTHVA_CUTOFF)<126 || synthva_get(&s,SYNTHVA_RESONANCE)<126) return 8;
    synthva_set(&s,-1,10); synthva_set(&s,SYNTHVA_NPARAMS,10); /* invalid indices are ignored */
    /* a pot past 127 (a corrupt project/motion value) clamps: resonance
     * must not pass its 0.92 design maximum into filter runaway */
    synthva_set(&s,SYNTHVA_RESONANCE,255);
    if(s.resonance>0.9201f || synthva_get(&s,SYNTHVA_RESONANCE)!=127) return 11;
    synthva_set(&s,SYNTHVA_VOLUME,200);
    if(synthva_get(&s,SYNTHVA_VOLUME)!=127) return 12;
    /* ADSR must actually reach the programmed sustain level while held. */
    synthva_all_off(&s);
    for(i=0;i<80;i++) synthva_render(&s,b,2048);
    synthva_set(&s,SYNTHVA_ATTACK,0); synthva_set(&s,SYNTHVA_DECAY,0);
    synthva_set(&s,SYNTHVA_SUSTAIN,32); synthva_set(&s,SYNTHVA_RELEASE,0);
    synthva_note_on(&s,64,100);
    for(i=0;i<24;i++) synthva_render(&s,b,2048);
    if(s.voice[0].env_stage!=3 || fabsf(s.voice[0].env-(32.0f/127.0f))>0.01f) return 9;
    synthva_note_off(&s,64); synthva_render(&s,b,2048);
    if(s.voice[0].env_stage!=4) return 10;
    puts("synthva: ok (presets, parameters, polyBLEP, voice stealing, ADSR, release, bounds)"); return 0;
}
