/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's routing (B5, midi_out.c, form_chain.c): every new setting 0 leaves MIDI OUT as it was; PORT puts the
 * track's devices in the events' cable bits (notes, offs, ENV CC, CLOCK NOTES, the mixer's CCs; the clock its own;
 * what is owed to all); SPLIT and VEL LAYER (and their offs), VEL AT GEN (each generator's second part); PROGRAM with its BANK at load and when set (after the
 * knob rests), PROGRAM A, B, C on the FORM's sections; saved (TSP_ROUTE); the pages ROUTE and PROGRAM and their OCT-
 * layers. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_routing_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

#define LOG_MAX 16384u
static uint32_t lg[LOG_MAX], lt[LOG_MAX], ln, nh;
static int32_t blk_out[2u * CTL];
static void drain(void) { for (; mo_r != mo_w; mo_r++) if (ln < LOG_MAX) lt[ln] = nh, lg[ln++] = midi_out_q[mo_r % MQ]; }
static void halves(uint32_t n)
{
    while (n--) {
        for (uint32_t b = 0; b < HALF_FRAMES; b += CTL) mix_block(blk_out, CTL);
        drain();
        nh++;
    }
}
static uint32_t st(uint32_t i) { return lg[i] >> 8 & 0xFFu; }
static uint32_t d1(uint32_t i) { return lg[i] >> 16 & 0x7Fu; }
static uint32_t d2(uint32_t i) { return lg[i] >> 24; }
static uint32_t cab(uint32_t i) { return lg[i] >> 4 & 15u; }
static int is_on(uint32_t i) { return (st(i) & 0xF0u) == 0x90u && d2(i); }
static int is_off(uint32_t i) { return (st(i) & 0xF0u) == 0x80u || ((st(i) & 0xF0u) == 0x90u && !d2(i)); }
static int find(uint32_t s, int32_t a, uint32_t from)  /* the first event of status s (and data a, -1 any) at or after
                                                         * from; -1 none */
{
    for (uint32_t i = from; i < ln; i++) if (st(i) == s && (a < 0 || d1(i) == (uint32_t)a)) return (int)i;
    return -1;
}
#define EVP(s, a, b) ((0x0Fu & ((s) >> 4)) | (uint32_t)(s) << 8 | (uint32_t)(a) << 16 | (uint32_t)(b) << 24)
static uint32_t count(uint32_t s) { uint32_t n = 0; for (uint32_t i = 0; i < ln; i++) n += st(i) == s; return n; }

/* the project now, into proj_wire_u, and read back as a load */
static uint32_t rt_pack(void)
{
    project_capture(&proj_scratch);
    proj_wire_gen++;
    return tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
}
static int rt_load(const uint8_t *raw, uint32_t len)   /* 0 loaded */
{
    if (!tsp_valid(raw, len)) return 1;
    if (project_restore_runtime(&proj_scratch)) return 1;
    tsp_restore(raw);
    ui.force = 1;
    return 0;
}

static void reset(void)
{
    mi_r = mi_w = 0; mo_r = mo_w = 0; mo_blk = 0; usb.config = 1;
    song.g[G_ROUTE] = 0; song.g[G_BPM] = 120; settings_midi_out = MIDI_OUT_ALL; settings_clock_out = 0;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    memset(tessera.midi_tr, 0, sizeof tessera.midi_tr);
    memset(tessera.rt, 0, sizeof tessera.rt);
    tessera.sec_pc = 0;
    mo_clk_port = 0;
    for (uint32_t i = 0; i < NTRK; i++) {
        memset(trk[i].step, 0, sizeof trk[i].step);
        trk[i].p[P_SLEN] = 8; trk[i].p[P_SGATE] = 64; trk[i].p[P_MUTE] = 0; trk[i].p[P_MCLKN] = 0;
        trk[i].p[P_EDEPTH] = 0; trk[i].p[P_LDEPTH] = 0; trk[i].p[P_AMODE] = 0; trk[i].p[P_VOICE] = V_POLY;
    }
    halves(500);                                       /* (the programs at power-on, the mixer's levels: past) */
    ln = 0;
}
static void key(uint32_t k, uint32_t note, uint32_t vel)   /* a key on track k (KEYS / ALL), then a half */
{
    midi_out_key(&trk[k], note, vel);
    halves(1);
}

/* 1: all 0, as before: the track's channel, cable 0 */
static void defaults(void)
{
    int i, j;
    reset();
    key(0, 60, 100); key(0, 60, 0);
    key(3, 64, 127); key(3, 64, 0);
    i = find(0x90, 60, 0); j = find(0x93, 64, 0);
    CHECK(i >= 0 && j >= 0 && !cab((uint32_t)i) && !cab((uint32_t)j) && find(0x80, 60, 0) >= 0 && find(0x83, 64, 0) >= 0,
          "every setting 0: notes on the track's channel, to every device (cable 0)");
    CHECK(!count(0xC0) && !count(0xC3) && find(0xB0, 0, 0) < 0, "  no Program Change, no Bank Select");
}

/* 2: PORT */
static void port(void)
{
    int i, j, k;
    reset();
    tessera_param_set(1, TX_RT_PORT, 2);                /* T2: DEV 2 */
    tessera_param_set(2, TX_RT_PORT, 9);                /* (clamped: DEV 4) */
    CHECK(tessera.rt[1].port == 2u && tessera.rt[2].port == TESS_RT_PORTS, "PORT: DEV 2; past DEV 4 reads DEV 4");
    key(1, 62, 100); key(1, 62, 0);
    key(0, 60, 100); key(0, 60, 0);
    i = find(0x91, 62, 0); j = find(0x81, 62, 0); k = find(0x90, 60, 0);
    CHECK(i >= 0 && j >= 0 && cab((uint32_t)i) == 2u && cab((uint32_t)j) == 2u && k >= 0 && !cab((uint32_t)k),
          "  T2's note and its off: DEV 2's cable bit; T1's: all (%d %d)", i >= 0 ? (int)cab((uint32_t)i) : -1,
          j >= 0 ? (int)cab((uint32_t)j) : -1);
    trk[1].p[P_EDEPTH] = 60; trk[1].p[P_ECC] = 74;      /* ENV CC on T2 */
    key(1, 62, 100); halves(60); key(1, 62, 0); halves(60);
    i = find(0xB1, 74, 0);
    CHECK(i >= 0 && cab((uint32_t)i) == 2u, "  T2's ENV CC: to DEV 2");
    trk[1].p[P_EDEPTH] = 0;
    trk[1].p[P_LEVEL] = 90;                             /* the mixer's CC 7 */
    halves(40);
    i = find(0xB1, 7, 0);
    CHECK(i >= 0 && cab((uint32_t)i) == 2u, "  T2's MIXER LEVEL (CC 7): to DEV 2");
    ln = 0;
    settings_clock_out = 1;
    mo_clk_port = 1u << 2;                              /* CLOCK TO DEV 3 */
    trk[1].p[P_MCLKN] = 3;                              /* CLOCK NOTES 1/16 on T2 */
    transport_req = 1; halves(200);
    i = find(0xF8, -1, 0); j = find(0xFA, -1, 0); k = find(0x91, 36, 0);
    CHECK(i >= 0 && j >= 0 && cab((uint32_t)i) == 4u && cab((uint32_t)j) == 4u, "  the clock and START: CLOCK TO's devices");
    CHECK(k >= 0 && cab((uint32_t)k) == 2u, "  T2's CLOCK NOTES: to DEV 2");
    transport_req = 2; halves(40);
    i = find(0xB1, 123, 0);
    CHECK(i >= 0 && !cab((uint32_t)i) && find(0xFC, -1, 0) >= 0 && cab((uint32_t)find(0xFC, -1, 0)) == 4u,
          "  STOP: All Notes Off to every device, STOP to the clock's");
    trk[1].p[P_MCLKN] = 0; settings_clock_out = 0; mo_clk_port = 0;
}

