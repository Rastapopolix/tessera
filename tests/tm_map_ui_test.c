/* SPDX-License-Identifier: GPL-3.0-only */
/* GLO > MAP's page (ui_map.c over entries.c tessera_map): it opens drawn over the whole picture (no knob columns, as
 * LANDSCAPE), a row a track Entries moves and BED for the ANCHOR; stopped, the foot gives the piece's phrases and length;
 * KNOB 1 shows a cursor (from the column playing) and moves it a column a detent, the foot that column's, hidden 4 s after
 * it rests; KNOB 2 to 4 (and OCT- held, KNOB 4) a track, its cell in the letter there, the place's REPEAT, the energy; the
 * white keys pick tracks, OCT+ plays from there while it shows; playing, the foot the next phrase line where something changes; ENTRIES 0: ENTRIES OFF. The screen reader
 * says the foot in words. With an argument, the screens as PPM files there. Built as Tessera MIDI by tests/run_tests.sh */
#include <stdint.h>
static uint8_t in_pic;
static char seen[48][24];
static int32_t seen_y[48];
static uint32_t nseen;
static void seen_text(const char *s, int32_t x, int32_t y)
{
    uint32_t i;
    (void)x;
    for (i = 0; i < nseen; i++)
        if (seen_y[i] == y && !__builtin_strcmp(seen[i], s)) return;   /* (drawn twice: the screen's two halves) */
    if (nseen < 48u) {
        __builtin_strncpy(seen[nseen], s, 23);
        seen_y[nseen++] = y;
    }
}
#define MO_HOOK_PIC(on) (in_pic = (uint8_t)(on))
#define MO_HOOK_TEXT(s, x, y) (in_pic ? seen_text(s, x, y) : (void)0)
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <string.h>

#if !TESS_MAP
#error "tm_map_ui_test.c: build as Tessera MIDI (TESS_MAP)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)
static const char *dir;

static void redraw(void)
{
    nseen = 0;
    ui.force = 1;
    frame();
}
static const char *foot(void)                           /* the text drawn at y 101 */
{
    uint32_t i;
    for (i = 0; i < nseen; i++)
        if (seen_y[i] == 101) return seen[i];
    return "";
}
static int drew(const char *s, int32_t y)
{
    uint32_t i;
    for (i = 0; i < nseen; i++)
        if (seen_y[i] == y && !strcmp(seen[i], s)) return 1;
    return 0;
}
static void shot(const char *name)
{
    char p[256];
    FILE *f;
    uint32_t i;
    if (!dir) return;
    snprintf(p, sizeof p, "%s/%s.ppm", dir, name);
    if (!(f = fopen(p, "wb"))) return;
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        fputc((c >> 11) * 255 / 31, f), fputc((c >> 5 & 63) * 255 / 63, f), fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}
static int line_at(int32_t x)                           /* the cursor's dots at column x: lit in every gap between the rows */
{
    uint32_t r, n = 0;
    for (r = 1; r < 8u; r++)
        for (int32_t y = MAP_ROW0 + (int32_t)(r * MAP_DY) - 3; y <= MAP_ROW0 + (int32_t)(r * MAP_DY); y++)
            if (host_screen[y * 2 * 240 + x * 2] != host_screen[y * 2 * 240 + 119 * 2]) {   /* (119: past the map) */
                n++;
                break;
            }
    return n == 7u;
}
static void setup(void)
{
    static const uint8_t MODE[8] = {TESS_ENG_TURING, TESS_ENG_EUCLID, TESS_ENG_CHORD, TESS_ENG_MARKOV,
                                    TESS_ENG_TURING, TESS_ENG_GRIDS, TESS_ENG_CHORD, TESS_ENG_MARKOV};
    static const uint8_t ROLE[8] = {ET_BASS, ET_RHYTHM, ET_HARMONY, ET_MELODY, ET_AUTO, ET_RHYTHM, ET_ANCHOR, ET_MELODY};
    uint32_t tr;
    ui_power_on();
    tessera_reset();
    stop_transport();
    song.g[G_BPM] = 120;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        tessera.mode[tr] = MODE[tr];
        tessera.et_role[tr] = ROLE[tr];
        tessera.seed[tr] = (uint16_t)(1234u + tr * 77u);
        trk[tr].p[P_MUTE] = 0;
    }
    tessera.fc_form = 4, tessera.fc_phrase = 0;         /* AABA, 4-bar phrases */
    tessera.fc_rep[0] = 2, tessera.fc_rep[1] = 1, tessera.fc_rep[2] = 1, tessera.fc_rep[3] = 1;
    tessera.et_amount = 70, tessera.et_dwell = 1;
    tessera.pl_length = 2, tessera.pl_shape = PL_ARCH, tessera.pl_end = PL_END_STOP;   /* 2 minutes: 15 phrases */
}

