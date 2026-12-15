/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's AUDIO CLK (midi_out.c ac_clock, ac_render; MIDI SETUP > AUDIO CLK): clock pulses on the headphone
 * jack's left while playing (1/4, PO, 1/16, 24 a beat), a reset on PLAY (or the clock) on its right, WIDTH ms each,
 * INV negative; OFF and stopped: silence. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_aclk_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static int32_t blk_out[2u * CTL];
/* the pulses each channel had in so many blocks (rising edges), their samples high, any sample neither 0 nor v */
static uint32_t edges[2], high[2], odd, pos, first_edge, last_edge, gap_min = ~0u, gap_max;   /* (pos: samples played) */
static int32_t was[2];
static void blocks(uint32_t n, int32_t v)
{
    while (n--) {
        mix_block(blk_out, CTL);
        for (uint32_t i = 0; i < CTL; i++)
            for (uint32_t c = 0; c < 2u; c++) {
                int32_t x = blk_out[2u * i + c];
                if (x && x != v) odd++;
                if (x == v) high[c]++;
                if (x == v && was[c] != v) {
                    edges[c]++;
                    if (!c && edges[0] > 1u) {
                        uint32_t g = pos + i - last_edge;
                        if (g < gap_min) gap_min = g;
                        if (g > gap_max) gap_max = g;
                    }
                    if (!c) last_edge = pos + i;
                }
                was[c] = x;
            }
        pos += CTL;
    }
}
static void count_clear(void) { edges[0] = edges[1] = high[0] = high[1] = odd = gap_max = 0; gap_min = ~0u; }
static uint32_t secs(uint32_t s) { return s * FS / CTL; }   /* (blocks in s seconds) */
static void play(void) { transport_req = 1; }
static void stop(void) { transport_req = 2; blocks(4, 32767); stop_transport(); blocks(16, 32767); was[0] = was[1] = 0; }

int main(void)
{
    ui_power_on();
    song.g[G_BPM] = 120; song.g[G_CLOCK] = 0;
    blocks(64, 32767);
    count_clear();
    play();
    blocks(secs(1), 32767);
    CHECK(!edges[0] && !edges[1] && !odd, "OFF: the headphone jack silent while playing");
    stop();

    ac_rate = AC_16; ac_right = AC_R_RESET; ac_width = 5; ac_inv = 0;
    count_clear();
    play();
    blocks(secs(2), 32767);                             /* (120 BPM, 1/16: 8 a second) */
    CHECK(edges[0] >= 16u && edges[0] <= 17u && edges[1] == 1u && !odd,
          "1/16 at 120: %u pulses left in 2 s (16), %u reset right (1)", edges[0], edges[1]);
    CHECK(high[0] >= edges[0] * 5u * (FS / 1000u) - 2u && high[0] <= edges[0] * 5u * (FS / 1000u),
          "  WIDTH 5 ms: %u samples high for %u pulses", high[0], edges[0]);
    CHECK(gap_min + 2u >= FS / 8u && gap_max <= FS / 8u + 2u, "  evenly spaced: %u..%u samples apart (%u)", gap_min, gap_max,
          FS / 8u);
    stop();
    count_clear();
    blocks(secs(1), 32767);
    CHECK(!edges[0] && !edges[1], "stopped: no pulses");

    ac_rate = AC_PO; ac_right = AC_R_CLOCK; count_clear();
    play();
    blocks(secs(2), 32767);                             /* (PO: two a beat, 4 a second) */
    CHECK(edges[0] >= 8u && edges[0] <= 9u && edges[1] == edges[0], "PO: %u left, %u right (the clock too)", edges[0], edges[1]);
    stop();

    ac_rate = AC_24; ac_right = AC_R_OFF; ac_width = 2; count_clear();
    play();
    blocks(secs(1), 32767);                             /* (24 PPQN: 48 a second) */
    CHECK(edges[0] >= 48u && edges[0] <= 49u && !edges[1], "24 PPQN: %u left in 1 s (48), the right silent", edges[0]);
    stop();

    ac_rate = AC_Q; ac_inv = 1; ac_width = 10; count_clear();
    play();
    blocks(secs(2), -32767);                            /* (1/4: 2 a second) */
    CHECK(edges[0] >= 4u && edges[0] <= 5u && !odd, "1/4, INV: %u negative pulses in 2 s (4)", edges[0]);
    stop();

    {   /* the page: MIDI SETUP > AUDIO CLK's knobs */
        char b[8];
        ac_rate = AC_OFF; ac_knob(0, 1); ac_knob(0, 1);
        ac_knob(2, -30); ac_knob(3, 1);
        CHECK(ac_rate == AC_PO && !strcmp(ac_value(0, b), "PO") && ac_width == 1 && !strcmp(ac_value(2, b), "1MS") &&
                  ac_inv && !strcmp(ac_value(3, b), "ON"),
              "the knobs: RATE PO, WIDTH 1 ms (clamped), INV ON");
        ac_knob(1, 5);
        CHECK(ac_right == AC_R_OFF && !strcmp(ac_value(1, b), "OFF"), "  RIGHT stops at OFF");
        uint32_t seen = 0;
        for (uint32_t i = 0; i < NPAGES; i++) seen += str_eq(PAGES[i].title, "AUDIO CLK") && tm_fx_at(i) != 0u;
        CHECK(seen == 1u, "  AUDIO CLK is one of MIDI SETUP's pages");
    }
    {                                                   /* the device's settings (settings_persist.c ACLK_TAG) */
        persist_t p;
        memset(&p, 0, sizeof p);
        ac_rate = AC_16; ac_right = AC_R_CLOCK; ac_width = 17; ac_inv = 1;
        settings_export(&p);
        ac_rate = AC_OFF; ac_right = AC_R_RESET; ac_width = 5; ac_inv = 0;
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        CHECK(ac_rate == AC_16 && ac_right == AC_R_CLOCK && ac_width == 17 && ac_inv == 1,
              "saved: 1/16, CLOCK, 17 MS, INV, back at power-on");
        memset(&p, 0, sizeof p);
        p.magic = PERSIST_MAGIC; settings_import(&p, (int)sizeof p);
        CHECK(ac_rate == AC_OFF && ac_right == AC_R_RESET && ac_width == 5 && !ac_inv, "untagged: OFF, RESET, 5 MS, OFF");
        p.favorites.factory[1][0] = 0xA0u | 7u << 2;    /* (a RATE past 24: not trusted) */
        p.favorites.factory[1][1] = 0x40u | 5u;
        settings_import(&p, (int)sizeof p);
        CHECK(ac_rate == AC_OFF && ac_width == 5, "a bad RATE: the defaults");
    }
    printf(fails ? "tm aclk test: %d FAILED\n" : "tm aclk test: ok\n", fails);
    return fails != 0;
}
