/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* crow (Tessera MIDI): the FM-1, as the USB host, drives a monome crow, a eurorack module that takes Lua over its USB
 * serial port (usb_host.c's CDC slot), and reads its two inputs. Its protocol is crow's own (monome/crow, GPL-3.0:
 * lib/caw.c, lua/output.lua, lua/input.lua): short Lua lines, each ending in a newline, a USB packet of whole lines
 * run as one chunk; crow says ^^stream(n,v) and ^^change(n,s) back. No crow code or tables are used here.
 *
 * FX > CROW (tessera.crow, the project's; saved in TSP_CROW): each of the four outputs OFF, or
 *   PITCH  the track's latest note at 1 V an octave, REF NOTE 0 V, its TRANSPOSE (and the track's) added; SLEW glides
 *   GATE   5 V while a note of the track sounds          TRIG  a 10 ms pulse of 5 V at each of its notes
 *   ENV    the track's envelope (as ENV CC)              LFO   its LFO with its FADE (as LFO CC)
 *   MOD    a mod's value (1..32, as the mod moves its destination: a CC mod's too)
 *   CLOCK  a pulse each 1/4 .. 1/32 or PPQN pulse from PLAY (as CLOCK NOTES)     RESET  a pulse at PLAY
 * ENV, LFO and MOD in RANGE: AUTO (0..5 V one way, -5..5 V two-way), -5..5, 0..10, 0..5 V; sent at most every 12
 * blocks (~9 ms) when changed, crow's slew at least that long so it is smooth. PITCH, GATE and TRIG go out the
 * track's NUDGE late, as its MIDI notes (midi_out.c mo_lead); CLOCK and RESET as the clock out (mo_delay); ENV, LFO
 * and MOD as they are now (not nudged).
 * FX > CROW IN: each input OFF, STREAM (a value 50 times a second: the mod source CROW 1 / 2, -5..5 V as -1..1), GATE
 * (its level, both edges: the source 1 while above 1 V; into a track's CLOCK mod it steps the track) or CLOCK (each
 * rising edge a MIDI clock pulse from crow's device: MENU's clock in follows it at its PPQN; 4 for sixteenths).
 *
 * Nothing at all goes to crow while every output and input is OFF (crow plugged in or not): the project plays as
 * before. The first one set (or crow plugged in with one set) sends crow.reset() first, which stops crow's own script
 * (First.lua plays its own tune on all four outputs). crow's other commands (^^ and the rest) are never sent.
 * STOP and MIDI PANIC set every GATE and TRIG output low (owed, never dropped, when the queue is full).
 *
 * Contexts: crow_tick each audio block (tm_mod_tick) makes the lines; crow_note (tm_gate), crow_clock, crow_start come
 * from the same block; crow_stop / crow_panic only set flags. TIMER5 (usb_host.c) takes the lines (crow_take) and
 * hands crow's text in (crow_in). The text queue has one writer and one reader */
#if !(MELODEE_USB_HOST && UH_CDC)
static uint8_t uh_crow;                                 /* (no USB host here: the tests set it) */
#endif
#define CR_Q 256u                                       /* the text queue, bytes (a power of two) */
#define CR_EV 8u                                        /* each output's events waiting for their NUDGE */
#define CR_EVERY 12u                                    /* blocks between two values of ENV, LFO, MOD (~9 ms) */
#define CR_NONE (-32768)
static char cr_q[CR_Q] TM_POOL;
static volatile uint32_t cr_qw, cr_qr;
typedef struct { uint32_t due; int16_t mv; uint8_t trig; } cr_ev_t;   /* mv: the volts to send (mV); trig: fire it */
static struct {
    cr_ev_t ev[TESS_CR_OUTS][CR_EV];
    uint8_t nev[TESS_CR_OUTS];
    int16_t sent[TESS_CR_OUTS];                         /* the mV sent last (CR_NONE: none) */
    uint16_t at[TESS_CR_OUTS];                          /* the block it went (ENV, LFO, MOD) */
    uint8_t trig[TESS_CR_OUTS];                         /* a pulse owed */
    tess_crow_t was;                                    /* the settings crow has (the lines sent for them) */
    uint8_t live;                                       /* reset sent: crow is ours */
    volatile uint8_t stop;                              /* STOP / PANIC: the gates low (crow_tick) */
    uint8_t low;                                        /* the outputs owed a 0 V (bit n) */
    uint8_t first;                                      /* PLAY's block: RESET, the first clock */
    uint32_t ckpos;                                     /* CLOCK: the units since PLAY, within a beat */
    uint16_t blk;
    volatile int16_t in_mv[2];                          /* crow's inputs: STREAM's value, mV */
    volatile uint8_t in_hi[2];                          /* GATE's level */
    char ln[40];                                        /* crow's line coming in */
    uint8_t lnn;
} cr TM_POOL;