/* 3: SPLIT and VEL LAYER */
static void split(void)
{
    int i;
    reset();
    tessera_param_set(0, TX_RT_SPLO, 60);
    tessera_param_set(0, TX_RT_SPHI, 64);
    CHECK(tessera_param_get(0, TX_RT_SPHI) == 64 && tessera.rt[0].sp_hi == 63u, "SPLIT HI 64 (stored 127 - HI)");
    memset(tessera.rt, 0, sizeof tessera.rt);
    CHECK(tessera_param_get(0, TX_RT_SPHI) == 127 && !tessera_param_get(0, TX_RT_SPLO) && !tessera_param_get(0, TX_RT_SPCH),
          "  all 0: LO C-1, HI G9, SPLIT OFF");
    tessera_param_set(0, TX_RT_SPLO, 60); tessera_param_set(0, TX_RT_SPHI, 64); tessera_param_set(0, TX_RT_SPCH, 5);
    key(0, 62, 100); key(0, 62, 0);
    key(0, 70, 100); key(0, 70, 0);
    key(0, 59, 100); key(0, 59, 0);
    CHECK(find(0x94, 62, 0) >= 0 && find(0x84, 62, 0) >= 0 && find(0x90, 70, 0) >= 0 && find(0x90, 59, 0) >= 0 &&
          find(0x80, 70, 0) >= 0 && find(0x94, 70, 0) < 0, "  60..64 on channel 5 (its off too), 59 and 70 on the track's");
    tessera.midi_tr[0] = 12;
    key(0, 62, 100); key(0, 62, 0);
    tessera.midi_tr[0] = 0;
    CHECK(find(0x94, 74, 0) >= 0, "  the note as played: 62 with TRANSPOSE +12 still split (out as 74)");
    ln = 0;
    tessera_param_set(0, TX_RT_VLAT, 100); tessera_param_set(0, TX_RT_VLCH, 9);
    key(0, 62, 110); key(0, 62, 0);
    key(0, 62, 90); key(0, 62, 0);
    key(0, 70, 127); key(0, 70, 0);
    CHECK(find(0x98, 62, 0) >= 0 && find(0x88, 62, 0) >= 0 && find(0x94, 62, 0) >= 0 && find(0x98, 70, 0) >= 0,
          "  VEL LAYER 100 on 9: 110 and 127 on 9 (over the split), 90 on the split's 5");
    ln = 0;
    tessera_param_set(0, TX_RT_VLCH, 0);
    key(0, 62, 120); key(0, 62, 0);
    CHECK(find(0x94, 62, 0) >= 0, "  VEL CH OFF: no layer");
    (void)i;
    {
        uint32_t on[16][128] = {{0}}, n = 0, c, k2;
        for (uint32_t j = 0; j < ln; j++) {
            if (is_on(j)) on[st(j) & 15u][d1(j)]++;
            else if (is_off(j) && on[st(j) & 15u][d1(j)]) on[st(j) & 15u][d1(j)]--;
        }
        for (c = 0; c < 16u; c++) for (k2 = 0; k2 < 128u; k2++) n += on[c][k2];
        CHECK(!n, "  every on ended on its own channel");
    }
}

/* 4: PROGRAM: at load, when set (after the knob rests 300 ms), with its BANK; OFF none */
static void program(void)
{
    int i, j, k;
    reset();
    tessera_param_set(2, TX_RT_PROG, 6);                /* program 6: PC 5 */
    tessera_param_set(2, TX_RT_BANKM, 3);               /* CC 0 = 2 */
    halves(20);
    CHECK(!count(0xC2), "PROGRAM set: nothing while the knob may still move (50 ms)");
    halves(120);
    i = find(0xB2, 0, 0); j = find(0xC2, -1, 0);
    CHECK(i >= 0 && j > i && d2((uint32_t)i) == 2u && d1((uint32_t)j) == 5u && count(0xC2) == 1u && find(0xB2, 32, 0) < 0,
          "  then BANK (CC 0 = 2) and PC 5 on T3's channel, once; SUB OFF: no CC 32");
    ln = 0;
    tessera_param_set(2, TX_RT_PROG, 7); halves(30);
    tessera_param_set(2, TX_RT_PROG, 8); halves(30);
    tessera_param_set(2, TX_RT_PROG, 9); halves(140);
    CHECK(count(0xC2) == 1u && d1((uint32_t)find(0xC2, -1, 0)) == 8u, "  turned 7, 8, 9: only 9 (PC 8) once it rests");
    ln = 0;
    mo_prog_reload(); halves(2);
    CHECK(count(0xC2) == 1u && find(0xB2, 0, 0) >= 0, "  a project load: sent again at once");
    ln = 0;
    tessera_param_set(2, TX_RT_PORT, 1);
    halves(140);
    k = find(0xC2, -1, 0);
    CHECK(k >= 0 && cab((uint32_t)k) == 1u, "  PORT changed: sent again, to its device");
    ln = 0;
    tessera_param_set(2, TX_RT_PROG, 0); halves(140);
    mo_prog_reload(); halves(4);
    CHECK(!count(0xC2), "  PROGRAM OFF: none, not at load either");
    ln = 0;
    tessera_param_set(2, TX_RT_PROG, 1); tessera.midi_ch[2] = TESS_MIDI_OFF; halves(140);
    CHECK(!count(0xC2), "  the channel OFF: none");
    tessera.midi_ch[2] = 0;
}

