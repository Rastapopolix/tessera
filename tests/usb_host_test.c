/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Retains the USB host SIE/bus fixture contributed by recursivefieldinstruments (2026). */
/* USB MIDI host (firmware/src/usb_host.c, usb_host_desc.h): the production code against a model of the SIE and of
 * what hangs on the cable. The model answers EP0 requests the way a keyboard, hubs and a mass-storage stick do,
 * so this tests the enumeration order, the hub handling (a hub behind a hub too), the scan ABOUT shows, the packet
 * filter and the fault paths. It does not test
 * the controller: the register sequences come from the AC79 SDK's USB0 host code and need a bench.
 * melodee-tess: from upstream keremimo/melodee c14912b; MIDI out is midi_out.c's queue (midi_out_event), a lost
 * device raises midi_in_overflow. Built with UH_CDC (Tessera MIDI's crow, a USB serial device) too: test_crow. */
#define UH_MS_DIAG 1                                   /* (ABOUT's MS line, Tessera MIDI's: tested here too) */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wint-to-pointer-cast"
#include "../firmware/hal/fm1_usb.h"
#pragma GCC diagnostic pop

/* ------------------------------------------------------- the devices --- */
enum { KBD, HUB, STICK, HUB2, HUB3, KBD2, KBD3, KBD4, KBD5, CROW, SERIAL, GRID, NDEV };   /* (KBD2..5: more MIDI devices,
                                                         * UH_MULTI; CROW, SERIAL, GRID: USB serial devices, UH_CDC) */
typedef struct {
    uint8_t addr, cfg, alt, present, in_default;
    uint8_t cls, mps0;
    const uint8_t *cfgd;
    uint16_t cfglen;
    uint8_t ports;                      /* hub: downstream devices by port (1-based), 0 = empty */
    uint8_t port_dev[8], port_pow[8], port_en[8], port_chg[8], port_ls[8];
    uint32_t seen_set_cfg, seen_set_if, seen_probe;
    uint16_t pid;                       /* (0: 1) */
    const char *name;                   /* its product string (0: none, a stall) */
    uint8_t nak_out;                    /* NAKs every OUT */
    uint16_t line_state;                /* CDC's SET_CONTROL_LINE_STATE, as last set (+ 0x100: set) */
} dev_t_;
static dev_t_ dev[NDEV];
static uint8_t kbd_cfg[128], stick_cfg[64], hub_cfg[32];
/* crow as ST's virtual COM port lists it (CDC-ACM): the communications interface with its interrupt IN, then the data
 * interface (0x0A) with bulk OUT 0x01 and IN 0x81, 64 bytes */
static const uint8_t crow_cfg[] = {9, 2, 67, 0, 2, 1, 0, 0xC0, 50,
                                   9, 4, 0, 0, 1, 2, 2, 1, 0, 5, 0x24, 0, 0x10, 1, 5, 0x24, 1, 0, 1, 4, 0x24, 2, 2,
                                   5, 0x24, 6, 0, 1, 7, 5, 0x82, 3, 8, 0, 16,
                                   9, 4, 1, 0, 2, 0x0A, 0, 0, 0, 7, 5, 0x01, 2, 64, 0, 0, 7, 5, 0x81, 2, 64, 0, 0};
static uint16_t kbd_cfg_len;
static int root;                        /* the device on the root port, -1 none */
static dev_t_ *dflt;                    /* the device answering at address 0 */

static uint16_t build_kbd_cfg(uint8_t *d, int with_out)
{
    static const uint8_t body[] = {
        9, 4, 0, 0, 0, 1, 1, 0, 0,                      /* IF0 audio control */
        9, 0x24, 1, 0, 1, 9, 0, 1, 1,
        9, 4, 1, 0, 2, 1, 3, 0, 0,                      /* IF1 MIDI streaming, two endpoints */
        7, 0x24, 1, 0, 1, 0x41, 0,
        6, 0x24, 2, 1, 1, 0,
        9, 0x24, 3, 1, 3, 1, 2, 1, 0,
        9, 5, 0x02, 2, 64, 0, 0, 0, 0,                  /* OUT first, as many devices list it */
        5, 0x25, 1, 1, 1,
        9, 5, 0x81, 2, 64, 0, 0, 0, 0,                  /* EP1 IN bulk */
        5, 0x25, 1, 1, 3,
    };
    uint16_t n = 9u + sizeof body;
    static const uint8_t head[9] = {9, 2, 0, 0, 2, 1, 0, 0x80, 50};
    memcpy(d, head, 9);
    memcpy(d + 9, body, sizeof body);
    if (!with_out) {
        memmove(d + 58, d + 72, n - 72u);              /* remove OUT and its class-specific descriptor */
        n -= 14;
        d[31] = 1;
    }
    d[2] = (uint8_t)n;
    d[3] = (uint8_t)(n >> 8);
    return n;
}

static void devices_init(void)
{
    static const uint8_t stick[] = {9, 2, 32, 0, 1, 1, 0, 0x80, 50, 9, 4, 0, 0, 2, 8, 6, 0x50, 0,
                                    7, 5, 0x81, 2, 64, 0, 0, 7, 5, 0x02, 2, 64, 0, 0};
    static const uint8_t hub[] = {9, 2, 25, 0, 1, 1, 0, 0xE0, 50, 9, 4, 0, 0, 1, 9, 0, 0, 0,
                                  7, 5, 0x81, 3, 1, 0, 12};
    memset(dev, 0, sizeof dev);
    kbd_cfg_len = build_kbd_cfg(kbd_cfg, 1);
    memcpy(stick_cfg, stick, sizeof stick);
    memcpy(hub_cfg, hub, sizeof hub);
    dev[KBD] = (dev_t_){.present = 1, .cls = 0, .mps0 = 64, .cfgd = kbd_cfg, .cfglen = kbd_cfg_len};
    dev[HUB] = (dev_t_){.present = 1, .cls = 9, .mps0 = 64, .cfgd = hub_cfg, .cfglen = 25, .ports = 4};
    dev[STICK] = (dev_t_){.present = 1, .cls = 0, .mps0 = 8, .cfgd = stick_cfg, .cfglen = 32};
    dev[HUB2] = dev[HUB3] = dev[HUB];                   /* hubs behind the first */
    for (int i = KBD2; i <= KBD5; i++) {                /* (more keyboards: their own identity and name) */
        dev[i] = dev[KBD];
        dev[i].pid = (uint16_t)(0x100 + i);
    }
    dev[KBD].name = "Digitone";
    dev[KBD2].name = "Ana-Synth 2!";
    dev[KBD3].name = "Elektron Digitone";             /* (long: the maker's name dropped) */
    dev[KBD4].name = "Teenage Engineering EP-40 Riddim";   /* (two words dropped) */
    dev[KBD5].name = "Supercalifragilistic";          /* (one word: cut) */
    dev[CROW] = (dev_t_){.present = 1, .cls = 2, .mps0 = 64, .cfgd = crow_cfg, .cfglen = sizeof crow_cfg, .pid = 0x5740,
                         .name = "crow: telephone line"};
    dev[SERIAL] = dev[CROW];                            /* (another serial gadget: not crow, left alone) */
    dev[SERIAL].name = "USB Serial";
    dev[GRID] = dev[CROW];                              /* (an OXI One in grid mode: CDC-ACM, "monome", 28E9:1111) */
    dev[GRID].pid = 0x1111;
    dev[GRID].name = "monome";
    root = -1;
    dflt = 0;
}

/* --------------------------------------------------- the SIE and bus --- */
static uint8_t regs[5][32], common[16], index_reg, rsp[2048];
static uint32_t rsp_len, rsp_pos, ep_cnt[5];
static void *ep_radr[5];
static void *ep_tadr[5];
static uint8_t rx_at[5], tx_at[5];              /* FADDR when each host endpoint's IN / OUT was asked */
static uint32_t faddr_moves_busy;
static uint8_t nak_limit;                       /* the model keeps to RXINTERVAL's NAK limit on bulk (the FM-1: no) */               /* FADDR written while another address's transaction was under way */
static uint8_t hw_tx[5], hw_rx[5];              /* each host endpoint's data toggles */
static uint8_t dv_out[NDEV], dv_in[NDEV];       /* each device's: the one it waits for, the one it sends next */
static uint8_t tog_wr = 1;                      /* the toggles can be written (MUSB's CSR2 bits) and read back */
static uint32_t tog_lost;                       /* packets ACKed and discarded on a toggle (OUT: not a dummy; IN: any) */
static uint32_t USB_CON0, line_state;
static uint8_t bus_dead;                /* nothing answers (cable pulled) */
static uint8_t ep0_timeout;             /* SETUP stays busy until the driver's deadline */
static uint8_t devctl_ls;               /* the device is low speed */
static uint32_t slow_until;             /* nothing answers before this many bus resets (a hub still starting) */
static uint32_t ctl_requests, setup_requests, rx_toggle_clears;
static uint32_t tx_toggle_clears, off_count;
static uint32_t root_resets, host_attaches, port_resets[8];
static uint32_t wire[512], wire_n;
static dev_t_ *pend_dev;
static uint8_t pend_addr;
static uint8_t rx_q[NDEV][8][64];                /* each device's IN packets waiting */
static uint8_t rx_n[NDEV][8];
static uint32_t rx_head[NDEV], rx_tail[NDEV];

static dev_t_ *by_addr(uint8_t a)
{
    int i;
    if (a == 0)
        return dflt;
    for (i = 0; i < NDEV; i++)
        if (dev[i].present && dev[i].addr == a && !dev[i].in_default)
            return &dev[i];
    return 0;
}

static void bus_reset(void)
{
    int i;
    root_resets++;
    for (i = 0; i < NDEV; i++) {
        dev[i].addr = 0;
        dev[i].cfg = 0;
        memset(dev[i].port_pow, 0, sizeof dev[i].port_pow);
        memset(dev[i].port_en, 0, sizeof dev[i].port_en);
        memset(dev[i].port_chg, 0, sizeof dev[i].port_chg);
    }
    dflt = root >= 0 ? &dev[root] : 0;
}

static int hub_port_dev(dev_t_ *h, uint32_t port)
{
    return port >= 1 && port <= h->ports ? (int)h->port_dev[port] - 1 : -1;
}

/* a SETUP packet to `d`: fill rsp, return 1 if answered, 0 if stalled */
static int answer(dev_t_ *d, const uint8_t *s)
{
    uint8_t rt = s[0], rq = s[1];
    uint16_t val = (uint16_t)(s[2] | s[3] << 8), idx = (uint16_t)(s[4] | s[5] << 8), len = (uint16_t)(s[6] | s[7] << 8);
    uint32_t n = 0;
    rsp_len = rsp_pos = 0;
    ctl_requests++;
    if (rt == 0x80 && rq == 6 && (val >> 8) == 1) {
        d->seen_probe++;
        uint16_t pid = d->pid ? d->pid : 1u;
        uint8_t dd[18] = {18, 1, 0x00, 0x02, d->cls, 0, 0, d->mps0, 0x09, 0x12, (uint8_t)pid, (uint8_t)(pid >> 8), 0, 1, 1, 2, 0, 1};
        memcpy(rsp, dd, 18);
        n = 18;
    } else if (rt == 0x80 && rq == 6 && (val >> 8) == 3 && (val & 255) == 2 && d->name) {   /* iProduct, UTF-16 */
        uint32_t k;
        for (k = 0; d->name[k]; k++) { rsp[2 + 2 * k] = (uint8_t)d->name[k]; rsp[3 + 2 * k] = 0; }
        rsp[0] = (uint8_t)(2 + 2 * k);
        rsp[1] = 3;
        n = rsp[0];
    } else if (rt == 0x80 && rq == 6 && (val >> 8) == 2) {
        memcpy(rsp, d->cfgd, d->cfglen);
        n = d->cfglen;
    } else if (rt == 0xA0 && rq == 6 && val == 0x2900 && d->ports) {
        uint8_t hd[9] = {9, 0x29, d->ports, 0, 0, 10, 0, 0, 0xFF};
        memcpy(rsp, hd, 9);
        n = 9;
    } else if (rt == 0x00 && rq == 5) {
        pend_dev = d;                                   /* takes effect after the status stage */
        pend_addr = (uint8_t)val;
    } else if (rt == 0x00 && rq == 9) {
        d->cfg = (uint8_t)val;
        dv_out[d - dev] = dv_in[d - dev] = 0;
        d->seen_set_cfg++;
    } else if (rt == 0x21 && rq == 0x22) {               /* CDC: SET_CONTROL_LINE_STATE */
        d->line_state = (uint16_t)(0x100u | val);
    } else if (rt == 0x01 && rq == 11) {
        d->alt = (uint8_t)val;
        d->seen_set_if++;
    } else if (rt == 0x23 && rq == 3 && d->ports) {
        int c = hub_port_dev(d, idx);
        if (val == 8)
            d->port_pow[idx] = 1;
        if (val == 4 && d->port_pow[idx]) {
            port_resets[idx]++;
            d->port_en[idx] = 1;
            d->port_chg[idx] |= 0x10;
            if (c >= 0) {
                dev[c].addr = 0;
                dev[c].in_default = 1;
                dflt = &dev[c];
            }
        }
    } else if (rt == 0x23 && rq == 1 && d->ports) {
        if (val == 16)
            d->port_chg[idx] &= (uint8_t)~1u;
        if (val == 20)
            d->port_chg[idx] &= (uint8_t)~0x10u;
    } else if (rt == 0xA3 && rq == 0 && d->ports) {
        int c = hub_port_dev(d, idx);
        uint32_t st = (c >= 0 && d->port_pow[idx] ? 1u : 0u) | (d->port_en[idx] ? 2u : 0u) | 0x100u |
                      (c >= 0 && d->port_ls[idx] ? 0x200u : 0u);
        rsp[0] = (uint8_t)st;
        rsp[1] = (uint8_t)(st >> 8);
        rsp[2] = d->port_chg[idx];
        rsp[3] = 0;
        n = 4;
    } else {
        return 0;
    }
    rsp_len = n < len ? n : len;
    return 1;
}

