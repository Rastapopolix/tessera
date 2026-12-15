/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's GROOVE (SEQ > TEMPO, midi_out.c mo_groove): a 16-step template over the sequencer's notes from PLAY,
 * each step later and louder or softer as the template has it; OFF as played; a note's length kept; live keys as
 * played. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

/* each note on and off of C4 (channel 1): when (samples since PLAY, a block's precision) and its velocity */
static uint32_t on_t[8], on_v[8], non, offs_t[8], noff, now;
static void drain(void)
{
    while (mo_r != mo_w) {
        uint32_t e = midi_out_q[mo_r++ % MQ], st = (e >> 8) & 0xF0u, v = e >> 24;
        if (st == 0x90u && v && non < 8u) { on_t[non] = now; on_v[non++] = v; }
        else if ((st == 0x80u || (st == 0x90u && !v)) && noff < 8u) offs_t[noff++] = now;
    }
}
static int32_t blk_out[2u * CTL];
static void blocks(uint32_t n) { while (n--) { mix_block(blk_out, CTL); now += CTL; drain(); } }
/* track 0 a STEP track: 4 steps of 1/4 at 120 BPM (22050 samples), C4 at 100 each; GROOVE g; 4 steps */
static void play(uint32_t g)
{
    track_t *t = &trk[0];
    ui_power_on();
    tessera_ensure_init();
    tessera.mode[0] = TESS_ENG_OFF;
    t->eng_req = 0;
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = 4; t->p[P_SDIV] = 0; t->p[P_SSWING] = 0; t->p[P_MUTE] = 0; 
    song.g[G_BPM] = 120; song.g[G_SWING] = 0; song.g[G_ROUTE] = 0; song.g[G_GROOVE] = (int16_t)g;
    usb.config = 1; settings_midi_out = MIDI_OUT_ALL;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    for (uint32_t i = 0; i < 4u; i++) t->step[i] = (step_t){{60}, 1, ST_NOTE, 0, 0, 100};
    blocks(64);
    drain(); non = noff = 0; now = 0;
    transport_req = 1;
    blocks((4u * 22050u - 2000u) / CTL);
    transport_req = 2;
    blocks(16);
    stop_transport();
    blocks(64);
}
static int near(int32_t a, int32_t b) { return a - b <= (int32_t)CTL && b - a <= (int32_t)CTL; }

int main(void)
{
    char line[120];
    uint32_t i, ok;
    int32_t d[4];
    play(0);
    for (ok = non == 4u, i = 1; i < 4u && ok; i++) ok = near((int32_t)(on_t[i] - on_t[0]), (int32_t)(i * 22050u)) && on_v[i] == 100u;
    snprintf(line, sizeof line, "OFF: 4 notes a beat apart at 100 (%u)", non);
    mcheck(line, ok && on_v[0] == 100u);
    play(4);                                            /* DILLA: 0, 30 %, 10 %, 35 % late; 100, 80, 95, 80 % */
    for (i = 0; i < 4u; i++) d[i] = (int32_t)(on_t[i] - on_t[0]) - (int32_t)(i * 22050u);
    snprintf(line, sizeof line, "DILLA: late 0 6615 2205 7717 (%d %d %d %d)", d[0], d[1], d[2], d[3]);
    mcheck(line, non == 4u && near(d[1], 6615) && near(d[2], 2205) && near(d[3], 7717));
    snprintf(line, sizeof line, "DILLA: velocities 100 80 95 80 (%u %u %u %u)", on_v[0], on_v[1], on_v[2], on_v[3]);
    mcheck(line, on_v[0] == 100u && on_v[1] == 80u && on_v[2] == 95u && on_v[3] == 80u);
    for (ok = noff >= 4u, i = 0; i < 4u && ok; i++) ok = near((int32_t)(offs_t[i] - on_t[i]), (int32_t)(offs_t[0] - on_t[0]));
    snprintf(line, sizeof line, "DILLA: each note keeps its length, its off as late (%u offs)", noff);
    mcheck(line, ok);
    play(8);                                            /* ACCENT: velocity only */
    for (ok = non == 4u, i = 1; i < 4u && ok; i++) ok = near((int32_t)(on_t[i] - on_t[0]), (int32_t)(i * 22050u));
    snprintf(line, sizeof line, "ACCENT: on time, 105 85 95 85 (%u %u %u %u)", on_v[0], on_v[1], on_v[2], on_v[3]);
    mcheck(line, ok && on_v[0] == 105u && on_v[1] == 85u && on_v[2] == 95u && on_v[3] == 85u);
    mcheck("GROOVE on SEQ > TEMPO, named", str_eq(GP[G_GROOVE].label, "GRV") && GP[G_GROOVE].max == (TESS_GENRE2 ? 11 : 8) &&
                                           !global_reserved(G_GROOVE));
    printf("%s\n", mfails ? "TM GROOVE TEST FAILED" : "tm groove test passed");
    return mfails != 0;
}
