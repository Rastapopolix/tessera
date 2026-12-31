/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* MELODEE core types: tracks, voices, engines, parameters.
 * Four tracks, each a synth part: its own engine, preset, parameters, voices and 64-step
 * pattern. The parts share one budget of VBUDGET units of sounding voices (voice.c). Drums are the DRUM
 * engine (synthesized 808 on the General MIDI map) on any part.
 * Sections: sizes, parameters, voices and engines, tracks and the song, system. */
#include <stdint.h>
#include "tuning.h"
#include "audio_profile.h"
#include "tess_profile.h"           /* the target's facts: screen, controls, tier */

/* ------------------------------------------------------------ sizes --- */
#define NVOICE 16                /* voice slots per part (FM6 plays Dexed's 16) */
#define NPOLY 8                  /* the voices of an engine without its own cap (its per-voice state: engines.c eng_state) */
#ifndef CORE_TRACKS
#define CORE_TRACKS 4            /* tracks in the build: the FM-1's 4, or 8 (the plugin's lifted limits, Andamento) */
#endif
_Static_assert(CORE_TRACKS == 4 || CORE_TRACKS == 8, "CORE_TRACKS: 4 or 8");
#define NPART CORE_TRACKS        /* synth parts: tracks 1..CORE_TRACKS */
#ifndef MELODEE_RAM_AUDIO
#define MELODEE_RAM_AUDIO 0       /* resident audio profile: full audio graph executes in SRAM */
#endif
#ifndef VBUDGET
#define VBUDGET (MELODEE_RAM_AUDIO ? 18u : 16u) /* shared weighted voices; RAM profile uses 18 with CPU1 online
                                                 * at 360 MHz (voice.c voice_budget: scaled with a kept 320) */
#endif
#ifndef MELODEE_ADMISSION
#define MELODEE_ADMISSION 0 /* enable only with a calibrated performance contract */
#endif
#define VOICE_BUDGET_DEFAULT (MELODEE_ADMISSION ? 16u : VBUDGET)
#ifndef MELODEE_VOICE_BUDGET
#define MELODEE_VOICE_BUDGET 1    /* the shared budget (voice.c); 0: the plugin's, no shared pool, each track up to its
                                   * engine's own cap (SYSTEM's BUDGET hidden) */
#endif
#ifndef MELODEE_AUDIO_BENCH
#define MELODEE_AUDIO_BENCH 0 /* laboratory fixed-voice admission bypass; never a release default */
#endif
#define NTRK NPART               /* tracks (the formats and the protocol count these): every track is a part */
#if CORE_TRACKS > 4
#define UI_NT 4u                 /* the panel's tracks: four at a time (MIXER, mutes, solo, GLO's levels), */
#define UI_BASE (song.sel & 4u)  /* the bank of the selected track: 1..4 or 5..8 (SELECT past T4 moves it) */
#define UI_BANK(k) ((k) & 4u)    /* track k's bank (MATRIX: the picked cell's row and column, each its own) */
#else
#define UI_NT NTRK
#define UI_BASE 0u
#define UI_BANK(k) 0u
#endif
/* The dub moves (Tessadub in Cosmati, step 2): an 8-track build's (the plugin, Andamento), RAM only, nothing saved.
 * DROP (entries.c dub_drop_press) takes out every track but the anchors on the next bar and brings them back on the
 * one; THROW (dub_throw, while held) sends the selected track to the echo bus in full (fx.c fx_send_gain, mix.c), and
 * with dub_throw_fb also lifts the echo's REPEAT (fx_slot_prepare), clamped short of running away */
#ifndef TESS_DUB
#if CORE_TRACKS > 4
#define TESS_DUB 1
#else
#define TESS_DUB 0
#endif
#endif
/* FLOURISH (Tessadub in Cosmati, step 5; an 8-track build's, as the dub moves): each track's phrase-end move, its settings
 * the record's TSP_FLOUR (tessera.fl_*), played by seq_sub.c fl_step on a flourish bar's last steps. What the step now
 * does, set there and read where the notes go: fl_shut (voice.c trk_note_on: no sound, the generator moves on),
 * fl_hits (seq_sub.c: its hits, a roll), fl_semi (an octave: tessera.c tess_trn, seq.c's KEY), fl_throw / fl_throw_fb
 * (fx.c: as THROW) */
#ifndef TESS_FLOURISH
#define TESS_FLOURISH TESS_DUB
#endif
#if TESS_FLOURISH
static uint8_t fl_shut, fl_throw, fl_throw_fb;  /* (bit per track) */
static uint8_t fl_hits[NTRK];                   /* 0: as the step would */
static int8_t fl_semi[NTRK];
#define DUB_FL_THROW fl_throw
#define DUB_FL_FB fl_throw_fb
#else
#define DUB_FL_THROW 0u
#define DUB_FL_FB 0u
#endif
/* LANE and RANGE (GEN sheet; an 8-track build's): a generator track's notes fitted where they go, tessera.c tess_fit.
 * LANE: on a DRUM track every hit on one lane; RANGE: the notes folded by octaves into 1..3 octaves from the
 * generator's home note. Saved in the record's TSP_GFIT */
#ifndef TESS_GEN_FIT
#define TESS_GEN_FIT TESS_FLOURISH
#endif
/* KIT FROM (user samples step 4; an 8-track build's, Cosmati and the Daisy): a DRUM track's hits play another DRUM
 * track's kit (voice.c trk_note_on: the voices, pads, chokes and sound of that track), so several generators share one
 * kit. Saved in the record's TSP_KFROM; the FM-1 and older firmware play the track's own kit */
#ifndef TESS_KIT_FROM
#define TESS_KIT_FROM (TESS_FLOURISH && !TESSERA_MIDI_ONLY)
#endif
/* SIDE (an 8-track build's with an audio input: Cosmati's sidechain, the Daisy's line in): a MODS source, the project's,
 * following the input's level (cord.c cord_side_feed, fed by tess_core_side): 0..1, quick up, ~150 ms down. Its cord code
 * (CS_SIDE 46) is new: the FM-1 and older firmware drop such a cord */
#ifndef TESS_SIDE
#define TESS_SIDE ((CORE_TRACKS > 4 || TESS_TARGET == TESS_T_DAISY) && !TESSERA_MIDI_ONLY && TESS_MIDI_FX && TESS_LFORM)   /* (with PIECE: ui_cords.c) */
#endif
/* HIT (the same builds): a MODS source, a short gate on each hit in the audio input (cord.c cord_side_feed's onset
 * detector): onto a track's CLOCK, a contact mic or a drum loop steps the track. Its cord code (CS_HIT 49) is new */
#ifndef TESS_HIT
#define TESS_HIT TESS_SIDE
#endif
/* INPUT (the same builds as SIDE): FX > INPUT puts the audio input into a track, before its FX: heard through the
 * track's inserts, LEVEL, PAN, sends and mutes (cord.c cord_in_*, mix.c mix_part). Saved in TSP_INPUT (88) */
#ifndef TESS_INPUT
#define TESS_INPUT TESS_SIDE
#endif
/* CHORD MOVE BY NOTES (an 8-track build's): each of the chord's four notes moved by its own offset on the strikes MOVE
 * WHEN picks (tessera.c tess_chord_move), in semitones or scale degrees; saved in the record's TSP_CHOFS */
#ifndef TESS_CH_CARDS
#define TESS_CH_CARDS TESSERA_MIDI_ONLY   /* the CHORDS page: CHORD USER edited a chord at a time (Cosmati: GEN's cards) */
#endif
#ifndef TESS_CH_NOTES
#define TESS_CH_NOTES TESS_GEN_FIT
#endif
/* the chords' extras (Tessera MIDI's B3, Cosmati's and the Daisy's too): six-note chords, the shapes after 5THS
 * (9TH..6/9) and USER, the palette (chord.c), DROP2 / DROP3; and in the 8-track builds (their STEPS page) STEPS' chord
 * type and inversion a step (TESS_CH_SQ: tessera.ch_sq, TSP_CHSQI) */
#ifndef TESS_CHORD6
#define TESS_CHORD6 TESS_MIDI_FX
#endif
#ifndef TESS_CH_SQ
#define TESS_CH_SQ (TESS_CHORD6 && TESS_CH_NOTES)
#endif
/* the arp's extras (Tessera MIDI's B3b, Cosmati's and the Daisy's too: arp_tm.c): RATE's FAST rates in Hz, ARP+ (OCT
 * MODE, RESTART, FROM another track, LEN), ARP SEQ (the arp steps), SHUF CONV DIVG THUMB PINKY, OCT up to 8. TSP_ARP.
 * (Their pages are Tessera's own settings: TESS_MIDI_FX's page_tx) */
#ifndef TESS_ARP_X
#define TESS_ARP_X TESS_MIDI_FX
#endif
/* the drum lanes (Tessera MIDI's B4, Cosmati's and the Daisy's too: drum_lanes.c): a drum track's lanes each with its
 * own LEN, DIV, EUCL, ROT, CHANCE, RATCH, COND (SEQ > LANE, LANE+). TSP_DLANE. NOTE, CH, NUDGE and the extra pads
 * X1..X4 (TSP_DXTRA) are MIDI OUT's, Tessera MIDI's only */
