/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* crow (Tessera MIDI): the FM-1, as the USB host, drives a monome crow, a eurorack module that takes Lua over its USB
 * serial port (usb_host.c's CDC slot), and reads its two inputs. Its protocol is crow's own (monome/crow, GPL-3.0:
 * lib/caw.c, lua/output.lua, lua/input.lua): short Lua lines, each ending in a newline, a USB packet of whole lines
 * run as one chunk (a longer line in 64-byte pieces, crow putting them together until one ends in a newline); crow
 * says ^^stream(n,v) and ^^change(n,s) back. No crow code or tables are used here.
 *
 * FX > CROW (tessera.crow, the project's; saved in TSP_CROW): each of the four outputs OFF, or
 *   PITCH  the track's latest note at 1 V an octave, REF NOTE 0 V, its TRANSPOSE (and the track's) added; SLEW glides
 *   GATE   5 V while a note of the track sounds          TRIG  a 10 ms pulse of 5 V at each of its notes
 *   ENV    the track's envelope, drawn by crow (cr_env)  LFO   its LFO with its FADE (as LFO CC)
 *   MOD    a mod's value (1..32, as the mod moves its destination: a CC mod's too)
 *   CLOCK  a pulse each 1/2, 1/4 .. 1/32, triplet 1/4T .. 1/16T, BAR or PPQN pulse from PLAY, on the bar's lines
 *   RESET  a pulse at PLAY, then at each section change, phrase line, ENTRIES change or a track's loop (crow_clock)
 * ENV, LFO and MOD in RANGE: AUTO (0..5 V one way, -5..5 V two-way), -5..5, 0..10, 0..5 V. LFO and MOD sent at most
 * every 12 blocks (~9 ms) when changed, crow's slew at least that long so it is smooth. PITCH glides (SLEW) only from a
 * note still held: a note after silence jumps. PITCH, GATE, TRIG and ENV go out the track's NUDGE late, as its MIDI
 * notes (midi_out.c mo_lead); CLOCK and RESET as the clock out (mo_delay); LFO and MOD as they are now (not nudged).
 * FX > CROW IN: each input OFF, STREAM (a value 50 times a second: the mod source CROW 1 / 2, -5..5 V as -1..1), GATE
 * (its level, both edges: the source 1 while above 1 V; into a track's CLOCK mod it steps the track), CLOCK (each
 * rising edge a MIDI clock pulse from crow's device: MENU's clock in follows it at its PPQN; 4 for sixteenths) or
 * NOTE T1..T8 (crow's scale mode: its voltage as the track's notes, below, cr_notes).
 *
 * MIDI SETUP > CROW II: each track's notes to Just Friends or W/ synth on crow's ii bus (below, ii_note); MODS onto JF
 * RUN and W/ synth's settings (ii_mods).
 *
 * Nothing at all goes to crow while every output, input and ii destination is OFF (crow plugged in or not): the project plays as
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
static uint8_t cr_slow;                                 /* TUNER open: those values a quarter as often (crow.c tn), so
                                                         * crow's Lua keeps up with its freq readings */
#define CR_GAP ((uint16_t)(CR_EVERY << (cr_slow ? 2u : 0u)))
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
    uint8_t jump[TESS_CR_OUTS];                         /* PITCH: the value due goes at once, no glide (after silence) */
    int16_t env[TESS_CR_OUTS][4];                       /* ENV: crow's dyn t, s, b (mV) and d (ms) as sent (cr_env) */
    tess_crow_t was;                                    /* the settings crow has (the lines sent for them) */
    uint8_t live;                                       /* reset sent: crow is ours */
    volatile uint8_t stop;                              /* STOP / PANIC: the gates low (crow_tick) */
    uint8_t low;                                        /* the outputs owed a 0 V (bit n) */
    uint8_t first;                                      /* PLAY's block: RESET, the first clock */
    uint8_t sec, pass[8];                               /* RESET: the FORM letter + 1 (0: FORM OFF), each track's loops */
    uint32_t et;                                        /* ... ENTRIES' tracks out */
    uint16_t blk;
    volatile int16_t in_mv[2];                          /* crow's inputs: STREAM's value, mV */
    volatile uint8_t in_hi[2];                          /* GATE's level */
    volatile int16_t in_nt[2];                          /* NOTE: crow's latest note, semitones from 0 V */
    volatile uint8_t in_seq[2], in_rise[2];             /* (a new note, a gate's rising edge: counted for crow_tick) */
    uint8_t nt_seq[2], nt_rise[2], nt_pend[2], nt_tr[2], nt_n[2], nt_min[2];   /* (cr_notes: what it saw, a note owed
                                                         * in n blocks, the track and the notes playing, the blocks it
                                                         * plays at least) */
    uint8_t nt_on[2][CHORD_MAX];
    char ln[72];                                        /* crow's line coming in (^^scale's up to ~64) */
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
 * than max (ENV's action) goes in pieces, crow putting them together */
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
    if (c->mode == CR_GATE || c->mode == CR_TRIG || c->mode == CR_ENV || c->mode == CR_CLOCK || c->mode == CR_RESET)
        return 0;
    if (c->mode >= CR_LFO && ms < CR_EVERY * 1000u * CTL / FS + 1u) ms = CR_EVERY * 1000u * CTL / FS + 1u;
    return ms;
}

/* ENV: the track's envelope (midi_out.c tm_env_tick: straight segments, ATK, DEC and REL each the time of the whole
 * 0..1) drawn by crow, from one ASL action sent once (cr_conf_out; crow's lua/asl.lua: held{} holds until
 * output[n](false); its adsr() is not used, its top is 7 V): {held{to(t,a),to(s,d)},to(b,r)}, every value a dyn{}.
 * The levels (RANGE: t the top, s SUS, b the base) and the decay go as dyn values when they change (at most every
 * 12 blocks); each note's attack and the last note-off's release are timed for the distance left (tm_lvl, the same
 * envelope here), then output[n](true) / (false). crow 3 or later (dyn, held) */