/* 5: PROGRAM A, B, C on the FORM's sections (and SECTION PC as before for a track without them) */
static void sections(void)
{
    uint32_t i, n0 = 0, n1 = 0;
    uint8_t p0[16], p1[16];
    reset();
    tessera_param_set(0, TX_FC_FORM, 2);                /* ABAC */
    tessera_param_set(0, TX_FC_PHRASE, 0);
    tessera_param_set(0, TX_FC_WANDER, 0);
    for (i = 0; i < 4u; i++) tessera_param_set(0, TX_FC_REP1 + i, 1);
    tessera_param_set(0, TX_RT_PROGA, 11); tessera_param_set(0, TX_RT_PROGB, 21); tessera_param_set(0, TX_RT_PROGC, 31);
    tessera_param_set(0, TX_RT_BANKL, 5);
    tessera_param_set(1, TX_SECTION_PC, 1);             /* T2: SECTION PC as before */
    trk[0].step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0, 100};
    halves(200); ln = 0;
    transport_req = 1;
    halves(4u * 2757u + 400u);                          /* (four 4-bar phrases at 120 BPM, and the fifth's line) */
    transport_req = 2; halves(20);
    for (i = 0; i < ln; i++) {
        if (st(i) == 0xC0u && n0 < 16u) p0[n0++] = (uint8_t)d1(i);
        if (st(i) == 0xC1u && n1 < 16u) p1[n1++] = (uint8_t)d1(i);
    }
    CHECK(n0 == 5u && p0[0] == 10u && p0[1] == 20u && p0[2] == 10u && p0[3] == 30u && p0[4] == 10u,
          "PROGRAM A B C: ABAC sends 10 20 10 30 10 (%u: %u %u %u)", n0, n0 ? p0[0] : 0, n0 > 1 ? p0[1] : 0, n0 > 3 ? p0[3] : 0);
    CHECK(find(0xB0, 32, 0) >= 0 && d2((uint32_t)find(0xB0, 32, 0)) == 4u, "  with its SUB BANK (CC 32 = 4)");
    CHECK(n1 == 5u && p1[0] == 0u && p1[1] == 1u && p1[3] == 2u, "  T2's SECTION PC as before: 0 1 0 2 0");
    tessera_param_set(0, TX_FC_FORM, 0);
    tessera.sec_pc = 0;
}

/* 6: THRU: TRACK (notes as ever; with PASS, controllers and bend on the track's channel, to its PORT), RAW (as it came,
 * CH, not back to the device it came from), FROM */
static void in_ev(uint32_t pkt, uint32_t src) { midi_enqueue(pkt, src); halves(1); }
static void thru(void)
{
    int i;
    reset();
    song.g[G_ROUTE] = 0;                                /* (CH1-8: channel k + 1 plays track k) */
    CHECK(song.g[G_THRU] == THRU_TRACK && !song.g[G_THRUFROM] && !song.g[G_THRUPASS] && !song.g[G_THRUCH],
          "THRU's defaults: TRACK, from ALL, NOTES, AS IN");
    tessera.midi_ch[1] = 6; tessera.rt[1].port = 3;     /* T2 out on 6, to DEV 3 */
    in_ev(EVP(0x91, 60, 100), 1); in_ev(EVP(0xB1, 74, 33), 1); in_ev(EVP(0x81, 60, 0), 1);
    i = find(0x95, 60, 0);
    CHECK(i >= 0 && cab((uint32_t)i) == 4u && find(0xB5, 74, 0) < 0, "TRACK: the note on T2's channel 6 to DEV 3; NOTES: no CC");
    ln = 0;
    song.g[G_THRUPASS] = 1;
    in_ev(EVP(0xB1, 74, 33), 1); in_ev(EVP(0xE1, 0, 80), 1);
    i = find(0xB5, 74, 0);
    CHECK(i >= 0 && d2((uint32_t)i) == 33u && cab((uint32_t)i) == 4u && find(0xE5, -1, 0) < 0,
          "  +CC: the CC on 6 to DEV 3, the bend not");
    song.g[G_THRUPASS] = 2; ln = 0;
    in_ev(EVP(0xE1, 0, 80), 1);
    CHECK(find(0xE5, -1, 0) >= 0, "  +BEND: the bend too");
    ln = 0;
    song.g[G_THRUFROM] = 2;                             /* TRS only */
    in_ev(EVP(0x91, 62, 100), 1); in_ev(EVP(0x81, 62, 0), 1);
    CHECK(find(0x95, 62, 0) < 0, "  FROM TRS: a note from USB not passed on");
    in_ev(EVP(0x91, 63, 100), 2); in_ev(EVP(0x81, 63, 0), 2);
    CHECK(find(0x95, 63, 0) >= 0, "  .. one from TRS passed on");
    song.g[G_THRUFROM] = 0; ln = 0;
    song.g[G_THRU] = THRU_RAW; song.g[G_THRUPASS] = 0;
    in_ev(EVP(0x93, 64, 90), 1); in_ev(EVP(0x83, 64, 0), 1); in_ev(EVP(0xB3, 1, 9), 1);
    i = find(0x93, 64, 0);
    CHECK(i >= 0 && !cab((uint32_t)i) && find(0x97, 64, 0) < 0 && find(0x83, 64, 0) >= 0 && find(0xB3, 1, 0) < 0,
          "RAW: the note as it came (channel 4, not T4's), to all; NOTES: no CC");
    ln = 0;
    song.g[G_THRUCH] = 10;
    in_ev(EVP(0x93, 65, 90), 1); in_ev(EVP(0x83, 65, 0), 1);
    CHECK(find(0x99, 65, 0) >= 0 && find(0x89, 65, 0) >= 0 && find(0x93, 65, 0) < 0, "  CH 10: onto channel 10");
    ln = 0;
    mi_dev = 4u;                                        /* (an event from the host's DEV 2: as seq.c reads it) */
    midi_thru_raw(EVP(0x93, 66, 90));
    halves(1);
    i = find(0x99, 66, 0);
    CHECK(i >= 0 && cab((uint32_t)i) == (15u & ~2u), "  from DEV 2: to every device but DEV 2 (%d)", i >= 0 ? (int)cab((uint32_t)i) : -1);
    ln = 0;
    song.g[G_THRU] = THRU_OFF;
    in_ev(EVP(0x93, 67, 90), 1); in_ev(EVP(0x83, 67, 0), 1);
    CHECK(!ln, "OFF: nothing");
    song.g[G_THRU] = THRU_TRACK; song.g[G_THRUCH] = 0; song.g[G_ROUTE] = 0;
    tessera.midi_ch[1] = 0;
}

