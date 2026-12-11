/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's HOME and panel (ui_input.c, ui.c): a HOME tap cycles the 1-4, 5-8 and ALL views (from another page it
 * goes HOME, held it opens the menu); HOME's knobs send CCs or turn the track's GEN knobs and GATE (EDIT > HOME
 * KNOBS, saved with the project); MENU > MASTER KNOB picks up without a jump,
 * and OCT- held + MASTER on HOME puts its value back to 0. The screen reader says them. Built as Tessera MIDI by
 * tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
static char head_place[8];                              /* the page's place the header drew last ("3/6"; head_test) */
#define MO_HOOK_PLACE(s) strncpy(head_place, s, 7)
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
    mcheck("again: ALL, the eight tracks a row each (T5 kept)", ui.home && tm_all && song.sel == 4);
    settle();
    mcheck("  ... said (ALL TRACKS. T5 .. its mode and channel)", said("ALL TRACKS. T5") && (said("CHANNEL 5") || said("Channel 5") || said("MIDI OFF")));
    {   /* ALL: PRESETS moves the selection a row; OCT- goes back to the selected track's bank */
        turn(EN_PRESET, 1);
        mcheck("  ALL: PRESETS right, T6", song.sel == 5 && tm_all);
        turn(EN_PRESET, -1); turn(EN_PRESET, -1);
        mcheck("  PRESETS left twice, T4", song.sel == 3 && tm_all);
        for (int i = 0; i < 6; i++) { turn(EN_PRESET, -1); }
        mcheck("  ... stops at T1", song.sel == 0 && tm_all);
        press(B_OCTDN);
        mcheck("  OCT-: back to the bank, no octave", !tm_all && ui.home && song.octave == 0);
        press(B_HOME); press(B_HOME);
        mcheck("  HOME twice from 1-4: ALL again", tm_all && song.sel == 4);
    }
    press(B_HOME);
    mcheck("again: back to T1", ui.home && !tm_all && song.sel == 0);
    track_select(6);
    press(B_HOME);
    mcheck("T7: ALL, then", tm_all && song.sel == 6);
    press(B_HOME);
    mcheck("T7: its twin T3", song.sel == 2 && !tm_all);
    open_family(FAM_ARP);
    frame();
    press(B_HOME);
    mcheck("from another page: HOME, the track kept", ui.home && song.sel == 2);
    hold(B_HOME);
    mcheck("held: the menu, the track kept", ui.menu && song.sel == 2);
    hold(B_HOME);
    mcheck("held again: back, the track kept", !ui.menu && song.sel == 2);
    go_title("MIDI OUT");
    turn(EN_PRESET, 1);
    mcheck("MIDI OUT: PRESETS right, the 5-8 bank (T7)", !ui.home && song.sel == 6);
    turn(EN_PRESET, -1);
    mcheck("... left, back to T3", song.sel == 2);
    go_title("MIDI IN");
    turn(EN_PRESET, 1);
    mcheck("MIDI IN: PRESETS right, T7", song.sel == 6);
    track_select(2);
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
    mcheck("KNOB 2 down to 0: CC 71 0, stored as 63", cc_num == 71 && cc_val == 0 && tmk_value(t, 1) == 0 &&
           t->p[P_HV2] == TMK_XOR);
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
    mcheck("... to the end: XFADE (GLO > SCENES)", tmk_what(t, 0) == TMK_XFADE);
    turn(EN_K1, -1);
    mcheck("... and GATE before it", tmk_what(t, 0) == TMK_GATE);
    turn(EN_K2, -1);
    mcheck("KNOB 2 down from CC 71: CC 70", tmk_what(t, 1) == 70);
    for (k = 0; k < 300u; k++) turn(EN_K2, -1);
    mcheck("... to the start: CC 1, not 0", tmk_what(t, 1) == 1);
    for (k = 0; k < 300u; k++) turn(EN_K3, 1);
    turn(EN_K3, -1);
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
    trk[6].p[P_HV1] = 100 ^ TMK_XOR;
    project_save(1);
    for (k = 0; k < NTRK; k++) {                        /* (the RAM slot kept: the defaults put back by hand) */
        trk[k].p[P_HK1] = trk[k].p[P_HK2] = trk[k].p[P_HK3] = trk[k].p[P_HK4] = 0;
        trk[k].p[P_HV1] = trk[k].p[P_HV3] = 127;
    }
    project_load(1);
    mcheck("the project loaded: each track's knobs and values back", tmk_what(&trk[0], 2) == TMK_GENA &&
           tmk_what(&trk[0], 0) == TMK_GATE && tmk_what(&trk[6], 1) == TMK_GENC && tmk_value(&trk[6], 0) == 100 &&
           tmk_value(&trk[4], 2) == 66);
}

