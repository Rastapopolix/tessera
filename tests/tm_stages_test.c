/* SPDX-License-Identifier: GPL-3.0-only */
/* MODS > STAGES (cord.c stg_at, the source STAGES): OFF reads 0; 3..8 values played in turn from PLAY, one stage EVERY
 * 1/16 .. 4 bars, a SKIP stage passed over; stopped, the first stage's; the page's knobs; saved only when on, and a
 * record without it reads as OFF; a STAGES cord kept out of TSP_CORDS in an 8-track build (the FM-1 doesn't know the
 * code). Built as Tessera MIDI and as Cosmati by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

static int fails;
static void scheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }

static uint32_t rt_pack(void)
{
    project_capture(&proj_scratch);
    proj_wire_gen++;
    return tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
}
static int rt_load(const uint8_t *raw, uint32_t len)   /* 0 loaded */
{
    if (!tsp_valid(raw, len)) return 1;
    if (project_restore_runtime(&proj_scratch)) return 1;
    tsp_restore(raw);
    ui.force = 1;
    return 0;
}
static void at(uint32_t sixteenth)                     /* the transport that many sixteenths after PLAY */
{
    uint32_t beat = seq_beat_samples();
    bar_n = sixteenth / 16u;
    beat_n = sixteenth / 4u % 4u;
    beat_pos = sixteenth % 4u * beat / 4u + 1u;
}
static uint32_t stg_page(void)
{
    uint32_t k;
    for (k = 0; k < NPAGES && PAGES[k].graph != GR_STAGES; k++) {}
    return k;
}

static void kn(uint32_t k, int32_t s)                /* KNOB k+1, s slow detents */
{
    for (; s; s += s > 0 ? -1 : 1) turn(EN_K1 + k, s > 0 ? 1 : -1);
}

static uint8_t rec[TSP_MAX];

int main(void)
{
    uint32_t len, k;
    ui_power_on();
    tessera_ensure_init();
    scheck("power-on: OFF, a stage a beat, values rising 0..127",
           !tessera.stg_n && tessera.stg_every == 2u && !tessera.stg_val[0] && tessera.stg_val[7] == 127u);
    song.playing = 1;
    at(5);
    scheck("OFF: STAGES reads 0", cord_src(CS_STAGES, 0) == 0);
    tessera.stg_n = 4; tessera.stg_every = 0;           /* 1/16: a stage a sixteenth */
    tessera.stg_val[0] = 0; tessera.stg_val[1] = 127; tessera.stg_val[2] = TESS_STG_SKIP; tessera.stg_val[3] = 64;
    at(0); scheck("4 stages at 1/16: the first at PLAY", cord_src(CS_STAGES, 0) == 0);
    at(1); scheck("the second a sixteenth on (127: full)", cord_src(CS_STAGES, 0) == 32767);
    at(2); scheck("the third SKIP: passed over, the fourth plays", cord_src(CS_STAGES, 0) == 64 * 32767 / 127);
    at(3); scheck("a loop of 3: round to the first", cord_src(CS_STAGES, 0) == 0);
    at(4); scheck("then the second again", cord_src(CS_STAGES, 0) == 32767);
    tessera.stg_every = 4;                              /* 1 BAR */
    at(15); scheck("EVERY 1 BAR: the first all through bar 1", cord_src(CS_STAGES, 0) == 0);
    at(16); scheck("the second from bar 2", cord_src(CS_STAGES, 0) == 32767);
    tessera.stg_every = 6;                              /* 4 BAR */
    at(63); scheck("EVERY 4 BAR: the first to bar 4's end", cord_src(CS_STAGES, 0) == 0);
    at(64); scheck("the second from bar 5", cord_src(CS_STAGES, 0) == 32767);
    song.playing = 0;
    tessera.stg_val[0] = TESS_STG_SKIP;
    scheck("stopped: the first stage that plays", cord_src(CS_STAGES, 0) == 32767);
    song.playing = 1;
    for (k = 0; k < 4u; k++) tessera.stg_val[k] = TESS_STG_SKIP;
    scheck("all SKIP: 0", cord_src(CS_STAGES, 0) == 0);

    {
        cord_t c = {0};
        uint32_t tr = 0;
        c.src = CS_STAGES;
        scheck("MODS' list: STAGES its last (but BREATH)", cu_src_of(&c) == CU_NSRC - 1u - TESS_BREATH && cu_src_at(CU_NSRC - 1u - TESS_BREATH, &tr) == CS_STAGES);
    }
    k = stg_page();
    scheck("a STAGES page in MOD's family", k < NPAGES && str_eq(PAGES[k].title, "STAGES") && PAGES[k].fam == FAM_LFO);
    go_title("STAGES");
    tessera.stg_n = 0; tessera.stg_sel = 0; tessera.stg_every = 2;
    kn(0, 1);
    scheck("KNOB 1 right from OFF: 3 stages", tessera.stg_n == 3u);
    kn(0, 9);
    scheck("to 8 at most", tessera.stg_n == 8u);
    kn(2, 3);
    scheck("KNOB 3: stage 4 shown", tessera.stg_sel == 3u);
    tessera.stg_val[3] = 2;
    kn(3, -1); kn(3, -1); kn(3, -1);
    scheck("KNOB 4 below 0: SKIP", tessera.stg_val[3] == TESS_STG_SKIP);
    kn(3, 1);
    scheck("and right from SKIP: 0", tessera.stg_val[3] == 0u);
    kn(1, 2);
    scheck("KNOB 2: EVERY 1/4 to 1 BAR", tessera.stg_every == 4u);
    kn(0, -9);
    scheck("KNOB 1 left past 3: OFF", tessera.stg_n == 0u);
    frame();

    tessera.stg_n = 5; tessera.stg_every = 3;
    for (k = 0; k < TESS_STG_N; k++) tessera.stg_val[k] = (uint8_t)(k * 10u);
    tessera.stg_val[2] = TESS_STG_SKIP;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.stg_n = 0; tessera.stg_every = 0; memset(tessera.stg_val, 9, sizeof tessera.stg_val);
    scheck("saved and read back: 5 stages, EVERY 1/2, the values and the SKIP",
           len && !rt_load(rec, len) && tsp_seen.at[TSP_STAGES] && tessera.stg_n == 5u && tessera.stg_every == 3u &&
           tessera.stg_val[1] == 10u && tessera.stg_val[2] == TESS_STG_SKIP && tessera.stg_val[7] == 70u);
    tessera.stg_n = 0;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.stg_n = 6;
    scheck("OFF: no part saved, and a record without it reads as OFF",
           len && !rt_load(rec, len) && !tsp_seen.at[TSP_STAGES] && !tessera.stg_n && tessera.stg_every == 2u);
#if CORE_TRACKS > 4
    {
        uint8_t c[6] = {CS_STAGES, 0, 0, 0, 0, 0};
        scheck("a STAGES cord: kept out of TSP_CORDS (the FM-1 doesn't know it)", xt_cord_out(c) == 1u);
    }
#endif
    printf(fails ? "stages test FAILED (%d)\n" : "stages test passed\n", fails);
    return fails != 0;
}
