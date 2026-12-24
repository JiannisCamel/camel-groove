/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X sequencer; see sequencer.h for the model. */
#include "sequencer.h"
#include "tb3po.h"
#include "dsp/drum808.h"          /* the drum rows' names (D8_BD, D8_SD, ...) for the FILL */

#define NEVER 0xFFFFFFFFu

static const uint8_t TICKS_PER_STEP[NRATES] = {6, 4, 3, 8};     /* 24 ppqn: 1/16, 1/16T, 1/32, 1/8T */
static const uint8_t GM_DRUM[NKIT][NDRUM] = {
    {36, 38, 41, 45, 50, 37, 39, 56, 49, 46, 42},   /* 808: BD SD LT MT HT RS CP CB CY OH CH */
};

void seq_init(seq_t *s, pattern_t *patterns)
{
    uint32_t i;
    uint8_t *p = (uint8_t *)s;
    for (i = 0; i < sizeof *s; i++)
        p[i] = 0;
    s->pat = patterns;
    for (i = 0; i < NTRACKS; i++)
        s->pcue[i] = 0xFF;
    s->bpm = 125.0f;
    s->ext_bpm = 125.0f;
    s->accent_q7 = 88;                /* the drum accent sits ~3 dB under an accent */
    s->send_clock = 1;
    {
        static const uint8_t CH[NTRACKS] = {10, 1, 2, 3, 4};   /* 808 10, 303 A 1, Synths 2 / 3, break 4 */
        for (i = 0; i < NTRACKS; i++)
            s->ch[i] = CH[i];
    }
    for (i = 0; i < NTRACKS; i++) {
        s->t[i].to_next = NEVER;
        s->t[i].pp_dir = 1;
        s->t[i].rng = 0x1234567u * (i + 1);
    }
    s->clk_to_next = NEVER;
}

float seq_tempo(const seq_t *s) { return s->ext ? s->ext_bpm : s->bpm; }
/* An external clock's tempo, tick by tick, wanders with the clock's jitter (USB MIDI's especially), and a delay whose
 * time followed it bent its echoes' pitch (fm1-x0x#51). The effects take it measured over whole beats (24 clocks: the
 * jitter of the two ends only), moved only when a beat is more than 0.4 % off: a steady clock leaves it alone, a
 * tempo change reaches it within a beat */
float seq_tempo_steady(const seq_t *s) { return s->ext && s->ext_bpm_steady > 0.0f ? s->ext_bpm_steady : seq_tempo(s); }

uint32_t seq_step_q8(const seq_t *s, int rate)
{
    float bpm = seq_tempo(s), q;
    if (bpm < 20.0f)
        bpm = 20.0f;
    if (bpm > 300.0f)
        bpm = 300.0f;
    q = (float)FS * 60.0f / bpm;                    /* samples per quarter */
    return (uint32_t)(q * 256.0f * (float)TICKS_PER_STEP[rate & 3] / 24.0f);
}

static const dpart_t *dpart(const seq_t *s, int k) { return &s->pat[s->ppat[k]].drum[k]; }
static int is_drum(int t) { return t < NKIT; }
static int is_bass(int t) { return t >= TRK_BASS0 && t < TRK_BASS0 + NSEQ_BASS; }
static bpart_t *bpart(const seq_t *s, int b) { return &s->pat[s->ppat[TRK_BASS0 + b]].bass[b]; }

int seq_part_len(const seq_t *s, int t)
{
    int n = is_drum(t) ? dpart(s, t)->len : bpart(s, t - TRK_BASS0)->len;
    return n < 1 ? 1 : n > NSTEPS ? NSTEPS : n;
}

static int part_rate(const seq_t *s, int t)
{
    return (is_drum(t) ? dpart(s, t)->rate : bpart(s, t - TRK_BASS0)->rate) & 3;
}

/* swing offset of a step, Q8: odd 16ths / 32nds come late; triplets are never swung */
static uint32_t swing_q8(const seq_t *s, int rate, uint32_t step_q8)
{
    uint32_t sw = s->pat[s->ppat[TRK_CLOCK]].swing; /* groove belongs to the bar clock source */
    if (rate == RATE_16T || rate == RATE_8T || !sw)
        return 0;
    if (sw > 100u)
        sw = 100u;
    return step_q8 / 200u * sw;                     /* 100 -> half a step late = 75 % (32-bit: no __udivdi3) */
}

uint32_t seq_swing_q8(const seq_t *s)
{
    /* TWO TURNTABLES: one-shots are techno loops on the straight
     * techno grid; the pattern swing belongs to the Greek channel */
    if (pattern_is_reb_two_deck(&s->pat[s->ppat[TRK_CLOCK]]))
        return 0;
    return swing_q8(s, RATE_16, seq_step_q8(s, RATE_16));
}

static uint32_t rng_next(uint32_t *r)
{
    uint32_t x = *r ? *r : 1;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *r = x;
}

/* the step after p in this part's direction (also used to look ahead for TIEs) */
static int next_pos(seq_t *s, int t, int p, int commit)
{
    seq_track_t *tr = &s->t[t];
    int len = seq_part_len(s, t), dir = is_bass(t) ? bpart(s, t - TRK_BASS0)->dir : DIR_FWD, n;
    if (p >= len)
        p = len - 1;                        /* the length shrank under the playhead */
    if (p < 0)
        p = 0;
    switch (dir & 3) {
    case DIR_REV:
        return (p - 1 + len) % len;
    case DIR_PINGPONG:
        if (len == 1)
            return 0;
        if (!tr->pp_dir)
            tr->pp_dir = 1;
        n = p + tr->pp_dir;
        if (n >= len || n < 0) {
            n = p - tr->pp_dir;
            if (commit)
                tr->pp_dir = (int8_t)-tr->pp_dir;
        }
        return n;
    case DIR_RANDOM:
        if (!commit)
            return (p + 1) % len;                    /* a TIE look-ahead cannot know: assume forward */
        return (int)(rng_next(&tr->rng) % (uint32_t)len);
    default:
        return (p + 1) % len;
    }
}

