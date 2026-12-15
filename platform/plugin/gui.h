/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The plugin window: a native child window of the host's (Win32, X11 or Cocoa) showing the Panel. gui_win32.cpp,
 * gui_x11.cpp and gui_mac.mm implement it (gui_none.cpp: none, for a platform without one). All on the host's main
 * thread. */
#pragma once
#include <clap/clap.h>

#include <memory>
#include <cstdio>
#include <string>
#include <vector>

#include "fm1_link.h"
#include "panel.h"
#include "projfile.h"
#include "samples.h"

/* the window's instance (tessera_clap.cpp): the latest view its audio thread made, and the panel's input for it */
struct GuiLink
{
    virtual ~GuiLink() = default;
    virtual void view(tess_view_t &v) = 0;
    virtual void input(PanelInput &in) = 0;
    /* the project files (on the host's main thread), each returning what to show under the keys: open a .tsp or an
     * FM-1 backup (its music playing, its slots A..D); save the project as a .tsp; the name to offer for that */
    virtual std::string open_file(const std::string &path_utf8) = 0;
    virtual std::string save_file(const std::string &path_utf8) = 0;
    virtual std::string file_name() = 0;
    /* SAVE FOR FM-1: the project with the tracks pick[0..3] as 1..4 (renumbered as a move), the open one untouched; what
     * to show. Its file's name to offer */
    virtual std::string save_for_fm1(const std::string &, const int[4]) { return ""; }
    virtual std::string file_name_fm1() { return file_name(); }
    /* MIDI: the notes played since PLAY as a .mid clip (Documents/Tessera/MIDI); what to show */
    virtual std::string export_midi() { return ""; }
    /* MIDI dragged off: the clip as a .mid in a temporary folder, for the system's drag (path); what to show instead
     * when there is none (path empty) */
    virtual std::string midi_drag_file(std::string &path) { path.clear(); return "NO CLIP TO DRAG"; }
    /* the shell the window shows (Panel::shell_count), and one picked under the keys: the instance sets its ink and
     * remembers it for the next window */
    virtual int shell() = 0;
    virtual void shell_picked(int i) = 0;
    /* the screen's inks, MENU > COLOR's choices (the swatches under the buttons); one picked there: the instance sets
     * it; the ink the screen shows changed (a pick, a shell's ink, MENU > COLOR): remembered for the next window */
    virtual std::vector<Panel::Ink> inks() = 0;
    virtual void ink_picked(int i) = 0;
    virtual void ink_seen(int i) = 0;
    /* the build's tracks (4 or 8: the window's 1-4 / 5-8 switch) */
    virtual int tracks() = 0;
    /* MIDI in so far (notes and messages from the host, a count that wraps): TESSERA's shell lights its MIDI lamp */
    virtual uint32_t midi_count() { return 0; }
    /* the standalone app (no DAW's transport): its own shortcuts (Panel::set_standalone) */
    virtual bool standalone() { return false; }
    /* an FM-1 on USB (fm1_link.h): this instance's state, and a click: on (taken from any other Tessera) or off (for
     * every Tessera) */
    virtual Fm1Link::State fm1_state() { return Fm1Link::OFF; }
    virtual void fm1_set(bool on) { (void)on; }
    /* SIZE (TESSERA's menu): the window's size now in % (75 to 200; EXPANDED to 150: Panel::size_fit), and a
     * pick: the instance remembers it for every window and asks the host for the new size */
    virtual int size_pct() { return 100; }
    virtual void size_pick(int pct) { (void)pct; }
    /* MODE (TESSERA's menu): EXPANDED picked (remembered for every window; the window is EXPANDED in TESSERA's shell),
     * and a pick (the host asked for the new size); TRACKS as the core last drew it (EXPANDED: false if none yet) */
    virtual bool expanded() { return false; }
    virtual bool tall() { return false; }   // EXPANDED's TALL layout (F6) picked, or chosen for a narrow screen
    virtual void mode_pick(int mode) { (void)mode; }   // Panel::MODE_FM1, MODE_WIDE, MODE_TALL
    virtual bool tracks_view(tess_tracks_t &t) { t.w = t.h = 0; t.zone_count = 0; return false; }
    /* GENERATE (TESSERA's strip; on the host's main thread): the styles' names (none: a build without it); a new piece
     * in a style at a VARIATION, from a new seed; before / after; a piece made before made again (dir -1 an older one,
     * +1 a newer); the style and VARIATION picked (remembered for the next window). Each returns what to show under the
     * keys (empty: nothing). gen_state: what the window shows */
    virtual std::vector<std::string> gen_styles() { return {}; }
    virtual std::string generate(int style, int variation) { (void)style; (void)variation; return ""; }
    virtual std::string gen_swap() { return ""; }
    virtual std::string gen_recall(int dir) { (void)dir; return ""; }
    virtual void gen_pick(int style, int variation) { (void)style; (void)variation; }
    virtual Panel::GenState gen_state() { return {}; }
    /* TRACK (TESSERA's menu, Ctrl+C / Ctrl+V ..; on the host's main thread): what (Panel::TR_*) done to track; what to
     * show under the keys */
    virtual std::string track_do(int what, int track) { (void)what; (void)track; return ""; }
    /* the track whose last sample drop can be undone (UNDO SAMPLES, track_do TR_UNDO_SAMPLES), -1 none */
    virtual int samples_undo() { return -1; }
    /* samples 2c: the tracks (a bit each) with pads whose files were not found (FIND MISSING...); EMBED IN DAW PROJECT
     * (the setting embed_samples, on unless set off) */
    virtual uint32_t samples_missing() { return 0; }
    virtual bool embed_on() { return true; }
    virtual void embed_set(bool on) { (void)on; }
    /* a folder picked for req (Panel::FILE_FOLDER: the sample folder; FILE_RELINK: the missing pads looked for in it);
     * what to show under the keys */
    virtual std::string folder_picked(int req, const std::string &path) { (void)req, (void)path; return ""; }
    virtual std::string sample_folder_now() { return ""; }   // (where the folder picker starts)
    /* A / B (Panel::SnapState): what the instance has; a press (Panel::SNAP_*): what to show */
    virtual Panel::SnapState snap_state() { return {}; }
    virtual std::string snap_do(int what, int slot, int value) { (void)what, (void)slot, (void)value; return ""; }
    /* a word value's list (Cosmati audit J11; on the host's main thread): the words of the value on screen zone z
     * (Panel::drop_words, from the core under the instance's lock) and the one it has; false: not a word value */
    virtual bool word_list(const tess_zone_t &z, std::vector<std::string> &words, int &cur)
    {
        (void)z, (void)cur;
        words.clear();
        return false;
    }
    /* a track's properties card (Cosmati audit J12; on the host's main thread): apply false, the rows read (Panel::
     * props_read); true, the changed ones set (Panel::props_apply), both from the core under the instance's lock */
    virtual bool track_props(int track, std::vector<Panel::PropRow> &rows, bool apply)
    {
        (void)track, (void)apply;
        rows.clear();
        return false;
    }
    /* a pad's card (user samples, step 1c; on the host's main thread): apply false, the rows read for the lane at
     * (sx, sy) on the screen of the selected track (Panel::pad_props_read; track, pad and title set; false: none, title
     * the reason if any); true, the changed ones set on track's pad (Panel::pad_props_apply); under the instance's lock */
    virtual bool pad_props(int &track, int &pad, int sx, int sy, std::vector<Panel::PropRow> &rows, std::string &title,
                           bool apply)
    {
        (void)track, (void)pad, (void)sx, (void)sy, (void)apply;
        rows.clear(), title.clear();
        return false;
    }
    /* user samples (step 1b): WAV / AIFF files, or folders of them, dropped on the window at track (-1: the selected
     * one); sx, sy the place on the FM-1's screen (-1: elsewhere), for a DRUM grid's lane. Loaded off the window's
     * thread; returns what to show now ("LOADING .."), the result comes as a toast */
    virtual std::string drop_samples(int track, int sx, int sy, const std::vector<std::string> &paths)
    {
        (void)track, (void)sx, (void)sy, (void)paths;
        return "NO SAMPLES IN THIS BUILD";
    }
    /* samples 5, the SAMPLES browser (Panel::samples_toggle): the rows for the kit dir ("" the sample folder's top) or,
     * find not empty, the files anywhere in the folder FIND keeps (Panel::SmpItem), and the folder; audition: a file
     * heard now on the main output (path "" stops it); its load goes as a drop (drop_samples) */
    virtual std::vector<Panel::SmpItem> samples_list(const std::string &dir, const std::string &find, std::string &folder)
    {
        (void)dir, (void)find;
        folder.clear();
        return {};
    }
    virtual std::string audition(const std::string &path) { (void)path; return ""; }
    /* a toast (Cosmati audit G9): what happened out of the window's view since its last tick (empty: nothing) */
    virtual std::string take_toast() { return ""; }
    /* KEYS (TESSERA's menu): whether the computer keyboard plays Tessera, the same for every window (a setting) */
    // LISTEN: the MIDI channel whose notes set the key and GENERATE (listen.h), 0 off; this instance's
    virtual int listen_channel() { return 0; }
    virtual void listen_pick(int ch) { (void)ch; }
    // LISTEN's SPLIT: the first note that sets the key (the notes under it GENERATE), a C 12..108; this instance's
    virtual int listen_split_note() { return 48; }
    virtual void listen_split_pick(int note) { (void)note; }
    virtual bool keys_on() { return projfile::setting_get("keys") != "0"; }
    virtual void keys_set(bool on) { projfile::setting_put("keys", on ? "1" : "0"); }
    /* HOVER HELP (TESSERA's menu), remembered as KEYS is: off unless turned on */
    virtual bool hover_help_on() { return projfile::setting_get("hover_help") == "1"; }
    virtual void hover_help_set(bool on) { projfile::setting_put("hover_help", on ? "1" : "0"); }
    /* KNOBS (TESSERA's menu): Panel::KNOB_SLOW .. KNOB_FAST, remembered for every window (none: MID) */
    virtual int knob_speed()
    {
        std::string k = projfile::setting_get("knob_speed");
        return k.empty() ? Panel::KNOB_MID : k[0] - '0';
    }
    virtual void knob_speed_set(int s) { projfile::setting_put("knob_speed", std::to_string(s)); }
    /* OUTPUTS (TESSERA's menu): the track ports mono or stereo, the setting (the next instance's) and this instance's */
    virtual bool outs_mono() { return false; }
    virtual bool outs_live_mono() { return false; }
    virtual void outs_set(bool mono) { (void)mono; }
    /* CLOCK OUT (TESSERA's menu): bit 1 MIDI clock (the standalone app's MIDI out), bit 2 pulses on the CLOCK port;
     * this instance's, and the setting for a new one */
    virtual int clock_out() { return 0; }
    virtual void clock_set(int bits) { (void)bits; }
};

