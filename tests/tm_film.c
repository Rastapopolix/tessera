/* SPDX-License-Identifier: GPL-3.0-only */
/* The Tessera MIDI 1.0 video's takes: the firmware (built as Tessera MIDI) plays a piece set up here, its pages turned
 * on a script, and everything it does is written down for tools/tm_film.py:
 *   build/host/tm_film SCENE OUTDIR
 *     SCENE   rig     the piece for a synth, a drum machine and DIN gear (8 tracks)
 *             modular crow's outputs and inputs, Just Friends and W/ over ii, mods onto them
 *             map     the rig's piece under a FORM, composed as it plays (the web editor's Map tab's settings, set at the
 *                     times the film clicks them)
 *             drums grow chords midi slow form moves short   the features' own small pieces, their pages turned as the film shows them
 *     OUTDIR/frames.rgb  240 x 240 RGB24 a frame, 30 a second (44100 / 1470)
 *     OUTDIR/log.csv     secs,on|off,channel,note,velocity   each MIDI note out
 *                        secs,cc,channel,number,value      CC 7 and 74 out
 *                        secs,crow,"line"                    each line to crow
 *                        secs,map,n,now,letters,outs(hex),energies   the piece map, when it changes
 *                        secs,mod,n,value                    MODS n's share, 30 a second (-100..100 %)
 * Built by tools/tm_film.py. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <sys/stat.h>

#if !TESSERA_MIDI_ONLY
#error "tm_film.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static FILE *fl;
static double now_s;
static void tx(uint32_t tr, uint32_t x, int32_t v) { tessera_param_set(tr, x, v); }
static void gen(uint32_t tr, uint32_t mode, uint32_t seed) { tx(tr, TX_MODE, (int32_t)mode); tx(tr, TX_EV_SEED, (int32_t)seed); }
static void pp(uint32_t tr, uint32_t p, int32_t v) { trk[tr].p[p] = (int16_t)v; }
enum { DIV_4, DIV_8, DIV_16, DIV_32, DIV_8T, DIV_16T, DIV_2, DIV_1, DIV_2BAR, DIV_4BAR };   /* (params.c N_DIV) */
enum { F_CHORD_Q = 5, F_MIN = 2, F_DOR = 3 };                 /* QNT CHRD; SCL MINOR, DORIAN */
static void key(uint32_t root, uint32_t scl)
{
    for (uint32_t k = 0; k < NTRK; k++) pp(k, P_ROOT, (int32_t)root), pp(k, P_SCALE, (int32_t)scl), pp(k, P_QUANT, 0);
}
static void chord(uint32_t tr, const uint8_t *deg, uint32_t n, int32_t bars, int32_t hit, int32_t type, int32_t oct)
{
    gen(tr, TESS_ENG_CHORD, 0);
    tx(tr, TX_CH_PROG, GEN_CH_USER);
    for (uint32_t i = 0; i < n; i++) tessera.chord[tr].user[i] = deg[i];
    tessera.chord[tr].ulen = (uint8_t)n;
    tx(tr, TX_CH_BARS, bars); tx(tr, TX_CH_HIT, hit); tx(tr, TX_CH_OCT, oct);
    pp(tr, P_CHRD, type);
}
static void types(uint32_t tr, uint32_t a, uint32_t b, uint32_t c, uint32_t d)   /* CHORDS: each chord's own type */
{
    uint8_t *q = tessera.chord[tr].uq;
    q[0] = (uint8_t)a, q[1] = (uint8_t)b, q[2] = (uint8_t)c, q[3] = (uint8_t)d;
    pp(tr, P_VOICE, V_POLY);
}
static void cord(uint32_t i, uint32_t src, uint32_t str, uint32_t dst, uint32_t dtr, int32_t amount, int32_t offset)
{
    cord_t c = {(uint8_t)src, (uint8_t)str, (uint8_t)dst, (uint8_t)dtr, (int8_t)amount, (int8_t)offset, 0};
    cord_set(i, &c);
}
static void name(uint32_t tr, const char *s)
{
    memset(tessera.tname[tr], 0, sizeof tessera.tname[tr]);
    strncpy((char *)tessera.tname[tr], s, sizeof tessera.tname[tr]);
}