/* Return how long after its grid slot the step after p plays, Q8: the swing's delay (swing_q8) if it
 * is an odd step, else 0.
 *
 * Odd counts in the order track t plays its steps (sequencer.h's Swing paragraph explains why). */
static uint32_t next_swing_delay(seq_t *s, int t, int p, int rate, uint32_t L)
{
    int odd;
    switch (is_bass(t) ? bpart(s, t - TRK_BASS0)->dir & 3 : DIR_FWD) {
    case DIR_REV:                                    /* by position, from where it starts: its last step */
        odd = (seq_part_len(s, t) - 1 - next_pos(s, t, p, 0)) & 1;
        break;
    case DIR_RANDOM:                                 /* by the steps played since the start */
        odd = !s->t[t].odd;
        break;
    default:                                         /* forward and ping-pong: by position */
        odd = next_pos(s, t, p, 0) & 1;
        break;
    }
    /* TWO TURNTABLES: swing is the Greek channel's timing only;
     * every techno-deck track plays the straight grid */
    if (t != TRK_BASS0 + 2 &&
        pattern_is_reb_two_deck(&s->pat[s->ppat[TRK_CLOCK]]))
        return 0;
    return odd ? swing_q8(s, rate, L) : 0;
}

static void midi(const seq_sink_t *o, uint8_t st, uint8_t d1, uint8_t d2)
{
    if (o->midi)
        o->midi(o->ctx, st, d1, d2);
}

static void bass_release(seq_t *s, int b, const seq_sink_t *o)
{
    seq_track_t *tr = &s->t[TRK_BASS0 + b];
    if (tr->sounding) {
        if (b < NBASS) o->bass_off(o->ctx, b);
        else if (b == 2) { if (o->synth2_off) o->synth2_off(o->ctx); }
        else if (o->synth3_off) o->synth3_off(o->ctx);
        tr->sounding = 0;
    }
    if (s->bass_notes_out[b]) {           /* a note went out: its off goes out on the channel it
                                           * went out on, even if NOTES OUT or the channel was
                                           * switched off/changed while it sounded (0x80 | 0xFF
                                           * would be a reset, and a stranded note never ends) */
        midi(o, (uint8_t)(0x80 | (s->bass_ch_out[b] & 15u)),
             (uint8_t)(s->bass_notes_out[b] - 1u), 0);
        s->bass_notes_out[b] = 0;
    }
    tr->to_off = 0;
}

/* the mutes in effect for the firing: the song's / HOME's and the drum tracks' */
static uint32_t mute_all(const seq_t *s)
{
    return s->mute | s->vmute;
}

static void fire_drum(seq_t *s, int k, int p, const seq_sink_t *o)
{
    const dpart_t *d = dpart(s, k);
    uint32_t bit = 1u << (p & 31);
    int w = p >> 5;
    float vel = (d->accent[w] & bit) ? 1.0f : (float)s->accent_q7 / 127.0f;
    uint32_t m = mute_all(s);
    int v;
    for (v = 0; v < NDRUM; v++) {
        if (!(d->hit[v][w] & bit) || (m & (1u << (k * NDRUM + v))))
            continue;
        if (!o->drum(o->ctx, k, v, vel))
            continue;                                /* its chance said no: no MIDI either */
        if (s->send_notes && s->ch[k] != SEQ_CH_OFF) {
            uint8_t mv = (uint8_t)(vel * 127.0f);
            midi(o, (uint8_t)(0x90 | s->ch[k]), GM_DRUM[k][v], mv);
            midi(o, (uint8_t)(0x80 | s->ch[k]), GM_DRUM[k][v], 0);
        }
    }
}

