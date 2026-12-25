/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X user interface v2 (docs/plans/2026-10-03-ui.md): panel input, screens, the knob strip,
 * lists, questions, the readout, and the key lights.
 *
 * Grammar: ALGORITHM = part, PRESETS = pattern, SELECT = move (page / list row), KNOB 1-4 =
 * the four values in the knob strip (on every screen), SEL = open / run / yes, HOME = back.
 *
 * The screen is four bands (header, main top, main bottom, knob strip), each drawn into
 * Felucca's canvas and blitted only when its pixels changed: SPI time is the scarce thing.
 *
 * Keys: F3..G5; the 16 white keys are steps (HOME: patterns; SYNTH page:
 * presets 1-7), the 11 black keys a drum machine's tracks (HOME: part
 * mutes; HOME MIXER / MIX: channel select). */
#include "x0x.h"
#include "../dsp/fastmath.h"
#include "../dsp/master.h"
#include "../dsp/bass303.h"
#include "../dsp/synthva.h"                    /* Synth 2 VA parameters */
#include "../dsp/synthfm.h"                    /* Synth 1 bass bank and Synth 2 FM parameters */
#include "../dsp/pluck.h"                      /* Synth 2 plucked strings */
#include "../dsp/oneshot.h"                    /* one-shot performance sounds */
#include "../dsp/synth3.h"                     /* Synth 3 presets */
#include "undo.c"

/* ================================================================ model === */
static const int8_t KEY_WHITE[NKEYS] = {0, -1, 1, -1, 2, -1, 3, 4, -1, 5, -1, 6, 7, -1, 8, -1, 9, -1, 10, 11, -1, 12, -1, 13, 14, -1, 15};
static const int8_t KEY_BLACK[NKEYS] = {-1, 0, -1, 1, -1, 2, -1, -1, 3, -1, 4, -1, -1, 5, -1, 6, -1, 7, -1, -1, 8, -1, 9, -1, -1, 10, -1};
static uint8_t WHITE_KEY[16], BLACK_KEY[11];

enum { V_HOME, V_PART, V_GEN, V_FX, V_MIX, V_GLO, V_SONG, V_PERF, V_SEQ, NVIEWS };
static const char *const VIEW_N[NVIEWS] = {"HOME", "", "TB-3PO", "FX", "MIX", "GLOBAL", "SONG", "PERF", "SEQ"};
/* The other parts keep their identity colours; the 808 accent comes from the theme palette
 * (gfx.c C_ACCENT), so the first page follows THEME instead of staying X0X red. */
static const uint16_t PART_COL[NPARTS] = {RGB(255, 72, 64), RGB(130, 240, 90), RGB(70, 205, 255),
                                          RGB(180, 150, 255), RGB(214, 120, 255)};
static const char *const PART_N[NPARTS] = {"808", "303A", "SYNTH 1", "SYNTH 2", "SYNTH 3"};
static const char *const PART_S[NPARTS] = {"808", "303A", "SYN1", "SYN2", "S3"};   /* lane labels; S3 = Synth 3 */

/* overlays drawn over the main area */
enum { O_NONE, O_LIST, O_ASK };
enum { ACT_NONE, ACT_SAVE, ACT_CLEAR_PART, ACT_CLEAR_PAT, ACT_COPY, ACT_RESET, ACT_ABOUT, ACT_SONG_INS,
       ACT_SONG_DEL, ACT_SONG_CLR, ACT_PERF, ACT_PERF_TEST, ACT_REBETIKO, ACT_TECHNO, ACT_BREAK,
       ACT_SONG_BARS };

typedef struct {
    uint8_t view, part, prev_view;
    uint8_t sel[NPARTS];
    uint8_t page[NVIEWS][NPARTS];
    uint8_t spage;                     /* the 16 steps the white keys show: 0 = 1-16 .. 3 = 49-64 */
    uint8_t pbank;                     /* the 16 patterns HOME's white keys choose: 0 = 1-16, 1 = 17-32 */
    uint8_t mixsel;                    /* MIX's PARTS: the part the knobs set (black keys 1-5) */
    int8_t oct;
    uint8_t rec;
    uint8_t freeplay[NSEQ_BASS];           /* SEQ > FREE PLAY: the keys play the 303, nothing written (not saved) */
    uint8_t wpos[NSEQ_BASS];
    int8_t held_step;
    uint8_t step_edited;
    uint8_t step_preview;              /* the held step is sounding (only while stopped) */
    uint8_t step_created;              /* the press turned the held step on (its release keeps it) */
    int8_t hold_step;                  /* a drum machine: the step (white key) held, -1 none */
    uint8_t hold_created, hold_used;   /* drums: the press turned the step on; a knob used it */
    uint8_t gen_stale[NSEQ_BASS];          /* TB-3PO's knobs changed since the line was written */
    uint8_t reb_seed[2];                 /* REBETIKO: the last two notes played (the seed) */
    uint8_t reb_nseed;                   /* how many of them are set */
    uint32_t btn, keys, btn_used;
    int8_t chain_first;
    uint32_t enc_t[NE];
    uint8_t enc_run[NE];               /* quick detents in a row (acceleration waits for a spin) */
    char msg[40];                      /* say_as: prefix (up to 16) + a name (up to ~14) + NUL = 31 */
    uint32_t msg_until;
    int8_t touched;                    /* knob cell being turned (4 = tempo), -1 none */
    uint32_t touch_until;
    uint8_t overlay;
    uint8_t list_sel, list_top, list_n;
    uint8_t ask_act;
    uint16_t ask_arg;
    char ask_q[2][28];
    uint32_t frame;
    uint32_t dirty;
    uint32_t act_t;                    /* the last time anything was touched (autosave waits for quiet) */
    uint32_t saved_t;                  /* the last autosave */
    uint8_t last_autosave;             /* AUTOSAVE was just switched off: one more, which keeps that */
    uint8_t help;                      /* the help card on screen: its button + 1, 0 none */
    uint32_t down_t[NB];               /* when each button went down */
    uint32_t turn_t;                   /* the last encoder turn */
    uint8_t song_sel;                  /* the SONG screen's bar */
} ui_t;
static ui_t ui;
static uint8_t any_button;             /* a button has been pressed since power-on (the footer's first line) */
#define FOOT_GAP 7                     /* between the footer's parts */
static uint16_t footer_text(const char **a, const char **b, const char **c);
static int reb_page(void);              /* the REBETIKO page of V_GEN (defined before key_event) */
static int komp_page(void);             /* the KOMPANIA page beside it */
static int jam_page(void);              /* the JAM page: sections + AUTO (0.2.17) */
static int reb_or_komp(void) { return reb_page() || komp_page(); }
static int perf_fx_page(void);
static int home_808mix_page(void);          /* the PERFX page of V_FX (defined before key_event) */
static int oneshot_page(void);          /* HOME's ONESHOT page (defined before key_event) */
static int mixer_page(void);            /* HOME's MIXER page */
static int synth3_page(void);           /* Synth 3's SYNTH page (preset keys) */
/* the one-shots' knobs, runtime only (never saved, so they live in the pool,
 * not the project): LEVEL, ROOT (0 = follow the song's root, 1-12 = C..B),
 * REV and DLY sends; and the last white sound, which the black keys throw */
static uint8_t os_cfg[9] X0X_POOL;      /* level, root, rev, dly, last,
                                           REC LOOP: rec, bars-1, play, clear */
/* SOLO (draft, Jiannis 2026-12-23): double-press a black track key
 * 1-5 and only that track plays; one press of the same key and the exact
 * mutes from before the solo come back. Runtime only, pool, pat_mute
 * never written. solo_state: part+1, pattern. solo_saved: seq.mute
 * before the first press of the double (the single press still does
 * its normal mute/pick at once).
 * solo_tap_*: the last black channel press, for the double window. */
/* packed small: pool headroom is guarded (mutes are 15 bits) */
static uint16_t solo_tap_t X0X_POOL;        /* ms, low bits; tick clears it stale */
static uint16_t solo_saved X0X_POOL;
static uint16_t solo_cand X0X_POOL;         /* seq.mute before that press */
static uint8_t solo_state[3];               /* part+1, pattern, tap part+1 (plain .bss: pool guard) */
static uint8_t solo_cand_saved[4];          /* pat_mute bit, song bar bit, song pos, first press muted (audit fix) */
static void solo_clear(int restore);
static void solo_tick(void);
/* the PERFX page's knobs, runtime only like the one-shots': WET, TONE, DEPTH,
 * SPACE; and the latch state (double-tap a white key to latch its effect) */
static uint8_t pf_cfg[4] X0X_POOL;
static const char *const FX16_NAMES[16] = {"ECHO", "SPRING", "PHASER", "CHORUS",
    "LOW", "HIGH", "FLANGE", "BAND", "SHIMMER", "DRIVE", "CRUSH", "DUB",
    "TREMOLO", "PAN", "PITCH", "SUB"};
static void pf_cfg_push(void) { engine_perf_cfg(pf_cfg[0], pf_cfg[1], pf_cfg[2], pf_cfg[3]); }
static void perf_clear(void);           /* defined with perf_key, below */
static void os_cfg_push(void);          /* defined after cur_pat, below */
static int part_muted(int p);           /* defined with the mixer channels, below */

/* something the project keeps changed: SAVE (or the autosave) has work to do */
static uint8_t undo_user_edit;         /* a user edit is waiting for its undo commit:
                                        * runtime (AUTO) changes alone resync instead */
#define UNDO_OFF __builtin_offsetof(project_t, sound)
static uint8_t undo_shadow[sizeof(project_t) - UNDO_OFF] X0X_POOL;
static void mark_dirty(void)
{
    int i;
    ui.dirty = 1;
    undo_user_edit = 1;
    /* Section-edit capture skip (pattern.h PAT_WIN_DIRTY): every UI
     * write path funnels through here -- step/drum toggles, note
     * entry and REC writing, held-step knobs, p-locks/probability,
     * pref_set (knobs, GEN root/scale/len/rate/transpose/swing,
     * presets; MIDI CC in arrives as pref_set too, midicc.c),
     * generate/mutate/clear/copy/lock-restore/undo. Which pattern a
     * given call touched is not tracked, so mark every arrangement
     * pattern dirty: the next section change captures once, then the
     * window is clean again. Motion playback and PERFX/one-shot
     * knobs write only sound parameters (engine.c mot_apply), never
     * pattern steps, and do not come through here. Main loop only. */
    for (i = 0; i < NPAT; i++)
        if (proj.pat[i].komp & KOMP_ARRANGE) {
            pattern_window_mark_dirty(&proj.pat[i]);
            /* The dirty bit is runtime state, not a user edit: keep
             * the undo shadow in step, or the bit flip alone would
             * commit as a spurious undo step and drop the redo
             * history (undo-generate scenario). */
            undo_shadow[__builtin_offsetof(project_t, pat) +
                        (uint32_t)i * sizeof(pattern_t) +
                        __builtin_offsetof(pattern_t, rsv) - UNDO_OFF] =
                proj.pat[i].rsv[0];
        }
}

/* the encoders, read for the UI: a turn counts as being touched (the autosave waits for quiet) */
static int32_t enc(int role)
{
    int32_t v = plat_enc(role);
    if (v) {
        ui.act_t = ui.turn_t = plat_ms();
        if (ui.btn & (1u << B_ENV))
            ui.btn_used |= 1u << B_ENV;   /* held ENV + a knob: its default */
    }
    return v;
}

/* PERF (the performance screen and its test; see "performance" below) */
enum { PT_IDLE = -1, PT_DONE = 3 };
static struct {
    uint32_t t_ms, ticks, cyc, frames, prof[ENG_PROF_N], prof_ticks[2], st[3];
    uint16_t mhz10;                    /* the CPU clock x 10; 0 = not known (no cycle counter) */
    uint8_t load, peak, stalls_on, have;
    uint16_t stage[ENG_PROF_N];        /* each stage's share of the CPU, x 10 (%) */
    uint16_t cps;                      /* the render's cycles per sample (cycle counter only) */
    uint8_t stall[3];                  /* fetch / read / write stall cycles, % */
    int8_t test, phase;                /* test: PT_IDLE, a scenario 0..2, PT_DONE (when phase is 4);
                                        * phase: 0 stop, 1 settle, 2 measure, 3 put back, 4 done */
    uint32_t test_t0;
    uint16_t res_load[3], res_cps[3];  /* per scenario: the render's share x 10, cycles per sample */
    uint16_t res_synth1[3], res_synth2[3];
    uint8_t res_peak[3];
    uint8_t worst_on;                  /* WORST CASE extras applied (0.2.26) */
    pattern_t *pat;                    /* what the test changes, to put back */
    uint8_t ppat[NPARTS], song_on, ca, cb;
    uint32_t mute;
    float bpm;
} perf = {.test = PT_IDLE};

static pattern_t *pat_of(int part) { return &proj.pat[seq.ppat[part]]; }
static pattern_t *cur_pat(void) { return pat_of(ui.part); }    /* the pattern the part on screen plays */
/* ROOT FOLLOW (0.2.44): the one-shots follow the playing song's root
 * AND scale -- techno rebetiko Hijaz, TECHNO the generator's
 * minor/dorian/phrygian (Hijaz in the ethnic style), a manual pattern
 * read from its playing notes (pattern_follow_key). The ROOT knob
 * overrides the root only; the scale still follows, transposed with
 * it. Pushed on every key/throw and whenever the follow key changes
 * (ui_frame), so held loops and the REC LOOP adapt to a new AUTO
 * track or song bar at their next hit. */
static int os_follow_root = -1, os_follow_scale = -1;
static void os_cfg_push(void)
{
    const pattern_t *song = pat_of(PART_808);
    const bpart_t *lanes[NSEQ_BASS];
    int b, root_pc, scale;
    if (!(song->komp & (KOMP_TECHNO | KOMP_REBETIKO)) &&
        (pat_of(PART_SYNTH2)->komp & (KOMP_TECHNO | KOMP_REBETIKO)))
        song = pat_of(PART_SYNTH2);   /* the arrangement, wherever cued */
    for (b = 0; b < NSEQ_BASS; b++)
        lanes[b] = &pat_of(PART_303A + b)->bass[b];
    pattern_follow_key(song, lanes, &root_pc, &scale);
    os_follow_root = os_cfg[1] ? os_cfg[1] - 1 : root_pc;
    os_follow_scale = scale;
    engine_oneshot_cfg(os_cfg[0], 48 + os_follow_root, scale,
                       os_cfg[2], os_cfg[3]);
}
static void os_follow_tick(void)
{
    const pattern_t *song = pat_of(PART_808);
    const bpart_t *lanes[NSEQ_BASS];
    int b, root_pc, scale, root;
    if (!(song->komp & (KOMP_TECHNO | KOMP_REBETIKO)) &&
        (pat_of(PART_SYNTH2)->komp & (KOMP_TECHNO | KOMP_REBETIKO)))
        song = pat_of(PART_SYNTH2);
    for (b = 0; b < NSEQ_BASS; b++)
        lanes[b] = &pat_of(PART_303A + b)->bass[b];
    pattern_follow_key(song, lanes, &root_pc, &scale);
    root = os_cfg[1] ? os_cfg[1] - 1 : root_pc;
    if (root != os_follow_root || scale != os_follow_scale)
        os_cfg_push();
}

/* Old-project guard: a saved rebetiko pattern may carry Synth 2 PLUCK
 * preset 4 (E-Guitar/Prodigy, approved for breakbeat). Play that pattern
 * with factory Bouzouki without rewriting proj.sound, so switching back
 * to breakbeat restores preset 4 exactly.
 * The same leak in the kompania: pot 13 (its instrument) is Kithara 0 /
 * Baglamas 1 in this firmware -- no cast, knob or CC writes more -- but
 * a sound saved by the guitar drafts / 0.2.62 can carry 2, the E-Guitar
 * kompania, and then the accompaniment behind the bouzouki is the
 * Prodigy amp instead of the kithara (Jiannis 2026-12-19). Guard it the
 * same way: play Kithara, proj.sound untouched, leaving rebetiko
 * restores the saved sound exactly. */
static int reb_preset_guard;
static void reb_preset_guard_tick(void)
{
    int reb = (pat_of(PART_808)->komp & KOMP_REBETIKO) ||
              (pat_of(PART_SYNTH2)->komp & KOMP_REBETIKO);
    int bad_preset = reb && proj.sound.v[T_303][2][SYNTHVA_NPARAMS] == 2 &&
                     proj.sound.v[T_303][2][SYNTHVA_NPARAMS + 1] == 4;
    int bad = bad_preset || (reb && proj.sound.v[T_303][2][13] > 1);
    if (bad && !reb_preset_guard) {
        sound_t snd = proj.sound;
        int k;
        if (bad_preset) {
            snd.v[T_303][2][SYNTHVA_NPARAMS + 1] = 0;
            for (k = 0; k < SYNTHVA_NPARAMS; k++)
                snd.v[T_303][2][k] = (uint8_t)(k < PLUCK_NPARAMS ? pluck_preset_value(0, k) : 0);
        }
        if (snd.v[T_303][2][13] > 1)
            snd.v[T_303][2][13] = 0;    /* Kithara, never the E-Guitar kompania */
        engine_apply_sound(&snd);
        reb_preset_guard = 1;
    } else if (!bad && reb_preset_guard) {
        engine_apply_sound(&proj.sound);
        reb_preset_guard = 0;
    }
}

static int part_view(void) { return ui.view == V_PART || ui.view == V_SEQ || ui.view == V_GEN; }
static int steps_view(void) { return ui.view == V_PART || ui.view == V_SEQ; }   /* the keys are the part's steps */
static song_t *song(void) { return &proj.arr.song; }
static int is_303(void) { return ui.part >= PART_303A && ui.part <= PART_SYNTH3; }   /* a melodic lane */
static int is_drum(void) { return ui.part == PART_808; }
static int bidx(void) { return ui.part - PART_303A; }
static int kbd_on(void) { return is_303() && (ui.rec || ui.freeplay[bidx()]); }   /* the keys a keyboard */
static uint8_t kbd_held_note[NSEQ_BASS];
/* Preview notes the keys are sounding right now, one bit per melodic lane
 * (SYNTH 3 preset keys, REBETIKO seed notes, FREE PLAY / REC keyboard,
 * held-step preview). Their key-up is only routed back while the same
 * page/context is up: change page/view/part, toggle the keyboard, or open
 * a question (key events are swallowed under O_ASK) and the release never
 * lands, leaving the note stuck. So every preview start is tracked here
 * and preview_release_all() lets them all go on any such transition. */
static uint8_t preview_held;
static uint8_t preview_key[NSEQ_BASS]; /* the physical key (index + 1) sounding each
                                        * lane's preview: a release is matched by key,
                                        * not by note -- changing OCTAVE while a key
                                        * is held changed the note its release computed,
                                        * the match failed, and the preview stuck */
static void preview_on(int b) { preview_held = (uint8_t)(preview_held | (1u << b)); }
static void preview_off(int b) { preview_held = (uint8_t)(preview_held & ~(1u << b)); }
static void preview_release_all(void)
{
    int b;
    if (!preview_held)
        return;
    for (b = 0; b < NSEQ_BASS; b++)
        if (preview_held & (1u << b)) {
            engine_bass_off(b);
            kbd_held_note[b] = 0;
            preview_key[b] = 0;
        }
    preview_held = 0;
    ui.step_preview = 0;
    if (ui.held_step >= 0) {          /* its release will not be routed here */
        ui.held_step = -1;
        ui.step_edited = 0;
    }
}
static int held_note_of(const bpart_t *bp, int s);
static void sp_step(int s, int accent);       /* a step put on / off, to a screen reader */

/* ============================================================ text helpers === */
/* NOTE: put_s/put_i are unbounded: every caller must size its buffer for the
 * longest text it can write (see msg[40] and run_action's t[48]). Low priority
 * leftover: bounding these helpers themselves is a wider change, not done here. */
static char *put_s(char *b, const char *s)
{
    while (*s)
        *b++ = *s++;
    *b = 0;
    return b;
}
static char *put_i(char *b, int v)
{
    char t[12];
    int n = 0, neg = v < 0;
    uint32_t u = (uint32_t)(neg ? -v : v);
    do {
        t[n++] = (char)('0' + u % 10u);
        u /= 10u;
    } while (u);
    if (neg)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
    return b;
}
static const char *const NOTE_N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static char *put_note(char *b, int n)
{
    b = put_s(b, NOTE_N[(n % 12 + 12) % 12]);
    return put_i(b, n / 12 - 1);
}
static char *put_hex(char *b, uint32_t v, int digits)
{
    int i;
    for (i = digits - 1; i >= 0; i--)
        *b++ = "0123456789ABCDEF"[(v >> (4 * i)) & 15u];
    *b = 0;
    return b;
}

/* SONG CODE (0.2.57 draft): a JAM AUTO track is drawn from a 4-digit
 * code, CG-4821, so the same code makes the same track again -- on
 * this device (SEL + digits on JAM, then white 14 techno / white 15
 * rebetiko) or in the emulator (?seed=CG-T4821 / CG-R4821).
 * song_genre: 0 none, 1 techno, 2 rebetiko, 3 breakbeat (CG-B); digits
 * being typed; code_ready: 4 digits typed, white 14/15/16 loads it. */
static uint16_t song_code X0X_POOL;
static uint8_t song_genre X0X_POOL, code_in_n X0X_POOL, code_ready X0X_POOL;
static uint16_t code_in X0X_POOL;
static char code_txt[24] X0X_POOL;      /* footer: CG-4821 TECHNO */
/* DRAFT WORLDS: world_next -1 = random world+dromos on AUTO white 15;
 * 0..3 = forced world (JAM: hold SEL + hold white 1-4, canonical
 * dromos). A SEL+white 1-4 TAP still types the song-code digit, so
 * the code entry is untouched: the digit lands on release, a hold
 * of WORLD_HOLD ms makes the world track instead. */
static int8_t world_next X0X_POOL;      /* 0 = random (pool zero-init), else world+1 */
static int8_t world_cand X0X_POOL;      /* 0 = none, else white key+1 held with SEL */
static uint32_t world_cand_t X0X_POOL;
#define WORLD_HOLD 600u
static uint32_t song_seed(uint16_t code, int genre)
{
    uint32_t r = (uint32_t)code * 2654435761u ^ (genre == 1 ? 0x54454348u : genre == 3 ? 0x42524541u : 0x52454245u);
    r ^= r >> 13; r *= 0x5bd1e995u; r ^= r >> 15;
    return r ? r : 1u;
}
static uint16_t song_code_draw(void)
{
    return (uint16_t)((plat_ms() ^ (ui.frame << 7) ^
                       ((uint32_t)seq.ppat[PART_808] << 19)) % 10000u);
}
static char *put_code(char *b, uint16_t code)   /* CG-4821, always 4 digits */
{
    b = put_s(b, "CG-");
    *b++ = (char)('0' + code / 1000 % 10);
    *b++ = (char)('0' + code / 100 % 10);
    *b++ = (char)('0' + code / 10 % 10);
    *b++ = (char)('0' + code % 10);
    *b = 0;
    return b;
}
/* LOCK PART (0.2.57 draft): SEL + black 1-5 on JAM locks one part;
 * the next JAM generate (white 14/15/16, a song code, OCT+ on a techno
 * track) redraws everything else and puts the locked part back --
 * its lane and its sound -- then re-derives the intro from it, so
 * the sections keep it too. One part at a time; the same keys again
 * unlock. It stays locked across generates until unlocked. Rules,
 * so the lock never promises what a section would take back:
 * techno -> techno locks any of the five parts; rebetiko ->
 * rebetiko locks the 808 groove or the Synth 2 melody (the 303A /
 * Synth 1 / Synth 3 lanes there are derived from the melody every
 * section, so they cannot be held); a pitched lock keeps the
 * track's root, so the new parts are drawn in its key. A lock is
 * only taken on a generated track (white 14/15 first), and generating
 * the other genre drops it with a message. Runtime only, never
 * saved: lock_part 0 = none, else PART_* + 1 (the pool is
 * zero-initialised). The lane+sound copy is the only new buffer:
 * 144 + 208 bytes of pool, no .data+.bss (RAM headroom is 8 bytes
 * over the build's floor; the pool has the room). */
static uint8_t lock_part X0X_POOL;
static uint8_t lock_active X0X_POOL;   /* captured for the generate running now */
static uint8_t lock_applied X0X_POOL;  /* that generate put the part back (its message) */
static uint8_t lock_dropped X0X_POOL;  /* that generate dropped the lock (its message) */
static union { dpart_t drum; bpart_t bass; } lock_lane X0X_POOL;
static uint8_t lock_sound[208] X0X_POOL; /* 808: T_808 12 voices x 16 + its mixer voice;
                                            a melodic part: its 16 pots + its mixer voice */
static uint32_t lock_seed X0X_POOL;    /* rebetiko 808: the melody seed the groove derives from */
static uint32_t lock_tech_seed X0X_POOL; /* two-deck 808 lock: the techno deck's seed */
static uint8_t lock_tech_root X0X_POOL;  /* ... its tonic + 303 role (root | role<<4), 255 = none */
static uint8_t lock_loop X0X_POOL;     /* ... and the drum lane's loop-length code */
static uint8_t lock_swing X0X_POOL;
static char lock_txt[16] X0X_POOL;     /* footer: LOCK 303A */
static uint16_t pf_latched, pf_suppress;   /* latched effects; unlatched-but-still-held keys */
static uint32_t pf_last_down_t, pf_last_up_t;
static int8_t pf_last_key;

static void say_as(const char *a, const char *b, uint32_t flags)
{
    char *q = put_s(ui.msg, a);
    if (b)
        put_s(q, b);
    ui.msg_until = plat_ms() + 1300u;
    ann_say(a, b, flags);                         /* and to a screen reader (announce.c) */
}
static void say(const char *a, const char *b) { say_as(a, b, ANN_NOW); }
/* generation banner (user, 2026-12-17): the STYLE (TECHNO ACID/DUB...,
 * world + dromos), not the song code -- the code sits in the footer
 * anyway -- and it stays up long enough to read */
static char gen_banner[40] X0X_POOL;
static void say_long(const char *a)
{
    say(a, 0);
    ui.msg_until = plat_ms() + 2600u;
}
/* something did not happen: a screen reader says it whole (what follows does not cut it off) */
static void warn(const char *a, const char *b) { say_as(a, b, ANN_NOW | ANN_KEEP); }

/* =============================================================== param refs === */
enum { R_NONE, R_ENG, R_SWING, R_DLEN, R_DRATE, R_BLEN, R_BRATE, R_BDIR, R_BTRANS, R_GEN,
       R_TEMPO, R_ACCENT, R_CLKOUT, R_NOTEOUT, R_PALETTE, R_KEYLED, R_KEYSOUND, R_AUTOSAVE, R_ACT, R_SBAR, R_SPAT,
       R_SLEN, R_STALLS, R_HDR, R_TAPE, R_MIDICH, R_OUTLOUD, R_SREP, R_BATT, R_USBFULL, R_FREEPLAY, R_CORES, R_CCOUT,
       R_MIXCH, R_ONESHOT, R_PERFX };   /* R_TAPE: FX's one-knob TAPE (DIGI .. worn tape) */          /* R_HDR: a list's section header (a = its group), never selected */
typedef struct { uint8_t kind, a, b, c; } pref_t;
#define PR(k, a, b, c) ((pref_t){(k), (a), (b), (c)})
#define NONE PR(R_NONE, 0, 0, 0)
/* MIDI CC (midicc.c) */
static uint8_t cc_hand X0X_POOL;       /* a knob or a list row is turning: what it changes goes out (CC OUT) */
static void cc_out_pref(pref_t r);
static void cc_in_drain(void);
static void cc_snapshot(void);
static void cc_snap_tick(void);
static void build_pages(void);

static const char *const RATE_N[] = {"1/16", "1/16T", "1/32", "1/8T"};
static const char *const DIR_N[] = {"FWD", "REV", "PING", "RND"};
static const char *const ONOFF_N[] = {"OFF", "ON"};
static const char *const ROOT_N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const THEME_N[] = {"GREEN", "AMBER", "CYAN", "RED", "MONO"};
enum { G_DENS, G_ACC, G_SLIDE, G_OCTS, G_ROOT, G_SCALE, G_BASE, G_MUT, NGEN };
static const x0x_param_t GEN_P[NGEN] = {
    {"DENS", 100, 70, 0}, {"ACCENT", 100, 40, 0}, {"SLIDE", 100, 25, 0}, {"OCTS", 2, 1, 0},
    {"ROOT", 11, 9, ROOT_N}, {"SCALE", TB3PO_NSCALES - 1, 0, TB3PO_SCALE_NAMES}, {"OCTAVE", 4, 1, 0},
    {"MUTATE", 16, 0, 0},
};
enum { SQ_SWING, SQ_DLEN, SQ_DRATE, SQ_BLEN, SQ_BRATE, SQ_BDIR, SQ_BTRANS, SQ_TEMPO, SQ_ACCENT, SQ_CLK, SQ_NOTES,
       SQ_THEME, SQ_KEYLED, SQ_KEYSOUND, SQ_AUTOSAVE, NSQ };
static const char *const KEYSOUND_N[] = {"STOPPED", "ALWAYS"};
static const char *const LIGHTS_N[] = {"OFF", "ON", "KEYS"};   /* ON: the keys, and the unlit buttons glow */
static const x0x_param_t SEQ_P[NSQ] = {
    {"SWING", 100, 0, 0}, {"LENGTH", NSTEPS - 1, 15, 0}, {"RATE", 3, 0, RATE_N}, {"LENGTH", NSTEPS - 1, 15, 0},
    {"RATE", 3, 0, RATE_N}, {"DIR", 3, 0, DIR_N}, {"TRANSP", 48, 24, 0}, {"TEMPO", 255, 105, 0},
    {"ACCENT", 127, 88, 0},
    {"CLOCK OUT USB", 1, 1, ONOFF_N},   /* 0.2.55: USB only; the TRS socket is MIDI in only */
    {"NOTES OUT", 1, 0, ONOFF_N}, {"THEME", 4, 2, THEME_N},
    {"LIGHTS", 2, 1, LIGHTS_N}, {"KEY SOUND", 1, 0, KEYSOUND_N},
    {"AUTOSAVE", 1, 1, ONOFF_N},
};
static const x0x_param_t ACT_P[] = {
    {"", 0, 0, 0}, {"SAVE PROJECT", 0, 0, 0}, {"CLEAR THIS PART", 0, 0, 0}, {"CLEAR PATTERN", 0, 0, 0},
    {"COPY PATTERN", 0, 0, 0}, {"FACTORY RESET", 0, 0, 0}, {"ABOUT CAMEL GROOVE", 0, 0, 0}, {"INSERT BAR", 0, 0, 0},
    {"DELETE BAR", 0, 0, 0}, {"CLEAR SONG", 0, 0, 0}, {"PERFORMANCE", 0, 0, 0}, {"RUN PERF TEST", 0, 0, 0},
    {"REBETIKO SONG", 0, 0, 0}, {"TECHNO", 0, 0, 0}, {"BREAKBEAT", 0, 0, 0}, {"SONG BARS", 0, 0, 0},
};
static const x0x_param_t STALLS_P = {"STALLS", 1, 0, ONOFF_N};
static const x0x_param_t MIDICH_P[NPARTS] = {   /* 0 = OFF (no notes in or out), 1-16 */
    {"808 MIDI CH", 16, 10, 0}, {"303A MIDI CH", 16, 1, 0}, {"SYNTH 1 MIDI CH", 16, 2, 0},
    {"SYNTH 2 MIDI CH", 16, 3, 0}, {"SYNTH 3 MIDI CH", 16, 4, 0}};
static const char *const OUT_N[] = {"NORMAL", "LOUD"};
static const x0x_param_t OUT_P = {"OUTPUT", 1, 0, OUT_N};
static const char *const USBA_N[] = {"FOLLOWS KNOB", "FULL"};
static const x0x_param_t USBA_P = {"USB AUDIO", 1, 0, USBA_N};
static const char *const CORES_N[] = {"ON", "OFF"};
static const x0x_param_t CORES_P = {"2ND CORE", 1, 0, CORES_N};   /* proj.set.one_core: at the next power-on */
static const char *const CCOUT_N[] = {"OFF", "KNOBS", "ALL"};
static const x0x_param_t CCOUT_P = {"CC OUT", 2, 0, CCOUT_N};       /* proj.set.cc_out: CC_OUT_* */
static const x0x_param_t MIXCH_P = {"MIX MIDI CH", 16, 1, 0};       /* 0 = OFF, 1-16 */
static const x0x_param_t FREEPLAY_P = {"FREE PLAY", 1, 0, ONOFF_N};
static const char *const OS_ROOT_N[] = {"FOLLOW", "C", "C#", "D", "D#", "E", "F",
                                        "F#", "G", "G#", "A", "A#", "B"};
static const char *const OS_REC_N[] = {"OFF", "ARM"};
static const char *const OS_BARS_N[] = {"1 BAR", "2 BARS", "3 BARS", "4 BARS"};
static const char *const OS_CLEAR_N[] = {"OFF", "CLEAR"};
/* 0-3 the 1-SHOT page, 4-7 the 1-SHOT REC page (the REC LOOP, 0.2.21):
 * REC arms (recording starts at the next barline, REC again overdubs),
 * BARS the loop length, PLAY the loop on/muted, CLEAR wipes it */
static const x0x_param_t OS_P[8] = {{"LEVEL", 127, 100, 0}, {"ROOT", 12, 0, OS_ROOT_N},
                                    {"REV", 127, 24, 0}, {"DLY", 127, 18, 0},
                                    {"REC", 1, 0, OS_REC_N}, {"BARS", 3, 1, OS_BARS_N},
                                    {"PLAY", 1, 1, ONOFF_N}, {"CLEAR", 1, 0, OS_CLEAR_N}};
static const x0x_param_t PF_P[4] = {{"WET", 127, 127, 0}, {"TONE", 127, 64, 0},
                                    {"DEPTH", 127, 100, 0}, {"SPACE", 127, 100, 0}};
static const x0x_param_t SREP_P = {"REPEAT", 7, 0, 0};    /* the bar plays 1-8 times */
static const char *const BATT_N[] = {"EMPTY", "1/3", "2/3", "FULL", "USB POWER", "..."};
static const x0x_param_t BATT_P = {"BATTERY", 5, 0, BATT_N};   /* read only (plat_battery) */
static const x0x_param_t SONG_P[] = {
    {"808", NPAT - 1, 0, 0}, {"303A", NPAT - 1, 0, 0}, {"SYNTH 1", NPAT - 1, 0, 0},
    {"SYNTH 2", NPAT - 1, 0, 0}, {"SYNTH 3", NPAT - 1, 0, 0},
    {"LENGTH", NSONG, 0, 0},
};

/* the song's bar k exists from here on: a new bar repeats the one before (the first: what plays) */
static void song_fill(int k)
{
    song_t *sg = song();
    while (sg->len <= k && sg->len < NSONG) {
        song_bar_t *b = &sg->bar[sg->len];
        int p;
        if (sg->len)
            *b = sg->bar[sg->len - 1];
        else {
            for (p = 0; p < NPARTS; p++)
                b->pat[p] = seq.ppat[p];
            b->mute = 0;
        }
        sg->len++;
    }
}

static const x0x_param_t *pref_desc(pref_t r)
{
    switch (r.kind) {
    case R_ENG: return engine_param(r.a, r.b, r.c);
    case R_GEN: return &GEN_P[r.c % NGEN];
    case R_SWING: return &SEQ_P[SQ_SWING];
    case R_DLEN: return &SEQ_P[SQ_DLEN];
    case R_DRATE: return &SEQ_P[SQ_DRATE];
    case R_BLEN: return &SEQ_P[SQ_BLEN];
    case R_BRATE: return &SEQ_P[SQ_BRATE];
    case R_BDIR: return &SEQ_P[SQ_BDIR];
    case R_BTRANS: return &SEQ_P[SQ_BTRANS];
    case R_TEMPO: return &SEQ_P[SQ_TEMPO];
    case R_ACCENT: return &SEQ_P[SQ_ACCENT];
    case R_CLKOUT: return &SEQ_P[SQ_CLK];
    case R_NOTEOUT: return &SEQ_P[SQ_NOTES];
    case R_PALETTE: return &SEQ_P[SQ_THEME];
    case R_KEYLED: return &SEQ_P[SQ_KEYLED];
    case R_KEYSOUND: return &SEQ_P[SQ_KEYSOUND];
    case R_AUTOSAVE: return &SEQ_P[SQ_AUTOSAVE];
    case R_ACT: return &ACT_P[r.a < sizeof ACT_P / sizeof ACT_P[0] ? r.a : 0];
    case R_SBAR: {
        static x0x_param_t d = {"BAR", 0, 0, 0};
        d.max = (uint8_t)(song()->len < NSONG ? song()->len : NSONG - 1);
        return &d;
    }
    case R_SPAT: return &SONG_P[r.a % NPARTS];
    case R_MIDICH: return &MIDICH_P[r.a % NPARTS];
    case R_OUTLOUD: return &OUT_P;
    case R_USBFULL: return &USBA_P;
    case R_CORES: return &CORES_P;
    case R_CCOUT: return &CCOUT_P;
    case R_MIXCH: return &MIXCH_P;
    case R_FREEPLAY: return &FREEPLAY_P;
    case R_ONESHOT: return &OS_P[r.a & 7];
    case R_PERFX: return &PF_P[r.a & 3];
    case R_SREP: return &SREP_P;
    case R_BATT: return &BATT_P;
    case R_SLEN: return &SONG_P[NPARTS];
    case R_STALLS: return &STALLS_P;
    case R_TAPE: {
        static const x0x_param_t d = {"TAPE", 127, 72, 0};
        return &d;
    }
    default: return 0;
    }
}

static int pref_get(pref_t r)
{
    pattern_t *p = cur_pat();
    switch (r.kind) {
    case R_ENG: return proj.sound.v[r.a][r.b][r.c];
    case R_SWING: return pat_of(PART_808)->swing;
    case R_DLEN: return pat_of(r.a)->drum[r.a].len - 1;
    case R_DRATE: return pat_of(r.a)->drum[r.a].rate;
    case R_BLEN: return pat_of(NKIT + r.a)->bass[r.a].len - 1;
    case R_BRATE: return pat_of(NKIT + r.a)->bass[r.a].rate;
    case R_BDIR: return pat_of(NKIT + r.a)->bass[r.a].dir;
    case R_BTRANS: return pat_of(NKIT + r.a)->bass[r.a].transpose;
    case R_GEN: {
        const tb3po_cfg_t *g;
        if (r.a >= NSEQ_BASS)
            return 0;
        g = &p->bass[r.a].gen;
        switch (r.c) {
        case G_DENS: return g->density;
        case G_ACC: return g->accent;
        case G_SLIDE: return g->slide;
        case G_OCTS: return g->oct_range - 1;
        case G_ROOT: return g->root;
        case G_SCALE: return g->scale;
        case G_BASE: return g->base_oct;
        default: return g->mutate_bars;
        }
    }
    case R_TEMPO: return (int)(seq.bpm + 0.5f) - 20;
    case R_ACCENT: return seq.accent_q7;
    case R_CLKOUT: return seq.send_clock;
    case R_NOTEOUT: return seq.send_notes;
    case R_PALETTE: return proj.set.palette;
    case R_KEYLED: return proj.set.keyled;
    case R_KEYSOUND: return proj.set.keysound;
    case R_AUTOSAVE: return !proj.set.autosave_off;
    case R_SBAR: return ui.song_sel;
    case R_SPAT: {
        const song_t *sg = song();
        int k = ui.song_sel < sg->len ? ui.song_sel : sg->len - 1;
        return k >= 0 ? sg->bar[k].pat[r.a] : seq.ppat[r.a];
    }
    case R_MIDICH: return seq.ch[r.a % NPARTS] == SEQ_CH_OFF ? 0 : seq.ch[r.a % NPARTS] + 1;
    case R_OUTLOUD: return proj.set.out_loud;
    case R_USBFULL: return proj.set.usb_full;
    case R_CORES: return proj.set.one_core;
    case R_CCOUT: return proj.set.cc_out <= CC_OUT_ALL ? proj.set.cc_out : CC_OUT_OFF;
    case R_MIXCH: return !proj.set.mix_ch ? 1 : proj.set.mix_ch > 16 ? 0 : proj.set.mix_ch;
    case R_FREEPLAY: return ui.freeplay[r.a];
    case R_ONESHOT:
        if (r.a == 4) {               /* REC shows the engine's truth */
            int st = engine_oneshot_loop_state();
            return st == OSL_ARMED || st == OSL_RECORDING;
        }
        if (r.a == 7)
            return 0;                 /* CLEAR is a momentary knob */
        return os_cfg[(r.a & 7) < 4 ? (r.a & 7) : (r.a & 7) + 1];
    case R_PERFX: return pf_cfg[r.a & 3];
    case R_SREP: return ui.song_sel < song()->len ? song()->bar[ui.song_sel].mute >> 5 : 0;
    case R_BATT: return plat_battery() < 0 ? 5 : plat_battery();
    case R_SLEN: return song()->len;
    case R_STALLS: return perf.stalls_on;
    case R_TAPE: return proj.sound.v[T_FX][1][0];       /* (fxbus's FX_DL_TAPE, which plays nothing) */
    default: return 0;
    }
}

static void pref_set(pref_t r, int v)
{
    pattern_t *p = cur_pat();
    undo_user_edit = 1;
    const x0x_param_t *d = pref_desc(r);
    int vmax;
    if (!d || r.kind == R_ACT)
        return;
    vmax = d->max;
    if (r.kind == R_ENG && r.a == T_303 && r.b == 2 &&
        r.c == SYNTHVA_NPARAMS + 1) {
        /* Synth 2 preset: clamp by the engine in the saved mirror,
         * not engine_param's descriptor -- that reads camel2_engine,
         * which the audio ISR updates asynchronously, so an AUTO
         * press right after rebetiko (PLUCK engine, max 3) clamped
         * every VA preset above 3 down to 3 (Rave PWM) even though
         * the engine had just been set to VA in the same apply.
         * The first instrument stuck, whatever the cast drew. */
        int eng = proj.sound.v[T_303][2][SYNTHVA_NPARAMS];
        vmax = eng == 2 ? 4 :  /* PLUCK_INSTRUMENTS-1, E-Guitar */ eng == 1 ? 7 : SYNTHVA_PRESETS - 1;
    }
    v = v < 0 ? 0 : v > vmax ? vmax : v;
    if (r.kind != R_ONESHOT && r.kind != R_PERFX)   /* runtime only: nothing to save */
        mark_dirty();
    switch (r.kind) {
    case R_ENG:
        if (r.a == T_S3 && r.c == S3_PRESET && v != proj.sound.v[T_S3][0][S3_PRESET]) {
            /* Synth 3: the knobs are remembered per preset (slots in
             * T_S3's unused voices, engine.c sound defaults) */
            int old = proj.sound.v[T_S3][0][S3_PRESET], k;
            if (old >= SYNTH3_PRESETS) old = 0;
            for (k = 0; k < 4; k++)
                proj.sound.v[T_S3][1 + old / 4][(old % 4) * 4 + k] =
                    proj.sound.v[T_S3][0][S3_CUTOFF + k];
            proj.sound.v[r.a][r.b][r.c] = (uint8_t)v;
            engine_set(r.a, r.b, r.c, v);
            for (k = 0; k < 4; k++) {
                int kv = proj.sound.v[T_S3][1 + v / 4][(v % 4) * 4 + k];
                proj.sound.v[T_S3][0][S3_CUTOFF + k] = (uint8_t)kv;
                engine_set(T_S3, 0, S3_CUTOFF + k, kv);
            }
            break;
        }
        proj.sound.v[r.a][r.b][r.c] = (uint8_t)v;
        engine_set(r.a, r.b, r.c, v);
        if (r.a == T_S3 && r.c >= S3_CUTOFF && r.c <= S3_MOD) {
            int pr = proj.sound.v[T_S3][0][S3_PRESET];
            if (pr < SYNTH3_PRESETS)
                proj.sound.v[T_S3][1 + pr / 4][(pr % 4) * 4 + (r.c - S3_CUTOFF)] = (uint8_t)v;
        }
        if (r.a == T_303 && r.b == 1 && r.c == SYNTHFM_NPARAMS) {
            int k;
            /* Keep the saved parameter mirror and the visible knobs in sync
             * with the selected Synth 1 bass patch. */
            for (k = 0; k < SYNTHFM_NPARAMS; k++) {
                int pv = synthfm_bass_preset_value(v, k);
                proj.sound.v[T_303][1][k] = (uint8_t)pv;
                engine_set(T_303, 1, k, pv);
            }
        }
        if (r.a == T_303 && r.b == 2 &&
            (r.c == SYNTHVA_NPARAMS || r.c == SYNTHVA_NPARAMS + 1)) {
            /* Synth 2 preset/engine: the engine just loaded a preset's
             * pots (VA, FM or plucked strings), so the saved mirror and
             * the visible knobs must follow them -- for every engine, not
             * only the pluck. A stale mirror was shown on screen and a
             * later save/load restored it over the preset. */
            int k, eng = proj.sound.v[T_303][2][SYNTHVA_NPARAMS];
            int preset = proj.sound.v[T_303][2][SYNTHVA_NPARAMS + 1];
            if (eng > 2) eng = 2;
            if (eng == 2 && preset >= 5) preset = 0;   /* PLUCK_INSTRUMENTS, E-Guitar=4 included */
            { int pmax = eng == 2 ? 4 : eng == 1 ? 7 : SYNTHVA_PRESETS - 1;
              if (preset > pmax) preset = pmax; }
            proj.sound.v[T_303][2][SYNTHVA_NPARAMS + 1] = (uint8_t)preset;
            for (k = 0; k < SYNTHVA_NPARAMS; k++) {
                int pv = eng == 2 ? (k < PLUCK_NPARAMS ? pluck_preset_value(preset, k) : 0)
                         : eng == 1 ? (k < SYNTHFM_NPARAMS ? synthfm_preset_value(preset, k) : 0)
                         : synthva_preset_value(preset, k);
                proj.sound.v[T_303][2][k] = (uint8_t)pv;
                engine_set(T_303, 2, k, pv);
            }
        }
        if (r.a == T_303 && r.b == 2 && r.c == SYNTHVA_NPARAMS)
            build_pages();                    /* Synth 2 VA/FM parameter pages change with the engine */
        if (r.a == T_MST && r.c == MST_COMP1)          /* the macros: the details they set, for the list */
            master_comp1_pots(v, &proj.sound.v[T_MST][0][MST_THRESH], &proj.sound.v[T_MST][0][MST_RATIO],
                              &proj.sound.v[T_MST][0][MST_MAKEUP]);
        else if (r.a == T_MST && r.c == MST_DJF)
            master_djf_pots(v, &proj.sound.v[T_MST][0][MST_MODE], &proj.sound.v[T_MST][0][MST_CUTOFF]);
        break;
    case R_SWING: pat_of(PART_808)->swing = (uint8_t)v; break;
    case R_DLEN: pat_of(r.a)->drum[r.a].len = (uint8_t)(v + 1); break;
    case R_DRATE: pat_of(r.a)->drum[r.a].rate = (uint8_t)v; break;
    case R_BLEN: pat_of(NKIT + r.a)->bass[r.a].len = (uint8_t)(v + 1); break;
    case R_BRATE: pat_of(NKIT + r.a)->bass[r.a].rate = (uint8_t)v; break;
    case R_BDIR: pat_of(NKIT + r.a)->bass[r.a].dir = (uint8_t)v; break;
    case R_BTRANS: pat_of(NKIT + r.a)->bass[r.a].transpose = (uint8_t)v; break;
    case R_GEN: {
        tb3po_cfg_t *g;
        if (r.a >= NSEQ_BASS)
            break;
        g = &p->bass[r.a].gen;
        switch (r.c) {
        case G_DENS: g->density = (uint8_t)v; break;
        case G_ACC: g->accent = (uint8_t)v; break;
        case G_SLIDE: g->slide = (uint8_t)v; break;
        case G_OCTS: g->oct_range = (uint8_t)(v + 1); break;
        case G_ROOT: g->root = (uint8_t)v; break;
        case G_SCALE: g->scale = (uint8_t)v; break;
        case G_BASE: g->base_oct = (uint8_t)v; break;
        default: g->mutate_bars = (uint8_t)v; break;
        }
        if (r.c != G_MUT)                            /* the line stays: the settings are the next NEW / MUTATE's */
            ui.gen_stale[r.a] = 1;
        break;
    }
    case R_TEMPO: seq.bpm = (float)(v + 20); break;
    case R_ACCENT: seq.accent_q7 = (uint8_t)v; break;
    case R_CLKOUT: seq.send_clock = (uint8_t)v; break;
    case R_NOTEOUT: seq.send_notes = (uint8_t)v; break;
    case R_PALETTE: proj.set.palette = (uint8_t)v; palette_set((uint32_t)v); break;
    case R_KEYLED: proj.set.keyled = (uint8_t)v; break;
    case R_KEYSOUND: proj.set.keysound = (uint8_t)v; break;
    case R_AUTOSAVE: proj.set.autosave_off = (uint8_t)!v; ui.last_autosave = (uint8_t)!v; break;
    case R_SBAR: ui.song_sel = (uint8_t)v; break;
    case R_SPAT:
        if (ui.song_sel < NSONG) {           /* a stale selection must not write past the song */
            song_fill(ui.song_sel);
            song()->bar[ui.song_sel].pat[r.a] = (uint8_t)v;
        }
        break;
    case R_MIDICH: seq.ch[r.a % NPARTS] = (uint8_t)(v ? v - 1 : (int)SEQ_CH_OFF); break;
    case R_OUTLOUD: proj.set.out_loud = (uint8_t)v; engine_out_loud(v); break;
    case R_USBFULL: proj.set.usb_full = (uint8_t)v; engine_usb_full(v); break;
    case R_CORES:
        proj.set.one_core = (uint8_t)v;
        say("AT THE NEXT POWER-ON", 0);
        break;
    case R_CCOUT: proj.set.cc_out = (uint8_t)v; project_apply_cc(); break;
    case R_MIXCH: proj.set.mix_ch = (uint8_t)(v ? v : 17); project_apply_cc(); break;
    case R_ONESHOT:
        if (r.a < 4) {
            os_cfg[r.a] = (uint8_t)v;
            os_cfg_push();
        } else if (r.a == 4) {        /* REC: arm / cancel */
            os_cfg[5] = (uint8_t)v;
            engine_oneshot_loop(v ? 1 : 2, 0);
            say(v ? (seq.playing ? "REC LOOP ARMED" : "REC LOOP ARMED, PRESS PLAY")
                  : "REC LOOP OFF", 0);
        } else if (r.a == 5) {        /* BARS */
            os_cfg[6] = (uint8_t)v;
            engine_oneshot_loop(3, v + 1);
            say("LOOP ", OS_BARS_N[v]);
        } else if (r.a == 6) {        /* PLAY: the loop on / muted */
            os_cfg[7] = (uint8_t)v;
            engine_oneshot_loop(4, v);
            say(v ? "LOOP PLAY" : "LOOP MUTE", 0);
        } else if (v) {               /* CLEAR */
            engine_oneshot_loop(0, 0);
            say("LOOP CLEARED", 0);
        }
        break;
    case R_PERFX:
        pf_cfg[r.a & 3] = (uint8_t)v;
        pf_cfg_push();
        break;
    case R_FREEPLAY:
        ui.freeplay[r.a] = (uint8_t)v;
        if (!v && kbd_held_note[r.a]) {                /* a key still down: let it go */
            engine_bass_off(r.a);
            preview_off(r.a);
            kbd_held_note[r.a] = 0;
        }
        break;
    case R_SREP:
        if (ui.song_sel < NSONG) {
            song_bar_t *b;
            song_fill(ui.song_sel);
            b = &song()->bar[ui.song_sel];
            b->mute = (uint8_t)((b->mute & 0x1Fu) | v << 5);
        }
        break;
    case R_TAPE: {                                    /* 0..15 the clean digital delay; above, tape, wearing */
        uint8_t ty = (uint8_t)(v >= 16), we = (uint8_t)(ty ? (v - 16) * 127 / 111 : proj.sound.v[T_FX][0][FX_DL_WEAR]);
        proj.sound.v[T_FX][1][0] = (uint8_t)v;
        proj.sound.v[T_FX][0][FX_DL_TYPE] = ty;
        proj.sound.v[T_FX][0][FX_DL_WEAR] = we;
        engine_set(T_FX, 0, FX_DL_TYPE, ty);
        engine_set(T_FX, 0, FX_DL_WEAR, we);
        break;
    }
    case R_STALLS:
        perf.stalls_on = (uint8_t)v;
        plat_stalls_enable(v);
        perf.have = 0;                                /* the next window starts the counts again */
        break;
    case R_SLEN:
        if (v > song()->len)
            song_fill(v - 1);
        else
            song()->len = (uint16_t)v;
        if (ui.song_sel > song()->len)
            ui.song_sel = (uint8_t)(song()->len < NSONG ? song()->len : NSONG - 1);
        break;
    default: break;
    }
    cc_out_pref(r);
}

/* a name in capitals (the engines' own are mixed case): two at a time */
static const char *caps_of(const char *n)
{
    static char t[2][24];
    static int w;
    char *q = t[w ^= 1];
    int i;
    if (!n) return "?";
    for (i = 0; n[i] && i < 23; i++)
        q[i] = n[i] >= 'a' && n[i] <= 'z' ? (char)(n[i] - 32) : n[i];
    q[i] = 0;
    return q;
}

/* the value belongs to the pattern (it changes when the pattern does), not to the sound */
static int in_pattern(pref_t r)
{
    switch (r.kind) {
    case R_SWING: case R_DLEN: case R_DRATE: case R_BLEN: case R_BRATE: case R_BDIR: case R_BTRANS: case R_GEN:
        return 1;
    default:
        return 0;
    }
}

/* a knob's label: mixer refs name their part */
static const char *pref_name(pref_t r)
{
    static const char *const MIXN[NPARTS][MX_NPARAMS] = {{"808", "808 RV", "808 DL", "808 PAN", "808 FILT"},
                                                         {"303 A", "A REV", "A DLY", "A PAN", "A FILT"},
                                                         {"BASS SYNTH 1", "S1 REV", "S1 DLY", "S1 PAN", "S1 FILT"},
                                                         {"VA SYNTH 2", "S2 REV", "S2 DLY", "S2 PAN", "S2 FILT"},
                                                         {"SYNTH 3", "S3 REV", "S3 DLY", "S3 PAN", "S3 FILT"}};
    static const char *const PATN[6][2] = {{"808 LEN", "808 LEN"}, {"808 RATE", "808 RATE"}, {"A LEN", "B LEN"},
                                           {"A RATE", "B RATE"}, {"A DIR", "B DIR"}, {"A TRANSP", "B TRANSP"}};
    static const char *const CHN[MX_NPARAMS] = {"LEVEL", "REV", "DLY", "PAN", "FILTER"};
    const x0x_param_t *d = pref_desc(r);
    static const char *const SEQN[6] = {"LENGTH", "RATE", "LENGTH", "RATE", "DIRECTION", "TRANSP"};
    if (r.kind >= R_DLEN && r.kind <= R_BTRANS)       /* SEQ: the part's own; a list elsewhere: whose */
        return ui.view == V_SEQ ? SEQN[r.kind - R_DLEN] : PATN[r.kind - R_DLEN][r.a & 1];
    if (r.kind == R_ENG && r.a == T_MIX && (ui.view == V_MIX || ui.view == V_HOME) && r.c < MX_NPARAMS)
        return CHN[r.c];                               /* MIX / HOME MIXER: the picked part's */
    if (r.kind == R_ENG && (r.a == T_808) && r.b == NDRUM && r.c == 1)
        return "ACCENT";                               /* the kits' depth of accents */
    if (r.kind == R_ENG && r.a == T_MIX && r.b < NPARTS && r.c < MX_NPARAMS)
        return MIXN[r.b][r.c];
    if (r.kind == R_ENG && r.a == T_FX) {               /* the page says which effect: the knob, what */
        switch (r.b * NPARAMS_MAX + r.c) {               /* (fxbus.h's parameter: engine.h) */
        case FX_RV_DECAY: return "DECAY";
        case FX_RV_TONE: case FX_DL_TONE: return "TONE";
        case FX_DL_TIME: return "TIME";
        case FX_DL_FDBK: return "FEEDBACK";
        case FX_RV_HPF: return "REV LOW CUT";
        case FX_DL_HPF: return "DLY LOW CUT";
        case FX_RV_LEVEL: return "REV RETURN";
        case FX_DL_LEVEL: return "DLY RETURN";
        case FX_DL_WIDTH: return "PING WIDTH";
        case FX_COMP: return "GLUE";
        default: break;
        }
    }
    if (r.kind == R_ENG && (r.a == T_808) && r.b < NDRUM && ui.view == V_MIX && ui.overlay == O_LIST) {
        static char t[24];                             /* MIX's list: the 808 track and its parameter */
        put_s(put_s(put_s(put_s(t, "808 "), engine_voice_name(r.a, r.b)), " "), d ? d->name : "");
        return t;
    }
    return d ? d->name : "";
}

/* a pan: a part's (MIX) or a drum voice's ("Pan", its last pot): drawn L / C / R, its arc from the middle */
static int is_pan(pref_t r)
{
    const x0x_param_t *d;
    if (r.kind != R_ENG)
        return 0;
    if (r.a == T_MIX)
        return r.c == MX_PAN;
    d = pref_desc(r);
    return (r.a == T_808) && d && d->name[0] == 'P' && d->name[1] == 'a' && d->name[2] == 'n' &&
           !d->name[3];
}

/* the value, as a number and a unit ("-6" "dB"); a switch gives its name and no unit */
static void pref_value_of(pref_t r, int v, char *num, char *unit)
{
    const x0x_param_t *d = pref_desc(r);
    *num = *unit = 0;
    if (!d || r.kind == R_ACT)
        return;
    if (d->names) {                                      /* (a value past the list, from a damaged or newer
                                                          * save, shows as the list's last) */
        put_s(num, d->names[v < 0 ? 0 : v > d->max ? d->max : v]);
        return;
    }
    if (r.kind == R_TAPE) {
        if (v < 16)
            put_s(num, "DIGI");
        else {
            put_i(num, (v - 16) * 100 / 111);
            put_s(unit, "%");
        }
        return;
    }
    if (is_pan(r)) {                                     /* L64 .. C .. R63 */
        if (v == 64)
            put_s(num, "C");
        else
            put_i(put_s(num, v < 64 ? "L" : "R"), v < 64 ? 64 - v : v - 64);
        return;
    }
    switch (r.kind) {
    case R_ENG:
        if (r.a == T_MST) {                              /* the master formats itself: "-12dB" */
            char t[16], *q = t;
            engine_master_format(r.c, t);
            while (*q && (*q == '-' || *q == '.' || (*q >= '0' && *q <= '9')))
                q++;
            put_s(unit, q);
            *q = 0;
            put_s(num, t);
            return;
        }
        if (r.a == T_MIX && r.c == MX_FILTER) {          /* the DJ filter, as the master's: OFF, LP 40%, HP 20% */
            int a = v < 60 ? (60 - v) * 100 / 60 : v > 68 ? (v - 68) * 100 / 59 : 0;
            if (!a)
                put_s(num, "OFF");
            else {
                put_i(put_s(num, v < 60 ? "LP " : "HP "), a);
                put_s(unit, "%");
            }
            return;
        }
        if (r.a == T_MIX) {
            if (r.c == 0) {                              /* level: 100 = 0 dB, square law */
                if (!v)
                    put_s(num, "OFF");
                else {
                    float db = 12.0412f * fm_log2f((float)v / 100.0f);
                    int t10 = (int)(db * 10.0f + (db < 0 ? -0.5f : 0.5f));
                    char *q = num;
                    if (t10 > 0)
                        *q++ = '+';
                    else if (t10 < 0)
                        *q++ = '-';
                    t10 = t10 < 0 ? -t10 : t10;
                    q = put_i(q, t10 / 10);
                    if (t10 < 100 && t10 % 10) {
                        *q++ = '.';
                        put_i(q, t10 % 10);
                    }
                    put_s(unit, "dB");
                }
                return;
            }
            put_i(num, v * 100 / 127);
            put_s(unit, "%");
            return;
        }
        put_i(num, v);
        return;
    case R_DLEN:
    case R_BLEN: put_i(num, v + 1); put_s(unit, "st"); return;
    case R_BTRANS: {
        char *q = num;
        if (v > 24)
            *q++ = '+';
        put_i(q, v - 24);
        put_s(unit, "st");
        return;
    }
    case R_SWING: put_i(num, 50 + v / 4); put_s(unit, "%"); return;
    case R_GEN:
        if (r.c == G_OCTS || r.c == G_BASE)
            put_i(num, v + 1);
        else if (r.c == G_MUT) {
            if (!v)
                put_s(num, "OFF");
            else {
                put_i(num, v);
                put_s(unit, "bar");
            }
        } else {
            put_i(num, v);
            put_s(unit, "%");
        }
        return;
    case R_TEMPO: put_i(num, v + 20); put_s(unit, "bpm"); return;
    case R_SBAR: put_i(num, v + 1); return;
    case R_SPAT: num[0] = 'P'; put_i(num + 1, v + 1); return;
    case R_MIDICH:
    case R_MIXCH: if (v) put_i(num, v); else put_s(num, "OFF"); return;
    case R_SREP: num[0] = 'x'; put_i(num + 1, v + 1); return;
    case R_SLEN: put_i(num, v); put_s(unit, "bar"); return;
    default: put_i(num, v); return;
    }
}
static void pref_value(pref_t r, char *num, char *unit) { pref_value_of(r, pref_get(r), num, unit); }

/* ===================================================================== pages === */
#define MAXPAGES 14
/* page groups: whose values a page holds (the SEL list's headers, the header's colour) */
enum { GR_NONE, GR_TRACK, GR_TMIX, GR_KIT, GR_PAT, GR_SOUND, GR_MORE,
       GR_MIDI, GR_AUDIO, GR_KEYS, GR_PROJECT, GR_SYSTEM };   /* (the last five: GLO's sections) */
#define MAXMORE 14
typedef struct {
    pref_t r[MAXPAGES][4];
    char title[MAXPAGES][12];
    uint8_t group[MAXPAGES];
    int n;
    pref_t more[MAXMORE];              /* the screen's other knobs: only in SEL's list, under MORE */
    int nmore;
} pages_t;
static pages_t pg;
static uint8_t pg_grp;                 /* the group pages added now belong to */
static void more(pref_t r)
{
    if (r.kind != R_NONE && pg.nmore < MAXMORE)
        pg.more[pg.nmore++] = r;
}

static void title(int i, const char *s)
{
    int k = 0;
    while (s[k] && k < 11) {
        pg.title[i][k] = s[k];
        k++;
    }
    pg.title[i][k] = 0;
}

static void add_page(const char *t, pref_t a, pref_t b, pref_t c, pref_t d)
{
    if (pg.n >= MAXPAGES)
        return;
    pg.r[pg.n][0] = a;
    pg.r[pg.n][1] = b;
    pg.r[pg.n][2] = c;
    pg.r[pg.n][3] = d;
    title(pg.n, t);
    pg.group[pg.n] = pg_grp;
    pg.n++;
}

static void add_eng_pages(int t, int v, int from, int to, const char *name)
{
    int n = engine_nparams(t, v), i;
    if (to > n)
        to = n;
    for (i = from; i < to && pg.n < MAXPAGES; i += 4) {
        int k;
        for (k = 0; k < 4; k++)
            pg.r[pg.n][k] = (i + k < to) ? PR(R_ENG, t, v, i + k) : NONE;
        title(pg.n, name);
        pg.group[pg.n] = pg_grp;
        pg.n++;
    }
}

static int name_is(const x0x_param_t *d, const char *n)
{
    const char *a = d ? d->name : "";
    while (*a && *a == *n) {
        a++;
        n++;
    }
    return !*a && !*n;
}
static pref_t find_ref(int t, int v, const char *n)
{
    int i;
    for (i = 0; i < engine_nparams(t, v); i++)
        if (name_is(engine_param(t, v, i), n))
            return PR(R_ENG, t, v, i);
    return NONE;
}

/* the 808 drum track: its sound, four knobs a page (DRIVE and DIST: SEL's list; level, pan and sends: MIX) */
static void add_track_pages(int t, int v)
{
    const char *nm = engine_voice_name(t, v);
    pref_t snd[NPARAMS_MAX];
    int n = 0, i;
    for (i = 0; i < engine_nparams(t, v) && n < NPARAMS_MAX; i++) {
        const x0x_param_t *d = engine_param(t, v, i);
        if (name_is(d, "Drive") || name_is(d, "Dist"))
            more(PR(R_ENG, t, v, i));
        else if (!name_is(d, "Level") && !name_is(d, "Pan") && !name_is(d, "Rev") && !name_is(d, "Dly"))
            snd[n++] = PR(R_ENG, t, v, i);
    }
    pg_grp = GR_TRACK;
    for (i = 0; i < n; i += 4)
        add_page(nm, snd[i], i + 1 < n ? snd[i + 1] : NONE, i + 2 < n ? snd[i + 2] : NONE, i + 3 < n ? snd[i + 3] : NONE);
}

/* where a screen's page is kept: per part on the part's screens (and TB-3PO), else one per screen */
static uint8_t *page_of(int view)
{
    return &ui.page[view][view == V_PART || view == V_SEQ || view == V_GEN ? ui.part : 0];
}

static void build_pages(void)
{
    int p = ui.part, b = bidx();
    pg.n = pg.nmore = 0;
    pg_grp = GR_NONE;
    switch (ui.view) {
    case V_HOME:                                       /* HOME gathers the live pages (0.2.52) */
        /* JAM first (HOME once, and the boot page): sections + AUTO, TECHNO
         * white 14, REBETIKO white 15, BREAKBEAT white 16; black 1-5 open/close the channels.
         * The knobs are the REC LOOP's (0.2.53, Jiannis: no SELECT walk to
         * record): REC arms, BARS the length, PLAY the loop, CLEAR wipes
         * it -- the same four as the 1-SHOT REC page, which stays. The
         * melody knobs (DENS/ROOT/SCALE/MUTATE) stay on REBETIKO. */
        add_page("JAM", PR(R_ONESHOT, 4, 0, 0), PR(R_ONESHOT, 5, 0, 0),
                 PR(R_ONESHOT, 6, 0, 0), PR(R_ONESHOT, 7, 0, 0));
        /* HOME MIXER second (HOME again): black keys 1-5 pick the channel
         * (again = mute), knobs LEVEL / FILTER (DJ low-high) / REV / DLY */
        add_page("MIXER", PR(R_ENG, T_MIX, ui.mixsel, MX_LEVEL), PR(R_ENG, T_MIX, ui.mixsel, MX_FILTER),
                 PR(R_ENG, T_MIX, ui.mixsel, MX_REV), PR(R_ENG, T_MIX, ui.mixsel, MX_DLY));
        /* HOME third press: the 808 faders, exactly as in the liked
         * draft-303-variety: JAM -> MIXER -> 808 MIX -> JAM. Only
         * change from there (Jiannis 2026-12-23): SONG is no longer
         * the fourth HOME press, it opens with ENV. Then, by SELECT:
         * PERFORM, 1-SHOT, 1-SHOT REC, in that order as before. */
        add_page("808 MIX", find_ref(T_808, ui.sel[PART_808], "Level"),
                 find_ref(T_808, ui.sel[PART_808], "Pan"),
                 find_ref(T_808, ui.sel[PART_808], "Rev"),
                 find_ref(T_808, ui.sel[PART_808], "Dly"));
        add_page("PERFORM", PR(R_TEMPO, 0, 0, 0), PR(R_SWING, 0, 0, 0), PR(R_ENG, T_MST, 0, MST_DJF),
                 PR(R_ENG, T_MST, 0, MST_PUMP));
        add_page("1-SHOT", PR(R_ONESHOT, 0, 0, 0), PR(R_ONESHOT, 1, 0, 0),
                 PR(R_ONESHOT, 2, 0, 0), PR(R_ONESHOT, 3, 0, 0));
        add_page("1-SHOT REC", PR(R_ONESHOT, 4, 0, 0), PR(R_ONESHOT, 5, 0, 0),
                 PR(R_ONESHOT, 6, 0, 0), PR(R_ONESHOT, 7, 0, 0));
        break;
    case V_GLO:
        add_page("PERFORM", PR(R_TEMPO, 0, 0, 0), PR(R_SWING, 0, 0, 0), PR(R_ENG, T_MST, 0, MST_DJF),
                 PR(R_ENG, T_MST, 0, MST_PUMP));
        break;
    case V_SEQ:                                        /* the part's steps: how its pattern runs */
        pg_grp = GR_PAT;
        if (is_drum())
            add_page("SEQUENCE", PR(R_DLEN, p, 0, 0), PR(R_DRATE, p, 0, 0), NONE, NONE);   /* (the swing: HOME's, all parts') */
        else if (is_303())
        {
            add_page("SEQUENCE", PR(R_BLEN, b, 0, 0), PR(R_BRATE, b, 0, 0), PR(R_BDIR, b, 0, 0), PR(R_BTRANS, b, 0, 0));
            pg_grp = GR_NONE;                          /* (not the pattern's: no P1 in its name) */
            add_page("KEYS", PR(R_FREEPLAY, b, 0, 0), NONE, NONE, NONE);
        }
        break;
    case V_PART:                                       /* the part's sound */
        if (is_drum()) {
            int t = T_808;
            add_track_pages(t, ui.sel[p]);
            pg_grp = GR_KIT;
            if (p == PART_808)                         /* the 808 kit gain is controlled by the mixer */
                add_page("KIT", PR(R_ENG, T_808, NDRUM, 1), NONE, NONE, NONE);
            else
                add_page("KIT", PR(R_ENG, T_808, NDRUM, 1), NONE, NONE, NONE);
        } else if (is_303()) {
            pg_grp = GR_SOUND;
            if (b == 0) {
                add_page("TONE", PR(R_ENG, T_303, b, BASS303_CUTOFF), PR(R_ENG, T_303, b, BASS303_RESO),
                         PR(R_ENG, T_303, b, BASS303_ENVMOD), PR(R_ENG, T_303, b, BASS303_DECAY));
                add_page("VOICE", PR(R_ENG, T_303, b, BASS303_ACCENT), PR(R_ENG, T_303, b, BASS303_WAVE),
                         PR(R_ENG, T_303, b, BASS303_DRIVE), PR(R_ENG, T_303, b, BASS303_SLIDE));
                more(PR(R_ENG, T_303, b, BASS303_TUNE));
                more(PR(R_ENG, T_303, b, BASS303_VOLUME));
                more(PR(R_ENG, T_303, b, BASS303_DRVTYPE));
                more(PR(R_ENG, T_303, b, BASS303_ACCDEC));
            } else if (b == 1) {
                /* Synth 1 is now a dedicated bass instrument with its own
                 * eight-patch bank; it is no longer a second VA/FM clone. */
                add_page("BASS", PR(R_ENG, T_303, b, SYNTHFM_NPARAMS), PR(R_ENG, T_303, b, 0),
                         PR(R_ENG, T_303, b, 1), PR(R_ENG, T_303, b, 2));
                add_page("ENVELOPE", PR(R_ENG, T_303, b, 3), PR(R_ENG, T_303, b, 4),
                         PR(R_ENG, T_303, b, 5), PR(R_ENG, T_303, b, 6));
                add_page("OUTPUT", PR(R_ENG, T_303, b, 7), NONE, NONE, NONE);
            } else if (b == 3) {
                /* Synth 3 (v19, Jiannis): presets are NOT on the white
                 * keys -- knob 1 is PRESET (the synthesizer's own preset
                 * control), then CUTOFF / RESO / ENV; MOD/LEVEL in more.
                 * White keys keep their normal step job. */
                add_page("SYNTH", PR(R_ENG, T_S3, 0, S3_PRESET), PR(R_ENG, T_S3, 0, S3_CUTOFF),
                         PR(R_ENG, T_S3, 0, S3_RESO), PR(R_ENG, T_S3, 0, S3_ENV));
                /* second page (Jiannis 2026-12-22: SYNTH 3 had no
                 * filter/effects page): the channel DJ filter, MOD
                 * and the reverb/delay sends -- all existing
                 * parameters, no new DSP, no extra CPU per sample */
                add_page("FILTER", PR(R_ENG, T_MIX, PART_SYNTH3, MX_FILTER),
                         PR(R_ENG, T_S3, 0, S3_MOD), PR(R_ENG, T_MIX, PART_SYNTH3, MX_REV),
                         PR(R_ENG, T_MIX, PART_SYNTH3, MX_DLY));
                more(PR(R_ENG, T_S3, 0, S3_LEVEL));
            } else if (proj.sound.v[T_303][b][SYNTHVA_NPARAMS] == 2) {
                /* Synth 2 plucked strings: the instrument, and its body, pick
                 * and damping. (The engine is 2 = PLUCK; see engine.c.) */
                add_page("PLUCK", PR(R_ENG, T_303, b, SYNTHVA_NPARAMS), PR(R_ENG, T_303, b, SYNTHVA_NPARAMS + 1),
                         PR(R_ENG, T_303, b, 0), PR(R_ENG, T_303, b, 1));
                add_page("STRING", PR(R_ENG, T_303, b, 2), PR(R_ENG, T_303, b, 3),
                         PR(R_ENG, T_303, b, 4), PR(R_ENG, T_MIX, PART_SYNTH2, MX_FILTER));
            } else if (proj.sound.v[T_303][b][SYNTHVA_NPARAMS]) {
                /* Synth 2 FM has eight real controls. */
                add_page("FM", PR(R_ENG, T_303, b, SYNTHVA_NPARAMS), PR(R_ENG, T_303, b, SYNTHVA_NPARAMS + 1),
                         PR(R_ENG, T_303, b, 0), PR(R_ENG, T_303, b, 1));
                add_page("FM TONE", PR(R_ENG, T_303, b, 2), PR(R_ENG, T_303, b, 3),
                         PR(R_ENG, T_303, b, 4), PR(R_ENG, T_303, b, 5));
                add_page("ENVELOPE", PR(R_ENG, T_303, b, 6), PR(R_ENG, T_303, b, 7), NONE, NONE);
            } else {
                add_page("SYNTH", PR(R_ENG, T_303, b, SYNTHVA_NPARAMS), PR(R_ENG, T_303, b, SYNTHVA_NPARAMS + 1),
                         PR(R_ENG, T_303, b, 0), PR(R_ENG, T_303, b, 1));
                add_page("ENVELOPE", PR(R_ENG, T_303, b, 2), PR(R_ENG, T_303, b, 3),
                         PR(R_ENG, T_303, b, 4), PR(R_ENG, T_303, b, 5));
                add_page("VOICE", PR(R_ENG, T_303, b, 6), PR(R_ENG, T_303, b, 7),
                         PR(R_ENG, T_303, b, 8), PR(R_ENG, T_303, b, 9));
            }
        }
        break;
    case V_GEN:
        pg_grp = GR_PAT;
        if (is_drum()) {
            add_page("808 GROOVE", NONE, NONE, NONE, NONE);
            add_page("REBETIKO", PR(R_GEN, 2, 0, G_DENS), PR(R_GEN, 2, 0, G_ROOT),
                     PR(R_GEN, 2, 0, G_SCALE), PR(R_GEN, 2, 0, G_MUT));   /* the melody lane's knobs */
            add_page("KOMPANIA", PR(R_ENG, T_303, 2, 12), PR(R_ENG, T_303, 2, 13),
                     PR(R_ENG, T_303, 2, 14), PR(R_ENG, T_303, 2, 15));  /* the accompaniment */
            /* JAM moved to HOME (0.2.52): the 808 stays a clean instrument
             * here -- 808 GROOVE, REBETIKO, KOMPANIA only. */
        } else if (is_303()) {
            add_page("GENERATE", PR(R_GEN, b, 0, G_DENS), PR(R_GEN, b, 0, G_ACC), PR(R_GEN, b, 0, G_SLIDE),
                     PR(R_GEN, b, 0, G_OCTS));
            add_page("SCALE", PR(R_GEN, b, 0, G_ROOT), PR(R_GEN, b, 0, G_SCALE), PR(R_GEN, b, 0, G_BASE),
                     PR(R_GEN, b, 0, G_MUT));
        }
        break;
    case V_FX:                                         /* (each part's sends: MIX's PARTS) */
        /* the returns (RvLvl/DlLvl) on the main knobs: how much reverb/delay
         * comes back is a playing control, not a list item (0.2.13) */
        /* the 16 performance effects first (0.2.52: FX opens straight on
         * PERFX, Jiannis's request): white keys, knobs WET/TONE/DEPTH/SPACE */
        add_page("PERFX", PR(R_PERFX, 0, 0, 0), PR(R_PERFX, 1, 0, 0),
                 PR(R_PERFX, 2, 0, 0), PR(R_PERFX, 3, 0, 0));
        add_page("REVERB", PR(R_ENG, T_FX, 0, FX_RV_DECAY), PR(R_ENG, T_FX, 0, FX_RV_TONE),
                 PR(R_ENG, T_FX, 0, FX_RV_LEVEL), PR(R_ENG, T_FX, 0, FX_DL_LEVEL));
        add_page("DELAY", PR(R_ENG, T_FX, 0, FX_DL_TIME), PR(R_ENG, T_FX, 0, FX_DL_FDBK),
                 PR(R_ENG, T_FX, 0, FX_DL_LEVEL), PR(R_TAPE, 0, 0, 0));
        more(PR(R_ENG, T_FX, 0, FX_RV_HPF));
        more(PR(R_ENG, T_FX, 0, FX_RV_LEVEL));
        more(PR(R_ENG, T_FX, 0, FX_DL_HPF));
        more(PR(R_ENG, T_FX, 0, FX_DL_LEVEL));
        more(PR(R_ENG, T_FX, 0, FX_DL_TONE));
        more(PR(R_ENG, T_FX, FX_VOICE(FX_DL_WIDTH), FX_INDEX(FX_DL_WIDTH)));
        break;
    case V_MIX:                                        /* a channel picked with a black key, its four knobs */
        add_page("PARTS", PR(R_ENG, T_MIX, ui.mixsel, MX_LEVEL), PR(R_ENG, T_MIX, ui.mixsel, MX_FILTER),
                 PR(R_ENG, T_MIX, ui.mixsel, MX_REV), PR(R_ENG, T_MIX, ui.mixsel, MX_DLY));
        more(PR(R_ENG, T_MIX, ui.mixsel, MX_PAN));
        for (p = 0; p < NKIT; p++) {                    /* each drum machine's tracks: LEVEL, PAN, REV, DLY */
            int t = T_808, v = ui.sel[p];
            add_page("808 MIX", find_ref(t, v, "Level"), find_ref(t, v, "Pan"), find_ref(t, v, "Rev"),
                     find_ref(t, v, "Dly"));
        }
        add_page("MASTER", PR(R_ENG, T_FX, 0, FX_DRIVE), PR(R_ENG, T_MST, 0, MST_COMP1), PR(R_ENG, T_MST, 0, MST_PUMP),
                 PR(R_ENG, T_MST, 0, MST_DJF));
        more(PR(R_ENG, T_MST, 0, MST_THRESH));
        more(PR(R_ENG, T_MST, 0, MST_RATIO));
        more(PR(R_ENG, T_MST, 0, MST_ATTACK));
        more(PR(R_ENG, T_MST, 0, MST_RELEASE));
        more(PR(R_ENG, T_MST, 0, MST_MAKEUP));
        more(PR(R_ENG, T_MST, 0, MST_MIX));
        more(PR(R_ENG, T_MST, 0, MST_PUMPSRC));
        more(PR(R_ENG, T_MST, 0, MST_RESO));
        more(PR(R_ENG, T_MST, 0, MST_LIMIT));
        more(PR(R_ENG, T_FX, 0, FX_DIST));
        more(PR(R_ENG, T_FX, 0, FX_COMP));
        more(PR(R_ENG, T_FX, 0, FX_VOLUME));
        break;
    case V_PERF:
        add_page("PERF", PR(R_STALLS, 0, 0, 0), NONE, NONE, NONE);
        break;
    case V_SONG:
        add_page("BAR", PR(R_SBAR, 0, 0, 0), PR(R_SPAT, PART_808, 0, 0), PR(R_SPAT, PART_303A, 0, 0),
                 PR(R_SPAT, PART_SYNTH, 0, 0));   /* SYNTH 1, not a second 808 */
        add_page("BAR", PR(R_SBAR, 0, 0, 0), PR(R_SPAT, PART_SYNTH2, 0, 0), PR(R_SPAT, PART_SYNTH3, 0, 0),
                 PR(R_SREP, 0, 0, 0));
        break;
    default: break;
    }
    if (pg.n == 0)
        add_page("", NONE, NONE, NONE, NONE);
    if (*page_of(ui.view) >= pg.n)
        *page_of(ui.view) = 0;
}

static int cur_page(void) { return *page_of(ui.view); }

/* MIX page of the surviving 808 tracks; 0, or -1 when not on that page */
static int drum_mix_page(void)
{
    const char *t = pg.title[cur_page()];
    return (ui.view == V_MIX || ui.view == V_HOME) && t[4] == 'M' && t[5] == 'I' && t[6] == 'X' ? 0 : -1;
}

/* a drum machine's page of the selected track's own sound (not the whole kit's: SENDS, PART, KIT) */
static int track_page(void)
{
    int g = pg.group[cur_page()];
    return ui.view == V_PART && is_drum() && (g == GR_TRACK || g == GR_TMIX);
}

/* ===================================================================== lists === */
/* A list is rows of refs. SEL on a page opens the list of every page's knobs (the deep view);
 * GLOBAL is a list of its own. SELECT moves, ALGORITHM changes, SEL runs an action. */
#define LIST_MAX 64
static pref_t list_rows[LIST_MAX];
static char list_title[16];

static void list_add(pref_t r)
{
    int i;
    if (r.kind == R_NONE || ui.list_n >= LIST_MAX)
        return;
    for (i = 0; i < ui.list_n; i++)                   /* a ref on two pages (LEVEL) lists once */
        if (list_rows[i].kind == r.kind && list_rows[i].a == r.a && list_rows[i].b == r.b && list_rows[i].c == r.c)
            return;
    list_rows[ui.list_n++] = r;
}

/* a list section's name: whose values follow */
static void hdr_name(int g, char *t)
{
    const char *who = is_drum() ? engine_voice_name(T_808, ui.sel[ui.part]) : PART_N[ui.part];
    switch (g) {
    case GR_TRACK: put_s(put_s(t, who), ": THIS TRACK"); break;
    case GR_TMIX: put_s(put_s(t, who), ": TRACK MIX"); break;
    case GR_KIT: put_s(put_s(t, PART_N[ui.part]), ": ALL TRACKS"); break;
    case GR_PAT: put_s(put_i(put_s(t, "P"), seq.ppat[ui.part] + 1), ": THE PATTERN"); break;
    case GR_MORE: put_s(t, "MORE"); break;
    case GR_MIDI: put_s(t, "MIDI"); break;
    case GR_AUDIO: put_s(t, "AUDIO"); break;
    case GR_KEYS: put_s(t, "KEYS AND SCREEN"); break;
    case GR_PROJECT: put_s(t, "PROJECT"); break;
    case GR_SYSTEM: put_s(t, "SYSTEM"); break;
    default: put_s(put_s(t, PART_N[ui.part]), ": THE SOUND"); break;
    }
}

static int list_skip(int i) { return i < ui.list_n && list_rows[i].kind == R_HDR; }

static void open_list_of_pages(void)
{
    int p, k, last = -1, groups = 0;
    ui.list_n = 0;
    for (p = 0; p < pg.n; p++)
        if (pg.group[p] != (p ? pg.group[p - 1] : GR_NONE))
            groups++;
    for (p = 0; p < pg.n; p++) {
        if (groups > 1 && pg.group[p] != last && ui.list_n < LIST_MAX)
            list_rows[ui.list_n++] = PR(R_HDR, pg.group[p], 0, 0);
        last = pg.group[p];
        for (k = 0; k < 4; k++)
            list_add(pg.r[p][k]);
    }
    if (pg.nmore && ui.list_n < LIST_MAX)              /* the knobs no page has */
        list_rows[ui.list_n++] = PR(R_HDR, GR_MORE, 0, 0);
    for (k = 0; k < pg.nmore; k++)
        list_add(pg.more[k]);
    if (ui.view == V_HOME)
        list_add(PR(R_ACT, ACT_SONG_BARS, 0, 0));   /* SONG: SEL list only, not HOME cycle */
    if (ui.view == V_PERF)
        list_add(PR(R_ACT, ACT_PERF_TEST, 0, 0));
    if (ui.view == V_SONG) {
        list_add(PR(R_SLEN, 0, 0, 0));
        list_add(PR(R_ACT, ACT_SONG_INS, 0, 0));
        list_add(PR(R_ACT, ACT_SONG_DEL, 0, 0));
        list_add(PR(R_ACT, ACT_SONG_CLR, 0, 0));
    }
    if (ui.view == V_SEQ)
        put_s(put_s(list_title, PART_N[ui.part]), " SEQ");
    else
        put_s(list_title, ui.view == V_PART ? PART_N[ui.part] : VIEW_N[ui.view]);
    ui.list_sel = ui.list_top = 0;
    while (list_skip(ui.list_sel))
        ui.list_sel++;
    ui.overlay = ui.list_n ? O_LIST : O_NONE;
}

static void open_global(void)
{
    ui.list_n = 0;
    list_rows[ui.list_n++] = PR(R_HDR, GR_MIDI, 0, 0);
    list_add(PR(R_CLKOUT, 0, 0, 0));
    list_add(PR(R_NOTEOUT, 0, 0, 0));
    for (int p = 0; p < NPARTS; p++)
        list_add(PR(R_MIDICH, p, 0, 0));
    list_add(PR(R_CCOUT, 0, 0, 0));
    list_add(PR(R_MIXCH, 0, 0, 0));
    list_rows[ui.list_n++] = PR(R_HDR, GR_AUDIO, 0, 0);
    list_add(PR(R_OUTLOUD, 0, 0, 0));
    list_add(PR(R_USBFULL, 0, 0, 0));
    list_rows[ui.list_n++] = PR(R_HDR, GR_KEYS, 0, 0);
    list_add(PR(R_KEYLED, 0, 0, 0));
    list_add(PR(R_KEYSOUND, 0, 0, 0));
    list_add(PR(R_PALETTE, 0, 0, 0));
    list_rows[ui.list_n++] = PR(R_HDR, GR_PROJECT, 0, 0);
    list_add(PR(R_ACT, ACT_SAVE, 0, 0));
    list_add(PR(R_AUTOSAVE, 0, 0, 0));
    list_add(PR(R_ACT, ACT_CLEAR_PAT, 0, 0));
    list_add(PR(R_ACT, ACT_RESET, 0, 0));
    list_rows[ui.list_n++] = PR(R_HDR, GR_SYSTEM, 0, 0);
    list_add(PR(R_ACT, ACT_PERF, 0, 0));
    list_add(PR(R_CORES, 0, 0, 0));
    list_add(PR(R_ACT, ACT_ABOUT, 0, 0));
    list_add(PR(R_BATT, 0, 0, 0));
    put_s(list_title, "GLOBAL");
    ui.list_sel = ui.list_top = 0;
    while (list_skip(ui.list_sel))
        ui.list_sel++;
    ui.overlay = O_LIST;
}

/* ================================================================ questions === */
static void ask(int act, int arg, const char *q1, const char *q2)
{
    preview_release_all();            /* key-ups are swallowed under O_ASK */
    ui.ask_act = (uint8_t)act;
    ui.ask_arg = (uint16_t)arg;
    put_s(ui.ask_q[0], q1);
    put_s(ui.ask_q[1], q2 ? q2 : "");
    ui.overlay = O_ASK;
}

/* part `part` of a pattern has something to play */
static int part_used(const pattern_t *pt, int part)
{
    int v, s;
    if (part < NKIT) {
        for (v = 0; v < NDRUM; v++)
            if (sm_any(pt->drum[part].hit[v]))
                return 1;
        return 0;
    }
    for (s = 0; s < NSTEPS; s++)
        if (bstep_gate(&pt->bass[part - NKIT].step[s]) != G_REST)
            return 1;
    return 0;
}

static int pattern_used(const pattern_t *pt)
{
    int v, s, used = 0;
    for (v = 0; v < NDRUM; v++)
        used |= sm_any(pt->drum[0].hit[v]);
    for (s = 0; s < NSTEPS; s++)
        for (v = 0; v < NSEQ_BASS; v++)
            used |= bstep_gate(&pt->bass[v].step[s]) != G_REST;
    return used;
}

/* motion lanes of one part pattern: gone, and the knobs back to their own values */
static void clear_lanes(int pat, int part)
{
    int k;
    for (k = 0; k < NLANE; k++) {
        lane_t *l = &proj.arr.lane[k];
        if (l->used && l->pat == pat && l->part == part) {
            motion_clear(proj.arr.lane, k);
            if (l->t < NTARGETS)                      /* (T_PROB: no knob) */
                engine_set(l->t, l->v, l->i, proj.sound.v[l->t][l->v][l->i]);
        }
    }
}

/* part `part` of pattern src onto pattern dst, its lanes too; 0 = done, -1 = lanes did not fit */
static int copy_part(int dst, int src, int part)
{
    pattern_t *d = &proj.pat[dst];
    const pattern_t *a = &proj.pat[src];
    int k, rc = 0;
    if (part < NKIT) {
        d->drum[part] = a->drum[part];
        if (part == PART_808)
            d->swing = a->swing;                      /* the 808 is the bar: its groove goes with it */
    } else
        d->bass[part - NKIT] = a->bass[part - NKIT];
    clear_lanes(dst, part);
    for (k = 0; k < NLANE; k++) {                     /* a copy lands on pattern dst: never copied again */
        const lane_t *l = &proj.arr.lane[k];
        int n, i;
        if (!l->used || l->pat != src || l->part != part)
            continue;
        if ((n = motion_alloc(proj.arr.lane, dst, part, l->t, l->v, l->i)) < 0) {
            rc = -1;
            break;
        }
        for (i = 0; i < NSTEPS; i++)
            proj.arr.lane[n].val[i] = l->val[i];
    }
    return rc;
}

/* DRAFT3 MODULATION lane: one generated 303 cutoff motion lane
 * (72 B of the existing NLANE pool, saved with the project, copied
 * and undone with the pattern like any lane). The curve is a pure
 * function of the seed stored on the 303 lane, so a lane the
 * player recorded (values differ) is never overwritten or cleared
 * here -- it stays theirs. Pool full and no lane to reuse: fail
 * safe, the track still generates, the banner says MOTION FULL. */
static int modulation_lane_ours(const lane_t *l, uint32_t seed)
{
    uint8_t curve[32];
    int i;
    pattern_modulation_curve(seed, curve);
    for (i = 0; i < 32; i++)
        if (l->val[i] != curve[i])
            return 0;
    for (i = 32; i < NSTEPS; i++)
        if (l->val[i] != MOT_NONE)
            return 0;
    return 1;
}
static int modulation_lane_sync(int pat, int style, int old_style,
                                uint32_t old_seed, uint32_t new_seed,
                                int locked303)
{
    int k = motion_find(proj.arr.lane, pat, PART_303A,
                        T_303, 0, BASS303_CUTOFF);
    int ours = k >= 0 && old_style == TEC_MODULATION &&
               modulation_lane_ours(&proj.arr.lane[k], old_seed);
    if (locked303)
        return 1;                       /* locked 303 keeps its sound */
    if (style == TEC_MODULATION) {
        uint8_t curve[32];
        int i;
        if (k >= 0 && !ours)
            return 1;                   /* the player's own lane stays */
        if (k < 0 &&
            (k = motion_alloc(proj.arr.lane, pat, PART_303A,
                              T_303, 0, BASS303_CUTOFF)) < 0)
            return 0;                   /* pool full: fail safe */
        pattern_modulation_curve(new_seed, curve);
        for (i = 0; i < 32; i++)
            proj.arr.lane[k].val[i] = curve[i];
        for (i = 32; i < NSTEPS; i++)
            proj.arr.lane[k].val[i] = MOT_NONE;
        proj.arr.lane[k].rsv = 0;
        return 1;
    }
    if (ours) {                         /* leaving modulation: our
                                         * lane goes, knob back */
        motion_clear(proj.arr.lane, k);
        engine_set(T_303, 0, BASS303_CUTOFF,
                   proj.sound.v[T_303][0][BASS303_CUTOFF]);
    }
    return 1;
}

static void clear_part(pattern_t *p, int part)
{
    int i;
    /* 0.2.43: clearing a part breaks any generated arrangement --
     * komp/rsv go too, or sections/kompania kept playing over the
     * cleared pattern as if the song were still there. */
    p->komp = 0;
    p->rsv[0] = p->rsv[1] = 0;
    p->drum[0].rsv[0] = p->drum[0].rsv[1] = 0;
    if (part < NKIT) {
        int w;
        for (w = 0; w < NSW; w++) {
            for (i = 0; i < NDRUM; i++)
                p->drum[part].hit[i][w] = 0;
            p->drum[part].accent[w] = 0;
        }
    } else {
        for (i = 0; i < NSTEPS; i++)
            p->bass[part - NKIT].step[i].flags = G_REST;
    }
}

/* ============================================================ help cards === */
/* Hold one button for HELP_HOLD ms without using it with anything: a card says what it does here,
 * its combinations included. A key, a turn or another button puts the card away (and the
 * combination works as always); letting go of the button after its card does nothing else. */
#define HELP_HOLD 900u
#define HELP_HOLD_SAVE 400u                    /* SAVE is held to copy: its card says what will be copied */
static int perf_testing(void);
#define HELP_LINES 6
static const char *const BTN_LABEL[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                          "PLAY / STOP", "REC", "OCT-", "OCT+"};

static int help_lines(int b, const char *l[HELP_LINES])
{
    int n = 0, gen = ui.view == V_GEN, kbd = is_303() && ui.rec;
#define L(s) do { if (n < HELP_LINES) l[n++] = (s); } while (0)
    switch (b) {
    case B_FX:
        if (perf_fx_page()) {
            L("16 PERFORMANCE EFFECTS:"); L("WHITE: HOLD AN EFFECT");
            L("DOUBLE-TAP: LATCH IT ON"); L("BLACK 1-11: THROW FX");
            L("KNOBS: WET TONE DEPTH SPACE");
        } else {
            L("THE EFFECTS: THE 16 PERFX,"); L("REVERB, DELAY AND TAPE"); L("AGAIN: THE NEXT PAGE");
            L("WHITE: ONE-SHOT SOUNDS"); L("BLACK 1-11: THROW THE LAST");
        }
        break;
    case B_SEL:
        {
            L("THIS SCREEN AS A LIST"); L("IN A LIST: RUN THE ACTION"); L("IN A QUESTION: YES");
            if (jam_page()) { L("SEL+WHITE: SONG CODE DIGITS"); L("SEL+BLACK 1-5: LOCK A PART"); }
        }
        break;
    case B_ENV:
        L("PRESS: SONG PAGE"); L("HOLD + KEY: ACCENT"); L("HOLD + KNOB: DEFAULT"); L("ENV + OCT: A REST"); L("BLACK x2 SOLO, x1 BACK");
        if (is_303()) { L("HOLD + KEY: AN ACCENT"); if (kbd) L("WRITING: + OCT: A REST"); }
        else if (is_drum()) { L("HOLD + WHITE KEY: ACCENT"); L("HOLD + BLACK KEY: LOUD HIT"); }
        else L("HOLD + KEY: AN ACCENT");
        L("HOLD + KNOB: ITS DEFAULT");
        break;
    case B_LFO:
        L("THE MIXER AND THE MASTER"); L("AGAIN: THE NEXT PAGE"); L("WHITE: ONE-SHOT SOUNDS");
        if (ui.view == V_MIX) { L("BLACK 1-5: PICK CHANNEL"); L("SAME AGAIN: MUTE"); }
        if (is_303()) { L("HOLD + KEY: A SLIDE"); if (kbd) L("HOLD + OCT: A TIE"); }
        break;
    case B_EDIT:
        if (ui.part == PART_SYNTH3 && ui.view == V_PART) {
            L("SYNTH 3: KNOB 1 PRESET"); L("WHITE KEYS: STEPS");
        } else {
            L("THE PART'S SOUND"); L("AGAIN: THE NEXT PAGE"); L("HOLD A STEP + KNOB: P-LOCK");
            L("HOLD A STEP + SELECT: ITS CHANCE");
        }
        break;
    case B_GLO: L("SETTINGS, SAVE, CLEAR,"); L("FACTORY RESET, PERFORMANCE"); L("AGAIN: CLOSE"); break;
    case B_HOME:
        if (jam_page()) {
            L("JAM: SECTIONS LIVE"); L("WHITE 1-4 SECTION 5 AUTO 6 FILL"); L("14 TECHNO 15 REBETIKO 16 BREAK"); L("WHITE 7-13 + BLACK 6-11: FX"); L("EDIT A SECTION: * = YOUR NOTES"); L("AUTO: INTRO-THEME-ANSWER-END");
            L("SEL+BLACK 1-5: LOCK A PART");
            L("HOME+REC: PREVIOUS TRACK");
            L("SEL+DIGITS: SONG CODE CG-XXXX");
        } else if (home_808mix_page()) {
            L("808 MIX FADERS"); L("ALGO: PICK THE DRUM TRACK");
            L("WHITE 1-16: ONE-SHOTS"); L("BLACK 1-11: MUTE THE DRUM");
            L("SAME AGAIN: UNMUTE IT"); L("BRIGHT: KNOBS, DARK: MUTED");
        } else if (mixer_page()) {
            L("HOME MIXER"); L("BLACK 1-5: PICK CHANNEL"); L("SAME AGAIN: MUTE");
            L("KNOBS: LEVEL FILTER REV DLY"); L("FILTER: LP LEFT, HP RIGHT");
        } else if (oneshot_page()) {
            L("ONE-SHOT SOUNDS"); L("WHITE: A SOUND, HOLD: REPEAT");
            L("BLACK 1-11: THROW THE LAST"); L("SELECT LEFT: THE PATTERNS");
        }
        if (!mixer_page() && !oneshot_page() && !jam_page() && !home_808mix_page()) {
            L("THE PATTERN: ALL FIVE PARTS"); L("HOME: JAM, MIXER, 808 MIX"); L("+ WHITE KEY: PATTERN   + SEQ: TAP");
            if (is_drum() && part_view()) L("+ BLACK KEY: MUTE THE TRACK");
            L("+ REC: UNDO   + PLAY: REDO"); L("LIST: BACK   QUESTION: NO");
        }
        break;
    case B_SAVE: {                                   /* the pattern a copy takes */
        static char cp[40], cl[32];
        put_s(put_i(put_s(cp, "+ WHITE KEY: PASTE P"), seq.ppat[PART_808] + 1), " THERE");
        put_s(put_s(cl, "+ REC: CLEAR "), PART_N[ui.part]);
        L(jam_page() ? "TAP: FAVOURITE -> NEXT EMPTY" : "TAP: SAVE EVERYTHING"); L(cp); L(ui.pbank ? "    TO P17-32 (+ OCT-: P1-16)" : "    TO P1-16 (+ OCT+: P17-32)"); L(cl);
        L("+ KNOB: FORGET ITS MOTION"); L(proj.set.autosave_off ? "AUTOSAVE IS OFF" : "STOPPED: SAVES BY ITSELF");
        break;
    }
    case B_ARP:
        if (is_drum()) {
            if (komp_page()) {
                L("KOMPANIA: THE ACCOMPANIMENT"); L("LEVEL 0: OFF"); L("INSTR: KITHARA / BAGLAMAS");
                L("CHOP DENS: HOW BUSY"); L("DAMP: HOW SHORT"); L("OCT+: SONG  AGAIN: 808 GROOVE");
            } else if (reb_page()) {
                L("TECHNO REBETIKO 9/8"); L("OCT+: A NEW SONG"); L("CLEARS PATTERN: ASKED");
                L("OCT-: CONTINUE IT"); L("KEYS: SEED NOTES, 1-2"); L("AGAIN: KOMPANIA");
            } else {
                L("808 GROOVE GENERATOR"); L("OCT+: GENERATE GROOVE"); L("OCT-: MUTATE GROOVE");
                L("AGAIN: REBETIKO");
            }
        } else if (ui.part == PART_SYNTH3) {
            L("SYNTH 3 GENERATOR"); L("HIJAZ LINE, 64 STEPS");
            if (gen) { L("OCT+: A NEW LINE"); L("OCT-: MUTATE IT"); }
            L("AGAIN: THE NEXT PAGE");
        } else {
            L("TB-3PO: THE 303 LINE"); L("GENERATOR (303A)");
            if (gen) { L("OCT+: A NEW LINE"); L("OCT-: MUTATE IT"); }
            L("AGAIN: THE NEXT PAGE");
        }
        break;
    case B_SEQ:
        L("THE PART'S STEPS: LENGTH, RATE"); L("AGAIN: THE NEXT PAGE"); L("HOLD A STEP + SELECT: ITS CHANCE");
        L("HOME + SEQ, IN TIME: TAP TEMPO");
        break;
    case B_PLAY: L("START / STOP"); L("HOME + PLAY: REDO"); break;
    case B_REC:
        if (jam_page()) {
            L("JAM: REC ARMS THE REC LOOP"); L("AGAIN: CANCEL / END THE TAKE");
            L("KNOB 1 DOES THE SAME");
        } else {
            L("RECORD ON / OFF:"); L(is_303() ? "THE KEYS PLAY AND WRITE NOTES" : "BLACK KEYS, KNOB MOVES");
        }
        L("HOME + REC: UNDO"); L("SAVE + REC: CLEAR PART");
        break;
    case B_OCTDN:
    case B_OCTUP:
        if (home_808mix_page() && b == B_OCTUP) {
            L("TAP: PATTERNS 17-32"); L("BLACK 1-11: THROW EFFECTS");
        } else if (jam_page() && (cur_pat()->komp & KOMP_TECHNO))
            L(b == B_OCTUP ? "A NEW TECHNO TRACK" : "TECHNO VARIATION");
        else if ((gen && is_drum() && reb_or_komp()) || jam_page()) L(b == B_OCTUP ? "A NEW REBETIKO SONG" : "CONTINUE THE SONG");
        else if (gen && is_drum()) L(b == B_OCTUP ? "GENERATE 808 GROOVE" : "MUTATE 808 GROOVE");
        else if (gen) L(b == B_OCTUP ? "A NEW 303 LINE" : "MUTATE THE LINE");
        else if (kbd) { L("THE KEYBOARD'S OCTAVE"); L("LFO + OCT: A TIE  ENV + OCT: A REST"); }
        else if (ui.view == V_HOME || ui.view == V_SONG) L(b == B_OCTUP ? "PATTERNS 17-32" : "PATTERNS 1-16");
        else {
            L(b == B_OCTUP ? "THE NEXT 16 STEPS" : "THE 16 STEPS BEFORE"); L("PAGES: 1-16 17-32 33-48 49-64");
            if (is_303()) L("HOLDING A STEP: ITS OCTAVE");
        }
        break;
    default: break;
    }
#undef L
    return n;
}

/* SAVE held on its own a moment: the pattern is on the clipboard ("P1 COPIED"); a white key pastes it */
#define COPY_HOLD 250u
static void copy_tick(uint32_t btn, uint32_t keys)
{
    static uint8_t said;
    uint32_t m = 1u << B_SAVE;
    if (!(btn & m)) {
        said = 0;
        return;
    }
    if (!said && btn == m && !keys && !(ui.btn_used & m) && ui.overlay != O_ASK &&
        plat_ms() - ui.down_t[B_SAVE] >= COPY_HOLD && (int32_t)(ui.turn_t - ui.down_t[B_SAVE]) <= 0) {
        char t[16];
        if (jam_page())                      /* 0.2.55: tap SAVE = favourite */
            say("RELEASE: SAVE FAVOURITE", 0);
        else {
            put_s(put_i(put_s(t, "P"), seq.ppat[PART_808] + 1), " COPIED");
            say(t, 0);
        }
        said = 1;
    }
}

static void help_tick(uint32_t btn, uint32_t keys)
{
    uint32_t now = plat_ms();
    int i;
    if (ui.help) {
        uint32_t m = 1u << (ui.help - 1);
        if (btn != m || keys || (int32_t)(ui.turn_t - ui.down_t[ui.help - 1]) > 0 || ui.overlay == O_ASK)
            ui.help = 0;                                 /* used with something, or let go */
        return;
    }
    if (!btn || (btn & (btn - 1u)) || keys || ui.overlay == O_ASK || perf_testing())
        return;                                          /* exactly one button, nothing else */
    for (i = 0; i < NB; i++)
        if (btn == 1u << i && !(ui.btn_used & btn) && now - ui.down_t[i] >= (i == B_SAVE ? HELP_HOLD_SAVE : HELP_HOLD) &&
            (int32_t)(ui.turn_t - ui.down_t[i]) <= 0) {
            ui.help = (uint8_t)(i + 1);
            ui.btn_used |= btn;                          /* its release now does nothing */
        }
}

/* ================================================================ undo === */
/* HOME + REC undoes, HOME + PLAY redoes (undo.c): everything after the settings is undoable, the
 * sound, the patterns, the song and the knob motion. A step is one gesture: what changed between
 * two quiet moments (UNDO_QUIET ms with nothing touched or held), or a whole recording pass. */
#define UNDO_QUIET 400u
static undo_t undo X0X_POOL;
static int8_t cast_pat X0X_POOL;           /* DRAFT pattern-cast: aligned pattern whose cast is seated; -1 none, -2 parts split */
static uint8_t cast_applied[4] X0X_POOL;   /* s1, s2 engine, s2 preset, s3 preset as seated */
static int cast_aligned(void);
static void cast_note_applied(void);
static uint8_t undo_lanes;             /* the last undo / redo touched the knob motion */
static uint8_t undo_sound;             /* ... or the sound (re-applied whole, below) */
static int8_t undo_pat;                /* pattern a changed run touched, -1 none (a generate
                                        * that also moved a motion lane ends past the patterns) */

static uint32_t undo_gen_seen;         /* seq.runtime_gen at the last commit/resync */
static void undo_start(void)
{
    undo_init(&undo, (uint8_t *)&proj + UNDO_OFF, undo_shadow, sizeof undo_shadow);
    undo_gen_seen = seq.runtime_gen;
    undo_user_edit = 0;
}

/* Commit a user gesture -- but not the runtime's own writes. AUTO section
 * changes, fills, auto-mutate and song record rewrite the project from
 * the ISR (seq.runtime_gen); taking each bar's rewrite for a gesture
 * filled the undo pool with section changes and made UNDO revert the
 * arrangement instead of the player's edit. When only the runtime moved,
 * resync the shadow (history kept) so the next diff starts from here.
 * A user edit in the same window still commits as one gesture. */
static void undo_commit_maybe(void)
{
    uint32_t gen = seq.runtime_gen;
    if (gen != undo_gen_seen && !undo_user_edit)
        undo_resync(&undo);
    else
        undo_commit(&undo);            /* -2: ISR moved mid-commit; shadow resynced */
    undo_gen_seen = gen;               /* a move during the commit is caught next tick */
    undo_user_edit = 0;
}

/* UNDO GENERATE (0.2.57 draft): a whole-track generate is exactly
 * one undo step, always -- HOME + REC brings the previous track
 * back (pattern, sound, tempo and song code), HOME + PLAY redoes
 * it. Before, the step was whatever had changed since the last
 * quiet moment: two generates in quick succession merged into one
 * step and the track between them was lost, and a section change
 * after the generate left the undo a hybrid window (the stored
 * material restored, the playing window half new). So a generate
 * commits whatever came before it first, then commits itself at
 * once, tagged in the entry's pad/code (undo.c) with the tempo and
 * code it replaced; do_undo swaps those back and re-derives the
 * intro, so the previous track returns whole, from its intro.
 * No new buffer: the diff lives in the existing undo pool (one
 * generate entry measures ~1-2 KB of the 16 KB pool). */
static uint16_t gen_prev_bpm X0X_POOL;   /* tempo x10 before the generate */
static uint16_t gen_prev_code X0X_POOL;  /* its song code, and genre below */
static uint8_t gen_prev_genre X0X_POOL;
static void lock_capture(int genre);     /* LOCK PART, below */
static void gen_begin(int genre, int lock_ok)
{
    int bpm;
    /* REC LOOP belongs to the track it was played over (Jiannis
     * 2026-12-22): a whole-track generate -- new track or genre
     * change, JAM keys, song code or OCT+ -- clears it, held
     * one-shots included. Same track: sections, fills, FX and
     * part edits never come through here, so the loop stays. */
    engine_oneshot_loop(0, 0);
    solo_clear(1);                       /* a new track ends solo */
    undo_commit_maybe();                 /* what came before is its own step */
    bpm = (int)(seq.bpm * 10.0f + 0.5f);
    gen_prev_bpm = (uint16_t)(bpm < 200 ? 200 : bpm > 3000 ? 3000 : bpm);
    gen_prev_code = song_code;
    gen_prev_genre = song_genre;
    lock_applied = 0;
    lock_dropped = 0;
    if (lock_ok)
        lock_capture(genre);
    else
        lock_active = 0;
}
static void gen_end(int genre)
{
    (void)genre;
    mark_dirty();
    undo.next_pad = (uint16_t)(0x8000u | ((unsigned)gen_prev_genre << 12) | gen_prev_bpm);
    undo.next_code = gen_prev_code;
    undo_commit_maybe();                 /* the generate itself, one step, now */
    undo.next_pad = 0;
    undo.next_code = 0;
    lock_active = 0;
}

/* LOCK PART: capture / restore (the rules are at lock_part, above).
 * genre: 1 techno, 2 rebetiko, as song_genre. */
static void lock_sound_copy(int part, int restore)
{
    int i, n = part == PART_808 ? 192 : 16;
    uint8_t *dst = restore ? (part == PART_808 ? &proj.sound.v[T_808][0][0]
                             : part == PART_SYNTH3 ? &proj.sound.v[T_S3][0][0]
                             : &proj.sound.v[T_303][part - PART_303A][0])
                           : lock_sound;
    const uint8_t *src = restore ? lock_sound
                         : (part == PART_808 ? &proj.sound.v[T_808][0][0]
                            : part == PART_SYNTH3 ? &proj.sound.v[T_S3][0][0]
                            : &proj.sound.v[T_303][part - PART_303A][0]);
    for (i = 0; i < n; i++)
        dst[i] = src[i];
    for (i = 0; i < NPARAMS_MAX; i++)    /* its mixer voice goes with it */
        if (restore)
            proj.sound.v[T_MIX][part][i] = lock_sound[n + i];
        else
            lock_sound[n + i] = proj.sound.v[T_MIX][part][i];
}
static void lock_capture(int genre)
{
    pattern_t *p = cur_pat();
    int part = lock_part - 1;
    lock_active = 0;
    if (!lock_part)
        return;
    if (((genre == 1 || genre == 3) && !(p->komp & KOMP_TECHNO)) ||
        (genre == 2 && !(p->komp & KOMP_REBETIKO))) {
        lock_part = 0;                   /* the other genre: the lock goes, said at the end */
        lock_dropped = 1;
        return;
    }
    if (part == PART_808)
        lock_lane.drum = p->drum[0];
    else
        lock_lane.bass = p->bass[part - PART_303A];
    lock_seed = p->bass[2].gen.seed;
    /* bit7 of lock_tech_root carries REB_LONG_GREEK for Synth2 lock */
    if (pattern_is_reb_two_deck(p)) {
        lock_tech_seed = p->bass[0].gen.seed;
        lock_tech_root = (uint8_t)(p->bass[0].gen.root |
                                   (pattern_reb_303_role(p) << 4));
    } else {
        lock_tech_seed = 0;
        lock_tech_root = 255;
    }
    if (p->drum[0].rsv[0] & REB_LONG_GREEK) {
        if (lock_tech_root == 255) lock_tech_root = 0x80u;
        else lock_tech_root |= 0x80u;
    }
    lock_loop = (uint8_t)((p->drum[0].rsv[1] & 0x0Fu) |
                          ((p->drum[0].rsv[0] & 7u) << 4) |
                          (pattern_is_reb_central_sparse(p) ? 0x80u : 0u));
    /* bits4-6: world+hasapiko (hasapiko rides bit6, from rsv[0] bit2);
     * bit7: the locked melody's central-sparse phrasing (was a
     * redundant hasapiko copy, read nowhere) -- no pool cost */
    lock_swing = p->swing;
    lock_sound_copy(part, 0);
    lock_active = 1;
}
/* the root a locked pitched part keeps, or -1 (808 / no lock) */
static int lock_root(void)
{
    if (!lock_active)
        return -1;
    if (lock_part == PART_808 + 1)
        return (lock_tech_seed && lock_tech_root != 255)
                   ? (lock_tech_root & 15) : -1;
    return lock_lane.bass.gen.root <= 11 ? lock_lane.bass.gen.root : -1;
}
static void lock_restore(pattern_t *p, int genre)
{
    int part = lock_part - 1, i;
    if (!lock_active)
        return;
    if (genre == 2 && part == PART_808) {
        /* the groove derives from the melody seed: the old seed
         * back, and the new melody plays over the same groove.
         * TWO TURNTABLES: a locked 808 is the locked TECHNO deck --
         * its seed/tonic/role come back, the new Greek piece plays
         * over the same techno record. */
        if (!(lock_tech_seed && lock_tech_root != 255))
            p->bass[2].gen.seed = lock_seed; /* legacy only; two-deck new Greek seed stays */
        if (lock_tech_seed && lock_tech_root != 255) {
            p->bass[0].gen.seed = lock_tech_seed;
            p->bass[1].gen.seed = lock_tech_seed;
            p->bass[0].gen.root = (uint8_t)(lock_tech_root & 15u);
            p->bass[1].gen.root = (uint8_t)(lock_tech_root & 15u);
            p->bass[0].gen.scale = 0;
            p->bass[1].gen.scale = 0;
        }
        p->drum[0].rsv[1] = (uint8_t)((lock_loop & 0x0Fu) |
            (lock_lane.drum.rsv[1] &
             (REB_DARBUKA_RSV1 | REB_TECHNO2_RSV1)) |
            (lock_tech_seed && lock_tech_root != 255
                 ? (uint8_t)((lock_tech_root >> 4) << 6) : 0)); /* locked
            * groove keeps its identity; two-deck keeps its 303 role */
        if (!(lock_tech_seed && lock_tech_root != 255)) {
            p->drum[0].rsv[0] = (uint8_t)((p->drum[0].rsv[0] & (uint8_t)~7u) |
                                          ((lock_loop >> 4) & 7u));
            p->swing = lock_swing;
        } /* two-deck: new Greek world/swing stay */
    } else if (genre == 2) {             /* the Synth 2 melody: theme + answer back,
                                            the new seed stays, so drums/bass redraw */
        uint32_t seed = p->bass[2].gen.seed;
        for (i = 18; i < 54; i++)
            p->bass[2].step[i] = lock_lane.bass.step[i];
        p->bass[2].gen = lock_lane.bass.gen;
        p->bass[2].gen.seed = seed;
        p->drum[0].rsv[0] = (uint8_t)((p->drum[0].rsv[0] &
                                       (uint8_t)~(7u | REB_CENTRAL_SPARSE | REB_LONG_GREEK)) |
                                      ((lock_loop >> 4) & 7u) |
                                      (lock_loop & 0x80u
                                           ? REB_CENTRAL_SPARSE : 0u) |
                                      (lock_tech_root & 0x80u
                                           ? REB_LONG_GREEK : 0u));
        /* DRAFT9 locked melody keeps world+2/4 and its sparse phrasing */
    } else if (part == PART_808) {
        p->drum[0] = lock_lane.drum;
        p->swing = lock_swing;
    } else {
        /* Round 4 (ChatGPT audit): the Synth 3 lane's gen.seed is the
         * pattern-cast seed of THIS generation (set by the caller
         * before lock_restore; unused by the sequencer). A locked
         * SYNTH 3 lane must keep its notes/sound but not overwrite
         * that seed with the old track's, or the hybrid-born marker
         * recorded by cast_generated (~new seed) no longer matches
         * the lane and recall loses the generation seating. */
        uint32_t cast_seed = p->bass[3].gen.seed;
        p->bass[part - PART_303A] = lock_lane.bass;
        if (part == PART_SYNTH3)
            p->bass[3].gen.seed = cast_seed;
    }
    lock_sound_copy(part, 1);
    engine_apply_sound(&proj.sound);     /* preset first, then pots, as on load */
    /* the intro again, derived from the locked lane's stored
     * material: the sections keep the part from here. The edit
     * store starts empty (a new track), which also clears the old
     * track's section edits the restored lane's spare bytes held. */
    p->komp &= (uint8_t)~(KOMP_WINOK | KOMP_EDITSTORE);
    pattern_apply_section_phase(p, SEC_INTRO, 0, 0);
    if (genre == 2 && part == PART_808) {
        /* locked groove exact in the intro window: drum derivation
         * reads the (new) theme hash, so restore the held hits */
        memcpy(p->drum[0].hit, lock_lane.drum.hit, sizeof p->drum[0].hit);
        memcpy(p->drum[0].accent, lock_lane.drum.accent,
               sizeof p->drum[0].accent);
    }
    song_genre = 0;                      /* no longer the code's track: no code shown */
    lock_applied = 1;
    lock_active = 0;
}
/* SEL + black 1-5 on JAM */
static void lock_toggle(int part)
{
    pattern_t *p = cur_pat();
    if (lock_part == part + 1) {
        lock_part = 0;
        say("LOCK OFF", 0);
        return;
    }
    if (!(p->komp & KOMP_ARRANGE)) {
        warn("LOCK: MAKE A TRACK FIRST", 0);
        return;
    }
    if ((p->komp & KOMP_REBETIKO) && part != PART_808 && part != PART_SYNTH2) {
        warn("LOCK: 808 OR SYNTH 2 HERE", 0);
        return;
    }
    lock_part = (uint8_t)(part + 1);
    say("LOCK ", PART_N[part]);
}

static void undo_tick(void)
{
    if (perf_testing() || (ui.rec && seq.playing) || ui.btn || ui.keys || plat_ms() - ui.act_t < UNDO_QUIET ||
        (ui.frame & 3u))
        return;
    undo_commit_maybe();
}

/* a run of the project changed under the engine. The sound is NOT sent
 * pot by pot in byte order: a preset pot sits after its pots (Synth 1's
 * at index 8, Synth 2's engine/preset at 10/11), so the preset load
 * landed last and reset the engine's pots to factory values while the
 * mirror kept the user's -- sound and screen disagreed after an undo.
 * Worse, a preset-only change sends no pots at all. So flag it here and
 * do_undo re-applies the whole sound with engine_apply_sound (preset
 * first, then the pots, as on load). */
static void undo_changed(uint32_t off, uint32_t len)
{
    const uint32_t s0 = __builtin_offsetof(project_t, sound), s1 = s0 + sizeof(sound_t);
    const uint32_t p0 = __builtin_offsetof(project_t, pat);
    const uint32_t l0 = __builtin_offsetof(project_t, arr) + __builtin_offsetof(arrange_t, lane);
    uint32_t a = off + UNDO_OFF, k;
    for (k = a; k < a + len; k++) {
        if (k >= s0 && k < s1)
            undo_sound = 1;
        else if (k >= l0)
            undo_lanes = 1;
        else if (k >= p0 && k < p0 + NPAT * sizeof(pattern_t))
            undo_pat = (int8_t)((k - p0) / sizeof(pattern_t));
    }
}

/* what an undo step touched, in words: "808 P3", "SOUND", "SONG", "MOTION" */
static void undo_name(uint32_t lo, uint32_t hi, char *t)
{
    const uint32_t p0 = __builtin_offsetof(project_t, pat), a0 = __builtin_offsetof(project_t, arr),
                   l0 = a0 + __builtin_offsetof(arrange_t, lane);
    uint32_t a = lo + UNDO_OFF, b = hi + UNDO_OFF;
    if (b < p0) {
        put_s(t, "SOUND");
    } else if (a >= p0 && b < a0 && (a - p0) / sizeof(pattern_t) == (b - p0) / sizeof(pattern_t)) {
        uint32_t pi = (a - p0) / sizeof(pattern_t), x = (a - p0) % sizeof(pattern_t), y = (b - p0) % sizeof(pattern_t);
        int pa = (int)(x < __builtin_offsetof(pattern_t, bass) ? x / sizeof(dpart_t)
                       : NKIT + (x - __builtin_offsetof(pattern_t, bass)) / sizeof(bpart_t));
        int pb = (int)(y < __builtin_offsetof(pattern_t, bass) ? y / sizeof(dpart_t)
                       : NKIT + (y - __builtin_offsetof(pattern_t, bass)) / sizeof(bpart_t));
        if (pa >= NPARTS) pa = PART_SYNTH3;    /* swing/komp tail */
        if (pb >= NPARTS) pb = PART_SYNTH3;
        char *q = put_s(t, pa == pb ? PART_N[pa] : "PATTERN");
        put_i(put_s(q, " P"), (int)pi + 1);
    } else if (a >= p0 && b < a0) {
        put_s(t, "PATTERNS");
    } else if (a >= a0 && b < l0) {
        put_s(t, "SONG");
    } else if (a >= l0) {
        put_s(t, "MOTION");
    } else {
        put_s(t, "CHANGES");
    }
}

static void do_undo(int redo)
{
    uint32_t lo, hi;
    char t[24];
    int gen_step = 0;
    undo_commit_maybe();                             /* what was just done is a step too */
    undo_lanes = 0;
    undo_sound = 0;
    undo_pat = -1;
    /* a generate step carries the tempo/code of its other side in
     * the entry's pad/code (gen_begin/gen_end): offer this side's */
    {
        int bpm = (int)(seq.bpm * 10.0f + 0.5f);
        undo.swap_pad = (uint16_t)(0x8000u | ((unsigned)song_genre << 12) |
                                   (unsigned)(bpm < 200 ? 200 : bpm > 3000 ? 3000 : bpm));
        undo.swap_code = song_code;
    }
    if (!(redo ? undo_redo : undo_undo)(&undo, undo_changed, &lo, &hi)) {
        say(redo ? "NOTHING TO REDO" : "NOTHING TO UNDO", 0);
        return;
    }
    if (undo.swap_pad & 0x8000u) {                   /* a generate step: the whole track back */
        int bpm = undo.swap_pad & 0x0FFFu;
        (void)hi;
        gen_step = 1;
        if (bpm >= 200) {
            proj.set.bpm_x10 = (uint16_t)bpm;
            seq.bpm = (float)bpm / 10.0f;
        }
        song_genre = (uint8_t)((undo.swap_pad >> 12) & 3u);
        song_code = undo.swap_code;
        if (undo_pat >= 0) {
            int pi = undo_pat, part;
            pattern_t *p = &proj.pat[pi];
            if (p->komp & KOMP_ARRANGE) {
                /* the intro, derived clean from the restored stored
                 * material (its section edits kept): never the
                 * hybrid window a section change left behind */
                p->komp &= (uint8_t)~KOMP_WINOK;
                pattern_apply_section_phase(p, SEC_INTRO, 0, 0);
                for (part = PART_808; part <= PART_SYNTH3; part++)
                    seq_cue_part(&seq, part, pi);
                seq.song_on = 0;
                seq_jam_restart_intro(&seq, 0);
            }
        }
        undo_resync(&undo);                          /* the shadow follows the re-derived intro */
    }
    if (undo_sound || undo_lanes)
        engine_apply_sound(&proj.sound);             /* preset first, then pots; lanes too:
                                                      * a lane applying under the swap may
                                                      * have left a knob off its mirror value */
    if (undo_lanes)
        engine_motion_reset();
    if (ui.song_sel > song()->len)
        ui.song_sel = song()->len;
    build_pages();
    mark_dirty();
    cast_pat = (int8_t)cast_aligned();               /* pattern-cast: the undone sound is the seated one */
    cast_note_applied();
    undo_user_edit = 0;                              /* the undo itself is not a new gesture */
    cc_snapshot();                                   /* a controller's rings: the values as they are now */
    if (gen_step && song_genre) {
        put_code(t, song_code);
        say(redo ? "REDO " : "UNDO ", t);
    } else if (gen_step)
        say(redo ? "REDO TRACK" : "UNDO TRACK", 0);
    else {
        undo_name(lo, hi, t);
        say(redo ? "REDO " : "UNDO ", t);
    }
}

/* SAVE while playing waits for the stop: writing the flash stops the audio (the code and the samples
 * are read from it, and a 4 KB erase takes tens of ms) */
static uint8_t save_wait;
static uint8_t save_hold;              /* a backup over USB is reading the flash (backup.c): saves wait */
static void save_project_say(const char *done, const char *deferred)
{
    int rc;
    if (seq.playing || seq.req_stop || save_hold) {
        save_wait = 1;
        say(save_hold ? "SAVES AFTER THE BACKUP" : deferred ? deferred : "SAVES WHEN STOPPED", 0);
        return;
    }
    save_wait = 0;
    rc = project_save();
    if (rc)
        warn(rc == -7 ? "MEMORY FULL: NOT SAVED" : "SAVE FAILED", 0);
    else
        say(done ? done : "SAVED", 0);
    if (!rc)
        ui.dirty = 0;
}
static void save_project(void) { save_project_say(0, 0); }

/* ============================================================ performance === */
/* PERF: what the FM-1 measures of itself, a window a second: the clock (the core's cycle counter
 * against the 24 MHz timer), the audio load and its peak, dropouts, stall cycles (when switched on),
 * and each stage's share of the CPU (the engine times them: engine.h ENG_PROF_N). PERF TEST plays
 * three patterns of its own (the factory loop, all five parts, a dense worst case) on the factory
 * sound, 1 s to settle and 3 s measured each, and keeps the table; then it puts back the project's
 * patterns, sound, tempo, mutes, chain and song mode. The project itself is never written. */
static const char *const PT_N[3] = {"FACTORY LOOP", "ALL FIVE", "WORST+SECT"};
static pattern_t perf_bench[3] X0X_POOL;  /* PERF-only patterns live in the large pool, not the tight 96 KiB .bss. */
static uint8_t perf_jam_saved X0X_POOL;   /* the player's section/AUTO state, put back after the test */
static sound_t perf_snd X0X_POOL;   /* likewise: 1,152 B out of the tight .bss (RAM headroom) */

static void perf_window(int force)
{
    uint32_t now = plat_ms(), t = plat_ticks24(), c = plat_cycles(), f = eng_prof_frames, st[3];
    uint32_t dt = t - perf.ticks, dc = c - perf.cyc, df = f - perf.frames, sum = 0;
    float ups;
    int k;
    if (!force && now - perf.t_ms < 1000u)
        return;
    perf.t_ms = now;
    if (perf.have && df) {
        if (plat_cycles_cpu() && dt >= 240u)
            perf.mhz10 = (uint16_t)(dc / (dt / 240u));          /* cycles per (dt / 24) us, x 10 */
        ups = plat_cycles_cpu() ? (float)perf.mhz10 * (100000.0f / 44100.0f) : (float)plat_cycles_hz() / 44100.0f;
        for (k = 0; k < ENG_PROF_N; k++) {
            uint32_t d = eng_prof[k] - perf.prof[k];
            sum += d;
            perf.stage[k] = (uint16_t)((float)d * 1000.0f / ((float)df * ups) + 0.5f);
        }
        /* 808 + SYNTH 3 run on core 1 and time themselves in 24 MHz
         * ticks (0.2.26; they read 0 / wait-time before) */
        {
            float tick_ups = 24000000.0f / 44100.0f;   /* ticks per sample at 100% */
            uint32_t d0 = eng_prof_ticks[0] - perf.prof_ticks[0];
            uint32_t d1 = eng_prof_ticks[1] - perf.prof_ticks[1];
            perf.stage[PR_808] = (uint16_t)((float)d0 * 1000.0f / ((float)df * tick_ups) + 0.5f);
            perf.stage[PR_SYNTH3] = (uint16_t)((float)d1 * 1000.0f / ((float)df * tick_ups) + 0.5f);
            sum += (uint32_t)(((float)(d0 + d1)) * (ups / tick_ups));
        }
        perf.cps = plat_cycles_cpu() ? (uint16_t)(sum / df) : 0;
        perf.load = (uint8_t)plat_cpu_pct();
        perf.peak = (uint8_t)plat_cpu_peak_pct();
        if (plat_stalls(st) == 0 && dc)
            for (k = 0; k < 3; k++)
                perf.stall[k] = (uint8_t)((float)(st[k] - perf.st[k]) * 100.0f / (float)dc + 0.5f);
    } else {
        plat_cpu_peak_pct();
    }
    perf.ticks = t;
    perf.cyc = c;
    perf.frames = f;
    for (k = 0; k < ENG_PROF_N; k++)
        perf.prof[k] = eng_prof[k];
    perf.prof_ticks[0] = eng_prof_ticks[0];
    perf.prof_ticks[1] = eng_prof_ticks[1];
    if (plat_stalls(st) == 0)
        for (k = 0; k < 3; k++)
            perf.st[k] = st[k];
    perf.have = 1;
}

/* The performance patterns exercise the 808 and all four melodic parts. */
static void perf_build(void)
{
    enum { D8_BD, D8_SD, D8_LT, D8_MT, D8_HT, D8_RS, D8_CP, D8_CB, D8_CY, D8_OH, D8_CH };
    int i;
    for (i = 0; i < 3; i++) {
        pattern_t *p = &perf_bench[i];
        dpart_t *d = &p->drum[0];
        pattern_init(p, 0x3B0u + 977u * (uint32_t)i, 0x5A1u + 613u * (uint32_t)i);
        if (i == 2) {
            /* WORST+SECT: a real techno-rebetiko arrangement
             * (KOMP_REBETIKO|KOMP_ARRANGE, zeibekiko window, stored
             * THEME/ANSWER), not a hand-densified loop: the measure
             * calls real section changes at bar lines (perf_test_tick),
             * so the edit_capture + section derivation burst the
             * device hit in a rebetiko build is inside the measured
             * peak, kompania and all. The dense drum overlay below
             * lands on the intro window; the tick marks the window
             * dirty before each call, as a player's edit would, so
             * capture really runs instead of being skipped clean. */
            pattern_generate_rebetiko(p, 2, 6, 0xC0FFEE11u, 0, 0);
        } else {
            tb3po_generate(&p->bass[0]);
            if (i) tb3po_generate(&p->bass[1]);
            if (i) tb3po_generate(&p->bass[3]);   /* Synth 3 sounds in ALL FIVE */
        }
        d->hit[D8_BD][0] = 0x1111u;
        d->hit[D8_CP][0] = 0x1010u;
        d->hit[D8_OH][0] = 0x4444u;
        d->accent[0] = 0x0101u;
        if (i >= 1) {
            d->hit[D8_CH][0] = 0x1111u;
            d->hit[D8_CB][0] = 0x0808u;
        }
        if (i == 2) {
            /* dense overlay on the generated intro window (the
             * arrangement and kompania come from the generation
             * above; sound/extras in perf_test_tick) */
            d->hit[D8_SD][0] = 0x1010u;
            d->hit[D8_CH][0] = 0xFFFFu;
            d->hit[D8_CY][0] = 0x0101u;
            d->hit[D8_LT][0] = 0x8080u;
            d->accent[0] = 0x1111u;
        }
    }
}


static void perf_worst_off(void)
{
    if (!perf.worst_on)
        return;
    perf.worst_on = 0;
    seq.perf16 = 0;
    engine_oneshot_key(6, 0);
    engine_oneshot_key(11, 0);
}
static void perf_restore(void)
{
    int p;
    perf_worst_off();
    seq.pat = perf.pat;
    for (p = 0; p < NPARTS; p++) {
        seq.ppat[p] = perf.ppat[p];
        seq.pcue[p] = 0xFF;
    }
    seq.mute = perf.mute;
    seq.pat_mute = proj.set.pat_mute;
    seq.song_on = perf.song_on;
    seq_chain(&seq, perf.ca, perf.cb);
    seq.bpm = perf.bpm;
    seq.jam = perf_jam_saved;           /* section/AUTO as the player left it (stopped here) */
    engine_apply_sound(&proj.sound);
    engine_motion_enable(1);
    engine_guard_enable(1);
}

static void perf_test_start(void)
{
    int p;
    if (perf.test >= 0 && perf.phase != 4)
        return;
    perf.pat = seq.pat;
    for (p = 0; p < NPARTS; p++)
        perf.ppat[p] = seq.ppat[p];
    perf.mute = seq.mute;
    perf.song_on = seq.song_on;
    perf.ca = seq.chain_a;
    perf.cb = seq.chain_b;
    perf.bpm = seq.bpm;
    perf_jam_saved = seq.jam;
    perf_build();
    if (seq.playing)
        seq_stop(&seq);
    perf.test = 0;
    perf.phase = 0;
    for (p = 0; p < 3; p++) {
        perf.res_load[p] = perf.res_cps[p] = perf.res_peak[p] = 0;
        perf.res_synth1[p] = perf.res_synth2[p] = 0;
    }
}

static void perf_test_abort(void)
{
    seq_stop(&seq);
    perf.phase = 3;
    perf.test = 0;
    say("PERF TEST STOPPED", 0);
}

/* the test, one step a frame (the main loop): the transport changes take a block to land */
static void perf_test_tick(void)
{
    uint32_t now = plat_ms();
    int p;
    if (perf.test < 0 || perf.phase == 4)
        return;
    switch (perf.phase) {
    case 0:                                           /* stopped: swap in the test's patterns and sound */
        if (seq.playing || seq.req_stop)              /* (a pending stop would cancel the start below) */
            return;
        for (p = 0; p < NPARTS; p++) {
            seq.ppat[p] = 0;
            seq.pcue[p] = 0xFF;
        }
        seq.pat = perf_bench;
        seq.pat_mute = 0;                 /* the bench patterns have no mixer of their own */
        seq.mute = 0;
        seq.song_on = 0;
        seq_chain(&seq, 0, 0);
        seq.bpm = 125.0f;
        engine_sound_defaults(&perf_snd);
        engine_apply_sound(&perf_snd);
        engine_motion_enable(0);
        engine_guard_enable(0);
            seq_start(&seq);
        perf.phase = 1;
        perf.test_t0 = now;
        break;
    case 1:                                           /* settle on the scenario's pattern */
        if (perf.test == 2 && !perf.worst_on) {
            /* WORST CASE extras (0.2.26): pluck + kompania, SYNTH 3
             * TECHNO PAD, every DJ filter off centre, a six-effect PERF16
             * stack and two held one-shots -- the dense-AUTO-plus-
             * performance load that distorted on the real device.
             * (The mirror is main-loop work, not audio; it is not in
             * this test -- see CPU-OVERLOAD-NOTES.) */
            int pp;
            perf.worst_on = 1;
            perf_snd.v[T_303][2][SYNTHVA_NPARAMS] = 2;        /* PLUCK */
            perf_snd.v[T_303][2][SYNTHVA_NPARAMS + 1] = 0;    /* Bouzouki */
            perf_snd.v[T_303][2][12] = 100;                   /* Komp Lev */
            perf_snd.v[T_303][2][13] = 0;                     /* Kithara */
            perf_snd.v[T_303][2][14] = 96;                    /* Chop Dens */
            perf_snd.v[T_303][2][15] = 40;                    /* Komp Damp */
            perf_snd.v[T_S3][0][0] = 1;                       /* TECHNO PAD */
            for (pp = 0; pp < NPARTS; pp++)
                perf_snd.v[T_MIX][pp][MX_FILTER] = (uint8_t)(pp & 1 ? 95 : 30);
            engine_apply_sound(&perf_snd);
            seq.perf16 = FX16_PHASER | FX16_CHORUS | FX16_FLANGE |
                         FX16_SHIMMER | FX16_DRIVE | FX16_TREMOLO;
            engine_oneshot_key(6, 1);                         /* ARP hold (dense loop) */
            engine_oneshot_key(11, 1);                        /* OCTARP hold (dense loop) */
        }
        if (!seq.playing && now - perf.test_t0 > 200u) {
            perf_test_abort();
            return;
        }
        if (now - perf.test_t0 >= 1000u && seq.ppat[PART_808] == perf.test) {
            perf_window(1);
            perf.phase = 2;
            perf.test_t0 = now;
        }
        break;
    case 2:                                           /* measure 3 s */
        if (!seq.playing) {
            perf_test_abort();
            return;
        }
        if (perf.test == 2 && seq.ppat[PART_808] == 2 &&
            seq_jam_pending(&seq) < 0) {
            /* WORST+SECT: queue the next section; it lands at the
             * next bar line (<= one zeibekiko bar, inside the 3 s
             * measure), running the real transition -- edit_capture
             * of the dirty window, then the section derivation --
             * in the audio path being measured. */
            pattern_window_mark_dirty(&perf_bench[2]);
            seq_jam_call(&seq, (seq_jam_section(&seq) + 1) & 3);
        }
        if (now - perf.test_t0 >= 3000u) {
            int k;
            uint32_t sum = 0;
            perf_window(1);
            for (k = 0; k < ENG_PROF_N; k++)
                sum += perf.stage[k];
            {
                /* the load that drops out is the busiest core's:
                 * core 1 = 808 + SYNTH 3, core 0 = everything else */
                uint32_t core1 = (uint32_t)perf.stage[PR_808] + perf.stage[PR_SYNTH3];
                uint32_t core0 = sum - core1;
                perf.res_load[perf.test] = (uint16_t)(core0 > core1 ? core0 : core1);
            }
            perf.res_peak[perf.test] = perf.peak;
            perf.res_cps[perf.test] = perf.cps;
            perf.res_synth1[perf.test] = perf.stage[PR_303B];
            perf.res_synth2[perf.test] = perf.stage[PR_SYNTH2];
            if (++perf.test < 3) {
                seq_cue(&seq, perf.test);
                perf.phase = 1;
                perf.test_t0 = now;
            } else {
                seq_stop(&seq);
                perf.phase = 3;
            }
        }
        break;
    default:                                          /* put everything back once stopped */
        if (seq.playing || seq.req_stop)
            return;
        perf_restore();
        perf.phase = 4;
        if (perf.test == 3) {
            perf.test = PT_DONE;
            say("PERF TEST DONE", 0);
        } else {
            perf.test = PT_IDLE;
        }
        break;
    }
}

static void set_view(int v);
static void perf_apply_fx(void);
static void rebetiko_generate(int auto_mode);  /* OCT+ on the REBETIKO page (0), JAM white 15 AUTO (1) */
static void techno_generate(void);      /* JAM white 14: a whole techno track, AUTO, playing */
static void breakbeat_generate(void);   /* JAM white 16: breakbeat/industrial + E-Guitar */
static void breakbeat_generate_code(uint16_t code);
static void perf_jam_toggle(int w, int down); /* JAM FX: tap once = latch on/off, hold = momentary */
static void techno_generate_code(uint16_t code);
static void rebetiko_generate_code(uint16_t code);
static void jam_intro_start(const char *what);  /* PLAY the intro loop, for the one-press tracks */

static void run_action(int act, int arg)
{
    char t[48], *q;                    /* ABOUT: "CAMEL GROOVE " + version + "  MEM " + pct + "%  CPU " + pct + "%" is ~44 bytes */
    switch (act) {
    case ACT_SAVE: save_project(); break;
    case ACT_CLEAR_PART:
        clear_part(pat_of(arg), arg);
        clear_lanes(seq.ppat[arg], arg);
        proj.set.pat_mute[seq.ppat[arg]] &= (uint16_t)~(1u << arg);
        if (arg == PART_808)
            proj.set.pat_mute[seq.ppat[arg]] &= (uint16_t)((1u << NPARTS) - 1u);
        seq_apply_pat_mutes(&seq);
        mark_dirty();
        say("CLEARED ", PART_N[arg]);
        break;
    case ACT_CLEAR_PAT: {
        int i;
        for (i = 0; i < NPARTS; i++) {
            clear_part(pat_of(i), i);
            clear_lanes(seq.ppat[i], i);
            proj.set.pat_mute[seq.ppat[i]] &= (uint16_t)~(1u << i);
        }
        proj.set.pat_mute[seq.ppat[PART_808]] &= (uint16_t)((1u << NPARTS) - 1u);
        for (i = 0; i < 4; i++)       /* pattern-cast overrides go with the pattern */
            pat_cast_ovr[seq.ppat[PART_808]][i] = 0;
        pat_cast_seed[seq.ppat[PART_808]] = 0;
        seq_apply_pat_mutes(&seq);
        mark_dirty();
        say("PATTERN CLEARED", 0);
        break;
    }
    case ACT_COPY: {                                  /* arg: the pattern to paste onto (all five parts, */
        int dst = arg & 0xFF, i, rc = 0;              /* each as it plays now) */
        for (i = 0; i < NPARTS; i++)
            if (seq.ppat[i] != dst)
                rc |= copy_part(dst, seq.ppat[i], i);
        if (seq.ppat[PART_808] != dst) {              /* 0.2.43: the arrangement goes with the parts */
            proj.pat[dst].komp = proj.pat[seq.ppat[PART_808]].komp;
            proj.pat[dst].rsv[0] = proj.pat[seq.ppat[PART_808]].rsv[0];
            proj.pat[dst].rsv[1] = proj.pat[seq.ppat[PART_808]].rsv[1];
            for (i = 0; i < 4; i++)   /* pattern-cast overrides go with the copy */
                pat_cast_ovr[dst][i] = pat_cast_ovr[seq.ppat[PART_808]][i];
            pat_cast_seed[dst] = pat_cast_seed[seq.ppat[PART_808]];
            proj.set.pat_mute[dst] =          /* and its mixer: the channels as they play now */
                (uint16_t)((seq.vmute & ((1u << NDRUM) - 1u)) << NPARTS);
            for (i = 0; i < NPARTS; i++)
                if (part_muted(i))
                    proj.set.pat_mute[dst] |= (uint16_t)(1u << i);
        }
        mark_dirty();
        q = put_i(put_s(t, "P"), seq.ppat[PART_808] + 1);
        put_i(put_s(q, " PASTED TO P"), dst + 1);
        if (rc)
            warn("MOTION FULL: NOT ALL PASTED", 0);
        else
            say(t, 0);
        break;
    }
    case ACT_SONG_INS:
    case ACT_SONG_DEL: {
        song_t *sg = song();
        int k = ui.song_sel, i;
        if (k >= sg->len)
            break;
        if (act == ACT_SONG_INS && sg->len < NSONG) {
            for (i = sg->len; i > k; i--)
                sg->bar[i] = sg->bar[i - 1];
            sg->len++;
        } else if (act == ACT_SONG_DEL) {
            for (i = k; i + 1 < sg->len; i++)
                sg->bar[i] = sg->bar[i + 1];
            sg->len--;
        }
        mark_dirty();
        say(act == ACT_SONG_INS ? "BAR INSERTED" : "BAR DELETED", 0);
        break;
    }
    case ACT_SONG_CLR:
        song()->len = 0;
        ui.song_sel = 0;
        mark_dirty();
        say("SONG CLEARED", 0);
        break;
    case ACT_RESET:
        project_defaults();
        cast_pat = (int8_t)cast_aligned();
        cast_note_applied();
        engine_apply_sound(&proj.sound);
            palette_set(proj.set.palette);
        mark_dirty();
        cc_snapshot();
        say("FACTORY SOUND + PATTERNS", 0);
        break;
    case ACT_SONG_BARS:
        ui.overlay = O_NONE;
        set_view(V_SONG);
        say("SONG BARS", 0);
        break;
    case ACT_PERF:
        set_view(V_PERF);
        break;
    case ACT_PERF_TEST:
        ui.overlay = O_NONE;                          /* the table is under the list */
        perf_test_start();
        say("PERF TEST: 15 SECONDS", 0);
        break;
    case ACT_REBETIKO:                       /* the answer was yes: the song, 303A line and all */
        rebetiko_generate(arg);              /* arg 1: the JAM page's REBETIKO AUTO key */
        if (arg)
            jam_intro_start("TECHNO REBETIKO INTRO");
        mark_dirty();
        break;
    case ACT_TECHNO:                         /* the answer was yes: clear it for the track */
        techno_generate();
        mark_dirty();
        break;
    case ACT_BREAK:
        breakbeat_generate();
        mark_dirty();
        break;
    case ACT_ABOUT:
        q = put_s(t, "CAMEL GROOVE " X0X_VERSION "  MEM ");
        q = put_s(put_i(q, project_mem_pct()), "%  CPU ");
        put_s(put_i(q, (int)plat_cpu_pct()), "%");
        say(t, 0);
        break;
    default: break;
    }
}

/* ===================================================================== input === */
/* knob acceleration by speed: a slow turn is one step a detent (fine detail), a quick one up to 8,
 * so a fast half turn sweeps 0-127. Several detents in one read are a fast turn too. Small ranges
 * stay gentler; switches and lists never get here (turn_ref steps them one at a time). */
static uint8_t accel_off;              /* the host simulator's "spin": exact steps */
static int32_t accel(int role, int32_t s, int range)
{
    uint32_t now = plat_ms(), dt = now - ui.enc_t[role], a = (uint32_t)(s < 0 ? -s : s), m;
    ui.enc_t[role] = now;
    if (!a)
        return s;
    if (a > 1)
        dt /= a;                                      /* per detent */
    ui.enc_run[role] = (uint8_t)(dt < 60u ? (ui.enc_run[role] + a > 255u ? 255u : ui.enc_run[role] + a) : a);
    if (range <= 24 || accel_off || ui.enc_run[role] < 4u)
        return s;                                     /* a few clicks, however quick: one each */
    m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
    if (range < 100 && m > 3u)
        m = 3u;
    if (range > 150 && m > 1u)
        m *= 2u;                                      /* tempo and the other wide ones, when quick */
    return s * (int32_t)m;
}

static void set_view(int v)
{
    int was_perf = perf_fx_page() || home_808mix_page();      /* leaving the PERFX page with a key held: the */
    int old_view = ui.view;             /* effects must not stick (perf_key only clears on release) */
    if (v != ui.view)
        ui.prev_view = ui.view;
    ui.view = (uint8_t)v;
    ui.held_step = -1;
    ui.hold_step = -1;
    ui.overlay = O_NONE;
    if (was_perf && v != old_view)
        perf_clear();
    build_pages();
}

/* a sound knob turned: record its lane (REC, playing), or let the knob win over the lane for a pass */
static void motion_touch(pref_t r)
{
    int part, k;
    if (r.kind != R_ENG || !seq.playing)
        return;
    part = engine_motion_part(r.a, r.b);
    k = motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c);
    if (ui.rec) {
        if (k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c)) < 0) {
            warn("MOTION FULL", 0);
            return;
        }
        engine_motion_rec(k);
    } else if (k >= 0) {
        engine_motion_hold(k);
    }
}

/* SAVE held + a sound knob: forget its motion in this pattern */
static void motion_forget(pref_t r)
{
    int part, k;
    if (r.kind != R_ENG)
        return;
    part = engine_motion_part(r.a, r.b);
    k = motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c);
    if (k < 0) {
        warn("NO MOTION ON ", pref_name(r));
        return;
    }
    motion_clear(proj.arr.lane, k);
    engine_set(r.a, r.b, r.c, proj.sound.v[r.a][r.b][r.c]);
    mark_dirty();
    say("MOTION CLEARED: ", pref_name(r));
}

/* what a knob's lane plays now in this pattern, -1 none (the knob strip draws it) */
static int motion_now(pref_t r)
{
    int part;
    if (r.kind != R_ENG)
        return -1;
    part = engine_motion_part(r.a, r.b);
    return engine_motion_value(motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c));
}
static int has_motion(pref_t r)
{
    int part;
    if (r.kind != R_ENG)
        return 0;
    part = engine_motion_part(r.a, r.b);
    return motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c) >= 0;
}

/* p-locks: on EDIT, a step held (one already there: a tap still toggles it) and a sound knob turned
 * give that step its own value, one step of the knob's lane (motion.h: the other steps keep the knob's) */
static int lock_step(void)
{
    if (ui.view != V_PART || ui.overlay != O_NONE)
        return -1;
    if (is_303())
        return ui.rec ? -1 : ui.held_step;
    return is_drum() ? ui.hold_step : -1;
}
static int lockable(pref_t r) { return r.kind == R_ENG && engine_motion_part(r.a, r.b) == ui.part; }
static int lock_of(pref_t r, int s)                  /* step s's own value of r, -1 none */
{
    int k;
    if (s < 0 || !lockable(r))
        return -1;
    k = motion_find(proj.arr.lane, seq.ppat[ui.part], ui.part, r.a, r.b, r.c);
    return k >= 0 && proj.arr.lane[k].val[s] != MOT_NONE ? proj.arr.lane[k].val[s] : -1;
}
static void lock_turn(pref_t r, int e, int role)
{
    int s = lock_step(), part = ui.part, k, cur, nv;
    const x0x_param_t *d = pref_desc(r);
    lane_t *l;
    if (!d)
        return;
    if (!lockable(r)) {
        warn("NO P-LOCK: ", caps_of(pref_name(r)));
        return;
    }
    if (is_303()) {
        ui.step_edited = 1;
        if (bstep_gate(&cur_pat()->bass[bidx()].step[s]) == G_REST)
            cur_pat()->bass[bidx()].step[s].flags = G_NOTE;  /* v20: hold+knob edits, not deletes */
    } else if (!sm_get(cur_pat()->drum[ui.part].hit[ui.sel[ui.part]], s))
        sm_flip(cur_pat()->drum[ui.part].hit[ui.sel[ui.part]], s);                           /* its release keeps the step */
    else
        ui.hold_used = 1;
    k = motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c);
    if (ui.btn & (1u << B_SAVE)) {                    /* SAVE + the knob: the step's lock goes */
        int j, any = 0;
        ui.btn_used |= 1u << B_SAVE;
        if (k < 0 || proj.arr.lane[k].val[s] == MOT_NONE)
            return;
        l = &proj.arr.lane[k];
        l->val[s] = MOT_NONE;
        for (j = 0; j < NSTEPS; j++)
            any |= l->val[j] != MOT_NONE;
        if (!any)
            motion_clear(proj.arr.lane, k);
        if (!seq.playing || !any)         /* lane gone: the knob back now, playing
                                           * or not (else it stuck at the lane's
                                           * value; motion.c also releases it) */
            engine_set(r.a, r.b, r.c, proj.sound.v[r.a][r.b][r.c]);
        mark_dirty();
        say("P-LOCK CLEARED: ", caps_of(pref_name(r)));
        return;
    }
    if (k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c)) < 0) {
        warn("MOTION FULL", 0);
        return;
    }
    l = &proj.arr.lane[k];
    cur = l->val[s] != MOT_NONE ? l->val[s] : proj.sound.v[r.a][r.b][r.c];
    e = d->names || d->max < 24 ? (e > 0 ? 1 : -1) : accel(role, e, d->max);
    nv = cur + e;
    nv = nv < 0 ? 0 : nv > d->max ? d->max : nv;
    l->val[s] = (uint8_t)nv;
    if (!seq.playing)                                 /* stopped: heard at once, until the step is let go */
        engine_set(r.a, r.b, r.c, nv);
    mark_dirty();
    ui.touched = (int8_t)(role - EN_K1);
    ui.touch_until = plat_ms() + 900u;
}
static void lock_release(void)                        /* the held step let go: stopped, the knobs' own back */
{
    int i;
    if (seq.playing)
        return;
    for (i = 0; i < 4; i++) {
        pref_t r = pg.r[cur_page()][i];
        if (lockable(r))
            engine_set(r.a, r.b, r.c, proj.sound.v[r.a][r.b][r.c]);
    }
}
/* probability: SEQ or EDIT, a step held, SELECT sets its chance (5..100 %, a T_PROB lane: motion.h's
 * MOT_NONE = always). Drums: the selected track's step; a melodic lane: the step */
static int held_any_step(void)
{
    if (!steps_view() || ui.overlay != O_NONE)
        return -1;
    if (is_303())
        return ui.rec ? -1 : ui.held_step;
    return is_drum() ? ui.hold_step : -1;
}
static void prob_turn(int e)
{
    int s = held_any_step(), part = ui.part, v = part << 4 | (is_drum() ? ui.sel[part] : 0), k, nv, j, any = 0;
    char t[24], *q;
    lane_t *l;
    if (is_303()) {
        ui.step_edited = 1;
        if (bstep_gate(&cur_pat()->bass[bidx()].step[s]) == G_REST)
            cur_pat()->bass[bidx()].step[s].flags = G_NOTE;  /* v20: hold+knob edits, not deletes */
    } else if (!sm_get(cur_pat()->drum[ui.part].hit[ui.sel[ui.part]], s))
        sm_flip(cur_pat()->drum[ui.part].hit[ui.sel[ui.part]], s);
    else
        ui.hold_used = 1;
    k = motion_find(proj.arr.lane, seq.ppat[part], part, T_PROB, v, 0);
    nv = k >= 0 && proj.arr.lane[k].val[s] != MOT_NONE ? proj.arr.lane[k].val[s] : 100;
    {   /* one line, turned down from 100 %: 95 .. 5 %, then 1:2 2:2 1:3 .. 8:8 */
        int pos = nv > 100 ? 20 + nv - PROB_COND : (100 - nv) / 5;
        pos += e > 0 ? -1 : 1;
        pos = pos < 0 ? 0 : pos > 19 + PROB_NCOND ? 19 + PROB_NCOND : pos;
        nv = pos < 20 ? 100 - 5 * pos : PROB_COND + pos - 20;
    }
    if (nv != 100 && k < 0 && (k = motion_alloc(proj.arr.lane, seq.ppat[part], part, T_PROB, v, 0)) < 0) {
        warn("MOTION FULL", 0);
        return;
    }
    if (k >= 0) {
        l = &proj.arr.lane[k];
        l->val[s] = (uint8_t)(nv != 100 ? nv : (int)MOT_NONE);
        for (j = 0; j < NSTEPS; j++)
            any |= l->val[j] != MOT_NONE;
        if (!any)
            motion_clear(proj.arr.lane, k);
    }
    mark_dirty();
    q = put_s(put_i(put_s(t, "STEP "), s + 1), ": ");
    if (nv > 100) {
        int a, b;
        prob_cond(nv - PROB_COND, &a, &b);
        put_i(put_s(put_i(q, a), ":"), b);
    } else
        put_s(put_i(q, nv), "%");
    say(t, 0);
}

/* the 16 steps on the keys that have values of their own (p-locks, recorded motion) for part's lanes
 * of target t (-1: any), voice v (-1: any) */
static uint32_t lock_marks(int t, int v, int base)
{
    uint32_t m = 0;
    int k, c;
    for (k = 0; k < NLANE; k++) {
        const lane_t *l = &proj.arr.lane[k];
        if (!l->used || l->part != ui.part || l->pat != seq.ppat[ui.part] || (t >= 0 && l->t != t) ||
            (v >= 0 && l->v != v))
            continue;
        for (c = 0; c < 16; c++)
            if (base + c < NSTEPS && l->val[base + c] != MOT_NONE)
                m |= 1u << c;
    }
    return m;
}

/* v20: SYNTH 3 preset/filter and SYNTH 2 (Prodigy) engine/preset/body
 * knobs are GLOBAL, never a p-lock or a motion lane: Jiannis turned the
 * preset, heard it on a key/preview, but the playing pattern kept the
 * old sound -- a recorded lane (or a held step's p-lock) was rewriting
 * the value back every step. Turning one clears its lane in this
 * pattern (and the recalled knobs' lanes on a preset change), so the
 * pattern follows the knob from that moment on. */
static int synth_global_knob(pref_t r)
{
    return r.kind == R_ENG && ((r.a == T_S3 && r.c <= S3_MOD) ||
        (r.a == T_303 && r.b == 2 && (r.c <= 4 ||
         r.c == SYNTHVA_NPARAMS || r.c == SYNTHVA_NPARAMS + 1)) ||
        (r.a == T_MIX && (r.b == PART_SYNTH2 || r.b == PART_SYNTH3) &&
         r.c == MX_FILTER));
}
static void synth_knob_clear_lanes(pref_t r)
{
    int part = engine_motion_part(r.a, r.b), k, i;
    k = motion_find(proj.arr.lane, seq.ppat[part], part, r.a, r.b, r.c);
    if (k >= 0)
        motion_clear(proj.arr.lane, k);
    if (r.a == T_S3 && r.c == S3_PRESET)
        for (i = S3_CUTOFF; i <= S3_MOD; i++) {
            k = motion_find(proj.arr.lane, seq.ppat[part], part, T_S3, 0, i);
            if (k >= 0)
                motion_clear(proj.arr.lane, k);
        }
    if (r.a == T_303 && r.b == 2 && r.c >= SYNTHVA_NPARAMS)
        for (i = 0; i <= 4; i++) {
            k = motion_find(proj.arr.lane, seq.ppat[part], part, T_303, 2, i);
            if (k >= 0)
                motion_clear(proj.arr.lane, k);
        }
}
static void turn_ref(pref_t r, int e, int knob)
{
    const x0x_param_t *d = pref_desc(r);
    if (!d || r.kind == R_ACT)
        return;
    if (d->names || d->max < 24)
        e = e > 0 ? 1 : -1;                          /* a switch: one detent, one position */
    else
        e = accel(knob, e, d->max);
    if (synth_global_knob(r))
        synth_knob_clear_lanes(r);
    cc_hand = 1;
    pref_set(r, pref_get(r) + e);
    cc_hand = 0;
    if (!synth_global_knob(r))
        motion_touch(r);
    /* KOMPANIA page: hear the knob at once. The accompaniment otherwise
     * only speaks on the next chop of a playing rebetiko song, so turning
     * these knobs could seem to do nothing at all. Instrument previews
     * every change; level/damp are throttled so a sweep is a few chops,
     * not a machine gun. (Density is rhythm: it shows in the song.) */
    /* v20: SYNTH 3 preset/filter and SYNTH 2 (Prodigy) engine/preset/
     * filter knobs preview one note at once, so the turn is heard even
     * where the lane is sparse/quiet. Preset/engine turns preview every
     * change; continuous filter turns are throttled. Nothing is locked:
     * the generator cast only seats a track when it is generated. */
    if (r.kind == R_ENG && ((r.a == T_S3 && r.c <= S3_MOD) ||
        (r.a == T_303 && r.b == 2 && (r.c == SYNTHVA_NPARAMS ||
         r.c == SYNTHVA_NPARAMS + 1 || r.c <= 4)) ||
        (r.a == T_MIX && r.b == PART_SYNTH2 && r.c == MX_FILTER))) {
        static uint32_t last_prev;
        uint32_t now = plat_ms();
        int preset_turn = (r.a == T_S3 && r.c == S3_PRESET) ||
                          (r.a == T_303 && r.c >= SYNTHVA_NPARAMS);
        if (preset_turn || now - last_prev >= 300u) {
            last_prev = now;
            engine_preview_note(r.a == T_S3 ? 3 : 2);
        }
    }
    if (komp_page() && r.kind == R_ENG && r.a == T_303 && r.b == 2 &&
        r.c >= 12 && r.c <= 15 && r.c != 14) {
        static uint32_t last_preview;
        uint32_t now = plat_ms();
        if (r.c == 13 || now - last_preview >= 300u) {
            last_preview = now;
            engine_kompania_preview();
        }
    }
}

static int rec_step(int track) { return eng_step[track]; }

static void drum_key(int v, int down)
{
    int k = ui.part;
    if (!down)
        return;
    ui.sel[k] = (uint8_t)v;
    build_pages();
    /* KEY SOUND STOPPED (the default): while the pattern plays a black key only selects its track,
     * so choosing one to edit does not add a hit to the groove; stopped, it plays it, and with REC
     * on it always does (that is how drums are recorded) */
    if (proj.set.keysound || !seq.playing || ui.rec)
        engine_drum(k, v, (ui.btn & (1u << B_ENV)) ? 1.0f : 0.75f);
    if (ui.btn & (1u << B_ENV))
        ui.btn_used |= 1u << B_ENV;
    if (ui.rec && seq.playing) {
        int s = rec_step(TRK_DRUM + k);
        sm_set(cur_pat()->drum[k].hit[v], s);
        if (ui.btn & (1u << B_ENV))
            sm_set(cur_pat()->drum[k].accent, s);
        mark_dirty();
    }
}

#define STEP_TAP_MS 300u
static uint32_t key_tap_ms;                            /* the key event's key: held this long (plat_key_tap_ms) */
/* a white key: a step. v20: the press toggles it AT ONCE, on or off --
 * the old tap-off-on-quick-release read as dead in the emulator, where
 * a click is not reliably under STEP_TAP_MS (Jiannis: steps do not
 * change when I press). Holding the step and turning a knob still
 * edits it: lock_turn puts the step back on first. */
static void drum_step(int white, int down)
{
    int k = ui.part, s = ui.spage * 16 + white;
    dpart_t *d = &cur_pat()->drum[k];
    uint32_t *bits = d->hit[ui.sel[k]];
    if (s >= NSTEPS)
        return;
    if (!down) {
        if (ui.hold_step == s) {
            if (ui.hold_used)
                lock_release();
            ui.hold_step = -1;
        }
        return;
    }
    if (ui.btn & (1u << B_ENV)) {
        sm_flip(d->accent, s);
        ui.btn_used |= 1u << B_ENV;
        mark_dirty();
        sp_step(s, 1);
        return;
    }
    ui.hold_step = (int8_t)s;
    ui.hold_used = 0;
    ui.hold_created = !sm_get(bits, s);
    sm_flip(bits, s);                    /* v20: toggle on the press itself */
    mark_dirty();
    sp_step(s, 0);
}

static int kbd_note(int k) { return 41 + k + 12 * ui.oct; }

static void bass_write(int b, int note, int gate)
{
    bpart_t *bp = &cur_pat()->bass[b];
    int len = bp->len ? bp->len : 16, w = ui.wpos[b] % len;
    uint8_t f = (uint8_t)gate;
    if (gate == G_NOTE) {
        if (ui.btn & (1u << B_ENV)) {
            f |= BS_ACCENT;
            ui.btn_used |= 1u << B_ENV;
        }
        if (ui.btn & (1u << B_LFO)) {
            f |= BS_SLIDE;
            ui.btn_used |= 1u << B_LFO;
        }
        bp->step[w].note = (uint8_t)note;
    }
    bp->step[w].flags = f;
    ui.wpos[b] = (uint8_t)((w + 1) % len);
    mark_dirty();
}

static void bass_kbd(int key, int down)
{
    int b = bidx(), n = kbd_note(key);
    if (down) {
        engine_bass_on(b, n, (ui.btn & (1u << B_ENV)) != 0, kbd_held_note[b] != 0);
        preview_on(b);
        preview_key[b] = (uint8_t)(key + 1);
        kbd_held_note[b] = (uint8_t)n;
        if (ui.rec && !seq.playing) {
            bass_write(b, n, G_NOTE);
        } else if (ui.rec && seq.playing) {
            bpart_t *bp = &cur_pat()->bass[b];
            int s = rec_step(TRK_BASS0 + b);
            bp->step[s].note = (uint8_t)n;
            bp->step[s].flags = (uint8_t)(G_NOTE | ((ui.btn & (1u << B_ENV)) ? BS_ACCENT : 0));
            mark_dirty();
        }
    } else if (preview_key[b] == (uint8_t)(key + 1)) {   /* by key, not note (octave) */
        engine_bass_off(b);
        preview_off(b);
        preview_key[b] = 0;
        kbd_held_note[b] = 0;
    }
}

/* an edit sounds as the drum keys do (KEY SOUND): while stopped or recording, or always */
static int key_sounds(void) { return proj.set.keysound || !seq.playing || ui.rec; }
static void bass_step_key(int white, int down)
{
    int b = bidx(), s = ui.spage * 16 + white;
    bpart_t *bp = &cur_pat()->bass[b];
    if (s >= NSTEPS)
        return;
    if (down) {                                       /* an empty step is on at once: hold it to edit it */
        ui.held_step = (int8_t)s;
        ui.step_edited = 0;
        ui.step_created = bstep_gate(&bp->step[s]) == G_REST;
        bp->step[s].flags = ui.step_created ? G_NOTE : G_REST;  /* v20: toggle on the press */
        mark_dirty();
        sp_step(s, 0);
        ui.step_preview = key_sounds();               /* as the drum keys */
        if (ui.step_preview) {
            engine_bass_on(b, bp->step[s].note + bp->transpose - 24, (bp->step[s].flags & BS_ACCENT) != 0, 0);
            preview_on(b);
        }
    } else if (ui.held_step == s) {
        if (ui.step_preview) {
            engine_bass_off(b);
            preview_off(b);
        }
        if (ui.step_edited && lock_step() >= 0)
            lock_release();
        ui.step_preview = 0;
        ui.held_step = -1;
    }
}

static int all_on(int w)                               /* every part plays pattern w */
{
    int p;
    for (p = 0; p < NPARTS; p++)
        if (seq.ppat[p] != w)
            return 0;
    return 1;
}

static const uint32_t MUTE_MASK[NPARTS] = {(1u << NDRUM) - 1u, 1u << MUTE_BASS0,
                                           1u << (MUTE_BASS0 + 1), 1u << (MUTE_BASS0 + 2),
                                           1u << (MUTE_BASS0 + 3)};
static int part_muted(int p) { return (seq.mute & MUTE_MASK[p]) == MUTE_MASK[p]; }

static int perf_testing(void) { return perf.test >= 0 && perf.phase != 4; }

/* Why the kompania will or will not speak in playback, in one short line for
 * the KOMPANIA footer (and the screen reader). The preview chop is deliberately
 * unconditional, so without this the page could seem alive while playback was
 * silent: a non-rebetiko pattern, Level 0, a muted Synth 2, or -- the trap
 * behind the 0.2.8 report -- the parts playing different patterns, so the
 * generated song's melody lane is not the one Synth 2 is playing. */
enum { KOMP_ST_NOT_REBETIKO, KOMP_ST_READY, KOMP_ST_ON, KOMP_ST_LEVEL0,
       KOMP_ST_MUTED, KOMP_ST_OTHER_PATTERN };
static int kompania_status(void)
{
    const pattern_t *mel = pat_of(PART_SYNTH2), *drums = pat_of(PART_808);
    if (!proj.sound.v[T_303][2][12])
        return KOMP_ST_LEVEL0;
    if (part_muted(PART_SYNTH2))
        return KOMP_ST_MUTED;
    if (!(mel->komp & 1u) || (mel->bass[2].len != 18 && mel->bass[2].len != 16))
        return (drums->komp & 1u) &&
               (drums->bass[2].len == 18 || drums->bass[2].len == 16) &&
               seq.ppat[PART_808] != seq.ppat[PART_SYNTH2]
                   ? KOMP_ST_OTHER_PATTERN : KOMP_ST_NOT_REBETIKO;
    return seq.playing ? KOMP_ST_ON : KOMP_ST_READY;
}
static const char *kompania_status_text(void)
{
    switch (kompania_status()) {
    case KOMP_ST_ON: return "KOMPANIA ON";
    case KOMP_ST_READY: return "KOMPANIA READY: PLAY";
    case KOMP_ST_LEVEL0: return "KOMPANIA OFF: LEVEL 0";
    case KOMP_ST_MUTED: return "KOMPANIA OFF: SYN2 MUTED";
    case KOMP_ST_OTHER_PATTERN: return "KOMPANIA OFF: OTHER PATTERN";
    default: return "KOMPANIA OFF: NOT REBETIKO";
    }
}

/* the held 303 step's note, moved by `by` semitones (KNOB 1: one; OCT: twelve); a rest or a tie
 * becomes a note of its own */
static void held_note_by(int by)
{
    bpart_t *bp = &cur_pat()->bass[bidx()];
    bstep_t *st = &bp->step[ui.held_step];
    int n = held_note_of(bp, ui.held_step) + by;
    st->note = (uint8_t)(n < 12 ? 12 : n > 108 ? 108 : n);
    if (bstep_gate(st) != G_NOTE)
        st->flags = (uint8_t)((st->flags & ~BS_GATE_MASK) | G_NOTE);
    ui.step_edited = 1;
    mark_dirty();
    if (key_sounds()) {                                /* as the drum keys: playing, the line is heard */
        engine_bass_on(bidx(), st->note + bp->transpose - 24, 0, 1);
        preview_on(bidx());
        ui.step_preview = 1;
    }
}

static void mute_part(int p)                         /* a whole part on / off (HOME, MIX's PARTS) */
{
    if (solo_state[0]) {                    /* black keys stay live during
                                              solo: open/close this channel
                                              now, performance only: no
                                              pat_mute, no song bar, and
                                              unsolo restores exactly what
                                              was there before it. */
        seq.mute = part_muted(p) ? seq.mute & ~MUTE_MASK[p] : seq.mute | MUTE_MASK[p];
        say(part_muted(p) ? "MUTED " : "UNMUTED ", PART_N[p]);
        return;
    }
    seq.mute = part_muted(p) ? seq.mute & ~MUTE_MASK[p] : seq.mute | MUTE_MASK[p];
    if (seq.song_rec && seq.playing && seq.song_pos < song()->len) {   /* song recording: this bar too */
        song_bar_t *b = &song()->bar[seq.song_pos];
        b->mute = (uint8_t)(part_muted(p) ? b->mute | 1u << p : b->mute & ~(1u << p));
    }
    if (!(seq.song_on && seq.playing)) { /* the pattern this part plays remembers its own channels
                                          * (0.2.55): SAVE keeps them with that pattern, the next
                                          * pattern keeps its own. While the song plays the bar
                                          * decides, so a live toggle stays performance-only. */
        uint16_t *m = &proj.set.pat_mute[seq.ppat[p]];
        *m = (uint16_t)(part_muted(p) ? *m | 1u << p : *m & ~(1u << p));
    }
    mark_dirty();                        /* saved with the project (0.2.55) */
    say(part_muted(p) ? "MUTED " : "UNMUTED ", PART_N[p]);
}
/* SOLO: see the state comment at the top. All-parts mute mask: the
 * 11 drum bits plus the four melodic bits. */
#define SOLO_ALL ((1u << (MUTE_BASS0 + NPARTS - NKIT)) - 1u)
static void solo_clear(int restore)
{
    if (!solo_state[0])
        return;
    solo_state[0] = 0;
    if (restore)
        seq.mute = solo_saved;
}
static void solo_apply(int p)
{
    if (!solo_state[0]) {            /* a fresh solo remembers where it came from;
                                        switching solo keeps the original memory */
        solo_saved = solo_cand;
        if (solo_cand_saved[3]) {    /* undo first press's saved mute (audit) */
            uint16_t *m = &proj.set.pat_mute[seq.ppat[p]];
            *m = (uint16_t)(solo_cand_saved[0] ? *m | 1u << p : *m & ~(1u << p));
            if (solo_cand_saved[2] < song()->len) {
                uint8_t *b = &song()->bar[solo_cand_saved[2]].mute;
                *b = (uint8_t)(solo_cand_saved[1] ? *b | 1u << p : *b & ~(1u << p));
            }
        }
    }
    solo_state[0] = (uint8_t)(p + 1);
    solo_state[1] = (uint8_t)seq.ppat[PART_808];
    seq.mute = SOLO_ALL & ~MUTE_MASK[p];   /* only this track plays */
    say("SOLO ", PART_N[p]);
}
/* a black track key 1-5 (JAM mute, MIXER pick/mute, HOME mute):
 * single press exactly as before, at once; a second press of the
 * same key inside 400 ms is the double: solo that track. While it
 * is solo, ONE press of the same key unsolos it, restoring the
 * exact mutes from before the solo (Jiannis 2026-12-23). */
static void channel_key(int p, int pick)
{
    uint32_t now = plat_ms();
    if (solo_state[0] == p + 1) {   /* solo track: one press, everything back */
        solo_state[2] = 0;
        solo_clear(1);
        say("SOLO OFF", 0);
        return;
    }
    if (solo_state[2] == p + 1 && (uint16_t)(now - solo_tap_t) <= 400u) {
        solo_state[2] = 0;
        solo_apply(p);
        return;
    }
    solo_state[2] = (uint8_t)(p + 1);
    solo_tap_t = (uint16_t)now;
    solo_cand = (uint16_t)seq.mute;
    solo_cand_saved[0] = (uint8_t)(proj.set.pat_mute[seq.ppat[p]] >> p & 1u);
    solo_cand_saved[1] = (uint8_t)(seq.song_pos < song()->len ? song()->bar[seq.song_pos].mute >> p & 1u : 0);
    solo_cand_saved[2] = (uint8_t)seq.song_pos;
    solo_cand_saved[3] = (uint8_t)!(pick && ui.mixsel != p);
    if (pick && ui.mixsel != p) {    /* MIXER: pick the channel first */
        ui.mixsel = (uint8_t)p;
        build_pages();
        say("MIXER ", PART_N[p]);
    } else
        mute_part(p);
}
static int track_muted(int km, int v) { return (int)(seq.vmute >> (km * NDRUM + v) & 1u); }
static void mute_track(int km, int v)                /* one drum track on / off */
{
    seq.vmute ^= 1u << (km * NDRUM + v);
    if (!(seq.song_on && seq.playing)) { /* as mute_part: while the song plays a
                                          * live toggle is performance-only (0.2.56) */
        /* the 808 pattern's own closed tracks (0.2.55), channels kept */
        uint16_t *m = &proj.set.pat_mute[seq.ppat[PART_808]];
        *m = (uint16_t)((*m & ((1u << NPARTS) - 1u)) |
                        (seq.vmute & ((1u << NDRUM) - 1u)) << NPARTS);
    }
    mark_dirty();                        /* saved with the project (0.2.55) */
    say(track_muted(km, v) ? "MUTED " : "UNMUTED ", engine_voice_name(km ? T_808 : T_808, v));
}

/* the REBETIKO page of V_GEN (the second drum generator page): the keys play
 * notes on Synth 2 and seed the generator, they do not play drums */
static int reb_page(void)
{
    const char *t = pg.title[cur_page()];
    return ui.view == V_GEN && is_drum() && t[0] == 'R' && t[1] == 'E' && t[2] == 'B';
}

/* the KOMPANIA page beside it: the accompaniment's knobs; the keys and OCT
 * behave as on the REBETIKO page (seed notes, new song, continue) */
static int komp_page(void)
{
    const char *t = pg.title[cur_page()];
    return ui.view == V_GEN && is_drum() && t[0] == 'K' && t[1] == 'O' && t[2] == 'M';
}

static void reb_key(int k, int down);

static void os_key_event(int down, int w, int bl);
/* the JAM page, HOME's first page since 0.2.52 (was beside KOMPANIA):
 * white 1-4 call the sections live (they land at the next bar line), 5 is
 * AUTO on/off, 6 the fill bar; the three genre generators sit far
 * right on the last three white keys, lit (Jiannis 2026-12-21):
 * 14 a whole techno track, 15 a whole techno rebetiko track, 16 a
 * whole breakbeat track; black 1-5 open/close the five channels,
 * SEL + black 1-5 locks a part (LOCK PART). The black middle keys
 * stay as they were.
 * DRAFT JAM FX: the one-shots left JAM -- white 7-13 (the keys the
 * genres vacated, plus 10-13) and the empty black 6-11 are PERFX
 * performance effects, user's choice (Jiannis): tap once = latched
 * on, tap again = off; or hold the key = on while held, release = off:
 *   white 7 ECHO 8 DUB 9 DRIVE 10 CRUSH 11 LOW 12 HIGH 13 SUB
 *   black 6 PHASER 7 FLANGE 8 CHORUS 9 TREMOLO 10 PAN 11 PITCH
 * (SPRING/BAND/SHIMMER stay on the FX PERFX page only.)
 * REC LOOP: while armed/recording the white keys are still the
 * one-shots (recorded as played; black 6-8 throw, black 9-11 FX,
 * black 1-5 channels); when the loop plays the sections return. */
static int jam_page(void)
{
    const char *t = pg.title[cur_page()];
    return ui.view == V_HOME && t[0] == 'J' && t[1] == 'A' && t[2] == 'M';
}
static const char *const SEC_N_REB[NSEC] = {"INTRO", "THEME", "ANSWER", "ENDING"};
static const char *const SEC_N_TEC[NSEC] = {"INTRO", "BUILD", "DROP", "BREAK"};
static const char *sec_name(int section)
{
    return (cur_pat()->komp & KOMP_TECHNO) ? SEC_N_TEC[section & 3] : SEC_N_REB[section & 3];
}
static void rebetiko_align_parts(void);
static void jam_section_call(int section)
{
    if (seq.song_on) {
        warn("SONG MODE: SECTIONS OFF", 0);
        return;
    }
    if (!(cur_pat()->komp & KOMP_ARRANGE)) {
        warn("NO SONG YET: PRESS 14-16", 0);
        return;
    }
    rebetiko_align_parts();                /* every part on the arrangement pattern */
    seq_jam_call(&seq, section);
    if (seq.playing && section != seq_jam_section(&seq))
        say(sec_name(section), " NEXT BAR");
    else if (seq.playing)
        say("FILL NEXT BAR", 0);
    else
        say("SECTION ", sec_name(section));
    mark_dirty();
}
static void jam_intro_start(const char *what);
static void world_tick(void)
{
    int w;
    if (!world_cand)
        return;
    if (!(ui.btn & (1u << B_SEL)) || !jam_page()) { world_cand = 0; return; }
    if (plat_ms() - world_cand_t < WORLD_HOLD) {
        if (plat_ms() - world_cand_t >= 250u && world_cand > 0) {
            say("HOLD: ", WORLD_NAMES[world_cand - 1]);
            world_cand = (int8_t)-world_cand;   /* said once; sign = announced */
        }
        return;
    }
    w = (world_cand < 0 ? -world_cand : world_cand) - 1;
    world_cand = 0;
    world_next = (int8_t)(w + 1);
    code_ready = 0; code_in_n = 0; code_in = 0;
    if (pattern_used(cur_pat()) && !(cur_pat()->komp & KOMP_REBETIKO))
        ask(ACT_REBETIKO, 1, "NEW TECHNO REBETIKO?", "CLEARS THIS PATTERN");
    else {
        rebetiko_generate(1);
        jam_intro_start("TECHNO REBETIKO INTRO");
        mark_dirty();
    }
}
/* white keys whose DOWN went to a one-shot while REC was armed/recording:
 * their UP must go back to the one-shot even if the recording has since
 * finished, been cleared or stopped -- routing the release by the state
 * at release time lost it, and the held one-shot repeated forever over
 * CLEAR, STOP and every later generate (Jiannis, 0.2.65 emulator) */
static uint16_t jam_os_held X0X_POOL;
/* FX held ownership (ChatGPT audit 1): a white FX key (7-13) pressed
 * BEFORE REC LOOP is armed, then released while armed/recording,
 * had its release routed to a one-shot -- the effect never got its
 * key-up and stuck on. Same ownership rule as jam_os_held: the
 * release goes back to the effect that took the press, whatever
 * REC LOOP did in between. Bits 6-12 = white 7-13 (w index);
 * bits 0-5 = black 6-11 (bl-5), which has the same hole on black
 * 6-8 (throw keys while recording). Scenario key w6 = white 7
 * (zero-indexed, as jam-breakbeat.x0x already uses). */
static uint16_t jam_fx_held;   /* plain .bss: pool stays byte-identical */
static void jam_key(int k, int down, int w, int bl)
{
    int st = engine_oneshot_loop_state();
    (void)k;
    if (w >= 6 && w <= 12) {
        static const uint8_t fxw[7] = {0, 11, 9, 10, 4, 5, 15};
        if (!down && (jam_fx_held & (1u << w))) {
            jam_fx_held = (uint16_t)(jam_fx_held & ~(1u << w));
            perf_jam_toggle(fxw[w - 6], 0); /* release reaches its owner */
            return;
        }
        if (down)
            jam_fx_held = (uint16_t)(jam_fx_held & ~(1u << w));
    }
    if (w < 0 && bl >= NPARTS && bl < 11) {
        static const uint8_t fxb[6] = {2, 6, 3, 12, 13, 14};
        if (!down && (jam_fx_held & (1u << (bl - NPARTS)))) {
            jam_fx_held = (uint16_t)(jam_fx_held & ~(1u << (bl - NPARTS)));
            perf_jam_toggle(fxb[bl - NPARTS], 0);
            return;
        }
        if (down)
            jam_fx_held = (uint16_t)(jam_fx_held & ~(1u << (bl - NPARTS)));
    }
    if (w >= 0 && w < 16) {
        if (!down && (jam_os_held & (1u << w))) {
            jam_os_held = (uint16_t)(jam_os_held & ~(1u << w));
            os_key_event(0, w, -1);        /* the release reaches its owner */
            return;
        }
        if (down)
            jam_os_held = (uint16_t)(jam_os_held & ~(1u << w));
    }
    if (w < 0) {                           /* black 1-5: open/close the channels */
        if (down && bl >= 0 && bl < NPARTS && (ui.btn & (1u << B_SEL)) &&
            st != OSL_ARMED && st != OSL_RECORDING) {
            ui.btn_used |= 1u << B_SEL;    /* SEL + black 1-5: LOCK PART (again: unlock) */
            lock_toggle(bl);
        } else if (down && bl >= 0 && bl < NPARTS)
            channel_key(bl, 0);
        else if (bl >= NPARTS && bl < OS_NTHROW &&
                 (st == OSL_ARMED || st == OSL_RECORDING))
            os_key_event(down, -1, bl);    /* black 6-8: throw, while recording */
        else if (bl >= NPARTS && bl < 11) {
            /* DRAFT JAM FX black 6-11: PHASER FLANGE CHORUS TREMOLO PAN PITCH */
            static const uint8_t jam_fx_black[6] = {2, 6, 3, 12, 13, 14};
            if (down)
                jam_fx_held = (uint16_t)(jam_fx_held | (1u << (bl - NPARTS)));
            perf_jam_toggle(jam_fx_black[bl - NPARTS], down);
        }
        return;
    }
    if ((ui.btn & (1u << B_SEL)) && w < 4 &&
        st != OSL_ARMED && st != OSL_RECORDING) {
        /* DRAFT WORLDS vs SONG CODE, same keys: SEL + white 1-4 TAP
         * types the digit (on release, as before in effect); SEL +
         * white 1-4 HOLD makes that world track (world_tick). */
        ui.btn_used |= 1u << B_SEL;
        if (down) {
            world_cand = (int8_t)(w + 1);
            world_cand_t = plat_ms();
        } else if (world_cand == w + 1 || world_cand == -(w + 1)) {
            world_cand = 0;                 /* a tap: the digit */
            if (code_ready || code_in_n >= 4) { code_in = 0; code_in_n = 0; code_ready = 0; }
            code_in = (uint16_t)(code_in * 10u + (uint16_t)(w + 1));
            if (++code_in_n >= 4)
                code_ready = 1;
            { char t[20]; put_code(t, code_in); say(code_ready ? "CODE READY " : "CODE ", t); }
        }
        return;
    }
    if (down && (ui.btn & (1u << B_SEL)) && w < 10 &&
        st != OSL_ARMED && st != OSL_RECORDING) {
        /* SEL held on JAM: white 5-9,10 type the song code's digits
         * (white 10 = 0). SEL's release then does nothing. */
        ui.btn_used |= 1u << B_SEL;
        if (code_ready || code_in_n >= 4) { code_in = 0; code_in_n = 0; code_ready = 0; }
        code_in = (uint16_t)(code_in * 10u + (uint16_t)((w + 1) % 10));
        if (++code_in_n >= 4)
            code_ready = 1;
        { char t[20]; put_code(t, code_in); say(code_ready ? "CODE READY " : "CODE ", t); }
        return;
    }
    if (st == OSL_ARMED || st == OSL_RECORDING) {
        if (down && w >= 0 && w < 16)
            jam_os_held = (uint16_t)(jam_os_held | (1u << w));
        os_key_event(down, w, -1);         /* REC armed: white 1-16 one-shots */
        return;
    }
    if (w >= 6 && w <= 12) {
        /* DRAFT JAM FX white 7-13: ECHO DUB DRIVE CRUSH LOW HIGH SUB */
        static const uint8_t jam_fx_white[7] = {0, 11, 9, 10, 4, 5, 15};
        if (down)
            jam_fx_held = (uint16_t)(jam_fx_held | (1u << w));
        perf_jam_toggle(jam_fx_white[w - 6], down);
        return;
    }
    if (!down)
        return;
    if (code_ready && w >= 13) {
        /* 4 digits typed: white 14 techno, 15 techno rebetiko,
         * 16 breakbeat -- the same track the code made before */
        uint16_t code = code_in;
        code_ready = 0; code_in_n = 0; code_in = 0;
        if (w == 13)
            techno_generate_code(code);
        else if (w == 15)
            breakbeat_generate_code(code);
        else {
            rebetiko_generate_code(code);
            jam_intro_start("TECHNO REBETIKO INTRO");
        }
        mark_dirty();
        return;
    }
    code_ready = 0; code_in_n = 0; code_in = 0;   /* any other key: typing forgotten */
    if (w < 4) {
        jam_section_call(w);
    } else if (w == 4) {                   /* AUTO on/off: it evolves, you can stop it */
        if (!(cur_pat()->komp & KOMP_ARRANGE)) {
            warn("NO SONG YET: PRESS 14-16", 0);
            return;
        }
        if (seq.song_on) {
            warn("SONG MODE: SECTIONS OFF", 0);
            return;
        }
        rebetiko_align_parts();
        seq_jam_auto(&seq, !seq_jam_auto_on(&seq));
        say(seq_jam_auto_on(&seq) ? "AUTO ON" : "AUTO OFF", 0);
    } else if (w == 5) {                   /* white 6: the fill bar, next bar */
        jam_section_call(seq_jam_section(&seq));
    } else if (w == 13) {                  /* white 14: a whole techno track */
        /* genre change asks first, consistently: techno and breakbeat
         * share KOMP_TECHNO, so the style tells them apart -- a
         * breakbeat pattern (style >= TEC_BREAK) is a different genre
         * here, exactly like rebetiko (Jiannis 2026-12-19) */
        if (pattern_used(cur_pat()) &&
            (!(cur_pat()->komp & KOMP_TECHNO) ||
             (pattern_ethnic_style(cur_pat()) == TEC_BREAK || pattern_ethnic_style(cur_pat()) == TEC_BREAK_SOFT)))
            ask(ACT_TECHNO, 0, "NEW TECHNO TRACK?", "CLEARS THIS PATTERN");
        else {
            techno_generate();
            mark_dirty();
        }
    } else if (w == 14) {                  /* white 15: a whole rebetiko track */
        if (pattern_used(cur_pat()) && !(cur_pat()->komp & KOMP_REBETIKO))
            ask(ACT_REBETIKO, 1, "NEW TECHNO REBETIKO?", "CLEARS THIS PATTERN");
        else {
            rebetiko_generate(1);
            jam_intro_start("TECHNO REBETIKO INTRO");
            mark_dirty();
        }
    } else if (w == 15) {                  /* white 16: a whole breakbeat track */
        if (pattern_used(cur_pat()) &&
            (!(cur_pat()->komp & KOMP_TECHNO) ||
             !(pattern_ethnic_style(cur_pat()) == TEC_BREAK || pattern_ethnic_style(cur_pat()) == TEC_BREAK_SOFT)))
            ask(ACT_BREAK, 0, "NEW BREAKBEAT TRACK?", "CLEARS THIS PATTERN");
        else {
            breakbeat_generate();
            mark_dirty();
        }
    }
}

/* the PERFX page of V_FX (FX once, first page since 0.2.52): the 16 performance effects on the white
 * keys, over the whole system. 1 = on the page, 0 = not. */
static int perf_fx_page(void)
{
    const char *t = pg.title[cur_page()];
    return ui.view == V_FX && t[0] == 'P' && t[1] == 'E' && t[2] == 'R' && t[3] == 'F' &&
           t[4] == 'X' && t[5] == 0;
}

/* HOME's 808 MIX (third HOME press): faders on screen/knobs, white
 * 1-16 one-shots, black 1-11 mute that drum (same as LFO 808 MIX).
 * ALGO picks the fader track here. */
static int home_808mix_page(void)
{
    const char *t = pg.title[cur_page()];
    return ui.view == V_HOME && t[0] == '8' && t[4] == 'M' && t[5] == 'I' && t[6] == 'X';
}

/* ECHO and DUB work the send delay in the engine (perf_delay_control),
 * gliding with their amounts and the WET/SPACE knobs, and restoring the
 * saved values as they fall away. Nothing steps here any more. */
static void perf_apply_fx(void) { }

/* leaving the page: nothing sticks, latched or held */
static void perf_clear(void)
{
    seq.perf16 = 0;
    pf_latched = 0;
    pf_suppress = 0;
    jam_fx_held = 0;
    pf_last_key = -1;
    perf_apply_fx();
}

/* Leaving the page a held key belongs to must not leave it stuck: the
 * PERFX effects (latched or held) clear, and a held one-shot stops
 * repeating. Checked after every input pass, so every way of changing
 * page/view (buttons, SELECT encoder, the page list) is covered, not
 * only set_view. Moving between one-shot pages (MIX <-> FX) keeps the
 * hold, since the release still lands on a one-shot page. */
static int pg_was_perf = -1, pg_was_os = -1;
static int pg_was_ctx = -1;
static void page_transition_cleanup(void)
{
    int perf = perf_fx_page() || jam_page();   /* DRAFT JAM FX share PERFX */
    int os = oneshot_page() || home_808mix_page() || jam_page() ||
             engine_oneshot_loop_state() == OSL_ARMED ||
             engine_oneshot_loop_state() == OSL_RECORDING ||
             ((ui.view == V_MIX || ui.view == V_FX) && !perf_fx_page());
    /* the context a preview note's key-up is routed by: view, page, part,
     * overlay, keyboard on/off, step/pattern bank. Any change while a
     * preview sounds means its release may never land: let it go here. */
    int ctx = ui.view | cur_page() << 4 | ui.part << 8 | ui.overlay << 11 |
              kbd_on() << 13 | ui.spage << 14 | ui.pbank << 16;
    if (pg_was_perf > 0 && !perf)
        perf_clear();
    if (pg_was_os > 0 && !os) {
        int i;
        for (i = 0; i < 16; i++)
            engine_oneshot_key(i, 0);
    }
    if (pg_was_ctx >= 0 && ctx != pg_was_ctx) {
        preview_release_all();
        mir_page_change();                    /* 0.2.48: tell the mirror a page change
                                               * is about to draw, before it draws:
                                               * the burst must not be guessed from
                                               * blit sizes (240x6 main strips never
                                               * reached the old threshold in PLAY),
                                               * and the viewer holds presentation
                                               * until the page has landed */
    }
    pg_was_perf = perf;
    pg_was_os = os;
    pg_was_ctx = ctx;
}

static void perf_toggle(int w, int down)
{
    uint16_t bit;
    uint32_t now;
    if (w < 0 || w >= 16)
        return;
    bit = (uint16_t)(1u << w);
    now = plat_ms();
    if (down) {
        if (pf_latched & bit) {             /* tap a latched effect: off, and it */
            pf_latched = (uint16_t)(pf_latched & ~bit);   /* stays off while held */
            pf_suppress = (uint16_t)(pf_suppress | bit);
            seq.perf16 = (uint16_t)(seq.perf16 & ~bit);
            say("OFF ", FX16_NAMES[w]);
        } else if (pf_last_key == w && now - pf_last_down_t < 450u &&
                   pf_last_up_t > pf_last_down_t && pf_last_up_t - pf_last_down_t < 400u) {
            pf_latched = (uint16_t)(pf_latched | bit);    /* double-tap: latch on */
            seq.perf16 = (uint16_t)(seq.perf16 | bit);
            say("LATCH ", FX16_NAMES[w]);
        } else {                            /* hold = on, release = off */
            seq.perf16 = (uint16_t)(seq.perf16 | bit);
            say(FX16_NAMES[w], 0);
        }
        pf_last_key = (int8_t)w;
        pf_last_down_t = now;
    } else {
        pf_last_up_t = now;
        pf_suppress = (uint16_t)(pf_suppress & ~bit);
        if (!(pf_latched & bit))
            seq.perf16 = (uint16_t)(seq.perf16 & ~bit);
    }
    perf_apply_fx();
}


/* JAM FX, user's choice: tap once and the effect latches on, tap
 * again and it goes off; or hold the key for as long as you want
 * it (a long press is momentary, release = off). */
static void perf_jam_toggle(int w, int down)
{
    uint16_t bit;
    uint32_t now;
    if (w < 0 || w >= 16)
        return;
    bit = (uint16_t)(1u << w);
    now = plat_ms();
    if (down) {
        if (pf_latched & bit) {             /* tap a latched effect: off */
            pf_latched = (uint16_t)(pf_latched & ~bit);
            pf_suppress = (uint16_t)(pf_suppress | bit);
            seq.perf16 = (uint16_t)(seq.perf16 & ~bit);
            say("OFF ", FX16_NAMES[w]);
        } else {
            seq.perf16 = (uint16_t)(seq.perf16 | bit);
            say(FX16_NAMES[w], 0);
        }
        pf_last_key = (int8_t)w;
        pf_last_down_t = now;
    } else {
        pf_last_up_t = now;
        if (pf_suppress & bit) {
            pf_suppress = (uint16_t)(pf_suppress & ~bit);
        } else if (pf_last_key == w && now - pf_last_down_t < 400u) {
            pf_latched = (uint16_t)(pf_latched | bit);  /* one tap: latch on */
            seq.perf16 = (uint16_t)(seq.perf16 | bit);
            say("LATCH ", FX16_NAMES[w]);
        } else if (!(pf_latched & bit)) {
            seq.perf16 = (uint16_t)(seq.perf16 & ~bit); /* long hold: off */
        }
    }
    perf_apply_fx();
}

static void os_throw_key(int bl);           /* defined below, with the one-shots */
static void perf_key(int k, int down, int w, int bl)
{
    (void)k;
    if (bl >= 0) {                          /* black keys: throw FX, as on REVERB/DELAY
                                               (Jiannis 2026-12-23: no drums here) */
        if (down && bl < OS_NTHROW_ALL)
            os_throw_key(bl);
        return;
    }
    perf_toggle(w, down);
}

static void reb_key(int k, int down)
{
    int note = kbd_note(k) + 12;              /* the bouzouki's register */
    if (down) {
        engine_bass_on(2, note, 0, 0);
        preview_on(2);
        preview_key[2] = (uint8_t)(k + 1);
        /* the seed: the last two notes, the first one sets the key */
        ui.reb_seed[0] = ui.reb_seed[1];
        ui.reb_seed[1] = (uint8_t)note;
        if (ui.reb_nseed < 2)
            ui.reb_nseed++;
    } else if (preview_key[2] == (uint8_t)(k + 1)) {
        engine_bass_off(2);
        preview_off(2);
        preview_key[2] = 0;
    }
}

/* HOME's one-shot page (SELECT from JAM: MIXER, PERFORM, then this) */
static int oneshot_page(void)
{
    const char *t = pg.title[cur_page()];
    return ui.view == V_HOME && t[0] == '1' && t[1] == '-' && t[2] == 'S';
}

/* HOME's REC LOOP page (SELECT after 1-SHOT): the title is
 * "1-SHOT REC", so the R is at index 7 (index 8 is 'E'); the plain
 * "1-SHOT" page has its NUL there, which is how the two differ */
static int oneshot_rec_page(void)
{
    const char *t = pg.title[cur_page()];
    return ui.view == V_HOME && t[0] == '1' && t[1] == '-' && t[2] == 'S' &&
           t[6] == ' ' && t[7] == 'R';
}

/* HOME's second page: the mixer (HOME twice, or SELECT right from JAM) */
static int mixer_page(void)
{
    const char *t = pg.title[cur_page()];
    return ui.view == V_HOME && t[0] == 'M' && t[1] == 'I' && t[2] == 'X';
}

/* Synth 3's sound page: white keys 1-7 are the presets there */
static int synth3_page(void)
{
    const char *t = pg.title[cur_page()];
    return ui.view == V_PART && ui.part == PART_SYNTH3 &&
           t[0] == 'S' && t[1] == 'Y' && t[2] == 'N';
}

/* a black key throws the last white sound in its rhythm */
static void os_throw_key(int bl)
{
    os_cfg_push();                      /* ROOT FOLLOW: the song as it is now */
    say("THROW ", oneshot_throw_name(bl));
    engine_oneshot_throw(bl, os_cfg[4]);
}

/* a one-shot key, on a page whose keys choose nothing: white = the sound
 * (tap once, hold to repeat evolving), black 1-11 = throw the last sound */
static void os_key_event(int down, int w, int bl)
{
    if (w >= 0) {
        if (down)
            jam_os_held = (uint16_t)(jam_os_held | (1u << w));  /* release reaches its owner, any page */
        else
            jam_os_held = (uint16_t)(jam_os_held & ~(1u << w));
        if (down) {
            os_cfg[4] = (uint8_t)w;
            os_cfg_push();              /* ROOT FOLLOW: the song as it is now */
            say("ONESHOT ", oneshot_name(w));
        }
        engine_oneshot_key(w, down);
    } else if (bl >= 0 && bl < OS_NTHROW_ALL && down)
        os_throw_key(bl);
}

static void key_event(int k, int down)
{
    key_tap_ms = plat_key_tap_ms(k);
    int w = KEY_WHITE[k], bl = KEY_BLACK[k], wp = w >= 0 ? ui.pbank * 16 + w : -1;   /* wp: a white key's pattern */
    if (ui.overlay == O_ASK || ui.view == V_PERF || perf_testing())
        return;
    /* REC LOOP take on any page (Jiannis 2026-12-22): while armed/
     * recording the white keys are the one-shots and black 6-8
     * throw, wherever you are; the release goes back to the
     * one-shot that took the press (jam_os_held), even after the
     * take ends or the page changes. HOME/SAVE combos keep their
     * jobs. Other black keys keep their page job (mutes etc.). */
    if (ui.overlay == O_NONE && !(ui.btn & ((1u << B_HOME) | (1u << B_SAVE)))) {
        int ost = engine_oneshot_loop_state();
        if (w >= 0 && !down && (jam_os_held & (1u << w))) {
            jam_os_held = (uint16_t)(jam_os_held & ~(1u << w));
            os_key_event(0, w, -1);
            return;
        }
        if ((ost == OSL_ARMED || ost == OSL_RECORDING) && !jam_page()) {
            if (w >= 0) {
                if (down)
                    jam_os_held = (uint16_t)(jam_os_held | (1u << w));
                os_key_event(down, w, -1);
                return;
            }
            if (bl >= NPARTS && bl < OS_NTHROW) {
                os_key_event(down, -1, bl);
                return;
            }
        }
    }
    if (down && w >= 0 && (ui.btn & (1u << B_SAVE))) {     /* SAVE held + white key: paste the pattern here */
        ui.btn_used |= 1u << B_SAVE;
        if (all_on(wp))
            return;
        if (pattern_used(&proj.pat[wp])) {
            char t[24];
            put_s(put_i(put_s(t, "PASTE OVER P"), wp + 1), "?");
            ask(ACT_COPY, wp, t, "IT HAS NOTES");
        } else
            run_action(ACT_COPY, wp);
        return;
    }
    if (home_808mix_page() && ui.overlay == O_NONE && !(ui.btn & (1u << B_HOME))) {
        if (bl >= 0) {                  /* black 1-11: mute that drum,
                                           same as LFO 808 MIX */
            if (down && bl < NDRUM) {
                ui.sel[PART_808] = (uint8_t)bl;
                build_pages();
                mute_track(PART_808, bl);
            }
        } else if (w >= 0)
            os_key_event(down, w, -1);      /* white 1-16: one-shots */
        return;
    }
    if (mixer_page() && ui.overlay == O_NONE && bl >= 0 && !(ui.btn & (1u << B_HOME))) {
        if (down && bl < NPARTS)          /* black 1-5: pick; again: mute; x2: solo */
            channel_key(bl, 1);
        return;
    }
    /* v19: SYNTH 3 presets live on knob 1, not the white keys;
     * white keys fall through to their normal step job below. */
    if (oneshot_page() && ui.overlay == O_NONE && !(ui.btn & (1u << B_HOME))) {
        os_key_event(down, w, bl);       /* HOME held + white still chooses the pattern */
        return;
    }
    if (jam_page() && ui.overlay == O_NONE && !(ui.btn & (1u << B_HOME))) {
        jam_key(k, down, w, bl);           /* HOME JAM: white sections, black channels */
        return;
    }
    if (ui.view == V_SONG && !(ui.btn & (1u << B_HOME))) {   /* SONG: white = the bar's pattern, black = its mutes */
        int k = ui.song_sel;
        if (!down || k >= NSONG || (w < 0 && bl >= NPARTS))
            return;
        song_fill(k);
        if (w >= 0) {
            int p;
            for (p = 0; p < NPARTS; p++)
                song()->bar[k].pat[p] = (uint8_t)wp;
            if (k + 1 < NSONG)
                ui.song_sel = (uint8_t)(k + 1);
        } else {
            song()->bar[k].mute ^= (uint8_t)(1u << bl);
        }
        mark_dirty();
        return;
    }
    if (w >= 0 && (ui.view == V_HOME || (ui.btn & (1u << B_HOME)))) {
        if (ui.btn & (1u << B_HOME))
            ui.btn_used |= 1u << B_HOME;
        if (down) {
            if (ui.chain_first >= 0 && ui.chain_first != wp) {
                char t[16], *q = t;
                seq_chain(&seq, ui.chain_first, wp);
                q = put_i(q, (ui.chain_first < wp ? ui.chain_first : wp) + 1);
                *q++ = '-';
                put_i(q, (ui.chain_first < wp ? wp : ui.chain_first) + 1);
                say("CHAIN P", t);
            } else {
                ui.chain_first = (int8_t)wp;
                seq_chain(&seq, 0, 0);
                seq_cue(&seq, wp);
            }
        } else if (ui.chain_first == wp) {
            ui.chain_first = -1;
        }
        return;
    }
    if (bl >= 0 && (ui.btn & (1u << B_HOME)) && (drum_mix_page() >= 0 || (ui.view == V_MIX && cur_page() == 0))) {
        ui.btn_used |= 1u << B_HOME;                  /* MIX + HOME + black key: mute that channel */
        if (down && drum_mix_page() >= 0)
            mute_track(drum_mix_page(), bl);
        else if (down && bl < NPARTS)
            channel_key(bl, 0);
        return;
    }
    if (bl >= 0 && bl < NPARTS && ui.view == V_MIX && cur_page() == 0) {   /* MIX's PARTS: black 1-5 pick, again mute, x2 solo */
        if (down)
            channel_key(bl, 1);
        return;
    }
    if (bl >= 0 && drum_mix_page() >= 0) {            /* LFO 808 MIX: black keys mute that drum
                                                       * instrument (Jiannis 2026-12-23), toggle,
                                                       * no preview sound; knobs follow it */
        if (down && bl < NDRUM) {
            int km = drum_mix_page();
            ui.sel[km] = (uint8_t)bl;
            build_pages();
            mute_track(km, bl);
        }
        return;
    }
    if (ui.view == V_HOME && bl >= 0) {
        if (down && bl < NPARTS)
            channel_key(bl, 0);
        return;
    }
    if (ui.view == V_MIX || ui.view == V_FX) {        /* the keys choose nothing here, except */
        if (perf_fx_page())                           /* PERFX: the performance effects */
            perf_key(k, down, w, bl);
        else if (ui.overlay == O_NONE)                /* MIX, REVERB, DELAY: the one-shots.
                                                       * (MIX's black part/track keys were
                                                       * handled above and still choose.) */
            os_key_event(down, w, bl);
        return;
    }
    if (is_drum() && bl >= 0 && (ui.btn & (1u << B_HOME))) {   /* HOME + black key: mute that track */
        ui.btn_used |= 1u << B_HOME;
        if (down)
            mute_track(ui.part, bl);
        return;
    }
    if (reb_or_komp()) {                    /* the REBETIKO/KOMPANIA pages: keys play notes, not drums */
        reb_key(k, down);
        return;
    }
    if (is_drum()) {
        if (bl >= 0)
            drum_key(bl, down);
        else if (w >= 0)
            drum_step(w, down);
    } else if (is_303()) {
        if (kbd_on())                                  /* REC: the keys play and write notes; FREE PLAY: play */
            bass_kbd(k, down);
        else if (w >= 0)
            bass_step_key(w, down);
    }
}


static void list_move(int d)
{
    int s = ui.list_sel, step = d < 0 ? -1 : 1, t;
    for (; d; d -= step) {                             /* a row at a time, over the section headers */
        for (t = s + step; t >= 0 && t < ui.list_n && list_skip(t); t += step)
            ;
        if (t < 0 || t >= ui.list_n)
            break;
        s = t;
    }
    ui.list_sel = (uint8_t)s;
    if (ui.list_sel < ui.list_top)
        ui.list_top = ui.list_sel;
    if (ui.list_sel >= ui.list_top + 6)
        ui.list_top = (uint8_t)(ui.list_sel - 5);
}

static void list_enter(void)
{
    pref_t r = list_rows[ui.list_sel];
    if (r.kind != R_ACT)
        return;
    if (r.a == ACT_CLEAR_PAT)
        ask(ACT_CLEAR_PAT, 0, "CLEAR THIS PATTERN?", "ALL FIVE PARTS");
    else if (r.a == ACT_RESET)
        ask(ACT_RESET, 0, "FACTORY RESET?", "SOUND, PATTERNS, SONG");
    else if (r.a == ACT_SONG_CLR)
        ask(ACT_SONG_CLR, 0, "CLEAR THE SONG?", 0);
    else
        run_action(r.a, 0);
}

static void close_overlay(void)
{
    if (ui.view == V_GLO) {
        ui.overlay = O_NONE;
        set_view(ui.prev_view == V_GLO ? V_PART : ui.prev_view);
        return;
    }
    ui.overlay = O_NONE;
}

/* A techno-rebetiko song is a whole pattern -- drums, 303A, the following
 * Synth 1 bass, the Synth 2 melody and Synth 3 -- but each part plays its
 * own pattern (PRESETS on a part screen moves only that part). Generating
 * into the 808's pattern while the other parts still pointed elsewhere left
 * the melody, bass and kompania behind on another pattern: the preview chop
 * still sounded, playback accompaniment did not. Bring all five parts
 * to the generated pattern; stopped, the cues land at
 * once, playing, at the next bar. In song playback the song's bars still
 * decide, and the KOMPANIA footer says so through its status line. */
static void rebetiko_align_parts(void)
{
    int p;
    for (p = PART_808; p <= PART_SYNTH3; p++)
        seq_cue_part(&seq, p, seq.ppat[PART_808]);
}

/* REBETIKO OCT+: a new techno-rebetiko song on the pattern on screen. Apart from button_tap so the question
 * (ask/ACT_REBETIKO) can run it too: the seed is spent here, and Synth 2 goes to the plucked
 * strings. pattern_generate_rebetiko rewrites the whole pattern, so this runs only with an
 * empty pattern (or a rebetiko one) or after the user said yes to the question. The whole step (song, 303A clear, Synth 2
 * switch) is one undo step: HOME + REC brings the line back. */

/* AUTO variety (0.2.23): apply the cast pattern_auto_vary drew from the
 * seed -- presets, 303 pots, kit character, kompania, swing and the
 * section-form variant -- so every AUTO press is a different track with
 * the same ethnic-techno / techno-rebetiko identity. Everything goes
 * through pref_set, so the screen, the saved sound and the engine agree
 * (preset knob mirrors included). Tempo/root are the caller's, drawn
 * from the same vary struct. */
/* restore (DRAFT pattern-cast): re-seat a saved pattern's own cast when
 * landing on it -- instruments/mixer/kit/FX/master only. The pattern's
 * closed channels (pat_mute), its swing/form and the tempo are the
 * player's/song's, not the cast's, so a recall never reopens a channel
 * or jumps the tempo. */
static int auto_lvl_off(uint32_t seed,int part,int inst,int lo,int hi){
 uint32_t x=seed^(0x9E3779B9u*(uint32_t)(part+1))^(0x85EBCA6Bu*(uint32_t)(inst+1));
 x^=x>>16;x*=0x7FEB352Du;x^=x>>15;
 return lo+3*(int)((x>>8)%(uint32_t)((hi-lo)/3+1));
}
static void auto_apply_vary(const auto_vary_t *v, int techno, int restore, uint32_t seed)
{
    int i;
    pattern_t *p = cur_pat();
    pref_set(PR(R_ENG, T_S3, 0, S3_PRESET), v->s3_preset);
    for (i = 0; i < 4; i++)
        pref_set(PR(R_ENG, T_S3, 0, S3_CUTOFF + i), v->s3_knob[i]);
    pref_set(PR(R_ENG, T_303, 1, SYNTHFM_NPARAMS), v->s1_preset);   /* Synth 1 bass */
    pref_set(PR(R_ENG, T_303, 2, SYNTHVA_NPARAMS), v->s2_engine);   /* Synth 2 engine */
    pref_set(PR(R_ENG, T_303, 2, SYNTHVA_NPARAMS + 1), v->s2_preset);
    for (i = 0; i < 4; i++)                                          /* kompania pots 12..15 */
        pref_set(PR(R_ENG, T_303, 2, 12 + i), v->komp[i]);
    for (i = 0; i < 12; i++)                                         /* 303 pots (255 = leave) */
        if (v->p303[i] != 255)
            pref_set(PR(R_ENG, T_303, 0, i), v->p303[i]);
    /* 0.2.43 AUTO seating: factory defaults first, drawn character
     * over them. Before, a previous session's drum levels/drive/pan/
     * sends/tune/decay, kit level, SYNTH 3 LEVEL and reverb settings
     * leaked into every AUTO track, so the same press sounded
     * different depending on history. */
    {
        int vv, ii;
        for (vv = 0; vv < engine_nvoices(T_808); vv++)
            for (ii = 0; ii < engine_nparams(T_808, vv); ii++) {
                const x0x_param_t *d = engine_param(T_808, vv, ii);
                if (d)
                    pref_set(PR(R_ENG, T_808, vv, ii),
                             vv == NDRUM && ii == 0 ? 127 : d->def);
            }
        pref_set(PR(R_ENG, T_S3, 0, S3_LEVEL),
                 engine_param(T_S3, 0, S3_LEVEL)->def);
        for (ii = FX_RV_DECAY; ii <= FX_RV_LEVEL; ii++)
            pref_set(PR(R_ENG, T_FX, FX_VOICE(ii), FX_INDEX(ii)),
                     engine_param(T_FX, FX_VOICE(ii), FX_INDEX(ii))->def);
    }
    /* 808 kit character (kit[] order: pattern.c): BD 0, SD 1, LT 2,
     * MT 3, HT 4, RS 5, CP 6, CB 7, CY 8, OH 9, CH 10, KIT 11 */
    pref_set(PR(R_ENG, T_808, 0, 1), v->kit[0]);     /* BD tone */
    pref_set(PR(R_ENG, T_808, 0, 2), v->kit[1]);     /* BD decay */
    pref_set(PR(R_ENG, T_808, 0, 3), v->kit[2]);     /* BD tune */
    pref_set(PR(R_ENG, T_808, 0, 4), v->kit[3]);     /* BD attack */
    pref_set(PR(R_ENG, T_808, 0, 5), v->kit[4]);     /* BD drive */
    pref_set(PR(R_ENG, T_808, 1, 1), v->kit[5]);     /* SD tone */
    pref_set(PR(R_ENG, T_808, 1, 2), v->kit[6]);     /* SD snappy */
    pref_set(PR(R_ENG, T_808, 1, 4), v->kit[7]);     /* SD decay */
    pref_set(PR(R_ENG, T_808, 1, 3), v->kit[8]);     /* SD tune */
    pref_set(PR(R_ENG, T_808, 2, 3), v->kit[9]);     /* tom sound */
    pref_set(PR(R_ENG, T_808, 3, 3), v->kit[9]);
    pref_set(PR(R_ENG, T_808, 4, 3), v->kit[9]);
    pref_set(PR(R_ENG, T_808, 5, 3), v->kit[10]);    /* rim sound */
    pref_set(PR(R_ENG, T_808, 6, 4), v->kit[11]);    /* clap sound */
    pref_set(PR(R_ENG, T_808, 10, 1), v->kit[12]);   /* CH tune */
    pref_set(PR(R_ENG, T_808, 10, 2), v->kit[13]);   /* CH decay */
    pref_set(PR(R_ENG, T_808, 9, 1), v->kit[14]);    /* OH decay */
    pref_set(PR(R_ENG, T_808, 7, 1), v->kit[15]);    /* CB tune */
    pref_set(PR(R_ENG, T_808, 11, 1), v->kit[16]);   /* kit accent */
    /* BD/CH/OH at the factory 64 in both modes (0.2.38 ethnic: the
     * 0.2.37 hat-forward seating goes with the dub redesign). */
    pref_set(PR(R_ENG, T_808, 0, 0), 64);                 /* BD level */
    pref_set(PR(R_ENG, T_808, 10, 0), 64);                /* CH level */
    pref_set(PR(R_ENG, T_808, 9, 0), 64);                 /* OH level */
    if (!techno && pattern_is_reb_techno2(p) &&
        (restore == 0 || restore == 4 || restore == 5 || restore == 7)) {
        /* TECHNO2 v3: the rhythm leads -- kick and hats forward.
         * Bouzouki mixer stays 112, its sound untouched. */
        pref_set(PR(R_ENG, T_808, 0, 0), 84);             /* BD loud, strong four-on-floor */
        pref_set(PR(R_ENG, T_808, 10, 0), 68);            /* CH */
        pref_set(PR(R_ENG, T_808, 9, 0), 70);             /* OH */
    }
    if (!techno && (restore == 0 || restore == 4 || restore == 5 || restore == 7)) {
        /* remix toumbeleki levels (ChatGPT): LT DUM 38, MT 0, HT TEK 30.
         * Generation (0) and remix-born recall (4) only; old saved
         * patterns keep the factory/user tom levels they were born with.
         * DARBUKA draft: a darbuka-born pattern (rsv[1] bit 4) seats
         * the membrane levels instead -- kick BD 64 above, DUM 48,
         * TEK 42, MT 0; hats unchanged. A remix-born pattern without
         * the bit recalls at exactly 38/30 as before. */
        if (pattern_is_reb_two_deck(p)) {
            /* TWO TURNTABLES: LT/MT/HT are plain techno toms
             * (turnaround/fill only), seated audible. No darbuka. */
            pref_set(PR(R_ENG, T_808, 2, 0), 58);
            pref_set(PR(R_ENG, T_808, 3, 0), 54);
            pref_set(PR(R_ENG, T_808, 4, 0), 58);
        } else if (pattern_is_reb_darbuka(p)) {
            pref_set(PR(R_ENG, T_808, 2, 0), 48);
            pref_set(PR(R_ENG, T_808, 3, 0), 0);
            pref_set(PR(R_ENG, T_808, 4, 0), 42);
        } else {
            pref_set(PR(R_ENG, T_808, 2, 0), 38);
            pref_set(PR(R_ENG, T_808, 3, 0), 0);
            pref_set(PR(R_ENG, T_808, 4, 0), 30);
        }
    }
    /* A new AUTO track comes out whole: mutes cleared, DJ filters
     * centred. 0.2.36: AUTO also seats mixer/master per mode -- it
     * used to inherit whatever mixer/master/scale/density state the
     * last session left, so the same press sounded different (and
     * sometimes buried) depending on history. Levels are moderate:
     * kick+bass one dry body, strings in front, answer behind. */
    if (!restore) {
        seq.mute = 0;
        seq.vmute = 0;                    /* drum-track mutes too: a new track whole */
        for (i = 0; i < NPARTS; i++)      /* and its pattern forgets the old track's closed channels */
            proj.set.pat_mute[seq.ppat[i]] &= (uint16_t)~(1u << i);
        proj.set.pat_mute[seq.ppat[PART_808]] &= (uint16_t)((1u << NPARTS) - 1u);
    }
    for (i = 0; i < NPARTS; i++)
        pref_set(PR(R_ENG, T_MIX, i, MX_FILTER), 64);   /* DJ filter centred, every part */
    {
        /* part order: 808, 303A, SYNTH1, SYNTH2, SYNTH3.
         * Ethnic (0.2.38) seats the FACTORY mixer explicitly -- the
         * seating the liked 0.2.26 tracks played with, written out so
         * no previous mode's mixer leaks in. Rebetiko keeps its exact
         * praised seating, byte for byte. */
        /* 0.2.42 levels measured solo (intro+drop, 4 styles): drums
         * dominated (-26..-29 dB RMS), 303 buried (-37..-40 drop,
         * -39..-45 intro), SYNTH 3 inaudible (-44..-52), Synth 2
         * piercing above its RMS. Rebalanced: drums eased, 303 in
         * front, bass up a little, Synth 2 down ~4 dB, SYNTH 3 up
         * ~3.5 dB -- no part dominates, 303 leads the melodic parts. */
        /* 0.2.43 balance (solo RMS measured): drums eased 114->100,
         * 303 up 108->116, Synth 2 up 64->76, SYNTH 3 up 100->112,
         * bass held 82; pans opened (Synth 2 left, SYNTH 3 right)
         * and returns lifted -- the track was near-mono. */
        static const uint8_t lvl_tec[5] = {96, 127, 80, 92, 127};   /* v5: 303 at full mixer, S2/S3 audible */
        static const uint8_t pan_tec[5] = {64, 64, 64, 45, 85};
        /* Synth 2 sends are drawn per track (0.2.42, s2_rev/s2_dly
         * below): the fixed 14/28 here gave every stab the same wet
         * echo tail. The table seats it dry, the draw wets it a
         * little -- or not at all. */
        static const uint8_t rev_tec[5] = {0, 14, 0, 0, 32};
        static const uint8_t dly_tec[5] = {0, 42, 0, 0, 46};
        static const uint8_t lvl_reb[5] = {102, 122, 94, 112, 127}; /* v5: strings lead, 303 122, SYNTH 3 full */
        static const uint8_t pan_reb[5] = {64, 58, 64, 54, 76};
        static const uint8_t rev_reb[5] = {8, 10, 0, 14, 20};
        static const uint8_t dly_reb[5] = {0, 36, 0, 40, 30};
        /* TECHNO2 seating v2 (Jiannis 2026-12-23: the bouzouki
         * played well, do not bury it; 303 too loud/acid in almost
         * every track): bouzouki back at its praised live level
         * 112, dance techno rhythm around it, 303 level by role
         * (acid 118, bass 106, soft 88, sparse 96), SYNTH 3 eased. */
        static const uint8_t lvl_t2[5] = {104, 112, 102, 112, 112}; /* AUDIBLE MINIMAL 2026-12-24: bouzouki 112/pan54 EXACT unchanged; drums eased 108->104, bass 94->102, SYNTH 3 96->112 so 303/bass/SYNTH 3 are heard in every section */
        const uint8_t *lvl = techno ? lvl_tec
                           : pattern_is_reb_techno2(p) &&
                                 (restore == 0 || restore == 5 || restore == 7)
                                 ? lvl_t2 : lvl_reb;
        /* TECHNO2 v3: bouzouki centred as the lead voice, SYNTH 3
         * wide right -- complementary space, no masking. */
        static const uint8_t pan_t2[5] = {64, 58, 64, 54, 85}; /* bouzouki pan 54 = live */
        const uint8_t *pan_ = techno ? pan_tec
                            : pattern_is_reb_techno2(p) &&
                                  (restore == 0 || restore == 5 || restore == 7)
                                  ? pan_t2 : pan_reb;
        const uint8_t *rev_ = techno ? rev_tec : rev_reb;
        const uint8_t *dly_ = techno ? dly_tec : dly_reb;
        for (i = 0; i < NPARTS && i < 5; i++) {
            pref_set(PR(R_ENG, T_MIX, i, MX_LEVEL), lvl[i]);
            pref_set(PR(R_ENG, T_MIX, i, MX_PAN), pan_[i]);
            pref_set(PR(R_ENG, T_MIX, i, MX_REV), rev_[i]);
            pref_set(PR(R_ENG, T_MIX, i, MX_DLY), dly_[i]);
        }
        if (!techno && pattern_is_reb_techno2(p) &&
            (restore == 0 || restore == 5 || restore == 7)) {
            static const uint8_t lvl303[4] = {122, 116, 114, 110} /* acid forward, all roles clearly audible (2026-12-24) */;
            /* 303 FIX two-deck: acid line seated clearly under
             * the dominant bouzouki (112; Jiannis 2026-12-24:
             * the 303 was coming out above it), Synth 1 bass
             * keeps its level (the 303 is not the bass any
             * more), Synth 3 stab behind. */
            static const uint8_t lvl303td[4] = {74, 70, 66, 70}; /* Jiannis 2026-12-24: 303 clearly lower, bouzouki dominant */
            int role = pattern_reb_303_role(p);
            int td = pattern_is_reb_two_deck(p);
            pref_set(PR(R_ENG, T_MIX, PART_303A, MX_LEVEL),
                     td ? lvl303td[role] : lvl303[role]);
            if (role == REB_303_BASS && !td) /* 303 carries the bass */
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH, MX_LEVEL), 92);
            /* SERIOUS TECHNO: short dark sends on the electronic
             * channels (no long bright echo tail reading as
             * trumpet/sax); bouzouki channel sends untouched. */
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_REV), 8);
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_DLY), 16);
            pref_set(PR(R_ENG, T_MIX, PART_303A, MX_REV), 6);
            pref_set(PR(R_ENG, T_MIX, PART_303A, MX_DLY), 20);
            /* AUTO-SEAT levels by role: music ready, no manual
             * balancing. Acid leads, stab behind; sparse 303
             * lets SYNTH 3 carry; bass role sub under 303. */
            if (td) {
                /* Bouzouki clarity (Jiannis 2026-12-24): sound/level
                 * 112 untouched, drier sends + Synth 3 back so the
                 * pick/melody reads clear in front. */
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_REV), 6);
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_DLY), 12);
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_LEVEL),
                         role == REB_303_SPARSE ? 92 : 86);
            }
            else if (role == REB_303_ACID)
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_LEVEL), 106);
            else if (role == REB_303_SPARSE)
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_LEVEL), 116);
            else if (role == REB_303_BASS)
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_LEVEL), 110);
            pref_set(PR(R_ENG, T_S3, 0, S3_LEVEL), 127); /* SYNTH 3 full, seated */
        }
        {   /* DRAFT QUALITY cast seating: the right level for the
             * instrument actually drawn, not one level for all --
             * bright stabs sit back, dark ones come forward, the
             * baglamas/tzouras lead is lifted over the bouzouki's
             * seating, a pluck SYNTH 3 answers behind the strings */
            int s2t = 0, s3t = 0;
            if (techno) {
                if (v->s2_preset == 0 || v->s2_preset == 3) s2t = -7;
                else if (v->s2_preset == 8 || v->s2_preset == 5) s2t = 5;
                else if (v->s2_preset == 7) s2t = 3;
                if (v->s3_preset == 7) s3t = -5;
                else if (v->s3_preset == 1) s3t = 3;
            } else {
                if (v->s2_preset == 2) s2t = 6;       /* baglamas */
                else if (v->s2_preset == 1) s2t = 3;  /* tzouras */
                if (v->s3_preset == 4) s3t = -5;
                else if (v->s3_preset == 1) s3t = 3;
            }
            if (s2t)
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_LEVEL),
                         lvl[PART_SYNTH2] + s2t);
            if (s3t)
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_LEVEL),
                         lvl[PART_SYNTH3] + s3t);
            /* Generation seating (ChatGPT audits 2026-12-20): on
             * recall of an OLD saved pattern (restore=1) its saved
             * levels stay exactly; on recall of a HYBRID-BORN pattern
             * (restore=2, cast marker below) its generation seating
             * comes back exactly. Generation itself is restore=0. */
            if (restore != 1 && techno && (v->style < 4 || v->style == 6 ||
                                       v->style == 7)) {
                /* HYBRID CAST SEATING: level for the
                 * instrument actually drawn, every lane audible.
                 * Sub/round basses sit quieter raw, so they come
                 * up; pluck/punch basses step back; a PAD SYNTH 3
                 * is lifted but never past 127 (the +3 trim above
                 * could seat 130); dub drums ease, energy drums
                 * push. 303 mixer stays full (127) and forward.
                 * Breakbeat seating below is untouched: Prodigy
                 * mixer 49/61 exactly as approved. */
                int s1t = (v->s1_preset == 1 || v->s1_preset == 7 ||
                           v->s1_preset == 8 || v->s1_preset == 9 ||
                           v->s1_preset == 0) ? 6 :
                          (v->s1_preset == 5 || v->s1_preset == 10) ? -3 : 0;
                int drumt = v->style == 1 ? -4 : v->style == 2 ? 2 : 0;
                int s3lvl = lvl[PART_SYNTH3] + s3t;
                if (s3lvl > 127) s3lvl = 127;
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH, MX_LEVEL),
                         lvl[PART_SYNTH] + s1t);
                pref_set(PR(R_ENG, T_MIX, PART_808, MX_LEVEL),
                         lvl[PART_808] + drumt);
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_LEVEL), s3lvl);
                pref_set(PR(R_ENG, T_MIX, PART_303A, MX_LEVEL), 127);
            }
        }
        if (techno) {                     /* drawn Synth 2 sends (0.2.42) */
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_REV), v->s2_rev);
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_DLY), v->s2_dly);
            if (!restore && (v->style < 4 || v->style == 6 || v->style == 7)) {
                /* 303 echo drawn per track, not fixed 42/14;
                 * breakbeat (4/5) keeps its approved sends */
                pref_set(PR(R_ENG, T_MIX, PART_303A, MX_REV), v->p303_rev);
                pref_set(PR(R_ENG, T_MIX, PART_303A, MX_DLY), v->p303_dly);
            }
            if (v->style == 7 && (!restore || restore == 6)) {
                /* modulation: other instruments audible beside the
                 * 303 -- bass and Synth 2 up from the techno table */
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH, MX_LEVEL), 92);
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_LEVEL), 102);
            }
        } else {                          /* strings FX shaping (draft) */
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_REV), v->s2_rev);
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_DLY), v->s2_dly);
        }
        pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_PAN),
                 pan_[PART_SYNTH2] + v->s2_pan);
        /* SYNTH 3 level seating by cast version: live-generated
         * patterns recall at 127 exactly as saved; this draft
         * seats 112 (present, not too loud). Breakbeat below
         * overrides to 127 in every version, as live. */
        pref_set(PR(R_ENG, T_S3, 0, S3_LEVEL),
                 restore == 1 || restore == 2 ? 127 : 112);
        if (!techno && pattern_is_reb_techno2(p) &&
            (restore == 0 || restore == 5 || restore == 7))
            pref_set(PR(R_ENG, T_S3, 0, S3_LEVEL), 127); /* audible minimal */
        if (techno && (v->style == 4 || v->style == 5)) {
            /* DRAFT BREAKBEAT v3 seating, AFTER the cast trim (the
             * trim used to overwrite SYNTH 3 back to the techno
             * table): all five instruments audible, guitar front
             * by centre/timbre, not by burying the rest. Measured
             * solo DROP v2: guitar -25.2, drums -27.2, bass -29.9,
             * 303 -38.9, SYNTH 3 -46.1 dB RMS -- Jiannis: guitar
             * too loud, the others not heard. Per-style square-law
             * levels (aggressive guitar/303 run hotter raw than
             * soft): drums 106, bass 98, SYNTH 3 127, guitar
             * 84 agg / 100 soft, 303 118 agg / 127 soft, 303 and
             * SYNTH 3 panned out from the centred guitar. Measured
             * v3 solo DROP: agg guitar -25.8 drums -28.0 303 -29.7
             * bass -29.9 SYNTH 3 -33.5; soft drums -28.1 guitar
             * -28.7 bass -30.4 303 -31.5 SYNTH 3 -36.9 dB RMS. */
            pref_set(PR(R_ENG, T_MIX, PART_808, MX_LEVEL), 100);
            /* v8: v4 levels exactly (303 104/112, bass 92,
             * Prodigy SYNTH 2 82/102, SYNTH 3 112). */
            pref_set(PR(R_ENG, T_MIX, PART_303A, MX_LEVEL), v->style == 4 ? 104 : 112);
            pref_set(PR(R_ENG, T_MIX, PART_303A, MX_PAN), 52);
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH, MX_LEVEL), 92);
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_LEVEL), v->style == 4 ? 49 : 61); /* v10/v19: Prodigy -9 dB mixer only, as Jiannis set it */
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_PAN), 64);
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_LEVEL), 127); /* v20: SYNTH 3 audible in breakbeat (was 112, stem -39.8 dB: preset/filter turns inaudible) */
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_PAN), 82);
            pref_set(PR(R_ENG, T_S3, 0, S3_LEVEL), 127);
        }
        if (restore == 0 || restore == 6 || restore == 7) {
            /* AUTO LEVELS per track: deterministic seed+instrument
             * offsets around seated centres, not same every track.
             * Bouzouki exact 112, Prodigy fixed, 303 below bouzouki. */
            int part;
            for (part = 0; part < 5; part++) {
                int cur = proj.sound.v[T_MIX][part][MX_LEVEL];
                int inst = part == 0 ? v->style : part == 1 ? (techno ? v->style : pattern_reb_303_role(p))
                         : part == 2 ? v->s1_preset : part == 3 ? v->s2_engine * 16 + v->s2_preset : v->s3_preset;
                int lo = -6, hi = 6, mn = 60, mx = 127, nv;
                if (techno && (v->style == 4 || v->style == 5)) {
                    if (part == 3) continue; /* Prodigy fixed */
                    if (part == 4) { lo = -9; hi = 0; mn = 118; }
                } else if (techno) {
                    if (part == 1) { lo = -12; hi = 0; mn = 115; }
                    if (part == 3) { lo = -9; hi = 9; mn = 80; mx = 106; }
                    if (part == 4) { lo = -9; hi = 0; mn = 110; }
                    if (part == 0) { mn = 90; mx = 104; }
                    if (part == 2) { mn = 74; mx = 98; }
                } else if (pattern_is_reb_two_deck(p)) {
                    if (part == 3 && v->s2_engine == 2 && v->s2_preset == 0) {
                        pref_set(PR(R_ENG, T_MIX, part, MX_LEVEL), 112); continue;
                    }
                    if (part == 1) { mn = 60; mx = 80; }
                    if (part == 3) { mn = 106; mx = 112; }
                    if (part == 0) { mn = 98; mx = 110; }
                    if (part == 2) { mn = 96; mx = 108; }
                    if (part == 4) { mn = 80; mx = 98; }
                } else {
                    if (part == 1) { mn = 92; mx = 104; }
                    if (part == 3) { mn = 106; mx = 112; }
                    if (part == 4) { mx = 112; }
                }
                nv = cur + auto_lvl_off(seed, part, inst, lo, hi);
                if (nv < mn) nv = mn;
                if (nv > mx) nv = mx;
                pref_set(PR(R_ENG, T_MIX, part, MX_LEVEL), nv);
            }
        }
        if (v->s2_filt)
            pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_FILTER),
                     64 + v->s2_filt);
        if (!techno && v->s2_engine == 2 &&
            (v->s2_preset == 1 || v->s2_preset == 2)) {
            static const uint8_t pp[3] = {PLUCK_BODY, PLUCK_PICK, PLUCK_DAMP};
            static const uint8_t sh[3] = {0, 1, 3};
            int k;
            for (k = 0; k < 3; k++) {
                int val = pluck_preset_value(v->s2_preset, pp[k]) + v->s2_shape[sh[k]];
                if (val < 0) val = 0;
                if (val > 127) val = 127;
                pref_set(PR(R_ENG, T_303, 2, pp[k]), val);
            }
        }
        if (techno && v->s2_engine == 2 && v->s2_preset == 4) {
            /* DRAFT BREAKBEAT E-Guitar pots: shape[0] = distortion
             * drive over the BODY pot, shape[3] = palm-mute DAMP */
            int body = pluck_preset_value(4, PLUCK_BODY) + v->s2_shape[0];
            int damp = pluck_preset_value(4, PLUCK_DAMP) + v->s2_shape[3];
            if (body < 0) body = 0;
            if (body > 127) body = 127;
            if (damp < 0) damp = 0;
            if (damp > 127) damp = 127;
            pref_set(PR(R_ENG, T_303, 2, PLUCK_BODY), body);
            pref_set(PR(R_ENG, T_303, 2, PLUCK_DAMP), damp);
        }
        if (techno && v->s2_engine == 0) {
            /* DRAFT QUALITY Synth 2 shaping: preset value + drawn
             * offset, clamped -- filter/envelope/detune/pulse move
             * together with the preset, per track */
            static const uint8_t shape_param[8] = {
                SYNTHVA_CUTOFF, SYNTHVA_RESONANCE, SYNTHVA_ATTACK,
                SYNTHVA_DECAY, SYNTHVA_SUSTAIN, SYNTHVA_RELEASE,
                SYNTHVA_DETUNE, SYNTHVA_PULSE};
            int k;
            for (k = 0; k < 8; k++) {
                int val = synthva_preset_value(v->s2_preset,
                                               shape_param[k]) +
                          v->s2_shape[k];
                if (val < 0) val = 0;
                if (val > 127) val = 127;
                pref_set(PR(R_ENG, T_303, 2, shape_param[k]), val);
            }
        }
        if (!techno && pattern_is_reb_deck10(p) &&
            (restore == 0 || restore == 8)) {
            /* GREEK10 master mixer: pure-techno deck levels, bouzouki
             * dominant at its exact 112, 303 clearly below it. */
            static const uint8_t lvl10[5] = {96, 84, 86, 112, 112};
            static const uint8_t pan10[5] = {64, 64, 64, 54, 85};
            static const uint8_t rev10[5] = {0, 14, 0, 6, 32};
            static const uint8_t dly10[5] = {0, 42, 0, 12, 46};
            for (i = 0; i < NPARTS && i < 5; i++) {
                pref_set(PR(R_ENG, T_MIX, i, MX_LEVEL), lvl10[i]);
                pref_set(PR(R_ENG, T_MIX, i, MX_PAN), pan10[i]);
                pref_set(PR(R_ENG, T_MIX, i, MX_REV), rev10[i]);
                pref_set(PR(R_ENG, T_MIX, i, MX_DLY), dly10[i]);
            }
            pref_set(PR(R_ENG, T_808, 0, 0), 84);  /* kick forward */
            pref_set(PR(R_ENG, T_808, 10, 0), 68);
            pref_set(PR(R_ENG, T_808, 9, 0), 70);
            pref_set(PR(R_ENG, T_S3, 0, S3_LEVEL), 127);
        }
        /* The send delay is seated per mode: ethnic back to the
         * factory dotted-8th tape (as rebetiko), so no dub delay
         * leaks in either direction. */
        {
            static const uint8_t dl_fac[3] = {7, 52, 51};
            pref_set(PR(R_ENG, T_FX, 0, FX_DL_TIME), dl_fac[0]);
            pref_set(PR(R_ENG, T_FX, 0, FX_DL_FDBK), dl_fac[1]);
            pref_set(PR(R_ENG, T_FX, 0, FX_DL_TONE), dl_fac[2]);
            pref_set(PR(R_ENG, T_FX, 0, FX_DL_TYPE), 1);       /* tape */
            pref_set(PR(R_ENG, T_FX, 0, FX_DL_WEAR), 64);
            pref_set(PR(R_ENG, T_FX, 0, FX_DL_LEVEL), 85);
            pref_set(PR(R_ENG, T_FX, 0, FX_DL_HPF), 62);
            /* 0.2.43: techno delay width 20->64 (near-mono before);
             * rebetiko keeps its praised seating exactly. */
            pref_set(PR(R_ENG, T_FX, FX_VOICE(FX_DL_WIDTH), FX_INDEX(FX_DL_WIDTH)),
                     techno ? 64 : 20);
        }
        if (techno) {
            /* factory master, explicitly (engine_sound_defaults):
             * COMP 95 first (its macro), then the exact factory pots */
            /* 0.2.43: makeup 85->72 with threshold 64->72, so the
             * limiter is no longer permanently engaged; measured
             * full-mix RMS holds vs 0.2.42 (65 measured -1.4 dB,
             * too much when the user already found levels low). */
            pref_set(PR(R_ENG, T_MST, 0, MST_COMP1), 88);
            pref_set(PR(R_ENG, T_MST, 0, MST_THRESH), 72);
            pref_set(PR(R_ENG, T_MST, 0, MST_RATIO), 4);
            pref_set(PR(R_ENG, T_MST, 0, MST_MAKEUP), 72);
            pref_set(PR(R_ENG, T_MST, 0, MST_ATTACK), 85);
            pref_set(PR(R_ENG, T_MST, 0, MST_RELEASE), 58);
            pref_set(PR(R_ENG, T_MST, 0, MST_PUMP), 14);  /* 0.2.42: less ducking, steadier/louder */
            pref_set(PR(R_ENG, T_MST, 0, MST_DJF), 64);
        } else {
            /* rebetiko master: gentle glue. Two-deck (0.2.71) makeup
             * 58->66: measured ~1.5 dB quieter than pure TECHNO with
             * the same seed, though it carries an extra deck; channel
             * balance and bouzouki 112 unchanged. Old rebetiko keeps 58. */
            pref_set(PR(R_ENG, T_MST, 0, MST_THRESH), 72);
            pref_set(PR(R_ENG, T_MST, 0, MST_RATIO), 3);
            pref_set(PR(R_ENG, T_MST, 0, MST_MAKEUP),
                     pattern_is_reb_deck10(p) ? 66 : 58);
            pref_set(PR(R_ENG, T_MST, 0, MST_ATTACK), 85);
            pref_set(PR(R_ENG, T_MST, 0, MST_RELEASE), 62);
            pref_set(PR(R_ENG, T_MST, 0, MST_PUMP), 14);
            pref_set(PR(R_ENG, T_MST, 0, MST_DJF), 64);
        }
    }
    if (!restore) {
        p->swing = v->swing;
        p->komp = (uint8_t)((p->komp & ~KOMP_FORM_MASK) |
                            ((unsigned)v->form << KOMP_FORM_SHIFT));
        seq.bpm = (float)v->tempo;
        proj.set.bpm_x10 = (uint16_t)(v->tempo * 10);
    }
}

/* ---- DRAFT pattern-cast: a saved pattern remembers its instruments ----
 * The project holds ONE sound for all 32 patterns, and generating a
 * track rewrites it -- so landing on a saved rebetiko pattern after a
 * breakbeat (or the reverse) played the right notes with the wrong
 * genre's instruments unless that genre was generated again (Jiannis
 * 2026-12-19). The cast is a pure function of the generation seed, so
 * no new storage: generation stores its seed in the Synth 3 lane's
 * gen.seed (unused by the sequencer; the 303/melody lanes' seeds drive
 * section derivation, this one only showed on the GEN page), and
 * landing on an aligned generated pattern re-derives and re-seats its
 * cast. ONLY a pattern this firmware generated is re-derived: its
 * seed is recorded in pat_cast_seed at generation, and recall needs
 * the record to still match the lane. A pattern saved before this
 * draft holds the generator's final RNG state in the lane, not its
 * cast's seed -- re-deriving from that seated a different cast (a
 * tzouras where the bouzouki was: Jiannis heard the laterna again,
 * 2026-12-19), so old patterns keep the saved sound, exactly as
 * before, and there is no recall at boot either: the saved sound
 * stays until the player lands on another pattern. The match also
 * keeps undo honest: undoing a generate restores the old lane seed,
 * which no longer matches the record, so nothing is re-derived.
 * Preset tweaks after generation are captured per pattern
 * (pat_cast_ovr, persisted in the settings object's tail) and put
 * back over the cast. Manual (non-arrangement) patterns are untouched:
 * their sound stays the global one, as before. */
static int cast_aligned(void)
{
    int i, p = seq.ppat[PART_808];
    for (i = 1; i < NPARTS; i++)
        if (seq.ppat[i] != p)
            return -1;
    return p;
}
/* CAST VERSION MARKER: pat_cast_seed encodes which algorithm
 * generated the pattern, the Synth 3 lane keeping the seed itself:
 * exact record = pre-hybrid, complement = live 0.2.65/0.2.66
 * hybrid (8 combos, SYNTH 3 level 127), seed^CAST_SEED_DRAFT_XOR =
 * this draft (16 combos, track-aware, SYNTH 3 level 112). No format
 * change, no new storage. Downgrade is safe: live firmware sees a
 * draft record as a non-match and keeps the saved sound. Copy and
 * favourite copy the record; undo/redo restore the lane, so the
 * record matches again exactly when that pattern itself is back.
 * Patterns from the previous intro/ending draft carry the live
 * complement marker, so they recall with the live algorithm here --
 * that draft was never live or on a device. */
/* 0 none, 1 pre-hybrid (exact record), 2 live hybrid (complement),
 * 3 this draft (seed ^ CAST_SEED_DRAFT_XOR). The draft widened the
 * cast 8 -> 16 combos; without the version, recalling a live
 * pattern here re-derived a different cast (ChatGPT audit 2). */
static int cast_version_of(int pat)
{
    uint32_t rec = pat_cast_seed[pat];
    uint32_t lane = proj.pat[pat].bass[3].gen.seed;
    if (!rec || !lane)
        return 0;
    if (rec == lane)
        return 1;
    if (rec == ~lane)
        return 2;
    if (rec == (lane ^ CAST_SEED_DRAFT_XOR))
        return 3;
    if (rec == (lane ^ CAST_SEED_REMIX_XOR))
        return 4;
    if (rec == (lane ^ CAST_SEED_TECHNO2_XOR))
        return 5;
    if (rec == (lane ^ CAST_SEED_TECHNO_XOR))
        return 6;   /* techno cast v0, distinct marker (audit) */
    if (rec == (lane ^ CAST_SEED_TWODECK_XOR))
        return 7;   /* two-turntables, cast version 5 */
    if (rec == (lane ^ CAST_SEED_DECK10_XOR))
        return 8;   /* GREEK10 pure-techno deck */
    return 0;
}
static uint32_t cast_lane_seed(uint32_t record, uint32_t lane)
{   /* the seed itself, from either record form (manual regen /
     * variation keep the cast: the lane must get the seed back,
     * never the complement marker) */
    if (record == ~lane || record == (lane ^ CAST_SEED_DRAFT_XOR) ||
        record == (lane ^ CAST_SEED_REMIX_XOR) ||
        record == (lane ^ CAST_SEED_TECHNO2_XOR) ||
        record == (lane ^ CAST_SEED_TECHNO_XOR) ||
        record == (lane ^ CAST_SEED_TWODECK_XOR) ||
        record == (lane ^ CAST_SEED_DECK10_XOR))
        return lane;
    return record;
}
static int cast_has_cast(int pat)
{
    const pattern_t *p = &proj.pat[pat];
    return (p->komp & KOMP_ARRANGE) &&
           (p->komp & (KOMP_REBETIKO | KOMP_TECHNO)) &&
           cast_version_of(pat) != 0;
}
static void cast_note_applied(void)
{
    cast_applied[0] = proj.sound.v[T_303][1][SYNTHFM_NPARAMS];
    cast_applied[1] = proj.sound.v[T_303][2][SYNTHVA_NPARAMS];
    cast_applied[2] = proj.sound.v[T_303][2][SYNTHVA_NPARAMS + 1];
    cast_applied[3] = proj.sound.v[T_S3][0][S3_PRESET];
}
/* generation just seated this pattern's cast: record its seed (the
 * only patterns recall may ever re-derive), remember where, and the
 * pattern starts with no preset overrides of its own */
static void cast_generated(int pat, uint32_t seed)
{
    int k;
    cast_pat = (int8_t)pat;
    pat_cast_seed[pat] = seed ^ (pattern_is_reb_deck10(&proj.pat[pat])
                                     ? CAST_SEED_DECK10_XOR
                                     : (proj.pat[pat].komp & KOMP_REBETIKO)
                                     ? CAST_SEED_TWODECK_XOR
                                     : (proj.pat[pat].komp & KOMP_TECHNO)
                                     ? CAST_SEED_TECHNO_XOR
                                     : CAST_SEED_DRAFT_XOR);
    for (k = 0; k < 4; k++)
        pat_cast_ovr[pat][k] = 0;
    if (lock_applied) {
        /* A locked part kept its own sound over the new cast (round 4):
         * record the final preset choices as this pattern's overrides,
         * so recall re-seats the generation cast and then puts the
         * locked preset back, instead of losing it. */
        pat_cast_ovr[pat][0] =
            (uint8_t)(proj.sound.v[T_303][1][SYNTHFM_NPARAMS] + 1);
        pat_cast_ovr[pat][1] =
            (uint8_t)(proj.sound.v[T_303][2][SYNTHVA_NPARAMS] + 1);
        pat_cast_ovr[pat][2] =
            (uint8_t)(proj.sound.v[T_303][2][SYNTHVA_NPARAMS + 1] + 1);
        pat_cast_ovr[pat][3] =
            (uint8_t)(proj.sound.v[T_S3][0][S3_PRESET] + 1);
    }
    cast_note_applied();
}
static void cast_apply(int pat)
{
    pattern_t *p = &proj.pat[pat];
    auto_vary_t v;
    uint32_t seed = p->bass[3].gen.seed;  /* the lane seed itself */
    int version = cast_version_of(pat);   /* 1 pre, 2 live, 3 draft */
    int hybrid = version >= 2;
    int techno = (p->komp & KOMP_TECHNO) != 0;
    if (!seed)
        return;
    /* Recall: an OLD saved pattern (exact seed record) re-derives
     * its base cast -- hybrid seating suppressed in pattern.c and
     * mixer trims restore-guarded in auto_apply_vary. A HYBRID-BORN
     * pattern (complement marker) re-derives with the seating it
     * was generated with, exactly (ChatGPT audits 2026-12-20). */
    pattern_cast_version((version == 7 || version == 8) && !techno ? 5
                         : version == 5 && !techno ? 4
                         : version == 4 && !techno ? 3
                         : version == 3 || version == 4 || version == 5 || version == 6 ? 0
                         : version == 2 ? 1 : 2);
    if (techno) {
        int style = p->drum[0].rsv[0];
        if (style >= NTEC_STYLE)
            style = TEC_ACID;
        pattern_auto_vary_style(seed, style, &v);
    } else
        pattern_auto_vary_world(seed, pattern_reb_world(p), &v);
    if (version >= 3)
        pattern_cast_track(p, &v, techno, seed); /* same scoring as gen */
    if (!techno)
        pattern_deck10_vary(p, &v); /* GREEK10 Deck A cast */
    pattern_cast_version(0);
    undo_commit_maybe();                   /* what came before is its own step */
    {
        uint8_t dirty = ui.dirty;          /* a recall is not an edit: it must not
                                            * trigger the autosave (pref_set marks
                                            * dirty) and overwrite the saved project */
        auto_apply_vary(&v, techno, version, seed); /* restore=version */
        if (pat_cast_ovr[pat][0]) {        /* the player's own preset tweaks */
            pref_set(PR(R_ENG, T_303, 1, SYNTHFM_NPARAMS), pat_cast_ovr[pat][0] - 1);
            pref_set(PR(R_ENG, T_303, 2, SYNTHVA_NPARAMS), pat_cast_ovr[pat][1] - 1);
            pref_set(PR(R_ENG, T_303, 2, SYNTHVA_NPARAMS + 1), pat_cast_ovr[pat][2] - 1);
            pref_set(PR(R_ENG, T_S3, 0, S3_PRESET), pat_cast_ovr[pat][3] - 1);
            if (hybrid && techno && (v.style < 4 || v.style == 6 ||
                                     v.style == 7)) {
                /* Round 4: the hybrid mixer trims in auto_apply_vary
                 * were seated for the cast's drawn presets; when the
                 * final preset is an override (a locked part kept its
                 * sound, or the player tweaked it), re-seat Synth 2 /
                 * SYNTH 3 levels for the preset actually playing, so
                 * recall matches the generation seating. Breakbeat
                 * levels (Prodigy 49/61) are fixed and untouched. */
                int s1p = pat_cast_ovr[pat][0] - 1;
                int s2p = pat_cast_ovr[pat][2] - 1;
                int s3p = pat_cast_ovr[pat][3] - 1;
                int s1t = (s1p == 1 || s1p == 7 || s1p == 8 ||
                           s1p == 9 || s1p == 0) ? 6 :
                          (s1p == 5 || s1p == 10) ? -3 : 0;
                int s2t = (s2p == 0 || s2p == 3) ? -7 :
                          (s2p == 8 || s2p == 5) ? 5 :
                          (s2p == 7) ? 3 : 0;
                int s3lvl = 127 + ((s3p == 7) ? -5 : (s3p == 1) ? 3 : 0);
                if (s3lvl > 127)
                    s3lvl = 127;
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH, MX_LEVEL), 80 + s1t);
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH2, MX_LEVEL), 92 + s2t);
                pref_set(PR(R_ENG, T_MIX, PART_SYNTH3, MX_LEVEL), s3lvl);
            }
        }
        ui.dirty = dirty;
    }
    cast_pat = (int8_t)pat;
    cast_note_applied();
    undo_resync(&undo);                    /* a recall is not a user gesture */
    undo_user_edit = 0;
    build_pages();                         /* preset names/knobs follow the cast */
}
static void cast_tick(void)
{
    int pat;
    if (perf_testing())
        return;
    pat = cast_aligned();
    if (pat < 0) {                         /* parts on different patterns: no one cast */
        cast_pat = -2;
        return;
    }
    if (pat == cast_pat) {
        /* capture preset tweaks made on this pattern, so they are its
         * own when you come back to it */
        uint8_t now[4];
        now[0] = proj.sound.v[T_303][1][SYNTHFM_NPARAMS];
        now[1] = proj.sound.v[T_303][2][SYNTHVA_NPARAMS];
        now[2] = proj.sound.v[T_303][2][SYNTHVA_NPARAMS + 1];
        now[3] = proj.sound.v[T_S3][0][S3_PRESET];
        if (cast_has_cast(pat) &&
            (now[0] != cast_applied[0] || now[1] != cast_applied[1] ||
             now[2] != cast_applied[2] || now[3] != cast_applied[3])) {
            int k;
            for (k = 0; k < 4; k++) {
                pat_cast_ovr[pat][k] = (uint8_t)(now[k] + 1);
                cast_applied[k] = now[k];
            }
            mark_dirty();
        }
        return;
    }
    if (cast_has_cast(pat))
        cast_apply(pat);
    else
        cast_pat = (int8_t)pat;            /* old/manual pattern: the saved/global sound, as before */
}

static uint16_t reb_code_next X0X_POOL;     /* set by rebetiko_generate_code, spent once */
static uint8_t reb_code_set X0X_POOL;
static void rebetiko_generate(int auto_mode)
{
    pattern_t *p = cur_pat();
    bpart_t *mel = &p->bass[2];
    uint8_t scale = mel->gen.scale;
    int32_t code = reb_code_set ? reb_code_next : -1;
    uint32_t seed = plat_ms() ^ (ui.frame << 7) ^ ((uint32_t)seq.ppat[PART_808] << 19);
    int old_style = (p->komp & KOMP_TECHNO)
                        ? pattern_ethnic_style(p) : -1;
    uint32_t old_seed = p->bass[0].gen.seed;
    reb_code_set = 0;
    /* one undo step (gen_begin/gen_end); LOCK PART only on the JAM
     * AUTO press, and seed notes win over a melody lock that once */
    gen_begin(2, auto_mode && !ui.reb_nseed);
    if (auto_mode && !ui.reb_nseed) {
        /* AUTO draws its code first: the track is the code's, so
         * typing CG-xxxx + white 15 (or ?seed=CG-Rxxxx) remakes it.
         * Seed notes override the root, so a seeded song has no code. */
        if (code < 0) {
            code = song_code_draw();
            if (world_next) {
                /* forced world: search forward for a code whose own
                 * random draw IS this world + its canonical dromos,
                 * so the shown CG-xxxx remakes exactly this track
                 * (audit: 951/1000 codes gave another world) */
                int tries;
                for (tries = 0; tries < 10000; tries++) {
                    auto_vary_t tv;
                    pattern_auto_vary(song_seed((uint16_t)code, 2), 0, &tv);
                    if (tv.world == world_next - 1 &&
                        tv.dromos == pattern_world_dromos(world_next - 1))
                        break;
                    code = (code + 1) % 10000;
                }
            }
        }
        seed = song_seed((uint16_t)code, 2);
        song_code = (uint16_t)code;
        song_genre = 2;
    } else
        song_genre = 0;
    const uint8_t *seed_notes = ui.reb_nseed ? &ui.reb_seed[2 - ui.reb_nseed] : 0;
    int i, empty = 1;
    for (i = 0; i < NSTEPS; i++)
        if (bstep_gate(&mel->step[i]) == G_NOTE) { empty = 0; break; }
    if (empty && scale < 6)
        scale = 6;                    /* the first song: Hijaz (a chosen dromos 7-10 stays) */
    if (auto_mode) {
        /* AUTO (JAM white 15): a drawn root/tempo/cast each press;
         * seed notes still set the root (the generator continues them) */
        auto_vary_t v;
        int lroot;
        pattern_cast_version(5);          /* TWO TURNTABLES cast */
        pattern_auto_vary(seed, 0, &v);   /* random world + dromos (draft) */
        if (world_next) {                 /* forced world: canonical dromos */
            pattern_world_apply(&v, world_next - 1, seed);
            v.dromos = pattern_world_dromos(world_next - 1);
            world_next = 0;
        }
        scale = v.dromos;           /* HIJ/OUSAK/RAST/SABAH/HIJKAR, drawn */
        if (lock_active && lock_part == PART_SYNTH2 + 1 &&
            lock_lane.bass.gen.scale <= 10)
            scale = lock_lane.bass.gen.scale;   /* a locked melody keeps its dromos */
        mel->gen.density = v.density;     /* world density (was fixed 62) */
        lroot = lock_root();
        pattern_generate_rebetiko_world(p, ui.reb_nseed ? mel->gen.root
                                                  : lroot >= 0 ? (uint8_t)lroot : v.root,
                                  scale, seed, seed_notes, ui.reb_nseed, v.world);
        pattern_cast_track(p, &v, 0, seed); /* cast fits this track */
        pattern_deck10_vary(p, &v); /* GREEK10 Deck A cast */
        pattern_cast_version(0);
        rebetiko_align_parts();
        seq_jam_restart_intro(&seq, 0);  /* opens on the intro, and stays */
        ui.reb_nseed = 0;           /* the seed is spent: the next song starts fresh */
        auto_apply_vary(&v, 0, 0, seed);  /* strings lead, tempo 120-128 techno-led */
        p->bass[3].gen.seed = seed; /* pattern-cast: its instruments come back with it */
        lock_restore(p, 2);
        cast_generated(seq.ppat[PART_808], seed);
        modulation_lane_sync(seq.ppat[PART_808], -1, old_style,
                             old_seed, 0, 0);  /* leaving techno */
        gen_end(2);
        if (lock_applied) {
            char t[24];
            put_s(put_s(put_s(t, "LOCK "), PART_N[lock_part - 1]), ": NEW TRACK");
            say(t, 0);
            return;
        }
        if (lock_dropped) {
            say("LOCK OFF: NEW GENRE", 0);
            return;
        }
        if (song_genre == 2) {
            put_s(put_s(put_s(gen_banner, WORLD_NAMES[v.world]), " "),
                  TB3PO_SCALE_NAMES[scale]);
            say_long(gen_banner);
            return;
        }
    } else {
        /* OCT+ on the REBETIKO page (0.2.30): the user's knobs are
         * respected -- ROOT, tempo, presets, kompania and mixer stay as
         * set (was: everything re-drawn on every press, so a setting
         * never survived a generation). 0.2.37: the song opens on the
         * INTRO and stays there, AUTO off (was: the THEME at once) --
         * the player calls theme/answer/ending by hand on the JAM
         * page. Only the JAM white 15 AUTO track advances by itself
         * (intro 4 bars, then the sequence). The generation and
         * sound are unchanged. */
        if (empty)   /* the first song: the strings lead (a set cast is respected after) */
            pref_set(PR(R_ENG, T_303, 2, SYNTHVA_NPARAMS), 2);
        {
            /* pattern-cast: a manual regen respects the seated cast, so
             * a rebetiko pattern keeps its recorded seed across it (the
             * generator rewrites the lane seed); over another genre the
             * record is dropped -- that cast is gone */
            uint32_t keep = (p->komp & KOMP_REBETIKO)
                                ? pat_cast_seed[seq.ppat[PART_808]] : 0;
            uint32_t keep_lane = cast_lane_seed(keep, p->bass[3].gen.seed);
            pattern_generate_rebetiko_world(p, mel->gen.root, scale, seed,
                                      seed_notes, ui.reb_nseed,
                                      pattern_reb_world(p));  /* DRAFT9: SMYRNA/DUB survive manual regen */
            pat_cast_seed[seq.ppat[PART_808]] = keep;
            if (keep)
                p->bass[3].gen.seed = keep_lane;
        }
        rebetiko_align_parts();
        seq_jam_restart_intro(&seq, 0);   /* INTRO, and stay: AUTO off */
        ui.reb_nseed = 0;
        modulation_lane_sync(seq.ppat[PART_808], -1, old_style,
                             old_seed, 0, 0);  /* leaving techno */
        gen_end(2);
        /* manual regen names its world + dromos too (was a generic
         * TECHNO REBETIKO, so the world in force was invisible) */
        if (scale >= 6 && scale <= 10)   /* a dromos, not MIN/MAJ */
            put_s(put_s(put_s(gen_banner, WORLD_NAMES[pattern_reb_world(p)]), " "),
                  TB3PO_SCALE_NAMES[scale]);
    }
    if (gen_banner[0]) { say_long(gen_banner); gen_banner[0] = 0; }
    else
        say("TECHNO REBETIKO", 0);
}

/* PLAY the intro loop: the one-press tracks (JAM white 14/15/16) open on
 * the INTRO and stay there (0.2.37, the user's call) -- no automatic
 * section advance after generation. The player moves build -> drop
 * -> break by hand (white 1-4), or switches AUTO on himself (white
 * 5) and the form sequence runs from the intro. */
static void jam_intro_start(const char *what)
{
    seq.song_on = 0;                       /* sections, not the song, decide now */
    if (!seq.playing) {
        seq.song_start = 0;
        seq_start(&seq);
    }
    if (gen_banner[0]) { say_long(gen_banner); gen_banner[0] = 0; }
    else
        say_long(what);
}

/* JAM white 14: a whole techno track in this pattern -- 808
 * groove, acid 303 in front, Synth 1 bass, electronic Synth 2/3,
 * sections stored -- opening on the intro loop; the player calls
 * build/drop/break by hand or switches AUTO on (white 5). */
static uint16_t tec_code_next X0X_POOL;     /* set by techno_generate_code, spent once */
static uint8_t tec_code_set X0X_POOL;
static void techno_generate_genre(int genre)
{
    pattern_t *p = cur_pat();
    uint16_t code = tec_code_set ? tec_code_next : song_code_draw();
    uint32_t seed = song_seed(code, genre);
    auto_vary_t v;
    int old_style = (p->komp & KOMP_TECHNO)
                        ? pattern_ethnic_style(p) : -1;
    uint32_t old_seed = p->bass[0].gen.seed;
    int lane_ok = 1;
    tec_code_set = 0;
    gen_begin(genre, 1);              /* one undo step; LOCK PART captured */
    song_code = code;
    song_genre = (uint8_t)genre;
    if (genre == 3)
        pattern_auto_vary_break(seed, &v);  /* breakbeat aggressive/soft */
    else
        pattern_auto_vary(seed, 1, &v);   /* AUTO variety: drawn electronic cast */
    if (lock_root() >= 0)
        v.root = (uint8_t)lock_root();   /* a locked pitched part keeps the key */
    pattern_generate_techno(p, v.root, seed, v.style);
    pattern_cast_track(p, &v, 1, seed);     /* cast fits this track */
    rebetiko_align_parts();
    seq_jam_restart_intro(&seq, 0);   /* intro from the downbeat, and stay */
    auto_apply_vary(&v, 1, 0, seed);
    p->bass[3].gen.seed = seed;     /* pattern-cast: its instruments come back with it */
    lock_restore(p, genre);
    cast_generated(seq.ppat[PART_808], seed);
    lane_ok = modulation_lane_sync(seq.ppat[PART_808], v.style,
                                   old_style, old_seed,
                                   p->bass[0].gen.seed,
                                   lock_applied &&
                                   lock_part == PART_303A + 1);
    gen_end(genre);
    put_s(gen_banner, !lane_ok ? "MODULATION: MOTION FULL" :
          v.style == 1 ? "TECHNO DUB" :
          v.style == 2 ? "TECHNO ENERGY" :
          v.style == 3 ? "TECHNO ETHNIC" : v.style == 6 ? "TECHNO MINIMAL" :
          v.style == 7 ? "TECHNO MODULATION" :
          v.style == 4 ? "BREAKBEAT" :
          v.style == 5 ? "BREAKBEAT SOFT" : "TECHNO ACID");
    jam_intro_start(gen_banner);
    if (lock_applied) {
        char t[24];
        put_s(put_s(put_s(t, "LOCK "), PART_N[lock_part - 1]), ": NEW TRACK");
        say_long(t);
    } else if (lock_dropped)
        say_long("LOCK OFF: NEW GENRE");
}
/* load a song code (JAM SEL+digits then white 14/15/16, or the emulator's
 * ?seed=CG-T4821): the same track, drawn again from the code alone */
static void techno_generate(void) { techno_generate_genre(1); }
static void breakbeat_generate(void) { techno_generate_genre(3); }
static void techno_generate_code(uint16_t code)
{
    tec_code_next = code;
    tec_code_set = 1;
    techno_generate();
}
static void breakbeat_generate_code(uint16_t code)
{
    tec_code_next = code;
    tec_code_set = 1;
    breakbeat_generate();
}
static void rebetiko_generate_code(uint16_t code)
{
    ui.reb_nseed = 0;
    reb_code_next = code;
    reb_code_set = 1;
    rebetiko_generate(1);
}
void ui_song_code(int code, int genre)
{
    if (code < 0 || code > 9999)
        return;
    if (genre == 1)
        techno_generate_code((uint16_t)code);
    else if (genre == 3)
        breakbeat_generate_code((uint16_t)code);
    else if (genre == 2) {
        rebetiko_generate_code((uint16_t)code);
        jam_intro_start("TECHNO REBETIKO INTRO");
    } else
        return;
    mark_dirty();
}

/* JAM favourite (0.2.55, Jiannis: one button): a tap of SAVE on the JAM
 * page copies the track as it plays now -- all five parts, the
 * arrangement and the knob motion, exactly ACT_COPY -- into the next
 * empty pattern and saves the project (deferred to the stop while
 * playing, as SAVE always is). Nothing is overwritten: a pattern with
 * notes is never the target, and every tap takes the next empty
 * pattern after the current one (Jiannis 2026-12-16: SAVE again must
 * choose the third, not stop at the copy it already made). SAVE held
 * + white still pastes where you choose, SAVE + REC still clears,
 * SAVE + OCT still picks the copy bank, SAVE + knob still forgets
 * motion -- those mark SAVE used, so their release never lands here.
 * On every other page a SAVE tap is the plain save it always was. */
static void jam_favourite(void)
{
    char done[32], deferred[32];
    int i, dst = -1, used = 0;
    for (i = 0; i < NPARTS; i++)
        used |= pattern_used(&proj.pat[seq.ppat[i]]);
    if (!used) {                             /* SAVE still saves, favourite or not */
        save_project_say("SAVED (NO TRACK YET)", "NO TRACK: SAVES AT STOP");
        return;
    }
    for (i = 1; i <= NPAT && dst < 0; i++) { /* the next empty pattern, wrapping */
        int d = (seq.ppat[PART_808] + i) % NPAT, j, playing = 0;
        for (j = 0; j < NPARTS; j++)
            playing |= seq.ppat[j] == d;
        if (!playing && !pattern_used(&proj.pat[d]) &&
            !(proj.pat[d].komp & KOMP_ARRANGE))
            dst = d;
    }
    if (dst < 0) {                           /* SAVE still saves, favourite or not */
        save_project_say("SAVED (NO EMPTY PATTERN)", "NO EMPTY: SAVES AT STOP");
        return;
    }
    {
        int rc = 0;
        for (i = 0; i < NPARTS; i++)
            rc |= copy_part(dst, seq.ppat[i], i);
        proj.pat[dst].komp = proj.pat[seq.ppat[PART_808]].komp;
        proj.pat[dst].rsv[0] = proj.pat[seq.ppat[PART_808]].rsv[0];
        proj.pat[dst].rsv[1] = proj.pat[seq.ppat[PART_808]].rsv[1];
        for (i = 0; i < 4; i++)       /* pattern-cast overrides go with the favourite */
            pat_cast_ovr[dst][i] = pat_cast_ovr[seq.ppat[PART_808]][i];
        pat_cast_seed[dst] = pat_cast_seed[seq.ppat[PART_808]];
        proj.set.pat_mute[dst] =              /* the favourite keeps the track's mixer too: close
                                               * drums+bass on the copy, P1 stays open (Jiannis) */
            (uint16_t)((seq.vmute & ((1u << NDRUM) - 1u)) << NPARTS);
        for (i = 0; i < NPARTS; i++)
            if (part_muted(i))
                proj.set.pat_mute[dst] |= (uint16_t)(1u << i);
        mark_dirty();
        {
            char *q = put_i(put_s(done, rc ? "FAVOURITE -> P" : "FAVOURITE SAVED -> P"), dst + 1);
            if (rc)
                put_s(q, " MOTION FULL");
            q = put_i(put_s(deferred, "FAVOURITE -> P"), dst + 1);
            put_s(q, " AT STOP");
        }
        save_project_say(done, deferred);
    }
}

static void solo_tick(void)
{
    if (solo_state[2] && (uint16_t)(plat_ms() - solo_tap_t) > 400u)
        solo_state[2] = 0;   /* double window passed */
    if (solo_state[0] && seq.ppat[PART_808] != solo_state[1]) {
        solo_clear(1);       /* pattern changed: restore pre-solo mutes */
        solo_state[2] = 0;   /* no pending double across patterns */
    }
}
static void button_tap(int b)
{
    solo_state[2] = 0;   /* a button between two black presses: not a double */
    if (perf_testing()) {                             /* the test owns the transport: HOME or PLAY stop it */
        if ((b == B_HOME || b == B_PLAY) && perf.phase != 3)
            perf_test_abort();
        return;
    }
    if (ui.overlay == O_ASK) {                        /* a question takes SEL or HOME only */
        if (b == B_SEL) {
            ui.overlay = O_NONE;
            run_action(ui.ask_act, ui.ask_arg);
        } else if (b == B_HOME) {
            ui.overlay = O_NONE;
            say("CANCELLED", 0);
        } else
            return;
        if (ui.view == V_GLO)
            ui.overlay = O_LIST;
        return;
    }
    switch (b) {
    case B_PLAY:
        if (ui.btn & (1u << B_HOME)) {               /* HOME + PLAY: redo */
            ui.btn_used |= 1u << B_HOME;
            do_undo(1);
            break;
        }
        if (seq.playing)
            seq_stop(&seq);
        else {
            seq.song_start = ui.song_sel < song()->len ? ui.song_sel : 0;
            seq_start(&seq);
        }
        break;
    case B_REC:
        if (ui.btn & (1u << B_HOME)) {               /* HOME + REC: undo */
            ui.btn_used |= 1u << B_HOME;
            do_undo(0);
            break;
        }
        if (ui.btn & (1u << B_SAVE)) {               /* SAVE + REC: clear this part (asks) */
            char t[24];
            ui.btn_used |= 1u << B_SAVE;
            put_s(put_s(t, "CLEAR "), PART_N[ui.part]);
            ask(ACT_CLEAR_PART, ui.part, t, "IN THIS PATTERN?");
            break;
        }
        if (ui.overlay == O_NONE && (!part_view() ||
            engine_oneshot_loop_state() == OSL_ARMED ||
            engine_oneshot_loop_state() == OSL_RECORDING)) {
            /* REC LOOP everywhere (Jiannis 2026-12-22: it only worked
             * on JAM): the red REC switch arms/cancels the loop on
             * HOME/MIX/FX/SONG/GLOBAL pages too, and ends a take from
             * any page. On part/seq/gen pages REC keeps its pattern
             * recording job below, unless a take is running.
             * Armed: cancel; recording: end the take early, keeping
             * it; else arm (overdub over a playing loop). */
            int st = engine_oneshot_loop_state();
            pref_set(PR(R_ONESHOT, 4, 0, 0),
                     !(st == OSL_ARMED || st == OSL_RECORDING));
            break;
        }
        ui.rec = !ui.rec;
        if (ui.rec && is_303())
            ui.wpos[bidx()] = 0;
        say(ui.rec ? "RECORD ON: KEYS + KNOBS" : "RECORD OFF", 0);
        break;
    case B_HOME:                                      /* JAM; MIXER; 808 MIX; JAM (SONG: ENV) */
        if (ui.overlay != O_NONE || ui.view == V_GLO)
            close_overlay();
        else if (ui.view == V_HOME && cur_page() < 2) {
            *page_of(V_HOME) = (uint8_t)(cur_page() + 1);
            build_pages();
        } else {
            *page_of(V_HOME) = 0;
            set_view(V_HOME);                         /* first press, and from SONG: JAM */
        }
        break;
    case B_ENV:                                       /* simple press: SONG page (Jiannis
                                                       * 2026-12-23); held ENV unchanged
                                                       * (accent/knob default/rest set
                                                       * btn_used, so release is no tap) */
        ui.overlay = O_NONE;
        set_view(V_SONG);
        say("SONG BARS", 0);
        break;
    case B_SEL:
        if (ui.overlay == O_LIST)
            list_enter();
        else
            open_list_of_pages();
        break;
    case B_EDIT:
        if (ui.view == V_PART && ui.overlay == O_NONE)
            *page_of(V_PART) = (uint8_t)((cur_page() + 1) % pg.n);
        else {
            if (ui.view == V_MIX && ui.overlay == O_NONE)
                ui.part = ui.mixsel;
            set_view(V_PART);
        }
        break;
    case B_ARP:
        if (!is_303() && !is_drum()) {
            warn("GENERATOR: PICK 808 OR 303A", 0);
            break;
        }
        if (ui.view == V_GEN && ui.overlay == O_NONE)  /* the generator; again: its next page */
            *page_of(V_GEN) = (uint8_t)((cur_page() + 1) % pg.n);
        else
            set_view(V_GEN);
        break;
    case B_FX:
        if (ui.view == V_FX && ui.overlay == O_NONE) {
            if (perf_fx_page())        /* leaving PERFX for the next FX page: as set_view */
                perf_clear();
            *page_of(V_FX) = (uint8_t)((cur_page() + 1) % pg.n);
        } else
            set_view(V_FX);
        break;
    case B_LFO:
        if (ui.view == V_MIX && ui.overlay == O_NONE)
            *page_of(V_MIX) = (uint8_t)((cur_page() + 1) % pg.n);
        else
            set_view(V_MIX);
        break;
    case B_GLO:
        if (ui.view == V_GLO)
            close_overlay();
        else {
            set_view(V_GLO);
            open_global();
        }
        break;
    case B_SEQ:                                       /* the part's steps; again: the next page */
        if (ui.view == V_SEQ && ui.overlay == O_NONE)
            *page_of(V_SEQ) = (uint8_t)((cur_page() + 1) % pg.n);
        else
            set_view(V_SEQ);
        break;
    case B_SAVE:
        if (jam_page() && ui.overlay == O_NONE)
            jam_favourite();                 /* 0.2.55: one tap keeps the track */
        else
            save_project();
        break;
    case B_OCTUP:
    case B_OCTDN: {
        int up = b == B_OCTUP;
        if (ui.btn & (1u << B_SAVE)) {               /* SAVE + OCT: the bank a copy goes to */
            ui.btn_used |= 1u << B_SAVE;
            ui.pbank = (uint8_t)up;
            say(up ? "COPY TO P17-32" : "COPY TO P1-16", 0);
            ui.help = 0;
        } else if (steps_view() && is_303() && !ui.rec && ui.held_step >= 0) {   /* a held step: its octave */
            held_note_by(up ? 12 : -12);
        } else if (ui.view == V_GEN || jam_page()) {
            if (is_drum() || jam_page()) {
                uint32_t seed = plat_ms() ^ (ui.frame << 7) ^ ((uint32_t)seq.ppat[PART_808] << 19);
                if (reb_or_komp() || jam_page()) {
                    pattern_t *p = cur_pat();
                    if (jam_page() && (p->komp & KOMP_TECHNO)) {
                        if (up) {
                            /* JAM OCT+ on a techno track: a NEW track of
                             * the same genre (breakbeat stays breakbeat),
                             * like white 14/16. No question. */
                            if (song_genre == 3 ||
                                (pattern_ethnic_style(p) == TEC_BREAK || pattern_ethnic_style(p) == TEC_BREAK_SOFT))
                                breakbeat_generate();
                            else
                                techno_generate();
                        } else {
                            /* JAM OCT-: a new techno variation, same section/AUTO.
                             * 0.2.43: form, swing and loop length are the
                             * track's, not the variation's -- keep them,
                             * and align every part on the pattern. */
                            int sec = seq_jam_section(&seq), aut = seq_jam_auto_on(&seq);
                            float bpm = seq.bpm;
                            uint8_t swing = p->swing;
                            uint8_t form = (uint8_t)(p->komp & KOMP_FORM_MASK);
                            uint8_t loop = (uint8_t)(p->drum[0].rsv[1] & 3u);
                            {
                                uint32_t keep_lane = cast_lane_seed(
                                    pat_cast_seed[seq.ppat[PART_808]],
                                    p->bass[3].gen.seed);
                                int var_style = pattern_ethnic_style(p);
                                uint32_t var_old_seed = p->bass[0].gen.seed;
                                engine_oneshot_loop(0, 0);  /* new variation: REC LOOP clears */
                                pattern_generate_techno(p, p->bass[2].gen.root, seed,
                                                        (uint8_t)var_style);
                                modulation_lane_sync(seq.ppat[PART_808],
                                                     var_style, var_style,
                                                     var_old_seed,
                                                     p->bass[0].gen.seed, 0);
                                /* pattern-cast: a variation keeps its cast, so
                                 * the recorded seed goes back in the lane */
                                if (pat_cast_seed[seq.ppat[PART_808]])
                                    p->bass[3].gen.seed = keep_lane;
                            }
                            p->swing = swing;
                            p->komp = (uint8_t)((p->komp & ~KOMP_FORM_MASK) | form);
                            if (loop)
                                p->drum[0].rsv[1] = loop;
                            rebetiko_align_parts();
                            pattern_apply_section(p, sec, 0);
                            /* 0.2.30: a variation keeps its cast/tempo --
                             * only OCT+ / white 14 draw a new track */
                            seq.bpm = bpm;
                            proj.set.bpm_x10 = (uint16_t)(bpm * 10.0f + 0.5f);
                            seq_jam_reset(&seq, sec);
                            if (aut)
                                seq_jam_auto(&seq, 1);
                            song_genre = 0;
                            say((pattern_ethnic_style(p) == TEC_BREAK || pattern_ethnic_style(p) == TEC_BREAK_SOFT) ? "BREAKBEAT VARIATION" : "TECHNO VARIATION", 0);
                        }
                    } else if (up) {
                        if (pattern_used(p) && !(p->komp & KOMP_REBETIKO)) {
                            /* the song rewrites the whole pattern: ask first, so a
                             * track is never lost to one press (0.2.38: was only the
                             * 303A line, so an ethnic track with an empty 303 lane
                             * was cleared silently). SEL runs it, HOME says no. */
                            ask(ACT_REBETIKO, 0, "NEW TECHNO REBETIKO?", "CLEARS THIS PATTERN");
                            break;   /* nothing changed: no dirty mark */
                        }
                        rebetiko_generate(0);
                    } else if (p->komp & KOMP_TECHNO) {
                        /* 0.2.43: OCT- on the REBETIKO page over a techno
                         * track used to mutate it as rebetiko and set the
                         * komp bits. Refuse, pointing at the right page. */
                        warn("TECHNO TRACK: JAM OCT- VARIES", 0);
                        break;
                    } else if (pattern_used(p) && !(p->komp & KOMP_REBETIKO)) {
                        /* a plain pattern: ask first, as OCT+ does */
                        ask(ACT_REBETIKO, 0, "NEW TECHNO REBETIKO?", "CLEARS THIS PATTERN");
                        break;
                    } else if (!(p->komp & KOMP_REBETIKO)) {
                        warn("NO SONG YET: OCT+ MAKES ONE", 0);
                        break;
                    } else {
                        engine_oneshot_loop(0, 0);  /* mutated song: REC LOOP clears */
                        pattern_mutate_rebetiko(p, seed);
                        rebetiko_align_parts();
                        song_genre = 0;
                        say("TECHNO REBETIKO MUTATED", 0);
                    }
                } else if (up) {
                    pattern_generate_drums(&cur_pat()->drum[0], seed);
                    say("808 GROOVE GENERATED", 0);
                } else {
                    pattern_mutate_drums(&cur_pat()->drum[0], seed, 18);
                    say("808 GROOVE MUTATED", 0);
                }
            } else if (is_303()) {
                bpart_t *bp = &cur_pat()->bass[bidx()];
                if (up) {
                    char t[20];
                    bp->gen.seed = tb3po_new_seed(plat_ms() ^ (ui.frame << 7));
                    tb3po_generate(bp);
                    ui.gen_stale[bidx()] = 0;
                    put_hex(put_s(t, "NEW LINE "), bp->gen.seed & 0xFFFFu, 4);
                    say(t, 0);
                } else {
                    uint32_t r = bp->gen.seed ^ plat_ms();
                    tb3po_mutate(bp, &r);
                    ui.gen_stale[bidx()] = 0;
                    say("MUTATED", 0);
                }
            } else {
                warn("GENERATOR: PICK 808 OR 303A", 0);
                break;
            }
            mark_dirty();
        } else if (kbd_on() && steps_view()) {        /* the keyboard's octave */
            if (ui.btn & (1u << B_LFO)) {                 /* LFO + OCT: a tie; ENV + OCT: a rest */
                ui.btn_used |= 1u << B_LFO;
                bass_write(bidx(), 0, G_TIE);
            } else if (ui.btn & (1u << B_ENV)) {
                ui.btn_used |= 1u << B_ENV;
                bass_write(bidx(), 0, G_REST);
            } else {
                char t[12];
                ui.oct = (int8_t)(ui.oct + (up ? 1 : -1));
                ui.oct = ui.oct < -2 ? -2 : ui.oct > 3 ? 3 : ui.oct;
                put_i(put_s(t, "OCTAVE "), ui.oct);
                say(t, 0);
            }
        } else if (ui.view == V_HOME || ui.view == V_SONG) {   /* the pattern bank: 1-16, 17-32 */
            ui.pbank = (uint8_t)up;
            say(up ? "PATTERNS 17-32" : "PATTERNS 1-16", 0);
        } else {
            char t[20];
            int pg_ = ui.spage + (up ? 1 : -1);
            ui.spage = (uint8_t)(pg_ < 0 ? 0 : pg_ > NSTEPS / 16 - 1 ? NSTEPS / 16 - 1 : pg_);
            put_i(put_s(put_i(put_s(t, "STEPS "), ui.spage * 16 + 1), "-"), ui.spage * 16 + 16);
            say(t, 0);
        }
        break;
    }
    default: break;
    }
}

/* HOME + SEQ tapped in time: from the third tap in a row, the tempo, from the last four gaps; a pause
 * of two seconds starts over. Playing, each of those taps also takes every part to the nearest
 * quarter (seq_sync), so the beat lands on the tap. One or two taps change nothing: a stray press, or
 * the first two of a count-in, leave the tempo and the beat alone. Acts on the press, for timing. */
#define TAP_MIN 3
#define TAP_RESET 2000u
#define TAP_N 5
static void tap_tempo(void)
{
    static uint32_t t[TAP_N];
    static uint8_t n;
    uint32_t now = plat_ms();
    int i;
    if (seq.ext) {
        warn("TEMPO: FOLLOWING MIDI CLOCK", 0);
        return;
    }
    if (n && now - t[n - 1] > TAP_RESET)
        n = 0;
    if (n == TAP_N) {
        for (i = 1; i < TAP_N; i++)
            t[i - 1] = t[i];
        n--;
    }
    t[n++] = now;
    ui.touched = 4;                                   /* the TEMPO readout */
    ui.touch_until = now + 900u;
    if (n < TAP_MIN)
        return;
    if (seq.playing)
        seq_sync(&seq);
    if (now > t[0]) {
        float bpm = 60000.0f * (float)(n - 1) / (float)(now - t[0]);
        bpm = bpm < 20.0f ? 20.0f : bpm > 275.0f ? 275.0f : bpm;
        seq.bpm = (float)(int)(bpm + 0.5f);
        mark_dirty();
    }
}

static void input(void)
{
    uint32_t btn = plat_buttons(), keys = plat_keys(), ch, i;
    int e;
    cc_in_drain();                                     /* MIDI in's CCs: as their knobs (midicc.c) */
    ch = btn ^ ui.btn;
    for (i = 0; i < NB; i++) {
        uint32_t m = 1u << i;
        if (!(ch & m))
            continue;
        if (btn & m) {
            any_button = 1;
            ui.btn_used &= ~m;
            ui.down_t[i] = plat_ms();
            if (i == B_SEQ && (btn & (1u << B_HOME)) && ui.overlay != O_ASK && !perf_testing()) {
                ui.btn_used |= m | 1u << B_HOME;      /* HOME + SEQ: tap tempo (its release does nothing) */
                tap_tempo();
            } else if (i == B_REC || i == B_PLAY)             /* transport acts on the press: timing */
                button_tap((int)i);
        } else if (!(ui.btn_used & m) && i != B_REC && i != B_PLAY) {
            button_tap((int)i);
        }
    }
    if (btn || keys || btn != ui.btn || keys != ui.keys)
        ui.act_t = plat_ms();                         /* held or changed: being played */
    copy_tick(btn, keys);
    help_tick(btn, keys);
    ui.btn = btn;
    ch = keys ^ ui.keys;
    if (ch && (btn & (1u << B_ENV)))
        ui.btn_used |= 1u << B_ENV;   /* held ENV + a key: accent, no breakdown on release */
    ui.keys = keys;
    for (i = 0; i < NKEYS; i++)
        if (ch & (1u << i))
            key_event((int)i, (keys >> i) & 1u);
    build_pages();
    if (!seq.playing)                                  /* PLAY plays what is on screen: the song on SONG, */
        seq.song_on = ui.view == V_SONG;               /* else the patterns; playing, it keeps going */
    seq.song_rec = (uint8_t)(seq.song_on && ui.rec);  /* the song + REC: the song is being written */
    if (ui.overlay == O_ASK) {                         /* a question: the knobs wait */
        for (i = 0; i < NE; i++)
            enc((int)i);
        return;
    }
    if (perf_testing()) {                              /* the test owns the knobs too */
        for (i = 0; i < NE; i++)
            enc((int)i);
        return;
    }
    if ((e = enc(EN_SELECT)) != 0) {             /* SELECT: move; with HOME held: tempo */
        if (held_any_step() >= 0 && !(ui.btn & (1u << B_HOME))) {
            prob_turn(e);                             /* a step held: its chance */
        } else if (ui.btn & (1u << B_HOME)) {
            float bpm = seq.bpm + (float)accel(EN_SELECT, e, 200);
            seq.bpm = bpm < 20.0f ? 20.0f : bpm > 275.0f ? 275.0f : bpm;
            ui.btn_used |= 1u << B_HOME;
            ui.touched = 4;
            ui.touch_until = plat_ms() + 900u;
            mark_dirty();
        } else if (ui.overlay == O_LIST) {
            list_move(e > 0 ? 1 : -1);
        } else {
            int p = cur_page() + (e > 0 ? 1 : -1);
            /* MIX's three pages cycle (PARTS -> 808 MIX -> MASTER ->
             * PARTS, both ways): clamped, SELECT felt stuck at MASTER
             * and the 808 tracks were hard to get back to (0.2.21) */
            if (ui.view == V_MIX && pg.n > 0)
                p = (p + pg.n) % pg.n;
            *page_of(ui.view) = (uint8_t)(p < 0 ? 0 : p >= pg.n ? pg.n - 1 : p);
        }
    }
    if ((e = enc(EN_ALGO)) != 0) {               /* ALGORITHM: the part; in a list, the value */
        if (ui.overlay == O_LIST) {
            turn_ref(list_rows[ui.list_sel], e, EN_ALGO);
        } else if (drum_mix_page() >= 0) {
            /* 808 MIX: ALGO picks the drum instrument, cycling the 11
             * tracks and staying on the page (0.2.21: it changed part
             * and turned the page, so no instrument could be chosen
             * with the encoder -- the user's report). SELECT still
             * turns the MIX pages; PARTS/MASTER keep ALGO = part. */
            int v = ui.sel[0] + (e > 0 ? 1 : -1);
            ui.sel[0] = (uint8_t)((v + NDRUM) % NDRUM);
            build_pages();
            say("808 ", engine_voice_name(T_808, ui.sel[0]));
        } else {
            /* ALGO cycles the five parts, both ways (0.2.21: clamped at
             * the ends, the 808 could not be reached again from SYNTH 3
             * going right, nor SYNTH 3 from the 808 going left) */
            int p = ui.part + (e > 0 ? 1 : -1);
            ui.part = (uint8_t)((p + NPARTS) % NPARTS);
            if (ui.view == V_GEN && !is_303() && !is_drum())
                set_view(V_PART);
            build_pages();
            if (ui.view == V_MIX) {
                /* MIX follows on PARTS for every part, the 808 included:
                 * landing the 808 on its 808 MIX track page instead
                 * looked like ALGO had turned the page, and the part
                 * could not be found again (the user's report). The
                 * tracks are one SELECT click right from PARTS. */
                ui.mixsel = ui.part;
                *page_of(V_MIX) = 0;
                build_pages();
                say("MIXER ", PART_N[ui.part]);
            }
        }
    }
    if ((e = enc(EN_PRESET)) != 0) {             /* PRESETS: a part's screen, that part; else all five */
        int part = part_view() ? ui.part : PART_808, c = seq_cue_of(&seq, part);
        int p = (c >= 0 ? c : seq.ppat[part]) + (e > 0 ? 1 : -1);
        p = p < 0 ? 0 : p >= NPAT ? NPAT - 1 : p;
        seq_chain(&seq, 0, 0);
        if (part_view())
            seq_cue_part(&seq, part, p);
        else
            seq_cue(&seq, p);
        ui.pbank = (uint8_t)(p / 16);                 /* HOME shows the bank it is in */
    }
    for (i = 0; i < 4; i++) {
        if ((e = enc(EN_K1 + (int)i)) == 0)
            continue;
        if (lock_step() >= 0 && !synth_global_knob(pg.r[cur_page()][i])) {
            lock_turn(pg.r[cur_page()][i], e, EN_K1 + (int)i);   /* EDIT, a step held: its p-lock */
            continue;
        }
        if (ui.view == V_SEQ && is_303() && ui.held_step >= 0) {     /* SEQ, a held step's knobs edit it */
            bpart_t *bp = &cur_pat()->bass[bidx()];
            bstep_t *st = &bp->step[ui.held_step];
            ui.step_edited = 1;
            mark_dirty();
            if (i == 0) {
                held_note_by(e);
            } else if (i == 1) {
                st->flags = (uint8_t)((st->flags & ~BS_GATE_MASK) | (bstep_gate(st) + (e > 0 ? 1 : 2)) % 3);
            } else if (i == 2) {
                st->flags ^= BS_ACCENT;
            } else {
                st->flags ^= BS_SLIDE;
            }
            continue;
        }
        if (ui.btn & (1u << B_SAVE)) {                  /* SAVE + knob: forget that knob's motion */
            ui.btn_used |= 1u << B_SAVE;
            motion_forget(pg.r[cur_page()][i]);
            continue;
        }
        if (ui.btn & (1u << B_ENV)) {                   /* ENV + knob: back to its power-on value (#19) */
            pref_t r = pg.r[cur_page()][i];
            const x0x_param_t *d = pref_desc(r);
            ui.btn_used |= 1u << B_ENV;
            if (d && r.kind != R_ACT && pref_get(r) != d->def) {
                cc_hand = 1;
                pref_set(r, d->def);
                cc_hand = 0;
                motion_touch(r);
            }
        } else
            turn_ref(pg.r[cur_page()][i], e, EN_K1 + (int)i);
        ui.touched = (int8_t)i;
        ui.touch_until = plat_ms() + 900u;
    }
}

/* ================================================================== drawing === */
#define HDR_H 20
#define MAIN_Y 20
#define BAND_H 69                     /* the main area: two bands of 69 (the knob row takes the 6 below) */
#define KNOB_Y 158
#define KNOB_H 82

static uint32_t blit_hash[4];
static uint32_t knobs_last_sig;             /* draw_knobs' signature (ui_mirror_redraw resets it) */

/* A region sends only what changed, as a few rectangles: the panel has no tearing-effect
 * line the FM-1 can see, so a transfer the panel's refresh overtakes shows half old, half
 * new (the whole main area is 69 KB, longer than a refresh, so every playhead step
 * sheared), and the screen mirror (mirror.c) streams whatever is blitted, so a whole
 * 240x82 knob strip for one detent, or the bounding box of the playhead's old and new
 * columns, is kilobytes the mirror then needs a tenth of a second to send. Rows and
 * 4-pixel column blocks (8 before 0.2.48: a playhead step's rect was 32 px wide for a
 * few changed columns, ~1971 B the mirror ring cannot hold whole; 4 px blocks make it
 * ~17% smaller for +180 B of column hashes) are hashed against the last frame sent
 * (16-bit folds: a changed
 * row is missed only if its fold collides, 1 in 65536, and then only until it changes
 * again); the changed column runs over the changed row span, or the changed row runs over
 * the changed column span, whichever covers fewer pixels, are packed into the canvas
 * space past the region (the canvas holds 240x144, a region at most 240x138) and sent.
 * blit_hash[region] == 0 (a reset: boot, a redraw, the mirror's repair frame) sends the
 * region whole, full width, as the mirror's repair expects. */
#define CV_COLB (240 / 4)            /* 4-pixel column blocks (0.2.48, was 8) */
static uint16_t hdr_rowh[HDR_H], hdr_colh[CV_COLB];
static uint16_t main_rowh[2 * BAND_H], main_colh[CV_COLB];
static uint16_t knob_rowh[KNOB_H], knob_colh[CV_COLB];

static void cv_send_rect(uint32_t x, uint32_t y, uint32_t rx, uint32_t ry, uint32_t w, uint32_t h)
{
    uint16_t *spare = cv_px + 240u * cv_h;            /* past the region: packing there */
    uint32_t chunk = (CV_MAX - 240u * cv_h) / w, off; /* cannot touch the canvas source */
    if (!chunk)
        chunk = 1;
    for (off = 0; off < h; off += chunk) {
        uint32_t ch = h - off < chunk ? h - off : chunk, r, k;
        lcd_sync();                                   /* the last chunk may still DMA out */
        for (r = 0; r < ch; r++) {
            const uint16_t *src = cv_px + (ry + off + r) * 240u + rx;
            uint16_t *dst = spare + r * w;
            for (k = 0; k < w; k++)
                dst[k] = src[k];
        }
        lcd_blit(x + rx, y + ry + off, w, ch, spare);
    }
}

static void cv_commit_runs(int region, uint32_t x, uint32_t y, uint16_t *row_store,
                           uint16_t *col_store, uint32_t rows)
{
    uint16_t rowh[2 * BAND_H], colh[CV_COLB];
    uint8_t rchg[2 * BAND_H], cchg[CV_COLB];
    uint32_t r, c, k, r0 = rows, r1 = 0, c0 = CV_COLB, c1 = 0;
    uint32_t cruns = 0, rruns = 0, carea = 0, rarea = 0, bound;
    if (cv_w != 240u || cv_h != rows) {               /* not a region canvas: whole */
        cv_blit(x, y);
        return;
    }
    for (c = 0; c < CV_COLB; c++)
        colh[c] = 0;
    {
        uint32_t col32[CV_COLB];
        for (c = 0; c < CV_COLB; c++)
            col32[c] = 2166136261u;
        for (r = 0; r < rows; r++) {
            const uint16_t *q = cv_px + r * 240u;
            uint32_t hr = 2166136261u;
            for (c = 0; c < CV_COLB; c++) {
                uint32_t hc = col32[c];
                for (k = 0; k < 4u; k++) {
                    hr = (hr ^ q[k]) * 16777619u;
                    hc = (hc ^ q[k]) * 16777619u;
                }
                col32[c] = hc;
                q += 4;
            }
            rowh[r] = (uint16_t)(hr ^ (hr >> 16));
        }
        for (c = 0; c < CV_COLB; c++)
            colh[c] = (uint16_t)(col32[c] ^ (col32[c] >> 16));
    }
    if (!blit_hash[region]) {                         /* after a reset: all of it, whole */
        blit_hash[region] = 1;
        for (r = 0; r < rows; r++)
            row_store[r] = rowh[r];
        for (c = 0; c < CV_COLB; c++)
            col_store[c] = colh[c];
        cv_blit(x, y);
        return;
    }
    for (r = 0; r < rows; r++) {
        rchg[r] = (uint8_t)(rowh[r] != row_store[r]);
        row_store[r] = rowh[r];
        if (rchg[r]) {
            if (r0 == rows)
                r0 = r;
            r1 = r;
        }
    }
    for (c = 0; c < CV_COLB; c++) {
        cchg[c] = (uint8_t)(colh[c] != col_store[c]);
        col_store[c] = colh[c];
        if (cchg[c]) {
            if (c0 == CV_COLB)
                c0 = c;
            c1 = c;
        }
    }
    if (r0 == rows || c0 == CV_COLB)
        return;                                       /* nothing changed */
    bound = (c1 - c0 + 1u) * 4u * (r1 - r0 + 1u);
    for (c = c0; c <= c1;) {                          /* column runs, a 1-block gap merged */
        uint32_t a = c, b = c;
        while (b + 1u <= c1 && (cchg[b + 1u] || (b + 2u <= c1 && cchg[b + 2u])))
            b++;
        cruns++;
        carea += (b - a + 1u) * 4u * (r1 - r0 + 1u);
        c = b + 1u;
        while (c <= c1 && !cchg[c])
            c++;
    }
    for (r = r0; r <= r1;) {                          /* row runs, a 2-row gap merged */
        uint32_t a = r, b = r;
        while (b + 1u <= r1 && (rchg[b + 1u] || (b + 2u <= r1 && rchg[b + 2u]) ||
                                (b + 3u <= r1 && rchg[b + 3u])))
            b++;
        rruns++;
        rarea += (c1 - c0 + 1u) * 4u * (b - a + 1u);
        r = b + 1u;
        while (r <= r1 && !rchg[r])
            r++;
    }
    if ((cruns > 8u && rruns > 8u) || (carea * 4u > bound * 3u && rarea * 4u > bound * 3u)) {
        cv_send_rect(x, y, c0 * 4u, r0, (c1 - c0 + 1u) * 4u, r1 - r0 + 1u);
    } else if (carea <= rarea && cruns <= 8u) {
        for (c = c0; c <= c1;) {
            uint32_t a = c, b = c;
            while (b + 1u <= c1 && (cchg[b + 1u] || (b + 2u <= c1 && cchg[b + 2u])))
                b++;
            cv_send_rect(x, y, a * 4u, r0, (b - a + 1u) * 4u, r1 - r0 + 1u);
            c = b + 1u;
            while (c <= c1 && !cchg[c])
                c++;
        }
    } else {
        for (r = r0; r <= r1;) {
            uint32_t a = r, b = r;
            while (b + 1u <= r1 && (rchg[b + 1u] || (b + 2u <= r1 && rchg[b + 2u]) ||
                                    (b + 3u <= r1 && rchg[b + 3u])))
                b++;
            cv_send_rect(x, y, c0 * 4u, a, (c1 - c0 + 1u) * 4u, b - a + 1u);
            r = b + 1u;
            while (r <= r1 && !rchg[r])
                r++;
        }
    }
}
static void cv_commit(int region, uint32_t x, uint32_t y)
{
    if (region == 0)
        cv_commit_runs(region, x, y, hdr_rowh, hdr_colh, HDR_H);
    else
        cv_commit_runs(region, x, y, knob_rowh, knob_colh, KNOB_H);
}
static void cv_commit_rect(int region, uint32_t x, uint32_t y)
{
    cv_commit_runs(region, x, y, main_rowh, main_colh, 2u * BAND_H);
}

static uint16_t blend(uint16_t a, uint16_t b, int t)  /* a..b, t of 16 */
{
    int r = ((a >> 11) * (16 - t) + (b >> 11) * t) >> 4, g = (((a >> 5) & 63) * (16 - t) + ((b >> 5) & 63) * t) >> 4,
        bl = ((a & 31) * (16 - t) + (b & 31) * t) >> 4;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}
static uint16_t part_color(int p) { return p == PART_808 ? C_ACCENT : PART_COL[p]; }
static uint16_t part_col(void) { return part_color(ui.part); }
static uint16_t dim(uint16_t c, int t) { return blend(C_BLACK, c, t); }

static int32_t tw(const felucca_font_t *f, const char *s) { return text_w(f, s); }

/* a font's capital line: the first and last rows of 'H' (rounded half coverage), measured
 * once from the glyph bitmap, so text is centred on what the eye sees rather than on the
 * font's cell (which differs per face and size) */
typedef struct { const felucca_font_t *f; int8_t top, bot; } capm_t;
static capm_t capm[6];
static const capm_t *caps(const felucca_font_t *f)
{
    int i;
    for (i = 0; i < 6 && capm[i].f; i++)
        if (capm[i].f == f)
            return &capm[i];
    if (i == 6)
        i = 5;
    {
        uint32_t gi = ((uint32_t)'H' <= f->last ? 'H' : '0') - f->first, w = f->bw[gi], bpr = (w + 1u) / 2u, x, y;
        const uint8_t *gd = f->data + f->off[gi];
        int top = -1, bot = 0;
        for (y = 0; y < f->h; y++)
            for (x = 0; x < w; x++) {
                uint32_t a = gd[y * bpr + x / 2u];
                a = (x & 1u) ? (a & 15u) : (a >> 4);
                if (a >= 8u) {
                    if (top < 0)
                        top = (int)y;
                    bot = (int)y;
                }
            }
        capm[i].f = f;
        capm[i].top = (int8_t)(top < 0 ? 0 : top);
        capm[i].bot = (int8_t)bot;
    }
    return &capm[i];
}
/* parts of a line ("A 808 GR", "B 808 FL") with a real gap between them: a proportional face's
 * space is too narrow to separate them. A NULL ends the list. */
static int32_t segs(int32_t x, int32_t y, const felucca_font_t *f, uint16_t c, int32_t gap, const char *a,
                    const char *b, const char *d, const char *e)
{
    const char *p[4] = {a, b, d, e};
    int i;
    for (i = 0; i < 4 && p[i]; i++)
        x = cv_text(x, y, f, p[i], c) + gap;
    return x;
}

/* the y to draw f at so its capitals sit centred in [y0, y0 + h) */
static int32_t vc(const felucca_font_t *f, int32_t y0, int32_t h)
{
    const capm_t *m = caps(f);
    int32_t ch = m->bot - m->top + 1;
    return y0 + (h - ch + 1) / 2 - m->top;
}
/* the y to draw g at so its baseline matches f drawn at y */
static int32_t base_y(const felucca_font_t *f, int32_t y, const felucca_font_t *g)
{
    return y + caps(f)->bot - caps(g)->bot;
}
static void text_c(int32_t cx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(cx - tw(f, s) / 2, y, f, s, c);
}
static void text_r(int32_t rx, int32_t y, const felucca_font_t *f, const char *s, uint16_t c)
{
    cv_text(rx - tw(f, s), y, f, s, c);
}

/* ---- anti-aliased shapes. Coverage is 0..16; a pixel is blended over what is there. ---- */
static void px_blend(int32_t x, int32_t y, uint16_t c, uint32_t a)
{
    uint16_t *q;
    uint32_t bg;
    y += cv_oy;
    if ((uint32_t)x >= cv_w || y < cv_y0 || y >= cv_y1 || !a)
        return;
    q = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
    if (a >= 16u) {
        *q = swap16(c);
        return;
    }
    bg = swap16(*q);
    *q = swap16((uint32_t)(((((c >> 11) * a + (bg >> 11) * (16u - a)) >> 4) << 11) |
                           (((((c >> 5) & 63u) * a + ((bg >> 5) & 63u) * (16u - a)) >> 4) << 5) |
                           (((c & 31u) * a + (bg & 31u) * (16u - a)) >> 4)));
}

/* corner coverage of a radius-r quarter circle, pixel (x, y) of the r x r corner square,
 * 4 x 4 supersampled; and of its 1-px ring (for outlines). Built once. */
#define RMAX 8
static uint8_t corner_fill[RMAX + 1][RMAX][RMAX], corner_ring[RMAX + 1][RMAX][RMAX];
static void corners_init(void)
{
    int r, x, y, sx, sy;
    for (r = 1; r <= RMAX; r++)
        for (y = 0; y < r; y++)
            for (x = 0; x < r; x++) {
                int in = 0, ring = 0;
                for (sy = 0; sy < 4; sy++)
                    for (sx = 0; sx < 4; sx++) {
                        float dx = (float)r - ((float)x + (sx + 0.5f) / 4.0f);
                        float dy = (float)r - ((float)y + (sy + 0.5f) / 4.0f);
                        float d2 = dx * dx + dy * dy;
                        if (d2 <= (float)(r * r)) {
                            in++;
                            if (d2 >= (float)((r - 1) * (r - 1)))
                                ring++;
                        }
                    }
                corner_fill[r][y][x] = (uint8_t)in;
                corner_ring[r][y][x] = (uint8_t)ring;
            }
}

/* a filled rounded rectangle; r is clamped to fit */
static void rbox(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    int32_t i, j;
    if (w <= 0 || h <= 0)
        return;
    if (r > w / 2)
        r = w / 2;
    if (r > h / 2)
        r = h / 2;
    if (r > RMAX)
        r = RMAX;
    if (r < 1) {
        cv_rect(x, y, w, h, c);
        return;
    }
    cv_rect(x + r, y, w - 2 * r, h, c);
    cv_rect(x, y + r, r, h - 2 * r, c);
    cv_rect(x + w - r, y + r, r, h - 2 * r, c);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t a = corner_fill[r][j][i];
            px_blend(x + i, y + j, c, a);
            px_blend(x + w - 1 - i, y + j, c, a);
            px_blend(x + i, y + h - 1 - j, c, a);
            px_blend(x + w - 1 - i, y + h - 1 - j, c, a);
        }
}

/* a 1-px rounded outline */
static void rframe(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c)
{
    int32_t i, j;
    if (r > w / 2)
        r = w / 2;
    if (r > h / 2)
        r = h / 2;
    if (r > RMAX)
        r = RMAX;
    if (r < 1)
        r = 1;
    cv_rect(x + r, y, w - 2 * r, 1, c);
    cv_rect(x + r, y + h - 1, w - 2 * r, 1, c);
    cv_rect(x, y + r, 1, h - 2 * r, c);
    cv_rect(x + w - 1, y + r, 1, h - 2 * r, c);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t a = corner_ring[r][j][i];
            px_blend(x + i, y + j, c, a);
            px_blend(x + w - 1 - i, y + j, c, a);
            px_blend(x + i, y + h - 1 - j, c, a);
            px_blend(x + w - 1 - i, y + h - 1 - j, c, a);
        }
}

/* the radius that suits a box of height h: soft, never round */
static int32_t rad_of(int32_t h) { return h >= 30 ? 6 : h >= 18 ? 4 : h >= 9 ? 3 : 2; }
static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { rbox(x, y, w, h, rad_of(h < w ? h : w), c); }
static void frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { rframe(x, y, w, h, rad_of(h < w ? h : w), c); }

/* an anti-aliased disc of radius r (float) at (cx, cy) */
static void disc(float cx, float cy, float r, uint16_t c)
{
    int32_t x0 = (int32_t)fm_floorf(cx - r - 1.0f), x1 = (int32_t)(cx + r + 1.0f);
    int32_t y0 = (int32_t)fm_floorf(cy - r - 1.0f), y1 = (int32_t)(cy + r + 1.0f), x, y;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++) {
            float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy, d = fm_sqrtf(dx * dx + dy * dy);
            float a = fm_clampf(r - d + 0.5f, 0.0f, 1.0f);
            px_blend(x, y, c, (uint32_t)(a * 16.0f + 0.5f));
        }
}
static void dot(int32_t x, int32_t y, int32_t r, uint16_t c) { disc((float)x + 0.5f, (float)y + 0.5f, (float)r + 0.3f, c); }

/* atan2 in turns, 0..1 from +x going clockwise on screen (y down) */
static float turns(float y, float x)
{
    float ax = fm_fabsf(x), ay = fm_fabsf(y), a = ax < ay ? ax / (ay + 1e-9f) : ay / (ax + 1e-9f), s = a * a, r;
    r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;   /* atan on [0, 1] */
    if (ay > ax)
        r = 1.57079637f - r;
    if (x < 0.0f)
        r = FM_PI - r;
    if (y < 0.0f)
        r = FM_TWO_PI - r;
    return r * (1.0f / FM_TWO_PI);
}

/* a knob: a 270-degree track from 7:30 to 4:30, thickness th, anti-aliased, round ends; the
 * value filled from the start (or from the top, for a bipolar value) and a round handle */
static void arc(int32_t cx, int32_t cy, int32_t r, float v, uint16_t track, uint16_t fill, int bipolar)
{
    const float th = 3.4f, a0 = 0.375f, sweep = 0.75f;  /* start at 135 degrees, in turns */
    float ro = (float)r, ri = ro - th, rm = ro - th * 0.5f, fx = (float)cx + 0.5f, fy = (float)cy + 0.5f;
    float lo = bipolar ? (v < 0.5f ? v : 0.5f) : 0.0f, hi = bipolar ? (v < 0.5f ? 0.5f : v) : v;
    int32_t x, y;
    v = fm_clampf(v, 0.0f, 1.0f);
    for (y = -r - 1; y <= r + 1; y++)
        for (x = -r - 1; x <= r + 1; x++) {
            float dx = (float)x + 0.5f - 0.5f, dy = (float)y + 0.5f - 0.5f, d = fm_sqrtf(dx * dx + dy * dy), t, a;
            a = fm_clampf(ro + 0.5f - d, 0.0f, 1.0f) * fm_clampf(d - ri + 0.5f, 0.0f, 1.0f);
            if (a <= 0.0f)
                continue;
            t = turns(dy, dx) - a0;
            if (t < 0.0f)
                t += 1.0f;
            t /= sweep;
            if (t > 1.0f)
                continue;                              /* the gap at the bottom; the caps close it */
            px_blend(cx + x, cy + y, (t >= lo && t <= hi) ? fill : track, (uint32_t)(a * 16.0f + 0.5f));
        }
    {   /* round ends: the track's, then the fill's, then the handle */
        float e0 = (a0) * FM_TWO_PI, e1 = (a0 + sweep) * FM_TWO_PI, ev = (a0 + sweep * v) * FM_TWO_PI;
        float el = (a0 + sweep * lo) * FM_TWO_PI;
        disc(fx + fm_cosf(e0) * rm - 0.5f, fy + fm_sinf(e0) * rm - 0.5f, th * 0.5f, lo <= 0.0f && hi > 0.0f ? fill : track);
        disc(fx + fm_cosf(e1) * rm - 0.5f, fy + fm_sinf(e1) * rm - 0.5f, th * 0.5f, hi >= 1.0f ? fill : track);
        if (hi > lo)
            disc(fx + fm_cosf(el) * rm - 0.5f, fy + fm_sinf(el) * rm - 0.5f, th * 0.5f, fill);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 1.3f, C_BLACK);
        disc(fx + fm_cosf(ev) * rm - 0.5f, fy + fm_sinf(ev) * rm - 0.5f, th * 0.5f + 0.6f, C_WHITE);
    }
}

static void play_icon(int32_t x, int32_t y, uint16_t c)
{
    int32_t i, j;
    for (j = 0; j < 11; j++)                           /* a triangle, edges anti-aliased */
        for (i = 0; i < 9; i++) {
            float fy = (float)j + 0.5f - 5.5f, fx = (float)i + 0.5f;
            float edge = 8.0f - fx - fm_fabsf(fy) * 1.3f;
            float a = fm_clampf(edge * 0.7f + 0.5f, 0.0f, 1.0f) * fm_clampf(fx + 0.5f, 0.0f, 1.0f);
            px_blend(x + i, y + j, c, (uint32_t)(a * 16.0f + 0.5f));
        }
}

/* the length of the part on screen, when its keys are steps (0: they are not) */
static int steps_len(void)
{
    if (is_drum())
        return cur_pat()->drum[ui.part].len;
    if (is_303() && !ui.rec)
        return cur_pat()->bass[bidx()].len;
    return 0;
}

/* -------------------------------------------------------------- header --- */
static void draw_header(void)
{
    char b[24];
    int32_t x;
    cv_begin(240, HDR_H, C_BLACK);
    cv_rect(0, HDR_H - 1, 240, 1, C_LINE);
    if (ui.msg_until && (int32_t)(ui.msg_until - plat_ms()) > 0) {   /* what a button just did */
        box(0, 0, 240, HDR_H - 1, part_col());
        text_c(120, vc(&FONT_B, 0, HDR_H - 1), &FONT_B, ui.msg, C_BLACK);
        cv_commit(0, 0, 0);
        return;
    }
    ui.msg_until = 0;
    if (part_view()) {                                /* the part chip, then where we are */
        int32_t w = tw(&FONT_B, PART_N[ui.part]) + 12;
        box(0, 1, w, 17, part_col());
        cv_text(6, vc(&FONT_B, 1, 17), &FONT_B, PART_N[ui.part], C_BLACK);
        x = w + 6;
        if (ui.view == V_GEN)
            x = cv_text(x, vc(&FONT_S, 1, 17), &FONT_S, "TB-3PO", C_HI) + 6;
        else if (ui.view == V_SEQ)
            x = cv_text(x, vc(&FONT_S, 1, 17), &FONT_S, !kbd_on() ? "SEQ" : ui.rec ? "SEQ KEYS" : "FREE PLAY",
                        kbd_on() ? C_AMB : C_HI) + 6;
        else if (kbd_on())                            /* REC: KEYS (written); FREE PLAY: said so */
            x = cv_text(x, vc(&FONT_S, 1, 17), &FONT_S, ui.rec ? "KEYS" : "FREE PLAY", C_AMB) + 6;
    } else {
        x = cv_text(4, vc(&FONT_B, 1, 17), &FONT_B, VIEW_N[ui.view], C_HI) + 6;
        if (drum_mix_page() >= 0)                     /* MIX: 808 (whose tracks these are) */
            x = cv_text(x - 6, vc(&FONT_B, 1, 17), &FONT_B, ": 808",
                        part_color(drum_mix_page())) + 6;
    }
    {   /* the pattern of the part on screen (else the 808's), its cue; in SONG mode the bar */
        int part = part_view() ? ui.part : PART_808, cue = seq_cue_of(&seq, part);
        if (seq.song_on) {
            b[0] = 'S';
            put_i(b + 1, (seq.playing ? seq.song_pos : ui.song_sel) + 1);
            x = cv_text(132, vc(&FONT_B, 1, 17), &FONT_B, b, seq.song_rec ? RGB(255, 90, 80) : C_AMB);
        } else {
            b[0] = 'P';
            put_i(b + 1, seq.ppat[part] + 1);
            x = cv_text(132, vc(&FONT_B, 1, 17), &FONT_B, b, C_WHITE);
        }
        if (cue >= 0 && cue != seq.ppat[part] && !seq.song_on) {
            b[0] = '>';
            put_i(b + 1, cue + 1);
            cv_text(x + 2, vc(&FONT_S, 1, 17), &FONT_S, b, (ui.frame & 16u) ? C_WHITE : C_GRAY);
        } else if (seq.chain_a != seq.chain_b && !seq.song_on) {
            cv_text(x + 3, vc(&FONT_XS, 1, 17), &FONT_XS, "CHN", C_AMB);
        } else if (steps_view() && steps_len() > 16) {   /* the 16 steps the keys show */
            put_i(put_s(put_i(b, ui.spage * 16 + 1), "-"), ui.spage * 16 + 16);
            cv_text(x + 4, vc(&FONT_XS, 1, 17), &FONT_XS, b, C_GRAY);
        }
    }
    {   /* following an external clock, the measured tempo wanders a little from clock to clock: the
         * display averages it over about a second, and moves only when that is half a BPM away */
        static float avg;
        static int shown;
        float t = seq_tempo(&seq);
        if (!seq.ext || avg < 1.0f)
            avg = t;
        avg += (t - avg) * 0.03f;
        if (!seq.ext || fm_fabsf(avg - (float)shown) > 0.6f)
            shown = (int)(avg + 0.5f);
        put_i(b, shown);
    }
    text_r(212, vc(&FONT_S, 1, 17), &FONT_S, b, seq.ext ? C_AMB : C_HI);
    if (seq.playing)
        play_icon(217, 4, (eng_step[TRK_DRUM] & 3) == 0 ? C_WHITE : C_HI);
    if (ui.rec)
        dot(231, 9, 4, RGB(255, 50, 50));
    else if (ui.dirty)
        dot(233, 9, 1, C_GRAY);
    cv_commit(0, 0, 0);
}

/* -------------------------------------------------------------- the views --- */
static int step_of(int col) { return ui.spage * 16 + col; }
#define GX 27
static int32_t col_x(int c) { return GX + c * 13 + (c >> 2); }   /* a pixel between beats */

#define DROW 11                                    /* drum rows: 12 of them over both bands, a gap under */
/* JAM: the four sections big, the one playing lit, the queued one
 * blinking; below, AUTO 5 / FILL 6 / TECHNO 14 / REBETIKO 15 / BREAK 16. */
static void draw_jam(int band)
{
    int i, cur = seq_jam_section(&seq), pend = seq_jam_pending(&seq);
    int blink = (ui.frame & 8u) != 0;
    static const char *const row2[5] = {"AUTO", "FILL", "TECHNO", "REBETIKO", "BREAK"};
    static const char *const row2n[5] = {"5", "6", "14", "15", "16"};
    for (i = 0; i < 4; i++) {
        int x = 4 + (i & 1) * 118, y = (i >> 1) * 46 + 2 - band * BAND_H;
        int on = i == cur && (cur_pat()->komp & KOMP_ARRANGE);
        char num[2] = {(char)('1' + i), 0};
        if (y < -44 || y >= BAND_H)
            continue;
        box(x, y, 114, 42, on ? C_AMB : (i == pend && blink) ? dim(C_AMB, 4) : C_LINE);
        text_c(x + 57, y + 8, &FONT_B, sec_name(i), on ? C_BLACK : C_WHITE);
        if (pattern_section_edit_count(cur_pat(), i) > 0)
            text_c(x + 106, y + 4, &FONT_B, "*", on ? C_BLACK : C_AMB);
        text_c(x + 57, y + 28, &FONT_XS, num, on ? C_BLACK : C_GRAY);
    }
    for (i = 0; i < 5; i++) {
        int x = 4 + i * 47, y = 94 - band * BAND_H;
        int on = i == 0 && seq_jam_auto_on(&seq);
        const char *num = row2n[i];
        if (y < -40 || y >= BAND_H)
            continue;
        box(x, y, 44, 40, on ? C_AMB : C_LINE);
        text_c(x + 22, y + 8, &FONT_XS, row2[i], on ? C_BLACK : C_WHITE);
        text_c(x + 22, y + 24, &FONT_XS, num, on ? C_BLACK : C_GRAY);
    }
    if (band == 0) {                       /* REC LOOP state, over the section seam */
        static const char *const ST_N[5] = {"", "REC ARMED", "RECORDING",
                                            "LOOP PLAYING", "LOOP MUTED"};
        int st = engine_oneshot_loop_state();
        if (st > OSL_EMPTY && st <= OSL_MUTED &&
            (st != OSL_ARMED || blink)) {
            char t[28], *q = put_s(t, ST_N[st]);
            q = put_s(q, "  ");
            put_s(q, OS_BARS_N[os_cfg[6] & 3]);
            box(55, 0, 130, 13, C_BLACK);
            frame(55, 0, 130, 13, st == OSL_RECORDING ? RGB(255, 50, 50) : C_AMB);
            text_c(120, 2, &FONT_XS, t, st == OSL_RECORDING ? RGB(255, 80, 80) : C_AMB);
        }
    }
    if (band == 1) {                       /* black 1-5: the five channels, open lit */
        int p;
        for (p = 0; p < NPARTS; p++) {
            int x = 4 + p * 47, y = 122 - band * BAND_H;
            box(x, y, 43, 12, part_muted(p) ? C_LINE : dim(part_color(p), 3));
            text_c(x + 21, y + 2, &FONT_XS, PART_S[p], part_muted(p) ? C_DIM : C_WHITE);
        }
    }
}

static void draw_drum(int band)
{
    int k = ui.part, v, c, len = cur_pat()->drum[k].len;
    const dpart_t *d = &cur_pat()->drum[k];
    int ph = seq.playing ? eng_step[TRK_DRUM + k] : -1;
    uint16_t col = part_col(), on_dim = dim(col, 8);
    uint32_t lmarks = lock_marks(k == PART_808 ? T_808 : T_808, ui.sel[k], ui.spage * 16) |
                      lock_marks(T_PROB, k << 4 | ui.sel[k], ui.spage * 16);
    for (v = 0; v <= NDRUM; v++) {
        int y = v * DROW + 1 - band * BAND_H, sel = v < NDRUM && v == ui.sel[k];
        const char *nm = v < NDRUM ? engine_voice_name(k == PART_808 ? T_808 : T_808, v) : "AC";
        const uint32_t *bits = v < NDRUM ? d->hit[v] : d->accent;
        int muted = v < NDRUM && ((seq.mute | seq.vmute) & (1u << (k * NDRUM + v)));
        if (y < -DROW || y >= BAND_H)
            continue;
        if (sel)
            box(0, y - 1, 24, DROW, col);
        cv_text(5, vc(&FONT_XS, y - 1, DROW - 1), &FONT_XS, nm, sel ? C_BLACK : muted ? C_LINE : v < NDRUM ? C_GRAY : C_WHITE);
        for (c = 0; c < 16; c++) {
            int s = step_of(c), x = col_x(c), hit = s < NSTEPS && sm_get(bits, s);
            if (s >= len) {
                cv_rect(x + 5, y + 3, 2, 2, C_LINE);
                continue;
            }
            if (v == NDRUM) {                          /* the accent row: white marks */
                if (hit)
                    box(x + 2, y + 1, 8, 6, C_WHITE);
                else
                    rbox(x + 2, y + 3, 8, 2, 1, C_LINE);
                continue;
            }
            box(x, y, 12, DROW - 2, hit ? (muted ? C_DIM : sel ? col : on_dim) : (s == ph ? C_DIM : C_LINE));
            if (hit && s == ph)
                box(x + 2, y + 2, 8, DROW - 6, C_WHITE);
            if (hit && sel && ((lmarks >> c) & 1u))      /* the step's own values (p-locks): a notch */
                cv_rect(x + 8, y + 1, 3, 3, C_BLACK);
        }
    }
}

#define ROLL_TOP 4                                 /* the 303's line: from here (both bands) ... */
#define ROLL_BOT 92                                /* ... to here; then AC, SL and the step's line */
static int note_y(int n, int lo, int hi) { return ROLL_BOT - (n - lo) * (ROLL_BOT - ROLL_TOP) / (hi - lo); }

/* the note step s sounds: a TIE holds the note of the NOTE it follows (its own is not played) */
static int held_note_of(const bpart_t *bp, int s)
{
    int k;
    for (k = 0; k < bp->len && bstep_gate(&bp->step[s]) == G_TIE; k++)
        s = s ? s - 1 : bp->len - 1;
    return bp->step[s].note;
}

static void draw_303(int band, int gen)
{
    int b = bidx(), c, o = band * BAND_H, n;       /* o: drawn in the screen's rows, minus the band's */
    const bpart_t *bp = &cur_pat()->bass[b];
    int ph = seq.playing ? eng_step[TRK_BASS0 + b] : -1, lo = 127, hi = 0;
    uint16_t col = part_col();
    uint32_t lmarks = gen ? 0 : lock_marks(-1, -1, ui.spage * 16);
    char t[40], *q = t;
    (void)gen;
    for (c = 0; c < bp->len && c < NSTEPS; c++)
        if (bstep_gate(&bp->step[c]) != G_REST) {
            if (bp->step[c].note < lo)
                lo = bp->step[c].note;
            if (bp->step[c].note > hi)
                hi = bp->step[c].note;
        }
    if (lo > hi)
        lo = hi = 12 * (bp->gen.base_oct + 1) + bp->gen.root;
    lo -= 2;
    hi += 2;
    if (hi - lo < 14)
        hi = lo + 14;
    for (n = lo; n <= hi; n++)                     /* the line: pitch by height, the root's octaves ruled */
        if ((n - bp->gen.root) % 12 == 0) {
            int y = note_y(n, lo, hi) - o;
            put_note(t, n);
            cv_rect(GX, y + 2, 213, 1, C_LINE);
            cv_text(1, y - 4, &FONT_XS, t, C_DIM);
        }
    for (c = 0; c < 16; c++) {
        int s = step_of(c), x = col_x(c), g;
        const bstep_t *st = &bp->step[s < NSTEPS ? s : 0];
        if (s >= bp->len) {
            cv_rect(x + 5, ROLL_BOT + 4 - o, 2, 2, C_LINE);
            continue;
        }
        g = bstep_gate(st);
        if (s == ph)
            cv_rect(x, ROLL_TOP - 4 - o, 12, ROLL_BOT - ROLL_TOP + 10, dim(col, 2));
        if (g != G_REST) {
            int hn = held_note_of(bp, s), y = note_y(hn, lo, hi) - o;
            uint16_t fc = s == ui.held_step ? C_WHITE : (st->flags & BS_ACCENT) ? col : dim(col, 9);
            box(x, y, 12, 5, fc);
            if ((lmarks >> c) & 1u)                  /* the step's own values (p-locks): a notch */
                cv_rect(x + 5, y - 3, 2, 2, C_WHITE);
            if (g == G_TIE && c > 0)                 /* a tie: one brick with the note it holds */
                cv_rect(col_x(c - 1) + 6, y, x - col_x(c - 1), 5, fc);
            if ((st->flags & BS_SLIDE) && c < 15) {
                int nx = s + 1 < bp->len ? s + 1 : 0, ny = note_y(bp->step[nx].note, lo, hi) - o;
                cv_line(x + 11, y + 2, x + 14, ny + 2, C_WHITE);
            }
        }
        rbox(x + 1, 101 - o, 10, 4, 2, g && (st->flags & BS_ACCENT) ? C_WHITE : C_LINE);   /* its accent, its slide */
        rbox(x + 1, 113 - o, 10, 4, 2, g && (st->flags & BS_SLIDE) ? col : C_LINE);
    }
    cv_text(3, vc(&FONT_XS, 99, 8) - o, &FONT_XS, "AC", C_GRAY);
    cv_text(3, vc(&FONT_XS, 111, 8) - o, &FONT_XS, "SL", C_GRAY);
    if (ui.held_step >= 0 || ui.rec) {   /* the step held (or being written) */
        int s = ui.held_step >= 0 ? ui.held_step : ui.wpos[b];
        const bstep_t *st = &bp->step[s];
        q = put_s(q, ui.held_step >= 0 ? "STEP " : "WRITE ");
        q = put_i(q, s + 1);
        q = put_s(q, "  ");
        q = put_note(q, held_note_of(bp, s) + bp->transpose - 24);
        if (bstep_gate(st) == G_TIE)
            q = put_s(q, " TIE");
        if (st->flags & BS_ACCENT)
            q = put_s(q, " ACC");
        if (st->flags & BS_SLIDE)
            put_s(q, " SLIDE");
        cv_text(4, vc(&FONT_B, 122, 16) - o, &FONT_B, t, C_WHITE);
    } else {                                           /* else the line's scale and seed */
        char t2[16];
        q = put_s(q, ROOT_N[bp->gen.root % 12]);
        q = put_s(q, " ");
        put_s(q, TB3PO_SCALE_NAMES[bp->gen.scale % TB3PO_NSCALES]);
        put_hex(put_s(t2, "SEED "), bp->gen.seed & 0xFFFFu, 4);
        segs(4, vc(&FONT_S, 122, 16) - o, &FONT_S, C_GRAY, 18, t, t2, 0, 0);
    }
}

static void lane(int y, int p, uint32_t bits, int ph, int len, int base);
/* SYNTH 3's SYNTH page (v19): preset on knob 1, NOT on white keys; lane below */
static void draw_synth3(int band)
{
    int i, preset = proj.sound.v[T_S3][0][S3_PRESET] % SYNTH3_PRESETS;
    uint16_t col = part_color(PART_SYNTH3);
    if (band == 0) {
        for (i = 0; i < SYNTH3_PRESETS; i++) {
            int x = 4 + (i & 1) * 120, y = 2 + (i >> 1) * 13, on = i == preset;
            if (on)
                box(x - 2, y - 1, 116, 12, dim(col, 4));
            cv_text(x, y, &FONT_XS, synth3_preset_name(i), on ? C_WHITE : C_GRAY);
        }
    } else {
        const bpart_t *bp = &pat_of(PART_SYNTH3)->bass[3];
        uint32_t bits = 0;
        int s, base = seq.playing ? (eng_step[TRK_BASS0 + 3] & ~15) : 0;
        for (s = 0; s < 16; s++)
            if (bstep_gate(&bp->step[base + s]) != G_REST)
                bits |= 1u << s;
        lane(2, PART_SYNTH3, bits, eng_step[TRK_BASS0 + 3], bp->len, base);
        cv_text(4, 24, &FONT_B, synth3_preset_name(preset), C_HI);
        cv_text(4, 46, &FONT_XS, "KNOB 1: PRESET - WHITE: STEPS", C_DIM);
    }
}

/* a part's lane on HOME: the 16 steps of the page its playhead is on (bits: those 16, from base) */
static void lane(int y, int p, uint32_t bits, int ph, int len, int base)
{
    int c, muted = part_muted(p);
    cv_text(3, y, &FONT_XS, PART_S[p], muted ? C_DIM : part_color(p));
    for (c = 0; c < 16 && base + c < len; c++) {
        uint16_t fc = (bits >> c & 1u) ? (muted ? C_DIM : part_color(p)) : C_LINE;
        box(col_x(c), y + 2, 12, 9, fc);
        if (seq.playing && (ph & 15) == c)
            rbox(col_x(c) + 2, y + 12, 8, 2, 1, C_WHITE);
    }
}

static void draw_drum_mix(int band, int k);
static void draw_home(int band)
{
    int p, c;
    if (drum_mix_page() >= 0) {        /* 808 faders, as on LFO/MIX */
        draw_drum_mix(band, 0);
        return;
    }
    if (mixer_page()) {                /* five channel strips; black 1-5 pick, again mutes */
        if (band == 0) {
            for (p = 0; p < NPARTS; p++) {
                int x = 6 + p * 44, lvl = proj.sound.v[T_MIX][p][MX_LEVEL];
                int pk = eng_peak[p] * 58 / 32768, flt = proj.sound.v[T_MIX][p][MX_FILTER];
                if (p == ui.mixsel)
                    box(x - 2, 0, 36, BAND_H, dim(part_color(p), 3));
                rbox(x + 13, 4, 6, 58, 3, C_LINE);
                if (pk > 1)
                    rbox(x + 13, 62 - pk, 6, pk, 3, part_muted(p) ? C_DIM : part_color(p));
                rbox(x + 6, 61 - lvl * 58 / 127, 20, 3, 1, C_WHITE);
                if (flt < 60 || flt > 68)    /* its DJ filter is on: LP left, HP right */
                    cv_text(x + 4, 64, &FONT_XS, flt < 60 ? "LP" : "HP", C_AMB);
            }
        } else {
            char t[36], *q;
            for (p = 0; p < NPARTS; p++)
                text_c(6 + p * 44 + 16, 0, &FONT_XS, PART_S[p],
                       part_muted(p) ? C_LINE : part_color(p));
            q = put_s(put_s(t, "KNOBS: "), PART_N[ui.mixsel]);
            if (part_muted(ui.mixsel))
                put_s(q, " (MUTED)");
            cv_text(4, 18, &FONT_B, t, C_HI);
            cv_text(4, 42, &FONT_XS, "BLACK 1-5: CHANNEL, AGAIN: MUTE", C_DIM);
            cv_text(4, 54, &FONT_XS, "FILTER CENTRE OFF, LEFT LP, RIGHT HP", C_DIM);
        }
        return;
    }
    if (oneshot_page()) {               /* the sixteen sounds, the last one lit */
        int i;
        for (i = 0; i < 8; i++) {
            int snd = band * 8 + i, x = 4 + (i & 3) * 60, y = 4 + (i >> 2) * 30;
            int last = snd == os_cfg[4], held = (ui.keys >> WHITE_KEY[snd]) & 1u;
            char num[4];
            if (last || held)
                box(x - 2, y - 2, 56, 26, dim(C_AMB, held ? 4 : 7));
            put_i(num, snd + 1);
            cv_text(x, y, &FONT_XS, num, C_DIM);
            cv_text(x, y + 11, &FONT_XS, oneshot_name(snd), last || held ? C_WHITE : C_GRAY);
        }
        if (band == 1 && oneshot_rec_page()) {
            static const char *const ST_N[5] = {"LOOP EMPTY", "REC ARMED",
                                                "RECORDING", "LOOP PLAYING", "LOOP MUTED"};
            char t[40], *q;
            int st = engine_oneshot_loop_state();
            q = put_s(t, ST_N[st > 4 ? 0 : st]);
            q = put_s(q, "  ");
            q = put_s(q, OS_BARS_N[os_cfg[6] & 3]);
            q = put_s(q, "  ");
            q = put_i(q, engine_oneshot_loop_count());
            put_s(q, " HITS");
            cv_text(4, 58, &FONT_XS, t, st == OSL_RECORDING ? C_AMB : C_DIM);
        } else if (band == 1)
            cv_text(4, 58, &FONT_XS, "BLACK 1-11: THROW THE LAST SOUND", C_DIM);
        return;
    }
    if (band == 0) {                                   /* the 16 patterns; in each, a bar per part playing it */
        int cue = seq_cue_of(&seq, PART_808), c0 = ui.pbank * 16;
        for (c = c0; c < c0 + 16; c++) {
            int x = 4 + (c - c0) * 14 + (c - c0 >= 8 ? 4 : 0);
            int in_chain = seq.chain_a != seq.chain_b &&
                           c >= (seq.chain_a < seq.chain_b ? seq.chain_a : seq.chain_b) &&
                           c <= (seq.chain_a < seq.chain_b ? seq.chain_b : seq.chain_a);
            box(x, 3, 12, 18, pattern_used(&proj.pat[c]) ? C_DIM : C_LINE);
            for (p = 0; p < NPARTS; p++) {               /* a line per part with notes here: bright where it */
                int used = part_used(&proj.pat[c], p);   /* plays now; a part playing it empty, a faint one */
                if (used || seq.ppat[p] == c)
                    rbox(x + 2, 5 + p * 3, 8, 2, 1, seq.ppat[p] == c ? (used ? part_color(p) : dim(part_color(p), 4))
                                                                     : dim(part_color(p), 7));
            }
            if (c == cue && c != seq.ppat[PART_808] && (ui.frame & 16u))
                frame(x - 1, 2, 14, 20, C_WHITE);
            if (in_chain)
                cv_rect(x, 30, 12, 2, C_AMB);
            if ((c & 3) == 0) {                         /* every fourth: its number (and so the bank) */
                char t[4];
                put_i(t, c + 1);
                cv_text(x + 1, 21, &FONT_XS, t, ui.pbank ? C_AMB : C_GRAY);
            }
        }
        for (p = 0; p < NKIT; p++) {
            const dpart_t *d = &pat_of(PART_808)->drum[0];
            uint32_t bits = 0;
            int v, base = seq.playing ? (eng_step[TRK_DRUM + p] & ~15) : 0;
            for (v = 0; v < NDRUM; v++)
                bits |= d->hit[v][base >> 5] >> (base & 31);
            lane(32 + p * 16, p, bits & 0xFFFFu, eng_step[TRK_DRUM + p], d->len, base);
        }
    } else {
        for (p = PART_303A; p < NPARTS; p++) {
            uint32_t bits = 0;
            int s;
            const bpart_t *bp = &pat_of(p)->bass[p - NKIT];
            int base = seq.playing ? (eng_step[TRK_BASS0 + p - NKIT] & ~15) : 0;
            for (s = 0; s < 16; s++)
                if (bstep_gate(&bp->step[base + s]) != G_REST)
                    bits |= 1u << s;
            lane((p - PART_303A) * 16 + 1, p, bits, eng_step[TRK_BASS0 + p - NKIT], bp->len, base);
        }
    }
}

/* SONG: a table of bars, twelve rows across the two bands (the first is the heading) */
static void draw_song(int band)
{
    const song_t *sg = song();
    int r, p, top = ui.song_sel > 5 ? ui.song_sel - 5 : 0;
    for (r = 0; r < 6; r++) {
        int row = band * 6 + r, y = r * 11, k = top + row - 1;
        char t[8];
        if (row == 0) {                                /* the heading */
            cv_text(4, vc(&FONT_XS, y, 11), &FONT_XS, "BAR", C_GRAY);
            for (p = 0; p < NPARTS; p++)
                text_c(58 + p * 36, vc(&FONT_XS, y, 11), &FONT_XS, PART_S[p], part_color(p));
            continue;
        }
        if (k > sg->len || k >= NSONG)
            break;
        if (k == ui.song_sel)
            box(0, y, 236, 11, C_LINE);
        put_i(t, k + 1);
        cv_text(4, vc(&FONT_XS, y, 11), &FONT_XS, t, k == ui.song_sel ? C_WHITE : C_GRAY);
        if (seq.song_on && seq.playing && k == seq.song_pos)
            play_icon(26, y + 1, seq.song_rec ? RGB(255, 80, 70) : C_WHITE);
        if (k == sg->len) {                            /* one past the end: where the song grows */
            cv_text(50, vc(&FONT_XS, y, 11), &FONT_XS, k ? "END" : "EMPTY: WHITE KEYS ADD BARS", C_DIM);
            continue;
        }
        for (p = 0; p < NPARTS; p++) {
            int muted = sg->bar[k].mute >> p & 1u;
            t[0] = 'P';
            put_i(t + 1, sg->bar[k].pat[p] + 1);
            text_c(58 + p * 36, vc(&FONT_XS, y, 11), &FONT_XS, muted ? "-" : t, muted ? C_DIM : part_color(p));
        }
        if (SONG_REP(&sg->bar[k]) > 1) {               /* a bar played more than once: x2 .. x8 */
            t[0] = 'x';
            put_i(t + 1, SONG_REP(&sg->bar[k]));
            text_r(238, vc(&FONT_XS, y, 11), &FONT_XS, t, C_WHITE);
        }
    }
}

static void draw_fx(int band)
{
    int p;
    if (perf_fx_page()) {                            /* the 16 effects in four rows of four */
        int row;
        for (row = 0; row < 2; row++) {
            int rr = band * 2 + row;
            for (p = 0; p < 4; p++) {
                int fx = rr * 4 + p, x = 4 + p * 60, y = 4 + row * 24;
                int on = (seq.perf16 >> fx) & 1u, lat = (pf_latched >> fx) & 1u;
                char num[4];
                if (on)
                    box(x - 2, y - 2, 56, 20, dim(C_AMB, lat ? 5 : 3));
                put_i(num, fx + 1);
                cv_text(x, y, &FONT_XS, num, C_DIM);
                cv_text(x, y + 10, &FONT_S, FX16_NAMES[fx], on ? C_WHITE : C_GRAY);
            }
        }
        if (band == 1)
            cv_text(4, 54, &FONT_XS, "HOLD: EFFECT  2xTAP: LATCH  BLACK: THROW FX", C_GRAY);
        return;
    }
    if (band == 0) {                                   /* five parts x reverb / delay */
        cv_text(52, 0, &FONT_XS, "REVERB", C_GRAY);
        cv_text(148, 0, &FONT_XS, "DELAY", C_GRAY);
        for (p = 0; p < NPARTS; p++) {
            int y = 14 + p * 11, rv = proj.sound.v[T_MIX][p][1], dl = proj.sound.v[T_MIX][p][2];
            cv_text(3, y - 2, &FONT_XS, PART_S[p], part_color(p));
            rbox(52, y + 2, 88, 6, 3, C_LINE);
            if (rv)
                rbox(52, y + 2, 6 + rv * 82 / 127, 6, 3, part_color(p));
            rbox(148, y + 2, 88, 6, 3, C_LINE);
            if (dl)
                rbox(148, y + 2, 6 + dl * 82 / 127, 6, 3, part_color(p));
        }
    } else {
        char a[16], u[8], t[40], *q;
        pref_value(PR(R_ENG, T_FX, 0, FX_DL_TIME), a, u);
        q = put_s(put_s(t, "DELAY "), a);
        pref_value(PR(R_ENG, T_FX, 0, FX_DL_TYPE), a, u);
        put_s(put_s(q, "  "), a);
        cv_text(4, 4, &FONT_B, t, C_HI);
        {
            char t2[20];
            put_s(put_i(put_s(t, "FEEDBACK "), proj.sound.v[T_FX][0][FX_DL_FDBK] * 100 / 127), "%");
            put_i(put_s(t2, "REVERB "), proj.sound.v[T_FX][0][FX_RV_DECAY] * 100 / 127);
            segs(4, 24, &FONT_S, C_GRAY, 18, t, t2, 0, 0);
            (void)q;
        }
    }
}

/* MIX, a drum machine's page: its eleven tracks' levels (and pans), the selected one lit */
static void draw_drum_mix(int band, int k)
{
    int t = T_808, v, o = band * BAND_H;
    uint16_t col = part_color(k);
    for (v = 0; v < NDRUM; v++) {
        int x = 4 + v * 21, sel = v == ui.sel[k];
        pref_t lv = find_ref(t, v, "Level"), pn = find_ref(t, v, "Pan");
        int l = lv.kind ? proj.sound.v[t][v][lv.c] : 0, pa = pn.kind ? proj.sound.v[t][v][pn.c] : 64;
        int muted = (seq.mute | seq.vmute) & (1u << (k * NDRUM + v)), fh = 96, f = l * fh / 127;
        if (sel)
            box(x, 0 - o, 19, 134, dim(col, 3));
        rbox(x + 7, 4 - o, 5, fh, 2, C_LINE);
        if (f)                                        /* the level, dim; a hit lights it up to the level */
            rbox(x + 7, 4 + fh - f - o, 5, f, 2, muted ? C_DIM : dim(col, sel ? 6 : 4));
        {
            int hf = f * eng_hit[k][v] / 255;
            if (hf > 1 && !muted)
                rbox(x + 7, 4 + fh - hf - o, 5, hf, 2, sel ? C_WHITE : col);
        }
        text_c(x + 10, vc(&FONT_XS, 104, 12) - o, &FONT_XS, engine_voice_name(t, v), sel ? C_WHITE : muted ? C_LINE : C_GRAY);
        rbox(x + 3, 123 - o, 13, 3, 1, C_LINE);          /* the pan, a mark from the middle */
        rbox(x + 3 + (pa * 10) / 127, 121 - o, 3, 7, 1, sel ? C_WHITE : C_GRAY);
    }
}

static void draw_mix(int band)
{
    int p;
    if (drum_mix_page() >= 0) {
        draw_drum_mix(band, drum_mix_page());
        return;
    }
    if (band == 0 && cur_page() == pg.n - 1) {         /* MASTER: the level over the last moments, not */
        static uint8_t hist[98];                       /* the parts (it shows the pump and the comp) */
        static uint8_t hw;
        int x, pk = 0;
        for (p = 0; p < NPARTS; p++)
            pk = eng_peak[p] > pk ? eng_peak[p] : pk;
        hist[hw++ % 98u] = (uint8_t)(pk * 62 / 32768);
        for (x = 0; x < 98; x++) {
            int h = hist[(hw + (unsigned)x) % 98u];
            cv_rect(4 + x * 2, 66 - h, 2, h + 1, part_col());
        }
    }
    if (band == 0 && cur_page() != pg.n - 1) {         /* channel strips */
        for (p = 0; p < NPARTS; p++) {
            int x = 6 + p * 38, lvl = proj.sound.v[T_MIX][p][0], pk = eng_peak[p] * 64 / 32768;
            if (cur_page() == 0 && p == ui.mixsel)       /* PARTS: the part the knobs set */
                box(x - 2, 0, 30, BAND_H, dim(part_color(p), 3));
            rbox(x + 10, 4, 6, 64, 3, C_LINE);
            if (pk > 1)
                rbox(x + 10, 68 - pk, 6, pk, 3, part_muted(p) ? C_DIM : part_color(p));
            rbox(x + 4, 67 - lvl * 64 / 127, 18, 3, 1, C_WHITE);
        }
    }
    if (band == 0) {                                   /* the master's gain reduction */
        {
            int gr = (int)(engine_gr_db() * 64.0f / 24.0f);
            gr = gr > 64 ? 64 : gr;
            rbox(206, 4, 8, 64, 4, C_LINE);
            if (gr > 1)
                rbox(206, 4, 8, gr, 4, RGB(255, 80, 60));
            cv_text(218, 2, &FONT_XS, "GR", C_GRAY);
        }
    } else {
        char t[24], a[12], u[8], *q;
        for (p = 0; p < NPARTS && cur_page() != pg.n - 1; p++)   /* the strips' names (not on MASTER) */
            text_c(6 + p * 38 + 13, 0, &FONT_XS, PART_N[p], part_muted(p) ? C_LINE : part_color(p));
        if ((int)(engine_gr_db() + 0.5f))
            put_s(put_i(put_s(t, "COMP -"), (int)(engine_gr_db() + 0.5f)), "dB");
        else
            put_s(t, "COMP 0dB");
        cv_text(4, 20, &FONT_B, t, engine_gr_db() > 0.5f ? RGB(255, 110, 90) : C_GRAY);
        pref_value(PR(R_ENG, T_MST, 0, MST_PUMP), a, u);
        q = put_s(put_s(t, "PUMP "), a);
        put_s(q, u);
        cv_text(124, 20, &FONT_B, t, proj.sound.v[T_MST][0][MST_PUMP] ? C_HI : C_GRAY);
        put_s(put_i(a, (int)plat_cpu_pct()), "%");
        cv_text(4, 50, &FONT_XS, "AUDIO LOAD", C_DIM);
        cv_text(70, 50, &FONT_XS, a, plat_cpu_pct() > 85u ? RGB(255, 60, 60) : C_GRAY);
        if (engine_guard_level() > 0) {               /* the overload guard, graded L1-L3 */
            char gt[10];
            put_i(put_s(gt, "GUARD L"), engine_guard_level());
            cv_text(100, 50, &FONT_XS, gt, C_AMB);
        }
    }
}

/* PERF: the live window, or the test's progress and table */
static char *put_pct10(char *q, int v)                /* 123 -> "12.3%" */
{
    q = put_i(q, v / 10);
    *q++ = '.';
    q = put_i(q, v % 10);
    return put_s(q, "%");
}
static void draw_perf(int band)
{
    static const char *const SN[ENG_PROF_N] = {"808", "303A", "SYNTH 1", "SYNTH 2", "SYNTH 3", "FX", "MASTER", "SEQ", "MIX"};
    char t[40], *q;
    int k;
    if (band == 0) {
        q = put_s(t, "CLOCK ");
        if (perf.mhz10) {
            q = put_i(q, perf.mhz10 / 10);
            put_s(q, " MHz");
        } else
            put_s(q, plat_cycles_cpu() ? "..." : "? (NO CYCLE COUNTER)");
        cv_text(4, 2, &FONT_B, t, C_WHITE);
        q = put_i(t, plat_sysvdd_mv() / 1000);        /* SYSVDD / VDC14 as X0X set them (fm1_sys.h), under the cores */
        *q++ = '.';
        q = put_i(q, plat_sysvdd_mv() / 10 % 100);
        q = put_i(put_s(q, " / "), plat_vdc14_mv() / 1000);
        *q++ = '.';
        q = put_i(q, plat_vdc14_mv() / 10 % 100);
        put_s(q, "V");
        text_r(236, 14, &FONT_XS, t, C_DIM);
        if (plat_cpu2_on())                           /* the cores: one after the second gave up (fm1-x0x#10) */
            text_r(236, 4, &FONT_XS, "2 CORES", C_GRAY);
        else {
            q = put_s(t, "1 CORE");
            if (plat_cpu2_gave_up() == 1)
                put_i(put_s(q, ": BAD READS "), (int)plat_cpu2_bad());
            else if (plat_cpu2_gave_up() == 2)
                put_s(q, ": 2ND TIMED OUT");
            else if (plat_cpu2_gave_up() == 3)
                put_s(q, " TILL POWER-OFF");
            else if (proj.set.one_core)
                put_s(q, " (GLO)");
            text_r(236, 4, &FONT_XS, t, plat_cpu2_gave_up() ? RGB(255, 80, 60) : C_GRAY);
        }
        if (perf.test >= 0) {
            int done = perf.phase == 4;
            q = put_s(t, done ? "PERF TEST DONE" : "PERF TEST ");
            if (!done) {
                q = put_i(q, perf.test + 1);
                q = put_s(q, "/3  ");
                put_s(q, PT_N[perf.test < 3 ? perf.test : 2]);
            }
            cv_text(4, 24, &FONT_S, t, done ? C_HI : C_AMB);
            if (!done)
                cv_text(4, 46, &FONT_XS, "HOME OR PLAY: STOP", C_DIM);
            else
                cv_text(4, 46, &FONT_XS, "SHARE OF THE CPU (PEAK)  CYCLES / SAMPLE", C_DIM);
            return;
        }
        q = put_s(t, "LOAD ");
        q = put_i(q, perf.load);
        q = put_s(q, "%  PEAK ");
        q = put_i(q, perf.peak);
        q = put_s(q, "%  DROPOUTS ");
        put_i(q, (int)plat_xruns());
        cv_text(4, 24, &FONT_S, t, C_HI);
        if (perf.stalls_on) {
            q = put_s(t, "STALLS  FETCH ");
            q = put_i(q, perf.stall[0]);
            q = put_s(q, "%  READ ");
            q = put_i(q, perf.stall[1]);
            q = put_s(q, "%  WRITE ");
            put_s(put_i(q, perf.stall[2]), "%");
        } else
            put_s(t, "STALLS OFF (KNOB 1)");
        cv_text(4, 46, &FONT_XS, t, perf.stalls_on ? C_GRAY : C_DIM);
        if (!perf.stalls_on && plat_irq_stack_size()) {   /* the interrupts' 8 KiB: the deepest so far */
            q = put_s(t, "IRQ STACK ");
            q = put_i(q, (int)plat_irq_stack_used());
            q = put_s(q, " / ");
            put_s(put_i(q, (int)plat_irq_stack_size()), " B");
            text_r(236, 46, &FONT_XS, t, plat_irq_stack_used() * 4u > plat_irq_stack_size() * 3u ? RGB(255, 80, 60) : C_GRAY);
        }
        return;
    }
    if (perf.test >= 0) {                             /* the table, so far */
        for (k = 0; k < 3; k++) {
            int y = k * 14 + 2;
            cv_text(4, y, &FONT_S, PT_N[k], perf.test == k && perf.phase != 4 ? C_AMB : C_GRAY);
            if (!perf.res_load[k])
                continue;
            q = put_pct10(t, perf.res_load[k]);
            q = put_s(q, " (");
            q = put_i(q, perf.res_peak[k]);
            put_s(q, "%)");
            cv_text(112, y, &FONT_S, t, C_WHITE);
            if (perf.res_cps[k]) {
                put_i(t, perf.res_cps[k]);
                text_r(236, y, &FONT_S, t, C_HI);
            }
        }
        if (perf.phase == 4)
            cv_text(4, 50, &FONT_XS, "SEL: RUN IT AGAIN", C_DIM);
        if (plat_irq_stack_size()) {                 /* the interrupts' stack, the deepest so far (after the test too) */
            q = put_s(t, "IRQ STACK ");
            q = put_i(q, (int)plat_irq_stack_used());
            q = put_s(q, " / ");
            put_s(put_i(q, (int)plat_irq_stack_size()), " B");
            text_r(236, 50, &FONT_XS, t, plat_irq_stack_used() * 4u > plat_irq_stack_size() * 3u ? RGB(255, 80, 60) : C_GRAY);
        }
        return;
    }
    for (k = 0; k < ENG_PROF_N; k++) {                /* each stage's share of one CPU */
        int x = (k % 3) * 80 + 4, y = (k / 3) * 12;
        cv_text(x, y, &FONT_XS, SN[k], C_GRAY);
        put_pct10(t, perf.stage[k]);
        text_r(x + 74, y, &FONT_XS, t, C_WHITE);
    }
    {
        uint32_t c[5];
        if (plat_last_crash(c)) {                     /* a crash since power-on: its red screen's numbers, to photograph */
            q = put_hex(put_s(t, "CRASH  PC "), c[1], 8);
            put_hex(put_s(q, "  RA "), c[4], 8);
            cv_text(4, 46, &FONT_XS, t, RGB(255, 80, 60));
            q = put_hex(put_s(t, "EMU "), c[2], 8);
            put_hex(put_s(q, "  DBG "), c[3], 8);
            cv_text(4, 56, &FONT_XS, t, RGB(255, 80, 60));
        } else {
            if (perf.cps) {
                q = put_s(t, "RENDER ");
                q = put_i(q, perf.cps);
                put_s(q, " CYCLES / SAMPLE");
                cv_text(4, 44, &FONT_XS, t, C_GRAY);
            }
            cv_text(4, 55, &FONT_XS, "SEL: RUN PERF TEST", C_DIM);
        }
    }
    q = put_i(put_s(t, "GUARD L"), engine_guard_level());   /* the overload guard: level L0-L3, times */
    q = put_s(q, "  ");
    put_s(put_i(q, (int)eng_guard_count), "x");
    text_r(236, 55, &FONT_XS, t, engine_guard_active() ? C_AMB : C_DIM);
}

/* the readout: the knob being turned, large, across the bottom band */
/* the readout's knob (ui.touched) and its name: TEMPO, a track's own "BD  TUNE", the pattern's "P3  LENGTH" */
static const char *readout_name(pref_t *rp)
{
    static char t[24];
    const char *nm;
    pref_t r;
    if (ui.touched == 4) {
        *rp = PR(R_TEMPO, 0, 0, 0);
        return "TEMPO";
    }
    r = *rp = pg.r[cur_page()][ui.touched];
    nm = caps_of(pref_name(r));
    if (track_page()) {
        put_s(put_s(put_s(t, engine_voice_name(T_808, ui.sel[ui.part])), "  "), nm);
        nm = t;
    } else if (in_pattern(r)) {                          /* (it changes with the pattern) */
        int pp = r.kind == R_DLEN || r.kind == R_DRATE ? r.a : r.kind >= R_BLEN && r.kind <= R_BTRANS ? NKIT + r.a
                 : r.kind == R_SWING ? PART_808 : part_view() ? ui.part : PART_808;
        put_s(put_s(put_i(put_s(t, "P"), seq.ppat[pp] + 1), "  "), nm);
        nm = t;
    }
    return nm;
}

static void draw_readout(void)
{
    char num[24], unit[8];
    pref_t r;
    int32_t w, x;
    const char *nm = readout_name(&r);
    pref_value(r, num, unit);
    {   /* one row: the name on the left, the value (+ unit) on the right, both on the box's middle */
        const int32_t bx = 8, by = 14, bw = 224, bh = 50;
        const felucca_font_t *vf = &FONT_L;           /* the big face has numbers only: a name in the next size */
        int32_t ly, uw = unit[0] ? tw(&FONT_S, unit) + 3 : 0;
        const char *q;
        for (q = num; *q; q++)
            if ((uint8_t)*q > '9')
                vf = &FONT_M;
        ly = vc(vf, by, bh);
        box(bx, by, bw, bh, C_BLACK);
        frame(bx, by, bw, bh, part_col());
        cv_text(bx + 12, vc(&FONT_B, by, bh), &FONT_B, nm, C_GRAY);
        w = tw(vf, num);
        x = bx + bw - 12 - uw - w;
        cv_text(x, ly, vf, num, C_WHITE);
        if (unit[0])
            cv_text(bx + bw - 12 - uw + 3, base_y(vf, ly, &FONT_S), &FONT_S, unit, C_GRAY);
    }
}

/* a list over the main area: six rows of 24 px */
static void draw_list(int band)
{
    int i;
    for (i = 0; i < 3; i++) {
        int row = ui.list_top + band * 3 + i, y = i * 23, sel = row == ui.list_sel;
        pref_t r;
        char num[24], unit[8];
        const x0x_param_t *d;
        if (row >= ui.list_n)
            break;
        r = list_rows[row];
        if (r.kind == R_HDR) {                         /* a section: whose values follow */
            char t[28];
            hdr_name(r.a, t);
            cv_text(8, vc(&FONT_XS, y + 4, 16), &FONT_XS, t, C_AMB);
            cv_rect(8, y + 19, 220, 1, C_LINE);
            continue;
        }
        d = pref_desc(r);
        if (sel)
            box(0, y + 1, 232, 21, dim(part_col(), 6));
        cv_text(8, vc(sel ? &FONT_B : &FONT_S, y + 1, 18), sel ? &FONT_B : &FONT_S, caps_of(pref_name(r)), sel ? C_WHITE : C_GRAY);
        if (r.kind == R_ACT) {                         /* an action: the return arrow */
            uint16_t ac = sel ? C_WHITE : C_DIM;
            cv_rect(212, y + 12, 12, 2, ac);
            cv_rect(222, y + 6, 2, 7, ac);
            cv_line(212, y + 13, 216, y + 9, ac);
            cv_line(212, y + 13, 216, y + 17, ac);
            continue;
        }
        pref_value(r, num, unit);
        {
            const felucca_font_t *nf = sel ? &FONT_B : &FONT_S;
            int32_t ny = vc(nf, y + 1, 18), ux = 226 - tw(&FONT_XS, unit);
            cv_text(ux, base_y(nf, ny, &FONT_XS), &FONT_XS, unit, C_GRAY);
            text_r(unit[0] ? ux - 2 : 226, ny, nf, num, sel ? C_WHITE : C_HI);
        }
        if (d && !d->names && d->max >= 24) {          /* a continuous value: its bar */
            int v = pref_get(r);
            rbox(108, y + 18, 70, 3, 1, C_LINE);
            if (v)
                rbox(108, y + 18, 3 + v * 67 / d->max, 3, 1, sel ? part_col() : C_DIM);
        }
    }
    if (ui.list_n > 6) {                               /* the scrollbar */
        int h = 2 * BAND_H * 6 / ui.list_n, y = 2 * BAND_H * ui.list_top / ui.list_n - band * BAND_H;
        rbox(235, 0, 3, BAND_H, 1, C_LINE);
        rbox(235, y, 3, h, 1, C_HI);
    }
}

static void draw_ask(int band)
{
    uint16_t red = RGB(255, 80, 60);
    if (band == 0) {
        frame(6, 10, 228, 62, red);
        cv_rect(7, 71, 226, 1, C_BLACK);
        text_c(120, 24, &FONT_B, ui.ask_q[0], C_WHITE);
        text_c(120, 46, &FONT_S, ui.ask_q[1], C_GRAY);
    } else {
        cv_rect(6, 0, 1, 44, red);
        cv_rect(233, 0, 1, 44, red);
        cv_rect(7, 44, 226, 1, red);
        box(22, 10, 92, 24, red);
        text_c(68, vc(&FONT_B, 10, 24), &FONT_B, "SEL  YES", C_BLACK);
        frame(126, 10, 92, 24, C_GRAY);
        text_c(172, vc(&FONT_B, 10, 24), &FONT_B, "HOME  NO", C_GRAY);
    }
}

static void draw_help(int band)
{
    const char *l[HELP_LINES];
    int n = help_lines(ui.help - 1, l), k;
    uint16_t c = part_col();
    if (band == 0) {
        box(6, 4, 228, 24, c);
        text_c(120, vc(&FONT_B, 4, 24), &FONT_B, BTN_LABEL[ui.help - 1], C_BLACK);
    }
    for (k = 0; k < n; k++) {                            /* evenly spaced; a line across the bands in both */
        int32_t y = 34 + k * 18 - band * BAND_H;
        if (y > -18 && y < BAND_H)
            text_c(120, y, &FONT_XS, l[k], C_WHITE);
    }
}

#ifdef X0X_HOST
/* every card, on every kind of screen, fits the screen: 1 = yes (prints the first that does not) */
static int help_fits(void)
{
    static const uint8_t views[] = {V_PART, V_SEQ, V_HOME, V_SONG, V_GEN, V_FX, V_MIX};
    const char *l[HELP_LINES];
    ui_t keep = ui;
    uint8_t keep_any = any_button;
    int b, p, v, kb, n, k, ok = 1;
    for (v = 0; v < (int)sizeof views; v++)
        for (p = 0; p < NPARTS; p++)
            for (kb = 0; kb < 2; kb++)
                for (b = 0; b < NB; b++) {
                    ui.view = views[v];
                    ui.part = (uint8_t)p;
                    ui.rec = (uint8_t)kb;
                    {
                        const char *fa, *fb, *fc;
                        int32_t w;
                        ui.overlay = (uint8_t)(b % 3);           /* none, a list, a question */
                        ui.gen_stale[0] = (uint8_t)(b & 1);
                        ui.rec = (uint8_t)(b & 2);
                        any_button = (uint8_t)(b != 0);
                        footer_text(&fa, &fb, &fc);
                        w = 4 + tw(&FONT_T, fa) + (fb ? FOOT_GAP + tw(&FONT_T, fb) : 0) + (fc ? FOOT_GAP + tw(&FONT_T, fc) : 0);
#ifndef X0X_HOST_FONT_FALLBACK
                        /* The host simulator may use the bundled Terminus face when the
                         * release Barlow TTFs and the generated font header are both
                         * absent. Its wider bitmap metrics are not a valid proxy for
                         * the device footer-fit check; help-card width checks stay.
                         * X0X_HOST_FONT_FALLBACK is only ever defined by
                         * host/build_host.sh, never by a device build. */
                        if (w > 236) {
                            if (ok)
                                printf("footer too wide: \"%s / %s / %s\" (%d px)\n", fa, fb ? fb : "", fc ? fc : "", (int)w);
                            ok = 0;
                        }
#else
                        (void)w;
#endif
                    }
                    n = help_lines(b, l);
                    if (n < 1 || n > HELP_LINES)
                        ok = 0;
                    for (k = 0; k < n; k++)
                        if (tw(&FONT_XS, l[k]) > 224) {
                            if (ok)
                                printf("help card too wide: %s: \"%s\" (%d px)\n", BTN_LABEL[b], l[k], (int)tw(&FONT_XS, l[k]));
                            ok = 0;
                        }
                }
    ui = keep;
    any_button = keep_any;
    return ok;
}
#endif

/* the footer: one line at the bottom of the main area, what the keys do on this screen (until the
 * first button, how to find out what any of them does) */
static uint16_t footer_text(const char **a, const char **b, const char **c)
{
    *a = *b = *c = 0;
    if (!any_button) {
        *a = "HOLD ANY BUTTON: WHAT IT DOES";
        return C_GRAY;
    }
    if (ui.overlay == O_ASK) {
        *a = "SEL: YES";
        *b = "HOME: NO";
    } else if (ui.overlay == O_LIST) {
        *a = "SELECT: MOVE";
        *b = "ALGO: CHANGE";
        *c = "HOME: BACK";
    } else if (oneshot_rec_page()) {
        *a = "REC: ARM";
        *b = "PLAY THE KEYS";
        *c = "LOOP REPEATS";
    } else if (oneshot_page()) {
        *a = "WHITE: SOUND";
        *b = "HOLD: REPEAT";
        *c = "BLACK: THROW";
    } else if (mixer_page()) {
        *a = "BLACK 1-5: CHANNEL";
        *b = "AGAIN: MUTE";
        *c = "WHITE: PATTERN";
    } else if (synth3_page()) {
        *a = "KNOB 1: PRESET";
        *b = "WHITE: STEPS";
        *b = "HOLD: HEAR IT";
    } else if (home_808mix_page()) {
        *a = "WHITE: ONE-SHOT";
        *b = "BLACK 1-11: THROW";
        *c = "ALGO: TRACK";
        return C_AMB;
    } else if (drum_mix_page() >= 0) {
        *a = "BLACK: 808 TRACK";
        *b = "KNOB1: ITS VOLUME";
        *c = "WHITE: PATTERN";
    } else if (jam_page()) {
        int st = engine_oneshot_loop_state();
        if (st == OSL_ARMED || st == OSL_RECORDING) {
            *a = st == OSL_RECORDING ? "REC: WHITE ONE-SHOT" : "ARMED: WHITE ONE-SHOT";
            *b = "BLACK 6-8 THROW";
            *c = "LOOP REPEATS";
            return C_AMB;
        }
        *a = seq_jam_auto_on(&seq) ? "AUTO ON: 5 STOPS IT" : "1-4 SEC 5 AUTO 6 FILL";
        *b = "14 TEC 15 REB 16 BRK";
        if (lock_part && !code_ready && !code_in_n) {
            *a = "1-4 SEC 5 AUTO 6 FILL";
            *b = "14 TEC 15 REB 16 BRK";
            put_s(put_s(lock_txt, "LOCK "), PART_N[lock_part - 1]);
            *c = lock_txt;
        } else if (code_ready || code_in_n || song_genre) {
            char *ct = code_txt;
            *a = "1-4 SEC 5 AUTO 6 FILL";
            *b = "14 TEC 15 REB 16 BRK";
            if (code_ready || code_in_n)
                put_s(put_code(ct, code_in),
                      code_ready ? " 14/15/16" : " ...");
            else
                put_s(put_code(ct, song_code), song_genre == 1 ? " TECHNO" : song_genre == 3 ? " BREAKBEAT" : " REBETIKO");
            *c = ct;
        } else
            *c = "REC: REC LOOP";
        return C_AMB;
    } else if (ui.view == V_HOME) {
        *a = "WHITE: PATTERN";
        *b = "TWO: CHAIN";
        *c = "BLACK: MUTE";
    } else if (ui.view == V_SONG) {
        *a = "WHITE: THE BAR'S PATTERN";
        *b = "BLACK: MUTE";
    } else if (ui.view == V_MIX && cur_page() == 0) {
        *a = "BLACK 1-5: PART";
        *b = "WHITE: SOUND";
    } else if (drum_mix_page() >= 0) {
        *a = "BLACK: TRACK";
        *b = "WHITE: SOUND";
    } else if (ui.view == V_FX && perf_fx_page()) {
        *a = "WHITE: EFFECT";
        *b = "2xTAP: LATCH";
        *c = "BLACK: THROW FX";
    } else if (ui.view == V_FX || ui.view == V_MIX) {
        *a = "WHITE: SOUND";
        *b = "BLACK: THROW";
        *c = "AGAIN: NEXT PAGE";
    } else if (ui.view == V_GEN) {
        if (is_drum() && komp_page()) {
            *a = kompania_status_text();
            *b = "OCT+: NEW SONG";
            return kompania_status() == KOMP_ST_ON || kompania_status() == KOMP_ST_READY
                       ? C_AMB : C_WHITE;
        }
        if (is_drum() && reb_page()) {
            *a = "OCT+: NEW SONG";
            *b = "OCT-: CONTINUE";
            return C_AMB;
        }
        if (is_drum()) {
            *a = "OCT+: NEW GROOVE";
            *b = "OCT-: MUTATE";
            return C_AMB;
        }
        if (is_303()) {
            *a = ui.gen_stale[bidx()] ? "OCT+: NEW LINE *" : "OCT+: NEW LINE";
            *b = "OCT-: MUTATE";
            return ui.gen_stale[bidx()] ? C_WHITE : C_AMB;
        }
        *a = "GENERATOR: PICK 808 OR 303A";
        return C_GRAY;
    } else if (is_drum()) {
        *a = "BLACK: TRACK";
        *b = "WHITE: STEP";
        *c = "HOME+BLK: MUTE";
    } else if (is_303() && ui.rec) {
        *a = "KEYS WRITE NOTES";
        *b = "ENV+OCT: REST";
        *c = "LFO+OCT: TIE";
    } else if (kbd_on()) {
        *a = "FREE PLAY: KEYS PLAY";
        *b = "OCT: OCTAVE";
        *c = "REC: WRITE";
    } else if (is_303()) {
        *a = "PRESS: ON";
        *b = "TAP: OFF";
        *c = "HOLD + KNOBS: EDIT";
    } else {
        *a = "WHITE: STEP";
    }
    return C_DIM;
}
#define FOOT_Y 71                     /* in the knob row: its last line, in the tiny face */
static void draw_footer(void)
{
    const char *a, *b, *c;
    uint16_t col = footer_text(&a, &b, &c);
    segs(4, vc(&FONT_T, FOOT_Y, 9), &FONT_T, col, FOOT_GAP, a, b, c, 0);
}

static void draw_main(void)
{
    int band, readout = ui.touched >= 0 && (int32_t)(ui.touch_until - plat_ms()) > 0 && ui.overlay == O_NONE;
    if (!readout)
        ui.touched = -1;
    cv_begin(240, 2 * BAND_H, C_BLACK);           /* both bands, then one transfer: no tear between them */
    for (band = 0; band < 2; band++) {
        cv_band(band * BAND_H, BAND_H);
        if (ui.help)
            draw_help(band);
        else if (ui.overlay == O_ASK)
            draw_ask(band);
        else if (ui.overlay == O_LIST)
            draw_list(band);
        else if (jam_page())
            draw_jam(band);
        else if (ui.view == V_HOME)
            draw_home(band);
        else if (ui.view == V_FX)
            draw_fx(band);
        else if (ui.view == V_MIX)
            draw_mix(band);
        else if (ui.view == V_SONG)
            draw_song(band);
        else if (ui.view == V_PERF)
            draw_perf(band);
        else if (is_drum())
            draw_drum(band);
        else if (synth3_page())
            draw_synth3(band);
        else
            draw_303(band, ui.view == V_GEN);
        if (band == 1 && readout)
            draw_readout();
    }
    cv_band(0, 2 * BAND_H);
    cv_commit_rect(1, 0, MAIN_Y);
}

/* -------------------------------------------------------------- knob strip --- */
static void cell_value(int cx, int y, const char *num, const char *unit, uint16_t c)
{
    int32_t w = tw(&FONT_B, num) + (unit[0] ? tw(&FONT_XS, unit) + 1 : 0), x = cx - w / 2;
    x = cv_text(x, y, &FONT_B, num, c);
    if (unit[0])
        cv_text(x + 1, base_y(&FONT_B, y, &FONT_XS), &FONT_XS, unit, C_GRAY);
}

/* what the knob strip shows, hashed: it is only redrawn when this changes (the arcs cost a
 * square root and an arctangent per pixel; most frames nothing in the strip moves) */
static uint32_t knobs_sig(void)
{
    uint32_t h = 2166136261u, i;
    int pgi = cur_page();
#define MIXIN(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    MIXIN(ui.view);
    MIXIN(ui.part);
    MIXIN(pgi);
    MIXIN(ui.touched);
    MIXIN(ui.held_step);
    MIXIN(lock_step() + 1);
    MIXIN(proj.set.palette);
    MIXIN(ui.sel[0] | ui.sel[1] << 8);
    MIXIN(seq.ppat[ui.part]);
    MIXIN(ui.song_sel);
    MIXIN(ui.mixsel);
    MIXIN(proj.sound.v[T_S3][0][S3_PRESET]);
    {
        const char *fa, *fb, *fc;
        MIXIN(footer_text(&fa, &fb, &fc));
        MIXIN((uintptr_t)fa ^ ((uintptr_t)fb << 3) ^ ((uintptr_t)fc << 7));
        MIXIN(pg.n);
    }
    for (i = 0; i < 4; i++) {
        pref_t r = pg.r[pgi][i];
        MIXIN(r.kind | r.a << 8 | r.b << 16 | (uint32_t)r.c << 24);
        MIXIN(pref_get(r));
        MIXIN(has_motion(r) | (motion_now(r) + 1) << 1);
        MIXIN(lock_of(r, lock_step()) + 1);
    }
    if (ui.held_step >= 0) {
        const bstep_t *st = &cur_pat()->bass[bidx()].step[ui.held_step];
        MIXIN(st->note | st->flags << 8);
    }
#undef MIXIN
    return h;
}

static int strcmp_s(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a != *b;
}

/* the knob row's tag: whose knobs these are (BD, 808 KIT, P3 PATTERN, 808 MIX: BD, 303A STEP 5) */
static void knob_tag(char *t)
{
    int g = pg.group[cur_page()], dm = drum_mix_page();
    const char *ti = pg.title[cur_page()];
    if (lock_step() >= 0)
        put_i(put_s(put_s(t, is_drum() ? engine_voice_name(T_808, ui.sel[ui.part])
                                        : PART_N[ui.part]), " P-LOCK STEP "), lock_step() + 1);
    else if (ui.view == V_SEQ && is_303() && ui.held_step >= 0)
        put_i(put_s(put_s(t, PART_N[ui.part]), " STEP "), ui.held_step + 1);
    else if (dm >= 0)
        put_s(put_s(put_s(t, ti), ": "), engine_voice_name(dm ? T_808 : T_808, ui.sel[dm]));
    else if (mixer_page())
        put_s(put_s(t, "MIXER: "), PART_N[ui.mixsel]);
    else if (ui.view == V_MIX && cur_page() == 0)
        put_s(put_s(t, "PARTS: "), PART_N[ui.mixsel]);
    else if (g == GR_PAT)
        put_s(put_s(put_i(put_s(t, "P"), seq.ppat[ui.part] + 1), " "), ti);
    else if (g == GR_KIT || g == GR_SOUND)
        put_s(put_s(put_s(t, PART_N[ui.part]), " "), ti);
    else
        put_s(t, ti);
    {   /* a section over several pages (same name): which of them, "BD (1/2)" */
        int p = cur_page(), a = p, b = p;
        while (a > 0 && !strcmp_s(pg.title[a - 1], ti))
            a--;
        while (b + 1 < pg.n && !strcmp_s(pg.title[b + 1], ti))
            b++;
        if (b > a) {
            char *q = t;
            while (*q)
                q++;
            put_s(put_i(put_s(put_i(put_s(q, " ("), p - a + 1), "/"), b - a + 1), ")");
        }
    }
}

static void draw_knobs(void)
{
    int i, pgi = cur_page();
    uint32_t sig = knobs_sig();
    if (sig == knobs_last_sig && blit_hash[3])
        return;
    knobs_last_sig = sig;
    cv_begin(240, KNOB_H, C_BLACK);
    {   /* the rule; at its right end, where you are: the tag, then the page dots */
        char t[28];
        int dots = pg.n > 1 && ui.view != V_GLO;
        int32_t xd = 237 - (dots ? pg.n * 5 : 0), xt;
        knob_tag(t);
        xt = xd - (dots ? 5 : 0) - tw(&FONT_XS, t);
        cv_rect(0, 5, xt - 5, 1, C_LINE);
        cv_text(xt, vc(&FONT_XS, 0, 11), &FONT_XS, t, C_HI);
        if (dots) {
            int k;
            for (k = 0; k < pg.n; k++)
                cv_rect(xd + k * 5, 4, 3, 3, k == cur_page() ? C_HI : C_LINE);
        }
    }
    draw_footer();
    if (ui.view == V_SEQ && is_303() && ui.held_step >= 0) {     /* SEQ: the held step's own knobs */
        static const char *const SN[4] = {"NOTE", "GATE", "ACCENT", "SLIDE"};
        static const char *const G[3] = {"REST", "NOTE", "TIE"};
        const bpart_t *bp = &cur_pat()->bass[bidx()];
        const bstep_t *st = &bp->step[ui.held_step];
        for (i = 0; i < 4; i++) {
            char v[12];
            int cx = i * 60 + 30;
            if (i)
                cv_rect(i * 60, 14, 1, 50, C_LINE);
            if (i == 0)
                put_note(v, held_note_of(bp, ui.held_step) + bp->transpose - 24);
            else if (i == 1)
                put_s(v, G[bstep_gate(st)]);
            else
                put_s(v, (st->flags & (i == 2 ? BS_ACCENT : BS_SLIDE)) ? "ON" : "OFF");
            text_c(cx, vc(&FONT_XS, 13, 10), &FONT_XS, SN[i], C_GRAY);
            text_c(cx, vc(&FONT_M, 30, 34), &FONT_M, v, C_WHITE);
        }
        cv_commit(3, 0, KNOB_Y);
        return;
    }
    for (i = 0; i < 4; i++) {
        pref_t r = pg.r[pgi][i];
        const x0x_param_t *d = pref_desc(r);
        char num[24], unit[8];
        int cx = i * 60 + 30, val, touched = ui.touched == i;
        uint16_t col = drum_mix_page() >= 0 ? part_color(drum_mix_page()) : part_col();   /* MIX: 808 drum voices */
        if (i)
            cv_rect(i * 60, 14, 1, 50, C_LINE);
        if (!d)
            continue;
        if (touched)
            box(i * 60 + 2, 11, 56, 56, dim(col, 4));
        text_c(cx, vc(&FONT_XS, 13, 10), &FONT_XS, caps_of(pref_name(r)), touched ? C_WHITE : C_GRAY);
        val = pref_get(r);
        if (lock_step() >= 0) {                        /* a held step: its own value (amber mark: locked) */
            int lv = lock_of(r, lock_step());
            if (lv >= 0)
                val = lv;
            if (lockable(r))
                dot(i * 60 + 52, 17, 2, lv >= 0 ? C_AMB : C_LINE);
        } else if (has_motion(r)) {                    /* recorded motion: a mark, and what it plays now */
            int mv = motion_now(r);
            dot(i * 60 + 52, 17, 2, mv >= 0 ? C_WHITE : C_DIM);
            if (mv >= 0)
                val = mv;
        }
        if (d->names && d->max < 12) {                 /* a switch: its positions as pips (more: a ring) */
            int n = d->max + 1, k, pw = n > 6 ? 3 : 6, gap = 2, w0 = n * (pw + gap) - gap;
            for (k = 0; k < n; k++)
                box(cx - w0 / 2 + k * (pw + gap), 33, pw, 9, k == val ? col : C_LINE);
        } else {
            arc(cx, 38, 12, d->max ? (float)val / (float)d->max : 0.0f, C_LINE, col,
                r.kind == R_BTRANS || is_pan(r) || (r.kind == R_ENG && ((r.a == T_MST && r.c == MST_DJF) || (r.a == T_MIX && r.c == MX_FILTER))));   /* from the middle */
        }
        pref_value_of(r, val, num, unit);
        cell_value(cx, vc(&FONT_B, 53, 13), num, unit, touched ? C_WHITE : C_HI);
    }
    cv_commit(3, 0, KNOB_Y);
}

/* ===================================================================== LEDs === */
static void leds(void)
{
    uint32_t b = 0, k = 0, d = 0, i;
    int blink = (ui.frame & 8u) != 0;
    if (seq.playing && eng_step[TRK_DRUM] % 4 == 0)
        b |= 1u << B_PLAY;
    if (ui.rec || engine_oneshot_loop_state() == OSL_ARMED ||
        (engine_oneshot_loop_state() == OSL_RECORDING && blink))
        b |= 1u << B_REC;   /* red REC lights for the loop on every page */
    if (ui.view == V_HOME || ui.view == V_SONG || (seq.song_on && blink))
        b |= 1u << B_HOME;
    if (ui.view == V_SEQ)
        b |= 1u << B_SEQ;
    if (ui.view == V_PART)
        b |= 1u << B_EDIT;
    if (ui.view == V_GEN)
        b |= 1u << B_ARP;
    if (ui.view == V_FX)
        b |= 1u << B_FX;
    if (ui.view == V_SONG)
        b |= 1u << B_ENV;                             /* ENV opens SONG: its LED there */
    if (ui.view == V_MIX)
        b |= 1u << B_LFO;
    if (ui.view == V_GLO)
        b |= 1u << B_GLO;
    if (ui.overlay != O_NONE)
        b |= 1u << B_SEL;
    if (ui.view == V_HOME || ui.view == V_SONG ? ui.pbank : ui.spage)
        b |= 1u << B_OCTUP;
    if (ui.dirty && blink && ui.view == V_GLO)
        b |= 1u << B_SAVE;
    if (proj.set.keyled) {                           /* bright: on / chosen; dim: there, not chosen */
        if (oneshot_page()) {
            for (i = 0; i < 16; i++)
                d |= 1u << WHITE_KEY[i];
            k |= 1u << WHITE_KEY[os_cfg[4] & 15];
            for (i = 0; i < OS_NTHROW_ALL; i++)
                d |= 1u << BLACK_KEY[i];
        } else if (drum_mix_page() >= 0 && ui.view == V_HOME) {
            /* HOME 808 MIX: white one-shots (last bright), black 1-11
             * mute like LFO 808 MIX: the knobs' drum bright (blinking
             * when muted), open drums dim, muted drums dark */
            for (i = 0; i < NDRUM && i < 11u; i++) {
                int mu = track_muted(PART_808, (int)i);
                if ((int)i == ui.sel[PART_808] ? !mu || blink : 0)
                    k |= 1u << BLACK_KEY[i];
                else if ((int)i != ui.sel[PART_808] && !mu)
                    d |= 1u << BLACK_KEY[i];
            }
            for (i = 0; i < 16; i++) {
                if (i == (uint32_t)(os_cfg[4] & 15))
                    k |= 1u << WHITE_KEY[i];
                else
                    d |= 1u << WHITE_KEY[i];
            }
        } else if (jam_page()) {          /* sections 1-4, AUTO/FILL/TECHNO/REB 5-8, channels black */
            int cur = seq_jam_section(&seq), pend = seq_jam_pending(&seq);
            int st = engine_oneshot_loop_state();
            if (st == OSL_ARMED || st == OSL_RECORDING) {
                for (i = 0; i < 16; i++)  /* white 1-16: the one-shots */
                    d |= 1u << WHITE_KEY[i];
                k |= 1u << WHITE_KEY[os_cfg[4] & 15];
                for (i = NPARTS; i < OS_NTHROW; i++)
                    d |= 1u << BLACK_KEY[i];
            } else {
            static const uint8_t jam_fx_white[7] = {0, 11, 9, 10, 4, 5, 15};
            static const uint8_t jam_fx_black[6] = {2, 6, 3, 12, 13, 14};
            /* Jiannis 2026-12-21: white 1-6 lit (sections/AUTO/
             * FILL) and the genre keys white 14-16 lit far right;
             * white 7-13 and black FX keys dark unless their
             * effect is active. Pending section blinks dim so
             * the cue still reads. On the emulator the lit white
             * keys already glow orange. */
            for (i = 0; i < 6; i++) {
                if (i < 4 && (int)i == pend && (int)i != cur && !blink)
                    d |= 1u << WHITE_KEY[i];
                else
                    k |= 1u << WHITE_KEY[i];
            }
            for (i = 13; i < 16; i++)     /* genres: TECHNO/REBETIKO/BREAKBEAT */
                k |= 1u << WHITE_KEY[i];
            (void)cur;
            for (i = 0; i < 7; i++) {      /* white 7-13: FX, dark unless active */
                int fx = jam_fx_white[i];
                if (((seq.perf16 >> fx) & 1u) &&
                    (!((pf_latched >> fx) & 1u) || blink))
                    k |= 1u << WHITE_KEY[6 + i];
            }
            for (i = 0; i < 6; i++) {      /* black 6-11: FX, dark unless active */
                int fx = jam_fx_black[i];
                if (((seq.perf16 >> fx) & 1u) &&
                    (!((pf_latched >> fx) & 1u) || blink))
                    k |= 1u << BLACK_KEY[NPARTS + i];
            }
            }
            for (i = 0; i < NPARTS; i++)  /* channel open bright, muted dim;
                                              the locked part blinks */
                if (lock_part == i + 1 && blink)
                    d |= 1u << BLACK_KEY[i];
                else if (lock_part == i + 1 && part_muted((int)i))
                    ;
                else if (part_muted((int)i))
                    d |= 1u << BLACK_KEY[i];
                else
                    k |= 1u << BLACK_KEY[i];
        } else if (ui.view == V_HOME || ui.view == V_SONG) {
            const song_t *sg = song();
            int bar = ui.view == V_SONG && ui.song_sel < sg->len;
            int pp = (bar ? sg->bar[ui.song_sel].pat[PART_808] : seq.ppat[PART_808]) - ui.pbank * 16;
            int cu = seq_cue_of(&seq, PART_808) - ui.pbank * 16;
            for (i = 0; i < 16; i++)                  /* patterns with notes */
                if (pattern_used(&proj.pat[ui.pbank * 16 + i]))
                    d |= 1u << WHITE_KEY[i];
            if (pp >= 0 && pp < 16 && (ui.view == V_HOME || bar))
                k |= 1u << WHITE_KEY[pp];
            if (ui.view == V_HOME && seq_cue_of(&seq, PART_808) >= 0 && blink && cu >= 0 && cu < 16)
                k |= 1u << WHITE_KEY[cu];
            for (i = 0; i < NPARTS; i++) {            /* the parts: playing bright, muted dim */
                int muted = ui.view == V_HOME ? part_muted((int)i) : bar ? (int)(sg->bar[ui.song_sel].mute >> i & 1u) : 1;
                if (solo_state[0] == i + 1) {         /* solo: blinks bright/dim */
                    if (blink) k |= 1u << BLACK_KEY[i]; else d |= 1u << BLACK_KEY[i];
                } else if (mixer_page()) {                   /* MIXER: the knobs' channel bright, muted blinking */
                    if ((int)i == ui.mixsel ? !muted || blink : 0)
                        k |= 1u << BLACK_KEY[i];
                    else if ((int)i != ui.mixsel && !muted)
                        d |= 1u << BLACK_KEY[i];
                } else if (muted)
                    d |= 1u << BLACK_KEY[i];
                else
                    k |= 1u << BLACK_KEY[i];
            }
        } else if (ui.view == V_MIX && (cur_page() == 0 || drum_mix_page() >= 0)) {
            int dm = drum_mix_page(), n = dm >= 0 ? NDRUM : NPARTS, on = dm >= 0 ? ui.sel[dm] : ui.mixsel;
            for (i = 0; i < (uint32_t)n && i < 11u; i++) {  /* the knobs' channel bright (blinking: muted), */
                int mu = dm >= 0 ? track_muted(dm, (int)i) : part_muted((int)i);   /* the others dim, muted dark */
                if (dm < 0 && solo_state[0] == i + 1) {
                    if (blink) k |= 1u << BLACK_KEY[i]; else d |= 1u << BLACK_KEY[i];
                } else if ((int)i == on ? !mu || blink : 0)
                    k |= 1u << BLACK_KEY[i];
                else if ((int)i != on && !mu)
                    d |= 1u << BLACK_KEY[i];
            }
            for (i = 0; i < 16; i++)    /* the white keys are the one-shot sounds */
                d |= 1u << WHITE_KEY[i];
            if (dm < 0)                 /* PARTS: black 6-11 throw (1-5 pick the part) */
                for (i = NPARTS; i < OS_NTHROW_ALL; i++)
                    d |= 1u << BLACK_KEY[i];
        } else if (perf_fx_page()) {    /* white dim, active bright, latched blinking */
            for (i = 0; i < 16; i++) {
                if ((seq.perf16 >> i) & 1u) {
                    if (!((pf_latched >> i) & 1u) || blink)
                        k |= 1u << WHITE_KEY[i];
                    else
                        d |= 1u << WHITE_KEY[i];
                } else
                    d |= 1u << WHITE_KEY[i];
            }
            for (i = 0; i < NDRUM && i < 11u; i++)
                d |= 1u << BLACK_KEY[i];
        } else if (ui.view == V_MIX || ui.view == V_FX) {
            if (!perf_fx_page()) {      /* the one-shots: white dim, throws dim */
                for (i = 0; i < 16; i++)
                    d |= 1u << WHITE_KEY[i];
                if (ui.view == V_FX || cur_page() == pg.n - 1)
                    for (i = 0; i < OS_NTHROW_ALL; i++)
                        d |= 1u << BLACK_KEY[i];
            }
        } else if (is_drum()) {
            const dpart_t *d0 = &cur_pat()->drum[ui.part];
            const uint32_t *bits = (ui.btn & (1u << B_ENV)) ? d0->accent : d0->hit[ui.sel[ui.part]];
            int ph = eng_step[TRK_DRUM + ui.part];
            for (i = 0; i < 16; i++) {
                int s = step_of((int)i), on = s < d0->len && sm_get(bits, s);
                if (seq.playing && s == ph)
                    on = !on;
                if (on)
                    k |= 1u << WHITE_KEY[i];
            }
            for (i = 0; i < NDRUM && i < 11u; i++) {    /* the track bright (blinking: muted), the others */
                int mu = track_muted(ui.part, (int)i);  /* with hits dim, muted dark */
                if ((int)i == ui.sel[ui.part] ? !mu || blink : 0)
                    k |= 1u << BLACK_KEY[i];
                else if ((int)i != ui.sel[ui.part] && sm_any(d0->hit[i]) && !mu)
                    d |= 1u << BLACK_KEY[i];
            }
        } else if (is_303() && !kbd_on()) {           /* notes bright, ties dim */
            const bpart_t *bp = &cur_pat()->bass[bidx()];
            int ph = eng_step[TRK_BASS0 + bidx()];
            for (i = 0; i < 16; i++) {
                int s = step_of((int)i), g = s < bp->len ? bstep_gate(&bp->step[s]) : G_REST, on = g == G_NOTE;
                if (seq.playing && s == ph)
                    on = !on;
                if (on)
                    k |= 1u << WHITE_KEY[i];
                else if (g == G_TIE)
                    d |= 1u << WHITE_KEY[i];
            }
        } else if (is_303()) {                        /* the keyboard: its Cs dim, to find your place */
            for (i = 0; i < NKEYS; i++)
                if (i % 12u == 7u)                    /* F3 = 0: C4 = 7, C5 = 19 */
                    d |= 1u << i;
        }
    }
    k |= ui.keys;
    plat_keys_dim(d & ~k);
    plat_glow(proj.set.keyled == 1);
    plat_play_red(ui.rec);                           /* PLAY green; red while recording */
    plat_leds(b, k);
}

/* ===================================================================== frame === */
/* ============================================================ screen reader === */
/* The screen as text for a screen reader on the computer (announce.c; web/reader): a screen or a page
 * once it settles, with its knobs; a knob's value as it turns; what a button did (say); the help cards;
 * questions; a list's rows; steps put on and off; play and stop. WHERE (the reader asks, or it has just
 * started listening) is everything on the screen. Nothing is built while no reader listens. */
static struct {
    uint32_t ctx;                      /* the screen, hashed: a change is said */
    char knob[ANN_MAX + 1];            /* the readout said last */
    int16_t list_sel, list_v;
    int8_t playing, pat;
    uint8_t started;
} sp X0X_POOL;
static char sp_buf[ANN_MAX + 1] X0X_POOL;
static uint32_t sp_n;

static void sp_cat(const char *s)
{
    while (*s && sp_n < ANN_MAX)
        sp_buf[sp_n++] = *s++;
    sp_buf[sp_n] = 0;
}
static void sp_int(int v)
{
    char b[12];
    put_i(b, v);
    sp_cat(b);
}
static void sp_value(pref_t r)                        /* "64", "-6 DB", "OFF" */
{
    char num[24], unit[8];
    pref_value(r, num, unit);
    sp_cat(num);
    if (unit[0]) {
        sp_cat(" ");
        sp_cat(unit);
    }
}
static void sp_row(pref_t r)                          /* a list row or a knob: "DECAY 64" */
{
    char t[28];
    if (r.kind == R_NONE)
        return;
    if (r.kind == R_HDR) {
        hdr_name(r.a, t);
        sp_cat(t);
        return;
    }
    sp_cat(caps_of(pref_name(r)));
    if (r.kind == R_ACT)
        return;
    sp_cat(" ");
    sp_value(r);
}

/* where we are: the screen, the knobs' owner, the four knobs */
static void sp_screen(void)
{
    char t[28];
    int i, pgi = cur_page();
    if (part_view()) {
        sp_cat(PART_N[ui.part]);
        if (ui.view == V_GEN)
            sp_cat(" TB-3PO");
        else if (ui.view == V_SEQ)
            sp_cat(!kbd_on() ? " SEQ" : ui.rec ? " SEQ KEYS" : " FREE PLAY");
        else if (kbd_on())
            sp_cat(ui.rec ? " KEYS" : " FREE PLAY");
    } else {
        sp_cat(VIEW_N[ui.view]);
    }
    if (pg.n) {
        uint32_t k = 0;
        knob_tag(t);
        while (k < sp_n && t[k] == sp_buf[k])
            k++;
        if (k < sp_n || (t[k] && t[k] != ' ')) {     /* "808 KIT" after "808": not "808. 808 KIT" */
            sp_cat(". ");
            sp_cat(t);
        } else {
            sp_cat(t + k);
        }
        for (i = 0; i < 4; i++)
            if (pg.r[pgi][i].kind != R_NONE) {
                sp_cat(i ? ", " : ": ");
                sp_row(pg.r[pgi][i]);
            }
        if (oneshot_page())
            sp_cat(". WHITE KEYS: ONE-SHOT SOUNDS, HOLD TO REPEAT. BLACK 1 TO 8: THROW THE LAST SOUND");
        if (komp_page()) {              /* will it speak in playback, and if not, why */
            sp_cat(". ");
            sp_cat(kompania_status_text());
        }
    }
}

/* the steps the white keys show, on: "STEPS 1-16 ON: 1 5 9 13" */
static void sp_steps(void)
{
    int c, any = 0, len = steps_len();
    if (!steps_view() || (!is_drum() && !is_303()))
        return;
    sp_cat(". STEPS ");
    sp_int(ui.spage * 16 + 1);
    sp_cat("-");
    sp_int(ui.spage * 16 + 16);
    sp_cat(" ON:");
    for (c = 0; c < 16; c++) {
        int s = step_of(c), on;
        if (s >= len)
            break;
        on = is_drum() ? sm_get(cur_pat()->drum[ui.part].hit[ui.sel[ui.part]], s)
                       : bstep_gate(&cur_pat()->bass[bidx()].step[s]) != G_REST;
        if (on) {
            sp_cat(" ");
            sp_int(s + 1);
            any = 1;
        }
    }
    if (!any)
        sp_cat(" NONE");
}

/* a card's line, as a sentence after the last: a line going on from the one before (indented, or after a
 * comma or a colon) joins it; two things on one line (three spaces apart) are two sentences */
static void sp_line(const char *s)
{
    char p = sp_n ? sp_buf[sp_n - 1] : 0;
    if (*s == ' ' || p == ',' || p == ':')
        sp_cat(" ");
    else
        sp_cat(". ");
    while (*s == ' ')
        s++;
    while (*s && sp_n < ANN_MAX) {
        if (s[0] == ' ' && s[1] == ' ') {
            while (*s == ' ')
                s++;
            sp_cat(". ");
            continue;
        }
        sp_buf[sp_n++] = *s++;
    }
    sp_buf[sp_n] = 0;
}

/* a list row with where it is: "TUNE 66, 2 OF 14" (the section names not counted) */
static void sp_list_row(void)
{
    int i, k = 0, n = 0;
    pref_t r = list_rows[ui.list_sel];
    for (i = 0; i < ui.list_n; i++)
        if (list_rows[i].kind != R_HDR) {
            n++;
            if (i <= ui.list_sel)
                k = n;
        }
    sp_row(r);
    if (r.kind == R_ACT)
        sp_cat(", ACTION");
    sp_cat(", ");
    sp_int(k);
    sp_cat(" OF ");
    sp_int(n);
}

/* what is in front: a help card, a question, a list, or the screen */
static void sp_front(int all)
{
    sp_n = 0;
    sp_buf[0] = 0;
    if (ui.help) {
        const char *l[HELP_LINES];
        int n = help_lines(ui.help - 1, l), k;
        sp_cat(BTN_LABEL[ui.help - 1]);
        sp_cat(" BUTTON");
        for (k = 0; k < n; k++)
            sp_line(l[k]);
    } else if (ui.overlay == O_ASK) {
        sp_cat(ui.ask_q[0]);
        if (ui.ask_q[1][0]) {
            sp_cat(" ");
            sp_cat(ui.ask_q[1]);
        }
        sp_cat(". SEL: YES. HOME: NO");
    } else if (ui.overlay == O_LIST) {
        int i, h = -1;
        sp_cat(list_title);
        sp_cat(" LIST. ");
        for (i = ui.list_sel; i >= 0 && h < 0; i--)   /* the section it is in */
            if (list_rows[i].kind == R_HDR)
                h = i;
        if (h >= 0) {
            sp_row(list_rows[h]);
            sp_cat(". ");
        }
        sp_list_row();
    } else {
        sp_screen();
        if (all)
            sp_steps();
    }
}

/* the readout as said ("STEP 5 BD  TUNE 37"); empty when there is none */
static void sp_readout(void)
{
    pref_t r;
    const char *nm;
    sp_n = 0;
    sp_buf[0] = 0;
    if (ui.touched < 0 || (int32_t)(ui.touch_until - plat_ms()) <= 0 || ui.overlay != O_NONE)
        return;
    nm = readout_name(&r);
    if (lock_step() >= 0 && ui.touched < 4) {
        sp_cat("STEP ");
        sp_int(lock_step() + 1);
        sp_cat(" ");
    }
    sp_cat(nm);
    sp_cat(" ");
    sp_value(r);
}

static uint32_t sp_ctx_sig(void)
{
    uint32_t h = 2166136261u;
#define MIXIN(v) (h = (h ^ (uint32_t)(v)) * 16777619u)
    MIXIN(ui.view);
    MIXIN(ui.part);
    MIXIN(cur_page());
    MIXIN(ui.overlay);
    MIXIN(ui.help);
    MIXIN(ui.sel[ui.part]);
    MIXIN(ui.mixsel);
    MIXIN(kbd_on());
    MIXIN(ui.overlay == O_ASK ? ui.ask_act : 0);
    MIXIN(ui.overlay == O_LIST ? (uint32_t)list_title[0] << 8 | (uint32_t)list_title[1] : 0);
#undef MIXIN
    return h;
}

/* a step a key just put on or took off: "STEP 5 ON", "STEP 5 ON C3", "STEP 5 ACCENT" */
static void sp_step(int s, int accent)
{
    char t[32], *q;
    if (!ann_on())
        return;
    q = put_i(put_s(t, "STEP "), s + 1);
    if (is_drum()) {
        const dpart_t *d = &cur_pat()->drum[ui.part];
        if (accent)
            put_s(q, sm_get(d->accent, s) ? " ACCENT" : " NO ACCENT");
        else
            put_s(q, sm_get(d->hit[ui.sel[ui.part]], s) ? " ON" : " OFF");
    } else if (is_303()) {
        const bpart_t *bp = &cur_pat()->bass[bidx()];
        if (bstep_gate(&bp->step[s]) == G_REST)
            put_s(q, " OFF");
        else
            put_note(put_s(q, " ON "), held_note_of(bp, s) + bp->transpose - 24);
    }
    ann_say(t, 0, ANN_NOW);
}

static void speak(void)
{
    uint32_t now = plat_ms(), c;
    int where = ann_where();
    if (!ann_on()) {
        sp.started = 0;
        return;
    }
    if (!sp.started || where) {                       /* everything on the screen */
        sp.started = 1;
        sp.ctx = sp_ctx_sig();
        sp_readout();
        put_s(sp.knob, sp_buf);
        sp.list_sel = ui.list_sel;
        sp.playing = (int8_t)seq.playing;
        sp.pat = (int8_t)seq.ppat[part_view() ? ui.part : PART_808];
        sp_front(1);
        ann_say(sp_buf, 0, ANN_NOW);
        return;
    }
    if (seq.playing != sp.playing) {
        sp.playing = (int8_t)seq.playing;
        ann_say(seq.playing ? "PLAY" : "STOP", 0, ANN_NOW);
    }
    {
        int pat = seq.ppat[part_view() ? ui.part : PART_808];
        if (pat != sp.pat) {
            char t[8];
            sp.pat = (int8_t)pat;
            put_i(put_s(t, "P"), pat + 1);
            ann_later(t, 0, 150u, now);
        }
    }
    c = sp_ctx_sig();
    if (c != sp.ctx) {                                /* a new screen, page, card or list: said when it settles */
        sp.ctx = c;
        sp_readout();                                 /* (a readout left from the page before is not news) */
        put_s(sp.knob, sp_buf);
        sp.list_sel = ui.list_sel;
        sp.list_v = ui.overlay == O_LIST ? (int16_t)pref_get(list_rows[ui.list_sel]) : 0;
        sp_front(0);
        ann_later(sp_buf, ANN_NOW, 200u, now);
        return;
    }
    if (ui.overlay == O_LIST && ui.list_sel < ui.list_n) { /* a row moved to, or its value changed */
        pref_t r = list_rows[ui.list_sel];
        int v = r.kind == R_ACT || r.kind == R_HDR ? 0 : pref_get(r);
        if (ui.list_sel != sp.list_sel || v != sp.list_v) {
            sp.list_sel = ui.list_sel;
            sp.list_v = (int16_t)v;
            sp_n = 0;
            if (ui.list_sel > 0 && list_skip(ui.list_sel - 1)) {   /* the first row of a section: its name first */
                sp_row(list_rows[ui.list_sel - 1]);
                sp_cat(". ");
            }
            sp_list_row();
            ann_later(sp_buf, ANN_NOW, 120u, now);
        }
        return;
    }
    sp_readout();                                     /* a knob turning */
    if (sp_n && strcmp_s(sp_buf, sp.knob))
        ann_later(sp_buf, ANN_NOW, 120u, now);
    put_s(sp.knob, sp_buf);
}


#ifdef X0X_HOST
/* every screen, page, list row, value name and help card as a screen reader gets them (the "speakdump" command):
 * KIND <tab> the text sent (fm1-reader/tools/audit.mjs puts it in words with web/words/ and checks it) */
static void sp_print(const char *kind, const char *t) { printf("%s\t%s\n", kind, t); }
static void speak_dump(void)
{
    static const uint8_t views[] = {V_PART, V_SEQ, V_GEN, V_FX, V_MIX, V_HOME, V_SONG, V_PERF};
    ui_t keep = ui;
    int v, p, q, i, b, x;
    for (v = 0; v < (int)sizeof views; v++)
        for (p = 0; p < NPARTS; p++) {
            ui.view = views[v];
            ui.part = (uint8_t)p;
            ui.overlay = O_NONE;
            ui.help = 0;
            if ((ui.view == V_GEN && !is_303() && !is_drum()) || (!part_view() && p))
                continue;
            build_pages();
            for (q = 0; q < pg.n; q++) {
                *page_of(ui.view) = (uint8_t)q;
                sp_front(1);
                sp_print("SCREEN", sp_buf);
                for (i = 0; i < 4; i++) {
                    pref_t r = pg.r[q][i];
                    if (r.kind == R_NONE)
                        continue;
                    ui.touched = (int8_t)i;
                    ui.touch_until = plat_ms() + 1000u;
                    sp_readout();
                    sp_print("KNOB", sp_buf);
                    ui.touched = -1;
                }
            }
            *page_of(ui.view) = 0;
            open_list_of_pages();
            for (i = 0; i < ui.list_n; i++) {
                const x0x_param_t *d = pref_desc(list_rows[i]);
                if (list_skip(i))
                    continue;                                /* (a section's name: never selected) */
                ui.list_sel = (uint8_t)i;
                sp_front(0);
                sp_print("ROW", sp_buf);
                if (d && d->names && list_rows[i].kind != R_ACT)
                    for (x = 0; x <= d->max; x++) {
                        char num[24], unit[8];
                        pref_value_of(list_rows[i], x, num, unit);
                        put_s(put_s(put_s(put_s(put_s(sp_buf, caps_of(pref_name(list_rows[i]))), " "), num), " "), unit);
                        sp_print("VALUE", sp_buf);
                    }
            }
            ui.overlay = O_NONE;
            for (b = 0; b < NB; b++)
                for (x = 0; x < 2; x++) {
                    ui.rec = (uint8_t)x;
                    ui.help = (uint8_t)(b + 1);
                    sp_front(0);
                    sp_print("HELP", sp_buf);
                }
            ui.help = 0;
            ui.rec = 0;
        }
    ui.view = V_GLO;
    open_global();
    for (i = 0; i < ui.list_n; i++) {
        const x0x_param_t *d = pref_desc(list_rows[i]);
        if (list_skip(i))
            continue;
        ui.list_sel = (uint8_t)i;
        sp_front(0);
        sp_print("ROW", sp_buf);
        if (d && d->names && list_rows[i].kind != R_ACT)
            for (x = 0; x <= d->max; x++) {
                char num[24], unit[8];
                pref_value_of(list_rows[i], x, num, unit);
                put_s(put_s(put_s(put_s(put_s(sp_buf, caps_of(pref_name(list_rows[i]))), " "), num), " "), unit);
                sp_print("VALUE", sp_buf);
            }
    }
    ui = keep;
    build_pages();
}
#endif

#include "midicc.c"

void ui_init(void)
{
    int i;
    for (i = 0; i < NKEYS; i++) {
        if (KEY_WHITE[i] >= 0)
            WHITE_KEY[KEY_WHITE[i]] = (uint8_t)i;
        if (KEY_BLACK[i] >= 0)
            BLACK_KEY[KEY_BLACK[i]] = (uint8_t)i;
    }
    corners_init();
    /* Boot straight onto HOME's JAM page (sections + AUTO, TECHNO/REBETIKO,
     * channels on black 1-5): Jiannis 2026-12-15/16. HOME again = MIXER,
     * again = SONG. */
    ui.view = V_HOME;
    ui.prev_view = V_HOME;
    ui.part = PART_808;
    ui.page[V_HOME][0] = 0;
    ui.held_step = -1;
    ui.hold_step = -1;
    ui.chain_first = -1;
    ui.touched = -1;
    ui.overlay = O_NONE;
    os_cfg[0] = 100; os_cfg[1] = 0; os_cfg[2] = 24; os_cfg[3] = 18; os_cfg[4] = 1;
    os_cfg[5] = 0; os_cfg[6] = 1; os_cfg[7] = 1; os_cfg[8] = 0;   /* REC off, 2 bars, PLAY on */
    pf_cfg[0] = 127; pf_cfg[1] = 64; pf_cfg[2] = 100; pf_cfg[3] = 100; pf_last_key = -1;
    lock_part = 0; lock_active = 0; lock_applied = 0; lock_dropped = 0;   /* session only */
    /* pattern-cast at boot (round 4, Jiannis device bug on live):
     * the saved global sound is whatever mode was left last, so a
     * zeibekiko pattern could boot with techno instruments. Recall
     * the current pattern's own cast on the first frame instead:
     * cast_pat = -1 makes cast_tick re-seat it (seed record present:
     * old pattern base cast, hybrid-born generation seating; no
     * record: stored sound kept exactly, guards intact). cast_apply
     * preserves ui.dirty, so boot recall never autosaves/rewrites
     * the project, and notes are untouched. Genre/world/style are
     * read from the pattern itself (komp bits, drum rsv), not from
     * session song_genre, which stays 0 (no code claimed at boot). */
    cast_pat = -1;
    cast_note_applied();
    pf_cfg_push();
    os_cfg_push();
    palette_set(proj.set.palette);
    for (i = 0; i < 4; i++)
        blit_hash[i] = 0;
    build_pages();
    undo_start();                                   /* the project as loaded is where undo stops */
    cc_snapshot();                                  /* (loaded: a controller's rings catch up) */
}

/* AUTOSAVE: changes are saved by themselves while the pattern is stopped and nothing has been touched
 * for AUTOSAVE_QUIET ms, at most every AUTOSAVE_GAP ms. Stopped only: a flash erase silences the
 * audio. Only the objects that changed are written (project.c), usually one or two sectors. */
#define AUTOSAVE_QUIET 4000u
#define AUTOSAVE_GAP 20000u
static void autosave(void)
{
    uint32_t now = plat_ms();
    if (save_hold)
        return;
    if (save_wait && !seq.playing && !seq.req_stop) { /* SAVE pressed while playing: now */
        save_project();
        return;
    }
    if (!ui.dirty || (proj.set.autosave_off && !ui.last_autosave) || seq.playing || seq.req_stop || ui.rec || perf_testing() ||
        ui.overlay == O_ASK || now - ui.act_t < AUTOSAVE_QUIET || (ui.saved_t && now - ui.saved_t < AUTOSAVE_GAP))
        return;
    ui.saved_t = now;
    ui.last_autosave = 0;
    switch (project_save()) {
    case 0:
        ui.dirty = 0;
        say("AUTOSAVED", 0);
        break;
    case -7:
        warn("MEMORY FULL: NOT SAVED", 0);
        break;
    default:
        break;
    }
}

void ui_frame(void)
{
    uint32_t i;
    mir_set_playing(seq.playing);             /* mirror repair rounds cap while playing */
    static int osl_prev_state = -1, osl_prev_full;
    int osl_state = engine_oneshot_loop_state();
    if (osl_prev_state == OSL_ARMED && osl_state == OSL_RECORDING)
        say("REC LOOP RECORDING", 0);
    else if (osl_prev_state == OSL_RECORDING &&
             (osl_state == OSL_PLAYING || osl_state == OSL_MUTED))
        say(osl_state == OSL_PLAYING ? "LOOP PLAYING" : "LOOP MUTED", 0);
    if (engine_oneshot_loop_full() && !osl_prev_full)
        say("LOOP FULL", 0);
    osl_prev_state = osl_state;
    osl_prev_full = engine_oneshot_loop_full();
    input();
    solo_tick();
    world_tick();
    page_transition_cleanup();
    os_follow_tick();                 /* one-shots follow root/scale live */
    cast_tick();                      /* pattern-cast: its own instruments */
    reb_preset_guard_tick();
    undo_tick();
    autosave();
    perf_test_tick();
    if (ui.view == V_PERF && !perf_testing() && perf.phase != 4)
        perf_window(0);
    for (i = 0; i < NPARTS; i++)
        eng_peak[i] = (uint16_t)(eng_peak[i] - (eng_peak[i] >> 3));
    for (i = 0; i < NKIT * NDRUM; i++) {              /* the drum tracks' hits fall as the part meters do */
        volatile uint8_t *h = &eng_hit[i / NDRUM][i % NDRUM];
        *h = (uint8_t)(*h - (*h >> 3) - (*h ? 1 : 0));
    }
    draw_header();
    draw_main();
    draw_knobs();
    leds();
    speak();
    ann_tick(plat_ms());
    cc_snap_tick();
    ui.frame++;
}

void ui_input_only(void) { input(); page_transition_cleanup(); }
int ui_dirty(void) { return ui.dirty != 0; }
void ui_say(const char *a, const char *b) { say(a, b); }
void ui_warn(const char *a, const char *b) { warn(a, b); }

/* ---- backup and restore over USB (backup.c) ---- */
/* a backup, stopped: what is not saved yet saved first (the flash is what it sends); ui_dirty() after it says
 * whether it worked */
void ui_flush(void)
{
    if (!seq.playing && !seq.req_stop && ui.dirty && project_save() == 0) {
        ui.dirty = 0;
        save_wait = 0;
    }
}
void ui_hold_saves(int on) { save_hold = (uint8_t)(on != 0); }
void ui_redraw(void)
{
    int i;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    for (i = 0; i < 4; i++)
        blit_hash[i] = 0;
}
/* screen mirroring (mirror.c): the whole screen drawn again at the next frame, without
 * blanking it first: the hashes reset, so header, main and knobs all go out whole */
void ui_mirror_redraw(void)
{
    int i;
    for (i = 0; i < 4; i++)
        blit_hash[i] = 0;
    knobs_last_sig = 0;
}
/* a restore wrote the project: all of it from the flash again, as at power-on (stopped: a restore is refused while
 * playing); undo starts over from it */
void app_restored(void)
{
    project_flash_changed();
    if (project_load() != 0)
        project_defaults();                      /* (as at power-on: a project that does not load whole) */
    reb_preset_guard = 0;
    engine_apply_sound(&proj.sound);
    reb_preset_guard_tick();
    /* As at power-on (main_fm1.c): a restored project is not trusted either. */
    proj.set.bpm_x10 = proj.set.bpm_x10 < 200 ? 200 : proj.set.bpm_x10 > 3000 ? 3000 : proj.set.bpm_x10;
    proj.set.accent_q7 = proj.set.accent_q7 > 127 ? 127 : proj.set.accent_q7;
    seq.bpm = (float)proj.set.bpm_x10 / 10.0f;
    seq.accent_q7 = proj.set.accent_q7;
    project_apply_io();
    engine_motion_reset();
    /* runtime performance state is not in the backup and must not leak
     * into the restored project: JAM section/AUTO, latched PERFX, the
     * REC LOOP (session-only) and any preview note still sounding. */
    seq_jam_reset(&seq, SEC_INTRO);
    perf_clear();
    engine_oneshot_loop(0, 0);        /* CLEAR: events, arm/record, held repeats */
    preview_release_all();
    save_wait = 0;
    ui.dirty = 0;
    ui.song_sel = 0;
    ui_redraw();
    ui_init();
}
