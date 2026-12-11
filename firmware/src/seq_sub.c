/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess)
 * RATCH after Felucca's per-step RATCH (Leo Kuroshita, Hügelton Instruments; github.com/hugelton/Felucca, 1.4-1.6.1,
 * GPL-3.0-only): the idea and its x1..x4 in equal parts of a step (x8 ours), our own code */
/* SUB, sub-step timing (Tessera; included by seq.c): a step's notes again within the step. RATCH plays them HITS times
 * (x1..x8) in equal parts of the step, after Felucca's per-step RATCH, each hit its share of the step's gate. A step records
 * the notes it plays on its own voice (seq_sub_note), the sequencer arms the repeats after it (seq_sub_arm) and fires
 * them as the step goes on (seq_sub_tick, from seq_grid_tick). x1, or nothing recorded: nothing armed, the step plays
 * as before. Generator tracks: the track's RATCH (the TIMING page); STEP tracks: each step's (step_ratch, its sheet).
 * Not repeated: notes NOTE LENGTH holds (FIXED, HIT), BRANCHed and LINKed notes (another track's voice), and a
 * step that slides or ties into the next. In MIDI clock mode the positions are its musical units, as seq_pos's.
 * SPLIT (TIMING, OCT+ held, any track's; below): a chance a step plays at half its division: DOUBLE two hits, the second
 * a neighbouring note, PUSH the note halfway through the step, MIX tossing again for one or the other */
#define SUB_NOTES (4u + NLANE)
#define SUB_HITS_MAX 8u
#if TESS_OXI
/* SHAPE: where the hits fall (tessera.sub_shape); SWELL and FADE (OXI's repeat ramp; Tessera MIDI, Cosmati, the Daisy): in equal parts,
 * the velocity rising from 30 % to the step's or falling to 30 % (seq_sub_ramp). Older firmware plays them EVEN */
enum { SUB_EVEN, SUB_ACCEL, SUB_DECEL, SUB_SWELL, SUB_FADE, SUB_SHAPES };
#else
enum { SUB_EVEN, SUB_ACCEL, SUB_DECEL, SUB_SHAPES };   /* SHAPE: where the hits fall (tessera.sub_shape) */
#endif
#define SUB_GATE_MIN 32u                                /* samples: a repeat always sounds */
#ifndef SUB_NOTE_ON
#define SUB_NOTE_ON trk_note_on                         /* (tests/hostsim.c: logged as a generator's notes) */
#endif
typedef struct {
    uint32_t next, span, gate;      /* seq_pos of the next repeat, the hits' span, each hit's gate at most */
    int32_t start;                  /* the span's start into the step (below 0: before its line, NUDGE) */
    uint8_t left, n;                /* repeats still to come; the notes recorded */
    uint8_t hits, k, shape;         /* the hits, the next one's number (1..), the track's SHAPE */
    uint8_t note[SUB_NOTES], vel[SUB_NOTES];
} seq_sub_t;
static seq_sub_t seq_sub[NTRK] __attribute__((section(".pool")));
#if TESS_OXI
static uint8_t seq_sub_swell;       /* bit per track: its step's first hit goes out at SWELL's start (midi_out.c midi_out_on) */
static uint32_t seq_sub_ramp(uint32_t shape, uint32_t k, uint32_t n)   /* hit k of n's velocity, % of the step's */
{
    if (n < 2u || (shape != SUB_SWELL && shape != SUB_FADE)) return 100u;
    k = k * 70u / (n - 1u);
    return shape == SUB_SWELL ? 30u + k : 100u - k;
}
static uint32_t seq_sub_shape(uint32_t tr);
static void seq_sub_first(uint32_t tr, uint32_t hits)  /* (before a step's notes: hits it will have, 1 none) */
{
    seq_sub_swell = (uint8_t)(hits > 1u && seq_sub_shape(tr) == SUB_SWELL ? seq_sub_swell | 1u << tr : seq_sub_swell & ~(1u << tr));
}
#else
#define seq_sub_first(tr, hits) ((void)0)
#endif
#if TESS_OXI
/* SEQ > TEMPO > GROOVE's templates (core.h G_GROOVE: midi_out.c mo_groove in Tessera MIDI, oxi_groove_* below in
 * Cosmati and the Daisy): 16 steps from PLAY, each a byte: how late, in 5 % of the step (high nibble), and its
 * velocity, 40 + 5 x the low nibble % (12: as played) */
