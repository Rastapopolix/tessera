/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's drum lanes (B4, drum_lanes.c, midi_out.c): a drum track's 8 lanes, each its own NOTE, CH, LEN, DIV,
 * EUCL / ROT, CHANCE, RATCH, COND and NUDGE; all 0, the grid as ever. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <stdlib.h>

/* the project now, into proj_wire_u, and read back as a load (was generate.c's gen_pack_now / gen_load: Tessera MIDI
 * has no GENERATE) */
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

#if !TESSERA_MIDI_ONLY
#error "tm_drums_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* MIDI OUT as the USB side takes it, each event with the block it went out in */
#define LOG_MAX 8192u
static uint32_t lg[LOG_MAX], lt[LOG_MAX], ln, nblk, t0;   /* (t0: the block PLAY went in) */
static int32_t blk_out[2u * CTL];
static void drain(void) { for (; mo_r != mo_w; mo_r++) if (ln < LOG_MAX) lt[ln] = nblk, lg[ln++] = midi_out_q[mo_r % MQ]; }
static void blocks(uint32_t n) { while (n--) { mix_block(blk_out, CTL); nblk++; drain(); } }
static uint32_t st(uint32_t i) { return lg[i] >> 8 & 0xFFu; }
static uint32_t d1(uint32_t i) { return lg[i] >> 16 & 0x7Fu; }
static uint32_t d2(uint32_t i) { return lg[i] >> 24; }
static int is_on(uint32_t i) { return (st(i) & 0xF0u) == 0x90u && d2(i); }
static int is_off(uint32_t i) { return (st(i) & 0xF0u) == 0x80u || ((st(i) & 0xF0u) == 0x90u && !d2(i)); }
static uint32_t ons(uint32_t ch, uint32_t note)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < ln; i++) n += is_on(i) && (st(i) & 15u) == ch && d1(i) == note;
    return n;
}
static uint32_t ons_all(void) { uint32_t n = 0; for (uint32_t i = 0; i < ln; i++) n += (uint32_t)is_on(i); return n; }
static uint32_t first_on(uint32_t note)       /* the block note's first on went out in (~0u: none) */
{
    for (uint32_t i = 0; i < ln; i++) if (is_on(i) && d1(i) == note) return lt[i] - t0;
    return ~0u;
}
static int balanced(void)
{
    static uint16_t on[16][128];
    uint32_t c, k, n = 0;
    memset(on, 0, sizeof on);
    for (uint32_t i = 0; i < ln; i++) {
        if (is_on(i)) on[st(i) & 15u][d1(i)]++;
        else if (is_off(i) && on[st(i) & 15u][d1(i)]) on[st(i) & 15u][d1(i)]--;
    }
    for (c = 0; c < 16u; c++) for (k = 0; k < 128u; k++) n += on[c][k];
    return !n;
}

static const uint32_t KICK = 36, SNARE = 38, HAT = 42;   /* (lanes 0, 1, 3: eng_drum.c DRUM_LANE_NOTE) */
static void lanes_off(void) { memset(tessera.dl, 0, sizeof tessera.dl); memset(tessera.dl_sel, 0, sizeof tessera.dl_sel); }
/* track 0 a drum track: 16 steps of 1/16, lane l hitting at the steps of mask */
static void setup(void)
{
    track_t *t = &trk[0];
    t->eng_req = ENGI_DRUM;
    tessera.mode[0] = TESS_ENG_OFF;
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = 16; t->p[P_SDIV] = 2; t->p[P_SSWING] = 0;
    song.g[G_BPM] = 120; song.g[G_SWING] = 0; song.g[G_ROUTE] = 0;
    usb.config = 1; settings_midi_out = MIDI_OUT_ALL;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    memset(tessera.midi_dmap, 0, sizeof tessera.midi_dmap);
    lanes_off();
}
static void hits(uint32_t l, uint32_t mask)
{
    for (uint32_t i = 0; i < 16u; i++)
        if (mask >> i & 1u) {
            step_t *s = &trk[0].step[i];
            s->time = ST_NOTE;
            s->hit |= (uint8_t)(1u << l);
        }
}
/* PLAY for `steps` of the track's steps (all of the last one's ratchets but none of the next), then STOP */
static void play(uint32_t steps)
{
    uint32_t step = 44100u * 15u / 120u;             /* (a 1/16 at 120 BPM, samples) */
    blocks(64);
    mo_r = mo_w = 0; mo_blk = 0; ln = 0;
    t0 = nblk;
    transport_req = 1;
    blocks((steps * step - step / 8u) / CTL);
    transport_req = 2;
    blocks(16);
    stop_transport();
    blocks(64);
    if (getenv("DT_LOG")) {
        for (uint32_t i = 0; i < ln; i++) if (is_on(i)) printf(" %u@%u", d1(i), lt[i]);
        printf("\n");
    }
}