/* HOME KNOBS beside the other settings in the retired operator slots (VELOCITY, PITCH, SMOOTH, BEND RANGE): none
 * shares a slot, and each keeps its own value through a project's save and load */
static void slots_test(void)
{
    static const uint8_t ID[] = {P_HK1, P_HK2, P_HK3, P_HK4, P_HV1, P_HV2, P_HV3, P_HV4,
                                 P_MVMIN, P_MVCURVE, P_MVMAX, P_MRLO, P_MRHI, P_MDBL, P_MDVEL, P_MSMOOTH, P_MBEND};
    static const int16_t SET[] = {11, 12, 121, 123, 10 ^ TMK_XOR, 20 ^ TMK_XOR, 30 ^ TMK_XOR, 40 ^ TMK_XOR,
                                  21, 2, 101, 36, 96, -12, 55, 70, 11};
    uint32_t i, j, shared = 0, ok = 1;
    track_t *t;
    ui_power_on();
    t = &trk[2];
    for (i = 0; i < NELEM(ID); i++)
        for (j = 0; j < i; j++) shared += ID[i] == ID[j];
    mcheck("HOME KNOBS, VELOCITY, PITCH, SMOOTH, BEND RANGE: no slot shared", !shared);
    mcheck("a new track: HOME's defaults at 64 beside theirs off", tmk_what(t, 0) == 74 && tmk_what(t, 3) == 72 &&
           tmk_value(t, 0) == 64 && tmk_value(t, 1) == 64 && tmk_value(t, 2) == 64 && tmk_value(t, 3) == 64 &&
           t->p[P_MVMIN] == 1 && t->p[P_MVMAX] == 127 && t->p[P_MRHI] == 127 && !t->p[P_MDBL] &&
           !t->p[P_MSMOOTH] && !t->p[P_MBEND]);
    for (i = 0; i < NELEM(ID); i++) t->p[ID[i]] = SET[i];
    project_save(2);
    for (i = 0; i < NELEM(ID); i++) t->p[ID[i]] = track_desc(t, ID[i])->def;
    project_load(2);
    for (i = 0; i < NELEM(ID); i++)
        if (t->p[ID[i]] != SET[i]) ok = 0, printf("slot %u: %d, not %d" "\n", i, t->p[ID[i]], SET[i]);
    mcheck("... all set on T3, saved and loaded: each its own value", ok);
    mcheck("... HOME reads them: CC11 CC12 GEN B GATE, 10 20 30 40", tmk_what(t, 0) == 11 && tmk_what(t, 1) == 12 &&
           tmk_what(t, 2) == TMK_GENB && tmk_what(t, 3) == TMK_GATE && tmk_value(t, 0) == 10 &&
           tmk_value(t, 1) == 20 && tmk_value(t, 2) == 30 && tmk_value(t, 3) == 40);
}
/* the pot moved to k10 in small steps, as a hand turns it */
static void pot(uint32_t to)
{
    static uint32_t at;
    static int seen;
    if (!seen) at = to, seen = 1;
    do {
        at = at < to ? (to - at > 20u ? at + 20u : to) : (at - to > 20u ? at - 20u : to);
        tm_master_tick(at);
        frame();
    } while (at != to);
}
static void master_test(void)
{
    uint32_t i, menu_row;
    ui_power_on();
    reader(ANN_HELLO);
    frame();
    mcheck("MASTER KNOB: OFF by default", tm_master_dest() == TMM_OFF);
    pot(100);
    pot(900);
    mcheck("OFF: the pot changes nothing", !tessera.en_level && !tessera.macro[0] && !ui.msg_t);
    /* picked in the menu */
    hold(B_HOME);
    for (i = 0; i < MI_COUNT && ui.menu_sel != MI_MASTER; i++) turn(EN_K1, 1);
    menu_row = ui.menu_sel;
    said_clear();
    turn(EN_K2, 1);
    settle();
    mcheck("MENU > MASTER KNOB: KNOB 2 to ENERGY, said", menu_row == MI_MASTER && tm_master_dest() == TMM_ENERGY &&
           said("Master Knob Energy") + said("MASTER KNOB ENERGY"));
    hold(B_HOME);
    press(B_HOME);
    mcheck("... saved in the favorites' byte", favorites.factory[8][24] == MASTER_TAG + TMM_ENERGY);

    /* pickup: the value stays until the pot passes it */
    tessera.en_level = -40;
    pot(900);                                           /* (where it stands when first seen: nothing) */
    mcheck("first seen: the value kept", tessera.en_level == -40);
    ui.msg_t = 0;
    said_clear();
    pot(800);
    settle();
    mcheck("above it: kept, a toast with the way to turn (down: <)", tessera.en_level == -40 &&
           str_eq(ui.msg, "ENERGY -40 <"));
    mcheck("... said with TURN LEFT", said("TURN LEFT") || said("Turn Left") || said("turn left"));
    pot(500);
    pot(100);
    mcheck("past it: caught, the value follows", tessera.en_level < -75);
    pot(1023);
    mcheck("to the top: +100", tessera.en_level == 100);
    pot(0);
    mcheck("to the bottom: -100", tessera.en_level == -100);
    pot(512);
    mcheck("the middle: 0", tessera.en_level == 0);
    pot(514);
    mcheck("a step of noise: nothing", tessera.en_level == 0);

    /* changed elsewhere: picked up again */
    tessera.en_level = 60;
    pot(540);
    mcheck("changed elsewhere: the pot no longer moves it", tessera.en_level == 60);
    pot(700);
    mcheck("... below it still", tessera.en_level == 60);
    pot(900);
    mcheck("... passed: caught", tessera.en_level > 65);

    /* HOME's M */
    ui.msg_t = 0;
    ui.force = 1;
    press(B_HOME);
    mcheck("off neutral: HOME marks it", ui.home && tm_master_off_neutral());
    said_clear();
    sp_screen();
    mcheck("... the screen reader says MASTER ENERGY", strstr(sp_buf, "MASTER ENERGY +") != 0);
    tessera.en_level = 0;
    sp_screen();
    mcheck("at 0: no marker, not said", !tm_master_off_neutral() && !strstr(sp_buf, "MASTER"));

    /* a MACRO, and a new destination never jumps */
    tm_master_pick(TMM_MACRO1 + 1);
    tessera.macro[1] = 50;
    pot(1000);
    mcheck("another destination: nothing jumps", tessera.macro[1] == 50);
    pot(900);
    mcheck("MACRO 2 not caught yet", tessera.macro[1] == 50);
    pot(300);
    mcheck("... caught on the way down", tessera.macro[1] >= 25 && tessera.macro[1] <= 32);
    mcheck("ENERGY left as it was", tessera.en_level == 0);
    open_family(FAM_ARP);
    for (i = 0; i < NPAGES && !(PAGES[i].graph == GR_PERF); i++) {}
    ui.page = (uint8_t)i;
    ui.home = 0;
    ui.force = 1;
    frame();
    {
        char b[48];
        sp_knob(1, b, sizeof b);
        mcheck("PERF: MACRO 2's column said as MASTER's", strstr(b, "MASTER") != 0);
        sp_knob(0, b, sizeof b);
        mcheck("... MACRO 1's not", !strstr(b, "MASTER"));
    }
    /* OCT- held on HOME and MASTER turned: back to 0 */
    press(B_HOME);
    if (!ui.home) press(B_HOME);
    if (tm_all) press(B_HOME), settle();                /* (a bank, not ALL: OCT- is the octave there) */
    tm_master_pick(TMM_ENERGY);
    song.octave = 0;
    tessera.en_level = -40;
    pot(600);
    pot(600);
    btn_down(B_OCTDN);
    frame();
    mcheck("MASTER on, HOME: OCT- down, the octave waits", song.octave == 0);
    pot(610);
    mcheck("... a nudge of the pot: nothing", tessera.en_level == -40);
    ui.msg_t = 0;
    said_clear();
    pot(660);
    settle();
    mcheck("... turned: ENERGY 0, said", tessera.en_level == 0 && str_eq(ui.msg, "ENERGY 0") &&
           (said("ENERGY 0") || said("Energy 0")));
    pot(900);
    mcheck("... turned on while held: stays 0", tessera.en_level == 0);
    btn_up(B_OCTDN);
    frame();
    frame();
    mcheck("let go: no octave shift", song.octave == 0);
    pot(1000);
    mcheck("not caught: 0 until the pot passes it", tessera.en_level == 0);
    pot(200);
    mcheck("passed 0: caught again", tessera.en_level < -30);
    press(B_OCTDN);
    mcheck("an OCT- tap: an octave down", song.octave == -1);
    song.octave = 0;
    tm_master_pick(TMM_OFF);
    btn_down(B_OCTDN);
    frame();
    mcheck("MASTER KNOB OFF: OCT- moves the octave as it goes down", song.octave == -1);
    btn_up(B_OCTDN);
    frame();
    mcheck("... once", song.octave == -1);
    tm_master_pick(TMM_MACRO1 + 1);
    tm_master_pick(TMM_OFF);
    pot(1000);
    mcheck("OFF again: nothing", tessera.macro[1] <= 32 && tessera.en_level < -30 && favorites.factory[8][24] == 0);
}
/* USB VOL (#1121) and XFADE: the same pick-up; USB VOL's neutral is its default, saved once the knob rests */
static void master_more_test(void)
{
    uint32_t i;
    ui_power_on();
    reader(ANN_HELLO);
    frame();
    hold(B_HOME);
    for (i = 0; i < MI_COUNT && ui.menu_sel != MI_MASTER; i++) turn(EN_K1, 1);
    for (i = 0; i < 9u; i++) turn(EN_K2, 1);
    mcheck("MENU > MASTER KNOB: past MACRO 4, USB VOL then XFADE (the end)", tm_master_dest() == TMM_XFADE);
    turn(EN_K2, -1);
    said_clear();
    settle();
    mcheck("... USB VOL, its byte MASTER_TAG + 6 (older firmware: OFF)", tm_master_dest() == TMM_USBVOL &&
           favorites.factory[8][24] == MASTER_TAG + 6u && !strcmp(TMM_NAME[TMM_USBVOL], "USB VOL"));
    hold(B_HOME);
    press(B_HOME);
    if (!ui.home) press(B_HOME);
    if (tm_all) press(B_HOME), settle();
    mcheck("the default level: no M", settings_usb_volume == UA_VOLUME_DEFAULT && !tm_master_off_neutral());

    /* power-on with the pot at the top: no jump to full volume */
    tmm.dest = 0;                                       /* (as after power-on) */
    pot(1023);
    pot(1000);
    pot(900);
    mcheck("USB VOL: the pot at the top moves nothing", settings_usb_volume == UA_VOLUME_DEFAULT);
    ui.msg_t = 0;
    pot(800);
    mcheck("... a toast with the level and the way (USB VOL 50% <)", str_eq(ui.msg, "USB VOL 50% <") &&
           settings_usb_volume == UA_VOLUME_DEFAULT);
    pot(400);
    mcheck("... past it: caught, the level follows", settings_usb_volume >= 38 && settings_usb_volume <= 40);
    pot(1023);
    mcheck("... to the top: 100 %", settings_usb_volume == 100u);
    mcheck("... not saved while turning (one write a gesture)", tmm.uv_at != 0);
    for (i = 0; i < 140u; i++) frame(), tm_master_tick(1023);
    mcheck("... saved once the knob rested", tmm.uv_at == 0);
    ui.force = 1;
    frame();
    mcheck("away from the default: HOME's M", tm_master_off_neutral());
    sp_screen();
    mcheck("... said MASTER USB VOL 100%", strstr(sp_buf, "MASTER USB VOL 100%") != 0);

    /* MENU's USB VOLUME changed: picked up again */
    settings_usb_volume = 30;
    pot(900);
    mcheck("set in MENU: the knob no longer moves it", settings_usb_volume == 30u);
    pot(200);
    mcheck("... passed: caught", settings_usb_volume < 30u);

    /* OCT- held and MASTER turned: back to the default, not 0 */
    pot(600);
    btn_down(B_OCTDN);
    frame();
    pot(660);
    mcheck("OCT- held, turned: USB VOL back to 50 %, said", settings_usb_volume == UA_VOLUME_DEFAULT &&
           str_eq(ui.msg, "USB VOL 50%"));
    btn_up(B_OCTDN);
    frame();
    frame();
    mcheck("... no octave shift, no M", song.octave == 0 && !tm_master_off_neutral());
    for (i = 0; i < 140u; i++) frame(), tm_master_tick(660);

    /* XFADE: SCENES' crossfade, picked up the same way */
    tm_master_pick(TMM_XFADE);
    tessera.sc_x = 64;
    pot(1023);
    pot(1000);
    mcheck("XFADE: another destination, nothing jumps", tessera.sc_x == 64u);
    pot(800);
    mcheck("... not caught yet (XFADE 64 <)", tessera.sc_x == 64u && str_eq(ui.msg, "XFADE 64 <"));
    pot(300);
    mcheck("... past it: caught, the crossfade follows", tessera.sc_x >= 34u && tessera.sc_x <= 37u);
    pot(0);
    mcheck("... to the bottom: scene A (0)", tessera.sc_x == 0u && !tm_master_off_neutral());
    pot(1023);
    mcheck("... to the top: scene B (127), HOME's M", tessera.sc_x == 127u && tm_master_off_neutral());
    mcheck("USB VOL left as it was", settings_usb_volume == UA_VOLUME_DEFAULT);
    btn_down(B_OCTDN);
    frame();
    pot(960);
    mcheck("OCT- held, turned: XFADE back to A (0)", tessera.sc_x == 0u);
    btn_up(B_OCTDN);
    frame();
    tm_master_pick(TMM_OFF);
    song.octave = 0;
}

