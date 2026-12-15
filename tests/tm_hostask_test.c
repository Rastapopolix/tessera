/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's USB HOST? at start (ui_input.c uh_boot_ask): with no computer on the port 3 s after the splash it
 * asks once; OCT+ turns USB HOST on, OCT- leaves it off; a computer (usb.config) never sees it, and one arriving
 * while it asks calls it off; a menu open holds it back, and past 30 s it no longer asks; MENU > HOST ASK OFF never
 * asks and is kept in the settings (favorites.factory[1][11]). Built as Tessera MIDI by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int hfails;
static void hcheck(const char *what, int ok) { printf("%-66s %s\n", what, ok ? "ok" : "FAIL"); hfails += !ok; }

/* a picture to TM_HOSTASK_PPM/<name>.ppm when set */
static void shot(const char *name)
{
    const char *dir = getenv("TM_HOSTASK_PPM");
    char path[256];
    FILE *f;
    if (!dir) return;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "P6\n240 240\n255\n");
    for (uint32_t i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        fputc((c >> 11) * 255 / 31, f), fputc(((c >> 5) & 63) * 255 / 63, f), fputc((c & 31) * 255 / 31, f);
    }
    fclose(f);
}

static void boot(void)                                  /* a fresh start: the device side, nothing asked yet */
{
    ui_power_on();
    uh.want = 0;
    usb.config = 0;
    uh_ask = 0;
    uh_ask_t0 = 0;
    settings_host_no = 0;
    ui.confirm = 0;
}
static void run_ms(uint32_t ms)                         /* main.c's loop and UI frames for about ms */
{
    for (uint32_t t = 0; t < ms; t += 16u) {
        uh_boot_ask(fm1_ms);
        frame();
    }
}

int main(void)
{
    boot();
    run_ms(1500u);
    hcheck("no computer, 1.5 s: not asked yet", ui.confirm == CF_NONE && uh_ask == 1);
    run_ms(2000u);
    hcheck("no computer, 3.5 s: USB HOST? asked", ui.confirm == CF_USB_HOST);
    {
        char a[24], b[32];
        confirm_text(a, b);
        hcheck("  the question's words", !strcmp(a, "TURN ON USB HOST?") && b[0]);
        frame();
        shot("ask");
    }
    press(B_OCTUP);
    uh_boot_ask(fm1_ms);
    hcheck("OCT+: USB HOST on, the dialog gone", uh.want == 1 && ui.confirm == CF_NONE && uh_ask == 3);
    run_ms(5000u);
    hcheck("  never asked again", ui.confirm == CF_NONE);

    boot();
    run_ms(3500u);
    press(B_OCTDN);
    uh_boot_ask(fm1_ms);
    hcheck("OCT-: USB HOST stays off, done", uh.want == 0 && ui.confirm == CF_NONE && uh_ask == 3);
    run_ms(5000u);
    hcheck("  never asked again", ui.confirm == CF_NONE);

    boot();
    usb.config = 1;                                     /* a computer took the port */
    run_ms(5000u);
    hcheck("a computer on the port: never asked", ui.confirm == CF_NONE && uh_ask == 3 && !uh.want);

    boot();
    run_ms(3500u);
    usb.config = 1;                                     /* the computer enumerated late */
    run_ms(100u);
    hcheck("a computer arriving while asked: the dialog called off", ui.confirm == CF_NONE && !uh.want);

    boot();
    hold(B_HOME);
    hcheck("menu open at start", ui.menu != 0);
    run_ms(5000u);
    hcheck("  a menu open: not asked over it", ui.confirm == CF_NONE && uh_ask == 1);
    hold(B_HOME);
    run_ms(100u);
    hcheck("  menu closed: asked then", ui.confirm == CF_USB_HOST);
    ui.confirm = 0;

    boot();
    hold(B_HOME);
    run_ms(31000u);
    hold(B_HOME);
    run_ms(100u);
    hcheck("past 30 s: no longer asks", ui.confirm == CF_NONE && uh_ask == 3);

    boot();
    hold(B_HOME);
    ui.menu_sel = MI_HOST_ASK;
    frame();
    hcheck("MENU > HOST ASK: ON by default", settings_host_no == 0);
    turn(EN_K2, -1);
    hcheck("  KNOB 2 left: OFF", settings_host_no == 1);
    frame();
    shot("menu");
    {
        persist_t p;
        memset(&p, 0, sizeof p);
        settings_export(&p);
        hcheck("  saved as the tag in row 1 byte 11", p.favorites.factory[1][11] == HOSTNO_TAG);
        settings_host_no = 0;
        p.magic = PERSIST_MAGIC;
        settings_import(&p, (int)sizeof p);
        hcheck("  read back: OFF", settings_host_no == 1);
        p.favorites.factory[1][11] = 0;
        settings_import(&p, (int)sizeof p);
        hcheck("  untagged (older firmware, a fresh unit): ON", settings_host_no == 0);
    }
    settings_host_no = 1;
    hold(B_HOME);
    uh_ask = 0; uh_ask_t0 = 0; uh.want = 0; usb.config = 0;
    run_ms(5000u);
    hcheck("HOST ASK OFF: never asked", ui.confirm == CF_NONE && uh_ask == 3);
    turn(EN_K2, 1);
    printf("%s\n", hfails ? "Tessera MIDI USB HOST? at start: FAIL" : "Tessera MIDI USB HOST? at start: OK");
    return hfails != 0;
}

