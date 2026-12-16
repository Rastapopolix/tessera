/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
#ifndef TESSERA_H
#define TESSERA_H

#include <stdint.h>
#include "gen.h"

#ifndef CORE_TRACKS
#define CORE_TRACKS 4             /* (core.h: the build's tracks, 4 or 8) */
#endif
#define TESSERA_TRACKS CORE_TRACKS
#define TESS_MV_STYLES 5u                           /* MOVES STYLE: DUB TECHNO HOUSE HIP-HOP DNB (entries.c MV_RULES) */
#if CORE_TRACKS > 4
#define TESS_PK_TRACKS 4u         /* the tracks a Tessera block (a .tsp's) packs: the FM-1's 1..4; 5..8 keep their state */
#else
#define TESS_PK_TRACKS TESSERA_TRACKS
#endif

/* Engine types per track */
enum {
    TESS_ENG_OFF = 0,     /* Track native step sequencer */
    TESS_ENG_TURING,      /* 16-bit shift register */
    TESS_ENG_EUCLID,      /* Euclidean rhythm generator */
    TESS_ENG_MARKOV,      /* 1st-order Markov pitch matrix */
    TESS_ENG_MORPH,       /* Vector/Morph interpolation */
    TESS_ENG_GRIDS,       /* Grids' drum map: kick, snare, hat */
    TESS_ENG_BOUNCE,      /* a ball in a box: a wall hit plays */
    TESS_ENG_AWAKE,       /* two loops added (norns' Awake) */
    TESS_ENG_POLY,        /* four rhythms advance four steps (EuroPi's Polyrhythmic Sequencer) */
    TESS_ENG_QUAD,        /* a row each of a 4 x 4 grid the tracks share (norns' initenere) */
    TESS_ENG_CONSTEL,     /* a ship catches the stars of a scrolling sky into a loop (norns' Constellation) */
    TESS_ENG_SERIES,      /* Nørgård's infinity series (norns' nørgård) */
    TESS_ENG_CHORD,       /* the chord pad: a progression's chords in the track's scale (QNT CHRD: the others follow) */
    TESS_ENG_ANSWER,      /* the keys' phrase answered with fading variations and echoes (after Zen-1; answer.c) */
#if GEN_CELLS
    TESS_ENG_CELLS,       /* Tessera MIDI's: a row of cells living by a rule, a generation each time round (after
                           * Anemoia's TREE). Never saved as itself: TURING and a mark (tessera.c tess_put_v9) */
#endif
#if GEN_GROW
    TESS_ENG_GROW,        /* Tessera MIDI's: an L-system plant read as it grows (after jaseknighter's Flora, norns).
                           * Never saved as itself: TURING and CELLS' mark with its own (tessera.c tess_put_cells) */
#endif
    TESS_ENG_COUNT
};
#define TESS_CELLS GEN_CELLS
#define TESS_GROW GEN_GROW
#define TESS_CL_RULE0 6u                                 /* CELLS' RULE by default: 110 (Anemoia's) */
#define TESS_CL_SPAN0 2u                                 /* .. its SPAN: two octaves */
/* CELLS (an elementary automaton, cut 2026-10-20 as too like the others) had 12 in blocks up to version 11: such a
 * track loads as TURING (tess_v11_track); CHORD has 12 from version 12 */
#define TESS_ENG_RETIRED_CELLS 12u

/* The generators' own state lives in gen.h (the names below kept for the adapter and the UI) */
typedef gen_turing_t tessera_turing_t;
typedef gen_euclid_t tessera_euclid_t;
typedef gen_markov_t tessera_markov_t;
typedef gen_morph_t  tessera_morph_t;
typedef gen_grids_t  tessera_grids_t;
typedef gen_bounce_t tessera_bounce_t;
typedef gen_awake_t  tessera_awake_t;
typedef gen_poly_t   tessera_poly_t;
typedef gen_quad_t   tessera_quad_t;
typedef gen_constel_t tessera_constel_t;
typedef gen_series_t tessera_series_t;
#if TESS_CELLS
typedef gen_cells_t tessera_cells_t;
#endif
#if TESS_GROW
typedef gen_grow_t tessera_grow_t;
#endif
typedef gen_chord_t  tessera_chord_t;

/* ANSWER (answer.c): the notes played on the track's keys (up to 16) are its phrase; it answers it, after a gap, with
 * variations (vary.c), echoes, each answer softer until it forgets. The saved part; what plays now is tess_an */
#define TESS_AN_NOTES 16u
#define TESS_AN_AT_MAX 63u                          /* a note's step in the phrase: 0..63 */
#define TESS_AN_STOP_MS 1500u                       /* stopped: a key after this pause starts a new phrase */
enum { TESS_AN_ASPLAYED, TESS_AN_REVERSE, TESS_AN_SHUFFLE, TESS_AN_ORDERS };
enum { TESS_AN_SHORT, TESS_AN_MID, TESS_AN_LONG, TESS_AN_LENS };   /* LEN: the four loops at the top of FADE */
enum { TESS_AN_ARP, TESS_AN_TRUE, TESS_AN_CHORDS };   /* TX_AN_CHORD: ARP spreads notes played together one a step
                                                       * apart (the old, default behaviour); TRUE lets them share a
                                                       * step, a real chord */
enum { TESS_AN_REPLY, TESS_AN_BEND, TESS_AN_MODES };   /* TX_AN_MODE: REPLY waits for the phrase to end and answers it
                                                       * (the old, default behaviour); BEND repeats each note TIME steps
                                                       * later as it is played, a delay that drifts and breaks */
#define TESS_AN_TIME_MAX 16u                        /* TX_AN_TIME: BEND's repeat time, 1..16 steps */
/* CHAIN PHRASE 32 and 64 bars (an 8-track build's: form_chain.c FC_PHRASE_BARS); a project with one read by the FM-1
 * or older firmware plays 8-bar phrases there (fc_bars) */
#ifndef TESS_PHRASE_LONG
#if defined(CORE_TRACKS) && CORE_TRACKS > 4
#define TESS_PHRASE_LONG 1
#else
#define TESS_PHRASE_LONG 0
#endif
#endif
#define TESS_FC_PHRASES (TESS_PHRASE_LONG ? 5u : 3u)   /* PHRASE's values: 4, 8, 16 (, 32, 64) bars */
/* the genre tools (an 8-track build's: Tessera MIDI, Cosmati, the Daisy): the genre FORMs and their feel (entries.c
 * GENRE FORMS), BUILD into a section (entries.c), FOLLOW RHYTHM NOKICK / AFTER (tessera.c) and the KICK mod source
 * (cord.c); saved in TSP_GENRE, which the FM-1 and older firmware skip */
#ifndef TESS_GENRE
#define TESS_GENRE TESS_PHRASE_LONG
#define TESS_ET_REL TESS_GENRE                        /* ENTRIES' RELATE (entries.c et_rel): the 8-track builds' */
#define TESS_ER_N (1u + 2u * TESSERA_TRACKS)        /* RELATE's values: OFF, SWAP T1..T8, WITH T1..T8 */
#endif
/* BUILD (CHAIN's sheet): INTO OFF, A, B, C or NEW (any new letter); BARS 1, 2, 4 (the default), 8, 16; CUT on the
 * build's last bar: OFF, KICK (the kicks of the drum and ATLAS tracks), BASS (the BASS role's tracks), BOTH */
/* genre tools 6 and 8 (TESS_GENRE2, core.h: not Tessera MIDI): HAT ROLLS on an ATLAS track (tessera.c tess_hat_roll: OFF, SOME, MORE, LOTS), GROOVE's
 * AMOUNT and its 16th templates past ACCNT (seq_sub.c GROOVES), CHORD HIT STAB (gen.c) and the MIDI ECHO's CC per repeat
 * and LOUD (midi_out.c mfx_on_at: only notes of velocity TESS_LOUD and up echo, a step's throw); saved in TSP_GENRE2 */
#define TESS_HR_LEVELS 4u
#ifdef G_GROOVE                                     /* (GROOVE: core.h, the OXI-style builds'; another 8-track build saves OFF) */
#define TESS_GRV_NOW() ((uint32_t)song.g[G_GROOVE])
#define TESS_GRV_SET(v) (song.g[G_GROOVE] = (int16_t)(v))
#else
#define TESS_GRV_NOW() 0u
#define TESS_GRV_SET(v) ((void)(v))
#endif
#define TESS_GRV_OLD 8u                             /* GROOVE's values older firmware knows (ACCNT the last) */
#define TESS_LOUD 110u
#define TESS_ECC_OPEN0 100u                         /* ECHO CC: the dry note's value, then STEP a repeat */
#define TESS_ECC_STEP0 (-16)
#define TESS_BD_INTOS 4u
#define TESS_BD_NBARS 5u
#define TESS_BD_BARS0 2u
enum { TESS_BD_CUT_OFF, TESS_BD_CUT_KICK, TESS_BD_CUT_BASS, TESS_BD_CUT_BOTH, TESS_BD_CUTS };
/* FOLLOW RHYTHM KICK (an 8-track build's: TESS_FR_KICK below) */
#ifndef TESS_FR_KICKS
#if defined(CORE_TRACKS) && CORE_TRACKS > 4
#define TESS_FR_KICKS 1
#else
#define TESS_FR_KICKS 0
#endif
#endif
typedef struct {
    uint8_t vary;          /* 0..100: how much an answer changes (0: as played) */
    uint8_t echo;          /* 0..100: the chance a note comes back once more, softer */
    uint8_t fade;          /* 0..100: answers before it forgets, 1 .. 16; 100 never: the four loops */
    uint8_t order;         /* TESS_AN_*: the notes' order in an answer */
    uint8_t shift;         /* 0..7: an answer moved up to this many scale degrees up or down (0: none) */
    uint8_t space;         /* 0..100: the gap before each answer, 0 .. 4 bars */
    uint8_t len;           /* TESS_AN_SHORT .. LONG: the loops' lengths in steps (5 7 11 13, 13 17 23 29, 23 29 31 37) */
    uint8_t n;             /* the phrase's notes, 0..16 (0: nothing to answer yet) */
    uint8_t chord;         /* TESS_AN_ARP / TESS_AN_TRUE: whether notes played together share a step */
    uint8_t note[TESS_AN_NOTES], vel[TESS_AN_NOTES], at[TESS_AN_NOTES];   /* each note, its velocity, its step */
    uint8_t hold[TESS_AN_NOTES];   /* steps held before release, 0..15 (0: unheld, today's length); LENGTH's own
                                    * NL_MODE off STEP still wins (docs/design/answer-note-length.md) */
    uint8_t mode;          /* TESS_AN_REPLY / TESS_AN_BEND */
    uint8_t time;          /* 1..16: BEND's repeat time in steps */
    uint8_t brk;           /* 0..100: BEND's BREAK, the chance a repeat slips, skips, stutters or jumps back */
} tessera_answer_t;

/* 5. Evolve (per track, engine-independent): phrase-level mutation.
 * LOCK has no storage of its own for Turing: it is 100 - turing.prob. */
typedef struct {
    uint8_t  every;       /* 0 = OFF, 1..5 -> 1/2/4/8/16 bars between mutations */
    uint8_t  amount;      /* 0..100: how much changes at each mutation */
    uint8_t  bar_cnt;     /* bars elapsed since the last mutation */
    uint16_t step_cnt;    /* steps elapsed inside the current bar */
    uint8_t  flash;       /* steps left to show the "just mutated" flash */
    uint8_t  lock;        /* 0..100 deja vu for Markov / Morph (Turing: 100 - prob; Euclid: n/a) */
    uint8_t  lp_pos;      /* next position in the phrase loop */
    uint8_t  pos_now;     /* position of the step being played */
    uint8_t  rec;         /* 2 = armed, 1 = recording this pass, 0 = replaying (Turing: 2 = capture base) */
    uint16_t base_reg;    /* Turing: the register captured at the start of the phrase */
    uint8_t  form;        /* 0 = OFF, 1..6 = AB ABAC ABCB AABA ABCA AABC (see TESS_FORMS) */
    uint8_t  contrast;    /* 0..100: how different a new section is from the one before it */
    uint8_t  sec;         /* current section: 0 = A, 1 = B, 2 = C */
    uint8_t  form_pos;    /* position inside the form */
    uint8_t  visited;     /* bit s: section s exists */
    uint8_t  valid;       /* bit s: section s's recorded phrase is complete (Markov / Morph) */
    int8_t   shift;       /* TWEAK: semitones added to the track's notes; while following, scale degrees from the
                           * followed note (+2 a third, +4 a fifth, -7 an octave down in a seven-note scale) */
    uint8_t  drop;        /* TWEAK: 0..100 chance a hit is dropped, any engine */
    uint8_t  human;       /* TWEAK: 0..100 velocity and gate variation */
    uint8_t  follow;      /* TWEAK: 0 = off, 1..4 = play that track's pitch (a generator's or a STEP track's sounding
                           * note), SHIFT scale degrees away, in this track's scale */
    int8_t   flourish;    /* FORM: semitones added on the last beat of every phrase (EVERY bars), 0 = off */
    uint8_t  branch;      /* TWEAK 2: 0..100 chance a hit plays on track br_to instead (MI Branches' coin) */
    uint8_t  br_to;       /* TWEAK 2: 0 = off, 1..4 = the track a branched hit plays on (never this one) */
    uint8_t  br_mode;     /* TWEAK 2: TESS_BR_COIN, _TOGGLE, _LATCH (see tessera.c tess_branch) */
    uint8_t  br_side;     /* 1 = hits go to br_to now (TOGGLE, LATCH; not saved) */
    uint8_t  logic;       /* TWEAK 2: TESS_LG_OFF, _AND, _OR, _XOR, _NOT against track lg_with's hits */
    uint8_t  lg_with;     /* TWEAK 2: 0 = none, 1..4 = the track LOGIC reads (never this one) */
    uint8_t  cond;        /* TWEAK 2: TESS_COND_OFF .. TESS_COND_NFIRST, the bars a hit may play in */
    uint8_t  cond_bar;    /* bars since PLAY or the section's start, mod 8 (COND; not saved) */
    uint8_t  cond_first;  /* 1 until that first bar ends (COND FIRST; not saved) */
} tessera_evolve_t;

enum { TESS_BR_COIN, TESS_BR_TOGGLE, TESS_BR_LATCH, TESS_BR_COUNT };
enum { TESS_LG_OFF, TESS_LG_AND, TESS_LG_OR, TESS_LG_XOR, TESS_LG_NOT, TESS_LG_COUNT };
enum { TESS_COND_OFF, TESS_COND_1_2, TESS_COND_2_2, TESS_COND_1_4, TESS_COND_2_4, TESS_COND_3_4, TESS_COND_4_4,
       TESS_COND_1_8, TESS_COND_8_8, TESS_COND_FIRST, TESS_COND_NFIRST, TESS_COND_COUNT };

