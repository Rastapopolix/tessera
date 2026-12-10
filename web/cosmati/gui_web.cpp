/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* Online Cosmati's window half, on the page's thread (app.js): the plugin's window (platform/plugin/panel.cpp) drawn
 * into a canvas, the mouse and the computer keyboard handed to it as the plugin's GUIs do (gui_x11.cpp), and its asks
 * sent to the core in the AudioWorklet (srv_web.cpp) as wire.h's messages. What the plugin's window gets from its
 * instance at once (a value's words, a card's rows) comes back a frame or two later: the panel waits for it as it
 * waits for the window's tick. What the page does itself (a file picker, a setting kept, the manual) goes out as a
 * TO_PAGE message. */
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "panel.h"
#include "wire_panel.h"

#define EXPORT extern "C" __attribute__((used, visibility("default")))

namespace
{
Panel *panel;
tess_view_t view{};
bool view_got = false;
std::unique_ptr<tess_tracks_t> tracks{new tess_tracks_t()};
bool tracks_got = false, tracks_asked = false;
std::vector<uint32_t> px(Panel::W_MAX * Panel::H_MAX), out;
int pct = 100, out_w = Panel::W, out_h = Panel::H;
std::vector<uint8_t> inbox(1u << 20), outbox;
std::map<std::string, std::string> settings;
std::vector<Panel::Ink> inks;
Panel::GenState gen;
Panel::SnapState snaps;
uint32_t midi_count = 0, ntracks = 8;
int ink_last = -1;
bool changed = false;

void send(const wire::Out &o)
{
    uint32_t n = (uint32_t)o.b.size();
    for (int k = 0; k < 4; k++) outbox.push_back((uint8_t)(n >> (8 * k)));
    outbox.insert(outbox.end(), o.b.begin(), o.b.end());
}
void setting(const char *name, const std::string &v)
{
    settings[name] = v;
    send(wire::Out(wire::P_SETTING).str(name).str(v));
}
std::string setting_get(const char *name)
{
    auto it = settings.find(name);
    return it == settings.end() ? std::string() : it->second;
}

void tracks_want();

/* a shell picked (TESSERA's menu, the sun / moon): as the plugin's Tessera::shell_picked, NIGHT <-> DAY keeps the ink
 * and turns the screen's ground (DAY: LIGHT, NIGHT: DARK); any other change takes the new shell's ink. Kept */
enum { FM1_OFF, FM1_LOOKING, FM1_DENIED, FM1_OLD, FM1_LIVE };   // (FM-1 USB as the page has it: gui_fm1)
int fm1_state = FM1_OFF;
int shell_was = -1;   // (the shell before a pick: the panel shows a picked shell at once)
void set_shell(int sh)
{
    const int day = Panel::shell_count() - 1;
    const int was = shell_was;
    shell_was = sh;
    const bool skin = Panel::shell_native(was) && Panel::shell_native(sh), ground = sh == day || was == day;
    panel->set_shell(sh);
    if (!skin)
    {
        send(wire::Out(wire::INK_NAME).str(Panel::shell_ink(sh)));
        setting("ink", "");
    }
    if (ground) send(wire::Out(wire::GROUND).i32(sh == day ? 1 : 0));
    setting("shell", Panel::shell_id(sh));
    tracks_want();
}

/* KEYBED (TESSERA's menu): FULL or SHORT, the panel shorter with it; kept */
void set_keybed(bool sh)
{
    Panel::keys_short = sh;
    panel->relayout();
    setting("keys_short", sh ? "1" : "0");
}

/* MODE (TESSERA's menu or the page's MODE): FM-1, WIDE or TALL, kept. Only TESSERA's own shells are EXPANDED, so WIDE
 * or TALL from an FM-1 shell goes back to TESSERA's NIGHT */
void set_mode(int m)
{
    if (m != Panel::MODE_FM1 && !Panel::shell_native(panel->shell())) set_shell(0);
    panel->set_tall(m == Panel::MODE_TALL);
    panel->set_expanded(m != Panel::MODE_FM1);
    setting("mode", m == Panel::MODE_TALL ? "tall" : m == Panel::MODE_WIDE ? "wide" : "fm1");
}

void tracks_want()
{
    bool want = panel->expanded();
    if (want != tracks_asked)
    {
        tracks_asked = want;
        tracks_got = false;
        send(wire::Out(wire::TRACKS_ON).u8(want));
    }
}

// the window's tick's asks (gui.h's gui_*_tick, gui_x11.cpp's files()), each handed on as a message
void asks()
{
    using namespace wire;
    if (changed || panel->input.changed)
    {
        send(put_input(panel->input));
        changed = false;
    }
    if (int k = panel->take_keys_request(); k >= 0) panel->set_keys(k == 1), setting("keys", k == 1 ? "1" : "0");
    if (int h = panel->take_hover_request(); h >= 0) panel->set_hover_help(h == 1), setting("hover_help", h == 1 ? "1" : "0");
    if (int sh = panel->take_shell_request(); sh >= 0) set_shell(sh);
    if (int ik = panel->take_ink_request(); ik >= 0) send(Out(INK).i32(ik));
    switch (int req = panel->take_file_request())
    {
    case Panel::FILE_NONE: break;
    case Panel::FILE_OPEN: send(Out(P_PICK_OPEN)); break;
    case Panel::FILE_SAVE: send(Out(SAVE)); break;
    case Panel::FILE_SAVE_FM1:
    {
        Out o(SAVE_FM1);
        for (int i = 0; i < 4; i++) o.i32(panel->fm1_pick()[i]);
        send(o);
        break;
    }
    case Panel::FILE_MANUAL: send(Out(P_URL).str(Panel::manual_url())); break;
    case Panel::FILE_MIDI:
    case Panel::FILE_MIDI_DRAG: send(Out(P_MIDI_CLIP)); break;   // (the page adds the time: MIDI_CLIP)
    default: panel->note("SAMPLES: NOT IN THE WEB VERSION YET"); (void)req; break;
    }
    if (int f = panel->take_fm1_request(); f >= 0)   // FM-1 USB: the page's link (Web MIDI with SysEx)
    {
        fm1_state = f == 1 ? FM1_LOOKING : FM1_OFF;
        send(Out(P_FM1).i32(f == 1 ? 1 : 0));
        setting("fm1", f == 1 ? "1" : "0");
    }
    {
        static const char *const SAID[] = {"OFF", "NO FM-1 FOUND", "NO MIDI ACCESS", "UPDATE THE FM-1", "FM-1 CONNECTED"};
        panel->set_fm1(fm1_state != FM1_OFF, true, fm1_state == FM1_LIVE, SAID[fm1_state]);
    }
    // a word value's list, a card (J11, J12, samples 1c): asked for, answered by R_WORDS, R_PROPS, R_PAD
    tess_zone_t z;
    if (panel->take_drop_request(z)) send(Out(WORDS).pod(z));
    int track = 0;
    std::vector<Panel::PropRow> rows;
    int w = panel->take_props_request(track, rows);
    if (w == Panel::PROPS_PAD_READ)
    {
        int sx, sy;
        panel->props_pad_place(sx, sy);
        send(Out(PAD_READ).i32(sx).i32(sy));
    }
    else if (w == Panel::PROPS_APPLY && panel->props_pad() >= 0)
    {
        Out o(PAD_APPLY);
        o.i32(track).i32(panel->props_pad());
        put_rows(o, rows);
        send(o);
    }
    else if (w == Panel::PROPS_READ)
        send(Out(PROPS_READ).i32(track));
    else if (w == Panel::PROPS_APPLY)
    {
        Out o(PROPS_APPLY);
        o.i32(track);
        put_rows(o, rows);
        send(o);
    }
    Panel::GenRequest g = panel->take_gen_request();
    if (g.what != Panel::GEN_NONE)
    {
        send(Out(GEN).i32(g.what).i32(g.style).i32(g.variation).i32(g.dir));
        setting("gen_variation", std::to_string(g.variation));
        setting("gen_style", std::to_string(g.style));
    }
    panel->set_gen(gen);
    Panel::SnapRequest s = panel->take_snap_request();
    if (s.what != Panel::SNAP_NONE) send(Out(SNAP).i32(s.what).i32(s.slot).i32(s.value));
    panel->set_snaps(snaps);
    panel->set_samples_undo(-1);
    panel->set_samples_missing(0);
    if (panel->take_embed_request() >= 0) panel->note("SAMPLES: NOT IN THE WEB VERSION YET");
    Panel::TrackRequest t = panel->take_track_request();
    if (t.what != Panel::TR_NONE) send(Out(TRACK).i32(t.what).i32(t.track));
    // MODE and SIZE: the mode kept; the size is the page's (it fits the browser's window)
    if (int m = panel->take_mode_request(); m >= 0) set_mode(m);
    if (int k = panel->take_knob_request(); k >= 0) setting("knob_speed", std::to_string(k));
    if (int kb = panel->take_keybed_request(); kb >= 0) set_keybed(kb == 1);
    if (panel->take_size_request() > 0) panel->note("THE SIZE FOLLOWS THE BROWSER'S WINDOW");
    panel->set_size_pct(pct);
    tracks_want();
    // LISTEN, OUTPUTS, CLOCK OUT: the plugin's, not here yet
    if (panel->take_listen_request() >= 0 || panel->take_split_request() >= 0) panel->note("LISTEN: NOT IN THE WEB VERSION YET");
    if (panel->take_outs_request() >= 0) panel->note("THE WEB VERSION HAS ONE STEREO OUTPUT");
    if (panel->take_clock_request() >= 0) panel->note("CLOCK OUT: NOT IN THE WEB VERSION YET");
    panel->set_listen(0);
    panel->set_split(48);
    panel->set_outs(false, false);
    panel->set_clock(0, true);
    panel->set_midi(midi_count);
    // the screen's ink changed (MENU > COLOR, a pick): the next visit's
    if (view_got)
    {
        if (ink_last >= 0 && (int)view.ink != ink_last && (int)view.ink < (int)inks.size()) setting("ink", inks[view.ink].name);
        ink_last = (int)view.ink;
    }
}

void handle(wire::In &in)
{
    using namespace wire;
    switch (in.kind())
    {
    case R_VIEW:
        in.pod(view);
        view_got = true;
        break;
    case R_TRACKS:
        in.pod(*tracks);
        tracks_got = true;
        break;
    case R_STATE:
        gen.style = in.i32(), gen.variation = in.i32(), gen.at = in.i32(), gen.made = in.i32(), gen.seed = in.u32();
        gen.before = in.u8() != 0;
        snaps.has[0] = in.u8() != 0, snaps.has[1] = in.u8() != 0, snaps.active = in.i32(), snaps.morph = in.i32();
        midi_count = in.u32();
        if (uint32_t n = in.u32(); n != ntracks && n) ntracks = n, panel->set_tracks((int)n);
        break;
    case R_WORDS:
    {
        tess_zone_t z{};
        in.pod(z);
        int cur = in.i32();
        std::vector<std::string> words;
        for (uint32_t i = 0, n = in.u32(); i < n && !in.bad && i < 256; i++) words.push_back(in.str());
        panel->drop_show(z, words, cur);
        break;
    }
    case R_PROPS:
        panel->props_show(get_rows(in));
        break;
    case R_PAD:
    {
        int track = in.i32(), pad = in.i32();
        std::string title = in.str();
        panel->props_show_pad(track, pad, title, get_rows(in));
        break;
    }
    case R_TOAST:
        panel->note(in.str());
        break;
    case R_STYLES:
    {
        std::vector<std::string> names;
        for (uint32_t i = 0, n = in.u32(); i < n && !in.bad && i < 64; i++) names.push_back(in.str());
        panel->set_gen_styles(names);
        panel->gen_asked();
        // the style and VARIATION last picked (a setting)
        std::string st = setting_get("gen_style"), var = setting_get("gen_variation");
        if (!st.empty() || !var.empty())
        {
            gen.style = st.empty() ? 0 : std::atoi(st.c_str());
            gen.variation = var.empty() ? 100 : std::atoi(var.c_str());
            send(Out(GEN).i32(Panel::GEN_SET).i32(gen.style).i32(gen.variation).i32(0));
        }
        break;
    }
    case R_INKS:
        inks.clear();
        for (uint32_t i = 0, n = in.u32(); i < n && !in.bad && i < 64; i++)
        {
            Panel::Ink k{};
            k.name = in.str();
            for (uint32_t &c : k.rgb) c = in.u32();
            inks.push_back(k);
        }
        panel->set_inks(inks);
        break;
    default:
        break;
    }
}
}   // namespace

