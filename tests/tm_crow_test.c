/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's crow (crow.c): nothing goes to crow while every output and input is OFF; the first one set sends
 * crow.reset(), then each output's settings; PITCH, GATE, TRIG from the track's notes (NUDGE late), ENV and LFO at
 * most every ~9 ms, the queue's packets whole lines ending in a newline; a full queue keeps the gate's off; STOP and
 * PANIC set the gates low; CLOCK and RESET from PLAY; crow's replies (^^stream, ^^change) as the sources CROW 1, 2 and
 * as a clock in; saved (TSP_CROW); the pages CROW and CROW IN. Built as Tessera MIDI by tests/run_tests.sh (the USB
 * side, the CDC device on the host: tests/usb_host_test.c, UH_CDC) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_crow_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static char txt[16384];                                 /* what crow got, as it came */
static uint32_t txn, pkts, bad_pkts;
static int32_t blk_out[2u * CTL];
static void take(void)                                  /* TIMER5's turns: packets of whole lines */
{
    uint8_t b[64];
    uint32_t n;
    while ((n = crow_take(b, sizeof b)) != 0) {
        pkts++;
        if (b[n - 1u] != '\n' || n > 64u) bad_pkts++;
        for (uint32_t i = 0; i < n && txn + 1u < sizeof txt; i++) txt[txn++] = (char)b[i];
        txt[txn] = 0;
    }
}
static void blocks(uint32_t n, int drain) { while (n--) { mix_block(blk_out, CTL); if (drain) take(); } }
static void clear(void) { txn = 0; txt[0] = 0; pkts = bad_pkts = 0; }
static uint32_t count(const char *s)                    /* the times s is in what crow got */
{
    uint32_t n = 0, k = (uint32_t)strlen(s);
    for (const char *p = txt; (p = strstr(p, s)) != 0; p += k) n++;
    return n;
}
static int has(const char *s) { return strstr(txt, s) != 0; }

static void reset(void)
{
    mi_r = mi_w = 0; mo_r = mo_w = 0; usb.config = 1;
    settings_midi_out = MIDI_OUT_ALL; settings_clock_out = 0; song.g[G_BPM] = 120;
    if (song.playing) { transport_req = 2; blocks(64, 1); }
    memset(tessera.midi_tr, 0, sizeof tessera.midi_tr);
    memset(&tessera.crow, 0, sizeof tessera.crow);
    tessera.cr_sel = 0;
    for (uint32_t i = 0; i < NTRK; i++) {
        memset(trk[i].step, 0, sizeof trk[i].step);
        trk[i].p[P_MNUDGE] = 0; trk[i].p[P_MUTE] = 0; trk[i].p[P_EDEPTH] = 0; trk[i].p[P_LDEPTH] = 0;
        trk_all_off(&trk[i]);
    }
    uh_crow = 1;
    blocks(40, 1);
    uh_crow = 0;                                        /* (crow out and in again: everything afresh) */
    blocks(2, 1);
    uh_crow = 1;
    clear();
}

/* 1: all OFF, crow plugged in: nothing at all, notes or not */
static void defaults(void)
{
    reset();
    trk_note_on(&trk[0], 60, 100); blocks(30, 1); trk_note_off(&trk[0], 60); blocks(30, 1);
    CHECK(!txn && !crow_wants(), "every output and input OFF: nothing goes to crow (%u bytes)", txn);
    uh_crow = 0;
    tessera.crow.o[0].mode = CR_GATE;
    blocks(30, 1);
    CHECK(!txn, "  no crow on the bus: nothing queued");
    uh_crow = 1;
}