static uint32_t cr_env_ms(uint32_t k, uint32_t p, int32_t q24)  /* track k's ATK, DEC or REL (p) over q24 of 0..1, ms */
{
    uint32_t f = time_ms_x10((uint32_t)clamp(trk[k % NTRK].p[p], 0, 127));   /* (ms x 10) */
    return f * ((uint32_t)clamp(q24, 0, 1 << 24) >> 12) / 40960u;
}
static void cr_env(const tess_crout_t *c, int16_t *v)  /* ENV's dyn values now: t, s, b mV; d ms */
{
    uint32_t k = cr_tr(c);
    int32_t sus = clamp(trk[k].p[P_SUS], 0, 127) * 132104;   /* (Q24, as tm_env_tick) */
    v[0] = (int16_t)cr_ranged(c, 32767);
    v[1] = (int16_t)cr_ranged(c, sus >> 9);
    v[2] = (int16_t)cr_ranged(c, 0);
    v[3] = (int16_t)cr_env_ms(k, P_DEC, (1 << 24) - sus);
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
/* PITCH: x tenths of a cent from the REF note as the output's volts, mV: 1 V an octave, then the output's tuning
 * (TUNER: STRETCH scales it, TRIM moves it; all 0: as before) */
static int32_t cr_tuned(uint32_t o, int32_t x)
{
    int32_t t = x + (x * tessera.crt.str[o % TESS_CR_OUTS] + (x < 0 ? -6000 : 6000)) / 12000 + tessera.crt.trim[o % TESS_CR_OUTS];
    return (t * 2 + (t < 0 ? -12 : 12)) / 24;
}

/* ------------------------------------------------------- crow ii --- */
/* MIDI SETUP > CROW II (tessera.ii): each track's notes to Just Friends (ii.jf) or W/ synth (ii.wsyn) on crow's ii bus,
 * crow the leader. The calls are crow's (monome/crow lua/ii/jf.lua, wsyn.lua; the modules' ii references): play_voice
 * (voice, pitch V, level V), JF's voice 0 all six; pitch 1 V an octave, C3 (MIDI 48) at 0 V. The voices are picked
 * here and always played with play_voice (play_note's release is not documented): JF or W/ (poly) a free voice of the
 * module's (the one let go longest ago), else the oldest note's; JF 1.. / W/ 1.. the track's own voice, which poly
 * skips. NOTES HELD: a note-off is its voice at level 0 (JF's SUSTAIN); PLUCK: none sent. JF's synth mode (mode(1))
 * while a track sends to it, mode(0) after; W/'s ar_mode as NOTES. STOP and PANIC: every voice at level 0.
 * JF UNI, W/ UNI: each note on every voice (JF's voice 0 one call, W/'s four), the last note the one let go. JF KIT
 * (ii_kit): synth mode off and vtrigger(channel, level) on JF's six channels, a drum track's lanes 1..6 (else the
 * note's place from C3, each six semitones), its pitch JF's own; while a track is on it, the JF synth tracks send none.
 * A block's calls due go out on lines of as many as fit a USB packet (64 bytes), II_BURST at once and then one each
 * II_RATE blocks (crow drops ii messages past 16 waiting); a note-on is dropped when the ring is full, a note-off not */
#define II_EV 24u
#define II_BURST 12u
#define II_RATE 2u
#define II_MODE 7u                                      /* (an event's voice: mode(lv), W/'s ar_mode(lv); lv < 0: mode(0)
                                                         * with the pull-ups, JF KIT's) */
#define II_VTR 16u                                      /* (an event's voice past it: vtrigger(v - II_VTR, lv)) */
#define II_PN 7u                                        /* ii_mods' settings (cord.h CD_JF_RUN ..) */
static const char *const II_P[II_PN] = {"jf.run(", "wsyn.curve(", "wsyn.ramp(", "wsyn.fm_index(", "wsyn.fm_env(",
                                         "wsyn.lpg_time(", "wsyn.lpg_symmetry("};
typedef struct { uint32_t due; int16_t mv, lv; uint8_t m, v; } ii_ev_t;   /* module m's play_voice(v, mv, lv), mV */
static struct {
    ii_ev_t ev[II_EV];
    uint8_t nev;
    uint8_t tk[2][6], nt[2][6];                         /* each voice's track + 1 (0: free) and note */
    int16_t mv[2][6];                                   /* its pitch, mV */
    uint16_t age[2][6], clk;                            /* when it last began or ended */
    uint8_t on;                                         /* asked: JF's synth mode (bit 0), W/'s ar_mode (bit 1, its value
                                                         * bit 2), JF's RUN mode (bit 3: ii_mods), JF KIT's mode(0) (bit 4) */
    uint8_t kk[6], kn[6];                               /* JF KIT: each channel's track + 1 (0: none held) and note */
    uint8_t used, tb;                                   /* the rate: calls spent of II_BURST (one back each II_RATE
                                                         * blocks), blocks to the next */
    int16_t pv[II_PN];                                  /* ii_mods: each setting's value sent (mV), */
    uint16_t pat[II_PN];                                /* ... the block it went, */
    uint8_t psent, pr;                                  /* ... sent once (bit p), the one first in the next block */
    volatile uint8_t stop;                              /* STOP / PANIC: every voice let go (ii_tick) */
} ii TM_POOL;
static const uint8_t II_NV[2] = {6, 4};                 /* (JF's voices, W/'s) */
static uint32_t ii_mod(uint32_t to)                     /* (0 JF, 1 W/, 2 none; JF KIT: ii_kit) */
{
    return !to || to >= II_N ? 2u : to == II_WSU || (to >= II_WS && to < II_JFU) ? 1u : 0u;
}
static uint32_t ii_fix(uint32_t to)                     /* (the fixed voice 0..; 8: unison, 9: poly) */
{
    return to >= II_JFU ? 8u : to >= II_WS1 ? to - II_WS1 : to >= II_JF1 && to < II_WS ? to - II_JF1 : 9u;
}
static uint32_t ii_kit_on(void)                         /* (a track on JF KIT) */
{
    uint32_t k;
    for (k = 0; k < TESSERA_TRACKS; k++) if (tessera.ii.to[k] == II_JFK) return 1u;
    return 0u;
}
static void ii_ev(uint32_t m, uint32_t v, int32_t mv, int32_t lv, uint32_t late)   /* (full: a note-on dropped, else the
                                                         * last one waiting given up for it) */
{
    if (ii.nev >= II_EV && lv) return;
    ii.ev[ii.nev < II_EV ? ii.nev++ : II_EV - 1u] = (ii_ev_t){mfx_now + late, (int16_t)mv, (int16_t)lv, (uint8_t)m, (uint8_t)v};
}
static void ii_off(uint32_t m, uint32_t v, uint32_t late)   /* voice v (0..) let go: level 0 (HELD) */
{
    ii.tk[m][v] = 0;
    ii.age[m][v] = ++ii.clk;
    if (!tessera.ii.pluck) ii_ev(m, v + 1u, ii.mv[m][v], 0, late);
}
static void ii_note(uint32_t k, uint32_t note, uint32_t vel)   /* (crow_note) */
{
    uint32_t to = tessera.ii.to[k], m = ii_mod(to), v, w, fix = 0, best = 0, late = mo_lead(k), all = 0;
    int32_t s, lv = (int32_t)(vel * 500u + 63u) / 127 * 10;   /* (127: 5 V, to 10 mV) */
    for (w = 0; w < 12u; w++)                           /* off (note past 127: all): the voices with it */
        if (ii.tk[w / 6u][w % 6u] == k + 1u && (note > 127u || (!vel && ii.nt[w / 6u][w % 6u] == note))) {
            if (to == II_JFU && w < 6u) { ii.tk[0][w] = 0, ii.age[0][w] = ++ii.clk, all = 1; continue; }
            ii_off(w / 6u, w % 6u, late);
        }
    if (all && !tessera.ii.pluck) ii_ev(0, 0, ii.mv[0][0], 0, late);   /* (JF UNI: one call lets all six go) */
    for (w = 0; w < 6u; w++)                            /* JF KIT: its channels */
        if (ii.kk[w] == k + 1u && (note > 127u || (!vel && ii.kn[w] == note))) {
            ii.kk[w] = 0;
            if (!tessera.ii.pluck) ii_ev(0, II_VTR + w + 1u, 0, 0, late);
        }
    if (!vel || note > 127u) return;
    if (to == II_JFK) {                                 /* (a drum track's lane 1..6, else the note's place from C3) */
        if (!(ii.on & 16u)) return;
        w = dl_lane(&trk[k], k, note);
        if (w >= TESS_DL_N) w = (uint32_t)(((int32_t)note - 48) % 6 + 6) % 6u;
        else if (w > 5u) return;
        ii.kk[w] = (uint8_t)(k + 1u), ii.kn[w] = (uint8_t)note;
        ii_ev(0, II_VTR + w + 1u, 0, lv, late);
        return;
    }
    if (m > 1u || !(ii.on >> m & 1u) || (!m && ii.on & 16u)) return;   /* (none before the module's mode: ii_tick;
                                                         * JF's synth tracks none while one is on JF KIT) */
    s = (int32_t)note + (k < TESSERA_TRACKS ? tessera.midi_tr[k] : 0) - 48;
    s = (s * 2000 + (s < 0 ? -12 : 12)) / 24;           /* (1 V an octave, rounded to the mV) */
    if ((v = ii_fix(to)) == 8u) {                       /* unison: every voice, JF's in one call */
        for (w = 0; w < II_NV[m]; w++)
            ii.tk[m][w] = (uint8_t)(k + 1u), ii.nt[m][w] = (uint8_t)note, ii.age[m][w] = ++ii.clk, ii.mv[m][w] = (int16_t)s;
        for (w = m ? 1u : 0u; w <= (m ? 4u : 0u); w++) ii_ev(m, w, s, lv, late);
        return;
    }
    if (v > 5u) {                                       /* poly: the same note's voice, a free one, the oldest */
        for (w = 0; w < TESSERA_TRACKS; w++)
            if (ii_mod(tessera.ii.to[w]) == m && ii_fix(tessera.ii.to[w]) < 6u) fix |= 1u << ii_fix(tessera.ii.to[w]);
        for (w = 0; w < II_NV[m]; w++) {
            uint32_t o = (uint16_t)(ii.clk - ii.age[m][w]) + (ii.tk[m][w] ? 0u : 1u << 16) + 1u;
            if (ii.tk[m][w] == k + 1u && ii.nt[m][w] == note) o = 2u << 16;
            if (!(fix >> w & 1u) && o > best) best = o, v = w;
        }
        if (!best) return;                              /* (every voice a track's own) */
    }
    ii.tk[m][v] = (uint8_t)(k + 1u), ii.nt[m][v] = (uint8_t)note, ii.age[m][v] = ++ii.clk, ii.mv[m][v] = (int16_t)s;
    ii_ev(m, v + 1u, s, lv, late);
}
static char *ii_call(char *d, const ii_ev_t *e)         /* "ii.jf.play_voice(1,0.5,3.94)" */
{
    if (e->v == II_MODE && (e->lv || e->m)) d = cr_s(d, "ii.pullup(true) ");   /* (a script may have turned them off) */
    d = cr_s(d, e->m ? "ii.wsyn." : "ii.jf.");
    if (e->v == II_MODE) return cr_s(cr_u(cr_s(d, e->m ? "ar_mode(" : "mode("), e->lv > 0 ? (uint32_t)e->lv : 0u), ")");
    d = cr_s(d, e->v > II_VTR ? "vtrigger(" : "play_voice(");
    if (e->v > II_VTR) {                                /* "ii.jf.vtrigger(3,4.2)" */
        *d++ = (char)('0' + e->v - II_VTR);
        *d++ = ',';
        return cr_s(cr_volts(d, e->lv), ")");
    }
    *d++ = (char)('0' + e->v);
    *d++ = ',';
    d = cr_volts(d, e->mv);
    *d++ = ',';
    return cr_s(cr_volts(d, e->lv), ")");
}
/* each block (crow_tick, crow ours): the modes as the tracks want them, STOP's, then the calls due */
static void ii_tick(void)
{
    char b[72], *d = b;
    uint32_t want = 0, k, i, j, v, full = 0;
    for (k = 0; k < TESSERA_TRACKS; k++) want |= tessera.ii.to[k] == II_JFK ? 0u : 1u << ii_mod(tessera.ii.to[k]);
    if (ii_kit_on()) want = (want & ~1u) | 16u;         /* (JF KIT: synth mode off, the JF synth tracks quiet) */
    if (ii.stop) {                                      /* (STOP / PANIC: what waits dropped, every voice let go) */
        ii.stop = 0;
        for (i = j = 0; i < ii.nev; i++) if (ii.ev[i].v == II_MODE) ii.ev[j++] = ii.ev[i];
        ii.nev = (uint8_t)j;
        memset(ii.tk, 0, sizeof ii.tk);
        want |= 8u;                                     /* (as when none sends: below) */
    }
    if (ii.on & 16u && (!(want & 16u) || want & 8u))    /* (JF KIT's held channels let go) */
        for (v = 0; v < 6u; v++)
            if (ii.kk[v]) ii.kk[v] = 0, ii_ev(0, II_VTR + v + 1u, 0, 0, 0);
    for (k = 0; k < 2u; k++)                            /* (a module none sends to any more: its voices let go) */
        if (ii.on >> k & 1u && (!(want >> k & 1u) || want & 8u)) {
            for (i = j = 0; i < ii.nev; i++) if (ii.ev[i].m != k || ii.ev[i].v == II_MODE) ii.ev[j++] = ii.ev[i];
            ii.nev = (uint8_t)j;
            for (v = k ? 1u : 0u; v <= (k ? 4u : 0u); v++) ii_ev(k, v, k ? ii.mv[1][v - 1u] : 0, 0, 0);
            memset(ii.tk[k], 0, sizeof ii.tk[k]);
            if (!(want >> k & 1u)) {
                if (!k && !(want & 16u)) ii_ev(0, II_MODE, 0, 0, 0);   /* (JF KIT's own below) */
                ii.on &= (uint8_t)~(k ? 6u : 1u);
            }
        }
    if (want & 16u && !(ii.on & 16u)) ii_ev(0, II_MODE, 0, -1, 0), ii.on |= 16u;   /* (JF KIT: synth mode off) */
    if (!(want & 16u)) ii.on &= (uint8_t)~16u;
    if (want & 1u && !(ii.on & 1u)) ii_ev(0, II_MODE, 0, 1, 0), ii.on |= 1u;   /* (JF's six voices ring once) */
    k = 2u | (uint32_t)tessera.ii.pluck << 2;           /* (W/: ar_mode as NOTES, again when NOTES changes) */
    if (want & 2u && (ii.on & 6u) != k) ii_ev(1, II_MODE, 0, tessera.ii.pluck, 0), ii.on = (uint8_t)((ii.on & 1u) | k);
    if (++ii.tb >= II_RATE) ii.tb = 0, ii.used -= ii.used > 0;
    for (i = j = 0; i < ii.nev; i++) {                  /* the calls due, as the rate lets them, on whole lines */
        char c[48];
        uint32_t n;
        if ((int32_t)(mfx_now - ii.ev[i].due) < 0 || ii.used >= II_BURST || full) { ii.ev[j++] = ii.ev[i]; continue; }
        n = (uint32_t)(ii_call(c, &ii.ev[i]) - c);
        if (d != b && (uint32_t)(d - b) + 1u + n > 63u) { cr_line(b, d); d = b; }   /* (a line a packet at most) */
        if (d == b && cr_room() < 96u) { full = 1; ii.ev[j++] = ii.ev[i]; continue; }   /* (the outputs' room kept) */
        if (d != b) *d++ = ' ';
        memcpy(d, c, n);
        d += n;
        ii.used++;
    }
    ii.nev = (uint8_t)j;
    /* ii_mods: the mods onto JF's RUN and W/ synth's settings (cord.c cord_ii; MODS, the project's), -5..5 V, as the
     * outputs' MOD: when changed (20 mV) and at most every CR_EVERY blocks a setting, after the notes, in turn (the
     * first in a block moves on). JF's RUN mode on with the first, off when none goes there */
    for (k = 0; k < II_PN && !full && ii.used < II_BURST; k++) {
        uint32_t p = (ii.pr + k) % II_PN, n;
        int32_t sh, mv;
        int on = cord_ii(CD_JF_RUN + p, &sh);
        char c[40], *e = c;
        mv = (clamp(sh, -32768, 32768) * 5000 + (sh < 0 ? -16384 : 16384)) / 32768;   /* (to the mV) */
        if (!on) {
            ii.psent &= (uint8_t)~(1u << p);
            if (p || !(ii.on & 8u)) continue;
            e = cr_s(e, "ii.jf.run_mode(0)");           /* (RUN the jack's again) */
        } else {
            if (ii.psent >> p & 1u && ((uint16_t)(cr.blk - ii.pat[p]) < CR_GAP || (mv - ii.pv[p] < 20 && ii.pv[p] - mv < 20)))
                continue;
            if (!p && !(ii.on & 8u)) e = cr_s(e, "ii.jf.run_mode(1) ");
            e = cr_volts(cr_s(cr_s(e, "ii."), II_P[p]), mv);
            *e++ = ')';
        }
        n = (uint32_t)(e - c);
        if (d != b && (uint32_t)(d - b) + 1u + n > 63u) { cr_line(b, d); d = b; }
        if (d == b && cr_room() < 96u) break;
        if (d != b) *d++ = ' ';
        memcpy(d, c, n);
        d += n;
        ii.used++;
        if (!on) { ii.on &= (uint8_t)~8u; continue; }
        ii.on |= (uint8_t)(p ? 0u : 8u);
        ii.pv[p] = (int16_t)mv, ii.pat[p] = cr.blk, ii.psent |= (uint8_t)(1u << p);
    }
    ii.pr = (uint8_t)((ii.pr + 1u) % II_PN);
    if (d != b) cr_line(b, d);
}

/* tm_gate: track k's note (past 127, on 0: all off; on: its velocity), held: whether a note of it still sounds (on:
 * whether one sounded already) */
static void crow_note(uint32_t k, uint32_t note, uint32_t on, uint32_t held)
{
    uint32_t o, late;
    if (!cr.live) return;
    if (k < TESSERA_TRACKS) ii_note(k, note, on);
    late = mo_lead(k);
    for (o = 0; o < TESS_CR_OUTS; o++) {
        const tess_crout_t *c = cr_o(o);
        if (cr_tr(c) != k % NTRK) continue;
        if (c->mode == CR_PITCH && on && note < 128u) {
            int32_t s = (int32_t)note + c->tr + (k < TESSERA_TRACKS ? tessera.midi_tr[k] : 0) - (60 + tessera.crow.ref);
            cr_ev(o, cr_tuned(o, s * 1000), held ? 0u : 2u, late);   /* (1 V an octave, tuned, to the mV; 2: after
                                                         * silence, no glide) */
        } else if (c->mode == CR_GATE)
            cr_ev(o, on || held ? 5000 : 0, 0, late);
        else if (c->mode == CR_ENV && (on ? note < 128u : !held))   /* (its time in mv: an attack, a release) */
            cr_ev(o, (int32_t)(on ? cr_env_ms(k, P_ATK, (1 << 24) - tm_lvl[k % NTRK]) : cr_env_ms(k, P_REL, tm_lvl[k % NTRK])),
                  on ? 1u : 0u, late);
        else if (c->mode == CR_TRIG && on && note < 128u)
            cr_ev(o, 0, 1, late);
    }
}
static void crow_start(void) { cr.first = 1; }        /* (midi_out_start: PLAY) */
static void crow_stop(void) { cr.stop = 1; ii.stop = 1; }   /* (midi_out_stop, midi_out_panic: the gates low, ii's
                                                         * voices let go) */
/* RESET's FORM letter at bar b (+ 1; 0: FORM OFF) */
static uint32_t cr_sec(uint32_t b) { return tessera.fc_form ? fc_letter_at(fc_at(b / fc_bars())->pos) + 1u : 0u; }
/* midi_out_clock (playing), before the block's steps: n samples on from the sequencer's place in the bar (beat_n,
 * beat_pos; beat a beat's). CLOCK: a pulse on each of its division's lines in the bar (a bar's 4 beats: BAR and 1/2
 * keep to the bars, the triplets meet them), and PLAY's. RESET: at PLAY, and then as its FROM: SECT a phrase line
 * whose FORM letter is another (FORM on), PHRASE every phrase line (FORM's PHRASE bars), ENTRY when ENTRIES takes a
 * track out or brings one in, LOOP T1..T8 when the track's STEP pattern starts again. ENTRY and LOOP are seen a block
 * after they happen (entries_tick and the steps come after this) */
static void crow_clock(uint32_t n, uint32_t beat)
{
    static const uint8_t PER[CR_CK_N] = {4, 8, 16, 32, 0, 2, 1, 6, 12, 24};   /* (pulses a bar; PPQN: 4 x its own) */
    uint32_t o, k, p0 = (beat_n & 3u) * beat + beat_pos % beat, p1 = p0 + n, bar = 4u * beat, ev = 0, h, m;
    if (p1 >= bar) {                                    /* (a bar line in the block) */
        p1 = bar;
        if (!((bar_n + 1u) % fc_bars())) {
            ev |= 1u << CR_RS_PHRASE;
            if ((k = cr_sec(bar_n + 1u)) != cr.sec) ev |= 1u << CR_RS_SECT, cr.sec = (uint8_t)k;
        }
    }
    if (cr.first) ev = ~0u, cr.sec = (uint8_t)cr_sec(bar_n);   /* (PLAY: every RESET) */
    if ((h = et_heard_out()) != cr.et) ev |= 1u << CR_RS_ENTRY, cr.et = h;
    for (k = 0; k < 8u && k < NTRK; k++)
        if ((uint8_t)trk[k].seq_pass != cr.pass[k]) ev |= 1u << (CR_RS_LOOP + k), cr.pass[k] = (uint8_t)trk[k].seq_pass;
    if (!cr.live) { cr.first = 0; return; }
    for (o = 0; o < TESS_CR_OUTS; o++) {
        const tess_crout_t *c = cr_o(o);
        if (c->mode == CR_RESET && ev >> (c->src % CR_RS_N) & 1u) cr_ev(o, 0, 1, mo_delay);
        if (c->mode != CR_CLOCK) continue;
        m = c->src % CR_CK_N == CR_CK_PPQN ? 4u * midi_ppqn() : PER[c->src % CR_CK_N];
        if (p1 * m / bar - p0 * m / bar + cr.first) cr_ev(o, 0, 1, mo_delay);   /* (its lines passed, PLAY's) */
    }
    cr.first = 0;
}

static int cr_any(const tess_crow_t *s)
{
    for (uint32_t o = 0; o < TESSERA_TRACKS; o++) if (tessera.ii.to[o]) return 1;   /* (crow ii's: above) */
    if (cord_iim) return 1;                             /* (a mod onto JF / W/: ii_mods) */
    for (uint32_t o = 0; o < TESS_CR_OUTS; o++) if (s->o[o].mode) return 1;
    return s->in[0] || s->in[1];
}
/* an output's or input's settings out (crow already reset): 0 no room yet */
static int cr_conf_out(uint32_t o)
{
    const tess_crout_t *c = cr_o(o);
    char b[128], *d;
    uint32_t ms;
    if (!c->mode) {
        if (!cr.was.o[o].mode) return 1;
        cr.low |= (uint8_t)(1u << o);                   /* (OFF: 0 V once, then nothing) */
        return 1;
    }
    if (cr_room() < (c->mode == CR_ENV ? 192u : 64u)) return 0;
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
    if (c->mode == CR_ENV) {                            /* (at its base, then the action: a volts= after would undo it) */
        int16_t *v = cr.env[o];
        uint32_t k = cr_tr(c);
        cr_env(c, v);
        cr.low &= (uint8_t)~(1u << o);
        cr_send_volts(o, v[2]);
        d = cr_volts(cr_s(cr_out(b, o), ".action={held{to(dyn{t="), v[0]);
        d = cr_volts(cr_s(d, "},dyn{a="), (int32_t)cr_env_ms(k, P_ATK, 1 << 24));
        d = cr_volts(cr_s(d, "}),to(dyn{s="), v[1]);
        d = cr_volts(cr_s(d, "},dyn{d="), v[3]);
        d = cr_volts(cr_s(d, "})},to(dyn{b="), v[2]);
        d = cr_volts(cr_s(d, "},dyn{r="), (int32_t)cr_env_ms(k, P_REL, clamp(trk[k].p[P_SUS], 0, 127) * 132104));
        cr_line(b, cr_s(d, "})}"));
    }
    return 1;
}
static int cr_conf_in(uint32_t i)
{
    static const char *const MODE[CR_IN_NOTE + 1] = {"'none'", "'stream',0.02", "'change',1,0.1,'both'",
                                                     "'change',1,0.1,'rising'", "'scale',{0,1,2,3,4,5,6,7,8,9,10,11}"};
    uint32_t m = tessera.crow.in[i] % CR_INS;
    char b[64], *d = cr_s(b, "input[");
    *d++ = (char)('1' + i);
    d = cr_s(cr_s(cr_s(d, "].mode("), MODE[m < CR_IN_NOTE ? m : CR_IN_NOTE]), ")");
    cr.in_mv[i] = 0;
    cr.in_hi[i] = 0;
    return cr_line(b, d);
}

/* CROW IN NOTE T1..T8: a CV in as the track's notes (cr_parse's ^^scale, chromatic), played as a MIDI keyboard on it
 * plays (seq.c midi_map with the track's QUANT, chord_build, input_on / input_off, MIDI OUT's midi_out_key). With the
 * other input on GATE, its rising edge plays the latest note CR_NT_WAIT blocks on (a module's CV and gate change
 * together, and crow may say them in either order), its fall ends it, CR_NT_MIN after its start at the earliest (a
 * trigger plays a note a synth hears); else each new note plays, the last ending */
#define CR_NT_WAIT 7u                                   /* (~5 ms) */
#define CR_NT_MIN 70u                                   /* (~50 ms: a gated note at least this long. A trigger (Marbles'
                                                         * t) falls before CR_NT_WAIT is over, and its note was gone in a
                                                         * block: too short for a synth's envelope to sound, Theo
                                                         * 2026-12-08, Digitone and Monomachine) */