static void fire_bass(seq_t *s, int b, int p, uint32_t step_q8, uint32_t carry, const seq_sink_t *o)
{
    seq_track_t *tr = &s->t[TRK_BASS0 + b];
    bpart_t *bp = bpart(s, b);
    const bstep_t *st = &bp->step[p];
    int gate = bstep_gate(st), note, hold, nx;
    uint8_t prev_slide = tr->held_note & 0x80u;     /* bit 7: the step that sounded slides on */
    if (mute_all(s) & (1u << (MUTE_BASS0 + b)))
        gate = G_REST;
    if (gate == G_REST) {
        bass_release(s, b, o);
        tr->held_note = 0;
        return;
    }
    note = st->note + (int)bp->transpose - 24;
    note = note < 0 ? 0 : note > 127 ? 127 : note;
    if (gate == G_NOTE || !tr->sounding) {
        int slide = tr->sounding && prev_slide, played = 1;
        if (b < NBASS) played = o->bass_on(o->ctx, b, note, (st->flags & BS_ACCENT) != 0, slide);
        else if (b == 2) { if (o->synth2_on) played = o->synth2_on(o->ctx, note, (st->flags & BS_ACCENT) != 0, slide); }
        else if (o->synth3_on) played = o->synth3_on(o->ctx, note, (st->flags & BS_ACCENT) != 0, slide);
        if (!played) {                     /* its chance said no: a rest, */
            bass_release(s, b, o);         /* and no MIDI note goes out */
            tr->held_note = 0;
            return;
        }
        if (s->send_notes && s->ch[TRK_BASS0 + b] != SEQ_CH_OFF) {
            uint8_t old = s->bass_notes_out[b];   /* + 1; 0 = none (note 0 sounds too) */
            int old_note = old ? (int)old - 1 : -1;
            if (old_note == note && s->bass_ch_out[b] == s->ch[TRK_BASS0 + b])
                midi(o, (uint8_t)(0x80 | s->bass_ch_out[b]), (uint8_t)note, 0);
            /* a retrigger of the same note: off first, or a counting receiver
             * holds two ons against the one off at the end and sticks */
            midi(o, (uint8_t)(0x90 | s->ch[TRK_BASS0 + b]), (uint8_t)note, (st->flags & BS_ACCENT) ? 127 : 90);
            if (old && (old_note != note || s->bass_ch_out[b] != s->ch[TRK_BASS0 + b]))
                midi(o, (uint8_t)(0x80 | (s->bass_ch_out[b] & 15u)), (uint8_t)old_note, 0);
            /* legato: the new note first; the old off on ITS channel */
            s->bass_notes_out[b] = (uint8_t)(note + 1);
            s->bass_ch_out[b] = s->ch[TRK_BASS0 + b];
        } else if (s->bass_notes_out[b]) {   /* notes out / channel switched off mid-note */
            midi(o, (uint8_t)(0x80 | (s->bass_ch_out[b] & 15u)),
                 (uint8_t)(s->bass_notes_out[b] - 1u), 0);
            s->bass_notes_out[b] = 0;
        }
        tr->sounding = 1;
    }
    nx = next_pos(s, TRK_BASS0 + b, p, 0);
    hold = (st->flags & BS_SLIDE) || bstep_gate(&bp->step[nx]) == G_TIE;
    tr->held_note = (uint8_t)((note & 0x7F) | ((st->flags & BS_SLIDE) ? 0x80 : 0));
    tr->to_off = hold ? 0 : carry + step_q8 / 2u;   /* half-step gate, as 0.2.26 (0.2.34 restore) */
}

int seq_part_muted(const seq_t *s, int p)
{
    uint32_t m = seq_part_mask(p);
    return (s->mute & m) == m;
}

/* Each pattern remembers its own closed channels (0.2.55, Jiannis: build
 * the song pattern by pattern -- P1 drums+bass open, the P2 copy with
 * them closed, back to P1 open again). A part takes its mute from the
 * pattern it plays, so parts on different patterns keep their own.
 * The song's bars override this while the song plays (song_read). */
void seq_apply_pat_mutes(seq_t *s)
{
    uint32_t mute = 0;
    int p;
    if (!s->pat_mute)
        return;
    for (p = 0; p < NTRACKS; p++)
        if (s->pat_mute[s->ppat[p]] >> p & 1u)
            mute |= seq_part_mask(p);
    s->mute = mute;
    s->vmute = s->pat_mute[s->ppat[TRK_CLOCK]] >> NTRACKS & ((1u << NDRUM) - 1u);
}

/* the song's bar k into the parts and their mutes (into next[]: the caller switches) */
static void song_read(seq_t *s, int k, uint8_t *next)
{
    const song_bar_t *b = &s->song->bar[k];
    uint32_t mute = 0;                                  /* the bar decides every part's mute (built up, */
    int p;                                              /* not masked: ~mask reads as a ROM address) */
    for (p = 0; p < NTRACKS; p++) {
        next[p] = b->pat[p] < NPAT ? b->pat[p] : 0;
        if (b->mute >> p & 1u)
            mute |= seq_part_mask(p);
    }
    s->mute = mute;
    /* the bars carry no drum-track mutes: the 808 pattern that plays
     * brings its own closed tracks (0.2.56, ChatGPT audit 0.2.55) */
    if (s->pat_mute)
        s->vmute = s->pat_mute[next[TRK_CLOCK]] >> NTRACKS & ((1u << NDRUM) - 1u);
}

/* the live state (next[], the mutes) into the song's bar k, growing it */
static void song_write(seq_t *s, int k, const uint8_t *next)
{
    song_bar_t *b = &s->song->bar[k];
    int p;
    b->mute = 0;
    for (p = 0; p < NTRACKS; p++) {
        b->pat[p] = next[p];
        if (seq_part_muted(s, p))
            b->mute |= (uint8_t)(1u << p);
    }
    if (s->song->len < k + 1)
        s->song->len = (uint16_t)(k + 1);
    s->runtime_gen++;                     /* the ISR wrote the project (undo: not a gesture) */
}

static int song_plays(const seq_t *s) { return s->song_on && s->song && (s->song_rec || s->song->len); }

/* the bar's end (the clock track wrapping), or the start: cues, the chain or the song decide each
 * part's next pattern. Returns the parts whose pattern changed (bit t). */
