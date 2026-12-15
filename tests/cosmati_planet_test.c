/* SPDX-License-Identifier: GPL-3.0-only */
/* Cosmati's CONSTELLATION PLANET (Tessera MIDI's, gen.h GEN_CS_PLANET, in the plugin's and the Daisy's builds): on the
 * GEN sheet, saved as TSP_CSPLN 8 tracks wide (the Daisy's 4 then 0, so the two cross-load), back after a load; none
 * on: no part, a load turns each off. And LANDSCAPE's night alive while stopped (ui_land.c LAND_RIP_STOP). Built as
 * the plugin by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

static uint32_t pack(void)
{
    project_capture(&proj_scratch);
    proj_wire_gen++;
    return tsp_pack(proj_wire_u.raw, &proj_scratch, 1);
}

int main(void)
{
    uint32_t i, len;
    ui_power_on();
    tessera_ensure_init();
    mcheck("PLANET built (GEN_CS_PLANET), its id and help", GEN_CS_PLANET && pid_find(PID_TESS(TX_CS_PLANET)) != 0);
    pid_set(PID_TESS(TX_CS_PLANET), 6u, 1);             /* (on track 7: TSP_CSPLN) */
    mcheck("T7's PLANET on", tessera.constel[6].planet == 1u);
    len = pack();
    mcheck("saved: a TSP_CSPLN part of 8 bytes", tsp_valid(proj_wire_u.raw, len) && tsp_seen.at[TSP_CSPLN] &&
                                                tsp_seen.len[TSP_CSPLN] == 8u && proj_wire_u.raw[tsp_seen.at[TSP_CSPLN] + 6u] == 1u);
    project_save(1);
    pid_set(PID_TESS(TX_CS_PLANET), 6u, 0);
    pid_set(PID_TESS(TX_CS_PLANET), 2u, 1);
    project_load(1);
    for (i = 0; i < 40u; i++) { events_block(CTL); frame(); }
    mcheck("T7: PLANET back on after a load, T3's off", tessera.constel[6].planet && !tessera.constel[2].planet);
    pid_set(PID_TESS(TX_CS_PLANET), 6u, 0);
    len = pack();
    mcheck("none on: no part", tsp_valid(proj_wire_u.raw, len) && !tsp_seen.at[TSP_CSPLN]);
    project_save(2);
    pid_set(PID_TESS(TX_CS_PLANET), 0u, 1);
    project_load(2);
    for (i = 0; i < 40u; i++) { events_block(CTL); frame(); }
    mcheck("a project with none on loads with none", !tessera.constel[0].planet && !tessera.constel[6].planet);
    mcheck("LANDSCAPE: the night alive while stopped (as Tessera MIDI's)", LAND_RIP_STOP == 1);
    printf("%s\n", mfails ? "COSMATI PLANET TEST FAILED" : "cosmati planet test passed");
    return mfails != 0;
}
