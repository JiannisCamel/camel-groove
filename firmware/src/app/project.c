/* SPDX-License-Identifier: GPL-3.0-only */
/* X0X project: the settings, the sound, the 32 patterns, the song and the motion lanes.
 *
 * The settings and the sound are one storage object each, as they are. The patterns, the song and
 * the lanes (~30 KB, mostly empty steps) are one stream packed with lz.c across the four objects
 * OBJ_PAT0, OBJ_PAT1, OBJ_SONG, OBJ_MOTION (PROJ_STREAM). The first carries the raw length and a
 * CRC of the raw bytes, so a stream torn by a power cut between two objects, or one that does not
 * unpack, is never loaded as garbage: the objects' previous copies (storage.c keeps two) are tried
 * instead, which give the save before; only when no mix of copies checks out, the defaults. A save packs once to measure (nothing is
 * written if it would not fit: "MEMORY FULL") and once to write; an object whose bytes did not
 * change is not written again.
 *
 * Every object carries its format number. A project saved before the stream (format 1: 16
 * patterns of 32 steps in OBJ_PAT0/1, the song and 32-step lanes in OBJ_SONG/OBJ_MOTION) is
 * converted as it loads: its steps land on steps 1-32, its patterns on 1-16. */
#include "x0x.h"
#include "../dsp/master.h"             /* MST_* (the sound's revisions) */
#include "../dsp/synthva.h"            /* SYNTHVA_NPARAMS: Synth 2 engine/preset slots */
#include "lz.c"

project_t proj;
uint8_t pat_cast_ovr[NPAT][4] X0X_POOL;   /* DRAFT pattern-cast overrides (x0x.h) */
uint32_t pat_cast_seed[NPAT] X0X_POOL;    /* DRAFT pattern-cast recorded seeds (x0x.h) */

#define PROJ_STREAM 2u                  /* the format word of the packed objects */
static const uint8_t STREAM_OBJ[] = {OBJ_PAT0, OBJ_PAT1, OBJ_SONG, OBJ_MOTION};
#define NSTREAM ((int)sizeof STREAM_OBJ)
#define STREAM_HDR 16u                  /* in the first object: format, raw length, raw CRC, packed length */
#define STREAM_CAP (NSTREAM * (PLAT_STORE_MAX - 4u) - (STREAM_HDR - 4u))
#define RAW_OFF __builtin_offsetof(project_t, pat)
#define RAW_LEN (sizeof(project_t) - RAW_OFF)   /* the patterns and the arrangement, contiguous */
typedef char raw_fits[(RAW_LEN < 0xFFFFu) ? 1 : -1];
typedef char raw_contiguous[(__builtin_offsetof(project_t, arr) == RAW_OFF + sizeof proj.pat) ? 1 : -1];

static void arrange_defaults(void);
static uint32_t packed_len;             /* the last save's (or load's) packed stream, bytes */

/* Synth 1's parameter map changed from VA/FM to a dedicated FM bass bank in
 * sound revision 9. Preserve the other four parts and reset only Synth 1's
 * incompatible parameter block to the new factory bass defaults. */
static void sound_rev9(void)
{
    int i;
    for (i = 0; i < NPARAMS_MAX; i++) {
        const x0x_param_t *p = engine_param(T_303, 1, i);
        proj.sound.v[T_303][1][i] = p ? p->def : 0;
    }
}

void project_defaults(void)
{
    int i;
    proj.set.magic = PROJ_MAGIC;
    proj.set.format = PROJ_FORMAT;
    proj.set.palette = 2;                /* cyan (Camel Groove default) */
    proj.set.keyled = 1;
    proj.set.keysound = 0;
    proj.set.autosave_off = 0;
    proj.set.clk_out = 1;
    proj.set.notes_out = 0;
    proj.set.bpm_x10 = 1250;
    proj.set.accent_q7 = 88;
    proj.set.stereo = PROJ_STEREO;
    proj.set.snd_rev = PROJ_SND_REV;
    proj.set.vmute = 0;
    proj.set.part_mute = 0;
    for (i = 0; i < NPAT; i++)
        proj.set.pat_mute[i] = 0;
    for (i = 0; i < (int)sizeof pat_cast_ovr; i++)
        ((uint8_t *)pat_cast_ovr)[i] = 0;
    for (i = 0; i < NPAT; i++)
        pat_cast_seed[i] = 0;
    engine_sound_defaults(&proj.sound);
    arrange_defaults();
    /* the 303 lines start empty, like the drums: OCT+ on TB-3PO (or keyboard mode) writes one */
    for (i = 0; i < NPAT; i++)
        pattern_init(&proj.pat[i], 0x3B0u + (uint32_t)i * 977u, 0x5A1u + (uint32_t)i * 613u);
}

/* how full the stream's room is, in % (GLO > ABOUT) */
int project_mem_pct(void) { return (int)((packed_len * 100u + STREAM_CAP - 1u) / STREAM_CAP); }

/* object payload: format word + body */
/* in the pool since 0.2.19: the patterns grew by the Synth 3 lane (32 x
 * 108 B in .bss) and BREAK's pool state paid for this buffer instead */
static uint8_t io_buf[PLAT_STORE_MAX] X0X_POOL __attribute__((aligned(4)));

/* what each object last held on the flash (a hash of its payload), so a save writes only the
 * objects that changed: an autosave usually erases one or two sectors, not six */