/* the rig's piece: D minor, 120 BPM, dub-techno chords over a house groove */
static void rig(void)
{
    static const uint8_t PROG[4] = {0, 5, 2, 3};              /* Dm Bb F Gm, two bars each */
    song.g[G_BPM] = 120;
    key(2, F_MIN);
    gen(0, TESS_ENG_GRIDS, 0);                                /* T1 the drum machine: ATLAS, the HOUSE bank */
    tx(0, TX_GRD_BANK, GEN_AB_HOUSE); tx(0, TX_GRD_DENS, 52); tx(0, TX_GRD_HAT, 80); tx(0, TX_GRD_X, 60); tx(0, TX_GRD_Y, 90);
    pp(0, P_SDIV, DIV_16);
    chord(2, PROG, 4, 2, GEN_CH_OFF, CH_DIA7, 0);             /* T3 stabs on the offbeats, 9ths and 7ths, echoed */
    types(2, CH_MIN9, CH_MAJ7, CH_MAJ7, CH_MIN9);
    pp(2, P_MECHO, 3); pp(2, P_METIME, 6); pp(2, P_MEFADE, 38);
    gen(1, TESS_ENG_EUCLID, 11);                              /* T2 the bass: five in sixteen, the chord's root */
    tx(1, TX_EUC_STEPS, 16); tx(1, TX_EUC_PULSES, 5); tx(1, TX_EUC_ROT, 2); pp(1, P_SDIV, DIV_16);
    tx(1, TX_TW_FOLLOW, 5);
    pp(1, P_VOICE, V_MONO);
    gen(3, TESS_ENG_GROW, 5);                                 /* T4 the lead: a plant */
    tessera.grow[3].plant = 2; tessera.grow[3].gens = 3; tessera.grow[3].ang = 2;
    pp(3, P_SDIV, DIV_8); pp(3, P_QUANT, F_CHORD_Q); tx(3, TX_GN_RANGE, 2); tx(3, TX_TW_DROP, 25);
    chord(4, PROG, 4, 2, GEN_CH_HOLD, CH_DIA7, 0);            /* T5 the pad: up to six notes, opened out, its root below */
    types(4, CH_MIN9, CH_MAJ7, CH_69, CH_MIN9); tx(4, TX_CH_BASS, 1);
    tx(4, TX_CH_SPREAD, 1);
    gen(5, TESS_ENG_SERIES, 3);                               /* T6 a quiet figure in sixteenths */
    tx(5, TX_SR_INTV, 2); tx(5, TX_SR_LOOP, 12); pp(5, P_SDIV, DIV_16); pp(5, P_QUANT, F_CHORD_Q); tx(5, TX_TW_DROP, 55);
    gen(6, TESS_ENG_CELLS, 9);                                /* T7 wood, cells on and off */
    pp(6, P_SDIV, DIV_16); pp(6, P_QUANT, F_CHORD_Q); tx(6, TX_TW_DROP, 45);
    chord(7, PROG, 1, 2, GEN_CH_HOLD, CH_POW, -1);            /* T8 the drone: an ANCHOR */
    tx(7, TX_CH_PROG, GEN_CH_DRONE);
    tessera.ii.to[4] = II_JF; tessera.ii.to[3] = II_WS;       /* the pad on Just Friends, the lead on W/, the bass on crow's 1 and 2 */
    tessera.crow.o[0] = (tess_crout_t){CR_PITCH, 1, 0, 0, 0};
    tessera.crow.o[1] = (tess_crout_t){CR_GATE, 1, 0, 0, 0};
    name(0, "DRUM"); name(1, "BASS"); name(2, "STAB"); name(3, "LEAD"); name(4, "PAD"); name(5, "KEYS"); name(6, "WOOD"); name(7, "LOW");
}

/* the modular's: D minor, 84 BPM. T1 chords on Just Friends, T2 a TURING line on W/, T3 the bass on crow's outputs 1 and
 * 2, T5 notes played by a voltage on crow's input 1 */
static void modular(void)
{
    static const uint8_t PROG[4] = {0, 5, 3, 4};              /* Dm Bb Gm Am */
    song.g[G_BPM] = 84;
    key(2, F_MIN);
    chord(0, PROG, 4, 2, GEN_CH_HOLD, CH_DIA7, 0);
    tx(0, TX_CH_STRUM, 90);
    gen(1, TESS_ENG_TURING, 777);
    tx(1, TX_TUR_LEN, 8); tx(1, TX_TUR_PROB, 12); tx(1, TX_TUR_SPAN, 2); pp(1, P_SDIV, DIV_8); pp(1, P_QUANT, F_CHORD_Q);
    tx(1, TX_TW_DROP, 18); tx(1, TX_MIDI_TR, 12);
    gen(2, TESS_ENG_EUCLID, 4);
    tx(2, TX_EUC_STEPS, 8); tx(2, TX_EUC_PULSES, 3); pp(2, P_SDIV, DIV_8);
    tx(2, TX_TW_FOLLOW, 1); tx(0, TX_CH_BASS, 1); pp(2, P_VOICE, V_MONO);
    pp(4, P_QUANT, F_CHORD_Q);
    tessera.crow.o[0] = (tess_crout_t){CR_PITCH, 2, 0, 0, 0};
    tessera.crow.o[1] = (tess_crout_t){CR_GATE, 2, 0, 0, 0};
    tx(0, TX_EN_ARC, 0);
    pp(0, P_LWAVE, 0); pp(0, P_LSYNC, 1);
    name(0, "CHRD"); name(1, "LINE"); name(2, "BASS"); name(4, "VOLT");
    pp(0, P_VOICE, V_POLY); pp(1, P_VOICE, V_POLY);
}

typedef struct { double t; const char *page; int track; void (*fn)(void); } step_t2;

static void ii_jf_on(void) { tessera.ii.to[0] = II_JF; ui.force = 1; }
static void ii_ws_on(void) { tessera.ii.to[1] = II_WS; ui.force = 1; }
static void mods_on(void) { cord(0, CS_LFO, 0, CD_WS_FMI, 0, 70, 10); cord(1, CS_LFO, 0, CD_JF_RUN, 0, 60, 0); ui.force = 1; }
static void pick1(void) { cord_ui_sel = 0; ui.force = 1; }
static void pick2(void) { cord_ui_sel = 1; ui.force = 1; }
static void in_on(void) { tessera.crow.in[0] = CR_IN_NOTE + 4; tessera.crow.in[1] = CR_IN_GATE; ui.force = 1; }
static const step_t2 RIG[] = {
    {0, "ALL", 1, 0}, {28.0, "HOME", 1, 0}, {32.0, "HOME58", 5, 0}, {36.0, "ALL", 1, 0}, {42.0, "GEN", 5, 0}, {48.0, "ECHO", 3, 0},
    {54.0, "GEN", 4, 0}, {62.0, "LANE", 1, 0}, {1e9, 0, 0, 0}};