/* One remembered section (A, B or C) of a track's form */
#define TESS_SV_STEPS 64u                           /* STEP EVOLVE's changes: one a step (NSTEP) */
#define TESS_SV_LOCK0 50u                           /* STEP EVOLVE's LOCK and EVERY (a bar) to start; AMOUNT 0: OFF */
#define TESS_SV_EVERY0 1u
typedef struct {
    uint16_t reg;         /* Turing: base register; Morph: snapshot A; Grids: x, y << 8 */
    uint8_t  p0, p1;      /* Euclid: pulses, rot; Markov: tension; Morph: morph_pos */
    uint8_t  note[32];    /* Markov / Morph phrase: bit 7 = hit, bits 0..6 = note */
    uint8_t  vel[16];     /* 4 bits per step */
} tessera_sec_t;

#if TESS_DLANES
/* the drum lanes (Tessera MIDI's B4, Cosmati's and the Daisy's too: drum_lanes.c; SEQ > LANE, LANE+): a drum track's
 * 8 lanes, each its own. All 0: the lane plays the grid as ever (the track's length, division, the steps' chance,
 * condition, ratchet, nudge). NOTE, CH and NUDGE are MIDI OUT's (Tessera MIDI's only; kept, unused, elsewhere) */
#define TESS_DL_N 8u                                /* lanes a track (core.h NLANE) */
#define TESS_DL_MS 20                               /* NUDGE: -20..+20 ms */
typedef struct {
    uint8_t note;         /* 0 AUTO (MIDI OUT's DRUM MAP), else the note sent, 1..127 */
    uint8_t ch;           /* 0 the track's channel, else 1..16 */
    uint8_t len;          /* 0 the track's LEN, else 1..64 steps (polymeter) */
    uint8_t div;          /* 0 the track's DIV, else core.h N_DIV + 1 */
    uint8_t eucl;         /* 0 the grid's hits, else this many hits spread evenly over LEN (Euclid), the grid kept */
    uint8_t rot;          /* EUCL's rotation, 0..63 steps */
    uint8_t skip;         /* 100 - CHANCE (0: always) */
    uint8_t ratch;        /* 0 the step's RATCH, else x1..x8 */
    uint8_t cond;         /* a condition (core.h SC_*) on top of the step's, 0 OFF */
    int8_t  nudge;        /* ms, -TESS_DL_MS..+TESS_DL_MS, on top of the step's NUDGE */
} tess_dlane_t;
#define TESS_DX_N 4u                                /* the extra pads X1..X4 (below; Tessera MIDI's: tessera.dl_sel 8..11) */
#endif
#if TESSERA_MIDI_ONLY
/* the extra drum pads X1..X4 of a track with lanes (drum_lanes.c dx_pad; SEQ > LANE, a white key 1..4): a note the
 * steps hold beside the lane hits (a crash, a Rytm's or an EP's other pads, recorded from MIDI IN) goes out as NOTE on
 * CH. All 0: as before, the track's channel. The user, 2026-12-01 (12 pads on a Rytm, 10 on an EP-40) */
typedef struct {
    uint8_t in;           /* the note it catches, 1..127; 0 OFF */
    uint8_t note;         /* 0 AUTO (IN's), else the note sent */
    uint8_t ch;           /* 0 the track's channel, else 1..16 */
} tess_dxpad_t;

#endif
#if TESS_ARP_X
/* the arp beyond the ARP page (Tessera MIDI's, the 8-track builds': arp_tm.c; ARP's RATE past 1/32, ARP+, ARP SEQ). All
 * 0: the arp plays as ever */
#define TESS_AS_N 16u                               /* arp steps at most */
#define TESS_AS_REST (-25)                          /* a step's NOTE: a rest (the arp's notes wait for the next step) */
#define TESS_AR_AUTO (TESSERA_TRACKS + 1u)          /* FROM's last value, AUTO (arp_tm.c arp_auto): the keys while held, else, playing,
                                                     * the track's own steps, a CHORD track's chord or the scale's root
                                                     * triad (older firmware loads it as KEYS) */
#define TESS_AF_N 9u                                /* FAST's rates: 10 12 15 20 25 30 40 50 60 Hz (seq.c ARP_FAST) */
enum { TESS_AO_UP, TESS_AO_BOUNCE, TESS_AO_EACH };  /* OCT MODE (saved: append only) */
enum { TESS_AR_OFF, TESS_AR_CHORD, TESS_AR_BAR };   /* RESTART (saved: append only) */
#define TESS_AS_RAT 3u                              /* a step's fl: bits 0-1 its ratchet x1..x4, */
#define TESS_AS_ACC 4u                              /* bit 2 its accent, */
#define TESS_AS_GSH 3u                              /* bits 3-5 its gate: 0 GATE's, 1..5 10 25 50 75 100 %, 6 TIE */
#define TESS_AG_TIE 6u
#if TESS_STAGES
#define TESS_STG_N 8u                               /* STAGES at most (3..8, 0 OFF) */
#define TESS_STG_SKIP 0xFFu                         /* a stage left out (VALUE all the way left) */
#define TESS_STG_EVN 7u                             /* EVERY: 1/16 1/8 1/4 1/2 1 BAR 2 BAR 4 BAR (sixteenths: 1 << i) */
#endif
#if TESS_BREATH
#define TESS_BR_LENS 6u                             /* BREATH's LEN: OFF, 4 8 16 32 64 bars */
#define TESS_BR_IN0 20u                             /* IN: 20..50 % of a breath rising */
#define TESS_BR_IN1 50u
enum { TESS_BR_FIXED, TESS_BR_ENERGY, TESS_BR_PIECE, TESS_BR_DEPTHS };   /* DEPTH (saved: append only) */
#define TESS_RF_N 6u                                /* REFRESH (Tessera MIDI): OFF, 1 2 4 8 16 bars (saved: append only) */
#endif
typedef struct {
    uint8_t fast;         /* 0 RATE's, else 1..TESS_AF_N: a rate in Hz, whatever the tempo */
    uint8_t octm;         /* OCT's order, TESS_AO_*: octave after octave, up and back, each note through its octaves */
    uint8_t restart;      /* TESS_AR_*: the pattern from its start at the first key only, at each new note, each bar */
    uint8_t src;          /* 0 the keys and MIDI IN, else 1..8: that track's notes (a CHORD track's chord); TESS_AR_AUTO */
    uint8_t len;          /* the arp steps: 0 none, else 1..TESS_AS_N, the arp's notes run through them */
    int8_t  note[TESS_AS_N];   /* a step's offset, -24..+24 semitones, or TESS_AS_REST */
    uint8_t fl[TESS_AS_N];     /* a step's ratchet, accent, gate (TESS_AS_*) */
} tess_arp_t;
#endif
#if TESS_MIDI_FX
/* Tessera MIDI's routing, a track's (FX > ROUTE, PROGRAM; midi_out.c mo_port, mo_route, mo_prog_tick; Cosmati's and
 * the Daisy's on an EXT track, PORT left out). All 0: as before, the track's notes on its channel to every device */
#define TESS_RT_PORTS 4u                            /* PORT: ALL, or one of the USB host's devices 1..4 */
#define TESS_RT_GEN 128u                            /* VEL AT's last value: GEN (older firmware reads it as OFF) */
typedef struct {
    uint8_t port;         /* 0 ALL (every device on the USB host; the computer as a device), else 1..4: DEV n only */
    uint8_t sp_lo;        /* SPLIT: the notes LO..HI (as played) go out on sp_ch, */
    uint8_t sp_hi;        /* 127 - HI (0: up to the top), */
    uint8_t sp_ch;        /* 0 OFF, 1..16 */
    uint8_t vl_at;        /* VEL LAYER: the notes played this hard and up (1..127, 0 OFF) go out on vl_ch (0 OFF); GEN
                           * (TESS_RT_GEN): the generator's second part instead (tessera.c tess_rl_now) */
    uint8_t vl_ch;
    uint8_t prog;         /* PROGRAM: 0 OFF, else the Program Change + 1, sent at load and when set */
    uint8_t bank_m;       /* BANK MSB / LSB (CC 0 / 32) before it: 0 OFF, else the value + 1 */
    uint8_t bank_l;
    uint8_t prog_s[3];    /* PROGRAM A, B, C: sent when the FORM goes to that section (0 OFF, else + 1) */
} tess_rt_t;
#define TESS_SC_N 8u                                /* the scenes (GLO > SCENES, scene.c) */
#define TESS_SCX_N 6u                               /* .. and each one's other values a track: LEVEL, PAN, ENV CC's and
                                                     * LFO CC's BASE and DEPTH (Cosmati: LEVEL, PAN, SEND 1..3; scene.c SC_X) */
#endif
#if TESSERA_MIDI_ONLY
/* crow (crow.c; FX > CROW, CROW IN), the project's: all 0 as before, nothing sent to crow. Saved in TSP_CROW */
#define TESS_CR_OUTS 4u
enum { CR_OFF, CR_PITCH, CR_GATE, CR_TRIG, CR_ENV, CR_LFO, CR_MOD, CR_CLOCK, CR_RESET, CR_MODES };   /* (saved: append) */
enum { CR_R_AUTO, CR_R_BI5, CR_R_UNI10, CR_R_UNI5, CR_RANGES };
enum { CR_IN_OFF, CR_IN_STREAM, CR_IN_GATE, CR_IN_CLOCK, CR_IN_NOTE, CR_INS = CR_IN_NOTE + 8 };   /* (NOTE T1..T8;
                                                         * saved: append; older firmware reads past CLOCK as OFF) */
/* CLOCK's FROM, the division (saved: append; older firmware reads past PPQN as 1/4), and RESET's, when it fires
 * (older firmware: at PLAY whatever it is) */
enum { CR_CK_4, CR_CK_8, CR_CK_16, CR_CK_32, CR_CK_PPQN, CR_CK_2, CR_CK_BAR, CR_CK_4T, CR_CK_8T, CR_CK_16T, CR_CK_N };
enum { CR_RS_PLAY, CR_RS_SECT, CR_RS_PHRASE, CR_RS_ENTRY, CR_RS_LOOP, CR_RS_N = CR_RS_LOOP + 8 };   /* (LOOP T1..T8) */
#define CR_SRC_N(m) ((m) == CR_MOD ? 32u : (m) == CR_CLOCK ? (uint32_t)CR_CK_N : (m) == CR_RESET ? (uint32_t)CR_RS_N : (uint32_t)NTRK)
typedef struct {
    uint8_t mode;         /* CR_*: what the output plays */
    uint8_t src;          /* PITCH .. LFO: the track 0..7; MOD: the mod 0..31; CLOCK: CR_CK_*; RESET: CR_RS_* */
    uint8_t slew;         /* 0..100 (SMOOTH's times): PITCH glides, ENV .. MOD at least ~9 ms */
    uint8_t range;        /* CR_R_*: ENV, LFO, MOD */
    int8_t  tr;           /* PITCH: TRANSPOSE, -24..24 semitones */
} tess_crout_t;
typedef struct {
    tess_crout_t o[TESS_CR_OUTS];
    int8_t  ref;          /* REF NOTE (0 V) - 60: C4 */
    uint8_t in[2];        /* CR_IN_*: crow's inputs */
    uint8_t rsv;
} tess_crow_t;
/* crow ii (crow.c; MIDI SETUP > CROW II): each track's notes to Just Friends or W/ synth on crow's ii bus. All 0 as
 * before: nothing on the bus. The project's; saved in TSP_CROWII */
enum { II_OFF, II_JF, II_JF1, II_WS = II_JF1 + 6, II_WS1, II_JFU = II_WS1 + 4, II_WSU, II_JFK, II_N };   /* (TX_II; saved:
                                                     * append only: JF UNI, W/ UNI, JF KIT came later) */
typedef struct {
    uint8_t to[8];        /* II_*: each track's (TX_II) */
    uint8_t pluck;        /* NOTES (TX_II_NOTES): 0 HELD (a note-off releases the voice), 1 PLUCK (none sent) */
    uint8_t rsv[3];
} tess_ii_t;
/* crow's outputs tuned (crow.c; MIDI SETUP > TUNER: AUTO, TRIM, STRETCH), the project's: each PITCH output's TRIM (at
 * the REF note) and STRETCH (an octave's), tenths of a cent at 1 V an octave. All 0: as before. Saved in TSP_CRTUNE */
#define TESS_CRT_MAX 12000                          /* (either: 1200 cents, an octave, at most each way) */
typedef struct { int16_t trim[TESS_CR_OUTS], str[TESS_CR_OUTS]; } tess_crtune_t;
/* PC SEQ (FX > PC SEQ; Spektro NGEN's ProgSeq; midi_out.c pcs_note), a track's: STEPS Program Changes taken in turn,
 * the next one every EVERY notes the track plays (a chord: one), from PLAY. All 0: OFF, as before. TSP_PCSEQ */
#define TESS_PCS_N 8u
typedef struct {
    uint8_t steps;        /* STEPS: 0 OFF, else 2..8 (TX_PC_STEPS) */
    uint8_t every;        /* EVERY: the notes a step plays - 1 (0..63; TX_PC_EVERY) */
    uint8_t prog[TESS_PCS_N];   /* each step's Program Change + 1; 0 AUTO: PROGRAM's (else 1) + the step's place - 1 */
} tess_pcs_t;
#endif