// ---- app.js's interface
EXPORT uint8_t *gui_inbox(uint32_t n)
{
    if (inbox.size() < n) inbox.resize(n);
    return inbox.data();
}
EXPORT void gui_take(uint32_t n)   // a message from the core (or the page: a setting, a toast), n bytes at gui_inbox
{
    wire::In in(inbox.data(), n);
    handle(in);
}
EXPORT uint8_t *gui_outbox() { return outbox.data(); }
EXPORT uint32_t gui_outbox_size() { return (uint32_t)outbox.size(); }
EXPORT void gui_outbox_clear() { outbox.clear(); }

/* a setting kept in the browser, before gui_init (name and value: n1 and n2 bytes at gui_inbox) */
EXPORT void gui_setting(uint32_t n1, uint32_t n2)
{
    settings[std::string((const char *)inbox.data(), n1)] = std::string((const char *)inbox.data() + n1, n2);
}

EXPORT void gui_init()
{
    panel = new Panel();
    int sh = Panel::shell_by_id(setting_get("shell"));
    panel->set_shell(sh >= 0 && Panel::shell_native(sh) ? sh : 0);
    panel->set_keys(setting_get("keys") != "0");
    panel->set_hover_help(setting_get("hover_help") == "1");
    {
        std::string k = setting_get("knob_speed");
        panel->set_knob_speed(k.empty() ? Panel::KNOB_MID : k[0] - '0');
    }
    Panel::keys_short = setting_get("keys_short") == "1";
    panel->set_version("web");
    panel->set_standalone(true);
    panel->set_web(true);
    panel->set_tracks((int)ntracks);
    std::string m = setting_get("mode");
    if (m.empty()) m = "wide";   // (a first visit: WIDE, the FM-1 screen and the 8 tracks)
    panel->set_tall(m == "tall");
    panel->set_expanded(m == "tall" || m == "wide");
    // the shell's ink, then the ink last shown
    wire::Out o(wire::INK_NAME);
    o.str(Panel::shell_ink(panel->shell()));
    send(o);
    if (!setting_get("ink").empty()) send(wire::Out(wire::INK_NAME).str(setting_get("ink")));
    send(wire::Out(wire::GROUND).i32(panel->day() ? 1 : 0));   // (DAY's ground LIGHT, NIGHT's DARK)
    shell_was = panel->shell();
    tracks_want();
}