static void off_position(void)
{
    setup();
    hits(0, 0x1111u); hits(3, 0xFFFFu);
    play(16);
    CHECK(ons(0, KICK) == 4u && ons(0, HAT) == 16u && ons_all() == 20u && balanced(),
          "all lanes 0: the grid as ever (4 kicks, 16 hats: %u, %u of %u)", ons(0, KICK), ons(0, HAT), ons_all());
    play(32);
    CHECK(ons(0, KICK) == 8u, "  two passes: 8 kicks (%u)", ons(0, KICK));
}

static void note_ch(void)
{
    setup();
    hits(0, 0x1111u); hits(3, 0x5555u);
    tessera.dl[0][0].note = 40;                        /* the kick as 40 */
    tessera.dl[0][3].ch = 10;                          /* the hats on channel 10 */
    play(16);
    CHECK(ons(0, 40) == 4u && ons(0, KICK) == 0u && ons(9, HAT) == 8u && ons(0, HAT) == 0u && balanced(),
          "NOTE 40: the kick as 40; CH 10: the hats on 10 (%u, %u)", ons(0, 40), ons(9, HAT));
    tessera.midi_dmap[0] = TESS_DM_ROW;                /* (NOTE over the DRUM MAP; AUTO lanes follow it) */
    play(16);
    CHECK(ons(0, 40) == 4u && ons(9, 36u + 8u) == 8u && balanced(), "DRUM MAP ROW: NOTE stays 40, the hat AUTO as ROW's %u",
          36u + 8u);
    tessera.midi_dmap[0] = TESS_DM_GM;
    {   /* NOTE changed while a note sounds: its off still the one it went out as */
        track_t *t = &trk[0];
        mo_r = mo_w = 0; mo_blk = 0; ln = 0;
        midi_out_note(t, KICK, 100);
        tessera.dl[0][0].note = 50;
        midi_out_note(t, KICK, 0);
        blocks(64);
        CHECK(ons(0, 40) == 1u && balanced(), "NOTE turned while it sounds: its off goes to 40");
    }
}

static void length_div(void)
{
    setup();
    hits(0, 0x0001u);
    tessera.dl[0][0].len = 3;                          /* 1 hit in 3 steps over 16: steps 0 3 6 9 12 15 */
    play(16);
    CHECK(ons(0, KICK) == 6u && balanced(), "LEN 3 against 16: 6 kicks a bar (%u)", ons(0, KICK));
    setup();
    hits(3, 0xFFFFu);
    tessera.dl[0][3].div = 1u + 3u;                    /* 1/32 (N_DIV 3) */
    play(16);
    CHECK(ons(0, HAT) == 32u && balanced(), "DIV 1/32 on a 1/16 track: 32 hats a bar (%u)", ons(0, HAT));
    setup();
    hits(3, 0xFFFFu);
    tessera.dl[0][3].div = 1u + 1u;                    /* 1/8 */
    tessera.dl[0][3].len = 4;
    play(16);
    CHECK(ons(0, HAT) == 8u && balanced(), "DIV 1/8 LEN 4: 8 hats a bar (%u)", ons(0, HAT));
}

static void euclid(void)
{
    setup();                                           /* the grid empty for the snare: EUCL plays anyway */
    tessera.dl[0][1].len = 8; tessera.dl[0][1].eucl = 3;
    play(16);
    CHECK(ons(0, SNARE) == 6u && balanced(), "EUCL 3 over LEN 8: 6 snares in 16 steps (%u)", ons(0, SNARE));
    tessera.dl[0][1].eucl = 0;
    hits(1, 0x0101u);
    play(16);
    CHECK(ons(0, SNARE) == 2u, "EUCL back to 0: the grid's 2 snares, kept (%u)", ons(0, SNARE));
    tessera.dl[0][1].eucl = 8;
    play(16);
    CHECK(ons(0, SNARE) == 16u, "EUCL 8 of 8: every step (%u)", ons(0, SNARE));
    {
        uint32_t a, b;
        tessera.dl[0][1].eucl = 1; tessera.dl[0][1].rot = 0;
        play(8); a = first_on(SNARE);
        tessera.dl[0][1].rot = 1;
        play(8); b = first_on(SNARE);
        CHECK(a != ~0u && b != ~0u && a > b && (a - b) * CTL > 5000u && (a - b) * CTL < 6000u,
              "ROT 1 turns the rhythm a step, as EUCLID's ROT (block %u -> %u)", a, b);
    }
}

