/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * X0X: object map changed (see below). */
/* Persistent storage on the SPI NOR.
 *
 * Every object has an A/B sector pair. A save goes to the copy that is not
 * the current one: erase the sector, program the payload (from offset 256),
 * then the 32-byte header at offset 0 last. The header is the commit record;
 * on load the valid copy with the highest seq wins, so a torn write leaves
 * the previous copy in charge.
 *
 * Flash access goes through three hooks (also used by the host test):
 *   st_read(off, dst, n)   st_erase(off)   st_prog(off, src, n)
 */
#define ST_MAGIC 0x30583058u                   /* "X0X0": never mistaken for a Felucca object */
#define ST_SECTOR 4096u
#define ST_PAYLOAD_OFF 256u
#define ST_PAYLOAD_MAX (ST_SECTOR - ST_PAYLOAD_OFF)

/* flash map, X0X (plat.h OBJ_*): settings 0xFC000 (FL_GLOB); sound, patterns 1-8, patterns 9-16,
 * the song at 0x97000.. (2 sectors each, below the user sample slots at 0xA0000); the panel
 * calibration at 0xDC000 and motion at 0xDE000 (Felucca's user-preset area, unused by X0X). Nothing
 * above 0xDFFFF: 0xE0000.. is the update loader's staging area. */
typedef struct {
    uint32_t magic;
    uint16_t type, slot;
    uint32_t seq, len, crc, rsv[2];
    uint32_t hcrc;
} st_hdr_t;

static int st_read(uint32_t off, void *dst, uint32_t n);
static int st_erase(uint32_t off);
static int st_prog(uint32_t off, const void *src, uint32_t n);

static uint32_t st_crc32_update(uint32_t c, const void *p, uint32_t n)
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    const uint8_t *b = p;
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return c;
}

static uint32_t st_crc32(const void *p, uint32_t n)   /* zlib CRC-32, 4 bits per step */
{
    return ~st_crc32_update(0xFFFFFFFFu, p, n);
}

static uint32_t st_sector(uint32_t obj, uint32_t copy)  /* flash offset of copy A (0) / B (1) */
{
    if (obj == OBJ_SET)
        return 0xFC000u + copy * ST_SECTOR;
    if (obj == OBJ_PANEL)
        return 0xDC000u + copy * ST_SECTOR;
    if (obj == OBJ_MOTION)
        return 0xDE000u + copy * ST_SECTOR;
    if (obj == OBJ_SONG)
        return 0x9D000u + copy * ST_SECTOR;
    return 0x97000u + (obj - OBJ_SOUND) * 2u * ST_SECTOR + copy * ST_SECTOR;   /* SOUND, PAT0, PAT1 */
}

/* Storage is streamed through this small RAM buffer; never retain a full object here. */
static uint8_t st_chunk[256] __attribute__((aligned(4)));

static int st_head(uint32_t obj, uint32_t copy, st_hdr_t *h)   /* commit record valid: 0 */
{
    if (st_read(st_sector(obj, copy), h, sizeof *h))
        return -1;
    if (h->magic != ST_MAGIC || h->type != obj || h->len > ST_PAYLOAD_MAX ||
        h->hcrc != st_crc32(h, sizeof *h - 4u))
        return -1;
    return 0;
}

static int st_body(uint32_t obj, uint32_t copy, const st_hdr_t *h)   /* payload CRC ok: 0 */
{
    uint32_t off, c = 0xFFFFFFFFu;
    for (off = 0; off < h->len; off += sizeof st_chunk) {
        uint32_t n = h->len - off > sizeof st_chunk ? sizeof st_chunk : h->len - off;
        if (st_read(st_sector(obj, copy) + ST_PAYLOAD_OFF + off, st_chunk, n))
            return -1;
        c = st_crc32_update(c, st_chunk, n);
    }
    return ~c == h->crc ? 0 : -1;
}

/* the current copy: the valid one with the highest seq (A on a tie), -1 when
 * neither is valid. Headers first; the winning payload is checked in chunks. */
