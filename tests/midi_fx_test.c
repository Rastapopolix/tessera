/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's MIDI FX (midi_out.c mfx_*): ECHO repeats fading and moving, STRUM spreads a chord UP / DOWN, VEL fixes
 * the velocity, HUMAN keeps within its limits; VELOCITY, PITCH (fold, DOUBLE) and SMOOTH, and their off as an older project
 * holds it; every on gets its off, after it; a purge (STOP) leaves nothing hanging.
 * Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
typedef struct { uint32_t at; uint8_t st, note, vel; } ev_t;
static ev_t got[512];
static uint32_t ngot, clock_s;
static void drain(void)
{
    for (; mo_r != mo_w; mo_r++) {
        uint32_t e = midi_out_q[mo_r % MQ];
        if (ngot < 512u) { got[ngot].at = clock_s; got[ngot].st = (uint8_t)(e >> 8); got[ngot].note = (uint8_t)(e >> 16);
                           got[ngot].vel = (uint8_t)(e >> 24); ngot++; }
    }
}
static void run(uint32_t samples) { while (samples) { uint32_t n = samples < 64u ? samples : 64u; mfx_tick(n); clock_s += n; drain(); samples -= n; } }
static int balanced(void)                         /* every on has a later off, nothing left on */
{
    int on[128] = {0};
    for (uint32_t i = 0; i < ngot; i++) {
        if ((got[i].st & 0xF0u) == 0x90u && got[i].vel) on[got[i].note]++;
        else if (on[got[i].note]) on[got[i].note]--;
    }
    for (int n = 0; n < 128; n++) if (on[n]) return 0;
    return 1;
}
static int mfails;
static char line_buf[96];
static void mcheck(const char *what, int ok) { printf("%-60s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }
int main(void)
{
    track_t *t = &trk[0];
    uint32_t i, ons;
    ui_power_on();
    usb.config = 1;
    settings_midi_out = MIDI_OUT_ALL;
    drain(); ngot = 0;
    /* ECHO 3, FADE 50, PITCH +12, TIME 1/8 */
    t->p[P_MECHO] = 3; t->p[P_MEFADE] = 50; t->p[P_MEPIT] = 12; t->p[P_METIME] = 5;
    midi_out_note(t, 60, 100); drain();
    run(beat_samples() / 4u);
    midi_out_note(t, 60, 0); drain();
    run(beat_samples() * 3u);
    for (i = ons = 0; i < ngot; i++) ons += (got[i].st & 0xF0u) == 0x90u && got[i].vel;
    mcheck("ECHO 3: four notes", ons == 4u);
    mcheck("each repeat an octave up, half as loud", got[0].note == 60 && got[0].vel == 100 && ngot >= 4u);
    {
        int okp = 1; uint32_t seen = 0;
        for (i = 0; i < ngot; i++) if ((got[i].st & 0xF0u) == 0x90u && got[i].vel) {
            if (got[i].note != 60u + 12u * seen || got[i].vel != (uint8_t)(100 >> seen)) okp = 0;
            if (seen && got[i].at < beat_samples() / 2u * seen - 64u) okp = 0;
            seen++;
        }
        mcheck("repeats: +12 a time, 50 % each, an eighth apart", okp);
    }
    mcheck("ECHO: every note ends", balanced());
    /* TIME in ms (8.. : 10 .. 500 ms), the same at any tempo */
    {
        static const uint16_t MS[12] = {10, 20, 30, 40, 50, 75, 100, 150, 200, 300, 400, 500};
        int okt = 1;
        for (uint32_t ti = 8; ti < 20u; ti++)
            for (uint32_t bpm = 60; bpm <= 180u; bpm += 120u) {
                uint32_t o[3], c = 0, want = MS[ti - 8u] * 441u / 10u;
                song.g[G_BPM] = (int16_t)bpm;
                ngot = 0; clock_s = 0;
                t->p[P_MECHO] = 2; t->p[P_MEFADE] = 0; t->p[P_MEPIT] = 0; t->p[P_METIME] = (int32_t)ti;
                midi_out_note(t, 60, 100); drain(); run(64);
                midi_out_note(t, 60, 0); drain(); run(2u * 44100u);
                for (i = 0; i < ngot && c < 3u; i++) if ((got[i].st & 0xF0u) == 0x90u && got[i].vel) o[c++] = i;
                if (c != 3u || got[o[1]].at - got[o[0]].at + 64u < want || got[o[1]].at - got[o[0]].at > want + 64u
                    || got[o[2]].at - got[o[1]].at + 64u < want || got[o[2]].at - got[o[1]].at > want + 64u || !balanced())
                    okt = 0;
            }
        mcheck("ECHO TIME 10 .. 500 ms: repeats that far apart at 60 and 180 BPM", okt);
        song.g[G_BPM] = 120;
    }
    t->p[P_MECHO] = 0; t->p[P_MEPIT] = 0;
    /* STRUM 40 (GLIDE's curve: ~18 ms) DOWN, VEL 90 */
    ngot = 0; clock_s = 0;
    t->p[P_MSTRUM] = 40; t->p[P_MSDIR] = 1; t->p[P_MVEL] = 90;
    midi_out_note(t, 60, 50); midi_out_note(t, 64, 50); midi_out_note(t, 67, 50); drain();
    run(44100u / 5u);
    {
        uint32_t o[3], c = 0;
        for (i = 0; i < ngot && c < 3u; i++) if ((got[i].st & 0xF0u) == 0x90u && got[i].vel) o[c++] = i;
        mcheck("STRUM DOWN: 67, 64, 60", c == 3u && got[o[0]].note == 67 && got[o[1]].note == 64 && got[o[2]].note == 60);
        uint32_t gap = time_ms_x10(40) * 441u / 100u;
        mcheck("STRUM 40: ~18 ms apart (+- a block)", c == 3u && got[o[1]].at - got[o[0]].at + 64u >= gap && got[o[1]].at - got[o[0]].at <= gap + 64u);
        mcheck("VEL 90 on every note", c == 3u && got[o[0]].vel == 90 && got[o[1]].vel == 90 && got[o[2]].vel == 90);
    }
    midi_out_note(t, 60, 0); midi_out_note(t, 64, 0); midi_out_note(t, 67, 0); drain();
    run(44100u / 5u);
    mcheck("STRUM: every note ends", balanced());
    /* the widest STRUM (~440 ms) over eight notes, released at once: each off after its own on, all over 3 s */
    ngot = 0; clock_s = 0;
    t->p[P_MSTRUM] = 84; t->p[P_MSDIR] = 0; t->p[P_MVEL] = 0;
    for (i = 0; i < 8u; i++) midi_out_note(t, 48u + 3u * i, 80);
    drain(); run(64);
    for (i = 0; i < 8u; i++) midi_out_note(t, 48u + 3u * i, 0);
    drain(); run(44100u * 4u);
    {
        int ok = 1; uint32_t j, last_on = 0;
        for (i = 0; i < ngot; i++) {
            if (!((got[i].st & 0xF0u) == 0x90u && got[i].vel)) continue;
            last_on = got[i].at;
            for (j = i + 1u; j < ngot && !(got[j].note == got[i].note && !((got[j].st & 0xF0u) == 0x90u && got[j].vel)); j++)
                ;
            if (j >= ngot) ok = 0;
        }
        mcheck("STRUM 440 ms, 8 notes: the last starts ~3 s on", last_on >= 44100u * 3u - 44100u / 5u);
        mcheck("  each note's off after its on", ok && balanced());
    }
    /* STRUM CURVE: 127 (what the slot held) even; -100 the gaps shrink, +100 they grow; the same total time */
    {
        static const int16_t CV[3] = {127, 27, 227};
        uint32_t span[3] = {0}, g1[3] = {0}, g3[3] = {0};
        for (uint32_t ci = 0; ci < 3u; ci++) {
            uint32_t o[4], c = 0;
            ngot = 0; clock_s = 0;
            t->p[P_MSTRUM] = 60; t->p[P_MSDIR] = 0; t->p[P_MSCURVE] = CV[ci];
            for (i = 0; i < 4u; i++) midi_out_note(t, 60u + 4u * i, 80);
            drain(); run(44100u);
            for (i = 0; i < 4u; i++) midi_out_note(t, 60u + 4u * i, 0);
            drain(); run(44100u);
            for (i = 0; i < ngot && c < 4u; i++) if ((got[i].st & 0xF0u) == 0x90u && got[i].vel) o[c++] = i;
            if (c == 4u) {
                span[ci] = got[o[3]].at - got[o[0]].at;
                g1[ci] = got[o[1]].at - got[o[0]].at;
                g3[ci] = got[o[3]].at - got[o[2]].at;
            }
            mcheck(ci == 0u ? "STRUM CURVE 0: every note ends" : ci == 1u ? "STRUM CURVE -100: every note ends"
                                                                         : "STRUM CURVE +100: every note ends", balanced());
        }
        mcheck("STRUM CURVE 0: even gaps", g1[0] + 64u >= g3[0] && g3[0] + 64u >= g1[0]);
        mcheck("STRUM CURVE -100: the gaps shrink", g1[1] > g3[1] + 64u);
        mcheck("STRUM CURVE +100: the gaps grow", g3[2] > g1[2] + 64u);
        mcheck("STRUM CURVE: the same total time (+- a block)", span[1] + 64u >= span[0] && span[1] <= span[0] + 64u
                                                               && span[2] + 64u >= span[0] && span[2] <= span[0] + 64u);
        char v[8]; const char *u;
        param_format(&TP[P_MSCURVE], 127, v, &u);
        mcheck("STRUM CURVE 127 reads 0", str_eq(v, "0"));
        param_format(&TP[P_MSCURVE], 27, v, &u);
        mcheck("STRUM CURVE 27 reads -100", str_eq(v, "-100"));
        t->p[P_MSCURVE] = 127;
    }
    {
        char v[8]; const char *u;
        param_format(&TP[P_MSTRUM], 0, v, &u);
        mcheck("STRUM 0 reads OFF", str_eq(v, "OFF"));
    }
    t->p[P_MSTRUM] = 0;
    /* a chord started and stopped in the same block: on, then off */
    ngot = 0;
    midi_out_note(t, 72, 80); midi_out_note(t, 72, 0); drain();
    run(44100u / 10u);
    mcheck("a note ended before its strum: on then off", ngot == 2u && got[0].vel && !got[1].vel);
    /* HUMAN 100: at most 20 ms late, velocity within 20 */
    t->p[P_MSTRUM] = 0; t->p[P_MVEL] = 0; t->p[P_MHUMAN] = 100;
    {
        int ok = 1;
        for (i = 0; i < 40u; i++) {
            uint32_t at0 = clock_s; ngot = 0;
            midi_out_note(t, 48, 64); drain(); run(44100u / 25u);
            if (ngot != 1u || got[0].at - at0 > 882u + 64u || got[0].vel < 44 || got[0].vel > 84) ok = 0;
            midi_out_note(t, 48, 0); drain(); run(44100u / 25u);
        }
        mcheck("HUMAN 100: <= 20 ms late, velocity 64 +- 20", ok);
    }
    /* STOP with echoes waiting: their ons dropped, the waiting offs sent */
    t->p[P_MHUMAN] = 0; t->p[P_MECHO] = 4; t->p[P_MEFADE] = 0; t->p[P_METIME] = 7;
    ngot = 0;
    midi_out_note(t, 50, 100); drain(); run(beat_samples() + beat_samples() / 4u);
    midi_out_stop(); drain();
    run(beat_samples() * 6u);
    mcheck("STOP: nothing left on", balanced() && mfx_n == 0u);
    t->p[P_MECHO] = 0;
    /* FLOURISH's ECHO (seq_sub.c fl_step): with the track's ECHO off, 3 repeats a dotted 1/8 apart (HEAT 3: 6); on: its
     * own, HEAT 3 all 8. Not thrown: nothing repeats */
    {
        uint32_t got_n[4], c;
        t->p[P_MEFADE] = 0; t->p[P_MEPIT] = 0; t->p[P_METIME] = 5;
        for (c = 0; c < 4u; c++) {
            t->p[P_MECHO] = c < 2u ? 0 : 3;
            fl_throw = c ? 1u : 0u; fl_throw_fb = c & 1u;   /* (0 not thrown, 1 HEAT 3, 2 ECHO 3, 3 ECHO 3 + HEAT 3) */
            ngot = 0; clock_s = 0;
            midi_out_note(t, 60, 100); drain(); run(64);
            fl_throw = fl_throw_fb = 0;                     /* (the step's over: what was queued plays on) */
            midi_out_note(t, 60, 0); drain(); run(beat_samples() * 8u);
            for (i = got_n[c] = 0; i < ngot; i++) got_n[c] += (got[i].st & 0xF0u) == 0x90u && got[i].vel;
            if (!balanced()) got_n[c] = 99u;
        }
        snprintf(line_buf, sizeof line_buf, "FLOURISH ECHO: %u %u %u %u notes", got_n[0], got_n[1], got_n[2], got_n[3]);
        mcheck(line_buf, got_n[0] == 1u && got_n[1] == 7u && got_n[2] == 4u && got_n[3] == 9u);
        t->p[P_MECHO] = 0;
    }
    /* VELOCITY, PITCH: off as a project from before holds them (the OP ENV slots: 0, SUS and LVL 127, clamped) */
    {
        static const uint8_t ID[8] = {P_MVMIN, P_MVCURVE, P_MRLO, P_MVMAX, P_MDBL, P_MSMOOTH, P_MRHI, P_MDVEL};
        int ok = 1;
        for (i = 0; i < 8u; i++) {
            int32_t old = ID[i] == P_MRHI || ID[i] == P_MVMAX || ID[i] == P_MDVEL ? 127 : 0;
            t->p[ID[i]] = (int16_t)clamp(old, TP[ID[i]].min, TP[ID[i]].max);
            if (t->p[ID[i]] != TP[ID[i]].def) ok = 0;
        }
        mcheck("VELOCITY, PITCH, SMOOTH: an older project's values are their defaults", ok);
        for (uint32_t v = 1; v < 128u; v++) {
            ngot = 0;
            midi_out_note(t, 20u + (v % 100u), v); midi_out_note(t, 20u + (v % 100u), 0); drain(); run(256);
            if (ngot != 2u || got[0].vel != v || got[0].note != 20u + (v % 100u) || got[1].note != got[0].note) ok = 0;
        }
        mcheck("  and every note goes out as played", ok);
    }
    /* VELOCITY LOW 40 HIGH 100: LIN from 40 to 100, SOFT above LIN, HARD under; LOW over HIGH turned round */
    {
        int32_t o[3][3];
        for (uint32_t c = 0; c < 3u; c++) {
            static const uint8_t V[3] = {1, 64, 127};
            t->p[P_MVMIN] = 40; t->p[P_MVMAX] = 100; t->p[P_MVCURVE] = (int16_t)c;
            for (i = 0; i < 3u; i++) {
                ngot = 0; midi_out_note(t, 60, V[i]); midi_out_note(t, 60, 0); drain(); run(256);
                o[c][i] = ngot ? got[0].vel : -1;
            }
        }
        mcheck("VELOCITY 40..100: 1 -> 40, 127 -> 100 (each CURVE)",
               o[0][0] == 40 && o[0][2] == 100 && o[1][0] == 40 && o[1][2] == 100 && o[2][0] == 40 && o[2][2] == 100);
        mcheck("  64: LIN ~70, SOFT louder, HARD softer", o[0][1] >= 69 && o[0][1] <= 71 && o[1][1] > o[0][1] + 10
               && o[2][1] < o[0][1] - 10);
        t->p[P_MVMIN] = 127; t->p[P_MVMAX] = 1; t->p[P_MVCURVE] = 0;
        ngot = 0; midi_out_note(t, 60, 127); midi_out_note(t, 60, 0); drain(); run(256);
        mcheck("  LOW 127 HIGH 1: 127 goes out as 1", ngot == 2u && got[0].vel == 1);
        t->p[P_MVMIN] = 1; t->p[P_MVMAX] = 127;
    }
    /* PITCH LOW C3 (48) HIGH B3 (59): every note folded in by octaves, its off the same note, LOW / HIGH turned
     * while it plays; a drum track's notes as they are */
    {
        static const uint8_t N[6] = {72, 30, 59, 48, 127, 0};
        int ok = 1;
        char v[8]; const char *u = 0;
        t->p[P_MRLO] = 48; t->p[P_MRHI] = 59;
        for (i = 0; i < 6u; i++) {
            ngot = 0;
            midi_out_note(t, N[i], 90); drain();
            t->p[P_MRLO] = 0; t->p[P_MRHI] = 127;          /* (turned meanwhile) */
            midi_out_note(t, N[i], 0); drain(); run(256);
            t->p[P_MRLO] = 48; t->p[P_MRHI] = 59;
            if (ngot != 2u || got[0].note < 48 || got[0].note > 59 || (got[0].note - N[i]) % 12 || got[1].note != got[0].note
                || got[1].vel) ok = 0;
        }
        mcheck("PITCH C3..B3: each note folded in, its off on the same note", ok && balanced());
        param_format(&TP[P_MRLO], 48, v, &u);
        mcheck("  LOW 48 reads C3", str_eq(v, "C3"));
        param_format(&TP[P_MRHI], 127, v, &u);
        mcheck("  HIGH 127 reads G9", str_eq(v, "G9"));
        t->p[P_MRLO] = 0; t->p[P_MRHI] = 127;
    }
    /* DOUBLE +12 VEL 50: the note and an octave up at half; past 127 only the note; held at STOP: both end */
    {
        int ok;
        t->p[P_MDBL] = 12; t->p[P_MDVEL] = 50;
        ngot = 0; midi_out_note(t, 60, 100); drain(); run(256);
        ok = ngot == 2u && got[0].note == 60 && got[0].vel == 100 && got[1].note == 72 && got[1].vel == 50;
        t->p[P_MDBL] = -7;                               /* (turned meanwhile: the off still ends the octave) */
        midi_out_note(t, 60, 0); drain(); run(256);
        mcheck("DOUBLE +12 VEL 50: 60 at 100, 72 at 50, both end", ok && ngot == 4u && balanced());
        t->p[P_MDBL] = 12;
        ngot = 0; midi_out_note(t, 120, 100); midi_out_note(t, 120, 0); drain(); run(256);
        mcheck("  120 + 12: only the note", ngot == 2u && got[0].note == 120);
        ngot = 0;
        t->p[P_MRLO] = 48; t->p[P_MRHI] = 59;
        midi_out_note(t, 40, 100); midi_out_note(t, 65, 100); drain(); run(256);
        midi_out_stop(); drain(); run(256);
        mcheck("  folded and doubled, held at STOP: every note ends", ngot >= 8u && balanced());
        t->p[P_MRLO] = 0; t->p[P_MRHI] = 127;
        trk[1].eng_req = ENGI_DRUM;
        if (drum_track(&trk[1])) {
            trk[1].p[P_MDBL] = 12; trk[1].p[P_MRLO] = 60; trk[1].p[P_MRHI] = 70;
            ngot = 0; midi_out_note(&trk[1], 36, 100); midi_out_note(&trk[1], 36, 0); drain(); run(256);
            mcheck("  a drum track: its notes as they are, no DOUBLE", ngot == 2u && got[0].note == 36);
        } else mcheck("  (a DRUM engine makes a drum track)", 0);
        t->p[P_MDBL] = 0;
    }
    /* SMOOTH: OFF at once; 50 eases a jump, rising all the way, most of it in about its time */
    {
        int32_t s = -1, v = 0, ok = 1, prev = 0;
        uint32_t b, half = 0, tau = time_ms_x10(50) * 441u / 100u / CTL;   /* (its time, in blocks) */
        t->p[P_MSMOOTH] = 0;
        ok = tm_slew(&s, 0, t, CTL) == 0 && tm_slew(&s, 127, t, CTL) == 127;
        mcheck("SMOOTH OFF: a jump at once", ok);
        t->p[P_MSMOOTH] = 50; s = -1; tm_slew(&s, 0, t, CTL);
        for (b = 0; b < tau * 8u; b++) {
            v = tm_slew(&s, 127, t, CTL);
            if (v < prev) ok = 0;
            if (!half && v >= 64) half = b + 1u;
            prev = v;
        }
        mcheck("SMOOTH 50: 0 -> 127 rises, never back, and arrives", ok && v == 127);
        snprintf(line_buf, sizeof line_buf, "  halfway in ~0.7 x its time (%u of %u blocks)", (unsigned)half, (unsigned)tau);
        mcheck(line_buf, half * 10u >= tau * 5u && half * 10u <= tau * 9u);
        t->p[P_MSMOOTH] = 0;
    }
    printf("midi_fx_test %s\n", mfails ? "FAILED" : "passed");
    return !!mfails;
}
