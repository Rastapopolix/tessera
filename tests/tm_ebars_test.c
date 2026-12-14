/* SPDX-License-Identifier: GPL-3.0-only */
/* The bar moves (entries.c, tessera.et_bars, TSP_EBARS; GLO > MOVES): in a FORM letter, a track's bars of the phrase
 * left out, counted from the phrase's line; SOLO hears every bar; ENTRIES THROW throws the last step before a bar that
 * takes the track out; the MOVES page's keys and knobs; saved only when one is out. Built as Tessera MIDI */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_ebars_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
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
static uint32_t wkey(uint32_t n)
{
    for (uint32_t k = 0; k < 27u; k++)
        if (!key_black(k) && key_place(k) == n) return 1u << k;
    return 0;
}

static void play_test(void)
{
    tessera_reset();
    tessera.fc_phrase = 1;                             /* (8-bar phrases) */
    CHECK(fc_bars() == 8u, "8-bar phrases");
    CHECK(!et_grid_on(), "nothing set: Entries idle");
    CHECK(entries_bar_toggle(1, 2, 6) == 1 && entries_bar_toggle(1, 2, 7) == 1 && tessera.et_bars[1][2] == 0xC0u,
          "B: T3's bars 7 and 8 out (%x)", tessera.et_bars[1][2]);
    CHECK(et_grid_on(), "a bar out: Entries runs (its letters followed)");
    song.playing = 1;
    entries_play();
    et_live.let = 1;
    bar_n = 8u + 5u;                                   /* (the second phrase's bar 6) */
    CHECK(plays(2, 60) && plays(1, 60), "B, bar 6: every track plays");
    bar_n = 8u + 6u;
    CHECK(!plays(2, 60) && plays(1, 60), "B, bar 7: T3 out, T2 plays");
    track_solo = 1u << 2;
    CHECK(plays(2, 60), "SOLO: every bar heard");
    track_solo = 0;
    et_live.let = 0;
    CHECK(plays(2, 60), "A, bar 7: T3 plays (B's moves only)");
    et_live.let = 1;
    CHECK(entries_letter_now() == 1u && entries_bar_now() == 6u, "the page's playhead: B, bar 7");
    tessera.et_throw = 1;
    bar_n = 8u + 5u;
    CHECK(entries_throw(2) && !entries_throw(1), "THROW: bar 6's last step, before T3 goes out, thrown");
    bar_n = 8u + 6u;
    CHECK(!entries_throw(2), "bar 7 (out already): no throw");
    tessera.et_bars[0][1] = 1u;                        /* (A: T2's first bar out) */
    bar_n = 8u + 7u;
    et_live.pend_p = 2, et_live.pend_let = 0;
    CHECK(entries_throw(1), "B's last bar, A next with T2's bar 1 out: thrown");
    et_live.pend_p = 0xFFFFFFFFu;
    tessera.et_throw = 0;
    song.playing = 0;
    CHECK(plays(2, 60), "stopped: the keys play");
}

static void page_test(void)
{
    tessera_reset();
    tessera.fc_phrase = 2;                             /* (16-bar phrases) */
    go_title("MOVES");
    CHECK(cur_page()->graph == GR_MOVES, "GLO > MOVES opens");
    song.sel = 5;
    mv_let = 0;
    turn(EN_K1, 1);
    CHECK(mv_let == 1u, "KNOB 1: the letter B");
    turn(EN_K1, 5);
    CHECK(mv_let == 2u, "KNOB 1 on: C, no further");
    mv_keys(wkey(15));
    CHECK(tessera.et_bars[2][5] == 0x8000u, "white key 16: T6's bar 16 out in C (%x)", tessera.et_bars[2][5]);
    mv_keys(wkey(15));
    CHECK(!tessera.et_bars[2][5], "again: back in");
    tessera.fc_phrase = 1;                             /* (8-bar phrases: the CHAIN's PHRASE) */
    mv_keys(wkey(12));
    CHECK(!tessera.et_bars[2][5], "white key 13 with 8-bar phrases: nothing");
    frame();
    tessera.fc_phrase = 1;
}

