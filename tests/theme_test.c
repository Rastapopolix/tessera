/* SPDX-License-Identifier: GPL-3.0-only */
/* The Mono palettes (COLOR: an ink on black, tools/gen_ui_palettes.py) and the real canvas renderer (src/gfx.c):
 * every palette with each track's colour as THEME, the test-only GRAY stays gray in every token, every ink reads on
 * the black. Optional: a palette sheet (PPM). */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include <string.h>
#define __attribute__(x)
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#define UI_TEST_PALETTE 1
static uint32_t str_len(const char *s);
#include "../firmware/src/gfx.c"
static uint32_t str_len(const char *s) { return (uint32_t)strlen(s); }

#define SHEET_W 960u
#define SHEET_H (((NPALETTES + 3u) / 4u) * 124u)
static uint16_t sheet[SHEET_W * SHEET_H];
static unsigned channel(uint16_t c, unsigned n)
{ return n == 0 ? c >> 11 : n == 1 ? (c >> 5) & 63 : c & 31; }
static int gray(uint16_t c) { return channel(c, 0) == channel(c, 2) && channel(c, 1) == channel(c, 0) * 2u; }
static double luminance(uint16_t color)
{
    const double weight[] = {0.2126, 0.7152, 0.0722};
    double result = 0;
    for (unsigned c = 0; c < 3; c++) {
        double v = channel(color, c) / (c == 1 ? 63.0 : 31.0);
        result += weight[c] * (v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4));
    }
    return result;
}
static double contrast(uint16_t fg, uint16_t bg)
{
    double a = luminance(fg), b = luminance(bg);
    return a > b ? (a + 0.05) / (b + 0.05) : (b + 0.05) / (a + 0.05);
}

int main(int argc, char **argv)
{
    double worst = 100;
    assert(NPALETTES == 13u && !strcmp(UI_PALETTES[0].name, "YELLOW") && !strcmp(UI_PALETTES[9].name, "MOSAIC") &&
           !strcmp(UI_PALETTES[12].name, "NEON") && UI_DEFAULT_INDEX == 0u &&
           !strcmp(UI_PALETTES[UI_GRAY_INDEX].name, "GRAY"));
    for (unsigned pt = 0; pt < UI_PAL_ENTRIES * 4u; pt++) {
        unsigned p = pt / 4u, t = pt % 4u;
        uint16_t *tok = &ux.bg;
        palette_set(p);
        ux.trk = 0xFF;
        palette_track(t);                                      /* THEME: track t's colour */
        assert(T_THEME == UI_PALETTES[p].trk[t] && T_TRK(t) == T_THEME);
        if (p == UI_GRAY_INDEX)
            for (unsigned i = 0; i < 14; i++) assert(gray(tok[i]));      /* every token, derived ones too (RAISE, KEY the last) */
        /* the inks on the black: the text, the track's colour and the accent read */
        struct { uint16_t fg, bg; double min; } c[] = {
            {T_TEXT, T_BG, 7.0}, {T_THEME, T_BG, 4.5}, {T_ACCENT, T_BG, 4.5}, {T_TEXT, T_SURF, 4.5}};
        double min = 100;
        for (unsigned i = 0; i < sizeof c / sizeof c[0]; i++) {
            double r = contrast(c[i].fg, c[i].bg);
            if (r < c[i].min) printf("%s T%u: pairing %u contrast %.2f < %.2f\n", UI_PALETTES[p].name, t + 1, i, r, c[i].min);
            assert(r >= c[i].min);
            if (r / c[i].min < min) min = r / c[i].min;
        }
        if (min < worst) worst = min;
        printf("%-8s T%u text %.1f:1, track %.1f:1, accent %.1f:1\n", UI_PALETTES[p].name, t + 1,
               contrast(T_TEXT, T_BG), contrast(T_THEME, T_BG), contrast(T_ACCENT, T_BG));
        assert(T_REC == (ux_multi ? T_TEXT : T_ACCENT));        /* (Mono: REC in the ink; MOSAIC: the track's) */
        cv_begin(240, 124, T_BG);
        cv_text(4, 2, &AF_M, UI_PALETTES[p].name, T_TEXT);
        for (unsigned k = 0; k < 5; k++) cv_rect(150 + k * 16, 4, 12, 12, tok[k]);
        cv_text(4, 26, &AF_S, "LABEL", T_MID);
        cv_text(70, 22, &AF_M, "VALUE 127", T_THEME);
        cv_text(170, 22, &AF_M, "HOT", T_ACCENT);
        cv_text(4, 46, &AF_S, "INACTIVE", T_DIM);
        cv_rect(80, 44, 150, 17, T_SEL);
        cv_text_on(86, 45, &AF_S, "SELECTED ROW", T_INK, T_SEL);
        cv_rect(4, 66, 232, 1, T_LINE);
        cv_rect(4, 72, 120, 3, T_LINE);
        cv_rect(4, 72, 70, 3, T_SEL);
        cv_rect(74, 70, 1, 7, T_THEME);
        cv_text(136, 66, &AF_S, "REC", T_REC);
        cv_text(4, 82, &AF_L, "124", T_THEME);
        cv_text(80, 92, &AF_S, "Mixed case text", T_TEXT);
        for (unsigned y = 0; y < 124; y++)
            for (unsigned x = 0; x < 240; x++) {
                uint16_t v = swap16(cv_px[y * 240 + x]);
                if (p == UI_GRAY_INDEX) assert(gray(v));          /* every blended pixel of GRAY */
                if (!t) sheet[(p / 4 * 124 + y) * 960 + p % 4 * 240 + x] = v;
            }
    }
    if (argc > 1) {
        FILE *f = fopen(argv[1], "wb"); assert(f);
        fprintf(f, "P6\n%u %u\n255\n", (unsigned)SHEET_W, (unsigned)SHEET_H);
        for (unsigned i = 0; i < SHEET_W * SHEET_H; i++) {
            fputc(channel(sheet[i], 0) * 255 / 31, f);
            fputc(channel(sheet[i], 1) * 255 / 63, f);
            fputc(channel(sheet[i], 2) * 255 / 31, f);
        }
        fclose(f);
    }
    printf("Palettes: GRAY gray, the inks on black (worst margin x%.2f) passed.\n", worst);
    return 0;
}