#if TESS_GENRE2
#define GRV_N 11u                                       /* (+ SHUF16, 2STEP, JUNGLE: the genre tools) */
#else
#define GRV_N 8u
#endif
static const uint8_t GROOVES[GRV_N][16] = {
    {0x0C, 0x2A, 0x1B, 0x2A, 0x3C, 0x2A, 0x1B, 0x2A, 0x0C, 0x2A, 0x1B, 0x2A, 0x3C, 0x2A, 0x1B, 0x2A},   /* LAID: 2, 4 behind */
    {0x0C, 0x5A, 0x3B, 0x6A, 0x0C, 0x5A, 0x3B, 0x6A, 0x0C, 0x5A, 0x3B, 0x6A, 0x0C, 0x5A, 0x3B, 0x6A},   /* DRAG */
    {0x0C, 0x79, 0xDB, 0x99, 0x0C, 0x79, 0xDB, 0x99, 0x0C, 0x79, 0xDB, 0x99, 0x0C, 0x79, 0xDB, 0x99},   /* SHUF8: triplet 8ths */
    {0x0C, 0x68, 0x2B, 0x78, 0x0B, 0x58, 0x2B, 0x88, 0x0C, 0x68, 0x1B, 0x78, 0x0B, 0x58, 0x3B, 0x88},   /* DILLA */
    {0x0B, 0x37, 0x19, 0x4C, 0x0B, 0x37, 0x19, 0x4C, 0x0B, 0x37, 0x19, 0x4C, 0x0B, 0x37, 0x19, 0x4C},   /* SAMBA */
    {0x0A, 0x08, 0x3D, 0x08, 0x0A, 0x08, 0x3D, 0x08, 0x0C, 0x08, 0x3D, 0x08, 0x0A, 0x08, 0x3D, 0x08},   /* SKANK: one drop */
    {0x0C, 0x1A, 0x0B, 0x2B, 0x1C, 0x0A, 0x2B, 0x1A, 0x0B, 0x2C, 0x1A, 0x0B, 0x1C, 0x2B, 0x0A, 0x1B},   /* HUMAN */
    {0x0D, 0x09, 0x0B, 0x09, 0x0C, 0x09, 0x0B, 0x09, 0x0C, 0x09, 0x0B, 0x09, 0x0C, 0x09, 0x0B, 0x0A},   /* ACCENT */
#if TESS_GENRE2
    {0x0C, 0x6A, 0x0B, 0x6A, 0x0C, 0x6A, 0x0B, 0x6A, 0x0C, 0x6A, 0x0B, 0x6A, 0x0C, 0x6A, 0x0B, 0x6A},   /* SHUF16: 16ths swung */
    {0x0C, 0x89, 0x0A, 0x8B, 0x0C, 0x89, 0x0A, 0x8B, 0x0C, 0x89, 0x0A, 0x8B, 0x0C, 0x89, 0x0B, 0x8C},   /* 2STEP: garage's
                                                         * heavy 16th swing, the late ones pushing */
    {0x0D, 0x28, 0x1A, 0x28, 0x0D, 0x28, 0x1B, 0x38, 0x0C, 0x28, 0x1A, 0x28, 0x0D, 0x38, 0x1B, 0x28},   /* JUNGLE: a break's
                                                         * ghosts soft and a touch late */
#endif
};
/* step k's byte of GROOVE g (1..), its AMOUNT applied (the genre tools: % of the late and of the accent; 100 as it is) */
static uint32_t grv_byte(uint32_t g, uint32_t k)
{
    uint32_t b = GROOVES[(g - 1u) % GRV_N][k & 15u];
#if TESS_GENRE2
    uint32_t a = tessera.grv_amt;
    if (a < 100u) {
        int32_t v = 12 + ((int32_t)(b & 15u) - 12) * (int32_t)a / 100;   /* (12: as played) */
        b = ((b >> 4) * a + 50u) / 100u << 4 | (uint32_t)(v < 0 ? 0 : v > 15 ? 15 : v);
    }
#endif
    return b;
}
#if !TESSERA_MIDI_ONLY
/* GROOVE in Cosmati and the Daisy: the sequencer's, so the voices and an EXT track's MIDI both follow. A step's notes
 * held back by its late (seq_nudge_step, seq_gen_step, as HUMAN TIME) and its velocity scaled (voice.c trk_note_on,
 * oxi_note_on). A track stepped by its CLOCK cord: none */