/* each window's tick: a click on FM-1 USB handed on, and its state shown */
inline void gui_fm1_tick(Panel &panel, GuiLink *link)
{
    int f = panel.take_fm1_request();
    if (f >= 0)
        link->fm1_set(f == 1);
    Fm1Link::State s = link->fm1_state();
    panel.set_fm1(s != Fm1Link::OFF, s != Fm1Link::ELSEWHERE, s == Fm1Link::LIVE, fm1_state_text(s));
}

/* each window's tick: MODE and SIZE picked in the menu handed on; the mode and the size shown */
inline void gui_size_tick(Panel &panel, GuiLink *link)
{
    int m = panel.take_mode_request();
    if (m >= 0)
        link->mode_pick(m);
    panel.set_tall(link->tall());
    panel.set_expanded(link->expanded());
    int pct = panel.take_size_request();
    if (pct > 0)
        link->size_pick(pct);
    panel.set_size_pct(link->size_pct());
    int k = panel.take_knob_request();   // (KNOBS: remembered; each window takes it as it opens)
    if (k >= 0)
        link->knob_speed_set(k);
}

/* each window's tick: LISTEN and SPLIT in the menu (a step asked for handed on, the channel and SPLIT shown) */
inline void gui_listen_tick(Panel &panel, GuiLink *link)
{
    int ch = panel.take_listen_request();
    if (ch >= 0)
        link->listen_pick(ch);
    int sp = panel.take_split_request();
    if (sp >= 0)
        link->listen_split_pick(sp);
    panel.set_listen(link->listen_channel());
    panel.set_split(link->listen_split_note());
    int o = panel.take_outs_request();   // (OUTPUTS: the setting; this instance keeps its ports)
    if (o >= 0)
        link->outs_set(o == 1);
    panel.set_outs(link->outs_mono(), link->outs_live_mono());
    int k = panel.take_clock_request();   // (CLOCK OUT: MIDI and PULSE, each on or off)
    if (k >= 0)
        link->clock_set(k);
    panel.set_clock(link->clock_out(), link->standalone());
}

