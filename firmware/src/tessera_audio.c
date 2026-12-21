/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Tessera's part of the audio interrupt (audio.c, the platform's): what renders a block, what the USB capture
 * takes, the click, shedding a voice under overload, and the CPU meter. Called from fm1_alnk0_irq, so not built
 * for size (tools/size_fns.py leaves this file out) and its hooks inlined there. Included just before audio.c;
 * melodee_dbg and t5_nested_ticks are audio.c's (only used in macros expanded later). Another app on the platform
 * defines the same app_audio_* hooks. */

#define CPU_AVG (4096u / HALF_FRAMES)   /* halves the load meter averages: ~93 ms whatever the half */
static uint32_t audio_cpu_rem;                         /* keep the fractional IIR step: no low-load bias */

/* Overload: one half above 92 %, or two halves in a row above 80 % (the render plus TIMER5 nested in it), fade one
 * voice over the next block, and one more each half while it lasts. Two dense FM6 tracks jump from under 80 % to past
 * the deadline in a half or two; waiting for two halves over 85 % let the next one miss (a late half: a crackle).
 * Keep each part's lowest POLY note and MONO / LEGATO / UNISON lead, as the shared budget does. */
static volatile uint8_t shed_req;
static uint8_t shed_over;                              /* bit k: the half k halves ago was over 80 % */
#define SHED_PCT(n) ((HALF_FRAMES * 1000000u / FS) * (n) / 100u * FM1_TICKS_PER_US)
#define SHED_TICKS SHED_PCT(80u)                       /* two in a row: shed */
#define SHED_NOW_TICKS SHED_PCT(92u)                   /* one alone: shed (the next is likely late) */
static uint32_t shed_count;
#if MELODEE_AUDIO_BENCH
static uint32_t audio_bench_shed_requests;
#endif
static uint32_t shed_part[NPART];
#define OVL_SHEDS() shed_count                          /* (ui.c MENU > OVERLOAD: the header's dots blink) */
#define OVL_LATE() melodee_dbg.late                     /* (.. and blink twice: the DMA moved on, a crackle) */

/* end of a half: all = its ticks, TIMER5 nested in it included. The deadline sees both; shed after one half near
 * it or 2 loaded halves in a row (out of line: keeps the ISR's render loops as they were) */
static __attribute__((noinline)) void shed_check(uint32_t all)
{
    shed_over = (uint8_t)(shed_over << 1 | (all > SHED_TICKS));
    if ((shed_over & 3u) == 3u || all > SHED_NOW_TICKS)
        shed_req = 1;
    voice_ceiling_early(all / SHED_PCT(1u));            /* the early ceiling: before a shed (voice.c) */
    voice_ceiling_tick(song.cpu_q8);                    /* the load ceiling recovers (voice.c) */
}

static void shed_voice(void)
{
    uint32_t p, i;
    voice_t *best = 0;
    int32_t best_lv = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && !v->gate && v->stage != 4u) {
                int32_t lv = voice_level(&trk[p], v);
                if (!best || lv < best_lv)
                    best = v, best_lv = lv;
            }
        }
    if (best) {
        voice_kill(best);
        shed_count++;
        shed_part[((uintptr_t)best - (uintptr_t)trk) / sizeof(track_t)]++;
        return;
    }
    for (p = 0; p < NPART; p++) {
        const track_t *t = &trk[p];
        uint32_t mode = trk_vmode(t), low = mode == V_POLY ? lowest_held(t) : 0u;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && v->gate && v->stage != 4u &&
                ((mode == V_POLY && i != low) || (mode != V_POLY && i > 0u))) {
                if (!best || v->age < best->age)
                    best = v;
            }
        }
    }
    if (best) {
        voice_kill(best);
        shed_count++;
        shed_part[((uintptr_t)best - (uintptr_t)trk) / sizeof(track_t)]++;
    }
}

/* the start of a half: a shed asked for by the last one */
static void app_audio_half(void)
{
    if (shed_req) {
        shed_req = 0;
#if MELODEE_AUDIO_BENCH
        if(audio_bench_active())audio_bench_shed_requests++;
        else
#endif
        {
            shed_voice();
            voice_ceiling_drop();           /* no more voices than this half could carry */
        }
    }
}

/* a block: n frames into out (Q15 stereo); t_out, when it plays (TIMER4 ticks) */
static void app_audio_block(int32_t *out, uint32_t n, uint32_t t_out)
{
    (void)t_out;
#ifdef FM1_INPUT_LAT
    kb_out_tick = t_out;                    /* when this block plays (seq.c kb_lat) */
#endif
    mix_block(out, n);
}

#if MELODEE_USB_AUDIO
/* what USB capture sends: the stems (0: the stereo mix, both before MASTER), and USB VOLUME (Q12) */
static const int32_t *app_audio_stems(void) { return track_capture_on || master_capture_on ? track_capture : 0; }
static uint32_t app_audio_usb_q12(void) { return (settings_usb_volume > 100u ? 100u : settings_usb_volume) * 4096u / 100u; }
#endif

/* after USB capture, before the output: the click (not on the computer's copy) */
static void app_audio_post(int32_t *out, uint32_t n)
{
    click_render(out, n);
}

/* the end of a half, all its ticks (TIMER5 nested in it included): shedding, then the CPU meter; its load (Q8) */
static uint32_t app_audio_done(uint32_t all)
{
    shed_check(all);
    {
        /* The meter counts the whole half, TIMER5's nested USB/MIDI service included, as shedding and the
         * deadline do (#586: it read 55 % while halves ran past 100 %); the peak holds this half's load and
         * falls 1/256 of full scale a half (full to zero in about 0.7 s), so a spike a 93 ms average hides still shows */
        uint32_t now = all / FM1_TICKS_PER_US * 256u / (HALF_FRAMES * 1000000u / FS);
        uint32_t load = song.cpu_q8 * (CPU_AVG - 1u) + now + audio_cpu_rem;
        song.cpu_q8 = load / CPU_AVG;
        audio_cpu_rem = load % CPU_AVG;
        song.cpu_peak_q8 = now > song.cpu_peak_q8 ? now : song.cpu_peak_q8 - (song.cpu_peak_q8 + 255u) / 256u;
    }
    return song.cpu_q8;
}
