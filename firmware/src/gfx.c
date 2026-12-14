/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Small-canvas renderer (no full framebuffer). Draw text/lines into
 * an off-screen strip, then blit it in one DMA transfer. Pixels are stored
 * byte-swapped (the panel takes RGB565 big-endian).
 * Text and icons are 4-bit alpha bitmaps made at build time (tools/gen_aa_font.py: Chakra Petch;
 * tools/gen_icons.py: Melodee's own drawings). A glyph is trimmed to its ink box, advances are in 1/16 px, and
 * each glyph is rasterised at 1 << psh horizontal phases (2: drawn at a pen of +0, +1/2 px);
 * cv_text takes the phase that puts it within a phase step of its true place. Blending uses a 16-entry
 * ramp per (ink, background) pair, cached, so a pixel costs a nibble read and a store. Colours come from the theme tokens. */
typedef struct { uint16_t off, adv; int8_t bx; uint8_t by, bw, bh; } aag_t;
typedef struct {
    uint8_t h, asc, first, last, nex;   /* line height, baseline; ASCII range; extras */
    uint8_t nkr;                        /* right kerning classes (0: no kerning) */
    const aag_t *g;
    const uint8_t *data;
    const uint8_t *kl, *kr;             /* each glyph's left / right kerning class, 0 = no pair */
    const int8_t *km;                   /* 1/16 px: [(left class - 1) * nkr + right class - 1] */
    const uint8_t *ex;                  /* codes of the extra glyphs */
    uint8_t psh;                        /* log2 of the phases per glyph: g[i << psh] .. g[(i << psh) + phases - 1] */
    const uint8_t *hc;                  /* data's Huffman code (cv_alpha_hc), 0 = 2 px per byte (cv_alpha) */
} aafont_t;
typedef struct { const char *name; uint16_t bg, surf, text, accent, trk[4]; } ui_pal_t;
typedef struct { uint16_t off; uint8_t w; const char *label; } kc_t;
static const aafont_t AF_X = {12, 9, 32, 126, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const aafont_t AF_S = {14, 11, 32, 126, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const aafont_t AF_M = {19, 15, 32, 126, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const aafont_t AF_L = {37, 29, 32, 32, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
#include "ui_palettes.h"
#include "ui_keycaps.h"                 /* KC_*: the keycaps / badges (tools/gen_aa_keycaps.py), KNOB_* arcs */
#define ELLIPSIS '\x85'                 /* the ellipsis glyph of AF_S and AF_M */

/* host tests hook in here (layout lint, draw cost); nothing in the firmware */
#ifndef GFX_HOOK_TEXT
#define GFX_HOOK_TEXT(x0, y0, x1, y1, s, flags) ((void)0)   /* an ink box; flags 1 ellipsised, 2 cut, 4 icon, 8 free text,
                                                              * 16 under a question (cv_dim), 32 in a scrolled view */
#define GFX_HOOK_BLIT(x, y, r0) ((void)0)
#define GFX_HOOK_BEGIN() ((void)0)
#define GFX_HOOK_PIXELS(n) ((void)0)
#endif
#ifndef GFX_HOOK_WHOLE
#define GFX_HOOK_WHOLE(x, y, r0, fill) ((void)0)   /* what the screen would hold sent whole: canvas rows r0.. at x, y (or a
                                                     * fill) (tests/ui_render.c: the diff checked against it) */
#endif
#ifndef GFX_HOOK_CELL
#define GFX_HOOK_CELL(x0, y0, x1, y1) ((void)0)    /* a cell, card, row or button (cv_rrect): a box touching it lies inside it */
#endif

#define CV_MAX (240u * 124u)      /* the graph strip is 240 x 124 */
/* Most regions (cards, header, footer) fit the small second canvas. Draw
 * there while SPI reads the first; large graphs reuse the full canvas only
 * after its transfer finishes. No second full-screen-sized allocation. */
#define CV_ALT_MAX (240u * 24u)                   /* (240 x 24: the diff's hashes took the rest, below) */
/* Decoded projects use this canvas between draws. A borrow waits for SPI;
 * the wire/archive buffer stays separate because transfers span UI frames. */
static union {
    uint16_t pixels[CV_MAX];
    uint32_t work[CV_MAX / 2u];
} cv_primary_u __attribute__((section(".pool")));
#define cv_primary cv_primary_u.pixels
#define CV_WORK_BYTES (sizeof cv_primary_u)
static uint16_t cv_alt[CV_ALT_MAX] __attribute__((section(".pool")));
static uint16_t *cv_px = cv_primary;
static const uint16_t *cv_flight;
static void *cv_work(void)
{
    if (cv_flight == cv_primary) {
        lcd_sync();
        cv_flight = 0;
    }
    return cv_primary_u.work;
}
static uint32_t cv_w, cv_h;
static uint16_t cv_bg;           /* what cv_begin cleared the canvas to */
static uint8_t cv_scroll;        /* 1: drawing a scrolled view (its text may run past the canvas) */
static int32_t cv_oy;            /* y offset for graph drawing */
static int16_t cv_cy0, cv_cy1;   /* text clip: canvas rows cv_cy0 .. cv_cy1 - 1 (cv_begin: the whole canvas) */

#define RGB(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

/* ------------------------------------------------------------- theme --- */
/* Five stored colours per palette, the rest derived with fixed blends (tools/gen_ui_palettes.py) */
static struct {
    uint16_t bg, surf, text, theme, accent;
    uint16_t mid, dim, line, sel, tint, ink, rec, raise, key, lane, grid;
    uint16_t panel, quiet, lift, sec;   /* the redesign's (docs/design): panel, a quiet lane, the selected lane, names */
    uint8_t light, mono;
    uint8_t pal, trk;            /* the palette, the track whose colour is THEME (palette_track) */
    uint32_t gen;                /* bumped by palette_set (the text ramps follow) */
} ux;
#define T_BG ux.bg               /* background */
#define T_SURF ux.surf           /* dialogs, menu rows, mixer strips */
#define T_TEXT ux.text           /* primary text */
#define T_THEME ux.theme         /* the selected track's colour: values, curves, the gauge's end line */
#define T_ACCENT ux.accent       /* the one active thing: hot knob, cursor, playhead */
#define T_MID ux.mid             /* labels, units, secondary text */
#define T_DIM ux.dim             /* inactive, empty */
#define T_LINE ux.line           /* 1 px dividers, gauge track */
#define T_SEL ux.sel             /* selection and gauge fill */
#define T_TINT ux.tint           /* a faint theme area */
#define T_INK ux.ink             /* text on T_SEL / T_THEME */
#define T_REC ux.rec             /* REC: fixed red (MONO: the accent) */
#define T_RAISE ux.raise         /* a raised area on a surface: stubs, guides, slots, chips, button wells */
#define T_KEY ux.key             /* a keycap's fill (its label: T_INK; unavailable: a T_DIM fill) */
#define T_LANE ux.lane           /* the piano roll: an in-scale row (SURF -> THEME 10 %) */
#define T_GRID ux.grid           /* the piano roll: a step line (SURF -> TEXT 6 %; beats and C rows: RAISE) */
#define T_PANEL ux.panel         /* a view's big area (BG -> SURF 55 %) */
#define T_QUIET ux.quiet         /* a lane not selected (BG -> SURF 25 %) */
#define T_LIFT ux.lift           /* the selected lane (SURF -> TEXT 3 %) */
#define T_SEC ux.sec             /* secondary names (BG -> TEXT 80 %) */
#define NPALETTES UI_NPALETTES
#ifdef UI_TEST_PALETTE
#define UI_PAL_ENTRIES (UI_NPALETTES + 1u)   /* + GRAY (host tests: every screen must stay gray in it) */
#else
#define UI_PAL_ENTRIES UI_NPALETTES
#endif
/* MENU > GROUND (#557): 0 DARK (the inks on black), 1 LIGHT: the palette's light version, its light inks on paper
 * (tools/gen_ui_palettes.py UI_LIGHT_*; saved in settings_persist.c) */
static uint8_t ux_ground;
static ui_pal_t ux_lpal;                             /* the palette's light version while LIGHT */
static const ui_pal_t *ux_p = UI_PALETTES;           /* the palette drawn */
static uint16_t pal_light(uint32_t i, uint32_t j)    /* palette i's light ink for track j (4: ACCENT) */
{
    return UI_LIGHT_INKS[(UI_LIGHT_MAP[i % UI_NPALETTES] >> 3u * j) & 7u];
}
/* COLOR on LIGHT: the ink palette i is shown as (RED and HOT PINK as PINK, ORANGE as YELLOW: hidden), and its name
 * (WHITE: BLACK) */
static uint32_t pal_shown(uint32_t i) { return ux_ground ? UI_LIGHT_AS[i % UI_NPALETTES] : i % UI_NPALETTES; }
static const char *pal_name(uint32_t i)
{
    i = pal_shown(i);
    return ux_ground && i == UI_LIGHT_RENAME_I ? UI_LIGHT_RENAME : UI_PALETTES[i].name;
}
#define UX_PAL (*ux_p)
#if TESS_HAS_POINTER
/* a front end's screen on paper (Cosmati's DAY): its inks a quarter darker, its dim text nearer the ink, so thin
 * strokes do not wash out on a large or scaled-down window (Theo 2026-11-26); the FM-1's own as #557 tuned them */
#define UX_LIGHT_DARKEN 25
/* and its paper a step whiter than the DAY body round it (#EDE8DA), so the screens read as lit screens, not as the body
 * (Theo 2026-11-27); still under the white of the panel's buttons. SURF keeps the FM-1's step below the paper */
#define UX_LIGHT_BG 0xf79cu      /* (247, 243, 231) */
#define UX_LIGHT_SURF 0xe71au    /* (231, 227, 214) */
#define UX_DIM_PCT (ux_ground ? 74 : UI_DIM_PCT)
#define UX_MID_PCT (ux_ground ? 92 : UI_MID_PCT)
#else
#define UX_DIM_PCT UI_DIM_PCT
#define UX_MID_PCT UI_MID_PCT
#endif
#if CORE_TRACKS > 4
#define T_TRK(k) ux_trk(k)                             /* track k's colour (the mixer, lanes, track chips): ux_trk */
#else
#define T_TRK(k) UX_PAL.trk[(k) & 3u]                  /* track k's colour (the mixer, lanes, track chips) */
#endif

static inline uint16_t ux_gray(uint32_t x5) { return (uint16_t)((x5 << 11) | (x5 << 6) | x5); }
/* a + (b - a) * pct / 100 per channel, rounded; MONO on the red channel, so it stays gray */
static uint16_t ux_mix(uint16_t a, uint16_t b, int32_t pct)
{
    static const uint8_t SH[3] = {11, 5, 0}, MK[3] = {31, 63, 31};
    uint32_t out = 0, k;
    if (ux.mono) {
        int32_t x = a >> 11, d = ((b >> 11) - x) * pct;
        return ux_gray((uint32_t)(x + (d + (d >= 0 ? 50 : -50)) / 100));
    }
    for (k = 0; k < 3u; k++) {
        int32_t x = (a >> SH[k]) & MK[k], d = (((b >> SH[k]) & MK[k]) - x) * pct;
        out |= (uint32_t)(x + (d + (d >= 0 ? 50 : -50)) / 100) << SH[k];
    }
    return (uint16_t)out;
}
#if CORE_TRACKS > 4
/* tracks 5..8 (8 tracks: the plugin, Andamento): tracks 1..4's colours a step lighter (GROUND LIGHT: a step darker), so
 * T1 and T5 differ where all eight show together (EXPANDED's TRACKS) and a MOSAIC palette keeps its four inks; one ink
 * stays one ink (Theo, 2026-11-23) */
static uint16_t ux_trk(uint32_t k)
{
    uint16_t c = UX_PAL.trk[k & 3u];
    if (k < 4u || UX_PAL.trk[0] == UX_PAL.trk[1])
        return c;
    return ux_mix(c, ux_ground ? 0x0000u : 0xFFFFu, 40);
}
#endif
static uint32_t ux_luma(uint16_t c)        /* 0..255 */
{
    return ((c >> 11) * 255u / 31u * 54u + ((c >> 5) & 63u) * 255u / 63u * 183u + (c & 31u) * 255u / 31u * 19u) >> 8;
}

static uint8_t ux_multi;         /* MOSAIC: TEXT follows THEME (not in ux: a field there costs the detailed build 1.6 KB) */
static void palette_text(const ui_pal_t *p, uint16_t text)   /* MOSAIC: TEXT and what palette_set mixes from it */
{
    ux.text = ux.rec = text;
    ux.mid = ux_mix(p->bg, text, UX_MID_PCT);
    ux.dim = ux_mix(p->bg, text, UX_DIM_PCT);
    ux.line = ux_mix(p->bg, text, UI_LINE_PCTS[ux.pal]);
    ux.raise = ux_mix(p->surf, text, UI_RAISE_PCT);
    ux.key = ux_mix(p->bg, text, UI_KEY_PCT);
    ux.grid = ux_mix(p->surf, text, 6);
    ux.lift = ux_mix(p->surf, text, 3);
    ux.sec = ux_mix(p->bg, text, 80);
}
static void palette_theme(void)                    /* THEME and what is mixed from it: the track's colour */
{
    const ui_pal_t *p = &UX_PAL;
    ux.theme = p->trk[ux.trk & 3u];
    if (ux_multi)
        palette_text(p, ux.theme);               /* MOSAIC: the ink (and REC) the selected track's */
    ux.sel = ux_mix(p->bg, ux.theme, UI_SEL_PCT);
    ux.tint = ux_mix(p->bg, ux.theme, UI_TINT_PCT);
    ux.lane = ux_mix(p->surf, ux.theme, 10);
    ux.gen++;                                    /* the text ramps follow */
}
static void palette_set(uint32_t i)
{
    const ui_pal_t *p = &UI_PALETTES[ux.pal = (uint8_t)(i < UI_PAL_ENTRIES ? i : UI_DEFAULT_INDEX)];
    ux_p = p;
    if (ux_ground && ux.pal < UI_NPALETTES) {        /* LIGHT (GRAY, the tests': as it is) */
        uint32_t j;
        ux_lpal.name = p->name;
#ifdef UX_LIGHT_BG
        ux_lpal.bg = UX_LIGHT_BG; ux_lpal.surf = UX_LIGHT_SURF;
#else
        ux_lpal.bg = UI_LIGHT_BG; ux_lpal.surf = UI_LIGHT_SURF;
#endif
        for (j = 0; j < 4u; j++)
#ifdef UX_LIGHT_DARKEN
            ux_lpal.trk[j] = ux_mix(pal_light(ux.pal, j), 0x0000u, UX_LIGHT_DARKEN);
#else
            ux_lpal.trk[j] = pal_light(ux.pal, j);
#endif
        ux_lpal.text = ux_lpal.trk[0];
        ux_lpal.accent = pal_light(ux.pal, 4u);
        p = ux_p = &ux_lpal;
    }
#ifdef UI_TEST_PALETTE
    ux.mono = ux.pal == UI_GRAY_INDEX;
#else
    ux.mono = 0;
#endif
    ux.bg = p->bg; ux.surf = p->surf; ux.text = p->text; ux.accent = p->accent;
    ux.mid = ux_mix(p->bg, p->text, UX_MID_PCT);
    ux.dim = ux_mix(p->bg, p->text, UX_DIM_PCT);
    ux.line = ux_mix(p->bg, p->text, UI_LINE_PCTS[ux.pal]);     /* (NIGHT's fainter: the design's) */
    ux.ink = p->bg;
    ux.raise = ux_mix(p->surf, p->text, UI_RAISE_PCT);
    ux.key = ux_mix(p->bg, p->text, UI_KEY_PCT);
    ux.grid = ux_mix(p->surf, p->text, 6);
    ux.panel = ux_mix(p->bg, p->surf, 55);
    ux.quiet = ux_mix(p->bg, p->surf, 25);
    ux.lift = ux_mix(p->surf, p->text, 3);
    ux.sec = ux_mix(p->bg, p->text, 80);
    ux.light = ux_luma(p->bg) > 128u;
    ux.rec = p->accent;                          /* (the Mono look: one ink, REC too) */
    ux_multi = !ux.mono && p->trk[0] != p->trk[1];   /* (one ink: the track colours are the ink; GRAY: one ink) */
    palette_theme();
}
/* the selected track (ui_draw, every frame): THEME takes its colour; 1 = it changed (redraw everything) */
static int palette_track(uint32_t t)
{
    if (ux.trk == (t & 3u))
        return 0;
    ux.trk = (uint8_t)(t & 3u);
    palette_theme();
    return 1;
}

/* settings store a tagged id (UI_PAL_TAG + the palette's slot, UI_PAL_SLOTS); a retired slot's (DAY's) is still a
 * valid id and reads as the default, as does any other id */
static uint32_t palette_slot_index(uint32_t v)       /* the index of stored id v, NPALETTES: none */
{
    uint32_t i;
    for (i = 0; i < NPALETTES; i++)
        if (v == UI_PAL_TAG + UI_PAL_SLOTS[i]) break;
    return i;
}
static int palette_stored_ok(uint32_t v) { return v >= UI_PAL_TAG && v - UI_PAL_TAG <= UI_PAL_SLOTS[NPALETTES - 1u]; }
static uint32_t palette_from_stored(uint32_t v) { return palette_slot_index(v) < NPALETTES ? palette_slot_index(v) : UI_DEFAULT_INDEX; }
static uint32_t palette_to_stored(uint32_t i) { return UI_PAL_TAG + UI_PAL_SLOTS[i % NPALETTES]; }

static inline uint16_t swap16(uint32_t c) { return (uint16_t)(((c >> 8) & 0xFFu) | ((c & 0xFFu) << 8)); }

/* ------------------------------------------------------------ canvas --- */
static void cv_begin(uint32_t w, uint32_t h, uint16_t bg)
{
    uint32_t i, n;
    uint16_t s = swap16(bg);
    if (w * h > CV_MAX)
        h = CV_MAX / w;
    n = w * h;
    cv_px = cv_flight != cv_primary ? cv_primary : n <= CV_ALT_MAX ? cv_alt : cv_primary;
    if (cv_px == cv_flight) {
        lcd_sync();                 /* never overwrite a buffer still on SPI */
        cv_flight = 0;
    }
    GFX_HOOK_BEGIN();
    cv_w = w;
    cv_h = h;
    cv_cy0 = 0;
    cv_cy1 = (int16_t)h;
    cv_bg = bg;
    n = w * h;
    for (i = 0; i < n; i++)
        cv_px[i] = s;
}

/* cv_dim: a canvas goes out darkened (72 % toward BG): the page under a question (ui_draw.c); cv_under: the page under
 * a popup, dimmed or not (a knob's picker: not), its texts covered on purpose (the lint's flag 16) */
static uint8_t cv_dim, cv_under;
static uint16_t mix565(uint16_t bg, uint16_t fg, uint32_t a);
static void cv_dim_rows(uint32_t r0)
{
    uint32_t i;
    for (i = r0 * cv_w; i < cv_w * cv_h; i++)
        cv_px[i] = swap16(mix565(T_BG, swap16(cv_px[i]), 9u));
}
/* ------------------------------------------------------------- diff --- */
/* The SPI (12 MHz) is the UI's bottleneck: the whole screen takes ~77 ms. So a big canvas sent where it was sent
 * before (the same x, y, w, h) sends only what changed: DF_N such places keep 32-bit hashes of their 4-row bands and
 * 8-column blocks as last sent, and a blit sends the dirty band runs x the dirty block runs. Anything else written
 * over a place (another canvas, a fill: gfx_fill) marks the bands and blocks it covered dirty: sent again next time */
#define DF_N 9u                                         /* (tests/ui_render.c's LCD audit: as much sent as with 14) */
#ifndef DF_MIN
#define DF_MIN 2048u                                    /* (smaller canvases: sent whole) */
#endif
#define DF_BAND 4u
#define DF_BLK 8u
#define DF_NB (240u / DF_BAND)
#define DF_NK (240u / DF_BLK)
#define DF_SLOTS 76u                                    /* a canvas's bands, then its blocks: at most 60 + 16 (CV_MAX) */
#define DF_FITS() ((cv_h + DF_BAND - 1u) / DF_BAND + (cv_w + DF_BLK - 1u) / DF_BLK <= DF_SLOTS)
static struct { uint64_t pb; uint32_t pk; uint8_t x, y, w, h, on; uint16_t use; } df_key[DF_N];   /* pb, pk: bands and
                                                                                    * blocks drawn over since (dirty) */
static uint32_t df_sum[DF_N][DF_SLOTS] __attribute__((section(".pool")));   /* (16 bits: one changed block in 65536
                                                                             * collided, left stale) */
static uint32_t df_now[DF_SLOTS] __attribute__((section(".pool")));
static uint16_t df_clock;

static void df_damage(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t keep)   /* (keep: a place spared) */
{
    uint32_t i, j;
    for (i = 0; i < DF_N; i++) {
        uint32_t ex = df_key[i].x, ey = df_key[i].y, ex1 = ex + df_key[i].w, ey1 = ey + df_key[i].h, a0, a1, b0, b1;
        if (i == keep || !df_key[i].on || x >= ex1 || x + w <= ex || y >= ey1 || y + h <= ey)
            continue;
        a0 = (y > ey ? y : ey) - ey;                    /* the canvas rows a0 .. a1-1, columns b0 .. b1-1 covered */
        a1 = (y + h < ey1 ? y + h : ey1) - ey;
        b0 = (x > ex ? x : ex) - ex;
        b1 = (x + w < ex1 ? x + w : ex1) - ex;
        if (!a0 && a1 == ey1 - ey && !b0 && b1 == ex1 - ex) {
            df_key[i].on = 0;                           /* (all of it: forgotten) */
            continue;
        }
        for (j = a0 / DF_BAND; j <= (a1 - 1u) / DF_BAND; j++)
            df_key[i].pb |= 1ull << j;
        for (j = b0 / DF_BLK; j <= (b1 - 1u) / DF_BLK; j++)
            df_key[i].pk |= 1u << j;
    }
}
static uint32_t df_find(uint32_t x, uint32_t y)        /* the canvas's place (DF_N: none) */
{
    uint32_t i;
    for (i = 0; i < DF_N; i++)
        if (df_key[i].on && df_key[i].x == x && df_key[i].y == y && df_key[i].w == cv_w && df_key[i].h == cv_h)
            return i;
    return DF_N;
}
static void df_hash(void)                               /* the canvas's bands, then its blocks, into df_now */
{
    uint32_t nb = (cv_h + DF_BAND - 1u) / DF_BAND, nk = (cv_w + DF_BLK - 1u) / DF_BLK, r, k, i, band = 2166136261u;
    uint32_t blk[DF_NK];
    for (k = 0; k < nk; k++)
        blk[k] = 2166136261u;
    for (r = 0; r < cv_h; r++) {
        const uint16_t *p = cv_px + r * cv_w;
        for (k = 0; k < nk; k++) {
            uint32_t h = 2166136261u, e = (k + 1u) * DF_BLK < cv_w ? (k + 1u) * DF_BLK : cv_w;
            for (i = k * DF_BLK; i < e; i++)
                h = (h ^ p[i]) * 16777619u;
            blk[k] = (blk[k] ^ h) * 16777619u;
            band = (band ^ h) * 16777619u;
        }
        if (r % DF_BAND == DF_BAND - 1u || r + 1u == cv_h) {
            df_now[r / DF_BAND] = band;
            band = 2166136261u;
        }
    }
    for (k = 0; k < nk; k++)
        df_now[nb + k] = blk[k];
}
static void df_keep(uint32_t x, uint32_t y)             /* the canvas just sent whole: its place remembered */
{
    uint32_t i, at = 0;
    for (i = 0; i < DF_N; i++) {                        /* a free place, else the one used longest ago */
        if (!df_key[i].on) {
            at = i;
            break;
        }
        if ((uint16_t)(df_clock - df_key[i].use) > (uint16_t)(df_clock - df_key[at].use))
            at = i;
    }
    df_key[at].x = (uint8_t)x; df_key[at].y = (uint8_t)y; df_key[at].w = (uint8_t)cv_w; df_key[at].h = (uint8_t)cv_h;
    df_key[at].on = 1;
    df_key[at].pb = 0;
    df_key[at].pk = 0;
    df_key[at].use = ++df_clock;
    for (i = 0; i < DF_SLOTS; i++)
        df_sum[at][i] = df_now[i];
}
/* canvas columns c0 .. c0+w-1 of rows r0 .. r0+h-1 to the screen: whole rows straight from the canvas, else gathered
 * into the small canvas (the canvas is it, or they do not fit: whole rows) */
static void df_send(uint32_t x, uint32_t y, uint32_t c0, uint32_t w, uint32_t r0, uint32_t h, uint32_t keep)
{
    uint32_t r, i;
    if (w < cv_w && (cv_px == cv_alt || w * h > CV_ALT_MAX)) {
        c0 = 0;
        w = cv_w;
    }
    df_damage(x + c0, y + r0, w, h, keep);
    if (w == cv_w) {
        lcd_blit(x, y + r0, w, h, cv_px + r0 * cv_w);
        cv_flight = cv_px;
        return;
    }
    if (cv_flight == cv_alt) {
        lcd_sync();
        cv_flight = 0;
    }
    for (r = 0; r < h; r++)
        for (i = 0; i < w; i++)
            cv_alt[r * w + i] = cv_px[(r0 + r) * cv_w + c0 + i];
    lcd_blit(x + c0, y + r0, w, h, cv_alt);
    cv_flight = cv_alt;
}
/* runs of the dirty marks d[0..n-1] (gaps up to gap joined), up to 6: run k from a[k] to b[k] */
static uint32_t df_runs(const uint8_t *d, uint32_t n, uint32_t gap, uint8_t *a, uint8_t *b)
{
    uint32_t i, nr = 0;
    for (i = 0; i < n; i++) {
        if (!d[i])
            continue;
        if (nr && i - b[nr - 1u] <= gap + 1u)
            b[nr - 1u] = (uint8_t)i;
        else if (nr < 6u) {
            a[nr] = b[nr] = (uint8_t)i;
            nr++;
        } else
            b[nr - 1u] = (uint8_t)i;
    }
    return nr;
}
/* the canvas (hashed: df_now) sent where it was before: only what changed. 0: no place known (send it whole) */
static int df_diff(uint32_t x, uint32_t y)
{
    uint32_t e = df_find(x, y), nb = (cv_h + DF_BAND - 1u) / DF_BAND, nk = (cv_w + DF_BLK - 1u) / DF_BLK, i, j, nr, nc;
    uint32_t anyb = 0, anyk = 0;
    uint8_t db[DF_NB], dk[DF_NK], ra[6], rb[6], ca[6], cb[6];
    if (e >= DF_N)
        return 0;
    for (i = 0; i < nb; i++)
        anyb |= db[i] = df_now[i] != df_sum[e][i] || ((df_key[e].pb >> i) & 1u);
    for (i = 0; i < nk; i++)
        anyk |= dk[i] = df_now[nb + i] != df_sum[e][nb + i] || ((df_key[e].pk >> i) & 1u);
    df_key[e].use = ++df_clock;
    df_key[e].pb = 0;
    df_key[e].pk = 0;
    if (!anyb && !anyk)
        return 1;
    for (i = 0; i < nb && !anyb; i++)                   /* (one way's hashes collided: all of it that way) */
        db[i] = 1;
    for (i = 0; i < nk && !anyk; i++)
        dk[i] = 1;
    for (i = 0; i < DF_SLOTS; i++)
        df_sum[e][i] = df_now[i];
    nr = df_runs(db, nb, 1u, ra, rb);
    nc = df_runs(dk, nk, 2u, ca, cb);
    if (nr * nc > 6u) {                                 /* scattered: their bounding box */
        rb[0] = rb[nr - 1u]; cb[0] = cb[nc - 1u];
        nr = nc = 1;
    }
    for (j = 0; j < nc; j++) {
        uint32_t c0 = ca[j] * DF_BLK, c1 = (cb[j] + 1u) * DF_BLK < cv_w ? (cb[j] + 1u) * DF_BLK : cv_w;
        if ((c1 - c0) * 4u >= cv_w * 3u) {              /* (most of the width: whole rows, no gathering) */
            c0 = 0;
            c1 = cv_w;
        }
        for (i = 0; i < nr; i++) {
            uint32_t r0 = ra[i] * DF_BAND, r1 = (rb[i] + 1u) * DF_BAND < cv_h ? (rb[i] + 1u) * DF_BAND : cv_h;
            df_send(x, y, c0, c1 - c0, r0, r1 - r0, e);
        }
        if (c0 == 0 && c1 == cv_w)
            break;
    }
    return 1;
}

/* While a frame is drawn (ui_draw: gfx_frame) fills wait: a canvas sent over one later takes its place out of it, and
 * what is left is filled when the frame ends. A page drawn again whole (ui.force: its background filled, then its
 * canvases) so sends what changed, not the screen */
#define FQ_N 40u
static struct { uint8_t x, y, w, h; uint16_t c; } fq[FQ_N] __attribute__((section(".pool")));
static uint32_t fq_n;
static uint8_t fq_on;
static void fq_flush(void)
{
    uint32_t i;
    for (i = 0; i < fq_n; i++) {
        df_damage(fq[i].x, fq[i].y, fq[i].w, fq[i].h, DF_N);
        lcd_fill(fq[i].x, fq[i].y, fq[i].w, fq[i].h, fq[i].c);
    }
    fq_n = 0;
}
static void fq_cover(uint32_t x, uint32_t y, uint32_t w, uint32_t h)   /* a canvas about to go to (x, y, w, h) */
{
    uint32_t i = 0, j;
    while (i < fq_n) {
        uint32_t fx = fq[i].x, fy = fq[i].y, fx1 = fx + fq[i].w, fy1 = fy + fq[i].h, n = 0, m0, m1;
        uint8_t p[4][4];
        uint16_t c = fq[i].c;
        if (x >= fx1 || x + w <= fx || y >= fy1 || y + h <= fy) {
            i++;
            continue;
        }
        m0 = y > fy ? y : fy;                           /* the rows they share */
        m1 = y + h < fy1 ? y + h : fy1;
        if (y > fy) { p[n][0] = (uint8_t)fx; p[n][1] = (uint8_t)fy; p[n][2] = (uint8_t)(fx1 - fx); p[n][3] = (uint8_t)(y - fy); n++; }
        if (y + h < fy1) { p[n][0] = (uint8_t)fx; p[n][1] = (uint8_t)(y + h); p[n][2] = (uint8_t)(fx1 - fx); p[n][3] = (uint8_t)(fy1 - y - h); n++; }
        if (x > fx) { p[n][0] = (uint8_t)fx; p[n][1] = (uint8_t)m0; p[n][2] = (uint8_t)(x - fx); p[n][3] = (uint8_t)(m1 - m0); n++; }
        if (x + w < fx1) { p[n][0] = (uint8_t)(x + w); p[n][1] = (uint8_t)m0; p[n][2] = (uint8_t)(fx1 - x - w); p[n][3] = (uint8_t)(m1 - m0); n++; }
        if (fq_n - 1u + n > FQ_N) {                     /* (too many pieces: all the fills now, before the canvas) */
            fq_flush();
            return;
        }
        if (!n)                                         /* the pieces in its place (the order of the fills kept) */
            for (j = i + 1u; j < fq_n; j++)
                fq[j - 1u] = fq[j];
        else
            for (j = fq_n; j > i + 1u; j--)
                fq[j - 2u + n] = fq[j - 1u];
        for (j = 0; j < n; j++) {
            fq[i + j].x = p[j][0]; fq[i + j].y = p[j][1]; fq[i + j].w = p[j][2]; fq[i + j].h = p[j][3]; fq[i + j].c = c;
        }
        fq_n = fq_n - 1u + n;
        i += n;
    }
}
static void gfx_frame(int on)                           /* a frame begins (1) / ends (0: what fills are left, sent) */
{
    if (!on)
        fq_flush();
    fq_on = (uint8_t)on;
}
static void gfx_forget(void)                            /* the panel's memory not to be trusted: all sent whole next */
{
    uint32_t i;
    for (i = 0; i < DF_N; i++)
        df_key[i].on = 0;
}

static void cv_blit(uint32_t x, uint32_t y)
{
    uint32_t big = cv_w * cv_h >= DF_MIN && DF_FITS();
    if (fq_n)
        fq_cover(x, y, cv_w, cv_h);
    GFX_HOOK_BLIT(x, y, 0u);
    if (cv_dim)
        cv_dim_rows(0);
    GFX_HOOK_WHOLE(x, y, 0u, 0);
    if (big) {
        df_hash();
        if (df_diff(x, y))
            return;
    }
    df_damage(x, y, cv_w, cv_h, DF_N);
    lcd_blit(x, y, cv_w, cv_h, cv_px);
    cv_flight = cv_px;
    if (big)
        df_keep(x, y);
}

/* canvas rows r0 .. cv_h-1 only, to screen row y + r0 */

static void gfx_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)   /* every fill from here on */
{
    if (!w || !h || x >= 240u || y >= 240u)
        return;
    if (w > 240u - x)
        w = 240u - x;
    if (h > 240u - y)
        h = 240u - y;
    GFX_HOOK_WHOLE(x, y, w | h << 16, c | 1u << 16);
    if (!fq_on) {
        df_damage(x, y, w, h, DF_N);
        lcd_fill(x, y, w, h, c);
        return;
    }
    if (fq_n == FQ_N)
        fq_flush();
    fq[fq_n].x = (uint8_t)x; fq[fq_n].y = (uint8_t)y; fq[fq_n].w = (uint8_t)w; fq[fq_n].h = (uint8_t)h; fq[fq_n].c = c;
    fq_n++;
}
#define lcd_fill gfx_fill

static inline void cv_pset(int32_t x, int32_t y, uint16_t c)
{
    y += cv_oy;
    if ((uint32_t)x < cv_w && (uint32_t)y < cv_h)
        cv_px[(uint32_t)y * cv_w + (uint32_t)x] = swap16(c);
}

static void cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t x1 = x + w, y1 = y + h + cv_oy, i;
    uint16_t sc = swap16(c);
    y += cv_oy;                             /* clipped once, then filled row by row */
    if (x < 0)
        x = 0;
    if (y < 0)
        y = 0;
    if (x1 > (int32_t)cv_w)
        x1 = (int32_t)cv_w;
    if (y1 > (int32_t)cv_h)
        y1 = (int32_t)cv_h;
    for (; y < y1; y++)
        for (i = x; i < x1; i++)
            cv_px[(uint32_t)y * cv_w + (uint32_t)i] = sc;
}

/* a 1 px outline */
static void cv_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    cv_rect(x, y, w, 1, c);
    cv_rect(x, y + h - 1, w, 1, c);
    cv_rect(x, y, 1, h, c);
    cv_rect(x + w - 1, y, 1, h, c);
}

static void cv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int32_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int32_t err = dx + dy, guard = 2000;
    while (guard--) {                       /* bounded: a line is never longer than 480 px */
        int32_t e2 = 2 * err;               /* both tests use the same error value */
        cv_pset(x0, y0, c);
        if (x0 == x1 && y0 == y1)
            break;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

/* coverage (0..16) of corner pixel (i, j) of a radius-r corner, (0, 0) the outermost: 4 x 4 samples */
static uint32_t rr_cov(int32_t r, int32_t i, int32_t j)
{
    int32_t sx, sy, n = 0;
    for (sy = 0; sy < 4; sy++)
        for (sx = 0; sx < 4; sx++) {
            int32_t dx = r * 8 - ((i * 4 + sx) * 2 + 1), dy = r * 8 - ((j * 4 + sy) * 2 + 1);   /* 1/8 px */
            n += dx * dx + dy * dy <= r * r * 64;
        }
    return (uint32_t)n;
}
/* a filled rectangle with rounded corners (r <= 8), the corners anti-aliased against `under` (what lies
 * behind it): the flat look's cards, panels, rows, bars and buttons. Tessera's tiles: every corner at most
 * UI_TILE_R, whatever r the caller asks (0: square, Tessera's look) */
#define UI_TILE_R 0
static void cv_rrect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint16_t c, uint16_t under)
{
    int32_t i, j;
    GFX_HOOK_CELL(x, y + cv_oy, x + w, y + h + cv_oy);   /* (the lint: what is drawn on it stays inside it) */
    if (r > UI_TILE_R) r = UI_TILE_R;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 1) {
        cv_rect(x, y, w, h, c);
        return;
    }
    cv_rect(x + r, y, w - 2 * r, h, c);
    cv_rect(x, y + r, r, h - 2 * r, c);
    cv_rect(x + w - r, y + r, r, h - 2 * r, c);
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t a = rr_cov(r, i, j);
            uint16_t px = a >= 16u ? c : a == 0u ? under : ux_mix(under, c, (int32_t)(a * 100u / 16u));
            cv_pset(x + i, y + j, px);
            cv_pset(x + w - 1 - i, y + j, px);
            cv_pset(x + i, y + h - 1 - j, px);
            cv_pset(x + w - 1 - i, y + h - 1 - j, px);
        }
}