/* 7: the CC map: a CC mod's TYPE (CC, CC14, NRPN, BEND, PRESS), its own channel; NUDGE times it */
static void ccmap(void)
{
    cord_t c = {0};
    int i, j;
    reset();
    cord_clear();
    c.dst = CD_CC; c.dst_trk = 1; c.offset = 100;       /* (a fixed mod: the top) */
    cord_set(0, &c);
    cord_cc_set(0, 74);
    halves(20);
    i = find(0xB1, 74, 0);
    CHECK(i >= 0 && d2((uint32_t)i) == 127u && !cord_cct[0] && !cord_cch[0], "CC map all 0: CC 74 on T2's channel, as before");
    ln = 0;
    cord_cc_type(0, CCT_CC14);
    CHECK(cord_cc_n14(0) == 31u, "  CC14: the number fits its range (74 -> 31)");
    cord_cc_set14(0, 0);
    CHECK(cord_cc_n14(0) == 1u, "  CC14 0 (Bank Select) taken as 1");
    cord_cc_set14(0, 7);
    halves(20);
    i = find(0xB1, 7, 0); j = find(0xB1, 39, 0);
    CHECK(i >= 0 && j > i && d2((uint32_t)i) == 127u && d2((uint32_t)j) == 127u, "  CC14 7: CC 7 then CC 39, 14 bits (127, 127)");
    ln = 0;
    cord_cc_type(0, CCT_NRPN);
    cord_cc_set14(0, 1000);                             /* 7 << 7 | 104 */
    cord_cch[0] = 12;
    halves(20);
    i = find(0xBB, 99, 0);
    CHECK(i >= 0 && d2((uint32_t)i) == 7u && st((uint32_t)i + 1u) == 0xBBu && d1((uint32_t)i + 1u) == 98u &&
          d2((uint32_t)i + 1u) == 104u && d1((uint32_t)i + 2u) == 6u && d2((uint32_t)i + 2u) == 127u &&
          d1((uint32_t)i + 3u) == 38u && d2((uint32_t)i + 3u) == 127u, "  NRPN 1000 on its own channel 12: 99 98 6 38");
    ln = 0;
    cord_cc_type(0, CCT_BEND);
    cord_cch[0] = 0;
    halves(20);
    i = find(0xE1, -1, 0);
    CHECK(i >= 0 && d1((uint32_t)i) == 127u && d2((uint32_t)i) == 127u, "  BEND: pitch bend on T2's channel, the top");
    ln = 0;
    cord_cc_type(0, CCT_PRESS);
    halves(20);
    i = find(0xD1, -1, 0);
    CHECK(i >= 0 && d1((uint32_t)i) == 127u, "  PRESS: channel pressure");
    ln = 0;
    cord_cc_type(0, CCT_CC);
    cord_cc_set14(0, 74);
    tessera.rt[1].port = 2;
    halves(20);
    i = find(0xB1, 74, 0);
    CHECK(i >= 0 && cab((uint32_t)i) == 2u, "  to the track's PORT");
    {                                                   /* NUDGE: +20 ms on T2 waits; 0 at once */
        uint32_t t0, t1;
        ln = 0; trk[1].p[P_MNUDGE] = 0;
        c.offset = 40; cord_set(0, &c); t0 = nh; halves(30);
        i = find(0xB1, 74, 0);
        t0 = i >= 0 ? lt[i] - t0 : 999u;
        ln = 0; trk[1].p[P_MNUDGE] = 20;
        c.offset = 70; cord_set(0, &c); t1 = nh; halves(30);
        j = find(0xB1, 74, 0);
        t1 = j >= 0 ? lt[j] - t1 : 999u;
        CHECK(i >= 0 && j >= 0 && t1 >= t0 + 6u, "  NUDGE +20 ms: the mod's CC 20 ms later (%u -> %u halves)", t0, t1);
        trk[1].p[P_MNUDGE] = 0;
    }
    cord_clear();
    CHECK(!cord_cct[0] && !cord_cch[0], "  cleared: CC on the track's channel again");
}