static void chance_ratch_cond(void)
{
    setup();
    hits(0, 0x1111u); hits(3, 0xFFFFu);
    tessera.dl[0][0].skip = 100;                       /* CHANCE 0 */
    play(16);
    CHECK(ons(0, KICK) == 0u && ons(0, HAT) == 16u, "CHANCE 0: no kick, the hats as ever (%u, %u)", ons(0, KICK), ons(0, HAT));
    tessera.dl[0][0].skip = 50;
    play(64);
    CHECK(ons(0, KICK) > 3u && ons(0, KICK) < 13u, "CHANCE 50: about half the kicks (%u of 16)", ons(0, KICK));
    tessera.dl[0][0].skip = 0;
    tessera.dl[0][0].ratch = 4;                        /* x4 on the kick only */
    play(16);
    CHECK(ons(0, KICK) == 16u && ons(0, HAT) == 16u && balanced(), "RATCH x4: 16 kicks, the hats once (%u, %u)",
          ons(0, KICK), ons(0, HAT));
    tessera.dl[0][0].ratch = 0;
    tessera.dl[0][0].cond = SC_1_2;                    /* every other pass */
    play(32);
    CHECK(ons(0, KICK) == 4u, "COND 1:2 over two passes: 4 kicks (%u)", ons(0, KICK));
    tessera.dl[0][0].cond = SC_1_2;                    /* a FREE lane: its own passes (LEN 4: 4 a bar) */
    tessera.dl[0][0].len = 4;
    play(16);
    CHECK(ons(0, KICK) == 2u, "COND 1:2 on LEN 4: every other of its 4 passes (%u)", ons(0, KICK));
    lanes_off();
    trk[0].step[4].probability = 101;                  /* (a step's own CHANCE 0 holds on a FREE lane) */
    tessera.dl[0][0].ratch = 1;
    play(16);
    CHECK(ons(0, KICK) == 3u, "the step's CHANCE 0 on a FREE lane: 3 kicks (%u)", ons(0, KICK));
    trk[0].step[4].probability = 0;
}

static void nudge(void)
{
    uint32_t k, h;
    setup();
    hits(0, 0x0001u); hits(3, 0x0001u);
    tessera.dl[0][3].nudge = 10;                       /* the hat 10 ms late */
    play(2);
    k = first_on(KICK); h = first_on(HAT);
    CHECK(k != ~0u && h != ~0u && (h - k) * CTL >= 400u && (h - k) * CTL <= 480u && balanced(),
          "NUDGE +10 ms: the hat %u samples after the kick", (h - k) * CTL);
    tessera.dl[0][3].nudge = -10;                      /* early: the kick waits instead */
    play(2);
    k = first_on(KICK); h = first_on(HAT);
    CHECK(k != ~0u && h != ~0u && (k - h) * CTL >= 400u && (k - h) * CTL <= 480u && balanced(),
          "NUDGE -10 ms: the kick %u samples after the hat", (k - h) * CTL);
    tessera.dl[0][3].len = 4;                          /* a FREE lane early: as early */
    play(2);
    k = first_on(KICK); h = first_on(HAT);
    CHECK(k != ~0u && h != ~0u && (k - h) * CTL >= 400u && (k - h) * CTL <= 480u && balanced(),
          "  on a lane with its own LEN: the kick %u samples after the hat", (k - h) * CTL);
    tessera.dl[0][3].len = 0; tessera.dl[0][3].div = 1u + 2u;
    play(2);
    k = first_on(KICK); h = first_on(HAT);
    CHECK(k != ~0u && h != ~0u && (k - h) * CTL >= 400u && (k - h) * CTL <= 480u && balanced(),
          "  .. its own DIV: the kick %u samples after the hat", (k - h) * CTL);
    {   /* the step's NUDGE early (a quarter of a step): a FREE lane's hit as early as the grid's */
        static const uint8_t LEN[3] = {8, 0, 0}, DIV[3] = {0, 1u + 2u, 0}, RAT[3] = {0, 0, 1};   /* (LEN 8: its step 4
                                                         * the grid's step 4) */
        static const char *const HOW[3] = {"its own LEN (8)", "its own DIV (1/16)", "its own RATCH x1"};
        uint32_t span = 44100u * 15u / 120u, i;
        for (i = 0; i < 3u; i++) {
            setup();
            hits(0, 0x0010u); hits(3, 0x0011u);
            step_set_nudge(&trk[0].step[4], -4);
            tessera.dl[0][3].len = LEN[i]; tessera.dl[0][3].div = DIV[i]; tessera.dl[0][3].ratch = RAT[i];
            play(6);
            k = first_on(KICK);
            h = ~0u;
            for (uint32_t j = 0, n = 0; j < ln; j++)       /* (the hat's second on: step 4's) */
                if (is_on(j) && d1(j) == HAT && ++n == 2u) { h = lt[j] - t0; break; }
            CHECK(k != ~0u && h != ~0u && (k > h ? k - h : h - k) * CTL <= 2u * CTL && balanced(),
                  "a step NUDGE -4 on %s: the hat with the kick, a quarter step early (%d samples apart; %u early)",
                  HOW[i], (int)(h - k) * (int)CTL, 4u * span - k * CTL);
        }
    }
}

