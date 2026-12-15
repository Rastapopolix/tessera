/* SPDX-License-Identifier: GPL-3.0-only */
/* Cosmati's MODS source HIT (cord.c: an onset detector on the audio input, TESS_HIT: the plugin's and the Daisy's
 * builds): one edge for each hit of a drum loop fed a host block at a time (48 kHz, 1024 frames), none in silence or a
 * quiet hiss, one for a held tone, one for two hits 20 ms apart; the list's last but STAGES; kept out of TSP_CORDS. Built as the
 * plugin by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <math.h>

static int fails;
static void hcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }

#define RATE 48000u
#define HOST 1024u
static float buf[RATE * 4u];
static void hit_at(uint32_t ms, float amp)               /* a decaying 120 Hz thump at ms */
{
    uint32_t s0 = ms * RATE / 1000u;
    for (uint32_t i = 0; i < RATE / 10u && s0 + i < RATE * 4u; i++)
        buf[s0 + i] += amp * (float)sin(2.0 * 3.14159265358979 * 120.0 * i / RATE) * expf(-(float)i / (0.03f * RATE));
}
/* buf[0..ms) through the input a host block at a time, the core's blocks between: HIT's rising edges */
static uint32_t edges(uint32_t ms)
{
    uint32_t n = ms * RATE / 1000u, e = 0, was = 0, at = 0;
    uint64_t core = 0;
    while (at < n) {
        uint32_t k = n - at < HOST ? n - at : HOST;
        cord_side_feed(buf + at, buf + at, k, RATE);
        at += k;
        for (uint64_t want = (uint64_t)at * FS / RATE; core + CTL <= want; core += CTL) {
            cord_tick();
            uint32_t now = cord_src(CS_HIT, 0) > 16384;
            e += now && !was;
            was = now;
        }
    }
    for (uint32_t b = 0; b < 64u; b++) {               /* (the last ones played out) */
        cord_tick();
        uint32_t now = cord_src(CS_HIT, 0) > 16384;
        e += now && !was;
        was = now;
    }
    return e;
}
static void clear(void) { memset(buf, 0, sizeof buf); }

int main(void)
{
    ui_power_on();
    tessera_ensure_init();
    clear();
    hcheck("silence: no hit", edges(1000) == 0u);
    for (uint32_t i = 0; i < RATE; i++) buf[i] = 0.004f * (float)((int32_t)(i * 2654435761u >> 16 & 255u) - 128) / 128.0f;
    hcheck("a quiet hiss: no hit", edges(1000) == 0u);
    clear();
    for (uint32_t k = 0; k < 8u; k++) hit_at(100u + k * 250u, 0.8f);   /* (eighths at 120 BPM) */
    uint32_t e = edges(2400);
    printf("eight hits: %u edges\n", e);
    hcheck("eight hits a host block at a time: eight edges", e == 8u);
    clear();
    for (uint32_t k = 0; k < 16u; k++) hit_at(100u + k * 125u, k & 1u ? 0.3f : 0.9f);   /* (sixteenths, accents) */
    e = edges(2400);
    printf("sixteen hits, loud and soft: %u edges\n", e);
    hcheck("sixteenths, loud and soft: sixteen edges", e == 16u);
    clear();
    for (uint32_t i = RATE / 10u; i < RATE * 2u; i++) buf[i] = 0.5f * (float)sin(2.0 * 3.14159265358979 * 220.0 * i / RATE);
    e = edges(2400);
    printf("a held tone: %u edges\n", e);
    hcheck("a held tone: one hit, its start", e == 1u);
    clear();
    for (uint32_t i = RATE / 10u; i < RATE * 2u; i++) buf[i] = 0.5f * (float)sin(2.0 * 3.14159265358979 * 55.0 * i / RATE);
    e = edges(2400);
    printf("a held 55 Hz bass: %u edges\n", e);
    hcheck("a held 55 Hz bass: one", e == 1u);
    clear();
    hit_at(100, 0.8f), hit_at(120, 0.8f);
    hcheck("two hits 20 ms apart: one", edges(600) == 1u);
    {
        cord_t c = {0};
        uint32_t tr = 0;
        c.src = CS_HIT;
        hcheck("MODS' list: HIT its last but STAGES, named", cu_src_of(&c) == CU_NSRC - 1u - TESS_STAGES - TESS_BREATH && cu_src_at(CU_NSRC - 1u - TESS_STAGES - TESS_BREATH, &tr) == CS_HIT &&
                                                     !strcmp(cord_src_name(CS_HIT), "HIT"));
        uint8_t p[6] = {CS_HIT, 0, 0, 0, 0, 0};
        hcheck("a HIT cord: kept out of TSP_CORDS (the FM-1 doesn't know it)", xt_cord_out(p) == 1u);
    }
    printf(fails ? "cosmati hit test FAILED (%d)\n" : "cosmati hit test passed\n", fails);
    return fails != 0;
}
