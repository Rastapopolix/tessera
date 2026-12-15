/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Retains USB host enumeration and input contributed by recursivefieldinstruments (2026).
 * melodee-tess: from upstream keremimo/melodee c14912b; a lost device releases the MIDI notes through
 * midi_in_overflow (Tessera keeps no per-source note owners), MIDI out is midi_out.c's queue. */
/* USB MIDI host on USB0 (MELODEE_USB_HOST), included by usb.c after the SIE helpers and ep1_take.
 *
 * The port is either the computer-facing device (usb.c) or, when the menu's USB HOST is on, the host of a class
 * compliant USB-MIDI controller, alone or behind a hub, or behind a second hub on that one (USB-C hubs often have
 * two inside). The choice is never saved: every boot is a device, so
 * the update paths always work. Switching is the main loop's (uh_task); usb.up is 0 while the port is a host.
 *
 *   main loop (uh_task)   waits for a device, resets the bus, and enumerates it with blocking EP0 transfers
 *                         (hub: powers the ports, resets those with something on them, and tries each device
 *                         until one has a USB-MIDI streaming interface). Failed direct probes wait for unplug;
 *                         idle hubs are polled for downstream connection changes. What each probe found is kept
 *                         for ABOUT (uh_dg, uh_diag_line). The ISR does nothing until uh.run.
 *   TIMER5 (uh_poll)      once uh.run is 1 the SIE is the ISR's alone: optional IN and OUT endpoints share host
 *                         EP1 in separate directions. IN is asked for a packet (ReqPkt), read when RxPktRdy, and its channel / clock events
 *                         go to the same ring as USB and TRS MIDI (source 1). A stall or a run of errors sets
 *                         uh.fault; the main loop then resets the bus and looks for a device again.
 *
 * Register sequences follow the AC79 SDK's USB0 host code (usb_h_sie_init, usb_h_chirp_and_reset, usb0_h_ep_read,
 * usb_ctlXfer): EP0 data moves through ep0buf / EP0_CNT as in the device driver, the target is FADDR (USB0 has no
 * per-endpoint function address), RXMAXP is 0xFF as everywhere in this firmware. Not driven: VBUS (the port
 * needs outside power, e.g. a powered hub), low-speed devices (direct or behind a hub: no PRE packets), a third hub. OUT drains the existing MIDI track queue only
 * after the target ACKs; no SysEx/editor traffic is sent to attached devices.
 * Host OUT is tested against the SDK register definitions and a SIE model, not on hardware: see BUILDING.md. */
#if MELODEE_USB_HOST
#include "usb_host_desc.h"
#ifndef UH_MULTI                                        /* up to four USB-MIDI devices at once (Tessera MIDI; uh_mpoll) */
#if defined(TESSERA_MIDI_ONLY) && TESSERA_MIDI_ONLY
#define UH_MULTI 1
#else
#define UH_MULTI 0
#endif
#endif

#if UH_CDC && !UH_MULTI
#error "UH_CDC (crow) needs UH_MULTI"
#endif
enum { S_DEVCTL = 15, S_TXTYPE = 24, S_TXINTERVAL = 25, S_RXTYPE = 26, S_RXINTERVAL = 27 };
enum { UH_MSG_NONE, UH_MSG_ON, UH_MSG_OFF, UH_MSG_MIDI, UH_MSG_NOMIDI, UH_MSG_LOW, UH_MSG_LOST };
#define UH_FIRST_ADDR 1u
#define UH_MAX_ERRORS 16u
#define UH_ROOT_TRIES 4u                                /* a device on the port that does not answer: bus resets */
#define UH_HUBS 2u                                      /* the hub on the port and one behind it */
#define UH_HUB_PORTS 7u                                 /* ports read per hub (a 9-byte hub descriptor) */
/* What one probe found (uh_probe, uh_hub_port_probe; ABOUT shows it). UH_R_MIDI is the one success */
enum { UH_R_NONE, UH_R_EMPTY, UH_R_LOW, UH_R_RESET, UH_R_ENABLE, UH_R_DESC, UH_R_ADDR, UH_R_CFG, UH_R_NOMIDI,
       UH_R_SETCFG, UH_R_HUB, UH_R_HUBFAIL, UH_R_DEEP, UH_R_MIDI };
typedef struct {
    uint8_t addr, mps, ports;                           /* addr 0: no hub in this slot (or it stopped answering) */
    uint8_t up;                                         /* hub 1: the port of hub 0 it hangs on */
} uh_hub_t;

#if !UH_MULTI
static uint8_t uh_rx[64 + 4] __attribute__((aligned(4)));
#endif
static struct {
    uint8_t want;                                       /* the menu (main loop) */
    uint8_t on;                                         /* the port is a host */
    volatile uint8_t run;                               /* TIMER5 owns the active MIDI endpoints */
    volatile uint8_t fault;                             /* TIMER5 -> main loop: reset the bus and look again */
    uint8_t seen, next_addr, dev, tried, cls;           /* cls: the last probed device's class (uh_probe) */
    uint16_t port_st;                                   /* the last hub port status read (uh_port_reset) */
    uint8_t tries;                                      /* root probes that got no answer, since the attach */
    uint8_t err, err_csr, err_addr;                     /* the last failed transfer: stage << 2 | -uh_ctl, CSR0 */
    uh_hub_t hub[UH_HUBS];
    uint8_t poll_hub, poll_port, dg_n;                  /* dg_n: counts uh_dg's changes (the ABOUT screen redraws) */
    uint8_t in_ep, out_mps, tx_count, tx_errors, line_idle;
    uint8_t msg;                                        /* one UH_MSG_* for main.c to show */
    volatile uint8_t errors;
    uint32_t t_ms, retry_ms;
    uint32_t tx_ms, hub_poll_ms;
    volatile uint32_t pkts, events;
} uh;
/* The last scan, for ABOUT: the device on the port and, per hub, its ports' UH_R_* (0: not reached), the device
 * class (an interface's when the device has none) and wPortStatus (after the reset, when there was one). ports[h]
 * 0: no hub h; nbr[h] its own port count (only the first UH_HUB_PORTS are read) */
static struct {
    uint8_t root, root_cls, ports[UH_HUBS], nbr[UH_HUBS], up[UH_HUBS];
    uint8_t tries, line, devctl, power;                 /* the root probe: its try, D+/D-, DEVCTL, POWER after reset */
    uint8_t err, err_csr, err_addr;                     /* the failed transfer behind the last failure (uh.err) */
    uint8_t res[UH_HUBS][UH_HUB_PORTS], cls[UH_HUBS][UH_HUB_PORTS];
    uint16_t st[UH_HUBS][UH_HUB_PORTS];
#if UH_MS_DIAG
    uint8_t ms, ms_proto, ms_n, ms_ea[2], ms_type[2];   /* the last probed device's MIDI streaming interface (#1110):
                                                         * ms 1 when it had one, its protocol and first endpoints */
    uint16_t ms_mps[2];
#endif
} uh_dg;

#if UH_MULTI
/* Several devices (Tessera MIDI), behind the hubs. USB0 has one function address (FADDR) for all its endpoints, so the
 * devices take turns on the bus: device slot s has host endpoint s + 1 to itself (EP1..EP4, so each keeps its own data
 * toggles: none is saved or restored), and TIMER5 (uh_poll) starts a transaction only when none of another device is
 * under way, writing FADDR when the next one is another device's. A device with an event for it goes first (its OUT,
 * and its IN with it: the same address); else the next device's IN is asked, as bulk (an interrupt endpoint's IN is
 * the same on the wire). A quiet device's IN stays asked (as with one device) until something else needs the bus:
 * another device's OUT or IN, or the main loop's control transfer; then, asked at least UH_RX_MS ago, it is called off
 * (ReqPkt cleared, the FIFO flushed: a packet that came is read first) and the next turn starts. tm8 on the FM-1 (a
 * Digitone, quiet while idle, with an EP-40): MUSB's NAK limit (RXINTERVAL on bulk) left the IN asked for good, the
 * hub's control transfers then ran into it and the hub was lost, so the limit is not relied on (UH_NAK_RX / UH_NAK_TX
 * 0: none, as the one-device code always had). An OUT the device NAKs past a NAK limit (if one is set) hands the bus
 * back too and goes again on its next turn (FIFO and toggle kept). The main
 * loop's control transfers (a hot-plug's enumeration, the hub polls) take the SIE between turns (uh_sie_take), so the
 * devices already playing go on. A device that stalls, keeps failing, or takes no OUT for 500 ms is dropped alone
 * (uh_dev_reap); the others play on. Out: midi_out_q's events carry the devices each is for in their cable bits (4..7:
 * bit s device s; 0 all: midi_out.c mo_port), each device reading the queue at its own place (rk); an event leaves the
 * queue once every device passed it. In: each event's cable bits are its device's port + 1. The ports (DEV 1..4, what
 * PORT, CLOCK TO and THRU FROM name) are not the slots: port p is the device uh_mid[p] (VID:PID) names, kept in the
 * device's settings (settings_persist.c), so a device has its number whichever hub port it is in and after power-off
 * (norns' SYSTEM > DEVICES > MIDI); a new one takes a port never used, else one whose device is away. FX > DEVICES
 * swaps two ports or forgets one (uh_port_swap, uh_port_forget) */
#define UH_DEVS 4u
#ifndef UH_NAK_RX
#define UH_NAK_RX 0u                                    /* RXINTERVAL / TXINTERVAL for bulk: a NAK limit of 2^(n-1) frames;
                                                         * 0 none (the FM-1 did not keep to one: tm8) */
#endif
#ifndef UH_NAK_TX
#define UH_NAK_TX 0u
#endif
#ifndef UH_TOGGLE_TEST
#define UH_TOGGLE_TEST 0                                /* (a test build, never released: devices sharing an endpoint, below) */
#endif
#if UH_TOGGLE_TEST
#if UH_NAK_TX
#error "UH_TOGGLE_TEST: an OUT held in the FIFO cannot share its endpoint (UH_NAK_TX 0)"
#endif
#define UH_EP(s) ((s) < 2u ? 1u : (s))                  /* (slots 0 and 1 on EP1, 2 on EP2, 3 on EP3) */
#else
#define UH_EP(s) ((s) + 1u)                             /* slot s's host endpoint */
#endif
#define UH_RX_MS 1u                                     /* an IN asked this long (ms, at least) may be called off */
#define UH_CROW_RX_MS 8u                                /* crow's IN (CDC): called off for another device's IN only
                                                         * after this long (an OUT waiting: at UH_RX_MS), so crow's text
                                                         * is read whole while the others' MIDI in still has a turn */
