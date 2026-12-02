/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* A grid (Tessera MIDI): the FM-1, as the USB host, takes a 16x8 grid that speaks monome's serial protocol ("mext":
 * a monome grid, or an OXI One in its grid mode, which names itself "monome") in usb_host.c's serial slot, beside
 * crow. The protocol as libmonome writes it (monome/libmonome, src/proto/mext.c; no code of it used here): the grid
 * says 0x21 x y at a key's press, 0x20 x y at its release; an 8x8 quad's LEDs are 0x1A x y and 64 levels
 * (0..15, row by row), two to a byte, the first in the high nibble: the level map norns sends (an OXI One took the
 * level row 0x1B on its first row only).
 *
 * Two layouts, chosen by the selected track (as a norns script's grid follows its page):
 * - The drum lanes (a drum track selected): row y is lane y + 1, column x step x of the panel's page (ui.bank); a press
 *   toggles the lane's hit at that step (as a white key on the DRUM grid: grid_hit, ui.c), past the track's LEN
 *   nothing. A hit is lit (an accented one brighter), the playing step's column dim, a hit there bright.
 * - The overview (any other track selected): row y is track y + 1, column x step x of the page it plays (the selected
 *   track's: the panel's). A step track's notes are lit (a tie dim) and a press sets a note there (the last note
 *   played or set) or, at its release, takes the whole note away; a later pad of the row pressed while one is held
 *   is the held note's last step (its length, ties between). A drum track shows its steps with hits, a generator the
 *   steps it played a note on in its last pass (read only). A press on a row selects its track (Theo 2026-12-02): the
 *   panel follows, and a drum track's row opens its lanes. The playing step bright (dim when empty), a muted track all
 *   dim, past LEN dark.
 * Nothing is saved: no project or settings change.
 *
 * Contexts: TIMER5 (usb_host.c) takes the LED messages (grid_take) and hands the grid's bytes in (grid_in: key
 * presses and releases into a small queue); grid_task (main loop) plays the presses and sends the rows that changed, at most
 * every 10 ms. Each queue has one writer and one reader */
#if TESSERA_MIDI_ONLY
#if !(MELODEE_USB_HOST && UH_CDC)
static uint8_t uh_grid;                                 /* (no USB host here: the tests set it) */
#endif
#define GD_Q 128u                                       /* LED messages, bytes (a power of two) */
#define GD_K 16u                                        /* key presses (a power of two) */
#define GD_MSG 35u                                      /* an 8x8 quad's levels: 0x1A x y, 32 bytes */
#define GD_EVERY 10u                                    /* ms between two looks */
#define GD_NONE 16u                                     /* a level the grid may not have (sent again) */
static uint8_t gd_q[GD_Q] TM_POOL;
static volatile uint32_t gd_qw, gd_qr;
#define GD_UP 0x80u                                     /* (a key's release) */
static uint8_t gd_k[GD_K] TM_POOL;                      /* x | y << 4 of a press, | GD_UP its release */
static volatile uint32_t gd_kw, gd_kr;
static struct {
    uint8_t in[3], inn;                                 /* a message coming in: its bytes so far */
    uint8_t skip;                                       /* bytes still to come of a message that is not a key */
    uint8_t shown[8][16];                               /* the level each LED has (GD_NONE: not known) */
    uint16_t at[8];                                     /* each track's step at the last look (the overview) */
    uint8_t hx, hy, hdel, hused;                        /* the overview's pad held (hy its row + 1, 0: none), its note taken away
                                                         * at the release, a later pad pressed meanwhile (its length) */
    uint32_t ms;
} gd TM_POOL;