/* a disc of diameter d (px) centred on (cx, cy) (odd d: a pixel's centre; even: its corner), anti-aliased over
 * what is on the canvas (4 x 4 samples a pixel); ring 1: only its outer 1 px (the patterns' track numbers), 2: the
 * whole disc, round (BOUNCE's balls, TIDE's dots) */
static uint16_t mix565(uint16_t bg, uint16_t fg, uint32_t a);
static void cv_disc(int32_t cx, int32_t cy, int32_t d, uint16_t c, int ring)
{
    int32_t qx = cx * 8 + ((d & 1) ? 4 : 0), qy = (cy + cv_oy) * 8 + ((d & 1) ? 4 : 0), r = d * 4, ri = r - 8, x, y;
    if (!ring) {                                        /* Tessera: a dot is a square tile, a pixel inside the disc's box */
        int32_t e = d > 3 ? d - 1 : d;
        cv_rect(cx - e / 2, cy - e / 2, e, e, c);
        return;
    }
    for (y = cy + cv_oy - d / 2 - 1; y <= cy + cv_oy + d / 2 + 1; y++)
        for (x = cx - d / 2 - 1; x <= cx + d / 2 + 1; x++) {
            int32_t n = 0, i, j;
            if ((uint32_t)x >= cv_w || (uint32_t)y >= cv_h) continue;
            for (j = 0; j < 4; j++)
                for (i = 0; i < 4; i++) {
                    int32_t dx = x * 8 + 1 + 2 * i - qx, dy = y * 8 + 1 + 2 * j - qy, q = dx * dx + dy * dy;
                    n += q <= r * r && !(ring == 1 && q < ri * ri);
                }
            if (n) {
                uint16_t *p = &cv_px[(uint32_t)y * cv_w + (uint32_t)x];
                *p = swap16(mix565(swap16(*p), c, (uint32_t)n * 2u));
            }
        }
}
static void cv_ring(int32_t cx, int32_t cy, int32_t d, uint16_t c) { cv_disc(cx, cy, d, c, 1); }
static void cv_ball(int32_t cx, int32_t cy, int32_t d, uint16_t c) { cv_disc(cx, cy, d, c, 2); }