static void params(void)
{
    setup();
    tessera.dl_sel[0] = 3;
    tessera_param_set(0, TX_DL_NOTE, 44); tessera_param_set(0, TX_DL_CHANCE, 70); tessera_param_set(0, TX_DL_NUDGE, -99);
    tessera_param_set(0, TX_DL_COND, 99); tessera_param_set(0, TX_DL_DIV, 3);
    CHECK(tessera.dl[0][3].note == 44u && tessera.dl[0][3].skip == 30u && tessera.dl[0][3].nudge == -TESS_DL_MS &&
          tessera.dl[0][3].cond == SC_COUNT - 1u && tessera.dl[0][3].div == 3u && !tessera.dl[0][0].note,
          "the lane picked: NOTE 44, CHANCE 70, NUDGE clamped, COND clamped, DIV");
    CHECK(tessera_param_get(0, TX_DL_CHANCE) == 70 && tessera_param_get(0, TX_DL_NUDGE) == -TESS_DL_MS &&
          pid_get(PID_TESS(TX_DL_NOTE), 0) == 44, "read back, through the parameter ids too");
    tessera.dl_sel[0] = 0;
    CHECK(tessera_param_get(0, TX_DL_CHANCE) == 100 && tessera_param_get(0, TX_DL_NOTE) == 0, "lane 0: CHANCE 100, NOTE AUTO");
    for (uint32_t x = TX_DL_NOTE; x <= TX_DL_NUDGE; x++) {
        const pid_entry_t *e = pid_find(PID_TESS(x));
        CHECK(e && pid_desc(PID_TESS(x), 0) && pid_help(e)[0], "id 0x%03x: %s", PID_TESS(x), e ? e->name : "?");
    }
    lanes_off();
}

/* the screen as DT_PPM/<name>.ppm (DT_PPM unset: nothing) */
static void shot(const char *name)
{
    const char *dir = getenv("DT_PPM");
    char path[256];
    FILE *f;
    uint32_t i;
    if (!dir) return;
    ui.force = 1;
    for (i = 0; i < 80u; i++) frame();                  /* (the message gone) */
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        fputc((c >> 11) * 255 / 31, f), fputc(((c >> 5) & 63) * 255 / 63, f), fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}

/* SEQ > LANE, LANE+: on a drum track only; a black key picks the lane; the knobs edit it; OCT- held: COND, NUDGE */
/* lanes on an ATLAS track that is not a drum track (T5, the user's EP-40 on tracks 5..8, 2026-12-01): each part on its
 * lane's channel (kick 5, snare 6, hat 7, the fourth part 8), its NOTE; the lane pages show; MODE OFF: neither */
static void atlas_lanes(void)
{
    track_t *t = &trk[4];
    uint32_t i, seen = 0, other = 0, k5, s6, h7, f8;
    setup();
    memset(t->step, 0, sizeof t->step);
    t->eng_req = ENGI_FM6;
    t->p[P_SLEN] = 16; t->p[P_SDIV] = 2;
    tessera_param_set(4, TX_MODE, TESS_ENG_GRIDS);
    tessera.midi_ch[4] = 5;                             /* (the track's own channel: 5) */
    tessera.dl[4][0].ch = 5; tessera.dl[4][1].ch = 6; tessera.dl[4][3].ch = 7; tessera.dl[4][5].ch = 8;
    tessera.dl[4][5].note = 50;                         /* (the fourth part, a tom, as 50) */
    play(64);
    k5 = ons(4, KICK); s6 = ons(5, SNARE); h7 = ons(6, HAT); f8 = ons(7, 50);
    for (i = 0; i < ln; i++)
        if (is_on(i) && (((st(i) & 15u) != 4u && d1(i) == KICK) || ((st(i) & 15u) != 5u && d1(i) == SNARE) ||
                         ((st(i) & 15u) != 6u && d1(i) == HAT) || d1(i) == 45u)) other++;
    CHECK(k5 && s6 && h7 && !other && balanced(),
          "ATLAS on T5 (not a drum track): kick on 5, snare on 6, hats on 7, tom as 50 on 8 (%u %u %u %u; elsewhere %u)",
          k5, s6, h7, f8, other);
    song.sel = 4;
    for (i = 0; i < NPAGES; i++) seen += dl_page(&PAGES[i]) && page_visible(i);
    CHECK(seen == 2u, "  T5 ATLAS: LANE and LANE+ show (%u)", seen);
    {   /* a black key on LANE says which ATLAS part plays that lane (Theo 2026-12-04: the fourth part on a Rytm) */
        uint32_t bk[NLANE], k;
        for (k = 0; k < 27u; k++) if (key_black(k) && key_place(k) < NLANE) bk[key_place(k)] = k;
        tessera.grids[4].bank = GEN_AB_ALL; tessera.grids[4].part4 = 0; tessera.grids[4].toms = 50;
        dl_keys(1u << bk[5]);
        CHECK(!strcmp(ui.msg, "TOM: ATLAS P4") && tessera.dl_sel[4] == 5u, "  LANE TOM on ATLAS: \"%s\"", ui.msg);
        dl_keys(1u << bk[0]);
        CHECK(!strcmp(ui.msg, "KICK: ATLAS KICK"), "  LANE KICK: \"%s\"", ui.msg);
        dl_keys(1u << bk[2]);
        CHECK(!strcmp(ui.msg, "CLAP: NOT ATLAS'S"), "  LANE CLAP, no part on it: \"%s\"", ui.msg);
        tessera.grids[4].bank = GEN_AB_REGGAE;      /* (REGGAE's snare a rim) */
        dl_keys(1u << bk[6]);
        CHECK(!strcmp(ui.msg, "RIM: ATLAS SNARE"), "  REGGAE: LANE RIM is the snare: \"%s\"", ui.msg);
        tessera.grids[4].part4 = 3; tessera.grids[4].toms = 0;   /* (the fourth on the rim too, TOMS 0) */
        dl_keys(1u << bk[6]);
        CHECK(!strcmp(ui.msg, "RIM: ATLAS SNARE+P4 OFF"), "  the snare and the fourth on RIM, TOMS 0: \"%s\"", ui.msg);
        CHECK(tessera_grids_lane_parts(4, 1) == 0u && tessera_grids_lane_parts(0, 0) == 0u,
              "  REGGAE: nothing on SNARE; a track not ATLAS: none");
        tessera.grids[4].bank = GEN_AB_ALL; tessera.grids[4].part4 = 0;
        tessera.dl_sel[4] = 0;
    }
    tessera_param_set(4, TX_MODE, TESS_ENG_OFF);
    for (i = 0, seen = 0; i < NPAGES; i++) seen += dl_page(&PAGES[i]) && page_visible(i);
    CHECK(!seen && dl_lane(t, 4, KICK) == TESS_DL_N, "  T5 MODE OFF: no lane pages, its lanes do nothing");
    song.sel = 0;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    lanes_off();
}

