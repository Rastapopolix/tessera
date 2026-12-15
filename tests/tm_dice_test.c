/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's DICE (seq_tools.c): the Pattern sheet's Dice and Dice range rows. A roll writes LEN's steps at the
 * density, each note in the track's scale from ROOT inside the range; the same density twice draws a new line;
 * past LEN untouched; EDIT held puts the pattern back; a drum track: the lane's hits, the other lanes kept; the
 * sheet's rows roll too; the two dice drawn over the sheet, then gone. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-70s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }
static int in_key(const track_t *t, uint32_t n) { return (scale_mask(t) >> ((n - (uint32_t)t->p[P_ROOT] + 120u) % 12u)) & 1u; }

static void melodic_test(void)
{
    track_t *t;
    uint32_t i, on, bad, lo = 127, hi = 0, first[16], same;
    ui_power_on();
    stop_transport();
    track_select(0);
    t = TSEL;
    track_defaults_steps(t);
    t->p[P_SLEN] = 16;
    t->p[P_ROOT] = 2;                                   /* D */
    t->step[20] = (step_t){{40}, 1, ST_NOTE};          /* (past LEN: stays) */
    dice.dens = 50, dice.oct = 2;
    seqt_dice();
    for (i = on = bad = 0; i < 16u; i++)
        if (step_on(&t->step[i])) {
            uint32_t n = t->step[i].note[0];
            on++;
            bad += !in_key(t, n) || t->step[i].n != 1u;
            lo = n < lo ? n : lo, hi = n > hi ? n : hi;
        }
    mcheck("roll at 50%: some steps, not all", on > 2u && on < 15u && msg_is("DICED"));
    mcheck("... every note one, in D's scale", !bad);
    mcheck("... inside 2 octaves round D4 (D3..C#5)", lo >= 50u && hi < 74u);
    mcheck("... past LEN untouched", t->step[20].note[0] == 40 && t->step[20].n == 1);
    for (i = 0; i < 16u; i++) first[i] = step_on(&t->step[i]) ? t->step[i].note[0] : 0u;
    seqt_dice();
    for (i = same = 0; i < 16u; i++) same += first[i] == (step_on(&t->step[i]) ? t->step[i].note[0] : 0u);
    mcheck("roll again: another line", same < 16u);
    undo_swap();
    for (i = same = 0; i < 16u; i++) same += first[i] == (step_on(&t->step[i]) ? t->step[i].note[0] : 0u);
    mcheck("EDIT held: the line before back", same == 16u);
    dice.dens = 100, dice.oct = 1;
    seqt_dice();
    for (i = on = bad = 0; i < 16u; i++) {
        on += step_on(&t->step[i]);
        bad += step_on(&t->step[i]) && (t->step[i].note[0] < 62u || t->step[i].note[0] >= 74u);
    }
    mcheck("100%, 1 octave: every step, D4..C#5", on == 16u && !bad);
    dice.dens = 5;
    for (i = 0; i < 6u; i++) {
        uint32_t k, n = 0;
        seqt_dice();
        for (k = 0; k < 16u; k++) n += step_on(&t->step[k]);
        bad += !n;
    }
    mcheck("5%: never an empty pattern", !bad);
    {
        char b[24];
        dice.dens = 60, seqt_dens_v(b);
        mcheck("its row says 60% dense", str_eq(b, "60% dense"));
        seqt_dens_turn(-20), seqt_dens_turn(100);
        mcheck("density 5..100 in 5s", dice.dens == 100u);
        seqt_oct_turn(9), seqt_oct_v(b);
        mcheck("range at most 4 octaves", str_eq(b, "4 octaves"));
    }
}

static void drum_test(void)
{
    track_t *t;
    uint32_t i, bd = 0, ch = 1;
    ui_power_on();
    stop_transport();
    t = TSEL;
    set_engine(ENGI_DRUM);
    track_defaults_steps(t);
    t->p[P_SLEN] = 16;
    for (i = 0; i < 16u; i++) t->step[i] = (step_t){{0}, 0, ST_NOTE, 0, 0, 0, 1u << 3};   /* CH on every step */
    ui.lane = 0;
    dice.dens = 50;
    seqt_dice();
    for (i = 0; i < 16u; i++) {
        bd += (step_lanes(&t->step[i]) & 1u) != 0;
        ch &= (step_lanes(&t->step[i]) & 8u) != 0;
    }
    mcheck("drum track: BD hits rolled, the CH lane kept", bd > 1u && bd < 16u && ch);
}

static void sheet_test(void)
{
    track_t *t;
    uint32_t i, on = 0;
    ui_power_on();
    stop_transport();
    track_select(0);
    t = TSEL;
    track_defaults_steps(t);
    t->p[P_SLEN] = 16;
    go_title("NOTES");
    dice.dens = 50;
    hold(B_OCTUP);                                      /* (the page's sheet, not the note's) */
    sheet_do("Dice");
    for (i = 0; i < 16u; i++) on += step_on(&t->step[i]);
    mcheck("NOTES, OCT+ held, the Dice row: a roll", on > 0u && msg_is("DICED"));
    fm1_ms += 140u;
    frame();
    mcheck("... the dice drawn, tumbling", dice.frame == 2u);
    for (i = 0; i < 20u && dice.frame != 0xFFu; i++) {
        fm1_ms += 70u;
        frame();
    }
    mcheck("... gone under a second", dice.frame == 0xFFu && i * 70u < 1000u);
}

int main(void)
{
    melodic_test();
    drum_test();
    sheet_test();
    printf("%s\n", mfails ? "TM DICE TEST FAILED" : "tm dice test passed");
    return mfails != 0;
}
