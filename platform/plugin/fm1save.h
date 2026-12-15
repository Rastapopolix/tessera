/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* SAVE FOR FM-1 (Cosmati audit F5): a project (.tsp record) with the four tracks picked as 1..4, in the order picked,
 * on a copy of the core given (booted; its project replaced): tess_core_track_swap moves them, renumbering every
 * reference as a move does. The FM-1 reads tracks 1..4 and skips the rest, which stay in the record. "" done (out: the
 * record), else what to show */
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "core_copies.h"

inline std::string fm1_record(const tess_core_vt *c, const std::vector<uint8_t> &rec, const int pick[4],
                              std::vector<uint8_t> &out)
{
    const int nt = (int)c->tracks() < 8 ? (int)c->tracks() : 8;
    for (int i = 0; i < 4; i++)
    {
        if (pick[i] < 0 || pick[i] >= nt) return "PICK FOUR TRACKS";
        for (int j = 0; j < i; j++)
            if (pick[j] == pick[i]) return "PICK FOUR DIFFERENT TRACKS";
    }
    if (rec.empty() || c->load(rec.data(), (uint32_t)rec.size()) != 0) return "COULD NOT SAVE THE PROJECT";
    int at[8] = {0, 1, 2, 3, 4, 5, 6, 7};   // (at[k]: the track in place k now)
    for (int k = 0; k < 4; k++)
    {
        int j = k;
        while (j < nt && at[j] != pick[k]) j++;
        if (j >= nt || (j != k && c->track_swap((uint32_t)k, (uint32_t)j) != 0)) return "COULD NOT MOVE THE TRACKS";
        std::swap(at[k], at[j]);
    }
    out.assign(c->tsp_max(), 0);
    uint32_t n = c->save(out.data(), (uint32_t)out.size());
    if (!n) return "COULD NOT SAVE THE PROJECT";
    out.resize(n);
    return "";
}
