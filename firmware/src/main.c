/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* MELODEE boot and main loop. Boot order: WDT first, boot-loop guard, fatal vectors,
 * guards; then LCD, input (TIMER5 IRQ, 10 kHz), audio (ALNK0 IRQ). */
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _dsp_start[], _dsp_end[], _dsp_load[], _dt_start[], _dt_end[], _dt_load[];
extern uint32_t _audio_start[], _audio_end[], _audio_load[];
extern uint8_t _app_xip_end[], _resource_start[], _resource_data_start[], _resource_data_end[];
#include "boot_lzma.h"
extern uint32_t _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];
extern uint32_t _ustack_top[];
extern uint8_t _cpu1_stacks_lo[], _cpu1_stacks_hi[], _cpu1_ustack_top[];

/* ABOUT's SPACE (ui_menu.c): what this build leaves free of the flash body (up to _app_xip_end, after the SRAM load
 * images, walked as fm1_cstart unpacks them: 16-byte record, then the stream to a word) and of .data+.bss (96 KiB;
 * the tail feeds the audio arena at run time, so it is room for new code's variables, not memory going spare) */
static void space_report(uint32_t *flash, uint32_t *ram)
{
    uintptr_t end;
    if (_rt_load[0] == BOOT_LZMA_MAGIC) {
        const uint32_t *at = _rt_load;
        for (uint32_t k = 0; k < 5u; k++)
            at += 4u + (at[1] + 3u) / 4u;
        end = (uintptr_t)at;
    } else {                                            /* (MELODEE_COMPRESS_AUDIO=0: each image at its load address) */
        end = (uintptr_t)_audio_load + ((uintptr_t)_audio_end - (uintptr_t)_audio_start);
        if (_audio_end == _audio_start)
            end = (uintptr_t)_data_load + ((uintptr_t)_data_end - (uintptr_t)_data_start);
    }
    *flash = (uintptr_t)_app_xip_end > end ? (uint32_t)((uintptr_t)_app_xip_end - end) : 0u;
    *ram = (uint32_t)((uintptr_t)_resource_data_end - (uintptr_t)_resource_data_start);
}

/* Stack high-water marks (editor AUDIO_STATS flag 64, upstream Melodee 1.5): fm1_cstart paints each stack below what
 * is in use, a reading finds the lowest word written since. The device side of tools/stack_budget.py's estimate */
#define STACK_PAINT 0xA5C3A5C3u
static void stack_paint(uint32_t *lo, uint32_t *hi) { while (lo < hi) *lo++ = STACK_PAINT; }
static uint32_t stack_peak(const uint32_t *lo, const uint32_t *hi)   /* bytes used at most */
{
    const uint32_t *p = lo;
    while (p < hi && *p == STACK_PAINT) p++;
    return (uint32_t)((uintptr_t)hi - (uintptr_t)p);
}
/* v[0..5]: CPU0's user stack used at most, its size, the system stack's, its size; CPU1's user and system stacks used
 * at most (the serial build has none: 0) */
static void stack_report(uint32_t *v)
{
    const uint32_t *u = (const uint32_t *)_ustack_lo, *s = (const uint32_t *)_sstack_lo;
    const uint32_t *c1 = (const uint32_t *)_cpu1_stacks_lo, *c2 = (const uint32_t *)_cpu1_ustack_top;
    if (!((uintptr_t)_cpu1_stacks_hi - (uintptr_t)_cpu1_stacks_lo)) c2 = c1;   /* (a compare of the arrays folds) */
    v[0] = stack_peak(u, _ustack_top); v[1] = (uint32_t)((uintptr_t)_ustack_top - (uintptr_t)u);
    v[2] = stack_peak(s, (const uint32_t *)_sstack_top); v[3] = (uint32_t)((uintptr_t)_sstack_top - (uintptr_t)s);
    v[4] = stack_peak(c1, c2); v[5] = stack_peak(c2, (const uint32_t *)_cpu1_stacks_hi);
}


