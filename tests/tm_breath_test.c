/* SPDX-License-Identifier: GPL-3.0-only */
/* MODS > BREATH (cord.c br_src, the source BREATH): OFF and stopped read 0; a breath LEN bars give or take a quarter,
 * rising over IN % of it and falling over the rest, its top 70..100 %; no two alike, the same again on replay (track
 * 1's SEED), another SEED another piece; HOLD's held top; DEPTH ENERGY no deeper than FIXED; the page's knobs; saved only
 * when on, a record without it reads as OFF; a BREATH cord kept out of TSP_CORDS in an 8-track build (the FM-1 doesn't
 * know the code). Built as Tessera MIDI and as Cosmati by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

static int fails;
static void bcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }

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
static int32_t at(uint32_t sixteenth)                  /* BREATH that many sixteenths after PLAY */
{
    uint32_t beat = seq_beat_samples();
    bar_n = sixteenth / 16u;
    beat_n = sixteenth / 4u % 4u;
    beat_pos = sixteenth % 4u * beat / 4u;
    return cord_src(CS_BREATH, 0);
}
static void kn(uint32_t k, int32_t s)                /* KNOB k+1, s slow detents */
{
    for (; s; s += s > 0 ? -1 : 1) turn(EN_K1 + k, s > 0 ? 1 : -1);
}
/* the first n breaths from PLAY: each one's length (sixteenths), where its top is, how high, how long held there */
typedef struct { uint32_t len, top_at, held; int32_t top; } breath_t;
static uint32_t breaths(breath_t *b, uint32_t n, uint32_t limit)
{
    uint32_t s, k = 0, start = 0;
    int32_t prev = -1;
    memset(b, 0, n * sizeof *b);
    for (s = 0; s < limit && k < n; s++) {
        int32_t v = at(s);
        if (s > start && v == 0 && prev > 0) {        /* (a breath ends where it comes back to 0) */
            b[k].len = s - start;
            start = s;
            if (++k == n) break;
        }
        if (v > b[k].top) b[k].top = v, b[k].top_at = s - start, b[k].held = 0;
        else if (v == b[k].top && v > 0) b[k].held++;
        prev = v;
    }
    return k;
}

static uint8_t rec[TSP_MAX];

#if TESSERA_MIDI_ONLY
/* REFRESH (midi_out.c mo_refresh_tick): a held note struck again at the start of every N bars, as its off then its on at
 * the last velocity; not in a bar the track struck a note, not between, not with REFRESH OFF, not stopped, not a drum
 * track; saved in TSP_REFRESH only when set */
static uint32_t rf_seen(uint32_t note, uint32_t *off, uint32_t *vel)   /* ons of note waiting or sent since the mark */
{
    uint32_t i, ons = 0;
    *off = 0, *vel = 0;
    for (i = 0; i < mfx_n; i++)
        if (!(mfx_q[i].ch & 0xF0u) && mfx_q[i].note == note) { if (mfx_q[i].vel) ons++, *vel = mfx_q[i].vel; else (*off)++; }
    for (; mo_r != mo_w; mo_r++) {
        uint32_t e = midi_out_q[mo_r % MQ], st = e >> 8 & 0xF0u;
        if ((e >> 16 & 0x7Fu) != note) continue;
        if (st == 0x90u && e >> 24) ons++, *vel = e >> 24;
        else if (st == 0x80u || st == 0x90u) (*off)++;
    }
    mfx_n = 0;                                          /* (each looked at once) */
    return ons;
}
static void refresh_test(void)
{
    uint32_t k, off, vel, len;
    for (k = 0; k < TESSERA_TRACKS && (drum_track(&trk[k]) || tessera.mode[k] == TESS_ENG_GRIDS); k++) {}
    const track_t *t = &trk[k];
    uint32_t n = 60u + (uint32_t)((int32_t)tessera.midi_tr[k] + song.g[G_KTRN]);
    song.playing = 1;
    tessera.refresh[k] = 2;                             /* (2 BARS) */
    bar_n = 0;
    mo_refresh_tick();
    mfx_n = 0, mo_r = mo_w;
    midi_out_note(t, 60, 90);
    rf_seen(n, &off, &vel);
    bar_n = 0; mo_refresh_tick();
    bcheck("REFRESH: nothing in the bar the note was struck", rf_seen(n, &off, &vel) == 0u && !off);
    bar_n = 1; mo_refresh_tick();
    bcheck("  nothing at bar 2 (every 2 bars)", rf_seen(n, &off, &vel) == 0u && !off);
    memset(mfx_gone, 0, sizeof mfx_gone);
    bar_n = 2; mo_refresh_tick();
    {                                                   /* (the off goes at once, the on after the track's lead) */
        uint32_t gone = mfx_gone[0][k][n >> 5] >> (n & 31u) & 1u, o = rf_seen(n, &off, &vel);
        bcheck("  bar 3: struck again, its off then its on, at 90", o == 1u && gone && vel == 90u);
    }
    bar_n = 3; mo_refresh_tick();
    bcheck("  once a bar at most (bar 4: nothing)", rf_seen(n, &off, &vel) == 0u);
    tessera.refresh[k] = 0;
    bar_n = 4; mo_refresh_tick();
    bcheck("  REFRESH OFF: nothing", rf_seen(n, &off, &vel) == 0u);
    tessera.refresh[k] = 1;
    song.playing = 0;
    bar_n = 5; mo_refresh_tick();
    bcheck("  stopped: nothing", rf_seen(n, &off, &vel) == 0u);
    song.playing = 1;
    midi_out_note(t, 60, 0);
    mfx_n = 0, mo_r = mo_w;
    tessera.refresh[k] = 3;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.refresh[k] = 0;
    bcheck("  saved: 4 BARS read back", len && !rt_load(rec, len) && tsp_seen.at[TSP_REFRESH] && tessera.refresh[k] == 3u);
    tessera.refresh[k] = 0;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    bcheck("  none set: no part", len && !rt_load(rec, len) && !tsp_seen.at[TSP_REFRESH]);
}
#endif