static uint32_t stored_hash[OBJ_NOBJ];
static uint8_t stored_known[OBJ_NOBJ];
static uint32_t hash_of(const uint8_t *p, uint32_t n)        /* FNV-1a */
{
    uint32_t h = 2166136261u;
    while (n--)
        h = (h ^ *p++) * 16777619u;
    return h;
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t crc32_of(const uint8_t *p, uint32_t n)       /* zlib CRC-32, 4 bits per step */
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return ~c;
}

/* the object is the n bytes of io_buf, format word included; written only if they changed */
static int save_buf(uint32_t obj, uint32_t n)
{
    uint32_t h = hash_of(io_buf, n);
    int rc;
    if (stored_known[obj] && stored_hash[obj] == h)
        return 0;                                    /* the flash already holds exactly this */
    rc = plat_store_save(obj, io_buf, n);
    stored_known[obj] = rc == 0;
    stored_hash[obj] = h;
    return rc;
}

static int load_obj(uint32_t obj, void *dst, uint32_t len)
{
    int n = plat_store_load(obj, io_buf, sizeof io_buf);
    uint32_t i;
    if (n < 0 || (uint32_t)n != len + 4u || get32(io_buf) != PROJ_FORMAT)
        return -1;
    for (i = 0; i < len; i++)
        ((uint8_t *)dst)[i] = io_buf[4u + i];
    stored_known[obj] = 1;
    stored_hash[obj] = hash_of(io_buf, len + 4u);
    return 0;
}

/* the settings may have grown since they were saved: a shorter payload of this format loads into
 * the front of dst, and the rest keeps what dst held (zeros: the new settings' defaults).
 * DRAFT pattern-cast: after settings_t the object carries pat_cast_ovr
 * and pat_cast_seed; an older payload without the tail (or with only
 * the overrides, the first pattern-cast draft) loads with no recorded
 * seeds, so its patterns are never re-derived. */
static int load_settings(settings_t *dst)
{
    int n = plat_store_load(OBJ_SET, io_buf, sizeof io_buf);
    uint32_t i, body;
    if (n < 20 || (uint32_t)n > sizeof *dst + 4u + sizeof pat_cast_ovr + sizeof pat_cast_seed ||
        io_buf[0] != (uint8_t)PROJ_FORMAT || io_buf[1] || io_buf[2] || io_buf[3])
        return -1;
    body = (uint32_t)n - 4u;
    if (body > sizeof *dst)
        body = sizeof *dst;
    for (i = 0; i < body; i++)
        ((uint8_t *)dst)[i] = io_buf[4u + i];
    for (i = 0; i < sizeof pat_cast_ovr; i++)
        ((uint8_t *)pat_cast_ovr)[i] =
            4u + sizeof *dst + i < (uint32_t)n ? io_buf[4u + sizeof *dst + i] : 0;
    for (i = 0; i < sizeof pat_cast_seed; i++)
        ((uint8_t *)pat_cast_seed)[i] =
            4u + sizeof *dst + sizeof pat_cast_ovr + i < (uint32_t)n
                ? io_buf[4u + sizeof *dst + sizeof pat_cast_ovr + i] : 0;
    if ((uint32_t)n == sizeof *dst + 4u + sizeof pat_cast_ovr + sizeof pat_cast_seed) {
        stored_known[OBJ_SET] = 1;
        stored_hash[OBJ_SET] = hash_of(io_buf, (uint32_t)n);
    }
    return 0;
}

/* settings_t + the pattern-cast override/seed tail, one object */
static int save_settings_obj(void)
{
    uint32_t i;
    put32(io_buf, PROJ_FORMAT);
    for (i = 0; i < sizeof proj.set; i++)
        io_buf[4u + i] = ((const uint8_t *)&proj.set)[i];
    for (i = 0; i < sizeof pat_cast_ovr; i++)
        io_buf[4u + sizeof proj.set + i] = ((const uint8_t *)pat_cast_ovr)[i];
    for (i = 0; i < sizeof pat_cast_seed; i++)
        io_buf[4u + sizeof proj.set + sizeof pat_cast_ovr + i] =
            ((const uint8_t *)pat_cast_seed)[i];
    return save_buf(OBJ_SET, 4u + sizeof proj.set + sizeof pat_cast_ovr + sizeof pat_cast_seed);
}

static int save_obj(uint32_t obj, const void *src, uint32_t len)
{
    uint32_t i;
    if (len + 4u > sizeof io_buf)
        return -1;
    put32(io_buf, PROJ_FORMAT);
    for (i = 0; i < len; i++)
        io_buf[4u + i] = ((const uint8_t *)src)[i];
    return save_buf(obj, len + 4u);
}

typedef char sound_fits[(sizeof(sound_t) + 4u <= PLAT_STORE_MAX) ? 1 : -1];

static void arrange_defaults(void)
{
    uint32_t i;
    uint8_t *z = (uint8_t *)&proj.arr;
    for (i = 0; i < sizeof proj.arr; i++)
        z[i] = 0;
}

/* ---- the packed stream ---------------------------------------------------------------------- */

/* the writer: fills io_buf after the object's header and writes it when full (measure: counts only) */
typedef struct {
    int measure, k, err;
    uint32_t fill, total;
} st_out_t;

static int st_flush(st_out_t *o)
{
    int rc = save_buf(STREAM_OBJ[o->k], o->fill);
    o->k++;
    o->fill = 4u;
    put32(io_buf, PROJ_STREAM);
    return rc;
}

