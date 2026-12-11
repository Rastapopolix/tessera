/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The plugin window's FM-1, drawn in software (no GUI library): the web simulator's wide layout (web/sim/index.html
 * LAYOUTS.wide, 1000 x 624) in one of the FM-1's shells, or in TESSERA's own (shell 0, the default: the project page's
 * look, flat and 1-bit, its settings in a menu under the mark), the screen at 1:1, the labels in the Mono face
 * (firmware/src/mo_font.h). TESSERA's shell has a second mode, EXPANDED (MODE in its menu): 1500 x 624, the TRACKS
 * screen (tess_core_tracks_view) beside the FM-1's, the knobs and buttons to its right, the keys as wide as the window.
 * Platform-independent: gui_win32.cpp / gui_x11.cpp give it pixels and the mouse. Not thread-safe: the GUI thread only. */
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "tess_core.h"

/* what the panel asks the core to do; the plugin hands it to the audio thread (tessera_clap.cpp) */
struct PanelInput
{
    uint32_t buttons = 0, keys = 0;   // held now
    int32_t enc[TESS_NE] = {};        // detents turned since the last take
    int32_t master = -1;              // 0..1023 when the knob was turned, else -1
    int32_t track = -1;               // a track to select (the 1-4 / 5-8 switch: T1 or T5), else -1
    int32_t pattern = -1;             // the selected track to this pattern (0..7; J15's transport row), else -1
    // what the mouse did on the screen's zones (tess_view_t.zones), in order, for tess_core_zone_do; and on the TRACKS
    // screen's (tess_tracks_t.zones), for tess_core_tracks_do
    struct ZoneAct { tess_zone_t z; uint32_t action; int32_t n; };
    std::vector<ZoneAct> zones, tzones;
    std::vector<uint32_t> text;       // characters typed while NAME is open, for tess_core_text
    struct Typed { tess_zone_t z; char text[24]; };
    std::vector<Typed> typed;         // a value typed for a zone (Ctrl / Cmd-click it): tess_core_zone_type
    bool key_words = false;           // TESSERA's shell, its own BACK / OK / SHIFT shown: tess_core_key_words
    bool sections = false;            // TESSERA's shell, its section buttons (an FM-1 on USB too): tess_core_key_words 2
    bool away = false;                // a click on nothing while a picker, sheet or help card is open: tess_core_away
    bool hover_changed = false;       // HOVER HELP: the zone the mouse rests on changed (kind 0: none): tess_core_hover
    tess_zone_t hover = {};
    bool changed = false;
};