int main(void)
{
    breath_t a[4], b[4];
    uint32_t len, k, i, n;
    int ok;
    ui_power_on();
    tessera_ensure_init();
    tessera.seed[0] = 17;
    bcheck("power-on: OFF, in over 35 %, held 20 % of the time, FIXED",
           !tessera.bre_len && tessera.bre_in == 35u && tessera.bre_hold == 20u && tessera.bre_depth == TESS_BR_FIXED);
    song.playing = 1;
    bcheck("OFF: BREATH reads 0", at(40) == 0);
    tessera.bre_len = 3; tessera.bre_hold = 0;            /* 16 bars: 256 sixteenths a breath */
    bcheck("16 BAR: 0 at PLAY", at(0) == 0);
    n = breaths(a, 4, 16u * 16u * 6u);
    ok = n == 4u;
    for (k = 0; ok && k < n; k++)
        ok &= a[k].len >= 190u && a[k].len <= 318u && a[k].top >= 22937 - 400 && a[k].top <= 32767 &&
              a[k].top_at * 100u / a[k].len >= 31u && a[k].top_at * 100u / a[k].len <= 39u;
    bcheck("four breaths, each 16 bars -25..+25 %, its top 70..100 %, reached 35 % in", ok);
    bcheck("no two alike (lengths and tops)",
           (a[0].len != a[1].len || a[0].top != a[1].top) && (a[1].len != a[2].len || a[1].top != a[2].top));
    bcheck("a slow start: a sixteenth in, under 1 %", at(1) < 330);
    tessera.bre_len = 0; at(5); tessera.bre_len = 3;      /* (the source forgets, as at a new PLAY) */
    breaths(b, 4, 16u * 16u * 6u);
    bcheck("the same breaths when played again", !memcmp(a, b, sizeof a));
    tessera.seed[0] = 18;
    breaths(b, 4, 16u * 16u * 6u);
    bcheck("another SEED: other breaths", memcmp(a, b, sizeof a) != 0);
    tessera.seed[0] = 17;
    tessera.bre_in = 20;
    breaths(b, 2, 16u * 16u * 3u);
    bcheck("IN 20 %: the top a fifth in", b[0].top_at * 100u / b[0].len >= 17u && b[0].top_at * 100u / b[0].len <= 23u);
    tessera.bre_in = 35; tessera.bre_hold = 100;
    breaths(b, 2, 16u * 16u * 4u);
    bcheck("HOLD 100 %: the top held a quarter of LEN (64 sixteenths)", b[0].held >= 60u && b[0].held <= 66u &&
           b[0].len > a[0].len);
    tessera.bre_hold = 0;
    tessera.bre_len = 1;                                 /* 4 bars */
    breaths(b, 2, 16u * 4u * 4u);
    bcheck("4 BAR: a breath 48..80 sixteenths", b[0].len >= 47u && b[0].len <= 80u);
    tessera.bre_len = 3;
    {
        int32_t f = at(90);
        tessera.bre_depth = TESS_BR_ENERGY;
        ok = at(90) <= f;
        tessera.bre_depth = TESS_BR_PIECE;
        ok &= at(90) == f;                              /* (no PIECE running: as drawn) */
        tessera.bre_depth = TESS_BR_FIXED;
        bcheck("DEPTH ENERGY: no deeper than FIXED; PIECE with no piece running: as FIXED", ok);
    }
    song.playing = 0;
    bcheck("stopped: 0", at(90) == 0);
    song.playing = 1;

    {
        cord_t c = {0};
        uint8_t tr = 0;
        c.src = CS_BREATH;
        bcheck("MODS' list: BREATH its last", cu_src_of(&c) == CU_NSRC - 1u && cu_src_at(CU_NSRC - 1u, &tr) == CS_BREATH);
        c.src = CS_STAGES;
        bcheck("  STAGES before it", cu_src_of(&c) == CU_NSRC - 2u && cu_src_at(CU_NSRC - 2u, &tr) == CS_STAGES);
    }
    for (k = 0; k < NPAGES && PAGES[k].graph != GR_BREATH; k++) {}
    bcheck("a BREATH page in MOD's family", k < NPAGES && str_eq(PAGES[k].title, "BREATH") && PAGES[k].fam == FAM_LFO);
    go_title("BREATH");
    tessera.bre_len = 0;
    kn(0, 1);
    bcheck("KNOB 1 right from OFF: 4 BAR", tessera.bre_len == 1u);
    kn(0, 9);
    bcheck("to 64 BAR at most", tessera.bre_len == TESS_BR_LENS - 1u);
    for (i = 0; i < 40u; i++) kn(1, -1);
    bcheck("KNOB 2: IN 20 % at least", tessera.bre_in == TESS_BR_IN0);
    for (i = 0; i < 40u; i++) kn(1, 1);
    bcheck("  50 % at most", tessera.bre_in == TESS_BR_IN1);
    for (i = 0; i < 120u; i++) kn(2, 1);
    bcheck("KNOB 3: HOLD 100 % at most", tessera.bre_hold == 100u);
    kn(3, 5);
    bcheck("KNOB 4: DEPTH to PIECE", tessera.bre_depth == TESS_BR_PIECE);
    frame();
    kn(0, -9);
    bcheck("KNOB 1 left: OFF", tessera.bre_len == 0u);
    frame();
#if TESSERA_MIDI_ONLY
    {                                                   /* MAKE BED: OCT+ held, its sheet; Bed onto T2 writes the mods */
        char b[16];
        uint32_t i, n = 0;
        cord_clear();
        hold(B_OCTUP);
        bcheck("OCT+ held: the MAKE BED sheet, Bed, Amount, Style, Refresh (the selected track)", pop.on == POP_SHEET &&
               pop.n == 4u && !strcmp(pop.rows[0].label, "Bed") && !strcmp(pop.rows[2].label, "Style") &&
               !strncmp(pop.rows[3].label, "Refresh T", 9u));
        pop.rows[0].turn(1);
        pop.rows[0].turn(1);
        pop.rows[0].value(b);
        for (i = 0; i < CORD_LIVE; i++) n += cord_get(i)->src == CS_BREATH && cord_get(i)->dst_trk == 1;
        bcheck("  Bed to T2: two mods onto T2, BREATH on (16 bars)", !strcmp(b, "T2") && n == 2u && tessera.bre_len == 3u);
        pop.rows[2].turn(1);
        pop.rows[2].value(b);
        for (i = 0, n = 0; i < CORD_LIVE; i++) n += cord_get(i)->src == CS_KICK;
        bcheck("  Style DUB: the level from KICK", !strcmp(b, "DUB") && n == 1u);
        pop.rows[0].turn(-1), pop.rows[0].turn(-1);
        for (i = 0, n = 0; i < CORD_LIVE; i++) n += cord_get(i)->src != 0;
        bcheck("  Bed OFF: no mods left", n == 0u);
        pop.rows[3].turn(1), pop.rows[3].turn(1);
        pop.rows[3].value(b);
        bcheck("  Refresh: 2 BARS on the selected track", !strcmp(b, "2 BARS") && tessera.refresh[song.sel % 8u] == 2u);
        pop_close();
        tessera.bre_len = 0;
        tessera.refresh[song.sel % 8u] = 0;
        frame();
    }
    refresh_test();
#endif

    tessera.bre_len = 4; tessera.bre_in = 27; tessera.bre_hold = 61; tessera.bre_depth = TESS_BR_ENERGY;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.bre_len = 0; tessera.bre_in = 50; tessera.bre_hold = 0; tessera.bre_depth = 0;
    bcheck("saved and read back: 32 BAR, IN 27 %, HOLD 61 %, ENERGY",
           len && !rt_load(rec, len) && tsp_seen.at[TSP_BREATH] && tessera.bre_len == 4u && tessera.bre_in == 27u &&
           tessera.bre_hold == 61u && tessera.bre_depth == TESS_BR_ENERGY);
    tessera.bre_len = 0;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.bre_len = 2; tessera.bre_in = 44;
    bcheck("OFF: no part saved, and a record without it reads as OFF",
           len && !rt_load(rec, len) && !tsp_seen.at[TSP_BREATH] && !tessera.bre_len && tessera.bre_in == 35u);
#if CORE_TRACKS > 4
    {
        uint8_t c[6] = {CS_BREATH, 0, 0, 0, 0, 0};
        bcheck("a BREATH cord: kept out of TSP_CORDS (the FM-1 doesn't know it)", xt_cord_out(c) == 1u);
    }
#endif
    printf(fails ? "breath test FAILED (%d)\n" : "breath test passed\n", fails);
    return fails != 0;
}
