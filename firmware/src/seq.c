/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Keyboard, scale, arpeggiator, sequencer and transport.
 * Everything here runs in the audio ISR, once per CTL-sample block, and
 * ends in trk_note_on / trk_note_off: engines never see where a note came from.
 * Four tracks, one transport: every track's pattern loops on its own LEN / DIV /
 * SWING / GATE (polymeter). The keys play the selected track; MIDI IN by GLO > SYSTEM ROUT (G_ROUTE):
 * CH1-4 (0), CH5-8 (2), CH9-12 (3), CH13-16 (4) map only their four channels to tracks 1..4;
 * SEL (1) maps every channel to the selected track. Their CC1 (mod wheel), CC11 (expression) and
 * channel aftertouch go to the same track's modulation matrix (mod.c; the selected track: the one selected then).
 * A note into an armed track (song.rec) while
 * the transport runs preserves its original onset and independent held length
 * (recording.c). The STEP overview uses nearby steps and ties; optional P_RECQ
 * quantizes the newly captured onsets when recording ends. With the ARP on, the notes the arp
 * plays are recorded, not the keys held (what plays back is what was heard). A key or MIDI note plays a
 * chord when the track's CHRD is on (chord.c): its notes go through the same input as so many keys. */
#define KB_SILENT 255u
static volatile uint8_t kb_asleep;
static volatile uint8_t kb_remote;      /* SIM CONTROL (ui_input.c sim_enter): the keys play the web simulator only */
static uint32_t kb_prev;
static uint8_t kb_note[27], kb_trk[27];  /* per key: the note it started and on which track */
static uint8_t last_note = 60;
/* Stage's played notes, after scale/chord mapping. The ISR owns the held bits per
 * track; each track's last complete voicing survives release, including a tap between UI frames. */
static uint32_t live_held[NTRK][4], live_last[NTRK][4];
static uint8_t live_velocity[NTRK][128] __attribute__((section(".pool")));
static volatile uint8_t transport_req;   /* 1 start, 2 stop, 3 restart, 4 from MAP's phrase (from the UI) */
/* audio ISR -> the UI's STEP entry (ui_input.c seq_midi_events): the edges of the notes MIDI plays, with the track and
 * the pitch they went to (after the scale layout and the chord), so the UI never guesses after a change */
#define STEP_MIDI_Q 64u
static uint32_t step_midi_q[STEP_MIDI_Q];
static volatile uint32_t step_midi_w, step_midi_r;
static volatile uint8_t step_midi_overflow;
static void step_midi_edge(uint32_t track, uint32_t pitch, uint32_t on, uint32_t ch, uint32_t src)
{
    uint32_t w = step_midi_w;
    if (!song.seq_mode)
        return;
    if (w - step_midi_r >= STEP_MIDI_Q) {
        step_midi_overflow = 1;
        return;
    }
    step_midi_q[w % STEP_MIDI_Q] = (track << 8) | pitch | (on << 10) | (ch << 12) | (src << 16);
    RING_PUBLISH();
    step_midi_w = w + 1u;
}
static volatile uint8_t panic_req;       /* bit per track: release every sounding note (preset / engine change) */
static volatile uint8_t midi_hint;       /* MIDI IN played track n - 1, which is not the selected one (the UI says so) */

static uint32_t trk_index(const track_t *t) { return (uint32_t)(t - trk); }


static int drum_track(const track_t *t) { return ENGINES[eng_idx(t->eng_req)] == &ENG_DRUM; }
#if TESS_OXI && !TESSERA_MIDI_ONLY
/* KEY TRNS (Cosmati, the Daisy: midi_control.c sets it): every track but the drums and ATLAS, a generator's notes in
 * tessera.c tess_trn, a STEP track's in seq_advance (Tessera MIDI: midi_out.c, on its MIDI OUT) */
static int32_t oxi_ktrn(const track_t *t, uint32_t tr)
{
    return tr < TESSERA_TRACKS && !drum_track(t) && tessera.mode[tr] != TESS_ENG_GRIDS ? song.g[G_KTRN] : 0;
}
#endif
static void midi_out_key(const track_t *t, uint32_t note, uint32_t vel);   /* midi_out.c */
static void midi_out_start(void);
static void midi_out_stop(void);
static void midi_out_clock(uint32_t n, uint32_t beat);

static void live_note_on(const track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t i, k = trk_index(t);
    if (drum_track(t))
        return;
    live_held[k][note >> 5] |= 1u << (note & 31u);
    live_velocity[k][note] = (uint8_t)vel;
    for (i = 0; i < 4u; i++)
        live_last[k][i] = live_held[k][i];
}

/* the 27 keys from F: black or white, and the key's place among the keys of its colour (white 0..15, black
 * 0..10). The DRUM grid: white keys are steps, black keys 1..8 lanes, 9 ACC, 10 / 11 the page */
static int key_black(uint32_t k) { return (int)((0x54Au >> ((k + 5u) % 12u)) & 1u); }
static uint32_t key_place(uint32_t k)
{
    uint32_t i, n = 0;
    for (i = 0; i < k; i++)
        n += (uint32_t)(key_black(i) == key_black(k));
    return n;
}
enum { GK_ACC = NLANE, GK_PGDN, GK_PGUP };       /* black keys 9..11 on the grid */

static uint32_t scale_mask(const track_t *t)
{
    const micro_scale_t *s = micro_scale(t);
    if (s) { /* approximate pitch classes for the keyboard LEDs only */
        uint32_t mask = 0;
        for (uint32_t i = 0; i < s->count; i++)
            mask |= 1u << ((s->pitch[i] + 5000) / 10000 % 12);
        return mask;
    }
    if (uscale_on()) return uscale_on();            /* (a USER scale stands for SCL, uscale.h) */
    return SCALE_MASK[clamp(t->p[P_SCALE], 0, SCALE_LEGACY - 1)];
}

static uint32_t scale_count(const track_t *t)
{
    if (micro_scale(t)) return micro_scale(t)->count;
    uint32_t mask = scale_mask(t), count = 0;
    while (mask) {
        count += mask & 1u;
        mask >>= 1;
    }
    return count;
}

static int32_t mpc_degree(const track_t *t) { return clamp(t->p[P_MPCDEG], 1, (int32_t)scale_count(t)); }

/* scale degree `degree` from C4 (0 = the ROOT above C4) in the track's scale, + offset semitones and TRN. strict: a
 * note off the MIDI range is silent (else clamped). Scales of 5, 6, 8 or 12 notes repeat no degree */
static uint32_t scale_degree_map(const track_t *t, int32_t degree, int32_t offset, int strict)
{
    if (micro_active(t)) return micro_degree_map(t, degree, offset, strict);
    uint32_t mask = scale_mask(t), i;
    int32_t count = (int32_t)scale_count(t), oct, n;
    oct = degree / count;
    degree %= count;
    if (degree < 0) {
        degree += count;
        oct--;
    }
    for (i = 0; i < 12u; i++)
        if ((mask >> i) & 1u) {
            if (!degree)
                break;
            degree--;
        }
    n = 60 + t->p[P_ROOT] + 12 * oct + (int32_t)i + offset + t->p[P_TRANS];
    if (strict && (n < 0 || n > 127))
        return KB_SILENT;
    return (uint32_t)clamp(n, 0, 127);
}

/* the scale degree each white key walks to (WHITE, MPC on the keys, HARM), -1 a black key */
static const int8_t KB_DEGREE[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
/* note n (a key's or a MIDI note) through the WHITE / ALL layouts. WHITE (and MPC on the keys): the white keys walk
 * the scale from C4 = ROOT, the black keys are silent. ALL: every key the next degree of the scale */
static uint32_t scale_map(const track_t *t, int32_t n, int32_t offset)
{
    const int8_t *DEGREE = KB_DEGREE;
    int32_t degree;
    if (t->p[P_QUANT] == Q_ALL || (t->p[P_QUANT] == Q_OFF && micro_active(t)))   /* (OFF microtonal: each key a degree) */
        return scale_degree_map(t, n - 60, offset, 1);
    if (t->p[P_QUANT] == Q_WHITE || t->p[P_QUANT] == Q_MPC) {
        if ((degree = DEGREE[n % 12]) < 0)
            return KB_SILENT;
        return scale_degree_map(t, degree + (n / 12 - 5) * 7, offset, 0);
    }
    return (uint32_t)clamp(n + offset + t->p[P_TRANS], 0, 127);
}

/* 1 while SCALES is up with a USER scale picked (ui_input.c): the keys edit the scale, so each plays its own note,
 * unquantized, and lights by it (#559) */
static uint8_t kb_chrom;
static uint32_t kb_map(const track_t *t, uint32_t k)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];   /* (the engine it switches to) */
    int32_t n;
    if (e->keys && (n = e->keys(t, k)) >= 0)           /* the engine's own key map (GM kit, slices) */
        return (uint32_t)n;
    n = 53 + (int32_t)k;
    if (kb_chrom)
        return (uint32_t)clamp(n + 12 * song.octave, 0, 127);
    if (t->p[P_QUANT] == Q_HARM && !micro_active(t)) {   /* HARM: the white keys count the scale from C4 as WHITE does,
                                                          * each degree the CHORD track's chord's next note (tessera.c) */
        if (KB_DEGREE[n % 12] < 0)
            return KB_SILENT;
        n = tessera_harm_degree(t, KB_DEGREE[n % 12] + (n / 12 - 5) * 7);
        return (uint32_t)clamp(n + 12 * song.octave + t->p[P_TRANS], 0, 127);
    }
    if (t->p[P_QUANT] == Q_SNAP || Q_CHORDS(t->p[P_QUANT])) {   /* SNAP: every key, rounded down to the scale; CHRD
                                                                 * (and HARM microtonal): then to the nearest note of
                                                                 * the CHORD track's chord */
        uint32_t pcs = Q_CHORDS(t->p[P_QUANT]) ? tessera_chord_pcs() : 0u;
        if (micro_active(t)) {
            uint32_t note = micro_snap(t, n + t->p[P_TRANS]);
            return note == KB_SILENT ? note : micro_degree_map(t, (int32_t)note - 60, 12 * song.octave, 1);
        }
        uint32_t mask = scale_mask(t), guard = 12;
        n += 12 * song.octave + t->p[P_TRANS];
        while (guard-- && !((mask >> (uint32_t)((n - t->p[P_ROOT] + 120) % 12)) & 1u))
            n--;
        return pcs ? tessera_chord_snap(pcs, n) : (uint32_t)clamp(n, 0, 127);
    }
    return scale_map(t, n, 12 * song.octave);
}

/* a MIDI note into track t: WHITE and ALL map it as the keys (without the octave buttons), MPC plays the 16 pads of
 * an MPC's Bank H (MIDI 20..35, H01..H16 of MPC Sample's default map; any other note is silent, kits too) as
 * successive degrees of the scale, pad H02 on degree DEG. Kits and slices keep their own note map. KB_SILENT: none */
static uint32_t midi_map(const track_t *t, uint32_t note)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    if (t->p[P_QUANT] == Q_MPC && (note < 20u || note > 35u))
        return KB_SILENT;
    if (e->keys && e->keys(t, 0) >= 0)
        return note;
    if (t->p[P_QUANT] == Q_MPC)
        return scale_degree_map(t, (int32_t)note - 21 + mpc_degree(t) - 1, 12 * song.octave, 1);
    if (t->p[P_QUANT] == Q_WHITE || t->p[P_QUANT] == Q_ALL)
        return scale_map(t, (int32_t)note, 0);
    if (micro_active(t) && (t->p[P_QUANT] == Q_SNAP || Q_CHORDS(t->p[P_QUANT])))
        return micro_snap(t, (int32_t)note + t->p[P_TRANS]);
    if (t->p[P_QUANT] == Q_HARM && tessera_chord_pcs())   /* HARM: its degree of the scale counted into that chord */
        return (uint32_t)tessera_harm_note(t, (int32_t)note);
    if (t->p[P_QUANT] == Q_CHRD && tessera_chord_pcs())   /* CHRD: to the nearest note of the CHORD track's chord */
        return tessera_chord_snap(tessera_chord_pcs(), (int32_t)note);
    return note;
}

