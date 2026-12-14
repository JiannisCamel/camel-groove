/* SPDX-License-Identifier: GPL-3.0-only */
/* CAMEL X0X compact virtual-analogue voice bank. */
#pragma once
#include <stdint.h>
#define SYNTHVA_VOICES 4
#define SYNTHVA_SR 44100.0f
#define SYNTHVA_PRESETS 9

enum { SYNTHVA_CUTOFF, SYNTHVA_RESONANCE, SYNTHVA_ATTACK, SYNTHVA_DECAY,
       SYNTHVA_SUSTAIN, SYNTHVA_RELEASE, SYNTHVA_OSC_MIX, SYNTHVA_DETUNE,
       SYNTHVA_VOLUME, SYNTHVA_PULSE, SYNTHVA_NPARAMS };
typedef struct {
    float phase_a, phase_b, env, filter, filter2;
    float freq, velocity;
    uint8_t note, gate, active, env_stage;
    uint32_t age;
} synthva_voice_t;
typedef struct {
    synthva_voice_t voice[SYNTHVA_VOICES];
    float cutoff, resonance, attack, decay, sustain, release;
    float osc_mix, detune, volume, pulse;
    uint8_t cutoff_pot;
    uint32_t age;
} synthva_t;
void synthva_init(synthva_t *s);
void synthva_note_on(synthva_t *s, uint8_t note, uint8_t velocity);
void synthva_note_off(synthva_t *s, uint8_t note);
void synthva_all_off(synthva_t *s);
void synthva_render(synthva_t *s, float *out, int n);
int synthva_active(const synthva_t *s);   /* any voice sounding (mixer skip, 0.2.26) */
void synthva_set(synthva_t *s, int param, uint8_t value);
uint8_t synthva_get(const synthva_t *s, int param);
int synthva_preset_count(void);
const char *synthva_preset_name(int preset);
void synthva_load_preset(synthva_t *s, int preset);
uint8_t synthva_preset_value(int preset, int param);