static void deliver_rx(void)            /* an IN asked on a host endpoint: its device's next packet, or (a NAK limit
                                         * set: UH_MULTI) NAKed past it */
{
    for (uint32_t e = 1; e <= 4; e++) {
        uint8_t *c = &regs[e][20];
        dev_t_ *d;
        int i;
        if (*c & 1u || !(*c & 0x20u))
            continue;
        if (bus_dead) {
            *c = 0x04;
            continue;
        }
        d = by_addr(rx_at[e]);
        i = d ? (int)(d - dev) : -1;
        if (i < 0 || (i != KBD && i < KBD2) || rx_head[i] == rx_tail[i]) {
            if (regs[e][27] && nak_limit) *c = 0x08;    /* (the FM-1 did not keep to it, tm8: off by default) */
            continue;
        }
        dv_in[i] ^= 1u;
        if ((dv_in[i] ^ 1u) != hw_rx[e]) {              /* (a toggle the host had: ACKed, discarded) */
            rx_tail[i]++;
            tog_lost++;
            continue;
        }
        hw_rx[e] ^= 1u;
        memcpy(ep_radr[e], rx_q[i][rx_tail[i] % 8], rx_n[i][rx_tail[i] % 8]);
        regs[e][22] = rx_n[i][rx_tail[i] % 8];
        regs[e][23] = 0;
        rx_tail[i]++;
        *c = 1;
    }
}

static int busy_at(uint32_t e, uint8_t *addr)   /* host endpoint e has a transaction under way: its address */
{
    if ((regs[e][17] & 1u) && !(regs[e][17] & 0x80u)) { *addr = tx_at[e]; return 1; }
    if ((regs[e][20] & 0x20u) && !(regs[e][20] & 0x0Du)) { *addr = rx_at[e]; return 1; }
    return 0;
}

static void mock_write(uint32_t r, uint32_t v)
{
    if (r == 0) {                                       /* FADDR: never while another address's transfer is under way */
        uint8_t a;
        for (uint32_t e = 1; e <= 4; e++)
            if (busy_at(e, &a) && a != (uint8_t)v) faddr_moves_busy++;
        common[0] = (uint8_t)v;
    } else if (r == 14) {
        index_reg = (uint8_t)v;
    } else if (r == 1 && (v & 8u)) {                    /* POWER: bus reset */
        bus_reset();
        common[r] = (uint8_t)v;
    } else if (r < 16) {
        common[r] = (uint8_t)v;
    } else if (index_reg == 0 && r == 17) {             /* EP0 CSR, host */
        dev_t_ *d = by_addr(common[0]);
        if (v == 0x0A) {
            setup_requests++;
            uint8_t s[8];
            memcpy(s, ep_radr[0], 8);
            if (ep0_timeout)
                regs[0][17] = 2;
            else if (bus_dead || !d || root_resets < slow_until || !answer(d, s))
                regs[0][17] = 0x10;                     /* no answer */
            else
                regs[0][17] = 0;
        } else if (v == 0x20) {
            uint32_t mps = d && d->mps0 ? d->mps0 : 8u, n = rsp_len - rsp_pos;
            if (n > mps)
                n = mps;
            memcpy(ep_radr[0], rsp + rsp_pos, n);
            rsp_pos += n;
            regs[0][22] = (uint8_t)n;
            regs[0][17] = 1;
        } else if (v == 0x60) {
            regs[0][22] = 0;
            regs[0][17] = bus_dead || !d ? 0x10 : 1;
            if (pend_dev) {
                pend_dev->addr = pend_addr;
                pend_dev->in_default = 0;
                if (pend_dev == dflt)
                    dflt = 0;
                pend_dev = 0;
            }
        } else if (v == 0x42) {
            regs[0][17] = bus_dead || !d ? 0x10 : 0;
        } else {
            regs[0][17] = (uint8_t)v;
        }
    } else if (index_reg >= 1 && r == 17) {
        dev_t_ *d = by_addr(common[0]);
        if (v & 0x40u) { tx_toggle_clears++; hw_tx[index_reg] = 0; }
        if (v & 1u) tx_at[index_reg] = common[0];
        regs[index_reg][17] = v & 1u ? (d && d->nak_out ? 0x81u : 3u) : 0u;   /* TXPKTRDY/FIFONotEmpty until an explicit
                                                         * ACK; a NAKing device: NAKed past the limit */
    } else if (index_reg >= 1 && r == 18) {             /* TXCSR2: bit 1 enables bit 0, the toggle */
        if (tog_wr && (v & 2u)) hw_tx[index_reg] = v & 1u;
        regs[index_reg][r] = (uint8_t)(v & ~3u);
    } else if (index_reg >= 1 && r == 21) {             /* RXCSR2: bit 2 enables bit 1 */
        if (tog_wr && (v & 4u)) hw_rx[index_reg] = v >> 1 & 1u;
        regs[index_reg][r] = (uint8_t)(v & ~6u);
    } else if (index_reg >= 1 && r == 20) {
        if (v & 0x80u) hw_rx[index_reg] = 0;
        if (v == 0x20) {
            regs[index_reg][20] = 0x20;
            rx_at[index_reg] = common[0];
            deliver_rx();
        } else if (v == 0x10) {                         /* FlushFIFO: RxPktRdy gone, and ReqPkt written 0 (an IN asked
                                                         * is called off) */
            regs[index_reg][20] &= (uint8_t)~0x21u;
        } else if (v == 0x80) {
            rx_toggle_clears++;                         /* ClrDataTog with nothing else */
            regs[index_reg][20] = 0;
        } else {
            regs[index_reg][20] = (uint8_t)v;
        }
    } else {
        regs[index_reg][r] = (uint8_t)v;
    }
}
static uint8_t last_read;
static void mock_rd(uint32_t r) { last_read = (uint8_t)r; }
static uint32_t mock_dt(void)
{
    uint32_t r = last_read;
    if (r == 15)
        return devctl_ls ? 0x20u : 0x40u;
    if (index_reg && r == 18) return regs[index_reg][r] | (tog_wr ? hw_tx[index_reg] : 0u);
    if (index_reg && r == 21) return regs[index_reg][r] | (tog_wr ? (uint32_t)hw_rx[index_reg] << 1 : 0u);
    return r < 16 ? common[r] : regs[index_reg][r];
}
static void mock_enable(uint32_t eps) { (void)eps; }
static void mock_txbuf(uint32_t ep, void *p) { ep_tadr[ep] = p; }
static void mock_rxbuf(uint32_t ep, void *p) { ep_radr[ep] = p; }
static void mock_send(uint32_t ep, void *p, uint32_t n) { ep_tadr[ep] = p; ep_cnt[ep] = n; }
static void mock_ep0_send(void *p, uint32_t n) { mock_send(0, p, n); }
static void mock_ep0_buf(void *p) { ep_radr[0] = p; }
static void mock_nop(void) {}
static void mock_reset(void) { memset(regs[1], 0, 4u * sizeof regs[1]); }   /* (the SIE reset: nothing asked) */
static void mock_off(void) { off_count++; USB_CON0 = 0; }
static void mock_attach(void *p) { (void)p; }
static void mock_host_attach(void *p) { host_attaches++; ep_radr[0] = p; USB_CON0 = 0x25; }
static uint32_t mock_one(void) { return 1; }
static uint32_t mock_zero(void) { return 0; }
static uint32_t mock_line(void) { return line_state; }
static void fm1_delay_ms(uint32_t ms) { (void)ms; }

#define fm1_usb_ep_enable mock_enable
#define fm1_usb_ep4_txbuf(p) mock_txbuf(4, p)
#define fm1_usb_ep4_rxbuf(p) mock_rxbuf(4, p)
#define fm1_usb_ep4_send(p, n) mock_send(4, p, n)
#define fm1_usb_ep_txbuf mock_txbuf
#define fm1_usb_ep_rxbuf mock_rxbuf
#define fm1_usb_ep_send mock_send
#define fm1_usb_ep0_send mock_ep0_send
#define fm1_usb_ep0_buf mock_ep0_buf
#define fm1_usb_rx_sync mock_nop
#define fm1_usb_sie_on mock_one
#define fm1_usb_sie_done mock_one
#define fm1_usb_sie_wr_start mock_write
#define fm1_usb_sie_rd_start mock_rd
#define fm1_usb_sie_data mock_dt
#define fm1_usb_reset mock_reset
#define fm1_usb_off mock_off
#define fm1_usb_attach mock_attach
#define fm1_usb_host_attach mock_host_attach
#define fm1_usb_line mock_line
#define fm1_usb_sof_take mock_zero
#define fm1_wdt_feed() (fm1_ms++)                       /* the host code's waits run on this clock */
#define RING_PUBLISH() ((void)0)
#define MELODEE_USB_AUDIO 1
#define MELODEE_CDC 0
#define MELODEE_OTA 0
#define MELODEE_USB_HOST 1
static void usb_poll(void);
#if defined(UH_MULTI) && UH_MULTI
static void pump(int n);
#define UH_LOCK_WAIT() pump(1)                         /* (TIMER5 runs while the main loop waits, the devices ACK) */
#endif
#define UH_NAME8_TEST 1                                 /* (usb_host.c uh_name8: Tessera MIDI's, tested here) */
#include "../firmware/src/usb.c"

#define IN1(p) ((p) | (UH_MULTI ? 0x10u : 0u))       /* an event in from device 1 (UH_MULTI: its cable bits) */
static int midi_track_emit(uint32_t pkt)                /* upstream's name: 1 when the packet was queued */
{
    uint32_t w = mo_w;
    midi_out_event(pkt);
    return mo_w != w;
}

/* ---------------------------------------------------------- the tests --- */
static void connect(int which)
{
    devices_init();
    root = which;
    bus_dead = devctl_ls = ep0_timeout = 0;
    slow_until = 0;
    memset(common, 0, sizeof common);
    memset(regs, 0, sizeof regs);
    dflt = 0;
    memset(rx_head, 0, sizeof rx_head);
    memset(rx_tail, 0, sizeof rx_tail);
    faddr_moves_busy = 0;
    mi_r = mi_w = 0;
    mo_r = mo_w = 0;
    wire_n = 0;
    root_resets = host_attaches = 0;
    memset(port_resets, 0, sizeof port_resets);
    midi_in_overflow = 0;
    if (which == HUB) {
        dev[HUB].port_dev[1] = STICK + 1;               /* port 1: a mass-storage stick, port 3: the keyboard */
        dev[HUB].port_dev[3] = KBD + 1;
    }
    line_state = 2;
    uh.pkts = uh.events = 0;
}

