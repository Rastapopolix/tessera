/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's ratchet ramp (TIMING SHAPE SWELL and FADE, seq_sub.c seq_sub_ramp): a step's Ratchet x4 goes out in
 * equal parts with each hit louder (SWELL, from 30 %) or softer (FADE, to 30 %); EVEN unchanged; a generator's RATCH
 * too. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

static uint32_t vel[16], nv;
static void drain(void)
{
    while (mo_r != mo_w) {
        uint32_t e = midi_out_q[mo_r++ % MQ], st = (e >> 8) & 0xF0u;
        if (st == 0x90u && (e >> 24) && nv < 16u) vel[nv++] = e >> 24;
    }
}
/* track 0 a STEP track: one step of 1/4 at 120 BPM, C4 at velocity 100, Ratchet x4, SHAPE shape; the velocities of
 * one step's hits */
static int32_t blk_out[2u * CTL];
static void blocks(uint32_t n) { while (n--) { mix_block(blk_out, CTL); drain(); } }
static void play(uint32_t shape)
{
    track_t *t = &trk[0];
    ui_power_on();
    tessera_ensure_init();
    tessera.mode[0] = TESS_ENG_OFF;
    t->eng_req = 0;
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = 1; t->p[P_SDIV] = 0; t->p[P_SSWING] = 0; t->p[P_MUTE] = 0;
    song.g[G_BPM] = 120; song.g[G_SWING] = 0; song.g[G_ROUTE] = 0;
    usb.config = 1; settings_midi_out = MIDI_OUT_ALL;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    t->step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0, 100};
    step_set_ratch(&t->step[0], 4);
    tessera.sub_shape[0] = (uint8_t)shape;
    blocks(64);
    drain(); nv = 0;
    transport_req = 1;
    blocks((22050u - 2000u) / CTL);                     /* (one beat, not the next step's) */
    transport_req = 2;
    blocks(16);
    stop_transport();
    blocks(64);
}

int main(void)
{
    char line[120];
    play(SUB_EVEN);
    snprintf(line, sizeof line, "EVEN: 4 hits at 100 (%u: %u %u %u %u)", nv, vel[0], vel[1], vel[2], vel[3]);
    mcheck(line, nv == 4u && vel[0] == 100u && vel[1] == 100u && vel[3] == 100u);
    play(SUB_SWELL);
    snprintf(line, sizeof line, "SWELL: 30 53 76 100 (%u: %u %u %u %u)", nv, vel[0], vel[1], vel[2], vel[3]);
    mcheck(line, nv == 4u && vel[0] == 30u && vel[1] == 53u && vel[2] == 76u && vel[3] == 100u);
    play(SUB_FADE);
    snprintf(line, sizeof line, "FADE: 100 77 54 30 (%u: %u %u %u %u)", nv, vel[0], vel[1], vel[2], vel[3]);
    mcheck(line, nv == 4u && vel[0] == 100u && vel[1] == 77u && vel[2] == 54u && vel[3] == 30u);
    mcheck("SHAPE names it", str_eq(TX_N_SHAPE[SUB_SWELL], "SWELL") && pid_desc(PID_TESS(TX_SUB_SHAPE), 0)->max == 4);
    printf("%s\n", mfails ? "TM RAMP TEST FAILED" : "tm ramp test passed");
    return mfails != 0;
}