/* 2: the first one set: crow.reset(), the settings; PITCH and GATE from T1's notes */
static void notes(void)
{
    reset();
    tessera.crow.o[0] = (tess_crout_t){CR_PITCH, 0, 0, 0, 0};
    tessera.crow.o[1] = (tess_crout_t){CR_GATE, 0, 0, 0, 0};
    blocks(4, 1);
    CHECK(!strncmp(txt, "crow.reset()\n", 13) && has("output[1].slew=0\n") && has("output[2].slew=0\n") &&
          has("output[2].volts=0\n") && !has("^^"), "the first set: crow.reset() first, then the slews, GATE low (%.60s)", txt);
    CHECK(pkts && !bad_pkts, "  every packet whole lines ending in a newline, 64 bytes at most (%u)", pkts);
    clear();
    trk_note_on(&trk[0], 72, 100); blocks(2, 1);
    CHECK(has("output[1].volts=1\n") && has("output[2].volts=5\n"), "T1 plays C5: PITCH 1 V (C4 0 V), GATE 5 V (%s)", txt);
    clear();
    trk_note_on(&trk[0], 61, 100); blocks(2, 1);
    CHECK(has("output[1].volts=0.083\n") && !has("output[2]"), "  C#4: 0.083 V; GATE still high, not sent again (%s)", txt);
    clear();
    trk_note_off(&trk[0], 72); blocks(2, 1);
    CHECK(!txn, "  one note let go, one still held: nothing");
    trk_note_off(&trk[0], 61); blocks(2, 1);
    CHECK(has("output[2].volts=0\n") && !has("output[1]"), "  the last let go: GATE 0 V, PITCH stays (%s)", txt);
    clear();
    tessera.crow.ref = -12; tessera.crow.o[0].tr = 2; tessera.midi_tr[0] = 1;
    trk_note_on(&trk[0], 48, 100); blocks(2, 1);
    CHECK(has("output[1].volts=0.25\n"), "  REF C3, TRANSPOSE +2, the track's +1: C3 at 0.25 V (%s)", txt);
    trk_note_off(&trk[0], 48); blocks(2, 1);
    tessera.crow.ref = 0; tessera.crow.o[0].tr = 0; tessera.midi_tr[0] = 0;
    clear();
    trk_note_on(&trk[1], 72, 100); blocks(2, 1); trk_note_off(&trk[1], 72); blocks(2, 1);
    CHECK(!txn, "  another track's notes: nothing");
    clear();
    tessera.crow.o[0].slew = 50; blocks(2, 1);
    CHECK(has("output[1].slew=0.") && !has("output[1].slew=0\n"), "  SLEW set: crow's slew for it (%s)", txt);
}

/* 3: NUDGE: as late as the track's MIDI */
static void nudge(void)
{
    uint32_t b;
    reset();
    tessera.crow.o[1] = (tess_crout_t){CR_GATE, 0, 0, 0, 0};
    blocks(4, 1); clear();
    trk[0].p[P_MNUDGE] = 10;
    blocks(2, 1); clear();
    trk_note_on(&trk[0], 60, 100);
    for (b = 0; b < 200u && !has("output[2].volts=5"); b++) blocks(1, 1);
    CHECK(b * CTL * 1000u / FS >= 9u && b * CTL * 1000u / FS <= 11u, "NUDGE 10 ms: the gate 10 ms late (%u ms)",
          b * CTL * 1000u / FS);
    trk_note_off(&trk[0], 60); blocks(40, 1);
    trk[0].p[P_MNUDGE] = 0;
}

/* 4: TRIG, ENV, LFO: pulses, values at most every ~9 ms */
static void kinds(void)
{
    uint32_t n;
    reset();
    tessera.crow.o[2] = (tess_crout_t){CR_TRIG, 0, 0, 0, 0};
    tessera.crow.o[3] = (tess_crout_t){CR_LFO, 0, 0, 0, 0};
    trk[0].p[P_LRATE] = 120; trk[0].p[P_LDEPTH] = 0;
    blocks(4, 1);
    CHECK(has("output[3].action=pulse(0.01,5)\n") && has("output[4].slew=0.009\n"),
          "TRIG: its pulse set; LFO: crow's slew 9 ms (%s)", txt);
    clear();
    trk_note_on(&trk[0], 60, 100); blocks(2, 1); trk_note_off(&trk[0], 60);
    trk_note_on(&trk[0], 62, 100); blocks(2, 1); trk_note_off(&trk[0], 62); blocks(2, 1);
    CHECK(count("output[3]()\n") == 2u, "  TRIG: a pulse a note (%u)", count("output[3]()\n"));
    clear();
    blocks(1200, 1);                                    /* (~0.87 s) */
    n = count("output[4].volts=");
    CHECK(n >= 20u && n <= 1200u / 12u + 1u, "  LFO: a value at most every 12 blocks (%u in 1200)", n);
    CHECK(has("output[4].volts=-") && !has("output[4].volts=5.") , "  LFO two-way, AUTO: -5..5 V");
    tessera.crow.o[3].range = CR_R_UNI10; clear(); blocks(1200, 1);
    CHECK(!has("output[4].volts=-") && has("output[4].volts=9") , "  RANGE 0-10V: 0..10 V");
    tessera.crow.o[3].mode = CR_OFF; clear(); blocks(30, 1);
    CHECK(count("output[4].volts=0\n") == 1u && !has("output[4].volts=") == 0, "  set OFF: 0 V once, then nothing");
    clear(); blocks(30, 1);
    CHECK(!has("output[4]"), "  .. nothing more");
}

