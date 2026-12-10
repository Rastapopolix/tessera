/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* wire.h's messages that carry the panel's own types (platform/plugin/panel.h): its input and a card's rows */
#pragma once
#include "panel.h"
#include "wire.h"

namespace wire
{
inline void put_rows(Out &o, const std::vector<Panel::PropRow> &rows)
{
    o.u32((uint32_t)rows.size());
    for (const Panel::PropRow &r : rows)
    {
        o.str(r.name).u32(r.pid).i32(r.now).i32(r.v).i32(r.min).i32(r.max).u8(r.adv);
        o.u32((uint32_t)r.text.size());
        for (const std::string &t : r.text) o.str(t);
    }
}
inline std::vector<Panel::PropRow> get_rows(In &in)
{
    std::vector<Panel::PropRow> rows;
    uint32_t n = in.u32();
    for (uint32_t i = 0; i < n && !in.bad && i < 64; i++)
    {
        Panel::PropRow r;
        r.name = in.str(), r.pid = in.u32(), r.now = in.i32(), r.v = in.i32(), r.min = in.i32(), r.max = in.i32();
        r.adv = in.u8() != 0;
        uint32_t k = in.u32();
        for (uint32_t j = 0; j < k && !in.bad && j < 512; j++) r.text.push_back(in.str());
        rows.push_back(r);
    }
    return rows;
}

/* the panel's input since the last (as the plugin's window hands it to its audio thread: tessera_clap.cpp input) */
inline Out put_input(PanelInput &in)
{
    Out o(INPUT);
    o.u32(in.buttons).u32(in.keys).i32(in.master).i32(in.track).i32(in.pattern);
    for (int r = 0; r < TESS_NE; r++) o.i32(in.enc[r]);
    o.u8(in.key_words).u8(in.sections).u8(in.away).u8(in.hover_changed).pod(in.hover);
    o.u32((uint32_t)in.zones.size());
    for (auto &a : in.zones) o.pod(a.z).u32(a.action).i32(a.n);
    o.u32((uint32_t)in.tzones.size());
    for (auto &a : in.tzones) o.pod(a.z).u32(a.action).i32(a.n);
    o.u32((uint32_t)in.text.size());
    for (uint32_t c : in.text) o.u32(c);
    o.u32((uint32_t)in.typed.size());
    for (auto &a : in.typed) o.pod(a.z).raw(a.text, sizeof a.text);
    // (taken: as the plugin's input() leaves it)
    for (int r = 0; r < TESS_NE; r++) in.enc[r] = 0;
    in.master = in.track = in.pattern = -1;
    in.away = in.hover_changed = in.changed = false;
    in.zones.clear(), in.tzones.clear(), in.text.clear(), in.typed.clear();
    return o;
}
inline bool get_input(In &in, PanelInput &p)
{
    p.buttons = in.u32(), p.keys = in.u32(), p.master = in.i32(), p.track = in.i32(), p.pattern = in.i32();
    for (int r = 0; r < TESS_NE; r++) p.enc[r] = in.i32();
    p.key_words = in.u8(), p.sections = in.u8(), p.away = in.u8(), p.hover_changed = in.u8();
    in.pod(p.hover);
    p.zones.clear(), p.tzones.clear(), p.text.clear(), p.typed.clear();
    for (uint32_t i = 0, n = in.u32(); i < n && !in.bad && i < 256; i++)
    {
        PanelInput::ZoneAct a{};
        in.pod(a.z), a.action = in.u32(), a.n = in.i32();
        p.zones.push_back(a);
    }
    for (uint32_t i = 0, n = in.u32(); i < n && !in.bad && i < 256; i++)
    {
        PanelInput::ZoneAct a{};
        in.pod(a.z), a.action = in.u32(), a.n = in.i32();
        p.tzones.push_back(a);
    }
    for (uint32_t i = 0, n = in.u32(); i < n && !in.bad && i < 256; i++) p.text.push_back(in.u32());
    for (uint32_t i = 0, n = in.u32(); i < n && !in.bad && i < 64; i++)
    {
        PanelInput::Typed a{};
        in.pod(a.z), in.raw(a.text, sizeof a.text);
        a.text[sizeof a.text - 1] = 0;
        p.typed.push_back(a);
    }
    return !in.bad;
}
}   // namespace wire