/* MODE from the page's bar: m Panel::MODE_FM1, MODE_WIDE or MODE_TALL (-1: none); the mode shown now */
EXPORT int gui_mode(int m)
{
    if (m >= Panel::MODE_FM1 && m <= Panel::MODE_TALL) set_mode(m);
    return panel->expanded() ? panel->mode_now() : (int)Panel::MODE_FM1;
}

/* FM-1 USB, as the page's link goes: FM1_OFF .. FM1_LIVE */
EXPORT void gui_fm1(int st) { fm1_state = st >= FM1_OFF && st <= FM1_LIVE ? st : FM1_OFF; }

/* the panel's size at 1:1 (FM-1, WIDE or TALL), for the page to fit the canvas */
EXPORT int gui_panel_w() { return panel->width(); }
EXPORT int gui_panel_h() { return panel->height(); }

/* the mouse, in the canvas's pixels (the panel at gui_draw's pct): what 0 down, 1 move, 2 up, 3 wheel (n notches, + up),
 * 4 sideways (n + right), 5 right button down (a latch, a menu, a help card), 6 / 7 the back / forward button (n 1 down,
 * 0 up), 8 right button up (a right-drag on NOTES' steps ends); mods bit 1 Ctrl / Cmd (type a value), 2 Shift (fine), 4 Alt */
