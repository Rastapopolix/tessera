/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* CELLS (Tessera MIDI's MODE; after Anemoia's TREE, HijolGit/Anemoia): the generator on its own (a row a generation,
 * the crowd's height and velocity, dead or stuck rows sown anew, the seed's first row, MUTATE), its knobs, the track
 * saved and read back (the TURING byte and the mark: older firmware plays TURING), a record without CELLS, and PAT
 * GEN's slots. Built as Tessera MIDI */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY || !TESS_CELLS
#error "tm_cells_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1, CORE_TRACKS=8)"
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

static void gen_alone_test(void)
{
    gen_cells_t g;
    gen_out_t o;
    uint32_t rnd = 1234u, i, notes = 0, ok = 1, row1;
    memset(&g, 0, sizeof g);
    g.rule = 6u, g.dens = GEN_CL_DENS, g.span = 2u;
    gen_cells_fill(&g, 77u);
    CHECK(g.row0 != 0u, "the seed sows a first row");
    {
        gen_cells_t h = g;
        gen_cells_fill(&h, 77u);
        CHECK(h.row0 == g.row0, "  the same seed, the same row");
        gen_cells_fill(&h, 78u);
        CHECK(h.row0 != g.row0, "  another seed, another row");
    }
    gen_cells_start(&g);
    for (i = 0; i < GEN_CL_W; i++) {                       /* the first row plays as sown */
        memset(&o, 0, sizeof o);
        gen_cells_tick(&g, &o, &rnd);
        if (o.gate != ((g.row0 >> i) & 1u)) ok = 0;
        if (o.gate) {
            notes++;
            if (o.vel < 80u || o.vel > 120u || o.note < 48u || o.note > 48u + 24u + 11u || g.lit < 1u || g.lit > 5u) ok = 0;
        }
    }
    CHECK(ok && notes, "the first row: a live cell a note, its crowd 1..5, velocity 80..120, SPAN 2's notes");
    CHECK(g.gen == 0u && g.row == g.row0, "  no generation before the row has played");
    memset(&o, 0, sizeof o);
    gen_cells_tick(&g, &o, &rnd);
    row1 = g.row;
    CHECK(g.hist[0] == g.row0 && row1 != g.row0, "round once: the next generation (the old row in the history)");
    {                                                        /* rule 90 by hand on the ring */
        gen_cells_t h;
        uint32_t nx = 0;
        memset(&h, 0, sizeof h);
        h.rule = 4u, h.dens = 30u, h.span = 1u, h.row0 = 0x0100u;
        gen_cells_start(&h);
        for (i = 0; i <= GEN_CL_W; i++) gen_cells_tick(&h, &o, &rnd);
        for (i = 0; i < GEN_CL_W; i++)
            nx |= (((0x0100u >> ((i + 15u) % 16u)) ^ (0x0100u >> ((i + 1u) % 16u))) & 1u) << i;
        CHECK(h.row == nx && nx == 0x0280u, "RULE 90: a cell's neighbours XORed (0x0100 to 0x0280)");
    }
    {                                                        /* rule 184 on a full row: stuck, sown anew */
        gen_cells_t h;
        memset(&h, 0, sizeof h);
        h.rule = 8u, h.dens = 30u, h.span = 1u, h.row0 = 0xFFFFu;
        gen_cells_start(&h);
        for (i = 0; i <= GEN_CL_W; i++) gen_cells_tick(&h, &o, &rnd);
        CHECK(h.row != 0xFFFFu && h.row && h.gen == 0u, "a stuck row sown anew (the generation count from 0)");
    }
    {                                                        /* a lone cell: crowd 1, the bottom note, quiet */
        gen_cells_t h;
        memset(&h, 0, sizeof h);
        h.rule = 6u, h.dens = 30u, h.span = 3u, h.row0 = 1u;
        gen_cells_start(&h);
        memset(&o, 0, sizeof o);
        gen_cells_tick(&h, &o, &rnd);
        CHECK(o.gate && o.note == 48u && o.vel == 80u && o.cv == 0, "a lone cell: the bottom note, velocity 80");
        h.row0 = 0xC007u;                /* (cells 0,1,2 and 14,15: cell 0's crowd 5) */
        gen_cells_start(&h);
        memset(&o, 0, sizeof o);
        gen_cells_tick(&h, &o, &rnd);
        CHECK(o.gate && o.vel == 120u && o.note == 48u + 36u && o.cv == 32767, "  crowd 5, SPAN 3: three octaves up, 120");
    }
    {
        gen_cells_t h = g;
        uint32_t r0 = h.row0, rr = 99u;
        gen_cells_mutate(&h, 0u, &rr);
        CHECK(h.row0 == r0, "MUTATE 0: nothing");
        gen_cells_mutate(&h, 400u, &rr);
        CHECK(h.row0 == (uint16_t)~r0 && h.row0, "MUTATE all: every cell turned, the first row too");
    }
    {
        gen_cells_t h, k;
        gen_sec_t s;
        memset(&h, 0, sizeof h);
        memset(&k, 0, sizeof k);
        h.rule = 3u, h.dens = 55u, h.span = 3u, h.row0 = 0x1234u;
        memset(&s, 0, sizeof s);
        gen_cells_save(&h, &s);
        gen_cells_load(&k, &s);
        CHECK(k.rule == 3u && k.dens == 55u && k.span == 3u && k.row0 == 0x1234u, "a section's cells saved and read back");
    }
}

