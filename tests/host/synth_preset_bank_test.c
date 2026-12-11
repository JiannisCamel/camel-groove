/* SPDX-License-Identifier: GPL-3.0-only */
/* Exercise every factory preset on both CAMEL X0X synth engines. */
#include <math.h>
#include <stdio.h>
#include "firmware/src/dsp/synthva.h"
#include "firmware/src/dsp/synthfm.h"

static int render_ok(float *out, int n)
{
    int i;
    float peak = 0.0f;
    for (i = 0; i < n; ++i) {
        float a = fabsf(out[i]);
        if (!isfinite(out[i])) return 0;
        if (a > peak) peak = a;
    }
    return peak <= 1.0f;
}

static float rms_difference(const float *a, const float *b, int n)
{
    int i;
    double sum = 0.0;
    for (i = 0; i < n; ++i) {
        double d = (double)a[i] - (double)b[i];
        sum += d * d;
    }
    return (float)sqrt(sum / (double)n);
}

int main(void)
{
    synthva_t va;
    synthfm_t fm;
    float a[256], b[256], reference[256];
    int p, block;

    synthva_init(&va);
    synthfm_init(&fm);
    if (synthva_preset_count() != SYNTHVA_PRESETS ||
        synthfm_preset_count() != SYNTHFM_PRESETS) return 1;

    for (p = 0; p < SYNTHVA_PRESETS; ++p) {
        if (!synthva_preset_name(p) || !synthva_preset_name(p)[0]) return 2;
        synthva_init(&va);
        synthva_load_preset(&va, p);
        synthva_note_on(&va, 60, 110);
        synthva_render(&va, a, 256);
        if (!render_ok(a, 256)) return 3;
        if (p == 0) {
            for (block = 0; block < 256; ++block) reference[block] = a[block];
        } else if (rms_difference(reference, a, 256) < 0.002f) {
            fprintf(stderr, "VA presets 0 and %d render almost identically\n", p);
            return 6;
        }
        synthva_note_off(&va, 60);
        for (block = 0; block < 12; ++block) {
            synthva_render(&va, a, 256);
            if (!render_ok(a, 256)) return 3;
        }
    }

    for (p = 0; p < SYNTHFM_PRESETS; ++p) {
        if (!synthfm_preset_name(p) || !synthfm_preset_name(p)[0]) return 4;
        synthfm_init(&fm);
        synthfm_load_preset(&fm, p);
        synthfm_note_on(&fm, 60, 110);
        synthfm_render(&fm, b, 256);
        if (!render_ok(b, 256)) return 5;
        if (p == 0) {
            for (block = 0; block < 256; ++block) reference[block] = b[block];
        } else if (rms_difference(reference, b, 256) < 0.002f) {
            fprintf(stderr, "FM presets 0 and %d render almost identically\n", p);
            return 7;
        }
        synthfm_note_off(&fm, 60);
        for (block = 0; block < 12; ++block) {
            synthfm_render(&fm, b, 256);
            if (!render_ok(b, 256)) return 5;
        }
    }

    /* Synth 1's dedicated bass bank: eleven distinct patches (eight FM plus
     * Clean Sub, Dub Round and Analog Punch), independent of Synth 2. */
    if (synthfm_bass_preset_count() != SYNTHFM_BASS_PRESETS) return 8;
    for (p = 0; p < SYNTHFM_BASS_PRESETS; ++p) {
        const char *name = synthfm_bass_preset_name(p);
        if (!name || !name[0]) return 9;
        synthfm_init(&fm);
        synthfm_load_bass_preset(&fm, p);
        synthfm_note_on(&fm, 36, 112);
        synthfm_render(&fm, b, 256);
        if (!render_ok(b, 256)) return 10;
        if (p == 0) {
            for (block = 0; block < 256; ++block) reference[block] = b[block];
        } else if (rms_difference(reference, b, 256) < 0.001f) {
            fprintf(stderr, "Synth 1 bass presets 0 and %d render almost identically\n", p);
            return 11;
        }
        synthfm_note_off(&fm, 36);
        for (block = 0; block < 12; ++block) {
            synthfm_render(&fm, b, 256);
            if (!render_ok(b, 256)) return 10;
        }
    }

    puts("synth-preset-bank: ok (VA/FM and 11 dedicated Synth 1 bass presets, distinct, finite, headroom)");
    return 0;
}
