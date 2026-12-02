/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* A grid (Tessera MIDI): the FM-1, as the USB host, takes a 16x8 grid that speaks monome's serial protocol ("mext":
 * a monome grid, or an OXI One in its grid mode, which names itself "monome") in usb_host.c's serial slot, beside
 * crow. The protocol as libmonome writes it (monome/libmonome, src/proto/mext.c; no code of it used here): the grid
 * says 0x21 x y at a key's press, 0x20 x y at its release; an LED row is 0x1B x y and 8 levels (0..15), two to a
 * byte, the first in the high nibble.
 *
 * The drum lanes (the only layout so far): row y is lane y + 1, column x step x of the page; a press toggles the
 * lane's hit at that step (as a white key on the DRUM grid: grid_hit, ui.c), past the track's LEN nothing. Which
 * track: the selected one when it is a drum track, else the first drum track (none: the grid dark). Which page: the
 * panel's (ui.bank) on the selected track, else the page the track is playing. A hit is lit (an accented one
 * brighter), the playing step's column dim, a hit there bright. Nothing is saved: no project or settings change.
 *
 * Contexts: TIMER5 (usb_host.c) takes the LED messages (grid_take) and hands the grid's bytes in (grid_in: key
 * presses into a small queue); grid_task (main loop) plays the presses and sends the rows that changed, at most
 * every 10 ms. Each queue has one writer and one reader */
#if TESSERA_MIDI_ONLY
#if !(MELODEE_USB_HOST && UH_CDC)
static uint8_t uh_grid;                                 /* (no USB host here: the tests set it) */
#endif
#define GD_Q 128u                                       /* LED messages, bytes (a power of two) */
#define GD_K 16u                                        /* key presses (a power of two) */
#define GD_ROW 7u                                       /* a row of 8 levels: 0x1B x y, 4 bytes */
#define GD_EVERY 10u                                    /* ms between two looks */
#define GD_NONE 16u                                     /* a level the grid may not have (sent again) */
static uint8_t gd_q[GD_Q] TM_POOL;
static volatile uint32_t gd_qw, gd_qr;
static uint8_t gd_k[GD_K] TM_POOL;                      /* x | y << 4 of a press */
static volatile uint32_t gd_kw, gd_kr;
static struct {
    uint8_t in[3], inn;                                 /* a message coming in: its bytes so far */
    uint8_t skip;                                       /* bytes still to come of a message that is not a key */
    uint8_t shown[8][16];                               /* the level each LED has (GD_NONE: not known) */
    uint32_t ms;
} gd TM_POOL;

/* --------------------------------------------- TIMER5: out and in --- */
static int grid_wants(void) { return gd_qw != gd_qr; }
static uint32_t grid_take(uint8_t *b, uint32_t max)     /* whole rows, as many as fit in max */
{
    uint32_t n = 0, r = gd_qr, w = gd_qw;
    RING_PUBLISH();
    while (r != w && n + GD_ROW <= max) {
        for (uint32_t i = 0; i < GD_ROW; i++) b[n + i] = gd_q[(r + i) % GD_Q];
        n += GD_ROW;
        r += GD_ROW;
    }
    gd_qr = r;
    return n;
}
/* the grid's bytes: a key's press queued; its release and the system's answers passed over (their lengths, mext's) */
static void grid_in(const uint8_t *b, uint32_t n)
{
    static const uint8_t SYS[16] = {2, 32, 3, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8};
    for (uint32_t i = 0; i < n; i++) {
        uint8_t c = b[i];
        if (gd.skip) { gd.skip--; continue; }
        gd.in[gd.inn++] = c;
        if (gd.inn == 1u) {
            if (c >> 4 == 0u) gd.skip = SYS[c & 15u], gd.inn = 0;
            else if (c != 0x20u && c != 0x21u) gd.inn = 0;   /* (an encoder, tilt: not here) */
            continue;
        }
        if (gd.inn < 3u) continue;
        gd.inn = 0;
        if (gd.in[0] == 0x21u && gd.in[1] < 16u && gd.in[2] < 8u && gd_kw - gd_kr < GD_K) {
            gd_k[gd_kw % GD_K] = (uint8_t)(gd.in[1] | gd.in[2] << 4);
            RING_PUBLISH();
            gd_kw++;
        }
    }
}

/* ------------------------------------------------------ main loop --- */
static track_t *gd_track(void)                          /* the drum track the grid is, 0: none */
{
    uint32_t k;
    if (drum_track(TSEL)) return TSEL;
    for (k = 0; k < NTRK; k++)
        if (drum_track(&trk[k])) return &trk[k];
    return 0;
}
static uint32_t gd_page(const track_t *t)
{
    uint32_t len = (uint32_t)t->p[P_SLEN];
    if (t == TSEL) return ui.bank;
    return song.playing && t->seq_idx < len ? t->seq_idx / 16u : 0u;
}
/* the level of lane y's LED at column x */
static uint32_t gd_level(const track_t *t, uint32_t page, uint32_t x, uint32_t y)
{
    uint32_t i = page * 16u + x, len = (uint32_t)t->p[P_SLEN], b = 1u << y, at;
    const step_t *s;
    if (i >= len) return 0;
    s = &seq_steps(t)[i];
    at = song.playing && t->seq_idx == i;
    if (step_lanes(s) & b) return at || (step_accents(s) & b) ? 15u : 9u;
    return at ? 3u : 0u;
}
static void grid_task(uint32_t now)
{
    track_t *t;
    uint32_t page, x, y, k, i, ch;
    uint8_t lv[16];
    if (!uh_grid) {                                     /* (none: when one comes, every LED again) */
        memset(gd.shown, GD_NONE, sizeof gd.shown);
        gd_kr = gd_kw;
        gd_qw = gd_qr;                                  /* (what waited is for no one) */
        gd.inn = gd.skip = 0;
        return;
    }
    t = gd_track();
    while (gd_kr != gd_kw) {                            /* the presses: the lane's hit at the step */
        RING_PUBLISH();
        k = gd_k[gd_kr % GD_K];
        gd_kr++;
        if (!t || chain_busy() || notes_have_recording(t)) continue;
        x = k & 15u;
        y = k >> 4;
        i = gd_page(t) * 16u + x;
        if (i >= (uint32_t)t->p[P_SLEN]) continue;      /* (past LEN: no step there) */
        grid_hit(t, i, y, 2);
        if (t == TSEL) ui.lane = (uint8_t)y, cursor_set((int32_t)i);
    }
    if (now - gd.ms < GD_EVERY) return;
    gd.ms = now;
    page = t ? gd_page(t) : 0u;
    for (y = 0; y < 8u; y++)
        for (x = 0; x < 16u; x += 8u) {                 /* each half row that changed: its message */
            for (ch = 0, k = 0; k < 8u; k++) {
                lv[k] = (uint8_t)(t ? gd_level(t, page, x + k, y) : 0u);
                ch |= lv[k] != gd.shown[y][x + k];
            }
            if (!ch) continue;
            if (GD_Q - (gd_qw - gd_qr) < GD_ROW) return;   /* (no room: the rest next time) */
            {
                uint8_t m[GD_ROW] = {0x1Bu, (uint8_t)x, (uint8_t)y};
                for (k = 0; k < 4u; k++) m[3 + k] = (uint8_t)(lv[2u * k] << 4 | lv[2u * k + 1u]);
                for (k = 0; k < GD_ROW; k++) gd_q[(gd_qw + k) % GD_Q] = m[k];
                RING_PUBLISH();
                gd_qw += GD_ROW;
            }
            memcpy(&gd.shown[y][x], lv, 8);
        }
}
#endif