#include "chord.c"

/* ------------------------------------------------------------- arp --- */
/* bit tr: track tr's HOLD chord was stopped by the external transport (seq_stop): it waits for Start / Continue or a
 * new key. Any other latched chord plays on at the local tempo while the transport is stopped, as held keys do */
static uint8_t arp_wait;
#if TESS_ARP_X
static uint8_t ar_spos[NTRK];                   /* arp_tm.c: the arp step next */
static uint32_t ar_skip[NTRK];                  /* .. the rests since the note order began (arp_idx counts them too:
                                                 * SWG alternates on every step) */
static void arp_restart(track_t *t, uint32_t tr)   /* the order and the arp steps from the top (not the time) */
{
    t->arp_idx = 0xFFFFFFFFu;
    ar_skip[tr] = 0;
    ar_spos[tr] = 0;
}
#endif
static void arp_add(track_t *t, uint32_t note)
{
    uint32_t i;
#if TESS_ARP_X
    uint32_t tr = trk_index(t);
    if (tr < TESSERA_TRACKS && tessera.ar[tr].restart == TESS_AR_CHORD && t->nheld && t->arp_phys) {
        for (i = 0; i < t->nheld && t->held[i] != note; i++) {}
        if (i == t->nheld) arp_restart(t, tr);          /* RESTART CHORD: a new note, the order from the top */
    }
#endif
    arp_wait &= (uint8_t)~(1u << trk_index(t));
    if (t->p[P_AHOLD] && t->arp_phys == 0u)
        t->nheld = 0;                               /* new chord replaces the latched one */
    t->arp_phys++;                                  /* every key-down: arp_remove counts every key-up */
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] == note)
            return;                                 /* repeated note-on: not a new note */
    if (t->nheld < 16u)
        t->held[t->nheld++] = (uint8_t)note;
    if (t->nheld == 1u) {
        t->arp_pos = 0xFFFFFFF;                     /* fire on this block */
        t->arp_idx = 0xFFFFFFFFu;
#if TESS_ARP_X
        arp_restart(t, trk_index(t));
#endif
    }
}

static int arp_runs(uint32_t i) { return trk[i].arp_phys || (trk[i].nheld && !((arp_wait >> i) & 1u)); }

static void arp_remove(track_t *t, uint32_t note)
{
    uint32_t i, k = 0;
    if (t->arp_phys)
        t->arp_phys--;
    if (t->p[P_AHOLD])
        return;
    for (i = 0; i < t->nheld; i++)
        if (t->held[i] != note)
            t->held[k++] = t->held[i];
    t->nheld = (uint8_t)k;
}

static void rec_note(track_t *t, uint32_t note, uint32_t vel);
static void rec_release(track_t *t, uint32_t note);
static volatile uint32_t seq_erase_request, seq_erase_generation;
static uint32_t seq_erase_transport;
static uint8_t seq_erase_seen[NTRK];
static volatile uint16_t seq_erase_button;
static int seq_erase_active(const track_t *t);
static int rec_on(const track_t *t) { return (((song.rec & ~song.rec_wait) >> trk_index(t)) & 1u) && song.playing && !chain.running; }

#include "motion.c"

static void arp_off(track_t *t)                  /* the sounding arp note ends (a recorded one too) */
{
    if (!recording_owns(t, t->arp_note)) trk_note_off(t, t->arp_note);
    if (rec_on(t))
        rec_release(t, t->arp_note);
    t->arp_note = 0;
}

/* n and gate_n: sample time (INT), musical units (MIDI); a stopped external
 * transport uses real time converted to musical units for a tapped note's gate. */
static volatile uint32_t beat_pos, beat_n;      /* clock units into the beat, beat of the bar (0..3) */
static volatile uint32_t bar_n;                  /* bars since PLAY (seq_phase: the slowest DIV is 4 bars) */
/* CLOCK (cord.c, cord.h CK_CLOCK): clk_trk bit tr, track tr has a live CLOCK cord; pend, an edge is waiting for its step
 * (taken once the step has lasted its DIV); was, it was clocked last block (seq_grid_tick) */
static uint8_t cord_clk_trk, cord_clk_pend, cord_clk_was, cord_clk_new;   /* new: stepped at PLAY this block: deaf to edges */
static void cord_clock_hit(uint32_t tr);
static void cord_hold_note(uint32_t tr);
static int seq_clocked(const track_t *t)               /* a generator track stepped by its CLOCK cord, not its DIV */
{
    uint32_t k = trk_index(t);
    return k < TESSERA_TRACKS && ((cord_clk_trk >> k) & 1u) && tessera.mode[k] != TESS_ENG_OFF;
}
static uint32_t seq_period_was[NTRK];            /* each track's step length last block (0: from PLAY) */
/* a step's condition (SC_*) against its track's pass (t->seq_pass: 0 the first since PLAY, a pattern change or a song's
 * section). seq_fill: FILL held (the GLO layer's E4, ui_layer.c) */
static uint8_t seq_fill;
static volatile uint8_t seq_fill_mod;            /* FILL held by a mod (cord.c cord_fill_tick) */
static int seq_cond_met(const track_t *t, const step_t *s)
{
    static const uint8_t AB[SC_COUNT][2] = {{0, 1}, {1, 2}, {2, 2}, {1, 3}, {2, 3}, {3, 3}, {1, 4}, {2, 4}, {3, 4}, {4, 4},
                                            {1, 8}, {8, 8}};
    uint32_t c = step_cond(s), pass = t->seq_pass;
    switch (c) {
    case SC_OFF: return 1;
    case SC_FILL: return seq_fill || seq_fill_mod;
    case SC_NFILL: return !seq_fill && !seq_fill_mod;
    case SC_FIRST: return !pass;
    case SC_NFIRST: return pass != 0u;
    default: return pass % AB[c][1] == AB[c][0] - 1u;
    }
}
#if TESS_OXI
/* PRE / !PRE (core.h SF_PRE): bit per track, its last step with a condition of its own played (cleared at PLAY) */
static uint8_t seq_pre;
static int seq_cond_step(const track_t *t, const step_t *s)
{
    uint32_t k = trk_index(t) % NTRK;
    int ok;
    if (s->flags & SF_PRE) return (int)(((seq_pre >> k) ^ step_cond(s)) & 1u);
    ok = seq_cond_met(t, s);
    if (step_cond(s)) seq_pre = (uint8_t)(ok ? seq_pre | 1u << k : seq_pre & ~(1u << k));
    return ok;
}
/* RANDOM (core.h STEP_RND): the note step s plays this time, one of its notes, or with one note one of the scale's
 * from it up to the octave (its own too) */
static uint8_t seq_rnd_note(const track_t *t, const step_t *s)
{
    uint32_t r = rng(), mask = scale_mask(t), d, n = 0, root = (uint32_t)(t->p[P_ROOT] % 12 + 12);
    if (s->n > 1u) return s->note[r % s->n];
    for (d = 0; d < 12u; d++) n += mask >> ((s->note[0] + d + 24u - root) % 12u) & 1u;
    for (r = n ? r % n : 0u, d = 0; n && d < 12u; d++)
        if ((mask >> ((s->note[0] + d + 24u - root) % 12u) & 1u) && !r--)
            return (uint8_t)(s->note[0] + d > 127u ? s->note[0] : s->note[0] + d);
    return s->note[0];
}
#endif
static uint32_t seq_lag;                         /* the first block after PLAY: the tracks' step 0 starts after it */
/* clock units since the last 4-bar line from PLAY: every DIV's grid divides it */
static uint32_t seq_phase(uint32_t beat) { return (((bar_n & 3u) << 2) + beat_n) * beat + beat_pos; }
static uint8_t seq_swing_was[NTRK];              /* each track's SWING last block (track_swing) */
static uint32_t seq_slip[NTRK];                  /* samples the step playing lasts longer (seq_grid_place) */
/* DIV, tempo or SWING changed while playing: the step playing moves onto the grid from PLAY, so the track stays in time
 * with the others (it kept the old step's offset before, until the next PLAY). done: its share played (Q16). Straight:
 * just past a line with the step more than half done, it is due and plays now. Swung, an even step starts on a line
 * and an odd one SWING's offset after the next (swing_step_len): the pair of lines nearer where the step was is taken;
 * past the step's end there it plays now, before its start it lasts that much longer */
static void seq_grid_place(track_t *t, uint32_t period, uint32_t done)
{
    uint32_t k = trk_index(t), len = swing_step_len(t, period, SEQ_D(t).slot);
    uint32_t ph = (seq_phase(seq_beat_samples()) % period + period - seq_lag % period) % period;
    int32_t sw = (int32_t)swing_step_len(t, period, 0) - (int32_t)period, pair = 2 * (int32_t)period;
    int32_t start = (SEQ_D(t).slot & 1u) ? (int32_t)period + sw : 0, a = (int32_t)ph, d, x, y;
    seq_slip[k] = 0;
    if (!sw) {
        t->seq_pos = ph + (done >= 32768u && ph < period / 2u ? len : 0u);
        return;
    }
    d = start + (int32_t)(((uint64_t)len * done) >> 16);   /* (where the step was, in the pair) */
    x = ((a - d) % pair + pair) % pair;
    y = ((a + (int32_t)period - d) % pair + pair) % pair;
    if ((y < pair - y ? y : pair - y) < (x < pair - x ? x : pair - x)) a += (int32_t)period;
    d = ((a - start) % pair + pair) % pair;               /* (the place in the step: past the gap's middle, early) */
    if (d >= (int32_t)len + (pair - (int32_t)len) / 2) {
        seq_slip[k] = (uint32_t)(pair - d);
        t->seq_pos = 0;
    } else t->seq_pos = (uint32_t)d;
}
/* An ARP track's TWEAK (SHIFT, HUMAN) and its tosses (RANDOM's order, PROB) from the track's SEED, so an arpeggio
 * replays from PLAY as everything else does (seq_sub.c's streams; arp_draws back to 0 at PLAY) */
static uint32_t seq_hum_draw(uint32_t tr, uint32_t n, uint32_t salt);   /* (seq_sub.c) */
static int32_t cord_tess_get(uint32_t tr, uint32_t x);                  /* (cord.c) */
static void cord_seq_begin(void), cord_seq_end(void);                  /* (cord.c: CK_SEQ, around seq_advance) */
static uint32_t arp_draws[NTRK];
static uint32_t arp_rand(const track_t *t, uint32_t salt)
{
    uint32_t tr = trk_index(t);
    return tr < TESSERA_TRACKS ? seq_hum_draw(tr, arp_draws[tr]++, salt) : rng();
}
#if !TESS_ARP_X
/* RND1's order: one shuffle of the note list from the track's SEED and the notes themselves, kept while they stay the
 * same (a held note added or let go, OCT, ORDER or the SEED turned: a new one). The same notes on the same SEED
 * shuffle the same way, so PLAY replays it. */
