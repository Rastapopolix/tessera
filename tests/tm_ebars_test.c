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
    et.let = 1;
    bar_n = 8u + 5u;                                   /* (the second phrase's bar 6) */
    CHECK(plays(2, 60) && plays(1, 60), "B, bar 6: every track plays");
    bar_n = 8u + 6u;
    CHECK(!plays(2, 60) && plays(1, 60), "B, bar 7: T3 out, T2 plays");
    track_solo = 1u << 2;
    CHECK(plays(2, 60), "SOLO: every bar heard");
    track_solo = 0;
    et.let = 0;
    CHECK(plays(2, 60), "A, bar 7: T3 plays (B's moves only)");
    et.let = 1;
    CHECK(entries_letter_now() == 1u && entries_bar_now() == 6u, "the page's playhead: B, bar 7");
    tessera.et_throw = 1;
    bar_n = 8u + 5u;
    CHECK(entries_throw(2) && !entries_throw(1), "THROW: bar 6's last step, before T3 goes out, thrown");
    bar_n = 8u + 6u;
    CHECK(!entries_throw(2), "bar 7 (out already): no throw");
    tessera.et_bars[0][1] = 1u;                        /* (A: T2's first bar out) */
    bar_n = 8u + 7u;
    et.pend_p = 2, et.pend_let = 0;
    CHECK(entries_throw(1), "B's last bar, A next with T2's bar 1 out: thrown");
    et.pend_p = 0xFFFFFFFFu;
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
    turn(EN_K2, -1);
    CHECK(tessera.fc_phrase == 1u && fc_bars() == 8u, "KNOB 2: the CHAIN's PHRASE (8 bars)");
    mv_keys(wkey(12));
    CHECK(!tessera.et_bars[2][5], "white key 13 with 8-bar phrases: nothing");
    frame();
    tessera.fc_phrase = 1;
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
}

int main(void)
{
    ui_power_on();
    play_test();
    page_test();
    save_test();
    printf("%s\n", fails ? "TM EBARS TEST FAILED" : "tm ebars test: ok");
    return fails != 0;
}
