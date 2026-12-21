/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* PANEL, the platform's (included at the end of usb.c; moved here from editor.c ed_panel and panel.c sim, so every app
 * on the platform has it: Tessera, Soft Wax, Reel): a web simulator mirrors this FM-1's panel, so a demo can be filmed
 * from the simulator with the FM-1 played as usual (web/EDITOR_PROTOCOL.md, PANEL).
 *   in:  F0 7D 46 4C 4B k F7 (editor command 75, PANEL), about once a second while a simulator listens: k 1; once when
 *        it stops: k 0; k 3: it listens and asks for SIM CONTROL (pn.sim_req: each app turns it on if it may)
 *   out: F0 7D 46 4C 4B on F7, the answer; and while on, on channel 16, in this order: the buttons CC 80..93 by printed
 *        label (FX .. OCT+: 127 pressed, 0 let go), the keys as notes 0..26 (key k, F3 .. G5: on 127, off), the knobs
 *        CC 20..26 (SELECT .. KNOB 4: relative, 1..63 clockwise, 65..127 back) and MASTER CC 27 (0..127)
 * Three seconds without k 1, or a USB reset, stops it. usb.c takes the message (pn_hello_in, in the USB interrupt) for
 * every app (the USB parts need MELODEE_OTA, as the editor did; the rest builds everywhere, as panel.c does); the main loop answers and streams (pn_service: Tessera's editor.c, the other apps' app_frame). Into the
 * SysEx queue, a change sent only when there is room for it, so none is lost.
 * SIM CONTROL: the panel plays the simulator only. Its state is here, with the pair filter (pn_sim_mask) and the way out
 * (pn_sim_poll: FX + GLO held PN_SIM_EXIT_MS, the simulator gone); each app has its own way in, its card, and keeps its
 * own inputs off while pn.sim.on. Not saved: every boot starts with it off. The pair never reaches the simulator: a lone
 * FX or GLO goes there PN_SIM_WAIT_MS late (let go sooner: a tap, sent then), so the two pressed together are the FM-1's;
 * one sent already is let go there when the other joins it (a GLO held there for GLO [SET] is called off). */
#ifndef MELODEE_LOADER

enum { PN_FX, PN_SEL, PN_ENV, PN_LFO, PN_EDIT, PN_GLO, PN_HOME, PN_SAVE, PN_ARP, PN_SEQ, PN_PLAY, PN_REC,
       PN_OCTDN, PN_OCTUP, PN_NB };                     /* the printed labels, in panel.c's order (B_FX ..) */
enum { PN_SELECT, PN_ALGO, PN_PRESET, PN_K1, PN_K2, PN_K3, PN_K4, PN_NE };   /* the knobs by printed label (EN_SELECT ..) */
/* the matrix ids of each label, as panel.c's PANEL_DEFAULT (an app without HARDWARE CALIBRATION reads these) */
static const uint8_t PN_BTN_DEF[PN_NB] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1};
static const uint8_t PN_ENC_DEF[PN_NE] = {0, 1, 6, 2, 3, 4, 5};
#define PN_TIMEOUT_MS 3000u
#define PN_SIM_WAIT_MS 150u
#define PN_SIM_EXIT_MS 1000u
#define PN_SIM_PAIR ((1u << PN_FX) | (1u << PN_GLO))

static struct {
    volatile uint8_t hello;           /* usb.c sysex_byte (USB interrupt): 0x80 | k */
    uint8_t on;                       /* a simulator listens */
    uint8_t sim_req;                  /* it asked for SIM CONTROL (k 3): the app's to take up, or clear */
    uint16_t master, master_sent;     /* MASTER as the main loop read it (0..1023: app_master); last sent */
    uint32_t ms, resets, btn, keys;   /* the last PANEL 1; usb.resets then; buttons (by label) and keys sent */
    int16_t steps[PN_NE];             /* each knob's turns not yet sent */
    struct { uint8_t on, combo, lone, sent; uint32_t dn, t0; } sim;   /* SIM CONTROL: on 1, 2 ended by FX + GLO and
                                                                       * waiting for both to be let go */
} pn;