/* each window's tick: a click on a value let go, its words asked for (J11): the list shown, or none and the click goes on */
/* files dropped on the window at (x, y) (the window's pixels, as the mouse's), from each backend's drop handler: WAV /
 * AIFF files or folders are user samples (GuiLink::drop_samples, where Panel::drop_at says), anything else the first
 * one opened as a project (.tsp, an FM-1 backup); what happened shown under the keys */
inline void gui_drop_files(Panel &panel, GuiLink *link, int x, int y, const std::vector<std::string> &paths)
{
    if (paths.empty() || !link) return;
    bool sound = false;
    for (const std::string &p : paths) sound = sound || samples::droppable(p);
    if (!sound)
    {
        panel.note(link->open_file(paths[0]));
        return;
    }
    int track, sx, sy;
    panel.drop_at(x, y, track, sx, sy);
    panel.note(link->drop_samples(track, sx, sy, paths));
}

inline void gui_drop_tick(Panel &panel, GuiLink *link)
{
    tess_zone_t z;
    if (!panel.take_drop_request(z))
        return;
    std::vector<std::string> words;
    int cur = -1;
    if (!link->word_list(z, words, cur))
        words.clear();
    panel.drop_show(z, words, cur);
}

/* each window's tick: GENERATE's strip (its styles once; a press handed on, its answer shown; the state shown); TRACK's
 * picks handed on; a word value's list (gui_drop_tick) */
