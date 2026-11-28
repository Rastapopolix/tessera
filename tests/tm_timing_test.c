/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's timing (B2, midi_out.c): a block's MIDI in its send order (the clock, the offs, Program Change, the
 * ons, the CCs last), a CC sent again keeping only its newest value (in the block, in the queue while it is busy, a
 * full queue); NUDGE later and earlier (the others and the clock wait), and at 0 nothing changes; CLOCK NOTES (RESET,
 * RUN, the clock, TRANSPOSE, MUTE, STOP); Song Position before START; the smoother clock in (midi_clock.c); LOOPBACK's
 * matching. Built as Tessera MIDI by tests/run_tests.sh */
#define MIDI_TICKS_PER_MS 1000u                   /* (microseconds: the smoother clock's and LOOPBACK's times) */
static unsigned int test_ticks;
#define MIDI_TIME_NOW() test_ticks
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>

#define LOG_MAX 16384u
static uint32_t lg[LOG_MAX], lt[LOG_MAX], ln, now_s;
static int32_t blk_out[2u * CTL];
static void drain(void)                           /* the USB side, after each half buffer: everything, timed */
{
    for (; mo_r != mo_w; mo_r++)
        if (ln < LOG_MAX) { lg[ln] = midi_out_q[mo_r % MQ]; lt[ln++] = now_s; }
}
static void halves(uint32_t n)                    /* audio.c: a half's blocks (mix.c mix_block), then the USB poll */
{
    while (n--) {
        for (uint32_t b = 0; b < HALF_FRAMES; b += CTL) { mix_block(blk_out, CTL); now_s += CTL; test_ticks += 726u; }
        drain();
    }
}
static uint32_t st(uint32_t i) { return lg[i] >> 8 & 0xFFu; }
static uint32_t d1(uint32_t i) { return lg[i] >> 16 & 0x7Fu; }
static uint32_t d2(uint32_t i) { return lg[i] >> 24; }
static int is_on(uint32_t i) { return (st(i) & 0xF0u) == 0x90u && d2(i); }
static int is_off(uint32_t i) { return (st(i) & 0xF0u) == 0x80u || ((st(i) & 0xF0u) == 0x90u && !d2(i)); }
static uint32_t first_on(uint32_t ch, uint32_t note)   /* the first on's time (~0u: none) */
{
    for (uint32_t i = 0; i < ln; i++) if (is_on(i) && (st(i) & 15u) == ch && d1(i) == note) return lt[i];
    return ~0u;
}
static uint32_t first_st(uint32_t s) { for (uint32_t i = 0; i < ln; i++) if (st(i) == s) return lt[i]; return ~0u; }
static uint32_t count_on(uint32_t ch, uint32_t note)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < ln; i++) n += is_on(i) && (st(i) & 15u) == ch && d1(i) == note;
    return n;
}
static int balanced(void)                         /* every on ended by an off after it */
{
    static uint16_t on[16][128];
    uint32_t c, k, n = 0;
    memset(on, 0, sizeof on);
    for (uint32_t i = 0; i < ln; i++) {
        if (is_on(i)) on[st(i) & 15u][d1(i)]++;
        else if (is_off(i) && on[st(i) & 15u][d1(i)]) on[st(i) & 15u][d1(i)]--;
    }
    for (c = 0; c < 16u; c++) for (k = 0; k < 128u; k++) n += on[c][k];
    return !n;
}

