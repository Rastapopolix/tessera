/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Tessera MIDI's device templates (TESSERA_MIDI_ONLY), OXI-style (its "instrument definitions"): up to TPL_SLOTS named
 * sets of another instrument's controls, each up to TPL_PARAMS of them (a 6-letter name and a CC, a 14-bit CC or an
 * NRPN number), and the notes and channels of its drum pads (lanes 1..8, then X1..X4). The web editor builds them
 * (its library from midi.guide, or a user's .oxiindef or CSV file) and sends them by command 77 (editor_tpl.c). They
 * are the device's, not a project's: flash object OBJ_TPL (storage.c), "TPL2" and the TPL_SLOTS templates (an older
 * "TPL1" record, templates without roles, is read too and written back as TPL2: tpl_rec_fix), read one
 * template at a time (st_load_at); RAM holds their names and drum pads (tpl_cache) and the one template being drawn
 * (tpl_buf). Nothing else writes the object. The types and what the rest calls: tpl.h */
#if TESSERA_MIDI_ONLY
typedef struct {
    uint32_t magic;
    tpl_t    t[TPL_SLOTS];
} tpl_rec_t;
#define TPL_AT(k) (4u + (uint32_t)(k) * (uint32_t)sizeof(tpl_t))   /* slot k's template in the record, after "TPL1" */
_Static_assert(sizeof(tpl_rec_t) == TPL_AT(TPL_SLOTS), "the device templates' record: the magic, then the slots, no gaps");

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

/* the record as loaded (len bytes at raw, room for a whole tpl_rec_t): a TPL2 one as it is, a TPL1 one (the templates
 * without roles, 354 B each) spread out to TPL2's places with no roles; 1 good */
static int tpl_rec_fix(uint8_t *raw, int len)
{
    uint32_t magic, k;
    if (len < 4) return 0;
    memcpy(&magic, raw, 4);
    if (magic == TPL_MAGIC) return len == (int)sizeof(tpl_rec_t);
    if (magic != TPL1_MAGIC || len != (int)(4u + TPL_SLOTS * TPL1_SIZE)) return 0;
    for (k = TPL_SLOTS; k-- > 0;) {                  /* (from the last: each moves up, over nothing still to move;
                                                     * byte by byte from its end: no memmove in libc.c) */
        uint8_t *to = raw + TPL_AT(k), *from = raw + 4u + k * TPL1_SIZE;
        for (uint32_t i = TPL1_SIZE; i-- > 0;) to[i] = from[i];
        memset(to + TPL1_SIZE, 0, TPL_ROLES);
    }
    magic = TPL_MAGIC;
    memcpy(raw, &magic, 4);
    return 1;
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
    for (i = 0; i < TPL_ROLES; i++)
        if (t->role[i] > t->n) return 0;
    for (; i < TPL_PARAMS; i++) {
        memset(t->p[i].name, 0, TPL_PNAME);
        t->p[i].msg = 0;
    }
    return 1;
}

static tpl_t tpl_buf;                               /* one template: the editor's PUT and GET, the MODS CC map's */
static uint8_t tpl_buf_at;                          /* the slot + 1 whose template tpl_buf holds for tpl_params, 0 none
                                                     * (the editor's command clears it) */
/* each slot's name (all NUL: empty) and drum pads, in RAM: a track's TEMPLATE is read and set with the interrupts off,
 * never from flash */
static struct {
    char    name[TPL_NAME];
    uint8_t note[TPL_PADS], ch[TPL_PADS];
    uint8_t home[4];                                /* HOME's knobs at their default: the CC (a 14-bit one's MSB), 0 none */
    uint8_t cut;                                    /* its CUTOFF as a CC, the same way (ENTRIES FADE CC CUTOFF), 0 none */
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
    if (st_load_at(OBJ_TPL, 0, &magic, sizeof magic)) return -1;
    if (magic == TPL1_MAGIC) {                      /* (an older record: no roles) */
        if (st_load_at(OBJ_TPL, 4u + k * TPL1_SIZE, t, TPL1_SIZE)) return -1;
        memset(t->role, 0, TPL_ROLES);
    } else if (magic != TPL_MAGIC || st_load_at(OBJ_TPL, TPL_AT(k), t, sizeof *t))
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
    tpl_rec_t *r = (tpl_rec_t *)(void *)proj_wire_borrow();   /* (the record, then saved whole: TPL2) */
    if (!tpl_rec_fix((uint8_t *)r, st_load(OBJ_TPL, r, sizeof *r))) {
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

/* the CC HOME's knob k takes from template t: its HOMEk control, else its CUTOFF, RESO, ATTACK, DECAY in turn (a knob
 * still without one: the template's next control, tpl_cache_read); a CC, or a 14-bit CC by its MSB (coarse, as a knob
 * set to that CC moves it); 0 none (an NRPN, CC 0 or past 119) */
static uint8_t tpl_cc_of(const tpl_t *t, uint32_t i) /* control i (1..n) as a CC, a 14-bit one by its MSB; 0 none (an
                                                         * NRPN, CC 0 or past 119) */
{
    uint32_t ty, cc;
    if (!i || i > t->n) return 0;
    ty = (uint32_t)t->p[i - 1u].msg >> 14;
    cc = t->p[i - 1u].msg & 0x3FFFu;
    return (uint8_t)(ty <= TPL_CC14 && cc >= 1u && cc <= 119u ? cc : 0u);
}
static uint8_t tpl_home_of(const tpl_t *t, uint32_t k)
{
    static const uint8_t ROLE[4] = {TPL_R_CUTOFF, TPL_R_RESO, TPL_R_ATTACK, TPL_R_DECAY};
    return tpl_cc_of(t, t->role[TPL_R_HOME1 + (k & 3u)] ? t->role[TPL_R_HOME1 + (k & 3u)] : t->role[ROLE[k & 3u]]);
}
static void tpl_cache_read(void)                    /* each slot's name, pads and HOME CCs into tpl_cache (boot, after a
                                                     * PUT) */
{
    uint32_t k;
#if MELODEE_FLASH
    tpl_rec_t *r = (tpl_rec_t *)(void *)proj_wire_borrow();   /* (the record read once, its CRC checked once) */
    int ok = tpl_rec_fix((uint8_t *)r, st_load(OBJ_TPL, r, sizeof *r));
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
            uint8_t *h = tpl_cache[k].home;
            uint32_t j, i, c;
            for (j = 0; j < 4u; j++) h[j] = tpl_home_of(&r->t[k], j);
            for (i = 1, j = 0; i <= r->t[k].n && j < 4u; i++) {   /* (a knob still without one: the template's
                                                     * controls in order, a CC not taken yet, no pedal switch 64..69) */
                while (j < 4u && h[j]) j++;
                c = tpl_cc_of(&r->t[k], i);
                if (j < 4u && c && (c < 64u || c > 69u) && c != h[0] && c != h[1] && c != h[2] && c != h[3])
                    h[j] = (uint8_t)c;
            }
            tpl_cache[k].cut = tpl_cc_of(&r->t[k], r->t[k].role[TPL_R_CUTOFF]);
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
/* slot k's template, kept in tpl_buf while it is the one asked for (the MODS CC map reads it as it draws, from the main
 * loop): 0 an empty slot */
static const tpl_t *tpl_params(uint32_t k)
{
    if (k >= TPL_SLOTS || !tpl_name(k)[0]) return 0;
    if (tpl_buf_at != k + 1u) {
        tpl_buf_at = 0;
        if (tpl_get(k, &tpl_buf)) return 0;
        tpl_buf_at = (uint8_t)(k + 1u);
    }
    return &tpl_buf;
}
/* the selected track's device template's control on CC cc (a plain CC, else a 14-bit CC's MSB; PROGRAM's DEVICE): its
 * name into b
 * (TPL_PNAME + 1 bytes), 1 there ("CUTOFF" in place of "CC74", as MODS shows it: ui_cords.c cu_tpl_name; params.c
 * calls it for HOME's knobs) */
static int tmk_tpl_name(char *b, uint32_t cc)
{
    int32_t v = tpl_track(song.sel % TESSERA_TRACKS);
    const tpl_t *t = v > 0 ? tpl_params((uint32_t)v - 1u) : 0;
    for (uint32_t ty = TPL_CC; ty <= TPL_CC14; ty++)    /* (a plain CC first; then a 14-bit one on that MSB, which the
                                                         * knob's CC moves coarsely: the Digitone's FLTRFR on CC 23) */
        for (uint32_t k = 0; t && k < t->n; k++)
            if (t->p[k].msg == (uint16_t)(ty << 14 | cc) && t->p[k].name[0]) {
                memcpy(b, t->p[k].name, TPL_PNAME);
                b[TPL_PNAME] = 0;
                return 1;
            }
    return 0;
}
/* the CC HOME's knob k takes on track tr while the knob is at its default (params.c tmk_what): 0 none (no template on
 * the track, or it gives none). From RAM: scene_tick asks it of every track */
static uint32_t tpl_home_cc(uint32_t tr, uint32_t k)
{
    int32_t v = tpl_track(tr);
    return v > 0 ? tpl_cache[v - 1].home[k & 3u] : 0u;
}
static uint32_t tpl_cut_cc(uint32_t tr)
{
    int32_t v = tpl_track(tr);
    return v > 0 && tpl_cache[v - 1].cut ? tpl_cache[v - 1].cut : 74u;
}
static void tpl_tracks_loaded(void) { memset(tpl_sel, 0, sizeof tpl_sel); }   /* a project loaded: the names decide */
/* track tr's device template's control for role (TPL_R_*): 0 no template, or none has that role */
static const tpl_param_t *tpl_role(uint32_t tr, uint32_t role)
{
    int32_t v = tpl_track(tr);
    const tpl_t *t = v > 0 && role < TPL_ROLES ? tpl_params((uint32_t)v - 1u) : 0;
    return t && t->role[role] && t->role[role] <= t->n ? &t->p[t->role[role] - 1u] : 0;
}
#if TESS_BREATH
/* MAKE BED (MODS > BREATH, OCT+ held: Bed, Amount, Style; docs: BREATHE 3b): turning Bed onto a track writes the mods
 * that make it breathe, onto the track's gear (its device template's LEVEL, CUTOFF and SEND controls; none: CC 7, CC
 * 74, no send), as ordinary mods in free slots; turning it to OFF, another track, or a new Amount or Style takes out
 * the ones it wrote first (a BREATH mod, or a KICK mod turning down, to one of those controls on that track). Each CC
 * mod sends on its own (cord.c cord_cc_tick: two onto one CC would fight), so DUB gives the level to the KICK pump and
 * the breath to the filter and the send:
 *              AMBIENT                     DUB
 *   LEVEL      BREATH, 100 - A .. 100 %    KICK, 100 % ducked A/2 on each kick
 *   CUTOFF     BREATH, A/2 around 50 %     BREATH, 3A/4 around 50 %
 *   SEND       BREATH, 0 .. A/4            BREATH, 0 .. A/2
 * Bed, Amount and Style are the sheet's only (not saved): the mods are the record, and the sheet reads Bed and Style
 * back from them (bed_read) */
enum { BED_LVL, BED_CUT, BED_SEND, BED_N };
static uint8_t bed_tr, bed_amt = 50, bed_dub;           /* the sheet's: 0 OFF, else the track + 1; Amount %; Style */
static struct { uint8_t ok[BED_N], ty[BED_N]; uint16_t n[BED_N]; } bed_to;   /* where each goes on the track bed_aim
                                                         * read (TPL_CC .. TPL_NRPN are CCT_CC .. CCT_NRPN) */
_Static_assert(TPL_CC == CCT_CC && TPL_CC14 == CCT_CC14 && TPL_NRPN == CCT_NRPN, "a template's message is a CC mod's TYPE");
static void bed_aim(uint32_t tr)
{
    static const uint8_t ROLE[BED_N] = {TPL_R_LEVEL, TPL_R_CUTOFF, TPL_R_SEND}, DEF[BED_N] = {7, 74, 0};
    for (uint32_t j = 0; j < BED_N; j++) {
        const tpl_param_t *p = tpl_role(tr, ROLE[j]);
        bed_to.ty[j] = (uint8_t)(p ? (uint32_t)p->msg >> 14 : CCT_CC);
        bed_to.n[j] = (uint16_t)(p ? p->msg & 0x3FFFu : DEF[j]);
        bed_to.ok[j] = (uint8_t)(p || DEF[j]);
    }
}
static int bed_mine(uint32_t i, uint32_t tr)            /* cords[i] one the bed wrote on track tr (bed_aim(tr) first): 1 */
{
    const cord_t *c = &cords[i];
    if (c->dst != CD_CC || c->dst_trk != tr || !(c->src == CS_BREATH || (c->src == CS_KICK && c->amount < 0))) return 0;
    for (uint32_t j = 0; j < BED_N; j++)
        if (bed_to.ok[j] && cord_cct[i] == bed_to.ty[j] && cord_cc_n14(i) == bed_to.n[j]) return 1;
    return 0;
}
static void bed_read(void)                              /* the sheet opened: Bed and Style from the mods there */
{
    uint32_t i, tr;
    bed_tr = 0;
    for (tr = 0; tr < TESSERA_TRACKS && !bed_tr; tr++) {
        bed_aim(tr);
        for (i = 0; i < CORD_LIVE; i++)
            if (bed_mine(i, tr)) {
                if (!bed_tr) bed_dub = 0;
                bed_tr = (uint8_t)(tr + 1u);
                if (cords[i].src == CS_KICK) bed_dub = 1;
            }
    }
}
static uint32_t bed_put(uint32_t was)                   /* the bed off track was (1..8; 0 none), then onto bed_tr: how
                                                         * many mods it wrote */
{
    static const cord_t none;
    int8_t row[BED_N][3];                               /* (source BREATH / KICK, AMOUNT, OFFSET) */
    uint32_t i, j, put = 0, tr, a = bed_amt;
    if (was) {
        bed_aim(was - 1u);
        for (i = 0; i < CORD_LIVE; i++)
            if (bed_mine(i, was - 1u)) {
                (void)cord_set(i, &none);
                cord_cct[i] = cord_cch[i] = cord_cnm[i] = 0;
                cord_cc_set(i, 1u);
            }
    }
    if (!bed_tr) return 0;
    tr = bed_tr - 1u;
    if (!tessera.bre_len) tessera.bre_len = 3;          /* (BREATH OFF: 16 bars, so it breathes) */
    bed_aim(tr);
    row[BED_LVL][0] = (int8_t)(bed_dub ? CS_KICK : CS_BREATH);
    row[BED_LVL][1] = (int8_t)(bed_dub ? -(int32_t)(a / 2u) : (int32_t)a);
    row[BED_LVL][2] = (int8_t)(bed_dub ? 100 : 100 - (int32_t)a);
    row[BED_CUT][0] = (int8_t)CS_BREATH;
    row[BED_CUT][1] = (int8_t)(bed_dub ? a * 3u / 4u : a / 2u);
    row[BED_CUT][2] = (int8_t)(50 - row[BED_CUT][1] / 2);
    row[BED_SEND][0] = (int8_t)CS_BREATH;
    row[BED_SEND][1] = (int8_t)(bed_dub ? a / 2u : a / 4u);
    row[BED_SEND][2] = 0;
    for (j = 0, i = 0; j < BED_N; j++) {
        cord_t c = {0};
        if (!bed_to.ok[j]) continue;
        while (i < CORD_LIVE && (cords[i].src || cords[i].dst || cords[i].amount || cords[i].offset)) i++;
        if (i >= CORD_LIVE) break;                      /* (no free mod left: what fits) */
        c.src = (uint8_t)row[j][0], c.dst = CD_CC, c.dst_trk = (uint8_t)tr, c.amount = row[j][1], c.offset = row[j][2];
        if (!cord_set(i, &c)) continue;
        cord_cct[i] = bed_to.ty[j], cord_cch[i] = 0;
        cord_cc_set14(i, bed_to.n[j]);
        cord_cc_sm[i] = -1;
        put++;
    }
    return put;
}
#endif
#endif