static int seq_clocked(const track_t *t);
static uint32_t oxi_groove_byte(const track_t *t)      /* this step's byte; 0: no GROOVE */
{
    uint32_t g = (uint32_t)song.g[G_GROOVE], k = trk_index(t) % NTRK;
    if (!g || g > GRV_N || !song.playing || seq_clocked(t) || seq_run_step[k] == 0xFFFFFFFFu) return 0;
    return grv_byte(g, seq_run_step[k]);
}
static uint32_t oxi_groove_late(const track_t *t, uint32_t span)   /* the step this much late, in span's units */
{
    return span / 20u * (oxi_groove_byte(t) >> 4);
}
#endif
#endif
static uint8_t seq_sub_rec;         /* bit per track: its step is recording into seq_sub[] (the pool is not cleared at boot) */
static uint8_t seq_sub_armed;       /* bit per track: repeats to come */
/* NUDGE (STEP tracks): a step's notes NUDGE 16ths of a step late (> 0: held on its line, played as the step goes on) or
 * early (< 0: played near the end of the step before; its own line then plays nothing). Not across a pattern's or a
 * song's turn, nor while recording: there the next step is not certain yet, so it plays on its line */
static struct {
    step_t s;                       /* the step held (its change applied, STEP EVOLVE) */
    uint32_t at, span, period, skip; /* held: where it plays, into its step; the step's length; seq_step's period, skip */
    uint32_t lead;                  /* early: how far before its line it played */
    uint8_t hits;                   /* its RATCH */
} seq_nudge[NTRK] __attribute__((section(".pool")));
static uint8_t seq_nudge_due;       /* bit per track: a step held, to play at seq_nudge[].at */
static uint8_t seq_nudge_early;     /* bit per track: the next step played already */
/* HUMAN TIME (TIMING, any track's): its step late by up to TESS_HUMAN_MS ms, as a player a little behind the beat, never
 * early, never more than a quarter of the step; drawn from the track's SEED and the steps since PLAY (its own stream:
 * the notes the generators draw stay as they were), so a piece replays the same. TWEAK's HUMAN on a STEP track: its
 * notes' velocity and length, from a stream of their own (a generator's: tessera.c, with its notes) */
static uint8_t seq_hum_due;         /* bit per track: a generator step held, to play at seq_hum_at */
static uint32_t seq_hum_at[NTRK], seq_hum_span[NTRK], seq_hum_n[NTRK], seq_humv_n[NTRK];
static int32_t cord_tess_get(uint32_t tr, uint32_t x);   /* (cord.c) */
static uint32_t seq_human_late(uint32_t tr, uint32_t span);
enum { SPLIT_NONE, SPLIT_DOUBLE, SPLIT_PUSH };          /* what SPLIT made of this step (seq_split_toss) */
static uint8_t seq_split[NTRK];
static uint32_t seq_split_n[NTRK];                      /* SPLIT's draws since PLAY */
static uint32_t seq_split_step(const track_t *t, const step_t *s, uint32_t tr);
static void seq_split_done(track_t *t, uint32_t tr);

#if TESS_FLOURISH
/* FLOURISH (Tessadub in Cosmati, step 5; an 8-track build's): a track's move on the last bar of every 2, 4 or 8 bars
 * since PLAY (WHERE), on its last step (HEAT 1) or last two (HEAT 2, 3), every time: a composition, not dice. Applied
 * to what the step plays anyway, generator or STEP, through the hooks core.h lists: DOUBLE each note twice (drums a
 * roll, x2..x4), DROP silent, ECHO thrown to the echo (HEAT 3: its REPEAT lifted), OCTAVE an octave away (BASS down, the
 * rest up; drums a roll as DOUBLE). Octaves only, so nothing leaves the key. The kind by the track's ENTRIES ROLE
 * (AUTO's guess counted) and DRUM / ATLAS */
