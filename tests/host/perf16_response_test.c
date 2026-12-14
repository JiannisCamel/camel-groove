/* SPDX-License-Identifier: GPL-3.0-only */
/* PERFX frequency-response measurement (ChatGPT audit 0.2.22 follow-up):
 * sine sweeps through LOW/HIGH/BAND/FLANGE at knob extremes, every one of
 * the 16 effects for level/peak/DC sanity, and stacked pairs. ECHO/DUB act
 * on the send delay pre-master (perf_delay_control), so in this harness
 * they correctly leave the master sine untouched; their audible path is
 * covered by the scenarios. Prints the measured table; checks bounds. */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "app/engine.h"
#include "app/plat.h"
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
#define N 22050
static float L[N], R[N];
typedef struct { double fund_db, rms_db, peak, dc; } meas_t;
static meas_t measure(float freq, unsigned held)
{
    meas_t m; int i, got; double re = 0, im = 0, ss = 0, dc = 0, pk = 0;
    got = engine_host_perf16_capture(freq, held, 1.0f, 3.0f, L, R, N);
    for (i = 0; i < got; i++) {
        double ph = 6.283185307179586 * freq * i / 44100.0;
        re += L[i] * cos(ph); im -= L[i] * sin(ph);
        ss += (double)L[i] * L[i]; dc += L[i];
        if (fabs(L[i]) > pk) pk = fabs(L[i]);
        CHECK(isfinite(L[i]) && isfinite(R[i]), "non-finite sample held=%04x f=%.0f", held, freq);
    }
    m.fund_db = 20.0 * log10((2.0 * sqrt(re * re + im * im) / got) / 0.4 + 1e-12);
    m.rms_db = 10.0 * log10((ss / got) / (0.4 * 0.4 / 2.0) + 1e-12);
    m.peak = pk; m.dc = dc / got;
    return m;
}
static const char *names[16] = { "ECHO","SPRING","PHASER","CHORUS","LOW","HIGH","FLANGE","BAND",
                                 "SHIMMER","DRIVE","CRUSH","DUB","TREMOLO","PAN","PITCH","SUB" };