static void cr_nt_off(uint32_t i)
{
    track_t *t = &trk[cr.nt_tr[i] % NTRK];
    for (uint32_t j = 0; j < cr.nt_n[i]; j++)
        if (!midi_local_held(t, cr.nt_on[i][j])) input_off(t, cr.nt_on[i][j]), midi_out_key(t, cr.nt_on[i][j], 0);
    cr.nt_n[i] = 0;
}
static void cr_nt_on(uint32_t i, uint32_t k)
{
    track_t *t = &trk[k % NTRK];
    int32_t n = 60 + tessera.crow.ref + cr.in_nt[i];
    uint32_t m, j;
    cr_nt_off(i);
    if (n < 0 || n > 127 || (m = midi_map(t, (uint32_t)n)) == KB_SILENT) return;
    cr.nt_tr[i] = (uint8_t)k;
    cr.nt_n[i] = (uint8_t)chord_build(t, m, cr.nt_on[i]);
    cr.nt_min[i] = (uint8_t)(tessera.crow.in[i ^ 1u] == CR_IN_GATE ? CR_NT_MIN : 0u);   /* (a gate's note only) */
    for (j = 0; j < cr.nt_n[i]; j++)
        if (!midi_local_held(t, cr.nt_on[i][j]) && !midi_note_held(t, cr.nt_on[i][j]))
            input_on(t, cr.nt_on[i][j], 100), midi_out_key(t, cr.nt_on[i][j], 100);
}
static void cr_notes(void)
{
    for (uint32_t i = 0; i < 2u; i++) {
        uint32_t k = tessera.crow.in[i];
        uint8_t sq = cr.in_seq[i], ri = cr.in_rise[i ^ 1u];
        if (k < CR_IN_NOTE || k >= CR_INS || (cr.nt_n[i] && cr.nt_tr[i] != k - CR_IN_NOTE)) {
            if (cr.nt_n[i]) cr_nt_off(i);               /* (not NOTE, or another track now) */
            cr.nt_pend[i] = 0;
            if (k < CR_IN_NOTE || k >= CR_INS) { cr.nt_seq[i] = sq, cr.nt_rise[i] = ri; continue; }
        }
        k -= CR_IN_NOTE;
        if (tessera.crow.in[i ^ 1u] == CR_IN_GATE) {    /* (the note at each gate) */
            cr.nt_seq[i] = sq;
            if (ri != cr.nt_rise[i]) cr.nt_rise[i] = ri, cr.nt_pend[i] = CR_NT_WAIT;
            if (cr.nt_pend[i]) { if (!--cr.nt_pend[i]) cr_nt_on(i, k); }
            else if (cr.nt_min[i]) cr.nt_min[i]--;      /* (its shortest: then the gate's fall ends it, or has) */
            else if (cr.nt_n[i] && !cr.in_hi[i ^ 1u]) cr_nt_off(i);
        } else {                                        /* (each new note) */
            cr.nt_rise[i] = ri, cr.nt_pend[i] = 0;
            if (sq != cr.nt_seq[i]) cr.nt_seq[i] = sq, cr_nt_on(i, k);
        }
    }
}