#if MELODEE_OTA
static int pn_hello_in(const uint8_t *m, uint32_t n)  /* (usb.c sysex_byte, USB interrupt) 1: PANEL, taken */
{
    if (n != 7u || m[1] != 0x7Du || m[2] != 0x46u || m[3] != 0x4Cu || m[4] != 75u)
        return 0;
    pn.hello = (uint8_t)(0x80u | (m[5] & 3u));
    return 1;
}
#endif

#if MELODEE_OTA
static void pn_listen(uint32_t k, uint32_t now)       /* PANEL k: on 1 (or 3), off 0 */
{
    if (!pn.on && (k & 1u)) {
        memset(pn.steps, 0, sizeof pn.steps);
        pn.btn = pn.keys = 0;
        pn.master_sent = 0xFFFFu;
    }
    pn.on = (uint8_t)(k & 1u);
    pn.ms = now;
    pn.resets = usb.resets;
    if (k == 3u)
        pn.sim_req = 1;
}

static int pn_put(uint32_t pkt)                       /* one USB-MIDI packet into the SysEx queue; 0: no room */
{
    if (so_w - so_r >= SXQ)
        return 0;
    sx_out_q[so_w % SXQ] = pkt;
    RING_PUBLISH();
    so_w++;
    return 1;
}
static int pn_cc(uint32_t st, uint32_t d1, uint32_t d2) { return pn_put(st >> 4 | st << 8 | d1 << 16 | d2 << 24); }

static void pn_answer(void)                           /* F0 7D 46 4C 4B on F7: three packets, or none (asked again in 1 s) */
{
    if (!usb.config || SXQ - (so_w - so_r) < 3u)
        return;
    pn_put(4u | 0xF0u << 8 | 0x7Du << 16 | 0x46u << 24);
    pn_put(4u | 0x4Cu << 8 | 75u << 16 | (uint32_t)pn.on << 24);
    pn_put(5u | 0xF7u << 8);
}

#endif

static uint32_t pn_labels(uint32_t buttons, const uint8_t *btn)   /* the matrix's buttons -> by printed label */
{
    uint32_t i, m = 0;
    for (i = 0; i < PN_NB; i++)
        m |= (buttons >> btn[i] & 1u) << i;
    return m;
}

static uint32_t pn_sim_mask(uint32_t m, uint32_t now) /* the buttons by label -> those the simulator is sent */
{
    uint32_t pair = m & PN_SIM_PAIR, out = m & ~PN_SIM_PAIR, tap;
    if (!pn.sim.on)
        return m;
    if (pair == PN_SIM_PAIR)
        pn.sim.combo = 1;
    if (pn.sim.combo || !pair) {                        /* the pair (until both are let go), or neither */
        tap = !pn.sim.combo && !pn.sim.sent ? pn.sim.lone : 0u;   /* (a lone one let go inside the wait: pressed now, let go next) */
        pn.sim.combo = (uint8_t)(pn.sim.combo && pair);
        pn.sim.lone = 0;
        return out | tap;
    }
    if (pair != pn.sim.lone) {                          /* a lone FX or GLO pressed */
        pn.sim.lone = (uint8_t)pair;
        pn.sim.dn = now;
        pn.sim.sent = 0;
    }
    if (!pn.sim.sent && now - pn.sim.dn < PN_SIM_WAIT_MS)
        return out;
    pn.sim.sent = 1;
    return m;
}

/* SIM CONTROL's way out, every pass while it is on (labels: the buttons by printed label): 0 off, 1 on (the pass is the
 * simulator's), 2 the app leaves now (FX + GLO held PN_SIM_EXIT_MS and both let go, or the simulator gone) */
