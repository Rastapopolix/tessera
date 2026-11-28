/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* CHORD MOVE BY STEPS (tessera.c, an 8-track build's TESS_CH_NOTES): a transpose per strike, the whole chord. Played:
 * each BEAT, OFFBEAT, STEP, DOUBLE or BUBBLE strike takes the next step, round at the length, from step 1 at every PLAY, whatever MOVE
 * WHEN says; HOLD has no strikes to move; all 0 is the chord as it is. Saved and read back (TSP_CHSTEP; the CHMOVE
 * part keeps +1 ST in its place), a record without the part: all 0; a track copy carries them.
 *   chordsteps_test [OUT.tsp]   exit 0: passed; OUT.tsp: a record with STEPS (core_tracks.sh loads it at 4 tracks) */
#define CORE_OUT_HOOKS 1
#include "../platform/core/core_unit.c"

#include <stdio.h>

#if CORE_TRACKS != 8 || !TESS_CH_NOTES
#error "chordsteps_test.c: build with -DCORE_TRACKS=8"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)
static float l[256], r[256];
static void blocks(uint32_t n) { for (uint32_t i = 0; i < n; i++) tess_core_render(l, r, 0, 256); }
/* the strikes: each one's lowest note (a strike: the notes sent on one run step) */
#define MAXN 256
static uint8_t low[MAXN];
static uint32_t at_step[MAXN], nlog;
static void hook(const track_t *t, uint32_t note, uint32_t vel)
{
    if (t != &trk[0] || !vel) return;
    if (nlog && at_step[nlog - 1u] == seq_run_step[0]) {
        if (note < low[nlog - 1u]) low[nlog - 1u] = (uint8_t)note;
    } else if (nlog < MAXN) {
        at_step[nlog] = seq_run_step[0], low[nlog++] = (uint8_t)note;
    }
}
/* PLAY for two bars from the top */
static void play(void)
{
    uint32_t i, spb = tess_steps_per_bar(&trk[0]);
    out_note_hook = hook;
    nlog = 0;
    tess_core_transport(1);
    for (i = 0; i < 64u && !(song.playing && seq_run_step[0] < 2u); i++) blocks(1);   /* (the last run's step) */
    for (i = 0; i < 100000u && (seq_run_step[0] == 0xFFFFFFFFu || seq_run_step[0] < 2u * spb - 1u); i++) blocks(1);
    tess_core_transport(0);
    blocks(8);
    out_note_hook = 0;
}
static void steps(uint32_t tr, int a, int b, int c, uint32_t len)
{
    memset(tessera.ch_stp[tr], 0, TESS_CH_SLEN);
    tessera.ch_stp[tr][0] = (int8_t)a, tessera.ch_stp[tr][1] = (int8_t)b, tessera.ch_stp[tr][2] = (int8_t)c;
    tessera_param_set(tr, TX_CH_SLEN, (int32_t)len);
}

int main(int argc, char **argv)
{
    static uint8_t rec[TSP_MAX + 64], tc[TSP_MAX + 64];
    static const uint32_t HITS[5] = {GEN_CH_BEAT, GEN_CH_OFF, GEN_CH_STEP, GEN_CH_DOUBLE, GEN_CH_BUBBLE};
    static const char *const HN[5] = {"BEAT", "OFFBEAT", "STEP", "DOUBLE", "BUBBLE"};
    static const int8_t V[3] = {0, 2, -1};
    uint8_t base[MAXN];
    uint32_t n, len, i, h, nb;
    int ok;
    tess_core_boot();
    tess_core_project_new();
    tessera_param_set(0, TX_MODE, TESS_ENG_CHORD);
    tessera_param_set(0, TX_CH_PROG, GEN_CH_DRONE);      /* (one chord: only the steps move it) */
    blocks(4);

    CHECK(TESS_CB_STEPS == 13u && str_eq(pid_desc(PID_TESS(TX_CH_BY), 0)->names[TESS_CB_STEPS], "STEPS"),
          "MOVE BY's last value: STEPS");
    CHECK(tessera_param_get(0, TX_CH_SLEN) == (int32_t)TESS_CH_SDEF, "STEPS' length: 4 until set");

    for (h = 0; h < 5u; h++) {
        tessera_param_set(0, TX_CH_HIT, (int32_t)HITS[h]);
        tessera_param_set(0, TX_CH_BY, TESS_CB_UP2);
        tessera_param_set(0, TX_CH_WHEN, TESS_CW_OFF);
        play();
        nb = nlog;
        memcpy(base, low, nb);
        tessera_param_set(0, TX_CH_BY, TESS_CB_STEPS);
        steps(0, 0, 0, 0, 3);
        play();
        CHECK(nb >= 4u && nlog == nb && !memcmp(low, base, nb), "%s, all 0: as it was (%u strikes)", HN[h], nb);
        steps(0, V[0], V[1], V[2], 3);
        play();
        for (ok = nlog == nb, i = 0; ok && i < nb; i++) ok = (int)low[i] == (int)base[i] + V[i % 3u];
        CHECK(ok, "%s, 0 +2 -1 over 3: every strike its step, round (%u %u %u %u)", HN[h], low[0], low[1], low[2], low[3]);
        play();
        CHECK(nlog >= 3u && low[0] == base[0] && low[1] == base[1] + 2, "%s: PLAY again starts at step 1", HN[h]);
    }
    tessera_param_set(0, TX_CH_HIT, GEN_CH_BEAT);
    steps(0, 7, 7, 7, 3);
    tessera_param_set(0, TX_CH_WHEN, TESS_CW_LAST);
    play();
    for (ok = nlog >= 4u, i = 0; ok && i < nlog; i++) ok = (int)low[i] == (int)low[0];
    CHECK(ok, "MOVE WHEN is not read: every strike moved");
    tessera_param_set(0, TX_CH_HIT, GEN_CH_HOLD);
    tessera_param_set(0, TX_CH_BY, TESS_CB_UP2);
    play();
    nb = nlog;
    memcpy(base, low, nb);
    tessera_param_set(0, TX_CH_BY, TESS_CB_STEPS);
    play();
    CHECK(nb && nlog == nb && !memcmp(low, base, nb), "HOLD: not moved");

    {   /* DEG: in key */
        const track_t *t = &trk[0];
        uint8_t out[CHORD_MAX] = {48, 52, 55, 59}, src[4] = {48, 52, 55, 59};
        tessera_param_set(0, TX_CH_HIT, GEN_CH_BEAT);
        tessera_param_set(0, TX_CH_ODEG, 1);
        steps(0, 2, 0, 0, 3);
        tessera.ch_at[0] = 0;
        tess_chord_move(t, 0, &tessera.chord[0], out, 4);
        for (ok = 1, i = 0; i < 4u; i++) ok &= out[i] == (uint8_t)tess_scale_steps(t, src[i], 2);
        CHECK(ok, "DEG +2: each note two scale steps up (%u %u %u %u)", out[0], out[1], out[2], out[3]);
    }

    /* saved and read back; none: all 0 */
    tessera_param_set(0, TX_CH_WHEN, TESS_CW_LAST);
    tessera_param_set(0, TX_CH_BY, TESS_CB_STEPS);
    steps(0, -12, 5, 12, 16);
    tessera.ch_stp[0][15] = -3;
    len = tess_core_save(rec, sizeof rec);
    if (argc > 1) {
        FILE *f = fopen(argv[1], "wb");
        if (f) fwrite(rec, 1, len, f), fclose(f);
    }
    tessera_param_set(0, TX_CH_BY, TESS_CB_UP2);
    steps(0, 0, 0, 0, 2);
    CHECK(len && !tess_core_load(rec, len) && tessera.ch_by[0] == TESS_CB_STEPS && tessera.ch_slen[0] == 16u &&
          tessera.ch_stp[0][0] == -12 && tessera.ch_stp[0][2] == 12 && tessera.ch_stp[0][15] == -3,
          "saved and read back: STEPS, 16 long");
    n = tess_core_track_copy(0, tc, sizeof tc);
    CHECK(n && !tess_core_track_paste(5, TESS_PASTE_TRACK, tc, n) && tessera.ch_by[5] == TESS_CB_STEPS &&
          tessera.ch_slen[5] == 16u && tessera.ch_stp[5][15] == -3, "a track copy carries them (T1 onto T6)");
    len = tess_core_save(rec, sizeof rec);
    CHECK(len && !tess_core_load(rec, len) && tessera.ch_by[5] == TESS_CB_STEPS && tessera.ch_stp[5][1] == 5,
          "T6 saved and read back too");
    tessera_param_set(0, TX_CH_BY, TESS_CB_UP2);
    tessera_param_set(5, TX_CH_BY, TESS_CB_UP2);
    memset(tessera.ch_stp, 0, sizeof tessera.ch_stp);
    memset(tessera.ch_slen, 0, sizeof tessera.ch_slen);
    len = tess_core_save(rec, sizeof rec);
    tessera.ch_stp[2][0] = 5, tessera.ch_slen[2] = 9;
    CHECK(len && !tess_core_load(rec, len) && !tessera.ch_stp[2][0] && !tessera.ch_slen[2] &&
          tessera.ch_by[0] == TESS_CB_UP2, "a record with none: all 0, BY as set");

    printf("chordsteps test: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