static void jam_bar(seq_t *s);
static uint32_t bar_end(seq_t *s, int start)
{
    uint8_t next[NTRACKS];
    uint32_t changed = 0;
    int t, cued = 0;
    for (t = 0; t < NTRACKS; t++)
        next[t] = s->ppat[t];
    if (song_plays(s) && !s->song_rec) {               /* the song: its next bar (looping), or this one again */
        int k = start ? s->song_start : s->song_pos + 1;
        if (!start && s->song_rep > 1 && s->song_pos < s->song->len) {
            k = s->song_pos;
            s->song_rep--;
        } else {
            if (k >= s->song->len)
                k = 0;
            s->song_rep = (uint8_t)SONG_REP(&s->song->bar[k]);
        }
        s->song_pos = (uint16_t)k;
        song_read(s, k, next);
        for (t = 0; t < NTRACKS; t++)
            s->pcue[t] = 0xFF;
    } else {
        for (t = 0; t < NTRACKS; t++)
            if (s->pcue[t] < NPAT) {
                next[t] = s->pcue[t];
                s->pcue[t] = 0xFF;
                cued = 1;
            }
        if (!cued && !start && s->chain_a != s->chain_b) {
            int a = s->chain_a < s->chain_b ? s->chain_a : s->chain_b;
            int b = s->chain_a < s->chain_b ? s->chain_b : s->chain_a, c = s->ppat[TRK_CLOCK];
            c = (c < a || c >= b) ? a : c + 1;
            for (t = 0; t < NTRACKS; t++)
                next[t] = (uint8_t)c;
        }
        if (song_plays(s)) {                           /* recording: what plays is the song */
            int k = start ? s->song_start : s->song_pos + 1;
            if (k >= NSONG) {
                s->song_rec = 0;                       /* full */
            } else {
                if (start && k < s->song->len)         /* overdub from where the song is */
                    song_read(s, k, next);
                s->song_pos = (uint16_t)k;
                song_write(s, k, next);
            }
        }
    }
    for (t = 0; t < NTRACKS; t++)
        if (next[t] != s->ppat[t]) {
            s->ppat[t] = next[t];
            changed |= 1u << t;
        }
    if ((changed || start) && !(song_plays(s) && !s->song_rec))  /* song bar mutes win while it plays */
        seq_apply_pat_mutes(s);             /* else the new pattern's own mixer (cue/chain/start) */
    if (!start && !song_plays(s))
        jam_bar(s);
    return changed;
}

/* Sections/AUTO at the bar line (0.2.17): a queued section lands here, before
 * step 1 fires; AUTO counts bars and moves on by its table, with a fill on
 * the last bar before a change. The arrangement pattern is the clock part's
 * (generation aligns every part to it). Bounded work: one section copy. */
static void jam_bar(seq_t *s)
{
    pattern_t *p = &s->pat[s->ppat[TRK_CLOCK]];
    int cur = s->jam & 3, bars = p->rsv[1] >> 3;   /* rsv[1]: stage (0-2) | bars (3-7) */
    if (!(p->komp & KOMP_ARRANGE)) {
        s->jam = (uint8_t)(s->jam & ~0x50u);   /* nothing stored: drop the queue */
        return;
    }
    if (s->jam & 0x70u)                   /* a section/fill/AUTO-stage write follows: the
                                           * runtime is not a user gesture (undo resyncs) */
        s->runtime_gen++;
    if (s->jam & 0x10u) {                      /* a hand-called section (or fill) */
        int pend = (s->jam >> 2) & 3, fill = pend == cur;
        /* a new section starts its long loop at phase 0; a fill keeps
         * the phase playing. CONTINUOUS floor exception: a darbuka
         * zeibekiko track's kick runs every 4 steps over the
         * 18-step bar, so resetting to phase 0 after an odd number
         * of bars would jump the pulse (16 -> 0 in 2 steps); a
         * hand-called section there starts at the NEXT phase, so
         * the kick spacing stays 4 steps across the change. */
        pattern_apply_section_phase(p, pend, fill,
            (pattern_is_reb_darbuka(p) || pattern_is_reb_two_deck(p)) &&
                !pattern_is_hasapiko(p)
                ? (pattern_loop_phase(p) + 1) % pattern_loop_bars(p)
                : fill ? pattern_loop_phase(p) : 0);
        p->rsv[1] &= 7u;                       /* bars restart; stage rejoins in AUTO */
        /* A fill rewrites the pattern, so without this it would repeat
         * every bar: bit 6 remembers a fill is playing and the plain
         * section is restored at the next bar line (below). Calling the
         * same section again queues another fill bar, as before. */
        s->jam = (uint8_t)((s->jam & 0x20u) | pend | (fill ? 0x40u : 0u));
        return;
    }
    if (!(s->jam & 0x20u)) {
        /* jam by hand: the section holds, but its long loop advances
         * a phase a bar (0.2.38) -- the exact material only turns
         * around after the drawn 1/2/4 bars. A fill bar ends plain
         * at the next phase. */
        int bars_loop = pattern_loop_bars(p);
        if (bars_loop > 1 || (s->jam & 0x40u)) {
            int phase = (pattern_loop_phase(p) + 1) % bars_loop;
            s->runtime_gen++;
            pattern_apply_section_phase(p, cur, 0, phase);
            s->jam = (uint8_t)cur;
        }
        return;
    }
    if (bars < 31)
        bars++;
    {
        /* AUTO form: {section, bars} in order, looping; the stage lives in
         * the pattern's rsv[1] (the theme/drop returns later in the form, so
         * the section alone cannot say where in the story we are). Rebetiko
         * tells intro-theme-answer-theme-answer-ending; techno builds, drops,
         * breaks, drops again and rebuilds. */
        /* 0.2.23: four form variants per kind, drawn at generation
         * (komp bits 3-4); variant 0 is the original form, so projects
         * saved before play exactly as before. */
        /* 0.2.36: the order is fixed in both modes -- INTRO -> BUILD/
         * THEME -> DROP/ANSWER -> BREAK/ENDING -> BUILD -> DROP, then
         * loop. Variants only change bar counts; no variant jumps from
         * the intro straight to the drop any more (two did). */
        /* 0.2.37: the intro is 4 bars in every variant, both modes --
         * a generated track starts on the intro and stays there until
         * the build; variants vary the later sections only. */
        static const uint8_t form_reb[4][6][2] = {
            {{0,4},{1,2},{2,4},{3,2},{1,2},{2,4}},
            {{0,4},{1,4},{2,4},{3,2},{1,2},{2,2}},
            {{0,4},{1,2},{2,2},{3,2},{1,4},{2,4}},
            {{0,4},{1,2},{2,2},{3,4},{1,2},{2,4}}};
        static const uint8_t form_tec[4][6][2] = {
            {{0,4},{1,2},{2,4},{3,2},{1,2},{2,4}},
            {{0,4},{1,4},{2,4},{3,2},{1,2},{2,2}},
            {{0,4},{1,2},{2,2},{3,2},{1,4},{2,4}},
            {{0,4},{1,2},{2,2},{3,4},{1,2},{2,4}}};
        const uint8_t (*form)[2] = (p->komp & KOMP_TECHNO)
            ? form_tec[(p->komp & KOMP_FORM_MASK) >> KOMP_FORM_SHIFT]
            : form_reb[(p->komp & KOMP_FORM_MASK) >> KOMP_FORM_SHIFT];
        int stage = (p->rsv[1] & 7u) < 6 ? (p->rsv[1] & 7u) : 0, dur, next;
        if (form[stage][0] != cur) {           /* called by hand mid-form: rejoin */
            int i;
            for (i = 0; i < 6; i++)
                if (form[i][0] == cur) { stage = i; break; }
        }
        dur = form[stage][1];
        if (pattern_loop_bars(p) == 8) dur *= 2;
        next = form[(stage + 1) % 6][0];
        if (bars >= dur) {
            p->rsv[1] = (uint8_t)((stage + 1) % 6);   /* next stage, bars 0 */
            pattern_apply_section_phase(p, next, 0, 0);
            s->jam = (uint8_t)(0x20u | next);
        } else {
            int fill = bars == dur - 1 && cur != SEC_INTRO;
            /* long-loop phase within the section (0.2.38) */
            pattern_apply_section_phase(p, cur, fill,
                                        bars % pattern_loop_bars(p));
            p->rsv[1] = (uint8_t)(stage | (bars << 3));
            s->jam = (uint8_t)(0x20u | cur | (fill ? 0x40u : 0u));
        }
    }
}

