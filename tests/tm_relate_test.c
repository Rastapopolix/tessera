/* SPDX-License-Identifier: GPL-3.0-only */
/* Relational tracks, a generator's GEN sheet (tessera.c tess_rel_keep, tess_keep_out; tessera.rl_room, rl_gaps,
 * rl_avoid; TSP_TRREL). Two EUCLID tracks stepped a sixteenth at a time: Fill gaps, T2 from T1 (four on the beats):
 * T2 plays only the twelve sixteenths between; T1 from T2 (a later track: the bar before's), T1 plays only where T2
 * rested. Make room, T2 from T1: all of T2's with T1 silent, about a quarter with T1 on every sixteenth, all again once
 * T1 goes quiet. Keep out, T2 from T1 holding a note: none of T2's TURING notes a unison or a second with it (some are
 * without). OFF: none of it; the GEN sheet's rows; saved, loaded the same. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static void place(uint32_t bar, uint32_t k)             /* the song at bar's sixteenth k */
{
    bar_n = bar, beat_n = k / 4u, beat_pos = k % 4u * (MIDI_BEAT_UNITS / 4u);
}
static void euclid(uint32_t tr, uint32_t pulses)
{
    tessera.mode[tr] = TESS_ENG_EUCLID;
    tessera.euclid[tr].steps = 16, tessera.euclid[tr].pulses = (uint8_t)pulses, tessera.euclid[tr].rot = 0;
}
/* bars b0.. b0+n-1, each sixteenth T1 then T2 stepped: T2's hits (and T1's into *h1), the sixteenths T2 hit into *m2
 * (the last bar's) */
static uint32_t mk1;                                    /* (run: the sixteenths T1 hit, the last bar's) */
static uint32_t run(uint32_t b0, uint32_t n, uint32_t *h1, uint32_t *m2)
{
    uint32_t b, k, h2 = 0;
    if (h1) *h1 = 0;
    for (b = b0; b < b0 + n; b++) {
        if (m2) *m2 = 0;
        mk1 = 0;
        for (k = 0; k < 16u; k++) {
            place(b, k);
            tessera.hit[0] = tessera.hit[1] = 0;
            tess_clock_step_body(&trk[0], 0);
            tess_clock_step_body(&trk[1], 1);
            if (h1) *h1 += tessera.hit[0];
            if (tessera.hit[0]) mk1 |= 1u << k;
            h2 += tessera.hit[1];
            if (m2 && tessera.hit[1]) *m2 |= 1u << k;
            trk[0].seq_n = trk[1].seq_n = 0;           /* (the steps' notes off: a step a sixteenth) */
        }
    }
    return h2;
}
static void fresh(void)
{
    tessera_reset();
    song.playing = 1;
    bar_n = beat_n = beat_pos = 0;
    tessera_stop_all();
    song.playing = 1;
    for (uint32_t i = 0; i < 2u; i++) trk[i].p[P_MUTE] = 0, trk[i].p[P_SLEN] = 16;
}