static void track_test(void)
{
    uint32_t n;
    tessera_reset();
    tessera_param_set(2, TX_MODE, TESS_ENG_CELLS);
    CHECK(tessera.mode[2] == TESS_ENG_CELLS && TESS_ENG_CELLS == 14u, "MODE CELLS (14, Tessera MIDI's)");
    CHECK(!strcmp(TX_N_MODE[TESS_ENG_CELLS], "CELLS") && TX_DESC[TX_MODE].max >= TESS_ENG_CELLS, "  named, in MODE's range");
    CHECK(tessera.cells[2].rule == TESS_CL_RULE0 && tessera.cells[2].span == TESS_CL_SPAN0 &&
          tessera.cells[2].dens == GEN_CL_DENS && tessera.cells[2].row0, "  RULE 110, DENS 30 %%, SPAN 2, a row sown");
    song.sel = 2;
    tessera_knob(1, 1);
    CHECK(tessera.cells[2].rule == 7u, "RULE up a click: 150");
    tessera_knob(1, 50);
    CHECK(tessera.cells[2].rule == GEN_CL_RULES - 1u, "  its top 184");
    tessera_knob(2, -100);
    CHECK(tessera.cells[2].dens == 1u, "DENS down: 1 %%");
    tessera_knob(2, 49);
    tessera_knob(3, -1);
    CHECK(tessera.cells[2].dens == 50u && tessera.cells[2].span == 1u, "DENS 50 %%, SPAN 1");
    {
        tessera_cells_t keep = tessera.cells[2];
        n = pack();
        tessera_reset();
        CHECK(!load(proj_wire_u.raw, n) && tessera.mode[2] == TESS_ENG_CELLS, "saved and read back: CELLS");
        CHECK(tessera.cells[2].rule == keep.rule && tessera.cells[2].dens == keep.dens &&
              tessera.cells[2].span == keep.span && tessera.cells[2].row0 == keep.row0 &&
              tessera.cells[2].row == keep.row0 && tessera.cells[2].pos == 0u, "  its RULE, DENS, SPAN and first row");
    }
    tessera_param_set(2, TX_MODE, TESS_ENG_TURING);
    n = pack();
    tessera_reset();
    CHECK(!load(proj_wire_u.raw, n) && tessera.mode[2] == TESS_ENG_TURING, "TURING saved after CELLS: TURING (no mark)");
    tessera_reset();
    tessera_param_set(4, TX_MODE, TESS_ENG_EUCLID);
    n = pack();
    tessera_reset();
    CHECK(!load(proj_wire_u.raw, n) && tessera.mode[4] == TESS_ENG_EUCLID && tessera.cells[4].rule == TESS_CL_RULE0 &&
          tessera.cells[4].dens == GEN_CL_DENS && tessera.cells[4].row0, "a record without CELLS: the defaults");
}

static void role_test(void)                                  /* VEL AT GEN: the newborn cells */
{
    uint32_t i, born = 0, bad = 0, notes = 0;
    tessera_reset();
    tessera_param_set(0, TX_MODE, TESS_ENG_CELLS);
    tessera.cells[0].rule = 4u, tessera.cells[0].row0 = 0x0100u;   /* (RULE 90 from one cell: rows that change) */
    gen_cells_start(&tessera.cells[0]);
    for (i = 0; i < 4u * GEN_CL_W; i++) {
        const gen_cells_t *g = &tessera.cells[0];
        uint32_t p, nb;
        tess_clock_step_body(&trk[0], 0);
        if (!g->lit) continue;
        notes++;
        p = (g->pos + GEN_CL_W - 1u) % GEN_CL_W;
        nb = g->gen && !(g->hist[0] >> p & 1u);
        born += nb;
        bad += (tess_rl_now[0] != 0u) != nb;
    }
    CHECK(notes && born && born < notes && !bad, "VEL AT GEN: the newborn cells marked, the rest not (%u of %u)", born, notes);
}

static void pattern_test(void)
{
    tessera_reset();
    tessera_param_set(1, TX_MODE, TESS_ENG_CELLS);
    tessera.cells[1].rule = 2u;
    tessera_param_set(1, TX_PAT_GEN, 1);
    CHECK(tessera.pat_gen[1] == 1u && tessera_pg_mode(1, 3) == TESS_ENG_CELLS, "PAT GEN: a pattern's slot says CELLS");
    tessera_param_set(1, TX_MODE, TESS_ENG_TURING);
    tessera_pg_store(1, 3);
    CHECK(tessera_pg_mode(1, 3) == TESS_ENG_TURING, "  TURING stored over it: TURING");
    tessera_param_set(1, TX_MODE, TESS_ENG_CELLS);
    tessera.cells[1].rule = 5u;
    tessera_pg_store(1, 4);
    tessera_param_set(1, TX_MODE, TESS_ENG_EUCLID);
    tessera_pg_load(1, 4);
    CHECK(tessera.mode[1] == TESS_ENG_CELLS && tessera.cells[1].rule == 5u, "  a CELLS pattern loaded: CELLS, its RULE");
}

int main(void)
{
    ui_power_on();
    gen_alone_test();
    track_test();
    role_test();
    pattern_test();
    printf(fails ? "tm cells test: %d failed\n" : "tm cells test: ok\n", fails);
    return fails != 0;
}
