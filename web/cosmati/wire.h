/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* Online Cosmati's messages between the page's two halves: the panel on the page's thread (gui_web.cpp) and the core
 * in the AudioWorklet (srv_web.cpp). Both are built from the same sources by the same compiler, so the core's view
 * (tess_view_t, tess_tracks_t) and a screen zone (tess_zone_t) cross as their bytes. A message: its kind (one byte),
 * then its fields, little-endian. app.js carries them as they are, and reads the few meant for the page itself
 * (TO_PAGE and up). */
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace wire
{
enum : uint8_t
{
    // the panel -> the core
    INPUT = 1,       // PanelInput: what the mouse and the keys did
    WORDS,           // zone: a word value's list (J11) -> R_WORDS
    PROPS_READ,      // track: its properties card (J12) -> R_PROPS
    PROPS_APPLY,     // track, rows: the changed ones set
    PAD_READ,        // sx, sy: a pad's card -> R_PAD
    PAD_APPLY,       // track, pad, rows
    GEN,             // what, style, variation, dir (Panel::GenRequest)
    SNAP,            // what, slot, value (Panel::SnapRequest)
    TRACK,           // what, track (Panel::TR_*)
    INK,             // i: MENU > COLOR's choice i
    INK_NAME,        // name: a shell's ink
    OPEN,            // bytes: a .tsp or an FM-1 backup (the page's file picker)
    SAVE,            // -> P_FILE
    SAVE_FM1,        // pick[4] -> P_FILE
    TRACKS_ON,       // on: TRACKS drawn too (EXPANDED)
    DEMO,            // i: the demo i opened (plugin_demos.h)
    NEW,             // a new project
    SESSION_LOAD,    // bytes: the page's last project (browser storage)
    SLOTS_LOAD,      // 4 x bytes: slots A..D (browser storage)
    MIDI_CLIP,       // stamp: MIDI's clip, as a .mid -> P_FILE
    GROUND,          // i: the screen's ground, 1 LIGHT (TESSERA's DAY skin), 0 DARK
    FM1_IN,          // an FM-1 on USB (the page's link): buttons, keys held; TESS_NE x detents; MASTER (-1 none)
    // the core -> the panel
    R_VIEW = 100,    // tess_view_t
    R_TRACKS,        // tess_tracks_t
    R_STATE,         // gen state, snap state, midi count, tracks
    R_WORDS,         // zone, cur, words
    R_PROPS,         // rows
    R_PAD,           // track, pad, title, rows
    R_TOAST,         // text
    R_STYLES,        // GENERATE's styles
    R_INKS,          // MENU > COLOR's inks: name, rgb[4]
    // for the page itself (app.js), from either half
    TO_PAGE = 200,
    P_FILE = 200,    // name, bytes: a file to save (the page's save picker)
    P_STORE,         // key, bytes: kept in the browser (slots, the session)
    P_MIDI,          // n x u32: USB MIDI packets out
    P_PICK_OPEN,     // the page's open picker
    P_URL,           // url: opened in a new tab
    P_SETTING,       // name, value: a setting kept in the browser
    P_DEMOS,         // names: the demos (the page's DEMOS list)
    P_MIDI_CLIP,     // MIDI clicked: the page sends MIDI_CLIP with its local time
    P_FM1,           // i: FM-1 USB in the menu, 1 on, 0 off (the page's link; gui_fm1 tells the panel how it goes)
};

struct Out
{
    std::vector<uint8_t> b;
    explicit Out(uint8_t kind) { b.push_back(kind); }
    Out &u8(uint8_t v) { b.push_back(v); return *this; }
    Out &u32(uint32_t v) { for (int k = 0; k < 4; k++) b.push_back((uint8_t)(v >> (8 * k))); return *this; }
    Out &i32(int32_t v) { return u32((uint32_t)v); }
    Out &raw(const void *p, size_t n) { const uint8_t *s = (const uint8_t *)p; b.insert(b.end(), s, s + n); return *this; }
    Out &bytes(const void *p, size_t n) { u32((uint32_t)n); return raw(p, n); }
    Out &bytes(const std::vector<uint8_t> &v) { return bytes(v.data(), v.size()); }
    Out &str(const std::string &s) { return bytes(s.data(), s.size()); }
    template <class T> Out &pod(const T &v) { return raw(&v, sizeof v); }
};

struct In
{
    const uint8_t *p;
    size_t n, at = 1;
    bool bad = false;
    In(const uint8_t *data, size_t len) : p(data), n(len) {}
    uint8_t kind() const { return n ? p[0] : 0; }
    bool need(size_t k) { if (bad || n - at < k || at > n) { bad = true; return false; } return true; }
    uint8_t u8() { if (!need(1)) return 0; return p[at++]; }
    uint32_t u32()
    {
        if (!need(4)) return 0;
        uint32_t v = p[at] | (uint32_t)p[at + 1] << 8 | (uint32_t)p[at + 2] << 16 | (uint32_t)p[at + 3] << 24;
        at += 4;
        return v;
    }
    int32_t i32() { return (int32_t)u32(); }
    bool raw(void *out, size_t k) { if (!need(k)) return false; std::memcpy(out, p + at, k); at += k; return true; }
    std::vector<uint8_t> bytes()
    {
        uint32_t k = u32();
        if (!need(k)) return {};
        std::vector<uint8_t> v(p + at, p + at + k);
        at += k;
        return v;
    }
    std::string str() { std::vector<uint8_t> v = bytes(); return std::string(v.begin(), v.end()); }
    template <class T> bool pod(T &v) { return raw(&v, sizeof v); }
};
}   // namespace wire