uint32_t tessera_role(uint32_t tr);                    /* (entries.c) */
int entries_throw(uint32_t tr);                        /* (entries.c: ENTRIES THROW, the track leaves on the next line) */
#if TESS_GENRE
static uint32_t entries_build_hits(uint32_t tr);        /* (entries.c: BUILD's roll) */
#endif
static uint32_t tess_steps_per_bar(const track_t *t);   /* (tessera.c) */
enum { FL_ROLE_BASS = 1, FL_ROLE_RHYTHM = 2 };          /* (entries.c ET_BASS, ET_RHYTHM: checked there) */
static void fl_step(const track_t *t, uint32_t tr)
{
    uint32_t b = 1u << tr, spb, cur, w, n, heat, last, drums, role;
    fl_shut &= (uint8_t)~b;
    fl_throw &= (uint8_t)~b;
    fl_throw_fb &= (uint8_t)~b;
    fl_hits[tr] = 0;
    fl_semi[tr] = 0;
#if TESS_GENRE
    if ((fl_hits[tr] = (uint8_t)entries_build_hits(tr)) != 0u) return;   /* (BUILD's roll: entries.c) */
#endif
    if (tr >= TESSERA_TRACKS || !(spb = tess_steps_per_bar(t))) return;
    if (seq_run_step[tr] % spb == spb - 1u && entries_throw(tr)) {   /* ENTRIES THROW: the last step before a cut exit */
        fl_throw |= (uint8_t)b;
        return;
    }
    if (!tessera.fl_where[tr]) return;
    cur = seq_run_step[tr];                            /* (this step, from 0 at PLAY) */
    w = 1u << tessera.fl_where[tr];                    /* (2, 4, 8 bars) */
    heat = tessera.fl_heat[tr];
    n = heat ? 2u : 1u;
    if (n > spb) n = spb;
    if ((cur / spb) % w != w - 1u || cur % spb < spb - n) return;
    last = cur % spb == spb - 1u;
    role = tessera_role(tr);
    drums = drum_track(t) || tessera.mode[tr] == TESS_ENG_GRIDS || role == FL_ROLE_RHYTHM;
    switch (tessera.fl_what[tr]) {
    case FL_DROP:
        fl_shut |= (uint8_t)b;
        break;
    case FL_ECHO:
        fl_throw |= (uint8_t)b;
        if (heat == 2u) fl_throw_fb |= (uint8_t)b;
        break;
    case FL_OCTAVE:
        if (!drums) {
            fl_semi[tr] = (int8_t)(role == FL_ROLE_BASS ? -12 : 12);
            break;
        }                                              /* (drums: a roll, as DOUBLE) */
        /* fall through */
    default:                                           /* (DOUBLE) */
        fl_hits[tr] = (uint8_t)(!drums ? 2u : heat == 2u ? (last ? 4u : 3u) : last && heat ? 3u : 2u);
        break;
    }
}
/* the hits a step plays: FLOURISH's roll in place of its own, when there is one */
static uint32_t fl_hits_or(uint32_t tr, uint32_t hits) { return tr < NTRK && fl_hits[tr] ? fl_hits[tr] : hits; }
#else
#define fl_step(t, tr) ((void)0)
#define fl_hits_or(tr, hits) (hits)
#endif

/* PLAY, STOP: nothing recorded, armed or held on any track (STRUM: nothing queued, ALT from UP) */
static void seq_sub_clear(void)
{
    seq_sub_rec = seq_sub_armed = seq_nudge_due = seq_nudge_early = seq_hum_due = seq_st_alt = 0;
#if TESS_FLOURISH
    fl_shut = fl_throw = fl_throw_fb = 0;
    for (uint32_t k = 0; k < NTRK; k++) fl_hits[k] = 0, fl_semi[k] = 0;
#endif
    for (uint32_t k = 0; k < NTRK; k++)
        seq_hum_n[k] = seq_humv_n[k] = seq_split_n[k] = seq_split[k] = arp_draws[k] = seq_st[k].n = 0;
}

/* A step starts: what it plays is recorded from here, the last step's repeats are dropped */
static void seq_sub_begin(const track_t *t)
{
    uint32_t tr = trk_index(t);
    seq_sub[tr].n = 0;
    seq_sub[tr].left = 0;
    seq_sub_rec |= (uint8_t)(1u << tr);
    seq_sub_armed &= (uint8_t)~(1u << tr);
}

/* A note the step plays on its own voice: repeated if the step ratchets (a note already recorded is not doubled) */
static void seq_sub_note(const track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t tr = trk_index(t), i;
    seq_sub_t *s = &seq_sub[tr];
    if (!(seq_sub_rec & (1u << tr)) || s->n >= SUB_NOTES) return;
    for (i = 0; i < s->n; i++)
        if (s->note[i] == note) return;
    s->note[s->n] = (uint8_t)note;
    s->vel[s->n] = (uint8_t)(vel < 1u ? 1u : vel > 127u ? 127u : vel);
    s->n++;
}

/* Something to repeat: notes recorded and still sounding (seq_notes, the step's GATE), no slide or tie held over */
static int seq_sub_can(const track_t *t)
{
    uint32_t tr = trk_index(t);
    return (seq_sub_rec & (1u << tr)) && seq_sub[tr].n && t->seq_n && !t->seq_hold;
}

/* where hit k of n falls, samples into span: EVEN k equal parts (as ever), ACCEL 1 - (1 - k/n)^2 (closer and closer),
 * DECEL (k/n)^2 (further apart). 32 bits: span * 64 stays below 2^32 for any step up to 4 bars at 20 BPM */
static uint32_t seq_sub_at(uint32_t span, uint32_t k, uint32_t n, uint32_t shape)
{
    if (shape == SUB_ACCEL) return span * (n * n - (n - k) * (n - k)) / (n * n);
    if (shape == SUB_DECEL) return span * (k * k) / (n * n);
    return span / n * k;
}
static int32_t seq_sub_pos(const seq_sub_t *s, uint32_t k)   /* (hit k: into the step) */
{
    return s->start + (int32_t)seq_sub_at(s->span, k, s->hits, s->shape);
}
static uint32_t seq_sub_gap(const seq_sub_t *s, uint32_t k)   /* (from hit k to the next, or to the span's end) */
{
    return seq_sub_at(s->span, k + 1u, s->hits, s->shape) - seq_sub_at(s->span, k, s->hits, s->shape);
}

