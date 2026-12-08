/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's crow (crow.c): nothing goes to crow while every output and input is OFF; the first one set sends
 * crow.reset(), then each output's settings; PITCH, GATE, TRIG from the track's notes (NUDGE late), ENV and LFO at
 * most every ~9 ms (ENV drawn by crow: an ASL action, dyn values, (true) / (false) a note; PITCH's glide only legato), the queue's packets whole lines ending in a newline; a full queue keeps the gate's off; STOP and
 * PANIC set the gates low; CLOCK and RESET from PLAY; crow's replies (^^stream, ^^change) as the sources CROW 1, 2 and
 * as a clock in; saved (TSP_CROW); the pages CROW and CROW IN. crow ii: Just Friends' lines (mode, play_voice with the
 * voices picked here, HELD and PLUCK, a fixed voice, NUDGE, STOP, the rate cap, mode(0)), W/ synth's (ar_mode as
 * NOTES, its four voices, beside JF's), saved (TSP_CROWII), the page CROW II; MODS onto JF RUN and W/'s settings.
 * CLOCK's 1/2, BAR and triplets on the bar lines; RESET at SECT, PHRASE, LOOP, ENTRY. Built as Tessera MIDI by tests/run_tests.sh (the USB
 * side, the CDC device on the host: tests/usb_host_test.c, UH_CDC) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <math.h>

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
        if ((b[n - 1u] != '\n' && n != 64u) || n > 64u) bad_pkts++;   /* (64 and no newline: a long line's piece) */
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
    memset(&tessera.ii, 0, sizeof tessera.ii);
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

/* 4b: ENV drawn by crow: the action once, a line a note-on and the last note-off, timed as the track's envelope; the
 * levels and the decay as dyn values when they change; no stream. PITCH glides only from a held note */
static void env(void)
{
    reset();
    trk[0].p[P_ATK] = 0; trk[0].p[P_DEC] = 127; trk[0].p[P_SUS] = 127; trk[0].p[P_REL] = 127;
    tessera.crow.o[0] = (tess_crout_t){CR_ENV, 0, 0, 0, 0};
    blocks(4, 1);
    CHECK(has("output[1].slew=0\noutput[1].volts=0\noutput[1].action={held{to(dyn{t=5},dyn{a=0.001}),to(dyn{s=5},dyn{d=0})},"
              "to(dyn{b=0},dyn{r=9.997})}\n") && !bad_pkts,
          "ENV: at 0 V, then crow's envelope: held attack + decay, release, dyn values (%s)", txt);
    clear();
    trk_note_on(&trk[0], 60, 100); blocks(2, 1);
    CHECK(has("output[1].dyn.a=0.001 output[1](true)\n"), "  a note: its attack time, then (true) (%s)", txt);
    clear();
    blocks(600, 1);
    CHECK(!has("output[1]"), "  held: nothing more (no stream) (%s)", txt);
    trk_note_off(&trk[0], 60); blocks(2, 1);
    CHECK(has("output[1].dyn.r=9.997 output[1](false)\n"), "  let go at the top: REL's whole time, then (false) (%s)", txt);
    clear();
    trk_note_on(&trk[0], 60, 100); blocks(1, 1); trk_note_on(&trk[0], 64, 100); blocks(2, 1);
    trk_note_off(&trk[0], 60); blocks(2, 1);
    CHECK(count("(true)") == 2u && !has("(false)"), "  a second note: (true) again; one of two let go: no (false)");
    trk_note_off(&trk[0], 64); blocks(2, 1); clear();
    blocks(2000, 1);                                    /* (the release half way: REL 10 s) */
    trk[0].p[P_ATK] = 127;                              /* (ATK 10 s; 2000 blocks, ~1.45 s, of the 10 s release gone) */
    trk_note_on(&trk[0], 60, 100); blocks(2, 1);
    CHECK(has("output[1].dyn.a=1.4"), "  a note while it falls: the attack for what is left, ~1.45 s of 10 (%s)", txt);
    clear(); blocks(100, 1); trk_note_off(&trk[0], 60); blocks(2, 1);
    CHECK(has("output[1].dyn.r=8.") && has("(false)"), "  let go on the way up: the release from there, ~8.6 s of 10 (%s)", txt);
    trk[0].p[P_ATK] = 0;
    clear();
    trk[0].p[P_SUS] = 64; tessera.crow.o[0].range = CR_R_BI5; blocks(30, 1);
    CHECK(has("output[1].dyn.t=5\n") == 0 && has("output[1].dyn.s=0.039\n") && has("output[1].dyn.b=-5\n") &&
          has("output[1].dyn.d=4.958\n"), "  SUS 64, RANGE 5V BI: s, b, d as dyn values, t as it was (%s)", txt);
    clear(); blocks(30, 1);
    CHECK(!txn, "  .. and nothing more while unchanged");
    trk[0].p[P_SUS] = 127; tessera.crow.o[0].range = 0;
    trk_note_on(&trk[0], 60, 100); blocks(30, 1); clear();
    midi_out_panic(); blocks(2, 1);
    CHECK(has("output[1](false)\n") && !has("output[1].volts"), "  PANIC: the held envelope lets go (%s)", txt);
    blocks(30, 1);
    tessera.crow.o[0].mode = CR_OFF; clear(); blocks(4, 1);
    CHECK(has("output[1].volts=0\n"), "  set OFF: 0 V (a volts= ends the action)");
    /* PITCH: glide from a held note only */
    reset();
    tessera.crow.o[1] = (tess_crout_t){CR_PITCH, 0, 50, 0, 0};
    blocks(4, 1); clear();
    trk_note_on(&trk[0], 72, 100); blocks(2, 1);
    CHECK(has("output[2](to(1,0))\n") && !has("output[2].volts"), "PITCH, SLEW set: a note after silence jumps (%s)", txt);
    clear();
    trk_note_on(&trk[0], 74, 100); blocks(2, 1);
    CHECK(has("output[2].volts=1.167\n"), "  a note while one is held glides (%s)", txt);
    trk_note_off(&trk[0], 72); trk_note_off(&trk[0], 74); blocks(2, 1); clear();
    trk_note_on(&trk[0], 60, 100); trk_note_on(&trk[0], 64, 100); blocks(2, 1);
    CHECK(has("output[2](to(0.333,0))\n"), "  a chord after silence: its last note, at once (%s)", txt);
    trk_note_off(&trk[0], 60); trk_note_off(&trk[0], 64); blocks(2, 1);
}

