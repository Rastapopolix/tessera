/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* Tessera as a CLAP instrument (phase 0 spike). clap-wrapper turns the same code into VST3 and a standalone app
 * (CMakeLists.txt). What it does:
 *   - 8 tracks (core_defs.txt CORE_TRACKS=8: the FM-1's 4, then 5..8 on the panel's second bank);
 *   - outputs: the main mix, then TRACK 1..8 alone (the FM-1's USB stems), then CLOCK (pulses for a modular: 4 a beat
 *     on the left, a reset on the right as the song starts or jumps back; CLOCK OUT PULSE in TESSERA's menu); a MIDI
 *     out with every track's notes on its own channel (Settings > NOTES OUT ALL by default here; GLO > MIDI OUT per
 *     track), and in the standalone app MIDI clock, START and STOP too (CLOCK OUT MIDI);
 *   - the core runs at 44.1 kHz (tess_core.h) and is resampled (linear) to the host's rate;
 *   - notes and MIDI in (CLAP or MIDI dialect) go to the core as USB MIDI does on the FM-1, at their sample; ROUT
 *     starts at SEL here (a DAW's channel 1 plays the selected track), a wildcard note-off or a choke is All Notes Off
 *     / All Sound Off; CLK stays INT and CLOCK OUT off (the DAW keeps time), and MIDI OUT sends only the notes; the
 *     device's MIDI setup (ROUT, DRUM's channel, NOTES OUT, TUNE) is kept in the DAW project beside the .tsp;
 *   - the host's transport drives the song: PLAY starts every track where it would be from the DAW's zero, the DAW's
 *     beat position drives Tessera's clock (CLK INT), a loop or a locate seeks, STOP stops; with no transport (the
 *     standalone app) it plays at once on its own clock;
 *   - a new instance starts from a new project, as an FM-1 with nothing saved does (the power-on sounds, every
 *     pattern empty, no generator, every slot empty): it plays nothing until it gets notes. The demos are in the DAW's
 *     preset browser and under OPEN; the standalone app starts empty too;
 *   - parameters (automatable): MASTER and PERF's MACRO 1..4 (ids 0..4, as since phase 2), then every project setting
 *     by its central ID (pid.h), each track's and the song's, with the FM-1's names and values; changed on the panel
 *     or by the core, they are sent back to the host;
 *   - the plugin's state is the project as a .tsp record, the same bytes SAVE > PROJECT writes on the FM-1; OPEN and
 *     SAVE under the keys open a .tsp or an FM-1 backup (its slots A..D and its music) and save a .tsp; MIDI
 *     writes the notes played since PLAY as a MIDI clip (midifile.h) to drag into the DAW;
 *   - the window (gui.h, Windows, Linux and macOS) shows the FM-1: its screen, buttons, keys and knobs. The audio thread owns
 *     the core: the window's input goes to it through a small queue, and it hands back a view ~30 times a second.
 * Several instances: each takes one of the plugin's private copies of the core (core_copies.h; TESS_PLUGIN_COPIES of
 * them, 8), so each Tessera is wholly its own; past that a new one is refused. A copy given back is used again by the
 * next instance, which starts from a new project unless the host loads its state. */
#include <clap/clap.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include <clap/ext/params.h>
#include <clap/ext/state.h>
#include <clap/ext/draft/undo.h>
#include <clap/ext/remote-controls.h>

#include "core_copies.h"
#include "gui.h"
#include "fm1save.h"
#include "midifile.h"
#include "listen.h"
#include "presets.h"
#include "projfile.h"
#include "pulse.h"
#include "quit_ext.h"
#include "resample.h"
#include "samples.h"

namespace
{
// the copies of the core: which an instance holds, and which have booted (their power-on done once)
std::mutex copies_lock;
bool copy_used[16], copy_booted[16];
uint8_t copy_setup[16][TESS_SETUP_MAX];   // each copy's MIDI setup at its power-on (tess_core_setup_save), for the next instance
uint32_t copy_setup_n[16];
constexpr uint32_t MIDI_BARS = 16;   // (MIDI while stopped: the bars rendered from the top)

// the parameters: MASTER (0..1023) and MACRO 1..4 (0..100) first, with the ids they had (0..4); then the core's by
// central ID: id PARAM_PID + slot * 0x1000 + pid, slot 0..3 tracks 1..4, 4 the song's, 5..8 tracks 5..8 (added with
// the 8 tracks: the song kept its slot). Ids only ever grow in that order, so a DAW's automation keeps its parameter
// while the list grows
enum { PARAM_MASTER, PARAM_MACRO1, PARAM_LEGACY = PARAM_MACRO1 + 4 };
constexpr clap_id PARAM_PID = 0x10000;
constexpr uint32_t PARAM_SONG = 4, PARAM_SCAN = 48;   // (the song's slot; values compared per block, round the list)
constexpr uint32_t NTRACKS = 8;   // (the core's tracks: core_defs.txt CORE_TRACKS, checked at p_init)
constexpr uint32_t PARAM_SLOTS = NTRACKS + 1;   // (the tracks' slots and the song's)
constexpr uint32_t slot_track(uint32_t slot) { return slot < PARAM_SONG ? slot : slot - 1u; }   // (a track's slot)
constexpr uint32_t PID_MOD_SLOT = 0x31;   // (MOD 1 SOURCE, core.h P_M1SRC: then DESTINATION, AMOUNT and MOD 2..4)
constexpr uint32_t PID_AR_STEP = 0x2D4;   // (ARP STEP, pid.h PID_TESS(TX_AR_STEP), params.c TXID_AR_STEP)
struct Param
{
    clap_id id;
    uint32_t pid, track;   // (the first five: no pid)
    int32_t min, max, def;
    char name[64], module[64];
};

constexpr uint32_t NSTEMS = NTRACKS;
constexpr uint32_t NCH = 2 + NSTEMS;   // main L, R, then tracks 1..8 (the core's stems)
constexpr clap_id SIDE_PORT_ID = 100;   // the input port's id: SIDECHAIN (its level: the MODS source SIDE)
constexpr uint32_t CLOCK_PORT = 1 + NSTEMS;   // the port after TRACK 8: CLOCK (L the clock, R the reset)
// CLOCK OUT (TESSERA's menu; setting "clock_out", the bits): MIDI clock in the standalone app, pulses on CLOCK
enum : int { CLOCK_MIDI = 1, CLOCK_PULSE = 2 };

static std::string upper(std::string s);   // (below: a name as the screen shows it)

struct Tessera : GuiLink
{
    clap_plugin_t plugin{};
    const clap_host_t *host = nullptr;
    const tess_core_vt *core = nullptr;   // this instance's copy of the core
    uint32_t copy = 0;
    std::mutex core_lock;                 // the copy is not thread-safe: audio, state and the params' flush take it
    std::vector<Param> params;            // in id order (p_init)
    std::unique_ptr<std::atomic<int32_t>[]> param_now;   // each as the core has it (the audio thread writes)
    uint32_t param_scan = PARAM_LEGACY;   // the next of the core's to compare (params_out)
    int32_t master = 700;   // MASTER as set (0..1023: the core keeps it squared, so it reads back a step off)
    void master_set(int32_t v) { master = v < 0 ? 0 : v > 1023 ? 1023 : v; core->master((uint32_t)master); }
    std::unique_ptr<uint32_t[]> param_look;   // how each reads (param_look_of): the engine, an FX type or the scale
                                          // changes it ("ENGINE 1" as CUTOFF, FX 1 RATE as TIME); the audio thread
    std::atomic<bool> text_stale{false};  // a look changed: the host rescans its texts (on its main thread)
    // the window <-> the audio thread
    std::mutex input_lock, view_lock;
    PanelInput pending;                   // input_lock: buttons, keys and MASTER as now, the detents summed
    tess_view_t shared_view{};            // view_lock: the latest view
    std::unique_ptr<tess_tracks_t> shared_tracks{new tess_tracks_t()};   // view_lock: TRACKS, drawn while EXPANDED
    std::atomic<bool> tracks_on{false};   // the window is EXPANDED: the audio thread draws TRACKS with the view
    double rate = 48000.0;
    Resampler<NCH> rs;                    // the core's 44.1 kHz to the host's rate (resample.h)
    float buf[NCH][64];
    uint32_t buf_n = 0, buf_i = 0;
    uint32_t cur_frame = 0;               // the newest core frame the resampler has (tess_core_frames' count)
    bool stems = false;                   // a track output is active: the core makes the stems
    bool transport_known = false, was_playing = false, free_started = false;
    std::atomic<bool> notes_due{false};   // stopped processing: the notes MIDI OUT left on go off in the next block
    uint32_t view_due = 0;               // host frames until the next view
    std::vector<std::pair<uint32_t, uint32_t>> midi_wait;   // MIDI OUT packets (packet, core frame) not yet due
    midifile::Recorder clip;              // core_lock: the notes MIDI OUT sent since PLAY (or a jump back), for MIDI
    bool clip_playing = false;
    double clip_beat = 0;                 // the song's position at the last block
    std::unique_ptr<Gui> gui;

    void next_core_frame(float *f)
    {
        if (buf_i >= buf_n)
        {
            float *st[NSTEMS];
            for (uint32_t k = 0; k < NSTEMS; k++) st[k] = buf[2 + k];
            core->render(buf[0], buf[1], stems ? st : nullptr, 64);
            if (!stems)
                for (uint32_t c = 2; c < NCH; c++) std::memset(buf[c], 0, sizeof buf[c]);
            buf_n = 64;
            buf_i = 0;
        }
        for (uint32_t c = 0; c < NCH; c++)
            f[c] = buf[c][buf_i];
        cur_frame = core->frames() - buf_n + buf_i;
        buf_i++;
    }

    // n host frames into out[c] + at (null: a channel nobody listens to)
    void render(float *const *out, uint32_t at, uint32_t n)
    {
        for (uint32_t k = at; k < at + n; k++)
            rs.frame(out, k, [this](float *f) { next_core_frame(f); });
    }

    // MIDI OUT for a block of n host frames that ended with cur_frame: each packet at the host frame its core frame plays
    void midi_out(const clap_output_events_t *out, uint32_t n)
    {
        uint32_t pkt, frame;
        while (core->midi_out(&pkt, &frame))
            midi_wait.emplace_back(pkt, frame);
        // the clip: begun again when PLAY starts or the song jumps back (a loop, a locate); each note at its beat
        bool playing = core->playing() != 0;
        double pos = core->position(), bpm = core->bpm(), now = core->frames(), crate = core->rate();
        if (playing && (!clip_playing || pos < clip_beat - 0.5))
            clip.clear();
        clip_playing = playing;
        clip_beat = pos;
        size_t keep = 0;
        for (auto &m : midi_wait)
        {
            // host frames after this block's last one that core frame m.second plays at (the resampler plays
            // delay_core frames behind cur_frame, the newest it has)
            double ahead = (double)(int32_t)(m.second - (cur_frame - rs.delay_core())) / rs.step();
            if (ahead > 0.5)
            {
                midi_wait[keep++] = m;   // (not yet: the next block)
                continue;
            }
            uint32_t st = m.first >> 8 & 0xFFu;
            bool clock = st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu;
            if ((st & 0xF0u) == 0xF0u && !(clock && (clock_bits.load() & CLOCK_MIDI) && standalone()))
                continue;   // (system messages: the DAW keeps time; only the tracks' notes go out, and in the
                            // standalone app the clock if CLOCK OUT MIDI)
            if (playing && !clock)
                clip.add(pos - (now - m.second) / crate * bpm / 60.0, (uint8_t)(m.first >> 8),
                         (uint8_t)(m.first >> 16 & 127), (uint8_t)(m.first >> 24 & 127));
            int64_t t = (int64_t)n - 1 + (int64_t)std::lround(ahead);
            if (t > (int64_t)n - 1) t = (int64_t)n - 1;
            if (out)
            {
                clap_event_midi_t e = {};
                e.header = {sizeof e, (uint32_t)(t < 0 ? 0 : t), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0};
                e.port_index = 0;
                e.data[0] = (uint8_t)(m.first >> 8);
                e.data[1] = clock ? 0 : (uint8_t)(m.first >> 16 & 127);
                e.data[2] = clock ? 0 : (uint8_t)(m.first >> 24 & 127);
                out->try_push(out, &e.header);
            }
        }
        midi_wait.resize(keep);
    }

    void midi_in(const clap_event_header_t *h);
    // LISTEN (listen.h): the MIDI channel whose notes set the key and GENERATE (0 off) and SPLIT (the first key
    // note), the window's to pick, saved in the DAW's state ("TLSN"); the audio thread's copy and what it held, and
    // a piece for the main thread (the seed, the style + 1 above it: 0 the strip's)
    std::atomic<int> listen_ch{0}, listen_split{Listen::SPLIT};
    // OUTPUTS (MENU): the eight track ports mono (one channel each: the track before its pan) or stereo pairs (the same,
    // twice); fixed while the instance lives, from the setting when it was made, or the host's pick (audio-ports-config)
    bool mono_outs = projfile::setting_get("outputs") == "mono";
    // SIDECHAIN: an audio input (not the main one) whose level the MODS source SIDE follows (tess_core_side). In a DAW's
    // CLAP or VST3 only: not in the standalone app (it would open an audio input, and feeds only a main one) or an AU
    bool side_in = true;
    // CLOCK OUT (MENU): CLOCK_MIDI | CLOCK_PULSE, this instance's (the setting: a new instance's)
    std::atomic<int> clock_bits{std::atoi(projfile::setting_get("clock_out").c_str()) & 3};
    int clock_out() override { return clock_bits.load(); }
    void clock_set(int bits) override
    {
        clock_bits = bits & 3;
        projfile::setting_put("clock_out", std::to_string(bits & 3));
    }
    PulseClock pulse;                     // the pulses on CLOCK (pulse.h)
    void pulses(float *l, float *r, uint32_t n, const clap_event_transport_t *tr);
    bool outs_mono() override { return projfile::setting_get("outputs") == "mono"; }
    bool outs_live_mono() override { return mono_outs; }
    void outs_set(bool mono) override { projfile::setting_put("outputs", mono ? "mono" : "stereo"); }
    Listen listen;
    bool listen_params = false;           // a key set: every parameter to the host in this block
    std::atomic<uint64_t> listen_gen{0};
    bool listen_note(uint32_t ch, int key, int vel);
    int listen_channel() override { return listen_ch.load(); }
    void listen_pick(int ch) override;
    int listen_split_note() override { return listen_split.load(); }
    void listen_split_pick(int note) override;
    void listen_generate(uint32_t seed);
    void params_make();
    int param_index(clap_id id) const;
    int32_t param_core(int i);
    void param_set(int i, int32_t v);
    void params_refresh();
    void param_in(const clap_event_param_value_t *e);
    void params_out(const clap_output_events_t *out, uint32_t at, bool all = false);
    // the host's undo (DAWs record a parameter's change as one undo step between a gesture's begin and end): a knob
    // turned in the window or on an FM-1 opens a gesture for each parameter it moves (param_event), ended once the
    // knobs have been still GESTURE_MS (the list compared round in ~20 blocks: the changes are all seen by then)
    static constexpr double GESTURE_MS = 500;
    uint32_t gesture_left = 0;           // host frames until the open gestures end (0: none open, none to open)
    std::vector<uint8_t> gesture_open;   // per parameter: a gesture open
    std::vector<int> gesture_list;       // the ones open, in order
    void gesture(const clap_output_events_t *out, uint32_t at, int i, bool begin);
    void gestures_tick(const clap_output_events_t *out, uint32_t n);
    // a whole project changed by the window (OPEN, GENERATE, a preset): the host's undo told, if it has the CLAP undo
    // extension (it then keeps the state from before as the step)
    void host_undo(const char *what);
    void param_event(const clap_output_events_t *out, uint32_t at, int i, int32_t v);
    uint32_t param_look_of(int i);
    // the host's controller knobs (CLAP remote controls, Cosmati audit G14): one page, the shown page's KNOB 1..4 then
    // its OCT- layer (tess_core_page_knobs), read again with each view; changed: the host told on its main thread
    std::mutex rc_lock;
    clap_remote_controls_page_t rc_page{};   // rc_lock
    std::atomic<bool> rc_changed{false};
    std::atomic<bool> setup_changed{false};   // MIDI LEARN's bindings changed: the host's song has too (p_on_main_thread)
    clap_id rc_id(uint32_t pid, uint32_t track);
    void rc_take();

    // gui.h: the window's side of the queue
    void view(tess_view_t &v) override
    {
        std::lock_guard<std::mutex> g(view_lock);
        v = shared_view;
    }
    void input(PanelInput &in) override
    {
        std::lock_guard<std::mutex> g(input_lock);
        pending.buttons = in.buttons;
        pending.keys = in.keys;
        pending.key_words = in.key_words;
        pending.sections = in.sections;
        pending.away = pending.away || in.away;
        in.away = false;
        if (in.hover_changed)
        {
            pending.hover = in.hover;
            pending.hover_changed = true;
            in.hover_changed = false;
        }
        if (in.master >= 0)
            pending.master = in.master;
        in.master = -1;
        if (in.track >= 0)
            pending.track = in.track;
        in.track = -1;
        if (in.pattern >= 0)
            pending.pattern = in.pattern;
        in.pattern = -1;
        for (int r = 0; r < TESS_NE; r++)
        {
            pending.enc[r] += in.enc[r];
            in.enc[r] = 0;
        }
        pending.zones.insert(pending.zones.end(), in.zones.begin(), in.zones.end());
        in.zones.clear();
        pending.tzones.insert(pending.tzones.end(), in.tzones.begin(), in.tzones.end());
        in.tzones.clear();
        pending.text.insert(pending.text.end(), in.text.begin(), in.text.end());
        in.text.clear();
        pending.typed.insert(pending.typed.end(), in.typed.begin(), in.typed.end());
        in.typed.clear();
        pending.changed = true;
        in.changed = false;
    }