static void host_on(void)
{
    uh.want = 1;
    uh_task(fm1_ms);
    assert(uh.on && uh.msg == UH_MSG_ON && !usb.up);
    uh.msg = 0;
}

static int enumerate(void)                              /* the main loop until run or give-up */
{
    int k;
    for (k = 0; k < 400 && !uh.run; k++) {
        fm1_ms += 20;
        uh_task(fm1_ms);
        midi_in_overflow = 0;                           /* the audio ISR's next block (seq.c events_block) */
    }
    return uh.run;
}

static void push_to(int i, uint32_t pkt)                 /* device i sends pkt */
{
    uint8_t *q = rx_q[i][rx_head[i] % 8];
    q[0] = (uint8_t)pkt;
    q[1] = (uint8_t)(pkt >> 8);
    q[2] = (uint8_t)(pkt >> 16);
    q[3] = (uint8_t)(pkt >> 24);
    rx_n[i][rx_head[i] % 8] = 4;
    rx_head[i]++;
}
static void push_packet(uint32_t pkt) { push_to(KBD, pkt); }

static void poll_n(int n)
{
    while (n--) {
        usb_poll();
        deliver_rx();
    }
}

/* ABOUT's USB HOST SCAN: the lines are exactly `want` (n of them), or with n 0 `want[0]` is one of them */
static int scan_is(const char *const *want, uint32_t n)
{
    char b[24];
    uint32_t i;
    for (i = 0; uh_diag_line(i, b); i++) {
        assert(strlen(b) < sizeof b);
        if (!n && !strcmp(b, want[0]))
            return 1;
        if (n && (i >= n || strcmp(b, want[i])))
            return 0;
    }
    return n && i == n;
}
static int scan_has(const char *line) { return scan_is(&line, 0); }

static void test_parse(void)
{
    uh_midi_t m;
    uint8_t cut[128];
    assert(uh_parse_midi(kbd_cfg, kbd_cfg_len, &m));
    assert(m.found && m.cfg == 1 && m.iface == 1 && m.alt == 0 && m.in_ep == 1 && m.in_type == 2 &&
           m.in_mps == 64 && m.out_ep == 2);
    assert(!uh_parse_midi(stick_cfg, 32, &m) && !m.found);
    assert(!uh_parse_midi(hub_cfg, 25, &m));
    memcpy(cut, kbd_cfg, kbd_cfg_len);
    assert(uh_parse_midi(cut, 76, &m) && m.out_ep && !m.in_ep); /* OUT remains usable when IN is truncated */
    assert(uh_parse_midi(cut, kbd_cfg_len, &m));
    cut[72] = 0;                                            /* a zero-length descriptor ends the walk safely */
    assert(uh_parse_midi(cut, kbd_cfg_len, &m) && m.out_ep && !m.in_ep);
    assert(uh_midi_ok(0x643C9009u) == 0x643C9009u);        /* note on ch0 */
    assert(uh_midi_ok(0x643C9019u) == 0x643C9009u);        /* cable 1 is dropped */
    assert(uh_midi_ok(0x0000F80Fu) == 0x0000F80Fu);        /* clock */
    assert(uh_midi_ok(0x0201F203u) == 0x0201F203u);        /* Song Position */
    assert(uh_midi_ok(0x0280F203u) == 0 && uh_midi_ok(0x8001F203u) == 0 && uh_midi_ok(0x0201F303u) == 0);   /* bad data, other common */
    assert(uh_midi_ok(0x0000F70Fu) == 0 && uh_midi_ok(0x4F7DF004u) == 0);   /* SysEx, other realtime */
    assert(uh_midi_ok(0x643C8009u) == 0);                  /* CIN does not match status */
    assert(uh_midi_ok(0x003CC00Cu) == 0x003CC00Cu);        /* program change */
    assert(uh_midi_ok(0x64BC9009u) == 0 && uh_midi_ok(0xE43C9009u) == 0);   /* data bytes with bit 7 */
    puts("USB host: descriptor walk and packet filter: OK");
}

static void test_keyboard(int via_hub)
{
    connect(via_hub ? HUB : KBD);
    host_on();
    assert(enumerate());
    assert(uh.run && uh.msg == UH_MSG_MIDI);
    uh.msg = 0;
    assert(dev[KBD].cfg == 1 && dev[KBD].addr == uh.dev && dev[KBD].addr != 0);
    if (via_hub) {
        assert(dev[HUB].cfg == 1 && dev[HUB].addr == 1);
        assert(dev[STICK].addr != 0 && dev[STICK].addr != dev[KBD].addr);   /* the stick was addressed, then passed over */
        assert(dev[KBD].addr == 4);                    /* stable address per hub port */
        static const char *const scan[] = {"ROOT FS HUB 09", "TRY 1, LINE D+", "DEVCTL 40 POWER 00",
                                           "HUB 1: 4 PORTS", "P1 0103 NO MIDI 08",
                                           "P2 0100 EMPTY", "P3 0103 MIDI 01"
#if UH_MULTI
                                           , "P4 0100 EMPTY", "DEV 1 DIGITONE", "  ID 1209:0001"};
        assert(scan_is(scan, 10));                      /* (every port: more devices; then the device found) */
#else
                                           };
        assert(scan_is(scan, 7));                       /* (port 4 not reached) */
#endif
    } else {
        assert(dev[KBD].addr == 1 && scan_has("ROOT FS MIDI 01"));
    }
#if UH_MULTI
    usb_poll();                                         /* (the device's first turn sets FADDR) */
#endif
    assert(common[0] == dev[KBD].addr);                 /* FADDR is the keyboard's for the endpoint */
    assert(regs[1][26] == (2 << 4 | 1));                /* RXTYPE: bulk, endpoint 1 */
    assert(regs[1][19] == 0xFF);

    /* events: note on, SysEx (dropped), clock, note on from cable 1 */
    push_packet(0x643C9009u);                           /* cin 9: 90 3C 64 */
    push_packet(0x4F7DF004u);                           /* SysEx start: dropped */
    push_packet(0x0000F80Fu);                           /* clock */
    push_packet(0x7F409119u);                           /* cable 1 note on ch1 */
    poll_n(8);
    assert(mi_w - mi_r == 3);
    assert(midi_in_q[mi_r % MQ] == IN1(0x643C9009u) && midi_in_source[mi_r % MQ] == 1);
    assert(midi_in_q[(mi_r + 1) % MQ] == IN1(0x0000F80Fu));
    assert(midi_in_q[(mi_r + 2) % MQ] == IN1(0x7F409109u));  /* the cable bits are gone */
    assert(uh.pkts == 4 && uh.events == 3);

    /* a full ring holds the packet back instead of overflowing */
    mi_r = mi_w = 0;
    mi_w = MQ - 10u;                                    /* fewer than EP1_ROOM free */
    mi_r = 0;
    push_packet(0x643C9009u);
    poll_n(4);
    assert(mi_w == MQ - 10u && !midi_in_overflow);
    mi_r = mi_w;                                        /* the main loop drained it */
    poll_n(2);
    assert(mi_w == mi_r + 1u);
    mi_r = mi_w;

    /* the cable goes: errors, then a fault the main loop recovers from */
    bus_dead = 1;
    line_state = 0;
    rx_toggle_clears = 0;
    poll_n(40);
    assert(!uh.run && uh.fault);
    assert(rx_toggle_clears == 0);                      /* errors never reset the data toggle */
    fm1_ms += 20;
    uh_task(fm1_ms);
    assert(!uh.fault && !uh.run && uh.msg == UH_MSG_LOST);
    uh.msg = 0;
    for (int k = 0; k < 100; k++) {                     /* nothing attached: nothing happens */
        fm1_ms += 20;
        uh_task(fm1_ms);
    }
    assert(!uh.run && uh.msg == 0);

    /* plugged in again */
    bus_dead = 0;
    bus_reset();
    line_state = 2;
    assert(enumerate() && uh.msg == UH_MSG_MIDI);
    uh.msg = 0;

    /* back to a device: the host leaves the port */
    uh.want = 0;
    uh_task(fm1_ms);
    assert(!uh.on && !uh.run && uh.msg == UH_MSG_OFF);
    uh.msg = 0;
    usb.up = 0;
    usb_retry(fm1_ms + 5000u);                          /* usb_start again as a device */
    assert(usb.up);
    usb.up = 0;
    printf("USB host: keyboard %s: enumeration, events, ring back-pressure, unplug, replug, back to device: OK\n",
           via_hub ? "behind a hub" : "direct");
}

static void test_no_midi(void)
{
    connect(STICK);
    host_on();
    assert(!enumerate());
    assert(uh.msg == UH_MSG_NOMIDI);                    /* said once, then quiet */
    assert(root_resets == 1 && host_attaches == 1 && dev[STICK].seen_probe == 1);
    assert(scan_has("ROOT FS NO MIDI 08"));             /* class 0: the interface's, mass storage */
    uh.msg = 0;
    {
        int k;
        for (k = 0; k < 400; k++) {
            fm1_ms += 20;
            uh_task(fm1_ms);
        }
    }
    assert(uh.msg == 0 && !uh.run);
    assert(root_resets == 1 && host_attaches == 1 && dev[STICK].seen_probe == 1);
    /* A real root unplug rearms detection, even after an unsupported device. */
    line_state = 0;
    for (int k = 0; k < 5; k++) { fm1_ms += 20; uh_task(fm1_ms); }
    root = KBD; line_state = 2;
    assert(enumerate() && uh.msg == UH_MSG_MIDI && root_resets == 2);
    uh.want = 0;
    uh_task(fm1_ms);
    uh.msg = 0;

    connect(KBD);
    devctl_ls = 1;
    host_on();
    assert(!enumerate() && uh.msg == UH_MSG_LOW);
    assert(!root_resets && host_attaches == 1 && scan_has("ROOT LOW SPEED"));
    uh.msg = 0;
    for (int k = 0; k < 600; k++) {                     /* 12 s with the device still attached: said once */
        fm1_ms += 20;
        uh_task(fm1_ms);
    }
    assert(uh.msg == 0 && !uh.run);
    assert(!root_resets && host_attaches == 1);
    uh.want = 0;
    uh_task(fm1_ms);
    uh.msg = 0;
    puts("USB host: a stick without MIDI, a low-speed device: reported, no endpoint started: OK");
}

/* Idle hub polls may use EP0, but must never reset/reconfigure devices or enter any timed waits. */
static void idle_hub(int ticks)
{
    uint32_t resets = root_resets, attaches = host_attaches, probes = dev[STICK].seen_probe;
    uint32_t configs = dev[HUB].seen_set_cfg;
    uint32_t ports[8];
    memcpy(ports, port_resets, sizeof ports);
    while (ticks--) {
        fm1_ms += 20;
        uint32_t now = fm1_ms;
        uh_task(now);
        assert(fm1_ms == now && !uh.run && !uh.msg);
    }
    assert(root_resets == resets && host_attaches == attaches && dev[STICK].seen_probe == probes);
    assert(!memcmp(ports, port_resets, sizeof ports));
    assert(dev[HUB].cfg == 1 && dev[HUB].seen_set_cfg == configs);
}

static void test_idle_hub(int with_stick)
{
    connect(HUB);
    dev[HUB].port_dev[3] = 0;
    if (!with_stick) dev[HUB].port_dev[1] = 0;
    host_on();
    assert(!enumerate() && uh.msg == UH_MSG_NOMIDI);
    assert(root_resets == 1 && host_attaches == 1);
    assert(dev[STICK].seen_probe == (uint32_t)with_stick);
    uh.msg = 0;
    idle_hub(3000);                                    /* one minute: no reset, power-good or reset waits */

    /* An unsupported downstream attachment is tried once, and its change is acknowledged. */
    dev[HUB].port_dev[1] = STICK + 1;
    dev[HUB].port_chg[1] |= 1;
    uint32_t probes = dev[STICK].seen_probe;
    assert(!enumerate() && dev[STICK].seen_probe == probes + 1 && !dev[HUB].port_chg[1]);
    assert(uh.msg == UH_MSG_NOMIDI && scan_has("P1 0103 NO MIDI 08"));   /* said for a hot-plug too */
    uh.msg = 0;
    idle_hub(600);
    dev[HUB].port_dev[1] = 0;
    dev[HUB].port_en[1] = 0;
    dev[HUB].port_chg[1] |= 1;                         /* disconnects are acknowledged without port reset */
    idle_hub(100);
    assert(!dev[HUB].port_chg[1] && scan_has("P1 0100 EMPTY"));

    /* An idle MIDI hot-plug resets only its port, preserving the powered hub and the stick. */
    uint32_t stick_resets = port_resets[1];
    dev[HUB].port_dev[3] = KBD + 1;
    dev[HUB].port_chg[3] |= 1;
    assert(enumerate() && uh.msg == UH_MSG_MIDI);
    assert(root_resets == 1 && host_attaches == 1 && port_resets[1] == stick_resets);
    assert(dev[KBD].addr == 4 && port_resets[3] == 1 && !dev[HUB].port_chg[3]);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
    printf("USB host: idle hub %s: no repeated resets/waits, downstream hot-plug: OK\n",
           with_stick ? "with a stick" : "empty");
}