/* HOME's activity (no sound: no waveform): each track's latest note, lit a few frames and while it sounds */
static void activity_test(void)
{
    uint32_t i;
    ui.home = 1; ui.menu = 0; song.sel = 2;
    frame();
    tm_gate(&trk[2], 64, 1);
    mcheck("activity: a note on track 3 marks its column (the note, lit)", tm_act[2] == 65u && tm_act_t[2] == 6u);
    for (i = 0; i < 20u; i++) frame();
    mcheck("  drawn: the flash runs out, the note stays (dim once it ends)", tm_act_t[2] == 0u && tm_act[2] == 65u);
    tm_gate(&trk[2], 64, 0);
}

/* ALL (HOME's third screen): each row as the track is; a picture to TM_HOME_PPM/all.ppm */
static void shot(const char *name)
{
    const char *dir = getenv("TM_HOME_PPM");
    char path[256];
    FILE *f;
    uint32_t i;
    if (!dir) return;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        fputc((c >> 11) * 255 / 31, f), fputc(((c >> 5) & 63) * 255 / 63, f), fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
static void all_test(void)
{
    static const uint8_t MODE[8] = {TESS_ENG_GRIDS, TESS_ENG_EUCLID, TESS_ENG_TURING, TESS_ENG_CHORD, TESS_ENG_MARKOV,
                                    TESS_ENG_OFF, TESS_ENG_AWAKE, TESS_ENG_BOUNCE};
    uint32_t k;
    ui.home = 1; ui.menu = 0; ui.msg_t = 0;
    for (k = 0; k < 8u; k++) tessera.mode[k] = MODE[k], trk[k].p[P_MUTE] = 0, tessera.rt[k].port = 0;
    tessera.midi_ch[0] = tessera.midi_ch[1] = 10;      /* (the drums on 10) */
    tessera.midi_ch[7] = TESS_MIDI_OFF;
    trk[4].p[P_MUTE] = 1;
    tessera.rt[2].port = 2;
    str_cpy(tm_dev_nm[1], "DIGITONE", sizeof tm_dev_nm[1]);
    tm_all = 1;
    track_select(2);
    tm_gate(&trk[0], 36, 1);
    ui.force = 1;
    for (k = 0; k < 3u; k++) frame();
    mcheck("ALL drawn: the selected row (T3) a bar, the next row not", host_screen[70u * 240u + 236u] != host_screen[92u * 240u + 236u]);
    shot("all");
    tm_gate(&trk[0], 36, 0);
    str_cpy(tm_dev_nm[1], "DEV 2", sizeof tm_dev_nm[1]);
    tessera.rt[2].port = 0;
    trk[4].p[P_MUTE] = 0;
    tm_all = 0;
}

/* the tracks' names (TESS_TNAMES): OK on ALL names the selected track (NAME, written playing too), OCT- cancels; ALL's
 * row and HOME's two lines show it, the reader says it; kept to the NAME set; saved with the project (TSP_TNAME), a
 * project without it loads unnamed; NEW clears. Pictures to TM_HOME_PPM: all_names, home_names, name_track */
static int name_is(uint32_t k, const char *s)
{
    char b[TESS_TNAME_LEN + 1u];
    tess_tname(k, b);
    if (strcmp(b, s)) printf("  T%u's name: \"%s\", not \"%s\"\n", k + 1u, b, s);
    return !strcmp(b, s);
}
/* NAME's KNOB 2 at the end: a new character from the one before it (its first detent that one again, then on), not
 * from SPACE each time (Theo 2026-12-08: KNOB 1 right, KNOB 2 started over) */
static void name_knob_test(void)
{
    ui_power_on();
    press(B_HOME); press(B_HOME);
    press(B_OCTUP);
    frame();
    mcheck("NAME for a track, empty", name_on() && nm.kind == NK_TRACK && nm.len == 0);
    turn(EN_K1 + 1, 13);                               /* (SPACE + 13: M) */
    turn(EN_K1, 1);
    turn(EN_K1 + 1, 1);
    mcheck("  M, KNOB 1 right, KNOB 2 one detent: M again", !strcmp(nm.s, "MM") && nm.len == 2);
    turn(EN_K1, 1);
    turn(EN_K1 + 1, 3);
    mcheck("  KNOB 1 right, KNOB 2 three detents: O, on from M", !strcmp(nm.s, "MMO") && nm.len == 3);
    turn(EN_K1, 1);
    turn(EN_K1 + 1, -2);
    mcheck("  KNOB 1 right, KNOB 2 two detents left: N, back from O", !strcmp(nm.s, "MMON") && nm.len == 4);
    press(B_OCTDN);
}

static void names_test(void)
{
    char a[8], b[8];
    uint32_t k;
    ui_power_on();
    reader(ANN_HELLO);
    for (k = 0; k < 8u && !tessera.tname[k][0]; k++) ;
    mcheck("a new project: no track named", k == 8u);
    press(B_HOME); press(B_HOME);
    turn(EN_PRESET, -1); turn(EN_PRESET, -1);
    mcheck("ALL, T3 selected", tm_all && song.sel == 2);
    press(B_OCTUP);
    frame();
    mcheck("OK (OCT+) on ALL: NAME for T3, empty, still open after the release", name_on() && nm.kind == NK_TRACK &&
           nm.slot == 2 && nm.len == 0);
    {
        char t[16];
        nm_title(t);
        mcheck("  its title: NAME T3, at most 8", !strcmp(t, "NAME T3") && name_limit() == 8u);
    }
    shot("name_track");
    str_cpy(nm.s, "BASSLINE", sizeof nm.s);
    nm.len = nm.cur = 8;
    mcheck("  full at 8: one more refused", !nm_insert('X') && nm.len == 8);
    song.playing = 1;                                  /* (not a flash write: OK writes it while playing) */
    press(B_OCTUP);
    song.playing = 0;
    mcheck("  OCT+ while playing: written, NAME closed, ALL again", !name_on() && tm_all && name_is(2, "BASSLINE"));
    said_clear();
    turn(EN_PRESET, 1); turn(EN_PRESET, -1);
    settle();
    mcheck("  said: T3 BASSLINE", said("T3 BASSLINE"));
    press(B_OCTUP);
    frame();
    mcheck("OK again: NAME prefilled with BASSLINE", name_on() && nm.len == 8 && !strcmp(nm.s, "BASSLINE"));
    nm.s[0] = 'X';
    press(B_OCTDN);
    mcheck("  OCT- cancels: the name as it was", !name_on() && tm_all && name_is(2, "BASSLINE"));
    tess_tname_set(6, "cv lfo");
    tess_tname_set(0, "  kick drum!x ");
    mcheck("set: capitals, the NAME set, the ends' spaces dropped, 8 at most", name_is(6, "CV LFO") && name_is(0, "KICK DRU"));
    tess_tname_set(1, "KICKS");
    mcheck("HOME's two lines: BASS / LINE, CV / LFO, KICK / S, unnamed none",
           mo_tname_lines(2, a, b) && !strcmp(a, "BASS") && !strcmp(b, "LINE") &&
           mo_tname_lines(6, a, b) && !strcmp(a, "CV") && !strcmp(b, "LFO") &&
           mo_tname_lines(1, a, b) && !strcmp(a, "KICK") && !strcmp(b, "S") && !mo_tname_lines(3, a, b));
    ui.force = 1;
    for (k = 0; k < 3u; k++) frame();
    shot("all_names");
    press(B_OCTDN);
    ui.force = 1;
    for (k = 0; k < 3u; k++) frame();
    shot("home_names");
    mcheck("HOME 1-4 drawn with names", ui.home && !tm_all);
    project_save(1);
    tess_tname_set(2, ""), tess_tname_set(6, "OTHER");
    project_load(1);
    mcheck("saved and loaded: the names back (T1 T2 T3 T7), T4 unnamed", name_is(0, "KICK DRU") && name_is(1, "KICKS") &&
           name_is(2, "BASSLINE") && name_is(6, "CV LFO") && name_is(3, ""));
    for (k = 0; k < 8u; k++) tess_tname_set(k, "");
    project_save(2);
    project_load(1);
    project_load(2);
    mcheck("a project saved with none: every track unnamed after the named one", name_is(0, "") && name_is(2, "") &&
           name_is(6, ""));
    project_load(1);
    tessera_reset();
    mcheck("NEW (tessera_reset): unnamed", name_is(2, "") && name_is(6, ""));
}


/* the HOME-held menu in Tessera MIDI's order (3.7.7): MIDI, playing, the controls, the screen, the device; it opens on
 * MIDI SETUP. The COLOR sheet (halfway down) scrolls COLOR to the top row; a picture to TM_HOME_PPM/menu_*.ppm */
static void menu_order_test(void)
{
    uint32_t i, pal = settings.palette;
    mcheck("menu order: MIDI SETUP, (USB HOST, HOST ASK,) MIDI LEARN first", MI_SETUP == 0 &&
#if MELODEE_USB_HOST
           MI_USB_HOST == 1 && MI_HOST_ASK == 2 && !strcmp(MI_NAME[MI_HOST_ASK], "HOST ASK") && MI_MIDI_LEARN == 3 &&
#endif
           MI_MIDI_LEARN <= 3 &&
           !strcmp(MI_NAME[0], "MIDI SETUP") && !strcmp(MI_NAME[MI_MIDI_LEARN], "MIDI LEARN") &&
           !strcmp(MI_NAME[MI_MUTES], "MUTES") && !strcmp(MI_NAME[MI_COLOR], "COLOR") &&
           !strcmp(MI_NAME[MI_BATTERY], "BATTERY") && !strcmp(MI_NAME[MI_PANEL], "CALIBRATION"));
    mcheck("menu order: playing, then the controls, the screen, the device", MI_MUTES == MI_MIDI_LEARN + 1 &&
           MI_AUTOSAVE < MI_TRACK_KNOB && MI_TRACK_KNOB < MI_MASTER && MI_MASTER < MI_HOLD && MI_ACCEL < MI_COLOR &&
           MI_COLOR < MI_GAMMA && MI_GAMMA < MI_BATTERY && MI_BATTERY < MI_SIM && MI_PANEL < MI_ABOUT &&
           MI_BACK == MI_COUNT - 1);
    ui.home = 1; ui.msg_t = 0; tm_all = 0;
    hold(B_HOME);
    ui.force = 1; frame(); frame();
    mcheck("the menu opens on MIDI SETUP", ui.menu == 1 && ui.menu_sel == MI_SETUP);
    shot("menu_top");
    for (i = 0; i < MI_COUNT && ui.menu_sel != MI_COLOR; i++) turn(EN_K1, 1);
    turn(EN_K2, 1);
    settle();
    ui.force = 1; frame(); frame();
    mcheck("COLOR: KNOB 2 opens the sheet and picks the next ink", ui.menu_sel == MI_COLOR && menu_cols &&
           settings.palette != pal);
    shot("menu_color");
    turn(EN_K1, 1);
    mcheck("KNOB 1 off COLOR folds the sheet", ui.menu_sel == MI_COLOR + 1 && !menu_cols);
    settings.palette = (uint8_t)pal;
    hold(B_HOME);
    press(B_HOME);
    ui.menu = 0; ui.msg_t = 0;
}
/* ATLAS's OCT+ sheet (Fourth part, Bank): BANK's genre whole (HIP-HOP, DOWNTEMPO), not the knob card's five letters */
static void bank_names_test(void)
{
    static const struct { uint8_t bank; const char *name; } B[] = {
        {GEN_AB_HIPHOP, "HIP-HOP"}, {GEN_AB_TECHNO, "TECHNO"}, {GEN_AB_AMBIENT, "AMBIENT"}, {GEN_AB_DOWNTEMPO, "DOWNTEMPO"},
        {GEN_AB_DUB, "DUB"}, {GEN_AB_ALL, "ALL"}};
    char v[20];
    uint32_t i, k = SR_N;
    tessera_reset();
    song.sel = 0;
    tessera_param_set(0, TX_MODE, TESS_ENG_GRIDS);
    gen_sheet_rows();
    for (i = 0; i < sr.n; i++)
        if (sr.pid[i] == PID_TESS(TX_GRD_BANK)) k = i;
    mcheck("ATLAS's sheet has its Bank row", k < sr.n);
    for (i = 0; k < sr.n && i < sizeof B / sizeof B[0]; i++) {
        char m[48];
        tessera_param_set(0, TX_GRD_BANK, B[i].bank);
        sr_v(v, k);
        snprintf(m, sizeof m, "  Bank %s whole (%s)", B[i].name, v);
        mcheck(m, !strcmp(v, B[i].name));
    }
    tessera_reset();
}

/* page headers (Theo 2026-12-09): no CH but on HOME, the place always at the right end before the battery; SCALES has
 * its 1/3 there too. The right end: the last lit column of the header's rows left of the battery (mono x 86) */
static int head_right(void)
{
    int x, y;
    uint16_t bg = host_screen[20u * 240u + 120u] == host_screen[0] ? host_screen[0] : host_screen[2u * 240u + 168u];
    for (x = 171; x >= 0; x--)
        for (y = 2; y < 16; y++)
            if (host_screen[(uint32_t)y * 240u + (uint32_t)x] != bg)
                return x;
    return -1;
}
static void head_test(void)
{
    static uint16_t head_px[240u * 16u];               /* (the header's rows) */
    int lfo, cc, tempo, scl;
    uint8_t ch;
    ui.msg_t = 0;
    track_select(0);
    go_title("LFO"); ui.force = 1; frame(); frame();
    lfo = head_right();
    memcpy(head_px, host_screen, sizeof head_px);
    ch = tessera.midi_ch[0], tessera.midi_ch[0] = 12;
    ui.force = 1; frame(); frame();
    mcheck("LFO's header: its place 3/6, no CH (T1 on 12: the header as on 1)",
           !strcmp(head_place, TESS_BREATH ? "3/8" : TESS_STAGES ? "3/7" : "3/6") && !memcmp(head_px, host_screen, sizeof head_px));
    tessera.midi_ch[0] = ch;
    go_title("LFO CC"); ui.force = 1; frame(); frame();
    cc = head_right();
    mcheck("LFO CC's header: 6/6 where LFO's 3/6 ends (no CH giving way)", !strcmp(head_place, TESS_BREATH ? "8/8" : TESS_STAGES ? "7/7" : "6/6") && cc == lfo);
    go_title("TEMPO"); ui.force = 1; frame(); frame();
    tempo = head_right();
    mcheck("TEMPO's header: the place at the same right end", tempo == lfo);
    head_place[0] = 0;
    go_title("SCALES"); ui.force = 1; frame(); frame();
    scl = head_right();
    mcheck("SCALES' header: its place 1/3 at the same right end", !strcmp(head_place, "1/3") && scl == lfo);
    shot("head_scales");
}
int main(void)
{
    home_tap_test();
    home_knobs_test();
    master_test();
    master_more_test();
    slots_test();
    activity_test();
    all_test();
    names_test();
    name_knob_test();
    menu_order_test();
    bank_names_test();
    head_test();
    printf("%s\n", mfails ? "TM HOME TEST FAILED" : "tm home test passed");
    return mfails != 0;
}