static uint8_t arp_once[NTRK][64];
static uint32_t arp_once_key[NTRK];
static void arp_shuffle_once(const track_t *t, uint32_t *list, uint32_t len)
{
    uint32_t tr = trk_index(t), key = 0x811C9DC5u ^ len, i, j;
    uint32_t tmp[64];
    if (tr >= NTRK) return;
    if (tr < TESSERA_TRACKS) key ^= (uint32_t)tessera.seed[tr] << 8;   /* (a new SEED: a new order) */
    for (i = 0; i < len; i++) key = (key ^ list[i]) * 0x01000193u;
    if (!key) key = 1u;
    if (key != arp_once_key[tr]) {                     /* a Fisher-Yates over the positions */
        for (i = 0; i < len; i++) arp_once[tr][i] = (uint8_t)i;
        for (i = len; i > 1u; i--) {
            uint8_t x;
            j = (tr < TESSERA_TRACKS ? seq_hum_draw(tr, i, 0x524E31u ^ key) : rng()) % i;
            x = arp_once[tr][i - 1u]; arp_once[tr][i - 1u] = arp_once[tr][j]; arp_once[tr][j] = x;
        }
        arp_once_key[tr] = key;
    }
    for (i = 0; i < len; i++) tmp[i] = list[arp_once[tr][i]];
    for (i = 0; i < len; i++) list[i] = tmp[i];
}
#endif
static void cap_gen(const track_t *t, uint32_t note, uint32_t vel, uint32_t dur);
#if TESS_ARP_X
#include "arp_tm.c"                                 /* the 8-track builds' arp: FAST, the arp steps, more MODEs, FROM */
#else
static void arp_step(track_t *t, uint32_t n, uint32_t gate_n)
{
    uint32_t period, cnt, list[64], len = 0, i, j, o;
    int32_t sw;
    if (t->arp_note) {
        if (t->arp_off <= gate_n)
            arp_off(t);
        else
            t->arp_off -= gate_n;
    }
    if (!t->p[P_AMODE] || !t->nheld) {
        if (!t->nheld && t->arp_note)
            arp_off(t);
        return;
    }
    period = seq_div_samples((uint32_t)t->p[P_ARATE]);
    sw = t->p[P_ASWING] * (int32_t)period / 250;
    t->arp_pos += n;
    for (;;) {
        if (t->arp_pos < period + (uint32_t)((t->arp_idx & 1u) ? sw : -sw) && t->arp_pos != 0xFFFFFFF + n)
            return;
        if (t->arp_pos >= 0xFFFFFFFu)
            t->arp_pos = 0;
        else                                           /* (the residue carried on every clock: no drift) */
            t->arp_pos -= period + (uint32_t)((t->arp_idx & 1u) ? sw : -sw);
        /* build the note list: held notes (sorted or as played) over OCT octaves */
        len = 0;
        for (i = 0; i < t->nheld; i++)
            list[i] = t->held[i];
        cnt = t->nheld;
        if (!t->p[P_AORDER] && t->p[P_AMODE] != 5)     /* (ORD: always as pressed) */
            for (i = 1; i < cnt; i++)
                for (j = i; j > 0 && list[j - 1] > list[j]; j--) {
                    uint32_t x = list[j];
                    list[j] = list[j - 1];
                    list[j - 1] = x;
                }
        for (o = 0; o < (uint32_t)t->p[P_AOCT]; o++)
            for (i = 0; i < cnt && len < 64u; i++)
                if (micro_active(t)) {
                    uint32_t note = micro_degree_map(t, (int32_t)list[i] - 60 + (int32_t)scale_note_period(t) * (int32_t)o, 0, 1);
                    if (note < 128u) list[len++] = note;
                } else {
                    list[len++] = clamp((int32_t)list[i] + 12 * (int32_t)o, 0, 127);
                }
        if (!len) return;
        if (t->p[P_AMODE] == 6) { list[0] = t->held[t->nheld - 1u]; len = 1; } /* REPEAT: last played note, no octave traversal */
        if (t->p[P_AMODE] == 8) arp_shuffle_once(t, list, len);   /* RND1: one shuffle, then played as UP */
        t->arp_idx++;
        switch (t->p[P_AMODE]) {
        case 2:
            j = len - 1u - t->arp_idx % len;
            break;
        case 3: {
            uint32_t cyc = len > 1u ? 2u * len - 2u : 1u, k = t->arp_idx % cyc;
            j = k < len ? k : cyc - k;
            break;
        }
        case 4:
            j = arp_rand(t, 0x41524Fu) % len;
            break;
        case 7: {                                       /* DNUP: down, then up; the ends once (as UPDN) */
            uint32_t cyc = len > 1u ? 2u * len - 2u : 1u, k = t->arp_idx % cyc;
            j = k < len ? len - 1u - k : k - (len - 1u);
            break;
        }
        default:
            j = t->arp_idx % len;
            break;
        }
        if (t->arp_note)
            arp_off(t);
        if ((uint32_t)(arp_rand(t, 0x415250u) & 127u) <= (uint32_t)t->p[P_APROB]) {
            uint32_t tr = trk_index(t), vel = 100u, cut = 0;
            int32_t note = (int32_t)list[j];
            if (tr < TESSERA_TRACKS) {                  /* TWEAK: SHIFT in semitones; HUMAN: velocity +-HUMAN/5, up to
                                                         * HUMAN/2 % off the gate (as a STEP track's, seq_sub.c) */
                uint32_t h = (uint32_t)cord_tess_get(tr, TX_TW_HUMAN);
                note += cord_tess_get(tr, TX_TW_SHIFT);
                if (h) {
                    uint32_t x = seq_hum_draw(tr, arp_draws[tr], 0x415248u), jv = h / 5u;   /* (its own draw: the notes stay) */
                    vel = (uint32_t)((int32_t)vel + (int32_t)((x & 0xFFFFu) % (2u * jv + 1u)) - (int32_t)jv);
                    cut = (x >> 16) % (h / 2u + 1u);
                }
            }
            t->arp_note = (uint8_t)clamp(note, 0, 127);
            if (tr < TESSERA_TRACKS && tessera.mode[tr] == TESS_ENG_OFF) tessera.last_note[tr] = t->arp_note;   /* (NOTE mod) */
            t->arp_off = period * (uint32_t)t->p[P_AGATE] / 128u * (100u - cut) / 100u;
            if (rec_on(t))
                rec_note(t, t->arp_note, vel);           /* recording: what the arp plays */
            trk_note_on(t, t->arp_note, vel);
            {   /* Capture: what the arp plays, so REC held prints it (issue #530; its gate in 1/256 of a step) */
                uint32_t sp = seq_div_samples((uint32_t)t->p[P_SDIV]);
                cap_gen(t, t->arp_note, vel, sp ? (uint32_t)((uint64_t)t->arp_off * 256u / sp) : 256u);
            }
        }
        /* A recovered clock burst may cross several ARP steps. Consume them all
         * and retain the residual phase, just as the sequencer does. */
        if (t->arp_note) {
            if (t->arp_off <= t->arp_pos) arp_off(t);
            else t->arp_off -= t->arp_pos;
        }
    }
}

#endif
static void arp_tick(track_t *t, uint32_t n) { arp_step(t, n, n); }

/* -------------------------------------------------------- note input --- */
/* the length of step idx in samples: SWING (the track's + the global, at most 100) makes the even steps longer
 * and the odd ones shorter, so every odd step starts late */
static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t idx)
{
    return seq_clocked(t) ? period : swing_step_len(t, period, idx);   /* core.h: own + global, at most 100 (CLOCK: none) */
}

#include "recording.c"

/* Capture: every note played (keys, MIDI, a chord's notes) while the transport runs and its track is not recording,
 * with its place: the steps the track has entered since PLAY (cap_step) and the 1/256 of the step, as recording.c
 * keeps them. A ring of 8-byte events (RAM is the audio arena's: kept small); REC held writes the selected track's last
 * bars into its pattern (ui_input.c capture_take). Durations in 1/256 of a step; tr bit 7: still held. 256 events:
 * the four tracks share the ring, and with 128 a busy project's print of 64 steps came out short */
#define CAP_N 256u
typedef struct { uint16_t step, dur; uint8_t on, note, vel, tr; } cap_ev_t;
static cap_ev_t cap_ev[CAP_N];
static uint32_t cap_w, cap_from;                /* events written; the first of this run of the transport */
static uint16_t cap_step[NTRK];                 /* the step playing, counted from PLAY (65535 before the first) */
static uint32_t seq_run_step[NTRK];             /* the same, not wrapping: a generator joining (tessera.c tess_join) */
#if TESSERA_MIDI_ONLY
/* PATTERNS' sheet, CHANGE ON (Tessera MIDI, OXI style): a pattern picked while playing starts at the end of the loop
 * playing (LOOP, as always), on the next bar line (BAR) or on the next phrase line (PHRASE: FORM's PHRASE bars), the
 * lines counted from PLAY in the track's own steps (tessera.c tess_steps_per_bar). The device's (settings_persist.c) */
enum { PQ_LOOP, PQ_BAR, PQ_PHRASE, PQ_N };
static uint8_t settings_pat_q;
static uint32_t fc_bars(void);                          /* (form_chain.c) */
static uint32_t tess_steps_per_bar(const track_t *t);   /* (tessera.c) */
static int seq_pat_line(const track_t *t, uint32_t k)   /* 1: track k's new step may start the pattern waiting */
{
    uint32_t n;
    if (settings_pat_q % PQ_N == PQ_LOOP) return !SEQ_D(t).slot;
    n = tess_steps_per_bar(t) * (settings_pat_q % PQ_N == PQ_PHRASE ? fc_bars() : 1u);
    return !((seq_run_step[k] + 1u) % (n ? n : 1u));
}
#endif
static uint32_t cap_frac(const track_t *t)      /* RECORD_UNIT fraction of the step playing */
{
    uint32_t span = step_samples(t, seq_div_samples((uint32_t)t->p[P_SDIV]), SEQ_D(t).slot);
    uint32_t on = t->seq_pos >= 0x7FFFFFFFu || !span ? 0u : (uint32_t)(((uint64_t)t->seq_pos * RECORD_UNIT) / span);
    return on > 65535u ? 65535u : on;
}
static uint32_t cap_now(const track_t *t)       /* the place now in 1/256 steps (mod 2^24) */
{
    uint32_t k = trk_index(t), st = t->seq_pos >= 0x7FFFFFFFu ? (uint16_t)(cap_step[k] + 1u) : cap_step[k];
    return (st << 8) + (cap_frac(t) >> 8);
}
static uint32_t cap_len(const cap_ev_t *e, uint32_t now)   /* its length (held: up to now), 1/256 steps */
{
    uint32_t d = (e->tr & 128u) ? (now - ((uint32_t)e->step << 8) - e->on) & 0xFFFFFFu : e->dur;
    return d < 1u ? 1u : d > 65535u ? 65535u : d;
}
static void cap_on(const track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t k = trk_index(t);
    cap_ev_t *e = &cap_ev[cap_w % CAP_N];
    if (!song.playing || chain.running || rec_on(t))
        return;
    e->step = t->seq_pos >= 0x7FFFFFFFu ? (uint16_t)(cap_step[k] + 1u) : cap_step[k];
    e->on = (uint8_t)(cap_frac(t) >> 8);
    e->dur = 0;
    e->note = (uint8_t)note;
    e->vel = (uint8_t)vel;
    e->tr = (uint8_t)(k | 128u);
    cap_w++;
}
static void cap_off(const track_t *t, uint32_t note)
{
    uint32_t i, k = trk_index(t);
    /* A dense four-track jam can put more than 32 onsets between a note's
     * press and release. Close all matching retained onsets, as input_off's
     * source ownership already waits for the final release of this pitch. */
    for (i = 0; i < cap_w - cap_from && i < CAP_N; i++) {
        cap_ev_t *e = &cap_ev[(cap_w - 1u - i) % CAP_N];
        if (e->tr == (k | 128u) && e->note == note) {
            e->dur = (uint16_t)cap_len(e, cap_now(t));
            e->tr = (uint8_t)k;
        }
    }
}

/* a generator's note (tessera.c tess_cap) for Capture: closed at once, dur its length in 1/256 of a step */
static void cap_gen(const track_t *t, uint32_t note, uint32_t vel, uint32_t dur)
{
    uint32_t w = cap_w;
    cap_on(t, note, vel);
    if (cap_w == w)
        return;
    cap_ev[w % CAP_N].dur = (uint16_t)(dur < 1u ? 1u : dur > 65535u ? 65535u : dur);
    cap_ev[w % CAP_N].tr = (uint8_t)trk_index(t);
}

/* Jam -> song: while the transport runs (no song), each time track 1 starts its loop the four tracks' patterns are
 * a row: the same as the last row: its repeats + 1 (up to 16), else a new row (up to CHAIN_ROWS). From PLAY on;
 * SEQ > SONG TAKE JAM makes them the song (ui_input.c jam_take) */