/* ------------------------------------------------------ the tuner --- */
/* MIDI SETUP > TUNER: crow's input 1 in its freq mode while the page is open (tn.hold, renewed as it is drawn, an audio
 * block taking one off), so an oscillator patched there shows its note; once left, input 1 as CROW IN has it again.
 * crow (monome/crow lib/detect.c, lib/ftrack.c, lib/lualink.c, read 2026-12-07): input[1].mode('freq',t), input 1 only;
 * ^^freq(1,<Hz>) every t seconds, the number as Lua prints it (up to 14 digits); the rising edges counted on a pin,
 * block by block (48 kHz / 32: TN_EDGES mHz), smoothed; 0 before any edge, held after the last. Below 1500 Hz the edges
 * come k or k + 1 blocks apart and each gap counts as 1500 / gap once, not for its time, so crow reads high (440 Hz as
 * ~449): tn_lgf undoes that. Unverified on a real crow: the line's format, that bias, the precision.
 * Pitches here: tenths of a cent, MIDI note x 1000 (A4 69000, at MENU's A4 and the project's TUNE).
 * AUTO tunes the output CROW's OUT picks, a PITCH output patched to the oscillator's 1 V/oct: the oscillator heard at 0,
 * 1 and 2 V (each TN_SET to settle, then TN_READ of readings, TN_MIN at least, their spread under TN_SPREAD), a line
 * through them (its slope: the oscillator's tenths of a cent a volt). TRIM moves the REF note onto the scale's note
 * (the nearest one: the oscillator's octave stays its own), STRETCH makes its octaves 1 V. Then the REF note and two
 * octaves up through the new tuning, heard: AFTER, the worse; BEFORE the same for the old tuning, from the line. A
 * failure, or the page left, puts the old tuning back.
 * Shown, a reading is crow's slewed one (ftrack.c: two one-pole slews of 0.013 a block, ~0.5 s to settle a step):
 * while it moves, the value it is heading for instead (tn_ahead), so the needle follows a new note in ~0.2 s. crow's
 * event queue (lib/events.c, 40) full ("event queue full!"): TUNER says CROW BUSY a while */