/* EUCL lanes on an ATLAS track (drum_lanes.c dl_gen, Theo 2026-12-09): a lane with EUCL plays its hits on ATLAS's
 * steps on top of the groove (its NOTE, CH; 96 at HUMAN 0); LEN alone plays nothing there (no grid); another
 * generator: none */
static uint32_t ons_note(uint32_t note, uint32_t *vel)
{
    uint32_t i, n = 0;
    for (i = 0; i < ln; i++)
        if (is_on(i) && d1(i) == note) n++, *vel = d2(i);
    return n;
}
static void atlas_euclid(void)
{
    track_t *t = &trk[4];
    uint32_t cb, rs, k, v = 0, v2 = 0;
    const uint32_t CB = 56, RS = 37;                    /* (lanes 7, 6: eng_drum.c DRUM_LANE_NOTE) */
    setup();
    memset(t->step, 0, sizeof t->step);
    t->eng_req = ENGI_FM6;
    t->p[P_SLEN] = 16; t->p[P_SDIV] = 2;
    tessera_param_set(4, TX_MODE, TESS_ENG_GRIDS);
    tessera.evolve[4].human = 0;
    tessera.midi_ch[4] = 5;
    play(16);
    CHECK(!ons_note(CB, &v) && ons(4, KICK), "ATLAS on T5, no lane set: no bell, its kick (%u)", ons(4, KICK));
    tessera.dl[4][7].eucl = 5;                          /* (LEN 0: the track's 16) */
    tessera.dl[4][6].len = 3;                           /* (LEN alone: a grid's lane, none on ATLAS) */
    play(16);
    cb = ons_note(CB, &v); rs = ons_note(RS, &v2); k = ons(4, KICK);
    CHECK(cb == 5u && v == 96u && !rs && k && balanced(),
          "  BELL EUCL 5: 5 bells in 16 steps at 96, on top of the kicks (%u, vel %u; kicks %u); RIM LEN 3 alone: none (%u)",
          cb, v, k, rs);
    tessera.dl[4][7].len = 8; tessera.dl[4][7].eucl = 3;
    play(16);
    CHECK(ons_note(CB, &v) == 6u, "  EUCL 3 over LEN 8: 6 bells in 16 steps (%u)", ons_note(CB, &v));
    tessera_param_set(4, TX_MODE, TESS_ENG_EUCLID);
    play(16);
    CHECK(!ons_note(CB, &v), "  T5 EUCLID (not ATLAS): its lanes play nothing");
    tessera_param_set(4, TX_MODE, TESS_ENG_OFF);
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    lanes_off();
}

/* the extra pads X1..X4: a step's plain note (a crash) caught by IN, out as NOTE on CH, its off too; the white keys on
 * LANE pick them, KNOB 1 NOTE, 2 CH, 3 IN; saved (TSP_DXTRA) */