static void auto_mutate(seq_t *s, int b)
{
    bpart_t *bp = bpart(s, b);
    seq_track_t *tr = &s->t[TRK_BASS0 + b];
    tr->bars++;
    if (bp->gen.mutate_bars && tr->bars % bp->gen.mutate_bars == 0) {
        tb3po_mutate(bp, &s->mut_rng[b]);
        /* the window changed under the section: leaving it must
         * capture, as it did before the dirty-flag skip */
        pattern_window_mark_dirty(&s->pat[s->ppat[TRK_BASS0 + b]]);
        s->runtime_gen++;                 /* the ISR rewrote the line (undo: not a gesture) */
    }
}

/* fire track t's next step now; returns the parts whose pattern changed (the clock track wrapping) */
static uint32_t fire_step(seq_t *s, int t, const seq_sink_t *o)
{
    seq_track_t *tr = &s->t[t];
    int rate = part_rate(s, t), p, wrapped;
    uint32_t changed = 0;
    uint32_t L = seq_step_q8(s, rate);
    uint32_t carry = tr->to_next < 256u ? tr->to_next : 0;   /* the step was due this far into the sample: keep it */
    int bass = is_bass(t);
    if (!tr->started) {
        p = (bass && bpart(s, t - TRK_BASS0)->dir == DIR_REV) ? seq_part_len(s, t) - 1 : 0;
        tr->started = 1;
        tr->odd = 0;
        wrapped = 0;
    } else {
        tr->odd ^= 1u;
        p = next_pos(s, t, tr->pos, 1);
        wrapped = !bass ? p == 0 : p == 0 || (bpart(s, t - TRK_BASS0)->dir == DIR_REV && p == seq_part_len(s, t) - 1);
    }
    if (wrapped && t == TRK_CLOCK && (changed = bar_end(s, 0)) != 0) {
        rate = part_rate(s, t);                       /* the clock track's new pattern */
        L = seq_step_q8(s, rate);
        p = 0;
    }
    if (wrapped && bass)
        auto_mutate(s, t - TRK_BASS0);
    if (wrapped && is_drum(t))   /* (the melodic lanes count theirs in auto_mutate) */
        tr->bars++;
    if (changed & 1u)                                /* the clock track's new pattern: its passes from 1 again, as */
        tr->bars = 0;                                /* restart() does for the others (probability cycles) */
    tr->pos = (uint8_t)p;
    if (o->step)                                     /* first: the step's motion and p-locks, which the hit */
        o->step(o->ctx, t, p);                       /* below must hear (a drum takes its tune as it fires) */
    {
        if (is_drum(t))
            fire_drum(s, t, p, o);
        else
            fire_bass(s, t - TRK_BASS0, p, L, carry, o);
    }
    if (s->ext) {
        tr->to_next = NEVER;                         /* the clock arms the next one */
    } else {
        /* Schedule the next step from this step's grid slot, not from when this step played, so that
         * this step's lateness can't carry over (sequencer.h's Swing paragraph explains why). This step
         * played swing_delay after its slot, so the next slot is L - swing_delay from now, and the next
         * step plays its own swing_delay after that slot. If the tempo more than doubled within the
         * step, that slot is already past: play now, and the grid shifts once by the shortfall. */
        uint32_t slot = L > tr->swing_delay ? L - tr->swing_delay : 0;
        tr->swing_delay = next_swing_delay(s, t, p, rate, L);
        tr->to_next = carry + slot + tr->swing_delay;
        tr->step_len = tr->to_next;                  /* (tap tempo's sync: how far into the step it is) */
    }
    return changed;
}

static void restart(seq_t *s, uint32_t parts)  /* parts whose pattern switched: from step 1 (not the clock track's) */
{
    int t;
    for (t = 1; t < NTRACKS; t++) {
        if (!(parts >> t & 1u))
            continue;
        s->t[t].started = 0;
        s->t[t].to_next = 0;                         /* at once, on the clock too: this tick is their step 1 (a */
        s->t[t].swing_delay = 0;                     /* NEVER here cancelled the step the tick had armed, and they */
        s->t[t].ext_ticks = 0;                       /* played a tick after the clock track from then on: fm1-x0x#26) */
        s->t[t].bars = 0;
        s->t[t].pp_dir = 1;
    }
}