/* 5: crow slow (the queue full): the gate's off is kept, and goes once there is room */
static void full(void)
{
    reset();
    tessera.crow.o[1] = (tess_crout_t){CR_GATE, 0, 0, 0, 0};
    for (uint32_t o = 0; o < 4u; o += 2u) tessera.crow.o[o] = (tess_crout_t){CR_LFO, 0, 0, CR_R_UNI10, 0};
    trk[0].p[P_LRATE] = 127;
    blocks(4, 1); clear();
    trk_note_on(&trk[0], 60, 100);
    blocks(3000, 0);                                    /* (crow takes nothing for 2 s: the queue fills) */
    CHECK(cr_qw - cr_qr <= CR_Q, "crow takes nothing for 2 s: the queue at most %u bytes (%u)", CR_Q, cr_qw - cr_qr);
    trk_note_off(&trk[0], 60);
    blocks(3, 0);
    blocks(60, 1);
    CHECK(has("output[2].volts=5\n") && has("output[2].volts=0\n") && !bad_pkts,
          "  then taken: the gate's on and its off, both, whole lines");
}

/* 6: STOP and MIDI PANIC: the gates low */
static void stop(void)
{
    reset();
    tessera.crow.o[0] = (tess_crout_t){CR_GATE, 0, 0, 0, 0};
    tessera.crow.o[1] = (tess_crout_t){CR_GATE, 1, 0, 0, 0};
    blocks(4, 1);
    trk_note_on(&trk[0], 60, 100); trk_note_on(&trk[1], 64, 100); blocks(2, 1); clear();
    midi_out_stop(); blocks(2, 1);
    CHECK(has("output[1].volts=0\n") && has("output[2].volts=0\n"), "STOP: both gates low (%s)", txt);
    trk_note_on(&trk[0], 60, 100); blocks(2, 1); clear();
    midi_out_panic(); blocks(2, 1);
    CHECK(has("output[1].volts=0\n") && has("output[2].volts=0\n"), "PANIC: the gates low (%s)", txt);
}

/* 7: CLOCK and RESET from PLAY */
static void clocks(void)
{
    reset();
    tessera.crow.o[0] = (tess_crout_t){CR_CLOCK, 2, 0, 0, 0};   /* (1/16) */
    tessera.crow.o[1] = (tess_crout_t){CR_RESET, 0, 0, 0, 0};
    blocks(4, 1); clear();
    transport_req = 1;
    blocks((uint32_t)(FS / CTL), 1);                    /* (a second at 120: two beats, eight sixteenths) */
    CHECK(count("output[1]()\n") >= 8u && count("output[1]()\n") <= 9u && count("output[2]()\n") == 1u,
          "PLAY: CLOCK 1/16 eight pulses in a second at 120 (%u), RESET one (%u)", count("output[1]()\n"),
          count("output[2]()\n"));
    transport_req = 2; blocks(64, 1);
}

