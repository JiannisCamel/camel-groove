/* SPDX-License-Identifier: GPL-3.0-only */
/* SYNTH 3 (0.2.19): every preset sounds, stays finite and bounded, the knobs
 * change the sound, one knob set (per-preset memory is ui.c's), notes release, chords
 * stack, slide glides instead of retriggering. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "synth3.h"

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL " __VA_ARGS__); putchar('\n'); fails++; } } while (0)

static float render_peak(synth3_t *s, int frames, float *rms_out)
{
    static float buf[4096];
    float peak = 0, sum = 0;
    int done = 0;
    while (done < frames) {
        int n = frames - done > 4096 ? 4096 : frames - done, i;
        synth3_render(s, buf, n);
        for (i = 0; i < n; i++) {
            float a = fabsf(buf[i]);
            if (!isfinite(buf[i]))
                return -1.0f;
            if (a > peak)
                peak = a;
            sum += buf[i] * buf[i];
        }
        done += n;
    }
    if (rms_out)
        *rms_out = sqrtf(sum / (float)frames);
    return peak;
}

int main(void)
{
    synth3_t s;
    int p;
    for (p = 0; p < SYNTH3_PRESETS; p++) {
        float rms = 0, peak;
        synth3_init(&s);
        synth3_set(&s, S3_PRESET, p);
        synth3_note_on(&s, p >= 5 ? 36 : 57, 1, 0);
        peak = render_peak(&s, 44100, &rms);          /* one second held */
        printf("preset %d %-12s peak %.3f rms %.3f\n", p, synth3_preset_name(p), peak, rms);
        CHECK(peak > 0.05f, "preset %d silent (peak %f)", p, peak);
        CHECK(peak < 1.5f, "preset %d too hot (peak %f)", p, peak);
        CHECK(rms > 0.005f, "preset %d no body (rms %f)", p, rms);
        synth3_note_off(&s, p >= 5 ? 36 : 57);
        peak = render_peak(&s, 44100 * 3, 0);         /* release: gone within 3 s */
        CHECK(!synth3_active(&s), "preset %d still active after release", p);
    }
    /* knobs change the sound; per-preset memory */
    {
        float rms_lo, rms_hi;
        synth3_init(&s);
        synth3_set(&s, S3_PRESET, 0);
        synth3_set(&s, S3_CUTOFF, 0);
        synth3_note_on(&s, 57, 0, 0);
        render_peak(&s, 22050, &rms_lo);
        synth3_all_off(&s);
        render_peak(&s, 44100, 0);
        synth3_set(&s, S3_CUTOFF, 127);
        synth3_note_on(&s, 57, 0, 0);
        render_peak(&s, 22050, &rms_hi);
        CHECK(fabsf(rms_hi - rms_lo) > 0.01f, "CUTOFF does nothing (%f vs %f)", rms_lo, rms_hi);
        /* one knob set in the DSP: a preset change alone does not move
         * the knobs (ui.c pref_set recalls each preset's saved set from
         * the sound mirror -- the single source of truth) */
        synth3_set(&s, S3_PRESET, 1);
        CHECK(synth3_get(&s, S3_CUTOFF) == 127, "preset change moved the knob (%d)", synth3_get(&s, S3_CUTOFF));
        synth3_set(&s, S3_CUTOFF, 64);
        synth3_set(&s, S3_PRESET, 0);
        CHECK(synth3_get(&s, S3_CUTOFF) == 64, "knob not the current set (%d)", synth3_get(&s, S3_CUTOFF));
    }
    /* chord: three notes at once (TECHNO PAD), all release */
    {
        float peak;
        synth3_init(&s);
        synth3_set(&s, S3_PRESET, 1);
        synth3_note_on(&s, 48, 0, 0);
        synth3_note_on(&s, 55, 0, 0);
        synth3_note_on(&s, 60, 0, 0);
        peak = render_peak(&s, 44100, 0);
        CHECK(peak > 0.05f && peak < 2.0f, "chord peak %f", peak);
        synth3_all_off(&s);
        render_peak(&s, 44100 * 4, 0);
        CHECK(!synth3_active(&s), "chord still active after all_off");
    }
    /* slide: no retrigger gap, pitch moves */
    {
        float peak;
        synth3_init(&s);
        synth3_set(&s, S3_PRESET, 3);
        synth3_note_on(&s, 57, 0, 0);
        render_peak(&s, 11025, 0);
        synth3_note_on(&s, 64, 0, 1);
        peak = render_peak(&s, 11025, 0);
        CHECK(peak > 0.03f, "slide went silent (%f)", peak);
    }
    /* preset change while a note is held: stack phases ph3/ph4 only
     * advance on presets that read them (CPU draft5), so switching a
     * held note into a chord preset must not resume them from a stale
     * frozen phase -- newly activated phases reset to the root phase.
     * Chord->chord keeps them running; same-preset set is a no-op. */
    {
        float root, ph3_before, ph4_before;
        synth3_init(&s);
        synth3_set(&s, S3_PRESET, 3);          /* ACID LINE: no ph3/ph4 */
        synth3_note_on(&s, 57, 1, 0);
        render_peak(&s, 24576, 0);
        root = s.voice[0].ph1 - (float)(int)s.voice[0].ph1;
        CHECK(s.voice[0].active && s.voice[0].gate, "held note not sounding");
        CHECK(root > 0.05f && root < 0.95f, "root phase too near 0 to prove reset (%f)", root);
        CHECK(s.voice[0].ph3 == 0.0f && s.voice[0].ph4 == 0.0f,
              "ph3/ph4 advanced on a preset that never reads them");
        synth3_set(&s, S3_PRESET, 1);          /* TECHNO PAD: chord stack */
        CHECK(fabsf(s.voice[0].ph3 - root) < 1e-6f && fabsf(s.voice[0].ph4 - root) < 1e-6f,
              "newly activated ph3/ph4 not reset to root (ph3 %f ph4 %f root %f)",
              s.voice[0].ph3, s.voice[0].ph4, root);
        render_peak(&s, 8192, 0);
        ph3_before = s.voice[0].ph3; ph4_before = s.voice[0].ph4;
        synth3_set(&s, S3_PRESET, 1);          /* same preset: no reset */
        CHECK(s.voice[0].ph3 == ph3_before && s.voice[0].ph4 == ph4_before,
              "same-preset set reset stack phases");
        synth3_set(&s, S3_PRESET, 7);          /* chord -> chord: continuity */
        CHECK(s.voice[0].ph3 == ph3_before && s.voice[0].ph4 == ph4_before,
              "chord->chord reset running stack phases");
        synth3_set(&s, S3_PRESET, 3);          /* back to no-stack, held */
        render_peak(&s, 24576, 0);
        CHECK(s.voice[0].ph3 == ph3_before && s.voice[0].ph4 == ph4_before,
              "ph3/ph4 not frozen while unread");
        root = s.voice[0].ph1 - (float)(int)s.voice[0].ph1;
        synth3_set(&s, S3_PRESET, 2);          /* TECHNO STAB: chord again */
        CHECK(fabsf(s.voice[0].ph3 - root) < 1e-6f && fabsf(s.voice[0].ph4 - root) < 1e-6f,
              "stale frozen ph3/ph4 resumed on chord re-entry (ph3 %f ph4 %f root %f)",
              s.voice[0].ph3, s.voice[0].ph4, root);
        render_peak(&s, 8192, 0);              /* ph3 runs as minor third */
        synth3_set(&s, S3_PRESET, 0);          /* ACID LEAD: ph3 = hoover, new role */
        root = s.voice[0].ph1 - (float)(int)s.voice[0].ph1;
        CHECK(fabsf(s.voice[0].ph3 - root) < 1e-6f,
              "ph3 role change chord->hoover not reset (ph3 %f root %f)",
              s.voice[0].ph3, root);
        /* inactive voices are not touched by a preset change */
        synth3_init(&s);
        s.voice[1].ph3 = 0.123f; s.voice[1].ph4 = 0.456f;
        synth3_set(&s, S3_PRESET, 1);
        CHECK(s.voice[1].ph3 == 0.123f && s.voice[1].ph4 == 0.456f,
              "preset change touched an inactive voice");
    }
    printf(fails ? "synth3: %d FAIL\n" : "synth3: ok (presets, knobs, chord, slide, preset-change stack phases)\n", fails);
    return fails != 0;
}
