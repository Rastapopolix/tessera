/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Patrick F. Kellogg
 * Portions Copyright (c) 2026 Theo Dainis (melodee-tess): folded into Tessera MIDI */
/* BIG SCREEN (issue #1286): the FM-1's screen, big on a computer or tablet, in pfkellogg's FM-1 Big Screen app
 * (github.com/pfkellogg/fm1-mirror). From his Melodee 1.6.1 build (github.com/pfkellogg/fm1-big-screen-builds,
 * fw/melodee-1.6.1-bigscreen-squeezed.patch: screen_mirror.c, the protocol, and fm1bs_mirror.c, the glue), in one
 * file. Tessera MIDI only (TESS_BIG_SCREEN, melodee.c): the Synth has no flash for it. His Big Knobs, Key Lights and
 * remote presses (fm1bs_panel.c) are left out: Tessera has PANEL (editor.c, 75) and SIM CONTROL (panel.c) for those.
 * Messages, all SysEx over USB:
 *   in:  F0 7D 'F' 'S' 00 F7   an app is watching (about once a second; 3 s without one and it stops)
 *                       01     the same, and send the whole screen again; 02: only the name, no screen
 *   out: F0 7D 'F' 'S' 01 row_lo row_hi col_lo col_hi {count c0-6 c7-13 c14-15}... F7   a row's pixels from col on,
 *        RGB565 in runs; at most BS_RUNS runs, so a message is one USB packet
 *        F0 7D 'F' 'S' 02 name... F7   the project's name (TESSERA MIDI with none): after each hello, when it changes
 * The notes come first. lcd.c hands bs_lcd every rectangle it sends to the panel; its rows wait in bs.buf (the pool)
 * and go into usb.c's SysEx queue only while no note waits (midi_out_q empty) and the queue then holds at most one
 * USB packet (BS_AHEAD), so a note queued behind a row waits one packet at most (usb_poll's 2 kHz: 0.5 ms). Nothing
 * waits for room: with bs.buf full a row is dropped, and once there is room the screen is drawn again (ui.force and
 * gfx_forget) from the first row lost, at most every BS_RETRY_MS. (A row above it that changes in that very frame
 * reaches the app the next time it is drawn.) With nobody watching it does nothing. */
#if TESS_BIG_SCREEN
#define BS_BUF 6144u                  /* bytes of rows waiting */
#define BS_RUNS 9u                    /* runs a message: 10 + 4 x 9 = 46 bytes, 16 USB-MIDI packets, one USB packet */
#define BS_MSG (10u + 4u * BS_RUNS)
#define BS_AHEAD 16u                  /* usb.c's SysEx queue holds at most this many packets once a row is in */
#define BS_TIMEOUT 3000u              /* ms after the last hello: stop */
#define BS_RETRY_MS 250u              /* rows lost: the screen again at most this often */

/* all of it in the pool, zeroed at boot (TM_POOL): .bss and what lies after it stay where they were */
static struct {
    uint8_t buf[BS_BUF];              /* rows waiting, each message with its length in front */
    uint32_t len, sent;               /* bytes in buf; of them sent */
    uint32_t heard, name_heard, named_at, redraw_at;
    volatile uint8_t hello;           /* usb.c sysex_byte (USB interrupt): 1 watching, 2 the whole screen, 4 a name */
    uint8_t live, name_live, name_due;
    uint8_t lost;                     /* the first row dropped + 1 (0: none) */
    uint8_t from, forced;             /* a redraw after a loss: rows above from the app already has */
    char name_last[PROJ_NAME_LEN + 1u];
} bs TM_POOL;

static void bs_hello_in(uint32_t k)   /* (usb.c sysex_byte: F0 7D 'F' 'S' k F7) */
{
    if (k <= 2u)
        bs.hello |= (uint8_t)(k == 0u ? 5u : k == 1u ? 7u : 4u);   /* (any hello asks for the name) */
}

/* one message to usb.c's SysEx queue: -2 not now (a note waits, or rows enough ahead of the next note); never waits */
static int bs_send(const uint8_t *m, uint32_t n)
{
    if (!usb.config || usb.suspended)
        return -1;
    if (mo_w != mo_r || so_w - so_r + (n + 2u) / 3u > BS_AHEAD)
        return -2;
    return ota_wire_send(m, n) ? -1 : 0;
}

static void bs_out(void)              /* what waits, as far as the queue lets it */
{
    uint32_t i, n;
    while (bs.live && bs.sent < bs.len) {
        int r = bs_send(bs.buf + bs.sent + 1u, bs.buf[bs.sent]);
        if (r == -2)
            break;
        if (r) {                       /* USB gone: stop until the next hello */
            bs.live = 0;
            break;
        }
        bs.sent += 1u + bs.buf[bs.sent];
    }
    if (!bs.live || bs.sent >= bs.len) {
        bs.len = bs.sent = 0;
    } else if (bs.sent >= BS_BUF / 4u) {   /* the rest to the front, now and then (not every message: 6 KB moves) */
        n = bs.len - bs.sent;
        for (i = 0; i < n; i++)
            bs.buf[i] = bs.buf[bs.sent + i];
        bs.len = n;
        bs.sent = 0;
    }
}

