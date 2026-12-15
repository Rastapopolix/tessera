/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* MIDI OUT over USB (usb.c midi_out_event): what the tracks play, each on its own channel, and the clock.
 * MIDI OUT (Settings): KEYS the notes played on the keys (as Melodee always sent them), ALL also the steps, the
 * ARP, recordings and every generator, OFF nothing. Only notes started inside the sequencer (seq_advance) are sent
 * as ALL's extra ones, so MIDI IN is never echoed back. A track's channel is its own (GLO > MIDI OUT, tessera.midi_ch:
 * 1..16, or OFF: none of its notes), or AUTO: ROUT's (CH1-4: 1..4, CH5-8: 5..8, ..; SEL: 1..4; the plugin: always the
 * track's own, 1..8), a drum track's the
 * SYSTEM DRUM channel. A track's TRANSPOSE (OCT+ held on GLO > MIDI OUT, tessera.midi_tr) moves its notes on the way
 * out only; one moved past 0..127 is not sent. Every note sent is remembered until its note-off went out, so
 * a STOP, a panic, a channel or a TRANSPOSE change never leaves a note hanging on the other side.
 * CLOCK OUT (Settings): PPQN pulses a beat (G_PPQN, 24 by default) with START and STOP, while CLK is INT (an external
 * clock is not sent on). */
enum { MIDI_OUT_KEYS, MIDI_OUT_ALL, MIDI_OUT_OFF, MIDI_OUT_N };
static uint8_t settings_midi_out, settings_clock_out;   /* saved: favorites.c row 15 byte 30 (settings_persist.c) */
static uint8_t midi_out_seq;                     /* 1 inside seq_advance: the sequencer is playing these notes */
static uint32_t midi_out_held[NTRK][4];          /* the notes sent on, a bit each */
static uint8_t midi_out_chan[NTRK];              /* the channel they went out on */
static int8_t midi_out_tr[NTRK];                 /* and the TRANSPOSE (the bits are the notes as played) */
static uint8_t midi_out_clk_live;               /* CLOCK OUT sent START, not STOP yet */
static uint32_t midi_out_clk;                    /* CLOCK OUT: 24 x the samples since the last pulse; ~0u: none yet */

#define MIDI_OUT_NONE 16u                        /* midi_out_channel: the track's MIDI OUT is OFF */
static uint32_t midi_out_channel(const track_t *t)
{
#ifdef TESS_PLUGIN_IO   /* (the plugin: AUTO is the track's own 1..8, whatever ROUT takes in, so a DAW's routing holds) */
    uint32_t first = 0, k = trk_index(t);
#else
    uint32_t route = (uint32_t)song.g[G_ROUTE], first = route > 1u ? (route - 1u) * 4u : 0u, k = trk_index(t);
#endif
    if (k < TESSERA_TRACKS && tessera.midi_ch[k])
        return tessera.midi_ch[k] >= TESS_MIDI_OFF ? MIDI_OUT_NONE : tessera.midi_ch[k] - 1u;
    if (settings_drumch && drum_track(t))
        return settings_drumch - 1u;
    return (first + trk_index(t)) & 15u;
}

#if TESSERA_MIDI_ONLY
/* PORT (FX > ROUTE, tessera.rt): the USB host's devices a track's events go to, as usb.c's cable bits (bit n device
 * n + 1; 0: every device, and the computer always has them all; usb_host.c). The events of the MIDI FX queue go with
 * their track's (mo_cab, while each goes out); the CCs, programs and the mixer's with it too (mo_port, by hand); what
 * goes out for no track (the offs owed, the panic, a STOP's All Notes Off) goes to all: an off a device never needed
 * does no harm. The clock: CLOCK TO's devices (mo_clk_port, the device's setting) */
static uint8_t mo_cab, mo_clk_port;
static uint32_t mo_port(uint32_t k)
{
    if (k < TESSERA_TRACKS) return tessera.rt[k].port ? 1u << ((tessera.rt[k].port - 1u) & 3u) : 0u;
    return k == NTRK ? mo_clk_port : 0u;
}

/* FX > DEVICES (ui_mono.c mo_pic_devs): the USB host's ports (usb_host.c uh_mid, kept in the settings). Port p's
 * device: 2 playing, 1 known and away, 0 none; *id its VID:PID */
static uint32_t tm_dev(uint32_t p, uint32_t *id)
{
#if MELODEE_USB_HOST && UH_MULTI
    *id = uh_mid[p & 3u];
    return uh_port_slot(p & 3u) < UH_DEVS ? 2u : *id ? 1u : 0u;
#else
    (void)p;
    *id = 0;
    return 0;
#endif
}
/* KNOB k: port k's device, picked from the four ports' as they were when the knob was first turned (a detent a port
 * on or back: port k and that one swap, the others stay); OCT- held (forget): an away device's port free again */
static void tm_dev_knob(uint32_t k, int32_t s, int forget)
{
#if MELODEE_USB_HOST && UH_MULTI
    static uint32_t was[UH_DEVS], t;
    static uint8_t knob = 0xFFu, at;
    uint32_t p, q, want[UH_DEVS];
    k &= 3u;
    if (!s) return;
    if (forget) { uh_port_forget(k); return; }
    if (knob != k || fm1_ms - t > 1500u) {              /* (a new turn: from the ports as they are) */
        memcpy(was, uh_mid, sizeof was);
        knob = (uint8_t)k;
        at = 0;
    }
    t = fm1_ms;
    at = (uint8_t)(((int32_t)at + s % (int32_t)UH_DEVS + (int32_t)UH_DEVS) % (int32_t)UH_DEVS);
    memcpy(want, was, sizeof want);
    want[k] = was[(k + at) % UH_DEVS], want[(k + at) % UH_DEVS] = was[k];
    for (p = 0; p < UH_DEVS; p++)                       /* (the ports into that order, a swap at a time) */
        if (uh_mid[p] != want[p])
            for (q = p + 1u; q < UH_DEVS; q++)
                if (uh_mid[q] == want[p]) { uh_port_swap(p, q); break; }
#else
    (void)k; (void)s; (void)forget;
#endif
}

/* THRU (midi_control.c): TRACK's controllers, bend, pressure, programs on the track's channel to its PORT; RAW's */
static void midi_thru_track(const track_t *t, uint32_t st, uint32_t d1, uint32_t d2)   /* (TRACK: not a note) */
{
    uint32_t ch = midi_out_channel(t);
    if (!thru_track() || !thru_pass(st) || ch == MIDI_OUT_NONE || settings_midi_out == MIDI_OUT_OFF) return;
    midi_out_event(st >> 4 | mo_port(trk_index(t)) << 4 | (st | ch) << 8 | d1 << 16 | d2 << 24);
}
static void midi_thru_raw(uint32_t pkt)                 /* (seq.c, each channel message as it comes) */
{
    uint32_t st = pkt >> 8 & 0xF0u, ch = pkt >> 8 & 15u, c = 0;
    if (song.g[G_THRU] != THRU_RAW || !thru_from() || !thru_pass(st) || settings_midi_out == MIDI_OUT_OFF) return;
    if (mi_dev >= 3u) c = 15u & ~(1u << (mi_dev - 3u)); /* (not back to the device it came from) */
    if (song.g[G_THRUCH] > 0) ch = (uint32_t)song.g[G_THRUCH] - 1u;
    midi_out_event((pkt & 0xFFFF0000u) | st >> 4 | c << 4 | (st | ch) << 8);
}

/* A note-off is never lost. The USB queue (usb.c midi_out_q, MQ 64) drops what does not fit, and in Tessera MIDI eight
 * tracks of chords put a step's offs and ons into it in one block, while a device on the host port takes a packet at a
 * time and may NAK for a while (Theo on tm2: PLAY|STOP left notes on a Digitone). So an off that does not fit is owed:
 * it goes out first, as soon as there is room (each block, mfx_tick, and before any other note), and the note does not
 * start again until it did (its on is dropped instead). STOP then ends with All Notes Off (CC 123) on each channel the
 * tracks played on since START, owed the same way. */
static uint32_t mo_owed[16][4];                         /* the offs owed, a bit each, by channel */
static uint16_t mo_owed_n, mo_used;                     /* how many; the channels played on, a bit each */
static uint16_t mo_owed_cc[3];                          /* MO_CC[i] owed, a bit a channel */
static const uint8_t MO_CC[3] = {123, 120, 121};        /* All Notes Off, All Sound Off, Reset All Controllers */
static uint16_t mo_owed_bend;                           /* a pitch bend back to the centre owed, a bit a channel */
#define mo_owed_ano (mo_owed_cc[0] | mo_owed_cc[1] | mo_owed_cc[2] | mo_owed_bend)
static int mo_room(void) { return !usb_midi_out_ready() || mo_w - mo_r < MQ; }   /* (nowhere to go: nothing owed) */

static void mo_owed_drain1(void);
static void mo_owed_drain(void)
{
    uint8_t cab = mo_cab;
    mo_cab = 0;                                         /* (what is owed goes to every device) */
    mo_owed_drain1();
    mo_cab = cab;
}
static void mo_owed_drain1(void)
{
    uint32_t c, w;
    for (c = 0; c < 16u && mo_owed_n; c++)
        for (w = 0; w < 4u; w++)
            while (mo_owed[c][w]) {
                uint32_t b = (uint32_t)__builtin_ctz(mo_owed[c][w]);
                if (!mo_room()) return;
                midi_out_event(0x08u | (0x80u | c) << 8 | (w * 32u + b) << 16);
                mo_owed[c][w] &= mo_owed[c][w] - 1u;
                mo_owed_n--;
            }
    for (w = 0; w < 3u; w++)
        for (c = 0; c < 16u && mo_owed_cc[w]; c++)
            if (mo_owed_cc[w] >> c & 1u) {
                if (!mo_room()) return;
                midi_out_event(0x0Bu | (0xB0u | c) << 8 | (uint32_t)MO_CC[w] << 16);
                mo_owed_cc[w] &= (uint16_t)~(1u << c);
            }
    for (c = 0; c < 16u && mo_owed_bend; c++)
        if (mo_owed_bend >> c & 1u) {
            if (!mo_room()) return;
            midi_out_event(0x0Eu | (0xE0u | c) << 8 | 0x40u << 24);   /* (8192: 0, 64) */
            mo_owed_bend &= (uint16_t)~(1u << c);
        }
}

/* a pitch bend (0..16383, 8192 the centre) on channel ch, after anything owed; a newer one stands for an owed centre.
 * No room: a centre is owed, any other lost (its note goes the same way: midi_out_event) */
static void mo_bend_out(uint32_t ch, uint32_t v)
{
    ch &= 15u;
    if (mo_owed_n | mo_owed_ano) mo_owed_drain();
    mo_owed_bend &= (uint16_t)~(1u << ch);
    if (!mo_room()) { if (v == 8192u) mo_owed_bend |= (uint16_t)(1u << ch); return; }
    midi_out_event(0x0Eu | (0xE0u | ch) << 8 | (v & 127u) << 16 | (v >> 7 & 127u) << 24);
}

static void midi_out_send(uint32_t ch, uint32_t note, uint32_t vel)   /* vel 0: the note-off */
{
    uint32_t *w = &mo_owed[ch & 15u][(note >> 5) & 3u], bit = 1u << (note & 31u);
    if (mo_owed_n | mo_owed_ano) mo_owed_drain();
    if (!vel) {
        if (*w & bit) return;                           /* (owed already) */
        if (mo_room() && !mo_owed_n) { midi_out_event(0x08u | (0x80u | ch) << 8 | note << 16); return; }
        *w |= bit;
        mo_owed_n++;
        return;
    }
    if (*w & bit) return;                               /* its off not out yet: it does not start again before it */
    mo_used |= (uint16_t)(1u << (ch & 15u));
    midi_out_event(0x09u | (0x90u | ch) << 8 | note << 16 | vel << 24);
}

/* The send order (mix.c mix_block, at the block's end: mo_block_end). A block's events go out together after it (usb.c
 * ep1_tx, usb_host.c uh_tx_poll: neither runs inside the audio interrupt), 16 to a USB packet, so the first packet
 * carries what matters most: the clock first, then the offs (a poly synth has its voices back before the new notes),
 * Program Change, bank and the switch / RPN controllers, then the ons with their bends and pressure, the other CCs
 * last. Within each kind the order stays; an off after an on on its channel in the same block stays after it (a
 * short note, LEGATO's overlap). A continuous CC sent again (the same number and channel) keeps only its newest
 * value: in the block, and in the events not out yet while the queue is busy (the older one takes the new value, the
 * new one goes); a full queue that would drop a CC updates its waiting value instead (usb.c midi_out_event) */
static uint32_t mo_blk;                                 /* mo_w after the last block's sort */
static uint32_t mo_unsent(void)                         /* the first event not on its way yet */
{
#if defined(MELODEE_USB_HOST) && MELODEE_USB_HOST
#if UH_MULTI
    if (uh.on) return uh_unsent();                      /* (each device's packet waits for its ACK, its place passed) */
#else
    if (uh.on) return mo_r + uh.tx_count;               /* (a host's packet waits for its ACK: those slots are its) */
#endif
#endif
    return mo_r;
}
static uint32_t mo_kind(uint32_t pkt)                   /* 0 the clock .. 4 a continuous CC */
{
    uint32_t s = pkt >> 8 & 0xF0u, cc = pkt >> 16 & 0x7Fu;
    if (s == 0xF0u) return 0u;
#if TESSERA_MIDI_ONLY
    if (s == 0xB0u && cc)                               /* (FX > MODULAR's CCs: a switch, before the note, never thinned) */
        for (uint32_t k = 0; k < 2u * TESSERA_TRACKS; k++)
            if ((&tessera.md_cc[0][0])[k] == cc) return 2u;
#endif
    if (s == 0x80u || (s == 0x90u && !(pkt >> 24))) return 1u;
    if (s == 0xC0u) return 2u;
    if (s == 0xB0u)
        return !cc || cc == 6u || cc == 32u || cc == 38u || (cc >= 64u && cc <= 69u) || (cc >= 96u && cc <= 101u) ||
               cc >= 120u ? 2u : 4u;
    return 3u;
}
static int mo_cc_merge(uint32_t pkt, uint32_t from, uint32_t to)   /* the same CC waiting in [from, to): the new value */
{
    for (uint32_t i = to; i-- != from;)
        if (mo_kind(midi_out_q[i % MQ]) == 4u && (midi_out_q[i % MQ] & 0x7FFFF0u) == (pkt & 0x7FFFF0u)) {   /* (and
                                                         * its devices, the cable bits) */
            midi_out_q[i % MQ] = pkt;
            return 1;
        }
    return 0;
}
static void mo_block_end(void)
{
    uint32_t a = mo_unsent(), b = mo_w, i, j, n, on = 0;
    uint8_t kind[MQ];
    if ((int32_t)(mo_blk - a) > 0) a = mo_blk;          /* (this block's, and any the main loop sent since) */
    n = b - a;
    if (n > MQ) n = 0;
    for (i = 0, j = 0; i < n; i++) {                    /* the CCs thinned, each one's kind */
        uint32_t p = midi_out_q[(a + i) % MQ], k = mo_kind(p);
        if (k == 4u && mo_cc_merge(p, mo_unsent(), a + j)) continue;
        if (k == 3u && (p >> 8 & 0xF0u) == 0x90u) on |= 1u << (p >> 8 & 15u);
        else if (k == 1u && on >> (p >> 8 & 15u) & 1u) k = 3u;   /* (after its channel's on: it stays after it) */
        midi_out_q[(a + j) % MQ] = p;
        kind[j++] = (uint8_t)k;
    }
    RING_PUBLISH();
    mo_w = a + j;
    for (i = 1; i < j; i++) {                           /* stable: each kind keeps its order */
        uint32_t p = midi_out_q[(a + i) % MQ];
        uint8_t k = kind[i];
        for (n = i; n > 0 && kind[n - 1u] > k; n--) {
            midi_out_q[(a + n) % MQ] = midi_out_q[(a + n - 1u) % MQ];
            kind[n] = kind[n - 1u];
        }
        midi_out_q[(a + n) % MQ] = p;
        kind[n] = k;
    }
    RING_PUBLISH();
    mo_blk = mo_w;
}