#define UH_NAME 12u
#define UH_NAME_READ 32u                                /* (the product string read this long, then fitted: uh_name_fit) */
typedef struct {
    uint8_t addr;                                       /* 0: a free slot */
    uint8_t at;                                         /* where: hub h + 1 << 4 | its port (0: the root port) */
    uint8_t in_ep, out_ep, out_mps;
    uint8_t busy;                                       /* 1 an OUT under way, 2 an IN asked */
    uint8_t held;                                       /* an OUT loaded and NAKed past the limit: again next turn */
    volatile uint8_t dead;                              /* TIMER5 -> main loop: drop it */
    uint8_t tx_err, rx_err;
    uint32_t rk, rk_end, tx_ms;                         /* its place in the queue; past the OUT under way; when loaded */
    uint32_t rx_ms;                                     /* when its IN was asked */
    uint32_t id;                                        /* VID << 16 | PID */
    uint8_t lp;                                         /* its port (DEV lp + 1: the cable bits it takes, in and out) */
#if UH_TOGGLE_TEST
    uint8_t tx_tog, rx_tog;                             /* the data toggle its next OUT / IN has */
    uint8_t dum;                                        /* 1 a dummy OUT is due before its next, 2 under way */
    uint16_t n_out, n_in;                               /* packets ACKed / read (ABOUT) */
#endif
    char name[UH_NAME + 1];                             /* its product string as capitals ("DIGITONE"), or "" */
#if UH_CDC
    uint8_t cdc;                                        /* a USB serial device, not the queue's: UH_CROW crow (crow.c's
                                                         * lines) */
#endif
} uh_dev_t;
static uh_dev_t uh_d[UH_DEVS];
#if UH_CDC
/* crow (monome's, USB serial: CDC-ACM) in a slot of its own kind, one at a time: its OUT packets are whole Lua lines
 * (crow runs a chunk when a packet ends in a newline), from crow.c's text queue on its turns; what it says back goes
 * to crow.c's line reader. The MIDI queue's readers and the cable bits leave it out */
static uint8_t uh_crow;                                 /* crow's slot + 1 (0: none) */
static int crow_wants(void);                            /* crow.c: a line waits */
static uint32_t crow_take(uint8_t *b, uint32_t max);    /* crow.c: whole lines into b, up to max bytes */
static void crow_in(const uint8_t *b, uint32_t n);      /* crow.c: crow's text, as it came */
enum { UH_CROW = 1 };                                   /* (a grid, monome's protocol, was taken here too until
                                                         * 2026-12: taken out of Tessera MIDI, a serial device not
                                                         * named crow is left alone) */
#define UH_MIDI_OUT(d) ((d).out_mps && !(d).cdc)
#else
#define UH_MIDI_OUT(d) ((d).out_mps)
#endif
static uint32_t uh_mid[UH_DEVS];                        /* each port's device (VID:PID, 0 none): the settings' */
static uint8_t uh_txb[UH_DEVS][64] __attribute__((aligned(4))), uh_rxb[UH_DEVS][68] __attribute__((aligned(4)));
static uint8_t uh_cur = 0xFFu, uh_rr;                   /* the slot FADDR is set for (0xFF none); the next IN to ask */
static volatile uint8_t uh_lock, uh_locked;             /* main loop: wants the SIE; TIMER5: nothing under way */
#if UH_TOGGLE_TEST
/* Can two devices share a host endpoint (so more than four fit)? The endpoint's data toggles must then be set again at
 * each change of device. The SDK only clears them; Mentor's MUSB, which this SIE's registers follow, can also write
 * them: TXCSR2 bit 1 (write enable) and bit 0 (the toggle), RXCSR2 bits 2 and 1. uh_tog_probe tries that on the idle
 * EP1 and reads it back. Where it cannot be written:
 *   OUT  the toggle cleared (DATA0), then, for a device that waits for DATA1, a dummy packet of zeros first: the device
 *        must ACK and discard a toggle it already had (USB 2.0 8.6.4), and the ACK moves the SIE on to DATA1
 *   IN   no way: the packet would be ACKed and lost. Slot 1's IN is left alone, slot 0 keeps EP1's
 * UH_TOGGLE_TEST 1: what the probe says; 2: as if neither could be written; 3: written whatever was read back */
static struct {
    uint8_t tx[4], rx[4];                               /* CSR2 read back: cleared, written 1, after, cleared again */
    uint8_t tx_ok, rx_ok;                               /* the probe's answer */
    uint8_t tx_wr, rx_wr;                               /* what is used: written */
    uint16_t diff;                                      /* the SIE's toggle was not the one counted, after a packet */
    uint16_t late;                                      /* an IN called off as its packet came (the toggle moved) */
    uint16_t dums;                                      /* dummy OUTs sent */
} uh_tg;
static uint8_t uh_own[5];                               /* host endpoint e's toggles are this slot's (+ 1; 0 nobody's) */

static void uh_tx_tog1(void)                            /* (INDEX set, nothing under way) */
{
    sie_wr(S_TXCSR2, 0x22u);
    sie_wr(S_TXCSR2, 0x23u);
}
static void uh_rx_tog1(void)
{
    sie_wr(S_RXCSR2, 0x04u);
    sie_wr(S_RXCSR2, 0x06u);
}
/* EP1, idle (the first device found, not started yet). Written 1 it must read 1, stay 1 when CSR2 is written without
 * the write enable, and go with ClrDataTog: a bit that only keeps what was written fails that */
static void uh_tog_probe(void)
{
    memset(&uh_tg, 0, sizeof uh_tg);
    memset(uh_own, 0, sizeof uh_own);
    sie_wr(S_INDEX, 1);
    sie_wr(S_TXCSR2, 0x20u);
    sie_wr(S_TXCSR1, 0x48u);
    uh_tg.tx[0] = (uint8_t)sie_rd(S_TXCSR2);
    uh_tx_tog1();
    uh_tg.tx[1] = (uint8_t)sie_rd(S_TXCSR2);
    sie_wr(S_TXCSR2, 0x20u);
    uh_tg.tx[2] = (uint8_t)sie_rd(S_TXCSR2);
    sie_wr(S_TXCSR1, 0x40u);
    uh_tg.tx[3] = (uint8_t)sie_rd(S_TXCSR2);
    sie_wr(S_RXCSR2, 0);
    sie_wr(S_RXCSR1, 0x90u);
    uh_tg.rx[0] = (uint8_t)sie_rd(S_RXCSR2);
    uh_rx_tog1();
    uh_tg.rx[1] = (uint8_t)sie_rd(S_RXCSR2);
    sie_wr(S_RXCSR2, 0);
    uh_tg.rx[2] = (uint8_t)sie_rd(S_RXCSR2);
    sie_wr(S_RXCSR1, 0x80u);
    uh_tg.rx[3] = (uint8_t)sie_rd(S_RXCSR2);
    uh_tg.tx_ok = !(uh_tg.tx[0] & 1u) && (uh_tg.tx[1] & 1u) && (uh_tg.tx[2] & 1u) && !(uh_tg.tx[3] & 1u);
    uh_tg.rx_ok = !(uh_tg.rx[0] & 2u) && (uh_tg.rx[1] & 2u) && (uh_tg.rx[2] & 2u) && !(uh_tg.rx[3] & 2u);
    uh_tg.tx_wr = UH_TOGGLE_TEST == 3 || (UH_TOGGLE_TEST == 1 && uh_tg.tx_ok);
    uh_tg.rx_wr = UH_TOGGLE_TEST == 3 || (UH_TOGGLE_TEST == 1 && uh_tg.rx_ok);
}
#endif
#ifndef UH_LOCK_WAIT
#define UH_LOCK_WAIT() fm1_wdt_feed()
#endif
static void uh_sie_take(void)                           /* main loop: the SIE between two of TIMER5's turns */
{
    uint32_t t = fm1_ms;
    if (!uh.run) return;
    uh_lock = 1;
    while (!uh_locked && fm1_ms - t < 600u)             /* (a turn ends within 500 ms: uh_mdone) */
        UH_LOCK_WAIT();
}
static void uh_sie_give(void)
{
    uh_cur = 0xFFu;                                     /* (FADDR is EP0's now: the next turn sets it again) */
    uh_lock = 0;
    uh_locked = 0;
}
#endif

/* ------------------------------------------------ main loop: control --- */
static void uh_wait(uint32_t ms)                        /* main loop only */
{
    uint32_t t = fm1_ms;
    while (fm1_ms - t < ms)
        fm1_wdt_feed();
}

/* CSR0 (host) until want_set bits are all set and want_clr are all clear: >= 0 the CSR0, < 0 a stall / error / timeout */
static int uh_csr0(uint32_t want_set, uint32_t want_clr)
{
    uint32_t t = fm1_ms, v;
    for (;;) {
        v = sie_rd(S_CSR0);
        uh.err_csr = (uint8_t)v;
        if (v & 0x04u) {                                /* RxStall */
            sie_wr(S_CSR0, 0);
            return -2;
        }
        if (v & 0x10u) {                                /* Error: no answer */
            sie_wr(S_CSR0, 0);
            return -1;
        }
        if ((v & want_set) == want_set && !(v & want_clr))
            return (int)v;
        if (fm1_ms - t > 500u)
            return -3;
        fm1_wdt_feed();
    }
}

/* a failed transfer to addr in stage 1 SETUP, 2 DATA, 3 STATUS, r from uh_csr0: noted for ABOUT, r returned */
static int uh_ctl_err(uint8_t addr, uint32_t stage, int r)
{
    uh.err = (uint8_t)(stage << 2 | (uint32_t)-r);
    uh.err_addr = addr;
    return r;
}

/* One control transfer to `addr`: SETUP, the IN data stage if any, the status stage. Bytes read, or < 0.
 * Only requests without an OUT data stage (every one used here). The data goes to `out`, or with `walk` to the
 * descriptor walk, which may end the data stage early once it has found what it needs (upstream 3b64dcf). */