/* row y from x, w pixels: px in the panel's byte order, or NULL and all colour c (RGB565). 0: no room, nothing kept */
static int bs_row(uint32_t x, uint32_t y, uint32_t w, const uint16_t *px, uint32_t c)
{
    uint32_t i = 0, before = bs.len;
    while (i < w) {
        uint8_t *o = bs.buf + bs.len;
        uint32_t k = 10u, cx = x + i;
        if (bs.len + 1u + BS_MSG > BS_BUF) {
            bs.len = before;
            return 0;
        }
        o[1] = 0xF0; o[2] = 0x7D; o[3] = 'F'; o[4] = 'S'; o[5] = 1;
        o[6] = (uint8_t)(y & 127u); o[7] = (uint8_t)(y >> 7);
        o[8] = (uint8_t)(cx & 127u); o[9] = (uint8_t)(cx >> 7);
        for (; i < w && k < BS_MSG - 1u; k += 4u) {
            uint32_t run = 1, v = c;
            if (px) {
                v = (uint16_t)(px[i] >> 8 | px[i] << 8);
                while (i + run < w && run < 127u && px[i + run] == px[i])
                    run++;
            } else {
                run = w - i < 127u ? w - i : 127u;
            }
            o[k] = (uint8_t)run;
            o[k + 1] = (uint8_t)(v & 127u);
            o[k + 2] = (uint8_t)(v >> 7 & 127u);
            o[k + 3] = (uint8_t)(v >> 14);
            i += run;
        }
        o[k] = 0xF7;
        o[0] = (uint8_t)k;             /* the message: o[1] .. o[k] */
        bs.len += 1u + k;
    }
    return 1;
}

/* lcd.c: a rectangle on its way to the panel (px w wide, the panel's byte order; or NULL, a fill of c) */
static __attribute__((noinline)) void bs_lcd(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px, uint16_t c)
{
    uint32_t r, stride = w;
    if (!bs.live || !w || x >= 240u || y >= 240u)
        return;
    if (x + w > 240u)
        w = 240u - x;
    if (y + h > 240u)
        h = 240u - y;
    for (r = 0; r < h; r++) {
        if (bs.forced && y + r < bs.from)
            continue;                  /* a redraw after a loss: the app has these */
        if (!bs_row(x, y + r, w, px ? px + r * stride : 0, c) && (!bs.lost || y + r < bs.lost - 1u))
            bs.lost = (uint8_t)(y + r + 1u);
        bs_out();
    }
}

static void bs_name(void)             /* the project's name, when it changes and after each hello */
{
    uint8_t m[6 + PROJ_NAME_LEN];
    const char *s = proj_name[0] ? proj_name : "TESSERA MIDI";
    uint32_t i, n = 5;
    if (!str_eq(s, bs.name_last)) {
        str_cpy(bs.name_last, s, sizeof bs.name_last);
        bs.name_due = 1;
    }
    if (!bs.name_due)
        return;
    m[0] = 0xF0; m[1] = 0x7D; m[2] = 'F'; m[3] = 'S'; m[4] = 2;
    for (i = 0; bs.name_last[i]; i++)
        m[n++] = (uint8_t)bs.name_last[i] & 127u;
    m[n++] = 0xF7;
    if (!bs_send(m, n))
        bs.name_due = 0;               /* not now: again in 100 ms */
}

/* main loop: the hellos, what waits, the name; rows lost (or a new viewer): the screen again */
static void bs_service(uint32_t now)
{
    uint32_t h = bs.hello;
    if (h) {
        bs.hello = 0;                  /* (a hello landing in between is lost: the next comes within a second) */
        bs.name_heard = now;
        bs.name_live = bs.name_due = 1;
        if (h & 1u) {
            if (!bs.live || (h & 2u)) {
                bs.lost = 1;           /* from row 0, at once */
                bs.redraw_at = now - BS_RETRY_MS;
            }
            bs.heard = now;
            bs.live = 1;
        }
    }
    if (bs.live && now - bs.heard >= BS_TIMEOUT)
        bs.live = 0;
    if (bs.name_live && now - bs.name_heard >= BS_TIMEOUT)
        bs.name_live = 0;
    bs_out();
    if (!bs.live) {
        bs.lost = bs.forced = 0;
    } else if (bs.forced && !ui.force) {
        bs.forced = 0;                 /* (ui_draw drew it) */
    } else if (bs.lost && !bs.forced && bs.len <= BS_BUF / 2u && now - bs.redraw_at >= BS_RETRY_MS) {
        bs.from = (uint8_t)(bs.lost - 1u);
        bs.lost = 0;
        bs.forced = 1;
        bs.redraw_at = now;
        ui.force = 1;
        gfx_forget();                  /* (gfx.c would send only what changed on the panel) */
    }
    if (bs.name_live && now - bs.named_at >= 100u) {
        bs.named_at = now;
        bs_name();
    }
}
#endif