static void midi_out_all_notes_off(void)                /* (STOP: after the offs) */
{
    mo_owed_cc[0] |= mo_used;
    mo_used = 0;
    mo_owed_drain();
}
#else
static void midi_out_send(uint32_t ch, uint32_t note, uint32_t vel)   /* vel 0: the note-off */
{
    midi_out_event(vel ? 0x09u | (0x90u | ch) << 8 | note << 16 | vel << 24 : 0x08u | (0x80u | ch) << 8 | note << 16);
}
#if TESS_MIDI_FX
/* (Cosmati, the Daisy: one way out, nothing owed) */
static uint8_t mo_cab;
#define mo_port(k) 0u
static void mo_bend_out(uint32_t ch, uint32_t v)
{
    midi_out_event(0x0Eu | (0xE0u | (ch & 15u)) << 8 | (v & 127u) << 16 | (v >> 7 & 127u) << 24);
}
#endif
#endif

#if TESS_MIDI_FX
/* Tessera MIDI's MIDI FX, a track's (ECHO, FEEL, VELOCITY, PITCH under the FX button; core.h P_MECHO ..). Every note the
 * track sends passes here (midi_out_note): VEL fixes its velocity, HUMAN plays it up to 20 ms late and up to 20
 * softer or harder, VELOCITY fits it into LOW..HIGH on a CURVE, PITCH folds the note into LOW..HIGH by octaves and
 * DOUBLEs it, STRUM spreads a chord's notes (those starting in one block) by its ms, UP, DOWN or at random, and
 * ECHO repeats it every TIME (a beat's 1/32 .. 1/4, or 10 .. 500 ms), each repeat FADE % softer and PITCH semitones on, a repeat as
 * long as half the TIME. A note's off goes out after its on, as late as the on went; a note started again right
 * after its off (a repeated or tied step) waits 1.5 ms after it, so the envelope on the other side fires again (an
 * off and an on in one USB packet are one event to many synths). The queue: 96 events; full, a
 * repeat is dropped, never an off. STOP, a channel or TRANSPOSE change (midi_out_flush) sends the offs waiting and
 * drops the notes not out yet. Cosmati and the Daisy (TESS_MIDI_FX): an EXT track's (mfx_plain: the others as
 * played); NUDGE only later (no mo_delay), no MODULAR, no microtonal bend */
#define MFX_Q 96u
typedef struct { uint32_t due; uint8_t k, ch, note, vel; } mfx_ev_t;   /* vel 0: an off */
static mfx_ev_t mfx_q[MFX_Q];
static uint32_t mfx_n, mfx_now;                         /* events waiting; the samples played (mfx_tick) */
static uint16_t mfx_late[NTRK][128] TM_POOL;            /* each note's on went out this late, ms, rounded up (its off too) */
typedef struct { uint8_t ch, note, vel, off; } mfx_pend_t;
static mfx_pend_t mfx_pend[NTRK][8];                    /* STRUM: this block's new notes, spread at its end */
static uint8_t mfx_npend[NTRK], mfx_legato;           /* mfx_legato: the off being sent is LEGATO's, ending the
                                                         * note before the one just started (midi_out.c mo_mono_to) */
static uint32_t mfx_gone[2][NTRK][4];                  /* the notes whose off went out this half buffer and the one
                                                         * before, a bit each: their next on waits (mfx_gap) */
#define MFX_GAP 66u                                     /* 1.5 ms between a note's off and its next on, and in a later
                                                         * half buffer than the off (mfx_on1: audio.c renders a half's
                                                         * blocks at once, its MIDI goes out together after them, and an
                                                         * off and an on in one USB packet are one event to many synths) */
static int8_t mfx_fold[NTRK][128] TM_POOL,
              mfx_dbl[NTRK][128] TM_POOL;               /* each note played went out this far moved (LOW, HIGH), its
                                                         * DOUBLE this far from that (0: none): its off follows */
static uint32_t mfx_last[NTRK];                         /* the latest note on went out this late, samples (HUMAN's) */
static uint32_t mo_bend_want;                           /* the pitch bend the next mfx_on sends just before its note + 1
                                                         * (0: none; midi_out_note1, microtonal) */
static uint8_t mo_md_want[2][2];                        /* FX > MODULAR's CCs the next mfx_on1 sends just before its
                                                         * note: the CC, the value + 1 (0: none; mo_mdcc) */
static uint8_t mo_bend_after;                           /* the next mfx_off ends the bent note: the centre after it */
static uint32_t mo_trig;                                /* GATE TRIG: the next off this long after its on, samples */
/* an event of the queue: a note, or (ch bit 7) a pitch bend, note its low 7 bits, vel its high; (bit 6) the clock's,
 * note its status - 0x80 (MO_RT); (bit 5) a CC, note its number, vel its value */