static void test_failed_probe(void)
{
    connect(-1);                                      /* a powered line with nothing answering EP0 */
    ep0_timeout = 1;
    host_on();
    assert(!enumerate() && uh.msg == UH_MSG_NOMIDI);    /* said once, after the last try */
    static const char *const scan[] = {"ROOT FS NO ANSWER", "TRY 4, LINE D+", "DEVCTL 40 POWER 40", "ERR CSR0 02",
                                       "@0 SETUP TIMEOUT"};
    assert(scan_is(scan, 5));
    assert(root_resets == UH_ROOT_TRIES && host_attaches == UH_ROOT_TRIES);   /* a fresh SIE each try, as the SDK */
    uh.msg = 0;
    uint32_t requests = setup_requests;
    for (int k = 0; k < 3000; k++) {
        fm1_ms += 20;
        uint32_t now = fm1_ms;
        uh_task(now);
        assert(fm1_ms == now && !uh.run && !uh.msg);
    }
    assert(root_resets == UH_ROOT_TRIES && host_attaches == UH_ROOT_TRIES && setup_requests == requests);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;

    /* a device that answers only from the third try on (slow to start): found, with the SDK's POWER */
    connect(KBD);
    ep0_timeout = 1;
    host_on();
    for (int k = 0; k < 400 && root_resets < 2; k++) { fm1_ms += 20; uh_task(fm1_ms); }
    for (int k = 0; k < 400 && host_attaches < 3; k++) { fm1_ms += 20; uh_task(fm1_ms); }
    assert(root_resets == 2 && host_attaches == 3 && !uh.msg && !uh.run);   /* (no message between tries) */
    ep0_timeout = 0;
    assert(enumerate() && uh.msg == UH_MSG_MIDI && root_resets == 3 && common[1] == 0x40);
    assert(scan_has("TRY 3, LINE D+") && scan_has("DEVCTL 40 POWER 40") && scan_has("ROOT FS MIDI 01"));
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;

    connect(HUB);
    memset(dev[HUB].port_dev, 0, sizeof dev[HUB].port_dev);
    host_on(); assert(!enumerate()); uh.msg = 0;
    ep0_timeout = 1;                                  /* configured hub stops answering without line drop */
    for (int k = 0; k < 30; k++) { fm1_ms += 20; uh_task(fm1_ms); }
    assert(!uh.hub[0].addr && root_resets == 1);
    requests = setup_requests;
    idle_hub(600);
    assert(setup_requests == requests);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
    puts("USB host: failed EP0 probe and unresponsive idle hub wait for unplug/replug: OK");
}

static void test_hub_synth_unplug(void)
{
    static const uint8_t synth[] = {9,2,25,0,1,1,0,0x80,50, 9,4,1,0,1,1,3,0,0, 7,5,2,2,8,0,0};
    connect(HUB);
    memcpy(kbd_cfg, synth, sizeof synth);
    dev[KBD].cfglen = sizeof synth;
    host_on(); assert(enumerate() && !uh.in_ep && uh.out_mps);
    assert(midi_track_emit(0x643c9009u)); usb_poll();
    dev[HUB].port_dev[3] = 0;
    dev[HUB].port_en[3] = 0;
    dev[HUB].port_chg[3] |= 1;
    dev[KBD].present = 0;
    /* OUT errors while the root hub remains on the line. */
    for (uint32_t k = 0; k < UH_MAX_ERRORS; k++) { regs[1][17] = 4; usb_poll(); }
#if UH_MULTI                                            /* the device dropped alone: the hub stays, no bus reset */
    assert(uh_d[0].dead && uh.run && !uh.fault && line_state == 2);
    uh_task(fm1_ms); assert(!uh.run && !uh_d[0].addr && uh.msg == UH_MSG_LOST && mo_r == mo_w && midi_in_overflow);
    uh.msg = 0;
    midi_in_overflow = 0;
    for (int k = 0; k < 50; k++) { fm1_ms += 20; uh_task(fm1_ms); }   /* (its port's change: empty, nothing said) */
    assert(!dev[HUB].port_chg[3] && !uh.msg && root_resets == 1 && host_attaches == 1);
    idle_hub(3000);
    dev[KBD].present = 1;
    dev[HUB].port_dev[3] = KBD + 1;
    dev[HUB].port_chg[3] |= 1;
    assert(enumerate() && !uh.in_ep && uh.out_mps && uh.msg == UH_MSG_MIDI);
    assert(root_resets == 1 && host_attaches == 1 && dev[KBD].addr == 4 && uh_d[0].addr == 4);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
    puts("USB host: unplugged OUT-only synth dropped alone, the hub kept; replug works: OK");
    return;
#endif
    assert(uh.fault && !uh.run && line_state == 2);
    uh_task(fm1_ms); assert(!uh.fault && uh.msg == UH_MSG_LOST && mo_r == mo_w);
    uh.msg = 0;
    assert(!enumerate() && uh.msg == UH_MSG_NOMIDI);
    uh.msg = 0;
    assert(root_resets == 2 && host_attaches == 2);
    idle_hub(3000);
    dev[KBD].present = 1;
    dev[HUB].port_dev[3] = KBD + 1;
    dev[HUB].port_chg[3] |= 1;
    assert(enumerate() && !uh.in_ep && uh.out_mps && uh.msg == UH_MSG_MIDI);
    assert(root_resets == 2 && host_attaches == 2 && dev[KBD].addr == 4);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
    puts("USB host: unplugged OUT-only synth leaves hub idle without retry resets; replug works: OK");
}

/* A hub behind the hub (as in many USB-C hubs): its ports are scanned, addressed apart, polled and hot-plugged; a
 * third hub is not followed; unplugging the inner hub forgets it. A low-speed device behind a hub says LOW SPEED. */
static void nested_setup(int kbd)
{
    connect(HUB);
    memset(dev[HUB].port_dev, 0, sizeof dev[HUB].port_dev);
    dev[HUB].port_dev[2] = HUB2 + 1;
    dev[HUB2].port_dev[1] = STICK + 1;
    dev[HUB2].port_dev[2] = HUB3 + 1;
    dev[HUB2].port_dev[3] = kbd ? KBD + 1 : 0;
    host_on();
}

static void test_nested_hub(void)
{
#if UH_MULTI                                            /* (every port of both, then the device) */
    static const char *const scan[] = {"ROOT FS HUB 09", "TRY 1, LINE D+", "DEVCTL 40 POWER 00",
                                       "HUB 1: 4 PORTS", "P1 0100 EMPTY", "P2 0103 HUB 09", "P3 0100 EMPTY",
                                       "P4 0100 EMPTY", "HUB 2 (P2): 4 PORTS", "P1 0103 NO MIDI 08",
                                       "P2 0103 HUB SKIPPED 09", "P3 0103 MIDI 01", "P4 0100 EMPTY",
                                       "DEV 1 DIGITONE", "  ID 1209:0001"};
#else
    static const char *const scan[] = {"ROOT FS HUB 09", "TRY 1, LINE D+", "DEVCTL 40 POWER 00",
                                       "HUB 1: 4 PORTS", "P1 0100 EMPTY", "P2 0103 HUB 09",
                                       "HUB 2 (P2): 4 PORTS", "P1 0103 NO MIDI 08", "P2 0103 HUB SKIPPED 09",
                                       "P3 0103 MIDI 01"
                                       };
#endif
    nested_setup(1);
    assert(enumerate() && uh.msg == UH_MSG_MIDI);
    uh.msg = 0;
    assert(dev[HUB].addr == 1 && dev[HUB2].addr == 3 && dev[HUB2].cfg == 1 && !dev[HUB3].cfg);
    assert(uh.hub[0].addr == 1 && uh.hub[1].addr == 3 && uh.hub[1].up == 2);
    assert(dev[STICK].addr == 9 && dev[HUB3].addr == 10 && dev[KBD].addr == 11 && uh.dev == 11);
    assert(scan_is(scan, sizeof scan / sizeof scan[0]));
    push_packet(0x643C9009u);
    poll_n(4);
    assert(mi_w - mi_r == 1);
    mi_r = mi_w;
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;

    /* no MIDI device yet: both hubs idle; a keyboard plugged into the inner hub resets only its port */
    nested_setup(0);
    assert(!enumerate() && uh.msg == UH_MSG_NOMIDI);
    uh.msg = 0;
    idle_hub(600);
    dev[HUB2].port_dev[3] = KBD + 1;
    dev[HUB2].port_chg[3] |= 1;
    assert(enumerate() && uh.msg == UH_MSG_MIDI && dev[KBD].addr == 11);
    assert(root_resets == 1 && dev[HUB].seen_set_cfg == 1 && dev[HUB2].seen_set_cfg == 1 && port_resets[2] == 2);
    assert(scan_has("P3 0103 MIDI 01"));
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;

    /* the inner hub unplugged while idle: forgotten, not polled; plugged in again with the keyboard: found */
    nested_setup(0);
    assert(!enumerate());
    uh.msg = 0;
    dev[HUB].port_dev[2] = 0;
    dev[HUB].port_en[2] = 0;
    dev[HUB].port_chg[2] |= 1;
    dev[HUB2].present = 0;
    for (int k = 0; k < 100; k++) { fm1_ms += 20; uh_task(fm1_ms); }
    assert(!uh.hub[1].addr && !uh.msg && !scan_has("HUB 2 (P2): 4 PORTS") && scan_has("P2 0100 EMPTY"));
    dev[HUB2].present = 1;
    dev[HUB2].port_dev[3] = KBD + 1;
    dev[HUB].port_dev[2] = HUB2 + 1;
    dev[HUB].port_chg[2] |= 1;
    assert(enumerate() && uh.msg == UH_MSG_MIDI && uh.hub[1].addr == 3 && dev[KBD].addr == 11);
    assert(root_resets == 1 && dev[HUB].seen_set_cfg == 1);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;

    /* low speed behind the hub: not reset or probed, LOW SPEED rather than NO MIDI DEVICE */
    connect(HUB);
    dev[HUB].port_dev[3] = 0;
    dev[HUB].port_ls[1] = 1;
    host_on();
    assert(!enumerate() && uh.msg == UH_MSG_LOW && !port_resets[1] && !dev[STICK].seen_probe);
    assert(scan_has("P1 0301 LOW SPEED"));
    uh.msg = 0;
    idle_hub(300);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
    puts("USB host: a hub behind a hub (scan, addresses, idle hot-plug, unplug), a third hub, low speed behind a hub: OK");
}

static void ack_tx(void)
{
    const uint8_t *p = ep_tadr[1];
    assert(regs[1][17] & 1u);
    assert(ep_cnt[1] && ep_cnt[1] <= uh.out_mps && !(ep_cnt[1] & 3u));
    for (uint32_t i = 0; i < ep_cnt[1]; i += 4u) {
        assert(wire_n < sizeof wire / sizeof wire[0]);
        wire[wire_n++] = (uint32_t)p[i] | (uint32_t)p[i+1] << 8 | (uint32_t)p[i+2] << 16 | (uint32_t)p[i+3] << 24;
    }
    regs[1][17] = 0;                                   /* ACK empties the FIFO and clears TXPKTRDY */
}

static void recover_host(void)
{
    uh_task(fm1_ms);
    assert(!uh.run && !uh.fault && midi_in_overflow && mo_r == mo_w);
    midi_in_overflow = 0;                                 /* the production audio ISR consumes this */
    assert(enumerate());
}

#if UH_MULTI
/* ------------------------------------------- several devices (UH_MULTI) --- */
static uint32_t got[16][64], got_n[16];                 /* what each address took, as ACKed */
static uint8_t no_ack[5];                               /* a host endpoint whose OUT the device does not ACK yet */