static const step_t2 MODULAR[] = {
    {0, "CROW", 3, 0}, {11.0, "CROW II", 1, 0}, {11.40, 0, 0, ii_jf_on}, {22.0, "CROW II", 2, 0}, {22.80, 0, 0, ii_ws_on},
    {34.0, "MODS", 1, mods_on}, {34.1, 0, 0, pick1}, {40.0, 0, 0, pick2}, {46.0, "CROW IN", 5, 0}, {46.5, 0, 0, in_on},
    {57.0, "ALL", 1, 0}, {1e9, 0, 0, 0}};

/* ---- the features' own takes: a piece each, its pages on the film's screen */
static void knob(uint32_t role, int32_t n) { host_enc[panel.enc[role]] += n * panel.dir[role]; }
static void down(void) { btn_down(B_OCTUP); }
static void up(void) { btn_up(B_OCTUP); }
static void dn(void) { btn_down(B_OCTDN); }
static void dnu(void) { btn_up(B_OCTDN); }
/* short: the rig's piece for the short cut, its pages and the two Euclidean lanes on bar lines */
static void s_e1(void) { tessera.dl_sel[0] = 4; tx(0, TX_DL_EUCL, 5); ui.force = 1; }
static void s_e2(void) { tessera.dl_sel[0] = 7; tx(0, TX_DL_EUCL, 7); ui.force = 1; }
static const step_t2 SHORT[] = {
    {0, "ALL", 1, 0}, {14.0, "CROW II", 5, 0}, {20.0, "CROW II", 4, 0}, {26.0, "LANE+", 1, s_e1}, {31.0, 0, 0, s_e2},
    {36.0, "GEN", 4, 0}, {1e9, 0, 0, 0}};
static void shut(void) { pop_close(); }
static void row1(void) { pop.sel = 1; ui.force = 1; }
static void ink(const char *n) { for (uint32_t i = 0; i < NPALETTES; i++) if (str_eq(UI_PALETTES[i].name, n)) { settings.palette = (uint8_t)i; palette_set(i); } ui.force = 1; }

/* drums: ATLAS's banks, its fourth part, Euclidean lanes over it. D minor, 120 BPM */
static void drums(void)
{
    static const uint8_t PROG[2] = {0, 3};
    song.g[G_BPM] = 120;
    key(2, F_MIN);
    gen(0, TESS_ENG_GRIDS, 0);
    tx(0, TX_GRD_BANK, GEN_AB_DUB); tx(0, TX_GRD_DENS, 55); tx(0, TX_GRD_HAT, 85); tx(0, TX_GRD_X, 90); tx(0, TX_GRD_Y, 110);
    pp(0, P_SDIV, DIV_16);
    chord(1, PROG, 2, 3, GEN_CH_HOLD, CH_DIA7, 0); types(1, CH_MIN9, CH_MIN9, 0, 0);
    gen(2, TESS_ENG_EUCLID, 3);
    tx(2, TX_EUC_STEPS, 16); tx(2, TX_EUC_PULSES, 3); tx(2, TX_EUC_ROT, 2); pp(2, P_SDIV, DIV_16); tx(2, TX_TW_FOLLOW, 2); pp(2, P_VOICE, V_MONO);
    tx(1, TX_CH_BASS, 1);
    name(0, "DRUM"); name(1, "PAD"); name(2, "BASS");
}
static void d_techno(void) { tx(0, TX_GRD_BANK, GEN_AB_TECHNO); ui.force = 1; }
static void d_house(void) { tx(0, TX_GRD_BANK, GEN_AB_HOUSE); ui.force = 1; }
static void d_breaks(void) { tx(0, TX_GRD_BANK, GEN_AB_BREAKS); ui.force = 1; }
static void d_afro(void) { tx(0, TX_GRD_BANK, GEN_AB_AFRO); ui.force = 1; }
static void d_four(void) { tx(0, TX_GRD_PART4, 0); pop.sel = 0; ui.force = 1; }
static void d_f35(void) { tx(0, TX_GRD_TOMS, 50); ui.force = 1; }
static void d_f70(void) { tx(0, TX_GRD_TOMS, 100); ui.force = 1; }
static void d_lane(void) { tx(0, TX_GRD_TOMS, 0); tessera.dl_sel[0] = 4; ui.force = 1; }
static void d_e1(void) { tx(0, TX_DL_EUCL, 2); ui.force = 1; }
static void d_e2(void) { tx(0, TX_DL_EUCL, 3); ui.force = 1; }
static void d_e3(void) { tx(0, TX_DL_EUCL, 5); ui.force = 1; }
static void d_f0(void) { tessera.dl_sel[0] = 7; ui.force = 1; }
static void d_f1(void) { tx(0, TX_DL_EUCL, 4); ui.force = 1; }
static void d_f2(void) { tx(0, TX_DL_EUCL, 7); ui.force = 1; }
static void d_n(void) { tx(0, TX_DL_NOTE, 56); tx(0, TX_DL_CH, 11); tx(0, TX_DL_LEN, 12); ui.force = 1; }
static const step_t2 DRUMS[] = {
    {0, "GEN", 1, 0},
    {3.8, 0, 0, down}, {4.7, 0, 0, up}, {4.75, 0, 0, row1}, {5.0, 0, 0, d_techno}, {6.2, 0, 0, shut},
    {7.8, 0, 0, down}, {8.7, 0, 0, up}, {8.75, 0, 0, row1}, {9.0, 0, 0, d_house}, {10.2, 0, 0, shut},
    {11.8, 0, 0, down}, {12.7, 0, 0, up}, {12.75, 0, 0, row1}, {13.0, 0, 0, d_breaks}, {14.2, 0, 0, shut},
    {15.8, 0, 0, down}, {16.7, 0, 0, up}, {16.75, 0, 0, row1}, {17.0, 0, 0, d_afro}, {18.2, 0, 0, shut},
    {20.0, 0, 0, down}, {20.9, 0, 0, up}, {21.2, 0, 0, d_four}, {21.5, 0, 0, d_f35}, {22.0, 0, 0, d_f70}, {23.4, 0, 0, shut}, {23.6, 0, 0, dn}, {25.9, 0, 0, dnu},
    {26.0, "LANE+", 1, d_lane}, {27.2, 0, 0, d_e1}, {27.6, 0, 0, d_e2}, {28.0, 0, 0, d_e3},
    {31.6, 0, 0, d_f0}, {32.2, 0, 0, d_f1}, {32.7, 0, 0, d_f2}, {36.0, "LANE", 1, 0}, {37.0, 0, 0, d_n}, {1e9, 0, 0, 0}};