/* 3b: VEL AT GEN: the generator's second part on VEL CH (TURING's changed notes, SERIES' even steps) */
static uint32_t rl_steps(uint32_t n)                   /* n steps of track 1's generator: the steps marked */
{
    uint32_t i, m = 0;
    for (i = 0; i < n; i++) { tess_clock_step_body(&trk[0], 0); m += tess_rl_now[0] != 0; }
    return m;
}
static void roles(void)
{
    char v[12];
    const char *u = 0;
    uint32_t i, n, on, w, hits, bad, k;
    reset();
    tessera_param_set(0, TX_RT_VLAT, 200);
    CHECK(tessera.rt[0].vl_at == TESS_RT_GEN, "VEL AT past 127: GEN (%u)", tessera.rt[0].vl_at);
    param_format(pid_desc(PID_TESS(TX_RT_VLAT), 0), TESS_RT_GEN, v, &u);
    CHECK(!strcmp(v, "GEN"), "  shown GEN (%s)", v);
    param_format(pid_desc(PID_TESS(TX_RT_VLAT), 0), 100, v, &u);
    CHECK(!strcmp(v, "100"), "  100 still 100 (%s)", v);
    tessera_param_set(0, TX_RT_VLCH, 9);
    midi_out_role(0, 62, 1);
    midi_out_note(&trk[0], 62, 127); halves(1); midi_out_note(&trk[0], 62, 0); halves(1);
    midi_out_note(&trk[0], 64, 127); halves(1); midi_out_note(&trk[0], 64, 0); halves(1);
    CHECK(find(0x98, 62, 0) >= 0 && find(0x88, 62, 0) >= 0 && find(0x90, 64, 0) >= 0 && find(0x98, 64, 0) < 0,
          "  a marked note on 9 (its off too), an unmarked one at 127 on the track's");
    ln = 0;
    midi_out_role(0, 62, 1);
    key(0, 62, 100); key(0, 62, 0);
    CHECK(find(0x90, 62, 0) >= 0 && find(0x98, 62, 0) < 0 && !(mo_role[0][1] >> 30 & 1u),
          "  a key on a marked note: the track's, and the mark gone");
    /* TURING: PROB 0, nothing changes, nothing marked; PROB 10, the marked steps follow a flip for LENGTH steps (8 at most) */
    tessera.mode[0] = TESS_ENG_TURING;
    tessera.turing[0].len = 16; tessera.turing[0].prob = 0; tessera.turing[0].reg = 0xA5C3u;
    tess_rl_age[0] = 0;
    CHECK(!rl_steps(64), "TURING PROB 0: no note marked");
    tessera.turing[0].prob = 10;
    for (i = 0, n = 0, on = 0, w = 0, hits = 0, bad = 0; i < 512u; i++) {
        uint32_t back = tessera.turing[0].reg >> 15 & 1u, fl, nt;
        tessera.hit[0] = 0;
        tess_clock_step_body(&trk[0], 0);
        fl = (tessera.turing[0].reg & 1u) != back;
        if (fl) w = 8;
        if ((tess_rl_now[0] != 0) != (w != 0)) n++;
        if (w) w--;
        on += tess_rl_now[0] != 0;
        if (tessera.hit[0]) {                          /* (the note played carries the mark to MIDI OUT) */
            nt = tessera.last_note[0];
            hits++;
            bad += (mo_role[0][nt >> 5] >> (nt & 31u) & 1u) != (tess_rl_now[0] & 1u);
        }
    }
    CHECK(!n && on > 0 && on < 512u, "  PROB 10: marked for the 8 steps from each flip (%u wrong, %u of 512 marked)", n, on);
    CHECK(hits > 100u && !bad, "  each note played marked as its step (%u notes, %u wrong)", hits, bad);
    tessera.turing[0].len = 4; tess_rl_age[0] = 0;
    for (i = 0, n = 0, w = 0; i < 512u; i++) {
        uint32_t back = tessera.turing[0].reg >> 3 & 1u;
        tess_clock_step_body(&trk[0], 0);
        if ((tessera.turing[0].reg & 1u) != back) w = 4;
        if ((tess_rl_now[0] != 0) != (w != 0)) n++;
        if (w) w--;
    }
    CHECK(!n, "  LENGTH 4: for 4 steps (%u wrong)", n);
    /* SERIES: the even steps */
    tessera.mode[0] = TESS_ENG_SERIES;
    tessera.series[0].start = 3; tessera.series[0].loop = 0; tessera.series[0].n = 0;
    for (i = 0, n = 0; i < 16u; i++) {
        tess_clock_step_body(&trk[0], 0);
        n += (tess_rl_now[0] != 0) != ((3u + i + 1u) & 1u);
    }
    CHECK(!n, "SERIES: its even steps marked, from START 3 the 2nd, 4th .. (%u wrong)", n);
    /* MARKOV: a leap of a fourth or more from the last note it played (tess_rl_prev, before and after) */
    tessera.mode[0] = TESS_ENG_MARKOV;
    tessera.evolve[0].lock = 0; tessera.hold = 0; tess_rl_prev[0] = 0;
    for (i = 0, n = 0, on = 0; i < 512u; i++) {
        uint32_t p0 = tess_rl_prev[0], p1, leap;
        tess_clock_step_body(&trk[0], 0);
        p1 = tess_rl_prev[0];
        leap = p0 && p1 != p0 && (p1 > p0 ? p1 - p0 : p0 - p1) >= TESS_RL_LEAP;
        n += (tess_rl_now[0] != 0) != leap;
        on += leap;
    }
    CHECK(!n && on > 20u && on < 500u, "MARKOV: its leaps marked (%u wrong, %u leaps of 512)", n, on);
    /* EVOLVE: MARKOV under LOCK, the fresh steps (LOCK 100: none; 50: about half) */
    tessera.evolve[0].lock = 100; tessera.evolve[0].rec = 0;
    CHECK(!rl_steps(256), "  LOCK 100: the loop, none marked");
    tessera.evolve[0].lock = 50;
    on = rl_steps(512);
    CHECK(on > 180u && on < 330u, "  LOCK 50: its fresh steps, about half (%u of 512)", on);
    tessera.hold = 1;
    CHECK(!rl_steps(64), "  HOLD: none");
    tessera.hold = 0;
    tessera.mode[0] = TESS_ENG_MORPH;
    on = rl_steps(512);
    CHECK(on > 180u && on < 330u, "  MORPH, LOCK 50: about half too (%u of 512)", on);
    tessera.evolve[0].lock = 0;
    CHECK(!rl_steps(64), "  MORPH, LOCK 0: none");
    /* AWAKE: the steps B lifts (one step of 16 here) */
    tessera.mode[0] = TESS_ENG_AWAKE;
    memset(tessera.awake[0].b, 0, sizeof tessera.awake[0].b);
    tessera.awake[0].len_b = 16; tessera.awake[0].pos_b = 0;
    CHECK(!rl_steps(64), "AWAKE: B all 0, none marked");
    tessera.awake[0].b[2] = 0x30u;                     /* (step 5's B: 3) */
    CHECK(rl_steps(64) == 4u, "  B 3 on one step of 16: 4 of 64 marked");
    /* POLY: the steps rhythm 1 (the first on) is not in */
    tessera.mode[0] = TESS_ENG_POLY;
    memcpy(tessera.poly[0].div, (const uint8_t[4]){4, 0, 3, 0}, 4); tessera.poly[0].tick = 0;
    for (i = 0, n = 0; i < 48u; i++) {
        uint32_t tk = tessera.poly[0].tick;
        tess_clock_step_body(&trk[0], 0);
        n += (tess_rl_now[0] != 0) != (tk % 4u != 0u);
    }
    CHECK(!n, "POLY 4 and 3: the steps 4 doesn't land on (%u wrong)", n);
    memcpy(tessera.poly[0].div, (const uint8_t[4]){0, 0, 5, 2}, 4); tessera.poly[0].tick = 0;
    for (i = 0, n = 0; i < 40u; i++) {
        uint32_t tk = tessera.poly[0].tick;
        tess_clock_step_body(&trk[0], 0);
        n += (tess_rl_now[0] != 0) != (tk % 5u != 0u);
    }
    CHECK(!n, "  rhythm 1 OFF: the first one on (5) stands in (%u wrong)", n);
    /* BOUNCE, 2 balls: the hits without ball 1 */
    tessera.mode[0] = TESS_ENG_BOUNCE;
    tessera.bounce[0].balls = 2; tessera.bounce[0].speed = 60;
    for (i = 0, n = 0, on = 0, hits = 0; i < 512u; i++) {
        uint32_t d0 = tessera.bounce[0].dir & 3u, b1;
        tessera.hit[0] = 0;
        tess_clock_step_body(&trk[0], 0);
        b1 = (tessera.bounce[0].dir & 3u) != d0;
        n += b1 && tess_rl_now[0];
        on += tess_rl_now[0] != 0;
        hits += b1;
    }
    CHECK(!n && on > 0u && hits > 0u, "BOUNCE: ball 1's hits never marked, the others' are (%u wrong, %u marked, %u of ball 1)", n, on, hits);
    /* FALL: the bass leaves, note by note */
    tessera.bounce[0].balls = GEN_BOUNCE_FALL; tessera.bounce[0].angle = 45; tessera.bounce[0].speed = 16;
    for (k = 0; k < GEN_FALL_LEAVES; k++) tessera.bounce[0].ly[k] = 1, tessera.bounce[0].lt[k] = 0,
        tessera.bounce[0].lx[k] = (uint8_t)(k * 30u), tessera.bounce[0].lv[k] = 8;
    tess_clock_step_body(&trk[0], 0);
    CHECK(!tess_rl_now[0], "FALL: no bass leaf landing, none marked (%u)", tess_rl_now[0]);
    for (k = 0; k < GEN_FALL_LEAVES; k++) tessera.bounce[0].ly[k] = 1, tessera.bounce[0].lt[k] = 0,
        tessera.bounce[0].lx[k] = (uint8_t)(k * 30u), tessera.bounce[0].lv[k] = 0x88u;
    tess_clock_step_body(&trk[0], 0);
    CHECK(tess_rl_now[0] == 7u, "  all bass: the three notes marked (%u)", tess_rl_now[0]);
    for (k = 0; k < GEN_FALL_LEAVES; k++) tessera.bounce[0].ly[k] = 1, tessera.bounce[0].lt[k] = 0,
        tessera.bounce[0].lx[k] = (uint8_t)(100u + k * 20u), tessera.bounce[0].lv[k] = k ? 8u : 0x88u;
    tess_clock_step_body(&trk[0], 0);
    CHECK(tess_rl_now[0] == 1u, "  one bass leaf, the lowest: the note alone, not the others (%u)", tess_rl_now[0]);
    /* ANSWER: its echoes */
    tessera.mode[0] = TESS_ENG_ANSWER;
    tessera.answer[0].mode = 0; tess_an.phase[0] = TESS_AN_IDLE;
    memset(tess_an.e_left[0], 0, sizeof tess_an.e_left[0]);
    tess_clock_step_body(&trk[0], 0);
    CHECK(!tess_rl_now[0], "ANSWER: no echo, none marked");
    tess_an.e_left[0][0] = 1; tess_an.e_note[0][0] = 67; tess_an.e_vel[0][0] = 60;
    tessera.hit[0] = 0;
    tess_clock_step_body(&trk[0], 0);
    CHECK(tess_rl_now[0] == 1u && tessera.hit[0] && (mo_role[0][tessera.last_note[0] >> 5] >> (tessera.last_note[0] & 31u) & 1u),
          "  an echo: marked, and its note to MIDI OUT so (%u)", tess_rl_now[0]);
    /* EUCLID: the hits off the beat (16 steps a bar: 3 in 4) */
    tessera.mode[0] = TESS_ENG_EUCLID;
    tessera.euclid[0].steps = 16; tessera.euclid[0].pulses = 16; tessera.euclid[0].rot = 0;
    on = rl_steps(64);
    CHECK(on == 48u, "EUCLID, every step a hit: those off the beat marked (%u of 64)", on);
    tessera.euclid[0].pulses = 4;
    on = rl_steps(64);
    CHECK(on == 0u, "  four on the beats: none (%u)", on);
    /* QUAD: a cell other than its place played last time */
    tessera.mode[0] = TESS_ENG_QUAD;
    memcpy(tessera.quad[0].cell, (const uint8_t[4]){1, 3, 5, 8}, 4);
    tessera.quad[0].dir = GEN_QD_FWD; tessera.quad[0].prob = 100; tessera.quad[0].link = 0;
    memset(tess_rl_qd, 0, sizeof tess_rl_qd);
    on = rl_steps(8);
    CHECK(on == 0u, "QUAD: the row as it was, none marked (%u of 8)", on);
    tessera.quad[0].cell[1] = 6;
    on = rl_steps(4);
    k = rl_steps(4);
    CHECK(on == 1u && k == 0u, "  a cell changed: marked the next time round, then not (%u, %u)", on, k);
    /* CONSTEL: FILL ARP's notes, not the stars' */
    tessera.mode[0] = TESS_ENG_CONSTEL;
    {   gen_constel_t *c = &tessera.constel[0];
        c->dens = 0; c->fill = GEN_CS_FILL_ARP; c->arp_n = 2; c->arp[0] = 3; c->arp[1] = 9;
        memset(c->loop, 0, sizeof c->loop);
#if GEN_CS_PLANET
        c->planet = 0;
#endif
        tessera.evolve[0].lock = 0;
        for (i = 0, on = 0, hits = 0; i < 16u; i++) {
            tessera.hit[0] = 0;
            tess_clock_step_body(&trk[0], 0);
            on += tess_rl_now[0] != 0; hits += tessera.hit[0];
        }
        CHECK(on == 16u && hits == 16u, "CONSTEL: no stars, FILL ARP playing: all marked (%u of %u hits)", on, hits);
        c->fill = GEN_CS_FILL_OFF; c->dens = 100; c->size = 7; c->autop = 0; c->y = 7;
        for (i = 0, on = 0, hits = 0; i < 32u; i++) {
            tessera.hit[0] = 0;
            tess_clock_step_body(&trk[0], 0);
            on += tess_rl_now[0] != 0; hits += tessera.hit[0];
        }
        CHECK(on == 0u && hits > 8u, "  the stars caught: none marked (%u, %u hits)", on, hits);
    }
    /* CHORD: the notes the chord before did not have; its common tones (and the first chord) the first part */
    tessera.mode[0] = TESS_ENG_CHORD;
    {   uint8_t prev[8];
        uint32_t prev_n = 0, strikes = 0, marked = 0;
        trk[0].seq_n = 0;
        memset(mo_role, 0, sizeof mo_role);
        for (i = 0, bad = 0; i < 256u; i++) {
            tessera.hit[0] = 0;
            tess_clock_step_body(&trk[0], 0);
            if (!tessera.hit[0]) continue;
            for (k = 0; k < trk[0].seq_n; k++) {
                uint32_t nt = trk[0].seq_notes[k], j = 0, role = mo_role[0][nt >> 5] >> (nt & 31u) & 1u;
                while (j < prev_n && prev[j] != nt) j++;
                bad += role != (prev_n && j == prev_n);
                marked += role;
            }
            prev_n = trk[0].seq_n < 8u ? trk[0].seq_n : 8u;
            memcpy(prev, trk[0].seq_notes, prev_n);
            strikes++;
        }
        CHECK(!bad && strikes > 4u && marked > 0u, "CHORD: a note new to the chord marked, the ones kept not (%u wrong, %u marked, %u strikes)",
              bad, marked, strikes);
    }
    tessera.mode[0] = TESS_ENG_OFF;
    memset(mo_role, 0, sizeof mo_role);
}