/* ------------------------------------------------ the text queue --- */
static int crow_wants(void) { return cr_qw != cr_qr; }
static uint32_t cr_room(void) { return CR_Q - (cr_qw - cr_qr); }
static void cr_put(const char *s, uint32_t n)           /* a whole line (with its newline): the caller checked room */
{
    for (uint32_t i = 0; i < n; i++) cr_q[(cr_qw + i) % CR_Q] = s[i];
    RING_PUBLISH();
    cr_qw += n;
}
/* TIMER5: as many whole lines as fit in max bytes into b (a packet ending in a newline: crow runs it). A line longer
 * than max (never made) goes in pieces, crow putting them together */
static uint32_t crow_take(uint8_t *b, uint32_t max)
{
    uint32_t n = 0, r = cr_qr, w = cr_qw, i, k;
    RING_PUBLISH();
    while (r != w) {
        for (k = 0; r + k != w && cr_q[(r + k) % CR_Q] != '\n'; k++) {}
        if (r + k == w) break;                          /* (half a line: never, the writer puts whole ones) */
        k++;
        if (n + k > max) {
            if (n) break;
            k = max;
        }
        for (i = 0; i < k; i++) b[n + i] = (uint8_t)cr_q[(r + i) % CR_Q];
        n += k;
        r += k;
    }
    cr_qr = r;
    return n;
}

/* ------------------------------------------------------ the lines --- */
static char *cr_s(char *d, const char *s) { while (*s) *d++ = *s++; return d; }
static char *cr_u(char *d, uint32_t v)                  /* v in decimal */
{
    char t[10];
    uint32_t n = 0;
    do t[n++] = (char)('0' + v % 10u); while (v /= 10u);
    while (n) *d++ = t[--n];
    return d;
}
static char *cr_volts(char *d, int32_t mv)              /* mV as volts: "-1.25", "5", "0.083" */
{
    uint32_t a;
    if (mv < 0) *d++ = '-', mv = -mv;
    a = (uint32_t)mv;
    d = cr_u(d, a / 1000u);
    if (a % 1000u) {
        *d++ = '.';
        *d++ = (char)('0' + a / 100u % 10u);
        if (a % 100u) *d++ = (char)('0' + a / 10u % 10u);
        if (a % 10u) *d++ = (char)('0' + a % 10u);
    }
    return d;
}
static char *cr_out(char *d, uint32_t o) { d = cr_s(d, "output["); *d++ = (char)('1' + o); return cr_s(d, "]"); }
static int cr_line(char *b, char *e)                    /* b..e and its newline into the queue: 0 no room (later) */
{
    *e++ = '\n';
    if (cr_room() < (uint32_t)(e - b)) return 0;
    cr_put(b, (uint32_t)(e - b));
    return 1;
}
static int cr_send_volts(uint32_t o, int32_t mv)
{
    char b[32];
    return cr_line(b, cr_volts(cr_s(cr_out(b, o), ".volts="), mv));
}