#define MO_RT 0x40u
#define MO_KCC 0x20u
#define MO_KAT 0x10u                                    /* (bit 4) channel pressure, vel its value (a mod onto PRESS) */
static void mfx_send(uint32_t ch, uint32_t note, uint32_t vel)
{
    if (ch & 0x80u) mo_bend_out(ch, note | vel << 7);
    else if (ch & MO_KAT) midi_out_event(0x0Du | (0xD0u | (ch & 15u)) << 8 | vel << 16);
    else if (ch & MO_RT) midi_out_event((note == 0x72u ? 0x03u : 0x0Fu) | (0x80u | note) << 8 |   /* (Song Position: */
                                        (vel & 1u) << 22 | vel >> 1 << 24);   /* three bytes, vel x 4 bars; 0 the top) */
    else if (ch & MO_KCC) midi_out_event(0x0Bu | (0xB0u | (ch & 15u)) << 8 | note << 16 | vel << 24);
    else midi_out_send(ch, note, vel);
}
static void mfx_send_k(uint32_t k, uint32_t ch, uint32_t note, uint32_t vel)   /* track k's event (k NTRK: the
                                                         * clock's): to its devices */
{
    uint8_t cab = mo_cab;
    mo_cab = (uint8_t)mo_port(k);
    mfx_send(ch, note, vel);
    mo_cab = cab;
}
static uint32_t mfx_rnd(void) { static uint32_t x = 0x2545F491u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static uint32_t mfx_ms(uint32_t ms) { return ms * 441u / 10u; }   /* (44.1 kHz) */
static uint16_t mfx_late_ms(uint32_t late) { late = (late * 10u + 440u) / 441u; return (uint16_t)(late > 65535u ? 65535u : late); }
static uint32_t mfx_strum(int32_t v)                    /* STRUM: 0 off, else GLIDE's curve (F_TIME), as samples */
{ return v > 0 ? time_ms_x10((uint32_t)clamp(v, 1, 84)) * 441u / 100u : 0u; }

#if TESSERA_MIDI_ONLY
/* FEEL's and NUDGE's pictures and their words (ui_mono.c mo_pic_feel / mo_pic_nudge, ui_speak.c sp_screen). Note i of a
 * four-note chord starts this long after the first, tenths of a ms, as mfx_tick spreads it (STRUM, STRUM CURVE) */
static int32_t mfx_strum_at10(const track_t *t, uint32_t i)
{
    int32_t g = t->p[P_MSTRUM] > 0 ? (int32_t)time_ms_x10((uint32_t)clamp(t->p[P_MSTRUM], 1, 84)) : 0;
    return (int32_t)i * g + (clamp(t->p[P_MSCURVE], 27, 227) - 127) * (int32_t)i * ((int32_t)i - 3) * g / 300;
}
static void mfx_ms_cat(char *b, uint32_t size, int32_t ms, const char *after)   /* "120MS LATE" (words.tsv #MS) */
{
    fmt_int(b + str_len(b), ms);
    str_cpy(b + str_len(b), "MS", size - str_len(b));
    str_cpy(b + str_len(b), after, size - str_len(b));
}
/* line 0: how a chord's notes start ("UP OVER 132MS", "ALL AT ONCE"); line 1: HUMAN's lateness, "" with none (mfx_on:
 * up to HUMAN % of 20 ms late, and as much velocity either way) */
static void mfx_feel_words(const track_t *t, uint32_t line, char *b, uint32_t size)
{
    static const char *const DIR[3] = {"UP OVER ", "DOWN OVER ", "RANDOM, "};
    int32_t h = clamp(t->p[P_MHUMAN], 0, 100) * 20 / 100;
    b[0] = 0;
    if (line) { if (h) { str_cpy(b, "UP TO ", size); mfx_ms_cat(b, size, h, " LATE"); } return; }
    if (t->p[P_MSTRUM] <= 0) { str_cpy(b, "ALL AT ONCE", size); return; }
    str_cpy(b, DIR[clamp(t->p[P_MSDIR], 0, 2)], size);
    mfx_ms_cat(b, size, (mfx_strum_at10(t, 3) + 5) / 10, "");
}
/* line 0: where NUDGE puts the track's notes against the beat; line 1: below 0, the others wait instead (mo_delay_now) */
static void mfx_nudge_words(const track_t *t, uint32_t line, char *b, uint32_t size)
{
    int32_t n = clamp(t->p[P_MNUDGE], -20, 20);
    b[0] = 0;
    if (line) { if (n < 0) str_cpy(b, "THE OTHERS WAIT", size); return; }
    if (!n) str_cpy(b, "ON THE BEAT", size);
    else mfx_ms_cat(b, size, n < 0 ? -n : n, n < 0 ? " EARLY" : " LATE");
}
static void mfx_note_cat(char *b, uint32_t size, int32_t n)   /* "C#3" (LOW and HIGH's names, param_format) */
{
    n = clamp(n, 0, 127);
    str_cpy(b + str_len(b), N_NOTE[n % 12], size - str_len(b));
    fmt_int(b + str_len(b), n / 12 - 1);
}
/* PITCH's (mfx_on): line 0, where LOW and HIGH fold the notes by octaves (a drum track: as played, its notes are its
 * drums; LOW and HIGH under an octave apart: some notes can't fold in); line 1, DOUBLE and its VEL, "" at DOUBLE 0 */
static void mfx_pitch_words(const track_t *t, uint32_t line, char *b, uint32_t size)
{
    int32_t lo = t->p[P_MRLO], hi = t->p[P_MRHI], d = t->p[P_MDBL];
    b[0] = 0;
    if (drum_track(t)) { if (!line) str_cpy(b, "DRUMS AS PLAYED", size); return; }
    if (line) {
        if (!d) return;
        str_cpy(b, d > 0 ? "DOUBLE +" : "DOUBLE -", size);
        fmt_int(b + str_len(b), d > 0 ? d : -d);
        str_cpy(b + str_len(b), " AT ", size - str_len(b));
        fmt_int(b + str_len(b), clamp(t->p[P_MDVEL], 1, 100));
        str_cpy(b + str_len(b), "%", size - str_len(b));
        return;
    }
    if (lo <= 0 && hi >= 127) { str_cpy(b, "NOTES AS PLAYED", size); return; }
    if (hi - lo < 11) { str_cpy(b, "UNDER AN OCTAVE", size); return; }
    str_cpy(b, "FOLDS INTO ", size);
    mfx_note_cat(b, size, lo);
    str_cpy(b + str_len(b), "..", size - str_len(b));
    mfx_note_cat(b, size, hi);
}
#endif
static void mfx_put(uint32_t k, uint32_t ch, uint32_t note, uint32_t vel, uint32_t late)
{
    uint32_t i, j;
    if (!late) { mfx_send_k(k, ch, note, vel); return; }
    if (mfx_n >= MFX_Q) {                               /* full: an off (a bend, the clock's) goes now, an on (a CC)
                                                         * is lost */
        if (ch & (MO_KCC | MO_KAT) || (vel && !(ch & (0x80u | MO_RT)))) return;
        if (!(ch & 0xF0u)) {                            /* (an off: its on still waiting goes too, never after it) */
            for (i = 0, j = 0; i < mfx_n; i++)
                if (mfx_q[i].ch != ch || mfx_q[i].note != note || !mfx_q[i].vel) mfx_q[j++] = mfx_q[i];
            mfx_n = j;
        }
        mfx_send_k(k, ch, note, vel);
        return;
    }
    i = mfx_n++;
    mfx_q[i].due = mfx_now + late;
    mfx_q[i].k = (uint8_t)k; mfx_q[i].ch = (uint8_t)ch; mfx_q[i].note = (uint8_t)note; mfx_q[i].vel = (uint8_t)vel;
}

/* a note's on, late by `late` samples, and its echoes */
static void mfx_on_at(uint32_t k, uint32_t ch, uint32_t note, uint32_t vel, uint32_t late)
{
    const track_t *t = &trk[k];
    uint32_t r = (uint32_t)clamp(t->p[P_MECHO], 0, 8), i;
    static const uint8_t TIME24[8] = {3, 4, 6, 8, 9, 12, 18, 24};   /* a beat's 24ths: 1/32 16T 1/16 8T 16D 1/8 8D 1/4 */
    static const uint16_t MFX_MS[12] = {10, 20, 30, 40, 50, 75, 100, 150, 200, 300, 400, 500};   /* then ms, whatever
                                                                                                * the tempo */
    uint32_t ti = (uint32_t)clamp(t->p[P_METIME], 0, 19), step;
    int32_t v = (int32_t)vel, n = (int32_t)note, fade = clamp(t->p[P_MEFADE], 0, 100), pit = t->p[P_MEPIT];
#if TESS_FLOURISH
    if (DUB_FL_THROW >> k & 1u) {           /* FLOURISH's ECHO (seq_sub.c fl_step): the internal echo's throw,
                                                         * over MIDI. The track's ECHO off: 3 repeats a dotted 1/8 apart,
                                                         * each 30 % softer (HEAT 3: 6); on: its own, HEAT 3 all 8 */
        if (!r) r = DUB_FL_FB >> k & 1u ? 6u : 3u, ti = 6u, fade = 30, pit = 0;
        else if (DUB_FL_FB >> k & 1u) r = 8u;
    }
#endif
    step = ti < 8u ? beat_samples() * TIME24[ti] / 24u : mfx_ms(MFX_MS[ti - 8u]);
    mfx_late[k][note & 127u] = mfx_late_ms(late);
#if TESS_GENRE2
    if (k < TESSERA_TRACKS && tessera.e_loud[k] && vel < TESS_LOUD && !(DUB_FL_THROW >> k & 1u))
        r = 0;                                          /* (ECHO on LOUD: a soft note goes out alone; an accented step is
                                                         * thrown) */
    if (k < TESSERA_TRACKS && tessera.ecc[k] && r && step && tessera.ecc_at[k] != mfx_now + late + 1u) {
        int32_t c = tessera.ecc_open[k];               /* ECHO CC: the dry note at its value, each repeat STEP on (a
                                                         * filter closing on the tail); once for a chord's notes */
        tessera.ecc_at[k] = mfx_now + late + 1u;
        mfx_put(k, MO_KCC | ch, tessera.ecc[k], (uint32_t)c, late);
        for (i = 1; i <= r; i++) {
            c = clamp(c + tessera.ecc_step[k], 0, 127);
            mfx_put(k, MO_KCC | ch, tessera.ecc[k], (uint32_t)c, late + i * step - 1u);
        }
    }
#endif
    mfx_put(k, ch, note, vel, late);
    for (i = 1; i <= r && step; i++) {
        v = v * (100 - fade) / 100;
        n += pit;
        if (v < 1 || n < 0 || n > 127) break;
        mfx_put(k, ch, (uint32_t)n, (uint32_t)v, late + i * step);
        mfx_put(k, ch, (uint32_t)n, 0, late + i * step + step / 2u);
    }
}

/* one note out of mfx_on (the note played, or its DOUBLE): the gap after its own off, then STRUM or out */
static void mfx_on1(uint32_t k, uint32_t ch, uint32_t note, int32_t v, uint32_t late)
{
    uint32_t w = (note >> 5) & 3u, off = mfx_ms(mfx_late[k][note & 127u]);
    if ((mfx_gone[0][k][w] | mfx_gone[1][k][w]) >> (note & 31u) & 1u && late < off + MFX_GAP)   /* its off just went:
                                                         * a gap, so the envelope on the other side starts again */
        late = off + MFX_GAP;
    if (mfx_gone[0][k][w] >> (note & 31u) & 1u) {       /* (its off this half: the on in a later one) */
        uint32_t h = (off ? mfx_now + off - 1u : mfx_now) / HALF_FRAMES * HALF_FRAMES + HALF_FRAMES + 1u - mfx_now;
        if (late < h) late = h;
    }
    mfx_last[k] = late;
    for (w = 0; w < 2u; w++)                            /* (FX > MODULAR's CCs first, as late: mo_mdcc) */
        if (mo_md_want[w][1]) {
            mfx_put(k, MO_KCC | ch, mo_md_want[w][0], mo_md_want[w][1] - 1u, late);
            mo_md_want[w][1] = 0;
        }
    if (mo_bend_want) {                                 /* microtonal: its bend first, as late (STRUM: no earlier; the
                                                         * DOUBLE after it shares it, a channel's bend) */
        mfx_put(k, ch | 0x80u, (mo_bend_want - 1u) & 127u, (mo_bend_want - 1u) >> 7, late);
        mo_bend_want = 0;
    }
    if (trk[k].p[P_MSTRUM] > 0 && mfx_npend[k] < 8u) { /* STRUM: spread at the block's end (mfx_tick) */
        mfx_pend_t *p = &mfx_pend[k][mfx_npend[k]++];
        p->ch = (uint8_t)ch; p->note = (uint8_t)note; p->vel = (uint8_t)v; p->off = 0;
        mfx_late[k][note & 127u] = mfx_late_ms(late);   /* (HUMAN's part; STRUM adds its) */
        return;
    }
    mfx_on_at(k, ch, note, (uint32_t)v, late);
}

/* VELOCITY: the velocity (1..127) onto LOW..HIGH, LIN, SOFT (the soft notes louder) or HARD (softer); LOW 1, HIGH
 * 127, LIN: as it was */
static int32_t mfx_vel(const track_t *t, int32_t v)
{
    int32_t x = v - 1, lo = clamp(t->p[P_MVMIN], 1, 127), d = clamp(t->p[P_MVMAX], 1, 127) - lo;
    if (t->p[P_MVCURVE] == 1) x = x * (252 - x) / 126;
    else if (t->p[P_MVCURVE] == 2) x = x * x / 126;
    return clamp(lo + (d * x + (d < 0 ? -63 : 63)) / 126, 1, 127);
}

/* PITCH's LOW, HIGH: a note above HIGH falls by octaves, then one below LOW climbs (LOW over HIGH - 11: it ends at
 * LOW or above). LOW 0, HIGH 127: as played */
static uint32_t mfx_range(const track_t *t, uint32_t n)
{
    int32_t v = (int32_t)n, hi = t->p[P_MRHI], lo = t->p[P_MRLO];
    while (v > hi && v >= 12) v -= 12;
    while (v < lo && v <= 115) v += 12;
    return (uint32_t)v;
}

/* NUDGE (TIMING, core.h P_MNUDGE): what a track sends (its notes and their offs, its ENV CC and LFO CC, its clock
 * notes) goes out its NUDGE later. A track earlier (below 0) makes everything else wait instead: mo_delay, the most
 * negative NUDGE of a track sending, kept from PLAY to STOP (a NUDGE turned further down while playing stops at it),
 * stopped as the knobs are; the clock out waits as long, so the gear it drives stays with the notes. Every NUDGE 0
 * or more: nothing waits */
static uint32_t mo_delay;                               /* samples */
static int8_t mo_dl_ms;                                 /* the drum lane's NUDGE of the note going out (drum_lanes.c) */
static uint32_t mo_delay_now(void)
{
#if !TESSERA_MIDI_ONLY
    return 0;                                           /* (Cosmati: NUDGE 0..20, nothing waits) */
#else
    int32_t m = 0, x, l;
    for (uint32_t k = 0; k < NTRK; k++)
        if (midi_out_channel(&trk[k]) != MIDI_OUT_NONE) {
            x = trk[k].p[P_MNUDGE];
            if (dl_track(&trk[k], k))               /* (a drum lane early: its track's NUDGE and its own) */
                for (l = 0; l < (int32_t)TESS_DL_N; l++)
                    if (trk[k].p[P_MNUDGE] + tessera.dl[k][l].nudge < x) x = trk[k].p[P_MNUDGE] + tessera.dl[k][l].nudge;
            if (x < m) m = x;
        }
    return mfx_ms((uint32_t)-clamp(m, -20 - TESS_DL_MS, 0));
#endif
}
static uint32_t mo_lead(uint32_t k)                     /* track k's: the wait and its NUDGE (a drum lane's too), samples */
{
    int32_t v = (int32_t)mo_delay + (clamp(trk[k % NTRK].p[P_MNUDGE], -20, 20) + mo_dl_ms) * 441 / 10;
    return v > 0 ? (uint32_t)v : 0u;
}
#if TESSERA_MIDI_ONLY
static void mo_rt(uint32_t status)                      /* the clock out's (START, a pulse, STOP, Song Position), as
                                                         * late as mo_delay */
{
    mfx_put(NTRK, MO_RT, status - 0x80u, 0, mo_delay);
}
#endif

#if TESSERA_MIDI_ONLY
static uint32_t mo_grv;                                 /* GROOVE: the sequenced note going out this much later, samples */
#else
#define mo_grv 0u
#endif
/* a note on: VEL or as played, HUMAN, VELOCITY; PITCH's LOW and HIGH, and its DOUBLE at VEL % of it (a drum track:
 * neither, its notes are its drums) */
#if TESSERA_MIDI_ONLY
static void pcs_note(uint32_t k);                       /* (PC SEQ, below) */
#endif
static void mfx_on(uint32_t k, uint32_t ch, uint32_t note, uint32_t vel)
{
    const track_t *t = &trk[k];
#if TESSERA_MIDI_ONLY
    pcs_note(k);                                        /* (PC SEQ: its Program Change first, before the note) */
#endif
    uint32_t h = (uint32_t)clamp(t->p[P_MHUMAN], 0, 100), late = mo_lead(k) + mo_grv, f = note & 127u, drum = (uint32_t)drum_track(t);
    int32_t v = t->p[P_MVEL] > 0 ? t->p[P_MVEL] : (int32_t)vel, d = drum ? 0 : t->p[P_MDBL];
    if (h) {
        late += mfx_ms(mfx_rnd() % (h * 20u / 100u + 1u));
        v += (int32_t)(mfx_rnd() % (2u * (h * 20u / 100u) + 1u)) - (int32_t)(h * 20u / 100u);
    }
    v = mfx_vel(t, clamp(v, 1, 127));
    if (!drum) f = mfx_range(t, f);
    mfx_fold[k][note & 127u] = (int8_t)((int32_t)f - (int32_t)(note & 127u));
    mfx_on1(k, ch, f, v, late);
    if ((int32_t)f + d < 0 || (int32_t)f + d > 127) d = 0;   /* (DOUBLE out of MIDI's range: not sent) */
    mfx_dbl[k][note & 127u] = (int8_t)d;
    if (d) mfx_on1(k, ch, (uint32_t)((int32_t)f + d), clamp(v * clamp(t->p[P_MDVEL], 1, 100) / 100, 1, 127), late);
}

static void mfx_off1(uint32_t k, uint32_t ch, uint32_t note, uint32_t centre)   /* centre: the bend back after it */
{
    uint32_t i;
    for (i = 0; i < mfx_npend[k]; i++)                   /* its on not out yet (STRUM): it ends right after it */
        if (mfx_pend[k][i].note == note) { mfx_pend[k][i].off = (uint8_t)(1u + centre); return; }
    i = mfx_ms(mfx_late[k][note & 127u]) + mo_trig;
    mfx_gone[0][k][(note >> 5) & 3u] |= 1u << (note & 31u);
    if (mfx_legato && i < mfx_last[k] + mfx_ms(1u))     /* LEGATO: after the new note's on, whatever HUMAN did */
        i = mfx_last[k] + mfx_ms(1u);
    mfx_put(k, ch, note, 0, i);
    if (centre) mfx_put(k, ch | 0x80u, 0, 64, i);       /* (the bent note's end: the bend back, after its off) */
}

/* a note played ends: the note it went out as (LOW, HIGH), and its DOUBLE */
static void mfx_off(uint32_t k, uint32_t ch, uint32_t note)
{
    uint32_t f = (uint32_t)((int32_t)(note & 127u) + mfx_fold[k][note & 127u]) & 127u, centre = mo_bend_after;
    mo_bend_after = 0;                                  /* (the centre once, after the last of the two offs) */
    mfx_off1(k, ch, f, mfx_dbl[k][note & 127u] ? 0u : centre);
    if (mfx_dbl[k][note & 127u]) mfx_off1(k, ch, (uint32_t)((int32_t)f + mfx_dbl[k][note & 127u]) & 127u, centre);
}
static void mfx_end(uint32_t k, uint32_t ch, uint32_t note)   /* the same, at once (midi_out_flush) */
{
    uint32_t f = (uint32_t)((int32_t)(note & 127u) + mfx_fold[k][note & 127u]) & 127u;
    midi_out_send(ch, f, 0);
    if (mfx_dbl[k][note & 127u]) midi_out_send(ch, (uint32_t)((int32_t)f + mfx_dbl[k][note & 127u]) & 127u, 0);
}

/* a track's waiting notes: the offs out now, the ons dropped (midi_out_flush) */
static void mfx_purge(uint32_t k)
{
    uint32_t i, j = 0;
    mfx_npend[k] = 0;
    for (i = 0; i < mfx_n; i++) {
        if (mfx_q[i].k != k) { mfx_q[j++] = mfx_q[i]; continue; }
        if (!mfx_q[i].vel && !(mfx_q[i].ch & 0xF0u)) midi_out_send(mfx_q[i].ch, mfx_q[i].note, 0);   /* (a bend dropped:
                                                         * midi_out_flush centres it) */
    }
    mfx_n = j;
    memset(mfx_late[k], 0, sizeof mfx_late[k]);
}

/* mix_block, each block after its notes: STRUM's spread, then the time on and what is due out */
static void mo_prog_tick(uint32_t k, uint32_t ch), scene_tick(void);   /* (scene.c) */
static uint16_t tm_blocks;                              /* the blocks played (mfx_tick, tm_mod_tick) */
#if TESSERA_MIDI_ONLY
static void mo_roll_tick(uint32_t n);                   /* (ROLL, below) */
#elif TESS_OXI
static void oxi_roll_tick(uint32_t n);                  /* (ROLL, below) */
#endif
#if TESSERA_MIDI_ONLY && TESS_BREATH
/* REFRESH (tessera.refresh): at the start of every 1..16 bars, a track's held notes struck again, each its off then its
 * on at once (a note played again while it sounds, as midi_out_note does it: on MIDI a new on before the old off of the
 * same note would end with that off), at the track's last on's velocity. Not a track that struck a note this bar (the
 * downbeat's own: the sequencer runs first, mix_block), nor a drum track (its note maps), nor a MICRO one (its bend) */
static void midi_out_note(const track_t *t, uint32_t note, uint32_t vel);
static uint8_t mo_rvel[NTRK];                           /* each track's last on's velocity (midi_out_note) */
static uint16_t mo_ron_bar[NTRK];                       /* and the bar it was in */
static void mo_refresh_tick(void)
{
    static const uint8_t BARS[TESS_RF_N] = {0, 1, 2, 4, 8, 16};
    static uint32_t bar = 0xFFFFFFFFu;
    uint32_t k, w, b, r;
    if (!song.playing) { bar = 0xFFFFFFFFu; return; }
    if (bar_n == bar) return;
    bar = bar_n;
    for (k = 0; k < TESSERA_TRACKS; k++) {
        const track_t *t = &trk[k];
        r = tessera.refresh[k];
        if (!r || r >= TESS_RF_N || bar % BARS[r] || mo_ron_bar[k] == (uint16_t)bar || drum_track(t) ||
            tessera.mode[k] == TESS_ENG_GRIDS || micro_active(t) || micro_chrom(t)) continue;
        for (w = 0; w < 4u; w++)
            for (b = midi_out_held[k][w]; b; b &= b - 1u)
                midi_out_note(t, w * 32u + (uint32_t)__builtin_ctz(b), mo_rvel[k] ? mo_rvel[k] : 100u);
    }
}
#endif
static void mfx_tick(uint32_t n)
{
    uint32_t k, i, j;
#if TESSERA_MIDI_ONLY
#if TESS_BREATH
    mo_refresh_tick();                                  /* (REFRESH: after the sequencer's notes of the block) */
#endif
    if (mo_owed_n | mo_owed_ano) mo_owed_drain();      /* (the offs owed first) */
    mo_roll_tick(n);
#else
    tm_blocks++;
    for (k = 0; k < TESSERA_TRACKS && settings_midi_out != MIDI_OUT_OFF; k++)   /* (an EXT track's PROGRAM: tm_mod_tick's
                                                         * in Tessera MIDI) */
        if (trk[k].eng_req == ENGI_EXT) mo_prog_tick(k, midi_out_channel(&trk[k]));
    scene_tick();                                       /* (SCENES: XFADE played; the FM-1's main loop in Tessera MIDI) */
#if TESS_OXI
    oxi_roll_tick(n);                                   /* (ROLL: GLO + F5 / G5 held) */
#endif
#endif
    for (k = 0; k < NTRK; k++) {
        uint32_t c = mfx_npend[k], gap = mfx_strum(trk[k].p[P_MSTRUM]), dir = (uint32_t)trk[k].p[P_MSDIR];
        uint8_t ord[8];
        if (!c) continue;
        for (i = 0; i < c; i++) ord[i] = (uint8_t)i;
        for (i = 1; i < c; i++)                          /* low to high (UP), high to low (DOWN), or shuffled */
            for (j = i; j > 0 && (dir == 1u ? mfx_pend[k][ord[j]].note > mfx_pend[k][ord[j - 1]].note
                                            : mfx_pend[k][ord[j]].note < mfx_pend[k][ord[j - 1]].note); j--) {
                uint8_t x = ord[j]; ord[j] = ord[j - 1]; ord[j - 1] = x;
            }
        if (dir == 2u)
            for (i = c - 1u; i > 0; i--) { uint8_t x; j = mfx_rnd() % (i + 1u); x = ord[i]; ord[i] = ord[j]; ord[j] = x; }
        mfx_npend[k] = 0;
        int32_t cv = c > 1u ? clamp(trk[k].p[P_MSCURVE], 27, 227) - 127 : 0;   /* (STRUM CURVE, -100..100 %) */
        for (i = 0; i < c; i++) {
            const mfx_pend_t *p = &mfx_pend[k][ord[i]];
            /* note i at gap * (i + cv % of i (i - last) / last): even at 0, the same total time, never backwards */
            int32_t at = (int32_t)(i * gap) + (cv ? cv * (int32_t)i * ((int32_t)i - (int32_t)(c - 1u)) * (int32_t)gap /
                                                    (100 * (int32_t)(c - 1u)) : 0);
            uint32_t late = mfx_ms(mfx_late[k][p->note]) + (uint32_t)at;
            mfx_on_at(k, p->ch, p->note, p->vel, late);
            if (p->off) mfx_put(k, p->ch, p->note, 0, late + mfx_ms(10u));
            if (p->off > 1u) mfx_put(k, p->ch | 0x80u, 0, 64, late + mfx_ms(10u));
        }
    }
    if (!song.playing) mo_delay = mo_delay_now();       /* (NUDGE: stopped, as the knobs are; kept while playing) */
    if ((mfx_now + n) / HALF_FRAMES != mfx_now / HALF_FRAMES) {   /* (a half buffer begins) */
        memcpy(mfx_gone[1], mfx_gone[0], sizeof mfx_gone[0]);
        memset(mfx_gone[0], 0, sizeof mfx_gone[0]);
    }
    mfx_now += n;
    for (i = 0, j = 0; i < mfx_n; i++) {                /* due: out, in the order they were queued */
        if ((int32_t)(mfx_now - mfx_q[i].due) >= 0) mfx_send_k(mfx_q[i].k, mfx_q[i].ch, mfx_q[i].note, mfx_q[i].vel);
        else mfx_q[j++] = mfx_q[i];
    }
    mfx_n = j;
}
#if TESSERA_MIDI_ONLY
#define MFX_ON(k, ch, note, vel) mfx_on(k, ch, note, vel)
#else
static void mfx_plain(uint32_t k, uint32_t ch, uint32_t note, uint32_t vel)   /* (a track not EXT: as played) */
{
    mfx_fold[k][note & 127u] = 0; mfx_dbl[k][note & 127u] = 0; mfx_late[k][note & 127u] = 0;
    midi_out_send(ch, note, vel);
}
#define MFX_ON(k, ch, note, vel) (trk[k].eng_req == ENGI_EXT ? mfx_on(k, ch, note, vel) : mfx_plain(k, ch, note, vel))
#endif
#define MFX_OFF(k, ch, note) mfx_off(k, ch, note)
#define MFX_END(k, ch, note) mfx_end(k, ch, note)
#endif

#if TESS_MIDI_FX
/* PROGRAM (FX > PROGRAM, tessera.rt): BANK (CC 0), SUB (CC 32) and the Program Change on the track's channel, to its
 * PORT: once a project loaded (mo_prog_reload: at once) and each time one of them is set (once the knob rests 300 ms,
 * so turning it through the programs does not send them all), MIDI OUT not OFF, a muted track too. A section's
 * (PROGRAM A, B, C): form_chain.c fc_pc_tick */
#define MO_PG_WAIT 413u                                 /* blocks: 300 ms */
static uint32_t mo_pg_want[NTRK], mo_pg_was[NTRK];      /* PROG | BANK << 8 | SUB << 16 | channel + 1 << 24 | PORT << 29
                                                         * (0: none) */
static uint16_t mo_pg_at[NTRK];
static void mo_prog_send(uint32_t k, uint32_t ch, uint32_t prog)   /* prog: 1..128 */
{
    const tess_rt_t *r = &tessera.rt[k % TESSERA_TRACKS];
    uint32_t c = mo_port(k) << 4;
    if (r->bank_m) midi_out_event(0x0Bu | c | (0xB0u | ch) << 8 | (uint32_t)(r->bank_m - 1u) << 24);
    if (r->bank_l) midi_out_event(0x0Bu | c | (0xB0u | ch) << 8 | 32u << 16 | (uint32_t)(r->bank_l - 1u) << 24);
    midi_out_event(0x0Cu | c | (0xC0u | ch) << 8 | (prog - 1u) << 16);
}
#if TESSERA_MIDI_ONLY
static void mo_prog_reload(void)                        /* (project.c project_load) each PROGRAM out again, at once */
{
    for (uint32_t k = 0; k < NTRK; k++) {
        mo_pg_was[k] = 0;
        mo_pg_at[k] = (uint16_t)(tm_blocks - MO_PG_WAIT);
    }
}
#endif
static void mo_prog_tick(uint32_t k, uint32_t ch)
{
    const tess_rt_t *r = &tessera.rt[k];
    uint32_t want = r->prog && ch < 16u ? r->prog | (uint32_t)r->bank_m << 8 | (uint32_t)r->bank_l << 16 | (ch + 1u) << 24 |
                                          (uint32_t)r->port << 29 : 0u;
    if (want != mo_pg_want[k]) {                        /* (set now: it waits for the knob to rest) */
        mo_pg_at[k] = tm_blocks;
        mo_pg_want[k] = want;
    }
    if (!want || want == mo_pg_was[k] || (uint16_t)(tm_blocks - mo_pg_at[k]) < MO_PG_WAIT) return;
    mo_pg_was[k] = want;
    mo_prog_send(k, ch, r->prog);
}
#if TESSERA_MIDI_ONLY
/* PC SEQ (FX > PC SEQ, tessera.pcs; Spektro NGEN's ProgSeq): the track's first note from PLAY sends step 1's Program
 * Change (after the BANK, on the track's channel, before the note), every EVERY notes later the next step's, round its
 * STEPS. A chord (the notes of one block) counts once. A step's PROG AUTO: PROGRAM (else 1) + its place. OFF: nothing */
#define pcs_at tessera.pcs_at                            /* (its place while playing: tessera.h, at tessera's end) */
#define pcs_n tessera.pcs_n
#define pcs_blk tessera.pcs_blk
static void pcs_play(void) { memset(pcs_at, 0, sizeof pcs_at); memset(pcs_n, 0, sizeof pcs_n); }   /* (seq.c seq_start) */
static __attribute__((noinline)) void pcs_note(uint32_t k)   /* (noinline: mfx_on is inlined in many places) */
{
    const tess_pcs_t *s = &tessera.pcs[k % TESSERA_TRACKS];
    uint32_t ch = midi_out_channel(&trk[k]), p;
    if (k >= TESSERA_TRACKS || !s->steps || ch >= 16u || settings_midi_out == MIDI_OUT_OFF) return;
    if (pcs_n[k] && pcs_blk[k] == mfx_now) return;     /* (the chord's other notes) */
    pcs_blk[k] = mfx_now;
    if (pcs_n[k] > s->every) pcs_n[k] = 0, pcs_at[k]++;
    if (pcs_n[k]++) return;
    pcs_at[k] = (uint8_t)(pcs_at[k] % s->steps);
    p = s->prog[pcs_at[k]] ? s->prog[pcs_at[k]] : (tessera.rt[k].prog ? tessera.rt[k].prog : 1u) + pcs_at[k];
    mo_prog_send(k, ch, p > 128u ? p - 128u : p);
}
#endif
#endif

#if TESSERA_MIDI_ONLY

/* ENV CC and LFO CC (core.h P_ECC ..): with no voices, each track's envelope runs here, at control rate: ATK DEC SUS
 * REL as straight segments (ENV_LIN, the times the voices' have), every note starting it again from where it is,
 * the release once the track's last note ended (tm_gate: notes played, MIDI OUT's or not). It is the track's ENV for
 * the mods too (t->m_env), and the LFO ticks here (voice.c track_lfo_tick; it restarts with a phrase there). Each
 * goes out as its CC on the track's MIDI channel when DEPTH is not 0: BASE + 2 x DEPTH x ENV (0..1: 100 % the whole
 * 0..127), BASE + DEPTH x the LFO (-1..1, or 0..1 UNI: 100 % from 0 to 127 around 64), when the value changed and at most every 12 blocks (~9 ms) each, as a mod onto CC */
enum { TM_IDLE, TM_ATK, TM_DEC, TM_SUS, TM_REL };
static uint32_t tm_held[NTRK][4];                       /* the notes playing on each track, a bit each */
static volatile uint8_t tm_act[NTRK], tm_act_t[NTRK];   /* each track's latest note + 1, and the frames it stays lit
                                                         * for (HOME: ui_mono.c mo_stage_wave) */
static uint8_t tm_stage[NTRK], tm_peak;                /* tm_peak bit k: its attack just ended (its top goes out
                                                         * at once, not 12 blocks on) */
static int32_t tm_lvl[NTRK];                            /* the envelope, Q24 */
static uint8_t tm_cc_was[NTRK][2], tm_cc_num[NTRK][2];  /* the value sent last (0xFF: none) and on which CC */
static uint16_t tm_cc_at[NTRK][2];
static int32_t tm_sm[NTRK][2] = {[0 ... NTRK - 1] = {-1, -1}};   /* SMOOTH: each CC eased, Q16 (-1: none yet) */

/* SMOOTH (core.h P_MSMOOTH, track t's): a CC's value (0..127) eases to each new one, a step each block of n samples,
 * most of the way in SMOOTH's time (GLIDE's curve); *s its state, Q16 (-1: none yet, at once). ENV CC, LFO CC and
 * the mods onto CC (cord.c cord_cc_tick) */
static int32_t tm_slew(int32_t *s, int32_t v, const track_t *t, uint32_t n)
{
    int32_t a;
    if (t->p[P_MSMOOTH] <= 0 || *s < 0) { *s = v << 16; return v; }
    a = (int32_t)(14861u * n / time_ms_x10((uint32_t)clamp(t->p[P_MSMOOTH], 1, 100)));   /* (Q16: 65536 x n / FS / s) */
    a = clamp(a, 1, 32768);
    *s += (((v << 16) - *s) >> 8) * a >> 8;
    return (*s + 32768) >> 16;
}

static void crow_note(uint32_t k, uint32_t note, uint32_t on, uint32_t held);   /* crow.c */
static void crow_tick(void), crow_start(void), crow_stop(void), crow_clock(uint32_t n, uint32_t beat);
static void tm_gate(const track_t *t, uint32_t note, uint32_t on)   /* (voice.c trk_note_on / trk_note_off; on: the
                                                                      * velocity; note past 127, off: all, trk_all_off) */
{
    uint32_t k = trk_index(t) % NTRK, bit = 1u << (note & 31u), *w = &tm_held[k][(note >> 5) & 3u], held;
    if (note > 127u) memset(tm_held[k], 0, sizeof tm_held[k]);
    else if (on) {
        held = (tm_held[k][0] | tm_held[k][1] | tm_held[k][2] | tm_held[k][3]) != 0u;   /* (crow: legato) */
        *w |= bit;
        tm_act[k] = (uint8_t)(note + 1u), tm_act_t[k] = 6u;   /* (HOME's activity: ui_mono.c mo_stage_wave) */
        tm_stage[k] = TM_ATK;
        crow_note(k, note, on, held);                   /* (crow's PITCH, GATE, TRIG, ENV of the track; ii's level) */
        return;
    }
    *w &= ~bit;
    held = (tm_held[k][0] | tm_held[k][1] | tm_held[k][2] | tm_held[k][3]) != 0u;
    if (!held && tm_stage[k] != TM_IDLE)
        tm_stage[k] = TM_REL;
    crow_note(k, note, 0, held);
}

static void tm_env_tick(track_t *t, uint32_t k, uint32_t n)
{
#define TM_STEP(x) ((int32_t)(ENV_LIN[(uint32_t)(x) & 127u] >> 5) * (int32_t)n)   /* (ENV_LIN: Q24 a CTL = 32) */
    int32_t v = tm_lvl[k], sus = clamp(t->p[P_SUS], 0, 127) * 132104;
    switch (tm_stage[k]) {
    case TM_ATK:
        v += TM_STEP(t->p[P_ATK]);
        if (v >= 1 << 24) v = 1 << 24, tm_stage[k] = TM_DEC, tm_peak |= (uint8_t)(1u << k);
        break;
    case TM_DEC:
        v -= TM_STEP(t->p[P_DEC]);
        if (v <= sus) v = sus, tm_stage[k] = TM_SUS;
        break;
    case TM_SUS:
        v = sus;
        break;
    case TM_REL:
        v -= TM_STEP(t->p[P_REL]);
        if (v <= 0) v = 0, tm_stage[k] = TM_IDLE;
        break;
    default:
        v = 0;
    }
#undef TM_STEP
    tm_lvl[k] = v;
    t->m_env = v >> 9;
}

static void tm_mod_tick(uint32_t n)                     /* (mix.c mix_block, each block) */
{
    uint32_t k, j;
    tm_blocks++;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        uint32_t ch = midi_out_channel(t);
        track_lfo_tick(t);
        tm_env_tick(t, k, n);
        if (k < TESSERA_TRACKS && settings_midi_out != MIDI_OUT_OFF) mo_prog_tick(k, ch);
        if (settings_midi_out == MIDI_OUT_OFF || ch == MIDI_OUT_NONE || t->p[P_MUTE]) continue;
        for (j = 0; j < 2u; j++) {
            int32_t depth = t->p[j ? P_LDEPTH : P_EDEPTH], src, v;
            uint32_t cc = (uint32_t)clamp(t->p[j ? P_LCC : P_ECC], 1, 119);
            if (!depth) continue;
            src = j ? mulq15(t->lfo_val, t->lfo_fade) : t->m_env;
            v = tm_slew(&tm_sm[k][j], clamp(t->p[j ? P_LBASE : P_EBASE] + (((j ? 1 : 2) * depth * src) >> 15), 0, 127), t, n);
            if ((uint16_t)(tm_blocks - tm_cc_at[k][j]) < 12u && (j || !(tm_peak >> k & 1u))) continue;
            if (cc == tm_cc_num[k][j] && (uint32_t)v == tm_cc_was[k][j]) continue;
            tm_cc_was[k][j] = (uint8_t)v;
            tm_cc_num[k][j] = (uint8_t)cc;
            tm_cc_at[k][j] = tm_blocks;
            mfx_put(k, MO_KCC | ch, cc, (uint32_t)v, mo_lead(k));   /* (NUDGE: with its notes) */
        }
    }
    tm_peak = 0;
    crow_tick();                                        /* (crow's lines: crow.c) */
}
#elif !TESS_MIDI_FX
#define MFX_ON(k, ch, note, vel) midi_out_send(ch, note, vel)
#define MFX_OFF(k, ch, note) midi_out_send(ch, note, 0)
#define MFX_END(k, ch, note) midi_out_send(ch, note, 0)
#endif

