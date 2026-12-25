/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X app: the project (everything that is saved) and the app-level entry points.
 * Included by the unity build after gfx.c, so drawing helpers are in scope. */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "engine.h"
#include "../seq/pattern.h"
#include "../seq/sequencer.h"
#include "../seq/tb3po.h"
#include "../seq/motion.h"
#include "../dsp/fxbus.h"            /* FX_* param indices (the send pages) */

#ifndef X0X_VERSION                     /* a release build passes its own (tools/build.py --release) */
#define X0X_VERSION "0.2.71-beta"
#endif
#define PROJ_MAGIC 0x50305830u           /* "0X0P" */
#define PROJ_FORMAT 3u
#define PROJ_STEREO 2u
#define PROJ_SND_REV 11u                 /* revision 11: BREAK removed, Synth 3 in its target slot,
                                          * the mixer's DJ filter pot (T_MIX 4, 64 = off);
                                          * revision 10: the kompania's pots (Synth 2's 12..15);
                                          * revision 9: Synth 1 changed from selectable VA/FM to a dedicated bass bank;
                                          * revision 8: 909 removed; 808 + 303A + Synth 1 + Synth 2 + break;
                                          * 2: the master's one-knob COMP and FILTER, the delay's TAPE;
                                          * 3: the former 909 BD had sends (REV, DLY at 8, 9; PAN moved to 10);
                                          * 4: the 808 BD too (REV, DLY at 7, 8; PAN moved to 9);
                                          * 5: the break's FILTER (pot 2, 64 = off; was unused, 0);
                                          * 6: PING WIDTH (FX_DL_WIDTH; was unused, 0) replaces
                                          *    PING-PONG's switch (FX_DL_PING): on = 127, off = 0 */

typedef struct {
    uint32_t magic, format;
    uint8_t palette, keyled, clk_out, notes_out;   /* keyled: 0 off, 1 keys and the buttons' glow, 2 keys only */
    uint16_t bpm_x10;
    uint8_t accent_q7, keysound;         /* black drum keys sound: 0 = only when stopped or recording, 1 = always */
    uint8_t autosave_off;                /* 0: save by itself while stopped and idle (ui.c autosave) */
    uint8_t rsv_bright;                  /* was the screen's brightness (removed: always full); unused */
    uint8_t stereo;                      /* the pans the sound has: 0 none (saved mono), 1 the parts', 2 the
                                          * drum voices' too (PROJ_STEREO); a load centres what is missing */
    uint8_t snd_rev;                     /* the sound layout revision (PROJ_SND_REV) */
    uint8_t midi_ch[NPARTS];                  /* each part's MIDI channel (in and out): 0 = its default, 1-16, 17 = OFF */
    uint8_t out_loud;                    /* 1: the output 6 dB hotter (the codec's full scale) */
    uint8_t usb_full;                    /* 1: USB audio at full level, the MASTER knob for the FM-1's own outputs */
    uint8_t one_core;                    /* 1: the second core stays off (GLO > 2ND CORE, or after it crashed
                                          * beside it); applies at the next power-on. Older projects: 0, two */
    uint8_t cc_out;                      /* CC OUT: 0 OFF, 1 KNOBS, 2 ALL (CC_OUT_*). Older projects: 0, off */
    uint8_t mix_ch;                      /* MIX MIDI CH: 0 = its default (1), 1-16, 17 = OFF */
    uint16_t vmute;                      /* legacy global drum-track mutes (first 0.2.55 draft): migrated
                                          * into pattern 1 on load, then kept 0 */
    uint8_t part_mute;                   /* legacy global channel mutes, as above */
    uint16_t pat_mute[NPAT];             /* 0.2.55: each pattern's own closed mixer, packed: bits 0-4
                                          * channels (bit p), bits 5-15 drum tracks (bit v + 5). A
                                          * pattern remembers its mixer, so a song is built pattern
                                          * by pattern (Jiannis). Appended: older projects load 0. */
} settings_t;