/* --------------------------------------------- TIMER5: out and in --- */
static int grid_wants(void) { return gd_qw != gd_qr; }
static uint32_t grid_take(uint8_t *b, uint32_t max)     /* whole rows, as many as fit in max */
{
    uint32_t n = 0, r = gd_qr, w = gd_qw;
    RING_PUBLISH();
    while (r != w && n + GD_MSG <= max) {
        for (uint32_t i = 0; i < GD_MSG; i++) b[n + i] = gd_q[(r + i) % GD_Q];
        n += GD_MSG;
        r += GD_MSG;
    }
    gd_qr = r;
    return n;
}
/* the grid's bytes: a key's press and release queued (GD_UP: a release); the system's answers passed over (their
 * lengths, mext's) */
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
        if (gd.in[1] < 16u && gd.in[2] < 8u && gd_kw - gd_kr < GD_K) {
            gd_k[gd_kw % GD_K] = (uint8_t)(gd.in[1] | gd.in[2] << 4 | (gd.in[0] == 0x20u ? GD_UP : 0u));
            RING_PUBLISH();
            gd_kw++;
        }
    }
}

/* ------------------------------------------------------ main loop --- */
static uint32_t gd_page(const track_t *t)               /* the page of t the grid shows */
{
    uint32_t len = (uint32_t)t->p[P_SLEN];
    if (t == TSEL) return ui.bank;
    return song.playing && t->seq_idx < len ? t->seq_idx / 16u : 0u;
}
static int gd_steps(const track_t *t, uint32_t k)       /* an overview row whose steps a press edits */
{
    return k < TESSERA_TRACKS && tessera.mode[k] == TESS_ENG_OFF && !drum_track(t) && !notes_have_recording(t);
}
/* the drum lanes: the level of lane y's LED at column x */
static uint32_t gd_lane(const track_t *t, uint32_t page, uint32_t x, uint32_t y)
{
    uint32_t i = page * 16u + x, len = (uint32_t)t->p[P_SLEN], b = 1u << y, at;
    const step_t *s;
    if (i >= len) return 0;
    s = &seq_steps(t)[i];
    at = song.playing && t->seq_idx == i;
    if (step_lanes(s) & b) return at || (step_accents(s) & b) ? 15u : 9u;
    return at ? 3u : 0u;
}
/* the overview: the level of track y's LED at column x. A step track's notes (a tie dimmer), a drum track's steps
 * with a hit; a generator's (or a recording's) the steps it played on its last pass (tm_played, midi_out.c); a muted
 * track all dim */
static uint32_t gd_track(uint32_t x, uint32_t y)
{
    const track_t *t = &trk[y % NTRK];
    uint32_t page = gd_page(t), i = page * 16u + x, len = (uint32_t)t->p[P_SLEN], at, on, v;
    const step_t *s;
    if (y >= NTRK || i >= len) return 0;
    at = song.playing && t->seq_idx == i;
    s = &seq_steps(t)[i];
    if (y < TESSERA_TRACKS && tessera.mode[y] != TESS_ENG_OFF && !drum_track(t)) on = (tm_played[y] >> x & 1u) * 2u;
    else if (notes_have_recording(t)) on = (tm_played[y] >> x & 1u) * 2u;
    else on = step_on(s) ? 2u : s->time == ST_TIE ? 1u : 0u;
    v = on == 2u ? (at ? 15u : 9u) : on ? 4u : at ? 3u : 0u;
    return t->p[P_MUTE] && v > 3u ? 3u : v;
}
/* an overview press on an empty step: a note there (the last note played or set, as a mouse on NOTES does); on a note
 * or its tie: 1, the whole note goes at the release (step_delete) unless a later pad set its length meanwhile */
