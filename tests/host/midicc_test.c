/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X's MIDI CC map (firmware/src/app/engine.c): each drum voice's CCs reach its Level, Tune and Decay by name;
 * every CC that is not an alias is the one its pot sends back, on its own role; a value sent and taken back in
 * is the value it was, for every pot's range; the aliases are never sent. */
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/app/engine.h"
#include "../../firmware/src/app/plat.h"
#include "../../firmware/src/dsp/synthva.h"
#include "../../firmware/src/dsp/synthfm.h"
#include "../../firmware/src/dsp/pluck.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("  FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

/* the platform engine.c needs (nothing plays here) */
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t a) { (void)fn; (void)a; return 0; }
int plat_cpu2_wait(void) { return 0; }
uint32_t plat_cycles(void) { return 0; }
uint32_t plat_ticks24(void) { return 0; }
int plat_midi_in(uint32_t *p) { (void)p; return 0; }
int plat_usb_midi_connected(void) { return 1; }
uint32_t plat_master(void) { return 4096; }
int plat_slot_zones(int k) { (void)k; return 0; }
const uint8_t *plat_slot(int k, int z, uint32_t *n, uint32_t *r, char nm[9]) { (void)k; (void)z; (void)n; (void)r; (void)nm; return 0; }
static uint32_t sent[4], nsent;
void plat_midi_out(uint32_t p) { if (nsent < 4) sent[nsent] = p; nsent++; }
void plat_midi_out_main(uint32_t p) { plat_midi_out(p); }
int plat_midi_out_room(void) { return 64; }

static int named(int t, int v, int i, const char *n)
{
    const x0x_param_t *d = engine_param(t, v, i);
    return d && !strcmp(d->name, n);
}