/* ------------------------------------------------------ the values --- */
static const tess_crout_t *cr_o(uint32_t o) { return &tessera.crow.o[o % TESS_CR_OUTS]; }
static uint32_t cr_tr(const tess_crout_t *c) { return c->src % NTRK; }   /* (PITCH .. LFO: the track) */
static int cr_two_way(const tess_crout_t *c)
{
    if (c->mode == CR_LFO) return 1;
    if (c->mode == CR_MOD) { const cord_t *k = cord_get(c->src % CORD_MAX); return k && k->src && cord_bip(k); }
    return 0;
}
/* a value v (Q15: -1..1 two-way, 0..1 one way) in the output's RANGE, mV */
static int32_t cr_ranged(const tess_crout_t *c, int32_t v)
{
    uint32_t r = c->range;
    if (r == CR_R_AUTO) r = cr_two_way(c) ? CR_R_BI5 : CR_R_UNI5;
    if (r == CR_R_BI5) return cr_two_way(c) ? v * 5000 / 32767 : v * 10000 / 32767 - 5000;
    if (cr_two_way(c)) v = (v + 32767) / 2;             /* (two-way into a one-way range: its middle the centre) */
    return v * (r == CR_R_UNI10 ? 10000 : 5000) / 32767;
}
static int32_t cr_cont(const tess_crout_t *c)           /* ENV, LFO, MOD now, mV */
{
    const track_t *t = &trk[cr_tr(c)];
    if (c->mode == CR_ENV) return cr_ranged(c, clamp(t->m_env, 0, 32767));
    if (c->mode == CR_LFO) return cr_ranged(c, clamp(mulq15(t->lfo_val, t->lfo_fade), -32767, 32767));
    const cord_t *k = cord_get(c->src % CORD_MAX);
    return k ? cr_ranged(c, clamp(cord_share(k), -32767, 32767)) : 0;
}
static uint32_t cr_slew_ms(const tess_crout_t *c)       /* crow's slew for the output, ms */
{
    uint32_t ms = c->slew ? time_ms_x10((uint32_t)clamp(c->slew, 1, 100)) / 10u : 0u;
    if (c->mode == CR_GATE || c->mode == CR_TRIG || c->mode == CR_CLOCK || c->mode == CR_RESET) return 0;
    if (c->mode >= CR_ENV && ms < CR_EVERY * 1000u * CTL / FS + 1u) ms = CR_EVERY * 1000u * CTL / FS + 1u;
    return ms;
}

/* an event for output o, due `late` samples on: the last one waiting at the same time is replaced (the newest value
 * wins); full, the last is replaced (a gate's edges are minutes apart from that) */
static void cr_ev(uint32_t o, int32_t mv, uint32_t trig, uint32_t late)
{
    uint32_t due = mfx_now + late, n = cr.nev[o];
    cr_ev_t *e = &cr.ev[o][n ? n - 1u : 0u];
    if (n < CR_EV && !(n && e->trig == trig && e->due == due)) e = &cr.ev[o][cr.nev[o]++];
    *e =(cr_ev_t){due, (int16_t)clamp(mv, -5000, 10000), (uint8_t)trig};
}

/* tm_gate: track k's note (past 127, on 0: all off), held: whether a note of it still sounds */
static void crow_note(uint32_t k, uint32_t note, uint32_t on, uint32_t held)
{
    uint32_t o, late;
    if (!cr.live) return;
    late = mo_lead(k);
    for (o = 0; o < TESS_CR_OUTS; o++) {
        const tess_crout_t *c = cr_o(o);
        if (cr_tr(c) != k % NTRK) continue;
        if (c->mode == CR_PITCH && on && note < 128u) {
            int32_t s = (int32_t)note + c->tr + (k < TESSERA_TRACKS ? tessera.midi_tr[k] : 0) - (60 + tessera.crow.ref);
            cr_ev(o, (s * 2000 + (s < 0 ? -12 : 12)) / 24, 0, late);   /* (1 V an octave, rounded to the mV) */
        } else if (c->mode == CR_GATE)
            cr_ev(o, on || held ? 5000 : 0, 0, late);
        else if (c->mode == CR_TRIG && on && note < 128u)
            cr_ev(o, 0, 1, late);
    }
}
static void crow_start(void) { cr.first = 1; cr.ckpos = 0; }   /* (midi_out_start: PLAY) */
static void crow_stop(void) { cr.stop = 1; }            /* (midi_out_stop, midi_out_panic: the gates low) */
/* midi_out_clock (playing): n units of a beat's (MIDI_BEAT_UNITS) */
static void crow_clock(uint32_t n, uint32_t beat)
{
    uint32_t o, at = cr.ckpos, i;
    cr.ckpos = (at + n) % beat;
    if (!cr.live) { cr.first = 0; return; }
    for (o = 0; o < TESS_CR_OUTS; o++) {
        const tess_crout_t *c = cr_o(o);
        if (c->mode == CR_RESET && cr.first) cr_ev(o, 0, 1, mo_delay);
        if (c->mode != CR_CLOCK) continue;
        uint32_t m = c->src % 5u, unit = beat / (m == 4u ? midi_ppqn() : 1u << m);
        i = (at + n) / unit - at / unit + cr.first;     /* (one each unit passed, and PLAY's) */
        if (i) cr_ev(o, 0, 1, mo_delay);
    }
    cr.first = 0;
}