static void reset(void)
{
    ui_power_on();
    memset(&midi_clock, 0, sizeof midi_clock); midi_sync_active = 0;
    mi_r = mi_w = 0; mo_r = mo_w = 0; mo_blk = 0; usb.config = 1;
    song.g[G_ROUTE] = 0; song.g[G_BPM] = 120; settings_midi_out = MIDI_OUT_ALL; settings_clock_out = 0;
    memset(tessera.midi_ch, 0, sizeof tessera.midi_ch);
    memset(tessera.midi_tr, 0, sizeof tessera.midi_tr);
    for (uint32_t i = 0; i < NTRK; i++) {               /* each track: its own note on every 1/16, half a step long */
        memset(trk[i].step, 0, sizeof trk[i].step);
        trk[i].p[P_SLEN] = 8; trk[i].p[P_SGATE] = 64; trk[i].p[P_MNUDGE] = 0; trk[i].p[P_MCLKN] = 0; trk[i].p[P_MUTE] = 0;
        for (uint32_t s = 0; s < 8u; s++)
            trk[i].step[s] = (step_t){{(uint8_t)(60u + i)}, 1, ST_NOTE, 0, 0, 100};
    }
    halves(4); ln = 0; now_s = 0;
}
static void play(uint32_t n) { transport_req = 1; halves(n); }
static void stop(void) { transport_req = 2; halves(16); }

static int mfails;
static void mcheck(const char *what, int ok) { printf("%-74s %s\n", what, ok ? "ok" : "FAIL"); mfails += !ok; }
#define EV(s, a, b) ((0x0Fu & ((s) >> 4)) | (uint32_t)(s) << 8 | (uint32_t)(a) << 16 | (uint32_t)(b) << 24)