#if TESS_OXI
static uint32_t seq_sub_shape(uint32_t tr)            /* the track's SHAPE (SPLIT: halfway, whatever the SHAPE) */
{
    return tr < TESSERA_TRACKS && tessera.sub_shape[tr] < SUB_SHAPES && seq_split[tr] != SPLIT_DOUBLE ?
           tessera.sub_shape[tr] : (uint32_t)SUB_EVEN;
}
#endif
/* After the step played: hits (1..8) in equal parts of span (the step's length, swing included, from where its first hit
 * played: start samples into the step, below 0 before its line); the first hit, which sounds already, gets its share of
 * the gate too. Recording ends here */
static void seq_sub_arm(track_t *t, uint32_t hits, uint32_t span, int32_t start)
{
    uint32_t tr = trk_index(t);
    seq_sub_t *s = &seq_sub[tr];
    int can = seq_sub_can(t);
    seq_sub_rec &= (uint8_t)~(1u << tr);
#if TESS_OXI
    seq_sub_swell &= (uint8_t)~(1u << tr);
#endif
    if (!can || hits < 2u) return;
    if (hits > SUB_HITS_MAX) hits = SUB_HITS_MAX;
    s->span = span;
    s->start = start;
    s->hits = (uint8_t)hits;
#if TESS_OXI
    s->shape = (uint8_t)seq_sub_shape(tr);
#else
    s->shape = tr < TESSERA_TRACKS && tessera.sub_shape[tr] < SUB_SHAPES && seq_split[tr] != SPLIT_DOUBLE ?
               tessera.sub_shape[tr] : (uint8_t)SUB_EVEN;   /* (SPLIT: halfway, whatever the SHAPE) */
#endif
    s->gate = t->seq_off / hits;                        /* (each hit's share, at most its gap: seq_sub_gap) */
    if (s->gate > span / hits && s->shape == SUB_EVEN) s->gate = span / hits;
    s->k = 1;
    s->next = seq_sub_pos(s, 1) > 0 ? (uint32_t)seq_sub_pos(s, 1) : 0u;   /* (from the step's start: a block late is still
                                                         * in time) */
    s->left = (uint8_t)(hits - 1u);
    t->seq_off = s->gate < seq_sub_gap(s, 0) ? s->gate : seq_sub_gap(s, 0);
    if (t->seq_off < SUB_GATE_MIN) t->seq_off = SUB_GATE_MIN;
    seq_sub_armed |= (uint8_t)(1u << tr);
}

/* As the step goes on (seq_pos moved, cur_len the step's length): each repeat due plays the recorded notes again */
static void seq_sub_tick(track_t *t, uint32_t cur_len)
{
    uint32_t tr = trk_index(t), i;
    seq_sub_t *s = &seq_sub[tr];
    if (!(seq_sub_armed & (1u << tr))) return;
    while (s->left && t->seq_pos >= s->next && s->next < cur_len) {
        seq_release(t);
        seq_st[tr].n = 0;                               /* (STRUM: the repeat strikes all of it) */
        for (i = 0; i < s->n; i++) {
#if TESS_OXI
            uint32_t v = s->vel[i] * seq_sub_ramp(s->shape, s->k, s->hits) / 100u;
            SUB_NOTE_ON(t, s->note[i], v ? v : 1u);
#else
            SUB_NOTE_ON(t, s->note[i], s->vel[i]);
#endif
            t->seq_notes[i] = s->note[i];
        }
        t->seq_n = s->n;
        t->seq_off = s->gate < seq_sub_gap(s, s->k) ? s->gate : seq_sub_gap(s, s->k);
        if (t->seq_off < SUB_GATE_MIN) t->seq_off = SUB_GATE_MIN;
        s->k++;
        s->next = seq_sub_pos(s, s->k) > 0 ? (uint32_t)seq_sub_pos(s, s->k) : 0u;
        s->left--;
    }
    if (!s->left) seq_sub_armed &= (uint8_t)~(1u << tr);
}