static struct { uint8_t n, pat[CHAIN_ROWS][NTRK], rep[CHAIN_ROWS]; } jam;
static void jam_loop(void)
{
    uint32_t r = jam.n, k, same = r != 0u;
    for (k = 0; same && k < NTRK; k++)
        same = jam.pat[r - 1u][k] == trk[k].pattern;
    if (same && jam.rep[r - 1u] < 16u) {
        jam.rep[r - 1u]++;
        return;
    }
    if (r >= CHAIN_ROWS)
        return;
    for (k = 0; k < NTRK; k++)
        jam.pat[r][k] = trk[k].pattern;
    jam.rep[r] = 1;
    jam.n = (uint8_t)(r + 1u);
}

/* The STEP overview rounds to the nearest swung onset, with loop wrap.
 * SEQ > STEP follows playback (ui_input.c). Overdub: a step that
 * holds notes gets this one added (a chord of up to 4; when full, the last note is
 * replaced); MONO / LEGATO / UNISON parts keep one note per step, as step entry does.
 * Held on (synth parts): each further step the sequencer enters while the note is
 * held becomes a TIE (rec_hold), up to the pattern length. Actual held duration
 * sets the last step's fractional gate (rec_finish), independent of track GATE.
 * A note recorded into another step ends the hold before (the step model ties the
 * notes of one step only). */
static void rec_finish(track_t *t);
static void rec_note(track_t *t, uint32_t note, uint32_t vel)
{
    if (seq_erase_active(t)) return;
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, k;
    uint32_t next = t->seq_pos == 0x7FFFFFFFu;      /* Start and the note in one block: step 0 fires after it */
    uint32_t idx = next ? 0u : t->seq_idx % len;
    step_t *s;
    /* Every recording source rounds to the closest swung onset, including
     * the last-to-first transition. Guard the upcoming live note from
     * being retriggered when that step is entered. */
    if (!next &&
        t->seq_pos >= step_samples(t, seq_div_samples((uint32_t)t->p[P_SDIV]), idx) / 2u) {
        idx = (idx + 1u) % len;
        next = 1;
    }
    if (t->rh_n && t->rh_start != idx)
        rec_finish(t);
    s = &t->step[idx];
    if (!recording_note(t, note, vel, idx)) return;
    if (drum_track(t)) {                            /* DRUM: into the grid, no holds (hits) */
        uint32_t l = drum_lane(note);
        if (s->time != ST_NOTE || (!s->n && !s->hit)) {
            s->n = s->hit = s->acc = 0;
            s->flags = 0;
            s->vel = 0;
        }
        s->time = ST_NOTE;
        if (note == DRUM_LANE_NOTE[l]) {            /* a lane's note: its hit */
            s->hit |= (uint8_t)(1u << l);
            if (vel > 110)
                s->acc |= (uint8_t)(1u << l);
        } else {                                    /* another GM drum (a low tom, a crash): a note */
            for (k = 0; k < s->n && s->note[k] != note; k++)
                ;
            if (k == s->n) {
                if (s->n < 4u)
                    s->n++;
                s->note[s->n - 1u] = (uint8_t)note;
            }
            if (vel > 110)
                s->flags |= SF_ACCENT;
        }
        if (vel > s->vel)
            s->vel = (uint8_t)vel;
        t->seq_active = 1;
        if (next) {                                 /* it sounds now: step 0 must not trigger it again */
            if (t->rskip_idx != idx)
                t->rskip_n = 0;
            t->rskip_idx = (uint8_t)idx;
            if (t->rskip_n < NLANE)
                t->rskip[t->rskip_n++] = (uint8_t)note;
        }
        s->flags |= SF_RECORDED;
        return;
    }
    if ((!t->rh_n || t->rh_start != idx) && step_gate(s))
        for (k = 1; k < len && t->step[(idx + k) % len].time == ST_TIE; k++) {
            step_t *tail = &t->step[(idx + k) % len];
            memset(tail, 0, sizeof *tail);
            tail->time = ST_REST;
        }
    if (s->time != ST_NOTE || !s->n || trk_vmode(t) != V_POLY) {
        s->n = 0;                                   /* a fresh step */
        s->flags = 0;
        s->vel = 0;
        s->hit = s->acc = 0;
    }
    for (k = 0; k < s->n && s->note[k] != note; k++)
        ;
    if (k == s->n) {
        if (s->n < 4u)
            s->n++;
        s->note[s->n - 1u] = (uint8_t)note;
    }
    s->time = ST_NOTE;
    if (!t->rh_n || t->rh_start != idx)
        s->flags &= (uint8_t)~SF_ACCENT;
    if ((!t->rh_n || t->rh_start != idx) && s->n == 1u)
        s->vel = (uint8_t)vel;
    else if (vel > s->vel)
        s->vel = (uint8_t)vel;
    s->probability = 0;
    t->seq_active = 1;
    if (!s->hit)
        s->acc = 255;                              /* retain the held gate until its actual release */
    if (next) {                                     /* it sounds now: the step must not trigger it again */
        if (t->rskip_idx != idx)
            t->rskip_n = 0;
        t->rskip_idx = (uint8_t)idx;
        if (t->rskip_n < 4u)
            t->rskip[t->rskip_n++] = (uint8_t)note;
    }
    if (!t->rh_n || t->rh_start != idx) {           /* a new hold (one in another step ends) */
        t->rh_n = 0;
        t->rh_start = (uint8_t)idx;
        t->rh_ties = 0;
        t->rh_elapsed = 0;
    }
    for (k = 0; k < t->rh_n && t->rh_note[k] != note; k++)
        ;
    if (k == t->rh_n && t->rh_n < 4u)
        t->rh_note[t->rh_n++] = (uint8_t)note;      /* a chord: held until its last key is up */
    s->flags |= SF_RECORDED;
}

/* the sequencer enters step idx (before playing it): a recorded note still held ties into it */
static void rec_hold(track_t *t, uint32_t idx, uint32_t len)
{
    step_t *s;
    uint32_t k;
    if (!t->rh_n)
        return;
    if (!((song.rec >> trk_index(t)) & 1u) || t->rh_ties + 1u >= len) {
        t->rh_n = 0;                                /* disarmed, or the whole pattern is this note */
        return;
    }
    if (idx == t->rh_start)
        return;                                     /* never over the note's onset */
    s = &t->step[idx];
    if (s->flags & SF_RECORDED) return;             /* another recorded onset keeps its own release */
    t->rh_bak = *s;
    t->rh_last = (uint8_t)idx;
    t->rh_ties++;
    for (k = 0; k < 4u; k++)
        s->note[k] = 0;
    s->n = 0;
    s->time = ST_TIE;
    s->flags = 0;
    s->vel = 0;
    s->hit = 0;
    s->acc = 255;
}

/* Onsets snap to the nearest step, but the duration comes from elapsed input
 * time. Shifting the onset must shift its release by the same amount. Store
 * the final gate in the unused lane-accent byte of a note/tie without hits. */
static void rec_finish(track_t *t)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    uint32_t idx = t->rh_start, duration = t->rh_elapsed, count = 1;
    uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]), span;
    if (!t->rh_n && !t->rh_elapsed)
        return;
    span = step_samples(t, period, idx);
    while (duration > span && count < len) {
        duration -= span;
        idx = (idx + 1u) % len;
        count++;
        span = step_samples(t, period, idx);
    }
    if (t->rh_ties && t->rh_last != idx && t->rh_last == (idx + 1u) % len)
        t->step[t->rh_last] = t->rh_bak;
    for (uint32_t i = 1; i < count; i++) {
        step_t *s = &t->step[(t->rh_start + i) % len];
        if (s->flags & SF_RECORDED) continue;
        memset(s, 0, sizeof *s);
        s->time = ST_TIE;
        s->acc = 255;
    }
    if (!t->step[idx].hit)
        t->step[idx].acc = (uint8_t)clamp((int32_t)((uint64_t)duration * 255u / span), 1, 255);
    t->rh_elapsed = 0;
}

/* a key of a recorded note is up: the hold ends with the last one */
static void rec_release(track_t *t, uint32_t note)
{
    recording_release(t, note);
    uint32_t i, k = 0;
    for (i = 0; i < t->rh_n; i++)
        if (t->rh_note[i] != note)
            t->rh_note[k++] = t->rh_note[i];
    if (k == t->rh_n)
        return;
    if (!k)
        rec_finish(t);
    if ((t->rh_n = (uint8_t)k))
        return;                                     /* not one of them, or others still held */
}

/* The UI calls this with audio interrupts paused. Arm during playback for the
 * next pattern start; cancelling or finishing seals held durations immediately
 * while physical keys remain available for monitoring. */
static void recording_quantize(track_t *t);
static void rec_set(track_t *t, uint32_t on)
{
    uint8_t bit = (uint8_t)(1u << trk_index(t));
    if (on) {
        if (song.rec & bit) return;
        song.rec |= bit;
        if (song.playing && t->seq_pos < 0x7FFFFFFFu) song.rec_wait |= bit;
        else if (song.playing) song.rec_pass |= bit;
    } else {
        recording_seal(t);
        rec_finish(t);
        if (song.playing && (song.rec & ~song.rec_wait & bit)) recording_quantize(t);
        t->rh_n = t->rh_ties = t->rskip_n = 0;
        song.rec &= (uint8_t)~bit;
        song.rec_wait &= (uint8_t)~bit;
        song.rec_pass &= (uint8_t)~bit;
    }
}

/* A sustained input crossing punch-in starts at zero without retriggering its
 * live voice. Keep its velocity even when the jam capture ring has wrapped.
 * Drum hits are edges; an earlier hit must not become a new hit at punch-in. */
static void rec_begin_held(track_t *t)
{
    uint32_t tr = trk_index(t);
    if (t->p[P_AMODE]) {
        if (t->arp_note) rec_note(t, t->arp_note, 100);
        return;
    }
    for (uint32_t note = 0; note < 128u; note++)
        if (live_held[tr][note >> 5] & (1u << (note & 31u)))
            rec_note(t, note, live_velocity[tr][note]);
}

static void countin_note(track_t *t,uint32_t note,uint32_t vel);
static int rec_note_start(track_t *t);
static void seq_advance(uint32_t n);
static void input_on(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t started = vel && rec_note_start(t);
    countin_note(t,note,vel);
    last_note = (uint8_t)note;
    live_note_on(t, note, vel);
    if (!t->p[P_AMODE])
        cap_on(t, note, vel);                       /* (ARP on: Capture takes what it plays, arp_step) */
    {   /* (an ANSWER track, or one with this track as SOURCE: the note joins its phrase, on the nearest step) */
        uint32_t late = 0, len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
        if (song.playing && t->seq_pos != 0x7FFFFFFFu)
            late = t->seq_pos >= step_samples(t, seq_div_samples((uint32_t)t->p[P_SDIV]), SEQ_D(t).slot % len) / 2u;
        tessera_answer_key(t, note, vel, late);
        if (vel) tessera_follow_key(trk_index(t), note);   /* (and each track that FOLLOWs it) */
    }
    if (rec_on(t) && !t->p[P_AMODE])               /* (ARP on: arp_tick records its notes) */
        rec_note(t, note, vel);
    if (t->p[P_AMODE])
        arp_add(t, note);
    else
        trk_note_on(t, note, vel);
    /* Record and sound the triggering note before entering step zero, so its
     * overview cannot also replay it and an ARP can fire immediately. */
    if (started) seq_advance(0);
}

static int midi_note_held(const track_t *t, uint32_t note);
static int midi_local_held(const track_t *t, uint32_t note);
static void input_off(track_t *t, uint32_t note)
{
    if (midi_note_held(t, note))
        return;
    live_held[trk_index(t)][note >> 5] &= ~(1u << (note & 31u));
    tessera_answer_release(t, note);                /* (its ANSWER, and each ANSWER with t as SOURCE: close the hold) */
    cap_off(t, note);
    rec_release(t, note);
    arp_remove(t, note);                            /* both: the note may have started in the */
    if (!recording_owns(t, note)) trk_note_off(t, note); /* other mode (ARP switched while held) */
}

