/* SPDX-License-Identifier: GPL-3.0-only */
/* Compact two-operator FM voice bank for CAMEL X0X. */
#pragma once
#include <stdint.h>
#define SYNTHFM_VOICES 4
#define SYNTHFM_SR 44100.0f
#define SYNTHFM_PRESETS 8
#define SYNTHFM_BASS_PRESETS 8
enum { SYNTHFM_RATIO, SYNTHFM_INDEX, SYNTHFM_FEEDBACK, SYNTHFM_ATTACK,
       SYNTHFM_DECAY, SYNTHFM_SUSTAIN, SYNTHFM_RELEASE, SYNTHFM_VOLUME,
       SYNTHFM_NPARAMS };
typedef struct {
    float carrier_phase, mod_phase, env, last_mod, freq, velocity;
    uint8_t note, gate, active, stage;
    uint32_t age;
} synthfm_voice_t;
typedef struct {
    synthfm_voice_t voice[SYNTHFM_VOICES];
    float ratio, index, feedback, attack, decay, sustain, release, volume;
    uint32_t age;
} synthfm_t;
void synthfm_init(synthfm_t *s);
void synthfm_note_on(synthfm_t *s, uint8_t note, uint8_t velocity);
void synthfm_note_off(synthfm_t *s, uint8_t note);
void synthfm_all_off(synthfm_t *s);
void synthfm_render(synthfm_t *s, float *out, int n);
void synthfm_set(synthfm_t *s, int param, uint8_t value);
uint8_t synthfm_get(const synthfm_t *s, int param);
int synthfm_preset_count(void);
const char *synthfm_preset_name(int preset);
void synthfm_load_preset(synthfm_t *s, int preset);
int synthfm_bass_preset_count(void);
const char *synthfm_bass_preset_name(int preset);
uint8_t synthfm_bass_preset_value(int preset, int param);
void synthfm_load_bass_preset(synthfm_t *s, int preset);