/* ---- NUDGE: a STEP track's steps off their lines */
static void seq_step(track_t *t, const step_t *s, uint32_t period, uint32_t skip);   /* (seq.c) */
/* a STEP track's step s plays now, at samples into its span (0: on its line), its RATCH armed */
static void seq_sub_play(track_t *t, const step_t *s, uint32_t period, uint32_t span, uint32_t skip, uint32_t at)
{
    uint32_t tr = trk_index(t), hits = fl_hits_or(tr, seq_split[tr] == SPLIT_DOUBLE ? 2u : step_ratch(s));   /* (FLOURISH's
                                                         * roll first) */
    if (hits > 1u) seq_sub_begin(t);
    seq_sub_first(tr, hits);
    seq_step(t, s, period, skip);
    if (hits > 1u) seq_sub_arm(t, seq_sub_can(t) ? hits : 1u, span - at, (int32_t)at);
    seq_split_done(t, tr);
}
/* the step on its line (seq_grid_tick): played now, or held for its NUDGE (> 0) and HUMAN TIME, or, played early
 * already (< 0), its RATCH armed from where it played */
static void seq_nudge_step(track_t *t, const step_t *s, uint32_t period, uint32_t span, uint32_t skip)
{
    uint32_t tr = trk_index(t), at;
    int32_t ng = step_nudge(s);
    seq_split[tr] = SPLIT_NONE;
    if (seq_nudge_early & (1u << tr)) {
        seq_nudge_early &= (uint8_t)~(1u << tr);
        if (seq_nudge[tr].hits > 1u)
            seq_sub_arm(t, seq_sub_can(t) ? seq_nudge[tr].hits : 1u, span, -(int32_t)seq_nudge[tr].lead);
        return;
    }
    seq_nudge_due &= (uint8_t)~(1u << tr);
    seq_split[tr] = (uint8_t)seq_split_step(t, s, tr);
    at = (ng > 0 ? span * (uint32_t)ng / 16u : 0u) + (ng < 0 ? 0u : seq_human_late(tr, span));   /* (an early NUDGE:
                                                     * no HUMAN; it plays on its line here) */
    if (seq_split[tr] == SPLIT_PUSH) at += span / 2u;
#if TESS_OXI && !TESSERA_MIDI_ONLY
    if (ng >= 0) at += oxi_groove_late(t, span);        /* (GROOVE, on top: Cosmati, the Daisy) */
#endif
    if (at > span * 15u / 16u) at = span * 15u / 16u;   /* (no later than NUDGE's latest) */
    if (!at) {
        seq_sub_play(t, s, period, span, skip, 0);
        return;
    }
    seq_nudge[tr].s = *s;
    seq_nudge[tr].at = at;
    seq_nudge[tr].span = span;
    seq_nudge[tr].period = period;
    seq_nudge[tr].skip = skip;
    seq_nudge_due |= (uint8_t)(1u << tr);
}
/* As a STEP track's step goes on (cur_len its length, len the pattern's): a held step plays when its place comes; the
 * next step plays early when its NUDGE (< 0) brings it into this one */
static void seq_nudge_tick(track_t *t, uint32_t period, uint32_t cur_len, uint32_t len)
{
    uint32_t tr = trk_index(t), ni, ns, next_len, lead;
    const step_t *s;
    if ((seq_nudge_due & (1u << tr)) && t->seq_pos >= seq_nudge[tr].at && t->seq_pos < cur_len) {
        seq_nudge_due &= (uint8_t)~(1u << tr);
        seq_sub_play(t, &seq_nudge[tr].s, seq_nudge[tr].period, seq_nudge[tr].span, seq_nudge[tr].skip, seq_nudge[tr].at);
    }
    if ((seq_nudge_early & (1u << tr)) || t->seq_pos >= cur_len || chain.running || song.rec || seq_erase_active(t))
        return;
    ni = seq_dir_next(t, len);
    ns = (SEQ_D(t).slot + 1u) % (len ? len : 1u);        /* (its step of time: the pass, SWING) */
    if (!ns && t->pattern_next < NPAT) return;         /* (the next pattern's first step: on its line) */
    s = &seq_steps(t)[ni];
    if (step_nudge(s) >= 0) return;
    next_len = step_samples(t, period, ns);
    lead = next_len * (uint32_t)-step_nudge(s) / 16u;
    if (t->seq_pos + lead < cur_len) return;
    {   /* its turn: played as if on its line (seq_idx and, step 0, seq_pass: the next pass's; STEP EVOLVE's change),
         * its RATCH armed on the line */
        step_t sv, tv;
        uint16_t was = t->seq_idx, was_slot = SEQ_D(t).slot;
        uint8_t rev = SEQ_D(t).rev, cont = SEQ_D(t).cont;
        SEQ_D(t).rev = SEQ_D(t).nrev;                    /* (a tied run backwards: as on its line, seq_dir.c) */
        SEQ_D(t).cont = (uint8_t)(SEQ_D(t).nrev && seq_dir_cont(t, was % (len ? len : 1u), ni, len ? len : 1u));
        t->seq_idx = (uint16_t)ni;
        SEQ_D(t).slot = (uint16_t)ns;
        t->seq_pass += !ns;
        s = seq_dir_tie(t, s, &tv, len ? len : 1u);
        s = tessera_step_vary(t, s, &sv);
        s = step_acc(t, s, &sv, t->seq_pass);
        seq_nudge[tr].s = *s;
        seq_nudge[tr].hits = (uint8_t)step_ratch(s);
        seq_nudge[tr].lead = cur_len - t->seq_pos;
        if (seq_nudge[tr].hits > 1u) seq_sub_begin(t);
        seq_sub_first(tr, seq_nudge[tr].hits);
        seq_step(t, &seq_nudge[tr].s, step_gate(s) ? next_len : period, 0);
        t->seq_idx = was;
        SEQ_D(t).slot = was_slot;
        SEQ_D(t).rev = rev; SEQ_D(t).cont = cont;
        t->seq_pass -= !ns;
        seq_nudge_early |= (uint8_t)(1u << tr);
    }
}