#ifndef TESS_DLANES
#define TESS_DLANES TESS_MIDI_FX
#endif
/* the tracks' names, the user's (Tessera MIDI's ALL screen and HOME, Cosmati's TRACKS, the Daisy's core): 8 characters a
 * track, the NAME screen's set, the project's (tessera.tname, TSP_TNAME). The FM-1 Synth build has none: it skips the
 * part */
#ifndef TESS_TNAMES
#define TESS_TNAMES (CORE_TRACKS > 4 || MELODEE_EXT)
#endif
#define TESS_TNAME_LEN 8u
/* Tessera MIDI's long-form extras in every 8-track build (Cosmati's and the Daisy's too, Theo 2026-12-09): SCENES
 * FOLLOW (scene.c), the SECTION / PHRASE / PIECE mod sources (cord.c), roll the form on PIECE (planner.c), a dub FORM
 * on CHAIN (ui_popup.c). ENTRIES FADE CC and PIECE END NEXT stay Tessera MIDI's: Cosmati's own sound fades by its
 * level, and a DAW owns the song */
#ifndef TESS_LFORM
#define TESS_LFORM (CORE_TRACKS > 4 || MELODEE_EXT)
#endif
/* Tessera MIDI's OXI One extras in Cosmati and the Daisy too (MELODEE_EXT, Theo 2026-12-09): TIMING SHAPE
 * SWELL / FADE (seq_sub.c), a step's PRE / !PRE and RANDOM note (seq.c, TSP_STEPX), SEQ > TEMPO > GROOVE, KEY TRNS
 * (midi_control.c) and ROLL. Tessera MIDI plays GROOVE, KEY TRNS and ROLL on its MIDI OUT (midi_out.c); Cosmati and the
 * Daisy in the sequencer, so their own voices and an EXT track's MIDI both follow (seq_sub.c oxi_*). PATTERNS' CHANGE
 * ON stays Tessera MIDI's (a device setting) */
#ifndef TESS_OXI
#define TESS_OXI (TESSERA_MIDI_ONLY || MELODEE_EXT)
#endif
#if TESS_DUB
static uint8_t dub_throw;                /* the tracks thrown now (bit per track) */
static uint8_t dub_throw_fb;             /* and the echo's REPEAT lifted with them */
#define DUB_THROW_FB 120                 /* REPEAT while lifted: 120 x 220 / 32768, a 0.81 feedback (127: 0.85) */
#endif
#define NSTEP 64
#define NPAT 8u
#ifndef HALF_FRAMES                /* (Tessera MIDI's build may halve it: TESSERA_MIDI_HALF=64, BUILDING.md) */
#define HALF_FRAMES 128          /* I2S half buffer: 2.9 ms at 44.1 kHz (a key waits 0..1 half, then plays 1 half later) */
#endif
/* SLICE retired. Keep its stored engine number reserved. */
#ifdef MELODEE_SLICE
#undef MELODEE_SLICE
#endif
#define MELODEE_SLICE 0
#ifndef MELODEE_LEGACY_EXTRAS
#define MELODEE_LEGACY_EXTRAS 0 /* reference tests only: retired TRIO, WHEEL and PHYS; VOICE and NOISE (retired
                                 * 2026-10-10: the flash for the redesign; PHASE with the CZ-1, 2026-10-22) */
#endif
/* Tessera (phase 4, tessera-notes/docs/design/phase4/PLAN.md): an engine left out of the build (0) is never offered; its stored ID
 * stays reserved and a project's track of it loads SID's INIT (project.c). Its code goes where nothing reaches it */
/* CZ-1 and PROPHET: retired as engines 2026-10-22 (their IDs stay reserved), their stores and tones with the own
 * project format. The Prophet's engine came back as ORACLE (2026-10-29, ID 19): its own sounds, no factory bank */
#ifndef TESSERA_MIDI_ONLY
#define TESSERA_MIDI_ONLY 0      /* Tessera MIDI (tools/build.py): no sound; the sequencer, generators and MIDI only */
#endif
#ifndef TESS_BIG_SCREEN
#define TESS_BIG_SCREEN 0        /* the screen mirror (screen_mirror.c; melodee.c turns it on for Tessera MIDI) */
#endif
/* Tessera MIDI's per-note tables go in the pool: its static RAM is nearly full, and without voices and FX most of
 * the pool is free. Zeroed at boot like .bss (main.c), so only for tables that start at 0 */
#if TESSERA_MIDI_ONLY
#define TM_POOL __attribute__((section(".pool")))
#else
#define TM_POOL
#endif
/* the version as the screen shows it (the splash, ABOUT): Tessera MIDI's marked, so a screenshot or a report says which
 * firmware; MELODEE_VERSION itself (the editor's and the console's, the installer's) stays the plain number */
#if TESSERA_MIDI_ONLY
#define TESS_VERSION_SHOWN MELODEE_VERSION " MIDI"
#else
#define TESS_VERSION_SHOWN MELODEE_VERSION
#endif
/* the edition's word under TESSERA (the splash, ABOUT): the FM-1's two builds, Tessera Synth and Tessera MIDI (Theo
 * 2026-12-03, from 3.8); none in the 8-track builds (Cosmati, Andamento: their own names) */
#if TESSERA_MIDI_ONLY
#define TESS_EDITION "MIDI"
#elif CORE_TRACKS == 4
#define TESS_EDITION "SYNTH"
#endif
#ifndef MELODEE_ORACLE
#define MELODEE_ORACLE 1         /* ORACLE (eng_oracle.c): two oscillators, Poly-Mod, a 4-pole ladder (after the Prophet-5) */
#endif
#ifndef MELODEE_FM6
#define MELODEE_FM6 1
#endif
#ifndef MELODEE_SID
#define MELODEE_SID 0            /* SID as a melodic engine (eng_sid.c). Out of the FM-1 since 2026-10-21 (its tracks load FM6's
                                  * INIT there); back 2026-11-21 for the plugin and the Daisy (core_defs.txt, Makefile) */
#endif
#ifndef MELODEE_SID_KIT
#define MELODEE_SID_KIT 0        /* DRUM's SID KIT and SID DIGI (drum_sid.c, on eng_sid.c's chip); not on the FM-1 for flash
                                  * (a stored KIT SID loads clamped there: the 909); on in the plugin and the Daisy */
#endif
/* DRUM's KIT USER (user drum samples, tessera-notes docs/design/SAMPLES.md): 8 pads on the 8 lanes, each a sample a
 * front end hands the core (tess_core_pad), EMPTY playing the 808's lane. Cosmati and Andamento (an 8-track build
 * with the SID kit before it in KIT's list); the FM-1 plays such a track's KIT as 909 (its range ends there) */
#ifndef TESS_KIT_USER
#if CORE_TRACKS > 4 && MELODEE_SID_KIT
#define TESS_KIT_USER 1
#else
#define TESS_KIT_USER 0
#endif
#endif
#ifndef MELODEE_TRIO
#define MELODEE_TRIO 1           /* TRIO (eng_trio.c), back 2026-10-17 */
#endif
#ifndef MELODEE_PHYS
#define MELODEE_PHYS 1           /* PHYS (eng_phys.c), back 2026-10-18 after TRIO; out of device builds 2026-10-21 (build.py) */
#endif
#ifndef MELODEE_ACCESS
#define MELODEE_ACCESS 0         /* 1 (the device build, tools/build.py): the screen reader, no help cards (pid.h) */
#endif
/* (the UI has one look, Mono (ui_mono.c); the detailed look's last state is the branch detailed-look) */
#ifndef MELODEE_PLAITS
#define MELODEE_PLAITS 0         /* MACRO (eng_macro.c): Plaits' synthesis, C++ (macro_glue.cc, third_party/mi); never on the
                                  * FM-1, on in the plugin and the Daisy (Andamento CORE_MIGRATION step 5) */
#endif
#ifndef MELODEE_SMF
#define MELODEE_SMF 0            /* a Standard MIDI File writer (smf.c, tess_core_smf): never on the FM-1 (no files there);
                                  * on in the Daisy build for Andamento. The plugin includes smf.c itself (midifile.cpp) */
#endif
#ifndef MELODEE_EXT
#define MELODEE_EXT 0            /* EXT (engines.c ENG_EXT): a track that makes no sound and only sends its notes (MIDI OUT),
                                  * to play a DAW's or a synth's instrument. Plugin and Daisy builds; never on the FM-1 */
#endif
#ifndef MELODEE_PHASE
#define MELODEE_PHASE 0          /* PHASE (eng_phase.c): the CZ-1's phase distortion, on the CZ-1's ID (15). Out of the FM-1
                                  * since 2026-10-22 (its tracks load FM6's INIT there); back 2026-11-21 for the plugin and
                                  * the Daisy (core_defs.txt, Makefile) */
#endif
#ifndef MELODEE_VSTAGE
#define MELODEE_VSTAGE 0         /* Andamento's shared voice stage (vstage.c: FILTER, DRIVE, AMP after every engine, a set a
                                  * track): the Daisy only (platform/daisy/Makefile); off, every voice renders as always */