/* ------------------------------------------------- 4-bit alpha blit --- */
/* fg over bg, a of 32 (0..32): the three channels at once, spread apart in a word (no division); MONO on the red
 * channel, so it stays gray */
static uint16_t mix565(uint16_t bg, uint16_t fg, uint32_t a)
{
    uint32_t b, f;
    if (ux.mono) {
        int32_t x = bg >> 11;
        return ux_gray((uint32_t)(x + ((((fg >> 11) - x) * (int32_t)a) >> 5)));
    }
    b = (bg | (uint32_t)bg << 16) & 0x07E0F81Fu;
    f = (fg | (uint32_t)fg << 16) & 0x07E0F81Fu;
    b = (b + (((f - b) * a) >> 5)) & 0x07E0F81Fu;
    return (uint16_t)(b | b >> 16);
}

/* w x h nibbles, rows back to back, at canvas (x, y) */

/* ------------------------------------------------------------- text --- */

/* The Mono look (ui_mono.c): every text in the one 5 x 7 face, a font pixel 2 x 2 (AF_L's 4 x 4), so the pictures
 * still drawn by the detailed code speak it too and the AA faces can leave the build */
#include "mo_font.h"
static int32_t mono_sc(const aafont_t *f) { return f->h >= 30u ? 4 : 2; }
static uint8_t text_case;                       /* 1: small letters kept (a chord's name: Am7, not AM7) */
#define TEXT_CASE(on) (text_case = (uint8_t)(on))
static uint32_t mono_ch(uint32_t c)             /* the face's code for c: small letters as capitals (but under TEXT_CASE),
                                                 * the ellipsis a dot, the rest it lacks '?' */
{
    if (c >= 'a' && c <= 'z' && !text_case) c -= 32u;
    if (c == (uint8_t)ELLIPSIS || c == 0xB7u) c = '.';
    if (c == 0xB0u) return 123u;
    if (c == 0xF8u) return 124u;
    return c < 32u || c > 122u ? '?' : c;
}
static int32_t mono_w(const aafont_t *f, const char *s) { return (int32_t)str_len(s) * 6 * mono_sc(f); }
static int32_t text_w(const aafont_t *f, const char *s)
{
    return mono_w(f, s);
}

