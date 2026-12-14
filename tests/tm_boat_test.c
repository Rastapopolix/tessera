/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's LANDSCAPE boat (ui_land.c land_boat, over form_chain.c tessera_section_way): a CHAIN of AABA,
 * 16-bar phrases, A 2 and 1 (a 48-bar section): at bar 21 the boat under way (as far across as the section has
 * played), drawn (the picture with FORM OFF lacks it), its lantern dark; at bar 48 near the right, its lantern lit;
 * stopped, none. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <string.h>

#if !TESSERA_MIDI_ONLY
#error "tm_boat_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)
static uint16_t shot[240 * 240];

static void at_bar(uint32_t b)
{
    tessera.fc_form = 4, tessera.fc_phrase = 2;
    tessera.fc_rep[0] = 2, tessera.fc_rep[1] = 1, tessera.fc_rep[2] = 2, tessera.fc_rep[3] = 2;
    song.playing = 1;
    fchain_play();
    bar_n = b, beat_n = 2, beat_pos = 0;
    (void)fc_at(bar_n / fc_bars());
}

int main(void)
{
    uint32_t i, diff = 0, still = 0;
    ui_power_on();
    tessera_reset();
    go_title("LANDSCAPE");
    at_bar(20);
    frames(400);
    CHECK(land.bw > 400 && land.bw < 470 && !land.blit, "bar 21 of 48: the boat %d of 1024 across, its lantern dark",
          (int)land.bw);
    memcpy(shot, host_screen, sizeof shot);
    tessera.fc_form = 0;                                /* FORM OFF: no boat */
    frames(400);
    CHECK(land.bw == -1, "FORM OFF: no boat");
    for (i = 0; i < 240u * 240u; i++) diff += shot[i] != host_screen[i];
    memcpy(shot, host_screen, sizeof shot);
    frames(400);                                        /* (the scene alone over the same time: what moves anyway) */
    for (i = 0; i < 240u * 240u; i++) still += shot[i] != host_screen[i];
    CHECK(diff > still + 40u && diff < 3000u, "  the boat drawn: %u pixels changed with it, %u without", diff, still);
    at_bar(47);
    frames(400);
    CHECK(land.bw > 1000 && land.blit, "bar 48, the section's last: near the right (%d), the lantern lit", (int)land.bw);
    song.playing = 0;
    frames(400);
    CHECK(land.bw == -1, "stopped: none");
    puts(fails ? "tm boat test: FAILED" : "tm boat test: ok");
    return fails != 0;
}