/* 8b: CROW IN NOTE: a CV as T2's notes (seen here on crow's own PITCH and GATE from T2): each new note; with the other
 * input on GATE, the note at each gate, ~5 ms on (the CV may come after its gate), held while the gate is high */
static void cv_notes(void)
{
#define SAY(x) crow_in((const uint8_t *)(x), (uint32_t)strlen(x))
    uint32_t b;
    reset();
    tessera.crow.in[0] = CR_IN_NOTE + 1u;
    tessera.crow.o[0] = (tess_crout_t){CR_PITCH, 1, 0, 0, 0};
    tessera.crow.o[1] = (tess_crout_t){CR_GATE, 1, 0, 0, 0};
    blocks(4, 1);
    CHECK(has("input[1].mode('scale',{0,1,2,3,4,5,6,7,8,9,10,11})\n"), "NOTE T2: crow's scale mode, chromatic (%s)", txt);
    clear();
    SAY("^^scale(1,{index=7,octave=1,note=7,volts=1.5833333333333})\n\r"); blocks(2, 1);
    CHECK(has("output[1].volts=1.583\n") && has("output[2].volts=5\n"), "  1.58 V: G4 on T2 (PITCH, GATE) (%s)", txt);
    clear();
    SAY("^^scale(1,{index=0,octave=-1,note=0,volts=-1})\n\r"); blocks(2, 1);
    CHECK(has("output[1].volts=-1\n") && !has("output[2].volts=0"), "  -1 V: C3, the gate held over (legato) (%s)", txt);
    tessera.crow.in[1] = CR_IN_GATE; blocks(4, 1); clear();
    CHECK(1, "  IN 2 GATE:");
    SAY("^^scale(1,{index=0,octave=1,note=0,volts=1})\n\r"); blocks(4, 1);
    CHECK(!has("output[1].volts=1\n") && !has("output[2].volts=5"), "    a new CV alone plays nothing (%s)", txt);
    SAY("^^change(2,1)\n\r");
    for (b = 0; b < 30u && !has("output[2].volts=5"); b++) blocks(1, 1);
    CHECK(has("output[1].volts=1\n") && b >= 5u && b <= 9u, "    a gate: the CV's note, %u blocks on (%s)", b, txt);
    clear(); blocks(80, 1);
    CHECK(!has("output[2].volts=0"), "    held while the gate is high");
    SAY("^^change(2,0)\n\r"); blocks(2, 1);
    CHECK(has("output[2].volts=0\n"), "    the gate's fall ends it (%s)", txt);
    clear();
    SAY("^^change(2,1)\n\r"); blocks(2, 1);
    SAY("^^change(2,0)\n\r");                         /* (a trigger: low before the note goes) */
    for (b = 0; b < 30u && !has("output[2].volts=5"); b++) blocks(1, 1);
    CHECK(has("output[2].volts=5"), "    a trigger, 1.5 ms: its note still plays (%s)", txt);
    clear();
    for (b = 0; b < 200u && !has("output[2].volts=0"); b++) blocks(1, 1);
    CHECK(b >= 65u && b <= 75u, "    .. for ~50 ms (CR_NT_MIN), not a block (%u blocks)", b);
    clear();
    SAY("^^change(2,1)\n\r"); blocks(2, 1);
    SAY("^^scale(1,{index=0,octave=2,note=0,volts=2})\n\r"); blocks(10, 1);
    CHECK(has("output[1].volts=2\n") && !has("output[1].volts=1\n"), "    the CV 1.5 ms after its gate: still that note (%s)", txt);
    clear();
    SAY("^^scale(1,{index=0,octave=3,note=0,volts=3})\n\r"); blocks(2, 1);
    SAY("^^change(2,1)\n\r");                         /* (a 1 again: its 0 lost on the way, Theo 2026-12-08: a hub) */
    for (b = 0; b < 30u && !has("output[1].volts=3\n"); b++) blocks(1, 1);
    CHECK(has("output[1].volts=3\n"), "    a 1 again, the 0 before it lost: still a new gate, its note (%s)", txt);
    tessera.crow.in[0] = CR_IN_OFF; blocks(3, 1);
    CHECK(has("output[2].volts=0\n") && has("input[1].mode('none')"), "  IN 1 OFF: its note ends (%s)", txt);
    tessera.crow.in[1] = CR_IN_OFF; blocks(2, 1);
#undef SAY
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

/* 7b: CLOCK's divisions on the bar lines (1/2, BAR, 1/8T); RESET's FROM: SECT, PHRASE (FORM's), LOOP, ENTRY */
static void events(void)
{
    reset();
    tessera.fc_form = 2; tessera.fc_phrase = 0;         /* (ABAC, 4-bar phrases: 8 s at 120) */
    tessera.fc_rep[0] = 2;                              /* (A twice: A A B A C) */
    tessera.crow.o[0] = (tess_crout_t){CR_CLOCK, CR_CK_2, 0, 0, 0};
    tessera.crow.o[1] = (tess_crout_t){CR_CLOCK, CR_CK_BAR, 0, 0, 0};
    tessera.crow.o[2] = (tess_crout_t){CR_CLOCK, CR_CK_8T, 0, 0, 0};
    tessera.crow.o[3] = (tess_crout_t){CR_RESET, CR_RS_PHRASE, 0, 0, 0};
    blocks(4, 1); clear();
    transport_req = 1;
    blocks((uint32_t)(FS * 13u / 4u / CTL), 1);          /* (3.25 s: bars at 0, 2 s) */
    CHECK(count("output[1]()\n") == 4u && count("output[2]()\n") == 2u && count("output[3]()\n") >= 19u &&
          count("output[3]()\n") <= 20u, "CLOCK 1/2: 4 in 3.25 s (%u); BAR: 2 (%u); 1/8T: three a beat, 19-20 (%u)",
          count("output[1]()\n"), count("output[2]()\n"), count("output[3]()\n"));
    CHECK(count("output[4]()\n") == 1u, "  RESET PHRASE: PLAY's only, before the phrase line (%u)", count("output[4]()\n"));
    transport_req = 2; blocks(64, 1);
    tessera.crow.o[0] = (tess_crout_t){CR_RESET, CR_RS_SECT, 0, 0, 0};
    tessera.crow.o[1] = (tess_crout_t){CR_RESET, CR_RS_LOOP + 1, 0, 0, 0};
    tessera.crow.o[2] = (tess_crout_t){CR_RESET, CR_RS_ENTRY, 0, 0, 0};
    blocks(4, 1); clear();
    transport_req = 1;
    blocks((uint32_t)(FS * 17u / CTL), 1);               /* (17 s: phrase lines at 8 s (A again), 16 s (B)) */
    CHECK(count("output[4]()\n") == 3u && count("output[1]()\n") == 2u, "RESET PHRASE: PLAY + two phrase lines (%u); "
          "SECT: PLAY + A to B, not A to A (%u)", count("output[4]()\n"), count("output[1]()\n"));
    CHECK(count("output[2]()\n") == 9u && count("output[3]()\n") == 1u, "  LOOP T2: PLAY + each bar (its 16 steps "
          "of 1/16) (%u); ENTRY: PLAY's alone, none left (%u)", count("output[2]()\n"), count("output[3]()\n"));
    clear();
    trk[1].seq_pass++; et.out ^= 1u;                    /* (T2's pattern again; ENTRIES takes T1 out) */
    blocks(4, 1);
    CHECK(count("output[2]()\n") == 1u && count("output[3]()\n") >= 1u && !has("output[1]()") && !has("output[4]()"),
          "  T2 loops: LOOP T2 fires; ENTRIES changes: ENTRY fires; SECT, PHRASE not (%s)", txt);
    transport_req = 2; blocks(64, 1);
    tessera.fc_form = 0; tessera.fc_rep[0] = 1;
    {
        char v[8], w[8];
        const char *u;
        tessera.cr_sel = 1; param_format(&TX_DESC[TX_CR_SRC], CR_RS_LOOP + 1, v, &u);
        tessera.cr_sel = 2; param_format(&TX_DESC[TX_CR_SRC], CR_RS_ENTRY, w, &u);
        CHECK(!strcmp(v, "LOOP T2") && !strcmp(w, "ENTRY"), "  FROM shows LOOP T2, ENTRY (%s, %s)", v, w);
        tessera.crow.o[0] = (tess_crout_t){CR_CLOCK, CR_CK_16T, 0, 0, 0};
        tessera.cr_sel = 0; param_format(&TX_DESC[TX_CR_SRC], CR_CK_16T, v, &u);
        CHECK(!strcmp(v, "1/16T"), "  .. and CLOCK's 1/16T (%s)", v);
        tessera.cr_sel = 0;
    }
}

/* 11: MODS onto JF RUN and W/ synth's settings (ii_mods) */
static void ii_mods(void)
{
    cord_t c = {0};
    reset();
    c.dst = CD_JF_RUN; c.offset = 50;                   /* (a fixed mod: OFFSET 50 %, 2.5 V) */
    cord_set(0, &c);
    blocks(4, 1);
    CHECK(has("crow.reset()\n") && has("ii.jf.run_mode(1) ii.jf.run(2.5)"), "a mod onto JF RUN: crow ours, RUN mode on, "
          "2.5 V (%s)", txt);
    clear();
    blocks(40, 1);
    CHECK(!txn, "  unchanged: nothing more (%s)", txt);
    c.offset = -100; cord_set(0, &c);
    c.dst = CD_WS_LPGT; c.offset = 20; cord_set(1, &c);
    blocks(20, 1);
    CHECK(has("ii.jf.run(-5)") && has("ii.wsyn.lpg_time(1)") && !has("run_mode"), "  changed: -5 V; W/ LPG TIME 1 V "
          "beside it (%s)", txt);
    clear();
    c.dst = CD_OFF; cord_set(0, &c); cord_set(1, &c);
    blocks(20, 1);
    CHECK(!strcmp(txt, "ii.jf.run_mode(0)\n"), "  none onto RUN: its mode off; W/ left as it is (%s)", txt);
    CHECK(cord_dest(CD_WS_LPGS) && cord_dest(CD_WS_LPGS)->kind == CK_II && cord_dest(CD_JF_RUN + 6u) == cord_dest(CD_WS_LPGS),
          "  135..141: JF RUN, W/ CURVE RAMP FM FMENV LPG SYMM, the project's");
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

/* 11: crow ii to Just Friends: the exact lines */
static void ii_jf(void)
{
    uint32_t b, n;
    reset();
    tessera.ii.to[0] = II_JF;
    blocks(4, 1);
    CHECK(!strcmp(txt, "crow.reset()\nii.pullup(true) ii.jf.mode(1)\n"), "JF set on T1: crow.reset(), then pull-ups and "
          "JF's synth mode, once (%s)", txt);
    clear();
    trk_note_on(&trk[0], 60, 127); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(1,1,5)\n"), "  C4 at 127: voice 1, 1 V (C3 0 V), 5 V (%s)", txt);
    clear();
    trk_note_on(&trk[0], 48, 100); trk_note_on(&trk[0], 52, 100); trk_note_on(&trk[0], 55, 100); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(2,0,3.94) ii.jf.play_voice(3,0.333,3.94)\nii.jf.play_voice(4,0.583,3.94)\n") &&
          !bad_pkts, "  a chord at 100: voices 2 3 4, 3.94 V, on lines of a packet each (%s)", txt);
    clear();
    trk_note_off(&trk[0], 60); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(1,1,0)\n"), "  HELD: C4's off its voice at level 0 (%s)", txt);
    clear();
    trk_note_on(&trk[0], 62, 100); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(5,1.167,3.94)\n"), "  a new note: a voice never used (5) before the one just "
          "let go (%s)", txt);
    clear();
    trk_note_on(&trk[0], 64, 100); trk_note_on(&trk[0], 65, 100); blocks(2, 1);
    CHECK(has("ii.jf.play_voice(6,1.333,3.94)") && has("ii.jf.play_voice(1,1.417,3.94)"), "  then 6, then 1, the one "
          "free (%s)", txt);
    clear();
    trk_note_on(&trk[0], 67, 100); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(2,1.583,3.94)\n"), "  all six held: the oldest note's (2) taken (%s)", txt);
    clear();
    trk_note_off(&trk[0], 48); blocks(2, 1);
    CHECK(!txn, "  the stolen note's off: nothing (%s)", txt);
    tessera.ii.to[1] = II_JF1 + 2;                      /* (T2: JF 3) */
    trk_note_on(&trk[1], 72, 100); blocks(2, 1); clear();
    trk_note_on(&trk[1], 74, 100); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(3,2.167,3.94)\n"), "  T2 on JF 3: its notes on voice 3 alone (%s)", txt);
    clear();
    trk_note_off(&trk[1], 72); blocks(2, 1);
    CHECK(!txn, "  .. the replaced note's off: nothing");
    trk_note_on(&trk[0], 69, 100); trk_note_on(&trk[0], 71, 100); blocks(2, 1);
    CHECK(!has("play_voice(3,"), "  T1's poly notes skip voice 3 (%s)", txt);
    clear();
    midi_out_stop(); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(0,0,0)\n"), "STOP: every JF voice at level 0, one call (%s)", txt);
    clear();
    tessera.ii.pluck = 1;
    trk_note_on(&trk[0], 60, 100); blocks(2, 1); trk_note_off(&trk[0], 60); blocks(2, 1);
    CHECK(count("\n") == 1u && has(",1,3.94)\n") && !has(",0)"), "PLUCK: the note, no off (%s)", txt);
    tessera.ii.pluck = 0;
    trk[0].p[P_MNUDGE] = 10; blocks(2, 1); clear();
    trk_note_on(&trk[0], 60, 100);
    for (b = 0; b < 200u && !has("play_voice"); b++) blocks(1, 1);
    CHECK(b * CTL * 1000u / FS >= 9u && b * CTL * 1000u / FS <= 11u, "NUDGE 10 ms: the ii note 10 ms late (%u ms)",
          b * CTL * 1000u / FS);
    trk_note_off(&trk[0], 60); blocks(40, 1);
    trk[0].p[P_MNUDGE] = 0;
    midi_out_stop(); blocks(4, 1); blocks(100, 1); clear();
    for (n = 0; n < 24u; n++) trk_note_on(&trk[0], 40 + n, 100);   /* (24 at once: past crow's ii queue of 16) */
    for (b = 1, n = 1; b <= 30u; b++) {
        blocks(1, 1);
        if (count("play_voice") > II_BURST + b / II_RATE) n = 0;
    }
    CHECK(n && !bad_pkts && count("play_voice") == 24u, "24 notes at once: at most %u calls, then one each %u blocks; all "
          "24 in the end, whole lines (%u)", II_BURST, II_RATE, count("play_voice"));
    for (n = 0; n < 24u; n++) trk_note_off(&trk[0], 40 + n);
    blocks(60, 1); clear();
    tessera.ii.to[0] = tessera.ii.to[1] = II_OFF; blocks(4, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(0,0,0) ii.jf.mode(0)\n"), "no track on JF any more: its voices let go, "
          "mode(0) (%s)", txt);
    clear(); blocks(40, 1);
    CHECK(!txn, "  then nothing (%s)", txt);
}