/* TIMER5 outranks ALNK0, so the scan keeps its 100 us pace while a half buffer renders: before,
 * the ticks stopped for the whole render (0.7 ms idle, several ms loaded), the column lit when it
 * began stayed lit that long (a ~16 Hz flicker over all LEDs, beating with the scan) and the
 * encoders lost frames. Nested in ALNK0 it scans GPIO, counts ms and receives TRS MIDI;
 * USB MIDI polls wait for the first tick after the render,
 * while UART input keeps polling into its single-producer MIDI queue,
 * and the time spent nested is handed to the audio ISR so its load figures stay render-only.
 * The USB audio streams cannot wait for the render (a packet each way per 1 ms frame, a render takes up to
 * ~5 ms): ua_service also runs nested, by elapsed time (every 250 us at most: work spanning ticks does not
 * stretch the next deadline). It touches only the audio endpoints (INDEX is set on every access) and the
 * USB side of the audio rings (audio.c copies with the IRQs off), and usb_poll never runs nested, so the
 * two never interleave. */
void fm1_timer5_irq(void)
{
    static uint32_t sub, owed;
    uint32_t t0 = fm1_ticks(), usb_due = sub % 5u == 0u;
    fm1_timer5_ack();
    melodee_dbg.timer_irqs++;
    AP_START(input_start);fm1_input_tick();
    if(melodee_dbg.in_audio){AP_END(AP_INPUT,input_start);}
    {   /* milliseconds from the 24 MHz TIMER4 (robust to a late tick) */
        static uint32_t last, acc;
        acc += t0 - last;
        last = t0;
        while (acc >= 1000u * FM1_TICKS_PER_US) {
            acc -= 1000u * FM1_TICKS_PER_US;
            fm1_ms++;
        }
    }
    if (usb_due)
        owed |= 1u;                             /* 2 kHz: all USB SIE traffic lives here */
#if MELODEE_UART
    if (sub % 5u == 2u)
        owed |= 2u;                             /* 2 kHz: <= ~7 bytes per call at 31250 baud */
#endif
    if (++sub == 10u)
        sub = 0;
#if MELODEE_USB_AUDIO
    {
        static uint32_t last_ua;
        uint32_t gap = t0 - last_ua;
        if (!last_ua || gap >= 250u * FM1_TICKS_PER_US) {
            if (last_ua && gap > ua.poll_max_ticks)
                ua.poll_max_ticks = gap;
            last_ua = t0;
            AP_START(usb_start);ua_service();
            if(melodee_dbg.in_audio){AP_END(AP_USB,usb_start);}                       /* at most 4 kHz, independent of coalesced ticks */
            gap = fm1_ticks() - t0;
            if (gap > ua.service_max_ticks)
                ua.service_max_ticks = gap;
        }
    }
#endif
    /* TRS RX only touches its DMA ring and publishes timestamped input. It
     * can safely nest in audio; deferring it made clock jitter depend on load. */
#if MELODEE_UART
    if (owed & 2u) {
        AP_START(midi_start);uart_midi_poll();
        if(melodee_dbg.in_audio){AP_END(AP_MIDI_RX,midi_start);}
        owed &= ~2u;
    }
#endif
    if (melodee_dbg.in_audio) {
        melodee_dbg.nested++;
        uint32_t elapsed=fm1_ticks()-t0;t5_nested_ticks+=elapsed;
        if(elapsed>audio_timer5_max_ticks)audio_timer5_max_ticks=elapsed;
#if MELODEE_AUDIO_PROFILE
        audio_profile_add(AP_TIMER5,elapsed);
#endif
        return;
    }
    if (owed & 1u)
        usb_poll();
    owed = 0;
    /* The ISR footer can be preempted after the C audio-active flag clears.
     * Its conservative bound therefore needs ordinary TIMER5 service too. */
    uint32_t elapsed=fm1_ticks()-t0;
    if(elapsed>audio_timer5_max_ticks)audio_timer5_max_ticks=elapsed;
}
extern void isr_timer5(void);

static void timer5_start(void)                 /* OSC /4 = 6 MHz, PRD 600 -> 10 kHz */
{
    fm1_timer5_start(isr_timer5, 4);   /* above ALNK0 (3): the scan nests into the render (see fm1_timer5_irq) */
}

/* The voices CPU1 + CPU0 carry at the clock running: the SPL's 360 MHz, or a 320 that a soft reset kept from a
 * 1.3.x / 1.4 rc session until power-off (hal/fm1_clock.h: Melodee never writes the PLL) */
static void clock_boot(void)
{
    uint32_t m = fm1_clock_mult();
    vbudget_cpu1 = VBUDGET * (m ? fm1_clock_mhz_of(m) : 360u) / 360u;
}