class Panel
{
  public:
    /* the panel's size at 1:1: W x H (FM-1 mode), EXPANDED's W_EXPANDED x H (WIDE) or W_TALL x H_TALL (TALL, Cosmati
     * audit F6: the same parts for a squarer monitor, the knobs and sections in a band under the screens); width() x
     * height() the one it is now (a buffer of W_MAX x H_MAX holds any, row by row at width()) */
    static constexpr int W = 1000, H = 624, W_EXPANDED = 1500, W_TALL = 1120, H_TALL = 760, W_MAX = 1500, H_MAX = 760;
    static int width_of(bool expanded, bool tall = false) { return expanded ? (tall ? W_TALL : W_EXPANDED) : W; }
    /* KEYBED (TESSERA's menu, online Cosmati's for now): SHORT takes KEYS_CUT px off the keybed's height, and off the
     * panel's (one panel a page: a flag for the class) */
    static constexpr int KEYS_CUT = 96;
    static inline bool keys_short = false;
    static int height_of(bool expanded, bool tall = false) { return (expanded && tall ? H_TALL : H) - (keys_short ? KEYS_CUT : 0); }
    int width() const { return width_of(expanded(), tall()); }
    int height() const { return height_of(expanded(), tall()); }
    /* the window's size: SIZE in %, any whole number from PCT_MIN to PCT_MAX (EXPANDED: to PCT_MAX_EXPANDED, 2250 px
     * wide); TESSERA's menu has presets, a host's frame can be dragged to any size between; size_fit: pct held to the
     * mode's range. The panel draws at 1:1; a window shows it pct / 100 times as large and hands the mouse in at 1:1
     * (x * 100 / pct) */
    static constexpr int PCT_MIN = 75, PCT_MAX = 200, PCT_MAX_EXPANDED = 150;
    static int size_fit(int pct, bool expanded)
    {
        const int hi = expanded ? PCT_MAX_EXPANDED : PCT_MAX;
        return pct < PCT_MIN ? PCT_MIN : pct > hi ? hi : pct;
    }
    /* px (w x h) into out (w * pct / 100 x h * pct / 100): 100 % a copy, any other each window pixel the mean of the
     * 1:1 pixels under its quarter points (200 %: each pixel doubled; the 1-bit lines stay even, a little soft) */
    static void scale(const uint32_t *px, uint32_t *out, int w, int h, int pct);
    static void scale(const uint32_t *px, uint32_t *out, int w, int pct) { scale(px, out, w, H, pct); }
    /* J8 crisp pixels: at a SIZE that is no whole multiple (125 %, 150 %, 175 % ..) the screens, the FM-1's and (EXPANDED)
     * TRACKS, fill their place, each window pixel the screen pixel under it (nearest, no blur; Theo 2026-12-10: the
     * half steps, all dots alike, jumped in size with black round them as the window grew, so a dot may be one pixel
     * wider than the next instead); the rest of the panel scales as before. Not under 100 %, at 100 / 200 %, or while a menu or card is open over them (it would be cut).
     * crisp_rects: each screen's place in px (sx, sy, sw x sh, 1:1), its box in the window (bx, by, bw x bh) and the
     * picture in it (dx, dy; k); how many (0..2). crisp_paint: them over out, a picture ow wide already scaled (scale);
     * to_panel: a window pixel as the panel's (1:1), the screens' as the pixel shown there */
    struct Crisp { int sx, sy, sw, sh, bx, by, bw, bh, dx, dy, k; };
    int crisp_rects(int pct, Crisp r[2]) const;
    void crisp_paint(const uint32_t *px, uint32_t *out, int ow, int pct) const;
    void to_panel(int wx, int wy, int pct, int &x, int &y) const;
    /* MODE (TESSERA's menu): FM-1, WIDE or TALL (EXPANDED, the two layouts), as the instance has it (set_expanded,
     * set_tall), and a pick asks (take_mode_request: MODE_FM1, MODE_WIDE, MODE_TALL, -1 none). Only TESSERA's shell is
     * EXPANDED: an FM-1 shell is FM-1 mode */
    enum { MODE_FM1, MODE_WIDE, MODE_TALL };
    void set_expanded(bool on) { if (on != expanded_) { expanded_ = on; layout(); } }
    void set_tall(bool on) { if (on != tall_) { tall_ = on; layout(); } }
    bool expanded() const { return expanded_ && native(); }
    bool tall() const { return tall_ && expanded(); }
    int mode_now() const { return expanded_ ? (tall_ ? MODE_TALL : MODE_WIDE) : MODE_FM1; }
    int take_mode_request() { int r = mode_req; mode_req = -1; return r; }
    /* SIZE (TESSERA's menu): what the window is (set_size_pct), and a pick asks (take_size_request: one of the presets
     * 75, 100, 150, 200 or EXPANDED's 75, 100, 125, 150; -1 none) */
    void set_size_pct(int pct) { size_now = pct; }
    int take_size_request() { int r = size_req; size_req = -1; return r; }
    int size_seg_at(int x) const;   // SIZE's row: a preset or the size now, -1 none
    Panel();
    /* the whole window into px (width() x H, 0xAARRGGBB, top row first); EXPANDED: the TRACKS screen from t2 (none:
     * black) */
    void draw(uint32_t *px, const tess_view_t &v, const tess_tracks_t *t2 = nullptr);
    /* the mouse, in window pixels; wheel: notches, + = up / clockwise. Each returns true if the input changed. On the
     * screen, the zones the view has (tess_view_t.zones) come first: a value's column turns with a drag or the wheel
     * (a double-click: its default), a list's row takes a click (a double-click: and OK; the wheel: its value), OK,
     * BACK, YES, NO and HOME's tracks a click; the one under the mouse outlined, its name and value large beside it */
    bool down(int x, int y);
    bool move(int x, int y);
    bool up(int x, int y);
    bool right_up(int x, int y);   // the right button let go (a right-drag on NOTES' steps ends: a click there, or a stroke)
    bool wheel(int x, int y, int notches);
    bool on_screen(int x, int y) const;
    // where files dropped on the window at (x, y) go (user samples, step 1b): track a TRACKS row's (EXPANDED), else -1
    // (the selected track); sx, sy the place on the FM-1's screen, else -1 -1 (for a DRUM grid's lane)
    void drop_at(int x, int y, int &track, int &sx, int &sy) const;
    /* the wheel sideways (a tilt, a trackpad's swipe): the next page of the shown one's family (+ right), as its footer's
     * tab or arrow clicked; none past the last or before the first (the family's button wraps, this stops). One page a
     * call, and none within a quarter second of the last (one swipe, one page) */
    bool hwheel(int notches);
    /* the mouse's back (fwd false) and forward buttons, down and up: BACK and OK (the FM-1's OCT- and OCT+) */
    bool side_button(bool fwd, bool down);
    /* the screen's column a knob turns (role 3..6: KNOB 1..4; its name and value over the knob), none: nullptr */
    const tess_zone_t *knob_zone(int role) const;
    /* a right-click (or Ctrl-click on a Mac): on the screen, a value's column or a list's row: its help card (TESS_ZA_HELP);
     * else a button or key latched, held until it is right-clicked or clicked again
     * (or Esc), so the mouse can play the FM-1's two-handed combos (GLO + a button, SEL + a key). true if changed */
    bool latch(int x, int y);
    uint32_t latched_buttons() const { return latch_buttons; }
    /* the computer keyboard, as the web simulator maps it (by where a key is, not what it prints): code a PC scan code
     * (set 1: Z 0x2C, Q 0x10, 1 0x02 ..; what Windows reports, and X11's keycode - 8) or KEY_UP .. KEY_RIGHT. Z..' and
     * Q..O the keys (F3..G5), 1..= the twelve buttons in the panel's order, [ ] and Esc / Enter OCT- OCT+ (TESSERA's shell: BACK, OK;
     * Shift its SHIFT, Page Up / Page Down its OCT+ / OCT-, F1 its ?; each held while its key is), up / down SELECT, left / right
     * ALGORITHM. true if the input changed. release_keys: every key up (focus lost) */
    enum { KEY_UP = 0x148, KEY_PGUP = 0x149, KEY_LEFT = 0x14B, KEY_RIGHT = 0x14D, KEY_DOWN = 0x150, KEY_PGDN = 0x151 };
    bool key(int code, bool down);
    // a character typed on the computer keyboard (the window's, as the layout gives it; TESS_TEXT_* for Backspace,
    // Enter, Esc, the arrows, Delete): while NAME is open it goes to the name (true: the panel's, not a key)
    bool text(uint32_t ch);
    bool typing() const { return typing_ || entry_on || pal_open; }
    /* the modifier keys as the window has them at a click, a drag or a wheel (the GUIs call it first): type, Ctrl (Cmd on
     * a Mac): a click on a value opens a box to type it (Enter sets it, Esc not); fine, Shift: a drag or the wheel turns
     * a value a detent at a time, a drag four times as far a detent */
    void set_mods(bool type, bool fine, bool alt = false) { mod_type = type, mod_fine = fine, mod_alt = alt; }
    bool entry_open() const { return entry_on; }
    /* a right-click's menu (Cosmati audit G2), at the mouse: on a value (a column, a mixer strip's LEVEL / PAN / send)
     * HELP, DEFAULT, COPY VALUE, PASTE VALUE, RANDOM, TYPE A VALUE; on a track (HOME's column, a TRACKS row) COPY
     * TRACK, PASTE TRACK, PASTE SOUND, MOVE UP, MOVE DOWN (as TRACK's, for that track). A click on a row does it, a click
     * elsewhere or Esc shuts it. ctx_rows: the rows shown (empty: none) */
    std::vector<std::string> ctx_rows() const { return ctx_kind ? ctx_row : std::vector<std::string>{}; }
    bool ctx_row_on(int r) const;   // row r of the open menu can be picked (PASTE VALUE, PUT BACK: when there is one)
    // (J5) each row's letter, underlined: that key picks the row while the menu is open (-1: none; an index into the
    // row's name); Up / Down light a row, Enter picks it
    std::vector<int> ctx_letters() const { return ctx_kind ? ctx_hot : std::vector<int>{}; }
    int ctx_lit() const { return ctx_kind ? ctx_hover : -1; }
    // (J2) the menu's groups: a dotted line after each row in ctx_seps(); row r's middle on the window (the menu last
    // opened, kept after it shuts, for a click's press and its let-go)
    std::vector<int> ctx_seps() const { return ctx_kind ? ctx_sep : std::vector<int>{}; }
    int ctx_row_mid(int r) const;
    // (J1) each row's key, drawn right-aligned in DIM ("" none; Ctrl on a Mac is Cmd, Alt Option), and the menu's width
    std::vector<std::string> ctx_keys() const { return ctx_kind ? ctx_key : std::vector<std::string>{}; }
    int ctx_width() const { return ctx_kind ? ctx_w : 0; }
    /* a word value's list (Cosmati audit J11): a click on a value whose values are words (SCALE, ENGINE, an LFO's
     * SHAPE, FX TYPE ..) opens them all under it, in even columns of DROP_ROWS at most, the one it has now inverted; a click on one,
     * or Up / Down (Left / Right: a column) and Enter, sets it (as that word typed: tess_core_zone_type), the wheel
     * moves the cursor, Esc or a click elsewhere shuts it. The panel can't ask the core: a click on a value waits for
     * the window's tick (take_drop_request), which answers drop_show with its words (drop_words, from the core under the
     * instance's lock) or none: then the click goes on as before (a boxed value's next, a two-value word's other). A
     * click while a help card is pinned only closes the card. Mouse and window only (the core's part, the whole words:
     * tess_core_param_word, TESS_HAS_POINTER) */
    static constexpr int DROP_ROWS = 12, DROP_MAX = 96, DROP_TALL = 120;   // (TALL: a value's column is 82 px; a zone
                                                                          // taller is a page's own picker: SCALE's)
    bool take_drop_request(tess_zone_t &z)
    {
        if (!drop_req) return false;
        z = drop_req_zone, drop_req = false;
        return true;
    }
    void drop_show(const tess_zone_t &z, const std::vector<std::string> &words, int cur);
    std::vector<std::string> drop_rows() const { return drop_on ? drop_word : std::vector<std::string>{}; }
    int drop_now() const { return drop_on ? drop_cur : -1; }      // the word the value has (inverted)
    int drop_cursor() const { return drop_on ? drop_sel : -1; }   // the mouse's or the arrows' word (outlined)
    bool drop_place(int i, int &x, int &y) const;                 // (tests) word i's middle, false if not shown
    bool drop_card(int &x, int &y, int &w, int &h) const          // (tests) the card, false if not shown
    {
        x = drop_x, y = drop_y, w = drop_w, h = drop_h;
        return drop_on;
    }
    /* a value's words, if its values are words: a value's column (not a page's picker, taller than DROP_TALL), its
     * parameter settable, 3..DROP_MAX values, most of them
     * starting with a letter ("SAW", "MAJ", "C#"; not "1/16", "OFF 1 2 .."), each once (the first kept: a pick types
     * it); cur the one it has now. core: any table with the core API's names (the plugin's copy, tess_core_vt) */
    template <class Core>
    static bool drop_words(const Core &core, const tess_zone_t &z, std::vector<std::string> &words, int &cur)
    {
        words.clear(), cur = -1;
        uint32_t pid = 0, tr = 0;
        tess_param_t in{};
        if (z.kind != TESS_ZONE_KNOB || z.h > DROP_TALL || !core.zone_param(&z, &pid, &tr) || !core.param_info(pid, tr, &in) || !in.settable ||
            in.max - in.min < 2 || in.max - in.min >= DROP_MAX)
            return false;
        const int32_t now = core.param_get(pid, tr);
        int letters = 0;
        for (int32_t v = in.min; v <= in.max; v++)
        {
            char t[24] = "";
            core.param_word(pid, tr, v, t, sizeof t);   // (a name whole: "PHASER", not the FM-1's "PHASE")
            std::string w = t;
            while (!w.empty() && w.back() == ' ') w.pop_back();
            while (!w.empty() && w[0] == ' ') w.erase(0, 1);
            int seen = w.empty() ? -2 : -1;
            for (size_t i = 0; i < words.size() && seen == -1; i++)
                if (words[i] == w) seen = (int)i;
            if (seen != -1)   // (none, or a word listed already: a pick of it types the first)
            {
                if (v == now && seen >= 0) cur = seen;
                continue;
            }
            letters += (w[0] >= 'A' && w[0] <= 'Z') || (w[0] >= 'a' && w[0] <= 'z');
            if (v == now) cur = (int)words.size();
            words.push_back(w);
        }
        if (words.size() < 3 || letters * 2 <= (int)words.size())
        {
            words.clear(), cur = -1;
            return false;
        }
        return true;
    }
    /* a track's properties card (Cosmati audit J12): its settings as aligned rows, the last few under an ADVANCED fold;
     * changed on the card (the wheel, Left / Right), set together by OK, dropped by CANCEL or Esc. The panel can't ask
     * the core: opening it, and OK, wait for the window's tick (take_props_request), which reads the rows (props_read,
     * from the core under the instance's lock) or sets the changed ones (props_apply) and answers props_show. Mouse and
     * window only */
    struct PropRow { std::string name; uint32_t pid = 0; int32_t now = 0, v = 0, min = 0, max = 0; bool adv = false;
                     std::vector<std::string> text; };   // (text: each value's, min..max, as the screen shows it)
    enum { PROPS_NONE, PROPS_READ, PROPS_APPLY, PROPS_PAD_READ };
    template <class Core>
    static void props_read(const Core &core, int track, std::vector<PropRow> &rows)
    {
        static const char *const MAIN[] = {"LEVEL", "PAN", "MIDI OUT CHANNEL", "VOICE MODE", "GENERATOR MODE"},
                                 *const ADV[] = {"TRANSPOSE", "PATTERN SWING", "PATTERN LENGTH", "PATTERN DIVISION", "GLIDE"};
        rows.clear();
        for (int pass = 0; pass < 2; pass++)
            for (const char *want : pass ? ADV : MAIN)
            {
                if (!want) continue;
                tess_param_t in{};
                for (uint32_t n = 0; n < core.param_count(); n++)
                {
                    uint32_t pid = core.param_at(n, (uint32_t)track, &in);
                    if (!in.name || std::strcmp(in.name, want) || !in.settable || !in.per_track || in.max - in.min > 255) continue;
                    PropRow r;
                    r.name = want, r.pid = pid, r.min = in.min, r.max = in.max, r.adv = pass == 1;
                    r.now = r.v = core.param_get(pid, (uint32_t)track);
                    for (int32_t v = in.min; v <= in.max; v++)
                    {
                        char t[24] = "";
                        core.param_word(pid, (uint32_t)track, v, t, sizeof t);   // (whole words: LEGATO, not LEG)
                        std::string w = t;
                        while (!w.empty() && w.back() == ' ') w.pop_back();
                        while (!w.empty() && w[0] == ' ') w.erase(0, 1);
                        r.text.push_back(w.empty() ? std::to_string(v) : w);
                    }
                    rows.push_back(r);
                    break;
                }
            }
    }
    template <class Core>
    static int props_apply(const Core &core, int track, const std::vector<PropRow> &rows)   // (how many it set)
    {
        int n = 0;
        for (const PropRow &r : rows)
            if (r.v != r.now) n += core.param_set(r.pid, (uint32_t)track, r.v) != 0;
        return n;
    }
    /* a pad's card (user samples, step 1c): a right-click on a lane's name in a KIT USER track's GRID asks for it
     * (PROPS_PAD_READ, the place on the screen: props_pad_place); the window's tick reads the pad's settings
     * (pad_props_read: the selected track, the lane at the place) and answers props_show_pad; OK sets the changed ones
     * (PROPS_APPLY with props_pad() >= 0: pad_props_apply). Rows' pid: tess_core.h's TESS_PAD_* */
    template <class Core>
    static bool pad_props_read(const Core &core, int sx, int sy, int &track, int &pad, std::vector<PropRow> &rows,
                               std::string &title)
    {
        static const char *const LANE[8] = {"KICK", "SNARE", "CLAP", "HAT C", "HAT O", "TOM", "RIM", "BELL"};
        rows.clear(), title.clear();
        track = (int)core.track(), pad = -1;
        tess_param_t in{};
        if (!(core.param_info(0x6F, (uint32_t)track, &in) && in.min == 4))   // (0x6F: P_E0, a DRUM track's KIT, 808 4)
            return false;
        pad = (int)core.lane_at(sx, sy);
        if (pad < 0 || pad > 7) return false;
        if (core.param_get(0x6F, (uint32_t)track) != 7) { title = "PADS: KIT USER ONLY"; return false; }
        title = "T" + std::to_string(track + 1) + " " + LANE[pad];
        auto row = [&](const char *name, uint32_t which, int32_t lo, int32_t hi, auto word) {
            PropRow r;
            r.name = name, r.pid = which, r.min = lo, r.max = hi;
            r.now = r.v = core.pad_get((uint32_t)track, (uint32_t)pad, which);
            for (int32_t v = lo; v <= hi; v++) r.text.push_back(word(v));
            rows.push_back(r);
        };
        auto num = [](int32_t v) { return std::to_string(v); };
        row("TUNE", TESS_PAD_TUNE, -24, 24, [](int32_t v) { return v > 0 ? "+" + std::to_string(v) : std::to_string(v); });
        row("LEVEL", TESS_PAD_LEVEL, 0, 127, num);
        row("DECAY", TESS_PAD_DECAY, 0, 127, [](int32_t v) { return v == 127 ? std::string("END") : std::to_string(v); });
        row("START", TESS_PAD_START, 0, 100, [](int32_t v) { return std::to_string(v) + "%"; });
        row("VELOCITY", TESS_PAD_VEL, 0, 127, num);
        row("CHOKE", TESS_PAD_CHOKE, 0, 2, [](int32_t v) { return std::string(v == 1 ? "A" : v == 2 ? "B" : "OFF"); });
        row("REVERSE", TESS_PAD_REV, 0, 1, [](int32_t v) { return std::string(v ? "ON" : "OFF"); });
        const int32_t nl = core.pad_get((uint32_t)track, (uint32_t)pad, TESS_PAD_NLAYER);
        if (nl > 1)   // (samples 6: a pad with layers: which one a hit plays)
        {
            row("LAYERS", TESS_PAD_MODE, 0, 1, [](int32_t v) { return std::string(v ? "CYCLE" : "VELOCITY"); });
            title += " (" + std::to_string(nl) + " LAYERS)";
        }
        return true;
    }
    template <class Core>
    static int pad_props_apply(const Core &core, int track, int pad, const std::vector<PropRow> &rows)   // (how many)
    {
        int n = 0;
        for (const PropRow &r : rows)
            if (r.v != r.now) n += core.pad_set((uint32_t)track, (uint32_t)pad, r.pid, r.v) == 0;
        return n;
    }
    void props_pad_place(int &sx, int &sy) const { sx = props_sx, sy = props_sy; }
    int props_pad() const { return props_pad_; }
    void props_show_pad(int track, int pad, const std::string &title, const std::vector<PropRow> &rows);
    int take_props_request(int &track, std::vector<PropRow> &rows)
    {
        int w = props_req;
        props_req = PROPS_NONE;
        track = props_track;
        if (w == PROPS_APPLY) rows = props_row;
        return w;
    }
    void props_show(const std::vector<PropRow> &rows);   // (the rows read: the card shown; none: not)
    void props_open_track(int track);                    // (asks for the rows: shown at the window's next tick)
    /* SAVE FOR FM-1 (Cosmati audit F5; a right-click on SAVE, or the palette): a card of four rows, FM-1 TRACK 1..4, each
     * a track of the project (T1..T4 first); OK asks for FILE_SAVE_FM1 with them (fm1_pick), the save dialog next */
    void fm1_card_open();
    bool fm1_card() const { return props_on && props_fm1_; }
    const int *fm1_pick() const { return fm1_pick_; }
    bool props_shown() const { return props_on; }
    std::vector<PropRow> props_rows() const { return props_on ? props_row : std::vector<PropRow>{}; }
    int props_lit() const { return props_on ? props_sel : -1; }
    /* the standalone app (no DAW: tessera_clap.cpp's free-running host): Space plays and stops, Ctrl+O / Ctrl+S (Cmd on
     * a Mac) open and save; in a DAW those keys stay the DAW's */
    void set_standalone(bool on) { if (on != standalone_) { standalone_ = on; layout(); } }   // (PLAY's card)
    bool standalone() const { return standalone_; }
    /* online Cosmati (web/cosmati): TESSERA's menu without the rows a browser has no use for (SIZE, FM-1 USB, LISTEN,
     * SPLIT, OUTPUTS, CLOCK, SAMPLES); the plugin leaves it off */
    void set_web(bool on);
    bool shortcut(char c);   // 'O' or 'S' with Ctrl / Cmd: true if taken (then the window's files()); and TRACK's (below)
    /* TRACK (TESSERA's menu, and keys): the selected track copied, a copy pasted onto it (the track whole, or its sound
     * alone), or the track moved a place up or down (swapped with its neighbour). Ctrl+C, Ctrl+V, Ctrl+Shift+V,
     * Alt+Up, Alt+Down (Cmd and Option on a Mac): shortcut 'C', 'V', 'v', '^', '_'. A pick asks (take_track_request);
     * the instance answers with a note under the keys. Ctrl+B (Cmd+B): the sound browser on the selected track ('B') */
    enum { TR_NONE, TR_COPY, TR_PASTE, TR_PASTE_SOUND, TR_UP, TR_DOWN, TR_UNDO_SAMPLES, TR_RENAME };   // (RENAME...: the screen's NAME for it)
    /* UNDO SAMPLES (user samples): the track whose last sample drop can be undone (-1 none), from the instance each
     * tick; that track's menu then ends UNDO SAMPLES (TR_UNDO_SAMPLES: its sound and its pads as before the drop) */
    void set_samples_undo(int track) { samples_undo_ = track; }
    /* samples 2c: the tracks (a bit each) with pads whose files were not found; such a track's menu ends FIND
     * MISSING... (FILE_RELINK). The menu's SAMPLES row: EMBED (the pads' audio in the DAW's state: set_embed, a click
     * asks take_embed_request 1 on, 0 off, -1 none) and FOLDER... (FILE_FOLDER) */
    void set_samples_missing(uint32_t tracks) { samples_missing_ = tracks; }
    void set_embed(bool on) { embed_on_ = on; }
    bool embed_on() const { return embed_on_; }
    int take_embed_request() { int r = embed_req; embed_req = -1; return r; }
    struct TrackRequest { int what = TR_NONE, track = 0; };
    TrackRequest take_track_request() { TrackRequest r = track_req; track_req = TrackRequest{}; return r; }
    bool release_keys();
    /* KEYS (TESSERA's menu): the computer keyboard plays Tessera (on), or every key is left to the DAW (off). A click
     * asks (take_keys_request: 1 on, 0 off, -1 none); the window remembers it */
    void set_keys(bool on) { keys_on_ = on; if (!on) release_keys(); }
    /* HOVER HELP (TESSERA's menu): the mouse resting half a second on a value, a list's row or a mod shows its help text
     * under the screen (tess_view_t.hover_help). A click asks (take_hover_request: 1 on, 0 off, -1 none); remembered */
    void set_hover_help(bool on) { hover_help_ = on; if (!on) hover_send(nullptr); }
    bool hover_help() const { return hover_help_; }
    int take_hover_request() { int r = hover_req; hover_req = -1; return r; }
    bool keys_on() const { return keys_on_; }
    /* KNOBS (TESSERA's menu): how far a drag turns a knob or a value, SLOW (a detent every 8 px, as before), MID (4) or
     * FAST (2); Shift stays fine. A click asks (take_knob_request: KNOB_SLOW .. KNOB_FAST, -1 none); remembered */
    enum { KNOB_SLOW, KNOB_MID, KNOB_FAST };
    void set_knob_speed(int s) { knob_speed_ = s < KNOB_SLOW ? KNOB_SLOW : s > KNOB_FAST ? KNOB_FAST : s; }
    int knob_speed() const { return knob_speed_; }
    int take_knob_request() { int r = knob_req; knob_req = -1; return r; }
    /* KEYBED (the menu's row in online Cosmati, Panel::set_web): FULL or SHORT (keys_short). A click asks
     * (take_keybed_request: 1 SHORT, 0 FULL, -1 none); the page sets keys_short and calls relayout */
    int take_keybed_request() { int r = keybed_req; keybed_req = -1; return r; }
    void relayout() { layout(); }
    int take_keys_request() { int r = keys_req; keys_req = -1; return r; }
    /* LISTEN (TESSERA's menu): the MIDI channel whose notes set the key and GENERATE (listen.h), 0 OFF, 1..16. < and >
     * step it, its value turns it OFF or back on (16 if never on); a click asks (take_listen_request: the channel, -1
     * none); the window shows the instance's */
    void set_listen(int ch) { listen_ch = ch; if (ch) listen_last = ch; }
    int listen() const { return listen_ch; }
    int take_listen_request() { int r = listen_req; listen_req = -1; return r; }
    /* LISTEN's SPLIT (the row under it): the first note that sets the key, a C 12..108 shown as its note number (the
     * notes under it GENERATE); < and > step it an octave; a click asks (take_split_request: the note, -1 none) */
    void set_split(int note) { split_note = note; }
    int split() const { return split_note; }
    int take_split_request() { int r = split_req; split_req = -1; return r; }
    /* OUTPUTS (TESSERA's menu): the track ports MONO or STEREO from the DAW's next load of the plugin (a click asks:
     * take_outs_request 1 mono, 0 stereo, -1 none); live: this instance's ports */
    void set_outs(bool mono, bool live) { outs_mono_ = mono, outs_live_ = live; }
    int take_outs_request() { int r = outs_req; outs_req = -1; return r; }
    /* CLOCK OUT (the menu): bits 1 MIDI clock, 2 PULSE (CLOCK port); standalone: MIDI can go out (not in a DAW,
     * which keeps the time). take_clock_request: the bits asked for, -1 none */
    void set_clock(int bits, bool standalone) { clock_bits_ = bits & 3, clock_standalone_ = standalone; }
    int clock_bits() const { return clock_bits_; }
    int take_clock_request() { int r = clock_req; clock_req = -1; return r; }
    PanelInput input;
    /* the build's tracks (tess_core_tracks): with 8, a 1-4 / 5-8 switch beside OPEN / SAVE selects T1 or T5 (Tab too),
     * the bank of the track selected lit */
    void set_tracks(int n) { tracks_ = n; layout(); }
    /* the project-file buttons under the keys: OPEN (a .tsp or an FM-1 backup) and SAVE (a .tsp). A click asks; the
     * window takes the ask (1 OPEN, 2 SAVE, 0 none) and shows the outcome with note() for a few seconds (TESSERA's
     * shell: a toast under the screen, Cosmati audit G9; the FM-1's: beside the swatches). MIDI asks
     * when let go (FILE_MIDI: the clip saved), or once dragged 8 px off its press (FILE_MIDI_DRAG: the window starts
     * the system's drag of the clip, a .mid file, into a DAW's track or a folder, then calls up()) */
    enum { FILE_NONE, FILE_OPEN, FILE_SAVE, FILE_MIDI, FILE_MIDI_DRAG, FILE_MANUAL, FILE_FOLDER, FILE_RELINK, FILE_SAVE_FM1 };
    // (FILE_MANUAL: MANUAL in the menu; the window opens manual_url() in the browser. FILE_FOLDER: SAMPLES' FOLDER...,
    // FILE_RELINK: a track menu's FIND MISSING...: the window's folder picker, the folder to GuiLink::folder_picked)
    static const char *manual_url() { return "https://rastapopolix.github.io/tessera/cosmati/"; }
    int take_file_request() { int r = file_req; file_req = FILE_NONE; return r; }
    int peek_file_request() const { return file_req; }
    void note(const std::string &text);
    /* the shells: TESSERA's own (0), then the FM-1's (web/sim/index.html SHELLS). The FM-1's show a row of swatches
     * under the keys; TESSERA's a menu under the mark (SHELL, INK, MODE, SIZE, ABOUT). A pick shows that shell at once
     * and asks for its ink (take_shell_request: the shell's index, -1 none); each shell's id (stored) and Mono ink
     * (MENU > COLOR's name) */
    static int shell_count();
    static bool shell_native(int i);   // TESSERA's shell, NIGHT (0) or DAY (the last)
    static const char *shell_id(int i);
    static const char *shell_ink(int i);
    static int shell_by_id(const std::string &id);   // -1 if none
    void set_shell(int i);
    int shell() const { return shell_; }
    bool native() const { return shell_native(shell_); }
    bool day() const { return shell_ == shell_count() - 1; }   // TESSERA's shell's DAY skin (the last shell)
    int skin_switch_x() const { return skin_x; }               // the header's sun / moon (its left edge)
    int take_shell_request() { int r = shell_req; shell_req = -1; return r; }
    /* the screen's inks (MENU > COLOR's choices, tess_core_ink_at): a row of swatches under the buttons, the one the
     * view has (tess_view_t.ink) ringed, its name while the mouse is on one. A click asks for that ink
     * (take_ink_request: its index, -1 none). rgb: the four track colours, alike for one ink */
    struct Ink { std::string name; uint32_t rgb[4]; };
    void set_inks(const std::vector<Ink> &list) { inks = list; }
    int ink_count() const { return (int)inks.size(); }
    int take_ink_request() { int r = ink_req; ink_req = -1; return r; }
    /* MIDI in, as the instance counts it (any change: notes came in): TESSERA's shell lights its MIDI lamp a moment */
    void set_midi(uint32_t count);
    /* the plugin's version (ABOUT in TESSERA's menu) */
    void set_version(const std::string &v) { version = v; }
    bool menu_shown() const { return menu_open; }
    /* an FM-1 on USB playing this instance (fm1_link.h): TESSERA's menu has FM-1 USB OFF / ON with its state under it,
     * the FM-1's shells an FM-1 USB button under the keys, lit while on. on: this instance wants it; mine: and no other
     * Tessera has it; live: it plays this one; text: the state in words, shown as a note when it changes. A click asks
     * (take_fm1_request: 1 on, taken from any other Tessera; 0 off; -1 none) */
    void set_fm1(bool on, bool mine, bool live, const std::string &text);
    int take_fm1_request() { int r = fm1_req; fm1_req = -1; return r; }
    /* GENERATE (TESSERA's shell, in the strip at the top; a build without it has no styles and shows none of it):
     * GENERATE makes a new piece in the style shown, from a new seed; held half a second, BEFORE / AFTER: the project
     * before the last piece and the piece change places. The style: a click on its name opens the list, the arrows or
     * the wheel the next one or the one before. VAR 0..100: how wide each pick is (a drag or the wheel, 5 a detent; a
     * double-click: 100). The seed: the piece's; the wheel over it makes the pieces made before again (and back). A
     * press asks (take_gen_request); set_gen shows what the instance has */
    enum { GEN_NONE, GEN_MAKE, GEN_SWAP, GEN_RECALL, GEN_SET };
    struct GenRequest { int what = GEN_NONE, style = 0, variation = 100, dir = 0; };
    struct GenState { int style = 0, variation = 100, at = -1, made = 0; uint32_t seed = 0; bool before = false; };
    /* A / B (Cosmati audit G7; EXPANDED's header, right of GENERATE's strip): two whole-project snapshots and MORPH
     * between them. A click on A or B: that one (the one shown kept first, so each keeps its edits; an empty one takes
     * the project as it is); a right-click: the project stored there; MORPH (both stored) dragged 0..100: the settings
     * blended from A's to B's (the notes stay). set_snaps shows what the instance has; a press asks (take_snap_request) */
    struct SnapState { bool has[2] = {false, false}; int active = -1, morph = -1; };
    enum { SNAP_NONE, SNAP_CLICK, SNAP_STORE, SNAP_MORPH };
    struct SnapRequest { int what = SNAP_NONE, slot = 0, value = 0; };
    void set_snaps(const SnapState &s) { if (drag != SNAP_DRAG) snaps = s; }
    SnapRequest take_snap_request() { SnapRequest r = snap_req; snap_req = SnapRequest{}; return r; }
    int snap_part_at(int x, int y) const;   // 0 A, 1 B, 2 MORPH; -1 none
    void set_gen_styles(const std::vector<std::string> &names) { gen_names = names; }
    bool gen_known() const { return gen_names_asked; }
    void gen_asked() { gen_names_asked = true; }
    void set_gen(const GenState &g);
    GenRequest take_gen_request() { GenRequest r = gen_req; gen_req = GenRequest{}; return r; }