#if TESS_MIDI_FX
static uint8_t mo_hold[NTRK][8], mo_hold_n[NTRK];      /* GATE HELD: the notes left sounding, as played */
static uint32_t mo_hold_at[NTRK];                       /* (when the latest went on: a chord's notes share it) */
/* VEL AT GEN (ROUTE, OCT- held): the notes the track's generator marked its second part (tessera.c tess_rl_now, each
 * generator's own), a bit each, kept till the generator plays that note again (a ratchet keeps it; a key clears it) */
static uint32_t mo_role[TESSERA_TRACKS][4] TM_POOL;
static void midi_out_role(uint32_t k, uint32_t note, uint32_t b)
{
    uint32_t m = 1u << (note & 31u), *w = &mo_role[k % TESSERA_TRACKS][(note >> 5) & 3u];
    *w = b ? *w | m : *w & ~m;
}
static int mo_vlayer(const tess_rt_t *r, uint32_t k, uint32_t note, uint32_t vel)   /* 1: VEL LAYER takes the note */
{
    if (!r->vl_at || !r->vl_ch) return 0;
    return r->vl_at == TESS_RT_GEN ? (int)(mo_role[k][(note >> 5) & 3u] >> (note & 31u) & 1u) : vel >= r->vl_at;
}
#endif
#if TESSERA_MIDI_ONLY
static uint8_t mo_mono[NTRK][8], mo_mono_n[NTRK], mo_mono_out[NTRK], mo_mono_vel[NTRK];   /* VOICE MONO over MIDI
                                                         * (midi_out_note): the notes held, the one out + 1, its velocity */