static void pump(int n)                                 /* TIMER5 polls (a ms each); each OUT under way ACKed and kept */
{
    while (n--) {
        fm1_ms++;
        usb_poll();
        deliver_rx();
        for (uint32_t e = 1; e <= 4; e++)
            if ((regs[e][17] & 1u) && !(regs[e][17] & 0x80u) && !no_ack[e]) {
                const uint8_t *p = ep_tadr[e];
                uint8_t a = tx_at[e];
                dev_t_ *d = by_addr(a);
                int took = !d || dv_out[d - dev] == hw_tx[e];
                if (d && took) dv_out[d - dev] ^= 1u;
                if (!took && (p[0] | p[1] | p[2] | p[3])) tog_lost++;
                hw_tx[e] ^= 1u;
                for (uint32_t i = 0; took && i < ep_cnt[e]; i += 4u)
                    if (got_n[a & 15u] < 64u)
                        got[a & 15u][got_n[a & 15u]++] = (uint32_t)p[i] | (uint32_t)p[i + 1] << 8 |
                                                         (uint32_t)p[i + 2] << 16 | (uint32_t)p[i + 3] << 24;
                regs[e][17] = 0;
            }
    }
}
static void got_clear(void) { memset(got_n, 0, sizeof got_n); }
static void tick_main(int n)                            /* the main loop and TIMER5 together */
{
    while (n--) {
        fm1_ms += 20;
        uh_task(fm1_ms);
        pump(8);
    }
}

/* one device: its turns, a NAK past the limit keeps the packet, errors and a stall drop it (direct: the bus again) */
static void test_host_output_multi(int via_hub)
{
    connect(via_hub ? HUB : KBD);
    host_on(); assert(enumerate());
    assert(usb_midi_out_ready() && !usb.config && uh_d[0].addr == dev[KBD].addr);
    assert(regs[1][24] == 0x22 && regs[1][25] == UH_NAK_TX && regs[1][26] == 0x21 && regs[1][27] == UH_NAK_RX);
    uint32_t first = mo_r, toggles = tx_toggle_clears;
    for (uint32_t i = 0; i < MQ; i++)
        assert(midi_track_emit(0x09u | (0x90u | (i & 15u)) << 8 | i << 16 | 93u << 24));
    assert(!midi_track_emit(0x003c8008u));
    usb_poll();
    assert(ep_cnt[1] == 64 && mo_r == first && (regs[1][17] & 1u));
    uint8_t pending[64]; memcpy(pending, ep_tadr[1], 64);
    regs[1][17] = 0x81; usb_poll();                     /* NAKed past the limit: held; alone, its next turn at once:
                                                         * the same FIFO and toggle again */
    assert((regs[1][17] & 1u) && !uh_d[0].held && mo_r == first && !memcmp(pending, ep_tadr[1], 64) &&
           tx_toggle_clears == toggles);
    regs[1][17] = 0x04; usb_poll();                     /* a transient error: the same packet */
    assert(mo_r == first && (regs[1][17] & 1u) && !memcmp(pending, ep_tadr[1], 64));
    got_clear();
    for (int k = 0; k < 40 && mo_r != mo_w; k++) pump(1);
    assert(mo_r == mo_w && got_n[dev[KBD].addr] == MQ && !faddr_moves_busy);
    for (uint32_t i = 0; i < MQ; i++)
        assert(got[dev[KBD].addr][i] == (0x09u | (0x90u | (i & 15u)) << 8 | i << 16 | 93u << 24));
    /* input goes on between the OUTs */
    push_packet(0x643C9009u); pump(6);
    assert(mi_w - mi_r == 1 && midi_in_q[mi_r % MQ] == IN1(0x643C9009u));
    mi_r = mi_w;
    /* a stall: dropped (direct: the bus reset and the device found again; behind the hub: alone, the hub kept) */
    assert(midi_track_emit(0x643c9009u)); no_ack[1] = 1; usb_poll(); regs[1][17] = 0x20; usb_poll(); no_ack[1] = 0;
    assert(uh_d[0].dead);
    uh_task(fm1_ms);
    if (!via_hub) {
        assert(uh.fault); uh_task(fm1_ms);
        assert(!uh.run && !uh.fault && uh.msg == UH_MSG_LOST && mo_r == mo_w && midi_in_overflow);
        midi_in_overflow = 0; uh.msg = 0;
        assert(enumerate() && uh_d[0].addr && root_resets == 2);
    } else {
        assert(!uh.run && !uh_d[0].addr && uh.msg == UH_MSG_LOST && mo_r == mo_w && root_resets == 1);
        uh.msg = 0; midi_in_overflow = 0;
        dev[HUB].port_chg[3] |= 1;                      /* (a real unplug and plug again would say so) */
        tick_main(20);
        assert(uh.run && uh_d[0].addr == 4 && uh.msg == UH_MSG_MIDI && root_resets == 1);
        uh.msg = 0;
    }
    /* 500 ms without an ACK: dropped */
    assert(midi_track_emit(0x643c9009u)); no_ack[1] = 1; usb_poll();
    fm1_ms += 500; usb_poll(); no_ack[1] = 0;
    assert(uh_d[0].dead);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0; midi_in_overflow = 0;
    assert(!uh.on && !uh.run);
    printf("USB host OUT %s (several-device build): turns, NAK limit held and sent again, errors, drops: OK\n",
           via_hub ? "behind a hub" : "direct");
}

/* devices on the hub at once: a slot each (its name, its endpoint), in and out apart, the queue kept for the slowest,
 * one NAKing or dropped while the others play, hot-plug while playing, a slot kept for its device, a fifth left out */
static void test_several(void)
{
    uint32_t a1, a2, a3;
    memset(uh_mid, 0, sizeof uh_mid);                   /* (a unit that never had a device: no ports known) */
    connect(HUB);
    dev[HUB].port_dev[1] = 0;
    dev[HUB].port_dev[2] = KBD2 + 1;                    /* port 2 KBD2, port 3 the keyboard */
    host_on();
    assert(enumerate() && uh.msg == UH_MSG_MIDI);
    uh.msg = 0;
    a1 = dev[KBD2].addr; a2 = dev[KBD].addr;
    assert(a1 == 3 && a2 == 4 && uh_d[0].addr == a1 && uh_d[1].addr == a2 && !uh_d[2].addr);
    assert(!strcmp(uh_d[0].name, "ANA SYNTH 2") && !strcmp(uh_d[1].name, "DIGITONE"));
    assert(uh_d[0].id == (0x1209u << 16 | (0x100u + KBD2)) && uh_d[1].id == (0x1209u << 16 | 1u));
    assert(scan_has("DEV 1 ANA SYNTH 2") && scan_has("DEV 2 DIGITONE") && scan_has("  ID 1209:0001"));
    assert(regs[1][26] == 0x21 && regs[2][26] == 0x21 && ep_radr[1] != ep_radr[2] && ep_tadr[1] != ep_tadr[2]);
    /* in: each device's events, its slot + 1 in the cable bits */
    push_to(KBD, 0x643C9009u);
    push_to(KBD2, 0x403E9109u);
    push_to(KBD, 0x0000F80Fu);
    pump(30);
    assert(mi_w - mi_r == 3 && !faddr_moves_busy);
    {
        int seen1 = 0, seen2 = 0;
        for (uint32_t i = mi_r; i != mi_w; i++) {
            uint32_t p = midi_in_q[i % MQ];
            if (p == 0x403E9119u) seen1++;
            if (p == 0x643C9029u || p == 0x0000F82Fu) seen2++;
            assert(midi_in_source[i % MQ] == 1);
        }
        assert(seen1 == 1 && seen2 == 2);
    }
    mi_r = mi_w;
    /* out: cable 0 to both, bit 0 to DEV 1 only, bit 1 to DEV 2 only, the cable 0 on the wire */
    got_clear();
    assert(midi_track_emit(0x643C9009u));
    assert(midi_track_emit(0x643D9019u));
    assert(midi_track_emit(0x643E9029u));
    pump(20);
    assert(mo_r == mo_w && !faddr_moves_busy);
    assert(got_n[a1] == 2 && got[a1][0] == 0x643C9009u && got[a1][1] == 0x643D9009u);
    assert(got_n[a2] == 2 && got[a2][0] == 0x643C9009u && got[a2][1] == 0x643E9009u);
    /* the queue waits for the slowest: DEV 1 NAKs, DEV 2 plays on; then DEV 1 is dropped after 500 ms */
    got_clear();
    dev[KBD2].nak_out = 1;
    for (uint32_t i = 0; i < 4; i++) assert(midi_track_emit(0x643C9009u + (i << 16)));
    pump(20);
    assert(got_n[a2] == 4 && !got_n[a1] && mo_r != mo_w && (uh_d[0].held || uh_d[0].busy & 1u) && !faddr_moves_busy);
    fm1_ms += 500; pump(4);
    assert(uh_d[0].dead);
    tick_main(1);
    assert(!uh_d[0].addr && uh_d[1].addr == a2 && uh.run && uh.msg == UH_MSG_LOST && mo_r == mo_w);
    uh.msg = 0; midi_in_overflow = 0;
    got_clear();
    assert(midi_track_emit(0x643C9009u)); pump(10);
    assert(got_n[a2] == 1);
    /* a hot-plug while DEV 2 plays: the free slot (DEV 1's), a port never used (DEV 3); DEV 2's notes go on during the
     * enumeration */
    dev[HUB].port_dev[4] = KBD3 + 1;
    dev[HUB].port_dev[2] = 0;                           /* (DEV 1 off the hub meanwhile) */
    got_clear();
    for (int k = 0; k < 40 && !uh_d[0].addr; k++) {
        if (k == 1) dev[HUB].port_chg[4] |= 1;
        assert(midi_track_emit(0x643C9029u));
        tick_main(1);
    }
    a3 = dev[KBD3].addr;
    assert(uh_d[0].addr == a3 && uh_d[0].lp == 2 && a3 == 5 && uh.msg == UH_MSG_MIDI && got_n[a2] > 0 && !faddr_moves_busy);
    assert(!strcmp(uh_d[0].name, "DIGITONE"));          /* ("Elektron Digitone": the model) */
    assert(scan_has("DEV 3 DIGITONE"));
    uh.msg = 0;
    pump(10);
    assert(mo_r == mo_w);
    /* DEV 1 plugged in again: its own port back (in the free slot) */
    dev[KBD2].nak_out = 0;
    dev[HUB].port_dev[2] = KBD2 + 1;
    dev[HUB].port_chg[2] |= 1;
    tick_main(30);
    assert(uh_d[2].addr == a1 && uh_d[2].lp == 0 && uh_d[2].id == (0x1209u << 16 | (0x100u + KBD2)) && !faddr_moves_busy);
    uh.msg = 0;
    /* one unplugged from the hub: dropped by its port's change, the others kept */
    dev[HUB].port_dev[3] = 0;
    dev[HUB].port_en[3] = 0;
    dev[HUB].port_chg[3] |= 1;
    tick_main(30);
    assert(!uh_d[1].addr && uh_d[2].addr == a1 && uh_d[0].addr == a3 && uh.run);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0; midi_in_overflow = 0;

    /* the ports kept (the settings' uh_mid): the host on again with the hub's ports the other way round, the devices
     * come in another order and still each has its DEV n; the cable bits are the port's, in and out */
    assert(uh_mid[0] == (0x1209u << 16 | (0x100u + KBD2)) && uh_mid[1] == (0x1209u << 16 | 1u) &&
           uh_mid[2] == (0x1209u << 16 | (0x100u + KBD3)) && !uh_mid[3]);
    connect(HUB);
    memset(dev[HUB].port_dev, 0, sizeof dev[HUB].port_dev);
    dev[HUB].port_dev[1] = KBD + 1;                     /* (the keyboard, DEV 2, first now; then DEV 1) */
    dev[HUB].port_dev[2] = KBD2 + 1;
    host_on();
    assert(enumerate());
    a1 = dev[KBD2].addr; a2 = dev[KBD].addr;
    assert(uh_d[0].addr == a2 && uh_d[0].lp == 1 && uh_d[1].addr == a1 && uh_d[1].lp == 0);
    assert(scan_has("DEV 2 DIGITONE") && scan_has("DEV 1 ANA SYNTH 2"));
    got_clear();
    assert(midi_track_emit(0x643D9019u));               /* DEV 1 only: KBD2, in slot 1 */
    assert(midi_track_emit(0x643E9029u));               /* DEV 2 only: the keyboard, in slot 0 */
    pump(20);
    assert(got_n[a1] == 1 && got[a1][0] == 0x643D9009u && got_n[a2] == 1 && got[a2][0] == 0x643E9009u);
    mi_r = mi_w;
    push_to(KBD, 0x643C9009u);
    pump(30);
    assert(mi_w - mi_r == 1 && midi_in_q[mi_r % MQ] == 0x643C9029u);   /* (in from DEV 2: its port in the cable bits) */
    mi_r = mi_w;
    /* FX > DEVICES: DEV 1 and DEV 2 swap, playing: at once, out and in */
    uh_port_swap(0, 1);
    assert(uh_d[0].lp == 0 && uh_d[1].lp == 1 && uh_mid[0] == (0x1209u << 16 | 1u));
    got_clear();
    assert(midi_track_emit(0x643D9019u));               /* DEV 1 now the keyboard */
    pump(20);
    assert(got_n[a2] == 1 && !got_n[a1]);
    push_to(KBD, 0x643C9009u);
    pump(30);
    assert(mi_w - mi_r == 1 && midi_in_q[mi_r % MQ] == 0x643C9019u);
    mi_r = mi_w;
    /* forget: not a port whose device plays; DEV 3's (away) yes, and a new device takes the first free port */
    uh_port_forget(0);
    assert(uh_mid[0]);
    uh_port_forget(2);
    assert(!uh_mid[2]);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0; midi_in_overflow = 0;
    assert(uh_mid[0] && uh_mid[1]);                     /* (the host off: the ports stay theirs) */

    /* five devices: four slots (EP1..EP4), the fifth left alone (a fresh unit: the ports in the slots' order) */
    memset(uh_mid, 0, sizeof uh_mid);
    connect(HUB);
    memset(dev[HUB].port_dev, 0, sizeof dev[HUB].port_dev);
    dev[HUB].port_dev[1] = HUB2 + 1;
    dev[HUB].port_dev[2] = KBD2 + 1;
    dev[HUB].port_dev[3] = KBD + 1;
    dev[HUB].port_dev[4] = KBD3 + 1;
    dev[HUB2].port_dev[1] = KBD4 + 1;
    dev[HUB2].port_dev[2] = KBD5 + 1;
    host_on();
    assert(enumerate());
    assert(uh_d[0].addr && uh_d[1].addr && uh_d[2].addr && uh_d[3].addr);
    assert(uh_d[0].at == 0x21 && uh_d[1].at == 0x22);  /* (hub 2's first: its port is hub 1's 1) */
    assert(!strcmp(uh_d[0].name, "EP 40 RIDDIM") && !strcmp(uh_d[1].name, "SUPERCALIFRA"));   /* (two words dropped; one
                                                         * word cut) */
    assert(dev[KBD5].addr && dev[KBD5].cfg);           /* (the fifth configured, given no slot) */
    got_clear();
    assert(midi_track_emit(0x643C9089u));               /* DEV 4 only: EP4 */
    pump(10);
    assert(got_n[uh_d[3].addr] == 1 && got[uh_d[3].addr][0] == 0x643C9009u && ep_tadr[4] == uh_txb[3]);
    for (uint32_t s = 0; s < 3; s++) assert(!got_n[uh_d[s].addr]);
    push_to((int)(dev[KBD3].addr == uh_d[3].addr ? KBD3 : KBD), 0x643C9009u);
    pump(30);
    assert(!faddr_moves_busy);
    /* the cable goes: all of them end, as with one */
    bus_dead = 1; line_state = 0; pump(20);
    assert(uh.fault);
    uh_task(fm1_ms);
    assert(!uh.run && !uh_d[0].addr && !uh_d[3].addr && uh.msg == UH_MSG_LOST);
    bus_dead = 0;
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0; midi_in_overflow = 0;
    puts("USB host (several-device build): 2..5 devices, names, in and out apart, NAK, drop, hot-plug, slots kept, EP4: OK");
}
#endif

