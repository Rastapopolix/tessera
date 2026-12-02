/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's grid (grid.c): with none plugged in nothing is sent; a grid gets every LED at first, then only the
 * half rows that changed, as whole level-row messages (0x1B x y, 8 levels two to a byte, the first high); the drum
 * lanes: a hit lit, an accent and the playing step brighter, past LEN dark; a press (0x21 x y) toggles the lane's hit
 * at the step of the page, the system's answers passed over, a message split over packets put
 * together; the overview (any other track selected): step tracks' notes set and taken away, ties, mutes, a drum
 * track's steps, a generator's played steps (read only); a press selects the row's track (a drum track's: its lanes);
 * a pad held and a later one pressed: the note's length. Built as Tessera MIDI by
 * tests/run_tests.sh (the USB side, the grid on the host: tests/usb_host_test.c, UH_CDC) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY
#error "tm_grid_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static uint8_t led[8][16];                              /* the grid's LEDs as the messages set them */
static uint32_t msgs, bad, now = 1000;
static void take(void)                                  /* TIMER5's turns: packets of whole rows */
{
    uint8_t b[64];
    uint32_t n, i, k;
    while ((n = grid_take(b, sizeof b)) != 0) {
        if (n % 35u) bad++;
        for (i = 0; i + 35u <= n; i += 35u, msgs++) {
            if (b[i] != 0x1Au || b[i + 1] % 8u || b[i + 1] > 8u || b[i + 2]) { bad++; continue; }
            for (k = 0; k < 64u; k++)
                led[k / 8u][b[i + 1] + k % 8u] = (uint8_t)(k & 1u ? b[i + 3 + k / 2u] & 15u : b[i + 3 + k / 2u] >> 4);
        }
    }
}
static void tick(void) { now += 10; grid_task(now); take(); }
static void say(const uint8_t *b, uint32_t n) { grid_in(b, n); }
static void gpress(uint32_t x, uint32_t y) { uint8_t b[6] = {0x21, (uint8_t)x, (uint8_t)y, 0x20, (uint8_t)x, (uint8_t)y}; say(b, 6); }
static uint32_t lit(void) { uint32_t n = 0; for (uint32_t y = 0; y < 8u; y++) for (uint32_t x = 0; x < 16u; x++) n += led[y][x] != 0; return n; }
static int hit(const track_t *t, uint32_t i, uint32_t l) { return step_lanes(&t->step[i]) >> l & 1u; }

static void setup(void)
{
    for (uint32_t k = 0; k < NTRK; k++) {
        trk[k].eng_req = ENGI_FM6;
        memset(trk[k].step, 0, sizeof trk[k].step);
        trk[k].p[P_SLEN] = 16;
    }
    trk[2].eng_req = ENGI_DRUM;
    memset(tessera.mode, 0, sizeof tessera.mode);
    song.sel = 2; ui.bank = 0; song.playing = 0;
    for (uint32_t i = 0; i < 16u; i += 4u) trk[2].step[i].time = ST_NOTE, trk[2].step[i].hit = 1;   /* (kicks on 1 5 9 13) */
    memset(led, 0xEE, sizeof led);
    msgs = bad = 0;
}

