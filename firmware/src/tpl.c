/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's device templates (TESSERA_MIDI_ONLY), OXI-style (its "instrument definitions"): up to TPL_SLOTS named
 * sets of another instrument's controls, each up to TPL_PARAMS of them (a 6-letter name and a CC, a 14-bit CC or an
 * NRPN number), and the notes and channels of its drum pads (lanes 1..8, then X1..X4). The web editor builds them
 * (its library from midi.guide, or a user's .oxiindef or CSV file) and sends them by command 77 (editor_tpl.c). They
 * are the device's, not a project's: flash object OBJ_TPL (storage.c), "TPL1" and the TPL_SLOTS templates, read one
 * template at a time (st_load_at), so they take no RAM until used. Nothing else writes the object. */
#if TESSERA_MIDI_ONLY
#define TPL_SLOTS 8u
#define TPL_PARAMS 40u
#define TPL_PADS (TESS_DL_N + TESS_DX_N)            /* the drum lanes, then the extra pads X1..X4 */
#define TPL_NAME 8u                                 /* a template's name, 0-padded */
#define TPL_PNAME 6u                                /* a parameter's name, 0-padded */
#define TPL_MAGIC 0x314C5054u                       /* "TPL1" */
enum { TPL_CC, TPL_CC14, TPL_NRPN };                /* a parameter's message (tpl_param_t.msg bits 14..15) */
#define TPL_TYPE(msg) ((uint32_t)(msg) >> 14)
#define TPL_NUM(msg) ((uint32_t)(msg) & 0x3FFFu)    /* CC 0..127; CC14 its MSB's 0..31 (the LSB's: +32); NRPN 0..16383 */
typedef struct {
    char     name[TPL_PNAME];
    uint16_t msg;                                   /* type << 14 | number */
} tpl_param_t;
typedef struct {
    uint8_t     used, n;                            /* used: 1; n parameters */
    char        name[TPL_NAME];
    uint8_t     note[TPL_PADS];                     /* 0 leave the pad's (AUTO), else 1..127 */
    uint8_t     ch[TPL_PADS];                       /* 0 leave the pad's (the track's), else 1..16 */
    tpl_param_t p[TPL_PARAMS];
} tpl_t;
typedef struct {
    uint32_t magic;
    tpl_t    t[TPL_SLOTS];
} tpl_rec_t;
_Static_assert(sizeof(tpl_param_t) == 8u && sizeof(tpl_t) == 354u, "the device templates' record layout is stored");
#define TPL_AT(k) (4u + (uint32_t)(k) * (uint32_t)sizeof(tpl_t))   /* slot k's template in the record, after "TPL1" */
_Static_assert(sizeof(tpl_rec_t) == TPL_AT(TPL_SLOTS), "the device templates' record: the magic, then the slots, no gaps");
_Static_assert(TPL_PADS == 12u, "a template's pads: the drum lanes, then X1..X4");

#if MELODEE_FLASH
_Static_assert(sizeof(tpl_rec_t) <= TSP_MAX, "a templates record fits the project staging RAM (tpl_put)");
#else
static tpl_rec_t tpl_ram;                           /* host builds: the object in RAM */
#endif

/* a name of at most n bytes, 0-padded: printable as a track's name (tess_tname_ch), a..z upper-cased, at least one
 * letter, no leading space. In place; 1 good */
static int tpl_name_fix(char *s, uint32_t n)
{
    uint32_t i, end = 0;
    for (i = 0; i < n && s[i]; i++) {
        uint32_t c = (uint8_t)s[i];
        if (c >= 'a' && c <= 'z') s[i] = (char)(c -= 'a' - 'A');
        if (!tess_tname_ch(c) || (c == ' ' && !i)) return 0;
    }
    for (end = i; i < n; i++)
        if (s[i]) return 0;
    while (end && s[end - 1u] == ' ') s[--end] = 0;
    return end != 0u;
}

/* a template as the editor sent it: in range, names fixed (tpl_name_fix); 1 good */
static int tpl_ok(tpl_t *t)
{
    uint32_t i;
    if (t->used != 1u || t->n > TPL_PARAMS || !tpl_name_fix(t->name, TPL_NAME)) return 0;
    for (i = 0; i < TPL_PADS; i++)
        if (t->note[i] > 127u || t->ch[i] > 16u) return 0;
    for (i = 0; i < t->n; i++) {
        uint32_t ty = TPL_TYPE(t->p[i].msg), k = TPL_NUM(t->p[i].msg);
        if (!tpl_name_fix(t->p[i].name, TPL_PNAME) || ty > TPL_NRPN || (ty == TPL_CC && k > 127u) ||
            (ty == TPL_CC14 && k > 31u)) return 0;
    }
    for (; i < TPL_PARAMS; i++) {
        memset(t->p[i].name, 0, TPL_PNAME);
        t->p[i].msg = 0;
    }
    return 1;
}

static tpl_t tpl_buf;                               /* one template: the editor's PUT and GET, a track's pick */
/* each slot's name (all NUL: empty) and drum pads, in RAM: a track's TEMPLATE is read and set with the interrupts off,
 * never from flash */
static struct {
    char    name[TPL_NAME];
    uint8_t note[TPL_PADS], ch[TPL_PADS];
} tpl_cache[TPL_SLOTS];
static uint8_t tpl_cache_ok;                        /* tpl_cache is read: at boot, again at once after a PUT or ERASE */
static uint8_t tpl_sel[TESSERA_TRACKS];             /* the slot a track's TEMPLATE was turned to (not saved): its value
                                                     * while its name is no template's (an empty slot picked) */

/* template slot k -> *t: 0 there, -1 an empty slot (or none stored) */
static int tpl_get(uint32_t k, tpl_t *t)
{
    if (k >= TPL_SLOTS) return -1;
#if MELODEE_FLASH
    uint32_t magic = 0;
    if (st_load_at(OBJ_TPL, 0, &magic, sizeof magic) || magic != TPL_MAGIC ||
        st_load_at(OBJ_TPL, TPL_AT(k), t, sizeof *t))
        return -1;
#else
    if (tpl_ram.magic != TPL_MAGIC) return -1;
    *t = tpl_ram.t[k];
#endif
    return t->used == 1u && t->n <= TPL_PARAMS ? 0 : -1;
}

/* t -> template slot k (t 0: the slot emptied): 0 done, 1 a bad slot, 2 the write failed */
static int tpl_put(uint32_t k, const tpl_t *t)
{
    if (k >= TPL_SLOTS) return 1;
#if MELODEE_FLASH
    tpl_rec_t *r = (tpl_rec_t *)(void *)proj_wire_borrow();   /* (the record, then saved whole) */
    if (st_load(OBJ_TPL, r, sizeof *r) != (int)sizeof *r || r->magic != TPL_MAGIC) {
        memset(r, 0, sizeof *r);
        r->magic = TPL_MAGIC;
    }
#else
    tpl_rec_t *r = &tpl_ram;
    if (r->magic != TPL_MAGIC) {
        memset(r, 0, sizeof *r);
        r->magic = TPL_MAGIC;
    }
#endif
    if (t) r->t[k] = *t;
    else memset(&r->t[k], 0, sizeof r->t[k]);
    tpl_cache_ok = 0;
#if MELODEE_FLASH
    if (st_save(OBJ_TPL, r, sizeof *r)) return 2;
#endif
    return 0;
}

static void tpl_cache_read(void)                    /* each slot's name and pads into tpl_cache (boot, after a PUT) */
{
    uint32_t k;
#if MELODEE_FLASH
    tpl_rec_t *r = (tpl_rec_t *)(void *)proj_wire_borrow();   /* (the record read once, its CRC checked once) */
    int ok = st_load(OBJ_TPL, r, sizeof *r) == (int)sizeof *r && r->magic == TPL_MAGIC;
#else
    const tpl_rec_t *r = &tpl_ram;
    int ok = r->magic == TPL_MAGIC;
#endif
    for (k = 0; k < TPL_SLOTS; k++)
        if (!ok || r->t[k].used != 1u) memset(&tpl_cache[k], 0, sizeof tpl_cache[k]);
        else {
            memcpy(tpl_cache[k].name, r->t[k].name, TPL_NAME);
            memcpy(tpl_cache[k].note, r->t[k].note, TPL_PADS);
            memcpy(tpl_cache[k].ch, r->t[k].ch, TPL_PADS);
        }
    tpl_cache_ok = 1;
}
/* slot k's name (NUL padded, not NUL ended at 8), all NUL empty */
static const char *tpl_name(uint32_t k)
{
    if (!tpl_cache_ok) tpl_cache_read();            /* (host builds; the FM-1 reads it at boot and after a PUT) */
    return tpl_cache[k % TPL_SLOTS].name;
}

/* track tr's TEMPLATE: 0 NONE, else its slot + 1: the slot holding the name it keeps (tessera.tpl), else the slot it was
 * turned to (an empty one) */
static int32_t tpl_track(uint32_t tr)
{
    uint32_t k;
    if (tr >= TESSERA_TRACKS) return 0;
    if (tessera.tpl[tr][0])
        for (k = 0; k < TPL_SLOTS; k++)
            if (!memcmp(tpl_name(k), tessera.tpl[tr], TPL_NAME)) return (int32_t)k + 1;
    return tessera.tpl[tr][0] ? 0 : tpl_sel[tr];
}
/* track tr's TEMPLATE turned to v (0 NONE, else a slot + 1): it keeps the template's name, and the template's drum pads
 * go into its lanes' NOTE and CH, X1..X4's (a pad's 0: the lane's own kept). Projects keep the lanes' notes, so they
 * play the same on a device without the template */
static void tpl_track_set(uint32_t tr, uint32_t v)
{
    uint32_t i;
    if (tr >= TESSERA_TRACKS || v > TPL_SLOTS || (int32_t)v == tpl_track(tr)) return;
    tpl_sel[tr] = (uint8_t)v;
    memset(tessera.tpl[tr], 0, TPL_NAME);
    if (!v || !tpl_name(v - 1u)[0]) return;         /* (NONE, or an empty slot: no name) */
    memcpy(tessera.tpl[tr], tpl_cache[v - 1u].name, TPL_NAME);
    for (i = 0; i < TPL_PADS; i++) {
        uint8_t *note = i < TESS_DL_N ? &tessera.dl[tr][i].note : &tessera.dx[tr][i - TESS_DL_N].note;
        uint8_t *ch = i < TESS_DL_N ? &tessera.dl[tr][i].ch : &tessera.dx[tr][i - TESS_DL_N].ch;
        if (tpl_cache[v - 1u].note[i]) *note = tpl_cache[v - 1u].note[i];
        if (tpl_cache[v - 1u].ch[i]) *ch = tpl_cache[v - 1u].ch[i];
    }
}
static void tpl_tracks_loaded(void) { memset(tpl_sel, 0, sizeof tpl_sel); }   /* a project loaded: the names decide */
#endif
