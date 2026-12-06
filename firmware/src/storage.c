/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Persistent storage on the SPI NOR.
 *
 * Every object has an A/B pair (ten sectors a copy for a project, one otherwise). A save goes to the copy that is not
 * the current one: erase its sectors, program the payload pages, then the 32-byte header at offset 0 of its first
 * sector LAST. The header is the commit
 * record (magic, seq, length, payload CRC, header CRC); on load the valid
 * copy with the newest seq wins (including wrap), so a write torn at any point leaves the
 * previous copy in charge.
 *
 * Flash access goes through three hooks (also used by the host test):
 *   st_read(off, dst, n)   st_erase(off)   st_prog(off, src, n)
 */
#define ST_MAGIC 0x554C4546u                   /* "FELU" */
#define ST_SECTOR 4096u
#define ST_PAYLOAD_OFF 256u
#define ST_PAYLOAD_MAX (ST_SECTOR - ST_PAYLOAD_OFF)
#define ST_TAIL 256u                           /* a sector's last bytes, kept erased (see the flash map) */
#if TESSERA_MIDI_ONLY
#define ST_PROJ_SECTORS 12u                    /* Tessera MIDI: two more a copy, from the sound's idle storage (below):
                                                * an 8-track record outgrows ten */
#else
#define ST_PROJ_SECTORS 10u                    /* a project copy (Tessera's own format, docs/design/PROJECT_FORMAT.md) */
#endif
#define ST_PROJ_MAX ((ST_SECTOR - ST_TAIL - 32u) + (ST_PROJ_SECTORS - 1u) * (ST_SECTOR - ST_TAIL))   /* 38,368 B
                                                * (Tessera MIDI: 46,048) */

/* Flash map (Tessera, 2026-10-22: docs/design/PROJECT_FORMAT.md in tessera-notes): app area 0x4000..0x92FFF; project
 * copies (OBJ_PROJ0..3, ten sectors each, ST_PROJ_RUN) in 0x93000..0x9CFFF, 0xA0000..0xD7FFF and 0xEA000..0xF7FFF;
 * MIDI LEARN's maps 0x9D000..0x9EFFF (OBJ_LEARN: OBJ_TESSERA's until TSP1); FM6 patch bank copy A 0x9F000 (B 0xFE000);
 * native FM6 0xD8000..0xDBFFF;
 * user preset banks 0xDC000..0xDFFFF (upreset.c); OTA staging 0xE0000..0xE4FFF (0xE4000 the update-record sector);
 * preset extensions 0xE5000..0xE8FFF, 0xE9000, 0xFA000; 0xF8000..0xF9FFF and 0xFB000 free; settings 0xFC000..0xFDFFF;
 * 0xFF000 the device's key and MAC (never written).
 * The update loader (loader/ldr_core.c) reads the last 256 bytes of every sector from 0x93000 to 0xFC000 after an
 * update and erases a sector whose tail looks like an update record: a project sector keeps its tail (ST_TAIL) erased,
 * so music can never look like one.
 * Retired, their numbers kept and never loaded, saved or erased: the legacy single-pattern projects (OBJ_PROJECT0..3),
 * Melodee's bank projects (OBJ_BANK0..3: five base sectors at 0xA0000.. and two at 0xEA000..), the CZ-1 banks
 * (OBJ_CZBANK0..7, 0xC8000..) and the Prophet banks (OBJ_P5BANK0..4, 0x93000..): their sectors are the projects' now.
 * The projects have object numbers no firmware used before, so an old commit record left in one of their sectors
 * never validates as a project (st_head checks the type).
 * User samples are disabled: this area must never accept sample uploads. U33..U64 use E5000..E8FFF; owned FM6
 * U01..U32 reuse the old bank pair, U33..U64 use E9000/FA000. E0000..E4FFF remains reserved for OTA loader staging. */