/* 8: crow's replies: ^^stream as CROW 1, ^^change as a gate and a clock in */
static void inputs(void)
{
    static const char *s1 = "^^stream(1,2.5)\n\r^^str", *s2 = "eam(1,-1.25)\n\r";
    uint32_t w;
    reset();
    tessera.crow.in[0] = CR_IN_STREAM; tessera.crow.in[1] = CR_IN_GATE;
    blocks(4, 1);
    CHECK(has("crow.reset()") && has("input[1].mode('stream',0.02)\n") && has("input[2].mode('change',1,0.1,'both')\n"),
          "CROW IN: CV and GATE asked of crow (%s)", txt);
    crow_in((const uint8_t *)s1, (uint32_t)strlen(s1));
    CHECK(crow_src(0) == 16383, "  ^^stream(1,2.5): CROW 1 at 0.5 (%d)", crow_src(0));
    crow_in((const uint8_t *)s2, (uint32_t)strlen(s2));
    CHECK(crow_src(0) == -8191, "  a line over two packets, ^^stream(1,-1.25): -0.25 (%d)", crow_src(0));
    crow_in((const uint8_t *)"^^change(2,1)\n\r", 15);
    CHECK(crow_src(1) == 32767, "  ^^change(2,1): CROW 2 high");
    crow_in((const uint8_t *)"syntax error.\n\r^^change(2,0)\n\r", 30);
    CHECK(crow_src(1) == 0, "  an error line left, ^^change(2,0): low");
    {
        cord_t c = {0};
        cord_clear();
        c.src = CS_CROW1; c.dst = CD_CC; c.dst_trk = 0; c.amount = 100;
        cord_set(0, &c);
        crow_in((const uint8_t *)"^^stream(1,5)\n\r", 15);
        CHECK(cord_src(CS_CROW1, 0) == 32767 && cord_bipolar(CS_CROW1, 0) && CS_PROJECT(CS_CROW1) &&
              !strcmp(cord_src_name(CS_CROW2), "CROW 2"), "  CROW 1 as a mod's source: the project's, two-way");
        {
            int32_t sh, sh_off;
            uint8_t bk;
            c.amount = 50; cord_set(0, &c);
            sh = cord_share(cord_get(0));
            c.dst = CD_OFF; cord_set(0, &c);
            cu_state(0, cord_get(0), &sh_off, &bk);
            CHECK(sh == 16383 && sh_off == 16383, "  CROW 1 at 5 V, AMOUNT 50: half, with a destination and without one "
                  "(MODS' mark, MOD SCOPE) (%d, %d)", sh, sh_off);
        }
        cord_clear();
    }
    tessera.crow.in[0] = CR_IN_CLOCK; blocks(2, 1);
    CHECK(has("input[1].mode('change',1,0.1,'rising')\n"), "  CLOCK: rising edges asked");
    w = mi_w;
    crow_in((const uint8_t *)"^^change(1,1)\n\r^^change(1,1)\n\r", 30);
    CHECK(!crow_src(0), "  CLOCK: CROW 1 stays 0 (its pulses go to the clock in)");
    CHECK(mi_w - w == 2u && (midi_in_q[w % MQ] >> 8 & 0xFFu) == 0xF8u && (midi_in_q[w % MQ] >> 4 & 15u) == 1u,
          "  two rising edges (crow says only those): two MIDI clock pulses from crow's device (%u)", mi_w - w);
    tessera.crow.in[0] = tessera.crow.in[1] = 0; blocks(2, 1);
    CHECK(has("input[1].mode('none')\n") && has("input[2].mode('none')\n"), "  OFF: the inputs let go");
}

/* 9: saved (TSP_CROW) and read back; all OFF: no part */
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
static void saved(void)
{
    static uint8_t rec[TSP_MAX];
    uint32_t len;
    reset();
    tessera.crow.o[0] = (tess_crout_t){CR_PITCH, 3, 40, 0, -12};
    tessera.crow.o[3] = (tess_crout_t){CR_MOD, 31, 0, CR_R_UNI5, 0};
    tessera.crow.ref = -24; tessera.crow.in[1] = CR_IN_CLOCK;
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(&tessera.crow, 0, sizeof tessera.crow);
    CHECK(len && !load(rec, len) && tessera.crow.o[0].mode == CR_PITCH && tessera.crow.o[0].src == 3u &&
          tessera.crow.o[0].slew == 40u && tessera.crow.o[0].tr == -12 && tessera.crow.o[3].mode == CR_MOD &&
          tessera.crow.o[3].src == 31u && tessera.crow.o[3].range == CR_R_UNI5 && tessera.crow.ref == -24 &&
          tessera.crow.in[1] == CR_IN_CLOCK && !tessera.crow.o[1].mode, "saved and read back: PITCH T4, MOD 32, REF C2, IN 2");
    memset(&tessera.crow, 0, sizeof tessera.crow);
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.crow.o[2].mode = CR_GATE;
    CHECK(len && !load(rec, len) && !tsp_seen.at[TSP_CROW] && !tessera.crow.o[2].mode,
          "  all OFF: no part saved, and a record without it reads as all OFF");
    memset(&tessera.crow, 0, sizeof tessera.crow);
}