#define TN_EDGES 1500000u                               /* (crow's blocks a second, mHz) */
#define TN_BLK(ms) ((ms) * (FS / 100u) / (CTL * 10u))   /* (ms in audio blocks) */
#define TN_SET TN_BLK(700u)
#define TN_READ TN_BLK(900u)
#define TN_EVERY "0.1"                                 /* (crow's freq every 0.1 s: 150 of its blocks) */
#define TN_RHO 0.1405f                                  /* (each slew over 150 blocks: 0.987^150) */
#define TN_MIN 6u
#define TN_SPREAD 200                                   /* (20 cents) */
#define TN_IN 0xFEu                                     /* (cr.was.in[0]: freq asked) */
enum { TN_IDLE, TN_RUN, TN_DONE, TN_FAIL };
enum { TN_W_SIGNAL, TN_W_SHAKY, TN_W_PATCH, TN_W_UNEVEN, TN_W_PITCH, TN_W_CROW, TN_W_STOP };
static const char *const TN_WHY[] = {"NO SIGNAL ON IN 1", "UNSTEADY", "CHECK THE PATCH", "UNEVEN", "SET OUT TO PITCH",
                                     "NO CROW", "STOPPED"};
static struct {
    volatile uint32_t mhz;                              /* crow's latest ^^freq, mHz (TIMER5) */
    volatile uint8_t rd;                                /* (counted a reading) */
    volatile uint16_t hold;                             /* blocks the tuner stays on (the page drawn: crow_tuner_keep) */
    volatile uint8_t go;                                /* asked: 1 AUTO, 2 stop it (the UI) */
    uint8_t seen, st, why, step, out, n;
    uint16_t t;
    int32_t p, sum, lo, hi, pt[5], a, b, before, after; /* the pitch now (-1: none); AUTO's */
    uint32_t hz10;                                      /* the frequency now, tenths of a Hz */
    float h[2];                                         /* the two readings before (tn_ahead) */
    uint8_t nh;                                         /* how many of them follow on, 0..2 */
    volatile uint16_t busy;                             /* blocks CROW BUSY still shows (crow's event queue full) */
    int16_t was[2];                                     /* the output's TRIM, STRETCH before AUTO */
} tn TM_POOL;
static int32_t tn_lg(uint32_t x)                        /* log2 x, Q16 (x > 0) */
{
    uint32_t n = 31u, i;
    uint64_t y;
    int32_t r;
    while (!(x >> n)) n--;
    y = (uint64_t)x << (31u - n);                       /* (1..2 as Q31) */
    r = (int32_t)(n << 16);
    for (i = 16u; i--; ) {
        y = (y * y) >> 31;
        if (y >> 32) y >>= 1, r |= (int32_t)(1u << i);
    }
    return r;
}
static int32_t tn_lgf(uint32_t mhz)                     /* log2 of the frequency crow heard, mHz (its bias undone), Q16 */
{
    uint32_t k = TN_EDGES / mhz;
    if (!k) return tn_lg(mhz);                          /* (an edge or more every block: as it is) */
    return 2 * tn_lg(TN_EDGES) - tn_lg(k * TN_EDGES + (TN_EDGES - mhz * k) * (k + 1u));   /* (the gap k + the share of
                                                         * k + 1 that gives this mean: f = 1500 / gap) */
}
static uint32_t tn_hz10(uint32_t mhz)                  /* the frequency crow heard (its bias undone), tenths of a Hz */
{
    uint32_t k = mhz ? TN_EDGES / mhz : 0u;
    if (!k) return (mhz + 50u) / 100u;
    return (uint32_t)(2.25e10f / (float)(k * TN_EDGES + (TN_EDGES - mhz * k) * (k + 1u)) + 0.5f);   /* (1500 Hz
                                                         * squared over the gap, as tn_lgf) */
}
static int32_t tn_pitch(uint32_t mhz)                   /* mHz as a pitch (-1: none, under 8 Hz or past 4 kHz) */
{
    if (mhz < 8000u || mhz > 4000000u) return -1;
    return 69000 + (tn_lgf(mhz) - tn_lg((uint32_t)clamp(tuning_a4, A4_MIN, A4_MAX) * 1000u)) * 375 / 2048 -
           song.g[G_TUNE] * 10;                         /* (12000 / 65536 = 375 / 2048) */
}
static int32_t tn_wrap(int32_t d)                       /* a pitch difference to the nearest octave: -6000 .. 6000 */
{
    while (d > 6000) d -= 12000;
    while (d <= -6000) d += 12000;
    return d;
}
static int32_t tn_err(int32_t trim, int32_t str, int32_t s)   /* the line's error for s from the REF, with that tuning */
{
    int32_t v = s + (s * str + 6000) / 12000 + trim;   /* (the volts sent, tenths of a cent at 1 V an octave) */
    return tn_wrap(tn.a + tn.b * v / 12000 - (60 + tessera.crow.ref) * 1000 - s);
}
static int32_t tn_worse(int32_t x, int32_t y) { return (x < 0 ? -x : x) >= (y < 0 ? -y : y) ? x : y; }
static void tn_end(uint32_t st, uint32_t why)           /* AUTO over: DONE, or FAIL with the old tuning back */
{
    if (st == TN_FAIL) tessera.crt.trim[tn.out] = tn.was[0], tessera.crt.str[tn.out] = tn.was[1];
    tn.st = (uint8_t)st;
    tn.why = (uint8_t)why;
    cr.sent[tn.out] = CR_NONE;                          /* (the next note sent whatever it is) */
    cr.nev[tn.out] = 0;
}
/* the frequency crow's reading m is heading for (mHz), from the two before it (tn.h): its two slews in a row, a
 * step in held, e = (A + B k) rho^k from the end, so m - 2 rho m1 + rho^2 m0 = (1 - rho)^2 x the end. Only while the
 * three move one way, as a slewed reading does (a jump in it, or noise: as it is); within 0.25 % (4 cents): m as it
 * is (settled; the guess's noise left out) */
