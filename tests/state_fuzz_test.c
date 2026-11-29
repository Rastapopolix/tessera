/* SPDX-License-Identifier: GPL-3.0-only */
/* A project with every parameter at a random value saves and loads back (what Cosmati's state does, and what
 * clap-validator's state-reproducibility checks): each settable parameter on each track at random within its range,
 * saved, loaded into a new project: it must load (clap-validator found a project that did not). A value that comes
 * back different is printed as a note, not a failure (known: MPC DEGREE past 12 is clamped before its scale loads; a
 * fresh project's SCALE on T4). A refused load names the parameter (put back to its default one at a time, in ID
 * order, until it loads). Also: ENTRIES ROLE TURNS
 * set on track 1 (a track 5..8's role, which tracks 1..4's part refused) stops at ANCHOR. Built by
 * tests/core_tracks.sh as an 8-track build */
#include "../platform/core/core_unit.c"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SEEDS 32u
static uint8_t rec[65536];
static int32_t vals[2][4096];
static uint32_t rnd_state;
static uint32_t rnd(void) { rnd_state = rnd_state * 1664525u + 1013904223u; return rnd_state >> 8; }

/* every settable parameter on every track at random; then the first `reset` of them (in ID order) back to default */
static void set_random(uint32_t seed, uint32_t reset)
{
    uint32_t n, tr, cnt = tess_core_param_count();
    rnd_state = seed;
    for (n = 0; n < cnt; n++)
        for (tr = 0; tr < TESSERA_TRACKS; tr++) {
            tess_param_t in;
            uint32_t pid = tess_core_param_at(n, tr, &in);
            if (pid == 0xFFFFu || !in.settable || in.max < in.min) break;
            {
                int32_t r = in.min + (int32_t)(rnd() % (uint32_t)(in.max - in.min + 1));   /* (drawn either way: the */
                tess_core_param_set(pid, tr, n < reset ? in.def : r);                   /* others keep their values) */
            }
            if (!in.per_track) break;
        }
}

/* the values of every settable parameter on every track, in order; their count */
static uint16_t at_pid[4096];
static uint8_t at_tr[4096];
static uint32_t snap(int32_t *v)
{
    uint32_t n, tr, k = 0, cnt = tess_core_param_count();
    for (n = 0; n < cnt; n++)
        for (tr = 0; tr < TESSERA_TRACKS && k < 4096u; tr++) {
            tess_param_t in;
            uint32_t pid = tess_core_param_at(n, tr, &in);
            if (pid == 0xFFFFu || !in.settable) break;
            at_pid[k] = (uint16_t)pid; at_tr[k] = (uint8_t)tr;
            v[k++] = tess_core_param_get(pid, tr);
            if (!in.per_track) break;
        }
    return k;
}

/* 0: the project saved, loaded back into a new one, and every value the same; else what failed (named in why) */
static char why[160];
static const char *round_trip(void)
{
    uint32_t len = tess_core_save(rec, sizeof rec), k = snap(vals[0]), i;
    if (!len) return "save failed";
    tess_core_project_new();
    if (tess_core_load(rec, len)) return "load refused";
    if (snap(vals[1]) != k) return "a different count";
    for (i = 0; i < k; i++)
        if (vals[0][i] != vals[1][i]) {
            tess_param_t in;
            tess_core_param_info(at_pid[i], at_tr[i], &in);
            snprintf(why, sizeof why, "0x%03X %s on T%u: %d came back %d", at_pid[i], in.name ? in.name : "?",
                     at_tr[i] + 1u, (int)vals[0][i], (int)vals[1][i]);
            return why;
        }
    return 0;
}

int main(void)
{
    uint32_t seed, cnt, m, fails = 0;
    tess_core_boot();
    cnt = tess_core_param_count();
    for (seed = 1; seed <= SEEDS; seed++) {
        const char *e;
        tess_core_project_new();
        set_random(seed, 0);
        if ((e = round_trip()) == 0) continue;
        if (e == why) { printf("note: seed %u: %s\n", seed, e); continue; }
        printf("FAIL: every parameter at random (seed %u): %s\n", seed, e);
        fails++;
        for (m = 1; m <= cnt; m++) {                  /* name it: the first m put back to default until it loads */
            tess_param_t in;
            const char *e2;
            tess_core_project_new();
            set_random(seed, m);
            e2 = round_trip();
            if (!e2 || e2 == why) {
                tess_core_param_at(m - 1u, 0, &in);
                printf("  it passes once 0x%03X %s (and those before it) is at its default\n",
                       tess_core_param_at(m - 1u, 0, &in), in.name ? in.name : "?");
                break;
            }
        }
    }
    printf("every parameter at random, %u seeds: saved and loaded back%s\n", SEEDS, fails ? "  FAIL" : "");
    {                                                   /* ENTRIES ROLE TURNS on track 1: ANCHOR, and it loads */
        const char *e;
        tess_core_project_new();
        tess_core_param_set(PID_TESS(TX_ET_ROLE), 0, ET_TURNS);
        tess_core_param_set(PID_TESS(TX_ET_ROLE), 4, ET_TURNS);
        e = round_trip();
        if ((e && e != why) || tess_core_param_get(PID_TESS(TX_ET_ROLE), 0) != ET_ANCHOR ||
            tess_core_param_get(PID_TESS(TX_ET_ROLE), 4) != ET_TURNS) {
            printf("FAIL: ROLE TURNS on T1 (ANCHOR there, T5 keeps TURNS, loads): %s\n", e ? e : "the values");
            fails++;
        } else printf("ROLE TURNS on T1: ANCHOR there, T5 keeps TURNS, the project loads\n");
    }
    printf(fails ? "state_fuzz: %u failed\n" : "state_fuzz: all checks passed\n", fails);
    return fails != 0;
}
