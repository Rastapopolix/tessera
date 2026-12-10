/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* Online Cosmati's audio half, in the page's AudioWorklet (worklet.js): the core, built with the plugin's options
 * (platform/plugin/core_defs.txt: 8 tracks, SID, SID KIT, PLAITS ..), as two private copies (core_copies.h: one plays,
 * the other is SAVE FOR FM-1's spare), and the plugin instance's side of its window (tessera_clap.cpp: the window's
 * input applied between blocks, the view made ~30 times a second, the project files, GENERATE, A / B, TRACK, the cards)
 * for the panel on the page's thread (gui_web.cpp). The two talk in wire.h's messages; worklet.js carries them.
 * Everything here runs on the audio thread, between render quanta: no locks. */
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>

#include "core_copies.h"
#include "fm1save.h"
#include "midifile.h"
#include "panel.h"
#include "projfile.h"
#include "wire_panel.h"
#include "plugin_demos.h"

#define EXPORT extern "C" __attribute__((used, visibility("default")))

namespace
{
const tess_core_vt *core;                       // the one that plays (copy 0)
float out_l[1024], out_r[1024];
std::vector<uint8_t> inbox(TESS_TRACKS_W * TESS_TRACKS_H * 2 + (1u << 20));   // (the largest: a file opened)
std::vector<uint8_t> outbox;                    // messages, each a u32 length then its bytes
uint32_t win_buttons = 0, win_keys = 0, fm1_buttons = 0, fm1_keys = 0;   // (the panel's, an FM-1's on USB)
bool tracks_on = false;
uint32_t frames_to_view = 0;
tess_view_t view{}, view_sent{};
bool view_any = false;
tess_tracks_t tracks{}, tracks_sent{};
uint32_t rate = 44100;
uint32_t midi_in_count = 0;

void send(const wire::Out &o)
{
    uint32_t n = (uint32_t)o.b.size();
    for (int k = 0; k < 4; k++) outbox.push_back((uint8_t)(n >> (8 * k)));
    outbox.insert(outbox.end(), o.b.begin(), o.b.end());
}
void toast(const std::string &s)
{
    if (!s.empty()) send(wire::Out(wire::R_TOAST).str(s));
}

std::vector<uint8_t> record()
{
    std::vector<uint8_t> b(core->tsp_max());
    b.resize(core->save(b.data(), (uint32_t)b.size()));
    return b;
}

// ---- GENERATE (tessera_clap.cpp's): the pieces made, the seed's wheel
struct Piece { int style, variation; uint32_t seed; };
std::vector<Piece> gen_made;
int gen_at = -1, gen_style = 0, gen_variation = 100;
bool gen_before = false;
uint32_t rng_state = 0x9E3779B9u;
uint32_t rng()
{
    rng_state ^= rng_state << 13, rng_state ^= rng_state >> 17, rng_state ^= rng_state << 5;
    return rng_state;
}
std::string gen_make(const Piece &pc)
{
    if (core->generate((uint32_t)pc.style, pc.seed, (uint32_t)pc.variation, 0u))
        return "COULD NOT GENERATE";
    gen_before = false;
    return "";
}
std::string gen_do(const Panel::GenRequest &r)
{
    int n = (int)core->gen_styles();
    gen_style = r.style < 0 || r.style >= n ? 0 : r.style;
    gen_variation = r.variation < 0 ? 0 : r.variation > 100 ? 100 : r.variation;
    if (r.what == Panel::GEN_MAKE)
    {
        uint32_t seed = 0;
        while (!seed) seed = rng();
        Piece pc{gen_style, gen_variation, seed};
        std::string said = gen_make(pc);
        if (!said.empty()) return said;
        gen_made.push_back(pc);
        if (gen_made.size() > 16) gen_made.erase(gen_made.begin());
        gen_at = (int)gen_made.size() - 1;
        return gen_made.size() == 1 ? "HOLD GENERATE FOR BEFORE" : "";
    }
    if (r.what == Panel::GEN_SWAP)
    {
        if (core->gen_swap()) return "NOTHING GENERATED YET";
        gen_before = !gen_before;
        return gen_before ? "BEFORE THE PIECE" : "THE PIECE AGAIN";
    }
    if (r.what == Panel::GEN_RECALL)
    {
        int to = gen_at + r.dir;
        if (gen_made.empty() || to < 0 || to >= (int)gen_made.size())
            return gen_made.empty() ? "NOTHING GENERATED YET" : r.dir < 0 ? "THE FIRST PIECE MADE" : "THE LAST PIECE MADE";
        std::string said = gen_make(gen_made[to]);
        if (!said.empty()) return said;
        gen_at = to, gen_style = gen_made[to].style, gen_variation = gen_made[to].variation;
        return "PIECE " + std::to_string(to + 1) + " OF " + std::to_string(gen_made.size());
    }
    return "";
}

// ---- A / B (tessera_clap.cpp's snap_*)
struct SnapPV { uint16_t pid; uint8_t trk; int16_t v; };
struct Snap { std::vector<uint8_t> tsp; std::vector<SnapPV> pv; };
Snap snaps[2];
int snap_active = -1, snap_morph = -1;
void snap_take(Snap &sn)
{
    sn.tsp = record();
    sn.pv.clear();
    uint32_t nt = core->tracks();
    for (uint32_t n = 0, cnt = core->param_count(); n < cnt; n++)
    {
        tess_param_t in;
        uint32_t pid = core->param_at(n, 0, &in);
        if (pid == 0xFFFF || !in.settable) continue;
        for (uint32_t tr = 0; tr < (in.per_track ? nt : 1u); tr++)
            sn.pv.push_back({(uint16_t)pid, (uint8_t)tr, (int16_t)core->param_get(pid, tr)});
    }
}
std::string snap_do(const Panel::SnapRequest &r)
{
    const int slot = r.slot;
    const char *nm = slot ? "B" : "A";
    if (slot < 0 || slot > 1) return "";
    if (r.what == Panel::SNAP_STORE)
    {
        snap_take(snaps[slot]);
        snap_active = slot, snap_morph = -1;
        return std::string("STORED IN ") + nm;
    }
    if (r.what == Panel::SNAP_CLICK)
    {
        if (snap_active >= 0 && snap_active != slot) snap_take(snaps[snap_active]);
        if (snaps[slot].tsp.empty())
        {
            snap_take(snaps[slot]);
            const char *from = snap_active == 0 ? "A" : snap_active == 1 ? "B" : "THE PROJECT";
            snap_active = slot, snap_morph = -1;
            return std::string(nm) + ": A COPY OF " + from;
        }
        if (core->load(snaps[slot].tsp.data(), (uint32_t)snaps[slot].tsp.size())) return std::string("COULD NOT RECALL ") + nm;
        snap_active = slot, snap_morph = -1, gen_before = false;
        return std::string(nm) + " RECALLED";
    }
    if (r.what == Panel::SNAP_MORPH)
    {
        const Snap &a = snaps[0], &b = snaps[1];
        if (a.pv.empty() || b.pv.empty()) return "MORPH: STORE A AND B FIRST";
        int x = r.value < 0 ? 0 : r.value > 100 ? 100 : r.value;
        for (size_t i = 0, j = 0; i < a.pv.size(); i++)
        {
            while (j < b.pv.size() && (b.pv[j].pid < a.pv[i].pid || (b.pv[j].pid == a.pv[i].pid && b.pv[j].trk < a.pv[i].trk))) j++;
            if (j >= b.pv.size() || b.pv[j].pid != a.pv[i].pid || b.pv[j].trk != a.pv[i].trk) continue;
            int32_t va = a.pv[i].v, vb = b.pv[j].v, v;
            if (va == vb) continue;
            char t[32] = {};
            core->param_text(a.pv[i].pid, a.pv[i].trk, va, t, sizeof t);
            bool number = (t[0] >= '0' && t[0] <= '9') || ((t[0] == '-' || t[0] == '+' || t[0] == '.') && t[1] >= '0' && t[1] <= '9');
            v = number ? va + (int32_t)std::lround((vb - va) * x / 100.0) : x >= 50 ? vb : va;
            if (v != core->param_get(a.pv[i].pid, a.pv[i].trk)) core->param_set(a.pv[i].pid, a.pv[i].trk, v);
        }
        snap_active = -1, snap_morph = x;
    }
    return "";
}

// ---- TRACK (tessera_clap.cpp's track_do, without the samples' undo)
std::vector<uint8_t> track_clip;
int track_clip_from = -1;
std::string track_do(int what, int track)
{
    char said[64];
    int n = (int)core->tracks();
    if (track < 0 || track >= n) return "";
    if (what == Panel::TR_RENAME)
    {
        core->track_rename((uint32_t)track);
        return "";
    }
    if (what == Panel::TR_COPY)
    {
        std::vector<uint8_t> b(core->tsp_max());
        uint32_t len = core->track_copy((uint32_t)track, b.data(), (uint32_t)b.size());
        if (!len) return "COULD NOT COPY THE TRACK";
        b.resize(len);
        track_clip.swap(b);
        track_clip_from = track;
        std::snprintf(said, sizeof said, "T%d COPIED", track + 1);
        return said;
    }
    if (what == Panel::TR_PASTE || what == Panel::TR_PASTE_SOUND)
    {
        bool sound = what == Panel::TR_PASTE_SOUND;
        if (track_clip.empty()) return "NOTHING COPIED YET (CTRL+C)";
        if (core->track_paste((uint32_t)track, sound ? TESS_PASTE_SOUND : TESS_PASTE_TRACK, track_clip.data(), (uint32_t)track_clip.size()))
            return "COULD NOT PASTE";
        std::snprintf(said, sizeof said, sound ? "T%d'S SOUND ON T%d" : "T%d PASTED ONTO T%d", track_clip_from + 1, track + 1);
        return said;
    }
    if (what == Panel::TR_UP || what == Panel::TR_DOWN)
    {
        int to = track + (what == Panel::TR_UP ? -1 : 1);
        if (to < 0 || to >= n) return "";
        if (core->track_swap((uint32_t)track, (uint32_t)to)) return "COULD NOT MOVE THE TRACK";
        std::snprintf(said, sizeof said, "T%d NOW T%d", track + 1, to + 1);
        return said;
    }
    if (what == Panel::TR_UNDO_SAMPLES) return "NO SAMPLES IN THE WEB VERSION YET";
    return "";
}

// ---- the project files
std::string open_bytes(const std::vector<uint8_t> &bytes)
{
    std::string name, err;
    if (bytes.size() >= 4 && !std::memcmp(bytes.data(), "TSP1", 4))
    {
        if (!projfile::tsp_name(bytes, name)) return "A DAMAGED PROJECT FILE";
        if (core->load(bytes.data(), (uint32_t)bytes.size())) return "A PROJECT THIS VERSION CANNOT READ";
        gen_before = false;
        return "OPENED " + (name.empty() ? std::string("THE PROJECT") : name);
    }
    projfile::Backup bk;
    if (!projfile::backup_read(std::string(bytes.begin(), bytes.end()), bk, err)) return "NOT A PROJECT: " + err;
    uint32_t slots = 0;
    for (uint32_t k = 0; k < 4; k++)
        if (!bk.slot[k].empty() && core->slot_put(k, bk.slot[k].data(), (uint32_t)bk.slot[k].size()) == 0) slots++;
    uint32_t r = core->load(bk.music.data(), (uint32_t)bk.music.size());
    projfile::tsp_name(bk.music, name);
    if (r) return "BACKUP: " + std::to_string(slots) + " SLOTS; ITS MUSIC THIS VERSION CANNOT READ";
    return "BACKUP: " + (name.empty() ? std::string("ITS MUSIC") : name) + ", " + std::to_string(slots) + " SLOTS";
}
void save(const int *pick)
{
    std::vector<uint8_t> b = record(), out;
    std::string name;
    if (b.empty() || !projfile::tsp_name(b, name))
    {
        toast("COULD NOT SAVE THE PROJECT");
        return;
    }
    std::string file = projfile::tsp_file_name(name);
    if (pick)   // SAVE FOR FM-1: on the spare copy, the project playing untouched
    {
        const tess_core_vt *c = tess_copy(1);
        c->boot();
        c->project_new();
        std::string err = fm1_record(c, b, pick, out);
        if (!err.empty())
        {
            toast(err);
            return;
        }
        b.swap(out);
        file = file.substr(0, file.size() - 4) + " FM-1.tsp";
    }
    send(wire::Out(wire::P_FILE).str(file).bytes(b));
}

// MIDI (the button under the keys): a .mid clip. Playing: the notes played since PLAY (as the plugin's clip, from MIDI
// OUT's stream); stopped: the project rendered from the top for 16 bars on the spare copy
midifile::Recorder clip;
bool clip_playing = false;
double clip_beat = 0;
void clip_take(uint32_t pkt, uint32_t frame)
{
    const uint8_t st = pkt >> 8 & 0xFFu;
    if ((st & 0xF0u) == 0xF0u || !core->playing()) return;
    const double pos = core->position(), bpm = core->bpm(), now = core->frames();
    clip.add(pos - (now - frame) / rate * bpm / 60.0, st, (uint8_t)(pkt >> 16 & 127), (uint8_t)(pkt >> 24 & 127));
}
void clip_block()
{
    const bool playing = core->playing() != 0;
    const double pos = core->position();
    if (playing && (!clip_playing || pos < clip_beat - 0.5)) clip.clear();
    clip_playing = playing, clip_beat = pos;
}
void export_midi(const std::string &stamp)
{
    std::string name;
    std::vector<uint8_t> tsp = record();
    projfile::tsp_name(tsp, name);
    std::vector<midifile::Ev> ev;
    double bpm = core->bpm();
    const bool playing = core->playing() != 0;
    uint32_t bars = 0;
    if (playing)
        ev = clip.take();
    else
    {
        bars = 16;
        const tess_core_vt *c = tess_copy(1);
        c->boot();
        c->project_new();
        std::string err = midifile::render(c, tsp, bars, ev, bpm);
        if (!err.empty())
        {
            toast(err);
            return;
        }
    }
    std::vector<uint8_t> f = midifile::smf(ev, bpm, name, bars);
    if (f.empty())
    {
        toast(playing ? "NO NOTES YET: PLAY, THEN MIDI" : "NO NOTES IN THE FIRST BARS");
        return;
    }
    send(wire::Out(wire::P_FILE).str(midifile::file_name(name, stamp)).bytes(f));
}

// what the page keeps in the browser: slots A..D when they change (a SAVE > PROJECT), the project now and then
uint32_t hash(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}
uint32_t slot_hash[4], session_hash;
uint32_t store_left = 0;
bool slots_known = false;
void store_check()
{
    static std::vector<uint8_t> buf;
    buf.resize(core->tsp_max());
    wire::Out o(wire::P_STORE);
    bool any = false;
    for (uint32_t k = 0; k < 4; k++)
    {
        uint32_t n = core->slot_get(k, buf.data(), (uint32_t)buf.size());
        uint32_t h = n ? hash(buf.data(), n) : 0;
        if (h != slot_hash[k]) any = true;
        slot_hash[k] = h;
    }
    if (any && slots_known)
    {
        o.str("slots");
        std::vector<uint8_t> all;
        for (uint32_t k = 0; k < 4; k++)
        {
            uint32_t n = core->slot_get(k, buf.data(), (uint32_t)buf.size());
            for (int b = 0; b < 4; b++) all.push_back((uint8_t)(n >> (8 * b)));
            all.insert(all.end(), buf.begin(), buf.begin() + n);
        }
        o.bytes(all);
        send(o);
    }
    slots_known = true;
    std::vector<uint8_t> rec = record();
    uint32_t h = hash(rec.data(), rec.size());
    if (h != session_hash)
    {
        session_hash = h;
        send(wire::Out(wire::P_STORE).str("session").bytes(rec));
    }
}

void send_state()
{
    wire::Out o(wire::R_STATE);
    o.i32(gen_style).i32(gen_variation).i32(gen_at).i32((int32_t)gen_made.size()).u32(gen_at >= 0 ? gen_made[gen_at].seed : 0u)
        .u8(gen_before);
    o.u8(!snaps[0].tsp.empty()).u8(!snaps[1].tsp.empty()).i32(snap_active).i32(snap_morph);
    o.u32(midi_in_count).u32(core->tracks()).u32(core->playing());
    send(o);
}

void handle(wire::In &in)
{
    using namespace wire;
    switch (in.kind())
    {
    case INPUT:
    {
        static PanelInput pi;
        if (!get_input(in, pi)) return;
        win_buttons = pi.buttons;
        core->key_words(pi.key_words ? 1 : pi.sections ? 2 : 0);
        win_keys = pi.keys;
        core->buttons(win_buttons | fm1_buttons | TESS_BTN_POINTER);
        core->keys(win_keys | fm1_keys);
        if (pi.master >= 0) core->master((uint32_t)(pi.master > 1023 ? 1023 : pi.master));
        if (pi.track >= 0) core->track_select((uint32_t)pi.track);
        if (pi.pattern >= 0) core->pattern((uint32_t)pi.pattern);
        for (int r = 0; r < TESS_NE; r++)
            if (pi.enc[r]) core->enc((uint32_t)r, pi.enc[r]);
        for (auto &a : pi.zones) core->zone_do(&a.z, a.action, a.n);
        for (auto &a : pi.tzones) core->tracks_do(&a.z, a.action, a.n);
        for (uint32_t ch : pi.text) core->text(ch);
        for (auto &a : pi.typed) core->zone_type(&a.z, a.text);
        if (pi.away) core->away();
        if (pi.hover_changed) core->hover(pi.hover.kind ? &pi.hover : nullptr);
        frames_to_view = 0;   // (the view at once: the click's answer)
        break;
    }
    case WORDS:
    {
        tess_zone_t z{};
        in.pod(z);
        std::vector<std::string> words;
        int cur = -1;
        if (!Panel::drop_words(*core, z, words, cur)) words.clear();
        Out o(R_WORDS);
        o.pod(z).i32(cur).u32((uint32_t)words.size());
        for (auto &w : words) o.str(w);
        send(o);
        break;
    }
    case PROPS_READ:
    {
        int track = in.i32();
        std::vector<Panel::PropRow> rows;
        Panel::props_read(*core, track, rows);
        Out o(R_PROPS);
        put_rows(o, rows);
        send(o);
        break;
    }
    case PROPS_APPLY:
    {
        int track = in.i32();
        std::vector<Panel::PropRow> rows = get_rows(in);
        if (Panel::props_apply(*core, track, rows) > 0) toast("T" + std::to_string(track + 1) + " CHANGED");
        break;
    }
    case PAD_READ:
    {
        int sx = in.i32(), sy = in.i32(), track = 0, pad = -1;
        std::vector<Panel::PropRow> rows;
        std::string title;
        if (!Panel::pad_props_read(*core, sx, sy, track, pad, rows, title)) rows.clear();
        Out o(R_PAD);
        o.i32(track).i32(pad).str(title);
        put_rows(o, rows);
        send(o);
        break;
    }
    case PAD_APPLY:
    {
        int track = in.i32(), pad = in.i32();
        std::vector<Panel::PropRow> rows = get_rows(in);
        if (Panel::pad_props_apply(*core, track, pad, rows) > 0) toast("PAD CHANGED");
        break;
    }
    case GEN:
    {
        Panel::GenRequest r;
        r.what = in.i32(), r.style = in.i32(), r.variation = in.i32(), r.dir = in.i32();
        if (r.what == Panel::GEN_SET)
        {
            gen_style = r.style, gen_variation = r.variation;
            break;
        }
        toast(gen_do(r));
        break;
    }
    case SNAP:
    {
        Panel::SnapRequest r;
        r.what = in.i32(), r.slot = in.i32(), r.value = in.i32();
        toast(snap_do(r));
        break;
    }
    case TRACK:
    {
        int what = in.i32(), track = in.i32();
        toast(track_do(what, track));
        break;
    }
    case INK:
    {
        int i = in.i32();
        const char *name = nullptr;
        if (i >= 0 && (uint32_t)i < core->ink_at((uint32_t)i, &name, nullptr) && name) core->ink(name);
        break;
    }
    case INK_NAME:
        core->ink(in.str().c_str());
        break;
    case OPEN:
        toast(open_bytes(in.bytes()));
        break;
    case SAVE:
        save(nullptr);
        break;
    case SAVE_FM1:
    {
        int pick[4];
        for (int &p : pick) p = in.i32();
        save(pick);
        break;
    }
    case TRACKS_ON:
        tracks_on = in.u8() != 0;
        std::memset(&tracks_sent, 0, sizeof tracks_sent);
        break;
    case DEMO:
    {
        uint32_t i = in.u32();
        if (i < sizeof PLUGIN_DEMOS / sizeof PLUGIN_DEMOS[0])
        {
            std::vector<uint8_t> b(PLUGIN_DEMOS[i].data, PLUGIN_DEMOS[i].data + PLUGIN_DEMOS[i].size);
            toast(open_bytes(b));
            core->transport(1);
        }
        break;
    }
    case MIDI_CLIP:
        export_midi(in.str());
        break;
    case FM1_IN:   // (as the plugin's Fm1Link: held with the panel's, the detents and MASTER as they came)
    {
        fm1_buttons = in.u32();
        fm1_keys = in.u32();
        core->buttons(win_buttons | fm1_buttons | TESS_BTN_POINTER);
        core->keys(win_keys | fm1_keys);
        for (int r = 0; r < TESS_NE; r++)
            if (int32_t n = in.i32()) core->enc((uint32_t)r, n);
        int32_t m = in.i32();
        if (m >= 0) core->master((uint32_t)(m > 1023 ? 1023 : m));
        break;
    }
    case GROUND:
        core->ground(in.i32() ? 1 : 0);
        break;
    case NEW:
        core->project_new();
        toast("A NEW PROJECT");
        break;
    case SESSION_LOAD:
    {
        std::vector<uint8_t> b = in.bytes();
        if (!b.empty()) core->load(b.data(), (uint32_t)b.size());
        break;
    }
    case SLOTS_LOAD:
        for (uint32_t k = 0; k < 4 && !in.bad; k++)
        {
            std::vector<uint8_t> b = in.bytes();
            if (!b.empty()) core->slot_put(k, b.data(), (uint32_t)b.size());
        }
        break;
    default:
        break;
    }
}
}   // namespace

// ---- worklet.js's interface
EXPORT uint8_t *srv_inbox(uint32_t n)   // room for a message of n bytes
{
    if (inbox.size() < n) inbox.resize(n);
    return inbox.data();
}
EXPORT void srv_take(uint32_t n)        // the message put there
{
    wire::In in(inbox.data(), n);
    handle(in);
}
EXPORT uint8_t *srv_outbox() { return outbox.data(); }
EXPORT uint32_t srv_outbox_size() { return (uint32_t)outbox.size(); }
EXPORT void srv_outbox_clear() { outbox.clear(); }
EXPORT float *srv_out_l() { return out_l; }
EXPORT float *srv_out_r() { return out_r; }
EXPORT uint32_t srv_rate() { return core->rate(); }

EXPORT void srv_boot(uint32_t seed)
{
    core = tess_copy(0);
    core->boot();
    core->master(700);
    rng_state = seed ? seed : 0x9E3779B9u;
    rate = core->rate();
    core->transport(1);   // (as the standalone app: the clock runs at once; a new project is silent till notes)
    // what the panel asks once: GENERATE's styles, the inks, the demos
    wire::Out st(wire::R_STYLES);
    st.u32(core->gen_styles());
    for (uint32_t i = 0; i < core->gen_styles(); i++) st.str(core->gen_style(i));
    send(st);
    wire::Out ik(wire::R_INKS);
    uint32_t n = core->ink_at(0, nullptr, nullptr);
    ik.u32(n);
    for (uint32_t i = 0; i < n; i++)
    {
        const char *name = "";
        uint32_t rgb[4] = {};
        core->ink_at(i, &name, rgb);
        ik.str(name);
        for (uint32_t c : rgb) ik.u32(c);
    }
    send(ik);
    wire::Out dm(wire::P_DEMOS);
    const uint32_t nd = sizeof PLUGIN_DEMOS / sizeof PLUGIN_DEMOS[0];
    dm.u32(nd);
    for (uint32_t i = 0; i < nd; i++)
    {
        std::string name;
        projfile::tsp_name(std::vector<uint8_t>(PLUGIN_DEMOS[i].data, PLUGIN_DEMOS[i].data + PLUGIN_DEMOS[i].size), name);
        dm.str(name.empty() ? PLUGIN_DEMOS[i].key : name).str(PLUGIN_DEMOS[i].about ? PLUGIN_DEMOS[i].about : "");
    }
    send(dm);
}

/* n frames (<= 1024) into srv_out_l / _r; MIDI out gathered; the view ~30 times a second (only when it changed) */
EXPORT void srv_render(uint32_t n)
{
    if (n > 1024) n = 1024;
    core->render(out_l, out_r, nullptr, n);
    uint32_t pkt, frame;
    wire::Out mo(wire::P_MIDI);
    bool any = false;
    clip_block();
    while (core->midi_out(&pkt, &frame)) mo.u32(pkt), any = true, clip_take(pkt, frame);
    if (any) send(mo);
    if (frames_to_view > n)
    {
        frames_to_view -= n;
        return;
    }
    frames_to_view = rate / 30;
    core->view(&view);
    if (!view_any || std::memcmp(&view, &view_sent, sizeof view))
    {
        view_sent = view, view_any = true;
        send(wire::Out(wire::R_VIEW).pod(view));
    }
    if (tracks_on)
    {
        core->tracks_view(&tracks, TESS_TRACKS_W, TESS_TRACKS_H);
        if (std::memcmp(&tracks, &tracks_sent, sizeof tracks))
        {
            tracks_sent = tracks;
            send(wire::Out(wire::R_TRACKS).pod(tracks));
        }
    }
    send_state();
    if (store_left <= 1)
    {
        store_left = 30 * 3;   // (every 3 s: a project's record is ~ a millisecond to make)
        store_check();
    }
    else
        store_left--;
}

/* MIDI in (Web MIDI): a channel message, as the plugin's host hands it in; 0 = the queue was full */
EXPORT uint32_t srv_midi(uint32_t status, uint32_t d1, uint32_t d2)
{
    midi_in_count++;
    return core->midi(status, d1, d2);
}

/* the CPU bench (bench.js): a demo loaded and playing, then n frames rendered as fast as they go */
EXPORT uint32_t srv_bench_demo(uint32_t i)
{
    const uint32_t nd = sizeof PLUGIN_DEMOS / sizeof PLUGIN_DEMOS[0];
    if (i >= nd) return 0;
    core->load(PLUGIN_DEMOS[i].data, PLUGIN_DEMOS[i].size);
    core->transport(1);
    return 1;
}
EXPORT uint32_t srv_demo_count() { return sizeof PLUGIN_DEMOS / sizeof PLUGIN_DEMOS[0]; }
EXPORT const char *srv_demo_key(uint32_t i) { return i < srv_demo_count() ? PLUGIN_DEMOS[i].key : ""; }
EXPORT void srv_bench_render(uint32_t n) { core->render(out_l, out_r, nullptr, n > 1024 ? 1024 : n); }