#if UH_MULTI
#define uh_xfer uh_xfer1                                /* (below: between the devices' turns) */
#endif
static int uh_xfer(uint8_t addr, uint8_t rt, uint8_t rq, uint16_t val, uint16_t idx, uint16_t len, uint8_t *out,
                   uh_desc_t *walk, uint8_t mps)
{
    uint32_t got = 0, n, k, i, stop = 0;
    int r;
    sie_wr(S_FADDR, addr);
    sie_wr(S_INDEX, 0);
    ep0buf[0] = rt;
    ep0buf[1] = rq;
    ep0buf[2] = (uint8_t)val;
    ep0buf[3] = (uint8_t)(val >> 8);
    ep0buf[4] = (uint8_t)idx;
    ep0buf[5] = (uint8_t)(idx >> 8);
    ep0buf[6] = (uint8_t)len;
    ep0buf[7] = (uint8_t)(len >> 8);
    fm1_usb_ep0_send(ep0buf, 8);
    sie_wr(S_CSR0, 0x0Au);                              /* SetupPkt | TxPktRdy */
    r = uh_csr0(0, 0x02u);
    if (r < 0)
        return uh_ctl_err(addr, 1, r);
    if (len && (rt & 0x80u)) {
        while (got < len) {
            sie_wr(S_CSR0, 0x20u);                      /* ReqPkt */
            r = uh_csr0(0x01u, 0);
            if (r < 0)
                return uh_ctl_err(addr, 2, r);
            n = sie_rd(S_COUNT0);
            if (n > 64u)
                n = 64u;
            fm1_usb_rx_sync();
            k = got + n > len ? len - got : n;
            if (walk)                                   /* (the descriptor walk: it may end the data stage early) */
                stop = (uint32_t)uh_desc_feed(walk, ep0buf, k);
            else
                for (i = 0; i < k; i++)
                    out[got + i] = ep0buf[i];
            sie_wr(S_CSR0, 0);                          /* RxPktRdy done */
            got += n;
            if (n < mps || stop)
                break;
        }
        if (got > len)
            got = len;
        sie_wr(S_CSR0, 0x42u);                          /* status: StatusPkt | TxPktRdy (zero-length OUT) */
        r = uh_csr0(0, 0x02u);
    } else {
        sie_wr(S_CSR0, 0x60u);                          /* status: StatusPkt | ReqPkt (zero-length IN) */
        r = uh_csr0(0x01u, 0);
        if (r >= 0)
            sie_wr(S_CSR0, 0);
    }
    return r < 0 ? uh_ctl_err(addr, 3, r) : (int)got;
}
#if UH_MULTI
#undef uh_xfer
static int uh_xfer(uint8_t addr, uint8_t rt, uint8_t rq, uint16_t val, uint16_t idx, uint16_t len, uint8_t *out,
                   uh_desc_t *walk, uint8_t mps)
{
    int r;
    uh_sie_take();
    r = uh_xfer1(addr, rt, rq, val, idx, len, out, walk, mps);
    uh_sie_give();
    return r;
}
#endif
static int uh_ctl(uint8_t addr, uint8_t rt, uint8_t rq, uint16_t val, uint16_t idx, uint16_t len, uint8_t *out,
                  uint8_t mps)
{
    return uh_xfer(addr, rt, rq, val, idx, len, out, 0, mps);
}

#if UH_MULTI
/* ------------------------------------------- several devices: slots --- */
static void uh_ep_bufs(uint32_t e, void *tx, void *rx)  /* host endpoint e's DMA buffers (EP4's registers are apart) */
{
    if (e == 4u) {
        fm1_usb_ep4_txbuf(tx);
        fm1_usb_ep4_rxbuf(rx);
    } else {
        fm1_usb_ep_txbuf(e, tx);
        fm1_usb_ep_rxbuf(e, rx);
    }
}
static void uh_ep_send(uint32_t e, void *p, uint32_t n)
{
    if (e == 4u) fm1_usb_ep4_send(p, n);
    else fm1_usb_ep_send(e, p, n);
}

/* a string descriptor (UTF-16) as up to UH_NAME capitals and digits, the rest as single spaces ("Digitone" DIGITONE) */
static void uh_name(char *nm, const uint8_t *sd, uint32_t n)   /* (up to UH_NAME_READ) */
{
    uint32_t i, k = 0, c;
    if (n > sd[0]) n = sd[0];
    for (i = 2; i + 1u < n && k < UH_NAME_READ; i += 2u) {
        c = (uint32_t)(sd[i] | sd[i + 1] << 8);
        if (c >= 'a' && c <= 'z') c -= 32u;
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) c = ' ';
        if (c == ' ' && (!k || nm[k - 1] == ' ')) continue;
        nm[k++] = (char)c;
    }
    while (k && nm[k - 1] == ' ') k--;
    nm[k] = 0;
}

/* a name longer than UH_NAME loses its first words while it has more ("ELEKTRON DIGITONE": DIGITONE, the maker's name
 * first, the model last), then is cut; into d (UH_NAME + 1) */
static void uh_name_fit(char *d, const char *nm)
{
    uint32_t n = 0, k;
    while (nm[n]) n++;
    for (k = 0; n > UH_NAME && k < n && nm[k] != ' '; k++)
        ;
    if (n > UH_NAME && k < n) nm += k + 1u;             /* (one word less) */
    for (n = 0; nm[n]; n++) ;
    if (n > UH_NAME && nm[0]) {                         /* (still long and another word: again) */
        for (k = 0; k < n && nm[k] != ' '; k++) ;
        if (k < n) nm += k + 1u;
    }
    for (k = 0; nm[k] && k < UH_NAME; k++) d[k] = nm[k];
    while (k && d[k - 1] == ' ') k--;
    d[k] = 0;
}

#if UH_TOGGLE_TEST
/* slot s's turn (INDEX its endpoint's, nothing under way there): the buffers, the target endpoints and the toggles its,
 * if another device had them last */
static void uh_ep_take(uh_dev_t *d, uint32_t s)
{
    uint32_t e = UH_EP(s);
    if (uh_own[e] == s + 1u) return;
    uh_own[e] = (uint8_t)(s + 1u);
    uh_ep_bufs(e, uh_txb[s], uh_rxb[s]);
    if (d->in_ep) {
        sie_wr(S_RXTYPE, 2u << 4 | d->in_ep);
        if (uh_tg.rx_wr) {                              /* (else this endpoint's IN is this device's alone: as it is) */
            if (d->rx_tog) uh_rx_tog1();
            else sie_wr(S_RXCSR1, 0x80u);
        }
    }
    if (d->out_mps) {
        sie_wr(S_TXTYPE, 2u << 4 | d->out_ep);
        d->dum = 0;
        if (d->tx_tog && uh_tg.tx_wr) uh_tx_tog1();
        else {
            sie_wr(S_TXCSR1, 0x40u);
            d->dum = d->tx_tog;
        }
    }
}
/* after a packet: the toggle counted, and the SIE's the same? */
static void uh_tog_tx(uh_dev_t *d)
{
    d->n_out++;
    d->tx_tog ^= 1u;
    if (uh_tg.tx_ok && (sie_rd(S_TXCSR2) & 1u) != d->tx_tog) uh_tg.diff++;
}
static void uh_tog_rx(uh_dev_t *d)
{
    d->n_in++;
    d->rx_tog ^= 1u;
    if (uh_tg.rx_ok && (sie_rd(S_RXCSR2) >> 1 & 1u) != d->rx_tog) uh_tg.diff++;
}
#endif

static void uh_mo_tail(void)                            /* the queue's end: the place of the device furthest behind */
{
    uint32_t s, r = mo_w;
    for (s = 0; s < UH_DEVS; s++)
        if (uh_d[s].addr && UH_MIDI_OUT(uh_d[s]) && (int32_t)(uh_d[s].rk - r) < 0) r = uh_d[s].rk;
    RING_PUBLISH();
    mo_r = r;
}

/* midi_out.c mo_unsent: the first event no device has taken or passed (the queue before it is read, so not resorted) */
static uint32_t uh_unsent(void)
{
    uint32_t s, u = mo_r, x;
    for (s = 0; s < UH_DEVS; s++)
        if (uh_d[s].addr && UH_MIDI_OUT(uh_d[s])) {
            x = uh_d[s].busy & 1u || uh_d[s].held ? uh_d[s].rk_end : uh_d[s].rk;
            if ((int32_t)(x - u) > 0) u = x;
        }
    return u;
}

static void uh_any(void)                                /* the host's summary: running, the largest OUT packet (0: no
                                                         * device to send to), the first device's IN */
{
    uint32_t s, run = 0, out = 0, in = 0;
    for (s = 0; s < UH_DEVS; s++)
        if (uh_d[s].addr) {
            run = 1;
            if (UH_MIDI_OUT(uh_d[s]) && uh_d[s].out_mps > out) out = uh_d[s].out_mps;
            if (!in) in = uh_d[s].in_ep;
        }
    uh.out_mps = (uint8_t)out;
    uh.in_ep = (uint8_t)in;
    if (!run) {
        uh.run = 0;
        uh_cur = 0xFFu;
    }
    uh_mo_tail();
}

/* the device in port p (DEV p + 1), playing: its slot; UH_DEVS none */
static uint32_t uh_port_slot(uint32_t p)
{
    uint32_t s;
    for (s = 0; s < UH_DEVS && !(uh_d[s].addr && uh_d[s].lp == p); s++) ;
    return s;
}
#if (defined(TESSERA_MIDI_ONLY) && TESSERA_MIDI_ONLY) || defined(UH_NAME8_TEST)
/* a device's name in 8 letters for the pages: longer, it loses a last word MKII / MK2 / MK1 / MKI, then its first words
 * while it has more ("ANALOG RYTM MKII": RYTM, Theo 2026-12-04, not ANALOG R), then is cut; into b (9); its length */
static uint32_t uh_name8(char *b, const char *nm)
{
    uint32_t n, k, e;
    for (n = 0; nm[n]; n++) ;
    if (n > 8u) {                                       /* (a mark as the last word: MK1, MK2, MKI, MKII) */
        for (k = n; k && nm[k - 1] != ' '; k--) ;
        if (k && n - k >= 3u && n - k <= 4u && nm[k] == 'M' && nm[k + 1u] == 'K' &&
            (nm[k + 2u] == '1' || nm[k + 2u] == '2' || nm[k + 2u] == 'I') &&
            (n - k == 3u || (nm[k + 2u] == 'I' && nm[k + 3u] == 'I')))
            n = k - 1u;
    }
    while (n > 8u) {                                    /* (the first word off, while another with a letter follows:
                                                         * "SUBSEQUENT 37" stays SUBSEQUE, not 37) */
        uint32_t al = 0;
        for (k = 0; k < n && nm[k] != ' '; k++) ;
        for (e = k + 1u; e < n; e++) al |= nm[e] >= 'A' && nm[e] <= 'Z';
        if (k >= n || !al) break;
        nm += k + 1u, n -= k + 1u;
    }
    for (e = 0; e < n && e < 8u; e++) b[e] = nm[e];
    while (e && b[e - 1] == ' ') e--;
    b[e] = 0;
    return e;
}
#endif
/* the ports' names for the pages (params.c tm_dev_nm): the device's while it plays, in 8 letters (uh_name8), else DEV
 * n */
static void uh_names(void)
{
#if defined(TESSERA_MIDI_ONLY) && TESSERA_MIDI_ONLY
    uint32_t p, s, k;
    for (p = 0; p < UH_DEVS; p++) {
        char *b = tm_dev_nm[p];
        s = uh_port_slot(p);
        if (s < UH_DEVS && uh_d[s].name[0]) {
            k = uh_name8(b, uh_d[s].name);
        } else {
            for (k = 0; k < 4u; k++) b[k] = "DEV "[k];
            b[k++] = (char)('1' + p);
        }
        b[k] = 0;
    }
#endif
}
/* FX > DEVICES: ports a and b swap their devices (those playing at once); a port whose device is away forgets it */
static void uh_port_swap(uint32_t a, uint32_t b)
{
    uint32_t s, t;
    a %= UH_DEVS, b %= UH_DEVS;
    t = uh_mid[a], uh_mid[a] = uh_mid[b], uh_mid[b] = t;
    for (s = 0; s < UH_DEVS; s++)
        if (uh_d[s].addr) uh_d[s].lp = (uint8_t)(uh_d[s].lp == a ? b : uh_d[s].lp == b ? a : uh_d[s].lp);
    uh_names();
}
static void uh_port_forget(uint32_t p)
{
    if (uh_port_slot(p % UH_DEVS) == UH_DEVS) uh_mid[p % UH_DEVS] = 0;
}