/* y = top of the line box (the baseline is y + f->asc); returns the pen x at the end.
 * fg on bg: bg is what lies under the text (the canvas, a card, a selection).
 * Placement: the pen (1/16 px) lies between two phase positions a step (16 >> psh) apart; the glyph takes the
 * one whose offset from the pen is nearer the previous glyph's offset, so the space between neighbours stays
 * truest and no glyph is a whole step from its true place (tools/aa_raster.py, text_spacing_test.py).
 * A glyph with one phase (its phases share one bitmap: figures and .) sits at the rounded pen, as when it
 * is drawn alone at text_w of what precedes it (ui_draw.c roll_text). */
static int32_t cv_text_flags(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg,
                             uint32_t flags)
{
    {
        int32_t sc = mono_sc(f), yo = y + ((int32_t)f->h - 7 * sc) / 2, x1 = x + mono_w(f, s) - sc, cx = x;
        const char *p;
        (void)bg;
        for (p = s; *p; p++, cx += 6 * sc) {
            uint32_t ch = mono_ch((uint8_t)*p), r, b;
            for (r = 0; r < 7u; r++)
                for (b = 0; b < 5u; b++)
                    if (MO_FONT[ch - 32u][r] & (16u >> b))
                        cv_rect(cx + (int32_t)b * sc, yo + (int32_t)r * sc, sc, sc, fg);
        }
        if (x1 > x) {
            if (x < 0 || x1 > (int32_t)cv_w || yo + cv_oy < cv_cy0 || yo + 7 * sc + cv_oy > cv_cy1)
                flags |= 2u;
            if (cv_dim || cv_under)
                flags |= 16u;
            GFX_HOOK_TEXT(x, yo + cv_oy, x1, yo + 7 * sc + cv_oy, s, flags);
        }
        return x + mono_w(f, s);
    }
}
static int32_t cv_text_on(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    return cv_text_flags(x, y, f, s, fg, bg, 0);
}
/* .. on the canvas background */
static int32_t cv_text(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg)
{
    return cv_text_flags(x, y, f, s, fg, cv_bg, 0);
}
/* right-aligned: the advance ends at xr */
static int32_t cv_text_r(int32_t xr, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    int32_t w = text_w(f, s);
    cv_text_on(xr - w, y, f, s, fg, bg);
    return xr - w;
}
static int32_t cv_text_c(int32_t xc, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    int32_t w = text_w(f, s);
    return cv_text_on(xc - w / 2, y, f, s, fg, bg);
}