int main(void)
{
    static const float fr[] = { 50, 100, 200, 400, 800, 1600, 3200, 6400, 12000 };
    static const int filt[4] = { 4, 5, 6, 7 };   /* LOW HIGH FLANGE BAND */
    int i, k, t;
    for (t = 0; t < 3; t++) {                    /* TONE 0 / 64 / 127 */
        int tone = t == 0 ? 0 : t == 1 ? 64 : 127;
        engine_perf_cfg(127, tone, 127, 127);
        printf("TONE %d fundamental gain dB:", tone);
        for (i = 0; i < 9; i++) printf(" %gHz", fr[i]);
        printf("\n");
        for (k = 0; k < 4; k++) {
            printf("  %-7s", names[filt[k]]);
            for (i = 0; i < 9; i++) {
                meas_t m = measure(fr[i], 1u << filt[k]);
                printf(" %+6.1f", m.fund_db);
                CHECK(m.peak <= 1.06, "%s peak %.3f", names[filt[k]], m.peak);
                CHECK(fabs(m.dc) < 0.02, "%s DC %.4f", names[filt[k]], m.dc);
            }
            printf("\n");
        }
    }
    /* shape assertions at TONE 64 */
    engine_perf_cfg(127, 64, 127, 127);
    CHECK(measure(100, FX16_LOW).fund_db > -3.0, "LOW kills 100Hz");
    CHECK(measure(6400, FX16_LOW).fund_db < -12.0, "LOW passes 6.4kHz");
    CHECK(measure(6400, FX16_HIGH).fund_db > -6.0, "HIGH kills 6.4kHz");
    CHECK(measure(100, FX16_HIGH).fund_db < -12.0, "HIGH passes 100Hz");
    CHECK(measure(800, FX16_BAND).fund_db > measure(100, FX16_BAND).fund_db + 6.0, "BAND not banded low");
    CHECK(measure(800, FX16_BAND).fund_db > measure(6400, FX16_BAND).fund_db + 6.0, "BAND not banded high");
    /* every effect: level sanity at two frequencies, knob extremes */
    for (k = 0; k < 16; k++) {
        meas_t a, b;
        engine_perf_cfg(127, 64, 127, 127);
        a = measure(220, 1u << k); b = measure(1000, 1u << k);
        printf("%-8s 220Hz rms %+6.1fdB peak %.3f dc %+.4f | 1kHz rms %+6.1fdB peak %.3f\n",
               names[k], a.rms_db, a.peak, a.dc, b.rms_db, b.peak);
        CHECK(a.peak <= 1.06 && b.peak <= 1.06, "%s peak", names[k]);
        CHECK(fabs(a.dc) < 0.05 && fabs(b.dc) < 0.05, "%s DC", names[k]);
        engine_perf_cfg(127, 0, 0, 0);
        a = measure(220, 1u << k);
        engine_perf_cfg(127, 127, 127, 127);
        b = measure(220, 1u << k);
        CHECK(a.peak <= 1.06 && b.peak <= 1.06, "%s knob-extreme peak %.3f/%.3f", names[k], a.peak, b.peak);
    }
    /* WET 0: every effect silent (dry passes) */
    engine_perf_cfg(0, 64, 127, 127);
    for (k = 0; k < 16; k++) {
        meas_t a = measure(220, 1u << k);
        if (k != 15) CHECK(fabs(a.rms_db) < 1.0, "%s audible at WET0 (%+.1fdB)", names[k], a.rms_db);
    }
    /* stacked pairs + all: ceiling */
    engine_perf_cfg(127, 64, 127, 127);
    for (i = 0; i < 16; i++) for (k = i + 1; k < 16; k++) {
        meas_t a = measure(220, (1u << i) | (1u << k));
        CHECK(a.peak <= 1.06, "pair %s+%s peak %.3f", names[i], names[k], a.peak);
    }
    {
        meas_t a = measure(220, 0xFFFFu);
        printf("all16 rms %+6.1fdB peak %.3f dc %+.4f\n", a.rms_db, a.peak, a.dc);
        CHECK(a.peak <= 1.06, "all16 peak");
    }
    /* response time (0.2.23, user's report: HIGH/LOW felt dead): the
     * stacked triple glide needed LOW 1.37 s / HIGH 0.94 s to reach
     * 90% attenuation; one glide must land in a few hundred ms */
    {
        static float bl[132300], br[132300];
        static const struct { const char *n; float f; unsigned h; double t50, t90; } rt[4] = {
            {"LOW", 6400, FX16_LOW, 300, 600}, {"HIGH", 100, FX16_HIGH, 300, 500},
            {"BAND", 100, FX16_BAND, 200, 400}, {"BAND", 6400, FX16_BAND, 300, 500}};
        int q;
        for (q = 0; q < 4; q++) {
            int got, w, j;
            double dry = 0.4 / sqrt(2.0), ss = 0, fin, t50 = -1, t90 = -1;
            engine_perf_cfg(127, 64, 127, 127);
            got = engine_host_perf16_capture(rt[q].f, rt[q].h, 1.0f, 3.0f, bl, br, 132300);
            for (j = got - 22050; j < got; j++) ss += (double)bl[j] * bl[j];
            fin = -20.0 * log10(sqrt(ss / 22050.0) / dry);
            for (w = 0; w + 441 <= got; w += 441) {
                double att;
                ss = 0;
                for (j = w; j < w + 441; j++) ss += (double)bl[j] * bl[j];
                att = -20.0 * log10(sqrt(ss / 441.0) / dry + 1e-12);
                if (t50 < 0 && att >= 0.5 * fin) t50 = w / 44.1;
                if (t90 < 0 && att >= 0.9 * fin) t90 = w / 44.1;
            }
            printf("%s %.0fHz response: final %.1fdB t50 %.0fms t90 %.0fms\n",
                   rt[q].n, rt[q].f, fin, t50, t90);
            CHECK(t50 > 0 && t50 < rt[q].t50, "%s t50 %.0fms", rt[q].n, t50);
            CHECK(t90 > 0 && t90 < rt[q].t90, "%s t90 %.0fms", rt[q].n, t90);
        }
    }
    printf(fails ? "perf16_response: %d FAIL\n" : "perf16_response: ok\n", fails);
    return fails != 0;
}
