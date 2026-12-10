/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The genre tools (TESS_GENRE, an 8-track build's; Tessera MIDI here): CHAIN PHRASE 32 and 64 bars (MOVES' 16 bars
 * again every 16), the genre FORMs and their feel (entries.c dub_form_apply, dub_feel_apply), BUILD into a letter (its
 * roll, its cut, the BUILD mod source, only before the letter asked for), FOLLOW RHYTHM NOKICK and AFTER, the KICK mod
 * source, CHAIN's sheet and the MODS list, and TSP_GENRE saved and read back. Built as Tessera MIDI */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY || !TESS_GENRE
#error "tm_genre_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1, CORE_TRACKS=8)"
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
static int plays(uint32_t tr, uint32_t note)
{
    int r;
    midi_out_seq = 1;
    r = entries_note(&trk[tr], note);
    midi_out_seq = 0;
    return r;
}
static void at(uint32_t bar, uint32_t beat, uint32_t pos)   /* the song's place: bar, beat, units into the beat */
{
    bar_n = bar, beat_n = beat, beat_pos = pos;
}

static void phrase_test(void)
{
    tessera_reset();
    tessera_param_set(0, TX_FC_PHRASE, 3);
    CHECK(fc_bars() == 32u, "PHRASE 32 bars");
    tessera_param_set(0, TX_FC_PHRASE, 4);
    CHECK(fc_bars() == 64u, "PHRASE 64 bars");
    tessera_param_set(0, TX_FC_PHRASE, 9);
    CHECK(tessera.fc_phrase == 4u, "  past 64: 64");
    CHECK(!strcmp(TX_N_PHRASE[4], "64") && TX_DESC[TX_FC_PHRASE].max == 4, "  named 64, the range's top");
    tessera_param_set(0, TX_FC_PHRASE, 3);
    CHECK(entries_moves_bars() == 16u, "MOVES: 16 bars of a 32-bar phrase");
    tessera.et_bars[1][2] = 1u << 3;                    /* (B: T3's bar 4 out) */
    song.playing = 1;
    entries_play();
    et.let = 1;
    at(32u + 3u, 0, 0);
    CHECK(!plays(2, 60), "  B, bar 4: T3 out");
    at(32u + 19u, 0, 0);
    CHECK(!plays(2, 60) && entries_bar_now() == 3u, "  B, bar 20: out again (the 16 bars once more)");
    at(32u + 20u, 0, 0);
    CHECK(plays(2, 60), "  B, bar 21: in");
    song.playing = 0;
    tessera.et_bars[1][2] = 0;
    {
        uint32_t n = pack();
        tessera_reset();
        CHECK(!load(proj_wire_u.raw, n) && tessera.fc_phrase == 3u, "saved and read back: 32 bars");
    }
}

static void forms_test(void)
{
    uint32_t i;
    tessera_reset();
    CHECK(dub_form_count() == 13u && dub_form_genres() == 8u && !strcmp(dub_form_name(5), "TECHNO") &&
          !strcmp(dub_form_name(7), "DUB TECHNO") && !strcmp(dub_form_name(12), "HIP-HOP"),
          "13 FORMs: the five dub ones, then TECHNO .. HIP-HOP");
    for (i = 5; i < dub_form_count(); i++) {
        tessera.fc_form = 0, tessera.et_amount = 0;
        CHECK(dub_form_apply(i) && tessera.fc_form >= 1u && tessera.fc_form <= 6u && tessera.et_amount &&
              tessera.fc_phrase < TESS_FC_PHRASES, "%s: FORM %s, %u bars, ENTRIES %u", dub_form_name(i),
              tessera_form_name(tessera.fc_form), fc_bars(), tessera.et_amount);
    }
    dub_form_apply(5);
    CHECK(tessera.fc_form == 3u && fc_bars() == 32u, "TECHNO: ABCB in 32-bar phrases");
    CHECK(song.g[G_BPM] == 120 && tessera.grids[2].bank == 0u, "  the FORM alone: tempo and banks left alone");
    CHECK(dub_feel_apply(5) && song.g[G_BPM] == 130 && tessera.grids[2].bank == GEN_AB_TECHNO && tessera.mv_style == 1u &&
          tessera.bd_into == 2u && tessera.bd_bars == 3u && tessera.bd_cut == TESS_BD_CUT_KICK,
          "  its feel: 130 BPM, ATLAS TECHNO, MOVES TECHNO, BUILD into B over 8 bars cutting the kick");
    CHECK(dub_feel_apply(12) && song.g[G_BPM] == 90 && song.g[G_GROOVE] == 4 && tessera.bd_into == 0u,
          "HIP-HOP's feel: 90 BPM, GROOVE DILLA, no BUILD");
    CHECK(dub_feel_apply(0) && song.g[G_BPM] == 75 && song.g[G_GROOVE] == 6, "VERSION's feel: 75 BPM, GROOVE SKANK");
}

