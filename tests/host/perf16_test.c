/* SPDX-License-Identifier: GPL-3.0-only */
/* PERFX sine checks (0.2.20 audit; guard stack budget 0.2.28): PITCH/SHIMMER really rise an octave
 * (the granular lag reset used to re-pin the read head every sample),
 * WET 0 means no effect (not the default), SUB DROP follows the master
 * volume, and stacked effects stay under the soft ceiling. */
#include <stdio.h>
#include <math.h>
#include "app/engine.h"
#include "app/plat.h"
/* engine.c's platform hooks, stubbed (as in midicc_test.c) */
uint32_t plat_cycles(void) { return 0; }
uint32_t plat_ticks24(void) { return 0; }
int plat_cpu2_run(void (*fn)(uint32_t), uint32_t arg) { (void)fn; (void)arg; return 0; }
int plat_cpu2_wait(void) { return 1; }
uint32_t plat_master(void) { return 4096; }
void plat_midi_out(uint32_t pkt) { (void)pkt; }
void plat_midi_out_main(uint32_t pkt) { (void)pkt; }
int plat_midi_out_room(void) { return 64; }
int plat_midi_in(uint32_t *p) { (void)p; return 0; }
int plat_usb_midi_connected(void) { return 1; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
int main(void)
{
    float peak = 0;
    int dry, pitch, shimmer;
    engine_perf_cfg(127, 64, 127, 127);
    dry = engine_host_perf16_sine(220.0f, 0, 1.0f, &peak);
    printf("dry 220Hz crossings/0.5s %d peak %.3f\n", dry, peak);
    CHECK(dry > 200 && dry < 240, "dry crossings %d", dry);
    pitch = engine_host_perf16_sine(220.0f, FX16_PITCH, 1.0f, &peak);
    printf("PITCH crossings/0.5s %d peak %.3f\n", pitch, peak);
    CHECK(pitch > 360, "PITCH did not rise an octave (%d vs dry %d)", pitch, dry);
    shimmer = engine_host_perf16_sine(220.0f, FX16_SHIMMER, 1.0f, &peak);
    printf("SHIMMER crossings/0.5s %d peak %.3f\n", shimmer, peak);
    CHECK(peak > 0.55f, "SHIMMER halo missing (peak %.3f vs dry 0.400)", peak);  /* dry keeps the crossings; the halo shows in level */
    /* WET 0: DRIVE held but nothing happens */
    engine_perf_cfg(0, 64, 127, 127);
    dry = engine_host_perf16_sine(220.0f, FX16_DRIVE, 1.0f, &peak);
    printf("WET0 DRIVE peak %.3f\n", peak);
    CHECK(peak < 0.45f, "WET 0 still effected (peak %.3f)", peak);
    /* SUB DROP follows master volume */
    engine_perf_cfg(127, 64, 127, 127);
    engine_host_perf16_sine(220.0f, FX16_SUB, 1.0f, &peak);
    {
        float full = peak;
        engine_host_perf16_sine(220.0f, FX16_SUB, 0.1f, &peak);
        printf("SUB peak vol1 %.3f vol0.1 %.3f\n", full, peak);
        CHECK(peak < full - 0.1f, "SUB ignores master volume (%.3f vs %.3f)", peak, full);
    }
    /* guard stack budget (0.2.28 cost-weighted; draft6 part C starts
     * it at L1): cheap stacks survive L2 whole, heavy stacks shed,
     * L3 keeps a musical core and never silences a lone heavy effect */
    {
        unsigned cheap = FX16_LOW | FX16_HIGH | FX16_BAND | FX16_TREMOLO |
                         FX16_PAN | FX16_SUB | FX16_CRUSH;
        unsigned heavy = FX16_SPRING | FX16_SHIMMER | FX16_PITCH;
        CHECK(engine_host_guard_held(cheap, 2) == cheap,
              "L2 shed cheap stack %04x", engine_host_guard_held(cheap, 2));
        CHECK(engine_host_guard_held(heavy, 2) == FX16_SPRING,
              "L2 heavy stack %04x", engine_host_guard_held(heavy, 2));
        CHECK(engine_host_guard_held(0xFFFFu, 3) == (FX16_LOW | FX16_ECHO),
              "L3 all-held core %04x", engine_host_guard_held(0xFFFFu, 3));
        CHECK(engine_host_guard_held(FX16_PITCH, 3) == FX16_PITCH,
              "L3 silenced lone PITCH");
        /* L1 (budget 18): heavy extras shed, the musical core and the
         * cheap movers stay -- this is shed before any approved voice */
        CHECK(engine_host_guard_held(0xFFFFu, 1) ==
              (FX16_LOW | FX16_ECHO | FX16_DUB | FX16_HIGH | FX16_DRIVE |
               FX16_BAND | FX16_CHORUS | FX16_TREMOLO | FX16_PAN | FX16_SUB),
              "L1 all-held core %04x", engine_host_guard_held(0xFFFFu, 1));
        CHECK(engine_host_guard_held(cheap, 1) == cheap,
              "L1 shed cheap stack %04x", engine_host_guard_held(cheap, 1));
        CHECK((engine_host_guard_held(0xFFFFu, 2) &
               (FX16_LOW | FX16_ECHO | FX16_DUB)) ==
              (FX16_LOW | FX16_ECHO | FX16_DUB),
              "L2 all-held lost filter/echo/dub %04x",
              engine_host_guard_held(0xFFFFu, 2));
    }
    /* guard table (draft6 part C): approved sounds are protected --
     * L1 cuts neither kompania (3) nor SYNTH 3 (4), kompania holds 3
     * through L2, and 303 lite exists only at emergency L3; the
     * shedding before that is one-shots, PERF16 budget and tails */
    {
        static const int want[4][5] = {  /* os, s3, komp, lite, perf */
            {4, 4, 3, 0, 99}, {2, 4, 3, 0, 18},
            {1, 3, 3, 0, 10}, {1, 1, 1, 1, 4}};
        static const float want_tail[4] = {0.0f, 0.010f, 0.032f, 0.056f};
        int lv;
        for (lv = 0; lv < 4; lv++) {
            int os, s3, komp, lite, perf;
            float tail;
            engine_host_guard_caps(lv, &os, &s3, &komp, &lite, &perf, &tail);
            CHECK(os == want[lv][0] && s3 == want[lv][1] &&
                  komp == want[lv][2] && lite == want[lv][3] &&
                  perf == want[lv][4] && tail == want_tail[lv],
                  "guard table L%d os%d s3%d komp%d lite%d perf%d tail%g",
                  lv, os, s3, komp, lite, perf, (double)tail);
        }
        /* pre-arm: only L1 -> L2 low-priority shedding near a deriving
         * barline; never from L0, never into L3, never mid-bar */
        CHECK(engine_host_guard_prearm(1, 1, 1) == 2, "prearm L1 barline");
        CHECK(engine_host_guard_prearm(1, 0, 1) == 1, "prearm L1 mid-bar");
        CHECK(engine_host_guard_prearm(1, 1, 0) == 1, "prearm no derivation");
        CHECK(engine_host_guard_prearm(0, 1, 1) == 0, "prearm from L0");
        CHECK(engine_host_guard_prearm(2, 1, 1) == 2, "prearm into L3");
        CHECK(engine_host_guard_prearm(3, 1, 1) == 3, "prearm at L3");
    }
    /* DRIVE at DEPTH 0 is unity, not a 5 dB drop */
    engine_perf_cfg(127, 64, 0, 127);
    engine_host_perf16_sine(220.0f, FX16_DRIVE, 1.0f, &peak);
    printf("DRIVE depth0 peak %.3f\n", peak);
    CHECK(peak > 0.36f && peak < 0.44f, "DRIVE depth 0 not unity (peak %.3f)", peak);
    /* SPRING/SHIMMER at SPACE 0 still ring (a floor, not silence) */
    engine_perf_cfg(127, 64, 127, 0);
    engine_host_perf16_sine(220.0f, FX16_SPRING, 1.0f, &peak);
    printf("SPRING space0 peak %.3f\n", peak);
    CHECK(peak > 0.42f, "SPRING silent at SPACE 0 (peak %.3f)", peak);
    engine_host_perf16_sine(220.0f, FX16_SHIMMER, 1.0f, &peak);
    printf("SHIMMER space0 peak %.3f\n", peak);
    CHECK(peak > 0.45f, "SHIMMER silent at SPACE 0 (peak %.3f)", peak);
    engine_perf_cfg(127, 64, 127, 127);
    /* everything stacked: soft ceiling holds */
    engine_host_perf16_sine(220.0f, 0xFFFFu, 1.0f, &peak);
    printf("all stacked peak %.3f\n", peak);
    CHECK(peak <= 1.06f, "stacked peak past ceiling %.3f", peak);
    printf(fails ? "perf16: %d FAIL\n" : "perf16: ok\n", fails);
    return fails != 0;
}