/* grow: GROW, then CELLS, over a pad. E minor, 92 BPM */
static void grow(void)
{
    static const uint8_t PROG[4] = {0, 5, 3, 4};
    song.g[G_BPM] = 92;
    key(4, F_MIN);
    gen(0, TESS_ENG_GROW, 0);
    tessera.grow[0].plant = 1; tessera.grow[0].gens = 3; tessera.grow[0].ang = 2;
    pp(0, P_SDIV, DIV_8); pp(0, P_QUANT, F_CHORD_Q);
    gen(1, TESS_ENG_CELLS, 21);
    pp(1, P_SDIV, DIV_16); pp(1, P_QUANT, F_CHORD_Q); tx(1, TX_SOUND, 1);
    chord(2, PROG, 4, 2, GEN_CH_HOLD, CH_DIA7, 0); types(2, CH_MIN9, CH_MAJ7, CH_MIN7, CH_MIN7);
    name(0, "GROW"); name(1, "CELL"); name(2, "PAD");
}
static void g_fern(void) { tessera.grow[0].plant = 2; ui.force = 1; }
static void g_30(void) { tessera.cells[1].rule = 30; ui.force = 1; }
static const step_t2 GROW_S[] = {{0, "GEN", 1, 0}, {5.22, 0, 0, g_fern}, {10.43, "GEN", 2, 0}, {17.0, 0, 0, g_30}, {1e9, 0, 0, 0}};

/* chords: the new types and voicings, a progression written, types a step. F minor, 88 BPM */
static void chords(void)
{
    static const uint8_t PROG[2] = {0, 3};
    song.g[G_BPM] = 88;
    key(5, F_MIN);
    chord(0, PROG, 2, 1, GEN_CH_BEAT, CH_MIN7, 0);
    pp(0, P_VOICE, V_POLY);
    gen(1, TESS_ENG_EUCLID, 2);
    tx(1, TX_EUC_STEPS, 8); tx(1, TX_EUC_PULSES, 3); pp(1, P_SDIV, DIV_8); tx(1, TX_TW_FOLLOW, 1); pp(1, P_VOICE, V_MONO); tx(1, TX_MIDI_TR, -12);
    gen(2, TESS_ENG_GRIDS, 0);
    tx(2, TX_GRD_BANK, GEN_AB_DOWNTEMPO); tx(2, TX_GRD_DENS, 42); tx(2, TX_GRD_HAT, 90); pp(2, P_SDIV, DIV_16);
    name(0, "KEYS"); name(1, "BASS"); name(2, "DRUM");
}
static void c_m9(void) { pp(0, P_CHRD, CH_MIN9); ui.force = 1; }
static void c_d2(void) { pp(0, P_VOIC, 5); ui.force = 1; }
static void c_d3(void) { pp(0, P_VOIC, 6); ui.force = 1; }
static void c_sp(void) { pp(0, P_VOIC, 0); tx(0, TX_CH_SPREAD, 1); ui.force = 1; }
static void c_ba(void) { tx(0, TX_CH_BASS, 1); ui.force = 1; }
static void c_w1(void)                                  /* Fm9, Db6/9, Bbm9, Eb13: all in F minor */
{
    static const uint8_t P[4] = {0, 5, 3, 6};
    tx(0, TX_CH_SPREAD, 0);
    for (uint32_t i = 0; i < 4u; i++) tessera.chord[0].user[i] = P[i];
    tessera.chord[0].ulen = 4; types(0, CH_MIN9, CH_69, CH_MIN9, CH_13); ui.force = 1;
}
static void c_st(void)                                  /* STEPS: each strike's transpose and inversion */
{
    static const int8_t D[4] = {0, 12, 0, -12};
    static const uint8_t I[4] = {0, 1, 2, 1};
    tessera.ch_by[0] = TESS_CB_STEPS;
    for (uint32_t i = 0; i < 4u; i++) tessera.ch_stp[0][i] = D[i], tessera.ch_sq[0][i] = (uint8_t)(I[i] << TESS_SQ_INV);
    ui.force = 1;
}
static const step_t2 CHORDS_S[] = {
    {0, "CHORD", 1, 0}, {2.73, 0, 0, c_m9}, {5.45, 0, 0, c_d2}, {8.18, 0, 0, c_d3}, {10.91, 0, 0, c_sp}, {13.64, 0, 0, c_ba},
    {16.36, "CHORDS", 1, c_w1}, {27.27, "STEPS", 1, c_st}, {1e9, 0, 0, 0}};