static void sheet_test(void)
{
    char b[16];
    tessera_reset();
    go_title("CHAIN");
    frame();
    hold(B_OCTUP);
    CHECK(pop.on == POP_SHEET && pop.n == 6u && !strcmp(pop.rows[0].label, "Form") && !strcmp(pop.rows[1].label, "Its feel") &&
          !strcmp(pop.rows[2].label, "Build into") && !strcmp(pop.rows[5].label, "Build cut"),
          "CHAIN, OCT+ held: Form, Its feel, Build into, bars, roll, cut");
    pop.rows[2].value(b);
    CHECK(!strcmp(b, "OFF"), "  Build into OFF (%s)", b);
    pop.rows[2].turn(1), pop.rows[2].turn(1);
    pop.rows[2].value(b);
    CHECK(!strcmp(b, "B") && tessera.bd_into == 2u, "  turned twice: B");
    pop.rows[3].value(b);
    CHECK(!strcmp(b, "4 BAR"), "  Build bars 4 (%s)", b);
    pop.rows[4].turn(-1);
    pop.rows[4].value(b);
    CHECK(!strcmp(b, "T8"), "  Build roll back from OFF: T8 (%s)", b);
    pop.rows[5].turn(1);
    pop.rows[5].value(b);
    CHECK(!strcmp(b, "KICK"), "  Build cut: KICK (%s)", b);
    press(B_OCTDN);
    frame();
}

static void build_test(void)
{
    tessera_reset();
    tessera.fc_form = 2;                                /* (ABAC, 8-bar phrases) */
    tessera.fc_phrase = 1;
    tessera.bd_into = 2, tessera.bd_bars = 2, tessera.bd_roll = 3, tessera.bd_cut = TESS_BD_CUT_BOTH;
    tessera.mode[0] = TESS_ENG_GRIDS, tessera.et_role[0] = ET_RHYTHM;
    tessera.mode[1] = TESS_ENG_TURING, tessera.et_role[1] = ET_BASS;
    tessera.mode[2] = TESS_ENG_TURING, tessera.et_role[2] = ET_MELODY;
    song.playing = 1;
    fchain_play();
    entries_play();
    at(3, 3, 0);
    bd_tick();
    CHECK(!bd.prog && !entries_build_hits(2), "A, bar 4: no build yet");
    at(4, 0, 100);
    bd_tick();
    CHECK(bd.prog >= 1u && bd.prog < 20u && entries_build_hits(2) == 2u && !entries_build_hits(1),
          "A, bar 5 (B next): the build starts, T3 rolls x2, T2 not (%u)", bd.prog);
    CHECK(cord_src(CS_BUILD, 0) == (int32_t)bd.prog * 32, "  BUILD the mod source: rising");
    at(6, 0, 0);
    bd_tick();
    CHECK(entries_build_hits(2) == 4u && plays(0, 36) && plays(1, 48), "  bar 7: x4, nothing cut yet");
    at(7, 3, MIDI_BEAT_UNITS - 1u);
    bd_tick();
    CHECK(bd.prog > 1000u && entries_build_hits(2) == 8u, "  bar 8's end: x8 (%u)", bd.prog);
    CHECK(!plays(0, 36) && plays(0, 38) && !plays(1, 48) && plays(2, 60), "  the last bar: the kick and the bass cut, the rest plays");
    at(8, 0, 0);
    bd_tick();
    CHECK(!bd.prog && plays(0, 36) && plays(1, 48) && !cord_src(CS_BUILD, 0), "B, bar 1: everything back on the one");
    at(12, 0, 0);
    bd_tick();
    CHECK(!bd.prog, "B, bar 5 (A next): no build into A");
    tessera.bd_into = 4;
    at(12, 0, 1);
    bd.p = 0;
    bd_tick();
    CHECK(bd.prog > 0u, "  INTO NEW: a build before any new letter");
    tessera.fc_form = 0;
    bd_tick();
    CHECK(!bd.prog, "FORM OFF: none");
    song.playing = 0;
}

