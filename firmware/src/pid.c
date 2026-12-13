/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Central parameter IDs (pid.h). A track's and the global settings keep their descriptors where Melodee has them
 * (params.c TP, GP and the engines'); this file names them, says what each is for, and adds Tessera's (TX_DESC).
 * Left out: the reserved and retired ids (param_reserved, global_reserved, DIGITAL's OP ENV / OP LEVEL) and the
 * CPU meter. tests/pid_test.c keeps the list: an id changing meaning fails it (tests/pid_ids.txt). */
#include "pid.h"

static const char *const TX_N_MODE[] = {"STEP", "TURING", "EUCLID", "MARKOV", "MORPH", "ATLAS", "BOUNCE", "AWAKE", "POLY", "QUAD", "CONSTL", "SERIES",
                                        "CHORD", "ANSWER",
#if TESS_CELLS
                                        "CELLS",   /* (Tessera MIDI's: tessera.h TESS_ENG_CELLS) */
#endif
#if TESS_GROW
                                        "GROW",   /* (Tessera MIDI's: tessera.h TESS_ENG_GROW) */
#endif
};
static const char *const TX_N_QDIR[] = {"FWD", "BACK", "PEND", "RAND", "HOLD"};
static const char *const TX_N_DIV[] = {"OFF", "/1", "/2", "/3", "/4", "/5", "/6", "/7", "/8", "/9", "/10", "/11", "/12",
                                         "/13", "/14", "/15", "/16"};   /* (every n steps: no unit, "st" read as semitones) */
static const char *const TX_N_EVERY[] = {"OFF", "1", "2", "4", "8", "16"};
static const char *const TX_N_SCFOL[] = {"OFF", "ARC", "FORM", "1 BAR", "2 BAR", "4 BAR", "8 BAR"};   /* (SCENES FOLLOW: scene.c) */
static const char *const TX_N_ETFCC[] = {"OFF", "CC 7", "CC 11", "CUTOFF"};   /* (ENTRIES FADE CC: cord.c cord_mix_tick) */
#if TESS_CH_RHY   /* (gen.h) */
static const char *const TX_N_CHRHY[] = {"EVEN", "2-1-1", "1-1-2", "3-1", "PUSH"};   /* (CHORD RHYTHM: halves of BARS;
                                                     * gen.c gen_chord_slot) */
#endif
static const char *const TX_N_MDGATE[] = {"PLAY", "TRIG", "HELD"};   /* (five letters at most: a knob shows five) */   /* (FX > MODULAR's GATE: midi_out.c mo_gate) */
static const char *const TX_N_FORM[] = {"OFF", "AB", "ABAC", "ABCB", "AABA", "ABCA", "AABC"};
#if CORE_TRACKS > 4
static const char *const TX_N_FOLLOW[] = {"OFF", "T1", "T2", "T3", "T4", "T5", "T6", "T7", "T8"};
#else
static const char *const TX_N_FOLLOW[] = {"OFF", "T1", "T2", "T3", "T4"};
#endif
static const char *const TX_N_SDSRC[] = {"OFF", "T1", "T2", "T3", "T4",
#if TESSERA_TRACKS > 4
                                         "T5", "T6", "T7", "T8",   /* (Tessera MIDI: SOURCE any of the eight; KEYS is
                                                         * TESS_SD_KEYS, TESSERA_TRACKS + 1. Four names only, the knobs
                                                         * reached T5..T8 and showed KEYS and past the list) */
#endif
                                         "KEYS"};
_Static_assert(sizeof TX_N_SDSRC / sizeof TX_N_SDSRC[0] == TESS_SD_KEYS + 1u, "SOURCE: a name each, OFF .. KEYS");
static const char *const TX_N_BRMODE[] = {"COIN", "TOGGLE", "LATCH"};
static const char *const TX_N_LOGIC[] = {"OFF", "AND", "OR", "XOR", "NOT"};
static const char *const TX_N_COND[] = {"OFF", "1:2", "2:2", "1:4", "2:4", "3:4", "4:4", "1:8", "8:8", "FIRST", "!FIRST"};
static const char *const TX_N_NLMODE[] = {"STEP", "FIXED", "HIT"};
static const char *const TX_N_SRLOOP[] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                           "14", "15", "16"};
static const char *const TX_N_CSAUTO[] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "SEEK"};
static const char *const TX_N_NLLEN[] = {"1/32", "1/16", "1/8", "1/4", "1/2", "1/1"};
static const char *const TX_N_QLINK[] = {"OFF", "T1", "T2", "T12", "T3", "T13", "T23", "T123", "T4", "T14", "T24", "T124",
                                         "T34", "T134", "T234", "T1234"};   /* (a mask of tracks; never the track's own) */
static const char *const TX_N_QRANGE[] = {"3 OCT", "1 OCT", "2 OCT", "+-1"};
static const char *const TX_N_QMOVE[] = {"STOP", "DOWN", "UP", "RAND"};
static const char *const TX_N_CSFILL[] = {"OFF", "ARP"};
#if GEN_CS_PLANET
static const char *const TX_N_CSPLAN[] = {"OFF", "ON"};
#endif
#if TESSERA_MIDI_ONLY
static const char *const TX_N_PCSTEPS[] = {"OFF", "2", "3", "4", "5", "6", "7", "8"};   /* (PC SEQ's STEPS) */
#endif
static const char *const TX_N_CHPROG[] = {"POP", "50S", "2-5-1", "CIRCLE", "TWO", "DRONE", "WALK", "USER"};   /* (GEN_CH_*) */
static const char *const TX_N_CHBARS[] = {"1/2", "1", "2", "4"};
static const char *const TX_N_CHHIT[] = {"HOLD", "BEAT", "STEP", "OFFBEAT"
#if TESS_CHOPS
                                         , "DOUBLE", "BUBBLE"   /* (the chops: an 8-track build's) */
#if TESS_GENRE2
                                         , "STAB"   /* (genre tools 8: not Tessera MIDI) */
#endif
#endif
                                        };   /* (GEN_CH_*) */
_Static_assert(sizeof TX_N_CHHIT / sizeof TX_N_CHHIT[0] == GEN_CH_HITS, "CHORD HIT: a name a value");
static const char *const TX_N_GRP4[] = {"TOM", "CLAP", "HATOP", "RIM", "BELL"};
#if TESS_ATLAS_BANKS
static const char *const TX_N_GRBANK[] = {"ALL", "DUB", "REGGAE", "TECHNO", "HIP-HOP", "DNB", "HOUSE", "AMBIENT", "BREAKS",
                                          "ELECTRO", "GARAGE", "HALFTIME", "DOWNTEMPO", "AFRO"};   /* (GEN_AB_*) */
_Static_assert(sizeof TX_N_GRBANK / sizeof TX_N_GRBANK[0] == GEN_AB_N, "ATLAS BANK: a name a bank");
#endif
#if TESS_FLOURISH
static const char *const TX_N_FLWHERE[] = {"OFF", "BAR 2", "BAR 4", "BAR 8"};
static const char *const TX_N_FLWHAT[] = {"DOUBLE", "DROP", "ECHO", "OCTAVE"};   /* (FL_*) */
static const char *const TX_N_FLHEAT[] = {"1", "2", "3"};
#endif
#if TESS_KIT_FROM
static const char *const TX_N_KFROM[] = {"OWN", "T1", "T2", "T3", "T4", "T5", "T6", "T7", "T8"};
_Static_assert(sizeof TX_N_KFROM / sizeof TX_N_KFROM[0] == TESSERA_TRACKS + 1u, "KIT FROM: a name a track");
#endif
#if TESS_GEN_FIT
static const char *const TX_N_GNLANE[] = {"ALL", "BD", "SD", "CP", "CH", "OH", "TM", "RS", "CB"};   /* (DV_* lanes) */
static const char *const TX_N_GNRANGE[] = {"OFF", "1 OCT", "2 OCT", "3 OCT"};
_Static_assert(sizeof TX_N_GNLANE / sizeof TX_N_GNLANE[0] == TESS_GN_LANES + 1u, "LANE: a name a lane");
_Static_assert(sizeof TX_N_GNRANGE / sizeof TX_N_GNRANGE[0] == TESS_GN_RANGE + 1u, "RANGE: a name a range");
_Static_assert(sizeof TX_N_FLWHAT / sizeof TX_N_FLWHAT[0] == FL_WHATS, "FLOURISH WHAT: a name a move");
#endif
static const char *const TX_N_SPLITHOW[] = {"DOUBLE", "PUSH", "MIX"};   /* (TESS_SPLIT_*) */
static const char *const TX_N_FHOW[] = {"SAME", "CHORD", "CONTRA", "BASS", "CANON1", "CANON2", "CANON3", "CANON4",
                                        "CANON5", "CANON6", "CANON7", "CANON8", "HARM"};   /* (TESS_FH_*) */
static const char *const TX_N_FRHY[] = {"OWN", "SOURCE", "BOTH"
#if TESS_FR_KICKS
                                        , "KICK"   /* (an 8-track build's: an ATLAS source's kick part) */
#endif
#if TESS_GENRE
                                        , "NOKICK", "AFTER"   /* (the genre tools: off the kicks, the step after one) */
#endif
                                       };   /* (TESS_FR_*) */
_Static_assert(sizeof TX_N_FRHY / sizeof TX_N_FRHY[0] == TESS_FR_COUNT, "FOLLOW RHYTHM: a name a value");
static const char *const TX_N_RATCH[] = {"x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8"};
#if TESS_OXI
static const char *const TX_N_SHAPE[] = {"EVEN", "ACCEL", "DECEL", "SWELL", "FADE"};   /* (SUB_EVEN ..) */
#else
static const char *const TX_N_SHAPE[] = {"EVEN", "ACCEL", "DECEL"};   /* (SUB_EVEN ..) */
#endif
static const char *const TX_N_KEYLINK[] = {"OWN", "LINKED"};
static const char *const TX_N_MIDICH[] = {"AUTO", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                          "14", "15", "16", "OFF"};   /* (TESS_MIDI_OFF) */
static const char *const TX_N_ANORDER[] = {"PLAYED", "REVERSE", "SHUFFLE"};   /* (TESS_AN_*) */
static const char *const TX_N_ANLEN[] = {"SHORT", "MID", "LONG"};
static const char *const TX_N_ANCHORD[] = {"ARP", "TRUE"};   /* (TESS_AN_*) */
static const char *const TX_N_ANMODE[] = {"REPLY", "BEND"};   /* (TESS_AN_*) */
static const char *const TX_N_SDKEEP[] = {"FREE", "RHYTHM", "PITCH"};   /* (TESS_SD_*) */
static const char *const TX_N_SVHOW[] = {"DRIFT", "ADORN", "SERIAL"};   /* (TESS_SV_*) */
static const char *const TX_N_SOUND[] = {"ON", "OFF"};
static const char *const TX_N_PATGEN[] = {"OFF", "ON"};
static const char *const TX_N_DMAP[] = {"GM", "ROW"};
static const char *const TX_N_PHRASE[] = {"4", "8", "16"
#if TESS_PHRASE_LONG
                                          , "32", "64"   /* (an 8-track build's) */
#endif
                                         };   /* (form_chain.c FC_PHRASE_BARS) */
static const char *const TX_N_FCFOLLOW[] = {"FOLLOW", "OWN"};
static const char *const TX_N_ETSTYLE[] = {"CUT", "FADE"};   /* (entries.c) */
static const char *const TX_N_MVSTYLE[] = {"DUB", "TECHNO", "HOUSE", "HIP-HOP", "DNB"};   /* (entries.c MV_RULES) */
static const char *const TX_N_ETROLE[] = {"AUTO", "BASS", "RHYTHM", "HARMONY", "MELODY", "ANCHOR",
#if TESSERA_TRACKS > 4
                                          "TURNS",   /* (tracks 5..8: turns with the track four below, entries.c) */
#endif
};
static const char *const TX_N_ETORDER[] = {"AUTO", "1ST", "2ND", "3RD", "4TH"};
static const char *const TX_N_SEQDIR[] = {"FWD", "BACK", "PEND", "FOLD", "RAND", "DRUNK"};   /* (SEQ_*) */
static const char *const TX_N_SDIR[] = {"UP", "DOWN", "ALT"};   /* (TESS_STR_*) */
static const char *const TX_N_CWHEN[] = {"OFF", "LAST", "LAST 2", "ODD", "CHANGE", "RAND"};   /* (TESS_CW_*) */
static const char *const TX_N_CBY[] = {"-2 ST", "-1 ST", "+1 ST", "+2 ST", "+3 ST", "+1 DEG", "+2 DEG", "INV+",
                                       "INV-", "OCT+", "TOP", "LEAD",
#if TESS_CH_NOTES
                                       "NOTES", "STEPS",
#endif
                                       };   /* (TESS_CB_*) */
_Static_assert(sizeof TX_N_CBY / sizeof TX_N_CBY[0] == TESS_CB_N, "CHORD MOVE BY: a name a move");
#if TESS_DLANES                                         /* (a drum lane's: SEQ > LANE, LANE+) */
static const char *const TX_N_DLDIV[] = {"TRK", "1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR"};
static const char *const TX_N_DLRAT[] = {"STEP", "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8"};
static const char *const TX_N_DLCOND[] = {"OFF", "1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "3:4", "4:4", "1:8",
                                          "8:8", "FILL", "!FILL", "1ST", "!1ST"};   /* (core.h SC_*; five letters) */
#endif
#if TESS_CH_NOTES
static const char *const TX_N_CHODEG[] = {"ST", "DEG"};
#if TESSERA_MIDI_ONLY
static const char *const TX_N_CHSPR[] = {"OFF", "+1", "+2", "+3"};   /* (octaves: a column holds five letters) */
static const char *const TX_N_CHBASS[] = {"OFF", "-1", "-2"};
static const char *const TX_N_CHRR[] = {"OFF", "CHORD", "ROUND"};
#endif
#if TESSERA_MIDI_ONLY
static const char *const TX_N_CHBCH[] = {"SAME", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                         "14", "15", "16"};
static const char *const TX_N_ETCELL[] = {"AUTO", "IN", "OUT", "FADE"};   /* (entries.c ET_G_*) */
#if TESSERA_MIDI_ONLY
static const char *const TX_N_RTPORT[] = {"ALL", tm_dev_nm[0], tm_dev_nm[1], tm_dev_nm[2], tm_dev_nm[3]};   /* (tessera.h
                                                         * TESS_RT_PORTS; the devices' names: params.c tm_dev_nm) */
#else
static const char *const TX_N_RTPORT[] = {"ALL", "DEV 1", "DEV 2", "DEV 3", "DEV 4"};   /* (tessera.h TESS_RT_PORTS) */
#endif
static const char *const TX_N_RTCH[] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                        "14", "15", "16"};
static const char *const TX_N_CRMODE[] = {"OFF", "PITCH", "GATE", "TRIG", "ENV", "LFO", "MOD", "CLOCK", "RESET"};
static const char *const TX_N_CRRANGE[] = {"AUTO", "5V BI", "0-10V", "0-5V"};   /* (tessera.h CR_R_*) */
static const char *const TX_N_CRIN[] = {"OFF", "CV", "GATE", "CLOCK", "NOTE T1", "NOTE T2", "NOTE T3", "NOTE T4",
                                         "NOTE T5", "NOTE T6", "NOTE T7", "NOTE T8"};   /* (CR_IN_*) */
static const char *const TX_N_II[] = {"OFF", "JF", "JF 1", "JF 2", "JF 3", "JF 4", "JF 5", "JF 6", "W/", "W/ 1", "W/ 2",
                                      "W/ 3", "W/ 4", "JF UNI", "W/ UNI", "JF KIT"};   /* (II_*) */
static const char *const TX_N_IINOTES[] = {"HELD", "PLUCK"};
#endif
#endif
#if TESS_ARP_X
static const char *const TX_N_ARFAST[] = {"OFF", "10HZ", "12HZ", "15HZ", "20HZ", "25HZ", "30HZ", "40HZ", "50HZ", "60HZ"};
static const char *const TX_N_AROCT[] = {"UP", "UP/DN", "EACH"};   /* (TESS_AO_*; five letters: a knob shows five) */
static const char *const TX_N_ARRST[] = {"OFF", "CHORD", "BAR"};    /* (TESS_AR_*) */
static const char *const TX_N_ARSRC[] = {"KEYS", "T1", "T2", "T3", "T4"
#if TESSERA_TRACKS > 4
                                         , "T5", "T6", "T7", "T8"
#endif
                                         , "AUTO"};                         /* (TESS_AR_AUTO) */
static const char *const TX_N_ARRAT[] = {"x1", "x2", "x3", "x4"};
static const char *const TX_N_ARACC[] = {"OFF", "ON"};
static const char *const TX_N_ARGATE[] = {"AUTO", "10%", "25%", "50%", "75%", "100%", "TIE"};
#endif
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY                  /* (Cosmati's and the Daisy's routing, an EXT track's) */
static const char *const TX_N_CHSPR[] = {"OFF", "+1", "+2", "+3"};
static const char *const TX_N_CHBASS[] = {"OFF", "-1", "-2"};
static const char *const TX_N_CHRR[] = {"OFF", "CHORD", "ROUND"};
static const char *const TX_N_CHBCH[] = {"SAME", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                         "14", "15", "16"};
static const char *const TX_N_RTPORT[] = {"ALL", "DEV 1", "DEV 2", "DEV 3", "DEV 4"};
static const char *const TX_N_RTCH[] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13",
                                        "14", "15", "16"};
#endif
static const char *const TX_N_BUSMODE[] = {"SUM", "MAX", "MIN", "DIFF"};   /* (cord.h CB_*) */
static const char *const TX_N_BUSLAG[] = {"OFF", "10 ms", "20 ms", "50 ms", "100 ms", "200 ms", "500 ms", "1 s", "2 s",
                                          "5 s", "10 s", "20 s"};   /* (cord.c CORD_LAG_STEP) */
static const char *const TX_N_PLLEN[] = {"FREE", "1", "2", "3", "4", "5", "6", "8", "10", "12", "15", "20", "25", "30",
                                         "40", "45", "60", "75", "90", "120", "180", "240"};   /* (planner.c PL_MIN) */
static const char *const TX_N_PLSHAPE[] = {"ARCH", "RISE", "FALL", "PLATEAU", "VALLEY", "WAVES", "BUILDS", "STEPS",
                                           "FLAT", "USER"};
#if TESSERA_MIDI_ONLY
static const char *const TX_N_PLEND[] = {"STOP", "LOOP", "NEW", "FREE", "NEXT"};   /* (NEXT: Tessera MIDI's, planner.c) */
#else
static const char *const TX_N_PLEND[] = {"STOP", "LOOP", "NEW", "FREE"};
#endif
static const char *const TX_N_TUNE[] = {"OFF", "USR1", "USR2", "USR3", "USR4"};   /* (tune.h: the slots' own names
                                                                                   * where shown, params.c) */
static const char *const TX_N_ACCMODE[] = {"WRAP", "PING", "CLAMP"};    /* (TESS_ACC_*) */
static const char *const TX_N_QEVERY[] = {"/1", "/2", "/3", "/4", "/6", "/8", "/16"};   /* (every n steps, as TX_N_DIV) */

