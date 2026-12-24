/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* TSP1: Tessera's own project record (included by project.c; docs/design/PROJECT_FORMAT.md in tessera-notes). One
 * object a slot (storage.c OBJ_PROJ0..3) with all of the music, the generators and cords too, as parts:
 *
 *   "TSP1", u32 length (the whole record), u16 part count, u16 0; the parts; u32 FNV-1a of everything before it
 *   a part: u8 id, u8 version, u16 length, then its bytes
 *
 * A reader skips a part it does not know, and a part that is missing leaves its defaults, so a new feature adds a part
 * (or a new version of one) without a converter. A record is checked whole (tsp_valid) before anything of the music
 * playing is replaced (project_restore_runtime, then tsp_restore). Older records (FBKK, FUN) are not read: a slot
 * holding one reads as empty (Theo 2026-10-22: projects are disposable while this is built). Little-endian, as both the
 * FM-1 and the host tests are. */
#define TSP_MAGIC 0x31505354u                   /* "TSP1" */
#define TSP_HEAD 12u
#define TSP_STEP_BYTES 10u                      /* step v2: 80 bits */
enum { TSP_META = 1, TSP_TRACKS, TSP_STEPS, TSP_TIMING, TSP_SONG, TSP_MOTION, TSP_FM6, TSP_DRUM, TSP_REC, TSP_NAME,
       TSP_TESSERA, TSP_CORDS, TSP_SUB, TSP_MIDI, TSP_KEY, TSP_SEED, TSP_HUMAN, TSP_ACC, TSP_GRAV, TSP_HOW, TSP_ORACLE,
       TSP_ENERGY, TSP_DEV, TSP_TRANSP, TSP_TUNE, TSP_SOUND, TSP_CHAIN, TSP_ENTRY, TSP_PLAN, TSP_PERF, TSP_HOLD,
       TSP_CCN, TSP_FKEY, TSP_SPLIT, TSP_FMODE, TSP_PGEN, TSP_DMAP, TSP_EORDER, TSP_USCALE, TSP_SDIR, TSP_MHOLD,
       TSP_STRUM, TSP_BUS, TSP_MVCA, TSP_MDEPTH, TSP_MHCLK, TSP_QLINK, TSP_SECPC, TSP_CHMOVE,
#if TESS_CH_QUAL
       TSP_CHQUAL,
#endif
#if CORE_TRACKS > 4
       TSP_EGRID = 51,                                /* (50: TSP_CHQUAL, ROADMAP's claim) */
#endif
#if TESS_ATLAS_BANKS
       TSP_ABANK = 52,
#endif
#if TESS_FLOURISH
       TSP_FLOUR = 53,
#endif
#if TESS_CHOPS
       TSP_CHOP = 54,
#endif
#if TESS_FR_KICKS
       TSP_FKICK = 55,
#endif
#if TESS_GEN_FIT
       TSP_GFIT = 56,
#endif
#if CORE_TRACKS > 4
       TSP_MX32 = 57,
#endif
#if TESS_BUS_CD
       TSP_BUSCD = 58,
#endif
#if TESS_CH_NOTES
       TSP_CHOFS = 59,
       TSP_CHSTEP = 60,
#endif
#if TESS_CH_SQ
       TSP_CHSQI = 62,                                /* MOVE BY STEPS' chord type and inversion a step (the 8-track builds) */
#endif
#if TESS_MIDI_FX                                        /* (Cosmati, the Daisy: an EXT track's CH SPREAD, routing, MODULAR;
                                                         * the highest last: TSP_PARTS follows it) */
       TSP_TMVOX = 61,                                /* Tessera MIDI's voices: SPREAD, BASS, CH SPREAD, COUNT, BASS CH */
       TSP_ROUTE = 65,                                /* .. and the routing: every track's, as tessera.rt (B5) */
#endif
#if TESS_DLANES
       TSP_DLANE = 63,                                /* .. and the drum lanes: every track's 8, as tessera.dl */
#endif
#if TESS_ARP_X
       TSP_ARP = 64,                                  /* the arp's own: every track's, as tessera.ar (the 8-track builds) */
#endif
#if TESSERA_MIDI_ONLY
       TSP_CROW = 66,                                 /* .. and crow's outputs and inputs, the project's: tessera.crow */
       TSP_DXTRA = 67,                                /* .. and the extra drum pads X1..X4: every track's, as tessera.dx */
       TSP_SCENE = 68,                                /* .. and the scenes (GLO > SCENES), the project's: tessera.sc .. */
#endif
#if TESS_MIDI_FX
       TSP_MODX = 69,                                 /* .. and FX > MODULAR's CCs: every track's, as tessera.md_cc */
       TSP_SCENEX = 70,                               /* .. and the scenes' other values: tessera.sc_ex, sc_xset */
#if !TESSERA_MIDI_ONLY
       TSP_SCENEC = 71,                               /* Cosmati's and the Daisy's scenes: A, B, XFADE, stored; each track's
                                                       * LEVEL, PAN, SEND 1..3 (sc_ex); the MACROs (sc_mc); sc_xset */
#endif
#endif
#if TESS_OXI
       TSP_STEPX = 72,                                /* .. and the steps' extras, PRE / !PRE and RANDOM (tsp_stepx_put) */
#endif
#if TESS_LFORM
       TSP_LFORM = 73,                                /* .. and the long-form extras: SCENES FOLLOW, ENTRIES FADE CC, PIECE
                                                       * END NEXT (those two Tessera MIDI's), a spare (tessera.lf); only
                                                       * when one is set */
#endif
#if TESS_TNAMES
       TSP_TNAME = 74,                                /* the tracks' names (tessera.tname): 8 tracks' of 8 bytes in every
                                                       * build (a 4-track one's, the Daisy's, pads with 0 and reads its 4);
                                                       * only when one is named. The FM-1 Synth build skips it */
#endif
#if CORE_TRACKS > 4
       TSP_EPART = 75,                                /* ENTRIES' drum-part mutes (tessera.et_parts): letter A, B, C's,
                                                       * a byte a track (8 tracks'), its lanes out; only when one is
                                                       * set. The FM-1 Synth build and older firmware skip it */
       TSP_DUBX = 76,                                 /* the dub extras (an 8-track build's): 4 bytes, ENTRIES THROW,
                                                       * MOVES + 1 (0: the default, 50), MOVES STYLE, a spare (0); only
                                                       * when one is not its default. The FM-1 Synth build and older
                                                       * firmware skip it */
       TSP_EBARS = 77,                                /* the bar moves (tessera.et_bars): letter A, B, C's, a u16 a track
                                                       * (8 tracks'), its bars of the phrase out; only when one is out.
                                                       * The FM-1 Synth build and older firmware skip it */
#endif
#if TESSERA_MIDI_ONLY
       TSP_DTPL = 78,                                 /* each track's device template (tessera.tpl, tpl.c) by its name: 8
                                                       * tracks' of 8 bytes; only when one has one. Its drum pads are the
                                                       * lanes' (TSP_DLANE, TSP_DXTRA). Older firmware skips it */
#endif
#if TESS_CH_RHY
       TSP_CHRD = 79,                                 /* CHORD RHYTHM, a byte a track (tessera.chord[].rhy; START is the
                                                       * record's ROT); only when one is not EVEN. Older firmware skips
                                                       * it and plays EVEN */
#endif
#if TESSERA_MIDI_ONLY
       TSP_CROWII = 80,                               /* crow ii (tessera.ii): each track's TO, NOTES, 3 spare; only when
                                                       * one is set. Older firmware skips it: no notes on the ii bus */
       TSP_CRTUNE = 81,                               /* crow's outputs tuned (tessera.crt: TRIM, STRETCH); only when one
                                                       * is set. Older firmware skips it: the outputs untuned */
#endif
#if GEN_CS_PLANET
       TSP_CSPLN = 82,                                /* CONSTELLATION PLANET, a byte a track (gen_constel_t.planet), 8
                                                       * tracks' in every build (the Daisy's: its 4, then 0); only when
                                                       * one is on. Older firmware skips it: no planet */
#endif
#if TESSERA_MIDI_ONLY
       TSP_PCSEQ = 83,                                /* PC SEQ (tessera.pcs): each track's STEPS, EVERY, 8 PROGs; only
                                                       * when one is on. Older firmware skips it: no sequence */
#endif
#if TESS_KIT_FROM
       TSP_KFROM = 84,                                /* KIT FROM (tessera.kit_from), a byte a track, 8 tracks' in every
                                                       * build; only when one is set. Older firmware skips it: each
                                                       * track plays its own kit */
#endif
#if TESS_GENRE
       TSP_GENRE = 85,                                /* the genre tools: BUILD's INTO, BARS, ROLL, CUT, CHAIN's PHRASE
                                                       * (TSP_CHAIN holds 16 for 32 and 64), then each track's
                                                       * FOLLOW RHYTHM past KICK (0, 1 NOKICK, 2 AFTER); only when one is
                                                       * set. Older firmware skips it: no BUILD, those tracks OWN */
#endif
#if TESS_STAGES
       TSP_STAGES = 86,                               /* MODS > STAGES (tessera.stg_*): STAGES, EVERY, 8 values; only when
                                                       * STAGES is on. Older firmware skips it (and the mods from it) */
#endif
#if TESS_ARP_X
       TSP_ARPIV = 87,                                /* the arp's INTERVAL (tessera.ar_iv), a byte a track, 8 tracks' in
                                                       * every build; only when one is set. Older firmware skips it:
                                                       * octaves */
#endif
#if TESS_INPUT
       TSP_INPUT = 88,                                /* FX > INPUT: each track's LEVEL (0 OFF), then each one's FROM,
                                                       * 8 tracks' in every build; only when one takes the input. Older
                                                       * firmware skips it: no input heard */
#endif
#if TESS_GENRE
       TSP_GENRE2 = 89,                               /* genre tools 6 and 8: GROOVE (the global part holds OFF for one
                                                       * past ACCNT), its AMOUNT, then each track's HAT ROLLS, CHORD HIT
                                                       * STAB (1; the TRACKS part holds OFFBEAT, TSP_CHOP 0), ECHO CC,
                                                       * its value, its change + 64, LOUD; only when one is set. Older
                                                       * firmware skips it: those as it plays them (88: claimed) */
#endif
#if TESS_BREATH
       TSP_BREATH = 90,                               /* MODS > BREATH (tessera.br_*): LEN, IN, HOLD, DEPTH; only when LEN
                                                       * is on. Older firmware skips it (and the mods from it) */
       TSP_REFRESH = 91,                              /* REFRESH, each track's (Tessera MIDI writes it; only when one is
                                                       * set). Older firmware, Cosmati: skipped, the notes held as now */
#endif
#if TESS_ET_REL
       TSP_EREL = 92,                                 /* ENTRIES' RELATE, each track's (tessera.et_rel; only when one is
                                                       * set). Older firmware skips it: the tracks ENTRIES' rules' */
#endif
#if TESS_BREATH
       TSP_TRREL = 93,                                /* a track's Make room, Fill gaps, Keep out (tessera.rl_*: 3 x 8
                                                       * bytes; only when one is set). Older firmware skips it */
#endif
       TSP_PARTS };   /* (TSP_SUB: each track's SHAPE; none: EVEN;
                                              * TSP_MIDI: each track's MIDI OUT channel; none: AUTO; TSP_KEY: KEY LINK; none: OWN;
                                              * TSP_SEED: each track's SOURCE, then each one's KEEP; none: OFF, FREE;
                                              * TSP_HUMAN: each track's HUMAN TIME; none: TWEAK HUMAN's timing, as it was;
                                              * TSP_ACC: each track's Accumulate LIMIT, then each one's MODE; none: 7, WRAP;
                                              * TSP_GRAV: each track's GRAVITY (STEP as seed); none: 0;
                                              * TSP_HOW: each track's STEP EVOLVE HOW; none: DRIFT;
                                              * TSP_ORACLE: each track's ORACLE patch; none: its preset's;
                                              * TSP_ENERGY: ENERGY's LEVEL + 100, then each track's DEPTH; none: 0, 100;
                                              * TSP_DEV: each track's FORM DEVELOP; none: 0, exact returns;
                                              * TSP_TRANSP: each track's MIDI OUT TRANSPOSE + 48; none: 0;
                                              * TSP_TUNE: TUNE, then the user tunings (tune.h); none: OFF, empty;
                                              * TSP_SOUND: each track's SOUND, 1 OFF; none: ON;
                                              * TSP_CHAIN: form chaining's FORM, PHRASE, WANDER, the four REPEATs, then
                                              * each track's FOLLOW (0 not set, 1, 2 OWN), then each one's SKIP; none:
                                              * OFF, 8 bars, 0, 1 each, not set, 0;
                                              * TSP_ENTRY: Entries' ENTRIES, DWELL, STYLE, FADE, then each track's
                                              * ROLE; none: 0 (off), 2, FADE, 2 bars, AUTO;
                                              * TSP_PLAN: the planner's LENGTH, SHAPE, PEAK, COUNT, END, then USER's
                                              * eight levels; none: FREE, ARCH, 62, 3, STOP, the arch tessera_init sets;
                                              * TSP_PERF: PERF's four MACROs, written only when one is not 0; none: 0;
                                              * TSP_HOLD: each track's FOLLOW HOLD, 0 OFF, 1..4 a track; none: OFF;
                                              * TSP_CCN: each cord's CC number (CC OUT, 0..119; CORD_MAX of them); none: 1 each;
                                              * TSP_FKEY: the CHAIN's KEY B, KEY C, each + 12, written only when one is
                                              * not 0; none: 0, 0;
                                              * TSP_SPLIT: each track's SPLIT, then each one's HOW, written only when one
                                              * is not 0; none: 0, DOUBLE;
                                              * TSP_FMODE: each track's FOLLOW HOW, then each one's RHYTHM, written only
                                              * when one is not 0; none: SAME, OWN;
                                              * TSP_PGEN: each track's PAT GEN, then each track's 8 slots of
                                              * TESS_PG_BYTES (pat_gen.c), written only when one is ON; none: OFF;
                                              * TSP_DMAP: each track's MIDI OUT DRUM MAP, written only when one is
                                              * not GM; none: GM;
                                              * TSP_USCALE: the USER scale playing (1..4), then the four USER
                                              * scales, 16 bits each (uscale.h), written only when one plays;
                                              * none: SCL's scale, the device's USER scales kept;
                                              * TSP_EORDER: each track's Entries ORDER, 0 AUTO, 1..4, written only when
                                              * one is not 0; none: AUTO;
                                              * TSP_SDIR: each track's 8 patterns' DIR (SEQ_*), written only when one
                                              * is not FWD; none: FWD;
                                              * TSP_MHOLD: the HOLD mods, a u16 mask (bit i: cord i, saved in TSP_CORDS
                                              * as BI), written only when one is; none: no HOLD;
                                              * TSP_STRUM: each track's CHORD STRUM (ms), then each one's DIR, written
                                              * only when one STRUM is not 0; none: OFF, UP;
                                              * TSP_BUS: the MIX buses' A MODE, A LAG, B MODE, B LAG (cord.c), written
                                              * only when one is not 0; none: SUM, OFF;
                                              * TSP_MVCA: the mods of mods that SCALE (G7), a u16 mask (bit i: cord
                                              * i), written only when one is; none: all ADD (older firmware: ADD);
                                              * TSP_MDEPTH: MOD DEPTH (G9, 0..100), written only when not 100;
                                              * none: 100;
                                              * TSP_MHCLK: each HOLD mod's clock (G2), a nibble each (cord i: byte
                                              * i / 2, its low nibble when even), 0 the bar, 1..4 a track's notes,
                                              * written only when one is not 0; none: every one by the bar;
                                              * TSP_QLINK: QNT LINK OWN, 1 (each track's QNT and MPC degree, kept in
                                              * TSP_TRACKS), written only when OWN; none: LINKED, as before (#755);
                                              * TSP_SECPC: MIDI OUT's SECTION PC, a byte (bit k: track k ON), written
                                              * only when one is ON; none: OFF, as before;
                                              * TSP_CHMOVE: each track's CHORD MOVE WHEN, then each one's BY, written
                                              * only when one WHEN is not OFF; none: OFF, +2 ST;
                                              * TSP_CHQUAL (an 8-track build's only: the FM-1 skips it): each
                                              * track's CHORD USER qualities, GEN_CH_USER_N bytes a track (0 AUTO,
                                              * else a CH_*), written only when one is not AUTO; none: AUTO;
                                              * TSP_EGRID (an 8-track build's only: the FM-1 skips it): ENTRIES'
                                              * arrangement grid, FORM letter A, B, C's cells as a u16 each (2 bits
                                              * a track, entries.c ET_G_*), written only when one is not AUTO;
                                              * none: every cell AUTO;
                                              * TSP_ABANK (an 8-track build's only: the FM-1 skips it): each
                                              * track's ATLAS BANK, a byte (gen.h GEN_AB_*), written only when one
                                              * is not ALL; none: ALL;
                                              * TSP_FKICK (an 8-track build's only: the FM-1 skips it): each track's
                                              * FOLLOW RHYTHM KICK, 1 or 0, written only when one is; the FMODE part
                                              * and XTRK keep SOURCE for it; none: as they have it;
                                              * TSP_FLOUR (an 8-track build's only: the FM-1 skips it): FLOURISH,
                                              * every track's WHERE, then every track's WHAT, then every track's HEAT
                                              * (a byte each: tessera.fl_*), written only when one WHERE is not OFF;
                                              * none: OFF;
                                              * TSP_CHOP (an 8-track build's only: the FM-1 skips it): each track's
                                              * CHORD HIT when a chop (gen.h GEN_CH_DOUBLE, BUBBLE), else 0, written
                                              * only when one is; the TRACKS part keeps what others play (OFFBEAT,
                                              * STEP); none: as that part has it;
                                              * TSP_GFIT (an 8-track build's only: the FM-1 skips it): every track's
                                              * LANE, then every track's RANGE (a byte each: tessera.gn_*), written
                                              * only when one is not 0; none: ALL, OFF;
                                              * TSP_CHOFS (an 8-track build's only: the FM-1 skips it, and plays +1 ST,
                                              * CHMOVE's stand-in): CHORD MOVE BY NOTES, every track's 1 when its BY is
                                              * NOTES, then every track's IN (0 ST, 1 DEG), then each track's four
                                              * offsets + 12 (0..24), written only when one is set; none: no NOTES,
                                              * offsets 0;
                                              * TSP_MX32 (an 8-track build's only: the FM-1 skips it, and its mods 17..32
                                              * with it): mods 17..32's HOLD mask (u16, bit i: mod 17 + i), their SCALE
                                              * mask (u16), their HOLD clocks (CORD_HCLK_BYTES nibbles, as TSP_MHCLK),
                                              * written only when one of them is HOLD or SCALE; none: neither;
                                              * TSP_BUSCD (an 8-track build's only: the FM-1 skips it, and the mods
                                              * into and out of BUS C, D with it): BUS C's MODE, LAG, then D's, as
                                              * TSP_BUS's, written only when one is not SUM, OFF; none: SUM, OFF */
_Static_assert(TSP_ORACLE == 21 && TSP_ENERGY == 22 && TSP_DEV == 23 && TSP_TRANSP == 24 && TSP_TUNE == 25 &&
               TSP_SOUND == 26 && TSP_CHAIN == 27 && TSP_ENTRY == 28 && TSP_PLAN == 29 && TSP_PERF == 30 &&
               TSP_HOLD == 31 && TSP_CCN == 32 && TSP_FKEY == 33 && TSP_SPLIT == 34 && TSP_FMODE == 35 &&
               TSP_PGEN == 36 && TSP_DMAP == 37 && TSP_EORDER == 38 && TSP_USCALE == 39 &&
               TSP_SDIR == 40 && TSP_MHOLD == 41 && TSP_STRUM == 42 && TSP_BUS == 43 &&
               TSP_MVCA == 44 && TSP_MDEPTH == 45 && TSP_MHCLK == 46 && TSP_QLINK == 47 &&
               TSP_SECPC == 48 && TSP_CHMOVE == 49,
               "the parts' numbers are stored: never renumbered");
#if GEN_CS_PLANET
_Static_assert(TSP_CSPLN == 82 && TSP_PARTS == (TESS_GENRE ? 93 + TESS_BREATH : TESS_INPUT ? 89 : TESS_ARP_X ? 88 : TESS_KIT_FROM ? 85 : 83 + TESSERA_MIDI_ONLY) && TESSERA_TRACKS <= 8u, "the parts' numbers are stored: never renumbered (the highest last)");
#define TSP_CSPLN_LEN 8u                                /* (8 tracks' in every build: the plugin's and the Daisy's cross-load) */
#endif
#if TESS_INPUT
_Static_assert(TSP_INPUT == 88 && TSP_PARTS == (TESS_GENRE ? 93 + TESS_BREATH : 89) && TESSERA_TRACKS <= 8u, "the parts' numbers are stored: never renumbered (the highest last)");
#define TSP_INPUT_LEN 16u                               /* (8 tracks' in every build: the plugin's and the Daisy's cross-load) */
#endif
#if TESS_STAGES
_Static_assert(TSP_STAGES == 86 && TSP_PARTS == (TESS_GENRE ? 93 + TESS_BREATH : TESS_INPUT ? 89 : 88) && TESS_ARP_X && TESS_STG_N == 8u, "the parts' numbers are stored: never renumbered (the highest last)");
#define TSP_STAGES_LEN (2u + TESS_STG_N)
#endif
#if TESS_GENRE
_Static_assert(TSP_GENRE == 85 && TESSERA_TRACKS == 8u, "the parts' numbers are stored: never renumbered (the highest last)");
#define TSP_GENRE_LEN (5u + 8u)
_Static_assert(TSP_GENRE2 == 89 && TSP_PARTS == 93 + TESS_BREATH, "the parts' numbers are stored: never renumbered");
#if TESS_BREATH
_Static_assert(TSP_BREATH == 90 && TSP_REFRESH == 91 && TSP_PARTS == 93 + TESS_BREATH, "the parts' numbers are stored: never renumbered (the highest last)");
#define TSP_BREATH_LEN 4u
#endif
_Static_assert(TSP_EREL == 92 && TESS_ET_REL, "the parts' numbers are stored: never renumbered (the highest last)");
#define TSP_GENRE2_LEN (2u + 6u * 8u)
#endif
#if TESS_KIT_FROM
_Static_assert(TSP_KFROM == 84 && !TESSERA_MIDI_ONLY && TESSERA_TRACKS <= 8u, "the parts' numbers are stored: never renumbered (the highest last)");
#define TSP_KFROM_LEN 8u                                /* (8 tracks' in every build: the plugin's and the Daisy's cross-load) */
#endif
#if TESS_ARP_X
_Static_assert(TSP_ARPIV == 87 && TSP_PARTS == (TESS_GENRE ? 93 + TESS_BREATH : TESS_INPUT ? 89 : 88) && TESSERA_TRACKS <= 8u, "the parts' numbers are stored: never renumbered (the highest last)");
#define TSP_ARPIV_LEN 8u                                /* (8 tracks' in every build: the plugin's and the Daisy's cross-load) */
#endif
#if TESS_CH_QUAL
_Static_assert(TSP_CHQUAL == 50, "the parts' numbers are stored: never renumbered");
#define TSP_CHQUAL_BYTES (TESSERA_TRACKS * GEN_CH_USER_N)
_Static_assert(TSP_CHQUAL_BYTES <= 255u, "TSP_PLAIN's at: a byte");
#endif
#if CORE_TRACKS > 4
_Static_assert(TSP_EGRID == 51 && sizeof tessera.et_grid == 6u, "the parts' numbers are stored: never renumbered");
#endif
#if CORE_TRACKS > 4
_Static_assert(TSP_EPART == 75 && sizeof tessera.et_parts == 3u * TESSERA_TRACKS && TESSERA_TRACKS == 8u,
               "the parts' numbers are stored: never renumbered");
