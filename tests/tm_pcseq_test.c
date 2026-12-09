/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI: PC SEQ (FX > PC SEQ; Spektro NGEN's ProgSeq). A track of four-note chords, STEPS 3, EVERY 2, step 2's
 * PROG 50, the rest AUTO with PROGRAM OFF: Program Changes 1, 50, 3, 1, 50 .. go out, one before every second chord
 * (a chord counts once), each just before its note; PLAY starts again from step 1; OFF sends none; the settings come
 * back with the project; the page's STEP and PROG knobs edit the steps. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#define LOG_MAX 32768u
static uint32_t log_pkt[LOG_MAX], log_n;

static void drain(void)
{
    while (mo_r != mo_w) {
        if (log_n < LOG_MAX) log_pkt[log_n++] = midi_out_q[mo_r % MQ];
        mo_r++;
    }
}
static void blocks(uint32_t n) { while (n--) { events_block(CTL); mfx_tick(CTL); drain(); } }
static uint32_t st(uint32_t i) { return (log_pkt[i] >> 8) & 0xFFu; }
static uint32_t d1(uint32_t i) { return (log_pkt[i] >> 16) & 0x7Fu; }

static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

static void reset(void)
{
    ui_power_on();
    tessera_ensure_init();
    memset(&midi_clock, 0, sizeof midi_clock); midi_sync_active = 0;
    mi_r = mi_w = 0; mo_r = mo_w = 0; usb.config = 1;
    song.g[G_ROUTE] = 0; settings_midi_out = MIDI_OUT_ALL; settings_clock_out = 0;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    memset(tessera.rt, 0, sizeof tessera.rt);
    for (uint32_t i = 0; i < NTRK; i++) {               /* track 1 alone: a four-note chord on every step */
        memset(trk[i].step, 0, sizeof trk[i].step);
        trk[i].p[P_SLEN] = 8;
        trk[i].p[P_SGATE] = 64;
        for (uint32_t s = 0; i == 0 && s < 8u; s++)
            trk[i].step[s] = (step_t){{48, 52, 55, 59}, 4, ST_NOTE, 0, 0, 100};
    }
    events_block(CTL); drain(); log_n = 0;
}

/* the log's Program Changes in order (values 1..128) -> pc, and whether each came just before a note-on on its channel */
static uint32_t pcs_seen(uint8_t *pc, uint32_t max, int *before)
{
    uint32_t n = 0;
    *before = 1;
    for (uint32_t i = 0; i < log_n; i++)
        if ((st(i) & 0xF0u) == 0xC0u) {
            if (n < max) pc[n] = (uint8_t)(d1(i) + 1u);
            n++;
            if (i + 1u >= log_n || st(i + 1u) != (0x90u | (st(i) & 15u))) *before = 0;
        }
    return n;
}
static uint32_t ons(void)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < log_n; i++) n += (st(i) & 0xF0u) == 0x90u && (log_pkt[i] >> 24);
    return n;
}

int main(void)
{
    uint8_t pc[64];
    int before, ok;
    uint32_t n, i, bb;
    char line[96];

    reset();
    bb = beat_samples() / CTL;
    tessera_param_set(0, TX_PC_STEPS, 2);              /* (STEPS 3) */
    tessera_param_set(0, TX_PC_EVERY, 2);
    tessera.pcs[0].prog[1] = 50;
    mcheck("STEPS 3, EVERY 2 read back", tessera_param_get(0, TX_PC_STEPS) == 2 && tessera_param_get(0, TX_PC_EVERY) == 2 &&
           tessera.pcs[0].steps == 3u && tessera.pcs[0].every == 1u);
    transport_req = 1; blocks(4u * bb + bb / 2u);       /* (a bar and a bit: 17 or so chords) */
    transport_req = 2; blocks(2);
    n = pcs_seen(pc, sizeof pc, &before);
    for (i = 0, ok = n >= 6u; ok && i < n && i < sizeof pc; i++) ok = pc[i] == (uint8_t[]){1, 50, 3}[i % 3u];
    snprintf(line, sizeof line, "PLAY: %u chords, %u Program Changes 1, 50, 3, 1 ..", (unsigned)(ons() / 4u), (unsigned)n);
    mcheck(line, ok);
    mcheck("..one every second chord (a chord counts once)", n == (ons() / 4u + 1u) / 2u);
    mcheck("..each just before its note, on the track's channel", before && (st(0) & 15u) == midi_out_channel(&trk[0]));

    log_n = 0;
    transport_req = 1; blocks(bb);
    transport_req = 2; blocks(2);
    n = pcs_seen(pc, sizeof pc, &before);
    mcheck("PLAY again: from step 1", n >= 1u && pc[0] == 1u);

    tessera.rt[0].prog = 10;                            /* PROGRAM 10: AUTO steps 10, 12 */
    log_n = 0;
    transport_req = 1; blocks(2u * bb);
    transport_req = 2; blocks(2);
    n = pcs_seen(pc, sizeof pc, &before);
    mcheck("PROGRAM 10: AUTO is PROGRAM + the step's place (10, 50, 12)", n >= 3u && pc[0] == 10u && pc[1] == 50u && pc[2] == 12u);

    project_save(0);
    memset(tessera.pcs, 0, sizeof tessera.pcs);
    project_load(0);
    for (i = 0; i < 40u; i++) { events_block(CTL); frame(); }
    mcheck("saved and loaded: STEPS, EVERY and PROG back", tessera.pcs[0].steps == 3u && tessera.pcs[0].every == 1u &&
           tessera.pcs[0].prog[1] == 50u && tsp_seen.at[TSP_PCSEQ]);

    tessera_param_set(0, TX_PC_STEPS, 0);
    log_n = 0;
    transport_req = 1; blocks(2u * bb);
    transport_req = 2; blocks(2); drain();
    n = pcs_seen(pc, sizeof pc, &before);
    mcheck("OFF: no Program Change from PC SEQ", ons() > 0u && n <= 1u && (!n || pc[0] == 10u));   /* (PROGRAM's own, once) */
    project_save(1);
    project_load(1);
    mcheck("OFF everywhere: the project has no PC SEQ part", !tsp_seen.at[TSP_PCSEQ]);

    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, "PC SEQ"); i++)
        ;
    mcheck("FX > PC SEQ: one of FX's pages, after PROGRAM", i < NPAGES && tm_fx_at(i) == tm_fx_at(i - 1u) + 1u &&
           tm_fx_fam(i) == FAM_FX && str_eq(PAGES[i - 1u].title, "PROGRAM"));
    ui.home = 0; ui.page = (uint8_t)i; song.sel = 0; page_entered(); frame();
    turn(EN_K3, 1); turn(EN_K3, 1);
    for (n = 0; n < 5u; n++) turn(EN_K4, 1);
    mcheck("KNOB 3 the step (3), KNOB 4 its PROG (5)", tessera.pcs_sel[0] == 2u && tessera.pcs[0].prog[2] == 5u);
    {
        int16_t *vp;
        char val[16];
        const char *unit = "";
        const param_desc_t *d = page_desc(cur_page(), 3, &vp);
        tessera.pcs_sel[0] = 0;
        d = page_desc(cur_page(), 3, &vp);
        param_format(d, *vp, val, &unit);
        mcheck("..step 1's PROG reads AUTO", str_eq(d->label, "PROG") && str_eq(val, "AUTO"));
    }

    printf("%s\n", mfails ? "FAILED" : "all ok");
    return mfails != 0;
}