/* the ranges tessera_param_set keeps (PULSES and ROT: at most STEPS, below STEPS, as it says) */
static const param_desc_t TX_DESC[TX_COUNT] = {
    [TX_MODE] = PE("MODE", TX_N_MODE, 0),
    [TX_TUR_LEN] = {"LENGTH", F_INT, 2, 16, 16, 0, "steps"},
    [TX_TUR_PROB] = PD("PROB", F_PCT, 0, 100, 0),
    [TX_TUR_SPAN] = {"SPAN", F_INT, 1, 3, 2, 0, "oct"},
    [TX_EUC_STEPS] = {"STEPS", F_INT, 1, 32, 16, 0, "steps"},
    [TX_EUC_PULSES] = PD("PULSE", F_INT, 0, 32, 4),
    [TX_EUC_ROT] = PD("ROT", F_INT, 0, 31, 0),
    [TX_MKV_LEAP] = PD("LEAP", F_PCT, 0, 100, 25),
    [TX_MKV_DENS] = PD("DENS", F_PCT, 5, 100, 70),
    [TX_MKV_SPAN] = {"SPAN", F_INT, 1, 3, 2, 0, "oct"},
    [TX_MRP_POS] = PD("POS", F_PCT, 0, 127, 64),
    [TX_MRP_SNPA] = PD("SNP A", F_INT, 0, 7, 0),
    [TX_MRP_SNPB] = PD("SNP B", F_INT, 0, 7, 2),
    [TX_EV_LOCK] = PD("LOCK", F_PCT, 0, 100, 0),
    [TX_EV_EVERY] = {"EVERY", F_ENUM, 0, 5, 0, TX_N_EVERY, "bar"},
    [TX_EV_AMOUNT] = PD("AMOUNT", F_PCT, 0, 100, 30),
    [TX_EV_SEED] = PD("ROLL", F_INT, 1, 128, 1),    /* (TESS_SEED_MAX; a new track picks one at random) */
    [TX_FM_FORM] = PE("FORM", TX_N_FORM, 0),
    [TX_FM_CONTRAST] = PD("CONTR", F_PCT, 0, 100, 60),
    [TX_FM_FLOURISH] = PD("FLRSH", F_SEMI, -12, 12, 0),
    [TX_TW_SHIFT] = PD("SHIFT", F_SEMI, -24, 24, 0),
    [TX_TW_DROP] = PD("DROP", F_PCT, 0, 100, 0),
    [TX_TW_HUMAN] = PD("HUMAN", F_PCT, 0, 100, 0),
    [TX_TW_FOLLOW] = PE("FOLLOW", TX_N_FOLLOW, 0),
    [TX_GRD_X] = PD("X", F_INT, 0, 255, 128),
    [TX_GRD_Y] = PD("Y", F_INT, 0, 255, 128),
    [TX_GRD_DENS] = PD("DENS", F_PCT, 0, 100, 50),
    [TX_BNC_SPEED] = PD("SPEED", F_INT, 1, 64, 24),
    [TX_BNC_ANGLE] = PD("ANGLE", F_INT, 0, 90, 37),
    [TX_BNC_BALLS] = PD("BALLS", F_INT, 1, 5, 1),     /* 5: FALL (gen.h GEN_BOUNCE_FALL) */
    [TX_AWK_LENA] = PD("LEN A", F_INT, 1, 16, 8),
    [TX_AWK_LENB] = PD("LEN B", F_INT, 1, 16, 7),
    [TX_AWK_PROB] = PD("PROB", F_PCT, 0, 100, 100),
    [TX_POL_DIV1] = {"DIV 1", F_ENUM, 0, 16, 4, TX_N_DIV, ""},
    [TX_POL_DIV2] = {"DIV 2", F_ENUM, 0, 16, 3, TX_N_DIV, ""},
    [TX_POL_DIV3] = {"DIV 3", F_ENUM, 0, 16, 0, TX_N_DIV, ""},
    [TX_POL_DIV4] = {"DIV 4", F_ENUM, 0, 16, 0, TX_N_DIV, ""},
    [TX_POL_SPAN] = PD("SPAN", F_INT, 1, 3, 1),
    [TX_TW_BRANCH] = PD("BRANCH", F_PCT, 0, 100, 0),
    [TX_TW_BR_TO] = PE("TO", TX_N_FOLLOW, 0),
    [TX_TW_BR_MODE] = PE("BR MODE", TX_N_BRMODE, 0),
    [TX_TW_LOGIC] = PE("LOGIC", TX_N_LOGIC, 0),
    [TX_TW_LG_WITH] = PE("WITH", TX_N_FOLLOW, 0),
    [TX_TW_COND] = PE("COND", TX_N_COND, 0),
    [TX_ORG_SPEED] = PD("SPEED", F_INT, 0, 100, 50),
    [TX_ORG_RATE] = PD("RATE", F_INT, 0, 100, 50),
    [TX_QD_DIR] = PE("DIR", TX_N_QDIR, 0),
    [TX_QD_PROB] = PD("PROB", F_PCT, 0, 100, 100),
    [TX_QD_LINK] = PE("LINK", TX_N_QLINK, 0),
    [TX_NL_MODE] = PE("LENGTH", TX_N_NLMODE, 0),
    [TX_NL_LEN] = PE("LEN", TX_N_NLLEN, 2),
    [TX_NL_KEYS] = PD("KEYS", F_INT, 1, 4, 4),
    [TX_CS_Y] = PD("Y", F_INT, 0, 14, 7),
    [TX_CS_DENS] = PD("DENS", F_PCT, 0, 100, 50),
    [TX_CS_SIZE] = PD("SIZE", F_INT, 0, 7, 2),
    [TX_CS_AUTO] = PE("AUTO", TX_N_CSAUTO, 0),
    [TX_SR_START] = PD("START", F_INT, 0, 127, 0),
    [TX_SR_INTV] = PD("INTV", F_INT, 1, 7, 1),
    [TX_SR_LOOP] = PE("LOOP", TX_N_SRLOOP, 0),
    [TX_QD_RANGE] = PE("RANGE", TX_N_QRANGE, 0),
    [TX_QD_MOVE1] = PE("MOVE 1", TX_N_QMOVE, 0),
    [TX_QD_MOVE2] = PE("MOVE 2", TX_N_QMOVE, 0),
    [TX_QD_MOVE3] = PE("MOVE 3", TX_N_QMOVE, 0),
    [TX_QD_MOVE4] = PE("MOVE 4", TX_N_QMOVE, 0),
    [TX_QD_EVERY1] = PE("EVERY 1", TX_N_QEVERY, 3),
    [TX_QD_EVERY2] = PE("EVERY 2", TX_N_QEVERY, 3),
    [TX_QD_EVERY3] = PE("EVERY 3", TX_N_QEVERY, 3),
    [TX_QD_EVERY4] = PE("EVERY 4", TX_N_QEVERY, 3),
    [TX_CS_LEN] = PD("LEN", F_INT, 1, 16, 16),
    [TX_CS_FILL] = PE("FILL", TX_N_CSFILL, 0),
#if GEN_CS_PLANET
    [TX_CS_PLANET] = PE("PLANET", TX_N_CSPLAN, 0),
#endif
#if TESSERA_MIDI_ONLY
    [TX_PC_STEPS] = PE("STEPS", TX_N_PCSTEPS, 0),
    [TX_PC_EVERY] = PD("EVERY", F_INT, 1, 64, 1),
#endif
    [TX_CH_PROG] = PE("PROG", TX_N_CHPROG, 0),
    [TX_CH_BARS] = PE("BARS", TX_N_CHBARS, 1),
    [TX_CH_HIT] = PE("HIT", TX_N_CHHIT, 0),
    [TX_CH_OCT] = PD("OCT", F_INT, -2, 2, 0),
    [TX_GRD_KICK] = PD("KICK", F_PCT, 0, 100, 100),
    [TX_GRD_SNR] = PD("SNR", F_PCT, 0, 100, 100),
    [TX_GRD_HAT] = PD("HAT", F_PCT, 0, 100, 100),
    [TX_GRD_TOMS] = PD("TOMS", F_PCT, 0, 100, 0),
    [TX_CH_ULEN] = PD("LEN", F_INT, 1, 8, 4),
    [TX_SV_LOCK] = PD("LOCK", F_PCT, 0, 100, 50),
    [TX_SV_EVERY] = {"EVERY", F_ENUM, 0, 5, 1, TX_N_EVERY, "bar"},
    [TX_SV_AMOUNT] = PD("AMOUNT", F_PCT, 0, 100, 0),
    [TX_GRD_PART4] = PE("PART4", TX_N_GRP4, 0),
    [TX_SUB_RATCH] = PE("RATCH", TX_N_RATCH, 0),
    [TX_SUB_CHANCE] = PD("CHANCE", F_PCT, 0, 100, 100),
    [TX_CH_BREATH] = PD("BREATH", F_PCT, 0, 100, 0),
    [TX_EN_ARC] = PD("ARC", F_PCT, 0, 100, 0),
    [TX_EN_RESTS] = PD("RESTS", F_PCT, 0, 100, 0),
    [TX_AN_VARY] = PD("VARY", F_PCT, 0, 100, 30),
    [TX_AN_ECHO] = PD("ECHO", F_PCT, 0, 100, 20),
    [TX_AN_FADE] = PD("FADE", F_PCT, 0, 100, 33),
    [TX_AN_ORDER] = PE("ORDER", TX_N_ANORDER, 0),
    [TX_AN_SHIFT] = PD("SHIFT", F_INT, 0, 7, 2),
    [TX_AN_SPACE] = PD("SPACE", F_PCT, 0, 100, 25),
    [TX_AN_LEN] = PE("LEN", TX_N_ANLEN, 1),
    [TX_SUB_SHAPE] = PE("SHAPE", TX_N_SHAPE, 0),
    [TX_MIDI_CH] = PE("MIDI CH", TX_N_MIDICH, 0),
    [TX_KEY_LINK] = PE("KEY", TX_N_KEYLINK, 1),
    [TX_QNT_LINK] = PE("QNT", TX_N_KEYLINK, 1),
    [TX_SD_SOURCE] = PE("SOURCE", TX_N_SDSRC, 0),
    [TX_SD_KEEP] = PE("KEEP", TX_N_SDKEEP, 0),
    [TX_SUB_HUMAN] = {"HUMAN", F_INT, 0, TESS_HUMAN_MS, 0, 0, "ms"},
    [TX_ACC_LIMIT] = {"LIMIT", F_INT, 1, TESS_ACC_LIMIT, TESS_ACC_LIMIT_DEF, 0, 0},
    [TX_ACC_MODE] = PE("MODE", TX_N_ACCMODE, 0),
    [TX_SD_GRAVITY] = {"GRAVITY", F_INT, 0, 100, 0, 0, "%"},
    [TX_SV_HOW] = PE("HOW", TX_N_SVHOW, 0),
    [TX_EN_LEVEL] = PD("LEVEL", F_INT, -100, 100, 0),
    [TX_EN_DEPTH] = PD("DEPTH", F_PCT, 0, 100, 100),
    [TX_FM_DEVELOP] = PD("DEVLP", F_PCT, 0, 100, 0),
    [TX_MIDI_TR] = {"TRANS", F_INT, -TESS_MIDI_TR, TESS_MIDI_TR, 0, 0, "st"},
    [TX_TUNE] = PE("TUNE", TX_N_TUNE, 0),
    [TX_SOUND] = PE("SOUND", TX_N_SOUND, 0),
    [TX_FC_FORM] = PE("FORM", TX_N_FORM, 0),
    [TX_FC_PHRASE] = {"PHRASE", F_ENUM, 0, TESS_FC_PHRASES - 1, 1, TX_N_PHRASE, "bar"},
    [TX_FC_WANDER] = PD("WANDER", F_PCT, 0, 100, 0),
    [TX_FC_REP1] = {"REP1", F_INT, 1, 8, 1, 0, "x"},
    [TX_FC_REP2] = {"REP2", F_INT, 1, 8, 1, 0, "x"},
    [TX_FC_REP3] = {"REP3", F_INT, 1, 8, 1, 0, "x"},
    [TX_FC_REP4] = {"REP4", F_INT, 1, 8, 1, 0, "x"},
    [TX_FC_FOLLOW] = PE("CHAIN", TX_N_FCFOLLOW, 0),
    [TX_FC_SKIP] = PD("SKIP", F_PCT, 0, 100, 0),
    [TX_ET_AMOUNT] = PD("ENTRIES", F_PCT, 0, 100, 0),
    [TX_ET_DWELL] = {"DWELL", F_INT, 1, 8, 2, 0, "ph"},
    [TX_ET_STYLE] = PE("STYLE", TX_N_ETSTYLE, 1),
    [TX_ET_FADE] = {"FADE", F_INT, 1, 4, 2, 0, "bar"},
    [TX_ET_ROLE] = PE("ROLE", TX_N_ETROLE, 0),
    [TX_ET_ORDER] = PE("ORDER", TX_N_ETORDER, 0),
    [TX_SEQ_DIR] = PE("DIR", TX_N_SEQDIR, 0),
    [TX_PL_LENGTH] = {"LENGTH", F_ENUM, 0, 21, 0, TX_N_PLLEN, "min"},
    [TX_PL_SHAPE] = PE("SHAPE", TX_N_PLSHAPE, 0),
    [TX_PL_PEAK] = PD("PEAK", F_PCT, 0, 100, 62),
    [TX_PL_COUNT] = {"COUNT", F_INT, 2, 8, 3, 0, ""},
    [TX_PL_END] = PE("END", TX_N_PLEND, 0),
    [TX_PL_USER1] = PD("USER1", F_PCT, 0, 100, 10),
    [TX_PL_USER2] = PD("USER2", F_PCT, 0, 100, 30),
    [TX_PL_USER3] = PD("USER3", F_PCT, 0, 100, 55),
    [TX_PL_USER4] = PD("USER4", F_PCT, 0, 100, 80),
    [TX_PL_USER5] = PD("USER5", F_PCT, 0, 100, 100),
    [TX_PL_USER6] = PD("USER6", F_PCT, 0, 100, 75),
    [TX_PL_USER7] = PD("USER7", F_PCT, 0, 100, 40),
    [TX_PL_USER8] = PD("USER8", F_PCT, 0, 100, 10),
    [TX_MACRO1] = PD("MACRO 1", F_PCT, 0, 100, 0),
    [TX_MACRO2] = PD("MACRO 2", F_PCT, 0, 100, 0),
    [TX_MACRO3] = PD("MACRO 3", F_PCT, 0, 100, 0),
    [TX_MACRO4] = PD("MACRO 4", F_PCT, 0, 100, 0),
    [TX_TW_HOLD] = PE("HOLD", TX_N_FOLLOW, 0),
    [TX_FC_KEYB] = PD("KEY B", F_SEMI, -12, 12, 0),
    [TX_FC_KEYC] = PD("KEY C", F_SEMI, -12, 12, 0),
    [TX_SUB_SPLIT] = PD("SPLIT", F_PCT, 0, 100, 0),
    [TX_SUB_SPLIT_HOW] = PE("HOW", TX_N_SPLITHOW, 0),
    [TX_TW_FHOW] = PE("HOW", TX_N_FHOW, 0),
    [TX_TW_FRHY] = PE("RHYTHM", TX_N_FRHY, 0),
    [TX_PAT_GEN] = PE("PAT GEN", TX_N_PATGEN, 0),
    [TX_MIDI_DMAP] = PE("MAP", TX_N_DMAP, 0),
    [TX_CH_STRUM] = {"STRUM", F_INT, 0, TESS_STRUM_MS, 0, 0, "ms"},
    [TX_CH_SDIR] = PE("DIR", TX_N_SDIR, 0),
    [TX_BUSA_MODE] = PE("MODE", TX_N_BUSMODE, 0),
    [TX_BUSA_LAG] = PE("LAG", TX_N_BUSLAG, 0),
    [TX_BUSB_MODE] = PE("MODE", TX_N_BUSMODE, 0),
    [TX_BUSB_LAG] = PE("LAG", TX_N_BUSLAG, 0),
#if TESS_BUS_CD
    [TX_BUSC_MODE] = PE("MODE", TX_N_BUSMODE, 0),
    [TX_BUSC_LAG] = PE("LAG", TX_N_BUSLAG, 0),
    [TX_BUSD_MODE] = PE("MODE", TX_N_BUSMODE, 0),
    [TX_BUSD_LAG] = PE("LAG", TX_N_BUSLAG, 0),
#endif
    [TX_MOD_DEPTH] = PD("MOD DEPTH", F_PCT, 0, 100, 100),
    [TX_AN_CHORD] = PE("CHORD", TX_N_ANCHORD, 0),
    [TX_AN_MODE] = PE("MODE", TX_N_ANMODE, 0),
    [TX_AN_TIME] = PD("TIME", F_INT, 1, 16, 3),
    [TX_AN_BREAK] = PD("BREAK", F_PCT, 0, 100, 0),
    [TX_SECTION_PC] = PE("SEC PC", TX_N_PATGEN, 0),
    [TX_CH_WHEN] = PE("WHEN", TX_N_CWHEN, 0),
    [TX_CH_BY] = PE("BY", TX_N_CBY, TESS_CB_UP2),
#if TESS_ATLAS_BANKS
    [TX_GRD_BANK] = PE("BANK", TX_N_GRBANK, 0),
#endif
#if TESS_FLOURISH
    [TX_FL_WHERE] = PE("WHERE", TX_N_FLWHERE, 0),
    [TX_FL_WHAT] = PE("WHAT", TX_N_FLWHAT, 0),
    [TX_FL_HEAT] = PE("HEAT", TX_N_FLHEAT, 0),
#endif
#if TESS_KIT_FROM
    [TX_KIT_FROM] = PE("FROM", TX_N_KFROM, 0),
#endif
#if TESS_GEN_FIT
    [TX_GN_LANE] = PE("LANE", TX_N_GNLANE, 0),
    [TX_GN_RANGE] = PE("RANGE", TX_N_GNRANGE, 0),
#endif
#if TESS_CH_NOTES
    [TX_CH_OFS1] = PD("NOTE 1", F_INT, -12, 12, 0),
    [TX_CH_OFS2] = PD("NOTE 2", F_INT, -12, 12, 0),
    [TX_CH_OFS3] = PD("NOTE 3", F_INT, -12, 12, 0),
    [TX_CH_OFS4] = PD("NOTE 4", F_INT, -12, 12, 0),
    [TX_CH_ODEG] = PE("IN", TX_N_CHODEG, 0),
    [TX_CH_SLEN] = PD("STEPS", F_INT, 1, 16, 4),
#endif
#if TESS_MIDI_FX
    [TX_CH_SPREAD] = PE("SPREAD", TX_N_CHSPR, 0),
    [TX_CH_BASS] = PE("BASS", TX_N_CHBASS, 0),
    [TX_CH_BASSCH] = PE("BASS", TX_N_CHBCH, 0),
    [TX_CH_RR] = PE("SPREAD", TX_N_CHRR, 0),
    [TX_CH_RRN] = PD("COUNT", F_INT, 2, 8, 6),
    [TX_RT_PORT] = PE("PORT", TX_N_RTPORT, 0),
    [TX_RT_SPLO] = PD("LO", F_RTNOTE, 0, 127, 0),
    [TX_RT_SPHI] = PD("HI", F_RTNOTE, 0, 127, 127),
    [TX_RT_SPCH] = PE("SPLIT", TX_N_RTCH, 0),
    [TX_RT_VLAT] = PD("VEL AT", F_RTVEL, 0, TESS_RT_GEN, 0),
    [TX_RT_VLCH] = PE("VEL CH", TX_N_RTCH, 0),
    [TX_RT_PROG] = PD("PROG", F_DLOFF, 0, 128, 0),
    [TX_RT_BANKM] = PD("BANK", F_RTBANK, 0, 128, 0),
    [TX_RT_BANKL] = PD("SUB", F_RTBANK, 0, 128, 0),
    [TX_RT_PROGA] = PD("A", F_DLOFF, 0, 128, 0),
    [TX_RT_PROGB] = PD("B", F_DLOFF, 0, 128, 0),
    [TX_RT_PROGC] = PD("C", F_DLOFF, 0, 128, 0),
    [TX_MD_ACC] = PD("ACC", F_DLOFF, 0, 119, 0),
    [TX_MD_SLIDE] = PD("SLIDE", F_DLOFF, 0, 119, 0),
    [TX_MD_FINE] = {"FINE", F_INT, -50, 50, 0, 0, "ct"},
    [TX_MD_GATE] = {"GATE", F_ENUM, 0, 2, 0, TX_N_MDGATE, ""},
#endif
#if TESSERA_MIDI_ONLY
    [TX_DL_NOTE] = PD("NOTE", F_DLNOTE, 0, 127, 0),
    [TX_TPL] = PD("DEVICE", F_TPL, 0, 8, 0),
    [TX_DL_CH] = PE("CH", TX_N_CHBCH, 0),
#endif
#if TESS_DLANES
    [TX_DL_LEN] = PD("LEN", F_DLLEN, 0, 64, 0),
    [TX_DL_DIV] = PE("DIV", TX_N_DLDIV, 0),
    [TX_DL_EUCL] = PD("EUCL", F_DLOFF, 0, 64, 0),
    [TX_DL_ROT] = PD("ROT", F_INT, 0, 63, 0),
    [TX_DL_CHANCE] = {"CHANCE", F_INT, 0, 100, 100, 0, "%"},
    [TX_DL_RATCH] = PE("RATCH", TX_N_DLRAT, 0),
    [TX_DL_COND] = PE("COND", TX_N_DLCOND, 0),
#endif
#if TESSERA_MIDI_ONLY
    [TX_DL_NUDGE] = {"NUDGE", F_INT, -TESS_DL_MS, TESS_DL_MS, 0, 0, "ms"},
    [TX_ET_CELLA] = PE("A", TX_N_ETCELL, 0),
    [TX_ET_CELLB] = PE("B", TX_N_ETCELL, 0),
    [TX_ET_CELLC] = PE("C", TX_N_ETCELL, 0),
#endif
#if TESS_ARP_X
    [TX_AR_FAST] = PE("FAST", TX_N_ARFAST, 0),
    [TX_AR_OCTM] = PE("OCT MODE", TX_N_AROCT, 0),
    [TX_AR_RESTART] = PE("RESTART", TX_N_ARRST, 0),
    [TX_AR_SRC] = PE("FROM", TX_N_ARSRC, 0),
    [TX_AR_LEN] = PD("LEN", F_DLOFF, 0, TESS_AS_N, 0),
    [TX_AR_STEP] = PD("STEP", F_INT, 1, TESS_AS_N, 1),
#endif
#if TESSERA_MIDI_ONLY
    [TX_CR_OUT] = PD("OUT", F_INT, 1, TESS_CR_OUTS, 1),
    [TX_CR_MODE] = PE("MODE", TX_N_CRMODE, 0),
    [TX_CR_SRC] = PD("FROM", F_CRSRC, 0, CORD_MAX - 1, 0),
    [TX_CR_SLEW] = PD("SLEW", F_CRSLEW, 0, 100, 0),
    [TX_CR_RANGE] = PE("RANGE", TX_N_CRRANGE, 0),
    [TX_CR_TR] = {"TRANSP", F_INT, -24, 24, 0, 0, "st"},
    [TX_CR_REF] = PD("REF", F_RTNOTE, 0, 127, 60),
    [TX_CR_IN1] = PE("IN 1", TX_N_CRIN, 0),
    [TX_CR_IN2] = PE("IN 2", TX_N_CRIN, 0),
    [TX_DX_IN] = PD("IN", F_DXIN, 0, 127, 0),
#endif
#if TESS_MIDI_FX
    [TX_SC_A] = PD("A", F_INT, 1, TESS_SC_N, 1),
    [TX_SC_B] = PD("B", F_INT, 1, TESS_SC_N, 2),
    [TX_SC_X] = PD("XFADE", F_INT, 0, 127, 0),
#endif
#if TESS_FLOURISH                                    /* (an 8-track build's, as TESSERA_TRACKS > 4) */
    [TX_ET_THROW] = PE("THROW", TX_N_PATGEN, 0),    /* (OFF / ON) */
    [TX_MV_AMOUNT] = PD("MOVES", F_PCT, 0, 100, 50),
    [TX_MV_STYLE] = PE("STYLE", TX_N_MVSTYLE, 0),
#endif
#if TESS_MIDI_FX && TESS_LFORM
    [TX_SC_FOLLOW] = PE("FOLLOW", TX_N_SCFOL, 0),
#endif
#if TESSERA_MIDI_ONLY
    [TX_ET_FCC] = PE("FADE CC", TX_N_ETFCC, 0),
#endif
#if TESS_CH_RHY   /* (gen.h) */
    [TX_CH_START] = PD("START", F_INT, 0, 7, 0),
    [TX_CH_RHY] = PE("RHYTHM", TX_N_CHRHY, 0),
#endif
#if TESSERA_MIDI_ONLY
    [TX_II] = PE("TO", TX_N_II, 0),
    [TX_II_NOTES] = PE("NOTES", TX_N_IINOTES, 0),
#endif
#if TESS_ARP_X
    [TX_AR_NOTE] = PD("NOTE", F_ARNOTE, TESS_AS_REST, 24, 0),
    [TX_AR_RATCH] = PE("RATCH", TX_N_ARRAT, 0),
    [TX_AR_ACC] = PE("ACC", TX_N_ARACC, 0),
    [TX_AR_GATE] = PE("GATE", TX_N_ARGATE, 0),
#endif
};
#if TESS_ARP_X
_Static_assert(sizeof TX_N_ARFAST / sizeof TX_N_ARFAST[0] == TESS_AF_N + 1u && sizeof TX_N_ARSRC / sizeof TX_N_ARSRC[0] ==
               TESS_AR_AUTO + 1u && sizeof TX_N_ARGATE / sizeof TX_N_ARGATE[0] == TESS_AG_TIE + 1u, "the arp's: a name a value");