/* s into d (n bytes), at most maxw px wide: never a smaller font, the end ellipsised. 1 = cut */
static int text_fit(char *d, uint32_t n, const char *s, const aafont_t *f, int32_t maxw)
{
    uint32_t k = 0;
    while (s[k] && k + 1u < n) {
        d[k] = s[k];
        k++;
    }
    d[k] = 0;
    if (!s[k] && text_w(f, d) <= maxw)
        return 0;
    if (k + 2u > n)
        k = n - 2u;
    for (;;) {                                       /* drop characters until "text..." fits */
        while (k && d[k - 1u] == ' ')
            k--;
        d[k] = ELLIPSIS;
        d[k + 1u] = 0;
        if (!k || text_w(f, d) <= maxw)
            return 1;
        k--;
    }
}
/* text in maxw px, ellipsised when it is longer: a label or a value should always fit (the host
 * layout lint reports a cut one), free text (cv_free_text: a preset name, a message) may be cut */
static int32_t cv_text_fit(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg,
                           int32_t maxw)
{
    char b[48];
    int cut = text_fit(b, sizeof b, s, f, maxw);
    return cv_text_flags(x, y, f, b, fg, bg, cut ? 1u : 0u);
}
static int32_t cv_free_text(int32_t x, int32_t y, const aafont_t *f, const char *s, uint16_t fg, uint16_t bg,
                            int32_t maxw)
{
    char b[48];
    int cut = text_fit(b, sizeof b, s, f, maxw);
    return cv_text_flags(x, y, f, b, fg, bg, cut ? 9u : 8u);
}