static int st_current(uint32_t obj, st_hdr_t *h)
{
    st_hdr_t a, b;
    int va = st_head(obj, 0, &a) == 0, vb = st_head(obj, 1, &b) == 0;
    if (vb && (!va || b.seq > a.seq)) {
        if (st_body(obj, 1, &b) == 0) {
            *h = b;
            return 1;
        }
        vb = 0;
    }
    if (va && st_body(obj, 0, &a) == 0) {
        *h = a;
        return 0;
    }
    if (vb && st_body(obj, 1, &b) == 0) {
        *h = b;
        return 1;
    }
    return -1;
}

/* load object into dst (up to max bytes); returns the length, or -1 (none; an empty copy, as a restore of an
 * absent object writes it (backup.c), is none too) */
static int st_load(uint32_t obj, void *dst, uint32_t max)
{
    uint32_t off, ncopy, i;
    st_hdr_t h;
    int cur = st_current(obj, &h);
    if (cur < 0 || !h.len)
        return -1;
    ncopy = h.len > max ? max : h.len;
    for (off = 0; off < ncopy; off += sizeof st_chunk) {
        uint32_t n = ncopy - off > sizeof st_chunk ? sizeof st_chunk : ncopy - off;
        if (st_read(st_sector(obj, (uint32_t)cur) + ST_PAYLOAD_OFF + off, st_chunk, n))
            return -1;
        for (i = 0; i < n; i++)
            ((uint8_t *)dst)[off + i] = st_chunk[i];
    }
    return (int)ncopy;
}

/* the copy before the current one, if it is valid too: its length, or -1 (a stream torn across
 * objects falls back to the copies of the save before: project.c load_stream) */
static int st_load_prev(uint32_t obj, void *dst, uint32_t max)
{
    uint32_t off, ncopy, i;
    st_hdr_t h;
    int cur = st_current(obj, &h);
    uint32_t prev;
    if (cur < 0)
        return -1;
    prev = (uint32_t)!cur;
    if (st_head(obj, prev, &h) || st_body(obj, prev, &h))
        return -1;
    ncopy = h.len > max ? max : h.len;
    for (off = 0; off < ncopy; off += sizeof st_chunk) {
        uint32_t n = ncopy - off > sizeof st_chunk ? sizeof st_chunk : ncopy - off;
        if (st_read(st_sector(obj, prev) + ST_PAYLOAD_OFF + off, st_chunk, n))
            return -1;
        for (i = 0; i < n; i++)
            ((uint8_t *)dst)[off + i] = st_chunk[i];
    }
    return (int)ncopy;
}

static int st_save(uint32_t obj, const void *src, uint32_t len)
{
    uint32_t seq, base, off, crc = 0xFFFFFFFFu;
    int cur, rc;
    st_hdr_t h;
    if (len > ST_PAYLOAD_MAX)
        return -1;
    cur = st_current(obj, &h);
    seq = cur < 0 ? 0u : h.seq;
    base = st_sector(obj, cur == 0 ? 1u : 0u);       /* write the other copy */
    /* Callers supply stable RAM objects (project io_buf or panel). Stage each
     * page in RAM because the flash driver must not program from XIP. */
    if ((rc = st_erase(base)) != 0)
        return rc;
    for (off = 0; off < len; off += sizeof st_chunk) {
        uint32_t n = len - off > sizeof st_chunk ? sizeof st_chunk : len - off;
        uint32_t i;
        for (i = 0; i < n; i++)
            st_chunk[i] = ((const uint8_t *)src)[off + i];
        crc = st_crc32_update(crc, st_chunk, n);
        if ((rc = st_prog(base + ST_PAYLOAD_OFF + off, st_chunk, n)) != 0)
            return rc;
    }
    h.magic = ST_MAGIC;
    h.type = (uint16_t)obj;
    h.slot = (uint16_t)(cur == 0 ? 1 : 0);
    h.seq = seq + 1u;
    h.len = len;
    h.crc = ~crc;
    h.rsv[0] = h.rsv[1] = 0xFFFFFFFFu;
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    if ((rc = st_prog(base, &h, sizeof h)) != 0)       /* the commit record, last */
        return rc;
    {   /* read back: a write-protected or failing part must not report SAVED */
        st_hdr_t chk;
        uint32_t c = cur == 0 ? 1u : 0u;
        if (st_head(obj, c, &chk) || chk.seq != h.seq || st_body(obj, c, &chk))
            return -7;
    }
    return 0;
}