static uint32_t white_key(uint32_t place)               /* the key (0..26) of white key place p */
{
    for (uint32_t k = 0; k < 27u; k++) if (!key_black(k) && key_place(k) == place) return k;
    return 0;
}
static void extra_pads(void)
{
    static uint8_t rec[TSP_MAX];
    step_t *s;
    uint32_t i, len;
    setup();
    hits(0, 0x0101u);                                  /* (kicks, and a crash on the first step) */
    s = &trk[0].step[0];
    s->note[0] = 49; s->n = 1;
    play(16);
    CHECK(ons(0, 49) == 1u && ons(0, KICK) == 2u, "X pads all OFF: the crash on the track's channel, as before");
    tessera.dx[0][0] = (tess_dxpad_t){49, 60, 10};     /* X1: the crash as 60 on channel 10 */
    play(16);
    CHECK(ons(9, 60) == 1u && !ons(0, 49) && ons(0, KICK) == 2u && balanced(),
          "X1 IN 49 NOTE 60 CH 10: the crash as 60 on 10, its off too; the kicks as before");
    tessera.dx[0][0].note = 0;
    play(16);
    CHECK(ons(9, 49) == 1u, "  NOTE AUTO: as IN, 49 on 10");
    tessera.dx[0][0] = (tess_dxpad_t){36, 70, 3};      /* (a lane's note: the lane keeps it) */
    play(16);
    CHECK(ons(0, KICK) == 2u && !ons(2, 70), "  IN on a lane's note (36): the lane keeps it");
    memset(tessera.dx, 0, sizeof tessera.dx);
    /* the pages: a white key picks X1..X4, LANE's KNOB 1 NOTE, 2 CH, 3 IN; LANE+ nothing */
    song.sel = 0;
    for (i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, "LANE")) { ui.home = 0; ui.page = (uint8_t)i; page_entered(); frame(); }
    fm1_in.notes |= 1u << white_key(1); host_notes |= 1u << white_key(1); frame();
    fm1_in.notes = 0; frame();
    CHECK(tessera.dl_sel[0] == TESS_DL_N + 1u, "LANE: white key 2 picks X2 (%u)", tessera.dl_sel[0]);
    turn(EN_K1, 62); turn(EN_K2, 11); turn(EN_K3, 51);
    CHECK(tessera.dx[0][1].note == 62u && tessera.dx[0][1].ch == 11u && tessera.dx[0][1].in == 51u && !tessera.dx[0][0].in &&
          !tessera.dl[0][1].note, "  KNOB 1 NOTE 62, 2 CH 11, 3 IN 51 (X2's; no lane touched)");
    help_find(2);
    CHECK(help.pid == PID_TESS(TX_DX_IN), "  KNOB 3's help: EXTRA PAD IN");
    turn(EN_K4, 3);
    CHECK(!tessera.dl[0][1].div, "  KNOB 4 nothing on an extra pad");
    fm1_in.notes |= 1u << 1; host_notes |= 1u << 1; frame();   /* (a black key: back to a lane) */
    fm1_in.notes = 0; frame();
    CHECK(tessera.dl_sel[0] < TESS_DL_N, "  a black key: a lane again (%u)", tessera.dl_sel[0]);
    len = (project_capture(&proj_scratch), proj_wire_gen++, tsp_pack(proj_wire_u.raw, &proj_scratch, 1));
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.dx, 0, sizeof tessera.dx);
    CHECK(len && tsp_valid(rec, len) && !project_restore_runtime(&proj_scratch) && (tsp_restore(rec), 1) &&
          tessera.dx[0][1].in == 51u && tessera.dx[0][1].note == 62u && tessera.dx[0][1].ch == 11u && tsp_seen.at[TSP_DXTRA],
          "saved and read back (TSP_DXTRA)");
    memset(tessera.dx, 0, sizeof tessera.dx);
    len = (project_capture(&proj_scratch), proj_wire_gen++, tsp_pack(proj_wire_u.raw, &proj_scratch, 1));
    CHECK(len && tsp_valid(proj_wire_u.raw, len) && (tsp_restore(proj_wire_u.raw), 1) && !tsp_seen.at[TSP_DXTRA],
          "  all OFF: no part");
    ui.home = 1; frame();
}

/* NEW > ROLES: PRESETS shows tracks 5..8 (the user on tm10: only 1..4 could take a role); KNOB k then sets track 4 + k;
 * creating gives T6 the DRUM engine */
static void new_roles(void)
{
    ui.home = 1; frame();
    new_open();
    frame();
    press(B_OCTUP);                                    /* KEY -> ROLES */
    CHECK(nw.on == 2 && !nw.base, "NEW: ROLES shows tracks 1..4 first");
    turn(EN_K1, 1);
    CHECK(nw.role[0] == NR_DRUMS && !nw.role[4], "  KNOB 1: T1 DRUMS");
    turn(EN_PRESET, 1);
    CHECK(nw.base == 4u, "  PRESETS right: tracks 5..8");
    turn(EN_K2, 1);
    CHECK(nw.role[5] == NR_DRUMS && !nw.role[1], "  KNOB 2: T6 DRUMS (not T2)");
    turn(EN_PRESET, -1);
    CHECK(!nw.base, "  PRESETS left: 1..4 again");
    nw.role[0] = NR_KEEP;
    press(B_OCTUP);                                    /* CREATE */
    CHECK(!nw.on && drum_track(&trk[5]), "  created: T6 is a drum track");
    ui.home = 1; frame();
}