#endif
#if TESS_DLANES
_Static_assert(sizeof TX_N_DLCOND / sizeof TX_N_DLCOND[0] == SC_COUNT && sizeof TX_N_DLDIV / sizeof TX_N_DLDIV[0] == 11u,
               "a drum lane's COND, DIV: a name a value");
#endif

#if MELODEE_HELP_PACKED                          /* the texts stay here, tools/gen_help.py packs them */
#define T_(p, n, h) {PID_TRACK(p), PID_F_TRACK, n}
#define G_(g, f, n, h) {PID_GLOBAL(g), f, n}
#define X_(x, n, h) {PID_TESS(x), PID_F_TRACK, n}
#define XP_(x, n, h) {PID_TESS(x), 0, n}               /* (a Tessera setting of the project's, not a track's) */
#else
#define T_(p, n, h) {PID_TRACK(p), PID_F_TRACK, n, h}
#define G_(g, f, n, h) {PID_GLOBAL(g), f, n, h}
#define X_(x, n, h) {PID_TESS(x), PID_F_TRACK, n, h}
#define XP_(x, n, h) {PID_TESS(x), 0, n, h}
#endif

static const pid_entry_t PIDS[] = {             /* in id order (pid_test checks it) */
#if TESSERA_MIDI_ONLY
#define MIDI_OUT_AT "MIDI SETUP > MIDI OUT"                 /* (in PIDS for tools/gen_help.py; the help's way to MIDI OUT: Tessera MIDI's is MIDI SETUP's) */
#define NOTES_OUT_AT "MIDI SETUP > CLOCK's NOTES"           /* (NOTES OUT: the menu's in the Synth) */
#define MIDI_CH_ALSO "; the selected track's also on FX > CHANNELS, KNOB 4"   /* (TX_MIDI_CH's other place) */
#else
#define MIDI_OUT_AT "GLO > MIDI OUT"
#define NOTES_OUT_AT "the menu's NOTES OUT"
#define MIDI_CH_ALSO ""
#endif
    T_(P_LEVEL, "LEVEL", "The track's volume in the mix."),
    T_(P_ATK, "ENV ATTACK", "How long a note takes to reach full level."),
    T_(P_DEC, "ENV DECAY", "How long it then takes to fall to SUSTAIN."),
    T_(P_SUS, "ENV SUSTAIN", "The level a held note stays at."),
    T_(P_REL, "ENV RELEASE", "How long a note takes to fade once let go."),
#if TESSERA_MIDI_ONLY
    T_(P_ECC, "ENV CC", "The CC the envelope sends on the track's MIDI channel, each note starting it again: 74 "
                        "is often brightness, 1 the mod wheel."),
    T_(P_EDEPTH, "ENV CC DEPTH", "How far the envelope moves its CC from BASE, up or (below 0) down. 0: no CC sent."),
    T_(P_EBASE, "ENV CC BASE", "The CC's value with the envelope at rest."),
#else
    T_(P_ED_FLT, "ENV TO FILTER", "How far the envelope opens (or, below 0, closes) the filter."),
    T_(P_ED_PIT, "ENV TO PITCH", "How far the envelope bends the pitch."),
    T_(P_ED_SHP, "ENV TO SHAPE", "How far the envelope moves the engine's SHAPE."),
#endif
    T_(P_RECQ, "RECORD QUANTIZE",
        "Moves a recorded take onto this grid when recording ends; OFF keeps the timing as played."),
    T_(P_LRATE, "LFO RATE", "How fast the track's LFO moves."),
#if TESS_LFO_SLOPE
    T_(P_LWAVE, "LFO WAVE", "The LFO's shape: sine, triangle, saw, square, a random step each cycle (S&H), or a "
                            "SLOPE: a rise and a fall, straight, EXP or LOG. On the FM-1 a SLOPE plays as TRI."),
    T_(P_LPHASE, "LFO PHASE", "Where in its cycle the LFO starts. With a SLOPE wave it is SKEW: where the top is, from "
                              "straight up and a long fall (0), a triangle (64), to a long rise (127)."),
#else
    T_(P_LWAVE, "LFO WAVE", "The LFO's shape: sine, triangle, saw, square or a random step each cycle (S&H)."),
    T_(P_LPHASE, "LFO PHASE", "Where in its cycle the LFO starts."),
#endif
    T_(P_LFADE, "LFO FADE", "How long the LFO takes to fade in after a note starts."),
#if TESSERA_MIDI_ONLY
    T_(P_LCC, "LFO CC", "The CC the track's LFO sends on its MIDI channel: 1 is often the mod wheel."),
    T_(P_LDEPTH, "LFO CC DEPTH", "How far the LFO swings its CC either side of BASE. 0: no CC sent."),
    T_(P_LBASE, "LFO CC BASE", "The CC's middle: where the LFO swings around."),
#else
    T_(P_LD_PIT, "LFO TO PITCH", "How far the LFO moves the pitch (vibrato)."),
    T_(P_LD_FLT, "LFO TO FILTER", "How far the LFO moves the filter."),
    T_(P_LD_SHP, "LFO TO SHAPE", "How far the LFO moves the engine's SHAPE."),
#endif
    T_(P_LD_AMP, "LFO TO LEVEL", "How far the LFO moves the level (tremolo)."),
#if TESS_ARP_X
    T_(P_AMODE, "ARP MODE",
        "The arpeggio: UP, DN down, UPDN up then down, DNUP down then up, RND a new random note each step, RND1 one "
        "random order kept until the held notes change, ORD as the keys were pressed, REPEAT the last note, SHUF a new "
        "order each time round, CONV from the outside in, DIVG from the middle out, THUMB the first note between each of "
        "the others, PINKY the last; OFF: none."),
    T_(P_ARATE, "ARP RATE", "How often the arpeggiator plays a note. Past 1/32: FAST, 10 to 60 notes a second."),
    T_(P_AOCT, "ARP OCTAVES", "How many octaves the arpeggio climbs through, 1 to 8 (in ARP+'s OCT MODE)."),
#else
    T_(P_AMODE, "ARP MODE",
        "The arpeggio: UP, DN down, UPDN up then down, DNUP down then up, RND a new random note each step, RND1 one "
        "random order kept until the held notes change, ORD as the keys were pressed, REPEAT the last note; OFF: none."),
    T_(P_ARATE, "ARP RATE", "How often the arpeggiator plays a note."),
    T_(P_AOCT, "ARP OCTAVES", "How many octaves the arpeggio climbs through."),
#endif
    T_(P_AGATE, "ARP GATE", "How long each arpeggio note lasts, as a share of its step."),
    T_(P_ASWING, "ARP SWING", "Delays every second arpeggio note, for a swung feel. ARP, OCT- held, KNOB 1."),
    T_(P_APROB, "ARP PROBABILITY", "The chance each arpeggio note plays. ARP, OCT- held, KNOB 2."),
    T_(P_AHOLD, "ARP HOLD", "ON keeps the arpeggio going after the keys are let go. ARP, OCT- held, KNOB 3."),
    T_(P_AORDER, "ARP ORDER", "NOTE: the held notes from low to high; PLAY: in the order they were pressed. MODE ORD always plays them as pressed. ARP, OCT- held, KNOB 4."),
    T_(P_ROOT, "ROOT", "The scale's key note."),
    T_(P_SCALE, "SCALE", "The scale the keys and the generators play in. SCALES' USER family has four of "
                         "your own, USER1 to USER4, made on the keys."),
    T_(P_QUANT, "QUANTIZE",
        "How the keys meet the scale: OFF plays every key (a microtonal scale tunes the keys nearest its degrees; one of over 12 degrees: every degree, a key each), SNAP moves a note into the scale, WHITE puts the "
        "scale on the white keys, ALL and MPC lay it out over the keys or MPC pads; CHRD snaps the keys, MIDI and "
        "the generators to the nearest note of the chord a CHORD track plays (no CHORD track: as SNAP). HARM "
        "counts instead: each note of the scale up plays the next note of that chord up, the white keys from C4 "
        "on, so a scale run is an arpeggio that changes with the chords. Not OFF: "
        "KNOB 2 on NOTES moves a note by the scale's notes (CHRD, HARM: the chord's). Notes already written stay: Snap to "
        "scale in the pattern's sheet (OCT+ held) moves them onto the scale, once."),
    T_(P_TRANS, "TRANSPOSE", "Moves the track's notes up or down by semitones."),
    T_(P_SLEN, "PATTERN LENGTH", "How many steps the track's pattern has. Each of its 8 patterns keeps its own."),
    T_(P_SDIV, "PATTERN DIVISION", "How long one step is. Each of the track's 8 patterns keeps its own."),
    T_(P_SSWING, "PATTERN SWING", "Delays every second step, for a swung feel. Each of the track's 8 patterns keeps "
                                  "its own."),
    T_(P_SGATE, "PATTERN GATE", "How long each step's note lasts, as a share of the step. Each of the track's 8 "
                                "patterns keeps its own."),
#if TESSERA_MIDI_ONLY
    T_(P_MECHO, "MIDI ECHO", "Repeats each note the track sends, up to 8 times: an echo for any gear. OFF: none."),
    T_(P_METIME, "ECHO TIME", "The time between the echoes: a part of the beat, 1/32 to 1/4 (T triplet, D dotted), or 10 to 500 ms whatever the tempo."),
    T_(P_MEFADE, "ECHO FADE", "How much softer each echo is than the one before, in %: 0 keeps them all as loud."),
    T_(P_MEPIT, "ECHO PITCH", "How far each echo moves, in semitones: 12 climbs an octave a repeat, 0 repeats the note."),
#endif
    T_(P_VOICE, "VOICE MODE",
        "POLY plays chords; MONO one note at a time; LEG(ATO) one at a time, a note played while one is held "
        "not starting again; UNI stacks detuned voices on one note."),
    T_(P_GLIDE, "GLIDE", "How long a note takes to slide to the next."),
    T_(P_PAN, "PAN", "The track's place from left to right."),
    T_(P_MUTE, "MUTE", "ON silences the track; it keeps playing in time."),
    T_(P_GLMODE, "GLIDE MODE", "RATE: the slide's speed is fixed; TIME: every slide takes the same time, however far."),
    T_(P_PRIO, "NOTE PRIORITY",
        "Which note sounds in MONO when several are held: the last, the lowest or the highest."),
    T_(P_ALLOC, "VOICE ALLOCATION",
        "ROT gives each new note the next free voice; REUSE the free voice last nearest its pitch (smoother glides)."),
    T_(P_DETUNE, "UNISON DETUNE", "How far apart UNI's stacked voices are tuned."),
#if TESSERA_MIDI_ONLY
    T_(P_MSTRUM, "STRUM", "Spreads the notes of a chord out, this long apart, like a strummed guitar: a few ms tight, up to ~440 ms a slow roll. OFF: together."),
    T_(P_MSDIR, "STRUM DIR", "The order of a strum: UP low to high, DOWN high to low, RAND a new order each chord."),
    T_(P_MVEL, "MIDI VELOCITY", "Every note the track sends at this velocity. 0: as played."),
    T_(P_MHUMAN, "MIDI HUMAN", "Plays each note a little late (up to 20 ms) and softer or harder (up to 20), at random."),
#endif
    T_(P_M1SRC, "MOD 1 SOURCE",
        "MOD route 1: what moves the destination (LFO, envelope, velocity, key, random, the controllers)."),
    T_(P_M1DST, "MOD 1 DESTINATION",
        "MOD route 1: what is moved (pitch, filter, shape, level, pan, LFO rate or depth, the engine's own)."),
    T_(P_M1AMT, "MOD 1 AMOUNT", "MOD route 1: how far, and which way."),
    T_(P_M2SRC, "MOD 2 SOURCE",
        "MOD route 2: what moves the destination (LFO, envelope, velocity, key, random, the controllers)."),
    T_(P_M2DST, "MOD 2 DESTINATION",
        "MOD route 2: what is moved (pitch, filter, shape, level, pan, LFO rate or depth, the engine's own)."),
    T_(P_M2AMT, "MOD 2 AMOUNT", "MOD route 2: how far, and which way."),
    T_(P_M3SRC, "MOD 3 SOURCE",
        "MOD route 3: what moves the destination (LFO, envelope, velocity, key, random, the controllers)."),
    T_(P_M3DST, "MOD 3 DESTINATION",
        "MOD route 3: what is moved (pitch, filter, shape, level, pan, LFO rate or depth, the engine's own)."),
    T_(P_M3AMT, "MOD 3 AMOUNT", "MOD route 3: how far, and which way."),
    T_(P_M4SRC, "MOD 4 SOURCE",
        "MOD route 4: what moves the destination (LFO, envelope, velocity, key, random, the controllers)."),
    T_(P_M4DST, "MOD 4 DESTINATION",
        "MOD route 4: what is moved (pitch, filter, shape, level, pan, LFO rate or depth, the engine's own)."),
    T_(P_M4AMT, "MOD 4 AMOUNT", "MOD route 4: how far, and which way."),
#if TESSERA_MIDI_ONLY
    T_(P_MVMIN, "VELOCITY LOW", "The softest velocity the track sends: every note's velocity is fitted between LOW and HIGH."),
    T_(P_MVCURVE, "VELOCITY CURVE", "How the velocities spread between LOW and HIGH: LIN as played, SOFT the soft notes louder, HARD the soft notes softer."),
    T_(P_MRLO, "PITCH LOW", "The lowest note the track sends: a note below climbs by octaves until it is in. C-1: none."),
    T_(P_MVMAX, "VELOCITY HIGH", "The hardest velocity the track sends. LOW over HIGH turns the velocities round."),
    T_(P_MDBL, "PITCH DOUBLE", "Every note the track sends also this many semitones on: 12 an octave up, 7 a fifth. 0: none. Not on a drum track."),
    T_(P_MSMOOTH, "CC SMOOTH", "Eases the track's ENV CC, LFO CC and the mods onto CC to each new value over this long, so the gear moves smoothly, not in steps. OFF: at once."),
    T_(P_MRHI, "PITCH HIGH", "The highest note the track sends: a note above falls by octaves until it is in. G9: none."),
    T_(P_MDVEL, "DOUBLE VELOCITY", "The doubled note's velocity, a % of the note's."),
    T_(P_MBEND, "BEND RANGE", "A microtonal scale's notes go out as the nearest semitone and, on a MONO or LEGATO "
                              "track, a pitch bend for the rest: set this to the synth's own bend range (most: 2)."),
    T_(P_MNUDGE, "NUDGE", "Everything the track sends goes out this many ms later, or earlier below 0, to line up gear "
                          "that answers late. While a track is earlier, all the other MIDI waits that long instead."),
    T_(P_MCLKN, "CLOCK NOTES", "The track also sends the clock as notes on its channel, for a MIDI-to-CV module's gates: "
                               "C2 a short note each 1/4 .. 1/32 or each clock pulse, C#2 held while playing (RUN), D2 "
                               "at PLAY (RESET). TRANSPOSE moves all three."),
    T_(P_MSCURVE, "STRUM CURVE", "How STRUM spaces a chord's notes in its time: 0 evenly, below 0 closer and closer (the strum speeds up), above 0 further and further apart (it slows down)."),
#endif
#if TESS_CHORD6
    T_(P_CHRD, "CHORD",
        "One key plays a chord: in the scale (DIA3, DIA7; 2NDS, 4THS, 5THS stacked) or a fixed kind (MAJ, MIN, "
        "7ths, SUS4, POWER, SUS2, 7SUS4, ADD9, MAJ6, 9TH, 11TH, 13TH, MIN9, DIM, AUG, M7B5, 6/9: up to six notes); "
        "USER, a palette: key by key in the scale, the track's CHORD USER chords in turn, an octave up each time "
        "round (none yet: DIA3; with QNT off, a key outside the scale plays the chord of the scale note below it). "
        "OFF plays one note."),
    T_(P_VOIC, "CHORD VOICING",
        "How the chord's notes are spread: close, open, an inversion, with the root an octave down, or DROP2 / DROP3 "
        "(the second or third note from the top an octave down)."),
#else
    T_(P_CHRD, "CHORD",
        "One key plays a chord: in the scale (DIA3, DIA7; 2NDS, 4THS, 5THS stacked) or a fixed kind (MAJ, MIN, "
        "7ths, SUS4, POWER, SUS2, 7SUS4, ADD9, MAJ6); OFF plays one note."),
    T_(P_VOIC, "CHORD VOICING",
        "How the chord's notes are spread: close, open, an inversion, or with the root an octave down."),
#endif
    T_(P_MPCDEG, "MPC DEGREE", "With QUANTIZE MPC: the scale degree the pad H02 plays."),
    T_(P_LN0, "DRUM KICK", "The kick's level in the kit."),
    T_(P_LN1, "DRUM SNARE", "The snare's level in the kit."),
    T_(P_LN2, "DRUM CLAP", "The clap's level in the kit."),
    T_(P_LN3, "DRUM CLOSED HAT", "The closed hi-hat's level in the kit."),
    T_(P_LN4, "DRUM OPEN HAT", "The open hi-hat's level in the kit."),
    T_(P_LN5, "DRUM TOM", "The tom's level in the kit."),
    T_(P_LN6, "DRUM RIM", "The rimshot's level in the kit."),
    T_(P_LN7, "DRUM BELL", "The bell's level in the kit."),
    T_(P_LSYNC, "LFO SYNC",
        "Ties the LFO to the tempo: one cycle every bar, beat or step chosen, up to 64 bars; OFF runs at its own "
        "RATE."),
#if TESS_LFO_SLOPE
    T_(P_LTRIG, "LFO TRIGGER", "NOTE starts the LFO again with each note; FREE lets it run on; ONCE starts it as NOTE, "
                               "runs one cycle and holds at its end, an envelope (EOC fires there). On the FM-1 ONCE "
                               "plays as NOTE."),
#else
    T_(P_LTRIG, "LFO TRIGGER", "NOTE starts the LFO again with each note; FREE lets it run on."),
#endif
    T_(P_LPOL, "LFO POLARITY", "BI moves both ways from the setting; UNI only one way. For this page's depths: a mod "
                               "from the LFO has its own + or +- (OCT+ on MODS)."),
    T_(P_SPRD, "STEREO SPREAD", "Spreads the track's voices from left to right."),
    T_(P_FXTYPE, "FX 1 TYPE", "The track's insert effect 1."),
    T_(P_FXTYPE + 1, "FX 1 MIX", "How much of insert effect 1 is heard."),
    T_(P_FXTYPE + 2, "FX 1 RATE", "Insert effect 1's speed (its time or size, by the effect)."),
    T_(P_FXTYPE + 3, "FX 1 CHARACTER", "Insert effect 1's character (its depth, decay or the like, by the effect)."),
    T_(P_FX2TYPE, "FX 2 TYPE", "The track's insert effect 2."),
    T_(P_FX2TYPE + 1, "FX 2 MIX", "How much of insert effect 2 is heard."),
    T_(P_FX2TYPE + 2, "FX 2 RATE", "Insert effect 2's speed (its time or size, by the effect)."),
    T_(P_FX2TYPE + 3, "FX 2 CHARACTER", "Insert effect 2's character (its depth, decay or the like, by the effect)."),
    T_(P_FX3TYPE, "FX 3 TYPE", "The track's insert effect 3."),
    T_(P_FX3TYPE + 1, "FX 3 MIX", "How much of insert effect 3 is heard."),
    T_(P_FX3TYPE + 2, "FX 3 RATE", "Insert effect 3's speed (its time or size, by the effect)."),
    T_(P_FX3TYPE + 3, "FX 3 CHARACTER", "Insert effect 3's character (its depth, decay or the like, by the effect)."),
    T_(P_FXSEND, "FX SEND", "How much of the track goes to the effects (the first send effect when they are SPLIT)."),
    T_(P_FXSEND2, "FX SEND 2", "How much of the track goes to send effect 2 (FX MODE SPLIT)."),
    T_(P_FXSEND3, "FX SEND 3", "How much of the track goes to send effect 3 (FX MODE SPLIT)."),
    T_(P_E0, "ENGINE 1",
        "The engine's parameter 1: what it is depends on the track's engine (its name on the EDIT pages)."),
    T_(P_E1, "ENGINE 2",
        "The engine's parameter 2: what it is depends on the track's engine (its name on the EDIT pages)."),
    T_(P_E2, "ENGINE 3",
        "The engine's parameter 3: what it is depends on the track's engine (its name on the EDIT pages)."),
    T_(P_E3, "ENGINE 4",
        "The engine's parameter 4: what it is depends on the track's engine (its name on the EDIT pages)."),
    T_(P_E4, "ENGINE 5",
        "The engine's parameter 5: what it is depends on the track's engine (its name on the EDIT pages)."),
    T_(P_E5, "ENGINE 6",
        "The engine's parameter 6: what it is depends on the track's engine (its name on the EDIT pages)."),
    T_(P_E6, "ENGINE 7",
        "The engine's parameter 7: what it is depends on the track's engine (its name on the EDIT pages)."),
    T_(P_E7, "ENGINE 8",
        "The engine's parameter 8: what it is depends on the track's engine (its name on the EDIT pages)."),

    G_(G_BPM, 0, "TEMPO", "The project's speed in beats per minute."),
    G_(G_SWING, 0, "SWING", "Delays every second step of every track, for a swung feel."),
    G_(G_CLOCK, 0, "CLOCK SOURCE", "Where the tempo comes from: the FM-1 itself, USB MIDI or the TRS MIDI input."),
    G_(G_TUNE, 0, "TUNE", "Fine tuning of every track, in cents."),
    G_(G_PPQN, 0, "CLOCK PPQN",
        "MIDI clock pulses per beat, for the clock the FM-1 follows and CLOCK OUT. 24 is the MIDI standard; 48 for a "
        "clock that plays twice as fast; 4, 8 or 12 for gear that sends or expects fewer. MIDI IN, OCT- held: KNOB 4."),
#if !TESSERA_MIDI_ONLY && !TESS_OXI   /* (Tessera MIDI, Cosmati, the Daisy: after THRU, KEY TRNS, GROOVE, in id order) */
    G_(G_MIDI, 0, "MIDI INPUT", "Which MIDI input plays the tracks: USB or TRS."),
#endif
#if TESSERA_MIDI_ONLY
    G_(G_THRU, PID_F_DEVICE, "MIDI THRU", "What comes in on MIDI IN goes out again: TRACK, through the track that hears "
                                          "it (its channel, TRANSPOSE, MIDI FX and PORT: playing a synth from a keyboard "
                                          "through the FM-1); RAW, as it came, on its channel or CH's, to every device "
                                          "but the one it came from; OFF, nothing (a computer that sends the notes back). "
                                          "MIDI SETUP > THRU."),
    G_(G_THRUFROM, PID_F_DEVICE, "THRU FROM", "Which input THRU passes on: ALL, USB (a computer), TRS, or one device on "
                                              "the USB HOST. MIDI SETUP > THRU."),
    G_(G_THRUPASS, PID_F_DEVICE, "THRU PASS", "What THRU passes on: NOTES; +CC, notes and controllers (the pedal too); "
                                              "+BEND, also pitch bend and pressure; ALL, also Program Change. MIDI SETUP > THRU."),
    G_(G_THRUCH, PID_F_DEVICE, "THRU CHANNEL", "RAW THRU onto one channel, 1 to 16: a keyboard on any channel plays one "
                                               "synth. SAME: each on its own channel. MIDI SETUP > THRU."),
    G_(G_KTRNIN, PID_F_DEVICE, "KEY TRANSPOSE IN", "A keyboard transposes the playing tracks: its notes on this channel "
                                                   "play nothing, each one moves every track but the drums by its distance "
                                                   "from C4, until the next. OFF: none. MIDI SETUP > KEY TRNS."),
    G_(G_KTRN, PID_F_DEVICE, "KEY TRANSPOSE", "The transpose the last note on KEY TRANSPOSE IN set, in semitones (C4: "
                                              "none); turn it by hand too. Not saved. MIDI SETUP > KEY TRNS."),
#elif TESS_OXI
    G_(G_KTRNIN, 0, "KEY TRANSPOSE IN", "A keyboard transposes the playing tracks: its notes on this channel play "
                                        "nothing, each one moves every track but the drums by its distance from C4, "
                                        "until the next. OFF: none. Saved with the project. SETUP > KEY TRNS."),
    G_(G_KTRN, 0, "KEY TRANSPOSE", "The transpose the last note on KEY TRANSPOSE IN set, in semitones (C4: none); turn "
                                   "it by hand too. SETUP > KEY TRNS."),
#endif
#if TESS_OXI
#if TESS_GENRE2
    G_(G_GROOVE, 0, "GROOVE", "A feel over every track's sequenced notes, a 16-step template of small delays and "
                              "accents from PLAY: LAID (2 and 4 behind), DRAG, SHUF8 (eighths swung), DILLA, SAMBA, "
                              "SKANK (the offbeat late), HUMAN, ACCNT (accents, velocity only), SHUF16 (16ths swung), "
                              "2STEP (garage's heavy 16th swing), JUNGLE (a break's ghost notes soft and late). Live keys "
                              "stay as played. Its AMOUNT (OCT+ held: the sheet) scales the delays and accents. Saved with "
                              "the project; older firmware plays SHUF16, 2STEP and JUNGLE as OFF. SEQ > TEMPO."),
#else
    G_(G_GROOVE, 0, "GROOVE", "A feel over every track's sequenced notes, a 16-step template of small delays and "
                              "accents from PLAY: LAID (2 and 4 behind), DRAG, SHUF8 (eighths swung), DILLA, SAMBA, "
                              "SKANK (the offbeat late), HUMAN, ACCNT (accents, velocity only). Live keys stay as played. "
                              "Saved with the project. SEQ > TEMPO."),
#endif
    G_(G_MIDI, 0, "MIDI INPUT", "Which MIDI input plays the tracks: USB or TRS."),
#endif
    G_(G_DRUMCH, PID_F_DEVICE, "DRUM MIDI CHANNEL", "The MIDI channel the first drum track listens to and sends on (MIDI OUT). "
                                                    "OFF (the default): it follows ROUT like the other tracks. 10 is General MIDI's drum channel."),
    G_(G_ROUTE, 0, "MIDI ROUTING",
        "Which MIDI channels reach which tracks: four channels to the four tracks, or every channel to the "
        "selected track (SEL). MIDI OUT sends each track on the same channels (SEL: 1 to 4)."),
    G_(G_SLOT, PID_F_ACTION, "PROJECT SLOT", "The project slot LOAD and SAVE use."),
    G_(G_BOOT, PID_F_DEVICE, "BOOT PROJECT", "The project loaded when the FM-1 starts; OFF starts a new one."),
    G_(G_LOAD, PID_F_ACTION, "PROJECT LOAD", "Loads the project in the slot."),
    G_(G_SAVE, PID_F_ACTION, "PROJECT SAVE", "Saves the project to the slot."),
    G_(G_ENGSEL, PID_F_ACTION, "ENGINE", "The selected track's sound engine."),
    G_(G_A4, PID_F_DEVICE, "A4 TUNING", "The pitch of A4 for the whole device, in hertz."),
    G_(G_CLRSEQ, PID_F_ACTION, "CLEAR SEQUENCE",
        "Empties the selected track's pattern (it asks first)."),
    G_(G_INITSND, PID_F_ACTION, "INIT SOUND", "Resets the selected track's sound to its engine's starting point."),
#if TESSERA_MIDI_ONLY
    G_(G_KRUN, 0, "KEY RUN", "HELD: the tracks KEY TRANSPOSE moves play only while a key is held on its IN channel, "
                             "and keep their place in time while silent; the drums play on. Letting go of the last key "
                             "ends their notes. FREE: they always play. Saved with the project. MIDI SETUP > KEY TRNS."),
#elif TESS_OXI
    G_(G_KRUN, 0, "KEY RUN", "HELD: the tracks KEY TRANSPOSE moves play only while a key is held on its IN channel, "
                             "and keep their place in time while silent; the drums play on. Letting go of the last key "
                             "ends their notes. FREE: they always play. Saved with the project. SETUP > KEY TRNS."),
#endif
    G_(G_MFXTYPE, 0, "SEND FX 1 TYPE", "Send effect 1, shared by every track."),
    G_(G_MFXTYPE + 1, 0, "SEND FX 1 MIX", "How much of send effect 1 is heard."),
    G_(G_MFXTYPE + 2, 0, "SEND FX 1 RATE", "Send effect 1's speed (its time or size, by the effect)."),
    G_(G_MFXTYPE + 3, 0, "SEND FX 1 CHARACTER",
        "Send effect 1's character (its depth, decay or the like, by the effect)."),
    G_(G_MFX2TYPE, 0, "SEND FX 2 TYPE", "Send effect 2, shared by every track."),
    G_(G_MFX2TYPE + 1, 0, "SEND FX 2 MIX", "How much of send effect 2 is heard."),
    G_(G_MFX2TYPE + 2, 0, "SEND FX 2 RATE", "Send effect 2's speed (its time or size, by the effect)."),
    G_(G_MFX2TYPE + 3, 0, "SEND FX 2 CHARACTER",
        "Send effect 2's character (its depth, decay or the like, by the effect)."),
    G_(G_MFX3TYPE, 0, "SEND FX 3 TYPE", "Send effect 3, shared by every track."),
    G_(G_MFX3TYPE + 1, 0, "SEND FX 3 MIX", "How much of send effect 3 is heard."),
    G_(G_MFX3TYPE + 2, 0, "SEND FX 3 RATE", "Send effect 3's speed (its time or size, by the effect)."),
    G_(G_MFX3TYPE + 3, 0, "SEND FX 3 CHARACTER",
        "Send effect 3's character (its depth, decay or the like, by the effect)."),
    G_(G_FXRETURN, 0, "FX RETURN", "The level of the send effects in the mix."),
    G_(G_FXMODE, 0, "FX MODE",
        "CHAIN: one send through all three effects in a row; SPLIT: a send to each effect of its own."),
    G_(G_BUDGET, PID_F_DEVICE, "VOICE BUDGET",
       "How much sound work the FM-1 shares out between the tracks; lower leaves more headroom, higher allows more voices."),
#if TESS_GROW
    X_(TX_MODE, "GENERATOR MODE", "SEQ and ARP show the pages of the MODE only. STEP plays the track's own steps; ARP the "
                                  "keys held, as an arpeggio; CHORD plays a progression's chords in the track's scale "
                                  "(QNT CHRD: the other tracks follow them); TURING, EUCLID, MARKOV and MORPH make its notes; "
                                  "ATLAS plays kick, snare, hat and toms (best on a DRUM track); BOUNCE plays where a ball "
                                  "hits the walls of its box; AWAKE adds two loops of its own lengths; POLY steps four notes on four rhythms; "
                                  "QUAD plays the track's row of a four by four grid the tracks share; CONSTL (CONSTELLATION) "
                                  "plays the stars of a passing sky as they cross a ship's crosshair; SERIES plays Per Norgard's infinity "
                                  "series; CELLS plays a row of cells that lives by a rule, a new generation each time "
                                  "round; GROW plays a plant as it grows, its branches going up and down from the trunk; "
                                  "ANSWER answers what you play on its keys."),
#elif TESS_CELLS
    X_(TX_MODE, "GENERATOR MODE", "SEQ and ARP show the pages of the MODE only. STEP plays the track's own steps; ARP the "
                                  "keys held, as an arpeggio; CHORD plays a progression's chords in the track's scale "
                                  "(QNT CHRD: the other tracks follow them); TURING, EUCLID, MARKOV and MORPH make its notes; "
                                  "ATLAS plays kick, snare, hat and toms (best on a DRUM track); BOUNCE plays where a ball "
                                  "hits the walls of its box; AWAKE adds two loops of its own lengths; POLY steps four notes on four rhythms; "
                                  "QUAD plays the track's row of a four by four grid the tracks share; CONSTL (CONSTELLATION) "
                                  "plays the stars of a passing sky as they cross a ship's crosshair; SERIES plays Per Norgard's infinity "
                                  "series; CELLS plays a row of cells that lives by a rule, a new generation each time "
                                  "round; ANSWER answers what you play on its keys."),
#else
    X_(TX_MODE, "GENERATOR MODE", "SEQ and ARP show the pages of the MODE only. STEP plays the track's own steps; ARP the "
                                  "keys held, as an arpeggio; CHORD plays a progression's chords in the track's scale "
                                  "(QNT CHRD: the other tracks follow them); TURING, EUCLID, MARKOV and MORPH make its notes; "
                                  "ATLAS plays kick, snare, hat and toms (best on a DRUM track); BOUNCE plays where a ball "
                                  "hits the walls of its box; AWAKE adds two loops of its own lengths; POLY steps four notes on four rhythms; "
                                  "QUAD plays the track's row of a four by four grid the tracks share; CONSTL (CONSTELLATION) "
                                  "plays the stars of a passing sky as they cross a ship's crosshair; SERIES plays Per Norgard's infinity "
                                  "series; ANSWER answers what you play on its keys."),
#endif
    X_(TX_TUR_LEN, "TURING LENGTH", "How many steps the register loops over before it comes round again."),
    X_(TX_TUR_PROB, "TURING PROB",
       "The chance a step changes as it comes round: 0 locks the loop, 100 is new every pass."),
    X_(TX_TUR_SPAN, "TURING SPAN", "How many octaves the notes spread over."),
    X_(TX_EUC_STEPS, "EUCLID STEPS", "The rhythm's length in steps."),
    X_(TX_EUC_PULSES, "EUCLID PULSES", "How many hits, spread as evenly as they go over STEPS (at most STEPS)."),
    X_(TX_EUC_ROT, "EUCLID ROTATION", "Turns the rhythm round by this many steps (fewer than STEPS)."),
    X_(TX_MKV_LEAP, "MARKOV LEAP",
       "How far each note jumps from the last: 0 moves to its neighbours, 100 leaps widely."),
    X_(TX_MKV_DENS, "MARKOV DENSITY", "The chance a step plays a note; the others rest."),
    X_(TX_MKV_SPAN, "MARKOV SPAN", "How many octaves the notes spread over."),
    X_(TX_MRP_POS, "MORPH POSITION", "Blends rhythm A (0) into rhythm B (full)."),
    X_(TX_MRP_SNPA, "MORPH RHYTHM A", "Rhythm A: one of eight preset patterns."),
    X_(TX_MRP_SNPB, "MORPH RHYTHM B", "Rhythm B: one of eight preset patterns."),
    X_(TX_EV_LOCK, "EVOLVE LOCK", "How much of the phrase stays when EVOLVE mutates it: 100 loops it, 0 is new every "
                                  "time. Turing's is its PROB turned round, Atlas' its CHAOS; Constellation's the chance a step plays its loop instead of the sky; Euclid, Bounce, Awake, Poly and Quad have none."),
    X_(TX_EV_EVERY, "EVOLVE EVERY", "Bars between mutations; OFF keeps the phrase as it is."),
    X_(TX_EV_AMOUNT, "EVOLVE AMOUNT", "How much changes at each mutation."),
    X_(TX_EV_SEED, "EVOLVE ROLL", "The track's seed, 1 to 128: each one a line of its own, the same every time. "
                                  "Playing, a new one starts on the next bar line. OCT- held on EVOLVE, KNOB 1: ROLL ALL, every "
                                  "generator track a new seed at once; turn left to get the last ones back."),
    X_(TX_FM_FORM, "FORM", "The order the sections play in (A, B, C), each EVERY bars long; OFF plays one phrase."),
    X_(TX_FM_CONTRAST, "FORM CONTRAST", "How different a new section is from the one before it."),
    X_(TX_FM_FLOURISH, "FORM FLOURISH", "Semitones added on the last beat of every phrase; 0 is off."),
    X_(TX_TW_SHIFT, "TWEAK SHIFT", "Transposes the notes by semitones; while following, by scale steps from the "
                                   "followed note."),
    X_(TX_TW_DROP, "TWEAK DROP", "The chance a hit is left out, whatever the generator."),
    X_(TX_TW_HUMAN, "TWEAK HUMAN", "Varies each note's velocity and length a little, as a player would: at 100 up "
                                   "to 20 softer or louder and up to half as long; the same each time the piece "
                                   "plays. STEP tracks too. The timing: TIMING's HUMAN."),
    X_(TX_TW_FOLLOW, "TWEAK FOLLOW", "Plays another track's pitch, SHIFT away, in this track's scale; OFF is its own."),
    X_(TX_GRD_X, "ATLAS X", "Where on the map of drum patterns, left to right; between two, a blend of both."),
    X_(TX_GRD_Y, "ATLAS Y", "Where on the map of drum patterns, top to bottom; between two, a blend of both."),
    X_(TX_GRD_DENS, "ATLAS DENSITY", "How full the kick, snare, hat and toms are: 0 silent, 100 every hit the map "
                                     "offers. Hold OCT- on GEN for each part's own: KICK, SNR, HAT; TOMS is on the GEN sheet."),
    X_(TX_BNC_SPEED, "BOUNCE SPEED", "How far the ball travels each step: faster, more wall hits, more notes. In FALL, how fast the "
                                     "leaves fall."),
    X_(TX_BNC_ANGLE, "BOUNCE ANGLE", "The ball's path from the floor, in degrees: 0 and 90 go back and forth, an angle "
                                     "between draws a longer loop. EVOLVE nudges it. In FALL it is the WIND: the middle is calm, "
                                     "lower blows the leaves left (the melody leans low), higher right (high); further out, gusts "
                                     "hurry them down together."),
    X_(TX_BNC_BALLS, "BOUNCE BALLS", "How many balls: each one more starts from a place and an angle of its own, so they "
                                     "cross; balls hitting on the same step play together, three notes at most. Past 4, FALL: eight "
                                     "leaves fall at speeds of their own and play where they land (left low, right high; "
                                     "one in seven an octave down), rest, and fall again."),
    X_(TX_AWK_LENA, "AWAKE LENGTH A", "Steps in loop A, the melody: its values are degrees of the scale or rests. ROLL "
                                      "draws them, EVOLVE changes a few; a white key picks a step: KNOB 1 its A, KNOB 2 its B."),
    X_(TX_AWK_LENB, "AWAKE LENGTH B", "Steps in loop B, which lifts the melody up the scale; a length other than A's "
                                      "shifts it against A."),
    X_(TX_AWK_PROB, "AWAKE PROB", "The chance each of A's notes plays: 100 every one, lower leaves gaps."),
    X_(TX_POL_DIV1, "POLY RHYTHM 1", "Every how many steps rhythm 1 moves the four notes on (OFF: never). Rhythms that land "
                                     "together play once, louder: 4 against 3 is a polyrhythm."),
    X_(TX_POL_DIV2, "POLY RHYTHM 2", "Every how many steps rhythm 2 moves the four notes on (OFF: never)."),
    X_(TX_POL_DIV3, "POLY RHYTHM 3", "Every how many steps rhythm 3 moves the four notes on (OFF: never)."),
    X_(TX_POL_DIV4, "POLY RHYTHM 4", "Every how many steps rhythm 4 moves the four notes on (OFF: never)."),
    X_(TX_POL_SPAN, "POLY SPAN", "Octaves the four notes spread over; ROLL draws them, EVOLVE moves them a little."),
    X_(TX_TW_BRANCH, "TWEAK BRANCH", "The chance a hit plays on track TO's sound instead of this one's, so two tracks "
                                     "answer each other; 0 is off. The tosses replay with the SEED."),
    X_(TX_TW_BR_TO, "TWEAK BRANCH TO", "The track a branched hit plays on; OFF keeps every hit here. Turned on: COIN "
                                       "tosses each hit, TOGGLE switches side on a toss won, LATCH tosses once a bar."),
    X_(TX_TW_BR_MODE, "TWEAK BRANCH MODE", "COIN tosses each hit; TOGGLE switches side on a toss won (100 alternates); "
                                           "LATCH tosses once a bar and keeps the bar's hits on one side."),
    X_(TX_TW_LOGIC, "TWEAK LOGIC", "Combines the hits with track WITH's: AND plays only when both hit, OR when either "
                                   "does, XOR when one does, NOT only when the other rests; OFF is its own."),
    X_(TX_TW_LG_WITH, "TWEAK LOGIC WITH", "The track LOGIC reads: a lower track's hit on this step, a higher one's on the "
                                          "step before."),
    X_(TX_TW_COND, "TWEAK COND", "The bars a hit may play in, counted from PLAY (with FORM on, from the section's "
                                 "start): 1:4 is the first bar of every four; FIRST only the first, !FIRST the rest."),
    X_(TX_ORG_SPEED, "TIDE SPEED", "How fast the track's TIDE drifts (mods: TIDE 1, 2, 3, three slow chaotic circuits): "
                                   "50 is about 17, 3 and 1 minutes a turn; each 12.5 more twice as fast."),
    X_(TX_ORG_RATE, "SWARM RATE", "How fast the track's eight SWARM LFOs run: 50 is 64 s for SWARM 1 down to 2.4 s "
                                  "for SWARM 8; each 12.5 more twice as fast."),
    X_(TX_QD_DIR, "QUAD DIRECTION", "How the track's playhead moves along its row of the grid: forward, back, back and "
                                    "forth, at random; HOLD rests on its own steps and moves only when a LINK moves it."),
    X_(TX_QD_PROB, "QUAD PROB", "The chance each of the row's notes plays: 100 every one, lower leaves gaps."),
    X_(TX_QD_LINK, "QUAD LINK", "Other QUAD tracks this one's steps also move on, one, two or all three, each played "
                                "for this step's gate: slow tracks pulled along by a fast one, or HOLD tracks played "
                                "only by this one."),
    X_(TX_NL_MODE, "NOTE LENGTH", "How long the generator holds its notes. STEP: the step's GATE. FIXED: LEN, whatever "
                                  "DIV. HIT: until the next hit, so rests let notes ring on. Atlas keeps STEP."),
    X_(TX_NL_LEN, "NOTE LENGTH LEN", "FIXED's length, from a 32nd note to a bar (1/1), at the tempo the note starts."),
    X_(TX_NL_KEYS, "NOTE LENGTH KEYS", "FIXED: how many notes may hold at once. One more ends the note nearest its end; "
                                       "the same pitch again ends the one before."),
    X_(TX_CS_Y, "CONSTELLATION Y", "The height of the ship's crosshair in the sky: the stars crossing it play as they "
                                   "cross, so it sets where the melody sits. AUTO steers it instead."),
    X_(TX_CS_DENS, "CONSTELLATION DENS", "How many stars the sky holds: more stars, more notes."),
    X_(TX_CS_SIZE, "CONSTELLATION SIZE", "How many rows either side of the crosshair a star still plays in: 0 only its "
                                         "own row, higher a wider melody. The GEN sheet (OCT+ held), Size."),
    X_(TX_CS_AUTO, "CONSTELLATION AUTO", "Who steers the ship: OFF your Y; 1 to 9 a wander of its own, faster further up; "
                                         "SEEK flies towards the next star. Set by a mod (no knob of its own)."),
    X_(TX_SR_START, "SERIES START", "Where in the infinity series the melody begins: each START a different line, "
                                    "all of them alike at every scale. EVOLVE picks new ones."),
    X_(TX_SR_INTV, "SERIES INTV", "How many degrees of the scale a step of the series is: 1 close and stepwise, "
                                  "higher wider leaps (folded back into two octaves)."),
    X_(TX_SR_LOOP, "SERIES LOOP", "OFF lets the series run on, never repeating; 1 to 16 plays that many steps of it "
                                  "round and round."),
#if GEN_CS_PLANET                                      /* (0x23D: between SERIES LOOP and QUAD RANGE) */
    X_(TX_CS_PLANET, "CONSTELLATION PLANET", "ON: one sky in four has a planet, coming round at the same bars every "
                                             "time (every 4 to 16 bars at 1/16). Caught as a star is, it plays its "
                                             "chord in the scale over four steps, up, down or up and back, louder each, "
                                             "into the loop; the sky waits meanwhile. AUTO SEEK steers for it. The GEN "
                                             "sheet says NONE when this sky has none: ROLL for another. OFF: no planet."),
#endif
#if TESSERA_MIDI_ONLY                                   /* (0x23C, 0x23D: PC SEQ, after the PLANET) */
    X_(TX_PC_STEPS, "PC SEQ STEPS", "A Program Change sequence: 2 to 8 programs taken in turn, the next one every EVERY "
                                    "notes the track plays (a chord counts once), from PLAY; each step's PROG (KNOB 3 the "
                                    "step, KNOB 4 its program; AUTO: PROGRAM plus the step's place). One synth that "
                                    "switches patches fast plays several sounds in turn. OFF: none. FX > PC SEQ."),
    X_(TX_PC_EVERY, "PC SEQ EVERY", "How many notes the track plays (1 to 64; a chord counts once) before PC SEQ sends "
                                    "its next program. FX > PC SEQ."),
#endif
    X_(TX_QD_RANGE, "QUAD RANGE", "The octaves the row's notes fold into: 3 OCT as they are, 1 OCT or 2 OCT from the "
                                  "root up, +-1 an octave either side of it. The GEN sheet (OCT+ held), Range."),
#define QD_MOVE_TEXT "How a column of QUAD's grid moves its cells between the four rows: STOP, DOWN (each note a track " \
                     "down, track 4's to track 1), UP, or RAND (a jump of 1 to 3 rows). Rows not in QUAD turn too, " \
                     "keeping the notes. OCT- held on GEN: KNOB 2 the column, KNOB 3 its MOVE."
#define QD_EVERY_TEXT "How often a column moves: every 1 to 16 steps of the first QUAD track. OCT- held on GEN: KNOB 2 " \
                      "the column, KNOB 4 its EVERY."
    X_(TX_QD_MOVE1, "QUAD MOVE 1", QD_MOVE_TEXT),
    X_(TX_QD_MOVE2, "QUAD MOVE 2", QD_MOVE_TEXT),
    X_(TX_QD_MOVE3, "QUAD MOVE 3", QD_MOVE_TEXT),
    X_(TX_QD_MOVE4, "QUAD MOVE 4", QD_MOVE_TEXT),
    X_(TX_QD_EVERY1, "QUAD EVERY 1", QD_EVERY_TEXT),
    X_(TX_QD_EVERY2, "QUAD EVERY 2", QD_EVERY_TEXT),
    X_(TX_QD_EVERY3, "QUAD EVERY 3", QD_EVERY_TEXT),
    X_(TX_QD_EVERY4, "QUAD EVERY 4", QD_EVERY_TEXT),
    X_(TX_CS_LEN, "CONSTELLATION LEN", "How many steps the loop of stars is, 1 to 16: with LOCK up a short phrase "
                                       "repeats. OCT- held on GEN, KNOB 3."),
    X_(TX_CS_FILL, "CONSTELLATION FILL", "What the steps between stars play: OFF a rest, ARP the last four stars "
                                         "again, low to high and softer. OCT- held on GEN, KNOB 4."),
    X_(TX_CH_PROG, "CHORD PROG", "The progression, on the degrees of the track's scale: POP I V vi IV, 50S I vi IV V, "
                                 "2-5-1 ii V I I, CIRCLE the scale's fifths down, TWO I IV, DRONE I alone; WALK four "
                                 "chords of the track's SEED (ROLL another, EVOLVE changes one); USER up to eight of "
                                 "your own: hold OCT- on GEN and play their roots on the keys, one key a chord (rounded "
                                 "down to the scale; letting OCT- go ends it). SCL CHORD's CHRD and VOIC shape the "
                                 "chords (CHRD OFF: triads); they are on the GEN sheet, OCT on OCT- held, KNOB 4."),
    X_(TX_CH_BARS, "CHORD BARS", "How long each chord lasts: half a bar, 1, 2 or 4 bars."),
#if TESS_GENRE2
    X_(TX_CH_HIT, "CHORD HIT", "How the chord plays: HOLD once, held to the next chord; BEAT struck again every beat; "
                               "STEP every step, for the step's GATE; OFFBEAT a short stab on the off-beats, the \"and\" halfway between "
                               "the beats (reggae's skank), for the step's GATE: at 1/8 an eighth at most, at 1/16 a "
                               "sixteenth, and SWING moves it with the step (at 1/8 the \"and\" is the swung step). "
                               "DOUBLE and BUBBLE chop the skank; STAB plays dub techno's stabs, a two-bar figure of "
                               "16ths off the beat (at 1/16; at 1/8 OFFBEAT's), for MIDI ECHO to carry. Older firmware "
                               "plays STAB as OFFBEAT."),
#else
    X_(TX_CH_HIT, "CHORD HIT", "How the chord plays: HOLD once, held to the next chord; BEAT struck again every beat; "
                               "STEP every step, for the step's GATE; OFFBEAT a short stab on the off-beats, the \"and\" halfway between "
                               "the beats (reggae's skank), for the step's GATE: at 1/8 an eighth at most, at 1/16 a "
                               "sixteenth, and SWING moves it with the step (at 1/8 the \"and\" is the swung step)."),
#endif
    X_(TX_CH_OCT, "CHORD OCT", "The chords' register, -2 to +2 octaves from their home around C3. OCT- held on GEN, "
                               "KNOB 4; SCL CHORD's CHRD and VOIC are on the GEN sheet."),
    X_(TX_GRD_KICK, "ATLAS KICK", "How much of DENSITY the kick gets: 100 all of it, 50 half, 0 none (the kick "
                                  "silent). OCT- held on GEN, KNOB 2."),
    X_(TX_GRD_SNR, "ATLAS SNARE", "How much of DENSITY the snare gets: 100 all of it, 0 none. OCT- held on GEN, "
                                  "KNOB 3."),
    X_(TX_GRD_HAT, "ATLAS HAT", "How much of DENSITY the closed hat gets: 100 all of it, 0 none. OCT- held on GEN, "
                                "KNOB 4."),
    X_(TX_GRD_TOMS, "ATLAS TOMS", "A fourth part, on the tom or the sound PART4 picks: the hits the kick and snare "
                                  "only just miss, so fills follow the groove. 0 none; up, misses further under the line "
                                  "play too (DENSITY scales it). The GEN sheet (OCT+ held), Fourth part; OCT- held on "
                                  "GEN, a black key picks the sound."),
    X_(TX_CH_ULEN, "CHORD USER LEN", "How many of USER's chords play, 1 to 8: playing them in on the keys (OCT- held "
                                     "on GEN) sets it; shorten it to leave the last ones out. The GEN sheet, Length."),
    X_(TX_SV_LOCK, "STEP EVOLVE LOCK", "A STEP track's EVOLVE page: how much of the variation stays from round to "
                                       "round. 100 holds it, 0 makes a fresh one each time."),
    X_(TX_SV_EVERY, "STEP EVOLVE EVERY", "A STEP track's EVOLVE page: bars between rounds of changes; OFF plays the "
                                         "steps as written."),
    X_(TX_SV_AMOUNT, "STEP EVOLVE AMOUNT", "A STEP track's EVOLVE page: how many steps play a change, 100 half of them: "
                                           "a note moved by a degree or two or an octave, a step dropped, two notes "
                                           "swapped, a ghost note in a rest. 0 plays the steps as written; the steps "
                                           "themselves never change until REC held keeps the changes."),
    X_(TX_GRD_PART4, "ATLAS PART4", "The fourth part's sound: TOM, CLAP, HATOP (the open hat), RIM or BELL, the DRUM "
                                    "lanes besides the kick, snare and closed hat. Hold OCT- on GEN and press its black "
                                    "key (as on the drum grid: CP OH TM RS CB)."),
    X_(TX_SUB_RATCH, "TIMING RATCH", "Plays each step's notes 1 to 8 times in equal parts of the step, a ratchet; x1 "
                                     "plays them once, as written. Each hit gets its share of the step's GATE. Notes "
                                     "NOTE LENGTH holds (FIXED, HIT) and BRANCHed ones play once."),
    X_(TX_SUB_CHANCE, "TIMING CHANCE", "How often a step ratchets: 100 every step, 0 none. The toss replays with the "
                                       "track's SEED."),
    X_(TX_CH_BREATH, "CHORD BREATH", "With HIT HOLD, the chord breathes: each voice is struck again, softer, on a "
                                     "slow cycle of its own (11 to 19 s), and the same chord again is tied over "
                                     "instead of struck (DRONE: one long chord). BREATH is the chance a voice above "
                                     "the lowest sits a cycle out, one at a time; 0 is off. The GEN sheet (OCT+ held), "
                                     "Breath (USER: Length there)."),
    XP_(TX_EN_ARC, "ENERGY ARC", "The project's slow tide, the same for every track: over 3 to 6 minutes it swings from "
                                 "the tracks as set to sparse and back. At the sparse end the generator tracks leave "
                                 "out up to 70 % more of their hits and play up to 16 softer, at the full end they "
                                 "take back their DROP and play up to 12 louder; ARC is how far it swings, round "
                                 "LEVEL, 0 off. It is the cord source ENERGY too (to a filter, a send)."),
    XP_(TX_EN_RESTS, "ENERGY RESTS", "How often the music rests: 8 to 18 s with the generator tracks silent (a CHORD "
                                     "track's held chord and its BREATH go on), at 100 about every 4 minutes, near 0 "
                                     "about every 20, sooner while ARC's tide is sparse. 0 off."),
    X_(TX_AN_VARY, "ANSWER VARY", "How much each answer changes the phrase you played: a note moved a degree or two, "
                                  "an octave, left out or swapped with the next. Each answer changes it a little more. "
                                  "0 answers it as played."),
    X_(TX_AN_ECHO, "ANSWER ECHO", "The chance a note it plays comes back once more, at half its velocity, 3 to 8 "
                                  "steps later, one in four an octave up. 0 off."),
    X_(TX_AN_FADE, "ANSWER FADE", "How long it remembers: 1 answer at 0 to 16 at 99, each softer than the last, then "
                                  "it rests until you play again. Past 16 it never forgets: the notes play on as four "
                                  "loops of different lengths, SHORT, MID or LONG (LEN), so it never quite repeats."),
    X_(TX_AN_ORDER, "ANSWER ORDER", "The order of the notes in an answer, over the rhythm you played: PLAYED, REVERSE "
                                    "or SHUFFLE (a new order each answer). OCT- held on GEN, KNOB 3."),
    X_(TX_AN_SHIFT, "ANSWER SHIFT", "Each answer is moved up or down by up to this many degrees of the scale, a new "
                                    "amount each time. 0 keeps it where you played it. OCT- held on GEN, KNOB 4."),
    X_(TX_AN_SPACE, "ANSWER SPACE", "The rest before each answer: 0 answers straight away, 100 waits 4 bars. A bar "
                                    "without a key ends the phrase you play. The GEN sheet (OCT+ held), Space."),
    X_(TX_AN_LEN, "ANSWER LEN", "With FADE at 100, the lengths of the four loops the notes play on, in steps: SHORT "
                                "5 7 11 13, MID 13 17 23 29, LONG 23 29 31 37. FADE turned past 16."),
#if TESS_OXI
    X_(TX_SUB_SHAPE, "TIMING SHAPE", "Where a ratchet's hits fall in their step: EVEN in equal parts, ACCEL closer and "
                                     "closer (a roll that speeds up), DECEL further and further apart (a bounce). SWELL "
                                     "and FADE: in equal parts, each hit louder (from 30 %) or softer (down to 30 %). The "
                                     "track's, for its RATCH and for every step's Ratchet on a STEP track."),
#else
    X_(TX_SUB_SHAPE, "TIMING SHAPE", "Where a ratchet's hits fall in their step: EVEN in equal parts, ACCEL closer and "
                                     "closer (a roll that speeds up), DECEL further and further apart (a bounce). The "
                                     "track's, for its RATCH and for every step's Ratchet on a STEP track."),
#endif
    X_(TX_MIDI_CH, "MIDI OUT CHANNEL", "The MIDI channel this track's notes go out on over USB, so each track can play "
                                       "its own instrument. AUTO follows MIDI IN's ROUT (CH1-4: tracks on 1 to 4), a drum "
                                       "track the DRUM channel; OFF sends none of its notes. Saved with the project. "
                                       "Which notes go out at all is " NOTES_OUT_AT ": KEYS, ALL or OFF. " MIDI_OUT_AT ", "
                                       "a knob for each track" MIDI_CH_ALSO "."),
    XP_(TX_KEY_LINK, "KEY LINK", "LINKED: one key for the whole project. Changing ROOT on any melodic track sets it on "
                                "the others too, as the scale always is; drum tracks keep theirs. OWN: each track its "
                                "own ROOT. Turning it on gives every track the selected track's key. SCL's Key link row; "
                                "on in a new project, saved with it."),
    X_(TX_SD_SOURCE, "SOURCE", "A STEP pattern for TURING, EUCLID, MARKOV or MORPH to play from: a track (T1 to T4; Tessera MIDI T1 to T8) is that "
                               "track's pattern playing now (this track's own too), which stays as written. KEYS: a take "
                               "played on this track's keys or MIDI IN (up to 16 notes; a bar without a key ends it, "
                               "the next note starts a new one; REC held prints it to STEP). TURING "
                               "loops its first LEN steps and PROB changes them a step at a time; EUCLID plays its "
                               "notes in order on its hits; MARKOV learns what follows what in it (LEAP: jumps "
                               "anywhere); MORPH blends it (A) with a variation of it (B). OFF, or a pattern without "
                               "notes: the generator's own. ANSWER: the pattern's first 16 notes are its call, read "
                               "again before each answer; the keys then just play. A track with a generator: the notes it plays "
                               "are the call. OCT- held on GEN, KNOB 2."),
    X_(TX_SD_KEEP, "KEEP", "With a SOURCE, what stays as written. FREE: a step's pitch or its hit may change. "
                           "RHYTHM: only the pitches change (EUCLID: the source's own rhythm, on EUCLID's pitches). "
                           "PITCH: only the hits come and go (MARKOV: the notes in written order). OCT- held on GEN, "
                           "KNOB 3."),
    X_(TX_SUB_HUMAN, "TIMING HUMAN", "Plays each step a little late, as a player behind the beat: up to this many ms, "
                                     "a new amount each step, never early and never more than a quarter of the step. "
                                     "The same each time the piece plays. 0 on the grid. STEP tracks too (with a "
                                     "step's NUDGE). TWEAK's HUMAN varies velocity and length."),
    X_(TX_ACC_LIMIT, "ACCUM LIMIT", "How far a step's Accumulate takes its notes, in scale degrees from the note "
                                    "as written: 7 is an octave of a 7-note scale. The pattern's sheet (OCT+ held "
                                    "on NOTES)."),
    X_(TX_ACC_MODE, "ACCUM MODE", "What a step's Accumulate does at LIMIT. WRAP: back to the note as written, and "
                                  "on again. PING: turns round and comes back. CLAMP: stays there. PLAY and a new "
                                  "pattern start it again."),
    X_(TX_SD_GRAVITY, "GRAVITY", "The pull home. With EVERY on, this share of EVOLVE's rounds moves the generator "
                                 "back toward its settings as you last set them, instead of changing it: it drifts, "
                                 "then comes home. With a SOURCE, this share of the steps plays the source as written "
                                 "at its place. 0: none. OCT- held on EVOLVE or GEN, KNOB 4."),
    X_(TX_SV_HOW, "EVOLVE HOW", "What STEP EVOLVE's rounds do to the steps. DRIFT: moves by scale degrees, octave "
                                "jumps, drops, swaps and ghost notes. ADORN, ornaments that only add: ratchets, "
                                "octave jumps, neighbour notes, passing notes in the rests. SERIAL: the whole phrase "
                                "at once: backwards, upside down, rotated or half of it at half speed; AMOUNT is the "
                                "chance of one a round, LOCK of it staying. OCT- held on EVOLVE, KNOB 4."),
    XP_(TX_EN_LEVEL, "ENERGY LEVEL", "The project's energy, played by hand: ARC's tide swings round it. Up, the "
                                     "generator tracks take back their DROP and play up to 12 louder; down, they leave "
                                     "out hits and play softer. EVOLVE changes less when low, more when high. 0: as "
                                     "set."),
    X_(TX_EN_DEPTH, "ENERGY DEPTH", "How much ENERGY (its LEVEL, ARC's tide, RESTS) moves this track. 100 all of it, "
                                    "0 an anchor that plays as set whatever the energy. OCT- held on ENERGY, KNOB 1."),
    X_(TX_FM_DEVELOP, "FORM DEVELOP", "How far a section varies each time FORM comes back to it: it stays "
                                      "recognisable but is never quite the same. The section itself is kept, so the "
                                      "next return starts from it again. GRAVITY is the chance a return stays exact. "
                                      "0: every return exact. OCT- held on FORM, KNOB 1."),
    X_(TX_MIDI_TR, "MIDI OUT TRANSPOSE", "Moves this track's notes up or down on their way out over MIDI, in "
                                         "semitones (12 an octave), for an instrument or a MIDI-to-CV module that "
                                         "plays them too high or too low. The track's own sound is unchanged; a note "
                                         "moved past MIDI's range is not sent. 0: as played. Saved with the project. "
                                         "OCT- held on " MIDI_OUT_AT ", a knob for each track."),
    XP_(TX_TUNE, "TUNING", "A tuning of your own for the whole project, as the scale is: USR1 to USR4 play the "
                           "Scala (.scl) files sent from the web editor (PROJECTS, Tunings), saved with the project. The "
                           "keys, the generators, QNT and chords play its degrees; ROOT and TRN move it. OFF, or an "
                           "empty slot, plays SCL's scale. SCL > SCALES, the USER family."),
    X_(TX_SOUND, "SOUND", "OFF: this track plays no sound of its own, so it takes none of the FM-1's voices. Its notes "
                          "still go out over MIDI on its channel, and its GATE, NOTE and CV still move the mods: a "
                          "track for an outside synth, or a lane that only modulates the others. ON: as always. Saved "
                          "with the project. GLO > MIDI OUT's sheet (OCT+ held), Sound T1 to T4."),
    XP_(TX_FC_FORM, "CHAIN FORM", "One FORM for the whole project: on each phrase line it moves to its next letter, and "
                                  "every generator track that FOLLOWs moves with it to its own A, B or C, so the tracks' "
                                  "sections line up. OFF: each track as set (its own FORM, or none). GLO > CHAIN, KNOB 1."),
    #if TESS_PHRASE_LONG
    XP_(TX_FC_PHRASE, "CHAIN PHRASE", "How long a phrase of the CHAIN is: 4, 8, 16, 32 or 64 bars, counted from PLAY. "
                                      "The letters change on its lines. MOVES' bars repeat every 16. GLO > CHAIN, KNOB 2."),
#else
    XP_(TX_FC_PHRASE, "CHAIN PHRASE", "How long a phrase of the CHAIN is: 4, 8 or 16 bars, counted from PLAY. The "
                                      "letters change on its lines. GLO > CHAIN, KNOB 2."),
#endif
    XP_(TX_FC_WANDER, "CHAIN WANDER", "0 plays the CHAIN's FORM as written, round and round. Up, the next letter is "
                                      "more often chosen than read: A comes back the longer the music is away, a "
                                      "new letter only after a return to A, and each phrase away makes the next new "
                                      "section more different. The same piece from PLAY each time. GLO > CHAIN, KNOB 3."),
    XP_(TX_FC_REP1, "CHAIN REPEAT 1", "How many phrases the CHAIN's first letter plays, 1 to 8. GLO > CHAIN, OCT+ "
                                      "held, KNOB 1."),
    XP_(TX_FC_REP2, "CHAIN REPEAT 2", "How many phrases the CHAIN's second letter plays, 1 to 8. GLO > CHAIN, OCT+ "
                                      "held, KNOB 2."),
    XP_(TX_FC_REP3, "CHAIN REPEAT 3", "How many phrases the CHAIN's third letter plays, 1 to 8. GLO > CHAIN, OCT+ "
                                      "held, KNOB 3."),
    XP_(TX_FC_REP4, "CHAIN REPEAT 4", "How many phrases the CHAIN's fourth letter plays, 1 to 8. GLO > CHAIN, OCT+ "
                                      "held, KNOB 4."),
    X_(TX_FC_FOLLOW, "FORM FOLLOW", "FOLLOW: this track's sections change with the CHAIN's letters, on its phrase "
                                   "lines (its EVERY waits meanwhile). OWN: it keeps its own FORM. Not set, a track "
                                   "follows while its own FORM is OFF. Only while the CHAIN's FORM is on. OCT- held on "
                                   "FORM, KNOB 2."),
    X_(TX_FC_SKIP, "FORM SKIP", "The chance this track stays in its section one phrase longer where the CHAIN moves "
                                "on, then catches up; never twice running. 0: always with the CHAIN. OCT- held on "
                                "FORM, KNOB 3."),
    XP_(TX_ET_AMOUNT, "ENTRIES", "0: every track plays as set. Up, tracks drop out and come back on the CHAIN's phrase "
                                 "lines: how many may be out at once, up to all but one. Exits come where a section "
                                 "begins, melody first; entries one a phrase, bass first. Above 50 the phrase before a "
                                 "return to A thins to the anchors and A comes back full. A muted track stays muted; "
                                 "its key on GLO brings an out track back. GLO > ENTRIES, KNOB 1."),
    XP_(TX_ET_DWELL, "ENTRIES DWELL", "The phrases a track stays in or out at least before Entries moves it again, 1 to "
                                      "8. GLO > ENTRIES, KNOB 2."),
    XP_(TX_ET_STYLE, "ENTRIES STYLE", "How a track leaves and comes back: CUT at once on the phrase line, or FADE over "
                                      "FADE bars from it. GLO > ENTRIES, KNOB 3."),
    XP_(TX_ET_FADE, "ENTRIES FADE", "The bars a FADE takes, 1 to 4. GLO > ENTRIES, KNOB 4."),
    X_(TX_ET_ROLE, "ENTRIES ROLE", "What the track is to Entries: BASS comes in first and goes last, then RHYTHM, "
                                   "HARMONY, MELODY (a melody only over a bass or harmony). ANCHOR is never taken out. "
                                   "AUTO: CHORD or chords harmony, ATLAS, drums or NOISE rhythm, the lowest track (a fifth "
                                   "below the rest, or below C3) bass, else melody. "
                                   "GLO > ENTRIES with OCT- held, or OCT- held on FORM, KNOB 4."),
    XP_(TX_PL_LENGTH, "PIECE LENGTH", "FREE: the music plays on unplanned. A length, 1 minute to 4 hours: the piece is "
                                      "planned to it from PLAY, its SHAPE steering ENERGY (ARC how far), ENTRIES (how "
                                      "many tracks play) and the CHAIN (further away near the top, A in the last part). "
                                      "At the tempo now: a faster tempo, more bars. GLO > PIECE, KNOB 1."),
    XP_(TX_PL_SHAPE, "PIECE SHAPE", "The piece's arc from sparse to full: ARCH one climax at PEAK; RISE a build to the "
                                    "end; FALL starts full and dissolves; PLATEAU a long hold round PEAK; VALLEY full "
                                    "with a breakdown at PEAK; WAVES COUNT swells; BUILDS COUNT rises each dropped at "
                                    "once; STEPS terraces; FLAT steady; USER your eight levels. All but RISE and FALL "
                                    "begin and end sparse. GLO > PIECE, KNOB 2."),
    XP_(TX_PL_PEAK, "PIECE PEAK", "Where the climax of ARCH, PLATEAU, VALLEY or STEPS sits, as a share of the length "
                                  "(62 %: the golden section). GLO > PIECE, KNOB 3."),
    XP_(TX_PL_COUNT, "PIECE COUNT", "How many swells (WAVES), builds (BUILDS) or terraces (STEPS), 2 to 8. GLO > PIECE, "
                                    "KNOB 3."),
#if TESSERA_MIDI_ONLY
    XP_(TX_PL_END, "PIECE END", "At the end of the LENGTH: STOP lets the tracks fade and the tails ring, then stops; "
                                "LOOP plays the same piece again; NEW draws new SEEDs and plays a new piece; FREE plays "
                                "on unplanned; NEXT fades out as STOP, then loads the next saved project and plays it "
                                "(older firmware: LOOP). GLO > PIECE, KNOB 4."),
#else
    XP_(TX_PL_END, "PIECE END", "At the end of the LENGTH: STOP lets the tracks fade and the tails ring, then stops; "
                                "LOOP plays the same piece again; NEW draws new SEEDs and plays a new piece; FREE plays "
                                "on unplanned. GLO > PIECE, KNOB 4."),
#endif
    XP_(TX_PL_USER1, "PIECE USER 1", "SHAPE USER: the level at the piece's start. GLO > PIECE, OCT- held: KNOB 1 point 1, KNOB 2 its level."),
    XP_(TX_PL_USER2, "PIECE USER 2", "SHAPE USER: the level a seventh in. GLO > PIECE, OCT- held: KNOB 1 point 2, KNOB 2 its level."),
    XP_(TX_PL_USER3, "PIECE USER 3", "SHAPE USER: the level two sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 3, KNOB 2 its level."),
    XP_(TX_PL_USER4, "PIECE USER 4", "SHAPE USER: the level three sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 4, KNOB 2 its level."),
    XP_(TX_PL_USER5, "PIECE USER 5", "SHAPE USER: the level four sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 5, KNOB 2 its level."),
    XP_(TX_PL_USER6, "PIECE USER 6", "SHAPE USER: the level five sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 6, KNOB 2 its level."),
    XP_(TX_PL_USER7, "PIECE USER 7", "SHAPE USER: the level six sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 7, KNOB 2 its level."),
    XP_(TX_PL_USER8, "PIECE USER 8", "SHAPE USER: the level at the end. GLO > PIECE, OCT- held: KNOB 1 point 8, KNOB 2 its level."),
#define MACRO_TEXT "A hand control for the whole project, 0 to 100 %. On its own it does nothing: pick MACRO as a mod's " \
                   "SOURCE (MODS) and send it anywhere, to as many places as you like. GLO > PERF, KNOB 1 to 4."
    XP_(TX_MACRO1, "MACRO 1", MACRO_TEXT),
    XP_(TX_MACRO2, "MACRO 2", MACRO_TEXT),
    XP_(TX_MACRO3, "MACRO 3", MACRO_TEXT),
    XP_(TX_MACRO4, "MACRO 4", MACRO_TEXT),
#undef MACRO_TEXT
    X_(TX_TW_HOLD, "FOLLOW HOLD", "Sample and hold for FOLLOW: the followed track's note is taken only when the "
                                  "HOLD track plays, and this track keeps playing it in its own rhythm until the next "
                                  "one. OFF: a new note on each of its own hits. TWEAK, OCT- held, KNOB 4."),
#define FC_KEY_TEXT "A key change for the CHAIN's section: while the project plays it, every track that FOLLOWs the " \
                    "CHAIN moves its notes this many semitones, scale and all (+5 a fourth up, +7 a fifth, -2 a tone " \
                    "down). STEP tracks move too; drum tracks and OWN tracks keep theirs. A " \
                    "is the key as set. 0: no change. SCL's Key in B and Key in C rows; saved with the project."
    XP_(TX_FC_KEYB, "KEY B", FC_KEY_TEXT),
    XP_(TX_FC_KEYC, "KEY C", FC_KEY_TEXT),
    X_(TX_SUB_SPLIT, "TIMING SPLIT", "The chance a step plays at half its division: 1/8 to 1/16. HOW says what it does. "
                                     "Never the bar's first step, nor a step that ratchets or ties. The same each "
                                     "time the piece plays; ROLL gives new tosses. 0 off. OCT- held on TIMING, KNOB 1."),
    X_(TX_SUB_SPLIT_HOW, "TIMING HOW", "What a SPLIT step does. DOUBLE: the note, then a neighbouring note of the scale "
                                       "halfway through the step (a drum: the same hit). PUSH: the note halfway "
                                       "through the step, late only. MIX: tosses for one or the other. OCT- held on "
                                       "TIMING, KNOB 2."),
    X_(TX_TW_FHOW, "FOLLOW HOW", "How FOLLOW turns the other track's note. SAME: that note, SHIFT degrees away. "
                                 "CHORD: the third, fifth or seventh of the chord on it, whichever is nearest this "
                                 "track's last note. CONTRA: moves the other way, mirrored around the first note "
                                 "followed. BASS: an octave or two down, on beats 1 and 3 only. CANON1..8: its note "
                                 "that many notes back. HARM: each note of the scale up the other track goes, the "
                                 "next note up of the chord a CHORD track plays, SHIFT chord notes away (no CHORD "
                                 "track: as SAME). TWEAK, OCT- held, KNOB 2."),
#if TESS_GENRE
    X_(TX_TW_FRHY, "FOLLOW RHYTHM", "When a following track plays. OWN: on its own hits. SOURCE: only when the "
                                    "followed track has played a note, so the two move together (a lower track "
                                    "number lands on the same step). BOTH: its own hits and the other's. KICK: only "
                                    "on an ATLAS source's kicks. NOKICK: its own hits, but never on a kick (a bass "
                                    "between the kicks). AFTER: only the step after each kick (a rolling bass). "
                                    "TWEAK, OCT- held, KNOB 3."),
#else
    X_(TX_TW_FRHY, "FOLLOW RHYTHM", "When a following track plays. OWN: on its own hits. SOURCE: only when the "
                                    "followed track has played a note, so the two move together (a lower track "
                                    "number lands on the same step). BOTH: its own hits and the other's. TWEAK, OCT- "
                                    "held, KNOB 3."),
#endif
    X_(TX_PAT_GEN, "PAT GEN", "ON: each of the track's 8 patterns keeps its own MODE, the generator's knobs, "
                              "SEED and EVOLVE's EVERY, AMOUNT and LOCK, so switching pattern (by hand, "
                              "PATTERNS, SONG) switches the generator, which starts again from the pattern's "
                              "SEED. Turning it ON gives all 8 the settings as they are; COPY copies them "
                              "with the steps. FORM, TWEAK and the rest stay the track's. OFF: the "
                              "generator's settings are the track's. EVOLVE, OCT- held, KNOB 3."),
    X_(TX_MIDI_DMAP, "MIDI OUT DRUM MAP", "The notes a drum track or ATLAS sends out over MIDI. GM: General "
                                        "MIDI's drum notes (kick 36, snare 38, closed hat 42). ROW: one note "
                                        "a drum in a row from 36, in the order of a drum machine's tracks such "
                                        "as the Analog Rytm's: kick, snare, rim, clap, -, low tom, -, -, closed "
                                        "hat, open hat, -, bell. TRANSPOSE moves the row onto the machine's "
                                        "first note. MIDI OUT's sheet (OCT+ held), Drum map T1 to T4."),
    X_(TX_ET_ORDER, "ENTRIES ORDER", "When the track comes in: 1ST to 4TH, one a phrase in that order, and out the "
                                     "other way round (last in, first out). AUTO: by ROLE, after the numbered tracks. "
                                     "ANCHOR still never goes out; only AUTO tracks wait for a bass or harmony. GLO > "
                                     "ENTRIES' sheet (OCT+ held), Order T1 to T4. A number another track holds: the two swap."),
    X_(TX_SEQ_DIR, "PATTERN DIR", "The order the STEP pattern plays its steps in, each pattern its own. FWD: 1 to the "
                                  "end. BACK: the end to 1. PEND: there and back, the ends once. FOLD: from "
                                  "the ends inwards, 1, the end, 2, .. RAND: any step. DRUNK: a step on or back at random. A pass "
                                  "is still LEN steps, so conditions, Accumulate and pattern changes keep the bar. "
                                  "The pattern's sheet (OCT+ held), Direction."),
    X_(TX_CH_STRUM, "CHORD STRUM", "A chord's notes start this many ms apart, as a strummed chord (in all at most "
                                   "half its length). OFF: together. OCT- held on GEN, KNOB 2."),
    X_(TX_CH_SDIR, "CHORD DIR", "A strum's first note: UP the lowest, DOWN the highest, ALT turns round each "
                                "strike. OCT- held on GEN, KNOB 3."),
    XP_(TX_BUSA_MODE, "BUS A MODE", "How the mods into BUS A combine. SUM: added, -1..1. MAX: the highest (two "
                                     "gates: either, OR). MIN: the lowest (both, AND). DIFF: how far apart the first "
                                     "two are (two gates: one or the other, XOR). The source BUS A reads the result "
                                     "a block later. MODS' sheet (OCT+ held)."),
    XP_(TX_BUSA_LAG, "BUS A LAG", "A slew on BUS A: the time a whole move from 0 to 1 takes, up or down. A "
                                   "gate into a lagged bus rises and falls as an envelope. OFF: none. MODS' sheet "
                                   "(OCT+ held)."),
    XP_(TX_BUSB_MODE, "BUS B MODE", "How the mods into BUS B combine. SUM: added, -1..1. MAX: the highest (two "
                                     "gates: either, OR). MIN: the lowest (both, AND). DIFF: how far apart the first "
                                     "two are (two gates: one or the other, XOR). The source BUS B reads the result "
                                     "a block later. MODS' sheet (OCT+ held)."),
    XP_(TX_BUSB_LAG, "BUS B LAG", "A slew on BUS B: the time a whole move from 0 to 1 takes, up or down. A "
                                   "gate into a lagged bus rises and falls as an envelope. OFF: none. MODS' sheet "
                                   "(OCT+ held)."),
    XP_(TX_MOD_DEPTH, "MOD DEPTH", "How much of every mod's move plays, 0 to 100 %: the moving part (AMOUNT times its "
                                   "source) of each mod, FILL, TEMPO and CC ones too; never an OFFSET, so fixed mods, a "
                                   "CC's base and a GATE's threshold stay. 0: the patch dry. A mod onto MOD DEP (a MACRO) "
                                   "rides it. A GATE onto FILL at 100 % stops holding FILL under 50 %. GLO > PERF's "
                                   "sheet (OCT+ held)."),
    X_(TX_AN_CHORD, "ANSWER CHORD", "ARP: notes played together are spread one a step apart (the old behaviour, so "
                                    "an answer never surprises an old project). TRUE: they share the step and answer "
                                    "back as a real chord. The GEN sheet (OCT+ held), Chord."),
    X_(TX_AN_MODE, "ANSWER MODE", "REPLY: it waits for your phrase to end (a bar without a key), then SPACE, then "
                                  "answers it (as before). BEND: it does not wait. Every note comes back TIME steps "
                                  "later while you play, again and again, softer and more changed each time: a delay "
                                  "with a mind of its own. FADE: how many repeats (at the top, on and on). VARY: how "
                                  "far each repeat drifts. SHIFT: the repeats climb or sink, up to that many degrees "
                                  "a bar, a new way each bar. ORDER: the first repeats play your line reversed or shuffled. BREAK: the "
                                  "glitches. VARY, SHIFT, ECHO and BREAK at 0: a plain delay. The GEN sheet (OCT+ "
                                  "held), Mode."),
    X_(TX_AN_TIME, "ANSWER TIME", "BEND: the steps between a note and its repeat, and between repeats: 1 to 16 "
                                  "(3: a dotted eighth at 16 steps a bar). The GEN sheet (OCT+ held), Time."),
    X_(TX_AN_BREAK, "ANSWER BREAK", "BEND: the chance a repeat glitches, this once: it slips a step early or late, "
                                    "skips, stutters (again a step later) or jumps back to a note you played a little "
                                    "before. 0: never. The GEN sheet (OCT+ held), Break."),
    XP_(TX_QNT_LINK, "QNT LINK", "LINKED: one QNT for the whole project, and one MPC degree: changing either on any "
                                "track sets it on every track. OWN: each track its own, so one track can take MPC pads "
                                "while others follow the chords (CHRD) or HARM. Turning it on gives every track the "
                                "selected track's. SCL's QNT link row; on in a new project, saved with it."),
    X_(TX_SECTION_PC, "SECTION PC", "ON: when the CHAIN goes to section A, B or C, the track sends Program Change "
                                    "0, 1 or 2 on its MIDI OUT channel, so a sequencer or a groovebox on that "
                                    "channel switches its pattern or scene with the piece's form. Sent on the "
                                    "phrase line, before its first notes, and at PLAY; a repeat of the same "
                                    "section sends nothing. Nothing with FORM OFF, MIDI OUT OFF or the track's "
                                    "channel OFF. MIDI OUT's sheet (OCT+ held), Section PC T1 to T4."),
    X_(TX_CH_WHEN, "CHORD MOVE WHEN", "Which strikes of a BEAT, STEP or OFFBEAT chord move (BY), back home on the "
                                      "next: LAST the bar's last, LAST 2, ODD every second, CHANGE the last before "
                                      "a new chord, RAND one a bar. GEN sheet."),
    X_(TX_CH_BY, "CHORD MOVE BY", "How far a strike moves: the whole shape by semitones (ST), up the scale in key "
                                  "(DEG), turned over (INV), an octave, the top note a degree (TOP), or the next "
                                  "chord a semitone below (LEAD). GEN sheet."),
#if TESS_BUS_CD                                     /* (an 8-track build's: tools/gen_help.py leaves them out) */
    XP_(TX_BUSC_MODE, "BUS C MODE", "How the mods into BUS C combine, as BUS A's: SUM, MAX (either, OR), MIN (both, "
                                     "AND), DIFF (the first two apart, XOR). The source BUS C reads the result a block "
                                     "later. MODS' sheet (OCT+ held)."),
    XP_(TX_BUSC_LAG, "BUS C LAG", "A slew on BUS C, as BUS A's: the time a whole move from 0 to 1 takes. OFF: none. "
                                   "MODS' sheet (OCT+ held)."),
    XP_(TX_BUSD_MODE, "BUS D MODE", "How the mods into BUS D combine, as BUS A's: SUM, MAX (either, OR), MIN (both, "
                                     "AND), DIFF (the first two apart, XOR). The source BUS D reads the result a block "
                                     "later. MODS' sheet (OCT+ held)."),
    XP_(TX_BUSD_LAG, "BUS D LAG", "A slew on BUS D, as BUS A's: the time a whole move from 0 to 1 takes. OFF: none. "
                                   "MODS' sheet (OCT+ held)."),
#endif
#if TESS_ATLAS_BANKS                                /* (an 8-track build's: tools/gen_help.py leaves it out) */
    X_(TX_GRD_BANK, "ATLAS BANK", "The map X and Y scan: ALL is the original one, the others a genre's own. In "
                                  "each, Y picks one of five feels of the genre and X goes from its bare skeleton to "
                                  "its fullest, so the grid never leaves the genre. DUB, REGGAE and AFRO play the "
                                  "snare part on the rim, TECHNO, HOUSE and ELECTRO on the clap. GEN sheet."),
#endif
#if TESS_KIT_FROM                                   /* (an 8-track build's: tools/gen_help.py leaves it out) */
    X_(TX_KIT_FROM, "KIT FROM", "On a DRUM track, another DRUM track's kit plays its hits: that track's sounds, samples, "
                                "chokes, level and FX, so several generators can share one kit (a EUCLID on the "
                                "kick, another on the hats). OWN: its own kit. A track that is not DRUM: its own. "
                                "The track's mute, ENTRIES and velocity still act on its hits. SOUND sheet."),
#endif
#if TESS_FLOURISH                                   /* (an 8-track build's: tools/gen_help.py leaves them out) */
    X_(TX_FL_WHERE, "FLOURISH WHERE", "When the track plays its FLOURISH: on the last bar of every 2, 4 or 8 bars since "
                                      "PLAY, every time, so the piece stays a composition. OFF: never. TIMING sheet."),
    X_(TX_FL_WHAT, "FLOURISH WHAT", "The move, after whatever the generator or the steps play: DOUBLE each note twice "
                                    "(drums a roll), DROP silent, ECHO the track thrown to the echo (over MIDI: its notes "
                                    "repeat, as FX > ECHO), OCTAVE an octave "
                                    "away (bass down, the rest up; drums a roll). Always in key. TIMING sheet."),
    X_(TX_FL_HEAT, "FLOURISH HEAT", "How much: 1 the bar's last step, 2 its last two, 3 the last two harder (a faster "
                                    "roll, ECHO with REPEAT lifted). TIMING sheet."),
#endif
#if TESS_GEN_FIT                                    /* (an 8-track build's: tools/gen_help.py leaves them out) */
    X_(TX_GN_LANE, "GEN LANE", "On a DRUM track, the drum every note of the generator plays: ALL lets its pitches pick "
                               "the drums (kick, snare, hats as the notes fall), BD to CB keep every hit on that one, so "
                               "the generator gives only the rhythm and the accents. Other tracks: no effect. GEN sheet."),
    X_(TX_GN_RANGE, "GEN RANGE", "Keeps any generator's notes inside 1, 2 or 3 octaves from its home note (C2 for TURING "
                                 "and MARKOV, C3 for the others), folding the rest in by octaves, so they stay in key. "
                                 "SPAN still spreads them first. OFF: as the generator plays. GEN sheet."),
#endif
#if TESS_CH_NOTES                                  /* (an 8-track build's: tools/gen_help.py leaves them out) */
    X_(TX_CH_OFS1, "CHORD NOTE 1", "With MOVE BY NOTES, how far the chord's lowest note moves on the strikes MOVE WHEN "
                                   "picks, -12 to 12, in semitones or scale degrees (IN). GEN sheet."),
    X_(TX_CH_OFS2, "CHORD NOTE 2", "With MOVE BY NOTES, how far the chord's second note moves, as NOTE 1. GEN sheet."),
    X_(TX_CH_OFS3, "CHORD NOTE 3", "With MOVE BY NOTES, how far the chord's third note moves, as NOTE 1. GEN sheet."),
    X_(TX_CH_OFS4, "CHORD NOTE 4", "With MOVE BY NOTES, how far the chord's fourth note (and any above it) moves, as "
                                   "NOTE 1. GEN sheet."),
    X_(TX_CH_ODEG, "CHORD NOTES IN", "MOVE BY NOTES' offsets in semitones (ST) or steps of the track's scale (DEG: the "
                                     "moved notes stay in key). GEN sheet."),
    X_(TX_CH_SLEN, "CHORD STEPS", "With MOVE BY STEPS, how many strikes the transposes run over, 1 to 16: each strike "
                                  "of a chord (any HIT but HOLD) takes the next one, from PLAY and round. Set them "
                                  "on the STEPS page, in semitones or scale degrees (IN); 0 leaves a strike as it is."),
#endif
#if TESSERA_MIDI_ONLY
    X_(TX_CH_SPREAD, "CHORD SPREAD", "Opens a chord over 1 to 3 octaves more: its lowest note stays, its top note goes up "
                                     "them all, the notes between in proportion. After VOIC; OFF leaves the chord as VOIC "
                                     "makes it. SCL > CHORD."),
    X_(TX_CH_BASS, "CHORD BASS", "Adds the chord's root 1 or 2 octaves down, below every other note: for a bass synth "
                                 "on its own channel (BASS CH). Only a chord of two notes or more; a full six-note chord "
                                 "gives up its fifth. OFF: no bass note. SCL > CHORD."),
    X_(TX_CH_BASSCH, "BASS CHANNEL", "The MIDI channel BASS's note goes out on: SAME, the track's own, or 1 to 16. The "
                                     "chords the track makes as it plays (keys, MIDI in, the CHORD generator); notes "
                                     "recorded into steps go out as they are. FX > CHANNELS."),
#endif
#if TESS_MIDI_FX
    X_(TX_CH_RR, "CHANNEL SPREAD", "Spreads a POLY track's notes over COUNT channels from its own, for a synth with a "
                                   "voice a channel: CHORD puts each note of a chord (played, or a step's) on the next "
                                   "channel up (the lowest on the track's), ROUND each new note on the next channel with nothing playing. A "
                                   "microtonal scale then bends each note on its own channel. MONO tracks and kits stay "
                                   "on one channel; ECHO's repeats follow their note. OFF: one channel. FX > CHANNELS."),
    X_(TX_CH_RRN, "CHANNEL COUNT", "How many channels SPREAD uses, 2 to 8, from the track's own up (past 16: round to "
                                   "1). FX > CHANNELS."),
#endif
#if TESSERA_MIDI_ONLY
    X_(TX_DL_NOTE, "LANE NOTE", "The note a drum lane sends: AUTO, the track's DRUM MAP (GM: the kick 36, the snare 38 "
                                ".. ROW: a row from 36), or any note, for a drum machine with its own map. The black keys "
                                "pick the lane. SEQ > LANE."),
    X_(TX_DL_CH, "LANE CHANNEL", "The MIDI channel a drum lane sends on: SAME, the track's, or 1 to 16, so one drum track "
                                 "plays several machines. SEQ > LANE."),
#endif
#if TESS_DLANES
    X_(TX_DL_LEN, "LANE LENGTH", "A drum lane's own length, 1 to 64 steps, against the track's: a lane of 3 or 7 steps "
                                 "drifts over a bar of 16 (polymeter). It reads the grid's steps from the first. 0: the "
                                 "track's LEN (TRK). SEQ > LANE."),
    X_(TX_DL_DIV, "LANE DIVISION", "A drum lane's own step length, 1/4 to 4 bars, against the track's DIV: hats in 1/32 "
                                   "over a kick in 1/16. TRK: the track's DIV and swing. SEQ > LANE."),
    X_(TX_DL_EUCL, "LANE EUCLID", "Plays this many hits spread as evenly as they go over the lane's length (a Euclidean "
                                  "rhythm) in place of the lane's hits on the grid, which stay as they were. 0: the grid. "
                                  "On an ATLAS track: played on top of its groove, the lane's LEN, DIV, ROT and RATCH "
                                  "with it (without EUCL they do nothing there). SEQ > LANE+."),
    X_(TX_DL_ROT, "LANE ROTATE", "Turns the lane's Euclidean rhythm this many steps on. Only with EUCL. SEQ > LANE+."),
    X_(TX_DL_CHANCE, "LANE CHANCE", "The chance each hit of the lane plays, on top of the step's own CHANCE. 100: every "
                                    "hit. SEQ > LANE+."),
    X_(TX_DL_RATCH, "LANE RATCHET", "Plays each hit of the lane 1 to 8 times in equal parts of its step, in place of the "
                                    "step's RATCH: rolls on the hats only. STEP: the step's own. SEQ > LANE+."),
    X_(TX_DL_COND, "LANE CONDITION", "A condition the lane's hits must meet as well as the step's: 1:2 every other pass of "
                                     "the lane, FILL while FILL is held, 1ST the first pass (!1ST all but). OFF: every pass. SEQ > LANE+ "
                                     "(Tessera MIDI: OCT- held)."),
#endif
#if TESSERA_MIDI_ONLY
    X_(TX_DL_NUDGE, "LANE NUDGE", "Sends the lane's notes up to 20 ms late or early, on top of the step's NUDGE and the "
                                  "track's: a hat a little behind the beat, or a slow machine lined up. Early makes the "
                                  "others wait (as the track's NUDGE). SEQ > LANE+, OCT- held."),
#define ET_PART_TEXT "A drum or ATLAS track: there, white keys 1 to 4 (KICK, SNARE, HAT, PART 4) or 1 to 8 (its lanes) " \
                     "take parts out or back in, in the letter white key 9, 10 or 11 picks (A, B, C)."
#define ET_CELL_TEXT "AUTO: ENTRIES decides. IN: the track always plays there. OUT: never. FADE: it plays, fading in " \
                     "over the section's first phrase and out over its last. GLO > ENTRIES with OCT- held, the "     \
                     "selected track's"
    X_(TX_ET_CELLA, "ENTRIES A", "What the track does in the FORM's A sections. " ET_CELL_TEXT ", KNOB 2. " ET_PART_TEXT),
    X_(TX_ET_CELLB, "ENTRIES B", "What the track does in the FORM's B sections. " ET_CELL_TEXT ", KNOB 3. " ET_PART_TEXT),
    X_(TX_ET_CELLC, "ENTRIES C", "What the track does in the FORM's C sections. " ET_CELL_TEXT ", KNOB 4. " ET_PART_TEXT),
#undef ET_CELL_TEXT
#undef ET_PART_TEXT
#endif
#if TESS_ARP_X
    X_(TX_AR_FAST, "ARP FAST", "The arp at 10 to 60 notes a second, whatever the tempo: chords that buzz as one tone. "
                               "Turn ARP's RATE past 1/32. At the top of GATE each note is tied to the next, so a LEGATO "
                               "synth slides without starting its envelope again. OFF: RATE's division."),
    X_(TX_AR_OCTM, "ARP OCTAVE MODE", "How the arp goes through its octaves: UP, all the notes an octave at a time, then "
                                      "the next; UP/DN, up and back down; EACH, each note through all its octaves before "
                                      "the next. ARP+. ARP SEQ with OCT- held, KNOB 3, INTERVAL: OCT, or each repeat "
                                      "climbs 1 to 11 semitones (7: in fifths) in place of an octave."),
    X_(TX_AR_RESTART, "ARP RESTART", "When the arp's pattern (and its steps) starts again from the top: OFF, only at the "
                                     "first key; CHORD, at each new note or chord; BAR, on each bar line. ARP+."),
    X_(TX_AR_SRC, "ARP FROM", "What the arp plays: KEYS, the notes held (or from MIDI IN); T1 to T8, the notes that track "
                              "plays, such as a CHORD track's chord (mute that track to hear only the arp); AUTO, the "
                              "keys while held, else, while playing, the track's own steps, a CHORD track's chord or "
                              "the scale's root chord. ARP+."),
    X_(TX_AR_LEN, "ARP STEPS LENGTH", "The arp's own sequence, 1 to 16 steps: each arp note takes the next step's offset, "
                                      "ratchet, accent and gate; a rest leaves a gap and the note waits. OFF: none. ARP+, "
                                      "ARP SEQ with OCT- held."),
    X_(TX_AR_STEP, "ARP STEP", "Which of the arp's steps ARP SEQ edits."),
    X_(TX_AR_NOTE, "ARP STEP NOTE", "The step's offset, -24 to +24 semitones, added to the arp's note; all the way left: "
                                    "REST. ARP SEQ."),
    X_(TX_AR_RATCH, "ARP STEP RATCHET", "Plays the step's note 1 to 4 times in equal parts of it. ARP SEQ."),
    X_(TX_AR_ACC, "ARP STEP ACCENT", "ON plays the step's note at full velocity. ARP SEQ."),
    X_(TX_AR_GATE, "ARP STEP GATE", "The step's note length: AUTO, the arp's GATE; 10 to 100 % of the step; TIE, held "
                                    "into the next note (a LEGATO synth slides). ARP SEQ, OCT- held."),
#endif
#if TESS_MIDI_FX
#if TESSERA_MIDI_ONLY   /* (Cosmati, the Daisy: one way out, no PORT) */
    X_(TX_RT_PORT, "PORT", "Where the track's MIDI goes with the USB HOST on and several devices on the hub: ALL, to every "
                           "device; DEV 1 to DEV 4, to that device only (ABOUT lists them by name). The computer, with the "
                           "FM-1 as a USB device, gets every track. FX > ROUTE."),
#endif
    X_(TX_RT_SPLO, "SPLIT LOW", "The lowest note (as played) of the SPLIT's range. FX > ROUTE."),
    X_(TX_RT_SPHI, "SPLIT HIGH", "The highest note (as played) of the SPLIT's range. FX > ROUTE."),
    X_(TX_RT_SPCH, "SPLIT CHANNEL", "The notes from LOW to HIGH go out on this channel instead of the track's, the rest on "
                                    "the track's: a bass on one synth and chords on another from one part. OFF: no split. "
                                    "FX > ROUTE."),
    X_(TX_RT_VLAT, "VELOCITY LAYER", "Notes played this hard or harder (1 to 127) go out on VEL CH instead: a second sound "
                                     "for the loud notes. Past 127, GEN: the generator's second part instead: TURING's "
                                     "changed notes, SERIES' half-speed line, MARKOV's leaps (under LOCK, with MORPH: the "
                                     "fresh notes), AWAKE's lifts, POLY's other rhythms, BOUNCE's other balls, FALL's bass "
                                     "leaves, ANSWER's echoes, CELLS' newborn cells, GROW's branches. Over the SPLIT. "
                                     "OFF: none. FX > ROUTE, OCT- held."),
    X_(TX_RT_VLCH, "VELOCITY LAYER CHANNEL", "The channel of the VELOCITY LAYER's notes. OFF: none. FX > ROUTE, OCT- held."),
    X_(TX_RT_PROG, "PROGRAM", "A Program Change (1 to 128) the track sends on its channel when the project loads and when "
                              "set, after its BANK: the sound or pattern the gear should play. OFF: none. FX > PROGRAM."),
    X_(TX_RT_BANKM, "BANK", "Bank Select (CC 0, 0 to 127) sent before the PROGRAM. OFF: none. FX > PROGRAM."),
    X_(TX_RT_BANKL, "SUB BANK", "Bank Select's fine part (CC 32, 0 to 127) sent before the PROGRAM. OFF: none. FX > "
                                "PROGRAM."),
    X_(TX_RT_PROGA, "PROGRAM A", "The Program Change the track sends when the FORM goes to an A section (with the BANK). "
                                 "OFF: none, or SECTION PC's. FX > PROGRAM, OCT- held."),
    X_(TX_RT_PROGB, "PROGRAM B", "The Program Change the track sends when the FORM goes to a B section. OFF: none, or "
                                 "SECTION PC's. FX > PROGRAM, OCT- held."),
    X_(TX_RT_PROGC, "PROGRAM C", "The Program Change the track sends when the FORM goes to a C section. OFF: none, or "
                                 "SECTION PC's. FX > PROGRAM, OCT- held."),
#endif
#if TESSERA_MIDI_ONLY
    X_(TX_CR_OUT, "CROW OUTPUT", "Which of crow's four outputs MIDI SETUP > CROW sets. crow (monome) on the USB host's hub takes "
                                 "lines of Lua over USB: the FM-1 plays its outputs and reads its inputs."),
    X_(TX_CR_MODE, "CROW MODE", "What the output plays. PITCH: the track's latest note, 1 V an octave (REF 0 V). GATE: "
                                "5 V while a note of the track sounds. TRIG: a short pulse at each of its notes. ENV: "
                                "the track's envelope, drawn by crow (crow 3 or later). LFO: its LFO. MOD: a mod's value. CLOCK: a pulse each "
                                "division from PLAY. RESET: a pulse at PLAY and as its FROM. OFF: nothing (all OFF: nothing goes to "
                                "crow). The first one set stops crow's own script. MIDI SETUP > CROW."),
    X_(TX_CR_SRC, "CROW FROM", "PITCH to LFO: the track (T1 to T8). MOD: the mod (MOD 1 to 32). CLOCK: the division, "
                               "1/4 to 1/32, each clock pulse (PPQN), 1/2, a BAR, or the triplets 1/4T to 1/16T, all "
                               "kept to the bar lines. RESET: when it fires besides PLAY. PLAY: only then. SECT: a new "
                               "FORM section. PHRASE: every phrase line. ENTRY: ENTRIES takes a track out or brings one "
                               "in. LOOP T1 to T8: the track's STEP pattern starts again. MIDI SETUP > CROW."),
    X_(TX_CR_SLEW, "CROW SLEW", "PITCH: the glide from a note still held to the next; after a rest it jumps. LFO, MOD: the "
                                "smoothing (at least 9 ms). ENV: none. OFF: none. "
                                "MIDI SETUP > CROW."),
    X_(TX_CR_RANGE, "CROW RANGE", "ENV, LFO, MOD: the voltage they span. AUTO: 0 to 5 V, or -5 to 5 V for a two-way "
                                  "source (the LFO); 5V BI (-5 to 5 V), 0-10V, 0-5V. MIDI SETUP > CROW, OCT- held."),
    X_(TX_CR_TR, "CROW TRANSPOSE", "PITCH: semitones added to the notes, -24 to 24 (the track's TRANSPOSE too). MIDI "
                                   "SETUP > CROW, OCT- held."),
    X_(TX_CR_REF, "CROW REFERENCE", "The note PITCH outputs play at 0 V, every output's (C4 by default). MIDI SETUP > CROW, OCT- "
                                    "held."),
    X_(TX_CR_IN1, "CROW INPUT 1", "What crow's input 1 does. CV: its voltage, 50 times a second, as the mod source CROW "
                                  "1 (-5 to 5 V). GATE: 1 while it is above 1 V (into a track's CLOCK mod, each gate steps "
                                  "the track). CLOCK: each rising edge a MIDI clock pulse from crow (MENU's clock in "
                                  "follows it at its PPQN: 4 for sixteenths). NOTE T1 to T8: its voltage as notes on the "
                                  "track, 1 V an octave (crow's REF NOTE at 0 V), as a MIDI keyboard plays it (its "
                                  "QUANT, its chord): with the other input on GATE, the note at each gate, held while "
                                  "the gate is high; else each new note, until the next. OFF: none. MIDI SETUP > CROW IN."),
    X_(TX_CR_IN2, "CROW INPUT 2", "As INPUT 1, for crow's input 2 (the mod source CROW 2). MIDI SETUP > CROW IN."),
    X_(TX_DX_IN, "EXTRA PAD IN", "On a drum or ATLAS track, an extra pad X1 to X4 (SEQ > LANE, white keys 1 to 4): the "
                                 "note in the steps it catches, beside the 8 lanes (a crash, another pad recorded from "
                                 "MIDI IN). It goes out as NOTE (AUTO: the same) on CH. OFF: none."),
#endif
#if TESS_MIDI_FX
#if TESSERA_MIDI_ONLY
    X_(TX_SC_A, "SCENE A", "The scene at XFADE's left end, 1 to 8: every track's four HOME knob values (a CC's value or "
                           "GATE). With XFADE all the way left, turning a HOME knob stores it in A. GLO > SCENES."),
    X_(TX_SC_B, "SCENE B", "The scene at XFADE's right end, 1 to 8; with XFADE all the way right, turning a HOME knob "
                           "stores it in B. GLO > SCENES."),
    X_(TX_SC_X, "XFADE", "Crossfades every track's HOME knobs from scene A (0) to scene B (127), sending each CC as it "
                         "moves, as a crossfader between two mixes. GLO > SCENES."),
#else
    X_(TX_SC_A, "SCENE A", "The scene at XFADE's left end, 1 to 8: every track's LEVEL, PAN and SEND 1 to 3, and the "
                           "four MACROs. With XFADE all the way left, what you set there goes into A. SCENES."),
    X_(TX_SC_B, "SCENE B", "The scene at XFADE's right end, 1 to 8; with XFADE all the way right, what you set there "
                           "goes into B. SCENES."),
    X_(TX_SC_X, "XFADE", "Crossfades every track's LEVEL, PAN and sends and the four MACROs from scene A (0) to scene "
                         "B (127), as a crossfader between two mixes; a mod source too. SCENES."),
#endif
    X_(TX_MD_ACC, "ACCENT CC", "A CC that tells the track's accents apart: 127 just before an accented step's note, 0 "
                               "before the others (sent when it changes), for an accent input through a MIDI-to-CV "
                               "module. OFF: none. FX > MODULAR."),
    X_(TX_MD_SLIDE, "SLIDE CC", "A CC that tells the track's slides apart: 127 just before a sliding step's note, 0 "
                                "before the others, for a slide or glide input through a MIDI-to-CV module. OFF: none. "
                                "FX > MODULAR."),
#if TESSERA_MIDI_ONLY   /* (Cosmati, the Daisy: no FINE, its bend TM's) */
    X_(TX_MD_FINE, "FINE TUNE", "Tunes the track's notes -50 to +50 cents, as a pitch bend sent before them (EDIT > "
                                "VOICE's BEND sets the synth's bend range), to tune an oscillator by ear. FX > MODULAR."),
#endif
    X_(TX_MD_GATE, "GATE MODE", "How long the track's notes stay on. PLAY: as the steps and keys play them. TRIG: "
                                "10 ms each, for an envelope or drum module that wants a trigger. HELD: until the "
                                "track's next note, a gate always open between notes (LEGATO or UNISON: the next note "
                                "first, so the gear glides). FX > MODULAR."),
#endif
#if TESS_MIDI_FX && TESS_LFORM
    XP_(TX_SC_FOLLOW, "SCENES FOLLOW", "Moves XFADE by itself while the piece plays. ARC: with the ENERGY tide (with a "
                                       "PIECE LENGTH, its shape), sparse at scene A, full at B. FORM: with the CHAIN's "
                                       "section, A at scene A, B at scene B, C halfway, on the section's line; 1 to 8 BAR: "
                                       "the same, gliding there over that many bars. OFF: XFADE as you set it. GLO > "
                                       "SCENES, KNOB 4."),
#endif
#if TESSERA_MIDI_ONLY
    XP_(TX_ET_FCC, "ENTRIES FADE CC", "How a track's ENTRIES FADE reaches the gear. OFF: by the notes' velocity. CC 7: "
                                      "its MIXER LEVEL sent lower and higher as it fades (a held pad or drone fades too). "
                                      "CC 11: an expression CC from 0 to 127, LEVEL left alone. CUTOFF: the filter "
                                      "opens as a track comes in and closes as it goes (the track's DEVICE's CUTOFF, else "
                                      "CC 74), up to its HOME knob's value on that CC. GLO > ENTRIES, OCT+ held."),
#endif
#if TESS_FLOURISH                                    /* (an 8-track build's, as TESSERA_TRACKS > 4) */
    XP_(TX_ET_THROW, "ENTRIES THROW", "ON: when ENTRIES cuts a track out on a phrase line (STYLE CUT, a grid OUT, or a "
                                      "drum part going out in the next section), the track's last step before the line "
                                      "is thrown into the echo, so its ghost rings on after it stops. OFF: a plain cut. "
                                      "GLO > ENTRIES, OCT+ held."),
    XP_(TX_MV_AMOUNT, "MOVES", "How many bars DRAW (KNOB 4) takes out of each section's phrase: 0 none, 100 the STYLE's "
                               "most. Half as many in section A, the home. Bass and drums are never all out at once; "
                               "an ANCHOR is never cut. GLO > MOVES, KNOB 2."),
    XP_(TX_MV_STYLE, "MOVES STYLE", "The rules DRAW follows, by each track's ROLE. DUB: the bass out the bar before the "
                                    "return, drum fake-outs, the skank out for runs with the leads only in its gaps. "
                                    "TECHNO: the bass out at the start, the kick out before the drop. HOUSE: kick and "
                                    "bass out together. HIP-HOP: the beat and bass drop together at the end. DNB: drums "
                                    "out at the start, the bass drop at the end. GLO > MOVES, KNOB 3."),
#endif
#if TESS_CH_RHY   /* (gen.h) */
    X_(TX_CH_START, "CHORD START", "How many chords into its progression the loop begins, 0 to 7 (past its last: round "
                                   "again): POP from 2 plays vi IV I V, the anthem order. EVOLVE turns it on. Older "
                                   "firmware plays it too. GEN sheet."),
    X_(TX_CH_RHY, "CHORD RHYTHM", "The chords' lengths, in halves of BARS: EVEN each BARS long; 2-1-1 one long, two "
                                  "short; 1-1-2 two short, one long; 3-1 long, short; each pattern two BARS long, so the "
                                  "bars stay in step. PUSH: each change a beat early. Older firmware plays EVEN. GEN sheet."),
#endif
#if TESSERA_MIDI_ONLY                                  /* (ids in order: pid_find's binary search) */
    X_(TX_TPL, "DEVICE TEMPLATE", "The gear the track plays, from the device templates the web editor sends (up to 8, "
                                  "from its library or an OXI or CSV file): its drum pads' notes and channels go into the "
                                  "drum lanes (a pad left 0 keeps the lane's), its controls' names show on the MODS CC "
                                  "map (OCT- + KNOB 3 steps through them). The project keeps the name. NONE: none. FX > "
                                  "PROGRAM."),
    X_(TX_II, "CROW II TO", "Where the track's notes go over crow's ii bus: Just Friends or W/ on it (crow powers the "
                            "bus). JF: Just Friends' synth mode, a free voice of six for each note (the oldest stolen); "
                            "JF 1 to JF 6: that voice alone. W/: W/ synth's four voices; W/ 1 to W/ 4: that voice. "
                            "Velocity sets the level (127: 5 V); pitch 1 V an octave, C3 at 0 V, with the track's "
                            "TRANSPOSE. The first track set turns JF's synth mode on (its six voices ring once), the "
                            "last one off. JF UNI, W/ UNI: every voice plays each note (one big voice, the last note "
                            "wins). JF KIT: JF as six drums, synth mode off: a drum track's lanes 1 to 6 (else C3 to "
                            "F3, again each six semitones) trigger IDENTITY to 6N at the velocity, their pitch JF's "
                            "own; while a track is on JF KIT the other JF tracks send nothing. OFF: none. MIDI SETUP > "
                            "CROW II."),
    X_(TX_II_NOTES, "CROW II NOTES", "How the ii notes end, every track's. HELD: a note holds until its note-off, then "
                                     "lets go (JF's switch on SUSTAIN; W/ gated). PLUCK: no note-offs (JF on "
                                     "TRANSIENT; W/ in its attack-release mode, set from here). STOP and MIDI PANIC "
                                     "let every voice go. MIDI SETUP > CROW II."),
#endif
#undef FC_KEY_TEXT
#undef QD_MOVE_TEXT
#undef QD_EVERY_TEXT
};
#undef T_
#undef G_
#undef X_
#undef XP_