static int st_put(void *ctx, const uint8_t *p, uint32_t n)
{
    st_out_t *o = ctx;
    o->total += n;
    if (o->measure)
        return o->total > STREAM_CAP ? -1 : 0;
    while (n) {
        if (o->fill == PLAT_STORE_MAX) {
            if (o->k + 1 >= NSTREAM || st_flush(o)) {
                o->err = 1;
                return -1;
            }
        }
        io_buf[o->fill++] = *p++;
        n--;
    }
    return 0;
}

static int save_stream(void)
{
    const uint8_t *raw = (const uint8_t *)&proj + RAW_OFF;
    uint32_t crc = crc32_of(raw, RAW_LEN);
    st_out_t o = {1, 0, 0, 0, 0};
    lz_sink_t sink = {st_put, &o};
    if (lz_compress(raw, RAW_LEN, &sink))
        return -7;                                    /* would not fit: nothing written */
    packed_len = o.total;
    o.measure = 0;
    o.total = 0;
    o.fill = STREAM_HDR;
    put32(io_buf, PROJ_STREAM);
    put32(io_buf + 4, RAW_LEN);
    put32(io_buf + 8, crc);
    put32(io_buf + 12, packed_len);
    if (lz_compress(raw, RAW_LEN, &sink) || o.err || st_flush(&o))
        return -3;
    while (o.k < NSTREAM)                             /* the objects past the stream: empty */
        if (st_flush(&o))
            return -3;
    return 0;
}

/* the reader: the objects in turn, from io_buf */
typedef struct {
    int k, n;
    uint32_t pos, left, prev;                         /* prev: bit k, object k from its previous copy */
} st_in_t;

static int stream_obj_load(int k, uint32_t prev)      /* object k of the stream into io_buf, its copy per prev */
{
    return (prev >> k) & 1u ? plat_store_load_prev(STREAM_OBJ[k], io_buf, sizeof io_buf)
                            : plat_store_load(STREAM_OBJ[k], io_buf, sizeof io_buf);
}

static int st_get(void *ctx)
{
    st_in_t *s = ctx;
    if (!s->left)
        return -1;
    while (s->pos >= (uint32_t)s->n) {
        if (++s->k >= NSTREAM)
            return -1;
        s->n = stream_obj_load(s->k, s->prev);
        if (s->n < 4 || get32(io_buf) != PROJ_STREAM)
            return -1;
        stored_known[STREAM_OBJ[s->k]] = !((s->prev >> s->k) & 1u);   /* a previous copy: written again next save */
        stored_hash[STREAM_OBJ[s->k]] = hash_of(io_buf, (uint32_t)s->n);
        s->pos = 4u;
    }
    s->left--;
    return io_buf[s->pos++];
}

/* The pre-0.2.19 stream: patterns held BREAK (36 B) instead of the Synth 3
 * lane (a 144 B bpart), so each pattern was 108 B shorter and the whole raw
 * stream 32 x 108 = 3456 B shorter. It decompresses into the tail of the
 * new raw area -- which puts the arrangement exactly where it belongs --
 * and the patterns expand in place, first pattern first: each new pattern
 * ends before the next old one starts, and sits below its own old copy, so
 * a forward copy never eats anything unconverted. The
 * Synth 3 lane starts empty with its defaults; everything else, the song
 * and the motion lanes included, is byte-identical. BREAK's data is dropped. */
#define OLD_PAT_LEN 572u
typedef char pat_layout[(sizeof(pattern_t) == 680u &&
                         __builtin_offsetof(pattern_t, bass) + 3u * sizeof(bpart_t) == 532u) ? 1 : -1];
#define OLD_RAW_LEN (RAW_LEN - NPAT * (sizeof(pattern_t) - OLD_PAT_LEN))
static void convert_old_patterns(uint8_t *raw)
{
    int i;
    uint32_t j;
    for (i = 0; i < NPAT; i++) {
        uint8_t *dst = raw + (uint32_t)i * sizeof(pattern_t);
        const uint8_t *src = raw + (RAW_LEN - OLD_RAW_LEN) + (uint32_t)i * OLD_PAT_LEN;
        /* drum + three melodic lanes: the first 532 bytes (dst is below
         * src, so the forward copy is safe) */
        for (j = 0; j < 532u; j++)
            dst[j] = src[j];
        dst[676] = src[568];                  /* swing, komp, rsv[2] */
        dst[677] = src[569];
        dst[678] = src[570];
        dst[679] = src[571];
        /* the Synth 3 lane: empty, defaults (as pattern_init writes them) */
        {
            bpart_t *s3 = &((pattern_t *)dst)->bass[3];
            uint32_t s;
            for (j = 0; j < sizeof *s3; j++)
                ((uint8_t *)s3)[j] = 0;
            s3->len = 16;
            s3->rate = RATE_16;
            s3->dir = DIR_FWD;
            s3->transpose = 24;
            s3->gen.density = 70;
            s3->gen.accent = 40;
            s3->gen.slide = 25;
            s3->gen.oct_range = 2;
            s3->gen.root = 9;
            s3->gen.scale = 6;                /* Hijaz */
            s3->gen.base_oct = 2;
            s3->gen.seed = (0x5A1u + (uint32_t)i * 613u) ^ (0x9E3779B9u * 3u);
            for (s = 0; s < NSTEPS; s++) {
                s3->step[s].note = (uint8_t)(12 * 3 + 9);
                s3->step[s].flags = G_REST;
            }
        }
    }
}