/* DRUM HIT's KNOB 2: the 8 lanes in the grid's order (BD SD CP CH OH TM RS CB), not the kit's 16 sounds (the user on
 * tm9) */
static void hit_lanes(void)
{
    track_t *t = &trk[0];
    uint32_t l, ok = drum_sound_count(t) == NLANE, n;
    setup();
    for (l = 0; l < NLANE; l++)
        ok &= drum_sound_note(t, l) == DRUM_LANE_NOTE[l] && drum_sound_of(t, DRUM_LANE_NOTE[l]) == l &&
              !strcmp(drum_sound_name(t, l), drum_lane_name(t, l));
    CHECK(ok, "DRUM HIT: 8 sounds, each a lane, its note and name (KICK SNARE CLAP HATCL HATOP TOM RIM BELL)");
    song.sel = 0;
    ui.drum_sound = 0;
    {
        uint32_t i;
        for (i = 0; i < NPAGES; i++)
            if (str_eq(PAGES[i].title, "DRUM HIT")) { ui.home = 0; ui.page = (uint8_t)i; page_entered(); frame(); }
    }
    for (n = 0; n < NLANE + 2u; n++) {                 /* KNOB 2 right: the lanes one by one, then it stops */
        if (ui.drum_sound != (n < NLANE ? n : NLANE - 1u)) break;
        turn(EN_K2, 1);
    }
    CHECK(n == NLANE + 2u && ui.drum_sound == NLANE - 1u, "  KNOB 2 walks BD SD CP CH OH TM RS CB in order, then stays on CB");
    ui.home = 1; frame();
}

static int dt_go(const char *title)
{
    for (uint32_t i = 0; i < NPAGES; i++)
        if (str_eq(PAGES[i].title, title)) { ui.home = 0; ui.page = (uint8_t)i; page_entered(); frame(); return page_visible(i); }
    return 0;
}
static void pages(void)
{
    uint32_t i, seen = 0;
    setup();
    song.sel = 0;
    trk[0].eng_req = ENGI_FM6;
    for (i = 0; i < NPAGES; i++) seen += dl_page(&PAGES[i]) && page_visible(i);
    CHECK(!seen, "a synth track: no lane pages");
    trk[0].eng_req = ENGI_DRUM;
    for (i = 0; i < NPAGES; i++) seen += dl_page(&PAGES[i]) && page_visible(i);
    CHECK(seen == 2u, "a drum track: LANE and LANE+ (%u)", seen);
    ui.home = 1; frame();
    for (i = 0; i < 16u && !(!ui.home && dl_page(cur_page())); i++) press(B_SEQ);
    CHECK(!ui.home && str_eq(cur_page()->title, "LANE"), "SEQ tapped: LANE after DRUM HIT (%u taps)", i);
    CHECK(dt_go("LANE") && dl_page(cur_page()), "LANE shown");
    fm1_in.notes = 1u << key_at(1, 1); host_notes = fm1_in.notes; frame();   /* the second black key: the snare */
    fm1_in.notes = 0; frame();
    CHECK(ui.lane == 1u && tessera.dl_sel[0] == 1u && str_eq(cur_page()->title, "LANE"),
          "black key 2 picks the snare: %u", ui.lane);
    turn(EN_K2, 3);                                    /* CH: SAME -> 3 */
    turn(EN_K3, 5);                                    /* LEN: TRACK -> 5 */
    CHECK(tessera.dl[0][1].ch == 3u && tessera.dl[0][1].len == 5u && !tessera.dl[0][0].ch, "KNOB 2, 3: the snare's CH 3, LEN 5");
    shot("lane");
    CHECK(dt_go("LANE+"), "LANE+ shown");
    turn(EN_K1, 3);                                    /* EUCL 3 */
    turn(EN_K3, -20);                                  /* CHANCE down */
    CHECK(tessera.dl[0][1].eucl == 3u && tessera.dl[0][1].skip > 0u, "KNOB 1, 3: EUCL 3, CHANCE %u",
          100u - tessera.dl[0][1].skip);
    shot("lane_play");
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN]; host_pressed |= 1u << panel.btn[B_OCTDN]; frame();
    turn(EN_K1, 1);                                    /* COND OFF -> 1:2 */
    turn(EN_K2, 4);                                    /* NUDGE + */
    help_find(1);
    CHECK(tessera.dl[0][1].cond == SC_1_2 && tessera.dl[0][1].nudge > 0 && !tessera.dl[0][1].rot &&
          help.pid == PID_TESS(TX_DL_NUDGE), "OCT- held: KNOB 1 COND 1:2, KNOB 2 NUDGE %d ms, its help NUDGE's",
          tessera.dl[0][1].nudge);
    shot("lane_play_layer");
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]); frame(); frame();
    CHECK(!ui.home && dl_page(cur_page()) && cur_page()->id[0] == TXID_DL_EUCL, "OCT- let go after the layer: still on LANE+ (no Back)");
    help_find(0);
    CHECK(help.pid == PID_TESS(TX_DL_EUCL), "let go: KNOB 1 EUCL again");
    lanes_off();
    ui.lane = 0;
}

