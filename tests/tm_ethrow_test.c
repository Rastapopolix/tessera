/* SPDX-License-Identifier: GPL-3.0-only */
/* ENTRIES THROW (entries.c entries_throw, seq_sub.c fl_step, tessera.et_throw, TSP_DUBX): a track that ENTRIES cuts out
 * on the coming phrase line (STYLE CUT, a grid OUT, or a drum part going out in the next letter) has its last step
 * before the line thrown to the echo, as FLOURISH's ECHO; OFF, STYLE FADE, a track coming back or already out: none.
 * Saved only when ON. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_ethrow_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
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
static int thrown(uint32_t tr, uint32_t step)          /* fl_step on track tr's step (from PLAY): thrown to the echo */
{
    seq_run_step[tr] = step;
    fl_step(&trk[tr], tr);
    return fl_throw >> tr & 1u;
}

static void exits_test(void)
{
    uint32_t spb;
    tessera_reset();
    song.playing = 1;
    entries_play();
    tessera.et_style = 0;                              /* (CUT) */
    et_live.pend_p = 5;
    et_live.pend_out = 1u << 2;
    CHECK(!entries_throw(2), "THROW OFF: a cut exit is a plain cut");
    tessera_param_set(0, TX_ET_THROW, 1);
    CHECK(tessera.et_throw == 1u && tessera_param_get(0, TX_ET_THROW) == 1, "THROW set ON (TX 0x2F8)");
    CHECK(entries_throw(2) && !entries_throw(1), "ON: the track going out on the line is thrown, the others not");
    tessera.et_style = 1;
    CHECK(!entries_throw(2), "STYLE FADE: it fades, no throw");
    tessera.et_style = 0;
    et_live.pend_in = 1u << 2;
    CHECK(!entries_throw(2), "going out and coming back on one line: no throw");
    et_live.pend_in = 0;
    et_live.out = 1u << 2;
    CHECK(!entries_throw(2), "out already: nothing to throw");
    et_live.out = 0;
    spb = tess_steps_per_bar(&trk[2]);
    CHECK(spb > 1u && thrown(2, 3u * spb + spb - 1u), "the bar's last step before the line: thrown (%u steps a bar)", spb);
    CHECK(!thrown(2, 3u * spb + spb - 2u), "the step before it: not thrown");
    CHECK(!thrown(1, 3u * spb + spb - 1u), "another track's last step: not thrown");
    et_apply(&et_live, 5);
    CHECK(et_live.pend_p == 0xFFFFFFFFu && !entries_throw(2), "after the line: no more throws");
    song.playing = 0;
}

static void parts_test(void)
{
    tessera_reset();
    song.playing = 1;
    entries_play();
    tessera_param_set(0, TX_ET_THROW, 1);
    tessera.mode[0] = TESS_ENG_GRIDS;
    entries_part_toggle(1, 0, 0);                      /* (B: the kick out) */
    tessera.et_style = 1;                              /* (a part mute is always a cut, whatever STYLE) */
    et_live.pend_p = 9, et_live.let = 0, et_live.pend_let = 1;
    CHECK(entries_throw(0), "A to B, B's kick out: the drum track's last step thrown");
    et_live.let = 1, et_live.pend_let = 1;
    CHECK(!entries_throw(0), "B to B: the kick out already, no throw");
    et_live.let = 1, et_live.pend_let = 0;
    CHECK(!entries_throw(0), "B to A: the kick comes back, no throw");
    tessera.mode[2] = TESS_ENG_CHORD;
    tessera.et_parts[1][2] = 1u;                       /* (a stale mask on a melodic track) */
    et_live.let = 0, et_live.pend_let = 1;
    CHECK(!entries_throw(2), "a melodic track: no part throws");
    song.playing = 0;
    CHECK(!entries_throw(0), "stopped: none");
}

static void save_test(void)
{
    static uint8_t rec[sizeof proj_wire_u.raw];
    uint32_t len;
    tessera_reset();
    len = pack();
    CHECK(len && !load(proj_wire_u.raw, len) && !tsp_seen.at[TSP_DUBX] && !tessera.et_throw, "OFF: no TSP_DUBX saved");
    tessera_param_set(0, TX_ET_THROW, 1);
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.et_throw = 0;
    CHECK(!load(rec, len) && tsp_seen.at[TSP_DUBX] && tsp_seen.len[TSP_DUBX] == 4u && tessera.et_throw == 1u,
          "ON: saved (4 bytes) and read back");
    tessera.et_throw = 0;
    len = pack();
    tessera.et_throw = 1;
    CHECK(!load(proj_wire_u.raw, len) && !tessera.et_throw, "a project without it: OFF");
}

int main(void)
{
    ui_power_on();
    exits_test();
    parts_test();
    save_test();
    printf("%s\n", fails ? "TM ETHROW TEST FAILED" : "tm ethrow test: ok");
    return fails != 0;
}