/* the song and the motion lanes: one blob, split across OBJ_SONG and OBJ_MOTION */
typedef struct {
    song_t song;
    lane_t lane[NLANE];
} arrange_t;

typedef struct {
    settings_t set;
    sound_t sound;
    pattern_t pat[NPAT];
    arrange_t arr;
} project_t;

extern project_t proj;
/* DRAFT pattern-cast: per-pattern preset overrides (s1, s2 engine,
 * s2 preset, s3 preset; value + 1, 0 = none), persisted in the
 * settings object's tail after settings_t (project.c). Pool, not
 * .bss: RAM headroom is 64 B over its floor. */
extern uint8_t pat_cast_ovr[NPAT][4];
/* DRAFT pattern-cast: the generation seed of the cast seated on each
 * pattern, recorded only when THIS firmware generates the track (0 =
 * none). Recall happens only while it still matches the pattern's
 * Synth 3 lane seed: a pattern saved before pattern-cast holds the
 * generator's final RNG state there, not its cast's seed, so it is
 * never re-derived -- it keeps the saved sound, as before. Persisted
 * after pat_cast_ovr in the settings object's tail. */
extern uint32_t pat_cast_seed[NPAT];
/* Cast version in the marker itself (no new storage): record ==
 * lane seed = pre-hybrid, == ~seed = live 0.2.65/0.2.66 hybrid,
 * == seed ^ CAST_SEED_DRAFT_XOR = this draft (16-combo cast).
 * Live firmware sees a draft record as a non-match, so a draft-born
 * pattern downgraded to live keeps its saved sound, never a
 * re-derived wrong cast. */
#define CAST_SEED_DRAFT_XOR 0xC4572A11u
/* seed ^ this = rebetiko-remix-born (cast version 3 in pattern.c);
 * live/older firmware sees a non-match and keeps the saved sound. */
#define CAST_SEED_REMIX_XOR 0xC4572B22u
/* seed ^ this = techno-rebetiko-2-born (cast version 4 in pattern.c) */
#define CAST_SEED_TECHNO2_XOR 0xC4572C33u
/* seed ^ this = techno-born (cast version 0 in pattern.c, audit marker) */
#define CAST_SEED_TECHNO_XOR 0xC4572D44u
/* seed ^ this = two-turntables-born (cast version 5 in pattern.c) */
#define CAST_SEED_TWODECK_XOR 0xC4572E55u
#define CAST_SEED_DECK10_XOR 0xD10C457u

void project_defaults(void);
int project_load(void);                  /* 0 = loaded (bad settings alone fall back to defaults, the project stays);
                                          * -1 = the project itself did not load: the caller resets to defaults */
int project_save(void);                  /* 0 = saved and verified; -7 = too much to fit (nothing written) */
int project_save_settings(void);         /* the settings alone (proj.set as it is): 0 = saved */
void project_apply_io(void);             /* the settings into the sequencer and the engine: MIDI, the output */
void project_apply_cc(void);             /* CC OUT and MIX MIDI CH into the engine */
int project_mem_pct(void);
void project_flash_changed(void);        /* a restore wrote the flash: the next save writes every object */               /* how full the room for patterns, song and motion is, % */

void ui_init(void);
void ui_frame(void);
void ui_input_only(void);
int ui_dirty(void);
void ui_say(const char *a, const char *b);
void ui_warn(const char *a, const char *b);   /* ui_say for what did not happen: a screen reader says it whole */
/* backup and restore over USB (backup.c) */
void ui_flush(void);                     /* stopped: the unsaved changes saved now (a backup takes the flash's) */
void ui_hold_saves(int on);              /* 1: no save until 0 (a backup streams the flash) */
void ui_song_code(int code, int genre); /* song code CG-xxxx: genre 1 techno, 2 rebetiko (0.2.57 draft) */
void ui_redraw(void);                    /* the whole screen drawn again at the next frame */
void ui_mirror_redraw(void);             /* the same, without blanking (screen mirroring, mirror.c) */
void app_restored(void);                 /* a restore wrote the project: loaded again, as at power-on */