static uint32_t tn_ahead(uint32_t m)
{
    float x, d1 = tn.h[1] - tn.h[0], d2 = (float)m - tn.h[1];
    if (tn.nh < 2u || !(d1 * d2 > 0.0f)) return m;
    x = ((float)m - 2.0f * TN_RHO * tn.h[1] + TN_RHO * TN_RHO * tn.h[0]) / ((1.0f - TN_RHO) * (1.0f - TN_RHO));
    if (x < 8000.0f || x > 4000000.0f || (x < (float)m * 1.0025f && x > (float)m * 0.9975f)) return m;
    return (uint32_t)x;
}
/* each block (crow_tick), the tuner on: the reading in; AUTO's next step */
static void tn_tick(void)
{
    uint8_t rd = tn.rd;
    uint32_t mhz = tn.mhz;
    if (tn.busy) tn.busy--;
    if (rd != tn.seen) {
        int32_t p = tn_pitch(mhz);
        uint32_t m = mhz;
        if ((uint8_t)(rd - tn.seen) != 1u || p < 0) tn.nh = 0;   /* (one missed, or none: start again) */
        else if (tn.st != TN_RUN) m = tn_ahead(mhz);    /* (AUTO counts crow's own) */
        tn.h[0] = tn.h[1], tn.h[1] = (float)mhz, tn.nh = (uint8_t)(tn.nh < 2u ? tn.nh + 1u : 2u);
        tn.seen = rd;
        tn.p = m == mhz ? p : tn_pitch(m);
        tn.hz10 = tn_hz10(m);
        if (tn.st == TN_RUN && tn.t >= TN_SET && p >= 0) {   /* (settled: counted) */
            tn.sum += p, tn.n++;
            if (tn.n == 1u || p < tn.lo) tn.lo = p;
            if (tn.n == 1u || p > tn.hi) tn.hi = p;
        }
    }
    if (tn.go == 1u && tn.st != TN_RUN) {               /* AUTO: the output, its tuning kept, the first step */
        tn.out = (uint8_t)(tessera.cr_sel % TESS_CR_OUTS);
        tn.was[0] = tessera.crt.trim[tn.out], tn.was[1] = tessera.crt.str[tn.out];
        tn.st = TN_RUN, tn.step = 0, tn.t = 0, tn.n = 0, tn.sum = 0;
        if (tessera.crow.o[tn.out].mode != CR_PITCH) tn_end(TN_FAIL, TN_W_PITCH);
    } else if (tn.go == 2u && tn.st == TN_RUN)
        tn_end(TN_FAIL, TN_W_STOP);
    tn.go = 0;
    if (tn.st != TN_RUN) return;
    if (!tn.t) {                                        /* (the step's volts out, at once: no glide) */
        static const int16_t RAW[3] = {0, 1000, 2000};
        char b[40];
        int32_t mv = tn.step < 3u ? RAW[tn.step] : cr_tuned(tn.out, tn.step == 3u ? 0 : 24000);
        cr.nev[tn.out] = 0;
        if (cr.was.in[0] != TN_IN || !cr_line(b, cr_s(cr_volts(cr_s(cr_out(b, tn.out), "(to("), clamp(mv, -5000, 10000)), ",0))")))
            return;                                     /* (freq asked first; no room: next block) */
        tn.sum = 0, tn.n = 0;
    }
    if (++tn.t < TN_SET + TN_READ) return;
    if (tn.n < TN_MIN) { tn_end(TN_FAIL, TN_W_SIGNAL); return; }
    if (tn.hi - tn.lo > TN_SPREAD) { tn_end(TN_FAIL, TN_W_SHAKY); return; }
    tn.pt[tn.step] = tn.sum / (int32_t)tn.n;
    tn.t = 0;
    if (tn.step == 2u) {                                /* the line: its slope, through the three; the tuning from it */
        int32_t d;
        tn.b = (tn.pt[2] - tn.pt[0]) / 2;
        tn.a = (tn.pt[0] + tn.pt[1] + tn.pt[2]) / 3 - tn.b;
        if (tn.b < 6000 || tn.b > 18000) { tn_end(TN_FAIL, TN_W_PATCH); return; }
        d = tn.pt[1] - (tn.pt[0] + tn.pt[2]) / 2;
        if (d > 500 || d < -500) { tn_end(TN_FAIL, TN_W_UNEVEN); return; }
        tn.before = tn_worse(tn_err(tn.was[0], tn.was[1], 0), tn_err(tn.was[0], tn.was[1], 24000));
        d = tn_wrap((60 + tessera.crow.ref) * 1000 - tn.a);
        tessera.crt.trim[tn.out] = (int16_t)clamp(d * 12000 / tn.b, -TESS_CRT_MAX, TESS_CRT_MAX);
        tessera.crt.str[tn.out] = (int16_t)clamp((12000 - tn.b) * 12000 / tn.b, -TESS_CRT_MAX, TESS_CRT_MAX);
    }
    if (++tn.step < 5u) return;
    tn.after = tn_worse(tn_wrap(tn.pt[3] - (60 + tessera.crow.ref) * 1000),
                        tn_wrap(tn.pt[4] - (60 + tessera.crow.ref) * 1000 - 24000));
    tn_end(TN_DONE, 0);
}
static void crow_tuner_keep(void) { tn.hold = (uint16_t)TN_BLK(600u); }   /* (the page drawn) */
static void crow_tuner_auto(int32_t s) { tn.go = s > 0 ? 1u : 2u; }   /* (KNOB: right AUTO, left stop) */
static int crow_tuner_busy(void) { return tn.st == TN_RUN || tn.go == 1u; }
static void tn_cents(char *b, int32_t v, int sign)     /* tenths of a cent: "+3.5", "-12.0", "+120" past 99.9 */
{
    char *d = b;
    if (sign || v < 0) *d++ = v < 0 ? '-' : '+';
    if (v < 0) v = -v;
    fmt_int(d, v < 1000 ? v / 10 : v / 100);
    if (v < 1000) d += str_len(d), *d++ = '.', *d++ = (char)('0' + v % 10), *d = 0;
}
static void tn_note(char *b, int32_t n)                 /* note n's name, "A4" (b: 6 bytes) */
{
    str_cpy(b, N_NOTE[n % 12], 3);
    fmt_int(b + str_len(b), n / 12 - 1);
}
/* the tuner's lines, as the picture and the reader have them: 0 the note and cents, 1 the Hz, 2 AUTO or what to do */
static int crow_tuner_line(uint32_t r, char *b, uint32_t size)
{
    int32_t p = tn.p, n;
    b[0] = 0;
    if (r == 0u) {
        if (p < 0 || !uh_crow) return 0;
        n = (p + 500) / 1000;
        tn_note(b, n);
        str_cpy(b + str_len(b), " ", size - str_len(b));
        tn_cents(b + str_len(b), p - n * 1000, 1);
        str_cpy(b + str_len(b), " CENTS", size - str_len(b));
        return 1;
    }
    if (r == 1u) {
        if (p < 0 || !uh_crow) return 0;
        char t[4] = {'.', (char)('0' + tn.hz10 % 10u), 0, 0};   /* ("440.2 HZ") */
        fmt_int(b, (int32_t)(tn.hz10 / 10u));
        str_cpy(b + str_len(b), t, size - str_len(b));
        str_cpy(b + str_len(b), " HZ", size - str_len(b));
        return 1;
    }
    if (tn.st == TN_RUN) {                              /* "AUTO 2 OF 5" */
        str_cpy(b, "AUTO ", size);
        fmt_int(b + str_len(b), tn.step + 1);
        str_cpy(b + str_len(b), " OF 5", size - str_len(b));
    } else if (tn.st == TN_DONE) {                      /* "BEFORE -37.0 AFTER +1.2" */
        str_cpy(b, "BEFORE ", size);
        tn_cents(b + str_len(b), tn.before, 1);
        str_cpy(b + str_len(b), " AFTER ", size - str_len(b));
        tn_cents(b + str_len(b), tn.after, 1);
    } else if (tn.st == TN_FAIL)
        str_cpy(b, TN_WHY[tn.why % NELEM(TN_WHY)], size);
    else
        str_cpy(b, !uh_crow ? "NO CROW" : tn.busy ? "CROW BUSY" : p < 0 ? "OSCILLATOR TO IN 1" : "", size);
    return b[0] != 0;
}