/* 0 = loaded; -1 = not there or not good (proj's patterns and arrangement then hold garbage) */
static int load_stream(int n, uint32_t prev)
{
    uint8_t *raw = (uint8_t *)&proj + RAW_OFF;
    uint32_t crc = get32(io_buf + 8), plen = get32(io_buf + 12);
    uint32_t raw_len = get32(io_buf + 4);
    st_in_t s = {0, n, STREAM_HDR, plen, prev};
    lz_src_t src = {st_get, &s};
    if (n < (int)STREAM_HDR || (raw_len != RAW_LEN && raw_len != OLD_RAW_LEN) || plen > STREAM_CAP)
        return -1;
    stored_known[STREAM_OBJ[0]] = !(prev & 1u);
    stored_hash[STREAM_OBJ[0]] = hash_of(io_buf, (uint32_t)n);
    if (raw_len == OLD_RAW_LEN) {
        uint8_t *old = raw + (RAW_LEN - OLD_RAW_LEN);
        if (lz_decompress(&src, old, OLD_RAW_LEN) || crc32_of(old, OLD_RAW_LEN) != crc)
            return -1;
        convert_old_patterns(raw);
        stored_known[STREAM_OBJ[0]] = 0;      /* the next save writes the new layout */
    } else if (lz_decompress(&src, raw, RAW_LEN) || crc32_of(raw, RAW_LEN) != crc)
        return -1;
    packed_len = plen;
    return 0;
}

/* ---- format 1: 16 patterns of 32 steps, 32-step lanes ---------------------------------------- */

#define NSTEPS1 32
#define NPAT1 16
typedef struct {
    uint32_t hit[NDRUM];
    uint32_t accent;
    uint8_t len, rate, rsv[2];
} dpart1_t;
typedef struct {
    bstep_t step[NSTEPS1];
    uint8_t len, rate, dir, transpose;
    tb3po_cfg_t gen;
} bpart1_t;
typedef struct {                              /* format 1's BREAK, dropped on load */
    uint32_t steps;
    uint8_t set[12];
    uint8_t slot_a, slot_b, rsv[2];
} brkpart1_t;
typedef struct {
    dpart1_t drum[2];
    bpart1_t bass[2];
    brkpart1_t brk;
    uint8_t swing, rsv[3];
} pattern1_t;
typedef struct {
    uint8_t used, gen, pat, part, t, v, i, rsv;
    uint8_t val[NSTEPS1];
} lane1_t;
#define ARR1_LEN (sizeof(song_t) + NLANE * sizeof(lane1_t))
#define ARR1_A (PLAT_STORE_MAX - 4u)                 /* format 1's arrangement bytes in OBJ_SONG; the rest in OBJ_MOTION */
typedef char arr1_room[(ARR1_LEN <= sizeof(arrange_t)) ? 1 : -1];   /* it unpacks in proj.arr */

static void pattern_from1(pattern_t *p, const pattern1_t *o)
{
    int k, s, v;
    /* Old slot 0 was 909 and is intentionally discarded; old slot 1 was 808. */
    k = 1;
    for (v = 0; v < NDRUM; v++)
        p->drum[0].hit[v][0] = o->drum[k].hit[v];
    p->drum[0].accent[0] = o->drum[k].accent;
    p->drum[0].len = o->drum[k].len;
    p->drum[0].rate = o->drum[k].rate;
    for (k = 0; k < 2; k++) {
        for (s = 0; s < NSTEPS1; s++)
            p->bass[k].step[s] = o->bass[k].step[s];
        p->bass[k].len = o->bass[k].len;
        p->bass[k].rate = o->bass[k].rate;
        p->bass[k].dir = o->bass[k].dir;
        p->bass[k].transpose = o->bass[k].transpose;
        p->bass[k].gen = o->bass[k].gen;
    }
    /* The Synth 2 / Synth 3 lanes start empty; defaults already set them.
     * Format 1's BREAK is dropped (0.2.19). */
    p->swing = o->swing;
}

/* OBJ_PAT0 + OBJ_PAT1, format 1 (eight patterns each) onto patterns 1-16 (the defaults are in place) */
static int load_patterns1(void)
{
    int h, i;
    for (h = 0; h < 2; h++) {
        int n = plat_store_load(h ? OBJ_PAT1 : OBJ_PAT0, io_buf, sizeof io_buf);
        if (n != (int)(8u * sizeof(pattern1_t) + 4u) || get32(io_buf) != PROJ_FORMAT)
            return -1;
        for (i = 0; i < 8; i++) {
            pattern1_t o;
            uint32_t b;
            for (b = 0; b < sizeof o; b++)
                ((uint8_t *)&o)[b] = io_buf[4u + (uint32_t)i * sizeof o + b];
            pattern_from1(&proj.pat[h * 8 + i], &o);
        }
    }
    return 0;
}

/* OBJ_SONG + OBJ_MOTION, format 1: the song as it is, the lanes widened to 64 steps (in place, last
 * first: lane k's new place never reaches below its old one) */
