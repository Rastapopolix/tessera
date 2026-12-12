/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Cords (phase 2, the signal bus): up to CORD_MAX connections, each from a source on one track to a destination on
 * another (or the same), with an amount and an offset. They extend Melodee's per-track MOD matrix (mod.c), whose four
 * routes stay as they are. This header: the limits and the destinations a cord can reach (cord.c CORD_DESTS). */
#ifndef CORD_H
#define CORD_H
#include <stdint.h>

/* BUS C and D (Cosmati: an 8-track build's, Theo 2026-11-27): two more MIX buses, as A and B; the FM-1 has A and B,
 * and drops a mod into or out of C or D (an unknown code) */
#ifndef TESS_BUS_CD
#define TESS_BUS_CD (CORE_TRACKS > 4)
#endif
#define CORD_NBUS (TESS_BUS_CD ? 4u : 2u)
#define CORD_MAX 32u              /* the fixed maximum: the saved format and the worst-case cost are sized for it */
/* how many are in use now: the FM-1's 16 (Theo 2026-10-16), an 8-track build's 32 (Cosmati, Theo 2026-11-27). The cords
 * are saved CORD_MAX wide either way, so raising it changes no format; on the FM-1 mods 17..32 load silent (dropped).
 * cord_mask_t: a bit a live cord */
#if CORE_TRACKS > 4
#define CORD_LIVE 32u
typedef uint32_t cord_mask_t;
#else
#define CORD_LIVE 16u
typedef uint16_t cord_mask_t;
#endif

/* How a destination is moved, and when (each one checked against where the firmware reads it):
 *   CK_VOICE  per voice, in mod.c mod_voice: the voice's pitch, cutoff, shape, gain (mod.c's MD_PITCH .. MD_AMP)
 *   CK_BLOCK  a track parameter, modulated in place for the part's block (mod.c mod_begin .. mod_end); only those
 *             read inside it: mix_part after mod_begin, track_render_audio, env_tick, track_lfo_tick, the FX send
 *   CK_DEPTH  the track LFO's depth (mod.c's MD_DEPTH: a gain on the LFO wherever it goes)
 *   CK_STEP   a Tessera setting, in place around the track's generator step (tessera_clock_step)
 *   CK_GLOBAL a project setting of the send effects (SEND FX 1..3, RETURN), for the block (fx.c fx_bus_start): one
 *             for every track, so the cord's destination track means nothing (kept 0)
 *   CK_CORD   another cord's move (M1 AMT .. M16 AMT: its AMOUNT, a fixed cord's OFFSET), for the block (cord.c
 *             cord_tick): the project's, destination track 0 as CK_GLOBAL. One level: an M AMT cord's own move is
 *             never moved
 *   CK_FILL   the project's FILL (seq.c, the steps set to FILL / NOT FILL), held while the move is 50 % or more
 *             (cord.c cord_fill_tick); destination track 0 as CK_GLOBAL
 *   CK_TEMPO  the project's tempo on CLK INT (mix.c seq_tempo_q12, cord.c cord_tempo_tick): a full move doubles it, a
 *             full move down halves it; BPM itself is left alone; destination track 0 as CK_GLOBAL
 *   CK_CC     a MIDI CC out on the destination track's MIDI OUT channel (cord.c cord_cc_tick, issue #374): its number
 *             the cord's own (cord_cc_num, OCT- held + KNOB 3 on MODS); a track's, as CK_BLOCK (before CK_GLOBAL: the
 *             kinds are not saved, only the codes)
 *   CK_CLOCK  the track's generator clock (cord.c cord_clock_tick, seq.c seq_grid_tick): a track with a live one is
 *             stepped by the cord's edges alone, not by its DIV (always a GATE cord: its OFFSET the threshold; AMOUNT
 *             is the division, every n-th edge, its sign the edge); a track's, before CK_GLOBAL
 *   CK_PLAY   whether the destination track's notes sound (cord.c cord_play_tick, voice.c trk_note_on): shut while its
 *             mods together are under half, its generator playing on unheard (as MUTE: it still leads); a track's
 *   CK_SEQ    a track parameter the sequencer reads (GATE, SWING, GLIDE, ARP's RATE GATE OCT): in place around
 *             seq.c seq_advance (cord.c cord_seq_begin .. cord_seq_end, a change made inside kept: motion playback), and
 *             as CK_BLOCK in the render (GLIDE's speed); a live key's note-on is in neither; a track's
 *   CK_VEL    the velocity of the destination track's note-ons (cord.c cord_vel, voice.c trk_note_on): its mods'
 *             shares added, 100 % the whole 1..127; a track's
 *   CK_BUS    a project MIX bus, BUS A or B (cord.c cord_bus_tick): its cords combined by its MODE, then its LAG, each
 *             block; read back as the source BUS A / BUS B one block later; destination track 0 as CK_GLOBAL
 *   CK_MDEPTH the project's MOD DEPTH (cord.c cord_mdepth_tick): added to its setting, each block; destination track 0
 *             as CK_GLOBAL; its own cords are never scaled by it */