/* slow: STAGES and BREATH, mods that take bars. C minor, 80 BPM */
static void slow(void)
{
    static const uint8_t PROG[2] = {0, 5};
    static const uint8_t V[5] = {20, 100, 55, 127, 75};
    song.g[G_BPM] = 80;
    key(0, F_MIN);
    chord(0, PROG, 2, 3, GEN_CH_STEP, CH_MIN9, 0); types(0, CH_MIN9, CH_MAJ7, 0, 0); pp(0, P_SDIV, DIV_8);
    chord(1, PROG, 2, 3, GEN_CH_HOLD, CH_DIA7, -1); types(1, CH_MIN9, CH_MAJ7, 0, 0); tx(1, TX_CH_SPREAD, 1);
    gen(2, TESS_ENG_GRIDS, 0);
    tx(2, TX_GRD_BANK, GEN_AB_DUB); tx(2, TX_GRD_DENS, 40); tx(2, TX_GRD_HAT, 60); pp(2, P_SDIV, DIV_16);
    tessera.stg_n = 5; tessera.stg_every = 2;
    for (uint32_t i = 0; i < 5u; i++) tessera.stg_val[i] = V[i];
    tessera.bre_len = 1; tessera.bre_in = 40; tessera.bre_hold = 0;
    cord(0, CS_STAGES, 0, CD_CC, 0, 100, 0); cord(1, CS_BREATH, 0, CD_CC, 1, 100, 0);   /* CC 74 of the stabs, CC 7 of the pad */
    cord_ccn[0] = 74; cord_ccn[1] = 7;
    name(0, "STAB"); name(1, "PAD"); name(2, "DRUM");
}
static const step_t2 SLOW_S[] = {{0, "STAGES", 1, 0}, {15.0, "BREATH", 2, 0}, {1e9, 0, 0, 0}};

/* midi: the MIDI effects, the routing and the setup. A minor, 112 BPM */
static void midi(void)
{
    static const uint8_t PROG[4] = {0, 5, 2, 4};
    song.g[G_BPM] = 112;
    key(9, F_MIN);
    gen(0, TESS_ENG_GRIDS, 0);
    tx(0, TX_GRD_BANK, GEN_AB_ELECTRO); tx(0, TX_GRD_DENS, 55); tx(0, TX_GRD_HAT, 85); pp(0, P_SDIV, DIV_16);
    chord(1, PROG, 4, 2, GEN_CH_HOLD, CH_DIA7, 0); pp(1, P_VOICE, V_POLY);
    gen(2, TESS_ENG_AWAKE, 5);
    pp(2, P_SDIV, DIV_16); pp(2, P_QUANT, F_CHORD_Q); tx(2, TX_TW_DROP, 68);
    gen(3, TESS_ENG_EUCLID, 1);
    tx(3, TX_EUC_STEPS, 16); tx(3, TX_EUC_PULSES, 7); pp(3, P_SDIV, DIV_16); tx(3, TX_TW_FOLLOW, 2); pp(3, P_VOICE, V_MONO); tx(3, TX_MIDI_TR, -12);
    pp(2, P_MECHO, 4); pp(2, P_METIME, 4); pp(2, P_MEFADE, 30);
    pp(1, P_MSTRUM, 45); pp(1, P_MHUMAN, 25);
    pp(2, P_MVMIN, 45); pp(2, P_MVMAX, 110); pp(2, P_MDBL, 12); pp(2, P_MDVEL, 60); pp(2, P_MRLO, 48); pp(2, P_MRHI, 84);
    pp(1, P_MNUDGE, 8); tx(1, TX_CH_RR, 1); tx(1, TX_CH_RRN, 4);
    tx(2, TX_PC_STEPS, 3); tx(2, TX_PC_EVERY, 7);
    for (uint32_t i = 0; i < 4u; i++) tessera.pcs[2].prog[i] = (uint8_t[]){5, 18, 33, 47}[i];
    pp(2, P_LCC, 74); pp(2, P_LDEPTH, 40); pp(2, P_LBASE, 70);
    tx(1, TX_RT_SPLO, 36); tx(1, TX_RT_SPHI, 55); tx(1, TX_RT_SPCH, 9);
    name(0, "DRUM"); name(1, "KEYS"); name(2, "LEAD"); name(3, "BASS");
}
#define MP(k) ((k) * 2.7)
static const step_t2 MIDI_S[] = {
    {MP(0), "ECHO", 3, 0}, {MP(1), "FEEL", 2, 0}, {MP(2), "VELOCITY", 3, 0}, {MP(3), "PITCH", 3, 0}, {MP(4), "NUDGE", 2, 0},
    {MP(5), "CHANNELS", 2, 0}, {MP(6), "ROUTE", 2, 0}, {MP(7), "PC SEQ", 3, 0}, {MP(8), "LFO CC", 3, 0},
#define W(k) (32.0 + (k))                                     /* (a second each: the film's wall of pages) */
    {W(0), "DEVICES", 1, 0}, {W(1), "MIDI OUT", 1, 0}, {W(2), "MIDI IN", 1, 0}, {W(3), "CLOCK", 1, 0}, {W(4), "AUDIO CLK", 1, 0},
    {W(5), "THRU", 1, 0}, {W(6), "KEY TRNS", 1, 0}, {W(7), "MONITOR", 1, 0}, {W(8), "LOOPBACK", 1, 0}, {W(9), "CROW", 1, 0},
    {W(10), "CROW IN", 1, 0}, {W(11), "CROW II", 1, 0}, {W(12), "TUNER", 1, 0}, {W(13), "PROGRAM", 3, 0}, {W(14), "MODULAR", 3, 0}, {1e9, 0, 0, 0}};