/* microtonal over MIDI (midi_out_note1): a microtonal track's notes are its degrees (microtonal.h); each goes out as
 * the semitone nearest its pitch, and on a MONO / LEGATO / UNISON track with a pitch bend for the rest just before
 * it (BEND RANGE: the bend's semitones, as the synth on the other side has it). The bend goes back to the centre
 * after the bent note's off (not when a note follows at once: it sends its own), when a note needs none (a POLY
 * track, a scale changed) and at STOP. POLY: the nearest semitone only */
static int8_t mo_micro[NTRK][128] TM_POOL;              /* each note played went out this far moved: its off follows */
static uint16_t mo_bend_v[NTRK] = {[0 ... NTRK - 1] = 8192};   /* the bend the track sent last */
static uint8_t mo_bend_n[NTRK], mo_bend_keep, mo_bent;  /* the note it bends + 1; 1: a note follows this off (MONO);
                                                         * bit k: track k bent since its last flush */
/* BASS CH (and CH SPREAD): a note may go out on a channel of its own, so each note keeps the one its on went out on, and
 * its off (a flush, a note struck again) follows it there */
static uint8_t mo_nch[NTRK][128] TM_POOL;
static uint8_t mo_dln[TESSERA_TRACKS][TESS_DL_N];      /* each drum lane's note as its last on went out + 1 (0: none) */
static uint8_t mo_dxn[TESSERA_TRACKS][TESS_DX_N];      /* .. each extra pad's */
#define MO_CH(k, n) mo_nch[k][(n) & 127u]
#define MO_CH_RE(k, n, ch) mo_nch[k][(n) & 127u]
static uint8_t mo_rr[NTRK];                            /* ROUND: the channel to try first, from the track's */
static uint16_t mo_chb[16] = {[0 ... 15] = 8192}, mo_chbent[NTRK];   /* SPREAD: each channel's bend sent last; the
                                                         * channels a track bent, a bit each (centred at its flush) */
static int mo_spread(const track_t *t, uint32_t k)     /* 1: SPREAD spreads the track's notes */
{
    return k < TESSERA_TRACKS && tessera.ch_rr[k] && trk_vmode(t) == V_POLY && !drum_track(t);
}
/* the channel a note goes out on (ch: the track's): ROUTE's VEL LAYER (played at VEL AT or harder: VEL CH), else its
 * SPLIT (LO..HI: SPLIT's channel), any track but a drum track's; then a POLY track's: BASS's note on BASS CH (chord.c chord_out: the chord
 * the track plays now); SPREAD CHORD: the chord's i-th note on ch + i (BASS on its own channel not counted), a note
 * outside the chord on ch; ROUND: the next of COUNT channels with none of the track's notes on it, else the next.
 * MONO, LEGATO, UNISON and drum tracks: always ch */
static uint32_t mo_route(const track_t *t, uint32_t k, uint32_t note, uint32_t vel, uint32_t ch)
{
    uint32_t n, i, j, used = 0;
    if (ch < 16u && (n = dl_lane(t, k, note)) < TESS_DL_N && tessera.dl[k][n].ch)   /* (a drum lane's CH) */
        return tessera.dl[k][n].ch - 1u;
    if (ch < 16u && (n = dx_pad(t, k, note)) < TESS_DX_N && tessera.dx[k][n].ch)    /* (an extra pad's) */
        return tessera.dx[k][n].ch - 1u;
    if (ch < 16u && k < TESSERA_TRACKS && !drum_track(t)) {   /* ROUTE: VEL LAYER over SPLIT (the note as played;
                                                         * a lane's CH first) */
        const tess_rt_t *r = &tessera.rt[k];
        if (mo_vlayer(r, k, note, vel)) return r->vl_ch - 1u;
        if (r->sp_ch && note >= r->sp_lo && note <= 127u - r->sp_hi) return r->sp_ch - 1u;
    }
    if (ch >= 16u || k >= TESSERA_TRACKS || trk_vmode(t) != V_POLY || drum_track(t)) return ch;
    j = tessera.ch_bassch[k] && chord_out[k].bass;      /* (the bass not counted below) */
    if (j && chord_out[k].n && chord_out[k].note[0] == note) return tessera.ch_bassch[k] - 1u;
    if (!tessera.ch_rr[k]) return ch;
    n = tessera.ch_rrn[k] ? tessera.ch_rrn[k] : TESS_RR_DEF;
    if (tessera.ch_rr[k] == TESS_RR_CHORD) {
        for (i = j; i < chord_out[k].n; i++)
            if (chord_out[k].note[i] == note) return (ch + (i - j) % n) & 15u;
        return ch;
    }
    for (i = 0; i < 128u; i++)                          /* ROUND: the channels in use */
        if (midi_out_held[k][i >> 5] >> (i & 31u) & 1u && ((mo_nch[k][i] - ch) & 15u) < n)
            used |= 1u << ((mo_nch[k][i] - ch) & 15u);
    for (i = 0, j = mo_rr[k] % n; i < n && (used >> j & 1u); i++) j = (j + 1u) % n;
    if (i == n) j = mo_rr[k] % n;                       /* (all busy: the next anyway) */
    mo_rr[k] = (uint8_t)((j + 1u) % n);
    return (ch + j) & 15u;
}
#elif TESS_MIDI_FX
/* Cosmati and the Daisy: an EXT track's CHANNELS, SPLIT and VEL LAYER, as Tessera MIDI's mo_route above (no drum lanes,
 * no BASS CH); CHANNELS' CHORD puts the notes starting in one block on the next channel each, from the track's */
static uint8_t mo_nch[NTRK][128];
#define MO_CH(k, n) mo_nch[k][(n) & 127u]
#define MO_CH_RE(k, n, ch) mo_nch[k][(n) & 127u]
static uint8_t mo_rr[NTRK], mo_cb_n[NTRK];             /* ROUND: the channel to try first; CHORD: the notes this block */
static uint32_t mo_cb_at[NTRK];
static uint32_t mo_route(const track_t *t, uint32_t k, uint32_t note, uint32_t vel, uint32_t ch)
{
    uint32_t n, i, j, used = 0;
    const tess_rt_t *r;
    if (ch >= 16u || k >= TESSERA_TRACKS || t->eng_req != ENGI_EXT) return ch;
    r = &tessera.rt[k];
    if (mo_vlayer(r, k, note, vel)) return r->vl_ch - 1u;
    if (r->sp_ch && note >= r->sp_lo && note <= 127u - r->sp_hi) return r->sp_ch - 1u;
    if (trk_vmode(t) != V_POLY || !tessera.ch_rr[k]) return ch;
    n = tessera.ch_rrn[k] ? tessera.ch_rrn[k] : TESS_RR_DEF;
    if (tessera.ch_rr[k] == TESS_RR_CHORD) {
        if (mo_cb_at[k] != mfx_now) mo_cb_at[k] = mfx_now, mo_cb_n[k] = 0;
        return (ch + mo_cb_n[k]++ % n) & 15u;
    }
    for (i = 0; i < 128u; i++)                          /* ROUND: the channels in use */
        if (midi_out_held[k][i >> 5] >> (i & 31u) & 1u && ((mo_nch[k][i] - ch) & 15u) < n)
            used |= 1u << ((mo_nch[k][i] - ch) & 15u);
    for (i = 0, j = mo_rr[k] % n; i < n && (used >> j & 1u); i++) j = (j + 1u) % n;
    if (i == n) j = mo_rr[k] % n;                       /* (all busy: the next anyway) */
    mo_rr[k] = (uint8_t)((j + 1u) % n);
    return (ch + j) & 15u;
}
#else
#define MO_CH(k, n) midi_out_chan[k]
#define MO_CH_RE(k, n, ch) ch
#endif

/* every note track k still has on goes off */
static void midi_out_flush(uint32_t k)
{
#if TESS_MIDI_FX
    mfx_purge(k);
#endif
#if TESSERA_MIDI_ONLY
    mo_mono_n[k % NTRK] = 0; mo_mono_out[k % NTRK] = 0;
#endif
#if TESS_MIDI_FX
    mo_hold_n[k % NTRK] = 0;
#endif
    for (uint32_t w = 0; w < 4u; w++)
        for (uint32_t b = midi_out_held[k][w]; b; b &= b - 1u)
            MFX_END(k, MO_CH(k, w * 32u + (uint32_t)__builtin_ctz(b)),
                    (uint32_t)((int32_t)(w * 32u + (uint32_t)__builtin_ctz(b)) + midi_out_tr[k]));
    memset(midi_out_held[k], 0, sizeof midi_out_held[k]);
#if TESSERA_MIDI_ONLY
    if (mo_bent >> (k % NTRK) & 1u && midi_out_chan[k] < 16u) {   /* (after the offs: the bend back, owed if need be) */
        mo_owed_bend |= (uint16_t)(1u << midi_out_chan[k]);
        mo_owed_drain();
    }
    mo_bent &= (uint8_t)~(1u << (k % NTRK));
    mo_bend_v[k % NTRK] = 8192; mo_bend_n[k % NTRK] = 0;
    if (mo_chbent[k % NTRK]) {                          /* (SPREAD's channels bent: back to the centre) */
        mo_owed_bend |= mo_chbent[k % NTRK];
        for (uint32_t c = 0; c < 16u; c++) if (mo_chbent[k % NTRK] >> c & 1u) mo_chb[c] = 8192;
        mo_chbent[k % NTRK] = 0;
        mo_owed_drain();
    }
#endif
#if TESS_MIDI_FX
    mo_rr[k % NTRK] = 0;
#endif
}

/* DRUM MAP ROW: a General MIDI drum note (the drum grid's and ATLAS's: eng_drum.c DRUM_LANE_NOTE) as one note a drum
 * in a row from 36, in a drum machine's track order (BD SD RS CP BT LT MT HT CH OH CY CB); any other note as it is */
static uint32_t midi_out_map(uint32_t dm, uint32_t note)
{
    static const uint8_t GM[8] = {36, 38, 37, 39, 45, 42, 46, 56}, ROW[8] = {0, 1, 2, 3, 5, 8, 9, 11};
    if (dm == TESS_DM_ROW)
        for (uint32_t i = 0; i < 8u; i++)
            if (note == GM[i]) return 36u + ROW[i];
    return note;
}
static uint8_t midi_out_dm[NTRK];                        /* the DRUM MAP the notes held went out with */

