/* SPDX-License-Identifier: GPL-3.0-only */
/* An engine's EDIT pages in sections (docs/design README "Sound pages, fast", mock/r7_sound_nav): FM6's Algo,
 * OP1 .. OP6 (the operator pages, once per operator: fm6_opsel), Pitch, LFO, Ctrl; Store last. PRESETS jumps a section (to the page last used in it), SELECT turns
 * the pages (on across the sections, as ever); the sections as tabs under the header, a section's pages as the
 * header's dots. EDIT pressed on an EDIT page: the map, a row a section, a tile a page (KNOB 1 across, KNOB 2 down,
 * OCT+ opens, OCT- or EDIT closes). EDIT held: the sections on the white keys (ui_layer.c).
 * Included by ui_draw.c */
#define SEC_MAX 16
#define SEC_TAB_H 16                                    /* the tabs: rows 18 .. 33 */
static const struct { const char *prefix, *name; } SEC_RULE[] = {   /* a page's section by its title (first match) */
    {"STORE", "Store"}, {"ALGO", "Algo"}, {"PITCH", "Pitch"}, {"FM LFO", "LFO"}, {"FM ", "Ctrl"}, {"OP", "Env"},
    {"DRUM", "Drum"}, {"LANES", "Lanes"}, {"VOICE", "Voice"}, {"EDIT", "Sound"},
#if MELODEE_PHASE
    {"DC", "Env"}, {"PTCH", "Env"}, {"ENV L", "Env"},   /* PHASE's EG SPLIT pages */
#endif
};
static const char *const SEC_OP[6] = {"OP1", "OP2", "OP3", "OP4", "OP5", "OP6"};
static struct {
    uint8_t n, eng, e7, ok;
    const char *name[SEC_MAX];
    uint8_t first[SEC_MAX], op[SEC_MAX], last[SEC_MAX];   /* op: an operator's (+1), 0 none; last: its page last used */
} sec;
static struct { uint8_t on, row, col; uint32_t sig; } smap;   /* the map: open, its cursor */
static int sec_map_on(void) { return smap.on; }

static const char *sec_rule(uint32_t i, uint32_t *plen)   /* page i's section name, the prefix it matched */
{
    uint32_t r;
    for (r = 0; r < NELEM(SEC_RULE); r++) {
        uint32_t n = str_len(SEC_RULE[r].prefix);
        if (str_prefix(PAGES[i].title, SEC_RULE[r].prefix)) {
            if (plen) *plen = n;
            return SEC_RULE[r].name;
        }
    }
    if (plen) *plen = 0;
    return "Sound";
}
static int sec_store(const char *n) { return str_eq(n, "Store") || str_eq(n, "Tools"); }
static void menu_words(char *d, const char *s, uint32_t n);   /* ui_menu.c */
/* the sections of the selected track's engine (rebuilt when the engine changes): in page order, Store and Tools last */
static void sec_build(void)
{
    uint32_t i, k, pass;
    uint8_t e = (uint8_t)TSEL->eng_req, e7 = (uint8_t)TSEL->p[P_E7];
    if (sec.ok && sec.eng == e && sec.e7 == e7)
        return;
    memset(&sec, 0, sizeof sec);
    sec.eng = e;
    sec.e7 = e7;
    sec.ok = 1;
    for (pass = 0; pass < 2u; pass++)
        for (i = 0; i < NPAGES; i++) {
            const char *nm;
            if (PAGES[i].fam != FAM_EDIT || !page_visible(i))
                continue;
            if (PAGES[i].scope == SC_FMOP) {            /* the operators: a section each, on their first page */
                if (pass || (sec.n && sec.op[sec.n - 1u]))
                    continue;
                for (k = 0; k < 6u && sec.n < SEC_MAX; k++) {
                    sec.name[sec.n] = SEC_OP[k];
                    sec.first[sec.n] = (uint8_t)i;
                    sec.op[sec.n++] = (uint8_t)(k + 1u);
                }
                continue;
            }
            nm = sec_rule(i, 0);
            if (sec_store(nm) != (int)pass)
                continue;
            for (k = 0; k < sec.n && !str_eq(sec.name[k], nm); k++)
                ;
            if (k == sec.n && sec.n < SEC_MAX) {
                sec.name[sec.n] = nm;
                sec.first[sec.n] = (uint8_t)i;
                sec.op[sec.n++] = 0;
            }
        }
    for (k = 0; k < sec.n; k++)
        sec.last[k] = sec.first[k];
}
static uint32_t sec_of(uint32_t i)                      /* page i's section (an operator page: fm6_opsel's) */
{
    uint32_t k;
    const char *nm;
    sec_build();
    if (PAGES[i].scope == SC_FMOP) {
        for (k = 0; k < sec.n && sec.op[k] != fm6_opsel % 6u + 1u; k++)
            ;
        return k < sec.n ? k : 0u;
    }
    nm = sec_rule(i, 0);
    for (k = 0; k < sec.n && !str_eq(sec.name[k], nm); k++)
        ;
    return k < sec.n ? k : 0u;
}
/* sections to show: an EDIT page of an engine with more than one */
static int sec_on(void)
{
    if (ui.home || cur_page()->fam != FAM_EDIT)
        return 0;
    sec_build();
    return sec.n > 1u;
}
static void sec_go(uint32_t k)                          /* to section k: the page last used in it */
{
    uint32_t p;
    sec_build();
    if (k >= sec.n)
        return;
    p = sec.last[k];
    if (PAGES[p].fam != FAM_EDIT || !page_visible(p))
        p = sec.first[k];
    if (sec.op[k])
        fm6_opsel = (uint8_t)(sec.op[k] - 1u);
    ui.home = 0;
    ui.page = (uint8_t)p;
    ui.fam_last[FAM_EDIT] = ui.page;
    page_entered();
    ui.via = FAM_EDIT;                                  /* (an operator's EG pages: EDIT's here, ui.c page_scroll) */
}
static void sec_note(void)                              /* the page shown: the last used in its section */
{
    if (sec_on())
        sec.last[sec_of(ui.page)] = ui.page;
}
static void sec_turn(int32_t s)                         /* PRESETS on an EDIT page: the next / previous section */
{
    uint32_t k = sec_of(ui.page);
    sec_note();
    sec_go((uint32_t)clamp((int32_t)k + (s > 0 ? 1 : -1), 0, (int32_t)sec.n - 1));
}
/* page i's name without its engine's prefix, in capitals ("P5 FLT ENV" -> "FLT ENV", "FM LFO 2" -> "LFO 2", "C1 PIT
 * R1-4" -> "R1-4"; EDIT 1 / 2: the engine's page titles, "OSC") */