/* 8: saved (TSP_ROUTE) and read back; all 0: no part */
static void saved(void)
{
    static uint8_t rec[TSP_MAX];
    uint32_t len;
    reset();
    tessera.rt[0].port = 3; tessera.rt[0].sp_lo = 40; tessera.rt[0].sp_hi = 7; tessera.rt[0].sp_ch = 16;
    tessera.rt[7].vl_at = 99; tessera.rt[7].vl_ch = 2; tessera.rt[7].prog = 128; tessera.rt[7].bank_m = 1;
    tessera.rt[6].vl_at = TESS_RT_GEN; tessera.rt[6].vl_ch = 3;
    tessera.rt[7].bank_l = 128; tessera.rt[7].prog_s[2] = 77;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.rt, 0, sizeof tessera.rt);
    CHECK(len && !rt_load(rec, len) && tessera.rt[0].port == 3u && tessera.rt[0].sp_lo == 40u && tessera.rt[0].sp_hi == 7u &&
          tessera.rt[0].sp_ch == 16u && tessera.rt[7].vl_at == 99u && tessera.rt[7].vl_ch == 2u && tessera.rt[7].prog == 128u &&
          tessera.rt[7].bank_m == 1u && tessera.rt[7].bank_l == 128u && tessera.rt[7].prog_s[2] == 77u && !tessera.rt[3].port &&
          tessera.rt[6].vl_at == TESS_RT_GEN && tessera.rt[6].vl_ch == 3u,
          "saved and read back: T1's PORT and SPLIT, T8's layer, program, banks, PROGRAM C, T7's VEL AT GEN");
    memset(tessera.rt, 0, sizeof tessera.rt);
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.rt[2].prog = 9;
    CHECK(len && !rt_load(rec, len) && !tsp_seen.at[TSP_ROUTE] && !tessera.rt[2].prog,
          "all 0: no part saved, and a record without it reads as all 0");
    cord_cct[5] = CCT_NRPN; cord_cnm[5] = 100; cord_cch[31] = 16;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    cord_cct[5] = cord_cnm[5] = cord_cch[31] = 0;
    CHECK(len && !rt_load(rec, len) && tsp_seen.at[TSP_ROUTE] && cord_cct[5] == CCT_NRPN && cord_cnm[5] == 100u &&
          cord_cch[31] == 16u && !tessera.rt[0].port, "  the CC map alone saved (a mod's TYPE NRPN and number, mod 32's channel)");
    cord_cct[5] = cord_cnm[5] = cord_cch[31] = 0;
    memset(tessera.rt, 0, sizeof tessera.rt);
}

