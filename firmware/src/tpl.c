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
#if MELODEE_FLASH
    if (st_save(OBJ_TPL, r, sizeof *r)) return 2;
#endif
    return 0;
}
#endif
