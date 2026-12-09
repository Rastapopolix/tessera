/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's "Roll the form" (planner.c tessera_form_roll; GLO > PIECE, OCT+ held, its sheet): the CHAIN, ENTRIES,
 * PIECE and ENERGY settings drawn inside their ranges, the same seed the same draw, a LENGTH only where it was FREE, the
 * tracks untouched; Undo puts back what was there, once. CHAIN's sheet: a dub FORM (8-track builds). Built as Tessera MIDI and as Cosmati by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESS_LFORM
#error "tm_formroll_test.c: build as Tessera MIDI or an 8-track build (TESS_LFORM)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

int main(void)
{
    uint8_t a[8];
    int ok = 1;
    ui_power_on();
    tessera_reset();
    go_title("PIECE");
    frame();
    hold(B_OCTUP);
    CHECK(pop.on == POP_SHEET && str_eq(pop.title, "Piece") && pop.n == 2u && str_eq(pop.rows[0].label, "Roll the form"),
          "PIECE, OCT+ held: its sheet, Roll the form, Undo roll");
    press(B_OCTUP);
    frame();
    CHECK(tessera.fc_form >= 1u && tessera.et_amount >= 25u && tessera.et_amount <= 75u && tessera.pl_length >= 7u &&
          tessera.pl_length <= 11u && tessera.pl_shape <= PL_FLAT && tessera.en_arc >= 15u && tessera.en_arc <= 70u,
          "OCT+: rolled (FORM %u, ENTRIES %u, LENGTH %u, SHAPE %u, ARC %u)", tessera.fc_form, tessera.et_amount,
          tessera.pl_length, tessera.pl_shape, tessera.en_arc);
    CHECK(tessera_form_unroll() && !tessera.fc_form && !tessera.et_amount && !tessera.pl_length && !tessera.en_arc,
          "Undo: all back as they were");
    CHECK(!tessera_form_unroll(), "  once");
    tessera.pl_length = 3;
    for (uint32_t i = 0; i < 200u; i++) {
        tessera_form_roll(i);
        if (tessera.pl_length != 3u || tessera.fc_form < 1u || tessera.fc_form > 6u || tessera.fc_phrase > 2u ||
            tessera.fc_wander > 50u || tessera.et_dwell < 1u || tessera.et_dwell > 4u || tessera.pl_shape > PL_FLAT ||
            tessera.pl_count < 2u || tessera.pl_count > 5u || tessera.en_rests > 40u || tessera.pl_end != PL_END_STOP)
            ok = 0;
    }
    CHECK(ok, "200 rolls: every value in its range; LENGTH as set, END left alone");
    pf_rnd = 0; tessera_form_roll(7); a[0] = tessera.fc_form; a[1] = tessera.et_amount; a[2] = tessera.pl_shape; a[3] = tessera.en_arc;
    pf_rnd = 0; tessera_form_roll(7);
    CHECK(a[0] == tessera.fc_form && a[1] == tessera.et_amount && a[2] == tessera.pl_shape && a[3] == tessera.en_arc,
          "the same seed: the same roll");
#if TESS_DUB
    {                                                   /* CHAIN, OCT+ held: its sheet, Dub form (entries.c dub_form_apply) */
        char b[16];
        tessera_reset();
        go_title("CHAIN");
        tessera.fc_form = 0; tessera.et_amount = 0;
        frame();
        hold(B_OCTUP);
        CHECK(pop.on == POP_SHEET && str_eq(pop.title, "Chain") && pop.n == 1u && str_eq(pop.rows[0].label, "Dub form"),
              "CHAIN, OCT+ held: its sheet, Dub form");
        turn(EN_K1 + 1, 1);
        turn(EN_K1 + 1, 1);
        pop.rows[0].value(b);
        CHECK(str_eq(b, "ROCKERS"), "  KNOB 2 right twice: ROCKERS");
        press(B_OCTUP);
        frame();
        CHECK(pop.on != POP_SHEET && tessera.fc_form && !tessera.fc_wander && tessera.et_amount,
              "  OCT+: the FORM written (CHAIN FORM on, WANDER 0, ENTRIES on), the sheet gone");
    }
#endif
    printf("%s\n", fails ? "TM FORM ROLL TEST FAILED" : "tm form roll test: ok");
    return fails != 0;
}