static void do_start(seq_t *s, int from_top, const seq_sink_t *o)
{
    int t;
    if (from_top)
        bar_end(s, 1);                                /* cues, or the song's start bar */
    for (t = 0; t < NTRACKS; t++) {
        seq_track_t *tr = &s->t[t];
        int rate = part_rate(s, t);
        if (from_top) {
            tr->started = 0;
            tr->bars = 0;
            tr->pp_dir = 1;
        }
        tr->to_off = 0;
        /* Continue on the internal clock as an external clock's first tick would (ext_ticks): treat now
         * as the coming step's grid slot, so that an odd step still plays late by the swing. */
        tr->swing_delay = !s->ext && tr->started ? next_swing_delay(s, t, tr->pos, rate, seq_step_q8(s, rate)) : 0;
        tr->to_next = s->ext ? NEVER : tr->swing_delay;
        tr->ext_ticks = (uint8_t)(TICKS_PER_STEP[rate] - 1);   /* the first clock is the downbeat */
    }
    s->clk_to_next = 0;
    s->playing = 1;
    s->jam = (uint8_t)(s->jam & 0x7Fu); /* sections/AUTO survive a start; the bar count restarts */
    if (from_top && (s->jam & 0x20u) && !song_plays(s)) {
        /* 0.2.37: a fresh PLAY with AUTO on gets the whole story from
         * the top -- intro (4 bars), build, drop, break -- not the
         * section/stage the last stop left behind. */
        pattern_t *p = &s->pat[s->ppat[TRK_CLOCK]];
        if (p->komp & KOMP_ARRANGE) {
            pattern_apply_section_phase(p, SEC_INTRO, 0, 0);
            p->rsv[1] = 0;                     /* stage 0, bars 0 */
            s->jam = (uint8_t)(0x20u | SEC_INTRO);
        }
    }
    if (!s->ext && s->send_clock)
        midi(o, from_top ? 0xFA : 0xFB, 0, 0);
}

/* the step before p in this part's direction (a ping-pong turns back at the ends; random stays) */
static int prev_pos(seq_t *s, int t, int p)
{
    seq_track_t *tr = &s->t[t];
    int len = seq_part_len(s, t), dir = is_bass(t) ? bpart(s, t - TRK_BASS0)->dir : DIR_FWD, n;
    if (p >= len)
        p = len - 1;                        /* the length shrank under the playhead */
    if (p < 0)
        p = 0;
    switch (dir & 3) {
    case DIR_REV:
        return (p + 1) % len;
    case DIR_PINGPONG:
        if (len == 1)
            return 0;
        if (!tr->pp_dir)
            tr->pp_dir = 1;
        n = p - tr->pp_dir;
        if (n >= len || n < 0) {
            tr->pp_dir = (int8_t)-tr->pp_dir;
            n = p - tr->pp_dir;
        }
        return n;
    case DIR_RANDOM:
        return p;
    default:
        return (p - 1 + len) % len;
    }
}

/* a tap: the nearest quarter of the clock track, now. Tapped in a quarter's first half (late), every part
 * goes back as much time as the clock track is into it (in its own steps); in its second half (early), on
 * to the next one, the steps between left out. The step there fires at once. Back at its first step
 * a part starts again (not a wrap: no bar end, no cue, no pass counted twice); on, the clock track wraps
 * as it would have, cues and the song with it. The 303s let go first: the quarter's note plays fresh.
 * The tap is the step's grid slot (swing_delay 0, see Swing), so the parts keep their grid from it. */
static void do_sync(seq_t *s, const seq_sink_t *o)
{
    seq_track_t *d = &s->t[TRK_CLOCK];
    int t, q = 24 / TICKS_PER_STEP[part_rate(s, TRK_CLOCK)], ql, on, dp;
    float in, e;
    if (!d->started || !d->step_len)
        return;
    dp = d->pos < seq_part_len(s, TRK_CLOCK) ? d->pos : seq_part_len(s, TRK_CLOCK) - 1;
    ql = seq_part_len(s, TRK_CLOCK) - (dp - dp % q);   /* the quarter's steps: fewer in a short bar's last */
    ql = ql < q ? ql : q;
    in = (float)(d->step_len - (d->to_next < d->step_len ? d->to_next : d->step_len)) / (float)d->step_len;
    e = (float)(dp % q) + (in < 0.999f ? in : 0.999f);   /* clock steps into the quarter */
    on = e * 2.0f >= (float)ql;
    for (t = 0; t < NTRACKS; t++) {
        seq_track_t *tr = &s->t[t];
        int len = seq_part_len(s, t), p = tr->pos < len ? tr->pos : len - 1;
        int qt = 24 / TICKS_PER_STEP[part_rate(s, t)], j = (int)(e * (float)qt / (float)q);
        int first = is_bass(t) && (bpart(s, t - TRK_BASS0)->dir & 3) == DIR_REV ? len - 1 : 0;
        if (!tr->started)                            /* (it starts by itself) */
            continue;
        if (is_bass(t))
            bass_release(s, t - TRK_BASS0, o);
        if (on) {                                    /* on to the next quarter: the steps before it unplayed */
            for (j = (int)((float)(ql * qt) / (float)q + 0.5f) - j; --j > 0;) {
                if (t == TRK_CLOCK && next_pos(s, t, p, 0) == 0)
                    break;                           /* a clock pattern shorter than its last quarter: its bar ends now */
                p = next_pos(s, t, p, 1);
            }
            tr->pos = (uint8_t)p;
            tr->to_next = 0;
            tr->swing_delay = 0;
            continue;
        }
        while (j-- > 0)
            p = prev_pos(s, t, p);
        if (p == first) {
            tr->started = 0;
            tr->pp_dir = 1;
        } else
            tr->pos = (uint8_t)prev_pos(s, t, p);
        tr->to_next = 0;
        tr->swing_delay = 0;
    }
}

