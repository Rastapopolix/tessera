/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's FEEL, NUDGE and PITCH pictures (ui_mono.c mo_pic_feel / _nudge / _pitch): the words under them, which
 * the screen reader says too (midi_out.c mfx_feel_words / _nudge_words / _pitch_words), match what mfx_tick, mo_lead
 * and mfx_on do: STRUM's spread over a four-note chord (STRUM CURVE keeps the total), DIR, HUMAN's lateness, NUDGE
 * early or late; LOW..HIGH's octave fold and DOUBLE (a drum track: neither). Built as Tessera MIDI by
 * tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
#include <string.h>

#if !TESSERA_MIDI_ONLY
#error "tm_feel_pic_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

static const char *feel(uint32_t line)
{
    static char b[2][32];
    mfx_feel_words(&trk[0], line, b[line], sizeof b[line]);
    return b[line];
}
static const char *pitch(uint32_t line)
{
    static char b[2][32];
    mfx_pitch_words(&trk[0], line, b[line], sizeof b[line]);
    return b[line];
}
static const char *nudge(uint32_t line)
{
    static char b[2][32];
    mfx_nudge_words(&trk[0], line, b[line], sizeof b[line]);
    return b[line];
}

int main(void)
{
    track_t *t = &trk[0];
    char w[40];
    int32_t g;
    ui_power_on();
    tessera_reset();
    song.sel = 0;

    t->p[P_MSTRUM] = 0; t->p[P_MHUMAN] = 0;
    CHECK(!strcmp(feel(0), "ALL AT ONCE") && !feel(1)[0], "FEEL: STRUM 0, all at once, no HUMAN line (\"%s\")", feel(0));
    t->p[P_MSTRUM] = 40; t->p[P_MSDIR] = 0; t->p[P_MSCURVE] = 127;
    g = (int32_t)time_ms_x10(40);
    snprintf(w, sizeof w, "UP OVER %dMS", (3 * g + 5) / 10);
    CHECK(!strcmp(feel(0), w), "  STRUM 40 UP: \"%s\" (three gaps of mfx_strum's)", feel(0));
    CHECK((int32_t)mfx_strum(40) == g * 441 / 100 && mfx_strum_at10(t, 1) == g, "  the gap as mfx_tick takes it");
    t->p[P_MSCURVE] = 227;
    CHECK(mfx_strum_at10(t, 3) == 3 * g && mfx_strum_at10(t, 1) < g && mfx_strum_at10(t, 2) < 2 * g &&
          mfx_strum_at10(t, 1) >= 0, "  STRUM CURVE: the same total, the middle notes moved, never backwards");
    t->p[P_MSDIR] = 1;
    CHECK(!strncmp(feel(0), "DOWN OVER ", 10), "  DIR DOWN: \"%s\"", feel(0));
    t->p[P_MSDIR] = 2;
    CHECK(!strncmp(feel(0), "RANDOM, ", 8), "  DIR RAND: \"%s\"", feel(0));
    t->p[P_MHUMAN] = 50;
    CHECK(!strcmp(feel(1), "UP TO 10MS LATE"), "  HUMAN 50: \"%s\" (mfx_on: HUMAN %% of 20 ms)", feel(1));

    t->p[P_MNUDGE] = 0;
    CHECK(!strcmp(nudge(0), "ON THE BEAT") && !nudge(1)[0], "NUDGE 0: \"%s\"", nudge(0));
    t->p[P_MNUDGE] = 7;
    CHECK(!strcmp(nudge(0), "7MS LATE") && !nudge(1)[0], "  NUDGE 7: \"%s\"", nudge(0));
    t->p[P_MNUDGE] = -12;
    CHECK(!strcmp(nudge(0), "12MS EARLY") && !strcmp(nudge(1), "THE OTHERS WAIT"), "  NUDGE -12: \"%s\", \"%s\"",
          nudge(0), nudge(1));

    ui.home = 0; go_title("FEEL");
    CHECK(cur_page()->id[0] == P_MSTRUM, "FEEL page found");
    frame();                                            /* (drawn: the picture) */
    sp_buf[0] = 0; sp_screen();
    CHECK(strstr(sp_buf, "UP TO 10MS LATE") != 0 && strstr(sp_buf, "RANDOM, ") != 0, "  the screen reader says both lines");
    ui.home = 0; go_title("NUDGE");
    CHECK(cur_page()->id[0] == P_MNUDGE, "NUDGE page found");
    frame();
    sp_buf[0] = 0; sp_screen();
    CHECK(strstr(sp_buf, "12MS EARLY, THE OTHERS WAIT") != 0, "  the screen reader says \"12MS EARLY, THE OTHERS WAIT\"");

    t->p[P_MRLO] = 0; t->p[P_MRHI] = 127; t->p[P_MDBL] = 0;
    CHECK(!drum_track(t), "PITCH: track 1 melodic");
    CHECK(!strcmp(pitch(0), "NOTES AS PLAYED") && !pitch(1)[0], "  LOW 0, HIGH 127: \"%s\"", pitch(0));
    t->p[P_MRLO] = 36; t->p[P_MRHI] = 72;
    CHECK(!strcmp(pitch(0), "FOLDS INTO C2..C5"), "  LOW 36, HIGH 72: \"%s\"", pitch(0));
    CHECK(mfx_range(t, 90u) == 66u && mfx_range(t, 20u) == 44u && mfx_range(t, 60u) == 60u,
          "  mfx_range folds 90 to 66, 20 to 44 (inside LOW..HIGH)");
    t->p[P_MRLO] = 60; t->p[P_MRHI] = 65;
    CHECK(!strcmp(pitch(0), "UNDER AN OCTAVE") && mfx_range(t, 68u) == 68u, "  under an octave: \"%s\" (68 stays out, above HIGH)",
          pitch(0));
    t->p[P_MDBL] = 12; t->p[P_MDVEL] = 80;
    CHECK(!strcmp(pitch(1), "DOUBLE +12 AT 80%"), "  DOUBLE 12, VEL 80: \"%s\"", pitch(1));
    t->p[P_MDBL] = -7;
    CHECK(!strcmp(pitch(1), "DOUBLE -7 AT 80%"), "  DOUBLE -7: \"%s\"", pitch(1));
    ui.home = 0; go_title("PITCH");
    CHECK(cur_page()->id[0] == P_MDBL, "PITCH page found");
    frame();
    sp_buf[0] = 0; sp_screen();
    CHECK(strstr(sp_buf, "UNDER AN OCTAVE, DOUBLE -7 AT 80%") != 0, "  the screen reader says both lines");
    t->eng_req = ENGI_DRUM;
    CHECK(drum_track(t) && !strcmp(pitch(0), "DRUMS AS PLAYED") && !pitch(1)[0], "  a drum track: \"%s\"", pitch(0));
    frame();
    printf(fails ? "tm feel pic test: %d FAILED\n" : "tm feel pic test: ok\n", fails);
    return fails != 0;
}