/* Master Tessera Engine State */
#define TESS_CH_SLEN 16u                            /* CHORD MOVE BY STEPS: its strikes at most */
#define TESS_CH_SDEF 4u
typedef struct {
    uint8_t          mode[TESSERA_TRACKS];
    tessera_turing_t turing[TESSERA_TRACKS];
    tessera_euclid_t euclid[TESSERA_TRACKS];
    tessera_markov_t markov[TESSERA_TRACKS];
    tessera_morph_t  morph[TESSERA_TRACKS];
    tessera_grids_t  grids[TESSERA_TRACKS];
    tessera_bounce_t bounce[TESSERA_TRACKS];
    tessera_awake_t  awake[TESSERA_TRACKS];
    tessera_poly_t   poly[TESSERA_TRACKS];
    tessera_quad_t   quad[TESSERA_TRACKS];    /* a row each of QUAD's grid (whatever the track's MODE) */
    uint8_t          qcol[4];                 /* QUAD's columns: MOVE (GEN_QC_*) | EVERY (0..6) << 2 (saved a column
                                               * a track record) */
    uint8_t          qcol_cnt[4];             /* the steps since a column last moved (not saved) */
    uint8_t          qcol_sel;                /* the column OCT- held on GEN edits, 0..3 (the page's, not saved) */
    tessera_constel_t constel[TESSERA_TRACKS];
    tessera_series_t series[TESSERA_TRACKS];
#if TESS_CELLS
    tessera_cells_t  cells[TESSERA_TRACKS];
#endif
#if TESS_GROW
    tessera_grow_t  grow[TESSERA_TRACKS];
#endif
    tessera_chord_t  chord[TESSERA_TRACKS];
    tessera_answer_t answer[TESSERA_TRACKS];
    uint16_t         chord_pc[TESSERA_TRACKS]; /* CHORD: the pitch classes of the chord it plays (bit 0 C), 0 none yet
                                               * (QNT CHRD's: tessera_chord_pcs; not saved) */
    uint8_t          chord_root[TESSERA_TRACKS]; /* CHORD: that chord's root, a pitch class (QNT HARM counts from it;
                                                 * not saved) */
    tessera_evolve_t evolve[TESSERA_TRACKS];
    tessera_sec_t    sec[TESSERA_TRACKS][3];
    uint8_t          last_note[TESSERA_TRACKS];
    uint8_t          follow_mem[TESSERA_TRACKS];   /* FOLLOW of a STEP track: its last sounding note + 1, 0 none yet */
    /* FOLLOW's HOLD (TWEAK, OCT- held, KNOB 4): 0 off (the followed note on each of this track's own hits, as before),
     * 1..4 that track's hits sample the followed note and this track plays it until the next one: a sample and hold.
     * Not in the packed block: the record's HOLD part */
    uint8_t          follow_hold[TESSERA_TRACKS];
    uint8_t          hold_mem[TESSERA_TRACKS];     /* HOLD: the sampled note + 1, 0 none yet (not saved) */
    /* FOLLOW's HOW and RHYTHM (TWEAK, OCT- held, KNOBs 2 and 3): TESS_FH_*, TESS_FR_*; 0 (SAME, OWN) as before. Not in
     * the packed block: the record's FMODE part */
    uint8_t          follow_how[TESSERA_TRACKS];
    uint8_t          follow_rhy[TESSERA_TRACKS];
    uint8_t          f_anchor[TESSERA_TRACKS];     /* CONTRA: the first note followed + 1, 0 none yet (not saved) */
    uint8_t          f_seen[TESSERA_TRACKS];       /* RHYTHM: the source's f_cnt when this track last looked */
#if TESS_FR_KICKS
    uint8_t          k_cnt[TESSERA_TRACKS];        /* RHYTHM KICK: the kicks this ATLAS track played (not saved) */
    uint8_t          k_seen[TESSERA_TRACKS];       /* RHYTHM KICK: the source's k_cnt when this track last looked */
#endif
    uint8_t          f_cnt[TESSERA_TRACKS];        /* the notes this track has played since PLAY, mod 256 */
    uint8_t          f_hist[TESSERA_TRACKS][16];   /* CANON: its last 16 notes + 1 (slot f_cnt % 16), 0 none */
    uint8_t          active_gate[TESSERA_TRACKS];
    uint8_t          hit[TESSERA_TRACKS];     /* its last step played on its own voice (LOGIC; seq.c sets a STEP track's) */
    uint8_t          br_in[TESSERA_TRACKS];   /* its seq_notes hold notes another track BRANCHed onto it */
    uint8_t          org_speed[TESSERA_TRACKS];   /* SLOTH SPEED 0..100 (organic.c), 50: the module's speeds */
    uint8_t          org_rate[TESSERA_TRACKS];    /* OCHD RATE 0..100, 50: 64 s .. 2.4 s a turn */
    int16_t          cv[TESSERA_TRACKS];      /* the generator's CV of its last step (gen.c; the cords' source CV) */
    uint16_t         seed[TESSERA_TRACKS];    /* SEED 1..128 (saved by 1.1.3-1.1.5: up to 9999), 0 = not picked yet
                                               * (tessera.c tess_seed_fresh) */
    uint32_t         rnd[TESSERA_TRACKS];     /* each track's random stream, from its seed (gen.c gen_stream) */
    uint16_t         roll[TESSERA_TRACKS];    /* ROLL turned while playing: the seed for the next bar line, 0 none
                                               * (tessera.c tessera_seed_turn; not saved) */
    uint8_t          nl_mode[TESSERA_TRACKS]; /* NOTE LENGTH (note_len.c): 0 STEP (the GATE), 1 FIXED, 2 HIT */
    uint8_t          nl_len[TESSERA_TRACKS];  /* FIXED's length: 0..5 = 1/32 1/16 1/8 1/4 1/2 1 bar */
    uint8_t          nl_keys[TESSERA_TRACKS]; /* FIXED: 1..4 notes held at once */
    /* STEP EVOLVE (a STEP track's EVOLVE page; vary.c): its steps played with changes that come and go */
    uint8_t          sv_lock[TESSERA_TRACKS];   /* 0..100: the chance a change is a step put back as written */
    uint8_t          sv_every[TESSERA_TRACKS];  /* 0 OFF, 1..5: 1 2 4 8 16 bars between rounds of changes */
    uint8_t          sv_amount[TESSERA_TRACKS]; /* 0..100: changes a round, 1 a quarter; 0 none (as written) */
    uint8_t          sv_how[TESSERA_TRACKS];    /* HOW: TESS_SV_DRIFT (as before), _ORNAMENT, _SERIAL; not in the packed
                                                 * block: the record's HOW part */
    /* SUB (the TIMING page; seq.c seq_sub.c): a generator's notes again within their step */
    uint8_t          sub_ratch[TESSERA_TRACKS];  /* 0..7: RATCH x1..x8, the hits a step (0 x1: as before) */
    uint8_t          sub_chance[TESSERA_TRACKS]; /* 0..100: the chance a step ratchets (100: every step) */
    uint8_t          sub_shape[TESSERA_TRACKS];  /* SUB_EVEN / ACCEL / DECEL: where a ratchet's hits fall, any track's
                                                  * (STEP ones too); not in the packed block: the record's SUB part */
    uint8_t          sub_human[TESSERA_TRACKS];  /* 0..TESS_HUMAN_MS: HUMAN TIME, a step up to this many ms late, any
                                                  * track's (STEP ones too); not in the packed block: the HUMAN part */
    uint8_t          sub_split[TESSERA_TRACKS];  /* 0..100: SPLIT, the chance a step plays at half its division (0: off), */
    uint8_t          sub_split_how[TESSERA_TRACKS]; /* TESS_SPLIT_*: any track's; not in the packed block: the SPLIT part */
    uint8_t          acc_limit[TESSERA_TRACKS];  /* 1..TESS_ACC_LIMIT: the pitch accumulator's reach in degrees from the
                                                  * written note, a STEP track's (step_acc.c; 0 reads as 7) */
    uint8_t          acc_mode[TESSERA_TRACKS];   /* TESS_ACC_WRAP / PING / CLAMP: what it does at LIMIT; both not in the
                                                  * packed block: the record's ACC part */
    /* MIDI OUT (midi_out.c; GLO > MIDI OUT): each track's channel. 0 AUTO (ROUT, a drum track the DRUM channel, as
     * before), 1..16 that channel, TESS_MIDI_OFF none; not in the packed block: the record's MIDI part */
    uint8_t          midi_ch[TESSERA_TRACKS];
    /* MIDI OUT's TRANSPOSE (OCT+ held on GLO > MIDI OUT): each track's notes go out this many semitones up (down when
     * negative), the sound itself unchanged; 0 as before. Not in the packed block: the record's TRANSP part */
    int8_t           midi_tr[TESSERA_TRACKS];
    /* SOUND (OCT- held on GLO > MIDI OUT): 1 OFF, the track plays no voices of its own (voice.c trk_note_on); its notes
     * still go out over MIDI and its GATE / NOTE / CV still feed the mods: a MIDI track, or a lane of modulation. 0 ON,
     * as before. Not in the packed block: the record's SOUND part */
    uint8_t          sound_off[TESSERA_TRACKS];
    /* KEY LINK (ui.c scale_share; SCL's sheet), the project's: 1 one ROOT for every melodic track, shared as SCL and
     * QNT always are; 0 each track its own ROOT (as before). On in a new project; a record without its part: off */
    uint8_t          key_link;
    uint8_t          qnt_own;                      /* QNT LINK OWN: each track its own QNT and MPC degree (0: LINKED, the
                                                     * same on every track, as before; a zeroed state links) */
    /* STEP as seed (step_seed.c; OCT- held on GEN, TURING, EUCLID, MARKOV and MORPH): the record's SEED part (SOURCE,
     * KEEP) and GRAV part (GRAVITY), not the packed block */
    uint8_t          sd_src[TESSERA_TRACKS];     /* SOURCE: 0 OFF, 1..4 that track's STEP pattern, 5 KEYS */
    uint8_t          sd_keep[TESSERA_TRACKS];    /* KEEP: TESS_SD_FREE, _RHYTHM, _PITCH */
    uint8_t          sd_grav[TESSERA_TRACKS];    /* GRAVITY: 0..100 % of steps played as written, 0 off */
    /* FORM's DEVELOP (OCT- held on FORM, KNOB 1): the record's DEV part, not the packed block */
    uint8_t          fm_dev[TESSERA_TRACKS];     /* 0..100: how far a section's return varies, 0 exact (as before) */
    /* CHORD's BREATH (HIT HOLD): its voices on slow cycles of their own, one now and then sitting out */
    uint8_t          ch_breath[TESSERA_TRACKS];  /* 0..100: 0 off (as before) */
    /* CHORD's STRUM (OCT- held on GEN): a strike's notes STRUM ms apart, DIR's order. The record's STRUM part (the two
     * side by side: project_tsp.c copies them as one) */
    uint8_t          ch_strum[TESSERA_TRACKS];   /* 0..TESS_STRUM_MS: 0 off, all at once (as before) */
    uint8_t          ch_sdir[TESSERA_TRACKS];    /* TESS_STR_UP, _DOWN, _ALT */
    /* CHORD's MOVE (the GEN sheet): WHEN picks the strikes that move, BY how far; the next strike is home again. The
     * record's CHMOVE part (the two side by side), not the packed block */
    uint8_t          ch_when[TESSERA_TRACKS];    /* TESS_CW_*: OFF (as before) */
    uint8_t          ch_by[TESSERA_TRACKS];      /* TESS_CB_*: +2 ST by default */
#if TESS_CH_NOTES
    /* MOVE BY NOTES (an 8-track build's): each note's own move, the chord's notes from the lowest (a fifth and more:
     * the fourth's), in semitones or (ch_odeg) scale degrees. The record's TSP_CHOFS */
    int8_t           ch_ofs[TESSERA_TRACKS][4];  /* -12..12 */
    uint8_t          ch_odeg[TESSERA_TRACKS];    /* 0 semitones, 1 scale degrees */
    /* MOVE BY STEPS: a transpose per strike, the whole chord, from PLAY on and round (ch_odeg its unit too). The
     * record's TSP_CHSTEP. ch_at: the step the last strike played, ch_nx: the next one's (neither saved) */
    uint8_t          ch_slen[TESSERA_TRACKS];    /* 1..TESS_CH_SLEN; 0: TESS_CH_SDEF */
    int8_t           ch_stp[TESSERA_TRACKS][TESS_CH_SLEN];   /* -12..12 */
    uint8_t          ch_at[TESSERA_TRACKS], ch_nx[TESSERA_TRACKS];
#endif
#if TESS_MIDI_FX
    /* Tessera MIDI's voicing (SCL > CHORD; chord.c chord_make_as): SPREAD 0..3 octaves, 0 as VOIC leaves it; BASS the
     * chord's root 1..2 octaves below it, 0 none; BASS CH its channel (FX > CHANNELS), 0 the track's, else 1..16 */
    uint8_t          ch_spread[TESSERA_TRACKS], ch_bass[TESSERA_TRACKS], ch_bassch[TESSERA_TRACKS];
    /* FX > CHANNELS' SPREAD (TESS_RR_*) over ch_rrn channels (2..8, 0: TESS_RR_DEF) from the track's: CHORD a channel a
     * chord note, ROUND each new note on the next free one (a polysynth with a voice a channel) */
    uint8_t          ch_rr[TESSERA_TRACKS], ch_rrn[TESSERA_TRACKS];
    /* FX > MODULAR (midi_out.c mo_mdcc): a CC that says a step's accent, another its slide, 127 on the steps that have
     * one, 0 on the rest, sent just before the note when it changes (a modular's accent or slide input through a
     * MIDI-to-CV module); 0 OFF, else the CC. The record's TSP_MODX */
    uint8_t          md_cc[TESSERA_TRACKS][2];
    int8_t           md_fine[TESSERA_TRACKS];    /* FINE: cents, -50..50, as a pitch bend (midi_out.c mo_centre); TSP_MODX */
    uint8_t          md_gate[TESSERA_TRACKS];    /* GATE: 0 PLAYED, 1 TRIG, 2 HELD (midi_out.c mo_gate); TSP_MODX */
    tess_rt_t        rt[TESSERA_TRACKS];         /* the routing (above); the record's TSP_ROUTE */
#endif
#if TESS_CH_SQ
    /* STEPS' chord type and inversion a step (the STEPS page, OCT- held; whatever MOVE BY says): the low 5 bits a CHRD (chord.c CH_*;
     * 0 AUTO: the chord's own), TESS_SQ_INV the times its lowest note goes up an octave (0..3). The record's TSP_CHSQI */
    uint8_t          ch_sq[TESSERA_TRACKS][TESS_CH_SLEN];
#endif
#if TESS_DLANES
    tess_dlane_t     dl[TESSERA_TRACKS][TESS_DL_N];   /* the drum lanes (above); the record's TSP_DLANE */
    uint8_t          dl_sel[TESSERA_TRACKS];     /* the lane LANE and LANE+ edit (the black keys; 8..11 the white keys'
                                                  * X1..X4, Tessera MIDI's), not saved */
#endif
#if TESSERA_MIDI_ONLY
    tess_dxpad_t     dx[TESSERA_TRACKS][TESS_DX_N];   /* the extra pads (above); the record's TSP_DXTRA */
#endif
#if TESS_ARP_X
    tess_arp_t       ar[TESSERA_TRACKS];         /* the arp's (above); the record's TSP_ARP */
    uint8_t          ar_sel[TESSERA_TRACKS];     /* the arp step ARP SEQ edits (its STEP), not saved */
    uint8_t          ar_iv[TESSERA_TRACKS];      /* INTERVAL (ARP SEQ, OCT- held, KNOB 3; Elta Solar's VARIATION): 0 OCT,
                                                  * else 1..11 semitones: OCT's repeats climb by it (arp_tm.c arp_list);
                                                  * TSP_ARPIV */
#endif
#if TESSERA_MIDI_ONLY
    tess_crow_t      crow;                       /* crow's outputs and inputs (above); TSP_CROW */
    tess_ii_t        ii;                         /* crow ii's: each track's JF / W/ (above); TSP_CROWII */
    tess_crtune_t    crt;                        /* crow's outputs tuned (above); TSP_CRTUNE */
#endif
#if TESS_MIDI_FX
    /* the scenes (scene.c; GLO > SCENES), the project's: each track's four HOME knob values (a CC's value or GATE), A and
     * B crossfaded by XFADE. sc_b holds B ^ 1 (all 0: A scene 1, B scene 2), sc_set a bit a scene stored. TSP_SCENE */
    uint8_t          sc[TESS_SC_N][TESSERA_TRACKS][4];
    uint8_t          sc_a, sc_b, sc_x, sc_set;
    uint8_t          sc_ex[TESS_SC_N][TESSERA_TRACKS][TESS_SCX_N];   /* .. each scene's other values (scene.c SC_X, each
                                                  * + its offset: 0..127), sc_xset a bit a scene that holds them. TSP_SCENEX */
    uint8_t          sc_xset;
    uint8_t          sc_seen;                    /* scene.c has looked since the project loaded (not saved) */
#if !TESSERA_MIDI_ONLY
    uint8_t          sc_mc[TESS_SC_N][4];        /* Cosmati, the Daisy: each scene's MACRO 1..4 (in place of the HOME
                                                  * knobs, sc unused); sc_ex the tracks' LEVEL, PAN, SEND 1..3. TSP_SCENEC */
#endif
#endif
#if TESSERA_MIDI_ONLY
    uint8_t          cr_sel;                     /* the output FX > CROW shows (its KNOB 1), not saved */
#endif
#if TESS_LFORM
    uint8_t          lf[4];                      /* the long-form extras (LF_*): SCENES FOLLOW, ENTRIES FADE CC (Tessera
                                                  * MIDI's); the project's, TSP_LFORM (with PIECE END NEXT, Tessera MIDI's) */
#endif
#if TESS_TNAMES
    char             tname[TESSERA_TRACKS][TESS_TNAME_LEN];   /* each track's name (core.h TESS_TNAMES): NUL padded, not
                                                  * NUL ended at 8; all NUL unnamed. tess_tname, _set; TSP_TNAME */
#endif
#if TESSERA_MIDI_ONLY
    char             tpl[TESSERA_TRACKS][8];     /* each track's device template (tpl.c; PROGRAM's TEMPLATE) by its name,
                                                  * NUL padded; all NUL none. A name the device has no template of is
                                                  * kept (saved again) and shows NONE. TSP_DTPL */
#endif
    /* ENERGY (energy.c; the ENERGY page), the project's, not a track's: its slow tide and its rests */
    uint8_t          en_arc;                     /* 0..100: how far the tide swings, 0 off */
    uint8_t          en_rests;                   /* 0..100: how often the notes rest, 0 off */
    int8_t           en_level;                   /* -100..100: the energy the tide swings round, 0 as set (part 2) */
    uint8_t          en_depth[TESSERA_TRACKS];   /* 0..100: a track's share of ENERGY, 100 all (as before), 0 an anchor */
    /* Form chaining (form_chain.c; the CHAIN page under GLO), the project's FORM on the bar clock, and each track's part
     * in it (OCT- held on FORM): the record's CHAIN part, not the packed block. FORM OFF: nothing changes */
    uint8_t          fc_form;                    /* 0 OFF, 1..6 AB .. AABC (TESS_FORMS) */
    uint8_t          fc_phrase;                  /* 0, 1, 2: a phrase of 4, 8 (default), 16 bars (8-track: 3, 4: 32, 64) */
    uint8_t          fc_wander;                  /* 0..100: the chance the next letter is drawn, 0 as written */
    uint8_t          fc_rep[4];                  /* 1..8: the phrases each place of the FORM holds (default 1) */
    uint8_t          fc_follow[TESSERA_TRACKS];  /* 0 not set (FOLLOW where the track's own FORM is OFF, else OWN),
                                                  * 1 FOLLOW, 2 OWN */
    uint8_t          fc_skip[TESSERA_TRACKS];    /* 0..100: the chance the track holds its section a phrase longer */
    /* KEY B, KEY C (the KEY page, SCL's KEY row): semitones every following track's notes move by in the CHAIN's B / C
     * section, -12..12, 0 the saved key (A always is). The record's FKEY part (written only when one is not 0) */
    int8_t           fc_key[2];
    /* Entries (entries.c; the ENTRIES page under GLO): tracks out and back in on the CHAIN's phrase lines. The record's
     * ENTRY part. ENTRIES 0: nothing changes */
    uint8_t          et_amount;                  /* 0..100: how many tracks may be out at most (of those that may), 0 off */
    uint8_t          et_dwell;                   /* 1..8: the phrases a track stays in or out at least (default 2) */
    uint8_t          et_style;                   /* 0 CUT, 1 FADE (default) */
    uint8_t          et_fade;                    /* 1..4: a FADE's bars (default 2) */
    uint8_t          et_role[TESSERA_TRACKS];    /* 0 AUTO, 1 BASS, 2 RHYTHM, 3 HARMONY, 4 MELODY, 5 ANCHOR (never out) */
    uint8_t          et_order[TESSERA_TRACKS];   /* 0 AUTO (by ROLE), 1..4 comes in 1st..4th (entries.c et_rank) */
#if TESSERA_TRACKS > 4
    uint16_t         et_grid[3];                 /* the arrangement grid (an 8-track build's): FORM letter A, B, C's
                                                  * cells, 2 bits a track (ET_G_*, entries.c); 0 every one AUTO */
    uint8_t          mv_amount;                  /* MOVES (an 8-track build's): 0..100, how many bars DRAW cuts (default
                                                  * 50); TSP_DUBX byte 1 */
    uint8_t          mv_style;                   /* MOVES STYLE: DUB, TECHNO, HOUSE, HIP-HOP, DNB (entries.c MV_STYLES);
                                                  * TSP_DUBX byte 2 */
    uint8_t          et_throw;                   /* ENTRIES THROW (an 8-track build's): 1, a track (or a drum part) cut
                                                  * out on a phrase line has its last step before it thrown to the echo
                                                  * (entries.c entries_throw). TSP_DUBX */
    uint16_t         et_bars[3][TESSERA_TRACKS];    /* the bar moves (an 8-track build's): in FORM letter A, B, C, a
                                                  * track's bars of the phrase out (bit k: bar k, from the phrase's
                                                  * first; past the phrase's bars ignored); 0 every bar plays. TSP_EBARS */
    uint8_t          et_parts[3][TESSERA_TRACKS];   /* the drum-part mutes (an 8-track build's): in FORM letter A, B,
                                                  * C, a drum or ATLAS track's lanes out (bit l: lane l, eng_drum.c
                                                  * DRUM_LANE_NOTE; an ATLAS part: its note's lane); 0 all play. TSP_EPART */
#endif
#if TESS_FLOURISH
    /* FLOURISH (an 8-track build's; seq_sub.c fl_step; the record's TSP_FLOUR): each track's move at the end of a run of
     * bars. 0 WHERE: none */
    uint8_t          fl_where[TESSERA_TRACKS];   /* 0 OFF, 1 BAR 2, 2 BAR 4, 3 BAR 8: the last bar of every 2, 4, 8 */
    uint8_t          fl_what[TESSERA_TRACKS];    /* FL_DOUBLE, FL_DROP, FL_ECHO, FL_OCTAVE */
    uint8_t          fl_heat[TESSERA_TRACKS];    /* 0..2 (HEAT 1..3): the last step, the last two, the last two harder */
#endif
#if TESS_KIT_FROM
    uint8_t          kit_from[TESSERA_TRACKS];   /* KIT FROM: 0 its own kit, 1..8 track T1..T8's (a DRUM track's, not
                                                  * itself; else its own). The record's TSP_KFROM */
#endif
#if TESS_GEN_FIT
    /* LANE and RANGE (an 8-track build's; tessera.c tess_fit; the record's TSP_GFIT). 0: as the generator plays */
    uint8_t          gn_lane[TESSERA_TRACKS];    /* 0 ALL, 1..8 a DRUM lane (eng_drum.c DRUM_LANE_NOTE's order) */
    uint8_t          gn_range[TESSERA_TRACKS];   /* 0 OFF, 1..3 octaves from the generator's home note */
#endif
    /* The piece planner (planner.c; the PIECE page under GLO): the piece's LENGTH and SHAPE, steering ENERGY, Entries and
     * the CHAIN. The record's PLAN part. LENGTH FREE: nothing changes */
    uint8_t          pl_length;                  /* 0 FREE, 1..21 minutes (planner.c PL_MIN: 1 .. 240) */
    uint8_t          pl_shape;                   /* 0 ARCH .. 9 USER */
    uint8_t          pl_peak;                    /* 0..100: ARCH's, PLATEAU's, VALLEY's centre, % of the length (62) */
    uint8_t          pl_count;                   /* 2..8: WAVES' swells, BUILDS' builds, STEPS' terraces (3) */
    uint8_t          pl_end;                     /* 0 STOP, 1 LOOP, 2 NEW, 3 FREE */
    uint8_t          pl_user[8];                 /* 0..100: USER's levels, evenly along the piece */
    uint8_t          macro[4];                   /* 0..100: PERF's MACRO 1..4 (cord.c CS_MACRO1..4) */
    uint8_t          pat_gen[TESSERA_TRACKS];    /* PAT GEN: 1 each pattern keeps its own generator setup (pat_gen.c) */
    uint8_t          midi_dmap[TESSERA_TRACKS];  /* MIDI OUT's DRUM MAP: TESS_DM_GM (as before), _ROW (midi_out.c) */
    uint8_t          sec_pc;                     /* MIDI OUT's SECTION PC: bit k, track k sends the CHAIN's section as a
                                                  * Program Change (form_chain.c fc_pc_tick); 0 none (as before). Not in
                                                  * the packed block: the record's SECPC part */
    /* HOLD (GLO + D4, ui_layer.c; set each UI pass, not saved): 1 every
     * generator keeps its line: EVOLVE's and STEP EVOLVE's rounds skipped, TURING as PROB 0, a recorded MARKOV /
     * MORPH phrase and CONSTELLATION's loop as LOCK 100, ATLAS's bar kept. 0 as set */
    uint8_t          hold;
#if TESSERA_MIDI_ONLY
    /* PC SEQ (above), at the end. Its playing place is here too, not in midi_out.c's own statics: three more arrays
     * there moved the RAM after them and cost the drawing code 2.5 KB of flash (size probes, 2026-12-09) */
    tess_pcs_t       pcs[TESSERA_TRACKS];        /* TSP_PCSEQ */
    uint8_t          pcs_sel[TESSERA_TRACKS];    /* the step PC SEQ's STEP / PROG edit, not saved */
    uint8_t          pcs_at[TESSERA_TRACKS];     /* while playing (midi_out.c pcs_note, not saved): the step playing, */
    uint8_t          pcs_n[TESSERA_TRACKS];      /* .. the notes it played, */
    uint32_t         pcs_blk[TESSERA_TRACKS];    /* .. the block of the last note counted (mfx_now) */
#endif
#if TESS_GENRE
    /* the genre tools (entries.c, tessera.c, cord.c; TSP_GENRE), at the end (as PC SEQ, above) */
    uint8_t          bd_into, bd_bars, bd_roll, bd_cut;   /* BUILD: into A, B, C or any new letter (0 OFF); its bars
                                                 * (TESS_BD_BARS' index); the track that rolls + 1 (0 none); what
                                                 * its last bar cuts (TESS_BD_CUT_*) */
    uint8_t          k_aft;                      /* FOLLOW RHYTHM AFTER: a bit a track, its source kicked last step */
    uint32_t         kick_at;                    /* KICK (the mod source): when an ATLAS kick last played (cord.c
                                                 * kick_pos), 0xFFFFFFFF none since PLAY */
#if TESS_BREATH
    uint32_t         hit_at[TESSERA_TRACKS];     /* HITS (the mod source): when each track last played a note (not
                                                 * muted; tessera_hold_hit), 0xFFFFFFFF none since PLAY */
    uint32_t         rel_now[TESSERA_TRACKS], rel_last[TESSERA_TRACKS];   /* each track's played sixteenths, a bit each:
                                                 * this bar's, the bar before's (tessera.c tess_rel_roll) */
    uint16_t         rel_bar[TESSERA_TRACKS], busy[TESSERA_TRACKS];   /* rel_now's bar; BUSY: rel_last's count eased */
#endif
#if TESS_GENRE2
    uint8_t          grv_amt;                    /* GROOVE's AMOUNT, % of the template (100: as it is) */
    uint8_t          hat_roll[TESSERA_TRACKS];   /* HAT ROLLS (TESS_HR_LEVELS) */
    uint8_t          ecc[TESSERA_TRACKS];        /* MIDI ECHO's CC (0 OFF), the dry note's value, the change a repeat */
    uint8_t          ecc_open[TESSERA_TRACKS];
    int8_t           ecc_step[TESSERA_TRACKS];
    uint8_t          e_loud[TESSERA_TRACKS];     /* 1: only notes of TESS_LOUD and up echo */
    uint32_t         ecc_at[TESSERA_TRACKS];     /* ECHO CC, not saved: the dry note's place it last went out for, + 1
                                                 * (a chord's notes share one; a field here, not a static of
                                                 * midi_out.c: new .bss there moved the RAM and cost the UI's code KBs) */
#endif
#endif
#if TESS_INPUT
    uint8_t          in_lvl[TESSERA_TRACKS];     /* FX > INPUT: the audio input into the track at this level (0 OFF) */
    uint8_t          in_src[TESSERA_TRACKS];     /* .. from TESS_IN_LR, _L or _R */
#endif
#if TESS_STAGES
    /* STAGES (MODS > STAGES; cord.c stg_src, the mod source CS_STAGES; TSP_STAGES), the project's: stg_n stages (0 OFF,
     * else 3..8), the next one every stg_every (TESS_STG_EVERY's index) from PLAY, each a value 0..127 or TESS_STG_SKIP
     * (left out: the stages close up); stg_sel the one KNOB 3 shows (not saved) */
    uint8_t          stg_n, stg_every, stg_sel;
    uint8_t          stg_val[TESS_STG_N];
#endif
#if TESS_BREATH
    /* BREATH (MODS > BREATH; cord.c br_src, the mod source CS_BREATH; TSP_BREATH), the project's: br_len LEN's index
     * (0 OFF), bre_in IN's %, bre_hold HOLD's %, bre_depth DEPTH (TESS_BR_*) */
    uint8_t          bre_len, bre_in, bre_hold, bre_depth;
#if TESSERA_MIDI_ONLY
    /* REFRESH (MODS > BREATH's sheet, the selected track's; midi_out.c mo_refresh_tick; TSP_REFRESH), each track's: its
     * held notes struck again every 1..16 bars (TESS_RF_N), so a sample or a patch that fades keeps going */
    uint8_t          refresh[TESSERA_TRACKS];
#endif
#endif
#if TESS_ET_REL
    /* RELATE (ENTRIES' sheet, each track's; entries.c et_rel; TSP_EREL): 0 OFF, 1..8 SWAP T1..T8 (the track in while
     * that one is out, out while it plays: call and response on the phrase lines), 9..16 WITH T1..T8 (in and out
     * with it). A related track is the relation's, not ENTRIES' rules' */
    uint8_t          et_rel[TESSERA_TRACKS];
#endif
#if TESS_BREATH
    /* a generator's GEN sheet (tessera.c tess_rel_keep, tess_keep_out; TSP_TRREL), each 0 OFF or 1..8 the track T1..T8:
     * Make room, the track thins as that one gets busy; Fill gaps, it plays only where that one rests; Keep out, its
     * notes kept off a unison or a second with that one's */
    uint8_t          rl_room[TESSERA_TRACKS], rl_gaps[TESSERA_TRACKS], rl_avoid[TESSERA_TRACKS];
#endif
} tessera_state_t;
enum { TESS_IN_LR, TESS_IN_L, TESS_IN_R, TESS_IN_SRCS };
_Static_assert(__builtin_offsetof(tessera_state_t, ch_sdir) == __builtin_offsetof(tessera_state_t, ch_strum) + TESSERA_TRACKS,
               "STRUM's part: DIR right after STRUM (project_tsp.c copies them as one)");