static uint32_t pn_sim_poll(uint32_t labels, uint32_t now)
{
    uint32_t pair = labels & PN_SIM_PAIR;
    if (!pn.sim.on)
        return 0;
    if (pn.sim.on == 2u) {                              /* ended by FX + GLO: theirs until both are let go */
        if (!pair)
            return 2;
    } else if (!pn.on) {                                /* the simulator gone */
        return 2;
    } else if (pair != PN_SIM_PAIR) {
        pn.sim.t0 = 0;
    } else if (!pn.sim.t0) {
        pn.sim.t0 = now | 1u;
    } else if (now - pn.sim.t0 >= PN_SIM_EXIT_MS) {
        pn.sim.on = 2;
    }
    return 1;
}
static void pn_sim_start(void) { memset(&pn.sim, 0, sizeof pn.sim); pn.sim.on = 1; }

/* a knob's turns by printed label, as the app read them (the stream sends them on) */
static void pn_turned(uint32_t role, int32_t steps)
{
    if (pn.on && role < PN_NE)
        pn.steps[role] = (int16_t)(pn.steps[role] + steps);
}
/* for an app that reads the encoders itself (Soft Wax, Reel): pn_take(e, fm1_enc_take(e)), its turns sent on; none for
 * the app while SIM CONTROL is on */
static __attribute__((unused)) int32_t pn_take(uint32_t e, int32_t v)
{
    uint32_t r;
    for (r = 0; r < PN_NE && PN_ENC_DEF[r] != e; r++) {}
    pn_turned(r, v);
    return pn.sim.on ? 0 : v;
}

#if MELODEE_OTA
/* main loop, every pass: the answer to a PANEL, then (while a simulator listens) what changed on the panel. labels: the
 * buttons by printed label (pn_labels); notes: the keys (fm1_in.notes) */
static void pn_service(uint32_t now, uint32_t labels, uint32_t notes)
{
    uint32_t h = pn.hello, i, d, on, m, k10 = pn.master;
    if (h) {
        pn.hello = 0;                                   /* (one landing in between is lost: the next comes within a second) */
        pn_listen(h & 3u, now);
        pn_answer();
        return;                                         /* (what changed: from the next pass, after the answer) */
    }
    if (!pn.on)
        return;
    if (!usb.config || usb.resets != pn.resets || now - pn.ms > PN_TIMEOUT_MS) {
        pn.on = 0;
        return;
    }
    notes &= (1u << 27) - 1u;
    m = pn_sim_mask(labels, now);                       /* (SIM CONTROL: FX + GLO stay the FM-1's) */
    for (d = m ^ pn.btn; d; d &= d - 1u) {
        i = (uint32_t)__builtin_ctz(d);
        if (!pn_cc(0xBFu, 80u + i, (m >> i & 1u) * 127u))
            return;
        pn.btn ^= 1u << i;
    }
    for (d = notes ^ pn.keys; d; d &= d - 1u) {
        i = (uint32_t)__builtin_ctz(d);
        on = notes >> i & 1u;
        if (!pn_cc(on ? 0x9Fu : 0x8Fu, i, on * 127u))
            return;
        pn.keys ^= 1u << i;
    }
    for (i = 0; i < PN_NE; i++) {
        int32_t s = pn.steps[i];
        s = s > 63 ? 63 : s < -63 ? -63 : s;
        if (s && !pn_cc(0xBFu, 20u + i, s > 0 ? (uint32_t)s : (uint32_t)(64 - s)))
            return;
        pn.steps[i] = (int16_t)(pn.steps[i] - s);
    }
    d = k10 > pn.master_sent ? k10 - pn.master_sent : pn.master_sent - k10;   /* (a step of 4: no flicker from the pot) */
    if (d >= 4u && pn_cc(0xBFu, 27u, (k10 * 127u + 511u) / 1023u))
        pn.master_sent = (uint16_t)k10;
}
#endif
#endif