#if TESS_MIDI_FX
/* FX > MODULAR (tessera.md_cc): before a note, ACC CC 127 if the playing step has an accent, else 0, SLIDE CC the same
 * for a slide; each sent only when it changes, with the note just after it (mfx_on1) */
static uint8_t mo_mdv[NTRK][2];                         /* the value each sent last + 1 (0: none yet) */
static void mo_mdcc(const track_t *t, uint32_t k)
{
    uint32_t j, cc, v, f = song.playing ? t->step[t->seq_idx % NSTEP].flags : 0u;
    for (j = 0; k < TESSERA_TRACKS && j < 2u; j++) {
        if (!(cc = tessera.md_cc[k][j])) continue;
        v = f & (j ? SF_SLIDE : SF_ACCENT) ? 127u : 0u;
        if (mo_mdv[k][j] == v + 1u) continue;
        mo_mdv[k][j] = (uint8_t)(v + 1u);
        mo_md_want[j][0] = (uint8_t)cc, mo_md_want[j][1] = (uint8_t)(v + 1u);
    }
}
#endif
#if TESSERA_MIDI_ONLY
/* FX > MODULAR's FINE (tessera.md_fine): the track's bend at rest, cents over the BEND range (EDIT > VOICE) */
static uint32_t mo_centre(const track_t *t, uint32_t k)
{
    int32_t c = k < TESSERA_TRACKS ? tessera.md_fine[k] : 0;
    return (uint32_t)clamp(8192 + c * 8192 / ((clamp(t->p[P_MBEND], -1, 22) + 2) * 100), 0, 16383);
}
#endif
#if TESS_MIDI_FX
static void midi_out_note1(const track_t *t, uint32_t note, uint32_t vel)   /* (midi_out_note: MONO's choice, GATE first) */
#else
static void midi_out_note(const track_t *t, uint32_t note, uint32_t vel)
#endif
{
    uint32_t k = trk_index(t), ch = midi_out_channel(t), bit, *w;
    uint32_t dm = k < TESSERA_TRACKS && (drum_track(t) || tessera.mode[k] == TESS_ENG_GRIDS) ? tessera.midi_dmap[k] : 0u;
    int32_t tr = k < TESSERA_TRACKS ? tessera.midi_tr[k] : 0, s;
#if TESSERA_MIDI_ONLY
    if (k < TESSERA_TRACKS && !drum_track(t) && tessera.mode[k] != TESS_ENG_GRIDS)
        tr += song.g[G_KTRN];                          /* KEY TRNS (midi_control.c): every track but the drums */
    uint32_t bend = mo_centre(t, k), in = note & 127u, chn;
    int8_t dlms = 0;
    note &= 127u;
    if (!vel) note = (uint32_t)((int32_t)note + mo_micro[k][note]) & 127u;   /* (where its on went) */
    else if (micro_active(t) || micro_chrom(t)) {     /* the nearest semitone, the rest as a bend (MONO) */
        int32_t p = clamp(micro_active(t) ? micro_pitch(t, (int32_t)note) : micro_chrom_pitch(t, note), 0, 1270000),
                n = (p + 5000) / 10000;
        if (trk_vmode(t) != V_POLY || mo_spread(t, k))   /* (SPREAD: a POLY note its own channel, so its own bend) */
            bend = (uint32_t)clamp((int32_t)bend + (p - n * 10000) * 8192 / ((clamp(t->p[P_MBEND], -1, 22) + 2) * 10000), 0, 16383);
        mo_micro[k][note] = (int8_t)(n - (int32_t)note);
        note = (uint32_t)n;
    } else mo_micro[k][note] = 0;
#endif
    note = midi_out_map(vel ? dm : midi_out_dm[k], note & 127u);
#if TESSERA_MIDI_ONLY
    if ((chn = dl_lane(t, k, in)) < TESS_DL_N) {     /* a drum lane: its NOTE (its off: the note its on went as) */
        if (vel && tessera.dl[k][chn].note) note = tessera.dl[k][chn].note;
        else if (!vel && mo_dln[k][chn]) note = mo_dln[k][chn] - 1u;
        if (vel) mo_dln[k][chn] = (uint8_t)(note + 1u);
        if (vel) dlms = tessera.dl[k][chn].nudge;
    } else if ((chn = dx_pad(t, k, in)) < TESS_DX_N) {   /* an extra pad: its NOTE (its off: as its on went) */
        if (vel && tessera.dx[k][chn].note) note = tessera.dx[k][chn].note;
        else if (!vel && mo_dxn[k][chn]) note = mo_dxn[k][chn] - 1u;
        if (vel) mo_dxn[k][chn] = (uint8_t)(note + 1u);
    }
#endif
    bit = 1u << (note & 31u);
    w = &midi_out_held[k][(note >> 5) & 3u];
    if (!vel) {
#if TESSERA_MIDI_ONLY
        if ((*w & bit) && mo_bend_n[k] == (uint32_t)((int32_t)note + midi_out_tr[k]) + 1u && !mo_bend_keep) {
            mo_bend_after = 1;                            /* (the bent note ends: the bend back after its off) */
            mo_bend_v[k] = 8192; mo_bend_n[k] = 0;
        }
#endif
        if (*w & bit)
            MFX_OFF(k, MO_CH(k, note), (uint32_t)((int32_t)note + midi_out_tr[k]));
        *w &= ~bit;
#if TESSERA_MIDI_ONLY
        mo_bend_after = 0;
#endif
        return;
    }
    if (ch != midi_out_chan[k] || tr != midi_out_tr[k] || dm != midi_out_dm[k]) {   /* the channel, TRANSPOSE or DRUM
                                                                                      * MAP changed: end the notes sent */
        midi_out_flush(k);                                    /* with the old ones */
        midi_out_chan[k] = (uint8_t)ch;
        midi_out_tr[k] = (int8_t)tr;
        midi_out_dm[k] = (uint8_t)dm;
    }
    s = (int32_t)note + tr;
    if (ch == MIDI_OUT_NONE || s < 0 || s > 127)  /* (OFF, or moved out of MIDI's range: nothing held to end later) */
        return;
    if (*w & bit)                                 /* sounding already: it starts again */
        MFX_OFF(k, MO_CH_RE(k, note, ch), (uint32_t)s);
#if TESSERA_MIDI_ONLY
    chn = mo_route(t, k, in, vel, ch);            /* (ROUTE, BASS CH, SPREAD: its own channel; its off follows it, MO_CH) */
    mo_nch[k][note] = (uint8_t)chn;
    if (mo_spread(t, k) && chn < 16u) {           /* SPREAD: the bend of the note's channel, before it (mfx_on) */
        if (bend != mo_chb[chn]) mo_bend_want = bend + 1u, mo_chb[chn] = (uint16_t)bend;
        if (bend != 8192u) mo_chbent[k] |= (uint16_t)(1u << chn);
    } else if (bend != mo_bend_v[k]) {            /* (sent with the on, just before it: mfx_on) */
        mo_bend_want = bend + 1u;
        mo_bend_v[k] = (uint16_t)bend;
        if (bend != 8192u) mo_bent |= (uint8_t)(1u << k);
    }
    mo_bend_n[k] = bend != mo_centre(t, k) && !mo_spread(t, k) ? (uint8_t)(s + 1) : 0u;   /* (SPREAD: centred at the flush;
                                                         * FINE alone: no centre after the note, its tail in tune) */
#endif
#if TESSERA_MIDI_ONLY
    mo_dl_ms = dlms;                              /* (a drum lane's NUDGE: mo_lead) */
    mo_mdcc(t, k);                                /* (FX > MODULAR's CCs, before the note: mfx_on1) */
    MFX_ON(k, chn, (uint32_t)s, vel > 127u ? 127u : vel);
    mo_md_want[0][1] = mo_md_want[1][1] = 0;
    mo_bend_want = 0;
    mo_dl_ms = 0;
#if TESS_BREATH
    mo_rvel[k] = (uint8_t)(vel > 127u ? 127u : vel), mo_ron_bar[k] = (uint16_t)bar_n;   /* (REFRESH's) */
#endif
#elif TESS_MIDI_FX
    ch = mo_route(t, k, note, vel, ch);           /* (an EXT track's SPLIT, VEL LAYER, CHANNELS: its off follows, MO_CH) */
    mo_nch[k][note] = (uint8_t)ch;
    if (t->eng_req == ENGI_EXT) mo_mdcc(t, k);    /* (MODULAR's CCs, before the note: mfx_on1) */
    MFX_ON(k, ch, (uint32_t)s, vel > 127u ? 127u : vel);
    mo_md_want[0][1] = mo_md_want[1][1] = 0;
#else
    MFX_ON(k, ch, (uint32_t)s, vel > 127u ? 127u : vel);
#endif
    *w |= bit;
}

#if TESSERA_MIDI_ONLY
/* VOICE MONO / LEGATO / UNISON over MIDI: one note at a time. The notes held are a stack (as voice.c's mono_stack, kept
 * here: MIDI OUT's notes are not the voices'); PRIO LAST / LOW / HIGH picks the one that sounds. A new winner ends the
 * old note first in MONO, just after its own on in LEGATO and UNISON (an overlap: a mono synth glides, its envelope
 * goes on); a released winner hands over to the next held note. A drum track (VOICE does not apply) plays
 * every note */
static uint32_t mo_mono_pick(uint32_t k, uint32_t prio)
{
    uint32_t i, n = mo_mono[k][mo_mono_n[k] - 1u];
    for (i = 0; i < mo_mono_n[k]; i++)
        if (prio == 1u ? mo_mono[k][i] < n : prio == 2u && mo_mono[k][i] > n)
            n = mo_mono[k][i];
    return n;
}

static void mo_mono_drop(uint32_t k, uint32_t note)
{
    uint32_t i, j = 0;
    for (i = 0; i < mo_mono_n[k]; i++)
        if (mo_mono[k][i] != note) mo_mono[k][j++] = mo_mono[k][i];
    mo_mono_n[k] = (uint8_t)j;
}

static void mo_mono_to(const track_t *t, uint32_t k, uint32_t from, uint32_t to, uint32_t vel)   /* from + 1, 0: none */
{
    if (from && trk_vmode(t) != V_MONO) {               /* LEGATO / UNISON: the new note on first, the old one's off a
                                                         * millisecond after it, so a mono synth on the other side glides */
        midi_out_note1(t, to, vel);
        mfx_legato = 1;
        midi_out_note1(t, from - 1u, 0);
        mfx_legato = 0;
        return;
    }
    mo_bend_keep = 1;                                   /* (MONO: the next note sends its own bend) */
    if (from) midi_out_note1(t, from - 1u, 0);
    mo_bend_keep = 0;
    midi_out_note1(t, to, vel);
}

#endif

#if TESS_MIDI_FX
/* FX > MODULAR's GATE (tessera.md_gate): TRIG ends each note 10 ms after its on, whatever the step's length (the
 * offs played: none); HELD leaves it sounding until the track's next note (a chord: its notes together), on a
 * LEGATO or UNISON track the new note's on first (an overlap: the gear glides), else the old notes' offs first. STOP,
 * a mute or a channel change ends them (midi_out_flush). VOICE's MONO stack is not used: the track's notes as played */
static void mo_hold_end(const track_t *t, uint32_t k, uint32_t keep)   /* keep + 1: a note not to end (0: none) */
{
#if TESSERA_MIDI_ONLY
    mo_bend_keep = 1;                                   /* (the next note sends its own bend) */
#endif
    for (uint32_t i = 0; i < mo_hold_n[k]; i++)
        if (mo_hold[k][i] + 1u != keep) midi_out_note1(t, mo_hold[k][i], 0);
#if TESSERA_MIDI_ONLY
    mo_bend_keep = 0;
#endif
    mo_hold_n[k] = 0;
}
static int mo_gate(const track_t *t, uint32_t k, uint32_t note, uint32_t vel)   /* 1: done here */
{
    uint32_t g = k < TESSERA_TRACKS ? tessera.md_gate[k] : 0u, i, j, leg = trk_vmode(t) >= V_LEGATO;
#if TESSERA_MIDI_ONLY
    if (!g) return 0;
    mo_mono_n[k] = 0; mo_mono_out[k] = 0;
#else
    if (!g || t->eng_req != ENGI_EXT) return 0;         /* (Cosmati, the Daisy: an EXT track's) */
#endif
    if (!vel) return 1;                                 /* (the off played: TRIG's went already, HELD's waits) */
    note &= 127u;
    if (g == 1u) {
        midi_out_note1(t, note, vel);
        mo_trig = mfx_ms(10u);
        midi_out_note1(t, note, 0);
        mo_trig = 0;
        return 1;
    }
    if (mo_hold_at[k] != mfx_now || !mo_hold_n[k]) {   /* (a new step: the notes held end) */
        if (!leg) mo_hold_end(t, k, 0u);
        else {
            midi_out_note1(t, note, vel);
            mfx_legato = 1;
            mo_hold_end(t, k, note + 1u);
            mfx_legato = 0;
            vel = 0;                                    /* (on already) */
        }
    }
    for (i = 0; i < mo_hold_n[k] && mo_hold[k][i] != note; i++) {}
    if (vel) midi_out_note1(t, note, vel);
    if (i == mo_hold_n[k]) {
        if (i >= sizeof mo_hold[k]) {                   /* (full: the oldest ends) */
            midi_out_note1(t, mo_hold[k][0], 0);
            for (--i, j = 0; j < i; j++) mo_hold[k][j] = mo_hold[k][j + 1u];   /* (no memmove in libc.c) */
        }
        mo_hold[k][i] = (uint8_t)note;
        mo_hold_n[k] = (uint8_t)(i + 1u);
    }
    mo_hold_at[k] = mfx_now;
    return 1;
}
#endif

#if TESSERA_MIDI_ONLY