enum { OBJ_SETTINGS, OBJ_PROJECT0, OBJ_UPRESET0 = OBJ_PROJECT0 + 4, OBJ_FM6BANK = OBJ_UPRESET0 + 2, OBJ_BANK0, OBJ_CZBANK0 = OBJ_BANK0 + 4, OBJ_UPRESET_EXT0 = OBJ_CZBANK0 + 8, OBJ_UPFM6_EXT = OBJ_UPRESET_EXT0 + 2, OBJ_NATIVEFM0, OBJ_P5BANK0 = OBJ_NATIVEFM0 + 2, OBJ_LEARN = OBJ_P5BANK0 + 5, OBJ_PROJ0, OBJ_TPL = OBJ_PROJ0 + 4,
#if TESSERA_MIDI_ONLY
       OBJ_COUNT = OBJ_TPL + 1 };                     /* (OBJ_TPL: the device templates, tpl.c; the flash map below) */
#else
       OBJ_COUNT = OBJ_TPL };
#endif
#define OBJ_SLOT(slot) (OBJ_PROJ0 + ((slot) & 3u))   /* a project slot's object */
#if TESSERA_MIDI_ONLY
/* Tessera MIDI (2026-11-28, Theo): no sound, so the sound's storage is idle: the native FM6 voices (0xD8000..0xDBFFF),
 * the user preset banks (0xDC000..0xDFFFF), the preset extensions (0xE5000..0xE8FFF), the owned FM6 U33..U64 pair
 * (0xE9000, 0xFA000) and the FM6 patch bank's copy A (0x9F000) never load, save or erase here (st_gone), and the
 * projects take sixteen of them, two a copy, plus the free 0xF8000..0xF9FFF (slot D's B copy: its run grows). All
 * inside FL_STORE_OK and the update loader's scan, each project sector's tail kept erased as before. The first ten
 * sectors of every copy are the standard build's, so a record of ten sectors or fewer reads the same in either build;
 * a longer one is too long for the standard build (st_head: len > ST_PROJ_MAX), its slot empty there. Going back to
 * the standard build, the presets kept in those sectors are gone once a long project was saved over them.
 * The device templates (OBJ_TPL, tpl.c) take the one sector still idle, the owned FM6 U33..U64's B copy 0xFA000: one
 * sector for both copies, so a save rewrites it in place (st_save alternates the header's copy number; st_head reads
 * the one whose number the header holds). A save cut off by power loss loses the templates (the editor sends them
 * again), never a project. Back in the standard build, that copy's header names another object: copy A is used. */
#define ST_PROJ_RUNS 3u
static const struct { uint32_t at; uint8_t n; } ST_PROJ_RUN[8][ST_PROJ_RUNS] = {
    {{0xA0000u, 10}, {0xD8000u, 2}, {0, 0}}, {{0xAA000u, 10}, {0xDA000u, 2}, {0, 0}},   /* slot A (+ native FM6) */
    {{0xB4000u, 10}, {0xDC000u, 2}, {0, 0}}, {{0xBE000u, 10}, {0xDE000u, 2}, {0, 0}},   /* slot B (+ user presets) */
    {{0xC8000u, 10}, {0xE5000u, 2}, {0, 0}}, {{0xEA000u, 10}, {0xE7000u, 2}, {0, 0}},   /* slot C (+ preset ext.) */
    {{0x93000u, 10}, {0x9F000u, 1}, {0xE9000u, 1}},                                     /* slot D, A copy */
    {{0xD2000u, 6}, {0xF4000u, 6}, {0, 0}},                                             /* slot D, B copy: + the free
                                                                                         * 0xF8000..0xF9FFF */
};
#else
#define ST_PROJ_RUNS 2u
/* Each project copy (slot * 2 + copy): its ten sectors as up to two runs of consecutive sectors */
static const struct { uint32_t at; uint8_t n; } ST_PROJ_RUN[8][ST_PROJ_RUNS] = {
    {{0xA0000u, 10}, {0, 0}}, {{0xAA000u, 10}, {0, 0}},   /* slot A: Melodee's bank projects' base sectors */
    {{0xB4000u, 10}, {0, 0}}, {{0xBE000u, 10}, {0, 0}},   /* slot B */
    {{0xC8000u, 10}, {0, 0}}, {{0xEA000u, 10}, {0, 0}},   /* slot C: the CZ-1 banks', the old extensions */
    {{0x93000u, 10}, {0, 0}},                             /* slot D, A copy: the Prophet banks' */
    {{0xD2000u, 6}, {0xF4000u, 4}},                       /* slot D, B copy: the CZ-1 banks' rest, the extensions' */
};
#endif