/* form: the rig's piece: ENTRIES' grid, MOVES, MAP and LANDSCAPE's boat */
static void mapped(void);
static void form(void)
{
    mapped();
    tx(0, TX_FC_REP1, 1);
    for (uint32_t k = 0; k < 8u; k++) for (uint32_t l = 0; l < 3u; l++) tx(k, TX_ET_CELLA + l, 0);
    tx(0, TX_MV_AMOUNT, 60); tx(0, TX_MV_STYLE, 0);
}
static void f_g(uint32_t tr, uint32_t l, int32_t v) { track_select(tr); tx(tr, TX_ET_CELLA + l, v); ui.force = 1; }
static void f_1(void) { f_g(0, 0, 1); }
static void f_2(void) { f_g(0, 1, 2); }
static void f_3(void) { f_g(0, 2, 1); }
static void f_4(void) { f_g(1, 0, 1); }
static void f_5(void) { f_g(1, 1, 2); }
static void f_6(void) { f_g(1, 2, 1); }
static void f_7(void) { f_g(2, 2, 2); }
static void f_8(void) { f_g(4, 2, 3); }
/* moves: the same piece in 8-bar phrases, the take filmed from B */
static void moves(void) { mapped(); tx(0, TX_FC_PHRASE, 1); tx(0, TX_FC_REP1, 1); tx(0, TX_MV_AMOUNT, 90); tx(0, TX_MV_STYLE, 0);
    for (uint32_t k = 0; k < 8u; k++) for (uint32_t l = 0; l < 3u; l++) tx(k, TX_ET_CELLA + l, 1); }
static void f_b(void) { mv_let = 1; ui.force = 1; }
static void f_draw(void) { entries_moves_draw(); ui.force = 1; }
static void f_cur(void) { knob(EN_K1, 1); }
static void f_mos(void) { ink("MOSAIC"); }
static void f_tap(void) { entries_bar_toggle(1, 3, 2); entries_bar_toggle(1, 3, 3); ui.force = 1; }   /* (by hand: T4 out in bars 3 and 4) */
static const step_t2 MOVES_S[] = {{0, "MOVES", 1, f_b}, {17.5, 0, 0, f_draw}, {24.0, 0, 0, f_tap}, {1e9, 0, 0, 0}};
static const step_t2 FORM_S[] = {
    {0, "ENTRIES", 1, 0}, {1.5, 0, 0, f_1}, {2.2, 0, 0, f_2}, {2.9, 0, 0, f_3}, {4.0, 0, 0, f_4}, {4.7, 0, 0, f_5}, {5.4, 0, 0, f_6}, {6.6, 0, 0, f_7},
    {7.6, 0, 0, f_8}, {14.0, "MAP", 1, 0}, {20.0, 0, 0, f_cur}, {20.6, 0, 0, f_cur},
    {21.2, 0, 0, f_cur}, {21.8, 0, 0, f_cur}, {22.4, 0, 0, f_cur}, {23.0, 0, 0, f_cur}, {26.0, "LANDSCAPE", 1, f_mos}, {1e9, 0, 0, 0}};

