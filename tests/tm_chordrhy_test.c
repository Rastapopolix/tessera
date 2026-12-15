/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's CHORD START and RHYTHM: START the chord the progression begins on (gen_chord_t.rot, kept when USER is
 * played in), RHYTHM the chords' lengths (EVEN as before, 2-1-1, 1-1-2, 3-1, PUSH), both on the GEN sheet, RHYTHM saved
 * in TSP_CHRD. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int cfails;
static void ccheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); cfails += !ok; }

/* a POP chord pad of BARS 1 (16 steps a bar), RHYTHM r, HIT h: the steps its chord changes on in the first n steps
 * (at most 8), and where it strikes */
static uint32_t changes(uint32_t r, uint32_t h, uint32_t n, uint32_t *at, uint32_t *strikes)
{
    gen_chord_t g;
    gen_clock_t clk = {0, 16, 0};
    gen_out_t out;
    uint32_t i, k = 0, last = 0xFFu;
    memset(&g, 0, sizeof g);
    g.prog = GEN_CH_POP, g.bars = 1, g.hit = (uint8_t)h, g.rhy = (uint8_t)r;
    *strikes = 0;
    for (i = 0; i < n; i++) {
        memset(&out, 0, sizeof out);
        gen_chord_tick(&g, &clk, &out);
        if (g.idx != last) {
            if (last != 0xFFu && k < 8u) at[k++] = i;
            last = g.idx;
        }
        if (out.gate && i < 32u) *strikes |= 1u << i;
    }
    return k;
}
static int seq_is(const uint32_t *at, uint32_t k, const uint32_t *want, uint32_t n)
{
    if (k < n) return 0;
    for (uint32_t i = 0; i < n; i++)
        if (at[i] != want[i]) return 0;
    return 1;
}

