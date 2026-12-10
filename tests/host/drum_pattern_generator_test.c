/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../../firmware/src/seq/pattern.h"

static int count_row(const dpart_t *p, int row)
{
    int i, n = 0;
    for (i = 0; i < p->len; ++i) n += sm_get(p->hit[row], i);
    return n;
}

int main(void)
{
    dpart_t d;
    uint32_t kick[NSW], snare[NSW];
    int i;
    memset(&d, 0, sizeof d);
    d.len = 16;
    d.rate = RATE_16;
    /* authored kick/snare anchors must survive generation and mutation */
    sm_set(d.hit[0], 0); sm_set(d.hit[0], 4); sm_set(d.hit[0], 8); sm_set(d.hit[0], 12);
    sm_set(d.hit[1], 4); sm_set(d.hit[1], 12);
    memcpy(kick, d.hit[0], sizeof kick);
    memcpy(snare, d.hit[1], sizeof snare);
    pattern_generate_drums(&d, 0x12345678u);
    assert(memcmp(kick, d.hit[0], sizeof kick) == 0);
    assert(memcmp(snare, d.hit[1], sizeof snare) == 0);
    assert(count_row(&d, 7) > 0);                 /* closed hats */
    assert(sm_any(d.accent));
    pattern_mutate_drums(&d, 0x87654321u, 18);
    assert(memcmp(kick, d.hit[0], sizeof kick) == 0);
    assert(memcmp(snare, d.hit[1], sizeof snare) == 0);
    for (i = 2; i < NDRUM; ++i)
        assert((d.hit[i][1] & 0xFFFF0000u) == 0); /* 16-step pattern has no ghost steps */

    /* an empty pattern receives a conventional four-on-the-floor backbone */
    memset(&d, 0, sizeof d); d.len = 16;
    pattern_generate_drums(&d, 0xCAFEBABEu);
    assert(count_row(&d, 0) == 4);
    assert(sm_get(d.hit[0], 0) && sm_get(d.hit[0], 4) && sm_get(d.hit[0], 8) && sm_get(d.hit[0], 12));
    assert(count_row(&d, 1) == 2);
    assert(sm_get(d.hit[1], 4) && sm_get(d.hit[1], 12));
    puts("808 groove generator: ok");
    return 0;
}
