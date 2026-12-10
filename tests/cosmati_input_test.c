/* SPDX-License-Identifier: GPL-3.0-only */
/* Cosmati's FX > INPUT (cord.c cord_in_*, mix.c mix_part; TESS_INPUT: the plugin's and the Daisy's builds): the audio
 * input (tess_core_side's) heard through a track with LEVEL on and nowhere else; OFF: nothing kept, nothing heard;
 * FROM L, R; another input rate resampled; muted with the track; the page's knobs; saved, and a record without it
 * OFF. Built as the plugin by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

static int fails;
static void icheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }

static uint32_t rt_pack(void)
{
    project_capture(&proj_scratch);
    proj_wire_gen++;
    return tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
}
static int rt_load(const uint8_t *raw, uint32_t len)
{
    if (!tsp_valid(raw, len)) return 1;
    if (project_restore_runtime(&proj_scratch)) return 1;
    tsp_restore(raw);
    return 0;
}
static void kn(uint32_t k, int32_t s) { for (; s; s += s > 0 ? -1 : 1) turn(EN_K1 + k, s > 0 ? 1 : -1); }

/* blocks of a 440 Hz tone on the input's left (right: silent unless both), at rate: the output's summed level */
static uint64_t play(uint32_t blocks, uint32_t rate, int both)
{
    static float l[4096], r[4096];
    static double ph;
    int32_t out[2u * CTL];
    uint64_t e = 0;
    for (uint32_t b = 0; b < blocks; b++) {
        uint32_t n = CTL * rate / FS;
        for (uint32_t i = 0; i < n; i++) {
            ph += 440.0 / rate;
            l[i] = (float)(0.5 * sin(2.0 * 3.14159265358979 * ph));
            r[i] = both ? l[i] : 0.0f;
        }
        cord_side_feed(l, r, n, rate);
        mix_block(out, CTL);
        if (b >= blocks / 2u)                           /* (the last half: a change's fades over) */
            for (uint32_t i = 0; i < 2u * CTL; i++) e += (uint64_t)(out[i] < 0 ? -out[i] : out[i]);
    }
    return e;
}

static uint8_t rec[TSP_MAX];

int main(void)
{
    uint32_t k, len;
    ui_power_on();
    tessera_ensure_init();
    song.master_q12 = 2048;                             /* (MASTER at noon, as main.c's power-on) */
    for (k = 0; k < NTRK; k++) trk[k].p[P_LEVEL] = 100, trk[k].p[P_MUTE] = 0, trk[k].p[P_FXTYPE] = 0;
    icheck("power-on: every track's INPUT OFF", !tessera.in_lvl[0] && !tessera.in_lvl[7]);
    icheck("OFF: the input not heard", play(40, FS, 1) == 0u);
    icheck("..and nothing kept", in_r == in_w);
    tessera.in_lvl[2] = 127;
    uint64_t on = play(40, FS, 1);
    printf("INPUT on T3: level %llu\n", (unsigned long long)on);
    icheck("LEVEL 127 on T3: the input heard", on > 1000000u);
    trk[2].p[P_MUTE] = 1;
    uint64_t muted = play(40, FS, 1);
    printf("muted: %llu\n", (unsigned long long)muted);
    icheck("T3 muted: not heard", muted < on / 1000u);
    trk[2].p[P_MUTE] = 0;
    tessera.in_src[2] = TESS_IN_R;
    uint64_t rr = play(40, FS, 0);
    printf("FROM R: %llu\n", (unsigned long long)rr);
    icheck("FROM R with only the left playing: silence", rr < on / 1000u);
    tessera.in_src[2] = TESS_IN_L;
    uint64_t left = play(40, FS, 0);
    icheck("FROM L: heard", left > 1000000u);
    uint64_t r48 = play(40, 48000u, 0);
    printf("at 48 kHz: %llu, at FS %llu\n", (unsigned long long)r48, (unsigned long long)left);
    icheck("an input at 48 kHz: resampled, as loud", r48 > left * 9u / 10u && r48 < left * 11u / 10u);
    icheck("..no backlog (the ring kept short)", in_w - in_r <= IN_KEEP);
    tessera.in_lvl[2] = 32;
    uint64_t quiet = play(40, FS, 0);
    icheck("LEVEL 32: quieter", quiet < left / 2u && quiet > 0u);

    track_select(5);
    go_title("INPUT");
    icheck("an INPUT page in FX's family", str_eq(cur_page()->title, "INPUT") && cur_page()->fam == FAM_FX);
    kn(0, 3);
    icheck("KNOB 1: T6's LEVEL up", tessera.in_lvl[5] > 0u);
    kn(1, 1);
    icheck("KNOB 2: FROM L", tessera.in_src[5] == TESS_IN_L);
    kn(1, 5);
    icheck("..to R at most", tessera.in_src[5] == TESS_IN_R);
    kn(0, -200);
    icheck("KNOB 1 left: OFF", tessera.in_lvl[5] == 0u);
    frame();

    tessera.in_lvl[6] = 90, tessera.in_src[6] = TESS_IN_R;
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    memset(tessera.in_lvl, 0, sizeof tessera.in_lvl), memset(tessera.in_src, 0, sizeof tessera.in_src);
    icheck("saved and read back: T3 32 L, T7 90 R",
           len && !rt_load(rec, len) && tsp_seen.at[TSP_INPUT] && tessera.in_lvl[2] == 32u && tessera.in_src[2] == TESS_IN_L &&
               tessera.in_lvl[6] == 90u && tessera.in_src[6] == TESS_IN_R && !tessera.in_lvl[0]);
    memset(tessera.in_lvl, 0, sizeof tessera.in_lvl);
    len = rt_pack();
    memcpy(rec, proj_wire_u.raw, len);
    tessera.in_lvl[1] = 5;
    icheck("all OFF: no part, and a record without it reads OFF",
           len && !rt_load(rec, len) && !tsp_seen.at[TSP_INPUT] && !tessera.in_lvl[1]);
    printf(fails ? "cosmati input test FAILED (%d)\n" : "cosmati input test passed\n", fails);
    return fails != 0;
}