/*   CK_LRST   (TESS_LFO_SLOPE) the destination track's LFO started again from its cycle's start (core.h LFO_PH0) as
 *             its mods together rise past half (cord.c cord_lrst_tick): a gate's edge fires a SLOPE, ONCE or not; a
 *             track's */
enum { CK_VOICE, CK_BLOCK, CK_DEPTH, CK_STEP, CK_CC, CK_CLOCK, CK_PLAY, CK_SEQ, CK_VEL,
#if TESS_LFO_SLOPE
       CK_LRST,
#endif
       CK_GLOBAL, CK_CORD, CK_FILL, CK_TEMPO, CK_BUS, CK_MDEPTH,
#if TESSERA_MIDI_ONLY
       CK_II,                                                       /* a Just Friends / W/ setting on crow's ii bus
                                                                     * (crow.c ii_mods): the project's */
#endif
};

/* Destination codes. FROZEN: saved cords keep them; new ones at the end, a retired one stays as a gap */
enum {
    CD_OFF,
    CD_PITCH, CD_CUTOFF, CD_SHAPE, CD_GAIN,                         /* per voice */
    CD_LEVEL, CD_PAN, CD_SPREAD,
    CD_ATTACK, CD_DECAY, CD_SUSTAIN, CD_RELEASE,
    CD_ENV_FLT, CD_ENV_PIT, CD_ENV_SHP,
    CD_LFO_RATE, CD_LFO_DEPTH, CD_LFO_PIT, CD_LFO_FLT, CD_LFO_SHP, CD_LFO_AMP,
    CD_FX_SEND,
    CD_E1, CD_E2, CD_E3, CD_E4, CD_E5, CD_E6, CD_E7, CD_E8,         /* the track engine's own eight */
    CD_TUR_PROB, CD_TUR_LEN,                                        /* Tessera, at the generator's step */
    CD_EUC_PULSES, CD_EUC_ROT,
    CD_MKV_LEAP, CD_MKV_DENS,
    CD_MRP_POS,
    CD_TW_SHIFT, CD_TW_DROP, CD_TW_HUMAN,
    CD_EV_AMOUNT, CD_FM_CONTRAST,
    CD_GRD_X, CD_GRD_Y, CD_GRD_DENS,
    CD_BNC_SPEED, CD_BNC_ANGLE, CD_AWK_PROB,
    CD_TW_BRANCH, CD_QD_PROB,
    CD_CS_Y, CD_CS_SIZE, CD_CS_DENS,
    CD_SR_START, CD_RETIRED_CL_RULE,                                /* (CELLS' RULE, cut: a gap, no destination) */
    CD_CS_AUTO,
    CD_CH_PROG,
    CD_GRD_KICK, CD_GRD_SNR, CD_GRD_HAT, CD_GRD_TOMS,
    CD_AN_VARY,
    CD_SUB_HUMAN,                 /* TIMING's HUMAN TIME */
    CD_FX1_MIX, CD_FX1_RATE, CD_FX1_CHAR,                           /* the track's inserts, FX 1..3 */
    CD_FX2_MIX, CD_FX2_RATE, CD_FX2_CHAR,
    CD_FX3_MIX, CD_FX3_RATE, CD_FX3_CHAR,
    CD_FX_SEND2, CD_FX_SEND3,
    CD_SF1_MIX, CD_SF1_RATE, CD_SF1_CHAR,                           /* the send effects (CK_GLOBAL) */
    CD_SF2_MIX, CD_SF2_RATE, CD_SF2_CHAR,
    CD_SF3_MIX, CD_SF3_RATE, CD_SF3_CHAR,
    CD_FX_RETURN,
    CD_M1_AMT,                                                      /* the cords' moves (CK_CORD): M1 AMT .. M16 AMT */
    CD_M16_AMT = CD_M1_AMT + 15,                                    /* (CORD_MAMT of them: mods 17..32 have none) */
    CD_FILL,                                                        /* the project's FILL (CK_FILL) */
    CD_TEMPO,                                                       /* the project's tempo (CK_TEMPO), issue #359 */
    CD_CC,                                                          /* a MIDI CC out (CK_CC), issue #374 */
    CD_SUB_SPLIT,                                                   /* TIMING's SPLIT */
    CD_SEQ_DIR,                                                     /* the STEP pattern's DIR (seq_dir.c) */
    CD_BUS_A, CD_BUS_B,                                             /* the project's MIX buses (CK_BUS) */
    CD_MOD_DEPTH,                                                   /* the project's MOD DEPTH (CK_MDEPTH, G9) */
    CD_PLAY,                                                        /* a track's notes heard or not (CK_PLAY, G8) */
    CD_CLOCK = 109,                                                 /* the track's generator clock (CK_CLOCK) */
    CD_CH_STRUM = 110, CD_CH_SDIR,                                  /* CHORD's STRUM and its DIR (CK_STEP) */
    CD_SUB_RATCH, CD_SUB_CHANCE,                                    /* SUB's RATCH and its CHANCE */
    CD_SGATE,                                                       /* the step GATE (CK_SEQ) */
    CD_NL_LEN,                                                      /* NOTE LEN's FIXED length */
    CD_EV_LOCK,                                                     /* EVOLVE's LOCK (deja vu) */
    CD_VELO,                                                        /* the note-ons' velocity (CK_VEL) */
    CD_SSWING, CD_GLIDE,                                            /* the track's SWING, GLIDE (CK_SEQ) */
    CD_SD_GRAVITY, CD_FM_DEVELOP,                                   /* GRAVITY, FORM's DEVELOP */
    CD_AN_ECHO, CD_AN_SHIFT, CD_AN_SPACE,                           /* ANSWER's ECHO, SHIFT, SPACE */
    CD_CH_BREATH,                                                   /* CHORD's BREATH */
    CD_ACC_LIMIT,                                                   /* the pitch accumulator's LIMIT (STEP tracks) */
    CD_ORG_SPEED, CD_ORG_RATE,                                      /* TIDE's SPEED, SWARM's RATE (organic.c) */
    CD_ARATE, CD_AGATE, CD_AOCT,                                    /* ARP's RATE, GATE, OCT (CK_SEQ) */
#if TESS_BUS_CD
    CD_BUS_C = 132, CD_BUS_D,                                       /* the project's MIX buses C, D (CK_BUS) */
#endif
#if TESS_LFO_SLOPE
    CD_LFO_RST = 134,                                               /* the track's LFO started again (CK_LRST); 132-133
                                                                     * BUS C, BUS D (claimed) */
#endif
#if TESSERA_MIDI_ONLY
    CD_JF_RUN = 135,                                                /* crow ii (CK_II): Just Friends' RUN, then W/ */
    CD_WS_CURVE, CD_WS_RAMP, CD_WS_FMI, CD_WS_FME, CD_WS_LPGT, CD_WS_LPGS,   /* synth's CURVE, RAMP, FM INDEX, FM ENV,
                                                                     * LPG TIME, LPG SYMMETRY (135..141) */
#endif
    CD_N
};