_Static_assert(__builtin_offsetof(tessera_state_t, ch_by) == __builtin_offsetof(tessera_state_t, ch_when) + TESSERA_TRACKS,
               "MOVE's part: BY right after WHEN (project_tsp.c copies them as one)");

extern tessera_state_t tessera;
/* STEP EVOLVE's changes as they play (not saved; cleared with `tessera` by tessera_init). In .pool: static RAM is
 * nearly full */
typedef struct {
    uint8_t  flash[TESSERA_TRACKS];             /* steps left to show a round just made */
    uint16_t steps[TESSERA_TRACKS];             /* steps since the last round */
    uint32_t rnd[TESSERA_TRACKS];               /* its random stream */
    uint8_t  mut[TESSERA_TRACKS][TESS_SV_STEPS];   /* each step's change (vary.c), 0 as written */
    uint8_t  ser[TESSERA_TRACKS];               /* HOW SERIAL: the round's transform (TESS_SV_SER_*), 0 none */
    uint8_t  ser_arg[TESSERA_TRACKS];           /* its argument: ROTATION's steps, AUGMENTATION's half (0 the first) */
    /* GRAVITY on EVOLVE (tessera.c tess_gv_round): a generator track's home and its state after the last round */
    uint8_t   gv_mode[TESSERA_TRACKS];          /* the MODE home is for, + 1; 0 none yet */
    gen_sec_t gv_home[TESSERA_TRACKS], gv_last[TESSERA_TRACKS];
    uint8_t   gv_haw[TESSERA_TRACKS][16], gv_law[TESSERA_TRACKS][16];   /* (Awake's values: home's, the last round's) */
    /* FORM's DEVELOP (tessera.c tess_form_develop): a return as developed, so leaving it keeps the section unchanged */
    uint8_t   dv_on;                            /* tracks (bits) playing a developed return */
    gen_sec_t dv_last[TESSERA_TRACKS];
    uint8_t   dv_law[TESSERA_TRACKS][16];
} tessera_sv_t;
enum { TESS_SV_SER_NONE, TESS_SV_SER_RETRO, TESS_SV_SER_INV, TESS_SV_SER_ROT, TESS_SV_SER_AUG };
extern tessera_sv_t tess_sv;
/* ANSWER as it plays (answer.c; not saved, cleared by tessera_init). In .pool */
enum { TESS_AN_IDLE, TESS_AN_HEAR, TESS_AN_GAP, TESS_AN_PLAY, TESS_AN_LOOP };
#define TESS_AN_ECHOES 3u
#define TESS_AN_TAPS 16u                            /* BEND: the repeats waiting, at most */
typedef struct {
    uint8_t  phase[TESSERA_TRACKS];             /* TESS_AN_IDLE .. LOOP */
    uint8_t  ans[TESSERA_TRACKS];               /* the answers played since the phrase (its FADE count) */
    int8_t   shift[TESSERA_TRACKS];             /* this answer's SHIFT, scale degrees */
    uint8_t  slot[TESSERA_TRACKS];              /* the phrase's note just played + 1, 0 none (the picture) */
    uint16_t hclk[TESSERA_TRACKS];              /* listening: steps since the phrase's first note */
    uint8_t  hlate[TESSERA_TRACKS];             /* the first note was past its step's middle: on the next step */
    uint16_t hopen[TESSERA_TRACKS];             /* bit n: place n's key is still down (its hold not set yet);
                                                 * TESS_AN_NOTES is 16, so this needs all 16 bits, not 8 */
    uint32_t cnt[TESSERA_TRACKS];               /* steps in this phase (listening: since the last note) */
    uint32_t hms[TESSERA_TRACKS];               /* fm1_ms of the phrase's last key (stopped: a pause closes it) */
    uint32_t rnd[TESSERA_TRACKS];               /* its random stream (from the SEED at PLAY) */
    uint8_t  mut[TESSERA_TRACKS][TESS_AN_NOTES];   /* each place's change (vary.c) */
    uint8_t  ord[TESSERA_TRACKS][TESS_AN_NOTES];   /* the note each place plays (ORDER) */
    uint8_t  e_note[TESSERA_TRACKS][TESS_AN_ECHOES], e_vel[TESSERA_TRACKS][TESS_AN_ECHOES];
    uint8_t  e_left[TESSERA_TRACKS][TESS_AN_ECHOES];   /* steps until the echo plays, 0 none */
    /* BEND: each repeat waiting (its note as it has drifted, its first velocity, steps until it plays (0: a free
     * slot), the repeats it has played, the note it came from), and the last 16 notes heard (ORDER, a JUMP) */
    uint8_t  t_note[TESSERA_TRACKS][TESS_AN_TAPS], t_vel[TESSERA_TRACKS][TESS_AN_TAPS];
    uint8_t  t_left[TESSERA_TRACKS][TESS_AN_TAPS], t_gen[TESSERA_TRACKS][TESS_AN_TAPS];
    uint8_t  t_ser[TESSERA_TRACKS][TESS_AN_TAPS];
    uint8_t  mem[TESSERA_TRACKS][TESS_AN_NOTES];   /* the notes heard, at their serial % 16 */
    uint8_t  mser[TESSERA_TRACKS];              /* the next note's serial (wraps) */
    uint8_t  mcnt[TESSERA_TRACKS];              /* the notes in mem, 0..16 */
    uint8_t  mline[TESSERA_TRACKS];             /* the newest of them in this line (no gap over 16 steps): ORDER's */
} tessera_an_t;
extern tessera_an_t tess_an;