EXPORT int gui_mouse(int what, int x, int y, int n, int mods)
{
    panel->set_mods(mods & 1, mods & 2, mods & 4);
    int ax, ay;
    panel->to_panel(x, y, pct, ax, ay);
    bool c = false;
    switch (what)
    {
    case 0: c = panel->down(ax, ay); break;
    case 1: c = panel->move(ax, ay); break;
    case 2: c = panel->up(ax, ay); break;
    case 3: c = panel->wheel(ax, ay, n); break;
    case 4: c = panel->hwheel(n); break;
    case 5: c = panel->latch(ax, ay); break;
    case 8: c = panel->right_up(ax, ay); break;
    case 6:
    case 7: c = panel->side_button(what == 7, n != 0); break;
    default: break;
    }
    changed |= c;
    asks();   // (now, in the click's own event: a file picker needs it)
    return c;
}
/* the computer keyboard: code a PC scan code (Panel::key; app.js maps KeyboardEvent.code) or Panel::KEY_*; 1: taken */
EXPORT int gui_key(int code, int down)
{
    bool c = panel->key(code, down != 0);
    changed |= c;
    return c;
}
/* a character typed while NAME, a value's box or the palette is open (gui_typing): 1 taken */
EXPORT int gui_typing() { return panel->typing(); }
EXPORT int gui_text(uint32_t ch)
{
    bool c = panel->text(ch);
    changed |= c;
    asks();
    return c;
}
/* Ctrl / Cmd + a letter (panel.h shortcut: 'O' 'S' 'C' 'V' 'v' 'B' 'K' 'M' 'R' 'r', Alt+Up / Down '^' '_'): 1 taken */
EXPORT int gui_shortcut(int c)
{
    bool t = panel->shortcut((char)c);
    changed |= t;
    asks();
    return t;
}
EXPORT void gui_blur() { changed |= panel->release_keys(); }