/* The device build (MELODEE_ACCESS 1: no help cards) leaves the destinations' sentences out of flash (5 KB), as pid.c
 * leaves its help texts out; the host builds (tests, docs/PARAMETERS.md) keep them */
#if defined(MELODEE_ACCESS) && MELODEE_ACCESS
#define CD_FULL_ON 1
#define CD_FULL(f)
#else
#define CD_FULL_ON 0
#define CD_FULL(f) , f
#endif
typedef struct {
    uint8_t code, kind;
    uint8_t md;                   /* CK_VOICE / CK_DEPTH: mod.c's MD_* it shares; else 0 */
    uint16_t pid;                 /* CK_BLOCK / CK_STEP / CK_GLOBAL: the parameter (pid.h); else PID_NONE */
    const char *name;             /* as a cord shows it: <= 7 characters */
#if !CD_FULL_ON
    const char *full;             /* for the help and the reference (host builds: tests, docs/PARAMETERS.md) */
#endif
} cord_dest_t;

const cord_dest_t *cord_dest(uint32_t code);        /* 0: no such destination (a gap, past the end) */

/* Source codes. FROZEN as the destinations. A source is a track's (its LFO, its latest note ..): one value per
 * track and block, so a cord crosses tracks (on its own track's voice destinations, ENV VEL KEY RAND: each voice its
 * own, as MOD's routes). Values Q15: bipolar -32768..32767 (LFO, KEY, RAND, S&H, SLEW, NOTE, DRIFT, SLOTH, OCHD), else 0..32767
 * (CV too) */
