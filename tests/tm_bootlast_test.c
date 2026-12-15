/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI: BOOT LAST. SAVE > PROJECT's BOOT past D is LAST: from SLOT, then BOOT follows each save and load, so
 * power-on loads the project last saved or loaded. The settings keep ext.boot the slot (older firmware boots it as a
 * fixed BOOT) and LAST tagged apart (favorites.factory[1][2]); a slot's sheet Boot turns LAST off. Built as Tessera
 * MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

static int mfails;
static void mcheck(const char *what, int ok) { printf("%-72s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }

int main(void)
{
    const uint32_t k = 1;                               /* (PROJECT's knobs: SLOT, BOOT, LOAD, SAVE) */
    persist_t p = {0};
    char v[16];
    const char *u;
    uint32_t i;
    int ok;
    ui_power_on();
    tessera_ensure_init();
    stop_transport();
    memset(proj_bank_len, 0, sizeof proj_bank_len);
    memset(&tmpl, 0, sizeof tmpl);
    trk[1].p[P_LEVEL] = 30;
    project_save(1);                                    /* B: LEVEL 30 */
    settings_boot = 0; settings_boot_last = 0;
    trk[1].p[P_LEVEL] = 41;
    project_save(3);                                    /* D: LEVEL 41, BOOT LAST off: BOOT stays OFF */
    mcheck("BOOT OFF: a save leaves it OFF", !settings_boot && !settings_boot_last);
    go_title("PROJECT");
    song.g[G_SLOT] = 2;
    for (i = 0; i < 6u; i++) edit_param(k, 1);
    param_format(&GP[G_BOOT], pid_get(PID_GLOBAL(G_BOOT), 0), v, &u);
    mcheck("BOOT past D: LAST, from SLOT (B)", settings_boot_last && settings_boot == 2u && str_eq(v, "LAST"));
    project_save(3);
    mcheck("  a save to D: BOOT follows to D", settings_boot_last && settings_boot == 4u);
    project_load(1);
    mcheck("  a load of B: back to B", settings_boot == 2u && trk[1].p[P_LEVEL] == 30);
    trk[1].p[P_LEVEL] = 99;
    bootguard.failed = 0;
    project_boot();
    mcheck("  power-on: B, the last loaded", trk[1].p[P_LEVEL] == 30 && proj_cur == 1u);
    p.magic = PERSIST_MAGIC; p.panel = panel;
    settings_export(&p);
    ok = p.ext.boot == 2u && p.favorites.factory[1][2] == BOOTLAST_TAG && settings_legacy_valid(&p);
    settings_boot = 0; settings_boot_last = 0;
    ok &= settings_import(&p, sizeof p) == 1 && settings_boot_last && settings_boot == 2u;
    mcheck("  kept: ext.boot the slot (older firmware boots it), LAST tagged apart", ok);
    p.favorites.factory[1][2] = 0;
    settings_import(&p, sizeof p);
    mcheck("  the byte untagged: LAST off, BOOT B as before", !settings_boot_last && settings_boot == 2u);
    settings_boot_last = 1;
    song.g[G_SLOT] = PROJ_TMPL;
    edit_param(k, -1);
    edit_param(k, 1);
    mcheck("  LAST chosen with SLOT on the template: BOOT none till a save or a load", settings_boot_last && !settings_boot);
    song.g[G_SLOT] = 2;
    settings_boot = 2;
    sheet_do("Boot");
    mcheck("  a slot's sheet Boot: that slot fixed, LAST off", !settings_boot_last);
    printf(mfails ? "tm bootlast test: %d FAILED\n" : "tm bootlast test: ok\n", mfails);
    return mfails ? 1 : 0;
}
