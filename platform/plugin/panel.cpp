/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The plugin window's FM-1 (panel.h): web/sim/index.html's wide layout and its shells, or TESSERA's own shell, drawn
 * into a pixel buffer */
#include "panel.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>

extern "C" {
#include "mo_font.h"
}

namespace
{
extern bool menu_web;   // (online Cosmati: below, with TESSERA's menu)
// ---- colours (web/sim/index.html SHELLS; the LED levels mixed as shellVars does, in linear light)
struct Rgb { double r, g, b; };
Rgb hex(uint32_t c)
{
    auto lin = [](uint32_t v) { return std::pow(v / 255.0, 2.2); };
    return {lin(c >> 16 & 255), lin(c >> 8 & 255), lin(c & 255)};
}
uint32_t pack(Rgb c)
{
    auto enc = [](double v) { return (uint32_t)std::lround(255 * std::pow(v < 0 ? 0 : v > 1 ? 1 : v, 1 / 2.2)); };
    return 0xFF000000u | enc(c.r) << 16 | enc(c.g) << 8 | enc(c.b);
}
uint32_t mix(uint32_t a, uint32_t b, double s)
{
    Rgb x = hex(a), y = hex(b);
    return pack({x.r + (y.r - x.r) * s, x.g + (y.g - x.g) * s, x.b + (y.b - x.b) * s});
}
const uint32_t WELL = 0xFF141415, PART = 0xFF2A2A2D, KEDGE = 0xFF3A3A3E, GREEN = 0xFF5FE08A, GREEN_INK = 0xFF0D2414,
               BEZEL = 0xFF0B0B0C;

// the FM-1's shells, as web/sim/index.html SHELLS has them (keep the two alike), each with the Mono ink made for it:
// body, trays, buttons and keys, their edge, their ink, the slits, the labels on the body, the ink on a lit button,
// a lit button, REC's ink (0: the defaults, the button ink, 0xF6F6F6, 0xC62A22). (mint's LED levels: mixed here, the
// web sim's tuned ones are within a shade)
struct Shell
{
    const char *id, *name, *ink;
    uint32_t body, tray, btn, edge, btn_ink, slit, label, lit_ink, lit, rec;
};
const Shell SHELLS[] = {
    // TESSERA's own (draw_native; these colours only make its swatch among the FM-1's); its screen in MOSAIC, a colour
    // a track, T1 the yellow (Theo, 2026-11-24: Cosmati's inlaid stones)
    {"tessera", "TESSERA", "MOSAIC", 0xFF111111, 0xFF111111, 0xFFFFD020, 0xFF3B3007, 0xFFFFD020, 0xFF3B3007, 0xFFB9B2A0,
     0xFF000000, 0xFFFFD020, 0xFFFFD020},
    {"black", "BLACK", "YELLOW", 0xFF1B1B1D, 0xFF29292C, 0xFF3B3B40, 0xFF505056, 0xFFE4E4E6, 0xFF121214, 0xFFD6D6D8,
     0xFF1B1B1D, 0, 0},
    {"mint", "BLACK / MINT", "GREEN", 0xFF1D1D1F, 0xFF5FC9AD, 0xFF7CD9C0, 0xFF4BB398, 0xFF0F2E27, 0xFF1E3A33, 0xFFD6D6D8,
     0xFF0F2E27, 0xFFF2FFFA, 0},
    {"lavender", "LAVENDER", "LILAC", 0xFFB8ACDF, 0xFFA394D4, 0xFFCBC1EE, 0xFF9283C8, 0xFF2A2240, 0xFF463C6C, 0xFF2A2240,
     0, 0, 0},
    {"orange", "ORANGE", "ORANGE", 0xFFEE8A30, 0xFFDC7720, 0xFFF6A656, 0xFFC86A16, 0xFF3A1E05, 0xFF6A3A10, 0xFF2E1804,
     0, 0, 0},
    {"cream-grey", "CREAM / GREY", "WHITE", 0xFFEBE5D5, 0xFF9B9B9E, 0xFFB6B6B9, 0xFF88888C, 0xFF1E1E20, 0xFF3A3A3D,
     0xFF3A3630, 0, 0, 0},
    {"cream-blue", "CREAM / BLUE", "BLUE", 0xFFEBE5D5, 0xFF4F7FC4, 0xFF6F99D7, 0xFF3E6CB0, 0xFF0D1D36, 0xFF1C3460,
     0xFF3A3630, 0, 0, 0},
    {"cream-brick", "CREAM / BRICK", "RED", 0xFFEBE5D5, 0xFFB4523C, 0xFFC96B53, 0xFF9A4230, 0xFF2B0D06, 0xFF4C1A10,
     0xFF3A3630, 0, 0, 0},
    {"hot-pink", "HOT PINK", "HOT PINK", 0xFFD6346C, 0xFFC42A60, 0xFFCF2F67, 0xFFA91F50, 0xFFFDE8EF, 0xFF5E0F2C,
     0xFFFDE8EF, 0xFF3A0C20, 0, 0xFFFFE08A},
    // TESSERA's shell by day (draw_native's DAY skin: a paper body, dark words, an amber for what is live); last, so the
    // FM-1's keep their places
    {"tessera-day", "DAY", "MOSAIC", 0xFFEDE8DA, 0xFFEDE8DA, 0xFFB57A00, 0xFFCFC6AE, 0xFFB57A00, 0xFFCFC6AE, 0xFF4A4438,
     0xFFFFFFFF, 0xFFB57A00, 0xFFB57A00},
};
const int NSHELLS = (int)(sizeof SHELLS / sizeof SHELLS[0]), NSWATCH = NSHELLS - 1;   // (the swatches: all but DAY)

// ---- drawing: anti-aliased by distance at the edges
struct Canvas
{
    uint32_t *px;
    int w;   // the panel's width (its rows' length)
    int h = Panel::H;   // and its height (Panel::height())
    void blend(int x, int y, uint32_t c, double a)
    {
        if (x < 0 || y < 0 || x >= w || y >= h || a <= 0)
            return;
        uint32_t &d = px[y * w + x];
        if (a >= 1) { d = c; return; }
        auto ch = [&](int s) {
            double v = (d >> s & 255) * (1 - a) + (c >> s & 255) * a;
            return (uint32_t)(v + 0.5) << s;
        };
        d = 0xFF000000u | ch(16) | ch(8) | ch(0);
    }
    // a rounded rectangle (r = 0: square)
    void rrect(double x, double y, double w, double h, double r, uint32_t c)
    {
        for (int py = (int)std::floor(y); py < (int)std::ceil(y + h); py++)
            for (int px_ = (int)std::floor(x); px_ < (int)std::ceil(x + w); px_++)
            {
                double cx = px_ + 0.5, cy = py + 0.5;
                double dx = std::fmax(std::fmax(x + r - cx, cx - (x + w - r)), 0.0);
                double dy = std::fmax(std::fmax(y + r - cy, cy - (y + h - r)), 0.0);
                double edge = std::fmin(std::fmin(cx - x, x + w - cx), std::fmin(cy - y, y + h - cy)) + 0.5;
                double a = r > 0 && dx > 0 && dy > 0 ? r - std::sqrt(dx * dx + dy * dy) + 0.5 : edge;
                blend(px_, py, c, a > 1 ? 1 : a);
            }
    }
    void circle(double cx, double cy, double r, uint32_t c) { rrect(cx - r, cy - r, 2 * r, 2 * r, r, c); }
    // a disc in four quarters (a multi-ink palette's track colours, clockwise from the top left)
    void quad(double cx, double cy, double r, const uint32_t c[4])
    {
        for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++)
            for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++)
            {
                double dx = x + 0.5 - cx, dy = y + 0.5 - cy, a = r + 0.5 - std::sqrt(dx * dx + dy * dy);
                if (a <= 0) continue;
                int q = dy < 0 ? (dx < 0 ? 0 : 1) : (dx < 0 ? 3 : 2);
                blend(x, y, c[q], a > 1 ? 1 : a);
            }
    }
    void line(double x0, double y0, double x1, double y1, double wd, uint32_t c)
    {
        double len = std::hypot(x1 - x0, y1 - y0);
        int n = (int)(len * 2) + 1;
        for (int i = 0; i <= n; i++)
            circle(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, wd / 2, c);
    }
    // a plain rectangle, no edge blending
    void box(int x, int y, int w, int h, uint32_t c)
    {
        for (int py = y; py < y + h; py++)
            for (int px_ = x; px_ < x + w; px_++)
                blend(px_, py, c, 1);
    }
    // text in the Mono face spaced by each letter's ink (TESSERA's shell): a dot between letters, three for a space
    static void glyph_cols(int ch, int &lo, int &hi)
    {
        lo = 5; hi = -1;
        if (ch < 32 || ch > 'z') return;
        const uint8_t *g = MO_FONT[ch - 32];
        for (int row = 0; row < 7; row++)
            for (int col = 0; col < 5; col++)
                if (g[row] >> (4 - col) & 1) { if (col < lo) lo = col; if (col > hi) hi = col; }
    }
    static int ptext_w(const char *t, int s)
    {
        int w = 0;
        for (const char *q = t; *q; q++)
        {
            int lo, hi;
            glyph_cols((unsigned char)*q, lo, hi);
            w += (hi < lo ? 3 : hi - lo + 1) + (q[1] ? 1 : 0);
        }
        return w * s;
    }
    void ptext(int x, int y, const char *t, int s, uint32_t c)   // (x: the left edge)
    {
        for (; *t; t++)
        {
            int ch = (unsigned char)*t, lo, hi;
            glyph_cols(ch, lo, hi);
            if (hi < lo) { x += 4 * s; continue; }
            const uint8_t *g = MO_FONT[ch - 32];
            for (int row = 0; row < 7; row++)
                for (int col = lo; col <= hi; col++)
                    if (g[row] >> (4 - col) & 1)
                        box(x + (col - lo) * s, y + row * s, s, s, c);
            x += (hi - lo + 2) * s;
        }
    }
    void ptext_c(int cx, int y, const char *t, int s, uint32_t c) { ptext(cx - ptext_w(t, s) / 2, y, t, s, c); }
    // text in the Mono face, centred on cx, its top at y; s = pixels per font dot
    static int text_w(const char *t, int s) { return (int)std::strlen(t) * 6 * s - s; }
    void text(int cx, int y, const char *t, int s, uint32_t c)
    {
        int x = cx - text_w(t, s) / 2;
        for (; *t; t++, x += 6 * s)
        {
            int ch = (unsigned char)*t;
            if (ch < 32 || ch > 'z')
                continue;
            const uint8_t *g = MO_FONT[ch - 32];
            for (int row = 0; row < 7; row++)
                for (int col = 0; col < 5; col++)
                    if (g[row] >> (4 - col) & 1)
                        for (int dy = 0; dy < s; dy++)
                            for (int dx = 0; dx < s; dx++)
                                blend(x + col * s + dx, y + row * s + dy, c, 1);
        }
    }
};

// web/sim/index.html: B, EN, ROW1 / ROW2, KNOBS and LAYOUTS.wide
enum { B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC, B_OCTDN, B_OCTUP };
const int PLAY_GREEN = 14;
const int WHITE_K[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
const int BLACK_K[11] = {1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25};
const int BLACK_AFTER[11] = {0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14};
const int SCREEN_X = 292, SCREEN_Y = 44, SCREEN_S = 256;
// the row under the screen (a hover card, a toast): between the screen's edge (its last row SCREEN_Y + SCREEN_S - 1) and
// the dotted line over the keys (KEYBED's top, 332), 2 px clear of each
const int UNDER_Y = SCREEN_Y + SCREEN_S + 2, UNDER_H = 332 - 2 - UNDER_Y;
// EXPANDED: the TRACKS screen beside the FM-1's (its frame as the FM-1's: 8 px round 480 x 240), and KNOB 1..4 and the
// twelve buttons right of it
const int T2_X = 560, T2_Y = SCREEN_Y, T2_W = TESS_TRACKS_W + 16, T2_H = TESS_TRACKS_H + 16, T2_IN = 8;
const int XK_X = 1124, XK_PITCH = 96, XB_X = 1080, XB_STEP = 64, XB_W = 60;   // (60: SCALE, SOUND, SHAPE at full size)
const int XS_X = 1072, XS_STEP = 84, XS_W = 74;   // (EXPANDED's sections: five a row, room round the words)
const int TR_Y = 292, TR_H = 32;   // (under the sections: SAVE, PLAY, REC)
// TALL (Cosmati audit F6): the top as WIDE's left part (the left cluster, the page screen, TRACKS); under them a band:
// KNOB 1..4 at the left with A / MORPH / B under them, the sections at the right; then the keys, shorter
const int TB_Y = 336, TK_Y = TB_Y + 56, TS_Y = TB_Y + 4, TKB_Y = TB_Y + 164, TKB_H = 220, TSN_X = 52, TSN_Y = TB_Y + 120;
// TESSERA's shell: OCT+ over OCT- at the keys' left (Theo 2026-11-24), the keys that much narrower
const int OCT_W = 60, OCT_H = 46, OCT_COL = OCT_W + 16;
// its own buttons past the FM-1's (tess_core.h TESS_BTN_*): bit numbers in PanelInput.buttons
const int BIT_SHIFT = 16, BIT_OCT_DOWN = 17, BIT_OCT_UP = 18, BIT_HELP = 19, SEC_BIT = 21;   // (SEC_BIT + s: TESS_BTN_SECTION(s))
// the sections in the panel's order (Theo 2026-11-27): the notes from the smallest to the largest (HOME first, then
// SCALE GEN SHAPE PIECE), the sound in signal-flow order (SOUND MOD FX MIX SETUP); keys 1-9 and Shift+Left / Right go
// this way too, and the page map's blocks
static const int SEC_ORDER[TESS_SEC_N] = {TESS_SEC_SCALE, TESS_SEC_GEN, TESS_SEC_SHAPE, TESS_SEC_PIECE, TESS_SEC_SOUND,
                                          TESS_SEC_MOD, TESS_SEC_FX, TESS_SEC_MIX, TESS_SEC_SETUP};
static_assert(TESS_BTN_SECTION(0) == 1u << SEC_BIT, "SEC_BIT: the core's TESS_BTN_SECTION");
enum { RW_NONE, RW_PITCH, RW_VEL, RW_PAINT, RW_LENGTH };   // (a drag on NOTES' steps: Panel::roll_way)
}   // namespace