/* SECTION, PHRASE, PIECE (CS_SECTION ..): Tessera MIDI's, Cosmati's and the Daisy's (beside SCENES' XFADE) */
#define TESS_LF_SRC (TESS_MIDI_FX && TESS_LFORM)
enum {
    CS_OFF,
    CS_LFO, CS_ENV, CS_VEL, CS_KEY, CS_RAND, CS_MODW, CS_AT, CS_EXPR, CS_SH, CS_SLEW,   /* mod.c's MS_LFO .. MS_SLEW */
    CS_GATE,                      /* the track's generator: 1 while its note sounds (Tessera) */
    CS_NOTE,                      /* the generator's last note, as KEY (C4 = 0, an octave = 0.19) */
    CS_CV,                        /* the generator's CV (gen.c): Turing its register, Euclid and Morph a ramp, Markov the
                                   * degree, Grids the kick's chance, Bounce the ball's height, Awake A's value; 0..1 */
    CS_DRIFT,                     /* a slow wander of the track's own, a new point every 12 s or so */
    CS_TORPOR, CS_APATHY, CS_INERTIA,   /* the track's SLOTH (organic.c): chaos, ~17 min, ~1 min, ~3 min a turn */
    CS_OCHD1, CS_OCHD2, CS_OCHD3, CS_OCHD4, CS_OCHD5, CS_OCHD6, CS_OCHD7, CS_OCHD8,   /* its OCHD: 64 s .. 2.4 s */
    CS_ENERGY,                    /* the project's tide (ARC, energy.c), the same for every track: -1 sparse .. 1 full */
    CS_MACRO1, CS_MACRO2, CS_MACRO3, CS_MACRO4,   /* GLO > PERF's knobs, the project's: 0..1 */
    CS_BUSA, CS_BUSB,             /* the project's MIX buses as their cords make them, one block late: -1..1 */
    CS_EOC,                       /* the track's LFO cycle start (end of cycle) as a gate: 1 from a wrap of the LFO to an
                                   * eighth of the cycle, else 0; a TRIG / phase reset is not a wrap. Added after the
                                   * project's sources: a track's source all the same (CS_PROJECT) */
    CS_IN,                        /* whether the track is heard: 1 while it plays in the mix, 0 while MUTE, SOLO elsewhere
                                   * or Entries has it out, and the fade between (mix.c mix_to). A track's source */
#if TESS_MPE
    CS_SLIDE,                     /* (TESS_MPE: the plugin) each note's slide, 0..1: its own MPE CC74 or CLAP BRIGHTNESS; a
                                   * note not from MIDI the track's CC74. A track's source, a value per voice as VEL's */
#endif
#if TESS_BUS_CD
    CS_BUSC = 36, CS_BUSD,        /* (TESS_BUS_CD) the MIX buses C, D, as BUS A, B: the project's */
#endif
#if TESS_LFO_SLOPE
    CS_LFOQ = 38,                 /* (TESS_LFO_SLOPE) the track's LFO a quarter cycle on (90 degrees), -1..1 with its FADE */
    CS_LFO2X,                     /* .. at twice its rate, locked to it (a cycle starts with each of its), as CS_LFOQ.
                                   * Track sources; 36-37 BUS C, BUS D (claimed) */
#endif
#if TESSERA_MIDI_ONLY
    CS_CROW1 = 40, CS_CROW2,      /* (Tessera MIDI) crow's inputs 1, 2 (crow.c: FX > CROW IN), the project's: CV -5..5 V
                                   * as -1..1, GATE / CLOCK 0 / 1 */
#endif
#if TESS_MIDI_FX
    CS_XFADE = 42,                /* (Tessera MIDI; Cosmati, the Daisy) SCENES' XFADE, 0 (A) .. 1 (B), the project's
                                   * (scene.c); 40-41 CROW 1, 2 (Tessera MIDI's) */
#endif
#if TESS_LF_SRC
    CS_SECTION = 43,              /* (Tessera MIDI; Cosmati, the Daisy) where the piece is, the project's, 0..1 (cord.c cord_src): the CHAIN's
                                   * section (A 0, B 0.5, C 1; its FORM OFF or stopped: 0), */
    CS_PHRASE,                    /* .. a ramp over each phrase (the CHAIN's PHRASE, from PLAY), */
    CS_PIECE,                     /* .. the PIECE's time, start to LENGTH (FREE or stopped: 0) */
#endif
#if defined(CORE_TRACKS) && CORE_TRACKS > 4 && TESS_LF_SRC   /* (the genre tools: tessera.h TESS_GENRE) */
#define TESS_KICK_SRC 1
#else
#define TESS_KICK_SRC 0
#endif
#define TESS_HITS TESS_BREATH                           /* (HITS, a track's pump: the 8-track builds') */
#if TESS_SIDE
    CS_SIDE = 46,                 /* (TESS_SIDE: Cosmati, the Daisy) the audio input's level, the project's, 0..1: an envelope
                                   * follower (cord.c cord_side_feed: quick up, ~150 ms down) on the plugin's sidechain */
#endif
#if TESS_KICK_SRC
    CS_KICK = 47,                 /* (the genre tools: Tessera MIDI, Cosmati, the Daisy) the project's, 0..1: 1 on each ATLAS
                                   * kick (any track's, not muted), falling to 0 over an eighth note (cord.c): a pump; */
    CS_BUILD,                     /* .. BUILD's rise, 0 to 1 over the build (entries.c), 0 elsewhere */
#endif
#if TESS_HIT
    CS_HIT = 49,                  /* (TESS_HIT: Cosmati, the Daisy) a gate, 1 for a few ms on each hit in the audio input
                                   * (cord.c cord_side_feed: a fast follower jumping over a slow one), else 0 */
#endif
#if TESS_STAGES
    CS_STAGES = 50,               /* (Tessera MIDI, Cosmati, the Daisy) MODS > STAGES, the project's, 0..1: the stage playing
                                   * (cord.c stg_src); 49 claimed (SIDE TRIG) */
#endif
#if TESS_BREATH
    CS_BREATH = 51,               /* (the 8-track builds) MODS > BREATH, the project's, 0..1: an uneven breath (cord.c br_src) */
#endif
#if TESS_HITS
    CS_HITS = 52,                 /* (the 8-track builds) a track's, 0..1: 1 on each of its notes (not muted), falling to 0
                                   * over an eighth, as KICK: a pump from any track (cord.c cord_pump) */
    CS_BUSY = 53,                 /* (the 8-track builds) a track's, 0..1: how many of the last bar's sixteenths it played
                                   * (16: 1), eased bar to bar (tessera.c tessera_busy) */
#endif
    CS_N
};
#if TESS_HITS
#define CS_TRK_LATE(s) ((s) == CS_HITS || (s) == CS_BUSY)   /* (a track's sources numbered after the project's) */
#else
#define CS_TRK_LATE(s) 0
#endif
#if TESS_MPE && TESS_LFO_SLOPE
#define CS_PROJECT(s) ((s) >= CS_ENERGY && !CS_TRK_LATE(s) && (s) != CS_EOC && (s) != CS_IN && (s) != CS_SLIDE && (s) != CS_LFOQ && (s) != CS_LFO2X)
#elif TESS_LFO_SLOPE
#define CS_PROJECT(s) ((s) >= CS_ENERGY && !CS_TRK_LATE(s) && (s) != CS_EOC && (s) != CS_IN && (s) != CS_LFOQ && (s) != CS_LFO2X)
#elif TESS_MPE
#define CS_PROJECT(s) ((s) >= CS_ENERGY && !CS_TRK_LATE(s) && (s) != CS_EOC && (s) != CS_IN && (s) != CS_SLIDE)
#else
#define CS_PROJECT(s) ((s) >= CS_ENERGY && !CS_TRK_LATE(s) && (s) != CS_EOC && (s) != CS_IN)
#endif   /* the project's sources (no track), not a track's */

