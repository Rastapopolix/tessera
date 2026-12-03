/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's step extras (core.h SF_PRE, STEP_RND; seq.c seq_cond_step, seq_rnd_note; project_tsp.c TSP_STEPX):
 * PRE plays when the track's last conditional step played, !PRE when it did not; RANDOM plays one of a step's notes,
 * or one of the scale's above its one note; both saved and back, and the step v2 record holds PRE as OFF. Built as
 * Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

static uint32_t non[128], blk_on, multi;
static void drain(void)
{
    uint32_t in_blk = 0;
    while (mo_r != mo_w) {
        uint32_t e = midi_out_q[mo_r++ % MQ], st = (e >> 8) & 0xF0u, n = (e >> 16) & 127u, v = e >> 24;
        if (st == 0x90u && v) { non[n]++; in_blk += n >= 64u && n <= 72u; }
    }
    if (in_blk > 1u) multi++;
    blk_on += in_blk;
}
static int32_t blk_out[2u * CTL];
static void blocks(uint32_t n) { while (n--) { mix_block(blk_out, CTL); drain(); } }
static uint32_t pack(void)
{
    project_capture(&proj_scratch);
    proj_wire_gen++;
    return tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
}
static int load(const uint8_t *raw, uint32_t len)
{
    if (!tsp_valid(raw, len)) return 1;
    if (project_restore_runtime(&proj_scratch)) return 1;
    tsp_restore(raw);
    return 0;
}

int main(void)
{
    static uint8_t rec[TSP_MAX];
    char line[120];
    uint32_t len, i;
    track_t *t = &trk[0];
    ui_power_on();
    tessera_ensure_init();
    tessera.mode[0] = TESS_ENG_OFF;
    t->eng_req = 0;
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = 4; t->p[P_SDIV] = 0; t->p[P_SSWING] = 0; t->p[P_MUTE] = 0;   /* 4 steps of 1/4 at 120 */
    t->p[P_ROOT] = 0; t->p[P_SCALE] = 1;
    song.g[G_BPM] = 120; song.g[G_SWING] = 0; song.g[G_ROUTE] = 0;
    usb.config = 1; settings_midi_out = MIDI_OUT_ALL;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    t->step[0] = (step_t){{48}, 1, ST_NOTE, 0, 0, 100};             /* C3, 1:2 */
    step_set_condx(&t->step[0], SC_1_2);
    t->step[1] = (step_t){{50}, 1, ST_NOTE, 0, 0, 100};             /* D3, PRE */
    step_set_condx(&t->step[1], SC_PRE);
    t->step[2] = (step_t){{52}, 1, ST_NOTE, 0, 0, 100};             /* E3, !PRE */
    step_set_condx(&t->step[2], SC_NPRE);
    t->step[3] = (step_t){{65, 67, 69}, 3, ST_NOTE, 0, 0, 100};     /* F4 G4 A4, RANDOM */
    t->step[3].sub |= STEP_RND;
    mcheck("PRE and !PRE named as the condition", step_condx(&t->step[1]) == SC_PRE && step_condx(&t->step[2]) == SC_NPRE
                                                   && step_cond(&t->step[0]) == SC_1_2);
    len = pack();
    memcpy(rec, proj_wire_u.raw, len);
    {
        uint8_t v[TSP_STEP_BYTES];
        step_t back;
        tsp_step_pack(v, &t->step[1]);
        tsp_step_unpack(&back, v);
        mcheck("step v2 holds PRE as OFF (older firmware: every pass)", step_cond(&back) == SC_OFF && !(back.flags & SF_PRE));
    }
    memset(t->step, 0, sizeof t->step);
    pattern_commit(t);
    mcheck("saved and back", !load(rec, len) && step_condx(&trk[0].step[1]) == SC_PRE && step_condx(&trk[0].step[2]) == SC_NPRE
                             && step_cond(&trk[0].step[0]) == SC_1_2 && (trk[0].step[3].sub & STEP_RND) && trk[0].step[3].n == 3u
                             && step_condx(&pattern_at(0, trk[0].pattern)->step[1]) == SC_PRE);
    t = &trk[0];
    blocks(64);
    memset(non, 0, sizeof non); blk_on = multi = 0;
    transport_req = 1;
    blocks((16u * 22050u - 2000u) / CTL);              /* four passes */
    transport_req = 2;
    blocks(16);
    stop_transport();
    blocks(64);
    snprintf(line, sizeof line, "1:2 twice in four passes; PRE with it, !PRE the others (C3 %u D3 %u E3 %u)", non[48], non[50], non[52]);
    mcheck(line, non[48] == 2u && non[50] == 2u && non[52] == 2u);
    snprintf(line, sizeof line, "RANDOM: one of F4 G4 A4 a pass (%u %u %u, %u at once)", non[65], non[67], non[69], multi);
    mcheck(line, non[65] + non[67] + non[69] == 4u && !multi);
    t->step[3] = (step_t){{60}, 1, ST_NOTE, 0, 0, 100};             /* one note, RANDOM: C major from C4 */
    t->step[3].sub |= STEP_RND;
    for (i = 0, len = 1; i < 200u; i++) {
        uint32_t n = seq_rnd_note(t, &t->step[3]), pc = n % 12u;
        len &= n >= 60u && n < 72u && (pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11);
    }
    mcheck("RANDOM, one note: the scale's within its octave", len);
    printf("%s\n", mfails ? "TM STEP PRE TEST FAILED" : "tm step pre test passed");
    return mfails != 0;
}