#if UH_CDC
/* ------------------------------------------------ crow (UH_CDC: USB serial) --- */
static char ct_q[256], ct_in[256], ct_got[512];         /* crow.c's side: lines to send, text that came, what crow took */
static uint32_t ct_qn, ct_inn, ct_gotn, ct_pkts, ct_bad;
static int crow_wants(void) { return ct_qn != 0; }
static uint32_t crow_take(uint8_t *b, uint32_t max)
{
    uint32_t n = ct_qn < max ? ct_qn : max;
    memcpy(b, ct_q, n);
    memmove(ct_q, ct_q + n, ct_qn - n);
    ct_qn -= n;
    return n;
}
static void crow_in(const uint8_t *b, uint32_t n)
{
    for (uint32_t i = 0; i < n && ct_inn + 1u < sizeof ct_in; i++) ct_in[ct_inn++] = (char)b[i];
    ct_in[ct_inn] = 0;
}
static void ct_send(const char *t) { uint32_t n = (uint32_t)strlen(t); memcpy(ct_q + ct_qn, t, n); ct_qn += n; }
static void ct_pump(int n)                              /* TIMER5's turns (a ms each); what crow takes (ACKed) kept as
                                                         * text */
{
    while (n--) {
        fm1_ms++;
        usb_poll();
        deliver_rx();
        for (uint32_t e = 1; e <= 4; e++)
            if ((regs[e][17] & 1u) && !(regs[e][17] & 0x80u) && dev[CROW].addr && tx_at[e] == dev[CROW].addr) {
                if (!ep_cnt[e] || ((const uint8_t *)ep_tadr[e])[ep_cnt[e] - 1u] != '\n' || ep_cnt[e] > 64u) ct_bad++;
                memcpy(ct_got + ct_gotn, ep_tadr[e], ep_cnt[e]);
                ct_gotn += ep_cnt[e];
                ct_got[ct_gotn] = 0;
                ct_pkts++;
                regs[e][17] = 0;
            } else if ((regs[e][17] & 1u) && !(regs[e][17] & 0x80u) && !no_ack[e]) {   /* (the others: as pump) */
                const uint8_t *p = ep_tadr[e];
                uint8_t a = tx_at[e];
                dev_t_ *d = by_addr(a);
                int took = !d || dv_out[d - dev] == hw_tx[e];
                if (d && took) dv_out[d - dev] ^= 1u;
                if (!took && (p[0] | p[1] | p[2] | p[3])) tog_lost++;
                hw_tx[e] ^= 1u;
                for (uint32_t i = 0; took && i < ep_cnt[e]; i += 4u)
                    if (got_n[a & 15u] < 64u)
                        got[a & 15u][got_n[a & 15u]++] = (uint32_t)p[i] | (uint32_t)p[i + 1] << 8 |
                                                         (uint32_t)p[i + 2] << 16 | (uint32_t)p[i + 3] << 24;
                regs[e][17] = 0;
            }
    }
}
static void ct_reply(const char *t)                     /* crow says t (one IN packet) */
{
    uint8_t *q = rx_q[CROW][rx_head[CROW] % 8];
    uint32_t n = (uint32_t)strlen(t);
    memcpy(q, t, n);
    rx_n[CROW][rx_head[CROW] % 8] = (uint8_t)n;
    rx_head[CROW]++;
}
/* crow on the hub with a MIDI device: its serial pair found (a MIDI interface would win), a slot of its own kind
 * named CROW, its OUT whole lines from crow.c, never the MIDI queue's; its IN to crow.c, never the MIDI ring; another
 * serial gadget left alone; one crow at a time; unplugged: gone */
static void test_crow(void)
{
    uh_midi_t m;
    uint32_t s, kb, cs = 0, ca;
    assert(!uh_parse_midi(crow_cfg, sizeof crow_cfg, &m) && m.c_in == 1 && m.c_out == 1 && m.c_mps == 64);
    assert(uh_parse_midi(kbd_cfg, kbd_cfg_len, &m) && !m.c_in && !m.c_out);
    connect(HUB);
    dev[HUB].port_dev[1] = SERIAL + 1;                  /* port 1 a serial gadget, 2 crow, 3 the keyboard */
    dev[HUB].port_dev[2] = CROW + 1;
    host_on();
    assert(enumerate() && uh.msg == UH_MSG_MIDI);
    uh.msg = 0;
    ca = dev[CROW].addr;
    for (s = 0; s < UH_DEVS; s++) if (uh_d[s].addr == ca) cs = s + 1u;
    kb = uh_d[0].addr == dev[KBD].addr ? 0u : 1u;
    assert(cs && uh_crow == cs && uh_d[cs - 1u].cdc && !uh_d[kb].cdc && dev[CROW].cfg == 1 && !strcmp(uh_d[cs - 1u].name, "CROW"));
    assert(dev[SERIAL].cfg == 1 && dev[SERIAL].addr);   /* (configured, then left: not crow) */
    for (s = 0; s < UH_DEVS; s++) assert(!uh_d[s].addr || uh_d[s].addr != dev[SERIAL].addr);
    {
        char line[24] = "DEV 1 CROW";
        line[4] = (char)('0' + cs);
        assert(scan_has(line) && scan_has("  ID 1209:5740"));
    }
    assert(uh.out_mps == 64 && regs[cs][24] == 0x21 && regs[cs][26] == 0x21);   /* (crow's bulk pair on its endpoint) */
    /* MIDI to every device: the keyboard gets it, crow nothing, and the queue does not wait for crow */
    got_clear(); ct_gotn = ct_pkts = ct_bad = 0;
    assert(midi_track_emit(0x643C9009u));
    pump(20);
    assert(mo_r == mo_w && got_n[dev[KBD].addr] == 1 && !got_n[ca] && !faddr_moves_busy);
    /* crow.c's lines: on crow's turns, whole as crow.c gives them */
    ct_send("crow.reset()\noutput[1].volts=5\n");
    ct_pump(20);
    assert(!ct_qn && !strcmp(ct_got, "crow.reset()\noutput[1].volts=5\n") && !ct_bad && !faddr_moves_busy);
    /* crow NAKs (busy): the packet held and sent again, the keyboard plays on */
    dev[CROW].nak_out = 1; ct_gotn = 0; got_clear();
    ct_send("output[2].volts=1.5\n");
    assert(midi_track_emit(0x643D9009u));
    ct_pump(10);
    assert(!ct_gotn && got_n[dev[KBD].addr] == 1 && (uh_d[cs - 1u].held || uh_d[cs - 1u].busy & 1u));
    dev[CROW].nak_out = 0; ct_pump(10);
    assert(!strcmp(ct_got, "output[2].volts=1.5\n") && !ct_bad);
    /* crow says something: to crow.c, the MIDI ring untouched */
    ct_inn = 0;
    ct_reply("^^stream(1,2.5)\n\r");
    ct_reply("^^change(2,1)\n\r");
    ct_pump(20);
    assert(!strcmp(ct_in, "^^stream(1,2.5)\n\r^^change(2,1)\n\r") && mi_w == mi_r);
    /* unplugged from the hub: gone, the keyboard plays on */
    dev[HUB].port_dev[2] = 0; dev[HUB].port_en[2] = 0; dev[HUB].port_chg[2] |= 1;
    tick_main(30);
    assert(!uh_crow && !uh_d[cs - 1u].addr && uh_d[kb].addr == dev[KBD].addr && uh.run);
    /* plugged in again: its slot back */
    dev[HUB].port_dev[2] = CROW + 1; dev[HUB].port_chg[2] |= 1;
    tick_main(30);
    assert(uh_crow == cs && uh_d[cs - 1u].cdc);
    /* a second crow: one at a time (left alone) */
    dev[SERIAL].name = "crow: telephone line";
    dev[HUB].port_chg[1] |= 1;
    tick_main(30);
    for (s = 0; s < UH_DEVS; s++) assert(!uh_d[s].addr || uh_d[s].addr != dev[SERIAL].addr);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0; midi_in_overflow = 0;
    assert(!uh_crow);
    puts("USB host (UH_CDC): crow found beside a keyboard, CROW, whole lines on its turns, NAK held, its text in, "
         "another serial left, unplug and back, one crow: OK");
}

/* a grid (an OXI One in grid mode: a serial device named "monome") beside crow and a keyboard: left alone since the
 * grid left Tessera MIDI (2026-12): no slot, no DTR; crow and the keyboard as ever */