#if MELODEE_HELP_PACKED && MELODEE_ACCESS        /* (the accessible device build: no help cards, no texts in flash) */
#elif MELODEE_HELP_PACKED
#include "pid_help_unpack.h"
_Static_assert(NELEM(PIDS) == PID_HELP_N, "build/gen/pid_help.h is another pid.c's (tools/gen_help.py)");
/* packed text i expanded: PIDS entry i's, from PID_HELP_N on the help card's page texts (ui_help.c HELP_PAGE) */
static const char *pid_help_at(uint32_t i)
{
    static char text[PID_HELP_MAX + 1] __attribute__((section(".pool")));
    static uint32_t last = 0xFFFFFFFFu;
    if (i != last) {
        pid_help_unpack(i, text);
        last = i;
    }
    return text;
}
const char *pid_help(const pid_entry_t *e) { return pid_help_at((uint32_t)(e - PIDS)); }
#else
const char *pid_help(const pid_entry_t *e) { return e->help; }
#endif

uint32_t pid_count(void) { return NELEM(PIDS); }
const pid_entry_t *pid_at(uint32_t i) { return i < NELEM(PIDS) ? &PIDS[i] : 0; }

const pid_entry_t *pid_find(uint32_t pid)
{
    uint32_t lo = 0, hi = NELEM(PIDS);
    while (lo < hi) {                               /* (PIDS is in id order) */
        uint32_t mid = (lo + hi) / 2u;
        if (PIDS[mid].pid == pid) return &PIDS[mid];
        if (PIDS[mid].pid < pid) lo = mid + 1u;
        else hi = mid;
    }
    return 0;
}