/* 12: crow ii to W/ synth: ar_mode as NOTES, four voices, beside JF */
static void ii_ws(void)
{
    reset();
    tessera.ii.to[2] = II_WS;
    blocks(4, 1);
    CHECK(!strcmp(txt, "crow.reset()\nii.pullup(true) ii.wsyn.ar_mode(0)\n"), "W/ set on T3: pull-ups, ar_mode(0) "
          "(HELD), no mode call (%s)", txt);
    clear();
    trk_note_on(&trk[2], 60, 127); blocks(2, 1); trk_note_off(&trk[2], 60); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.wsyn.play_voice(1,1,5)\nii.wsyn.play_voice(1,1,0)\n"), "  C4 at 127 on voice 1, its off at "
          "level 0 (%s)", txt);
    clear();
    tessera.ii.pluck = 1; blocks(2, 1);
    CHECK(!strcmp(txt, "ii.pullup(true) ii.wsyn.ar_mode(1)\n"), "  NOTES PLUCK: ar_mode(1) (%s)", txt);
    clear();
    trk_note_on(&trk[2], 62, 100); blocks(2, 1); trk_note_off(&trk[2], 62); blocks(2, 1);
    CHECK(count("\n") == 1u && has("ii.wsyn.play_voice(") && has(",1.167,3.94)\n"), "  .. a note, no off (%s)", txt);
    tessera.ii.pluck = 0; blocks(2, 1); clear();
    for (uint32_t n = 0; n < 5u; n++) trk_note_on(&trk[2], 48 + n, 100);
    blocks(4, 1);
    CHECK(count("ii.wsyn.play_voice(") == 5u && !has("play_voice(5,") && !has("play_voice(0,"), "  five notes on four "
          "voices: the fifth takes the oldest (%s)", txt);
    for (uint32_t n = 0; n < 5u; n++) trk_note_off(&trk[2], 48 + n);
    blocks(4, 1); clear();
    tessera.ii.to[0] = II_JF; tessera.ii.to[3] = II_WS1 + 3;   /* (T1 JF, T4 W/ 4) */
    blocks(4, 1); clear();
    trk_note_on(&trk[0], 60, 100); trk_note_on(&trk[2], 64, 100); trk_note_on(&trk[3], 67, 100); blocks(2, 1);
    CHECK(has("ii.jf.play_voice(1,1,3.94)") && has("ii.wsyn.play_voice(4,1.583,3.94)") && has("ii.wsyn.play_voice(") &&
          count("play_voice(4,") == 1u, "JF and W/ together: T1 on JF, T3 on W/ (not voice 4), T4 on W/ 4 (%s)", txt);
    clear();
    midi_out_stop(); blocks(4, 1);
    CHECK(has("ii.jf.play_voice(0,0,0)") && has("ii.wsyn.play_voice(1,") && has("ii.wsyn.play_voice(4,") &&
          count(",0)") == 5u, "STOP: JF's six in one call, W/'s four one each (W/ has no 'all') (%s)", txt);
    clear();
    memset(&tessera.ii, 0, sizeof tessera.ii); blocks(40, 1);   /* (STOP spent the rate's calls: these wait) */
    CHECK(has("ii.jf.mode(0)") && !has("ar_mode") && count("ii.wsyn.play_voice(") == 4u, "all OFF: JF's mode(0); W/'s "
          "voices let go, no mode call (%s)", txt);
}