static void test_grid(void)
{
    uint32_t s;
    connect(HUB);
    dev[HUB].port_dev[1] = GRID + 1;                    /* port 1 the grid, 2 crow, 3 the keyboard */
    dev[HUB].port_dev[2] = CROW + 1;
    host_on();
    assert(enumerate());
    tick_main(30);
    uh.msg = 0;
    for (s = 0; s < UH_DEVS; s++) assert(!uh_d[s].addr || uh_d[s].addr != dev[GRID].addr);
    assert(uh_crow && !dev[GRID].line_state);
    got_clear();
    assert(midi_track_emit(0x643C9009u));
    pump(20);
    assert(mo_r == mo_w && got_n[dev[KBD].addr] == 1);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0; midi_in_overflow = 0;
    assert(!uh_crow);
    puts("USB host (UH_CDC): a grid (\"monome\") is left alone beside crow and a keyboard: OK");
}
#endif

static void test_host_output(int via_hub)
{
#if UH_MULTI
    test_host_output_multi(via_hub);
    return;
#endif
    connect(via_hub ? HUB : KBD);
    host_on(); assert(enumerate());
    assert(usb_midi_out_ready() && !usb.config);
    line_state = 0; usb_poll(); assert(uh.run);        /* an EOP sample is not an unplug */
    line_state = 2; usb_poll(); assert(uh.run && !uh.line_idle);
    assert(regs[1][24] == 0x22 && regs[1][25] == 0 && regs[1][18] == 0x20);
    uint32_t first = mo_r, toggles = tx_toggle_clears;
    for (uint32_t i = 0; i < MQ; i++)
        assert(midi_track_emit(0x09u | (0x90u | (i & 15u)) << 8 | i << 16 | 93u << 24));
    assert(!midi_track_emit(0x003c8008u));               /* full: releases remain CPU0's responsibility */
    usb_poll();
    assert(uh.tx_count == 16 && mo_r == first && ep_cnt[1] == 64);
    uint8_t pending[64]; memcpy(pending, ep_tadr[1], 64);
    push_packet(0x643c9009u); poll_n(8);                /* input continues while output is busy */
    assert(mi_w == 1 && mo_r == first && !memcmp(pending, ep_tadr[1], 64));
    regs[1][17] = 0x80; usb_poll();                    /* NAK: retain ring and data */
    assert(mo_r == first && tx_toggle_clears == toggles);
    regs[1][17] = 0x04; usb_poll();                    /* transient bus error: same packet/toggle */
    assert(mo_r == first && !memcmp(pending, ep_tadr[1], 64) && tx_toggle_clears == toggles);
    while (mo_r != mo_w) { ack_tx(); usb_poll(); }
    assert(wire_n == MQ && !uh.tx_count);
    for (uint32_t i = 0; i < MQ; i++)
        assert(wire[i] == (0x09u | (0x90u | (i & 15u)) << 8 | i << 16 | 93u << 24));
    /* Ring wrap and short packets preserve release/controller order. */
    assert(midi_track_emit(0x003c8008u)); assert(midi_track_emit(0x000040bbu));
    usb_poll(); assert(ep_cnt[1] == 8 && mo_w - mo_r == 2);
    ack_tx(); usb_poll(); assert(wire[MQ] == 0x003c8008u && wire[MQ+1] == 0x000040bbu);
    /* A stall discards old queued note-ons and requests cleanup, then re-enumerates. */
    assert(midi_track_emit(0x643c9009u)); usb_poll(); regs[1][17] = 0x20; usb_poll();
    assert(uh.fault && !uh.run && !midi_track_emit(0x643d9009u)); recover_host();
    assert(mo_r == mo_w && !uh.tx_count);
    /* Persistent errors and an unresponsive/NAKing output have bounded recovery. */
    assert(midi_track_emit(0x643c9009u)); usb_poll();
    for (uint32_t i = 0; i < UH_MAX_ERRORS; i++) { regs[1][17] = 4; usb_poll(); }
    assert(uh.fault); recover_host();
    assert(midi_track_emit(0x643c9009u)); usb_poll(); fm1_ms += 500; usb_poll();
    assert(uh.fault); recover_host();
    /* Device audio/capture preferences wait for HOST OFF, never resetting active host DMA. */
    uint32_t off = off_count, type = regs[1][24];
    ua_off_set(UA_OFF_REC, !!(ua_off & UA_OFF_REC), fm1_ms); fm1_ms += 1000;
    assert(!ua_off_apply(fm1_ms) && uh.run && off_count == off && regs[1][24] == type);
    usb_replug(fm1_ms); assert(uh.run && off_count == off);
    uh.want = 0; uh_task(fm1_ms);
    assert(ua_off_apply(fm1_ms) == 1 && !uh.on && !usb_midi_out_ready());
    usb_retry(fm1_ms + 1000); usb.config = 1;
    assert(midi_track_emit(0x643c9009u));               /* ordinary computer-facing output remains available */
    usb.config = usb.up = 0; mo_r = mo_w;
    printf("USB host OUT %s: duplex, ACK ownership, NAK/error retries, bounded faults, mode settings: OK\n",
           via_hub ? "behind a hub" : "direct");
}

static void test_endpoint_selection(void)
{
    uh_midi_t m;
    uint8_t d[] = {9,2,41,0,1,1,0,0x80,50,
                  9,4,2,1,1,1,3,0,0, 7,5,2,2,8,0,0,
                  9,4,2,2,1,1,3,0,0, 7,5,0x81,2,64,0,0};
    assert(uh_parse_midi(d, sizeof d, &m) && m.alt == 1 && m.out_ep == 2 && m.out_mps == 8 && !m.in_ep);
    d[14] = 0;                                        /* first alternate isn't MIDI: use second */
    assert(uh_parse_midi(d, sizeof d, &m) && m.alt == 2 && m.in_ep == 1 && !m.out_ep);
    d[32] = 2;                                        /* MIDI 2.0 protocol is not a MIDI 1.0 event stream */
    assert(!uh_parse_midi(d, sizeof d, &m));
    d[32] = 0; d[38] = 0;                             /* invalid packet size */
    assert(!uh_parse_midi(d, sizeof d, &m));
    /* A receive-only controller rejects output; an output-only synth is still enumerated. */
    connect(KBD); kbd_cfg_len = build_kbd_cfg(kbd_cfg, 0);
    host_on(); assert(enumerate() && uh.in_ep && !uh.out_mps && !midi_track_emit(0x643c9009u));
    uh.want = 0; uh_task(fm1_ms);
    connect(KBD);
    kbd_cfg_len = 25; memcpy(kbd_cfg, d, 25); kbd_cfg[14] = 1;
    kbd_cfg[2] = 25;
    host_on(); assert(enumerate() && !uh.in_ep && uh.out_mps == 8 && dev[KBD].alt == 1);
    for (uint32_t i = 0; i < 3; i++) assert(midi_track_emit(0x643c9009u + (i << 16)));
    usb_poll(); assert(ep_cnt[1] == 8); ack_tx(); usb_poll();
    assert(ep_cnt[1] == 4); ack_tx(); usb_poll(); assert(wire_n == 3 && mo_r == mo_w);
    line_state = 0; poll_n(16); assert(!uh.run && uh.fault); /* idle output-only unplug still detected */
    uh.want = 0; uh_task(fm1_ms);
    puts("USB host: output-only synth, input-only controller, alternate boundaries, protocol/packet validation: OK");
}

/* #1110: a high-speed device (Elektron's Digitone in USB MIDI mode) running at full speed that lists its high-speed
 * bulk size, 512: taken as 64. Sizes no full-speed bulk endpoint has stay out; ABOUT's MS line shows what was listed. */
static void test_hs_sizes(void)
{
    static uint8_t d[] = {9,2,101,0,2,1,0,0x80,50,
                          9,4,0,0,0,1,1,0,0, 9,0x24,1,0,1,9,0,1,1,
                          9,4,1,0,2,1,3,0,0, 7,0x24,1,0,1,65,0, 6,0x24,2,1,1,0, 6,0x24,2,2,2,0,
                          9,0x24,3,1,3,1,2,1,0, 9,0x24,3,2,4,1,1,1,0,
                          9,5,0x01,2,0x00,0x02,0,0,0, 5,0x25,1,1,1,
                          9,5,0x81,2,0x00,0x02,0,0,0, 5,0x25,1,1,3};
    uh_midi_t m;
    uh_desc_t w;
    char b[24];
    uint32_t i;
    assert(sizeof d == 101);
    uh_desc_start(&w, &m);
    uh_desc_feed(&w, d, sizeof d);
    assert(m.found && m.iface == 1 && m.in_ep == 1 && m.in_mps == 64 && m.out_ep == 1 && m.out_mps == 64);
    assert(w.ms && !w.ms_proto && w.ms_n == 2 && w.ms_ea[0] == 0x01 && w.ms_type[0] == 2 && w.ms_mps[0] == 512);
    d[78] = 0x01; d[92] = 0x01;                      /* 256: taken as 64 too */
    assert(uh_parse_midi(d, sizeof d, &m) && m.in_mps == 64 && m.out_mps == 64);
    d[77] = 100; d[78] = 0; d[91] = 100; d[92] = 0;  /* 100: no bulk endpoint's size */
    assert(!uh_parse_midi(d, sizeof d, &m));
    d[76] = 1; d[90] = 1;                            /* isochronous: never MIDI */
    assert(!uh_parse_midi(d, sizeof d, &m));
    d[76] = 3; d[79] = 1; d[90] = 3; d[93] = 1;      /* interrupt, 100: taken as 64 */
    assert(uh_parse_midi(d, sizeof d, &m) && m.in_type == 3 && m.in_mps == 64 && m.out_mps == 64);
    d[76] = 2; d[77] = 0; d[78] = 2; d[79] = 0; d[90] = 2; d[91] = 0; d[92] = 2; d[93] = 0;   /* back to 512 */
    for (int via_hub = 0; via_hub < 2; via_hub++) {  /* enumerated and playing, direct and behind a hub */
        connect(via_hub ? HUB : KBD);
        dev[KBD].cfgd = d;
        dev[KBD].cfglen = sizeof d;
        dev[KBD].mps0 = 64;
        host_on();
        assert(enumerate() && uh.msg == UH_MSG_MIDI);
        uh.msg = 0;
        assert(uh.in_ep == 1 && uh.out_mps == 64);
        push_packet(0x643C9009u);
        poll_n(4);
        assert(mi_w - mi_r == 1 && midi_in_q[mi_r % MQ] == IN1(0x643C9009u));
        mi_r = mi_w;
        for (i = 0; uh_diag_line(i, b); i++)
            assert(strlen(b) < sizeof b && strncmp(b, "MS ", 3));   /* (found: no MS line) */
        uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
    }
    for (int k = 0; k < 2; k++) {                    /* not usable: the MS line says what it lists */
        if (k) d[34] = 2;                            /* MIDI 2.0 only */
        else d[77] = d[91] = 100, d[78] = d[92] = 0;   /* bulk 100 */
        connect(KBD);
        dev[KBD].cfgd = d;
        dev[KBD].cfglen = sizeof d;
        host_on();
        assert(!enumerate() && scan_has("ROOT FS NO MIDI 01"));
        assert(scan_has(k ? "MS 2 OUT B512 IN B512" : "MS 0 OUT B100 IN B100"));
        uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
        d[34] = 0; d[77] = d[91] = 0; d[78] = d[92] = 2;
    }
    puts("USB host: a high-speed device at full speed (bulk 512 as 64), sizes kept out, ABOUT's MS line: OK");
}

/* An audio interface with MIDI: IAD, audio control, two audio streaming interfaces of three formats with eight
 * rates each, then the MIDI streaming interface, then DFU. *midi_at = where the MIDI interface starts. */