/* each audio block (tm_mod_tick): crow's settings when they changed, then each output's values due */
static void crow_tick(void)
{
    uint32_t o, tune = tn.hold != 0u;                   /* (TUNER open) */
    const tess_crow_t *s = &tessera.crow;
    cr.blk++;
    if (tune) tn.hold--;
    cr_slow = (uint8_t)tune;
    if (!tune || !uh_crow) {                            /* (TUNER left, or no crow: AUTO stops, nothing heard) */
        if (tn.st == TN_RUN) tn_end(TN_FAIL, uh_crow ? TN_W_STOP : TN_W_CROW);
        tn.p = -1;
    }
    if (!uh_crow) {                                     /* (no crow: when one comes, everything again) */
        if (cr.nt_n[0]) cr_nt_off(0);                   /* (its notes end) */
        if (cr.nt_n[1]) cr_nt_off(1);
        cr.live = 0;
        cr.stop = 0;
        memset(&ii, 0, sizeof ii);                      /* (ii: modes asked again, voices free) */
        cr_qw = cr_qr;                                  /* (what waited is for no one) */
        return;
    }
    if (!cr.live) {
        if (!(cr_any(s) || tune) || cr_room() < 16u) return;   /* (nothing set, no TUNER: nothing at all to crow) */
        { char b[16]; cr_line(b, cr_s(b, "crow.reset()")); }
        memset(&cr.was, 0, sizeof cr.was);
        memset(cr.nev, 0, sizeof cr.nev);
        cr.low = 0;
        cr.live = 1;
    }
    for (o = 0; o < TESS_CR_OUTS; o++)                  /* (an output's settings: what crow does with its lines) */
        if (s->o[o].mode == cr.was.o[o].mode && s->o[o].slew == cr.was.o[o].slew ? 1 : cr_conf_out(o))
            cr.was.o[o] = s->o[o];                      /* (FROM, RANGE, TRANSPOSE: in the values, no line) */
    if (tune && cr.was.in[0] != TN_IN) {               /* (TUNER: input 1 crow's freq; left, CROW IN's again below) */
        char b[32];
        if (cr_line(b, cr_s(b, "input[1].mode('freq'," TN_EVERY ")")))
            cr.was.in[0] = TN_IN, cr.in_mv[0] = 0, cr.in_hi[0] = 0, tn.mhz = 0, tn.p = -1, tn.nh = 0;
    }
    for (o = tune ? 1u : 0u; o < 2u; o++)
        if (s->in[o] != cr.was.in[o] && cr_conf_in(o)) cr.was.in[o] = s->in[o];
    if (tune) tn_tick();
    cr_notes();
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
        if (tn.st == TN_RUN && o == tn.out) continue;   /* (TUNER's AUTO plays it) */
        if (cr.low >> o & 1u) {                         /* (owed: before anything else) */
            if (!cr_send_volts(o, 0)) continue;
            cr.low &= (uint8_t)~(1u << o);
            cr.sent[o] = 0;
        }
        if (!c->mode) continue;
        if (c->mode == CR_ENV) {                        /* (its notes due, in order, a line each; then the dyn values) */
            char b[48], *d;
            int16_t v[4];
            for (i = 0; i < n && (int32_t)(mfx_now - cr.ev[o][i].due) >= 0; i++) {
                d = cr_volts(cr_s(cr_out(b, o), cr.ev[o][i].trig ? ".dyn.a=" : ".dyn.r="), cr.ev[o][i].mv);
                if (!cr_line(b, cr_s(cr_out(cr_s(d, " "), o), cr.ev[o][i].trig ? "(true)" : "(false)"))) break;
            }
            for (j = 0; i < n; ) cr.ev[o][j++] = cr.ev[o][i++];
            cr.nev[o] = (uint8_t)j;
            if ((uint16_t)(cr.blk - cr.at[o]) < CR_GAP) continue;
            cr.at[o] = cr.blk;
            cr_env(c, v);
            for (i = 0; i < 4u; i++) {
                if (v[i] == cr.env[o][i]) continue;
                d = cr_s(cr_out(b, o), ".dyn.");
                *d++ = "tsbd"[i];
                if (!cr_line(b, cr_volts(cr_s(d, "="), v[i]))) break;
                cr.env[o][i] = v[i];
            }
            continue;
        }
        for (i = j = 0; i < n; i++) {                   /* due: the newest value, a pulse */
            if ((int32_t)(mfx_now - cr.ev[o][i].due) < 0) { cr.ev[o][j++] = cr.ev[o][i]; continue; }
            if (cr.ev[o][i].trig == 1u) cr.trig[o] = 1;
            else mv = cr.ev[o][i].mv, cr.jump[o] |= cr.ev[o][i].trig;   /* (PITCH: one after silence, no glide) */
        }
        cr.nev[o] = (uint8_t)j;
        if (c->mode >= CR_LFO && c->mode <= CR_MOD) {
            if ((uint16_t)(cr.blk - cr.at[o]) < CR_GAP) continue;
            mv = cr_cont(c);
            if (mv == cr.sent[o] || (cr.sent[o] != CR_NONE && mv - cr.sent[o] < 3 && cr.sent[o] - mv < 3)) continue;
            cr.at[o] = cr.blk;
        }
        if (mv != CR_NONE && mv != cr.sent[o]) {
            char b[32];
            if (!(cr.jump[o] && c->slew ? cr_line(b, cr_s(cr_volts(cr_s(cr_out(b, o), "(to("), mv), ",0))"))
                                        : cr_send_volts(o, mv))) {   /* (no room: a gate's edge waits, a value again) */
                if (c->mode == CR_PITCH || c->mode == CR_GATE) cr_ev(o, mv, cr.jump[o] ? 2u : 0u, 0);
                cr.jump[o] = 0;
                continue;
            }
            cr.sent[o] = (int16_t)mv;
        }
        cr.jump[o] = 0;
        if (cr.trig[o]) {
            char b[16];
            if (cr_line(b, cr_s(cr_out(b, o), "()"))) cr.trig[o] = 0;
        }
    }
    ii_tick();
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
static const char *cr_after(const char *l, const char *k)   /* l just past k's first time in it (0: not in it) */
{
    for (; *l; l++) {
        uint32_t i = 0;
        while (k[i] && l[i] == k[i]) i++;
        if (!k[i]) return l + i;
    }
    return 0;
}
static uint32_t cr_mhz(const char *p)                   /* "439.98727416992" as mHz (0: none, "1e-05", "inf") */
{
    uint32_t v = 0, f = 100u;
    if (*p < '0' || *p > '9') return 0;
    while (*p >= '0' && *p <= '9') if ((v = v * 10u + (uint32_t)(*p++ - '0')) > 99999u) return 0;
    v *= 1000u;
    if (*p == '.')
        for (p++; *p >= '0' && *p <= '9'; p++, f /= 10u) v += (uint32_t)(*p - '0') * f;
    return *p == 'e' || *p == 'E' ? 0u : v;
}
/* one of crow's lines: ^^stream(n,v), ^^change(n,s), ^^scale(n,{index=i,octave=o,note=s,volts=v}), ^^freq(1,hz) */
static void cr_parse(const char *l)
{
    uint32_t i, ch, st = l[2] == 's';
    static const char *const W[2] = {"^^change(", "^^stream("};
    const char *o = cr_after(l, ",octave="), *n = cr_after(l, ",note=");
    if (l[0] == 'e' && cr_after(l, "event queue full") == l + 16) {   /* (crow behind: TUNER says so) */
        tn.busy = (uint16_t)TN_BLK(3000u);
        return;
    }
    if (l[0] == '^' && l[1] == '^' && (o = cr_after(l, "^^freq(1,")) == l + 9) {   /* (TUNER) */
        tn.mhz = cr_mhz(o);
        tn.rd++;
        return;
    }
    o = cr_after(l, ",octave=");
    if (l[0] == '^' && l[1] == '^' && l[2] == 's' && l[3] == 'c' && o && n && (ch = (uint32_t)(l[8] - '1')) < 2u) {
        cr.in_nt[ch] = (int16_t)clamp(cr_num(o) / 1000 * 12 + cr_num(n) / 1000, -127, 127);   /* (chromatic) */
        cr.in_seq[ch]++;
        return;
    }
    for (i = 0; W[st][i]; i++) if (l[i] != W[st][i]) return;
    ch = (uint32_t)(l[i] - '1');
    if (ch > 1u || l[i + 1] != ',') return;
    if (st) { cr.in_mv[ch] = (int16_t)clamp(cr_num(l + i + 2), -10000, 10000); return; }
    st = l[i + 2] == '1';
    if (st) cr.in_rise[ch]++;                           /* (a gate's rising edge: NOTE on the other input. Every
                                                         * ^^change(n,1) is one: crow's detector says 1 only after a 0,
                                                         * so a 1 with in_hi still set means the 0 was lost on the way
                                                         * (crow's USB text can be overwritten in flight, or a read
                                                         * called off), and waiting for it lost this gate too) */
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

/* MIDI SETUP > CROW, OCT- held, KNOB 1 SET: the four outputs' MODE and FROM filled at once, from the selected track A
 * and the next, B (their SLEW, RANGE, TRANSPOSE kept): an action, nothing saved but the outputs it sets (older firmware
 * reads them as any). Each detent the next choice, live; back at -- the outputs as they were before the first; OCT- let
 * go keeps them (pid.c page_tx: the knob shows -- again) */
enum { CRS_NONE, CRS_2V, CRS_2VENV, CRS_4G, CRS_CLK, CRS_N };
static const char *const CRS_NAME[CRS_N] = {"--", "2 VOICE", "2V ENV", "4 GATE", "CLK RST"};
static const param_desc_t CRS_DESC = PE("SET", CRS_NAME, 0);
static struct { tess_crout_t was[TESS_CR_OUTS]; int16_t pos; } crs;
static const param_desc_t *crow_set_desc(int16_t *pos) { *pos = crs.pos; return &CRS_DESC; }   /* (pid.c page_tx_desc) */
static void crow_set_end(void) { crs.pos = CRS_NONE; }
static void crow_set(int32_t v)
{
    static const uint8_t MODE[CRS_N][TESS_CR_OUTS] = {{0}, {CR_PITCH, CR_GATE, CR_PITCH, CR_GATE},
        {CR_PITCH, CR_ENV, CR_PITCH, CR_ENV}, {CR_GATE, CR_GATE, CR_GATE, CR_GATE}, {CR_CLOCK, CR_RESET, CR_CLOCK, CR_CLOCK}};
    static const uint8_t SRC[CRS_N][TESS_CR_OUTS] = {{0}, {0, 0, 1, 1}, {0, 0, 1, 1}, {0, 1, 2, 3}, {2, 0, 0, 1}};   /* (a
                                                         * track after A; CLOCK: 1/16, 1/4, 1/8) */
    tess_crout_t *c = tessera.crow.o;
    uint32_t a = song.sel % TESSERA_TRACKS, o;
    v = clamp(v, 0, CRS_N - 1);
    if (!crs.pos) memcpy(crs.was, c, sizeof crs.was);
    crs.pos = (int16_t)v;
    if (!v) { memcpy(c, crs.was, sizeof crs.was); return; }
    for (o = 0; o < TESS_CR_OUTS; o++) {
        c[o].mode = MODE[v][o];
        c[o].src = (uint8_t)(MODE[v][o] == CR_CLOCK || MODE[v][o] == CR_RESET ? SRC[v][o] : (a + SRC[v][o]) % TESSERA_TRACKS);
    }
}

/* FX > CROW: what the output picked takes as its FROM (params.c F_CRSRC): 0 none, 1 a track, 2 a mod, 3 a division,
 * 4 when (RESET) */
static uint32_t crow_src_kind(void)
{
    uint32_t m = tessera.crow.o[tessera.cr_sel % TESS_CR_OUTS].mode;
    return m == CR_MOD ? 2u : m == CR_CLOCK ? 3u : m == CR_RESET ? 4u : m ? 1u : 0u;
}