static int load_arrange1(void)
{
    uint8_t *a = (uint8_t *)&proj.arr;
    int k, i;
    if (load_obj(OBJ_SONG, a, ARR1_A) || load_obj(OBJ_MOTION, a + ARR1_A, ARR1_LEN - ARR1_A))
        return -1;
    for (k = NLANE - 1; k >= 0; k--) {
        lane1_t o;
        lane_t *l = &proj.arr.lane[k];
        uint32_t b;
        for (b = 0; b < sizeof o; b++)
            ((uint8_t *)&o)[b] = a[sizeof(song_t) + (uint32_t)k * sizeof o + b];
        l->used = o.used;
        l->gen = o.gen;
        l->pat = o.pat;
        l->part = o.part;
        l->t = o.t;
        l->v = o.v;
        l->i = o.i;
        l->rsv = 0;
        for (i = 0; i < NSTEPS; i++)
            l->val[i] = i < NSTEPS1 ? o.val[i] : MOT_NONE;
    }
    stored_known[OBJ_SONG] = stored_known[OBJ_MOTION] = 0;   /* the next save writes the stream */
    return 0;
}

/* ---- load, save ----------------------------------------------------------------------------- */

/* the master's one-knob COMP and FILTER and the delay's TAPE arrived: each set to its nearest to what
 * the details say (the details themselves stay, and are applied after: the sound is as it was) */
static void sound_rev2(void)
{
    uint8_t *m = proj.sound.v[T_MST][0];
    int th = m[MST_THRESH], cut = m[MST_CUTOFF];
    float thr = (float)th * (48.0f / 127.0f) - 48.0f, x = (-thr - 4.0f) / 28.0f;
    m[MST_COMP1] = (uint8_t)(!m[MST_RATIO] ? 0 : x <= 0.0f ? 1 : x >= 1.0f ? 127 : (int)(x * 127.0f + 0.5f));
    m[MST_DJF] = (uint8_t)(m[MST_MODE] == 0 ? 64 : m[MST_MODE] == 3 ? 69 + cut * 58 / 120
                           : (cut < 8 ? 0 : (cut - 8) * 59 / 119));
    proj.sound.v[T_FX][1][0] = (uint8_t)(proj.sound.v[T_FX][0][FX_DL_TYPE] ? 16 + proj.sound.v[T_FX][0][FX_DL_WEAR] * 111 / 127 : 0);
}

/* revision 4 added the 808 voices' REV and DLY sends before PAN. Older projects
 * therefore have PAN two slots earlier; move both the base value and its motion lane. */
static void sound_rev4(void)
{
    int v, k;
    for (v = 0; v < NDRUM; v++) {
        int n = engine_nparams(T_808, v), old_pan = n - 3, new_pan = n - 1;
        const x0x_param_t *rev, *dly;
        if (n < 3)
            continue;
        rev = engine_param(T_808, v, old_pan);
        dly = engine_param(T_808, v, old_pan + 1);
        proj.sound.v[T_808][v][new_pan] = proj.sound.v[T_808][v][old_pan];
        proj.sound.v[T_808][v][old_pan] = rev ? rev->def : 0;
        proj.sound.v[T_808][v][old_pan + 1] = dly ? dly->def : 0;
        for (k = 0; k < NLANE; k++) {
            lane_t *l = &proj.arr.lane[k];
            if (l->used && l->t == T_808 && l->v == v && l->i == old_pan)
                l->i = (uint8_t)new_pan;
        }
    }
}

static void patterns_defaults(void)
{
    int i;
    for (i = 0; i < NPAT; i++)
        pattern_init(&proj.pat[i], 0x3B0u + (uint32_t)i * 977u, 0x5A1u + (uint32_t)i * 613u);
}

/* the flash was written behind project.c's back (a restore over USB, backup.c): what it knew the objects held is gone,
 * so the next save writes each one */
void project_flash_changed(void)
{
    int i;
    for (i = 0; i < OBJ_NOBJ; i++)
        stored_known[i] = 0;
}

/* each object is read straight into its place in proj: a load copies only a valid payload */
/* A stored project is bytes from flash, not a promise: clamp every pattern
 * field the sequencer trusts (len, rate, direction, transpose, the generator
 * settings) and every song bar's pattern, so a corrupt or hand-edited project
 * cannot run the sequencer off the end of a pattern. Runs after every load
 * path in project_load, before the project is used. */