Panel::Panel()
{
    const int K[8][3] = {{105, 100, 24}, {215, 100, 24}, {105, 205, 24}, {215, 205, 24},
                         {610, 100, 22}, {714, 100, 22}, {818, 100, 22}, {922, 100, 22}};
    const char *KN[8] = {"MASTER", "SELECT", "PRESETS", "ALGORITHM", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
    const int ROLE[8] = {-1, 0, 2, 1, 3, 4, 5, 6};
    for (int i = 0; i < 8; i++)
        knobs.push_back({K[i][0], K[i][1], K[i][2], KN[i], ROLE[i], 0});
    knobs[0].angle = -135 + 270.0 * master_now / 1023;
    layout();
}

// the buttons and the files where the shell has them: the FM-1's as the web sim's wide layout; TESSERA's grid a little
// wider (room round the words), its files centred under the keys
void Panel::layout()
{
    const bool n = native(), x = expanded(), t = tall();
    for (int i = 4; i < 8; i++)   // KNOB 1..4: over the buttons (EXPANDED: right of TRACKS; TALL: in the band under it)
    {
        knobs[i].x = t ? TSN_X + 48 + (i - 4) * XK_PITCH : x ? XK_X + (i - 4) * XK_PITCH : 610 + (i - 4) * 104;
        knobs[i].y = t ? TK_Y : 100;
    }
    KEYBED[1] = t ? TKB_Y : 332;
    KEYBED[3] = (t ? TKB_H : 256) - (keys_short ? KEYS_CUT : 0);   // (KEYBED SHORT: the panel shorter by as much)
    // the keys: the FM-1's 27 across the keybed (EXPANDED: wider, the pitch with it)
    kb_w = x ? width() - 2 * KEYBED[0] : KEYBED[2];
    const int x0 = KEYBED[0] + (n ? OCT_COL : 0), y0 = KEYBED[1], h = KEYBED[3];   // (TESSERA's: OCT+ / OCT- at their left)
    if (n) kb_w -= OCT_COL;
    pitch = (kb_w - 24) / 16;
    kw = (int)(pitch * 0.78);
    kh = (int)(h * 0.425);
    sw = kw * 14 / 100 > 3 ? kw * 14 / 100 : 3;
    keys.clear();
    for (int i = 0; i < 16; i++)
        keys.push_back({x0 + 12 + (int)((i + 0.5) * pitch), y0 + h * 3 / 4, WHITE_K[i]});
    for (int j = 0; j < 11; j++)
        keys.push_back({x0 + 12 + (BLACK_AFTER[j] + 1) * pitch, y0 + h / 4, BLACK_K[j]});
    buttons.clear();
    const int R1[6] = {B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO}, R2[6] = {B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC};
    const char *F1[6] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO"}, *F2[6] = {"HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC"};
    const int bx = x ? XB_X : n ? 574 : 582, step = x ? XB_STEP : n ? 66 : 63, bw = x ? XB_W : n ? 60 : 54;
    if (n)   // TESSERA's shell: SHIFT, BACK and OK of their own under the left knobs (OCT-, OCT- held, OCT+ on the FM-1),
    {        // and a third row of the grid, the octave a step down and up (the FM-1's OCT- / OCT+ on Stage)
        buttons.push_back({50, 258, 62, 34, BIT_SHIFT, "SHIFT", nullptr, "CLICK: THE KNOBS' SECOND SET, AGAIN: OFF   KEY: SHIFT"});   // (Theo:
        buttons.push_back({118, 258, 56, 34, B_OCTDN, "BACK", nullptr, "BACK  (THE FM-1'S OCT-)   KEY: ESC"});        // SHIFT, BACK, OK)
        buttons.push_back({180, 258, 50, 34, B_OCTUP, "OK", nullptr, "OK  HOLD: THE PAGE'S SHEET   KEY: ENTER"});
        buttons.push_back({236, 258, 34, 34, BIT_HELP, "?", nullptr, "HELP: TURN A KNOB  (OR RIGHT-CLICK)   KEY: F1"});
        // the sections (Theo 2026-11-26, COSMATI_AUDIT C3a): a button each for what the pages do, the FM-1's eight
        // that shared them gone (tess_core_key_words: the core's sections, TESS_BTN_SECTION); HOME, SAVE, PLAY, REC
        // the FM-1's. Five a row, HOME the tenth, SAVE / PLAY / REC in a slim row under them (EXPANDED and FM-1 size alike); the card: what is behind it and its key (panel.h key)
        // a section's right-click latches the FM-1 button it stands for (the FM-1's held gestures: GLO + a key ..)
        // (Theo 2026-11-27: row 1 the notes, smallest to largest; row 2 the sound, in signal-flow order; SEC_ORDER)
        static const struct { int bit; const char *face, *card; int hold; } SEC[2][5] = {
            {{B_HOME, "HOME", "KEY: 0", -1},
             {SEC_BIT + TESS_SEC_SCALE, "SCALE", "SCALES, SCL, KEY, CHORD   KEY: 1   RIGHT-CLICK: SEL HELD", B_SCL},
             {SEC_BIT + TESS_SEC_GEN, "GEN", "GENERATOR, NOTES, ARP, PATTERN   KEY: 2   RIGHT-CLICK: SEQ HELD", B_SEQ},
             {SEC_BIT + TESS_SEC_SHAPE, "SHAPE", "EVOLVE, FORM, TWEAK, LENGTH, TIMING, ENERGY   KEY: 3   RIGHT-CLICK: ARP HELD", B_ARP},
             {SEC_BIT + TESS_SEC_PIECE, "PIECE", "ENTRIES, CHAIN, PIECE, LANDSCAPE, PATTERNS, SONG   KEY: 4   RIGHT-CLICK: GLO HELD", B_GLO}},
            {{SEC_BIT + TESS_SEC_SOUND, "SOUND", "THE ENGINE'S PAGES, ENVELOPES   KEY: 5   RIGHT-CLICK: EDIT HELD", B_EDIT},
             {SEC_BIT + TESS_SEC_MOD, "MOD", "MODS, MATRIX, LFOS, ORGANIC   KEY: 6   RIGHT-CLICK: LFO HELD", B_LFO},
             {SEC_BIT + TESS_SEC_FX, "FX", "FX 1-3, SENDS   KEY: 7   RIGHT-CLICK: FX HELD", B_FX},
             {SEC_BIT + TESS_SEC_MIX, "MIX", "MIXER, PERF   KEY: 8   RIGHT-CLICK: GLO HELD", B_GLO},
             {SEC_BIT + TESS_SEC_SETUP, "SETUP", "TEMPO, SYSTEM, MIDI IN, MIDI OUT   KEY: 9   RIGHT-CLICK: GLO HELD", B_GLO}}};
        const int sstep = XS_STEP, sw = XS_W, sx = t ? width() - 36 - 4 * sstep - sw : x ? XS_X : 566,
                  sy = t ? TS_Y : 174, ty = t ? TS_Y + TR_Y - 174 : TR_Y;
        for (int r = 0; r < 2; r++)
            for (int i = 0; i < 5; i++)
                buttons.push_back({sx + i * sstep, sy + r * 62, sw, 48, SEC[r][i].bit, SEC[r][i].face, nullptr,
                                   SEC[r][i].card, SEC[r][i].hold});
        // under them a slim row: SAVE, then PLAY and REC at the right (Theo 2026-11-26: the sections given room)
        buttons.push_back({sx, ty, sw, TR_H, B_SAVE, "SAVE", nullptr, "KEY: -"});
        buttons.push_back({sx + 3 * sstep, ty, sw, TR_H, B_PLAY, "PLAY", nullptr,
                           standalone_ ? "KEY: SPACE" : "THE DAW'S TRANSPORT RUNS IT TOO"});
        buttons.push_back({sx + 4 * sstep, ty, sw, TR_H, B_REC, "REC", nullptr, "KEY: ="});
        // (OCT+ over OCT-, at the keys' left, round the keybed's middle; SHORT: slimmer, at its foot, CHORD over them)
        const int oh = keys_short ? 34 : OCT_H, oy = keys_short ? KEYBED[1] + KEYBED[3] - oh - 5 : KEYBED[1] + KEYBED[3] / 2;
        buttons.push_back({KEYBED[0], oy - 5 - oh, OCT_W, oh, BIT_OCT_UP, "OCT+", nullptr, "THE KEYS AN OCTAVE UP   KEY: PAGE UP"});
        buttons.push_back({KEYBED[0], oy + 5, OCT_W, oh, BIT_OCT_DOWN, "OCT-", nullptr, "THE KEYS AN OCTAVE DOWN   KEY: PAGE DOWN"});
    }
    else
    {
        buttons.push_back({60, 258, 90, 34, B_OCTDN, "OCT-", nullptr});
        buttons.push_back({170, 258, 90, 34, B_OCTUP, "OCT+", nullptr});
        for (int i = 0; i < 6; i++)
        {
            buttons.push_back({bx + i * step, 174, bw, 48, R1[i], F1[i], nullptr});
            buttons.push_back({bx + i * step, 174 + 62, bw, 48, R2[i], F2[i], R2[i] == B_PLAY ? "STOP" : nullptr});
        }
    }
    key_words();
    files.clear();
    const int fy = KEYBED[1] + KEYBED[3] + 5;
    if (!n)
    {
        files.push_back({60, fy, 72, 24, FILE_OPEN, "OPEN"});   // (in the shell, under the keys)
        files.push_back({142, fy, 72, 24, FILE_SAVE, "SAVE"});
        files.push_back({224, fy, 72, 24, FILE_MIDI, "MIDI"});
        banks[0] = {316, fy, 52, 24, 0, "1-4"};   // (one switch, two halves)
        banks[1] = {368, fy, 52, 24, 4, "5-8"};
        usb = {tracks_ > 4 ? 430 : 306, fy, 112, 24, 0, "FM-1 USB"};
        return;
    }
    const int total = 3 * 72 + 2 * 10 + (banked() ? 20 + 104 : 0);   // (EXPANDED: no bank switch, TRACKS shows all)
    int fx = width() / 2 - total / 2;
    files.push_back({fx, fy - 1, 72, 26, FILE_OPEN, "OPEN"});
    files.push_back({fx + 82, fy - 1, 72, 26, FILE_SAVE, "SAVE"});
    files.push_back({fx + 164, fy - 1, 72, 26, FILE_MIDI, "MIDI"});
    banks[0] = {fx + 256, fy - 1, 52, 26, 0, "1-4"};
    banks[1] = {fx + 308, fy - 1, 52, 26, 4, "5-8"};
}

// TESSERA's shell shows BACK, OK and SHIFT of its own: the screen says so too (tess_core_key_words); not while an FM-1
// on USB plays the instance (its OCT- / OCT+ as ever)
void Panel::key_words()
{
    const bool words = native() && !(fm1_on && fm1_mine && fm1_live);   // (LOOKING for one: still ours)
    if (words != input.key_words || native() != input.sections)
    {
        input.key_words = words;
        input.sections = native();   // (the section buttons stay while an FM-1 plays it: the footer theirs)
        input.changed = true;
    }
}

void Panel::set_midi(uint32_t count)
{
    if (midi_known && count != midi_count)
        midi_frame = frame + 1;   // (lit from the next frame for a few)
    midi_count = count;
    midi_known = true;
}

void Panel::set_fm1(bool on, bool mine, bool live, const std::string &text)
{
    bool was = fm1_on;
    std::string before = fm1_text;
    fm1_on = on;
    fm1_mine = mine;
    fm1_live = live;
    fm1_text = text;
    key_words();   // (an FM-1 playing it keeps its OCT- / OCT+)
    if (fm1_known && (on ? text != before : was))
        note(on ? text : "FM-1 USB OFF");
    else if (!fm1_known && on)
        note(text);
    fm1_known = true;
}

int Panel::bank_at(int x, int y) const
{
    if (!banked()) return -1;
    for (int i = 0; i < 2; i++)
        if (x >= banks[i].x && x < banks[i].x + banks[i].w && y >= banks[i].y && y < banks[i].y + banks[i].h)
            return i;
    return -1;
}

void Panel::note(const std::string &text)
{
    note_text.clear();
    for (char ch : text)   // (the Mono face: capitals)
        note_text += ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : ch;
    note_frames = NOTE_FRAMES;
}

void Panel::draw(uint32_t *px, const tess_view_t &v, const tess_tracks_t *t2)
{
    for (int k = 0; k < TESS_KEYS; k++)   // (the keys' jobs on the page: their labels and hover cards)
    {
        std::memcpy(key_short[k], v.key_short[k], sizeof key_short[k]);
        std::memcpy(key_long[k], v.key_long[k], sizeof key_long[k]);
        key_short[k][sizeof key_short[k] - 1] = key_long[k][sizeof key_long[k] - 1] = 0;
    }
    zones.assign(v.zones, v.zones + (v.zone_count < (uint32_t)TESS_ZONES ? v.zone_count : (uint32_t)TESS_ZONES));
    locked = v.locked, dice_back = v.dice_back != 0;
    pat_now = v.pattern, pat_next = v.pattern_next, pat_playing = v.playing != 0;
    std::memcpy(map_n, v.map_n, sizeof map_n);
    std::memcpy(map_name, v.map_name, sizeof map_name);
    map_sec = v.map_sec, map_at = v.map_at;
    if (map_open && !map_has()) map_open = false;   // (the sections gone: an FM-1 shell)
    lit_seen = v.lit_buttons;
    if (expanded() && t2 && t2->w == TESS_TRACKS_W)
        zones2.assign(t2->zones, t2->zones + (t2->zone_count < (uint32_t)TESS_TRACKS_ZONES ? t2->zone_count
                                                                                          : (uint32_t)TESS_TRACKS_ZONES));
    else
        zones2.clear();
    draw_body(px, v, t2);
    overlay_inks(v);
    if (locked)   // LOCKed values: a padlock at each one's top right, on the screen (Cosmati audit G6)
    {
        static const char *const LOCK[8] = {"..###..", ".#...#.", ".#...#.", "#######", "###.###", "###.###", "#######",
                                            "#######"};
        const int ox = SCREEN_X + SCREEN_S / 32, oy = SCREEN_Y + SCREEN_S / 32, w = width();
        for (size_t i = 0; i < zones.size() && i < 64; i++)
            if (locked >> i & 1u)
                for (int r = 0; r < 8; r++)
                    for (int c = 0; c < 7; c++)
                        if (LOCK[r][c] == '#')
                        {
                            int x = ox + zones[i].x + zones[i].w - 9 + c, y = oy + zones[i].y + 2 + r;
                            if (x >= 0 && x < w && y >= 0 && y < height()) px[y * w + x] = ink_edge;
                        }
    }
    if (!find_pending.empty())   // (J6's FIND: into the browser's FIND once its count is on the screen; a second at most)
    {
        for (const tess_zone_t &z : zones)
            if (z.kind == TESS_ZONE_CELL && !std::strcmp(z.name, "FIND"))
            {
                PanelInput::Typed t{z, {}};
                std::snprintf(t.text, sizeof t.text, "%s", find_pending.c_str());
                input.typed.push_back(t);
                input.changed = true;
                find_pending.clear();
                break;
            }
        if (!find_pending.empty() && ++find_wait > 60) find_pending.clear();
    }
    if (pal_open)   // the command palette over everything
    {
        draw_pal(px);
        return;
    }
    if (smp_open)   // the SAMPLES browser over everything
    {
        draw_samples(px);
        return;
    }
    if (map_open)   // the page map over everything
    {
        draw_map(px);
        return;
    }
    if (props_on)   // a track's properties card over everything
    {
        draw_props(px);
        return;
    }
    if (entry_on && zone_like(entry_zone) < 0) entry_on = false;   // (its value gone from the screen: the box too)
    if (ctx_kind == CTX_VALUE && zone_like(ctx_zone) < 0) ctx_kind = 0;
    if (ctx_kind)
    {
        ctx_draw(px);
        return;
    }
    if (drop_on)   // a word value's list (J11): shut when its value leaves the screen; the one it has follows the value
    {
        int zi = zone_like(drop_zone);
        if (zi < 0 || entry_on)
            drop_on = false;
        else
        {
            drop_zone = zones[zi];
            for (size_t i = 0; i < drop_word.size(); i++)
                if (drop_word[i] == drop_zone.value) drop_cur = (int)i;
            drop_draw(px);
            return;
        }
    }
    if ((drag == SOUND || drag == CORD) && sound_live)
    {
        sound_draw(px);
        return;
    }
    if (!entry_on)
    {
        draw_hover(px);
        return;
    }
    // a value's box: under the screen, centred on the value, its name, the text typed and a cursor, what the keys do
    Canvas c{px, width(), height()};
    const uint32_t YEL = ink_hot, WORD = ink_word, BLACK = ink_card, EDGE = ink_edge, DIM = ink_dim;
    const tess_zone_t &z = entry_zone;
    std::string name = z.name, typed = entry_text;
    for (auto &ch : name) ch = ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : ch;
    const char *hint = entry_find ? "ENTER: KEEP   ESC: CLEAR" : "ENTER: SET   ESC: NOT";
    int nw = Canvas::ptext_w(name.c_str(), 2), tw = typed.empty() ? 0 : Canvas::ptext_w(typed.c_str(), 3) + 3 + 2,
        hw = Canvas::ptext_w(hint, 2);
    tw += 2;   // (the caret)
    int w = nw + 14 + (tw > 120 ? tw : 120) + 12 + 14 + hw + 20, h = 34;
    int ox = SCREEN_X + SCREEN_S / 32, x = ox + z.x + z.w / 2 - w / 2, y = SCREEN_Y + SCREEN_S + 3;
    if (x < 8) x = 8;
    if (x + w > width() - 8) x = width() - 8 - w;
    {   // (the value boxed, two pixels)
        int zx = ox + z.x, zy = SCREEN_Y + SCREEN_S / 32 + z.y;
        c.box(zx, zy, z.w, 2, EDGE), c.box(zx, zy + z.h - 2, z.w, 2, EDGE);
        c.box(zx, zy, 2, z.h, EDGE), c.box(zx + z.w - 2, zy, 2, z.h, EDGE);
    }
    c.box(x, y, w, h, BLACK);
    c.box(x, y, w, 2, YEL), c.box(x, y + h - 2, w, 2, YEL);
    c.box(x, y, 2, h, YEL), c.box(x + w - 2, y, 2, h, YEL);
    c.ptext(x + 10, y + 11, name.c_str(), 2, WORD);
    {   // (J13) the text in an inset field: a dark well with a 1 px DIM edge, 6 px in round the text, a 2 px caret after
        const int fx = x + 10 + nw + 8, fy = y + 4, fw = (tw > 120 ? tw : 120) + 12, fh = h - 8;
        c.box(fx, fy, fw, fh, BLACK);
        c.box(fx, fy, fw, 1, DIM), c.box(fx, fy + fh - 1, fw, 1, DIM), c.box(fx, fy, 1, fh, DIM), c.box(fx + fw - 1, fy, 1, fh, DIM);
        if (!typed.empty()) c.ptext(fx + 6, y + 7, typed.c_str(), 3, YEL);
        c.box(fx + 6 + tw - 2, y + 7, 2, 21, YEL);   // (3 px of black after the text, as the palette's line)
    }
    c.ptext(x + w - 10 - hw, y + 11, hint, 2, WORD);
}

// a browser's sound dragged: its name in a box under the mouse; the TRACKS row under it framed (let go there: loaded)
void Panel::sound_draw(uint32_t *px)
{
    Canvas c{px, width(), height()};
    const uint32_t YEL = ink_hot, WORD = ink_word, BLACK = ink_card, EDGE = ink_edge;
    if (drag == CORD)   // a MATRIX cell: the target cell framed, "T1 > T3" by the mouse
    {
        const int ox = SCREEN_X + SCREEN_S / 32, oy = SCREEN_Y + SCREEN_S / 32;
        int zi = zone_at(last_x, last_y);
        bool on = zi >= 0 && zones[zi].kind == TESS_ZONE_CELL && zones[zi].name[0] == 'T' && zones[zi].name[2] == '>' &&
                  std::strcmp(zones[zi].name, drag_zone.name);
        char t[24];
        std::snprintf(t, sizeof t, "MOD T%c > %s", drag_zone.name[1], on ? zones[zi].name + 3 : "?");
        for (int k = 0; k < 2; k++)   // (from: the cell pressed; to: the one under the mouse)
        {
            const tess_zone_t *z = k ? (on ? &zones[zi] : nullptr) : &drag_zone;
            if (!z) continue;
            int zx = ox + z->x, zy = oy + z->y;
            c.box(zx, zy, z->w, 2, EDGE), c.box(zx, zy + z->h - 2, z->w, 2, EDGE);
            c.box(zx, zy, 2, z->h, EDGE), c.box(zx + z->w - 2, zy, 2, z->h, EDGE);
        }
        int w = Canvas::ptext_w(t, 2) + 20, h = 26, x = last_x + 14, y = last_y + 10;
        if (x + w > width() - 4) x = width() - 4 - w;
        c.box(x, y, w, h, BLACK);
        c.box(x, y, w, 2, YEL), c.box(x, y + h - 2, w, 2, YEL);
        c.box(x, y, 2, h, YEL), c.box(x + w - 2, y, 2, h, YEL);
        c.ptext(x + 10, y + 7, t, 2, on ? YEL : WORD);
        return;
    }
    int z2 = zone2_at(last_x, last_y);
    bool on = z2 >= 0 && zones2[z2].kind == TESS_ZONE_TRACK && zones2[z2].row >= 0;
    if (on)
    {
        const tess_zone_t &z = zones2[z2];
        int zx = T2_X + T2_IN + z.x, zy = T2_Y + T2_IN + z.y;
        c.box(zx, zy, z.w, 2, EDGE), c.box(zx, zy + z.h - 2, z.w, 2, EDGE);
        c.box(zx, zy, 2, z.h, EDGE), c.box(zx + z.w - 2, zy, 2, z.h, EDGE);
    }
    std::string name = drag_zone.value[0] ? drag_zone.value : "SOUND";
    char row[24] = "";
    if (on) std::snprintf(row, sizeof row, "  > T%d", zones2[z2].row + 1);
    int nw = Canvas::ptext_w(name.c_str(), 2), rw = row[0] ? Canvas::ptext_w(row, 2) : 0, w = nw + rw + 20, h = 26;
    int x = last_x + 14, y = last_y + 10;
    if (x + w > width() - 4) x = width() - 4 - w;
    if (y + h > height() - 4) y = last_y - 10 - h;
    c.box(x, y, w, h, BLACK);
    c.box(x, y, w, 2, YEL), c.box(x, y + h - 2, w, 2, YEL);
    c.box(x, y, 2, h, YEL), c.box(x + w - 2, y, 2, h, YEL);
    c.ptext(x + 10, y + 7, name.c_str(), 2, YEL);
    if (row[0]) c.ptext(x + 10 + nw, y + 7, row, 2, WORD);
}

void Panel::draw_body(uint32_t *px, const tess_view_t &v, const tess_tracks_t *t2)
{
    Canvas c{px, width(), height()};
    const Shell &sh = SHELLS[shell_];
    const uint32_t BODY = sh.body, TRAY = sh.tray, BTN = sh.btn, EDGE = sh.edge, BTN_INK = sh.btn_ink, SLIT = sh.slit,
                   LABEL = sh.label, LIT_INK = sh.lit_ink ? sh.lit_ink : sh.btn_ink, LIT = sh.lit ? sh.lit : 0xFFF6F6F6,
                   REC = sh.rec ? sh.rec : 0xFFC62A22;
    master_now = (int)v.master;
    if (master_mine >= 0 && !(drag == KNOB && knobs[drag_i].role < 0) && frame - master_mine_at > 15)
        master_mine = -1;   // (let go half a second ago: the view has it, or the DAW moved it since)
    knobs[0].angle = -135 + 270.0 * (master_mine >= 0 ? master_mine : master_now) / 1023;
    static const double kPi = 3.14159265358979;
    // the breathing LEDs: dark .. lit and back in ~1.13 s (fm1_led_breath)
    double breath = 0.5 - 0.5 * std::cos(2 * kPi * (frame++ / 30.0) / 1.13);
    if (ink_pending < 0 || (int)v.ink == ink_pending)   // (a pick stays ringed until the view has it)
    {
        ink_now = (int)v.ink;
        ink_pending = -1;
    }
    typing_ = v.typing != 0;
    closable_ = v.closable != 0;
    sheet_ = v.sheet != 0;
    view_hover = v.hover;
    view_help.assign(v.hover_help, strnlen(v.hover_help, sizeof v.hover_help));
    track_now = (int)v.track;
    if (native())
    {
        draw_native(px, v, breath, t2);
        return;
    }
    for (int i = 0; i < W * H; i++)
        px[i] = 0xFF101011;
    c.rrect(4, 4, W - 8, H - 8, 40, BODY);
    c.rrect(50, 250, 220, 50, 14, TRAY);
    c.rrect(568, 160, 400, 140, 14, TRAY);

    // the screen, 1:1 inside its bezel
    c.rrect(SCREEN_X, SCREEN_Y, SCREEN_S, SCREEN_S, 18, BEZEL);
    const int inset = SCREEN_S / 32;
    for (int y = 0; y < TESS_SCREEN; y++)
        for (int x = 0; x < TESS_SCREEN; x++)
        {
            uint16_t p = v.screen[y * TESS_SCREEN + x];
            uint32_t r = (p >> 11 & 31) * 255 / 31, g = (p >> 5 & 63) * 255 / 63, b = (p & 31) * 255 / 31;
            px[(SCREEN_Y + inset + y) * W + SCREEN_X + inset + x] = 0xFF000000u | r << 16 | g << 8 | b;
        }

    // knobs: MASTER shows its position; the encoders turn freely (a mark per detent, 20 a turn)
    for (auto &k : knobs)
    {
        c.circle(k.x, k.y, k.r + 5, WELL);
        c.circle(k.x, k.y, k.r, KEDGE);
        c.circle(k.x, k.y, k.r - 2, PART);
        double a = (k.angle - 90) * kPi / 180;
        c.line(k.x + std::cos(a) * (k.r - 14), k.y + std::sin(a) * (k.r - 14), k.x + std::cos(a) * (k.r - 5),
               k.y + std::sin(a) * (k.r - 5), 3, LABEL);
        c.text(k.x, k.y - k.r - 24, k.name, 2, LABEL);
    }

    // buttons: lit, PLAY green, dim (what is there), breathing (what can be pressed)
    uint32_t held = input.buttons;
    for (auto &b : buttons)
    {
        uint32_t bit = 1u << b.bit;
        bool green = b.bit == B_PLAY && (v.lit_buttons >> PLAY_GREEN & 1);
        uint32_t fill = BTN, ink = b.bit == B_REC ? REC : BTN_INK;
        if (green) { fill = GREEN; ink = GREEN_INK; }
        else if (v.lit_buttons & bit) { fill = LIT; ink = b.bit == B_REC ? REC : LIT_INK; }
        else if (v.breath_buttons & bit) fill = mix(BTN, LIT, 0.75 * breath);
        else if (v.dim_buttons & bit) fill = mix(BTN, LIT, 0.2);
        int dy = held & bit ? 1 : 0;
        c.rrect(b.x, b.y + dy, b.w, b.h, 8, EDGE);
        c.rrect(b.x + 1.5, b.y + 1.5 + dy, b.w - 3, b.h - 3, 7, fill);
        int s = Canvas::text_w(b.face, 2) <= b.w - 8 ? 2 : 1;
        if (b.sub)
        {
            c.text(b.x + b.w / 2, b.y + b.h / 2 - 13 + dy, b.face, s, ink);
            c.text(b.x + b.w / 2, b.y + b.h / 2 + 4 + dy, b.sub, 1, ink);
        }
        else
            c.text(b.x + b.w / 2, b.y + b.h / 2 - 7 * s / 2 + dy, b.face, s, ink);
    }

    // the keys: pills with a slit that lights
    c.rrect(KEYBED[0], KEYBED[1], KEYBED[2], KEYBED[3], 18, TRAY);
    for (auto &k : keys)
    {
        uint32_t bit = 1u << k.k;
        int y = k.cy - kh / 2, dy = input.keys & bit ? 1 : 0;
        c.rrect(k.cx - kw / 2.0 - 1, y - 1 + dy, kw + 2, kh + 2, kw / 2.0 + 1, EDGE);
        c.rrect(k.cx - kw / 2.0, y + dy, kw, kh, kw / 2.0, BTN);
        uint32_t s = SLIT;
        if (v.lit_keys & bit) s = 0xFFFFFFFF;
        else if (v.breath_keys & bit) s = mix(SLIT, 0xFFFFFFFF, 0.74 * breath);
        else if (v.dim_keys & bit) s = mix(SLIT, 0xFFFFFFFF, 0.08);
        c.rrect(k.cx - sw / 2.0, y + kw * 0.4 + dy, sw, kh - kw * 0.8, sw / 2.0, s);
    }
    draw_key_labels(px, mix(TRAY, LABEL, 0.55));   // (smaller and dimmer than TESSERA's: the device has none)

    // the project files: OPEN, SAVE, and what the last one did
    for (size_t i = 0; i < files.size(); i++)
    {
        const FileButton &f = files[i];
        int dy = file_held == (int)i ? 1 : 0;
        c.rrect(f.x, f.y + dy, f.w, f.h, 6, EDGE);
        c.rrect(f.x + 1.5, f.y + 1.5 + dy, f.w - 3, f.h - 3, 5, BTN);
        c.text(f.x + f.w / 2, f.y + f.h / 2 - 7 + dy, f.face, 2, BTN_INK);
    }
    // the bank switch (8 tracks): the half of the selected track's bank lit
    if (banked())
    {
        const FileButton &a = banks[0];
        c.rrect(a.x, a.y, banks[1].x + banks[1].w - a.x, a.h, 6, EDGE);
        for (int i = 0; i < 2; i++)
        {
            const FileButton &b = banks[i];
            bool lit = (track_now & 4) == b.action;
            int dy = bank_held == i ? 1 : 0;
            c.rrect(b.x + 1.5, b.y + 1.5 + dy, b.w - 3, b.h - 3, 5, lit ? LIT : BTN);
            c.text(b.x + b.w / 2, b.y + b.h / 2 - 7 + dy, b.face, 2, lit ? LIT_INK : BTN_INK);
        }
    }
    {   // FM-1 USB: lit while this instance listens to an FM-1 on USB
        const FileButton &u = usb;
        bool lit = fm1_on && fm1_mine;
        int dy = file_held == 100 ? 1 : 0;
        c.rrect(u.x, u.y + dy, u.w, u.h, 6, EDGE);
        c.rrect(u.x + 1.5, u.y + 1.5 + dy, u.w - 3, u.h - 3, 5, lit ? LIT : BTN);
        c.text(u.x + u.w / 2, u.y + u.h / 2 - 7 + dy, u.face, 2, lit ? LIT_INK : BTN_INK);
    }
    if (note_frames > 0)
    {
        note_frames--;
        const FileButton &last = usb;
        int x = last.x + last.w + 16, sx, sy;
        swatch_xy(0, sx, sy);
        std::string t = note_text;   // (cut short before the shells' swatches)
        while (!t.empty() && x + Canvas::text_w(t.c_str(), 2) > sx - SWATCH_R - 12)
            t.pop_back();
        c.text(x + Canvas::text_w(t.c_str(), 2) / 2, last.y + last.h / 2 - 7, t.c_str(), 2, LABEL);
    }

    // the shells: a swatch each (its body round its buttons), the one shown ringed; its name while the mouse is on it
    for (int i = 0; i < NSWATCH; i++)
    {
        int x, y;
        swatch_xy(i, x, y);
        if (i == shell_ || i == shell_hover)
            c.circle(x, y, SWATCH_R + 3, i == shell_ ? LABEL : mix(BODY, LABEL, 0.4));
        c.circle(x, y, SWATCH_R + 1, BODY);
        c.circle(x, y, SWATCH_R, SHELLS[i].body);
        c.circle(x, y, SWATCH_R * 0.5, SHELLS[i].btn);
    }
    {   // TESSERA's own swatch set apart from the FM-1's eight by a line
        int x0, x1, y;
        swatch_xy(0, x0, y);
        swatch_xy(1, x1, y);
        int lx = (x0 + SWATCH_R + x1 - SWATCH_R) / 2;
        c.rrect(lx, y - SWATCH_R, 1, 2 * SWATCH_R, 0, mix(BODY, LABEL, 0.5));
    }
    int sx, sy;
    swatch_xy(0, sx, sy);
    const char *what = shell_hover >= 0 ? SHELLS[shell_hover].name : note_frames > 0 ? "" : "SHELL";   // (a note there)
    c.text(sx - SWATCH_R - 14 - Canvas::text_w(what, 2) / 2, sy - 7, what, 2, LABEL);

    // the screen's inks: a swatch each (its ink on the screen's black), the one shown ringed; its name while the mouse
    // is on it
    for (int i = 0; i < (int)inks.size(); i++)
    {
        int x, y;
        ink_xy(i, x, y);
        if (i == ink_now || i == ink_hover)
            c.circle(x, y, INK_R + 3, i == ink_now ? LABEL : mix(BODY, LABEL, 0.4));
        c.circle(x, y, INK_R + 1, BODY);
        c.circle(x, y, INK_R, 0xFF000000);
        const uint32_t *k = inks[i].rgb;
        uint32_t q[4] = {0xFF000000u | k[0], 0xFF000000u | k[1], 0xFF000000u | k[2], 0xFF000000u | k[3]};
        if (k[0] == k[1] && k[0] == k[2] && k[0] == k[3])
            c.circle(x, y, INK_R * 0.55, q[0]);
        else
            c.quad(x, y, INK_R * 0.6, q);
    }
    if (!inks.empty())
    {
        int ix, iy;
        ink_xy(0, ix, iy);
        const char *name = ink_hover >= 0 ? inks[ink_hover].name.c_str() : "INK";
        c.text(ix - INK_R - 12 - Canvas::text_w(name, 2) / 2, iy - 7, name, 2, LABEL);
    }
}

// ---- the shells

int Panel::shell_count() { return NSHELLS; }
bool Panel::shell_native(int i) { return i == 0 || i == NSHELLS - 1; }
const char *Panel::shell_id(int i) { return i >= 0 && i < NSHELLS ? SHELLS[i].id : ""; }
const char *Panel::shell_ink(int i) { return i >= 0 && i < NSHELLS ? SHELLS[i].ink : ""; }
int Panel::shell_by_id(const std::string &id)
{
    for (int i = 0; i < NSHELLS; i++)
        if (id == SHELLS[i].id)
            return i;
    return -1;
}
void Panel::set_shell(int i)
{
    if (i >= 0 && i < NSHELLS)
    {
        shell_ = i;
        layout();
        menu_open = false;
    }
}
// swatch i's centre: a row under the keys, at the right, as OPEN and SAVE are at the left
void Panel::swatch_xy(int i, int &x, int &y) const
{
    x = KEYBED[0] + KEYBED[2] - SWATCH_R - 2 - (NSWATCH - 1 - i) * (2 * SWATCH_R + 10) - (i == 0 ? SHELL_GAP : 0);
    y = KEYBED[1] + KEYBED[3] + 5 + 12;
}
// ink i's centre: a row between the buttons and the keys, at the right
void Panel::ink_xy(int i, int &x, int &y) const
{
    x = 568 + 400 - INK_R - 6 - ((int)inks.size() - 1 - i) * (2 * INK_R + 6);
    y = (300 + KEYBED[1]) / 2;
}
int Panel::ink_at(int x, int y) const
{
    if (native()) return -1;   // (TESSERA's shell: in its menu)
    for (int i = 0; i < (int)inks.size(); i++)
    {
        int ix, iy;
        ink_xy(i, ix, iy);
        if (std::hypot(x - ix, y - iy) <= INK_R + 3)
            return i;
    }
    return -1;
}
int Panel::swatch_at(int x, int y) const
{
    if (native()) return -1;
    for (int i = 0; i < NSWATCH; i++)
    {
        int sx, sy;
        swatch_xy(i, sx, sy);
        if (std::hypot(x - sx, y - sy) <= SWATCH_R + 4)
            return i;
    }
    return -1;
}

// ---- the mouse

int Panel::knob_at(int x, int y) const
{
    for (size_t i = 0; i < knobs.size(); i++)
        if (std::hypot(x - knobs[i].x, y - knobs[i].y) <= knobs[i].r + 12)
            return (int)i;
    return -1;
}
int Panel::button_at(int x, int y) const
{
    for (size_t i = 0; i < buttons.size(); i++)
        if (x >= buttons[i].x && x < buttons[i].x + buttons[i].w && y >= buttons[i].y && y < buttons[i].y + buttons[i].h)
            return (int)i;
    return -1;
}
int Panel::key_at(int x, int y) const
{
    for (size_t i = 0; i < keys.size(); i++)   // each key's target: its pitch wide, about half the bed tall
        if (std::abs(x - keys[i].cx) <= pitch / 2 && std::abs(y - keys[i].cy) <= KEYBED[3] * 24 / 100)
            return (int)i;
    return -1;
}

void Panel::merge_held()
{
    input.keys = mouse_keys | kbd_keys | latch_keys;
    input.buttons = mouse_buttons | kbd_buttons | latch_buttons;
    input.changed = true;
}

// web/sim/index.html KEYMAP: F3..A#4 on the Z (white) and A (black) rows, B4..G5 on Q..O in semitones, the twelve
// buttons on the number row in the panel's order, [ ] OCT
bool Panel::text(uint32_t ch)
{
    if (smp_open && ch)   // the SAMPLES browser (samples 5): its line FINDs; Enter does the lit row, Esc shuts it,
    {                     // Backspace with nothing typed: up a level
        if (ch == TESS_TEXT_OK) smp_go(smp_sel);
        else if (ch == TESS_TEXT_CANCEL) smp_close();
        else if (ch == TESS_TEXT_BACK || ch == TESS_TEXT_DELETE)
        {
            if (!smp_text.empty()) smp_text.pop_back(), smp_sel = smp_top = 0, smp_list();
            else if (!smp_dir.empty()) smp_go(0);
        }
        else if (ch >= 32 && ch < 127 && smp_text.size() < 24)
            smp_text += (char)std::toupper((int)ch), smp_sel = smp_top = 0, smp_heard = -1, smp_list();
        input.changed = true;
        return true;
    }
    if (pal_open && ch)   // the command palette (J6): its line; Enter does the lit row, Esc shuts it
    {
        if (ch == TESS_TEXT_OK) pal_go(pal_sel);
        else if (ch == TESS_TEXT_CANCEL) pal_open = false;
        else if (ch == TESS_TEXT_BACK || ch == TESS_TEXT_DELETE) { if (!pal_text.empty()) pal_text.pop_back(), pal_filter(); }
        else if (ch >= 32 && ch < 127 && pal_text.size() < 24) pal_text += (char)std::toupper((int)ch), pal_filter();
        input.changed = true;
        return true;
    }
    if (entry_on && ch)   // a value's box (Ctrl / Cmd-click): every character its, Enter sets it, Esc not
    {
        if (entry_find)   // FIND: the list follows each key; Enter keeps it, Esc clears it
        {
            if (ch == TESS_TEXT_OK) entry_on = false;
            else if (ch == TESS_TEXT_CANCEL) entry_text.clear(), entry_on = false;
            else if (ch == TESS_TEXT_BACK || ch == TESS_TEXT_DELETE) { if (!entry_text.empty()) entry_text.pop_back(); }
            else if (ch >= 32 && ch < 127 && entry_text.size() < 14) entry_text += (char)ch;
            PanelInput::Typed t{entry_zone, {}};
            std::snprintf(t.text, sizeof t.text, "%s", entry_text.c_str());
            input.typed.push_back(t);
            input.changed = true;
            return true;
        }
        if (ch == TESS_TEXT_OK)
        {
            PanelInput::Typed t{entry_zone, {}};
            std::snprintf(t.text, sizeof t.text, "%s", entry_text.c_str());
            if (!entry_text.empty()) input.typed.push_back(t);
            entry_on = false;
        }
        else if (ch == TESS_TEXT_CANCEL) entry_on = false;
        else if (ch == TESS_TEXT_BACK || ch == TESS_TEXT_DELETE) { if (!entry_text.empty()) entry_text.pop_back(); }
        else if (ch >= 32 && ch < 127 && entry_text.size() < 20) entry_text += (char)ch;
        input.changed = true;
        return true;
    }
    if (!typing_ || !keys_on_ || menu_open || !ch) return false;
    input.text.push_back(ch);
    input.changed = true;
    return true;
}

bool Panel::key(int code, bool down)
{
    static const int WHITE_SC[10] = {0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35};   // Z X C V B N M , . /
    static const int BLACK_SC[8][2] = {{0x1F, 1}, {0x20, 3}, {0x21, 5}, {0x23, 8}, {0x24, 10}, {0x26, 13}, {0x27, 15}, {0x28, 17}};
    static const int TOP_SC[9] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18};             // Q W E R T Y U I O
    static const int BTN_SC[12] = {0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D};   // 1 .. 0 - =
    static const int BTN_BIT[12] = {B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_HOME, B_SAVE, B_ARP, B_SEQ, B_PLAY, B_REC};
    int k = -1, b = -1;
    if (code == 0x2A || code == 0x36) shift_held_ = down;   // (Shift: the arrows' other jobs, G12)
    for (int i = 0; i < 10; i++) if (code == WHITE_SC[i]) k = WHITE_K[i];
    for (int i = 0; i < 8; i++) if (code == BLACK_SC[i][0]) k = BLACK_SC[i][1];
    for (int i = 0; i < 9; i++) if (code == TOP_SC[i]) k = 18 + i;
    for (int i = 0; i < 12; i++) if (code == BTN_SC[i]) b = BTN_BIT[i];
    if (native())   // (TESSERA's shell: 1-9 the sections, 0 HOME, - SAVE, = REC)
    {
        static const int SEC_KEY[12] = {SEC_BIT + SEC_ORDER[0], SEC_BIT + SEC_ORDER[1], SEC_BIT + SEC_ORDER[2],
                                        SEC_BIT + SEC_ORDER[3], SEC_BIT + SEC_ORDER[4], SEC_BIT + SEC_ORDER[5],
                                        SEC_BIT + SEC_ORDER[6], SEC_BIT + SEC_ORDER[7], SEC_BIT + SEC_ORDER[8], B_HOME,
                                        B_SAVE, B_REC};   // (1-9 in the panel's order, SEC_ORDER)
        for (int i = 0; i < 12; i++) if (code == BTN_SC[i]) b = SEC_KEY[i];
    }
    if (drop_on && (code == 0x01 || code == 0x1C || code == KEY_UP || code == KEY_DOWN || code == KEY_LEFT ||
                    code == KEY_RIGHT))   // a word value's list: Up / Down a word, Left / Right a column, Enter sets
    {                                     // the word, Esc shuts it
        if (!down) return false;
        const int n = (int)drop_word.size();
        int s = drop_sel;
        if (code == 0x01) drop_on = click_known = false;
        else if (code == 0x1C) drop_pick(drop_sel);
        else if (code == KEY_UP) s = s > 0 ? s - 1 : 0;
        else if (code == KEY_DOWN) s = s < n - 1 ? s + 1 : n - 1;
        else if (code == KEY_LEFT) s = s >= drop_rn ? s - drop_rn : s;
        else s = s + drop_rn < n ? s + drop_rn : s;
        drop_sel = s;
        return true;
    }
    if (pal_open && (code == 0x01 || code == 0x1C || code == KEY_UP || code == KEY_DOWN || code == KEY_PGUP ||
                     code == KEY_PGDN))   // the command palette (J6): Up / Down a row (Page: ten), Enter does it, Esc
    {                                     // shuts it
        if (!down) return true;
        const int n = (int)pal_hit.size();
        if (code == 0x01) pal_open = false;
        else if (code == 0x1C) pal_go(pal_sel);
        else if (n)
        {
            int s = pal_sel + (code == KEY_UP ? -1 : code == KEY_DOWN ? 1 : code == KEY_PGUP ? -10 : 10);
            pal_sel = s < 0 ? 0 : s >= n ? n - 1 : s;
        }
        input.changed = true;
        return true;
    }
    if (pal_open) return true;   // (the palette open: no key plays)
    if (smp_open && (code == 0x01 || code == 0x1C || code == KEY_UP || code == KEY_DOWN || code == KEY_PGUP ||
                     code == KEY_PGDN || code == KEY_LEFT || code == KEY_RIGHT))   // the SAMPLES browser: Up / Down a
    {                                                                              // row, heard; Left up, Right in
        if (!down) return true;
        if (code == 0x01) smp_close();
        else if (code == 0x1C) smp_go(smp_sel);
        else if (code == KEY_LEFT) { if (!smp_dir.empty() && smp_text.empty()) smp_go(0); }
        else if (code == KEY_RIGHT) { if (smp_sel < (int)smp_rows.size() && smp_rows[(size_t)smp_sel].what == SR_KIT) smp_go(smp_sel); }
        else smp_lit(smp_sel + (code == KEY_UP ? -1 : code == KEY_DOWN ? 1 : code == KEY_PGUP ? -10 : 10), true);
        input.changed = true;
        return true;
    }
    if (smp_open) return true;   // (the browser open: no key plays)
    if (code == 0x01 && map_open)    // Esc: the page map shut
    {
        if (down) map_open = false;
        return false;
    }
    if (map_open && (code == KEY_UP || code == KEY_DOWN || code == KEY_LEFT || code == KEY_RIGHT || code == 0x1C ||
                     code == 0x32))   // the page map's own keys (G11 x G12): the arrows a page, Enter there, M shut
    {
        if (!down) return true;
        if (code == 0x1C) map_go(map_hover);
        else if (code == 0x32) map_go(-1);
        else map_step(code == KEY_LEFT ? -1 : code == KEY_RIGHT ? 1 : 0, code == KEY_UP ? -1 : code == KEY_DOWN ? 1 : 0);
        return true;
    }
    if (props_on)   // the properties card: Up / Down a row, Left / Right its value (on ADVANCED: the fold), Enter OK,
    {               // Esc CANCEL; no other key plays while it is open
        if (!down) return true;
        const int n = (int)props_vis.size();
        if (code == 0x01) props_close(false);
        else if (code == 0x1C) props_close(true);
        else if (code == KEY_UP) props_sel = props_sel > 0 ? props_sel - 1 : 0;
        else if (code == KEY_DOWN) props_sel = props_sel < n - 1 ? props_sel + 1 : n - 1;
        else if (code == KEY_LEFT || code == KEY_RIGHT)
        {
            if (props_sel >= 0 && props_sel < n && props_vis[(size_t)props_sel] < 0) props_adv = code == KEY_RIGHT, props_layout();
            else props_step(code == KEY_RIGHT ? 1 : -1);
        }
        input.changed = true;
        return true;
    }
    if (code == 0x01 && ctx_kind)    // Esc: a right-click's menu shut
    {
        if (down) ctx_kind = 0;
        return false;
    }
    if (ctx_kind)   // (J5) a right-click's menu: Up / Down light a row it can do, Enter does it, a row's letter does that
    {               // row; any other key: the menu keeps it (nothing plays while it is open)
        static const char LETTER_SC[] = "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0QWERTYUIOP\0\0\0\0ASDFGHJKL\0\0\0\0\0ZXCVBNM";
        if (!down) return true;
        const int n = (int)ctx_row.size();
        if (code == KEY_UP || code == KEY_DOWN)
        {
            const int d = code == KEY_UP ? -1 : 1;
            int r = ctx_hover < 0 ? (d > 0 ? -1 : n) : ctx_hover;
            for (int i = r + d; i >= 0 && i < n; i += d)
                if (ctx_row_on(i)) { ctx_hover = i; break; }
        }
        else if (code == 0x1C)
        {
            if (ctx_row_on(ctx_hover)) ctx_do(ctx_hover), ctx_kind = 0;
        }
        else if (code > 0 && code < (int)sizeof LETTER_SC - 1 && LETTER_SC[code])
        {
            for (int r = 0; r < n; r++)
                if (ctx_hot[r] >= 0 && ctx_row[r][(size_t)ctx_hot[r]] == LETTER_SC[code])
                {
                    if (ctx_row_on(r)) ctx_do(r), ctx_kind = 0;
                    break;
                }
        }
        input.changed = true;
        return true;
    }
    if (code == 0x01 && menu_open)   // Esc: the menu shut
    {
        if (down) menu_open = false;
        return false;
    }
    if (code == 0x01 && gen_list)    // Esc: GENERATE's style list shut
    {
        if (down) gen_list = false;
        return false;
    }
    if (code == 0x01 && (latch_keys || latch_buttons))   // Esc: every latch let go
    {
        if (!down) return false;
        latch_keys = latch_buttons = 0;
        merge_held();
        return true;
    }
    if (!keys_on_)   // KEYS OFF: every key the DAW's
        return false;
    if (code == 0x1A || code == 0x01) b = B_OCTDN;   // [ and Esc: OCT- (TESSERA's shell: BACK)
    if (code == 0x1B || code == 0x1C) b = B_OCTUP;   // ] and Enter: OCT+ (OK)
    if (code == 0x39 && standalone_) b = B_PLAY;     // Space: PLAY (the standalone app; in a DAW, the DAW's)
    if (native())   // TESSERA's shell: Shift its SHIFT (held while the key is; not while NAME takes capitals), Page Up /
    {               // Page Down its OCT+ / OCT-, F1 its ?
        if ((code == 0x2A || code == 0x36) && (!typing_ || !down)) b = BIT_SHIFT;
        if (code == KEY_PGUP) b = BIT_OCT_UP;
        if (code == KEY_PGDN) b = BIT_OCT_DOWN;
        if (code == 0x3B) b = BIT_HELP;   // F1: ?
    }
    if (code == 0x0F && banked())   // Tab: the other bank (T1 or T5)
    {
        if (!down) return false;
        input.track = (track_now & 4) ? 0 : 4;
        track_now = input.track;   // (a second Tab before the view catches up: back again)
        input.changed = true;
        return true;
    }
    if (code == KEY_UP || code == KEY_DOWN || code == KEY_LEFT || code == KEY_RIGHT)   // the arrows (G12, Theo 2026-11-26)
    {
        const bool side = code == KEY_LEFT || code == KEY_RIGHT;
        const int dir = code == KEY_RIGHT || code == KEY_DOWN ? 1 : -1;
        if (!down)   // (a section's button the arrow held: let go)
        {
            if (arrow_sec < 0) return false;
            kbd_buttons &= ~(1u << (SEC_BIT + arrow_sec));
            arrow_sec = -1;
            merge_held();
            return true;
        }
        if (side && shift_held_ && native())   // Shift+Left / Right: the section before / after (from HOME: SCALE, SETUP)
        {
            if (arrow_sec >= 0) return true;   // (a repeat: once a press)
            int cur = -1;   // (in the panel's order, SEC_ORDER)
            for (int s = 0; s < TESS_SEC_N; s++)
                if (lit_seen & TESS_BTN_SECTION(SEC_ORDER[s])) cur = s;
            arrow_sec = SEC_ORDER[cur < 0 ? (dir > 0 ? 0 : TESS_SEC_N - 1) : (cur + dir + TESS_SEC_N) % TESS_SEC_N];
            kbd_buttons |= 1u << (SEC_BIT + arrow_sec);
            merge_held();
            return true;
        }
        if (side)   // Left / Right: the page before / after among the footer's tabs
        {
            page_step(dir);
            return true;
        }
        if (shift_held_ && tracks_ > 1)   // Shift+Up / Down: the track before / after
        {
            input.track = (track_now + dir + tracks_) % tracks_;
            track_now = input.track;
            input.changed = true;
            return true;
        }
        int role = 0;   // Up / Down: a list's row (its KNOB), else SELECT as before (Up turning it up)
        bool list = false;
        for (const auto &z : zones)
            if (z.kind == TESS_ZONE_ROW && z.role >= 0) { role = z.role; list = true; break; }
        for (size_t i = 0; i < knobs.size(); i++)
            if (knobs[i].role == role) turn((int)i, list ? dir : -dir);
        return true;
    }
    uint32_t was_k = kbd_keys, was_b = kbd_buttons;
    if (k >= 0) kbd_keys = down ? kbd_keys | 1u << k : kbd_keys & ~(1u << k);
    if (b >= 0) kbd_buttons = down ? kbd_buttons | 1u << b : kbd_buttons & ~(1u << b);
    if (kbd_keys == was_k && kbd_buttons == was_b) return false;   // (not ours, or a key's repeat)
    merge_held();
    return true;
}