/* the Map's edits, at the times the film's pointer makes them */
#define CELL(nm, tr, x, v) static void nm(void) { tx(tr, x, v); }
CELL(b1o, 0, TX_ET_CELLB, 2) CELL(b2o, 1, TX_ET_CELLB, 2)
CELL(b7o, 6, TX_ET_CELLB, 2) CELL(c3o, 2, TX_ET_CELLC, 2)
CELL(c5o, 4, TX_ET_CELLC, 2) CELL(c5f, 4, TX_ET_CELLC, 3)
CELL(c4i, 3, TX_ET_CELLC, 1) CELL(c4o, 3, TX_ET_CELLC, 2) 
CELL(shape, 0, TX_PL_SHAPE, 9) CELL(u3, 0, TX_PL_USER3, 88) CELL(u5, 0, TX_PL_USER5, 35)
static const step_t2 MAP_S[] = {                             /* (the same times as the clicks on the filmed editor) */
    {0, "ALL", 1, 0}, {5.0, 0, 0, b1o}, {7.2, 0, 0, b2o}, {9.4, 0, 0, b7o}, {26.4, 0, 0, c3o}, {28.0, 0, 0, c5o}, {28.5, 0, 0, c5f},
    {30.0, 0, 0, c4o}, {31.4, 0, 0, c4i}, {35.2, 0, 0, shape}, {39.0, 0, 0, u3}, {42.0, 0, 0, u5}, {1e9, 0, 0, 0}};
static void mapped(void)
{
    static const int8_t ROLE[8] = {ET_RHYTHM, ET_BASS, ET_HARMONY, ET_MELODY, ET_HARMONY, ET_MELODY, ET_RHYTHM, ET_ANCHOR};
    rig();
    tx(0, TX_FC_FORM, 2); tx(0, TX_FC_PHRASE, 0); tx(0, TX_FC_WANDER, 0);   /* ABAC, 4-bar phrases (8 s) */
    tx(0, TX_FC_REP1, 2); tx(0, TX_FC_REP2, 1); tx(0, TX_FC_REP3, 1); tx(0, TX_FC_REP4, 1);
    tx(0, TX_ET_AMOUNT, 0); tx(0, TX_ET_STYLE, 0);
    tx(0, TX_PL_LENGTH, 2); tx(0, TX_PL_SHAPE, 0); tx(0, TX_PL_END, 1);     /* 2 minutes, LOOP */
    for (uint32_t k = 0; k < 8u; k++) for (uint32_t l = 0; l < 3u; l++) tx(k, TX_ET_CELLA + l, 1);   /* every track IN */
    for (uint32_t k = 0; k < 8u; k++) tx(k, TX_ET_ROLE, ROLE[k]), tx(k, TX_FM_CONTRAST, 0), tx(k, TX_FC_FOLLOW, 1);
}

static void page(const char *p, int track)
{
    if (track > 0) track_select((uint32_t)track - 1u);
    tm_all = 0;
    if (!strncmp(p, "HOME", 4) || !strcmp(p, "ALL")) { go_home(); tm_all = !strcmp(p, "ALL"); }
    else if (!strcmp(p, "GEN")) { ui.home = 0; ui.page = (uint8_t)tm_gen_page(); page_entered(); }
    else {
        uint32_t i;
        for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, p); i++) ;
        if (i >= NPAGES) { fprintf(stderr, "no page %s:", p); for (i = 0; i < NPAGES; i++) fprintf(stderr, " %s", PAGES[i].title); exit(2); }
        ui.home = 0; ui.page = (uint8_t)i; page_entered();
    }
    ui.force = 1;
}

static void midi_log(void)
{
    for (; mo_r != mo_w; mo_r++) {
        uint32_t e = midi_out_q[mo_r % MQ], st = e >> 8 & 0xFFu, n = e >> 16 & 0x7Fu, v = e >> 24;
        if ((st & 0xF0u) == 0xB0u && (n == 7u || n == 74u)) fprintf(fl, "%.5f,cc,%u,%u,%u\n", now_s, (st & 15u) + 1u, n, v);
        if ((st & 0xE0u) == 0x80u) fprintf(fl, "%.5f,%s,%u,%u,%u\n", now_s, (st & 0xF0u) == 0x90u && v ? "on" : "off", (st & 15u) + 1u, n, v);
    }
}
static void crow_log(void)
{
    static char ln[300];
    static uint32_t n;
    uint8_t b[64];
    uint32_t k;
    while ((k = crow_take(b, sizeof b)) != 0)
        for (uint32_t i = 0; i < k; i++) {
            if (b[i] != '\n') { if (n + 1u < sizeof ln) ln[n++] = (char)b[i]; continue; }
            ln[n] = 0; n = 0;
            fprintf(fl, "%.5f,crow,\"%s\"\n", now_s, ln);
        }
}
static void map_log(void)
{
    static tess_map_t m;
    static char was[2000];
    char s[2000];
    int n;
    tessera_map(&m);
    n = snprintf(s, sizeof s, "%u,%d,", (unsigned)m.n, song.playing ? (int)m.now : -1);
    for (uint32_t i = 0; i < m.n; i++) s[n++] = (char)('A' + (m.let[i] & 3u) + ((m.let[i] & 128u) ? 32 : 0));
    s[n++] = ',';
    for (uint32_t i = 0; i < m.n; i++) n += snprintf(s + n, sizeof s - (size_t)n, "%02x", (unsigned)m.out[i]);
    s[n++] = ',';
    for (uint32_t i = 0; i < m.n; i++) n += snprintf(s + n, sizeof s - (size_t)n, "%02x", (unsigned)(m.en[i] >> 1));
    s[n] = 0;
    if (strcmp(s, was)) { fprintf(fl, "%.5f,map,%s\n", now_s, s); strcpy(was, s); }
}