typedef struct {                  /* one cord, as saved (6 bytes: uni rides in src_trk's top two bits) */
    uint8_t src, src_trk;         /* CS_*, 0..3 */
    uint8_t dst, dst_trk;         /* CD_*, 0..3 */
    int8_t amount;                /* -100..100 %: at a full source, the destination's whole range (pitch: an octave) */
    int8_t offset;                /* -100..100 %: added whatever the source (CS_OFF: a fixed setting) */
    uint8_t uni;                  /* CU_*: how the source is read */
} cord_t;
/* a cord's uni: CU_BI the source as it is (+-), CU_UNI a bipolar source folded to 0..1 (+: one way from the knob),
 * CU_GATE the source as a gate: all (1) while it is over the threshold OFFSET (-100..100 % of its range), else 0 (the
 * OFFSET then moves nothing), CU_HOLD the source as it is (as BI), sampled once a bar of the destination's track and
 * held to the next (cord_hold_bar; saved as BI, the project's part TSP_MHOLD marks it: older firmware plays it live) */
enum { CU_BI, CU_UNI, CU_GATE, CU_HOLD };

/* MIX buses (CK_BUS, CS_BUSA): each bus's MODE, how its cords combine: SUM (clamped to -1..1), MAX, MIN, DIFF (|a - b|
 * of its first two cords); and LAG, a slew on the result, the time a whole 0..1 move takes (OFF none) */