#endif
#define ENG_BUILT(e) ((e) == 3u ? MELODEE_SID : (e) == 9u ? PHYS_ON : (e) == 12u ? MELODEE_FM6 : (e) == 15u ? MELODEE_PHASE : (e) == 19u ? MELODEE_ORACLE : \
                      (e) == 21u ? MELODEE_PLAITS : (e) == 22u ? MELODEE_EXT : 1)   /* SID PHYS FM6 PHASE ORACLE MACRO (PHYS: left out, not retired,
                                                   * since 2026-10-21: its tracks load FM's first voice) */
#define TRIO_ON (MELODEE_TRIO || MELODEE_LEGACY_EXTRAS)
#define PHYS_ON (MELODEE_PHYS || MELODEE_LEGACY_EXTRAS)
#define ENGI_SID 3u
#define ENGI_FALLBACK 12u        /* a retired engine's place (eng_rank, project.c): FM6 */
#if !MELODEE_FM6
#error "MELODEE_FM6: FM6 is the place of an engine left out"
#endif
#define ENGI_PHASE 15u   /* PHASE (MELODEE_PHASE): the CZ-1's place; the native CZ-1 tones and their store stay retired */
#define ENGI_CZ ENGI_PHASE /* (the retired native CZ-1 pool: native_* refuse it) */
#define ENGI_ORACLE 19u  /* ORACLE (the Prophet's ID until 2026-10-22); 16..18 reserved: historical preset namespaces */
#define USER_GENERAL 16u
#define USER_NATIVE_P5 20u
#define NENGINES (22 + MELODEE_EXT)   /* 13 SLICE and 14 OBXF reserved; 15 native CZ-1; 20 reserved (USER_NATIVE_P5's
                                   * namespace in the browser); 21 MACRO (Tessera); 22 EXT (MELODEE_EXT builds only) */
#define ENGI_EXT 22u
#define USER_NATIVE_FM 17u
#define USER_NATIVE_CZ 18u
#define USER_NONE 256u
#define ENGI_ANALOG 0u           /* retired in 1.2: never selectable (eng_ok), its stored sounds play silent */
#define ENGI_DIGITAL 1u          /* retired: never selectable (eng_ok), its stored sounds play silent */
#define NENG_SHOWN (NENGINES - 10u - !MELODEE_ORACLE - !MELODEE_SLICE - (MELODEE_LEGACY_EXTRAS ? 1u : 6u - MELODEE_TRIO - MELODEE_PHYS) - !MELODEE_SID - !MELODEE_FM6 - \
                    !MELODEE_PLAITS + MELODEE_PHASE)   /* the engines one can pick: PRESETS, the EDIT
                                                * layer, the editor, in the display order of engines.c ENGINE_ORDER; EXT counted in NENGINES */
#define ENGI_SLICE 13u           /* reserved without MELODEE_SLICE: never selectable (eng_ok) */
#ifdef SMP_USER_SLOTS
#undef SMP_USER_SLOTS
#endif
#define SMP_USER_SLOTS 0u        /* sample material and its upload slots are retired */
#define UP_SLOTS 64u             /* user presets (upreset.c) */
#define NELEM(a) (sizeof(a) / sizeof((a)[0]))

/* ------------------------------------------------------- parameters --- */
enum {
    F_INT, F_PCT, F_BIPCT, F_TIME, F_LFOHZ, F_CUTOFF, F_DB, F_SEMI, F_ENUM, F_BPM, F_NOTE,
    F_ONOFF, F_OCT, F_STEPS,
    F_OFS, F_FMNOTE, F_FMFRQ,   /* FM6's pages: 0 at the middle of the range, the DX7 break point, an operator's frequency */
    F_ECHOMS                    /* ECHO's TIME: its delay in ms (fx.c fx_time: 110 + 31 x the value, at FS/4) */
};

typedef struct {
    const char *label;
    uint8_t fmt;
    int16_t min, max, def;
    const char *const *names;   /* F_ENUM */
    const char *unit;           /* F_INT / F_ENUM optional unit */
} param_desc_t;

enum {                          /* per-track parameters */
    P_LEVEL,
    P_ATK, P_DEC, P_SUS, P_REL,
    P_ED_FLT, P_ED_PIT, P_ED_SHP, P_RECQ,     /* P_RECQ: reserved field now used by end-of-recording QNT */
    P_LRATE, P_LWAVE, P_LPHASE, P_LFADE,
    P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP,
    P_AMODE, P_ARATE, P_AOCT, P_AGATE,
    P_ASWING, P_APROB, P_AHOLD, P_AORDER,
    P_ROOT, P_SCALE, P_QUANT, P_TRANS,
    P_SLEN, P_SDIV, P_SSWING, P_SGATE,
    P_RESERVED33, P_RESERVED34, P_RESERVED35, P_RESERVED36,
    P_VOICE, P_GLIDE, P_PAN, P_MUTE,
    P_GLMODE, P_PRIO, P_ALLOC, P_DETUNE,
    P_RESERVED45, P_RESERVED46, P_RESERVED47, P_RESERVED48,      /* retired effect format padding */
    P_M1SRC, P_M1DST, P_M1AMT,                 /* modulation matrix (mod.c): 4 slots of SRC, DST, AMT; */
    P_M2SRC, P_M2DST, P_M2AMT,                 /* new common parameters go just before P_E0 (user presets */
    P_M3SRC, P_M3DST, P_M3AMT,                 /* and projects map by count) */
    P_M4SRC, P_M4DST, P_M4AMT,
    P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL, P_FM1_LEVEL,
    P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL, P_FM2_LEVEL,
    P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, P_FM3_REL, P_FM3_LEVEL,
    P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL, P_FM4_LEVEL,
    P_CHRD, P_VOIC,                            /* chord keys (chord.c): one key plays a chord; its voicing */
    P_MPCDEG,                                  /* QNT MPC: the scale degree MPC pad H02 plays, 1 = the root */
    P_LN0, P_LN1, P_LN2, P_LN3, P_LN4, P_LN5, P_LN6, P_LN7, /* DRUM lane levels, 127 = original gain */
    P_LSYNC, P_LTRIG, P_LPOL, P_SPRD, /* Felucca 1.4 common LFO controls and stereo spread */
    P_FXTYPE, P_FXMIX, P_FXRATE, P_FXCHAR, /* new FX; legacy effect IDs remain inert */
    P_FX2TYPE, P_FX2MIX, P_FX2RATE, P_FX2CHAR,
    P_FX3TYPE, P_FX3MIX, P_FX3RATE, P_FX3CHAR,
    P_FXSEND, /* post-fader chain send, or send to slot 1 in separate mode */
    P_FXSEND2, P_FXSEND3,
    P_E0, P_E1, P_E2, P_E3, P_E4, P_E5, P_E6, P_E7,
    P_COUNT
};
/* SLOPE (TESS_LFO_SLOPE: the plugin, the Daisy): the track LFO as a function generator, after Mutable Instruments'
 * Tides and Mannequins' Just Friends. WAVE 5..7 (LW_SLOPE ..) a rise and a fall, straight, EXP or LOG, PHS read as
 * their SKEW (where the top is: 0 straight up and a long fall, 64 a triangle, 127 a long rise); TRIG 2 ONCE starts it
 * with each phrase as NOTE, runs one cycle and holds at its end (an AD envelope). No new parameter ID: values of
 * WAVE and TRIG; the FM-1 loads WAVE 5..7 as TRI and ONCE as NOTE (project.c). LFO_PH0: the phase a cycle starts
 * from (a slope from 0, its PHS being the SKEW); LFO_FREE: TRIG FREE (NOTE and ONCE start it again) */
#ifndef TESS_LFO_SLOPE
#define TESS_LFO_SLOPE 0
#endif
#define LW_SLOPE 5u
#define LT_ONCE 2u
#if TESS_LFO_SLOPE
#define LFO_SLOPE(t) ((uint32_t)(t)->p[P_LWAVE] >= LW_SLOPE)
#define LFO_PH0(t) (LFO_SLOPE(t) ? 0u : (uint32_t)(t)->p[P_LPHASE] << 25)
#define LFO_FREE(t) ((t)->p[P_LTRIG] == 1)
#else
#define LFO_PH0(t) ((uint32_t)(t)->p[P_LPHASE] << 25)
#define LFO_FREE(t) ((t)->p[P_LTRIG] != 0)
#endif
#define FX_SLOTS 3u
#define FX_PARAMS 4u
#ifndef MELODEE_ECHO_SYNC
#define MELODEE_ECHO_SYNC 1       /* FX type SYNC ECHO: ECHO on note values at the tempo playing (fx.c) */
#endif
#ifndef TESS_SPRING               /* FX type SPRING (13, after SYNC ECHO): a dub spring tank (fx.c fx_reverb's spring
                                   * branch), Cosmati's and Andamento's 8-track builds; the FM-1 and older firmware play
                                   * SYNC ECHO's clamp (DRIVE without it) in its place */
#define TESS_SPRING (CORE_TRACKS > 4 && !TESSERA_MIDI_ONLY && MELODEE_ECHO_SYNC)
#endif
#ifndef TESS_PECHO                /* FX types PITCH ECHO (14) and REVERSE (15), after SPRING: ECHO with each repeat a
                                   * pitch away, or played backwards (fx.c fx_pecho); the same builds as SPRING. Older
                                   * firmware and the FM-1 play the clamp (SPRING, SYNC ECHO) in their place */