void tessera_init(void);
void tessera_clock_step(track_t *t);
void tessera_markov_recalc(uint32_t tr);
void tessera_knob(uint32_t k, int32_t s);
void tessera_mode_set(uint32_t tr, uint32_t m);   /* SEQ MODE (IRQs off) */
void tessera_ensure_init(void);
int32_t tessera_snap_note(const track_t *t, int32_t n);
int32_t tessera_pitch_turn(const track_t *t, int32_t n, int32_t k, int fine);   /* NOTES KNOB 2: by scale notes */
uint32_t tessera_euclid_pitch(const track_t *t, uint32_t step);
uint32_t tessera_sig(uint32_t tr);
void tessera_kill(track_t *t);
void tessera_mutate(uint32_t tr);
uint32_t tessera_roll_all(int32_t dir);           /* ROLL ALL: the tracks rolled (or put back) */
int tessera_roll_all_back(void);
void tessera_seed_turn(uint32_t tr, int32_t s);    /* ROLL (EVOLVE page): the next seed, on the bar line */
void tessera_evolve_knob(uint32_t k, int32_t s);
void tessera_ev_layer_knob(uint32_t k, int32_t s);   /* OCT- held on a generator's EVOLVE: KNOB 3 PAT GEN, 4 GRAVITY */
void tessera_tw_layer_knob(uint32_t k, int32_t s);   /* OCT- held on a generator's TWEAK: KNOB 2 HOW, 3 RHYTHM, 4 HOLD */
void tessera_hold_hit(uint32_t tr);
#if TESS_BREATH
uint32_t tessera_busy(uint32_t tr);                     /* BUSY (cord.c): 0..32767 */
#endif
#if TESS_GENRE
uint32_t tessera_kick_after(void);              /* seq.c: the tracks to step after the ATLAS track they follow */
#endif
void tessera_follow_key(uint32_t tr, uint32_t note);   /* seq.c: a key on tr, to the tracks that FOLLOW it */
void tessera_fm_layer_knob(uint32_t k, int32_t s);   /* OCT- held on FORM: KNOB 1 DEVELOP, 2 FOLLOW, 3 SKIP, 4 ROLE */
void tessera_en_layer_knob(uint32_t k, int32_t s);   /* OCT- held on ENERGY: KNOB 1 the track's DEPTH */
uint32_t tessera_every_bars(uint32_t every);
int  tessera_lock_get(uint32_t tr);            /* 0..100, or -1 when LOCK is not available for the mode */
void tessera_phrase(uint32_t tr, uint32_t *bar, uint32_t *of, int *flash); /* of == 0: EVERY is OFF */
void tessera_stop_all(void);
void tessera_tweak_knob(uint32_t k, int32_t s);
void tessera_form_knob(uint32_t k, int32_t s);
void tessera_tweak2_knob(uint32_t k, int32_t s);    /* TWEAK 2 page: BRANCH TO LOGIC COND */
void tessera_len_knob(uint32_t k, int32_t s);       /* LENGTH page: MODE LEN KEYS (KNOB 4: PATTERN's GATE) */
void tessera_len_tick(track_t *t, uint32_t n);      /* seq.c, each block: FIXED's held notes end on time */
void tessera_len_stop(track_t *t);                  /* the held notes end now (panic, a pattern change) */
void organic_play(void);                            /* seq.c, PLAY: SLOTH and OCHD from each track's SEED */
void fchain_play(void);                             /* seq.c, PLAY: form chaining from the top (form_chain.c) */
uint32_t tessera_chain_get(uint8_t seq[4], uint32_t *pos, uint32_t *left);   /* the project FORM: letters, place, left */
int32_t tessera_section_way(int *last);                /* LANDSCAPE's boat: 0..1024 through the section, -1 none */
int32_t tessera_key_now(uint32_t tr);   /* KEY B / C: the semitones track tr's notes move by now (form_chain.c) */
void tessera_chain_knob(uint32_t k, int32_t s, int layer);   /* the CHAIN page: KNOB k turned s (layer: OCT+ held) */
void entries_play(void);                            /* seq.c, PLAY: Entries from the top, everything in (entries.c) */
void entries_tick(uint32_t n);                      /* seq.c, each block before the steps: the lines, the fades */
int entries_hand_in(uint32_t tr);                   /* GLO's mute key: an out track back in (1 if it was out) */
void mute_press(uint32_t tr, int all);              /* GLO's mute key / UNMUTE ALL: now or on MENU MUTES' line */
#if TESS_DUB
int dub_drop_press(void);                           /* DROP: all but the anchors out on the next bar, again: back in
                                                     * (-1: nothing to drop) */
uint32_t dub_drop_state(void);                      /* bit 0 out, bit 1 waiting for the bar line */
uint32_t dub_drop_keep(void);                       /* the tracks a DROP keeps */
#endif
#if TESSERA_TRACKS > 4
uint32_t dub_form_count(void);                      /* the dub FORMs (entries.c): VERSION SHOWCASE ROCKERS ROOTS STEPPERS */
const char *dub_form_name(uint32_t n);
int dub_form_apply(uint32_t n);                     /* dub FORM n onto the CHAIN, ENTRIES and the grid (0: none such) */
#if TESS_GENRE
uint32_t dub_form_genres(void);                     /* the genre FORMs after them: TECHNO .. HIP-HOP */
int dub_feel_apply(uint32_t n);                     /* FORM n's feel: TEMPO, GROOVE, SWING, ATLAS BANK, MOVES STYLE, BUILD */
uint32_t dub_feel_bpm(uint32_t n);
int32_t entries_build_src(void);                    /* BUILD's rise (the mod source), Q15 */
#endif
uint32_t dub_drop_column(void);                     /* the grid's DROP column: the spine IN, the rest OUT (0: no spine) */
#endif
uint32_t mute_waiting(void);                        /* the mute keys waiting for their line (blinking) */
uint32_t mute_wait_part(uint32_t w);                /* how much of that wait has gone, in w parts */
uint32_t tessera_entries_get(uint32_t *warn, uint8_t role[4]);   /* the tracks out, those about to change, the roles */
#if TESSERA_TRACKS > 4
/* ENTRIES' drum-part mutes (entries.c): track tr's parts to pick (an ATLAS track's 4: KICK SNARE HAT PART 4; a drum
 * track's 8 lanes; 0 neither), part i's name, out in letter s (0 A, 1 B, 2 C), toggled (its new state, 1 out), and
 * letter s's out parts as a bit each */
uint32_t entries_parts_n(uint32_t tr);
const char *entries_part_name(uint32_t tr, uint32_t i);
int entries_part_out(uint32_t s, uint32_t tr, uint32_t i);
int entries_part_toggle(uint32_t s, uint32_t tr, uint32_t i);
uint32_t entries_parts_mask(uint32_t s, uint32_t tr);
/* the bar moves (entries.c): bar k of the phrase (0 its first) out for track tr in letter s; toggled (its new state,
 * 1 out); the bar of the phrase playing (0 stopped), the letter playing (0 A) */
int entries_bar_out(uint32_t s, uint32_t tr, uint32_t k);
int entries_bar_toggle(uint32_t s, uint32_t tr, uint32_t k);
uint32_t entries_bar_now(void);
uint32_t entries_moves_bars(void);                 /* MOVES' bars: the phrase's, 16 at most */
uint32_t entries_letter_now(void);
/* MOVES' generator: draws every letter's bar moves from the STYLE's rules by ROLE and the project's SEEDs (the same
 * seeds and settings, the same moves); undo puts back the patterns from before the last draw (1 done, 0 nothing) */
void entries_moves_draw(void);
int entries_moves_undo(void);
#endif
void tessera_entries_knob(uint32_t k, int32_t s, int layer);   /* the ENTRIES page: KNOB k turned s (layer: OCT+ held) */
void planner_play(void);                            /* seq.c, PLAY: the planned piece from the top (planner.c) */
int tessera_piece_get(uint32_t *x, uint32_t *left); /* the piece: where (Q16), seconds left; 1 while planned */
#if TESS_MAP
/* GLO > MAP (entries.c tessera_map): the piece worked out from PLAY with its settings as they are now (the CHAIN, ENTRIES,
 * the PIECE), a column a phrase, or a run of phrases where there are more than TESS_MAP_COLS */
#define TESS_MAP_COLS 100u
typedef struct {
    uint32_t n;                         /* phrases shown: a planned piece's all; else a window from PLAY */
    uint32_t now;                       /* the phrase playing, 0xFFFFFFFF stopped */
    uint32_t next_p;                    /* the next phrase line where something changes (0xFFFFFFFF: none shown) */
    uint32_t first;                     /* the first column's first phrase (the page's: 0; the editor pages, command 81) */
    uint8_t cols, per, bars, planned;   /* columns, phrases a column, bars a phrase; 1: n is a LENGTH's piece */
    uint8_t moves;                      /* 1: Entries moves tracks (ENTRIES, the grid or RELATE) */
    uint8_t used, anchors, muted;       /* the tracks with something to play; the ANCHORs; those muted by hand */
    uint8_t next_let, next_in, next_out;   /* .. there: the letter, the tracks coming in, going out */
    uint8_t role[TESSERA_TRACKS];       /* each track's ENTRIES ROLE as Entries takes it from PLAY (AUTO: its guess) */
    uint8_t let[TESS_MAP_COLS];         /* a column's letter (its first phrase's: 0 A, 1 B, 2 C; 3 FORM OFF); bits 2..3
                                         * its place in the FORM; bit 7: a section begins in it */
    uint8_t out[TESS_MAP_COLS];         /* the tracks out through the whole column */
    uint8_t en[TESS_MAP_COLS];          /* the planned energy, 0..255 (none planned: 0) */
} tess_map_t;
void tessera_map_at(tess_map_t *m, uint32_t first, uint32_t per);   /* from phrase first, per phrases a column (0:
                                                     * as many as fill TESS_MAP_COLS) */
