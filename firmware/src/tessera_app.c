/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Tessera as the platform's app: what main.c (the platform's boot and main loop) calls at each step. The platform
 * keeps the hardware's duties (the watchdog, the clocks, both cores, USB, TRS MIDI, the update and UBOOT entries, the
 * battery and charger, the crash screen); the app has its settings, splash, panel, projects and its whole UI. Each
 * hook is the code main.c ran at that point before the split, unchanged and in the same order. Another app on the
 * platform (tools/build.py --app) defines the same hooks. Included just before main.c. APP_HOOK: each is called
 * from one place, so it is inlined there, as the code was before the split (no flash spent on the calls). */
#define APP_HOOK static inline __attribute__((always_inline))

/* ---- boot, in order */

/* power-on: the parts with their default sounds (TRK_DEF); the sequencers empty */
static void melodee_init(void)
{
    uint32_t i;
    chain_defaults(&chain_config);
    pattern_init();
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    TRK_DEF_SONG();
    undo_depth++;                             /* (no undo copy of the power-on loads) */
    fm6_init();                               /* every track's FM6 patch: the init voice */
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        track_defaults(t);
        set_engine_of(t, TRK_DEF[i][0]);
        apply_preset_to(t, TRK_DEF[i][1]);    /* with its sends */
        if (TRK_DEF[i][0] != ENGI_DRUM)
            TRK_DEF_SCALE_OF(t);
        t->engine = t->eng_req;
        track_defaults_steps(t);              /* (a sound load never touches them) */
        pat_sig[i] = steps_sig(t);            /* (empty: not the user's) */
        pat_last[i] = 0;
    }
    undo_depth--;
    song.sel = 0;
    song.master_q12 = 2048;
    ui.home = 1;
    ui.force = 1;
}


APP_HOOK void app_boot_settings(void)                    /* before the LCD: a readable palette for maintenance screens */
{
    settings_init();                                   /* a readable default palette before loading flash */
}

APP_HOOK void app_boot_storage(void)                     /* after the LCD is black: tables, flash, saved settings */
{
    dsp_tables_init();                                 /* the RAM lookup tables (FM6), before anything renders */
    persist_boot();
#if MELODEE_OTA
    if (flash_ok && boot_work.state != 2u)
        ota_boot_cleanup();                            /* staging area left by an update */
#endif
    settings_init();
    if (gamma_get() != GAMMA_DEF)
        lcd_gamma_switch(gamma_get());                 /* MENU > PANEL GAMMA, saved (lcd_init: the default) */
}

/* The voices CPU1 + CPU0 carry at the clock running: the SPL's 360 MHz, or a 320 that a soft reset kept from a
 * 1.3.x / 1.4 rc session until power-off (hal/fm1_clock.h: Melodee never writes the PLL) */
APP_HOOK void app_boot_clock(uint32_t mhz)
{
    vbudget_cpu1 = VBUDGET * mhz / 360u;
}

APP_HOOK void app_boot_splash(void)
{
    if (boot_work.state != 2u)
        splash("FM-1 FIRMWARE");
}

APP_HOOK void app_boot_state(void)                       /* after the inputs and the ADC: the panel, the power-on song */
{
    panel_init();
    melodee_init();
}

APP_HOOK void app_boot_cores(void)                       /* after both cores are up (or one), before the audio */
{
#if TESSERA_MIDI_ONLY && TESS_ATLAS_BANKS
    gen_atlas_unpack();                       /* (ATLAS's genre banks out of their packed copy, before the audio: gen.c) */
#endif
}

APP_HOOK void app_boot_start(void)                       /* the audio, USB and the IRQs running: the saved state */
{
    if ((fm1_in.buttons & 3u) == 3u) {
        panel_setup();                        /* OCT- + OCT+ held at power-on */
        settings_save();
        splash("FM-1 FIRMWARE");              /* (the bed back for the tiles) */
    }
    glo_restore();                            /* CLK TUNE MIDI ROUT as last used, */
    project_boot();                           /* then the BOOT project or the template (they keep them) */
    splash_lay(400, boot_work.state != 2u);   /* the mosaic set in the boot's wait (src/splash.c) */
}

APP_HOOK void app_boot_shown(void)                       /* the codec unmuted: the first frame's bed */
{
    if (boot_work.state != 2u)
        lcd_fill(0, 0, 240, 240, T_BG);
}

/* ---- the main loop, in order */

APP_HOOK void app_loop_start(uint32_t ms)
{
    (void)ms;
#if TESSERA_MIDI_ONLY && TESS_GENERATE
    {   /* (TESSERA_MIDI_GENERATE=1 only, measuring: keeps GENERATE in the link; Tessera MIDI has no GENERATE) */
        static volatile uint8_t gen_probe;
        static volatile uint32_t gen_arg[3];   /* (all runtime values: no style folded away) */
        if (gen_probe) { gen_probe = 0; generate(gen_arg[0], ms, gen_arg[1], gen_arg[2]); }
    }
#endif
}