static void sec_chip(uint32_t i, char *b, uint32_t n)
{
    static const char *const STRIP[] = {"P5 ", "FM ", "CZ1 ", "CZ2 ", "CZ ", "C1 PIT ", "C1 WAV ", "C1 AMP ", "C2 PIT ",
                                        "C2 WAV ", "C2 AMP "};
    const char *t = PAGES[i].title;
    uint32_t k;
    if (PAGES[i].scope == SC_ENGINE) {
        str_cpy(b, ENGINES[eng_idx(TSEL->eng_req)]->page_title[PAGES[i].id[0] != P_E0], n);
        return;
    }
    for (k = 0; k < NELEM(STRIP); k++)
        if (str_prefix(t, STRIP[k]) && t[str_len(STRIP[k])]) {
            t += str_len(STRIP[k]);
            break;
        }
    str_cpy(b, t, n);
}
static void sec_short(uint32_t i, char *b, uint32_t n)   /* .. in words ("Flt env", "LFO 2") */
{
    char c[24];
    sec_chip(i, c, sizeof c);
    menu_words(b, c, n);
}

/* ---------------------------------------------------------- the map --- */
static uint32_t smap_pages(uint32_t r, uint8_t *pg)     /* section r's pages (an operator's: the operator pages) */
{
    uint32_t i, n = 0;
    for (i = 0; i < NPAGES && n < 8u; i++) {
        if (PAGES[i].fam != FAM_EDIT || !page_visible(i))
            continue;
        if (sec.op[r] ? PAGES[i].scope == SC_FMOP : PAGES[i].scope != SC_FMOP && str_eq(sec_rule(i, 0), sec.name[r]))
            pg[n++] = (uint8_t)i;
    }
    return n;
}
static void smap_open(void)
{
    uint8_t pg[8];
    uint32_t n, c;
    sec_build();
    sec_note();                                         /* (Mono draws no tabs: the page shown noted here) */
    smap.on = 1;
    smap.row = (uint8_t)sec_of(ui.page);
    n = smap_pages(smap.row, pg);
    for (c = 0; c < n && pg[c] != ui.page; c++)
        ;
    smap.col = (uint8_t)(c < n ? c : 0u);
    ui.force = 1;
}
static void smap_close(void)
{
    smap.on = 0;
    ui.force = 1;
}
/* KNOB 1 across, KNOB 2 down; OCT+ opens the page, OCT- closes (oct: bit 0 OCT-, bit 1 OCT+) */
static void smap_input(int32_t k1, int32_t k2, uint32_t oct)
{
    uint8_t pg[8];
    uint32_t n, c;
    if (k2)
        smap.row = (uint8_t)clamp((int32_t)smap.row + k2, 0, (int32_t)sec.n - 1);   /* (a detent a row: none lost) */
    n = smap_pages(smap.row, pg);
    if (k2) {                                           /* a new row: on the page last used in it (an OP row's tiles
                                                         * have no names; the column of the row before was a guess) */
        for (c = 0; c < n && pg[c] != sec.last[smap.row]; c++)
            ;
        smap.col = (uint8_t)(c < n ? c : 0u);
    }
    if (k1)
        smap.col = (uint8_t)clamp((int32_t)smap.col + k1, 0, (int32_t)n - 1);
    if (smap.col >= n)
        smap.col = (uint8_t)(n ? n - 1u : 0u);
    if (oct & 1u) {
        smap_close();
    } else if ((oct & 2u) && n) {
        if (sec.op[smap.row])
            fm6_opsel = (uint8_t)(sec.op[smap.row] - 1u);
        ui.home = 0;
        ui.page = pg[smap.col];
        ui.fam_last[FAM_EDIT] = ui.page;
        page_entered();
        ui.via = FAM_EDIT;
        smap_close();
        drill_to = 1;                                   /* (OCT- there: back to the map) */
        drill_pg = ui.page;
    }
}
/* a row a section (its name), a tile a page; the cursor lifted, outlined; the page open a dot in its tile */
static void smap_draw(void)
{
    uint32_t sig, cur = sec_of(ui.page);
    if (ui.force)
        lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    draw_head();
    sec_build();
    sig = smap.row * 7u + smap.col * 131u + sec.eng * 1031u + ux.gen * 977u + ux.pal * 31u + ui.page * 40503u;
    if (!ui.force && sig == smap.sig)
        return;
    smap.sig = sig;
    mo_smap(cur);
}
