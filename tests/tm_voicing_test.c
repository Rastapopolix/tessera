/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's chords and voices (B3, chord.c, midi_out.c): six-note chords (CHORD_MAX 6) and the new qualities
 * (9TH 11TH 13TH MIN9 DIM AUG M7B5 6/9) with their names; VOIC DROP2 / DROP3 and SPREAD (SCL > CHORD). Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#if !TESSERA_MIDI_ONLY || CHORD_MAX != 6
#error "tm_voicing_test.c: build as Tessera MIDI (TESSERA_MIDI_ONLY=1)"
#endif

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL "); } else printf("ok   "); printf(__VA_ARGS__); printf("\n"); } while (0)

/* the chord `mode` on note root of track 0 as it plays now -> its notes as text "48 52 55" and its name */
static uint32_t vt_chord(uint32_t mode, uint32_t root, char *notes, char *name)
{
    uint8_t out[CHORD_MAX];
    int32_t r;
    uint16_t mask;
    uint32_t n = chord_make_as(&trk[0], mode, root, out, &r, &mask), i;
    notes[0] = 0;
    for (i = 0; i < n; i++) sprintf(notes + strlen(notes), i ? " %u" : "%u", out[i]);
    chord_name(name, (uint32_t)r % 12u, mask);
    return n;
}

static void qualities(void)
{
    static const struct { uint8_t mode; const char *notes, *name; } Q[] = {
        {CH_9, "48 52 55 58 62", "C9"}, {CH_11, "48 55 58 62 65", "C11"}, {CH_13, "48 52 55 58 62 69", "C13"},
        {CH_MIN9, "48 51 55 58 62", "Cm9"}, {CH_DIM, "48 51 54", "Cdim"}, {CH_AUG, "48 52 56", "Caug"},
        {CH_M7B5, "48 51 54 58", "Cm7b5"}, {CH_69, "48 52 55 57 62", "C6/9"},
        {CH_DOM7, "48 52 55 58", "C7"}, {CH_ADD9, "48 52 55 62", "Cadd9"}, {CH_MAJ6, "48 52 55 57", "C6"},
    };
    char notes[40], name[12];
    for (uint32_t i = 0; i < sizeof Q / sizeof Q[0]; i++) {
        vt_chord(Q[i].mode, 48, notes, name);
        CHECK(!strcmp(notes, Q[i].notes) && !strcmp(name, Q[i].name), "%-5s on C3: %s (%s), want %s (%s)",
              N_CHRD[Q[i].mode], notes, name, Q[i].notes, Q[i].name);
    }
    trk[0].p[P_VOIC] = VC_BASS;                         /* +OCT on a six-note chord: the fifth goes, the root below */
    vt_chord(CH_13, 48, notes, name);
    CHECK(!strcmp(notes, "36 48 52 58 62 69"), "13TH +OCT: %s", notes);
    trk[0].p[P_VOIC] = VC_CLOSE;
    CHECK(sizeof N_CHRD / sizeof N_CHRD[0] == CH_N && !strcmp(N_CHRD[CH_69], "6/9"), "CHRD's names: %u", (unsigned)CH_N);
}

/* DROP2 / DROP3 (VOIC), SPREAD (SCL > CHORD's third knob, TX_CH_SPREAD) */
static void voicings(void)
{
    static const struct { uint8_t mode, voic, spread; const char *notes; } V[] = {
        {CH_MAJ7, VC_DROP2, 0, "43 48 52 59"}, {CH_MAJ7, VC_DROP3, 0, "40 48 55 59"}, {CH_MAJ, VC_DROP2, 0, "40 48 55"},
        {CH_MAJ, VC_DROP3, 0, "40 48 55"}, {CH_9, VC_DROP2, 0, "46 48 52 55 62"},
        {CH_MAJ, VC_CLOSE, 1, "48 52 67"}, {CH_MAJ, VC_CLOSE, 2, "48 64 79"}, {CH_MAJ7, VC_CLOSE, 3, "48 64 79 95"},
        {CH_MAJ7, VC_CLOSE, 1, "48 52 67 71"}, {CH_MAJ7, VC_DROP2, 1, "43 48 64 71"}, {CH_MAJ, VC_CLOSE, 0, "48 52 55"},
    };
    char notes[40], name[12];
    for (uint32_t i = 0; i < sizeof V / sizeof V[0]; i++) {
        trk[0].p[P_VOIC] = V[i].voic;
        tessera.ch_spread[0] = V[i].spread;
        vt_chord(V[i].mode, 48, notes, name);
        CHECK(!strcmp(notes, V[i].notes), "%s %s SPREAD %u: %s, want %s", N_CHRD[V[i].mode], N_VOIC[V[i].voic],
              V[i].spread, notes, V[i].notes);
    }
    trk[0].p[P_VOIC] = VC_CLOSE;
    tessera.ch_spread[0] = 0;
    trk[0].p[P_VOICE] = V_MONO;                         /* one voice: the root, whatever SPREAD says */
    tessera.ch_spread[0] = 2;
    CHECK(vt_chord(CH_MAJ7, 48, notes, name) == 1u && !strcmp(notes, "48"), "MONO with SPREAD: the root, %s", notes);
    trk[0].p[P_VOICE] = V_POLY;
    tessera.ch_spread[0] = 0;
    /* the page: SCL > CHORD's KNOB 3 turns SPREAD, its help is SPREAD's */
    song.sel = 0;
    go_page(GR_CHORD);
    turn(EN_K3, 1);
    turn(EN_K3, 1);
    CHECK(tessera.ch_spread[0] == 2u, "CHORD's KNOB 3: SPREAD %u", tessera.ch_spread[0]);
    help_find(2);
    CHECK(help.pid == PID_TESS(TX_CH_SPREAD), "CHORD's KNOB 3: SPREAD's help");
    turn(EN_K3, -5);
    CHECK(tessera.ch_spread[0] == 0u, "SPREAD back to OFF");
    turn(EN_K2, 9);
    CHECK(trk[0].p[P_VOIC] == VC_DROP3, "KNOB 2: VOIC up to DROP3 (%d)", trk[0].p[P_VOIC]);
    trk[0].p[P_VOIC] = VC_CLOSE;
}

int main(void)
{
    ui_power_on();
    trk[0].p[P_VOICE] = V_POLY;
    trk[0].p[P_ROOT] = 0;
    qualities();
    voicings();
    printf(fails ? "tm voicing test: %d FAILED\n" : "tm voicing test: ok\n", fails);
    return fails != 0;
}