#define tessera_map(m) tessera_map_at(m, 0, 0)
/* play from phrase p (MAP's marker): the CHAIN, Entries and the plan worked out there, for transport_req 4 */
int tessera_map_play(tess_map_t *m, uint32_t p);    /* 0: not a phrase of the map */
uint32_t tessera_map_bar(void);                     /* seq.c: the bar it starts on */
void tessera_map_go(void);                          /* seq.c, after seq_start and seq_seek: their state there */
#endif
#if TESS_LFORM
void tessera_form_roll(uint32_t seed);              /* PIECE's sheet: the long-form layers' settings drawn (planner.c) */
int tessera_form_unroll(void);                      /* .. and put back; 0: nothing kept */
#endif
int32_t tessera_piece_shape(uint32_t x);            /* the SHAPE at x (Q16): Q15 0 sparse .. 32767 full */
void tessera_piece_knob(uint32_t k, int32_t s, int layer);   /* the PIECE page: KNOB k (layer 1 OCT+, 2 OCT-) */
void energy_play(void);                             /* seq.c, PLAY: ENERGY's tide and rests from the SEEDs (energy.c) */
int32_t energy_now(void);                           /* the tide now, Q15 -32767 sparse .. 32767 full (cord source) */
int energy_resting(void);                           /* 1 while the notes rest */
const char *tessera_cond_name(uint32_t cond);
uint32_t tessera_form_get(uint32_t tr, uint8_t seq[4], uint32_t *pos);   /* returns the form's length, 0 = OFF */
const char *tessera_form_name(uint32_t form);
#define TESSERA_PK_BYTES 906u                       /* the saved state, version 22 (tessera.c: TESS_PK_TRACK x TESSERA_TRACKS,
                                                     * then the project's TESS_PK_TAIL) */
#define TESSERA_PK_BYTES_V21 894u                   /* version 21 (before ANSWER's MODE, TIME and BREAK) */
#define TESSERA_PK_BYTES_V20 762u                   /* version 20 (before ANSWER's extra 8 notes and its CHORD switch) */
#define TESSERA_PK_BYTES_V19 730u                   /* version 19 (before ANSWER's HOLD) */
#define TESSERA_PK_BYTES_V18 602u                   /* version 18 (before ANSWER) */
#define TESSERA_PK_BYTES_V17 600u                   /* version 17 (before ENERGY's ARC and RESTS) */
#define TESSERA_PK_BYTES_V16 596u                   /* version 16 (before CHORD's BREATH) */
#define TESSERA_PK_BYTES_V15 588u                   /* version 15 (before SUB) */
#define TESSERA_PK_BYTES_V14 584u                   /* version 14 (before Grids' PART4) */
#define TESSERA_PK_BYTES_V13 572u                   /* version 13 (before STEP EVOLVE) */
#define TESSERA_PK_BYTES_V12 540u                   /* version 12 (before Grids' KICK, SNR, HAT, TOMS, Chord's USER) */
#define TESSERA_PK_BYTES_V11 520u                   /* version 11 (before CHORD) */
#define TESSERA_PK_BYTES_V10 516u                   /* version 10 (before CONSTELLATION's LEN and FILL) */
#define TESSERA_PK_BYTES_V9 508u                    /* version 9 (before QUAD's columns, RANGE and LINK to several) */
#define TESSERA_PK_BYTES_V8 480u                    /* version 8 (before SERIES and CELLS) */
#define TESSERA_PK_BYTES_V7 392u                    /* version 7 (before CONSTELLATION) */
#define TESSERA_PK_BYTES_V6 380u                    /* version 6 (before NOTE LENGTH) */
#define TESSERA_PK_BYTES_V5 352u                    /* version 5 (before QUAD) */
#define TESSERA_PK_BYTES_V4 320u                    /* version 4 (before BRANCH, LOGIC, COND, SLOTH, OCHD) */
#define TESSERA_PK_BYTES_V3 204u                    /* version 3 (before BOUNCE, AWAKE, POLY): older projects and backups */
#define TESSERA_PK_BYTES_V2 188u                    /* version 2 (before GRIDS) */
#define TESSERA_PK_BYTES_V1 180u                    /* version 1 (before SEED) */
uint32_t tessera_pack(uint8_t *out);                /* live state -> TESSERA_PK_BYTES */
#define TESS_PG_BYTES 40u                           /* PAT GEN: a pattern's generator setup (pat_gen.c) */
void tessera_pg_store(uint32_t tr, uint32_t b);
void tessera_pg_load(uint32_t tr, uint32_t b);
void tessera_pg_copy(uint32_t tr, uint32_t from, uint32_t to);
int tessera_pg_check(uint32_t tr, const uint8_t *slot);
uint32_t tessera_pg_mode(uint32_t tr, uint32_t b);
const uint8_t *tessera_pg_slots(uint32_t tr);
void tessera_pg_put(uint32_t tr, const uint8_t *slots);
int tessera_unpack(const uint8_t *in);              /* 1 loaded; 0 refused (range check), nothing changed */
int tessera_unpack_ver(uint32_t ver, const uint8_t *in);   /* the same for a block of version ver (1..20) */
int tessera_check(uint32_t ver, const uint8_t *in);        /* the same checks, nothing loaded: 1 it would load */
#if CORE_TRACKS > 4
extern uint8_t tessera_pk_clip;                 /* tessera_pack: references past track 4 written OFF (a .tsp's block) */
void tessera_pack_track(uint8_t *o, uint32_t tr);                  /* one track's TESS_PK_TRACK bytes (XTRK) */
int tessera_unpack_track(const uint8_t *in, uint32_t tr, int apply);   /* checked (apply 0) or loaded (1) */
#endif
uint32_t tessera_pk_bytes(uint32_t ver);            /* a version's block length, 0 none */
void tessera_track_up(uint32_t ver, const uint8_t *in, uint8_t *out);   /* one track's record, version ver -> 20 */
void tessera_reset(void);                           /* every track OFF, defaults */
uint32_t tessera_ratchet(uint32_t tr);              /* SUB: the hits this step plays (1..8), its CHANCE drawn */
/* Tessera's parameters by number (pid.h: PID_TESS(x)). FROZEN: cords and saved projects keep these numbers, so an id
 * never changes meaning; new ones go at the end, a retired one stays as a gap. Ranges and help: pid.c TX_DESC */
enum {
    TX_MODE,                                        /* STEP (off) or a generator */
    TX_TUR_LEN, TX_TUR_PROB, TX_TUR_SPAN,
    TX_EUC_STEPS, TX_EUC_PULSES, TX_EUC_ROT,
    TX_MKV_LEAP, TX_MKV_DENS, TX_MKV_SPAN,
    TX_MRP_POS, TX_MRP_SNPA, TX_MRP_SNPB,
    TX_EV_LOCK, TX_EV_EVERY, TX_EV_AMOUNT, TX_EV_SEED,
    TX_FM_FORM, TX_FM_CONTRAST, TX_FM_FLOURISH,
    TX_TW_SHIFT, TX_TW_DROP, TX_TW_HUMAN, TX_TW_FOLLOW,
    TX_GRD_X, TX_GRD_Y, TX_GRD_DENS,
    TX_BNC_SPEED, TX_BNC_ANGLE, TX_BNC_BALLS,
    TX_AWK_LENA, TX_AWK_LENB, TX_AWK_PROB,
    TX_POL_DIV1, TX_POL_DIV2, TX_POL_DIV3, TX_POL_DIV4, TX_POL_SPAN,
    TX_TW_BRANCH, TX_TW_BR_TO, TX_TW_BR_MODE, TX_TW_LOGIC, TX_TW_LG_WITH, TX_TW_COND,
    TX_ORG_SPEED, TX_ORG_RATE,
    TX_QD_DIR, TX_QD_PROB, TX_QD_LINK,
    TX_NL_MODE, TX_NL_LEN, TX_NL_KEYS,
    TX_CS_Y, TX_CS_DENS, TX_CS_SIZE, TX_CS_AUTO,
    TX_SR_START, TX_SR_INTV, TX_SR_LOOP,
    TX_CL_RULE_RETIRED, TX_CL_TAP_RETIRED, TX_CL_SPAN_RETIRED,   /* (CELLS's, cut 2026-10-20: gaps, no parameter) */
    TX_QD_RANGE, TX_QD_MOVE1, TX_QD_MOVE2, TX_QD_MOVE3, TX_QD_MOVE4, TX_QD_EVERY1, TX_QD_EVERY2, TX_QD_EVERY3, TX_QD_EVERY4,
    TX_CS_LEN, TX_CS_FILL,
    TX_CH_PROG, TX_CH_BARS, TX_CH_HIT,
    TX_CH_OCT,
    TX_GRD_KICK, TX_GRD_SNR, TX_GRD_HAT, TX_GRD_TOMS,
    TX_CH_ULEN,
    TX_SV_LOCK, TX_SV_EVERY, TX_SV_AMOUNT,
    TX_GRD_PART4,
    TX_SUB_RATCH, TX_SUB_CHANCE,
    TX_CH_BREATH,
    TX_EN_ARC, TX_EN_RESTS,                         /* (the project's: one value, whichever track) */
    TX_AN_VARY, TX_AN_ECHO, TX_AN_FADE, TX_AN_ORDER, TX_AN_SHIFT, TX_AN_SPACE, TX_AN_LEN,
    TX_SUB_SHAPE,                                   /* (0x262: SUB's SHAPE, any track's) */
    TX_MIDI_CH,                                     /* (0x263: MIDI OUT's channel, any track's) */
    TX_KEY_LINK,                                    /* (0x264: KEY LINK, the project's: one value, whichever track) */
    TX_SD_SOURCE, TX_SD_KEEP,                       /* (0x265, 0x266: STEP as seed's SOURCE and KEEP, any track's) */
    TX_SUB_HUMAN,                                   /* (0x267: TIMING's HUMAN TIME, any track's) */
    TX_ACC_LIMIT, TX_ACC_MODE,                      /* (0x268, 0x269: the pitch accumulator's LIMIT and MODE, a STEP
                                                     * track's) */
    TX_SD_GRAVITY,                                  /* (0x26A: STEP as seed's GRAVITY, any track's) */
    TX_SV_HOW,                                      /* (0x26B: STEP EVOLVE's HOW, a STEP track's) */
    TX_EN_LEVEL,                                    /* (0x26C: ENERGY's LEVEL, the project's: one value, whichever track) */
    TX_EN_DEPTH,                                    /* (0x26D: ENERGY's DEPTH, any track's) */
    TX_FM_DEVELOP,                                  /* (0x26E: FORM's DEVELOP, a generator track's) */
    TX_MIDI_TR,                                     /* (0x26F: MIDI OUT's TRANSPOSE, any track's) */
    TX_TUNE,                                        /* (0x270: the user tuning, the project's: tune.h tune_sel) */
    TX_SOUND,                                       /* (0x271: SOUND ON / OFF, any track's: OFF plays no voices) */
    TX_FC_FORM, TX_FC_PHRASE, TX_FC_WANDER,         /* (0x272..0x274: form chaining, the project's: one value, whichever
                                                     * track) */
    TX_FC_REP1, TX_FC_REP2, TX_FC_REP3, TX_FC_REP4, /* (0x275..0x278: the repeats of the chain's four places) */
    TX_FC_FOLLOW, TX_FC_SKIP,                       /* (0x279, 0x27A: FOLLOW / OWN and SKIP, a generator track's) */
    TX_ET_AMOUNT, TX_ET_DWELL, TX_ET_STYLE, TX_ET_FADE,   /* (0x27B..0x27E: Entries, the project's: one value, whichever
                                                     * track) */
    TX_ET_ROLE,                                     /* (0x27F: Entries' ROLE, any track's) */
    TX_PL_LENGTH, TX_PL_SHAPE, TX_PL_PEAK, TX_PL_COUNT, TX_PL_END,   /* (0x280..0x284: the piece planner, the project's) */
    TX_PL_USER1, TX_PL_USER2, TX_PL_USER3, TX_PL_USER4,             /* (0x285..0x28C: SHAPE USER's eight levels) */
    TX_PL_USER5, TX_PL_USER6, TX_PL_USER7, TX_PL_USER8,
    TX_MACRO1, TX_MACRO2, TX_MACRO3, TX_MACRO4,     /* (0x28D..0x290: PERF's four MACROs, the project's: cord sources) */
    TX_TW_HOLD,                                     /* (0x291: FOLLOW's HOLD, a generator track's: OFF, T1..T4) */
    TX_FC_KEYB, TX_FC_KEYC,                         /* (0x292, 0x293: the CHAIN's B and C sections' key, the project's) */
    TX_SUB_SPLIT, TX_SUB_SPLIT_HOW,                 /* (0x294, 0x295: TIMING's SPLIT and HOW, any track's) */
    TX_TW_FHOW, TX_TW_FRHY,                         /* (0x296, 0x297: FOLLOW's HOW and RHYTHM, a generator track's) */
    TX_PAT_GEN,                                     /* (0x298: PAT GEN, any track's: each pattern its own generator) */
    TX_MIDI_DMAP,                                   /* (0x299: MIDI OUT's DRUM MAP, any track's: midi_out.c) */
    TX_ET_ORDER,                                    /* (0x29A: Entries' ORDER, any track's: AUTO, 1ST..4TH) */
    TX_SEQ_DIR,                                     /* (0x29B: the STEP pattern's DIR, the playing one's: pattern.c) */
    TX_CH_STRUM, TX_CH_SDIR,                        /* (0x29C, 0x29D: CHORD's STRUM and its DIR, a CHORD track's) */
    TX_BUSA_MODE, TX_BUSA_LAG, TX_BUSB_MODE, TX_BUSB_LAG,   /* (0x29E..0x2A1: the MIX buses', the project's: cord.c) */
    TX_MOD_DEPTH,                                   /* (0x2A2: MOD DEPTH, the project's: cord.c cord_mdepth_get) */
    TX_AN_CHORD,                                     /* (0x2A3: ANSWER's CHORD, any track's: ARP spreads a chord
                                                     * apart, TRUE lets it share a step) */
    TX_AN_MODE, TX_AN_TIME, TX_AN_BREAK,            /* (0x2A4..0x2A6: ANSWER's MODE (REPLY / BEND), BEND's TIME and
                                                     * BREAK, any track's) */
    TX_QNT_LINK,                                    /* (0x2A7: QNT LINK, the project's: one value, whichever track) */
    TX_SECTION_PC,                                  /* (0x2A8: MIDI OUT's SECTION PC, any track's: form_chain.c) */
    TX_CH_WHEN, TX_CH_BY,                           /* (0x2A9, 0x2AA: CHORD's MOVE WHEN and BY, a CHORD track's) */
#if TESS_ATLAS_BANKS
    TX_BUSC_MODE, TX_BUSC_LAG, TX_BUSD_MODE, TX_BUSD_LAG,   /* (0x2AB..0x2AE: the MIX buses C, D's, the project's, an
                                                     * 8-track build's: cord.c, TESS_BUS_CD) */
    TX_GRD_BANK,                                    /* (0x2AF: ATLAS's BANK, an 8-track build's: gen.h GEN_AB_*) */
#endif
#if TESS_FLOURISH
    TX_RSV_2B0,                                     /* (0x2B0: claimed for user samples' PAD; GEN LANE does it) */
    TX_KIT_FROM,                                    /* (0x2B1: KIT FROM, a DRUM track's: another track's kit, voice.c) */
    TX_FL_WHERE, TX_FL_WHAT, TX_FL_HEAT,            /* (0x2B2..0x2B4: FLOURISH, an 8-track build's: seq_sub.c fl_step) */
#endif
#if TESS_GEN_FIT
    TX_GN_LANE, TX_GN_RANGE,                        /* (0x2B5, 0x2B6: a generator's LANE and RANGE, an 8-track build's:
                                                     * tessera.c tess_fit) */
#endif
#if TESS_CH_NOTES
    TX_CH_OFS1, TX_CH_OFS2, TX_CH_OFS3, TX_CH_OFS4, /* (0x2B7..0x2BA: CHORD MOVE BY NOTES, each note's offset; */
    TX_CH_ODEG,                                     /* 0x2BB: in semitones or degrees; an 8-track build's) */
    TX_CH_SLEN,                                     /* 0x2BC: CHORD MOVE BY STEPS' length, 1..16 strikes */
#endif
#if TESS_MIDI_FX                                    /* (Tessera MIDI's; the routing, CHANNELS and MODULAR Cosmati's and
                                                     * the Daisy's too, on an EXT track: the ids between, Tessera MIDI's
                                                     * only, are gaps there) */
    TX_CH_SPREAD = 0xBD,                            /* (0x2BD: SCL > CHORD's SPREAD, 0..3 octaves: chord.c; Tessera MIDI) */
    TX_CH_BASS, TX_CH_BASSCH,                       /* (0x2BE, 0x2BF: its BASS, OFF / 1 / 2 octaves down, and FX >
                                                     * CHANNELS' BASS CH, SAME or 1..16: midi_out.c mo_route) */
    TX_CH_RR, TX_CH_RRN,                            /* (0x2C0, 0x2C1: FX > CHANNELS' SPREAD, OFF / CHORD / ROUND, over
                                                     * COUNT 2..8 channels from the track's: midi_out.c mo_route) */