static void sanitize_patterns(void)
{
    int i, k, j;
    for (i = 0; i < NPAT; i++) {
        pattern_t *p = &proj.pat[i];
        for (k = 0; k < NKIT; k++) {
            if (p->drum[k].len < 1) p->drum[k].len = 1;
            if (p->drum[k].len > NSTEPS) p->drum[k].len = NSTEPS;
            p->drum[k].rate &= 3u;
        }
        for (k = 0; k < NSEQ_BASS; k++) {
            bpart_t *bp = &p->bass[k];
            if (bp->len < 1) bp->len = 1;
            if (bp->len > NSTEPS) bp->len = NSTEPS;
            bp->rate &= 3u;
            bp->dir &= 3u;
            if (bp->transpose > 48) bp->transpose = 48;
            if (bp->gen.density > 100) bp->gen.density = 100;
            if (bp->gen.accent > 100) bp->gen.accent = 100;
            if (bp->gen.slide > 100) bp->gen.slide = 100;
            if (bp->gen.oct_range < 1) bp->gen.oct_range = 1;
            if (bp->gen.oct_range > 3) bp->gen.oct_range = 3;
            if (bp->gen.root > 11) bp->gen.root = 0;
            if (bp->gen.scale > 10) bp->gen.scale = 6;
            if (bp->gen.base_oct > 4) bp->gen.base_oct = 4;
            /* mutate_bars is a divisor guard (0 = off) and a byte: any
             * value is safe; seed is any word. The step loop has its own
             * counter: reusing the pattern loop's i here ended the whole
             * sanitize after pattern 1, leaving every later pattern (its
             * lengths, its zeibekiko shape for the kompania) unchecked. */
            for (j = 0; j < NSTEPS; j++) {
                /* Synth 1 steps 33-64 hold the per-section edit store
                 * (0.2.36, magic 'ED'): those bytes are not notes and
                 * must not be clamped away on load -- that was the
                 * save/reload half of the drop/break edits bug. */
                if (k == 1 && j >= 32 && (p->komp & KOMP_EDITSTORE) &&
                    p->bass[1].step[32].note == 'E' &&
                    p->bass[1].step[32].flags == 'D')
                    continue;
                if (bp->step[j].note > 127) bp->step[j].note = 127;
                bp->step[j].flags &= BS_GATE_MASK | BS_ACCENT | BS_SLIDE;
                if (bstep_gate(&bp->step[j]) > G_TIE)
                    bp->step[j].flags = (uint8_t)((bp->step[j].flags & ~BS_GATE_MASK) | G_REST);
            }
        }
        if (p->swing > 100) p->swing = 100;
        /* a rebetiko song saved before the kompania existed has no komp flag:
         * recognise its zeibekiko shape (all three lanes 18 steps) so the
         * accompaniment joins it without regenerating the song. The shape
         * alone decides: an added 303A line or a changed scale knob must not
         * silence the kompania on a song the user already has. */
        if (!(p->komp & 1u) && p->drum[0].len == 18 && p->bass[2].len == 18 &&
            p->bass[1].len == 18)
            p->komp |= 1u;
        /* A loaded window is not trusted clean (PAT_WIN_DIRTY): the
         * clamps above, format conversions and sound-revision lane
         * touches may have changed it under its stored edits, and an
         * old project has no dirty bit at all. The first section
         * change after a load captures once; then it is clean. */
        if (p->komp & KOMP_ARRANGE)
            pattern_window_mark_dirty(p);
    }
    if (proj.arr.song.len > NSONG)
        proj.arr.song.len = NSONG;
    for (i = 0; i < NSONG; i++) {
        for (k = 0; k < NTRACKS; k++)
            if (proj.arr.song.bar[i].pat[k] >= NPAT)
                proj.arr.song.bar[i].pat[k] = 0;
        proj.arr.song.bar[i].mute &= (uint8_t)((1u << NTRACKS) - 1u) | 0xE0u;  /* part mutes + repeat */
    }
    /* motion lanes: a lane the ISR would read out of bounds (or apply to
     * a parameter that does not exist) is dropped, never trusted */
    for (i = 0; i < NLANE; i++) {
        lane_t *l = &proj.arr.lane[i];
        int ok;
        if (!l->used)
            continue;
        l->used = 1;
        ok = l->pat < NPAT && l->part < MOT_PARTS;
        if (ok && l->t == T_PROB)
            ok = (l->v >> 4) < NPARTS && (l->v & 15) < NDRUM && l->i == 0;
        else if (ok && l->t < NTARGETS)
            ok = l->v < engine_nvoices(l->t) && l->i < engine_nparams(l->t, l->v);
        else
            ok = 0;
        if (!ok) {
            l->used = 0;
            continue;
        }
        for (k = 0; k < NSTEPS; k++) {
            if (l->val[k] == MOT_NONE)
                continue;
            if (l->t == T_PROB) {
                if (l->val[k] > PROB_COND + PROB_NCOND - 1)
                    l->val[k] = 100;
            } else {
                const x0x_param_t *d = l->t == T_303 && l->v == 2
                    ? engine_param_synth2(proj.sound.v[T_303][2][SYNTHVA_NPARAMS] > 2
                                              ? 2 : proj.sound.v[T_303][2][SYNTHVA_NPARAMS], l->i)
                    : engine_param(l->t, l->v, l->i);
                int mx = d ? d->max : 127;
                if (l->val[k] > mx)
                    l->val[k] = (uint8_t)mx;
            }
        }
    }
}

/* One central clamp for the sound and the settings, run on every load
 * (and before a save): a stored project is bytes, not a promise -- every
 * pot lands inside its descriptor's range, every setting inside its
 * documented range, so no caller has to re-check (or forget to). */