/* key k plays kb_note[k] on track t: its chord (chord.c; the note alone with CHRD OFF). A note another key
 * holds already sounds: it is not started again (nor sent to MIDI OUT); the key keeps its notes */
static void key_on(uint32_t k, track_t *t)
{
    uint32_t n = chord_build(t, kb_note[k], kb_chord[k]), i;
    kb_chn[k] = 0;
    for (i = 0; i < n; i++) {
        uint32_t x = kb_chord[k][i];
        if (midi_local_held(t, x))
            continue;
        input_on(t, x, 100);
        midi_out_key(t, x, 100);
    }
    kb_chn[k] = (uint8_t)n;
    last_note = kb_note[k];                         /* (step entry, the SAMPLE zone: the key's note) */
}

/* key k is up: the notes it started end, but those another key still holds */
static void key_off(uint32_t k, track_t *t)
{
    uint32_t n = kb_chn[k], i;
    kb_chn[k] = 0;
    for (i = 0; i < n; i++) {
        uint32_t x = kb_chord[k][i];
        if (midi_local_held(t, x))
            continue;
        input_off(t, x);
        midi_out_key(t, x, 0);
    }
}

#ifdef FM1_INPUT_LAT
/* the press latency stats (hal/fm1_input.h fm1_in_stat, console `inp`): from the first scan that saw
 * key k closed to its note-on here, and to the note's first sample leaving the DMA (kb_out_tick:
 * audio.c, the TIMER4 tick at which the block being rendered starts to play) */
static uint32_t kb_out_tick;
static __attribute__((noinline)) void kb_lat(uint32_t k)
{
    uint32_t t0 = fm1_in.note_t0[k], d = fm1_ticks() - t0, o = kb_out_tick - t0;
    fm1_in_stat.kb_n++;
    fm1_in_stat.kb_sum += d;
    fm1_in_stat.dac_sum += o;
    if (d > fm1_in_stat.kb_max)
        fm1_in_stat.kb_max = d;
    if (o > fm1_in_stat.dac_max)
        fm1_in_stat.dac_max = o;
}
#endif

static void keyboard_block(void)
{
    uint32_t cur = fm1_in.notes, ch, k;
    ch = cur ^ kb_prev;                           /* keys also sound while entering steps */
    if (!ch)
        return;
    for (k = 0; k < 27u; k++) {
        if (!((ch >> k) & 1u))
            continue;
        if ((cur >> k) & 1u) {                    /* the selected track; the key-up goes to the same one */
            kb_trk[k] = song.sel;
            if (kb_asleep || kb_remote) { kb_note[k]=KB_SILENT; continue; }
            if ((fm1_in.buttons & kb_mask) || kb_lock) {       /* a layer's button held: the key is the layer's (ui_layer.c), */
                kb_note[k] = KB_SILENT;           /* a quick-layer key */
                kb_layer |= 1u << k;

                continue;
            }
            if (song.grid == 2u)                  /* NAME (ui_name.c): every key types, none sounds */
                kb_note[k] = KB_SILENT;
            else if (song.grid)                   /* the DRUM grid: a lane key plays its lane, the rest are the UI's */
                kb_note[k] = key_black(k) && key_place(k) < NLANE ? DRUM_LANE_NOTE[key_place(k)] : KB_SILENT;
            else
                kb_note[k] = (uint8_t)kb_map(&trk[kb_trk[k]], k);
            if (kb_note[k] == KB_SILENT)
                continue;
            key_on(k, &trk[kb_trk[k]]);
#ifdef FM1_INPUT_LAT
            kb_lat(k);
#endif
        } else {
            if ((kb_layer >> k) & 1u) {
                kb_layer &= ~(1u << k);
                continue;
            }
            if (kb_note[k] == KB_SILENT)
                continue;
            key_off(k, &trk[kb_trk[k] % NTRK]);
        }
    }
    kb_prev = cur;
}

#include "click.c"
static volatile uint32_t cin_left;
static uint32_t cin_pos, cin_total;
static uint8_t cin_note[NTRK][8],cin_vel[NTRK][8],cin_n[NTRK];
static void countin_note(track_t *t,uint32_t note,uint32_t vel)
{
    if(cin_left!=1u || cin_pos<beat_samples()/2u)return;
    uint32_t tr=trk_index(t),i;for(i=0;i<cin_n[tr] && cin_note[tr][i]!=note;i++);
    if(i<8u){cin_note[tr][i]=note;cin_vel[tr][i]=vel;if(i==cin_n[tr])cin_n[tr]++;}
}
static int seq_counting(void) { return cin_left != 0; }
static int click_wanted(void) { return settings_click == CLICK_ON || (settings_click == CLICK_REC && song.rec); }
/* Preview has its own bounded lifetime and never records; only KNOB 2's goes out, as a key's note (audition_midi). */
static volatile uint8_t audition_request;
static uint8_t audition_track, audition_count, audition_notes[12], audition_vel[12];
static uint8_t audition_active, audition_owner, audition_n, audition_played[12], audition_midi;
static uint32_t audition_left, audition_gate;
static int32_t audition_pitch;
/* a playing step's note stays the sequencer's: a preview neither retriggers nor ends it */
static int audition_seq_has(const track_t *t, uint32_t note)
{
    for (uint32_t k=0;k<t->seq_n;k++) if (t->seq_notes[k]==note) return 1;
    return 0;
}
static void audition_stop(void)
{
    track_t *t = &trk[audition_owner % NTRK];
    for (uint32_t i=0;i<audition_n;i++) {
        uint32_t note=audition_played[i];
        if (!(live_held[trk_index(t)][note>>5] & (1u<<(note&31u))) && t->arp_note!=note && !recording_owns(t,note) && !audition_seq_has(t,note)) trk_note_off(t,note);
    }
    audition_active=audition_n=0;
}
static __attribute__((noinline)) void audition_send(const track_t *t)   /* (a step's notes: one velocity) */
{
    for(uint32_t i=0;i<audition_n;i++) midi_out_key(t,audition_played[i],audition_vel[0]);
}
static __attribute__((noinline)) void audition_tick(uint32_t n)
{
    if (seq_counting()) { audition_request=0; if(audition_active)audition_stop(); return; }
    if (audition_request) {
        audition_stop(); audition_owner=audition_track; audition_left=FS/6u;
        track_t *t=&trk[audition_owner % NTRK];
        drum_event_pitch=audition_pitch;drum_event_length=audition_gate;
        for(uint32_t i=0;i<audition_count;i++) {
            uint32_t note=audition_notes[i];
            if ((live_held[trk_index(t)][note>>5] & (1u<<(note&31u))) || t->arp_note==note || recording_owns(t,note) || audition_seq_has(t,note)) continue;
            audition_played[audition_n++]=(uint8_t)note; trk_note_on(t,note,audition_vel[i]);
        }
        drum_event_pitch=0;drum_event_length=0;
        if(audition_midi) audition_send(t);
        audition_active=1; audition_request=0;
    }
    if(audition_active) { if(n>=audition_left)audition_stop(); else audition_left-=n; }
}
/* -------------------------------------------------------- sequencer --- */
static void seq_sub_clear(void);                    /* (seq_sub.c, below) */
#if TESS_DLANES
static void dl_clear(void);                         /* (drum_lanes.c, below) */
#endif
static void seq_dir_seek(track_t *t, uint32_t len, uint32_t k);   /* (seq_dir.c, below) */
#if TESSERA_MIDI_ONLY
static void pcs_play(void);                         /* (midi_out.c: PC SEQ from step 1) */
#endif
static void seq_start(void)
{
    tessera_ensure_init();
    seq_sub_clear();
#if TESS_OXI
    seq_pre = 0;
#endif
#if TESSERA_MIDI_ONLY
    pcs_play();
#endif
#if TESS_DLANES
    dl_clear();
#endif
    organic_play();                                 /* (SLOTH and OCHD from each track's SEED: a piece replays) */
    energy_play();                                  /* (ENERGY's tide and rests too) */
    fchain_play();                                  /* (form chaining's draws: a piece replays) */
    entries_play();                                 /* (Entries: everything in, its draws from the SEEDs) */
    planner_play();                                 /* (the planned piece from its top) */
    tessera_sd_play();                              /* (STEP as seed's loops from their sources again) */
    cin_left = 0; /* MIDI Start also cancels a pending local count-in. */
    int_clock_rem = int_clock_frac = 0;             /* every start from the same place: a take repeats exactly */
    arp_wait = 0;                                   /* (a HOLD chord the external Stop stopped plays again) */
    uint32_t i;
    seq_erase_request = 0;
    seq_erase_transport++;
    memset(seq_erase_seen, 0, sizeof seq_erase_seen);
    motion_begin();
    chain_start();
    song.rec_wait = 0;
    song.rec_pass = song.rec;
    for (i = 0; i < NTRK; i++) {                   /* every track from its step 0, together */
        track_t *t = &trk[i];
        if (LFO_FREE(t) && t->p[P_LSYNC]) t->lfo_ph = LFO_PH0(t);
        seq_dir_top(t);
        t->seq_pos = 0x7FFFFFFF;                   /* step 0 fires on the first block */
        t->seq_pass = 0;
        t->rskip_n = 0;
        t->rh_n = 0;
        cap_step[i] = 0xFFFFu;                     /* (capture: step 0 is the first) */
        seq_run_step[i] = 0xFFFFFFFFu;
    }
    cap_from = cap_w;                              /* capture and the jam log: this run */
    jam.n = 0;
    song.tick = 0;
    beat_pos = 0; beat_n = 0; bar_n = 0;           /* the ARP LED's beat from the top too */
    memset(seq_period_was, 0, sizeof seq_period_was);
    memset(seq_slip, 0, sizeof seq_slip);
    song.playing = 1;
    midi_out_start();
    if (click_wanted()) click_req=2;
}

/* Song Position: right after seq_start, every track where it would be UNITS from the top. A step due on the spot
 * plays now (seq_start's first step, numbered on); one begun before it plays on from its place, its notes unheard until
 * the next. The beat and bar counters, the generators' playheads and phrase counters (tess_join, at each one's next
 * step), the ARP and the synced LFOs follow; what the generators drew on the way is not replayed */
static void seq_seek(uint32_t units)
{
    extern void tessera_seek_join(void);
    uint32_t i, beats = units / MIDI_BEAT_UNITS;
    beat_pos = units % MIDI_BEAT_UNITS;
    beat_n = beats & 3u;
    bar_n = beats / 4u;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]), len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
        lfo_seek(t, units);                            /* (voice.c: SYNC + FREE, on the bar from the top) */
        if (seq_clocked(t)) continue;                  /* (CLOCK: no grid to seek on; it steps at PLAY, then on its edges) */
        uint32_t pair = 2u * period, k = units / pair * 2u, r = units % pair, first = step_samples(t, period, k % len);
        if (r >= first) { k++; r -= first; }          /* (SWING: the pair's second step) */
        if (!r) {
            if (!k) continue;                          /* (the top: as PLAY) */
            seq_dir_seek(t, len, k - 1u);              /* step k fires on the first block */
            seq_run_step[i] = k - 1u;
        } else {
            seq_dir_seek(t, len, k);
            t->seq_pos = r;
            seq_run_step[i] = k;
        }
        t->seq_pass = k / len;
        period = seq_div_samples((uint32_t)t->p[P_ARATE]);
        if (t->arp_pos < 0xFFFFFFFu && period) t->arp_pos = units % period;
    }
    tessera_seek_join();
}