static uint32_t on_in(uint32_t s, uint32_t b)          /* the tracks with something to play, in at bar b of letter s */
{
    uint32_t tr, n = 0;
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        n += (et_present(&et_live) >> tr & 1u) && !trk[tr].p[P_MUTE] && !entries_bar_out(s, tr, b);
    return n;
}
static void draw_test(void)
{
    uint16_t first[3][TESSERA_TRACKS];
    uint32_t s, b, ok = 1, cut = 0;
    tessera_reset();
    tessera.fc_phrase = 1;                             /* (8 bars) */
    tessera.mode[0] = TESS_ENG_TURING, tessera.et_role[0] = ET_BASS;
    tessera.mode[1] = TESS_ENG_GRIDS, tessera.et_role[1] = ET_RHYTHM;
    tessera.mode[2] = TESS_ENG_CHORD, tessera.et_role[2] = ET_HARMONY;
    tessera.mode[3] = TESS_ENG_AWAKE, tessera.et_role[3] = ET_MELODY;
    tessera.mode[4] = TESS_ENG_TURING, tessera.et_role[4] = ET_ANCHOR;
    CHECK(tessera.mv_amount == 50u && tessera.mv_style == 0u, "a new project: MOVES 50, STYLE DUB");
    tessera_param_set(0, TX_MV_AMOUNT, 100);
    entries_moves_draw();
    memcpy(first, tessera.et_bars, sizeof first);
    for (s = 0; s < 3u; s++) {
        for (b = 0; b < 8u; b++) ok &= on_in(s, b) >= 1u;
        cut |= tessera.et_bars[s][0] | tessera.et_bars[s][2];
    }
    CHECK(cut && ok, "DUB at 100: bars cut, every bar keeps a track");
    CHECK(!tessera.et_bars[0][4] && !tessera.et_bars[1][4] && !tessera.et_bars[2][4], "the ANCHOR never cut");
    CHECK(!tessera.et_bars[1][3] || (tessera.et_bars[1][3] & ~tessera.et_bars[1][2] & 0xFFu) == tessera.et_bars[1][3],
          "DUB: the leads out only where the skank plays (in in its gaps)");
    CHECK(tessera.et_bars[1][0] & 0x80u, "DUB: the bass out on the bar before the return (B: %x)", tessera.et_bars[1][0]);
    CHECK(__builtin_popcount(tessera.et_bars[0][2]) <= __builtin_popcount(tessera.et_bars[1][2]), "A, the home: fewer cuts");
    entries_moves_draw();
    CHECK(!memcmp(first, tessera.et_bars, sizeof first), "the same seeds and settings: the same moves");
    tessera.seed[0] ^= 0x5A5Au;
    entries_moves_draw();
    CHECK(memcmp(first, tessera.et_bars, sizeof first) != 0, "another SEED: other moves");
    CHECK(entries_moves_undo() && !memcmp(first, tessera.et_bars, sizeof first), "UNDO: the moves before the last DRAW");
    CHECK(!entries_moves_undo(), "UNDO again: nothing");
    tessera_param_set(0, TX_MV_STYLE, 2);              /* (HOUSE: the kick and bass out together) */
    entries_moves_draw();
    CHECK(tessera.et_bars[1][0] && tessera.et_bars[1][1] == tessera.et_bars[1][0], "HOUSE: drums out with the bass");
    tessera_param_set(0, TX_MV_AMOUNT, 0);
    entries_moves_draw();
    CHECK(!et_bars_on(), "MOVES 0: DRAW clears every move");
    /* the page's knobs and the parts with OCT- held */
    go_title("MOVES");
    tessera.mv_amount = 50;
    turn(EN_K2, 5);
    CHECK(tessera.mv_amount > 50u, "KNOB 2: MOVES up (%u)", tessera.mv_amount);
    turn(EN_K3, -9);
    CHECK(tessera.mv_style == 0u, "KNOB 3: STYLE back to DUB");
    turn(EN_K4, 1);
    CHECK(et_bars_on(), "KNOB 4 right: DRAW");
    turn(EN_K4, -1);
    CHECK(!et_bars_on(), "KNOB 4 left: UNDO");
    song.sel = 1;                                      /* (the ATLAS track) */
    mv_let = 2;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    frame();
    CHECK(mv_parts_on(), "OCT- held on an ATLAS track: the keys its parts");
    mv_keys(wkey(1));
    CHECK(entries_part_out(2, 1, 1) && !et_bars_on(), "white key 2: C's SNARE out (no bar moved)");
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    CHECK(!mv_parts_on(), "OCT- let go: the keys the bars again");
    song.sel = 2;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    frame();
    CHECK(!mv_parts_on(), "a CHORD track with OCT- held: no parts");
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
}

static void save_test(void)
{
    static uint8_t rec[sizeof proj_wire_u.raw];
    uint32_t len0, len;
    tessera_reset();
    len0 = pack();
    CHECK(len0 && !load(proj_wire_u.raw, len0) && !tsp_seen.at[TSP_EBARS], "none out: no TSP_EBARS saved");
    tessera.et_bars[0][0] = 0x1234u;
    tessera.et_bars[2][7] = 0x8001u;
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.et_bars, 0, sizeof tessera.et_bars);
    CHECK(!load(rec, len) && tsp_seen.len[TSP_EBARS] == 48u && tessera.et_bars[0][0] == 0x1234u &&
              tessera.et_bars[2][7] == 0x8001u,
          "saved (48 bytes) and read back");
    memset(tessera.et_bars, 0, sizeof tessera.et_bars);
    len0 = pack();
    tessera.et_bars[1][1] = 3u;
    CHECK(!load(proj_wire_u.raw, len0) && !tessera.et_bars[1][1], "a project without it: every bar plays");
    tessera.mv_amount = 80, tessera.mv_style = 4;
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.mv_amount = 50, tessera.mv_style = 0;
    CHECK(!load(rec, len) && tsp_seen.at[TSP_DUBX] && tessera.mv_amount == 80u && tessera.mv_style == 4u,
          "MOVES 80, STYLE DNB: saved in TSP_DUBX, read back");
    tessera.mv_amount = 50, tessera.mv_style = 0;
    len = pack();
    tessera.mv_amount = 7;
    CHECK(!load(proj_wire_u.raw, len) && !tsp_seen.at[TSP_DUBX] && tessera.mv_amount == 50u, "the defaults: no part, 50");
}

int main(void)
{
    ui_power_on();
    play_test();
    page_test();
    draw_test();
    save_test();
    printf("%s\n", fails ? "TM EBARS TEST FAILED" : "tm ebars test: ok");
    return fails != 0;
}