static void do_stop(seq_t *s, const seq_sink_t *o)
{
    int b, t;
    s->playing = 0;
    for (b = 0; b < NSEQ_BASS; b++)
        bass_release(s, b, o);
    for (t = 0; t < NTRACKS; t++)
        s->t[t].to_next = NEVER;
    if (!s->ext && s->send_clock)
        midi(o, 0xFC, 0, 0);
}

/* external clock ticks: arm the steps they complete */
static void ext_ticks(seq_t *s)
{
    int t;
    uint32_t n = s->ext_pending;
    s->ext_pending = 0;
    for (; n; n--) {
        if (s->ext_since > 0 && s->ext_since < FS) {  /* tempo: smoothed tick period */
            uint32_t q = s->ext_since << 8;
            s->ext_period = s->ext_period ? s->ext_period - (s->ext_period >> 3) + (q >> 3) : q;
            if (s->ext_period)                /* a zero period would divide by zero below */
                s->ext_bpm = (float)FS * 60.0f * 256.0f / (24.0f * (float)s->ext_period);
        }
        if (s->ext_since < FS) {                      /* the beat's tempo (seq_tempo_steady; two clocks in one block:
                                                       * the second's 0 samples still count as a clock) */
            s->ext_beat += s->ext_since;
            if (++s->ext_nbeat >= 24) {
                float b = s->ext_beat ? (float)FS * 60.0f / (float)s->ext_beat : 0.0f, d = b - s->ext_bpm_steady;
                if (b > 20.0f && (s->ext_bpm_steady <= 0.0f || d > s->ext_bpm_steady * 0.004f ||
                                  -d > s->ext_bpm_steady * 0.004f))
                    s->ext_bpm_steady = b;
                s->ext_beat = 0;
                s->ext_nbeat = 0;
            }
        } else {                                      /* (a gap: the beat measured again from here) */
            s->ext_beat = 0;
            s->ext_nbeat = 0;
        }
        s->ext_since = 0;
        if (!s->playing)
            continue;
        for (t = 0; t < NTRACKS; t++) {
            seq_track_t *tr = &s->t[t];
            int rate = part_rate(s, t), tps = TICKS_PER_STEP[rate];
            if (++tr->ext_ticks < tps)
                continue;
            tr->ext_ticks = 0;
            {
                /* Arm the coming step. This tick marks the step's grid slot, so the step plays
                 * swing_delay after the tick. Set swing_delay as the internal clock does, so that a step
                 * still pending when the clock is lost is undone correctly. */
                uint32_t L = s->ext_period ? s->ext_period * (uint32_t)tps : seq_step_q8(s, rate);
                tr->swing_delay = tr->started ? next_swing_delay(s, t, tr->pos, rate, L) : 0;
                tr->to_next = tr->swing_delay;
            }
        }
    }
}

uint32_t seq_until_event(seq_t *s, uint32_t n)
{
    uint32_t m = n, e;
    int t;
    if (!s->playing)
        return n;
    for (t = 0; t < NTRACKS; t++) {
        if (s->t[t].to_next != NEVER && (e = s->t[t].to_next >> 8) < m)
            m = e;
        if (s->t[t].to_off && (e = s->t[t].to_off >> 8) < m)
            m = e;
    }
    if (!s->ext && s->send_clock && (e = s->clk_to_next >> 8) < m)
        m = e;
    return m ? m : 1;
}

void seq_advance(seq_t *s, uint32_t k, const seq_sink_t *o)
{
    int t, guard;
    uint32_t dq = k << 8;
    s->ext_since += k;
    if (s->ext_pending)
        s->ext = 1;
    else if (s->ext && s->ext_since > FS / 2u) {    /* clock gone for 0.5 s: back to internal */
        s->ext = 0;
        s->ext_bpm_steady = 0.0f;                   /* (the next clock is measured afresh) */
        s->ext_beat = 0;
        s->ext_nbeat = 0;
        for (t = 0; t < NTRACKS; t++)
            if (s->playing && s->t[t].to_next == NEVER) {
                s->t[t].to_next = 0;
                s->t[t].swing_delay = 0;
            }
    }
    if (s->req_stop) {
        s->req_stop = 0;
        if (s->playing)
            do_stop(s, o);
    }
    if (s->req_start) {
        s->req_start = 0;
        do_start(s, 1, o);
    }
    if (s->req_cont) {
        s->req_cont = 0;
        do_start(s, 0, o);
    }
    if (s->req_sync) {
        s->req_sync = 0;
        if (s->playing && !s->ext)
            do_sync(s, o);
    }
    if (s->ext_pending)
        ext_ticks(s);
    if (!s->playing) {
        if (!s->ext)
            s->clk_to_next = 0;
        {
            int cued = 0;
            for (t = 0; t < NTRACKS; t++)            /* stopped: a cue takes effect at once */
                if (s->pcue[t] < NPAT) {
                    s->ppat[t] = s->pcue[t];
                    s->pcue[t] = 0xFF;
                    cued = 1;
                }
            if (cued && !s->song_on)
                seq_apply_pat_mutes(s);              /* the pattern you land on, its own mixer */
        }
        return;
    }
    for (t = 0; t < NTRACKS; t++) {                 /* move time */
        seq_track_t *tr = &s->t[t];
        if (tr->to_next != NEVER)
            tr->to_next = tr->to_next > dq ? tr->to_next - dq : 0;
        if (tr->to_off)
            tr->to_off = tr->to_off > dq ? tr->to_off - dq : 1;   /* 1: due, still "set" */
    }
    if (!s->ext && s->send_clock)
        s->clk_to_next = s->clk_to_next > dq ? s->clk_to_next - dq : 0;
    /* fire what is due; the drum part first, since its wrap may switch the pattern */
    for (guard = 0; guard < 8; guard++) {
        int fired = 0;
        for (t = 0; t < NTRACKS; t++) {
            seq_track_t *tr = &s->t[t];
            if (tr->to_off && tr->to_off < 256u) {    /* gate falls (before a new step at the same time) */
                bass_release(s, t - TRK_BASS0, o);
                fired = 1;
            }
            if (tr->to_next < 256u) {
                uint32_t ch = fire_step(s, t, o);
                if (ch)
                    restart(s, ch);                   /* a part's new pattern starts on step 1 */
                fired = 1;
            }
        }
        if (!fired)
            break;
    }
    if (!s->ext && s->send_clock && s->clk_to_next < 256u) {
        midi(o, 0xF8, 0, 0);
        s->clk_to_next += seq_step_q8(s, RATE_16) / 6u;           /* 24 ppqn */
    }
}