static void seq_release(track_t *t)
{
    uint32_t i;
    for (i = 0; i < t->seq_n; i++)
        if (!(live_held[trk_index(t)][t->seq_notes[i] >> 5] & (1u << (t->seq_notes[i] & 31u))) &&
            t->arp_note != t->seq_notes[i] && !recording_owns(t, t->seq_notes[i]))
            trk_note_off(t, t->seq_notes[i]);
    t->seq_n = 0;
    t->seq_hold = 0;
    t->slide_glide = 0;                             /* live MONO / LEG keys must not glide after it */
}

#include "seq_erase.c"
#include "step_acc.c"                               /* the pitch accumulator: a step's notes climbing each pass */
#include "seq_strum.c"                             /* STRUM: a CHORD strike's notes a few ms apart */
#include "seq_sub.c"                               /* SUB: a step's notes again within it (RATCH) */
#include "seq_dir.c"                               /* DIR: the order a STEP pattern plays its steps in */
#include "drum_lanes.c"                            /* the drum lanes (TESS_DLANES): each lane its own LEN, EUCL .. */

/* Map a quantized onset back to the compact tempo-relative event format. The
 * inverse swung pair calculation is constant-time, even at a 64-step boundary. */
static void recording_quant_position(const recorded_note_t *r, uint32_t at, uint32_t a, uint32_t b, uint32_t len, recorded_note_t *out)
{
    uint32_t actual = at / (a + b) * 2u, pos = at % (a + b), span = a;
    if (pos >= a) { actual++; pos -= a; span = b; }
    uint32_t fraction = span <= 65536u ? (pos * RECORD_UNIT + span / 2u) / span :
        (uint32_t)(((uint64_t)pos * RECORD_UNIT + span / 2u) / span);
    *out = *r;
    out->on = (uint16_t)(fraction > 65535u ? 65535u : fraction);
    uint32_t rounded = out->on >= RECORD_UNIT / 2u;
    out->step = (uint8_t)(actual | (rounded ? 64u : 0u) | (rounded && actual + 1u == len ? 128u : 0u));
}
/* Only this take is committed. Preflight every destination before changing any
 * stored timing; an unrelated manual note or its tie tail is never overwritten.
 * Rebuild the overview in one bounded pass, preserving independent gates and
 * all other banks without allocating memory in the audio interrupt. */
static void recording_quantize(track_t *t)
{
    if (!t->p[P_RECQ]) return;
    uint32_t owner = recording_owner(t), q = (uint32_t)t->p[P_RECQ], period = seq_div_samples((uint32_t)t->p[P_SDIV]);
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), blocked = 0;
    uint32_t a = step_samples(t, period, 0), b = step_samples(t, period, 1);
    recording_sync(t, period);
    if (q) for (uint32_t i = recording_head[owner]; i < RECORD_MAX; i = recording_next[i]) {
        if (!(recording_flags[i] & 8u) || !recording_active(t, i)) continue;
        uint32_t at = recording_due[i], actual = at / (a + b) * 2u, pos = at % (a + b), span = a;
        if (pos >= a) { actual++; pos -= a; span = b; }
        uint32_t rounded = (uint64_t)pos * RECORD_UNIT + span / 2u >= (uint64_t)span * (RECORD_UNIT / 2u);
        uint32_t view = rounded && actual + 1u == len ? 0u : actual + rounded, start = view;
        for (uint32_t n = 0; n < len && t->step[start].time == ST_TIE; n++) start = (start + len - 1u) % len;
        if ((t->step[view].time == ST_TIE || t->step[start].time == ST_NOTE) && !(t->step[start].flags & SF_RECORDED)) {
            blocked = 1; break;
        }
    }
    uint64_t touched = 0;
    for (uint32_t i = recording_head[owner]; i < RECORD_MAX; i = recording_next[i]) {
        if (!(recording_flags[i] & 8u)) continue;
        recording_flags[i] &= (uint8_t)~8u;
        uint32_t at = recording_due[i];
        /* Restore the ordinary stored-timing cache even if a preflight blocked
         * the pass. Once committed, QNT cannot alter this take's playback. */
        recording_due[i] = recording_raw_on(t, &recording[i], period);
        if (!q || blocked || !recording_active(t, i)) continue;
        recorded_note_t target; recording_quant_position(&recording[i], at, a, b, len, &target);
        if (target.on == recording[i].on && target.step == recording[i].step) continue;
        uint32_t source = recording_view(t, &recording[i]), view = recording_view(t, &target);
        if (!(t->step[view].flags & SF_RECORDED)) {
            t->step[view].probability = t->step[source].probability;
            t->step[view].flags = (t->step[source].flags & SF_SLIDE) | SF_RECORDED;
            t->step[view].time = ST_NOTE;
        }
        touched |= (uint64_t)1u << source | (uint64_t)1u << view;
        recording[i] = target;
        recording_due[i] = recording_raw_on(t, &recording[i], period);
    }
    if (touched) {
        seq_erase_rebuild(t, touched);
        recording_generation++;
    }
    if (blocked) recording_quant_blocked |= (uint8_t)(1u << trk_index(t));
}

static void seq_stop(void)
{
    cin_left=0; click_req=0; clk.env=0; audition_request=0; if(audition_active)audition_stop();
    uint32_t i;
    seq_erase_request = 0;
    seq_erase_transport++;
    uint8_t takes = song.playing ? song.rec & ~song.rec_wait : 0;
    song.playing = 0;
    song.rec_wait = song.rec_pass = 0;
    extern void tessera_stop_all(void);
    tessera_stop_all();
    if (midi_sync_active)                           /* external clock: the arp stops with the transport, */
        for (i = 0; i < NPART; i++)                /* its sounding note too (HOLD keeps the latched chord) */
            if (trk[i].arp_note)
                arp_off(&trk[i]);
    arp_wait = midi_sync_active ? (1u << NPART) - 1u : 0u;
    for (i = 0; i < NTRK; i++) {
        recording_stop(&trk[i]);
        if (trk[i].rh_n)
            rec_finish(&trk[i]);
        if ((takes >> i) & 1u) recording_quantize(&trk[i]);
        seq_release(&trk[i]);
        trk[i].rh_n = 0;                           /* a recorded note held over the stop: as far as it got */
    }
    seq_sub_clear();
#if TESS_DLANES
    dl_clear();
#endif
    chain_stop();
    for (i = 0; i < NTRK; i++) if (trk[i].pattern_next < NPAT) pattern_switch(&trk[i], trk[i].pattern_next);
    motion_end();
    midi_out_stop();
}

/* play one step: TIE extends, REST releases, NOTE (re)triggers its notes, then its lane hits (their GM
 * notes, DRUM_LANE_NOTE; an accented hit at 127); a SLIDE on the previous step makes this one legato with a
 * glide (acid style). skip: bit k = note k, bit 8 + l = the hit of lane l already sounds from live
 * recording (not triggered, not released here). */
static __attribute__((noinline)) void seq_step(track_t *t, const step_t *s, uint32_t period, uint32_t skip)
{
    if (s->flags & SF_RECORDED)
        for (uint32_t r = recording_head[recording_owner(t)]; r < RECORD_MAX; r = recording_next[r]) if (recording_active(t, r) && recording_view(t, &recording[r]) == t->seq_idx) {
            for (uint32_t k = 0; k < s->n; k++) if (s->note[k] == recording[r].note) skip |= 1u << k;
            for (uint32_t k = 0; k < NLANE; k++) if (DRUM_LANE_NOTE[k] == recording[r].note) skip |= 1u << (8u + k);
        }
    uint32_t i, j, gate = step_gate(s) ? period * step_gate(s) / 255u : period * (uint32_t)t->p[P_SGATE] / 128u;
    uint32_t vel = (s->flags & SF_ACCENT) ? 127u : (s->vel ? s->vel : 96u);
    uint32_t slide_in = t->seq_hold && t->seq_n;
    uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u;
    uint32_t next_tie = seq_dir_next_tie(t, len);   /* (backwards: a tied run's step before, seq_dir.c) */
    uint8_t nn[4 + NLANE], vv[4 + NLANE];           /* the notes it plays: its notes, then its hits */
    uint32_t m = 0, sk = 0;
#if TESS_OXI
    if (!seq_cond_step(t, s) || (step_chance(s) < 100u && rng() % 100u >= step_chance(s))) {
#else
    if (!seq_cond_met(t, s) || (step_chance(s) < 100u && rng() % 100u >= step_chance(s))) {
#endif
        seq_release(t);
        return;
    }
    if (s->time == ST_TIE) {
        if (t->seq_n) {
            t->seq_off = step_gate(s) ? gate : gate + period / 2u;
            t->seq_hold = (s->flags & SF_SLIDE) != 0 || next_tie;   /* chains hold at any GATE / swing */
        }
        return;
    }
    if (s->time == ST_REST || (!s->n && !s->hit)) {
        seq_release(t);
        return;
    }
#if TESS_ARP_X
    if (arp_auto_step(t, s)) {                      /* (an ARP track FROM AUTO: its notes are the arp's chord) */
        seq_release(t);
        return;
    }
#endif
    uint32_t cut;
    int32_t hv = seq_human_vel(trk_index(t), &cut);  /* (TWEAK's HUMAN: the step's velocity and length, seq_sub.c) */
#define HV(v) (uint8_t)((int32_t)(v) + hv < 1 ? 1 : (int32_t)(v) + hv > 127 ? 127 : (int32_t)(v) + hv)
#if TESS_OXI
    if ((s->sub & STEP_RND) && s->n) {             /* (RANDOM: one note) */
        nn[m] = seq_rnd_note(t, s);
        vv[m++] = HV(vel);
    } else
#endif
    for (i = 0; i < s->n && i < 4u; i++, m++) {
        nn[m] = s->note[i];
        vv[m] = HV(vel);
        sk |= ((skip >> i) & 1u) << m;
    }
    for (i = 0; i < NLANE; i++)
        if (((s->hit >> i) & 1u) && dl_grid_hit(t, i)) {   /* (a drum lane's own COND, CHANCE; a FREE lane: drum_lanes.c) */
            nn[m] = DRUM_LANE_NOTE[i];
            vv[m] = HV((s->acc >> i) & 1u ? 127u : vel);
            sk |= ((skip >> (8u + i)) & 1u) << m;
            m++;
        }
#undef HV
    if (cut) gate = gate * (100u - cut) / 100u;
#if TESSERA_MIDI_ONLY
    if (s->n > 1u && !(s->sub & STEP_RND)) {        /* (a step's chord: CHANNELS' SPREAD CHORD spreads it as one played
                                                     * live, from the lowest note up: chord.c chord_out, midi_out.c) */
        uint8_t c[4], x;
        for (i = 0; i < s->n && i < 4u; i++)
            for (c[i] = s->note[i], j = i; j > 0 && c[j - 1u] > c[j]; j--) x = c[j], c[j] = c[j - 1u], c[j - 1u] = x;
        chord_out_set(trk_index(t), c, i, 0, 0);
    }
#endif
    t->slide_glide = (uint8_t)slide_in;
    if (!slide_in)
        seq_release(t);
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u)) {
            trk_note_on(t, nn[i], vv[i]);
            seq_sub_note(t, nn[i], vv[i]);              /* (SUB: the step's RATCH repeats it; else nothing) */
        }
    if (slide_in)                                   /* release what is not held over */
        for (i = 0; i < t->seq_n; i++) {
            for (j = 0; j < m && nn[j] != t->seq_notes[i]; j++)
                ;
            if (j == m)
                trk_note_off(t, t->seq_notes[i]);
        }
    t->seq_n = 0;
    for (i = 0; i < m; i++)
        if (!((sk >> i) & 1u))
            t->seq_notes[t->seq_n++] = nn[i];
    t->seq_off = gate;
    t->seq_hold = (s->flags & SF_SLIDE) != 0 || next_tie;   /* next step a TIE: keep the notes to it */
}