// Ctrl+O / Ctrl+S (Cmd on a Mac): OPEN and SAVE, as the buttons under the keys; the standalone app's only (a DAW keeps
// its own). true: the window should take the file request now
bool Panel::shortcut(char c)
{
    if (c == 'R' || c == 'r')   // DICE the page (Ctrl+R), MUTATE the selected track (Ctrl+Shift+R): Cosmati audit G6
    {
        if (typing()) return false;
        tess_zone_t z{};
        if (c == 'r') z.kind = TESS_ZONE_TRACK, z.row = (int16_t)track_now;
        zone_act(z, TESS_ZA_DICE, c == 'r' ? MUTATE_PCT : 0);
        char said[24];
        std::snprintf(said, sizeof said, c == 'r' ? "MUTATED T%d" : "DICED THE PAGE", track_now + 1);
        note(said);
        return true;
    }
    if (c == 'B')   // Ctrl+B: the sound browser on the selected track (Theo 2026-11-27: since the sections, only in
    {               // SAVE's round; now SOUND's first page too)
        if (typing() || !native()) return false;
        open_browser(track_now);
        return true;
    }
    if (c == 'b')   // Ctrl+Shift+B: the SAMPLES browser (user samples, step 5), again: shut
    {
        if (entry_on || !native() || menu_web) return false;
        samples_toggle();
        return true;
    }
    if (c == 'K')   // Ctrl+K: the command palette (Cosmati audit J6), again: shut
    {
        if (entry_on) return false;
        pal_toggle();
        return true;
    }
    if (c == 'M')   // Ctrl+M: the page map (Cosmati audit G11)
    {
        if (typing()) return false;
        bool was = map_open;
        map_toggle();
        return was || map_open;
    }
    static const char TR_KEYS[] = "CVv^_";
    if (const char *k = c ? std::strchr(TR_KEYS, c) : nullptr)   // TRACK's: not while NAME takes the keys
    {
        if (typing_) return false;
        track_req = {TR_COPY + (int)(k - TR_KEYS), track_now};
        return true;
    }
    if (!standalone_ || (c != 'O' && c != 'S'))
        return false;
    file_req = c == 'O' ? FILE_OPEN : FILE_SAVE;
    return true;
}

bool Panel::release_keys()
{
    shift_held_ = false, arrow_sec = -1;
    if (!kbd_keys && !kbd_buttons) return false;
    kbd_keys = kbd_buttons = 0;
    merge_held();
    return true;
}

void Panel::turn(int i, int n)
{
    Knob &k = knobs[i];
    if (k.role < 0)
    {
        int m = (master_mine >= 0 ? master_mine : master_now) + n * 16;
        input.master = master_mine = m < 0 ? 0 : m > 1023 ? 1023 : m;
        master_mine_at = frame;
        k.angle = -135 + 270.0 * input.master / 1023;
    }
    else
    {
        input.enc[k.role] += n;
        k.angle = std::fmod(k.angle + n * 18, 360);
    }
    turned[i] = frame ? frame : 1;
    input.changed = true;
}

bool Panel::down(int x, int y)
{
    last_x = x;
    last_y = y;
    acc = acc_y = 0;
    if (props_on)   // the properties card: a row lit (ADVANCED: its fold), OK sets, CANCEL or a click outside drops
    {
        drag = NONE;
        int what = -4;   // (-4: nothing there)
        for (const PropsHit &h : props_hits)
            if (x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) what = h.what;
        const bool inside = x >= props_x && x < props_x + props_w && y >= props_y && y < props_y + props_h;
        if (what >= 0)
        {
            props_sel = what;
            if (props_vis[(size_t)what] < 0) props_adv = !props_adv, props_layout();
        }
        else if (what == -2 || what == -3 || !inside)
            props_close(what == -2);
        input.changed = true;
        return true;
    }
    if (smp_open)   // the SAMPLES browser: a file lit and heard (twice: loaded), a kit opened, BACK / LOAD done;
    {               // anywhere else shuts it
        drag = NONE;
        int row = -1;
        for (const PalRect &r : smp_rects)
            if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) row = r.row;
        if (row < 0) smp_close();
        else if (smp_rows[(size_t)row].what != SR_FILE) smp_go(row);
        else
        {
            double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
            if (row == smp_click_row && now - smp_click_t < 0.4) smp_go(row), smp_click_row = -1;
            else smp_heard = -1, smp_lit(row, true), smp_click_row = row, smp_click_t = now;
        }
        input.changed = true;
        return true;
    }
    if (pal_open)   // the command palette (J6): a row does its job, anywhere else shuts it
    {
        drag = NONE;
        int row = -1;
        for (const PalRect &r : pal_rects)
            if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) row = r.row;
        if (row >= 0) pal_go(row);
        else pal_open = false;
        input.changed = true;
        return true;
    }
    if (map_open)   // the page map: a page goes there, anywhere else shuts it
    {
        drag = NONE;
        return map_click(x, y);
    }
    if (drop_on)   // a word value's list (J11): a word sets it; anywhere else shuts it, and only a click on the screen's
    {              // values goes on (its own value: a double-click its default, not the list again; another: its list)
        int i = drop_at(x, y);
        drag = NONE;
        if (i >= 0)
        {
            drop_pick(i);
            return true;
        }
        drop_on = false;
        input.changed = true;
        int zi = zone_at(x, y);
        if (zi < 0) return true;
        drop_keep = zi == zone_like(drop_zone);
    }
    if (ctx_kind)   // the right-click's menu: a row does its job, anywhere else shuts it
    {
        int r = ctx_row_at(x, y);
        if (r >= 0) ctx_do(r);
        ctx_kind = 0;
        drag = NONE;
        input.changed = true;
        return true;
    }
    if (entry_on)   // (a click anywhere: a value's box shut, unset)
    {
        entry_on = false;
        drag = NONE;
        input.changed = true;
        return true;
    }
    if (native() && menu_open)   // (a click with the menu open is the menu's, inside or out)
    {
        drag = NONE;
        return menu_click(x, y);
    }
    if (native() && map_has() && x >= SCREEN_X && x < SCREEN_X + SCREEN_S && y >= SCREEN_Y &&
        y < SCREEN_Y + SCREEN_S / 32 + 18 && zone_at(x, y) < 0)   // the screen's title: the page map (G11)
    {
        drag = NONE;
        map_toggle();
        return true;
    }
    if (native() && skin_x > 0 && x >= skin_x - 7 && x < skin_x + 23 && y >= 9 && y < 39)   // the sun / moon: the other skin
    {
        drag = NONE;
        int j = day() ? 0 : shell_count() - 1;
        set_shell(j);
        shell_req = j;
        return false;
    }
    if (gen_list)   // GENERATE's style list: a style picked, or (anywhere else) the list shut
    {
        drag = NONE;
        int j = gen_list_at(x, y);
        gen_list = false;
        if (j >= 0 && j != gen.style)
        {
            gen.style = j;
            gen_ask(GEN_SET);
        }
        return false;
    }
    switch (snap_part_at(x, y))   // A / B (EXPANDED's header)
    {
    case 0: case 1:
        drag = NONE;
        snap_req = {mod_fine ? SNAP_STORE : SNAP_CLICK, snap_part_at(x, y), 0};   // (Shift-click: stored, as a right-click)
        input.changed = true;
        return true;
    case 2:
        if (!snaps.has[0] || !snaps.has[1]) { note("MORPH: STORE A AND B FIRST (RIGHT-CLICK)"); return true; }
        drag = SNAP_DRAG;
        snaps.morph = snap_value(x), snaps.active = -1;
        snap_req = {SNAP_MORPH, 0, snaps.morph};
        input.changed = true;
        return true;
    default: break;
    }
    switch (gen_part_at(x, y))   // GENERATE's strip
    {
    case GP_BUTTON:
        drag = GEN_BUTTON;
        gen_down_frame = frame;
        gen_swapped = false;
        return false;
    case GP_PREV: drag = NONE; gen_style_step(-1); return false;
    case GP_NEXT: drag = NONE; gen_style_step(1); return false;
    case GP_STYLE: drag = NONE; gen_list = true; gen_list_hover = -1; return false;
    case GP_VAR:
    {
        double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (now - gen_var_click < 0.4) gen_var_step(20);   // (a double-click: 100)
        gen_var_click = now;
        drag = GEN_VAR;
        return false;
    }
    case GP_SEED: drag = NONE; return false;
    default: break;
    }
    if (native() && x >= 30 && x < 250 && y >= 6 && y < 44)   // the mark: the menu
    {
        drag = NONE;
        menu_open = true;
        menu_sub = 0;
        menu_hover = sub_hover = -1;
        return false;
    }
    if (int pb = pat_at(x, y); pb >= 0)   // the transport row (J15): a pattern asked, or PLAY pressed as its button
    {
        drag = NONE;
        pat_held = pb;
        const int base = pat_next < 8 ? pat_next : pat_now;
        if (pb == 2)
        {
            for (size_t i = 0; i < buttons.size(); i++)
                if (buttons[i].bit == B_PLAY)
                {
                    drag = BUTTON, drag_i = (int)i;
                    mouse_buttons |= 1u << buttons[i].bit;
                    merge_held();
                }
        }
        else
            input.pattern = pb == 0 ? 0 : pb == 4 ? 7 : std::clamp(base + (pb == 1 ? -1 : 1), 0, 7);
        input.changed = true;
        return true;
    }
    int z2 = zone2_at(x, y);
    if (z2 >= 0)   // TRACKS (EXPANDED): a row, M, S (a click each; the level: the wheel)
    {
        drag = NONE;
        uint32_t k2 = zones2[z2].kind;
        if (k2 == TESS_ZONE_TEMPO || k2 == TESS_ZONE_LEVEL || k2 == TESS_ZONE_PAN)   // (the tempo, MIXER's faders, sends
        {                                                                          // and PAN: dragged, a double-click
            double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();   // its default)
            int mark = -2 - z2;
            bool dbl = row2_last == mark && t - row2_t < 0.4;
            row2_last = dbl ? -1 : mark, row2_t = t;
            if (dbl) { input.tzones.push_back({zones2[z2], TESS_ZA_DOUBLE, 0}); input.changed = true; return true; }
            drag = ZONE2;
            drag_zone = zones2[z2];
            acc = 0;
            return false;
        }
        double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        bool dbl = zones2[z2].kind == TESS_ZONE_TRACK && zones2[z2].row == row2_last && now - row2_t < 0.4;   // (a row
        row2_last = dbl ? -1 : zones2[z2].kind == TESS_ZONE_TRACK ? zones2[z2].row : -1;   // twice: its EDIT page)
        row2_t = now;
        input.tzones.push_back({zones2[z2], dbl ? (uint32_t)TESS_ZA_DOUBLE : (uint32_t)TESS_ZA_CLICK, 0});
        input.changed = true;
        return true;
    }
    int zi = zone_at(x, y);
    if (zi >= 0)   // the screen: a zone (a double-click: the same zone, soon, where the first was)
    {
        const tess_zone_t z = zones[zi];
        if (z.kind == TESS_ZONE_CELL && !std::strcmp(z.name, "FIND"))
        {   // the browser's count: FIND, a box to type a name in (Cosmati audit G5)
            entry_on = entry_find = true;
            entry_zone = z;
            entry_text = z.value;
            drag = NONE;
            input.changed = true;
            return true;
        }
        if (mod_type && (z.kind == TESS_ZONE_KNOB || z.kind == TESS_ZONE_LEVEL || z.kind == TESS_ZONE_PAN))
        {   // Ctrl / Cmd-click a value: a box to type it in (Cosmati audit G1)
            entry_on = true, entry_find = false;
            entry_zone = z;
            entry_text.clear();
            drag = NONE;
            input.changed = true;
            return true;
        }
        double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        bool dbl = click_known && zone_like(click_zone) == zi && now - click_t < 0.4 && std::abs(x - click_x) < 6 &&
                   std::abs(y - click_y) < 6;
        click_known = !dbl;
        click_zone = z;
        click_t = now, click_x = x, click_y = y;
        if (z.kind == TESS_ZONE_SLIDER)   // a bar (MORPH's POS): its value where it is pressed, then where dragged
        {
            drag = ZONE;
            drag_zone = z;
            zone_still = false;
            zone_act(z, dbl ? TESS_ZA_DOUBLE : TESS_ZA_SET, slider_at(z, x));
            return true;
        }
        if (z.kind == TESS_ZONE_POINT && (z.row & 0x1000) && !dbl)   // a map (ATLAS's): the cross-hair where it is
        {                                                         // pressed, then where dragged
            drag = ZONE;
            drag_zone = z;
            zone_still = false;
            zone_act(z, TESS_ZA_SET, place_at(z, x, y));
            return true;
        }
        if (z.kind == TESS_ZONE_ROLL && dbl)   // NOTES' steps double-clicked: a chord in key on the note there (the
        {                                      // first click put it there or picked it; the grid: the hit toggled)
            drag = NONE;
            roll_right = false;
            zone_act(zone_here(zi, x, y), TESS_ZA_DOUBLE, 0);
            return true;
        }
        if (z.kind == TESS_ZONE_ROLL)   // NOTES' steps: the note there grabbed; dragged up or down, its pitch; let go
        {                               // unmoved, a click (a note there)
            roll_right = false;
            drag = ZONE;
            drag_zone = zone_here(zi, x, y);
            zone_still = true;
            acc = 0;
            roll_way = RW_NONE, roll_x0 = paint_x = x, roll_y0 = y;
            zone_act(drag_zone, TESS_ZA_GRAB, 0);
            return true;
        }
        if (z.kind == TESS_ZONE_KNOB || z.kind == TESS_ZONE_LEVEL || z.kind == TESS_ZONE_PAN ||
            z.kind == TESS_ZONE_SCROLL || z.kind == TESS_ZONE_TEMPO || z.kind == TESS_ZONE_POINT ||
            z.kind == TESS_ZONE_CHORD || z.kind == TESS_ZONE_SEND)   // (a value, a text, the tempo, a marker, CHORD USER's
                                                             // card: its root, NOTES' SEND lane: a step's send)
        {
            drag = ZONE;
            drag_zone = z;
            zone_still = !dbl;   // (let go unturned: a click, which closes a pinned help card; a word value: its list)
            if (dbl) zone_act(z, TESS_ZA_DOUBLE, 0), drop_req = false;   // (the list the first click asked for: not now)
            return dbl;
        }
        if (z.kind == TESS_ZONE_ROW && z.vrole >= 0)   // (a row with a value, a sheet's or MENU's: click there,
        {                                             // then held and dragged up or down, its value turns)
            zone_act(z, dbl ? TESS_ZA_DOUBLE : TESS_ZA_CLICK, 0);
            drag = ZONE;
            drag_zone = z;
            acc = 0;
            return true;
        }
        drag = NONE;
        if (z.kind == TESS_ZONE_CELL && z.name[0] == 'T' && z.name[2] == '>' && !dbl)   // a MATRIX cell: clicked when let
        {                                  // go still (its mod opened); dragged onto another cell, a mod from its row's
            drag = CORD;                   // track to that cell's column's
            drag_zone = z;
            sound_live = false;
            roll_x0 = x, roll_y0 = y;
            return false;
        }
        if (z.kind == TESS_ZONE_CELL && !std::strcmp(z.name, "SOUND") && !dbl && expanded())   // the browser's sound: picked
        {                                  // (the click), then held, it can be dragged onto a TRACKS row (EXPANDED)
            zone_act(z, TESS_ZA_CLICK, 0);
            drag = SOUND;
            drag_zone = z;
            sound_live = false;
            roll_x0 = x, roll_y0 = y;
            return true;
        }
        if (dbl && z.kind != TESS_ZONE_ROW && z.kind != TESS_ZONE_TRACK && z.kind != TESS_ZONE_CELL && z.kind != TESS_ZONE_OP &&
            z.kind != TESS_ZONE_EGRID && !(z.kind == TESS_ZONE_MUTE && z.role == 1))
            return false;   // (OK, YES: once, however often clicked; MIXER's MUTE word: double-click SOLO; HOME's track:
                            // double-click its sounds; a cell: the browser's sound kept; ENTRIES' grid: each click
                            // its next kind)
        zone_act(z, dbl ? TESS_ZA_DOUBLE : TESS_ZA_CLICK, 0);
        return true;
    }
    if ((drag_i = knob_at(x, y)) >= 0) { drag = KNOB; return false; }
    if ((drag_i = button_at(x, y)) >= 0 &&
        (latch_buttons >> (buttons[drag_i].hold >= 0 ? buttons[drag_i].hold : buttons[drag_i].bit) & 1u))
    {   // a latched one (a section: its FM-1 button latched): let go
        drag = NONE;
        latch_buttons &= ~(1u << (buttons[drag_i].hold >= 0 ? buttons[drag_i].hold : buttons[drag_i].bit));
        merge_held();
        return true;
    }
    if (drag_i >= 0 && buttons[drag_i].bit == BIT_SHIFT)   // SHIFT: a click latches it (the mouse then free for a
    {                                                      // knob), a second lets go (above)
        drag = NONE;
        latch_buttons |= 1u << BIT_SHIFT;
        merge_held();
        return true;
    }
    if (drag_i >= 0)
    {
        drag = BUTTON;
        mouse_buttons |= 1u << buttons[drag_i].bit;
        merge_held();
        return true;
    }
    if ((drag_i = key_at(x, y)) >= 0 && (latch_keys >> keys[drag_i].k & 1u))   // a latched one: let go
    {
        drag = NONE;
        latch_keys &= ~(1u << keys[drag_i].k);
        merge_held();
        return true;
    }
    if (drag_i >= 0)
    {
        drag = KEY;
        mouse_keys |= 1u << keys[drag_i].k;
        merge_held();
        return true;
    }
    drag = NONE;
    bool hit = false;   // (anything below: not a click away)
    int bk = bank_at(x, y);
    if (bk >= 0)
    {
        bank_held = bk;
        if ((track_now & 4) == banks[bk].action) return false;   // (that bank already)
        input.track = banks[bk].action;
        track_now = input.track;
        input.changed = true;
        return true;
    }
    int sw_i = swatch_at(x, y);
    hit = sw_i >= 0;
    if (sw_i >= 0 && sw_i != shell_)
    {
        set_shell(sw_i);
        shell_req = sw_i;
        return false;
    }
    int in_i = ink_at(x, y);
    hit = hit || in_i >= 0;
    if (in_i >= 0 && in_i != ink_now)
    {
        ink_now = ink_pending = ink_req = in_i;   // (ringed at once; the view follows)
    }
    for (size_t i = 0; i < files.size(); i++)
        if (x >= files[i].x && x < files[i].x + files[i].w && y >= files[i].y && y < files[i].y + files[i].h)
        {
            file_held = (int)i;
            if (files[i].action == FILE_MIDI)   // (asked when let go or dragged: move, up)
                midi_press = true, midi_x0 = x, midi_y0 = y;
            else
                file_req = files[i].action;
            hit = true;
        }
    if (!native() && x >= usb.x && x < usb.x + usb.w && y >= usb.y && y < usb.y + usb.h)
    {
        file_held = 100;   // (pressed in, as OPEN and SAVE)
        fm1_req = fm1_on && fm1_mine ? 0 : 1;
        hit = true;
    }
    if (!hit && closable_)   // a click on nothing (the body, the screen off its zones): a picker, a sheet or a pinned
    {                        // help card closes, as BACK
        input.away = true;
        input.changed = true;
        return true;
    }
    return false;
}

bool Panel::move(int x, int y)
{
    if (props_on)   // the properties card: the row under the mouse lit
    {
        for (const PropsHit &h : props_hits)
            if (h.what >= 0 && x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) props_sel = h.what;
        last_x = x, last_y = y;
        return false;
    }
    if (smp_open)   // the SAMPLES browser: the row under the mouse lit (heard only by a click or the keys)
    {
        for (const PalRect &r : smp_rects)
            if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) smp_sel = r.row;
        last_x = x, last_y = y;
        return false;
    }
    if (pal_open)   // the command palette: the row under the mouse lit
    {
        for (const PalRect &r : pal_rects)
            if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) pal_sel = r.row;
        last_x = x, last_y = y;
        return false;
    }
    if (map_open)   // the page map: the page under the mouse lit
    {
        int h = -1;
        for (size_t i = 0; i < map_rects.size(); i++)
        {
            const MapRect &r = map_rects[i];
            if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) h = (int)i;
        }
        last_x = x, last_y = y;
        if (h == map_hover) return false;
        map_hover = h;
        return true;
    }
    if (drop_on)   // a word value's list: the cursor to the word under the mouse (off the words: where it was)
    {
        int i = drop_at(x, y);
        last_x = x, last_y = y;
        if (i < 0 || i == drop_sel) return false;
        drop_sel = i;
        return true;
    }
    if (ctx_kind)   // a right-click's menu: the row under the mouse lit
    {
        ctx_hover = ctx_row_at(x, y);
        last_x = x;
        last_y = y;
        return false;
    }
    if (native() && menu_open)
    {
        menu_hover = menu_row_at(x, y);
        sub_hover = sub_at(x, y);
        last_x = x;
        last_y = y;
        return false;
    }
    if (gen_list)
    {
        gen_list_hover = gen_list_at(x, y);
        last_x = x;
        last_y = y;
        return false;
    }
    shell_hover = drag == NONE ? swatch_at(x, y) : -1;
    ink_hover = drag == NONE ? ink_at(x, y) : -1;
    hover_in = true, hover_x = x, hover_y = y;
    bool hover_moved = false;
    if (hover_help_ && drag == NONE)   // HOVER HELP: the zone under the mouse, to the core when it changes
    {
        int hz = zone_at(x, y);
        tess_zone_t was = hover_now;
        hover_send(hz >= 0 ? &zones[hz] : nullptr);
        hover_moved = std::memcmp(&was, &hover_now, sizeof was) != 0;
    }
    if (drag == NONE) roll_hover(x, y);   // (NOTES' steps: the place to the core, its rows held, its foot's words)
    int dx = x - last_x, dy = last_y - y;   // up or right: clockwise (the larger of the two)
    last_x = x;
    last_y = y;
    if (midi_press && std::abs(x - midi_x0) + std::abs(y - midi_y0) >= 8)   // MIDI dragged off: the clip, to drop
    {
        midi_press = false;
        file_req = FILE_MIDI_DRAG;
        return true;
    }
    if (drag == ZONE2)   // TRACKS' tempo: a detent every 8 px; MIXER's faders and sends every 2, PAN every 3 (Shift:
    {                    // four times as far)
        int step = (drag_zone.kind == TESS_ZONE_TEMPO ? 8 : drag_zone.kind == TESS_ZONE_PAN ? 3 : 2) * (mod_fine ? 4 : 1);
        acc += std::abs(dx) > std::abs(dy) ? dx : dy;
        int n = acc / step;
        if (n) { acc -= n * step; input.tzones.push_back({drag_zone, TESS_ZA_TURN, n}); input.changed = true; return true; }
        return false;
    }
    if (drag == SNAP_DRAG)   // MORPH: its value follows the mouse, asked each time it changes
    {
        int m = snap_value(x);
        if (m == snaps.morph) return false;
        snaps.morph = m;
        snap_req = {SNAP_MORPH, 0, m};
        input.changed = true;
        return true;
    }
    if (drag == SOUND || drag == CORD)   // a browser's sound, a MATRIX cell on its way: past 5 px it follows the mouse
    {
        if (!sound_live && std::abs(x - roll_x0) < 5 && std::abs(y - roll_y0) < 5) return false;
        sound_live = true;
        return true;
    }
    if (drag == ZONE && drag_zone.kind == TESS_ZONE_SLIDER)   // a bar: its value follows the mouse
    {
        if (!dx) return false;
        zone_act(drag_zone, TESS_ZA_SET, slider_at(drag_zone, x));
        return true;
    }
    if (drag == ZONE && drag_zone.kind == TESS_ZONE_POINT && (drag_zone.row & 0x1000))   // a map: the cross-hair follows
    {
        if (!dx && !dy) return false;
        zone_act(drag_zone, TESS_ZA_SET, place_at(drag_zone, x, y));
        return true;
    }
    if (drag == ZONE && drag_zone.kind == TESS_ZONE_POINT)   // a picture's marker: each way its own knob, a detent
    {                                                        // every 2 px (Shift: fine, every 8), never sped up (the
        const int step = mod_fine ? 8 : 2;                   // core), so 0..127 takes ~256 px (+ right, + up)
        acc += dx;
        acc_y += dy;
        int nx = acc / step, ny = acc_y / step;
        if (nx) { acc -= nx * step; zone_act(drag_zone, TESS_ZA_TURN, nx); }
        if (ny) { acc_y -= ny * step; zone_act(drag_zone, TESS_ZA_TURN_Y, ny); }
        if (nx || ny) { zone_still = click_known = false; return true; }
        return false;
    }
    if (drag == ZONE && drag_zone.kind == TESS_ZONE_ROLL)   // the first 5 px pick the way: up or down, a note's pitch
    {                                                      // (Alt: its velocity); across, a stroke (Alt: its length)
        if (roll_way == RW_NONE)
        {
            int tx = x - roll_x0, ty = roll_y0 - y;
            if (std::abs(tx) < 5 && std::abs(ty) < 5)
                return false;
            roll_way = std::abs(tx) > std::abs(ty) ? (mod_alt && !roll_right ? RW_LENGTH : RW_PAINT) :
                       (mod_alt || roll_right ? RW_VEL : RW_PITCH);   // (the right button: across erases, up or down
                                                                      // the velocity)
            acc = roll_way == RW_LENGTH ? tx : roll_way == RW_PAINT ? 0 : ty;
            paint_x = roll_x0;
            zone_still = click_known = false;
        }
        else
            acc += roll_way == RW_LENGTH ? dx : dy;
        if (roll_way == RW_PAINT)   // the place, each 3 px across (the core paints each step crossed once)
        {
            if (std::abs(x - paint_x) < 3)
                return false;
            paint_x = x;
            tess_zone_t at = drag_zone;
            at.x = (uint16_t)std::clamp(x - (SCREEN_X + SCREEN_S / 32), 0, 65535);
            at.y = (uint16_t)std::clamp(y - (SCREEN_Y + SCREEN_S / 32), 0, 65535);
            zone_act(at, TESS_ZA_PAINT, roll_right ? -1 : 0);
            return true;
        }
        // a row every 6 px up or down (with SHIFT, held, latched or the Shift key: the whole chord); a step every 14 px
        // across (a column of the roll)
        const int step = roll_way == RW_LENGTH ? 14 : 6, n = acc / step;
        if (n)
        {
            acc -= n * step;
            zone_act(drag_zone, roll_way == RW_LENGTH ? (uint32_t)TESS_ZA_LENGTH : roll_way == RW_VEL ? (uint32_t)TESS_ZA_VELOCITY :
                                input.buttons >> BIT_SHIFT & 1u ? (uint32_t)TESS_ZA_TURN_CHORD : (uint32_t)TESS_ZA_TURN, n);
            return true;
        }
        return false;
    }
    else if (drag == ZONE)   // a value's column: as a knob, a detent every 8 px (Shift: fine, every 32, never sped up)
    {
        const int step = mod_fine ? 32 : 8 >> knob_speed_;   // (KNOBS: SLOW 8, MID 4, FAST 2)
        acc += std::abs(dx) > std::abs(dy) ? dx : dy;
        int n = acc / step;
        if (n) { acc -= n * step; zone_still = click_known = false; zone_act(drag_zone, mod_fine ? (uint32_t)TESS_ZA_TURN_FINE : (uint32_t)TESS_ZA_TURN, n); return true; }   // (turned: no click, nor half a double-click)
    }
    else if (drag == GEN_VAR)   // VAR: 5 a detent, a detent every 8 px
    {
        acc += std::abs(dx) > std::abs(dy) ? dx : dy;
        int n = acc / 8;
        if (n) { acc -= n * 8; gen_var_step(n); }
        return false;
    }
    else if (drag == KNOB)
    {
        acc += std::abs(dx) > std::abs(dy) ? dx : dy;
        int step = knobs[drag_i].role < 0 ? 3 : 8 >> knob_speed_, n = acc / step;   // (KNOBS: SLOW 8, MID 4, FAST 2)
        if (n) { acc -= n * step; turn(drag_i, n); return true; }
    }
    else if (drag == KEY)   // a glide across the keys
    {
        int k = key_at(x, y);
        if (k >= 0 && k != drag_i)
        {
            mouse_keys = (mouse_keys & ~(1u << keys[drag_i].k)) | 1u << keys[k].k;
            drag_i = k;
            merge_held();
            return true;
        }
    }
    return hover_moved;
}