/* 13: JF UNI, W/ UNI and JF KIT */
static void ii_uni_kit(void)
{
    reset();
    tessera.ii.to[0] = II_JFU; tessera.ii.to[1] = II_WSU;
    blocks(4, 1); clear();
    trk_note_on(&trk[0], 60, 127); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(0,1,5)\n"), "JF UNI: a note on voice 0, all six, one call (%s)", txt);
    clear();
    trk_note_on(&trk[0], 62, 127); trk_note_off(&trk[0], 60); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(0,1.167,5)\n"), "  legato: the new note, the old one's off nothing (%s)", txt);
    clear();
    trk_note_off(&trk[0], 62); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(0,1.167,0)\n"), "  its off: one call at level 0 (%s)", txt);
    clear();
    trk_note_on(&trk[1], 48, 127); blocks(4, 1);
    CHECK(count("ii.wsyn.play_voice(") == 4u && has("play_voice(1,0,5)") && has("play_voice(4,0,5)"), "W/ UNI: on "
          "voices 1 to 4 (%s)", txt);
    clear();
    trk_note_off(&trk[1], 48); blocks(4, 1);
    CHECK(count(",0)") == 4u, "  its off: four at level 0 (%s)", txt);
    clear();
    tessera.ii.to[2] = II_JFK; blocks(4, 1);
    CHECK(!strcmp(txt, "ii.jf.play_voice(0,0,0) ii.pullup(true) ii.jf.mode(0)\n"), "JF KIT on T3: JF UNI's voices "
          "let go, synth mode off with the pull-ups, once (%s)", txt);
    clear();
    trk_note_on(&trk[2], 50, 127); trk_note_on(&trk[2], 59, 100); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.vtrigger(3,5) ii.jf.vtrigger(6,3.94)\n"), "  D3 IDENTITY..: channel 3, B3 channel 6 "
          "(each six semitones), at the velocity (%s)", txt);
    clear();
    trk_note_off(&trk[2], 50); blocks(2, 1);
    CHECK(!strcmp(txt, "ii.jf.vtrigger(3,0)\n"), "  HELD: its off at level 0 (%s)", txt);
    clear();
    trk_note_on(&trk[0], 60, 127); blocks(2, 1);
    CHECK(!has("ii.jf."), "  T1's JF UNI quiet while a track is on JF KIT (%s)", txt);
    clear();
    midi_out_stop(); blocks(4, 1);
    CHECK(has("ii.jf.vtrigger(6,0)") && !has("vtrigger(3,"), "STOP: the held channel let go (%s)", txt);
    clear();
    tessera.ii.to[2] = II_OFF; blocks(4, 1);
    CHECK(!strcmp(txt, "ii.pullup(true) ii.jf.mode(1)\n"), "JF KIT off: T1's JF UNI turns synth mode on again (%s)", txt);
    clear();
    tessera.ii.to[2] = II_JFK; trk_note_on(&trk[0], 60, 127); blocks(4, 1);
    CHECK(count("mode(") == 1u && has("ii.jf.mode(0)") && !has("mode(1)"), "  on again: one mode(0), the note none "
          "(%s)", txt);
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
    tessera.ii.to[3] = II_JF;
    CHECK(len && !load(rec, len) && !tsp_seen.at[TSP_CROW] && !tessera.crow.o[2].mode && !tsp_seen.at[TSP_CROWII] &&
          !tessera.ii.to[3], "  all OFF: no part saved, and a record without it reads as all OFF (crow ii's too)");
    memset(&tessera.crow, 0, sizeof tessera.crow);
    tessera.ii.to[0] = II_JF; tessera.ii.to[7] = II_JF1 + 5; tessera.ii.to[5] = II_WS1 + 3; tessera.ii.pluck = 1;
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(&tessera.ii, 0, sizeof tessera.ii);
    CHECK(len && !load(rec, len) && tsp_seen.at[TSP_CROWII] && tessera.ii.to[0] == II_JF && tessera.ii.to[7] == II_JF1 + 5 &&
          !tessera.ii.to[1] && tessera.ii.to[5] == II_WS1 + 3 && tessera.ii.pluck == 1u && !tsp_seen.at[TSP_CROW],
          "crow ii saved (TSP_CROWII) and read back: T1 JF, T8 JF 6, T6 W/ 4, PLUCK");
    memset(&tessera.ii, 0, sizeof tessera.ii);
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
    for (taps = 0; taps < 13u; taps++, page_scroll(1)) {   /* (thirteen pages: TUNER 2026-12-07) */
        if (!ui.home && str_eq(cur_page()->title, "CROW")) seen |= 1u;
        if (!ui.home && str_eq(cur_page()->title, "CROW IN")) seen |= 2u;
        if (!ui.home && str_eq(cur_page()->title, "CROW II")) seen |= 4u;
    }
    CHECK(seen == 7u, "MIDI SETUP: CROW, CROW IN and CROW II in its walk (%u)", seen);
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
    {                                                   /* SET (OCT- held, KNOB 1): the outputs from T3 and T4 */
        tess_crout_t was[TESS_CR_OUTS];
        tessera.crow.o[0] = (tess_crout_t){CR_LFO, 6, 20, CR_R_BI5, 0};
        tessera.crow.o[1].slew = 7;
        memcpy(was, tessera.crow.o, sizeof was);
        octdn(1);
        help_find(0);
        CHECK(help.hp == HP_CR_SET, "  OCT- held, KNOB 1: SET, its help CROW SET");
        turn(EN_K1, 1);
        CHECK(tessera.crow.o[0].mode == CR_PITCH && tessera.crow.o[0].src == 2u && tessera.crow.o[1].mode == CR_GATE &&
              tessera.crow.o[1].src == 2u && tessera.crow.o[2].mode == CR_PITCH && tessera.crow.o[2].src == 3u &&
              tessera.crow.o[3].mode == CR_GATE && tessera.crow.o[3].src == 3u && tessera.crow.o[0].slew == 20u &&
              tessera.crow.o[1].slew == 7u && tessera.crow.o[0].range == CR_R_BI5,
              "  SET 2 VOICE: 1 PITCH T3, 2 GATE T3, 3 PITCH T4, 4 GATE T4; SLEW and RANGE kept");
        turn(EN_K1, 1);
        CHECK(tessera.crow.o[1].mode == CR_ENV && tessera.crow.o[3].mode == CR_ENV && tessera.crow.o[3].src == 3u,
              "  2V ENV: ENV in place of GATE");
        turn(EN_K1, 1);
        CHECK(tessera.crow.o[0].mode == CR_GATE && tessera.crow.o[0].src == 2u && tessera.crow.o[3].mode == CR_GATE &&
              tessera.crow.o[3].src == 5u, "  4 GATE: T3 .. T6");
        turn(EN_K1, 1);
        CHECK(tessera.crow.o[0].mode == CR_CLOCK && tessera.crow.o[0].src == 2u && tessera.crow.o[1].mode == CR_RESET &&
              tessera.crow.o[2].src == 0u && tessera.crow.o[3].src == 1u, "  CLK RST: CLOCK 1/16, RESET, 1/4, 1/8");
        turn(EN_K1, -9);
        CHECK(!memcmp(was, tessera.crow.o, sizeof was), "  back to --: the outputs as they were");
        turn(EN_K1, 3);
        octdn(0);
        CHECK(tessera.crow.o[2].mode == CR_GATE && tessera.crow.o[2].src == 4u, "  4 GATE, OCT- let go: kept");
        octdn(1);
        turn(EN_K1, 1);
        CHECK(tessera.crow.o[0].mode == CR_PITCH && tessera.crow.o[3].mode == CR_GATE, "  OCT- again: SET from -- (2 VOICE)");
        turn(EN_K1, -1);
        CHECK(tessera.crow.o[2].mode == CR_GATE && tessera.crow.o[2].src == 4u, "  -- now: the 4 GATE kept before");
        octdn(0);
        memset(&tessera.crow, 0, sizeof tessera.crow);
    }
    CHECK(go("CROW IN"), "CROW IN shown");
    turn(EN_K1, 1); turn(EN_K2, 3);
    CHECK(tessera.crow.in[0] == CR_IN_STREAM && tessera.crow.in[1] == CR_IN_CLOCK, "CROW IN: IN 1 CV, IN 2 CLOCK");
    memset(&tessera.crow, 0, sizeof tessera.crow);
    CHECK(go("CROW II"), "CROW II shown");
    turn(EN_K1, 3); turn(EN_K2, 1);
    help_find(1);
    CHECK(tessera.ii.to[2] == II_JF1 + 1 && !tessera.ii.to[0] && tessera.ii.pluck == 1u && help.pid == PID_TESS(TX_II_NOTES),
          "CROW II: T3 TO JF 2, NOTES PLUCK (0x2FF on the page); KNOB 2's help CROW II NOTES (%u %u)", tessera.ii.to[2],
          tessera.ii.pluck);
    help_find(2);
    CHECK(help.pid != PID_TESS(TX_II_NOTES) && help.pid != PID_TESS(TX_II), "  KNOB 3: none of crow ii's (%x)", help.pid);
    memset(&tessera.ii, 0, sizeof tessera.ii);
    ui.home = 1; frame();
}