int main(void)
{
    char line[120];
    reset();

    /* 1: the send order, in one block */
    {
        static const uint32_t want[] = {EV(0xF8, 0, 0), EV(0x82, 64, 0), EV(0xC0, 5, 0), EV(0x91, 60, 100),
                                        EV(0x90, 62, 100), EV(0x80, 62, 0), EV(0xB0, 74, 20), EV(0xB0, 7, 99)};
        uint32_t ok = 1, i;
        midi_out_event(EV(0xB0, 74, 10));                /* (a CC first: it goes last, and once) */
        midi_out_event(EV(0x91, 60, 100));
        midi_out_event(EV(0x82, 64, 0));                 /* (an off on another channel: before the ons) */
        midi_out_event(EV(0xF8, 0, 0));                  /* (the clock: first) */
        midi_out_event(EV(0xB0, 74, 20));
        midi_out_event(EV(0xC0, 5, 0));                  /* (Program Change: after the offs, before the ons) */
        midi_out_event(EV(0x90, 62, 100));
        midi_out_event(EV(0x80, 62, 0));                 /* (a short note: its off stays after its on) */
        midi_out_event(EV(0xB0, 7, 99));
        mo_block_end();
        ok = mo_w - mo_r == sizeof want / sizeof want[0];
        for (i = 0; ok && i < sizeof want / sizeof want[0]; i++) ok = midi_out_q[(mo_r + i) % MQ] == want[i];
        mcheck("one block: clock, offs, Program Change, ons (a short note's off after it), CCs", ok);
        mcheck("  CC 74 sent twice in the block: once, the newer value", ok);
        /* 2: the queue busy (nothing out yet): the next block's CC 74 updates the one waiting */
        midi_out_event(EV(0xB0, 74, 30));
        midi_out_event(EV(0xB0, 64, 127));               /* (the pedal: never thinned) */
        midi_out_event(EV(0xB0, 64, 0));
        mo_block_end();
        ok = mo_w - mo_r == 10u && midi_out_q[(mo_r + 6u) % MQ] == EV(0xB0, 74, 30);
        mcheck("queue busy: a waiting CC 74 takes the newest value, no new event", ok);
        ok = midi_out_q[(mo_r + 8u) % MQ] == EV(0xB0, 64, 127) && midi_out_q[(mo_r + 9u) % MQ] == EV(0xB0, 64, 0);
        mcheck("  a switch CC (sustain 64) keeps every value, in order", ok);
        /* 3: the queue full: a CC that would be dropped updates its waiting value */
        while (mo_w - mo_r < MQ) midi_out_event(EV(0x93, 10u + (mo_w & 63u), 100));
        midi_out_event(EV(0xB0, 7, 33));
        ok = midi_out_q[(mo_r + 7u) % MQ] == EV(0xB0, 7, 33) && mo_w - mo_r == MQ;
        mcheck("queue full: a CC 7 sent again updates the waiting one", ok);
        mo_r = mo_w; mo_blk = mo_w;
    }

    /* 4: eight tracks of notes, a slow device: in the order, every on still has its off */
    reset();
    play(200);
    stop();
    mcheck("8 tracks played and stopped: every on has its off", ln > 100u && balanced());

    /* 5: NUDGE */
    {
        uint32_t a, b, c;
        reset(); play(40); stop();
        a = first_on(0, 60); b = first_on(1, 61);
        mcheck("NUDGE 0: the tracks' first notes together, at PLAY", a != ~0u && a == b && a <= 2u * HALF_FRAMES);
        reset(); trk[1].p[P_MNUDGE] = 10; play(40); stop();
        b = first_on(1, 61); c = first_on(0, 60);
        snprintf(line, sizeof line, "NUDGE +10 ms: that track 10 ms late (%u samples), the other as it was", (unsigned)(b - c));
        mcheck(line, b != ~0u && c == a && b - c + HALF_FRAMES >= 441u && b - c <= 441u + HALF_FRAMES);
        mcheck("  every on has its off", balanced());
        reset(); trk[0].p[P_MNUDGE] = -10; settings_clock_out = 1; play(40); stop();
        b = first_on(1, 61); c = first_on(0, 60);
        snprintf(line, sizeof line, "NUDGE -10 ms: that track first, the other 10 ms after (%u samples)", (unsigned)(b - c));
        mcheck(line, c != ~0u && b - c + HALF_FRAMES >= 441u && b - c <= 441u + HALF_FRAMES);
        mcheck("  the clock (START) waits with the others", first_st(0xFA) == b || (first_st(0xFA) >= b - HALF_FRAMES &&
                                                                                  first_st(0xFA) <= b));
        mcheck("  every on has its off", balanced());
        reset(); trk[2].p[P_MNUDGE] = -20; tessera.midi_ch[2] = TESS_MIDI_OFF; settings_clock_out = 1; play(40); stop();
        mcheck("NUDGE on a track whose MIDI OUT is OFF: nothing waits", first_on(0, 60) == a && first_st(0xFA) <= a);
    }

    /* 6: Song Position before START */
    {
        uint32_t i, sp = ~0u, fa = ~0u;
        reset(); settings_clock_out = 1; play(8); stop();
        for (i = 0; i < ln; i++) {
            if (st(i) == 0xF2u && sp == ~0u) sp = i;
            if (st(i) == 0xFAu && fa == ~0u) fa = i;
        }
        mcheck("CLOCK OUT: Song Position 0 (a three-byte message), then START",
               sp != ~0u && fa == sp + 1u && (lg[sp] & 0xFFu) == 0x03u && !d1(sp) && !d2(sp));
    }

    /* 7: CLOCK NOTES */
    {
        uint32_t i, beat = beat_samples(), run_off = 0, reset_i = ~0u, run_i = ~0u, clk_i = ~0u;
        reset();
        trk[3].p[P_MCLKN] = TMC_16;
        play((2u * beat + HALF_FRAMES / 2u) / HALF_FRAMES);
        mcheck("CLOCK 1/16: two beats, eight or nine clock notes (C2 on the track's channel)",
               count_on(3, 36) >= 8u && count_on(3, 36) <= 9u);
        for (i = 0; i < ln; i++) {
            if (is_on(i) && (st(i) & 15u) == 3u && d1(i) == 38u && reset_i == ~0u) reset_i = i;
            if (is_on(i) && (st(i) & 15u) == 3u && d1(i) == 37u && run_i == ~0u) run_i = i;
            if (is_on(i) && (st(i) & 15u) == 3u && d1(i) == 36u && clk_i == ~0u) clk_i = i;
        }
        mcheck("  at PLAY: RESET (D2), then RUN (C#2), then the first clock", reset_i < run_i && run_i < clk_i &&
                                                                              clk_i != ~0u && lt[clk_i] == lt[reset_i]);
        mcheck("  RUN held while playing (once)", count_on(3, 37) == 1u);
        stop();
        for (i = 0; i < ln; i++) run_off += is_off(i) && (st(i) & 15u) == 3u && d1(i) == 37u;
        mcheck("  STOP: RUN ends, every clock note ended", run_off == 1u && balanced());
        reset();
        trk[3].p[P_MCLKN] = TMC_4; tessera.midi_tr[3] = 12;
        play((4u * beat) / HALF_FRAMES);
        mcheck("CLOCK 1/4, TRANSPOSE +12: C3 each beat (four or five)", count_on(3, 48) >= 4u && count_on(3, 48) <= 5u &&
                                                                        !count_on(3, 36));
        trk[3].p[P_MUTE] = 1;
        ln = 0;
        halves((2u * beat) / HALF_FRAMES);
        mcheck("  MUTE: no clock notes, RUN stays", !count_on(3, 48));
        trk[3].p[P_MUTE] = 0;
        stop();
        mcheck("  every note ends", balanced());
        reset();
        play((2u * beat) / HALF_FRAMES); stop();
        mcheck("CLOCK OFF: no clock notes", !count_on(3, 36) && !count_on(3, 37) && !count_on(3, 38));
    }

    /* 8: the smoother clock in: pulses at 120 BPM, each up to 1.5 ms early or late */
    {
        uint32_t i, iv = 20833u, raw = 0, sm = 0, worst = 0, c = 1, x = 0x1234567u;
        memset(&midi_clock, 0, sizeof midi_clock);
        song.g[G_PPQN] = 0;
        for (i = 1; i <= 400u; i++) {
            int32_t j, e;
            x ^= x << 13; x ^= x >> 17; x ^= x << 5;
            j = (int32_t)(x % 3001u) - 1500;
            uint32_t t = 1000000u + i * iv + (uint32_t)j;
            midi_clock_pulse(t / 1000u, t, (uint16_t)c++);
            if (i < 100u) continue;                      /* (the tempo settles) */
            e = (int32_t)(midi_clock.smooth_time - (1000000u + i * iv));
            sm += (uint32_t)(e < 0 ? -e : e);
            raw += (uint32_t)(j < 0 ? -j : j);
            if ((uint32_t)(e < 0 ? -e : e) > worst) worst = (uint32_t)(e < 0 ? -e : e);
        }
        snprintf(line, sizeof line, "smoother clock in: pulse jitter %u us on average, the steps' %u (at most %u)",
                 (unsigned)(raw / 301u), (unsigned)(sm / 301u), (unsigned)worst);
        mcheck(line, sm * 2u < raw && worst < 1500u);
    }

    /* 9: LOOPBACK: what goes out, timed back */
    {
        reset();
        fm1_ms = 5000; lb.seen = fm1_ms;
        test_ticks = 100000u;
        midi_out_event(EV(0x92, 70, 90));
        midi_out_event(EV(0xF8, 0, 0));
        test_ticks = 100000u + 4200u;
        mcheck("LOOPBACK open: a note back is taken", lb_rx(EV(0x92, 70, 90), test_ticks));
        lb_rx(EV(0xF8, 0, 0), 100000u + 3100u);
        mcheck("  its latency (4.2 ms), the clock's (3.1 ms)", lb.n[0] == 1u && lb.sum[0] == 4200u && lb.n[1] == 1u &&
                                                               lb.sum[1] == 3100u);
        fm1_ms += 2000u;
        mcheck("LOOPBACK closed: MIDI in plays again", !lb_rx(EV(0x92, 70, 90), test_ticks));
    }

    if (mfails) { printf("tm_timing_test FAILED\n"); return 1; }
    printf("tm_timing_test passed\n");
    return 0;
}