/* a tick (~30 a second, or each animation frame): the asks handed on, the window drawn at pct % into gui_pixels
 * (gui_out_w x gui_out_h, RGBA bytes, as a canvas's ImageData) */
const int WEB_PCT_MIN = 50;
EXPORT void gui_draw(int p)
{
    pct = std::max(WEB_PCT_MIN, std::min(p, Panel::size_fit(p, panel->expanded())));   // (a small window: down to 50 %)
    asks();
    const int pw = panel->width(), ph = panel->height();
    out_w = pw * pct / 100, out_h = ph * pct / 100;
    out.resize((size_t)out_w * out_h);
    panel->draw(px.data(), view, panel->expanded() && tracks_got ? tracks.get() : nullptr);
    Panel::scale(px.data(), out.data(), pw, ph, pct);
    panel->crisp_paint(px.data(), out.data(), out_w, pct);
    for (uint32_t &c : out)   // (0xAARRGGBB -> the canvas's R G B A bytes)
        c = 0xFF000000u | (c & 0x0000FF00u) | (c >> 16 & 0xFFu) | (c & 0xFFu) << 16;
}
EXPORT uint32_t *gui_pixels() { return out.data(); }
EXPORT int gui_out_w() { return out_w; }
EXPORT int gui_out_h() { return out_h; }
EXPORT int gui_has_view() { return view_got; }