static void sanitize_sound_settings(void)
{
    int t, v, i;
    settings_t *st = &proj.set;
    /* 0.2.43: Synth 2 clamps by the saved engine, not the running
     * one (engine_param reads camel2_engine -- the old project). */
    if (proj.sound.v[T_303][2][SYNTHVA_NPARAMS] > 2)
        proj.sound.v[T_303][2][SYNTHVA_NPARAMS] = 2;
    for (t = 0; t < NTARGETS; t++)
        for (v = 0; v < NVOICES_MAX; v++)
            for (i = 0; i < NPARAMS_MAX; i++) {
                const x0x_param_t *d = t == T_303 && v == 2
                    ? engine_param_synth2(proj.sound.v[T_303][2][SYNTHVA_NPARAMS], i)
                    : v < engine_nvoices(t) ? engine_param(t, v, i) : 0;
                int mx = d ? d->max : 127;   /* spare slots (Synth 3 knob memory): a pot's range */
                if (proj.sound.v[t][v][i] > mx)
                    proj.sound.v[t][v][i] = (uint8_t)mx;
            }
    if (st->palette > 4) st->palette = 2;
    if (st->keyled > 2) st->keyled = 1;
    st->clk_out = (uint8_t)(st->clk_out != 0);
    st->notes_out = (uint8_t)(st->notes_out != 0);
    if (st->bpm_x10 < 200) st->bpm_x10 = 200;
    if (st->bpm_x10 > 3000) st->bpm_x10 = 3000;
    if (st->accent_q7 > 127) st->accent_q7 = 127;
    st->keysound = (uint8_t)(st->keysound != 0);
    st->autosave_off = (uint8_t)(st->autosave_off != 0);
    st->out_loud = (uint8_t)(st->out_loud != 0);
    st->usb_full = (uint8_t)(st->usb_full != 0);
    st->one_core = (uint8_t)(st->one_core != 0);
    if (st->cc_out > CC_OUT_ALL) st->cc_out = CC_OUT_OFF;
    if (st->mix_ch > 17) st->mix_ch = 17;
    st->vmute &= (uint16_t)((1u << NDRUM) - 1u);
    st->part_mute &= (uint8_t)((1u << NPARTS) - 1u);
    /* pat_mute words: every bit is a channel or a drum track, nothing to clamp */
    for (i = 0; i < NPARTS; i++)
        if (st->midi_ch[i] > 17) st->midi_ch[i] = 17;
}

int project_load(void)
{
    int bad = 0, i, sound_ok, n;
    settings_t set;
    project_defaults();
    packed_len = 0;
    set = proj.set;
    if (load_settings(&set) == 0 && set.magic == PROJ_MAGIC)
        proj.set = set;
    /* else: the settings alone are bad (short, or another magic) — proj.set already holds the defaults
     * project_defaults() put there, so nothing more is needed here, and this is NOT a failed project:
     * bad stays 0, the sound and the patterns below still load, and no caller resets them. Only a
     * failed load of the project itself (sound, patterns/stream, arrangement) sets bad. */
    sound_ok = load_obj(OBJ_SOUND, &proj.sound, sizeof proj.sound) == 0;
    if (!sound_ok)
        bad = 1;
    n = plat_store_load(OBJ_PAT0, io_buf, sizeof io_buf);
    if (n >= 4 && get32(io_buf) == PROJ_STREAM) {
        if (load_stream(n, 0)) {                      /* torn (a power cut mid-save) or broken: the previous
                                                       * copies, fewest first (the newest save that checks out) */
            uint32_t prev = 0;
            int ok = 0, b;
            for (b = 1; b <= NSTREAM && !ok; b++)
                for (prev = 1; prev < (1u << NSTREAM) && !ok; prev++) {
                    if ((uint32_t)__builtin_popcount(prev) != (uint32_t)b)
                        continue;
                    n = stream_obj_load(0, prev);
                    ok = n >= 4 && get32(io_buf) == PROJ_STREAM && load_stream(n, prev) == 0;
                }
            if (!ok) {                                /* nothing checks out: the defaults, not garbage */
                patterns_defaults();
                arrange_defaults();
                bad = 1;
            }
        }
    } else {
        if (load_patterns1()) {                       /* half a set is no set: the defaults */
            patterns_defaults();
            bad = 1;
        }
        /* the song and the lanes: absent in a project saved before they existed, which is no fault */
        if (load_arrange1())
            arrange_defaults();
        stored_known[OBJ_PAT0] = stored_known[OBJ_PAT1] = 0;
    }
    sanitize_patterns();
    if (proj.arr.song.len > NSONG)
        proj.arr.song.len = NSONG;
    /* Format 3 starts with the new part layout; projects from earlier formats are rejected. */
    if (proj.set.stereo < 1)                          /* saved mono: no pans there (zeros = hard left) */
        for (i = 0; i < NPARTS; i++)
            proj.sound.v[T_MIX][i][MX_PAN] = 64;
    if (proj.set.stereo < 2)                          /* saved before the drum voices had pans */
        engine_sound_centre_drum_pans(&proj.sound);
    proj.set.stereo = PROJ_STEREO;
    if (sound_ok && proj.set.snd_rev < 2)             /* before the one-knob COMP, FILTER, TAPE */
        sound_rev2();
    if (sound_ok && proj.set.snd_rev < 4)             /* before the 808 voices' REV and DLY sends */
        sound_rev4();
    /* (revision 5 was the break's FILTER pot; BREAK is gone since 11) */
    if (sound_ok && proj.set.snd_rev < 6)             /* before PING WIDTH: PING-PONG on is full width, off 0 */
        proj.sound.v[T_FX][FX_VOICE(FX_DL_WIDTH)][FX_INDEX(FX_DL_WIDTH)] =
            proj.sound.v[T_FX][0][FX_DL_PING] ? 127 : 0;
    if (sound_ok && proj.set.snd_rev < 9)             /* Synth 1 is now a dedicated bass synth */
        sound_rev9();
    if (sound_ok && proj.set.snd_rev < 10) {          /* the kompania's pots were unused (0) */
        int i;
        for (i = 12; i < NPARAMS_MAX; i++) {
            const x0x_param_t *p = engine_param(T_303, 2, i);
            proj.sound.v[T_303][2][i] = p ? p->def : 0;
        }
    }
    if (sound_ok && proj.set.snd_rev < 11) {          /* BREAK -> Synth 3 + the mixer's DJ filter */
        int i2, p2;
        for (i2 = 0; i2 < NPARAMS_MAX; i2++) {
            const x0x_param_t *pp = engine_param(T_S3, 0, i2);
            proj.sound.v[T_S3][0][i2] = pp ? pp->def : 0;
        }
        for (p2 = 1; p2 <= 2; p2++)                   /* Synth 3 per-preset knobs: centre */
            for (i2 = 0; i2 < NPARAMS_MAX; i2++)
                proj.sound.v[T_S3][p2][i2] = 64;
        for (p2 = 0; p2 < NPARTS; p2++)
            proj.sound.v[T_MIX][p2][MX_FILTER] = 64;  /* off */
        proj.sound.v[T_MIX][PART_SYNTH3][MX_LEVEL] = 100;
        proj.sound.v[T_MIX][PART_SYNTH3][MX_REV] = 18;
        proj.sound.v[T_MIX][PART_SYNTH3][MX_DLY] = 24;
        for (i2 = 0; i2 < NLANE; i2++)                /* lanes that played BREAK's pots: gone */
            if (proj.arr.lane[i2].used && proj.arr.lane[i2].t == T_S3)
                proj.arr.lane[i2].used = 0;
    }
    proj.set.snd_rev = PROJ_SND_REV;
    if (proj.set.part_mute || proj.set.vmute) {  /* the first 0.2.55 draft's global mutes: they were
                                                  * the playing pattern's (P1 at power-on), so they
                                                  * land there; per-pattern mutes already saved win */
        if (!proj.set.pat_mute[0])
            proj.set.pat_mute[0] = (uint16_t)(proj.set.part_mute | proj.set.vmute << NPARTS);
        proj.set.part_mute = 0;
        proj.set.vmute = 0;
    }
    sanitize_patterns();          /* again: the revisions touched lanes/pots */
    sanitize_sound_settings();
    return bad ? -1 : 0;
}