#if TESS_ARP_X
/* ARP SEQ, OCT- held, KNOB 3: the arp's INTERVAL (tessera.ar_iv), a page cell, no parameter of its own (params.c
 * PG_ARIV): OCT, or 1..11 semitones each of OCT's repeats climbs (Elta Solar's VARIATION; arp_tm.c arp_list) */
static const char *const TX_N_ARIV[] = {"OCT", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11"};
static __attribute__((noinline)) const param_desc_t *ariv_cell_desc(uint32_t slot, int16_t **valp)
{
    static const param_desc_t IV = PE("IVL", TX_N_ARIV, 0);
    tmx_cell[slot & 3u] = (int16_t)(tessera.ar_iv[song.sel % TESSERA_TRACKS] % 12u);
    *valp = &tmx_cell[slot & 3u];
    return &IV;
}
#endif
#if TESS_MIDI_FX
_Static_assert(TXID_CH_RR == TX_CH_RR && TXID_CH_RRN == TX_CH_RRN, "FX > CHANNELS: its ids (params.c)");
_Static_assert(TXID_SC_A == TX_SC_A && TXID_SC_B == TX_SC_B && TXID_SC_X == TX_SC_X, "SCENES: their ids (params.c)");
#if TESS_LFORM
_Static_assert(TXID_SC_F == TX_SC_FOLLOW && NELEM(TX_N_SCFOL) == SCF_N && NELEM(TX_N_ETFCC) == FCC_N, "SCENES FOLLOW (params.c)");
#endif
_Static_assert(TXID_RT_PORT == TX_RT_PORT && TXID_RT_SPCH == TX_RT_SPCH && TXID_RT_PROG == TX_RT_PROG &&
               TXID_RT_BANKL == TX_RT_BANKL && TXID_RT_SPLO == TX_RT_SPLO && TXID_RT_SPHI == TX_RT_SPHI &&
               TXID_RT_BANKM == TX_RT_BANKM, "ROUTE, PROGRAM: their ids (params.c)");
_Static_assert(TXID_MD_ACC == TX_MD_ACC && TXID_MD_SLIDE == TX_MD_SLIDE && TXID_MD_FINE == TX_MD_FINE &&
               TXID_MD_GATE == TX_MD_GATE, "MODULAR: its ids (params.c)");
#if TESSERA_MIDI_ONLY
_Static_assert(TXID_TPL == TX_TPL && TX_TPL == 0xFD, "PROGRAM's DEVICE: its id (params.c); ids are stored: never renumbered");
#endif
#endif
#if TESS_ARP_X
_Static_assert(TXID_AR_OCTM == TX_AR_OCTM && TXID_AR_LEN == TX_AR_LEN && TXID_AR_STEP == TX_AR_STEP &&
               TXID_AR_ACC == TX_AR_ACC, "ARP+, ARP SEQ: their ids (params.c)");
#endif
#if TESSERA_MIDI_ONLY
_Static_assert(TXID_CH_BASSCH == TX_CH_BASSCH && TXID_MIDI_CH == TX_MIDI_CH, "FX > CHANNELS: its ids (params.c)");
_Static_assert(TXID_DL_NOTE == TX_DL_NOTE && TXID_DL_DIV == TX_DL_DIV && TXID_DL_EUCL == TX_DL_EUCL &&
               TXID_DL_RATCH == TX_DL_RATCH, "SEQ > LANE, LANE+: their ids (params.c)");
static int dl_layer_on(void), ar_layer_on(void), rt_layer_on(void);   /* (ui_graph.c) */
static int dx_on(void) { return song.sel < TESSERA_TRACKS && tessera.dl_sel[song.sel] >= TESS_DL_N; }   /* (LANE on X1..X4) */
_Static_assert(TXID_CR_OUT == TX_CR_OUT && TXID_CR_MODE == TX_CR_MODE && TXID_CR_SRC == TX_CR_SRC &&
               TXID_CR_SLEW == TX_CR_SLEW && TXID_CR_IN1 == TX_CR_IN1 && TXID_CR_IN2 == TX_CR_IN2 && TXID_II == TX_II &&
               NELEM(TX_N_II) == II_N, "CROW, CROW IN, CROW II: their ids (params.c)");
static const param_desc_t *crow_set_desc(int16_t *pos);   /* (crow.c: CROW's SET) */
static void crow_set_end(void);
static __attribute__((noinline)) uint32_t page_tx(const page_t *pg, uint32_t slot)   /* (params.c page_desc; noinline:
                                                         * called from every drawing and knob path, flash) */
{
    if (pg->scope == SC_TMTX && pg->id[0] == TX_CR_OUT && !rt_layer_on()) crow_set_end();   /* (CROW drawn without
                                                         * OCT-: SET's choice kept, the knob back at --) */
    if (pg->scope == SC_TMTX && pg->id[0] == TX_II)    /* (CROW II: TO, NOTES; 0xFF cannot be a page's id) */
        return (slot & 3u) > 1u ? PG_NOTX : TX_II + (slot & 1u);
    if (pg->scope == SC_TMTX && (pg->id[0] == TX_DL_NOTE || pg->id[0] == TX_DL_EUCL) && dx_on())   /* (an extra pad:
                                                         * LANE NOTE CH IN, LANE+ nothing) */
        return pg->id[0] == TX_DL_NOTE && (slot & 3u) < 3u ? ((slot & 3u) == 2u ? TX_DX_IN : pg->id[slot & 3u]) : PG_NOTX;
    if (pg->scope == SC_TMTX && pg->id[0] == TX_AR_STEP && ar_layer_on())   /* (ARP SEQ, OCT- held: LEN, GATE,
                                                         * INTERVAL) */
        return (slot & 3u) > 2u ? PG_NOTX : (slot & 3u) == 2u ? PG_ARIV : (slot & 1u) ? TX_AR_GATE : TX_AR_LEN;
    if (pg->graph == GR_ARP && (slot & 3u) == 1u && song.sel < TESSERA_TRACKS && tessera.ar[song.sel].fast)
        return TX_AR_FAST;                              /* (ARP's RATE past 1/32: FAST, ui_input.c edit_param) */
    if (pg->scope == SC_TMTX && pg->id[0] == TX_DL_EUCL && dl_layer_on())   /* (LANE+, OCT- held: COND, NUDGE) */
        return (slot & 3u) > 1u ? PG_NOTX : (slot & 1u) ? TX_DL_NUDGE : TX_DL_COND;
    if (pg->scope == SC_TMTX && rt_layer_on()) {        /* (ROUTE, OCT- held: VEL AT, VEL CH; PROGRAM: A, B, C; CROW:
                                                         * SET, RANGE, TRANSPOSE, REF) */
        if (pg->id[0] == TX_CR_OUT) return (slot & 3u) ? TX_CR_RANGE + (slot & 3u) - 1u : PG_CRSET;
        if (pg->id[0] == TX_RT_PORT) return (slot & 3u) > 1u ? PG_NOTX : (slot & 1u) ? TX_RT_VLCH : TX_RT_VLAT;
        return (slot & 3u) > 2u ? PG_NOTX : TX_RT_PROGA + (slot & 3u);
    }
    if (pg->scope == SC_TMTX && pg->id[0] == TX_PC_STEPS && (slot & 3u) > 1u)   /* (PC SEQ: STEP, its PROG) */
        return (slot & 1u) ? PG_PCPROG : PG_PCSTEP;
    if (pg->graph == GR_CHORD && (slot & 3u) >= 2u) return (slot & 1u) ? TX_CH_BASS : TX_CH_SPREAD;   /* (SCL > CHORD) */
    if (pg->scope == SC_TMTX && pg->id[slot & 3u] != 0xFFu) return pg->id[slot & 3u];   /* (FX > CHANNELS) */
    return PG_NOTX;
}
/* PC SEQ's STEP (tessera.pcs_sel) and the step's PROG: page cells, no parameter of their own (ui_input.c pcs_cell_set) */
static __attribute__((noinline)) const param_desc_t *pcs_cell_desc(uint32_t x, uint32_t slot, int16_t **valp)
{
    static const param_desc_t STEP = PD("STEP", F_INT, 1, TESS_PCS_N, 1), PROG = PD("PROG", F_PCPROG, 0, 128, 0);
    uint32_t tr = song.sel % TESSERA_TRACKS, s = tessera.pcs_sel[tr] % TESS_PCS_N;
    tmx_cell[slot & 3u] = (int16_t)(x == PG_PCSTEP ? s + 1u : tessera.pcs[tr].prog[s]);
    *valp = &tmx_cell[slot & 3u];
    return x == PG_PCSTEP ? &STEP : &PROG;
}
static __attribute__((noinline)) void pcs_cell_set(uint32_t x, int32_t v)
{
    uint32_t tr = song.sel % TESSERA_TRACKS;
    if (x == PG_ARIV) { tessera.ar_iv[tr] = (uint8_t)clamp(v, 0, 11); return; }   /* (the arp's INTERVAL) */
    if (x == PG_PCSTEP) tessera.pcs_sel[tr] = (uint8_t)(clamp(v, 1, TESS_PCS_N) - 1);
    else tessera.pcs[tr].prog[tessera.pcs_sel[tr] % TESS_PCS_N] = (uint8_t)clamp(v, 0, 128);
}
static __attribute__((noinline)) const param_desc_t *page_tx_desc(uint32_t x, uint32_t slot, int16_t **valp)
{
    if (x == PG_ARIV) return ariv_cell_desc(slot, valp);   /* (the arp's INTERVAL) */
    if (x == PG_CRSET) { *valp = &tmx_cell[slot & 3u]; return crow_set_desc(*valp); }   /* (ui_input.c edit_param) */
    if (x == PG_PCSTEP || x == PG_PCPROG) return pcs_cell_desc(x, slot, valp);   /* (PC SEQ's STEP and its PROG) */
    tmx_cell[slot & 3u] = (int16_t)tessera_param_get(song.sel % TESSERA_TRACKS, x);
    *valp = &tmx_cell[slot & 3u];
    return &TX_DESC[x];
}
#elif TESS_MIDI_FX
_Static_assert(TXID_RT_VLAT == TX_RT_VLAT && TXID_RT_VLCH == TX_RT_VLCH && TXID_RT_PROGA == TX_RT_PROGA,
               "Cosmati's VEL LAYER, PROG ABC: their ids (params.c)");
#if TESS_DLANES
_Static_assert(TXID_DL_LEN == TX_DL_LEN && TXID_DL_CHANCE == TX_DL_CHANCE && TXID_DL_COND == TX_DL_COND,
               "Cosmati's LANE, LANE+: their ids (params.c)");
#endif
#if TESS_ARP_X
static int ar_layer_on(void);                           /* (ui_graph.c) */
#endif
static uint32_t page_tx(const page_t *pg, uint32_t slot)   /* (params.c page_desc: an EXT track's routing pages; ARP+,
                                                         * ARP SEQ, ARP's FAST as Tessera MIDI's) */
{
#if TESS_ARP_X
    if (pg->scope == SC_TMTX && pg->id[0] == TX_AR_STEP && ar_layer_on())   /* (ARP SEQ, OCT- held: LEN, GATE,
                                                         * INTERVAL) */
        return (slot & 3u) > 2u ? 0xFFu : (slot & 3u) == 2u ? PG_ARIV : (slot & 1u) ? TX_AR_GATE : TX_AR_LEN;
    if (pg->graph == GR_ARP && (slot & 3u) == 1u && song.sel < TESSERA_TRACKS && tessera.ar[song.sel].fast)
        return TX_AR_FAST;                              /* (ARP's RATE past 1/32: FAST, ui_input.c edit_param) */
#endif
    return pg->scope == SC_TMTX ? pg->id[slot & 3u] : 0xFFu;
}
static const param_desc_t *page_tx_desc(uint32_t x, uint32_t slot, int16_t **valp)
{
#if TESS_ARP_X
    if (x == PG_ARIV) return ariv_cell_desc(slot, valp);   /* (the arp's INTERVAL) */
#endif
    tmx_cell[slot & 3u] = (int16_t)tessera_param_get(song.sel % TESSERA_TRACKS, x);
    *valp = &tmx_cell[slot & 3u];
    return &TX_DESC[x];
}
#endif

const param_desc_t *pid_desc(uint32_t pid, uint32_t tr)
{
    if (!pid_find(pid)) return 0;
    if (pid >= PID_TESS(0)) return &TX_DESC[pid - PID_TESS(0)];
    if (pid >= PID_GLOBAL(0)) return global_desc(pid - PID_GLOBAL(0));
    return track_desc(&trk[tr % NTRK], pid);
}

int32_t pid_get(uint32_t pid, uint32_t tr)
{
    if (!pid_find(pid)) return 0;
    if (pid >= PID_TESS(0)) return tessera_param_get(tr, pid - PID_TESS(0));
    if (pid == PID_GLOBAL(G_A4)) return tuning_a4;          /* (the device's own: settings_persist.c) */
    if (pid == PID_GLOBAL(G_BOOT)) return settings_boot_last ? (int32_t)BOOT_LAST : settings_boot;
    if (pid == PID_GLOBAL(G_DRUMCH)) return settings_drumch;
    if (pid >= PID_GLOBAL(0)) return song.g[pid - PID_GLOBAL(0)];
    return trk[tr % NTRK].p[pid];
}

/* the stored value, as a project load sets it: clamped (an enum's blank alias: its original). Not done here, as the
 * UI does after a knob: P_SCALE / P_QUANT / P_MPCDEG shared to the other tracks (ui.c scale_share), a motion
 * capture. The device's settings (A4, BOOT, DRUM channel) are not set here: they have their own setters and save */
int pid_set(uint32_t pid, uint32_t tr, int32_t v)
{
    const pid_entry_t *e = pid_find(pid);
    const param_desc_t *d;
    if (!e || (e->flags & (PID_F_ACTION | PID_F_DEVICE))) return 0;
    if (pid >= PID_TESS(0)) {
        tessera_param_set(tr, pid - PID_TESS(0), v);
        return 1;
    }
    d = pid_desc(pid, tr);
    if (!d || d->max <= d->min) return 0;
    v = enum_orig(d, clamp(v, d->min, d->max));
    if (pid >= PID_GLOBAL(0)) song.g[pid - PID_GLOBAL(0)] = (int16_t)v;
    else trk[tr % NTRK].p[pid] = (int16_t)v;
    return 1;
}