    // a knob's centre and its pointer's angle (0: MASTER, then SELECT, PRESETS, ALGORITHM, KNOB 1..4), for tests
    void knob_at_xy(int i, int &x, int &y) const { x = knobs[i].x; y = knobs[i].y; }
    double knob_angle(int i) const { return knobs[i].angle; }

  private:
    // GENERATE's strip (TESSERA's shell): the button, the style, VAR, the seed; the style's list
    std::vector<std::string> gen_names;
    bool gen_names_asked = false;
    GenState gen{};
    GenRequest gen_req{};
    TrackRequest track_req{};
    bool gen_list = false, gen_swapped = false;
    int gen_list_hover = -1;
    uint32_t gen_down_frame = 0;
    double gen_var_click = 0;
    bool gen_on() const { return native() && !gen_names.empty(); }
    enum { GP_BUTTON, GP_PREV, GP_STYLE, GP_NEXT, GP_VAR, GP_SEED };
    int gen_part_at(int x, int y) const;   // GP_*, -1 none
    int gen_list_at(int x, int y) const;
    void gen_ask(int what, int dir = 0);
    void gen_style_step(int n);
    void gen_var_step(int n);
    void draw_gen(uint32_t *px);
    void draw_snaps(uint32_t *px);
    SnapState snaps;
    SnapRequest snap_req;
    int snap_value(int x) const;
    int snap_b_x() const, snap_a_x() const, snap_m_x() const, snap_y() const;
    // TESSERA's shell (shell 0): its own drawing, its layout of the buttons and files, and its menu
    void layout();
    void key_words();
    void draw_native(uint32_t *px, const tess_view_t &v, double breath, const tess_tracks_t *t2);
    bool menu_open = false;
    bool t2_shown_ = false;   // (J8: TRACKS drawn this frame)
    // the page map (Cosmati audit G11): Ctrl+M or a click on the screen's title opens it over the panel, each section's
    // pages by name (the view's map_*), the shown one lit; a click goes there, Esc or a click outside closes it. The
    // arrows move the lit page (the one under the mouse, shared), Enter goes there, M closes it too
    bool map_open = false;
    int map_hover = -1;   // (map_rects' index under the mouse)
    struct MapRect { int x, y, w, h, sec, at; };
    std::vector<MapRect> map_rects;
    uint8_t map_n[TESS_SEC_N] = {}, map_sec = TESS_SEC_N, map_at = 0;
    char map_name[TESS_SEC_N][16][12] = {};
    void draw_map(uint32_t *px);
    bool map_click(int x, int y);
    void map_go(int i);              // (map_rects' i: its page shown, the map shut; -1 only shuts it)
    void map_step(int dx, int dy);   // (the arrows: the lit page to the nearest one that way, G11 x G12)
    // the command palette (Cosmati audit J6): Ctrl+K (Cmd+K) opens a card over the panel with a line to type in; what is
    // typed filters every action (DICE, MUTATE, COPY TRACK .., OPEN, SAVE), track and page (the page map's), and offers
    // the browser's FIND with it (the sounds). Up / Down or the mouse light a row, Enter or a click does it; Esc, Ctrl+K
    // again or a click outside closes it
    struct PalItem { std::string label, kind; int what, a, b; };
    enum { PAL_DICE, PAL_MUTATE, PAL_PUTBACK, PAL_TRACKREQ, PAL_MAP, PAL_BROWSER, PAL_FILE, PAL_TRACK, PAL_PAGE, PAL_FIND,
           PAL_SAMPLES };
    bool pal_open = false;
    std::string pal_text;
    int pal_sel = 0, pal_top = 0;
    std::vector<PalItem> pal_all;   // (every row there is, built when it opens)
    std::vector<int> pal_hit;       // (pal_all's rows the text keeps, in order)
    struct PalRect { int x, y, w, h, row; };
    std::vector<PalRect> pal_rects;
    std::string find_pending;       // (a FIND asked: typed into the browser's FIND once its count is on the screen)
    int find_wait = 0;
    void pal_build();
    void pal_filter();
    void pal_go(int row);           // (pal_hit's row done, the palette shut)
    void draw_pal(uint32_t *px);
    // the SAMPLES browser (user samples, step 5): a card as the palette's over the panel, the sample folder's library
    // (samples::library: its kits, then its loose files); a kit opened shows BACK, LOAD THE KIT ONTO Tn and its files.
    // What is typed FINDs files anywhere in the folder. A file lit by the arrows or a click is heard (an audition,
    // SMP_HEAR); Enter or a double-click loads it (SMP_LOAD: onto the lane its name says, else KICK, as a drop) and the
    // card stays for the next; a kit's LOAD loads the folder (a kit, by name, as a dropped folder) and shuts it. Left or
    // Backspace (nothing typed) up a level, Right into a kit; Esc or a click outside shuts it (SMP_STOP)
    struct SmpRow { std::string label, kind, path; int what; };
    enum { SR_UP, SR_KIT, SR_FILE, SR_LOADKIT };
    bool smp_open = false;
    std::string smp_folder_, smp_dir, smp_text;   // (the library as the window said it; the kit open, "" none; FIND)
    int smp_sel = 0, smp_top = 0, smp_heard = -1, smp_click_row = -1;
    bool smp_list_due = false;
    double smp_click_t = 0;
    std::vector<SmpRow> smp_rows;
    std::vector<PalRect> smp_rects;
    void smp_list() { smp_list_due = true; input.changed = true; }   // (the rows asked for again)
    void smp_go(int row);           // (a row done: up, into a kit, a file or the kit loaded)
    void smp_lit(int row, bool hear);
    void smp_close();
    void draw_samples(uint32_t *px);
  public:
    enum { SMP_NONE, SMP_LOAD, SMP_HEAR, SMP_STOP };
    struct SmpRequest { int what = SMP_NONE; std::string path; int track = 0; };
    SmpRequest take_samples_request() { SmpRequest r = smp_req; smp_req = SmpRequest{}; return r; }
    /* the listing (the panel reads no files): asked for (take_samples_list: the kit open, "" the folder's top; what is
     * typed, "" none: false when nothing is asked), the window answers with samples_show (the GuiLink's samples_list:
     * a kit's path, a file's whole path; label as shown; kind the right column: a kit's files, a file's lane or kit) */
    struct SmpItem { std::string path, label, kind; bool kit = false; };
    bool take_samples_list(std::string &dir, std::string &find)
    {
        if (!smp_list_due) return false;
        smp_list_due = false, dir = smp_dir, find = smp_text;
        return true;
    }
    void samples_show(const std::vector<SmpItem> &items, const std::string &folder);
    void samples_toggle();          // (Ctrl+Shift+B, the palette's SAMPLE BROWSER, TESSERA's menu SAMPLES > BROWSE)
    bool samples_shown() const { return smp_open; }
    // (tests) the rows shown now as "LABEL|KIND", the lit one, the kit open
    std::vector<std::string> samples_rows() const
    {
        std::vector<std::string> r;
        if (smp_open)
            for (const SmpRow &s : smp_rows) r.push_back(s.label + "|" + s.kind);
        return r;
    }
    int samples_lit() const { return smp_open ? smp_sel : -1; }
  private:
    SmpRequest smp_req;
  public:
    void pal_toggle();
    bool pal_shown() const { return pal_open; }
    // (tests) the rows shown now, their labels, and the lit one
    std::vector<std::string> pal_rows() const
    {
        std::vector<std::string> r;
        for (int i : pal_hit) r.push_back(pal_all[i].label);
        return pal_open ? r : std::vector<std::string>{};
    }
    int pal_lit() const { return pal_open ? pal_sel : -1; }
    bool map_shown() const { return map_open; }
    void map_toggle() { map_open = !map_open && map_has(); map_hover = -1; drop_on = false; }
    void open_browser(int track);   // the sound browser (SOUND's PRESETS) on that track: Ctrl+B, a track's SOUNDS...
    bool map_has() const { for (int s = 0; s < TESS_SEC_N; s++) if (map_n[s]) return true; return false; }
    // (tests) where the map last drew section sec's page named name: its middle, false if not there
    bool map_place(int sec, const char *name, int &x, int &y) const
    {
        for (const MapRect &r : map_rects)
            if (r.sec == sec && !std::strcmp(map_name[sec][r.at], name)) { x = r.x + r.w / 2, y = r.y + r.h / 2; return true; }
        return false;
    }
  private:
    bool typing_ = false;   // the view's: NAME open
    bool mod_type = false, mod_fine = false, mod_alt = false;   // (set_mods)
    int roll_way = 0, roll_x0 = 0, roll_y0 = 0, paint_x = 0;   // (a drag on NOTES' steps: which way, from where)
    bool roll_right = false;   // (that drag is the right button's: across erases, up or down its velocity)
    bool roll_hov = false;     // (the mouse over NOTES' steps, sent to the core as TESS_ZA_HOVER; where, and the zone)
    int roll_hx = -1, roll_hy = -1;
    tess_zone_t roll_hz = {};
    void roll_hover(int x, int y);
    enum { CTX_VALUE = 1, CTX_TRACK, CTX_GRID };   // (GRID: ENTRIES grid's letter head: AUTO, DROP, the dub FORMs;
                                                   // a drum track's cell: AUTO, its parts)
    bool ctx_locked = false;          // (the value right-clicked is LOCKed: UNLOCK in its menu)
    uint64_t locked = 0;              // the view's: zones LOCKed (a mark on each), and a DICE / MUTATE to put back
    bool dice_back = false;
    static constexpr int MUTATE_PCT = 8;   // MUTATE: each sound value nudged up to 8 % of its range
    int ctx_kind = 0, ctx_x = 0, ctx_y = 0, ctx_track = 0, ctx_hover = -1;   // (the right-click's menu: none, a value's, a track's)
    tess_zone_t ctx_zone = {};
    std::vector<std::string> ctx_row, ctx_key;
    // (J15) the transport row under the screen: first, previous, PLAY, next, last, stepping the selected track's pattern;
    // the view's pattern (0..7) and the one waiting (0xFF none); the button pressed (-1 none)
    uint8_t pat_now = 0, pat_next = 0xFF;
    bool pat_playing = false;
    int pat_held = -1;
    struct PatRect { int x, y, w, h; };
    PatRect pat_btn[5] = {};
    void pat_layout();
    int pat_at(int x, int y) const;
    void pat_draw(uint32_t *px);
  public:
    // (tests) the transport row's button i (0 first .. 4 last): its middle, false if not shown
    bool pat_place(int i, int &x, int &y) const
    {
        if (i < 0 || i > 4 || !pat_btn[i].w) return false;
        x = pat_btn[i].x + pat_btn[i].w / 2, y = pat_btn[i].y + pat_btn[i].h / 2;
        return true;
    }
  private:
    // (J12) the properties card: its rows, the lit one (props_row.size(): ADVANCED's fold), ADVANCED open, what to ask
    bool props_on = false, props_adv = false, props_fm1_ = false;
    int fm1_pick_[4] = {0, 1, 2, 3};   // (SAVE FOR FM-1's tracks, as last picked)
    int samples_undo_ = -1;   // (UNDO SAMPLES' track, -1 none)
    uint32_t samples_missing_ = 0;   // (FIND MISSING...'s tracks)
    bool embed_on_ = true;
    int embed_req = -1;
    int props_pad_ = -1, props_sx = -1, props_sy = -1;   // (samples 1c: a pad's card, its pad; the place asked at)
    std::string props_title;
    int props_req = PROPS_NONE, props_track = 0, props_sel = 0, props_x = 0, props_y = 0, props_w = 0, props_h = 0;
    std::vector<PropRow> props_row;
    std::vector<int> props_vis;   // (the rows shown, in order: props_row's index, -1 the ADVANCED fold)
    struct PropsHit { int x, y, w, h, what; };   // (what: a props_vis place, or -2 OK, -3 CANCEL)
    std::vector<PropsHit> props_hits;
    void props_layout();
    void props_close(bool ok);
    void props_step(int d);   // (the lit row's value d steps)
    void draw_props(uint32_t *px);
    std::vector<int> ctx_hot;   // (J5: each row's underlined letter, its place in the name; -1 none)
    int ctx_w = 0;
    std::vector<int> ctx_sep;         // (J2: the rows a group ends after, a dotted line under each)
    int ctx_top(int r) const;         // (row r's top on the window, the lines above it counted)
    std::string clip_value;   // (COPY VALUE: the value as shown, PASTE VALUE types it)
    void ctx_open(int kind, int x, int y);
    int ctx_row_at(int x, int y) const;
    void ctx_do(int row);
    void ctx_draw(uint32_t *px);
    // a word value's list (J11): asked (a click let go on a value), open (its zone, words, the one now, the cursor),
    // where it is (columns of drop_rn words, DROP_ROWS at most, each drop_cw wide); drop_keep: the click that shut it was on its own value
    // (not opened again when let go)
    bool drop_req = false, drop_on = false, drop_keep = false;
    tess_zone_t drop_req_zone = {}, drop_zone = {};
    std::vector<std::string> drop_word;
    int drop_cur = -1, drop_sel = -1, drop_x = 0, drop_y = 0, drop_w = 0, drop_h = 0, drop_cw = 0, drop_rn = 1;
    int drop_at(int x, int y) const;
    void drop_pick(int i);
    void drop_draw(uint32_t *px);
    bool entry_on = false;  // a value's box open: its zone, the text typed so far
    tess_zone_t entry_zone = {};
    std::string entry_text;
    bool entry_find = false;   // the box is the browser's FIND: each key filters at once, Esc clears
    bool expanded_ = false, tall_ = false;
    int mode_req = -1;
    int mode_seg_at(int x) const;   // MODE's row: MODE_FM1, MODE_WIDE, MODE_TALL, -1 none
    int size_now = 100, size_req = -1;
    int menu_sub = 0, menu_hover = -1, sub_hover = -1;   // menu_sub: 0 none, 1 SHELL's list, 2 INK's swatches
    int menu_row_at(int x, int y) const;
    int sub_at(int x, int y) const;
    bool menu_click(int x, int y);
    uint32_t turned[8] = {};      // the frame each knob last turned (TESSERA's shell shows a turning encoder)
    uint32_t midi_count = 0, midi_frame = 0;
    bool midi_known = false;
    std::string version;
    bool fm1_on = false, fm1_mine = false, fm1_live = false, fm1_known = false;
    std::string fm1_text;
    int fm1_req = -1;
    int fm1_seg_at(int x) const;       // TESSERA's menu: 0 OFF, 1 ON, -1 neither
    struct Knob { int x, y, r; const char *name; int role; double angle; };   // role -1: MASTER
    struct Button { int x, y, w, h, bit; const char *face, *sub; const char *tip = nullptr; int hold = -1; };   // tip: its
    // hover card; hold: the FM-1 button a right-click latches in its place (a section's: its FM-1 button held, GLO + ..)
    struct Key { int cx, cy, k; };
    struct FileButton { int x, y, w, h, action; const char *face; };
    std::vector<FileButton> files;
    FileButton usb{};                  // the FM-1's shells: FM-1 USB, under the keys
    FileButton banks[2];               // the 1-4 / 5-8 switch (8 tracks); action: the bank's first track
    int tracks_ = 4, track_now = 0, bank_held = -1;
    // the arrows (Cosmati audit G12): Shift held (either key, any shell), the buttons last lit (the shown page's
    // section), the section button an arrow holds down (-1 none)
    bool shift_held_ = false;
    uint32_t lit_seen = 0;
    int arrow_sec = -1;
    bool page_step(int dir);
    uint32_t hwheel_at = 0;            // the frame of the last sideways page step (hwheel; 0 none yet)
    bool banked() const { return tracks_ > 4 && !expanded(); }   // the 1-4 / 5-8 switch (EXPANDED: TRACKS shows all)
    int bank_at(int x, int y) const;
    int file_req = FILE_NONE, file_held = -1;
    bool midi_press = false; int midi_x0 = 0, midi_y0 = 0;   // MIDI pressed: a click or a drag, not known yet
    std::string note_text;
    static constexpr int SWATCH_R = 9;
    static constexpr int SHELL_GAP = 14;   // (TESSERA's swatch apart from the FM-1's)
    int shell_ = 0, shell_req = -1, shell_hover = -1;
    int skin_x = 0;                    // the sun / moon's left edge in the header (TESSERA's shell; 0 not drawn yet)
    void swatch_xy(int i, int &x, int &y) const;
    int swatch_at(int x, int y) const;
    static constexpr int INK_R = 7;
    std::vector<Ink> inks;
    int ink_now = -1, ink_req = -1, ink_hover = -1, ink_pending = -1;
    void ink_xy(int i, int &x, int &y) const;
    int ink_at(int x, int y) const;
    int note_frames = 0;
    static constexpr int NOTE_FRAMES = 120;   // (a note's 4 s at the window's 30 frames a second)
    std::vector<Knob> knobs;
    std::vector<Button> buttons;
    std::vector<Key> keys;
    char key_short[TESS_KEYS][4] = {}, key_long[TESS_KEYS][16] = {};   // the view's: each key's job on the page
    void draw_key_labels(uint32_t *px, uint32_t col);
    int pitch = 0, kw = 0, kh = 0, sw = 0, kb_w = 928;   // (kb_w: the keybed's width, as wide as the window less 72)
    int KEYBED[4] = {36, 332, 928, 256};   // the keybed: x, y, w, h (TALL: under the knobs' band, shorter keys; layout)
    // held by the mouse and by the computer keyboard, apart (input.keys / input.buttons: the two together)
    uint32_t mouse_keys = 0, mouse_buttons = 0, kbd_keys = 0, kbd_buttons = 0, latch_keys = 0, latch_buttons = 0;
    bool keys_on_ = true;
    int keys_req = -1;
    int listen_ch = 0, listen_last = 16, listen_req = -1, split_note = 48, split_req = -1;
    bool outs_mono_ = false, outs_live_ = false;
    int outs_req = -1;
    int clock_bits_ = 0, clock_req = -1;
    bool clock_standalone_ = false;
    int listen_seg_at(int x) const;
    void merge_held();
    // a drag
    enum { NONE, KNOB, BUTTON, KEY, ZONE, ZONE2, GEN_BUTTON, GEN_VAR, SOUND, CORD, SNAP_DRAG } drag = NONE;
    bool sound_live = false;   // (a browser's sound, or a MATRIX cell, dragged past 5 px: on its way to a TRACKS row, a cell)
    void sound_draw(uint32_t *px);
    int drag_i = -1, last_x = 0, last_y = 0, acc = 0, acc_y = 0;
    bool zone_still = false;
    bool closable_ = false;
    bool sheet_ = false;     // the view's: the page has a sheet (OK held)
    bool standalone_ = false;
    bool hover_help_ = false;
    int knob_speed_ = KNOB_MID, knob_req = -1, keybed_req = -1;
    int hover_req = -1;
    tess_zone_t hover_now = {};   // (the zone sent to the core, and since when; the view's help text for it)
    double hover_t = 0;
    tess_zone_t view_hover = {};
    std::string view_help;
    void hover_send(const tess_zone_t *z);
    int row2_last = -1;       // (TRACKS: the row clicked last, and when: a second click soon is a double-click)
    double row2_t = 0;   // (tess_view_t.closable: a click on nothing closes what is open)   // a value's or a text's zone pressed and not turned yet: its release is a click
    int master_now = 700;   // MASTER as the core has it (the view: the DAW may automate it)
    int master_mine = -1;   // MASTER as this panel last set it, while it turns and a moment after (-1: none): the next
                            // turn goes on from here, not from the view, which is a block or two behind (a fast drag
                            // otherwise loses its steps and the knob stutters)
    uint32_t master_mine_at = 0;   // the frame it was set
    uint32_t frame = 0;     // frames drawn (the breathing LEDs: each window its own)
    int knob_at(int x, int y) const;
    int button_at(int x, int y) const;
    int key_at(int x, int y) const;
    void turn(int i, int n);
    // the screen's zones: the view's last, the mouse over them, a click's time for a double-click
    void draw_body(uint32_t *px, const tess_view_t &v, const tess_tracks_t *t2);
    void draw_hover(uint32_t *px);
    void overlay_inks(const tess_view_t &v);
    // the overlays' inks (cards, menus, the outline round a value), set each draw: NIGHT's and the FM-1 shells' black
    // and yellow, DAY's paper, amber and dark words; the outline on the screen dark amber when its ground is LIGHT
    uint32_t ink_card = 0xFF000000u, ink_hot = 0xFFFFD020u, ink_word = 0xFFB9B2A0u, ink_dim = 0xFF5A5446u,
             ink_edge = 0xFFFFD020u;
    std::vector<tess_zone_t> zones, zones2;   // the FM-1 screen's, the TRACKS screen's (EXPANDED)
    tess_zone_t drag_zone{}, click_zone{};
    bool click_known = false, hover_in = false;
    int hover_x = 0, hover_y = 0, click_x = 0, click_y = 0;
    double click_t = 0;
    int zone_at(int x, int y) const;
    int zone2_at(int x, int y) const;   // a TRACKS zone under the mouse (EXPANDED), -1 none
    int zone_like(const tess_zone_t &z) const;   // the view's zone that is z, -1 none
    tess_zone_t zone_here(int zi, int x, int y) const;
    int slider_at(const tess_zone_t &z, int x) const;   // (a SLIDER: where x is across it, 0..1000)   // zone zi as the core takes it from (x, y): a ROLL with the place
    int place_at(const tess_zone_t &z, int x, int y) const;   // (a map's place: across << 11 | down, each 0..1000)
    void zone_act(const tess_zone_t &z, uint32_t action, int n);
};