enum { CB_SUM, CB_MAX, CB_MIN, CB_DIFF, CB_MODES };
#define CB_LAGS 12u               /* LAG: OFF, 10 ms .. 20 s (pid.c TX_N_BUSLAG; saved: append only) */
/* setting k: 0 BUS A MODE, 1 its LAG, 2 BUS B MODE, 3 its LAG (TX_BUSA_MODE ..), 4..7 BUS C's, D's (TX_BUSC_MODE ..);
 * set: clamped to its range */
uint32_t cord_bus_get(uint32_t k);
void cord_bus_set(uint32_t k, int32_t v);
int32_t cord_bus_now(uint32_t b);                   /* bus b's value now (Q15), as the source BUS A .. D reads it */
/* MOD DEPTH (G9, TX_MOD_DEPTH): 0..100 %, 100 the off position (every mod as set). It scales the moving part of every
 * mod with a source (AMOUNT x source; never an OFFSET; not CLOCK's, a division) where it lands: a mod of mods and a mod into a bus are scaled
 * once, by the mod they turn or read them; a fixed mod's mods of mods by it here. Its own mods (CD_MOD_DEPTH) add to
 * it, unscaled. The project's (cord_reset: 100) */
uint32_t cord_mdepth_get(void);
int cord_play_shut(uint32_t tr);                    /* PLAY (G8): track tr's notes shut by its mods now (voice.c) */
uint32_t cord_vel(uint32_t tr, uint32_t vel);       /* VELO: a note-on's velocity on track tr as its mods move it (voice.c) */
void cord_mdepth_set(int32_t v);

