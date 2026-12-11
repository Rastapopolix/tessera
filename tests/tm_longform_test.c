/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's long-form extras (tessera.lf, TSP_LFORM): SCENES FOLLOW (scene.c scene_follow: ARC with the ENERGY
 * tide, FORM with the CHAIN's section, 1..8 BAR gliding there), ENTRIES FADE CC (cord.c cord_mix_tick: CC 7 the LEVEL
 * times the Entries level, CC 11 that level; the velocity then as played), PIECE END NEXT (saved as LOOP in TSP_PLAN,
 * NEXT in TSP_LFORM; at the end the next saved project loaded and played). Each OFF: nothing changes, no part saved.
 * The SECTION, PHRASE and PIECE mod sources (cord.c cord_where) and their place in MODS' list.
 * Built as Tessera MIDI and as Cosmati (TESS_LFORM: SCENES FOLLOW and the sources; FADE CC and NEXT are Tessera MIDI's)
 * by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESS_LFORM || !TESS_MIDI_FX
#error "tm_longform_test.c: build as Tessera MIDI or Cosmati (TESS_LFORM, TESS_MIDI_FX)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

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
static void at16(uint32_t n)                           /* the transport n 16ths since PLAY */
{
    bar_n = n / 16u;
    beat_n = n / 4u % 4u;
    beat_pos = n % 4u * (seq_beat_samples() / 4u);
}

static void follow_test(void)
{
    tessera_reset();
    tessera.sc_set = 3u;                                /* (scenes 1 and 2 stored: A 1, B 2) */
    tessera.sc_x = 40;
    song.playing = 1;
    scene_follow();
    CHECK(tessera.sc_x == 40u, "FOLLOW OFF: XFADE as set");
    tessera_param_set(0, TX_SC_FOLLOW, SCF_ARC);
    tessera.en_level = 100;
    scene_follow();
    CHECK(tessera.sc_x == 127u, "ARC, ENERGY full: scene B (%u)", tessera.sc_x);
    tessera.en_level = -100;
    scene_follow();
    CHECK(tessera.sc_x == 0u, "ARC, ENERGY sparse: scene A (%u)", tessera.sc_x);
    tessera.en_level = 0;
    tessera_param_set(0, TX_SC_FOLLOW, SCF_FORM);
    tessera.sc_x = 90;
    tessera.fc_form = 0;
    scene_follow();
    CHECK(tessera.sc_x == 90u, "FORM, the CHAIN's FORM OFF: XFADE as set");
    tessera.fc_form = 2;                                /* (ABAC) */
    fchain.ok = 1;
    fchain.now.pos = 1;                                 /* (B) */
    at16(0);
    scene_follow();
    CHECK(tessera.sc_x == 127u, "FORM, section B: at once scene B (%u)", tessera.sc_x);
    fchain.now.pos = 3;                                 /* (C) */
    scene_follow();
    CHECK(tessera.sc_x == 64u, "  section C: halfway (%u)", tessera.sc_x);
    tessera_param_set(0, TX_SC_FOLLOW, SCF_G2);
    fchain.now.pos = 0;                                 /* (A, gliding from 64 over 2 bars) */
    at16(32);
    scene_follow();
    CHECK(tessera.sc_x == 64u, "2 BAR, section A: the glide starts where XFADE was (%u)", tessera.sc_x);
    at16(48);
    scene_follow();
    CHECK(tessera.sc_x == 32u, "  a bar on: halfway down (%u)", tessera.sc_x);
    at16(64);
    scene_follow();
    CHECK(tessera.sc_x == 0u, "  two bars on: scene A (%u)", tessera.sc_x);
    song.playing = 0;
    tessera.sc_x = 50;
    scene_follow();
    CHECK(tessera.sc_x == 50u, "stopped: XFADE as set");
    tessera.sc_set = 0;
}

static void where_test(void)                           /* SECTION, PHRASE, PIECE (cord.c cord_where) */
{
    cord_t c = {0};
    int32_t tr;
    tessera_reset();
    song.playing = 0;
    CHECK(!cord_src(CS_SECTION, 0) && !cord_src(CS_PHRASE, 0) && !cord_src(CS_PIECE, 0), "SECTION, PHRASE, PIECE: 0 stopped");
    song.playing = 1;
    tessera.fc_form = 2; fchain.ok = 1;                 /* (ABAC) */
    fchain.now.pos = 1;
    CHECK(cord_src(CS_SECTION, 0) == 16383, "  SECTION: B halfway (%d)", (int)cord_src(CS_SECTION, 0));
    fchain.now.pos = 3;
    CHECK(cord_src(CS_SECTION, 0) == 32767, "  C: 1 (%d)", (int)cord_src(CS_SECTION, 0));
    bar_n = fc_bars() + fc_bars() / 2u; beat_n = 0; beat_pos = 0;
    CHECK(cord_src(CS_PHRASE, 0) >= 16300 && cord_src(CS_PHRASE, 0) <= 16400, "  PHRASE: halfway through the second (%d)",
          (int)cord_src(CS_PHRASE, 0));
    CHECK(!cord_src(CS_PIECE, 0), "  PIECE: 0 with LENGTH FREE");
    CHECK(!strcmp(cord_src_name(CS_SECTION), "SECTION") && !strcmp(cord_src_name(CS_PIECE), "PIECE") && CS_PROJECT(CS_PHRASE),
          "  named, the project's");
    c.src = CS_XFADE;
    CHECK(cu_src_at(cu_src_of(&c), &tr) == CS_XFADE, "  MODS' list: XFADE");
    c.src = CS_SECTION;
    CHECK(cu_src_at(cu_src_of(&c), &tr) == CS_SECTION && cu_src_of(&c) == CU_NSRC - 3u - TESS_SIDE - 2u * TESS_KICK_SRC - TESS_HIT - TESS_STAGES - TESS_BREATH, "  SECTION after it");
    c.src = CS_PIECE;
    CHECK(cu_src_at(cu_src_of(&c), &tr) == CS_PIECE && cu_src_of(&c) == CU_NSRC - 1u - TESS_SIDE - 2u * TESS_KICK_SRC - TESS_HIT - TESS_STAGES - TESS_BREATH, "  PIECE its last (before SIDE, KICK, BUILD, HIT, STAGES)");
#if TESS_SIDE
    {   /* SIDE (cord.c cord_side_feed): the input's level, quick up, ~150 ms down */
        static float buf[441];
        uint8_t raw[6] = {CS_SIDE, 0, CD_CUTOFF, 0, 50, 0};
        c.src = CS_SIDE;
        CHECK(cu_src_at(cu_src_of(&c), &tr) == CS_SIDE && cu_src_of(&c) == CU_NSRC - 1u - 2u * TESS_KICK_SRC - TESS_HIT - TESS_STAGES - TESS_BREATH, "  SIDE the list's last (before KICK, BUILD, HIT, STAGES)");
        CHECK(!strcmp(cord_src_name(CS_SIDE), "SIDE") && CS_PROJECT(CS_SIDE), "  SIDE named, the project's");
        CHECK(xt_cord_out(raw), "  SIDE's cords kept from the FM-1's block");
        cord_side_feed(0, 0, 4410u, 44100u);
        CHECK(!cord_src(CS_SIDE, 0), "  SIDE: 0 in silence");
        for (uint32_t k = 0; k < 441u; k++) buf[k] = k & 1u ? -0.5f : 0.5f;
        for (uint32_t b = 0; b < 2u; b++) cord_side_feed(buf, buf, 441u, 44100u);   /* (20 ms) */
        CHECK(cord_src(CS_SIDE, 0) > 16000 && cord_src(CS_SIDE, 0) <= 16384, "  SIDE: a half-level input half (%d)",
              (int)cord_src(CS_SIDE, 0));
        for (uint32_t k = 0; k < 441u; k++) buf[k] = 2.0f;
        cord_side_feed(buf, 0, 441u, 44100u);
        CHECK(cord_src(CS_SIDE, 0) > 32500, "  SIDE: a hot input near 1, no more (r 0: silence on the right; %d)",
              (int)cord_src(CS_SIDE, 0));
        for (uint32_t k = 0; k < 441u; k++) buf[k] = 0.0f;
        for (uint32_t b = 0; b < 15u; b++) cord_side_feed(buf, buf, 441u, 44100u);  /* (150 ms) */
        CHECK(cord_src(CS_SIDE, 0) > 11000 && cord_src(CS_SIDE, 0) < 13000, "  SIDE: a third left after 150 ms (%d)",
              (int)cord_src(CS_SIDE, 0));
        for (uint32_t b = 0; b < 109u; b++) cord_side_feed(buf, 0, 441u, 48000u);   /* (a second at 48 kHz) */
        CHECK(cord_src(CS_SIDE, 0) < 50, "  SIDE: gone after a second's silence, at another rate (%d)", (int)cord_src(CS_SIDE, 0));
    }
#endif
    song.playing = 0; tessera.fc_form = 0; fchain.ok = 0; bar_n = 0;
}

#if TESSERA_MIDI_ONLY
static uint32_t cc_last(uint32_t cc, uint32_t ch)      /* the last value CC cc on channel ch went out with; 999 none */
{
    uint32_t v = 999u;
    for (; mo_r != mo_w; mo_r++) {
        uint32_t e = midi_out_q[mo_r % MQ];
        if ((e >> 8 & 0xFFu) == (0xB0u | ch) && (e >> 16 & 0x7Fu) == cc) v = e >> 24;
    }
    return v;
}
static uint32_t mix_run(uint32_t cc, uint32_t ch)
{
    uint32_t v = 999u, w;
    for (uint32_t i = 0; i < 40u; i++) { cord_mix_tick(); if ((w = cc_last(cc, ch)) != 999u) v = w; }
    return v;
}

static void fade_test(void)
{
    track_t *t = &trk[2];
    uint32_t ch;
    tessera_reset();
    usb.config = 1;
    settings_midi_out = MIDI_OUT_ALL;
    t->p[P_LEVEL] = 100;
    ch = midi_out_channel(t);
    mix_run(7, ch);
    cord_mix_resend();
    mo_r = mo_w;
    CHECK(mix_run(7, ch) == 100u, "LEVEL out as CC 7");
    midi_out_seq = 1;                                   /* (the sequencer's notes: Entries' velocity) */
    entry_gain[2] = 16384;                              /* (ENTRIES fading track 3: half) */
    CHECK(mix_run(7, ch) == 999u && entries_vel(t, 100) == 50u, "FADE CC OFF: no CC, the velocity halved");
    tessera_param_set(0, TX_ET_FCC, FCC_7);
    CHECK(mix_run(7, ch) == 50u && entries_vel(t, 100) == 100u, "CC 7: LEVEL halved, the velocity as played");
    tessera_param_set(0, TX_ET_FCC, FCC_11);
    {
        uint32_t c7 = 999u, c11 = 999u, i, e;
        for (i = 0; i < 40u; i++) {
            cord_mix_tick();
            for (; mo_r != mo_w; mo_r++) {
                e = midi_out_q[mo_r % MQ];
                if ((e >> 8 & 0xFFu) != (0xB0u | ch)) continue;
                if ((e >> 16 & 0x7Fu) == 7u) c7 = e >> 24;
                if ((e >> 16 & 0x7Fu) == 11u) c11 = e >> 24;
            }
        }
        CHECK(c7 == 100u && c11 == 64u, "CC 11: the level as expression (%u), LEVEL back whole (%u)", c11, c7);
    }
    entry_gain[2] = 32768;
    CHECK(mix_run(11, ch) == 127u, "  in again: CC 11 127");
    tessera_param_set(0, TX_ET_FCC, FCC_CUT);           /* CUTOFF: CC 74 (no template), up to HOME's knob 1 there */
    cord_mix_resend();
    mo_r = mo_w;
    CHECK(mix_run(74, ch) == 999u, "CUTOFF: a track ENTRIES hasn't moved: its filter left alone");
    t->p[P_HV1] = (int16_t)(100u ^ TMK_XOR);            /* (HOME knob 1, CC 74 by default, at 100) */
    entry_gain[2] = 16384;
    CHECK(mix_run(74, ch) == 50u, "  fading: CC 74 half of HOME knob 1's 100");
    entry_gain[2] = 32768;
    CHECK(mix_run(74, ch) == 100u, "  in: open to HOME knob 1's 100");
    t->p[P_HK1] = 20;                                   /* (knob 1 on another CC: all the way) */
    entry_gain[2] = 16384;
    CHECK(mix_run(74, ch) == 64u, "  no HOME knob on CC 74: half of all the way");
    t->p[P_HK1] = 0;
    midi_out_seq = 0;
    tessera.lf[LF_FCC] = 0;
}
#endif

static void save_test(void)
{
    static uint8_t rec[TSP_MAX];
    uint32_t len;
    tessera_reset();
    tessera.pl_length = 3;
    len = pack();
    CHECK(len && !load(proj_wire_u.raw, len) && !tsp_seen.at[TSP_LFORM], "all OFF: no TSP_LFORM saved");
    tessera_param_set(0, TX_SC_FOLLOW, SCF_G4);
#if TESSERA_MIDI_ONLY
    tessera_param_set(0, TX_ET_FCC, FCC_11);
    tessera_param_set(0, TX_PL_END, PL_END_NEXT);
    CHECK(tessera.pl_end == PL_END_NEXT, "PIECE END NEXT");
#endif
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera_reset();
#if TESSERA_MIDI_ONLY
    CHECK(!load(rec, len) && tsp_seen.at[TSP_LFORM] && rec[tsp_seen.at[TSP_PLAN] + 4u] == PL_END_LOOP,
          "saved: TSP_LFORM, and TSP_PLAN's END LOOP (what older firmware plays)");
    CHECK(tessera.lf[LF_SCF] == SCF_G4 && tessera.lf[LF_FCC] == FCC_11 && tessera.pl_end == PL_END_NEXT,
          "  read back: 4 BAR, CC 11, NEXT");
#else
    CHECK(!load(rec, len) && tsp_seen.at[TSP_LFORM], "saved: TSP_LFORM");
    CHECK(tessera.lf[LF_SCF] == SCF_G4 && !tessera.lf[LF_FCC], "  read back: 4 BAR");
    CHECK(TX_DESC[TX_SC_FOLLOW].label && !strcmp(TX_DESC[TX_SC_FOLLOW].label, "FOLLOW"),
          "  FOLLOW a parameter (SCENES, KNOB 4)");
#endif
    tessera_reset();
}

#if TESSERA_MIDI_ONLY
static void next_test(void)
{
    tessera_reset();
    song.playing = 0;
    transport_req = 0;
    pl_next_req = 1;
    song.g[G_SLOT] = 2;
    lf_next_tick();
    CHECK(!pl_next_req, "NEXT: the request taken");
}
#endif

int main(void)
{
    ui_power_on();
    follow_test();
    where_test();
    save_test();
#if TESSERA_MIDI_ONLY
    fade_test();
    next_test();
#endif
    printf("%s\n", fails ? "TM LONGFORM TEST FAILED" : "tm longform test: ok");
    return fails != 0;
}