/* saved with the project (TSP_DLANE) and read back; all 0: no part */
static void saved(void)
{
    static uint8_t rec[TSP_MAX];
    uint32_t len;
    lanes_off();
    tessera.dl[0][3].note = 42; tessera.dl[0][3].nudge = -7; tessera.dl[7][7].eucl = 5; tessera.dl[7][7].skip = 40;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    lanes_off();
    CHECK(len && !rt_load(rec, len) && tessera.dl[0][3].note == 42u && tessera.dl[0][3].nudge == -7 &&
          tessera.dl[7][7].eucl == 5u && tessera.dl[7][7].skip == 40u && !tessera.dl[0][0].note,
          "saved and read back: T1's hat, T8's bell");
    lanes_off();
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.dl[2][1].len = 9;
    CHECK(len && !rt_load(rec, len) && !tsp_seen.at[TSP_DLANE] && !tessera.dl[2][1].len,
          "all 0: no part saved, and a record without it reads as all 0");
}

/* MIDI OUT's sheet (OCT+ held), Drums T1..T4: a note track made a drum track and back without a new song; its lane
 * pages then shown; a track whose own engine is DRUM (T4) made a note track on FM6; undone as a sound load; saved */
static void drums_switch(void)
{
    static uint8_t rec[TSP_MAX];
    char v[16];
    uint32_t k, row = 0xFFu, row4 = 0xFFu, len, seen = 0;
    setup();
    for (k = 1; k < 4u; k++) set_engine_of(&trk[k], k == 3u ? ENGI_DRUM : ENGI_FM6);
    song.sel = 0;
    undo_clear();
    CHECK(dt_go("MIDI OUT"), "MIDI OUT shown");
    page_sheet_open();
    for (k = 0; k < sr.n; k++) {
        if (!strcmp(sr.lb[k], "Drums T2")) row = k;
        if (!strcmp(sr.lb[k], "Drums T4")) row4 = k;
    }
    CHECK(pop.on == POP_SHEET && sr.n == 16u && row != 0xFFu && row4 == row + 2u,
          "OCT+: the sheet has Drums T1..T4 (%u rows)", sr.n);
    if (row == 0xFFu) return;
    sr_v(v, row);
    CHECK(!strcmp(v, "OFF") && !drum_track(&trk[1]), "  T2 a note track: OFF (%s)", v);
    sr_turn(row, 1);
    sr_v(v, row);
    CHECK(drum_track(&trk[1]) && !strcmp(v, "ON") && !drum_track(&trk[2]), "  turned: T2 a drum track, ON (%s)", v);
    sr_turn(row, 1);
    CHECK(!drum_track(&trk[1]) && trk[1].eng_req == TRK_DEF[1][0], "  turned again (an ON / OFF row turns over): a note "
          "track on its own engine");
    sr_turn(row, -1);
    CHECK(drum_track(&trk[1]), "  turned the other way: a drum track again");
    sr_turn(row4, -1);
    CHECK(!drum_track(&trk[3]) && trk[3].eng_req == ENGI_FM6, "  T4 (DRUM its own engine) OFF: a note track on FM6");
    undo_step(0);
    CHECK(drum_track(&trk[3]), "  undo: T4 a drum track again");
    pop.on = 0;
    song.sel = 1;
    for (k = 0; k < NPAGES; k++) seen += dl_page(&PAGES[k]) && page_visible(k);
    CHECK(seen == 2u, "  T2 selected: LANE and LANE+ shown (%u)", seen);
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    set_engine_of(&trk[1], ENGI_FM6);
    CHECK(len && !rt_load(rec, len) && drum_track(&trk[1]) && drum_track(&trk[3]) && !drum_track(&trk[2]),
          "  saved and read back: T2 and T4 drum tracks, T3 not");
    song.sel = 0;
    ui.home = 1; frame();
}

int main(void)
{
    ui_power_on();
    off_position();
    note_ch();
    length_div();
    euclid();
    chance_ratch_cond();
    nudge();
    atlas_lanes();
    atlas_euclid();
    hit_lanes();
    extra_pads();
    params();
    new_roles();
    drums_switch();
    pages();
    saved();
    printf(fails ? "tm drums test: %d FAILED\n" : "tm drums test: ok\n", fails);
    return fails != 0;
}
