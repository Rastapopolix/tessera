/* SPDX-License-Identifier: GPL-3.0-only */
/* Cosmati's EUCL lanes on ATLAS (Tessera MIDI's, drum_lanes.c dl_gen, in the plugin's and the Daisy's builds): a lane
 * with EUCL plays its hits on ATLAS's steps, on top of the groove, at 96; LEN alone plays nothing there; another
 * generator's lanes nothing. Counted on MIDI OUT (ALL). Built as the plugin by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

static uint32_t non[128], vel[128];
static void drain(void)
{
    while (mo_r != mo_w) {
        uint32_t e = midi_out_q[mo_r++ % MQ], st = (e >> 8) & 0xF0u, n = (e >> 16) & 127u, v = e >> 24;
        if (st == 0x90u && v) non[n]++, vel[n] = v;
    }
}
static int32_t blk_out[2u * CTL];
static void blocks(uint32_t n) { while (n--) { mix_block(blk_out, CTL); drain(); } }
static void play(uint32_t steps)                        /* PLAY for steps 1/16s at 120, then STOP */
{
    uint32_t step = 44100u * 15u / 120u;
    blocks(64);
    memset(non, 0, sizeof non);
    transport_req = 1;
    blocks((steps * step - step / 8u) / CTL);
    transport_req = 2;
    blocks(16);
    stop_transport();
    blocks(64);
}

int main(void)
{
    char line[120];
    const uint32_t CB = 56, RS = 37;                    /* (lanes 7, 6: eng_drum.c DRUM_LANE_NOTE) */
    track_t *t = &trk[4];
    uint32_t i, kicks;
    ui_power_on();
    tessera_ensure_init();
    usb.config = 1; settings_midi_out = MIDI_OUT_ALL;
    song.g[G_BPM] = 120; song.g[G_SWING] = 0; song.g[G_ROUTE] = 0;
    for (i = 0; i < NTRK; i++) trk[i].p[P_MUTE] = i != 4u;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = 16; t->p[P_SDIV] = 2;
    tessera_param_set(4, TX_MODE, TESS_ENG_GRIDS);
    tessera.evolve[4].human = 0;
    play(16);
    kicks = non[36];
    snprintf(line, sizeof line, "ATLAS on T5, no lane set: no bell (%u), its kick (%u)", non[CB], kicks);
    mcheck(line, !non[CB] && kicks);
    tessera.dl[4][7].eucl = 5;                          /* (LEN 0: the track's 16) */
    tessera.dl[4][6].len = 3;                           /* (LEN alone: a grid's lane, none on ATLAS) */
    play(16);
    snprintf(line, sizeof line, "BELL EUCL 5: 5 bells at 96 on top of the kicks (%u, vel %u; kicks %u); RIM none (%u)",
             non[CB], vel[CB], non[36], non[RS]);
    mcheck(line, non[CB] == 5u && vel[CB] == 96u && !non[RS] && non[36]);
    tessera.dl[4][7].len = 8; tessera.dl[4][7].eucl = 3;
    play(16);
    snprintf(line, sizeof line, "  EUCL 3 over LEN 8: 6 bells in 16 steps (%u)", non[CB]);
    mcheck(line, non[CB] == 6u);
    tessera_param_set(4, TX_MODE, TESS_ENG_EUCLID);
    play(16);
    mcheck("  T5 EUCLID (not ATLAS): its lanes play nothing", !non[CB]);
    printf("%s\n", mfails ? "COSMATI ATLAS EUCL TEST FAILED" : "cosmati atlas eucl test passed");
    return mfails != 0;
}