/* 12: TUNER: crow's input 1 in freq mode while the page shows; the note heard; AUTO against a simulated oscillator.
 * crow's reading as its ftrack.c would make it: the rising edges come k or k + 1 blocks (of 1500 a second) apart, each
 * gap counting 1500 / gap once, so the mean of those (crow's smoothing) is high under 1500 Hz */
static double vco_f0 = 130.0, vco_k = 0.98, vco_wob;   /* the oscillator: f0 at 0 V, 2^(k V); a wobble (cents) */
static int vco_on = 1;
static double crow_reads(double f)
{
    double g = 1500.0 / f, k = floor(g), q = g - k;
    return f >= 1500.0 ? f : 1500.0 / k - q * 1500.0 / (k * (k + 1.0));
}
static double out1_volts(void)                          /* output 1's volts, the last line that set them */
{
    const char *a = 0, *p;
    double v = 0;
    for (p = txt; (p = strstr(p, "output[1]")) != 0; p++)
        if (!strncmp(p + 9, "(to(", 4) || !strncmp(p + 9, ".volts=", 7)) a = p;
    if (a) v = atof(a + (a[9] == '(' ? 13 : 16));
    return v;
}
static void feed(double f)
{
    char b[48];
    snprintf(b, sizeof b, "^^freq(1,%.14g)\n\r", crow_reads(f));
    crow_in((const uint8_t *)b, (uint32_t)strlen(b));
}
static double vco_now(void) { static uint32_t n; return vco_f0 * pow(2.0, out1_volts() * vco_k + vco_wob * ((++n % 3u) - 1.0) / 1200.0); }
static void run_ms(uint32_t ms)                         /* the page drawn, crow's reading every 100 ms */
{
    for (uint32_t i = 0; i < ms / 100u; i++) {
        blocks(TN_BLK(100u), 1);
        frame();
        if (vco_on) feed(vco_now());
    }
}
static double cents_off(double f, int note)             /* f against note's pitch class (A4 440), -600 .. 600 */
{
    double c = fmod(1200.0 * log2(f / (440.0 * pow(2.0, (note - 69) / 12.0))), 1200.0);
    return c > 600.0 ? c - 1200.0 : c < -600.0 ? c + 1200.0 : c;
}
static void tuner(void)
{
    char b[32];
    double c1, c2;
    reset();
    vco_on = 0;
    CHECK(go("TUNER"), "TUNER shown");
    run_ms(100);
    CHECK(has("crow.reset()\n") && has("input[1].mode('freq',0.1)\n"), "TUNER, all else OFF: crow reset, input 1 freq (%s)", txt);
    feed(440.0); blocks(2, 1);
    CHECK(tn.p >= 68997 && tn.p <= 69003 && crow_tuner_line(0, b, sizeof b) && !strncmp(b, "A4 ", 3),
          "  crow's ^^freq for 440 Hz (it reads %.2f): A4, %d tenths of a cent off (%s)", crow_reads(440.0), tn.p - 69000, b);
    crow_tuner_line(1, b, sizeof b);
    CHECK(!strcmp(b, "440.0 HZ"), "  its Hz, crow's bias undone (%s)", b);
    feed(1760.0); blocks(2, 1);
    CHECK(tn.p >= 92997 && tn.p <= 93003, "  1760 Hz (crow exact past 1500): A6 (%d)", tn.p);
    tuning_a4 = 432; feed(432.0); blocks(2, 1);
    CHECK(tn.p >= 68997 && tn.p <= 69003, "  MENU's A4 at 432: 432 Hz is A4 (%d)", tn.p);
    tuning_a4 = 440;
    feed(445.0); blocks(2, 1);
    crow_tuner_line(0, b, sizeof b);
    CHECK(tn.p > 69190 && tn.p < 69200 && !strcmp(b, "A4 +19.5 CENTS"), "  445 Hz: A4 +19.5 cents (%s)", b);
    {   /* a new note, crow's reading slewed as its ftrack.c slews it (each crossing's 1500 / gap through 0.1, then two
         * slews of 0.013 a block, 1500 blocks a second), read every 150 blocks: the needle there well before crow */
        double last = crow_reads(440.0), z = last, zz = last, f = 659.255, ph = 0;   /* (A4 to E5) */
        uint32_t k, ms_fast = 0, ms_crow = 0, gap = 0;
        int steady = 1;
        feed(440.0); blocks(2, 1); feed(440.0); blocks(2, 1); feed(440.0); blocks(2, 1);
        for (k = 1; k <= 1500u; k++) {
            gap++;
            if ((ph += f / 1500.0) >= 1.0) ph -= 1.0, last += 0.1 * (1500.0 / gap - last), gap = 0;
            z += 0.013 * (last - z), zz += 0.013 * (z - zz);
            if (k % 150u == 0u) {
                char l[48];
                snprintf(l, sizeof l, "^^freq(1,%.14g)\n\r", zz);
                crow_in((const uint8_t *)l, (uint32_t)strlen(l));
                blocks(2, 1);
                if (!ms_fast && tn.p >= 76000 - 50 && tn.p <= 76000 + 50) ms_fast = k * 2u / 3u;
                if (!ms_crow && fabs(1200.0 * log2(zz / crow_reads(f))) < 5.0) ms_crow = k * 2u / 3u;
                if (ms_fast && k * 2u / 3u >= ms_fast + 200u) steady &= tn.p >= 76000 - 50 && tn.p <= 76000 + 50;
            }
        }
        CHECK(ms_fast && ms_fast <= 300u && ms_crow >= 400u && steady,
              "  A4 to E5: the needle within 5 cents in %u ms (crow's own reading: %u ms), and stays", ms_fast, ms_crow);
    }
    crow_in((const uint8_t *)"event queue full!\n\r", 19u); blocks(2, 1);
    crow_tuner_line(2, b, sizeof b);
    CHECK(!strcmp(b, "CROW BUSY"), "  crow says its event queue is full: %s", b);
    tn.busy = 0;
    help_find(1);
    CHECK(help.hp == HP_TN_AUTO, "  KNOB 2's help: TUNER AUTO");
    tessera.crow.in[0] = CR_IN_STREAM;
    clear(); run_ms(100);
    CHECK(!has("input[1].mode('stream'"), "  CROW IN 1 set meanwhile: input 1 still the tuner's");
    go("CROW IN"); clear(); blocks(TN_BLK(700u), 1);
    CHECK(has("input[1].mode('stream',0.02)\n") && !has("freq"), "  TUNER left: input 1 as CROW IN has it again (%s)", txt);
    tessera.crow.in[0] = 0; blocks(4, 1);

    /* AUTO: out 1 PITCH from T1 into the oscillator (130 Hz at 0 V, 0.98 octave a volt) */
    reset();
    tessera.crow.o[0] = (tess_crout_t){CR_PITCH, 0, 0, 0, 0};
    tessera.crt.trim[0] = 300;                          /* (a tuning before: BEFORE from it) */
    tessera.cr_sel = 0; vco_wob = 0; vco_on = 1;
    go("TUNER"); run_ms(500);
    turn(EN_K2, 1);
    run_ms(500);
    CHECK(tn.st == TN_RUN && has("output[1](to(0,0))\n"), "AUTO: running, out 1 at 0 V first (%u)", tn.st);
    trk_note_on(&trk[0], 72, 100); run_ms(100); trk_note_off(&trk[0], 72);
    CHECK(out1_volts() == 0.0, "  a note of T1 meanwhile: not on the output");
    run_ms(9000);
    crow_tuner_line(2, b, sizeof b);
    CHECK(tn.st == TN_DONE && tn.after > -30 && tn.after < 30 && (tn.before > 200 || tn.before < -200),
          "  DONE: %s (TRIM %d, STRETCH %d)", b, tessera.crt.trim[0], tessera.crt.str[0]);
    go("CROW"); blocks(TN_BLK(700u), 1); clear();
    trk_note_on(&trk[0], 60, 100); blocks(2, 1); trk_note_off(&trk[0], 60); blocks(2, 1);
    c1 = cents_off(vco_f0 * pow(2.0, out1_volts() * vco_k), 60);
    clear();
    trk_note_on(&trk[0], 91, 100); blocks(2, 1); trk_note_off(&trk[0], 91); blocks(2, 1);
    c2 = cents_off(vco_f0 * pow(2.0, out1_volts() * vco_k), 91);
    CHECK(c1 > -2.0 && c1 < 2.0 && c2 > -2.0 && c2 < 2.0, "  then C4 and G6 from T1 land in tune: %.2f, %.2f cents", c1, c2);
    {
        static uint8_t rec[TSP_MAX];
        tess_crtune_t was = tessera.crt;
        uint32_t len = pack();
        memcpy(rec, proj_wire_u.raw, len);
        memset(&tessera.crt, 0, sizeof tessera.crt);
        CHECK(len && !load(rec, len) && tsp_seen.at[TSP_CRTUNE] && !memcmp(&was, &tessera.crt, sizeof was),
              "  the tuning saved (TSP_CRTUNE) and read back");
        memset(&tessera.crt, 0, sizeof tessera.crt);
        len = pack();
        memcpy(rec, proj_wire_u.raw, len);
        tessera.crt.str[2] = 5;
        CHECK(len && !load(rec, len) && !tsp_seen.at[TSP_CRTUNE] && !tessera.crt.str[2], "  untuned: no part, none read");
    }

    /* AUTO fails cleanly: the old tuning back */
    go("TUNER"); run_ms(300);
    tessera.crt.trim[0] = 123; tessera.crt.str[0] = -45;
    vco_on = 0; turn(EN_K2, 1); run_ms(2500);
    CHECK(tn.st == TN_FAIL && tn.why == TN_W_SIGNAL && tessera.crt.trim[0] == 123 && tessera.crt.str[0] == -45,
          "AUTO, nothing heard: FAIL NO SIGNAL, the tuning as it was");
    vco_on = 1; vco_wob = 40; turn(EN_K2, 1); run_ms(2500);
    CHECK(tn.st == TN_FAIL && tn.why == TN_W_SHAKY, "  a reading that wobbles 40 cents: UNSTEADY (%u)", tn.why);
    vco_wob = 0; vco_k = 0; turn(EN_K2, 1); run_ms(5000);
    CHECK(tn.st == TN_FAIL && tn.why == TN_W_PATCH && tessera.crt.trim[0] == 123, "  an oscillator that does not follow: "
          "CHECK PATCH (%u)", tn.why);
    vco_k = 0.98; turn(EN_K2, 1); run_ms(1000); turn(EN_K2, -1); run_ms(100);
    CHECK(tn.st == TN_FAIL && tn.why == TN_W_STOP, "  KNOB 2 left while it runs: STOPPED");
    turn(EN_K2, 1); run_ms(1000); go("CROW IN"); clear(); blocks(TN_BLK(700u), 1);
    CHECK(tn.st == TN_FAIL && tn.why == TN_W_STOP && tessera.crt.trim[0] == 123 && has("input[1].mode('none')\n"),
          "  TUNER left while it runs: STOPPED, input 1 let go (%s)", txt);
    go("TUNER"); frame();
    turn(EN_K2, -1);
    CHECK(!tessera.crt.trim[0] && !tessera.crt.str[0], "  KNOB 2 left, not running: the output's tuning cleared");
    turn(EN_K3, 5); turn(EN_K4, -2);
    CHECK(tessera.crt.trim[0] == 5 && tessera.crt.str[0] == -2, "  TRIM +0.5, STRETCH -0.2 by hand (%d %d)",
          tessera.crt.trim[0], tessera.crt.str[0]);
    tessera.crow.o[0].mode = CR_GATE; turn(EN_K2, 1); run_ms(200);
    CHECK(tn.st == TN_FAIL && tn.why == TN_W_PITCH, "  out 1 a GATE: OUT NOT PITCH");
    memset(&tessera.crt, 0, sizeof tessera.crt);
    memset(&tessera.crow, 0, sizeof tessera.crow);
    ui.home = 1; frame();
    blocks(TN_BLK(700u), 1);
}