/* ---------------------------------------------------------- keycaps --- */
/* a keycap: its label on a filled box (Mono: no pill picture) */
static int32_t kc_w(uint32_t id) { return id < KC_COUNT ? mono_w(&AF_S, KC[id].label) + 2 : 0; }
/* keycap / badge `id` with its top-left at (x, y), KC_H tall: fill and label tinted with tokens, `under` what lies
 * behind its corners; returns its right edge */
static int32_t cv_keycap(int32_t x, int32_t y, uint32_t id, uint16_t fill, uint16_t ink, uint16_t under)
{
    const kc_t *k = &KC[id < KC_COUNT ? id : 0u];
    int32_t w = kc_w(id < KC_COUNT ? id : 0u);
    (void)under;
    cv_rect(x, y - 1, w, KC_H + 2, fill);
    cv_text_on(x + 2, y - 1 + (KC_H + 2 - (int32_t)AF_S.h) / 2, &AF_S, k->label, ink, fill);
    return x + w;
}

/* a key hint: the keycap, then what it does (S, TEXT); unavailable: a DIM keycap and a DIM word. The word sits on
 * the keycap's centre line (S caps 9 rows, the keycap's 7). act may be 0 (the keycap alone); returns the end x */
#define KH_GAP 8                                  /* keycap -> its word (Mono: a letter's room) */
static int32_t kh_w(uint32_t id, const char *act) { return kc_w(id) + (act && act[0] ? KH_GAP + text_w(&AF_S, act) : 0); }
/* a row of key hints from x0 to x1: the first at x0, the last ending at x1, the space shared between them. When
 * the row is too wide the action words go first, from the last hint back (the keycaps never shrink).
 * on: a bit per hint (1 = available) */
