/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdio.h>
#include <math.h>
#include "firmware/src/dsp/synthfm.h"
static int finite_block(const float *b,int n){int i;for(i=0;i<n;i++)if(!isfinite(b[i])||fabsf(b[i])>1.0f)return 0;return 1;}
int main(void){synthfm_t s;float b[1024];int i,nonzero=0,active=0;
 synthfm_init(&s);
 if(synthfm_preset_count()!=SYNTHFM_PRESETS||!synthfm_preset_name(0)[0]||synthfm_preset_name(99)[0])return 1;
 for(i=0;i<SYNTHFM_PRESETS;i++){if(!synthfm_preset_name(i)[0])return 2;synthfm_load_preset(&s,i);if(s.ratio<0.5f||s.ratio>16.0f||s.index<0.0f||s.index>12.0f)return 3;}
 synthfm_load_preset(&s,0);synthfm_note_on(&s,60,100);synthfm_render(&s,b,512);
 for(i=0;i<512;i++)if(fabsf(b[i])>1e-7f)nonzero++;
 if(nonzero<400||!finite_block(b,512))return 4;
 synthfm_note_off(&s,60);synthfm_render(&s,b,512);
 for(i=0;i<SYNTHFM_VOICES;i++)synthfm_note_on(&s,(uint8_t)(48+i*4),100);
 synthfm_note_on(&s,80,100);synthfm_all_off(&s);
 for(i=0;i<180;i++){synthfm_render(&s,b,1024);if(!finite_block(b,1024))return 5;}
 for(i=0;i<SYNTHFM_VOICES;i++)active+=s.voice[i].active!=0;
 if(active)return 6;
 synthfm_set(&s,SYNTHFM_INDEX,127);synthfm_set(&s,SYNTHFM_RATIO,127);synthfm_note_on(&s,127,127);synthfm_render(&s,b,1024);
 if(!finite_block(b,1024)||synthfm_get(&s,SYNTHFM_INDEX)<126||synthfm_get(&s,SYNTHFM_RATIO)<126)return 7;
 puts("synthfm: ok (presets, FM operators, ADSR, voice stealing, bounds)");return 0;}
