/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's microtonal notes out (midi_out.c midi_out_note1): a 19EDO track's degrees go out as the nearest
 * semitone, on a MONO or LEGATO track with a pitch bend for the rest, always before its note; BEND RANGE scales it;
 * the bend goes back to the centre after the last note and at STOP; POLY sends the nearest semitone, no bend; a
 * 12-note scale sends no bend at all. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
typedef struct { uint32_t at; uint8_t st, d1, d2; } ev_t;
static ev_t got[2048];
static uint32_t ngot, clock_s;
static void drain(void)
{
    for (; mo_r != mo_w; mo_r++) {
        uint32_t e = midi_out_q[mo_r % MQ];
        if (ngot < 2048u) { got[ngot].at = clock_s; got[ngot].st = (uint8_t)(e >> 8); got[ngot].d1 = (uint8_t)(e >> 16);
                            got[ngot].d2 = (uint8_t)(e >> 24); ngot++; }
    }
}
static void run(uint32_t samples) { while (samples) { uint32_t n = samples < 32u ? samples : 32u; mfx_tick(n); clock_s += n; drain(); samples -= n; } }
static int is_on(const ev_t *e) { return (e->st & 0xF0u) == 0x90u && e->d2; }
static int is_off(const ev_t *e) { return (e->st & 0xF0u) == 0x80u || ((e->st & 0xF0u) == 0x90u && !e->d2); }
static int is_bend(const ev_t *e) { return (e->st & 0xF0u) == 0xE0u; }
static uint32_t nbends(void) { uint32_t i, n = 0; for (i = 0; i < ngot; i++) n += is_bend(&got[i]); return n; }
static int balanced(void)
{
    int on[128] = {0};
    for (uint32_t i = 0; i < ngot; i++) {
        if (is_on(&got[i])) on[got[i].d1]++;
        else if (is_off(&got[i]) && on[got[i].d1]) on[got[i].d1]--;
    }
    for (int n = 0; n < 128; n++) if (on[n]) return 0;
    return 1;
}
/* each on's pitch as the synth hears it: its note and the channel's bend then, 1/10000 semitone, range st */
static uint32_t heard(int32_t *pitch, uint32_t max, int32_t range, int32_t *bend_end)
{
    int32_t bend = 8192;
    uint32_t i, c = 0;
    for (i = 0; i < ngot; i++) {
        if (is_bend(&got[i])) bend = got[i].d1 | got[i].d2 << 7;
        else if (is_on(&got[i]) && c < max) pitch[c++] = got[i].d1 * 10000 + (bend - 8192) * range * 10000 / 8192;
    }
    *bend_end = bend;
    return c;
}
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }
static void fresh(track_t *t, uint32_t voice)
{
    midi_out_flush(0); drain(); run(64); ngot = 0;
    t->p[P_VOICE] = (int16_t)voice;
}
int main(void)
{
    track_t *t = &trk[0];
    int32_t p[64], end, worst;
    uint32_t i, n;
    char line[96];
    ui_power_on();
    usb.config = 1;
    settings_midi_out = MIDI_OUT_ALL;
    t->p[P_SCALE] = 26;                                 /* 19EDO */
    t->p[P_ROOT] = 0; t->p[P_TRANS] = 0;
    mcheck("19EDO is a microtonal scale (its degrees the notes)", micro_active(t));

    /* MONO, BEND RANGE 2: two octaves of degrees, one after another */
    fresh(t, V_MONO);
    for (i = 0; i < 38u; i++) {
        midi_out_note(t, 50u + i, 100); drain(); run(2000);
        midi_out_note(t, 50u + i, 0); drain(); run(2000);
    }
    run(4000);
    n = heard(p, 64, 2, &end);
    for (i = 0, worst = 0; i < n; i++) {
        int32_t e = p[i] - micro_pitch(t, (int32_t)(50u + i));
        if (e < 0) e = -e;
        if (e > worst) worst = e;
    }
    snprintf(line, sizeof line, "MONO 19EDO: each degree heard at its pitch (worst %d.%02d cents off)", (int)(worst / 100), (int)(worst % 100));
    mcheck(line, n == 38u && worst <= 150);
    mcheck("  every note within MIDI's semitones of its degree, every note ends", balanced());
    mcheck("  the bend back at the centre after the last note", end == 8192);
    {
        int ok = 1;                                     /* the bend goes out before its note, never between on and off */
        int32_t sounding = -1;
        for (i = 0; i < ngot; i++) {
            if (is_on(&got[i])) sounding = got[i].d1;
            else if (is_off(&got[i]) && got[i].d1 == sounding) sounding = -1;
            else if (is_bend(&got[i]) && sounding >= 0) ok = 0;
        }
        mcheck("  no bend while a note sounds (MONO: off, bend, on)", ok);
    }

    /* HUMAN 100 and the retrigger gap: the bend still before its own note */
    fresh(t, V_MONO);
    t->p[P_MHUMAN] = 100;
    for (i = 0; i < 20u; i++) {
        midi_out_note(t, 60u + (i & 3u), 90); drain(); run(400);
        midi_out_note(t, 60u + (i & 3u), 0); drain(); run(400);
    }
    run(4000);
    n = heard(p, 64, 2, &end);
    for (i = 0, worst = 0; i < n; i++) {
        int32_t e = p[i] - micro_pitch(t, (int32_t)(60u + (i & 3u)));
        if (e < 0) e = -e;
        if (e > worst) worst = e;
    }
    mcheck("HUMAN 100, the same degrees again: each heard at its pitch, ends centred", n == 20u && worst <= 150 && end == 8192
           && balanced());
    t->p[P_MHUMAN] = 0;

    /* LEGATO: held into the next, the new bend before the new note, no centre between */
    fresh(t, V_LEGATO);
    midi_out_note(t, 63, 100); drain(); run(2000);
    midi_out_note(t, 65, 100); drain(); run(2000);
    midi_out_note(t, 63, 0); drain(); run(2000);
    {
        int32_t mid;
        uint32_t c = heard(p, 64, 2, &mid), centres = 0;
        for (i = 0; i < ngot; i++) centres += is_bend(&got[i]) && (got[i].d1 | got[i].d2 << 7) == 8192;
        mcheck("LEGATO 63 into 65: both heard at their pitch, no centre between",
               c == 2u && p[0] - micro_pitch(t, 63) <= 150 && micro_pitch(t, 63) - p[0] <= 150
               && p[1] - micro_pitch(t, 65) <= 150 && micro_pitch(t, 65) - p[1] <= 150 && !centres);
    }
    /* STOP with the bent note held: its off, then the centre */
    midi_out_stop(); drain(); run(2000);
    heard(p, 64, 2, &end);
    mcheck("STOP with a bent note on: it ends, the bend back at the centre", end == 8192 && balanced());

    /* BEND RANGE 12 (value 10) */
    fresh(t, V_MONO);
    t->p[P_MBEND] = 10;
    midi_out_note(t, 61, 100); drain(); run(2000);
    midi_out_note(t, 61, 0); drain(); run(2000);
    n = heard(p, 64, 12, &end);
    mcheck("BEND RANGE 12 st: the bend a sixth as far, the note still in tune", n == 1u
           && p[0] - micro_pitch(t, 61) <= 150 && micro_pitch(t, 61) - p[0] <= 150 && end == 8192);
    {
        char v[8]; const char *u = "";
        param_format(&TP[P_MBEND], 0, v, &u);
        mcheck("  BEND 0 reads 2 st (an older project's 0: the synths' default)", str_eq(v, "2") && str_eq(u, "st"));
    }
    t->p[P_MBEND] = 0;

    /* POLY: the nearest semitone, no bend */
    fresh(t, V_POLY);
    for (i = 0; i < 19u; i++) { midi_out_note(t, 60u + i, 100); drain(); run(200); midi_out_note(t, 60u + i, 0); drain(); run(200); }
    {
        int ok = 1;
        uint32_t c = 0;
        for (i = 0; i < ngot; i++)
            if (is_on(&got[i])) {
                if (got[i].d1 != (uint32_t)(micro_pitch(t, (int32_t)(60u + c)) + 5000) / 10000u) ok = 0;
                c++;
            }
        mcheck("POLY 19EDO: each degree as its nearest semitone, no bend", ok && c == 19u && !nbends() && balanced());
    }

    /* a 12-note scale (MAJ) on MONO: no bend */
    t->p[P_SCALE] = 1;
    fresh(t, V_MONO);
    for (i = 0; i < 8u; i++) { midi_out_note(t, 60u + i, 100); drain(); run(200); midi_out_note(t, 60u + i, 0); drain(); run(200); }
    mcheck("MAJ on MONO: the notes as played, no bend", !nbends() && balanced());

    printf("%s\n", mfails ? "FAILED" : "all ok");
    return mfails != 0;
}