int main(int argc, char **argv)
{
    static uint8_t rgb[240u * 240u * 3u];
    static int32_t o[2u * CTL];
    char path[600];
    const step_t2 *st;
    uint32_t secs, f, si = 0, ms0, fr = 0;
    double gate_next = 48.0, gate_at = 0;
    uint32_t rnd = 12345, gate = 0;
    FILE *v;
    if (argc < 3) { fprintf(stderr, "tm_film SCENE OUTDIR\n"); return 2; }
    mkdir(argv[2], 0755);
    snprintf(path, sizeof path, "%s/log.csv", argv[2]); fl = fopen(path, "w");
    snprintf(path, sizeof path, "%s/frames.rgb", argv[2]); v = fopen(path, "wb");
    if (!fl || !v) return 1;
    ui_power_on();
    for (uint32_t i = 0; i < NPALETTES; i++) if (str_eq(UI_PALETTES[i].name, argc > 3 ? argv[3] : "YELLOW")) { settings.palette = (uint8_t)i; palette_set(i); }
    usb.config = 1; settings_midi_out = MIDI_OUT_ALL; uh_crow = 1;
    if (!strcmp(argv[1], "rig")) rig(), st = RIG, secs = 100;
    else if (!strcmp(argv[1], "short")) rig(), st = SHORT, secs = 50;
    else if (!strcmp(argv[1], "modular")) modular(), st = MODULAR, secs = 75;
    else if (!strcmp(argv[1], "drums")) drums(), st = DRUMS, secs = 60;
    else if (!strcmp(argv[1], "grow")) grow(), st = GROW_S, secs = 50;
    else if (!strcmp(argv[1], "chords")) chords(), st = CHORDS_S, secs = 50;
    else if (!strcmp(argv[1], "slow")) slow(), st = SLOW_S, secs = 50;
    else if (!strcmp(argv[1], "midi")) midi(), st = MIDI_S, secs = 60;
    else if (!strcmp(argv[1], "moves")) moves(), st = MOVES_S, secs = 40;
    else if (!strcmp(argv[1], "form")) form(), st = FORM_S, secs = 80;
    else mapped(), st = MAP_S, secs = 84;
    for (uint32_t i = 0; i < 8u; i++) frame();
    for (uint32_t b = 0; b < 64u; b++) { mix_block(o, CTL); mo_r = mo_w; crow_log(); }
    fm1_ms += 5000u; ui.msg_t = 0;
    ms0 = fm1_ms;
    transport_req = 1;
    for (f = 0; f < secs * FS; f += CTL) {
        now_s = (double)f / FS;
        while (now_s >= st[si].t) {
            if (st[si].page) page(st[si].page, st[si].track);
            if (st[si].fn) st[si].fn();
            si++;
        }
        if (!strcmp(argv[1], "modular") && now_s >= gate_next) {   /* a random voltage and its gate, as a module would give crow's inputs */
            char s[90];
            gate = !gate;
            if (gate) {                                       /* (the voltage, then, 40 ms on, its gate) */
                rnd = rnd * 1103515245u + 12345u;
                double volts = 0.2 + (double)(rnd >> 16 & 1023u) / 1023.0 * 1.6;
                int n12 = (int)(volts * 12.0 + 0.5);
                snprintf(s, sizeof s, "^^scale(1,{index=%d,octave=%d,note=%d,volts=%.4f})\n\r", n12 % 12, n12 / 12, n12 % 12, n12 / 12.0);
                crow_in((const uint8_t *)s, (uint32_t)strlen(s));
                fprintf(fl, "%.5f,in,%.3f\n", now_s, volts);
                gate_at = now_s + 0.04;
            } else crow_in((const uint8_t *)"^^change(2,0)\n\r", 15);
            gate_next += gate ? 0.2 : (60.0 / 84.0) * ((rnd >> 27 & 3u) ? 1.0 : 1.5) - 0.2;
        }
        if (gate_at > 0 && now_s >= gate_at) gate_at = 0, crow_in((const uint8_t *)"^^change(2,1)\n\r", 15);
        mix_block(o, CTL);
        midi_log();
        crow_log();
        if (f >= fr * 1470u) {
            fm1_ms = ms0 + f / (FS / 1000u);
            host_ticks = fm1_ms * 1000u;
            ui_input(); ui_draw();
            for (uint32_t i = 0; i < 240u * 240u; i++) {
                uint16_t c = (uint16_t)((host_screen[i] >> 8) | (host_screen[i] << 8));
                rgb[3u * i] = (uint8_t)((c >> 11) * 255u / 31u);
                rgb[3u * i + 1u] = (uint8_t)(((c >> 5) & 63u) * 255u / 63u);
                rgb[3u * i + 2u] = (uint8_t)((c & 31u) * 255u / 31u);
            }
            fwrite(rgb, 1, sizeof rgb, v);
            if (!strcmp(argv[1], "map")) map_log();
            for (uint32_t k = 0; k < 2u; k++) {
                const cord_t *c = cord_get(k);
                if (c && c->dst) fprintf(fl, "%.5f,mod,%u,%d\n", now_s, (unsigned)k + 1u, (int)(cord_share(c) * 100 / 32767) + c->offset);
            }
            fr++;
        }
    }
    fclose(v); fclose(fl);
    fprintf(stderr, "tm_film %s: %u s, %u frames\n", argv[1], secs, fr);
    return 0;
}