int main(void)
{
    track_t *t = &trk[2];
    ui_power_on();
    setup();
    uh_grid = 0;
    tick(); tick();
    CHECK(!msgs && !grid_wants(), "no grid: nothing sent");
    uh_grid = 1;
    tick();
    CHECK(msgs == 2u && !bad, "a grid: both quads at first (%u)", msgs);
    CHECK(led[0][0] == 9 && led[0][4] == 9 && led[0][12] == 9 && lit() == 4u, "kicks lit on lane 1, the rest dark (%u)", lit());
    msgs = 0; tick();
    CHECK(!msgs, "nothing changed: nothing sent");

    gpress(2, 1);
    msgs = 0; tick();
    CHECK(hit(t, 2, 1) && !hit(t, 3, 1), "a press: lane 2's hit at step 3");
    CHECK(msgs == 1u && led[1][2] == 9, "  its quad sent alone (%u)", msgs);
    CHECK(ui.lane == 1 && ui.cursor == 2, "  the selected track: lane and cursor follow");
    gpress(2, 1);
    tick();
    CHECK(!hit(t, 2, 1) && !led[1][2], "  pressed again: off");

    {   /* a press split over two packets, after a system answer (/sys/size: 0x03 16 8) */
        uint8_t a[4] = {0x03, 16, 8, 0x21}, b[2] = {5, 3};
        say(a, 4); say(b, 2);
        tick();
        CHECK(hit(t, 5, 3) && led[3][5] == 9, "a press split over packets, after the system's answer");
    }

    t->step[4].acc = 1;
    tick();
    CHECK(led[0][4] == 15, "an accent brighter");
    song.playing = 1; t->seq_idx = 8;
    tick();
    CHECK(led[0][8] == 15 && led[1][8] == 3 && led[7][8] == 3 && led[1][7] == 0, "the playing step: its column dim, its hit bright");
    song.playing = 0;
    tick();
    CHECK(led[1][8] == 0 && led[0][8] == 9, "  stopped: as before");

    t->p[P_SLEN] = 8;
    tick();
    CHECK(!led[0][8] && !led[0][12], "past LEN dark");
    gpress(12, 0);
    tick();
    CHECK(t->step[12].hit == 1, "  a press past LEN: nothing (the step kept)");
    t->p[P_SLEN] = 32;
    ui.bank = 1;
    tick();
    CHECK(lit() == 0u, "the panel's page 2: steps 17..32 (empty)");
    gpress(0, 6);
    tick();
    CHECK(hit(t, 16, 6) && led[6][0] == 9, "  a press there: step 17");
    ui.bank = 0;
    t->p[P_SLEN] = 16;

    song.sel = 0;                                       /* (a synth track selected: the overview) */
    tick();
    CHECK(led[2][0] == 9 && led[2][5] == 9 && !led[2][1] && !led[0][0] && lit() == 5u,
          "a synth track selected: the overview, the drum track's steps with hits on row 3 (%u)", lit());
    gpress(3, 0);
    tick();
    CHECK(trk[0].step[3].time == ST_NOTE && trk[0].step[3].n == 1 && trk[0].step[3].note[0] == last_note && led[0][3] == 9,
          "  a press on a step track: a note (the last one, %u)", trk[0].step[3].note[0]);
    CHECK(ui.cursor == 3, "  the selected track's cursor follows");
    gpress(3, 0);
    tick();
    CHECK(trk[0].step[3].time != ST_NOTE && !led[0][3], "  again: gone");
    trk[0].step[6].time = ST_NOTE, trk[0].step[6].n = 1, trk[0].step[6].note[0] = 48, trk[0].step[7].time = ST_TIE;
    tick();
    CHECK(led[0][6] == 9 && led[0][7] == 4, "  a tie dimmer");
    gpress(7, 0);
    tick();
    CHECK(trk[0].step[6].time != ST_NOTE && trk[0].step[7].time != ST_TIE && !led[0][6], "  a press on the tie: the whole note gone");
    trk[3].step[2].time = ST_NOTE, trk[3].step[2].n = 1, trk[3].step[2].note[0] = 50, trk[3].p[P_MUTE] = 1;
    tick();
    CHECK(led[3][2] == 3, "  a muted track dim");
    trk[3].p[P_MUTE] = 0;
    {   /* a press selects the row's track; a pad held, a later pad of its row: the held note's length */
        uint8_t d1[3] = {0x21, 2, 3}, u1[3] = {0x20, 2, 3}, d2[3] = {0x21, 5, 3}, u2[3] = {0x20, 5, 3}, d3[3] = {0x21, 3, 3};
        say(d1, 3);
        tick();
        CHECK(song.sel == 3u && step_on(&trk[3].step[2]), "  a press on track 4's row: track 4 selected, its note kept while held");
        say(d2, 3); say(u2, 3); say(u1, 3);
        tick();
        CHECK(step_on(&trk[3].step[2]) && trk[3].step[3].time == ST_TIE && trk[3].step[5].time == ST_TIE &&
              trk[3].step[6].time != ST_TIE && led[3][5] == 4 && led[3][2] == 9, "  held, a later pad: the note lasts to it (ties), kept");
        say(d1, 3); say(d3, 3); say(u1, 3);
        tick();
        CHECK(trk[3].step[3].time == ST_TIE && trk[3].step[4].time != ST_TIE && !led[3][4], "  shorter the same way");
        gpress(3, 3);
        tick();
        CHECK(!step_on(&trk[3].step[2]) && trk[3].step[3].time != ST_TIE && !led[3][2], "  a tap on it: the whole note gone");
        song.sel = 0;
    }
    gpress(4, 2);
    tick();
    CHECK(!hit(t, 4, 1) && hit(t, 4, 0) && song.sel == 2u && led[0][0] == 9 && led[0][4] == 15,
          "  a press on a drum track's row: its steps kept, the track selected, its lanes shown");
    song.sel = 0;
    tessera.mode[1] = TESS_ENG_TURING;
    trk[1].seq_idx = 9;
    tm_gate(&trk[1], 60, 1);
    tm_gate(&trk[1], 60, 0);
    tick();
    CHECK((tm_played[1] >> 9 & 1u) && led[1][9] == 9, "  a generator: the steps it played lit");
    gpress(9, 1);
    tick();
    CHECK(!trk[1].step[9].n && !led[1][8] && song.sel == 1u, "  a press there: no note (read only), the track selected");
    song.sel = 0;
    song.playing = 1; trk[1].seq_idx = 7;
    tick();
    CHECK(!(tm_played[1] >> 8 & 1u) && led[1][7] == 3 && led[1][9] == 9, "  playing: the step ahead cleared, the playing step dim");
    song.playing = 0; trk[1].seq_idx = 0; tm_played[1] = 0; tessera.mode[1] = TESS_ENG_OFF;
    t->eng_req = ENGI_FM6;
    song.sel = 2;
    tick();
    CHECK(lit() == 5u && led[2][0] == 9, "no drum track at all: the overview (%u)", lit());
    t->eng_req = ENGI_DRUM;

    uh_grid = 0;
    tick();
    uh_grid = 1;
    msgs = 0;
    tick();
    CHECK(msgs == 2u && !bad, "unplugged and back: both quads again (%u)", msgs);
    printf(fails ? "tm grid test: %d FAILED\n" : "tm grid test: ok\n", fails);
    return fails != 0;
}