/* each window's tick: a track's properties card asked for (J12): its rows read and shown, or its changes set */
inline void gui_props_tick(Panel &panel, GuiLink *link)
{
    int track = 0;
    std::vector<Panel::PropRow> rows;
    int w = panel.take_props_request(track, rows);
    if (w == Panel::PROPS_PAD_READ)   // (samples 1c: a pad's card)
    {
        int sx, sy, pad = -1;
        std::string title;
        panel.props_pad_place(sx, sy);
        if (!link->pad_props(track, pad, sx, sy, rows, title, false))
            rows.clear();
        panel.props_show_pad(track, pad, title, rows);
        return;
    }
    if (w == Panel::PROPS_APPLY && panel.props_pad() >= 0)
    {
        std::string title;
        int pad = panel.props_pad();
        if (link->pad_props(track, pad, -1, -1, rows, title, true))
            panel.note(title + " CHANGED");
        return;
    }
    if (w == Panel::PROPS_READ)
    {
        if (!link->track_props(track, rows, false))
            rows.clear();
        panel.props_show(rows);
    }
    else if (w == Panel::PROPS_APPLY && link->track_props(track, rows, true))
    {
        char said[24];
        std::snprintf(said, sizeof said, "T%d CHANGED", track + 1);
        panel.note(said);
    }
}

/* a save dialog's name to offer, and the path picked saved: SAVE (the project) or SAVE FOR FM-1 (Panel::fm1_pick) */
inline std::string gui_save_name(GuiLink *link, int req)
{
    return req == Panel::FILE_SAVE_FM1 ? link->file_name_fm1() : link->file_name();
}
inline std::string gui_save(Panel &panel, GuiLink *link, int req, const std::string &path)
{
    return req == Panel::FILE_SAVE_FM1 ? link->save_for_fm1(path, panel.fm1_pick()) : link->save_file(path);
}