// HOVER HELP: z (null: none) the zone the mouse rests on now; the core is told when it changes
void Panel::hover_send(const tess_zone_t *z)
{
    tess_zone_t n = z ? *z : tess_zone_t{};
    if (!z) n.kind = 0;
    if (!std::memcmp(&n, &hover_now, sizeof n))
        return;
    hover_now = n;
    hover_t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    input.hover = n;
    input.hover_changed = true;
    input.changed = true;
}

// a right-click: the button or key under it latched (held), or let go if it was
bool Panel::latch(int x, int y)
{
    if (native() && menu_open)
        return false;
    if (ctx_kind || entry_on || drop_on)   // (a menu, a value's box or a word value's list open: a right-click shuts it)
    {
        ctx_kind = 0, entry_on = drop_on = false;
        return true;
    }
    if (int sp = snap_part_at(x, y); sp == 0 || sp == 1)   // A / B right-clicked: the project stored there
    {
        snap_req = {SNAP_STORE, sp, 0};
        input.changed = true;
        return true;
    }
    if (tracks_ > 4)   // SAVE right-clicked (8 tracks): SAVE FOR FM-1's card
        for (const FileButton &f : files)
            if (f.action == FILE_SAVE && x >= f.x && x < f.x + f.w && y >= f.y && y < f.y + f.h)
            {
                fm1_card_open();
                return true;
            }
    if (on_screen(x, y))   // a lane's name left of a DRUM track's GRID: that pad's card (samples 1c; KIT USER)
    {
        const int sx = x - (SCREEN_X + SCREEN_S / 32), sy = y - (SCREEN_Y + SCREEN_S / 32);
        for (const tess_zone_t &z : zones)
            if (z.kind == TESS_ZONE_ROLL && (z.row & 0x4000) && sx < z.x && sy >= z.y && sy < z.y + z.h)
            {
                props_sx = sx, props_sy = sy, props_req = PROPS_PAD_READ;
                input.changed = true;
                return true;
            }
    }
    int zi = zone_at(x, y);
    if (zi >= 0 && (zones[zi].kind == TESS_ZONE_KNOB || zones[zi].kind == TESS_ZONE_LEVEL || zones[zi].kind == TESS_ZONE_PAN))
    {   // a value: its menu (HELP first)
        ctx_zone = zones[zi];
        ctx_locked = zi < 64 && (locked >> zi & 1u);
        ctx_open(CTX_VALUE, x, y);
        return true;
    }
    if (zi >= 0 && zones[zi].kind == TESS_ZONE_EGRID && zones[zi].row >= 0 && ((zones[zi].row & 0x100) || zones[zi].vrole > 0))
    {   // ENTRIES grid's letter head (8 tracks): AUTO, DROP THIS SECTION, the dub FORMs (only here, not on a click); a
        // drum or ATLAS track's cell: AUTO, its parts out or in there
        ctx_zone = zones[zi];
        ctx_open(CTX_GRID, x, y);
        return true;
    }
    if (zi >= 0 && zones[zi].kind == TESS_ZONE_TRACK && zones[zi].row >= 0)   // HOME's track: its menu
    {
        ctx_track = zones[zi].row;
        ctx_open(CTX_TRACK, x, y);
        return true;
    }
    {
        int z2 = zone2_at(x, y);   // a TRACKS row (EXPANDED): its track's menu
        if (z2 >= 0 && zones2[z2].kind == TESS_ZONE_TRACK && zones2[z2].row >= 0)
        {
            ctx_track = zones2[z2].row;
            ctx_open(CTX_TRACK, x, y);
            return true;
        }
    }
    if (zi >= 0)   // the screen: a value's column or a list's row, its help card (tess_core_zone_do TESS_ZA_HELP)
    {
        const tess_zone_t &z = zones[zi];
        if (z.kind == TESS_ZONE_ROLL)   // NOTES' steps: the note there grabbed for the right button (let go unmoved,
        {                               // right_up: the note there removed, above the notes the step; dragged across,
            drag = ZONE;                // a stroke that erases; up or down, its velocity)
            drag_zone = zone_here(zi, x, y);
            zone_still = true;
            roll_right = true;
            acc = 0;
            last_x = x, last_y = y;
            roll_way = RW_NONE, roll_x0 = paint_x = x, roll_y0 = y;
            zone_act(drag_zone, TESS_ZA_GRAB, 0);
            return true;
        }
        if (z.kind != TESS_ZONE_KNOB && !(z.kind == TESS_ZONE_ROW && z.vrole >= 0) &&
            !(z.kind == TESS_ZONE_MUTE && z.role == 1) && !(z.kind == TESS_ZONE_POINT && (z.row & 0x200)) &&
            z.kind != TESS_ZONE_CHORD && z.kind != TESS_ZONE_SEND && z.kind != TESS_ZONE_EGRID)
            return false;   // (MIXER's MUTE word: its solo; BOUNCE's picture: a ball less; CHORD USER's card: the
                            // chord taken; NOTES' SEND lane: the step's send gone; ENTRIES' cell: AUTO)
        zone_act(z, TESS_ZA_HELP, 0);
        return true;
    }
    int i;
    if ((i = button_at(x, y)) >= 0)
        latch_buttons ^= 1u << (buttons[i].hold >= 0 ? buttons[i].hold : buttons[i].bit);   // (a section: its FM-1 button)
    else if ((i = key_at(x, y)) >= 0)
        latch_keys ^= 1u << keys[i].k;
    else
        return false;
    merge_held();
    return true;
}

bool Panel::right_up(int x, int y)
{
    (void)x, (void)y;
    if (!(drag == ZONE && roll_right && drag_zone.kind == TESS_ZONE_ROLL))
        return false;
    zone_act(drag_zone, zone_still ? (uint32_t)TESS_ZA_HELP : (uint32_t)TESS_ZA_DROP, 0);   // (still: the press's place)
    roll_right = zone_still = false;
    drag = NONE;
    return true;
}

// the mouse at (x, y) with no button held: over NOTES' steps (not a DRUM track's grid), its place to the core when it
// moves a pixel pair (TESS_ZA_HOVER 1); off them, once, gone (0)
void Panel::roll_hover(int x, int y)
{
    int zi = zone_at(x, y);
    if (zi >= 0 && zones[zi].kind == TESS_ZONE_ROLL && !(zones[zi].row & 0x4000))
    {
        if (roll_hov && x / 2 == roll_hx / 2 && y / 2 == roll_hy / 2) return;
        roll_hov = true, roll_hx = x, roll_hy = y;
        roll_hz = zone_here(zi, x, y);
        zone_act(roll_hz, TESS_ZA_HOVER, 1);
    }
    else if (roll_hov)
    {
        roll_hov = false, roll_hx = roll_hy = -1;
        zone_act(roll_hz, TESS_ZA_HOVER, 0);
    }
}

bool Panel::up(int x, int y)
{
    bool ch = false;
    if (drag == ZONE && roll_right)   // (a right-drag on NOTES' steps cut short, the capture lost: its edits kept)
    {
        zone_act(drag_zone, TESS_ZA_DROP, 0);
        roll_right = zone_still = false;
        drag = NONE;
        return true;
    }
    if (pat_held >= 0) pat_held = -1, ch = true;   // (J15: the transport row's button let go)
    if (drag == GEN_BUTTON && !gen_swapped)   // GENERATE let go before half a second: a new piece
        gen_ask(GEN_MAKE);
    gen_swapped = false;
    if (drag == BUTTON) { mouse_buttons &= ~(1u << buttons[drag_i].bit); merge_held(); ch = true; }
    if (drag == KEY) { mouse_keys &= ~(1u << keys[drag_i].k); merge_held(); ch = true; }
    if (drag == ZONE && drag_zone.kind == TESS_ZONE_ROLL && !zone_still) { zone_act(drag_zone, TESS_ZA_DROP, 0); ch = true; }   // (a
    // drag on NOTES' steps let go: its edits one undo step)
    if (drag == SOUND && sound_live)   // let go on a TRACKS row: that track loads it (the sound shown, the click's)
    {
        int z2 = zone2_at(x, y);
        if (z2 >= 0 && zones2[z2].kind == TESS_ZONE_TRACK && zones2[z2].row >= 0)
        {
            input.tzones.push_back({zones2[z2], TESS_ZA_SOUND, 0});
            input.changed = true;
        }
        ch = true;
    }
    if (drag == CORD)   // a MATRIX cell: let go still, a click; on another cell, a mod from its FROM to that one's TO
    {
        int zi = zone_at(x, y);
        if (!sound_live)
            zone_act(drag_zone, TESS_ZA_CLICK, 0);
        else if (zi >= 0 && zones[zi].kind == TESS_ZONE_CELL && zones[zi].name[0] == 'T' && zones[zi].name[2] == '>' &&
                 std::strcmp(zones[zi].name, drag_zone.name))
            zone_act(zones[zi], TESS_ZA_LINK, (int8_t)(uint8_t)((uint16_t)drag_zone.row & 0xFFu));
        ch = true;
    }
    sound_live = false;
    if (drag == ZONE && zone_still)   // (a help card's text, a knob's column: a click)
    {
        if (drag_zone.kind == TESS_ZONE_KNOB && !closable_ && !drop_keep)   // a value: its words asked for first (J11;
            drop_req = true, drop_req_zone = drag_zone;                      // none: the click, drop_show)
        else if (!(drag_zone.kind == TESS_ZONE_KNOB && drop_keep))   // (its own list shut by it: nothing more)
            zone_act(drag_zone, TESS_ZA_CLICK, 0);
        ch = true;
    }
    zone_still = drop_keep = false;
    drag = NONE;
    if (midi_press)   // MIDI let go where pressed: the clip saved
        file_req = FILE_MIDI, ch = true;
    midi_press = false;
    file_held = bank_held = -1;
    return ch;
}

bool Panel::wheel(int x, int y, int notches)
{
    if (props_on)   // the properties card: the row under the mouse a value a notch (up: higher)
    {
        for (const PropsHit &h : props_hits)
            if (h.what >= 0 && x >= h.x && x < h.x + h.w && y >= h.y && y < h.y + h.h) props_sel = h.what;
        props_step(notches);
        return true;
    }
    if (smp_open)   // the SAMPLES browser: the lit row a notch (not heard: a scroll)
    {
        smp_lit(smp_sel - notches, false);
        return true;
    }
    if (pal_open)   // the command palette: the lit row a notch (up: the one before)
    {
        const int n = (int)pal_hit.size(), s = pal_sel - notches;
        if (n) pal_sel = s < 0 ? 0 : s >= n ? n - 1 : s;
        return true;
    }
    if (drop_on)   // a word value's list: the cursor a word a notch (up: the one before), set by a click or Enter
    {
        if (!notches) return false;
        int s = drop_sel - notches, n = (int)drop_word.size();
        drop_sel = s < 0 ? 0 : s >= n ? n - 1 : s;
        return true;
    }
    switch (notches ? gen_part_at(x, y) : -1)   // GENERATE's strip: the style, VAR, the pieces made before
    {
    case GP_PREV: case GP_STYLE: case GP_NEXT: gen_style_step(-notches); return false;   // (up: the one before)
    case GP_VAR: gen_var_step(notches); return false;
    case GP_SEED: gen_ask(GEN_RECALL, notches > 0 ? -1 : 1); return false;   // (up: back to an older piece)
    default: break;
    }
    int z2 = zone2_at(x, y);
    if (z2 >= 0 && notches)   // TRACKS: a level turned (elsewhere on a row: nothing)
    {
        if (zones2[z2].kind != TESS_ZONE_LEVEL && zones2[z2].kind != TESS_ZONE_TEMPO && zones2[z2].kind != TESS_ZONE_PAN)
            return false;
        input.tzones.push_back({zones2[z2], TESS_ZA_TURN, notches});
        input.changed = true;
        return true;
    }
    int zi = zone_at(x, y);
    if (notches && (zi < 0 || zones[zi].kind == TESS_ZONE_TAB) && on_screen(x, y))
    {   // on the screen, over nothing or the footer's tabs, on a page with a list (MODS' mods, a picker, the browser):
        // the list moves (Theo 2026-11-27: MODS' empty space paged on, he wanted its mods to scroll)
        for (size_t i = 0; i < zones.size(); i++)
            if (zones[i].kind == TESS_ZONE_ROW)
            {
                zone_act(zones[i], TESS_ZA_WHEEL, notches);
                return true;
            }
    }
    if (zi >= 0 && notches && zones[zi].kind == TESS_ZONE_TAB)   // the footer's tabs: the pages, as sideways (down: on;
        return hwheel(-notches);                                // a page without a list)
    if (zi >= 0 && notches)   // a value: as its knob turned; a list: it moves (a row a notch)
    {
        const tess_zone_t &zw = zones[zi];
        bool fine = mod_fine && (zw.kind == TESS_ZONE_KNOB || zw.kind == TESS_ZONE_LEVEL || zw.kind == TESS_ZONE_PAN);
        zone_act(zone_here(zi, x, y), fine ? (uint32_t)TESS_ZA_TURN_FINE : (uint32_t)TESS_ZA_WHEEL, notches);   // (NOTES' steps: the note under the mouse; Shift: a value a detent at a time)
        return true;
    }
    int i = knob_at(x, y);
    if (i < 0 || !notches)
        return false;
    turn(i, notches);
    return true;
}

bool Panel::hwheel(int notches)
{
    if (!notches || (hwheel_at && frame - hwheel_at < 8u))   // (8 frames at 30 a second)
        return false;
    if (!page_step(notches > 0 ? 1 : -1))
        return false;
    hwheel_at = frame ? frame : 1u;
    return true;
}

bool Panel::page_step(int dir)   // the footer's tab next to the shown one that way (or the arrow to it): its page
{
    for (auto &z : zones)
        if (z.kind == TESS_ZONE_TAB && z.row == dir)
        {
            zone_act(z, TESS_ZA_CLICK, 0);
            return true;
        }
    return false;
}

bool Panel::side_button(bool fwd, bool down)
{
    const uint32_t was = kbd_buttons, bit = 1u << (fwd ? B_OCTUP : B_OCTDN);
    kbd_buttons = down ? kbd_buttons | bit : kbd_buttons & ~bit;
    if (kbd_buttons == was) return false;
    merge_held();
    return true;
}

// ---- TESSERA's shell: the project page's look (docs/index.html), flat and 1-bit: black and #111 body, Tessera yellow
// for what is live or lit, a dim yellow for lines, warm white for what is held, warm grey for words; corners cut a
// dot, buttons with a lip that sit down when lit or held; the menu under the mark

namespace
{
// the inks of TESSERA's shell, by skin: NIGHT (black, Tessera yellow) and DAY (paper, amber, dark words); set as each
// frame is drawn (draw_native). BLACK is a box's inside (the screens keep their own black)
struct Skin { uint32_t yel, dim, held, word, off, black, body; };
const Skin NIGHT = {0xFFFFD020, 0xFF3B3007, 0xFFE6E0D0, 0xFFB9B2A0, 0xFF5F5A4C, 0xFF000000, 0xFF111111},
           DAY = {0xFFB57A00, 0xFFCFC6AE, 0xFF2A2620, 0xFF4A4438, 0xFF9A9280, 0xFFFFFFFF, 0xFFEDE8DA};
uint32_t T_YEL = NIGHT.yel, T_DIM = NIGHT.dim, T_HELD = NIGHT.held, T_WORD = NIGHT.word, T_OFF = NIGHT.off,
         T_BLACK = NIGHT.black, T_BODY = NIGHT.body;
void skin(const Skin &k)
{
    T_YEL = k.yel, T_DIM = k.dim, T_HELD = k.held, T_WORD = k.word, T_OFF = k.off, T_BLACK = k.black, T_BODY = k.body;
}
const int MENU_X = 36, MENU_Y = 46, MENU_W = 300, MENU_ROWS = 17, ROW_H = 30, SUB_X = MENU_X + MENU_W + 8, SUB_ROW = 30,
          INK_COLS = 5, INK_S = 32, INK_GAP = 12, FM1_LINE = 22;
// SHELL, INK; MODE, SIZE; FM-1 USB and its state, KEYS, HOVER HELP, KNOBS, (KEYBED,) LISTEN, SPLIT, TRACK, OUTPUTS,
// CLOCK, SAMPLES; MANUAL, ABOUT (a dotted line between each group). ROW_H 30 (32 until KNOBS, 34 until SAMPLES, 36 until
// CLOCK): the plugin's sixteen rows end at 622, inside the window's 624
enum { ROW_SHELL, ROW_INK, ROW_MODE, ROW_SIZE, ROW_FM1, ROW_KEYS, ROW_HOVER, ROW_KNOBS, ROW_KEYBED, ROW_LISTEN, ROW_SPLIT, ROW_TRACK, ROW_OUTS,
       ROW_CLOCK, ROW_SAMPLES, ROW_MANUAL, ROW_ABOUT };
// online Cosmati (web/cosmati, Panel::set_web): no SIZE (the page fits the browser's window), LISTEN, SPLIT,
// OUTPUTS, CLOCK or SAMPLES rows (FM-1 USB: the page's Web MIDI, as the web simulator's) (a browser has none of them); the rows under them move up. One panel a page, so the layout's own flag
bool menu_web = false;
bool row_shown(int i)
{
    if (i == ROW_KEYBED)   // (KEYBED: online Cosmati's for now; the plugin's menu has no room left for it at SHORT's height)
        return menu_web;
    return !menu_web || !(i == ROW_SIZE || i == ROW_LISTEN || i == ROW_SPLIT || i == ROW_OUTS || i == ROW_CLOCK || i == ROW_SAMPLES);
}
int row_y(int i)
{
    int y = MENU_Y + 10 + (i >= ROW_MODE ? 18 : 0) + (i >= ROW_FM1 ? 18 : 0) + (i >= ROW_KEYS ? FM1_LINE : 0) +
            (i >= ROW_MANUAL ? 18 : 0);
    for (int k = 0; k < i; k++) y += row_shown(k) ? ROW_H : 0;
    return y;
}
int menu_h() { return row_y(ROW_ABOUT) + ROW_H + 10 - MENU_Y; }
// FM-1 USB's two words, right to left from the row's right edge: ON, then OFF
const int SEG_RIGHT = MENU_X + MENU_W - 16;
int seg_w(const char *t) { return Canvas::ptext_w(t, 2) + 12; }
// which of a row's words x is on (the words right to left from SEG_RIGHT, as drawn): its index, -1 none
int words_at(int x, const char *const *w, int n)
{
    for (int i = 0, r = SEG_RIGHT; i < n; i++)
    {
        int l = r - seg_w(w[i]);
        if (x >= l && x < r) return i;
        r = l - 4;
    }
    return -1;
}
// CLOCK's words, right to left: PULSE, MIDI, OFF; which one x is on (0 OFF, 1 MIDI, 2 PULSE, -1 none)
int clock_seg_at(int x)
{
    int p_l = SEG_RIGHT - seg_w("PULSE"), m_r = p_l - 4, m_l = m_r - seg_w("MIDI"), o_r = m_l - 4, o_l = o_r - seg_w("OFF");
    return x >= p_l && x < SEG_RIGHT ? 2 : x >= m_l && x < m_r ? 1 : x >= o_l && x < o_r ? 0 : -1;
}
// SIZE's choices, right to left: FM-1 mode's presets 200 150 100 75, EXPANDED's 150 125 100 75, and last (leftmost)
// the size now when it is none of those (a frame dragged to it); into out, how many
int size_choices(bool expanded, int now, int *out)
{
    static const int FM1[4] = {200, 150, 100, 75}, EXP[4] = {150, 125, 100, 75};
    int n = 0;
    bool listed = false;
    for (int i = 0; i < 4; i++)
    {
        out[n++] = expanded ? EXP[i] : FM1[i];
        listed |= out[n - 1] == now;
    }
    if (!listed && now > 0) out[n++] = now;
    return n;
}
// LISTEN's < value >: each one's left and right, from SEG_RIGHT leftwards
const int LISTEN_SEG[3][2] = {{108, 136}, {32, 104}, {0, 28}};
int shell_sub_y() { return row_y(ROW_SHELL) - 10; }

// GENERATE's strip, between the MIDI lamp and the version: the button, the style (its arrows at the ends), VAR, the
// seed; the style's list under its name
const int GEN_Y = 10, GEN_H = 28, GB_X = 316, GB_W = 112, GS_X = 436, GS_W = 168, GS_ARROW = 24, GV_X = 612, GV_W = 88,
          GD_X = 708, GD_W = 112, GL_Y = GEN_Y + GEN_H + 6, GL_ROW = 26;

int ink_sub_y() { return row_y(ROW_INK) - 10; }
// TRACK's list: what each does to the selected track (%d: its number), and its key (Cmd / Option on a Mac)
const char *const TRACK_DO[5] = {"COPY T%d", "PASTE ONTO T%d", "PASTE SOUND ONTO T%d", "MOVE T%d UP", "MOVE T%d DOWN"},
                  *const TRACK_KEY[5] = {"CTRL+C", "CTRL+V", "CTRL+SHIFT+V", "ALT+UP", "ALT+DOWN"};
const int TRACK_SUB_W = 420;
int track_sub_y() { return row_y(ROW_TRACK) - 10; }

// a box with its corners cut a dot (2 px): border, then the fill inside, `bottom` its lower edge's width
void nbox(Canvas &c, int x, int y, int w, int h, uint32_t border, uint32_t fill, int bottom = 2)
{
    c.box(x, y, w, h, border);
    c.box(x + 2, y + 2, w - 4, h - 2 - bottom, fill);
    c.box(x, y, 2, 2, T_BODY);
    c.box(x + w - 2, y, 2, 2, T_BODY);
    c.box(x, y + h - 2, 2, 2, T_BODY);
    c.box(x + w - 2, y + h - 2, 2, 2, T_BODY);
}
void dotted(Canvas &c, int x0, int x1, int y, uint32_t col)
{
    for (int x = x0; x < x1; x += 4)
        c.box(x, y, 2, 2, col);
}
}   // namespace