static uint32_t gd_note(track_t *t, uint32_t i)
{
    step_t *s = &t->step[i % NSTEP];
    if (s->flags & SF_RECORDED) return 0;
    if (step_on(s) || (s->time == ST_TIE && step_note_start(t, i) < NSTEP)) return 1;
    step_clear(s);
    s->note[0] = last_note ? last_note : 60u, s->n = 1, s->time = ST_NOTE;
    return 0;
}
/* the layout: the drum lanes while a drum track is selected, else the overview of the tracks */
static void grid_task(uint32_t now)
{
    track_t *t;
    uint32_t page, x, y, k, i, ch, lanes;
    if (!uh_grid) {                                     /* (none: when one comes, every LED again) */
        memset(gd.shown, GD_NONE, sizeof gd.shown);
        gd_kr = gd_kw;
        gd_qw = gd_qr;                                  /* (what waited is for no one) */
        gd.inn = gd.skip = gd.hy = 0;
        return;
    }
    lanes = (uint32_t)drum_track(TSEL);
    for (k = 0; k < NTRK && k < 8u; k++)                /* (the overview's played steps: the column ahead cleared) */
        if (song.playing && trk[k].seq_idx != gd.at[k]) {
            gd.at[k] = trk[k].seq_idx;
            tm_played[k] &= (uint16_t)~(1u << ((trk[k].seq_idx + 1u) & 15u));
        }
    while (gd_kr != gd_kw) {                            /* the presses and releases */
        uint32_t up;
        RING_PUBLISH();
        k = gd_k[gd_kr % GD_K];
        gd_kr++;
        up = k & GD_UP;
        x = k & 15u;
        y = (k >> 4) & 7u;
        if (up) {                                       /* (the overview's held pad let go: a note taken away) */
            if (x == gd.hx && y + 1u == gd.hy) {
                t = &trk[y % NTRK];
                if (gd.hdel && !gd.hused && !chain_busy()) step_delete(t, gd_page(t) * 16u + x);
                gd.hy = 0;
            }
            continue;
        }
        t = lanes ? TSEL : &trk[y % NTRK];
        i = gd_page(t) * 16u + x;
        if (chain_busy() || y >= NTRK || i >= (uint32_t)t->p[P_SLEN]) continue;   /* (past LEN: no step there) */
        if (lanes) {                                    /* the lane's hit at the step */
            if (notes_have_recording(t)) continue;
            grid_hit(t, i, y, 2);
            ui.lane = (uint8_t)y, cursor_set((int32_t)i);
            continue;
        }
        if (gd_steps(t, y)) {                           /* a step track: with a pad of its row held, a later pad is
                                                         * the held note's last step (step_note_resize), else a note
                                                         * set (or, at the release, taken away) */
            if (gd.hy == y + 1u && x > gd.hx) {
                uint32_t h = gd_page(t) * 16u + gd.hx, st = step_note_start(t, h);
                if (st < NSTEP && st <= h) step_note_resize(t, st, (int32_t)(i - st + 1u));
                gd.hused = 1;
            } else if (!gd.hy) {
                gd.hdel = (uint8_t)gd_note(t, i);
                gd.hx = (uint8_t)x, gd.hy = (uint8_t)(y + 1u), gd.hused = 0;
            }
        }
        if (t != TSEL) {                                /* the row's track selected (a drum track's: its lanes),
                                                         * on the page the grid shows */
            track_select(y);
            ui.bank = (uint8_t)(i / 16u);
            if (drum_track(t)) gd.hy = 0, lanes = 1;
        }
        if (!lanes) cursor_set((int32_t)i);
    }
    if (now - gd.ms < GD_EVERY) return;
    gd.ms = now;
    page = lanes ? gd_page(TSEL) : 0u;
    for (x = 0; x < 16u; x += 8u) {                     /* each 8x8 quad that changed: its whole map (as norns sends) */
        uint8_t lv[64], m[GD_MSG];
        for (ch = 0, y = 0; y < 8u; y++)
            for (k = 0; k < 8u; k++) {
                lv[y * 8u + k] = (uint8_t)(lanes ? gd_lane(TSEL, page, x + k, y) : gd_track(x + k, y));
                ch |= lv[y * 8u + k] != gd.shown[y][x + k];
            }
        if (!ch) continue;
        if (GD_Q - (gd_qw - gd_qr) < GD_MSG) return;    /* (no room: the rest next time) */
        m[0] = 0x1Au, m[1] = (uint8_t)x, m[2] = 0;
        for (k = 0; k < 32u; k++) m[3 + k] = (uint8_t)(lv[2u * k] << 4 | lv[2u * k + 1u]);
        for (k = 0; k < GD_MSG; k++) gd_q[(gd_qw + k) % GD_Q] = m[k];
        RING_PUBLISH();
        gd_qw += GD_MSG;
        for (y = 0; y < 8u; y++) memcpy(&gd.shown[y][x], &lv[y * 8u], 8);
    }
}
#endif