inline void gui_gen_tick(Panel &panel, GuiLink *link)
{
    gui_drop_tick(panel, link);
    gui_props_tick(panel, link);
    if (!panel.gen_known())
    {
        panel.set_gen_styles(link->gen_styles());
        panel.gen_asked();
    }
    Panel::GenRequest r = panel.take_gen_request();
    if (r.what != Panel::GEN_NONE)
    {
        link->gen_pick(r.style, r.variation);
        std::string said = r.what == Panel::GEN_MAKE   ? link->generate(r.style, r.variation)
                           : r.what == Panel::GEN_SWAP   ? link->gen_swap()
                           : r.what == Panel::GEN_RECALL ? link->gen_recall(r.dir)
                                                         : std::string();
        if (!said.empty())
            panel.note(said);
    }
    panel.set_gen(link->gen_state());
    Panel::SnapRequest sr = panel.take_snap_request();   // (A / B, MORPH)
    if (sr.what != Panel::SNAP_NONE)
    {
        std::string said = link->snap_do(sr.what, sr.slot, sr.value);
        if (!said.empty())
            panel.note(said);
    }
    panel.set_snaps(link->snap_state());
    panel.set_samples_undo(link->samples_undo());
    {   // the SAMPLES browser (samples 5): its rows asked for, a file heard, loaded (as a drop), or the hearing stopped
        std::string dir, find, folder;
        if (panel.take_samples_list(dir, find))
        {
            std::vector<Panel::SmpItem> items = link->samples_list(dir, find, folder);
            panel.samples_show(items, folder);
        }
        Panel::SmpRequest q = panel.take_samples_request();
        if (q.what == Panel::SMP_HEAR || q.what == Panel::SMP_STOP)
        {
            std::string said = link->audition(q.what == Panel::SMP_HEAR ? q.path : "");
            if (!said.empty()) panel.note(said);
        }
        else if (q.what == Panel::SMP_LOAD)
        {
            link->audition("");
            panel.note(link->drop_samples(q.track, -1, -1, {q.path}));
        }
    }
    panel.set_samples_missing(link->samples_missing());
    if (int e = panel.take_embed_request(); e >= 0)   // (SAMPLES' EMBED)
        link->embed_set(e == 1);
    panel.set_embed(link->embed_on());
    Panel::TrackRequest t = panel.take_track_request();   // (TRACK: copy, paste, move)
    if (t.what != Panel::TR_NONE)
    {
        std::string said = link->track_do(t.what, t.track);
        if (!said.empty())
            panel.note(said);
    }
    std::string toast = link->take_toast();
    if (!toast.empty())
        panel.note(toast);
}

/* the plugin's version, for the window's ABOUT (TESS_VERSION, CMakeLists.txt) */
inline const char *tess_version()
{
#ifdef TESS_VERSION_STR
    return TESS_VERSION_STR;
#else
    return "";
#endif
}

class Gui
{
  public:
    virtual ~Gui() = default;
    virtual bool set_parent(const clap_window_t *w) = 0;
    virtual bool show() = 0;
    virtual bool hide() = 0;
    virtual void tick() = 0;   // ~30 times a second (X11: from the host's timer)
    /* the window's size: the panel at pct % (100, 125, 150, 200), its width the panel's (FM-1 or EXPANDED: the window
     * follows Panel::width() each tick); before set_parent, the size it opens at */
    virtual void set_scale(int pct) { (void)pct; }
    static const char *api();  // CLAP_WINDOW_API_WIN32 / _X11 / _COCOA, or nullptr
    /* the main screen's width in the units a window is sized in (X11 and Windows pixels, macOS points; the room the
     * OS leaves where it says), 0 if unknown: whether EXPANDED fits, for a window with no MODE picked yet */
    static int screen_width();
    static std::unique_ptr<Gui> make(const clap_host_t *host, GuiLink *link);
    /* the standalone app quitting with unsaved changes (tessera_clap.cpp, quit_ext.h): the system's own box, "save the
     * changes to name?" with SAVE, DON'T SAVE and CANCEL; a platform with no standalone app answers QUIT_DONT */
    enum { QUIT_SAVE, QUIT_DONT, QUIT_CANCEL };
    static int ask_save_on_quit(const std::string &name);
    /* the system's save dialog for a .tsp, name offered in the user's preset folder: false if cancelled, else path */
    static bool save_dialog(const std::string &name, std::string &path_utf8);
    /* a message in the system's own box (a save on quitting that failed) */
    static void tell(const std::string &what);
};