/* a device configured at addr, at `at`, identity id: a free slot and its endpoint started, and a port (the one it had,
 * else one never used, else one whose device is away). Its slot + 1; 0: all four in use (it is left alone) */
static uint32_t uh_dev_add(uint8_t addr, uint8_t at, const uh_midi_t *m, uint32_t id, const char *nm, uint32_t cdc)
{
    uint32_t s, k, e, p = UH_DEVS;
    uh_dev_t *d = 0;
    for (s = 0; s < UH_DEVS && !d; s++)
        if (!uh_d[s].addr) d = &uh_d[s];
    if (!d) return 0;
    for (k = 0; k < 3u && p == UH_DEVS; k++)
        for (s = 0; s < UH_DEVS && p == UH_DEVS; s++)
            if (uh_port_slot(s) == UH_DEVS && (k == 0u ? id && uh_mid[s] == id : k == 1u ? !uh_mid[s] : 1)) p = s;
    s = (uint32_t)(d - uh_d);
    e = UH_EP(s);
    uh_sie_take();
    *d = (uh_dev_t){.addr = addr, .at = at, .in_ep = m->in_ep, .out_ep = m->out_ep, .id = id, .lp = (uint8_t)p};
    d->out_mps = (uint8_t)(m->out_ep ? (m->out_mps < 64u ? m->out_mps : 64u) : 0u);
#if UH_TOGGLE_TEST
    if (!uh.run) uh_tog_probe();
    if (s == 1u && !uh_tg.rx_wr) d->in_ep = 0;          /* (OUT only: EP1's IN is slot 0's) */
    uh_own[e] = 0;                                      /* (set again on the next turn, whoever's) */
#endif
    d->rk = d->rk_end = mo_w;                           /* (what is queued already is not its) */
    uh_name_fit(d->name, nm);
#if UH_CDC
    d->cdc = (uint8_t)cdc;
    if (cdc == UH_CROW) uh_crow = (uint8_t)(s + 1u);
#else
    (void)cdc;
#endif
    uh_mid[p] = id;
    uh_names();
    sie_wr(S_INDEX, e);
    uh_ep_bufs(e, uh_txb[s], uh_rxb[s]);
    if (d->in_ep) {
        sie_wr(S_RXMAXP, 0xFF);
        sie_wr(S_RXCSR1, 0x90);                         /* clear data toggle, flush */
        sie_wr(S_RXCSR2, 0);
        sie_wr(S_RXTYPE, 2u << 4 | m->in_ep);           /* (bulk, whatever it lists: the turns need its NAK limit) */
        sie_wr(S_RXINTERVAL, UH_NAK_RX);
    }
    if (m->out_ep) {
        sie_wr(S_TXMAXP, 0xFF);
        sie_wr(S_TXCSR1, 0x48);                         /* ClrDataTog | FlushFIFO, only at endpoint start */
        sie_wr(S_TXCSR2, 0x20);                         /* MODE: TX half of a bidirectional endpoint */
        sie_wr(S_TXTYPE, 2u << 4 | m->out_ep);
        sie_wr(S_TXINTERVAL, UH_NAK_TX);
    }
    fm1_usb_ep_enable(1u << e);
    uh.errors = 0;
    uh.fault = 0;
    RING_PUBLISH();
    uh.run = 1;
    uh_any();
    uh_sie_give();
    return s + 1u;
}

/* main loop: slot s's device is gone; the notes it played in are let go (as after an input overflow) */
static void uh_dev_drop(uint32_t s)
{
    uh_sie_take();
    sie_wr(S_INDEX, UH_EP(s));
    if (uh_d[s].out_mps) sie_wr(S_TXCSR1, 0x08u);       /* (flushed: nothing more goes to its address) */
    if (uh_d[s].in_ep) sie_wr(S_RXCSR1, 0x10u);
#if UH_CDC
    if (uh_d[s].cdc == UH_CROW) uh_crow = 0;
#endif
    uh_d[s].addr = 0;
    uh_d[s].busy = uh_d[s].held = uh_d[s].dead = 0;
    uh_names();
    uh_any();
    midi_in_overflow = 1;
    uh_sie_give();
}

static void uh_devs_at(uint32_t h, uint32_t p)          /* what hung on port p of hub h is gone (or reset next) */
{
    uint32_t s, at = (h + 1u) << 4 | p;
    for (s = 0; s < UH_DEVS; s++)
        if (uh_d[s].addr && (uh_d[s].at == at || (!h && uh_dg.ports[1] && uh_dg.up[1] == p && uh_d[s].at >> 4 == 2u)))
            uh_dev_drop(s);
}

static void uh_dev_reap(void)                           /* main loop: the devices TIMER5 gave up on */
{
    uint32_t s;
    for (s = 0; s < UH_DEVS; s++)
        if (uh_d[s].addr && uh_d[s].dead) {
            if (!uh_d[s].at) {                          /* (on the port itself: no hub to find it again, so the bus
                                                         * is reset and scanned, as with one device) */
                uh.fault = 1;
                return;
            }
            uh_dev_drop(s);
            uh.msg = UH_MSG_LOST;
        }
}

/* the device just configured at addr (uh_probe): its identity and name, then a slot. cdc: a serial device, taken only
 * when it is crow (its product string "crow: telephone line"; its VID:PID is ST's, shared) or a grid (its product
 * string "monome": a monome grid, an OXI One in grid mode, 28E9:1111) and none of its kind is in use yet: 1 taken */
static int uh_dev_found(uint8_t addr, uint8_t mps, uint8_t at, const uh_midi_t *m, uint32_t cdc)
{
    uint8_t dd[18], sd[2 + 2 * UH_NAME_READ];
    char nm[UH_NAME_READ + 1] = "";
    uint32_t id = 0;
    int r;
    if (uh_ctl(addr, 0x80, 6, 0x0100, 0, 18, dd, mps) >= 18) {   /* GET_DESCRIPTOR(device), whole */
        id = (uint32_t)(dd[8] | dd[9] << 8) << 16 | (uint32_t)(dd[10] | dd[11] << 8);
        if (dd[15] && (r = uh_ctl(addr, 0x80, 6, (uint16_t)(0x0300u | dd[15]), 0x0409, sizeof sd, sd, mps)) > 2)
            uh_name(nm, sd, (uint32_t)r);               /* (its product string, US English) */
    }
#if UH_CDC
    if (cdc) {
        uh_midi_t c = {.in_ep = m->c_in, .out_ep = m->c_out, .out_mps = m->c_mps};
        if (uh_crow || nm[0] != 'C' || nm[1] != 'R' || nm[2] != 'O' || nm[3] != 'W') return 0;
        return uh_dev_add(addr, at, &c, id, "CROW", UH_CROW) != 0;
    }
#endif
    return uh_dev_add(addr, at, m, id, nm, cdc) != 0;
}
#endif

/* ---------------------------------------------------- enumeration --- */
static int uh_hub_probe(uint8_t h, uint8_t up, uint8_t addr, uint8_t mps, uint8_t cfgval, uh_midi_t *m);

/* The device at address 0 (just reset), `depth` hubs down (`up`: the hub port it is on): give it an address, read its
 * configuration, and if it has a USB-MIDI streaming interface select it; a hub is followed while a slot is free.
 * A UH_R_*: UH_R_MIDI found, else what stopped it. uh.cls: the device's class (9 for a hub, after its ports). */
static int uh_probe(uint8_t depth, uint8_t up, uh_midi_t *m)
{
    uint8_t d8[8], c9[9], mps, addr = uh.next_addr++;
    uint32_t total;
    uh_desc_t walk;
    int r;
    uh.cls = 0;
    r = uh_ctl(0, 0x80, 6, 0x0100, 0, 8, d8, 8);        /* GET_DESCRIPTOR(device), first 8 bytes */
    if (r < 8)
        return UH_R_DESC;
    mps = d8[7] == 16u || d8[7] == 32u || d8[7] == 64u ? d8[7] : 8u;
    uh.cls = d8[4];
    if (uh_ctl(0, 0x00, 5, addr, 0, 0, 0, mps) < 0)     /* SET_ADDRESS */
        return UH_R_ADDR;
    uh_wait(10);                                        /* the device settles to its new address */
    r = uh_ctl(addr, 0x80, 6, 0x0200, 0, 9, c9, mps);
    if (r < 9)
        return UH_R_CFG;
    total = (uint32_t)(c9[2] | c9[3] << 8);             /* the whole configuration, walked as it arrives (upstream
                                                         * 3b64dcf: an audio+MIDI device lists MIDI last, past 320 B) */
    uh_desc_start(&walk, m);
    if (total > 9u && uh_xfer(addr, 0x80, 6, 0x0200, 0, (uint16_t)total, 0, &walk, mps) < 9)
        return UH_R_CFG;
    if (!uh.cls)                                        /* class 0: the first interface's */
        uh.cls = walk.if_cls;
#if UH_MS_DIAG
    if (walk.ms && !m->found) {                         /* (ABOUT's MS line: what its unusable MIDI interface lists) */
        uh_dg.ms = 1;
        uh_dg.ms_proto = walk.ms_proto;
        uh_dg.ms_n = walk.ms_n;
        memcpy(uh_dg.ms_ea, walk.ms_ea, sizeof uh_dg.ms_ea);
        memcpy(uh_dg.ms_type, walk.ms_type, sizeof uh_dg.ms_type);
        memcpy(uh_dg.ms_mps, walk.ms_mps, sizeof uh_dg.ms_mps);
    }
#endif
    if (d8[4] == 9u) {                                  /* a hub */
        r = depth < UH_HUBS && !uh.hub[depth].addr ? uh_hub_probe(depth, up, addr, mps, c9[5], m) : UH_R_DEEP;
        uh.cls = 9;                                     /* (its ports' probes set it too) */
        return r;
    }
    if (!m->found) {
#if UH_CDC                                              /* (crow: its configuration, then its slot; CDC's line coding
                                                         * is not needed: crow ignores it) */
        if (m->c_in && m->c_out && !uh_crow && uh_ctl(addr, 0x00, 9, m->cfg, 0, 0, 0, mps) >= 0 &&
            uh_dev_found(addr, mps, depth ? (uint8_t)(depth << 4 | up) : 0u, m, 1)) {
            uh.dev = addr;
            return UH_R_MIDI;
        }
#endif
        return UH_R_NOMIDI;
    }
    if (uh_ctl(addr, 0x00, 9, m->cfg, 0, 0, 0, mps) < 0)   /* SET_CONFIGURATION */
        return UH_R_SETCFG;
    if (m->alt && uh_ctl(addr, 0x01, 11, m->alt, m->iface, 0, 0, mps) < 0)   /* SET_INTERFACE */
        return UH_R_SETCFG;