void project_apply_io(void)
{
    static const uint8_t DEF[NPARTS] = {10, 1, 2, 3, 4};   /* 808, 303 A, Synth 1, Synth 2, Synth 3 */
    int p;
    seq.send_clock = proj.set.clk_out;
    seq.pat_mute = proj.set.pat_mute;        /* each pattern's own mixer (0.2.55) */
    seq_apply_pat_mutes(&seq);               /* the playing patterns' channels, as saved */
    seq.send_notes = proj.set.notes_out;
    for (p = 0; p < NPARTS; p++) {
        int v = proj.set.midi_ch[p];
        seq.ch[p] = (uint8_t)(!v ? (int)DEF[p] : v > 16 ? (int)SEQ_CH_OFF : v - 1);
    }
    engine_out_loud(proj.set.out_loud);
    engine_usb_full(proj.set.usb_full);
    project_apply_cc();
}

void project_apply_cc(void)
{
    engine_cc_config(proj.set.cc_out <= CC_OUT_ALL ? proj.set.cc_out : CC_OUT_OFF,
                     !proj.set.mix_ch ? 0 : proj.set.mix_ch > 16 ? (int)SEQ_CH_OFF : (int)proj.set.mix_ch - 1);
}

/* measure the packed stream without writing: 0 = it fits */
static int stream_fits(void)
{
    const uint8_t *raw = (const uint8_t *)&proj + RAW_OFF;
    st_out_t o = {1, 0, 0, 0, 0};
    lz_sink_t sink = {st_put, &o};
    return lz_compress(raw, RAW_LEN, &sink) ? -7 : 0;
}

/* 0 = saved and verified; -7 = the patterns, song and motion do not fit.
 * The stream is measured BEFORE anything is written, so -7 really means
 * nothing was written (the settings/sound used to go first, and the
 * "MEMORY FULL" message then lied about a half-saved project). */
int project_save(void)
{
    int p;
    for (p = 0; p < NPARTS; p++)
        proj.set.midi_ch[p] = (uint8_t)(seq.ch[p] == SEQ_CH_OFF ? 17 : seq.ch[p] + 1);
    proj.set.bpm_x10 = (uint16_t)(seq.bpm * 10.0f + 0.5f);
    proj.set.accent_q7 = seq.accent_q7;
    proj.set.clk_out = seq.send_clock;
    proj.set.part_mute = 0;              /* legacy global mutes stay 0: the per-pattern arrays in
                                          * the settings are written at toggle time (ui.c), so a
                                          * song bar's mutes never leak into a pattern on SAVE */
    proj.set.vmute = 0;
    proj.set.notes_out = seq.send_notes;
    sanitize_sound_settings();
    /* an edit in the playing window (DROP/BREAK) saved without a
     * section change first: capture it into the per-section store
     * before the bytes go to flash (0.2.36) */
    for (p = 0; p < NPAT; p++)
        pattern_capture_edits(&proj.pat[p]);
    if (stream_fits())
        return -7;
    if (save_settings_obj())
        return -1;
    if (save_obj(OBJ_SOUND, &proj.sound, sizeof proj.sound))
        return -2;
    return save_stream();
}

int project_save_settings(void) { return save_settings_obj(); }
