/* SPDX-License-Identifier: GPL-3.0-only */
/* Tessera MIDI's BIG SCREEN (firmware/src/screen_mirror.c, pfkellogg's FM-1 Big Screen protocol, issue #1286): nothing
 * without a hello; after one the whole screen and the name go out as well-formed SysEx, and the app's copy of the
 * screen ends up the same as the FM-1's, rows lost to a full buffer included; a row never goes in while a note waits
 * or the SysEx queue is nearly full, a note never waits more than one USB packet behind the rows, and none is lost;
 * 3 s without a hello and it stops. usb.c's ep1_tx is played here by usb_packet (a USB packet each 0.5 ms, as
 * usb_poll at 2 kHz). Built as Tessera MIDI with TESS_BIG_SCREEN by tests/run_tests.sh */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"
#include <stdio.h>
static int bfails;
static void bcheck(const char *what, int ok) { printf("%-74s %s\n", what, ok ? "ok" : "FAIL"); bfails += !ok; }

/* the app's side: SysEx put back together, the rows painted on its own screen */
static uint16_t app_screen[240 * 240];
static uint8_t app_msg[512];
static uint32_t app_n, app_rows, app_names, app_bad, app_long, app_other;
static char app_name[64];
static uint32_t tick, notes_in, notes_out, note_wait_max, note_at[256];
static uint32_t note_seq_in, note_seq_out;

static void app_message(const uint8_t *m, uint32_t n)
{
    uint32_t i, k, x, y;
    if (n < 6u || m[1] != 0x7Du || m[2] != 'F' || m[3] != 'S') {
        app_other++;                                    /* (someone else's SysEx) */
        return;
    }
    for (i = 1; i + 1u < n; i++)
        if (m[i] & 0x80u)
            app_bad++;
    if (n > 46u)
        app_long++;
    if (m[4] == 2u) {
        for (i = 5, k = 0; i + 1u < n && k + 1u < sizeof app_name; i++)
            app_name[k++] = (char)m[i];
        app_name[k] = 0;
        app_names++;
        return;
    }
    if (m[4] != 1u || n < 14u || (n - 10u) % 4u) {
        app_bad++;
        return;
    }
    y = m[5] | m[6] << 7;
    x = m[7] | m[8] << 7;
    if (y >= 240u || x >= 240u) {
        app_bad++;
        return;
    }
    for (i = 9; i + 1u < n; i += 4u) {
        uint32_t run = m[i], c = m[i + 1] | m[i + 2] << 7 | (uint32_t)m[i + 3] << 14;
        if (!run || x + run > 240u || c > 0xFFFFu) {
            app_bad++;
            return;
        }
        while (run--)
            app_screen[y * 240u + x++] = (uint16_t)c;
    }
    app_rows++;
}
static void app_byte(uint8_t b)
{
    if (b == 0xF0u)
        app_n = 0;
    if (app_n < sizeof app_msg)
        app_msg[app_n++] = b;
    if (b == 0xF7u)
        app_message(app_msg, app_n);
}

/* usb.c ep1_tx: one USB packet of up to 16 event packets, the SysEx first, notes only with no SysEx unfinished */
static void usb_packet(void)
{
    uint32_t n = 0;
    tick++;
    while (so_r != so_w && n < 16u) {
        uint32_t p = sx_out_q[so_r++ % SXQ], cin = p & 15u, i;
        uint32_t k = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        for (i = 0; i < k; i++)
            app_byte((uint8_t)(p >> (8u * (i + 1u))));
        n++;
    }
    while (!sx_busy && so_r == so_w && mo_r != mo_w && n < 16u) {
        uint32_t p = midi_out_q[mo_r++ % MQ];
        if ((p >> 8 & 0xF0u) == 0x90u) {
            uint32_t w = tick - note_at[note_seq_out++ % 256u];
            if (w > note_wait_max)
                note_wait_max = w;
            notes_out++;
        }
        n++;
    }
}
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void) { usb_packet(); fm1_ms++; }

static void note(uint32_t key)                          /* a track's note on, as the audio interrupt sends it */
{
    note_at[note_seq_in++ % 256u] = tick + 1u;          /* (the next USB packet is the soonest it can go) */
    midi_out_event(0x09u | 0x90u << 8 | key << 16 | 100u << 24);
    notes_in++;
}
static void hello(uint32_t k)                           /* F0 7D 'F' 'S' k F7 from the app, through usb.c */
{
    static const uint8_t h[4] = {0xF0, 0x7D, 'F', 'S'};
    uint32_t i;
    for (i = 0; i < 4u; i++)
        sysex_byte(h[i]);
    sysex_byte((uint8_t)k);
    sysex_byte(0xF7);
}
/* about ms of the FM-1: a UI frame each 16 ms, the main loop's bs_service and a USB packet each 0.5 ms, a hello each
 * second (watching), notes now and then (notes) */
static void run(uint32_t ms, int watching, int notes)
{
    static uint32_t hello_at;
    uint32_t t, k;
    for (t = 0; t < ms; t += 16u) {
        if (watching && fm1_ms - hello_at >= 1000u) {
            hello_at = fm1_ms;
            hello(0);
        }
        frame();
        bs_service(fm1_ms);
        for (k = 0; k < 32u; k++) {
            if (notes && (k == 3u || (k == 17u && (t / 16u) % 3u == 0u)))
                note(36u + (t / 16u + k) % 48u);
            usb_packet();
            bs_service(fm1_ms);
        }
    }
}
static int app_same_quiet(void)
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++)
        if (app_screen[i] != swap16(host_screen[i]))
            return 0;
    return 1;
}
static int app_same(void)
{
    uint32_t i, diff = 0;
    for (i = 0; i < 240u * 240u; i++)
        diff += app_screen[i] != swap16(host_screen[i]);
    if (diff)
        printf("  (%u pixels differ)\n", diff);
    return !diff;
}