#if UH_MULTI
    uh_dev_found(addr, mps, depth ? (uint8_t)(depth << 4 | up) : 0u, m, 0);   /* (started now: the others play on) */
#endif
    uh.dev = addr;
    return UH_R_MIDI;
}

/* Reset downstream port p of hub h: 0 when it is enabled at full speed, else UH_R_RESET, UH_R_ENABLE, UH_R_LOW */
static int uh_port_reset(uint8_t h, uint8_t p)
{
    uint8_t b[4], addr = uh.hub[h].addr, mps = uh.hub[h].mps;
    uint32_t t;
    if (uh_ctl(addr, 0x23, 3, 4, p, 0, 0, mps) < 0)    /* SET_FEATURE(PORT_RESET) */
        return UH_R_RESET;
    t = fm1_ms;
    for (;;) {
        if (uh_ctl(addr, 0xA3, 0, 0, p, 4, b, mps) >= 4 && (b[2] & 0x10u))   /* C_PORT_RESET */
            break;
        if (fm1_ms - t > 500u)
            return UH_R_RESET;
        uh_wait(10);
    }
    uh_ctl(addr, 0x23, 1, 20, p, 0, 0, mps);            /* CLEAR_FEATURE(C_PORT_RESET) */
    if (uh_ctl(addr, 0xA3, 0, 0, p, 4, b, mps) < 4)
        return UH_R_ENABLE;
    uh.port_st = (uint16_t)(b[0] | b[1] << 8);
    if (!(b[0] & 0x02u))                                /* enabled? */
        return UH_R_ENABLE;
    if (b[1] & 0x02u)                                   /* low speed, known for sure after the reset */
        return UH_R_LOW;
    uh_wait(20);                                        /* reset recovery */
    return 0;
}

/* A failure that a control transfer stopped: keep that transfer's error for ABOUT */
static void uh_dg_err(int r)
{
    if (uh.err && (r == UH_R_RESET || r == UH_R_ENABLE || (r >= UH_R_DESC && r <= UH_R_CFG) || r == UH_R_SETCFG ||
                   r == UH_R_HUBFAIL)) {
        uh_dg.err = uh.err;
        uh_dg.err_csr = uh.err_csr;
        uh_dg.err_addr = uh.err_addr;
    }
}

/* Probe only port p of hub h (status st); keep the hubs and the other devices configured, and note what was found.
 * Each port reuses its address on reconnect (hub 0's ports 2..8, hub 1's 9..15), so repeated hot-plugs cannot
 * exhaust the USB address space. A low-speed device is not probed: behind a hub it needs PRE packets, which the
 * SIE does not send. A UH_R_*. */
static int uh_hub_port_probe(uint8_t h, uint8_t p, uint32_t st, uh_midi_t *m)
{
    int r;
    uh.cls = 0;
    uh.err = 0;
    uh.port_st = (uint16_t)st;
    if (!h && uh_dg.ports[1] && uh_dg.up[1] == p) {     /* hub 1 hung here: it is gone, or reset below */
        uh.hub[1].addr = 0;
        uh_dg.ports[1] = 0;
    }
    r = !(st & 0x0001u) ? UH_R_EMPTY : st & 0x0200u ? UH_R_LOW : uh_port_reset(h, p);
    if (!r) {
#if UH_MULTI
        uint16_t st0 = uh.port_st;                      /* (a hub here: its own ports' probes set it) */
#endif
        uh.next_addr = (uint8_t)(UH_FIRST_ADDR + h * UH_HUB_PORTS + p);
        r = uh_probe((uint8_t)(h + 1u), p, m);
#if UH_MULTI
        uh.port_st = st0;
#endif
    }
    uh_dg_err(r);
    uh_dg.res[h][p - 1u] = (uint8_t)(uh.cls == 9u && r == UH_R_MIDI ? UH_R_HUB : r);
    uh_dg.cls[h][p - 1u] = uh.cls;
    uh_dg.st[h][p - 1u] = uh.port_st;
    uh.dg_n++;
    return r;
}

/* Read and acknowledge connection changes, including disconnects and unsupported devices. An unresponsive
 * hub is left alone (with the hub behind it) until root unplug/replug, rather than repeating a blocking control
 * timeout forever. */
static int uh_hub_status(uint8_t h, uint8_t p, uint8_t *b)
{
    uint8_t addr = uh.hub[h].addr, mps = uh.hub[h].mps;
    if (uh_ctl(addr, 0xA3, 0, 0, p, 4, b, mps) < 4 ||
        ((b[2] & 1u) && uh_ctl(addr, 0x23, 1, 16, p, 0, 0, mps) < 0)) {
        uh.hub[h].addr = 0;
        if (!h)
            uh.hub[1].addr = 0;
        return 0;
    }
    return 1;
}

/* Configure and power hub h once (hub 1 on hub 0's port up) and probe its ports until a MIDI device: UH_R_MIDI,
 * UH_R_HUB (none found) or UH_R_HUBFAIL. After the scan, idle polling uses connection-change bits. */
static int uh_hub_probe(uint8_t h, uint8_t up, uint8_t addr, uint8_t mps, uint8_t cfgval, uh_midi_t *m)
{
    uint8_t b[16], ports, p;                            /* (the hub descriptor is 9 bytes with <= 7 ports) */
    uint32_t good;
#if UH_MULTI
    uint32_t found = 0;                                 /* (every port: each MIDI device gets a slot) */
#endif
    if (uh_ctl(addr, 0x00, 9, cfgval, 0, 0, 0, mps) < 0)
        return UH_R_HUBFAIL;
    if (uh_ctl(addr, 0xA0, 6, 0x2900, 0, 9, b, mps) < 7)   /* hub descriptor */
        return UH_R_HUBFAIL;
    ports = b[2] > UH_HUB_PORTS ? (uint8_t)UH_HUB_PORTS : b[2];
    good = (uint32_t)b[5] * 2u;                         /* bPwrOn2PwrGood, in 2 ms */
    for (p = 1; p <= ports; p++)
        uh_ctl(addr, 0x23, 3, 8, p, 0, 0, mps);         /* SET_FEATURE(PORT_POWER) */
    uh_wait((good < 100u ? 100u : good) + 100u);        /* power good, then the devices announce themselves */
    uh.hub[h] = (uh_hub_t){addr, mps, ports, up};
    uh.hub_poll_ms = fm1_ms;
    uh_dg.ports[h] = ports;
    uh_dg.nbr[h] = b[2];
    uh_dg.up[h] = up;
    memset(uh_dg.res[h], 0, sizeof uh_dg.res[h]);
    for (p = 1; p <= ports; p++) {
        if (!uh_hub_status(h, p, b))
            return UH_R_HUBFAIL;
        if (uh_hub_port_probe(h, p, (uint32_t)(b[0] | b[1] << 8), m) == UH_R_MIDI)
#if UH_MULTI
            found = 1;
#else
            return UH_R_MIDI;
#endif
    }
#if UH_MULTI
    if (found) return UH_R_MIDI;
#endif
    return UH_R_HUB;
}

/* the next hub port the idle poll reads (uh.poll_hub, uh.poll_port), 0 when no hub answers */
static int uh_poll_next(void)
{
    uint32_t k;
    for (k = 0; k < UH_HUBS * UH_HUB_PORTS; k++) {
        if (++uh.poll_port > UH_HUB_PORTS) {
            uh.poll_port = 1;
            uh.poll_hub = (uint8_t)((uh.poll_hub + 1u) % UH_HUBS);
        }
        if (uh.hub[uh.poll_hub].addr && uh.poll_port <= uh.hub[uh.poll_hub].ports)
            return 1;
    }
    return 0;
}

static void uh_hubs_off(void)
{
    uint32_t h;
    for (h = 0; h < UH_HUBS; h++)
        uh.hub[h].addr = 0;
}

static int uh_dg_low(void)                              /* the last scan met a low-speed device */
{
    uint32_t h, p;
    if (uh_dg.root == UH_R_LOW)
        return 1;
    for (h = 0; h < UH_HUBS; h++)
        for (p = 0; p < uh_dg.ports[h]; p++)
            if (uh_dg.res[h][p] == UH_R_LOW)
                return 1;
    return 0;
}

static char *uh_put(char *d, const char *s)
{
    while (*s)
        *d++ = *s++;
    *d = 0;
    return d;
}

static char *uh_hex(char *d, uint32_t v, uint32_t digits)
{
    static const char HEX[] = "0123456789ABCDEF";
    while (digits--)
        *d++ = HEX[v >> digits * 4u & 15u];
    *d = 0;
    return d;
}

static int uh_res_text(char *d, uint32_t r, uint32_t cls)   /* the result, and the class once it was read */
{
    static const char *const RES[] = {"", "EMPTY", "LOW SPEED", "RESET FAIL", "NOT ENABLED", "NO ANSWER",
                                      "ADDRESS FAIL", "CONFIG FAIL", "NO MIDI", "SET CFG FAIL", "HUB", "HUB FAIL",
                                      "HUB SKIPPED", "MIDI", "?", "?"};
    d = uh_put(d, RES[r & 15u]);
    if (r >= UH_R_ADDR) {                               /* (the device descriptor was read) */
        *d++ = ' ';
        uh_hex(d, cls, 2);
    }
    return 1;
}

/* ABOUT's USB HOST lines (ui_menu.c): line i of the last scan into b (24 bytes), 0 past the last.
 *   ROOT FS HUB 09        the device on the port: the result and its class (hex)
 *   TRY 1, LINE D+        the probe's try (UH_ROOT_TRIES), D+ / D- before the reset
 *   DEVCTL 5D POWER 00    DEVCTL before the reset, POWER after it
 *   ERR CSR0 10           the transfer behind the last failure, if any: CSR0,
 *   @0 SETUP NO REPLY     its address, stage and kind (NO REPLY, STALL, TIMEOUT)
 *   HUB 1: 4 PORTS        each hub, with its own port count (HUB 2 (P2): on hub 1's port 2), then its ports:
 *   P2 0103 NO MIDI 08    the port, wPortStatus in hex (1 connected, 2 enabled, 100 powered, 200 low speed, 400 high
 *                         speed), the result, the class. Ports not reached (a MIDI device was found before) left out.
 *   MS 0 IN B100 OUT B100 (Tessera MIDI) a MIDI streaming interface that could not be used (#1110): its protocol, then its first two endpoints
 *                         as listed: direction, B bulk / I interrupt / S isochronous, wMaxPacketSize in decimal */
#if UH_TOGGLE_TEST
static char *uh_dec(char *d, uint32_t v)                /* 0..9999 (more: 9999) */
{
    uint32_t k = 1000;
    if (v > 9999u) v = 9999u;
    while (k > 1u && v < k) k /= 10u;
    for (; k; k /= 10u) *d++ = (char)('0' + v / k % 10u);
    *d = 0;
    return d;
}
/* the toggle test's lines, above the scan's (23 characters at most):
 *   TOGGLE OUT YES IN YES  the toggles can be written (the probe)
 *   OUT 20 21 21 20        CSR2 as read back (uh_tog_probe)
 *   IN 00 02 02 00
 *   SHARE OUT WR IN WR     how EP1 is shared: WR written, DUMMY, NO (slot 1 sends nothing in)
 *   DIFF 0 LATE 0
 *   DUMMIES 0              (only where they are used)
 *   EP1 DEV1 O 120 I 8     each device on EP1: packets out and in */