_Static_assert(TSP_DUBX == 76, "the parts' numbers are stored: never renumbered");
#if TESS_CH_RHY
_Static_assert(TSP_CHRD == 79 && TSP_PARTS == (TESS_GENRE ? 93 + TESS_BREATH : TESS_INPUT ? 89 : TESS_ARP_X ? 88 : TESS_KIT_FROM ? 85 : GEN_CS_PLANET ? 83 + TESSERA_MIDI_ONLY : 80), "the parts' numbers are stored: never renumbered (the highest last)");
#endif
_Static_assert(TSP_EBARS == 77 && sizeof tessera.et_bars == 2u * 3u * TESSERA_TRACKS, "the parts' numbers are stored: never renumbered");
#endif
#if TESS_ATLAS_BANKS
_Static_assert(TSP_ABANK == 52 && TESSERA_TRACKS <= 255u, "the parts' numbers are stored: never renumbered");
#endif
#if TESS_FLOURISH
_Static_assert(TSP_FLOUR == 53 && 3u * TESSERA_TRACKS <= 255u, "the parts' numbers are stored: never renumbered");
#endif
#if TESS_CHOPS
_Static_assert(TSP_CHOP == 54 && GEN_CH_HITS == 6u + TESS_GENRE2, "the parts' numbers are stored: never renumbered");
#endif
#if TESS_CH_NOTES
_Static_assert(TSP_CHOFS == 59 && TSP_CHSTEP == 60 && (2u + TESS_CH_SLEN) * TESSERA_TRACKS <= 255u, "the parts' numbers are stored: never renumbered");
#endif
#if TESS_MIDI_FX
_Static_assert(TSP_TMVOX == 61 && 5u * TESSERA_TRACKS <= 255u, "the parts' numbers are stored: never renumbered");
_Static_assert(TSP_ROUTE == 65 && sizeof tessera.rt == 12u * TESSERA_TRACKS, "the parts' numbers are stored: never renumbered");
#define TSP_ROUTE_LEN (sizeof tessera.rt + 3u * CORD_MAX)  /* (the routing, then each mod's CC TYPE, channel, NRPN high) */
_Static_assert(TSP_MODX == 69 && sizeof tessera.md_cc + sizeof tessera.md_fine + sizeof tessera.md_gate == 4u * TESSERA_TRACKS, "the parts' numbers are stored: never renumbered");
#if !TESSERA_MIDI_ONLY
#define TSP_SCENEC_LEN (4u + sizeof tessera.sc_ex + sizeof tessera.sc_mc + 1u)
_Static_assert(TSP_SCENEC == 71 && TSP_SCENEC_LEN == 4u + 6u * TESS_SC_N * TESSERA_TRACKS + 4u * TESS_SC_N + 1u,
               "the parts' numbers are stored: never renumbered");
#endif
#endif
#if TESSERA_MIDI_ONLY
_Static_assert(TESS_CH_NOTES, "Tessera MIDI's voices: CHORD's notes");
_Static_assert(TSP_CROW == 66 && sizeof tessera.crow == 24u, "the parts' numbers are stored: never renumbered");
_Static_assert(TSP_CROWII == 80 && sizeof tessera.ii == 12u, "the parts' numbers are stored: never renumbered");
_Static_assert(TSP_CRTUNE == 81 && sizeof tessera.crt == 4u * TESS_CR_OUTS, "the parts' numbers are stored: never renumbered");
_Static_assert(TSP_PCSEQ == 83 && TSP_PARTS == (TESS_GENRE ? 93 + TESS_BREATH : TESS_INPUT ? 89 : TESS_ARP_X ? 88 : 84) && GEN_CS_PLANET, "the parts' numbers are stored: never renumbered (the highest last)");
_Static_assert(sizeof tessera.pcs == (2u + TESS_PCS_N) * TESSERA_TRACKS, "the parts' numbers are stored: never renumbered");
_Static_assert(TSP_DXTRA == 67 && sizeof tessera.dx == 3u * TESS_DX_N * TESSERA_TRACKS, "the parts' numbers are stored: never renumbered");
_Static_assert(TSP_SCENE == 68 && sizeof tessera.sc == 4u * TESS_SC_N * TESSERA_TRACKS, "the parts' numbers are stored: never renumbered");
_Static_assert(TSP_SCENEX == 70 && sizeof tessera.sc_ex == 6u * TESS_SC_N * TESSERA_TRACKS, "the parts' numbers are stored: never renumbered");
#endif
#if TESS_DLANES
_Static_assert(TSP_DLANE == 63 && sizeof tessera.dl == 80u * TESSERA_TRACKS, "the parts' numbers are stored: never renumbered");
#define TSP_DLANE_LEN (80u * 8u)                        /* (8 tracks' in every build, as TSP_ARP_LEN) */
#endif
#if TESS_ARP_X
_Static_assert(TSP_ARP == 64 && sizeof tessera.ar == 37u * TESSERA_TRACKS, "the parts' numbers are stored: never renumbered");
#define TSP_ARP_LEN (37u * 8u)                          /* (8 tracks' in every build: a 4-track build's, the Daisy's, pads
                                                         * with 0 and reads its 4, so the plugin's and the Daisy's
                                                         * projects load in each other) */
#endif
#if TESS_CH_SQ
_Static_assert(TSP_CHSQI == 62 && TESS_CH_SLEN * TESSERA_TRACKS <= 255u && CH_QMAX <= TESS_SQ_TYPE,
               "the parts' numbers are stored: never renumbered");
#endif
#if TESSERA_MIDI_ONLY
_Static_assert(TSP_DTPL == 78 && sizeof tessera.tpl == 8u * TESSERA_TRACKS && TESSERA_TRACKS == 8u,
               "the parts' numbers are stored: never renumbered");
#endif
#if TESS_LFORM
_Static_assert(TSP_LFORM == 73, "the parts' numbers are stored: never renumbered");
#if TESSERA_MIDI_ONLY
#define TM_PL_NEXT (tessera.pl_end == PL_END_NEXT)      /* (PIECE END NEXT: Tessera MIDI's, in TSP_LFORM) */
#else
#define TM_PL_NEXT 0u
#endif
#endif
#if TESS_TNAMES
#define TSP_TNAME_LEN (8u * TESS_TNAME_LEN)               /* (8 tracks' in every build, as TSP_ARP_LEN) */
_Static_assert(TSP_TNAME == 74 && sizeof tessera.tname == TESSERA_TRACKS * TESS_TNAME_LEN && TESSERA_TRACKS <= 8u,
               "the parts' numbers are stored: never renumbered");
#endif
#if TESS_GEN_FIT
_Static_assert(TSP_GFIT == 56 && 2u * TESSERA_TRACKS <= 255u, "the parts' numbers are stored: never renumbered");
#endif
#if TESS_FR_KICKS
_Static_assert(TSP_FKICK == 55, "the parts' numbers are stored: never renumbered");
#endif
#if TESS_BUS_CD
_Static_assert(TSP_BUSCD == 58, "the parts' numbers are stored: never renumbered");
#endif
#if CORE_TRACKS > 4
_Static_assert(TSP_MX32 == 57 && CORD_LIVE == 32u, "the parts' numbers are stored: never renumbered");
#endif
#if MELODEE_FLASH && (CORE_TRACKS <= 4 || TESSERA_MIDI_ONLY)   /* (an 8-track test build with the standard flash map: a
                                                                 * record past 38,368 B is refused at the save) */
_Static_assert(TSP_MAX <= ST_PROJ_MAX, "a record fits one project copy");
#endif

/* Parts TSP_KEEP..255 are another target's (an 8-track build's tracks 5.., its own settings): this firmware reads none
 * of them, and a save carries them over unchanged (project.c proj_pack), so a project comes back whole */
#define TSP_KEEP 0xC0u
_Static_assert(TSP_PARTS <= TSP_KEEP, "the parts this firmware reads stay under the kept ones");

/* ---- writing */
typedef struct { uint8_t *b; uint32_t pos, part, n; int ok; } tsp_w_t;
static uint32_t tsp_cap = TSP_MAX;              /* the room tsp_pack may fill (less while kept parts wait at the end) */
#if CORE_TRACKS > 4
static uint8_t tsp_full;                        /* the last tsp_pack ran out of room (not a fault in the music; 8 tracks:
                                                 * 4 never fill a record, and the standard build's flash is too tight) */
#define TSP_FULL() (tsp_full = 1)
#else
#define tsp_full 0
#define TSP_FULL() ((void)0)
#endif
static void tsp_byte(tsp_w_t *w, uint32_t v) { if (w->pos < tsp_cap - 4u) w->b[w->pos++] = (uint8_t)v; else w->ok = 0, TSP_FULL(); }
static void tsp_u16(tsp_w_t *w, uint32_t v) { tsp_byte(w, v); tsp_byte(w, v >> 8); }
static void tsp_bytes(tsp_w_t *w, const void *p, uint32_t n)
{
    if (w->pos + n > tsp_cap - 4u) { w->ok = 0; TSP_FULL(); return; }
    memcpy(w->b + w->pos, p, n);
    w->pos += n;
}
static void tsp_begin(tsp_w_t *w, uint32_t id, uint32_t ver);
static void tsp_end(tsp_w_t *w);
#if TESSERA_MIDI_ONLY
/* PC SEQ (tessera.pcs, TSP_PCSEQ): written only when a track's is on; read back clamped (none: OFF). Kept out of
 * tsp_pack / tsp_restore (noinline): the flash */
static __attribute__((noinline)) void tsp_pcs_put(tsp_w_t *w)
{
    for (uint32_t t = 0; t < TESSERA_TRACKS; t++)
        if (tessera.pcs[t].steps) {
            tsp_begin(w, TSP_PCSEQ, 1);
            tsp_bytes(w, tessera.pcs, sizeof tessera.pcs);
            tsp_end(w);
            return;
        }
}
static __attribute__((noinline)) void tsp_pcs_get(const uint8_t *c)
{
    memset(tessera.pcs, 0, sizeof tessera.pcs);
    for (uint32_t t = 0; c && t < TESSERA_TRACKS; t++, c += 2u + TESS_PCS_N) {
        tess_pcs_t *q = &tessera.pcs[t];
        q->steps = (uint8_t)(c[0] >= 2u && c[0] <= TESS_PCS_N ? c[0] : 0u);
        q->every = (uint8_t)(c[1] < 64u ? c[1] : 63u);
        for (uint32_t i = 0; i < TESS_PCS_N; i++) q->prog[i] = (uint8_t)(c[2u + i] <= 128u ? c[2u + i] : 0u);
    }
}
#endif
static void tsp_begin(tsp_w_t *w, uint32_t id, uint32_t ver)   /* (its length filled in by tsp_end) */
{
    tsp_byte(w, id); tsp_byte(w, ver); tsp_u16(w, 0);
    w->part = w->pos;
}
static void tsp_end(tsp_w_t *w)
{
    uint32_t len = w->pos - w->part;
    if (len > 0xFFFFu) { w->ok = 0; return; }
    w->b[w->part - 2u] = (uint8_t)len; w->b[w->part - 1u] = (uint8_t)(len >> 8);
    w->n++;
}

/* step v2, 80 bits: notes 4 x 7, kind 4 (n 0..4, 5 tie, 6 rest; +8 recorded), accent and slide 2, velocity 7, hits 8,
 * accents / recorded gate 8, chance 8, RATCH 2, NUDGE 4, the pitch accumulator 4 (-7..+7, 0 off), RATCH's high bit 1
 * (x5..x8; 0 in a record of before it), the condition 4 (SC_*; 0 in a record of before it, every pass) */
static int tsp_step_pack(uint8_t *b, const step_t *s)
{
    uint32_t pos = 0, j;
    if (s->n > 4u || s->time > ST_REST || s->vel > 127u || s->probability > 101u || s->climb == 8u || !step_acc_valid(s)) return 0;
    memset(b, 0, TSP_STEP_BYTES);
    for (j = 0; j < 4u; j++) { if (s->note[j] > 127u) return 0; proj_bits_put(b, &pos, s->note[j], 7u); }
    proj_bits_put(b, &pos, (s->time == ST_NOTE ? s->n : s->time == ST_TIE ? 5u : 6u) | (s->flags & SF_RECORDED ? 8u : 0u), 4u);
    proj_bits_put(b, &pos, s->flags & 3u, 2u);
    proj_bits_put(b, &pos, s->vel, 7u);
    proj_bits_put(b, &pos, s->hit, 8u);
    proj_bits_put(b, &pos, s->acc, 8u);
    proj_bits_put(b, &pos, s->probability, 8u);
    proj_bits_put(b, &pos, s->sub & 3u, 2u);
    proj_bits_put(b, &pos, (s->sub >> 2) & 15u, 4u);
    proj_bits_put(b, &pos, s->climb, 4u);
    proj_bits_put(b, &pos, (s->sub >> 6) & 1u, 1u);
#if TESS_OXI
    proj_bits_put(b, &pos, s->flags & SF_PRE ? 0u : step_cond(s), 4u);   /* (PRE / !PRE: TSP_STEPX's; older firmware: every pass) */
#else
    proj_bits_put(b, &pos, step_cond(s), 4u);
#endif
    return 1;
}
#if TESS_OXI
/* TSP_STEPX (Tessera MIDI): the steps with PRE / !PRE or RANDOM (core.h SF_PRE, STEP_RND), every track's and pattern's,
 * each in 3 bytes: track * NPAT + pattern, the step, its bits (1 PRE, 2 !PRE, 4 RANDOM); at most TSP_STEPX_MAX of them,
 * the part only when one step has one. Older firmware skips it: the steps play plainly (step v2 holds PRE as OFF) */
#define TSP_STEPX_MAX 512u
_Static_assert(NTRK * NPAT <= 256u && NSTEP <= 256u, "TSP_STEPX: a step's place in two bytes");
static uint32_t tsp_stepx_bits(const step_t *s)
{
    return (s->flags & SF_PRE ? 1u << (step_cond(s) & 1u) : 0u) | (s->sub & STEP_RND ? 4u : 0u);
}
static void tsp_stepx_put(tsp_w_t *w)
{
    uint32_t t, b, i, n = 0, x;
    for (t = 0; t < NTRK; t++) pattern_commit(&trk[t]);
    for (x = 0; x < 2u; x++) {
        if (x) { if (!n) return; tsp_begin(w, TSP_STEPX, 1); n = 0; }
        for (t = 0; t < NTRK; t++)
            for (b = 0; b < NPAT; b++)
                for (i = 0; i < NSTEP; i++) {
                    uint32_t v = tsp_stepx_bits(&pattern_at(t, b)->step[i]);
                    if (!v || n >= TSP_STEPX_MAX) continue;
                    n++;
                    if (x) { tsp_byte(w, t * NPAT + b); tsp_byte(w, i); tsp_byte(w, v); }
                }
    }
    tsp_end(w);
}
#endif
static int tsp_step_unpack(step_t *s, const uint8_t *b)
{
    uint32_t pos = 0, j, meta, r;
    memset(s, 0, sizeof *s);
    for (j = 0; j < 4u; j++) s->note[j] = (uint8_t)proj_bits_get(b, &pos, 7u);
    meta = proj_bits_get(b, &pos, 4u);
    s->n = (meta & 7u) < 5u ? (uint8_t)(meta & 7u) : 0u;
    s->time = (meta & 7u) < 5u ? ST_NOTE : (meta & 7u) == 5u ? ST_TIE : ST_REST;
    s->flags = (uint8_t)(proj_bits_get(b, &pos, 2u) | (meta & 8u ? SF_RECORDED : 0u));
    s->vel = (uint8_t)proj_bits_get(b, &pos, 7u);
    s->hit = (uint8_t)proj_bits_get(b, &pos, 8u);
    s->acc = (uint8_t)proj_bits_get(b, &pos, 8u);
    s->probability = (uint8_t)proj_bits_get(b, &pos, 8u);
    r = proj_bits_get(b, &pos, 2u);
    s->sub = (uint8_t)(r | proj_bits_get(b, &pos, 4u) << 2);
    s->climb = (uint8_t)proj_bits_get(b, &pos, 4u);
    s->sub |= (uint8_t)(proj_bits_get(b, &pos, 1u) << 6);
    step_set_cond(s, proj_bits_get(b, &pos, 4u));
    return (meta & 7u) < 7u && s->probability <= 101u && s->climb != 8u && step_acc_valid(s);
}

#if CORE_TRACKS > 4
#define TSP_CHAIN_PATS (CHAIN_ROWS * PROJ_NTRK)  /* the song chain's patterns in a .tsp: each row's tracks 1..4 */
#define TSP_SDIR_BYTES (PROJ_NTRK * NPAT)        /* each pattern's DIR in a .tsp: tracks 1..4 (pattern_dir's first rows) */
#else
#define TSP_CHAIN_PATS sizeof chain_patterns
#define TSP_SDIR_BYTES sizeof pattern_dir
#endif
/* the timed notes: the 32 owners' counts (11 bits each, as FUN's directory), then each note in 8 bytes */
static int tsp_rec_put(tsp_w_t *w, const project_t *q)
{
    uint8_t dir[PROJ_REC_DIR_BYTES];
    uint32_t owner, i, d;
    memset(dir, 0, sizeof dir);
    for (owner = 0; owner < PROJ_NTRK * NPAT; owner++) {
        uint32_t count = 0;
        for (i = 0; i < RECORD_MAX; i++) count += q->recording[i].vel && (q->recording[i].owner & REC_OWNER_MASK) == owner;
        d = owner * 11u;
        proj_bits_put(dir, &d, count, 11u);
    }
    tsp_bytes(w, dir, sizeof dir);
    for (owner = 0; owner < PROJ_NTRK * NPAT; owner++)
        for (i = 0; i < RECORD_MAX; i++) {
            const recorded_note_t *r = &q->recording[i];
            uint8_t v[8];
            uint32_t pos = 0;
            if (!r->vel || (r->owner & REC_OWNER_MASK) != owner) continue;
            if (!recording_valid(r)) return 0;
            memset(v, 0, sizeof v);
            proj_bits_put(v, &pos, r->on, 16); proj_bits_put(v, &pos, r->duration, 16);
            proj_bits_put(v, &pos, r->note, 7); proj_bits_put(v, &pos, r->vel, 7);
            proj_bits_put(v, &pos, r->step, 8); proj_bits_put(v, &pos, REC_EXP(*r), 3);
            proj_bits_put(v, &pos, (uint32_t)(r->pitch + 24), 6); proj_bits_put(v, &pos, REC_HITLEN(*r), 1);
            tsp_bytes(w, v, sizeof v);
        }
    return 1;
}
static int tsp_rec_get(project_t *q, const uint8_t *b, uint32_t len)
{
    uint32_t owner, i, at = 0, d;
    const uint8_t *v = b + PROJ_REC_DIR_BYTES;
    if (len < PROJ_REC_DIR_BYTES) return 0;
    for (owner = 0; owner < PROJ_NTRK * NPAT; owner++) {
        d = owner * 11u;
        uint32_t count = proj_bits_get(b, &d, 11u);
        if (count > RECORD_MAX - at || PROJ_REC_DIR_BYTES + (at + count) * 8u > len) return 0;
        for (i = 0; i < count; i++, at++, v += 8) {
            recorded_note_t *r = &q->recording[at];
            uint32_t pos = 0;
            r->on = (uint16_t)proj_bits_get(v, &pos, 16); r->duration = (uint16_t)proj_bits_get(v, &pos, 16);
            r->note = (uint8_t)proj_bits_get(v, &pos, 7); r->vel = (uint8_t)proj_bits_get(v, &pos, 7);
#if CORE_TRACKS > 4
            r->step = (uint8_t)proj_bits_get(v, &pos, 8); r->owner = (uint8_t)owner; r->length = (uint8_t)(proj_bits_get(v, &pos, 3) << 1);
            r->pitch = (int8_t)((int32_t)proj_bits_get(v, &pos, 6) - 24); r->length |= (uint8_t)proj_bits_get(v, &pos, 1);
#else
            r->step = (uint8_t)proj_bits_get(v, &pos, 8); r->owner = (uint8_t)(owner | proj_bits_get(v, &pos, 3) << 5);
            r->pitch = (int8_t)((int32_t)proj_bits_get(v, &pos, 6) - 24); r->length = (uint8_t)proj_bits_get(v, &pos, 1);
#endif
            if (!r->vel || !recording_valid(r)) return 0;
        }
    }
    return PROJ_REC_DIR_BYTES + at * 8u == len;
}

/* the highest Tessera block version this build knows: its own (tessera_pk_bytes: 0 past it) */
static uint32_t tsp_tess_ver(void)
{
    uint32_t v = 1;
    while (tessera_pk_bytes(v + 1u)) v++;
    return v;
}

/* q (and, with runtime, the live patterns, song chain, motion tags, generators and cords) -> raw; its length, 0 when q
 * holds a value no field can take. runtime commits each track's current pattern first, as saving always did */
