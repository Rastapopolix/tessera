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

/* the CCs out since the last call: the last one's channel, number and value, and how many */
static int cc_ch, cc_num, cc_val, cc_n;
static void drain(void)
{
    cc_n = 0;
    for (; mo_r != mo_w; mo_r++) {
        uint32_t e = midi_out_q[mo_r % MQ], st = (e >> 8) & 0xFFu;
        if ((st & 0xF0u) != 0xB0u) continue;
        cc_ch = (int)(st & 15u), cc_num = (int)((e >> 16) & 127u), cc_val = (int)(e >> 24), cc_n++;
    }
}
static void home_knobs_test(void)
{
    track_t *t;
    uint32_t k;
    int was[4], moved = 0;
    ui_power_on();
    usb.config = 1;
    settings_midi_out = MIDI_OUT_ALL;
    reader(ANN_HELLO);
    frame();
    t = &trk[0];
    mcheck("a new project: CC 74 71 73 72", tmk_what(t, 0) == 74 && tmk_what(t, 1) == 71 && tmk_what(t, 2) == 73 &&
           tmk_what(t, 3) == 72);
    mcheck("... each at 64", tmk_value(t, 0) == 64 && tmk_value(t, 3) == 64);
    drain();
    said_clear();
    turn(EN_K1, 1);
    drain();
    mcheck("HOME KNOB 1: CC 74 at 65 on channel 1", cc_n == 1 && cc_ch == 0 && cc_num == 74 && cc_val == 65);
    settle();
    mcheck("... said", said("CC 74 65"));
    for (k = 0; k < 200u; k++) turn(EN_K2, -1);
    drain();
    mcheck("KNOB 2 down to 0: CC 71 0, stored as 64", cc_num == 71 && cc_val == 0 && tmk_value(t, 1) == 0 &&
           t->p[P_HV2] == 64);
    track_select(4);
    turn(EN_K3, 1);
    drain();
    mcheck("T5's KNOB 3: CC 73 on channel 5, T1's kept", cc_ch == 4 && cc_num == 73 && cc_val == 65 &&
           tmk_value(&trk[0], 2) == 64);
    settings_midi_out = MIDI_OUT_OFF;
    turn(EN_K3, 1);
    drain();
    mcheck("MIDI OUT OFF: nothing sent, the value moves", !cc_n && tmk_value(&trk[4], 2) == 66);
    settings_midi_out = MIDI_OUT_ALL;
    track_select(0);

    /* HOME KNOBS: EDIT's second page */
    open_family(FAM_EDIT);
    if (!str_eq(cur_page()->title, "HOME KNOBS")) press(B_EDIT);
    frame();
    mcheck("EDIT: HOME KNOBS", !ui.home && str_eq(cur_page()->title, "HOME KNOBS"));
    settle();
    said_clear();
    turn(EN_K1, 1);
    settle();
    mcheck("... a turn said: KNOB 1 CC 75", said("CC 75"));
    mcheck("KNOB 1 there: CC 75", tmk_what(t, 0) == 75 && t->p[P_HK1] == 75);
    for (k = 0; k < 300u; k++) turn(EN_K1, 1);
    mcheck("... to the end: GATE", tmk_what(t, 0) == TMK_GATE);
    turn(EN_K2, -1);
    mcheck("KNOB 2 down from CC 71: CC 70", tmk_what(t, 1) == 70);
    for (k = 0; k < 300u; k++) turn(EN_K2, -1);
    mcheck("... to the start: CC 1, not 0", tmk_what(t, 1) == 1);
    for (k = 0; k < 300u; k++) turn(EN_K3, 1);
    turn(EN_K3, -1);
    turn(EN_K3, -1);
    turn(EN_K3, -1);
    mcheck("KNOB 3: GEN A", tmk_what(t, 2) == TMK_GENA);
    press(B_HOME);

    /* GATE: the track's own */
    was[0] = t->p[P_SGATE];
    drain();
    turn(EN_K1, -1);
    drain();
    mcheck("HOME KNOB 1 as GATE: the track's GATE, no CC", t->p[P_SGATE] < was[0] && !cc_n);
    /* GEN A on a STEP track: GEN's KNOB 2 (LEN) */
    was[1] = t->p[P_SLEN];
    drain();
    said_clear();
    turn(EN_K3, -3);
    drain();
    mcheck("GEN A on a STEP track: GEN's LEN, no CC", t->p[P_SLEN] < was[1] && !cc_n && ui.home);
    settle();
    mcheck("... said as GEN's column", said("Len"));
    /* GEN A on a generator track: its first knob */
    seqm_set(0, 1u + TESS_ENG_EUCLID);
    frame();
    was[2] = tessera_euclid(0)->steps;
    was[3] = tessera_euclid(0)->pulses;
    for (k = 0; k < 3u; k++) turn(EN_K3, -1);
    moved = tessera_euclid(0)->steps != was[2] || tessera_euclid(0)->pulses != was[3];
    mcheck("GEN A on EUCLID: the generator's own knob", moved && ui.home && ui.page != tm_gen_page());
    /* saved with the project, per track */
    trk[6].p[P_HK2] = TMK_GENC;
    trk[6].p[P_HV1] = 100 ^ 64;
    project_save(1);
    for (k = 0; k < NTRK; k++) {                        /* (the RAM slot kept: the defaults put back by hand) */
        trk[k].p[P_HK1] = trk[k].p[P_HK2] = trk[k].p[P_HK3] = trk[k].p[P_HK4] = 0;
        trk[k].p[P_HV1] = trk[k].p[P_HV3] = 0;
    }
    project_load(1);
    mcheck("the project loaded: each track's knobs and values back", tmk_what(&trk[0], 2) == TMK_GENA &&
           tmk_what(&trk[0], 0) == TMK_GATE && tmk_what(&trk[6], 1) == TMK_GENC && tmk_value(&trk[6], 0) == 100 &&
           tmk_value(&trk[4], 2) == 66);
}

int main(void)
{
    home_tap_test();
    home_knobs_test();
    printf("%s\n", mfails ? "TM HOME TEST FAILED" : "tm home test passed");
    return mfails != 0;
}