int main(void)
{
    static const uint8_t DEF_CH[NPARTS] = {10, 1, 2, 3, 4};
    int role, cc, t, v, i, kit, k, x, r2, mapped = 0;
    const x0x_param_t *engine_sel;
    for (k = 0; k < NPARTS; k++)
        seq.ch[k] = DEF_CH[k];
    engine_sel = engine_param(T_303, 1, SYNTHFM_NPARAMS);
    CHECK(engine_nparams(T_303, 1) == SYNTHFM_NPARAMS + 1, "Synth 1 exposes eight bass controls and one bass-preset selector");
    CHECK(engine_sel && engine_sel->max == 10 && engine_sel->def == 10 && engine_sel->names &&
          !strcmp(engine_sel->names[0], "Deep Round") && !strcmp(engine_sel->names[7], "Long Sub") &&
          !strcmp(engine_sel->names[8], "Clean Sub") && !strcmp(engine_sel->names[9], "Dub Round") &&
          !strcmp(engine_sel->names[10], "Analog Punch"),
          "Synth 1 exposes eleven bass presets and defaults to Analog Punch");
    CHECK(named(T_303, 1, 0, "Harmonics") && named(T_303, 1, 1, "Bite") &&
          named(T_303, 1, 2, "Growl"), "Synth 1 exposes bass-specific tone controls");
    engine_sel = engine_param(T_303, 2, SYNTHVA_NPARAMS);
    CHECK(engine_sel && engine_sel->max == 2 && engine_sel->names &&
          !strcmp(engine_sel->names[0], "VA") && !strcmp(engine_sel->names[1], "FM") &&
          !strcmp(engine_sel->names[2], "PLUCK"),
          "Synth 2 has an independent engine selector (VA, FM, PLUCK)");
    engine_sel = engine_param(T_303, 2, SYNTHVA_NPARAMS + 1);
    CHECK(engine_sel && engine_sel->max == SYNTHVA_PRESETS - 1 &&
          !strcmp(engine_sel->names[SYNTHVA_PRESETS - 1], "Dub Stab"),
          "Synth 2 VA has its own nine-preset selector (Dub Stab last)");

    engine_cc_config(CC_OUT_KNOBS, 0);
    /* the drum voices: Level 102-112, Tune 20-30, Decay 70-80 (the 808 kit uses its own per-voice decay pots) */
    for (kit = 0; kit < NKIT; kit++)
        for (v = 0; v < NDRUM; v++) {
            int tk = T_808, nr = 0;
            CHECK(engine_cc_param(kit, 102 + v, &t, &k, &i) && t == tk && k == v && named(t, v, i, "Level"),
                  "kit %d voice %d: CC %d is not its Level", kit, v, 102 + v);
            CHECK(engine_cc_param(kit, 20 + v, &t, &k, &i) && t == tk && k == v && named(t, v, i, "Tune"),
                  "kit %d voice %d: CC %d is not its Tune", kit, v, 20 + v);
            if (nr)
                CHECK(!engine_cc_param(kit, 70 + v, &t, &k, &i), "the 808 voice has no Decay");
            else
                CHECK(engine_cc_param(kit, 70 + v, &t, &k, &i) && t == tk && k == v &&
                      (named(t, v, i, "Decay") || (!kit && v == 6 && named(t, v, i, "Tail"))),
                      "kit %d voice %d: CC %d is not its Decay", kit, v, 70 + v);
        }
    CHECK(engine_cc_param(PART_808, 12, &t, &v, &i) && named(t, v, i, "Accent"), "the 808 kit's Accent");
    CHECK(engine_cc_param(PART_808, 12, &t, &v, &i) && named(t, v, i, "Accent"), "the 808 kit's Accent");
    /* every CC there is: an alias or the pot's own; what the pot sends comes back as it was */
    for (role = 0; role <= CC_ROLE_MIX; role++)
        for (cc = 0; cc < 128; cc++) {
            const x0x_param_t *d;
            int own, alias;
            if (!engine_cc_param(role, cc, &t, &v, &i))
                continue;
            d = engine_param(t, v, i);
            CHECK(d != 0, "role %d CC %d: no pot", role, cc);
            if (!d)
                continue;
            own = engine_cc_of(t, v, i, &r2);
            alias = (role >= PART_303A && role <= PART_SYNTH3 && (cc == 74 || cc == 71 || cc == 75)) ||
                    (role == CC_ROLE_MIX && (cc == 74 || (cc >= 102 && cc < 102 + NPARTS)));
            if (alias) {
                CHECK(own != cc, "role %d CC %d is an alias and is sent", role, cc);
                continue;
            }
            mapped++;
            CHECK(own == cc && r2 == role, "role %d CC %d: its pot sends CC %d on role %d", role, cc, own, r2);
            for (x = 0; x <= d->max; x++) {
                int y, back;
                nsent = 0;
                engine_cc_send(t, v, i, x);
                CHECK(nsent >= 1, "role %d CC %d: nothing sent", role, cc);
                y = (int)(sent[0] >> 24 & 0x7Fu);
                CHECK((sent[0] >> 16 & 0x7Fu) == (uint32_t)cc && (sent[0] >> 8 & 0xFFu) == (0xB0u | (uint32_t)engine_cc_chan(role)),
                      "role %d CC %d: sent as %08X", role, cc, sent[0]);
                back = (y * d->max + 63) / 127;                     /* (midicc.c cc_in) */
                CHECK(back == x, "role %d CC %d (max %d): %d went out as %d, came back %d", role, cc, d->max, x, y, back);
                if (back != x)
                    break;
            }
        }
    CHECK(mapped == 105, "%d CCs mapped (Synth 3 + per-part DJ filter, 0.2.19)", mapped);
    /* a part's level also goes out on MIX MIDI CH's 102-106 */
    nsent = 0;
    engine_cc_send(T_MIX, PART_303B, MX_LEVEL, 100);
    CHECK(nsent == 2 && (sent[1] >> 16 & 0x7Fu) == 104 && (sent[1] >> 8 & 0xFFu) == 0xB0u, "Synth 1 level on 104");
    nsent = 0;
    engine_cc_send(T_MIX, PART_SYNTH2, MX_LEVEL, 100);
    CHECK(nsent == 2 && (sent[1] >> 16 & 0x7Fu) == 105 && (sent[1] >> 8 & 0xFFu) == 0xB0u, "Synth 2 level on 105");
    /* OFF sends nothing; a part whose channel is OFF neither (but its level still on MIX MIDI CH) */
    engine_cc_config(CC_OUT_OFF, 0);
    nsent = 0;
    engine_cc_send(T_303, 0, 0, 64);
    CHECK(nsent == 0, "CC OUT OFF sent %u", nsent);
    engine_cc_config(CC_OUT_KNOBS, 0);
    seq.ch[PART_303A] = SEQ_CH_OFF;
    nsent = 0;
    engine_cc_send(T_303, 0, 0, 64);
    CHECK(nsent == 0, "303 A's channel OFF sent %u", nsent);
    nsent = 0;
    engine_cc_send(T_MIX, PART_303A, MX_LEVEL, 64);
    CHECK(nsent == 1 && (sent[0] >> 16 & 0x7Fu) == 103, "303 A's level on MIX MIDI CH only");
    /* Project restore must preserve Synth 1's eight saved edits after loading its preset. */
    {
        static pattern_t patterns[NPAT];
        static song_t song;
        static lane_t lanes[NLANE];
        static sound_t base, saved;
        static int32_t audio[2];
        uint8_t custom[SYNTHFM_NPARAMS];
        int p, j;

        for (p = 0; p < NPAT; p++)
            pattern_init(&patterns[p], (uint32_t)(p + 1), (uint32_t)(p + 101));

        engine_sound_defaults(&base);
        CHECK(base.v[T_303][1][SYNTHFM_NPARAMS] == 10,
              "fresh project Synth 1 preset is Analog Punch");
        for (j = 0; j < SYNTHFM_NPARAMS; j++)
            CHECK(base.v[T_303][1][j] == synthfm_bass_preset_value(10, j),
                  "fresh project Synth 1 pot %d matches Analog Punch", j);
        CHECK(base.v[T_MIX][PART_303B][MX_LEVEL] == 96 &&   /* 0.2.26 seating, restored 0.2.34 */
              base.v[T_MIX][PART_303B][MX_REV] == 0 &&
              base.v[T_MIX][PART_303B][MX_DLY] == 0,
              "fresh project Synth 1 is strong and dry");
        engine_init(patterns, &song, lanes, &base);
        engine_sound_defaults(&saved);

        saved.v[T_303][1][SYNTHFM_NPARAMS] = 5;
        for (j = 0; j < SYNTHFM_NPARAMS; j++) {
            custom[j] = (uint8_t)((synthfm_bass_preset_value(5, j) + 37u) & 127u);
            saved.v[T_303][1][j] = custom[j];
        }

        engine_apply_sound(&saved);
        engine_render(audio, 1);

        for (j = 0; j < SYNTHFM_NPARAMS; j++)
            CHECK(engine_host_synth1_param(j) == custom[j],
                  "Synth 1 restore param %d: expected %u, got %u",
                  j, custom[j], engine_host_synth1_param(j));

        /* Project restore must preserve Synth 2's saved PLUCK tweaks after
         * loading its engine and instrument (the preset load resets the pots). */
        {
            uint8_t pluck_custom[PLUCK_NPARAMS];
            engine_sound_defaults(&saved);
            saved.v[T_303][2][SYNTHVA_NPARAMS] = 2;       /* plucked strings */
            saved.v[T_303][2][SYNTHVA_NPARAMS + 1] = 0;   /* bouzouki */
            for (j = 0; j < PLUCK_NPARAMS; j++) {
                pluck_custom[j] = (uint8_t)((pluck_preset_value(0, j) + 37u) & 127u);
                saved.v[T_303][2][j] = pluck_custom[j];
            }
            engine_apply_sound(&saved);
            engine_render(audio, 1);
            for (j = 0; j < PLUCK_NPARAMS; j++)
                CHECK(engine_host_synth2_pluck_param(j) == pluck_custom[j],
                      "Synth 2 pluck restore param %d: expected %u, got %u",
                      j, pluck_custom[j], engine_host_synth2_pluck_param(j));
        }
    }

    printf(fails ? "midicc: %d FAILED\n" : "midicc: all ok\n", fails);
    return fails != 0;
}
