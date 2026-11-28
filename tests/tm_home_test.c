/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's HOME and panel (ui_input.c, ui.c): a HOME tap toggles the 1-4 and 5-8 views (from another page it
 * goes HOME, held it opens the menu), and the screen reader says the track. Built as Tessera MIDI by
 * tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-66s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }
static void reader(uint32_t cmd)
{
    const uint8_t f[5] = {ANN_H0, ANN_H1, ANN_H2, (uint8_t)cmd, 1};
    ann_frame(f, cmd == ANN_HELLO ? 5u : 4u, fm1_ms);
}
static void said_clear(void) { host_said_n = 0; host_said[0] = 0; host_said_frames = 0; }
static int said(const char *s) { return strstr(host_said, s) != 0; }
static void settle(void) { uint32_t i; for (i = 0; i < 40u; i++) { if (!(i % 20u)) reader(ANN_HELLO); frame(); } }

static void home_tap_test(void)
{
    ui_power_on();
    reader(ANN_HELLO);
    frame();
    mcheck("power on: HOME, T1", ui.home && song.sel == 0);
    said_clear();
    press(B_HOME);
    settle();
    mcheck("HOME tap on HOME: the 5-8 view, T5", ui.home && song.sel == 4);
    mcheck("... said (HOME. T5)", said("HOME. T5"));
    press(B_HOME);
    mcheck("again: back to T1", ui.home && song.sel == 0);
    track_select(6);
    press(B_HOME);
    mcheck("T7: its twin T3", song.sel == 2);
    open_family(FAM_ARP);
    frame();
    press(B_HOME);
    mcheck("from another page: HOME, the track kept", ui.home && song.sel == 2);
    hold(B_HOME);
    mcheck("held: the menu, the track kept", ui.menu && song.sel == 2);
    hold(B_HOME);
    mcheck("held again: back, the track kept", !ui.menu && song.sel == 2);
}

int main(void)
{
    home_tap_test();
    printf("%s\n", mfails ? "TM HOME TEST FAILED" : "tm home test passed");
    return mfails != 0;
}
