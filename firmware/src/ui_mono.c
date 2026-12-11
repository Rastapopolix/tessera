/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* The Mono look (MELODEE_LOOK 1, a build of its own; tessera-notes/docs/design/MONO_UI.md): Monomachine and Squares &
 * Circles' face. The screen as 120 x 120 cells of 2 x 2 pixels, one ink on the palette's background, a 5 x 7 font. Header 0..9 (the page,
 * the engine, the four tracks as dots), the four knobs as dials 11..49, the picture 51..108, the footer's line 109 and
 * page tabs 111..119 (a clear row between them). Step 1, the prototype: every knob page (draw_page's own branch) gets the header, the dials and the
 * footer; GEN, PATTERN and LFO their pictures, the other pictures a stand-in. Stage, lists, popups, the browser and
 * the other screens of their own keep the detailed look for now. The knobs' labels and values come from
 * draw_columns as ever: draw_column hands them here (mo_capture) while a Mono page is drawn. The page is drawn whole
 * in two 240 x 120 canvases when anything on it changes (mo_sig); cv_blit sends only the rows that differ.
 * Included by ui_draw.c */
#define MO_BG T_BG                                      /* one ink: the palette's (NIGHT: white on black, DAY the reverse) */
#define MO_INK T_TEXT
#define MO_DIM T_MID
#define MO_HOT T_ACCENT                                 /* the value turning, the row picked: the ink (MOSAIC: white) */
#define MO_TRK(k) T_TRK(k)                              /* track k where the four show together: the ink (MOSAIC: its own) */
static uint16_t mo_tdim(uint32_t k) { return ux_mix(T_BG, T_TRK(k), UI_MID_PCT); }   /* .. dim (one ink: MO_DIM) */
#define MO_PY0 52                                       /* the picture's rows: MO_PY0 .. MO_PY1 - 1 */
#define MO_PY1 109
#ifndef MO_HOOK_PLACE
#define MO_HOOK_PLACE(s) ((void)0)                      /* a header drew the page's place (tests/ui_render.c) */
#endif
#ifndef MO_HOOK_BATT
#define MO_HOOK_BATT() ((void)0)                        /* a header drew the battery (tests/ui_render.c) */
#endif
#ifndef MO_HOOK_CUT
#define MO_HOOK_CUT(full, shown) ((void)0)              /* a header cut a title or a chip (tests/ui_render.c) */
#endif
#ifndef MO_HOOK_PIC
#define MO_HOOK_PIC(on) ((void)0)                       /* the picture is being drawn (tests/ui_render.c) */
#endif
#ifndef MO_HOOK_TEXT
#define MO_HOOK_TEXT(s, x, y) ((void)0)                 /* a text drawn at x, y (tests/ui_render.c) */
#endif

static const int8_t MO_SIN[64] = {0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126, 127, 126, 125, 122, 117, 112, 106, 98, 90, 81, 71, 60, 49, 37, 25, 12, 0, -12, -25, -37, -49, -60, -71, -81, -90, -98, -106, -112, -117, -122, -125, -126, -127, -126, -125, -122, -117, -112, -106, -98, -90, -81, -71, -60, -49, -37, -25, -12};

static struct {
    char label[TESSERA_MIDI_ONLY || MELODEE_EXT ? 13 : 8], val[12], unit[8];   /* (13: the large readout's whole label,
                                                         * OCT MODE not OCT MOD; the FM-1 Synth keeps 8) */
    int32_t ratio;                                      /* 0..1000, -1: a list value (boxed, no dial) */
    uint8_t used, dim, hot;
    uint8_t wait;                                       /* ROLL: a seed waits for the bar line (tessera.roll; mo_wait) */
    int16_t live;                                       /* the mods' mark, 1..1001 (draw_column's live + 1); 0 none */
} mo_col[4];
static uint32_t mo_sig;

static void mo_capture(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc, int32_t ratio,
                       int hot)
{
    if (c >= 4u || (!label[0] && !val[0]))
        return;
    str_cpy(mo_col[c].label, label, sizeof mo_col[c].label);
    str_cpy(mo_col[c].val, val, sizeof mo_col[c].val);
    str_cpy(mo_col[c].unit, str_eq(unit, label) ? "" : unit, sizeof mo_col[c].unit);
    mo_col[c].ratio = ratio > 1000 ? 1000 : ratio;
    mo_col[c].used = 1;
    mo_col[c].dim = vc == T_DIM;
    mo_col[c].hot = (uint8_t)hot;
}
static void mo_wait(uint32_t c) { if (c < 4u) mo_col[c].wait = 1; }
/* the mods on column c's parameter move it to live (0..1000) now: a mark beside its dial (draw_column, cord_moves;
 * Theo 2026-11-17: the detailed look's live marks, which Mono dropped). In mo_col, so mo_signature redraws it */
static void mo_live(uint32_t c, int32_t live) { if (c < 4u && live >= 0) mo_col[c].live = (int16_t)(live > 1000 ? 1001 : live + 1); }
#if TESS_HAS_POINTER
/* column c's zone (mo_cols): its knob's, the column's whole height; a key's box (OCT+, OCT-): that key */
static void mo_uz_col(uint32_t c, int key, const char *shown, int32_t x, int32_t w)
{
    char v[24];
    str_cpy(v, mo_col[c].val, sizeof v);
    if (mo_col[c].unit[0] && str_len(v) + str_len(mo_col[c].unit) < sizeof v)
        str_cpy(v + str_len(v), mo_col[c].unit, sizeof v - str_len(v));
    if (key && (str_eq(shown, "OCT+") || str_eq(shown, "OCT-")))
        uz_add(UZ_G_COLS, UZ_KEY, x, 21, w, 15, -1, -1, str_eq(shown, "OCT+") ? B_OCTUP : B_OCTDN, mo_col[c].label, shown);
    else if (!key) {                                  /* (the column, wider where its value's box is: the mouse's
                                                         * outline round both, never across the box) */
        int32_t x0 = x - 1 < (int32_t)c * 30 ? x - 1 : (int32_t)c * 30, x1 = x + w + 1 > (int32_t)c * 30 + 30 ? x + w + 1 : (int32_t)c * 30 + 30;
        x0 = x0 < 0 ? 0 : x0, x1 = x1 > 120 ? 120 : x1;
        uz_add(UZ_G_COLS, UZ_KNOB, x0, 10, x1 - x0, 41, EN_K1 + (int32_t)c, -1, 0, mo_col[c].label, v);
    }
}
#endif

/* ---- drawing in cells (2 x 2 pixels; cv_oy picks the canvas's half) ---- */
static void mo_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (w > 0 && h > 0)
        cv_rect(x * 2, y * 2, w * 2, h * 2, c);
}
static void mo_px(int32_t x, int32_t y, uint16_t c) { mo_fill(x, y, 1, 1, c); }
static void mo_hl(int32_t x, int32_t y, int32_t w, uint16_t c) { mo_fill(x, y, w, 1, c); }
static void mo_vl(int32_t x, int32_t y, int32_t h, uint16_t c) { mo_fill(x, y, 1, h, c); }
static void mo_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* an outline */
{
    mo_hl(x, y, w, c);
    mo_hl(x, y + h - 1, w, c);
    mo_vl(x, y, h, c);
    mo_vl(x + w - 1, y, h, c);
}
static void mo_dash(int32_t x, int32_t y, int32_t w, uint16_t c)
{
    for (int32_t i = 0; i < w; i += 2)
        mo_px(x + i, y, c);
}
static void mo_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0, sx = x0 < x1 ? 1 : -1,
            sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        int32_t e2 = 2 * e;
        mo_px(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) e += dy, x0 += sx;
        if (e2 <= dx) e += dx, y0 += sy;
    }
}
static void mo_circ(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    int32_t x = r, y = 0, e = 1 - r;
    while (x >= y) {
        mo_px(cx + x, cy + y, c); mo_px(cx + y, cy + x, c); mo_px(cx - y, cy + x, c); mo_px(cx - x, cy + y, c);
        mo_px(cx - x, cy - y, c); mo_px(cx - y, cy - x, c); mo_px(cx + y, cy - x, c); mo_px(cx + x, cy - y, c);
        y++;
        if (e < 0) e += 2 * y + 1;
        else x--, e += 2 * (y - x) + 1;
    }
}
static void mo_disc(int32_t cx, int32_t cy, int32_t r, uint16_t c)
{
    for (int32_t y = -r; y <= r; y++) {
        int32_t w = 0;
        while ((w + 1) * (w + 1) + y * y <= r * r + r)
            w++;
        mo_hl(cx - w, cy + y, 2 * w + 1, c);
    }
}
/* sine of a (256 a turn), x 127 */
static int32_t mo_sin(int32_t a)
{
    uint32_t i = ((uint32_t)a & 255u) >> 2, f = (uint32_t)a & 3u;
    return (MO_SIN[i] * (int32_t)(4u - f) + MO_SIN[(i + 1u) & 63u] * (int32_t)f) / 4;
}
static int32_t mo_cos(int32_t a) { return mo_sin(a + 64); }

#if TESS_HAS_POINTER
/* Smalti's own BACK, OK and SHIFT buttons (tess_core_key_words, uz_key_words): what the screen says of OCT- and OCT+
 * names them, as drawn (the pages' strings stay the FM-1's). OCT- held (or "Hold OCT-") is SHIFT, "OCT- BACK" and
 * "BACK (OCT-)" BACK once, any other OCT- BACK, OCT+ OK. mo_tw measures what mo_text_s draws */
static int mo_kw_at(const char *s, const char *t)   /* s begins with t */
{
    while (*t)
        if (*s++ != *t++)
            return 0;
    return 1;
}
static const char *mo_kw(const char *s)
{
    static char b[200];
    uint32_t i = 0, o = 0, n;
    if (!uz_key_words || !s)
        return s;
    for (n = 0; s[n] && !(s[n] == 'O' && s[n + 1] == 'C' && s[n + 2] == 'T'); n++) {}
    if (!s[n] || str_len(s) >= sizeof b)
        return s;
    while (s[i] && o + 6u < sizeof b) {
        const char *w = 0;
        uint32_t skip = 0;
        if (s[i] == 'O' && s[i + 1] == 'C' && s[i + 2] == 'T' && (s[i + 3] == '-' || s[i + 3] == '+')) {
            skip = 4;
            if (s[i + 3] == '+') {
                w = "OK";
            } else if (mo_kw_at(s + i + 4, " held") || mo_kw_at(s + i + 4, " HELD")) {
                w = "SHIFT", skip = 9;
            } else if (i >= 5 && (mo_kw_at(s + i - 5, "Hold ") || mo_kw_at(s + i - 5, "hold ") ||
                                  mo_kw_at(s + i - 5, "HOLD "))) {
                w = "SHIFT";
            } else if (mo_kw_at(s + i + 4, " BACK") || mo_kw_at(s + i + 4, " back")) {
                w = "BACK", skip = 9;
            } else if (i >= 6 && mo_kw_at(s + i - 6, "BACK (") && s[i + 4] == ')') {
                o = o >= 6u ? o - 6u : 0u, w = "BACK", skip = 5;   /* ("BACK (OCT-)": the BACK already written) */
            } else {
                w = "BACK";
            }
        }
        if (!w) {
            b[o++] = s[i++];
            continue;
        }
        while (*w && o + 1u < sizeof b)
            b[o++] = *w++;
        i += skip;
    }
    b[o] = 0;
    return b;
}
#else
#define mo_kw(s) (s)
#endif
static int32_t mo_tw(const char *s) { int32_t n = (int32_t)str_len(mo_kw(s)); return n ? n * 6 - 1 : 0; }
/* sc: cells a font pixel. MENU > TEXT BOLD: at sc 1 each lit cell 3 px wide, a pixel into its right neighbour (a
 * glyph has no 1-cell gap to close; between letters the gap is 1 px) */
static int32_t mo_text_s(const char *s, int32_t x, int32_t y, int32_t sc, uint16_t c)
{
    int32_t w = sc * 2 + (sc == 1 && TEXT_IDLE(TEXT_IDLE_BOLD));
    s = mo_kw(s);
    MO_HOOK_TEXT(s, x, y);
    for (; *s; s++, x += 6 * sc) {
        uint32_t ch = mono_ch((uint8_t)*s), r, b;
        for (r = 0; r < 7u; r++)
            for (b = 0; b < 5u; b++)
                if (MO_FONT[ch - 32u][r] & (16u >> b))
                    cv_rect((x + (int32_t)b * sc) * 2, (y + (int32_t)r * sc) * 2, w, sc * 2, c);
    }
    return x;
}
static int32_t mo_text(const char *s, int32_t x, int32_t y, uint16_t c) { return mo_text_s(s, x, y, 1, c); }
/* dotted: each cell of the text (sc cells a font pixel) one screen pixel, as the header's line is dotted for what is not
 * there yet (ROLL's seed waiting for the bar line) */
static void mo_text_dot(const char *s, int32_t x, int32_t y, int32_t sc, uint16_t c)
{
    for (; *s; s++, x += 6 * sc) {
        uint32_t ch = mono_ch((uint8_t)*s), r, b;
        int32_t i;
        for (r = 0; r < 7u; r++)
            for (b = 0; b < 5u; b++)
                if (MO_FONT[ch - 32u][r] & (16u >> b))
                    for (i = 0; i < sc * sc; i++)
                        cv_rect((x + (int32_t)b * sc + i % sc) * 2, (y + (int32_t)r * sc + i / sc) * 2, 1, 1, c);
    }
}
/* ROLL's seed waiting for the bar line (tessera.roll), "" none */
static void mo_wait_s(char *d, uint32_t i)
{
    d[0] = 0;
    if (mo_col[i].wait && song.sel < TESSERA_TRACKS && tessera.roll[song.sel])
        fmt_int(d, tessera.roll[song.sel]);
}
static void mo_textc(const char *s, int32_t cx, int32_t y, uint16_t c) { mo_text(s, cx - mo_tw(s) / 2, y, c); }
static void mo_textr(const char *s, int32_t rx, int32_t y, uint16_t c) { mo_text(s, rx - mo_tw(s), y, c); }
static void mo_invc(const char *s, int32_t x, int32_t y, uint16_t c)   /* on a filled box of colour c */
{
    mo_fill(x - 1, y - 1, mo_tw(s) + 2, 9, c);
    mo_text(s, x, y, MO_BG);
}
static void mo_inv(const char *s, int32_t x, int32_t y) { mo_invc(s, x, y, MO_INK); }   /* ink on a filled box */
static int mo_vowel(char c)
{
    c = c >= 'a' && c <= 'z' ? (char)(c - 32) : c;
    return c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U';
}
/* four letters at most: the spaces out (SNP A: SNPA); longer, the first letter and the consonants after it (EVERY:
 * EVRY, PULSE: PLS); fewer than three of those, the first four letters */
static void mo_abbr(char *d, const char *s)
{
    char w[16];
    uint32_t i, k = 0, n = 0;
    for (i = 0; s[i] && n < 15u; i++)
        if (s[i] != ' ' && s[i] != '.')
            w[n++] = s[i];
    w[n] = 0;
    if (n <= 4u) {
        str_cpy(d, w, 5);
        return;
    }
    d[k++] = w[0];
    for (i = 1; i < n && k < 4u; i++)
        if (!mo_vowel(w[i]))
            d[k++] = w[i];
    if (k < 3u)
        k = 4u, str_cpy(d, w, 5);
    d[k] = 0;
}
/* the page's name: an engine's EDIT pages by the engine's names (CHIP, FILTER), as the detailed header */
static const char *mo_title(const page_t *pg)
{
    const char *t = pg->scope == SC_ENGINE ? ENGINES[TSEL->eng_req % NENGINES]->page_title[pg->id[0] != P_E0] : 0;
    return t && t[0] ? t : pg->title;
}
static void mo_cut(char *d, const char *s, uint32_t n)   /* s's first n characters */
{
    uint32_t i;
    for (i = 0; i < n && s[i]; i++)
        d[i] = s[i];
    d[i] = 0;
}
/* a bar (MENU > KNOBS BAR): an outline 15 x 17 filled from its foot, v 0..1000; the fill keeps 1 px from the outline all round
 * (11 wide, 13 high at most: the top too, it touched it at 15) */
static void mo_bar(int32_t cx, int32_t v, uint16_t c)
{
    int32_t h = 13 * v / 1000;
    mo_box(cx - 7, 20, 15, 17, c);
    if (h)
        mo_fill(cx - 5, 35 - h, 11, h, c);
}
/* a dial: the ring and a pointer to it, v 0..1000 over 270 degrees from the lower left (to the ring at every angle:
 * to r - 1 it stopped short of the ring only when level or upright, Theo 3.3.1) */
static void mo_dial(int32_t cx, int32_t cy, int32_t r, int32_t v, uint16_t c)
{
    int32_t a = -160 + v * 192 / 1000;                  /* -225 .. +45 degrees, 256 a turn */
    mo_circ(cx, cy, r, c);
    mo_line(cx, cy, cx + mo_cos(a) * r / 127, cy + mo_sin(a) * r / 127, c);
}

/* ---- header, dials, footer ---- */
/* the footer's tabs: the pages the button and SELECT turn through (SEQ: GEN's and ARP's too, in_fam; ENV / LFO on an
 * engine with its own: fam_pages), *cur the shown one's place */
static uint32_t mo_tabs(uint16_t *idx, uint32_t *cur)
{
    const page_t *pg = cur_page();
    uint32_t i, n = 0, nf = page_nf();
    *cur = 0;
    if (nf) {
        uint8_t fp[NPAGES];
        uint32_t m = fam_pages(nf, fp);
        for (i = 0; i < m && n < 16u; i++) {
            if (&PAGES[fp[i]] == pg) *cur = n;
            idx[n++] = fp[i];
        }
        return n;
    }
    for (i = 0; i < NPAGES && n < 16u; i++)
        if (in_fam(i, pg->fam) && page_visible(i)) {
            if (&PAGES[i] == pg) *cur = n;
            idx[n++] = (uint16_t)i;
        }
    return n;
}
static void mo_tab_name(char *t, const uint16_t *idx, uint32_t i)   /* tab i's four letters */
{
    const char *s = mo_title(&PAGES[idx[i]]);
    char p[8] = "";
    uint32_t k = 0, j;
#if TESSERA_MIDI_ONLY
    static const char *const TAB[6][2] = {{"MIDI OUT", "MOUT"}, {"MIDI IN", "MIN"}, {"CROW IN", "CRIN"},
                                          {"DEVICES", "DEVS"}, {"CLOCK", "CLK"}, {"CROW II", "CRII"}};   /* (MIDI
                                                         * SETUP's: not MIDI, MIDN, CRON, DEVI, CLOC, CROI) */
    for (j = 0; j < 6u; j++)
        if (str_eq(s, TAB[j][0])) { str_cpy(t, TAB[j][1], 5); return; }
#endif
    for (; *s && k < 4u; s++)                           /* four letters, no spaces: LFO 2 -> LFO2 */
        if (*s != ' ') t[k++] = *s;
    t[k] = 0;
    for (j = 0; j < i && !p[0]; j++) {                  /* the same four as a page before: its last letter instead */
        const char *q = mo_title(&PAGES[idx[j]]);
        uint32_t m = 0;
        for (; *q && m < 4u; q++)
            if (*q != ' ') p[m++] = *q;
        p[m] = 0;
        if (!str_eq(p, t)) p[0] = 0;
    }
    if (p[0] && k == 4u) {
        const char *e = mo_title(&PAGES[idx[i]]);
        t[3] = e[str_len(e) - 1u];
    }
}
static int mo_tabs_fit(const uint16_t *idx, uint32_t n)   /* all n tabs on the footer at once */
{
    int32_t x = 1;
    uint32_t i;
    char t[8];
    for (i = 0; i < n; i++) {
        mo_tab_name(t, idx, i);
        if (x + mo_tw(t) > 119)
            return 0;
        x += mo_tw(t) + 5;
    }
    return 1;
}
/* the page's place among its tabs (4/9) when they are more than the footer shows, else "" (on every page of the
 * family alike: the knob pages' header and the whole screens', mo_dhead) */
static void mo_place(char *at)
{
    uint16_t idx[16];
    uint32_t cur, n = mo_tabs(idx, &cur);
    at[0] = 0;
#if TESS_HAS_POINTER || TESSERA_MIDI_ONLY
    if (n < 2u || &PAGES[idx[cur]] != cur_page())     /* (a front end, Tessera MIDI: on every page that has others, all
                                                         * alike: Theo 2026-12-02, ENTRIES had none) */
        return;
#else
    if (!n || &PAGES[idx[cur]] != cur_page() || mo_tabs_fit(idx, n))
        return;
#endif
    fmt_int(at, (int32_t)cur + 1);
    str_cpy(at + str_len(at), "/", 2);
    fmt_int(at + str_len(at), (int32_t)n);
}
/* the battery on a header, x its left cell, 10 cells wide with the nub, rows 1..7 (bat: ui_draw.c batt_head). On the
 * battery its bars fill the 7 x 5 inside (none to three). On external power solid with a bolt cut out, no bars: a bolt
 * does not read over part of a fill, and charging lifts the reading anyway (ABOUT > POWER has it) */
#define MO_BATT_W 10
static void mo_battery(int32_t x, int32_t bat)
{
    static const uint8_t BARS[4] = {0, 2, 4, 7}, BOLT[5] = {3, 6, 15, 6, 12};   /* (bit 4 the left cell of five) */
    int32_t bars = bat >= 4 ? 7 : BARS[bat & 3];
    mo_box(x, 1, 9, 7, MO_INK), mo_vl(x + 9, 3, 3, MO_INK);
    if (bars)
        mo_fill(x + 1, 2, bars, 5, MO_INK);
    if (bat >= 4)
        for (int32_t r = 0; r < 5; r++)
            for (int32_t c = 0; c < 5; c++)
                if (BOLT[r] & (16 >> c))
                    mo_fill(x + 2 + c, 2 + r, 1, 1, MO_BG);
    MO_HOOK_BATT();
}
/* the battery at a header's right end, when bat says so: the right edge left for what comes before it */
static int32_t mo_batt_right(int32_t bat)
{
    if (bat < 0)
        return 119;
    mo_battery(120 - MO_BATT_W, bat);
    return 120 - MO_BATT_W - 2;
}
/* OCT+ held where it opens a sheet (the key grammar's rule 5): from 150 ms the sheet's name in the header's title place,
 * the header's line filling under it until the sheet opens (OCT_HOLD_MS); 0..1000, -1 none */
static int32_t mo_sheet_hold(const char **name)
{
    static const char *const NM[9] = {"", "SOUND", "SONG", "PATTERN", "PATTERNS", "MODS", "GENERATOR", "MIDI OUT",
                                      "ENTRIES"};
    uint32_t k, ms;
    if (!ui.oct_t0 || (ui.oct_t0 & 2u) || !((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u))
        return -1;
    k = page_sheet();
    if (!k || k > 8u)
        return -1;
    ms = (fm1_ticks() - (ui.oct_t0 & ~3u)) / (1000u * FM1_TICKS_PER_US);
    if (ms < 150u)
        return -1;
    *name = NM[k];
    return ms >= OCT_HOLD_MS ? 1000 : (int32_t)((ms - 150u) * 1000u / (OCT_HOLD_MS - 150u));
}
/* a PIECE playing: how far it has got, 0..1000; -1 none (stopped, FREE or ended) */
static int32_t mo_piece_line(void)
{
    uint32_t at, left;
    return song.playing && tessera_piece_get(&at, &left) ? (int32_t)(at * 1000u >> 16) : -1;
}
/* the PLAY triangle's beat (seq.c): 0 solid (a bar's 1, or stopped), 1 hollow (the off-beats), 2 out (a phrase line's
 * 1 blinks: out every other sixteenth) */
static uint32_t mo_beat(void)
{
    if (!song.playing) return 0;
    if (beat_n) return 1u;
    return !(bar_n % fc_bars()) && (beat_pos / (MIDI_BEAT_UNITS / 4u) & 1u) ? 2u : 0u;
}
/* the header's line: whole, or (a sheet's hold) solid as far as it has been held, dotted for the rest; no hold, a
 * PIECE playing the same as far as it has got */
static void mo_head_line(int32_t y, int32_t hold)
{
    int32_t x, w;
    if (hold < 0)
        hold = mo_piece_line();
    w = hold < 0 ? 120 : 120 * hold / 1000;
    if (w)
        mo_hl(0, y, w, MO_INK);
    for (x = w + 1; x < 120; x += 2)
        mo_fill(x, y, 1, 1, MO_INK);
}
/* a header's track dots at its right end (8: the bank's four), i a uint32_t to count with: the selected one filled, all
 * four a moment: overload (ui.c); REC: a bar under the track's dot. A macro, so the Synth's mo_head is the same code as
 * before (Tessera MIDI's SCALES draws them too) */
#define MO_HEAD_DOTS(i)                                                                                              \
    for (i = 0; i < 4u; i++) {                                                                                       \
        if (UI_BASE + i == song.sel || ovl_lit()) mo_disc(99 + (int32_t)i * 6, 4, 2, MO_TRK(i));                     \
        else mo_circ(99 + (int32_t)i * 6, 4, 2, MO_TRK(i));                                                          \
    }                                                                                                                \
    if (song.rec & (1u << song.sel))                                                                                 \
        mo_hl(97 + (int32_t)(song.sel - UI_BASE) * 6, 8, 5, MO_INK)
static void mo_head(void)
{
    const page_t *pg = cur_page();
    char t[24], sub[8], at[8];
    uint32_t i;
    int32_t room, bat = batt_head(), right, hold;
    const char *hn = "";
    hold = mo_sheet_hold(&hn);
    if (ui.msg_t && ui.msg[0] && (int32_t)str_len(ui.msg) * 6 + 2 > 96 - MO_BATT_W - 2)
        bat = -1;                                       /* (a message too long beside it: for as long as it shows) */
    right = bat >= 0 ? 96 - MO_BATT_W - 2 : 94;         /* (the title and the engine end here) */
#if CORE_TRACKS > 4 && !TESSERA_MIDI_ONLY
    if (UI_BASE && !(ui.msg_t && ui.msg[0]))            /* tracks 5..8 (8 tracks): their bank, inverted, before the */
        right -= mo_tw("5-8") + 4;                      /* dots (1..4: nothing, as the FM-1; Tessera MIDI: a line over
                                                         * the dots, below, so the title and channel keep their room) */
#endif
#if TESSERA_MIDI_ONLY
    sub[0] = 0;                                         /* (no engine, and no channel: the dots say which track, HOME
                                                         * its channel; the position always at the right: Theo
                                                         * 2026-12-09) */
#else
    str_cpy(sub, eng_abbr(ENGINES[TSEL->eng_req % NENGINES]->name), sizeof sub);
#endif
    mo_place(at);                                       /* more pages than the footer shows: where this one is */
    room = right - mo_tw(sub) - 4 - (at[0] ? mo_tw(at) + 6 : 0);
    if (bat >= 0)
        mo_battery(96 - MO_BATT_W, bat);
    if (ui.msg_t && ui.msg[0]) {                        /* a message: in the title's place, inverted, over the */
        mo_cut(t, ui.msg, 15);                          /* position and the engine (they would show through) */
        mo_inv(t, 2, 1);
        at[0] = sub[0] = 0;
    } else if (hold >= 0) {                             /* OCT+ held: the sheet it opens */
        mo_text(hn, 1, 1, MO_INK);
    } else {
        str_cpy(t, mo_title(pg), sizeof t);
#if TESS_DLANES
        if (dl_page(pg)) {                              /* (SEQ > LANE, LANE+: the lane's two letters first, "SD LANE") */
            uint32_t sl = tessera.dl_sel[song.sel % TESSERA_TRACKS];
            if (sl >= TESS_DL_N) t[0] = 'X', t[1] = (char)('1' + (sl - TESS_DL_N) % TESS_DX_N), t[2] = 0;   /* ("X1 LANE") */
            else str_cpy(t, drum_lane_abbr(TSEL, sl), 4);
            str_cpy(t + str_len(t), " ", 2);
            str_cpy(t + str_len(t), pg->title, sizeof t - 3u);
        }
#endif
        if (pg->fam == FAM_GEN && pg->graph == GR_STEPS && song.sel < TESSERA_TRACKS) {
            str_cpy(t + str_len(t), "/", 2);
            str_cpy(t + str_len(t), TX_N_MODE[tessera.mode[song.sel] % TESS_ENG_COUNT], 8);   /* (pid.c) */
            if (mo_tw(t) > room)                        /* (beside the position: the MODE alone, GEN is the tab) */
                str_cpy(t, TX_N_MODE[tessera.mode[song.sel] % TESS_ENG_COUNT], 8);
        }
#if TESSERA_MIDI_ONLY
        room += 4;                                      /* (no channel: its gap back) */
        if (bat >= 0 && str_len(t) > (uint32_t)room / 6u) {   /* (beside the battery a title too long: the position */
            room = right;                               /* gives way) */
            at[0] = 0;
        }
#else
        if (bat >= 0 && str_len(t) > (uint32_t)room / 6u) {   /* (beside the battery the title first: the engine gives */
            room = right - (at[0] ? mo_tw(at) + 1 : 0);       /* way, then the position) */
            sub[0] = 0;
        }
        if (bat >= 0 && str_len(t) > (uint32_t)room / 6u && at[0]) {
            room = right;
            at[0] = 0;
        }
#endif
        if (str_len(t) > (uint32_t)room / 6u)
            MO_HOOK_CUT(t, "title");
        t[room / 6] = 0;                                /* (room before the position and the engine) */
#if TESS_HAS_POINTER
        if (at[0]) {                                    /* (a front end: the place first, at the left, on every page */
            mo_text(at, 1, 1, MO_DIM);                  /* in the same spot: Theo 2026-11-26) */
            MO_HOOK_PLACE(at);
            mo_text(t, mo_tw(at) + 7, 1, MO_INK);
            at[0] = 0;
        } else
#endif
        mo_text(t, 1, 1, MO_INK);
    }
    if (at[0]) {
        mo_textr(at, sub[0] ? right - mo_tw(sub) - 6 : right, 1, MO_DIM);
        MO_HOOK_PLACE(at);
    }
    mo_textr(sub, right, 1, MO_DIM);
#if TESSERA_MIDI_ONLY
    if (UI_BASE)                                        /* tracks 5..8: a line over their four dots */
        mo_hl(97, 0, 23, MO_INK);
#elif CORE_TRACKS > 4
    if (UI_BASE && !(ui.msg_t && ui.msg[0]))
        mo_inv("5-8", right + 3, 1);
#endif
    MO_HEAD_DOTS(i);
    mo_head_line(9, hold);
}
/* a value as its column shows it: five characters at most (MORPH, 0.25); longer, a number loses its last decimals
 * (128.00: 128.0) and a word its vowels from the end (MARKOV: MARKV, REVERB: REVRB), then an H; still longer, its first word
 * when that fits whole (SYNC ECHO: SYNC), else cut (1: the Mono lint reports it) */
static int mo_fit(char *d, const char *s)
{
    uint32_t n, i, j;
    char w[16];                                         /* (s as given: d may be s) */
    str_cpy(w, s, sizeof w);
    str_cpy(d, w, 16);
    n = str_len(d);
    if (n > 5u && (d[0] == '-' || d[0] == '+' || (d[0] >= '0' && d[0] <= '9'))) {
        for (i = 0; d[i] && d[i] != '.'; i++) ;
        while (d[i] && n > 5u && n > i + 1u)
            d[--n] = 0;
        if (d[i] && n == i + 1u)
            d[--n] = 0;                                 /* (no decimal left: no point) */
    }
    for (i = n; n > 5u && i-- > 1u;)
        if (mo_vowel(d[i])) {
            for (j = i; j < n; j++) d[j] = d[j + 1u];
            n--;
        }
    for (i = n; n > 5u && i-- > 1u;)                    /* .. then an H after a consonant (RHYTHM: RHYTM) */
        if (d[i] == 'H' && d[i - 1u] >= 'A' && d[i - 1u] <= 'Z' && !mo_vowel(d[i - 1u])) {
            for (j = i; j < n; j++) d[j] = d[j + 1u];
            n--;
        }
    if (n <= 5u)
        return 0;
    for (i = 0; w[i] && w[i] != ' '; i++) ;             /* still too long: its first word, if that fits whole (SYNC
                                                         * ECHO: SYNC), not five characters cut mid-word */
    if (w[i] == ' ' && i >= 3u && i <= 5u) {
        for (j = 0; j < i; j++) d[j] = w[j];
        d[i] = 0;
        return 0;
    }
    d[5] = 0;
    return 1;
}
/* the four knobs' values as drawn, for the Mono lint (tests/ui_render.c): the frame (a box or a filled box; -1
 * none), the text, the kind */
enum { MV_DIAL, MV_BOX, MV_KEY };
static struct { int16_t fx0, fx1, tx0, tx1; uint8_t kind, cut, used; char s[8]; } mo_vals[4];
static uint8_t mo_flash_col, mo_flash_t;               /* a one-shot knob's value inverted a moment (CLEAR) */
static void mo_flash(uint32_t c)
{
    mo_flash_col = (uint8_t)c;
    mo_flash_t = 13;                                    /* frames: about 200 ms */
}
static uint8_t mo_vals_new;                             /* mo_cols drew them since the lint last looked */
static uint8_t mo_cols_trk;                             /* the knobs are the four tracks': each in its colour (MOSAIC) */
#define MO_BOX_W 27                                     /* a boxed value's outline: 4 characters and a clear cell each side */
#define MO_GAP 3                                        /* clear cells wanted between two values (as between two boxes) */
/* may column i move a cell (d -1 left, +1 right) to widen a gap of g: the gap it closes stays wider, or is the
 * screen's edge (which needs no clear cell) */
static int mo_cols_can(const int32_t *x, const int32_t *w, int32_t i, int32_t d, int32_t g)
{
    int32_t j;
    for (j = i + d; j >= 0 && j < 4 && !mo_col[j].used; j += d) ;
    if (j < 0) return x[i] > 0;
    if (j > 3) return x[i] + w[i] < 120;
    return (d < 0 ? x[i] - x[j] - w[j] : x[j] - x[i] - w[i]) >= g + 2;
}
static void mo_cols(void)
{
    char v[4][16];
    uint8_t kind[4], cut[4];
    int32_t tw[4], x[4], w[4], w0[4], x0[4];             /* the frame (a dial's: its text) and its narrowest */
    uint32_t i, a, b, pass;
    for (i = 0; i < 4u; i++) {                          /* what each column shows, first: its neighbours make room */
        const char *s = mo_col[i].val;
        uint32_t n;
        kind[i] = cut[i] = 0;
        v[i][0] = 0;
        x[i] = w[i] = w0[i] = 0;
        if (!mo_col[i].used)
            continue;
        if (s[0] == '[') {                              /* "[OCT+]": the key that acts, a filled box */
            str_cpy(v[i], s + 1, sizeof v[i]);
            n = str_len(v[i]);
            if (n && v[i][n - 1u] == ']') v[i][n - 1u] = 0;
            cut[i] = (uint8_t)mo_fit(v[i], v[i]);
            kind[i] = MV_KEY;
        } else {
            char b[24];
            str_cpy(b, s, sizeof b);
            if (mo_col[i].ratio >= 0 && str_len(b) + str_len(mo_col[i].unit) <= 5u)
                str_cpy(b + str_len(b), mo_col[i].unit, sizeof b - str_len(b));
            cut[i] = (uint8_t)mo_fit(v[i], b);
            kind[i] = mo_col[i].ratio < 0 ? MV_BOX : MV_DIAL;
        }
        tw[i] = mo_tw(v[i]);                            /* a dial's value: plain at any length; a box: 27 wide, wider for */
        w0[i] = kind[i] == MV_DIAL ? tw[i] : tw[i] + 4; /* five characters (a clear cell each side, always) */
        w[i] = w0[i] > MO_BOX_W || kind[i] == MV_DIAL ? w0[i] : MO_BOX_W;
        x[i] = 15 + (int32_t)i * 30 - w[i] / 2;
        x[i] = x[i] < 0 ? 0 : x[i] + w[i] > 120 ? 120 - w[i] : x[i];
        x0[i] = x[i];
    }
    for (pass = 0; pass < 24u; pass++) {                /* two values too close: a box narrows toward its text, else one
                                                         * moves (2 cells at most) into a wider gap; at least a clear cell */
        uint32_t moved = 0;
        for (a = 0; a < 4u; a = b) {
            int32_t g;
            for (b = a + 1u; b < 4u && !mo_col[b].used; b++) ;
            if (!mo_col[a].used || b >= 4u || (g = x[b] - x[a] - w[a]) >= MO_GAP)
                continue;
            if (w[a] - w0[a] >= 2 && w[a] - w0[a] >= w[b] - w0[b])
                x[a]++, w[a] -= 2;
            else if (w[b] - w0[b] >= 2)
                x[b]++, w[b] -= 2;
            else if (x[a] > x0[a] - 2 && mo_cols_can(x, w, (int32_t)a, -1, g))
                x[a]--;
            else if (x[b] < x0[b] + 2 && mo_cols_can(x, w, (int32_t)b, 1, g))
                x[b]++;
            else
                continue;
            moved = 1;
        }
        if (!moved)
            break;
    }
    UZ(uz_begin(UZ_G_COLS));
    for (i = 0; i < 4u; i++) {
        int32_t cx = 15 + (int32_t)i * 30, tx = x[i] + (w[i] - tw[i]) / 2, ty, fx0 = -1, fx1 = -1;
        uint16_t dim = mo_cols_trk ? mo_tdim(i) : MO_DIM;
        uint16_t ink = mo_col[i].dim ? dim : mo_col[i].hot ? MO_HOT : mo_cols_trk ? MO_TRK(i) : MO_INK;
        char l[8];
        mo_vals[i].used = mo_col[i].used;
        if (!mo_col[i].used)
            continue;
        UZ(mo_uz_col(i, kind[i] == MV_KEY, v[i], x[i], w[i]));
        mo_abbr(l, mo_col[i].label);
        mo_textc(l, cx, 12, mo_col[i].hot ? MO_HOT : dim);
        ty = mo_col[i].ratio >= 0 && mo_col[i].val[0] != '[' ? 39 : 25;
        if (mo_col[i].ratio >= 0 && mo_col[i].val[0] != '[') {
            if (KNOBS_BAR) mo_bar(cx, mo_col[i].ratio, ink);
            else mo_dial(cx, 28, 7, mo_col[i].ratio, ink);
            if (mo_col[i].live) {                       /* the mods: where they move it now, a tick outside the ring
                                                         * (bars: a notch at the bar's right) */
                int32_t lv = mo_col[i].live - 1, a = -160 + lv * 192 / 1000;
                if (KNOBS_BAR) mo_fill(cx + 9, 34 - 13 * lv / 1000, 2, 3, MO_HOT);
                else {                                  /* (a bead riding the ring, 3 x 3 cells, cut out of it) */
                    int32_t bx = cx + mo_cos(a) * 7 / 127, by = 28 + mo_sin(a) * 7 / 127;
                    mo_fill(bx - 2, by - 2, 5, 5, MO_BG);
                    mo_fill(bx - 1, by - 1, 3, 3, MO_HOT);
                }
            }
        }
        if (kind[i] != MV_DIAL)
            fx0 = x[i], fx1 = x[i] + w[i] - 1;
        if (mo_flash_t && i == mo_flash_col && kind[i] != MV_DIAL) {   /* it acted: inverted */
            mo_fill(fx0, 21, w[i], 15, MO_INK);
            mo_text(v[i], tx, ty, MO_BG);
        } else if (kind[i] == MV_KEY) {
            mo_fill(fx0, 21, w[i], 15, ink);
            mo_text(v[i], tx, ty, MO_BG);
        } else if (kind[i] == MV_BOX && mo_col[i].hot) {   /* the value turning: inverted (a box: filled) */
            mo_fill(fx0, 21, w[i], 15, MO_HOT);
            mo_text(v[i], tx, ty, MO_BG);
        } else if (kind[i] == MV_BOX) {
            mo_box(fx0, 21, w[i], 15, ink);
            mo_text(v[i], tx, ty, ink);
        } else if (mo_col[i].hot) {                     /* (a dial's: on a box a cell round its text, mo_invc) */
            mo_invc(v[i], tx, ty, MO_HOT);
        } else {
            mo_text(v[i], tx, ty, ink);
        }
        if (mo_col[i].wait) {                           /* ROLL: the seed waiting for the bar line, dotted under the one
                                                         * playing until it lands (then that one, solid) */
            char w[8];
            mo_wait_s(w, i);
            mo_text_dot(w, cx - mo_tw(w) / 2, 39, 1, ink);
        }
        mo_vals[i].fx0 = (int16_t)fx0, mo_vals[i].fx1 = (int16_t)fx1;
        mo_vals[i].tx0 = (int16_t)tx, mo_vals[i].tx1 = (int16_t)(tx + tw[i] - 1);
        mo_vals[i].kind = kind[i], mo_vals[i].cut = cut[i];
        str_cpy(mo_vals[i].s, v[i], sizeof mo_vals[i].s);
    }
    mo_vals_new = 1;
    mo_dash(0, 50, 120, MO_DIM);
}
/* a row on PATTERNS' and SONG's foot, moved up for the page tabs under it (mo_foot): a was the row before them */
#define MO_FY(a, b) (b)
static void mo_foot(void);
/* the family's pages as tabs, the shown one inverted; more than fit: from late enough to show it, a cell less each
 * side, and an arrow at the side that has pages past it */
static void mo_foot(void)
{
    uint16_t idx[16];
    uint32_t i, cur, n = mo_tabs(idx, &cur), first = 0, last;
    int fit = mo_tabs_fit(idx, n);
    int32_t x0 = fit ? 1 : 5, x1 = fit ? 119 : 113, x;   /* (a tab's block reaches x1 + 1) */
    char t[8];
    mo_hl(0, 109, 120, MO_INK);                         /* (row 110 clear: the selected tab's block below it) */
    UZ(uz_begin(UZ_G_TABS));
    for (;; first++) {                                  /* the first tab: the shown one fits after it */
        for (x = x0, i = first; i <= cur; i++) {
            mo_tab_name(t, idx, i);
            x += mo_tw(t) + 5;
        }
        if (first >= cur || x - 5 <= x1)
            break;
    }
    for (x = x0, last = first, i = first; i < n; i++, last = i) {
        mo_tab_name(t, idx, i);
        if (x + mo_tw(t) > x1)
            break;
        if (i == cur) mo_inv(t, x + 1, 112);
        else mo_text(t, x + 1, 112, MO_DIM);
        UZ(uz_add(UZ_G_TABS, UZ_TAB, x, 110, mo_tw(t) + 3, 10, -1, -1, (int32_t)i - (int32_t)cur, t,
                  mo_title(&PAGES[idx[i]])));   /* (zones: a tab, its page; row the pages from here) */
        x += mo_tw(t) + 5;
    }
    if (first > 0u) {                                   /* pages before: an arrow left, a 3 x 5 wedge */
        for (i = 0; i < 3u; i++)
            mo_vl((int32_t)i, 115 - (int32_t)i, 1 + 2 * (int32_t)i, MO_DIM);
#if TESS_HAS_POINTER
        mo_tab_name(t, idx, cur - 1u);                  /* (zones: an arrow, the page next to this one) */
        uz_add(UZ_G_TABS, UZ_TAB, 0, 110, 5, 10, -1, -1, -1, t, mo_title(&PAGES[idx[cur - 1u]]));
#endif
    }
    if (last < n) {                                     /* .. after: right */
        for (i = 0; i < 3u; i++)
            mo_vl(119 - (int32_t)i, 115 - (int32_t)i, 1 + 2 * (int32_t)i, MO_DIM);
#if TESS_HAS_POINTER
        mo_tab_name(t, idx, cur + 1u);
        uz_add(UZ_G_TABS, UZ_TAB, 116, 110, 4, 10, -1, -1, 1, t, mo_title(&PAGES[idx[cur + 1u]]));
#endif
    }
}

/* ---- the pictures ---- */
static void mo_pic_pattern(const track_t *t)
{
    uint32_t i, len = (uint32_t)t->p[P_SLEN], rows, rh, sh;
    char b[16];
    if (len > NSTEP) len = NSTEP;
    rows = (len + 15u) / 16u;
    rh = rows <= 2u ? 22u : 12u;                        /* a row's height, its steps' */
    sh = rows <= 2u ? 9u : 7u;
    for (i = 0; i < len; i++) {
        const step_t *st = &seq_steps(t)[i];
        int32_t x = 14 + (int32_t)(i % 16u) * 33 / 5, y = 54 + (int32_t)(i / 16u * rh);
        if (i % 16u == 0) {
            fmt_int(b, (int32_t)i + 1);
            mo_text(b, 1, y + (int32_t)sh - 7, MO_DIM);
        }
        if (step_on(st)) {
            mo_fill(x, y, 5, (int32_t)sh, MO_INK);
            if (st->flags & SF_ACCENT) mo_fill(x + 1, y + 1, 3, 2, MO_BG);   /* an accent: a notch */
        } else if (st->time == ST_TIE) {
            mo_box(x, y + (int32_t)sh - 4, 5, 4, MO_INK);
        } else {
            mo_fill(x, y + (int32_t)sh - 2, 5, 2, MO_DIM);
        }
        if (i == ui.cursor)
            mo_box(x - 1, y - 1, 7, (int32_t)sh + 2, MO_INK);
        if (song.playing && i == t->seq_idx)
            mo_hl(x, y + (int32_t)sh + 1, 5, MO_INK);
    }
    str_cpy(b, "LEN ", sizeof b);
    fmt_int(b + 4, (int32_t)len);
    mo_text(b, 1, 101, MO_DIM);
    if (song.playing) {
        str_cpy(b, "STEP ", sizeof b);
        fmt_int(b + 5, (int32_t)t->seq_idx % (int32_t)(len ? len : 1u) + 1);
        mo_textr(b, 118, 101, MO_INK);
    }
}
static void mo_kv(const char *k, uint32_t v, int32_t y, int inv)   /* the GEN pictures' side column */
{
    char b[8];
    fmt_int(b, (int32_t)v);
    if (v < 10u) { b[1] = b[0]; b[0] = '0'; b[2] = 0; }
    mo_text(k, 78, y, MO_DIM);
    if (inv) mo_inv(b, 100, y);
    else mo_text(b, 100, y, MO_INK);
}
static void mo_pic_euclid(const gen_euclid_t *g)
{
    int32_t cx = 42, cy = 80, r = 25;
    uint32_t n = g->steps ? g->steps : 1u, i, head = (g->step_idx + n - 1u) % n;
    char b[8];
    for (i = 0; i < n; i++) {
        int32_t a = -64 + (int32_t)(i * 256u / n), x = cx + mo_cos(a) * r / 127, y = cy + mo_sin(a) * r / 127;
        if (gen_euclid_hit((uint8_t)i, g->steps, g->pulses, g->rot)) mo_fill(x - 2, y - 2, 5, 5, MO_INK);
        else mo_box(x - 2, y - 2, 5, 5, MO_DIM);
        if (song.playing && i == head) mo_circ(x, y, 4, MO_INK);
    }
    mo_box(cx - 7, cy - 7, 15, 15, MO_INK);
    fmt_int(b, g->pulses);
    mo_textc(b, cx + 1, cy - 3, MO_INK);
    mo_kv("LEN", g->steps, 58, 1);
    mo_kv("HIT", g->pulses, 70, 1);
    mo_kv("ROT", g->rot, 82, 1);
    mo_kv("STP", head + 1u, 94, 0);
}
static void mo_pic_turing(const gen_turing_t *g)
{
    uint32_t len = g->len ? g->len : 16u, span = g->oct_span ? g->oct_span : 1u, i;
    for (i = 0; i < 16u; i++) {                         /* the register: its loop's bits, the rest dim */
        int32_t x = 2 + (int32_t)i * 73 / 10;
        uint32_t bit = i < len ? (g->reg >> (len - 1u - i)) & 1u : 0u;
        if (i >= len) mo_box(x, 55, 6, 6, MO_DIM);
        else if (bit) mo_fill(x, 55, 6, 6, MO_INK);
        else mo_box(x, 55, 6, 6, MO_INK);
    }
    mo_hl(2, 63, (int32_t)len * 73 / 10 - 1, MO_INK);    /* the loop's length */
    for (i = 0; i < len; i++) {                         /* each step's note, as a bar (as the detailed picture) */
        uint32_t raw = ((g->reg & (len >= 16u ? 0xFFFFu : ((1u << len) - 1u))) >> (len - 1u - i)) & 0xFFu;
        uint32_t v = ((raw / 7u) % span) * 7u + raw % 7u, mx = span * 7u - 1u;
        int32_t h = 4 + (int32_t)(mx ? v * 32u / mx : 0u), x = 2 + (int32_t)i * 73 / 10;
        if (song.playing && i == len - 1u) mo_fill(x, 104 - h, 6, h, MO_INK);
        else mo_box(x, 104 - h, 6, h, MO_INK);
    }
}
#if TESS_HAS_POINTER
#define UZ_ROLE(r) (r)
/* the knob of this page whose column is named n ("X", "SHIFT"): its role (EN_K1 ..), -1 none: a picture's marker
 * turns it (zones) */
static int mo_fit(char *d, const char *s);
static int32_t mo_knob_named(const char *n)
{
    char f[16];
    uint32_t c;
    (void)mo_fit(f, n);                                 /* (the column as drawn: SHIFT is SHFT, FOLLOW FLLW) */
    for (c = 0; c < 4u; c++)                            /* (draw_columns' capture: generator pages too, which
                                                         * page_desc has no descriptor for) */
        if (mo_col[c].used && (str_eq(mo_col[c].label, n) || str_eq(mo_col[c].label, f)))
            return (int32_t)(EN_K1 + c);
    return -1;
}
#else
#define UZ_ROLE(r) (-1)
#endif
static void mo_pic_grids(const gen_grids_t *g, const track_t *t)
{
    static const char *const LN[3] = {"BD", "SD", "HH"};
    uint32_t steps = gen_grids_steps(tess_steps_per_bar(t)), cur = (g->step_idx + steps - 1u) % steps, p, i;
    int32_t px = 3 + g->x * 37 / 255, py = 55 + g->y * 37 / 255;
    mo_box(2, 54, 40, 40, MO_INK);                      /* the map, its 5 x 5 patterns, the point on it */
    for (i = 1; i < 5u; i++) {
        mo_dash(3, 54 + (int32_t)i * 8, 38, MO_DIM);
        for (int32_t y = 55; y < 93; y += 2) mo_px(2 + (int32_t)i * 8, y, MO_DIM);
    }
    mo_vl(px, 55, 38, MO_INK);
    mo_hl(3, py, 38, MO_INK);
#if TESS_HAS_POINTER
    if (!cv_under && (mo_knob_named("X") >= 0 || mo_knob_named("Y") >= 0)) {   /* (zones: the cross-hair: X, Y) */
        uz_begin(UZ_G_PIC);
        uz_add(UZ_G_PIC, UZ_POINT, 2, 54, 40, 40, mo_knob_named("X"), mo_knob_named("Y"), 2 | 0x1000, "X / Y", "");   /* (row bit 1:
                                                       * Y grows downward here; 0x1000: the whole map, a click puts the
                                                       * cross-hair there, tess_core.c) */
    }
#endif
    mo_disc(px, py, 2, MO_INK);
    for (p = 0; p < 3u; p++) {                          /* the three parts: 16 steps as two rows of eight */
        int32_t y = 56 + (int32_t)p * 17;
        const char *ln = LN[p];
#if TESS_ATLAS_BANKS
        if (p == 1u && g->bank) ln = gen_grids_note(g, 1u) == 37u ? "RS" : gen_grids_note(g, 1u) == 39u ? "CP" : ln;
#endif
        mo_text(ln, 47, y + 2, MO_DIM);
        for (i = 0; i < 16u; i++) {
            int acc = 0;
            uint32_t s = steps > 16u ? i * 2u : i;
            int32_t x = 61 + (int32_t)(i % 8u) * 7, yy = y + (i < 8u ? 0 : 7);
            if (gen_grids_hit(g, s, steps, p, 0u, &acc)) mo_fill(x, yy, 5, 5, MO_INK);
            else mo_px(x + 2, yy + 2, MO_DIM);
            if (song.playing && (steps > 16u ? cur / 2u : cur) == i) mo_box(x - 1, yy - 1, 7, 7, MO_INK);
        }
    }
}
/* Markov (as the detailed picture, ui_graph.c): the eight degrees, each bar the chance it comes next from the one
 * playing (gen_markov_row, so TENSION reshapes them); the one playing solid on a solid underline, a rest hollow on a
 * dashed one; the others outlined */
static void mo_pic_markov(const gen_markov_t *g)
{
    uint8_t row[8];
    uint32_t d, cur = g->cur_state & 7u, prev = 0;
    char b[16];
    gen_markov_row(g->tension, cur, row);
    for (d = 0; d < 8u; d++) {
        uint32_t pr = row[d] > prev ? row[d] - prev : 0u;   /* (the row is cumulative) */
        int32_t h, x = 5 + (int32_t)d * 14;
        prev = row[d];
        pr = pr > 40u ? 40u : pr;
        h = 3 + (int32_t)(pr * 37u / 40u);
        if (d == cur && g->last_hit) {
            mo_fill(x, 95 - h, 10, h, MO_INK);
            mo_fill(x, 97, 10, 2, MO_INK);
        } else if (d == cur) {
            mo_box(x, 95 - h, 10, h, MO_INK);
            mo_dash(x, 98, 10, MO_INK);
        } else {
            mo_box(x, 95 - h, 10, h, MO_INK);
            mo_hl(x, 97, 10, MO_DIM);
        }
    }
    str_cpy(b, "DEGREE ", sizeof b);
    fmt_int(b + 7, cur + 1u);
    mo_text(b, 1, 101, MO_DIM);
    str_cpy(b, "LEAP ", sizeof b);                      /* (KNOB 2: the tension) */
    fmt_int(b + 5, g->tension);
    mo_textr(b, 118, 101, MO_DIM);
}
static void mo_pic_morph(const gen_morph_t *g)
{
    uint32_t i, cur = g->step_idx & 15u;
    for (i = 0; i < 16u; i++) {
        int32_t x = 14 + (int32_t)i * 33 / 5;
        if ((g->snap_a >> i) & 1u) mo_fill(x, 55, 5, 9, MO_INK); else mo_fill(x, 62, 5, 2, MO_DIM);
        if ((g->snap_b >> i) & 1u) mo_fill(x, 73, 5, 9, MO_INK); else mo_fill(x, 80, 5, 2, MO_DIM);
        if (song.playing && i == cur) mo_hl(x, 84, 5, MO_INK);
    }
    mo_text("A", 1, 56, MO_DIM);
    mo_text("B", 1, 74, MO_DIM);
    mo_box(14, 92, 104, 6, MO_INK);                     /* where it sits between A and B */
    mo_fill(15, 93, (int32_t)g->morph_pos * 102 / 127, 4, MO_INK);
#if TESS_HAS_POINTER
    if (!cv_under) {                                    /* (a zone: the bar sets POS, KNOB 2, where it is clicked) */
        char v[8];
        fmt_int(v, (int32_t)g->morph_pos * 100 / 127);
        str_cpy(v + str_len(v), "%", 2);
        uz_begin(UZ_G_PIC);
        uz_add(UZ_G_PIC, UZ_SLIDER, 14, 90, 104, 10, EN_K2, -1, 0, "POS", v);
    }
#endif
}
static void mo_pic_lfo(track_t *t)
{
    int32_t x, py = 0, uni = t->p[P_LPOL] != 0, z = uni ? 98 : 80, amp = uni ? 40 : 18, now;
    uint32_t ph = LFO_PH0(t), step = 0xFFFFFFFFu / 116u;
    char b[16];
    const char *unit;
    mo_dash(2, z, 116, MO_DIM);
    for (x = 0; x < 116; x++) {                         /* one cycle from PHASE, so the dot crosses it all; */
        int32_t w = lfo_wave(t, ph + (uint32_t)x * step), y;   /* S&H: this cycle's held value, flat */
        y =uni ? z - (w + 32768) * amp / 65536 : z - w * amp / 32768;
        if (x) mo_line(1 + x, py, 2 + x, y, MO_INK);
        py = y;
    }
    now = (int32_t)((t->lfo_ph - ph) / step);           /* where it is (lfo_val: UNI is already 0..+1) */
    if (now >= 0 && now < 116) {
        int32_t w = t->lfo_val;
        mo_vl(2 + now, MO_PY0 + 2, 50, MO_DIM);
        mo_disc(2 + now, z - w * amp / 32768, 2, MO_INK);
    }
    param_format(&TP[P_LSYNC], t->p[P_LSYNC], b + 5, &unit);
    if (t->p[P_LSYNC]) { b[0] = 'S'; b[1] = 'Y'; b[2] = 'N'; b[3] = 'C'; b[4] = ' '; mo_text(b, 2, 102, MO_DIM); }
    else mo_text("FREE", 2, 102, MO_DIM);
    {
        int32_t v = t->lfo_val * 100 / 32767, a = v < 0 ? -v : v;
        b[0] = v < 0 ? '-' : '+';
        b[1] = (char)('0' + a / 100);
        b[2] = '.';
        b[3] = (char)('0' + a / 10 % 10);
        b[4] = (char)('0' + a % 10);
        b[5] = 0;
        mo_textr(b, 118, 102, MO_INK);
    }
}
/* NOTES, a bar's height: x semitones over the page's base. A span of 12 or 24 fills the area; 36, the widest, gives
 * three octaves its first 19 cells and all above them the last 3, so one note raised high leaves the rest readable;
 * 127: the whole range, a page of one pitch. Rising with x and 3..25 cells for any note */
static int32_t mo_note_h(int32_t x, int32_t span)
{
    if (span != 36) return 3 + x * 22 / span;
    return x <= 36 ? 3 + x * 19 / 36 : 22 + (x - 36) * 3 / 91;
}
/* NOTES (a melodic track's steps): the cursor's page of 16, tabs 1..4 for the pattern's pages (the one shown inverted)
 * with LEN and DIV; a step a column 5 cells wide in groups of four: a note's height its pitch over the C below the
 * page's lowest note, one, two or three octaves up (mo_note_h: turning a note moves the others only as it crosses into
 * the next span, or moves the lowest past a C; one pitch alone: its place in the whole range) (a chord: a tick above for each note more), a tie an outline at the note before's height, a rest a dim dash; an
 * accent a mark under, a slide a tail into the next, Accumulate a caret over (pointing up or down); the playhead a
 * dim frame, the cursor a thick underline */
#if TESS_HAS_POINTER
/* NOTES' SEND lane (Tessadub in Cosmati, step 4; SHIFT held or latched on NOTES): the echo's send a step, as MOTION
 * events (tracks 1..4, motion.c); the core's TESS_ZONE_SEND edits them (tess_core.c core_send_lane). The send it moves:
 * the one THROW opens (fx.c dub_slots: SPLIT's ECHO slot, else FX SEND) */
static uint32_t send_lane_param(void)
{
#if TESS_DUB
    uint32_t s = dub_slots & 2u ? 1u : dub_slots & 4u ? 2u : 0u;
    return s ? (uint32_t)P_FXSEND2 + s - 1u : (uint32_t)P_FXSEND;
#else
    return P_FXSEND;
#endif
}
static int send_lane_on(void)                           /* SHIFT (OCT-) held alone: a combo with it (EDIT + OCT-: UNDO) no lane */
{
    return fm1_in.buttons == 1u << panel.btn[B_OCTDN] && !name_on();
}
/* the send's event on the track's step, -1 none */
static int32_t send_lane_at(const track_t *t, uint32_t step, uint32_t id)
{
    uint32_t k = trk_index(t), i;
    if (k >= MOTION_TRACKS) return -1;
    for (i = 0; i < motion.count; i++)
        if (motion_pattern[i] == t->pattern && motion.event[i].place == (k << 6 | step) && motion.event[i].param == id &&
            !motion_native_event(id, motion.event[i].value))
            return motion.event[i].value;
    return -1;
}
/* the lane: a bar a step, its event's send (full ink), the track's own where there is none (a dim line); the label
 * SEND (or SEND 2 / 3) at the lane's left; tracks 5..8: none (MOTION's tracks) */
static void mo_send_lane(const track_t *t, uint32_t pg, uint32_t len, int32_t base)
{
    uint32_t id = send_lane_param(), i, own = (uint32_t)clamp(motion_base_value(t, id), 0, 127);
    char nm[16];
    str_cpy(nm, id == P_FXSEND ? "SEND" : id == P_FXSEND2 ? "SEND 2" : "SEND 3", sizeof nm);
    if (trk_index(t) >= MOTION_TRACKS) {
        mo_textc("SEND LANE: T1-T4", 60, base - 14, MO_DIM);
        return;
    }
    mo_fill(46, 54, 44, 8, MO_BG);                      /* (LEN's place in the header: the send's name) */
    mo_text(nm, 46, 54, MO_INK);
    uz_begin(UZ_G_PIC);
    for (i = 0; i < 16u; i++) {
        uint32_t si = pg * 16u + i;
        int32_t x = 3 + (int32_t)i * 7 + (int32_t)(i / 4u) * 2, v = si < len ? send_lane_at(t, si, id) : -1, h;
        char val[8];
        if (si >= len) {
            mo_px(x + 2, base - 1, MO_DIM);
            continue;
        }
        if (v >= 0) {
            h = 1 + v * 23 / 127;
            mo_fill(x, base - h, 5, h, MO_TRK(trk_index(t)));
            fmt_int(val, v);
        } else {
            h = 1 + (int32_t)own * 23 / 127;
            mo_hl(x, base - h, 5, MO_DIM);
            str_cpy(val, "-", sizeof val);
        }
        if (song.playing && si == t->seq_idx % len)
            mo_box(x - 1, base - 26, 7, 28, MO_DIM);
        if (!cv_under) {
            char zn[16];
            str_cpy(zn, nm, sizeof zn);
            str_cpy(zn + str_len(zn), " S", 3);
            fmt_int(zn + str_len(zn), (int32_t)si + 1);
            uz_add(UZ_G_PIC, UZ_SEND, x - 1, base - 26, 7, 30, -1, -1, (int32_t)si, zn, val);
        }
    }
    mo_text("CLICK FULL, DRAG", 1, 101, MO_DIM);                /* (20 letters at most on the line) */
}
#endif
#if TESS_HAS_POINTER
static int roll_hover_text(char *b, uint32_t cap);      /* (ui_roll.c) */
#endif
static void mo_pic_notes(const track_t *t)
{
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), pages = (len + 15u) / 16u, pg = ui.cursor / 16u, i;
    int32_t lo = 127, hi = 0, prev = 3, base = 92, c0, span;
    char b[20];
    const char *unit;
    for (i = 0; i < 4u; i++) {                          /* the pattern's pages */
        char d[2] = {(char)('1' + i), 0};
        if (i == pg) mo_inv(d, 3 + (int32_t)i * 9, 54);
        else mo_text(d, 3 + (int32_t)i * 9, 54, i < pages ? MO_DIM : MO_BG);
        if (i >= pages) mo_px(5 + (int32_t)i * 9, 60, MO_DIM);   /* (past LEN: a dot) */
    }
    str_cpy(b, "LEN ", sizeof b);
    fmt_int(b + 4, (int32_t)len);
    mo_text(b, 46, 54, MO_DIM);
    param_format(&TP[P_SDIV], t->p[P_SDIV], b, &unit);
    mo_textr(b, 118, 54, MO_DIM);
    for (i = pg * 16u; i < pg * 16u + 16u && i < len; i++) {   /* the page's pitch range */
        const step_t *st = &seq_steps(t)[i];
        if (step_on(st) && st->n) {
            lo = st->note[0] < lo ? st->note[0] : lo;
            hi = st->note[0] > hi ? st->note[0] : hi;
#if TESS_HAS_POINTER
            for (uint32_t k = 1; k < st->n && k < 4u; k++) {   /* (a mouse's build: a chord's notes at their pitch, so
                                                                 * they count for the range) */
                lo = st->note[k] < lo ? st->note[k] : lo;
                hi = st->note[k] > hi ? st->note[k] : hi;
            }
#endif
        }
    }
    c0 = lo / 12 * 12;
    span = hi - c0 <= 12 ? 12 : hi - c0 <= 24 ? 24 : 36;
    if (lo == hi) c0 = 0, span = 127;
#if TESS_HAS_POINTER
    if (uz_hov.on && uz_hov.pg == pg && uz_hov.tr == song.sel % CORE_TRACKS) {   /* (the mouse over the roll: steady
                                                         * rows, an octave from the C under the notes at least; widened
                                                         * only when a note leaves them) */
        int32_t a = lo <= hi ? lo : (int32_t)last_note, z = lo <= hi ? hi : a;
        if (!uz_hov.held)
            uz_hov.held = 1, uz_hov.c0 = (int16_t)(a / 12 * 12), uz_hov.span = 12;
        if (a < uz_hov.c0 || z > uz_hov.c0 + uz_hov.span) {
            int32_t c = a < uz_hov.c0 ? a / 12 * 12 : uz_hov.c0, top = z > uz_hov.c0 + uz_hov.span ? z : uz_hov.c0 +
                        uz_hov.span;
            uz_hov.c0 = (int16_t)c, uz_hov.span = (int16_t)(top - c <= 12 ? 12 : top - c <= 24 ? 24 : 36);
        }
        c0 = uz_hov.c0, span = uz_hov.span;
    } else {
        uz_hov.held = 0;
    }
    if (send_lane_on()) {                               /* (SHIFT held or latched: the SEND lane in the steps' place) */
        mo_send_lane(t, pg, len, base);
        return;
    }
    if (!cv_under) {                                    /* (a zone over the steps: a click there a note, ui_roll.c) */
        uz_roll.first = (int16_t)(pg * 16u), uz_roll.len = (int16_t)len, uz_roll.c0 = (int16_t)c0;
        uz_roll.span = (int16_t)span, uz_roll.lo = (int16_t)lo, uz_roll.hi = (int16_t)hi;
        uz_begin(UZ_G_PIC);
        uz_add(UZ_G_PIC, UZ_ROLL, 1, base - 26, 118, 33, -1, -1, (int32_t)(pg * 16u), "NOTES", "");
    }
#endif
    for (i = 0; i < 16u; i++) {
        uint32_t si = pg * 16u + i;
        const step_t *st = &seq_steps(t)[si < NSTEP ? si : 0u];
        int32_t x = 3 + (int32_t)i * 7 + (int32_t)(i / 4u) * 2, h;
        if (si >= len) {                                /* past LEN: nothing but a dot */
            mo_px(x + 2, base - 1, MO_DIM);
            continue;
        }
        if (step_on(st) && st->n) {
            uint32_t k;
            h = mo_note_h(st->note[0] - c0, span);
            prev = h;
            mo_fill(x, base - h, 5, h, MO_INK);
#if TESS_HAS_POINTER
            for (k = 1; k < st->n && k < 4u; k++) {     /* a chord's other notes, each at its own pitch (a mouse's
                                                         * build: ui_roll.c picks them there): a line over the bar, a
                                                         * notch cut in it below its top */
                int32_t hk = mo_note_h(st->note[k] - c0, span);
                if (hk < h) mo_hl(x + 1, base - hk, 3, MO_BG);
                else mo_hl(x, base - hk, 5, MO_INK), mo_px(x + 2, base - hk + 1, MO_INK);
            }
#else
            for (k = 1; k < st->n && k < 4u; k++)       /* a chord's other notes */
                mo_hl(x + 1, base - h - 2 * (int32_t)k, 3, MO_INK);
#endif
            if (st->flags & SF_ACCENT) mo_fill(x + 1, base + 2, 3, 2, MO_INK);
            if (st->flags & SF_SLIDE) mo_hl(x + 5, base - h, 2, MO_INK);
            if (st->climb) {                            /* Accumulate: a caret over it, up climbing, down falling */
                int32_t y = base - h - 2 * (int32_t)(st->n < 4u ? st->n - 1u : 3u) - 4, up = step_climb(st) > 0;
                y = y < 61 ? 61 : y;                    /* (under the page tabs) */
                for (k = 0; k < 3u; k++) mo_hl(x + (int32_t)k, y + (up ? 2 - (int32_t)k : (int32_t)k), 5 - 2 * (int32_t)k, MO_INK);
            }
        } else if (st->time == ST_TIE) {
            mo_box(x - 1, base - prev, 6, prev, MO_INK);
        } else {
            mo_hl(x, base - 1, 5, MO_DIM);
        }
        if (song.playing && si == t->seq_idx % len)
            mo_box(x - 1, base - 26, 7, 28, MO_DIM);
        if (si == ui.cursor)
            mo_fill(x, base + 5, 5, 2, MO_INK);
    }
#if TESS_HAS_POINTER
    if (roll_hover_text(b, sizeof b)) {                 /* (the mouse over a step: what a click there does) */
        mo_text(b, 1, 101, MO_DIM);
        return;
    }
#endif
    {                                                   /* the cursor's step in words */
        const step_t *st = &seq_steps(t)[ui.cursor % NSTEP];
        static const char *const TM[3] = {"NOTE", "TIE", "REST"};
        str_cpy(b, "STEP ", sizeof b);
        fmt_int(b + 5, (int32_t)ui.cursor + 1);
        str_cpy(b + str_len(b), ": ", 3);
        if (step_on(st) && st->n) note_name(b + str_len(b), st->note[0]);
        else str_cpy(b + str_len(b), TM[st->time % 3u], 6);
        if (st->flags & SF_ACCENT) str_cpy(b + str_len(b), " ACC", 5);
        if (st->flags & SF_SLIDE) str_cpy(b + str_len(b), " SLD", 5);
        mo_text(b, 1, 101, MO_DIM);
    }
}
/* MATRIX: the tracks along the top (TO) and down the left (FROM), a cell between each pair: no mod a dim outline,
 * mods filled from the left as far as their amounts reach (MOD: how many); the picked cell framed twice */
static void mo_pic_matrix(void)
{
    uint32_t r, k, rb = UI_BANK(mx_from), cb = UI_BANK(mx_to);   /* (8 tracks: the four rows of the picked cell's
                                                                 * FROM and the four columns of its TO) */
    mo_text("FR>TO", 1, 53, MO_DIM);
#if TESS_HAS_POINTER
    if (!cv_under)
        uz_begin(UZ_G_PIC);                             /* (zones: a cell, FROM and TO turned to it, then OPEN) */
#endif
#if CORE_TRACKS > 4
    for (k = 0; k < UI_NT; k++) {
        char n[2] = {(char)('1' + cb + k), 0};
        mo_textc(n, 43 + (int32_t)k * 22, 53, MO_TRK(cb + k));
        n[0] = (char)('1' + rb + k);
        mo_textc(n, 25, 64 + (int32_t)k * 11, MO_TRK(rb + k));
    }
#else
    for (k = 0; k < NTRK; k++) {
        char n[2] = {(char)('1' + k), 0};
        mo_textc(n, 43 + (int32_t)k * 22, 53, MO_TRK(k));
        mo_textc(n, 25, 64 + (int32_t)k * 11, MO_TRK(k));
    }
#endif
    for (r = rb; r < rb + UI_NT; r++)
        for (k = cb; k < cb + UI_NT; k++) {
            int32_t x = 33 + (int32_t)(k - cb) * 22, y = 62 + (int32_t)(r - rb) * 11;
            uint32_t lv = mx_level(r, k);
            if (r == mx_from && k == mx_to)
                mo_box(x - 1, y - 1, 22, 11, MO_HOT);
#if TESS_HAS_POINTER
            {
                char nm[8] = {'T', (char)('1' + r), '>', 'T', (char)('1' + k), 0};
                uz_cell(UZ_G_PIC, x - 1, y - 1, 22, 11, EN_K1, (int32_t)r - (int32_t)mx_from, EN_K2,
                        (int32_t)k - (int32_t)mx_to, nm, lv ? "OPEN" : "--");
            }
#endif
            mo_box(x, y, 20, 9, lv ? MO_TRK(r) : mo_tdim(r));
            if (lv)
                mo_fill(x + 1, y + 1, 1 + (int32_t)lv * 17 / 8, 7, MO_TRK(r));
        }
}
/* the drum grid's lanes from row y0, dy cells apart (lanes first .. first + n - 1): the lane's name at the left (the
 * lane picked inverted), the bank's 16 steps: a hit a 5 x 5 square (accented) or 3 x 3, none a dot (on the beats ink);
 * the cursor framed; the playhead a bar over the rows at y0 - 2 */
static void mo_lanes_draw(const track_t *t, int32_t y0, int32_t dy, uint32_t first, uint32_t n)
{
    uint32_t l, i, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u;
    for (l = first; l < first + n && l < NLANE; l++) {
        int32_t y = y0 + (int32_t)(l - first) * dy;
        int sel = l == ui.lane;
        char a[8], b[4];
        mo_ascii(a, drum_lane_abbr(t, l), sizeof a);
        mo_cut(b, a, 2);
        if (sel) mo_inv(b, 2, y);
        else mo_text(b, 2, y, MO_DIM);
        for (i = 0; i < 16u && base + i < len; i++) {
            const step_t *st = &seq_steps(t)[base + i];
            uint32_t bit = 1u << l;
            int32_t x = 18 + (int32_t)i * 6 + (int32_t)(i / 4u);
            if (step_lanes(st) & bit) {
                if (step_accents(st) & bit) mo_fill(x, y + 1, 5, 5, MO_INK);
                else mo_fill(x + 1, y + 2, 3, 3, MO_INK);
            } else {
                mo_px(x + 2, y + 3, i % 4u == 0u || sel ? MO_INK : MO_DIM);
            }
            if (sel && base + i == ui.cursor)
                mo_box(x - 1, y, 7, 7, MO_INK);
        }
    }
    if (song.playing && t->seq_idx < len && t->seq_idx / 16u == ui.bank) {
        i = t->seq_idx % 16u;
        mo_hl(18 + (int32_t)i * 6 + (int32_t)(i / 4u), y0 - 2, 5, MO_INK);
    }
}
/* DRUM HIT's picture (under the dials): six lanes round the one picked, 9 cells apart */
static void mo_pic_grid(const track_t *t)
{
    uint32_t first = ui.lane > 2u ? ui.lane - 2u : 0u;
    if (first > NLANE - 6u) first = NLANE - 6u;
    mo_lanes_draw(t, 55, 9, first, 6);
}
/* the drum grid's own page (pv_draw PV_GRID): all eight lanes, 10 cells apart, rows 11 .. 97 */
static void mo_grid_panel(void)
{
    int32_t top;
#if TESS_HAS_POINTER
    if (!cv_under) {                                    /* (a zone over the lanes, a hit a click: ui_roll.c lane_do) */
        uz_begin(UZ_G_PIC);
        uz_add(UZ_G_PIC, UZ_ROLL, 16, PV_GRID_Y / 2 + 4, 102, NLANE * 10, -1, -1, 0x4000, "GRID", "");
    }
#endif
    for (top = 0; top < PV_GRID_H; top += 120) {
        int32_t sh = PV_GRID_H - top < 120 ? PV_GRID_H - top : 120;
        cv_begin(240, (uint32_t)sh, MO_BG);
        cv_oy = -top;
        mo_lanes_draw(TSEL, 4, 10, 0, NLANE);
        cv_oy = 0;
        cv_blit(0, (uint32_t)(PV_GRID_Y + top));
    }
}
/* BOUNCE: the box, its walls hit on the last step drawn twice as thick; the balls, discs, 0..255 running from touching
 * one thick wall to touching the other, a ball that hit a wall on the last step drawn there (gen_bounce_touch; the
 * model keeps it where it bounced back to), so it meets the wall on the step its note plays. FALL (BALLS past 4): the floor
 * (thick on a landing), the leaves tilted as they sway, a landed one flat on the floor (dim as it rests, a bass leaf
 * hollow), a gust's streaks dashed across the box */
static void mo_pic_bounce(const gen_bounce_t *b)
{
    static const uint8_t LEAF[3][2] = {{1, 2}, {0, 4}, {1, 2}};   /* (a row's first cell and length) */
    uint32_t w = b->hit, n = b->balls >= 1u && b->balls <= GEN_BOUNCE_MAX ? b->balls : 1u, k;
#if TESS_HAS_POINTER
    if (!cv_under && mo_knob_named("BALLS") >= 0) {     /* (zones: the picture: a click a ball more, a right-click
                                                         * one less, the wheel either way) */
        uz_begin(UZ_G_PIC);
        uz_add(UZ_G_PIC, UZ_POINT, 1, 52, 118, 55, -1, mo_knob_named("BALLS"), 0x200, "BALLS", "");
    }
#endif
    if (b->balls == GEN_BOUNCE_FALL) {
        mo_fill(2, w ? 105 : 106, 116, w ? 2 : 1, w ? MO_INK : MO_DIM);
        if (b->gust)
            for (k = 0; k < 4u; k++) {
                int32_t gx = 4 + (int32_t)b->lx[k * 2u] * 90 / 255 + (b->angle > 45u ? -4 : 4) * (int32_t)b->gust;
                mo_dash(gx < 2 ? 2 : gx, 56 + (int32_t)((b->ly[k * 2u] + 97u * k) & 255u) * 40 / 255, 12, MO_DIM);
            }
        for (k = 0; k < GEN_FALL_LEAVES; k++) {
            int32_t lx = 3 + (int32_t)b->lx[k] * 110 / 255, ly = 101 - (int32_t)b->ly[k] * 46 / 255, r;
            int tilt = (((int32_t)b->ly[k] + (int32_t)k * 40) & 63) < 32;
            if (b->lt[k]) {                              /* landed */
                if (b->lv[k] & 0x80u) mo_box(lx, 103, 4, 2, b->lt[k] > 3u ? MO_INK : MO_DIM);
                else mo_fill(lx, 103, 4, 2, b->lt[k] > 3u ? MO_INK : MO_DIM);
                continue;
            }
            for (r = 0; r < 3; r++)
                mo_hl(tilt ? lx + LEAF[r][0] + r - 1 : lx + 1 - r + LEAF[r][0], ly + r, LEAF[r][1], MO_INK);
        }
        return;
    }
    mo_fill(2, 53, 116, w & 8u ? 2 : 1, w & 8u ? MO_INK : MO_DIM);                      /* top */
    mo_fill(2, w & 1u ? 105 : 106, 116, w & 1u ? 2 : 1, w & 1u ? MO_INK : MO_DIM);      /* floor */
    mo_fill(2, 53, w & 2u ? 2 : 1, 54, w & 2u ? MO_INK : MO_DIM);                       /* left */
    mo_fill(w & 4u ? 116 : 117, 53, w & 4u ? 2 : 1, 54, w & 4u ? MO_INK : MO_DIM);      /* right */
    for (k = n; k-- > 0;) {
        uint32_t t = gen_bounce_touch(b, k);
        int32_t x = t & 2u ? 0 : t & 4u ? 255 : b->x[k], y = t & 1u ? 0 : t & 8u ? 255 : b->y[k];
        mo_disc(6 + x * 107 / 255, 102 - y * 45 / 255, 2, MO_INK);
    }
}
/* AWAKE: loop A (the notes) as bars 1..8 high over loop B (their lift) as its figure, 16 steps each; a rest a dash,
 * past a loop's length a dim line; the steps playing solid, the others outlined; the step the keys picked framed */
static void mo_pic_awake(const gen_awake_t *a)
{
    uint32_t la = a->len_a ? a->len_a : 1u, lb = a->len_b ? a->len_b : 1u, i;
    uint32_t ca = (a->pos_a + la - 1u) % la, cb = (a->pos_b + lb - 1u) % lb;
    char b[16];
    for (i = 0; i < 16u; i++) {
        int32_t x = 2 + (int32_t)i * 7 + (int32_t)(i / 4u);
        uint32_t va = gen_awake_a(a, i), vb = gen_awake_b(a, i);
        int on_a = song.playing && i == ca, on_b = song.playing && i == cb;
        if (i >= la) mo_hl(x, 80, 6, MO_DIM);
        else if (!va) mo_fill(x, 79, 6, 2, on_a ? MO_INK : MO_DIM);
        else {
            int32_t h = 3 + ((int32_t)va - 1) * 21 / 7;
            if (on_a) mo_fill(x, 81 - h, 6, h, MO_INK);
            else mo_box(x, 81 - h, 6, h, MO_INK);
        }
        if (i >= lb) mo_hl(x, 92, 6, MO_DIM);
        else {
            char d[2] = {(char)('0' + (vb > 7u ? 7u : vb)), 0};
            if (on_b) mo_inv(d, x + 1, 85);
            else mo_text(d, x + 1, 85, vb ? MO_INK : MO_DIM);
        }
        if (a->edit && (a->edit & 15u) == i)
            mo_box(x - 1, 54, 8, 40, MO_INK);
    }
    str_cpy(b, "A ", sizeof b);
    fmt_int(b + 2, la);
    str_cpy(b + str_len(b), "  +B ", 6);
    fmt_int(b + str_len(b), lb);
    mo_text(b, 1, 101, MO_DIM);
}
/* POLY: the four rhythms a row each: its divider (the one RHY picks inverted; OFF dim), the bar's 16 steps, a tick where
 * it lands (solid when it fires at the step playing); the step playing underlined; under them the four notes, a bar
 * each at its pitch, the one playing solid */
static void mo_pic_poly(const gen_poly_t *p)
{
    uint32_t n = 7u * (p->span >= 1u && p->span <= 3u ? p->span : 1u), now = (p->tick + GEN_POLY_WRAP - 1u) % GEN_POLY_WRAP;
    uint32_t base = now - now % 16u, r, i;
    for (r = 0; r < 4u; r++) {
        uint32_t d = p->div[r];
        int32_t y = 54 + (int32_t)r * 10;
        char lb[4] = "OFF";
        if (d) lb[0] = '/', fmt_int(lb + 1, d);
        if (r == (p->sel & 3u)) mo_inv(lb, 2, y);
        else mo_text(lb, 2, y, d ? MO_INK : MO_DIM);
        for (i = 0; i < 16u; i++) {
            int32_t x = 22 + (int32_t)i * 6 + (int32_t)(i / 4u);
            uint32_t st = base + i, cur = song.playing && st == now;
            if (d && st % d == 0u) {
                if (cur) mo_fill(x, y, 5, 7, MO_INK);
                else mo_box(x, y, 5, 7, MO_INK);
            } else {
                mo_px(x + 2, y + 6, MO_DIM);
            }
            if (cur && r == 0u) mo_hl(x, 94, 5, MO_INK);
        }
    }
    for (i = 0; i < 4u; i++) {
        int32_t x = 22 + (int32_t)i * 25, h = 2 + (int32_t)(p->pitch[i] > n - 1u ? n - 1u : p->pitch[i]) * 9 / (int32_t)(n - 1u);
        if (i == p->pos) mo_fill(x, 107 - h, 22, h, MO_INK);
        else mo_box(x, 107 - h, 22, h, MO_INK);
    }
}
/* an arrowhead w px long, its point at x, y + 3, facing right (dx 1) or left (-1) */
static void mo_qd_head(int32_t x, int32_t y, int32_t w, int32_t dx, uint16_t c)
{
    int32_t k;
    for (k = 0; k < w; k++)
        mo_vl(x - dx * k, y + 3 - k, 2 * k + 1, c);
}
/* QUAD: the grid the tracks share, a row a track: T1 and its DIR (an arrowhead the way it goes, back and forth a double
 * arrow, RAND two dots, HOLD a bar), its four cells (a bar its pitch, a rest a dash; the cell it plays solid), its RANGE
 * (a tick an octave, stacked; 1 either side a tick and a dot) and LINKs (a dot a track, solid when linked); a row not in
 * QUAD dim. Over each column its MOVE (a triangle the way it goes, RAND two dots, STOP a dash), under it its EVERY; the
 * column OCT- edits marked */
static void mo_pic_quad(uint32_t tr)
{
    int layer = quad_cols_on();
    uint32_t r, i, k;
    for (i = 0; i < 4u; i++) {
        int32_t x = 30 + (int32_t)i * 18, cx = x + 7;
        uint32_t mv = tessera.qcol[i] & 3u;
        int sel = layer && i == (tessera.qcol_sel & 3u);
        uint16_t c = sel || mv ? MO_INK : MO_DIM;
        char e[4] = {'/', 0, 0, 0};
        if (mv == GEN_QC_DOWN || mv == GEN_QC_UP)
            for (k = 0; k < 3u; k++)
                mo_hl(cx - 2 + (int32_t)k, mv == GEN_QC_DOWN ? 53 + (int32_t)k : 55 - (int32_t)k, 5 - 2 * (int32_t)k, c);
        else if (mv == GEN_QC_RAND) {
            mo_px(cx - 2, 53, c);
            mo_px(cx + 2, 55, c);
        } else
            mo_hl(cx - 2, 54, 5, c);
        fmt_int(e + 1, tessera_quad_every(i));
        mo_textc(e, cx + 1, 101, c);
        if (sel) mo_hl(x, 57, 16, MO_INK);
    }
#if TESSERA_TRACKS > 4                                  /* (8 tracks: the selected track's four, T1..T4 or T5..T8, as
                                                         * HOME's banks; all eight do not fit over the footer) */
    for (r = tr & ~3u; r < (tr & ~3u) + 4u && r < TESSERA_TRACKS; r++) {
        const gen_quad_t *q = tessera_quad(r);
        int on = tessera.mode[r] == TESS_ENG_QUAD;
        int32_t y = 59 + (int32_t)(r & 3u) * 10;
#define MO_QL_DX 2                                      /* (eight LINK dots under the RANGE: 2 apart) */
#else
    for (r = 0; r < TESSERA_TRACKS; r++) {
        const gen_quad_t *q = tessera_quad(r);
        int on = tessera.mode[r] == TESS_ENG_QUAD;
        int32_t y = 59 + (int32_t)r * 10;
#define MO_QL_DX 4
#endif
        uint16_t c = on ? MO_TRK(r) : mo_tdim(r);
        char lb[3] = {'T', (char)('1' + r), 0};
#if TESS_HAS_POINTER
        if (!cv_under) {                                /* (zones: a row, its track picked) */
            if (r == (TESSERA_TRACKS > 4 ? (tr & ~3u) : 0u))
                uz_begin(UZ_G_PIC);
            uz_add(UZ_G_PIC, UZ_TRACK, 0, y - 1, 120, 10, -1, -1, (int32_t)r, lb, "");
        }
#endif
        if (r == tr) mo_invc(lb, 2, y, MO_TRK(r));
        else mo_text(lb, 2, y, c);
        switch (q->dir) {
        case GEN_QD_FWD: mo_qd_head(22, y, 4, 1, c); break;
        case GEN_QD_BACK: mo_qd_head(19, y, 4, -1, c); break;
        case GEN_QD_PEND: mo_qd_head(16, y, 3, -1, c); mo_hl(19, y + 3, 5, c); mo_qd_head(26, y, 3, 1, c); break;
        case GEN_QD_RAND: mo_fill(18, y + 1, 2, 2, c); mo_fill(22, y + 4, 2, 2, c); break;
        default: mo_fill(17, y + 2, 8, 3, c); break;   /* (HOLD) */
        }
        k = q->range == GEN_QR_FULL ? 3u : q->range == GEN_QR_TWO ? 2u : 1u;
        while (k--)
            mo_hl(102, y + 6 - 2 * (int32_t)k, 9, c);
        if (q->range == GEN_QR_LOW)
            mo_px(106, y + 3, c);
        for (k = 0; k < TESSERA_TRACKS; k++)            /* (its LINKs, under the RANGE) */
            if (k != r) mo_px(102 + (int32_t)k * MO_QL_DX, y + 8, on && ((q->link >> k) & 1u) ? MO_TRK(k) : mo_tdim(k));
        for (i = 0; i < 4u; i++) {
            int32_t x = 30 + (int32_t)i * 18, v = q->cell[i] > 21u ? 21 : q->cell[i], h;
            int cur = on && i == q->pos;
            mo_hl(x, y + 8, 16, mo_tdim(r));
            if (!v) {
                mo_hl(x + 5, y + 6, 6, cur ? MO_TRK(r) : c);
                continue;
            }
            h = 2 + (v - 1) * 5 / 20;
            if (cur) mo_fill(x, y + 7 - h, 16, h, MO_TRK(r));
            else mo_box(x, y + 7 - h, 16, h, c);
        }
    }
}
/* CONSTELLATION: the sky scrolling left, the far two layers dim dots; the front layer's stars a plus their size (bright
 * ones and the ones heard ink, the others ahead ink and behind dim); behind the ship the stars it heard joined; the ship
 * mid-sky, its thruster flickering, the brackets SIZE rows round it (dim when the loop plays), the star sounding ringed.
 * LOCK up: the loop under the sky, its stars joined, the one played ringed, a mark where LEN ends it.
 * In a MOSAIC kind of palette the sky takes its four inks, as LANDSCAPE does: a star the ink of its size, the far
 * layers dim, the constellation's lines and the ship's brackets inks of their own, the ship the palette's white. A one-ink
 * palette: its ink and its dim, as before (its four inks are its ink, mo_tdim its dim) */
static void mo_pic_constel(uint32_t tr)
{
    const gen_constel_t *g = tessera_constel(tr);
    int lock = tessera.evolve[tr].lock != 0;
    int32_t top = 54, sh = lock ? 32 : 52, cw = 7, sx = 4 + 7 * cw + 3, row = g->ship >> 8;
    int32_t wd = g->size > 7u ? 7 : (int32_t)g->size, i, px = 0, py = 0, pv = 0;
#define MCS_Y(r) (top + sh - 2 - (int32_t)(r) * (sh - 4) / (int32_t)(GEN_CS_ROWS - 1u))
    for (uint32_t l = 2; l > 0; l--)
        for (i = -7; i < 9; i++) {
            uint32_t st = gen_cs_star(g->sky, ((uint32_t)g->col >> l) + (uint32_t)i, l, 30u);
            if (st) mo_px(sx + i * cw + (int32_t)l, MCS_Y((st & 15u) - 1u), mo_tdim(1u + l));
        }
    for (i = -7; i <= 0; i++) {                         /* (the constellation behind the ship: its lines first) */
        uint32_t st = gen_cs_star(g->sky, (uint32_t)g->col + (uint32_t)i, 0, g->dens);
        int32_t y;
        if (!st || !((g->trail >> (uint32_t)-i) & 1u)) continue;
        y = MCS_Y((st & 15u) - 1u);
        if (pv) mo_line(px, py, sx + i * cw, y, MO_TRK(2u));
        px = sx + i * cw, py = y, pv = 1;
    }
    for (i = -7; i < 9; i++) {
        uint32_t st = gen_cs_star(g->sky, (uint32_t)g->col + (uint32_t)i, 0, g->dens);
        int32_t x = sx + i * cw, y, a;
        int heard = i <= 0 && ((g->trail >> (uint32_t)-i) & 1u);
        uint16_t c;
#if GEN_CS_PLANET
        uint32_t pl = gen_cs_planet(g, (uint32_t)g->col + (uint32_t)i);
        if (pl) {                                       /* (the planet: a disc, its ring across; ringed again while its
                                                         * figure plays) */
            y = MCS_Y((pl & 15u) - 1u);
            mo_disc(x, y, 2, MO_HOT);
            mo_hl(x - 5, y + 1, 11, MO_HOT);
            if (g->fly & 8u) mo_circ(x, y, 5, MO_HOT);
            continue;
        }
#endif
        if (!st) continue;
        y = MCS_Y((st & 15u) - 1u);
        a = 1 + (int32_t)((st >> 6) & 3u) / 2;
        c = heard || (st >> 4) & 2u || i >= 0 ? MO_TRK((st >> 6) & 3u) : mo_tdim((st >> 6) & 3u);
        mo_hl(x - a, y, 2 * a + 1, c);
        mo_vl(x, y - a, 2 * a + 1, c);
        if (!i && g->caught && !GEN_CS_FLY(g)) mo_circ(x, y, 4, MO_HOT);
    }
    {
        int32_t y = MCS_Y(row), yt = MCS_Y(row + wd > 14 ? 14 : row + wd) - 2, yb = MCS_Y(row - wd < 0 ? 0 : row - wd) + 2;
        uint16_t bc = g->held ? mo_tdim(3u) : MO_TRK(3u);
        mo_hl(sx - 2, yt, 5, bc); mo_px(sx - 2, yt + 1, bc); mo_px(sx + 2, yt + 1, bc);
        mo_hl(sx - 2, yb, 5, bc); mo_px(sx - 2, yb - 1, bc); mo_px(sx + 2, yb - 1, bc);
#if TESS_HAS_POINTER
        if (!cv_under) {                                /* (zones: the ship dragged up and down its Y; a bracket
                                                         * dragged away from it, SIZE wider; up-down only (0x400),
                                                         * the track's TX_* itself whichever knob layer shows (0x800) */
            uz_begin(UZ_G_PIC);
            uz_add(UZ_G_PIC, UZ_POINT, sx - 13, y - 3, 10, 7, -1, TX_CS_Y, 0xC00, "Y", "");
            uz_add(UZ_G_PIC, UZ_POINT, sx - 3, yt - 2, 7, 5, -1, TX_CS_SIZE, 0xC00, "SIZE", "");
            uz_add(UZ_G_PIC, UZ_POINT, sx - 3, yb - 2, 7, 5, -1, TX_CS_SIZE, 0xC00 | 2, "SIZE", "");
        }
#endif
        mo_hl(sx - 11, y, 7, MO_HOT);                   /* the ship, a triangle nose right, and its thruster */
        mo_hl(sx - 11, y - 1, 5, MO_HOT); mo_hl(sx - 11, y + 1, 5, MO_HOT);
        mo_hl(sx - 11, y - 2, 3, MO_HOT); mo_hl(sx - 11, y + 2, 3, MO_HOT);
        mo_hl(sx - 13 - (int32_t)(g->col & 1u), y, 1 + (int32_t)(g->col & 1u), MO_DIM);
        if (g->filled && song.playing) {                /* (FILL ARP: a hollow diamond at the note it played) */
            int32_t fy = MCS_Y(g->filled - 1u);
            mo_px(sx, fy - 2, MO_INK); mo_px(sx, fy + 2, MO_INK); mo_px(sx - 2, fy, MO_INK); mo_px(sx + 2, fy, MO_INK);
            mo_px(sx - 1, fy - 1, MO_INK); mo_px(sx + 1, fy - 1, MO_INK); mo_px(sx - 1, fy + 1, MO_INK); mo_px(sx + 1, fy + 1, MO_INK);
        }
    }
#undef MCS_Y
    if (lock) {
        int32_t ly = 92, lh = 12;
        uint32_t now = song.playing && g->held ? (uint32_t)g->held - 1u : 16u, n = g->len >= 1u && g->len <= 16u ? g->len : 16u, k;
        int32_t qx = -1, qy = 0;
        mo_dash(4, 89, 112, MO_DIM);
        if (n < 16u) mo_vl(4 + (int32_t)n * cw, ly - 1, lh + 3, MO_INK);
        for (k = 0; k < n; k++) {
            uint32_t v = g->loop[k];
            int32_t x = 4 + (int32_t)k * cw + cw / 2, y;
            if (!(v & 15u)) {
                if (k == now) mo_fill(x - 1, ly + lh, 3, 2, MO_INK);
                continue;
            }
            y = ly + lh - (int32_t)((v & 15u) - 1u) * lh / (int32_t)(GEN_CS_ROWS - 1u);
            if (qx >= 0) mo_line(qx, qy, x, y, mo_tdim(2u));
            qx = x, qy = y;
            mo_fill(x - 1, y - 1, 3, 3, MO_TRK((v >> 6) & 3u));
            if (k == now) mo_circ(x, y, 3, MO_HOT);
        }
    }
}
/* SERIES: the next 16 degrees as bars (the one playing solid), a dim line joining their tops behind them; the loop's
 * length bracketed under them, LOOP OFF dashed (the series running on) */
static void mo_pic_series(const gen_series_t *g)
{
    gen_series_t p = *g;                                /* (from the step just played) */
    int32_t px = -1, py = 0;
    uint32_t k;
    if (p.n) p.n--;
    for (int pass = 0; pass < 2; pass++)
        for (k = 0; k < 16u; k++) {
            uint32_t d = gen_sr_degree(&p, k);
            int32_t x = 4 + (int32_t)k * 7, h = 2 + (int32_t)d * 38 / 14, y = 97 - h;
            if (!pass) {
                if (px >= 0) mo_line(px, py, x + 2, y, MO_DIM);
                px = x + 2, py = y;
            } else if (song.playing && g->n && k == 0u) mo_fill(x, y, 5, h, MO_INK);
            else mo_box(x, y, 5, h, MO_INK);
        }
    if (g->loop) {
        int32_t w = (int32_t)g->loop * 7 - 2;
        mo_hl(4, 103, w, MO_INK);
        mo_vl(4, 100, 4, MO_INK);
        mo_vl(4 + w - 1, 100, 4, MO_INK);
    } else
        mo_dash(4, 103, 110, MO_DIM);
}
#if TESS_CELLS
/* CELLS (after Anemoia's TREE, HijolGit/Anemoia, GPL-3.0): the generations as a tree that grows, the trunk the oldest,
 * each generation a level of branches up from the one under it, a live cell a branch from where its cell was a level
 * down (a dead one there: from the nearest live one, or the trunk); the newest on top grows out over the first steps
 * round, the cell playing lit, a bud at each tip. Sown anew (dead, or stuck): a sapling again */
static void mo_pic_cells(const gen_cells_t *g)
{
    const int32_t cx = 60, ground = 104, trunk = 8, step = 4;
    uint32_t nh = g->gen < GEN_CL_HIST ? g->gen : GEN_CL_HIST, nlev = nh + 1u, lv, i;
    uint32_t now = (g->pos + GEN_CL_W - 1u) % GEN_CL_W, grow = song.playing && g->run ? (now + 1u) * 256u / 4u : 256u;
    int32_t px[GEN_CL_W], ppx[GEN_CL_W], has_prev = 0, top_y = ground - trunk;
    if (grow > 256u) grow = 256u;
    mo_hl(cx - 50, ground, 100, MO_DIM);                /* the ground */
    mo_fill(cx - 1, top_y, 3, trunk, MO_INK);           /* the trunk */
    for (lv = 0; lv < nlev; lv++) {                     /* from the oldest kept (the lowest) up to the row now */
        uint32_t row = lv == nlev - 1u ? g->row : g->hist[nlev - 2u - lv], top = lv == nlev - 1u;
        int32_t y = top_y - (int32_t)(lv + 1u) * step, wide = 16 + (int32_t)(lv + 1u) * 100 / (int32_t)(GEN_CL_HIST + 1u);
        uint16_t c = lv + 3u < nlev ? MO_DIM : MO_INK;
        for (i = 0; i < GEN_CL_W; i++) {
            int32_t x = cx + ((int32_t)(i * 2u + 1u) - (int32_t)GEN_CL_W) * wide / (int32_t)(2u * GEN_CL_W), fx = cx,
                    fy = top_y, d, best = -1;
            px[i] = (row >> i & 1u) ? x : -1;
            if (px[i] < 0) continue;
            if (has_prev) {                             /* from its cell a level down, or the nearest live one */
                for (d = 0; d < (int32_t)GEN_CL_W && best < 0; d++) {
                    if ((int32_t)i - d >= 0 && ppx[i - (uint32_t)d] >= 0) best = (int32_t)i - d;
                    else if (i + (uint32_t)d < GEN_CL_W && ppx[i + (uint32_t)d] >= 0) best = (int32_t)i + d;
                }
                if (best >= 0) fx = ppx[best], fy = y + step;
            }
            if (top) {                                  /* the newest: growing out, the cell playing lit */
                int hot = song.playing && g->run && i == now;
                int32_t ex = fx + (x - fx) * (int32_t)grow / 256, ey = fy + (y - fy) * (int32_t)grow / 256;
                mo_line(fx, fy, ex, ey, hot ? MO_HOT : MO_INK);
                if (hot) mo_fill(ex - 2, ey - 2, 5, 5, MO_HOT);
                else if (grow >= 256u) mo_fill(x - 1, y - 1, 3, 3, MO_INK);   /* (a bud) */
            } else {
                mo_line(fx, fy, x, y, c);
                if (lv + 3u < nlev) mo_line(fx + 1, fy, x + 1, y, c);   /* (the old wood: thicker) */
            }
        }
        for (i = 0, has_prev = 0; i < GEN_CL_W; i++) ppx[i] = px[i], has_prev |= px[i] >= 0;
    }
}
#endif
#if TESS_GROW
/* GROW: the plant drawn as Flora draws it, a turtle walking the same rewriting (gen.c gen_gw_sym) from the ground up,
 * a line a step (F or G), turning by the plant's own angle on + and - (FLIP's turned round), round on | (as Grow
 * draws it: the notes' + and - swap there, the picture's do not), r and ! from the same stream as the notes; scaled
 * to fit. Played so far in ink, the step now lit, the rest still to grow dim. At most
 * 600 steps drawn (a big plant's first) */
static int32_t mo_gw_sin(int32_t a)                     /* sine of a (4096 a circle), x 127 */
{
    int32_t f = a & 15;
    return (mo_sin(a >> 4) * (16 - f) + mo_sin((a >> 4) + 1) * f) / 16;
}
static void mo_pic_grow(const gen_grow_t *g)
{
    const gen_gw_plant_t *p = &GEN_GW_PLANT[g->plant % GEN_GW_PLANTS];
    const int32_t L = 16, x0 = 6, W = 108, yb = 104, H = 54;   /* (under the dotted line at 46) */
    int32_t minx = 0, maxx = 0, miny = 0, maxy = 0, sc = 1, ox = 0, bx[GEN_GW_BR], by[GEN_GW_BR], ba[GEN_GW_BR];
    for (int pass = 0; pass < 2; pass++) {
        gen_grow_t w = *g;
        int32_t x = 0, y = 0, a = 3072, t = p->turn, sp = 0, d;
        uint32_t c, seg = 0;
        gen_gw_walk(&w);                                /* (as grown so far: AGE's generations kept) */
        while (seg < 600u && (c = gen_gw_sym(&w)) != 0u) {
            switch (c) {
            case 'F': case 'G': {
                int32_t nx = x + mo_gw_sin(a + 1024) * L, ny = y + mo_gw_sin(a) * L;
                if (!pass) {
                    minx = nx < minx ? nx : minx, maxx = nx > maxx ? nx : maxx;
                    miny = ny < miny ? ny : miny, maxy = ny > maxy ? ny : maxy;
                } else {
                    uint16_t ink = seg + 1u == g->n && song.playing ? MO_HOT : seg < g->n ? MO_INK : MO_DIM;
                    int32_t X0 = x0 + ox + ((x - minx) * sc >> 16), Y0 = yb - ((maxy - y) * sc >> 16);
                    int32_t X1 = x0 + ox + ((nx - minx) * sc >> 16), Y1 = yb - ((maxy - ny) * sc >> 16);
                    mo_line(X0, Y0, X1, Y1, ink);
                    if (ink == MO_HOT) mo_fill(X1 - 1, Y1 - 1, 3, 3, MO_HOT);
                }
                x = nx, y = ny, seg++;
                break;
            }
            case '+': case '-':
                d = (c == '-') ^ (w.flip >> (w.pm & 7u) & 1u) ? t : -t;
                w.pm++;
                a = (a + d) & 4095;
                break;
            case '[':
                if (sp < (int32_t)GEN_GW_BR) bx[sp] = x, by[sp] = y, ba[sp] = a;
                sp++;
                break;
            case ']':
                if (!sp) break;
                sp--;
                d = sp < (int32_t)GEN_GW_BR ? sp : (int32_t)GEN_GW_BR - 1;
                x = bx[d], y = by[d], a = ba[d];
                break;
            case '|': a = (a + 2048) & 4095; break;
            case 'r': a = (a + ((int32_t)gen_rnd(&w.rs, 3u) - 1) * t) & 4095; break;
            case '!': a = (a + ((int32_t)gen_rnd(&w.rs, 5u) - 2) * t) & 4095; break;
            default: break;
            }
        }
        if (!pass) {                                    /* (fit both ways, a step 12 pixels at most; centred. In 32 bits:
                                                         * 600 steps of 16 x 127 times the cap, 387, stay under 2^31) */
            int32_t bw = maxx - minx, bh = maxy - miny, sw = bw ? W * 65536 / bw : 1 << 30,
                    sh = bh ? H * 65536 / bh : 1 << 30, cap = 12 * 65536 / (127 * L);
            sc = sw < sh ? sw : sh;
            sc = sc < cap ? sc : cap;
            ox = (W - (bw * sc >> 16)) / 2;
        }
    }
    mo_hl(x0, yb + 1, W, MO_DIM);                        /* (the ground) */
}
#endif
/* a chord's name in a card x .. x + w - 1 from row y: on one line when it fits, else the root over its quality, "maj"
 * as "M" and "m7b5" as o slashed when the card is narrow; the small letters kept (Am7) */
static void mo_chord_card(char *b, int32_t x, int32_t w, int32_t y, uint16_t c)
{
    uint32_t rl = b[1] == '#' || b[1] == 'b' ? 2u : 1u, m = (uint32_t)(w - 2) / 6u;
    char r[3] = {b[0], rl > 1u ? b[1] : 0, 0}, *q = b + rl;
    TEXT_CASE(1);
    if (str_len(b) <= m) {
        mo_textc(b, x + w / 2, y + 4, c);
    } else {
        if (str_len(q) > m && q[0] == 'm' && q[1] == 'a' && q[2] == 'j') q[2] = 'M', q += 2;
        if (str_len(q) > m && q[0] == 'm' && q[1] == '7' && q[2] == 'b' && q[3] == '5') q[0] = (char)0xF8, q[2] = 0;
        if (str_len(q) > m) q[m] = 0;
        mo_textc(r, x + w / 2, y, c);
        mo_textc(q, x + w / 2, y + 8, c);
    }
    TEXT_CASE(0);
}
/* CHORD: the progression as cards (the one playing solid, a bar under it for how far through it is), then an octave
 * of keys from C, the playing chord's notes solid, its root with a notch */
static void mo_pic_chord(uint32_t tr)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    const gen_chord_t *g = tessera_chord(tr);
    uint32_t n = gen_chord_len(g), cur = g->n ? g->idx : 0u, pcs = 0, len = gen_chord_steps(g, tess_steps_per_bar(&trk[tr]));
    uint32_t i, k;
    int32_t cw = 116 / (int32_t)(n ? n : 1u);
    char b[12];
#if TESS_HAS_POINTER
    int user = g->prog == GEN_CH_USER;                  /* (USER: a zone a card, and a "+" card while there is room) */
    if (user && n < GEN_CH_USER_N) {
        cw = 116 / (int32_t)(n + 1u);
        mo_box(2 + (int32_t)n * cw, 53, cw - 1, 18, MO_DIM);
        mo_textc("+", 2 + (int32_t)n * cw + cw / 2, 59, MO_DIM);
    }
    uz_begin(UZ_G_PIC);
    if (user && n < GEN_CH_USER_N)
        uz_add(UZ_G_PIC, UZ_CHORD, 2 + (int32_t)n * cw, 53, cw - 1, 18, -1, -1, (int32_t)n, "+", "ADD A CHORD");
#endif
    for (i = 0; i < n; i++) {
        int32_t x = 2 + (int32_t)i * cw;
        uint32_t at = tessera_chord_at(tr, i, b), on = i == cur;
        for (char *q = b; *q; q++)                      /* ("dim" as its symbol: B degree, C degree 7) */
            if (q[0] == 'd' && q[1] == 'i' && q[2] == 'm') {
                q[0] = (char)0xB0;
                for (char *s2 = q + 1; (s2[0] = s2[2]) != 0; s2++) ;
                break;
            }
        if (on) pcs = at, mo_fill(x, 53, cw - 1, 18, MO_INK);
        else mo_box(x, 53, cw - 1, 18, MO_DIM);
#if TESS_HAS_POINTER
        if (user) {
            char nm[16] = "CHORD ";
            fmt_int(nm + 6, (int32_t)i + 1);
            uz_add(UZ_G_PIC, UZ_CHORD, x, 53, cw - 1, 18, -1, -1, (int32_t)i, nm, b);
        }
#endif
        mo_chord_card(b, x, cw - 1, 55, on ? MO_BG : MO_INK);
#if TESS_CH_RHY
        if (on && song.playing && g->n) {               /* (RHYTHM: this chord's own length) */
            uint32_t in, cl, bt = tess_steps_per_bar(&trk[tr]) / 4u;
            gen_chord_slot(g, g->n - 1u, len, bt ? bt : 1u, &in, &cl);
            mo_hl(x, 73, (cw - 1) * (int32_t)(in + 1u) / (int32_t)cl, MO_INK);
        }
#else
        if (on && song.playing && g->n)
            mo_hl(x, 73, (cw - 1) * (int32_t)((g->n - 1u) % len + 1u) / (int32_t)len, MO_INK);
#endif
    }
    for (k = 0; k < 12u; k++) {
        int32_t x = 4 + (int32_t)k * 9, y = BLACK[k] ? 78 : 86;
        uint32_t lit = (pcs >> k) & 1u, root = k == (pcs >> 12);
        if (lit) mo_fill(x, y, 8, 107 - y - (BLACK[k] ? 8 : 0), MO_INK);
        else mo_box(x, y, 8, 107 - y - (BLACK[k] ? 8 : 0), MO_DIM);
        if (lit && root) mo_fill(x + 3, y + 2, 2, 3, MO_BG);
    }
}
/* ANSWER: the phrase on a staff of its steps, a note a square at its height, lines joining them, the one playing
 * ringed; under it what it does now: LISTENING, an answer of FADE's count (a square an answer, the played ones dim),
 * LOOPS or PLAY KEYS (a generator SOURCE: LISTENING). The squares outlined once the answers fade past half */
static void mo_pic_answer(uint32_t tr)
{
    const tessera_answer_t *a = tessera_answer(tr);
    uint32_t n = a->n, span = n ? (uint32_t)a->at[n - 1u] + 1u : 1u, lo = 127, hi = 0, ph = tess_an.phase[tr], i;
    uint32_t cnt = tessera_answer_count(tr), now = tess_an.slot[tr];
    int fade = ph == TESS_AN_PLAY && cnt && tess_an.ans[tr] * 2u >= cnt;
    int32_t px = -1, py = 0;
    char b[16];
    if (span < 8u) span = 8u;
    for (i = 0; i < n; i++) {
        lo = a->note[i] < lo ? a->note[i] : lo;
        hi = a->note[i] > hi ? a->note[i] : hi;
    }
    if (hi < lo + 7u) hi = lo + 7u;
    mo_hl(2, 97, 116, MO_DIM);
    for (int pass = 0; pass < 2; pass++)
        for (i = 0; i < n; i++) {
            int32_t x = 5 + (int32_t)a->at[i] * 110 / (int32_t)(span - 1u);
            int32_t y = 93 - (int32_t)(a->note[i] - lo) * 37 / (int32_t)(hi - lo);
            if (!pass) {
                if (px >= 0) mo_line(px, py, x, y, MO_DIM);
                px = x, py = y;
                continue;
            }
            if (fade && ph != TESS_AN_HEAR) mo_box(x - 1, y - 1, 3, 3, MO_INK);
            else mo_fill(x - 1, y - 1, 3, 3, MO_INK);
            if (song.playing && now == i + 1u && (ph == TESS_AN_PLAY || ph == TESS_AN_LOOP)) mo_circ(x, y, 3, MO_INK);
        }
    if (ph == TESS_AN_HEAR || (ph == TESS_AN_IDLE && answer_gen_src(tr))) str_cpy(b, "LISTENING", sizeof b);
    else if (!n || ph == TESS_AN_IDLE) str_cpy(b, "PLAY KEYS", sizeof b);
    else if (!cnt) str_cpy(b, "LOOPS", sizeof b);
    else {
        str_cpy(b, "ANSWER ", sizeof b);
        fmt_int(b + 7, (int32_t)(tess_an.ans[tr] + 1u));
        for (i = 0; i < cnt && i < 8u; i++) {
            int32_t x = 118 - (int32_t)(cnt - i) * 5;
            if (i == tess_an.ans[tr]) mo_fill(x, 102, 4, 4, MO_INK);
            else mo_box(x, 102, 4, 4, i < tess_an.ans[tr] ? MO_DIM : MO_INK);
        }
    }
    mo_text(b, 2, 101, ph == TESS_AN_HEAR ? MO_INK : MO_DIM);
}
/* STEP as seed: the loop as bars, a step the generator changed solid with the step as written outlined over it (cut
 * into the bar where it is lower), an unchanged one outlined, a rest a dash, past the loop a dot; the step playing
 * underlined. Under it MORPH's place between A and B (MORPH), and HOME: how many steps have moved off the written ones */
static void mo_pic_seed(uint32_t tr)
{
    uint8_t now[16], home[16];
    uint32_t at = 0, len = tessera_sd_loop(tr, now, home, &at), i, k, n = 0;
    int32_t lo = 127, hi = 0;
    for (i = 0; i < len; i++)
        for (k = 0; k < 2u; k++) {
            uint32_t e = k ? home[i] : now[i];
            if (e & 0x80u) {
                if ((int32_t)(e & 0x7Fu) < lo) lo = (int32_t)(e & 0x7Fu);
                if ((int32_t)(e & 0x7Fu) > hi) hi = (int32_t)(e & 0x7Fu);
            }
        }
    for (i = 0; i < 16u; i++) {
        int32_t x = 2 + (int32_t)i * 7 + (int32_t)(i / 4u), nh = 0;
        int head = song.playing && i == at, ch = i < len && now[i] != home[i];
        if (i >= len) {
            mo_px(x + 2, 92, MO_DIM);
            continue;
        }
        n += (uint32_t)ch;
        for (k = 0; k < 2u; k++) {
            uint32_t e = k ? home[i] : now[i];
            int32_t bh = 3 + (hi > lo ? ((int32_t)(e & 0x7Fu) - lo) * 33 / (hi - lo) : 0);
            if (k && !ch) break;
            if (!(e & 0x80u)) {
                if (!k) mo_hl(x, 92, 6, head ? MO_INK : MO_DIM);
                continue;
            }
            if (k) mo_box(x, 93 - bh, 6, bh, bh <= nh ? MO_BG : MO_INK);
            else if (ch || head) nh = bh, mo_fill(x, 93 - bh, 6, bh, MO_INK);
            else mo_box(x, 93 - bh, 6, bh, MO_INK);
        }
        mo_fill(x, 95, 6, head ? 2 : 1, head ? MO_INK : MO_DIM);
    }
    if (tessera.mode[tr] == TESS_ENG_MORPH) {
        mo_hl(2, 104, 50, MO_DIM);
        mo_fill(2 + (int32_t)tessera_morph(tr)->morph_pos * 47 / 127, 101, 3, 7, MO_INK);
    }
    mo_text("HOME", 60, 101, MO_DIM);
    mo_box(86, 101, 32, 7, MO_DIM);
    if (n) mo_fill(87, 102, (int32_t)(n * 30u / len) ? (int32_t)(n * 30u / len) : 1, 5, MO_INK);
}
/* FORM: a cell a section of the form, its height its letter (A tall, B middling, C short), the one playing solid with
 * the bars elapsed under it; no form a dim line */
static void mo_pic_form(const track_t *t)
{
    uint32_t tr = trk_index(t), pos = 0, bar = 0, of = 0, i, len;
    uint8_t seq[4];
    int flash = 0;
    int32_t w;
    len = tessera_form_get(tr, seq, &pos);
    tessera_phrase(tr, &bar, &of, &flash);
    if (!len) {
        mo_hl(2, 92, 116, MO_DIM);
        return;
    }
    w = (116 - 3 * ((int32_t)len - 1)) / (int32_t)len;
    for (i = 0; i < len; i++) {
        int32_t x = 2 + (int32_t)i * (w + 3), h = 30 - 9 * (int32_t)seq[i];
        char l[2] = {(char)('A' + seq[i] % 3u), 0};
        if (i == pos) mo_fill(x, 92 - h, w, h, MO_INK), mo_textc(l, x + w / 2 + 1, 92 - h + 2, MO_BG);
        else mo_box(x, 92 - h, w, h, MO_INK), mo_textc(l, x + w / 2 + 1, 92 - h + 2, MO_INK);
        mo_hl(x, 95, w, MO_DIM);
        if (i == pos && of) mo_fill(x, 95, w * (int32_t)(bar + 1u) / (int32_t)of, 2, MO_INK);
        (void)flash;
    }
}
/* EVOLVE: a cell a bar to the next round, the bars gone solid, the one playing outlined, all solid on the round. A STEP
 * track's: under them its steps as a small roll, a step as written dim, a change solid over the written one outlined;
 * what HOW does now and how far the steps are from home */
static void mo_pic_evolve(const track_t *t)
{
    static const char *const SER[5] = {"", "BACKWARDS", "UPSIDE DOWN", "ROTATE ", "HALF SPEED"};
    uint32_t tr = trk_index(t), bar = 0, of = 0, n, i;
    int flash = 0, step = tessera_step_on(tr);
    int32_t w;
    tessera_phrase(tr, &bar, &of, &flash);
    n = of ? of : 1u;
    w = (116 - ((int32_t)n - 1)) / (int32_t)n;
    for (i = 0; i < n; i++) {
        int32_t x = 2 + (int32_t)i * (w + 1), h = step ? 4 : of ? 12 : 2;
        if (of && (flash || i < bar)) mo_fill(x, 54, w, h, MO_INK);
        else if (of && i == bar && song.playing) mo_box(x, 54, w, h, MO_INK);
        else mo_box(x, 54, w, h, MO_DIM);
    }
    if (step) {
        const step_t *st = t->step;
        uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), k, arg = 0, ser = tessera_step_serial(tr, &arg), ch = 0;
        int32_t lo = 127, hi = 0, cw = 116 / (int32_t)len, bw = cw > 2 ? cw - 1 : 1;
        char lab[16];
        step_t v;
        for (i = 0; i < len; i++)
            for (k = 0; k < 2u; k++) {
                const step_t *s = k ? (tessera_step_now(tr, i, &v) ? &v : 0) : &st[i];
                if (s && s->time == ST_NOTE && s->n) {
                    if (s->note[0] < lo) lo = s->note[0];
                    if (s->note[0] > hi) hi = s->note[0];
                }
            }
        if (lo > hi) lo = hi = 60;
        for (i = 0; i < len; i++) {
            int32_t x = 2 + (int32_t)i * cw, c2 = tessera_step_now(tr, i, &v), y;
            ch += (uint32_t)c2;
            for (k = 0; k < 2u; k++) {
                const step_t *p = k ? &v : &st[i];
                if (k && !c2) break;
                if (p->time != ST_NOTE || (!p->n && !p->hit)) {
                    if (!k && !c2) mo_hl(x, 92, bw, MO_DIM);
                    continue;
                }
                y = !p->n || hi == lo ? 76 : 89 - (p->note[0] - lo) * 26 / (hi - lo);
                if (k) mo_fill(x, y, bw, 3, MO_INK);
                else if (c2) mo_box(x, y, bw, 3, MO_DIM);
                else mo_fill(x, y, bw, 3, MO_DIM);
            }
            if (song.playing && i == t->seq_idx) mo_hl(x, 95, bw, MO_INK);
        }
        if (ser) {
            str_cpy(lab, SER[ser % 5u], sizeof lab);
            if (ser == TESS_SV_SER_ROT) fmt_int(lab + 7, arg);
        } else {
            mo_ascii(lab, pid_desc(PID_TESS(TX_SV_HOW), tr)->names[tessera.sv_how[tr] % TESS_SV_HOWS], sizeof lab);
        }
        lab[11] = 0;
        mo_text(lab, 2, 101, ch ? MO_INK : MO_DIM);
        mo_box(86, 101, 32, 7, MO_DIM);
        if (ch) mo_fill(87, 102, (int32_t)(ch * 30u / len) ? (int32_t)(ch * 30u / len) : 1, 5, MO_INK);
    }
}
/* the four tracks as numbered cells in two rows from (x, y), the one picked solid, this track outlined, the rest dim.
 * Eight tracks: four rows of cells 9 high, 10 apart, from 3 higher, so they end above the tabs as the four did */
#if CORE_TRACKS > 4
#define MO_TRK_CH 9
#define MO_TRK_DY 10
#define MO_TRK_Y0 (-3)
#else
#define MO_TRK_CH 11
#define MO_TRK_DY 13
#define MO_TRK_Y0 0
#endif
static void mo_trk_cells(int32_t x, int32_t y, uint32_t picked, uint32_t tr, int on, int32_t role)
{
    for (uint32_t i = 0; i < TESSERA_TRACKS; i++) {
        int32_t cx = x + (int32_t)(i % 2u) * 13, cy = y + MO_TRK_Y0 + (int32_t)(i / 2u) * MO_TRK_DY, ty = cy + (MO_TRK_CH - 7) / 2;
        char n[2] = {(char)('1' + i), 0};
#if TESS_HAS_POINTER
        if (role >= 0 && !cv_under) {                   /* (zones: a click picks the track, the one picked: none) */
            char nm[4] = {'T', (char)('1' + i), 0, 0};
            uz_cell(UZ_G_PIC, cx, cy, 11, MO_TRK_CH, role, picked == i + 1u ? -(int32_t)picked : (int32_t)(i + 1u) -
                    (int32_t)picked, -1, 0, nm, picked == i + 1u ? "ON" : "");
        }
#else
        (void)role;
#endif
        if (picked == i + 1u) mo_fill(cx, cy, 11, MO_TRK_CH, MO_TRK(i)), mo_text(n, cx + 3, ty, MO_BG);
        else mo_box(cx, cy, 11, MO_TRK_CH, i == tr && on ? MO_TRK(i) : mo_tdim(i)), mo_text(n, cx + 3, ty, i == tr ? MO_TRK(i) : mo_tdim(i));
    }
}
/* TWEAK: under each dial its picture. SHIFT: the note off its written pitch (the dashed line); DROP: 8 hits, the ones it
 * drops outlined; HUMAN: 5 notes' gates and loudness, uneven as it rises; FOLLOW: the tracks, the one followed solid.
 * At their off positions all dim */
static void mo_pic_tweak(const track_t *t)
{
    static const uint8_t DROP_ORDER[8] = {3, 6, 0, 5, 2, 7, 1, 4};
    static const int8_t HUM_LEN[5] = {-2, 5, -5, 1, 4}, HUM_VEL[5] = {3, -4, 1, -2, 5};
    uint32_t tr = trk_index(t), i;
    const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
    int32_t sh = ev->shift, nd = ((int32_t)ev->drop * 8 + 50) / 100, hu = ev->human, y;
#if TESS_HAS_POINTER
    if (!cv_under)
        uz_begin(UZ_G_PIC);                             /* (zones: SHIFT's slider, FOLLOW's tracks) */
#endif
    mo_dash(3, 80, 25, MO_DIM);                         /* SHIFT: +-24 over +-22 cells */
    y = 80 - sh * 22 / 24;
    if (sh) mo_vl(15, y < 80 ? y + 2 : 81, y < 80 ? 78 - y : y - 81, MO_DIM);
    mo_fill(5, y - 1, 20, 3, sh ? MO_INK : MO_DIM);
#if TESS_HAS_POINTER
    if (!cv_under && mo_knob_named("SHIFT") >= 0) {     /* (zones: SHIFT's slider, up and down) */
        uz_add(UZ_G_PIC, UZ_POINT, 4, y - 4, 22, 9, -1, mo_knob_named("SHIFT"), 0, "SHIFT", "");
    }
#endif
    for (i = 0; i < 8u; i++) {                          /* DROP */
        int32_t hx = 32 + (int32_t)(i % 4u) * 7, hy = 62 + (int32_t)(i / 4u) * 16, gone = 0, k;
        for (k = 0; k < nd; k++)
            if (DROP_ORDER[k] == i) gone = 1;
        if (gone) mo_box(hx, hy, 5, 10, MO_DIM);
        else mo_fill(hx, hy, 5, 10, MO_INK);
    }
    for (i = 0; i < 5u; i++) {                          /* HUMAN */
        int32_t w = 26 - 26 * (HUM_LEN[i] + 5) * hu / 1000, h = 3 + HUM_VEL[i] * hu / 200;
        mo_fill(62, 60 + (int32_t)i * 9 + (4 - h) / 2, w, h < 1 ? 1 : h, hu ? MO_INK : MO_DIM);
    }
    mo_trk_cells(92, 64, ev->follow, tr, ev->follow != 0u, UZ_ROLE(mo_knob_named("FOLLOW")));   /* FOLLOW */
}
/* TWEAK 2. BRANCH: a stem forking, the branch to TO solid as far as its chance (COIN: both, the likelier solid); TO:
 * the tracks, the one hits go to solid; LOGIC: 8 steps of this track, of WITH's and what plays; COND: 8 bars, those a
 * hit may play in solid */
static void mo_pic_tweak2(const track_t *t)
{
    static const uint8_t ME = 0xD6u, OTHER = 0x4Du;
    static const uint8_t PLAYS[TESS_COND_COUNT] = {0xFF, 0x55, 0xAA, 0x11, 0x22, 0x44, 0x88, 0x01, 0x80, 0x01, 0xFE};
    uint32_t tr = trk_index(t), i, res = ME;
    const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
    int on = ev->br_to && ev->br_to != tr + 1u, lg = ev->logic && ev->lg_with && ev->lg_with != tr + 1u;
    int coin = on && ev->br_mode == TESS_BR_COIN, right = on && ev->branch && (!coin || ev->branch >= 50u);
    mo_vl(14, 82, 12, MO_DIM);                          /* BRANCH */
    mo_line(14, 82, 5, 66, coin && right ? MO_DIM : MO_INK);
    mo_line(14, 82, 23, 66, right ? MO_INK : MO_DIM);
    if (coin && right) mo_box(2, 61, 6, 6, MO_DIM); else mo_fill(2, 61, 6, 6, MO_INK);
    if (right) mo_fill(20, 61, 6, 6, MO_INK); else mo_box(20, 61, 6, 6, MO_DIM);
    mo_trk_cells(32, 64, on ? ev->br_to : 0u, tr, on, UZ_ROLE(mo_knob_named("TO")));  /* TO */
    if (lg) res = ev->logic == TESS_LG_AND ? ME & OTHER : ev->logic == TESS_LG_OR ? ME | OTHER :
                  ev->logic == TESS_LG_XOR ? ME ^ OTHER : ME & ~OTHER & 0xFFu;
    for (i = 0; i < 8u; i++) {                          /* LOGIC */
        int32_t hx = 61 + (int32_t)i * 3;
        if ((ME >> i) & 1u) mo_fill(hx, 60, 2, 6, MO_DIM); else mo_px(hx, 65, MO_DIM);
        if ((OTHER >> i) & 1u) mo_fill(hx, 70, 2, 6, MO_DIM); else mo_px(hx, 75, MO_DIM);
        if ((res >> i) & 1u) mo_fill(hx, 82, 2, 10, lg ? MO_INK : MO_DIM); else mo_px(hx, 91, MO_DIM);
    }
    for (i = 0; i < 8u; i++) {                          /* COND */
        int32_t hx = 92 + (int32_t)(i % 4u) * 7, hy = 62 + (int32_t)(i / 4u) * 16;
        if ((PLAYS[ev->cond % TESS_COND_COUNT] >> i) & 1u) mo_fill(hx, hy, 5, 10, ev->cond ? MO_INK : MO_DIM);
        else mo_box(hx, hy, 5, 10, MO_DIM);
    }
}
/* ORGANIC: TIDE's three circuits as dots on their lines (slowest first, -1 left, +1 right), SWARM's eight as bars up or
 * down from the middle, slowest left */
static void mo_pic_organic(const track_t *t)
{
    static const char *const NAME[3] = {"T1", "T2", "T3"};
    static const uint8_t OUT[3] = {0, 2, 1};
    uint32_t tr = trk_index(t) % TESSERA_TRACKS, i;
    for (i = 0; i < 3u; i++) {
        int32_t y = 62 + (int32_t)i * 16, v = organic_out(tr, OUT[i]);
        mo_text(NAME[i], 2, y - 3, MO_DIM);
        mo_hl(16, y, 42, MO_DIM);
        mo_vl(37, y - 2, 5, MO_DIM);
        mo_disc(37 + v * 19 / 32767, y, 2, MO_INK);
    }
    mo_hl(62, 79, 56, MO_DIM);
    for (i = 0; i < 8u; i++) {
        int32_t x = 63 + (int32_t)i * 7, h = organic_out(tr, 3u + i) * 22 / 32767;
        if (h > 0) mo_fill(x, 79 - h, 5, h, MO_INK);
        else if (h < 0) mo_fill(x, 80, 5, -h, MO_INK);
    }
}
#if TESS_INPUT
/* INPUT: the input's level now (SIDE's follower) as a bar, and the track's LEVEL marked on it; NO INPUT before any
 * comes (a DAW's sidechain not routed) */
static void mo_pic_input(void)
{
    uint32_t tr = song.sel < TESSERA_TRACKS ? song.sel : 0u;
    int32_t now = cord_side * 112 / 32767, at = (int32_t)tessera.in_lvl[tr] * 112 / 127;
    mo_box(4, 86, 114, 12, MO_DIM);
    if (now > 0) mo_fill(5, 87, now, 10, MO_INK);
    if (tessera.in_lvl[tr]) mo_vl(5 + at, 82, 20, MO_INK);
    if (!side_rate) mo_text("NO INPUT", 36, 70, MO_DIM);
}
#endif
#if TESS_BREATH
/* BREATH: the breath playing drawn across the screen (its held top flat), where it is now a line; stopped or OFF: a
 * typical breath, dim */
static void mo_pic_breath(void)
{
    uint32_t now = 0, span, i;
    int32_t y0 = 100, h = 40, py = -1;
    int on = song.playing && tessera.bre_len && tessera.bre_len < TESS_BR_LENS;
    if (on) now = br_now();
    else {
        uint8_t l = tessera.bre_len;
        tessera.bre_len = (uint8_t)(l ? l : 3u);   /* (16 bars: a shape to show) */
        br.key = 0xFFFFFFFFu, br_set(0, 0);
        br.peak = 32767u, br.hold = tessera.bre_hold >= 50u ? br.len / 5u : 0u;
        tessera.bre_len = l;
        br.key = 0xFFFFFFFFu;                         /* (drawn afresh when it plays) */
    }
    span = br.len + br.hold;
    mo_hl(2, y0, 116, MO_DIM);
    for (i = 0; span && i < 112u; i++) {
        int32_t y = y0 - (int32_t)(br_shape(i * (span / 112u)) * (uint32_t)h >> 15);
        if (py >= 0 && py != y) mo_vl(4 + (int32_t)i, py < y ? py : y, (py < y ? y - py : py - y) + 1, on ? MO_INK : MO_DIM);
        else mo_fill(4 + (int32_t)i, y, 1, 1, on ? MO_INK : MO_DIM);
        py = y;
    }
    if (on && span) mo_vl(4 + (int32_t)(now / (span / 112u + 1u)), y0 - h - 4, h + 8, MO_INK);
}
#endif
#if TESS_STAGES
/* STAGES: a bar per stage as high as its value (a SKIP one a dot), the stage playing filled, the one shown underlined */
static void mo_pic_stages(void)
{
    uint32_t n = tessera.stg_n ? tessera.stg_n : TESS_STG_N, at = stg_at(), i;
    int32_t w = 112 / (int32_t)n;
    mo_hl(2, 100, 116, MO_DIM);
    for (i = 0; i < n; i++) {
        int32_t x = 4 + (int32_t)i * w, v = tessera.stg_val[i], h = v == TESS_STG_SKIP ? 0 : 1 + v * 40 / 127;
        if (!h) mo_fill(x + w / 2 - 2, 97, 2, 2, MO_DIM);
        else if (i == at && tessera.stg_n) mo_fill(x, 100 - h, w - 3, h, MO_INK);
        else mo_box(x, 100 - h, w - 3, h, tessera.stg_n ? MO_INK : MO_DIM);
        if (i == tessera.stg_sel % TESS_STG_N) mo_hl(x, 103, w - 3, MO_INK);
    }
}
#endif
/* LENGTH: a bar of the track's steps at its DIV (the grid along the foot), an example rhythm's hits on it, and over them
 * the notes those hits play, as long as the mode makes them (note_len.c; as the detailed picture) */
static void mo_pic_notelen(const track_t *t)
{
    static const uint8_t HITS[6] = {0, 3, 6, 8, 11, 14};
    static const uint8_t LEN32[6] = {1, 2, 4, 8, 16, 32};
    uint32_t tr = trk_index(t) % TESSERA_TRACKS, m = tessera.nl_mode[tr], keys = tessera.nl_keys[tr], i, k;
    int32_t x0 = 2, bar = 116, steps, sw, gate, start[6], end[6], row[6], on_end[NL_KEYS];
    uint32_t div = seq_div_samples((uint32_t)t->p[P_SDIV]), barlen = 4u * seq_beat_samples();
    if (tessera.mode[tr] == TESS_ENG_GRIDS || m >= NL_COUNT) m = NL_STEP;
    if (m != NL_FIXED) keys = 1u;
    if (keys < 1u || keys > NL_KEYS) keys = NL_KEYS;
    steps = div ? (int32_t)((barlen + div / 2u) / div) : 16;
    steps = steps < 1 ? 1 : steps > 32 ? 32 : steps;
    sw = bar / steps;
    gate = sw * (t->p[P_SGATE] ? t->p[P_SGATE] : 64) / 128;
    mo_hl(x0, 106, bar, MO_DIM);
    for (i = 0; i < (uint32_t)steps; i++)
        mo_vl(x0 + (int32_t)i * sw, i % 4u ? 104 : 102, i % 4u ? 2 : 4, MO_DIM);
    for (k = 0; k < NL_KEYS; k++) on_end[k] = -1;
    for (i = 0; i < 6u; i++) {
        int32_t s = (int32_t)HITS[i] * steps / 16;
        start[i] = x0 + s * sw;
        if (m == NL_FIXED) end[i] = start[i] + bar * LEN32[tessera.nl_len[tr] % 6u] / 32;
        else if (m == NL_HIT) end[i] = i + 1u < 6u ? x0 + (int32_t)HITS[i + 1u] * steps / 16 * sw : x0 + bar;
        else end[i] = start[i] + (gate > 1 ? gate : 1);
        row[i] = 0;
    }
    for (i = 0; i < 6u; i++) {
        int32_t r = -1, first = -1;
        for (k = 0; k < keys; k++) {
            if (on_end[k] >= 0 && end[on_end[k]] > start[i] && start[on_end[k]] < start[i]) {
                if (first < 0 || end[on_end[k]] < end[on_end[first]]) first = (int32_t)k;
            } else if (r < 0) r = (int32_t)k;
        }
        if (r < 0) {
            end[on_end[first]] = start[i];
            r = first;
        }
        row[i] = r;
        on_end[r] = (int32_t)i;
    }
    for (i = 0; i < 6u; i++) {
        int32_t y = 55 + row[i] * 9, e = end[i] > x0 + bar ? x0 + bar : end[i], ww = e - start[i];
        mo_fill(start[i], 97, 1, 4, MO_INK);
        mo_fill(start[i], y, ww < 1 ? 1 : ww, 6, MO_INK);
        if (end[i] > x0 + bar) mo_vl(x0 + bar - 1, y, 6, MO_BG);
    }
}
/* TIMING: a bar of 8 steps, an example rhythm's hits; each hit's step split into RATCH's hits, each its share of the
 * GATE; CHANCE: the steps that would not ratchet this time a hit each, the skipped ones dim; HUMAN: the hits late by
 * their example share (as the detailed picture); SPLIT (RATCH x1): the steps its % reaches, never the bar's first, in two
 * halves (DOUBLE) or half a step on, a dim tick left on the line (PUSH); MIX: some of each */
static void mo_pic_timing(const track_t *t)
{
    static const uint8_t HITS[8] = {1, 0, 1, 1, 0, 1, 0, 1};
    static const uint8_t SKIP[8] = {0, 0, 37, 74, 0, 11, 0, 90};
    static const uint8_t LATE[8] = {40, 0, 100, 10, 0, 70, 0, 25};
    static const uint8_t SPLITS[8] = {100, 0, 40, 10, 0, 70, 0, 25};   /* the % from which each step splits (100: never) */
    uint32_t tr = trk_index(t) % TESSERA_TRACKS, hits = (tessera.sub_ratch[tr] & 7u) + 1u, ch = tessera.sub_chance[tr], i, k;
    uint32_t sh = tessera.sub_shape[tr] % SUB_SHAPES, how = tessera.sub_split_how[tr];
    int32_t sw = 14, g = t->p[P_SGATE] ? t->p[P_SGATE] : 64;
    uint32_t sp = hits > 1u && tessera.mode[tr] != TESS_ENG_OFF ? 0u : tessera.sub_split[tr];   /* (RATCH wins) */
    if (tessera.mode[tr] == TESS_ENG_OFF) { hits = sp ? 1u : 4u; ch = 100u; }
    mo_hl(4, 106, 112, MO_DIM);
    for (i = 0; i < 8u; i++) {
        int32_t x = 4 + (int32_t)i * sw, late = sw * (int32_t)tessera.sub_human[tr] * LATE[i] / 12500;
        mo_vl(x, i % 4u ? 104 : 102, i % 4u ? 2 : 4, MO_DIM);
        if (!HITS[i]) continue;
        x += late < sw / 4 ? late : sw / 4;
        uint32_t n = hits > 1u && SKIP[i] < ch ? hits : 1u;
        if (SPLITS[i] < sp) {
            if (how == TESS_SPLIT_PUSH || (how == TESS_SPLIT_MIX && i % 4u == 3u)) {
                mo_fill(x, 97, 1, 4, MO_DIM);
                x += sw / 2;
            } else {
                n = 2u;
                sh = SUB_EVEN;
            }
        }
        int32_t len = (sw / (int32_t)n) * g / 128;
        if (len < 1) len = 1;
        for (k = 0; k < n; k++) {
            int32_t dy = n > 4u ? 2 : 4, y = 56 + (int32_t)k * dy / 2;
            int32_t hx = x + (int32_t)seq_sub_at((uint32_t)sw, k, n, sh);
            int32_t room = (int32_t)seq_sub_at((uint32_t)sw, k + 1u, n, sh) - (int32_t)seq_sub_at((uint32_t)sw, k, n, sh);
            int32_t l = len < room ? len : room;
            mo_fill(hx, 97, 1, 4, MO_INK);
#if TESS_OXI
            if (seq_sub_ramp(sh, k, n) < 100u) {         /* (SWELL, FADE: each hit as tall as its velocity) */
                int32_t hh = 38 * (int32_t)seq_sub_ramp(sh, k, n) / 100;
                mo_fill(hx, 94 - hh, l > 1 ? l : 1, hh, MO_INK);
                continue;
            }
#endif
            mo_fill(hx, y, l > 1 ? l : 1, 38 - (int32_t)k * dy, MO_INK);
        }
        if (n == 1u && hits > 1u)
            for (k = 1; k < hits; k++)
                mo_fill(x + (int32_t)k * (sw / (int32_t)hits), 97, 1, 4, MO_DIM);
    }
}
/* ENERGY: a turn of the tide, full above the line, sparse below, as far as ARC swings it, and where it is now (a disc);
 * a PIECE LENGTH set: the piece's SHAPE in the tide's place, as energy_tick follows it, the disc where the piece is;
 * a rest: the time left as a bar along the top */
static void mo_pic_energy(void)
{
    uint32_t pat = 0, pleft = 0, pon = (uint32_t)tessera_piece_get(&pat, &pleft), piece = tessera.pl_length != 0u;
    int32_t i, a = tessera.en_arc, at, py = 0, lv = tessera.en_level * 32767 / 100;
    mo_hl(2, 80, 116, MO_DIM);
    mo_vl(2, 77, 7, MO_DIM);
    for (i = 0; i < 116; i++) {                      /* (round LEVEL) */
        int32_t e = (piece ? 2 * tessera_piece_shape((uint32_t)i * 65536u / 115u) - 32767 : en_sin((uint32_t)i, 116u)) * a / 100 + lv;
        int32_t y = 80 - (e < -32767 ? -32767 : e > 32767 ? 32767 : e) * 22 / 32767;
        if (i) mo_line(1 + i, py, 2 + i, y, a || lv ? MO_INK : MO_DIM);
        py = y;
    }
    at = piece ? (int32_t)(pat * 115u >> 16) : (int32_t)en_frac(energy.ph, energy.per, 116u);
    if ((a || lv) && song.playing && (!piece || pon))
        mo_disc(2 + at, 80 - energy_now() * 22 / 32767, 2, MO_INK);
    if (song.playing && energy_resting()) {
        int32_t len = (int32_t)(energy.rest_left / EN_BPS) * 116 / 18;
        mo_fill(2, 54, len < 2 ? 2 : len > 116 ? 116 : len, 3, MO_INK);
    }
}
/* CHAIN: the project's FORM, a block a place as wide as its REPEAT (A tallest), its letter; the place playing filled,
 * its phrases gone along the foot; OFF a line. Under it the tracks that follow it, in their inks */
static void mo_pic_chain(void)
{
    uint8_t seq[4];
    uint32_t pos = 0, left = 0, n = tessera_chain_get(seq, &pos, &left), i, tot = 0;
    int32_t x = 2;
    if (!n) {
        mo_hl(2, 84, 116, MO_DIM);
        mo_text("CHAIN OFF", 2, 92, MO_DIM);
        return;
    }
    for (i = 0; i < n; i++) tot += tessera.fc_rep[i] ? tessera.fc_rep[i] : 1u;
    for (i = 0; i < n; i++) {
        uint32_t r = tessera.fc_rep[i] ? tessera.fc_rep[i] : 1u;
        int32_t w = (116 - 3 * ((int32_t)n - 1)) * (int32_t)r / (int32_t)tot, h = 26 - 7 * (int32_t)seq[i];
        char l[2] = {(char)('A' + seq[i] % 3u), 0};
        int on = i == pos && song.playing;
        if (on) mo_fill(x, 84 - h, w, h, MO_INK), mo_textc(l, x + w / 2 + 1, 84 - h + 2, MO_BG);
        else mo_box(x, 84 - h, w, h, MO_INK), mo_textc(l, x + w / 2 + 1, 84 - h + 2, MO_INK);
        mo_hl(x, 87, w, MO_DIM);
        if (on) mo_fill(x, 87, w * (int32_t)(r - left) / (int32_t)r, 2, MO_INK);
        x += w + 3;
    }
    for (i = 0; i < TESSERA_TRACKS; i++) {              /* (8 tracks: 14 apart, so T8 stays on the screen) */
        char t[3] = {'T', (char)('1' + i), 0};
        if (fc_follows(i)) mo_invc(t, 3 + (int32_t)i * (TESSERA_TRACKS > 4 ? 14 : 16), 93, MO_TRK(i));
    }
}
/* PIECE: the SHAPE over the piece (USER: its points, OCT- held the one picked bigger); playing, the play head; the time left
 * (or FREE, or ENDED) on the foot row */
static void mo_pic_piece(void)
{
    uint32_t at = 0, left = 0, on = (uint32_t)tessera_piece_get(&at, &left), set = tessera.pl_length != 0u;
    int32_t i, py = 0, lay = piece_layer();
    char b[20];
    mo_hl(2, 86, 116, MO_DIM);
    for (i = 0; i < 116; i++) {
        int32_t y = 86 - tessera_piece_shape((uint32_t)i * 65536u / 115u) * 32 / 32767;
        if (i) mo_line(1 + i, py, 2 + i, y, set ? MO_INK : MO_DIM);
        py = y;
    }
#if TESS_HAS_POINTER
    if (!cv_under)
        uz_begin(UZ_G_PIC);
#endif
    if (tessera.pl_shape == PL_USER)
        for (i = 0; i < 8; i++) {
            int32_t x = 2 + i * 115 / 7, y = 86 - (int32_t)tessera.pl_user[i] * 32 / 100;
#if TESS_HAS_POINTER
            if (!cv_under) {                            /* (zones: a point, up and down: its level) */
                char nm[8] = {'P', 'O', 'I', 'N', 'T', ' ', (char)('1' + i), 0};
                uz_add(UZ_G_PIC, UZ_POINT, x - 3, y - 3, 7, 7, -1, -1, 0x100 | i, nm, "");
            }
#endif
            mo_disc(x, y, lay && i == (int32_t)(pl_pt & 7u) ? 3 : 2, MO_INK);
        }
    if (on && song.playing) mo_vl(2 + (int32_t)(at * 115u >> 16), 52, 36, MO_INK);
    if (!set) str_cpy(b, "FREE", sizeof b);
    else if (song.playing && !on) str_cpy(b, "ENDED", sizeof b);
    else {
        piece_time(b, left);
        str_cpy(b + str_len(b), song.playing ? " LEFT" : " LONG", 6);
    }
    mo_text(b, 2, 92, set ? MO_INK : MO_DIM);
}
/* PERF: a row a MACRO: its number, its level as a bar, and how many mods it drives (none: dim) */
static void mo_pic_perf(void)
{
#if TESS_HAS_POINTER
    /* (Cosmati: the rows shorter, an XY pad at the right, MACRO 1 across and MACRO 2 up: a click puts the point
     * there, a drag moves both, as ATLAS's map: tess_core.c TESS_ZONE_POINT 0x1000, row bit 2 the MACROs) */
    {
        int32_t px = 81 + 35 * tessera.macro[0] / 100, py = 89 - 35 * tessera.macro[1] / 100, i;
        mo_box(80, 53, 38, 38, MO_INK);
        for (i = 1; i < 4; i++) {
            mo_dash(81, 53 + i * 9, 36, MO_DIM);
            for (int32_t y = 54; y < 90; y += 2) mo_px(80 + i * 9, y, MO_DIM);
        }
        mo_vl(px, 54, 36, MO_DIM);
        mo_hl(81, py, 36, MO_DIM);
        mo_disc(px, py, 2, MO_INK);
        mo_text("X1 Y2", 84, 94, MO_DIM);
        if (!cv_under) {
            uz_begin(UZ_G_PIC);
            uz_add(UZ_G_PIC, UZ_POINT, 80, 53, 38, 38, EN_K1, EN_K2, 0x1000 | 4, "MCR1 / MCR2", "");
        }
    }
#endif
    for (uint32_t k = 0; k < 4u; k++) {
        int32_t y = 54 + (int32_t)k * 11;
        uint32_t n = 0, i;
        char m[5] = {'M', 'C', 'R', (char)('1' + k), 0}, b[12];   /* (MCR1, as the knob and MODS' source: not M1, which
                                                                     * MODS shows for mod 1's amount) */
        for (i = 0; i < CORD_LIVE; i++) n += cord_get(i)->src == CS_MACRO1 + k;
        mo_inv(m, 3, y);
#if TESS_HAS_POINTER
        fmt_int(b, (int32_t)n);
        mo_hl(30, y + 3, 34, MO_DIM);                   /* (the bar shorter, the count a digit: the pad's room) */
        mo_fill(30, y + 2, 34 * tessera.macro[k] / 100, 3, MO_INK);
        mo_text(n ? b : "-", 68, y, n ? MO_INK : MO_DIM);
        str_cpy(b + str_len(b), n == 1u ? " MOD" : " MODS", 6);
        if (!cv_under)                                  /* (zones: a row, a click its mod in MODS, ui_modsc.c) */
            uz_add(UZ_G_PIC, UZ_CELL, 2, y - 1, 74, 10, -1, -1, 0, m, n ? b : "NO MOD");
#else
        mo_hl(30, y + 3, 46, MO_DIM);
        mo_fill(30, y + 2, 46 * tessera.macro[k] / 100, 3, MO_INK);
        fmt_int(b, (int32_t)n);
        str_cpy(b + str_len(b), n == 1u ? " MOD" : " MODS", 6);
        mo_text(n ? b : "NO MOD", 82, y, n ? MO_INK : MO_DIM);
#endif
    }
}
/* ENTRIES: a row a track: its number, its role (AUTO's guess, marked *), IN / OUT / MUTE, its level as
 * a bar; a row about to change on the next line blinks; off: dim */
#if TESSERA_TRACKS > 4
/* ENTRIES, 8 tracks: the arrangement grid, tracks 1..4 on the left, 5..8 on the right: a track's number (dim while out
 * or muted, blinking before a change, its level under it), then its cells for FORM letters A, B, C (entries.c: AUTO
 * the letter, IN filled, OUT an empty box, FADE half filled; drum parts out there: its top right corner cut); under them the letters' heads (the one playing bright;
 * a click there: the whole column). The ROLEs: OCT- held, as on the FM-1 (Tessera MIDI: OCT- held, the selected
 * track's ROLE and cells, its row outlined) */
static void mo_pic_egrid(void)
{
    static const char *const CELL[4] = {"AUTO", "IN", "OUT", "FADE"};
    uint8_t role[TESSERA_TRACKS];
    uint32_t warn = 0, out = tessera_entries_get(&warn, role), on = tessera.et_amount != 0u || et_grid_on(),
             blink = (fm1_ms / 125u) & 1u, now = 3u, s, half;
    if (song.playing) {                               /* (the letter playing: the CHAIN page's; FORM OFF: A's) */
        uint8_t seq[4];
        uint32_t pos, left;
        now = tessera_chain_get(seq, &pos, &left) ? seq[pos & 3u] : 0u;
    }
#if TESS_HAS_POINTER
    uz_begin(UZ_G_PIC);
#endif
    for (uint32_t k = 0; k < TESSERA_TRACKS; k++) {
        int32_t x0 = k < 4u ? 4 : 64, y = 54 + (int32_t)(k & 3u) * 10;
        char n[3] = {'T', (char)('1' + k), 0};
        uint16_t ink = trk[k].p[P_MUTE] || (out >> k & 1u) || ((warn >> k & 1u) && blink) ? mo_tdim(k) : MO_TRK(k);
        mo_text(n, x0, y, ink);
        if (on && song.playing) mo_hl(x0, y + 8, 11 * entry_gain[k] / 32768, MO_TRK(k));
#if TESSERA_MIDI_ONLY
        if (k == song.sel && entries_layer_on())      /* (OCT- held: the row the knobs set, outlined) */
            mo_box(x0 - 3, y - 2, 59, 11, MO_INK);
#endif
        for (s = 0; s < ET_G_SECS; s++) {
            uint32_t c = tessera.et_grid[s] >> (2u * k) & 3u;
            int32_t x = x0 + 15 + (int32_t)s * 14;
            char h[2] = {(char)('A' + s), 0};
            if (c == ET_G_IN) mo_fill(x, y - 1, 12, 9, MO_TRK(k)), mo_textc(h, x + 6, y, MO_BG);
            else if (c == ET_G_FADE) mo_box(x, y - 1, 12, 9, MO_TRK(k)), mo_fill(x, y + 4, 12, 4, MO_TRK(k));
            else if (c == ET_G_OUT) mo_box(x, y - 1, 12, 9, mo_tdim(k));
            else mo_textc(h, x + 6, y, MO_DIM);
            if (entries_parts_mask(s, k))             /* (drum parts out there: the cell's top right corner cut) */
                mo_fill(x + 9, y - 1, 3, 3, c == ET_G_IN ? MO_BG : MO_TRK(k));
#if TESS_HAS_POINTER
            {
                char nm[16] = "T1 SECTION A";
                nm[1] = (char)('1' + k), nm[11] = h[0];
                uz_add(UZ_G_PIC, UZ_EGRID, x, y - 1, 12, 9, (int8_t)entries_parts_mask(s, k), (int32_t)entries_parts_n(k),
                       (int32_t)(s * 16u + k), nm, CELL[c]);   /* (role: its drum parts out, vrole: how many) */
            }
#endif
        }
    }
    for (half = 0; half < 2u; half++)                  /* (the heads, under each half) */
        for (s = 0; s < ET_G_SECS; s++) {
            char h[2] = {(char)('A' + s), 0};
            int32_t x = (half ? 64 : 4) + 15 + (int32_t)s * 14;
            mo_hl(x, 94, 12, s == now ? MO_INK : MO_DIM);
            mo_textc(h, x + 6, 96, s == now ? MO_INK : MO_DIM);
#if TESS_HAS_POINTER
            {
                char nm[16] = "SECTION A";
                nm[8] = h[0];
                uz_add(UZ_G_PIC, UZ_EGRID, x, 94, 12, 9, -1, -1, 0x100 + (int32_t)s, nm, "ALL TRACKS");
            }
#endif
        }
}
#endif
#if TESSERA_TRACKS > 4
/* MOVES (entries.c, the bar moves): the selected track's bank of four, a row each: its number, then the phrase's bars
 * in the letter shown (a bar out filled, in a dim line under it); the selected row outlined; playing that letter, the
 * bar playing marked under the rows. A click on a row selects its track; on the selected row's bars, toggles one */
static void mo_pic_moves(void)
{
    uint32_t s = mv_let % 3u, bars = entries_moves_bars(), r, k, b, now = song.playing && entries_letter_now() == s;
    int32_t cw = 108 / (int32_t)(bars ? bars : 1u), y;
    for (r = 0; r < 4u; r++) {
        char n[3] = {'T', 0, 0};
        k = UI_BASE + r;
        if (k >= TESSERA_TRACKS) break;
        y = 54 + (int32_t)r * 10;
        n[1] = (char)('1' + k);
        mo_text(n, 2, y, trk[k].p[P_MUTE] ? mo_tdim(k) : MO_TRK(k));
        if (k == song.sel) mo_box(0, y - 2, 127, 11, MO_INK);
        for (b = 0; b < bars; b++) {
            int32_t x = 16 + (int32_t)b * cw;
            if (entries_bar_out(s, k, b)) mo_fill(x, y - 1, cw - 1, 8, MO_TRK(k));
            else mo_hl(x, y + 6, cw - 1, MO_DIM);
#if TESS_HAS_POINTER
            if (k == song.sel) {
                char nm[16] = "T1 A BAR ", v[4];
                nm[1] = (char)('1' + k), nm[3] = (char)('A' + s);
                fmt_int(nm + 9, (int32_t)b + 1);
                str_cpy(v, entries_bar_out(s, k, b) ? "OUT" : "IN", sizeof v);
                uz_add(UZ_G_PIC, UZ_EBAR, x, y - 1, cw - 1, 8, -1, -1, (int32_t)(s * 256u + k * 16u + b), nm, v);
            }
#endif
        }
#if TESS_HAS_POINTER
        {
            char nm[3] = {'T', (char)('1' + k), 0};
            uz_add(UZ_G_PIC, UZ_TRACK, 0, y - 2, 127, 11, -1, -1, (int32_t)k, nm, "");
        }
#endif
    }
    if (now) mo_fill(16 + (int32_t)entries_bar_now() * cw, 94, cw - 1, 2, MO_INK);
    {                                                 /* (playing: the letter and bar; else what the keys do) */
        char t[24];
        if (song.playing) {
            str_cpy(t, "PLAYING A BAR ", sizeof t);
            t[8] = (char)('A' + entries_letter_now());
            fmt_int(t + 14, (int32_t)entries_bar_now() + 1);
        } else {
            uint32_t pn = song.sel < TESSERA_TRACKS ? entries_parts_n(song.sel) : 0u, pm, i, j;
            int parts = mv_parts_on();
            str_cpy(t, "KEYS 1-", sizeof t);
            fmt_int(t + 7, (int32_t)(parts ? pn : bars));
            str_cpy(t + str_len(t), ": T", sizeof t - str_len(t));
            t[str_len(t) + 1] = 0;
            t[str_len(t)] = (char)('1' + song.sel % 9u);
            str_cpy(t + str_len(t), parts ? " PARTS" : " BARS", sizeof t - str_len(t));
            if (!parts && pn && (pm = entries_parts_mask(s, song.sel)) != 0u) {   /* (a drum track with parts out here:
                                                       * those, T4 PARTS OUT KS) */
                str_cpy(t, "T  PARTS OUT ", sizeof t);
                t[1] = (char)('1' + song.sel % 9u);
                j = str_len(t);
                for (i = 0; i < pn && j < sizeof t - 1u; i++)
                    if (pm >> i & 1u) t[j++] = pn == 4u ? "KSHP"[i] : (char)('1' + i);
                t[j] = 0;
            }
        }
        mo_text(t, 2, 98, MO_DIM);
    }
}
#endif
static void mo_pic_entries(void)
{
    uint8_t role[TESSERA_TRACKS];
    uint32_t warn = 0, out = tessera_entries_get(&warn, role), on = tessera.et_amount != 0u, blink = (fm1_ms / 125u) & 1u;
#if TESSERA_TRACKS > 4
    mo_pic_egrid();                                   /* (8 tracks: every track, and the arrangement grid) */
    return;
#endif
    for (uint32_t k = UI_BASE; k < UI_BASE + UI_NT; k++) {   /* (8 tracks: the selected track's bank) */
        int32_t y = 54 + (int32_t)(k - UI_BASE) * 11;
        char n[3] = {'T', (char)('1' + k), 0}, b[12];
        uint16_t ink = !on || ((warn >> k & 1u) && blink) ? mo_tdim(k) : MO_TRK(k);
        mo_invc(n, 3, y, MO_TRK(k));
        str_cpy(b, ET_ROLE_NAME[role[k] % ET_ROLES], sizeof b);
        if (!tessera.et_role[k]) str_cpy(b + str_len(b), "*", 2);   /* (AUTO's guess, not set by hand) */
        mo_text(b, 18, y, ink);
        mo_text(trk[k].p[P_MUTE] ? "MUTE" : (out >> k & 1u) ? "OUT" : "IN", 72, y, ink);
        mo_hl(98, y + 3, 20, MO_DIM);
        if (on && song.playing) mo_fill(98, y + 2, 20 * entry_gain[k] / 32768, 3, MO_TRK(k));
    }
}
/* MIDI IN, MIDI OUT: a row a track (the mouse's zones: a click selects it, as on HOME; MIDI OUT's double-click its
 * sheet, tess_core.c) */
static void mo_pic_track_rows(void)
{
#if TESS_HAS_POINTER
    uint32_t k;
    if (cv_under)
        return;
    uz_begin(UZ_G_PIC);
    for (k = UI_BASE; k < UI_BASE + UI_NT; k++) {
        char n[3] = {'T', (char)('1' + k), 0};
        uz_add(UZ_G_PIC, UZ_TRACK, 0, 53 + (int32_t)(k - UI_BASE) * 11, 120, 10, -1, -1, (int32_t)k, n, "");
    }
#endif
}
/* MIDI OUT: a row a track: its number, the channel its notes go out on (AUTO: ROUT's or DRUM's), its TRANSPOSE when not
 * 0, and the menu's NOTES OUT when it keeps the steps in (KEYS) or sends nothing (OFF) */
static void mo_pic_midich(void)
{
    mo_pic_track_rows();
#if TESSERA_MIDI_ONLY
    for (uint32_t k = 0; k < NTRK; k++) {               /* (all 8, in two columns: the channel and TRANSPOSE; the bank's
                                                         * four, the knobs', inverse; ROUT / DRUM on MIDI OUT's sheet) */
        int32_t y = 54 + (int32_t)(k % 4u) * 11, x = k < 4u ? 0 : 61;
        uint32_t ch = midi_out_channel(&trk[k]);
        char n[3] = {'T', (char)('1' + k), 0}, b[12];
        if (k >= UI_BASE && k < UI_BASE + UI_NT) mo_invc(n, x + 3, y, MO_TRK(k));
        else mo_text(n, x + 3, y, mo_tdim(k));
        if (ch == MIDI_OUT_NONE) str_cpy(b, "OFF", sizeof b);
        else fmt_int(b, (int32_t)ch + 1);
        if (tessera.midi_tr[k]) midi_tr_text(b + str_len(b), tessera.midi_tr[k]);
        if (tessera.rt[k].port && ch != MIDI_OUT_NONE) {   /* (its PORT: the device's name, as far as it fits) */
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), tm_dev_nm[(tessera.rt[k].port - 1u) & 3u], sizeof b - str_len(b));
        }
        b[7] = 0;                                       /* (seven letters in its column) */
        mo_text(b, x + 18, y, ch == MIDI_OUT_NONE ? mo_tdim(k) : MO_TRK(k));
    }
    if (0)
#endif
    for (uint32_t k = UI_BASE; k < UI_BASE + UI_NT; k++) {   /* (8 tracks: the selected track's bank) */
        int32_t y = 54 + (int32_t)(k - UI_BASE) * 11;
        uint32_t ch = midi_out_channel(&trk[k]);
        char n[3] = {'T', (char)('1' + k), 0}, b[24];
        mo_invc(n, 3, y, MO_TRK(k));
        if (ch == MIDI_OUT_NONE) str_cpy(b, tessera.sound_off[k] ? "OFF MODS ONLY" : "OFF", sizeof b);
        else {
            str_cpy(b, "CH ", sizeof b);
            fmt_int(b + 3, (int32_t)ch + 1);
            if (tessera.sound_off[k]) str_cpy(b + str_len(b), " SND OFF", 9);   /* (SOUND OFF: in place of ROUT, DRUM) */
            else if (!tessera.midi_ch[k]) str_cpy(b + str_len(b), drum_track(&trk[k]) && settings_drumch ? " DRUM" : " ROUT", 6);
            if (tessera.midi_tr[k]) {                   /* (TRANSPOSE, in semitones) */
                str_cpy(b + str_len(b), " ", 2);
                midi_tr_text(b + str_len(b), tessera.midi_tr[k]);
            }
        }
        mo_text(b, 18, y, ch == MIDI_OUT_NONE ? mo_tdim(k) : MO_TRK(k));
    }
    if (settings_midi_out != MIDI_OUT_ALL)
        mo_text(settings_midi_out == MIDI_OUT_OFF ? "NOTES OUT: OFF" : "NOTES OUT: KEYS", 2, 101, MO_DIM);
}
/* CPU%'s own display smoothing (Theo 2026-11-14: the bar and the number were jittery; still was in 3.5.2): a
 * running average kept at 4 extra bits of precision (Q4), one pole, about 1/32 of the remaining gap closed a
 * draw -- a few tenths of a second to settle, faster for a bigger real jump than for a one-draw wobble. Two
 * tries at a window/histogram version (48 and then 24 raw samples kept) each grew the image by thousands of
 * bytes more than their own size, apparently from shifting other code's addressing in this toolchain; this one
 * keeps its added state small. UI-only: song.cpu_q8 and cpu_peak_q8 (the console, the screen reader, #586's
 * shedding) are unchanged; only this readout is steadied.
 * Two bugs in the 3.5.2 version, found from Theo's "still jitters" report and a standalone simulation (not a
 * device test: this is a pure function of its inputs), fixed together:
 * 1. C's >> on a negative value rounds toward -infinity, not zero, so a gap of -1..-31 stepped by -1 while the
 *    same-size positive gap (0..31) stepped by 0 -- biased the average to drift down. Rounding the step toward
 *    zero (symmetric either side of 0) fixes the bias, but on its own barely touches the jitter: simulated
 *    against noisy input, the shown number still changed on about 1 draw in 8.
 * 2. The real jitter is the display truncating a continuously-moving average (acc_q4) to a whole number
 *    (`>> CPU_DISP_SHIFT`) with no hysteresis: ordinary noise in the average wobbles it back and forth across
 *    a whole-percent line, and every crossing changes what's shown, even though the average itself is behaving.
 *    `disp` now only moves once acc_q4 is CPU_DISP_MARGIN past the line, not right on it (a Schmitt trigger on
 *    the display, not the average) -- changes dropped to 0 and 8 in two simulated 400-draw runs (vs. 48 and 49
 *    without it) with everything else the same. */
#define CPU_DISP_SHIFT 4u                     /* Q4: acc_q4 = the shown value's average, x16 */
#define CPU_DISP_MARGIN 3u                    /* Q4 units (~0.2 points) past the line before disp follows */
static uint32_t cpu_disp_smooth(uint32_t raw)
{
    static uint16_t acc_q4 = 0xFFFFu;
    static uint8_t disp;
    int32_t target, diff, step;
    uint32_t cand;
    if (raw > 100u) raw = 100u;
    target = (int32_t)(raw << CPU_DISP_SHIFT);
    if (acc_q4 == 0xFFFFu) {
        acc_q4 = (uint16_t)target;
        disp = (uint8_t)raw;
        return disp;
    }
    diff = target - (int32_t)acc_q4;
    step = diff >= 0 ? diff >> 5 : -((-diff) >> 5);   /* toward zero, symmetric either side of 0 */
    acc_q4 = (uint16_t)((int32_t)acc_q4 + step);
    cand = (uint32_t)(acc_q4 >> CPU_DISP_SHIFT);
    if (cand > disp && acc_q4 >= (uint16_t)((cand << CPU_DISP_SHIFT) + CPU_DISP_MARGIN))
        disp = (uint8_t)cand;
    else if (cand < disp && acc_q4 <= (uint16_t)((disp << CPU_DISP_SHIFT) - CPU_DISP_MARGIN))
        disp = (uint8_t)cand;
    return disp;
}
/* GLO > SYSTEM: what the voices and the CPU are doing. VOICES: the budget's points sounding now of BUDGET (the one
 * in effect, voice.c voice_budget) as a bar; CPU: the average as a bar, the recent peak a tick (as KNOB 4's numbers) */
static void mo_pic_load(const char *k, uint32_t a, uint32_t pk, uint32_t n, const char *v, int32_t y)
{
    mo_text(k, 2, y, MO_DIM);
    mo_textr(v, 118, y, MO_INK);
    mo_box(2, y + 10, 116, 7, MO_DIM);
    a = a > n ? n : a;
    if (a) mo_fill(3, y + 11, (int32_t)(a * 114u / n), 5, MO_INK);
    if (pk) mo_vl(2 + (int32_t)((pk > n ? n : pk) * 114u / n), y + 8, 11, MO_INK);
}
static void mo_pic_system(void)
{
    char b[16];
    uint32_t used = voices_busy(), bud = voice_budget(), a = cpu_disp_smooth(song.cpu_q8 * 100u / 256u),
             pk = song.cpu_peak_q8 * 100u / 256u;
#if !MELODEE_VOICE_BUDGET
    uint32_t p, i;                                      /* no budget (the plugin): the voices sounding of all the slots */
    for (p = used = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            used += trk[p].v[i].active && trk[p].v[i].stage != 4u;
    bud = NPART * NVOICE;
#endif
    fmt_int(b, (int32_t)used);
    str_cpy(b + str_len(b), "/", 2);
    fmt_int(b + str_len(b), (int32_t)bud);
    mo_pic_load("VOICES", used, 0, bud ? bud : 1u, b, 56);
    fmt_int(b, (int32_t)(a > 99u ? 99u : a));
    str_cpy(b + str_len(b), "/", 2);
    fmt_int(b + str_len(b), (int32_t)(pk > 99u ? 99u : pk));
    str_cpy(b + str_len(b), "%", 2);
#if MELODEE_DUAL_CORE
    mo_pic_load(audio_worker_online ? "CPU" : "CPU 1 CORE", a, pk, 100u, b, 80);   /* (CPU1 retired: a fault or
                                                         * misreads, audio_worker.h; until power-off, half the room) */
#else
    mo_pic_load("CPU", a, pk, 100u, b, 80);
#endif
#if MELODEE_VOICE_BUDGET
    {                                                   /* since power-on (ui.c ovl_tick): the audio caught up by */
        uint32_t f = ovl.tot_sheds > 999u ? 999u : ovl.tot_sheds, l = ovl.tot_late > 999u ? 999u : ovl.tot_late;
        str_cpy(b, "FADED ", sizeof b);                 /* fading voices; LATE: a half late, a crackle */
        fmt_int(b + str_len(b), (int32_t)f);
        mo_text(b, 2, 99, f ? MO_INK : MO_DIM);
        str_cpy(b, "LATE ", sizeof b);
        fmt_int(b + str_len(b), (int32_t)l);
        mo_textr(b, 118, 99, l ? MO_INK : MO_DIM);
    }
#endif
}
/* GLO > MIDI IN: the channel each track hears (ROUT's range, SEL: all to the selected track, DRUM's channel to the
 * first DRUM track and to no other; seq.c midi_track) */
static void mo_pic_midiin(void)
{
    uint32_t route = (uint32_t)song.g[G_ROUTE], first = route > 1u ? (route - 1u) * 4u : 0u, d = settings_drumch, dk, k;
    mo_pic_track_rows();
    for (dk = 0; dk < NTRK && !drum_track(&trk[dk]); dk++) {}
#if CORE_TRACKS > 4
    if (!d || dk >= NTRK || (route != 1u && (d - 1u < first || d - 1u - first >= NPART)))
        d = 0;                                          /* (8 tracks: ROUT's range is a channel a track, seq.c) */
#else
    if (!d || dk >= NTRK || (route != 1u && (d - 1u < first || d - 1u - first >= 4u)))
        d = 0;                                          /* (DRUM's channel outside ROUT's range: not heard) */
#endif
    for (k = UI_BASE; k < UI_BASE + UI_NT; k++) {      /* (8 tracks: the selected track's bank) */
        int32_t y = 54 + (int32_t)(k - UI_BASE) * 11;
        uint32_t ch = route == 1u ? (k == song.sel ? 17u : 0u) : first + k + 1u;
#if CORE_TRACKS > 4
        if (route != 1u && ch > 16u) ch = 0;           /* (past channel 16: ROUT's range doesn't reach it) */
#endif
        char n[3] = {'T', (char)('1' + k), 0}, b[16];
        if (d && k == dk) ch = d;
        else if (d && ch == d) ch = 0;
        mo_invc(n, 3, y, MO_TRK(k));
        if (ch == 17u) {
            str_cpy(b, "ALL CHANNELS", sizeof b);
        } else if (ch) {
            str_cpy(b, "CH ", sizeof b);
            fmt_int(b + 3, (int32_t)ch);
            if (d && k == dk) str_cpy(b + str_len(b), " DRUM", 6);
        } else {
            str_cpy(b, "--", sizeof b);
        }
        mo_text(b, 18, y, ch ? MO_TRK(k) : mo_tdim(k));
    }
}
#if TESSERA_MIDI_ONLY
#if TESSERA_MIDI_ONLY
/* MIDI's 0..127 as a bar, its box at y (8 px): lo..hi lit (lo > hi: none); keys: a tick under each C, C-1 and G9
 * under its ends (ENV CC / LFO CC, PITCH, ROUTE) */
#define M127X(v) (8 + (int32_t)(v) * 103 / 127)
static void mo_bar127(int32_t y, int32_t lo, int32_t hi, int keys)
{
    int32_t c;
    mo_box(8, y, 104, 8, MO_DIM);
    if (lo <= hi) mo_fill(M127X(lo), y + 2, M127X(hi) - M127X(lo) + 1, 4, MO_INK);
    if (!keys) return;
    for (c = 0; c <= 120; c += 12) mo_fill(M127X(c), y + 9, 1, 2, MO_DIM);
    mo_text("C-1", 8, y + 16, MO_DIM);
    mo_textr("G9", 112, y + 16, MO_DIM);
}
/* ENV CC / LFO CC (Tessera MIDI, midi_out.c tm_mod_tick): where the CC moves on a 0..127 bar. ENV sends BASE and up to
 * 2 x DEPTH more as the envelope opens; LFO swings DEPTH either side of BASE; both held to 0..127. DEPTH 0 sends none */
static void mo_pic_ccspan(const track_t *t, int lfo)
{
    int32_t base = t->p[lfo ? P_LBASE : P_EBASE], depth = t->p[lfo ? P_LDEPTH : P_EDEPTH], lo, hi, x0;
    char b[24], n[8];
    lo = base + (((lfo ? 1 : 2) * depth * (lfo ? -32768 : 0)) >> 15);   /* (the ends as tm_mod_tick sends them: */
    hi = base + (((lfo ? 1 : 2) * depth * 32767) >> 15);                  /*  its source at each end) */
    if (lo > hi) { x0 = lo; lo = hi; hi = x0; }
    lo = clamp(lo, 0, 127); hi = clamp(hi, 0, 127); base = clamp(base, 0, 127);
    mo_bar127(70, depth ? lo : 1, depth ? hi : 0, 0);
    if (depth) {
        str_cpy(b, lfo ? "SWINGS " : "SENDS ", sizeof b);
        fmt_int(n, lo); str_cpy(b + str_len(b), n, sizeof b - str_len(b));
        str_cpy(b + str_len(b), " TO ", sizeof b - str_len(b));
        fmt_int(n, hi); str_cpy(b + str_len(b), n, sizeof b - str_len(b));
    } else str_cpy(b, "DEPTH 0: OFF", sizeof b);
    mo_fill(M127X(base), 66, 1, 16, MO_INK);
    mo_text(b, 60 - mo_tw(b) / 2, 56, depth ? MO_INK : MO_DIM);
    mo_text("0", 8, 84, MO_DIM);
    mo_textr("127", 112, 84, MO_DIM);
}
#endif
#if TESSERA_MIDI_ONLY
/* the FX pages' pictures (VELOCITY ..): what each shows, in words, drawn with it and said by the reader as the page
 * opens and as a knob turns (ui_speak.c sp_screen, sp_knob); 0: the page has none */
static void mo_cat(char *b, uint32_t size, const char *s) { str_cpy(b + str_len(b), s, size - str_len(b)); }
static void mo_catn(char *b, uint32_t size, int32_t v) { char n[12]; fmt_int(n, v); mo_cat(b, size, n); }
static int32_t tm_pic_vin(const track_t *t) { return t->p[P_MVEL] > 0 ? t->p[P_MVEL] : 64; }   /* (FEEL's VEL: all) */
/* ECHO (midi_out.c mfx_on_at): repeat i of a note of middle velocity (VELOCITY's, as tm_pic_vin) and middle C, its
 * velocity and semitones on (i 0: the note); returns how many repeats are sent, i < 0: *v the last one's */
static int32_t tm_pic_echo(const track_t *t, int32_t i, int32_t *v)
{
    int32_t r = clamp(t->p[P_MECHO], 0, 8), fade = clamp(t->p[P_MEFADE], 0, 100), k, n = 60;
    *v = mfx_vel(t, tm_pic_vin(t));
    for (k = 1; k <= r && k != i + 1; k++) {
        int32_t w = *v * (100 - fade) / 100;
        if (w < 1 || n + t->p[P_MEPIT] < 0 || n + t->p[P_MEPIT] > 127) break;
        *v = w; n += t->p[P_MEPIT];
    }
    return i < 0 ? k - 1 : n - 60;
}
/* ROUTE (midi_out.c, tessera.rt): line 0, the SPLIT's notes and their channel; line 1, the rest's (the track's) */
static void tm_route_words(const track_t *t, uint32_t line, char *b, uint32_t size)
{
    const tess_rt_t *r = &tessera.rt[song.sel % TESSERA_TRACKS];
    uint32_t ch = midi_out_channel(t);
    b[0] = 0;
    if (!line) {
        if (!r->sp_ch) { mo_cat(b, size, "NO SPLIT"); return; }
        if (r->sp_lo > 127u - r->sp_hi) { mo_cat(b, size, "SPLIT EMPTY"); return; }
        mfx_note_cat(b, size, r->sp_lo);
        mo_cat(b, size, "..");
        mfx_note_cat(b, size, 127 - r->sp_hi);
        mo_cat(b, size, ": CH");
        mo_catn(b, size, r->sp_ch);
        return;
    }
    mo_cat(b, size, r->sp_ch && r->sp_lo <= 127u - r->sp_hi ? "THE REST: " : "ALL: ");
    if (ch == MIDI_OUT_NONE) mo_cat(b, size, "MIDI OFF");
    else { mo_cat(b, size, "CH"); mo_catn(b, size, (int32_t)ch + 1); }
}
static int tm_pic_words(char *b, uint32_t size)
{
    const page_t *p = cur_page();
    const track_t *t = TSEL;
    b[0] = 0;
    if (p->scope == SC_TMTX && p->graph == GR_NONE && p->id[0] == TXID_RT_PORT) {   /* ROUTE: the SPLIT, the rest */
        tm_route_words(t, 0, b, size);
        mo_cat(b, size, ", ");
        tm_route_words(t, 1, b + str_len(b), size - str_len(b));
        return 1;
    }
    if (p->scope != SC_TRACK || p->graph != GR_NONE) return 0;
    if (p->id[0] == P_MVMIN) {                          /* VELOCITY: where a middle note lands (FEEL's VEL: every note) */
        mo_cat(b, size, t->p[P_MVEL] > 0 ? "VEL " : "IN ");
        mo_catn(b, size, tm_pic_vin(t));
        mo_cat(b, size, " OUT ");
        mo_catn(b, size, mfx_vel(t, tm_pic_vin(t)));
        return 1;
    }
    if (p->id[0] == P_MECHO) {                          /* ECHO: the repeats heard, the last one's velocity */
        int32_t v, n = tm_pic_echo(t, -1, &v);
        if (!n) { mo_cat(b, size, "ECHO OFF"); return 1; }
        mo_catn(b, size, n);
        mo_cat(b, size, n == 1 ? " REPEAT, LAST " : " REPEATS, LAST ");
        mo_catn(b, size, v);
        return 1;
    }
    return 0;
}
/* VELOCITY (midi_out.c mfx_vel): the curve, the velocity in along, out up, as sent; a dot where a middle 64 (or FEEL's
 * VEL, every note's) goes out, its numbers beside */
static void mo_pic_vel(const track_t *t)
{
    int32_t c, x, y, px = 0, py = 0, v = tm_pic_vin(t);
    char b[24], *o;
#define VLY(v) (102 - ((v) - 1) * 47 / 126)
    mo_box(8, 54, 50, 50, MO_DIM);
    for (c = 0; c < 48; c++) {
        x = 9 + c;
        y = VLY(mfx_vel(t, 1 + c * 126 / 47));
        if (c) mo_line(px, py, x, y, MO_INK);
        px = x; py = y;
    }
    x = 9 + (v - 1) * 47 / 126;
    y = VLY(mfx_vel(t, v));
#undef VLY
    mo_fill(x, y + 2, 1, 103 - y - 2, MO_DIM);
    mo_fill(x - 1, y - 1, 3, 3, MO_INK);
    tm_pic_words(b, sizeof b);
    for (o = b; *o && !(o[0] == ' ' && o[1] == 'O'); o++)
        ;
    if (*o) *o++ = 0;                                   /* (two lines: IN n, OUT n) */
    mo_text(b, 66, 66, MO_INK);
    mo_text(o, 66, 78, MO_INK);
}
/* ECHO: the note and its repeats as dots along a time line, as big as loud (FADE), up or down by PITCH, TIME apart
 * (a beat 24 px; squeezed to fit 8), the sentence over them */
static void mo_pic_echo(const track_t *t)
{
    static const uint8_t T24[8] = {3, 4, 6, 8, 9, 12, 18, 24};   /* (midi_out.c mfx_on_at's TIME24, MFX_MS) */
    static const uint16_t MS[12] = {10, 20, 30, 40, 50, 75, 100, 150, 200, 300, 400, 500};
    int32_t ti = clamp(t->p[P_METIME], 0, 19), v, i, n = tm_pic_echo(t, -1, &v), dx, x, y, d, top;
    uint32_t bs = beat_samples();
    char b[24];
    dx = ti < 8 ? T24[ti] : bs ? (int32_t)(mfx_ms(MS[ti - 8]) * 24u / bs) : 24;
    if (n && dx * n > 100) dx = 100 / n;
    if (dx < 2) dx = 2;
    top = tm_pic_echo(t, n, &v);                        /* (the last one's semitones: up to 16 px either way) */
    if (top < 0) top = -top;
    if (top < 16) top = 16;
    mo_fill(8, 100, 104, 1, MO_DIM);
    for (i = 0; i <= n; i++) {
        d = tm_pic_echo(t, i, &v);
        x = 10 + i * dx;
        y = 80 - d * 16 / top;
        d = 2 + v * 5 / 127;                            /* (2..7 px across) */
        mo_fill(x, 98, 1, 2, MO_DIM);
        mo_fill(x - d / 2, y - d / 2, d, d, MO_INK);
    }
    tm_pic_words(b, sizeof b);
    mo_text(b, 60 - mo_tw(b) / 2, 54, n ? MO_INK : MO_DIM);
}
/* ROUTE (FX): SPLIT's notes (as played) lit on MIDI's 0..127, their channel over it, the track's for the rest under */
static void mo_pic_route(const track_t *t)
{
    const tess_rt_t *r = &tessera.rt[song.sel % TESSERA_TRACKS];
    char b[24];
    mo_bar127(70, r->sp_ch ? r->sp_lo : 1, r->sp_ch ? 127 - r->sp_hi : 0, 1);
    tm_route_words(t, 0, b, sizeof b);
    mo_text(b, 60 - mo_tw(b) / 2, 54, r->sp_ch ? MO_INK : MO_DIM);
    tm_route_words(t, 1, b, sizeof b);
    mo_text(b, 60 - mo_tw(b) / 2, 98, MO_INK);
}
/* TEMPO (Theo 2026-12-08: a picture of its own): two beats, 8 steps of 14 px. BPM: a beat's length in ms; SWG: the
 * offbeats later (core.h swing_step_len: 0.4 of a step at 100); GRV: each step's height its velocity and its nudge
 * (midi_out.c mo_groove, its first 8 steps); QNT: the ticks recordings snap to. What the knob turning changes is lit */
static void mo_pic_tempo(void)
{
    static const uint8_t QG[11] = {0, 24, 12, 6, 3, 16, 8, 48, 96, 192, 255};   /* (QNT's grid, in 1/6 steps) */
    uint32_t g = (uint32_t)song.g[G_GROOVE], q = (uint32_t)TSEL->p[P_RECQ] % 11u, i, b, h;
    int32_t bpm = song.g[G_BPM] > 0 ? song.g[G_BPM] : 120, sw = track_swing(TSEL), x;
    char m[24];
    fmt_int(m, 60000 / bpm);
    str_cpy(m + str_len(m), " MS A BEAT", 12);
    mo_text(m, 4, 54, mo_col[0].hot ? MO_HOT : MO_INK);
    for (i = 0; i < 8u; i++) {
        b = g && g <= GRV_N ? grv_byte(g, i) : (i & 3u) ? 0x08u : 0x0Fu;   /* (no groove: the beats a little taller) */
        h = (40u + 5u * (b & 15u)) * 24u / 115u;
        x = 6 + (int32_t)i * 14 + ((i & 1u) ? sw * 56 / 1000 : 0) + (g && g <= GRV_N ? (int32_t)(b >> 4) * 14 / 20 : 0);
        mo_fill(x, 92 - (int32_t)h, 4, (int32_t)h, mo_col[3].hot || (mo_col[1].hot && (i & 1u)) ? MO_HOT : MO_INK);
    }
    mo_hl(4, 93, 112, MO_DIM);
    if (q && QG[q] <= 48u)                              /* (QNT: a tick a grid line; 1/1 and longer: past the picture) */
        for (i = 0; i < 48u; i += QG[q]) mo_vl(6 + (int32_t)i * 14 / 6, 95, 3, mo_col[2].hot ? MO_HOT : MO_DIM);
    mo_text("TAP: GLO + F4", 4, 101, MO_DIM);
}
/* FX > CHANNELS (midi_out.c mo_route): a chord of four, the lowest at the foot, each to the channel it goes out on:
 * OFF all on the track's; CHORD up from it, a note a channel; ROUND the notes in turn (drawn one after another);
 * COUNT the cells from the track's channel (MIDI CH, KNOB 4: the first cell, AUTO as it resolves); BASS not SAME: the
 * lowest to a cell of its own. MONO and kits: one channel */
static void mo_pic_channels(void)
{
    uint32_t k = song.sel % TESSERA_TRACKS, poly = trk_vmode(TSEL) == V_POLY && !drum_track(TSEL), own = midi_out_channel(TSEL),
             rr = poly ? tessera.ch_rr[k] % 3u : 0u, n = rr ? (tessera.ch_rrn[k] ? clamp(tessera.ch_rrn[k], 2, 8) : TESS_RR_DEF) : 1u,
             bass = poly ? tessera.ch_bassch[k] : 0u, i;
    int32_t cw = 76 / (int32_t)n, cx;
    char b[8];
    if (own == MIDI_OUT_NONE) {
        mo_textc("MIDI OUT: CH OFF", 60, 74, mo_col[3].hot ? MO_HOT : MO_DIM);
        return;
    }
    mo_text("CH", 4, 56, mo_col[3].hot ? MO_HOT : MO_DIM);
    mo_text("NOTES", 4, 84, MO_DIM);
    for (i = 0; i < n; i++) {                           /* (the cells: the channels SPREAD uses, from the track's) */
        cx = 40 + (int32_t)i * cw;
        mo_box(cx, 54, cw - 2, 11, mo_col[1].hot ? MO_HOT : MO_INK);
        fmt_int(b, (int32_t)((own + i) % 16u) + 1);
        mo_textc(b, cx + (cw - 2) / 2, 56, MO_INK);
    }
    if (bass) {                                         /* (BASS: its own cell, under the lowest note) */
        str_cpy(b, "BASS ", 6);
        fmt_int(b + 5, (int32_t)bass);
        mo_box(40, 96, 46, 11, mo_col[2].hot ? MO_HOT : MO_INK);
        mo_textc(b, 63, 98, MO_INK);
    }
    for (i = 0; i < 4u; i++) {                          /* (the notes, low to high from the left) */
        int32_t nx = 46 + (int32_t)i * 20, to = rr ? (int32_t)((i - (bass != 0u)) % n) : 0;
        mo_fill(nx - 2, 83, 5, 5, MO_INK);
        if (bass && !i) mo_vl(nx, 89, 7, mo_col[2].hot ? MO_HOT : MO_INK);
        else mo_line(nx, 82, 40 + to * cw + (cw - 2) / 2, 66, mo_col[0].hot ? MO_HOT : MO_INK);
    }
}
/* GLO's PROGRAM: the track's DEVICE in full (its knob shows five letters: DIGIT for DIGITONE), twice the size */
static void mo_pic_device(void)
{
    int32_t v = tpl_track(song.sel % TESSERA_TRACKS);
    char b[TPL_NAME + 1];
    mo_textc("DEVICE", 60, 54, MO_DIM);
    if (!v || !tpl_name((uint32_t)v - 1u)[0]) {
        mo_textc(v ? "AN EMPTY SLOT" : "NONE", 60, 70, mo_col[3].hot ? MO_HOT : MO_INK);
        mo_textc("TEMPLATES COME FROM", 60, 88, MO_DIM);
        mo_textc("THE WEB EDITOR", 60, 97, MO_DIM);
        return;
    }
    memcpy(b, tpl_name((uint32_t)v - 1u), TPL_NAME);
    b[TPL_NAME] = 0;
    mo_text_s(b, 60 - (int32_t)str_len(b) * 6 + 1, 68, 2, mo_col[3].hot ? MO_HOT : MO_INK);
}
#endif
/* FEEL (midi_out.c mfx_tick, mfx_on): a four-note chord, low note at the bottom, each start where STRUM, DIR and STRUM
 * CURVE put it (RANDOM: one order of many), a line on while it holds; HUMAN: dim after each start, how late it may
 * come. The time line fits the spread; the words give it in ms */
static void mo_pic_feel(const track_t *t)
{
    static const uint8_t RND[4] = {2, 0, 3, 1};         /* (RANDOM: the note started i-th, 0 the lowest) */
    int32_t hm = clamp(t->p[P_MHUMAN], 0, 100) * 20 / 100 * 10, end, i, n, x, y, dir = clamp(t->p[P_MSDIR], 0, 2);
    char b[24];
    end = (mfx_strum_at10(t, 3) + hm) * 5 / 4;           /* (room after the last start: it holds too) */
    if (end < 10) end = 10;
#define FLX(v) (10 + (v) * 90 / end)
    for (i = 0; i < 4; i++) {
        n = dir == 0 ? i : dir == 1 ? 3 - i : RND[i];
        y = 86 - n * 8;
        x = FLX(mfx_strum_at10(t, (uint32_t)i));
        if (hm) mo_fill(x, y + 1, FLX(mfx_strum_at10(t, (uint32_t)i) + hm) - x + 1, 3, MO_DIM);
        mo_fill(x, y, 2, 5, MO_INK);
        mo_fill(x + 2, y + 2, 110 - x, 1, MO_INK);
    }
#undef FLX
    mo_fill(10, 94, 101, 1, MO_DIM);
    mfx_feel_words(t, 0, b, sizeof b);
    mo_text(b, 60 - mo_tw(b) / 2, 52, MO_INK);
    mfx_feel_words(t, 1, b, sizeof b);
    mo_text(b, 60 - mo_tw(b) / 2, 98, MO_DIM);
}
/* NUDGE (midi_out.c mo_lead): the beat, dim, and the track's notes as a bar NUDGE away from it, -20..20 ms */
static void mo_pic_nudge(const track_t *t)
{
    int32_t n = clamp(t->p[P_MNUDGE], -20, 20), v;
    char b[24];
    mo_fill(10, 80, 101, 1, MO_DIM);
    for (v = -20; v <= 20; v += 5) mo_fill(60 + v * 5 / 2, 78, 1, 5, MO_DIM);
    mo_fill(60, 70, 1, 21, MO_DIM);
    mo_fill(59 + n * 5 / 2, 72, 3, 17, MO_INK);
    mo_text("EARLY", 10, 62, MO_DIM);
    mo_textr("LATE", 111, 62, MO_DIM);
    mfx_nudge_words(t, 0, b, sizeof b);
    mo_text(b, 60 - mo_tw(b) / 2, 52, MO_INK);
    mfx_nudge_words(t, 1, b, sizeof b);
    mo_text(b, 60 - mo_tw(b) / 2, 96, MO_DIM);
}
/* PITCH (midi_out.c mfx_on, mfx_range): MIDI's notes 0..127 as a bar, C's ticked, LOW..HIGH lit (where notes fold
 * to); middle C as it goes out, tall, and its DOUBLE beside it. A drum track: its words only */
static void mo_pic_pitch(const track_t *t)
{
    int32_t f = (int32_t)mfx_range(t, 60u), d = t->p[P_MDBL], lo = clamp(t->p[P_MRLO], 0, 127), hi = clamp(t->p[P_MRHI], 0, 127);
    char b[24];
    mfx_pitch_words(t, 0, b, sizeof b);
    mo_text(b, 60 - mo_tw(b) / 2, 52, MO_INK);
    if (drum_track(t)) return;
    mo_bar127(70, lo, hi, 1);
    f = clamp(f, 0, 127);
    mo_fill(M127X(f) - 1, 64, 3, 20, MO_INK);
    if (d && f + d >= 0 && f + d <= 127) mo_fill(M127X(f + d), 66, 1, 16, MO_INK);
    mfx_pitch_words(t, 1, b, sizeof b);
    mo_text(b, 60 - mo_tw(b) / 2, 98, MO_DIM);
}
/* SCENES (scene.c): the crossfader, A's number at its left end, B's at its right, the thumb at XFADE; FOLLOW gliding
 * (FORM, n BAR): a mark over where to. Under it each track's LEVEL: a tick at scene A's (left edge), at B's (right),
 * the fill to the LEVEL now, so XFADE turned slides every track between its marks. The selected track's number lit */
static int32_t scf_target(void);                        /* (scene.c) */
static void mo_pic_scenes(void)
{
    uint32_t a = tessera.sc_a % TESS_SC_N, b = (tessera.sc_b ^ 1u) % TESS_SC_N, tr;
    int32_t x0, v, to = scf_target();
    char n[4];
#define SXX(v) (14 + (int32_t)(v) * 91 / 127)
#define SCY(v) (96 - (int32_t)(v) * 28 / 127)
    mo_fill(14, 60, 92, 1, MO_DIM);
    fmt_int(n, (int32_t)a + 1); mo_textr(n, 11, 57, MO_INK);
    fmt_int(n, (int32_t)b + 1); mo_text(n, 109, 57, MO_INK);
    if (to >= 0 && to != tessera.sc_x) { mo_fill(SXX(to) - 2, 52, 5, 1, MO_INK); mo_fill(SXX(to) - 1, 53, 3, 1, MO_INK); mo_fill(SXX(to), 54, 1, 1, MO_INK); }
    mo_fill(SXX(tessera.sc_x) - 1, 56, 3, 9, MO_INK);
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        x0 = 14 + (int32_t)tr * 12;
        v = clamp(trk[tr].p[P_LEVEL], 0, 127);
        mo_fill(x0 + 2, 68, 3, 29, MO_DIM);
        mo_fill(x0 + 2, SCY(v), 3, 97 - SCY(v), MO_INK);
        mo_fill(x0, SCY(tessera.sc_xset >> a & 1u ? tessera.sc_ex[a][tr][0] : v), 2, 1, MO_INK);
        mo_fill(x0 + 5, SCY(tessera.sc_xset >> b & 1u ? tessera.sc_ex[b][tr][0] : v), 2, 1, MO_INK);
        fmt_int(n, (int32_t)tr + 1); mo_text(n, x0 + 1, 100, tr == song.sel ? MO_INK : MO_DIM);
    }
#undef SXX
#undef SCY
}
/* FX > LOOPBACK (midi_out.c lb_*): the notes' and the clock's time back, average and spread, and the spread of the
 * pulses' intervals, in ms to a tenth; nothing back yet: what to cable. Drawn, it keeps the measuring on */
static void mo_pic_loop(void)
{
    uint32_t r;
    char b[16];
    if (fm1_ms - lb.seen >= 600u) lb.live = 0;          /* (opened again: it starts afresh with what goes out next) */
    lb.seen = fm1_ms ? fm1_ms : 1u;
    if (!lb.n[0] && !lb.n[1]) {
        mo_text(LB_ROW[5], 2, 60, MO_INK);
        mo_text(LB_ROW[6], 2, 72, MO_DIM);
        return;
    }
    for (r = 0; r < 5u; r++) {
        int on = lb_val(r, b, sizeof b);
        mo_text(LB_ROW[r], 2, 52 + (int32_t)r * 11, on ? MO_INK : MO_DIM);
        mo_textr(b, 118, 52 + (int32_t)r * 11, on ? MO_INK : MO_DIM);
    }
}
/* GLO > MONITOR (midi_out.c mon): the i-th newest event as a line, "TRS CH3 ON C4 100", "OUT2 CH1 CC74 64" (in: its
 * input, USB TRS D1..D4; out: OUT, or OUT and its devices); 0 none */
static int mon_line(uint32_t i, char *b)
{
    static const char *const SRC[7] = {"OUT", "USB", "TRS", "D1", "D2", "D3", "D4"};
    uint32_t p, s, d1, d2, k, c;
    if (i >= MON_N || i >= mon.w) return 0;
    k = (uint32_t)(uint8_t)(mon.w - 1u - i) % MON_N;
    p = mon.pkt[k]; s = p >> 8 & 0xFFu; d1 = p >> 16 & 0x7Fu; d2 = p >> 24 & 0x7Fu;
    str_cpy(b, SRC[mon.from[k] % 7u], 4);
    if (!mon.from[k])                                   /* (out to some devices only: their numbers) */
        for (c = p >> 4 & 15u, k = 0; c; c >>= 1, k++) if (c & 1u) { char n[2] = {(char)('1' + k), 0}; str_cpy(b + str_len(b), n, 2); }
    if (s >= 0xF0u) {
        str_cpy(b + str_len(b), s == 0xFAu ? " START" : s == 0xFBu ? " CONTINUE" : s == 0xFCu ? " STOP" : s == 0xF2u ? " SPP" :
                                " SYSTEM", 10);
        return 1;
    }
    str_cpy(b + str_len(b), " CH", 4);
    fmt_int(b + str_len(b), (int32_t)(s & 15u) + 1);
    switch (s & 0xF0u) {
    case 0x90u: if (d2) { str_cpy(b + str_len(b), " ON ", 5); break; } /* fall through: velocity 0, an off */
    case 0x80u: str_cpy(b + str_len(b), " OFF ", 6); break;
    case 0xA0u: str_cpy(b + str_len(b), " PAT ", 6); break;
    case 0xB0u: str_cpy(b + str_len(b), " CC", 4); fmt_int(b + str_len(b), (int32_t)d1); str_cpy(b + str_len(b), " ", 2);
                fmt_int(b + str_len(b), (int32_t)d2); return 1;
    case 0xC0u: str_cpy(b + str_len(b), " PC ", 5); fmt_int(b + str_len(b), (int32_t)d1 + 1); return 1;
    case 0xD0u: str_cpy(b + str_len(b), " PRESS ", 8); fmt_int(b + str_len(b), (int32_t)d1); return 1;
    default: str_cpy(b + str_len(b), " BEND ", 7); fmt_int(b + str_len(b), (int32_t)(d1 | d2 << 7) - 8192); return 1;
    }
    str_cpy(b + str_len(b), N_NOTE[d1 % 12u], 3);       /* (a note, its octave: C4 = 60) */
    fmt_int(b + str_len(b), (int32_t)d1 / 12 - 1);
    if ((s & 0xF0u) != 0x80u && d2) { str_cpy(b + str_len(b), " ", 2); fmt_int(b + str_len(b), (int32_t)d2); }
    return 1;
}
/* MIDI SETUP > TUNER (crow.c tn): the note heard on crow's input 1 and its cents off, a needle over -50 .. 50 cents
 * (in tune, within 3: a block at the middle), its Hz; under them AUTO's step or result, or what to patch */
static void mo_pic_tuner(void)
{
    char b[28];
    int32_t c, x, i;
    crow_tuner_keep();
    for (i = -50; i <= 50; i += 25)                     /* the scale: a tick each 25 cents, the middle's longer */
        mo_fill(60 + i, i ? 70 : 66, 1, i ? 6 : 14, MO_DIM);
    mo_fill(10, 76, 101, 1, MO_DIM);
    if (crow_tuner_line(0, b, sizeof b)) {
        int32_t n = (tn.p + 500) / 1000;
        c = tn.p - n * 1000;                            /* (tenths of a cent) */
        tn_note(b, n);
        mo_text(b, 2, 54, MO_INK);
        tn_cents(b, c, 1);
        str_cpy(b + str_len(b), "ct", 3);
        mo_textr(b, 118, 54, MO_INK);
        x = 60 + c / 10;
        if (c >= -30 && c <= 30) mo_fill(57, 65, 7, 16, MO_INK);   /* (in tune) */
        else mo_fill(x - 1, 64, 3, 18, MO_INK);
        if (crow_tuner_line(1, b, sizeof b)) mo_text(b, 2, 86, MO_INK);
    }
    if (crow_tuner_line(2, b, sizeof b)) mo_text(b, 2, 98, tn.st == TN_DONE || tn.st == TN_FAIL ? MO_INK : MO_DIM);
}
/* MONITOR: the newest event at the top; none yet: what it waits for. Drawn, it keeps watching */
/* FX > DEVICES: each port, DEV 1..4, its device: playing (its name, ink), away (its VID:PID, kept for it), none */
static void mo_pic_devs(void)
{
    uint32_t p, id, st, k, away = 0;
    char b[20];
    for (p = 0; p < 4u; p++) {
        st = tm_dev(p, &id);
        b[0] = (char)('1' + p), b[1] = ' ';
        if (st == 2u) str_cpy(b + 2, tm_dev_nm[p], sizeof b - 2u);
        else if (st) {                                  /* "2 AWAY 1209:0001" */
            str_cpy(b + 2, "AWAY ", 6);
            for (k = 0; k < 9u; k++) b[7 + k] = k == 4u ? ':' : "0123456789ABCDEF"[id >> (28u - 4u * (k - (k > 4u))) & 15u];
            b[16] = 0;
            away = 1;
        } else str_cpy(b + 2, "--", 3);
        mo_text(b, 2, 42 + (int32_t)p * 11, st == 2u ? MO_INK : MO_DIM);
    }
    mo_text(away ? "OCT- + KNOB: FORGET" : "KNOB: PICK A DEVICE", 2, 90, MO_DIM);
}
static void mo_pic_mon(void)
{
    uint32_t r;
    char b[28];
    if (fm1_ms - mon.seen >= 600u) mon.w = 0;           /* (opened again: afresh) */
    mon.seen = fm1_ms ? fm1_ms : 1u;
    if (!mon.w) {
        mo_text("WAITING FOR MIDI", 2, 60, MO_DIM);
        return;
    }
    for (r = 0; mon_line(r, b); r++)
        mo_text(b, 2, 42 + (int32_t)r * 11, r ? MO_DIM : MO_INK);
}
#endif
#include "ui_land.c"                                    /* LANDSCAPE: rain on water */
static void mo_stage_wave(int32_t top, int32_t h, uint16_t c);
/* the value of the knob turning (KNOB k), with its unit, on the picture's foot row at the right */
/* ENV (and the FM operators' ENV pages): attack linear, decay exponential to the sustain, held, release exponential;
 * the area under it hatched dim, the curve and a handle at each segment's end in ink; the segment turning: its handle a ring,
 * its value at the foot */
static void mo_pic_env(const track_t *t)
{
    const page_t *pg = cur_page();
    (void)t;
    int32_t va = page_value(pg, 0), vd = page_value(pg, 1), vs = page_value(pg, 2), vr = page_value(pg, 3);
    int32_t top = 56, bot = 98, x0 = 2, x1 = x0 + 5 + va * 20 / 127, x2 = x1 + 8 + vd * 26 / 127, x4 = 117;
    int32_t x3 = x4 - 12 - vr * 24 / 127, sus = vs * 1000 / 127, hot = pv_hot(), x, py = 0, e = 32768;
    int32_t kd = 75366 / (x2 - x1), kr = 75366 / (x4 - x3), i;
#define MOY(l) (bot - (l) * (bot - top) / 1000)
    for (x = x0; x <= x4; x++) {
        int32_t l, y, seg = x < x1 ? 0 : x < x2 ? 1 : x < x3 ? 2 : 3;
        if (seg == 0) l = (x - x0) * 1000 / (x1 - x0);
        else if (seg == 1) { e = x == x1 ? 32768 : (e * (32768 - kd)) >> 15; l = sus + ((1000 - sus) * e >> 15); }
        else if (seg == 2) l = sus;
        else { e = x == x3 ? 32768 : (e * (32768 - kr)) >> 15; l = x == x4 ? 0 : sus * e >> 15; }
        y = MOY(l);
        if (y < bot && !(x & 1)) mo_vl(x, y + 1, bot - y, MO_DIM);
        if (x > x0) mo_line(x - 1, py, x, y, MO_INK);
        py = y;
    }
    mo_hl(x0, bot, x4 - x0 + 1, MO_INK);
#if TESS_HAS_POINTER
    if (!cv_under) {                                    /* (zones: the corners, dragged: ATK; DEC and SUS; REL and SUS) */
        uz_begin(UZ_G_PIC);
        uz_add(UZ_G_PIC, UZ_POINT, x1 - 3, top - 3, 7, 7, EN_K1, -1, 0, "ATTACK", "");
        uz_add(UZ_G_PIC, UZ_POINT, x2 - 3, MOY(sus) - 3, 7, 7, EN_K1 + 1, EN_K1 + 2, 0, "DECAY / SUS", "");
        uz_add(UZ_G_PIC, UZ_POINT, x3 - 3, MOY(sus) - 3, 7, 7, EN_K1 + 3, EN_K1 + 2, 1, "RELEASE / SUS", "");
    }
#endif
    {
        const int32_t hx[4] = {x1, x2, x3, x4}, hy[4] = {top, MOY(sus), MOY(sus), bot};
        for (i = 0; i < 4; i++) {
            mo_disc(hx[i], hy[i], i == hot ? 3 : 2, MO_BG);
            if (i == hot) mo_circ(hx[i], hy[i], 2, MO_INK);
            else mo_disc(hx[i], hy[i], 1, MO_INK);
        }
    }
#undef MOY
}
/* FM6's EG RATE / EG LVL (operator fm6_opsel) and PITCH EG / LV: the DX7 envelope from L4 by R1..R3 to L1..L3, held,
 * then R4 back to L4 (a slower rate a wider segment); the area under it hatched dim, a point at each level; the knob turning:
 * its segment (a rate) or its point (a level) a ring, its value at the foot. PITCH: the note's own pitch dashed */
static void mo_pic_dxenv(void)
{
    const uint8_t *v = fm6_patch[song.sel % NTRK];
    int pitch = cur_page()->graph == GR_FMPEG, lv = cur_page()->id[0] == FP_L1 || cur_page()->id[0] == FP_PL1;
    const uint8_t *r = pitch ? v + FP_PR1 : v + (5u - fm6_opsel % 6u) * FP_OP + FP_R1;
    const uint8_t *l = pitch ? v + FP_PL1 : v + (5u - fm6_opsel % 6u) * FP_OP + FP_L1;
    int32_t x0 = 2, x1 = 117, top = 58, bot = 98, px[6], py[6], w[5], sum = 30, i, x, hot = pv_hot();
#define DXY(a) (bot - (int32_t)(a) * (bot - top) / 99)
    for (i = 0; i < 4; i++)
        sum += w[i < 3 ? i : 4] = 8 + (99 - r[i]) * 38 / 99;
    w[3] = 30;
    px[0] = x0;
    py[0] = DXY(l[3]);
    for (i = 0; i < 5; i++) {
        px[i + 1] = px[i] + w[i] * (x1 - x0) / sum;
        py[i + 1] = i < 3 ? DXY(l[i]) : i == 3 ? py[3] : DXY(l[3]);
    }
    px[5] = x1;
    for (x = x0, i = 0; x <= x1; x++) {                 /* the area under it */
        int32_t y;
        while (i < 5 && x > px[i + 1]) i++;
        y = i < 5 && px[i + 1] > px[i] ? py[i] + (py[i + 1] - py[i]) * (x - px[i]) / (px[i + 1] - px[i]) : py[5];
        if (y < bot && !(x & 1)) mo_vl(x, y + 1, bot - y, MO_DIM);
    }
    if (pitch) mo_dash(x0, DXY(50), x1 - x0, MO_INK);
    mo_hl(x0, bot, x1 - x0 + 1, MO_INK);
    for (i = 0; i < 5; i++) {
        int seg = i < 3 ? i : i == 4 ? 3 : -1;
        mo_line(px[i], py[i], px[i + 1], py[i + 1], MO_INK);
        if (!lv && seg >= 0 && seg == hot) mo_line(px[i], py[i] - 1, px[i + 1], py[i + 1] - 1, MO_INK);
    }
#if TESS_HAS_POINTER
    if (!cv_under) {                                    /* (zones: the corners R1..R3's ends and the release's: on the
                                                         * rates' page each across, right a slower rate (row bit 0); on
                                                         * the levels' up and down) */
        static const char *const RN[4] = {"R1", "R2", "R3", "R4"}, *const LN[4] = {"L1", "L2", "L3", "L4"};
        uz_begin(UZ_G_PIC);
        for (i = 1; i <= 5; i++) {
            int32_t c = i < 4 ? i - 1 : i == 5 ? 3 : -1, ix = i == 5 ? px[5] - 3 : px[i];
            if (c < 0) continue;
            uz_add(UZ_G_PIC, UZ_POINT, ix - 3, py[i] - 3, 7, 7, lv ? -1 : (int32_t)EN_K1 + c, lv ? (int32_t)EN_K1 + c : -1,
                   lv ? 0 : 1, lv ? LN[c] : RN[c], "");
        }
    }
#endif
    for (i = 1; i < 5; i++) {
        int on = hot >= 0 && (lv ? i == hot + 1 || (hot == 2 && i == 4) : 0);
        mo_disc(px[i], py[i], on ? 3 : 2, MO_BG);
        if (on) mo_circ(px[i], py[i], 2, MO_INK);
        else mo_disc(px[i], py[i], 1, MO_INK);
    }
#undef DXY
}
/* a page with a cutoff: the filter's response as its type shapes it (ui_stage.c flt_curve: flat, the resonance's peak
 * at the cutoff (dashed), the slope); the area under it hatched dim */
#if TESS_HAS_POINTER
static int8_t mo_flt_kc = -1, mo_flt_kr = -1;           /* (the knobs of the picture's CUT and RES, -1 none: set by the
                                                         * caller just before, for the peak's zone) */
#endif
static void mo_pic_filter(int32_t cut, int32_t res, uint32_t type)
{
    int32_t x, fc = 4 + clamp(cut, 0, 127) * 108 / 127, peak = clamp(res, 0, 127) * 20 / 127, y0 = 76, py = 0;
#if TESS_HAS_POINTER
    if (!cv_under && (mo_flt_kc >= 0 || mo_flt_kr >= 0)) {   /* (zones: the peak, dragged: across the cutoff, up and
                                                              * down the resonance) */
        uz_begin(UZ_G_PIC);
        uz_add(UZ_G_PIC, UZ_POINT, fc - 4, y0 - peak - 4, 9, 9, mo_flt_kc, mo_flt_kr, 0, "CUT / RES", "");
    }
    mo_flt_kc = mo_flt_kr = -1;
#endif
    for (x = MO_PY0 + 2; x < 100; x += 3) mo_px(fc, x, MO_INK);
    for (x = 2; x < 118; x++) {
        int32_t d = x - fc, y = y0 - flt_curve(type, d, 16, peak * 16, 14, (100 - y0) * 16, res) / 16;
        y = clamp(y, MO_PY0 + 2, 100);
        if (y < 100 && !(x & 1)) mo_vl(x, y + 1, 100 - y, MO_DIM);
        if (x > 2) mo_line(x - 1, py, x, y, MO_INK);
        py = y;
    }
    mo_hl(2, 100, 116, MO_INK);
}
/* ARP and ARP 2: the notes it plays, a block a step (16 at most): the keys held (else C3 E3 G3) over OCT octaves in
 * MODE's order, low to high bottom to top; the notes and the octaves above. OFF: dim */
static void mo_pic_arp(const track_t *t)
{
    static const uint8_t DEF[3] = {48, 52, 55};
    uint8_t base[16], seq[16];
#if TESS_ARP_X
    uint32_t nb = t->nheld ? t->nheld : 3u, n = 0, i, j, oct = (uint32_t)clamp(t->p[P_AOCT], 1, 8), mode = (uint32_t)t->p[P_AMODE];
#else
    uint32_t nb = t->nheld ? t->nheld : 3u, n = 0, o, i, j, oct = (uint32_t)clamp(t->p[P_AOCT], 1, 4), mode = (uint32_t)t->p[P_AMODE];
#endif
    int32_t lo = 127, hi = 0, w, bw;
    char b[32];
    if (nb > 16u) nb = 16u;
    for (i = 0; i < nb; i++) base[i] = t->nheld ? t->held[i] : DEF[i];
    if (mode != 5u)                                     /* (ORD: as played; the others from the lowest) */
        for (i = 1; i < nb; i++)
            for (j = i; j > 0 && base[j - 1] > base[j]; j--) { uint8_t x = base[j]; base[j] = base[j - 1]; base[j - 1] = x; }
#if TESS_ARP_X
    {   /* (the 8-track builds: the arp's own list, OCT to 8 in OCT MODE's order, and its MODE's order: arp_tm.c; the random
         * ones as one of their orders) */
        uint8_t full[ARP_LMAX];
        uint32_t len = arp_list(t, song.sel, base, nb, full), cyc = len > 1u && (mode == 3u || mode == 7u || mode == 12u ||
                       mode == 13u) ? 2u * len - 2u : len;
        for (n = 0; n < cyc && n < 16u; n++)
            seq[n] = full[mode == 4u || mode == 8u || mode == 9u ? n : arp_pick(t, song.sel, len, n, mode)];
        if (mode == 4u || mode == 8u || mode == 9u)
            for (i = n; i > 1u; i--) { j = (i * 7u + 3u) % i; uint8_t x = seq[i - 1u]; seq[i - 1u] = seq[j]; seq[j] = x; }
    }
#else
    for (o = 0; o < oct; o++)
        for (i = 0; i < nb && n < 16u; i++) seq[n++] = (uint8_t)clamp(base[i] + 12 * (int32_t)o, 0, 127);
    if (mode == 2u || mode == 7u)                       /* DN; DNUP from the top */
        for (i = 0; i < n / 2u; i++) { uint8_t x = seq[i]; seq[i] = seq[n - 1u - i]; seq[n - 1u - i] = x; }
    if (mode == 3u || mode == 7u)                       /* UPDN, DNUP: back without the ends again */
        for (i = n >= 2u ? n - 2u : 0u; i > 0u && n < 16u; i--) seq[n++] = seq[i];
    else if (mode == 4u)                                /* RND: one of its orders */
        for (i = n; i > 1u; i--) { j = (i * 7u + 3u) % i; uint8_t x = seq[i - 1u]; seq[i - 1u] = seq[j]; seq[j] = x; }
    else if (mode == 8u) {                              /* RND1: one shuffle, played again */
        for (i = n; i > 1u; i--) { j = (i * 5u + 1u) % i; uint8_t x = seq[i - 1u]; seq[i - 1u] = seq[j]; seq[j] = x; }
        for (i = 0, j = n; i < j && n < 16u; i++) seq[n++] = seq[i];
    }
#endif
    for (i = 0; i < n; i++) { lo = seq[i] < lo ? seq[i] : lo; hi = seq[i] > hi ? seq[i] : hi; }
    w = n ? 116 / (int32_t)n : 116;
    bw = w - 1 < 10 ? w - 1 : 10;
    for (i = 0; i < n; i++) {
        int32_t y = 98 - (hi > lo ? (seq[i] - lo) * 30 / (hi - lo) : 15);
        mo_fill(2 + (int32_t)i * w, y, bw, 3, mode ? MO_INK : MO_DIM);
    }
    b[0] = 0;
    for (i = 0; i < nb && i < 4u; i++) {
        note_name(b + str_len(b), base[i]);
        str_cpy(b + str_len(b), " ", 2);
    }
    mo_ascii(b, b, sizeof b);
    b[13] = 0;
    mo_text(b, 2, 56, mode ? MO_INK : MO_DIM);
    str_cpy(b, "X", 2);
    fmt_int(b + 1, (int32_t)oct);
    mo_textr(b, 118, 56, MO_DIM);
}
#if TESS_ARP_X
/* ARP SEQ: the arp's steps, a block a step at its offset's height (+24 at the top, -24 at the bottom), a REST a line
 * at the foot, an accent a tick above; the step being edited in ink, the rest dim; past LEN a dot. STEP and LEN above */
static void mo_pic_arpseq(void)
{
    const tess_arp_t *a = &tessera.ar[song.sel % TESSERA_TRACKS];
    uint32_t sel = tessera.ar_sel[song.sel % TESSERA_TRACKS] % TESS_AS_N, i;
    char b[16];
    for (i = 0; i < TESS_AS_N; i++) {
        int32_t x = 2 + 7 * (int32_t)i, y = 83 - a->note[i] * 15 / 24;
        uint16_t c = i == sel ? MO_INK : MO_DIM;
        if (a->len && i >= a->len) { mo_px(x + 2, 99, c); continue; }
        if (a->note[i] == TESS_AS_REST) { mo_hl(x, 99, 5, c); continue; }
        mo_fill(x, y, 5, 3, c);
        if (a->fl[i] & TESS_AS_ACC) mo_hl(x, y - 3, 5, c);
        if (a->fl[i] & TESS_AS_RAT) mo_hl(x + 1, y + 4, (int32_t)(a->fl[i] & TESS_AS_RAT) + 1, c);   /* (RATCH: its count) */
    }
    str_cpy(b, "STEP ", 6);
    fmt_int(b + 5, (int32_t)sel + 1);
    mo_text(b, 2, 56, MO_INK);
    if (a->len) { str_cpy(b, "LEN ", 5); fmt_int(b + 4, a->len); } else str_cpy(b, "LEN OFF", 8);
    mo_textr(b, 118, 56, a->len ? MO_INK : MO_DIM);
}
#endif
/* FX: what the effect does (its hint), its wave (moved by MIX, CHAOS: dim when OFF or dry), and a foot; the send
 * pages: where the signal goes, in words. DRIVE: one cycle of a half-scale sine through fx_drive's own curve (DRV
 * its gain into the soft clip, FOLD the blend into the triangle folder, the make-up gain after), so DRV rounds the
 * wave flat, or with FOLD up turns its peaks back more times */
static void mo_pic_fx(void)
{
    static const char *const hint[FX_COUNT] = {"DRY SIGNAL", "MOVING NOTCHES", "ALL-PASS L/DRY R", "RANDOM VOWELS",
        "CROSSOVER JITTER", "JUMPING RESONANCE", "SHORT LO-FI ECHO", "SMALL LO-FI SPACE", "DIFFUSED REVERB", "PITCH SHIMMER",
        "RESONANT LOW-PASS", "SOFT CLIP, FOLD",
#if MELODEE_ECHO_SYNC
        "ECHO ON THE BEAT",
#endif
#if TESS_SPRING
        "DUB SPRING TANK",
#endif
#if TESS_PECHO
        "REPEATS CLIMB OR FALL", "ECHOES BACKWARDS",
#endif
#if TESS_RCRUSH
        "METALLIC RING", "FEWER BITS, LOWER RATE",
#endif
    };
    uint32_t base = cur_page()->id[0], master, slot, type;
    const int16_t *values;
    int32_t mix, cha, py = 81, x, g = 0, k = 0;
    const char *foot;
    if (base == G_TRK_SEND || base == P_FXSEND) {
        uint32_t sends = base == P_FXSEND;
        mo_text(song.g[G_FXMODE] ? "SEPARATE SENDS" : "TO SHARED FX", 2, 56, MO_DIM);
        mo_text(sends ? "A LEVEL PER FX" : song.g[G_FXMODE] ? "SEND 1: TRACK" : "SEND: TRACK", 2, 74, MO_INK);
        mo_text(sends ? "RETURNS + DRY" : "RETURN: ALL", 2, 86, MO_INK);
        return;
    }
    master = cur_page()->scope == SC_GLOBAL;
    slot = (base - (master ? G_MFXTYPE : P_FXTYPE)) / FX_PARAMS;
    values = master ? song.g : TSEL->p;
    type = (uint32_t)clamp(values[base], 0, FX_COUNT - 1);
    mix = values[base + 1u];
    cha = values[base + 3u];
#if TESS_HAS_POINTER
    if (type == FX_FILTER) {                            /* FILTER (a mouse's build): its low-pass, CUT (KNOB 3) and RES
                                                         * (KNOB 4), as an engine's filter page draws it, its peak dragged */
        mo_flt_kc = (int8_t)(EN_K1 + 2), mo_flt_kr = (int8_t)(EN_K1 + 3);
        mo_pic_filter(values[base + 2u], values[base + 3u], FLT_LP);
        if (!mix) mo_text("MIX UP TO HEAR", 2, 102, MO_DIM);
        return;
    }
#endif
    mo_text(hint[type], 2, 56, MO_DIM);
    if (type == FX_DRIVE) {                             /* (as fx_drive_design: Q8 gain, Q15 make-up) */
        g = clamp(values[base + 2u], 0, 127);
        g = 256 + g * g / 2;
        k = (int32_t)((16384u << 15) / (uint32_t)softclip(16384 * g >> 8));
    }
    for (x = 0; x < 116; x++) {
        int32_t ph = (int32_t)(sine_i((uint32_t)x * 0x0AC00000u) >> 10), y = 81 * 32;
        if (type == FX_DRIVE) {
            int32_t u = (sine_i((uint32_t)x * 0x0234F72Cu) >> 1) * g >> 8, a = softclip(u);
            int32_t p = (u + 32768) & 0x1FFFF, t = p < 65536 ? p - 32768 : 98304 - p;
            y += ((((a + (((t - a) * clamp(cha, 0, 127)) >> 7)) * k) >> 15) * 11) >> 9;  /* (about +-12 rows) */
        } else if (type == FX_PHASER || type == FX_WIDTH || type == FX_CHORUS) y += ph * mix / 9;
        else if (type == FX_FORMANT) y -= ((ph + 32) * mix) / 15;
        else if (type == FX_TAPE || type == FX_SPIT) y += (ph * ((x * 2 * (cha + 1) / 32) % 32)) / 4;
#if TESS_RCRUSH
        else if (type == FX_RING)                       /* (the wave times a faster carrier, SHAPE to a square) */
            y += ph * mix / 9 * (int32_t)(sine_i((uint32_t)x * 0x30000000u) >> 10) / 32;
        else if (type == FX_CRUSH) {                    /* (the wave in steps, BITS coarser) */
            int32_t v = ph * mix / 9, st = 32 * (1 + cha / 16);
            y += v / st * st;
        }
#endif
        else if (type >= FX_ECHO) y += (ph * mix * (116 - x)) / 1060;
        y = clamp(y / 32, 68, 94);
        if (x) mo_line(1 + x, py, 2 + x, y, type && mix ? MO_INK : MO_DIM);
        py = y;
    }
    foot = fx_state[(master ? NPART : song.sel % NPART) * FX_SLOTS + slot].failed ? "MEMORY FULL" : type == FX_WIDTH ?
           "THIN IN MONO" : type == FX_OFF || !mix ? "MIX UP TO HEAR" : master ? "ALL TRACKS" : "OCT+ ACTIONS";
    mo_text(foot, 2, 102, MO_DIM);
}
/* CHORD (the SCALE family's CHORD page): the chord's name and where it comes from, then two or three octaves of keys
 * from the C under its lowest note, the keys it plays solid (black keys dim when not), the root's with a notch; the cases with no chord: words */
#if TESS_CH_NOTES
/* CHORDS: USER's chords as cards, four a row, a "+" while there is room; the cursor's boxed twice, the one playing
 * solid */
static void mo_pic_cards(void)
{
    uint32_t tr = song.sel % TESSERA_TRACKS, i, n, at, play;
    const gen_chord_t *g = &tessera.chord[tr];
    char b[12];
    if (!ch_page_on(GR_CHCARDS)) {
        mo_textc("CHORD: PROG USER", 60, 76, MO_DIM);
        return;
    }
    n = gen_chord_ulen(g), at = ch_card_at();
    play = song.playing && g->n ? g->idx : 0xFFu;
    for (i = 0; i < n + (n < GEN_CH_USER_N); i++) {
        int32_t x = 2 + (int32_t)(i % 4u) * 29, y = 53 + (int32_t)(i / 4u) * 28;
        if (i == play) mo_fill(x, y, 28, 26, MO_INK);
        else mo_box(x, y, 28, 26, i == at ? MO_INK : MO_DIM);
        if (i == at) mo_box(x + 1, y + 1, 26, 24, i == play ? MO_BG : MO_INK);
        if (i == n) {
            mo_textc("+", x + 14, y + 10, i == at ? MO_INK : MO_DIM);
            continue;
        }
        tessera_chord_at(tr, i, b);                     /* (its name as it plays: ROT is 0 after any edit here, else */
        mo_chord_card(b, x + 2, 24, y + 5, i == play ? MO_BG : MO_INK);   /* the same order the picture shows) */
    }
}
/* STEPS: a bar a step from the middle (up: higher), the cursor's boxed, the strike playing marked under it */
static void mo_pic_steps(void)
{
    uint32_t tr = song.sel % TESSERA_TRACKS, i, n, at;
    int32_t w, x0;
    if (!ch_page_on(GR_CHSTEPS)) {
        mo_textc("CHORD: MOVE BY STEPS", 60, 76, MO_DIM);
        return;
    }
    n = ch_steps_len(), at = ch_step_at();
    w = 116 / (int32_t)(n < 8u ? 8u : n);
    x0 = 2 + (116 - w * (int32_t)n) / 2;
    mo_hl(2, 79, 116, MO_DIM);
    for (i = 0; i < n; i++) {
        int32_t x = x0 + (int32_t)i * w, v = tessera.ch_stp[tr][i], h = (v < 0 ? -v : v) * 2;
        uint16_t c = i == at ? MO_INK : MO_DIM;
        if (h) mo_fill(x + 1, v > 0 ? 79 - h : 80, w - 2, h, c);
        else mo_fill(x + 1, 78, w - 2, 3, c);
        if (i == at) mo_box(x, 53, w, 53, MO_INK);
        if (song.playing && i == tessera.ch_at[tr]) mo_fill(x, 107, w - 1, 2, MO_INK);
#if TESS_CH_SQ
        if (tessera.ch_sq[tr][i]) mo_fill(x + w / 2 - 1, 102, 2, 2, c);   /* (a type or inversion of its own) */
#endif
    }
    if (tessera.chord[tr].hit == GEN_CH_HOLD) mo_textc("HOLD: NO STRIKES", 60, 56, MO_INK);
}
#endif
static void mo_pic_chord_keys(const track_t *t)
{
    static const uint8_t WHITE[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};   /* (a semitone's white key, or the one left of it) */
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    uint8_t nn[CHORD_MAX];
    uint32_t n, i, j, k = trk_index(t), lo, cnt, pass;
    int32_t r, ww, x0;
    uint16_t mask;
    char b[16];
    const char *cap = "LAST";
    if (!t->p[P_CHRD]) {
        mo_textc("CHORD KEYS OFF", 60, 70, MO_INK);
        mo_textc("K1 DIA3: IN KEY", 60, 84, MO_DIM);
        return;
    }
    if (chord_kit(t)) {
        mo_textc("NO CHORDS ON KITS", 60, 76, MO_INK);
        return;
    }
    if (micro_active(t) || !chord_last[k].n) {
        n = chord_make(t, micro_active(t) ? 60u : (uint32_t)(60 + t->p[P_ROOT]), nn, &r, &mask);
        cap = "ON ROOT";
    } else {
        r = chord_last[k].root;
        mask = chord_last[k].mask;
        n = chord_last[k].n;
    }
    if (micro_active(t)) {                              /* (a microtonal scale: its degrees by name) */
        if (chord_last[k].n)
            for (n = chord_last[k].n, i = 0; i < n; i++) nn[i] = chord_last[k].note[i];
        mo_text("SCALE DEGREES", 2, 56, MO_DIM);
        for (i = 0; i < n && i < 4u; i++) {
            note_name(b, nn[i]);
            mo_ascii(b, b, 5);
            mo_textc(b, 16 + (int32_t)i * 29, 80, i ? MO_INK : MO_DIM);
        }
        return;
    }
    if (chord_last[k].n)
        for (i = 0; i < n; i++) nn[i] = chord_last[k].note[i];
    if (trk_vmode(t) != V_POLY)
        cap = "ROOT ONLY";                              /* MONO / LEGATO / UNISON */
    chord_name(b, (uint32_t)r, mask);
    mo_ascii(b, b, 11);
    TEXT_CASE(1);
    mo_text(b, 2, 56, MO_INK);
    TEXT_CASE(0);
    mo_textr(cap, 118, 56, MO_DIM);
    lo = nn[0] - nn[0] % 12u;
    cnt = nn[n - 1u] - lo < 24u ? 24u : 36u;
    ww = 116 / (int32_t)(cnt / 12u * 7u);
    x0 = 2 + (116 - ww * (int32_t)(cnt / 12u * 7u)) / 2;
    for (pass = 0; pass < 2u; pass++)                   /* the white keys, then the black over them */
        for (i = 0; i < cnt; i++) {
            uint32_t note = lo + i, pc = note % 12u, on = 0;
            int32_t x = x0 + (int32_t)(i / 12u * 7u + WHITE[pc]) * ww, bw = ww / 2 | 1;
            if (BLACK[pc] != pass) continue;
            for (j = 0; j < n; j++) on |= nn[j] == note;
            if (pass) {
                x += ww - 1 - bw / 2;
                mo_fill(x - 1, 68, bw + 2, 20, MO_BG);
                mo_fill(x, 68, bw, 19, on ? MO_INK : MO_DIM);
                if (on && pc == (uint32_t)r % 12u) mo_fill(x + bw / 2, 83, 1, 2, MO_BG);
            } else {
                if (on) mo_fill(x, 68, ww - 1, 33, MO_INK);
                else mo_box(x, 68, ww - 1, 33, MO_INK);
                if (on && pc == (uint32_t)r % 12u) mo_fill(x + (ww - 1) / 2 - 1, 95, 2, 2, MO_BG);
            }
        }
}
#if PHYS_ON
/* PHYS's EDIT pages (BODY, EXCT). MODAL and MEMB: their partials, a bar each at its ratio to the note (1 .. 32, an
 * octave 21 cells), as tall as POS strikes it and as long as BRIT and DAMP let it ring (against the first: the
 * square root of q / f); STRNG and SYMP: the string between its bridges, plucked at POS (a bow over it when bowed),
 * the bridge curved for STRNG's buzz and SYMP's BUZZ, doubled when stiff; SYMP's three strings under it, as long as
 * CHRD tunes them (against C3: ROOT), shaking with SYMP. At the foot, MODAL's and STRNG's STRC as where it is
 * (HARMONIC, FREE BAR, TUNED BAR, PLAIN ..: the sweet spots), MEMB's head, SYMP's chord; the knob turning's value */
static void mo_pic_phys(const track_t *t)
{
    const int16_t *p = t->p;
    uint32_t md = (uint32_t)p[P_E0] % PM_COUNT, i;
    int32_t v[3], hot = pv_hot();
    char foot[16];
    phys_body(p, md, 0, v);
    foot[0] = 0;
    if (md == PM_MODAL || md == PM_MEMB) {
        px_modal_t M = {{{0}}};                         /* (a scratch state: the blocks clamp it) */
        px_modal_blk_t B;
        uint32_t h[PX_NMODE], top = 1;
        int32_t r2;
        if (md == PM_MODAL)
            px_modal_block(&B, &M, pitch_inc(36u * 16u), v[0], v[1], v[2], 0, p[P_E4] * 129, 0);
        else
            px_memb_block(&B, &M, pitch_inc(36u * 16u), v[0], v[1], v[2], 0, p[P_E4] * 516, 0);
        for (i = 0; i < B.n; i++) {
            uint32_t a = (uint32_t)(B.m[i].a < 0 ? -B.m[i].a : B.m[i].a) >> 16, w = 256;   /* (w: Q8; no 64-bit
                                                                                          * signed divide on the device) */
            uint64_t q0 = ((uint64_t)(uint32_t)(B.m[0].rpg - B.m[0].g) * (uint32_t)B.m[0].g) >> 16;
            uint64_t qi = ((uint64_t)(uint32_t)(B.m[i].rpg - B.m[i].g) * (uint32_t)B.m[i].g) >> 16;
            while (qi >> 31) qi >>= 1, q0 >>= 1;
            if (q0 < qi) w = (uint32_t)((q0 << 8) / (uint32_t)qi);
            h[i] = a * px_isqrt64((uint64_t)w << 8) >> 8;   /* (sqrt, Q8) */
            if (h[i] > top) top = h[i];
        }
        for (i = 0; i < 6u; i++)                        /* the octaves */
            mo_vl(6 + (int32_t)i * 21, 99, 2, MO_DIM);
        mo_hl(2, 99, 116, MO_DIM);
        for (i = 0; i < B.n; i++) {
            uint32_t r = (uint32_t)(((uint64_t)B.m[i].g << 16) / (uint32_t)B.m[0].g), k = 0;
            int32_t x, hh = (int32_t)px_isqrt64(h[i] * 1600u / top);   /* (40 high, square-rooted: the quiet
                                                                         * partials seen too) */
            while (r >= 2u << 16) r >>= 1, k++;
            x = 6 + (int32_t)k * 21 + (int32_t)((r - 65536u) * 21u >> 16);   /* (log2, linear in each octave) */
            if (k < 5u && hh > 0) mo_fill(x, 98 - hh, i ? 1 : 2, hh, MO_INK);
        }
        r2 = B.n > 1u ? (int32_t)(((uint64_t)B.m[1].g * 100u) / (uint32_t)B.m[0].g) : 200;   /* the second partial, x100 */
        if (md == PM_MEMB) str_cpy(foot, p[P_E1] < 43 ? "TOM" : p[P_E1] < 86 ? "HAND DRUM" : "TABLA", sizeof foot);
        else str_cpy(foot, r2 < 197 ? "GONG" : r2 < 203 ? "HARMONIC" : r2 < 260 ? "STRETCHED" : r2 < 300 ? "FREE BAR" :
                           r2 < 370 ? "METAL BAR" : "TUNED BAR", sizeof foot);
    } else {
        int32_t x0 = 8, x1 = 112, y = 70, s = md == PM_SYMP ? PHYS_BUZZ(p[P_E6]) : v[0], bow = md == PM_STRING && p[P_E6];
        int32_t xp = x0 + (md == PM_STRING && p[P_E4] ? p[P_E4] * (x1 - x0) / 254 : (x1 - x0) / 8), x, py = y;
        mo_fill(x1, y - 3, 2, 8, MO_INK);               /* the bridges: the left one a slope when curved */
        if (s < 15729) mo_line(x0 - 6, y + 5, x0, y, MO_INK), mo_line(x0 - 6, y + 6, x0, y + 1, MO_INK);
        else mo_fill(x0 - 2, y - 3, 2, 8, MO_INK);
        mo_dash(x0, y, x1 - x0, MO_DIM);
        for (x = x0; x <= x1; x++) {                    /* plucked: a triangle from POS; bowed: a half sine */
            int32_t d = bow ? mo_sin((x - x0) * 128 / (x1 - x0)) * 9 / 127
                            : (x < xp ? (x - x0) * 9 / (xp - x0) : (x1 - x) * 9 / (x1 - xp));
            if (x > x0) mo_line(x - 1, py, x, y - d, MO_INK);
            if (s > 17039) mo_px(x, y - d + 1, MO_INK);   /* (stiff: a thicker string) */
            py = y - d;
        }
        if (bow) {                                      /* the bow across it, at POS's place (or a fifth in) */
            int32_t xb = x0 + (p[P_E4] ? p[P_E4] * (x1 - x0) / 254 : (x1 - x0) / 5);
            mo_fill(xb - 12, y - 14, 24, 2, MO_INK);
            for (x = xb - 11; x < xb + 12; x += 3) mo_px(x, y - 12, MO_DIM);
        }
        if (md == PM_SYMP) {
            uint32_t c = (uint32_t)p[P_E1] >> 4;
            for (i = 0; i < PX_NSYMP; i++) {
                int32_t cents = c < 7u ? PHYS_CHORDS[c][i] : (t->p[P_ROOT] + (i == 1u ? 7 : i == 2u ? 12 : 0)) * 100;
                int32_t len = (int32_t)((uint32_t)(x1 - x0) * px_exp2(-cents * 4369 / 80) >> 16), ys = 84 + (int32_t)i * 6;
                int32_t amp = p[P_E4] * 3 / 127;
                if (len > x1 - x0) len = x1 - x0;
                mo_vl(x1 - len, ys - 1, 3, MO_DIM);
                for (x = x1 - len; x < x1; x++) mo_px(x, ys - mo_sin((x - x1 + len) * 256 / (len > 0 ? len : 1)) * amp / 127, MO_DIM);
            }
            str_cpy(foot, "CHORD ", sizeof foot);
            str_cpy(foot + 6, c < 7u ? N_PHYS_CHORD[c] : "ROOT", sizeof foot - 6);
        } else {
            str_cpy(foot, bow ? "BOWED" : s < 15729 ? "BUZZ BRIDGE" : s > 17039 ? "STIFF STRING" : "PLAIN STRING", sizeof foot);
        }
    }
    mo_text(foot, 2, 102, MO_DIM);
}
#endif
/* FM6's EDIT and operator pages: the algorithm as graph_fm6 charts it (FM6_CELL), on the cell grid: an operator a box
 * 11 x 9, columns 18 apart, rows 12; the carriers solid over the output bus, the modulators outlined, an operator at
 * output level 0 dim; the routes and the feedback loop (dim at feedback 0); the operators the knob turning moves (or
 * the operator page's own) with a bar each side; "ALG 05" top left, in ink while ALG or PTCH turns */
static void mo_pic_fm6(const track_t *t)
{
    uint32_t alg = fm6_alg_of(t), k, j, car = fm6_car_ops(alg), top = 0, hi = 0, fbop = fm6_fb_op(alg), hotset = 0;
    uint32_t fbsrc = fm6_fb_source(alg, fm6_fn[(t - trk) % NTRK][FN_ENGINE]);
    uint32_t hot = ui.hot_t ? (uint32_t)cur_page()->id[ui.hot_col & 3u] : 0u;
    const uint8_t *pt = fm6_patch[(t - trk) % NTRK];
    int32_t x[6], y[6], bus = 105, cl = 120, cr = 0, fb = clamp(pt[FP_FB] + t->p[P_E1], 0, 7), lx, ly;
    uint8_t m[6], fan[6] = {0, 0, 0, 0, 0, 0};
    uint16_t fc;
    char b[7] = {'A', 'L', 'G', ' ', (char)('0' + (alg + 1u) / 10u), (char)('0' + (alg + 1u) % 10u), 0};
    if (cur_page()->scope == SC_FMOP)
        hotset = 1u << (fm6_opsel % 6u), hot = 0;
    else if (cur_page()->scope == SC_FM6)
        hot = 0;
    else if (hot == P_E3 || hot == P_E4 || hot == P_E5)
        hotset = 63u & ~car;
    else if (hot == P_E6 || hot == P_E7)
        hotset = car;
    fm6_routes(alg, m);
    for (k = 0; k < 6u; k++) {
        uint32_t col = FM6_CELL[alg][k] & 7u, row = FM6_CELL[alg][k] >> 4;
        hi = col > hi ? col : hi;
        top = row > top ? row : top;
        for (j = 0; j < 6u; j++)
            fan[j] += (uint8_t)(m[k] >> j & 1u);
    }
    for (k = 0; k < 6u; k++) {
        x[k] = 60 + (int32_t)(FM6_CELL[alg][k] & 7u) * 18 - (int32_t)hi * 9;
        y[k] = bus - 12 - 12 * (int32_t)(FM6_CELL[alg][k] >> 4);
        if (car >> k & 1u) { cl = x[k] < cl ? x[k] : cl; cr = x[k] > cr ? x[k] : cr; }
    }
    for (k = 0; k < 6u; k++) {                          /* into k: down from its source, across on the jog row, down */
        for (j = 0; j < 6u; j++)
            if (m[k] >> j & 1u) {
                mo_vl(x[j], y[j] + 9, y[k] - 2 - y[j] - 9, MO_INK);
                mo_hl(x[j] < x[k] ? x[j] : x[k], y[k] - 2, (x[j] < x[k] ? x[k] - x[j] : x[j] - x[k]) + 1, MO_INK);
                mo_vl(x[k], y[k] - 2, 2, MO_INK);
                if (fan[j] > 1u) mo_fill(x[j] - 1, y[k] - 3, 3, 2, MO_INK);   /* one modulating several */
                if (m[k] & (m[k] - 1u)) mo_fill(x[k] - 1, y[k] - 3, 3, 2, MO_INK);   /* several modulating one */
            }
        if (car >> k & 1u) mo_vl(x[k], y[k] + 9, bus - y[k] - 9, MO_INK);
    }
    mo_hl(cl, bus, cr + 10 - cl, MO_INK);               /* the output bus, out on the right */
    mo_line(cr + 7, bus - 2, cr + 9, bus, MO_INK);
    mo_line(cr + 7, bus + 2, cr + 9, bus, MO_INK);
    fc = fb ? MO_INK : MO_DIM;                          /* the feedback: out of the right side, up, in on top */
    lx = (x[fbsrc] > x[fbop] ? x[fbsrc] : x[fbop]) + 8;
    ly = y[fbop] - 3;
    mo_hl(x[fbsrc] + 6, y[fbsrc] + 4, lx - x[fbsrc] - 6, fc);
    mo_vl(lx, ly, y[fbsrc] + 5 - ly, fc);
    mo_hl(x[fbop] + 2, ly, lx - x[fbop] - 2, fc);
    mo_vl(x[fbop] + 2, ly, 3, fc);
    for (k = 0; k < 6u; k++) {
        uint32_t on = pt[(5u - k) * FP_OP + FP_OL] != 0, solid = (car >> k & 1u) && on;
        char n[2] = {(char)('1' + k), 0};
        mo_fill(x[k] - 5, y[k], 11, 9, MO_BG);
        if (solid) mo_fill(x[k] - 5, y[k], 11, 9, MO_INK);
        else mo_box(x[k] - 5, y[k], 11, 9, on ? MO_INK : MO_DIM);
        mo_text(n, x[k] - 2, y[k] + 1, solid ? MO_BG : on ? MO_INK : MO_DIM);
        if (hotset >> k & 1u) { mo_vl(x[k] - 7, y[k] + 1, 7, MO_INK); mo_vl(x[k] + 7, y[k] + 1, 7, MO_INK); }
    }
    mo_text(b, 2, 56, hot == P_E0 || hot == P_E7 ? MO_INK : MO_DIM);
#if TESS_HAS_POINTER
    if (!cv_under) {                                    /* (zones: each operator's box: a click picks it, a double-click
                                                         * opens its pages) */
        static const char *const ON[6] = {"OP 1", "OP 2", "OP 3", "OP 4", "OP 5", "OP 6"};
        uz_begin(UZ_G_PIC);
        for (k = 0; k < 6u; k++)
            uz_add(UZ_G_PIC, UZ_OP, x[k] - 6, y[k] - 1, 13, 11, -1, -1, (int32_t)k, ON[k], "");
    }
#endif
}
static uint8_t mo_pic_own;                             /* the page drew a picture of its own (LARGE VALUE AUTO), not
                                                         * the output */
static void mo_picture(void)
{
    const page_t *pg = cur_page();
    mo_pic_own = 1;
    track_t *t = TSEL;
    uint32_t tr = song.sel;
    if (pg->graph == GR_STEPS && pg->fam == FAM_GEN && tr < TESSERA_TRACKS && tessera.mode[tr] != TESS_ENG_OFF) {
        uint8_t now[16], home[16];
        uint32_t at;
        if (tessera_sd_loop(tr, now, home, &at)) {      /* STEP as seed: its loop */
            mo_pic_seed(tr);
            return;
        }
        switch (tessera.mode[tr]) {
        case TESS_ENG_TURING: mo_pic_turing(tessera_turing(tr)); return;
        case TESS_ENG_EUCLID: mo_pic_euclid(tessera_euclid(tr)); return;
        case TESS_ENG_MARKOV: mo_pic_markov(tessera_markov(tr)); return;
        case TESS_ENG_MORPH: mo_pic_morph(tessera_morph(tr)); return;
        case TESS_ENG_GRIDS: mo_pic_grids(tessera_grids(tr), t); return;
        case TESS_ENG_BOUNCE: mo_pic_bounce(tessera_bounce(tr)); return;
        case TESS_ENG_AWAKE: mo_pic_awake(tessera_awake(tr)); return;
        case TESS_ENG_POLY: mo_pic_poly(tessera_poly(tr)); return;
        case TESS_ENG_QUAD: mo_pic_quad(tr); return;
        case TESS_ENG_CONSTEL: mo_pic_constel(tr); return;
        case TESS_ENG_SERIES: mo_pic_series(tessera_series(tr)); return;
#if TESS_CELLS
        case TESS_ENG_CELLS: mo_pic_cells(tessera_cells(tr)); return;
#endif
#if TESS_GROW
        case TESS_ENG_GROW: mo_pic_grow(tessera_grow(tr)); return;
#endif
        case TESS_ENG_CHORD: mo_pic_chord(tr); return;
        case TESS_ENG_ANSWER: mo_pic_answer(tr); return;
        default: mo_pic_pattern(t); return;
        }
    }
    if ((pg->graph == GR_ROLL || pg->graph == GR_DRUMHIT) && grid_on()) {
        mo_pic_grid(t);
        return;
    }
    if (pg->graph == GR_ROLL) {
        mo_pic_notes(t);
        return;
    }
    if (pg->graph == GR_STEPS) {
        mo_pic_pattern(t);
        return;
    }
    if (pg->graph == GR_LFO) {
        mo_pic_lfo(t);
        return;
    }
    if (pg->graph == GR_MATRIX) {
        mo_pic_matrix();
        return;
    }
    switch (pg->graph) {                                /* the generators' other pages */
    case GR_FORM: mo_pic_form(t); return;
    case GR_EVOLVE: mo_pic_evolve(t); return;
    case GR_TWEAK: mo_pic_tweak(t); return;
    case GR_TWEAK2: mo_pic_tweak2(t); return;
#if TESS_CH_NOTES
    case GR_CHCARDS: mo_pic_cards(); return;
    case GR_CHSTEPS: mo_pic_steps(); return;
#endif
    case GR_ORGANIC: mo_pic_organic(t); return;
#if TESS_INPUT
    case GR_INPUT: mo_pic_input(); return;
#endif
#if TESS_STAGES
    case GR_STAGES: mo_pic_stages(); return;
#endif
#if TESS_BREATH
    case GR_BREATH: mo_pic_breath(); return;
#endif
    case GR_NOTELEN: mo_pic_notelen(t); return;
    case GR_TIMING: mo_pic_timing(t); return;
    case GR_ENERGY: mo_pic_energy(); return;
    case GR_MIDICH: mo_pic_midich(); return;
    case GR_CHAIN: mo_pic_chain(); return;
    case GR_ENTRIES: mo_pic_entries(); return;
#if TESSERA_TRACKS > 4
    case GR_MOVES: mo_pic_moves(); return;
#endif
    case GR_PIECE: mo_pic_piece(); return;
    case GR_LAND: mo_pic_land(); return;
    case GR_PERF: mo_pic_perf(); return;
    default: break;
    }
    if (pg->graph == GR_CHORD) {
        mo_pic_chord_keys(t);
        return;
    }
    if (pg->graph == GR_ADSR) {
        mo_pic_env(t);
        return;
    }
#if !TESSERA_MIDI_ONLY                                  /* (Tessera MIDI: no sound pages, midi_page_gone, so no
                                                         * FM6 envelope or chart, filter curve, FX or SYSTEM) */
    if (pg->graph == GR_FMEG || pg->graph == GR_FMPEG) {
        mo_pic_dxenv();
        return;
    }
    if ((pg->scope == SC_ENGINE || pg->scope == SC_FM6 || pg->scope == SC_FMOP) && t->eng_req % NENGINES == ENGI_FM6 &&
        pg->graph == GR_NONE) {                         /* (FM6's EDIT pages and its own: the chart, as graph_body) */
        mo_pic_fm6(t);
        return;
    }
#if PHYS_ON
    if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_PHYS && pg->graph == GR_NONE) {
        mo_pic_phys(t);
        return;
    }
#endif
#endif
    if (pv_kind() == PV_CURVE || pv_kind() == PV_RINGS) {   /* the sound pages' pictures (ui_pages.c pv_pic) */
        int32_t cut, res;
        uint32_t type, pic = pv_pic(&cut, &res, &type);
#if TESS_HAS_POINTER
        if (pic == 3u) {
            uint32_t c;
            for (c = 0; c < 4u; c++) {                  /* (the knobs of CUT and RES, as pv_pic found them) */
                int16_t *vp;
                const param_desc_t *d = page_desc(pg, c, &vp);
                if (!d || !vp) continue;
                if (d->fmt == F_CUTOFF || str_eq(d->label, "CUTOFF")) mo_flt_kc = (int8_t)(EN_K1 + c);
                else if (str_eq(d->label, "RES") || str_eq(d->label, "RESO")) mo_flt_kr = (int8_t)(EN_K1 + c);
            }
        }
#endif
#if !TESSERA_MIDI_ONLY
        if (pic == 3u) { mo_pic_filter(cut, res, type); return; }
#endif
#if TESS_ARP_X
        if (pic == 5u && ar_page(pg) && pg->id[0] == TXID_AR_STEP) { mo_pic_arpseq(); return; }
#endif
        if (pic == 5u) { mo_pic_arp(t); return; }
#if !TESSERA_MIDI_ONLY
        if (pic == 9u) { mo_pic_fx(); return; }
#endif
    }
#if !TESSERA_MIDI_ONLY
    if (pg->scope == SC_GLOBAL && pg->graph == GR_NONE && pg->id[1] == G_INFO) {   /* SYSTEM: the voices, the CPU */
        mo_pic_system();
        return;
    }
#endif
#if TESSERA_MIDI_ONLY
    if (pg->scope == SC_GLOBAL && pg->graph == GR_NONE && pg->id[0] == G_BPM) {
        mo_pic_tempo();                                 /* (TEMPO: a bar, its swing, groove and QNT grid) */
        return;
    }
    if (pg->scope == SC_TMTX && pg->graph == GR_NONE && pg->id[3] == TXID_TPL) {
        mo_pic_device();                                /* (GLO's PROGRAM: the DEVICE's whole name) */
        return;
    }
    if (pg->scope == SC_TMTX && pg->graph == GR_NONE && pg->id[0] == TXID_CH_RR) {
        mo_pic_channels();                              /* (FX > CHANNELS: a chord's notes to their channels) */
        return;
    }
    if (pg->scope == SC_TMTX && pg->graph == GR_NONE && pg->id[0] == TXID_RT_PORT) {
        mo_pic_route(t);                                /* (ROUTE: the SPLIT) */
        return;
    }
    if (pg->scope == SC_TRACK && pg->graph == GR_NONE && pg->id[0] == P_MECHO) {
        mo_pic_echo(t);                                 /* (ECHO: the repeats) */
        return;
    }
    if (pg->scope == SC_TRACK && pg->graph == GR_NONE && pg->id[0] == P_MVMIN) {
        mo_pic_vel(t);                                  /* (VELOCITY: the curve) */
        return;
    }
    if (pg->scope == SC_TRACK && pg->graph == GR_NONE && (pg->id[0] == P_ECC || pg->id[0] == P_LCC)) {
        mo_pic_ccspan(t, pg->id[0] == P_LCC);           /* (ENV CC, LFO CC: the CC's range) */
        return;
    }
    if (pg->scope == SC_TRACK && pg->graph == GR_NONE && (pg->id[0] == P_MSTRUM || pg->id[0] == P_MNUDGE || pg->id[0] == P_MDBL)) {
        if (pg->id[0] == P_MSTRUM) mo_pic_feel(t);      /* (FEEL, NUDGE, PITCH) */
        else if (pg->id[0] == P_MNUDGE) mo_pic_nudge(t);
        else mo_pic_pitch(t);
        return;
    }
    if (pg->scope == SC_TMTX && pg->graph == GR_NONE && str_eq(pg->title, "SCENES")) {
        mo_pic_scenes();
        return;
    }
    if (pg->scope == SC_GLOBAL && pg->graph == GR_NONE && str_eq(pg->title, "LOOPBACK")) {
        mo_pic_loop();
        return;
    }
    if (pg->scope == SC_GLOBAL && pg->graph == GR_NONE && str_eq(pg->title, "MONITOR")) {
        mo_pic_mon();
        return;
    }
    if (pg->scope == SC_GLOBAL && pg->graph == GR_NONE && str_eq(pg->title, "TUNER")) {
        mo_pic_tuner();
        return;
    }
    if (pg->scope == SC_GLOBAL && pg->graph == GR_NONE && str_eq(pg->title, "DEVICES")) {
        mo_pic_devs();
        return;
    }
#endif
    if (pg->scope == SC_GLOBAL && pg->graph == GR_NONE && pg->id[0] == G_MIDI) {   /* MIDI IN: the channels */
        mo_pic_midiin();
        return;
    }
    mo_pic_own = 0;
    mo_stage_wave(MO_PY0 + 4, 48, MO_INK);              /* the rest: the output */
}

/* ---- lists over the page: a list knob's picker, OCT+'s whole list, the OCT+ sheets ---- */
/* a frame of w x h cells at (x, y) on the screen, a title row (if any), the rows 10 cells each: the one picked
 * inverted across the frame (a clear cell inside it), the value now a dot at the right, a value right-aligned; more
 * above or below the rows shown: a notch on the frame. Drawn in slices of 120 px (a canvas's height) */
typedef struct { char name[20], val[12]; uint8_t dim, warn, trk; } mo_row_t;   /* trk: 1..4 a track's ink (MOSAIC), 0 */
static void mo_ascii(char *d, const char *s, uint32_t n)   /* the 5 x 7 font's: an ellipsis (0x85) three dots, other
                                                         * characters past it left out */
{
    uint32_t k = 0;
    for (; *s && k + 1u < n; s++)
        if ((uint8_t)*s == 0x85u)
            for (uint32_t j = 0; j < 3u && k + 1u < n; j++) d[k++] = '.';
        else if ((uint8_t)*s < 0x80u)
            d[k++] = *s;
    d[k] = 0;
}
static void mo_list(int32_t x, int32_t y, int32_t w, const char *title, const char *sub, const mo_row_t *row,
                    int32_t rows, int32_t sel, int32_t now, int more_up, int more_down)
{
    int32_t y0 = title ? 12 : 2, h = y0 + rows * 10 + 1, top, i;
#if TESS_HAS_POINTER
    {                                                   /* (the rows as zones: the caller said whose, uz_list_set) */
        const char *nm[10], *vv[10];
        int32_t n = rows < 10 ? rows : 10;
        for (i = 0; i < n; i++) nm[i] = row[i].name, vv[i] = row[i].val;
        uz_list_rows(x + 2, y + y0, w - 4, 9, 10, n, nm, vv);
    }
#endif
    for (top = 0; top < h * 2; top += 120) {
        int32_t sh = h * 2 - top < 120 ? h * 2 - top : 120;
        cv_begin((uint32_t)w * 2u, (uint32_t)sh, MO_BG);
        cv_oy = -top;
        mo_box(0, 0, w, h, MO_INK);
        if (title) {
            char t[24];
            mo_cut(t, title, (uint32_t)(w - 6) / 6u);
            mo_text(t, 3, 2, MO_INK);
            if (sub && sub[0] && mo_tw(t) + mo_tw(sub) + 10 < w)
                mo_textr(sub, w - 3, 2, MO_DIM);
            mo_hl(1, 10, w - 2, MO_INK);
        }
        for (i = 0; i < rows; i++) {
            int32_t r = y0 + i * 10, on = i == sel;
            uint32_t k = row[i].trk - 1u;
            uint16_t ink = on ? MO_BG : row[i].trk ? (row[i].dim ? mo_tdim(k) : MO_TRK(k)) : row[i].dim ? MO_DIM : MO_INK;
            char t[24], a[24];
            mo_ascii(a, row[i].name, sizeof a);
            mo_cut(t, a, (uint32_t)(w - 8 - (row[i].val[0] ? mo_tw(row[i].val) + 4 : 0)) / 6u);
            if (row[i].warn && str_len(t) + 2u < sizeof t)
                str_cpy(t + str_len(t), " !", 3);   /* (a row that erases: red in the detailed look) */
            if (on)
                mo_fill(2, r, w - 4, 9, MO_HOT);
            mo_text(t, 4, r + 1, ink);
            if (row[i].val[0])
                mo_textr(row[i].val, w - 4, r + 1, on ? MO_BG : MO_DIM);
            else if (i == now)
                mo_disc(w - 7, r + 4, 2, ink);
        }
        if (more_up)
            mo_hl(w / 2 - 3, 0, 7, MO_BG), mo_px(w / 2, 0, MO_INK);
        if (more_down)
            mo_hl(w / 2 - 3, h - 1, 7, MO_BG), mo_px(w / 2, h - 1, MO_INK);
        cv_oy = 0;
        cv_blit((uint32_t)x * 2u, (uint32_t)(y * 2 + top));
    }
}
/* the picker (pick_draw): the names around the value (pick_name, called directly: the stack audit resolves no
 * pointer), under its knob's label, over its column and the next. MODS': each with its track, "T1 SWARM 1" (ten
 * characters: wider, from the screen's edge), in its track's ink on MOSAIC */
static void mo_pick(int32_t col, int32_t count, int32_t cur, int32_t first, int32_t rows)
{
    mo_row_t r[8];
    int32_t i, tr, cords = cur_page()->graph == GR_CORDS, w = cords ? 70 : 58;
    char title[16];
    if (rows > 8) rows = 8;
    title[0] = 0;
    if (cords && col == 2) {                            /* (KNOB 3's: the group under the cursor, "T3 FEEL"; a row
                                                         * less, the bottom line kept) */
        cu_pick_title(title, cur);
        if (title[0] && rows > 7) rows = 7, first = clamp(cur - 3, 0, count - 7);
    }
    for (i = 0; i < rows; i++) {
        if (cords)
            cu_pick_label(r[i].name, (uint32_t)col, first + i, &tr);
        else
            str_cpy(r[i].name, pick_name(first + i, &tr), sizeof r[i].name);
        r[i].val[0] = 0, r[i].warn = 0;
        r[i].trk = (uint8_t)(ux_multi && tr >= 0 ? tr + 1 : 0);
        r[i].dim = first + i - cur > 1 || cur - first - i > 1;
    }
    UZ(uz_list_set(EN_K1 + col, -1, cur, first, 0));   /* (the knob's own: its value is the row) */
    mo_list(col < 2 ? 1 + 30 * col : 119 - w, 20, w, title[0] ? title : 0, 0, r, rows, cur - first, -1, first > 0,
            first + rows < count);
}
/* OCT+'s whole list (vlist_draw): the list's name, the names around the one picked, the value now a dot; at the
 * bottom of the screen, its width */
static void mo_vlist(const char *title, const char *const *names, int32_t count, int32_t sel, int32_t now,
                     int32_t first, int32_t rows)
{
    mo_row_t r[8];
    int32_t i;
    char pos[12];
    if (rows > 8) rows = 8;
    for (i = 0; i < rows; i++) {
        str_cpy(r[i].name, names[i], sizeof r[i].name);
        r[i].val[0] = 0, r[i].dim = 0, r[i].warn = 0, r[i].trk = 0;
    }
    fmt_int(pos, sel + 1);                              /* where it is in the whole list: 3/12 */
    str_cpy(pos + str_len(pos), "/", 2);
    fmt_int(pos + str_len(pos), count);
    UZ(uz_list_set(EN_K1, -1, sel, first, 1));         /* (KNOB 1 the row, OCT+ takes it) */
    mo_list(0, 120 - (12 + rows * 10 + 1), 120, title, pos, r, rows, sel - first, now - first, first > 0,
            first + rows < count);
}

/* an OCT+ sheet (sheet_draw): its title and subtitle, a row an action, its value at the right */
static void mo_sheet(void)
{
    mo_row_t r[10];
    int32_t i, n = pop.n, first = 0, rows;
    rows = n < 10 ? n : 10;
    first = clamp((int32_t)pop.sel - (rows - 1) / 2, 0, n - rows);
    for (i = 0; i < rows; i++) {
        const sheet_row_t *sr = &pop.rows[first + i];
        str_cpy(r[i].name, sr->label, sizeof r[i].name);
        r[i].val[0] = 0;
        if (sr->value) {
            char v[20];
            sr->value(v);
            mo_ascii(r[i].val, v, sizeof r[i].val);
        }
        r[i].dim = 0, r[i].trk = 0;
        r[i].warn = sr->cf != 0;
    }
    UZ(uz_list_set(EN_K1, EN_K2, pop.sel, first, 1));  /* (KNOB 1 the row, KNOB 2 its value, OCT+ does it) */
    mo_list(0, 120 - (12 + rows * 10 + 1), 120, pop.title, pop.sub, r, rows, (int32_t)pop.sel - first, -1, first > 0,
            first + rows < n);
}

#if TESSERA_MIDI_ONLY
/* DICE's roll (Theo 2026-12-03): two dice tumble over the page for ~0.8 s, then the page again. Drawn, not stored:
 * a 12-cell square with a face's pips (2 x 2 cells on a 3 x 3 grid), or on the turns between a diamond. The faces are
 * for show, not the notes drawn. A 44 x 22 cell canvas every frame (the page may draw under it; the same place each
 * time, so the SPI diff sends only what changed) */
#define DICE_MS 70u
#define DICE_TUMBLE 8u
static const uint16_t DICE_PIPS[6] = {0x010, 0x101, 0x111, 0x145, 0x155, 0x16D};   /* (bit r * 3 + c) */
static void mo_die(int32_t x, int32_t y, uint32_t face, int turn)
{
    uint32_t k;
    if (turn) {                                         /* (mid-turn: a diamond, its corner pip) */
        mo_line(x + 6, y, x + 12, y + 6, MO_INK), mo_line(x + 12, y + 6, x + 6, y + 12, MO_INK);
        mo_line(x + 6, y + 12, x, y + 6, MO_INK), mo_line(x, y + 6, x + 6, y, MO_INK);
        mo_fill(x + 5, y + 5, 3, 3, MO_INK);
        return;
    }
    mo_box(x, y, 12, 12, MO_INK);
    for (k = 0; k < 9u; k++)
        if ((DICE_PIPS[face % 6u] >> k) & 1u)
            mo_fill(x + 2 + 3 * (int32_t)(k % 3u), y + 2 + 3 * (int32_t)(k / 3u), 2, 2, MO_INK);
}
static void mo_dice(void)
{
    static const uint8_t HOP[DICE_TUMBLE] = {0, 4, 6, 4, 0, 3, 1, 0};
    uint32_t f = (fm1_ms - dice.t0) / DICE_MS, r;
    int32_t x0 = 38, y0 = 49, i;
    if (f > DICE_TUMBLE + 3u) {                         /* (done: the sheet over it again) */
        dice.frame = 0xFF;
        ui.force = 1;
        return;
    }
    dice.frame = (uint8_t)f;
    r = gen_stream(dice.n * 31u + (f < DICE_TUMBLE ? f : DICE_TUMBLE));
    cv_begin(88, 44, MO_BG);
    mo_box(0, 0, 44, 22, MO_INK);
    for (i = 0; i < 2; i++) {
        uint32_t g = f < DICE_TUMBLE ? f : DICE_TUMBLE - 1u;
        int32_t x = 4 + i * 21 + (int32_t)(DICE_TUMBLE - 1u - g) * (i ? 1 : -1) / 3,
                hop = f < DICE_TUMBLE ? HOP[(g + (uint32_t)i * 3u) % DICE_TUMBLE] : 0;   /* (landed: side by side) */
        mo_die(x, 5 - hop / 2, r >> (i * 8), f < DICE_TUMBLE && ((f + (uint32_t)i) & 1u));
    }
    cv_blit((uint32_t)x0 * 2u, (uint32_t)y0 * 2u);
}
#endif

/* what the page shows: drawn again only when it changes */
static uint32_t mo_hold_sig(void)
{
    const char *hn;
    int32_t p = mo_piece_line();
    return (uint32_t)(mo_sheet_hold(&hn) / 25 + 1) ^ (uint32_t)(p < 0 ? 0 : p * 120 / 1000 + 1) << 8;   /* (a PIECE: a pixel on) */
}
static uint32_t mo_signature(void)
{
    const track_t *t = TSEL;
    uint32_t h = 2166136261u, i;
    const uint8_t *p = (const uint8_t *)mo_col;
    for (i = 0; i < sizeof mo_col; i++)
        h = (h ^ p[i]) * 16777619u;
    h = (h ^ (uint32_t)(uintptr_t)cur_page()) * 16777619u;
    h = (h ^ song.sel ^ (uint32_t)song.playing << 4 ^ (uint32_t)song.rec << 8 ^ (uint32_t)TSEL->eng_req << 16) * 16777619u;
    h = (h ^ graph_signature()) * 16777619u;
    h = (h ^ t->seq_idx ^ (uint32_t)ui.cursor << 16) * 16777619u;
    if (song.sel < TESSERA_TRACKS) {
        h = (h ^ tessera.mode[song.sel] ^ (uint32_t)tessera.euclid[song.sel].step_idx << 8 ^
             (uint32_t)tessera.grids[song.sel].step_idx << 16 ^ (uint32_t)tessera.turing[song.sel].reg << 24) * 16777619u;
        h = (h ^ tessera.morph[song.sel].step_idx ^ (uint32_t)tessera.markov[song.sel].cur_state << 8) * 16777619u;
        h = (h ^ tessera.markov[song.sel].last_hit ^ (uint32_t)tessera.markov[song.sel].tension << 8) * 16777619u;
        h = (h ^ tessera.roll[song.sel]) * 16777619u;   /* (ROLL's seed waiting: mo_wait_s) */
    }
    if (cur_page()->graph == GR_ROLL)                   /* NOTES: the steps */
        h = (h ^ steps_hash(t) ^ (uint32_t)t->p[P_SLEN] << 8 ^ (uint32_t)t->p[P_SDIV] << 16) * 16777619u;
    if (cur_page()->graph == GR_LFO)                    /* the LFO's dot: 116 places a cycle */
        h = (h ^ (t->lfo_ph / (0xFFFFFFFFu / 116u))) * 16777619u;
    h = (h ^ (uint32_t)(batt_head() + 1)) * 16777619u;   /* (the header's battery) */
    h = (h ^ mo_hold_sig()) * 16777619u;                 /* (OCT+ held: the sheet's line filling) */
    if (ui.msg_t)
        h = (h ^ str_hash(1u, ui.msg)) * 16777619u;
    if (cur_page()->graph == GR_LAND)                   /* LANDSCAPE: the scene, a step on */
        h = (h ^ land_sig()) * 16777619u;
#if TESSERA_MIDI_ONLY
    if (cur_page()->graph == GR_NONE && str_eq(cur_page()->title, "LOOPBACK"))   /* (5 a second: the figures, and the
                                                         * page drawn keeps LOOPBACK measuring, mo_pic_loop) */
        h = (h ^ fm1_ms / 200u ^ lb.n[0] << 8 ^ lb.n[1] << 20) * 16777619u;
    if (tm_tuner_page()) {                              /* (TUNER: crow's input 1 kept a tuner while it shows; the
                                                         * pitch to a half cent, AUTO's step, 4 a second) */
        crow_tuner_keep();
        h = (h ^ fm1_ms / 250u ^ (uint32_t)(tn.p / 5) << 8 ^ (uint32_t)tn.st << 26 ^ (uint32_t)tn.step << 28 ^
             (uint32_t)uh_crow << 31) * 16777619u;
    }
    if (cur_page()->graph == GR_NONE && str_eq(cur_page()->title, "MONITOR"))   /* (each new event, and twice a second:
                                                         * the page drawn keeps MONITOR watching, mo_pic_mon) */
        h = (h ^ fm1_ms / 500u ^ (uint32_t)mon.w << 12) * 16777619u;
    if ((cur_page()->graph == GR_NONE && str_eq(cur_page()->title, "DEVICES")) || cur_page()->graph == GR_MIDICH)
        for (uint32_t k = 0; k < 4u; k++) {             /* (DEVICES, MIDI OUT: a device came, went or moved; the PORTs) */
            uint32_t id, st = tm_dev(k, &id);
            h = (h ^ id ^ st << 30 ^ (uint8_t)tm_dev_nm[k][0] << 8 ^ (uint32_t)tessera.rt[k].port << 16 ^
                 (uint32_t)tessera.rt[(k + 4u) % TESSERA_TRACKS].port << 20) * 16777619u;
        }
#endif
    if (cur_page()->scope == SC_GLOBAL && cur_page()->id[1] == G_INFO)   /* SYSTEM: the voices, the CPU */
        h = (h ^ voices_busy() ^ voice_budget() << 6 ^ song.cpu_q8 << 12 ^ song.cpu_peak_q8 << 22 ^
             (ovl.tot_sheds * 31u + ovl.tot_late) << 3) * 16777619u;   /* (.. the overloads since power-on) */
    if (cur_page()->graph == GR_PERF || cur_page()->graph == GR_LAND)   /* PERF, LANDSCAPE: the MACROs (a learned CC
                                                                           * moves them too) */
        h = (h ^ ((uint32_t)tessera.macro[0] | (uint32_t)tessera.macro[1] << 7 | (uint32_t)tessera.macro[2] << 14 |
                  (uint32_t)tessera.macro[3] << 21)) * 16777619u;
    return h;
}

#if TESSERA_MIDI_ONLY || MELODEE_EXT
/* the large readout's label in full words where the knob's is cut short (ACC: ACCENT, PROG: PROGRAM, SRC1: SOURCE 1,
 * VEL AT: VELOCITY AT), word by word, a number after a word set apart; longer than 12 characters (the bar at x 76): the
 * label as the knob has it. Not on the FM-1 Synth (no flash left; Theo 2026-12-04). A word that means two things on
 * different pages stays short. */
static const char *const MO_LONG[][2] = {
    {"ACC", "ACCENT"}, {"PROG", "PROGRAM"}, {"LEN", "LENGTH"}, {"DIV", "DIVISION"}, {"EUCL", "EUCLID"},
    {"ROT", "ROTATE"}, {"RATCH", "RATCHET"}, {"COND", "CONDITION"}, {"CH", "CHANNEL"}, {"LO", "LOW"}, {"HI", "HIGH"},
    {"VEL", "VELOCITY"}, {"OCT", "OCTAVE"}, {"TRANS", "TRANSPOSE"}, {"TRANSP", "TRANSPOSE"}, {"TRN", "TRANSPOSE"},
    {"TRNS", "TRANSPOSE"}, {"QNT", "QUANTIZE"}, {"SWG", "SWING"}, {"PROB", "PROBABILITY"}, {"DENS", "DENSITY"},
    {"INTV", "INTERVAL"}, {"INT", "INTERVAL"}, {"SRC", "SOURCE"}, {"DST", "DEST"}, {"AMT", "AMOUNT"},
    {"DEG", "DEGREE"}, {"INV", "INVERSION"}, {"CHRD", "CHORD"}, {"VOIC", "VOICING"}, {"VCE", "VOICE"},
    {"GLD", "GLIDE"}, {"GLMOD", "GLIDE MODE"}, {"PRIO", "PRIORITY"}, {"ALLOC", "ALLOCATION"}, {"DTN", "DETUNE"},
    {"DTUN", "DETUNE"}, {"DTUNE", "DETUNE"}, {"SPRD", "SPREAD"}, {"ORD", "ORDER"}, {"POL", "POLARITY"},
    {"PHS", "PHASE"}, {"TRIG", "TRIGGER"}, {"PIT", "PITCH"}, {"FLT", "FILTER"}, {"FILT", "FILTER"}, {"SHP", "SHAPE"},
    {"SCL", "SCALE"}, {"CUT", "CUTOFF"}, {"RES", "RESONANCE"}, {"DRV", "DRIVE"}, {"ATK", "ATTACK"}, {"DEC", "DECAY"},
    {"DECY", "DECAY"}, {"SUS", "SUSTAIN"}, {"REL", "RELEASE"}, {"LVL", "LEVEL"}, {"CLK", "CLOCK"}, {"GRV", "GROOVE"},
    {"ROUT", "ROUTE"}, {"ENG", "ENGINE"}, {"ENGIN", "ENGINE"}, {"ALG", "ALGORITHM"}, {"FB", "FEEDBACK"},
    {"FDBK", "FEEDBACK"}, {"DPTH", "DEPTH"}, {"CRS", "COARSE"}, {"KSYNC", "KEY SYNC"}, {"PMD", "PITCH MOD"},
    {"AMD", "AMP MOD"}, {"PMS", "PITCH SENS"}, {"AMS", "AMP SENS"}, {"BRK", "BREAKPOINT"}, {"LDEP", "LEFT DEPTH"},
    {"RDEP", "RIGHT DEPTH"}, {"LCRV", "LEFT CURVE"}, {"RCRV", "RIGHT CURVE"}, {"RSCL", "RATE SCALE"},
    {"DXVEL", "DX VELOCITY"}, {"A.DST", "AFTER DEST"}, {"B.DST", "BREATH DEST"}, {"W.DST", "WHEEL DEST"},
    {"F.DST", "FOOT DEST"}, {"BRTH", "BREATH"}, {"COLR", "COLOR"}, {"DRFT", "DRIFT"}, {"CRSH", "CRUSH"},
    {"TRK", "TRACKING"}, {"CONTR", "CONTRAST"}, {"FLRSH", "FLOURISH"}, {"DEVLP", "DEVELOP"}, {"SNR", "SNARE"},
    {"HATCL", "HAT CLOSED"}, {"HATOP", "HAT OPEN"}, {"VOWL", "VOWEL"}, {"BRIT", "BRIGHTNESS"},
    {"STRC", "STRUCTURE"}, {"TIMBR", "TIMBRE"}, {"PW", "PULSE WIDTH"}, {"CLRSQ", "CLEAR SEQ"}, {"SEC", "SECTION"},
    {"PAT", "PATTERN"}, {"SNP", "SNAPSHOT"}, {"FENV", "FILTER ENV"}, {"FREQ", "FREQUENCY"}, {"CHAR", "CHARACTER"},
    {"REF", "REFERENCE"}, {"REP", "REPEAT"}, {"BR", "BRANCH"}, {"FAV", "FAVOURITE"}, {"RAND", "RANDOM"},
    {"NOIS", "NOISE"}};
static const char *mo_long(const char *s)
{
    static char b[16];
    const char *s0 = s;
    uint32_t o = 0, i, k, n;
    while (*s) {
        for (n = 0; s[n] && s[n] != ' ' && (s[n] < '0' || s[n] > '9'); n++) ;
        if (!n) {                                       /* (a space or a digit: as it is) */
            if (o >= 12u) return s0;
            b[o++] = *s++;
            continue;
        }
        for (i = 0; i < NELEM(MO_LONG); i++) {
            for (k = 0; k < n && MO_LONG[i][0][k] == s[k]; k++) ;
            if (k == n && !MO_LONG[i][0][n]) break;
        }
        {
            const char *w = i < NELEM(MO_LONG) ? MO_LONG[i][1] : s;
            uint32_t m = i < NELEM(MO_LONG) ? str_len(w) : n;
            if (o + m + (i < NELEM(MO_LONG) && s[n] >= '0' && s[n] <= '9') > 12u) return s0;
            for (k = 0; k < m; k++) b[o++] = w[k];
            if (i < NELEM(MO_LONG) && s[n] >= '0' && s[n] <= '9') b[o++] = ' ';   /* (SRC1: SOURCE 1) */
        }
        s += n;
    }
    b[o] = 0;
    return b;
}
#else
#define mo_long(s) (s)
#endif

/* a knob turning: its name and value large over the picture's last rows, as HOME shows them (mo_stage_panel), until it
 * rests (ui.hot_t); the page's tabs stay under it (one rule: the tabs always show, Theo 2026-11-26); where the value sits in its range, a bar at the right.
 * Not on NOTES: it would cover the steps being placed (the column keeps the value, inverted). MENU > LARGE VALUE: AUTO
 * only over the output (a page with a picture of its own keeps it in view), ON always, OFF never */
static int mo_turn(void)
{
    uint32_t i;
    int32_t x;
    char b[24];
    if (cur_page()->graph != GR_LAND &&                 /* (LANDSCAPE: no columns, so a MACRO turned always shows) */
        (LARGE_MODE == LARGE_OFF || (LARGE_MODE == LARGE_AUTO && mo_pic_own)))
        return 0;
    for (i = 0; i < 4u && !(mo_col[i].used && mo_col[i].hot); i++) ;
    if (i >= 4u || mo_col[i].val[0] == '[')
        return 0;
    mo_fill(0, 76, 120, 32, MO_BG);
    mo_hl(0, 76, 120, MO_INK);
    mo_text(mo_long(mo_col[i].label), 2, 80, MO_DIM);
    str_cpy(b, mo_col[i].val, sizeof b);
    str_cpy(b + str_len(b), mo_col[i].unit, sizeof b - str_len(b));
    b[9] = 0;                                           /* (nine large characters across) */
    x = mo_text_s(b, 2, 91, 2, MO_HOT);
    mo_wait_s(b, i);                                    /* ROLL: the seed waiting, dotted beside it */
    mo_text_dot(b, x + 12, 91, 2, MO_HOT);
    if (mo_col[i].ratio >= 0) {
        int32_t w = 40 * mo_col[i].ratio / 1000;
        mo_box(76, 80, 42, 7, MO_DIM);
        if (w)
            mo_fill(77, 81, w, 5, MO_HOT);
        if (mo_col[i].live)                             /* (the mods' mark, over the bar) */
            mo_vl(77 + 40 * (mo_col[i].live - 1) / 1000, 77, 2, MO_INK);
    }
    return 1;
}

static void mono_page(void)
{
    uint32_t s, sig;
    memset(mo_col, 0, sizeof mo_col);
    mo_on = 1;
    draw_columns();                                     /* (its draw_column calls land in mo_capture) */
    mo_on = 0;
    if (mo_flash_t)
        mo_flash_t--;
    land_open = cur_page()->graph == GR_LAND ? land_open : 0u;   /* (LANDSCAPE: its notes only while it shows) */
    sig = mo_signature() ^ (mo_flash_t ? 0x5A5A5A5Au : 0u) ^ (ovl_lit() ? 0x0F1E2D3Cu : 0u);
    if (!ui.force && sig == mo_sig)
        return;
    mo_sig = sig;
    UZ(uz_begin(UZ_G_COLS));                            /* (LANDSCAPE: no columns) */
    for (s = 0; s < 2u; s++) {                          /* the top half, then the bottom */
        cv_begin(240, 120, MO_BG);
        cv_oy = -(int32_t)s * 120;
        mo_head();
        mo_cols_trk = cur_page()->graph == GR_MIDICH;
        if (cur_page()->graph != GR_LAND)               /* (LANDSCAPE: the scene in their place) */
            mo_cols();
        mo_cols_trk = 0;
        MO_HOOK_PIC(1);
        mo_picture();
        MO_HOOK_PIC(0);
        if (cur_page()->graph != GR_ROLL)
            mo_turn();
        mo_foot();
        cv_oy = 0;
        cv_blit(0, s * 120u);
    }
}

/* ---- the chrome of the screens still drawn whole by their own code (lists, MIXER, MODS, the browser, ...) ---- */
/* the header (draw_head; 18 px = 9 cells): the page's chip inverted (ERASING, a message or a layer's name in its
 * place), the octave shift, then at the right the battery (bat: ui_draw.c batt_head), REC, PLAY or STOP and the tempo;
 * its line on row 8 */
static void mo_dhead(const char *chip, const char *msg, int32_t bat)
{
    char b[24], t[24];
    int32_t x = 119, hold = msg ? -1 : mo_sheet_hold(&chip);   /* (OCT+ held: the sheet it opens, in the chip) */
    cv_begin(240, H_HEAD, MO_BG);
    fmt_int(b, song.g[G_BPM]);
    x = 119 - mo_tw(b);
    mo_text(b, x, 1, ui.bpm_t ? MO_HOT : MO_DIM);
#if TESS_HAS_POINTER
    uz_begin(UZ_G_HEAD);                                /* (zones: the tempo; turn, wheel, double-click) */
    uz_add(UZ_G_HEAD, UZ_TEMPO, x - 1, 0, mo_tw(b) + 2, 9, -1, -1, 0, "TEMPO", b);
#endif
    if (!msg || (int32_t)str_len(msg) * 6 <= x - 7 - (song.rec ? 7 : 0) - 6) {   /* (a message too long: in its place) */
        x -= 7;
        if (chain.running || song.playing) {            /* PLAY: a triangle, hollow off the beat (mo_beat); STOP: a square */
            uint32_t bt = mo_beat();
            for (int32_t r = 0; r < 3 && bt < 2u; r++) mo_vl(x + r, 1 + r, 7 - 2 * r, MO_INK);
            if (bt == 1u) mo_vl(x + 1, 3, 3, MO_BG);
        } else {
            mo_fill(x, 2, 5, 5, MO_DIM);
        }
    }
    if (song.rec) {
        x -= 7;
        if (((song.rec & ~song.rec_wait) >> song.sel) & 1u) mo_disc(x + 2, 4, 2, MO_INK);
        else mo_circ(x + 2, 4, 2, MO_INK);
    }
    if (msg && (int32_t)str_len(msg) * 6 > x - MO_BATT_W - 2 - 6)
        bat = -1;                                       /* (a message too long beside it: for as long as it shows) */
    if (bat >= 0) {
        x -= MO_BATT_W + 2;
        mo_battery(x, bat);
    }
    int32_t cx = 0;                                     /* (the chip's left) */
    if (!msg && !ui.home && !ui.menu && !new_on() && !sec_map_on()) {   /* a page: its place (4/9) */
        mo_place(t);
#if TESS_HAS_POINTER
        if (t[0]) {                                     /* (a front end: at the left, before the chip, as mo_head) */
            mo_text(t, 1, 1, MO_DIM);
            MO_HOOK_PLACE(t);
            cx = mo_tw(t) + 5;
            x -= cx;
        }
#else
        if (t[0] && (int32_t)str_len(chip) * 6 <= x - mo_tw(t) - 6 - 6) {   /* (the chip first) */
            x -= mo_tw(t) + 6;
            mo_text(t, x, 1, MO_DIM);
            MO_HOOK_PLACE(t);
        }
#endif
    }
    mo_ascii(t, msg ? msg : chip, sizeof t);
    if (str_len(t) > (uint32_t)(x - 6) / 6u)
        MO_HOOK_CUT(t, "chip");
    mo_cut(b, t, (uint32_t)(x - 6) / 6u);
    mo_fill(cx, 0, mo_tw(b) + 3, 8, MO_INK);
    mo_text(b, cx + 1, 1, MO_BG);
    if (!msg && song.octave) {                          /* the octave shift, signed */
        t[0] = song.octave > 0 ? '+' : '-';
        fmt_int(t + 1, song.octave < 0 ? -song.octave : song.octave);
        mo_text(t, cx + mo_tw(b) + 6, 1, MO_INK);
    }
    mo_head_line(8, hold);
    cv_blit(0, Y_HEAD);
}
/* a list page's rows (list_rows; 22 px = 11 cells apart): the label at the left, the value at the right (dim), the
 * row picked inverted across the screen, a row with more behind it a '>' (its value up to 12 letters, a name: KUGO
 * HARP, HARMONIC MIN); a scroll bar when not all fit */
static void mo_list_rows(uint32_t n, uint32_t row, uint32_t first, uint32_t vis)
{
    uint32_t r;
    int32_t top, hh = (int32_t)vis * 11;
    char lb[16], v[16], a[20], t[20];
    uint16_t vc;
    UZ(uz_list_set(EN_K1, EN_K2, (int32_t)row, (int32_t)first, 1));   /* (KNOB 1 the row, KNOB 2 its value) */
    UZ(uz_begin(UZ_G_LIST));
    for (top = 0; top < hh; top += 55) {                /* five rows a canvas (110 px) */
        int32_t sh = hh - top < 55 ? hh - top : 55;
        cv_begin(240, (uint32_t)sh * 2u, MO_BG);
        cv_oy = -top * 2;
        for (r = first; r < n && r < first + vis; r++) {
            int32_t y = (int32_t)(r - first) * 11, on = r == row, more, vw;
            if (y + 11 <= top || y >= top + sh)
                continue;
            more = list_text(r, lb, v, &vc);
            if (y >= top)                               /* (each row once: in the canvas it starts in) */
                UZ(uz_add(UZ_G_LIST, UZ_ROW, 0, LIST_Y0 / 2 + y, 118, 10, EN_K1, EN_K2, (int32_t)r, lb, v));
            if (on)
                mo_fill(0, y, 118, 10, MO_HOT);
            mo_ascii(a, v, sizeof a);
            mo_cut(t, a, more ? 12u : 9u);              /* (a page behind it: Scale, Sound, short labels) */
            vw = mo_tw(t);
            mo_textr(t, more ? 109 : 115, y + 2, on ? MO_BG : vc == T_DIM ? MO_DIM : MO_INK);
            if (more)
                mo_text(">", 111, y + 2, on ? MO_BG : MO_DIM);
            mo_ascii(a, lb, sizeof a);
            mo_cut(t, a, (uint32_t)(110 - vw - 8) / 6u);
            mo_text(t, 2, y + 2, on ? MO_BG : MO_DIM);
        }
        if (n > vis) {                                  /* the scroll bar: a cell wide at the right */
            int32_t th = hh * (int32_t)vis / (int32_t)n;
            int32_t ty = (int32_t)((uint32_t)(hh - th) * first / (n - vis));
            mo_vl(119, 0, hh, MO_DIM);
            mo_fill(118, ty, 2, th, MO_INK);
        }
        cv_oy = 0;
        cv_blit(0, (uint32_t)(LIST_Y0 + top * 2));
    }
}
/* the octave under SCL's rows (list_scale_pic; h px from y): the scale's keys solid (black keys dim when not in it),
 * the root's with a notch, as CHORD's keys */
static void mo_scale_pic(int32_t y, int32_t h)
{
    static const uint8_t WHITE[7] = {0, 2, 4, 5, 7, 9, 11}, BLACK[5][2] = {{1, 0}, {3, 1}, {6, 3}, {8, 4}, {10, 5}};
    uint32_t mask = scale_mask(TSEL), root = (uint32_t)TSEL->p[P_ROOT] % 12u, i;
    int32_t kh = h / 2 - 4, bh = kh * 3 / 5;
    cv_begin(240, (uint32_t)h, MO_BG);
    for (i = 0; i < 7u; i++) {
        uint32_t n = WHITE[i], on = (mask >> ((n + 12u - root) % 12u)) & 1u;
        int32_t x = 4 + 16 * (int32_t)i;
        if (on) mo_fill(x, 2, 15, kh, MO_INK);
        else mo_box(x, 2, 15, kh, MO_INK);
        if (n == root) mo_fill(x + 6, kh - 4, 3, 2, MO_BG);
    }
    for (i = 0; i < 5u; i++) {
        uint32_t n = BLACK[i][0], on = (mask >> ((n + 12u - root) % 12u)) & 1u;
        int32_t x = 4 + 16 * BLACK[i][1] + 11;
        mo_fill(x - 1, 2, 11, bh + 1, MO_BG);
        mo_fill(x, 2, 9, bh, on ? MO_INK : MO_DIM);
        if (n == root) mo_fill(x + 3, bh - 3, 3, 2, MO_BG);
    }
    cv_blit(0, (uint32_t)y);
}
#if TESSERA_MIDI_ONLY
/* VOICE's list (Theo 2026-12-08: a picture each), under its rows: four notes held IN (left, time across, the highest
 * at the top), what goes OUT (right): POLY a voice a note on four lanes (the fourth note, after the first ended: ROT the
 * next free voice, REUSE the one last nearest its pitch); MONO, LEG and UNI one line, the note PRIO picks (MONO a tick
 * where a note starts again, UNI thick); MUTE nothing. The row picked: its part lit and a line of words */
static void mo_voice_pic(int32_t y, int32_t h, uint32_t row)
{
    static const uint8_t NY[4] = {26, 2, 14, 20}, T0[4] = {0, 6, 12, 22}, T1[4] = {14, 34, 40, 46};
    uint32_t vm = (uint32_t)TSEL->p[P_VOICE] % 4u, pr = (uint32_t)TSEL->p[P_PRIO] % 3u, re = TSEL->p[P_ALLOC] != 0,
             mute = TSEL->p[P_MUTE] != 0, i, t;
    int32_t last = -1;
    uint16_t out = row < 2u ? MO_HOT : MO_INK;
    static const char *const W[4][4] = {{"A VOICE A NOTE", "ONE NOTE, STRUCK", "ONE NOTE, TIED ON", "ALL ON ONE NOTE"},
                                        {"LAST HELD WINS", "LOWEST WINS", "HIGHEST WINS", "PRIO: MONO ONLY"},
                                        {"NEXT FREE VOICE", "NEAREST VOICE", "ALLOC: POLY ONLY", ""},
                                        {"PLAYING", "MUTED: NONE SENT", "", ""}};
    cv_begin(240, (uint32_t)h, MO_BG);
    for (i = 0; i < 4u; i++) mo_fill(4 + T0[i], NY[i], T1[i] - T0[i], 3, MO_INK);
    mo_text("IN", 4, 32, MO_DIM);
    mo_text("OUT", 66, 32, MO_DIM);
    mo_line(55, 14, 61, 14, MO_DIM);
    if (mute) for (i = 0; i < 4u; i++) mo_hl(66, 3 + 8 * (int32_t)i, 48, MO_DIM);
    else if (!vm)                                       /* POLY: lanes 1..4 */
        for (i = 0; i < 4u; i++) {
            uint32_t lane = i < 3u ? i : re ? 0u : 3u;
            mo_hl(66, 3 + 8 * (int32_t)lane, 48, MO_DIM);
            mo_fill(66 + T0[i], 2 + 8 * (int32_t)lane, T1[i] - T0[i], 3, i == 3u && row == 2u ? MO_HOT : out);
        }
    else
        for (t = 0; t < 47u; t++) {                     /* MONO, LEG, UNI: the note PRIO picks of those held */
            int32_t pick = -1;
            for (i = 0; i < 4u; i++)
                if (t >= T0[i] && t < T1[i] &&
                    (pick < 0 || (pr == 0u ? T0[i] > T0[pick] : pr == 1u ? NY[i] > NY[pick] : NY[i] < NY[pick])))
                    pick = (int32_t)i;
            if (pick < 0) { last = -1; continue; }
            mo_fill(66 + (int32_t)t, NY[pick] - (vm == 3u), 1, vm == 3u ? 5 : 3, out);
            if (pick != last && (vm == 1u || last < 0)) mo_vl(66 + (int32_t)t, NY[pick] - 3, 2, out);
            last = pick;
        }
    mo_text(W[row % 4u][row == 1u && !vm ? 3u : row == 2u && vm ? 2u : row == 0u ? vm : row == 1u ? pr : row == 2u ? re : mute],
            4, 42, MO_INK);
    cv_blit(0, (uint32_t)y);
}
#endif
/* the sound's strip at the bottom (pv_sound; 20 px): the page tabs where the page has them, else the track, its
 * engine and its sound's name */
static void mo_sound_strip(int32_t y, const char *en, const char *nm);
static void mo_sound(const char *en, const char *nm)
{
    if (!foot_tabs_on()) {
        mo_sound_strip(PV_SOUND_Y, en, nm);
        return;
    }
    cv_begin(240, 240 - PV_SOUND_Y, MO_BG);
    cv_oy = -PV_SOUND_Y;
    mo_foot();
    cv_oy = 0;
    cv_blit(0, PV_SOUND_Y);
}
/* the sound strip at y: "T5" inverted, the engine, the sound's name dim; at the foot (y PV_SOUND_Y) its line over it */
static void mo_sound_strip(int32_t y, const char *en, const char *nm)
{
    char a[24], b[24];
    int32_t x;
    cv_begin(240, 20, MO_BG);
    if (y == PV_SOUND_Y)
        mo_hl(0, 0, 120, MO_INK);
    b[0] = 'T', b[1] = (char)('1' + song.sel % 10u), b[2] = 0;
    mo_inv(b, 1, 2);
    mo_ascii(a, en, sizeof a);
    mo_cut(b, a, 8);
    x = mo_text(b, 16, 2, MO_INK) + 6;
    mo_ascii(a, nm, sizeof a);
    mo_cut(b, a, (uint32_t)(119 - x) / 6u);
    mo_text(b, x, 2, MO_DIM);
    cv_blit(0, (uint32_t)y);
}
/* a confirm dialog (draw_confirm): a frame, a warning sign, the question, the name it is about, NO (OCT-) outlined and
 * YES (OCT+) filled */
/* s in up to two lines of n characters at most, broken between words (a word too long cut), centred on cx from row y
 * (one line: half a line lower) */
static void mo_lines(const char *s, int32_t cx, int32_t y, uint32_t n, uint16_t c)
{
    char u[48], l[2][24];
    uint32_t k, m = 0, i = 0;
    mo_ascii(u, s, sizeof u);
    for (k = 0; k < 2u && u[i]; k++) {
        uint32_t e = i, br = 0;
        while (u[e] && e - i < n) {
            if (u[e] == ' ') br = e;
            e++;
        }
        if (u[e] && u[e] != ' ' && br > i && k == 0u) e = br;   /* (between words; the last line cut) */
        mo_cut(l[k], u + i, e - i);
        m++;
        for (i = e; u[i] == ' '; i++) ;
    }
    for (k = 0; k < m; k++)
        mo_textc(l[k], cx, y + (m == 1u ? 4 : 0) + (int32_t)k * 8, c);
}
static void mo_confirm(const char *a, const char *b)
{
    int32_t w = DLG_W / 2, h = DLG_H / 2;
    cv_begin(DLG_W, DLG_H, MO_BG);
    mo_box(0, 0, w, h, MO_INK);
    mo_fill(w / 2 - 5, 2, 11, 11, MO_INK);
    mo_text("!", w / 2 - 2, 4, MO_BG);
    mo_lines(a, w / 2, 15, (uint32_t)(w - 6) / 6u, MO_INK);
    if (b[0])
        mo_lines(b, w / 2, 32, (uint32_t)(w - 6) / 6u, MO_DIM);
    mo_box(8, 49, 40, 11, MO_INK);
    mo_textc("NO", 28, 51, MO_INK);
    mo_fill(56, 49, 40, 11, MO_INK);
    mo_textc("YES", 76, 51, MO_BG);
    UZ(uz_begin(UZ_G_KEYS));                            /* NO: OCT-, YES: OCT+ */
    UZ(uz_add(UZ_G_KEYS, UZ_KEY, DLG_X / 2 + 8, DLG_Y / 2 + 49, 40, 11, -1, -1, B_OCTDN, "NO", a));
    UZ(uz_add(UZ_G_KEYS, UZ_KEY, DLG_X / 2 + 56, DLG_Y / 2 + 49, 40, 11, -1, -1, B_OCTUP, "YES", a));
    cv_blit(DLG_X, DLG_Y);
}

/* ---- Stage (HOME) ---- */
/* The header: PLAY or STOP and the tempo, the selected track's engine. A column a track, 30 cells: its role (the
 * selected track's inverted; an armed track's REC), the sound in two words of four letters, the engine, the pattern
 * playing (inverted) and the next one waiting (dashed), the bar playing as 4 x 4 steps (a hit filled, the playhead
 * hollow or notched), the level (dB or MUTE) over a bar; the selected column outlined. Under them the panel: the
 * output's waveform, the notes the selected track played and their chord over it (a DRUM track: its lanes, lit as
 * they hit). A knob turning: its four dials over the columns' tops, the panel the value. The top half is drawn again
 * when it changes, the bottom (the steps, the panel) every other frame */
static uint32_t mo_stage_sig;
static void mo_word(char *d, const char *s, uint32_t which)   /* s's first or second word, four letters */
{
    char w[24];
    uint32_t i = 0, k = 0;
    while (s[i] == ' ') i++;
    if (which) {
        while (s[i] && s[i] != ' ') i++;
        while (s[i] == ' ') i++;
    }
    for (; s[i] && s[i] != ' ' && k + 1u < sizeof w; i++) w[k++] = s[i];
    w[k] = 0;
    mo_abbr(d, w);
}
#if TESS_TNAMES
/* a named track's two lines on HOME (in place of "CH" / "3"): its two words, 4 letters each; one word: its first 4, then
 * the next 4. 0 unnamed */
static int mo_tname_lines(uint32_t k, char *a, char *b)
{
    char nm[TESS_TNAME_LEN + 1u];
    uint32_t n = tess_tname(k, nm), sp = 0, i;
    if (!n) return 0;
    while (sp < n && nm[sp] != ' ') sp++;
    for (i = 0; i < 4u && i < sp; i++) a[i] = nm[i];
    a[i] = 0;
    sp = sp < n ? sp + 1u : 4u < n ? 4u : n;           /* (the second word; one word: its letters past 4) */
    for (i = 0; i < 4u && sp + i < n && nm[sp + i] != ' '; i++) b[i] = nm[sp + i];
    b[i] = 0;
    return 1;
}
#endif
static void mo_stage_col(uint32_t k, int top)
{
    const track_t *t = &trk[k];
    uint32_t sel = k == song.sel, mute = t->p[P_MUTE] != 0u, arm = (song.rec >> k) & 1u, len = (uint32_t)t->p[P_SLEN];
    uint32_t page = song.playing && t->seq_idx < len ? t->seq_idx / 16u : 0u, ph = song.playing ? t->seq_idx : 0xFFFFu;
    uint32_t next = t->pattern_next < NPAT ? t->pattern_next + 1u : 0u, lvl = (uint32_t)t->p[P_LEVEL] & 127u, i, src, kk;
    int32_t x0 = (int32_t)(k - UI_BASE) * 30, cx = x0 + 15;   /* (8 tracks: the selected track's bank) */
    uint16_t ink = mute ? mo_tdim(k) : MO_TRK(k), dim = mo_tdim(k);
    char nm[16], a[8], b[8], chip[3] = {'P', (char)('1' + t->pattern % NPAT), 0};
    if (sel && !stage.out)
        mo_box(x0, 10, 30, 78, MO_TRK(k));
    else if (sel && !top)                               /* (the knobs out: under them only) */
        mo_box(x0, 60, 30, 28, MO_TRK(k)), mo_hl(x0, 60, 30, MO_BG);
    if (top && !stage.out) {
        uint32_t cat;
        trk_short_name(k, nm);
        stage_entry(k, &src, &kk);
        cat = entry_cat(src, kk) % CAT_N;
        if (arm) str_cpy(a, "REC", sizeof a);
#if TESSERA_MIDI_ONLY
        else if (k < TESSERA_TRACKS) mo_abbr(a, TX_N_MODE[tessera.mode[k] % TESS_ENG_COUNT]);   /* (no sound category:
                                                         * what plays the track: STEP, TURING ..) */
#endif
        else if (cat == CAT_DRUM) str_cpy(a, "DRUM", sizeof a);
        else if (cat == CAT_KEYS) str_cpy(a, "CHRD", sizeof a);
        else if (cat && cat != CAT_OTHER) mo_abbr(a, CAT_NAME[cat]);
        else a[0] = 'T', a[1] = (char)('1' + k), a[2] = 0;
        if (sel || arm) {
            mo_fill(x0 + 2, 12, 26, 9, ink);
            mo_textc(a, cx, 13, MO_BG);
        } else {
            mo_textc(a, cx, 13, ink);
        }
#if TESS_TNAMES
        if (!mo_tname_lines(k, a, b))                   /* (named: its name's two words) */
#endif
        mo_word(a, nm, 0), mo_word(b, nm, 1);
        mo_textc(a, cx, 23, ink);
        mo_textc(b, cx, 31, ink);
    }
    if (top) {
#if TESSERA_MIDI_ONLY
        str_cpy(a, t->p[P_VOICE] == V_POLY ? "POLY" : "MONO", 5);   /* (no engine: how the part plays on the gear) */
#else
        str_cpy(a, eng_abbr(ENGINES[eng_idx(t->eng_req)]->name), 5);
#endif
        mo_textc(a, cx, 41, dim);
        mo_fill(x0 + 3, 50, 13, 9, ink);                /* the pattern playing; the next one dashed */
        mo_text(chip, x0 + 4, 51, MO_BG);
        if (next) {
            char n2[3] = {'P', (char)('0' + next), 0};
            mo_dash(x0 + 17, 50, 11, ink);
            mo_dash(x0 + 17, 58, 11, ink);
            mo_text(n2, x0 + 18, 51, ink);
        }
        return;
    }
    for (i = 0; i < 16u; i++) {                         /* the bar playing */
        uint32_t si = page * 16u + i;
        const step_t *st = &seq_steps(t)[si % NSTEP];
        int32_t x = x0 + 4 + (int32_t)(i % 4u) * 6, y = 62 + (int32_t)(i / 4u) * 4;
        if (si >= len)
            break;
        if (step_on(st)) {
            mo_fill(x, y, 4, 3, ink);
            if (si == ph) mo_px(x + 1, y + 1, MO_BG), mo_px(x + 2, y + 1, MO_BG);
        } else if (si == ph) {
            mo_box(x, y, 4, 3, MO_TRK(k));
        } else {
            mo_px(x + 1, y + 1, st->time == ST_TIE ? ink : dim);
        }
    }
    if (mute) {
        str_cpy(a, "MUTE", sizeof a);
    } else if (lvl) {
        int32_t d = level_db_x10(lvl);
        fmt_int(a, (d + (d < 0 ? -5 : 5)) / 10);
    } else {
        str_cpy(a, "OFF", sizeof a);
    }
    mo_textc(a, cx, 78, ink);
    mo_dash(x0 + 3, 86, 24, dim);
    mo_hl(x0 + 3, 86, (int32_t)lvl * 24 / 127, ink);
}
static void mo_stage_head(void)
{
    char b[16];
    int32_t lit = ovl_lit(), right = lit ? 96 : mo_batt_right(batt_head()), msg = ui.msg_t && ui.msg[0], hold;
    const char *hn = "";
    hold = msg ? -1 : mo_sheet_hold(&hn);
    if (lit) {                                          /* overload (ui.c): the pages' four dots, filled, a moment in */
        uint32_t i;                                     /* the engine's and the battery's place */
        for (i = 0; i < 4u; i++) mo_disc(99 + (int32_t)i * 6, 4, 2, MO_TRK(i));
    }
    if (msg) {
        mo_cut(b, ui.msg, 15);
        mo_inv(b, 2, 1);
    } else if (hold >= 0) {                             /* OCT+ held: the sheet it opens */
        mo_text(hn, 1, 1, MO_INK);
    } else {
        if (song.playing) {                             /* PLAY: a triangle, hollow off the beat (mo_beat); STOP: a square */
            int32_t r;
            uint32_t bt = mo_beat();
            for (r = 0; r < 7 && bt < 2u; r++) mo_vl(1 + r / 2, 1 + r / 2, 7 - r / 2 * 2, MO_INK);
            if (bt == 1u) mo_vl(2, 3, 3, MO_BG), mo_px(3, 4, MO_BG);
        } else {
            mo_fill(1, 2, 5, 5, MO_INK);
        }
        fmt_int(b, song.g[G_BPM]);
        mo_text(b, 9, 1, ui.bpm_t ? MO_HOT : MO_DIM);
        if (ui.bpm_t) mo_hl(9, 8, mo_tw(b), MO_HOT);
#if TESS_HAS_POINTER
        uz_begin(UZ_G_HEAD);                            /* (zones: the tempo, with the PLAY mark before it) */
        uz_add(UZ_G_HEAD, UZ_TEMPO, 0, 0, mo_tw(b) + 10, 9, -1, -1, 0, "TEMPO", b);
#endif
    }
#if TESSERA_MIDI_ONLY
    if (!msg && hold < 0 && tm_master_off_neutral()) {  /* MASTER KNOB's value off 0: "M-40", after the tempo */
        int32_t v = tm_master_value(tm_master_dest());
        b[0] = 'M';
        b[1] = '+';
        fmt_int(b + (v > 0 && tm_master_dest() == TMM_ENERGY ? 2 : 1), v);
        mo_text(b, 31, 1, MO_HOT);
    }
#endif
    if (!msg && !lit) {                                 /* (a message: in the engine's place too; overload: the dots) */
#if TESSERA_MIDI_ONLY
        sound_name(TSEL, b);                            /* (no engine: the selected track's channel) */
#else
        str_cpy(b, eng_abbr(ENGINES[TSEL->eng_req % NENGINES]->name), 8);
#endif
#if CORE_TRACKS > 4
        if (right > 118) right = 118;
        {                                               /* the bank, inverted, after the engine (mo_head): 1-4 too,
                                                         * so the other bank is seen to be there (HOME on HOME flips it) */
#if TESSERA_MIDI_ONLY
            const char *bk = tm_all ? "ALL" : UI_BASE ? "5-8" : "1-4";   /* (HOME's third screen: ALL) */
#else
            const char *bk = UI_BASE ? "5-8" : "1-4";
#endif
            right -= mo_tw(bk) + 4;
            mo_inv(bk, right + 3, 1);
        }
        mo_textr(b, right, 1, MO_DIM);
#else
        mo_textr(b, right < 119 ? right : 118, 1, MO_DIM);
#endif
    }
    mo_head_line(9, hold);
}
#if TESSERA_MIDI_ONLY
/* Tessera MIDI (no sound to draw): the shown tracks' notes, each under its column (1-4 or 5-8), a bar at the latest
 * note's pitch (low at the bottom), c while it sounds or just started (a trigger's 10 ms still shows), dim after */
static void mo_stage_wave(int32_t top, int32_t h, uint16_t c)
{
    for (uint32_t k = UI_BASE; k < UI_BASE + UI_NT; k++) {
        uint32_t n = tm_act[k], f = tm_act_t[k];
        int on = f || (tm_held[k][0] | tm_held[k][1] | tm_held[k][2] | tm_held[k][3]) != 0u;
        if (!n) continue;
        mo_fill((int32_t)(k - UI_BASE) * 30 + 3, top + h - 3 - (int32_t)((n - 1u) * (uint32_t)(h - 4) / 127u), 24, 2,
                on ? c : MO_DIM);
        if (f) tm_act_t[k] = (uint8_t)(f - 1u);
    }
}
#else
static void mo_stage_wave(int32_t top, int32_t h, uint16_t c)   /* the output, triggered on a rising zero crossing */
{
    int16_t *snap = scope_snap;
    uint32_t w = scope_w, i, trig = 1;
    int32_t peak = 1500, x, py = 0, cy = top + h / 2;
    for (i = 0; i < SCOPE_N; i++) {
        snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        if (snap[i] > peak) peak = snap[i];
        else if (-snap[i] > peak) peak = -snap[i];
    }
    for (i = 2; i < SCOPE_N - 240u; i++)
        if (snap[i - 1] < 0 && snap[i] >= 0) { trig = i; break; }
    for (x = 0; x < 116; x++) {
        uint32_t k = trig + (uint32_t)x * 2u;
        int32_t v = ((int32_t)snap[k - 1u] + 2 * snap[k] + snap[k + 1u]) / 4, y = cy - v * (h / 2 - 1) / peak;
        if (x) mo_line(1 + x, py, 2 + x, y, c);
        py = y;
    }
}
#endif
#if CORE_TRACKS > 4
#define MO_STAGE_WT 98                                  /* (8 tracks: the wave under the columns' numbers) */
/* 8 tracks: each column's track number under it (T1..T4 or T5..T8: a one-ink palette tells the banks apart), the
 * selected one ink */
static void mo_stage_tnums(void)
{
    uint32_t k;
    char b[3] = {'T', 0, 0};
    for (k = 0; k < 4u; k++) {
        b[1] = (char)('1' + UI_BASE + k);
        mo_textc(b, (int32_t)k * 30 + 15, 90, UI_BASE + k == song.sel % NTRK ? MO_INK : MO_DIM);
    }
}
#else
#define MO_STAGE_WT 90
#define mo_stage_tnums() ((void)0)
#endif
#if TESS_HAS_POINTER
/* a project with nothing to play (no steps, no recording, no generator on any track), stopped: what to do next, in
 * the panel's place (Cosmati audit G13) */
static int mo_stage_empty(void)
{
    uint32_t k;
    if (song.playing || stage.out) return 0;
    for (k = 0; k < NTRK; k++)
        if ((k < TESSERA_TRACKS && tessera.mode[k] != TESS_ENG_OFF) || !seq_is_empty(&trk[k]) ||
            notes_have_recording(&trk[k]))
            return 0;
    mo_stage_tnums();                                   /* (the columns' numbers stay; the hint under them) */
    mo_textc("PLAY, GENERATE", 64, 102, MO_INK);
    mo_textc("OR OPEN A DEMO", 64, 112, MO_DIM);
    return 1;
}
#else
#define mo_stage_empty() 0
#endif
static void mo_stage_panel(void)
{
    uint32_t sel = song.sel % NTRK, bits[4], i, n = 0, pcs = 0, root = 0, held = 0, l;
    uint8_t note[8];
    char b[40];
    const char *q;
    if (mo_stage_empty())
        return;
    if (drum_track(TSEL)) {                             /* a DRUM track: its lanes, lit as they hit */
        mo_stage_tnums();
        mo_stage_wave(MO_STAGE_WT, 102 - MO_STAGE_WT, MO_DIM);
        for (l = 0; l < NLANE; l++) {
            int32_t x = 1 + (int32_t)(l % 4u) * 30, y = 104 + (int32_t)(l / 4u) * 0;
            char ab[6];
            mo_cut(ab, drum_lane_abbr(TSEL, l), 4);
            x = 1 + (int32_t)l * 15;
            if (stage.hit_t[l]) { mo_fill(x, y - 1, 14, 9, MO_INK); mo_textc(ab, x + 7, y, MO_BG); }
            else mo_textc(ab, x + 7, y, MO_DIM);
        }
        return;
    }
    if (stage.out && LARGE_MODE != LARGE_OFF) {         /* a knob turning: its value, large (LARGE VALUE OFF: not) */
        int16_t *vp;
        const char *unit;
        const page_t *sp = stage_page();
        const param_desc_t *d = page_desc(sp, ui.hot_col & 3u, &vp);
        if (d && vp) {
            stage_value(sp, d, *vp, b, &unit);
            str_cpy(b + str_len(b), unit, 4);
            mo_text(mo_long(stage_label(ui.hot_col & 3u, d)), 2, 92, MO_DIM);
            mo_text_s(b, 2, 102, 2, MO_HOT);
            return;
        }
#if TESSERA_MIDI_ONLY
        if (!d) {                                       /* (a HOME GEN knob) */
            char gl[12], gv[16], gu[8];
            tm_gen_cap(tmk_what(TSEL, ui.hot_col & 3u) - TMK_GENA, gl, gv, gu);
            mo_text(mo_long(gl), 2, 92, MO_DIM);
            mo_text_s(gv, 2, 102, 2, MO_HOT);
            return;
        }
#endif
    }
    fm1_irq_off();
    for (i = 0; i < 4u; i++) {
        bits[i] = live_last[sel][i];
        held |= live_held[sel][i];
    }
    fm1_irq_on();
    mo_stage_wave(MO_STAGE_WT, 118 - MO_STAGE_WT, held ? MO_DIM : MO_INK);
    for (i = 0; i < 128u; i++)
        if ((bits[i >> 5] >> (i & 31u)) & 1u) {
            pcs |= 1u << (i % 12u);
            if (n < sizeof note) note[n] = (uint8_t)i;
            n++;
        }
    if (!n) {                                           /* (nothing played: the columns' numbers; else the chord) */
        mo_stage_tnums();
        return;
    }
    q = micro_active(TSEL) ? 0 : chord_of(pcs, note[0] % 12u, &root);
    b[0] = 0;
    if (q) {
        str_cpy(b, N_NOTE[root], 4);
        str_cpy(b + str_len(b), q, 8);
        if (root != note[0] % 12u) {
            str_cpy(b + str_len(b), "/", 2);
            str_cpy(b + str_len(b), N_NOTE[note[0] % 12u], 4);
        }
        TEXT_CASE(1);
        mo_inv(b, 2, 91);
        TEXT_CASE(0);
    }
    for (i = 0, b[0] = 0; i < n && i < 5u; i++) {       /* the notes */
        if (i) str_cpy(b + str_len(b), " ", 2);
        note_name(b + str_len(b), note[i]);
    }
    b[19] = 0;
    mo_text(b, 2, 111, held ? MO_INK : MO_DIM);
}
static uint32_t mo_stage_signature(void)
{
    uint32_t h = 2166136261u, k, src, kk;
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        char nm[16];
        trk_short_name(k, nm);
        stage_entry(k, &src, &kk);
        h = str_hash(h, nm);
        h = (h ^ t->pattern ^ (uint32_t)t->pattern_next << 4 ^ (uint32_t)t->p[P_MUTE] << 8 ^ (uint32_t)t->eng_req << 12 ^
             entry_cat(src, kk) << 20) * 16777619u;
    }
#if TESS_TNAMES
    h = fnv(h, tessera.tname, sizeof tessera.tname);   /* (the tracks' names) */
#endif
    h = (h ^ song.sel ^ (uint32_t)song.rec << 4 ^ (uint32_t)song.playing << 8 ^ (uint32_t)song.g[G_BPM] << 12) * 16777619u;
    h = (h ^ stage.out ^ (uint32_t)(ui.bpm_t != 0) << 1 ^ (uint32_t)ui.hot_col << 2) * 16777619u;
#if TESSERA_MIDI_ONLY
    if (tm_master_off_neutral())                        /* (the header's M) */
        h = (h ^ (uint32_t)(tm_master_value(tm_master_dest()) + 200) ^ tm_master_dest() << 10) * 16777619u;
#endif
    if (ui.msg_t)
        h = str_hash(h, ui.msg);
    if (stage.out) {
        const uint8_t *p = (const uint8_t *)mo_col;
        for (k = 0; k < sizeof mo_col; k++)
            h = (h ^ p[k]) * 16777619u;
    }
    return (h ^ mo_hold_sig() ^ mo_beat() << 20) * 16777619u;   /* (OCT+ held: the sheet's line filling; the beat) */
}
#if TESSERA_MIDI_ONLY
/* HOME's third screen, ALL (tm_all; docs: the 8 tracks a row each, Theo 2026-12-04): a row a track, 11 cells: its
 * number, its name (its device's while unnamed, else a dim dash), what plays it (4 letters), its channel (-- OFF),
 * the pattern and a light lit while it sounds (hollow when quiet, a dash when muted); the selected row inverted, a muted
 * one dim. Under them the selected track in words (T3 TURING CH 3, its device and voice); a knob turning: its name and
 * value there instead */
static uint32_t mo_all_lit(uint32_t k)                  /* (the track sounds now, or just did: as mo_stage_wave) */
{
    return tm_act_t[k] || (tm_held[k][0] | tm_held[k][1] | tm_held[k][2] | tm_held[k][3]) != 0u;
}
static void mo_all_dev(uint32_t k, char *b)             /* the device the track plays, else "" */
{
    uint32_t port = tessera.rt[k].port;
    b[0] = 0;
    if (port && port <= TESS_RT_PORTS) mo_cut(b, tm_dev_nm[port - 1u], 8);
}
static void mo_stage_all(void)
{
    uint32_t k, sel = song.sel % NTRK;
    char b[24], c[8];
    for (k = 0; k < TESSERA_TRACKS; k++) {
        const track_t *t = &trk[k];
        uint32_t mute = t->p[P_MUTE] != 0u, ch = midi_out_channel(t), on = k == sel;
        int32_t y = 14 + (int32_t)k * 11;
        uint16_t ink = mute ? mo_tdim(k) : MO_TRK(k), fg = on ? MO_BG : ink;
        if (on) mo_fill(0, y - 2, 120, 11, ink);
        b[0] = (char)('1' + k), b[1] = 0;
        mo_text(b, 1, y, fg);
        if (tess_tname(k, b)) mo_text(b, 9, y, fg);     /* (its name, 8 letters clear of the mode; unnamed: its device
                                                         * dim, else a dash) */
        else if (mo_all_dev(k, b), b[0]) mo_text(b, 9, y, on ? MO_BG : MO_DIM);
        else mo_hl(9, y + 3, 5, on ? MO_BG : MO_DIM);
        mo_abbr(c, TX_N_MODE[tessera.mode[k] % TESS_ENG_COUNT]);
        mo_text(c, 59, y, fg);
        if (ch == MIDI_OUT_NONE) str_cpy(b, "--", sizeof b);
        else fmt_int(b, (int32_t)ch + 1);
        mo_textr(b, 97, y, fg);
        b[0] = 'P', b[1] = (char)('1' + t->pattern % NPAT), b[2] = 0;
        mo_text(b, 101, y, fg);
        if (mute) mo_hl(114, y + 3, 5, fg);
        else if (mo_all_lit(k)) mo_fill(114, y + 1, 5, 5, fg);
        else mo_box(114, y + 1, 5, 5, on ? MO_BG : MO_DIM);
#if TESS_HAS_POINTER
        {                                               /* (a click selects the track) */
            char tn[4] = {'T', (char)('1' + k), 0, 0};
            uz_add(UZ_G_TRACKS, UZ_TRACK, 0, y - 2, 120, 11, -1, -1, (int32_t)k, tn, mute ? "MUTE" : "");
        }
#endif
    }
    mo_dash(0, 100, 120, MO_DIM);
    if (stage.out) {                                    /* a knob turning: its name and value */
        int16_t *vp;
        const char *unit;
        const page_t *sp = stage_page();
        const param_desc_t *d = page_desc(sp, ui.hot_col & 3u, &vp);
        if (d && vp) {
            stage_value(sp, d, *vp, b, &unit);
            str_cpy(b + str_len(b), unit, 4);
            mo_text(mo_long(stage_label(ui.hot_col & 3u, d)), 2, 103, MO_DIM);
        } else {                                        /* (a HOME GEN knob) */
            char gl[12], gu[8];
            tm_gen_cap(tmk_what(TSEL, ui.hot_col & 3u) - TMK_GENA, gl, b, gu);
            mo_text(mo_long(gl), 2, 103, MO_DIM);
        }
        mo_text(b, 2, 112, MO_HOT);
        return;
    }
    b[0] = 'T', b[1] = (char)('1' + sel), b[2] = ' ', b[3] = 0;
    str_cpy(b + 3, TX_N_MODE[tessera.mode[sel] % TESS_ENG_COUNT], 12);
    str_cpy(b + str_len(b), " ", 2);
    sound_name(TSEL, b + str_len(b));
    mo_text(b, 2, 103, MO_TRK(sel));
    mo_all_dev(sel, b);
    if (!b[0]) str_cpy(b, "ALL", sizeof b);
    str_cpy(b + str_len(b), TSEL->p[P_VOICE] == V_POLY ? " POLY" : " MONO", 6);
    mo_text(b, 2, 112, MO_DIM);
    if (2 + mo_tw(b) + 6 <= 118 - mo_tw("OK NAME"))    /* (OCT+: the NAME screen for it; where it fits) */
        mo_textr("OK NAME", 118, 112, MO_DIM);
}
static uint32_t mo_all_sig(void)                        /* (ALL: what its rows show that HOME's columns don't) */
{
    uint32_t h = tm_all, k;
    if (!tm_all) return 0;
    for (k = 0; k < TESSERA_TRACKS; k++)
        h = (h * 31u) ^ tessera.mode[k] ^ midi_out_channel(&trk[k]) << 4 ^ tessera.rt[k].port << 9 ^ mo_all_lit(k) << 12;
    return fnv(h, tessera.tname, sizeof tessera.tname) * 16777619u;   /* (and the names) */
}
#endif
static void mono_stage(void)
{
    uint32_t k, sig;
    stage_panel_hits();
    stage.out = (uint8_t)stage_knobs_out();
    memset(mo_col, 0, sizeof mo_col);
    if (stage.out) {                                    /* the selected track's four knobs, as its pages */
        mo_on = 1;
        stage_columns();
        mo_on = 0;
    }
    sig = mo_stage_signature() ^ (uint32_t)(batt_head() + 1) * 2654435761u ^ (ovl_lit() ? 0x0F1E2D3Cu : 0u);
#if TESSERA_MIDI_ONLY
    if (tm_all) {                                       /* ALL: the rows (both halves; the lights in the signature) */
        sig ^= mo_all_sig();
        if (!ui.force && sig == mo_stage_sig) return;
        mo_stage_sig = sig;
        for (k = 0; k < 2u; k++) {
            cv_begin(240, 120, MO_BG);
            cv_oy = k ? -120 : 0;
            if (!k) {
                mo_stage_head();
                UZ(uz_begin(UZ_G_TRACKS));
                UZ(uz_begin(UZ_G_COLS));
            }
            mo_stage_all();
            cv_oy = 0;
            cv_blit(0, k ? 120 : 0);
        }
        return;
    }
#endif
    if (ui.force || sig != mo_stage_sig) {              /* the top half: header, roles, names, engines, patterns */
        mo_stage_sig = sig;
        cv_begin(240, 120, MO_BG);
        cv_oy = 0;
        mo_stage_head();
        UZ(uz_begin(UZ_G_TRACKS));
        UZ(uz_begin(UZ_G_COLS));                        /* (the knobs' columns: only while they are out, below) */
        for (k = UI_BASE; k < UI_BASE + UI_NT; k++) {
            mo_stage_col(k, 1);
#if TESS_HAS_POINTER
            {                                           /* (a click selects the track) */
                char tn[4] = {'T', (char)('1' + k), 0, 0};
                uz_add(UZ_G_TRACKS, UZ_TRACK, (int32_t)(k - UI_BASE) * 30, 10, 30, 78, -1, -1, (int32_t)k, tn,
                       trk[k].p[P_MUTE] ? "MUTE" : "");
            }
#endif
        }
        if (stage.out) {                                /* the knobs over the columns' tops */
            mo_fill(0, 10, 120, 50, MO_BG);
            mo_cols();
        }
        cv_blit(0, 0);
    } else if (ui.frame & 1u) {
        return;
    }
    cv_begin(240, 120, MO_BG);                          /* the bottom half: steps, levels, the panel (every other frame) */
    cv_oy = -120;
    for (k = UI_BASE; k < UI_BASE + UI_NT; k++)
        mo_stage_col(k, 0);
    mo_dash(0, 88, 120, MO_DIM);
    mo_stage_panel();
    cv_oy = 0;
    cv_blit(0, 120);
}

/* ---- MIXER ---- */
/* a track's strip (pv_strip; 29 x 89 cells, a cell into the gaps beside its card): its sound in two words of four
 * letters, LEVEL as a dial with its dB, the meter beside it, PAN a small dial and its side (in the track's ink while
 * OCT- holds the knobs on the pans), SOLO boxed, MUTE inverted (silenced by another's solo: dim), REC a dot (armed)
 * or a ring; the selected track's strip outlined, a clear cell inside its outline all round; the knob turning its value
 * inverted. A mute waiting for its line (MENU MUTES BAR / PHRASE) underlined: solid for the bar or phrase gone, dotted
 * for the rest. Under the strips the keys' legend and the GLO tabs (mo_mixer_foot) */
#define MO_STRIP_H 89
static void mo_strip(uint32_t k, const char *nm, uint32_t lvl, int32_t pan, uint32_t flags, int32_t meter)
{
    uint32_t sel = flags & 1u, mute = flags & 2u, solo = flags & 4u, quiet = flags & 8u, arm = flags & 16u;
    uint32_t hot = flags >> 5 & 3u, octp = flags >> 7 & 1u, wait = flags >> 8;   /* (wait: 1 + 2 x the cells gone) */
    uint16_t ink = quiet ? mo_tdim(k) : MO_TRK(k), dim = mo_tdim(k);
    char a[8], b[8];
    int32_t h;
#if TESS_HAS_POINTER
    {                                                   /* (zones: LEVEL its knob's, PAN, the word under them: MUTE,
                                                         * double-click SOLO; soloed, SOLO off (role 1: tess_core.c)) */
        int32_t zx = (CARD_X(k - UI_BASE) - 2) / 2, zy = PV_STRIP_TOP / 2;
        char tn[4] = {'T', (char)('1' + k), 0, 0};
        uz_begin_row(UZ_G_STRIPS, (int32_t)k);
        uz_add(UZ_G_STRIPS, UZ_LEVEL, zx, zy, CARD_W / 2 + 2, 46, -1, -1, (int32_t)k, tn, "LEVEL");
        uz_add(UZ_G_STRIPS, UZ_PAN, zx, zy + 46, CARD_W / 2 + 2, 21, -1, -1, (int32_t)k, tn, "PAN");
        uz_add(UZ_G_STRIPS, UZ_MUTE, zx + 2, zy + 68, 25, 11, 1, -1, (int32_t)k, tn, solo ? "SOLO" : "MUTE/SOLO");
    }
#endif
    cv_begin(CARD_W + 4, MO_STRIP_H * 2, MO_BG);
    if (sel)
        mo_box(0, 0, CARD_W / 2 + 2, MO_STRIP_H, MO_TRK(k));
    mo_word(a, nm, 0);
    mo_textc(a, 14, 3, ink);
    mo_word(a, nm, 1);
    mo_textc(a, 14, 11, ink);
    mo_dial(12, 28, 8, (int32_t)lvl * 1000 / 127, ink);
    if (lvl) {
        int32_t d = level_db_x10(lvl);
        fmt_int(b, (d + (d < 0 ? -5 : 5)) / 10);
    } else {
        str_cpy(b, "OFF", sizeof b);
    }
    if (hot == 1u) mo_invc(b, 13 - mo_tw(b) / 2, 39, MO_HOT);
    else mo_textc(b, 13, 39, ink);
    mo_vl(24, 20, 18, dim);                          /* the meter */
    h = meter * 18 / (TS_MH - 2);
    if (h > 0)
        mo_fill(23, 38 - h, 3, h, ink);
    mo_dial(13, 52, 5, (pan + 64) * 1000 / 127, octp ? MO_TRK(k) : dim);
    if (pan) {
        b[0] = pan < 0 ? 'L' : 'R';
        fmt_int(b + 1, pan < 0 ? -pan : pan);
    } else {
        str_cpy(b, "C", sizeof b);
    }
    if (hot == 2u) mo_invc(b, 14 - mo_tw(b) / 2, 60, MO_HOT);
    else mo_textc(b, 14, 60, octp ? MO_TRK(k) : dim);
    if (solo) {
        mo_box(2, 68, 25, 11, MO_TRK(k));
        mo_textc("SOLO", 14, 70, MO_TRK(k));
    } else if (mute) {
        mo_fill(2, 68, 25, 11, MO_TRK(k));
        mo_textc("MUTE", 14, 70, MO_BG);
    } else {
        mo_textc("MUTE", 14, 70, dim);
    }
    if (wait) {
        int32_t x, w = (int32_t)(wait >> 1);
        mo_hl(2, 80, w, MO_TRK(k));
        for (x = (w + 4) & ~1; x < 27; x += 2) mo_px(x, 80, MO_TRK(k));     /* (a gap, then dots on even cells) */
    }
    if (arm) mo_disc(14, 84, 3, MO_TRK(k));
    else mo_circ(14, 84, 3, dim);
    cv_blit((uint32_t)CARD_X(k - UI_BASE) - 2u, PV_STRIP_TOP);   /* (8 tracks: its place in the bank) */
}
#if TESS_SCR_COUNT > 1
/* MIXER as the selected track's channel inspector (the plugin's EXPANDED: the TRACKS screen has every track's strip;
 * Cosmati audit I1), 120 x 89 cells under the header: its name; LEVEL a large dial with its dB and the meter, PAN a
 * dial; MUTE and SOLO large; its FX sends (one in CHAIN, three in SPLIT) as bars, its FX inserts by name; along the
 * bottom the buses' returns (the master FX slots: type, MIX). KNOB 1..4 LEVEL, PAN, SEND 1, SEND 2 (the knob just
 * turned: its value inverted). Zones: LEVEL, PAN and the sends turn, MUTE and SOLO click */
static void mo_inspect(uint32_t k, int32_t meter)
{
    const track_t *t = &trk[k];
    uint32_t mute = t->p[P_MUTE] != 0u, solo = (track_solo >> k) & 1u, lvl = (uint32_t)t->p[P_LEVEL] & 127u, i;
    uint32_t ns = song.g[G_FXMODE] ? FX_SLOTS : 1u, hot = ui.hot_t ? ui.hot_col + 1u : 0u, s;
    int32_t pan = clamp(t->p[P_PAN], -64, 63), h;
    uint16_t ink = MO_TRK(k), dim = mo_tdim(k);
    const char *unit;
    char b[24], tn[4] = {'T', (char)('1' + k), 0, 0};
#if TESS_HAS_POINTER
    uz_begin(UZ_G_STRIPS);
    uz_add(UZ_G_STRIPS, UZ_LEVEL, 2, 11 + 10, 36, 40, -1, -1, (int32_t)k, tn, "LEVEL");
    uz_add(UZ_G_STRIPS, UZ_PAN, 46, 11 + 12, 26, 38, -1, -1, (int32_t)k, tn, "PAN");
    uz_add(UZ_G_STRIPS, UZ_MUTE, 78, 11 + 12, 40, 12, -1, -1, (int32_t)k, tn, "MUTE");
    uz_add(UZ_G_STRIPS, UZ_SOLO, 78, 11 + 27, 40, 12, -1, -1, (int32_t)k, tn, "SOLO");
    for (i = 0; i < ns; i++)
        uz_add(UZ_G_STRIPS, UZ_LEVEL, 2, 11 + 54 + (int32_t)i * 7, 58, 7, (int32_t)i, -1, (int32_t)k, tn,
               ns > 1u ? (i ? i == 1u ? "SEND 2" : "SEND 3" : "SEND 1") : "FX SEND");
#endif
    for (s = 0; s < 2u; s++) {                          /* (in two halves: the canvas holds 240 x 120) */
        cv_begin(240, 89, MO_BG);
        cv_oy = -89 * (int32_t)s;
        b[0] = (char)('1' + k), b[1] = 0;                   /* its number and sound */
        mo_invc(b, 3, 1, ink);
        trk_short_name(k, b);
        mo_text(b, 12, 1, ink);
        mo_hl(0, 9, 120, dim);
        mo_textc("LEVEL", 20, 12, MO_DIM);                  /* LEVEL, the meter */
        mo_dial(20, 30, 11, (int32_t)lvl * 1000 / 127, mute ? dim : ink);
        if (lvl) {
            int32_t d = level_db_x10(lvl);
            fmt_int(b, (d + (d < 0 ? -5 : 5)) / 10);
            str_cpy(b + str_len(b), " DB", 4);
        } else {
            str_cpy(b, "OFF", sizeof b);
        }
        if (hot == 1u) mo_invc(b, 20 - mo_tw(b) / 2, 44, MO_HOT);
        else mo_textc(b, 20, 44, ink);
        mo_box(38, 17, 5, 25, dim);
        h = meter * 23 / (TS_MH - 2);
        if (h > 0) mo_fill(39, 41 - h, 3, h, ink);
        mo_textc("PAN", 59, 12, MO_DIM);                    /* PAN */
        mo_dial(59, 29, 8, (pan + 64) * 1000 / 127, ink);
        if (pan) {
            b[0] = pan < 0 ? 'L' : 'R';
            fmt_int(b + 1, pan < 0 ? -pan : pan);
        } else {
            str_cpy(b, "C", sizeof b);
        }
        if (hot == 2u) mo_invc(b, 59 - mo_tw(b) / 2, 44, MO_HOT);
        else mo_textc(b, 59, 44, ink);
        if (mute) {                                         /* MUTE, SOLO */
            mo_fill(78, 12, 40, 12, ink);
            mo_textc("MUTE", 98, 15, MO_BG);
        } else {
            mo_box(78, 12, 40, 12, dim);
            mo_textc("MUTE", 98, 15, dim);
        }
        if (solo) {
            mo_fill(78, 27, 40, 12, ink);
            mo_textc("SOLO", 98, 30, MO_BG);
        } else {
            mo_box(78, 27, 40, 12, dim);
            mo_textc("SOLO", 98, 30, dim);
        }
        mo_hl(0, 52, 120, dim);
        for (i = 0; i < ns; i++) {                          /* the sends */
            int32_t y = 55 + (int32_t)i * 7, v = t->p[P_FXSEND + i];
            b[0] = 'S', b[1] = (char)('1' + i), b[2] = 0;
            mo_text(ns > 1u ? b : "FX", 2, y, MO_DIM);
            mo_hl(16, y + 3, 30, dim);
            if (v) mo_fill(16, y + 1, v * 30 / 127 < 1 ? 1 : v * 30 / 127, 5, ink);
            fmt_int(b, v * 100 / 127);
            if (hot == 3u + i) mo_invc(b, 48, y, MO_HOT);
            else mo_text(b, 48, y, ink);
        }
        mo_text("INS", 66, 55, MO_DIM);                     /* the inserts, by name */
        for (i = 0; i < FX_SLOTS; i++) {
            uint32_t id = P_FXTYPE + i * FX_PARAMS;
            param_format(&TP[id], t->p[id], b, &unit);
            b[6] = 0;
            mo_text(t->p[id] ? b : "--", 85, 55 + (int32_t)i * 7, t->p[id] ? ink : MO_DIM);
        }
        mo_hl(0, 76, 120, dim);                             /* the buses' returns: type, MIX as a bar */
        for (i = 0; i < FX_SLOTS; i++) {
            uint32_t id = G_MFXTYPE + i * FX_PARAMS;
            int32_t x = 1 + (int32_t)i * 40, mx = song.g[id + 1u] * 12 / 127;
            param_format(&GP[id], song.g[id], b, &unit);
            b[4] = 0;
            mo_text(song.g[id] ? b : "--", x, 79, song.g[id] ? MO_INK : MO_DIM);
            mo_hl(x + 25, 82, 12, MO_DIM);
            if (song.g[id] && mx) mo_fill(x + 25, 80, mx, 4, MO_INK);
        }
        cv_oy = 0;
        cv_blit(0, PV_STRIP_TOP + 89u * s);
    }
}
#endif
/* under the strips: what the keys do here, a black key MUTE, a white key SOLO, E FILL (the GLO map has the rest);
 * then the GLO pages' tabs, MIXER the first */
static void mo_mixer_foot(void)
{
    cv_begin(240, 40, MO_BG);
    cv_oy = -200;
    mo_fill(1, 101, 3, 7, MO_INK);
    mo_text("MUTE", 6, 101, MO_DIM);
    mo_box(34, 101, 4, 7, MO_INK);
    mo_text("SOLO", 41, 101, MO_DIM);
    mo_inv("E", 69, 101);
    mo_text("FILL", 78, 101, MO_DIM);
    mo_foot();
    cv_oy = 0;
    cv_blit(0, 200);
}

/* ---- MODS (CORDS) ---- */
/* a cord's row (cu_rows; 120 x 24 cells): its number, the source as its track and four letters, an arrow, the
 * destination so, the move at the right; the cord picked outlined; under them its light and move (mo_cu_bar) */
static void mo_cu_side(int32_t x, uint32_t tr, const char *name, int has_trk, int on, uint16_t ink)
{
    char a[8];
    if (!on) {
        mo_text("--", x + 8, 3, MO_DIM);
        return;
    }
    if (has_trk) {                                      /* the track: its numeral inverted */
#if CORE_TRACKS > 4
        a[0] = (char)('1' + tr % NTRK), a[1] = 0;      /* (8 tracks: 5..8 their own numerals) */
#else
        a[0] = (char)('1' + (tr & 3u)), a[1] = 0;
#endif
        mo_invc(a, x + 1, 3, MO_TRK(tr));
    }
    {                                                   /* the mark (+ one way, ^ GATE) outlasts the abbreviation */
        char w[16];
        uint32_t n = str_len(name);
        char mk = n > 1u && (name[n - 1u] == '+' || name[n - 1u] == '^' || name[n - 1u] == '=') ? name[n - 1u] : 0;
        str_cpy(w, name, sizeof w);
        if (mk)
            w[n - 1u < sizeof w - 1u ? n - 1u : sizeof w - 1u] = 0;
        mo_abbr(a, w);
        if (mk) {
            n = str_len(w);
            if (str_len(a) > 3u) {                      /* (a name ending in one letter or digit keeps it: BUS A, */
                if (n > 2u && w[n - 2u] == ' ')         /* SWARM 3, MACRO 1 as BUA SW3 MC1, not BUS SWR MCR) */
                    a[2] = w[n - 1u];
                a[3] = 0;
            }
            n = str_len(a), a[n] = mk, a[n + 1u] = 0;
        }
    }
    mo_text(a, x + 8, 3, ink);
}
static void mo_cu_row(uint32_t n, const cord_t *c, int sel, int on)
{
    char b[16];
    const char *e;
    uint16_t ink = on ? MO_INK : MO_DIM;
    cv_begin(240, CU_H, MO_BG);
    if (sel)
        mo_box(1, 0, 118, CU_H / 2 - 1, MO_INK);
    fmt_int(b, (int32_t)n);
    mo_text(b, n >= 10u ? 3 : 5, 3, sel ? MO_INK : MO_DIM);
    mo_cu_side(13, c->src_trk, cu_src_name(c), cu_src_trk(c->src), c->src != CS_OFF, MO_INK);
    mo_text(">", 47, 3, ink);
    e = cu_eng_dst(c);                                  /* (CUTOFF, SHAPE: the engine's own knob, dim where none) */
    mo_cu_side(54, c->dst_trk, e && *e ? e : cu_dst_mono(c), !cu_global(c->dst), c->dst != CD_OFF, e && !*e ? MO_DIM : MO_INK);
    fmt_int(b + 1, cu_pct(c) < 0 ? -cu_pct(c) : cu_pct(c));
    b[0] = cu_pct(c) < 0 ? '-' : '+';
    str_cpy(b + str_len(b), "%", 2);
    mo_textr(cu_pct(c) ? b : b + 1, 116, 3, sel ? MO_INK : ink);
}
/* MODS' cells ox pixels to the right (cu_rows: a row's move and light drawn into the row's canvas, where they sit at
 * odd pixels) */
static void mo_ofill(int32_t ox, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (w > 0)
        cv_rect(ox + x * 2, y * 2, w * 2, h * 2, c);
}
/* the move (105 x 4 cells from ox pixels: cu_bar's canvas, or the row's): the line, its middle, the amount from the
 * middle (a +- mod's both ways: its source swings it as far down as up), a mark where it moves the destination now */
static void mo_cu_bar(const cord_t *c, int32_t s, int32_t ox)
{
    int on = cord_live(c);
    int32_t a = cu_now(c), m = 52, x = 1 + (a + 100) * 102 / 200, lx = m + clamp(s, -32768, 32768) * 51 / 32768;
    int32_t d = x < m ? m - x : x - m;
    mo_ofill(ox, 1, 2, 102, 1, MO_DIM);
    if (a)
        mo_ofill(ox, cord_bip(c) ? m - d : x < m ? x : m, 1, cord_bip(c) ? 2 * d : d, 2, on ? MO_INK : MO_DIM);
    mo_ofill(ox, m, 0, 1, 4, MO_DIM);
    if ((on || cord_src_only(c)) && c->src)             /* (no destination yet: where its source is) */
        mo_ofill(ox, lx, 0, 1, 4, MO_INK);
}
/* the light (4 x 4 cells from ox pixels, as mo_cu_bar): how far the cord moves its destination now, lit or dim (a disc
 * of radius 1: three cells square) */
static void mo_cu_led(uint32_t lv, int32_t ox)
{
    if (lv)
        mo_ofill(ox, 0, 0, 3, 3, lv > 3u ? MO_INK : MO_DIM);
}
/* the MOD SCOPE (mscope.c) in h cells from row top, columns from x 4, on one scale (the middle 0 dotted, the top
 * +100 %): the mod's move a line through each column's mean, a column's lowest to highest only where it jumped (not
 * where it turned back and forth: a fast mod's band would smear); its source behind it, a dim dot in four columns; a
 * GATE's threshold a wedge at each edge pointing in (filled while open), dashed across while KNOB 4 turns it (across);
 * a bar a tick on the bottom edge; the sweep's head a gap of three columns. tk: the source's track (MOSAIC: its ink),
 * -1 the project's (the ink) */
#define MSC_JUMP 32                                     /* a column's span over an eighth of the scale: a jump */
static void mo_scope(int32_t top, int32_t h, int32_t tk, int across)
{
    const cord_t *c = cord_get(mscope.cord);
    int32_t x, cy = top + h / 2, r = (h - 1) / 2, n = mscope.full ? (int32_t)MSC_W : mscope.col, pa, pb;
    int32_t bars = mscope.bars ? mscope.bars : 1, step = bars > 8 ? bars / 4 : 1;
    uint16_t ink = tk < 0 ? MO_INK : MO_TRK((uint32_t)tk), dim = tk < 0 ? MO_DIM : mo_tdim((uint32_t)tk);
#define MSY(v) (cy - (int32_t)(v) * r / 127)
#define MSHEAD(x) (mscope.full && (uint32_t)(((x) - mscope.col + (int32_t)MSC_W) % (int32_t)MSC_W) < 3u)
    for (x = 2; x < (int32_t)MSC_W; x += 8)
        mo_px(4 + x, cy, MO_DIM);
    for (x = 0; x < bars; x += step)                    /* (the bars: 16 and 64 in fours) */
        mo_vl(4 + x * (int32_t)MSC_W / bars, top + h - 2, 2, MO_DIM);
    if (cord_gate(c)) {
        int32_t ty = MSY(msc_q(cord_thresh(c))), o = cord_gate_on(c), k;
        if (across)
            for (x = 0; x < (int32_t)MSC_W; x += 5)
                mo_hl(4 + x, ty, 3, MO_INK);
        for (k = 0; k < 2; k++) {                       /* (left at 1 .. 3, right at 116 .. 118; shut: hollow) */
            int32_t e = k ? 118 : 1, i = k ? -1 : 1;
            mo_vl(e, ty - 2, 5, MO_INK);
            mo_px(e + i, ty - 1, MO_INK);
            mo_px(e + i, ty + 1, MO_INK);
            if (o) mo_px(e + i, ty, MO_INK);
            mo_px(e + 2 * i, ty, MO_INK);
        }
    }
    if (c->src)                                         /* the source (a fixed move: none) */
        for (x = 0; x < n; x += 4)
            if (!MSHEAD(x)) mo_px(4 + x, MSY(mscope.sv[x]), dim);
    for (x = 0, pa = pb = -1; x < n; x++) {             /* the move over it; pa .. pb the column before's own */
        int32_t y0 = MSY(mscope.mv[x]), y1 = y0, c0, c1;
        if (!((mscope.busy[x >> 3] >> (x & 7)) & 1u) && mscope.hi[x] - mscope.lo[x] > MSC_JUMP)
            y0 = MSY(mscope.hi[x]), y1 = MSY(mscope.lo[x]);   /* (a jump: its span) */
        if (MSHEAD(x)) {
            pa = -1;                                    /* (not joined across the head) */
            continue;
        }
        c0 = y0, c1 = y1;
        if (pa >= 0) {                                  /* (joined to it where apart: one line, no step drawn twice) */
            if (pb < c0) y0 = pb + 1;
            if (pa > c1) y1 = pa - 1;
        }
        mo_vl(4 + x, y0, y1 - y0 + 1, ink);
        pa = c0, pb = c1;
    }
#undef MSHEAD
#undef MSY
}

/* ---- a knob as a chip or a strip (pv_chip, pv_column's CS_STRIP) on the screens drawn by their own code ---- */
static void mo_four(char *d, const char *s)            /* four characters: a number shortened, a word abbreviated */
{
    char a[16], f[16];
    mo_ascii(a, s, sizeof a);
    mo_fit(f, a);
    if (str_len(f) <= 4u) str_cpy(d, f, 8);
    else mo_abbr(d, a);
}
/* the chip (27 x 9 cells): the value in four characters, centred; the knob turning: inverted */
static void mo_chip(uint32_t c, const char *val, const char *unit, uint16_t vc, int hot, int32_t y)
{
    char v[24], d[8];
    if (y < 0)                                          /* (MODS: none, its page tabs there) */
        return;
    str_cpy(v, val, sizeof v);
    if (str_len(v) + str_len(unit) < sizeof v) str_cpy(v + str_len(v), unit, sizeof v - str_len(v));
    mo_four(d, v);
    cv_begin(CARD_W, PV_CHIP_H, MO_BG);
    if (hot) {
        mo_fill(0, 0, CARD_W / 2, PV_CHIP_H / 2, MO_HOT);
        mo_textc(d, CARD_W / 4, 1, MO_BG);
    } else if (d[0]) {
        mo_textc(d, CARD_W / 4, 1, vc == T_DIM ? MO_DIM : MO_INK);
    }
    cv_blit((uint32_t)CARD_X(c), (uint32_t)y);
}
/* the strip (27 x 15 cells): the label in four letters (dim) over the value in four characters; the knob turning:
 * outlined */
static void mo_strip_col(uint32_t c, const char *label, const char *val, uint16_t vc, int hot, int32_t y)
{
    char d[8];
    cv_begin(CARD_W, PV_STRIP_H, MO_BG);
    if (hot)
        mo_box(0, 0, CARD_W / 2, PV_STRIP_H / 2, MO_HOT);
    mo_abbr(d, label);
    mo_textc(d, CARD_W / 4, 0, MO_DIM);
    mo_four(d, val);
    mo_textc(d, CARD_W / 4, 8, vc == T_DIM ? MO_DIM : MO_INK);
    cv_blit((uint32_t)CARD_X(c), (uint32_t)y);
}

#if !MELODEE_ACCESS
/* ---- the help card (ARP held + a knob; help_draw): 114 x 107 cells under the header ---- */
/* the name inverted at the top, the value right of it; the text wrapped to 17 characters a line (help_wrap measures in
 * cells here), eight lines and a scroll bar; what turning does next under a line */
static void mo_help(const char *name, const char *val, const char *text)
{
    uint16_t at[64];
    uint8_t len[64];
    char a[64], b[24], line[64];
    uint32_t n = help_wrap(HELP_FONT, text, at, len, 64), rows = HELP_ROWS, i;
    int32_t w = HELP_W / 2, h = HELP_H / 2, top, vw;
    const char *hint;
    if (n > rows && help.top + rows < n) hint = "CW: MORE  CCW: UP";
    else if (help.top) hint = "CCW: UP";
    else hint = "ARP + KNOB: HELP";
#if TESS_HAS_POINTER
    if (uz_help_pin)                                    /* (a card the mouse opened, tess_core.c core_help: the wheel
                                                         * scrolls it, a click closes it) */
        hint = n > rows && help.top + rows < n ? "SCROLL DOWN: MORE" : "CLICK: CLOSE";
    uz_begin(UZ_G_LIST);                                /* (zones: the card, over the page: its text under the wheel,
                                                         * the knob it is about's) */
    if (n > rows || uz_help_pin)              /* (pinned: the card a zone, its click closes it) */
        uz_add(UZ_G_LIST, UZ_SCROLL, HELP_X / 2, HELP_Y / 2, w, h, EN_K1 + (int32_t)help.knob, -1, 0, name ? name : "HELP",
               "");
#endif
    for (top = 0; top < h * 2; top += 120) {
        int32_t sh = h * 2 - top < 120 ? h * 2 - top : 120, y = HELP_T0 / 2;
        cv_begin((uint32_t)w * 2u, (uint32_t)sh, MO_BG);
        cv_oy = -top;
        mo_box(0, 0, w, h, MO_INK);
        mo_ascii(a, val, sizeof a);
        mo_cut(b, a, 8);
        vw = b[0] ? mo_tw(b) + 4 : 0;
        mo_textr(b, w - 4, 3, MO_INK);
        mo_ascii(a, name ? name : "", sizeof a);
        mo_cut(b, a, (uint32_t)(w - 10 - vw) / 6u);
        mo_fill(2, 2, mo_tw(b) + 3, 9, MO_INK);
        mo_text(b, 4, 3, MO_BG);
        mo_hl(1, 12, w - 2, MO_INK);
        for (i = help.top; i < n && i < 64u && i < help.top + rows; i++, y += (int32_t)HELP_LH / 2) {
            memcpy(line, text + at[i], len[i]);
            line[len[i]] = 0;
            mo_ascii(a, line, sizeof a);
            mo_text(a, 4, y, MO_INK);
        }
        if (n > rows) {                                 /* (the scroll bar: the lines shown of all of them) */
            int32_t th = (HELP_T1 - HELP_T0) / 2 - 2, bh = th * (int32_t)rows / (int32_t)n;
            mo_vl(w - 3, HELP_T0 / 2, th, MO_DIM);
            mo_fill(w - 4, HELP_T0 / 2 + th * (int32_t)help.top / (int32_t)n, 3, bh > 3 ? bh : 3, MO_INK);
        }
        mo_hl(1, h - 12, w - 2, MO_INK);
        mo_text(hint, 4, h - 9, MO_DIM);
        cv_oy = 0;
        cv_blit(HELP_X, (uint32_t)(HELP_Y + top));
    }
}
#endif

/* ---- SAVE > PRESETS, the sound browser (browser_draw): drawn whole when anything on it changes ---- */
/* the header: the track and its list inverted, the list's length (or the message) at the right. Left, LIST: its names
 * 9 cells apart (ALL FAV RECENT and the engines ink, the categories between them dim), ten at a time round the one
 * shown, inverted. Right, the sounds: the one shown in a frame (its engine, its place), two before and three after (dim
 * further off); the place as a scroll bar; a fast turn's acceleration inverted (x4). The foot: the favourite's star
 * (KNOB 3), BACK (OCT-) outlined, OK (OCT+) filled */
static uint32_t mo_br_sig;
static void mo_browser(uint32_t cur, uint32_t total)
{
    uint32_t m = list_mode(), out = cur >= total, at = out ? 0u : cur, k, src, s, first;
    int pending = browse_pending(), badge = pending && brw.x > 1u, fav = browser_shown_fav(), back = browser_can_back();
    uint32_t sig = at * 7u + total * 131u + m * 1031u + (uint32_t)pending * 3u + (badge ? brw.x : 0u) * 40503u +
                   out * 17u + song.sel * 11u + up_gen * 7919u + ux.pal * 31u + (uint32_t)fav * 65537u +
                   (uint32_t)back * 257u + (ui.msg_t ? str_hash(3u, ui.msg) : 0u);
    char a[24], b[24], tag[6], nm[16];
    sig ^= (uint32_t)(batt_head() + 1) * 2654435761u;   /* (the header's battery) */
#if TESSERA_MIDI_ONLY
    {                                                   /* (the header's place and dots: overload, REC) */
        char at[8];
        mo_place(at);
        sig = str_hash(sig, at) + (uint32_t)ovl_lit() * 97u + ((song.rec >> song.sel) & 1u) * 193u;
    }
#endif
    if (!ui.force && sig == mo_br_sig)
        return;
    mo_br_sig = sig;
    first = (uint32_t)clamp((int32_t)m - 4, 0, (int32_t)LM_N - 9);
    for (s = 0; s < 2u; s++) {
        int32_t r;
        cv_begin(240, 120, MO_BG);
        cv_oy = -(int32_t)s * 120;
        b[0] = (char)('1' + song.sel % NTRK), b[1] = ' ';   /* the header */
        mo_ascii(a, list_name(m), sizeof a);
        mo_cut(b + 2, a, 8);
        mo_fill(0, 0, mo_tw(b) + 3, 8, MO_INK);
        mo_text(b, 1, 1, MO_BG);
        {
            int32_t chip = mo_tw(b) + 3, bat = batt_head(), right;
            if (ui.msg_t && (int32_t)str_len(ui.msg) * 6 > 119 - MO_BATT_W - 2 - chip - 4)
                bat = -1;                               /* (a message too long beside it: for as long as it shows) */
            right = mo_batt_right(bat);
            if (ui.msg_t) {
                mo_ascii(a, ui.msg, sizeof a);
                mo_cut(b, a, (uint32_t)(right - chip - 4) / 6u);
                mo_textr(b, right, 1, MO_INK);
            } else {
                fmt_int(b, (int32_t)total);
                str_cpy(b + str_len(b), total == 1u ? " SOUND" : " SOUNDS", 8);
                if (right - mo_tw(b) < chip + 3)        /* (no room: the number) */
                    fmt_int(b, (int32_t)total);
#if TESS_HAS_POINTER
                if (br_find[0]) {                       /* FIND: its text, then the count, in ink */
                    mo_ascii(a, br_find, sizeof a);
                    mo_cut(b, a, (uint32_t)(right - chip - 4) / 6u > 4u ? (uint32_t)(right - chip - 4) / 6u - 4u : 1u);
                    str_cpy(b + str_len(b), " ", 2);
                    fmt_int(b + str_len(b), (int32_t)total);
                }
                mo_textr(b, right, 1, br_find[0] ? MO_INK : MO_DIM);
#else
                mo_textr(b, right, 1, MO_DIM);
#endif
            }
        }
        mo_hl(0, 8, 120, MO_INK);
        for (r = 0; r < 9 && first + (uint32_t)r < LM_N; r++) {    /* LIST: nine rows */
            uint32_t i = first + (uint32_t)r;
            int32_t y = 12 + r * 9;
            mo_ascii(a, browser_list_name(i), sizeof a);
            mo_cut(b, a, 7);
            if (i == m)
                mo_fill(0, y - 1, 44, 9, MO_HOT);               /* (the row picked: as every list's, MOSAIC white) */
            mo_text(b, 2, y, i == m ? MO_BG : i < LM_CAT || i >= LM_ENG ? MO_INK : MO_DIM);
        }
        mo_vl(46, 11, 85, MO_DIM);
        if (!total) {
            mo_textc(m == LM_FAV ? "NO FAVES" : m == LM_RECENT ? "NONE YET" : "NO SOUNDS", 83, 48, MO_DIM);
        } else {
            for (r = -2; r <= 3; r++) {                 /* the sounds round the one shown */
                int32_t n = (int32_t)at + r;
                if (!r || n < 0 || n >= (int32_t)total)
                    continue;
                src = preset_at((uint32_t)n, &k);
                entry_label(src, k, tag, nm);
                mo_ascii(a, nm[0] ? nm : tag, sizeof a);
                mo_cut(b, a, 11);
                mo_text(b, 50, r < 0 ? 40 + r * 12 : 54 + r * 12, r == -1 || r == 1 ? MO_INK : MO_DIM);
            }
            src = preset_at(at, &k);                    /* the card */
            entry_label(src, k, tag, nm);
            mo_box(48, 39, 68, 23, out ? MO_DIM : MO_HOT);
            mo_ascii(a, nm[0] ? nm : tag, sizeof a);
            mo_cut(b, a, 10);
            mo_text(b, 51, 42, out ? MO_DIM : MO_HOT);
            fmt_int(b, (int32_t)at + 1);                /* (its place first: the engine's name takes the room left,
                                                         * "165/177" beside "PHASE" overlapped) */
            str_cpy(b + str_len(b), "/", 2);
            fmt_int(b + str_len(b), (int32_t)total);
            mo_textr(b, 113, 52, MO_DIM);
            {
                char e[8];
                int32_t room = (113 - mo_tw(b) - 4 - 51) / 6;
                mo_ascii(a, ENGINES[eng_idx(src_engine(src, k))]->name, sizeof a);
                mo_cut(e, a, (uint32_t)(room < 0 ? 0 : room > 4 ? 4 : room));
                mo_text(e, 51, 52, MO_DIM);
            }
            mo_vl(119, 11, 85, MO_DIM);                 /* the scroll bar: the place */
            mo_fill(118, 11 + (total > 1u ? (int32_t)at * 75 / (int32_t)(total - 1u) : 0), 2, 10,
                    out ? MO_DIM : MO_INK);
            if (badge) {                                /* a fast turn: its acceleration */
                b[0] = 'X';
                fmt_int(b + 1, brw.x);
                mo_fill(113 - mo_tw(b) - 1, 11, mo_tw(b) + 2, 9, MO_INK);
                mo_text(b, 113 - mo_tw(b), 12, MO_BG);
            }
        }
        mo_hl(0, 98, 120, MO_INK);                      /* the foot, over the page tabs */
        if (fav) mo_inv("* FAV", 2, 100);
        else mo_text("* FAV", 2, 100, MO_DIM);
        mo_box(62, 99, 28, 10, back ? MO_INK : MO_DIM);
        mo_textc("BACK", 76, 100, back ? MO_INK : MO_DIM);
        mo_fill(93, 99, 27, 10, MO_INK);
        mo_textc("OK", 106, 100, MO_BG);
        mo_foot();                                      /* (the page tabs, as every page: Theo 2026-11-26) */
        if (!s) {                                       /* (zones: the two lists' knobs, BACK and OK) */
            UZ(uz_begin(UZ_G_SIDES));
            UZ(uz_begin(UZ_G_KEYS));
#if TESS_HAS_POINTER
            uz_begin(UZ_G_PIC);                         /* (a LIST name or a sound: a click turns its knob to it; a
                                                         * sound's double-click also OK, tess_core.c) */
            uz_cell(UZ_G_PIC, 60, 0, 60, 9, -1, 0, -1, 0, "FIND", br_find);   /* (the count: a click types FIND, a
                                                                         * box of the panel's, tess_core_zone_type) */
            for (r = 0; r < 9 && first + (uint32_t)r < LM_N; r++)   /* (the list shown too: a click there turns
                                                                     * nothing, rather than open LIST's card) */
                uz_cell(UZ_G_PIC, 0, 11 + r * 9, 45, 9, EN_K1, (int32_t)(first + (uint32_t)r) - (int32_t)m, -1, 0,
                        "LIST", browser_list_name(first + (uint32_t)r));
            for (r = -2; total && r <= 3; r++) {
                int32_t n = (int32_t)at + r;
                if (n < 0 || n >= (int32_t)total)
                    continue;
                if (r) {
                    src = preset_at((uint32_t)n, &k);
                    entry_label(src, k, tag, nm);
                }
                uz_cell(UZ_G_PIC, 47, r ? (r < 0 ? 39 + r * 12 : 53 + r * 12) : 38, 70, r ? 10 : 25, EN_K2, r, -1, 0,
                        "SOUND", r ? (nm[0] ? nm : tag) : "");
            }
#endif
            UZ(uz_add(UZ_G_SIDES, UZ_KNOB, 0, 10, 46, 86, EN_K1, -1, 0, "LIST", ""));
            UZ(uz_add(UZ_G_SIDES, UZ_KNOB, 47, 10, 73, 86, EN_K2, -1, 0, "SOUND", ""));
            if (back)
                UZ(uz_add(UZ_G_KEYS, UZ_KEY, 62, 99, 28, 10, -1, -1, B_OCTDN, "BACK", ""));
            UZ(uz_add(UZ_G_KEYS, UZ_KEY, 93, 99, 27, 10, -1, -1, B_OCTUP, "OK", ""));
        }
        cv_oy = 0;
        cv_blit(0, s * 120u);
    }
}

/* ---- SEQ > PATTERNS and SEQ > SONG (patterns_draw, song_draw): drawn whole when anything on them changes ---- */
static uint32_t mo_pt_sig;
static void mo_dbox(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)   /* a dashed outline */
{
    mo_dash(x, y, w, c), mo_dash(x, y + h - 1, w, c);
    for (int32_t i = 2; i < h - 1; i += 2)
        mo_px(x, y + i, c), mo_px(x + w - 1, y + i, c);
}
/* PATTERNS under the header: the patterns' numbers; a row a track: its number boxed (the selected one filled), a cell
 * per pattern, 11 x 16: the one playing filled (how far through it a notch at its foot), the others with something
 * in them outlined with their thirds' notes as three bars, the one waiting dashed, empty ones dim; Copy to: the
 * place framed twice. At the foot the song's sections as letters (the one playing or picked filled), no song: the
 * jam's */
static void mo_patterns(void)
{
    uint32_t n = chain_config.count, jamrows = !n && jam.n, cur, i, k, b, s, sig = 2166136261u;
    const uint8_t (*pat)[NTRK] = jamrows ? (const uint8_t (*)[NTRK])jam.pat : (const uint8_t (*)[NTRK])chain_patterns;
    uint8_t rep[CHAIN_ROWS];
    if (jamrows)
        n = jam.n;
    for (i = 0; i < n; i++)
        rep[i] = jamrows ? jam.rep[i] : chain_config.row[i].repeat;
    cur = chain.running ? chain.row : jamrows ? n - 1u : ui.song_row;
    if (n && cur >= n)
        cur = n - 1u;
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        sig = fnv1(fnv1(fnv1(sig, steps_hash(t)), t->pattern_gen), t->pattern + 16u * t->pattern_next +
                   65536u * (uint32_t)t->p[P_SLEN] + 16384u * (uint32_t)(t->p[P_MUTE] != 0));
        sig = fnv1(sig, pt_prog(t) * 977u);
    }
    sig = fnv1(sig, song_hash(pat, rep, n) + cur * 7919u + jamrows * 3u + song.sel * 131u + ux.pal * 31u);
    if (ptc_on())
        sig = fnv1(sig, 1u + ui.ptc_src + 16u * ui.ptc_dst);
    sig ^= (uint32_t)(batt_head() + 1) * 2654435761u;   /* (the header's battery) */
    if (!ui.force && sig == mo_pt_sig)
        return;
    mo_pt_sig = sig;
#if TESS_HAS_POINTER
    uz_begin(UZ_G_LIST);                                /* (zones: a track's number selects it; a cell queues that
                                                         * pattern on its track, KNOB k turned to it; Copy to: the
                                                         * place, on the track copied from) */
    uz_begin(UZ_G_TRACKS);
    for (k = UI_BASE; k < UI_BASE + UI_NT; k++) {
        const track_t *t = &trk[k];
        int32_t y = 20 + (int32_t)(k - UI_BASE) * 19;
        uint32_t from = t->pattern_next < NPAT ? t->pattern_next : t->pattern;
        char tn[4] = {'T', (char)('1' + k), 0, 0}, pn[16];
        uz_add(UZ_G_TRACKS, UZ_TRACK, 0, y + 2, 11, 11, -1, -1, (int32_t)k, tn, "");
        for (b = 0; b < NPAT; b++) {
            int32_t d = (int32_t)b - (int32_t)from;
            if (ptc_on()) {                             /* (Copy to: Knob turns from the place, past the source) */
                int32_t at = ui.ptc_dst, step = b > (uint32_t)at ? 1 : -1, guard;
                if (k != ui.ptc_trk || b == ui.ptc_src)
                    continue;
                for (d = 0, guard = 0; at != (int32_t)b && guard < (int32_t)NPAT; d += step, guard++)
                    at = (int32_t)ptc_next((uint32_t)at, step);
            }
            pn[0] = 'P', pn[1] = (char)('1' + b), pn[2] = 0;
            str_cpy(pn + 2, b == t->pattern ? " PLAYING" : b == t->pattern_next ? " NEXT" : pattern_used(k, b) ? "" : " EMPTY",
                    sizeof pn - 2);
            uz_cell(UZ_G_LIST, 14 + 13 * (int32_t)b, y - 1, 13, 18, EN_K1 + (int32_t)(k - UI_BASE), d, -1, 0, tn, pn);
        }
    }
#endif
    for (s = 0; s < 2u; s++) {                          /* rows 9 .. 59, then 60 .. 119 */
        cv_begin(240, s ? 120u : 102u, MO_BG);
        cv_oy = s ? -120 : -18;
        for (b = 0; b < NPAT; b++) {
            char c[2] = {(char)('1' + b), 0};
            mo_textc(c, 20 + 13 * (int32_t)b, 11, MO_DIM);
        }
        for (k = UI_BASE; k < UI_BASE + UI_NT; k++) {   /* (8 tracks: the selected track's bank) */
            const track_t *t = &trk[k];
            uint16_t tc = t->p[P_MUTE] ? mo_tdim(k) : MO_TRK(k);
            uint32_t prog = pt_prog(t);
            int32_t y = 20 + (int32_t)(k - UI_BASE) * 19;
            char c[2] = {(char)('1' + k), 0};
            if (k == song.sel) {
                mo_fill(1, y + 3, 9, 9, tc);
                mo_text(c, 3, y + 4, MO_BG);
            } else {
                mo_box(1, y + 3, 9, 9, tc);
                mo_text(c, 3, y + 4, tc);
            }
            for (b = 0; b < NPAT; b++) {
                int32_t x = 15 + 13 * (int32_t)b;
                int dst = ptc_on() && k == ui.ptc_trk && b == ui.ptc_dst, used = pattern_used(k, b);
                if (dst)                                /* Copy to: where it goes */
                    mo_box(x - 1, y - 1, 13, 18, MO_INK);
                if (b == t->pattern) {                  /* playing: filled, how far through it */
                    mo_fill(x, y, 11, 16, tc);
                    if (prog)
                        mo_hl(x + 1, y + 13, 1 + (int32_t)prog * 8 / 17, MO_BG);
                    continue;
                }
                if (b == t->pattern_next)               /* waiting for the bar: dashed */
                    mo_dbox(x, y, 11, 16, tc);
                else
                    mo_box(x, y, 11, 16, used || dst ? tc : MO_DIM);
                if (used) {                             /* its thirds' notes as three bars */
                    uint32_t len, div, j, q[3] = {0, 0, 0}, m = 1;
                    const step_t *st = pat_steps(k, b, &len, &div);
                    len = len > NSTEP ? NSTEP : len ? len : 1u;
                    for (j = 0; j < len; j++)
                        if (step_on(&st[j])) q[j * 3u / len]++;
                    for (j = 0; j < 3u; j++)
                        if (q[j] > m) m = q[j];
                    for (j = 0; j < 3u; j++) {
                        int32_t h = q[j] ? 2 + (int32_t)(q[j] * 9u / m) : 1;
                        mo_vl(x + 3 + 2 * (int32_t)j, y + 14 - h, h, tc);
                    }
                } else if (dst) {
                    mo_textc("+", x + 6, y + 5, MO_INK);
                }
            }
        }
        mo_hl(0, MO_FY(98, 95), 120, MO_DIM);
        mo_text(jamrows ? "JAM" : "SONG", 2, MO_FY(104, 98), MO_DIM);
        if (!n) {
            mo_text("--", 30, MO_FY(104, 98), MO_DIM);
        } else {
            uint32_t first = cur > 2u ? cur - 2u : 0u;
            if (n > 6u && first > n - 6u) first = n - 6u;
            if (n <= 6u) first = 0;
            for (i = first; i < first + 6u && i < n; i++) {
                int32_t x = 28 + 15 * (int32_t)(i - first);
                char l[2] = {row_letter(pat, i), 0};
                if (i == cur) mo_fill(x, MO_FY(102, 96), 13, 11, MO_INK);
                else mo_box(x, MO_FY(102, 96), 13, 11, MO_DIM);
                mo_textc(l, x + 7, MO_FY(104, 98), i == cur ? MO_BG : MO_INK);
            }
        }
        mo_foot();                                      /* (the page tabs, under the rows; a mouse's build clicks them) */
        cv_oy = 0;
        cv_blit(0, s ? 120u : 18u);
    }
}
/* SONG: the header (its length at the tempo, the jam at the right: REC while it logs); the sections as columns of 28
 * cells (their letters, repeats after them; the row picked underlined), a track's patterns as blocks (one pattern
 * over sections in a row as one; the selected track's in the row picked framed twice, an empty one there dashed); a
 * song playing: its playhead. At the foot the sections and bars, how far the song has played */
static void mo_song(void)
{
    uint32_t n = chain_config.count, j, k, s, sig;
    uint32_t secs = sg.bars * 240u / (uint32_t)(song.g[G_BPM] > 0 ? song.g[G_BPM] : 120), jam_on = song.playing && !chain.running;
    char b[32], l[8];
    sig = fnv1(fnv1(sg.first + 16u * sg.ncols + 256u * sg.sel, (uint32_t)(sg.px + 1)), sg.bars * 7u + sg.play * 131u);
    sig = fnv1(sig, secs * 7u + jam.n * 131u + jam_on * 3u + song.sel * 1031u + ux.pal * 31u +
                    (ui.msg_t ? str_hash(3u, ui.msg) : 0u) + song.rec * 40503u);
    for (j = 0; j < n; j++)
        sig = fnv1(sig, chain_config.row[j].repeat + 32u * (uint32_t)row_letter((const uint8_t (*)[NTRK])chain_patterns, j));
    for (k = 0; k < NTRK; k++) {
        sig = fnv1(sig, trk[k].pattern_gen + 16384u * (uint32_t)(trk[k].p[P_MUTE] != 0));
        for (j = 0; j < n; j++)
            sig = fnv1(sig, chain_patterns[j][k] + 16u * (uint32_t)pattern_used(k, chain_patterns[j][k]));
    }
    sig ^= (uint32_t)(batt_head() + 1) * 2654435761u;   /* (the header's battery) */
    if (!ui.force && sig == mo_pt_sig)
        return;
    mo_pt_sig = sig;
#if TESS_HAS_POINTER
    uz_begin(UZ_G_LIST);                                /* (zones: a section's letter picks it, KNOB 1 turned to it;
                                                         * a block picks its section and its track, KNOBs 1 and 2) */
    for (j = 0; j < SG_COLS && sg.first + j < sg.ncols; j++) {
        uint32_t r = sg.first + j;
        int32_t dr = (int32_t)r - (int32_t)sg.sel;
        char sl[8] = {'+', 0}, tn[8];
        if (r < n)
            sl[0] = row_letter((const uint8_t (*)[NTRK])chain_patterns, r);
        uz_cell(UZ_G_LIST, 4 + 28 * (int32_t)j, 10, 27, 11, EN_K1, dr, -1, 0, r < n ? "SECTION" : "ADD", sl);
        for (k = UI_BASE; k < UI_BASE + UI_NT && r < n; k++) {
            uint32_t p = chain_patterns[r][k];
            tn[0] = 'T', tn[1] = (char)('1' + k), tn[2] = ' ', tn[3] = sl[0], tn[4] = 0;
            str_cpy(sl + 1, " P", 3);
            sl[3] = (char)('1' + p % NPAT), sl[4] = 0;
            uz_cell(UZ_G_LIST, 5 + 28 * (int32_t)j, 22 + (int32_t)(k - UI_BASE) * 18, 26, 17, EN_K1, dr, EN_K2,
                    (int32_t)k - (int32_t)song.sel, tn, pattern_used(k, p) ? sl + 2 : "EMPTY");
            sl[1] = 0;
        }
    }
#endif
    for (s = 0; s < 2u; s++) {
        int32_t x, bat, right;
        cv_begin(240, 120, MO_BG);
        cv_oy = -(int32_t)s * 120;
        x = 0;
#if TESS_HAS_POINTER
        mo_place(b);                                    /* (a front end: the place at the left, as mo_head) */
        if (b[0]) {
            mo_text(b, 1, 1, MO_DIM);
            MO_HOOK_PLACE(b);
            x = mo_tw(b) + 5;
        }
#endif
        mo_fill(x, 0, mo_tw("SONG") + 3, 8, MO_INK);    /* the header */
        x = mo_text("SONG", x + 1, 1, MO_BG) + 4;
#if CORE_TRACKS > 4
        if (UI_BASE) {                                  /* tracks 5..8: their bank, inverted (as mo_head) */
            mo_inv("5-8", x, 1);
            x += mo_tw("5-8") + 6;
        }
#endif
        if (sg.bars) {
            fmt_int(b, (int32_t)(secs / 60u));
            str_cpy(b + str_len(b), secs % 60u < 10u ? ":0" : ":", 3);
            fmt_int(b + str_len(b), (int32_t)(secs % 60u));
            x = mo_text(b, x, 1, MO_DIM);
        }
        bat = batt_head();
        if (ui.msg_t && (int32_t)str_len(ui.msg) * 6 > 119 - MO_BATT_W - 2 - x - 6)
            bat = -1;                                   /* (a message too long beside it: for as long as it shows) */
        right = mo_batt_right(bat);
        if (ui.msg_t) {
            char a[24];
            mo_ascii(a, ui.msg, sizeof a);
            mo_cut(b, a, (uint32_t)(right - x - 6) / 6u);
            mo_textr(b, right, 1, MO_INK);
        } else if (jam_on || jam.n) {                   /* the jam: logging (a dot), its rows */
            if (jam_on) {
                str_cpy(b, "JAM", 4);
            } else {
                str_cpy(b, "JAM ", 5);
                fmt_int(b + 4, jam.n);
                str_cpy(b + str_len(b), jam.n > 1u ? " ROWS" : " ROW", 6);
            }
            mo_textr(b, right, 1, jam_on ? MO_INK : MO_DIM);
            if (jam_on)
                mo_disc(right - mo_tw(b) - 5, 4, 2, MO_INK);
        } else {                                        /* else SONG's place among SEQ's pages (as mo_head) */
#if TESS_HAS_POINTER
            b[0] = 0;                                   /* (a front end: at the left already) */
#else
            mo_place(b);
#endif
            if (b[0]) {
                mo_textr(b, right, 1, MO_DIM);
                MO_HOOK_PLACE(b);
            }
        }
        mo_hl(0, 8, 120, MO_INK);
        for (j = 0; j < SG_COLS && sg.first + j < sg.ncols; j++) {   /* the sections: rules, letters */
            uint32_t r = sg.first + j;
            int32_t cx = 4 + 28 * (int32_t)j;
            l[0] = '+', l[1] = 0;
            if (r < n) {
                l[0] = row_letter((const uint8_t (*)[NTRK])chain_patterns, r);
                if (chain_config.row[r].repeat > 1u)
                    l[1] = 'X', fmt_int(l + 2, chain_config.row[r].repeat);
            }
            mo_vl(cx, 11, 85, MO_DIM);
            mo_text(l, cx + 3, 11, r == sg.sel ? MO_INK : MO_DIM);
            if (r == sg.sel)
                mo_hl(cx + 2, 19, mo_tw(l) + 2, MO_INK);
        }
        for (k = UI_BASE; k < UI_BASE + UI_NT; k++) {   /* a track's blocks (8 tracks: the selected track's bank) */
            const track_t *t = &trk[k];
            uint16_t tc = t->p[P_MUTE] ? mo_tdim(k) : MO_TRK(k);
            int32_t y = 23 + (int32_t)(k - UI_BASE) * 18;
            for (j = 0; j < SG_COLS && sg.first + j < n;) {
                uint32_t r = sg.first + j, p = chain_patterns[r][k], e = j + 1u, pick = k == song.sel && r == sg.sel;
                int used = pattern_used(k, p);
                int32_t bx = 6 + 28 * (int32_t)j, w;
                char pl[3] = {'P', (char)('1' + p % NPAT), 0};
                while (!pick && used && e < SG_COLS && sg.first + e < n && chain_patterns[sg.first + e][k] == p &&
                       !(k == song.sel && sg.first + e == sg.sel))
                    e++;
                w = 28 * (int32_t)(e - j) - 4;
                if (used) {
                    if (pick)
                        mo_box(bx - 1, y - 1, w + 2, 16, MO_INK);
                    mo_fill(bx + (pick ? 1 : 0), y + (pick ? 1 : 0), w - (pick ? 2 : 0), pick ? 12 : 14, tc);
                    mo_text(pl, bx + 3, y + 4, MO_BG);
                } else if (pick) {
                    mo_dbox(bx, y, w, 14, tc);
                    mo_text(pl, bx + 3, y + 4, tc);
                }
                j = e;
            }
        }
        if (sg.px >= 0)                                 /* the playhead (sg_frame: px of 8 + 56 a column) */
            mo_vl(4 + (sg.px - 8) / 2, 11, 85, MO_INK);
        mo_hl(0, MO_FY(98, 95), 120, MO_DIM);           /* the foot */
        if (!n) {
            mo_text("NO SECTIONS YET", 2, MO_FY(101, 97), MO_DIM);
        } else {
            fmt_int(b, (int32_t)n);
            str_cpy(b + str_len(b), n > 1u ? " SECTIONS " : " SECTION ", 11);
            fmt_int(b + str_len(b), (int32_t)sg.bars);
            str_cpy(b + str_len(b), sg.bars > 1u ? " BARS" : " BAR", 6);
            b[19] = 0;                                  /* (19 characters fit) */
            mo_text(b, 2, MO_FY(101, 97), MO_DIM);
        }
        mo_box(2, MO_FY(112, 104), 116, MO_FY(5, 4), MO_DIM);
        if (chain.running && sg.bars) {
            int32_t w = (int32_t)(sg.play * 114u / sg.bars);
            mo_fill(3, MO_FY(113, 105), w < 2 ? 2 : w, MO_FY(3, 2), MO_INK);
        }
        mo_foot();                                      /* (the page tabs, under the foot; a mouse's build clicks them) */
        cv_oy = 0;
        cv_blit(0, s * 120u);
    }
}

/* ---- PROJECT, USER, the STOREs (slot_draw): a strip a row ---- */
/* the slot picked (46 px = 23 cells): framed, its tag inverted, its name, a line about it (dim), BOOT inverted at the
 * right on the one power-on loads */
/* the track's sound under a slot page's rows (the foot has the page tabs now): "T5 FM6 KUGO HARP", as the foot had it
 * (mo_sound's strip, its own line left out): what SAVE here would store */
static int mo_page_chrome(void) { return !ui.home && (slot_kind() || list_on()); }
static void mo_slot_sound(void)
{
    char nm[20];
    sound_name(TSEL, nm);
    mo_sound_strip(PV_SOUND_Y - 20, TM_ENG(ENGINES[eng_idx(TSEL->eng_req)]->name), nm);
}
/* the line over the page tabs (mo_foot draws it on row 109, which a slot or list page's foot, from row 110, leaves
 * out) */
static void mo_foot_line(void)
{
    cv_begin(240, 2, MO_BG);
    mo_hl(0, 0, 120, MO_INK);
    cv_blit(0, PV_SOUND_Y - 2);
}
static void mo_slot_card(const char *tag, const char *nm, int used, const char *d, int boot, int32_t y)
{
    char a[24], b[24];
    int32_t x;
    cv_begin(240, SL_CARD, MO_BG);
    mo_box(1, 0, 118, 23, MO_INK);
    mo_ascii(a, tag, sizeof a);
    mo_inv(a, 5, 4);
    x = 5 + mo_tw(a) + 5 > 32 ? 5 + mo_tw(a) + 5 : 32;   /* (the names in a column, as the rows') */
    mo_ascii(a, nm, sizeof a);
    mo_cut(b, a, (uint32_t)((boot ? 88 : 115) - x) / 6u);
    mo_text(b, x, 4, used ? MO_INK : MO_DIM);
    mo_ascii(a, d, sizeof a);
    mo_cut(b, a, (uint32_t)(115 - x) / 6u);
    mo_text(b, x, 14, MO_DIM);
    if (boot)
        mo_inv("BOOT", 92, 4);
    cv_blit(0, (uint32_t)y);
}
/* another slot (22 px = 11 cells): its tag and name (dim while empty), BOOT at the right, a selected one (bulk) marked
 * at the left; the scroll bar (ty, th: its thumb in px from this row's top; th 0: none) a cell wide at the right */
static void mo_slot_row(const char *tag, const char *nm, int used, int boot, int mark, int32_t y, int32_t ty, int32_t th)
{
    char a[24], b[24];
    cv_begin(240, SL_ROW, MO_BG);
    if (mark)
        mo_vl(1, 1, 9, MO_INK);
    mo_ascii(a, tag, sizeof a);
    mo_text(a, 5, 2, MO_DIM);
    mo_ascii(a, nm, sizeof a);
    mo_cut(b, a, (uint32_t)((boot ? 88 : 115) - 32) / 6u);
    mo_text(b, 32, 2, used ? MO_INK : MO_DIM);
    if (boot)
        mo_textr("BOOT", 115, 2, MO_DIM);
    if (th) {
        mo_vl(119, 0, 11, MO_DIM);
        if (ty < SL_ROW && ty + th > 0)
            cv_rect(236, ty, 4, th, MO_INK);
    }
    cv_blit(0, (uint32_t)y);
}

/* ---- SCL > SCALES (scales_draw): as the browser, drawn whole when anything on it changes ---- */
/* the header: the track and SCALES inverted, the family's count; the families down the left (the one picked inverted),
 * its scales down the right (the one picked framed: its notes and period under it, a star when a favourite); the
 * place as a scroll bar; the favourite's star, BACK and OK */
static uint32_t mo_sc_sig;
static void mo_scales(uint32_t scale, uint32_t total, uint32_t rank, uint32_t fav)
{
    static const char *const FAM[SCALE_FAM_USER + 1u] = {"ALL", "WESTERN", "EDO", "JUST", "HARMON", "HISTOR", "REGION",
                                                         "NON-OCT", "MAQAM", "* FAVES", "USER"};
    uint32_t f, s, sig = total * 7u + song.sel * 131u + ux.pal * 31u + ui.scale_family * 7919u + rank * 40503u +
                            scale * 1031u + fav;
    char a[32], b[32];
    sig ^= (uint32_t)(batt_head() + 1) * 2654435761u;   /* (the header's battery) */
    if (ui.msg_t && ui.msg[0])                          /* (a message: USER1 F# IN, ROOT STAYS; 3.5-beta7: never shown) */
        sig = str_hash(sig + 1u, ui.msg);
    if (!ui.force && sig == mo_sc_sig)
        return;
    mo_sc_sig = sig;
    for (s = 0; s < 2u; s++) {
        int32_t d;
        cv_begin(240, 120, MO_BG);
        cv_oy = -(int32_t)s * 120;
#if TESSERA_MIDI_ONLY
        if (ui.msg_t && ui.msg[0]) {                    /* a message: in the header's place, inverted (as mo_head) */
            mo_cut(b, ui.msg, 15);
            mo_inv(b, 2, 1);
        } else {                                        /* a header as every page's (Theo 2026-12-09): SCALES, the */
            int32_t bat = batt_head(), right = bat >= 0 ? 96 - MO_BATT_W - 2 : 94, x;   /* count dim after it, the */
            char at[8];                                 /* place at the right before the battery, the track dots */
            if (bat >= 0)
                mo_battery(96 - MO_BATT_W, bat);
            mo_place(at);
            if (at[0]) {
                mo_textr(at, right, 1, MO_DIM);
                MO_HOOK_PLACE(at);
                right -= mo_tw(at) + 2;
            }
            x = mo_text("SCALES", 1, 1, MO_INK) + 6;
            fmt_int(b, (int32_t)total);
            if (x + mo_tw(b) <= right)                  /* (no room: the title alone) */
                mo_text(b, x, 1, MO_DIM);
        }
        if (UI_BASE)                                    /* tracks 5..8: a line over their four dots (as mo_head) */
            mo_hl(97, 0, 23, MO_INK);
        MO_HEAD_DOTS(f);
#else
        b[0] = (char)('1' + song.sel % NTRK);
        str_cpy(b + 1, " SCALES", 8);
        if (ui.msg_t && ui.msg[0]) {                    /* a message: in the header's place, inverted (as mo_head) */
            mo_cut(b, ui.msg, 19);
            mo_inv(b, 2, 1);
        } else {
        mo_fill(0, 0, mo_tw(b) + 3, 8, MO_INK);
        {
            int32_t chip = mo_text(b, 1, 1, MO_BG) + 3, right = mo_batt_right(batt_head());
            fmt_int(b, (int32_t)total);
            str_cpy(b + str_len(b), total == 1u ? " SCALE" : " SCALES", 8);
            if (right - mo_tw(b) < chip + 3)            /* (no room: the number) */
                fmt_int(b, (int32_t)total);
            mo_textr(b, right, 1, MO_DIM);
        }
        }
#endif
#if TESSERA_MIDI_ONLY
        mo_head_line(9, -1);                            /* (as mo_head's: a REC bar above it, a PIECE's progress) */
#else
        mo_hl(0, 8, 120, MO_INK);
#endif
        for (f = 0; f <= SCALE_FAM_USER; f++) {         /* the families (8 px rows: eleven above the foot) */
            int32_t y = 11 + (int32_t)f * 8;
            if (f == ui.scale_family)
                mo_fill(0, y - 1, 44, 8, MO_INK);
            mo_text(FAM[f], 2, y, f == ui.scale_family ? MO_BG : MO_INK);
        }
        mo_vl(46, 10, 88, MO_DIM);
        if (!total || rank >= total)
            mo_textc(!total ? (ui.scale_family == SCALE_FAMILIES + 1u ? "NO FAVES" :
                               ui.scale_family == SCALE_FAM_USER ? "NONE SENT" : "NO SCALES") : "NOT HERE", 83, 48,
                     MO_DIM);
        for (d = -2; d <= 2 && total && rank < total; d++) {   /* (two below: the foot over the tabs) */
            int32_t at = (int32_t)rank + d;
            uint32_t id;
            if (at < 0 || at >= (int32_t)total)
                continue;
            id = scale_picker_at((uint32_t)at);
            scales_name(a, id, sizeof a);
            mo_ascii(b, a, sizeof b);
            if (!d) {                                   /* the one picked: its name in two lines, inverted (as the family) */
                uint32_t n = str_len(b), cut = n > 10u ? 10u : n, k;
                char l[12];
                for (k = cut; n > 10u && k > 3u; k--)  /* (at a space or after a hyphen that fits) */
                    if (b[k] == ' ' || b[k - 1u] == '-') { cut = k; break; }
                mo_fill(48, 33, 68, 33, MO_INK);
                mo_cut(l, b, cut);
                mo_text(l, 51, 36, MO_BG);
                while (b[cut] == ' ') cut++;
                mo_cut(l, b + cut, 10);
                mo_text(l, 51, 45, MO_BG);
                if (scale_pick_fav(id))
                    mo_text("*", 110, 36, MO_BG);
                fmt_int(b, (int32_t)scale_pick_degrees(id));
                str_cpy(b + str_len(b), scale_pick_nonoct(id) ? " NON-OCT" : " NOTES", 10);
                mo_text(b, 51, n > 10u ? 56 : 47, MO_BG);   /* (under a one-line name: no blank line between) */
            } else {
                b[11] = 0;
                mo_text(b, 50, d < 0 ? 36 + d * 11 : 59 + d * 11, d == -1 || d == 1 ? MO_INK : MO_DIM);
            }
        }
        if (total > 1u) {                               /* the scroll bar: the place */
            mo_vl(119, 11, 85, MO_DIM);
            mo_fill(118, 11 + (int32_t)rank * 75 / (int32_t)(total - 1u), 2, 10, MO_INK);
        }
        mo_hl(0, 98, 120, MO_INK);                      /* the foot, over the page tabs */
        if (scale_pick_fav(scale)) mo_inv("* FAV", 2, 100);
        else mo_text("* FAV", 2, 100, MO_DIM);
        mo_box(62, 99, 28, 10, MO_INK);
        mo_textc("BACK", 76, 100, MO_INK);
        mo_fill(93, 99, 27, 10, MO_INK);
        mo_textc("OK", 106, 100, MO_BG);
        mo_foot();                                      /* (the page tabs, as every page: Theo 2026-11-26) */
        if (!s) {                                       /* (zones: the families' knob, the scales', BACK and OK) */
            UZ(uz_begin(UZ_G_SIDES));
            UZ(uz_begin(UZ_G_KEYS));
#if TESS_HAS_POINTER
            uz_begin(UZ_G_PIC);                         /* (a family or a scale: a click turns its knob to it, as the
                                                         * browser's; a scale's double-click also OK, tess_core.c) */
            for (f = 0; f <= SCALE_FAM_USER; f++)
                uz_cell(UZ_G_PIC, 0, 10 + (int32_t)f * 8, 46, 8, EN_K1, (int32_t)f - (int32_t)ui.scale_family, -1, 0,
                        "FAMILY", FAM[f]);
            for (d = -2; d <= 2 && total && rank < total; d++) {   /* (rows end to end: 13..77, the card 33..66) */
                static const int8_t Y0[5] = {13, 24, 33, 67, 78}, H[5] = {11, 9, 34, 11, 11};
                int32_t at = (int32_t)rank + d;
                if (at < 0 || at >= (int32_t)total)
                    continue;
                scales_name(a, scale_picker_at((uint32_t)at), sizeof a);
                mo_ascii(b, a, sizeof b);
                uz_cell(UZ_G_PIC, 47, Y0[d + 2], 71, H[d + 2], EN_K2, d, -1, 0, "SCALE", b);
            }
#endif
            UZ(uz_add(UZ_G_SIDES, UZ_KNOB, 0, 10, 46, 88, EN_K1, -1, 0, "FAMILY", ""));   /* (left of the line at 46: the
                                                         * detailed look's SC_SIDE_W was narrower, through WESTERN) */
            UZ(uz_add(UZ_G_SIDES, UZ_KNOB, 47, 10, 73, 88, EN_K2, -1, 0, "SCALE", ""));
            UZ(uz_add(UZ_G_KEYS, UZ_KEY, 62, 99, 28, 10, -1, -1, B_OCTDN, "BACK", ""));
            UZ(uz_add(UZ_G_KEYS, UZ_KEY, 93, 99, 27, 10, -1, -1, B_OCTUP, "OK", ""));
        }
        cv_oy = 0;
        cv_blit(0, s * 120u);
    }
}

/* the mod shortcut's map (ui_modsc.c): a card over the dimmed page, 110 x 92 cells at (5, 16): a knob two lines, its
 * parameter and the amount, then the cord's source and a bar from the middle; the knob last turned inverted; at the
 * foot the source SELECT gives a new cord */
static void mo_msc(void)
{
    uint32_t tr = song.sel % NTRK, k;
    int32_t top;
    char b[24], v[12];
    for (top = 0; top < 184; top += 120) {
        cv_begin(220, top ? 64u : 120u, MO_BG);
        cv_oy = -top;
        mo_box(0, 0, 110, 92, MO_INK);
        mo_text("MOD AMOUNT", 4, 3, MO_INK);
        for (k = 0; k < 4u; k++) {
            int32_t y = 13 + (int32_t)k * 17, i, w;
            uint32_t dst = msc_dest(k);
            const pid_entry_t *e = help.pid != PID_NONE ? pid_find(help.pid) : 0;
            int16_t *vp;
            const param_desc_t *d = page_desc(ui.home ? stage_page() : cur_page(), k, &vp);
            mo_ascii(b, dst >= CD_M1_AMT && dst <= CD_M16_AMT ? cord_dest(dst)->name :
                        d && d->label && d->label[0] ? d->label : e ? e->name : "--", sizeof b);
            b[dst == CD_OFF ? 10 : 11] = 0;
            if (k == msc.knob && dst != CD_OFF) mo_invc(b, 4, y, MO_HOT);
            else mo_text(b, 4, y, dst == CD_OFF ? MO_DIM : MO_INK);
            if (dst == CD_OFF) {
                mo_textr("NO MOD", 106, y, MO_DIM);
                continue;
            }
            mo_hl(44, y + 11, 62, MO_DIM);
            mo_vl(75, y + 9, 5, MO_DIM);
            if ((i = msc_find(dst, tr)) < 0) {
                mo_textr("0", 106, y, MO_DIM);
                continue;
            }
            mo_ascii(b, cord_src_name(cord_get((uint32_t)i)->src), sizeof b);
            b[7] = 0;
            mo_text(b, 4, y + 8, MO_DIM);
            w = cord_get((uint32_t)i)->amount * 30 / 100;
            if (w > 0) mo_fill(76, y + 10, w, 3, MO_INK);
            else if (w < 0) mo_fill(75 + w, y + 10, -w, 3, MO_INK);
            v[0] = '+';
            fmt_int(cord_get((uint32_t)i)->amount < 0 ? v : v + 1, cord_get((uint32_t)i)->amount);
            mo_textr(v, 106, y, MO_INK);
        }
        mo_hl(2, 82, 106, MO_DIM);
        str_cpy(b, "SELECT: ", sizeof b);
        mo_ascii(b + 8, cord_src_name(msc_src(tr)), sizeof b - 8u);
        mo_text(b, 4, 84, MO_DIM);
        cv_oy = 0;
        cv_blit(10, (uint32_t)(32 + top));
    }
}

/* the EDIT map (ui_sections.c smap): the page under the cursor named on the first line, then a row a section: its name
 * (the section open ink), a tile a page, four letters of its name where a tile holds them; the cursor's tile filled,
 * the page open a dot. Eleven rows at a time, round the cursor's */
static void mo_smap(uint32_t cur)
{
    uint8_t pg[8];
    uint32_t r, c, n, first = 0, s;
    char b[24], t[24];
    if (sec.n > 11u) first = smap.row > 5u ? smap.row - 5u : 0u;
    if (sec.n > 11u && first > sec.n - 11u) first = sec.n - 11u;
    n = smap_pages(smap.row, pg);
    b[0] = 0;
    if (sec.op[smap.row]) {
        mo_ascii(b, sec.name[smap.row], sizeof b);
        str_cpy(b + str_len(b), " ", 2);
    }
    if (n) {
        sec_short(pg[smap.col < n ? smap.col : 0u], t, sizeof t);
        mo_ascii(b + str_len(b), t, sizeof b - str_len(b));
    }
    UZ(uz_begin(UZ_G_LIST));
    for (s = 0; s < 2u; s++) {
        cv_begin(240, s ? 120u : 102u, MO_BG);
        cv_oy = s ? -120 : -18;
        b[19] = 0;
        mo_text(b, 2, 11, MO_INK);
        mo_hl(0, 19, 120, MO_DIM);
        for (r = first; r < sec.n && r < first + 11u; r++) {
            int32_t y = 22 + (int32_t)(r - first) * 8, w;
            n = smap_pages(r, pg);
            mo_ascii(t, sec.name[r], sizeof t);
            mo_cut(b, t, 5);
            if (r == smap.row) {                        /* the cursor's row: its name inverted (as a list's row) */
                mo_fill(0, y - 1, 32, 9, MO_INK);
                mo_text(b, 2, y, MO_BG);
            } else mo_text(b, 2, y, r == cur ? MO_INK : MO_DIM);
            w = n ? (86 - (int32_t)(n - 1u) * 2) / (int32_t)n : 0;
            for (c = 0; c < n; c++) {
                int32_t x = 34 + (int32_t)c * (w + 2);
                int on = r == smap.row && c == smap.col, here = pg[c] == ui.page && r == cur;
                if (on) mo_fill(x, y - 1, w, 9, MO_INK);
                else mo_box(x, y - 1, w, 9, MO_DIM);
#if TESS_HAS_POINTER
                if (!s) {                               /* (zones: the tile, its page; once, on the first pass) */
                    sec_short(pg[c], t, sizeof t);
                    uz_add(UZ_G_LIST, UZ_SMAP, x, y - 1, w, 9, -1, -1, (int32_t)(r * 8u + c), t, sec.name[r]);
                }
#endif
                if (!sec.op[r] && w >= 26) {
                    sec_short(pg[c], t, sizeof t);
                    mo_ascii(b, t, sizeof b);
                    if (str_len(b) > 4u) mo_abbr(t, b), str_cpy(b, t, sizeof b);
                    mo_textc(b, x + w / 2 + (here ? 2 : 0), y, on ? MO_BG : MO_DIM);
                }
                if (here) mo_fill(sec.op[r] || w < 26 ? x + w / 2 - 1 : x + 2, y + 2, 2, 3, on ? MO_BG : MO_INK);
            }
        }
        if (first) mo_textr("^", 112, 11, MO_DIM);
        if (first + 11u < sec.n) mo_textr("V", 119, 11, MO_DIM);
        cv_oy = 0;
        cv_blit(0, s ? 120u : 18u);
    }
}