#define TESS_PECHO TESS_SPRING
#endif
#ifndef TESS_RCRUSH               /* FX types RING (16) and CRUSH (17), after REVERSE: a ring modulator, a bit and rate
                                   * crusher (fx.c fx_rcrush); the same builds as SPRING. Older firmware and the FM-1
                                   * play the clamp (REVERSE, SYNC ECHO) in their place */
#define TESS_RCRUSH TESS_SPRING
#endif
#ifndef TESS_SPLASH               /* FX type SPLASH (18, after CRUSH): Soft Wax's spring, two tanks feeding each other and
                                   * a driven input (fx.c fx_splash); the same builds as SPRING. Older firmware and the
                                   * FM-1 play the clamp (CRUSH, SYNC ECHO) in its place */
#define TESS_SPLASH TESS_RCRUSH
#endif
#ifndef MELODEE_ECHO_RING
#define MELODEE_ECHO_RING 4096u   /* SYNC ECHO's ring at the echo's rate (fx.c FX_TDEC: FS/4 on the FM-1, FS/2 in the
                                   * 8-track builds), a power of two: 4096 (the FM-1's ECHO, 371 ms; longer note values
                                   * fold to the longest that fits), 65536 in the plugin (~3 s at FS/2) */
#endif
_Static_assert((MELODEE_ECHO_RING & (MELODEE_ECHO_RING - 1u)) == 0 && MELODEE_ECHO_RING >= 4096u, "MELODEE_ECHO_RING");
/* ECHO's TIME past the FM-1's 367 ms (an 8-track build with the long ring, at FS/2: the plugin): 0..127 as on the FM-1
 * (110 + 31 v quarter-rate samples, 10..367 ms), 128..255 on in 20 ms steps to 2.9 s (fx.c ECHO in SYNC ECHO's ring).
 * The FM-1 clamps a longer TIME to 127 */
#ifndef TESS_ECHO_LONG
#define TESS_ECHO_LONG (CORE_TRACKS > 4 && MELODEE_ECHO_RING >= 65536u)
#endif
#if TESS_ECHO_LONG
#define ECHO_TIME_MAX 255
#define ECHO_LONG_MAX(d, type) do { if ((type) == 6u || (TESS_PECHO && (type) >= 14u && (type) <= 15u)) (d).max = ECHO_TIME_MAX; } while (0)   /* (params.c:
                                                                                                     * TIME's range) */
static inline uint32_t echo_q(uint32_t v) { return v <= 127u ? 110u + 31u * v : 4047u + (v - 127u) * 218u; }   /* (FS/4) */
#else
#define ECHO_TIME_MAX 127
#define ECHO_LONG_MAX(d, type) ((void)0)
#define echo_q(v) (110u + 31u * (uint32_t)(v))
#endif
#define FX_CHAIN_COUNT (NPART+1u)
#define FX_STATE_COUNT (FX_CHAIN_COUNT*FX_SLOTS)
static int param_fx(uint32_t id) { return id>=P_FXTYPE && id<=P_FX3CHAR; }
static int param_fx_send(uint32_t id) { return id>=P_FXSEND && id<=P_FXSEND3; }


enum {                          /* global parameters */
    G_BPM, G_SWING, G_CLOCK, G_TUNE,
    G_PPQN, G_RESERVED5, G_RESERVED6, G_RESERVED7,   /* G_PPQN (was reserved, 0 in older projects = 24): MIDI clock
                                                      * pulses a beat, in and CLOCK OUT (midi_clock.c); the device's */
    G_RESERVED8, G_RESERVED9, G_RESERVED10, G_RESERVED11,
    G_MIDI, G_DRUMCH, G_ROUTE, G_INFO, /* G_ROUTE: MIDI IN, 0 CH1-4 (channels 1..4 -> parts 1..4), 1 SEL, 2 CH5-8, 3 CH9-12, 4 CH13-16 (seq.c);
                                        * G_DRUMCH (was G_SYNC, unused): a device setting (settings_drumch) */
    G_SLOT, G_BOOT, G_LOAD, G_SAVE,   /* G_BOOT (was G_NAME, unused): a device setting (settings_boot), not song.g */
    G_ENGSEL, G_A4,            /* the editor switches the engine with a SET of G_ENGSEL; G_A4 reuses the unused
                                 * G_ENGGO id, reads tuning_a4 instead of song.g (ids/count stay fixed) */
    G_CLRSEQ, G_INITSND,
    G_RESERVED24, G_RESERVED25, G_RESERVED26, /* retired global format padding */
    G_MFXTYPE, G_MFXMIX, G_MFXRATE, G_MFXCHAR,
    G_MFX2TYPE, G_MFX2MIX, G_MFX2RATE, G_MFX2CHAR,
    G_MFX3TYPE, G_MFX3MIX, G_MFX3RATE, G_MFX3CHAR,
    G_FXRETURN,
    G_FXMODE, /* 0: one shared serial chain; 1: independent slot sends */
    G_BUDGET, /* device-wide shared workload allowance; appended, not a song field */
    G_COUNT
};
static int param_master_fx(uint32_t id){return id>=G_MFXTYPE && id<=G_MFX3CHAR;}
#define G_DRLVL G_RESERVED25         /* (their meaning in a project from before 1.0: proj_drums_to_part) */
#define G_DRREV G_RESERVED26

#ifndef TESS_MIDI_FX
#define TESS_MIDI_FX (TESSERA_MIDI_ONLY || MELODEE_EXT)   /* the MIDI FX below (midi_out.c mfx_*): Tessera MIDI's on
                                          * every track; Cosmati's and the Daisy's (MELODEE_EXT) on EXT tracks, whose
                                          * engine leaves these slots free (params.c mfx_ed: their names and ranges) */
#endif
#if TESS_MIDI_FX
/* Tessera MIDI's MIDI FX (midi_out.c mfx_*): a track's, in the eight reserved slots, so they save with its
 * parameters (no new save part). The FM-1's build zeroes them on load: they are Tessera MIDI's, Cosmati's and the
 * Daisy's only */
#define P_MECHO P_RESERVED33     /* ECHO: repeats of each note, 0 OFF .. 8 */
#define P_METIME P_RESERVED34    /* TIME: between them, a beat's 1/32 .. 1/4, then 10 .. 500 ms */
#define P_MEFADE P_RESERVED35    /* FADE: each repeat this % softer (0: as loud; a project from before: 0) */
#define P_MEPIT P_RESERVED36     /* PITCH: each repeat moves, semitones */
#define P_MSTRUM P_RESERVED45    /* STRUM: ms between a chord's notes */
#define P_MSDIR P_RESERVED46     /* DIR: UP, DOWN, RAND */
#define P_MVEL P_RESERVED47      /* VEL: 0 as played, 1..127 every note's */
#define P_MHUMAN P_RESERVED48    /* HUMAN: % of 20 ms late, and of 20 velocity either way, at random */
/* VELOCITY and PITCH (midi_out.c mfx_on), in the retired OP ENV / OP LEVEL slots (params.c: inert in the FM-1's
 * build; PHASE's EG SPLIT on a PHASE track). Each one's off is the value those slots always held (0, or 127), so a
 * project from before plays as it did */
#define P_MVMIN P_FM1_ATK        /* LOW: the softest velocity, 1..127 */
#define P_MVCURVE P_FM1_DEC      /* CURVE: LIN, SOFT, HARD */
#define P_MVMAX P_FM1_LEVEL      /* HIGH: the hardest */
#define P_MRLO P_FM1_REL         /* LOW: notes below it climb by octaves, 0..127 (0: none) */
#define P_MRHI P_FM2_SUS         /* HIGH: notes above it fall by octaves (127: none) */
#define P_MDBL P_FM2_ATK         /* DOUBLE: every note also this many semitones on, -24..24 (0: none) */
#define P_MDVEL P_FM2_LEVEL      /* its VEL: % of the note's, 1..100 */
/* BEND RANGE (midi_out.c, microtonal over MIDI): in a retired OP ENV slot; its 0, what that slot always held, is 2
 * semitones, the default of most synths */
#define P_MBEND P_FM3_ATK        /* the pitch bend's range, -1..22: 1..24 semitones */
/* NUDGE (TIMING; midi_out.c mo_nudge): 0, what the slot always held, is off */
#define P_MNUDGE P_FM4_DEC       /* NUDGE: everything the track sends this many ms later (-20..20; below 0: earlier) */
/* STRUM CURVE (midi_out.c mfx_tick): 127, what the slot always held, is even; 27..227 read -100..100 %: below, the
 * gaps shrink (the strum speeds up), above, they grow (it slows down) */
#define P_MSCURVE P_FM4_LEVEL
#endif
#if TESSERA_MIDI_ONLY
/* ENV CC and LFO CC (voice.c tm_mod_tick): each a CC number, a DEPTH (0: none sent) and a BASE, in ENV DEST's and
 * LFO DEST's slots (no sound to move). The standard build reads them as those depths */
