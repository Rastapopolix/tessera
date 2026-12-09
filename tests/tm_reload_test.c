/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI: RELOAD (Spektro NGEN's PATTERN + RETURN). PROJECT's sheet on the slot the music came from or was last
 * saved to offers Reload in place of Load: the project back as that slot holds it, after live changes. Stopped: at
 * once; playing: on the next bar line, playing on; Reload again before the line calls it off.
 * Another slot's sheet keeps Load. Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

static void bar_on(void)                            /* the sequencer to the next bar line, then a frame (the main loop) */
{
    uint32_t b = bar_n, n;
    for (n = 0; n < 64u && bar_n == b; n++) units_block(seq_beat_samples());
    frame();
    events_block(CTL);                                  /* (transport_req: PLAY again) */
}
static void to_project_page(uint32_t slot)
{
    uint32_t i;
    for (i = 0; i < NPAGES && PAGES[i].graph != GR_SLOTS; i++)
        ;
    ui.home = 0;
    ui.page = (uint8_t)i;
    page_entered();
    song.g[G_SLOT] = (int16_t)(slot + 1u);
    pop.on = 0;
    frame();
}

int main(void)
{
    ui_power_on();
    tessera_ensure_init();
    trk[0].p[P_LEVEL] = 90;
    project_save(1);                                    /* (the music's slot: B) */
    mcheck("saved to B: B is the music's slot", project_cur_is(1) && !project_cur_is(0));

    to_project_page(1);
    press(B_OCTUP);
    mcheck("PROJECT, B's sheet: Reload first, no Load", pop.on == POP_SHEET && str_eq(pop.rows[0].label, "Reload") &&
           str_eq(pop.rows[1].label, "Save here"));
    pop.on = 0;
    project_save(0);
    project_load(1);
    to_project_page(0);
    press(B_OCTUP);
    mcheck("another slot's sheet (A): Load", pop.on == POP_SHEET && str_eq(pop.rows[0].label, "Load"));
    pop.on = 0;
    to_project_page(1);

    trk[0].p[P_LEVEL] = 40;                             /* live changes */
    sheet_do("Reload");
    mcheck("stopped, changed: Reload puts it back at once (RELOADED)", trk[0].p[P_LEVEL] == 90 && msg_is("RELOADED") &&
           project_cur_is(1));

    transport_req = 1;
    events_block(CTL);
    mcheck("PLAY", song.playing);
    units_block(seq_beat_samples());                    /* (into the bar) */
    trk[0].p[P_LEVEL] = 40;
    ui.msg_t = 0;
    project_reload();
    mcheck("playing: RELOAD ON BAR, nothing yet", msg_is("RELOAD ON BAR") && trk[0].p[P_LEVEL] == 40);
    frame();
    mcheck("..a frame within the bar: still waiting", trk[0].p[P_LEVEL] == 40);
    bar_on();
    mcheck("..the bar line: back as saved, playing on from the top", trk[0].p[P_LEVEL] == 90 && song.playing &&
           bar_n == 0u && project_cur_is(1));

    units_block(seq_beat_samples());
    trk[0].p[P_LEVEL] = 40;
    project_reload();
    project_reload();
    mcheck("Reload twice before the line: RELOAD OFF", msg_is("RELOAD OFF"));
    bar_on();
    mcheck("..the bar line: the live changes stay", trk[0].p[P_LEVEL] == 40 && song.playing);

    project_reload();
    transport_req = 2;
    events_block(CTL);
    frame();
    mcheck("waiting, then STOP: reloaded at once, stopped", trk[0].p[P_LEVEL] == 90 && !song.playing);

    trk[0].p[P_LEVEL] = 40;
    transport_req = 1;
    events_block(CTL);
    project_reload();
    project_load(0);                                    /* (another slot loaded meanwhile: no RELOAD after it) */
    trk[0].p[P_LEVEL] = 41;
    transport_req = 1;
    events_block(CTL);
    bar_on();
    mcheck("waiting, another project loaded: the RELOAD is off", trk[0].p[P_LEVEL] == 41 && project_cur_is(0));

    printf("%s\n", mfails ? "FAIL" : "ok");
    return mfails ? 1 : 0;
}
