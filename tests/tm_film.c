/* SPDX-License-Identifier: GPL-3.0-only */
/* The Tessera MIDI 1.0 video's takes: the firmware (built as Tessera MIDI) plays a piece set up here, its pages turned
 * on a script, and everything it does is written down for tools/tm_film.py:
 *   build/host/tm_film SCENE OUTDIR
 *     SCENE   rig     the piece for a synth, a drum machine and DIN gear (8 tracks)
 *             modular crow's outputs and inputs, Just Friends and W/ over ii, mods onto them
 *             map     the rig's piece under a FORM, composed as it plays (the web editor's Map tab's settings, set at the
 *                     times the film clicks them)
 *     OUTDIR/frames.rgb  240 x 240 RGB24 a frame, 30 a second (44100 / 1470)
 *     OUTDIR/log.csv     secs,on|off,channel,note,velocity   each MIDI note out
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
    if (argc < 3) { fprintf(stderr, "tm_film rig|modular|map OUTDIR\n"); return 2; }
    mkdir(argv[2], 0755);
    snprintf(path, sizeof path, "%s/log.csv", argv[2]); fl = fopen(path, "w");
    snprintf(path, sizeof path, "%s/frames.rgb", argv[2]); v = fopen(path, "wb");
    if (!fl || !v) return 1;
    ui_power_on();
    for (uint32_t i = 0; i < NPALETTES; i++) if (str_eq(UI_PALETTES[i].name, argc > 3 ? argv[3] : "YELLOW")) { settings.palette = (uint8_t)i; palette_set(i); }
    usb.config = 1; settings_midi_out = MIDI_OUT_ALL; uh_crow = 1;
    if (!strcmp(argv[1], "rig")) rig(), st = RIG, secs = 100;
    else if (!strcmp(argv[1], "modular")) modular(), st = MODULAR, secs = 75;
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