void Panel::draw_native(uint32_t *px, const tess_view_t &v, double breath, const tess_tracks_t *t2)
{
    skin(day() ? DAY : NIGHT);
    Canvas c{px, width(), height()};
    static const double kPi = 3.14159265358979;
    const int PW = width();
    for (int i = 0; i < PW * height(); i++)
        px[i] = T_BODY;

    // the mark, the name, the menu's arrow, the MIDI lamp; the version at the right
    c.box(36, 12, 26, 26, T_YEL);           // Cosmati's logo in one ink: a frame, four corners, a diamond; 13 x 13 dots of 2 px
    c.box(38, 14, 22, 22, T_BODY);
    for (int ty = -4; ty <= 4; ty++)
        for (int tx = -4; tx <= 4; tx++)
        {
            int d = std::abs(tx) + std::abs(ty);
            if (d >= 6 || (d && d <= 3)) c.box(48 + tx * 2, 24 + ty * 2, 2, 2, T_YEL);
        }
    c.ptext(72, 14, "COSMATI", 3, T_YEL);   // (the plugin's name beside its logo)
    int ax = 72 + Canvas::ptext_w("COSMATI", 3) + 10;
    c.box(ax, 22, 12, 2, T_YEL);
    c.box(ax + 2, 24, 8, 2, T_YEL);
    c.box(ax + 4, 26, 4, 2, T_YEL);
    int lx = ax + 12 + 20;
    bool midi_lit = midi_frame && frame - midi_frame < 8;
    c.box(lx, 20, 10, 10, T_YEL);
    if (!midi_lit) c.box(lx + 2, 22, 6, 6, T_BLACK);
    c.ptext(lx + 16, 18, "MIDI", 2, T_WORD);
    int vx = PW - 36;
    if (!version.empty())
    {
        std::string ver = (gen_on() ? "" : "PLUGIN ") + version;   // (GENERATE's strip: the version alone)
        for (auto &ch : ver) ch = ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : ch;
        vx -= Canvas::ptext_w(ver.c_str(), 2);
        c.ptext(vx, 18, ver.c_str(), 2, T_WORD);
    }
    // the skin's switch left of the version: the sun by night, the moon by day (the skin a click gives, as the project
    // page's LIGHT / DARK buttons)
    skin_x = vx - 30;
    {   // LANDSCAPE's own sun and moon (ui_land.c), cell for cell, a cell 2 px: the moon a disc of 5 cut by one of 4 up
        // and right; the sun a ring of 4 (3 cut) and eight rays two cells long, 6 and 7 out
        const int mx = skin_x + 8, my = 24;
        auto cell = [&](int x, int y, uint32_t ink) { c.box(mx + 2 * x - 1, my + 2 * y - 1, 2, 2, ink); };
        auto disc = [&](int ox, int oy, int r, uint32_t ink) {   // (mo_disc's rows)
            for (int y = -r; y <= r; y++)
            {
                int w = 0;
                while ((w + 1) * (w + 1) + y * y <= r * r + r)
                    w++;
                for (int x = -w; x <= w; x++)
                    cell(ox + x, oy + y, ink);
            }
        };
        if (day())
        {
            disc(0, 0, 5, T_WORD);
            disc(3, -2, 4, T_BODY);
        }
        else
        {
            disc(0, 0, 4, T_WORD);
            disc(0, 0, 3, T_BODY);
            for (int i = 0; i < 16; i++)   // (mo_cos / mo_sin: 127 a unit, an eighth of a turn apart)
            {
                int r = 6 + (i & 1);
                double a = (i >> 1) * kPi / 4;
                cell(r * (int)std::lround(std::cos(a) * 127) / 127, r * (int)std::lround(std::sin(a) * 127) / 127, T_WORD);
            }
        }
    }

    // the screen: a dim hairline, a gap, the 240 x 240 at 1:1; under it the track and its bank
    nbox(c, SCREEN_X, SCREEN_Y, SCREEN_S, SCREEN_S, T_DIM, T_BODY);
    const int inset = SCREEN_S / 32;
    for (int y = 0; y < TESS_SCREEN; y++)
        for (int x = 0; x < TESS_SCREEN; x++)
        {
            uint16_t p = v.screen[y * TESS_SCREEN + x];
            uint32_t r = (p >> 11 & 31) * 255 / 31, g = (p >> 5 & 63) * 255 / 63, b = (p & 31) * 255 / 31;
            px[(SCREEN_Y + inset + y) * PW + SCREEN_X + inset + x] = 0xFF000000u | r << 16 | g << 8 | b;
        }
    const bool toast = note_frames > 0;   // (a toast in the row under the screen, in place of its words: G9)
    char cap[8];
    std::snprintf(cap, sizeof cap, "T%d", track_now + 1);
    if (!toast)
        c.ptext(SCREEN_X + 2, SCREEN_Y + SCREEN_S + 8, cap, 2, T_WORD);
    if (expanded())   // EXPANDED: PAGE under the page; TRACKS beside it, 1-8 (or 1-4) under it
    {
        if (!toast)
            c.ptext(SCREEN_X + SCREEN_S - 2 - Canvas::ptext_w("PAGE", 2), SCREEN_Y + SCREEN_S + 8, "PAGE", 2, T_WORD);
        nbox(c, T2_X, T2_Y, T2_W, T2_H, T_DIM, T_BODY);
        c.box(T2_X + T2_IN, T2_Y + T2_IN, TESS_TRACKS_W, TESS_TRACKS_H, T_BLACK);
        t2_shown_ = t2 && t2->w == TESS_TRACKS_W && t2->h == TESS_TRACKS_H;
        if (t2_shown_)
            for (int y = 0; y < TESS_TRACKS_H; y++)
                for (int x = 0; x < TESS_TRACKS_W; x++)
                {
                    uint16_t p = t2->screen[y * TESS_TRACKS_W + x];
                    uint32_t r = (p >> 11 & 31) * 255 / 31, g = (p >> 5 & 63) * 255 / 63, b = (p & 31) * 255 / 31;
                    px[(T2_Y + T2_IN + y) * PW + T2_X + T2_IN + x] = 0xFF000000u | r << 16 | g << 8 | b;
                }
        const char *all = tracks_ > 4 ? "1-8" : "1-4";
        if (!toast || Canvas::ptext_w(note_text.c_str(), 2) + 16 < T2_X - SCREEN_X)
            c.ptext(T2_X + 2, T2_Y + T2_H + 8, "TRACKS", 2, T_WORD);
        if (!toast || Canvas::ptext_w(note_text.c_str(), 2) + 16 < T2_X + T2_W - SCREEN_X - 40)
            c.ptext(T2_X + T2_W - 2 - Canvas::ptext_w(all, 2), T2_Y + T2_H + 8, all, 2, T_WORD);
    }
    else if (tracks_ > 4 && !toast)
    {
        const char *bank = track_now & 4 ? "5-8" : "1-4";
        c.ptext(SCREEN_X + SCREEN_S - 2 - Canvas::ptext_w(bank, 2), SCREEN_Y + SCREEN_S + 8, bank, 2, T_WORD);
    }
    pat_layout();
    if (!toast) pat_draw(px);   // (J15: the transport row, in the words' place under the screen; a toast over it)

    // knobs: a ring like the screen's dials; MASTER keeps its pointer, an encoder shows one (white) while it turns; the
    // pointer runs into the ring (no gap)
    for (size_t i = 0; i < knobs.size(); i++)
    {
        const Knob &k = knobs[i];
        bool turning = turned[i] && frame - turned[i] < 15;
        uint32_t ring = turning ? T_HELD : T_YEL;
        // the name: KNOB 1..4 the page's setting under them (its column's zone; none: dim), the value under the knob
        // (Andamento's DIAL screen, the FM-1 screen's names in full); the left ones by what they turn here
        static const char *LEFT[3] = {"PAGE", "TRACK", "BROWSE"};   // (SELECT, ALGORITHM, PRESETS)
        const tess_zone_t *kz = k.role >= 3 ? knob_zone(k.role) : nullptr;
        const char *name = kz ? kz->name : k.role >= 0 && k.role < 3 ? LEFT[k.role] : k.name;
        const int room = k.role >= 3 ? (expanded() ? XK_PITCH : 104) - 8 : 100;
        c.ptext_c(k.x, k.y - 48, name, Canvas::ptext_w(name, 2) <= room ? 2 : 1,
                  k.role >= 3 && !kz ? T_OFF : T_WORD);
        if (kz && kz->value[0])
            c.ptext_c(k.x, k.y + k.r + 8, kz->value, Canvas::ptext_w(kz->value, 2) <= room ? 2 : 1, T_YEL);
        c.circle(k.x, k.y, k.r, ring);
        c.circle(k.x, k.y, k.r - 4, T_BLACK);
        if (k.role >= 3 && k.role <= 6 && v.knob_at[k.role - 3] >= 0)   // live motion (Cosmati audit G8): outside the
        {   // ring, the value a tick on a 270-degree sweep from 7:30; the mods' place now a thin arc from it, in white
            auto at = [&](int pm, int r, int *x, int *y) {
                double a = (-225 + 270 * pm / 1000.0) * kPi / 180;
                *x = k.x + (int)std::lround(std::cos(a) * r), *y = k.y + (int)std::lround(std::sin(a) * r);
            };
            int val = v.knob_at[k.role - 3], mod = v.knob_mod[k.role - 3], x0, y0, x1, y1;
            at(val, k.r + 3, &x0, &y0), at(val, k.r + 8, &x1, &y1);
            c.line(x0, y0, x1, y1, 2, T_WORD);
            if (mod >= 0 && mod != val)
            {
                int lo = mod < val ? mod : val, hi = mod < val ? val : mod;
                for (int pm = lo; pm <= hi; pm += 4)
                {
                    at(pm, k.r + 5, &x0, &y0);
                    c.box(x0 - 1, y0 - 1, 2, 2, T_HELD);
                }
                at(mod, k.r + 2, &x0, &y0), at(mod, k.r + 9, &x1, &y1);
                c.line(x0, y0, x1, y1, 2, T_HELD);
            }
        }
        if (k.role < 0 || turning)
        {
            double a = (k.angle - 90) * kPi / 180;
            c.line(k.x + std::cos(a) * 2, k.y + std::sin(a) * 2, k.x + std::cos(a) * (k.r - 4), k.y + std::sin(a) * (k.r - 4),
                   4, ring);
        }
    }

    // buttons: lit (and PLAY green) solid yellow, held warm white, both sat down; breathing pulses; what is there a
    // yellow outline, the rest dim
    for (auto &b : buttons)
    {
        uint32_t bit = 1u << b.bit;
        bool lit = (v.lit_buttons & bit) || (b.bit == B_PLAY && (v.lit_buttons >> PLAY_GREEN & 1));
        bool held = input.buttons & (bit | (b.hold >= 0 ? 1u << b.hold : 0u)), down = lit || held;
        uint32_t border = T_DIM, fill = T_BLACK, ink = T_WORD;
        if (held) border = fill = T_HELD, ink = T_BLACK;
        else if (lit) border = fill = T_YEL, ink = T_BLACK;
        else if (v.breath_buttons & bit) border = T_YEL, fill = mix(T_BLACK, T_YEL, 0.35 * breath), ink = T_YEL;
        else if ((v.dim_buttons & bit) || b.bit == BIT_OCT_DOWN || b.bit == BIT_OCT_UP || b.bit == BIT_HELP)   // (there)
            border = T_YEL, ink = T_YEL;
        int y = b.y + (down ? 2 : 0), h = b.h - (down ? 2 : 0), bottom = down ? 2 : 4;
        nbox(c, b.x, y, b.w, h, border, fill, bottom);
        const int fs = Canvas::ptext_w(b.face, 2) <= b.w - 2 ? 2 : 1, mid = (y + 2 + y + h - bottom) / 2;
        if (b.sub)   // (a renamed button: the FM-1's name under it, small)
        {
            c.ptext_c(b.x + b.w / 2, mid - 11, b.face, fs, ink);
            c.ptext_c(b.x + b.w / 2, mid + 6, b.sub, 1, ink == T_WORD ? T_OFF : ink);
        }
        else
            c.ptext_c(b.x + b.w / 2, mid - 7, b.face, fs, ink);
    }

    // the keys: naturals a dim outline, sharps dim and solid; held warm white; lit, an LED on the key (Theo
    // 2026-11-23: the whole key yellow was too much while they blink): its outline yellow and a bar across its top
    dotted(c, KEYBED[0], KEYBED[0] + OCT_COL + kb_w, KEYBED[1], T_DIM);
    for (size_t i = 0; i < keys.size(); i++)
    {
        const Key &k = keys[i];
        uint32_t bit = 1u << k.k;
        bool natural = i < 16;
        uint32_t base = natural ? T_BLACK : T_DIM, border = T_DIM, fill = base, led = 0;
        if (input.keys & bit) border = fill = T_HELD;
        else if (v.lit_keys & bit) border = T_YEL, led = T_YEL;
        else if (v.breath_keys & bit) border = T_YEL, led = mix(base, T_YEL, 0.6 * breath);
        else if (v.dim_keys & bit) border = T_YEL;
        else if (v.key_dim & bit)   // (out of the scale, G10: faded into the body)
            border = mix(T_BODY, T_DIM, 0.45), fill = natural ? mix(T_BODY, T_BLACK, 0.5) : mix(T_BODY, T_DIM, 0.35);
        nbox(c, k.cx - kw / 2, k.cy - kh / 2, kw, kh, border, fill);
        if (led)   // (as far from the key's top as from its sides)
        {
            int lw = kw * 2 / 3, lh = kh / 8 < 4 ? 4 : kh / 8;
            c.box(k.cx - lw / 2, k.cy - kh / 2 + (kw - lw) / 2, lw, lh, led);
        }
        if (v.key_root & bit)   // the scale's root: a dot near the key's foot
        {
            int d = kw / 5 < 6 ? 6 : kw / 5;
            c.box(k.cx - d / 2, k.cy + kh / 2 - d - 8, d, d, (input.keys & bit) ? T_BLACK : T_YEL);
        }
    }
    if (v.key_chord[0])   // the CHORD track's chord, above OCT+ (G10)
    {
        c.ptext(KEYBED[0], KEYBED[1] + 18, "CHORD", 1, T_WORD);
        c.ptext(KEYBED[0], KEYBED[1] + 32, v.key_chord, 3, T_YEL);
    }
    draw_key_labels(px, mix(T_BODY, T_YEL, 0.62));
    for (auto &b : buttons)   // the page has a sheet: say so under OK (held: the sheet; the mouse holds it as long)
        if (b.bit == B_OCTUP && sheet_ && !(fm1_on && fm1_mine && fm1_live))
            c.ptext_c(b.x + b.w / 2, b.y + b.h + 6, "HOLD: MORE", 1, T_YEL);

    // OPEN, SAVE and the bank switch, centred under the keys; what the last one did beside them
    for (size_t i = 0; i < files.size(); i++)
    {
        const FileButton &f = files[i];
        bool held = file_held == (int)i;
        nbox(c, f.x, f.y, f.w, f.h, held ? T_HELD : T_YEL, held ? T_HELD : T_BODY);
        c.ptext_c(f.x + f.w / 2, f.y + f.h / 2 - 7, f.face, 2, held ? T_BLACK : T_YEL);
    }
    if (banked())
        for (int i = 0; i < 2; i++)
        {
            const FileButton &b = banks[i];
            bool lit = (track_now & 4) == b.action;
            nbox(c, b.x, b.y, b.w, b.h, T_YEL, lit ? T_YEL : T_BODY);
            c.ptext_c(b.x + b.w / 2, b.y + b.h / 2 - 7, b.face, 2, lit ? T_BLACK : T_YEL);
        }
    if (note_frames > 0)   // the toast: a lit tag under the screen (EXPANDED: it may run on under TRACKS), its last
    {                      // third an outline
        note_frames--;
        // (longer than the screen is wide, FM-1 mode: it starts further left, to end at the screen's right edge)
        const int right = expanded() ? T2_X + T2_W : SCREEN_X + SCREEN_S, left = KEYBED[0];
        std::string t = note_text;
        while (!t.empty() && Canvas::ptext_w(t.c_str(), 2) + 12 > right - left)
            t.pop_back();
        int w = Canvas::ptext_w(t.c_str(), 2) + 12, y = UNDER_Y, x = std::min(SCREEN_X, right - w);
        bool lit = note_frames > NOTE_FRAMES / 3;
        nbox(c, x, y, w, UNDER_H, T_YEL, lit ? T_YEL : T_BODY);
        c.ptext(x + 6, y + 7, t.c_str(), 2, lit ? T_BLACK : T_YEL);
    }

    draw_gen(px);
    draw_snaps(px);
    if (!menu_open)
        return;

    // the menu: SHELL, INK; MODE, SIZE; ABOUT
    nbox(c, MENU_X, MENU_Y, MENU_W, menu_h(), T_DIM, T_BLACK);
    static const char *NAMES[MENU_ROWS] = {"SKIN", "INK", "MODE", "SIZE", "FM-1 USB", "KEYS", "HOVER HELP", "KNOBS",
                                                "KEYBED", "LISTEN", "SPLIT", "TRACK", "OUTPUTS", "CLOCK", "SAMPLES", "MANUAL",
                                                "ABOUT"};
    for (int r = 0; r < MENU_ROWS; r++)
    {
        if (!row_shown(r))
            continue;
        int y = row_y(r);
        bool on = menu_hover == r || (r == ROW_SHELL && menu_sub == 1) || (r == ROW_INK && menu_sub == 2) ||
                  (r == ROW_TRACK && menu_sub == 3);
        bool active = r == ROW_SHELL || r == ROW_INK || r == ROW_TRACK;
        if (on && active) c.box(MENU_X + 2, y, MENU_W - 4, ROW_H, T_DIM);
        c.ptext(MENU_X + 16, y + 8, NAMES[r], 2, on && active ? T_YEL : T_WORD);
        int right = MENU_X + MENU_W - 16;
        // a choice of words, right to left: the chosen one solid yellow, the ones not there yet greyed
        auto seg = [&](const char *t, bool chosen, bool there) {
            int w = Canvas::ptext_w(t, 2) + 12;
            right -= w;
            if (chosen) c.box(right, y + 4, w, 22, T_YEL);
            c.ptext(right + 6, y + 8, t, 2, chosen ? T_BLACK : there ? T_WORD : T_OFF);
            right -= 4;
        };
        if (r == ROW_SHELL || r == ROW_INK || r == ROW_TRACK)
        {
            c.ptext(right - Canvas::ptext_w(">", 2), y + 8, ">", 2, T_YEL);
            right -= Canvas::ptext_w(">", 2) + 10;
            if (r == ROW_SHELL)
                c.ptext(right - Canvas::ptext_w(day() ? "DAY" : "NIGHT", 2), y + 8, day() ? "DAY" : "NIGHT", 2, T_YEL);
            else if (r == ROW_TRACK)   // (the selected track: its list copies, pastes, moves it)
            {
                char t[8];
                std::snprintf(t, sizeof t, "T%d", track_now + 1);
                c.ptext(right - Canvas::ptext_w(t, 2), y + 8, t, 2, T_YEL);
            }
            else if (ink_now >= 0 && ink_now < (int)inks.size())   // (as its swatch: a four-ink palette in quarters)
            {
                const uint32_t *k = inks[ink_now].rgb;
                c.box(right - 14, y + 8, 7, 7, 0xFF000000u | k[0]);
                c.box(right - 7, y + 8, 7, 7, 0xFF000000u | k[1]);
                c.box(right - 7, y + 15, 7, 7, 0xFF000000u | k[2]);
                c.box(right - 14, y + 15, 7, 7, 0xFF000000u | k[3]);
            }
        }
        else if (r == ROW_MODE)   // FM-1: the FM-1's panel; EXPANDED: and TRACKS beside its screen, WIDE (the knobs and
        {                         // sections right of TRACKS) or TALL (under the screens: a squarer monitor, F6)
            seg("TALL", mode_now() == MODE_TALL, true);
            seg("WIDE", mode_now() == MODE_WIDE, true);
            seg("FM-1", mode_now() == MODE_FM1, true);
        }
        else if (r == ROW_SIZE)   // the window's size: the mode's presets (and the size now, if none of them)
        {
            int ch[5], n = size_choices(expanded_, size_now, ch);
            for (int i = 0; i < n; i++)
            {
                int pct = ch[i];
                char t[8];
                std::snprintf(t, sizeof t, "%d", pct);
                seg(t, size_now == pct, true);
            }
        }
        else if (r == ROW_FM1)   // OFF / ON, and under them what the FM-1 is doing
        {
            seg("ON", fm1_on, true);
            seg("OFF", !fm1_on, true);
            if (fm1_on)
                c.ptext(MENU_X + 16, y + ROW_H + 2, fm1_text.c_str(), 2, fm1_live ? T_YEL : T_WORD);
        }
        else if (r == ROW_KEYS)   // the computer keyboard: Tessera's (ON) or the DAW's (OFF)
        {
            seg("ON", keys_on_, true);
            seg("OFF", !keys_on_, true);
        }
        else if (r == ROW_HOVER)   // the help text on hover (OFF: the name and value only)
        {
            seg("ON", hover_help_, true);
            seg("OFF", !hover_help_, true);
        }
        else if (r == ROW_KNOBS)   // how far a drag turns a knob or a value: SLOW (as it was), MID, FAST
        {
            seg("FAST", knob_speed_ == KNOB_FAST, true);
            seg("MID", knob_speed_ == KNOB_MID, true);
            seg("SLOW", knob_speed_ == KNOB_SLOW, true);
        }
        else if (r == ROW_KEYBED)   // the keys FULL height or SHORT (the panel shorter with them)
        {
            seg("SHORT", keys_short, true);
            seg("FULL", !keys_short, true);
        }
        else if (r == ROW_OUTS)   // the track ports: STEREO pairs or MONO (from the DAW's next load; this one's dim)
        {
            seg("STEREO", !outs_mono_, true);
            seg("MONO", outs_mono_, true);
        }
        else if (r == ROW_CLOCK)   // MIDI clock (the standalone app's; greyed in a DAW) and PULSE on CLOCK: each on/off
        {
            seg("PULSE", (clock_bits_ & 2) != 0, true);
            seg("MIDI", (clock_bits_ & 1) != 0, clock_standalone_);
            seg("OFF", !clock_bits_, true);
        }
        else if (r == ROW_SAMPLES)   // FOLDER... (where dropped kits and missing pads are looked for), EMBED on/off
        {
            seg("FOLDER...", false, true);
            seg("EMBED", embed_on_, true);
            seg("BROWSE", smp_open, true);
        }
        else if (r == ROW_MANUAL)   // a click opens the Cosmati manual's web page
            c.ptext(right - Canvas::ptext_w("OPENS A WEB PAGE", 2), y + 8, "OPENS A WEB PAGE", 2, T_DIM);
        else if (r == ROW_LISTEN || r == ROW_SPLIT)   // < OFF > / < CH 16 >, < 48 >: fixed widths (LISTEN_SEG)
        {
            char t[8];
            bool sp = r == ROW_SPLIT;
            if (sp) std::snprintf(t, sizeof t, "%d", split_note);
            else std::snprintf(t, sizeof t, listen_ch ? "CH %d" : "OFF", listen_ch);
            const char *words[3] = {"<", t, ">"};
            for (int i = 0; i < 3; i++)
            {
                int l = SEG_RIGHT - LISTEN_SEG[i][1], w = LISTEN_SEG[i][1] - LISTEN_SEG[i][0];
                bool chosen = i == 1 && !sp && listen_ch > 0,
                     there = sp ? (i == 1 && listen_ch > 0) || (i == 0 && split_note > 12) || (i == 2 && split_note < 108)
                                : i == 1 || (i == 0 ? listen_ch > 0 : listen_ch < 16);
                if (chosen) c.box(l, y + 4, w, 22, T_YEL);
                c.ptext_c(l + w / 2, y + 8, words[i], 2, chosen ? T_BLACK : there ? T_WORD : T_OFF);
            }
        }
        else
        {
            std::string ver = version.empty() ? "COSMATI" : version;
            for (auto &ch : ver) ch = ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : ch;
            c.ptext(right - Canvas::ptext_w(ver.c_str(), 2), y + 8, ver.c_str(), 2, T_WORD);
        }
    }
    dotted(c, MENU_X + 16, MENU_X + MENU_W - 16, row_y(ROW_INK) + ROW_H + 8, T_DIM);
    dotted(c, MENU_X + 16, MENU_X + MENU_W - 16, row_y(menu_web ? ROW_MODE : ROW_SIZE) + ROW_H + 8, T_DIM);
    dotted(c, MENU_X + 16, MENU_X + MENU_W - 16, row_y(menu_web ? ROW_TRACK : ROW_SAMPLES) + ROW_H + 8, T_DIM);

    if (menu_sub == 1)   // the skins, NIGHT and DAY, the one shown marked (the FM-1's shells are no longer offered)
    {
        int y0 = shell_sub_y(), h = 20 + 2 * SUB_ROW;
        nbox(c, SUB_X, y0, 232, h, T_DIM, T_BLACK);
        for (int j = 0; j < 2; j++)
        {
            int y = y0 + 10 + j * SUB_ROW;
            if (sub_hover == j) c.box(SUB_X + 2, y, 228, SUB_ROW, T_DIM);
            if (j == (day() ? 1 : 0)) c.box(SUB_X + 16, y + 11, 8, 8, T_YEL);
            c.ptext(SUB_X + 34, y + 8, j ? "DAY" : "NIGHT", 2, sub_hover == j ? T_YEL : T_WORD);
        }
    }
    else if (menu_sub == 3)   // TRACK's list, each with its key
    {
        int y0 = track_sub_y(), h = 20 + 5 * SUB_ROW;
        nbox(c, SUB_X, y0, TRACK_SUB_W, h, T_DIM, T_BLACK);
        for (int j = 0; j < 5; j++)
        {
            int y = y0 + 10 + j * SUB_ROW;
            char t[32];
            std::snprintf(t, sizeof t, TRACK_DO[j], track_now + 1);
            bool there = !(j == 3 && track_now == 0) && !(j == 4 && track_now == tracks_ - 1);   // (no place to go)
            if (sub_hover == j && there) c.box(SUB_X + 2, y, TRACK_SUB_W - 4, SUB_ROW, T_DIM);
            c.ptext(SUB_X + 18, y + 8, t, 2, !there ? T_OFF : sub_hover == j ? T_YEL : T_WORD);
            c.ptext(SUB_X + TRACK_SUB_W - 16 - Canvas::ptext_w(TRACK_KEY[j], 1), y + 11, TRACK_KEY[j], 1, T_OFF);
        }
    }
    else if (menu_sub == 2 && !inks.empty())   // the inks as swatches (a four-ink palette in quarters), the name below
    {
        int n = (int)inks.size(), rows = (n + INK_COLS - 1) / INK_COLS, y0 = ink_sub_y();
        int w = 36 + INK_COLS * INK_S + (INK_COLS - 1) * INK_GAP, gh = rows * INK_S + (rows - 1) * INK_GAP;
        nbox(c, SUB_X, y0, w, 18 + gh + 12 + 14 + 18, T_DIM, T_BLACK);
        for (int j = 0; j < n; j++)
        {
            int sx = SUB_X + 18 + j % INK_COLS * (INK_S + INK_GAP), sy = y0 + 18 + j / INK_COLS * (INK_S + INK_GAP);
            uint32_t ring = j == ink_now ? T_HELD : j == sub_hover ? T_YEL : T_DIM;
            nbox(c, sx, sy, INK_S, INK_S, ring, T_BLACK);
            const uint32_t *k = inks[j].rgb;
            const int half = (INK_S - 8) / 2;
            c.box(sx + 4, sy + 4, half, half, 0xFF000000u | k[0]);
            c.box(sx + 4 + half, sy + 4, half, half, 0xFF000000u | k[1]);
            c.box(sx + 4 + half, sy + 4 + half, half, half, 0xFF000000u | k[2]);
            c.box(sx + 4, sy + 4 + half, half, half, 0xFF000000u | k[3]);
        }
        int shown = sub_hover >= 0 ? sub_hover : ink_now;
        if (shown >= 0 && shown < n)
            c.ptext(SUB_X + 18, y0 + 18 + gh + 12, inks[shown].name.c_str(), 2, T_YEL);
    }
}

// ---- GENERATE's strip (TESSERA's shell)

void Panel::set_gen(const GenState &g)
{
    int style = gen.style, var = gen.variation;
    gen = g;
    if (gen_req.what == GEN_SET)   // (a pick not yet taken: the panel's, until it is)
        gen.style = style, gen.variation = var;
}

int Panel::gen_part_at(int x, int y) const
{
    if (!gen_on() || y < GEN_Y || y >= GEN_Y + GEN_H)
        return -1;
    if (x >= GB_X && x < GB_X + GB_W) return GP_BUTTON;
    if (x >= GS_X && x < GS_X + GS_ARROW) return GP_PREV;
    if (x >= GS_X + GS_W - GS_ARROW && x < GS_X + GS_W) return GP_NEXT;
    if (x >= GS_X && x < GS_X + GS_W) return GP_STYLE;
    if (x >= GV_X && x < GV_X + GV_W) return GP_VAR;
    if (x >= GD_X && x < GD_X + GD_W) return GP_SEED;
    return -1;
}

int Panel::gen_list_at(int x, int y) const
{
    int j = (y - GL_Y - 10) / GL_ROW;
    if (!gen_list || x < GS_X || x >= GS_X + GS_W || y < GL_Y + 10 || j < 0 || j >= (int)gen_names.size())
        return -1;
    return j;
}

void Panel::gen_ask(int what, int dir)
{
    if (gen_req.what != GEN_NONE && gen_req.what != GEN_SET && what == GEN_SET)
        return;   // (a press waiting: the pick rides along with it)
    gen_req.what = what;
    gen_req.style = gen.style;
    gen_req.variation = gen.variation;
    gen_req.dir = dir;
}

void Panel::gen_style_step(int n)
{
    int k = (int)gen_names.size();
    if (!k || !n) return;
    gen.style = ((gen.style + n) % k + k) % k;
    gen_ask(GEN_SET);
}

void Panel::gen_var_step(int n)
{
    int v = gen.variation + 5 * n;
    v = v < 0 ? 0 : v > 100 ? 100 : v;
    if (v == gen.variation) return;
    gen.variation = v;
    gen_ask(GEN_SET);
}

// ---- A / B (Cosmati audit G7): EXPANDED's header, between GENERATE's strip and the skin's switch: A, MORPH's word and
// its rail, B (B's right edge 12 px left of the switch, so a longer version text moves it)
namespace
{
const int SN_H = 28, SN_W = 34;   // (TALL: in the band, under KNOB 1..4: TSN_X, TSN_Y)
}
int Panel::snap_y() const { return tall() ? TSN_Y : 10; }
int Panel::snap_a_x() const { return tall() ? TSN_X : 842; }
int Panel::snap_m_x() const { return snap_a_x() + SN_W + 92; }   // (MORPH's word in the 92)
int Panel::snap_b_x() const
{
    if (tall()) return TSN_X + 3 * XK_PITCH + 48 + 24 - SN_W;   // (under KNOB 4's right edge)
    return (skin_x > 0 ? skin_x : width() - 180) - 12 - SN_W;
}
int Panel::snap_part_at(int x, int y) const
{
    const int SN_Y = snap_y(), SA_X = snap_a_x();
    if (!native() || !expanded() || y < SN_Y || y >= SN_Y + SN_H)
        return -1;
    int bx = snap_b_x();
    if (x >= SA_X && x < SA_X + SN_W) return 0;
    if (x >= bx && x < bx + SN_W) return 1;
    if (x >= SA_X + SN_W && x < bx) return 2;
    return -1;
}
int Panel::snap_value(int x) const
{
    const int SM_X = snap_m_x();
    int w = snap_b_x() - 10 - SM_X;
    int v = w > 0 ? (x - SM_X) * 100 / w : 0;
    return v < 0 ? 0 : v > 100 ? 100 : v;
}
void Panel::draw_snaps(uint32_t *px)
{
    if (!native() || !expanded())
        return;
    Canvas c{px, width(), height()};
    const int SN_Y = snap_y(), SA_X = snap_a_x(), SM_X = snap_m_x();
    int bx = snap_b_x();
    for (int k = 0; k < 2; k++)   // A, B: stored in the word colour, the one shown filled yellow; empty, dim
    {
        int x = k ? bx : SA_X;
        bool on = snaps.active == k, has = snaps.has[k];
        uint32_t edge = on ? T_YEL : has ? T_WORD : T_DIM;
        nbox(c, x, SN_Y, SN_W, SN_H, edge, on ? T_YEL : T_BODY);
        const char *t = k ? "B" : "A";
        c.ptext(x + (SN_W - Canvas::ptext_w(t, 2)) / 2, SN_Y + 8, t, 2, on ? T_BLACK : has ? T_WORD : T_DIM);
    }
    bool both = snaps.has[0] && snaps.has[1];
    uint32_t ink = both ? T_WORD : T_DIM;
    int ly = SN_Y + SN_H / 2 - 1, w = bx - 10 - SM_X;
    c.ptext(SA_X + SN_W + 12, SN_Y + 8, "MORPH", 2, ink);
    if (w < 20) return;
    c.box(SM_X, ly, w, 2, ink);   // the rail, its ends, the handle where MORPH is
    c.box(SM_X, ly - 5, 2, 12, ink);
    c.box(SM_X + w - 2, ly - 5, 2, 12, ink);
    if (both && snaps.morph >= 0)
        c.box(SM_X + w * snaps.morph / 100 - 4, SN_Y + 2, 8, SN_H - 4, T_YEL);
}