int main(void)
{
    uint32_t h1, h2, m2, m1 = 0;
    ui_power_on();
    tessera_ensure_init();
    stop_transport();

    fresh();
    euclid(0, 4); euclid(1, 16);
    h2 = run(0, 1, &h1, 0);
    CHECK(h1 == 4u && h2 == 16u, "OFF: T1 four on the beats, T2 all sixteen (%u, %u)", h1, h2);
    fresh();
    euclid(0, 4); euclid(1, 16);
    tessera.rl_gaps[1] = 1;                            /* (T2 fills T1's gaps) */
    h2 = run(0, 2, &h1, &m2);
    CHECK(h2 == 24u && !(m2 & mk1) && (m2 | mk1) == 0xFFFFu, "Fill gaps T1: T2 only between T1's hits (%u in 2 bars, %04X, T1 %04X)",
          h2, m2, mk1);

    fresh();
    euclid(0, 16); euclid(1, 4);                       /* (T1 every sixteenth but T2's beats: rest T2's) */
    tessera.euclid[0].pulses = 16;
    tessera.rl_gaps[0] = 2;                            /* (T1 fills T2's gaps: T2 a later track, the bar before's) */
    run(0, 1, &h1, 0);
    {   uint32_t a = h1;
        run(1, 1, &h1, 0);
        CHECK(a == 16u && h1 == 12u, "Fill gaps T2 (a later track): the first bar all (%u), then T2's rests only (%u)", a, h1);
    }

    fresh();
    euclid(0, 16); euclid(1, 16);
    tessera.rl_room[1] = 1;                            /* (T2 makes room for T1) */
    trk[0].p[P_MUTE] = 1;                              /* (T1 silent) */
    h2 = run(0, 3, 0, 0);
    CHECK(h2 == 48u, "Make room T1: T1 silent, T2 all of it (%u of 48)", h2);
    trk[0].p[P_MUTE] = 0;
    run(3, 4, 0, 0);                                   /* (T1 busy: BUSY up) */
    h2 = run(7, 4, 0, 0);
    CHECK(h2 > 4u && h2 < 32u, "  T1 on every sixteenth: T2 thinned to about a quarter (%u of 64)", h2);
    trk[0].p[P_MUTE] = 1;
    run(11, 6, 0, 0);
    h2 = run(17, 2, 0, 0);
    CHECK(h2 >= 30u, "  T1 quiet again: T2 back (%u of 32)", h2);
    {   uint32_t a, b;
        fresh(); euclid(0, 16); euclid(1, 16); tessera.rl_room[1] = 1;
        run(0, 8, 0, 0); a = run(8, 2, 0, &m1);
        fresh(); euclid(0, 16); euclid(1, 16); tessera.rl_room[1] = 1;
        run(0, 8, 0, 0); b = run(8, 2, 0, &m2);
        CHECK(a == b && m1 == m2, "  the same each time (the SEED and the place: %u, %u)", a, b);
    }

    fresh();
    tessera.mode[1] = TESS_ENG_TURING;
    tessera.turing[1].len = 16; tessera.turing[1].prob = 100;
    tessera.mode[0] = TESS_ENG_OFF;
    {   uint32_t i, clash = 0, n = 0, off_clash = 0, off_n = 0;
        for (i = 0; i < 2u; i++) {
            uint32_t b, k;
            tessera.rl_avoid[1] = (uint8_t)(i ? 1u : 0u);
            for (b = 0; b < 8u; b++)
                for (k = 0; k < 16u; k++) {
                    place(b + 20u * i, k);
                    trk[0].seq_notes[0] = 60; trk[0].seq_n = 1;   /* (T1 holds middle C) */
                    tessera.hit[1] = 0;
                    tess_clock_step_body(&trk[1], 1);
                    if (tessera.hit[1]) {
                        uint32_t d = (uint32_t)((int32_t)tessera.last_note[1] - 60 + 120) % 12u;
                        if (i) n++, clash += d <= 2u || d >= 10u;
                        else off_n++, off_clash += d <= 2u || d >= 10u;
                    }
                    trk[1].seq_n = 0;
                }
        }
        CHECK(off_n > 20u && off_clash > 0u, "Keep out OFF: some of T2's notes a unison or a second with T1's C (%u of %u)",
              off_clash, off_n);
        CHECK(n > 20u && !clash, "Keep out T1: none of them (%u of %u)", clash, n);
    }
    trk[0].seq_n = 0;

    {   char v[12];
        const char *u = 0;
        song.sel = 1;
        tessera.mode[1] = TESS_ENG_EUCLID;
        CHECK(gen_sheet_rows() >= 3u && str_eq(sr.lb[sr.n - 3u], "Make room") && str_eq(sr.lb[sr.n - 1u], "Keep out"),
              "GEN sheet: Make room, Fill gaps, Keep out, last");
        tessera.rl_room[1] = 0;
        sr_x_turn(sr.n - 3u, 1);
        sr_x_v(v, sr.n - 3u);
        CHECK(tessera.rl_room[1] == 1u && str_eq(v, "T1"), "  turned: T1 (%s)", v);
        sr_x_turn(sr.n - 3u, 1);
        CHECK(tessera.rl_room[1] == 3u, "  its own track passed over (T3)");
        tessera.mode[1] = TESS_ENG_CHORD;
        gen_sheet_rows();
        CHECK(str_eq(sr.lb[sr.n - 1u], "Fill gaps"), "  CHORD: no Keep out");
        tessera.mode[1] = TESS_ENG_GRIDS;
        CHECK(!gen_sheet_rows() || !str_eq(sr.lb[sr.n - 1u], "Fill gaps"), "  ATLAS: none");
        (void)u;
    }

    {   uint32_t len;
        project_capture(&proj_scratch);
        proj_wire_gen++;
        tessera.rl_room[1] = 3; tessera.rl_gaps[4] = 1; tessera.rl_avoid[7] = 6;
        len = tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
        memset(tessera.rl_room, 0, sizeof tessera.rl_room);
        memset(tessera.rl_gaps, 0, sizeof tessera.rl_gaps);
        memset(tessera.rl_avoid, 0, sizeof tessera.rl_avoid);
        CHECK(tsp_valid(proj_wire_u.raw, len) && !project_restore_runtime(&proj_scratch), "saved (part %u)", (unsigned)TSP_TRREL);
        tsp_restore(proj_wire_u.raw);
        CHECK(tessera.rl_room[1] == 3u && tessera.rl_gaps[4] == 1u && tessera.rl_avoid[7] == 6u && !tessera.rl_room[0],
              "  loaded the same");
    }
    printf(fails ? "tm relate test: %d FAILED\n" : "tm relate test: ok\n", fails);
    return fails != 0;
}