const char *cord_src_name(uint32_t code);           /* <= 7 characters; 0: no such source */
int cord_set(uint32_t i, const cord_t *c);          /* i < CORD_LIVE; out of range: refused (0), nothing changed */
/* CC OUT: cord i's CC number (0..119; 1, the mod wheel, until set), and setting it (cord_reset: all 1 again) */
uint32_t cord_cc_num(uint32_t i);
void cord_cc_set(uint32_t i, uint32_t n);
const cord_t *cord_get(uint32_t i);
void cord_hold_bar(uint32_t tr);                    /* seq.c: track tr's bar begins (its HOLD mods sample) */
uint32_t cord_hold_mask(void);                      /* bit i: cord i is HOLD (the project's part TSP_MHOLD) */
void cord_hold_load(uint32_t m);                    /* .. and back, after cord_unpack */
/* a HOLD mod's clock (G2): 0 its destination track's bar (cord_hold_bar), 1..4 each note of track 1..4 (cord_hold_note,
 * from tessera.c tessera_hold_hit); kept only while the mod is HOLD. Saved: the project's part TSP_MHCLK, CORD_LIVE
 * nibbles (older firmware: by the bar) */
#define CORD_MAMT 16u              /* the mods a mod of mods can reach (M1 AMT .. M16 AMT): mods 1..16, whatever CORD_LIVE */
#define CORD_HCLK_BYTES 8u         /* (mods 1..16's, the part's fixed length; 17..32's: TSP_MX32) */
uint32_t cord_hold_clk(uint32_t i);
void cord_hold_clk_set(uint32_t i, uint32_t v);
int cord_hold_clk_pack(uint8_t *out);               /* 0: every one by the bar (nothing to save) */
void cord_hold_clk_load(const uint8_t *in);         /* after cord_hold_load; a nibble past 4: by the bar */
int cord_hold_clk_pack_at(uint8_t *out, uint32_t first);   /* .. the 16 mods from first (0, or 16 in an 8-track build) */
void cord_hold_clk_load_at(const uint8_t *in, uint32_t first);
/* SCALE (G7): a mod onto M1 AMT .. M16 AMT that multiplies that mod's move by its own, 0..1 (AMOUNT +: the source
 * opens it; -: closes it) in place of adding to it. Bit i: cord i (only one onto an M AMT; the project's part
 * TSP_MVCA: older firmware adds) */
uint32_t cord_vca_mask(void);
void cord_vca_load(uint32_t m);                     /* after cord_unpack, as cord_hold_load; and MODS' KNOB 3 */
void cord_clear(void);                              /* every cord off */
int32_t cord_move(uint32_t i);                      /* cord i's move as its M AMT cords make it now: -100..100 % */
uint32_t cord_count(void);                          /* cords doing something (a destination and an amount or offset) */
uint32_t cord_adopt(void);
void cord_tick(void);                               /* an audio block (mix.c mix_block): DRIFT's clock, SLOTH, OCHD */
void cord_defaults(void);                           /* a new project's mods (project.c): the default patch */
void cord_fx_bus(int16_t *g);                       /* fx.c fx_bus_start: the send effects' settings as moved now */
void cord_sound_load(uint32_t tr);                  /* a sound loads on track tr (ui.c load_begin) */                          /* MOD's routes into cords (main loop): the routes left, no room */

#endif