void Panel::draw_gen(uint32_t *px)
{
    Canvas c{px, width(), height()};
    if (!gen_on())
        return;
    // held half a second: BEFORE / AFTER, once a press
    if (drag == GEN_BUTTON && !gen_swapped && frame - gen_down_frame >= 15)
    {
        gen_swapped = true;
        gen_ask(GEN_SWAP);
    }
    bool held = drag == GEN_BUTTON;
    int lip = held ? 2 : 0;
    nbox(c, GB_X, GEN_Y + lip, GB_W, GEN_H - lip, held ? T_HELD : T_YEL, held ? T_HELD : T_BODY, held ? 2 : 4);
    c.ptext_c(GB_X + GB_W / 2, GEN_Y + lip + 6, gen_swapped && held ? (gen.before ? "BEFORE" : "AFTER") : "GENERATE", 2,
              held ? T_BLACK : T_YEL);

    // the style: < NAME >
    nbox(c, GS_X, GEN_Y, GS_W, GEN_H, gen_list ? T_YEL : T_DIM, T_BLACK);
    c.ptext(GS_X + 8, GEN_Y + 7, "<", 2, T_YEL);
    c.ptext(GS_X + GS_W - 8 - Canvas::ptext_w(">", 2), GEN_Y + 7, ">", 2, T_YEL);
    const char *name = gen.style >= 0 && gen.style < (int)gen_names.size() ? gen_names[gen.style].c_str() : "";
    c.ptext_c(GS_X + GS_W / 2, GEN_Y + 7, name, 2, T_YEL);

    // VAR 0..100
    char b[24];
    std::snprintf(b, sizeof b, "VAR %d", gen.variation);
    nbox(c, GV_X, GEN_Y, GV_W, GEN_H, drag == GEN_VAR ? T_YEL : T_DIM, T_BLACK);
    c.ptext_c(GV_X + GV_W / 2, GEN_Y + 7, b, 2, drag == GEN_VAR ? T_HELD : T_WORD);

    // the seed: the piece's (BEFORE while the project before it plays), - none yet
    if (gen.before) std::snprintf(b, sizeof b, "BEFORE");
    else if (gen.made) std::snprintf(b, sizeof b, "%08X", (unsigned)gen.seed);
    else std::snprintf(b, sizeof b, "-");
    nbox(c, GD_X, GEN_Y, GD_W, GEN_H, T_DIM, T_BLACK);
    c.ptext_c(GD_X + GD_W / 2, GEN_Y + 7, b, 2, gen.before ? T_HELD : T_WORD);

    if (!gen_list)
        return;
    int n = (int)gen_names.size(), h = 20 + n * GL_ROW;
    nbox(c, GS_X, GL_Y, GS_W, h, T_DIM, T_BLACK);
    for (int j = 0; j < n; j++)
    {
        int y = GL_Y + 10 + j * GL_ROW;
        if (gen_list_hover == j) c.box(GS_X + 2, y, GS_W - 4, GL_ROW, T_DIM);
        if (j == gen.style) c.box(GS_X + 14, y + 9, 8, 8, T_YEL);
        c.ptext(GS_X + 30, y + 6, gen_names[j].c_str(), 2, gen_list_hover == j ? T_YEL : T_WORD);
    }
}

void Panel::set_web(bool on) { menu_web = on; }

int Panel::menu_row_at(int x, int y) const
{
    if (x < MENU_X || x >= MENU_X + MENU_W)
        return -1;
    for (int r = 0; r < MENU_ROWS; r++)
        if (row_shown(r) && y >= row_y(r) && y < row_y(r) + ROW_H)
            return r;
    return -1;
}

int Panel::sub_at(int x, int y) const
{
    if (menu_sub == 1)
    {
        int j = (y - shell_sub_y() - 10) / SUB_ROW;
        if (x >= SUB_X && x < SUB_X + 232 && y >= shell_sub_y() + 10 && j >= 0 && j < 2)
            return j;
    }
    else if (menu_sub == 3)
    {
        int j = (y - track_sub_y() - 10) / SUB_ROW;
        if (x >= SUB_X && x < SUB_X + TRACK_SUB_W && y >= track_sub_y() + 10 && j >= 0 && j < 5)
            return j;
    }
    else if (menu_sub == 2)
        for (int j = 0; j < (int)inks.size(); j++)
        {
            int sx = SUB_X + 18 + j % INK_COLS * (INK_S + INK_GAP), sy = ink_sub_y() + 18 + j / INK_COLS * (INK_S + INK_GAP);
            if (x >= sx && x < sx + INK_S && y >= sy && y < sy + INK_S)
                return j;
        }
    return -1;
}

// a click with the menu open: a shell or an ink picked (the menu shuts), SHELL or INK opens its list, outside shuts it
bool Panel::menu_click(int x, int y)
{
    int j = sub_at(x, y);
    if (j >= 0 && menu_sub == 1)   // (NIGHT: TESSERA's shell, DAY: its day skin)
    {
        menu_open = false;
        j = j ? NSHELLS - 1 : 0;
        if (j != shell_)
        {
            set_shell(j);
            shell_req = j;
        }
        return false;
    }
    if (j >= 0 && menu_sub == 3)   // (a move with no place to go: nothing)
    {
        if ((j == 3 && track_now == 0) || (j == 4 && track_now == tracks_ - 1)) return false;
        menu_open = false;
        menu_sub = 0;
        track_req = {TR_COPY + j, track_now};
        return false;
    }
    if (j >= 0 && menu_sub == 2)
    {
        menu_open = false;
        if (j != ink_now)
            ink_now = ink_pending = ink_req = j;
        return false;
    }
    int r = menu_row_at(x, y);
    if (r == ROW_FM1)   // OFF or ON (a click elsewhere on the row: the other one); ON also takes it from another
    {
        int sg = fm1_seg_at(x);
        fm1_req = sg >= 0 ? sg : fm1_on && fm1_mine ? 0 : 1;
        menu_sub = 0;
        return false;
    }
    if (r == ROW_KEYS)   // OFF or ON (elsewhere on the row: the other one)
    {
        int sg = fm1_seg_at(x);
        bool on = sg >= 0 ? sg == 1 : !keys_on_;
        if (on != keys_on_)
        {
            set_keys(on);
            keys_req = on;
        }
        menu_sub = 0;
        return false;
    }
    if (r == ROW_KNOBS)   // SLOW, MID or FAST (elsewhere on the row: the next one, round)
    {
        static const char *const W3[3] = {"FAST", "MID", "SLOW"};
        int sg = words_at(x, W3, 3), sp = sg >= 0 ? KNOB_FAST - sg : (knob_speed_ + 1) % 3;
        if (sp != knob_speed_)
        {
            set_knob_speed(sp);
            knob_req = sp;
        }
        menu_sub = 0;
        return false;
    }
    if (r == ROW_KEYBED)   // FULL or SHORT (elsewhere on the row: the other one); the page relays it out
    {
        static const char *const W2[2] = {"SHORT", "FULL"};
        int sg = words_at(x, W2, 2);
        bool sh = sg >= 0 ? sg == 0 : !keys_short;
        if (sh != keys_short)
            keybed_req = sh;
        menu_sub = 0;
        return false;
    }
    if (r == ROW_HOVER)   // OFF or ON (elsewhere on the row: the other one)
    {
        int sg = fm1_seg_at(x);
        bool on = sg >= 0 ? sg == 1 : !hover_help_;
        if (on != hover_help_)
        {
            set_hover_help(on);
            hover_req = on;
        }
        menu_sub = 0;
        return false;
    }
    if (r == ROW_LISTEN)   // < and > step the channel, the value turns it OFF or on again
    {
        int sg = listen_seg_at(x), ch = listen_ch;
        if (sg == 0) ch = ch > 0 ? ch - 1 : 0;
        else if (sg == 2) ch = ch < 16 ? ch + 1 : 16;
        else if (sg == 1) ch = ch ? 0 : listen_last;
        if (sg >= 0 && ch != listen_ch)
        {
            set_listen(ch);
            listen_req = ch;
        }
        menu_sub = 0;
        return false;
    }
    if (r == ROW_MANUAL)   // the Cosmati manual in the browser (the window opens it: FILE_MANUAL)
    {
        file_req = FILE_MANUAL;
        menu_open = false;
        menu_sub = 0;
        return false;
    }
    if (r == ROW_SAMPLES)   // FOLDER... (the right): the window's folder picker (FILE_FOLDER); EMBED: on or off
    {
        int f_l = SEG_RIGHT - seg_w("FOLDER..."), e_r = f_l - 4, e_l = e_r - seg_w("EMBED"), b_r = e_l - 4,
            b_l = b_r - seg_w("BROWSE");
        if (x >= b_l && x < b_r)   // (BROWSE: the SAMPLES browser, samples 5)
        {
            menu_open = false;
            samples_toggle();
        }
        else if (x >= f_l && x < SEG_RIGHT)
        {
            file_req = FILE_FOLDER;
            menu_open = false;
        }
        else if (x >= e_l && x < e_r)
        {
            embed_on_ = !embed_on_;
            embed_req = embed_on_;
            note(embed_on_ ? "SAMPLES SAVED IN THE DAW PROJECT (UP TO 32 MB)"
                           : "SAMPLES NOT IN THE DAW PROJECT: THEIR FILES ARE FOUND AGAIN");
        }
        menu_sub = 0;
        return false;
    }
    if (r == ROW_OUTS)   // STEREO (the right) or MONO: the setting; the ports change when the DAW loads Cosmati again
    {
        int st_l = SEG_RIGHT - seg_w("STEREO"), mo_r = st_l - 4, mo_l = mo_r - seg_w("MONO");
        int pick = x >= st_l && x < SEG_RIGHT ? 0 : x >= mo_l && x < mo_r ? 1 : -1;
        if (pick >= 0 && (pick == 1) != outs_mono_)
        {
            outs_mono_ = pick == 1;
            outs_req = pick;
            if (outs_mono_ != outs_live_)
                note(outs_mono_ ? "TRACK OUTPUTS MONO WHEN THE DAW LOADS COSMATI AGAIN"
                                : "TRACK OUTPUTS STEREO WHEN THE DAW LOADS COSMATI AGAIN");
        }
        menu_sub = 0;
        return false;
    }
    if (r == ROW_CLOCK)   // OFF: both off; MIDI, PULSE: that one on or off again
    {
        int sg = clock_seg_at(x), bits = sg == 0 ? 0 : sg > 0 ? clock_bits_ ^ sg : clock_bits_;
        if (bits != clock_bits_)
        {
            clock_bits_ = bits;
            clock_req = bits;
            if (sg == 1 && (bits & 1))   // (MIDI on: where it goes out; PULSE on: what the port carries)
                note(clock_standalone_ ? "MIDI CLOCK AND START FROM THE NEXT PLAY"
                                       : "MIDI CLOCK: THE STANDALONE APP ONLY (IN A DAW, THE DAW'S)");
            else if (sg == 2 && (bits & 2))
                note("CLOCK OUTPUT: 4 PULSES A BEAT LEFT, RESET RIGHT");
        }
        menu_sub = 0;
        return false;
    }
    if (r == ROW_SPLIT)   // < and > move it an octave (a C, 12..108)
    {
        int sg = listen_seg_at(x), n = split_note + (sg == 0 ? -12 : sg == 2 ? 12 : 0);
        if (n >= 12 && n <= 108 && n != split_note)
        {
            split_note = n;
            split_req = n;
        }
        menu_sub = 0;
        return false;
    }
    if (r == ROW_MODE)   // FM-1, WIDE or TALL (elsewhere on the row: nothing)
    {
        int m = mode_seg_at(x);
        if (m >= 0 && m != mode_now())
        {
            set_tall(m == MODE_TALL);   // (at once; the window follows)
            set_expanded(m != MODE_FM1);
            mode_req = m;
        }
        if (m >= 0)
            menu_open = false;
        menu_sub = 0;
        return false;
    }
    if (r == ROW_SIZE)   // a preset (the size now: nothing to ask; elsewhere on the row: nothing)
    {
        int pct = size_seg_at(x);
        if (pct > 0 && pct != size_now)
            size_req = pct;
        if (pct > 0)
            menu_open = false;   // (picked: the window changes size)
        menu_sub = 0;
        return false;
    }
    if (r == ROW_SHELL) menu_sub = menu_sub == 1 ? 0 : 1;
    else if (r == ROW_INK) menu_sub = menu_sub == 2 ? 0 : 2;
    else if (r == ROW_TRACK) menu_sub = menu_sub == 3 ? 0 : 3;
    else if (r < 0) menu_open = false;   // (ABOUT: nothing to pick)
    sub_hover = -1;
    return false;
}

int Panel::size_seg_at(int x) const
{
    int right = SEG_RIGHT, ch[5], n = size_choices(expanded_, size_now, ch);
    for (int i = 0; i < n; i++)   // (right to left, as drawn)
    {
        char t[8];
        std::snprintf(t, sizeof t, "%d", ch[i]);
        int l = right - seg_w(t);
        if (x >= l && x < right) return ch[i];
        right = l - 4;
    }
    return -1;
}

int Panel::mode_seg_at(int x) const
{
    static const char *const SEG[3] = {"TALL", "WIDE", "FM-1"};   // (right to left, as drawn)
    static const int MODE[3] = {MODE_TALL, MODE_WIDE, MODE_FM1};
    int right = SEG_RIGHT;
    for (int i = 0; i < 3; i++)
    {
        int l = right - seg_w(SEG[i]);
        if (x >= l && x < right) return MODE[i];
        right = l - 4;
    }
    return -1;
}

void Panel::scale(const uint32_t *px, uint32_t *out, int w, int h, int pct)
{
    const int ow = w * pct / 100, oh = h * pct / 100;
    if (pct == 100)
    {
        std::memcpy(out, px, sizeof(uint32_t) * w * h);
        return;
    }
    // each window pixel: the 1:1 pixels under its two quarter points, across and down
    auto q = [pct](int o, int k) { return (4 * o + k) * 100 / (4 * pct); };
    std::vector<int> xa(ow), xb(ow);
    for (int x = 0; x < ow; x++) xa[x] = q(x, 1), xb[x] = q(x, 3);
    for (int y = 0; y < oh; y++)
    {
        const uint32_t *ra = px + q(y, 1) * w, *rb = px + q(y, 3) * w;
        uint32_t *o = out + y * ow;
        for (int x = 0; x < ow; x++)
        {
            uint32_t p0 = ra[xa[x]], p1 = ra[xb[x]], p2 = rb[xa[x]], p3 = rb[xb[x]];
            if (p0 == p1 && p0 == p2 && p0 == p3) { o[x] = p0; continue; }
            uint32_t r = ((p0 >> 16 & 255) + (p1 >> 16 & 255) + (p2 >> 16 & 255) + (p3 >> 16 & 255) + 2) / 4;
            uint32_t g = ((p0 >> 8 & 255) + (p1 >> 8 & 255) + (p2 >> 8 & 255) + (p3 >> 8 & 255) + 2) / 4;
            uint32_t b = ((p0 & 255) + (p1 & 255) + (p2 & 255) + (p3 & 255) + 2) / 4;
            o[x] = 0xFF000000u | r << 16 | g << 8 | b;
        }
    }
}

int Panel::crisp_rects(int pct, Crisp r[2]) const
{
    if (pct <= 100 || pct % 100 == 0 || menu_open || pal_open || smp_open || map_open || props_on || ctx_kind || drop_on || entry_on)
        return 0;
    const int k = 2 * pct / 100;   // (a screen pixel k / 2 window pixels: 125 % 1, 150 % 1.5, 175 % 1.5)
    int n = 0;
    auto add = [&](int sx, int sy, int sw, int sh) {
        Crisp &c = r[n++];
        c.sx = sx, c.sy = sy, c.sw = sw, c.sh = sh, c.k = k;
        c.bx = sx * pct / 100, c.by = sy * pct / 100;
        c.bw = (sx + sw) * pct / 100 - c.bx, c.bh = (sy + sh) * pct / 100 - c.by;
        c.dx = c.bx + (c.bw - sw * k / 2) / 2, c.dy = c.by + (c.bh - sh * k / 2) / 2;
    };
    const int inset = SCREEN_S / 32;
    add(SCREEN_X + inset, SCREEN_Y + inset, TESS_SCREEN, TESS_SCREEN);
    if (expanded() && t2_shown_) add(T2_X + T2_IN, T2_Y + T2_IN, TESS_TRACKS_W, TESS_TRACKS_H);
    return n;
}

void Panel::crisp_paint(const uint32_t *px, uint32_t *out, int ow, int pct) const
{
    Crisp r[2];
    const int n = crisp_rects(pct, r), w = width();
    for (int i = 0; i < n; i++)
    {
        const Crisp &c = r[i];
        for (int y = c.by; y < c.by + c.bh; y++)   // (each window pixel the screen pixel under it: no blur, no gap)
        {
            uint32_t *o = out + (size_t)y * ow;
            const uint32_t *row = px + (size_t)(c.sy + (y - c.by) * c.sh / c.bh) * w + c.sx;
            for (int x = c.bx; x < c.bx + c.bw; x++)
                o[x] = row[(x - c.bx) * c.sw / c.bw];
        }
    }
}

void Panel::to_panel(int wx, int wy, int pct, int &x, int &y) const
{
    Crisp r[2];
    const int n = crisp_rects(pct, r);
    for (int i = 0; i < n; i++)
    {
        const Crisp &c = r[i];
        if (wx < c.bx || wx >= c.bx + c.bw || wy < c.by || wy >= c.by + c.bh) continue;
        x = c.sx + (wx - c.bx) * c.sw / c.bw;   // (crisp_paint's pixel there)
        y = c.sy + (wy - c.by) * c.sh / c.bh;
        return;
    }
    x = wx * 100 / pct, y = wy * 100 / pct;
}

int Panel::listen_seg_at(int x) const
{
    for (int i = 0; i < 3; i++)
        if (x >= SEG_RIGHT - LISTEN_SEG[i][1] && x < SEG_RIGHT - LISTEN_SEG[i][0]) return i;
    return -1;
}

int Panel::fm1_seg_at(int x) const
{
    int on_l = SEG_RIGHT - seg_w("ON"), off_r = on_l - 4, off_l = off_r - seg_w("OFF");
    if (x >= on_l && x < SEG_RIGHT) return 1;
    if (x >= off_l && x < off_r) return 0;
    return -1;
}

// the keys' jobs on this page (tess_view_t.key_short): a tiny label in the Mono face just over each key that has one
void Panel::draw_key_labels(uint32_t *px, uint32_t col)
{
    Canvas c{px, width(), height()};
    for (const Key &k : keys)
    {
        const char *t = key_short[k.k];
        if (t[0]) c.ptext_c(k.cx, k.cy - kh / 2 - 9, t, 1, col);
    }
}

// ---- the screen's zones (tess_view_t.zones): where the page put its values, rows and keys; TRACKS' (EXPANDED)
int Panel::zone2_at(int x, int y) const
{
    if (!expanded() || menu_open) return -1;
    int sx = x - (T2_X + T2_IN), sy = y - (T2_Y + T2_IN);
    if (sx < 0 || sy < 0 || sx >= TESS_TRACKS_W || sy >= TESS_TRACKS_H) return -1;
    for (size_t i = 0; i < zones2.size(); i++)
    {
        const tess_zone_t &z = zones2[i];
        if (sx >= z.x && sx < z.x + z.w && sy >= z.y && sy < z.y + z.h) return (int)i;
    }
    return -1;
}

void Panel::drop_at(int x, int y, int &track, int &sx, int &sy) const
{
    track = sx = sy = -1;
    int z2 = zone2_at(x, y);
    if (z2 >= 0)   // a TRACKS row: its track (its name, M S L, its level)
    {
        const tess_zone_t &z = zones2[(size_t)z2];
        const bool row_kind = z.kind == TESS_ZONE_TRACK || z.kind == TESS_ZONE_MUTE || z.kind == TESS_ZONE_SOLO ||
                              z.kind == TESS_ZONE_LEVEL || z.kind == TESS_ZONE_PAN || z.kind == TESS_ZONE_TLOCK;
        if (row_kind && z.row >= 0 && z.row < tracks_) track = z.row;
        return;
    }
    if (on_screen(x, y)) sx = x - (SCREEN_X + SCREEN_S / 32), sy = y - (SCREEN_Y + SCREEN_S / 32);
}

bool Panel::on_screen(int x, int y) const   // (x, y) on the FM-1's screen
{
    int sx = x - (SCREEN_X + SCREEN_S / 32), sy = y - (SCREEN_Y + SCREEN_S / 32);
    return !(native() && menu_open) && sx >= 0 && sy >= 0 && sx < TESS_SCREEN && sy < TESS_SCREEN;
}

int Panel::zone_at(int x, int y) const
{
    if (native() && menu_open) return -1;
    int sx = x - (SCREEN_X + SCREEN_S / 32), sy = y - (SCREEN_Y + SCREEN_S / 32);
    if (sx < 0 || sy < 0 || sx >= TESS_SCREEN || sy >= TESS_SCREEN) return -1;
    for (size_t i = 0; i < zones.size(); i++)
    {
        const tess_zone_t &z = zones[i];
        if (sx >= z.x && sx < z.x + z.w && sy >= z.y && sy < z.y + z.h) return (int)i;
    }
    return -1;
}

int Panel::zone_like(const tess_zone_t &z) const
{
    for (size_t i = 0; i < zones.size(); i++)
        if (zones[i].kind == z.kind && zones[i].role == z.role && zones[i].vrole == z.vrole && zones[i].row == z.row)
            return (int)i;
    return -1;
}

// NOTES' roll (TESS_ZONE_ROLL): the core reads the step and the pitch from the place, so it goes in the zone's x, y (in
// screen pixels); any other zone as it is
int Panel::slider_at(const tess_zone_t &z, int x) const   // where x is across a bar, 0..1000
{
    int at = x - (SCREEN_X + SCREEN_S / 32) - z.x - 2, w = z.w - 4;   // (inside its outline, a cell each side)
    return w <= 0 ? 0 : at <= 0 ? 0 : at >= w ? 1000 : at * 1000 / w;
}

int Panel::place_at(const tess_zone_t &z, int x, int y) const   // where (x, y) is on a map: across << 11 | down, 0..1000
{
    int ax = slider_at(z, x), at = y - (SCREEN_Y + SCREEN_S / 32) - z.y - 2, h = z.h - 4;
    int ay = h <= 0 ? 0 : at <= 0 ? 0 : at >= h ? 1000 : at * 1000 / h;
    return ax << 11 | ay;
}

tess_zone_t Panel::zone_here(int zi, int x, int y) const
{
    tess_zone_t z = zones[zi];
    if (z.kind == TESS_ZONE_ROLL)
        z.x = (uint16_t)(x - (SCREEN_X + SCREEN_S / 32)), z.y = (uint16_t)(y - (SCREEN_Y + SCREEN_S / 32));
    return z;
}

// the screen's column a knob turns (role 3..6: KNOB 1..4), its name and value; none on this page: nullptr
const tess_zone_t *Panel::knob_zone(int role) const
{
    for (auto &z : zones)
        if (z.kind == TESS_ZONE_KNOB && z.role == role && z.name[0])
            return &z;
    return nullptr;
}

// ---- a right-click's menu (Cosmati audit G2)
namespace
{
const int CTX_W = 230, CTX_RH = 28, CTX_IN = 12, CTX_GAP = 24;   // (J1: a row's text CTX_IN in from the card's edge,
                                                                // its key as far in from the other, CTX_GAP between)
const int CTX_SEP = 6;   // (J2: a group's line takes CTX_SEP more: 2 px of dots, 3 px clear either side of them past
                         // the 2 px under a row's bar)
}
void Panel::ctx_open(int kind, int x, int y)
{
    static const char *const VAL[] = {"HELP", "DEFAULT", "COPY VALUE", "PASTE VALUE", "RANDOM", "TYPE A VALUE", "LOCK",
                                      "DICE THE PAGE", "PUT BACK"};
    static const char *const TRK[] = {"SOUNDS...", "COPY TRACK", "PASTE TRACK", "PASTE SOUND", "MOVE UP", "MOVE DOWN",
                                      "MUTATE", "PUT BACK", "PROPERTIES...", "RENAME..."};
    // (J1) their keys, as the keyboard has them (shortcut(), key(), the mouse); "" none
    static const char *const VAL_KEY[] = {"", "DOUBLE-CLICK", "", "", "", "CTRL+CLICK", "", "CTRL+R", ""};
    static const char *const TRK_KEY[] = {"CTRL+B", "CTRL+C", "CTRL+V", "CTRL+SHIFT+V", "ALT+UP", "ALT+DOWN",
                                          "CTRL+SHIFT+R", "", "", ""};
    static_assert(sizeof VAL_KEY == sizeof VAL && sizeof TRK_KEY == sizeof TRK, "a key a row");
    static const char *const GRID[] = {"AUTO", "DROP THIS SECTION", "PIECE: VERSION", "PIECE: SHOWCASE", "PIECE: ROCKERS",
                                       "PIECE: ROOTS", "PIECE: STEPPERS", "PIECE: TECHNO", "PIECE: HOUSE",
                                       "PIECE: DUB TECHNO", "PIECE: DNB", "PIECE: BREAKS", "PIECE: GARAGE",
                                       "PIECE: ELECTRO", "PIECE: HIP-HOP", "THROW ON EXITS"};   // (entries.c DUB_FORMS'
                                       // order: zones_test; THROW: TESS_ZA_DUB's TESS_DUB_THROW, ENTRIES THROW turned)
    ctx_row.clear();
    ctx_key.clear();
    if (kind == CTX_VALUE)
        for (int i = 0; i < (int)(sizeof VAL / sizeof *VAL); i++) ctx_row.push_back(VAL[i]), ctx_key.push_back(VAL_KEY[i]);
    else if (kind == CTX_GRID && !(ctx_zone.row & 0x100))
    {   // (a drum or ATLAS track's cell: AUTO, then each part, "(OUT)" when out there; a click turns it; entries.c)
        static const char *const ATLAS[4] = {"KICK", "SNARE", "HAT", "PART 4"};   // (entries.c entries_part_name)
        static const char *const LANE[8] = {"KICK", "SNARE", "CLAP", "HATCL", "HATOP", "TOM", "RIM", "BELL"};
        const int n = ctx_zone.vrole == 4 ? 4 : ctx_zone.vrole == 8 ? 8 : 0;   // (the zone's: its parts, those out)
        const unsigned out = (uint8_t)ctx_zone.role;
        char t[24];
        std::snprintf(t, sizeof t, "T%d SECTION %c", (ctx_zone.row & 15) + 1, 'A' + (ctx_zone.row & 0xFF) / 16);
        ctx_row.push_back(t);
        ctx_row.push_back("AUTO");
        for (int i = 0; i < n; i++) ctx_row.push_back(std::string(n == 4 ? ATLAS[i] : LANE[i]) + (out >> i & 1 ? "  (OUT)" : ""));
    }
    else if (kind == CTX_GRID)
    {
        char t[24];
        std::snprintf(t, sizeof t, "SECTION %c", 'A' + (ctx_zone.row & 0xFF));   // (whose: its letter over the rows)
        ctx_row.push_back(t);
        for (const char *r : GRID) ctx_row.push_back(r);
    }
    else
        for (int i = 0; i < (int)(sizeof TRK / sizeof *TRK); i++)
            ctx_row.push_back(TRK[i]), ctx_key.push_back(i == 0 && !native() ? "" : TRK_KEY[i]);   // (Ctrl+B: TESSERA's
                                                                                            // shell only, as shortcut())
    ctx_key.resize(ctx_row.size());   // (GRID: none)
    if (kind == CTX_VALUE && ctx_locked)
        ctx_row[6] = "UNLOCK";
    if (kind == CTX_TRACK)
    {
        char t[24];
        std::snprintf(t, sizeof t, "T%d", ctx_track + 1);   // (whose: its number over the rows)
        ctx_row.insert(ctx_row.begin(), t);
        ctx_key.insert(ctx_key.begin(), "");
        if (samples_undo_ == ctx_track)   // (the last sample drop on it: undone here)
            ctx_row.push_back("UNDO SAMPLES"), ctx_key.push_back("");
        if (ctx_track < 32 && (samples_missing_ >> ctx_track & 1))   // (pads whose files were not found: a folder to
            ctx_row.push_back("FIND MISSING..."), ctx_key.push_back("");   // look in, FILE_RELINK)
    }
    ctx_hot.assign(ctx_row.size(), -1);   // (J5: each row's letter: the first in its name no row above has; a GRID's
    {                                     // PIECE forms from the form's name, after the colon)
        std::string used;
        const bool head = kind == CTX_TRACK || kind == CTX_GRID;
        for (size_t r = head ? 1 : 0; r < ctx_row.size(); r++)
        {
            const std::string &n = ctx_row[r];
            size_t from = n.find(": ");
            from = from == std::string::npos ? 0 : from + 2;
            for (int pass = 0; pass < 2 && ctx_hot[r] < 0; pass++)
                for (size_t i = pass ? 0 : from; i < n.size(); i++)
                    if (n[i] >= 'A' && n[i] <= 'Z' && used.find(n[i]) == std::string::npos)
                    {
                        ctx_hot[r] = (int)i;
                        used += n[i];
                        break;
                    }
        }
    }
    // (J2) the groups: HELP DEFAULT | COPY PASTE | RANDOM TYPE LOCK | DICE PUT BACK; T3 | SOUNDS | COPY PASTE PASTE SOUND
    // | MOVE UP MOVE DOWN | MUTATE PUT BACK; SECTION A | AUTO | DROP THIS SECTION | the PIECE forms | THROW ON EXITS
    ctx_sep = kind == CTX_VALUE ? std::vector<int>{1, 3, 6} : kind == CTX_GRID && !(ctx_zone.row & 0x100) ? std::vector<int>{0, 1}
            : kind == CTX_GRID ? std::vector<int>{0, 1, 2, 7, 15}
                                                                               : std::vector<int>{0, 1, 4, 6, 8};   // (J12: PROPERTIES... a group of its own)
    if (kind == CTX_TRACK && ctx_row.size() > 11) ctx_sep.push_back(10);   // (UNDO SAMPLES, FIND MISSING...: their own too)
    drop_on = drop_req = false;   // (a word value's list: shut)
    ctx_w = CTX_W;   // (J1: wide enough for the longest row and the longest key, a gap between)
    {
        int tw = 0, kw = 0;
        for (size_t i = 0; i < ctx_row.size(); i++)
        {
            tw = std::max(tw, Canvas::ptext_w(ctx_row[i].c_str(), 2));
            if (!ctx_key[i].empty()) kw = std::max(kw, Canvas::ptext_w(ctx_key[i].c_str(), 2));
        }
        if (kw) ctx_w = std::max(ctx_w, CTX_IN + tw + CTX_GAP + kw + CTX_IN);
    }
    int h = (int)ctx_row.size() * CTX_RH + (int)ctx_sep.size() * CTX_SEP + 8;
    ctx_x = x + ctx_w > width() - 8 ? width() - 8 - ctx_w : x;
    ctx_y = y + h > height() - 8 ? height() - 8 - h : y;
    ctx_kind = kind;
    ctx_hover = -1;
    drag = NONE;
    input.changed = true;
}
int Panel::ctx_top(int r) const
{
    int n = 0;
    for (int s : ctx_sep) n += s < r;
    return ctx_y + 4 + r * CTX_RH + n * CTX_SEP;
}
int Panel::ctx_row_mid(int r) const { return ctx_top(r) + CTX_RH / 2 - 1; }
int Panel::ctx_row_at(int x, int y) const
{
    if (!ctx_kind || x < ctx_x || x >= ctx_x + ctx_w || y < ctx_y + 4) return -1;
    int r = -1;
    for (int i = 0; i < (int)ctx_row.size(); i++)   // (a group's line: no row)
        if (y >= ctx_top(i) && y < ctx_top(i) + CTX_RH) r = i;
    if (r < 0 || r >= (int)ctx_row.size()) return -1;
    if ((ctx_kind == CTX_TRACK || ctx_kind == CTX_GRID) && r == 0) return -1;   // (the track's number, the letter: no job)
    if (ctx_kind == CTX_GRID) return r;
    if (ctx_kind == CTX_VALUE && r == 3 && clip_value.empty()) return -1;   // (PASTE VALUE: nothing copied yet)
    if (ctx_row[r] == "PUT BACK" && !dice_back) return -1;   // (PUT BACK: no DICE or MUTATE to put back)
    return r;
}
bool Panel::ctx_row_on(int r) const
{
    return ctx_kind && r >= 0 && r < (int)ctx_row.size() && ctx_row_at(ctx_x + 4, ctx_top(r) + 2) == r;
}
void Panel::ctx_do(int r)
{
    if (ctx_kind == CTX_VALUE)
    {
        switch (r)
        {
        case 0: zone_act(ctx_zone, TESS_ZA_HELP, 0); break;
        case 1: zone_act(ctx_zone, TESS_ZA_DOUBLE, 0); break;   // (a double-click: its default)
        case 2: clip_value = ctx_zone.value, note("COPIED " + clip_value); break;
        case 3:
        {
            PanelInput::Typed t{ctx_zone, {}};
            std::snprintf(t.text, sizeof t.text, "%s", clip_value.c_str());
            input.typed.push_back(t);
            break;
        }
        case 4: zone_act(ctx_zone, TESS_ZA_RANDOM, 0); break;
        case 5: entry_on = true, entry_find = false, entry_zone = ctx_zone, entry_text.clear(); break;
        case 6: zone_act(ctx_zone, TESS_ZA_LOCK, 0); break;
        case 7: zone_act(tess_zone_t{}, TESS_ZA_DICE, 0), note("DICED THE PAGE"); break;
        case 8: zone_act(tess_zone_t{}, TESS_ZA_DICE, -1), note("PUT BACK"); break;
        default: break;
        }
    }
    else if (ctx_kind == CTX_GRID && r == 1)
        zone_act(ctx_zone, TESS_ZA_HELP, 0);   // (AUTO: the column, as a right-click on the head did)
    else if (ctx_kind == CTX_GRID && r >= 2 && !(ctx_zone.row & 0x100))
        zone_act(ctx_zone, TESS_ZA_PART, r - 2);   // (a cell's: its drum part n out there, or back in)
    else if (ctx_kind == CTX_GRID && r == (int)ctx_row.size() - 1)
        zone_act(ctx_zone, TESS_ZA_DUB, TESS_DUB_THROW);   // (THROW ON EXITS: ENTRIES THROW on, or off)
    else if (ctx_kind == CTX_GRID && r >= 2)
        zone_act(ctx_zone, TESS_ZA_DUB, r - 2);   // (0 DROP THIS SECTION, 1.. a dub or genre FORM for the piece)
    else if (ctx_kind == CTX_TRACK && r == 1)   // SOUNDS...: that track's sounds in the browser
        open_browser(ctx_track);
    else if (ctx_kind == CTX_TRACK && r >= 2 && r <= 6)
        track_req = {TR_COPY + (r - 2), ctx_track};
    else if (ctx_kind == CTX_TRACK && r == 9)   // PROPERTIES...: that track's card (J12)
        props_open_track(ctx_track);
    else if (ctx_kind == CTX_TRACK && r == 10)   // RENAME...: the FM-1 screen's NAME for that track (typed, Enter OK)
        track_req = {TR_RENAME, ctx_track};
    else if (ctx_kind == CTX_TRACK && r >= 11 && ctx_row[(size_t)r] == "UNDO SAMPLES")   // its last sample drop undone
        track_req = {TR_UNDO_SAMPLES, ctx_track};
    else if (ctx_kind == CTX_TRACK && r >= 11)   // FIND MISSING...: a folder to look in (the window's picker)
        file_req = FILE_RELINK;
    else if (ctx_kind == CTX_TRACK && r >= 7)   // MUTATE that track, or PUT BACK
    {
        tess_zone_t z{};
        z.kind = TESS_ZONE_TRACK, z.row = (int16_t)ctx_track;
        zone_act(z, TESS_ZA_DICE, r == 7 ? MUTATE_PCT : -1);
        char said[24];
        std::snprintf(said, sizeof said, r == 7 ? "MUTATED T%d" : "PUT BACK T%d", ctx_track + 1);
        note(said);
    }
    input.changed = true;
}
void Panel::ctx_draw(uint32_t *px)
{
    Canvas c{px, width(), height()};
    const uint32_t YEL = ink_hot, WORD = ink_word, DIM = ink_dim, BLACK = ink_card;
    int h = (int)ctx_row.size() * CTX_RH + (int)ctx_sep.size() * CTX_SEP + 8;
    c.box(ctx_x, ctx_y, ctx_w, h, BLACK);
    c.box(ctx_x, ctx_y, ctx_w, 2, YEL), c.box(ctx_x, ctx_y + h - 2, ctx_w, 2, YEL);
    c.box(ctx_x, ctx_y, 2, h, YEL), c.box(ctx_x + ctx_w - 2, ctx_y, 2, h, YEL);
    for (int r = 0; r < (int)ctx_row.size(); r++)
    {
        int y = ctx_top(r);
        if (std::find(ctx_sep.begin(), ctx_sep.end(), r) != ctx_sep.end() && r + 1 < (int)ctx_row.size())
            dotted(c, ctx_x + 8, ctx_x + ctx_w - 8, y + CTX_RH + 1, DIM);   // (J2: the group ends here)
        bool head = (ctx_kind == CTX_TRACK || ctx_kind == CTX_GRID) && r == 0, off = !head && ctx_row_at(ctx_x + 4, y + 4) < 0;
        if (r == ctx_hover && !off && !head) c.box(ctx_x + 4, y, ctx_w - 8, CTX_RH - 2, YEL);
        c.ptext(ctx_x + CTX_IN, y + 7, ctx_row[r].c_str(), 2, head ? YEL : off ? DIM : r == ctx_hover ? BLACK : WORD);
        if (!head && r < (int)ctx_hot.size() && ctx_hot[r] >= 0)   // (J5: its letter underlined, 2 px under the text)
        {
            const std::string pre = ctx_row[r].substr(0, (size_t)ctx_hot[r]), ch = ctx_row[r].substr((size_t)ctx_hot[r], 1);
            const int ux = ctx_x + CTX_IN + (pre.empty() ? 0 : Canvas::ptext_w(pre.c_str(), 2) + 2);
            c.box(ux, y + 7 + 14 + 2, Canvas::ptext_w(ch.c_str(), 2), 2, off ? DIM : r == ctx_hover ? BLACK : WORD);
        }
        if (r < (int)ctx_key.size() && !ctx_key[r].empty())   // (J1: its key, right-aligned, DIM; black on the lit bar)
            c.ptext(ctx_x + ctx_w - CTX_IN - Canvas::ptext_w(ctx_key[r].c_str(), 2), y + 7, ctx_key[r].c_str(), 2,
                    r == ctx_hover && !off ? BLACK : DIM);
    }
}