static void follow_test(void)
{
    uint8_t vel = 100;
    tessera_reset();
    tessera.evolve[1].follow = 1;                       /* (T2 follows T1) */
    tessera_param_set(1, TX_TW_FRHY, TESS_FR_NOKICK);
    CHECK(tessera.follow_rhy[1] == TESS_FR_NOKICK, "FOLLOW RHYTHM NOKICK set");
    tessera.k_cnt[0]++;
    CHECK(!tess_follow_gate(&trk[1], 1, 1, &vel), "NOKICK: its hit on a kick, left out");
    CHECK(tess_follow_gate(&trk[1], 1, 1, &vel) && !tess_follow_gate(&trk[1], 1, 0, &vel), "  off the kick: its own hits");
    tessera.follow_rhy[1] = TESS_FR_AFTER;
    tessera.k_cnt[0]++;
    CHECK(!tess_follow_gate(&trk[1], 1, 1, &vel), "AFTER: not on the kick");
    CHECK(tess_follow_gate(&trk[1], 1, 0, &vel), "  the step after it: plays");
    CHECK(!tess_follow_gate(&trk[1], 1, 1, &vel), "  the one after that: not");
}

static void kick_test(void)
{
    cord_t c = {0};
    uint8_t tr;
    tessera_reset();
    song.playing = 1;
    at(2, 1, 0);
    CHECK(!cord_src(CS_KICK, 0), "KICK: 0 before any kick");
    tessera.kick_at = tess_beat_units();
    CHECK(cord_src(CS_KICK, 0) == 32767, "  1 on the kick");
    at(2, 1, MIDI_BEAT_UNITS / 4u);
    CHECK(cord_src(CS_KICK, 0) > 8000 && cord_src(CS_KICK, 0) < 8400, "  a quarter of the way down a 16th later (%d)",
          (int)cord_src(CS_KICK, 0));
    at(2, 1, MIDI_BEAT_UNITS / 2u);
    CHECK(!cord_src(CS_KICK, 0), "  0 an eighth later");
    song.playing = 0;
    CHECK(!strcmp(cord_src_name(CS_KICK), "KICK") && !strcmp(cord_src_name(CS_BUILD), "BUILD") && CS_PROJECT(CS_KICK) &&
          CS_PROJECT(CS_BUILD), "KICK and BUILD: named, the project's");
    c.src = CS_KICK;
    CHECK(cu_src_of(&c) == CU_NSRC - 2u - TESS_STAGES && cu_src_at(CU_NSRC - 2u - TESS_STAGES, &tr) == CS_KICK, "  MODS' list: KICK before BUILD");
    c.src = CS_BUILD;
    CHECK(cu_src_of(&c) == CU_NSRC - 1u - TESS_STAGES && cu_src_at(CU_NSRC - 1u - TESS_STAGES, &tr) == CS_BUILD, "  BUILD after it (then STAGES)");
    c.src = CS_PIECE;
    CHECK(cu_src_at(cu_src_of(&c), &tr) == CS_PIECE && cu_src_of(&c) == CU_NSRC - 3u - TESS_STAGES, "  PIECE before them");
    {
        uint8_t raw[6] = {CS_KICK, 0, CD_CUTOFF, 0, 50, 0};
        CHECK(xt_cord_out(raw), "  a cord from KICK kept from the FM-1 (XTRK)");
    }
}

static void save_test(void)
{
    uint32_t n;
    tessera_reset();
    n = pack();
    CHECK(!load(proj_wire_u.raw, n) && !tsp_seen.at[TSP_GENRE], "nothing set: no TSP_GENRE");
    tessera.bd_into = 4, tessera.bd_bars = 4, tessera.bd_roll = 2, tessera.bd_cut = TESS_BD_CUT_BASS;
    tessera.evolve[3].follow = 1;
    tessera.follow_rhy[3] = TESS_FR_AFTER;
    tessera.follow_rhy[4] = TESS_FR_KICK;
    n = pack();
    tessera_reset();
    CHECK(!load(proj_wire_u.raw, n) && tsp_seen.len[TSP_GENRE] == 13u, "saved (13 bytes), read back");
    CHECK(tessera.bd_into == 4u && tessera.bd_bars == 4u && tessera.bd_roll == 2u && tessera.bd_cut == TESS_BD_CUT_BASS,
          "  BUILD: NEW, 16 bars, T2, BASS");
    CHECK(tessera.follow_rhy[3] == TESS_FR_AFTER && tessera.follow_rhy[4] == TESS_FR_KICK, "  T4 AFTER, T5 KICK");
    tessera_reset();
    CHECK(tessera.bd_bars == TESS_BD_BARS0 && !tessera.bd_into, "a new project: BUILD OFF, 4 bars");
}

int main(void)
{
    ui_power_on();
    phrase_test();
    forms_test();
    sheet_test();
    build_test();
    follow_test();
    kick_test();
    save_test();
    printf("%s\n", fails ? "TM GENRE TEST FAILED" : "tm genre test: ok");
    return fails != 0;
}
