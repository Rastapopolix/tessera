/* SPDX-License-Identifier: GPL-3.0-only */
/* ENTRIES' drum-part mutes (entries.c, tessera.et_parts, TSP_EPART): in a FORM letter, an ATLAS track's parts (KICK,
 * SNARE, HAT, PART 4, each by its note's lane) or a drum track's lanes left out; the letter playing set on its phrase
 * line; SOLO hears every part; the white keys on ENTRIES with OCT- held; saved only when one is out, read back, absent
 * as every part playing. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_eparts_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static uint32_t pack(void)
{
    project_capture(&proj_scratch);
    proj_wire_gen++;
    return tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
}
static int load(const uint8_t *raw, uint32_t len)
{
    if (!tsp_valid(raw, len)) return 1;
    if (project_restore_runtime(&proj_scratch)) return 1;
    tsp_restore(raw);
    return 0;
}
static int plays(uint32_t tr, uint32_t note)           /* a sequencer note of track tr: 1 heard */
{
    int r;
    midi_out_seq = 1;
    r = entries_note(&trk[tr], note);
    midi_out_seq = 0;
    return r;
}
static uint32_t wkey(uint32_t n)                      /* the key bit of white key n + 1 */
{
    for (uint32_t k = 0; k < 27u; k++)
        if (!key_black(k) && key_place(k) == n) return 1u << k;
    return 0;
}

static void parts_test(void)
{
    tessera_reset();
    tessera.mode[0] = TESS_ENG_GRIDS;
    tessera.grids[0].bank = 0;
    tessera.mode[2] = TESS_ENG_CHORD;
    CHECK(entries_parts_n(0) == 4u && !entries_parts_n(2), "ATLAS: four parts; CHORD: none");
    CHECK(!strcmp(entries_part_name(0, 0), "KICK") && !strcmp(entries_part_name(0, 3), "PART 4"), "the parts' names");
    CHECK(!et_grid_on(), "nothing set: Entries idle");
    CHECK(entries_part_toggle(1, 0, 0) == 1 && entries_part_out(1, 0, 0) && tessera.et_parts[1][0] == 1u,
          "B: KICK out (the kick's lane, %u)", tessera.et_parts[1][0]);
    CHECK(et_grid_on(), "a part out: Entries runs (its letters followed)");
    CHECK(entries_part_toggle(1, 0, 1) == 1 && entries_parts_mask(1, 0) == 3u, "B: SNARE out too (mask %u)",
          entries_parts_mask(1, 0));
    song.playing = 1;
    et_live.let = 0;
    CHECK(plays(0, 36) && plays(0, 38) && plays(0, 42), "in A: every part plays");
    et_live.let = 1;
    CHECK(!plays(0, 36) && !plays(0, 38) && plays(0, 42), "in B: the kick and snare left out, the hat plays");
    track_solo = 1u;
    CHECK(plays(0, 36), "SOLO: every part heard");
    track_solo = 0;
    tessera.et_parts[1][2] = 1u;                       /* (a stale mask on a track that is no drum track) */
    CHECK(plays(2, 36), "a CHORD track: its notes play whatever the mask");
    tessera.et_parts[1][2] = 0;
    song.playing = 0;
    CHECK(plays(0, 36), "stopped: the keys and a preview play");
    song.playing = 1;
    et_live.pend_p = 7, et_live.pend_let = 2;
    et_apply(&et_live, 7);
    CHECK(et_live.let == 2u, "a phrase line: its letter from then on (C)");
    et_live.pend_p = 8, et_live.pend_let = 1;
    et_apply(&et_live, 8);
    CHECK(et_live.let == 1u && !plays(0, 36), "the next line: B again, the kick out");
    entries_play();
    CHECK(et_live.let == 0u, "PLAY: from A");
    song.playing = 0;
    tessera.grids[0].bank = 2;                         /* (REGGAE-like banks: the snare on the rim lane) */
    {
        uint32_t snare = gen_grids_note(&tessera.grids[0], 1);
        uint32_t l, lane = 0;
        for (l = 0; l < NLANE; l++)
            if (DRUM_LANE_NOTE[l] == snare) lane = 1u << l;
        CHECK(!entries_part_out(1, 0, 1) && entries_part_toggle(1, 0, 1) && (tessera.et_parts[1][0] & lane),
              "a bank's snare (note %u): its own lane taken out", snare);
    }
    engine_load_of(&trk[3], ENGI_DRUM, 0);
    tessera.mode[3] = TESS_ENG_OFF;
    CHECK(entries_parts_n(3) == NLANE && !strcmp(entries_part_name(3, 3), "HATCL"), "a drum track: its eight lanes");
    entries_part_toggle(0, 3, 3);
    song.playing = 1;
    et_live.let = 0;
    CHECK(!plays(3, DRUM_LANE_NOTE[3]) && plays(3, DRUM_LANE_NOTE[4]), "A: the closed hat lane out, the open hat plays");
    song.playing = 0;
}

static void keys_test(void)
{
    tessera_reset();
    tessera.mode[0] = TESS_ENG_GRIDS;
    song.sel = 0;
    ep_let = 0;
    ep_keys(wkey(9));
    CHECK(ep_let == 1u, "white key 10: the keys set B");
    ep_keys(wkey(2));
    CHECK(entries_part_out(1, 0, 2) && !entries_part_out(0, 0, 2), "white key 3: B's HAT out, A's left");
    ep_keys(wkey(2));
    CHECK(!entries_part_out(1, 0, 2), "again: back in");
    ep_keys(wkey(5));
    CHECK(!tessera.et_parts[1][0], "white key 6 on ATLAS: nothing (four parts)");
}

static void save_test(void)
{
    uint32_t len0, len1;
    static uint8_t rec[sizeof proj_wire_u.raw];
    tessera_reset();
    len0 = pack();
    CHECK(len0 && !load(proj_wire_u.raw, len0) && !tsp_seen.at[TSP_EPART], "none out: no TSP_EPART saved");
    tessera.mode[0] = TESS_ENG_GRIDS;
    entries_part_toggle(2, 0, 0);
    entries_part_toggle(0, 0, 3);
    tessera.et_parts[1][7] = 0x81u;
    len1 = pack();
    memcpy(rec, proj_wire_u.raw, len1);
    memset(tessera.et_parts, 0, sizeof tessera.et_parts);
    CHECK(!load(rec, len1) && tsp_seen.at[TSP_EPART] && tessera.et_parts[2][0] == 1u && entries_part_out(0, 0, 3) &&
              tessera.et_parts[1][7] == 0x81u,
          "saved and read back (%u bytes more)", len1 - len0);
    memset(tessera.et_parts, 0, sizeof tessera.et_parts);
    tessera.mode[0] = TESS_ENG_GRIDS;
    len0 = pack();
    tessera.et_parts[0][1] = 4u;
    CHECK(!load(proj_wire_u.raw, len0) && !tessera.et_parts[0][1], "a project without it: every part plays");
}

int main(void)
{
    ui_power_on();
    parts_test();
    keys_test();
    save_test();
    printf("%s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}
