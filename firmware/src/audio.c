/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* I2S output (ALNK0 -> external codec) and the
 * audio ISR: per half buffer, blocks of CTL samples: mix_block (mix.c: events ->
 * each synth part -> dist -> level / pan -> sends -> buses -> master) -> 24-bit stereo. */
/* registers: hal/fm1_audio.h */
#define HALF_WORDS (HALF_FRAMES * 2u)
#define DAC_TICKS 544u            /* TIMER4 ticks per I2S frame (24 MHz / 44,117.6 Hz) */
#define OUT_SHIFT 7               /* Q15 -> 24-bit, -6 dBFS ceiling (M0f ran clean at -18 dBFS) */

static int32_t abuf[2u * HALF_WORDS] __attribute__((aligned(32)));

/* diagnostics, kept across resets and UBOOT entry: read with `fm1t memr` */
#define DBG_MAGIC 0x44424731u                       /* "DBG1" */
struct melodee_dbg {
    uint32_t magic, halves, max_us, nested, in_audio, late, timer_irqs, ui_frames;
    uint32_t last_us, cpu_q8, boots;
    uint32_t stage, page, home;           /* where the main loop is (breadcrumbs) */
    uint32_t prev_stage, prev_page, prev_home, prev_rst, prev_frames;   /* as found at boot */
    uint32_t crash_magic, crash_audio, crash_stage, crash_page;   /* where the last crash was (main.c fm1_fault) */
} melodee_dbg __attribute__((section(".noinit")));
#define DBG_CRASH_MAGIC 0x43524831u                 /* "CRH1": crash_audio .. crash_page are a crash's */
static volatile uint32_t audio_halves,audio_max_us;
static uint32_t audio_full_last_us,audio_full_max_us,audio_deadline_misses,audio_target_exceeded;
/* Written by the assembly wrapper, observed at the following interrupt. */
volatile uint32_t fm1_audio_irq_start_ticks,fm1_audio_irq_elapsed_ticks;
static uint32_t audio_irq_max_ticks,audio_timer5_max_ticks;
#define AUDIO_DEADLINE_TICKS (HALF_FRAMES*544u)
#define AUDIO_TARGET_TICKS (AUDIO_DEADLINE_TICKS*80u/100u)
static volatile uint32_t t5_nested_ticks;              /* TIMER4 ticks TIMER5 spent nested in this ISR (main.c) */
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N];
static uint32_t scope_w;

static void audio_block(int32_t *out, uint32_t n, uint32_t t_out)   /* the app's block, then Q15 -> 24 bit */
{
    uint32_t i;
    app_audio_block(out, n, t_out);
    AP_START(output_start);
#if MELODEE_USB_AUDIO
    /* USB capture copies the stereo mix or the stems, both before MASTER; computer playback follows capture at
     * USB VOLUME (apart from MASTER).
     * TIMER5 serves the endpoints nested in this render (main.c): only this short copy goes without IRQs,
     * stream resets and alternate changes included, not the synth and mixer work */
    fm1_irq_off();
    if (usb.up && usb.config && !usb.suspended)
        ua_audio(out, app_audio_stems(), n, app_audio_usb_q12());   /* (the app's stems and USB VOLUME) */
    fm1_irq_on();
#endif
    app_audio_post(out, n);
    for (i = 0; i < n; i++) {
        if (i & 1u)
            scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)out[2u * i];
        out[2u * i] *= 1 << OUT_SHIFT;
        out[2u * i + 1u] *= 1 << OUT_SHIFT;
#if defined(MELODEE_BENCH_SILENT) && MELODEE_BENCH_SILENT
        /* Bench builds silence only the physical output. Full engine/mixer work,
         * scope and USB capture still run; never use track mutes for timing. */
        out[2u * i] = out[2u * i + 1u] = 0;
#endif
    }
    AP_END(AP_OUTPUT,output_start);
}

void fm1_alnk0_irq(void)                       /* via isr_alnk0 (hal/fm1_isr.S) */
{
    uint8_t p;
    uint32_t t0;
    AP_START(half_start);
    if(fm1_audio_irq_elapsed_ticks>audio_irq_max_ticks)audio_irq_max_ticks=fm1_audio_irq_elapsed_ticks;
    melodee_dbg.in_audio = 1;                   /* first: TIMER5 nests from here on (main.c) */
    p = fm1_audio_pending();
    t0 = fm1_ticks();
    t5_nested_ticks = 0;
    fm1_audio_ack_aux(p);
    if (p & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half(), b, us;
        int32_t *o = &abuf[half * HALF_WORDS];
        app_audio_half();                       /* (Tessera: a shed the last half asked for) */
#if MELODEE_DUAL_CORE
        audio_worker_check();                   /* a CPU1 that misread or faulted: render alone from here */
#endif
        for (b = 0; b < HALF_FRAMES; b += CTL) {
            /* A fixed one-half lookback makes input available before its
             * block renders; four CTL blocks follow audio time, not CPU time.
             * MIDI-to-output latency is two halves (~5.8 ms), independent of
             * synth load. Queued later events wait for their own block. */
            midi_render_time = t0 - (HALF_FRAMES - b) * DAC_TICKS;
            midi_render_timed = 1;
            audio_block(o + 2u * b, CTL, t0 + (HALF_FRAMES + b) * DAC_TICKS);   /* (and when it plays) */
        }
        midi_render_timed = 0;
        fm1_audio_ack_half();
        audio_halves++;
        uint32_t all = fm1_ticks() - t0, cpu_q8;
        cpu_q8 = app_audio_done(all);                   /* the app's overload handling and CPU meter */
        us = (all - t5_nested_ticks) / FM1_TICKS_PER_US; /* the render alone */
        if (us > audio_max_us)
            audio_max_us = us;
        if (fm1_audio_free_half() != half)
            melodee_dbg.late++;                         /* the DMA moved on while we rendered */
        melodee_dbg.halves++;
        melodee_dbg.last_us = us;
        if (us > melodee_dbg.max_us)
            melodee_dbg.max_us = us;
        melodee_dbg.cpu_q8 = cpu_q8;
    }
    uint32_t complete=fm1_ticks()-t0;
    if(p&FM1_AUDIO_HALF){
        audio_full_last_us=(complete+FM1_TICKS_PER_US-1u)/FM1_TICKS_PER_US;
        if(audio_full_last_us>audio_full_max_us)audio_full_max_us=audio_full_last_us;
        audio_deadline_misses+=complete>AUDIO_DEADLINE_TICKS;
        audio_target_exceeded+=complete>AUDIO_TARGET_TICKS;
    }
    AP_END(AP_HALF,half_start);
    melodee_dbg.in_audio = 0;
}
extern void isr_alnk0(void);

static void audio_init(void)                   /* codec and ALNK0 bring-up (fm1_audio.h) */
{
    uint32_t i;
    for (i = 0; i < 2u * HALF_WORDS; i++)
        abuf[i] = 0;
    fm1_audio_init(abuf, HALF_WORDS, isr_alnk0, 3);
}