#define P_ECC P_ED_FLT           /* ENV CC: its CC number, 1..119 */
#define P_EDEPTH P_ED_PIT        /* DEPTH: how far the envelope moves it, -64..63 (twice that in CC steps); 0 OFF */
#define P_EBASE P_ED_SHP         /* BASE: the value with the envelope at 0 */
#define P_LCC P_LD_PIT           /* LFO CC: the same for the track's LFO */
#define P_LDEPTH P_LD_FLT
#define P_LBASE P_LD_SHP
/* CC SMOOTH (tm_slew), in a retired OP ENV slot as VELOCITY's (above) */
#define P_MSMOOTH P_FM2_DEC      /* SMOOTH: the CCs ease to each new value this long (GLIDE's curve; 0: none) */
/* HOME's four knobs (params.c tmk_*): what each does and a CC knob's value, in more of DIGITAL's retired operator
 * envelope slots (on no page and inert in the standard build, which keeps them: 0..127). As above, what each slot
 * always held means the default, so a project from before has each knob its default CC, at 64 */
#define P_HK1 P_FM2_REL          /* KNOB 1..4: 0 the default CC, 1..119 CC n, 120.. TMK_GENA .. TMK_GATE */
#define P_HK2 P_FM3_DEC
#define P_HK3 P_FM3_REL
#define P_HK4 P_FM4_ATK
#define P_HV1 P_FM1_SUS          /* a CC knob's value, XOR TMK_XOR (those slots held 127: it reads 64) */
#define P_HV2 P_FM3_SUS
#define P_HV3 P_FM3_LEVEL
#define P_HV4 P_FM4_SUS
#define TMK_XOR 63
/* TIMING's CLOCK (midi_out.c mo_clock_notes), in a retired operator slot; 0, what it always held, is off. Older
 * firmware reads it as nothing (inert), so a project using it plays there without it */
#define P_MCLKN P_FM4_REL        /* CLOCK: the clock, run and reset as notes on the track's channel (TMC_*) */
enum { TMC_OFF, TMC_4, TMC_8, TMC_16, TMC_32, TMC_PPQN, TMC_N };
#endif
#ifndef TESS_GENRE2                     /* genre tools 6 and 8 (tessera.h: HAT ROLLS, GROOVE's AMOUNT and SHUF16, 2STEP, JUNGLE,
                                         * CHORD HIT STAB, ECHO CC and LOUD): Cosmati and the Daisy; out of Tessera MIDI for
                                         * its flash (Theo 2026-12-12), which skips their part (TSP_GENRE2) */