static int cr_any(const tess_crow_t *s)
{
    for (uint32_t o = 0; o < TESS_CR_OUTS; o++) if (s->o[o].mode) return 1;
    return s->in[0] || s->in[1];
}
/* an output's or input's settings out (crow already reset): 0 no room yet */
static int cr_conf_out(uint32_t o)
{
    const tess_crout_t *c = cr_o(o);
    char b[40], *d;
    uint32_t ms;
    if (!c->mode) {
        if (!cr.was.o[o].mode) return 1;
        cr.low |= (uint8_t)(1u << o);                   /* (OFF: 0 V once, then nothing) */
        return 1;
    }
    if (cr_room() < 64u) return 0;
    ms = cr_slew_ms(c);
    d = cr_s(cr_out(b, o), ".slew=");
    d = cr_volts(d, (int32_t)ms);                       /* (ms as seconds: the same digits) */
    cr_line(b, d);
    if (c->mode == CR_TRIG || c->mode == CR_CLOCK || c->mode == CR_RESET)
        cr_line(b, cr_s(cr_out(b, o), ".action=pulse(0.01,5)"));
    if (c->mode == cr.was.o[o].mode) return 1;          /* (only its SLEW: the rest as it was) */
    cr.sent[o] = CR_NONE;
    cr.nev[o] = 0;
    if (c->mode == CR_GATE || c->mode == CR_TRIG || c->mode == CR_CLOCK || c->mode == CR_RESET) cr.low |= (uint8_t)(1u << o);
    return 1;
}
static int cr_conf_in(uint32_t i)
{
    static const char *const MODE[CR_INS] = {"'none'", "'stream',0.02", "'change',1,0.1,'both'", "'change',1,0.1,'rising'"};
    char b[48], *d = cr_s(b, "input[");
    *d++ = (char)('1' + i);
    d = cr_s(cr_s(cr_s(d, "].mode("), MODE[tessera.crow.in[i] % CR_INS]), ")");
    cr.in_mv[i] = 0;
    cr.in_hi[i] = 0;
    return cr_line(b, d);
}

/* each audio block (tm_mod_tick): crow's settings when they changed, then each output's values due */
static void crow_tick(void)
{
    uint32_t o;
    const tess_crow_t *s = &tessera.crow;
    cr.blk++;
    if (!uh_crow) {                                     /* (no crow: when one comes, everything again) */
        cr.live = 0;
        cr.stop = 0;
        cr_qw = cr_qr;                                  /* (what waited is for no one) */
        return;
    }
    if (!cr.live) {
        if (!cr_any(s) || cr_room() < 16u) return;      /* (nothing set: nothing at all to crow) */
        { char b[16]; cr_line(b, cr_s(b, "crow.reset()")); }
        memset(&cr.was, 0, sizeof cr.was);
        memset(cr.nev, 0, sizeof cr.nev);
        cr.low = 0;
        cr.live = 1;
    }
    for (o = 0; o < TESS_CR_OUTS; o++)                  /* (an output's settings: what crow does with its lines) */
        if (s->o[o].mode == cr.was.o[o].mode && s->o[o].slew == cr.was.o[o].slew ? 1 : cr_conf_out(o))
            cr.was.o[o] = s->o[o];                      /* (FROM, RANGE, TRANSPOSE: in the values, no line) */
    for (o = 0; o < 2u; o++)
        if (s->in[o] != cr.was.in[o] && cr_conf_in(o)) cr.was.in[o] = s->in[o];
    if (cr.stop) {                                      /* STOP / PANIC: the gates low, what waits dropped */
        cr.stop = 0;
        for (o = 0; o < TESS_CR_OUTS; o++)
            if (s->o[o].mode == CR_GATE || s->o[o].mode == CR_TRIG || s->o[o].mode == CR_CLOCK || s->o[o].mode == CR_RESET) {
                cr.nev[o] = 0;
                cr.low |= (uint8_t)(1u << o);
            }
    }
    for (o = 0; o < TESS_CR_OUTS; o++) {
        const tess_crout_t *c = &s->o[o];
        uint32_t i, j, n = cr.nev[o];
        int32_t mv = CR_NONE;
        if (cr.low >> o & 1u) {                         /* (owed: before anything else) */
            if (!cr_send_volts(o, 0)) continue;
            cr.low &= (uint8_t)~(1u << o);
            cr.sent[o] = 0;
        }
        if (!c->mode) continue;
        for (i = j = 0; i < n; i++) {                   /* due: the newest value, a pulse */
            if ((int32_t)(mfx_now - cr.ev[o][i].due) < 0) { cr.ev[o][j++] = cr.ev[o][i]; continue; }
            if (cr.ev[o][i].trig) cr.trig[o] = 1;
            else mv = cr.ev[o][i].mv;
        }
        cr.nev[o] = (uint8_t)j;
        if (c->mode >= CR_ENV && c->mode <= CR_MOD) {
            if ((uint16_t)(cr.blk - cr.at[o]) < CR_EVERY) continue;
            mv = cr_cont(c);
            if (mv == cr.sent[o] || (cr.sent[o] != CR_NONE && mv - cr.sent[o] < 3 && cr.sent[o] - mv < 3)) continue;
            cr.at[o] = cr.blk;
        }
        if (mv != CR_NONE && mv != cr.sent[o]) {
            if (!cr_send_volts(o, mv)) {                /* (no room: a gate's edge waits, a value comes again) */
                if (c->mode == CR_PITCH || c->mode == CR_GATE) cr_ev(o, mv, 0, 0);
                continue;
            }
            cr.sent[o] = (int16_t)mv;
        }
        if (cr.trig[o]) {
            char b[16];
            if (cr_line(b, cr_s(cr_out(b, o), "()"))) cr.trig[o] = 0;
        }
    }
}
/* crow's two inputs as mod sources (cord.c CS_CROW1, CS_CROW2), Q15: STREAM -5..5 V as -1..1, GATE / CLOCK 0 / 1 */
static int32_t crow_src(uint32_t i)
{
    i &= 1u;
    if (tessera.crow.in[i] == CR_IN_STREAM) return clamp(cr.in_mv[i] * 32767 / 5000, -32767, 32767);
    return tessera.crow.in[i] == CR_IN_GATE && cr.in_hi[i] ? 32767 : 0;   /* (CLOCK: its pulses go to the clock in) */
}