int main(void)
{
    uint32_t at[8], k, s, i;
    static const uint32_t EVEN[] = {16, 32, 48, 64}, LSS[] = {16, 24, 32, 48, 56, 64}, SSL[] = {8, 16, 32, 40, 48, 64};
    static const uint32_t LS[] = {24, 32, 56, 64}, PUSH[] = {12, 28, 44, 60};

    k = changes(GEN_CH_EVEN, GEN_CH_HOLD, 80, at, &s);
    ccheck("EVEN: a chord a bar, as before RHYTHM", seq_is(at, k, EVEN, 4) && s == (1u | 1u << 16));
    k = changes(GEN_CH_LSS, GEN_CH_HOLD, 80, at, &s);
    ccheck("2-1-1: a bar, half, half (two bars a pattern)", seq_is(at, k, LSS, 6) && s == (1u | 1u << 16 | 1u << 24));
    k = changes(GEN_CH_SSL, GEN_CH_HOLD, 80, at, &s);
    ccheck("1-1-2: half, half, a bar", seq_is(at, k, SSL, 6));
    k = changes(GEN_CH_LS, GEN_CH_HOLD, 80, at, &s);
    ccheck("3-1: a bar and a half, half", seq_is(at, k, LS, 4) && s == (1u | 1u << 24));
    k = changes(GEN_CH_PUSH, GEN_CH_HOLD, 80, at, &s);
    ccheck("PUSH: each change a beat early, the first struck on step 1", seq_is(at, k, PUSH, 4) && s == (1u | 1u << 12 | 1u << 28));
    k = changes(GEN_CH_PUSH, GEN_CH_BEAT, 40, at, &s);
    ccheck("PUSH, HIT BEAT: still struck on the beats", s == (1u | 1u << 4 | 1u << 8 | 1u << 12 | 1u << 16 | 1u << 20 |
                                                          1u << 24 | 1u << 28));
    {   /* (POP's I V vi IV in 2-1-1: the chords in their order) */
        gen_chord_t g;
        gen_clock_t clk = {0, 16, 0};
        gen_out_t out;
        uint32_t deg[6], n = 0, last = 0xFFu;
        memset(&g, 0, sizeof g);
        g.prog = GEN_CH_POP, g.bars = 1, g.rhy = GEN_CH_LSS;
        for (i = 0; i < 96u && n < 6u; i++) {
            gen_chord_tick(&g, &clk, &out);
            if (i == 0 || g.idx != last) deg[n++] = g.deg, last = g.idx;
        }
        ccheck("2-1-1 over POP: I V vi IV I V, every chord in turn",
               n == 6 && deg[0] == 0 && deg[1] == 4 && deg[2] == 5 && deg[3] == 3 && deg[4] == 0 && deg[5] == 4);
    }

    ui_power_on();
    tessera_param_set(0, TX_MODE, TESS_ENG_CHORD);
    tessera_param_set(0, TX_CH_PROG, GEN_CH_POP);
    tessera_param_set(0, TX_CH_START, 2);
    ccheck("START 2: the chord's ROT", tessera.chord[0].rot == 2u && tessera_param_get(0, TX_CH_START) == 2);
    {
        gen_clock_t clk = {0, 16, 0};
        gen_out_t out;
        gen_chord_start(&tessera.chord[0]);
        gen_chord_tick(&tessera.chord[0], &clk, &out);
        ccheck("POP from START 2: vi first (vi IV I V)", tessera.chord[0].deg == 5u);
    }
    tessera_param_set(0, TX_CH_START, 99);
    tessera_param_set(0, TX_CH_RHY, 99);
    ccheck("START 0..7, RHYTHM EVEN..PUSH", tessera.chord[0].rot == 7u && tessera.chord[0].rhy == GEN_CH_PUSH);
    tessera_param_set(0, TX_CH_START, 1);
    tessera_param_set(0, TX_CH_PROG, GEN_CH_USER);
    tessera_chord_user_key(0, 60, 1);
    tessera_chord_user_key(0, 65, 0);
    ccheck("USER played in: START kept", tessera.chord[0].rot == 1u);
    {
        uint32_t r = 1;
        tessera_param_set(0, TX_CH_PROG, GEN_CH_POP);
        gen_chord_mutate(&tessera.chord[0], 100, &r);
        ccheck("EVOLVE still turns it", tessera.chord[0].rot == 2u);
    }
    ccheck("both have a name and help (the reference)", pid_find(PID_TESS(TX_CH_START)) && pid_find(PID_TESS(TX_CH_RHY)) &&
           str_eq(pid_find(PID_TESS(TX_CH_RHY))->name, "CHORD RHYTHM"));

    /* saved with the project: START in the record, RHYTHM in TSP_CHRD */
    tessera_param_set(0, TX_CH_START, 3);
    tessera_param_set(0, TX_CH_RHY, GEN_CH_LS);
    tessera.chord[5].rhy = GEN_CH_PUSH;
    project_save(1);
    tessera.chord[0].rot = 0, tessera.chord[0].rhy = 0, tessera.chord[5].rhy = 0;
    project_load(1);
    for (i = 0; i < 40u; i++) { events_block(CTL); frame(); }   /* (a load may finish in the audio ISR's blocks) */
    ccheck("saved: START 3, RHYTHM 3-1, track 6's PUSH",
           tessera.chord[0].rot == 3u && tessera.chord[0].rhy == GEN_CH_LS && tessera.chord[5].rhy == GEN_CH_PUSH);
    tessera.chord[0].rhy = 0, tessera.chord[5].rhy = 0;
    project_save(2);
    tessera.chord[0].rhy = GEN_CH_SSL;
    project_load(2);
    for (i = 0; i < 40u; i++) { events_block(CTL); frame(); }
    ccheck("all EVEN: none saved, a load plays EVEN", !tessera.chord[0].rhy);

    printf("tm chord rhythm test: %s\n", cfails ? "FAILED" : "ok");
    return cfails != 0;
}