/* 10: the pages: CROW and CROW IN in MIDI SETUP's walk, their knobs, CROW's OCT- layer */
static int go(const char *title)
{
    for (uint32_t i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, title)) { ui.home = 0; ui.page = (uint8_t)i; page_entered(); frame(); return page_visible(i); }
    return 0;
}
static void octdn(int down)
{
    if (down) { fm1_in.buttons |= 1u << panel.btn[B_OCTDN]; host_pressed |= 1u << panel.btn[B_OCTDN]; }
    else fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame(); frame();
}
static void pages(void)
{
    uint32_t taps, seen = 0;
    reset();
    song.sel = 2;
    ui.home = 1; frame();
    tm_setup_open();                                    /* (MENU > MIDI SETUP) */
    for (taps = 0; taps < 12u; taps++, page_scroll(1)) {   /* (eleven pages: AUDIO CLK 2026-12-04) */
        if (!ui.home && str_eq(cur_page()->title, "CROW")) seen |= 1u;
        if (!ui.home && str_eq(cur_page()->title, "CROW IN")) seen |= 2u;
    }
    CHECK(seen == 3u, "MIDI SETUP: CROW and CROW IN in its walk (%u)", seen);
    CHECK(go("CROW"), "CROW shown");
    turn(EN_K1, 2); turn(EN_K2, 6); turn(EN_K3, 40); turn(EN_K4, 10);
    CHECK(tessera.cr_sel == 2u && tessera.crow.o[2].mode == CR_MOD && tessera.crow.o[2].src == 31u &&
          tessera.crow.o[2].slew == 10u && !tessera.crow.o[0].mode,
          "CROW: OUT 3, MODE MOD, FROM MOD 32, SLEW 10 (%u %u %u %u)", tessera.cr_sel, tessera.crow.o[2].mode,
          tessera.crow.o[2].src, tessera.crow.o[2].slew);
    turn(EN_K2, -5);
    CHECK(tessera.crow.o[2].mode == CR_PITCH && tessera.crow.o[2].src == NTRK - 1u, "  MODE PITCH: FROM T8 at most (%u)",
          tessera.crow.o[2].src);
    help_find(1);
    CHECK(help.pid == PID_TESS(TX_CR_MODE), "  KNOB 2's help: CROW MODE");
    octdn(1);
    turn(EN_K2, 3); turn(EN_K3, -5); turn(EN_K4, -12);
    help_find(3);
    CHECK(tessera.crow.o[2].range == CR_R_UNI5 && tessera.crow.o[2].tr == -5 && tessera.crow.ref == -12 &&
          help.pid == PID_TESS(TX_CR_REF), "  OCT- held: RANGE 0-5V, TRANSPOSE -5, REF C3; KNOB 4's help REF");
    octdn(0);
    CHECK(!ui.home && str_eq(cur_page()->title, "CROW"), "  OCT- let go: still on CROW");
    CHECK(go("CROW IN"), "CROW IN shown");
    turn(EN_K1, 1); turn(EN_K2, 3);
    CHECK(tessera.crow.in[0] == CR_IN_STREAM && tessera.crow.in[1] == CR_IN_CLOCK, "CROW IN: IN 1 CV, IN 2 CLOCK");
    memset(&tessera.crow, 0, sizeof tessera.crow);
    ui.home = 1; frame();
}

int main(void)
{
    ui_power_on();
    tessera_ensure_init();                              /* (else the first PLAY would set it up afresh) */
    defaults();
    notes();
    nudge();
    kinds();
    full();
    stop();
    clocks();
    inputs();
    saved();
    pages();
    uh_crow = 0;
    printf(fails ? "tm crow test: %d FAILED\n" : "tm crow test: ok\n", fails);
    return fails != 0;
}