static int uh_tog_line(uint32_t i, char *b)
{
    uint32_t k;
    char *d;
    switch (i) {
    case 0:
        d = uh_put(b, uh_tg.tx_ok ? "TOGGLE OUT YES" : "TOGGLE OUT NO");
        uh_put(d, uh_tg.rx_ok ? " IN YES" : " IN NO");
        return 1;
    case 1:
    case 2:
        d = uh_put(b, i == 1u ? "OUT" : "IN");
        for (k = 0; k < 4u; k++) d = uh_hex(uh_put(d, " "), i == 1u ? uh_tg.tx[k] : uh_tg.rx[k], 2);
        return 1;
    case 3:
        d = uh_put(b, uh_tg.tx_wr ? "SHARE OUT WR" : "SHARE OUT DUMMY");
        uh_put(d, uh_tg.rx_wr ? " IN WR" : " IN NO");
        return 1;
    case 4:
        d = uh_dec(uh_put(b, "DIFF "), uh_tg.diff);
        uh_dec(uh_put(d, " LATE "), uh_tg.late);
        return 1;
    case 5:
        uh_dec(uh_put(b, "DUMMIES "), uh_tg.dums);
        return 1;
    }
    i -= 6u;
    for (k = 0; k < 2u; k++)
        if (uh_d[k].addr && !i--) {
            d = uh_put(b, "EP1 DEV");
            *d++ = (char)('1' + uh_d[k].lp);
            d = uh_dec(uh_put(d, " O "), uh_d[k].n_out);
            uh_dec(uh_put(d, " I "), uh_d[k].n_in);
            return 1;
        }
    return 0;
}
#define UH_TOG_LINES (6u + (uh_d[0].addr != 0) + (uh_d[1].addr != 0))
#endif
static int uh_diag_line(uint32_t i, char *b)
{
    static const char *const LINE[] = {"NONE", "D-", "D+", "BOTH"};
    static const char *const STAGE[] = {"", "SETUP ", "DATA ", "STATUS "};
    static const char *const KIND[] = {"", "NO REPLY", "STALL", "TIMEOUT"};
    uint32_t n = 0, h, p;
    char *d;
    if (!uh_dg.root)
        return 0;
#if UH_TOGGLE_TEST
    if (uh_tog_line(i, b)) return 1;
    i -= UH_TOG_LINES;
#endif
    if (i == n++)
        return uh_res_text(uh_put(b, uh_dg.root == UH_R_LOW ? "ROOT " : "ROOT FS "), uh_dg.root, uh_dg.root_cls);
    if (i == n++) {
        d = uh_put(b, "TRY ");
        *d++ = (char)('0' + uh_dg.tries % 10u);
        d = uh_put(d, ", LINE ");
        uh_put(d, LINE[uh_dg.line & 3u]);
        return 1;
    }
    if (i == n++) {
        d = uh_hex(uh_put(b, "DEVCTL "), uh_dg.devctl, 2);
        uh_hex(uh_put(d, " POWER "), uh_dg.power, 2);
        return 1;
    }
    if (uh_dg.err && i == n++) {
        uh_hex(uh_put(b, "ERR CSR0 "), uh_dg.err_csr, 2);
        return 1;
    }
    if (uh_dg.err && i == n++) {
        d = uh_put(b, "@");
        if (uh_dg.err_addr >= 10u)
            *d++ = (char)('0' + uh_dg.err_addr / 10u % 10u);
        *d++ = (char)('0' + uh_dg.err_addr % 10u);
        d = uh_put(d, " ");
        d = uh_put(d, STAGE[uh_dg.err >> 2 & 3u]);
        uh_put(d, KIND[uh_dg.err & 3u]);
        return 1;
    }
    for (h = 0; h < UH_HUBS; h++) {
        if (!uh_dg.ports[h])
            continue;
        if (i == n++) {                                 /* the hub's own line */
            d = uh_put(b, "HUB ");
            *d++ = (char)('1' + h);
            if (h) {
                d = uh_put(d, " (P");
                *d++ = (char)('0' + uh_dg.up[h]);
                *d++ = ')';
            }
            d = uh_put(d, ": ");
            if (uh_dg.nbr[h] >= 100u)
                *d++ = (char)('0' + uh_dg.nbr[h] / 100u);
            if (uh_dg.nbr[h] >= 10u)
                *d++ = (char)('0' + uh_dg.nbr[h] / 10u % 10u);
            *d++ = (char)('0' + uh_dg.nbr[h] % 10u);
            uh_put(d, uh_dg.nbr[h] == 1u ? " PORT" : " PORTS");
            return 1;
        }
        for (p = 0; p < uh_dg.ports[h]; p++)
            if (uh_dg.res[h][p] && i == n++) {
                d = uh_put(b, "P");
                *d++ = (char)('1' + p);
                *d++ = ' ';
                d = uh_hex(d, uh_dg.st[h][p], 4);
                return uh_res_text(uh_put(d, " "), uh_dg.res[h][p], uh_dg.cls[h][p]);
            }
    }
#if UH_MS_DIAG
    if (uh_dg.ms && i == n++) {
        d = uh_put(b, "MS ");
        *d++ = (char)('0' + uh_dg.ms_proto % 10u);
        for (h = 0; h < uh_dg.ms_n && h < 2u; h++) {
            uint32_t v = uh_dg.ms_mps[h] & 0x7FFu, k = 100;   /* (999 at most: 22 chars) */
            v = v > 999u ? 999u : v;
            d = uh_put(d, uh_dg.ms_ea[h] & 0x80u ? " IN " : " OUT ");
            *d++ = "CSBI"[uh_dg.ms_type[h] & 3u];
            while (k > 1u && v < k)
                k /= 10u;
            for (; k; k /= 10u)
                *d++ = (char)('0' + v / k % 10u);
        }
        *d = 0;
        return 1;
    }
#endif
#if UH_MULTI
    for (h = 0; h < UH_DEVS; h++) {                     /* the devices playing: DEV n and its name, then VID:PID */
        if (!uh_d[h].addr) continue;
        if (i == n++) {
            d = uh_put(b, "DEV ");
            *d++ = (char)('1' + uh_d[h].lp);
            *d++ = ' ';
            uh_put(d, uh_d[h].name[0] ? uh_d[h].name : "MIDI");
            return 1;
        }
        if (i == n++) {
            d = uh_hex(uh_put(b, "  ID "), uh_d[h].id >> 16, 4);
            *d++ = ':';
            uh_hex(d, uh_d[h].id & 0xFFFFu, 4);
            return 1;
        }
    }
#endif
    return 0;
}

#if !UH_MULTI
/* Host EP1 has independent RX/TX DMA slots. Both target endpoints belong to this device and alternate setting. */
static void uh_start_ep(const uh_midi_t *m)
{
    sie_wr(S_FADDR, uh.dev);
    sie_wr(S_INDEX, 1);
    uh.in_ep = m->in_ep;
    uh.out_mps = (uint8_t)m->out_mps;
    uh.tx_count = uh.tx_errors = 0;
    uh.line_idle = 0;
    if (m->in_ep) {
        fm1_usb_ep_rxbuf(1, uh_rx);
        sie_wr(S_RXMAXP, 0xFF);
        sie_wr(S_RXCSR1, 0x90);                         /* clear data toggle, flush */
        sie_wr(S_RXCSR2, 0);
        sie_wr(S_RXTYPE, (uint32_t)(m->in_type << 4 | m->in_ep));
        sie_wr(S_RXINTERVAL, m->in_type == 3u ? m->in_interval : 0u);
        sie_wr(S_RXCSR1, 0x20u);                        /* ReqPkt */
    }
    if (m->out_ep) {
        fm1_usb_ep_txbuf(1, ep1tx);
        sie_wr(S_TXMAXP, 0xFF);                         /* AC79 USB0's DMA maximum, as in the device driver */
        sie_wr(S_TXCSR1, 0x48);                         /* ClrDataTog | FlushFIFO, only at endpoint start */
        sie_wr(S_TXCSR2, 0x20);                         /* MODE: TX half of a bidirectional endpoint */
        sie_wr(S_TXTYPE, (uint32_t)(m->out_type << 4 | m->out_ep));
        sie_wr(S_TXINTERVAL, m->out_type == 3u ? m->out_interval : 0u);
    }
    fm1_usb_ep_enable(1u << 1);
    uh.errors = 0;
    uh.fault = 0;
    RING_PUBLISH();
    uh.run = 1;
}
#endif

/* Stop admitting output before discarding queued notes. The device cannot send the missing note-offs: the audio
 * ISR releases every MIDI-held note as after an input overflow (events_block; TRS-held ones too, which is rare). */
static void uh_session_end(void)
{
    uh.run = 0;
    uh.out_mps = 0;
    uh.tx_count = 0;
#if UH_MULTI
    for (uint32_t s = 0; s < UH_DEVS; s++)              /* (every device: their slots wait for them) */
        uh_d[s].addr = uh_d[s].busy = uh_d[s].held = uh_d[s].dead = 0;
    uh_names();
#if UH_CDC
    uh_crow = 0;
#endif
#if UH_TOGGLE_TEST
    memset(uh_own, 0, sizeof uh_own);
#endif
    uh_cur = 0xFFu;
    uh_lock = uh_locked = 0;
#endif
    mo_r = mo_w;
    RING_PUBLISH();
    midi_in_overflow = 1;
}

/* the controller's port as a host with nothing attached yet */
static void uh_host_up(void)
{
    usb.timeouts = 0;
    fm1_usb_reset();
    uh_wait(25);
    fm1_usb_host_attach(ep0buf);
    uh_wait(25);
    sie_wr(S_INTRUSBE, 0);
    sie_wr(S_INTRTX1E, 0);
    sie_wr(S_INTRTX2E, 0);
    sie_wr(S_INTRRX1E, 0);
    sie_wr(S_INTRRX2E, 0);
    fm1_usb_ep_enable(0x1Fu);
    sie_wr(S_FADDR, 0);
    sie_wr(S_DEVCTL, 0x03u);                            /* session + host request */
    uh.seen = 0;
    uh.line_idle = 0;
    uh_hubs_off();
}