#if MELODEE_USB_HOST
APP_HOOK void app_usb_host(void)                         /* after uh_task: what the host port found, as a message */
{
    if (uh.msg) {                                   /* (on / off is the menu's value, not a toast; literals,
                                                     * so tests/msg_len_test.py sees they fit the header) */
        if (uh.msg >= UH_MSG_MIDI)
            ui_say("USB ", uh.msg == UH_MSG_MIDI ? "MIDI READY" : uh.msg == UH_MSG_NOMIDI ? "NO MIDI" :
                           uh.msg == UH_MSG_LOW ? "LOW SPEED" : "DEVICE LOST");
        if (uh.msg == UH_MSG_NOMIDI || uh.msg == UH_MSG_LOW)   /* what each hub port had: ABOUT */
            str_cpy(ui.msg2, "USB SCAN: ABOUT", sizeof ui.msg2);
        uh.msg = 0;
    }
}
#endif

APP_HOOK void app_usb_retried(uint32_t ms)               /* after usb_retry */
{
    (void)ms;
#if MELODEE_USB_HOST && TESSERA_MIDI_ONLY
    uh_boot_ask(ms);                                /* USB HOST? when no computer took the port (ui_input.c) */
#endif
}

#if MELODEE_USB_AUDIO
APP_HOOK void app_usb_audio_switched(void)               /* the menu switched Tessera Out / In: the host re-reads */
{
    settings_save();                                /* while off the bus: no USB deadline missed */
    ui_say("USB ", "RECONNECT");
}
#endif

APP_HOOK void app_battery(int32_t b)                     /* a battery reading: slow IIR */
{
    song.batt_raw = song.batt_raw ? song.batt_raw + (b - song.batt_raw) / 32 : b;
}

APP_HOOK void app_power(uint8_t a, uint8_t c, uint8_t e) /* 5 V in and the charger, twice a second (ui_draw.c) */
{
    song.pwr[0] = a;
    song.pwr[1] = c;
    song.pwr[2] = e;
}

APP_HOOK void app_master(uint32_t k10)                   /* the master knob, 0..1023, smoothed */
{
    song.master_q12 = (k10 * k10) >> 8;            /* 0 .. ~4096 */
    panel_out_master = (uint16_t)k10;              /* (editor.c ED_PANEL) */
#if TESSERA_MIDI_ONLY
    tm_master_tick(k10);                           /* (no sound: what MENU > MASTER KNOB picks, ui.c) */
#endif
}

/* UBOOT: the two buttons held 5 s, the countdown shown from 2 s */
APP_HOOK uint32_t app_uboot_buttons(void)
{
    return (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
}

APP_HOOK void app_uboot_countdown(uint32_t left)         /* 0: let go before the end */
{
    if (!left) {
        if (ui.uboot) {
            ui.uboot = 0;
            ui.force = 1;                       /* what the countdown covered */
            ui_message("UPDATE STOPPED");
        }
    } else if (left != ui.uboot) {
        ui.uboot = (uint8_t)left;
        ui.force = 1;
    }
}

static void app_uboot_screen(const char *what, uint32_t wake)   /* the screen before UBOOT, the audio stopped */
{
    if (wake)
        scr_wake_now();
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 110, 240, &AF_M, what, T_THEME, 1);
}

APP_HOOK void app_service(uint32_t ms)                   /* SysEx and saves between frames (before ota_service) */
{
    (void)ms;
#if !TESSERA_MIDI_ONLY                                  /* (Tessera MIDI: no DX7 SysEx in, usb.c) */
    fm6_service();                                  /* DX7 SysEx for FM6, a pending FM6 settings save */
#endif
    native_relink_service();                        /* after a project load: FM6 tracks back to their user slots */
#if MELODEE_OTA
    ed_service();                                   /* web editor SysEx */
#endif
}

APP_HOOK void app_service_after(uint32_t ms)             /* after ota_service */
{
    (void)ms;
#if MELODEE_OTA && TESS_BIG_SCREEN
    bs_service(ms);                                 /* BIG SCREEN: rows waiting, the name, redraws */
#endif
}

APP_HOOK void app_quiet(void)                            /* before an update: every note off */
{
    panic_req = (1u << NTRK) - 1u;                  /* every track (bit per track) */
}

APP_HOOK void app_redraw(void)                           /* after an update that committed nothing */
{
    lcd_fill(0, 0, 240, 240, T_BG);
    ui.force = 1;
}

APP_HOOK int app_flash_ok(void) { return flash_ok; }

APP_HOOK void app_frame(uint32_t m)                      /* the UI's frame, ~60 a second */
{
    melodee_dbg.page = ui.page;
    melodee_dbg.home = ui.home;
    melodee_dbg.stage = 1;
    ui_input();
    glo_poll();                                     /* a kept GLO value changed: the settings, later */
    settings_poll();                              /* queued settings save: only while stopped */
    melodee_dbg.stage = 2;
    ui_leds();
    ui_draw();
#ifdef ANN_VER
    ui_speak(fm1_ms);                               /* the screen reader: what changed (ui_speak.c) */
#endif
    melodee_dbg.stage = 9;
    while (fm1_ms - m < 15u) {                               /* ~60 UI frames/s at most */
        ui_input();
#if MELODEE_OTA
        ed_service();                       /* editor replies without waiting for the next frame */
#endif
    }
}