#if CORE_TRACKS > 4
#define TSP_XTRK 0xC0u                                  /* (tracks 5..8: TSP_KEEP's first, ROADMAP's claim) */
#if CORE_XPID
#define TSP_XPID 0xC3u                                  /* (a front end's own settings: TSP_KEEP's, ROADMAP's claim) */
#endif
#if TESS_KIT_USER
#define TSP_SMPL 0xC1u                                  /* (KIT USER's pads: their settings, where their files are) */
#define TSP_SLAYR 0xC2u                                 /* (samples 6: KIT USER pads' MODE, layers 2..4's files) */
#endif
static void xtrk_put(tsp_w_t *w);                       /* (tracks 5..8: the end of this file) */
static int xtrk_read(const uint8_t *p, uint32_t len, int apply);
static void xtrk_none(void);
static uint32_t xt_ref(uint32_t v);
static uint32_t xt_src(uint32_t v);
static uint32_t xt_cord_out(const uint8_t *c);
#endif
static uint32_t tsp_pack(uint8_t *raw, const project_t *q, int runtime)
{
    tsp_w_t w = {raw, TSP_HEAD, 0, 0, 1};
    uint32_t t, b, i, f = motion_guard(), sum, magic = TSP_MAGIC;
#if CORE_TRACKS > 4
    tsp_full = 0;
#endif
    for (t = 0; t < PROJ_NTRK; t++)
        if (q->pattern[t] >= NPAT || q->t[t].engine >= NENGINES || !drum_patch_valid(&q->drum[t])) { motion_unguard(f); return 0; }
    if (!chain_valid(&q->chain) || !motion_valid(&q->motion) || P_COUNT > 255u || G_COUNT > 255u) { motion_unguard(f); return 0; }
    memset(raw, 0, TSP_HEAD);

    tsp_begin(&w, TSP_META, 1);                        /* the selected track, the format bytes, the globals */
    tsp_byte(&w, q->sel); tsp_byte(&w, q->parts); tsp_byte(&w, q->phys); tsp_byte(&w, G_COUNT);
    for (i = 0; i < G_COUNT; i++)
#if TESS_GENRE && defined(G_GROOVE)
        tsp_u16(&w, (uint16_t)(i == G_GROOVE && q->g[i] > (int16_t)TESS_GRV_OLD ? 0 : q->g[i]));   /* (a GROOVE older
                                                         * firmware lacks: none there; TSP_GENRE2 keeps it) */
#else
        tsp_u16(&w, (uint16_t)q->g[i]);
#endif
    tsp_end(&w);

    tsp_begin(&w, TSP_TRACKS, 1);                      /* each track's engine, preset and parameters by id */
    tsp_byte(&w, P_COUNT);
    for (t = 0; t < PROJ_NTRK; t++) {
        tsp_byte(&w, q->t[t].engine); tsp_byte(&w, q->t[t].preset);
        for (i = 0; i < P_COUNT; i++) tsp_u16(&w, (uint16_t)q->t[t].p[i]);
    }
    tsp_end(&w);

    tsp_begin(&w, TSP_STEPS, 1);                       /* the current pattern of each track, then all 32 patterns */
    for (t = 0; t < PROJ_NTRK; t++) tsp_byte(&w, runtime ? trk[t].pattern : q->pattern[t]);
    for (t = 0; t < PROJ_NTRK; t++) {
        uint32_t active = runtime ? trk[t].pattern : q->pattern[t];
        if (runtime) pattern_commit(&trk[t]);
        for (b = 0; b < NPAT; b++)
            for (i = 0; i < NSTEP; i++) {
                static const step_t empty = {{0}, 0, ST_REST, 0, 0, 0, 0, 0, 0, 0};
                const step_t *s = b == active ? &q->t[t].step[i] : runtime ? &pattern_at(t, b)->step[i] : &empty;
                uint8_t v[TSP_STEP_BYTES];
                if (!tsp_step_pack(v, s)) { motion_unguard(f); return 0; }
                tsp_bytes(&w, v, sizeof v);
            }
    }
    tsp_end(&w);

    tsp_begin(&w, TSP_TIMING, 1);                      /* each pattern's LEN DIV SWING GATE */
    for (t = 0; t < PROJ_NTRK; t++)
        for (b = 0; b < NPAT; b++)
            for (i = 0; i < 4u; i++) {
                uint32_t active = runtime ? trk[t].pattern : q->pattern[t];
                int16_t v = runtime ? pattern_at(t, b)->timing[i] : (b != active ? TP[P_SLEN + i].def : q->t[t].p[P_SLEN + i]);
                tsp_byte(&w, (uint8_t)v);
            }
    tsp_end(&w);

    tsp_begin(&w, TSP_SONG, 1);                        /* the song chain, each row's patterns */
    tsp_bytes(&w, &q->chain, sizeof q->chain);
#if CORE_TRACKS > 4
    for (i = 0; i < TSP_CHAIN_PATS; i++)               /* (each row's tracks 1..4) */
        tsp_byte(&w, runtime ? chain_patterns[i / PROJ_NTRK][i % PROJ_NTRK] : 0u);
#else
    if (runtime) tsp_bytes(&w, chain_patterns, sizeof chain_patterns);
    else for (i = 0; i < sizeof chain_patterns; i++) tsp_byte(&w, 0);
#endif
    tsp_end(&w);

    tsp_begin(&w, TSP_MOTION, 1);                      /* the motion, each event's pattern */
    tsp_bytes(&w, &q->motion, sizeof q->motion);
    if (runtime) tsp_bytes(&w, motion_pattern, sizeof motion_pattern);
    else for (i = 0; i < sizeof motion_pattern; i++) tsp_byte(&w, 0);
    tsp_end(&w);

    tsp_begin(&w, TSP_FM6, 1);                         /* each track's FM6 patch and function settings */
    for (t = 0; t < PROJ_NTRK; t++)
        for (i = 0; i < FM6_PACKED; i++) { if (q->fm6[t][i] > 127u) w.ok = 0; tsp_byte(&w, q->fm6[t][i]); }
    tsp_byte(&w, q->fm6_fn_ok);
    tsp_bytes(&w, q->fm6_fn, sizeof q->fm6_fn);
    tsp_end(&w);

    tsp_begin(&w, TSP_ORACLE, 1);                      /* each track's ORACLE patch (eng_oracle.c, OR_N bytes) */
    for (t = 0; t < PROJ_NTRK; t++) { if (!or_patch_ok(q->oracle[t])) w.ok = 0; tsp_bytes(&w, q->oracle[t], OR_N); }
    tsp_end(&w);

    tsp_begin(&w, TSP_DRUM, 1);                        /* each track's kit offsets */
    for (t = 0; t < PROJ_NTRK; t++) {
        uint8_t v[DRUM_WIRE_BYTES];
        drum_patch_pack(v, &q->drum[t]);
        tsp_bytes(&w, v, sizeof v);
    }
    tsp_end(&w);

    tsp_begin(&w, TSP_REC, 1);                         /* the timed notes */
    if (!tsp_rec_put(&w, q)) w.ok = 0;
    tsp_end(&w);

    tsp_begin(&w, TSP_NAME, 1);                        /* the name, 0-padded */
    {
        char n[PROJ_NAME_LEN + 1u];
        uint8_t v[PROJ_NAME_LEN];
        memset(v, 0, sizeof v);
        memcpy(v, n, proj_name_get(n, (const uint8_t *)q->name));
        tsp_bytes(&w, v, sizeof v);
    }
    tsp_end(&w);

    if (runtime) {                                     /* the generators and the cords, as they are now */
        uint8_t blk[TESSERA_PK_BYTES];
        tsp_begin(&w, TSP_TESSERA, 1);
        tsp_byte(&w, tsp_tess_ver());
#if CORE_TRACKS > 4
        tessera_pk_clip = 1;                           /* (FOLLOW TO WITH past track 4: OFF here, true in XTRK) */
        tessera_pack(blk);
        tessera_pk_clip = 0;
#else
        tessera_pack(blk);
#endif
        tsp_bytes(&w, blk, sizeof blk);
        tsp_end(&w);
        tsp_begin(&w, TSP_CORDS, 1);
        {
            uint8_t c[CORD_PK_BYTES];
            cord_pack(c);
#if CORE_TRACKS > 4
            for (i = 0; i < CORD_MAX; i++)             /* (a cord touching a track past 4: left out, kept in XTRK) */
                if (xt_cord_out(c + i * 6u)) memset(c + i * 6u, 0, 6u);
#endif
            tsp_bytes(&w, c, sizeof c);
        }
        tsp_end(&w);
        if (cord_hold_mask() & 0xFFFFu) {              /* (HOLD mods 1..16: only when one is) */
            tsp_begin(&w, TSP_MHOLD, 1);
            tsp_u16(&w, cord_hold_mask() & 0xFFFFu);
            tsp_end(&w);
        }
        if (cord_vca_mask() & 0xFFFFu) {               /* (SCALE mods of mods 1..16: only when one is) */
            tsp_begin(&w, TSP_MVCA, 1);
            tsp_u16(&w, cord_vca_mask() & 0xFFFFu);
            tsp_end(&w);
        }
#if CORE_TRACKS > 4
        if ((cord_hold_mask() | cord_vca_mask()) >> 16) {   /* (mods 17..32's HOLD, SCALE, HOLD clocks) */
            uint8_t hc[CORD_HCLK_BYTES];
            (void)cord_hold_clk_pack_at(hc, 16u);
            tsp_begin(&w, TSP_MX32, 1);
            tsp_u16(&w, cord_hold_mask() >> 16);
            tsp_u16(&w, cord_vca_mask() >> 16);
            tsp_bytes(&w, hc, sizeof hc);
            tsp_end(&w);
        }
#endif
        {
            uint8_t hc[CORD_HCLK_BYTES];
            if (cord_hold_clk_pack(hc)) {              /* (HOLD's clocks: only when one is a track's notes) */
                tsp_begin(&w, TSP_MHCLK, 1);
                tsp_bytes(&w, hc, sizeof hc);
                tsp_end(&w);
            }
        }
        if (cord_mdepth_get() < 100u) {                /* (MOD DEPTH: only when turned down) */
            tsp_begin(&w, TSP_MDEPTH, 1);
            tsp_byte(&w, cord_mdepth_get());
            tsp_end(&w);
        }
        if (cord_bus_get(0) | cord_bus_get(1) | cord_bus_get(2) | cord_bus_get(3)) {   /* (the MIX buses: only when */
            tsp_begin(&w, TSP_BUS, 1);                                                 /* one is not SUM, OFF) */
            for (uint32_t k = 0; k < 4u; k++) tsp_byte(&w, cord_bus_get(k));
            tsp_end(&w);
        }
#if TESS_BUS_CD
        if (cord_bus_get(4) | cord_bus_get(5) | cord_bus_get(6) | cord_bus_get(7)) {   /* (BUS C, D: as A, B) */
            tsp_begin(&w, TSP_BUSCD, 1);
            for (uint32_t k = 4; k < 8u; k++) tsp_byte(&w, cord_bus_get(k));
            tsp_end(&w);
        }
#endif
        tsp_begin(&w, TSP_CCN, 1);                     /* (CC OUT: each cord's CC number) */
        for (uint32_t i = 0; i < CORD_MAX; i++) tsp_byte(&w, cord_cc_num(i));   /* (past CORD_LIVE: 1) */
        tsp_end(&w);
        tsp_begin(&w, TSP_SUB, 1);                     /* (SUB: each track's SHAPE, outside the Tessera block) */
        tsp_bytes(&w, tessera.sub_shape, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_MIDI, 1);                    /* (MIDI OUT: each track's channel) */
        tsp_bytes(&w, tessera.midi_ch, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_TRANSP, 1);                  /* (MIDI OUT: each track's TRANSPOSE, + 48) */
        for (uint32_t k = 0; k < PROJ_NTRK; k++)
            tsp_byte(&w, (uint32_t)(k < TESSERA_TRACKS ? tessera.midi_tr[k] + TESS_MIDI_TR : TESS_MIDI_TR));
        tsp_end(&w);
        tsp_begin(&w, TSP_SOUND, 1);                   /* (MIDI OUT: each track's SOUND, 1 OFF) */
        for (uint32_t k = 0; k < PROJ_NTRK; k++)
            tsp_byte(&w, k < TESSERA_TRACKS ? tessera.sound_off[k] : 0u);
        tsp_end(&w);
        tsp_begin(&w, TSP_KEY, 1);                     /* (KEY LINK, the project's) */
        tsp_byte(&w, tessera.key_link);
        tsp_end(&w);
        if (tessera.qnt_own) {                         /* (QNT LINK: only when OWN, so older firmware sees none) */
            tsp_begin(&w, TSP_QLINK, 1);
            tsp_byte(&w, 1u);
            tsp_end(&w);
        }
        if (tessera.sec_pc) {                          /* (SECTION PC: only when one is ON, so older firmware sees none) */
            tsp_begin(&w, TSP_SECPC, 1);
#if CORE_TRACKS > 4
            tsp_byte(&w, tessera.sec_pc & ((1u << PROJ_NTRK) - 1u));
#else
            tsp_byte(&w, tessera.sec_pc);
#endif
            tsp_end(&w);
        }
        tsp_begin(&w, TSP_SEED, 1);                    /* (STEP as seed: each track's SOURCE, each one's KEEP) */
#if CORE_TRACKS > 4
        for (i = 0; i < PROJ_NTRK; i++) tsp_byte(&w, xt_src(tessera.sd_src[i]));   /* (past 4: OFF; KEYS: 5) */
#else
        tsp_bytes(&w, tessera.sd_src, PROJ_NTRK);
#endif
        tsp_bytes(&w, tessera.sd_keep, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_HUMAN, 1);                   /* (HUMAN TIME: each track's) */
        tsp_bytes(&w, tessera.sub_human, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_ACC, 1);                     /* (the pitch accumulator: each track's LIMIT, then MODE) */
        tsp_bytes(&w, tessera.acc_limit, PROJ_NTRK);
        tsp_bytes(&w, tessera.acc_mode, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_GRAV, 1);                    /* (STEP as seed's GRAVITY: each track's) */
        tsp_bytes(&w, tessera.sd_grav, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_HOW, 1);                     /* (STEP EVOLVE's HOW: each track's) */
        tsp_bytes(&w, tessera.sv_how, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_ENERGY, 1);                  /* (ENERGY's LEVEL, the project's, then each track's DEPTH) */
        tsp_bytes(&w, &(uint8_t){(uint8_t)(tessera.en_level + 100)}, 1);
        tsp_bytes(&w, tessera.en_depth, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_DEV, 1);                     /* (FORM's DEVELOP: each track's) */
        tsp_bytes(&w, tessera.fm_dev, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_CHAIN, 1);                   /* (form chaining: the project's, then each track's) */
        tsp_byte(&w, tessera.fc_form);
#if TESS_PHRASE_LONG
        tsp_byte(&w, tessera.fc_phrase > 2u ? 2u : tessera.fc_phrase);   /* (32, 64: 16 here, for the firmware that
                                                       * knows no more; TSP_GENRE keeps it) */
#else
        tsp_byte(&w, tessera.fc_phrase);
#endif
        tsp_byte(&w, tessera.fc_wander);
        tsp_bytes(&w, tessera.fc_rep, 4);
        tsp_bytes(&w, tessera.fc_follow, PROJ_NTRK);
        tsp_bytes(&w, tessera.fc_skip, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_ENTRY, 1);                   /* (Entries: the project's, then each track's ROLE) */
        tsp_byte(&w, tessera.et_amount);
        tsp_byte(&w, tessera.et_dwell);
        tsp_byte(&w, tessera.et_style);
        tsp_byte(&w, tessera.et_fade);
        tsp_bytes(&w, tessera.et_role, PROJ_NTRK);
        tsp_end(&w);
        tsp_begin(&w, TSP_PLAN, 1);                    /* (the piece planner: the project's) */
        tsp_byte(&w, tessera.pl_length);
        tsp_byte(&w, tessera.pl_shape);
        tsp_byte(&w, tessera.pl_peak);
        tsp_byte(&w, tessera.pl_count);
#if TESSERA_MIDI_ONLY
        tsp_byte(&w, tessera.pl_end == PL_END_NEXT ? PL_END_LOOP : tessera.pl_end);   /* (NEXT: in TSP_LFORM) */
#else
        tsp_byte(&w, tessera.pl_end);
#endif
        tsp_bytes(&w, tessera.pl_user, 8);
        tsp_end(&w);
#if TESS_LFORM
        if (tessera.lf[LF_SCF] | tessera.lf[LF_FCC] | TM_PL_NEXT) {   /* (older firmware: skipped) */
            tsp_begin(&w, TSP_LFORM, 1);
            tsp_byte(&w, tessera.lf[LF_SCF]);
            tsp_byte(&w, tessera.lf[LF_FCC]);
            tsp_byte(&w, TM_PL_NEXT);
            tsp_byte(&w, 0);
            tsp_end(&w);
        }
#endif
#if TESS_TNAMES
        for (t = 0; t < TESSERA_TRACKS && !tessera.tname[t][0]; t++)
            ;
        if (t < TESSERA_TRACKS) {                       /* (the tracks' names: only when one is named; older firmware and
                                                         * the FM-1 Synth build skip it) */
            tsp_begin(&w, TSP_TNAME, 1);
            tsp_bytes(&w, tessera.tname, sizeof tessera.tname);
            for (t = TESSERA_TRACKS * TESS_TNAME_LEN; t < TSP_TNAME_LEN; t++) tsp_byte(&w, 0);
            tsp_end(&w);
        }
#endif
#if TESSERA_MIDI_ONLY
        for (t = 0; t < TESSERA_TRACKS && !tessera.tpl[t][0]; t++)
            ;
        if (t < TESSERA_TRACKS) {                       /* (the tracks' device templates: only when one has one; older
                                                         * firmware skips it) */
            tsp_begin(&w, TSP_DTPL, 1);
            tsp_bytes(&w, tessera.tpl, sizeof tessera.tpl);
            tsp_end(&w);
        }
#endif
        if (tessera.macro[0] | tessera.macro[1] | tessera.macro[2] | tessera.macro[3]) {
            tsp_begin(&w, TSP_PERF, 1);                /* (PERF's MACROs: only when set, so older firmware sees none) */
            tsp_bytes(&w, tessera.macro, 4);
            tsp_end(&w);
        }
        if (tessera.fc_key[0] | tessera.fc_key[1]) {
            tsp_begin(&w, TSP_FKEY, 1);                /* (the CHAIN's KEY B / C, + 12: only when set, as PERF) */
            tsp_byte(&w, (uint8_t)(tessera.fc_key[0] + 12));
            tsp_byte(&w, (uint8_t)(tessera.fc_key[1] + 12));
            tsp_end(&w);
        }
        for (t = 0; t < PROJ_NTRK; t++)                     /* (TIMING's SPLIT, HOW: only when set, as PERF) */
            if (tessera.sub_split[t] | tessera.sub_split_how[t]) {
                tsp_begin(&w, TSP_SPLIT, 1);
                tsp_bytes(&w, tessera.sub_split, PROJ_NTRK);
                tsp_bytes(&w, tessera.sub_split_how, PROJ_NTRK);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < PROJ_NTRK; t++)                     /* (FOLLOW's HOW, RHYTHM: only when set, as PERF) */
            if (tessera.follow_how[t] | tessera.follow_rhy[t]) {
                tsp_begin(&w, TSP_FMODE, 1);
                tsp_bytes(&w, tessera.follow_how, PROJ_NTRK);
#if TESS_FR_KICKS
                for (uint32_t k = 0; k < PROJ_NTRK; k++) tsp_byte(&w, TESS_FR_SAVED(tessera.follow_rhy[k]));   /* (KICK:
                                                         * SOURCE here, TSP_FKICK keeps it) */
#else
                tsp_bytes(&w, tessera.follow_rhy, PROJ_NTRK);
#endif
                tsp_end(&w);
                break;
            }
        for (t = 0; t < PROJ_NTRK; t++)                     /* (PAT GEN: only when on, the patterns' slots) */
            if (tessera.pat_gen[t]) {
                tsp_begin(&w, TSP_PGEN, 1);
                tsp_bytes(&w, tessera.pat_gen, PROJ_NTRK);
                for (uint32_t k = 0; k < PROJ_NTRK; k++) tsp_bytes(&w, tessera_pg_slots(k), NPAT * TESS_PG_BYTES);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < PROJ_NTRK; t++)                     /* (MIDI OUT's DRUM MAP: only when one is not GM) */
            if (tessera.midi_dmap[t]) {
                tsp_begin(&w, TSP_DMAP, 1);
                tsp_bytes(&w, tessera.midi_dmap, PROJ_NTRK);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < PROJ_NTRK; t++)                     /* (Entries' ORDER: only when set, as PERF) */
            if (tessera.et_order[t]) {
                tsp_begin(&w, TSP_EORDER, 1);
                tsp_bytes(&w, tessera.et_order, PROJ_NTRK);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < PROJ_NTRK * NPAT; t++)              /* (DIR: only when a pattern is not FWD) */
            if (pattern_dir[t / NPAT][t % NPAT]) {
                tsp_begin(&w, TSP_SDIR, 1);
                tsp_bytes(&w, pattern_dir, TSP_SDIR_BYTES);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < PROJ_NTRK; t++)                     /* (CHORD's MOVE: only when one moves) */
            if (tessera.ch_when[t]) {
                tsp_begin(&w, TSP_CHMOVE, 1);
#if CORE_TRACKS > 4
                tsp_bytes(&w, tessera.ch_when, PROJ_NTRK);
#if TESS_CH_NOTES
                for (uint32_t k = 0; k < PROJ_NTRK; k++)   /* (NOTES, STEPS: +1 ST here; TSP_CHOFS, TSP_CHSTEP) */
                    tsp_byte(&w, tessera.ch_by[k] >= TESS_CB_NOTES ? TESS_CB_UP1 : tessera.ch_by[k]);
#else
                tsp_bytes(&w, tessera.ch_by, PROJ_NTRK);
#endif
#else
                tsp_bytes(&w, tessera.ch_when, 2u * PROJ_NTRK);   /* (then ch_by, next to it) */
#endif
                tsp_end(&w);
                break;
            }
        for (t = 0; t < PROJ_NTRK; t++)                     /* (CHORD's STRUM and DIR: only when one strums, as PERF) */
            if (tessera.ch_strum[t]) {
                tsp_begin(&w, TSP_STRUM, 1);
#if CORE_TRACKS > 4
                tsp_bytes(&w, tessera.ch_strum, PROJ_NTRK);
                tsp_bytes(&w, tessera.ch_sdir, PROJ_NTRK);
#else
                tsp_bytes(&w, tessera.ch_strum, 2u * PROJ_NTRK);   /* (then ch_sdir, next to it) */
#endif
                tsp_end(&w);
                break;
            }
        tsp_begin(&w, TSP_HOLD, 1);                    /* (FOLLOW's HOLD: each track's) */
#if CORE_TRACKS > 4
        for (i = 0; i < PROJ_NTRK; i++) tsp_byte(&w, xt_ref(tessera.follow_hold[i]));
#else
        tsp_bytes(&w, tessera.follow_hold, PROJ_NTRK);
#endif
        tsp_end(&w);
        if (uscale_on()) {                             /* (a USER scale playing: it, then all four) */
            tsp_begin(&w, TSP_USCALE, 1);
            tsp_byte(&w, uscale_sel);
            for (t = 0; t < USCALE_SLOTS; t++) tsp_u16(&w, uscale_mask[t]);
            tsp_end(&w);
        }
        tsp_begin(&w, TSP_TUNE, 1);                    /* (TUNE, then each user tuning: its degree count, 0 empty, */
        tsp_byte(&w, tune_sel);                        /* else its name, title and degrees as int32) */
        for (t = 0; t < TUNE_SLOTS; t++) {
            tsp_byte(&w, tune_micro[t].count);
            if (!tune_micro[t].count) continue;
            tsp_bytes(&w, tune_slot[t].name, TUNE_NAME);
            tsp_bytes(&w, tune_slot[t].title, TUNE_TITLE);
            for (i = 1; i <= tune_micro[t].count; i++) {
                tsp_u16(&w, (uint32_t)tune_slot[t].pitch[i]);
                tsp_u16(&w, (uint32_t)tune_slot[t].pitch[i] >> 16);
            }
        }
        tsp_end(&w);
#if TESS_CH_QUAL
        for (t = 0; t < TSP_CHQUAL_BYTES; t++)          /* (CHORD USER's qualities: only when one is not AUTO) */
            if (tessera.chord[t / GEN_CH_USER_N].uq[t % GEN_CH_USER_N]) {
                tsp_begin(&w, TSP_CHQUAL, 1);
                for (t = 0; t < TESSERA_TRACKS; t++) tsp_bytes(&w, tessera.chord[t].uq, GEN_CH_USER_N);
                tsp_end(&w);
                break;
            }
#endif
#if CORE_TRACKS > 4
        if (tessera.et_grid[0] | tessera.et_grid[1] | tessera.et_grid[2]) {   /* (ENTRIES' grid: only when a cell */
            tsp_begin(&w, TSP_EGRID, 1);                                     /* is not AUTO) */
            for (t = 0; t < 3u; t++) tsp_u16(&w, tessera.et_grid[t]);
            tsp_end(&w);
        }
        for (t = 0; t < sizeof tessera.et_parts && !(&tessera.et_parts[0][0])[t]; t++)
            ;
        if (t < sizeof tessera.et_parts) {             /* (ENTRIES' drum-part mutes: only when one is out; older
                                                        * firmware and the FM-1 Synth build skip it) */
            tsp_begin(&w, TSP_EPART, 1);
            tsp_bytes(&w, tessera.et_parts, sizeof tessera.et_parts);
            tsp_end(&w);
        }
        for (t = 0; t < 3u * TESSERA_TRACKS && !tessera.et_bars[t / TESSERA_TRACKS][t % TESSERA_TRACKS]; t++)
            ;
        if (t < 3u * TESSERA_TRACKS) {                 /* (the bar moves: only when one is out; older firmware and the
                                                        * FM-1 Synth build skip it) */
            tsp_begin(&w, TSP_EBARS, 1);
            for (t = 0; t < 3u * TESSERA_TRACKS; t++) tsp_u16(&w, tessera.et_bars[t / TESSERA_TRACKS][t % TESSERA_TRACKS]);
            tsp_end(&w);
        }
        if (tessera.et_throw || tessera.mv_amount != 50u || tessera.mv_style) {   /* (the dub extras: only when one is
                                                         * not its default; older firmware and the FM-1 Synth build
                                                         * skip it) */
            tsp_begin(&w, TSP_DUBX, 1);
            tsp_byte(&w, tessera.et_throw);
            tsp_byte(&w, tessera.mv_amount == 50u ? 0u : tessera.mv_amount + 1u);   /* (MOVES + 1; 0 the default, 50) */
            tsp_byte(&w, tessera.mv_style);
            tsp_byte(&w, 0);
            tsp_end(&w);
        }
#endif
#if TESS_CH_RHY
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (CHORD RHYTHM: only when a track's is not EVEN) */
            if (tessera.chord[t].rhy) {
                tsp_begin(&w, TSP_CHRD, 1);
                for (t = 0; t < TESSERA_TRACKS; t++) tsp_byte(&w, tessera.chord[t].rhy);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_CHOPS
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (CHORD HIT's chops: only when a track has one) */
            if (tessera.chord[t].hit == GEN_CH_DOUBLE || tessera.chord[t].hit == GEN_CH_BUBBLE) {
                tsp_begin(&w, TSP_CHOP, 1);
                for (t = 0; t < TESSERA_TRACKS; t++) {
                    uint8_t h = tessera.chord[t].hit == GEN_CH_DOUBLE || tessera.chord[t].hit == GEN_CH_BUBBLE ?
                                tessera.chord[t].hit : 0u;   /* (STAB: 0, TSP_GENRE2 its own) */
                    tsp_bytes(&w, &h, 1);
                }
                tsp_end(&w);
                break;
            }
#endif
#if TESS_FR_KICKS
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (FOLLOW RHYTHM KICK: only when a track has it; 1 a track) */
            if (tessera.follow_rhy[t] == TESS_FR_KICK) {
                tsp_begin(&w, TSP_FKICK, 1);
                for (t = 0; t < TESSERA_TRACKS; t++) tsp_byte(&w, tessera.follow_rhy[t] == TESS_FR_KICK);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_CH_NOTES
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (MOVE BY NOTES: only when one is set) */
            if (tessera.ch_by[t] == TESS_CB_NOTES || tessera.ch_odeg[t] || tessera.ch_ofs[t][0] | tessera.ch_ofs[t][1] |
                tessera.ch_ofs[t][2] | tessera.ch_ofs[t][3]) {
                uint32_t k, j;
                tsp_begin(&w, TSP_CHOFS, 1);
                for (k = 0; k < TESSERA_TRACKS; k++) tsp_byte(&w, tessera.ch_by[k] == TESS_CB_NOTES);
                tsp_bytes(&w, tessera.ch_odeg, TESSERA_TRACKS);
                for (k = 0; k < TESSERA_TRACKS; k++)
                    for (j = 0; j < 4u; j++) tsp_byte(&w, (uint32_t)(tessera.ch_ofs[k][j] + 12));
                tsp_end(&w);
                break;
            }
        for (t = 0; t < TESSERA_TRACKS; t++) {         /* (MOVE BY STEPS: only when one is set) */
            uint32_t k, j, any = tessera.ch_by[t] == TESS_CB_STEPS ||
                                 (tessera.ch_slen[t] && tessera.ch_slen[t] != TESS_CH_SDEF);
            for (j = 0; j < TESS_CH_SLEN; j++) any |= tessera.ch_stp[t][j] != 0;
            if (any) {
                tsp_begin(&w, TSP_CHSTEP, 1);
                for (k = 0; k < TESSERA_TRACKS; k++) tsp_byte(&w, tessera.ch_by[k] == TESS_CB_STEPS);
                for (k = 0; k < TESSERA_TRACKS; k++)
                    tsp_byte(&w, tessera.ch_slen[k] ? tessera.ch_slen[k] : TESS_CH_SDEF);
                for (k = 0; k < TESSERA_TRACKS; k++)
                    for (j = 0; j < TESS_CH_SLEN; j++) tsp_byte(&w, (uint32_t)(tessera.ch_stp[k][j] + 12));
                tsp_end(&w);
                break;
            }
        }
#endif
#if TESS_MIDI_FX
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (Tessera MIDI's voices: only when a track has one) */
            if (tessera.ch_spread[t] | tessera.ch_bass[t] | tessera.ch_rr[t] | tessera.ch_rrn[t] | tessera.ch_bassch[t]) {
                tsp_begin(&w, TSP_TMVOX, 1);
                tsp_bytes(&w, tessera.ch_spread, TESSERA_TRACKS);
                tsp_bytes(&w, tessera.ch_bass, TESSERA_TRACKS);
                tsp_bytes(&w, tessera.ch_rr, TESSERA_TRACKS);
                tsp_bytes(&w, tessera.ch_rrn, TESSERA_TRACKS);
                tsp_bytes(&w, tessera.ch_bassch, TESSERA_TRACKS);
                tsp_end(&w);
                break;
            }
#if !TESSERA_MIDI_ONLY
        for (t = 0; t < sizeof tessera.rt; t++)        /* (the routing: only when one is set; no CC map, its bytes 0) */
            if ((&tessera.rt[0].port)[t]) {
                tsp_begin(&w, TSP_ROUTE, 1);
                tsp_bytes(&w, &tessera.rt[0].port, sizeof tessera.rt);
                for (t = 0; t < 3u * CORD_MAX; t++) tsp_byte(&w, 0);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < sizeof tessera.md_cc + sizeof tessera.md_fine + sizeof tessera.md_gate; t++)   /* (FX > MODULAR: only
                                                         * when one is set) */
            if (t < sizeof tessera.md_cc ? (&tessera.md_cc[0][0])[t] : t < sizeof tessera.md_cc + sizeof tessera.md_fine ?
                tessera.md_fine[t - sizeof tessera.md_cc] : tessera.md_gate[t - sizeof tessera.md_cc - sizeof tessera.md_fine]) {
                tsp_begin(&w, TSP_MODX, 1);
                tsp_bytes(&w, tessera.md_cc, sizeof tessera.md_cc);
                tsp_bytes(&w, tessera.md_fine, sizeof tessera.md_fine);
                tsp_bytes(&w, tessera.md_gate, sizeof tessera.md_gate);
                tsp_end(&w);
                break;
            }
        if (tessera.sc_set | tessera.sc_xset | tessera.sc_x | tessera.sc_a | tessera.sc_b) {   /* (the scenes: only when
                                                         * one is stored or picked) */
            tsp_begin(&w, TSP_SCENEC, 1);
            tsp_bytes(&w, &tessera.sc_a, 4u);
            tsp_bytes(&w, tessera.sc_ex, sizeof tessera.sc_ex);
            tsp_bytes(&w, tessera.sc_mc, sizeof tessera.sc_mc);
            tsp_bytes(&w, &tessera.sc_xset, 1u);
            tsp_end(&w);
        }
#endif
#endif
#if TESS_ARP_X
        for (t = 0; t < sizeof tessera.ar; t++)        /* (the arp's: only when one is set) */
            if ((&tessera.ar[0].fast)[t]) {
                static const uint8_t ZERO[37];
                tsp_begin(&w, TSP_ARP, 1);
                tsp_bytes(&w, &tessera.ar[0].fast, sizeof tessera.ar);
                for (t = TESSERA_TRACKS; t < 8u; t++) tsp_bytes(&w, ZERO, sizeof ZERO);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (INTERVAL: only when one track has one) */
            if (tessera.ar_iv[t]) {
                tsp_begin(&w, TSP_ARPIV, 1);
                for (t = 0; t < TSP_ARPIV_LEN; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.ar_iv[t] : 0u);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_CH_SQ
        for (t = 0; t < TESSERA_TRACKS * TESS_CH_SLEN; t++)   /* (the steps' types, inversions: only when one is set) */
            if (tessera.ch_sq[t / TESS_CH_SLEN][t % TESS_CH_SLEN]) {
                tsp_begin(&w, TSP_CHSQI, 1);
                tsp_bytes(&w, &tessera.ch_sq[0][0], TESSERA_TRACKS * TESS_CH_SLEN);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_DLANES
        for (t = 0; t < sizeof tessera.dl; t++)        /* (the drum lanes: only when one is set) */
            if ((&tessera.dl[0][0].note)[t]) {
                static const uint8_t ZERO[80];
                tsp_begin(&w, TSP_DLANE, 1);
                tsp_bytes(&w, &tessera.dl[0][0].note, sizeof tessera.dl);
                for (t = TESSERA_TRACKS; t < 8u; t++) tsp_bytes(&w, ZERO, sizeof ZERO);
                tsp_end(&w);
                break;
            }
#endif
#if TESSERA_MIDI_ONLY
        for (t = 0; t < sizeof tessera.rt + CORD_MAX; t++)   /* (the routing and the CC map: only when one is set) */
            if (t < sizeof tessera.rt ? (&tessera.rt[0].port)[t] : cord_cct[t - sizeof tessera.rt] |
                                        cord_cch[t - sizeof tessera.rt] | cord_cnm[t - sizeof tessera.rt]) {
                tsp_begin(&w, TSP_ROUTE, 1);
                tsp_bytes(&w, &tessera.rt[0].port, sizeof tessera.rt);
                tsp_bytes(&w, cord_cct, CORD_MAX);
                tsp_bytes(&w, cord_cch, CORD_MAX);
                tsp_bytes(&w, cord_cnm, CORD_MAX);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < sizeof tessera.crow; t++)      /* (crow's: only when one is set) */
            if (((const uint8_t *)&tessera.crow)[t]) {
                tsp_begin(&w, TSP_CROW, 1);
                tsp_bytes(&w, &tessera.crow, sizeof tessera.crow);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < sizeof tessera.ii; t++)        /* (crow ii's: only when one is set) */
            if (((const uint8_t *)&tessera.ii)[t]) {
                tsp_begin(&w, TSP_CROWII, 1);
                tsp_bytes(&w, &tessera.ii, sizeof tessera.ii);
                tsp_end(&w);
                break;
            }
        for (t = 0; t < sizeof tessera.crt; t++)       /* (crow's outputs tuned: only when one is; little-endian, as the
                                                         * targets all are) */
            if (((const uint8_t *)&tessera.crt)[t]) {
                tsp_begin(&w, TSP_CRTUNE, 1);
                tsp_bytes(&w, &tessera.crt, sizeof tessera.crt);
                tsp_end(&w);
                break;
            }
        tsp_pcs_put(&w);                               /* (PC SEQ: only when a track's is on) */
        for (t = 0; t < sizeof tessera.md_cc + sizeof tessera.md_fine + sizeof tessera.md_gate; t++)   /* (FX > MODULAR: only
                                                         * when one is set) */
            if (t < sizeof tessera.md_cc ? (&tessera.md_cc[0][0])[t] : t < sizeof tessera.md_cc + sizeof tessera.md_fine ?
                tessera.md_fine[t - sizeof tessera.md_cc] : tessera.md_gate[t - sizeof tessera.md_cc - sizeof tessera.md_fine]) {
                tsp_begin(&w, TSP_MODX, 1);
                tsp_bytes(&w, tessera.md_cc, sizeof tessera.md_cc);
                tsp_bytes(&w, tessera.md_fine, sizeof tessera.md_fine);
                tsp_bytes(&w, tessera.md_gate, sizeof tessera.md_gate);
                tsp_end(&w);
                break;
            }
        if (tessera.sc_set) {                          /* (the scenes: only when one is stored) */
            tsp_begin(&w, TSP_SCENE, 1);
            tsp_bytes(&w, tessera.sc, sizeof tessera.sc);
            tsp_bytes(&w, &tessera.sc_a, 4u);
            tsp_end(&w);
        }
        if (tessera.sc_xset) {                         /* (their other values: only when one holds them) */
            tsp_begin(&w, TSP_SCENEX, 1);
            tsp_bytes(&w, tessera.sc_ex, sizeof tessera.sc_ex);
            tsp_bytes(&w, &tessera.sc_xset, 1u);
            tsp_end(&w);
        }
        for (t = 0; t < sizeof tessera.dx; t++)        /* (the extra drum pads: only when one is set) */
            if ((&tessera.dx[0][0].in)[t]) {
                tsp_begin(&w, TSP_DXTRA, 1);
                tsp_bytes(&w, &tessera.dx[0][0].in, sizeof tessera.dx);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_OXI
        tsp_stepx_put(&w);                             /* (the steps' PRE and RANDOM: only when one has one) */
#endif
#if GEN_CS_PLANET
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (CONSTELLATION PLANET: only when a track's is on) */
            if (tessera.constel[t].planet) {
                tsp_begin(&w, TSP_CSPLN, 1);
                for (t = 0; t < TSP_CSPLN_LEN; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.constel[t].planet : 0u);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_GEN_FIT
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (LANE, RANGE: only when one track has one) */
            if (tessera.gn_lane[t] | tessera.gn_range[t]) {
                tsp_begin(&w, TSP_GFIT, 1);
                tsp_bytes(&w, tessera.gn_lane, TESSERA_TRACKS);
                tsp_bytes(&w, tessera.gn_range, TESSERA_TRACKS);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_GENRE
        {                                               /* (the genre tools: only when one is set) */
            uint32_t any = tessera.bd_into | (tessera.fc_phrase > 2u);
            for (t = 0; t < TESSERA_TRACKS; t++) any |= tessera.follow_rhy[t] > TESS_FR_KICK;
            if (any) {
                tsp_begin(&w, TSP_GENRE, 1);
                tsp_byte(&w, tessera.bd_into), tsp_byte(&w, tessera.bd_bars);
                tsp_byte(&w, tessera.bd_roll), tsp_byte(&w, tessera.bd_cut);
                tsp_byte(&w, tessera.fc_phrase);
                for (t = 0; t < TESSERA_TRACKS; t++)
                    tsp_byte(&w, tessera.follow_rhy[t] > TESS_FR_KICK ? tessera.follow_rhy[t] - TESS_FR_KICK : 0u);
                tsp_end(&w);
            }
        }
#if TESS_GENRE2
        {                                               /* (genre tools 6 and 8: only when one is set) */
            uint32_t any = TESS_GRV_NOW() > TESS_GRV_OLD || tessera.grv_amt != 100u;
            for (t = 0; t < TESSERA_TRACKS; t++)
                any |= tessera.hat_roll[t] | tessera.ecc[t] | tessera.e_loud[t] | (tessera.chord[t].hit == GEN_CH_STAB) |
                       (tessera.ecc_open[t] != TESS_ECC_OPEN0) | (tessera.ecc_step[t] != TESS_ECC_STEP0);
            if (any) {
                tsp_begin(&w, TSP_GENRE2, 1);
                tsp_byte(&w, TESS_GRV_NOW()), tsp_byte(&w, tessera.grv_amt);
                for (t = 0; t < 8u; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.hat_roll[t] : 0u);
                for (t = 0; t < 8u; t++) tsp_byte(&w, t < TESSERA_TRACKS && tessera.chord[t].hit == GEN_CH_STAB);
                for (t = 0; t < 8u; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.ecc[t] : 0u);
                for (t = 0; t < 8u; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.ecc_open[t] : TESS_ECC_OPEN0);
                for (t = 0; t < 8u; t++) tsp_byte(&w, (uint32_t)(64 + (t < TESSERA_TRACKS ? tessera.ecc_step[t] : TESS_ECC_STEP0)));
                for (t = 0; t < 8u; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.e_loud[t] : 0u);
                tsp_end(&w);
            }
        }
#endif
#endif
#if TESS_INPUT
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (INPUT: only when one track takes it) */
            if (tessera.in_lvl[t]) {
                tsp_begin(&w, TSP_INPUT, 1);
                for (t = 0; t < 8u; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.in_lvl[t] : 0u);
                for (t = 0; t < 8u; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.in_src[t] : 0u);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_STAGES
        if (tessera.stg_n) {                            /* (STAGES: only when it is on) */
            tsp_begin(&w, TSP_STAGES, 1);
            tsp_byte(&w, tessera.stg_n), tsp_byte(&w, tessera.stg_every);
            tsp_bytes(&w, tessera.stg_val, TESS_STG_N);
            tsp_end(&w);
        }
#endif
#if TESS_BREATH
        if (tessera.bre_len) {                           /* (BREATH: only when it is on) */
            tsp_begin(&w, TSP_BREATH, 1);
            tsp_byte(&w, tessera.bre_len), tsp_byte(&w, tessera.bre_in), tsp_byte(&w, tessera.bre_hold);
            tsp_byte(&w, tessera.bre_depth);
            tsp_end(&w);
        }
#if TESSERA_MIDI_ONLY
        for (t = 0; t < TESSERA_TRACKS && !tessera.refresh[t]; t++) {}
        if (t < TESSERA_TRACKS) {                       /* (REFRESH: only when a track has it) */
            tsp_begin(&w, TSP_REFRESH, 1);
            for (t = 0; t < 8u; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.refresh[t] : 0u);
            tsp_end(&w);
        }
#endif
#endif
#if TESS_ET_REL
        for (t = 0; t < TESSERA_TRACKS && !tessera.et_rel[t]; t++) {}
        if (t < TESSERA_TRACKS) {                       /* (RELATE: only when a track has it) */
            tsp_begin(&w, TSP_EREL, 1);
            for (t = 0; t < 8u; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.et_rel[t] : 0u);
            tsp_end(&w);
        }
#endif
#if TESS_BREATH
        for (t = 0; t < TESSERA_TRACKS && !(tessera.rl_room[t] | tessera.rl_gaps[t] | tessera.rl_avoid[t]); t++) {}
        if (t < TESSERA_TRACKS) {                       /* (Make room, Fill gaps, Keep out: only when one is set) */
            tsp_begin(&w, TSP_TRREL, 1);
            for (t = 0; t < 24u; t++) {
                uint32_t k = t % 8u;
                const uint8_t *a = t < 8u ? tessera.rl_room : t < 16u ? tessera.rl_gaps : tessera.rl_avoid;
                tsp_byte(&w, k < TESSERA_TRACKS ? a[k] : 0u);
            }
            tsp_end(&w);
        }
#endif
#if TESS_KIT_FROM
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (KIT FROM: only when one track has one) */
            if (tessera.kit_from[t]) {
                tsp_begin(&w, TSP_KFROM, 1);
                for (t = 0; t < TSP_KFROM_LEN; t++) tsp_byte(&w, t < TESSERA_TRACKS ? tessera.kit_from[t] : 0u);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_FLOURISH
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (FLOURISH: only when one track has one) */
            if (tessera.fl_where[t]) {
                tsp_begin(&w, TSP_FLOUR, 1);
                tsp_bytes(&w, tessera.fl_where, TESSERA_TRACKS);
                tsp_bytes(&w, tessera.fl_what, TESSERA_TRACKS);
                tsp_bytes(&w, tessera.fl_heat, TESSERA_TRACKS);
                tsp_end(&w);
                break;
            }
#endif
#if TESS_ATLAS_BANKS
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (ATLAS's BANKs: only when one is not ALL) */
            if (tessera.grids[t].bank) {
                tsp_begin(&w, TSP_ABANK, 1);
                for (t = 0; t < TESSERA_TRACKS; t++) tsp_bytes(&w, &tessera.grids[t].bank, 1);
                tsp_end(&w);
                break;
            }
#endif
#if CORE_TRACKS > 4
        xtrk_put(&w);                                  /* (tracks 5..8, and 1..4's references past 4) */
#endif
#if CORE_XPID
        if (xpid_save_hook) {                           /* (the front end's own settings: only when it has some) */
            static uint16_t pid[XPID_MAX];
            static int16_t val[XPID_MAX];
            uint32_t i, n = xpid_save_hook(pid, val, XPID_MAX);
            if (n > XPID_MAX) n = XPID_MAX;
            if (n) {
                tsp_begin(&w, TSP_XPID, 1);
                for (i = 0; i < n; i++) tsp_u16(&w, pid[i]), tsp_u16(&w, (uint16_t)val[i]);
                tsp_end(&w);
            }
        }
#endif
#if TESS_KIT_USER
        {   /* KIT USER's pads (eng_drum.c kpad_entry): only those holding something; none: no part */
            uint8_t e[KPAD_ENTRY];
            uint32_t i, n;
            for (i = n = 0; i < NTRK * DV_NLANE; i++) n += kpad_entry(i, e) != 0;
            if (n) {
                tsp_begin(&w, TSP_SMPL, 1);
                tsp_byte(&w, 1); tsp_byte(&w, n);
                for (i = 0; i < NTRK * DV_NLANE; i++) {
                    uint32_t k = kpad_entry(i, e);
                    if (k) tsp_bytes(&w, e, k);
                }
                tsp_end(&w);
            }
        }
        {   /* samples 6: the pads' MODE and layers (eng_drum.c kslay_entry): only those with something; none: no part.
             * Older builds keep it as it is (the kept range) and play the first file */
            uint8_t e[KSLAY_ENTRY];
            uint32_t i, n;
            for (i = n = 0; i < NTRK * DV_NLANE; i++) n += kslay_entry(i, e) != 0;
            if (n) {
                tsp_begin(&w, TSP_SLAYR, 1);
                tsp_byte(&w, 1); tsp_byte(&w, n);
                for (i = 0; i < NTRK * DV_NLANE; i++) {
                    uint32_t k = kslay_entry(i, e);
                    if (k) tsp_bytes(&w, e, k);
                }
                tsp_end(&w);
            }
        }
#endif
    }
    motion_unguard(f);
    if (!w.ok) return 0;
    memcpy(raw, &magic, 4); memcpy(raw + 4, &(uint32_t){w.pos + 4u}, 4);
    raw[8] = (uint8_t)w.n; raw[9] = (uint8_t)(w.n >> 8);
    sum = proj_hash(raw, w.pos);
    memcpy(raw + w.pos, &sum, 4);
    return w.pos + 4u;
}

/* ---- reading */
static struct { uint32_t at[TSP_PARTS], len[TSP_PARTS]; uint8_t ver[TSP_PARTS]; } tsp_seen;   /* the record tsp_valid read */
static uint32_t tsp_u16_at(const uint8_t *b) { return b[0] | (uint32_t)b[1] << 8; }
/* the kept parts (TSP_KEEP.., but for a part this build reads: an 8-track build's XTRK) of the record raw (len bytes): their bytes, headers included (*n of them); move: also
 * gathered, in order, at the start of raw (the record is then gone) */
static uint32_t tsp_kept(uint8_t *raw, uint32_t len, uint32_t *n, int move)
{
    uint32_t pos = TSP_HEAD, k = 0, i, parts;
    *n = 0;
    if (len < TSP_HEAD + 4u) return 0;
    for (i = 0, parts = tsp_u16_at(raw + 8); i < parts; i++) {
        uint32_t size = 4u + tsp_u16_at(raw + pos + 2u), j;
        if (pos + 4u > len - 4u || pos + size > len - 4u) return 0;
#if CORE_TRACKS > 4 && TESS_KIT_USER && CORE_XPID
        if (raw[pos] >= TSP_KEEP && raw[pos] != TSP_XTRK && raw[pos] != TSP_SMPL && raw[pos] != TSP_SLAYR &&
            (raw[pos] != TSP_XPID || !xpid_save_hook)) {   /* (XPID: afresh when this build's front end writes it) */
#elif CORE_TRACKS > 4 && CORE_XPID
        if (raw[pos] >= TSP_KEEP && raw[pos] != TSP_XTRK && (raw[pos] != TSP_XPID || !xpid_save_hook)) {   /* (afresh) */
#elif CORE_TRACKS > 4 && TESS_KIT_USER
        if (raw[pos] >= TSP_KEEP && raw[pos] != TSP_XTRK && raw[pos] != TSP_SMPL && raw[pos] != TSP_SLAYR) {   /* (this build's own: afresh) */
#elif CORE_TRACKS > 4
        if (raw[pos] >= TSP_KEEP && raw[pos] != TSP_XTRK) {   /* (XTRK: this build's own, written afresh) */
#else
        if (raw[pos] >= TSP_KEEP) {
#endif
            if (move) for (j = 0; j < size; j++) raw[k + j] = raw[pos + j];   /* (k < pos: forward is safe) */
            k += size;
            (*n)++;
        }
        pos += size;
    }
    return k;
}

/* the TUNE part (p, len bytes; tsp_pack's): 1 a valid one; apply: TUNE and the slots from it (tune.h) */
static int tsp_tune_read(const uint8_t *p, uint32_t len, int apply)
{
    uint32_t at = 1, k, i, n;
    int32_t pitch[TUNE_DEGREES + 1u];
    if (!len || p[0] > TUNE_SLOTS) return 0;
    for (k = 0; k < TUNE_SLOTS; k++) {
        if (at >= len) return 0;
        n = p[at++];
        if (!n) continue;
        if (n > TUNE_DEGREES || at + TUNE_NAME + TUNE_TITLE + 4u * n > len) return 0;
        pitch[0] = 0;
        for (i = 1; i <= n; i++) {
            const uint8_t *v = p + at + TUNE_NAME + TUNE_TITLE + 4u * (i - 1u);
            pitch[i] = (int32_t)(v[0] | (uint32_t)v[1] << 8 | (uint32_t)v[2] << 16 | (uint32_t)v[3] << 24);
        }
        if (!tune_ok((const char *)p + at, (const char *)p + at + TUNE_NAME, n, pitch)) return 0;
        if (apply) (void)tune_put(k, (const char *)p + at, (const char *)p + at + TUNE_NAME, n, pitch);
        at += TUNE_NAME + TUNE_TITLE + 4u * n;
    }
    if (at != len) return 0;
    if (apply) tune_sel = p[0];
    return 1;
}

/* raw (len bytes) is a whole TSP1 record whose every part checks out: 1, and proj_scratch holds its project (the
 * patterns other than the current ones, the song's and motion's pattern tags, the generators and the cords stay in raw
 * for tsp_restore). 0: not one (proj_scratch then undefined) */
/* the plain parts: version 1, len bytes, the first `at` of them at most `a`, the rest at most `b` (tsp_valid) */
static const struct { uint8_t id, a, b; uint8_t at; uint16_t len; } TSP_PLAIN[] = {
    {TSP_SUB, SUB_SHAPES - 1u, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_MIDI, TESS_MIDI_OFF, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_TRANSP, 2u * TESS_MIDI_TR, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_SOUND, 1u, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_KEY, 1u, 0, 1u, 1u},
    {TSP_QLINK, 1u, 0, 1u, 1u},
    {TSP_SECPC, (1u << TESSERA_TRACKS) - 1u, 0, 1u, 1u},
    {TSP_SEED, TESS_SD_KEYS, TESS_SD_KEEPS - 1u, PROJ_NTRK, 2u * PROJ_NTRK},
    {TSP_GRAV, 100u, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_HOW, TESS_SV_HOWS - 1u, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_ENERGY, 200u, 100u, 1u, 1u + PROJ_NTRK},
    {TSP_DEV, 100u, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_PERF, 100u, 0, 4u, 4u},
    {TSP_FKEY, 24u, 0, 2u, 2u},
    {TSP_HOLD, TESSERA_TRACKS, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_SPLIT, 100u, TESS_SPLIT_HOWS - 1u, PROJ_NTRK, 2u * PROJ_NTRK},
    {TSP_FMODE, TESS_FH_COUNT - 1u, TESS_FR_COUNT - 1u, PROJ_NTRK, 2u * PROJ_NTRK},
    {TSP_DMAP, TESS_DM_COUNT - 1u, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_MHOLD, 255u, 0, 2u, 2u},
    {TSP_MVCA, 255u, 0, 2u, 2u},
#if CORE_TRACKS > 4
    {TSP_MX32, 255u, 0, 4u + CORD_HCLK_BYTES, 4u + CORD_HCLK_BYTES},
#endif
    {TSP_MHCLK, 255u, 0, CORD_HCLK_BYTES, CORD_HCLK_BYTES},
    {TSP_MDEPTH, 100u, 0, 1u, 1u},
    {TSP_SDIR, SEQ_DIRS - 1u, 0, PROJ_NTRK * NPAT, PROJ_NTRK * NPAT},
    {TSP_EORDER, ET_ORDERS - 1u, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_STRUM, TESS_STRUM_MS, TESS_STR_DIRS - 1u, PROJ_NTRK, 2u * PROJ_NTRK},
    {TSP_CHMOVE, TESS_CW_N - 1u, TESS_CB_N - 1u, PROJ_NTRK, 2u * PROJ_NTRK},
    {TSP_HUMAN, TESS_HUMAN_MS, 0, PROJ_NTRK, PROJ_NTRK},
    {TSP_ACC, TESS_ACC_LIMIT, TESS_ACC_MODES - 1u, PROJ_NTRK, 2u * PROJ_NTRK},   /* (LIMIT 0: 7) */
    {TSP_CCN, 119u, 0, CORD_MAX, CORD_MAX},
#if TESS_CH_QUAL
    {TSP_CHQUAL, CH_QMAX, 0, TSP_CHQUAL_BYTES, TSP_CHQUAL_BYTES},
#endif
#if CORE_TRACKS > 4
    {TSP_EGRID, 255u, 0, 6u, 6u},
    {TSP_EPART, 255u, 0, 3u * TESSERA_TRACKS, 3u * TESSERA_TRACKS},
    {TSP_DUBX, 255u, 255u, 0, 4u},
#if TESS_CH_RHY
    {TSP_CHRD, 255u, 255u, 0, TESSERA_TRACKS},      /* (any byte: clamped as read) */
#endif
    {TSP_EBARS, 255u, 0, 6u * TESSERA_TRACKS, 6u * TESSERA_TRACKS},                  /* (any byte: each clamped as read; the spares for later steps) */
#endif
#if TESS_ATLAS_BANKS
    {TSP_ABANK, GEN_AB_N - 1u, 0, TESSERA_TRACKS, TESSERA_TRACKS},
#endif
#if TESS_FLOURISH
    {TSP_FLOUR, 3u, 2u, 2u * TESSERA_TRACKS, 3u * TESSERA_TRACKS},   /* (WHERE, WHAT 0..3; HEAT 0..2) */
#endif
#if TESS_CHOPS
    {TSP_CHOP, GEN_CH_BUBBLE, 0, TESSERA_TRACKS, TESSERA_TRACKS},   /* (0, or DOUBLE / BUBBLE; 1..3 read as none) */
#endif
#if TESS_FR_KICKS
    {TSP_FKICK, 1u, 0, TESSERA_TRACKS, TESSERA_TRACKS},
#endif
#if TESS_CH_NOTES
    {TSP_CHOFS, 1u, 24u, 2u * TESSERA_TRACKS, 6u * TESSERA_TRACKS},   /* (NOTES, IN 0..1; offsets + 12, 0..24) */
    {TSP_CHSTEP, 1u, 24u, TESSERA_TRACKS, (2u + TESS_CH_SLEN) * TESSERA_TRACKS},   /* (STEPS 0..1; lengths 1..16
                                                                                    * and offsets + 12, 0..24) */
#endif
#if TESS_MIDI_FX
    {TSP_TMVOX, 8u, 16u, 4u * TESSERA_TRACKS, 5u * TESSERA_TRACKS},   /* (SPREAD 0..3, BASS 0..2, CH SPREAD 0..2,
                                                                      * COUNT 0 or 2..8: clamped as read; BASS CH 0..16) */
    {TSP_ROUTE, 255u, 255u, 0, TSP_ROUTE_LEN},      /* (any byte: each clamped as read) */
    {TSP_MODX, 255u, 255u, 0, sizeof tessera.md_cc + sizeof tessera.md_fine + sizeof tessera.md_gate},   /* (any byte:
                                                         * each clamped as read) */
#if !TESSERA_MIDI_ONLY
    {TSP_SCENEC, 255u, 255u, 0, TSP_SCENEC_LEN},    /* (any byte: each clamped as read) */
#endif
#endif
#if TESS_DLANES
    {TSP_DLANE, 255u, 255u, 0, TSP_DLANE_LEN},      /* (any byte: each clamped as read) */
#endif
#if TESS_ARP_X
    {TSP_ARP, 255u, 255u, 0, TSP_ARP_LEN},          /* (any byte: each clamped as read) */
#endif
#if TESS_CH_SQ
    {TSP_CHSQI, 127u, 0, TESS_CH_SLEN * TESSERA_TRACKS, TESS_CH_SLEN * TESSERA_TRACKS},   /* (a type past CH_N: AUTO) */
#endif
#if GEN_CS_PLANET
    {TSP_CSPLN, 1u, 0, TSP_CSPLN_LEN, TSP_CSPLN_LEN},
#endif
#if TESS_KIT_FROM
    {TSP_KFROM, 8u, 0, TSP_KFROM_LEN, TSP_KFROM_LEN},
#endif
#if TESS_INPUT
    {TSP_INPUT, 127u, TESS_IN_SRCS - 1u, 8u, TSP_INPUT_LEN},
#endif
#if TESS_GENRE
#if TESS_GENRE2
    {TSP_GENRE2, 255u, 255u, 0, TSP_GENRE2_LEN},   /* (any byte: each clamped as read) */
#endif
#if TESS_STAGES
    {TSP_STAGES, 255u, 255u, 0, TSP_STAGES_LEN},   /* (any byte: each clamped as read) */
#endif
#if TESS_BREATH
    {TSP_BREATH, 255u, 255u, 0, TSP_BREATH_LEN},   /* (any byte: each clamped as read) */
#if TESSERA_MIDI_ONLY
    {TSP_REFRESH, 255u, 255u, 0, 8u},              /* (any byte: each clamped as read) */
#endif
#endif
#if TESS_ET_REL
    {TSP_EREL, 255u, 255u, 0, 8u},                 /* (any byte: each clamped as read) */
#endif
#if TESS_BREATH
    {TSP_TRREL, 255u, 255u, 0, 24u},               /* (any byte: each clamped as read) */
#endif
    {TSP_GENRE, 255u, 2u, 5u, TSP_GENRE_LEN},   /* (BUILD's four and PHRASE clamped as read; FOLLOW 0..2) */   /* (T1..T8 at most; a track past this build's: OWN) */
#endif
#if TESS_ARP_X
    {TSP_ARPIV, 11u, 0, TSP_ARPIV_LEN, TSP_ARPIV_LEN},   /* (OCT, or 1..11 semitones) */
#endif
#if TESSERA_MIDI_ONLY
    {TSP_CROW, 255u, 255u, 0, sizeof tessera.crow}, /* (any byte: each clamped as read) */
    {TSP_CROWII, 255u, 255u, 0, sizeof tessera.ii}, /* (any byte: each clamped as read) */
    {TSP_CRTUNE, 255u, 255u, 0, sizeof tessera.crt},   /* (any byte: each clamped as read) */
    {TSP_PCSEQ, 255u, 255u, 0, sizeof tessera.pcs},   /* (any byte: each clamped as read) */
    {TSP_DXTRA, 255u, 255u, 0, sizeof tessera.dx},  /* (any byte: each clamped as read) */
    {TSP_SCENE, 255u, 255u, 0, sizeof tessera.sc + 4u},   /* (any byte: each clamped as read) */
    {TSP_SCENEX, 255u, 255u, 0, sizeof tessera.sc_ex + 1u},   /* (any byte: each clamped as read) */
#endif
#if TESS_LFORM
    {TSP_LFORM, 255u, 255u, 0, 4u},                 /* (any byte: each clamped as read) */
#endif
#if TESSERA_MIDI_ONLY
    {TSP_DTPL, 255u, 255u, 0, sizeof tessera.tpl},  /* (any byte: tpl_name_fix drops a name it would not take) */
#endif
#if TESS_TNAMES
    {TSP_TNAME, 255u, 255u, 0, TSP_TNAME_LEN},      /* (any byte: tess_tname_set keeps the NAME screen's set) */
#endif
#if TESS_GEN_FIT
    {TSP_GFIT, TESS_GN_LANES, TESS_GN_RANGE, TESSERA_TRACKS, 2u * TESSERA_TRACKS},   /* (LANE 0..8; RANGE 0..3) */
#endif
};
_Static_assert(PROJ_NTRK * NPAT <= 255u && CORD_MAX <= 255u && CORD_HCLK_BYTES <= 255u, "TSP_PLAIN's at: a byte");
static int tsp_plain_ok(const uint8_t *raw)
{
    for (uint32_t i = 0; i < sizeof TSP_PLAIN / sizeof TSP_PLAIN[0]; i++) {
        uint32_t id = TSP_PLAIN[i].id;
        if (!tsp_seen.at[id]) continue;
        if (tsp_seen.ver[id] != 1u || tsp_seen.len[id] != TSP_PLAIN[i].len) return 0;
        for (uint32_t k = 0; k < TSP_PLAIN[i].len; k++)
            if (raw[tsp_seen.at[id] + k] > (k < TSP_PLAIN[i].at ? TSP_PLAIN[i].a : TSP_PLAIN[i].b)) return 0;
    }
    return 1;
}
static int tsp_valid(const uint8_t *raw, uint32_t len)
{
    project_t *q = &proj_scratch;
    uint32_t magic, size, sum, n, pos = TSP_HEAD, t, b, i, np = P_COUNT;
    if (len < TSP_HEAD + 4u || len > TSP_MAX) return 0;
    memcpy(&magic, raw, 4); memcpy(&size, raw + 4, 4); memcpy(&sum, raw + len - 4u, 4);
    if (magic != TSP_MAGIC || size != len || sum != proj_hash(raw, len - 4u)) return 0;
    n = tsp_u16_at(raw + 8);
    memset(&tsp_seen, 0, sizeof tsp_seen);
    for (i = 0; i < n; i++) {                          /* the part table: every part inside the record, once */
        uint32_t id, plen;
        if (pos + 4u > len - 4u) return 0;
        id = raw[pos]; plen = tsp_u16_at(raw + pos + 2u);
        if (pos + 4u + plen > len - 4u) return 0;
        if (id && id < TSP_PARTS) {
            if (tsp_seen.at[id]) return 0;
            tsp_seen.at[id] = pos + 4u; tsp_seen.len[id] = plen; tsp_seen.ver[id] = raw[pos + 1u];
        }

        pos += 4u + plen;
    }
    if (pos != len - 4u || !tsp_plain_ok(raw)) return 0;

    memset(q, 0, sizeof *q);                           /* defaults for what a record leaves out */
    q->magic = PROJ_MAGIC; q->size = sizeof *q; q->parts = PROJ_NTRK; q->phys = PROJ_PHYS;
    for (i = 0; i < G_COUNT; i++) q->g[i] = GP[i].def;
    for (t = 0; t < PROJ_NTRK; t++) {
        q->t[t].engine = 0;
        for (i = 0; i < P_COUNT; i++) q->t[t].p[i] = param_desc_of(0, i)->def;
        for (i = 0; i < NSTEP; i++) q->t[t].step[i].time = ST_REST;
    }
    chain_defaults(&q->chain);

    if (tsp_seen.at[TSP_META] && tsp_seen.ver[TSP_META] == 1u) {
        const uint8_t *p = raw + tsp_seen.at[TSP_META];
        uint32_t ng = p[3];
        if (tsp_seen.len[TSP_META] != 4u + 2u * ng || p[0] >= PROJ_NTRK || (p[1] != 0u && p[1] != PROJ_NTRK) || p[2] > PROJ_PHYS) return 0;
        q->sel = p[0]; q->parts = p[1]; q->phys = p[2];
        for (i = 0; i < ng && i < G_COUNT; i++) q->g[i] = (int16_t)tsp_u16_at(p + 4u + 2u * i);
    }
    if (tsp_seen.at[TSP_TRACKS] && tsp_seen.ver[TSP_TRACKS] == 1u) {
        const uint8_t *p = raw + tsp_seen.at[TSP_TRACKS];
        np = p[0];
        if (np < 8u || np > P_COUNT || tsp_seen.len[TSP_TRACKS] != 1u + PROJ_NTRK * (2u + 2u * np)) return 0;
        for (t = 0, p++; t < PROJ_NTRK; t++) {
            int16_t values[P_COUNT], def[P_COUNT];
            q->t[t].engine = p[0]; q->t[t].preset = p[1];
            if (q->t[t].engine >= NENGINES) return 0;
            for (i = 0; i < np; i++) values[i] = (int16_t)tsp_u16_at(p + 2u + 2u * i);
            for (i = 0; i < P_COUNT; i++) def[i] = param_desc_of(q->t[t].engine, i)->def;
            params_by_count(q->t[t].p, values, np, def);
            p += 2u + 2u * np;
        }
    }
    if (tsp_seen.at[TSP_STEPS]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_STEPS];
        if (tsp_seen.ver[TSP_STEPS] != 1u || tsp_seen.len[TSP_STEPS] != PROJ_NTRK + PROJ_NTRK * NPAT * NSTEP * TSP_STEP_BYTES) return 0;
        for (t = 0; t < PROJ_NTRK; t++) { if (p[t] >= NPAT) return 0; q->pattern[t] = p[t]; }
        for (t = 0, p += PROJ_NTRK; t < PROJ_NTRK; t++)
            for (b = 0; b < NPAT; b++)
                for (i = 0; i < NSTEP; i++, p += TSP_STEP_BYTES) {
                    step_t s;
                    if (!tsp_step_unpack(&s, p)) return 0;
                    if (b == q->pattern[t]) q->t[t].step[i] = s;
                }
    }
    if (tsp_seen.at[TSP_TIMING]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_TIMING];
        if (tsp_seen.ver[TSP_TIMING] != 1u || tsp_seen.len[TSP_TIMING] != PROJ_NTRK * NPAT * 4u) return 0;
        for (t = 0; t < PROJ_NTRK; t++)
            for (b = 0; b < NPAT; b++)
                for (i = 0; i < 4u; i++) {
                    int16_t v = p[(t * NPAT + b) * 4u + i];
                    if (v < TP[P_SLEN + i].min || v > TP[P_SLEN + i].max) return 0;
                    if (b == q->pattern[t]) q->t[t].p[P_SLEN + i] = v;   /* (the current pattern's: the track's) */
                }
    }
    if (tsp_seen.at[TSP_SONG]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_SONG];
        if (tsp_seen.ver[TSP_SONG] != 1u || tsp_seen.len[TSP_SONG] != sizeof q->chain + TSP_CHAIN_PATS) return 0;
        memcpy(&q->chain, p, sizeof q->chain);
        if (!chain_valid(&q->chain)) return 0;
        for (i = 0; i < TSP_CHAIN_PATS; i++) if (p[sizeof q->chain + i] >= NPAT) return 0;
    }
    if (tsp_seen.at[TSP_MOTION]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_MOTION], *tag;
        if (tsp_seen.ver[TSP_MOTION] != 1u || tsp_seen.len[TSP_MOTION] != sizeof q->motion + sizeof motion_pattern) return 0;
        memcpy(&q->motion, p, sizeof q->motion);
        proj_motion_ids(&q->motion, np);
        if (!motion_valid(&q->motion)) return 0;
        tag = p + sizeof q->motion;
        for (i = 0; i < q->motion.count; i++) {          /* (an event a pattern: no two alike in one) */
            if (tag[i] >= NPAT) return 0;
            for (uint32_t j = 0; j < i; j++)
                if (tag[i] == tag[j] && q->motion.event[i].place == q->motion.event[j].place &&
                    q->motion.event[i].param == q->motion.event[j].param) return 0;
        }
    }
    if (tsp_seen.at[TSP_FM6]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_FM6];
        if (tsp_seen.ver[TSP_FM6] != 1u || tsp_seen.len[TSP_FM6] != sizeof q->fm6 + 1u + sizeof q->fm6_fn) return 0;
        for (t = 0; t < PROJ_NTRK; t++)
            for (i = 0; i < FM6_PACKED; i++) { if (p[t * FM6_PACKED + i] > 127u) return 0; q->fm6[t][i] = p[t * FM6_PACKED + i]; }
        p += sizeof q->fm6;
        q->fm6_fn_ok = p[0] ? 1u : 0u;
        memcpy(q->fm6_fn, p + 1, sizeof q->fm6_fn);
        if (q->fm6_fn_ok) for (t = 0; t < PROJ_NTRK; t++) if (!fm6_fn_ok(q->fm6_fn[t])) return 0;
    }
    if (tsp_seen.at[TSP_DRUM]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_DRUM];
        if (tsp_seen.ver[TSP_DRUM] != 1u || tsp_seen.len[TSP_DRUM] != PROJ_NTRK * DRUM_WIRE_BYTES) return 0;
        for (t = 0; t < PROJ_NTRK; t++) if (!drum_patch_unpack(&q->drum[t], p + t * DRUM_WIRE_BYTES)) return 0;
    }
    if (tsp_seen.at[TSP_REC]) {
        if (tsp_seen.ver[TSP_REC] != 1u || !tsp_rec_get(q, raw + tsp_seen.at[TSP_REC], tsp_seen.len[TSP_REC])) return 0;
    }
    if (tsp_seen.at[TSP_NAME]) {
        char nm[PROJ_NAME_LEN + 1u];
        if (tsp_seen.ver[TSP_NAME] != 1u || tsp_seen.len[TSP_NAME] != PROJ_NAME_LEN) return 0;
        memcpy(q->name, nm, proj_name_get(nm, raw + tsp_seen.at[TSP_NAME]));
    }
    if (tsp_seen.at[TSP_TESSERA]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_TESSERA];
        if (tsp_seen.ver[TSP_TESSERA] != 1u || tsp_seen.len[TSP_TESSERA] < 1u ||
            tsp_seen.len[TSP_TESSERA] != 1u + tessera_pk_bytes(p[0]) || !tessera_check(p[0], p + 1)) return 0;
    }
    q->oracle_ok = 0;                                  /* (a record of before ORACLE: each track its preset's) */
    if (tsp_seen.at[TSP_ORACLE]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_ORACLE];
        if (tsp_seen.ver[TSP_ORACLE] != 1u || tsp_seen.len[TSP_ORACLE] != PROJ_NTRK * OR_N) return 0;
        for (uint32_t k = 0; k < PROJ_NTRK; k++) { if (!or_patch_ok(p + k * OR_N)) return 0; memcpy(q->oracle[k], p + k * OR_N, OR_N); }
        q->oracle_ok = 1;
    }
    if (tsp_seen.at[TSP_TUNE] && (tsp_seen.ver[TSP_TUNE] != 1u ||
                                  !tsp_tune_read(raw + tsp_seen.at[TSP_TUNE], tsp_seen.len[TSP_TUNE], 0))) return 0;
    if (tsp_seen.at[TSP_CHAIN]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_CHAIN];
        if (tsp_seen.ver[TSP_CHAIN] != 1u || tsp_seen.len[TSP_CHAIN] != 7u + 2u * PROJ_NTRK) return 0;
        if (p[0] > 6u || p[1] > 2u || p[2] > 100u) return 0;
        for (uint32_t k = 0; k < 4u; k++) if (p[3u + k] < 1u || p[3u + k] > 8u) return 0;
        for (uint32_t k = 0; k < PROJ_NTRK; k++) if (p[7u + k] > 2u || p[7u + PROJ_NTRK + k] > 100u) return 0;
    }
    if (tsp_seen.at[TSP_ENTRY]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_ENTRY];
        if (tsp_seen.ver[TSP_ENTRY] != 1u || tsp_seen.len[TSP_ENTRY] != 4u + PROJ_NTRK) return 0;
        if (p[0] > 100u || p[1] < 1u || p[1] > 8u || p[2] > 1u || p[3] < 1u || p[3] > 4u) return 0;
        for (uint32_t k = 0; k < PROJ_NTRK; k++) if (p[4u + k] > 5u) return 0;
    }
    if (tsp_seen.at[TSP_PLAN]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_PLAN];
        if (tsp_seen.ver[TSP_PLAN] != 1u || tsp_seen.len[TSP_PLAN] != 13u) return 0;
        if (p[0] > 21u || p[1] > 9u || p[2] > 100u || p[3] < 2u || p[3] > 8u || p[4] > 3u) return 0;
        for (uint32_t k = 0; k < 8u; k++) if (p[5u + k] > 100u) return 0;
    }
    if (tsp_seen.at[TSP_PGEN]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_PGEN];
        if (tsp_seen.ver[TSP_PGEN] != 1u || tsp_seen.len[TSP_PGEN] != PROJ_NTRK * (1u + NPAT * TESS_PG_BYTES)) return 0;
        for (uint32_t k = 0; k < PROJ_NTRK; k++) {
            if (p[k] > 1u) return 0;
            for (uint32_t b = 0; b < NPAT && p[k]; b++)
                if (!tessera_pg_check(k, p + PROJ_NTRK + (k * NPAT + b) * TESS_PG_BYTES)) return 0;
        }
    }
    if (tsp_seen.at[TSP_USCALE]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_USCALE];
        if (tsp_seen.ver[TSP_USCALE] != 1u || tsp_seen.len[TSP_USCALE] != 1u + 2u * USCALE_SLOTS || !p[0] ||
            p[0] > USCALE_SLOTS) return 0;
        for (uint32_t k = 0; k < USCALE_SLOTS; k++) if (!uscale_ok(tsp_u16_at(p + 1u + 2u * k))) return 0;
    }
    if (tsp_seen.at[TSP_BUS]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_BUS];
        if (tsp_seen.ver[TSP_BUS] != 1u || tsp_seen.len[TSP_BUS] != 4u || p[0] >= CB_MODES || p[1] >= CB_LAGS ||
            p[2] >= CB_MODES || p[3] >= CB_LAGS) return 0;
    }
#if TESS_BUS_CD
    if (tsp_seen.at[TSP_BUSCD]) {                      /* (as TSP_BUS) */
        const uint8_t *p = raw + tsp_seen.at[TSP_BUSCD];
        if (tsp_seen.ver[TSP_BUSCD] != 1u || tsp_seen.len[TSP_BUSCD] != 4u || p[0] >= CB_MODES || p[1] >= CB_LAGS ||
            p[2] >= CB_MODES || p[3] >= CB_LAGS) return 0;
    }
#endif
    if (tsp_seen.at[TSP_CORDS]) {
        if (tsp_seen.ver[TSP_CORDS] != 1u || tsp_seen.len[TSP_CORDS] != CORD_PK_BYTES ||
            !cord_check(raw + tsp_seen.at[TSP_CORDS])) return 0;
    }
    q->sum = proj_sum(q);
    return proj_ok(q);
}

/* the parts tsp_restore copies as they are, n bytes to a (then n more to b); none saved: 0 (zero), else
 * tessera_reset's (saved before the part: SUB, MIDI, SOUND ON, STEP as seed OFF FREE, GRAVITY 0, HOW DRIFT,
 * DEVELOP 0, MOVE OFF +2 ST; then HOLD OFF, SPLIT off, ORDER AUTO, STRUM OFF UP, FOLLOW's SAME OWN, MACROs 0, DIR FWD, DRUM MAP GM,
 * SECTION PC OFF) */
static const struct { uint8_t id, zero; uint16_t n; uint8_t *a, *b; } TSP_COPY[] = {
    {TSP_SUB, 0, PROJ_NTRK, tessera.sub_shape, 0},
    {TSP_MIDI, 0, PROJ_NTRK, tessera.midi_ch, 0},
    {TSP_SOUND, 0, PROJ_NTRK, tessera.sound_off, 0},   /* (a record's tracks only: 5..8 keep theirs) */
    {TSP_SEED, 0, PROJ_NTRK, tessera.sd_src, tessera.sd_keep},
    {TSP_GRAV, 0, PROJ_NTRK, tessera.sd_grav, 0},
    {TSP_HOW, 0, PROJ_NTRK, tessera.sv_how, 0},
    {TSP_DEV, 0, PROJ_NTRK, tessera.fm_dev, 0},
    {TSP_PERF, 1, 4, tessera.macro, 0},
    {TSP_HOLD, 1, PROJ_NTRK, tessera.follow_hold, 0},
    {TSP_SPLIT, 1, PROJ_NTRK, tessera.sub_split, tessera.sub_split_how},
    {TSP_EORDER, 1, PROJ_NTRK, tessera.et_order, 0},
    {TSP_STRUM, 1, PROJ_NTRK, tessera.ch_strum, tessera.ch_sdir},
    {TSP_CHMOVE, 0, PROJ_NTRK, tessera.ch_when, tessera.ch_by},
    {TSP_FMODE, 1, PROJ_NTRK, tessera.follow_how, tessera.follow_rhy},
    {TSP_SDIR, 1, TSP_SDIR_BYTES, &pattern_dir[0][0], 0},
    {TSP_DMAP, 1, PROJ_NTRK, tessera.midi_dmap, 0},
    {TSP_SECPC, 1, 1, &tessera.sec_pc, 0},
};
#if TESS_OXI
/* TSP_STEPX back: after every step is in (tsp_restore, XTRK's too); a place or bits no step takes: left out */
static void tsp_stepx_get(const uint8_t *raw)
{
    const uint8_t *p = tsp_seen.at[TSP_STEPX] ? raw + tsp_seen.at[TSP_STEPX] : 0;
    uint32_t k, n = p && tsp_seen.ver[TSP_STEPX] == 1u ? tsp_seen.len[TSP_STEPX] / 3u : 0u;
    for (k = 0; k < n; k++, p += 3) {
        uint32_t t = p[0] / NPAT, b = p[0] % NPAT, i = p[1], v = p[2];
        step_t *s[2];
        if (t >= NTRK || i >= NSTEP || v > 7u || (v & 3u) == 3u) continue;
        s[0] = &pattern_at(t, b)->step[i];
        s[1] = b == trk[t].pattern ? &trk[t].step[i] : s[0];
        for (uint32_t j = 0; j < 2u; j++) {
            if (v & 3u) step_set_condx(s[j], SC_PRE + (v >> 1 & 1u));
            if (v & 4u) s[j]->sub |= STEP_RND;
        }
    }
}
#endif
/* after tsp_valid of raw and project_restore_runtime of its project: the other patterns, the song's and motion's
 * pattern tags, the generators and the cords (none in the record: OFF, none) */
/* the mods' HOLD and SCALE masks and HOLD's clocks (TSP_MHOLD, TSP_MVCA, TSP_MHCLK; an 8-track build's TSP_MX32 for mods
 * 17..32), onto the mods as loaded: after TSP_CORDS, and in an 8-track build again after XTRK (a mod reaching tracks
 * 5..8 is only there by then: its HOLD or SCALE would be lost) */
static void tsp_mod_masks(const uint8_t *raw)
{
    uint32_t hm = tsp_seen.at[TSP_MHOLD] ? tsp_u16_at(raw + tsp_seen.at[TSP_MHOLD]) : 0u,
             vm = tsp_seen.at[TSP_MVCA] ? tsp_u16_at(raw + tsp_seen.at[TSP_MVCA]) : 0u;
#if CORE_TRACKS > 4
    const uint8_t *x = tsp_seen.at[TSP_MX32] ? raw + tsp_seen.at[TSP_MX32] : 0;   /* (mods 17..32's) */
    if (x) hm |= tsp_u16_at(x) << 16, vm |= tsp_u16_at(x + 2u) << 16;
#endif
    if (hm) cord_hold_load(hm);
    if (tsp_seen.at[TSP_MHCLK]) cord_hold_clk_load(raw + tsp_seen.at[TSP_MHCLK]);   /* (after HOLD's mask) */
#if CORE_TRACKS > 4
    if (x) cord_hold_clk_load_at(x + 4u, 16u);
#endif
    if (tsp_seen.at[TSP_MVCA] || vm) cord_vca_load(vm);
}
static void tsp_restore(const uint8_t *raw)
{
    uint32_t t, b, i, f = motion_guard();
    chain_config = proj_scratch.chain;
    memset(chain_patterns, 0, sizeof chain_patterns);
    memset(motion_pattern, 0, sizeof motion_pattern);
#if CORE_TRACKS > 4
    if (tsp_seen.at[TSP_SONG])
        for (i = 0; i < TSP_CHAIN_PATS; i++)
            chain_patterns[i / PROJ_NTRK][i % PROJ_NTRK] = raw[tsp_seen.at[TSP_SONG] + sizeof proj_scratch.chain + i];
#else
    if (tsp_seen.at[TSP_SONG]) memcpy(chain_patterns, raw + tsp_seen.at[TSP_SONG] + sizeof proj_scratch.chain, sizeof chain_patterns);
#endif
    if (tsp_seen.at[TSP_MOTION]) memcpy(motion_pattern, raw + tsp_seen.at[TSP_MOTION] + sizeof proj_scratch.motion, sizeof motion_pattern);
    for (t = 0; t < PROJ_NTRK; t++) {
        trk[t].pattern = proj_scratch.pattern[t]; trk[t].pattern_next = 0xff; trk[t].pattern_gen++;
        for (b = 0; b < NPAT; b++) {
            pattern_t *p = pattern_at(t, b);
            for (i = 0; i < 4u; i++)
                p->timing[i] = tsp_seen.at[TSP_TIMING] ? raw[tsp_seen.at[TSP_TIMING] + (t * NPAT + b) * 4u + i] : TP[P_SLEN + i].def;
            if (b == trk[t].pattern) memcpy(p->step, trk[t].step, sizeof p->step);
            else if (tsp_seen.at[TSP_STEPS])
                for (i = 0; i < NSTEP; i++)
                    tsp_step_unpack(&p->step[i], raw + tsp_seen.at[TSP_STEPS] + PROJ_NTRK + ((t * NPAT + b) * NSTEP + i) * TSP_STEP_BYTES);
        }
    }
    motion_unguard(f);
    tessera_reset();                                   /* (generators OFF, no cords: a record without them) */
    if (tsp_seen.at[TSP_TESSERA]) tessera_unpack_ver(raw[tsp_seen.at[TSP_TESSERA]], raw + tsp_seen.at[TSP_TESSERA] + 1u);
    if (tsp_seen.at[TSP_CORDS]) (void)cord_unpack(raw + tsp_seen.at[TSP_CORDS]);
    tsp_mod_masks(raw);
    if (tsp_seen.at[TSP_MDEPTH]) cord_mdepth_set(raw[tsp_seen.at[TSP_MDEPTH]]);   /* (none: cord_reset's 100) */
    if (tsp_seen.at[TSP_BUS])                          /* (none: tessera_reset's SUM, OFF) */
        for (uint32_t k = 0; k < 4u; k++) cord_bus_set(k, raw[tsp_seen.at[TSP_BUS] + k]);
#if TESS_BUS_CD
    if (tsp_seen.at[TSP_BUSCD])                        /* (BUS C, D; none: SUM, OFF) */
        for (uint32_t k = 0; k < 4u; k++) cord_bus_set(4u + k, raw[tsp_seen.at[TSP_BUSCD] + k]);
#endif
    if (tsp_seen.at[TSP_CCN])                          /* (saved before CC OUT: tessera_reset's 1 each) */
        for (uint32_t i = 0; i < CORD_LIVE; i++) cord_cc_set(i, raw[tsp_seen.at[TSP_CCN] + i]);
    for (uint32_t k = 0; k < sizeof TSP_COPY / sizeof TSP_COPY[0]; k++) {   /* the parts copied as they are */
        uint32_t id = TSP_COPY[k].id, n = TSP_COPY[k].n;
        if (tsp_seen.at[id]) {
            memcpy(TSP_COPY[k].a, raw + tsp_seen.at[id], n);
            if (TSP_COPY[k].b) memcpy(TSP_COPY[k].b, raw + tsp_seen.at[id] + n, n);
        } else if (TSP_COPY[k].zero) {                 /* (saved without it: 0, as before) */
            memset(TSP_COPY[k].a, 0, n);
            if (TSP_COPY[k].b) memset(TSP_COPY[k].b, 0, n);
        }                                              /* (else tessera_reset's) */
    }
    if (tsp_seen.at[TSP_TRANSP])                       /* (saved before TRANSPOSE: tessera_reset's 0) */
        for (uint32_t k = 0; k < PROJ_NTRK; k++)   /* (the record's tracks: past them, the next part's bytes) */
            tessera.midi_tr[k] = (int8_t)((int32_t)raw[tsp_seen.at[TSP_TRANSP] + k] - TESS_MIDI_TR);
    tessera.key_link = tsp_seen.at[TSP_KEY] ? raw[tsp_seen.at[TSP_KEY]] : 0u;   /* (saved before KEY LINK: OWN) */
    tessera.qnt_own = tsp_seen.at[TSP_QLINK] ? raw[tsp_seen.at[TSP_QLINK]] : 0u;   /* (none: LINKED, one QNT) */
    if (tsp_seen.at[TSP_ENERGY]) {                     /* (saved before part 2: tessera_reset's LEVEL 0, DEPTH 100) */
        tessera.en_level = (int8_t)((int32_t)raw[tsp_seen.at[TSP_ENERGY]] - 100);
        memcpy(tessera.en_depth, raw + tsp_seen.at[TSP_ENERGY] + 1, PROJ_NTRK);
    }
    if (tsp_seen.at[TSP_CHAIN]) {                      /* (saved before form chaining: tessera_reset's OFF) */
        const uint8_t *p = raw + tsp_seen.at[TSP_CHAIN];
        tessera.fc_form = p[0]; tessera.fc_phrase = p[1]; tessera.fc_wander = p[2];
        memcpy(tessera.fc_rep, p + 3, 4);
        memcpy(tessera.fc_follow, p + 7, PROJ_NTRK);
        memcpy(tessera.fc_skip, p + 7 + PROJ_NTRK, PROJ_NTRK);
    }
    if (tsp_seen.at[TSP_ENTRY]) {                      /* (saved before Entries: tessera_reset's off) */
        const uint8_t *p = raw + tsp_seen.at[TSP_ENTRY];
        tessera.et_amount = p[0]; tessera.et_dwell = p[1]; tessera.et_style = p[2]; tessera.et_fade = p[3];
        memcpy(tessera.et_role, p + 4, PROJ_NTRK);
    }
    if (tsp_seen.at[TSP_PLAN]) {                       /* (saved before the planner: tessera_reset's FREE) */
        const uint8_t *p = raw + tsp_seen.at[TSP_PLAN];
        tessera.pl_length = p[0]; tessera.pl_shape = p[1]; tessera.pl_peak = p[2]; tessera.pl_count = p[3];
        tessera.pl_end = p[4];
        memcpy(tessera.pl_user, p + 5, 8);
    }
#if TESS_LFORM
    memset(tessera.lf, 0, sizeof tessera.lf);          /* (the long-form extras; none saved: OFF) */
    if (tsp_seen.at[TSP_LFORM]) {
        const uint8_t *p = raw + tsp_seen.at[TSP_LFORM];
        tessera.lf[LF_SCF] = (uint8_t)(p[0] < SCF_N ? p[0] : 0u);
#if TESSERA_MIDI_ONLY
        tessera.lf[LF_FCC] = (uint8_t)(p[1] < FCC_N ? p[1] : 0u);   /* (Cosmati, the Daisy: kept 0, no FADE CC) */
        if (p[2] == 1u) tessera.pl_end = PL_END_NEXT;
#endif
    }
#endif
#if TESSERA_MIDI_ONLY
    memset(tessera.tpl, 0, sizeof tessera.tpl);        /* (the tracks' device templates; none saved: none) */
    if (tsp_seen.at[TSP_DTPL])
        for (uint32_t k = 0; k < TESSERA_TRACKS; k++) {
            memcpy(tessera.tpl[k], raw + tsp_seen.at[TSP_DTPL] + k * 8u, 8u);
            if (!tpl_name_fix(tessera.tpl[k], 8u)) memset(tessera.tpl[k], 0, 8u);
        }
    tpl_tracks_loaded();
#endif
#if TESS_TNAMES
    memset(tessera.tname, 0, sizeof tessera.tname);    /* (the tracks' names; none saved: unnamed) */
    if (tsp_seen.at[TSP_TNAME])
        for (uint32_t k = 0; k < TESSERA_TRACKS; k++) {
            char nb[TESS_TNAME_LEN + 1u];
            memcpy(nb, raw + tsp_seen.at[TSP_TNAME] + k * TESS_TNAME_LEN, TESS_TNAME_LEN);
            nb[TESS_TNAME_LEN] = 0;
            (void)tess_tname_set(k, nb);
        }
#endif
    for (uint32_t k = 0; k < 2u; k++)                  /* (the CHAIN's KEY B / C; none saved: 0) */
        tessera.fc_key[k] = (int8_t)(tsp_seen.at[TSP_FKEY] ? (int32_t)raw[tsp_seen.at[TSP_FKEY] + k] - 12 : 0);
    if (tsp_seen.at[TSP_PGEN]) {                       /* (saved without it: OFF, as before) */
        memcpy(tessera.pat_gen, raw + tsp_seen.at[TSP_PGEN], PROJ_NTRK);
        for (uint32_t k = 0; k < PROJ_NTRK; k++) tessera_pg_put(k, raw + tsp_seen.at[TSP_PGEN] + PROJ_NTRK + k * NPAT * TESS_PG_BYTES);
    } else memset(tessera.pat_gen, 0, sizeof tessera.pat_gen);
    memset(tessera.f_anchor, 0, sizeof tessera.f_anchor);
    memset(tessera.hold_mem, 0, sizeof tessera.hold_mem);
    tune_clear_all();                                  /* (the tunings are the project's; saved before them: none) */
    if (tsp_seen.at[TSP_TUNE]) (void)tsp_tune_read(raw + tsp_seen.at[TSP_TUNE], tsp_seen.len[TSP_TUNE], 1);
    uscale_sel = 0;                                    /* (saved without one: SCL's scale, the device's USER scales) */
    if (tsp_seen.at[TSP_USCALE]) {                     /* (its USER scale and the other three, until power-off or a */
        const uint8_t *p = raw + tsp_seen.at[TSP_USCALE];   /* settings save keeps them) */
        for (uint32_t k = 0; k < USCALE_SLOTS; k++) uscale_mask[k] = (uint16_t)tsp_u16_at(p + 1u + 2u * k);
        uscale_sel = p[0];
    }
    if (tsp_seen.at[TSP_ACC]) {
        memcpy(tessera.acc_limit, raw + tsp_seen.at[TSP_ACC], PROJ_NTRK);
        memcpy(tessera.acc_mode, raw + tsp_seen.at[TSP_ACC] + PROJ_NTRK, PROJ_NTRK);
    } else {                                           /* (saved before Accumulate: an octave, WRAP) */
        memset(tessera.acc_limit, TESS_ACC_LIMIT_DEF, PROJ_NTRK);
        memset(tessera.acc_mode, TESS_ACC_WRAP, PROJ_NTRK);
    }
    if (tsp_seen.at[TSP_HUMAN])
        memcpy(tessera.sub_human, raw + tsp_seen.at[TSP_HUMAN], PROJ_NTRK);
    else                                               /* (saved before HUMAN TIME: TWEAK HUMAN timed a generator's
                                                        * steps, up to 20 ms at 100; a STEP track's HUMAN did nothing) */
        for (t = 0; t < TESSERA_TRACKS; t++) {
            if (tessera.mode[t] == TESS_ENG_OFF) tessera.evolve[t].human = 0;
            else tessera.sub_human[t] = (uint8_t)((tessera.evolve[t].human + 2u) / 5u);
        }
#if TESS_CH_QUAL
    for (t = 0; t < TESSERA_TRACKS; t++)               /* (CHORD USER's qualities; none saved: AUTO) */
        if (tsp_seen.at[TSP_CHQUAL]) memcpy(tessera.chord[t].uq, raw + tsp_seen.at[TSP_CHQUAL] + t * GEN_CH_USER_N, GEN_CH_USER_N);
        else memset(tessera.chord[t].uq, 0, GEN_CH_USER_N);
#endif
#if CORE_TRACKS > 4
    for (t = 0; t < 3u; t++)                           /* (ENTRIES' grid; none saved: every cell AUTO) */
        tessera.et_grid[t] = (uint16_t)(tsp_seen.at[TSP_EGRID] ? tsp_u16_at(raw + tsp_seen.at[TSP_EGRID] + 2u * t) : 0u);
    if (tsp_seen.at[TSP_EPART])                        /* (the drum-part mutes; none saved: every part plays) */
        memcpy(tessera.et_parts, raw + tsp_seen.at[TSP_EPART], sizeof tessera.et_parts);
    else
        memset(tessera.et_parts, 0, sizeof tessera.et_parts);
    for (t = 0; t < 3u * TESSERA_TRACKS; t++)          /* (the bar moves; none saved: every bar plays) */
        tessera.et_bars[t / TESSERA_TRACKS][t % TESSERA_TRACKS] =
            (uint16_t)(tsp_seen.at[TSP_EBARS] ? tsp_u16_at(raw + tsp_seen.at[TSP_EBARS] + 2u * t) : 0u);
    tessera.et_throw = (uint8_t)(tsp_seen.at[TSP_DUBX] && raw[tsp_seen.at[TSP_DUBX]] ? 1u : 0u);   /* (none: OFF) */
    {                                                  /* (MOVES + 1, 0 the default 50; STYLE; none: 50, DUB) */
        uint32_t a = tsp_seen.at[TSP_DUBX] ? raw[tsp_seen.at[TSP_DUBX] + 1u] : 0u;
        uint32_t st = tsp_seen.at[TSP_DUBX] ? raw[tsp_seen.at[TSP_DUBX] + 2u] : 0u;
        tessera.mv_amount = (uint8_t)(!a ? 50u : a > 101u ? 100u : a - 1u);
        tessera.mv_style = (uint8_t)(st < TESS_MV_STYLES ? st : 0u);
    }
#if TESS_CH_RHY
    for (t = 0; t < TESSERA_TRACKS; t++) {             /* (CHORD RHYTHM; none saved: EVEN) */
        uint32_t r = tsp_seen.at[TSP_CHRD] ? raw[tsp_seen.at[TSP_CHRD] + t] : 0u;
        tessera.chord[t].rhy = (uint8_t)(r < GEN_CH_RHYS ? r : GEN_CH_EVEN);
    }
#endif
#if TESS_ATLAS_BANKS
    for (t = 0; t < TESSERA_TRACKS; t++)               /* (ATLAS's BANKs; none saved: ALL) */
        tessera.grids[t].bank = tsp_seen.at[TSP_ABANK] ? raw[tsp_seen.at[TSP_ABANK] + t] : 0u;
#endif
#if TESS_GEN_FIT
    for (t = 0; t < TESSERA_TRACKS; t++) {             /* (LANE, RANGE; none saved: ALL, OFF) */
        const uint8_t *g = tsp_seen.at[TSP_GFIT] ? raw + tsp_seen.at[TSP_GFIT] : 0;
        tessera.gn_lane[t] = g ? g[t] : 0u;
        tessera.gn_range[t] = g ? g[TESSERA_TRACKS + t] : 0u;
    }
#endif
#if TESS_KIT_FROM
    for (t = 0; t < TESSERA_TRACKS; t++) {             /* (KIT FROM; none saved: OWN; a track past this build's,
                                                        * or itself: OWN) */
        uint32_t k = tsp_seen.at[TSP_KFROM] ? raw[tsp_seen.at[TSP_KFROM] + t] : 0u;
        tessera.kit_from[t] = (uint8_t)(k <= TESSERA_TRACKS && k != t + 1u ? k : 0u);
    }
#endif
#if TESS_FLOURISH
    for (t = 0; t < TESSERA_TRACKS; t++) {             /* (FLOURISH; none saved: OFF) */
        const uint8_t *f = tsp_seen.at[TSP_FLOUR] ? raw + tsp_seen.at[TSP_FLOUR] : 0;
        tessera.fl_where[t] = f ? f[t] : 0u;
        tessera.fl_what[t] = f ? f[TESSERA_TRACKS + t] : 0u;
        tessera.fl_heat[t] = f && f[2u * TESSERA_TRACKS + t] < 3u ? f[2u * TESSERA_TRACKS + t] : 0u;
    }
#endif
    {   /* tracks 5..8, and 1..4's references past 4 (the part found again: a tsp_valid since, of another record,
         * may have run between) */
        uint32_t pos = TSP_HEAD, n = tsp_u16_at(raw + 8), at = 0, len = 0;
        for (i = 0; i < n; i++) {
            uint32_t plen = tsp_u16_at(raw + pos + 2u);
            if (raw[pos] == TSP_XTRK && raw[pos + 1u] == 1u) at = pos + 4u, len = plen;   /* (the part's own version:
                                                                                               * its first byte) */
            pos += 4u + plen;
        }
        if (at && xtrk_read(raw + at, len, 0)) {
            fm1_irq_off();
            xtrk_read(raw + at, len, 1);
            fm1_irq_on();
            tsp_mod_masks(raw);                        /* (the mods XTRK brought: their HOLD, SCALE, clocks) */
        } else
            xtrk_none();
    }
#if CORE_XPID
    if (xpid_load_hook) {   /* the front end's own settings (none saved, or a part not of version 1: its defaults) */
        static uint16_t pid[XPID_MAX];
        static int16_t val[XPID_MAX];
        uint32_t pos = TSP_HEAD, n = tsp_u16_at(raw + 8), k = 0, plen;
        for (i = 0; i < n; i++, pos += 4u + plen) {
            const uint8_t *p = raw + pos + 4u;
            plen = tsp_u16_at(raw + pos + 2u);
            if (raw[pos] != TSP_XPID || raw[pos + 1u] != 1u || plen % 4u) continue;
            for (k = 0; k < plen / 4u && k < XPID_MAX; k++)
                pid[k] = (uint16_t)tsp_u16_at(p + 4u * k), val[k] = (int16_t)tsp_u16_at(p + 4u * k + 2u);
            break;
        }
        xpid_load_hook(pid, val, k);
    }
#endif
#if TESS_KIT_USER
    {   /* KIT USER's pads: as the record's TSP_SMPL says, else all EMPTY; the front end then finds the files again */
        uint32_t pos = TSP_HEAD, n = tsp_u16_at(raw + 8), at = 0, len = 0;
        for (i = 0; i < n; i++) {
            uint32_t plen = tsp_u16_at(raw + pos + 2u);
            if (raw[pos] == TSP_SMPL && raw[pos + 1u] == 1u) at = pos + 4u, len = plen;
            pos += 4u + plen;
        }
        if (!(at && kpads_read(raw + at, len, 0) && kpads_read(raw + at, len, 1)))
            kpads_clear();
        for (i = 0, pos = TSP_HEAD, at = 0; i < n; i++) {   /* (samples 6: the layers and MODE, over those pads) */
            uint32_t plen = tsp_u16_at(raw + pos + 2u);
            if (raw[pos] == TSP_SLAYR && raw[pos + 1u] == 1u) at = pos + 4u, len = plen;
            pos += 4u + plen;
        }
        if (at && kslay_read(raw + at, len, 0)) kslay_read(raw + at, len, 1);
        kpads_loads++;
    }
#endif
#endif
#if TESS_OXI
    tsp_stepx_get(raw);                                /* (the steps' PRE and RANDOM: over every track's steps, so after XTRK) */
#endif
#if TESS_CHOPS
    if (tsp_seen.at[TSP_CHOP])                         /* (CHORD HIT's chops over the stand-ins of the TRACKS part and,
                                                        * for tracks 5..8, XTRK's: so last) */
        for (t = 0; t < TESSERA_TRACKS; t++)
            if (raw[tsp_seen.at[TSP_CHOP] + t] >= GEN_CH_DOUBLE) tessera.chord[t].hit = raw[tsp_seen.at[TSP_CHOP] + t];
#endif
#if TESS_CH_NOTES
    {   /* (MOVE BY NOTES over the CHMOVE part's and XTRK's stand-in: so last; none: offsets 0, ST) */
        const uint8_t *c = tsp_seen.at[TSP_CHOFS] ? raw + tsp_seen.at[TSP_CHOFS] : 0;
        for (t = 0; t < TESSERA_TRACKS; t++) {
            if (c && c[t]) tessera.ch_by[t] = TESS_CB_NOTES;
            tessera.ch_odeg[t] = c ? c[TESSERA_TRACKS + t] : 0u;
            for (uint32_t j = 0; j < 4u; j++)
                tessera.ch_ofs[t][j] = (int8_t)(c ? (int32_t)c[2u * TESSERA_TRACKS + 4u * t + j] - 12 : 0);
        }
    }
    {   /* (MOVE BY STEPS, the same; none: all 0) */
        const uint8_t *c = tsp_seen.at[TSP_CHSTEP] ? raw + tsp_seen.at[TSP_CHSTEP] : 0;
        for (t = 0; t < TESSERA_TRACKS; t++) {
            uint32_t len = c ? c[TESSERA_TRACKS + t] : 0u;
            if (c && c[t]) tessera.ch_by[t] = TESS_CB_STEPS;
            tessera.ch_slen[t] = (uint8_t)(len > TESS_CH_SLEN ? TESS_CH_SLEN : len);
            for (uint32_t j = 0; j < TESS_CH_SLEN; j++)
                tessera.ch_stp[t][j] = (int8_t)(c ? (int32_t)c[2u * TESSERA_TRACKS + TESS_CH_SLEN * t + j] - 12 : 0);
        }
    }
#endif
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
    {   /* (an EXT track's CH SPREAD, routing, MODULAR: as Tessera MIDI's below; its SPREAD, BASS, the CC map not used) */
        const uint8_t *c = tsp_seen.at[TSP_TMVOX] ? raw + tsp_seen.at[TSP_TMVOX] : 0;
        static const uint8_t HI[12] = {TESS_RT_PORTS, 127, 127, 16, TESS_RT_GEN, 16, 128, 128, 128, 128, 128, 128};
        for (t = 0; t < TESSERA_TRACKS; t++) {
            tessera.ch_spread[t] = c ? (uint8_t)(c[t] > 3u ? 3u : c[t]) : 0u;
            tessera.ch_bass[t] = c ? (uint8_t)(c[TESSERA_TRACKS + t] > 2u ? 2u : c[TESSERA_TRACKS + t]) : 0u;
            tessera.ch_rr[t] = c ? (uint8_t)(c[2u * TESSERA_TRACKS + t] > TESS_RR_ROUND ? TESS_RR_ROUND : c[2u * TESSERA_TRACKS + t]) : 0u;
            tessera.ch_rrn[t] = c && c[3u * TESSERA_TRACKS + t] ? (uint8_t)clamp(c[3u * TESSERA_TRACKS + t], 2, 8) : 0u;
            tessera.ch_bassch[t] = c ? c[4u * TESSERA_TRACKS + t] : 0u;
        }
        c = tsp_seen.at[TSP_ROUTE] ? raw + tsp_seen.at[TSP_ROUTE] : 0;
        for (t = 0; t < TESSERA_TRACKS; t++)
            for (b = 0; b < sizeof tessera.rt[0]; b++)
                (&tessera.rt[t].port)[b] = c && c[t * sizeof tessera.rt[0] + b] <= HI[b] ? c[t * sizeof tessera.rt[0] + b] : 0u;
        c = tsp_seen.at[TSP_MODX] ? raw + tsp_seen.at[TSP_MODX] : 0;
        for (t = 0; t < sizeof tessera.md_cc; t++) (&tessera.md_cc[0][0])[t] = (uint8_t)(c && c[t] <= 119u ? c[t] : 0u);
        for (t = 0; t < TESSERA_TRACKS; t++) {
            tessera.md_fine[t] = (int8_t)(c ? clamp((int8_t)c[sizeof tessera.md_cc + t], -50, 50) : 0);
            tessera.md_gate[t] = (uint8_t)(c && c[sizeof tessera.md_cc + sizeof tessera.md_fine + t] <= 2u ?
                                           c[sizeof tessera.md_cc + sizeof tessera.md_fine + t] : 0u);
        }
        c = tsp_seen.at[TSP_SCENEC] ? raw + tsp_seen.at[TSP_SCENEC] : 0;   /* (the scenes; none: none stored, XFADE 0) */
        tessera.sc_a = tessera.sc_b = tessera.sc_x = tessera.sc_set = tessera.sc_xset = tessera.sc_seen = 0;
        memset(tessera.sc_ex, 0, sizeof tessera.sc_ex);
        memset(tessera.sc_mc, 0, sizeof tessera.sc_mc);
        if (c) {
            tessera.sc_a = (uint8_t)(c[0] % TESS_SC_N), tessera.sc_b = (uint8_t)(c[1] % TESS_SC_N);
            tessera.sc_x = (uint8_t)(c[2] <= 127u ? c[2] : 0u), tessera.sc_set = c[3];
            c += 4u;
            for (t = 0; t < sizeof tessera.sc_ex; t++) (&tessera.sc_ex[0][0][0])[t] = (uint8_t)(c[t] <= 127u ? c[t] : 127u);
            c += sizeof tessera.sc_ex;
            for (t = 0; t < sizeof tessera.sc_mc; t++) (&tessera.sc_mc[0][0])[t] = (uint8_t)(c[t] <= 100u ? c[t] : 100u);
            tessera.sc_xset = c[sizeof tessera.sc_mc];
        }
    }
#endif
#if TESS_DLANES
    {   /* (the drum lanes; none: all 0, the grid) */
        const uint8_t *c = tsp_seen.at[TSP_DLANE] ? raw + tsp_seen.at[TSP_DLANE] : 0;
        uint32_t b;
        for (t = 0; t < TESSERA_TRACKS * TESS_DL_N; t++) {
            tess_dlane_t *d = &tessera.dl[t / TESS_DL_N][t % TESS_DL_N];
            uint8_t *fl = &d->note;
            for (b = 0; b < TX_DL_NUDGE - TX_DL_NOTE; b++)
                fl[b] = c && c[t * sizeof *d + b] <= TESS_DL_HI[b] ? c[t * sizeof *d + b] : 0u;
            d->nudge = (int8_t)(c ? clamp((int8_t)c[t * sizeof *d + b], -TESS_DL_MS, TESS_DL_MS) : 0);
        }
    }
#endif
#if TESS_ARP_X
    {   /* (the arp's; none: all 0, as before) */
        const uint8_t *c = tsp_seen.at[TSP_ARP] ? raw + tsp_seen.at[TSP_ARP] : 0;
        uint32_t b;
        for (t = 0; t < TESSERA_TRACKS; t++) {
            static const uint8_t HI[5] = {TESS_AF_N, TESS_AO_EACH, TESS_AR_BAR, TESS_AR_AUTO, TESS_AS_N};
            tess_arp_t *a = &tessera.ar[t];
            const uint8_t *p = c ? c + t * sizeof *a : 0;
            for (b = 0; b < 5u; b++) (&a->fast)[b] = p && p[b] <= HI[b] ? p[b] : 0u;
            for (b = 0; b < TESS_AS_N; b++) {
                uint32_t g = p ? p[5u + TESS_AS_N + b] : 0u;
                a->note[b] = (int8_t)(p ? clamp((int8_t)p[5u + b], TESS_AS_REST, 24) : 0);
                a->fl[b] = (uint8_t)((g >> TESS_AS_GSH & 7u) > TESS_AG_TIE ? g & (TESS_AS_RAT | TESS_AS_ACC) :
                                     g & (TESS_AS_RAT | TESS_AS_ACC | 7u << TESS_AS_GSH));
            }
        }
        for (t = 0; t < TESSERA_TRACKS; t++)           /* (INTERVAL; none saved: OCT) */
            tessera.ar_iv[t] = (uint8_t)(tsp_seen.at[TSP_ARPIV] ? raw[tsp_seen.at[TSP_ARPIV] + t] % 12u : 0u);
    }
#endif
#if TESS_CH_SQ
    {   /* (STEPS' chord types, inversions; none: all AUTO, ROOT) */
        const uint8_t *c = tsp_seen.at[TSP_CHSQI] ? raw + tsp_seen.at[TSP_CHSQI] : 0;
        for (t = 0; t < TESSERA_TRACKS * TESS_CH_SLEN; t++) {
            uint32_t v = c ? c[t] : 0u;
            if ((v & TESS_SQ_TYPE) > CH_QMAX) v &= ~TESS_SQ_TYPE;
            tessera.ch_sq[t / TESS_CH_SLEN][t % TESS_CH_SLEN] = (uint8_t)v;
        }
    }
#endif
#if TESSERA_MIDI_ONLY
    {   /* (Tessera MIDI's voices; none: all off, as before) */
        const uint8_t *c = tsp_seen.at[TSP_TMVOX] ? raw + tsp_seen.at[TSP_TMVOX] : 0;
        for (t = 0; t < TESSERA_TRACKS; t++) {
            tessera.ch_spread[t] = c ? (uint8_t)(c[t] > 3u ? 3u : c[t]) : 0u;
            tessera.ch_bass[t] = c ? (uint8_t)(c[TESSERA_TRACKS + t] > 2u ? 2u : c[TESSERA_TRACKS + t]) : 0u;
            tessera.ch_rr[t] = c ? (uint8_t)(c[2u * TESSERA_TRACKS + t] > TESS_RR_ROUND ? TESS_RR_ROUND : c[2u * TESSERA_TRACKS + t]) : 0u;
            tessera.ch_rrn[t] = c && c[3u * TESSERA_TRACKS + t] ? (uint8_t)clamp(c[3u * TESSERA_TRACKS + t], 2, 8) : 0u;
            tessera.ch_bassch[t] = c ? c[4u * TESSERA_TRACKS + t] : 0u;
        }
        c = tsp_seen.at[TSP_ROUTE] ? raw + tsp_seen.at[TSP_ROUTE] : 0;   /* (the routing; none: all 0, as before) */
        for (t = 0; t < TESSERA_TRACKS; t++) {
            static const uint8_t HI[12] = {TESS_RT_PORTS, 127, 127, 16, TESS_RT_GEN, 16, 128, 128, 128, 128, 128, 128};
            uint8_t *r = &tessera.rt[t].port;
            for (b = 0; b < sizeof tessera.rt[0]; b++)
                r[b] = c && c[t * sizeof tessera.rt[0] + b] <= HI[b] ? c[t * sizeof tessera.rt[0] + b] : 0u;
        }
        for (t = 0; t < CORD_MAX; t++) {                /* (the CC map; none: CC on the track's channel) */
            const uint8_t *q = c ? c + sizeof tessera.rt : 0;
            cord_cct[t] = (uint8_t)(q && q[t] < CCT_N ? q[t] : 0u);
            cord_cch[t] = (uint8_t)(q && q[CORD_MAX + t] <= 16u ? q[CORD_MAX + t] : 0u);
            cord_cnm[t] = (uint8_t)(q && q[2u * CORD_MAX + t] <= 127u && cord_cct[t] == CCT_NRPN ? q[2u * CORD_MAX + t] : 0u);
        }
        c = tsp_seen.at[TSP_DXTRA] ? raw + tsp_seen.at[TSP_DXTRA] : 0;   /* (the extra pads; none: all OFF) */
        for (t = 0; t < sizeof tessera.dx; t++) {
            uint32_t v = c ? c[t] : 0u;
            (&tessera.dx[0][0].in)[t] = (uint8_t)(t % 3u == 2u ? (v <= 16u ? v : 0u) : (v <= 127u ? v : 0u));
        }
        c = tsp_seen.at[TSP_MODX] ? raw + tsp_seen.at[TSP_MODX] : 0;   /* (FX > MODULAR's; none: OFF) */
        for (t = 0; t < sizeof tessera.md_cc; t++) (&tessera.md_cc[0][0])[t] = (uint8_t)(c && c[t] <= 119u ? c[t] : 0u);
        for (t = 0; t < TESSERA_TRACKS; t++)
            tessera.md_fine[t] = (int8_t)(c ? clamp((int8_t)c[sizeof tessera.md_cc + t], -50, 50) : 0);
        for (t = 0; t < TESSERA_TRACKS; t++)
            tessera.md_gate[t] = (uint8_t)(c && c[sizeof tessera.md_cc + sizeof tessera.md_fine + t] <= 2u ?
                                           c[sizeof tessera.md_cc + sizeof tessera.md_fine + t] : 0u);
        c = tsp_seen.at[TSP_CROW] ? raw + tsp_seen.at[TSP_CROW] : 0;   /* (crow's; none: all OFF, nothing to crow) */
        memset(&tessera.crow, 0, sizeof tessera.crow);
        if (c) {
            for (t = 0; t < TESS_CR_OUTS; t++) {
                const uint8_t *q = c + t * sizeof(tess_crout_t);
                tess_crout_t *o = &tessera.crow.o[t];
                o->mode = (uint8_t)(q[0] < CR_MODES ? q[0] : 0u);
                o->src = (uint8_t)(q[1] < CR_SRC_N(o->mode) ? q[1] : 0u);
                o->slew = (uint8_t)(q[2] <= 100u ? q[2] : 0u);
                o->range = (uint8_t)(q[3] < CR_RANGES ? q[3] : 0u);
                o->tr = (int8_t)clamp((int8_t)q[4], -24, 24);
            }
            tessera.crow.ref = (int8_t)clamp((int8_t)c[20], -60, 67);
            tessera.crow.in[0] = (uint8_t)(c[21] < CR_INS ? c[21] : 0u);
            tessera.crow.in[1] = (uint8_t)(c[22] < CR_INS ? c[22] : 0u);
        }
        c = tsp_seen.at[TSP_CROWII] ? raw + tsp_seen.at[TSP_CROWII] : 0;   /* (crow ii's; none: OFF, nothing on the bus) */
        memset(&tessera.ii, 0, sizeof tessera.ii);
        for (t = 0; c && t < TESSERA_TRACKS; t++) tessera.ii.to[t] = (uint8_t)(c[t] < II_N ? c[t] : 0u);
        tessera.ii.pluck = (uint8_t)(c && c[8] == 1u);
        c = tsp_seen.at[TSP_CRTUNE] ? raw + tsp_seen.at[TSP_CRTUNE] : 0;   /* (crow's outputs tuned; none: untuned) */
        for (t = 0; t < 2u * TESS_CR_OUTS; t++)
            (&tessera.crt.trim[0])[t] = (int16_t)(c ? clamp((int16_t)(c[2u * t] | c[2u * t + 1u] << 8), -TESS_CRT_MAX, TESS_CRT_MAX) : 0);
        tsp_pcs_get(tsp_seen.at[TSP_PCSEQ] ? raw + tsp_seen.at[TSP_PCSEQ] : 0);   /* (PC SEQ; none: OFF) */
        c = tsp_seen.at[TSP_SCENE] ? raw + tsp_seen.at[TSP_SCENE] : 0;   /* (the scenes; none: none stored, XFADE 0) */
        memset(tessera.sc, 0, sizeof tessera.sc);
        tessera.sc_a = tessera.sc_b = tessera.sc_x = tessera.sc_set = tessera.sc_seen = 0;
        if (c) {
            for (t = 0; t < sizeof tessera.sc; t++) (&tessera.sc[0][0][0])[t] = (uint8_t)(c[t] <= 127u ? c[t] : 0u);
            c += sizeof tessera.sc;
            tessera.sc_a = (uint8_t)(c[0] % TESS_SC_N), tessera.sc_b = (uint8_t)(c[1] % TESS_SC_N);
            tessera.sc_x = (uint8_t)(c[2] <= 127u ? c[2] : 0u), tessera.sc_set = c[3];
        }
        c = tsp_seen.at[TSP_SCENEX] ? raw + tsp_seen.at[TSP_SCENEX] : 0;   /* (none: each scene takes them when played) */
        memset(tessera.sc_ex, 0, sizeof tessera.sc_ex);
        tessera.sc_xset = 0;
        if (c) {
            for (t = 0; t < sizeof tessera.sc_ex; t++) (&tessera.sc_ex[0][0][0])[t] = (uint8_t)(c[t] <= 127u ? c[t] : 127u);
            tessera.sc_xset = c[sizeof tessera.sc_ex];
        }
    }
#endif
#if GEN_CS_PLANET
    {
        const uint8_t *c = tsp_seen.at[TSP_CSPLN] ? raw + tsp_seen.at[TSP_CSPLN] : 0;   /* (CONSTELLATION PLANET; none: OFF) */
        for (uint32_t t = 0; t < TESSERA_TRACKS; t++) tessera.constel[t].planet = (uint8_t)(c && c[t]), tessera.constel[t].fly = 0;
    }
#endif
#if TESS_FR_KICKS
    if (tsp_seen.at[TSP_FKICK])                        /* (FOLLOW RHYTHM KICK over the SOURCE the FMODE part and XTRK
                                                        * keep: so last) */
        for (t = 0; t < TESSERA_TRACKS; t++)
            if (raw[tsp_seen.at[TSP_FKICK] + t]) tessera.follow_rhy[t] = TESS_FR_KICK;
#endif
#if TESS_GENRE
    {                                                   /* (the genre tools; none saved: BUILD OFF over 4 bars, FOLLOW as
                                                        * read) */
        const uint8_t *g = tsp_seen.at[TSP_GENRE] ? raw + tsp_seen.at[TSP_GENRE] : 0;
        tessera.bd_into = (uint8_t)(g && g[0] <= TESS_BD_INTOS ? g[0] : 0u);
        tessera.bd_bars = (uint8_t)(g && g[1] < TESS_BD_NBARS ? g[1] : TESS_BD_BARS0);
        tessera.bd_roll = (uint8_t)(g && g[2] <= TESSERA_TRACKS ? g[2] : 0u);
        tessera.bd_cut = (uint8_t)(g && g[3] < TESS_BD_CUTS ? g[3] : 0u);
        if (g && g[4] > 2u && g[4] < TESS_FC_PHRASES) tessera.fc_phrase = g[4];   /* (32, 64 bars over TSP_CHAIN's 16) */
        for (t = 0; g && t < TESSERA_TRACKS; t++)
            if (g[5u + t]) tessera.follow_rhy[t] = (uint8_t)(TESS_FR_KICK + g[5u + t]);
    }
#if TESS_GENRE2                                          /* (Tessera MIDI: skipped, and lost when it saves the project) */
    {                                                   /* (genre tools 6 and 8; none saved: as a new project has them) */
        const uint8_t *g = tsp_seen.at[TSP_GENRE2] ? raw + tsp_seen.at[TSP_GENRE2] : 0;
        tess_g2_default();
        if (g) {
            if (g[0] > TESS_GRV_OLD && g[0] <= 11u) TESS_GRV_SET(g[0]);
            tessera.grv_amt = (uint8_t)(g[1] > 100u ? 100u : g[1]);
            for (t = 0; t < TESSERA_TRACKS && t < 8u; t++) {
                tessera.hat_roll[t] = (uint8_t)(g[2u + t] < TESS_HR_LEVELS ? g[2u + t] : 0u);
                if (g[10u + t] == 1u) tessera.chord[t].hit = GEN_CH_STAB;
                tessera.ecc[t] = (uint8_t)(g[18u + t] & 127u);
                tessera.ecc_open[t] = (uint8_t)(g[26u + t] & 127u);
                tessera.ecc_step[t] = (int8_t)(g[34u + t] > 128u ? 64 : (int32_t)g[34u + t] - 64);
                tessera.e_loud[t] = (uint8_t)(g[42u + t] & 1u);
            }
        }
    }
#endif
#endif
#if TESS_INPUT
    {                                                   /* (INPUT; none saved: OFF) */
        const uint8_t *g = tsp_seen.at[TSP_INPUT] ? raw + tsp_seen.at[TSP_INPUT] : 0;
        for (t = 0; t < TESSERA_TRACKS; t++) {
            tessera.in_lvl[t] = g ? g[t] : 0u;
            tessera.in_src[t] = g ? g[8u + t] : 0u;
        }
    }
#endif
#if TESS_STAGES
    {                                                   /* (STAGES; none saved: off) */
        const uint8_t *g = tsp_seen.at[TSP_STAGES] ? raw + tsp_seen.at[TSP_STAGES] : 0;
        tessera.stg_n = (uint8_t)(g && g[0] >= 3u && g[0] <= TESS_STG_N ? g[0] : 0u);
        tessera.stg_every = (uint8_t)(g && g[1] < TESS_STG_EVN ? g[1] : 2u);
        for (t = 0; t < TESS_STG_N; t++)
            tessera.stg_val[t] = (uint8_t)(!g ? t * 127u / (TESS_STG_N - 1u) : g[2u + t] <= 127u ? g[2u + t] : TESS_STG_SKIP);
    }
#endif
#if TESS_BREATH
    {                                                   /* (BREATH; none saved: off, as tessera.c sets it) */
        const uint8_t *g = tsp_seen.at[TSP_BREATH] ? raw + tsp_seen.at[TSP_BREATH] : 0;
        tessera.bre_len = (uint8_t)(g && g[0] < TESS_BR_LENS ? g[0] : 0u);
        tessera.bre_in = (uint8_t)(g && g[1] >= TESS_BR_IN0 && g[1] <= TESS_BR_IN1 ? g[1] : 35u);
        tessera.bre_hold = (uint8_t)(g && g[2] <= 100u ? g[2] : 20u);
        tessera.bre_depth = (uint8_t)(g && g[3] < TESS_BR_DEPTHS ? g[3] : TESS_BR_FIXED);
    }
#if TESSERA_MIDI_ONLY
    {                                                   /* (REFRESH; none saved: OFF) */
        const uint8_t *g = tsp_seen.at[TSP_REFRESH] ? raw + tsp_seen.at[TSP_REFRESH] : 0;
        for (uint32_t t = 0; t < TESSERA_TRACKS; t++) tessera.refresh[t] = (uint8_t)(g && g[t] < TESS_RF_N ? g[t] : 0u);
    }
#endif
#endif
#if TESS_ET_REL
    {                                                   /* (RELATE; none saved: OFF) */
        const uint8_t *g = tsp_seen.at[TSP_EREL] ? raw + tsp_seen.at[TSP_EREL] : 0;
        for (uint32_t t = 0; t < TESSERA_TRACKS; t++) tessera.et_rel[t] = (uint8_t)(g && g[t] < TESS_ER_N ? g[t] : 0u);
    }
#endif
#if TESS_BREATH
    {                                                   /* (Make room, Fill gaps, Keep out; none saved: OFF) */
        const uint8_t *g = tsp_seen.at[TSP_TRREL] ? raw + tsp_seen.at[TSP_TRREL] : 0;
        for (uint32_t t = 0; t < TESSERA_TRACKS; t++) {
            tessera.rl_room[t] = (uint8_t)(g && g[t] <= TESSERA_TRACKS ? g[t] : 0u);
            tessera.rl_gaps[t] = (uint8_t)(g && g[8u + t] <= TESSERA_TRACKS ? g[8u + t] : 0u);
            tessera.rl_avoid[t] = (uint8_t)(g && g[16u + t] <= TESSERA_TRACKS ? g[16u + t] : 0u);
        }
    }
#endif
}

/* a record's length as its header gives it (0: not a TSP1 record or one longer than TSP_MAX) */
static uint32_t tsp_len(const uint8_t *raw)
{
    uint32_t magic, size;
    memcpy(&magic, raw, 4); memcpy(&size, raw + 4, 4);
    return magic == TSP_MAGIC && size >= TSP_HEAD + 4u && size <= TSP_MAX ? size : 0u;
}
/* after a record was changed in place: its checksum again */
static void tsp_resum(uint8_t *raw)
{
    uint32_t len = tsp_len(raw), sum;
    if (!len) return;
    sum = proj_hash(raw, len - 4u);
    memcpy(raw + len - 4u, &sum, 4);
}

/* raw (a valid record, len bytes) renamed in place: its NAME part rewritten and its checksum; 1 done */
static int tsp_rename(uint8_t *raw, uint32_t len, const char *name)
{
    uint32_t n = str_len(name);
    uint8_t given[PROJ_NAME_LEN];
    char nm[PROJ_NAME_LEN + 1u];
    if (!tsp_valid(raw, len) || !tsp_seen.at[TSP_NAME]) return 0;
    memset(given, 0, sizeof given);
    memcpy(given, name, n < PROJ_NAME_LEN ? n : PROJ_NAME_LEN);
    memset(raw + tsp_seen.at[TSP_NAME], 0, PROJ_NAME_LEN);
    memcpy(raw + tsp_seen.at[TSP_NAME], nm, proj_name_get(nm, given));   /* (upper case, as a save stores it) */
    tsp_resum(raw);
    return tsp_valid(raw, len);
}

#if CORE_TRACKS > 4
/* ---- XTRK: what a record of an 8-track build (the plugin, Andamento) holds beyond the FM-1's tracks 1..4
 * Part TSP_XTRK, in the range TSP_KEEP leaves to other targets: the FM-1 skips it (as any part it does not know) and a
 * build with kept parts carries it through its saves. The 4-track parts stay what an FM-1 reads: a reference there to
 * a track past 4 (FOLLOW, TO, WITH, HOLD, SOURCE, SECTION PC, a cord) is written OFF, its true value kept here.
 * Version 2: the version, the build's tracks, then
 *   tracks 1..4's references (FOLLOW TO WITH HOLD SOURCE QUAD-LINK, a byte each; version 1 has no QUAD LINK), SECTION
 *   PC (a byte), the selected track;
 *   the cords that touch a track past 4: a count, then each one's index and its 6 bytes (cord_pack's);
 *   tracks 5..8 in turn: engine, preset, P_COUNT, each parameter (u16); the pattern playing; each pattern's steps
 *   that hold something (a count, then each one's index and its TSP_STEP_BYTES); each pattern's LEN DIV SWING GATE;
 *   the FM6 patch and FN, ORACLE's patch, the kit; the Tessera block's track (TESS_PK_TRACK); the track's settings
 *   (XT_B, then TRANSPOSE + 48, HOLD, SOURCE); each pattern's DIR; each SONG row's pattern; PAT GEN's slots if on;
 *   the timed notes of tracks 5..8: a count (u16), then each note's 10 bytes. */
#define XT_VER 2u                                       /* (version 1: no QUAD LINK for tracks 1..4) */
static uint8_t *const XT_B[] = {
    tessera.sub_shape, tessera.midi_ch, tessera.sound_off, tessera.sd_keep, tessera.sd_grav, tessera.sv_how,
    tessera.fm_dev, tessera.sub_split, tessera.sub_split_how, tessera.et_order, tessera.ch_strum, tessera.ch_sdir,
    tessera.ch_when, tessera.ch_by, tessera.follow_how, tessera.follow_rhy, tessera.midi_dmap, tessera.sub_human,
    tessera.acc_limit, tessera.acc_mode, tessera.en_depth, tessera.fc_follow, tessera.fc_skip, tessera.et_role,
    tessera.pat_gen,
};
static const uint8_t XT_BMAX[] = {   /* (each one's largest, as the 4-track parts check them) */
    SUB_SHAPES - 1u, TESS_MIDI_OFF, 1u, TESS_SD_KEEPS - 1u, 100u, TESS_SV_HOWS - 1u,
    100u, 100u, TESS_SPLIT_HOWS - 1u, ET_ORDERS - 1u, TESS_STRUM_MS, TESS_STR_DIRS - 1u,
    TESS_CW_N - 1u, TESS_CB_N - 1u, TESS_FH_COUNT - 1u, TESS_FR_COUNT - 1u, TESS_DM_COUNT - 1u, TESS_HUMAN_MS,
    TESS_ACC_LIMIT, TESS_ACC_MODES - 1u, 100u, 2u, 100u, ET_ROLES - 1u,   /* (et_role: TURNS on 5..8, entries.c) */
    1u,
};
#define XT_NB (sizeof XT_B / sizeof XT_B[0])
static uint8_t xt_record;                               /* xt_trk_put for a record's XTRK (1) or a copied track (0) */
_Static_assert(sizeof XT_BMAX == XT_NB, "XT_B and XT_BMAX side by side");

/* a track's references to another as the FM-1 reads them: 1..4 kept, past 4 OFF (SOURCE: KEYS is the FM-1's 5) */
static uint32_t xt_ref(uint32_t v) { return v > PROJ_NTRK ? 0u : v; }
static uint32_t xt_src(uint32_t v) { return v == TESS_SD_KEYS ? PROJ_NTRK + 1u : xt_ref(v); }
/* the cords' block as the FM-1 reads it: a cord that touches a track past 4 left out (XTRK keeps it) */
/* a cord kept in XTRK, not TSP_CORDS: one touching a track past 4, or (TESS_BUS_CD) one into or out of BUS C, D, or
 * (TESS_SIDE) one from SIDE, whose codes the FM-1 doesn't know (it would refuse the record): the FM-1 keeps XTRK unread
 * and plays without them */
static uint32_t xt_cord_out(const uint8_t *c)
{
#if TESS_BUS_CD
    if (c[0] == CS_BUSC || c[0] == CS_BUSD || c[2] == CD_BUS_C || c[2] == CD_BUS_D) return 1;
#endif
#if TESS_SIDE
    if (c[0] == CS_SIDE) return 1;                      /* (SIDE: the FM-1 has no audio input) */
#endif
#if TESS_KICK_SRC
    if (c[0] == CS_KICK || c[0] == CS_BUILD) return 1;  /* (KICK, BUILD: codes the FM-1 doesn't know) */
#endif
#if TESS_HIT
    if (c[0] == CS_HIT) return 1;                       /* (HIT: the FM-1 has no audio input) */
#endif
#if TESS_STAGES
    if (c[0] == CS_STAGES) return 1;                    /* (STAGES: a code the FM-1 doesn't know) */
#endif
#if TESS_BREATH
    if (c[0] == CS_BREATH) return 1;                    /* (BREATH: a code the FM-1 doesn't know) */
#endif
#if TESS_HITS
    if (c[0] == CS_HITS || c[0] == CS_BUSY) return 1;   /* (HITS, BUSY: codes the FM-1 doesn't know) */
#endif
    return (c[1] & 0x3Fu) >= PROJ_NTRK || c[3] >= PROJ_NTRK;
}

/* track t whole, as XTRK keeps each of tracks 5..8 (and a copied track, tess_core_track_copy): its sound, patterns,
 * the Tessera block, its own settings, references, DIRs, SONG rows, PAT GEN slots */
static void xt_trk_put(tsp_w_t *w, uint32_t t)
{
    uint8_t v[TSP_STEP_BYTES];
    uint32_t b, i, n;
    track_t *k = &trk[t];
    uint8_t blk[TESS_PK_TRACK], dw[DRUM_WIRE_BYTES];
    tsp_byte(w, k->eng_req); tsp_byte(w, k->preset); tsp_byte(w, P_COUNT);
    for (i = 0; i < P_COUNT; i++) tsp_u16(w, (uint16_t)k->p[i]);
    tsp_byte(w, k->pattern);
    pattern_commit(k);
    for (b = 0; b < NPAT; b++) {
        static const step_t empty = {{0}, 0, ST_REST, 0, 0, 0, 0, 0, 0, 0};
        const step_t *s = pattern_at(t, b)->step;
        for (i = n = 0; i < NSTEP; i++) n += memcmp(&s[i], &empty, sizeof empty) != 0;
        tsp_byte(w, n);
        for (i = 0; i < NSTEP; i++)
            if (memcmp(&s[i], &empty, sizeof empty)) {
                if (!tsp_step_pack(v, &s[i])) w->ok = 0;
                tsp_byte(w, i); tsp_bytes(w, v, sizeof v);
            }
    }
    for (b = 0; b < NPAT; b++)
        for (i = 0; i < 4u; i++) tsp_byte(w, (uint8_t)pattern_at(t, b)->timing[i]);
    {
        uint8_t native[FP_SIZE + 1u], packed[FM6_PACKED];
        memcpy(native, fm6_patch[t], sizeof native);
        fm6_pack(native, packed);
        tsp_bytes(w, packed, sizeof packed);
        tsp_bytes(w, fm6_fn[t], FM6_NFN);
    }
    tsp_bytes(w, or_patch_of(k), OR_N);
    drum_patch_pack(dw, &drum_patch[t]);
    tsp_bytes(w, dw, sizeof dw);
    tessera_pack_track(blk, t);
    tsp_bytes(w, blk, sizeof blk);
    for (i = 0; i < XT_NB; i++)                         /* (in a record, FOLLOW RHYTHM KICK as SOURCE: TSP_FKICK) */
        tsp_byte(w, xt_record && XT_B[i] == tessera.follow_rhy ? TESS_FR_SAVED(XT_B[i][t]) : XT_B[i][t]);
    tsp_byte(w, (uint32_t)(tessera.midi_tr[t] + TESS_MIDI_TR));
    tsp_byte(w, tessera.follow_hold[t]); tsp_byte(w, tessera.sd_src[t]);
    tsp_bytes(w, pattern_dir[t], NPAT);
    for (i = 0; i < CHAIN_ROWS; i++) tsp_byte(w, chain_patterns[i][t]);
    if (tessera.pat_gen[t]) tsp_bytes(w, tessera_pg_slots(t), NPAT * TESS_PG_BYTES);
}

static void xtrk_put(tsp_w_t *w)
{
    xt_record = 1;                                      /* (cleared at the end: a copied track keeps its own values) */
    uint8_t c[CORD_PK_BYTES];
    uint32_t t, i, n;
    tsp_begin(w, TSP_XTRK, 1);
    tsp_byte(w, XT_VER); tsp_byte(w, NTRK);
    for (t = 0; t < PROJ_NTRK; t++) {
        const tessera_evolve_t *ev = &tessera.evolve[t];
        tsp_byte(w, ev->follow); tsp_byte(w, ev->br_to); tsp_byte(w, ev->lg_with);
        tsp_byte(w, tessera.follow_hold[t]); tsp_byte(w, tessera.sd_src[t]);
        tsp_byte(w, tessera.quad[t].link);
    }
    tsp_byte(w, tessera.sec_pc); tsp_byte(w, song.sel);
    cord_pack(c);
    for (i = n = 0; i < CORD_MAX; i++) n += xt_cord_out(c + i * 6u);
    tsp_byte(w, n);
    for (i = 0; i < CORD_MAX; i++)
        if (xt_cord_out(c + i * 6u)) { tsp_byte(w, i); tsp_bytes(w, c + i * 6u, 6u); }
    for (t = PROJ_NTRK; t < NTRK; t++) xt_trk_put(w, t);
    for (i = n = 0; i < RECORD_MAX; i++)
        n += recording[i].vel && (recording[i].owner & REC_OWNER_MASK) >= PROJ_NTRK * NPAT;
    tsp_u16(w, n);
    for (i = 0; i < RECORD_MAX; i++)
        if (recording[i].vel && (recording[i].owner & REC_OWNER_MASK) >= PROJ_NTRK * NPAT)
            tsp_bytes(w, &recording[i], sizeof recording[i]);
    xt_record = 0;
    tsp_end(w);
}

/* xt_trk_put's track at *pp (up to e) checked; with apply, into track t: 1 good (*pp past it), 0 refused (with
 * apply: checked by a pass without it first, so a bad one changes nothing) */
static int xt_trk_get(const uint8_t **pp, const uint8_t *e, uint32_t t, int apply)
{
    const uint8_t *p = *pp;
    uint32_t b, i, n;
#define XT_NEED(k) do { if ((uint32_t)(e - p) < (uint32_t)(k)) return 0; } while (0)
    track_t *k = &trk[t];
    uint32_t eng, gone;
    XT_NEED(3u);
    if (p[0] >= NENGINES || p[2] != P_COUNT) return 0;
    eng = p[0]; gone = !ENG_BUILT(eng);
    if (gone) eng = ENGI_FALLBACK;
    XT_NEED(3u + 2u * P_COUNT + 1u);
    if (p[3u + 2u * P_COUNT] >= NPAT) return 0;
    if (apply) {
        k->eng_req = (uint8_t)eng; k->user = 0; k->user_native = 0;
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(eng, i);
            int16_t s = (int16_t)tsp_u16_at(p + 3u + 2u * i);
            k->p[i] = param_reserved(i) ? 0 : gone && i >= P_E0 ? d->def : (int16_t)clamp(s, d->min, d->max);
        }
        k->preset = gone ? 0u : (uint8_t)(ENGINES[eng]->npresets ? p[1] % ENGINES[eng]->npresets : 0u);
        k->pattern = p[3u + 2u * P_COUNT];
    }
    p += 3u + 2u * P_COUNT + 1u;
    for (b = 0; b < NPAT; b++) {
        pattern_t *pt = pattern_at(t, b);
        XT_NEED(1u);
        n = *p++;
        if (n > NSTEP) return 0;
        XT_NEED(n * (1u + TSP_STEP_BYTES));
        if (apply)
            for (i = 0; i < NSTEP; i++) pt->step[i] = (step_t){{0}, 0, ST_REST, 0, 0, 0, 0, 0, 0, 0};
        for (i = 0; i < n; i++, p += 1u + TSP_STEP_BYTES) {
            step_t s;
            if (p[0] >= NSTEP || !tsp_step_unpack(&s, p + 1)) return 0;
            if (apply) pt->step[p[0]] = s;
        }
    }
    XT_NEED(NPAT * 4u);
    for (b = 0; b < NPAT; b++)
        for (i = 0; i < 4u; i++)
            if (apply) pattern_at(t, b)->timing[i] = (int16_t)clamp(p[b * 4u + i], TP[P_SLEN + i].min, TP[P_SLEN + i].max);
    p += NPAT * 4u;
    XT_NEED(FM6_PACKED + FM6_NFN + OR_N + DRUM_WIRE_BYTES + TESS_PK_TRACK);
    for (i = 0; i < FM6_PACKED; i++) if (p[i] > 127u) return 0;
    if (!fm6_fn_ok(p + FM6_PACKED) || !or_patch_ok(p + FM6_PACKED + FM6_NFN)) return 0;
    {
        drum_patch_t dp;
        const uint8_t *tb = p + FM6_PACKED + FM6_NFN + OR_N + DRUM_WIRE_BYTES;
        if (!drum_patch_unpack(&dp, p + FM6_PACKED + FM6_NFN + OR_N) || !drum_patch_valid(&dp)) return 0;
        if (!tessera_unpack_track(tb, t, 0)) return 0;
        if (apply) {
            uint8_t v[FP_SIZE + 1u];
            fm6_unpack(p, v);
            fm6_set_patch(t, v);
            memcpy(fm6_fn[t], p + FM6_PACKED, FM6_NFN);
            if (!or_set_patch(t, p + FM6_PACKED + FM6_NFN)) or_track_loaded(k);
            drum_patch[t] = dp;
            tessera_unpack_track(tb, t, 1);
        }
    }
    p += FM6_PACKED + FM6_NFN + OR_N + DRUM_WIRE_BYTES + TESS_PK_TRACK;
    XT_NEED(XT_NB + 3u + NPAT + CHAIN_ROWS);
    for (i = 0; i < XT_NB; i++) if (p[i] > XT_BMAX[i]) return 0;
    if (p[XT_NB] > 2u * TESS_MIDI_TR || p[XT_NB + 1u] > NTRK || p[XT_NB + 2u] > TESS_SD_KEYS) return 0;
    for (i = 0; i < NPAT; i++) if (p[XT_NB + 3u + i] >= SEQ_DIRS) return 0;
    for (i = 0; i < CHAIN_ROWS; i++) if (p[XT_NB + 3u + NPAT + i] >= NPAT) return 0;
    if (apply) {
        for (i = 0; i < XT_NB; i++) XT_B[i][t] = p[i];
        tessera.midi_tr[t] = (int8_t)((int32_t)p[XT_NB] - (int32_t)TESS_MIDI_TR);
        tessera.follow_hold[t] = p[XT_NB + 1u]; tessera.sd_src[t] = p[XT_NB + 2u];
        memcpy(pattern_dir[t], p + XT_NB + 3u, NPAT);
        for (i = 0; i < CHAIN_ROWS; i++) chain_patterns[i][t] = p[XT_NB + 3u + NPAT + i];
    }
    {
        uint32_t pg = p[XT_NB - 1u];   /* (PAT GEN, XT_B's last) */
        p += XT_NB + 3u + NPAT + CHAIN_ROWS;
        if (pg) {
            XT_NEED(NPAT * TESS_PG_BYTES);
            for (b = 0; b < NPAT; b++) if (!tessera_pg_check(t, p + b * TESS_PG_BYTES)) return 0;
            if (apply) tessera_pg_put(t, p);
            p += NPAT * TESS_PG_BYTES;
        }
    }
    if (apply) {
        memcpy(k->step, pattern_at(t, k->pattern)->step, sizeof k->step);
        for (i = 0; i < 4u; i++) k->p[P_SLEN + i] = pattern_at(t, k->pattern)->timing[i];
    }
    *pp = p;
    return 1;
#undef XT_NEED
}

/* the part checked whole (a length, a range, a step, a patch, a track of the Tessera block): 1 good. With apply, it is
 * loaded too (after tsp_restore of tracks 1..4): checked first, then applied, so a bad part changes nothing */
static int xtrk_read(const uint8_t *p, uint32_t len, int apply)
{
    const uint8_t *e = p + len;
    uint32_t t, i, n, ver, nr;
#define XT_NEED(k) do { if ((uint32_t)(e - p) < (uint32_t)(k)) return 0; } while (0)
    XT_NEED(2u);
    ver = p[0];
    if (ver < 1u || ver > XT_VER || p[1] != NTRK) return 0;
    nr = ver >= 2u ? 6u : 5u;                          /* (each track 1..4's references) */
    p += 2;
    XT_NEED(PROJ_NTRK * nr + 2u);
    for (t = 0; t < PROJ_NTRK; t++, p += nr)
        if (p[0] > NTRK || p[1] > NTRK || p[2] > NTRK || p[3] > NTRK || p[4] > TESS_SD_KEYS) return 0;
        else if (apply) {
            tessera_evolve_t *ev = &tessera.evolve[t];
            ev->follow = p[0]; ev->br_to = p[1]; ev->lg_with = p[2];
            tessera.follow_hold[t] = p[3]; tessera.sd_src[t] = p[4];
            if (nr > 5u) tessera.quad[t].link = (uint8_t)(p[5] & ~(1u << t));   /* (never its own track) */
        }
    if (p[1] >= NTRK) return 0;
    if (apply) { tessera.sec_pc = p[0]; song.sel = p[1]; }
    p += 2;
    XT_NEED(1u);
    n = *p++;
    XT_NEED(n * 7u);
    {
        cord_t got[CORD_MAX];
        uint8_t c[CORD_PK_BYTES];
        cord_pack(c);
        for (i = 0; i < n; i++, p += 7) {
            if (p[0] >= CORD_MAX) return 0;
            memcpy(c + p[0] * 6u, p + 1, 6u);
        }
        if (!cord_parse(c, got)) return 0;
        if (apply && n) {                  /* (these cords alone: the others as TSP_CORDS loaded them; a HOLD mod
                                            * among them plays as BI) */
            TESS_IRQ_OFF();
            for (i = 0; i < n; i++) cords[p[(int32_t)(i - n) * 7] ] = got[p[(int32_t)(i - n) * 7]];
            cord_masks();
            TESS_IRQ_ON();
        }
    }
    for (t = PROJ_NTRK; t < NTRK; t++)
        if (!xt_trk_get(&p, e, t, apply)) return 0;
    XT_NEED(2u);
    n = tsp_u16_at(p); p += 2;
    if (n > RECORD_MAX) return 0;
    XT_NEED(n * sizeof(recorded_note_t));
    for (i = 0; i < n; i++) {
        recorded_note_t r;
        memcpy(&r, p + i * sizeof r, sizeof r);
        if (!r.vel || (r.owner & REC_OWNER_MASK) < PROJ_NTRK * NPAT || (r.owner & REC_OWNER_MASK) >= NTRK * NPAT ||
            !recording_valid(&r)) return 0;
    }
    if (apply) {
        uint32_t at = 0;
        for (i = 0; i < n; i++) {
            while (at < RECORD_MAX && recording[at].vel) at++;
            if (at == RECORD_MAX) break;   /* (the ring full: the rest left out) */
            memcpy(&recording[at], p + i * sizeof recording[at], sizeof recording[at]);
        }
        recording_reindex();
    }
    p += n * sizeof(recorded_note_t);
    return p == e;
#undef XT_NEED
}

/* tracks 5..8 when a record has no XTRK (the FM-1's, a 4-track build's): a new project's, as project_new gives 1..4 */
static void xtrk_none(void)
{
    for (uint32_t k = PROJ_NTRK; k < NTRK; k++) {
        track_t *t = &trk[k];
        track_defaults(t);
        set_engine_of(t, TRK_DEF[k][0]);
        apply_preset_to(t, TRK_DEF[k][1]);
        if (TRK_DEF[k][0] != ENGI_DRUM) TRK_DEF_SCALE_OF(t);
        track_defaults_steps(t);
        pat_last[k] = 0;
        pat_sig[k] = steps_sig(t);
    }
    scale_share_q(TSEL, 0);                             /* (the project's scale, and its ROOT under KEY LINK) */
}
#endif