/* CROW II, TO from OFF onto JF or W/ while the track still has a MIDI channel: "ALSO MIDI CH n" (its notes go there
 * too); with its channel OFF, or turning on from one ii voice to another, nothing said */
static void ii_midi_warn(void)
{
    reset();
    track_select(4);
    go_title("CROW II");
    tessera.ii.to[4] = 0;
    tessera.midi_ch[4] = 0;
    ui.msg[0] = 0; ui.msg_t = 0;
    turn(EN_K1, 1);
    frame();
    CHECK(tessera.ii.to[4] == II_JF && str_eq(ui.msg, "ALSO MIDI CH 5"), "CROW II, T5 OFF to JF on AUTO: \"ALSO MIDI CH 5\" (%s)",
          ui.msg);
    ui.msg[0] = 0; ui.msg_t = 0;
    turn(EN_K1, 1);
    frame();
    CHECK(tessera.ii.to[4] == II_JF + 1u && !ui.msg[0], "  JF to JF 1: nothing said (%s)", ui.msg);
    turn(EN_K1, -9);
    tessera.midi_ch[4] = 10;
    ui.msg[0] = 0; ui.msg_t = 0;
    turn(EN_K1, 1);
    frame();
    CHECK(str_eq(ui.msg, "ALSO MIDI CH 10"), "  T5 on CH 10: \"ALSO MIDI CH 10\" (%s)", ui.msg);
    turn(EN_K1, -9);
    tessera.midi_ch[4] = TESS_MIDI_OFF;
    ui.msg[0] = 0; ui.msg_t = 0;
    turn(EN_K1, 1);
    frame();
    CHECK(tessera.ii.to[4] == II_JF && !ui.msg[0], "  T5's MIDI OFF: nothing said (%s)", ui.msg);
    turn(EN_K1, -9);
    tessera.midi_ch[4] = 0;
    track_select(0);
}

int main(void)
{
    ui_power_on();
    tessera_ensure_init();                              /* (else the first PLAY would set it up afresh) */
    defaults();
    notes();
    nudge();
    kinds();
    env();
    full();
    stop();
    clocks();
    events();
    inputs();
    cv_notes();
    ii_jf();
    ii_ws();
    ii_uni_kit();
    ii_mods();
    ii_midi_warn();
    saved();
    pages();
    tuner();
    uh_crow = 0;
    printf(fails ? "tm crow test: %d FAILED\n" : "tm crow test: ok\n", fails);
    return fails != 0;
}