/* the crash screen: the fault's registers, each named, then where it was (the audio interrupt, or the main loop's
 * breadcrumb: its drawing stage and page) and how long after the start. A photo of it finds the line in the build
 * (VEC and PC first). The where is kept with the record (melodee_dbg, .noinit) for ABOUT after the restart */
static void crash_line(uint32_t y, const char *label, uint32_t v)
{
    char b[12];
    hexs(b, v);
    draw_text_line(16, y, 60, &AF_M, label, UI_CRASH_INK, UI_CRASH_BG, 0);
    draw_text_line(80, y, 150, &AF_M, b, UI_CRASH_INK, UI_CRASH_BG, 0);
}
static void fm1_fault(const fm1_crash_t *c)
{
    char b[32];
    uint32_t t0;
#if MELODEE_DUAL_CORE
    if (audio_worker_online)
        fm1_core1_bar_set();                          /* one core on every boot until power-off */
#endif
    fm1_audio_stop();
    melodee_dbg.crash_audio = melodee_dbg.in_audio;   /* (before anything else can change them) */
    melodee_dbg.crash_stage = melodee_dbg.stage;
    melodee_dbg.crash_page = melodee_dbg.page;
    melodee_dbg.crash_magic = DBG_CRASH_MAGIC;
    scr_wake_now();
    lcd_fill(0, 0, 240, 240, UI_CRASH_BG);            /* fixed, outside the palettes */
    draw_text_line(0, 8, 240, &AF_M, "TESSERA CRASH", UI_CRASH_INK, UI_CRASH_BG, 1);
    crash_line(40, "VEC", c->vec);
    crash_line(60, "PC", c->pc);
    crash_line(80, "RETS", c->rets);
    crash_line(100, "EMU", c->emu);
    crash_line(120, "DBG", c->dbg);
    crash_where(b, melodee_dbg.crash_audio, melodee_dbg.crash_stage, melodee_dbg.crash_page, c->uptime_ms);
    draw_text_line(0, 152, 240, &AF_S, b, UI_CRASH_INK, UI_CRASH_BG, 1);
    draw_text_line(0, 200, 240, &AF_S, "PHOTO THIS SCREEN: IT RESTARTS", UI_CRASH_INK, UI_CRASH_BG, 1);
    t0 = fm1_ticks();
    while ((uint32_t)(fm1_ticks() - t0) < 4000u * 1000u * FM1_TICKS_PER_US)
        ;
    fm1_reboot();
}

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