#endif
#if TESS_DLANES
    TX_DL_NOTE = 0xC2, TX_DL_CH, TX_DL_LEN, TX_DL_DIV,   /* (0x2C2..0x2CB: a drum lane's, the one tessera.dl_sel picks: */
    TX_DL_EUCL, TX_DL_ROT, TX_DL_CHANCE, TX_DL_RATCH,   /* SEQ > LANE, LANE+ and its OCT- layer; drum_lanes.c) */
    TX_DL_COND, TX_DL_NUDGE,
#endif
#if TESSERA_MIDI_ONLY
    TX_ET_CELLA = 0xCC, TX_ET_CELLB, TX_ET_CELLC,   /* (0x2CC..0x2CE: ENTRIES' grid, the track's cell for FORM letter A,
                                                     * B, C: AUTO IN OUT FADE, a view of tessera.et_grid (saved in
                                                     * TSP_EGRID); Tessera MIDI. 0x2C2..0x2CB: tm/b4-drums' lanes) */
#endif
#if TESS_ARP_X
    TX_AR_FAST = 0xCF,                              /* (0x2CF..0x2D8: the arp's, tessera.ar: ARP's RATE past 1/32, */
    TX_AR_OCTM, TX_AR_RESTART, TX_AR_SRC, TX_AR_LEN,   /* ARP+, */
    TX_AR_STEP, TX_AR_NOTE, TX_AR_RATCH, TX_AR_ACC, TX_AR_GATE,   /* ARP SEQ: the step tessera.ar_sel picks) */
#endif
#if TESS_MIDI_FX
    TX_RT_PORT = 0xD9,                              /* (0x2D9..0x2E4: the routing, tessera.rt: FX > ROUTE's PORT, */
    TX_RT_SPLO, TX_RT_SPHI, TX_RT_SPCH,             /* SPLIT, */
    TX_RT_VLAT, TX_RT_VLCH,                         /* VEL LAYER (OCT- held), */
    TX_RT_PROG, TX_RT_BANKM, TX_RT_BANKL,           /* FX > PROGRAM's, */
    TX_RT_PROGA, TX_RT_PROGB, TX_RT_PROGC,          /* and its OCT- layer: a section's) */
#endif
#if TESSERA_MIDI_ONLY
    TX_CR_OUT = 0xE5,                               /* (0x2E5..0x2ED: crow, tessera.crow, the project's: FX > CROW's */
    TX_CR_MODE, TX_CR_SRC, TX_CR_SLEW,              /* OUT (tessera.cr_sel, not saved), the output's MODE, SOURCE, SLEW, */
    TX_CR_RANGE, TX_CR_TR, TX_CR_REF,               /* OCT- held: RANGE, TRANSPOSE, REF NOTE (everyone's); */
    TX_CR_IN1, TX_CR_IN2,                           /* FX > CROW IN's two: crow.c) */
    TX_DX_IN = 0xEE,                                /* (0x2EE: SEQ > LANE on X1..X4, the extra pad's IN; its NOTE and CH
                                                     * are TX_DL_NOTE's and TX_DL_CH's: tessera.dx) */
#endif
#if TESS_MIDI_FX
    TX_SC_A = 0xEF, TX_SC_B, TX_SC_X,               /* (0x2EF..0x2F1: GLO > SCENES, the project's: A, B, XFADE; scene.c) */
    TX_MD_ACC = 0xF2, TX_MD_SLIDE, TX_MD_FINE,      /* (0x2F2..0x2F5: FX > MODULAR, the track's ACC CC, SLIDE CC, FINE, */
    TX_MD_GATE,                                     /* GATE: tessera.md_cc, md_fine, md_gate) */
#endif
#if TESS_MIDI_FX && TESS_LFORM
    TX_SC_FOLLOW = 0xF6,                            /* (0x2F6: SCENES FOLLOW, the project's, every 8-track build's;
                                                     * tessera.lf: scene.c) */
#endif
#if TESSERA_MIDI_ONLY
    TX_ET_FCC = 0xF7,                               /* (0x2F7: ENTRIES FADE CC, the project's, Tessera MIDI's; tessera.lf:
                                                     * cord.c) */
#endif
#if TESSERA_TRACKS > 4
    TX_ET_THROW = 0xF8,                             /* (0x2F8: ENTRIES THROW, the project's, an 8-track build's: a cut
                                                     * exit's last step to the echo; tessera.et_throw, entries.c) */
    TX_MV_AMOUNT, TX_MV_STYLE,                      /* (TX_MV_STYLE: TESS_MV_STYLES of them, entries.c MV_RULES) */                      /* (0x2F9, 0x2FA: GLO > MOVES' generator, the project's: how many
                                                     * bars DRAW cuts, by which rules; tessera.mv_*, entries.c) */
#endif
#if TESS_CH_RHY
    TX_CH_START = 0xFB, TX_CH_RHY,                  /* (0x2FB, 0x2FC: CHORD START, the chord its progression begins on
                                                     * (gen_chord_t.rot), and RHYTHM, the chords' lengths (TSP_CHRD);
                                                     * Cosmati's and the Daisy's too) */
#endif
#if TESSERA_MIDI_ONLY
    TX_TPL = 0xFD,                                  /* (0x2FD: PROGRAM's TEMPLATE, the track's device template, 0 NONE or
                                                     * the device's slot 1..8: tessera.tpl by name, tpl.c) */
    TX_II = 0xFE, TX_II_NOTES,                      /* (0x2FE, 0x2FF: crow ii, tessera.ii: the track's TO, the project's
                                                     * NOTES (crow.c). The last ids below 0x300; 0xFF on a page only
                                                     * through pid.c page_tx) */
#endif
    TX_COUNT
};
#if GEN_CS_PLANET
#define TX_CS_PLANET TX_CL_RULE_RETIRED           /* (0x23B, a gap CELLS left, Tessera MIDI's: CONSTELLATION PLANET,
                                                     * gen_constel_t.planet; TSP_CSPLN. The Synth build keeps the gap) */
_Static_assert(TX_CS_PLANET == 0x3B, "CONSTELLATION PLANET: its id");
#endif
#if TESSERA_MIDI_ONLY
#define TX_PC_STEPS TX_CL_TAP_RETIRED             /* (0x23C, 0x23D: gaps CELLS left, Tessera MIDI's: PC SEQ's STEPS and */
#define TX_PC_EVERY TX_CL_SPAN_RETIRED            /* EVERY, tessera.pcs; TSP_PCSEQ. The Synth build keeps the gaps) */
_Static_assert(TX_PC_STEPS == 0x3C && TX_PC_EVERY == 0x3D, "PC SEQ: its ids");
#endif
_Static_assert(TX_TW_HOLD == 0x91 && TX_FC_KEYC == 0x93 && TX_SUB_SPLIT_HOW == 0x95 && TX_TW_FRHY == 0x97 &&
               TX_PAT_GEN == 0x98 && TX_MIDI_DMAP == 0x99 && TX_ET_ORDER == 0x9A && TX_SEQ_DIR == 0x9B &&
               TX_CH_SDIR == 0x9D && TX_BUSB_LAG == 0xA1 && TX_MOD_DEPTH == 0xA2 && TX_AN_CHORD == 0xA3 &&
               TX_AN_BREAK == 0xA6 && TX_QNT_LINK == 0xA7 && TX_SECTION_PC == 0xA8 && TX_CH_BY == 0xAA,
               "parameter ids are stored: never renumbered");
#if TESS_ATLAS_BANKS
_Static_assert(TX_GRD_BANK == 0xAF && TX_BUSC_MODE == 0xAB && TX_BUSD_LAG == 0xAE, "parameter ids are stored: never renumbered");
_Static_assert(!TESS_BUS_CD || TESS_ATLAS_BANKS, "BUS C, D: their ids in the 8-track builds' range");
#endif
#if TESS_FLOURISH
_Static_assert(TESS_ATLAS_BANKS && TX_FL_WHERE == 0xB2 && TX_FL_HEAT == 0xB4, "parameter ids are stored: never renumbered");
enum { FL_DOUBLE, FL_DROP, FL_ECHO, FL_OCTAVE, FL_WHATS };   /* TX_FL_WHAT (saved: append only) */
#endif
#if TESS_KIT_FROM
_Static_assert(TX_KIT_FROM == 0xB1, "parameter ids are stored: never renumbered");
#endif
#if TESS_GEN_FIT
_Static_assert(TESS_FLOURISH && TX_GN_LANE == 0xB5 && TX_GN_RANGE == 0xB6, "parameter ids are stored: never renumbered");
#define TESS_GN_LANES 8u                            /* TX_GN_LANE 1..8: BD SD CP CH OH TM RS CB */
#define TESS_GN_RANGE 3u                            /* TX_GN_RANGE 1..3 octaves */
#endif
#if TESS_CH_NOTES
_Static_assert(TESS_GEN_FIT && TX_CH_OFS1 == 0xB7 && TX_CH_ODEG == 0xBB && TX_CH_SLEN == 0xBC, "parameter ids are stored: never renumbered");
#endif
#if TESSERA_MIDI_ONLY
_Static_assert(TESS_CH_NOTES && TX_CH_SPREAD == 0xBD && TX_CH_BASSCH == 0xBF && TX_CH_RRN == 0xC1 &&
               TX_DL_NOTE == 0xC2 && TX_DL_NUDGE == 0xCB && TX_ET_CELLA == 0xCC && TX_ET_CELLC == 0xCE &&
               TX_AR_FAST == 0xCF && TX_AR_GATE == 0xD8 && TX_RT_PORT == 0xD9 && TX_RT_PROGC == 0xE4 &&
               TX_CR_OUT == 0xE5 && TX_CR_IN2 == 0xED && TX_SC_A == 0xEF && TX_SC_X == 0xF1 && TX_MD_ACC == 0xF2 &&
               TX_MD_FINE == 0xF4 && TX_MD_GATE == 0xF5 && TX_SC_FOLLOW == 0xF6 && TX_ET_FCC == 0xF7 &&
               TX_CH_START == 0xFB && TX_CH_RHY == 0xFC && TX_II == 0xFE && TX_II_NOTES == 0xFF && TX_COUNT == 0x100,
               "parameter ids are stored: never renumbered");
_Static_assert(sizeof(tess_crow_t) == 24u, "TSP_CROW: its bytes");
_Static_assert(sizeof(tess_ii_t) == 12u && TESSERA_TRACKS <= 8u, "TSP_CROWII: its bytes");
#endif
#if TESS_DLANES
_Static_assert(TX_DL_NOTE == 0xC2 && TX_DL_NUDGE == 0xCB, "parameter ids are stored: never renumbered");
#endif
#if TESS_ARP_X
_Static_assert(TX_AR_FAST == 0xCF && TX_AR_GATE == 0xD8, "parameter ids are stored: never renumbered");
#endif
#if TESS_CH_SQ
#define TESS_SQ_TYPE 31u                            /* tessera.ch_sq: the type's bits, the inversion's from bit 5 */
#define TESS_SQ_INV 5u
#endif
#if TESS_MIDI_FX
_Static_assert(TX_CH_SPREAD == 0xBD && TX_CH_RRN == 0xC1 && TX_RT_PORT == 0xD9 && TX_RT_PROGC == 0xE4 &&
               TX_MD_ACC == 0xF2 && TX_MD_GATE == 0xF5 && TX_SC_A == 0xEF && TX_SC_X == 0xF1, "parameter ids are stored: never renumbered");
enum { TESS_RR_OFF, TESS_RR_CHORD, TESS_RR_ROUND };   /* TX_CH_RR (saved: append only) */
#define TESS_RR_DEF 6u                              /* TX_CH_RRN when 0: six channels (a six-voice synth, a voice a channel) */
#endif
#if TESS_LFORM
/* the long-form extras (tessera.lf; TSP_LFORM): SCENES FOLLOW (scene.c), ENTRIES FADE CC (cord.c cord_mix_tick,
 * Tessera MIDI's) */