// a word value's list (Cosmati audit J11): a card under the value (above it when there is no room below), 2 px edge
// with its corners cut, the words in even columns of DROP_ROWS at most. A word's bar DROP_BAR tall every DROP_LH, its
// text 3 px in from the bar's top and bottom and DROP_IN from its left (the pixel rules: an inverted bar keeps a clear
// pixel round its text; nothing touches an edge); the card's edge, then 2 px of black, round the bars
namespace
{
const int DROP_LH = 22, DROP_BAR = 20, DROP_IN = 6, DROP_PAD = 4, DROP_GAP = 4;
}
void Panel::drop_show(const tess_zone_t &z, const std::vector<std::string> &words, int cur)
{
    int zi = zone_like(z);
    if (words.empty() || zi < 0)   // (no words: the click as before; the value gone from the screen: nothing)
    {
        if (zi >= 0) zone_act(z, TESS_ZA_CLICK, 0);
        return;
    }
    const tess_zone_t &zn = zones[zi];
    drop_zone = zn;
    drop_word.assign(words.begin(), words.begin() + (words.size() > (size_t)DROP_MAX ? (size_t)DROP_MAX : words.size()));
    const int n = (int)drop_word.size(), cols = (n + DROP_ROWS - 1) / DROP_ROWS, rows = (n + cols - 1) / cols;
    drop_rn = rows;   // (the columns even: 13 words 7 and 6, not 12 and 1)
    drop_cur = cur >= 0 && cur < n ? cur : -1;
    drop_sel = drop_cur >= 0 ? drop_cur : 0;
    int tw = 0;
    for (const std::string &w : drop_word)
    {
        int t = Canvas::ptext_w(w.c_str(), 2);
        if (t > tw) tw = t;
    }
    drop_cw = tw + 2 * DROP_IN;
    if (cols == 1 && drop_cw < zn.w - 2 * DROP_PAD) drop_cw = zn.w - 2 * DROP_PAD;   // (one column: as wide as the value)
    drop_w = 2 * DROP_PAD + cols * drop_cw + (cols - 1) * DROP_GAP;
    drop_h = 2 * DROP_PAD + rows * DROP_LH - (DROP_LH - DROP_BAR);
    const int ox = SCREEN_X + SCREEN_S / 32, oy = SCREEN_Y + SCREEN_S / 32;
    drop_x = ox + zn.x, drop_y = oy + zn.y + zn.h + 1;
    if (drop_y + drop_h > height() - 4) drop_y = oy + zn.y - 1 - drop_h;   // (no room under it: over it)
    if (drop_y < 4) drop_y = height() - 4 - drop_h < 4 ? 4 : height() - 4 - drop_h;
    if (drop_x + drop_w > width() - 4) drop_x = width() - 4 - drop_w;
    if (drop_x < 4) drop_x = 4;
    drop_on = true;
    hover_send(nullptr);
    input.changed = true;
}
bool Panel::drop_place(int i, int &x, int &y) const
{
    if (!drop_on || i < 0 || i >= (int)drop_word.size()) return false;
    x = drop_x + DROP_PAD + (i / drop_rn) * (drop_cw + DROP_GAP) + drop_cw / 2;
    y = drop_y + DROP_PAD + (i % drop_rn) * DROP_LH + DROP_BAR / 2;
    return true;
}
int Panel::drop_at(int x, int y) const
{
    if (!drop_on || x < drop_x + DROP_PAD || y < drop_y + DROP_PAD) return -1;
    int col = (x - drop_x - DROP_PAD) / (drop_cw + DROP_GAP), r = (y - drop_y - DROP_PAD) / DROP_LH;
    if ((x - drop_x - DROP_PAD) % (drop_cw + DROP_GAP) >= drop_cw || (y - drop_y - DROP_PAD) % DROP_LH >= DROP_BAR ||
        r >= drop_rn)
        return -1;
    int i = col * drop_rn + r;
    return i < (int)drop_word.size() ? i : -1;
}
void Panel::drop_pick(int i)
{
    if (i >= 0 && i < (int)drop_word.size() && i != drop_cur)   // (as the word typed for the value: tess_core_zone_type)
    {
        PanelInput::Typed t{drop_zone, {}};
        std::snprintf(t.text, sizeof t.text, "%s", drop_word[i].c_str());
        input.typed.push_back(t);
    }
    drop_on = click_known = false;   // (the next click on the value a new one, not the second of a double-click)
    input.changed = true;
}
void Panel::drop_draw(uint32_t *px)
{
    Canvas c{px, width(), height()};
    const uint32_t HOT = ink_hot, WORD = ink_word, BG = ink_card, EDGE = ink_edge;
    const tess_zone_t &z = drop_zone;
    {   // the value boxed, two pixels (as a value's typed box has it)
        int zx = SCREEN_X + SCREEN_S / 32 + z.x, zy = SCREEN_Y + SCREEN_S / 32 + z.y;
        c.box(zx, zy, z.w, 2, EDGE), c.box(zx, zy + z.h - 2, z.w, 2, EDGE);
        c.box(zx, zy, 2, z.h, EDGE), c.box(zx + z.w - 2, zy, 2, z.h, EDGE);
    }
    const int x = drop_x, y = drop_y, w = drop_w, h = drop_h;
    c.box(x + 2, y + 2, w - 4, h - 4, BG);   // (the corners cut: what is under the card shows there)
    c.box(x + 2, y, w - 4, 2, HOT), c.box(x + 2, y + h - 2, w - 4, 2, HOT);
    c.box(x, y + 2, 2, h - 4, HOT), c.box(x + w - 2, y + 2, 2, h - 4, HOT);
    for (int i = 0; i < (int)drop_word.size(); i++)
    {
        const int bx = x + DROP_PAD + (i / drop_rn) * (drop_cw + DROP_GAP), by = y + DROP_PAD + (i % drop_rn) * DROP_LH;
        const bool now = i == drop_cur, sel = i == drop_sel;
        if (now)   // the word the value has: an inverted bar
            c.box(bx, by, drop_cw, DROP_BAR, HOT);
        else if (sel)   // the cursor: a hairline round the bar
        {
            c.box(bx, by, drop_cw, 1, HOT), c.box(bx, by + DROP_BAR - 1, drop_cw, 1, HOT);
            c.box(bx, by, 1, DROP_BAR, HOT), c.box(bx + drop_cw - 1, by, 1, DROP_BAR, HOT);
        }
        c.ptext(bx + DROP_IN, by + (DROP_BAR - 14) / 2, drop_word[i].c_str(), 2, now ? BG : sel ? HOT : WORD);
    }
}

void Panel::zone_act(const tess_zone_t &z, uint32_t action, int n)
{
    input.zones.push_back({z, action, n});
    input.changed = true;
}
void Panel::open_browser(int track)
{
    if (track >= 0 && track < tracks_ && track != track_now)   // (the track first: the browser shows the selected one's)
        input.track = track, track_now = track;
    tess_zone_t z{};
    z.kind = TESS_ZONE_MAP, z.role = TESS_SEC_SOUND, z.row = 0;   // (SOUND's first page: PRESETS, ui.c cs_pages)
    zone_act(z, TESS_ZA_CLICK, 0);
}

// the page map (Cosmati audit G11): a card over the panel, a block a section (its name, then its pages, a column of 11
// at most, more in a second), SCALE .. PIECE on the first row, SOUND .. SETUP on the second (SEC_ORDER); the shown page inverted, the
// one under the mouse outlined. In the shell's inks (DAY: paper, amber, dark words)
void Panel::draw_map(uint32_t *px)
{
    static const char *const SEC[TESS_SEC_N] = {"GEN", "SOUND", "MOD", "FX", "SHAPE", "PIECE", "MIX", "SCALE", "SETUP"};
    Canvas c{px, width(), height()};
    const bool nat = native();
    const uint32_t BG = nat ? T_BLACK : 0xFF000000u, HOT = nat ? T_YEL : 0xFFFFD020u, WORD = nat ? T_WORD : 0xFFB9B2A0u,
                   DIM = nat ? T_DIM : 0xFF3B3007u;
    const int ROWS = 11, LH = 20, CW = 150, HEAD = 30, PAD = 16;
    auto cols = [&](int s) { return map_n[s] > ROWS ? 2 : 1; };
    int rw[2] = {0, 0}, rn[2] = {1, 1};   // (each row of blocks as wide as its columns, as tall as its longest)
    for (int i = 0; i < TESS_SEC_N; i++)   // (the panel's order: SCALE .. PIECE, then SOUND .. SETUP; SEC_ORDER)
    {
        const int s = SEC_ORDER[i], r = i >= 4;
        rw[r] += cols(s) * CW;
        int n = map_n[s] > ROWS ? ROWS : map_n[s];
        if (n > rn[r]) rn[r] = n;
    }
    const int rh0 = HEAD + rn[0] * LH + 12, rh1 = HEAD + rn[1] * LH;
    int w = (rw[0] > rw[1] ? rw[0] : rw[1]) + 2 * PAD, h = 44 + rh0 + rh1 + PAD, W = width();
    int x0 = (W - w) / 2, y0 = (H - h) / 2;
    if (x0 < 4) x0 = 4;
    if (y0 < 4) y0 = 4;
    c.box(x0, y0, w, h, BG);
    c.box(x0, y0, w, 2, HOT), c.box(x0, y0 + h - 2, w, 2, HOT);
    c.box(x0, y0, 2, h, HOT), c.box(x0 + w - 2, y0, 2, h, HOT);
    c.ptext(x0 + PAD, y0 + 12, "PAGES", 2, HOT);
    const char *hint = "CLICK OR ARROWS + ENTER   ESC: CLOSE";
    c.ptext(x0 + w - PAD - Canvas::ptext_w(hint, 2), y0 + 12, hint, 2, WORD);
    map_rects.clear();
    int x = x0 + PAD, y = y0 + 44;
    for (int i = 0; i < TESS_SEC_N; i++)
    {
        const int s = SEC_ORDER[i];
        if (i == 4) x = x0 + PAD, y += rh0;
        c.ptext(x + 4, y, SEC[s], 2, s == map_sec ? HOT : WORD);
        c.box(x + 4, y + 18, cols(s) * CW - 16, 1, DIM);
        for (int k = 0; k < map_n[s]; k++)
        {
            int cx = x + (k / ROWS) * CW, cy = y + HEAD + (k % ROWS) * LH;
            const bool on = s == map_sec && k == map_at, hov = (int)map_rects.size() == map_hover;
            if (on) c.box(cx, cy - 3, CW - 12, LH - 2, HOT);
            else if (hov)
            {
                c.box(cx, cy - 3, CW - 12, 1, HOT), c.box(cx, cy + LH - 6, CW - 12, 1, HOT);
                c.box(cx, cy - 3, 1, LH - 2, HOT), c.box(cx + CW - 13, cy - 3, 1, LH - 2, HOT);
            }
            c.ptext(cx + 4, cy + 1, map_name[s][k], 2, on ? BG : hov ? HOT : WORD);
            map_rects.push_back({cx, cy - 3, CW - 12, LH - 2, s, k});
        }
        x += cols(s) * CW;
    }
}

bool Panel::map_click(int x, int y)
{
    int at = -1;
    for (size_t i = 0; i < map_rects.size(); i++)
    {
        const MapRect &r = map_rects[i];
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) { at = (int)i; break; }
    }
    map_go(at);
    return true;
}

void Panel::map_go(int i)
{
    if (i >= 0 && i < (int)map_rects.size())
    {
        tess_zone_t z{};
        z.kind = TESS_ZONE_MAP, z.role = (int8_t)map_rects[i].sec, z.row = (int16_t)map_rects[i].at;
        zone_act(z, TESS_ZA_CLICK, 0);
    }
    map_open = false;
    map_hover = -1;
    input.changed = true;
}

// the arrows on the page map: from the lit page (none lit: the shown one, which the first press lights) to the nearest
// page that way by the drawn grid, a step across counting four steps along (so Up / Down keep to the column, Left /
// Right to the row); at the card's edge it stays
void Panel::map_step(int dx, int dy)
{
    const int n = (int)map_rects.size();
    if (!n) return;
    int from = map_hover;
    if (from < 0 || from >= n)
    {
        from = 0;
        for (int i = 0; i < n; i++)
            if (map_rects[i].sec == map_sec && map_rects[i].at == map_at) from = i;
        map_hover = from;
        input.changed = true;
        return;
    }
    const MapRect &a = map_rects[from];
    const int ax = a.x + a.w / 2, ay = a.y + a.h / 2;
    int best = -1, best_d = 0;
    for (int i = 0; i < n; i++)
    {
        const MapRect &b = map_rects[i];
        const int ex = b.x + b.w / 2 - ax, ey = b.y + b.h / 2 - ay;
        const int along = dx ? ex * dx : ey * dy, across = dx ? (ey < 0 ? -ey : ey) : (ex < 0 ? -ex : ex);
        if (along <= 0) continue;
        const int d = along + 4 * across;
        if (best < 0 || d < best_d) best = i, best_d = d;
    }
    if (best >= 0) map_hover = best;
    input.changed = true;
}

// the zone under the mouse (or being dragged): a hairline round it on the screen, and under the screen a card with its
// name and its value large (the readability the FM-1's 5 x 7 text lacks), black with Tessera yellow
// the overlays' inks: the shell's (DAY: paper, amber, dark words); the outline on the screen by its ground
void Panel::overlay_inks(const tess_view_t &v)
{
    uint32_t luma = 0;
    for (int y = 8; y < TESS_SCREEN; y += 16)
        for (int x = 8; x < TESS_SCREEN; x += 16)
        {
            uint16_t q = v.screen[y * TESS_SCREEN + x];
            luma += (q >> 11 & 31) * 2 + (q >> 5 & 63) * 2 + (q & 31);
        }
    const bool light = luma > 15u * 15u * 112u;   // (225 samples, each 0..186: paper about 175, black 0)
    ink_card = native() ? T_BLACK : 0xFF000000u, ink_hot = native() ? T_YEL : 0xFFFFD020u;
    ink_word = native() ? T_WORD : 0xFFB9B2A0u, ink_dim = native() ? T_OFF : 0xFF5A5446u;
    ink_edge = light ? 0xFF9A6400u : 0xFFFFD020u;
}

void Panel::draw_hover(uint32_t *px)
{
    int zi = drag == ZONE ? zone_like(drag_zone) : hover_in && drag == NONE ? zone_at(hover_x, hover_y) : -1;
    int z2 = zi < 0 && hover_in && drag == NONE ? zone2_at(hover_x, hover_y) : -1;   // (TRACKS, EXPANDED)
    int bi = zi < 0 && z2 < 0 && hover_in && drag == NONE && !(native() && menu_open) ? button_at(hover_x, hover_y) : -1;
    if (bi >= 0 && buttons[bi].tip && hover_help_)   // a button of TESSERA's own: what it does, in a card over it
    {
        Canvas c{px, width(), height()};
        const Button &b = buttons[bi];
        int w = Canvas::ptext_w(b.tip, 2) + 20, h = 30, x = b.x + b.w / 2 - w / 2, y = b.y - h - 6;
        if (x < 8) x = 8;
        if (x + w > width() - 8) x = width() - 8 - w;
        c.box(x, y, w, h, 0xFF000000);
        c.box(x, y, w, 2, 0xFFFFD020), c.box(x, y + h - 2, w, 2, 0xFFFFD020);
        c.box(x, y, 2, h, 0xFFFFD020), c.box(x + w - 2, y, 2, h, 0xFFFFD020);
        c.ptext(x + 10, y + 8, b.tip, 2, 0xFFB9B2A0);
        return;
    }
    int ki = zi < 0 && z2 < 0 && bi < 0 && hover_in && drag == NONE && !(native() && menu_open) ? key_at(hover_x, hover_y)
                                                                                                 : -1;
    if (ki >= 0 && key_long[keys[ki].k][0] && hover_help_)   // a key with a job on this page: its meaning, in a card over it
    {
        Canvas c{px, width(), height()};
        const Key &k = keys[ki];
        const char *t = key_long[k.k];
        int w = Canvas::ptext_w(t, 2) + 20, h = 30, x = k.cx - w / 2, y = k.cy - kh / 2 - h - 14;
        if (x < 8) x = 8;
        if (x + w > width() - 8) x = width() - 8 - w;
        c.box(x, y, w, h, 0xFF000000);
        c.box(x, y, w, 2, 0xFFFFD020), c.box(x, y + h - 2, w, 2, 0xFFFFD020);
        c.box(x, y, 2, h, 0xFFFFD020), c.box(x + w - 2, y, 2, h, 0xFFFFD020);
        c.ptext(x + 10, y + 8, t, 2, 0xFFFFD020);
        return;
    }
    if (zi < 0 && z2 < 0) return;
    const tess_zone_t &z = z2 >= 0 ? zones2[z2] : zones[zi];
    Canvas c{px, width(), height()};
    const uint32_t YEL = ink_hot, WORD = ink_word, BLACK = ink_card, EDGE = ink_edge;
    const int SX = z2 >= 0 ? T2_X : SCREEN_X, SW = z2 >= 0 ? T2_W : SCREEN_S;   // (the screen it is on)
    int ox = z2 >= 0 ? T2_X + T2_IN : SCREEN_X + SCREEN_S / 32, oy = z2 >= 0 ? T2_Y + T2_IN : SCREEN_Y + SCREEN_S / 32;
    {   // the outline round what the zone shows, a pixel clear of it on every side, and only on the screen's ground
        // (black, or the LIGHT ground's paper): never over a line, a box or a letter. Theo 2026-12-04: drawn a pixel
        // outside the zone as it was, it sat on the header's line, off the screen's edge or through a neighbour's
        // letters, and never round the value itself (the zone is the whole column, the list, the strip)
        const int W = width(), SWi = SW - 2 * (ox - SX), SHi = (z2 >= 0 ? T2_H : SCREEN_S) - 2 * (oy - (z2 >= 0 ? T2_Y : SCREEN_Y));
        // (the screen's own pixels, inside its bezel)
        uint32_t ground = 0;   // (the screen's most common colour: its ground, whatever its colour)
        {
            uint32_t seen[8] = {}, n[8] = {};
            for (int y = 4; y < SHi; y += 8)
                for (int x = 4; x < SWi; x += 8)
                {
                    const uint32_t q = px[(oy + y) * W + ox + x] & 0xFFFFFFu;
                    int k = 0;
                    while (k < 8 && n[k] && seen[k] != q) k++;
                    if (k < 8) seen[k] = q, n[k]++;
                }
            for (int k = 1; k < 8; k++)
                if (n[k] > n[0]) n[0] = n[k], seen[0] = seen[k];
            ground = seen[0];
        }
        auto ink = [&](int x, int y) { return (px[(oy + y) * W + ox + x] & 0xFFFFFFu) != ground; };
        auto row = [&](int y, int a, int b) { int c = 0; for (int x = a; x <= b; x++) c += ink(x, y); return c; };
        auto col = [&](int x, int a, int b) { int c = 0; for (int y = a; y <= b; y++) c += ink(x, y); return c; };
        int X0 = std::max(0, (int)z.x), Y0 = std::max(0, (int)z.y);           // (the zone, on the screen)
        int X1 = std::min(SWi, z.x + z.w) - 1, Y1 = std::min(SHi, z.y + z.h) - 1;
        int x0 = X0 - 1, y0 = Y0 - 1, x1 = X1 + 1, y1 = Y1 + 1, trims = 0;    // (no ink: round the zone)
        if (X1 >= X0 && Y1 >= Y0)
        {
            int tot = 0;
            for (int y = Y0; y <= Y1; y++) tot += row(y, X0, X1);
            if (tot * 2 < (X1 - X0 + 1) * (Y1 - Y0 + 1))   // (not a lit bar or chip: a line along its edge, a card's frame
            {                                              // or the header's, is not what it shows)
                const int a0 = X0, b0 = Y0, a1 = X1, b1 = Y1;
                while (Y1 - Y0 > 2 && row(Y0, X0, X1) * 5 >= (X1 - X0 + 1) * 3) Y0++;
                while (Y1 - Y0 > 2 && row(Y1, X0, X1) * 5 >= (X1 - X0 + 1) * 3) Y1--;
                while (X1 - X0 > 2 && col(X0, Y0, Y1) * 5 >= (Y1 - Y0 + 1) * 3) X0++;
                while (X1 - X0 > 2 && col(X1, Y0, Y1) * 5 >= (Y1 - Y0 + 1) * 3) X1--;
                trims = (X0 != a0) + (Y0 != b0) + (X1 != a1) + (Y1 != b1);
            }
            int l = SWi, t = SHi, r = -1, b = -1;   // (what it shows: its ink's box)
            for (int y = Y0; y <= Y1; y++)
                for (int x = X0; x <= X1; x++)
                    if (ink(x, y)) l = std::min(l, x), r = std::max(r, x), t = std::min(t, y), b = std::max(b, y);
            if (r >= 0)
            {
                x0 = l - 2, x1 = r + 2, y0 = t - 2, y1 = b + 2;   // (a pixel clear, then the outline)
                if (y1 - y0 < 18 && Y1 - Y0 + 3 > y1 - y0)       // (a short glyph, "--" or "."): a text line's height
                {
                    const int c = (y0 + y1) / 2, hh = std::min(18, Y1 - Y0 + 2) / 2;
                    y0 = std::max(Y0 - 1, c - hh), y1 = std::min(Y1 + 1, c + hh);
                }
            }
            if (trims >= 3)   // (a card in its frame, MODS' row, MIXER's strip: round the card)
                x0 = z.x - 1, y0 = z.y - 1, x1 = z.x + z.w, y1 = z.y + z.h;
        }
        x0 = std::max(0, x0), y0 = std::max(0, y0), x1 = std::min(SWi - 1, x1), y1 = std::min(SHi - 1, y1);
        auto dot = [&](int x, int y) {
            if (!ink(x, y)) px[(oy + y) * W + ox + x] = EDGE;
        };
        for (int x = x0; x <= x1; x++) dot(x, y0), dot(x, y1);
        for (int y = y0; y <= y1; y++) dot(x0, y), dot(x1, y);
    }
    if (!z.name[0] && !z.value[0]) return;
    if (!hover_help_ && drag != ZONE) return;   // (HOVER HELP OFF: the card only while a value is dragged)
    // the card: under the screen (it never covers it), centred on the zone, one line: the name, then the value large;
    // in the gap between the screen's edge and the dotted line over the keys, 2 px from each
    std::string name = z.name, value = z.value;
    for (auto &ch : name) ch = ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : ch;
    if (input.key_words && z.kind == TESS_ZONE_KEY)   // (BACK / OK of its own: named as the screen names them)
        value = value == "OCT+" ? "OK" : value == "OCT-" ? "BACK" : value;
    int nw = Canvas::ptext_w(name.c_str(), 2), vw = value.empty() ? 0 : Canvas::ptext_w(value.c_str(), 3);
    int w = nw + (vw ? vw + 14 : 0) + 20, h = UNDER_H;
    int x = ox + z.x + z.w / 2 - w / 2, y = UNDER_Y;
    if (native())   // (the row's words and a toast (G9) gone while the card is up, not cut short round it)
        c.box(SCREEN_X, y, (expanded() ? T2_X + T2_W : SCREEN_X + SCREEN_S) - SCREEN_X, h, T_BODY);
    if (x < SX - 80) x = SX - 80;
    if (x + w > SX + SW + 80) x = SX + SW + 80 - w;
    // (the cards in the shell's inks: DAY's paper, amber and dark words; NIGHT's and the FM-1 shells' black and yellow)
    const uint32_t CB = BLACK, CY = YEL, CW = WORD;
    c.box(x, y, w, h, CB);
    c.box(x, y, w, 2, CY), c.box(x, y + h - 2, w, 2, CY);
    c.box(x, y, 2, h, CY), c.box(x + w - 2, y, 2, h, CY);
    c.ptext(x + 10, y + 7, name.c_str(), 2, CW);
    if (vw) c.ptext(x + 10 + nw + 14, y + 4, value.c_str(), 3, CY);
    // HOVER HELP: resting half a second, the zone's help text in a box under the card (over the keys, never the screen)
    double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (!hover_help_ || z2 >= 0 || drag != NONE || view_help.empty() || now - hover_t < 0.5 ||
        view_hover.kind != z.kind || view_hover.role != z.role || view_hover.vrole != z.vrole || view_hover.row != z.row)
        return;
    const int cw = Canvas::ptext_w("M", 2) + 1, hw = 480, per = (hw - 24) / (cw > 0 ? cw : 12), lh = 20;
    std::vector<std::string> lines;   // the text in words, wrapped to the box, eight lines at most
    {
        std::string word, line;
        auto put = [&](const std::string &w) {
            if (!line.empty() && (int)(line.size() + 1 + w.size()) > per) { lines.push_back(line); line.clear(); }
            line += (line.empty() ? "" : " ") + w;
        };
        for (char ch : view_help + " ")
        {
            char u = ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : ch;
            if (u == ' ' || u == '\n') { if (!word.empty()) put(word); word.clear(); if (u == '\n' && !line.empty()) { lines.push_back(line); line.clear(); } }
            else word += u;
        }
        if (!line.empty()) lines.push_back(line);
        if (lines.size() > 8) { lines.resize(8); lines.back() += " ..."; }
    }
    int bh = 16 + (int)lines.size() * lh, bx = x + w / 2 - hw / 2, by = y + h + 4;
    if (bx < 8) bx = 8;
    if (bx + hw > width() - 8) bx = width() - 8 - hw;
    if (by + bh > height() - 4) by = height() - 4 - bh;
    c.box(bx, by, hw, bh, CB);
    c.box(bx, by, hw, 2, CY), c.box(bx, by + bh - 2, hw, 2, CY);
    c.box(bx, by, 2, bh, CY), c.box(bx + hw - 2, by, 2, bh, CY);
    for (size_t i = 0; i < lines.size(); i++)
        c.ptext(bx + 12, by + 9 + (int)i * lh, lines[i].c_str(), 2, CW);
}