/* 9: the pages: ROUTE and PROGRAM in the FX walk, their knobs, their OCT- layers, every new label speaks */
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
    const tess_rt_t *r = &tessera.rt[0];
    uint32_t taps, seen = 0;
    reset();
    song.sel = 0;
    ui.home = 1; frame();
    for (taps = 0; taps < 16u; taps++) {
        press(B_FX);
        if (!ui.home && str_eq(cur_page()->title, "ROUTE")) seen |= 1u;
        if (!ui.home && str_eq(cur_page()->title, "PROGRAM")) seen |= 2u;
    }
    CHECK(seen == 3u, "FX tapped: ROUTE and PROGRAM in its walk (%u)", seen);
    CHECK(go("ROUTE"), "ROUTE shown");
    turn(EN_K1, 2); turn(EN_K2, 48); turn(EN_K3, -60); turn(EN_K4, 3);
    CHECK(r->port == 2u && r->sp_lo == 48u && tessera_param_get(0, TX_RT_SPHI) == 67 && r->sp_ch == 3u,
          "ROUTE: PORT DEV 2, LO C3, HI G4, SPLIT 3 (%u %u %d %u)", r->port, r->sp_lo, tessera_param_get(0, TX_RT_SPHI), r->sp_ch);
    help_find(0);
    CHECK(help.pid == PID_TESS(TX_RT_PORT), "  KNOB 1's help: PORT");
    octdn(1);
    turn(EN_K1, 100); turn(EN_K2, 7);
    help_find(1);
    CHECK(r->vl_at == 100u && r->vl_ch == 7u && r->port == 2u && help.pid == PID_TESS(TX_RT_VLCH),
          "  OCT- held: VEL AT 100, VEL CH 7, PORT untouched; KNOB 2's help VEL CH");
    octdn(0);
    CHECK(!ui.home && str_eq(cur_page()->title, "ROUTE"), "  OCT- let go: still on ROUTE");
    CHECK(go("PROGRAM"), "PROGRAM shown");
    turn(EN_K1, 12); turn(EN_K2, 1); turn(EN_K3, 2);
    CHECK(r->prog == 12u && r->bank_m == 1u && r->bank_l == 2u, "PROGRAM: PROG 12, BANK 0, SUB 1 (%u %u %u)", r->prog,
          r->bank_m, r->bank_l);
    octdn(1);
    turn(EN_K1, 1); turn(EN_K2, 2); turn(EN_K3, 3);
    CHECK(r->prog_s[0] == 1u && r->prog_s[1] == 2u && r->prog_s[2] == 3u && r->prog == 12u,
          "  OCT- held: PROGRAM A 1, B 2, C 3");
    octdn(0);
    memset(tessera.rt, 0, sizeof tessera.rt);
    {                                                   /* MONITOR: the newest in and out, as lines */
        char l[28];
        CHECK(go("MONITOR"), "MONITOR shown");
        frame();
        CHECK(!mon_line(0, l), "  nothing yet: WAITING FOR MIDI");
        in_ev(EVP(0x92, 60, 100), 2);                   /* (a note from TRS: THRU TRACK sends it on T3's channel) */
        frame();
        CHECK(mon_line(1, l) && !strcmp(l, "TRS CH3 ON C4 100") && mon_line(0, l) && !strcmp(l, "OUT CH3 ON C4 100"),
              "  in from TRS, then out: \"TRS CH3 ON C4 100\", \"OUT CH3 ON C4 100\"");
        tessera.rt[2].port = 2;
        in_ev(EVP(0x82, 60, 0), 2);
        frame();
        CHECK(mon_line(0, l) && !strcmp(l, "OUT2 CH3 OFF C4"), "  out to DEV 2 only: \"OUT2 CH3 OFF C4\" (%s)", l);
        tessera.rt[2].port = 0;
        midi_out_event(EVP(0xB0, 74, 64)); halves(1); frame();
        CHECK(mon_line(0, l) && !strcmp(l, "OUT CH1 CC74 64"), "  a CC: \"OUT CH1 CC74 64\"");
        midi_out_event(EVP(0xF8, 0, 0)); midi_out_event(EVP(0xFA, 0, 0)); halves(1); frame();
        CHECK(mon_line(0, l) && !strcmp(l, "OUT START"), "  START shown, the clock's pulses not");
    }
    {                                                   /* MODS: a CC mod picked, OCT- held, a CC in learns it */
        cord_t c = {0};
        cord_clear();
        c.dst = CD_CC; c.dst_trk = 0; c.offset = 30;
        cord_set(0, &c);
        CHECK(go("MODS"), "MODS shown");
        cord_ui_sel = 0;
        octdn(1);
        in_ev(EVP(0xB4, 21, 99), 1);
        frame();
        CHECK(cord_cc_n14(0) == 21u && cord_cch[0] == 5u && !cord_cct[0], "  OCT- held, CC 21 in on channel 5: learned (%u %u)",
              cord_cc_n14(0), cord_cch[0]);
        octdn(0);
        in_ev(EVP(0xB4, 22, 99), 1);
        frame();
        CHECK(cord_cc_n14(0) == 21u, "  OCT- let go: a CC in learns nothing");
        cord_clear();
    }
    ui.home = 1; frame();
}

/* FX > DEVICES and the names (usb_host.c uh_mid, params.c tm_dev_nm): PORT, THRU FROM and CLOCK TO say the device's
 * name; MIDI OUT's sheet has each track's PORT; with the USB host built: KNOB k picks port k's device (a swap), OCT-
 * held forgets an away one, the ports kept in the settings */
static void devices(void)
{
    char v[16];
    const char *u;
    uint32_t taps, seen = 0, id;
    reset();
    song.sel = 0;
    ui.home = 1; frame();
    for (taps = 0; taps < 16u; taps++) {
        press(B_FX);
        if (!ui.home && str_eq(cur_page()->title, "DEVICES")) seen = 1;
    }
    CHECK(!seen, "FX tapped: DEVICES not in its walk (MIDI SETUP's)");
    tm_setup_open();
    CHECK(!ui.home && str_eq(cur_page()->title, "DEVICES"), "MENU > MIDI SETUP: DEVICES first");
    CHECK(go("DEVICES"), "DEVICES shown");
    CHECK(tm_dev(0, &id) == 0u && !id, "  nothing known: DEV 1 none");
    str_cpy(tm_dev_nm[1], "DIGITONE", sizeof tm_dev_nm[1]);   /* (as uh_names leaves it, the Digitone in DEV 2) */
    param_format(pid_desc(PID_TESS(TX_RT_PORT), 0), 2, v, &u);
    CHECK(!strcmp(v, "DIGIT"), "  PORT 2 named as its device, as far as a knob's value fits: %s", v);
    param_format(&GP[G_THRUFROM], 4, v, &u);
    CHECK(!strcmp(v, "DIGIT"), "  THRU FROM 4 too: %s", v);
    CHECK(go("MIDI OUT"), "MIDI OUT shown");
    page_sheet_open();
    CHECK(pop.on == POP_SHEET && sr.n == 12u && sr.pid[0] == PID_TESS(TX_RT_PORT) && sr.tr[3] == 3u,
          "  OCT+: its sheet starts with each track's PORT (%u rows)", sr.n);
    sr_v(v, 0);
    tessera.rt[0].port = 2;
    sr_v(v, 1);
    sr_turn(0, 1);
    CHECK(tessera.rt[0].port == 3u, "  turned there: T1's PORT on (%u)", tessera.rt[0].port);
    pop_close();
    tessera.rt[0].port = 0;
    str_cpy(tm_dev_nm[1], "DEV 2", sizeof tm_dev_nm[1]);
#if MELODEE_USB_HOST && UH_MULTI
    {
        persist_t ps = {0};
        memset(uh_mid, 0, sizeof uh_mid);
        uh_mid[0] = 0x12090001u, uh_mid[1] = 0x12090102u;   /* (two known, both away) */
        CHECK(go("DEVICES"), "DEVICES again (the USB host built)");
        CHECK(tm_dev(0, &id) == 1u && id == 0x12090001u, "  DEV 1 known, away");
        turn(EN_K1, 1);
        CHECK(uh_mid[0] == 0x12090102u && uh_mid[1] == 0x12090001u, "  KNOB 1 a detent: DEV 1 and DEV 2 swap");
        turn(EN_K1, 1);
        CHECK(uh_mid[0] == 0 && uh_mid[1] == 0x12090102u && uh_mid[2] == 0x12090001u,
              "  another: DEV 1 takes DEV 3's (none), DEV 2 back as it was (%08x %08x %08x)", uh_mid[0], uh_mid[1], uh_mid[2]);
        turn(EN_K1, -2);
        CHECK(uh_mid[0] == 0x12090001u && uh_mid[1] == 0x12090102u && !uh_mid[2], "  back two: as at first");
        settings_export(&ps);
        memset(uh_mid, 0, sizeof uh_mid);
        CHECK(settings_import(&ps, (int)sizeof ps) && uh_mid[0] == 0x12090001u && uh_mid[1] == 0x12090102u && !uh_mid[3],
              "  kept in the settings (favorites row 1)");
        octdn(1);
        turn(EN_K2, 1);
        octdn(0);
        CHECK(uh_mid[0] && !uh_mid[1], "  OCT- held, KNOB 2: DEV 2 forgotten");
        memset(uh_mid, 0, sizeof uh_mid);
    }
#endif
    ui.home = 1; frame();
}

