/* SPDX-License-Identifier: GPL-3.0-only */
/* Two instances of each engine must remain independent, as Synth 1 and Synth 2 do. */
#include <math.h>
#include <stdio.h>
#include "firmware/src/dsp/synthva.h"
#include "firmware/src/dsp/synthfm.h"

static int finite_block(const float *p, int n)
{
    int i;
    for (i = 0; i < n; ++i)
        if (!isfinite(p[i])) return 0;
    return 1;
}
static float peak(const float *p, int n)
{
    int i; float m = 0.0f;
    for (i = 0; i < n; ++i) {
        float a = fabsf(p[i]);
        if (a > m) m = a;
    }
    return m;
}
static int silent(const float *p, int n)
{
    return peak(p, n) < 1.0e-7f;
}
int main(void)
{
    synthva_t va1, va2;
    synthfm_t fm1, fm2;
    float a[256], b[256];
    int k;

    synthva_init(&va1); synthva_init(&va2);
    synthva_load_preset(&va1, 0); synthva_load_preset(&va2, 7);
    synthva_set(&va1, SYNTHVA_CUTOFF, 12);
    synthva_set(&va1, SYNTHVA_RELEASE, 1);
    if (synthva_get(&va2, SYNTHVA_CUTOFF) == synthva_get(&va1, SYNTHVA_CUTOFF)) return 1;
    synthva_note_on(&va1, 48, 110);
    for (k = 0; k < 8; ++k) {
        synthva_render(&va1, a, 256); synthva_render(&va2, b, 256);
        if (!finite_block(a, 256) || !finite_block(b, 256) || silent(a, 256) || !silent(b, 256)) return 2;
    }
    synthva_note_on(&va2, 72, 100);
    synthva_note_off(&va1, 48);
    for (k = 0; k < 24; ++k) {
        synthva_render(&va1, a, 256); synthva_render(&va2, b, 256);
        if (!finite_block(a, 256) || !finite_block(b, 256) || silent(b, 256)) return 3;
    }
    synthva_all_off(&va1);
    for (k = 0; k < 160; ++k) {
        synthva_render(&va1, a, 256); synthva_render(&va2, b, 256);
        if (!finite_block(a, 256) || !finite_block(b, 256) || silent(b, 256)) return 4;
    }
    if (!silent(a, 256)) return 4;

    synthfm_init(&fm1); synthfm_init(&fm2);
    synthfm_load_preset(&fm1, 1); synthfm_load_preset(&fm2, 6);
    synthfm_set(&fm1, SYNTHFM_INDEX, 110);
    synthfm_set(&fm1, SYNTHFM_RELEASE, 1);
    if (synthfm_get(&fm2, SYNTHFM_INDEX) == synthfm_get(&fm1, SYNTHFM_INDEX)) return 5;
    synthfm_note_on(&fm1, 45, 110);
    for (k = 0; k < 8; ++k) {
        synthfm_render(&fm1, a, 256); synthfm_render(&fm2, b, 256);
        if (!finite_block(a, 256) || !finite_block(b, 256) || silent(a, 256) || !silent(b, 256)) return 6;
    }
    synthfm_note_on(&fm2, 81, 100);
    synthfm_note_off(&fm1, 45);
    for (k = 0; k < 24; ++k) {
        synthfm_render(&fm1, a, 256); synthfm_render(&fm2, b, 256);
        if (!finite_block(a, 256) || !finite_block(b, 256) || silent(b, 256)) return 7;
    }
    synthfm_all_off(&fm1);
    for (k = 0; k < 160; ++k) {
        synthfm_render(&fm1, a, 256); synthfm_render(&fm2, b, 256);
        if (!finite_block(a, 256) || !finite_block(b, 256) || silent(b, 256)) return 8;
    }
    if (!silent(a, 256)) return 8;

    puts("synth-independence: ok (separate presets, parameters, voices, note-off and all-off)");
    return 0;
}