/* ---- HUMAN: a step a little late (HUMAN TIME), a STEP track's notes a little uneven (TWEAK's HUMAN) */
static uint32_t seq_hum_draw(uint32_t tr, uint32_t n, uint32_t salt)   /* draw n of track tr's stream salt */
{
    uint32_t x = ((uint32_t)tessera.seed[tr] << 16 ^ n ^ salt) * 0x9E3779B1u;
    x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12;
    return x;
}
static uint32_t seq_human_late(uint32_t tr, uint32_t span)   /* samples late, 0..: this step's draw */
{
    uint32_t ms = tr < TESSERA_TRACKS ? (uint32_t)cord_tess_get(tr, TX_SUB_HUMAN) : 0u, x, most;
    if (!ms) return 0;
    x = seq_hum_draw(tr, seq_hum_n[tr]++, 0x48554Du);
    most = seq_units_of(FS / 100u * ms / 10u);          /* (FS / 1000 samples a ms, in the sequencer's units) */
    if (most > span / 4u) most = span / 4u;
    return most ? x % (most + 1u) : 0u;
}
/* TWEAK's HUMAN on a STEP track's step: its notes' velocity moved by up to HUMAN / 5 either way (the return), *cut
 * percent left off its gate (up to HUMAN / 2), as a generator's (tessera.c). HUMAN 0, another track: none, no draw */
static int32_t seq_human_vel(uint32_t tr, uint32_t *cut)
{
    uint32_t h, j, x;
    *cut = 0;
    if (tr >= TESSERA_TRACKS || tessera.mode[tr] != TESS_ENG_OFF) return 0;
    h = (uint32_t)cord_tess_get(tr, TX_TW_HUMAN);
    if (!h) return 0;
    x = seq_hum_draw(tr, seq_humv_n[tr]++, 0x56454Cu);
    j = h / 5u;
    *cut = (x >> 16) % (h / 2u + 1u);
    return (int32_t)((x & 0xFFFFu) % (2u * j + 1u)) - (int32_t)j;
}
/* ---- SPLIT: the toss on the step's line, on a stream of its own (HUMAN's way: a generator picks the same notes with it
 * on or off, a piece replays the same, ROLL's SEED gives new tosses). Never the bar's or the pattern's first step, nor
 * while the track records. SPLIT 0, or a step left as written: no draw. Its gate halved, DOUBLE's by seq_sub_arm */
static uint32_t tess_steps_per_bar(const track_t *t);   /* (tessera.c) */
static uint32_t seq_split_toss(const track_t *t, uint32_t tr)
{
    uint32_t amt = tr < TESSERA_TRACKS ? (uint32_t)cord_tess_get(tr, TX_SUB_SPLIT) : 0u, x, how;
    if (!amt || !t->seq_idx || !(seq_run_step[tr] % tess_steps_per_bar(t)) ||
        ((recording_tracks | song.rec) & (1u << tr)) || seq_erase_active(t)) return SPLIT_NONE;
    x = seq_hum_draw(tr, seq_split_n[tr]++, 0x53504Cu);
    if ((x & 0xFFFFu) % 100u >= amt) return SPLIT_NONE;
    how = tessera.sub_split_how[tr];
    if (how == TESS_SPLIT_MIX) how = (x >> 16) & 1u;
    return how == TESS_SPLIT_PUSH ? SPLIT_PUSH : SPLIT_DOUBLE;
}
/* a STEP track's step: as written if it ratchets, comes early, is a tie, rest or timed notes, slides or is slid into */
static uint32_t seq_split_step(const track_t *t, const step_t *s, uint32_t tr)
{
    uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u;
    if (step_ratch(s) > 1u || step_nudge(s) < 0 || s->time != ST_NOTE || (!s->n && !s->hit) ||
        (s->flags & (SF_SLIDE | SF_RECORDED)) || (t->seq_hold && t->seq_n) ||
        seq_steps(t)[(t->seq_idx + 1u) % len].time == ST_TIE) return SPLIT_NONE;
    return seq_split_toss(t, tr);
}
/* The step played. PUSH: half its gate. DOUBLE, armed: the second hit's notes a degree away (seq_sub[].note[] is only read
 * for the repeats): a generator's up or down, tossed, a STEP track's toward the next written note, as ADORN; a drum hit
 * the same hit again */
