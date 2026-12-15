/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* GROW (Tessera MIDI's MODE; after jaseknighter's Flora for norns, an L-system sequencer): the generator on its own
 * (the rewriting read as it goes, F plays and G rests, + and - by ANGLE, [ and ] branches, | turned round, wrapping,
 * the same each time through, FLIP and MUTATE, a section), its knobs, the branch notes marked for VEL AT GEN, the
 * track saved and read back (the TURING byte and both marks: older firmware plays TURING), CELLS beside it, and PAT
 * GEN's slots. Built as Tessera MIDI */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY || !TESS_GROW
#error "tm_grow_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1, CORE_TRACKS=8)"
#endif

static int fails;
/* the GEN page drawn to $TM_GROW_PPM/<name>.ppm (only when it is set: a look at the picture) */
static void shot(const char *name)
{
    const char *dir = getenv("TM_GROW_PPM");
    char path[256];
    FILE *f;
    uint32_t i;
    if (!dir) return;
    ui.force = 1;
    for (i = 0; i < 80u; i++) frame();
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        fputc((c >> 11) * 255 / 31, f), fputc(((c >> 5) & 63) * 255 / 63, f), fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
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

/* a plant's first n steps: the degree played (or -1 a rest), and the branch depth + 1 (lit) */
static void walk(gen_grow_t *g, uint32_t n, int *deg, int *lit)
{
    gen_grow_start(g);
    for (uint32_t i = 0; i < n; i++) {
        gen_out_t o;
        memset(&o, 0, sizeof o);
        gen_grow_tick(g, &o);
        deg[i] = o.gate ? (int)g->deg : -1;
        if (lit) lit[i] = g->lit;
    }
}

static void gen_alone_test(void)
{
    gen_grow_t g;
    int d[64], l[64], e[64];
    uint32_t i, ok;
    memset(&g, 0, sizeof g);
    g.plant = 0, g.gens = 1, g.ang = 1;                      /* WEED once: F[+F]F[-F]F */
    walk(&g, 6, d, l);
    CHECK(d[0] == 7 && d[1] == 8 && d[2] == 7 && d[3] == 6 && d[4] == 7, "WEED, GEN 1: home, up a branch, back, down one, back");
    CHECK(l[0] == 1 && l[1] == 2 && l[2] == 1 && l[3] == 2 && l[4] == 1, "  the branches' notes marked (lit 2), the trunk's 1");
    CHECK(d[5] == 7 && g.n == 1u, "  read through: from the start again");
    {
        gen_out_t o;
        memset(&o, 0, sizeof o);
        gen_grow_start(&g);
        gen_grow_tick(&g, &o);
        CHECK(o.gate && o.note == 60u && o.vel == 108u && o.cv == (int16_t)(7u * 32767u / 20u), "  the home note: C4's octave, 108");
        memset(&o, 0, sizeof o);
        gen_grow_tick(&g, &o);
        CHECK(o.gate && o.note == 62u && o.vel == 96u, "  a branch a degree up, 96");
    }
    g.ang = 3;
    walk(&g, 4, d, NULL);
    CHECK(d[1] == 10 && d[3] == 4, "ANGLE 3: three degrees a turn");
    g.plant = 3, g.gens = 1, g.ang = 1;                      /* TWIG: G[+F]G[-F]+F */
    walk(&g, 5, d, NULL);
    CHECK(d[0] == -1 && d[1] == 8 && d[2] == -1 && d[3] == 6 && d[4] == 8, "TWIG: G rests, F plays");
    g.plant = 4, g.gens = 1, g.ang = 4;                      /* STAR: ++ a step, wrapping round 21 */
    walk(&g, 64, d, NULL);
    for (i = 0, ok = 1; i < 64u; i++) ok &= d[i] >= 0 && d[i] < (int)GEN_GW_RANGE;
    CHECK(ok, "STAR, ANGLE 4: every note inside the three octaves (wrapping)");
    {                                                        /* | turns + and - round: F++F++F|F-F++F's | then - goes up */
        gen_grow_t h;
        memset(&h, 0, sizeof h);
        h.plant = 4, h.gens = 1, h.ang = 1;
        walk(&h, 5, d, NULL);
        CHECK(d[1] == 9 && d[2] == 11 && d[3] == 11 && d[4] == 12, "  | turns the plant round: the - after it goes up");
    }
    g.plant = 2, g.gens = 4, g.ang = 2;                      /* the same each time through */
    walk(&g, 64, d, NULL);
    walk(&g, 64, e, NULL);
    CHECK(!memcmp(d, e, sizeof d), "FERN, GEN 4: the same notes from the start again");
    g.plant = 6, g.gens = 3, g.ang = 1;                      /* WILD's r and !: the same too */
    walk(&g, 64, d, NULL);
    walk(&g, 64, e, NULL);
    CHECK(!memcmp(d, e, sizeof d), "WILD: r and ! the same each time through");
    {
        gen_grow_t h = g;
        h.flip = 0xFFu;
        walk(&h, 64, e, NULL);
        CHECK(memcmp(d, e, sizeof d) != 0, "  FLIP: its turns otherwise");
    }
    {
        gen_grow_t h;
        uint32_t gens, len[GEN_GW_GMAX + 1u];
        memset(&h, 0, sizeof h);
        h.plant = 0, h.ang = 1;
        for (gens = 1; gens <= 3u; gens++) {                 /* WEED: five times longer a rewrite */
            h.gens = (uint8_t)gens;
            gen_grow_start(&h);
            for (len[gens] = 0;; len[gens]++) {
                gen_out_t o;
                gen_grow_tick(&h, &o);
                if (h.n == 1u && len[gens]) break;
            }
        }
        CHECK(len[1] == 5u && len[2] == 25u && len[3] == 125u, "GEN 1, 2, 3: WEED 5, 25, 125 steps round (%u %u %u)",
              len[1], len[2], len[3]);
        h.gens = 5, h.plant = 1;                             /* BUSH, GEN 5: 8^5 steps, read as it goes */
        gen_grow_start(&h);
        for (i = 0, ok = 1; i < 5000u; i++) {
            gen_out_t o;
            memset(&o, 0, sizeof o);
            gen_grow_tick(&h, &o);
            ok &= o.gate && h.lvl <= GEN_GW_GMAX && h.deg < GEN_GW_RANGE;
        }
        CHECK(ok && h.n == 5000u, "BUSH, GEN 5: 5000 steps on, every one a note, no level past 5");
    }
    {
        gen_grow_t h = g;
        uint32_t rr = 7u, f = h.flip;
        gen_grow_mutate(&h, 0u, &rr);
        CHECK(h.flip == f, "MUTATE 0: nothing");
        gen_grow_mutate(&h, 400u, &rr);
        CHECK(h.flip == (uint8_t)~f, "MUTATE all: every turn of eight turned round");
        gen_grow_fill(&h, 0u);
        CHECK(h.flip == 0u, "ROLL to seed 0: the plant as it is");
        gen_grow_fill(&h, 9u);
        f = h.flip;
        gen_grow_fill(&h, 9u);
        CHECK(h.flip == f, "  a seed, the same FLIP each time");
    }
    {
        gen_grow_t h, k;
        gen_sec_t s;
        memset(&h, 0, sizeof h);
        memset(&k, 0, sizeof k);
        h.plant = 5, h.gens = 4, h.ang = 3, h.flip = 0xA5u;
        memset(&s, 0, sizeof s);
        gen_grow_save(&h, &s);
        gen_grow_load(&k, &s);
        CHECK(k.plant == 5u && k.gens == 4u && k.ang == 3u && k.flip == 0xA5u, "a section's plant saved and read back");
    }
}

static void age_test(void)                                   /* AGE: the plant grows as it plays */
{
    gen_grow_t g;
    uint32_t i, k, len[8], n = 0, ok = 1;
    memset(&g, 0, sizeof g);
    g.plant = 0, g.gens = 1, g.ang = 1, g.age = 1;           /* WEED from GEN 1, a generation more each time through */
    gen_grow_start(&g);
    for (i = 0, k = 0, n = 0; k < 7u && i < 5000u; i++) {   /* each read-through's length: 5, 25, 125, 625, 3125, 5 */
        gen_out_t o;
        gen_grow_tick(&g, &o);
        if (g.n == 1u) {                                     /* (a read-through's first step) */
            if (k) len[k - 1u] = i - n;
            n = i, k++;
        }
    }
    CHECK(len[0] == 5u && len[1] == 25u && len[2] == 125u && len[3] == 625u && len[4] == 3125u,
          "AGE EVERY 1: GEN 1 grows each time through, 5 25 125 625 3125 steps (%u %u %u %u %u)",
          len[0], len[1], len[2], len[3], len[4]);
    CHECK(len[5] == 5u, "  past 5: a seedling at GEN 1 again (%u)", len[5]);
    n = 0;
    memset(&g, 0, sizeof g);
    g.plant = 0, g.gens = 2, g.ang = 1, g.age = 3;           /* EVERY 4: four times through at GEN 2, then GEN 3 */
    gen_grow_start(&g);
    for (i = 0; i < 4u * 25u; i++) {
        gen_out_t o;
        gen_grow_tick(&g, &o);
        ok &= gen_gw_gens(&g) == 2u;
    }
    {
        gen_out_t o;
        gen_grow_tick(&g, &o);
    }
    CHECK(ok && gen_gw_gens(&g) == 3u && g.grown == 1u, "AGE EVERY 4: four times at GEN 2, then GEN 3");
    gen_grow_start(&g);
    CHECK(g.grown == 0u && gen_gw_gens(&g) == 2u, "  from the start (PLAY): GEN 2 again");
    memset(&g, 0, sizeof g);
    g.plant = 0, g.gens = 2, g.ang = 1;                       /* AGE OFF: GEN 2 for ever */
    gen_grow_start(&g);
    for (i = 0, ok = 1; i < 500u; i++) {
        gen_out_t o;
        gen_grow_tick(&g, &o);
        ok &= gen_gw_gens(&g) == 2u;
        n += g.n == 1u;
    }
    CHECK(ok && n == 20u, "AGE OFF: the plant stays at GEN (20 times through in 500 steps)");
    {
        gen_grow_t h, k2;
        gen_sec_t s;
        memset(&h, 0, sizeof h);
        memset(&k2, 0, sizeof k2);
        h.plant = 3, h.gens = 2, h.ang = 4, h.age = 4;
        memset(&s, 0, sizeof s);
        gen_grow_save(&h, &s);
        gen_grow_load(&k2, &s);
        CHECK(k2.ang == 4u && k2.age == 4u, "a section keeps ANGLE and AGE");
    }
}

static void sheet_test(void)                                 /* the GEN sheet's Age row */
{
    uint32_t k;
    char b[16];
    tessera_reset();
    song.sel = 1;
    tessera_param_set(1, TX_MODE, TESS_ENG_GROW);
    CHECK(gen_sheet_rows() >= 1u && str_eq(sr.lb[0], "Age"), "GROW's GEN sheet: Age");
    sr_v(b, 0);
    CHECK(str_eq(b, "OFF"), "  OFF by default");
    for (k = 0; k < 3u; k++) sr_turn(0, 1);
    sr_v(b, 0);
    CHECK(str_eq(b, "EVERY 4") && tessera.grow[1].age == 3u, "  three clicks: EVERY 4 (%s)", b);
    for (k = 0; k < 9u; k++) sr_turn(0, 1);
    sr_v(b, 0);
    CHECK(str_eq(b, "EVERY 8"), "  at most EVERY 8");
}

static void track_test(void)
{
    uint32_t n;
    tessera_reset();
    tessera_param_set(2, TX_MODE, TESS_ENG_GROW);
    CHECK(tessera.mode[2] == TESS_ENG_GROW && TESS_ENG_GROW == 15u, "MODE GROW (15, Tessera MIDI's)");
    CHECK(!strcmp(TX_N_MODE[TESS_ENG_GROW], "GROW") && TX_DESC[TX_MODE].max >= TESS_ENG_GROW, "  named, in MODE's range");
    CHECK(tessera.grow[2].plant == 0u && tessera.grow[2].gens == 2u && tessera.grow[2].ang == 1u,
          "  WEED, GEN 2, ANGLE 1");
    song.sel = 2;
    tessera_knob(1, 1);
    CHECK(tessera.grow[2].plant == 1u, "PLANT up a click: BUSH");
    for (n = 0; n < 9u; n++) tessera_knob(1, 1);             /* (a click a turn, past the end) */
    CHECK(tessera.grow[2].plant == GEN_GW_PLANTS - 1u && !strcmp(tessera_grow_name(GEN_GW_PLANTS - 1u), "KOCH"),
          "  its last, KOCH");
    for (n = 0; n < 9u; n++) tessera_knob(2, 1);
    CHECK(tessera.grow[2].gens == GEN_GW_GMAX, "GEN up: 5 at most");
    for (n = 0; n < 9u; n++) tessera_knob(3, -1);
    CHECK(tessera.grow[2].ang == 1u, "ANGLE down: 1 at least");
    tessera_knob(3, 1);
    tessera_knob(1, -1);
    tessera_knob(1, -1);
    tessera.grow[2].flip = 0x3Cu;
    tessera.grow[2].age = 2u;
    {
        tessera_grow_t keep = tessera.grow[2];
        n = pack();
        tessera_reset();
        CHECK(!load(proj_wire_u.raw, n) && tessera.mode[2] == TESS_ENG_GROW, "saved and read back: GROW");
        CHECK(tessera.grow[2].plant == keep.plant && tessera.grow[2].gens == keep.gens &&
              tessera.grow[2].ang == keep.ang && tessera.grow[2].flip == keep.flip && tessera.grow[2].n == 0u &&
              tessera.grow[2].age == 2u, "  its PLANT, GEN, ANGLE, FLIP and AGE, from the start");
    }
    project_capture(&proj_scratch);                          /* the MODE byte as older firmware reads it */
    tessera_param_set(3, TX_MODE, TESS_ENG_CELLS);
    tessera.cells[3].rule = 2u;
    n = pack();
    tessera_reset();
    CHECK(!load(proj_wire_u.raw, n) && tessera.mode[2] == TESS_ENG_GROW && tessera.mode[3] == TESS_ENG_CELLS &&
          tessera.cells[3].rule == 2u, "GROW and CELLS side by side: each read back as itself");
    tessera_param_set(2, TX_MODE, TESS_ENG_TURING);
    n = pack();
    tessera_reset();
    CHECK(!load(proj_wire_u.raw, n) && tessera.mode[2] == TESS_ENG_TURING, "TURING saved after GROW: TURING (no mark)");
    tessera_reset();
    tessera_param_set(4, TX_MODE, TESS_ENG_EUCLID);
    n = pack();
    tessera_reset();
    CHECK(!load(proj_wire_u.raw, n) && tessera.mode[4] == TESS_ENG_EUCLID && tessera.grow[4].gens == 2u &&
          tessera.grow[4].ang == 1u, "a record without GROW: the defaults");
}

static void role_test(void)                                  /* the branch notes: VEL AT GEN's */
{
    uint32_t i, br = 0, tr = 0;
    tessera_reset();
    tessera_param_set(0, TX_MODE, TESS_ENG_GROW);
    tessera.grow[0].gens = 1;
    gen_grow_start(&tessera.grow[0]);
    for (i = 0; i < 10u; i++) {
        tess_clock_step_body(&trk[0], 0);
        if (tessera.grow[0].lit > 1u) br += tess_rl_now[0] == 1u;
        else if (tessera.grow[0].lit) tr += tess_rl_now[0] == 0u;
    }
    CHECK(br == 4u && tr == 6u, "VEL AT GEN: WEED's branch notes marked (4 of 10), the trunk's not (%u %u)", br, tr);
}

static void pattern_test(void)
{
    tessera_reset();
    tessera_param_set(1, TX_MODE, TESS_ENG_GROW);
    tessera.grow[1].plant = 2u;
    tessera_param_set(1, TX_PAT_GEN, 1);
    CHECK(tessera.pat_gen[1] == 1u && tessera_pg_mode(1, 3) == TESS_ENG_GROW, "PAT GEN: a pattern's slot says GROW");
    tessera_param_set(1, TX_MODE, TESS_ENG_CELLS);
    tessera_pg_store(1, 3);
    CHECK(tessera_pg_mode(1, 3) == TESS_ENG_CELLS, "  CELLS stored over it: CELLS");
    tessera_param_set(1, TX_MODE, TESS_ENG_GROW);
    tessera.grow[1].plant = 7u;
    tessera.grow[1].ang = 3u;
    tessera_pg_store(1, 4);
    tessera_param_set(1, TX_MODE, TESS_ENG_EUCLID);
    tessera_pg_load(1, 4);
    CHECK(tessera.mode[1] == TESS_ENG_GROW && tessera.grow[1].plant == 7u && tessera.grow[1].ang == 3u,
          "  a GROW pattern loaded: GROW, its PLANT and ANGLE");
}

static void picture_test(void)                               /* the GEN page: its columns and the plant */
{
    static const uint8_t P[][3] = {{0, 3, 1}, {1, 3, 1}, {2, 4, 2}, {3, 4, 1}, {4, 2, 2}, {5, 4, 1}, {6, 3, 1}, {7, 3, 1}};
    char name[32];
    tessera_reset();
    song.sel = 0;
    tessera_param_set(0, TX_MODE, TESS_ENG_GROW);
    go_title("GEN");
    CHECK(!ui.home && str_eq(cur_page()->title, "GEN"), "the GEN page in GROW");
    for (uint32_t i = 0; i < sizeof P / sizeof P[0]; i++) {
        tessera.grow[0].plant = P[i][0], tessera.grow[0].gens = P[i][1], tessera.grow[0].ang = P[i][2];
        gen_grow_start(&tessera.grow[0]);
        for (uint32_t k = 0; k < 40u; k++) {
            gen_out_t o;
            gen_grow_tick(&tessera.grow[0], &o);
        }
        snprintf(name, sizeof name, "grow_%s", tessera_grow_name(P[i][0]));
        shot(name);
    }
    tessera.grow[0].plant = 0, tessera.grow[0].gens = 2, tessera.grow[0].age = 1;   /* (AGE: grown to 3, "2>3") */
    gen_grow_start(&tessera.grow[0]);
    tessera.grow[0].grown = 1;
    gen_gw_walk(&tessera.grow[0]);
    shot("grow_age");
}

int main(void)
{
    ui_power_on();
    picture_test();
    gen_alone_test();
    age_test();
    sheet_test();
    track_test();
    role_test();
    pattern_test();
    printf(fails ? "tm grow test: %d failed\n" : "tm grow test: ok\n", fails);
    return fails != 0;
}