static void midi_out_note(const track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t k = trk_index(t) % NTRK, out, want;
    if (mo_gate(t, k, note, vel)) return;
    if (trk_vmode(t) == V_POLY) {                       /* (a mode change: the stack starts afresh) */
        mo_mono_n[k] = 0; mo_mono_out[k] = 0;
        midi_out_note1(t, note, vel);
        return;
    }
    note &= 127u;
    out = mo_mono_out[k];
    if (vel) {
        mo_mono_drop(k, note);
        if (mo_mono_n[k] >= sizeof mo_mono[k]) mo_mono_drop(k, mo_mono[k][0]);   /* (full: the oldest goes) */
        mo_mono[k][mo_mono_n[k]++] = (uint8_t)note;
        mo_mono_vel[k] = (uint8_t)(vel > 127u ? 127u : vel);
        want = mo_mono_pick(k, (uint32_t)t->p[P_PRIO]);
        if (out == want + 1u && want != note)
            return;                                     /* LOW / HIGH: this note does not win */
        mo_mono_to(t, k, out == want + 1u ? 0u : out, want, vel);   /* (the same note again: it starts again) */
        mo_mono_out[k] = (uint8_t)(want + 1u);
        return;
    }
    mo_mono_drop(k, note);
    if (out != note + 1u) {
        midi_out_note1(t, note, 0);                     /* (not the one sounding: nothing out, or a note from before) */
        return;
    }
    if (!mo_mono_n[k]) {
        midi_out_note1(t, note, 0);
        mo_mono_out[k] = 0;
        return;
    }
    want = mo_mono_pick(k, (uint32_t)t->p[P_PRIO]);     /* back to a note still held */
    mo_mono_to(t, k, out, want, mo_mono_vel[k]);
    mo_mono_out[k] = (uint8_t)(want + 1u);
}
#elif TESS_MIDI_FX
static void midi_out_note(const track_t *t, uint32_t note, uint32_t vel)
{
    if (!mo_gate(t, trk_index(t) % NTRK, note, vel)) midi_out_note1(t, note, vel);
}
#endif

#if TESSERA_MIDI_ONLY
/* SEQ > TEMPO > GROOVE (core.h G_GROOVE): a template of 16 steps from PLAY (the track's own steps: its DIV's), each a
 * byte: how late, in 5 % of the step (high nibble), and its velocity, 40 + 5 x the low nibble % (12: as played). Late
 * only (nothing waits for it); a note's off as late (mfx_late), so it keeps its length. The sequencer's notes only:
 * live keys stay as played */
static uint32_t mo_groove(const track_t *t, uint32_t vel)   /* the velocity; mo_grv, the delay */
{
    uint32_t g = (uint32_t)song.g[G_GROOVE], k = trk_index(t) % NTRK, b;
    mo_grv = 0;
    if (!g || g > GRV_N || !song.playing || seq_clocked(t)) return vel;
    b = grv_byte(g, seq_run_step[k]);
    mo_grv = beat_samples() * (b >> 4) / 20u * (seq_div_samples((uint32_t)t->p[P_SDIV]) * 256u / seq_beat_samples()) >> 8;
                                                        /* (5 % of a step: a beat's, x the step's beats, Q8) */
    vel = vel * (40u + 5u * (b & 15u)) / 100u;
    return vel < 1u ? 1u : vel > 127u ? 127u : vel;
}
/* GLO + D5 / E5 held (ui_layer.c layer_keys): ROLL, OXI's beat repeat. The selected track's last step (its notes, up to
 * 4, from one block) goes out again every 1/16 (D5) or 1/32 (E5), each half that long, from the press until let go;
 * the track's own sequenced notes are held back meanwhile, so it plays on underneath and comes back in place */
static struct { uint8_t note[4], vel[4], n; uint32_t at; } mo_last;   /* the selected track's last step */
static struct { uint8_t trk, rate, n, sent, note[4], vel[4]; uint32_t t; } mo_roll;
static void mo_roll_send(uint32_t on)
{
    const track_t *t = &trk[mo_roll.trk % NTRK];
    for (uint32_t i = 0; i < mo_roll.n; i++) midi_out_note(t, mo_roll.note[i], on ? mo_roll.vel[i] : 0u);
    mo_roll.sent = (uint8_t)on;
}
static void mo_roll_set(uint32_t rate)                  /* 0 let go, 1 1/16, 2 1/32 */
{
    if (rate == mo_roll.rate) return;
    if (!rate) {
        if (mo_roll.sent) mo_roll_send(0);
        mo_roll.rate = 0;
        return;
    }
    if (!mo_roll.rate) {                                /* (pressed: the last step, now) */
        mo_roll.trk = (uint8_t)(song.sel % NTRK);
        mo_roll.n = mo_last.n;
        memcpy(mo_roll.note, mo_last.note, sizeof mo_roll.note);
        memcpy(mo_roll.vel, mo_last.vel, sizeof mo_roll.vel);
        mo_roll.t = 0xFFFFFFFFu;
    }
    mo_roll.rate = (uint8_t)rate;
}
static void mo_roll_tick(uint32_t n)
{
    uint32_t per = beat_samples() >> (mo_roll.rate + 1u);
    if (!mo_roll.rate || !mo_roll.n || !per) return;
    mo_roll.t = mo_roll.t == 0xFFFFFFFFu ? per : mo_roll.t + n;
    if (mo_roll.sent && mo_roll.t >= per / 2u) mo_roll_send(0);
    if (mo_roll.t >= per) {
        mo_roll.t %= per;
        mo_roll_send(1);
    }
}
#endif

#if TESS_OXI && !TESSERA_MIDI_ONLY
/* Cosmati's and the Daisy's SWELL, GROOVE and ROLL (Tessera MIDI's, above, on its MIDI OUT): in voice.c trk_note_on,
 * so the track's own voices and an EXT track's MIDI both follow. ROLL: GLO + F5 / G5 held (ui_layer.c), the selected
 * track's last step again every 1/16 / 1/32, each half that long; the track's own notes held back meanwhile */
static struct { uint8_t note[4], vel[4], n; uint32_t at; } oxi_last;   /* the selected track's last step */
static struct { uint8_t trk, rate, n, sent, note[4], vel[4]; uint32_t t; } oxi_roll;
static uint8_t oxi_rolling;                            /* 1: ROLL's own notes going out (oxi_note_on lets them by) */
static void trk_note_off(track_t *t, uint32_t note);
static int oxi_note_on(track_t *t, uint32_t note, uint32_t *vel)   /* 0: held back (ROLL) */
{
    uint32_t k = trk_index(t) % NTRK, v = *vel, b;
    if (oxi_rolling || !v) return 1;
    if (seq_sub_swell >> k & 1u)                       /* (SWELL: a ratchet's first hit, seq_sub.c) */
        v = v * 30u / 100u ? v * 30u / 100u : 1u;
    if (midi_out_seq && (b = oxi_groove_byte(t)) != 0u) {   /* (GROOVE: the sequencer's notes; keys as played) */
        v = v * (40u + 5u * (b & 15u)) / 100u;
        v = v < 1u ? 1u : v > 127u ? 127u : v;
    }
    if (k == song.sel % NTRK) {
        if (oxi_roll.rate && oxi_roll.trk == k) return 0;
        if (oxi_last.at != mfx_now) oxi_last.n = 0, oxi_last.at = mfx_now;
        if (oxi_last.n < 4u) oxi_last.note[oxi_last.n] = (uint8_t)note, oxi_last.vel[oxi_last.n++] = (uint8_t)(v > 127u ? 127u : v);
    }
    *vel = v;
    return 1;
}
static void oxi_roll_send(uint32_t on)
{
    track_t *t = &trk[oxi_roll.trk % NTRK];
    uint8_t was = midi_out_seq;
    oxi_rolling = 1;
    midi_out_seq = 1;                                   /* (as the sequencer's: MIDI OUT ALL sends them too) */
    for (uint32_t i = 0; i < oxi_roll.n; i++) {
        if (on) trk_note_on(t, oxi_roll.note[i], oxi_roll.vel[i]);
        else trk_note_off(t, oxi_roll.note[i]);
    }
    oxi_rolling = 0;
    midi_out_seq = was;
    oxi_roll.sent = (uint8_t)on;
}
static void oxi_roll_set(uint32_t rate)                 /* 0 let go, 1 1/16, 2 1/32 (ui_layer.c) */
{
    if (rate == oxi_roll.rate) return;
    if (!rate) {
        if (oxi_roll.sent) oxi_roll_send(0);
        oxi_roll.rate = 0;
        return;
    }
    if (!oxi_roll.rate) {                               /* (pressed: the last step, now) */
        oxi_roll.trk = (uint8_t)(song.sel % NTRK);
        oxi_roll.n = oxi_last.n;
        memcpy(oxi_roll.note, oxi_last.note, sizeof oxi_roll.note);
        memcpy(oxi_roll.vel, oxi_last.vel, sizeof oxi_roll.vel);
        oxi_roll.t = 0xFFFFFFFFu;
    }
    oxi_roll.rate = (uint8_t)rate;
}
static void oxi_roll_tick(uint32_t n)                   /* mfx_tick, each block */
{
    uint32_t per = beat_samples() >> (oxi_roll.rate + 1u);
    if (!oxi_roll.rate || !oxi_roll.n || !per) return;
    oxi_roll.t = oxi_roll.t == 0xFFFFFFFFu ? per : oxi_roll.t + n;
    if (oxi_roll.sent && oxi_roll.t >= per / 2u) oxi_roll_send(0);
    if (oxi_roll.t >= per) {
        oxi_roll.t %= per;
        oxi_roll_send(1);
    }
}
#endif

/* voice.c trk_note_on / trk_note_off: the sequencer's notes (ALL) */
static void midi_out_on(const track_t *t, uint32_t note, uint32_t vel)
{
#if TESSERA_MIDI_ONLY
    if (seq_sub_swell >> (trk_index(t) % NTRK) & 1u)   /* (SWELL: a ratchet's first hit, seq_sub.c) */
        vel = vel * 30u / 100u ? vel * 30u / 100u : 1u;
    if (trk_index(t) % NTRK == song.sel % NTRK && vel) {   /* (ROLL: the selected track's last step kept; rolling, its
                                                         * own notes held back) */
        if (mo_roll.rate && mo_roll.trk == song.sel % NTRK) return;
        if (mo_last.at != mfx_now) mo_last.n = 0, mo_last.at = mfx_now;
        if (mo_last.n < 4u) mo_last.note[mo_last.n] = (uint8_t)note, mo_last.vel[mo_last.n++] = (uint8_t)(vel > 127u ? 127u : vel);
    }
    if (midi_out_seq && settings_midi_out == MIDI_OUT_ALL && vel && !t->p[P_MUTE]) {
        midi_out_note(t, note, mo_groove(t, vel));
        mo_grv = 0;
    }
#else
    if (midi_out_seq && settings_midi_out == MIDI_OUT_ALL && vel && !t->p[P_MUTE])
        midi_out_note(t, note, vel);
#endif
}

static void midi_out_off(const track_t *t, uint32_t note)
{
    midi_out_note(t, note, 0);
}

/* seq.c key_on / key_off: the keys' notes (KEYS and ALL; with ALL and the ARP on, the ARP's notes go out instead) */
static void midi_out_key(const track_t *t, uint32_t note, uint32_t vel)
{
#if TESS_MIDI_FX
    if (vel && (uint32_t)(t - trk) < TESSERA_TRACKS) midi_out_role((uint32_t)(t - trk), note, 0);   /* (a key: not VEL AT GEN's) */
#endif
    if (!vel)
        midi_out_note(t, note, 0);
    else if (settings_midi_out == MIDI_OUT_KEYS || (settings_midi_out == MIDI_OUT_ALL && !t->p[P_AMODE]))
        midi_out_note(t, note, vel);
}

static int midi_out_clock_on(void) { return settings_clock_out && !midi_clock.mode; }

#if TESSERA_MIDI_ONLY
static void cord_mix_resend(void);                      /* cord.c: MIXER LEVEL / PAN out again (CC 7 / 10) */
#define MO_RT_OUT(s) mo_rt(s)                           /* (NUDGE: the clock as late as mo_delay) */

/* CLOCK NOTES (TIMING, core.h P_MCLKN): a track also sends the clock as notes on its channel, for a MIDI-to-CV
 * module's gates: C2 (36) each 1/4, 1/8, 1/16, 1/32 or each clock pulse (PPQN), as long as half the time to the
 * next; C#2 held from PLAY to STOP (RUN); D2 for 10 ms at PLAY (RESET), then RUN, then the first clock. They count
 * from PLAY, the internal clock's or an external one's, so a track set while playing keeps the beat; TRANSPOSE moves
 * all three, NUDGE times them as the track's notes, MUTE stops the clock (RUN stays); MIDI OUT or the channel OFF:
 * none (RUN ends) */
static uint32_t mo_ckpos;                               /* the units since PLAY, within a beat */
static uint8_t mo_ckrun, mo_ckfirst, mo_ckch[NTRK], mo_ckn[NTRK];   /* bit k: track k's RUN held, on mo_ckch as mo_ckn;
                                                         * mo_ckfirst: PLAY's block (RESET, a clock on every track) */
static void mo_ck_run_off(uint32_t k)
{
    if (!(mo_ckrun >> k & 1u)) return;
    mo_ckrun &= (uint8_t)~(1u << k);
    midi_out_send(mo_ckch[k], mo_ckn[k], 0);
}
static void mo_clock_notes(uint32_t n, uint32_t beat)   /* (midi_out_clock: n units of a beat's) */
{
    uint32_t k, at = mo_ckpos;
    mo_ckpos = (at + n) % beat;
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        uint32_t m = (uint32_t)t->p[P_MCLKN], ch = midi_out_channel(t), lead = mo_lead(k), unit, len, c, i;
        int32_t c0 = 36 + (k < TESSERA_TRACKS ? tessera.midi_tr[k] : 0);
        if (!m || m >= TMC_N || settings_midi_out == MIDI_OUT_OFF || ch == MIDI_OUT_NONE || c0 < 0 || c0 > 125) {
            mo_ck_run_off(k);
            continue;
        }
        c = (uint32_t)c0;
        if (mo_ckrun >> k & 1u && (mo_ckch[k] != ch || mo_ckn[k] != c + 1u)) mo_ck_run_off(k);   /* (moved: the old
                                                         * RUN ends, the new one starts) */
        unit = beat / (m == TMC_PPQN ? midi_ppqn() : 1u << (m - 1u));
        len = beat_samples() / (beat / unit) / 2u;
        if (mo_ckfirst) {
            mfx_put(k, ch, c + 2u, 100, lead);
            mfx_put(k, ch, c + 2u, 0, lead + mfx_ms(10u));
        }
        if (!(mo_ckrun >> k & 1u)) {
            mfx_put(k, ch, c + 1u, 100, lead);
            mo_ckrun |= (uint8_t)(1u << k);
            mo_ckch[k] = (uint8_t)ch; mo_ckn[k] = (uint8_t)(c + 1u);
        }
        i = (at + n) / unit - at / unit + mo_ckfirst;   /* (the clocks this block: one each unit passed, PLAY's) */
        if (!t->p[P_MUTE])
            while (i--) {
                mfx_put(k, ch, c, 100, lead);
                mfx_put(k, ch, c, 0, lead + len);
            }
    }
    mo_ckfirst = 0;
}
#else
#define MO_RT_OUT(s) midi_out_event(0x0Fu | (uint32_t)(s) << 8)
#endif
#if TESSERA_MIDI_ONLY
static uint32_t ac_pos;                                 /* AUDIO CLK (below): the units since PLAY within a beat */
static uint8_t ac_first;                                /* (PLAY's block: the first pulse, the reset) */
#endif
#if TESS_MAP
static uint8_t mo_from;                                 /* GLO > MAP's play from a phrase: PLAY is this many x 4 bars in
                                                         * (seq.c, around seq_start): Song Position there, CONTINUE */