static void seq_split_done(track_t *t, uint32_t tr)
{
    seq_sub_t *s = &seq_sub[tr];
    uint32_t i;
    int32_t deg = 1;
    if (seq_split[tr] == SPLIT_PUSH) {
        if (t->seq_n && !t->seq_hold) t->seq_off = t->seq_off / 2u < SUB_GATE_MIN ? SUB_GATE_MIN : t->seq_off / 2u;
        return;
    }
    if (seq_split[tr] != SPLIT_DOUBLE || !(seq_sub_armed & (1u << tr)) || drum_track(t) ||
        tessera.mode[tr] == TESS_ENG_GRIDS) return;
    if (tessera.mode[tr] != TESS_ENG_OFF) {
        if (!(seq_hum_draw(tr, seq_split_n[tr], 0x444547u) & 1u)) deg = -1;
    } else {
        uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u;
        for (i = 1; i < len; i++) {
            const step_t *n = &seq_steps(t)[(t->seq_idx + i) % len];
            if (n->time != ST_NOTE || !n->n) continue;
            if ((int32_t)n->note[0] + tessera_key_now(tr) < (int32_t)s->note[0]) deg = -1;
            break;
        }
    }
    for (i = 0; i < s->n; i++) s->note[i] = (uint8_t)clamp(tessera_pitch_turn(t, s->note[i], deg, 0), 0, 127);
}

static void seq_gen_play(track_t *t, uint32_t tr, uint32_t span, uint32_t at)   /* the generator step, at samples in */
{
    seq_sub_begin(t);                                   /* (SUB: the notes it plays recorded, its RATCH armed) */
    seq_sub_first(tr, tr < TESSERA_TRACKS && tessera.mode[tr] != TESS_ENG_OFF ? 1u + (cord_tess_get(tr, TX_SUB_RATCH) > 0) : 1u);
    tessera_clock_step(t);                              /* (SWELL: RATCH on, its CHANCE not drawn yet: a lone hit soft) */
    seq_sub_arm(t, !seq_sub_can(t) ? 1u : fl_hits_or(tr, seq_split[tr] == SPLIT_DOUBLE ? 2u : tessera_ratchet(tr)),
                span > at ? span - at : 1u, (int32_t)at);
    seq_split_done(t, tr);
}
/* a generator track's step on its line: played now, or held for HUMAN (one still held from the last step plays
 * first: its place did not come, a DIV change) */
static void seq_gen_step(track_t *t, uint32_t tr, uint32_t span)
{
    uint32_t late;
    if (seq_hum_due & (1u << tr)) {
        seq_hum_due &= (uint8_t)~(1u << tr);
        seq_split[tr] = SPLIT_NONE;
        seq_gen_play(t, tr, 1u, 0u);
    }
    seq_split[tr] = (uint8_t)(cord_tess_get(tr, TX_SUB_RATCH) ? SPLIT_NONE : seq_split_toss(t, tr));   /* (RATCH wins; its CHANCE is
                                                         * only drawn after the notes, so the whole track) */
    late = seq_human_late(tr, span);
    if (seq_split[tr] == SPLIT_PUSH) late += span / 2u; /* (HUMAN's on top; at most 3/4 of the step) */
#if TESS_OXI && !TESSERA_MIDI_ONLY
    late += oxi_groove_late(t, span);                   /* (GROOVE, on top: Cosmati, the Daisy) */
    if (late > span * 15u / 16u) late = span * 15u / 16u;
#endif
    if (!late) { seq_gen_play(t, tr, span, 0u); return; }
    seq_hum_at[tr] = late;
    seq_hum_span[tr] = span;
    seq_hum_due |= (uint8_t)(1u << tr);
}
static void seq_gen_tick(track_t *t, uint32_t cur_len)   /* as the step goes on: a held step when its place comes */
{
    uint32_t tr = trk_index(t);
    if ((seq_hum_due & (1u << tr)) && t->seq_pos >= seq_hum_at[tr] && t->seq_pos < cur_len) {
        seq_hum_due &= (uint8_t)~(1u << tr);
        seq_gen_play(t, tr, seq_hum_span[tr], seq_hum_at[tr]);
    }
}