    // gui.h: the project files (the host's main thread)
    bool standalone() override { return free_started && !transport_known; }
    std::string open_file(const std::string &path) override;
    std::string save_file(const std::string &path) override;
    std::string file_name() override;
    std::string save_for_fm1(const std::string &path_utf8, const int pick[4]) override;
    std::string file_name_fm1() override;
    std::string export_midi() override;
    std::string midi_drag_file(std::string &path) override;
    std::string midi_clip(std::vector<uint8_t> &f, std::string &file);
    void changed_by_file(const char *what = "OPEN PROJECT");   // (what: the host's undo step's name)
    // the standalone app's question on quitting (quit_ext): the project as it was last opened, saved, loaded or made
    // new (a .tsp record), and whether the music differs from it now; quit_ok once the user has answered
    std::vector<uint8_t> clean_rec;
    bool quit_ok = false;
    void mark_clean();
    bool unsaved();
    // the shell (gui.h): the last one picked in any window, from the plugin's settings
    int shell_i = 0;
    int shell() override { return shell_i; }
    void shell_picked(int i) override;
    // the inks (gui.h): MENU > COLOR's choices; the last one shown in any window, from the plugin's settings
    std::vector<Panel::Ink> inks() override;
    void ink_picked(int i) override;
    void ink_seen(int i) override;
    int tracks() override { return (int)core->tracks(); }
    // SIZE (gui.h): the one picked or dragged to in any window (the setting `size`, in %), else the host's scale (a
    // HiDPI screen: set_scale) no larger than the screen has room for (size_room), each held to the mode's range
    // (Panel::size_fit)
    int size_user = 0, size_host = 100;   // %; size_user 0: none picked
    int size_pct() override
    {
        int pct = size_user ? size_user : size_host;
        if (!size_user && size_room > 0 && pct > size_room * 100 / win_w()) pct = size_room * 100 / win_w();
        return Panel::size_fit(pct, win_expanded());
    }
    int size_room = 0;                  // the screen's width less EXPANDED_ROOM (Gui::screen_width; 0 unknown)
    void size_pick(int pct) override;
    bool size_set(int pct);             // the window at that size (the host's set_size, a pick)
    // MODE (gui.h): EXPANDED picked in any window, WIDE or TALL (the setting `mode`: fm1, expanded, tall); the window
    // is EXPANDED in TESSERA's shell
    std::atomic<bool> mode_expanded{false}, mode_tall{false};
    bool expanded() override { return mode_expanded.load(); }
    bool tall() override { return mode_tall.load(); }
    bool win_expanded() const { return mode_expanded.load() && Panel::shell_native(shell_i); }
    bool win_tall() const { return win_expanded() && mode_tall.load(); }
    int win_w() const { return Panel::width_of(win_expanded(), win_tall()); }
    int win_h() const { return Panel::height_of(win_expanded(), win_tall()); }
    void mode_pick(int mode) override;
    void mode_load(const std::string &m)   // (the setting: "expanded" WIDE, "tall" TALL, else FM-1)
    {
        mode_expanded.store(m == "expanded" || m == "tall");
        mode_tall.store(m == "tall");
    }
    // no MODE picked yet: EXPANDED if a screen of width w (Gui::screen_width; 0 unknown: FM-1) has room for its window
    // at the SIZE it would have, with EXPANDED_ROOM to spare for the DAW's frame: WIDE, else TALL (a squarer monitor,
    // Cosmati audit F6), else FM-1; not remembered (a pick is)
    static constexpr int EXPANDED_ROOM = 100;
    void mode_default(int w)
    {
        int pct = Panel::size_fit(size_user ? size_user : size_host, true);
        bool wide = w > 0 && w >= Panel::W_EXPANDED * pct / 100 + EXPANDED_ROOM;
        bool tall = !wide && w > 0 && w >= Panel::W_TALL * pct / 100 + EXPANDED_ROOM;
        mode_expanded.store(wide || tall);
        mode_tall.store(tall);
        tracks_on.store(win_expanded());
    }
    void resize_window();               // the window and the host to the mode's width at SIZE
    bool tracks_view(tess_tracks_t &t) override
    {
        std::lock_guard<std::mutex> g(view_lock);
        if (!shared_tracks->w) return false;
        t = *shared_tracks;
        return true;
    }
    std::atomic<uint32_t> midi_seen{0};   // MIDI in so far (the window's MIDI lamp)
    uint32_t midi_count() override { return midi_seen.load(std::memory_order_relaxed); }
    // an FM-1 on USB plays this Tessera (fm1_link.h): asked for from the first activate when the setting is on
    Fm1Link::State fm1_state() override { return Fm1Link::get().state(this); }
    void fm1_set(bool on) override;
    bool fm1_started = false;
    // the audio thread: held in the window and on the FM-1, apart (the core gets the two together)
    uint32_t win_buttons = 0, win_keys = 0, fm1_buttons = 0, fm1_keys = 0;
    // GENERATE (gui.h; the host's main thread): the style and VARIATION picked (the plugin's settings, for every
    // window), the pieces made (style, VARIATION, seed: each made again exactly), the one now, before / after
    struct Piece { int style, variation; uint32_t seed; };
    int gen_style = 0, gen_variation = 100;
    std::vector<Piece> gen_made;
    int gen_at = -1;
    bool gen_before = false;
    std::vector<std::string> gen_styles() override;
    std::string generate(int style, int variation) override;
    std::string gen_swap() override;
    std::string track_do(int what, int track) override;
    // a word value's list (Cosmati audit J11): its words, as the core shows them, under the core's lock
    bool word_list(const tess_zone_t &z, std::vector<std::string> &words, int &cur) override
    {
        std::lock_guard<std::mutex> g(core_lock);
        return core && Panel::drop_words(*core, z, words, cur);
    }
    // a track's properties card (Cosmati audit J12): its rows, or the changed ones set, under the core's lock
    bool track_props(int track, std::vector<Panel::PropRow> &rows, bool apply) override
    {
        std::lock_guard<std::mutex> g(core_lock);
        if (!core) return false;
        if (apply) return Panel::props_apply(*core, track, rows) > 0;
        Panel::props_read(*core, track, rows);
        return !rows.empty();
    }
    bool pad_props(int &track, int &pad, int sx, int sy, std::vector<Panel::PropRow> &rows, std::string &title,
                   bool apply) override
    {
        std::lock_guard<std::mutex> g(core_lock);
        if (!core) return false;
        if (apply)
        {
            title = "T" + std::to_string(track + 1) + " PAD";
            return Panel::pad_props_apply(*core, track, pad, rows) > 0;
        }
        if (!Panel::pad_props_read(*core, sx, sy, track, pad, rows, title)) return false;
        const std::string &n = track >= 0 && track < 8 ? pad_name[track][pad] : std::string();
        char ref[TESS_PAD_REF];
        if (pad_data[track][pad] && !n.empty())
            title += ": " + n;
        else if (core->pad_ref((uint32_t)track, (uint32_t)pad, ref, sizeof ref, nullptr, nullptr))   // (samples 2c)
            title += ": MISSING " + upper(samples::stem(ref)).substr(0, 15);
        else
            title += ": EMPTY";
        return true;
    }
    std::string gen_recall(int dir) override;
    void gen_pick(int style, int variation) override;
    Panel::GenState gen_state() override;
    std::string gen_make(const Piece &pc);
    // A / B (Cosmati audit G7): two whole projects, and each one's settings (every settable parameter, each track's) for
    // MORPH; the one shown (-1 none, or MORPH's blend), MORPH's place (-1 not used since). Saved in the DAW's state (TSNP)
    struct SnapPV { uint16_t pid; uint8_t trk; int16_t v; };
    struct Snap { std::vector<uint8_t> tsp; std::vector<SnapPV> pv; };
    Snap snaps[2];
    int snap_active = -1, snap_morph = -1;
    std::mutex snap_lock;
    Panel::SnapState snap_state() override;
    std::string snap_do(int what, int slot, int value) override;
    void snap_take(Snap &s);   // (core_lock held)
    std::vector<uint8_t> snaps_state();
    bool snaps_load(const uint8_t *b, uint32_t len);
    std::string gen_seed(uint32_t seed, int style = -1);
    /* toasts (Cosmati audit G9): what happened out of the window's view (a preset the DAW loaded, the DAW's state put
     * back, LISTEN's GENERATE), for the window's next tick; one not taken in 2 s is dropped (no window open) */
    std::mutex toast_lock;
    std::string toast_text;
    std::chrono::steady_clock::time_point toast_at;
    void toast(const std::string &text);
    std::string take_toast() override;
    /* user samples (step 1b): the pads' data this instance's core plays (core_lock: set with tess_core_pad, let go
     * after it), loaded by a thread of their own, one drop at a time */
    samples::Data pad_data[8][samples::LANES];
    /* samples 6: each pad's layers 2..4 (tess_core_pad_layer 1..3), as pad_data is the first's. held: a layer's data
     * (0 pad_data's); pad_put: a layer given to the core (0: tess_core_pad with the name; none: EMPTY, the first's) and
     * kept in held's place. Both under core_lock */
    samples::Data pad_lay[8][samples::LANES][TESS_PAD_LAYERS - 1];
    samples::Data &held(int t, int l, int ly) { return ly ? pad_lay[t][l][ly - 1] : pad_data[t][l]; }
    void pad_put(int t, int l, int ly, const samples::Data &d, const std::string &name)
    {
        const int16_t *p = d ? d->data() : nullptr;
        const uint32_t n = d ? (uint32_t)d->size() : 0u;
        if (ly) core->pad_layer((uint32_t)t, (uint32_t)l, (uint32_t)ly, p, n);
        else core->pad((uint32_t)t, (uint32_t)l, p, n, name.c_str());
        held(t, l, ly) = d;
    }
    struct PadsUndo   // (UNDO SAMPLES, core_lock: the last drop's track as it was: its sound, its pads and their layers)
    {
        int track = -1;
        std::vector<uint8_t> sound;
        samples::Data data[samples::LANES][TESS_PAD_LAYERS];
        std::string name[samples::LANES], ref[samples::LANES][TESS_PAD_LAYERS];
        uint32_t size[samples::LANES][TESS_PAD_LAYERS] = {}, hash[samples::LANES][TESS_PAD_LAYERS] = {};
        int32_t set[samples::LANES][TESS_PAD_LEN];
    } pads_undo;
    int samples_undo() override
    {
        std::lock_guard<std::mutex> g(core_lock);
        return pads_undo.track;
    }
    std::string pad_name[8][samples::LANES];   // (core_lock: each pad's file's name, upper case, as on the card)
    std::thread loader;
    std::atomic<bool> loading{false};
    std::string drop_samples(int track, int sx, int sy, const std::vector<std::string> &paths) override;
    void load_pads(int track, int lane, const std::vector<std::string> &files, uint32_t rate);
    void pads_clear();   // (the copy's next user must not play this one's data: before delete)
    /* samples 2a: a project's load set the pads (their paths, no sample held: tess_core_pads_loaded steps, seen in
     * process): on the main thread their files are found again (samples::find, the sample folder) and loaded */
    uint32_t pads_seen = 0;   // (core_lock: the core's pads_loaded as last seen)
    uint32_t pads_done = ~0u;   // (core_lock: the pads_loaded relink_pads last answered)
    samples::Data embedded[8][samples::LANES][TESS_PAD_LAYERS];   // (core_lock: samples 2b, the DAW state's audio, till relink_pads)
    std::atomic<bool> pads_relink{false};
    void relink_pads();
    /* G15 (Cosmati audit): the track outputs named for what each plays ("T1 PAD", "T4 DRUM", a track's own name), as
     * tess_core_track_label has them: looked at once a second with the view (the audio thread: label_seen), handed to
     * the host's thread under label_lock (port_label, read by ap_get) and the host asked to read the names again */
    char label_seen[8][CLAP_NAME_SIZE] = {};
    char port_label[8][CLAP_NAME_SIZE] = {};
    std::mutex label_lock;
    std::atomic<bool> labels_renamed{false};
    uint32_t label_views = 0;
    void labels_check();
    static std::string sample_folder();   // (SETTINGS' sample folder: the setting, else Documents/Cosmati/Samples)
    std::string kit_from;   // (core_lock; samples 2d: the opened .tsp's kit folder, looked in after the sample folder)
    /* samples 2c: a pad is missing when the project names its file (tess_core_pad_ref) but no sample was found for it;
     * FIND MISSING... (or a new sample folder) looks for them in a folder, their paths then where they were found */
    uint32_t samples_missing() override;
    std::string find_missing(const std::string &folder);
    std::string folder_picked(int req, const std::string &path) override;
    std::string sample_folder_now() override { return sample_folder(); }
    bool embed_on() override;
    void embed_set(bool on) override;
    /* samples 5, the SAMPLES browser: its rows (samples::library, kit_files, find_files), and a file heard: decoded on
     * hear_loader (the shared cache), then played once on the main output at -6 dB, over the music (hear_mix, on the
     * audio thread, which only try_locks hear_lock: a block passed over while a new one is set). hear_hold keeps the
     * data alive; hear_gen drops a decode overtaken by the next ask */
    std::vector<Panel::SmpItem> samples_list(const std::string &dir, const std::string &find, std::string &folder) override;
    std::string audition(const std::string &path) override;
    void hear_mix(float *l, float *r, uint32_t n);
    void hear_set(samples::Data d);
    std::mutex hear_lock;
    samples::Data hear_hold;
    const int16_t *hear_data = nullptr;
    uint32_t hear_len = 0, hear_pos = 0;
    std::thread hear_loader;
    std::atomic<uint32_t> hear_gen{0};
};

Tessera *self(const clap_plugin_t *p) { return static_cast<Tessera *>(p->plugin_data); }

int strcasecmp_ascii(const char *a, const char *b)
{
    for (;; a++, b++)
    {
        int x = *a >= 'a' && *a <= 'z' ? *a - 32 : *a, y = *b >= 'a' && *b <= 'z' ? *b - 32 : *b;
        if (x != y || !x) return x - y;
    }
}

// ---- the project files (OPEN / SAVE under the keys)

// the music as it is now, as a .tsp record
static std::vector<uint8_t> record_of(Tessera *t)
{
    std::vector<uint8_t> b(t->core->tsp_max());
    std::lock_guard<std::mutex> g(t->core_lock);
    b.resize(t->core->save(b.data(), (uint32_t)b.size()));
    return b;
}

std::string Tessera::open_file(const std::string &path)
{
    std::vector<uint8_t> bytes;
    if (!projfile::read_file(path, bytes, 4u << 20))
        return "CANNOT READ THAT FILE";
    std::string name, err;
    if (bytes.size() >= 4 && !std::memcmp(bytes.data(), "TSP1", 4))   // a project
    {
        if (!projfile::tsp_name(bytes, name))
            return "A DAMAGED PROJECT FILE";
        uint32_t r;
        {
            std::lock_guard<std::mutex> g(core_lock);
            kit_from = samples::kit_dir(path);   // (samples 2d: its pads' files may be in MYSONG.samples)
            r = core->load(bytes.data(), (uint32_t)bytes.size());
        }
        if (r)
            return "A PROJECT THIS VERSION CANNOT READ";
        gen_before = false;
        changed_by_file();
        mark_clean();
        return "OPENED " + (name.empty() ? std::string("THE PROJECT") : name);
    }
    projfile::Backup bk;   // an FM-1 backup: its slots A..D, then the music it was playing
    if (!projfile::backup_read(std::string(bytes.begin(), bytes.end()), bk, err))
        return "NOT A PROJECT: " + err;
    uint32_t slots = 0, r;
    {
        std::lock_guard<std::mutex> g(core_lock);
        for (uint32_t k = 0; k < 4; k++)
            if (!bk.slot[k].empty() && core->slot_put(k, bk.slot[k].data(), (uint32_t)bk.slot[k].size()) == 0)
                slots++;
        r = core->load(bk.music.data(), (uint32_t)bk.music.size());
    }
    projfile::tsp_name(bk.music, name);
    changed_by_file();
    mark_clean();
    if (r)
        return "BACKUP: " + std::to_string(slots) + " SLOTS; ITS MUSIC THIS VERSION CANNOT READ";
    return "BACKUP: " + (name.empty() ? std::string("ITS MUSIC") : name) + ", " + std::to_string(slots) + " SLOTS";
}

std::string Tessera::save_file(const std::string &path)
{
    std::vector<uint8_t> b = record_of(this);
    std::string name;
    if (b.empty() || !projfile::tsp_name(b, name))
        return "COULD NOT SAVE THE PROJECT";
    if (!projfile::write_file(path, b))
        return "CANNOT WRITE THAT FILE";
    clean_rec = b;
    std::string said = "SAVED " + (name.empty() ? std::string("THE PROJECT") : name);
    std::vector<samples::KitFile> kit;   // (samples 2d: the pads' files in a folder next to it, MYSONG.samples)
    {
        std::lock_guard<std::mutex> g(core_lock);
        const int tracks = (int)core->tracks() < 8 ? (int)core->tracks() : 8;
        char ref[TESS_PAD_REF];
        for (int t = 0; t < tracks; t++)
            for (int l = 0; l < samples::LANES; l++)
                for (int ly = 0; ly < TESS_PAD_LAYERS; ly++)   // (samples 6: every layer's file)
                {
                    uint32_t size = 0;
                    if (held(t, l, ly) && core->pad_layer_ref((uint32_t)t, (uint32_t)l, (uint32_t)ly, ref, sizeof ref, &size, nullptr))
                        kit.push_back({ref, size, held(t, l, ly), core->rate()});
                }
        kit_from = samples::kit_dir(path);
    }
    if (kit.empty()) return said;
    std::string err;
    const std::string dir = samples::kit_dir(path);
    int n = samples::save_kit(kit, dir, sample_folder(), err);
    if (n < 0) return said + ", " + err;
    return said + " + " + std::to_string(n) + (n == 1 ? " SAMPLE IN " : " SAMPLES IN ") +
           upper(std::filesystem::u8path(dir).filename().u8string());
}

// SAVE FOR FM-1 (Cosmati audit F5): the project with the four tracks picked as 1..4, in the order picked, written as a
// .tsp the FM-1 opens (it reads tracks 1..4; the rest stay in the record and it skips them). Done on a spare copy of the
// core (tess_core_track_swap: every reference renumbered, as a move); the instance's own project is untouched. What to
// show under the keys
std::string Tessera::save_for_fm1(const std::string &path, const int pick[4])
{
    std::vector<uint8_t> rec = record_of(this), out;
    uint32_t copy = 0;
    bool again;
    {
        std::lock_guard<std::mutex> c(copies_lock);   // (a spare copy, as render_bars)
        while (copy < tess_copy_count() && copy_used[copy])
            copy++;
        if (copy >= tess_copy_count())
            return "NO SPARE CORE: CLOSE AN INSTANCE";
        copy_used[copy] = true;
        again = copy_booted[copy];
        copy_booted[copy] = true;
    }
    const tess_core_vt *c = tess_copy(copy);
    c->boot();
    if (again)
        c->project_new();
    else
        copy_setup_n[copy] = c->setup_save(copy_setup[copy], sizeof copy_setup[0]);
    std::string err = fm1_record(c, rec, pick, out);
    {
        std::lock_guard<std::mutex> g(copies_lock);
        copy_used[copy] = false;
    }
    if (!err.empty()) return err;
    if (!projfile::write_file(path, out)) return "CANNOT WRITE THAT FILE";
    char said[48];
    std::snprintf(said, sizeof said, "SAVED FOR FM-1: T%d T%d T%d T%d AS 1-4", pick[0] + 1, pick[1] + 1, pick[2] + 1,
                  pick[3] + 1);
    return said;
}

std::string Tessera::file_name_fm1()
{
    std::string name;
    projfile::tsp_name(record_of(this), name);
    std::string f = projfile::tsp_file_name(name);
    return f.substr(0, f.size() - 4) + " FM-1.tsp";
}

// the project (a .tsp record) played from the top for bars bars on a spare copy of the core (midifile::render), as
// fast as it renders. The instance's own copy plays on untouched. "" done, else why not
std::string render_bars(const std::vector<uint8_t> &tsp, uint32_t bars, std::vector<midifile::Ev> &ev, double &bpm)
{
    uint32_t copy = 0;
    bool again;
    {
        std::lock_guard<std::mutex> c(copies_lock);   // a copy no instance holds, held while it plays
        while (copy < tess_copy_count() && copy_used[copy])
            copy++;
        if (copy >= tess_copy_count())
            return "NO SPARE CORE: CLOSE AN INSTANCE";
        copy_used[copy] = true;
        again = copy_booted[copy];
        copy_booted[copy] = true;
    }
    const tess_core_vt *c = tess_copy(copy);
    c->boot();
    if (again)   // (as p_init: a new project and the power-on MIDI setup, NOTES OUT ALL)
    {
        c->project_new();
        c->setup_load(copy_setup[copy], copy_setup_n[copy]);
    }
    else
        copy_setup_n[copy] = c->setup_save(copy_setup[copy], sizeof copy_setup[0]);
    std::string err = midifile::render(c, tsp, bars, ev, bpm);
    std::lock_guard<std::mutex> g(copies_lock);
    copy_used[copy] = false;
    return err;
}

// MIDI under the keys: a clip as a .mid, named after the project and the time. Playing: the notes played since PLAY;
// stopped: the project rendered from the top for MIDI_BARS bars (render_bars). The clip's bytes and file name, or what
// to show instead
std::string Tessera::midi_clip(std::vector<uint8_t> &f, std::string &file)
{
    std::string name;
    std::vector<uint8_t> tsp = record_of(this);
    projfile::tsp_name(tsp, name);
    std::vector<midifile::Ev> ev;
    double bpm;
    bool playing;
    {
        std::lock_guard<std::mutex> g(core_lock);
        playing = core->playing() != 0;
        if (playing)
            ev = clip.take();
        bpm = core->bpm();
    }
    uint32_t bars = 0;
    if (!playing)
    {
        bars = MIDI_BARS;
        std::string err = render_bars(tsp, bars, ev, bpm);
        if (!err.empty())
            return err;
    }
    f = midifile::smf(ev, bpm, name, bars);
    if (f.empty())
        return playing ? "NO NOTES YET: PLAY, THEN MIDI" : "NO NOTES IN THE FIRST BARS";
    char stamp[32];
    std::time_t tt = std::time(nullptr);
    std::strftime(stamp, sizeof stamp, "%Y-%m-%d %H%M%S", std::localtime(&tt));
    file = midifile::file_name(name, stamp);
    return "";
}

// MIDI clicked: the clip in Documents/Tessera/MIDI
std::string Tessera::export_midi()
{
    std::vector<uint8_t> f;
    std::string file, err = midi_clip(f, file);
    if (!err.empty())
        return err;
    std::string dir = midifile::folder();
    if (dir.empty())
        return "NO DOCUMENTS FOLDER FOR THE CLIP";
    if (!projfile::write_file((std::filesystem::u8path(dir) / std::filesystem::u8path(file)).u8string(), f))
        return "CANNOT WRITE THE CLIP";
    return "CLIP SAVED: " + file;   // (in Documents/Tessera/MIDI)
}

// MIDI dragged off: the clip in the system's temporary folder (Tessera/), for the window's drag into a DAW (which
// copies it); its path, or what to show instead
std::string Tessera::midi_drag_file(std::string &path)
{
    path.clear();
    std::vector<uint8_t> f;
    std::string file, err = midi_clip(f, file);
    if (!err.empty())
        return err;
    std::error_code ec;
    std::filesystem::path dir = std::filesystem::temp_directory_path(ec) / "Tessera";
    if (ec || (std::filesystem::create_directories(dir, ec), ec))
        return "NO TEMPORARY FOLDER FOR THE CLIP";
    std::string p = (dir / std::filesystem::u8path(file)).u8string();
    if (!projfile::write_file(p, f))
        return "CANNOT WRITE THE CLIP";
    path = p;
    return "";
}

void Tessera::mark_clean() { clean_rec = record_of(this); }

// the music differs from the project last opened, saved or loaded (EVOLVE and the like change it as it plays, as
// they would before a SAVE on the FM-1)
bool Tessera::unsaved() { return record_of(this) != clean_rec; }

std::string Tessera::file_name()
{
    std::string name;
    projfile::tsp_name(record_of(this), name);
    return projfile::tsp_file_name(name);
}

// ---- GENERATE (TESSERA's strip): a whole piece from a style and a seed (firmware/src/generate.c)

static const size_t GEN_KEEP = 16;   // the pieces the seed's wheel goes back through

std::vector<std::string> Tessera::gen_styles()
{
    std::vector<std::string> names;
    for (uint32_t i = 0, n = core->gen_styles(); i < n; i++)
        names.emplace_back(core->gen_style(i));
    return names;
}

void Tessera::gen_pick(int style, int variation)
{
    int n = (int)core->gen_styles();
    if (style < 0 || style >= n) style = 0;
    variation = variation < 0 ? 0 : variation > 100 ? 100 : variation;
    if (style == gen_style && variation == gen_variation)
        return;
    gen_style = style;
    gen_variation = variation;
    projfile::setting_put("gen_style", core->gen_style((uint32_t)style));
    projfile::setting_put("gen_variation", std::to_string(variation));
}

// a piece made (a new one or one made before): the tempo the DAW's while a DAW drives (its transport), the style's in
// the standalone app; the DAW's state and parameters are out of date after
std::string Tessera::gen_make(const Piece &pc)
{
    uint32_t r;
    {
        std::lock_guard<std::mutex> g(core_lock);
        r = core->generate((uint32_t)pc.style, pc.seed, (uint32_t)pc.variation, transport_known ? TESS_GEN_KEEP_TEMPO : 0u);
    }
    if (r)
        return "COULD NOT GENERATE";
    gen_before = false;
    changed_by_file("GENERATE");
    return "";
}

std::string Tessera::generate(int style, int variation)
{
    gen_pick(style, variation);
    static std::mt19937 rng{std::random_device{}() ^ (uint32_t)std::chrono::steady_clock::now().time_since_epoch().count()};
    uint32_t seed = 0;
    while (!seed) seed = rng();
    return gen_seed(seed);
}

// a piece of the style (-1, or one past the last: the strip's) and the strip's VARIATION from seed, kept in the
// seed's wheel (GENERATE, LISTEN); the strip shows its style after (not kept as the window's setting, as the wheel)
std::string Tessera::gen_seed(uint32_t seed, int style)
{
    if (style < 0 || style >= (int)core->gen_styles())
        style = gen_style;
    Piece pc{style, gen_variation, seed};
    std::string said = gen_make(pc);
    if (!said.empty())
        return said;
    gen_style = style;
    gen_made.push_back(pc);   // (made after going back: the newer ones stay, this one after them)
    if (gen_made.size() > GEN_KEEP) gen_made.erase(gen_made.begin());
    gen_at = (int)gen_made.size() - 1;
    return gen_made.size() == 1 ? "HOLD GENERATE FOR BEFORE" : "";   // (the strip shows the style and the seed)
}

void Tessera::toast(const std::string &text)
{
    std::lock_guard<std::mutex> g(toast_lock);
    toast_text = text, toast_at = std::chrono::steady_clock::now();
}

std::string Tessera::take_toast()
{
    std::lock_guard<std::mutex> g(toast_lock);
    std::string r;
    if (!toast_text.empty() && std::chrono::steady_clock::now() - toast_at < std::chrono::seconds(2))
        r = toast_text;
    toast_text.clear();
    return r;
}

// ---- user samples (step 1b): a drop's files decoded on the loader thread (samples.h: the shared cache), then handed
// to the core under core_lock (a pad's old data let go only after); the result as a toast
static std::string upper(std::string s)
{
    for (char &c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}

std::string Tessera::drop_samples(int track, int sx, int sy, const std::vector<std::string> &paths)
{
    if (loading.load())
        return "STILL LOADING SAMPLES";
    if (loader.joinable())
        loader.join();
    std::vector<std::string> files = samples::expand(paths);
    if (files.empty())
        return "NO WAV OR AIFF THERE";
    int lane = -1;
    uint32_t rate, tracks;
    {
        std::lock_guard<std::mutex> g(core_lock);
        tracks = core->tracks(), rate = core->rate();
        if (track < 0) track = (int)core->track();
        if (sx >= 0 && sy >= 0 && (uint32_t)track == core->track()) lane = core->lane_at(sx, sy);
    }
    if (track < 0 || (uint32_t)track >= tracks || track >= 8)
        return "NO SUCH TRACK";
    loading = true;
    loader = std::thread([this, track, lane, files, rate] {
        load_pads(track, lane, files, rate);
        loading = false;
    });
    return files.size() == 1 ? "LOADING " + upper(samples::stem(files[0])) : "LOADING " + std::to_string(files.size()) + " SAMPLES";
}

void Tessera::load_pads(int track, int lane, const std::vector<std::string> &files, uint32_t rate)
{
    std::array<std::vector<int>, samples::LANES> to;   // (each lane's files: its layers, in order)
    if (files.size() == 1)   // one file: the lane it was dropped on, else the one its name says, else KICK
    {
        int l = lane >= 0 ? lane : samples::lane_of(files[0]);
        to[(size_t)(l < 0 ? 0 : l)] = {0};
    }
    else   // a kit: by name, a lane's files its layers (samples.h assign_layers)
        to = samples::assign_layers(files);
    struct Got { samples::Data d; uint32_t size = 0, hash = 0; int file = -1; };
    std::vector<Got> got[samples::LANES];   // (the layers read, in order; one that could not be read left out)
    const std::string folder = sample_folder();
    std::string err;
    int n = 0, failed = 0;
    for (int l = 0; l < samples::LANES; l++)
    {
        for (int f : to[(size_t)l])
        {
            Got g;
            std::string e;
            g.d = samples::load(files[(size_t)f], rate, e, &g.size, &g.hash), g.file = f;
            if (g.d) got[l].push_back(g);
            else failed++, err = e;
        }
        n += !got[l].empty();
    }
    if (!n)
    {
        toast(err.empty() ? "NO SAMPLE LOADED" : err);
        return;
    }
    samples::Data old[samples::LANES][TESS_PAD_LAYERS];
    {
        std::lock_guard<std::mutex> g(core_lock);
        {   // (UNDO SAMPLES: the track's sound and pads as they are now, every layer)
            PadsUndo &u = pads_undo;
            u.sound.resize(core->tsp_max());
            uint32_t len = core->track_copy((uint32_t)track, u.sound.data(), (uint32_t)u.sound.size());
            u.sound.resize(len);
            u.track = len ? track : -1;
            for (int l = 0; l < samples::LANES; l++)
            {
                u.name[l] = pad_name[track][l];
                for (int ly = 0; ly < TESS_PAD_LAYERS; ly++)
                {
                    char ref[TESS_PAD_REF];
                    u.data[l][ly] = held(track, l, ly);
                    u.ref[l][ly] = core->pad_layer_ref((uint32_t)track, (uint32_t)l, (uint32_t)ly, ref, sizeof ref,
                                                       &u.size[l][ly], &u.hash[l][ly]) ? ref : "";
                }
                for (int w = 0; w < TESS_PAD_LEN; w++) u.set[l][w] = core->pad_get((uint32_t)track, (uint32_t)l, (uint32_t)w);
            }
        }
        core->kit_user((uint32_t)track);   // (a DRUM track playing KIT USER: made one when it is not)
        for (int l = 0; l < samples::LANES; l++)
            if (!got[l].empty())
            {
                const std::string name = upper(samples::stem(files[(size_t)got[l][0].file])).substr(0, 15);
                pad_name[track][l] = name;
                for (int ly = 0; ly < TESS_PAD_LAYERS; ly++)   // (the layers read; the rest none: a drop replaces them)
                {
                    const Got *e = ly < (int)got[l].size() ? &got[l][(size_t)ly] : nullptr;
                    old[l][ly] = std::move(held(track, l, ly));
                    pad_put(track, l, ly, e ? e->d : nullptr, name);
                    if (e)   // (saved with the project: TSP_SMPL, layers 2..4 TSP_SLAYR)
                        core->pad_layer_ref_set((uint32_t)track, (uint32_t)l, (uint32_t)ly,
                                                samples::ref_of(files[(size_t)e->file], folder, TESS_PAD_REF).c_str(),
                                                e->size, e->hash);
                }
            }
    }   // (old: let go here, the core no longer reads it)
    auto layers = [&](int l) { return got[l].size() > 1 ? " x" + std::to_string(got[l].size()) : std::string(); };
    std::string msg;
    if (n == 1)
        for (int l = 0; l < samples::LANES; l++)
            if (!got[l].empty())
                msg = std::string(samples::lane_name(l)) + ": " + upper(samples::stem(files[(size_t)got[l][0].file])) + layers(l);
    if (n > 1)
    {
        msg = std::to_string(n) + " PADS:";
        for (int l = 0; l < samples::LANES; l++)
            if (!got[l].empty()) msg += std::string(" ") + samples::lane_name(l) + layers(l);
    }
    if (failed) msg += " (" + std::to_string(failed) + " NOT READ: " + err + ")";
    toast("T" + std::to_string(track + 1) + " " + msg + " (UNDO: ITS MENU)");
}

std::vector<Panel::SmpItem> Tessera::samples_list(const std::string &dir, const std::string &find, std::string &folder)
{
    folder = sample_folder();
    std::vector<Panel::SmpItem> out;
    auto lane = [](const std::string &f) {   // (where a file alone goes, as load_pads: its name's lane, else KICK)
        int l = samples::lane_of(f);
        return std::string("TO ") + samples::lane_name(l < 0 ? 0 : l);
    };
    if (!find.empty())
        for (const samples::Entry &e : samples::find_files(folder, find))
        {
            const std::string k = samples::kit_of(e.path, folder);
            out.push_back({e.path, e.name, k.empty() ? lane(e.path) : k, false});
        }
    else if (!dir.empty())
        for (const samples::Entry &e : samples::kit_files(dir))
            out.push_back({e.path, e.name, lane(e.path), false});
    else
        for (const samples::Entry &e : samples::library(folder))
            out.push_back({e.path, e.name, e.kit ? std::to_string(e.files) + (e.files == 1 ? " FILE" : " FILES") : lane(e.path), e.kit});
    return out;
}

void Tessera::hear_set(samples::Data d)
{
    samples::Data old;
    {
        std::lock_guard<std::mutex> g(hear_lock);
        old = std::move(hear_hold);
        hear_hold = std::move(d);
        hear_data = hear_hold ? hear_hold->data() : nullptr;
        hear_len = hear_hold ? (uint32_t)hear_hold->size() : 0;
        hear_pos = 0;
    }   // (old let go here: the audio thread no longer reads it)
}

std::string Tessera::audition(const std::string &path)
{
    const uint32_t gen = ++hear_gen;
    if (hear_loader.joinable())
        hear_loader.join();
    if (path.empty())
    {
        hear_set(nullptr);
        return "";
    }
    uint32_t rate;
    {
        std::lock_guard<std::mutex> g(core_lock);
        rate = core->rate();
    }
    hear_loader = std::thread([this, path, rate, gen] {
        std::string err;
        samples::Data d = samples::load(path, rate, err);
        if (hear_gen.load() != gen) return;   // (overtaken: the next one asked is heard)
        if (!d) toast(err.empty() ? "NOT READ" : err);
        hear_set(d);
    });
    return "";
}

// on the audio thread: the file heard added to the main output, once, at -6 dB; its end a 5 ms fade
void Tessera::hear_mix(float *l, float *r, uint32_t n)
{
    std::unique_lock<std::mutex> g(hear_lock, std::try_to_lock);
    if (!g.owns_lock() || !hear_data || !l || hear_pos >= hear_len)
        return;
    const uint32_t fade = (uint32_t)(rate * 0.005) + 1u;
    for (uint32_t i = 0; i < n && hear_pos < hear_len; i++, hear_pos++)
    {
        const uint32_t left = hear_len - hear_pos;
        float v = hear_data[hear_pos] * (0.5f / 32768.0f);
        if (left < fade) v *= (float)left / (float)fade;
        l[i] += v;
        if (r) r[i] += v;
    }
}

std::string Tessera::sample_folder()
{
    std::string f = projfile::setting_get("sample_folder");
    if (!f.empty()) return f;
    std::string pr = projfile::presets_dir();   // (Documents/Tessera/Presets: its Documents)
    if (pr.empty()) return "";
    return (std::filesystem::u8path(pr).parent_path().parent_path() / "Cosmati" / "Samples").u8string();
}

uint32_t Tessera::samples_missing()
{
    std::lock_guard<std::mutex> g(core_lock);
    if (!core) return 0;
    uint32_t m = 0;
    const int tracks = (int)core->tracks() < 8 ? (int)core->tracks() : 8;
    char ref[TESS_PAD_REF];
    for (int t = 0; t < tracks; t++)
        for (int l = 0; l < samples::LANES; l++)
            for (int ly = 0; ly < TESS_PAD_LAYERS; ly++)
                if (!held(t, l, ly) && core->pad_layer_ref((uint32_t)t, (uint32_t)l, (uint32_t)ly, ref, sizeof ref, nullptr, nullptr))
                    m |= 1u << t;
    return m;
}

std::string Tessera::find_missing(const std::string &folder)
{
    struct Want { int t, l, ly; std::string ref; uint32_t size; };
    std::vector<Want> want;
    uint32_t gen, rate;
    {
        std::lock_guard<std::mutex> g(core_lock);
        gen = core->pads_loaded(), rate = core->rate();
        const int tracks = (int)core->tracks() < 8 ? (int)core->tracks() : 8;
        char ref[TESS_PAD_REF];
        for (int t = 0; t < tracks; t++)
            for (int l = 0; l < samples::LANES; l++)
                for (int ly = 0; ly < TESS_PAD_LAYERS; ly++)
                {
                    uint32_t size = 0;
                    if (!held(t, l, ly) && core->pad_layer_ref((uint32_t)t, (uint32_t)l, (uint32_t)ly, ref, sizeof ref, &size, nullptr))
                        want.push_back({t, l, ly, ref, size});
                }
    }
    if (want.empty()) return "NO PADS MISSING";
    const std::string home = sample_folder();   // (the paths kept: relative to the sample folder when in it)
    int found = 0;
    for (const Want &w : want)
    {
        std::string path = samples::find(w.ref, w.size, folder), err;
        uint32_t size = 0, hash = 0;
        samples::Data d = path.empty() ? nullptr : samples::load(path, rate, err, &size, &hash);
        if (!d) continue;
        std::lock_guard<std::mutex> g(core_lock);
        if (core->pads_loaded() != gen) return "";   // (another project since: its own relink follows)
        const std::string name = upper(samples::stem(path)).substr(0, 15);
        pad_put(w.t, w.l, w.ly, d, name);
        core->pad_layer_ref_set((uint32_t)w.t, (uint32_t)w.l, (uint32_t)w.ly, samples::ref_of(path, home, TESS_PAD_REF).c_str(),
                                size, hash);
        if (!w.ly) pad_name[w.t][w.l] = name;
        found++;
    }
    const int lost = (int)want.size() - found;
    std::string said = found ? std::to_string(found) + (found == 1 ? " PAD FOUND" : " PADS FOUND") : "NONE FOUND THERE";
    if (found && lost) said += ", " + std::to_string(lost) + " STILL MISSING";
    return said;
}

std::string Tessera::folder_picked(int req, const std::string &path)
{
    if (path.empty()) return "";
    if (req == Panel::FILE_FOLDER)
    {
        projfile::setting_put("sample_folder", path);
        std::string name = upper(std::filesystem::u8path(path).filename().u8string());
        if (samples_missing())   // (pads missing: looked for in the new folder at once)
            return "SAMPLE FOLDER " + name + ": " + find_missing(path);
        return "SAMPLE FOLDER: " + name;
    }
    if (req == Panel::FILE_RELINK) return find_missing(path);
    return "";
}

static std::atomic<int> embed_cache{-1};   // (EMBED IN DAW PROJECT, every instance's: the setting as last read or set)
bool Tessera::embed_on()
{
    int e = embed_cache.load();
    if (e < 0) embed_cache = e = projfile::setting_get("embed_samples") != "0";
    return e == 1;
}
void Tessera::embed_set(bool on)
{
    embed_cache = on ? 1 : 0;
    projfile::setting_put("embed_samples", on ? "1" : "0");
}

void Tessera::relink_pads()
{
    struct Want { int t, l, ly; std::string ref; uint32_t size; };
    std::vector<Want> want;
    std::string kit;   // (samples 2d: the opened .tsp's kit folder)
    samples::Data emb[8][samples::LANES][TESS_PAD_LAYERS];   // (the DAW state's audio: it wins over the files)
    samples::Data let_go[8][samples::LANES][TESS_PAD_LAYERS];
    uint32_t gen, rate;
    {
        std::lock_guard<std::mutex> g(core_lock);
        gen = core->pads_loaded(), rate = core->rate();
        if (gen == pads_done) return;   // (answered already: the DAW's state load and process both ask)
        kit = kit_from;
        pads_done = gen;
        for (int t = 0; t < 8; t++)
            for (int l = 0; l < samples::LANES; l++)
                for (int ly = 0; ly < TESS_PAD_LAYERS; ly++) emb[t][l][ly] = std::move(embedded[t][l][ly]);
        const int tracks = (int)core->tracks() < 8 ? (int)core->tracks() : 8;
        for (int t = 0; t < 8; t++)
            for (int l = 0; l < samples::LANES; l++)
            {
                pad_name[t][l].clear();
                for (int ly = 0; ly < TESS_PAD_LAYERS; ly++)   // (samples 6: every layer's file)
                {
                    let_go[t][l][ly] = std::move(held(t, l, ly));   // (the core holds none of them since the load)
                    char ref[TESS_PAD_REF];
                    uint32_t size = 0;
                    if (t < tracks && core->pad_layer_ref((uint32_t)t, (uint32_t)l, (uint32_t)ly, ref, sizeof ref, &size, nullptr))
                        want.push_back({t, l, ly, ref, size});
                }
            }
        pads_undo = PadsUndo{};   // (UNDO SAMPLES: a drop's undo no longer fits the loaded project)
    }
    if (want.empty()) return;
    const std::string folder = sample_folder();
    int found = 0;
    std::string missing;
    int kept = 0;
    for (const Want &w : want)
    {
        samples::Data d = emb[w.t][w.l][w.ly];
        std::string path = d ? w.ref : samples::find(w.ref, w.size, folder), err;
        if (!d && path.empty() && !kit.empty())   // (then MYSONG.samples: its size, else its name alone, as SAVE put it)
        {
            path = samples::find(w.ref, w.size, kit);
            if (path.empty()) path = samples::find(w.ref, 0, kit);
        }
        if (d) kept++;
        else if (!path.empty()) d = samples::load(path, rate, err);
        if (!d)
        {
            missing += (missing.empty() ? "" : " ") + upper(samples::stem(w.ref));
            continue;
        }
        std::lock_guard<std::mutex> g(core_lock);
        if (core->pads_loaded() != gen) return;   // (another project since: its own relink follows)
        const std::string name = upper(samples::stem(path)).substr(0, 15);
        pad_put(w.t, w.l, w.ly, d, name);
        if (!w.ly) pad_name[w.t][w.l] = name;
        found++;
    }
    const int lost = (int)want.size() - found;
    toast(lost ? std::to_string(lost) + (lost == 1 ? " PAD MISSING: " : " PADS MISSING: ") + missing +
                     " (FIND MISSING...: THE TRACK'S MENU)"
               : std::to_string(found) + (found == 1 ? " PAD LOADED" : " PADS LOADED") +
                     (kept == found ? " FROM THE PROJECT" : ""));
}

void Tessera::pads_clear()
{
    if (loader.joinable())
        loader.join();
    hear_gen++;
    if (hear_loader.joinable())
        hear_loader.join();
    hear_set(nullptr);
    std::lock_guard<std::mutex> g(core_lock);
    for (uint32_t tr = 0; tr < 8; tr++)
        for (uint32_t l = 0; l < samples::LANES; l++)
        {
            if (pad_data[tr][l])
                core->pad(tr, l, nullptr, 0, ""), pad_data[tr][l].reset(), pad_name[tr][l].clear();   // (its layers too)
            for (auto &d : pad_lay[tr][l]) d.reset();
        }
}

// TRACK's copy: one for every Cosmati in this process (a track copied in one pastes into another; the copies are the
// same build's, so each reads the others')
static std::mutex track_clip_lock;
static std::vector<uint8_t> track_clip;
static int track_clip_from = -1;

// TRACK (panel.h): a track copied, a copy pasted onto it (whole or its sound), or the track moved a place (swapped
// with its neighbour); the DAW's state and parameters are out of date after a paste or a move (one undo step)
std::string Tessera::track_do(int what, int track)
{
    char said[64];
    const char *undo = nullptr;
    samples::Data let_go[samples::LANES][TESS_PAD_LAYERS];   // (UNDO SAMPLES: the drop's samples, let go after the lock)
    {
        std::lock_guard<std::mutex> g(core_lock);
        int n = (int)core->tracks();
        if (track < 0 || track >= n)
            return "";
        if (what == Panel::TR_RENAME)   // RENAME...: the screen's NAME for it (the keys type; Enter writes it)
        {
            core->track_rename((uint32_t)track);
            return "";
        }
        if (what == Panel::TR_UNDO_SAMPLES)   // the track's sound and pads as before its last sample drop
        {
            PadsUndo &u = pads_undo;
            if (u.track != track || track >= 8)
                return "NOTHING TO UNDO";
            if (core->track_paste((uint32_t)track, TESS_PASTE_SOUND, u.sound.data(), (uint32_t)u.sound.size()))
                return "COULD NOT UNDO";
            for (int l = 0; l < samples::LANES; l++)
            {
                for (int ly = 0; ly < TESS_PAD_LAYERS; ly++)   // (every layer and where its file is, as before)
                {
                    let_go[l][ly] = std::move(held(track, l, ly));
                    pad_put(track, l, ly, u.data[l][ly], u.name[l]);
                    if (u.data[l][ly])
                        core->pad_layer_ref_set((uint32_t)track, (uint32_t)l, (uint32_t)ly, u.ref[l][ly].c_str(),
                                                u.size[l][ly], u.hash[l][ly]);
                }
                for (int w = 0; w < TESS_PAD_LEN; w++) core->pad_set((uint32_t)track, (uint32_t)l, (uint32_t)w, u.set[l][w]);
                pad_name[track][l] = u.name[l];
            }
            u = PadsUndo{};
            std::snprintf(said, sizeof said, "T%d SAMPLES UNDONE", track + 1);
            undo = "UNDO SAMPLES";
        }
        else if (what != Panel::TR_COPY)
            pads_undo = PadsUndo{};   // (a paste or a move: the drop's undo no longer fits)
        if (what == Panel::TR_COPY)
        {
            std::vector<uint8_t> b(core->tsp_max());
            uint32_t len = core->track_copy((uint32_t)track, b.data(), (uint32_t)b.size());
            if (!len)
                return "COULD NOT COPY THE TRACK";
            b.resize(len);
            std::lock_guard<std::mutex> c(track_clip_lock);
            track_clip.swap(b);
            track_clip_from = track;
            std::snprintf(said, sizeof said, "T%d COPIED", track + 1);
            return said;
        }
        if (what == Panel::TR_UNDO_SAMPLES)
            ;   // (done above)
        else if (what == Panel::TR_PASTE || what == Panel::TR_PASTE_SOUND)
        {
            bool sound = what == Panel::TR_PASTE_SOUND;
            std::lock_guard<std::mutex> c(track_clip_lock);
            if (track_clip.empty())
                return "NOTHING COPIED YET (CTRL+C)";
            if (core->track_paste((uint32_t)track, sound ? TESS_PASTE_SOUND : TESS_PASTE_TRACK, track_clip.data(),
                                  (uint32_t)track_clip.size()))
                return "COULD NOT PASTE";
            std::snprintf(said, sizeof said, sound ? "T%d'S SOUND ON T%d" : "T%d PASTED ONTO T%d", track_clip_from + 1,
                          track + 1);
            undo = sound ? "PASTE SOUND" : "PASTE TRACK";
        }
        else if (what == Panel::TR_UP || what == Panel::TR_DOWN)
        {
            int to = track + (what == Panel::TR_UP ? -1 : 1);
            if (to < 0 || to >= n)
                return "";
            if (core->track_swap((uint32_t)track, (uint32_t)to))
                return "COULD NOT MOVE THE TRACK";
            std::snprintf(said, sizeof said, "T%d NOW T%d", track + 1, to + 1);
            undo = "MOVE TRACK";
        }
        else
            return "";
    }
    changed_by_file(undo);
    return said;
}

std::string Tessera::gen_swap()
{
    uint32_t r;
    {
        std::lock_guard<std::mutex> g(core_lock);
        r = core->gen_swap();
    }
    if (r)
        return "NOTHING GENERATED YET";
    gen_before = !gen_before;
    changed_by_file(gen_before ? "GENERATE: BEFORE" : "GENERATE: AFTER");
    return gen_before ? "BEFORE THE PIECE" : "THE PIECE AGAIN";
}

std::string Tessera::gen_recall(int dir)
{
    int to = gen_at + dir;
    if (gen_made.empty() || to < 0 || to >= (int)gen_made.size())
        return gen_made.empty() ? "NOTHING GENERATED YET" : dir < 0 ? "THE FIRST PIECE MADE" : "THE LAST PIECE MADE";
    std::string said = gen_make(gen_made[to]);
    if (!said.empty())
        return said;
    gen_at = to;
    gen_style = gen_made[to].style;
    gen_variation = gen_made[to].variation;
    return "PIECE " + std::to_string(to + 1) + " OF " + std::to_string(gen_made.size());
}

Panel::GenState Tessera::gen_state()
{
    Panel::GenState s;
    s.style = gen_style;
    s.variation = gen_variation;
    s.at = gen_at;
    s.made = (int)gen_made.size();
    s.seed = gen_at >= 0 ? gen_made[gen_at].seed : 0u;
    s.before = gen_before;
    return s;
}

// a project came in from a file: the DAW's saved state and the MACROs it shows are out of date
void Tessera::host_undo(const char *what)
{
    auto *hu = static_cast<const clap_host_undo_t *>(host->get_extension(host, CLAP_EXT_UNDO));
    if (hu && hu->change_made)
        hu->change_made(host, what, nullptr, 0, false);   // (no delta: the host keeps the state from before)
}

// ---- A / B
void Tessera::snap_take(Snap &sn)
{
    sn.tsp.assign(core->tsp_max(), 0);
    sn.tsp.resize(core->save(sn.tsp.data(), (uint32_t)sn.tsp.size()));
    sn.pv.clear();
    uint32_t nt = core->tracks();
    for (uint32_t n = 0, cnt = core->param_count(); n < cnt; n++)
    {
        tess_param_t in;
        uint32_t pid = core->param_at(n, 0, &in);
        if (pid == 0xFFFF || !in.settable)
            continue;
        for (uint32_t tr = 0; tr < (in.per_track ? nt : 1u); tr++)
            sn.pv.push_back({(uint16_t)pid, (uint8_t)tr, (int16_t)core->param_get(pid, tr)});
    }
}

Panel::SnapState Tessera::snap_state()
{
    std::lock_guard<std::mutex> g(snap_lock);
    Panel::SnapState st;
    st.has[0] = !snaps[0].tsp.empty(), st.has[1] = !snaps[1].tsp.empty();
    st.active = snap_active, st.morph = snap_morph;
    return st;
}

std::string Tessera::snap_do(int what, int slot, int value)
{
    const char *nm = slot ? "B" : "A";
    if (slot < 0 || slot > 1)
        return "";
    std::lock_guard<std::mutex> s(snap_lock);
    if (what == Panel::SNAP_STORE)
    {
        {
            std::lock_guard<std::mutex> g(core_lock);
            snap_take(snaps[slot]);
        }
        snap_active = slot, snap_morph = -1;
        return std::string("STORED IN ") + nm;
    }
    if (what == Panel::SNAP_CLICK)
    {
        std::string said;
        {
            std::lock_guard<std::mutex> g(core_lock);
            if (snap_active >= 0 && snap_active != slot)   // (the one shown keeps its edits)
                snap_take(snaps[snap_active]);
            if (snaps[slot].tsp.empty())
            {
                snap_take(snaps[slot]);   // (an empty one: the project as it is, A and B the same until edited)
                const char *from = snap_active == 0 ? "A" : snap_active == 1 ? "B" : "THE PROJECT";
                snap_active = slot, snap_morph = -1;
                return std::string(nm) + ": A COPY OF " + from;
            }
            if (core->load(snaps[slot].tsp.data(), (uint32_t)snaps[slot].tsp.size()))
                return std::string("COULD NOT RECALL ") + nm;
        }
        snap_active = slot, snap_morph = -1;
        gen_before = false;
        changed_by_file(slot ? "Recall B" : "Recall A");
        return std::string(nm) + " RECALLED";
    }
    if (what == Panel::SNAP_MORPH)
    {
        const Snap &a = snaps[0], &b = snaps[1];
        if (a.pv.empty() || b.pv.empty())
            return "MORPH: STORE A AND B FIRST";
        int x = value < 0 ? 0 : value > 100 ? 100 : value;
        {
            std::lock_guard<std::mutex> g(core_lock);
            for (size_t i = 0, j = 0; i < a.pv.size(); i++)   // (the same order; one missing from B: passed over)
            {
                while (j < b.pv.size() && (b.pv[j].pid < a.pv[i].pid || (b.pv[j].pid == a.pv[i].pid && b.pv[j].trk < a.pv[i].trk)))
                    j++;
                if (j >= b.pv.size() || b.pv[j].pid != a.pv[i].pid || b.pv[j].trk != a.pv[i].trk)
                    continue;
                int32_t va = a.pv[i].v, vb = b.pv[j].v, v = va;
                if (va == vb)
                    continue;
                char t[32] = {};   // (a choice shown as a word, SAW or an engine: no in-between, B's from halfway)
                core->param_text(a.pv[i].pid, a.pv[i].trk, va, t, sizeof t);
                bool number = (t[0] >= '0' && t[0] <= '9') || ((t[0] == '-' || t[0] == '+' || t[0] == '.') && t[1] >= '0' && t[1] <= '9');
                v = number ? va + (int32_t)std::lround((vb - va) * x / 100.0) : x >= 50 ? vb : va;
                if (v != core->param_get(a.pv[i].pid, a.pv[i].trk))
                    core->param_set(a.pv[i].pid, a.pv[i].trk, v);
            }
            params_refresh();
        }
        snap_active = -1, snap_morph = x;
        auto *hp = static_cast<const clap_host_params_t *>(host->get_extension(host, CLAP_EXT_PARAMS));
        if (hp && hp->rescan)
            hp->rescan(host, CLAP_PARAM_RESCAN_VALUES);
        return "";
    }
    return "";
}

// the state's part: A's and B's projects and settings, the one shown, MORPH's place (empty: none stored)
std::vector<uint8_t> Tessera::snaps_state()
{
    std::lock_guard<std::mutex> s(snap_lock);
    std::vector<uint8_t> o;
    if (snaps[0].tsp.empty() && snaps[1].tsp.empty())
        return o;
    auto u32 = [&](uint32_t v) { for (int k = 0; k < 4; k++) o.push_back((uint8_t)(v >> (8 * k))); };
    for (const Snap &sn : snaps)
    {
        u32((uint32_t)sn.tsp.size());
        o.insert(o.end(), sn.tsp.begin(), sn.tsp.end());
        u32((uint32_t)sn.pv.size());
        for (const SnapPV &e : sn.pv)
            o.insert(o.end(), {(uint8_t)e.pid, (uint8_t)(e.pid >> 8), e.trk, (uint8_t)e.v, (uint8_t)((uint16_t)e.v >> 8)});
    }
    o.push_back((uint8_t)(int8_t)snap_active);
    o.push_back((uint8_t)(int8_t)snap_morph);
    return o;
}
bool Tessera::snaps_load(const uint8_t *b, uint32_t len)
{
    std::lock_guard<std::mutex> s(snap_lock);
    Snap got[2];
    uint32_t at = 0;
    auto u32 = [&](uint32_t &v) {
        if (at + 4 > len) return false;
        v = b[at] | (uint32_t)b[at + 1] << 8 | (uint32_t)b[at + 2] << 16 | (uint32_t)b[at + 3] << 24;
        at += 4;
        return true;
    };
    for (Snap &sn : got)
    {
        uint32_t n;
        if (!u32(n) || n > len - at)
            return false;
        sn.tsp.assign(b + at, b + at + n);
        at += n;
        if (!u32(n) || (uint64_t)n * 5 > len - at)
            return false;
        for (uint32_t i = 0; i < n; i++, at += 5)
            sn.pv.push_back({(uint16_t)(b[at] | b[at + 1] << 8), b[at + 2], (int16_t)(uint16_t)(b[at + 3] | b[at + 4] << 8)});
    }
    if (at + 2 != len)
        return false;
    snaps[0] = std::move(got[0]), snaps[1] = std::move(got[1]);
    snap_active = (int8_t)b[at], snap_morph = (int8_t)b[at + 1];
    return true;
}

void Tessera::changed_by_file(const char *what)
{
    {
        std::lock_guard<std::mutex> g(core_lock);
        params_refresh();
    }
    auto *hs = static_cast<const clap_host_state_t *>(host->get_extension(host, CLAP_EXT_STATE));
    if (hs && hs->mark_dirty)
        hs->mark_dirty(host);
    auto *hp = static_cast<const clap_host_params_t *>(host->get_extension(host, CLAP_EXT_PARAMS));
    if (hp && hp->rescan)
        hp->rescan(host, CLAP_PARAM_RESCAN_VALUES);   // (the texts: params_refresh asked for them)
    host_undo(what);
}

// LISTEN picked in the menu (0 off, 1..16): this instance's, saved in the DAW's state
// CLOCK's pulses for n host frames (pulse.h; l the clock, r the reset, r may be null), while CLOCK OUT PULSE. The beat
// of each frame: in a DAW from its transport (the frame its audio is heard at: latency frames behind, as the DAW lines
// the tracks up), in the standalone app from the core's position (the frames its audio plays: the resampler's delay
// behind the newest)
void Tessera::pulses(float *l, float *r, uint32_t n, const clap_event_transport_t *tr)
{
    bool playing = false;
    double b0 = 0, step = 0;   // the beat at frame 0, beats a frame
    if (!(clock_bits.load() & CLOCK_PULSE))
        ;
    else if (tr)
    {
        playing = (tr->flags & CLAP_TRANSPORT_IS_PLAYING) && (tr->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE) &&
                  (tr->flags & CLAP_TRANSPORT_HAS_TEMPO);
        step = tr->tempo / 60.0 / rate;
        b0 = (double)tr->song_pos_beats / CLAP_BEATTIME_FACTOR - rs.delay_host() * step;
    }
    else
    {
        playing = core->playing() != 0;
        double crate = core->rate(), bps = core->bpm() / 60.0;
        step = bps / rate;
        // host frame n - 1 plays core frame cur_frame - delay_core (midi_out); the position is the beat at frames()
        double f_last = (double)(int32_t)(cur_frame - rs.delay_core() - core->frames());
        b0 = core->position() + f_last / crate * bps - (n - 1) * step;
    }
    pulse.run(l, r, n, playing, b0, step, rate);
}

void Tessera::listen_pick(int ch)
{
    if (ch < 0 || ch > 16 || ch == listen_ch.load())
        return;
    listen_ch.store(ch);
    auto *hs = static_cast<const clap_host_state_t *>(host->get_extension(host, CLAP_EXT_STATE));
    if (hs && hs->mark_dirty)
        hs->mark_dirty(host);
}

// LISTEN's SPLIT picked in the menu (a C, 12..108): this instance's, saved in the DAW's state
void Tessera::listen_split_pick(int note)
{
    if (!Listen::split_ok(note) || note == listen_split.load())
        return;
    listen_split.store(note);
    auto *hs = static_cast<const clap_host_state_t *>(host->get_extension(host, CLAP_EXT_STATE));
    if (hs && hs->mark_dirty)
        hs->mark_dirty(host);
}

// the window at the mode's width and SIZE, and the host asked to make room
void Tessera::resize_window()
{
    int pct = size_pct();
    tracks_on.store(win_expanded());
    if (gui)
        gui->set_scale(pct);
    auto *hg = static_cast<const clap_host_gui_t *>(host->get_extension(host, CLAP_EXT_GUI));
    if (hg && hg->request_resize)
        hg->request_resize(host, (uint32_t)(win_w() * pct / 100), (uint32_t)(win_h() * pct / 100));
}

// SIZE picked in the menu: remembered for every window, the window that size
void Tessera::size_pick(int pct)
{
    size_user = Panel::size_fit(pct, win_expanded());
    projfile::setting_put("size", std::to_string(size_user));
    resize_window();
}

// MODE picked in the menu: remembered for every window (EXPANDED: a SIZE over 150 shows at 150), the window that size
void Tessera::mode_pick(int mode)
{
    bool on = mode != Panel::MODE_FM1, tall = mode == Panel::MODE_TALL;
    if (on == mode_expanded.load() && tall == mode_tall.load())
        return;
    mode_tall.store(tall);
    mode_expanded.store(on);
    projfile::setting_put("mode", tall ? "tall" : on ? "expanded" : "fm1");
    resize_window();
}

bool Tessera::size_set(int pct)
{
    if (pct != Panel::size_fit(pct, win_expanded()))   // (outside the mode's range)
        return false;
    if (pct != size_pct())   // (the host's own resize, a drag on its frame: kept as the pick)
    {
        size_user = pct;
        projfile::setting_put("size", std::to_string(pct));
    }
    if (gui)
        gui->set_scale(pct);
    return true;
}

// a shell picked under the keys: its ink on this Tessera's screen (as MENU > COLOR; after, that still changes it), and
// the shell the next window opens with, in any instance
void Tessera::shell_picked(int i)
{
    if (i < 0 || i >= Panel::shell_count())
        return;
    bool wide = win_expanded(), skin = Panel::shell_native(shell_i) && Panel::shell_native(i);
    const int day = Panel::shell_count() - 1;   // (DAY: TESSERA's last shell, Panel::shell_native)
    bool ground = i == day || shell_i == day;
    shell_i = i;
    if (!skin || ground)   // (NIGHT <-> DAY: the ink stays as it is)
    {
        std::lock_guard<std::mutex> g(core_lock);
        if (!skin)
            core->ink(Panel::shell_ink(i));
        if (ground)   // (to DAY: GROUND LIGHT, from it: DARK; MENU > GROUND turns it after, till the next shell)
            core->ground(i == day ? 1 : 0);
    }
    projfile::setting_put("shell", Panel::shell_id(i));
    if (wide != win_expanded())   // (EXPANDED is TESSERA's shell's: an FM-1 shell is FM-1 mode, and back)
        resize_window();
}

std::vector<Panel::Ink> Tessera::inks()
{
    std::vector<Panel::Ink> list;
    uint32_t n = core->ink_at(0, nullptr, nullptr);
    for (uint32_t i = 0; i < n; i++)
    {
        const char *name = "";
        Panel::Ink k{};
        core->ink_at(i, &name, k.rgb);
        k.name = name;
        list.push_back(k);
    }
    return list;
}

// an ink picked under the buttons: on this Tessera's screen, as MENU > COLOR would (ink_seen remembers it)
void Tessera::ink_picked(int i)
{
    const char *name = nullptr;
    if (i < 0 || (uint32_t)i >= core->ink_at((uint32_t)i, &name, nullptr) || !name)
        return;
    std::lock_guard<std::mutex> g(core_lock);
    core->ink(name);
}

// the screen's ink changed, however: the ink the next window opens with, in any instance (over its shell's ink until
// a shell is picked again)
void Tessera::ink_seen(int i)
{
    const char *name = nullptr;
    if (i >= 0 && (uint32_t)i < core->ink_at((uint32_t)i, &name, nullptr) && name)
        projfile::setting_put("ink", name);
}

// FM-1 USB clicked: on takes the FM-1 for this Tessera; off is off for all; either is the setting a new one opens with
void Tessera::fm1_set(bool on)
{
    if (on)
        Fm1Link::get().want(this, true, true);
    else
        Fm1Link::get().off_all();
    projfile::setting_put("fm1_usb", on ? "1" : "0");
}

void Tessera::midi_in(const clap_event_header_t *h)
{
    if (h->space_id != CLAP_CORE_EVENT_SPACE_ID)
        return;
    if (h->type == CLAP_EVENT_NOTE_ON || h->type == CLAP_EVENT_NOTE_OFF || h->type == CLAP_EVENT_NOTE_CHOKE ||
        h->type == CLAP_EVENT_MIDI)
        midi_seen.fetch_add(1, std::memory_order_relaxed);
    switch (h->type)
    {
    case CLAP_EVENT_NOTE_ON:
    case CLAP_EVENT_NOTE_OFF:
    case CLAP_EVENT_NOTE_CHOKE:
    {
        auto *e = reinterpret_cast<const clap_event_note_t *>(h);
        if (h->type != CLAP_EVENT_NOTE_ON && e->key < 0)   // (a wildcard: every key, on its channel or on all 16)
        {
            uint32_t cc = h->type == CLAP_EVENT_NOTE_CHOKE ? 120u : 123u;   // (All Sound Off / All Notes Off)
            for (uint32_t c = 0; c < 16; c++)
                if (e->channel < 0 || (uint32_t)e->channel == c)
                    core->midi(0xB0u | c, cc, 0);
            return;
        }
        if (e->key < 0 || e->key > 127)
            return;
        uint32_t ch = e->channel < 0 ? 0u : (uint32_t)e->channel & 15u;
        uint32_t vel = (uint32_t)(e->velocity * 127.0 + 0.5);
        if (listen_note(ch, e->key, h->type == CLAP_EVENT_NOTE_ON ? (vel ? (int)vel : 1) : 0))
            break;
        if (h->type == CLAP_EVENT_NOTE_ON)
            core->midi(0x90u | ch, (uint32_t)e->key, vel ? vel : 1u);
        else
            core->midi(0x80u | ch, (uint32_t)e->key, vel);
        break;
    }
    case CLAP_EVENT_MIDI:
    {
        auto *e = reinterpret_cast<const clap_event_midi_t *>(h);
        uint8_t kind = e->data[0] & 0xF0;
        if ((kind == 0x90 || kind == 0x80) &&
            listen_note(e->data[0] & 15u, e->data[1] & 127, kind == 0x90 ? e->data[2] & 127 : 0))
            break;
        core->midi(e->data[0], e->data[1], e->data[2]);
        break;
    }
    case CLAP_EVENT_NOTE_EXPRESSION:   // (per note: PRESSURE, BRIGHTNESS (MPE's slide), TUNING; the rest not yet)
    {
        auto *e = reinterpret_cast<const clap_event_note_expression_t *>(h);
        if (e->expression_id == CLAP_NOTE_EXPRESSION_TUNING)   // (semitones, -120..120)
        {
            if (e->key > 127 || e->channel > 15)
                break;
            double c = e->value * 100.0;
            c = c < -12000.0 ? -12000.0 : c > 12000.0 ? 12000.0 : c;
            core->note_tune(e->channel < 0 ? -1 : e->channel, e->key < 0 ? -1 : e->key, (int32_t)(c < 0 ? c - 0.5 : c + 0.5));
            break;
        }
        uint32_t kind = e->expression_id == CLAP_NOTE_EXPRESSION_PRESSURE     ? TESS_EXPR_PRESSURE
                        : e->expression_id == CLAP_NOTE_EXPRESSION_BRIGHTNESS ? TESS_EXPR_SLIDE
                                                                               : 99u;
        if (kind == 99u || e->key > 127 || e->channel > 15 || (e->channel >= 0 && listen.mine(e->channel)))
            break;   // (LISTEN's channel steers: its notes play nothing to shape)
        double v = e->value < 0 ? 0 : e->value > 1 ? 1 : e->value;
        core->note_expr(kind, e->channel < 0 ? -1 : e->channel, e->key < 0 ? -1 : e->key, (uint32_t)(v * 127.0 + 0.5));
        break;
    }
    default:
        break;
    }
}

// LISTEN (the audio thread, the core locked): a note on the LISTEN channel (vel 0: off) steers instead of playing;
// true if it was one
bool Tessera::listen_note(uint32_t ch, int key, int vel)
{
    int lc = listen_ch.load(std::memory_order_relaxed), ls = listen_split.load(std::memory_order_relaxed);
    if (lc != listen.channel || ls != listen.split)
        listen.channel = lc, listen.split = ls, listen.clear();
    if (!listen.mine((int)ch))
        return false;
    Listen::Ask a = listen.note(key, vel);
    if (a.what == Listen::KEY && core->key((uint32_t)a.root, a.minor))
        listen_params = true;
    else if (a.what == Listen::GENERATE)
    {
        listen_gen.store(a.seed | (uint64_t)(a.style + 1) << 32);   // (GENERATE takes a while: the main thread)
        if (host->request_callback)
            host->request_callback(host);   // (p_on_main_thread)
    }
    return true;
}

// ---- parameters (audio thread: the core is locked)

// the list (after the core boots): MASTER, MACRO 1..4, then every settable project setting, tracks 1..4's, the
// song's, then tracks 5..8's (not the device's own: A4, the MIDI routing ..; MACRO 1..4 once only, as ids 1..4)
void Tessera::params_make()
{
    params.clear();
    params.push_back({PARAM_MASTER, 0, 0, 0, 1023, 700, "MASTER", ""});
    for (uint32_t k = 0; k < 4; k++)
    {
        Param m{PARAM_MACRO1 + k, 0, 0, 0, 100, 0, "", "PERF"};
        std::snprintf(m.name, sizeof m.name, "MACRO %u", k + 1);
        params.push_back(m);
    }
    uint32_t n = core->param_count();
    for (uint32_t slot = 0; slot < PARAM_SLOTS; slot++)
        for (uint32_t i = 0; i < n; i++)
        {
            tess_param_t info;
            bool song = slot == PARAM_SONG;
            uint32_t trk = song ? 0 : slot_track(slot);
            uint32_t pid = core->param_at(i, trk, &info);
            if (pid == 0xFFFFu || !info.settable || (info.per_track != 0) == song || pid >= 0x1000u)
                continue;
            if (!std::strncmp(info.name, "MACRO ", 6) && !info.per_track)
                continue;   // (MACRO 1..4: ids 1..4 already)
            if (pid >= PID_MOD_SLOT && pid < PID_MOD_SLOT + 12u)
                continue;   // (MOD 1..4's routes: the core makes each a cord at once (cord.c cord_adopt) and clears it)
            if (pid == PID_AR_STEP)
                continue;   // (ARP SEQ's edit cursor, tessera.h ar_sel: not saved, so not a value a project keeps)
            Param q{PARAM_PID + slot * 0x1000u + pid, pid, trk, info.span_min, info.span_max, info.def, "", ""};
            if (!song)
            {
                std::snprintf(q.name, sizeof q.name, "T%u %s", trk + 1, info.name);
                std::snprintf(q.module, sizeof q.module, "Track %u/%s", trk + 1, pid >= 0x200u ? "Generator" : "Sound and sequence");
            }
            else
            {
                std::snprintf(q.name, sizeof q.name, "%s", info.name);
                std::snprintf(q.module, sizeof q.module, "Song");
            }
            params.push_back(q);
        }
    param_now.reset(new std::atomic<int32_t>[params.size()]);
    param_look.reset(new uint32_t[params.size()]);
    gesture_open.assign(params.size(), 0);
    gesture_list.clear();
    gesture_list.reserve(params.size());   // (the audio thread pushes, never grows it)
    for (size_t i = 0; i < params.size(); i++)
    {
        param_now[i] = param_core((int)i);
        params[i].def = param_now[i];   // (the default: what a new instance starts with, its first project's)
        param_look[i] = param_look_of((int)i);
    }
}
// (the core locked) a hash of how parameter i's values read: its texts at the ends and the middle of its range
uint32_t Tessera::param_look_of(int i)
{
    if (i < PARAM_LEGACY)
        return 0;
    const Param &q = params[i];
    uint32_t h = 2166136261u;   // (FNV-1a)
    const int32_t at[3] = {q.min, q.min + (q.max - q.min) / 2, q.max};
    for (int32_t v : at)
    {
        char s[48];
        if (!core->param_text(q.pid, q.track, v, s, sizeof s))
            s[0] = 0;
        for (const char *c = s;; c++)
        {
            h = (h ^ (uint8_t)*c) * 16777619u;
            if (!*c)
                break;
        }
    }
    return h;
}
int Tessera::param_index(clap_id id) const
{
    size_t lo = 0, hi = params.size();   // (in id order)
    while (lo < hi)
    {
        size_t mid = (lo + hi) / 2;
        if (params[mid].id == id) return (int)mid;
        if (params[mid].id < id) lo = mid + 1;
        else hi = mid;
    }
    return -1;
}
int32_t Tessera::param_core(int i)
{
    if (i == PARAM_MASTER) return master;
    if (i < PARAM_LEGACY) return (int32_t)core->macro((uint32_t)(i - PARAM_MACRO1));
    return core->param_get(params[i].pid, params[i].track);
}
void Tessera::param_set(int i, int32_t v)
{
    if (i == PARAM_MASTER)
        master_set(v);
    else if (i < PARAM_LEGACY)
        core->macro_set((uint32_t)(i - PARAM_MACRO1), (uint32_t)(v < 0 ? 0 : v));
    else
        core->param_set(params[i].pid, params[i].track, v);
    param_now[i] = param_core(i);
}
// (the core locked) every value read again: a project came in
void Tessera::params_refresh()
{
    bool look = false;
    for (size_t i = PARAM_MACRO1; i < params.size(); i++)
    {
        param_now[i] = param_core((int)i);
        uint32_t h = param_look_of((int)i);
        if (h != param_look[i]) param_look[i] = h, look = true;
    }
    if (look && !text_stale.exchange(true) && host->request_callback)
        host->request_callback(host);   // (its engines, FX and scales: p_on_main_thread)
}
void Tessera::param_in(const clap_event_param_value_t *e)
{
    int i = param_index(e->param_id);
    if (i >= 0)
        param_set(i, (int32_t)std::lround(e->value));
}
void Tessera::gesture(const clap_output_events_t *out, uint32_t at, int i, bool begin)
{
    clap_event_param_gesture_t e = {};
    e.header = {sizeof e, at, CLAP_CORE_EVENT_SPACE_ID,
                (uint16_t)(begin ? CLAP_EVENT_PARAM_GESTURE_BEGIN : CLAP_EVENT_PARAM_GESTURE_END), 0};
    e.param_id = params[i].id;
    out->try_push(out, &e.header);
}
// a block's end: the gestures still open end once the knobs have been still long enough
void Tessera::gestures_tick(const clap_output_events_t *out, uint32_t n)
{
    if (!gesture_left)
        return;
    gesture_left = gesture_left > n ? gesture_left - n : 0;
    if (gesture_left)
        return;
    for (int i : gesture_list)
    {
        if (out) gesture(out, n ? n - 1 : 0, i, false);
        gesture_open[i] = 0;
    }
    gesture_list.clear();
}

void Tessera::param_event(const clap_output_events_t *out, uint32_t at, int i, int32_t v)
{
    if (!out)
        return;
    if (gesture_left && !gesture_open[i])   // (a knob turned: this parameter's undo step begins)
    {
        gesture(out, at, i, true);
        gesture_open[i] = 1;
        gesture_list.push_back(i);
    }
    clap_event_param_value_t e = {};
    e.header = {sizeof e, at, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0};
    e.param_id = params[i].id;
    e.cookie = nullptr;
    e.note_id = -1;
    e.port_index = -1;
    e.channel = -1;
    e.key = -1;
    e.value = v;
    out->try_push(out, &e.header);
}
// values the panel, a project or the core changed since the host last heard: MASTER and the MACROs each block, the
// rest PARAM_SCAN at a time round the list (a full round in ~20 blocks)
void Tessera::params_out(const clap_output_events_t *out, uint32_t at, bool all)
{
    int32_t learned = core->master_learned();   // (a CC learned to MASTER moved it: the host hears below)
    if (learned >= 0) master = learned;
    for (int i = 0; i < PARAM_LEGACY && i < (int)params.size(); i++)
    {
        int32_t v = param_core(i);
        if (v != param_now[i]) param_now[i] = v, param_event(out, at, i, v);
    }
    if (all)   // (the host set some: one can move others, as a QUAD's moves follow its LINK)
        for (size_t i = PARAM_LEGACY; i < params.size(); i++)
        {
            int32_t v = param_core((int)i);
            if (v != param_now[i]) param_now[i] = v, param_event(out, at, (int)i, v);
        }
    uint32_t rest = (uint32_t)params.size() - PARAM_LEGACY;
    for (uint32_t k = 0; k < PARAM_SCAN && k < rest; k++)
    {
        if (param_scan >= params.size()) param_scan = PARAM_LEGACY;
        int i = (int)param_scan++;
        int32_t v = param_core(i);
        if (v != param_now[i]) param_now[i] = v, param_event(out, at, i, v);
        uint32_t look = param_look_of(i);
        if (look != param_look[i])
        {
            param_look[i] = look;
            if (!text_stale.exchange(true) && host->request_callback)
                host->request_callback(host);   // (p_on_main_thread)
        }
    }
}

// ---- the host's controller knobs (the core locked: the audio thread, or p_init)

// the parameter a core (pid, track) is, or CLAP_INVALID_ID (not one of the list: MASTER's, a device setting)
clap_id Tessera::rc_id(uint32_t pid, uint32_t track)
{
    tess_param_t info;
    if (pid == 0xFFFFu || !core->param_info(pid, track, &info) || !info.settable)
        return CLAP_INVALID_ID;
    if (!info.per_track && !std::strncmp(info.name, "MACRO ", 6) && info.name[6] >= '1' && info.name[6] <= '4' &&
        !info.name[7])
        return PARAM_MACRO1 + (clap_id)(info.name[6] - '1');   // (ids 1..4: params_make)
    if (pid >= 0x1000u || (info.per_track && track >= NTRACKS))
        return CLAP_INVALID_ID;
    uint32_t slot = !info.per_track ? PARAM_SONG : track < PARAM_SONG ? track : track + 1u;
    clap_id id = PARAM_PID + slot * 0x1000u + pid;
    return param_index(id) >= 0 ? id : CLAP_INVALID_ID;
}
void Tessera::rc_take()
{
    uint32_t pid[8], trk[8];
    char title[CLAP_NAME_SIZE];
    core->page_knobs(pid, trk, title, sizeof title);
    clap_remote_controls_page_t pg{};
    std::snprintf(pg.section_name, sizeof pg.section_name, "T%u", (unsigned)core->track() + 1);
    std::snprintf(pg.page_name, sizeof pg.page_name, "%s", title[0] ? title : "TESSERA");
    uint32_t h = 2166136261u;   // (the page's id: FNV-1a of its name and knobs, so a host can tell pages apart)
    for (const char *c = pg.page_name; *c; c++) h = (h ^ (uint8_t)*c) * 16777619u;
    for (uint32_t k = 0; k < CLAP_REMOTE_CONTROLS_COUNT; k++)
    {
        pg.param_ids[k] = rc_id(pid[k], trk[k]);
        for (int b = 0; b < 32; b += 8) h = (h ^ (pg.param_ids[k] >> b & 0xFFu)) * 16777619u;
    }
    pg.page_id = h;
    pg.is_for_preset = false;
    std::lock_guard<std::mutex> g(rc_lock);
    if (!std::memcmp(&pg, &rc_page, sizeof pg))
        return;
    rc_page = pg;
    if (!rc_changed.exchange(true) && host->request_callback)
        host->request_callback(host);   // (p_on_main_thread)
}

uint32_t rc_count(const clap_plugin_t *) { return 1; }
bool rc_get(const clap_plugin_t *p, uint32_t index, clap_remote_controls_page_t *page)
{
    auto *t = self(p);
    if (index != 0)
        return false;
    std::lock_guard<std::mutex> g(t->rc_lock);
    *page = t->rc_page;
    return true;
}
const clap_plugin_remote_controls_t remote_controls_ext = {rc_count, rc_get};

// ---- plugin

bool p_init(const clap_plugin_t *p)
{
    auto *t = self(p);
    if (t->core->tracks() != NTRACKS)   // (core_defs.txt and NTRACKS disagree: the ports and ids would be wrong)
        return false;
    {   // what clap-wrapper wraps us in, if anything (its clapwrapper/wrapper_host.h, by its name)
        struct wrap_info { const char *(*flavor)(const clap_host_t *); const char *(*name)(const clap_host_t *); };
        auto *w = static_cast<const wrap_info *>(t->host->get_extension(t->host, "clap-wrapper.host-information/0"));
        const char *f = w && w->flavor ? w->flavor(t->host) : nullptr;
        t->side_in = !f || !std::strcmp(f, "vst3");
    }
    std::lock_guard<std::mutex> g(t->core_lock);
    bool again;
    {
        std::lock_guard<std::mutex> c(copies_lock);
        again = copy_booted[t->copy];
        copy_booted[t->copy] = true;
    }
    t->core->boot();
    if (again)                 // (a copy an instance gave back: a new project, as a fresh copy starts with, and its
    {                          // power-on MIDI setup, not the last instance's ROUT, MIDI LEARN ..)
        t->core->project_new();
        t->core->setup_load(copy_setup[t->copy], copy_setup_n[t->copy]);
    }
    else
        copy_setup_n[t->copy] = t->core->setup_save(copy_setup[t->copy], sizeof copy_setup[0]);
    // a shell and ink saved by a build before TESSERA's shell (or before this mark) are put aside once: the first window
    // of this build opens in TESSERA's shell; picks after that are remembered as before
    if (projfile::setting_get("shell_v") != "2")
    {
        projfile::setting_put("shell", Panel::shell_id(0));
        projfile::setting_put("ink", "");
        projfile::setting_put("shell_v", "2");
    }
    if (projfile::setting_get("shell_v") == "2")   // (TESSERA's shell was YELLOW until 0.1-beta5: that ink, remembered
    {                                             // as the last shown, gives way to its MOSAIC once; another ink stays)
        if (projfile::setting_get("ink") == "YELLOW")
            projfile::setting_put("ink", "");
        projfile::setting_put("shell_v", "3");
    }
    if (projfile::setting_get("shell_v") == "3")   // (the FM-1's shells are no longer offered: one picked opens as
    {                                             // TESSERA's, NIGHT, with its MOSAIC; NIGHT or DAY stays)
        if (!Panel::shell_native(Panel::shell_by_id(projfile::setting_get("shell"))))
        {
            projfile::setting_put("shell", Panel::shell_id(0));
            projfile::setting_put("ink", "");
        }
        projfile::setting_put("shell_v", "4");
    }
    int sh = Panel::shell_by_id(projfile::setting_get("shell"));   // (the shell last picked, and its ink)
    if (sh >= 0)
    {
        t->shell_i = sh;
        t->core->ink(Panel::shell_ink(sh));
    }
    std::string ink = projfile::setting_get("ink");   // (the ink last shown, if it differs from the shell's)
    if (!ink.empty())
        t->core->ink(ink.c_str());
    t->master_set(700);   // (MASTER's default)
    {   // SIZE: the one last picked in any window (none: the host's scale)
        std::string sz = projfile::setting_get("size");
        if (!sz.empty()) t->size_user = Panel::size_fit(std::atoi(sz.c_str()), false);
    }
    t->mode_load(projfile::setting_get("mode"));   // MODE: the one last picked (none: gui_create)
    t->tracks_on.store(t->win_expanded());
    {   // GENERATE: the style (by name) and VARIATION last picked in any window
        std::string st = projfile::setting_get("gen_style"), var = projfile::setting_get("gen_variation");
        if (st == "RND") st = "WILD";   // (RND's name before it was WILD)
        for (uint32_t i = 0, n = t->core->gen_styles(); i < n; i++)
            if (st == t->core->gen_style(i)) t->gen_style = (int)i;
        if (!var.empty()) t->gen_variation = std::atoi(var.c_str()) < 0 ? 0 : std::atoi(var.c_str()) > 100 ? 100 : std::atoi(var.c_str());
    }
    t->params_make();
    t->rc_take();
    t->rc_changed = false;   // (the host asks for the first page itself)
    t->clean_rec.resize(t->core->tsp_max());   // (a new project: nothing to save until it changes; core_lock is held)
    t->clean_rec.resize(t->core->save(t->clean_rec.data(), (uint32_t)t->clean_rec.size()));
    return true;
}

void p_destroy(const clap_plugin_t *p)
{
    auto *t = self(p);
    t->gui.reset();
    t->pads_clear();
    Fm1Link::get().closed(t);
    uint32_t copy = t->copy;
    delete t;
    std::lock_guard<std::mutex> c(copies_lock);
    copy_used[copy] = false;
}

bool p_activate(const clap_plugin_t *p, double rate, uint32_t, uint32_t)
{
    auto *t = self(p);
    t->rate = rate;
    t->rs.setup((double)t->core->rate(), rate);
    t->buf_n = t->buf_i = 0;
    t->transport_known = t->free_started = false;
    t->view_due = 0;
    if (!t->fm1_started)   // (here, not at init: a DAW scanning its plugins opens and closes each without this)
    {
        t->fm1_started = true;
        if (projfile::setting_get("fm1_usb") == "1")
            Fm1Link::get().want(t, true, false);   // (behind any Tessera that has it already)
    }
    {
        std::lock_guard<std::mutex> g(t->input_lock);   // MASTER where the window's knob starts
        t->pending.changed = true;
    }
    return true;
}

// (no events can go out here: the next block sends the note-offs, so a synth on MIDI OUT is not left holding them)
void p_deactivate(const clap_plugin_t *p) { self(p)->notes_due = true; }
bool p_start_processing(const clap_plugin_t *) { return true; }
void p_stop_processing(const clap_plugin_t *p) { self(p)->notes_due = true; }
void p_reset(const clap_plugin_t *p)
{
    self(p)->rs.reset();
    self(p)->notes_due = true;
}

clap_process_status p_process(const clap_plugin_t *p, const clap_process_t *proc)
{
    auto *t = self(p);
    uint32_t n = proc->frames_count;
    // the outputs: main L R, then each track's port (its left; its right gets a copy)
    float *out[NCH] = {};
    bool any_stem = false;
    for (uint32_t port = 0; port < proc->audio_outputs_count && port < 1 + NSTEMS; port++)
    {
        const clap_audio_buffer_t &b = proc->audio_outputs[port];
        if (!b.data32 || !b.channel_count)
            continue;
        if (port == 0)
        {
            out[0] = b.data32[0];
            out[1] = b.channel_count > 1 ? b.data32[1] : nullptr;
        }
        else
        {
            out[1 + port] = b.data32[0];
            any_stem = true;
        }
    }
    t->stems = t->stems || any_stem;   // (once asked for, the core keeps making them)

    std::unique_lock<std::mutex> g(t->core_lock, std::try_to_lock);
    if (!g.owns_lock())   // the main thread is saving or loading the project: a block of silence
    {
        for (uint32_t port = 0; port < proc->audio_outputs_count; port++)
            for (uint32_t c = 0; c < proc->audio_outputs[port].channel_count; c++)
                if (proc->audio_outputs[port].data32)
                    std::memset(proc->audio_outputs[port].data32[c], 0, n * sizeof(float));
        return CLAP_PROCESS_CONTINUE;
    }
    if (t->notes_due.exchange(false))
        t->core->notes_off();

    if (proc->transport)
    {
        const clap_event_transport_t *tr = proc->transport;
        bool playing = (tr->flags & CLAP_TRANSPORT_IS_PLAYING) != 0;
        bool has_pos = (tr->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE) && (tr->flags & CLAP_TRANSPORT_HAS_TEMPO);
        if (playing || (t->transport_known && t->was_playing))   // (stopped: once, so the panel's PLAY still works)
            t->core->host(playing, has_pos, tr->tempo, (double)tr->song_pos_beats / CLAP_BEATTIME_FACTOR);
        t->transport_known = true;
        t->was_playing = playing;
    }
    else if (!t->free_started)   // a free-running host (the standalone app): its clock runs at once (a new project:
    {                            // silent till notes, a demo from OPEN or a song)
        t->core->transport(1);
        t->free_started = true;
    }
    t->core->clock_out(!proc->transport && (t->clock_bits.load() & CLOCK_MIDI));   // (CLOCK OUT MIDI: the standalone)

    {   // the window's input, if the window is not handing some in right now
        std::unique_lock<std::mutex> in(t->input_lock, std::try_to_lock);
        PanelInput &pi = t->pending;
        if (in.owns_lock() && pi.changed)
        {
            t->win_buttons = pi.buttons;
            t->win_keys = pi.keys;
            t->core->key_words(pi.key_words ? 1 : pi.sections ? 2 : 0);   // (TESSERA's shell: BACK / OK / SHIFT,
                                                                             // its sections; an FM-1 on USB: sections)
            t->core->buttons(t->win_buttons | t->fm1_buttons | TESS_BTN_POINTER);   // (new presses: the mouse's)
            t->core->keys(t->win_keys | t->fm1_keys);
            bool master_turned = pi.master >= 0;
            if (pi.master >= 0)
                t->master_set(pi.master), t->core->master_turned();
            pi.master = -1;
            if (pi.track >= 0)
                t->core->track_select((uint32_t)pi.track);
            pi.track = -1;
            if (pi.pattern >= 0)   // (J15's transport row)
                t->core->pattern((uint32_t)pi.pattern);
            pi.pattern = -1;
            bool turned = master_turned || !pi.zones.empty();   // (a knob: the settings it moves are one undo step)
            for (int r = 0; r < TESS_NE; r++)
                if (pi.enc[r])
                {
                    t->core->enc((uint32_t)r, pi.enc[r]);
                    pi.enc[r] = 0;
                    turned = true;
                }
            if (turned)
                t->gesture_left = (uint32_t)(t->rate * Tessera::GESTURE_MS / 1000);
            for (auto &a : pi.zones)   // the screen's zones: what the mouse did there, in order
                t->core->zone_do(&a.z, a.action, a.n);
            pi.zones.clear();          // (keeps its room: no allocation on this thread)
            for (auto &a : pi.tzones)  // TRACKS' (EXPANDED)
                t->core->tracks_do(&a.z, a.action, a.n);
            pi.tzones.clear();
            for (uint32_t ch : pi.text)   // typed into NAME
                t->core->text(ch);
            pi.text.clear();
            for (auto &a : pi.typed)   // a value typed (Ctrl / Cmd-click)
                t->core->zone_type(&a.z, a.text);
            pi.typed.clear();
            if (pi.away)               // a click away: a picker, a sheet or a pinned help card closed
                t->core->away();
            pi.away = false;
            if (pi.hover_changed)      // HOVER HELP: the zone the mouse rests on
                t->core->hover(pi.hover.kind ? &pi.hover : nullptr);
            pi.hover_changed = false;
            pi.changed = false;
        }
    }
    {   // an FM-1 on USB (fm1_link.h): what it played since the last block, if this Tessera has it
        Fm1Input fi;
        if (Fm1Link::get().take(t, fi))
        {
            if (fi.buttons != t->fm1_buttons || fi.keys != t->fm1_keys)
            {
                t->fm1_buttons = fi.buttons;
                t->fm1_keys = fi.keys;
                t->core->buttons(t->win_buttons | t->fm1_buttons);
                t->core->keys(t->win_keys | t->fm1_keys);
            }
            if (fi.master >= 0)
                t->master_set(fi.master), t->core->master_turned();
            bool turned = fi.master >= 0;
            for (int r = 0; r < TESS_NE; r++)
                if (fi.enc[r])
                {
                    t->core->enc((uint32_t)r, fi.enc[r]);
                    turned = true;
                }
            if (turned)
                t->gesture_left = (uint32_t)(t->rate * Tessera::GESTURE_MS / 1000);
        }
    }

    {   // SIDECHAIN: its level for SIDE, the block's ahead of it (none connected: silence)
        const clap_audio_buffer_t *b = proc->audio_inputs_count ? &proc->audio_inputs[0] : nullptr;
        const float *sl = b && b->data32 && b->channel_count ? b->data32[0] : nullptr;
        const float *sr = sl && b->channel_count > 1 ? b->data32[1] : sl;
        t->core->side(sl, sr, n, (uint32_t)t->rate);
    }
    // events at their sample: render up to each, then hand it in
    uint32_t done = 0;
    bool set = false;
    uint32_t ne = proc->in_events ? proc->in_events->size(proc->in_events) : 0;
    for (uint32_t i = 0; i < ne; i++)
    {
        const clap_event_header_t *h = proc->in_events->get(proc->in_events, i);
        uint32_t at = h->time < n ? h->time : n;
        if (at > done)
        {
            t->render(out, done, at - done);
            done = at;
        }
        if (h->space_id == CLAP_CORE_EVENT_SPACE_ID && h->type == CLAP_EVENT_PARAM_VALUE)
            t->param_in(reinterpret_cast<const clap_event_param_value_t *>(h)), set = true;
        else
            t->midi_in(h);
    }
    if (done < n)
        t->render(out, done, n - done);
    t->hear_mix(out[0], out[1], n);   // (samples 5: a file the SAMPLES browser plays)
    for (uint32_t port = 0; port < proc->audio_outputs_count && port < 1 + NSTEMS; port++)   // (mono into stereo)
    {
        const clap_audio_buffer_t &b = proc->audio_outputs[port];
        if (b.data32 && b.channel_count > 1 && (port || !out[1]))
            std::memcpy(b.data32[1], b.data32[0], n * sizeof(float));
    }
    if (proc->audio_outputs_count > CLOCK_PORT)   // CLOCK: the pulses (silent unless CLOCK OUT PULSE)
    {
        const clap_audio_buffer_t &b = proc->audio_outputs[CLOCK_PORT];
        if (b.data32 && b.channel_count)
            t->pulses(b.data32[0], b.channel_count > 1 ? b.data32[1] : nullptr, n, proc->transport);
    }

    t->midi_out(proc->out_events, n);   // (the tracks' notes, each on its channel: GLO > MIDI OUT)

    t->params_out(proc->out_events, n ? n - 1 : 0, set || t->listen_params);   // (a setting changed on the panel, by a
    t->listen_params = false;                                               // project, a cord's source or LISTEN)
    t->gestures_tick(proc->out_events, n);
    if (t->core->setup_changed() && !t->setup_changed.exchange(true) && t->host->request_callback)
        t->host->request_callback(t->host);   // (a binding made, cleared or forgotten: mark_dirty)

    if (t->view_due <= n)   // the view for the window, ~30 times a second
    {
        std::unique_lock<std::mutex> v(t->view_lock, std::try_to_lock);
        if (v.owns_lock())
        {
            t->core->view(&t->shared_view);
            t->rc_take();   // (the controller knobs follow the page)
            if (++t->label_views >= 30)   // (G15: the track outputs' names, once a second)
                t->labels_check();
            if (t->tracks_on.load(std::memory_order_relaxed))   // (EXPANDED: TRACKS too)
                t->core->tracks_view(t->shared_tracks.get(), TESS_TRACKS_W, TESS_TRACKS_H);
            t->view_due = (uint32_t)(t->rate / 30);
        }
    }
    else
        t->view_due -= n;
    if (uint32_t pl = t->core->pads_loaded(); pl != t->pads_seen)   // (samples 2a: a project's pads: their files again)
    {
        t->pads_seen = pl;
        if (!t->pads_relink.exchange(true) && t->host->request_callback)
            t->host->request_callback(t->host);   // (p_on_main_thread)
    }
    return CLAP_PROCESS_CONTINUE;
}

// ---- audio ports: main (the mix, as the FM-1's output), then TRACK 1..8 (each alone: the FM-1's USB stems), then
// CLOCK (stereo however OUTPUTS is: the clock, the reset). The standalone app (clap_wrapper_standalone.patch) puts
// CLOCK on the interface's outputs 3 and 4, by its name

// The one input: SIDECHAIN (stereo, not main), when side_in

uint32_t ap_count(const clap_plugin_t *p, bool is_input) { return is_input ? (self(p)->side_in ? 1 : 0) : 2 + NSTEMS; }
bool ap_get(const clap_plugin_t *p, uint32_t index, bool is_input, clap_audio_port_info_t *info)
{
    if (is_input)
    {
        if (index || !self(p)->side_in)
            return false;
        info->id = SIDE_PORT_ID;
        std::strncpy(info->name, "Sidechain", sizeof(info->name));
        info->flags = 0;
        info->channel_count = 2;
        info->port_type = CLAP_PORT_STEREO;
        info->in_place_pair = CLAP_INVALID_ID;
        return true;
    }
    const bool mono = index > 0 && index < CLOCK_PORT && self(p)->mono_outs;   // (OUTPUTS MONO: a track's port one
    if (is_input || index > CLOCK_PORT)                                          // channel)
        return false;
    info->id = index;
    if (index == 0)
        std::strncpy(info->name, "Main", sizeof(info->name));
    else if (index == CLOCK_PORT)
        std::strncpy(info->name, "CLOCK", sizeof(info->name));
    else
    {   // (G15: "T1 PAD", as the track's sound or name has it; before the first look, "Track 1")
        Tessera *t = self(p);
        std::lock_guard<std::mutex> g(t->label_lock);
        if (index <= 8 && t->port_label[index - 1][0])
            std::snprintf(info->name, sizeof(info->name), "%s", t->port_label[index - 1]);
        else
            std::snprintf(info->name, sizeof(info->name), "Track %u", index);
    }
    info->flags = index == 0 ? CLAP_AUDIO_PORT_IS_MAIN : 0;
    info->channel_count = mono ? 1 : 2;
    info->port_type = mono ? CLAP_PORT_MONO : CLAP_PORT_STEREO;
    info->in_place_pair = CLAP_INVALID_ID;
    return true;
}
const clap_plugin_audio_ports_t audio_ports = {ap_count, ap_get};

// ---- audio ports configs (a host that offers them: the track ports as stereo pairs, 0, or mono, 1; Main stereo)
uint32_t apc_count(const clap_plugin_t *) { return 2; }
bool apc_get(const clap_plugin_t *p, uint32_t index, clap_audio_ports_config_t *config)
{
    if (index > 1)
        return false;
    config->id = index;
    std::strncpy(config->name, index ? "Tracks mono" : "Tracks stereo", sizeof(config->name));
    config->input_port_count = self(p)->side_in ? 1 : 0;
    config->output_port_count = 2 + NSTEMS;
    config->has_main_input = false;
    config->has_main_output = true;
    config->main_output_channel_count = 2;
    config->main_output_port_type = CLAP_PORT_STEREO;
    return true;
}
bool apc_select(const clap_plugin_t *p, clap_id config_id)   // (the host calls it while deactivated)
{
    if (config_id > 1)
        return false;
    self(p)->mono_outs = config_id == 1;
    return true;
}
const clap_plugin_audio_ports_config_t audio_ports_config = {apc_count, apc_get, apc_select};

// ---- note ports: one in

uint32_t np_count(const clap_plugin_t *, bool) { return 1; }
bool np_get(const clap_plugin_t *, uint32_t index, bool is_input, clap_note_port_info_t *info)
{
    if (index != 0)
        return false;
    info->id = is_input ? 0 : 1;
    info->supported_dialects =
        is_input ? CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI | CLAP_NOTE_DIALECT_MIDI_MPE : CLAP_NOTE_DIALECT_MIDI;
    info->preferred_dialect = CLAP_NOTE_DIALECT_MIDI;
    std::strncpy(info->name, is_input ? "MIDI in" : "MIDI out", sizeof(info->name));
    return true;
}
const clap_plugin_note_ports_t note_ports = {np_count, np_get};

// ---- state: the project as a .tsp record (tracks 1..4 in the parts an FM-1 reads, tracks 5..8 in its XTRK part,
// project_tsp.c), then the device's MIDI setup (ROUT, DRUM's channel, NOTES OUT, TUNE, MIDI LEARN's bindings:
// tess_core_setup_save, never in the .tsp) as its bytes, their count and "TGLO", then MASTER (the device's, not the project's) as "TMST" and 2
// bytes, then while LISTEN is on or its SPLIT moved "TLSN", its channel and SPLIT (1 byte each; a plugin build before
// LISTEN cannot open such a state, one with LISTEN off at SPLIT 48 is as before). A state of a plugin build before XTRK may also hold "TX58" (tracks 5..8's settings by central ID: the count and the tag), read as before; none
// is written now (XTRK holds them, with the steps, voices and generators).

constexpr uint32_t TX58_ENTRY = 7;   // track, pid (2 bytes), value (4 bytes), little-endian
uint32_t tx58_get(const uint8_t *b, int n)
{
    uint32_t v = 0;
    for (int k = 0; k < n; k++) v |= (uint32_t)b[k] << (8 * k);
    return v;
}
// (the core locked) an older state's TX58, after its project loaded: tracks 5..8's settings back. Twice: a setting can
// move another (an ENGINE its sound's), and the second pass puts back what the first one's later moved
void tx58_load(Tessera *t, const uint8_t *b, uint32_t n)
{
    for (int pass = 0; pass < 2; pass++)
        for (uint32_t i = 0; i < n; i++)
        {
            const uint8_t *e = b + i * TX58_ENTRY;
            uint32_t trk = e[0], pid = tx58_get(e + 1, 2);
            int32_t v = (int32_t)tx58_get(e + 3, 4);
            if (trk >= 4 && trk < NTRACKS && (pass == 0 || t->core->param_get(pid, trk) != v))
                t->core->param_set(pid, trk, v);
        }
}

static const uint32_t LOCKS_MAX = 64;   // (tess_core.c LK_MAX)

bool st_save(const clap_plugin_t *p, const clap_ostream_t *s)
{
    auto *t = self(p);
    const bool embed = t->embed_on();   // (EMBED IN DAW PROJECT: on unless set off; SAMPLES in the menu)
    std::vector<uint8_t> b(t->core->tsp_max());
    uint32_t len;
    {
        std::lock_guard<std::mutex> g(t->core_lock);
        len = t->core->save(b.data(), (uint32_t)b.size());
        if (len)
        {
            uint8_t setup[TESS_SETUP_MAX];
            uint32_t ns = t->core->setup_save(setup, sizeof setup);
            b.resize(len);
            if (ns)
            {
                b.insert(b.end(), setup, setup + ns);
                const uint8_t tag[5] = {(uint8_t)ns, 'T', 'G', 'L', 'O'};
                b.insert(b.end(), tag, tag + 5);
                len += ns + 5;
            }
            uint32_t m = (uint32_t)t->master;
            const uint8_t tail[6] = {'T', 'M', 'S', 'T', (uint8_t)m, (uint8_t)(m >> 8)};
            b.insert(b.begin() + len, tail, tail + 6);
            len += 6;
            int lc = t->listen_ch.load(), lsp = t->listen_split.load();
            if (lc || lsp != Listen::SPLIT)   // (LISTEN on or SPLIT moved: last; else the state is as before LISTEN)
            {
                const uint8_t ls[6] = {'T', 'L', 'S', 'N', (uint8_t)lc, (uint8_t)lsp};
                b.insert(b.begin() + len, ls, ls + 6);
                len += 6;
            }
            uint8_t lk[LOCKS_MAX * 3];   // (LOCKed values, Cosmati audit G6: after it all, only when there are any)
            uint32_t nl = t->core->locks(lk, sizeof lk);
            if (nl)
            {
                const uint8_t tag[6] = {(uint8_t)nl, (uint8_t)(nl >> 8), 'T', 'L', 'C', 'K'};
                b.insert(b.begin() + len, lk, lk + nl);
                b.insert(b.begin() + len + nl, tag, tag + 6);
                len += nl + 6;
            }
            std::vector<uint8_t> ab = t->snaps_state();   // (A / B, Cosmati audit G7: after it all, only once stored)
            if (!ab.empty())
            {
                uint32_t n = (uint32_t)ab.size();
                const uint8_t tag[8] = {(uint8_t)n, (uint8_t)(n >> 8), (uint8_t)(n >> 16), (uint8_t)(n >> 24), 'T', 'S', 'N', 'P'};
                b.insert(b.begin() + len, ab.begin(), ab.end());
                b.insert(b.begin() + len + n, tag, tag + 8);
                len += n + 8;
            }
            if (embed)   // (samples 2b: the pads' audio, last, when there is any and it fits EMBED_MAX)
            {
                std::vector<samples::Embedded> pe;
                for (int tr = 0; tr < 8; tr++)
                    for (int l = 0; l < samples::LANES; l++)
                        for (int ly = 0; ly < TESS_PAD_LAYERS; ly++)   // (samples 6: every layer's audio)
                            if (t->held(tr, l, ly) && t->core->pad_layer_ref((uint32_t)tr, (uint32_t)l, (uint32_t)ly, nullptr, 0, nullptr, nullptr))
                                pe.push_back({tr, l, t->core->rate(), t->held(tr, l, ly), ly});
                std::vector<uint8_t> sm = samples::pack_embedded(pe, samples::EMBED_MAX);
                if (!pe.empty() && sm.empty())
                    t->toast("SAMPLES OVER 32 MB: THE DAW PROJECT KEEPS THEIR PATHS ONLY");
                if (!sm.empty())
                {
                    uint32_t n = (uint32_t)sm.size();
                    const uint8_t tag[8] = {(uint8_t)n, (uint8_t)(n >> 8), (uint8_t)(n >> 16), (uint8_t)(n >> 24), 'T', 'S', 'M', 'P'};
                    b.insert(b.begin() + len, sm.begin(), sm.end());
                    b.insert(b.begin() + len + n, tag, tag + 8);
                    len += n + 8;
                }
            }
        }
    }
    if (!len)
        return false;
    for (uint32_t o = 0; o < len;)
    {
        int64_t w = s->write(s, b.data() + o, len - o);
        if (w <= 0)
            return false;
        o += (uint32_t)w;
    }
    return true;
}

bool st_load(const clap_plugin_t *p, const clap_istream_t *s)
{
    auto *t = self(p);
    const uint32_t ab_max = 2 * (t->core->tsp_max() + 8 + 5 * t->core->param_count() * t->core->tracks()) + 2 + 8;
    std::vector<uint8_t> b(t->core->tsp_max() + 6 + 6 + 260 + 8 + TX58_ENTRY * (uint32_t)t->params.size() +
                           LOCKS_MAX * 3 + 6 + ab_max);
    uint32_t len = 0;
    const size_t most = b.size() + samples::EMBED_MAX + 8;   // (samples 2b: the pads' audio past it all)
    for (;;)
    {
        if (len == b.size() && b.size() >= most)
            return false;   // larger than any record
        if (len == b.size())
            b.resize(std::min(most, b.size() * 2));
        int64_t got = s->read(s, b.data() + len, b.size() - len);
        if (got < 0)
            return false;
        if (got == 0)
            break;
        len += (uint32_t)got;
    }
    bool ok;
    {
        std::lock_guard<std::mutex> g(t->core_lock);
        for (auto &row : t->embedded)   // (samples 2b: the pads' audio, the very last part when there is any)
            for (auto &pad : row)
                for (auto &d : pad) d.reset();
        if (len >= 8 && !std::memcmp(&b[len - 4], "TSMP", 4))
        {
            uint32_t n = b[len - 8] | (uint32_t)b[len - 7] << 8 | (uint32_t)b[len - 6] << 16 | (uint32_t)b[len - 5] << 24;
            std::vector<samples::Embedded> pe;
            if ((uint64_t)n + 8 > len || !samples::unpack_embedded(b.data() + len - 8 - n, n, pe))
                return false;   // (not a state this build wrote)
            for (const samples::Embedded &e : pe)
                if (e.rate == t->core->rate()) t->embedded[e.track][e.lane][e.layer] = e.data;
            len -= n + 8;
        }
        bool ab = false;   // (A / B: the last part, once stored)
        if (len >= 8 && !std::memcmp(&b[len - 4], "TSNP", 4))
        {
            uint32_t n = b[len - 8] | (uint32_t)b[len - 7] << 8 | (uint32_t)b[len - 6] << 16 | (uint32_t)b[len - 5] << 24;
            if ((uint64_t)n + 8 > len || !t->snaps_load(b.data() + len - 8 - n, n))
                return false;   // (not a state this build wrote)
            len -= n + 8;
            ab = true;
        }
        if (!ab)
        {
            std::lock_guard<std::mutex> sl(t->snap_lock);
            t->snaps[0] = {}, t->snaps[1] = {}, t->snap_active = t->snap_morph = -1;
        }
        uint32_t nl = 0;   // (LOCKs: the last part, when there are any)
        if (len >= 6 && !std::memcmp(&b[len - 4], "TLCK", 4))
        {
            nl = b[len - 6] | (uint32_t)b[len - 5] << 8;
            if (nl + 6u > len || nl > LOCKS_MAX * 3u)
                return false;   // (not a state this build wrote)
            len -= nl + 6;
        }
        t->core->locks_load(nl ? b.data() + len : nullptr, nl);
        int lc = 0, lsp = Listen::SPLIT;
        if (len >= 6 && !std::memcmp(&b[len - 6], "TLSN", 4) && b[len - 2] <= 16 && Listen::split_ok(b[len - 1]))
            lc = b[len - 2], lsp = b[len - 1], len -= 6;
        t->listen_ch.store(lc);
        t->listen_split.store(lsp);
        if (len >= 6 && !std::memcmp(&b[len - 6], "TMST", 4))
        {
            len -= 6;
            uint32_t m = b[len + 4] | (uint32_t)b[len + 5] << 8;
            t->master_set((int32_t)m);
            t->param_now[PARAM_MASTER] = t->master;
        }
        const uint8_t *setup = nullptr;
        uint32_t ns = 0;
        if (len >= 5 && !std::memcmp(&b[len - 4], "TGLO", 4))
        {
            ns = b[len - 5];
            if (ns + 5u > len)
                return false;   // (not a state this build wrote)
            len -= ns + 5;
            setup = b.data() + len;
        }
        const uint8_t *x58 = nullptr;
        uint32_t n58 = 0;
        if (len >= 8 && !std::memcmp(&b[len - 4], "TX58", 4))
        {
            n58 = tx58_get(&b[len - 8], 4);
            if ((uint64_t)n58 * TX58_ENTRY + 8 > len)
                return false;   // (not a state this build wrote)
            len -= 8 + n58 * TX58_ENTRY;
            x58 = b.data() + len;
        }
        ok = t->core->load(b.data(), len) == 0;
        if (ok)
            t->gen_before = false;   // (GENERATE: what plays is the DAW's state, not BEFORE)
        if (ok && setup)
            t->core->setup_load(setup, ns);   // (a state from before TGLO keeps the setup this instance has)
        if (ok && x58)
            tx58_load(t, x58, n58);
        t->params_refresh();
    }
    auto *hp = static_cast<const clap_host_params_t *>(t->host->get_extension(t->host, CLAP_EXT_PARAMS));
    if (hp && hp->rescan)
        hp->rescan(t->host, CLAP_PARAM_RESCAN_VALUES);   // (the project's settings: the host reads them again)
    if (ok)
    {
        t->mark_clean();   // (the standalone's last session put back, or the DAW's: what is saved where it came from)
        t->toast("SONG PUT BACK BY THE DAW");   // (its undo or redo; a song opening has no window to show it)
        t->relink_pads();   // (samples 2a/2b: the pads' audio, from the state or the files; on the main thread here)
    }
    return ok;
}
const clap_plugin_state_t state = {st_save, st_load};

// ---- preset-load: a preset picked in the DAW's browser (presets.cpp: a demo, or a .tsp of the user's), loaded as OPEN
// loads a project; the host told it loaded (its browser shows it), or why not
bool pl_from_location(const clap_plugin_t *p, uint32_t kind, const char *location, const char *load_key)
{
    auto *t = self(p);
    auto *hpl = static_cast<const clap_host_preset_load_t *>(t->host->get_extension(t->host, CLAP_EXT_PRESET_LOAD));
    if (!hpl) hpl = static_cast<const clap_host_preset_load_t *>(t->host->get_extension(t->host, CLAP_EXT_PRESET_LOAD_COMPAT));
    std::vector<uint8_t> rec;
    std::string err;
    uint32_t r = 1;
    if (presets::record(kind, location, load_key, rec, err))
    {
        {
            std::lock_guard<std::mutex> g(t->core_lock);
            t->kit_from = kind == CLAP_PRESET_DISCOVERY_LOCATION_FILE && location ? samples::kit_dir(location) : "";
            r = t->core->load(rec.data(), (uint32_t)rec.size());
        }
        if (r) err = "A PROJECT THIS VERSION CANNOT READ";
    }
    if (r)
    {
        if (hpl && hpl->on_error) hpl->on_error(t->host, kind, location, load_key, 0, err.c_str());
        return false;
    }
    t->gen_before = false;
    t->changed_by_file("PRESET");   // (the DAW's undo: the preset loaded as one step)
    t->mark_clean();
    std::string name;   // (the toast: a demo's name, or the file's)
    if (location) name = std::filesystem::u8path(location).stem().u8string();
    else for (size_t i = 0; i < presets::demo_count(); i++)
        if (load_key && !std::strcmp(load_key, presets::demo_key(i))) name = presets::demo_name(i);
    t->toast(name.empty() ? "PRESET LOADED" : "LOADED " + name);
    if (hpl && hpl->loaded) hpl->loaded(t->host, kind, location, load_key);
    return true;
}
const clap_plugin_preset_load_t preset_load_ext = {pl_from_location};

// ---- latency: the resampler plays half its kernel behind (resample.h: 32 core frames, ~0.7 ms; none at 44.1 kHz)
uint32_t lat_get(const clap_plugin_t *p) { return self(p)->rs.delay_host(); }
const clap_plugin_latency_t latency_ext = {lat_get};

// ---- the parameters' extension

uint32_t pr_count(const clap_plugin_t *p) { return (uint32_t)self(p)->params.size(); }
bool pr_info(const clap_plugin_t *p, uint32_t i, clap_param_info_t *info)
{
    auto *t = self(p);
    if (i >= t->params.size())
        return false;
    const Param &q = t->params[i];
    std::memset(info, 0, sizeof *info);
    info->id = q.id;
    info->flags = CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_IS_STEPPED;
    std::snprintf(info->name, sizeof info->name, "%s", q.name);
    std::snprintf(info->module, sizeof info->module, "%s", q.module);
    info->min_value = q.min;
    info->max_value = q.max;
    info->default_value = q.def;
    return true;
}
bool pr_value(const clap_plugin_t *p, clap_id id, double *v)
{
    auto *t = self(p);
    int i = t->param_index(id);
    if (i < 0)
        return false;
    *v = t->param_now[i];
    return true;
}
// (on the host's main thread, often: not locked, so the audio never waits for a display. The text reads the core's
// tables and the track's engine, as the FM-1's screen would)
bool pr_to_text(const clap_plugin_t *p, clap_id id, double v, char *out, uint32_t size)
{
    auto *t = self(p);
    int i = t->param_index(id);
    if (i < 0 || !size)
        return false;
    int32_t x = (int32_t)std::lround(v);
    if (i == PARAM_MASTER)
        std::snprintf(out, size, "%d %%", (int)std::lround(v * 100 / 1023));
    else if (i < PARAM_LEGACY || !t->core->param_text(t->params[i].pid, t->params[i].track, x, out, size))
        std::snprintf(out, size, "%d", (int)x);
    return true;
}
bool pr_from_text(const clap_plugin_t *p, clap_id id, const char *text, double *v)
{
    auto *t = self(p);
    int i = t->param_index(id);
    if (i < 0)
        return false;
    const Param &q = t->params[i];
    if (i >= PARAM_LEGACY)   // a name or a value as shown ("SAW", "1/16", "42%"), any case
        for (int32_t x = q.min; x <= q.max; x++)
        {
            char s[48];
            if (t->core->param_text(q.pid, q.track, x, s, sizeof s) && !strcasecmp_ascii(s, text))
            {
                *v = x;
                return true;
            }
        }
    char *end = nullptr;
    double x = std::strtod(text, &end);
    if (end == text)
        return false;
    *v = i == PARAM_MASTER ? x * 1023 / 100 : x;
    return true;
}
void pr_flush(const clap_plugin_t *p, const clap_input_events_t *in, const clap_output_events_t *out)
{
    auto *t = self(p);
    std::lock_guard<std::mutex> g(t->core_lock);   // (not processing: the main thread, or the audio thread between blocks)
    uint32_t n = in ? in->size(in) : 0;
    bool any = false;
    for (uint32_t i = 0; i < n; i++)
    {
        const clap_event_header_t *h = in->get(in, i);
        if (h->space_id == CLAP_CORE_EVENT_SPACE_ID && h->type == CLAP_EVENT_PARAM_VALUE)
            t->param_in(reinterpret_cast<const clap_event_param_value_t *>(h)), any = true;
    }
    t->params_out(out, 0, any);
}
const clap_plugin_params_t params_ext = {pr_count, pr_info, pr_value, pr_to_text, pr_from_text, pr_flush};

// ---- the window

bool gui_is_api_supported(const clap_plugin_t *, const char *api, bool is_floating)
{
    return !is_floating && Gui::api() && !std::strcmp(api, Gui::api());
}
bool gui_get_preferred_api(const clap_plugin_t *, const char **api, bool *is_floating)
{
    if (!Gui::api()) return false;
    *api = Gui::api();
    *is_floating = false;
    return true;
}
bool gui_create(const clap_plugin_t *p, const char *api, bool is_floating)
{
    auto *t = self(p);
    if (!gui_is_api_supported(p, api, is_floating) || t->gui)
        return false;
    int sw = Gui::screen_width();
    t->size_room = sw > 0 ? sw - Tessera::EXPANDED_ROOM : 0;
    if (projfile::setting_get("mode").empty())   // no MODE picked yet: EXPANDED if the screen has room for it
        t->mode_default(sw);
    t->gui = Gui::make(t->host, t);
    if (t->gui)
        t->gui->set_scale(t->size_pct());
    return t->gui != nullptr;
}
void gui_destroy(const clap_plugin_t *p) { self(p)->gui.reset(); }
// the window's size: the panel at SIZE % (gui.h). A host's scale (Windows, X11: the screen's DPI) is the size until
// SIZE is picked; a host that lets its frame be dragged gets any size in the mode's range, at the panel's aspect
bool gui_set_scale(const clap_plugin_t *p, double scale)
{
    auto *t = self(p);
    int pct = scale > 0 ? (int)(scale * 100 + 0.5) : 100;
    bool was = t->size_pct() == Panel::size_fit(pct, t->win_expanded());
    t->size_host = pct;
    if (projfile::setting_get("mode").empty())   // (no MODE picked: EXPANDED only if it still fits at this scale)
    {
        bool wide = t->win_expanded(), tall = t->win_tall();
        t->mode_default(Gui::screen_width());
        if ((wide != t->win_expanded() || tall != t->win_tall()) && t->gui)
            t->resize_window();
    }
    if (!was && t->gui && !t->size_user)
        t->gui->set_scale(t->size_pct());
    return true;
}
bool gui_get_size(const clap_plugin_t *p, uint32_t *w, uint32_t *h)
{
    auto *t = self(p);
    int pct = t->size_pct();
    *w = (uint32_t)(t->win_w() * pct / 100);
    *h = (uint32_t)(t->win_h() * pct / 100);
    return true;
}
bool gui_can_resize(const clap_plugin_t *) { return true; }
bool gui_get_resize_hints(const clap_plugin_t *p, clap_gui_resize_hints_t *h)
{
    h->can_resize_horizontally = h->can_resize_vertically = true;
    h->preserve_aspect_ratio = true;
    h->aspect_ratio_width = (uint32_t)self(p)->win_w();
    h->aspect_ratio_height = (uint32_t)self(p)->win_h();
    return true;
}
// the SIZE (whole %, in the mode's range) whose width is nearest w
int size_nearest(const Tessera *t, uint32_t w)
{
    return Panel::size_fit(((int)w * 100 + t->win_w() / 2) / t->win_w(), t->win_expanded());
}
bool gui_adjust_size(const clap_plugin_t *p, uint32_t *w, uint32_t *h)
{
    auto *t = self(p);
    int pct = size_nearest(t, *w);
    *w = (uint32_t)(t->win_w() * pct / 100);
    *h = (uint32_t)(t->win_h() * pct / 100);
    return true;
}
bool gui_set_size(const clap_plugin_t *p, uint32_t w, uint32_t h)
{
    auto *t = self(p);
    int pct = size_nearest(t, w);
    if (w == (uint32_t)(t->win_w() * pct / 100) && h == (uint32_t)(t->win_h() * pct / 100))
        return t->size_set(pct);
    return false;
}
bool gui_set_parent(const clap_plugin_t *p, const clap_window_t *w)
{
    auto *t = self(p);
    return t->gui && t->gui->set_parent(w);
}
bool gui_set_transient(const clap_plugin_t *, const clap_window_t *) { return false; }
void gui_suggest_title(const clap_plugin_t *, const char *) {}
bool gui_show(const clap_plugin_t *p)
{
    auto *t = self(p);
    return t->gui && t->gui->show();
}
bool gui_hide(const clap_plugin_t *p)
{
    auto *t = self(p);
    return t->gui && t->gui->hide();
}
const clap_plugin_gui_t gui_ext = {gui_is_api_supported, gui_get_preferred_api, gui_create, gui_destroy,
                                   gui_set_scale, gui_get_size, gui_can_resize, gui_get_resize_hints,
                                   gui_adjust_size, gui_set_size, gui_set_parent, gui_set_transient,
                                   gui_suggest_title, gui_show, gui_hide};

void timer_tick(const clap_plugin_t *p, clap_id)   // (X11: the host's timer drives the window)
{
    auto *t = self(p);
    if (t->gui)
        t->gui->tick();
}
const clap_plugin_timer_support_t timer_ext = {timer_tick};

// ---- the standalone app's quit (clap_wrapper_standalone.patch asks before its window closes or the app quits; no DAW
// asks: there the DAW keeps the project). Unsaved changes: SAVE (the save dialog; quits once saved), DON'T SAVE, or
// CANCEL (Gui::ask_save_on_quit, the system's own box). Asked once: a yes holds for the rest of the quit
bool sq_unsaved(const clap_plugin_t *p) { return self(p)->unsaved(); }
bool sq_may_quit(const clap_plugin_t *p)
{
    auto *t = self(p);
    if (t->quit_ok || !t->unsaved())
        return t->quit_ok = true;
    std::string name;
    projfile::tsp_name(record_of(t), name);
    int a = Gui::ask_save_on_quit(name);
    if (a == Gui::QUIT_CANCEL)
        return false;
    if (a == Gui::QUIT_SAVE)
    {
        std::string path;
        if (!Gui::save_dialog(t->file_name(), path))
            return false;   // (the save dialog cancelled: stay)
        std::string said = t->save_file(path);
        if (said.rfind("SAVED", 0) != 0)
        {
            Gui::tell(said);   // (CANNOT WRITE THAT FILE ..: stay, the music still unsaved)
            return false;
        }
    }
    return t->quit_ok = true;
}
const tessera_standalone_quit_t quit_ext = {sq_may_quit, sq_unsaved};

const void *p_get_extension(const clap_plugin_t *, const char *id)
{
    if (!std::strcmp(id, CLAP_EXT_PARAMS)) return &params_ext;
    if (!std::strcmp(id, CLAP_EXT_GUI)) return Gui::api() ? &gui_ext : nullptr;
    if (!std::strcmp(id, CLAP_EXT_TIMER_SUPPORT)) return &timer_ext;
    if (!std::strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &audio_ports;
    if (!std::strcmp(id, CLAP_EXT_AUDIO_PORTS_CONFIG)) return &audio_ports_config;
    if (!std::strcmp(id, CLAP_EXT_NOTE_PORTS)) return &note_ports;
    if (!std::strcmp(id, CLAP_EXT_STATE)) return &state;
    if (!std::strcmp(id, CLAP_EXT_PRESET_LOAD) || !std::strcmp(id, CLAP_EXT_PRESET_LOAD_COMPAT)) return &preset_load_ext;
    if (!std::strcmp(id, CLAP_EXT_LATENCY)) return &latency_ext;
    if (!std::strcmp(id, TESSERA_STANDALONE_QUIT)) return &quit_ext;
    if (!std::strcmp(id, CLAP_EXT_REMOTE_CONTROLS) || !std::strcmp(id, CLAP_EXT_REMOTE_CONTROLS_COMPAT))
        return &remote_controls_ext;
    return nullptr;
}

// a setting's values read differently now (a track's engine, an FX type, the scale): the host's lists and lanes
// show the new names ("CUTOFF 2.1kHz", not "ENGINE 1 54")
// G15: the tracks' labels now (the audio thread, with the view); any changed: handed on, the host's thread told
void Tessera::labels_check()
{
    label_views = 0;
    bool changed = false;
    const uint32_t n = core->tracks() < 8 ? core->tracks() : 8;
    for (uint32_t k = 0; k < n && k < NSTEMS; k++)
    {
        char b[CLAP_NAME_SIZE];
        core->track_label(k, b, sizeof b);
        if (std::strcmp(b, label_seen[k]))
            std::memcpy(label_seen[k], b, sizeof b), changed = true;
    }
    if (!changed)
        return;
    std::unique_lock<std::mutex> g(label_lock, std::try_to_lock);
    if (!g.owns_lock())
    {
        label_seen[0][0] = 0;   // (busy: tried again in a second)
        return;
    }
    std::memcpy(port_label, label_seen, sizeof port_label);
    if (!labels_renamed.exchange(true) && host->request_callback)
        host->request_callback(host);   // (p_on_main_thread)
}

void p_on_main_thread(const clap_plugin_t *p)
{
    auto *t = self(p);
    if (t->labels_renamed.exchange(false))   // (G15: the track outputs' names changed: the host reads them again)
    {
        auto *hap = static_cast<const clap_host_audio_ports_t *>(t->host->get_extension(t->host, CLAP_EXT_AUDIO_PORTS));
        if (hap && hap->rescan && (!hap->is_rescan_flag_supported ||
                                   hap->is_rescan_flag_supported(t->host, CLAP_AUDIO_PORTS_RESCAN_NAMES)))
            hap->rescan(t->host, CLAP_AUDIO_PORTS_RESCAN_NAMES);
    }
    if (t->setup_changed.exchange(false))   // (MIDI LEARN: saved with the song, and no parameter of the host's)
    {
        auto *hs = static_cast<const clap_host_state_t *>(t->host->get_extension(t->host, CLAP_EXT_STATE));
        if (hs && hs->mark_dirty)
            hs->mark_dirty(t->host);
    }
    if (t->pads_relink.exchange(false))   // (samples 2a: a loaded project's pads, their files found again)
        t->relink_pads();
    if (uint64_t g = t->listen_gen.exchange(0))   // (a note under SPLIT on the LISTEN channel: GENERATE)
    {
        std::string said = t->gen_seed((uint32_t)g, (int)(g >> 32) - 1);
        int st = t->gen_style;
        t->toast(!said.empty() && said != "HOLD GENERATE FOR BEFORE" ? said
                 : st >= 0 && st < (int)t->core->gen_styles() ? std::string("LISTEN: ") + t->core->gen_style((uint32_t)st)
                                                               : std::string("LISTEN: GENERATED"));
    }
    if (t->rc_changed.exchange(false))   // (the shown page changed: the host's controller knobs follow it)
    {
        auto *hrc = static_cast<const clap_host_remote_controls_t *>(t->host->get_extension(t->host, CLAP_EXT_REMOTE_CONTROLS));
        if (!hrc) hrc = static_cast<const clap_host_remote_controls_t *>(t->host->get_extension(t->host, CLAP_EXT_REMOTE_CONTROLS_COMPAT));
        if (hrc)
        {
            clap_id page;
            {
                std::lock_guard<std::mutex> g(t->rc_lock);
                page = t->rc_page.page_id;
            }
            if (hrc->changed) hrc->changed(t->host);
            if (hrc->suggest_page) hrc->suggest_page(t->host, page);
        }
    }
    if (!t->text_stale.exchange(false))
        return;
    auto *hp = static_cast<const clap_host_params_t *>(t->host->get_extension(t->host, CLAP_EXT_PARAMS));
    if (hp && hp->rescan)
        hp->rescan(t->host, CLAP_PARAM_RESCAN_TEXT);
}

// ---- factory

const char *features[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER,
                          CLAP_PLUGIN_FEATURE_STEREO, nullptr};
#ifndef TESS_VERSION_STR
#define TESS_VERSION_STR "0.0.1"   // (CMakeLists.txt's TESS_VERSION)
#endif
const clap_plugin_descriptor_t desc = {
    CLAP_VERSION_INIT,
    TESS_PLUGIN_ID,   // (the id stays tessera's: songs saved with the beta still find it)
    "Cosmati",         // (Tessera as a plugin; the firmware keeps its name)
    "Rastapopolix",
    "https://github.com/Rastapopolix/tessera",
    "",
    "https://github.com/Rastapopolix/tessera",
    TESS_VERSION_STR,
    "Tessera's generative sequencer and voices as a plugin",
    features,
};

uint32_t f_count(const clap_plugin_factory_t *) { return 1; }
const clap_plugin_descriptor_t *f_desc(const clap_plugin_factory_t *, uint32_t i) { return i == 0 ? &desc : nullptr; }
const clap_plugin_t *f_create(const clap_plugin_factory_t *, const clap_host_t *host, const char *id)
{
    if (!clap_version_is_compatible(host->clap_version) || std::strcmp(id, desc.id))
        return nullptr;
    uint32_t copy = 0;
    {
        std::lock_guard<std::mutex> c(copies_lock);   // a free copy of the core, or none: refused
        while (copy < tess_copy_count() && copy_used[copy])
            copy++;
        if (copy >= tess_copy_count())
            return nullptr;
        copy_used[copy] = true;
    }
    auto *t = new Tessera();
    t->host = host;
    t->copy = copy;
    t->core = tess_copy(copy);
    t->plugin.desc = &desc;
    t->plugin.plugin_data = t;
    t->plugin.init = p_init;
    t->plugin.destroy = p_destroy;
    t->plugin.activate = p_activate;
    t->plugin.deactivate = p_deactivate;
    t->plugin.start_processing = p_start_processing;
    t->plugin.stop_processing = p_stop_processing;
    t->plugin.reset = p_reset;
    t->plugin.process = p_process;
    t->plugin.get_extension = p_get_extension;
    t->plugin.on_main_thread = p_on_main_thread;
    return &t->plugin;
}
const clap_plugin_factory_t factory = {f_count, f_desc, f_create};
}   // namespace

bool tessera_entry_init(const char *) { return true; }
void tessera_entry_deinit(void) {}
const void *tessera_entry_get_factory(const char *id)
{
    if (!std::strcmp(id, CLAP_PLUGIN_FACTORY_ID))
        return &factory;
    if (!std::strcmp(id, CLAP_PRESET_DISCOVERY_FACTORY_ID) || !std::strcmp(id, CLAP_PRESET_DISCOVERY_FACTORY_ID_COMPAT))
        return presets::factory();   // (the DAW's preset browser: presets.cpp)
    return nullptr;
}