static void seq_grid_tick(track_t *t, uint32_t n)
{
    uint32_t period, len, cs;
    if (t->seq_n && !t->seq_hold) {
        if (t->seq_off <= n)
            seq_release(t);
        else
            t->seq_off -= n;
    }
    if (!song.playing)
        return;
    if (t->rh_n)
        t->rh_elapsed += n;
    period = seq_div_samples((uint32_t)t->p[P_SDIV]);
    len = (uint32_t)t->p[P_SLEN];
    cs = seq_clocked(t);
    if (cs != ((cord_clk_was >> trk_index(t)) & 1u)) {  /* a CLOCK cord came or went: the step playing is not moved by it */
        cord_clk_was = (uint8_t)(cs ? cord_clk_was | (1u << trk_index(t)) : cord_clk_was & ~(1u << trk_index(t)));
        if (t->seq_pos < 0x7FFFFFFFu) {
            if (cs) t->seq_pos = 0;                     /* (its step lasts DIV from here) */
            else seq_grid_place(t, period, 0);          /* (back onto the grid from PLAY) */
        }
    }
    {   /* DIV, tempo or SWING changed while playing: back onto the grid (seq_grid_place) */
        uint32_t *was = &seq_period_was[trk_index(t)], sw = (uint32_t)track_swing(t), *slip = &seq_slip[trk_index(t)];
        uint8_t *sw_was = &seq_swing_was[trk_index(t)];
        if (*was && (*was != period || *sw_was != sw) && t->seq_pos < 0x7FFFFFFFu && !chain.running && !cs) {
            int32_t old = (int32_t)(*sw_was * *was / 250u);
            uint32_t len_was = *was + (uint32_t)((SEQ_D(t).slot & 1u) ? -old : old) + *slip;
            uint64_t done = len_was ? ((uint64_t)t->seq_pos << 16) / len_was : 0u;
            seq_grid_place(t, period, done > 65535u ? 65535u : (uint32_t)done);
        }
        *was = period;
        *sw_was = (uint8_t)sw;
    }
    t->seq_pos += n;
    if (cs && t->seq_pos < 0x7FFFFFFFu && t->seq_pos > period) t->seq_pos = period;   /* (waiting: no further, or the PLAY mark) */
    seq_strum_tick(t, n);                               /* (STRUM: a chord's queued notes due) */
    seq_sub_tick(t, step_samples(t, period, SEQ_D(t).slot));   /* (SUB: this step's repeats due, before the next step) */
    if (trk_index(t) >= TESSERA_TRACKS || tessera.mode[trk_index(t)] == TESS_ENG_OFF)
        seq_nudge_tick(t, period, step_samples(t, period, SEQ_D(t).slot), len);   /* (NUDGE: a held step, the next early) */
    else
        seq_gen_tick(t, step_samples(t, period, SEQ_D(t).slot));   /* (HUMAN: a generator step a moment late) */
    for (;;) {
        uint32_t cur_len = step_samples(t, period, SEQ_D(t).slot) + seq_slip[trk_index(t)];
        if (cs && t->seq_pos < 0x7FFFFFFFu) {           /* CLOCK: a step when an edge waits and DIV is up since the last */
            if (!((cord_clk_pend >> trk_index(t)) & 1u) || t->seq_pos < period) break;
            cord_clk_pend &= (uint8_t)~(1u << trk_index(t));
            cur_len = t->seq_pos;                       /* (the step ends now) */
        } else if (t->seq_pos < cur_len && t->seq_pos != 0x7FFFFFFFu + n)
            break;
        seq_slip[trk_index(t)] = 0;
        uint32_t starting = t->seq_pos >= 0x7FFFFFFFu;
        uint32_t punch_in = 0;
        if (starting) seq_lag = n;
        t->seq_pos = starting ? (chain.running ? chain.carry : 0u) : t->seq_pos - cur_len;
        if (starting && cs) {                           /* (CLOCK: PLAY's step is its first; what waits or hits now is not another) */
            cord_clk_pend &= (uint8_t)~(1u << trk_index(t));
            cord_clk_new |= (uint8_t)(1u << trk_index(t));
        }
        seq_dir_step(t, len ? len : 1u, seq_run_step[trk_index(t)] + 1u);   /* (DIR: the next step, seq_dir.c) */
        if (!SEQ_D(t).slot && !starting)
            t->seq_pass++;
        if (!SEQ_D(t).slot && !starting && !chain.running) {   /* punch-in at the loop's start; then REC stays on, a
                                                         * pass over the last (overdub), until REC again (Theo
                                                         * 2026-10-31: a whole take, not one pass) */
            uint8_t bit = (uint8_t)(1u << trk_index(t));
            if (song.rec & song.rec_wait & bit) {
                song.rec_wait &= (uint8_t)~bit;
                song.rec_pass |= bit;
                punch_in = 1;
            }
        }
#if TESSERA_MIDI_ONLY
        if (!chain.running && t->pattern_next < NPAT && seq_pat_line(t, trk_index(t))) {
#else
        if (!SEQ_D(t).slot && !chain.running && t->pattern_next < NPAT) {
#endif
            pattern_switch(t, t->pattern_next);
            seq_dir_first(t, (uint32_t)t->p[P_SLEN], seq_run_step[trk_index(t)] + 1u);   /* (its first step, its DIR) */
            period = seq_div_samples((uint32_t)t->p[P_SDIV]);
            seq_period_was[trk_index(t)] = period;    /* (a pattern of another DIV starts here, as it is) */
            seq_swing_was[trk_index(t)] = (uint8_t)track_swing(t);
            len = (uint32_t)t->p[P_SLEN];
        }
        cap_step[trk_index(t)]++;
        seq_run_step[trk_index(t)]++;
        if (!(seq_run_step[trk_index(t)] % tess_steps_per_bar(t))) cord_hold_bar(trk_index(t));   /* (HOLD mods) */
        fl_step(t, trk_index(t));                      /* (FLOURISH: this step's move, if it has one; seq_sub.c) */
        if (!SEQ_D(t).slot && t == &trk[0] && !chain.running)
            jam_loop();
        motion_step(t, t->seq_idx, &motion);
        if (punch_in) rec_begin_held(t);
        seq_erase_pass(t, t->seq_idx, 1);
        if (!seq_erase_active(t)) rec_hold(t, t->seq_idx, len ? len : 1u);
        {
            step_t tv;
            const step_t *s = seq_dir_tie(t, &seq_steps(t)[t->seq_idx], &tv, len ? len : 1u);   /* (a tied run backwards) */
            uint32_t skip = 0, i, k;
            if (t->rskip_n && t->rskip_idx == t->seq_idx) {
                for (k = 0; k < t->rskip_n; k++) {
                    for (i = 0; i < s->n; i++)
                        if (s->note[i] == t->rskip[k])
                            skip |= 1u << i;
                    for (i = 0; i < NLANE; i++)
                        if (((s->hit >> i) & 1u) && DRUM_LANE_NOTE[i] == t->rskip[k])
                            skip |= 1u << (8u + i);
                }
                t->rskip_n = 0;
            }
            uint32_t tr_idx = trk_index(t);
            if (tr_idx < TESSERA_TRACKS && tessera.mode[tr_idx] != TESS_ENG_OFF) {
                seq_gen_step(t, tr_idx, step_samples(t, period, SEQ_D(t).slot));   /* (now, or HUMAN's moment late) */
                dl_track_step(t, step_samples(t, period, SEQ_D(t).slot));   /* (ATLAS: its EUCL lanes on top, drum_lanes.c;
                                                     * another generator: none) */
            } else {
                step_t sv;                          /* (STEP EVOLVE: the step with its change, tessera.c; not again for a
                                                     * step NUDGE played early) */
                uint32_t span = step_samples(t, period, SEQ_D(t).slot);
                if (!(seq_nudge_early & (1u << tr_idx))) {
                    s = tessera_step_vary(t, s, &sv);
                    s = step_acc(t, s, &sv, t->seq_pass);   /* (Accumulate: its notes this pass) */
                }
                int32_t key = tessera_key_now(tr_idx);    /* (the CHAIN's KEY B / C, form_chain.c: 0 mostly) */
#if TESS_FLOURISH
                if (tr_idx < NTRK) key += fl_semi[tr_idx];   /* (FLOURISH's OCTAVE: seq_sub.c fl_step) */
#endif
#if TESS_OXI && !TESSERA_MIDI_ONLY
                key += oxi_ktrn(t, tr_idx);         /* (KEY TRNS: tessera.c) */
#endif
                if (key && s->n) {
                    if (s != &sv) sv = *s, s = &sv;
                    for (uint32_t q = 0; q < sv.n && q < 4u; q++) sv.note[q] = (uint8_t)clamp((int32_t)sv.note[q] + key, 0, 127);
                }
                seq_nudge_step(t, s, step_gate(s) ? span : period, span, skip);   /* (SUB: its NUDGE, RATCH) */
                dl_track_step(t, span);             /* (the drum lanes playing on their own: drum_lanes.c) */
                if (tr_idx < TESSERA_TRACKS) {
                    tessera.hit[tr_idx] = t->seq_n != 0;   /* (TWEAK 2's LOGIC on another track reads it) */
                    if (t->seq_n) tessera_hold_hit(tr_idx);   /* (FOLLOW HOLD on this track: a sample) */
                }
            }
        }
    }
    dl_tick(t, n);                                  /* (the drum lanes: drum_lanes.c) */
}

/* Split at pattern boundaries so raw playback follows bank changes and fires
 * loop zero once. MIDI batches may cross several boundaries in one call. */
void tessera_len_tick(track_t *t, uint32_t n);
static void seq_tick(track_t *t, uint32_t n)
{
    tessera_len_tick(t, n);                         /* a generator's FIXED / HIT notes (note_len.c) */
    seq_erase_pass(t, t->seq_idx, 0);
    if (!((recording_tracks | song.rec) & (1u << trk_index(t)))) { seq_grid_tick(t, n); return; }
    if (!song.playing) { seq_grid_tick(t, n); return; }
    if (t->seq_pos >= 0x7FFFFFFFu) {
        seq_grid_tick(t, n);
        recording_zero(t);
        return;
    }
    while (n) {
        uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]);
        uint32_t span = step_samples(t, period, SEQ_D(t).slot);
        uint32_t chunk = t->seq_pos < span ? span - t->seq_pos : 1u;
        if (chunk > n) chunk = n;
        uint32_t before = t->seq_idx;
        if (recording_tracks & (1u << trk_index(t))) recording_tick(t, chunk);
        seq_grid_tick(t, chunk);
        if (SEQ_D(t).ndir != SEQ_FWD && t->seq_pos < chunk) recording_rearm(t);   /* (DIR: each step its own notes) */
        if (!t->seq_idx && (before || t->p[P_SLEN] == 1) && t->seq_pos < chunk) recording_zero(t);
        n -= chunk;
    }
}

/* A range is a strict input filter, including the DRUM override. SEL keeps its stored value 1.
 * Return 0 for channels outside the range; releases keep their original owner. */
static track_t *midi_track(uint32_t ch)
{
    uint32_t k, route = (uint32_t)song.g[G_ROUTE];
    uint32_t first = route > 1u ? (route - 1u) * 4u : 0u;
#if CORE_TRACKS > 4   /* (8 tracks: ROUT's range is a channel a track, 1-8 .. 13-16: params.c N_ROUTE) */
    if (route != 1u && (ch < first || ch - first >= NPART))
        return 0;
#else
    if (route != 1u && (ch < first || ch - first >= 4u))
        return 0;
#endif
    if (settings_drumch && ch + 1u == settings_drumch) {
        for (k = 0; k < NPART; k++)
            if (drum_track(&trk[k]))
                return &trk[k];
    }
    if (route == 1u)
        return TSEL;
    return ch - first < NPART ? &trk[ch - first] : 0;
}

#include "midi_cc.c"                /* Tessera: CC and NRPN control of parameters (midi_control.c calls it) */
#include "midi_learn.c"             /* MIDI LEARN: a CC onto any knob (midi_control.c calls it; upstream 7bd7e4f) */
#include "midi_control.c"
#include "midi_clock.c"
#include "midi_out.c"

