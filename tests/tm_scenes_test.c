/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's scenes (scene.c, GLO > SCENES): none stored, nothing moves and nothing is saved; a scene first picked
 * takes the HOME knobs as they are; XFADE resting at an end, that scene follows the knobs; XFADE between them moves
 * each CC knob (and GATE) in a straight line, a GEN knob left alone; saved (TSP_SCENE) and read back. LEVEL, PAN, ENV /
 * LFO CC BASE and DEPTH the same (TSP_SCENEX); a white key on the page jumps to a scene; XFADE a mod source and a HOME
 * knob. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_scenes_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static void hk(uint32_t tr, uint32_t k, uint32_t v) { trk[tr].p[TMK_VAL[k]] = (int16_t)(v ^ TMK_XOR); }
static uint32_t val(uint32_t tr, uint32_t k) { return tmk_value(&trk[tr], k); }
static void set(uint32_t x, int32_t v) { tessera_param_set(0, x, v); frame(); }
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

int main(void)
{
    static uint8_t rec[TSP_MAX];
    uint32_t len;
    ui_power_on();
    tessera_reset();
    for (uint32_t i = 0; i < NTRK; i++) for (uint32_t k = 0; k < 4u; k++) trk[i].p[TMK_ASG[k]] = 0;
    trk[1].p[P_HK2] = TMK_GATE;                         /* (track 2's KNOB 2: GATE; KNOB 3 a GEN knob) */
    trk[1].p[P_HK3] = TMK_GENA;
    hk(0, 0, 20); hk(0, 1, 100); trk[1].p[P_SGATE] = 40;
    frame(); frame();
    CHECK(!tessera.sc_set && val(0, 0) == 20u, "none stored: nothing moves");
    len = pack();
    CHECK(len && !load(proj_wire_u.raw, len) && !tsp_seen.at[TSP_SCENE], "  and no part saved");
    frame();                                            /* (the load looked at: XFADE as saved) */
    set(TX_SC_B, 3);
    CHECK(tessera.sc_set == 5u && tessera.sc[0][0][0] == 20u && tessera.sc[2][0][1] == 100u && tessera.sc[2][1][1] == 40u,
          "A 1 and B 3 picked: both take the knobs as they are (%u)", tessera.sc_set);
    hk(0, 0, 30);
    frame();
    CHECK(tessera.sc[0][0][0] == 30u && tessera.sc[2][0][0] == 20u, "XFADE left: A follows the knob");
    set(TX_SC_X, 127);
    CHECK(val(0, 0) == 20u, "XFADE right: B's value (%u)", val(0, 0));
    hk(0, 0, 100); trk[1].p[P_SGATE] = 120;
    frame();
    CHECK(tessera.sc[2][0][0] == 100u && tessera.sc[2][1][1] == 120u && tessera.sc[0][0][0] == 30u, "  B follows the knobs, A kept");
    set(TX_SC_X, 64);
    CHECK(val(0, 0) == 65u && trk[1].p[P_SGATE] == 80, "XFADE half way: half way (%u, gate %d)", val(0, 0), trk[1].p[P_SGATE]);
    hk(0, 0, 10);
    frame();
    CHECK(tessera.sc[0][0][0] == 30u && tessera.sc[2][0][0] == 100u, "  between the ends: a knob turned stores nothing");
    set(TX_SC_X, 0);
    CHECK(val(0, 0) == 30u && trk[1].p[P_SGATE] == 40 && val(0, 1) == 100u, "XFADE left: A's values back");

    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.sc, 0, sizeof tessera.sc);
    tessera.sc_set = 0; tessera.sc_x = 99;
    CHECK(len && !load(rec, len) && tessera.sc_set == 5u && tessera.sc[2][0][0] == 100u && !tessera.sc_x &&
          tessera_param_get(0, TX_SC_B) == 3, "saved and read back: scenes, A, B, XFADE");
    hk(0, 0, 77);
    frame();
    CHECK(val(0, 0) == 77u, "  loaded: nothing played until XFADE moves");

    /* the other values: LEVEL and PAN, ENV CC's DEPTH */
    trk[0].p[P_LEVEL] = 100; trk[0].p[P_PAN] = -20; trk[0].p[P_EDEPTH] = 10;
    frame();                                            /* (XFADE left: A takes them) */
    CHECK(tessera.sc_xset & 1u && tessera.sc_ex[0][0][0] == 100u && tessera.sc_ex[0][0][1] == 44u, "LEVEL, PAN into A (%u %u)",
          tessera.sc_ex[0][0][0], tessera.sc_ex[0][0][1]);
    set(TX_SC_X, 127);
    trk[0].p[P_LEVEL] = 40; trk[0].p[P_PAN] = 30; trk[0].p[P_EDEPTH] = -30;
    frame();
    set(TX_SC_X, 64);
    CHECK(trk[0].p[P_LEVEL] == 70 && trk[0].p[P_PAN] == 5 && trk[0].p[P_EDEPTH] == -10,
          "  XFADE half way: LEVEL %d, PAN %d, ENV DEPTH %d half way", trk[0].p[P_LEVEL], trk[0].p[P_PAN], trk[0].p[P_EDEPTH]);
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.sc_ex, 0, sizeof tessera.sc_ex); tessera.sc_xset = 0;
    CHECK(len && !load(rec, len) && tsp_seen.at[TSP_SCENEX] && tessera.sc_xset == 5u && tessera.sc_ex[2][0][0] == 40u &&
          tessera.sc_ex[0][0][3] == 74u, "  saved and read back (TSP_SCENEX)");
    frame();

    /* the keys: white key 3 is B (scene 3): XFADE to it; white key 5: A becomes 5, XFADE to it */
    set(TX_SC_X, 64);
    ui.home = 0; ui.menu = 0;
    for (ui.page = 0; ui.page < NPAGES && !(PAGES[ui.page].scope == SC_TMTX && PAGES[ui.page].id[0] == TXID_SC_A); ui.page++) {}
    CHECK(ui.page < NPAGES && sc_keys_on(), "SCENES: its keys are the scenes'");
    {
        uint32_t k3 = 0, k5 = 0;
        for (uint32_t k = 0; k < 27u; k++) if (!key_black(k)) { if (key_place(k) == 2u) k3 = k; if (key_place(k) == 4u) k5 = k; }
        sc_keys(1u << k3);
        CHECK(tessera.sc_x == 127u, "  white key 3 (B): XFADE to B");
        sc_keys(1u << k5);
        frame();
        CHECK(tessera.sc_x == 0u && tessera.sc_a == 4u && tessera.sc_set >> 4 & 1u, "  white key 5: A is scene 5, XFADE to it");
    }
    /* XFADE as a mod source, and on a HOME knob */
    set(TX_SC_X, 127);
    CHECK(cord_src(CS_XFADE, 0) == 32767 && !strcmp(cord_src_name(CS_XFADE), "XFADE"), "XFADE: a mod source, 0..1");
    /* SECTION, PHRASE, PIECE: where the piece is, the project's sources (cord.c cord_where), in MODS' list after XFADE */
    {
        uint8_t tr;
        cord_t c = {0};
        song.playing = 0;
        CHECK(!cord_src(CS_SECTION, 0) && !cord_src(CS_PHRASE, 0) && !cord_src(CS_PIECE, 0), "SECTION, PHRASE, PIECE: 0 stopped");
        song.playing = 1;
        tessera.fc_form = 2; fchain.ok = 1;             /* (ABAC) */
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
        c.src = CS_PIECE;
        CHECK(cu_src_at(cu_src_of(&c), &tr) == CS_PIECE && cu_src_of(&c) == CU_NSRC - 1u - 2u * TESS_KICK_SRC - TESS_STAGES - TESS_BREATH, "  MODS' list: PIECE its last (before KICK, BUILD, STAGES)");
        song.playing = 0; tessera.fc_form = 0; fchain.ok = 0; bar_n = 0;
    }
    trk[0].p[P_HK4] = TMK_XFADE;
    {
        char w[8];
        tmk_words(w, TMK_XFADE);
        CHECK(!strcmp(w, "XFADE") && tmk_what(&trk[0], 3) == TMK_XFADE, "HOME KNOB 4: XFADE");
    }
    {                                                   /* the picture's words: XFADE turned says the scenes too */
        char w[48];
        ui.home = 0; go_title("SCENES");
        tessera.sc_a = 1; tessera.sc_b = 4u ^ 1u; tessera.sc_x = 40;
        sp.turned = 3;
        CHECK(sp_knob(2, w, sizeof w) && !strcmp(w, "XFADE 40, A 2, B 5"), "SCENES: XFADE turned says \"%s\"", w);
        sp.turned = 0;
        CHECK(sp_knob(2, w, sizeof w) && !strcmp(w, "XFADE 40"), "  the page read: XFADE alone (\"%s\")", w);
        tessera.lf[LF_SCF] = SCF_ARC; song.playing = 1;
        CHECK(scf_target() < 0, "  FOLLOW ARC: no mark (the thumb moves itself)");
        tessera.lf[LF_SCF] = 0; song.playing = 0;
        frame();                                        /* (drawn: the picture) */
    }
    printf(fails ? "tm scenes test: %d FAILED\n" : "tm scenes test: ok\n", fails);
    return fails != 0;
}
