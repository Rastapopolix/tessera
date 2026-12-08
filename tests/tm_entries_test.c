/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's ENTRIES page with OCT- held (ui_input.c, tessera.c tessera_entries_knob): the selected track's KNOB 1
 * ROLE, KNOB 2-4 its grid cells for FORM letters A, B, C (AUTO IN OUT FADE, kept in tessera.et_grid, the TSP_EGRID
 * part); the other tracks' cells untouched; OCT- let go, the knobs are ENTRIES DWELL STYLE FADE again. The cells as
 * parameters (ENTRIES A, B, C: pid_get / pid_set). The screen reader says them. Built as Tessera MIDI by
 * tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int mfails;
static void mcheck(const char *what, int ok) { printf("%-66s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }
static void reader(uint32_t cmd)
{
    const uint8_t f[5] = {ANN_H0, ANN_H1, ANN_H2, (uint8_t)cmd, 1};
    ann_frame(f, cmd == ANN_HELLO ? 5u : 4u, fm1_ms);
}
static void said_clear(void) { host_said_n = 0; host_said[0] = 0; host_said_frames = 0; }
static int said(const char *s) { return strstr(host_said, s) != 0; }
static void settle(void) { uint32_t i; for (i = 0; i < 40u; i++) { if (!(i % 20u)) reader(ANN_HELLO); frame(); } }
static uint32_t cell(uint32_t s, uint32_t tr) { return tessera.et_grid[s] >> (2u * tr) & 3u; }

static void layer_test(void)
{
    uint32_t amount;
    ui_power_on();
    reader(ANN_HELLO);
    frame();
    memset(tessera.et_grid, 0, sizeof tessera.et_grid);
    track_select(5);
    go_title("ENTRIES");
    mcheck("the ENTRIES page, T6 selected", cur_page()->graph == GR_ENTRIES && song.sel == 5);
    amount = tessera.et_amount;
    btn_down(B_OCTDN);
    frame();
    turn(EN_K1 + 1, 1);
    mcheck("OCT- held, KNOB 2 right: T6's A cell IN", cell(0, 5) == 1u);
    turn(EN_K1 + 2, 1);
    turn(EN_K1 + 2, 1);
    mcheck("KNOB 3 right twice: T6's B cell OUT", cell(1, 5) == 2u);
    said_clear();
    turn(EN_K1 + 3, 1);
    turn(EN_K1 + 3, 1);
    turn(EN_K1 + 3, 1);
    turn(EN_K1 + 3, 1);
    settle();
    mcheck("KNOB 4 right four times: T6's C cell FADE (it stops there)", cell(2, 5) == 3u);
    mcheck("... said (FADE)", said("FADE"));
    turn(EN_K1 + 1, -1);
    turn(EN_K1 + 1, -1);
    mcheck("KNOB 2 left: back to AUTO (it stops there)", cell(0, 5) == 0u);
    turn(EN_K1, 1);
    mcheck("KNOB 1 right: T6's ROLE BASS", tessera.et_role[5] == 1u);
    mcheck("the other tracks' cells untouched", tessera.et_grid[0] == 0u && tessera.et_grid[1] == 2u << 10 &&
                                                    tessera.et_grid[2] == 3u << 10);
    mcheck("ENTRIES itself untouched", tessera.et_amount == amount);
    btn_up(B_OCTDN);
    frame();
    frame();
    mcheck("let go: no octave shift", song.octave == 0);
    turn(EN_K1, 1);
    mcheck("OCT- let go: KNOB 1 is ENTRIES again", tessera.et_amount != amount && cell(0, 5) == 0u);
    track_select(1);
    go_title("ENTRIES");
    btn_down(B_OCTDN);
    frame();
    turn(EN_K1 + 1, 1);
    btn_up(B_OCTDN);
    frame();
    mcheck("T2 selected: KNOB 2 sets T2's A cell, T6's stay", cell(0, 1) == 1u && cell(1, 5) == 2u && cell(2, 5) == 3u);
}

static void param_test(void)
{
    pid_set(PID_TESS(TX_ET_CELLC), 7, 1);
    mcheck("ENTRIES C as a parameter: T8's C cell IN", cell(2, 7) == 1u && pid_get(PID_TESS(TX_ET_CELLC), 7) == 1);
    pid_set(PID_TESS(TX_ET_CELLC), 7, 9);
    mcheck("... out of range: FADE at most", cell(2, 7) == 3u);
    mcheck("... found by id, named", pid_find(PID_TESS(TX_ET_CELLA)) && pid_find(PID_TESS(TX_ET_CELLC)));
}

/* CHAIN, OCT+ held: its sheet, Dub form (entries.c dub_form_apply): KNOB 2 picks, OCT+ writes the CHAIN and ENTRIES */
static void dub_test(void)
{
    go_title("CHAIN");
    tessera.fc_form = 0; tessera.et_amount = 0;
    frame();
    hold(B_OCTUP);
    mcheck("CHAIN, OCT+ held: its sheet, Dub form VERSION", pop.on == POP_SHEET && str_eq(pop.title, "Chain") &&
                                                          pop.n == 1u && str_eq(pop.rows[0].label, "Dub form"));
    turn(EN_K1 + 1, 1);
    turn(EN_K1 + 1, 1);
    {
        char b[16];
        pop.rows[0].value(b);
        mcheck("KNOB 2 right twice: ROCKERS", str_eq(b, "ROCKERS"));
    }
    press(B_OCTUP);
    frame();
    mcheck("OCT+: the FORM written (CHAIN FORM on, WANDER 0, ENTRIES on), the sheet gone",
           pop.on != POP_SHEET && tessera.fc_form && !tessera.fc_wander && tessera.et_amount);
}

/* CHAIN with all eight tracks following: the T1..T8 chips stay on the screen (16 px apart, T8 was cut off) */
static void chain_chips_test(void)
{
    uint32_t i, past = 0, t8 = 0;
    int32_t x, y;
    go_title("CHAIN");
    tessera.fc_form = 2;
    for (i = 0; i < TESSERA_TRACKS; i++) { tessera.mode[i] = TESS_ENG_TURING; tessera.fc_follow[i] = 1; }
    frame();
    frame();
    for (y = 184; y < 200; y++)                     /* (the chips' row; T8's chip, Mono pixel 101.., at 200..225) */
        for (x = 200; x < 240; x++) {
            int ink = host_screen[y * 240 + x] != swap16(MO_BG);
            t8 += ink && x < 226;
            past += ink && x >= 228;
        }
    mcheck("CHAIN, 8 tracks following: T8's chip on screen, nothing past x 227", t8 > 0u && !past);
}

/* MOVES, KNOB 4 right: the message names the style and fits the header's 15 letters ("MOVES DRAWN: TE" was cut) */
static void moves_msg_test(void)
{
    go_title("MOVES");
    tessera_param_set(0, TX_MV_STYLE, 3);           /* (HIP-HOP, the longest style name) */
    turn(EN_K1 + 3, 1);
    frame();
    mcheck("MOVES, KNOB 4 right: \"DRAWN: HIP-HOP\", 15 letters or fewer",
           str_eq(ui.msg, "DRAWN: HIP-HOP") && str_len(ui.msg) <= 15u);
}

/* GLO's PROGRAM: DVC's box holds five letters (DIGIT); the picture below gives the whole name, DIGITONE, at twice the size:
 * ink from x < 40 to x > 200 in its rows, Mono 68..81 */
static void device_name_test(void)
{
    tpl_t t;
    uint32_t lo = 0, hi = 0;
    int32_t x, y;
    memset(&t, 0, sizeof t);
    t.used = 1;
    memcpy(t.name, "DIGITONE", TPL_NAME);
    tpl_put(0, &t);
    track_select(0);
    tpl_track_set(0, 1);
    go_title("PROGRAM");
    frame();
    frame();
    for (y = 136; y < 164; y++)
        for (x = 0; x < 240; x++)
            if (host_screen[y * 240 + x] != swap16(MO_BG)) {
                lo += x < 40;
                hi += x > 200;
            }
    mcheck("PROGRAM, DEVICE DIGITONE: the whole name under the knobs", lo > 0u && hi > 0u);
    tpl_track_set(0, 0);
    tpl_put(0, 0);
}

/* MODS, a CC mod, OCT- held and KNOB 3 turned: the picker that opens names the mod's CC ("T1 CC 3", was "T1 CC"), and
 * it and the header follow each turn (the picker's signature held no CC number; the header waited for the list to go) */
static void mods_cc_pick_test(void)
{
    cord_t c = {0};
    char b[20];
    int32_t n, cur, tr;
    uint32_t sig;
    c.src = CS_LFO;
    c.dst = CD_CC;
    c.amount = 50;
    track_select(0);
    cord_ui_sel = 0;
    (void)cord_set(0, &c);
    cord_cc_set(0, 1u);
    go_title("MODS");
    frame();
    btn_down(B_OCTDN);
    frame();
    turn(EN_K1 + 2, 1);
    frame();
    sig = pop.sig;
    turn(EN_K1 + 2, 1);
    frame();
    (void)cu_pick(2u, &n, &cur);
    cu_pick_label(b, 2u, cur, &tr);
    btn_up(B_OCTDN);
    frame();
    mcheck("MODS, OCT- + KNOB 3 twice: CC 3, the picker's line T1 CC 3, redrawn, the header CC 3",
           cord_cc_num(0) == 3u && pop.on == POP_PICK && str_eq(b, "T1 CC 3") && pop.sig != sig && str_eq(ui.msg, "CC 3"));
    (void)cord_set(0, &(cord_t){0});
    cord_cc_set(0, 1u);
}

int main(void)
{
    layer_test();
    param_test();
    dub_test();
    chain_chips_test();
    moves_msg_test();
    device_name_test();
    mods_cc_pick_test();
    printf("%s\n", mfails ? "TM ENTRIES TEST FAILED" : "tm entries test passed");
    return mfails != 0;
}