typedef struct {
    uint32_t magic;
    uint16_t type, slot;
    uint32_t seq, len, crc, rsv[2];
    uint32_t hcrc;
} st_hdr_t;
_Static_assert(sizeof(st_hdr_t) == 32u, "storage commit record layout");

static int st_read(uint32_t off, void *dst, uint32_t n);
static int st_erase(uint32_t off);
static int st_prog(uint32_t off, const void *src, uint32_t n);

static uint32_t st_crc32(const void *p, uint32_t n)   /* zlib CRC-32, 4 bits per step */
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    const uint8_t *b = p;
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return ~c;
}

static int st_proj(uint32_t obj) { return obj >= OBJ_PROJ0 && obj < OBJ_PROJ0 + 4u; }
/* sector i (0..ST_PROJ_SECTORS - 1) of a project copy */
static uint32_t st_proj_sector(uint32_t obj, uint32_t copy, uint32_t i)
{
#if TESSERA_MIDI_ONLY
    uint32_t c = (obj - OBJ_PROJ0) * 2u + copy, r;
    for (r = 0; r + 1u < ST_PROJ_RUNS && i >= ST_PROJ_RUN[c][r].n; r++)
        i -= ST_PROJ_RUN[c][r].n;
    return ST_PROJ_RUN[c][r].at + i * ST_SECTOR;
#else
    uint32_t c = (obj - OBJ_PROJ0) * 2u + copy;
    return i < ST_PROJ_RUN[c][0].n ? ST_PROJ_RUN[c][0].at + i * ST_SECTOR : ST_PROJ_RUN[c][1].at + (i - ST_PROJ_RUN[c][0].n) * ST_SECTOR;
#endif
}
static uint32_t st_sector(uint32_t obj, uint32_t copy)  /* flash offset of copy A (0) / B (1): its first sector */
{
    if (st_proj(obj)) return st_proj_sector(obj, copy, 0);
    if (obj == OBJ_LEARN) return 0x9D000u + copy * ST_SECTOR;       /* the free pair below the FM6 patch bank */
#if TESSERA_MIDI_ONLY
    if (obj == OBJ_TPL) return 0xFA000u;                            /* one sector (the flash map, above) */
#endif
    if (obj >= OBJ_P5BANK0) return 0x93000u+(obj-OBJ_P5BANK0)*2u*ST_SECTOR+copy*ST_SECTOR;
    if (obj >= OBJ_NATIVEFM0) return 0xD8000u + (obj - OBJ_NATIVEFM0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj == OBJ_UPFM6_EXT) return copy ? 0xFA000u : 0xE9000u;
    if (obj >= OBJ_UPRESET_EXT0) return 0xE5000u + (obj - OBJ_UPRESET_EXT0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj >= OBJ_CZBANK0)
        return 0xC8000u + (obj - OBJ_CZBANK0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    if (obj >= OBJ_BANK0)
        return 0xA0000u + (obj - OBJ_BANK0) * 10u * ST_SECTOR + copy * 5u * ST_SECTOR;
    if (obj == OBJ_SETTINGS)
        return 0xFC000u + copy * ST_SECTOR;
    if (obj == OBJ_FM6BANK)
        return copy ? 0xFE000u : 0x9F000u;
    if (obj >= OBJ_UPRESET0)
        return 0xDC000u + (obj - OBJ_UPRESET0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    return 0x97000u + (obj - OBJ_PROJECT0) * 2u * ST_SECTOR + copy * ST_SECTOR;
}

/* New objects (presets' extensions, Tessera, the projects) start directly after the commit header, leaving the last
 * 256 bytes erased so the SPL/update loader cannot interpret musical data as OTA. */
static uint32_t st_payload_off(uint32_t obj) { return obj >= OBJ_UPRESET_EXT0 ? sizeof(st_hdr_t) : ST_PAYLOAD_OFF; }
static uint32_t st_capacity(uint32_t obj) { return st_proj(obj) ? ST_PROJ_MAX : obj >= OBJ_UPRESET_EXT0 ? ST_SECTOR - ST_TAIL - sizeof(st_hdr_t) : ST_PAYLOAD_MAX; }
static uint32_t st_sectors(uint32_t obj) { return st_proj(obj) ? ST_PROJ_SECTORS : 1u; }
/* payload byte off of a copy: its flash offset, *span the bytes from there to the end of that sector's payload. A
 * project's payload runs through its ten sectors, each but its tail; the first after the commit record */
static uint32_t st_address(uint32_t obj, uint32_t copy, uint32_t off, uint32_t *span)
{
    if (st_proj(obj)) {
        const uint32_t first = ST_SECTOR - ST_TAIL - sizeof(st_hdr_t), each = ST_SECTOR - ST_TAIL;
        if (off < first) {
            *span = first - off;
            return st_sector(obj, copy) + sizeof(st_hdr_t) + off;
        }
        off -= first;
        *span = each - off % each;
        return st_proj_sector(obj, copy, 1u + off / each) + off % each;
    }
    *span = st_capacity(obj) - off;
    return st_sector(obj, copy) + st_payload_off(obj) + off;
}
static int st_read_range(uint32_t obj, uint32_t copy, uint32_t off, void *dst, uint32_t n)
{
    if (obj >= OBJ_COUNT || copy > 1u || off > st_capacity(obj) || n > st_capacity(obj) - off) return -1;
    uint8_t *d = dst;
    while (n) {
        uint32_t span, addr = st_address(obj, copy, off, &span), k = n < span ? n : span;
        if (st_read(addr, d, k)) return -1;
        d += k; off += k; n -= k;
    }
    return 0;
}

static uint8_t st_buf[256] __attribute__((aligned(4)));

/* retired, their numbers reserved, never loaded, saved or erased: the legacy single-pattern projects, Melodee's bank
 * projects, the CZ-1 and Prophet banks (their sectors are the projects' now: the flash map, above) */
#if TESSERA_MIDI_ONLY
/* Tessera MIDI: the sound's objects, their sectors the projects' now (ST_PROJ_RUN): never loaded, saved or erased */
static int st_gone(uint32_t obj)
{
    return (obj >= OBJ_UPRESET0 && obj <= OBJ_FM6BANK) || (obj >= OBJ_UPRESET_EXT0 && obj < OBJ_NATIVEFM0 + 2u);
}
#else
#define st_gone(obj) 0
#endif
static int st_retired(uint32_t obj)
{
    return (obj >= OBJ_PROJECT0 && obj < OBJ_PROJECT0 + 4u) || (obj >= OBJ_BANK0 && obj < OBJ_CZBANK0 + 8u) ||
           (obj >= OBJ_P5BANK0 && obj < OBJ_P5BANK0 + 5u) || st_gone(obj);
}

static int st_head(uint32_t obj, uint32_t copy, st_hdr_t *h)   /* commit record valid: 0 */
{
    if (obj >= OBJ_COUNT || copy > 1u || st_retired(obj))
        return -1;
    if (st_read(st_sector(obj, copy), h, sizeof *h))
        return -1;
    if (h->magic != ST_MAGIC || h->type != obj || h->slot != copy || h->len > st_capacity(obj) ||
        h->hcrc != st_crc32(h, sizeof *h - 4u))
        return -1;
    return 0;
}

static int st_body(uint32_t obj, uint32_t copy, const st_hdr_t *h)   /* streaming CRC, bounded 256-byte scratch, valid: 0 */
{
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t off = 0; off < h->len; off += sizeof st_buf) {
        uint32_t n = h->len - off > sizeof st_buf ? sizeof st_buf : h->len - off;
        if (st_read_range(obj, copy, off, st_buf, n)) return -1;
        for (uint32_t i = 0; i < n; i++) {
            crc ^= st_buf[i];
            for (uint32_t j = 0; j < 8u; j++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc == h->crc ? 0 : -1;

}

/* the current copy: the newest valid sequence (A on a tie), -1 when
 * neither is valid. Headers first, so only the winner's payload is read (it
 * is verified); *h gets its header. */
static uint8_t st_older;   /* #609: bit k: slot k's newest committed copy failed its CRC, the older one is in use */
static void st_older_mark(uint32_t obj, int older)
{
    if (!st_proj(obj)) return;
    if (older) st_older |= (uint8_t)(1u << (obj - OBJ_PROJ0));
    else st_older &= (uint8_t)~(1u << (obj - OBJ_PROJ0));
}
static int st_current(uint32_t obj, st_hdr_t *h)
{
    st_hdr_t a, b;
    int va = st_head(obj, 0, &a) == 0, vb = st_head(obj, 1, &b) == 0, lost = 0;
    if (vb && (!va || (b.seq != a.seq && b.seq - a.seq < 0x80000000u))) {
        if (st_body(obj, 1, &b) == 0) {
            *h = b;
            st_older_mark(obj, 0);
            return 1;
        }
        vb = 0; lost = 1;                            /* (B was the newer one) */
    }
    if (va && st_body(obj, 0, &a) == 0) {
        *h = a;
        st_older_mark(obj, lost);
        return 0;
    }
    if (vb && st_body(obj, 1, &b) == 0) {           /* (A, the newer or a tie, failed its CRC) */
        *h = b;
        st_older_mark(obj, va);
        return 1;
    }
    return -1;
}

/* load the whole object into dst; returns its length, or -1 if it does not fit */
static int st_load(uint32_t obj, void *dst, uint32_t max)
{
    st_hdr_t h;
    int cur;
    if (obj >= OBJ_COUNT || st_gone(obj) || (cur = st_current(obj, &h)) < 0 || h.len > max) return -1;
    if (st_read_range(obj, (uint32_t)cur, 0, dst, h.len)) return -1;
    return (int)h.len;
}

#if TESSERA_MIDI_ONLY
/* n bytes at off of the object's current copy, its whole body checked first: 0 done (tpl.c reads one template) */
static int st_load_at(uint32_t obj, uint32_t off, void *dst, uint32_t n)
{
    st_hdr_t h;
    int cur;
    if (obj >= OBJ_COUNT || (cur = st_current(obj, &h)) < 0 || off > h.len || n > h.len - off) return -1;
    return st_read_range(obj, (uint32_t)cur, off, dst, n);
}

/* The official firmware's VM (its settings and the radio's calibration: a log after the magic 55 AA AA 55, at 0xE8000
 * on an FM-1, 0xE7000 a candidate; Melodee 1.6 ble/ble_vm.c, Optimist's MEMORY-MAP.md) lies under slot C's B copy, its
 * Bluetooth records (BTIF, 0xE9000) under slot D's A copy. Tessera never reads them; the official firmware does after
 * going back. So a copy of the VM's log is kept in the settings sectors' unused bytes 32..255 (after the commit record,
 * before the payload at ST_PAYLOAD_OFF; no firmware reads them): taken at boot while the VM is whole (st_vm_keep),
 * carried by every settings save (st_save), written back when the official firmware is installed (st_vm_put, ota.c).
 * The copy: "TVMC", the log's length (2 B), its area / 4 KiB (2 B), the log's CRC-32, then the log: the area's bytes
 * up to the log's end when they fit, else the magic and the four RF records 106, 107, 108, 187 as they were.
 * A record: [low byte of CRC-16/XMODEM of the data] [id 7:0] [id 11:8 | len 3:0 << 4] [len 11:4], the data; the log
 * ends at the first failing check; the last record of an id wins. */
#define VM_KEEP_AT 32u
#define VM_KEEP_HDR 12u
#define VM_KEEP_SIZE (ST_PAYLOAD_OFF - VM_KEEP_AT)                  /* 224 B */
#define VM_KEEP_MAX (VM_KEEP_SIZE - VM_KEEP_HDR)                    /* the log: 212 B */
#define VM_KEEP_MARK 0x434D5654u                                   /* "TVMC" */
static const uint16_t VM_ID[4] = {106, 107, 108, 187};
static const uint8_t VM_LEN[4] = {2, 7, 20, 68};

static uint32_t vm_crc16(const uint8_t *p, uint32_t n, uint32_t crc)   /* CRC-16/XMODEM (poly 0x1021, init 0) */
{
    while (n--) {
        crc ^= (uint32_t)*p++ << 8;
        for (uint32_t k = 0; k < 8u; k++) crc = (crc & 0x8000u ? (crc << 1) ^ 0x1021u : crc << 1) & 0xFFFFu;
    }
    return crc;
}
static uint32_t vm_rd32(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static void vm_wr32(uint8_t *b, uint32_t v) { b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24); }

/* the VM at area holds a whole RF set (the four records, 187's own CRC): the log's end, at[] each record's offset;
 * 0 not (st_buf: scratch) */
static uint32_t vm_scan(uint32_t area, uint32_t at[4])
{
    uint8_t h[4];
    uint32_t off = 4, have = 0, id, len, crc, k, n, i;
    if (st_read(area, h, 4) || vm_rd32(h) != 0x55AAAA55u)
        return 0;
    while (off + 4u <= ST_SECTOR && !st_read(area + off, h, 4)) {
        id = h[1] | (h[2] & 15u) << 8;
        len = (uint32_t)(h[2] >> 4) | (uint32_t)h[3] << 4;
        if (off + 4u + len > ST_SECTOR)
            break;
        for (crc = 0, k = 0; k < len; k += n) {
            n = len - k > sizeof st_buf ? sizeof st_buf : len - k;
            if (st_read(area + off + 4u + k, st_buf, n)) return 0;
            crc = vm_crc16(st_buf, n, crc);
        }
        if ((crc & 0xFFu) != h[0])
            break;
        for (i = 0; i < 4u && VM_ID[i] != id; i++)
            ;
        if (i < 4u) {
            have = len == VM_LEN[i] ? have | 1u << i : have & ~(1u << i);
            at[i] = off;
        }
        off += 4u + len;
    }
    if (have != 15u || st_read(area + at[3] + 4u, st_buf, 68) || vm_crc16(st_buf, 64, 0) != (st_buf[64] | (uint32_t)st_buf[65] << 8))
        return 0;
    return off;
}

/* the copy of the VM at area, built in st_buf: its size, 0 when that VM is not whole */
static uint32_t vm_copy(uint32_t area)
{
    uint32_t at[4], end = vm_scan(area, at), n = 4, i;
    uint8_t *d = st_buf + VM_KEEP_HDR;
    if (!end)
        return 0;
    if (end <= VM_KEEP_MAX) {
        if (st_read(area, d, n = end)) return 0;
    } else {
        vm_wr32(d, 0x55AAAA55u);
        for (i = 0; i < 4u; n += 4u + VM_LEN[i], i++)
            if (st_read(area + at[i], d + n, 4u + VM_LEN[i])) return 0;
    }
    vm_wr32(st_buf, VM_KEEP_MARK);
    vm_wr32(st_buf + 4, n | (area >> 12) << 16);
    vm_wr32(st_buf + 8, st_crc32(d, n));
    return VM_KEEP_HDR + n;
}

/* settings copy c's kept copy, read into st_buf: its size, 0 none (or damaged) */
static uint32_t vm_kept(uint32_t c)
{
    uint32_t n, area;
    if (st_read(st_sector(OBJ_SETTINGS, c) + VM_KEEP_AT, st_buf, VM_KEEP_SIZE) || vm_rd32(st_buf) != VM_KEEP_MARK)
        return 0;
    n = st_buf[4] | (uint32_t)st_buf[5] << 8;
    area = vm_rd32(st_buf + 4) >> 16 << 12;
    return n >= 8u && n <= VM_KEEP_MAX && (area == 0xE8000u || area == 0xE7000u) &&
           vm_rd32(st_buf + 8) == st_crc32(st_buf + VM_KEEP_HDR, n) ? VM_KEEP_HDR + n : 0;
}

/* at boot, after the settings load, before anything saves a project: the current settings copy keeps a copy (the
 * other copy's, else the VM's, if whole) in its bytes still erased; no erase, nothing else written. On a unit whose
 * VM is already gone there is nothing to keep */
static void st_vm_keep(void)
{
    st_hdr_t h;
    uint32_t n, i;
    int cur = st_current(OBJ_SETTINGS, &h);
    if (cur < 0 || vm_kept((uint32_t)cur))
        return;
    for (i = 0; i < VM_KEEP_SIZE && st_buf[i] == 0xFFu; i++)     /* (vm_kept read them) */
        ;
    if (i < VM_KEEP_SIZE)
        return;                                    /* not erased: the next settings save gives a clean copy */
    if ((n = vm_kept((uint32_t)cur ^ 1u)) || (n = vm_copy(0xE8000u)) || (n = vm_copy(0xE7000u)))
        st_prog(st_sector(OBJ_SETTINGS, (uint32_t)cur) + VM_KEEP_AT, st_buf, n);
}

/* the official firmware is being installed (ota.c, once the host confirmed): the kept VM back where it was taken
 * from, unless a whole VM is there. A long slot C record's B copy loses its last sector (its A copy stays).
 * -> 0 written or nothing to do */
static int st_vm_put(void)
{
    uint32_t at[4], n, area;
    int c;
    for (c = 0; c < 2 && !vm_kept((uint32_t)c); c++)
        ;
    if (c == 2)
        return 0;
    area = vm_rd32(st_buf + 4) >> 16 << 12;
    if (vm_scan(area, at) || !(n = vm_kept((uint32_t)c)))   /* (the scan used st_buf: read the copy again) */
        return 0;
    if (st_erase(area) || st_prog(area, st_buf + VM_KEEP_HDR, n - VM_KEEP_HDR))
        return -1;
    return vm_scan(area, at) ? 0 : -1;
}
#define OTA_VM_PUT() st_vm_put()
#endif

/* a committed record is there, whatever it holds (st_load: -1 for one too big for its buffer too) */
static int st_exists(uint32_t obj)
{
    st_hdr_t h;
    return obj < OBJ_COUNT && !st_retired(obj) && st_current(obj, &h) >= 0 && h.len != 0;
}

static int st_save(uint32_t obj, const void *src, uint32_t len)
{
    uint32_t seq, base, off;
    int cur, rc;
    st_hdr_t h;
    if (st_gone(obj))
        return 0;                                    /* (Tessera MIDI: a sound bank, from a backup made in the standard
                                                      * build, dropped: not an error, nothing written) */
    if (obj >= OBJ_COUNT || st_retired(obj) || len > st_capacity(obj))
        return -1;
    cur = st_current(obj, &h);
    seq = cur < 0 ? 0u : h.seq;
    base = st_sector(obj, cur == 0 ? 1u : 0u);       /* write the other copy */
    uint32_t crc = st_crc32(src, len), used = st_sectors(obj);
#if TESSERA_MIDI_ONLY
    if (st_proj(obj) && len > ST_SECTOR - ST_TAIL - sizeof h)   /* only the sectors the record takes: a short project
                                                     * in slot C / D leaves the official firmware's VM and BTIF alone */
        used = 2u + (len - (ST_SECTOR - ST_TAIL - sizeof h) - 1u) / (ST_SECTOR - ST_TAIL);
    else if (st_proj(obj))
        used = 1u;
#endif
    for (off = 0; off < used; off++)                     /* the copy's sectors, its first (the commit record's) first */
        if ((rc = st_erase(st_proj(obj) ? st_proj_sector(obj, cur == 0 ? 1u : 0u, off) : base)) != 0) return rc;
    for (off = 0; off < len;) {                         /* (a piece never runs past its sector's payload, span, or a page) */
        uint32_t span, addr = st_address(obj, cur == 0 ? 1u : 0u, off, &span);
        uint32_t n = len - off > sizeof st_buf ? sizeof st_buf : len - off;
        if (n > span) n = span;
        if (n > 256u - (addr & 0xFFu)) n = 256u - (addr & 0xFFu);
        memcpy(st_buf, (const uint8_t *)src + off, n);
        if ((rc = st_prog(addr, st_buf, n)) != 0) return rc;
        off += n;
    }
    h.magic = ST_MAGIC;
    h.type = (uint16_t)obj;
    h.slot = (uint16_t)(cur == 0 ? 1 : 0);
    h.seq = seq + 1u;
    h.len = len;
    h.crc = crc;
    h.rsv[0] = h.rsv[1] = 0xFFFFFFFFu;
    h.hcrc = st_crc32(&h, sizeof h - 4u);
#if TESSERA_MIDI_ONLY
    if (obj == OBJ_SETTINGS && cur >= 0 && (off = vm_kept((uint32_t)cur)) != 0 &&
        (rc = st_prog(base + VM_KEEP_AT, st_buf, off)) != 0)   /* the kept VM goes with the settings */
        return rc;
#endif
    if ((rc = st_prog(base, &h, sizeof h)) != 0)       /* the commit record, last */
        return rc;
    {   /* read back: a write-protected or failing part must not report SAVED */
        st_hdr_t chk;
        uint32_t c = cur == 0 ? 1u : 0u;
        if (st_head(obj, c, &chk) || memcmp(&chk, &h, sizeof h) || st_body(obj, c, &chk))
            return -7;
    }
    return 0;
}