int main(int argc, char **argv)
{
    char w[64];
    uint32_t i, rows = 0, cols = 0;
    dir = argc > 1 ? argv[1] : 0;
    setup();
    go_title("MAP");
    CHECK(str_eq(cur_page()->title, "MAP") && cur_page()->fam == FAM_GLO, "GLO > MAP: the page");
    frames(200);
    redraw();
    shot("map_stopped");
    for (i = 0; i < nseen; i++)                         /* (a track's number at the left of its row) */
        rows += seen[i][0] == 'T' && seen[i][1] >= '1' && seen[i][1] <= '8' && !seen[i][2] && seen_y[i] >= 28 &&
                (seen_y[i] - 28) % 9 == 0 && seen[i][1] != '7';
    CHECK(rows == 7u && drew("BED", 28 + 7 * 9) && drew("A", 11) && drew("EN", 19),
          "stopped: a row for each of the 7 tracks Entries moves (not the ANCHOR T7), BED for it, the FORM's A, the energy");
    for (i = 0; i < nseen; i++)                         /* (the knobs' columns would draw labels high on the page) */
        cols += seen_y[i] < 28 && seen[i][1] && strcmp(seen[i], "EN");
    CHECK(cols == 0u, "  no knob columns over it (%u texts above the rows but the letters and EN)", cols);
    CHECK(!strcmp(foot(), "15 PHRASES 2:00"), "  the foot: \"%s\"", foot());
    CHECK(sp_knob(0, w, sizeof w) && str_eq(w, "15 PHRASES, 2 MINUTES"), "  said: \"%s\"", w);

    turn(EN_K1, 1);                                     /* KNOB 1: the cursor, from column 1, a column on */
    redraw();
    shot("map_cursor");
    CHECK(mp.cur == 1 && !strncmp(foot(), "P2 A 0:08", 9), "KNOB 1: the cursor at phrase 2, the foot \"%s\"", foot());
    turn(EN_K1, 4);
    redraw();
    CHECK(mp.cur == 5 && !strncmp(foot(), "P6 ", 3), "  4 more: phrase 6, \"%s\"", foot());
    CHECK(sp_knob(0, w, sizeof w) && !strncmp(w, "PHRASE 6, SECTION A, 40 SECONDS", 31), "  said: \"%s\"", w);
    turn(EN_K1, -20);
    CHECK(mp.cur == 0, "  left past the start: the first column");
    redraw();
    shot("map_cursor_0");
    CHECK(!strncmp(foot(), "P1 A 0:00", 9) && line_at(MAP_X - 1) && !line_at(MAP_X + (int32_t)(MAP_W / mp_map.cols / 2u)),
          "  its line at the map's left edge, where 0:00 is (not in the column's middle)");
    frames(4200);
    redraw();
    CHECK(!strcmp(foot(), "15 PHRASES 2:00"), "  4 s after it rests: hidden (\"%s\")", foot());

    song.playing = 1;                                   /* playing at phrase 3: what comes next */
    fchain_play();
    entries_play();
    planner_play();
    bar_n = 9, beat_n = 0, beat_pos = 0;
    (void)fc_at(bar_n / fc_bars());
    frames(100);
    redraw();
    shot("map_playing");
    CHECK(mp_map.now == 2u, "playing: the map's phrase playing %u", mp_map.now + 1u);
    if (mp_map.next_p != 0xFFFFFFFFu) {
        char want[24];
        snprintf(want, sizeof want, "%u BAR", mp_map.next_p * 4u - 9u);
        CHECK(!strncmp(foot(), want, strlen(want)), "  the foot, the next change: \"%s\"", foot());
    } else
        CHECK(!strcmp(foot(), "NO CHANGE AHEAD"), "  the foot: \"%s\"", foot());
    turn(EN_K1, 1);
    CHECK(mp.cur == 3, "  KNOB 1 playing: the cursor from the phrase playing, a column on (%d)", (int)mp.cur);
    frames(4200);

    song.playing = 0;
    tessera.et_amount = 0;                              /* ENTRIES 0: nothing moves */
    frames(100);
    redraw();
    CHECK(!strcmp(foot(), "ENTRIES OFF"), "ENTRIES 0: \"%s\"", foot());
    setup();                                            /* editing at the cursor */
    track_select(0);
    go_title("MAP");
    frames(200);
    {
        uint32_t k, n0 = mp_map.n;
        int32_t oct0 = song.octave;
        turn(EN_K3, 1);
        CHECK(map_cur_on() && !tessera.et_grid[0], "KNOB 3, the cursor hidden: shown, nothing changed (\"%s\")", foot());
        frames(10200);
        turn(EN_K4, 1);
        redraw();
        CHECK(tessera.fc_rep[0] == 2u && !strcmp(foot(), "A PLAYS 2 PHRASES"), "KNOB 4 likewise: \"%s\"", foot());
        turn(EN_K1, 3);                                 /* (A A A B A ..: phrase 4, B) */
        redraw();
        CHECK(map_let((uint32_t)mp.cur) == 1u, "KNOB 1 to the B, \"%s\"", foot());
        turn(EN_K2, 1);
        CHECK(mp.pick && song.sel == 0u, "KNOB 2: the selected track picked first");
        turn(EN_K2, 1), turn(EN_K2, 1), turn(EN_K2, 1);
        redraw();
        CHECK(song.sel == 3u && !strcmp(foot(), "P4 B 0:24 T4 AUTO"), "  3 down: \"%s\"", foot());
        turn(EN_K3, 2);
        redraw();
        shot("map_cell");
        CHECK(!strcmp(foot(), "P4 B 0:24 T4 OUT") && tessera.et_grid[1] == ET_G_OUT << 6 && !tessera.et_grid[0] && !tessera.et_grid[2],
              "KNOB 3: T4 OUT in B alone, \"%s\"", foot());
        for (i = 0, k = 0; i < mp_map.cols; i++) k += map_let(i) == 1u && !(mp_map.out[i] >> 3 & 1u);
        CHECK(!k, "  and the map has it out in every B");
        CHECK(sp_knob(2, w, sizeof w) && !strcmp(w, "PHRASE 4, SECTION B, 24 SECONDS, T4 OUT"), "  said: \"%s\"", w);
        turn(EN_K3, 5);
        CHECK((tessera.et_grid[1] >> 6 & 3u) == ET_G_FADE, "  turned on: FADE, the last");
        turn(EN_K2, 9);
        redraw();
        CHECK(song.sel == 6u && drew("BED", 28 + 7 * 9), "KNOB 2 to the end: the ANCHOR T7, its row BED (T%u)", song.sel + 1u);
        turn(EN_K4, 1);
        redraw();
        CHECK(!strcmp(foot(), "B PLAYS 2 PHRASES") && tessera.fc_rep[2] == 2u, "KNOB 4: B's place, \"%s\" (rep %u)", foot(), tessera.fc_rep[2]);
        (void)n0;
        tap_key(white(1));
        redraw();
        CHECK(song.sel == 1u && !gates(), "white key 2: T2 picked, no note (\"%s\")", foot());
        trk[2].p[P_MUTE] = 0;
        CHECK(oct_enter_ok(), "OCT+ lit: it plays from here");
        press(B_OCTUP);
        CHECK(transport_req == 4u && song.octave == oct0 && !map_cur_on(), "OCT+: play from the cursor asked, the cursor hidden");
        stop_transport();
        tap_key(white(1));
        CHECK(!mp.t || !map_cur_on(), "  the cursor hidden: the keys are notes again");
        tessera.pl_shape = PL_USER;
        frames(100);
        turn(EN_K1, 14);
        btn_down(B_OCTDN);
        frames(50);
        turn(EN_K4, -5);
        redraw();
        shot("map_energy");
        CHECK(tessera.pl_user[7] < 10u + 1u && !strncmp(foot(), "ENERGY 8 OF 8: ", 15), "OCT- and KNOB 4, SHAPE USER: \"%s\"", foot());
        btn_up(B_OCTDN);
        frames(50);
        CHECK(str_eq(cur_page()->title, "MAP"), "  OCT- let go: still on MAP");
        tessera.pl_shape = PL_ARCH;
        btn_down(B_OCTDN);
        k = tessera.pl_user[7];
        turn(EN_K4, 3);
        btn_up(B_OCTDN);
        frames(50);
        CHECK(tessera.pl_user[7] == k, "  SHAPE ARCH: nothing set");
        tessera.fc_form = 0;
        frames(10200);
        turn(EN_K4, 1), turn(EN_K4, 1);
        CHECK(tessera.fc_rep[0] == 2u, "FORM OFF: KNOB 4 sets nothing");
    }
    puts(fails ? "tm map ui test: FAILED" : "tm map ui test: ok");
    return fails != 0;
}