static void fm1_main(void)
{
    int32_t knob = 512 * 16;
    fm1__pc_out(6,0);                         /* codec held quiet before flash and splash */
    settings_init();                           /* a readable default palette before loading flash */
    lcd_init();                                /* maintenance must be visible before any boot writes */
    lcd_fill(0, 0, 240, 240, T_BG);            /* (black, not the splash: the saved ink is not read yet) */
    lcd_sync();
    dsp_tables_init();                        /* the RAM lookup tables (FM6), before anything renders */
    persist_boot();
#if MELODEE_OTA
    if (flash_ok && boot_work.state != 2u)
        ota_boot_cleanup();                             /* staging area left by an update */
#endif
    settings_init();
    if (gamma_get() != GAMMA_DEF)
        lcd_gamma_switch(gamma_get());                 /* MENU > PANEL GAMMA, saved (lcd_init: the default) */
    clock_boot();                             /* the voice budget at the clock found (never changed) */
    if (boot_work.state != 2u)
        splash("FM-1 FIRMWARE");
    if (melodee_dbg.magic != DBG_MAGIC) {
        memset(&melodee_dbg, 0, sizeof melodee_dbg);
        melodee_dbg.magic = DBG_MAGIC;
    }
    melodee_dbg.boots++;
    melodee_dbg.max_us = 0;
    melodee_dbg.in_audio = 0;                       /* .noinit: a reset inside the audio ISR left it set, and
                                                       TIMER5 would treat every tick as nested (no USB poll) */
    melodee_dbg.prev_stage = melodee_dbg.stage;     /* a WDT reset leaves the last breadcrumb here */
    melodee_dbg.prev_page = melodee_dbg.page;
    melodee_dbg.prev_home = melodee_dbg.home;
    melodee_dbg.prev_frames = melodee_dbg.ui_frames;
    melodee_dbg.prev_rst = fm1_boot.p3_rst;
    fm1_input_init();
    fm1_adc_init();
    panel_init();
    melodee_init();
#if MELODEE_DUAL_CORE
    /* One core if stock supply setup failed, after a crash in the first 30 s (a second would enter UBOOT),
     * and until power-off once CPU1 was retired or CPU0 crashed beside it. */
    if (fm1_power_ready && !bootguard.failed && !fm1_core1_barred())
        fm1_multicore_start();              /* bounded handshake; failure keeps serial rendering */
    /* CPU1 starts through mask-ROM before it reaches our RAM worker. Restrict
     * instruction fetch only after that bootstrap has returned, or stopped
     * the core on timeout. The captured first-device fault was DBG bit 10
     * (c1_pc_limit_err_r) while CPU0 waited for the ready handshake. */
    fm1_guard_enable(FM1_GUARD_PC);
#endif
#if TESSERA_MIDI_ONLY && TESS_ATLAS_BANKS
    gen_atlas_unpack();                       /* (ATLAS's genre banks out of their packed copy, before the audio: gen.c) */
#endif
    audio_init();
    usb_start();
#if MELODEE_UART
    uart_midi_init();
#endif
    timer5_start();
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    fm1_delay_ms(30);
    if ((fm1_in.buttons & 3u) == 3u) {
        panel_setup();                        /* OCT- + OCT+ held at power-on */
        settings_save();
        splash("FM-1 FIRMWARE");              /* (the bed back for the tiles) */
    }
    glo_restore();                            /* CLK TUNE MIDI ROUT as last used, */
    project_boot();                           /* then the BOOT project or the template (they keep them) */
    splash_lay(400, boot_work.state != 2u);   /* the mosaic set in the boot's wait (src/splash.c) */
    fm1_audio_unmute();                       /* the codec settled on silent I2S since audio_init: no cold-boot click
                                               * (upstream dea0e59) */
    if (boot_work.state != 2u)
        lcd_fill(0, 0, 240, 240, T_BG);

    for (;;) {
        uint32_t m = fm1_ms;
        fm1_wdt_feed();
#if TESSERA_MIDI_ONLY && TESS_GENERATE
        {   /* (TESSERA_MIDI_GENERATE=1 only, measuring: keeps GENERATE in the link; Tessera MIDI has no GENERATE) */
            static volatile uint8_t gen_probe;
            static volatile uint32_t gen_arg[3];   /* (all runtime values: no style folded away) */
            if (gen_probe) { gen_probe = 0; generate(gen_arg[0], m, gen_arg[1], gen_arg[2]); }
        }
#endif
#if MELODEE_USB_HOST
        uh_task(fm1_ms);                                /* before usb_retry: a host port is not retried as a device */
        if (uh.msg) {                                   /* (on / off is the menu's value, not a toast; literals,
                                                         * so tests/msg_len_test.py sees they fit the header) */
            if (uh.msg >= UH_MSG_MIDI)
                ui_say("USB ", uh.msg == UH_MSG_MIDI ? "MIDI READY" : uh.msg == UH_MSG_NOMIDI ? "NO MIDI" :
                               uh.msg == UH_MSG_LOW ? "LOW SPEED" : "DEVICE LOST");
            if (uh.msg == UH_MSG_NOMIDI || uh.msg == UH_MSG_LOW)   /* what each hub port had: ABOUT */
                str_cpy(ui.msg2, "USB SCAN: ABOUT", sizeof ui.msg2);
            uh.msg = 0;
        }
#endif
        usb_retry(fm1_ms);
#if MELODEE_USB_HOST && TESSERA_MIDI_ONLY
        uh_boot_ask(fm1_ms);                            /* USB HOST? when no computer took the port (ui_input.c) */
#endif
#if MELODEE_USB_AUDIO
        if (ua_off_apply(fm1_ms)) {                     /* the menu switched Melodee Out / In: the host re-reads */
            settings_save();                            /* while off the bus: no USB deadline missed */
            ui_say("USB ", "RECONNECT");
        }
#endif
        if (fm1_ms > 30000u && bootguard.pending) {     /* a crash or hang in the first 30 s counts */
            bootguard.pending = 0;
            bootguard.failed = 0;
        }
        {
            int32_t b = fm1_adc_read(FM1_ADC_BATT);     /* battery: slow IIR */
            if (b > 0)
                song.batt_raw = song.batt_raw ? song.batt_raw + (b - song.batt_raw) / 32 : b;
        }
        {                                               /* 5 V in and the AC79's charger (SDK p33.h), read only, twice a
                                                         * second; a read that timed out keeps the last (ui_draw.c) */
            static uint32_t pwr_ms;
            if (fm1_ms - pwr_ms >= 500u) {
                uint32_t to = fm1_p33_timeouts;
                uint8_t a = fm1_p33_read(0xA1u), c = fm1_p33_read(0x19u), e = fm1_p33_read(0x1Au);
                pwr_ms = fm1_ms;
                if (fm1_p33_timeouts == to) {
                    song.pwr[0] = a;
                    song.pwr[1] = c;
                    song.pwr[2] = e;
                }
            }
        }
        {
            int32_t a = fm1_adc_read(FM1_ADC_MASTER);
            if (a >= 0) {
                uint32_t k10;
                knob += (a * 16 - knob) / 8;
                k10 = (uint32_t)(knob / 16);
                song.master_q12 = (k10 * k10) >> 8;            /* 0 .. ~4096 */
                panel_out_master = (uint16_t)k10;              /* (editor.c ED_PANEL) */
#if TESSERA_MIDI_ONLY
                tm_master_tick(k10);                           /* (no sound: what MENU > MASTER KNOB picks, ui.c) */
#endif
            }
        }
        {   /* OCT- + OCT+ held 5 s: enter UBOOT with RAM intact (debug / update); a countdown
             * shows from 2 s over the whole screen (the menu and the dialogs too: ui_draw), letting
             * go cancels it */
            static uint32_t t0;
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
            if ((fm1_in.buttons & both) != both) {
                if (ui.uboot) {
                    ui.uboot = 0;
                    ui.force = 1;                       /* what the countdown covered */
                    ui_message("UPDATE STOPPED");
                }
                t0 = fm1_ms;
            } else if (fm1_ms - t0 > 2000u && fm1_ms - t0 <= 5000u) {
                uint32_t left = (5000u - (fm1_ms - t0) + 999u) / 1000u;
                if (left != ui.uboot) {
                    ui.uboot = (uint8_t)left;
                    ui.force = 1;
                }
            } else if (fm1_ms - t0 > 5000u) {
                fm1_audio_stop();
                scr_wake_now();
                lcd_fill(0, 0, 240, 240, T_BG);
                draw_text_box(0, 110, 240, &AF_M, "UBOOT", T_THEME, 1);
                usb_detach();
                fm1_delay_ms(30);
                reset_intended();
                fm1_enter_uboot();
            }
        }
#if !TESSERA_MIDI_ONLY                                  /* (Tessera MIDI: no DX7 SysEx in, usb.c) */
        fm6_service();                                  /* DX7 SysEx for FM6, a pending FM6 settings save */
#endif
        native_relink_service();                        /* after a project load: FM6 tracks back to their user slots */
#if MELODEE_OTA
        ed_service();                                   /* web editor SysEx */
        ota_service();                                  /* M-UPGRADE handshake */
#if TESS_BIG_SCREEN
        bs_service(fm1_ms);                             /* BIG SCREEN: rows waiting, the name, redraws */
#endif
        if (usb.ota_req) {                              /* M-UPGRADE upgrade command */
            usb.ota_req = 0;
            panic_req = (1u << NTRK) - 1u;               /* every track (bit per track) */
            if (flash_ok)
                ota_session();                          /* returns only if nothing was committed */
            lcd_fill(0, 0, 240, 240, T_BG);
            ui.force = 1;
        }
#endif
        if (usb.uboot_req) {                            /* SysEx F0 22 24 35 7D F7 from the host */
            fm1_audio_stop();
            lcd_fill(0, 0, 240, 240, T_BG);
            draw_text_box(0, 110, 240, &AF_M, "UBOOT (USB)", T_THEME, 1);
            fm1_delay_ms(20);
            usb_detach();
            fm1_delay_ms(30);
            reset_intended();
            fm1_enter_uboot();
        }
#if MELODEE_CDC
        cdc_task();
#endif
        melodee_dbg.ui_frames++;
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
}

/* one boot-compressed load image at rec (tools/boot_audio.py: MAGIC, packed bytes, raw bytes, 0, the stream) into
 * start .. end; the next record. The decoder's tables borrow the audio working arena, unused until resources_init. */
static __attribute__((noinline)) const uint32_t *boot_image(const uint32_t *rec, uint32_t *start, uint32_t *end)
{
    uint32_t bytes = (uint32_t)((uintptr_t)end - (uintptr_t)start), packed;
    if ((uintptr_t)(rec + 4) > (uintptr_t)_app_xip_end || rec[0] != BOOT_LZMA_MAGIC || rec[2] != bytes || rec[3] != 0)
        fm1_enter_uboot();
    packed = rec[1];
    if (packed > (uintptr_t)_app_xip_end - (uintptr_t)(rec + 4) ||
        !boot_lzma((uint8_t *)start, bytes, (const uint8_t *)(rec + 4), packed, (uint16_t *)_resource_start))
        fm1_enter_uboot();
    return rec + 4 + (packed + 3u) / 4u;
}
_Static_assert(BOOT_LZMA_PROBS * 2u <= 49152u, "boot decoder tables fit the audio working arena's minimum");

void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt;
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    fm1_core1_stop();                      /* hold CPU1 before clearing/copying application RAM */
    if (bootguard.magic != BOOTGUARD_MAGIC) {
        bootguard.magic = BOOTGUARD_MAGIC;
        bootguard.failed = 0;
        bootguard.pending = 0;
    }
    if (bootguard.pending)
        bootguard.failed++;
    bootguard.pending = 1;
    if (bootguard.failed >= 2u) {
        bootguard.failed = 0;
        bootguard.pending = 0;
        fm1_enter_uboot();
    }
    fm1_irq_init();
    {   /* (IRQs off, CPU1 held: the system stack and CPU1's are unused; this frame's own is kept) */
        uint32_t here;
        stack_paint((uint32_t *)_ustack_lo, (uint32_t *)((uintptr_t)&here & ~3u) - 64);
        stack_paint((uint32_t *)_sstack_lo, (uint32_t *)_sstack_top);
        stack_paint((uint32_t *)_cpu1_stacks_lo, (uint32_t *)_cpu1_stacks_hi);
    }
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (d = _pool_start; d < _pool_end; d++)
        *d = 0;
    if (_rt_load[0] == BOOT_LZMA_MAGIC) {
        /* the SRAM load images boot-compressed (tools/boot_audio.py), one after another in their load order; one
         * that does not unpack exactly: update mode */
        const uint32_t *at = _rt_load;
        at = boot_image(at, _rt_start, _rt_end);       /* flash driver code that must run from RAM */
        at = boot_image(at, _dsp_start, _dsp_end);     /* DSP code: audio is stopped while NOR is busy */
        at = boot_image(at, _dt_start, _dt_end);       /* the oscillator correction tables */
        at = boot_image(at, _data_start, _data_end);
        (void)boot_image(at, _audio_start, _audio_end);
    } else {                                    /* MELODEE_COMPRESS_AUDIO=0: the raw-copy reference profile */
        for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
            *d = *s;
        for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
            *d = *s;
        for (s = _dsp_load, d = _dsp_start; d < _dsp_end; s++, d++)
            *d = *s;
        for (s = _dt_load, d = _dt_start; d < _dt_end; s++, d++)
            *d = *s;
        for (s = _audio_load, d = _audio_start; d < _audio_end; s++, d++)
            *d = *s;                            /* resident audio profile: executable ordinary SRAM */
    }
    fm1_code_sync();
    fm1_mailbox_clear();
    fm1_power_ready = (uint8_t)fm1_power_init(); /* stock V15 supplies before cache, peripherals or CPU1 */
#if MELODEE_CACHE_RAM
    {   /* XIP-to-SRAM exceeds the direct-call range on pi32v2. */
        void (*volatile init)(uint32_t) = fm1_cache_init;
        init(bootguard.failed);             /* copied RAM code; IRQs off, CPU1 held */
    }
#endif
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS
#if !MELODEE_DUAL_CORE
                     | FM1_GUARD_PC
#endif
                     );
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    fm1_main();
    for (;;)
        ;
}
