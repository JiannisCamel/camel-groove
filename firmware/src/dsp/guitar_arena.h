/* SPDX-License-Identifier: GPL-3.0-only */
/* Full-rate guitar arena overlay (prototype 2026-12-18).
 *
 * The common full-rate Q15/float32 guitar renderer state lives in one
 * pool arena. Three buffers that are only used while the guitar cannot
 * be sounding share the same arena instead of holding their own pool:
 *   project.c io_buf   [0, 3840)      save/load, stopped only
 *   lz.c      lz_head  [3840, 7936)   project pack/unpack, same moments
 *   ui.c      perf_bench/perf_snd [0, 3192)  PERF TEST patterns/sound
 * No function is removed: every borrower calls guitar_arena_borrow()
 * first, which silences the guitar and waits for the audio render to
 * acknowledge before the arena is reused. The next guitar event resets
 * the renderer state. Render never touches the arena while borrowed. */
#pragma once
#include <stdint.h>
#define GUITAR_ARENA_SIZE 11152u
uint8_t *guitar_arena(void);
void guitar_arena_borrow(void);