/* a device is on the line: reset the bus and find the MIDI endpoint */
static void uh_connect(void)
{
    uh_midi_t m;
    /* A root port reset lasts >= 50 ms (USB 2.0 TDRSTR); some hubs answer only after 400 ms of recovery, so each try
     * waits longer after it: 100, 200, 400, 800 ms (upstream 6e61576) */
    uint32_t reset = 50u, recover = 100u << uh.tries, power = uh.tries >= 2u ? 0x40u : 0u;   /* (the SDK's FUSB POWER) */
    int r;
    memset(&uh_dg, 0, sizeof uh_dg);
    uh.dg_n++;
    uh_dg.tries = (uint8_t)(uh.tries + 1u);
    uh_dg.line = (uint8_t)fm1_usb_line();
    uh_dg.devctl = (uint8_t)sie_rd(S_DEVCTL);
    uh_dg.power = (uint8_t)power;
    if (uh_dg.devctl & 0x20u) {                         /* low speed (FSDev is bit 6, LSDev bit 5) */
        uh_dg.root = UH_R_LOW;
        if (!uh.tried)
            uh.msg = UH_MSG_LOW;                        /* said once per attach, as NO MIDI is */
        uh.tried = 1;
        return;
    }
    sie_wr(S_POWER, 0x08u | power);                     /* bus reset */
    uh_wait(reset);
    sie_wr(S_POWER, power);
    uh_wait(recover);
    uh.next_addr = UH_FIRST_ADDR;
    uh_hubs_off();
    uh.err = 0;
    r = uh_probe(0, 0, &m);
    uh_dg_err(r);
    uh_dg.root = (uint8_t)(uh.cls == 9u && r == UH_R_MIDI ? UH_R_HUB : r);
    uh_dg.root_cls = uh.cls;
    if (r >= UH_R_DESC && r <= UH_R_CFG && uh.tries + 1u < UH_ROOT_TRIES) {
        uh.tries++;                                     /* no answer: a fresh SIE and a longer reset, as the SDK */
        uh_host_up();                                   /* (usb_host_mount) does, after 0.5, 1, 2 s */
        uh.retry_ms = fm1_ms + (250u << uh.tries);
        return;
    }
    if (r == UH_R_MIDI) {
#if UH_MULTI
        uh.msg = UH_MSG_MIDI;                           /* (each device started as found; the hubs polled on for more) */
        uh.tried = 1;
#else
        uh_start_ep(&m);
        uh.msg = UH_MSG_MIDI;
        uh.tried = 0;
#endif
    } else {
        if (!uh.tried)                                  /* said once per attach; LOW SPEED when that was behind */
            uh.msg = uh_dg_low() ? UH_MSG_LOW : UH_MSG_NOMIDI;   /* a hub too */
        uh.tried = 1;
    }
}

#if UH_MULTI
/* the hubs' ports, one each 100 ms (as uh_task's): a change drops what was there, then the port is probed again */
static void uh_mhub_tick(uint32_t now)
{
    uint8_t b[4], h, p;
    uh_midi_t m;
    int r;
    if ((uint32_t)(now - uh.hub_poll_ms) < 100u || !uh_poll_next())
        return;
    h = uh.poll_hub;
    p = uh.poll_port;
    uh.hub_poll_ms = now;
    if (!uh_hub_status(h, p, b) || !(b[2] & 1u))
        return;
    uh_devs_at(h, p);
    if (b[0] & 1u) {
        uh_wait(100);                                   /* newly attached device settles before port reset */
        if (!uh_hub_status(h, p, b))
            return;
    }
    r = uh_hub_port_probe(h, p, (uint32_t)(b[0] | b[1] << 8), &m);
    if (r == UH_R_MIDI) uh.msg = UH_MSG_MIDI;
    else if (r != UH_R_EMPTY) uh.msg = r == UH_R_LOW ? UH_MSG_LOW : UH_MSG_NOMIDI;
}
#endif

/* Main loop. The menu's USB HOST (uh.want) switches the port; as a host this finds and keeps a controller. */
static void uh_task(uint32_t now)
{
    if (uh.want != uh.on) {
        usb.up = 0;                                     /* TIMER5 leaves the SIE to this context */
        usb.config = 0;
        usb.suspended = 0;
        uh_session_end();
        uh.fault = 0;
        uh.tried = 0;
        if (uh.want) {
#if MELODEE_USB_AUDIO
            ua_hw_stop();
#endif
            usb.sx_on = 0;
            fm1_usb_off();
            uh.on = 1;
            uh.tries = 0;
#if UH_MULTI
#endif
            uh_host_up();
            uh.retry_ms = now;
            uh.msg = UH_MSG_ON;
        } else {
            uh.on = 0;
            fm1_usb_off();
            usb.retry_ms = now - 1000u;                 /* usb_retry makes the port a device again at once */
            uh.msg = UH_MSG_OFF;
        }
        return;
    }
    if (!uh.on)
        return;
    if (uh.fault) {                                     /* stall, or the controller stopped answering (TIMER5 cleared run) */
        uh_session_end();
        uh.fault = 0;
        uh.tries = 0;
#if UH_MULTI
        uh.tried = 0;                                   /* (the port scanned again: a device found leaves it 1) */
#endif
        uh_host_up();
        uh.retry_ms = now + 500u;
        uh.msg = UH_MSG_LOST;
        return;
    }
#if UH_MULTI
    uh_dev_reap();
    if (uh.run) {                                       /* (playing: the hubs polled for more, between the turns) */
        if ((int32_t)(now - uh.t_ms) >= 20) {
            uh.t_ms = now;
            uh_mhub_tick(now);
        }
        return;
    }
#else
    if (uh.run)
        return;
#endif
    if ((int32_t)(now - uh.t_ms) < 20 || (int32_t)(now - uh.retry_ms) < 0)
        return;
    uh.t_ms = now;
    if (!fm1_usb_line()) {
        uh.seen = 0;
        if (uh.line_idle < 5u) uh.line_idle++;
        if (uh.line_idle >= 5u) {                       /* debounce root disconnect while idle too */
            uh.tried = 0;
            uh.tries = 0;
            uh_hubs_off();
        }
        return;
    }
    uh.line_idle = 0;
#if UH_MULTI
    if (uh.tried) {
        uh_mhub_tick(now);
        return;
    }
#else
    if (uh.tried) {
        if ((uint32_t)(now - uh.hub_poll_ms) >= 100u && uh_poll_next()) {   /* one hub port each 100 ms */
            uint8_t b[4], h = uh.poll_hub, p = uh.poll_port;
            uh_midi_t m;
            int r;
            uh.hub_poll_ms = now;
            if (uh_hub_status(h, p, b) && (b[2] & 1u)) {   /* a connection change: the port again */
                if (b[0] & 1u) {
                    uh_wait(100);                      /* newly attached device settles before port reset */
                    if (!uh_hub_status(h, p, b))
                        return;
                }
                r = uh_hub_port_probe(h, p, (uint32_t)(b[0] | b[1] << 8), &m);
                if (r == UH_R_MIDI) {
                    uh_start_ep(&m);
                    uh.msg = UH_MSG_MIDI;
                    uh.tried = 0;
                } else if (r != UH_R_EMPTY) {
                    uh.msg = r == UH_R_LOW ? UH_MSG_LOW : UH_MSG_NOMIDI;
                }
            }
        }
        return;                                        /* direct failures wait for root unplug/replug */
    }
#endif
    if (uh.seen < 5u) {                                 /* 100 ms of a steady line before the bus reset */
        uh.seen++;
        return;
    }
    uh.seen = 0;
    uh_connect();
}

/* ------------------------------------------------------ TIMER5 ISR --- */
static void uh_fail(void)
{
    uh.run = 0;
    uh.fault = 1;
}

#if UH_MULTI
/* device s's events from its place: those not for it passed over; 1 when one waits (or its OUT was NAKed) */
static int uh_out_wants(uh_dev_t *d, uint32_t s)
{
    uint32_t c;
    (void)s;                                            /* (its port, d->lp, picks its events) */
    if (d->held) return 1;
#if UH_CDC
    if (d->cdc) return crow_wants();
#endif
    while (d->rk != mo_w) {
        c = midi_out_q[d->rk % MQ] >> 4 & 15u;
        if (!c || c >> d->lp & 1u) return 1;
        d->rk++;
    }
    return 0;
}

/* its next packet, from its place (cable 0 on the wire), or the one NAKed again: TxPktRdy */
static void uh_out_load(uh_dev_t *d, uint32_t s)
{
    uint32_t n = 0, i = d->rk, p, c;
    uint8_t *b = uh_txb[s];
#if UH_TOGGLE_TEST
    if (d->dum == 1u) {                                 /* (a DATA0 the device had already: ACKed, discarded; its real
                                                         * packet follows at the ACK, uh_mdone) */
        memset(b, 0, 4);
        d->dum = 2;
        d->rk_end = d->rk;
        d->tx_ms = fm1_ms;
        uh_tg.dums++;
        uh_ep_send(UH_EP(s), b, 4);
        d->busy |= 1u;
        sie_wr(S_TXCSR1, 0x01u);
        return;
    }
#endif
#if UH_CDC
    if (!d->held && d->cdc) {                           /* (crow: its lines, as many whole ones as fit) */
        n = crow_take(b, d->out_mps);
        d->tx_ms = fm1_ms;
        uh_ep_send(UH_EP(s), b, n);
    } else
#endif
    if (!d->held) {
        while (i != mo_w && n + 4u <= d->out_mps) {
            RING_PUBLISH();
            p = midi_out_q[i % MQ];
            c = p >> 4 & 15u;
            i++;
            if (c && !(c >> d->lp & 1u)) continue;
            p &= ~0xF0u;
            b[n] = (uint8_t)p;
            b[n + 1] = (uint8_t)(p >> 8);
            b[n + 2] = (uint8_t)(p >> 16);
            b[n + 3] = (uint8_t)(p >> 24);
            n += 4u;
        }
        d->rk_end = i;
        d->tx_ms = fm1_ms;
        uh_ep_send(UH_EP(s), b, n);
    }
    d->held = 0;
    d->busy |= 1u;
    sie_wr(S_TXCSR1, 0x01u);                            /* (NAKed before: the same FIFO and toggle again) */
}