int main(void)
{
    uint32_t w0, rows0, i;
    ui_power_on();
    usb.config = 1;
    for (i = 0; i < 240u * 240u; i++)
        app_screen[i] = 0x1234u;                        /* (never a colour of the UI: a pixel never sent shows) */
    frame();

    w0 = so_w;
    run(2000u, 0, 0);
    bcheck("no hello: nothing queued, nothing sent", so_w == w0 && bs.len == 0 && !bs.live);

    hello(0);
    bs_service(fm1_ms);
    bcheck("a hello: watching, the whole screen asked for", bs.live && ui.force);
    {
        uint32_t t0 = fm1_ms, redraws = 0, was = 0, ms = 0;
        while (fm1_ms - t0 < 4000u) {
            run(16u, 1, 0);
            redraws += bs.forced && !was;
            was = bs.forced;
            if (!ms && app_same_quiet())
                ms = fm1_ms - t0;
        }
        printf("  (%u row messages, %u names; the whole screen in the app after %u ms, %u redraws)\n", app_rows, app_names,
               ms, redraws);
    }
    bcheck("  the name: TESSERA MIDI (no project name)", app_names >= 1u && !strcmp(app_name, "TESSERA MIDI"));
    bcheck("  every message well formed (F0 7D 'F' 'S', 7-bit, runs inside the row)", app_bad == 0 && app_other == 0);
    bcheck("  every message one USB packet at most (46 bytes)", app_long == 0);
    bcheck("  the app's screen: the FM-1's, every pixel", app_same());
    bcheck("  nothing left waiting", bs.len == 0 && !bs.lost && !bs.forced);

    /* a page change: only what changed goes, and the app follows */
    rows0 = app_rows;
    press(B_HOME);
    {
        uint32_t t0 = fm1_ms;
        do run(16u, 1, 0); while (!app_same_quiet() && fm1_ms - t0 < 3000u);
        printf("  (a page change in the app after %u ms)\n", fm1_ms - t0);
    }
    bcheck("a page change: rows sent, the app's screen the FM-1's within 3 s", app_rows > rows0 && app_same());

    /* the name follows the project's */
    str_cpy(proj_name, "MYSONG", sizeof proj_name);
    run(300u, 1, 0);
    bcheck("the project named MYSONG: the name follows", !strcmp(app_name, "MYSONG"));
    proj_name[0] = 0;
    run(300u, 1, 0);

    /* the SysEx queue nearly full (another sender's long message): no row goes in, it waits; then it flows */
    {
        static uint8_t big[184];
        uint32_t before;
        big[0] = 0xF0; big[1] = 0x7D; big[2] = 0x01;
        big[183] = 0xF7;
        ui.force = 1;
        gfx_forget();
        frame();                                      /* the whole screen again: rows waiting in bs.buf */
        while (so_r != so_w)
            usb_packet();
        ota_wire_send(big, sizeof big);                 /* 62 of SXQ's 64 packets */
        before = so_w;
        bs_service(fm1_ms);
        bcheck("the SysEx queue nearly full: no row queued", so_w == before && bs.len > 0);
        so_r = so_w - 8u;                               /* (most of it sent: 8 packets of the other's left) */
        before = so_w;
        bs_service(fm1_ms);
        bcheck("  half of one USB packet left in it: no row queued yet (16 at most ahead)", so_w == before);
        app_n = 0;
        so_r = so_w;
        bs_service(fm1_ms);
        bcheck("  the queue empty: a row goes in", so_w > before && so_w - so_r <= 16u);
        while (so_r != so_w)
            usb_packet();
        mo_w = mo_r;
        note(60);
        before = so_w;
        bs_service(fm1_ms);
        bcheck("a note waiting: no row goes in ahead of it", so_w == before);
        usb_packet();
        bcheck("  the note went first", notes_out == notes_in && mo_r == mo_w);
        run(2000u, 1, 0);
        bcheck("  then the rest: the app's screen the FM-1's", app_same());
    }

    /* notes on all 8 tracks while the screen goes out, the whole screen redrawn now and then */
    notes_in = notes_out = note_wait_max = 0;
    note_seq_in = note_seq_out = 0;
    for (i = 0; i < 6u; i++) {
        hello(1);                                       /* the whole screen again, as a new viewer asks */
        run(600u, 1, 1);
        press(i & 1u ? B_HOME : B_SEQ);
    }
    run(1500u, 1, 1);
    printf("  (%u notes, the longest wait %u USB packets)\n", notes_in, note_wait_max);
    bcheck("notes while mirroring: none lost", notes_in > 100u && notes_out == notes_in);
    bcheck("  none waits more than one USB packet behind the rows", note_wait_max <= 1u);
    bcheck("  the app's screen the FM-1's", app_same());

    /* the app goes away: 3 s without a hello, nothing more */
    run(3200u, 0, 0);
    w0 = so_w;
    ui.force = 1;
    run(1000u, 0, 0);
    bcheck("3 s without a hello: stopped, nothing queued", !bs.live && so_w == w0 && bs.len == 0);

    /* rows are never queued with USB gone */
    hello(0);
    usb.config = 0;
    bs_service(fm1_ms);
    w0 = so_w;
    run(500u, 0, 0);
    bcheck("USB gone: nothing queued", so_w == w0);

    printf("%s\n", bfails ? "Tessera MIDI BIG SCREEN: FAIL" : "Tessera MIDI BIG SCREEN: OK");
    return bfails != 0;
}
