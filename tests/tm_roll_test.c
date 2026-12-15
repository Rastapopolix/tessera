/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's ROLL (GLO + D5 / E5 held, midi_out.c mo_roll_*): the selected track's last step again every 1/16 or
 * 1/32, half as long, its own notes held back meanwhile and back when let go. Built as Tessera MIDI by
 * tests/run_tests.sh, and as Cosmati (GLO + F5 / G5, midi_out.c oxi_roll_*: through the track, so MIDI OUT too) */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#if !TESSERA_MIDI_ONLY
#define mo_roll_set oxi_roll_set
#endif
#include <stdio.h>
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

static uint32_t non[128], noff[128], first_on, last_on, now;
static void drain(void)
{
    while (mo_r != mo_w) {
        uint32_t e = midi_out_q[mo_r++ % MQ], st = (e >> 8) & 0xF0u, n = (e >> 16) & 127u, v = e >> 24;
        if (st == 0x90u && v) { non[n]++; if (!first_on) first_on = now; last_on = now; }
        else if (st == 0x80u || st == 0x90u) noff[n]++;
    }
}
static int32_t blk_out[2u * CTL];
static void blocks(uint32_t n) { while (n--) { mix_block(blk_out, CTL); now += CTL; drain(); } }
static void count_from_here(void) { memset(non, 0, sizeof non); memset(noff, 0, sizeof noff); first_on = last_on = 0; }

int main(void)
{
    char line[120];
    track_t *t = &trk[0];
    ui_power_on();
    tessera_ensure_init();
    tessera.mode[0] = TESS_ENG_OFF;
    t->eng_req = 0;
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = 4; t->p[P_SDIV] = 0; t->p[P_SSWING] = 0; t->p[P_MUTE] = 0;   /* 4 steps of 1/4 at 120: 22050 */
    song.g[G_BPM] = 120; song.g[G_SWING] = 0; song.g[G_ROUTE] = 0; song.sel = 0;
    usb.config = 1; settings_midi_out = MIDI_OUT_ALL;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    t->step[0] = (step_t){{60}, 1, ST_NOTE, 0, 0, 100};
    t->step[2] = (step_t){{62}, 1, ST_NOTE, 0, 0, 100};
    blocks(64);
    transport_req = 1;
    blocks(22050u / CTL);                               /* (C4 played, step 1 now) */
    count_from_here();
    mo_roll_set(1);                                     /* D5 held: 1/16 */
    blocks(2u * 22050u / CTL);                          /* two beats: 8 hits; step 2's D4 held back */
    snprintf(line, sizeof line, "D5: C4 every 1/16 for two beats (%u hits, %u offs)", non[60], noff[60]);
    mcheck(line, non[60] >= 8u && non[60] <= 9u && noff[60] + 1u >= non[60]);
    snprintf(line, sizeof line, "  the track's own D4 held back (%u)", non[62]);
    mcheck(line, non[62] == 0u);
    mo_roll_set(2);                                     /* E5 too: 1/32 */
    count_from_here();
    blocks(22050u / CTL);
    snprintf(line, sizeof line, "E5: every 1/32 (%u hits in a beat)", non[60]);
    mcheck(line, non[60] >= 8u && non[60] <= 9u);
    mo_roll_set(0);
    count_from_here();
    blocks(2u * 22050u / CTL);                          /* let go: every note ended, the steps back */
    snprintf(line, sizeof line, "let go: the track plays on (C4 %u, D4 %u)", non[60], non[62]);
    mcheck(line, non[60] + non[62] >= 1u);
    mcheck("  no roll after it", non[60] <= 1u);
    transport_req = 2;
    blocks(16);
    stop_transport();
    blocks(64);
    printf("%s\n", mfails ? "TM ROLL TEST FAILED" : "tm roll test passed");
    return mfails != 0;
}