// ---- the transport row (Cosmati audit J15): under the screen, between its track (left) and its bank or PAGE (right):
// the selected track's pattern ("P3", "P3>4" in AMBER while one waits for the bar), then five icon buttons, |< < PLAY
// > >|, stepping it P1..P8 (the pattern keys' change: at once stopped, at the bar playing); PLAY as the PLAY button
namespace
{
const int PAT_BW = 22, PAT_BH = 22, PAT_GAP = 2, PAT_TX = SCREEN_X + 28, PAT_X0 = SCREEN_X + 78;   // (T1 at the left
}                                                                                                      // edge, the
void Panel::pat_layout()                                                                               // pattern, the
{                                                                                                      // buttons; the
    const int x0 = PAT_X0, y0 = UNDER_Y + 3;                                                         // bank or PAGE right)
    for (int i = 0; i < 5; i++) pat_btn[i] = {x0 + i * (PAT_BW + PAT_GAP), y0, PAT_BW, PAT_BH};
}
int Panel::pat_at(int x, int y) const
{
    if (!native() || menu_open) return -1;
    for (int i = 0; i < 5; i++)
        if (x >= pat_btn[i].x && x < pat_btn[i].x + pat_btn[i].w && y >= pat_btn[i].y && y < pat_btn[i].y + pat_btn[i].h)
            return i;
    return -1;
}
// each button a 2 px DIM box with its corners cut (pressed: AMBER), its icon in 2 px dots, centred to the pixel: a bar
// and a triangle (first, last), a triangle (previous, next), PLAY a triangle (playing: a square, STOP)
void Panel::pat_draw(uint32_t *px)
{
    if (!native()) return;
    Canvas c{px, width(), height()};
    for (int i = 0; i < 5; i++)
    {
        const PatRect &r = pat_btn[i];
        const uint32_t edge = i == pat_held ? T_YEL : T_DIM, ink = i == 2 && pat_playing ? T_YEL : T_WORD;
        c.box(r.x + 2, r.y, r.w - 4, 2, edge), c.box(r.x + 2, r.y + r.h - 2, r.w - 4, 2, edge);
        c.box(r.x, r.y + 2, 2, r.h - 4, edge), c.box(r.x + r.w - 2, r.y + 2, 2, r.h - 4, edge);
        const int cy = r.y + r.h / 2, cx = r.x + r.w / 2;   // (a triangle 4 dots wide, 7 tall: 8 x 14 px)
        auto tri = [&](int left, bool right) {
            for (int d = 0; d < 4; d++)
            {
                const int hh = 7 - 2 * d, col = right ? left + 2 * d : left + 6 - 2 * d;
                c.box(col, cy - hh, 2, 2 * hh, ink);
            }
        };
        if (i == 2 && pat_playing) c.box(cx - 5, cy - 5, 10, 10, ink);   // (STOP)
        else if (i == 2) tri(cx - 4, true);
        else if (i == 1) tri(cx - 4, false);
        else if (i == 3) tri(cx - 4, true);
        else if (i == 0) c.box(cx - 6, cy - 7, 2, 14, ink), tri(cx - 2, false);
        else c.box(cx + 4, cy - 7, 2, 14, ink), tri(cx - 6, true);
    }
    char t[12];
    if (pat_next < 8 && pat_next != pat_now) std::snprintf(t, sizeof t, "P%d>%d", pat_now + 1, pat_next + 1);
    else std::snprintf(t, sizeof t, "P%d", pat_now + 1);
    c.ptext(PAT_TX, pat_btn[0].y + 4, t, 2, pat_next < 8 ? T_YEL : T_WORD);
}

// ---- a track's properties card (Cosmati audit J12)
namespace
{
const int PROPS_W = 440, PROPS_LH = 26, PROPS_HEAD = 46, PROPS_FOOT = 52, PROPS_BW = 96;
}
void Panel::props_open_track(int track)
{
    props_track = track, props_req = PROPS_READ, props_pad_ = -1, props_fm1_ = false;
    input.changed = true;
}
void Panel::fm1_card_open()
{
    std::vector<PropRow> rows;
    const int n = tracks_ < 4 ? 4 : tracks_ > 8 ? 8 : tracks_;
    for (int i = 0; i < 4; i++)
    {
        PropRow r;
        r.name = "FM-1 TRACK " + std::to_string(i + 1), r.min = 0, r.max = n - 1;
        r.now = r.v = fm1_pick_[i] < n ? fm1_pick_[i] : i;
        for (int k = 0; k < n; k++) r.text.push_back("T" + std::to_string(k + 1));
        rows.push_back(r);
    }
    props_pad_ = -1;
    props_show(rows);
    props_fm1_ = true;
}
void Panel::props_show(const std::vector<PropRow> &rows)
{
    props_row = rows;
    props_on = !rows.empty();
    props_adv = false, props_sel = 0;
    ctx_kind = 0, drop_on = false, map_open = false;
    props_layout();
    input.changed = true;
}
void Panel::props_show_pad(int track, int pad, const std::string &title, const std::vector<PropRow> &rows)
{
    props_track = track, props_pad_ = rows.empty() ? -1 : pad, props_title = title, props_fm1_ = false;
    if (rows.empty() && !title.empty()) note(title);   // (why there is none: PADS: KIT USER ONLY)
    props_show(rows);
}
void Panel::props_layout()
{
    props_vis.clear();
    bool any_adv = false;
    for (size_t i = 0; i < props_row.size(); i++)
        if (!props_row[i].adv) props_vis.push_back((int)i);
        else any_adv = true;
    if (any_adv)
    {
        props_vis.push_back(-1);
        if (props_adv)
            for (size_t i = 0; i < props_row.size(); i++)
                if (props_row[i].adv) props_vis.push_back((int)i);
    }
    if (props_sel >= (int)props_vis.size()) props_sel = (int)props_vis.size() - 1;
    props_w = PROPS_W, props_h = PROPS_HEAD + (int)props_vis.size() * PROPS_LH + PROPS_FOOT;
    props_x = (width() - props_w) / 2, props_y = 70;
    if (props_y + props_h > height() - 8) props_y = height() - 8 - props_h;
}
void Panel::props_step(int d)
{
    if (props_sel < 0 || props_sel >= (int)props_vis.size() || props_vis[(size_t)props_sel] < 0 || !d) return;
    PropRow &r = props_row[(size_t)props_vis[(size_t)props_sel]];
    int32_t v = r.v + d;
    r.v = v < r.min ? r.min : v > r.max ? r.max : v;
    input.changed = true;
}
void Panel::props_close(bool ok)
{
    bool changed = false;
    for (const PropRow &r : props_row) changed = changed || r.v != r.now;
    if (props_fm1_)   // (SAVE FOR FM-1: OK saves, changed or not; four different tracks)
    {
        props_on = props_fm1_ = false;
        input.changed = true;
        if (!ok) return;
        for (int i = 0; i < 4 && i < (int)props_row.size(); i++) fm1_pick_[i] = props_row[(size_t)i].v;
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < i; j++)
                if (fm1_pick_[i] == fm1_pick_[j])
                {
                    note("PICK FOUR DIFFERENT TRACKS");
                    return;
                }
        file_req = FILE_SAVE_FM1;
        return;
    }
    if (ok && changed) props_req = PROPS_APPLY;   // (set at the window's next tick: the rows as they are now)
    else if (!ok && changed) note("NOT CHANGED");
    props_on = false;
    input.changed = true;
}
// the card: "T3 PROPERTIES", then a row a setting (its name in WORD at the left, its value right-aligned, AMBER (hot)
// when changed on the card), ADVANCED with an arrow (> shut, v open) over its rows; the lit row an inverted bar; OK
// and CANCEL as 2 px boxes at the bottom right, the keys at the left
void Panel::draw_props(uint32_t *px)
{
    Canvas c{px, width(), height()};
    const uint32_t YEL = ink_hot, WORD = ink_word, DIM = ink_dim, BLACK = ink_card;
    const int x = props_x, y = props_y, w = props_w, h = props_h;
    c.box(x, y, w, h, BLACK);
    c.box(x, y, w, 2, YEL), c.box(x, y + h - 2, w, 2, YEL);
    c.box(x, y, 2, h, YEL), c.box(x + w - 2, y, 2, h, YEL);
    const std::string t = props_fm1_ ? std::string("SAVE FOR FM-1") : props_pad_ >= 0 ? props_title
                                                                    : "T" + std::to_string(props_track + 1) + " PROPERTIES";
    c.ptext(x + 14, y + 14, t.c_str(), 2, YEL);
    dotted(c, x + 8, x + w - 8, y + PROPS_HEAD - 8, DIM);
    props_hits.clear();
    for (int i = 0; i < (int)props_vis.size(); i++)
    {
        const int ry = y + PROPS_HEAD + i * PROPS_LH, k = props_vis[(size_t)i];
        const bool lit = i == props_sel;
        if (lit) c.box(x + 6, ry, w - 12, PROPS_LH - 2, YEL);
        if (k < 0)
        {
            c.ptext(x + 14, ry + 6, props_adv ? "ADVANCED  V" : "ADVANCED  >", 2, lit ? BLACK : YEL);
        }
        else
        {
            const PropRow &r = props_row[(size_t)k];
            const std::string &val = r.text[(size_t)(r.v - r.min)];
            c.ptext(x + 14 + (r.adv ? 16 : 0), ry + 6, r.name.c_str(), 2, lit ? BLACK : WORD);
            c.ptext(x + w - 14 - Canvas::ptext_w(val.c_str(), 2), ry + 6, val.c_str(), 2,
                    lit ? BLACK : r.v != r.now ? YEL : WORD);
        }
        props_hits.push_back({x + 6, ry, w - 12, PROPS_LH, i});
    }
    const int by = y + h - 38, ok_x = x + w - 14 - 2 * PROPS_BW - 10, ca_x = x + w - 14 - PROPS_BW;
    for (int b = 0; b < 2; b++)
    {
        const int bx = b ? ca_x : ok_x;
        c.box(bx, by, PROPS_BW, 2, YEL), c.box(bx, by + 26, PROPS_BW, 2, YEL);
        c.box(bx, by, 2, 28, YEL), c.box(bx + PROPS_BW - 2, by, 2, 28, YEL);
        c.box(bx, by, 2, 2, BLACK), c.box(bx + PROPS_BW - 2, by, 2, 2, BLACK);   // (its corners cut)
        c.box(bx, by + 26, 2, 2, BLACK), c.box(bx + PROPS_BW - 2, by + 26, 2, 2, BLACK);
        c.ptext_c(bx + PROPS_BW / 2, by + 7, b ? "CANCEL" : "OK", 2, b ? WORD : YEL);
        props_hits.push_back({bx, by, PROPS_BW, 28, b ? -3 : -2});
    }
    c.ptext(x + 14, by + 7, "< > WHEEL: SET", 2, DIM);
}

// ---- the command palette (Cosmati audit J6)
namespace
{
const int PAL_W = 560, PAL_LH = 26, PAL_ROWS = 10, PAL_HEAD = 58;
}
void Panel::pal_toggle()
{
    pal_open = !pal_open;
    drop_on = false, map_open = false, ctx_kind = 0;
    pal_text.clear();
    if (pal_open) pal_build(), pal_filter();
    input.changed = true;
}
// every row there is: the actions on the selected track and the page, the tracks, each section's pages (the map's);
// the browser's FIND is added by pal_filter when something is typed
void Panel::pal_build()
{
    static const char *const SEC[TESS_SEC_N] = {"GEN", "SOUND", "MOD", "FX", "SHAPE", "PIECE", "MIX", "SCALE", "SETUP"};
    char b[40];
    const int t = track_now + 1;
    pal_all.clear();
    pal_all.push_back({"DICE THE PAGE", "CTRL+R", PAL_DICE, 0, 0});
    std::snprintf(b, sizeof b, "MUTATE T%d", t);
    pal_all.push_back({b, "CTRL+SHIFT+R", PAL_MUTATE, 0, 0});
    if (dice_back) pal_all.push_back({"PUT BACK", "ACTION", PAL_PUTBACK, 0, 0});
    for (int i = 0; i < 5; i++)   // (TRACK's list: COPY, PASTE, PASTE SOUND, MOVE UP, MOVE DOWN)
    {
        std::snprintf(b, sizeof b, TRACK_DO[i], t);
        pal_all.push_back({b, TRACK_KEY[i], PAL_TRACKREQ, TR_COPY + i, 0});
    }
    std::snprintf(b, sizeof b, "RENAME T%d", t);
    pal_all.push_back({b, "ACTION", PAL_TRACKREQ, TR_RENAME, 0});
    if (map_has()) pal_all.push_back({"PAGE MAP", "CTRL+M", PAL_MAP, 0, 0});
    if (native()) pal_all.push_back({"SOUND BROWSER", "CTRL+B", PAL_BROWSER, 0, 0});
    if (native() && !menu_web) pal_all.push_back({"SAMPLE BROWSER", "CTRL+SHIFT+B", PAL_SAMPLES, 0, 0});
    pal_all.push_back({"OPEN PROJECT", "FILE", PAL_FILE, FILE_OPEN, 0});
    pal_all.push_back({"SAVE PROJECT", "FILE", PAL_FILE, FILE_SAVE, 0});
    pal_all.push_back({"SAVE MIDI CLIP", "FILE", PAL_FILE, FILE_MIDI, 0});
    if (tracks_ > 4) pal_all.push_back({"SAVE FOR FM-1", "FILE", PAL_FILE, FILE_SAVE_FM1, 0});
    if (native()) pal_all.push_back({"MANUAL", "HELP", PAL_FILE, FILE_MANUAL, 0});
    for (int k = 0; k < tracks_; k++)
    {
        std::snprintf(b, sizeof b, "T%d", k + 1);
        pal_all.push_back({b, "TRACK", PAL_TRACK, k, 0});
    }
    for (int i = 0; i < TESS_SEC_N; i++)   // (the panel's order, as the map)
    {
        const int sec = SEC_ORDER[i];
        for (int k = 0; k < map_n[sec] && k < 16; k++)
            pal_all.push_back({map_name[sec][k], SEC[sec], PAL_PAGE, sec, k});
    }
}
// the rows the text keeps: each word of it in the row's name or its kind (GEN, TRACK, FILE ..), any case; the rows whose
// name starts with the text first; then, with something typed, FIND it in the sounds
void Panel::pal_filter()
{
    while (!pal_all.empty() && pal_all.back().what == PAL_FIND) pal_all.pop_back();
    std::vector<std::string> words;
    {
        std::string w;
        for (char ch : pal_text + " ")
            if (ch == ' ') { if (!w.empty()) words.push_back(w), w.clear(); }
            else w += ch;
    }
    std::vector<int> first, rest;
    for (int i = 0; i < (int)pal_all.size(); i++)
    {
        const std::string hay = pal_all[i].label + " " + pal_all[i].kind;
        bool ok = true;
        for (const std::string &w : words) ok = ok && hay.find(w) != std::string::npos;
        if (!ok) continue;
        if (!pal_text.empty() && pal_all[i].label.compare(0, pal_text.size(), pal_text) == 0) first.push_back(i);
        else rest.push_back(i);
    }
    pal_hit = first;
    pal_hit.insert(pal_hit.end(), rest.begin(), rest.end());
    if (!pal_text.empty())
    {
        pal_all.push_back({"FIND SOUNDS: " + pal_text, "SOUND", PAL_FIND, 0, 0});
        pal_hit.push_back((int)pal_all.size() - 1);
    }
    pal_sel = 0, pal_top = 0;
}
void Panel::pal_go(int row)
{
    pal_open = false;
    input.changed = true;
    if (row < 0 || row >= (int)pal_hit.size()) return;
    const PalItem it = pal_all[pal_hit[row]];
    switch (it.what)
    {
    case PAL_DICE: zone_act(tess_zone_t{}, TESS_ZA_DICE, 0), note("DICED THE PAGE"); break;
    case PAL_MUTATE: shortcut('r'); break;
    case PAL_PUTBACK: zone_act(tess_zone_t{}, TESS_ZA_DICE, -1), note("PUT BACK"); break;
    case PAL_TRACKREQ: track_req = {it.a, track_now}; break;
    case PAL_MAP: map_toggle(); break;
    case PAL_BROWSER: open_browser(track_now); break;
    case PAL_SAMPLES: samples_toggle(); break;
    case PAL_FILE:
        if (it.a == FILE_SAVE_FM1) fm1_card_open();   // (its card first: which four)
        else file_req = it.a;
        break;
    case PAL_TRACK: input.track = it.a, track_now = it.a; break;
    case PAL_PAGE:
    {
        tess_zone_t z{};
        z.kind = TESS_ZONE_MAP, z.role = (int8_t)it.a, z.row = (int16_t)it.b;
        zone_act(z, TESS_ZA_CLICK, 0);
        break;
    }
    case PAL_FIND:   // (the selected track's sounds in the browser, FIND set to the text)
        open_browser(track_now);
        find_pending = pal_text.substr(0, 14), find_wait = 0;
        break;
    default: break;
    }
}
// a card over the panel: GO TO and the line typed (a caret after it), the rows the text keeps (ten at a time, the lit
// one an inverted bar, its kind or key right-aligned in DIM), the keys under them. In the shell's inks, as the menus
void Panel::draw_pal(uint32_t *px)
{
    Canvas c{px, width(), height()};
    const uint32_t YEL = ink_hot, WORD = ink_word, DIM = ink_dim, BLACK = ink_card;
    const int n = (int)pal_hit.size(), shown = n < PAL_ROWS ? (n ? n : 1) : PAL_ROWS;
    if (pal_sel < pal_top) pal_top = pal_sel;
    if (pal_sel >= pal_top + PAL_ROWS) pal_top = pal_sel - PAL_ROWS + 1;
    const int w = PAL_W, h = PAL_HEAD + shown * PAL_LH + 40, x = (width() - w) / 2, y = 60;
    c.box(x, y, w, h, BLACK);
    c.box(x, y, w, 2, YEL), c.box(x, y + h - 2, w, 2, YEL);
    c.box(x, y, 2, h, YEL), c.box(x + w - 2, y, 2, h, YEL);
    c.ptext(x + 14, y + 12, "GO TO", 2, YEL);
    const int fx = x + 14, fy = y + 30, fw = w - 28, fh = 22;   // (the line: a 1 px DIM edge, the text, a caret)
    c.box(fx, fy, fw, 1, DIM), c.box(fx, fy + fh - 1, fw, 1, DIM), c.box(fx, fy, 1, fh, DIM), c.box(fx + fw - 1, fy, 1, fh, DIM);
    c.ptext(fx + 6, fy + 4, pal_text.c_str(), 2, WORD);
    const int tx = fx + 6 + (pal_text.empty() ? -2 : Canvas::ptext_w(pal_text.c_str(), 2));
    c.box(tx + 4, fy + 4, 2, 14, YEL);   // (2 px of black between the text and the caret)
    if (pal_text.empty()) c.ptext(fx + 14, fy + 4, "TYPE A PAGE, AN ACTION, A TRACK OR A SOUND", 2, DIM);
    pal_rects.clear();
    if (!n) c.ptext(x + 14, y + PAL_HEAD + 6, "NOTHING BY THAT NAME", 2, DIM);
    for (int r = pal_top; r < n && r < pal_top + PAL_ROWS; r++)
    {
        const PalItem &it = pal_all[pal_hit[r]];
        const int ry = y + PAL_HEAD + (r - pal_top) * PAL_LH;
        const bool lit = r == pal_sel;
        if (lit) c.box(x + 6, ry, w - 12, PAL_LH - 2, YEL);
        c.ptext(x + 14, ry + 6, it.label.c_str(), 2, lit ? BLACK : WORD);
        c.ptext(x + w - 14 - Canvas::ptext_w(it.kind.c_str(), 2), ry + 6, it.kind.c_str(), 2, lit ? BLACK : DIM);
        pal_rects.push_back({x + 6, ry, w - 12, PAL_LH, r});
    }
    const char *hint = n > PAL_ROWS ? "UP DOWN  ENTER: GO  ESC: CLOSE  (MORE: KEEP TYPING)" : "UP DOWN  ENTER: GO  ESC: CLOSE";
    c.ptext(x + 14, y + h - 26, hint, 2, DIM);
}

// ---- the SAMPLES browser (user samples, step 5): the palette's card, the sample folder's kits and files
void Panel::samples_toggle()
{
    if (smp_open)
    {
        smp_close();
        return;
    }
    smp_open = true;
    pal_open = drop_on = map_open = false, ctx_kind = 0;
    smp_dir.clear(), smp_text.clear(), smp_rows.clear();
    smp_sel = smp_top = 0, smp_heard = smp_click_row = -1;
    smp_list();
}
void Panel::smp_close()
{
    smp_open = false;
    smp_req = {SMP_STOP, "", track_now};
    input.changed = true;
}
// the rows the window found: BACK and LOAD THE KIT first in a kit (nothing typed), then its items; the lit row kept
// when it is still there
void Panel::samples_show(const std::vector<SmpItem> &items, const std::string &folder)
{
    const std::string was = smp_sel >= 0 && smp_sel < (int)smp_rows.size() ? smp_rows[(size_t)smp_sel].path : "";
    smp_folder_ = folder;
    smp_rows.clear();
    if (!smp_dir.empty() && smp_text.empty())
    {
        char b[40];
        std::snprintf(b, sizeof b, "LOAD THE KIT ONTO T%d", track_now + 1);
        smp_rows.push_back({"< BACK", "", "", SR_UP});
        smp_rows.push_back({b, "KIT", smp_dir, SR_LOADKIT});
    }
    for (const SmpItem &it : items)
    {
        std::string l = it.label;
        for (char &ch : l) ch = (char)std::toupper((unsigned char)ch);
        std::string k = it.kind;
        for (char &ch : k) ch = (char)std::toupper((unsigned char)ch);
        smp_rows.push_back({l, k, it.path, it.kit ? SR_KIT : SR_FILE});
    }
    int at = 0;
    for (int i = 0; i < (int)smp_rows.size(); i++)
        if (!was.empty() && smp_rows[(size_t)i].path == was && smp_rows[(size_t)i].what != SR_LOADKIT) at = i;
    smp_sel = smp_rows.empty() ? 0 : at;
    if (smp_sel < smp_top || smp_sel >= smp_top + PAL_ROWS) smp_top = smp_sel;
}
// a row lit (the arrows, a click, the wheel); a file's heard when hear and it was not the last one heard
void Panel::smp_lit(int row, bool hear)
{
    const int n = (int)smp_rows.size();
    if (!n) return;
    smp_sel = row < 0 ? 0 : row >= n ? n - 1 : row;
    if (hear && smp_rows[(size_t)smp_sel].what == SR_FILE && smp_heard != smp_sel)
        smp_req = {SMP_HEAR, smp_rows[(size_t)smp_sel].path, track_now}, smp_heard = smp_sel;
    input.changed = true;
}
void Panel::smp_go(int row)
{
    if (row < 0 || row >= (int)smp_rows.size()) return;
    const SmpRow r = smp_rows[(size_t)row];
    input.changed = true;
    if (r.what == SR_UP)   // (up a level: the folder's top, the kit lit)
    {
        smp_dir.clear(), smp_heard = -1;
        smp_list();
    }
    else if (r.what == SR_KIT)
    {
        smp_dir = r.path, smp_text.clear(), smp_heard = -1;
        smp_sel = smp_top = 0;
        smp_list();
    }
    else if (r.what == SR_FILE)   // (the card stays: the next file)
        smp_req = {SMP_LOAD, r.path, track_now};
    else if (r.what == SR_LOADKIT)
    {
        smp_req = {SMP_LOAD, r.path, track_now};
        smp_open = false;
    }
}
// the card: SAMPLES and where (the folder's name, the kit's), the line typed, the rows (ten), the keys
void Panel::draw_samples(uint32_t *px)
{
    Canvas c{px, width(), height()};
    const uint32_t YEL = ink_hot, WORD = ink_word, DIM = ink_dim, BLACK = ink_card;
    const int n = (int)smp_rows.size(), shown = n < PAL_ROWS ? (n ? n : 1) : PAL_ROWS;
    if (smp_sel < smp_top) smp_top = smp_sel;
    if (smp_sel >= smp_top + PAL_ROWS) smp_top = smp_sel - PAL_ROWS + 1;
    const int w = PAL_W + 80, h = PAL_HEAD + shown * PAL_LH + 40, x = (width() - w) / 2, y = 60;
    c.box(x, y, w, h, BLACK);
    c.box(x, y, w, 2, YEL), c.box(x, y + h - 2, w, 2, YEL);
    c.box(x, y, 2, h, YEL), c.box(x + w - 2, y, 2, h, YEL);
    std::string where = smp_dir.empty() ? smp_folder_ : smp_dir;
    {
        size_t s = where.find_last_of("/\\");
        if (s != std::string::npos && s + 1 < where.size()) where = where.substr(s + 1);
        for (char &ch : where) ch = (char)std::toupper((unsigned char)ch);
        if (where.size() > 30) where = where.substr(0, 30);
    }
    char head[64];
    std::snprintf(head, sizeof head, "SAMPLES FOR T%d: %s", track_now + 1, where.c_str());
    c.ptext(x + 14, y + 12, head, 2, YEL);
    const int fx = x + 14, fy = y + 30, fw = w - 28, fh = 22;
    c.box(fx, fy, fw, 1, DIM), c.box(fx, fy + fh - 1, fw, 1, DIM), c.box(fx, fy, 1, fh, DIM), c.box(fx + fw - 1, fy, 1, fh, DIM);
    c.ptext(fx + 6, fy + 4, smp_text.c_str(), 2, WORD);
    const int tx = fx + 6 + (smp_text.empty() ? -2 : Canvas::ptext_w(smp_text.c_str(), 2));
    c.box(tx + 4, fy + 4, 2, 14, YEL);
    if (smp_text.empty()) c.ptext(fx + 14, fy + 4, "TYPE TO FIND A SAMPLE IN THE FOLDER", 2, DIM);
    smp_rects.clear();
    if (!n)
        c.ptext(x + 14, y + PAL_HEAD + 6,
                !smp_text.empty() ? "NOTHING BY THAT NAME"
                : smp_folder_.empty() ? "NO SAMPLE FOLDER: TESSERA > SAMPLES > FOLDER..."
                                      : "NO WAV OR AIFF HERE: TESSERA > SAMPLES > FOLDER...", 2, DIM);
    for (int r = smp_top; r < n && r < smp_top + PAL_ROWS; r++)
    {
        const SmpRow &it = smp_rows[(size_t)r];
        const int ry = y + PAL_HEAD + (r - smp_top) * PAL_LH;
        const bool lit = r == smp_sel;
        if (lit) c.box(x + 6, ry, w - 12, PAL_LH - 2, YEL);
        const int kw = it.kind.empty() ? 0 : Canvas::ptext_w(it.kind.c_str(), 2);
        std::string l = (it.what == SR_KIT ? "> " : "") + it.label;   // (a kit: a way in)
        while (l.size() > 4 && Canvas::ptext_w(l.c_str(), 2) > w - 48 - kw) l.pop_back();
        c.ptext(x + 14, ry + 6, l.c_str(), 2, lit ? BLACK : WORD);
        if (kw) c.ptext(x + w - 14 - kw, ry + 6, it.kind.c_str(), 2, lit ? BLACK : DIM);
        smp_rects.push_back({x + 6, ry, w - 12, PAL_LH, r});
    }
    const char *hint = smp_dir.empty() || !smp_text.empty() ? "UP DOWN: HEAR  ENTER: LOAD / OPEN  ESC: CLOSE"
                                                            : "UP DOWN: HEAR  ENTER: LOAD  LEFT: BACK  ESC: CLOSE";
    c.ptext(x + 14, y + h - 26, hint, 2, DIM);
}