/* ----------------------------------------------- crow's replies in --- */
static int32_t cr_num(const char *p)                    /* "-0.12345678", "3", "1e-05" as mV (rounded down) */
{
    int32_t v = 0, neg = *p == '-', f = 100;
    if (neg || *p == '+') p++;
    while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0'), v = v > 99 ? 99 : v;
    v *= 1000;
    if (*p == '.')
        for (p++; *p >= '0' && *p <= '9'; p++, f /= 10) v += (*p - '0') * f;
    if (*p == 'e' || *p == 'E') v = p[1] == '-' ? 0 : 99000;   /* (tiny, or huge) */
    return neg ? -v : v;
}
static void cr_parse(const char *l)                     /* one of crow's lines: ^^stream(n,v), ^^change(n,s) */
{
    uint32_t i, ch, st = l[2] == 's';
    static const char *const W[2] = {"^^change(", "^^stream("};
    for (i = 0; W[st][i]; i++) if (l[i] != W[st][i]) return;
    ch = (uint32_t)(l[i] - '1');
    if (ch > 1u || l[i + 1] != ',') return;
    if (st) { cr.in_mv[ch] = (int16_t)clamp(cr_num(l + i + 2), -10000, 10000); return; }
    st = l[i + 2] == '1';
    if (tessera.crow.in[ch] != CR_IN_CLOCK) cr.in_hi[ch] = (uint8_t)st;   /* (GATE: both edges come) */
    else if (st && uh_crow)                             /* (CLOCK: crow says only the rising ones, each a pulse) */
        midi_enqueue(0x0Fu | 0xF8u << 8 | (uint32_t)uh_crow << 4, 1u);   /* (a clock pulse from crow's device) */
}
/* TIMER5: crow's text as it came (its lines end "\n\r"); anything else it says (an error, "^^ready()") is left */
static void crow_in(const uint8_t *b, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        char c = (char)b[i];
        if (c == '\n' || c == '\r') {
            if (cr.lnn && cr.lnn < sizeof cr.ln) cr.ln[cr.lnn] = 0, cr_parse(cr.ln);
            cr.lnn = 0;
        } else if (cr.lnn < sizeof cr.ln) {
            cr.ln[cr.lnn++] = c;
        } else {
            cr.lnn = sizeof cr.ln;                      /* (too long: not one of ours, left) */
        }
    }
}

/* FX > CROW: what the output picked takes as its FROM (params.c F_CRSRC): 0 none, 1 a track, 2 a mod, 3 a division */
static uint32_t crow_src_kind(void)
{
    uint32_t m = tessera.crow.o[tessera.cr_sel % TESS_CR_OUTS].mode;
    return m == CR_MOD ? 2u : m == CR_CLOCK ? 3u : m && m != CR_RESET ? 1u : 0u;
}
