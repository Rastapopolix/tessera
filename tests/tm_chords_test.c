/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's CHORD pages: CHORDS (CHORD, PROG USER: a chord's root and type, one added, copied, taken out) and
 * STEPS (MOVE BY STEPS: a transpose a strike), reached with SEQ, there only while their setting is on; the types saved
 * with the project. Built as Tessera MIDI by tests/run_tests.sh. TM_CHORDS_PPM=DIR: the pages' pictures there */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <stdlib.h>
static int cfails;
static void ccheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); cfails += !ok; }
static void shot(const char *name)
{
    const char *dir = getenv("TM_CHORDS_PPM");
    char path[256];
    FILE *f;
    uint32_t i;
    if (!dir) return;
    ui.force = 1;
    for (i = 0; i < 80u; i++) frame();                  /* (the message gone) */
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        fputc((c >> 11) * 255 / 31, f), fputc(((c >> 5) & 63) * 255 / 63, f), fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
static int on_page(const char *title) { return !ui.home && str_eq(cur_page()->title, title); }
/* SEQ tapped until the page `title` shows (at most 16 taps): 1 there */
static int seq_to(const char *title)
{
    for (uint32_t i = 0; i < 16u && !on_page(title); i++) press(B_SEQ);
    return on_page(title);
}
static gen_chord_t *cg(void) { return &tessera.chord[0]; }

int main(void)
{
    uint32_t n, i;
    ui_power_on();
    tessera_param_set(0, TX_MODE, TESS_ENG_CHORD);
    frame();
    ccheck("CHORD, PROG POP: no CHORDS page; STEPS (a step's TYPE, INV whatever MOVE BY says)",
           !seq_to("CHORDS") && ch_page_on(GR_CHSTEPS));

    tessera_param_set(0, TX_CH_PROG, GEN_CH_USER);
    tessera_chord_user_key(0, 60, 1);                   /* C F G: I IV V in C */
    tessera_chord_user_key(0, 65, 0);
    tessera_chord_user_key(0, 67, 0);
    press(B_HOME);
    ccheck("PROG USER: SEQ reaches CHORDS", seq_to("CHORDS"));
    turn(EN_K1, 1);
    turn(EN_K2, 1);
    ccheck("K1 the second chord, K2 its root a degree up (IV to V)",
           ch_card_at() == 1u && cg()->user[1] == 4 && cg()->user[0] == 0 && cg()->user[2] == 4);
    turn(EN_K3, 1);
    turn(EN_K3, 1);
    ccheck("K3 its type: AUTO, then two up", cg()->uq[1] == CH_DIA7 && !cg()->uq[0]);
    for (i = 0; i < 40u; i++) turn(EN_K3, -1);
    ccheck("K3 left stops at AUTO", !cg()->uq[1]);
    for (i = 0; i < CH_MAJ7; i++) turn(EN_K3, 1);
    shot("chords");
    for (i = 0; i < 10u; i++) turn(EN_K1, 1);
    ccheck("K1 stops on \"+\", after the last", ch_card_at() == 3u && cg()->ulen == 3u);
    turn(EN_K2, 1);
    ccheck("a turn on \"+\": a chord added, a fourth above the last, AUTO",
           cg()->ulen == 4u && cg()->user[3] == (4u + 3u) % 7u && !cg()->uq[3] && ch_card_at() == 3u);
    turn(EN_K4, -1);
    ccheck("K4 left: the last chord gone", cg()->ulen == 3u);
    for (i = 0; i < 12u; i++) turn(EN_K4, 1);
    ccheck("K4 right: up to eight", cg()->ulen == 8u);
    for (i = 0; i < 12u; i++) turn(EN_K1, 1);
    ccheck("eight: K1 stops on the eighth, no \"+\"", ch_card_at() == 7u);
    shot("chords8");
    for (i = 0; i < 12u; i++) turn(EN_K4, -1);
    ccheck("one chord always stays", cg()->ulen == 1u);

    tessera_chord_user_key(0, 60, 1);
    tessera_chord_user_key(0, 65, 0);
    tessera_chord_user_key(0, 67, 0);
    cg()->uq[1] = CH_MIN7;
    cg()->rot = 1;                                      /* (EVOLVE's turn: it plays IV V I) */
    frame();
    for (i = 0; i < 12u; i++) turn(EN_K1, -1);
    turn(EN_K2, 1);
    ccheck("after EVOLVE's turn the cards edit in the order shown",
           !cg()->rot && cg()->user[0] == 4 && cg()->uq[0] == CH_MIN7 && cg()->user[1] == 4 && cg()->user[2] == 0);
    hold(B_OCTUP);
    ccheck("OCT+ held: the chords' sheet", pop.on == POP_SHEET);
    sheet_do("Copy chord");
    ccheck("Copy chord: the chord again after itself, type and all",
           cg()->ulen == 4u && cg()->user[1] == 4 && cg()->uq[1] == CH_MIN7 && ch_card_at() == 1u);
    press(B_OCTDN);
    hold(B_OCTUP);
    sheet_do("Delete chord");
    ccheck("Delete chord: taken out", cg()->ulen == 3u && cg()->user[1] == 4 && cg()->uq[1] == 0 && cg()->user[2] == 0);
    press(B_OCTDN);

    /* saved with the project (TSP_CHQUAL) */
    cg()->uq[2] = CH_SUS4;
    tessera.ch_stp[0][1] = 5;
    project_save(1);
    cg()->uq[2] = 0, cg()->ulen = 1, tessera.ch_stp[0][1] = 0;
    project_load(1);
    for (i = 0; i < 40u; i++) { events_block(CTL); frame(); }   /* (a load may finish in the audio ISR's blocks) */
    ccheck("saved with the project: three chords, a SUS4, a step of +5",
           cg()->ulen == 3u && cg()->uq[2] == CH_SUS4 && tessera.ch_stp[0][1] == 5);
    tessera.ch_stp[0][1] = 0;

    /* STEPS */
    tessera_param_set(0, TX_CH_HIT, GEN_CH_OFF);
    tessera_param_set(0, TX_CH_BY, TESS_CB_STEPS);
    press(B_HOME);
    ccheck("MOVE BY STEPS: SEQ reaches STEPS", seq_to("STEPS"));
    turn(EN_K1, 1);
    turn(EN_K1, 1);
    for (i = 0; i < 2u; i++) turn(EN_K2, 1);
    turn(EN_K1, 1);
    turn(EN_K2, -1);
    ccheck("K1 the step, K2 its transpose: 0 0 +2 -1",
           !tessera.ch_stp[0][0] && !tessera.ch_stp[0][1] && tessera.ch_stp[0][2] == 2 && tessera.ch_stp[0][3] == -1);
    for (i = 0; i < 40u; i++) turn(EN_K2, -1);
    ccheck("K2 stops at -12", tessera.ch_stp[0][3] == -12);
    for (i = 0; i < 11u; i++) turn(EN_K2, 1);
    turn(EN_K3, 1);
    turn(EN_K3, 1);
    ccheck("K3 the length: 6", tessera_param_get(0, TX_CH_SLEN) == 6);
    turn(EN_K4, 1);
    ccheck("K4 right: scale degrees", tessera.ch_odeg[0] == 1u);
    turn(EN_K4, -1);
    ccheck("K4 left: semitones", !tessera.ch_odeg[0]);
    shot("steps");
    for (i = 0; i < 30u; i++) turn(EN_K3, 1);
    for (i = 0; i < 30u; i++) turn(EN_K1, 1);
    ccheck("16 steps at most, K1 on the last", tessera_param_get(0, TX_CH_SLEN) == 16 && ch_step_at() == 15u);
    shot("steps16");
    for (i = 0; i < 30u; i++) turn(EN_K3, -1);
    ccheck("a length of 1: K1's place kept inside", tessera_param_get(0, TX_CH_SLEN) == 1 && !ch_step_at());
    hold(B_OCTUP);
    sheet_do("All steps to 0");
    for (i = n = 0; i < TESS_CH_SLEN; i++) n |= tessera.ch_stp[0][i] != 0;
    ccheck("OCT+ held: All steps to 0", !n);

    tessera_param_set(0, TX_CH_BY, TESS_CB_UP2);
    press(B_HOME);
    ccheck("MOVE BY off STEPS: the page stays, TRANS dim (its TYPE and INV still play)", ch_page_on(GR_CHSTEPS));
    tessera_param_set(0, TX_MODE, TESS_ENG_OFF);
    press(B_HOME);
    ccheck("not a CHORD track: neither page", !seq_to("CHORDS") && !seq_to("STEPS"));

    printf("tm chords test: %s\n", cfails ? "FAILED" : "ok");
    return cfails != 0;
}