/* 11: FX > MODULAR: ACC CC and SLIDE CC before the notes, 127 on an accented (sliding) step, 0 elsewhere, each sent when it
 * changes; saved (TSP_MODX) */
static void accent(void)
{
    int i, j;
    uint32_t len;
    reset();
    tessera_param_set(0, TX_MD_ACC, 20);
    tessera_param_set(0, TX_MD_SLIDE, 21);
    key(0, 60, 100); key(0, 60, 0); key(0, 62, 100); key(0, 62, 0);
    i = find(0xB0, 20, 0); j = find(0x90, 60, 0);
    CHECK(i >= 0 && j > i && !d2((uint32_t)i) && find(0xB0, 21, 0) >= 0 && find(0xB0, 20, (uint32_t)i + 1u) < 0,
          "ACC CC 20, SLIDE CC 21: 0 before the first note, not again (%d %d)", i, j);
    for (uint32_t k = 0; k < NSTEP; k++) trk[0].step[k].flags = SF_ACCENT;
    song.playing = 1;
    ln = 0;
    key(0, 64, 100); key(0, 64, 0);
    song.playing = 0;
    i = find(0xB0, 20, 0); j = find(0x90, 64, 0);
    CHECK(i >= 0 && j > i && d2((uint32_t)i) == 127u && find(0xB0, 21, 0) < 0, "  an accented step: ACC CC 127 before it, SLIDE CC unchanged");
    len = rt_pack();
    tessera.md_cc[0][0] = 0;
    CHECK(len && !rt_load(proj_wire_u.raw, len) && tessera.md_cc[0][0] == 20u && tessera.md_cc[0][1] == 21u, "  saved and read back");
    tessera_param_set(0, TX_MD_ACC, 0);
    tessera_param_set(0, TX_MD_SLIDE, 0);
    /* FINE: the track's notes go out with a bend off the centre, sent before the note */
    reset();
    tessera_param_set(0, TX_MD_FINE, 25);
    key(0, 60, 100); key(0, 60, 0);
    i = find(0xE0, -1, 0); j = find(0x90, 60, 0);
    CHECK(i >= 0 && j > i && (d1((uint32_t)i) | d2((uint32_t)i) << 7) > 8192u, "  FINE 25 ct: a bend above the centre before the note (%d %d)", i, j);
    len = rt_pack();
    tessera.md_fine[0] = 0;
    CHECK(len && !rt_load(proj_wire_u.raw, len) && tessera.md_fine[0] == 25, "  FINE saved and read back");
    tessera_param_set(0, TX_MD_FINE, 0);
}

/* 12: FX > MODULAR's GATE: TRIG ends each note 10 ms after its on (the off played: none), HELD leaves it on until the
 * track's next note (a chord together; LEGATO: the new on first); saved */
static int off_at(int32_t n, uint32_t from)             /* the first off of note n at or after from; -1 none */
{
    for (uint32_t i = from; i < ln; i++) if (is_off(i) && d1(i) == (uint32_t)n) return (int)i;
    return -1;
}
static void gate_modes(void)
{
    int i, j, a;
    uint32_t len;
    reset();
    tessera_param_set(0, TX_MD_GATE, 1);
    key(0, 60, 100); halves(3);
    i = find(0x90, 60, 0); j = off_at(60, (uint32_t)i + 1u);
    CHECK(i >= 0 && is_on((uint32_t)i) && j > i && lt[j] > lt[i], "GATE TRIG: the note's off by itself, a half or more after its on (%d %d)", i, j);
    a = (int)ln;
    key(0, 60, 0); halves(2);
    CHECK(off_at(60, (uint32_t)a) < 0, "  the off played: nothing more");
    reset();
    tessera_param_set(0, TX_MD_GATE, 2);
    key(0, 60, 100); key(0, 60, 0); halves(2);
    CHECK(off_at(60, 0) < 0, "GATE HELD: the off played: the note stays on");
    midi_out_key(&trk[0], 64, 100); midi_out_key(&trk[0], 67, 100); halves(1);
    i = off_at(60, 0); j = find(0x90, 64, 0);
    CHECK(i >= 0 && j > i && off_at(64, 0) < 0 && off_at(67, 0) < 0, "  the next notes end it, before them; a chord's notes all on (%d %d)", i, j);
    key(0, 64, 0); key(0, 67, 0); key(0, 62, 100);
    j = find(0x90, 62, 0);
    CHECK(off_at(64, 0) >= 0 && off_at(64, 0) < j && off_at(67, 0) >= 0 && off_at(67, 0) < j, "  the chord ends together before the next note");
    trk[0].p[P_VOICE] = V_LEGATO;
    a = (int)ln;
    key(0, 65, 100); halves(2);
    i = find(0x90, 65, (uint32_t)a); j = off_at(62, (uint32_t)a);
    CHECK(i >= 0 && j > i, "  LEGATO: the new note's on first, the old one's off after it (%d %d)", i, j);
    trk[0].p[P_VOICE] = V_POLY;
    len = rt_pack();
    tessera.md_gate[0] = 0;
    CHECK(len && !rt_load(proj_wire_u.raw, len) && tessera.md_gate[0] == 2u, "  GATE saved and read back");
    midi_out_stop(); halves(1);
    CHECK(off_at(65, 0) >= 0, "  STOP ends the note held");
    tessera_param_set(0, TX_MD_GATE, 0);
}

int main(void)
{
    ui_power_on();
    defaults();
    port();
    split();
    roles();
    program();
    sections();
    thru();
    ccmap();
    saved();
    pages();
    devices();
    accent();
    gate_modes();
    printf(fails ? "tm routing test: %d FAILED\n" : "tm routing test: ok\n", fails);
    return fails != 0;
}