#if defined(CORE_TRACKS) && CORE_TRACKS > 4 && !TESSERA_MIDI_ONLY
#define TESS_GENRE2 1
#else
#define TESS_GENRE2 0
#endif
#endif
#ifndef TESS_STAGES
#define TESS_STAGES (TESS_MIDI_FX && TESS_LFORM)   /* MODS > STAGES (cord.c stg_src): a stepped mod source on its own clock
                                         * (Elta Solar's 5-step sequencer); Tessera MIDI, Cosmati, the Daisy */
#endif
#ifndef TESS_BREATH
#define TESS_BREATH (TESS_STAGES && CORE_TRACKS > 4)   /* MODS > BREATH (cord.c br_src): an uneven breath, 4 to 64 bars, as
                                         * a mod source; the 8-track builds (docs: BREATHE) */
#endif
#ifndef TESS_MAP
#define TESS_MAP TESSERA_MIDI_ONLY             /* GLO > MAP (entries.c tessera_map, ui_mono.c mo_pic_map): the piece worked out
                                         * from its settings, a row a track; Tessera MIDI (the FM-1 Synth: no flash left) */
#endif
#if TESS_MIDI_FX
static int param_reserved(uint32_t id) { (void)id; return 0; }
#else
static int param_reserved(uint32_t id)
{ return (id>=P_RESERVED33 && id<=P_RESERVED36) || (id>=P_RESERVED45 && id<=P_RESERVED48); }
#endif
#if TESSERA_MIDI_ONLY
/* MIDI IN > THRU (Tessera MIDI, midi_control.c midi_thru_*): four retired global slots, the device's (as CLK and ROUT:
 * project.c glo_kept, saved apart, settings_thru); older firmware reads them from a project as nothing */
#define G_THRU G_RESERVED5                 /* OFF, TRACK (as NOTES THRU was: through the track that hears it), RAW */
#define G_THRUFROM G_RESERVED6             /* where from: ALL, USB, TRS, DEV 1..4 (the USB host's) */
#define G_THRUPASS G_RESERVED7             /* what: NOTES, +CC, +BEND (and pressure), ALL (and Program Change) */
#define G_THRUCH G_RESERVED8               /* RAW: AS IN, or onto channel 1..16 */
enum { THRU_OFF, THRU_TRACK, THRU_RAW };
#endif
#if TESS_OXI
/* MIDI SETUP > KEY TRNS (midi_control.c, midi_out.c): a keyboard's notes on channel IN transpose the playing tracks
 * (OXI One style); NOW the transpose they set, semitones from C4. Two more retired slots, the device's: IN saved apart
 * (settings_ktrn), NOW not saved (0 at power-on); older firmware reads them from a project as nothing */
#define G_KTRNIN G_RESERVED9               /* OFF, or the channel 1..16 whose notes transpose */
#define G_KTRN G_RESERVED10                /* -24..+24: what the last such note set */
/* SEQ > TEMPO > GROOVE (midi_out.c mo_groove): a 16-step timing and accent template over every track's sequenced
 * notes. A retired slot, the project's: older firmware reads it from a project as nothing (no groove) */
#define G_GROOVE G_RESERVED11
/* MIDI SETUP > KEY TRNS's RUN (midi_control.c krun_shut): HELD, the tracks KEY TRNS moves sound only while a key is held
 * on IN (Elta Solar's keyboard-run sequencer); they keep their place in time underneath. A retired slot, the
 * project's: older firmware reads it from a project as nothing (FREE) */
#define G_KRUN G_RESERVED24
#endif
#if TESSERA_MIDI_ONLY
static int global_reserved(uint32_t id)
{ return (id>=G_RESERVED25 && id<=G_RESERVED26); }
#elif TESS_OXI                             /* (Cosmati, the Daisy: KEY TRNS and GROOVE the project's, saved with it) */
static int global_reserved(uint32_t id)
{ return (id>=G_RESERVED5 && id<=G_RESERVED8) || (id>=G_RESERVED25 && id<=G_RESERVED26); }
#else
static int global_reserved(uint32_t id)
{ return (id>=G_RESERVED5 && id<=G_RESERVED11) || (id>=G_RESERVED24 && id<=G_RESERVED26); }
#endif

/* stored parameters of an older layout -> today's P_* order. A store keeps np = the P_COUNT it was
 * written with; common parameters are only ever added just before P_E0, so the first np - 8 are
 * P_LEVEL.. in order and the last 8 are P_E0..P_E7; the parameters a store does not have take def[]
 * (user presets, projects of formats 1 and 2) */
static void params_by_count(int16_t *out, const int16_t *in, uint32_t np, const int16_t *def)
{
    uint32_t i, nc = np - 8u;
    for (i = 0; i < P_E0; i++)
        out[i] = i < nc ? in[i] : def[i];
    for (i = 0; i < 8u; i++)
        out[P_E0 + i] = in[nc + i];
}

/* engine indices the stores name (engines.c ENGINES[]: append-only) */
#define ENGI_PHYS 9u
#define ENGI_DRUM 10u
#define ENGI_NOISE 11u          /* (without MELODEE_LEGACY_EXTRAS: retired, never selectable) */
/* PHYS MODEL DRUM (MODEL 4, before 1.0) -> the DRUM engine, its E values in place: {MODEL, TUNE, TONE, DECY,
 * SNAP, ACC, KICK 0..127, PERC 0..127} -> {KIT, TUNE, TONE, DECY, SNAP, ACC, KICK 0..1, DRV 0}. 1 = it was one
 * (its engine is ENGI_DRUM now); projects (project.c) and user presets (upreset.c) */
static int drum_from_phys(uint32_t engine, int16_t *e)
{
    if (engine != ENGI_PHYS || e[0] != 4)
        return 0;
    e[0] = 4; /* Retired custom drum variants now play the synthesized 808. */
    e[6] = (int16_t)(e[6] >= 64);                                       /* KICK: PUNCH, ROUND */
    e[7] = 0;
    return 1;
}

/* ------------------------------------------------- voices, engines --- */
enum { V_POLY, V_MONO, V_LEGATO, V_UNISON };   /* P_VOICE */
enum { Q_OFF, Q_SNAP, Q_WHITE, Q_ALL, Q_MPC, Q_CHRD, Q_HARM };  /* P_QUANT (seq.c kb_map, midi_map); 1 = SNAP, the former
                                                        * ON; CHRD: SNAP, then to the CHORD track's chord (tessera.c); HARM:
                                                        * each scale degree the next tone of that chord (tessera_harm_note) */
#define Q_CHORDS(q) ((q) == Q_CHRD || (q) == Q_HARM)   /* QNT CHRD or HARM: the CHORD track's chord leads */
typedef struct {
    uint8_t side; /* stereo spread side, retained while sounding */
    uint8_t note, vel, gate, active;
    uint8_t stage;               /* env: 0 off, 1 attack, 2 decay/sustain, 3 release */
    int32_t env;                 /* Q24 */
    int32_t env_out;             /* last control-rate amplitude, Q15 */
    int32_t pitch16, pitch_cur;  /* 1/16 semitone, with glide */
    int32_t gstep;               /* glide TIME mode: 1/16 st per control tick, 0 = RATE mode */
    int32_t fine;                /* unison detune: phase increment * (1 + fine / 4096) */
    int32_t scale_fine;          /* note-on snapshot: scale pitch below 1/16 semitone */
    uint32_t ph[3];
    int32_t s[8];                /* engine state (filters, envs) */
    uint32_t age;
    uint8_t mvel;                /* mod.c: the note-on velocity (before UNISON scaling) and RAND of the note */
    uint8_t kfade;               /* taken by BUDGET (voice_capacity_kill): blocks of its fade left (voice.c; the byte
                                  * before mrnd was padding) */
    int16_t mrnd;
#if TESS_MPE
    uint8_t mch, mkey;           /* per-note expression (the plugin): the MIDI channel + 1 the note came in on, 0 the
                                  * sequencer's or a generator's (they read the track's AT and SLIDE), and its key */
    uint8_t mat, msl;            /* .. its own pressure (AT) and slide (SLIDE: MPE's CC74, a CLAP note's BRIGHTNESS) */
    int16_t mbt, mtune;          /* .. its own bend: its channel's pitch bend and a CLAP note's TUNING, Q8 semitones */
    int32_t mbq8;                /* .. their sum as it sounds, smoothed as the track's bend is (voice.c track_render) */
#endif
} voice_t;

typedef struct {                 /* per-voice control-rate modulation, computed in voice.c */
    uint32_t inc;                /* phase increment of the base pitch */
    int32_t pitch16;
    int32_t amp0, amp1;          /* Q15 ramp over the block */
    int32_t cutoff;              /* 0..127 << 8 */
    int32_t shape;               /* 0..127 << 8 */
    int32_t envq15;              /* env value (for engines that use it as a mod source) */
    int32_t fine;                /* the residual below 1/16 semitone in inc: unison detune, TUNE, bend (1/4096) */
    int32_t plog;                /* the voice's own pitch offset without TUNE and bend (glide, LFO and ENV pitch, the
                                  * matrix's, unison detune), Q24 octaves: for engines that figure their pitch (FM6) */
} vmod_t;

typedef struct {
    const char *name;
    int8_t e[8];                 /* P_E0..P_E7 (signed: an interval below the note; every value fits) */
    uint8_t env[4];              /* ATK DEC SUS REL */
    int8_t fenv;                 /* ENV -> FILTER amount (-64..63) */
    uint8_t mono;                /* 1 = MONO (bass / lead), 0 = POLY */
    /* the rest of the patch; each value is stored + 1, 0 = the default */
                                 /* (a sound load never touches the steps; the arp is the track's: a preset does
                                  * not set it) */
} preset_t;

struct track;
typedef struct {                 /* an engine (engines.c ENGINES[]; the eng_*.c files) */
    const char *name;            /* "ANALOG" (PRESETS, the editor) */
    const char *page_title[2];   /* EDIT 1 and EDIT 2 */
    param_desc_t edit[8];        /* P_E0..P_E7 */
    const preset_t *presets;
    uint8_t npresets;
    uint8_t knob[4];             /* HOME: the four parameters on KNOB 1..4 */
    uint8_t poly;                /* voice cap for POLY and UNISON (up to NVOICE), 0 = NPOLY */
    uint8_t sampled;             /* 1 = plays recorded material (a position, not a phase): voice.c keeps
                                  * no phases over a retrigger, spreads none for UNISON, renders at SUS 0 */
    uint8_t keep;                /* bit k: s[k] is kept when a sounding voice is retriggered (filters) */
    uint8_t oneshot;             /* 1 = hits (DRUM): always POLY, no glide; amp ends its voices (eng_drum.c) */
    void (*note_on)(struct track *t, voice_t *v);
    void (*render)(struct track *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m);
    /* optional (0 = none): the voice amplitude instead of the ADSR curve, once per control tick;
     * gets the ADSR value (Q15, env_tick already ran: it still gates the voice), returns Q15 */
    int32_t (*amp)(struct track *t, voice_t *v, int32_t adsr);
    /* optional: a mode-dependent descriptor of EDIT k (the same range and default as edit[k],
     * another label / value names), 0 = edit[k] */
    const param_desc_t *(*desc)(const struct track *t, uint32_t k);
    /* optional: once per block and part, before its voices (also with no voice sounding) */
    void (*block)(struct track *t);
    /* optional: the note of key k (0 = the lowest) when the engine maps the keys itself, else -1
     * (then the scale keyboard of seq.c kb_map) */
    int32_t (*keys)(const struct track *t, uint32_t k);
    /* 1 = the engine's own envelopes are the voice's amplitude (FM6): voice.c renders it at 1.0 (no ADSR, no
     * velocity; LFO -> AMP, the matrix's AMP and the fades still apply; ENV is 0) and the voice ends when
     * done() says so (once per control tick, before the render), not at the end of the ADSR's release */
    uint8_t ownenv;
    int (*done)(struct track *t, voice_t *v);
    /* optional: the POLY voice (0..cap-1) for a new note, the engine's own choice (FM6: Dexed's) */
    uint32_t (*alloc)(struct track *t, uint32_t note);
    /* optional: MONO / LEGATO / UNISON moved a sounding voice to a new note without a new attack */
    void (*legato)(struct track *t, voice_t *v);
    /* optional: a key went down in MONO / LEGATO / UNISON, whether or not it takes the voice */
    void (*mono_key)(struct track *t, uint32_t note);
    /* optional: the part's block after its voices (FM6: Dexed's DC filter); nr: voices rendered */
    void (*post)(struct track *t, int32_t *out, uint32_t n, uint32_t nr);
    /* optional: the voice cap of the part now, instead of poly  */
    uint32_t (*cap)(const struct track *t);
    /* optional: the voice budget units one of its voices takes now  */
    uint32_t (*units)(const struct track *t);
    /* with presets 0: preset k (< npresets) made on demand, its name into name (21 bytes); engines.c eng_preset */
    void (*preset_make)(uint32_t k, preset_t *p, char *name);
} engine_t;
/* voice_start: what the voice it starts did just before (0 free, 1 released, 2 its key down: a steal or a move);
 * engine_t.note_on may read it  */
static uint8_t voice_was;

/* ------------------------------------------------- tracks, the song --- */
enum { ST_NOTE, ST_TIE, ST_REST };
#define SF_ACCENT 1u
#define SF_SLIDE 2u
#define SF_RECORDED 4u                         /* step is a view of timed notes, played by recording.c */
#define SF_COND_SHIFT 3u                       /* bits 3..6: the step's condition (SC_*), 0 every pass; bit 7 SF_PRE */
#define SF_COND (15u << SF_COND_SHIFT)
/* a step's condition (Elektron's trig conditions, Tessera 2.1): a:b plays in pass a of every b of its pattern, counted
 * from PLAY (a pattern change or a song's section starts again at the first); FILL while FILL is held (GLO + E4),
 * !FILL while it is not; FIRST the first pass only, !FIRST every other. Then its Chance as ever */
enum { SC_OFF, SC_1_2, SC_2_2, SC_1_3, SC_2_3, SC_3_3, SC_1_4, SC_2_4, SC_3_4, SC_4_4, SC_1_8, SC_8_8, SC_FILL, SC_NFILL,
       SC_FIRST, SC_NFIRST, SC_COUNT };
#define RECORD_MAX 1024u
#define RECORD_UNIT 65536u                     /* fractional onset within its swung step; duration uses an exponent */
/* owner: track * NPAT + bank in low 5 bits, duration exponent in high 3; length: the hit's own length (DRUM), 0 or 1.
 * With 8 tracks (CORE_TRACKS 8) owner needs 6 bits: it is track * NPAT + bank alone, and length holds the exponent in
 * bits 1..3 beside the hit's own length in bit 0 (REC_*: the one way to read and set them; a .tsp keeps the FM-1's).
 * step: actual index in
 * low 6 bits, overview rounded forward in bit 6, wrapped to zero in bit 7. */
typedef struct { uint16_t on, duration; uint8_t note, vel, owner, step; int8_t pitch; uint8_t length; } recorded_note_t;
_Static_assert(sizeof(recorded_note_t) == 10u, "timed note layout");
#if CORE_TRACKS > 4
#define REC_OWNER_MASK 63u
#define REC_EXP(x) ((uint32_t)(x).length >> 1)
#define REC_HITLEN(x) ((x).length & 1u)
#define REC_SET_EXP(x, e) ((x).length = (uint8_t)(((x).length & 1u) | ((e) << 1)))
#define REC_LENGTH_MAX 15u
#define REC_SET_HITLEN(x, v) ((x).length = (uint8_t)(((x).length & ~1u) | ((v) ? 1u : 0u)))
#define REC_OWNER_EXP(o, e) ((uint8_t)(o))   /* (a new note's owner byte; its exponent: REC_SET_EXP) */
#else
#define REC_OWNER_MASK 31u
#define REC_EXP(x) ((x).owner >> 5)
#define REC_HITLEN(x) ((x).length)
#define REC_SET_EXP(x, e) ((x).owner = (uint8_t)(((x).owner & 31u) | ((e) << 5)))
#define REC_LENGTH_MAX 1u
#define REC_SET_HITLEN(x, v) ((x).length = (v))
#define REC_OWNER_EXP(o, e) ((uint8_t)((o) | ((e) << 5)))
#endif
/* Sound offsets: semitones, decay and voice character; zero preserves the factory kit. */
typedef struct { int8_t c[16][4]; } drum_patch_t;
static drum_patch_t drum_patch[NTRK];
static int drum_patch_valid(const drum_patch_t *p)
{
    for(uint32_t i=0;i<16;i++)if(p->c[i][0]<-24 || p->c[i][0]>24 || p->c[i][1]<-64 || p->c[i][1]>63 || p->c[i][2]<-64 || p->c[i][2]>63 || p->c[i][3]<0)return 0;
    return 1;
}
#define DRUM_WIRE_BYTES 54u /* 16 voices x (6-bit tune, 7-bit decay/character/attenuation) */
static void drum_wire_put(uint8_t *b,uint32_t *pos,uint32_t v,uint32_t n)
{while(n--){b[*pos>>3]|=(uint8_t)((v&1u)<<(*pos&7u));v>>=1;++*pos;}}
static uint32_t drum_wire_get(const uint8_t *b,uint32_t *pos,uint32_t n)
{uint32_t v=0;for(uint32_t i=0;i<n;i++,++*pos)v|=(uint32_t)((b[*pos>>3]>>(*pos&7u))&1u)<<i;return v;}
static void drum_patch_pack(uint8_t *b,const drum_patch_t *p)
{
    memset(b,0,DRUM_WIRE_BYTES);uint32_t pos=0;
    for(uint32_t i=0;i<16;i++){
        drum_wire_put(b,&pos,(uint32_t)(p->c[i][0]+24),6);
        drum_wire_put(b,&pos,(uint32_t)(p->c[i][1]+64),7);
        drum_wire_put(b,&pos,(uint32_t)(p->c[i][2]+64),7);
        drum_wire_put(b,&pos,(uint32_t)p->c[i][3],7);
    }
}
static int drum_patch_unpack(drum_patch_t *p,const uint8_t *b)
{
    uint32_t pos=0;
    for(uint32_t i=0;i<16;i++){
        p->c[i][0]=(int8_t)((int32_t)drum_wire_get(b,&pos,6)-24);
        p->c[i][1]=(int8_t)((int32_t)drum_wire_get(b,&pos,7)-64);
        p->c[i][2]=(int8_t)((int32_t)drum_wire_get(b,&pos,7)-64);
        p->c[i][3]=(int8_t)drum_wire_get(b,&pos,7);
    }
    return drum_patch_valid(p);
}

#define NLANE 8                  /* drum lanes of a step (the DRUM engine's: eng_drum.c DRUM_LANE_NOTE) */
typedef struct {                 /* acid-style step: up to 4 notes (POLY), time, accent, slide; drum hits */
    uint8_t note[4];
    uint8_t n;                   /* notes in use, 0 = empty */
    uint8_t time : 4;            /* ST_NOTE / ST_TIE / ST_REST */
    uint8_t climb : 4;           /* the pitch accumulator (Tessera): scale degrees a pattern pass, -7..+7 (two's
                                  * complement; 0 off): step_climb, step_acc.c */
    uint8_t flags;               /* SF_ACCENT | SF_SLIDE | SF_RECORDED, the condition (SF_COND) */
    uint8_t vel;
    uint8_t hit;                 /* bit l: lane l hits (its GM note, on any engine): the DRUM grid */
    uint8_t acc;                 /* hit != 0: lane accents; hit == 0: recorded gate, 1..255 of a step (0 legacy) */
    uint8_t probability;         /* 0 = legacy 100%; 1..100 = percent, 101 = silent */
    uint8_t sub;                 /* SUB (Tessera): bits 0..1 and 6 RATCH - 1 (x1..x8; bit 6 its high bit, x5..x8),
                                  * 2..5 NUDGE in 16ths of the step, -8..+7 (two's complement); 7 Tessera MIDI's
                                  * STEP_RND (else spare). 0: once, on the step (every older step) */
} step_t;
_Static_assert(sizeof(step_t) == 12u, "step v2 (docs/design/PROJECT_FORMAT.md in tessera-notes)");
static uint32_t step_ratch(const step_t *s) { return ((s->sub & 3u) | (s->sub >> 4 & 4u)) + 1u; }   /* the hits, 1..8 */
static int32_t step_nudge(const step_t *s) { return (int32_t)((s->sub >> 2) & 15u ^ 8u) - 8; }
static void step_set_ratch(step_t *s, uint32_t hits)
{
    uint32_t r = hits < 1u ? 0u : hits > 8u ? 7u : hits - 1u;
    s->sub = (uint8_t)((s->sub & ~0x43u) | (r & 3u) | (r & 4u) << 4);
}
static void step_set_nudge(step_t *s, int32_t v)
{
    s->sub = (uint8_t)((s->sub & ~0x3Cu) | (((uint32_t)(v < -8 ? -8 : v > 7 ? 7 : v) & 15u) << 2));
}

/* Probability keeps zero-initialized and legacy patterns at 100%. */
static uint32_t step_chance(const step_t *s) { return !s->probability ? 100u : s->probability <= 100u ? s->probability : 0u; }
static void step_set_chance(step_t *s, uint32_t chance) { s->probability = (uint8_t)(chance >= 100u ? 0u : chance ? chance : 101u); }
static uint32_t step_gate(const step_t *s) { return s->hit ? 0u : s->acc; }
static int32_t step_climb(const step_t *s) { return (int32_t)(s->climb ^ 8u) - 8; }
static void step_set_climb(step_t *s, int32_t v) { s->climb = (uint8_t)((uint32_t)(v < -7 ? -7 : v > 7 ? 7 : v) & 15u); }
static uint32_t step_cond(const step_t *s) { return (s->flags & SF_COND) >> SF_COND_SHIFT; }
static void step_set_cond(step_t *s, uint32_t c)
{
    s->flags = (uint8_t)((s->flags & ~SF_COND) | ((c < SC_COUNT ? c : 0u) << SF_COND_SHIFT));
}
#if TESS_OXI
/* Tessera MIDI's step extras (OXI style; Cosmati's and the Daisy's too; saved apart, project_tsp.c TSP_STEPX: older firmware plays the step plainly):
 * PRE / !PRE, the condition SF_PRE marks (its SC_ bits 0 / 1): the step plays when the track's last step with a
 * condition of its own played (PRE) or did not (!PRE), seq.c seq_cond_step; RANDOM (sub bit 7): one of the step's
 * notes, or with one note one of the scale's within the octave from it, picked each time it plays */
#define SF_PRE 128u
#define STEP_RND 128u
enum { SC_PRE = SC_COUNT, SC_NPRE, SC_XCOUNT };
#define SF_COND_KEEP (SF_COND | SF_PRE)
static uint32_t step_condx(const step_t *s) { return s->flags & SF_PRE ? SC_PRE + (step_cond(s) & 1u) : step_cond(s); }
static void step_set_condx(step_t *s, uint32_t c)
{
    step_set_cond(s, c >= SC_PRE ? (c - SC_PRE) & 1u : c);
    s->flags = (uint8_t)(c >= SC_PRE && c < SC_XCOUNT ? s->flags | SF_PRE : s->flags & ~SF_PRE);
}
#else
#define SF_COND_KEEP SF_COND
#endif
static int step_acc_valid(const step_t *s) { return s->hit ? !(s->acc & ~s->hit) : s->time != ST_REST || !s->acc; }
#define MOTION_MAX 64u
/* Four tracks x64 steps fit one byte. Values retain their signed parameter range. */
#define MOTION_TRACKS 4u         /* motion records on tracks 1..4: an event's place is track << 6 | step, a byte */
typedef struct { uint8_t place, param; int16_t value; } motion_event_t;
typedef struct { uint8_t count, on, rsv[2]; motion_event_t event[MOTION_MAX]; } motion_store_t;
_Static_assert(sizeof(motion_store_t) == 260u, "motion disk layout");
#define CHAIN_ROWS 16u
typedef struct { uint8_t slot, repeat; } chain_row_t;
typedef struct {
    uint8_t count, rsv[3];
    chain_row_t row[CHAIN_ROWS];
} chain_config_t;

typedef struct track {
    int16_t p[P_COUNT];
    uint8_t engine, preset;      /* engine: what the audio ISR renders */
    uint8_t eng_req;             /* engine the UI asked for (the ISR switches at a block start) */
    uint8_t user;                /* user preset slot + 1 the sound came from (UI), 0 = none */
    uint8_t user_native;         /* user refers to the engine's native pool */
    voice_t v[NVOICE];
    /* LFO */
    uint32_t lfo_ph;
    int32_t lfo_val;             /* Q15 */
    int32_t lfo_fade;            /* Q15 ramp after note-on */
    uint32_t lfo_rnd;
    int16_t lfo_prev;
    uint8_t sp_alt;
    /* keyboard / arp input: held notes in press order */
    uint8_t held[16];
    uint8_t nheld;
    uint8_t arp_phys;            /* keys physically held for the arp */
    uint8_t latched;             /* HOLD: keep notes after release */
    /* arp runtime */
    uint32_t arp_pos;            /* samples (INT), or MIDI musical units, into the arp step */
    uint32_t arp_idx;
    uint8_t arp_note;            /* sounding arp note, 0 = none */
    uint32_t arp_off;            /* remaining gate in the same clock units */
    /* sequencer */
    step_t step[NSTEP];
    volatile uint8_t pattern, pattern_next;             /* active bank, queued bank (0xff: none) */
    volatile uint32_t pattern_gen;                      /* invalidates editor history even for identical banks */
    uint32_t seq_pos;            /* samples (INT), or MIDI musical units, into the step */
    uint16_t seq_idx;
    uint32_t seq_pass;           /* passes of the pattern since PLAY or its start (the pitch accumulator, step_acc.c) */
    uint8_t seq_notes[4 + NLANE];   /* sounding seq notes (the step's notes, then its hits) */
    uint8_t seq_n;
    uint8_t seq_hold;            /* last step slides: keep the notes until the next step */
    uint8_t slide_glide;         /* next legato note glides (slide) */
    uint32_t seq_off;
    uint8_t seq_active;          /* any step programmed */
    uint8_t rskip_idx;           /* live recording put notes into the step about to play: */
    uint8_t rskip_n, rskip[NLANE];   /* do not trigger them again there (they sound already) */
    /* live recording of held notes (seq.c rec_hold): the steps they are held into become TIEs */
    uint8_t rh_n, rh_note[4];    /* recorded notes still held, 0 = none */
    uint8_t rh_start;            /* the step they were recorded into */
    uint8_t rh_ties;             /* TIE steps written after it */
    uint8_t rh_last;             /* the last of them; rh_bak: what it held (an early release puts it back) */
    step_t rh_bak;
    uint32_t rh_elapsed;         /* actual held duration before onset quantization */
    /* mono */
    uint8_t mono_stack[NVOICE];  /* keys held, in press order (as many as Dexed keeps voices for) */
    uint8_t nmono;
    uint8_t mono_note;           /* note the MONO / LEGATO / UNISON voice(s) play, 0 = none */
    uint8_t rr;                  /* POLY ROTATE: next voice to try */
    /* mix runtime */
    int32_t peak;
    int16_t armp, aholdp;        /* P_AMODE / P_AHOLD as last seen by the ISR */
    /* engine switch (voice.c engine_block): the old engine's voices fade out, then it switches */
    uint8_t xf_on, xf;           /* fading; blocks of the fade still to render */
    int16_t pe_old[8];           /* P_E0..P_E7 of the sounding engine: the fade renders with these */
    uint8_t xp_n, xp_note[4], xp_vel[4];   /* note-ons during the fade, played on the new engine */
    /* modulation matrix (mod.c): MIDI performance controllers of the track's channel, 0..127 */
    uint8_t mw, at;              /* CC1 mod wheel, channel aftertouch */
#if TESS_MPE
    uint8_t sl;                  /* CC74 (SLIDE) of the track's channel, for the notes not from MIDI */
#endif
    uint8_t foot, breath, porta; /* CC4 foot, CC2 breath, CC65 portamento on: FM6's DX7 controllers */
    int16_t bend_raw;            /* the pitch bend as sent (signed 14-bit): FM6 bends by its own range */
    uint8_t ex_off;              /* 127 - CC11 expression (0: full, the MIDI default) */
    uint8_t m_vel, m_key, m_vi;  /* the latest note-on: velocity, note, voice index (per-block destinations) */
    int16_t m_rnd;               /* .. its RAND */
    int32_t m_env;               /* the amp envelope of voice m_vi, last block (Q15) */
} track_t;
/* CORE_OUT_HOOKS (a build option, 0 on the FM-1, the web simulator and the plugin): a platform's own outputs besides
 * USB, set by its front end (Andamento: platform/andamento/and_out.c). out_note_hook: every note a track starts (vel
 * 1..127; a muted track's not) or ends (vel 0), as voice.c trk_note_on / trk_note_off see them, its SOUND OFF or not
 * (CV / gate pairs). out_midi_hook: every MIDI OUT message, usb.c midi_out_event's packet (DIN / TRS MIDI). Both
 * called from the audio ISR; 0: none */
#ifndef CORE_OUT_HOOKS
#define CORE_OUT_HOOKS 0
#endif
#if CORE_OUT_HOOKS
static void (*out_note_hook)(const track_t *t, uint32_t note, uint32_t vel);
static void (*out_midi_hook)(uint32_t pkt);
#endif
/* CORE_XPID (a build option, 0 on the FM-1, the web simulator and the plugin): a front end's own settings in the
 * project, as TSP part TSP_XPID's (u16 pid, i16 value) pairs (project_tsp.c), its pids outside the core's (Andamento's
 * 0xD000..0xEFFF: platform/andamento). xpid_save_hook: fills pid[] and val[] with up to max pairs, returns how many (0:
 * no part). xpid_load_hook: a loaded project's pairs, n of them (0: the project has none: the front end's defaults);
 * called from the main loop, after the core's own parts. Builds without it carry the part through their saves. 0: none */
#ifndef CORE_XPID
#define CORE_XPID 0
#endif
#if CORE_XPID
#define XPID_MAX 1024u                                  /* pairs a project holds at most (4 KB) */
static uint32_t (*xpid_save_hook)(uint16_t *pid, int16_t *val, uint32_t max);
static void (*xpid_load_hook)(const uint16_t *pid, const int16_t *val, uint32_t n);
#endif
/* DIR (seq_dir.c): each track's, apart from track_t (growing it costs flash everywhere a track is indexed) */
typedef struct {
    uint16_t slot;               /* the step of time in the pass (0..LEN-1); seq_idx the step playing on it: the same
                                  * on FWD, else as DIR takes them */
    uint16_t nxt;                /* DIR not FWD: the step after seq_idx, chosen a step ahead (SEQ_NXT_*: none yet) */
    uint8_t ndir, back;          /* the DIR nxt was chosen by; PEND going back */
    uint8_t rev, nrev, cont;     /* the step playing came backwards (seq_idx one before the last), the next will;
                                  * it goes on a tied run backwards (seq_dir_tie) */
} seq_dir_t;
static seq_dir_t seq_dirs[NTRK];
#define SEQ_D(t) seq_dirs[(t) - trk]

typedef struct {
    int16_t g[G_COUNT];
    uint8_t playing, seq_mode;
    uint8_t grid;                /* 1: the keys are the DRUM grid (ui.c grid_on): only the lane keys play (seq.c);
                                  * 2: NAME (ui_name.c): no key plays */
    uint8_t rec;                 /* live recording armed: bit per track */
    uint8_t rec_wait, rec_pass;   /* waiting for loop zero, or recording one pattern pass */
    uint8_t sel;                 /* selected track 0..NTRK-1: keys, pages, editor */
    int8_t octave;
    uint32_t tick;               /* sub-blocks since play */
    uint32_t cpu_q8;             /* audio ISR load, 1/256, USB service nested in it included (~93 ms average) */
    uint32_t cpu_peak_q8;        /* the recent worst half's load, 1/256 (audio.c: falls over ~0.7 s) */
    uint32_t master_q12;
    int32_t batt_raw;            /* smoothed ADC ch3 (battery divider), 0 = not read yet */
    uint8_t pwr[3];              /* P33 0xA1 (LDO5V_CON: bit 5 5 V in), 0x19 (CHG_READ: bit 0 full), 0x1A (CHG_CON0: bit 0
                                  * charger on) as main.c last read them; 0 until then (and in the host tests) */
} song_t;

static track_t trk[NTRK];        /* the instrument: four parts */
static song_t song;
static uint8_t settings_batt_off;   /* MENU BATTERY OFF: the header shows the battery only when it runs low (saved:
                                     * favorites.factory[15][24] bit 5, settings_persist.c) */
static uint8_t settings_mute_q;    /* MENU MUTES: GLO's mute keys while playing land NOW (0), on the next BAR (1) or PHRASE
                                     * (2) (entries.c mute_press; saved: favorites.factory[15][24] bits 6..7) */
#define TSEL (&trk[song.sel])    /* the selected track */

#include "microtonal.h"

/* SWING of a track's step clock: the track's own plus the global one, at most 100 (#31). The sequencer
 * (seq.c step_samples) times steps with it. At 100 the even
 * steps are 1.4 x the straight length and the odd ones 0.6 x. */
#define SWING_MAX 100
static inline int32_t track_swing(const track_t *t)
{
    int32_t sw = t->p[P_SSWING] + song.g[G_SWING];
    return sw < 0 ? 0 : sw > SWING_MAX ? SWING_MAX : sw;
}
/* the length of step idx of a straight length `base`, swung: even steps longer, odd ones shorter */
static inline uint32_t swing_step_len(const track_t *t, uint32_t base, uint32_t idx)
{
    int32_t sw = track_swing(t) * (int32_t)base / 250;
    return base + (uint32_t)((idx & 1u) ? -sw : sw);
}

/* ----------------------------------------------------------- system --- */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")   /* slot store before the index update */
static volatile uint32_t fm1_ms;  /* milliseconds since boot (TIMER4-based, TIMER5 ISR in main.c) */
/* boot-loop guard (main.c): two boots in a row that die in the first 30 s -> UBOOT */
#define BOOTGUARD_MAGIC 0x42475244u
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));
static inline void reset_intended(void)         /* a reset on purpose (UBOOT, an update): not a failed boot */
{
    bootguard.pending = 0;
}

/* GLO solo belongs to the mixer, independently of quick-layer effects. */
static volatile uint8_t track_solo;