typedef struct { uint8_t key; const char *act; } khint_t;

/* "[OCT+]..." -> the keycap's id and the length of the bracket, else -1 (a bracketed word that is no keycap is text) */
static int32_t kc_tag(const char *s, uint32_t *len)
{
    uint32_t i, n;
    if (s[0] != '[')
        return -1;
    for (n = 1; s[n] && s[n] != ']'; n++)
        if (n > 8u)
            return -1;
    if (s[n] != ']')
        return -1;
    for (i = 0; i < KC_COUNT; i++) {
        const char *l = KC[i].label;
        uint32_t k = 0;
        while (k + 1u < n && l[k] == s[k + 1u])
            k++;
        if (k + 1u == n && !l[k]) {
            *len = n + 1u;
            return (int32_t)i;
        }
    }
    return -1;
}

/* one-shot: a line of text in a box of colour bg, blitted (align: 0 left, 1 centre, 2 right) */
static void draw_text_line(uint32_t x, uint32_t y, uint32_t w, const aafont_t *f, const char *s,
                           uint16_t c, uint16_t bg, int align)
{
    int32_t tw = text_w(f, s), tx = 0;
    cv_begin(w, f->h, bg);
    if (align == 1)
        tx = ((int32_t)w - tw) / 2;
    else if (align == 2)
        tx = (int32_t)w - tw;
    cv_text(tx, 0, f, s, c);
    cv_blit(x, y);
    lcd_sync();                     /* one-shots (boot, crash, UBOOT, update) finish here */
}
static void draw_text_box(uint32_t x, uint32_t y, uint32_t w, const aafont_t *f, const char *s,
                          uint16_t c, int align)
{
    draw_text_line(x, y, w, f, s, c, T_BG, align);
}