/* Transport requests are last-writer-wins: each new request cancels the
 * older ones, so a STOP pressed after a queued START (or the reverse,
 * from the panel or MIDI in any order) is the one that lands at the next
 * audio update -- seq_advance's fixed stop/start/continue order must not
 * decide instead of the player. */
void seq_start(seq_t *s) { s->req_stop = s->req_cont = 0; s->req_start = 1; }
void seq_stop(seq_t *s) { s->req_start = s->req_cont = 0; s->req_stop = 1; }
void seq_continue(seq_t *s) { s->req_stop = s->req_start = 0; s->req_cont = 1; }
void seq_sync(seq_t *s) { s->req_sync = 1; }
void seq_ext_clock(seq_t *s) { s->ext_pending++; }
void seq_cue(seq_t *s, int p)
{
    int t;
    if (p >= 0 && p < NPAT)
        for (t = 0; t < NTRACKS; t++)
            s->pcue[t] = (uint8_t)p;
}
void seq_cue_part(seq_t *s, int t, int p)
{
    if (t >= 0 && t < NTRACKS && p >= 0 && p < NPAT)
        s->pcue[t] = (uint8_t)p;
}
int seq_cue_of(const seq_t *s, int t) { return s->pcue[t] < NPAT ? s->pcue[t] : -1; }
int seq_next_step(seq_t *s, int t, int p) { return next_pos(s, t, p, 0); }
void seq_chain(seq_t *s, int a, int b)
{
    a = a < 0 ? 0 : a > NPAT - 1 ? NPAT - 1 : a;   /* a == b is already "no chain" (sequencer.h) */
    b = b < 0 ? 0 : b > NPAT - 1 ? NPAT - 1 : b;
    s->chain_a = (uint8_t)a;
    s->chain_b = (uint8_t)b;
}


/* ------------------------------------------------------ sections / AUTO --- */
void seq_jam_call(seq_t *s, int section)
{
    if (section < 0)
        section = 0;
    if (section >= NSEC)
        section = NSEC - 1;
    s->jam = (uint8_t)((s->jam & 3u) | (section << 2) | 0x10u);   /* AUTO off: by hand now */
    if (!s->playing) {                     /* stopped: land at once */
        pattern_t *p = &s->pat[s->ppat[TRK_CLOCK]];
        if (p->komp & KOMP_ARRANGE) {
            pattern_apply_section_phase(p, section, 0, 0);
            s->jam = (uint8_t)section;
        }
    }
}
void seq_jam_reset(seq_t *s, int section)
{
    s->jam = (uint8_t)(section & 3);
    s->pat[s->ppat[TRK_CLOCK]].rsv[1] = 0;
}
/* A track generated while playing (0.2.37): the intro starts on a
 * downbeat and gets its full bars, instead of starting mid-bar and
 * counting the partial bar. The playheads restart at step 1 at once;
 * stopped, this only arms AUTO/intro for the next PLAY (do_start). */
void seq_jam_restart_intro(seq_t *s, int auto_on)
{
    int t;
    s->jam = (uint8_t)(SEC_INTRO | (auto_on ? 0x20u : 0));
    s->pat[s->ppat[TRK_CLOCK]].rsv[1] = 0;
    if (!s->playing)
        return;
    for (t = 0; t < NTRACKS; t++) {
        seq_track_t *tr = &s->t[t];
        tr->started = 0;
        tr->bars = 0;
        tr->pp_dir = 1;
        tr->to_off = 0;
        tr->swing_delay = 0;
        tr->to_next = s->ext ? NEVER : 0;
        tr->ext_ticks = (uint8_t)(TICKS_PER_STEP[part_rate(s, t)] - 1);
    }
    s->clk_to_next = 0;
}
void seq_jam_auto(seq_t *s, int on)
{
    if (on) {
        s->jam = (uint8_t)((s->jam & 0x43u) | 0x20u);   /* from this section, bars from 0;
                                                          * a playing fill still restores */
        s->pat[s->ppat[TRK_CLOCK]].rsv[1] &= 7u;
    }
    else
        s->jam = (uint8_t)(s->jam & 0x43u);   /* AUTO off over a fill: plain next bar */
}
int seq_jam_section(const seq_t *s) { return s->jam & 3; }
int seq_jam_pending(const seq_t *s) { return (s->jam & 0x10u) ? (s->jam >> 2) & 3 : -1; }
int seq_jam_auto_on(const seq_t *s) { return (s->jam & 0x20u) != 0; }