/* the turn of device s (INDEX s + 1): done yet? A stall, too many errors or 500 ms on an OUT: dead */
static void uh_mdone(uh_dev_t *d, uint32_t s)
{
    uint32_t csr, n, i, p;
    if (d->busy & 1u) {
        csr = sie_rd(S_TXCSR1);
        if ((csr & 0x20u) || fm1_ms - d->tx_ms >= 500u) d->dead = 1;
        else if (csr & 0x04u) {                         /* Error: again, the same toggle */
            if (++d->tx_err >= UH_MAX_ERRORS) d->dead = 1;
            else sie_wr(S_TXCSR1, 0x01u);
        } else if (csr & 0x80u) {                       /* NAKed past the limit: the turn ends, the packet waits */
            d->busy &= (uint8_t)~1u;
            d->held = 1;
        } else if (!(csr & 0x03u)) {                    /* ACK */
            d->busy &= (uint8_t)~1u;
            d->tx_err = 0;
            d->rk = d->rk_end;
#if UH_TOGGLE_TEST
            if (d->dum == 2u) {
                d->dum = 0;
                uh_out_load(d, s);
            } else uh_tog_tx(d);
#endif
        }
    }
    if ((d->busy & 2u) && !d->dead) {
        csr = sie_rd(S_RXCSR1);
        if (csr & 0x40u) d->dead = 1;                   /* RxStall */
        else if (csr & 0x01u) {                         /* a packet */
            n = sie_rd(S_RXCOUNT1) | (sie_rd(S_RXCOUNT2) << 8);
            if (n > 64u) n = 64u;
            fm1_usb_rx_sync();
#if UH_CDC
            if (d->cdc) crow_in(uh_rxb[s], n);          /* (crow's text: its line reader) */
            else
#endif
            {
#ifndef MELODEE_LOADER
                if (MQ - (mi_w - mi_r) < EP1_ROOM) return;   /* ring too full: it waits, the turn with it */
#endif
                for (i = 0; i + 3u < n; i += 4u) {
                    p = uh_midi_ok((uint32_t)uh_rxb[s][i] | (uint32_t)uh_rxb[s][i + 1] << 8 |
                                   (uint32_t)uh_rxb[s][i + 2] << 16 | (uint32_t)uh_rxb[s][i + 3] << 24);
                    if (p) {
                        midi_enqueue(p | (uh_d[s].lp + 1u) << 4, 1u);   /* (its port in the cable bits) */
                        uh.events++;
                    }
                }
            }
            uh.pkts++;
            d->rx_err = 0;
            sie_wr(S_RXCSR1, 0x10u);                    /* release the packet */
            d->busy &= (uint8_t)~2u;
#if UH_TOGGLE_TEST
            uh_tog_rx(d);
#endif
        } else if (csr & 0x08u) {                       /* NAKed past the limit: nothing to say */
            sie_wr(S_RXCSR1, 0);
            d->busy &= (uint8_t)~2u;
        } else if (csr & 0x04u) {                       /* no answer: asked again on its next turn */
            if (++d->rx_err >= UH_MAX_ERRORS) d->dead = 1;
            sie_wr(S_RXCSR1, 0);
            d->busy &= (uint8_t)~2u;
        }
    }
    if (d->dead && d->busy) {                           /* (stopped: nothing more to its address) */
        if (d->busy & 1u) sie_wr(S_TXCSR1, 0x08u);
        if (d->busy & 2u) sie_wr(S_RXCSR1, 0x10u);
        d->busy = 0;
    }
}

static void uh_turn(uint32_t s, uint32_t out)
{
    uh_dev_t *d = &uh_d[s];
    if (s != uh_cur) {
        sie_wr(S_FADDR, d->addr);
        uh_cur = (uint8_t)s;
    }
    sie_wr(S_INDEX, UH_EP(s));
#if UH_TOGGLE_TEST
    uh_ep_take(d, s);
#endif
    if (out) uh_out_load(d, s);
    if (d->in_ep) {                                     /* (its IN too: the same address) */
        sie_wr(S_RXCSR1, 0x20u);                        /* ReqPkt */
        d->busy |= 2u;
        d->rx_ms = fm1_ms;
    }
}

/* another device than s wants the bus: an OUT waits for it, or it has an IN to ask */
static int uh_others(uint32_t s)
{
    uint32_t k;
    for (k = 0; k < UH_DEVS; k++) {
        uh_dev_t *d = &uh_d[k];
        if (k == s || !d->addr || d->dead) continue;
        if (d->in_ep || (d->out_mps && uh_out_wants(d, k))) return 1;
    }
    return 0;
}
#if UH_CDC
/* another device than s has an OUT waiting (crow's IN is called off for this only) */
static int uh_others_out(uint32_t s)
{
    uint32_t k;
    for (k = 0; k < UH_DEVS; k++) {
        uh_dev_t *d = &uh_d[k];
        if (k == s || !d->addr || d->dead) continue;
        if (d->out_mps && uh_out_wants(d, k)) return 1;
    }
    return 0;
}
#endif

static void uh_poll(void)                               /* TIMER5: the devices' turns */
{
    uint32_t i, s, busy = 0;
    uh_dev_t *d;
    if (!fm1_usb_line()) {
        if (++uh.line_idle >= 16u) uh_fail();           /* 8 ms with nothing on the line: the cable is out */
        return;
    }
    uh.line_idle = 0;
    for (s = 0; s < UH_DEVS; s++) {                     /* what is under way: done yet? */
        d = &uh_d[s];
        if (!d->busy) continue;
        sie_wr(S_INDEX, UH_EP(s));
        uh_mdone(d, s);
        busy |= d->busy;
    }
    uh_mo_tail();
    if (busy) {                                         /* (on the bus: only that device's OUT may join its IN) */
        s = uh_cur;
        if (s >= UH_DEVS || uh_d[s].busy != 2u || uh_d[s].dead) return;
        if (!uh_lock && uh_d[s].out_mps && (!uh_d[s].held || !uh_others(s)) && uh_out_wants(&uh_d[s], s)) {   /* (one
                                                         * NAKed: again, alone; else its next turn) */
            sie_wr(S_INDEX, UH_EP(s));
            uh_out_load(&uh_d[s], s);
            return;
        }
        if (fm1_ms - uh_d[s].rx_ms < UH_RX_MS || (!uh_lock && !uh_others(s))) return;
#if UH_CDC
        if (uh_d[s].cdc && !uh_lock && !uh_others_out(s) && fm1_ms - uh_d[s].rx_ms < UH_CROW_RX_MS) return;   /* (crow's
                                                         * IN stays asked: another device's OUT or a control transfer
                                                         * calls it off, a quiet MIDI device's IN only after
                                                         * UH_CROW_RX_MS. Called off every 1 ms, crow's text was lost:
                                                         * CROW IN's gates went missing, 2 in 3, with any other device
                                                         * on the hub, Theo 2026-12-08) */
#endif
        sie_wr(S_INDEX, UH_EP(s));                        /* its IN, quiet: called off, the bus for the others */
        sie_wr(S_RXCSR1, 0x10u);                        /* (ReqPkt cleared, the FIFO flushed) */
        sie_wr(S_RXCSR1, 0);
        uh_d[s].busy = 0;
#if UH_TOGGLE_TEST
        if (uh_tg.rx_ok && !uh_tg.diff && (sie_rd(S_RXCSR2) >> 1 & 1u) != uh_d[s].rx_tog) {
            uh_d[s].rx_tog ^= 1u;                       /* (a packet came as it was called off: the SIE knows) */
            uh_tg.late++;
        }
#endif
    }
    if (uh_lock) {                                      /* the main loop's control transfer */
        uh_locked = 1;
        return;
    }
    for (i = 1; i <= UH_DEVS; i++) {                    /* an OUT first, from the next device on */
        s = (uh_cur + i) % UH_DEVS;
        d = &uh_d[s];
        if (d->addr && !d->dead && d->out_mps && uh_out_wants(d, s)) {
            uh_turn(s, 1);
            return;
        }
    }
    for (i = 0; i < UH_DEVS; i++) {                     /* else the next device's IN */
        s = uh_rr++ % UH_DEVS;
        d = &uh_d[s];
        if (d->addr && !d->dead && d->in_ep) {
            uh_turn(s, 0);
            return;
        }
    }
}
#else
/* Retain ring slots and the DMA buffer until ACK. A NAK or transient error retries the same data toggle;
 * a stall, repeated errors or 500 ms without completion hands recovery to the main loop. Never wait here. */
static void uh_tx_poll(void)
{
    uint32_t csr = sie_rd(S_TXCSR1), n = 0;
    if (uh.tx_count) {
        if ((csr & 0x20u) || fm1_ms - uh.tx_ms >= 500u) {
            uh_fail();
            return;
        }
        if (csr & 0x84u) {                              /* Error / NAK timeout */
            if ((csr & 4u) && ++uh.tx_errors >= UH_MAX_ERRORS) {
                uh_fail();
                return;
            }
            sie_wr(S_TXCSR1, 0x01u);                    /* retry retained FIFO, preserving data toggle */
            return;
        }
        if (csr & 0x03u) return;                        /* TxPktRdy / FIFONotEmpty: no ACK yet */
        RING_PUBLISH();
        mo_r += uh.tx_count;
        uh.tx_count = uh.tx_errors = 0;
    }
    while (mo_r + n / 4u != mo_w && n + 4u <= uh.out_mps) {
        uint32_t p = midi_out_q[(mo_r + n / 4u) % MQ];
        ep1tx[n] = (uint8_t)p;
        ep1tx[n + 1] = (uint8_t)(p >> 8);
        ep1tx[n + 2] = (uint8_t)(p >> 16);
        ep1tx[n + 3] = (uint8_t)(p >> 24);
        n += 4u;
    }
    if (!n) return;
    uh.tx_count = (uint8_t)(n / 4u);
    uh.tx_ms = fm1_ms;
    fm1_usb_ep_send(1, ep1tx, n);
    sie_wr(S_TXCSR1, 0x01u);
}

static void uh_poll(void)
{
    uint32_t csr, n, i;
    if (!fm1_usb_line()) {
        /* EOP also drives SE0 briefly. Require 8 ms of idle samples, not one sample during a packet. */
        if (++uh.line_idle >= 16u) uh_fail();
        return;
    }
    uh.line_idle = 0;
    sie_wr(S_INDEX, 1);
    if (uh.out_mps) uh_tx_poll();
    if (!uh.run || !uh.in_ep) return;
    csr = sie_rd(S_RXCSR1);
    if (csr & 0x40u) {                                  /* RxStall: the endpoint is gone */
        uh_fail();
        return;
    }
    if (csr & 0x0Cu) {                                  /* Error / DataError: no usable answer */
        if (++uh.errors >= UH_MAX_ERRORS) {
            uh_fail();
            return;
        }
        sie_wr(S_RXCSR1, 0x20u);                        /* the flags clear (written 0) and the request goes again; the
                                                         * data toggle stays: it is reset when the endpoint starts only */
        return;
    }
    if (csr & 0x01u) {                                  /* a packet is in uh_rx */
        n = sie_rd(S_RXCOUNT1) | (sie_rd(S_RXCOUNT2) << 8);
        if (n > 64u)
            n = 64u;
        fm1_usb_rx_sync();
#ifndef MELODEE_LOADER
        if (MQ - (mi_w - mi_r) < EP1_ROOM)
            return;                                     /* ring too full: the packet stays, retried next poll */
#endif
        for (i = 0; i + 3u < n; i += 4u) {
            uint32_t p = uh_midi_ok((uint32_t)uh_rx[i] | (uint32_t)uh_rx[i + 1] << 8 |
                                    (uint32_t)uh_rx[i + 2] << 16 | (uint32_t)uh_rx[i + 3] << 24);
            if (p) {
                midi_enqueue(p, 1u);
                uh.events++;
            }
        }
        uh.pkts++;
        uh.errors = 0;
        sie_wr(S_RXCSR1, 0x10u);                        /* release the packet */
        sie_wr(S_RXCSR1, 0x20u);                        /* and ask for the next */
        return;
    }
    if (!(csr & 0x20u))                                 /* nothing pending: ask */
        sie_wr(S_RXCSR1, 0x20u);
}
#endif /* UH_MULTI */
#endif /* MELODEE_USB_HOST */