#endif
static void midi_out_start(void)
{
#if TESSERA_MIDI_ONLY
    cord_mix_resend();
    mo_delay = mo_delay_now();                          /* (NUDGE's wait, kept to STOP) */
    mo_ckpos = 0; mo_ckfirst = 1;
    ac_pos = 0; ac_first = 1;                           /* (AUDIO CLK: the first pulse and the reset) */
    crow_start();
#endif
    midi_out_clk = ~0u;
    midi_out_clk_live = (uint8_t)midi_out_clock_on();
#if TESSERA_MIDI_ONLY
    if (midi_out_clk_live)
        mfx_put(NTRK, MO_RT, 0x72u, mo_from, mo_delay);   /* Song Position: the top, or where MAP plays from */
#endif
    if (midi_out_clk_live)
#if TESS_MAP
        MO_RT_OUT(mo_from ? 0xFBu : 0xFAu);
#else
        MO_RT_OUT(0xFAu);
#endif
}

static void midi_out_stop(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        midi_out_flush(k);
#if TESSERA_MIDI_ONLY
    midi_out_all_notes_off();
    for (k = 0; k < NTRK; k++)
        mo_ck_run_off(k);
    crow_stop();                                        /* (crow's gates low) */
    memset(chord_out, 0, sizeof chord_out);            /* (the chords are over: BASS CH routes no note of them) */
#endif
    if (midi_out_clk_live)
        MO_RT_OUT(0xFCu);
    midi_out_clk_live = 0;
}

#if TESSERA_MIDI_ONLY
/* MIDI PANIC (STOP held on, GLO + PLAY while stopped: ui_input.c, ui_layer.c): every track lets go of its notes (their
 * offs, the MIDI FX queue's), then All Notes Off, All Sound Off and Reset All Controllers (CC 123, 120, 121) on all
 * 16 channels, for notes and pedals this firmware never sent too (MIDI IN thru, another sequencer); owed as the offs
 * are, so a slow device gets them all. MIXER LEVEL / PAN (CC 7 / 10, which 121 leaves) go out again */
static void midi_out_panic(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        trk_all_off(&trk[k]);
    mo_used = 0;
    mo_owed_cc[0] = mo_owed_cc[1] = mo_owed_cc[2] = 0xFFFFu;   /* (121 centres the bends too) */
    mo_owed_drain();
    cord_mix_resend();
    crow_stop();
}

/* MONITOR (GLO > MONITOR, ui_mono.c mo_pic_mon): while the page is open, the last MON_N events in (as they came, before
 * anything plays them: seq.c, with their input) and out (as queued: usb.c midi_out_event, with their devices), the
 * clock's pulses left out (START, STOP and the rest shown). Leaving the page and coming back starts afresh */
#define MON_N 6u
static struct { uint32_t seen, pkt[MON_N]; uint8_t from[MON_N], w; } mon;   /* from: 0 out, 1 USB, 2 TRS, 3..6 DEV 1..4 */
static int mon_on(void) { return mon.seen && fm1_ms - mon.seen < 600u; }
static void mon_add(uint32_t pkt, uint32_t from)
{
    if (!mon_on() || (pkt >> 8 & 0xFFu) == 0xF8u) return;
    mon.pkt[mon.w % MON_N] = pkt;
    mon.from[mon.w++ % MON_N] = (uint8_t)from;
}
static void mon_out(uint32_t pkt) { mon_add(pkt, 0); }   /* (usb.c midi_out_event) */

/* LOOPBACK (FX > LOOPBACK, ui_mono.c mo_pic_loop): with the FM-1's MIDI out cabled into its MIDI in, the timing of
 * what comes back. While the page is open, each note on and clock pulse sent is timed as the block that made it was
 * played (usb.c midi_out_event); each one back (seq.c, as it came in: the TRS or USB poll's time) is matched to it,
 * the oldest of its kind, and everything that comes in is taken here (nothing plays or records it). LATENCY: from
 * the block to its return, the average and the spread (the latest less the earliest); PULSES: the spread of the
 * clock pulses' intervals as they came back, against a pulse at the tempo (the block's steps are in it). Leaving the
 * page and coming back starts again */
#define LB_N 8u
static struct {
    uint32_t seen;                                      /* fm1_ms the page was last drawn */
    uint32_t note_t[LB_N], clk_t[LB_N], last;           /* when each went out; the last pulse back */
    uint16_t note_k[LB_N];                              /* the note's status x 128 + note (0: matched) */
    uint8_t note_w, clk_w, clk_r, live;
    uint32_t n[3], sum[3], lo[3], hi[3];                /* notes, clock pulses, the pulses' intervals: ticks */
} lb;
static int lb_on(void) { return lb.seen && fm1_ms - lb.seen < 600u; }   /* (0: never drawn) */
static void lb_add(uint32_t i, uint32_t v)
{
    if (v > 500u * MIDI_TICKS_PER_MS) return;           /* (half a second: not this one's) */
    if (!lb.n[i] || v < lb.lo[i]) lb.lo[i] = v;
    if (!lb.n[i] || v > lb.hi[i]) lb.hi[i] = v;
    lb.n[i]++;
    lb.sum[i] += v;
}
static void lb_sent(uint32_t pkt)                       /* (usb.c midi_out_event) */
{
    uint32_t s = pkt >> 8 & 0xFFu;
    if (!lb_on()) { lb.live = 0; return; }
    if (!lb.live) { memset(&lb.note_t, 0, sizeof lb - sizeof lb.seen); lb.live = 1; }
    if ((s & 0xF0u) == 0x90u && pkt >> 24) {
        lb.note_t[lb.note_w % LB_N] = MIDI_TIME_NOW();
        lb.note_k[lb.note_w++ % LB_N] = (uint16_t)(s << 7 | (pkt >> 16 & 0x7Fu));
    } else if (s == 0xF8u) {
        if ((uint8_t)(lb.clk_w - lb.clk_r) >= LB_N) lb.clk_r++;   /* (none back: the oldest goes) */
        lb.clk_t[lb.clk_w++ % LB_N] = MIDI_TIME_NOW();
    }
}
static int lb_rx(uint32_t pkt, uint32_t time)           /* (seq.c, each event in) 1: the page's, taken */
{
    uint32_t s = pkt >> 8 & 0xFFu, k = s << 7 | (pkt >> 16 & 0x7Fu);
    uint8_t i;
    if (!lb_on() || !lb.live) return 0;
    if ((s & 0xF0u) == 0x90u && pkt >> 24)
        for (i = (uint8_t)(lb.note_w - LB_N); i != lb.note_w; i++)   /* (the oldest first) */
            if (lb.note_k[i % LB_N] == k) {
                lb.note_k[i % LB_N] = 0;
                lb_add(0, time - lb.note_t[i % LB_N]);
                break;
            }
    if (s == 0xF8u) {
        if (lb.clk_r != lb.clk_w) lb_add(1, time - lb.clk_t[lb.clk_r++ % LB_N]);
        if (lb.last) lb_add(2, time - lb.last);
        lb.last = time;
    }
    return 1;
}
/* the page's rows (ui_mono.c mo_pic_loop, ui_speak.c): five figures; then what to do while none came back */
static const char *const LB_ROW[7] = {"NOTE LATENCY", "NOTE SPREAD", "CLOCK LATENCY", "CLOCK SPREAD", "PULSE SPREAD",
                                      "PATCH OUT TO IN", "THEN PLAY"};
static int lb_val(uint32_t r, char *b, uint32_t size)   /* row r's figure, "4.2 MS" (tenths of a ms); 0: none, "--" */
{
    uint32_t i = r < 4u ? r / 2u : 2u, v;
    if (!lb.n[i]) { str_cpy(b, "--", size); return 0; }
    v = (r == 0u || r == 2u ? lb.sum[i] / lb.n[i] : lb.hi[i] - lb.lo[i]) * 10u / MIDI_TICKS_PER_MS;
    fmt_int(b, (int32_t)(v / 10u));
    str_cpy(b + str_len(b), ".", 2);
    fmt_int(b + str_len(b), (int32_t)(v % 10u));
    str_cpy(b + str_len(b), " MS", 4);
    return 1;
}
#endif

#if TESSERA_MIDI_ONLY
/* MIDI SETUP > AUDIO CLK (a test, Theo 2026-12-04): clock pulses on the headphone jack's left, a reset on PLAY (or the
 * clock again) on its right, for gear that takes a pulse: a Volca's or a Pocket Operator's SYNC IN, a modular's clock
 * input. The FM-1's output is AC-coupled and line level, so not every input sees it. Not saved: OFF at power on.
 * ac_clock counts the pulses as MIDI CLOCK counts its own (seq_advance), each placed at its sample in the block;
 * ac_render writes them into the silent output (mix.c) */
enum { AC_OFF, AC_Q, AC_PO, AC_16, AC_24, AC_N };       /* pulses a beat: 1/4, PO / VOLCA (2), 1/16 (4), 24 PPQN */
enum { AC_R_RESET, AC_R_CLOCK, AC_R_OFF, AC_R_N };      /* the right: a reset on PLAY, the clock too, nothing */
#define AC_EV 16u
static uint8_t ac_rate, ac_right, ac_width = 5, ac_inv; /* (WIDTH: ms, 1..20; INV: the pulses negative) */
static uint32_t ac_blk = HALF_FRAMES;                   /* the block's samples */
static uint8_t ac_evn, ac_evc[AC_EV];                   /* this block's pulses: their channels (1 L, 2 R) */
static uint16_t ac_ev[AC_EV];                           /* (their sample in the block) */
static uint32_t ac_left[2];                             /* each channel's pulse, samples still to go */
static const char *const AC_N_RATE[AC_N] = {"OFF", "1/4", "PO", "1/16", "24"};
static const char *const AC_N_RIGHT[AC_R_N] = {"RESET", "CLOCK", "OFF"};
static void ac_event(uint32_t at, uint32_t n, uint32_t ch)   /* a pulse at unit at of the n this advance has */
{
    uint32_t o = n ? (uint32_t)((uint64_t)at * ac_blk / n) : 0u;
    if (ac_evn >= AC_EV) return;
    ac_ev[ac_evn] = (uint16_t)(o < ac_blk ? o : ac_blk - 1u);
    ac_evc[ac_evn++] = (uint8_t)ch;
}
static void ac_clock(uint32_t n, uint32_t beat)
{
    static const uint8_t PPB[AC_N] = {0, 1, 2, 4, 24};
    uint32_t at = ac_pos, unit, k, both = ac_right == AC_R_CLOCK ? 3u : 1u;
    ac_pos = (at + n) % beat;
    if (!ac_rate || ac_rate >= AC_N) { ac_first = 0; return; }
    unit = beat / PPB[ac_rate];
    if (!unit) unit = 1;
    if (ac_first) ac_event(0, n, both | (ac_right == AC_R_RESET ? 2u : 0u));   /* (PLAY: the first pulse, the reset) */
    for (k = (at / unit + 1u) * unit; k <= at + n; k += unit)
        ac_event(k - at, n, both);
    ac_first = 0;
}
static const char *ac_value(uint32_t k, char *b)        /* AUDIO CLK's KNOB k (b: 8 bytes) */
{
    if (k == 0u) return AC_N_RATE[ac_rate % AC_N];
    if (k == 1u) return AC_N_RIGHT[ac_right % AC_R_N];
    if (k == 3u) return ac_inv ? "ON" : "OFF";
    fmt_int(b, ac_width);
    str_cpy(b + str_len(b), "MS", 3);
    return b;
}
static void ac_knob(uint32_t k, int32_t s)
{
    int32_t d = s > 0 ? 1 : -1;
    if (!s) return;
    if (k == 0u) ac_rate = (uint8_t)clamp((int32_t)ac_rate + d, 0, AC_N - 1);
    else if (k == 1u) ac_right = (uint8_t)clamp((int32_t)ac_right + d, 0, AC_R_N - 1);
    else if (k == 2u) ac_width = (uint8_t)clamp((int32_t)ac_width + s, 1, 20);
    else ac_inv = s > 0;
}
static void ac_render(int32_t *out, uint32_t n)
{
    const uint32_t w = (uint32_t)ac_width * (FS / 1000u);
    const int32_t v = ac_inv ? -32767 : 32767;
    uint32_t i, e;
    if (ac_evn || ac_left[0] || ac_left[1])
        for (i = 0; i < n; i++) {
            for (e = 0; e < ac_evn; e++)
                if (ac_ev[e] == i) {
                    if (ac_evc[e] & 1u) ac_left[0] = w;
                    if (ac_evc[e] & 2u) ac_left[1] = w;
                }
            if (ac_left[0]) out[2u * i] = v, ac_left[0]--;
            if (ac_left[1]) out[2u * i + 1u] = v, ac_left[1]--;
        }
    ac_evn = 0;
    ac_blk = n;
}
#endif
/* seq_advance: n samples played (beat: a beat's); the first pulse on START's block, then every 1/PPQN beat.
 * CLOCK OUT turned off while playing sends STOP; turned on, it waits for the next START */
static void midi_out_clock(uint32_t n, uint32_t beat)
{
#if TESSERA_MIDI_ONLY
    if (song.playing && beat) {
        mo_clock_notes(n, beat);
        crow_clock(n, beat);                            /* (crow's CLOCK and RESET outputs) */
        ac_clock(n, beat);                              /* (AUDIO CLK: the headphone jack's pulses) */
    }
#endif
    if (!midi_out_clk_live || !song.playing || !beat)
        return;
    if (!midi_out_clock_on()) {
        MO_RT_OUT(0xFCu);
        midi_out_clk_live = 0;
        return;
    }
    if (midi_out_clk == ~0u) {
        MO_RT_OUT(0xF8u);
        midi_out_clk = 0;
    }
    for (midi_out_clk += n * midi_ppqn(); midi_out_clk >= beat; midi_out_clk -= beat)
        MO_RT_OUT(0xF8u);
}