/* An armed stopped track starts with its first musical note, without a count-in.
 * A count-in explicitly started with PLAY keeps its normal pickup behavior.
 * Match local PLAY's clock ownership: a running MIDI clock stays owned by its
 * source; a selected input or a stopped master does not take over internal timing. */
static int rec_note_start(track_t *t)
{
    if (song.playing || cin_left || !(song.rec & (1u << trk_index(t))) || chain.armed || chain.running)
        return 0;
    resource_release(RES_NOTE_HISTORY);
    if (midi_clock_local_start(fm1_ms)) midi_clock_transport(0xFAu, fm1_ms);
    else seq_start();
    return 1;
}

static uint32_t seq_advanced;                   /* this block's units so far (an external clock's LFO units) */
static void seq_advance(uint32_t n)
{
    uint32_t i, beat = seq_beat_samples();
    seq_advanced += n;
    midi_out_clock(n, beat);
    midi_out_seq = 1;                              /* (midi_out.c: these notes are the sequencer's) */
    chain_tick(n);
    entries_tick(n);                               /* (Entries: a phrase line before its downbeat's steps) */
    cord_seq_begin();                              /* (GATE, SWING, GLIDE, ARP as their mods make them: cord.c) */
#if TESS_GENRE
    {   /* (a FOLLOW RHYTHM NOKICK or AFTER track right after the ATLAS track it follows: this step's kick) */
        uint32_t k, late = tessera_kick_after();
        for (i = 0; i < NTRK; i++) {
            if (late >> i & 1u) continue;
            seq_tick(&trk[i], n);
            for (k = 0; late && k < i; k++)
                if ((late >> k & 1u) && tessera.evolve[k].follow == i + 1u) seq_tick(&trk[k], n);
        }
    }
#else
    for (i = 0; i < NTRK; i++)
        seq_tick(&trk[i], n);
#endif
    for (i = 0; i < NPART; i++)
        /* held keys and a HOLD chord play at the local tempo while the selected master is stopped; a chord its
         * Stop (or a lost clock) stopped waits for the transport (arp_wait) */
        arp_step(&trk[i], song.playing || !song.g[G_CLOCK] || arp_runs(i) ? n : 0u, n);
    cord_seq_end();
    midi_out_seq = 0;
    beat_pos += n;
    while (beat_pos >= beat) {
        beat_pos -= beat;
        beat_n = (beat_n + 1u) & 3u;
        if (!beat_n) bar_n++;
#if TESS_ARP_X
        if (!beat_n) ar_bar = 0xFFFFFFFFu;         /* (arp_tm.c: RESTART BAR) */
#endif
        if(song.playing && click_wanted())click_req=beat_n?1:2;
    }
}

/* everything that happens between two rendered blocks */
static void events_block(uint32_t n)
{
    uint32_t i, pr, lfo_units = 0;
    seq_advanced = 0;
    if(song.playing || transport_req==1u || transport_req==4u)resource_release(RES_NOTE_HISTORY);
    uint32_t selected_clock = (uint32_t)song.g[G_CLOCK];
    if (midi_clock.selected != selected_clock) {
        seq_stop();
        midi_clock_mode(0);
        memset(&midi_clock, 0, sizeof midi_clock);
        midi_clock.selected = (uint8_t)selected_clock;
        midi_beat_samples = 0;
    }
    if (transport_req == 1u || transport_req == 4u)
        midi_clock_local_start(fm1_ms);               /* (a silent master: PLAY runs on the internal clock) */
    uint32_t clock_mode = midi_clock.mode;
    if (transport_req == 1u) {
        if (clock_mode)
            midi_clock_transport(0xFAu, fm1_ms);
        else if(settings_countin && song.rec && !chain.armed && !chain.running) {
            seq_stop(); memset(cin_n,0,sizeof cin_n);cin_total=cin_left=settings_countin*4u; cin_pos=0; click_req=2;
        } else seq_start();
        transport_req = 0;
    } else if (transport_req == 2u) {
        seq_stop();
        transport_req = 0;
    } else if (transport_req == 3u) {                 /* GLO + PLAY: from the top without stopping (INT clock) */
        if (!clock_mode) {
            seq_stop();
            seq_start();
        }
        transport_req = 0;
#if TESS_MAP
    } else if (transport_req == 4u) {                 /* GLO > MAP: from the phrase marked, playing or not (INT clock) */
        if (!clock_mode) {
            uint32_t bar = tessera_map_bar();
            seq_stop();
            mo_from = (uint8_t)(bar / 4u <= 255u ? bar / 4u : 0u);   /* (past Song Position's 1023 bars: START) */
            seq_start();
            mo_from = 0;
            seq_seek(bar * 4u * MIDI_BEAT_UNITS);
            tessera_map_go();
        }
        transport_req = 0;
#endif
    }
    pr = panic_req;
    panic_req = 0;
    if (midi_in_overflow) {                            /* a lost note-off must never leave a held note */
        mi_r = mi_w;
        memset(midi_sel_on, 0, sizeof midi_sel_on);
        memset(midi_ch, 0, sizeof midi_ch);
        memset(midi_owners, 0, sizeof midi_owners);
        memset(mchord, 0, sizeof mchord);
        midi_hint = 0;
        for (i = 0; i < NTRK; i++) {
            trk[i].rh_n = trk[i].rskip_n = 0;
            trk[i].seq_n = trk[i].seq_hold = trk[i].slide_glide = 0;
        }
        pr |= (1u << NTRK) - 1u;
        RING_PUBLISH();
        midi_in_overflow = 0;
    }
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        if ((pr >> i) & 1u) {
            extern void tessera_len_stop(track_t *t);
            tessera_len_stop(t);                    /* (a generator's FIXED / HIT notes: note_len.c) */
            midi_forget_track(i);
            recording_stop(t);
            t->rh_n = t->rskip_n = 0;
            trk_all_off(t);
            t->nheld = 0;
            t->arp_phys = 0;
            t->arp_note = 0;
        }
        engine_block(t);                              /* engine switch: fade, then switch (voice.c) */
        /* ARP turned off, or HOLD released with no key down: drop the latched chord */
        if ((t->armp && !t->p[P_AMODE]) || (t->aholdp && !t->p[P_AHOLD] && !t->arp_phys)) {
            t->nheld = 0;
            if (!t->p[P_AMODE])
                t->arp_phys = 0;
            if (t->arp_note) {
                trk_note_off(t, t->arp_note);
                t->arp_note = 0;
            }
        }
        t->armp = t->p[P_AMODE];
        t->aholdp = t->p[P_AHOLD];
    }
    audition_tick(n);
    keyboard_block();
    uint32_t midi_dispatch_left=64u;
    while (mi_r != mi_w && midi_dispatch_left) {       /* bounded USB-MIDI/TRS burst, order retained */
        uint32_t at = mi_r % MQ, pkt = midi_in_q[at], status = (pkt >> 8) & 0xFFu;
        uint32_t st = status & 0xF0u, ch = status & 0x0Fu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        uint32_t source = midi_in_source[at] ? midi_in_source[at] : 1u, ms = midi_in_ms[at];
        uint32_t time = midi_in_time[at];
        uint16_t pulse_count = midi_in_pulse[at];
        if (midi_render_timed && (int32_t)(time - midi_render_time) > 0)
            break;
        mi_r++;midi_dispatch_left--;
#if TESSERA_MIDI_ONLY
        if (lb_rx(pkt, time)) continue;                /* (LOOPBACK's page open: what comes back is timed, midi_out.c) */
        mi_dev = (uint8_t)(source == 2u ? 2u : 1u);    /* (its input, for THRU's FROM: USB, TRS, or the host's device) */
#if MELODEE_USB_HOST
        if (source != 2u && uh.on && (pkt >> 4 & 15u)) mi_dev = (uint8_t)(2u + (pkt >> 4 & 15u));
#endif
        mon_add(pkt, mi_dev);                          /* (MONITOR's page open: what came, from where) */
        if (status < 0xF0u) midi_thru_raw(pkt);        /* (THRU RAW: as it came) */
#endif
        if (status == 0xF2u) {
            if (selected_clock == source) midi_clock_position(d1 | d2 << 7);
        } else if (status >= 0xF8u) {
            if (selected_clock == source) {
                if (status == 0xFAu || status == 0xFBu || status == 0xFCu) {
                    if (!clock_mode) midi_clock_mode(source);
                    clock_mode = source;
                }
                if (!clock_mode) {                     /* clocks alone cannot claim local transport, but set the */
                    if (status == 0xF8u)               /* tempo (HOME's), and PLAY then follows them (midi_clock.c) */
                        midi_clock_pulse(ms, time, pulse_count);
                    continue;
                }
                if (status == 0xF8u)
                    midi_clock_pulse(ms, time, pulse_count);
                else {
                    if (song.playing)
                        seq_advance(midi_clock_advance(time));
                    midi_clock_transport(status, ms);
                    if (status == 0xFAu || status == 0xFBu) {
                        midi_clock.pulse_count = pulse_count;
                        midi_clock.count_valid = 1;
                    }
                }
                if (song.playing)
                    seq_advance(midi_clock_advance(time));
            }
        } else {
            if (clock_mode && song.playing)
                seq_advance(midi_clock_advance(time));
#if TESS_MPE
            if (st == 0xA0u && !(pkt & 15u))           /* (code index 0, reserved in USB-MIDI: a CLAP note's
                                                        * BRIGHTNESS, tess_core_note_expr: one key's slide) */
                mpe_set(ch, (int32_t)d1, 1, d2);
            else
#endif
            midi_event(st, ch, d1, d2);
        }
    }
#if TESS_MPE
    if (mi_r == mi_w)                                  /* (a CLAP note's TUNING: after the notes queued before it) */
        mpe_tune_take();
#endif
    if(song.playing)resource_release(RES_NOTE_HISTORY);
    if (clock_mode) {
        if (song.playing) {
            uint32_t last = midi_clock.have_pulse ? midi_clock.last_ms : midi_clock.start_ms;
            if (fm1_ms - last > 500u) {
                seq_stop();                         /* cable loss must not leave a running held note */
                midi_clock.tempo_valid = 0;
            } else
                seq_advance(midi_clock_advance(midi_render_timed ? midi_render_time : MIDI_TIME_NOW()));
        }
        if (!song.playing) {
            uint32_t elapsed = (uint32_t)((uint64_t)n * MIDI_BEAT_UNITS / beat_samples());
            cord_seq_begin();
            for (i = 0; i < NPART; i++)
                arp_step(&trk[i], arp_runs(i) ? elapsed : 0u, elapsed);
            cord_seq_end();
            lfo_units = elapsed;
        } else
            lfo_units = lfo_ext_units(n, seq_advanced);
    } else {
        uint32_t left=n;
        if(cin_left) {
            uint32_t beat=beat_samples();if(cin_pos>=beat)cin_pos=beat-1u;
            while(cin_left && left) {
                uint32_t take=beat-cin_pos; if(take>left)take=left;
                cin_pos+=take; left-=take;
                if(cin_pos>=beat) {
                    cin_pos=0; cin_left--;
                    if(cin_left)click_req=((cin_total-cin_left)&3u)?1:2;
                    else { seq_start(); seq_advance(0);
                        for(uint32_t tr=0;tr<NTRK;tr++)if(rec_on(&trk[tr]) && !trk[tr].p[P_AMODE])
                          for(uint32_t i=0;i<cin_n[tr];i++) { uint32_t note=cin_note[tr][i];
                            if(live_held[tr][note>>5]&(1u<<(note&31u)))rec_note(&trk[tr],note,cin_vel[tr][i]); }
                        if(!click_wanted())click_req=2; }
                }
            }
        }
        lfo_units = seq_units_of(n - left);            /* (a count-in: the LFOs run on) */
        if(left) { uint32_t units = int_clock_units(left); seq_advance(units); lfo_units += units; }   /* (mix.c) */
    }
    lfo_block_units = lfo_units;
    lfo_units_run += lfo_units;
    if (song.playing)
        song.tick++;
}