static uint16_t build_audio_cfg(uint8_t *d, uint32_t *midi_at)
{
    static const uint8_t head[] = {9, 2, 0, 0, 5, 1, 0, 0x80, 250, 8, 0x0B, 0, 4, 1, 0, 0, 0};
    static const uint8_t ac[] = {
        9, 4, 0, 0, 0, 1, 1, 0, 0,
        10, 0x24, 1, 0, 1, 71, 0, 2, 1, 2,
        12, 0x24, 2, 1, 1, 1, 0, 2, 3, 0, 0, 0,         /* USB streaming in, line out */
        12, 0x24, 2, 4, 1, 2, 0, 2, 3, 0, 0, 0,
        9, 0x24, 3, 3, 1, 3, 0, 1, 0,
        9, 0x24, 3, 6, 1, 1, 0, 4, 0,
        10, 0x24, 6, 2, 1, 1, 1, 0, 0, 0,
    };
    static const uint8_t midi[] = {
        9, 4, 3, 0, 2, 1, 3, 0, 0,
        7, 0x24, 1, 0, 1, 0x41, 0,
        6, 0x24, 2, 1, 1, 0,
        9, 0x24, 3, 1, 3, 1, 2, 1, 0,
        9, 5, 0x02, 2, 64, 0, 0, 0, 0,
        5, 0x25, 1, 1, 1,
        9, 5, 0x81, 2, 64, 0, 0, 0, 0,
        5, 0x25, 1, 1, 3,
    };
    static const uint8_t dfu[] = {9, 4, 4, 0, 0, 0xFE, 1, 1, 0, 9, 0x21, 1, 0xFF, 0, 0, 4, 0x10, 1};
    uint32_t n = 0, f, k, q;
    memcpy(d, head, sizeof head);
    n += sizeof head;
    memcpy(d + n, ac, sizeof ac);
    n += sizeof ac;
    for (f = 1; f <= 2; f++) {
        uint8_t alt0[9] = {9, 4, (uint8_t)f, 0, 0, 1, 2, 0, 0};
        memcpy(d + n, alt0, 9);
        n += 9;
        for (k = 1; k <= 3; k++) {
            uint8_t as[9 + 7] = {9, 4, (uint8_t)f, (uint8_t)k, 1, 1, 2, 0, 0, 7, 0x24, 1, (uint8_t)(f == 1 ? 1 : 6), 1, 1, 0};
            uint8_t ep[9 + 7] = {9, 5, (uint8_t)(f == 1 ? 0x03 : 0x84), 0x09, 0x20, 0x02, 1, 0, 0, 7, 0x25, 1, 1, 0, 0, 0};
            memcpy(d + n, as, sizeof as);
            n += sizeof as;
            d[n++] = 8 + 8 * 3;                         /* format type I: 2/3/4-byte samples, eight rates */
            d[n++] = 0x24; d[n++] = 2; d[n++] = 1; d[n++] = 2; d[n++] = (uint8_t)(k + 1); d[n++] = (uint8_t)(8 * (k + 1));
            d[n++] = 8;
            for (q = 0; q < 8; q++) {
                uint32_t hz = 8000u * (q + 1u);
                d[n++] = (uint8_t)hz; d[n++] = (uint8_t)(hz >> 8); d[n++] = (uint8_t)(hz >> 16);
            }
            memcpy(d + n, ep, sizeof ep);
            n += sizeof ep;
        }
    }
    *midi_at = n;
    memcpy(d + n, midi, sizeof midi);
    n += sizeof midi;
    memcpy(d + n, dfu, sizeof dfu);
    n += sizeof dfu;
    d[2] = (uint8_t)n;
    d[3] = (uint8_t)(n >> 8);
    return (uint16_t)n;
}

static void test_audio_midi_device(void)
{
    static uint8_t cfg[1024];
    uh_midi_t m;
    uh_desc_t w;
    uint32_t midi_at, i;
    uint16_t n = build_audio_cfg(cfg, &midi_at);
    assert(n <= sizeof cfg && midi_at > 320u);          /* past the 320 bytes the probe used to keep */
    assert(uh_parse_midi(cfg, n, &m) && m.cfg == 1 && m.iface == 3 && m.alt == 0 && m.in_ep == 1 &&
           m.in_mps == 64 && m.out_ep == 2 && m.out_mps == 64);
    uh_desc_start(&w, &m);                              /* a byte at a time: every descriptor split */
    for (i = 0; i < n && !uh_desc_feed(&w, cfg + i, 1); i++)
        ;
    assert(m.found && m.iface == 3 && m.in_ep == 1 && m.out_ep == 2);
    assert(i + 1u < n && cfg[i - 8] == 9 && cfg[i - 7] == 4 && cfg[i - 6] == 4);   /* ends at the DFU interface */
    for (int via_hub = 0; via_hub < 2; via_hub++)
        for (int small = 0; small < 2; small++) {
            connect(via_hub ? HUB : KBD);
            dev[KBD].cfgd = cfg;
            dev[KBD].cfglen = n;
            dev[KBD].mps0 = small ? 8 : 64;             /* 8: the descriptor arrives in 8-byte packets */
            host_on();
            assert(enumerate() && uh.msg == UH_MSG_MIDI);
            uh.msg = 0;
            assert(dev[KBD].cfg == 1 && dev[KBD].addr == uh.dev && uh.in_ep == 1 && uh.out_mps == 64);
            push_packet(0x643C9009u);
            poll_n(4);
            assert(mi_w - mi_r == 1 && midi_in_q[mi_r % MQ] == IN1(0x643C9009u));
            mi_r = mi_w;
            uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
        }
    printf("USB host: audio+MIDI device, %u-byte configuration walked as it arrives: OK\n", n);
}

static void test_slow_hub(void)                         /* (upstream 6e61576) */
{
    connect(HUB);
    slow_until = 3;                                     /* answers after the third reset (400 ms recovery) */
    host_on();
    assert(enumerate() && uh.msg == UH_MSG_MIDI && root_resets == 3);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
    connect(HUB);
    slow_until = UH_ROOT_TRIES + 1u;                    /* never in time: reported, then quiet until unplug */
    host_on();
    assert(!enumerate() && uh.msg == UH_MSG_NOMIDI && root_resets == UH_ROOT_TRIES);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0;
    puts("USB host: a slow hub gets longer recovery after each reset, then is reported: OK");
}

static void test_device_mode_untouched(void)
{
    /* with the host off, usb_poll is the device driver and uh_task does nothing */
    connect(KBD);
    uh.want = uh.on = uh.run = 0;
    usb.up = 0;
    uh_task(100);
    assert(!uh.on && !uh.msg);
    usb_retry(fm1_ms + 5000u);
    assert(usb.up);
    usb.up = 0;
    puts("USB host: off at boot, the device side starts as before: OK");
}

#if UH_MULTI
/* the pages' 8-letter names (Tessera MIDI's tm_dev_nm): a mark's last word, then first words off, then cut */
static void test_name8(void)
{
    static const char *const IN[][2] = {
        {"ANALOG RYTM", "RYTM"}, {"RYTM MKII", "RYTM"}, {"ANALOG RYTM MKII", "RYTM"}, {"DIGITONE", "DIGITONE"},
        {"ANA SYNTH 2", "SYNTH 2"}, {"ANALOG FOUR MK2", "FOUR"}, {"OCTATRACK MKII", "OCTATRAC"}, {"EP 40", "EP 40"},
        {"MKII", "MKII"}, {"A VERYLONGNAME", "VERYLONG"}, {"SUBSEQUENT 37", "SUBSEQUE"}};
    for (size_t i = 0; i < sizeof IN / sizeof IN[0]; i++) {
        char b[9];
        uint32_t n = uh_name8(b, IN[i][0]);
        if (strcmp(b, IN[i][1]) || n != strlen(b)) printf("name8 \"%s\": \"%s\", wanted \"%s\"\n", IN[i][0], b, IN[i][1]);
        assert(!strcmp(b, IN[i][1]) && n == strlen(b));
    }
}
#endif

#if UH_TOGGLE_TEST
/* two devices on EP1 (UH_TOGGLE_TEST), two on their own: every event arrives once and in order, uneven traffic, a
 * device dropped and back; with toggles the SIE lets write, and without (OUT by dummies, the second's IN left alone) */
static void test_share(int can_write)
{
    static const int AT[4] = {KBD2, KBD, KBD3, KBD4};
    uint32_t sent[4] = {0}, in[4] = {0}, rnd = 12345, writes = UH_TOGGLE_TEST == 3 || (UH_TOGGLE_TEST == 1 && can_write);
    char b[24];
    tog_wr = (uint8_t)can_write;
    tog_lost = 0;
    memset(uh_mid, 0, sizeof uh_mid);
    connect(HUB);
    for (int k = 0; k < 4; k++) dev[HUB].port_dev[k + 1] = (uint8_t)(AT[k] + 1);
    host_on();
    assert(enumerate() && uh_d[3].addr);
    assert(uh_tg.tx_ok == can_write && uh_tg.rx_ok == can_write && uh_tg.tx_wr == writes && uh_tg.rx_wr == writes);
    assert(scan_has(can_write ? "TOGGLE OUT YES IN YES" : "TOGGLE OUT NO IN NO"));
    assert(scan_has(can_write ? "OUT 20 21 21 20" : "OUT 20 20 20 20"));
    for (uint32_t i = 0; uh_diag_line(i, b); i++) assert(strlen(b) < sizeof b);
    mi_r = mi_w;
    for (int round = 0; round < 4000; round++) {
        got_clear();
        uint32_t want[4][8], n[4] = {0};
        for (int k = 0; k < 4; k++) {
            rnd = rnd * 1103515245u + 12345u;
            if (rnd >> 16 & 3u) {                       /* (to DEV k + 1 alone, now and then to all) */
                uint32_t v = 0x09u | 0x90u << 8 | (sent[k] & 127u) << 16 | (uint32_t)(k + 1) << 24;
                uint32_t all = (rnd >> 20 & 7u) == 0u;
                assert(midi_track_emit(all ? v : v | (1u << k) << 4));
                for (int j = 0; j < 4; j++) if (all || j == k) want[j][n[j]++] = v;
                sent[k]++;
            }
            if ((rnd >> 24 & 7u) == 0u && (k != 1 || writes)) push_to(AT[k], 0x40009009u | (in[k]++ & 127u) << 16);
        }
        pump(60);
        assert(mo_r == mo_w && !faddr_moves_busy);
        for (int k = 0; k < 4; k++) {
            uint32_t a = dev[AT[k]].addr;
            assert(got_n[a] == n[k]);
            for (uint32_t j = 0; j < n[k]; j++) assert(got[a][j] == want[k][j]);
            assert(rx_head[AT[k]] == rx_tail[AT[k]]);
        }
        mi_r = mi_w;
        if (round % 500 == 499) {                       /* DEV 1 or 2 out of the hub and back: its toggles start again */
            int p = 1 + (round / 500 & 1);
            dev[HUB].port_dev[p] = 0; dev[HUB].port_en[p] = 0; dev[HUB].port_chg[p] |= 1;
            tick_main(30);
            assert(!uh_d[p - 1].addr);
            dev[HUB].port_dev[p] = (uint8_t)(AT[p - 1] + 1); dev[HUB].port_chg[p] |= 1;
            tick_main(30);
            assert(uh_d[p - 1].addr && uh_d[p - 1].lp == p - 1);
            uh.msg = 0; midi_in_overflow = 0;
        }
    }
    if (getenv("SHOW")) printf("events %u of %u, lost %u, diff %u, late %u, dummies %u\n", (unsigned)uh.events, (unsigned)(in[0] + in[1] + in[2] + in[3]), (unsigned)tog_lost, uh_tg.diff, uh_tg.late, uh_tg.dums);
    assert(uh.events == in[0] + in[1] + in[2] + in[3] && !tog_lost && !uh_tg.diff && (uh_tg.dums > 0) == !writes);
    uh.want = 0; uh_task(fm1_ms); uh.msg = 0; midi_in_overflow = 0;
    printf("USB host, two devices on one endpoint (test build %d), toggles %s: OK\n", UH_TOGGLE_TEST,
           can_write ? "that can be written" : "that cannot");
}
#endif

int main(void)
{
    devices_init();
#if UH_TOGGLE_TEST
    test_share(1);
#if UH_TOGGLE_TEST < 3
    test_share(0);
#endif
    return 0;
#endif
#if UH_MULTI
    test_name8();
#endif
    test_parse();
    test_device_mode_untouched();
    test_keyboard(0);
    test_keyboard(1);
    test_no_midi();
    test_idle_hub(0);
    test_idle_hub(1);
    test_failed_probe();
    test_hub_synth_unplug();
    test_nested_hub();
    test_host_output(0);
    test_host_output(1);
    test_endpoint_selection();
    test_audio_midi_device();
    test_hs_sizes();
    test_slow_hub();
#if UH_MULTI
    test_several();
#endif
#if UH_CDC
    test_crow();
    test_grid();
#endif
    puts("USB host: all OK");
    return 0;
}