enum { LF_SCF, LF_FCC, LF_N = 4 };
enum { SCF_OFF, SCF_ARC, SCF_FORM, SCF_G1, SCF_G2, SCF_G4, SCF_G8, SCF_N };   /* TX_SC_FOLLOW (saved: append only) */
enum { FCC_OFF, FCC_7, FCC_11, FCC_CUT, FCC_N };   /* (FCC_CUT: the track's CUTOFF, cord.c cord_mix_tick) */                                       /* TX_ET_FCC (saved: append only) */
#if TESS_MIDI_FX
_Static_assert(TX_SC_FOLLOW == 0xF6, "parameter ids are stored: never renumbered");
#endif
#endif
/* TX_SEQ_DIR: the order a STEP pattern plays its steps in (seq_dir.c) */
enum { SEQ_FWD, SEQ_BACK, SEQ_PEND, SEQ_FOLD, SEQ_RAND, SEQ_DRUNK, SEQ_DIRS };
#define TESS_STRUM_MS 250u                          /* TX_CH_STRUM: up to 250 ms between a chord's notes (a byte, in ms) */
#define TESS_STRUM_DETENTS 39u                      /* its knob: 1..10 ms by 1, 15..60 by 5, 70..250 by 10 */
enum { TESS_STR_UP, TESS_STR_DOWN, TESS_STR_ALT, TESS_STR_DIRS };   /* TX_CH_SDIR (saved: append only) */
/* TX_CH_WHEN: which strikes of a BEAT, STEP or OFFBEAT chord move: the bar's last, its last two, every second, the last
 * before the chord changes, one a bar from the SEED. TX_CH_BY: how far: the whole shape by semitones, by scale degrees
 * (in key), the next inversion, an octave up, the top note a degree up, the next chord a semitone below (saved: append
 * only) */
enum { TESS_CW_OFF, TESS_CW_LAST, TESS_CW_LAST2, TESS_CW_ODD, TESS_CW_CHANGE, TESS_CW_RAND, TESS_CW_N };
enum { TESS_CB_DN2, TESS_CB_DN1, TESS_CB_UP1, TESS_CB_UP2, TESS_CB_UP3, TESS_CB_DEG1, TESS_CB_DEG2, TESS_CB_INVU,
       TESS_CB_INVD, TESS_CB_OCT, TESS_CB_TOP, TESS_CB_LEAD,
#if TESS_CH_NOTES
       TESS_CB_NOTES,                               /* (an 8-track build's: each note its own, ch_ofs; the record's
                                                     * CHMOVE part has +1 ST in its place, TSP_CHOFS the real one) */
       TESS_CB_STEPS,                               /* (a transpose per strike, ch_stp; the same stand-in, TSP_CHSTEP) */
#endif
       TESS_CB_N };
/* TX_TW_FHOW: the source's note as it is, the nearest chord tone, mirrored, a bass, CANON 1..8 notes back, or counted
 * into the CHORD track's chord (HARM, after the 8 CANONs: older firmware loads no project that uses it) */
enum { TESS_FH_SAME, TESS_FH_CHORD, TESS_FH_CONTRA, TESS_FH_BASS, TESS_FH_CANON, TESS_FH_HARM = TESS_FH_CANON + 8,
       TESS_FH_COUNT };
#define TESS_FH_IS_CANON(h) ((h) >= TESS_FH_CANON && (h) < TESS_FH_HARM)
/* TX_TW_FRHY. KICK (Tessadub in Cosmati, step 6; an 8-track build's, TESS_FR_KICKS): as SOURCE, counting only the
 * source's kick part (an ATLAS track's: tessera.c tess_grids_play); saved as SOURCE where an older or 4-track firmware
 * reads it (the FMODE part, XTRK) and as KICK in TSP_FKICK */
/* NOKICK and AFTER (the genre tools, TESS_GENRE): the track's own hits but never on a step where the source kicked (a
 * house bass between the kicks), or only the step after each kick (a rolling techno bass); saved as OWN where other
 * firmware reads it and as themselves in TSP_GENRE */
enum { TESS_FR_OWN, TESS_FR_SOURCE, TESS_FR_BOTH, TESS_FR_KICK, TESS_FR_NOKICK, TESS_FR_AFTER };
#define TESS_FR_COUNT (TESS_GENRE ? 6u : TESS_FR_KICKS ? 4u : 3u)
#if TESS_GENRE
#define TESS_FR_SAVED(r) ((r) == TESS_FR_KICK ? (uint8_t)TESS_FR_SOURCE : (r) > TESS_FR_KICK ? (uint8_t)TESS_FR_OWN : (uint8_t)(r))
#elif TESS_FR_KICKS
#define TESS_FR_SAVED(r) ((r) == TESS_FR_KICK ? (uint8_t)TESS_FR_SOURCE : (uint8_t)(r))   /* (what another firmware reads) */
#else
#define TESS_FR_SAVED(r) ((uint8_t)(r))                    /* (no KICK: the FM-1's image as it was) */
#endif
enum { TESS_DM_GM, TESS_DM_ROW, TESS_DM_COUNT };   /* TX_MIDI_DMAP: General MIDI's drum notes, or one a track in a row */
enum { TESS_SPLIT_DOUBLE, TESS_SPLIT_PUSH, TESS_SPLIT_MIX, TESS_SPLIT_HOWS };   /* TX_SUB_SPLIT_HOW */
#define TESS_HUMAN_MS 60u                           /* TX_SUB_HUMAN: a step up to 60 ms late */
#define TESS_ACC_LIMIT 14u                          /* TX_ACC_LIMIT: up to two octaves of a 7-note scale */
#define TESS_ACC_LIMIT_DEF 7u
enum { TESS_ACC_WRAP, TESS_ACC_PING, TESS_ACC_CLAMP, TESS_ACC_MODES };   /* TX_ACC_MODE */
enum { TESS_SD_FREE, TESS_SD_RHYTHM, TESS_SD_PITCH, TESS_SD_KEEPS };   /* TX_SD_KEEP */
#define TESS_SD_KEYS (TESSERA_TRACKS + 1u)                  /* TX_SD_SOURCE KEYS: the track's own take (step_seed.c) */
uint32_t tessera_sd_print(uint32_t tr, int go);      /* REC held: a KEYS take into the STEP pattern (ui_input.c) */
enum { TESS_SV_DRIFT, TESS_SV_ORNAMENT, TESS_SV_SERIAL, TESS_SV_HOWS };   /* TX_SV_HOW */
void tessera_sd_play(void);                         /* seq.c, PLAY: STEP as seed's loops from their sources again */
void tessera_sd_layer_knob(uint32_t k, int32_t s);  /* TURING / EUCLID / MARKOV / MORPH on GEN, OCT- held: KNOB 2
                                                     * SOURCE, 3 KEEP, 4 GRAVITY */
#define TESS_MIDI_OFF 17u                           /* TX_MIDI_CH: 0 AUTO, 1..16, 17 OFF */
#define TESS_MIDI_TR 48                             /* TX_MIDI_TR: -48..48 semitones, four octaves either way */
int32_t tessera_param_get(uint32_t tr, uint32_t x);           /* the value its page shows */
void tessera_param_poke(uint32_t tr, uint32_t x, int32_t v); /* written as it is (cord.c, around a step) */
void tessera_param_set(uint32_t tr, uint32_t x, int32_t v);  /* clamped, with what its knob does besides (a MODE
                                                               * change releases the notes, STEPS keeps PULSES ..) */
/* the UI's view of a track's generators (read only; tr < TESSERA_TRACKS) */
const gen_turing_t *tessera_turing(uint32_t tr);
const gen_euclid_t *tessera_euclid(uint32_t tr);
const gen_markov_t *tessera_markov(uint32_t tr);
const gen_morph_t *tessera_morph(uint32_t tr);
const gen_grids_t *tessera_grids(uint32_t tr);
const gen_bounce_t *tessera_bounce(uint32_t tr);
const gen_awake_t *tessera_awake(uint32_t tr);
void tessera_awake_select(uint32_t tr, uint32_t step);   /* the step KNOB 1 (A) and KNOB 2 (B) set (the same again, or
                                                        * step 16: none) */
const gen_poly_t *tessera_poly(uint32_t tr);
const gen_quad_t *tessera_quad(uint32_t tr);
void tessera_quad_cols_knob(uint32_t k, int32_t s);  /* OCT- held on GEN in QUAD: COL, MOVE, EVERY (RANGE: the GEN sheet) */
uint32_t tessera_quad_every(uint32_t c);            /* column c's EVERY in steps */
const gen_constel_t *tessera_constel(uint32_t tr);
uint32_t tessera_cs_speed(uint32_t tr);                 /* Constellation's SPEED: the track's DIV, 0 the slowest .. 7 */
#define TESS_CS_SPEEDS 8u                               /* (4BAR .. 1/32, the straight DIVs) */
void tessera_constel_layer_knob(uint32_t k, int32_t s);   /* OCT- held on GEN in CONSTELLATION: LOCK, LEN, FILL (SIZE: the GEN sheet) */
void tessera_grids_layer_knob(uint32_t k, int32_t s);      /* OCT- held on GEN in GRIDS: KICK, SNR, HAT (TOMS: the GEN sheet) */
const char *tessera_grids_part4_name(uint32_t tr);         /* the fourth part's sound: TOM, CLAP, HATOP, RIM, BELL */
int tessera_grids_part4_note(uint32_t tr, uint32_t note);  /* OCT- held on GEN in GRIDS, a key: note's sound picked (1) */
#if TESS_DLANES
uint32_t tessera_grids_lane_parts(uint32_t tr, uint32_t l);   /* SEQ > LANE: the ATLAS parts on lane l (1 KICK, 2 SNARE,
                                                              * 4 HAT, 8 the fourth), 0 none */
#endif
uint32_t tessera_chord_user_key(uint32_t tr, uint32_t note, int first);
#if TESS_CH_NOTES
enum { TESS_CC_ADD, TESS_CC_COPY, TESS_CC_DEL, TESS_CC_ROOT, TESS_CC_TYPE };
int tessera_chord_card(uint32_t tr, uint32_t at, uint32_t op, int32_t d);
void tessera_chord_step(uint32_t tr, uint32_t k, int32_t d);
#if TESS_CH_SQ
void tessera_chord_sq(uint32_t tr, uint32_t k, uint32_t inv, int32_t d);   /* step k's type (inv 0) or inversion turned */
#endif
#endif   /* CHORD USER: a key's chord (0 full) */
#if TESSERA_MIDI_ONLY
#include "tpl.h"                                         /* the device templates (tpl.c) */
#endif
/* STEP EVOLVE (step_evolve.c): a STEP track's EVOLVE page evolves its written steps; they stay as written until kept */
int tessera_step_on(uint32_t tr);                        /* a STEP track (no generator, no ARP): its EVOLVE page */
const step_t *tessera_step_vary(track_t *t, const step_t *s, step_t *out);   /* seq.c: the step as it plays */
uint32_t tessera_step_varied(uint32_t tr);               /* steps playing a change now */
uint32_t tessera_sd_loop(uint32_t tr, uint8_t *now, uint8_t *home, uint32_t *at);   /* TURING / MORPH from a SOURCE: its loop now and as written (the pictures) */
int tessera_step_now(uint32_t tr, uint32_t i, step_t *out);   /* step i as it plays now: 1 changed (the pictures) */
uint32_t tessera_step_serial(uint32_t tr, uint32_t *arg);   /* SERIAL's transform now (TESS_SV_SER_*), its argument */
void tessera_step_clear(uint32_t tr);                    /* the steps as written again (KNOB 4 CLEAR) */
void tessera_sv_layer_knob(uint32_t k, int32_t s);       /* its page, OCT- held: KNOB 3 PAT GEN, 4 HOW */
uint32_t tessera_step_keep(uint32_t tr);                 /* REC held: the changes become the steps; returns how many */
#if TESS_TNAMES
uint32_t tess_tname(uint32_t tr, char *b);                 /* track tr's name into b (TESS_TNAME_LEN + 1 bytes, NUL
                                                            * ended; "" unnamed): its length */
uint32_t tess_tname_set(uint32_t tr, const char *s);       /* sets it (tessera.c: kept to the NAME screen's set): 0
                                                            * done, 1 no such track */
#endif
uint32_t tess_strum_at(uint32_t i);                        /* STRUM's detent i (0..TESS_STRUM_DETENTS) in ms */
uint32_t tess_strum_detent(uint32_t ms);                   /* the detent at or below ms */
void tessera_strum_knob(int32_t s);                        /* OCT- held on GEN in CHORD, KNOB 2: STRUM a detent */
void tessera_chord_oct_knob(int32_t s);                    /* OCT- held on GEN in CHORD, KNOB 4: OCT */
const gen_series_t *tessera_series(uint32_t tr);
#if TESS_CELLS
const gen_cells_t *tessera_cells(uint32_t tr);
#endif
#if TESS_GROW
const gen_grow_t *tessera_grow(uint32_t tr);
const char *tessera_grow_name(uint32_t plant);         /* PLANT's name, 4 letters */
#endif
const tessera_answer_t *tessera_answer(uint32_t tr);
void tessera_answer_hear(track_t *t, uint32_t note, uint32_t vel);   /* a key / MIDI note on the track, on its step */
void tessera_answer_hear_at(track_t *t, uint32_t note, uint32_t vel, uint32_t late);   /* seq.c: late, played past
                                                     * the middle of the step playing: on the next, as REC places it */
void tessera_answer_key(track_t *t, uint32_t note, uint32_t vel, uint32_t late);   /* seq.c: a key on t, to its ANSWER
                                                     * and each ANSWER with t as SOURCE */
void tessera_answer_release(track_t *t, uint32_t note);   /* seq.c input_off: that key is up, close its hold */
void tessera_answer_layer_knob(uint32_t k, int32_t s);  /* OCT- held on GEN in ANSWER: SOURCE, ORDER, SHIFT */
uint32_t tessera_answer_count(uint32_t tr);             /* the answers FADE gives (1..16), 0: never forgets (loops) */
const gen_chord_t *tessera_chord(uint32_t tr);
uint32_t tessera_chord_pcs(void);     /* QNT CHRD: the chord the first CHORD track plays (pitch classes, bit 0 C), 0 none */
uint32_t tessera_chord_root(void);    /* its root, a pitch class (0 none) */
int32_t tessera_harm_tone(uint32_t pcs, uint32_t root, int32_t c, int32_t i);   /* degree i counted into the chord */
int32_t tessera_harm_note(const track_t *t, int32_t n);       /* QNT HARM: note n of t's scale as a chord tone */
int32_t tessera_harm_degree(const track_t *t, int32_t i);     /* QNT HARM: degree i from C4's ROOT as a chord tone */
int32_t tessera_snap_plain(const track_t *t, int32_t n);      /* tessera_snap_note without HARM's counting (CHRD's) */
uint32_t tessera_chord_snap(uint32_t pcs, int32_t n);   /* n moved to the nearest note of pcs (a tie: down), 0..127 */
uint32_t tessera_chord_at(uint32_t tr, uint32_t i, char *name);   /* chord i of its progression: name (12 B) -> pitch
                                                                 * classes (bit 0 C) | its root's << 12 */

#endif
