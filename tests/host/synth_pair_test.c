/* SPDX-License-Identifier: GPL-3.0-only */
/* Both proposed CAMEL X0X synth parts running together. */
#include <math.h>
#include <stdio.h>
#include "firmware/src/dsp/synthva.h"
#include "firmware/src/dsp/synthfm.h"

static int finite_block(const float *p, int n)
{
    int i;
    for (i = 0; i < n; ++i) if (!isfinite(p[i])) return 0;
    return 1;
}
static float peak(const float *p, int n)
{
    int i; float m = 0.0f;
    for (i = 0; i < n; ++i) { float a = fabsf(p[i]); if (a > m) m = a; }
    return m;
}
int main(void)
{
    synthva_t va; synthfm_t fm;
    float a[256], b[256], mix[256];
    int block, i;
    synthva_init(&va); synthfm_init(&fm);
    synthva_load_preset(&va, 3); /* Warm Pad */
    synthfm_load_preset(&fm, 0); /* Glass Bell */
    synthva_note_on(&va, 48, 110); synthva_note_on(&va, 55, 96);
    synthfm_note_on(&fm, 72, 105); synthfm_note_on(&fm, 79, 90);
    for (block = 0; block < 160; ++block) {
        synthva_render(&va, a, 256);
        synthfm_render(&fm, b, 256);
        for (i = 0; i < 256; ++i) mix[i] = a[i] + b[i];
        if (!finite_block(a,256) || !finite_block(b,256) || !finite_block(mix,256)) return 1;
        if (peak(mix,256) > 1.0f) return 2;
        if (block == 24) { synthva_note_off(&va,48); synthfm_note_off(&fm,72); }
        if (block == 80) { synthva_all_off(&va); synthfm_all_off(&fm); }
    }
    if (peak(a,256) > 1.0f || peak(b,256) > 1.0f) return 3;
    puts("synth-pair: ok (simultaneous rendering, note-off, all-off, finite output, headroom)");
    return 0;
}
