/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Parameter descriptors, formatting and the page table. */
static const char *const N_LSYNC[] = {"OFF", "4BAR", "2BAR", "1/1", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32",
                                      "8BAR", "16BAR", "32BAR", "64BAR"};   /* (saved by value: the slow ones appended,
                                                                              * 2026-11-17; older firmware clamps them to 1/32) */
static const uint8_t LSYNC_DIV[11] = {0, 9, 8, 7, 6, 0, 1, 4, 2, 5, 3};   /* (8BAR on: 4BAR's, doubled; voice.c lsync_cycle) */
static const uint8_t N_LSYNC_ORDER[15] = {0, 14, 13, 12, 11, 1, 2, 3, 4, 5, 7, 6, 9, 8, 10};   /* OFF, then slow to fast
                                                                                                * (8T before 1/8) */
static const char *const N_LWAVE[] = {"SIN", "TRI", "SAW", "SQR", "S&H",
#if TESS_LFO_SLOPE
                                      "SLOPE", "EXP", "LOG",   /* (LW_SLOPE ..: core.h, voice.c lfo_slope) */
#endif
};
#if TESS_ARP_X                                          /* (arp_tm.c: SHUF CONV DIV THUMB PINKY; older firmware: RND1) */
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD", "REPEAT", "DNUP", "RND1", "SHUF", "CONV", "DIVG",
                                      "THUMB", "PINKY"};
#else
static const char *const N_AMODE[] = {"OFF", "UP", "DN", "UPDN", "RND", "ORD", "REPEAT", "DNUP", "RND1"};
#endif
static const char *const N_DIV[] = {"1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR"};
/* N_DIV as the knobs and lists step through it: slowest to fastest, each triplet between its straight neighbours (the
 * stored values keep upstream's order, slow rates appended) */
static const uint8_t N_DIV_ORDER[10] = {9, 8, 7, 6, 0, 4, 1, 5, 2, 3};
static const char *const N_RECQ[] = {"OFF", "1/4", "1/8", "1/16", "1/32", "8T", "16T", "1/2", "1/1", "2BAR", "4BAR"};
static const uint8_t N_RECQ_ORDER[11] = {0, 10, 9, 8, 7, 1, 5, 2, 6, 3, 4};   /* OFF, then N_DIV_ORDER's (+1) */
static const char *const N_LTRIG[] = {"NOTE", "FREE",
#if TESS_LFO_SLOPE
                                      "ONCE",   /* (LT_ONCE: NOTE's start, one cycle, then held: voice.c) */
#endif
};
static const char *const N_LPOL[] = {"BI", "UNI"};
static const char *const N_FX[] = {"OFF", "PHASER", "WIDTH", "FORMANT", "TAPE", "SPIT", "ECHO", "ROOM", "REVERB", "CHORUS", "FILTER", "DRIVE",
#if MELODEE_ECHO_SYNC
                                    "SYNC ECHO",
#endif
#if TESS_SPRING
                                    "SPRING",
#endif
#if TESS_PECHO
                                    "PITCH ECHO", "REVERSE",
#endif
#if TESS_RCRUSH
                                    "RING", "CRUSH",
#endif
#if TESS_SPLASH
                                    "SPLASH",
#endif
};
#if TESS_PECHO
/* PITCH ECHO's CHARACTER (fx.c PE_RATIO): its 0..127 in 25 zones, -12 .. +12 semitones a repeat */
static const char *const N_PESEMI[] = {"-12", "-11", "-10", "-9", "-8", "-7", "-6", "-5", "-4", "-3", "-2", "-1", "0",
                                       "+1", "+2", "+3", "+4", "+5", "+6", "+7", "+8", "+9", "+10", "+11", "+12", 0};
#endif
/* SYNC ECHO's TIME (fx.c FX_SYNC_DIV): RATE's 0..127 in 14 zones, a knob's step a zone (ui_input.c zone_step) */
static const char *const N_ECHODIV[] = {"1/32", "16T", "1/16", "8T", "16D", "1/8", "4T", "8D", "1/4", "2T", "4D", "1/2",
                                        "2D", "1/1", 0};
static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_QUANT[] = {"OFF", "SNAP", "WHITE", "ALL", "MPC", "CHRD", "HARM"};   /* Q_OFF .. Q_HARM (seq.c kb_map, midi_map) */
/* chord keys (chord.c): OFF, the diatonic triad / seventh of the track's ROOT and SCALE on the key, fixed shapes */
static const char *const N_CHRD[] = {"OFF", "DIA3", "DIA7", "MAJ", "MIN", "DOM7", "MAJ7", "MIN7", "SUS4", "POW",
                                            "SUS2", "7SUS4", "ADD9", "MAJ6", "2NDS", "4THS", "5THS"
#if TESS_CHORD6
                                            , "9TH", "11TH", "13TH", "MIN9", "DIM", "AUG", "M7B5", "6/9", "USER"
#endif
                                            };   /* CH_OFF .. CH_5THS, 8 tracks: .. CH_PAL (chord.c; saved: append only) */
static const char *const N_VOIC[] = {"CLOSE", "OPEN", "INV1", "INV2", "+OCT"
#if TESS_CHORD6
                                     , "DROP2", "DROP3"
#endif
                                     };   /* VC_CLOSE .. VC_BASS, 8 tracks: .. VC_DROP3 (saved: append only) */
static const char *const N_VOICE[] = {"POLY", "MONO", "LEG", "UNI"};   /* V_POLY .. V_UNISON */
static const char *const N_GLMODE[] = {"RATE", "TIME"};
static const char *const N_PRIO[] = {"LAST", "LOW", "HIGH"};
static const char *const N_ALLOC[] = {"ROT", "REUSE"};
static const char *const N_ORDER[] = {"NOTE", "PLAY"};
#if TESS_HOSTED
static const char *const N_CLOCK[] = {"DAW", "USB", "TRS"};   /* (inside a DAW the clock is the DAW's: INT shown as DAW) */
#else
static const char *const N_CLOCK[] = {"INT", "USB", "TRS"};
#endif
static const char *const N_MIDI_INPUT[] = {"USB", "TRS"};
#if TESSERA_MIDI_ONLY
/* the USB host's ports as PORT, CLOCK TO, THRU FROM and DEVICES name them: the name of the device in the port while it
 * plays (up to 8 letters), else DEV n (usb_host.c uh_names, after a device comes, goes or moves) */
static char tm_dev_nm[4][9] = {"DEV 1", "DEV 2", "DEV 3", "DEV 4"};
#endif
static const char *const N_PPQN[] = {"24", "48", "4", "8", "12"};   /* G_PPQN: 0 = 24, the MIDI standard (midi_clock.c PPQN) */
#if CORE_TRACKS > 4   /* (8 tracks: a range reaches a track a channel, up to channel 16; seq.c midi_track) */
static const char *const N_ROUTE[] = {"CH1-8", "SEL", "CH5-12", "CH9-16", "CH13-16"};
#else
static const char *const N_ROUTE[] = {"CH1-4", "SEL", "CH5-8", "CH9-12", "CH13-16"}; /* Keep saved CH1-4/SEL ids; append ranges. */
#endif
static const char *const N_NOTE[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const N_DASH[] = {"--"};
static const char *const N_GO[] = {"--", "GO"};
#define BOOT_LAST_ON TESSERA_MIDI_ONLY                /* (BOOT LAST: Tessera MIDI's; the Synth build has no flash for it) */
static const char *const N_BOOT[] = {"OFF", "A", "B", "C", "D"
#if BOOT_LAST_ON
                                     , "LAST"           /* (settings_boot_last) */
#endif
                                     };
static const char *const N_DRUMCH[] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14",
                                       "15", "16"};
/* GLO > MIDI IN KNOB 2, DRUM: the MIDI channel that plays the first DRUM track within ROUT (none: normal
 * routing), 0 OFF, 1..16; 10 as General MIDI's. A device setting kept with the settings (ext.drumch), not the
 * project's: the column shows drumch_cell (seq.c midi_track) */
static uint8_t settings_drumch = 0;   /* MIDI IN > DRUM: OFF since 3.3.1 (a drum track follows ROUT); was 10 */
static int16_t drumch_cell;
#define PROJ_TMPL 5                                      /* SLOT 5: the template (project.c tmpl) */
/* SAVE > PROJECT KNOB 2, BOOT: the project power-on loads (OFF, A..D; OFF or an empty slot: the template, if one is
 * saved). A device setting kept with the settings (ext.boot), not the project's: the column shows boot_cell */
static uint8_t settings_boot;
/* BOOT LAST: settings_boot follows the slot last saved to or loaded (project.c boot_last_follow), so power-on loads it;
 * kept in favorites.factory[1] byte 2 (settings_persist.c BOOTLAST_TAG). Older firmware reads settings_boot, the slot */
#if BOOT_LAST_ON
static uint8_t settings_boot_last;
#else
#define settings_boot_last 0u
#endif
#define BOOT_LAST 5u                                    /* (BOOT's value for it) */
static int16_t settings_budget = VOICE_BUDGET_DEFAULT;
/* Device recording preferences: defaults preserve existing behavior. */
#include "recording_preferences.h"
static int16_t boot_cell;
/* modulation matrix (mod.c): sources, destinations (E1..E8 = P_E0..P_E7: shown with the engine's labels) */
static const char *const N_MSRC[] = {"OFF", "LFO", "ENV", "VEL", "KEY", "RAND", "MODW", "AT", "EXPR", "S&H", "SLEW"};
static const char *const N_MDST[] = {"OFF", "PITCH", "CUT", "SHP", "AMP", "PAN", "", "", "", "", "RATE",
                                     "VIB", "E1", "E2", "E3", "E4", "E5", "E6", "E7", "E8", "DEPTH"};
static const char *const N_ENGNAME[] = {"-", "-", "-", MELODEE_SID ? "SID" : "-", "-", MELODEE_LEGACY_EXTRAS ? "VOICE" : "-", TRIO_ON ? "TRIO" : "-", MELODEE_LEGACY_EXTRAS ? "WHEEL" : "-", "-", PHYS_ON ? "PHYS" : "-",
                                             "DRUM", MELODEE_LEGACY_EXTRAS ? "NOISE" : "-", "FM6", MELODEE_SLICE ? "SLICE" : "-", "-", MELODEE_PHASE ? "PHASE" : "-", "-", "-", "-",
                                             MELODEE_ORACLE ? "ORACLE" : "-", "-", MELODEE_PLAITS ? "MACRO" : "-"
#if MELODEE_EXT
                                             , "EXT"
#endif
                                             };   /* (15 CZ-1: retired
                                                                                   * 2026-10-22, PHASE there since 2026-11-21; 19 PROPHET, then ORACLE; 20 reserved, 21 MACRO:
                                                                                   * one name per engine ID, NENGINES) */
_Static_assert(NELEM(N_ENGNAME) == NENGINES, "N_ENGNAME: one name per engine ID");

#define PD(l, f, mn, mx, df) {l, f, mn, mx, df, 0, 0}
#define PE(l, n, df) {l, F_ENUM, 0, (int16_t)(sizeof(n) / sizeof(n[0]) - 1), df, n, 0}

/* FM6's pages (an FM6 track only): the selected track's patch (fm6_patch), its operator switches and the FM6 function
 * settings, in the DX7's ranges. The operator pages show operator fm6_opsel (the PRESETS knob picks it); the STORE
 * page saves the whole sound into user preset slot fm6_bslot (fm6_store.c). The values are not track parameters: page_desc gives a copy
 * (fm6_cell), fm6_page_put writes it back */
static const char *const N_FM6ALG[32] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15",
                                        "16", "17", "18", "19", "20", "21", "22", "23", "24", "25", "26", "27", "28",
                                        "29", "30", "31", "32"};
static const char *const N_FMCRV[] = {"-LIN", "-EXP", "+EXP", "+LIN"};
static const char *const N_FMMODE[] = {"RATIO", "FIXED"};
static const char *const N_FMLFW[] = {"TRI", "SAWDN", "SAWUP", "SQR", "SIN", "S&H"};
static const char *const N_FMPM[] = {"PEDAL", "ON"};   /* portamento: while CC 65 is down (Dexed), always */
static const char *const N_FMDEST[] = {"-", "P", "A", "PA", "E", "PE", "AE", "PAE"};   /* pitch, amp, EG bias */
static const char *const N_FMENG[] = {"MODRN", "MARK I", "OPL"};                  /* Dexed's engine resolutions */
static const char *const N_FMONOFF[] = {"OFF", "ON"};
static uint8_t fm6_opsel, fm6_bslot;                    /* OP1..OP6 = 0..5; user preset slot 0..63 (U01..U64) */
static int16_t fm6_cell[4];
static const param_desc_t FM6_OPD[FP_OP + 1] = {        /* an operator; FP_OP: its switch */
    [FP_R1] = PD("R1", F_INT, 0, 99, 99), [FP_R1 + 1] = PD("R2", F_INT, 0, 99, 99),
    [FP_R1 + 2] = PD("R3", F_INT, 0, 99, 99), [FP_R1 + 3] = PD("R4", F_INT, 0, 99, 99),
    [FP_L1] = PD("L1", F_INT, 0, 99, 99), [FP_L1 + 1] = PD("L2", F_INT, 0, 99, 99),
    [FP_L1 + 2] = PD("L3", F_INT, 0, 99, 99), [FP_L1 + 3] = PD("L4", F_INT, 0, 99, 0),
    [FP_BP] = PD("BRK", F_FMNOTE, 0, 99, 39), [FP_LD] = PD("LDEP", F_INT, 0, 99, 0),
    [FP_RD] = PD("RDEP", F_INT, 0, 99, 0), [FP_LC] = PE("LCRV", N_FMCRV, 0), [FP_RC] = PE("RCRV", N_FMCRV, 0),
    [FP_RS] = PD("RSCL", F_INT, 0, 7, 0), [FP_AMS] = PD("AMS", F_INT, 0, 3, 0), [FP_KVS] = PD("VEL", F_INT, 0, 7, 0),
    [FP_OL] = PD("OUT", F_INT, 0, 99, 99), [FP_MODE] = PE("MODE", N_FMMODE, 0),
    [FP_FC] = PD("CRS", F_FMFRQ, 0, 31, 1), [FP_FF] = PD("FINE", F_FMFRQ, 0, 99, 0),
    [FP_DET] = PD("DTN", F_OFS, 0, 14, 7), [FP_OP] = PE("ON", N_FMONOFF, 1),
};
static const param_desc_t FM6_GD[FP_NAME - FP_PR1] = {  /* the voice: FP_PR1 .. FP_TRNSP */
    PD("R1", F_INT, 0, 99, 99), PD("R2", F_INT, 0, 99, 99), PD("R3", F_INT, 0, 99, 99), PD("R4", F_INT, 0, 99, 99),
    PD("L1", F_INT, 0, 99, 50), PD("L2", F_INT, 0, 99, 50), PD("L3", F_INT, 0, 99, 50), PD("L4", F_INT, 0, 99, 50),
    PE("ALG", N_FM6ALG, 0), PD("FB", F_INT, 0, 7, 0), PE("SYNC", N_FMONOFF, 1),
    PD("SPEED", F_INT, 0, 99, 35), PD("DELAY", F_INT, 0, 99, 0), PD("PMD", F_INT, 0, 99, 0), PD("AMD", F_INT, 0, 99, 0),
    PE("KSYNC", N_FMONOFF, 1), PE("WAVE", N_FMLFW, 0), PD("PMS", F_INT, 0, 7, 3), {"TRNS", F_OFS, 0, 48, 24, 0, "st"},
};
static const param_desc_t FM6_FD[FM6_NFN] = {           /* the FM6 function settings: FN_PBUP .. FN_ENGINE */
    {"BEND+", F_INT, 0, 12, 3, 0, "st"}, {"BEND-", F_INT, 0, 12, 3, 0, "st"}, PD("STEP", F_INT, 0, 12, 0),
    PE("PORTA", N_FMPM, 0), PD("TIME", F_INT, 0, 127, 0), PE("GLISS", N_FMONOFF, 0),
    PD("WHEEL", F_INT, 0, 99, 99), PE("W.DST", N_FMDEST, 1), PD("FOOT", F_INT, 0, 99, 0), PE("F.DST", N_FMDEST, 0),
    PD("BRTH", F_INT, 0, 99, 0), PE("B.DST", N_FMDEST, 0), PD("AFTER", F_INT, 0, 99, 0), PE("A.DST", N_FMDEST, 0),
    PE("DXVEL", N_FMONOFF, 0), PE("ENGIN", N_FMENG, FM6_MARK1),
};
static const param_desc_t FM6_SD[4] = {                 /* the STORE page: the slot, then its actions (OCT+) */
    PD("SLOT", F_INT, 1, UP_SLOTS, 1), PD("STORE", F_INT, 0, 1, 0), PD("SEND", F_INT, 0, 1, 0), PD("INIT", F_INT, 0, 1, 0),
};

/* the frequency of operator fm6_opsel for its CRS and FINE columns: a ratio (CRS: its step 0.5, 1, 2 ..; FINE: the
 * whole ratio) or, FIXED, Hz (CRS: 1, 10, 100, 1000) */
static void fm6_freq_text(char *val, const char **unit, int coarse)
{
    const uint8_t *op = &fm6_patch[song.sel % NTRK][(5u - fm6_opsel % 6u) * FP_OP];
    int32_t c = op[FP_FC], f = coarse ? 0 : op[FP_FF];
    if (!op[FP_MODE]) {
        if (coarse && c)
            fmt_int(val, c);
        else
            fmt_fix(val, (c ? c * 100 : 50) * (100 + f) / 100, 2);
        *unit = "";
    } else {                                          /* Hz x 100 = 2^(log2(10) (COARSE % 4 + FINE / 100) + log2(100)) */
        uint32_t h = fm6_pow2(217706 * ((c & 3) * 100 + f) / 100 + 435412 - (16 << 16));
        if (h < 1000u)
            fmt_fix(val, (int32_t)h, 2);
        else if (h < 100000u)
            fmt_fix(val, (int32_t)(h / 10u), 1);
        else
            fmt_int(val, (int32_t)(h / 100u));
        *unit = "Hz";
    }
}

#if TESS_MIDI_FX
/* the MIDI FX' (core.h P_MECHO ..): Tessera MIDI's TP, Cosmati's and the Daisy's on an EXT track (mfx_ed) */
#define TD_MECHO {"ECHO", F_ENUM, 0, 8, 0, (const char *const []){"OFF", "1", "2", "3", "4", "5", "6", "7", "8"}, 0}
#define TD_METIME {"TIME", F_ENUM, 0, 19, 5, (const char *const []){"1/32", "16T", "1/16", "8T", "16D", "1/8", "8D", "1/4", \
                   "10ms", "20ms", "30ms", "40ms", "50ms", "75ms", "100ms", "150ms", "200ms", "300ms", "400ms", "500ms"}, 0}
                                                    /* (the ms free of the tempo: midi_out.c MFX_MS) */
#define TD_MEFADE {"FADE", F_INT, 0, 100, 30, 0, "%"}
#define TD_MEPIT PD("PITCH", F_SEMI, -12, 12, 0)
#define TD_MSTRUM PD("STRUM", F_TIME, 0, 84, 0)    /* (0 OFF, then GLIDE's curve: 1 ms .. ~440 ms) */
#define TD_MSDIR {"DIR", F_ENUM, 0, 2, 0, (const char *const []){"UP", "DOWN", "RAND"}, 0}
#define TD_MVEL PD("VEL", F_INT, 0, 127, 0)
#define TD_MHUMAN {"HUMAN", F_INT, 0, 100, 0, 0, "%"}
#define TD_MVMIN PD("LOW", F_INT, 1, 127, 1)
#define TD_MVCURVE {"CURVE", F_ENUM, 0, 2, 0, (const char *const []){"LIN", "SOFT", "HARD"}, 0}
#define TD_MVMAX PD("HIGH", F_INT, 1, 127, 127)
#define TD_MRLO PD("LOW", F_INT, 0, 127, 0)
#define TD_MRHI PD("HIGH", F_INT, 0, 127, 127)
#define TD_MDBL PD("DOUBLE", F_SEMI, -24, 24, 0)
#define TD_MDVEL {"VEL", F_INT, 1, 100, 100, 0, "%"}
#define TD_MSCURVE {"CURVE", F_INT, 27, 227, 127, 0, "%"}
#endif
static const param_desc_t TP[P_COUNT] = {
    [P_FXTYPE] = PE("FX", N_FX, 0),
    [P_FXMIX] = PD("MIX", F_PCT, 0, 127, 0),
    [P_FXRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_FXCHAR] = PD("CHAR", F_PCT, 0, 127, 64),
    [P_FX2TYPE] = PE("FX", N_FX, 0), [P_FX2MIX] = PD("MIX", F_PCT, 0, 127, 0),
    [P_FX2RATE] = PD("RATE", F_LFOHZ, 0, 127, 60), [P_FX2CHAR] = PD("CHAR", F_PCT, 0, 127, 64),
    [P_FX3TYPE] = PE("FX", N_FX, 0), [P_FX3MIX] = PD("MIX", F_PCT, 0, 127, 0),
    [P_FX3RATE] = PD("RATE", F_LFOHZ, 0, 127, 60), [P_FX3CHAR] = PD("CHAR", F_PCT, 0, 127, 64),
    [P_LN0] = PD("KICK", F_PCT, 0, 127, 127),
    [P_LN1] = PD("SNARE", F_PCT, 0, 127, 127),
    [P_LN2] = PD("CLAP", F_PCT, 0, 127, 127),
    [P_LN3] = PD("HATCL", F_PCT, 0, 127, 127),
    [P_LN4] = PD("HATOP", F_PCT, 0, 127, 127),
    [P_LN5] = PD("TOM", F_PCT, 0, 127, 127),
    [P_LN6] = PD("RIM", F_PCT, 0, 127, 127),
    [P_LN7] = PD("BELL", F_PCT, 0, 127, 127),
    [P_LEVEL] = PD("LVL", F_DB, 0, 127, 104),
    [P_ATK] = PD("ATK", F_TIME, 0, 127, 10),
    [P_DEC] = PD("DEC", F_TIME, 0, 127, 70),
    [P_SUS] = PD("SUS", F_PCT, 0, 127, 90),
    [P_REL] = PD("REL", F_TIME, 0, 127, 60),
#if TESSERA_MIDI_ONLY                                   /* (ENV CC, LFO CC: core.h P_ECC ..; voice.c tm_mod_tick) */
    [P_ECC] = PD("CC", F_INT, 1, 119, 74),
    [P_EDEPTH] = PD("DEPTH", F_BIPCT, -64, 63, 0),
    [P_EBASE] = PD("BASE", F_INT, 0, 127, 0),
#else
    [P_ED_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_ED_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_ED_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
#endif
    [P_RECQ] = PE("QNT", N_RECQ, 0),
    [P_LSYNC] = PE("SYNC", N_LSYNC, 0),
    [P_LTRIG] = PE("TRIG", N_LTRIG, 0),
    [P_LPOL] = PE("POL", N_LPOL, 0),
    [P_SPRD] = PD("SPRD", F_PCT, 0, 127, 0),
    [P_LRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [P_LWAVE] = PE("WAVE", N_LWAVE, 0),
    [P_LPHASE] = PD("PHS", F_INT, 0, 127, 0),
    [P_LFADE] = PD("FADE", F_TIME, 0, 127, 0),
#if TESSERA_MIDI_ONLY
    [P_LCC] = PD("CC", F_INT, 1, 119, 1),
    [P_LDEPTH] = PD("DEPTH", F_BIPCT, -64, 63, 0),
    [P_LBASE] = PD("BASE", F_INT, 0, 127, 64),
#else
    [P_LD_PIT] = PD("PIT", F_BIPCT, -64, 63, 0),
    [P_LD_FLT] = PD("FLT", F_BIPCT, -64, 63, 0),
    [P_LD_SHP] = PD("SHP", F_BIPCT, -64, 63, 0),
#endif
    [P_LD_AMP] = PD("AMP", F_PCT, 0, 127, 0),
    [P_AMODE] = PE("MODE", N_AMODE, 0),
    [P_ARATE] = PE("RATE", N_DIV, 2),
#if TESS_ARP_X
    [P_AOCT] = PD("OCT", F_INT, 1, 8, 1),                /* (older firmware: 4 at most) */
#else
    [P_AOCT] = PD("OCT", F_INT, 1, 4, 1),
#endif
    [P_AGATE] = PD("GATE", F_PCT, 1, 127, 64),
    [P_ASWING] = PD("SWG", F_PCT, 0, 100, 0),
    [P_APROB] = PD("PROB", F_PCT, 0, 127, 127),
    [P_AHOLD] = PE("HOLD", N_ONOFF, 0),
    [P_AORDER] = PE("ORD", N_ORDER, 0),
    [P_ROOT] = PD("ROOT", F_NOTE, 0, 11, 0),
    [P_SCALE] = PE("SCL", N_SCALE, 0),
    [P_QUANT] = PE("QNT", N_QUANT, 0),
    [P_TRANS] = PD("TRN", F_SEMI, -24, 24, 0),
    [P_SLEN] = PD("LEN", F_STEPS, 1, NSTEP, 16),
    [P_SDIV] = PE("DIV", N_DIV, 2),
    [P_SSWING] = PD("SWG", F_PCT, 0, 100, 0),
    [P_SGATE] = PD("GATE", F_PCT, 1, 127, 64),
#if TESSERA_MIDI_ONLY                                   /* (MIDI FX: core.h P_MECHO ..; midi_out.c) */
    [P_MECHO] = TD_MECHO, [P_METIME] = TD_METIME, [P_MEFADE] = TD_MEFADE, [P_MEPIT] = TD_MEPIT,
#else
    [P_RESERVED33] = PD("", F_INT, 0, 127, 0),
    [P_RESERVED34] = PD("", F_INT, 0, 127, 0),
    [P_RESERVED35] = PD("", F_INT, 0, 127, 0),
    [P_RESERVED36] = PD("", F_INT, 0, 127, 0),
#endif
    [P_VOICE] = PE("VCE", N_VOICE, 0),
    [P_GLIDE] = PD("GLD", F_TIME, 0, 127, 0),
    [P_GLMODE] = PE("GLMOD", N_GLMODE, 0),
    [P_PRIO] = PE("PRIO", N_PRIO, 0),
    [P_ALLOC] = PE("ALLOC", N_ALLOC, 0),
    [P_DETUNE] = PD("DTUNE", F_INT, 0, 127, 40),
    [P_PAN] = PD("PAN", F_BIPCT, -64, 63, 0),
    [P_MUTE] = PE("MUTE", N_ONOFF, 0),
#if TESSERA_MIDI_ONLY
    [P_MSTRUM] = TD_MSTRUM, [P_MSDIR] = TD_MSDIR, [P_MVEL] = TD_MVEL, [P_MHUMAN] = TD_MHUMAN,
#else
    [P_RESERVED45] = PD("", F_INT, 0, 127, 0),
    [P_RESERVED46] = PD("", F_INT, 0, 127, 0),
    [P_RESERVED47] = PD("", F_INT, 0, 127, 0),
    [P_RESERVED48] = PD("", F_INT, 0, 127, 0),
#endif
#define MSLOT(k) [P_M##k##SRC] = PE("SRC" #k, N_MSRC, 0), [P_M##k##DST] = PE("DST" #k, N_MDST, 0), \
                 [P_M##k##AMT] = PD("AMT" #k, F_BIPCT, -64, 63, 0)
    MSLOT(1), MSLOT(2), MSLOT(3), MSLOT(4),
#undef MSLOT
/* the OP ENV / OP LEVEL values of DIGITAL (ids 61..80, retired): inert, on no page and in no editor layout. Their labels
 * stay: the editor's library files key parameters by label ("ATK#2" ..), so an old file's values still find them */
#define FMOP(k) [P_FM##k##_ATK] = PD("ATK", F_TIME, 0, 127, 0), \
                [P_FM##k##_DEC] = PD("DEC", F_TIME, 0, 127, 0), \
                [P_FM##k##_SUS] = PD("SUS", F_PCT, 0, 127, 127), \
                [P_FM##k##_REL] = PD("REL", F_TIME, 0, 127, 0), \
                [P_FM##k##_LEVEL] = PD("LVL", F_PCT, 0, 127, 127)
#if TESSERA_MIDI_ONLY                                   /* (VELOCITY, PITCH, SMOOTH: core.h P_MVMIN ..; BEND RANGE: P_MBEND) */
    [P_MVMIN] = TD_MVMIN, [P_MVCURVE] = TD_MVCURVE,
    [P_HV1] = PD("VALUE 1", F_INT, 0, 127, 127),   /* (HOME KNOBS: core.h P_HK1 ..; shown by tmk_desc) */
    [P_MRLO] = TD_MRLO,                             /* (a note's name: param_format) */
    [P_MVMAX] = TD_MVMAX, [P_MDBL] = TD_MDBL,
    [P_MSMOOTH] = PD("SMOOTH", F_TIME, 0, 100, 0),  /* (0 OFF) */
    [P_MRHI] = TD_MRHI,
    [P_HK1] = PD("KNOB 1", F_INT, 0, 127, 0),
    [P_MDVEL] = TD_MDVEL,
    [P_MBEND] = PD("BEND", F_INT, -1, 22, 0),        /* (reads 1..24 st: param_format) */
    [P_HK2] = PD("KNOB 2", F_INT, 0, 127, 0),
    [P_HV2] = PD("VALUE 2", F_INT, 0, 127, 127),
    [P_HK3] = PD("KNOB 3", F_INT, 0, 127, 0),
    [P_HV3] = PD("VALUE 3", F_INT, 0, 127, 127),
    [P_HK4] = PD("KNOB 4", F_INT, 0, 127, 0),
    [P_HV4] = PD("VALUE 4", F_INT, 0, 127, 127),
    [P_MNUDGE] = {"NUDGE", F_INT, -20, 20, 0, 0, "ms"},   /* (TIMING: core.h P_MNUDGE, P_MCLKN) */
    [P_MCLKN] = {"CLOCK", F_ENUM, 0, TMC_N - 1, 0, (const char *const []){"OFF", "1/4", "1/8", "1/16", "1/32", "PPQN"}, 0},
    [P_MSCURVE] = TD_MSCURVE,                       /* (STRUM CURVE: 127 even, param_format) */
#else
    FMOP(1), FMOP(2), FMOP(3), FMOP(4),
#endif
#undef FMOP
    [P_FXSEND] = PD("SEND", F_PCT, 0, 127, 0),
    [P_FXSEND2] = PD("SEND 2", F_PCT, 0, 127, 0),
    [P_FXSEND3] = PD("SEND 3", F_PCT, 0, 127, 0),
    [P_CHRD] = PE("CHRD", N_CHRD, 0),
    [P_VOIC] = PE("VOIC", N_VOIC, 0),
    [P_MPCDEG] = PD("DEG", F_INT, 1, 12, 1),         /* its max: the scale's notes (track_desc) */
};

static const param_desc_t GP[G_COUNT] = {
    [G_BPM] = PD("BPM", F_BPM, 40, 240, 120),
    [G_SWING] = PD("SWG", F_PCT, 0, 100, 0),
    [G_CLOCK] = PE("CLK", N_CLOCK, 0),
    [G_TUNE] = PD("TUNE", F_INT, -50, 50, 0),
    [G_PPQN] = PE("PPQN", N_PPQN, 0),
#if TESSERA_MIDI_ONLY
    [G_THRU] = {"THRU", F_ENUM, 0, 2, THRU_TRACK, (const char *const []){"OFF", "TRACK", "RAW"}, 0},
    [G_THRUFROM] = {"FROM", F_ENUM, 0, 6, 0, (const char *const []){"ALL", "USB", "TRS", tm_dev_nm[0], tm_dev_nm[1],
                                                                   tm_dev_nm[2], tm_dev_nm[3]}, 0},
    [G_THRUPASS] = {"PASS", F_ENUM, 0, 3, 0, (const char *const []){"NOTES", "+CC", "+BEND", "ALL"}, 0},
#else
    [G_RESERVED5] = PD("", F_INT, 0, 127, 0),
    [G_RESERVED6] = PD("", F_INT, 0, 127, 0),
    [G_RESERVED7] = PD("", F_INT, 0, 127, 0),
#endif
#if TESSERA_MIDI_ONLY
    [G_THRUCH] = {"CH", F_ENUM, 0, 16, 0, (const char *const []){"SAME", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10",
                                                                 "11", "12", "13", "14", "15", "16"}, 0},
#else
    [G_RESERVED8] = PD("", F_INT, 0, 127, 0),
#endif
#if TESS_OXI
    [G_KTRNIN] = {"IN", F_ENUM, 0, 16, 0, (const char *const []){"OFF", "CH1", "CH2", "CH3", "CH4", "CH5", "CH6", "CH7",
                                                                 "CH8", "CH9", "CH10", "CH11", "CH12", "CH13", "CH14",
                                                                 "CH15", "CH16"}, 0},
    [G_KTRN] = PD("NOW", F_SEMI, -24, 24, 0),
#else
    [G_RESERVED9] = PD("", F_INT, 0, 127, 0),
    [G_RESERVED10] = PD("", F_INT, 0, 127, 0),
#endif
#if TESS_OXI
#if TESS_GENRE2                                   /* (core.h TESS_GENRE2: SHUF16, 2STEP, JUNGLE) */
    [G_GROOVE] = {"GRV", F_ENUM, 0, 11, 0, (const char *const []){"OFF", "LAID", "DRAG", "SHUF8", "DILLA", "SAMBA",
                                                                  "SKANK", "HUMAN", "ACCNT", "SHUF16", "2STEP", "JUNGLE"}, 0},
#else
    [G_GROOVE] = {"GRV", F_ENUM, 0, 8, 0, (const char *const []){"OFF", "LAID", "DRAG", "SHUF8", "DILLA", "SAMBA",
                                                                 "SKANK", "HUMAN", "ACCNT"}, 0},
#endif
#else
    [G_RESERVED11] = PD("", F_INT, 0, 127, 0),
#endif
    [G_MIDI] = PE("MIDI", N_MIDI_INPUT, 0),
    [G_DRUMCH] = PE("DRUM", N_DRUMCH, 0),
    [G_ROUTE] = PE("ROUT", N_ROUTE, 0),          /* (was "--": stored 0 = CH1-4, as MIDI IN always was) */
    [G_INFO] = PD("CPU", F_INT, 0, 0, 0),
    [G_SLOT] = PD("SLOT", F_INT, 1, PROJ_TMPL, 1),     /* PROJ_TMPL: the template (param_format: TMPL) */
    [G_BOOT] = PE("BOOT", N_BOOT, 0),
    [G_LOAD] = PE("LOAD", N_GO, 0),
    [G_SAVE] = PE("SAVE", N_GO, 0),
    [G_ENGSEL] = PE("ENG", N_ENGNAME, 0),
    [G_A4] = {"A4", F_INT, A4_MIN, A4_MAX, A4_DEFAULT, 0, "Hz"},
    [G_CLRSEQ] = PE("CLRSQ", N_GO, 0),
    [G_INITSND] = PE("INIT", N_GO, 0),
#if TESS_OXI
    [G_KRUN] = {"RUN", F_ENUM, 0, 1, 0, (const char *const []){"FREE", "HELD"}, 0},
#else
    [G_RESERVED24] = PD("", F_INT, 0, 127, 0),
#endif
    [G_RESERVED25] = PD("", F_INT, 0, 127, 0),
    [G_RESERVED26] = PD("", F_INT, 0, 127, 0),
    [G_MFXTYPE] = PE("TYPE", N_FX, 0),
    [G_MFXMIX] = PD("MIX", F_PCT, 0, 127, 127),
    [G_MFXRATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [G_MFXCHAR] = PD("CHAR", F_PCT, 0, 127, 64),
    [G_MFX2TYPE] = PE("TYPE", N_FX, 0),
    [G_MFX2MIX] = PD("MIX", F_PCT, 0, 127, 127),
    [G_MFX2RATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [G_MFX2CHAR] = PD("CHAR", F_PCT, 0, 127, 64),
    [G_MFX3TYPE] = PE("TYPE", N_FX, 0),
    [G_MFX3MIX] = PD("MIX", F_PCT, 0, 127, 127),
    [G_MFX3RATE] = PD("RATE", F_LFOHZ, 0, 127, 60),
    [G_MFX3CHAR] = PD("CHAR", F_PCT, 0, 127, 64),
    [G_FXRETURN] = PD("RETURN", F_PCT, 0, 127, 100),
    [G_FXMODE] = {"MODE", F_ENUM, 0, 1, 0, (const char *const []){"CHAIN", "SPLIT"}, 0},
    [G_BUDGET] = {"BUDGET", F_INT, 8, 32, VOICE_BUDGET_DEFAULT, 0, "pts"},

};

#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
/* Cosmati's and the Daisy's MIDI FX, an EXT track's (core.h P_MECHO ..): in slots its engine leaves free, the reserved
 * ones and the retired operators' (PHASE's EG SPLIT on a PHASE track: they are the engine's) */
static const param_desc_t MFX_ED[] = {TD_MECHO, TD_METIME, TD_MEFADE, TD_MEPIT, TD_MSTRUM, TD_MSDIR, TD_MVEL, TD_MHUMAN,
    TD_MVMIN, TD_MVCURVE, TD_MVMAX, TD_MRLO, TD_MRHI, TD_MDBL, TD_MDVEL, {"NUDGE", F_INT, 0, 20, 0, 0, "ms"}, TD_MSCURVE};
static const uint8_t MFX_ID[] = {P_MECHO, P_METIME, P_MEFADE, P_MEPIT, P_MSTRUM, P_MSDIR, P_MVEL, P_MHUMAN, P_MVMIN,
    P_MVCURVE, P_MVMAX, P_MRLO, P_MRHI, P_MDBL, P_MDVEL, P_MNUDGE, P_MSCURVE};   /* (NUDGE only later: nothing waits) */
_Static_assert(sizeof MFX_ED / sizeof MFX_ED[0] == sizeof MFX_ID, "MFX_ED: one a slot");
static const param_desc_t *mfx_ed(uint32_t id)
{
    for (uint32_t i = 0; i < sizeof MFX_ID; i++)
        if (MFX_ID[i] == id) return &MFX_ED[i];
    return 0;
}
#endif

static const param_desc_t *global_desc(uint32_t id)
{
    if(param_master_fx(id) && (id-G_MFXTYPE)%FX_PARAMS>=2u){
        static param_desc_t d;static const char *const character[]={"CHAR","DEPTH","DEPTH","FOCUS","JITTER","BITE","REPEAT","DECAY","DEPTH","DEPTH","RES","FOLD","REPEAT",
#if TESS_SPRING
                                                  "DECAY",
#endif
#if TESS_PECHO
                                                  "PITCH", "REPEAT",
#endif
#if TESS_RCRUSH
                                                  "SHAPE", "BITS",
#endif
#if TESS_SPLASH
                                                  "DECAY",
#endif
        };
        uint32_t base=G_MFXTYPE+(id-G_MFXTYPE)/FX_PARAMS*FX_PARAMS,type=(uint32_t)clamp(song.g[base],0,NELEM(N_FX)-1);d=GP[id];
        if(id-base==3u){d.label=character[type];
#if TESS_PECHO
            if(type==14u){d.fmt=F_INT;d.names=N_PESEMI;d.unit="st";}
#endif
        }else if((type>=6u && type<=8u) || (TESS_SPRING && type==13u) || (TESS_PECHO && type>=14u && type<=15u)){d.label=type==6u || (TESS_PECHO && type>=14u && type<=15u)?"TIME":"SIZE";d.fmt=type==6u || (TESS_PECHO && type>=14u && type<=15u)?F_ECHOMS:F_PCT;ECHO_LONG_MAX(d,type);}
        else if(MELODEE_ECHO_SYNC && type==12u){d.label="TIME";d.fmt=F_INT;d.names=N_ECHODIV;}
        else if(TESS_RCRUSH && (type==16u || type==17u)){d.label=type==16u?"FREQ":"HOLD";}
        else if(type==10u){d.label="CUT";d.fmt=F_CUTOFF;}else if(type==11u || (TESS_SPLASH && type==18u)){d.label="DRIVE";d.fmt=F_PCT;}return &d;
    }
    return &GP[id];
}
static uint32_t scale_count(const track_t *t);          /* seq.c */
static const param_desc_t *track_desc(const track_t *t, uint32_t id)
{
    if (param_fx(id) && ((id-P_FXTYPE)%FX_PARAMS)>=2u) {
        static param_desc_t fx_desc;
        static const char *const character[] = {"CHAR", "DEPTH", "DEPTH", "FOCUS", "JITTER", "BITE", "REPEAT", "DECAY", "DEPTH", "DEPTH", "RES", "FOLD", "REPEAT",
#if TESS_SPRING
                                                "DECAY",  /* (SPRING) */
#endif
#if TESS_PECHO
                                                "PITCH", "REPEAT",   /* (PITCH ECHO: -12..+12 st, REVERSE) */
#endif
#if TESS_RCRUSH
                                                "SHAPE", "BITS",     /* (RING: sine to square; CRUSH: 16 bits to 2) */
#endif
#if TESS_SPLASH
                                                "DECAY",  /* (SPLASH) */
#endif
        };
        uint32_t base=P_FXTYPE+(id-P_FXTYPE)/FX_PARAMS*FX_PARAMS;
        fx_desc=TP[id];uint32_t type=(uint32_t)clamp(t->p[base],0,NELEM(N_FX)-1);
        if(id-base==3u){fx_desc.label=character[type];
#if TESS_PECHO
            if(type==14u){fx_desc.fmt=F_INT;fx_desc.names=N_PESEMI;fx_desc.unit="st";}
#endif
        }
        else if((type>=6u && type<=8u) || (TESS_SPRING && type==13u) || (TESS_PECHO && type>=14u && type<=15u)){fx_desc.label=type==6u || (TESS_PECHO && type>=14u && type<=15u)?"TIME":"SIZE";fx_desc.fmt=type==6u || (TESS_PECHO && type>=14u && type<=15u)?F_ECHOMS:F_PCT;ECHO_LONG_MAX(fx_desc,type);}
        else if(MELODEE_ECHO_SYNC && type==12u){fx_desc.label="TIME";fx_desc.fmt=F_INT;fx_desc.names=N_ECHODIV;}   /* (SYNC
                                                                    * ECHO: a note value, fx.c fx_echo_want) */
        else if(TESS_RCRUSH && (type==16u || type==17u)){fx_desc.label=type==16u?"FREQ":"HOLD";}   /* (RING's pitch, CRUSH's sample
                                                                    * hold: fx.c fx_rcrush) */
        else if(type==10u){fx_desc.label="CUT";fx_desc.fmt=F_CUTOFF;}   /* (FILTER: fx.c fx_svf) */
        else if(type==11u || (TESS_SPLASH && type==18u)){fx_desc.label="DRIVE";fx_desc.fmt=F_PCT;}   /* (DRIVE: fx.c fx_drive;
                                                                    * SPLASH: how hard the tank is hit, fx_splash) */
        return &fx_desc;
    }
#if TESS_LFO_SLOPE
    if (id == P_LPHASE && LFO_SLOPE(t)) {             /* a SLOPE wave's PHS: where its top is (voice.c lfo_slope) */
        static const param_desc_t skew = PD("SKEW", F_INT, 0, 127, 0);
        return &skew;
    }
#endif
    if (id == P_MPCDEG) {                             /* a degree of the track's scale */
        static param_desc_t degree;
        degree = TP[P_MPCDEG];
        degree.max = (int16_t)scale_count(t);
        return &degree;
    }
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
    if (t->eng_req == ENGI_EXT && mfx_ed(id)) return mfx_ed(id);   /* an EXT track's MIDI FX */
#endif
#if MELODEE_PHASE
    if (t->eng_req == ENGI_PHASE && id >= P_FM1_ATK && id <= P_FM4_LEVEL)
        return &PHASE_ED[id - P_FM1_ATK];              /* PHASE's EG SPLIT envelopes (eng_phase.c) */
#endif
    if (id >= P_E0 && id <= P_E7) {                   /* the engine asked for (t->engine follows after a fade) */
        const engine_t *e = ENGINES[eng_idx(t->eng_req)];
        const param_desc_t *d = e->desc ? e->desc(t, id - P_E0) : 0;   /* a mode-dependent label / names */
        return d ? d : &e->edit[id - P_E0];
    }
    return &TP[id];
}

/* the descriptor of parameter id for engine e without the engine's desc hook (the device display
 * only; range and default are the same): what the editor protocol, user presets and projects use */
static const param_desc_t *param_desc_of(uint32_t e, uint32_t id)
{
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
    if (e == ENGI_EXT && mfx_ed(id)) return mfx_ed(id);   /* (an EXT track's MIDI FX: their ranges and defaults) */
#endif
    return id >= P_E0 ? &ENGINES[e]->edit[id - P_E0] : &TP[id];
}

/* a retired F_ENUM value kept as an alias, so stored values stay valid: SAMPLE SET and GRAIN SRC 1, once
 * TRANH, play PIANO (tools/gen_samples.py SMP_SET_ORIG). It shows the original's name; knobs step over it
 * and the editor's SET lands on the original. -> the value v stands for */
static int32_t enum_orig(const param_desc_t *d, int32_t v)
{
    return d->fmt==F_ENUM && d->names && !d->names[v][0] ? 0 : v;
}

/* a knob moved an F_ENUM from `from` to v: past any alias in that direction (back to `from` at the end) */
static int32_t enum_step(const param_desc_t *d, int32_t from, int32_t v)
{
    int32_t dir = v > from ? 1 : -1;
    while (v != from && enum_orig(d, v) != v)
        v = v + dir > d->max || v + dir < d->min ? from : v + dir;
    return v;
}

/* an F_ENUM shown in an order of its own (N_DIV, N_RECQ, N_LSYNC; no picker): the order, 0 = its values' */
static const uint8_t *enum_order(const param_desc_t *d)
{
    if (d->fmt != F_ENUM || d->min != 0) return 0;
    if (d->names == N_DIV && d->max == 9) return N_DIV_ORDER;
    if (d->names == N_LSYNC && d->max == (int16_t)NELEM(N_LSYNC_ORDER) - 1) return N_LSYNC_ORDER;
    if (d->max == 10) return d->names == N_RECQ ? N_RECQ_ORDER : 0;
    return 0;
}
static int32_t enum_order_pos(const param_desc_t *d, int32_t v)   /* v's place in its order */
{
    const uint8_t *o = enum_order(d);
    int32_t i;
    if (!o) return v - d->min;
    for (i = 0; i <= d->max - d->min && o[i] != v; i++)
        ;
    return i <= d->max - d->min ? i : 0;
}
/* a knob turned an F_ENUM steps from `from`: by its order where it has one, else past any alias -> the new value */
static int32_t enum_turn(const param_desc_t *d, int32_t from, int32_t steps)
{
    const uint8_t *o = enum_order(d);
    if (o) return o[clamp(enum_order_pos(d, from) + steps, 0, d->max - d->min)];
    return enum_step(d, from, clamp(from + steps, d->min, d->max));
}
/* how far along its range a value is, 0..1000 (-1: no range): an ordered F_ENUM by its place */
static int32_t param_ratio(const param_desc_t *d, int32_t v)
{
    if (d->max <= d->min) return -1;
    return (enum_order(d) ? enum_order_pos(d, v) : v - d->min) * 1000 / (d->max - d->min);
}

static uint8_t fmt_named;        /* the last param_format was a name (F_ENUM, even "4"): ui_draw.c's digits do not roll it */

#if TESSERA_MIDI_ONLY
/* Tessera MIDI's HOME knobs (core.h P_HK1 ..): each of the four, on each track, sends a CC (its value kept) or is one
 * of the track's own: GEN's KNOB 2..4 (the generator's three; a STEP or ARP track's LEN DIV GATE) or the track's
 * GATE; or the project's XFADE (GLO > SCENES). Defaults CC 74 71 73 72 (cutoff, resonance, attack, release). Pages
 * edit copies (ui_input.c edit_param writes them back) */
enum { TMK_GENA = 120, TMK_GENB, TMK_GENC, TMK_GATE, TMK_XFADE, TMK_MAX = TMK_XFADE };
#define F_TMKNOB (F_ECHOMS + 1)          /* what a knob does: CC n, GEN A..C, GATE */
#define F_DLNOTE (F_ECHOMS + 2)          /* a drum lane's NOTE: AUTO, else the note (drum_lanes.c) */
#define F_DLLEN (F_ECHOMS + 3)           /* .. its LEN: TRACK, else steps */
#define F_DLOFF (F_ECHOMS + 4)           /* .. its EUCL: OFF, else hits */
#define F_ARNOTE (F_ECHOMS + 5)          /* an arp step's NOTE: REST, else semitones */
#define F_RTNOTE (F_ECHOMS + 6)          /* ROUTE's SPLIT LO / HI: the note */
#define F_RTBANK (F_ECHOMS + 7)          /* PROGRAM's BANK: OFF, else the value - 1 (0..127) */
#define F_DXIN (F_ECHOMS + 8)            /* an extra pad's IN: OFF, else the note */
#define F_CRSRC (F_ECHOMS + 8)           /* FX > CROW's SOURCE: a track, a mod or a division, as its MODE says (crow.c) */
#define F_CRSLEW (F_ECHOMS + 9)          /* .. its SLEW: OFF, else SMOOTH's times */
#define F_TPL (F_ECHOMS + 10)            /* PROGRAM's DEVICE: NONE, else a device template's name (tpl.c) */
#define F_PCPROG (F_ECHOMS + 11)         /* PC SEQ's PROG: AUTO, else the program */
#define F_RTVEL (F_ECHOMS + 12)          /* ROUTE's VEL AT: OFF, the velocity, GEN at 128 (tessera.h TESS_RT_GEN) */
static const char *tpl_name(uint32_t k);  /* tpl.c: slot k's name, NUL padded to 8, all NUL empty */
static int tmk_tpl_name(char *b, uint32_t cc);   /* tpl.c: the selected track's template's name for CC cc, 1 there */
static uint32_t tpl_home_cc(uint32_t tr, uint32_t k);   /* tpl.c: knob k's CC from track tr's template, 0 none */
static uint32_t crow_src_kind(void);     /* crow.c: 0 none, 1 a track, 2 a mod, 3 a division, 4 RESET's when */
static const uint8_t TMK_ASG[4] = {P_HK1, P_HK2, P_HK3, P_HK4};
static const uint8_t TMK_VAL[4] = {P_HV1, P_HV2, P_HV3, P_HV4};
static int16_t tmk_cell[4];
static uint8_t *sc_xfade(void);                         /* scene.c: XFADE (tessera.sc_x) */
/* knob k's job on track t: its own, else (at the default) the track's device template's HOME control (tpl.c
 * tpl_home_cc: its HOMEk, else its CUTOFF, RESO, ATTACK, DECAY, else its next control), else CC 74, 71, 73, 72 */
static uint32_t tmk_what(const track_t *t, uint32_t k)
{
    static const uint8_t DEF[4] = {74, 71, 73, 72};
    int32_t v = clamp(t->p[TMK_ASG[k & 3u]], 0, TMK_MAX);
    uint32_t c;
    if (v) return (uint32_t)v;
    c = tpl_home_cc((uint32_t)(t - trk) % NTRK, k);
    return c ? c : DEF[k & 3u];
}
static uint32_t tmk_value(const track_t *t, uint32_t k) { return ((uint32_t)t->p[TMK_VAL[k & 3u]] & 127u) ^ TMK_XOR; }
static void tmk_words(char *b, uint32_t what)       /* "CC74" (or its template name), "GEN A", "GATE", "XFADE" */
{
    if (what < TMK_GENA && tmk_tpl_name(b, what)) return;
    if (what == TMK_XFADE) str_cpy(b, "XFADE", 8);
    else if (what >= TMK_GATE) str_cpy(b, "GATE", 8);
    else if (what >= TMK_GENA) {
        str_cpy(b, "GEN A", 8);
        b[4] = (char)('A' + what - TMK_GENA);
    } else {
        str_cpy(b, "CC", 8);                        /* ("CC74": five characters fit a column) */
        fmt_int(b + 2, (int32_t)what);
    }
}
#elif TESS_MIDI_FX
#define F_DLOFF (F_ECHOMS + 4)           /* (as Tessera MIDI's: an EXT track's routing, pid.c TX_DESC) OFF, else the value */
#if TESS_DLANES
#define F_DLLEN (F_ECHOMS + 3)           /* a drum lane's LEN: TRACK, else steps (as Tessera MIDI's) */
#endif
#define F_RTNOTE (F_ECHOMS + 6)          /* SPLIT LO / HI: the note */
#define F_RTBANK (F_ECHOMS + 7)          /* BANK: OFF, else the value - 1 (0..127) */
#define F_RTVEL (F_ECHOMS + 12)          /* VEL AT: OFF, the velocity, GEN */
#if TESS_ARP_X
#define F_ARNOTE (F_ECHOMS + 5)          /* an arp step's NOTE: REST, else semitones (as Tessera MIDI's) */
#endif
#endif

/* value string (<= 5 chars) and unit for a parameter value */
static void param_format(const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    *unit = "";
    fmt_named = d->fmt == F_ENUM;
    if (d == &GP[G_SLOT] && v == PROJ_TMPL) {
        str_cpy(val, "TMPL", 8);
        fmt_named = 1;
        return;
    }
#if TESSERA_MIDI_ONLY
    if (d->fmt == F_TMKNOB) {
        tmk_words(val, (uint32_t)v);
        fmt_named = 1;
        return;
    }
    if (d->fmt == F_TPL) {                             /* (a device template: its name, six letters of it) */
        str_cpy(val, !v ? "NONE" : tpl_name((uint32_t)v - 1u)[0] ? tpl_name((uint32_t)v - 1u) : "--", 7);
        fmt_named = 1;
        return;
    }
    if (d->fmt == F_CRSRC) {                           /* (crow's SOURCE: T1, MOD 1, 1/16, as its MODE has it) */
        static const char *const DIV[10] = {"1/4", "1/8", "1/16", "1/32", "PPQN", "1/2", "BAR", "1/4T", "1/8T", "1/16T"};
        static const char *const WHEN[4] = {"PLAY", "SECT", "PHRASE", "ENTRY"};   /* (tessera.h CR_CK_*, CR_RS_*) */
        uint32_t k = crow_src_kind();
        fmt_named = 1;
        if (!k) str_cpy(val, "--", 8);
        else if (k == 3u) str_cpy(val, DIV[v % 10], 8);
        else if (k == 4u && v < 4) str_cpy(val, WHEN[v], 8);
        else {
            str_cpy(val, k == 1u ? "T" : k == 4u ? "LOOP T" : "MOD", 8);
            fmt_int(val + str_len(val), v + 1 - (k == 4u ? 4 : 0));
        }
        return;
    }
    if ((d == &TP[P_MSTRUM] || d == &TP[P_MSMOOTH] || d->fmt == F_CRSLEW) && !v) {   /* (STRUM 0: the notes together;
                                                         * SMOOTH 0, crow's SLEW 0: none) */
        str_cpy(val, "OFF", 8);
        fmt_named = 1;
        return;
    }
    if (d->fmt == F_DXIN && !v) { str_cpy(val, "OFF", 8); fmt_named = 1; return; }
    if (d->fmt == F_RTVEL && (!v || v == 128)) { str_cpy(val, v ? "GEN" : "OFF", 8); fmt_named = 1; return; }
    if (d->fmt == F_RTVEL) { fmt_int(val, v); return; }
    if ((d->fmt == F_DLNOTE || d->fmt == F_DLLEN || d->fmt == F_DLOFF || d->fmt == F_PCPROG) && !v) {   /* (a drum
                                                         * lane's NOTE 0: the DRUM MAP's; LEN 0: the track's; EUCL 0: the
                                                         * grid; PC SEQ's PROG 0: PROGRAM + the step) */
        str_cpy(val, d->fmt == F_DLNOTE || d->fmt == F_PCPROG ? "AUTO" : d->fmt == F_DLLEN ? "TRK" : "OFF", 8);
        fmt_named = 1;
        return;
    }
    if (d->fmt == F_DLLEN || d->fmt == F_DLOFF || d->fmt == F_PCPROG) {
        fmt_int(val, v);
        return;
    }
    if (d->fmt == F_RTBANK) {                          /* (BANK: OFF, else the CC's value 0..127) */
        if (!v) { str_cpy(val, "OFF", 8); fmt_named = 1; return; }
        fmt_int(val, v - 1);
        return;
    }
    if (d->fmt == F_ARNOTE) {                          /* (an arp step's NOTE: REST, else +-semitones) */
        if (v == -25) { str_cpy(val, "REST", 8); fmt_named = 1; return; }   /* (tessera.h TESS_AS_REST) */
        if (v > 0) str_cpy(val, "+", 2); else val[0] = 0;
        fmt_int(val + str_len(val), v);
        *unit = "st";
        return;
    }
    if (d == &TP[P_MRLO] || d == &TP[P_MRHI] || d->fmt == F_DLNOTE || d->fmt == F_RTNOTE || d->fmt == F_DXIN) {   /* LOW, HIGH: the note,
                                                         * C-1 .. G9 */
        str_cpy(val, N_NOTE[v % 12], 6);
        fmt_int(val + str_len(val), v / 12 - 1);
        fmt_named = 1;
        return;
    }
    if (d == &TP[P_MBEND]) {                           /* BEND: 1..24 semitones */
        fmt_int(val, v + 2);
        *unit = "st";
        return;
    }
    if (d == &TP[P_MSCURVE]) {                         /* STRUM CURVE: -100..100 % (0: even) */
        fmt_int(val, v - 127);
        *unit = "%";
        return;
    }
#elif TESS_MIDI_FX
#if TESS_ARP_X
    if (d->fmt == F_ARNOTE) {                          /* (an arp step's NOTE, as Tessera MIDI's above) */
        if (v == -25) { str_cpy(val, "REST", 8); fmt_named = 1; return; }   /* (tessera.h TESS_AS_REST) */
        if (v > 0) str_cpy(val, "+", 2); else val[0] = 0;
        fmt_int(val + str_len(val), v);
        *unit = "st";
        return;
    }
#endif
#if TESS_DLANES
    if (d->fmt == F_DLLEN) {                           /* (a drum lane's LEN: TRACK, else steps) */
        if (!v) { str_cpy(val, "TRK", 8); fmt_named = 1; return; }
        fmt_int(val, v);
        return;
    }
#endif
    if (d->fmt == F_RTVEL && v == 128) { str_cpy(val, "GEN", 8); fmt_named = 1; return; }
    if (d->fmt == F_DLOFF || d->fmt == F_RTBANK || d->fmt == F_RTVEL) {   /* (an EXT track's routing, as Tessera MIDI's above) */
        if (!v) { str_cpy(val, "OFF", 8); fmt_named = 1; return; }
        fmt_int(val, d->fmt == F_RTBANK ? v - 1 : v);
        return;
    }
    if (d == mfx_ed(P_MRLO) || d == mfx_ed(P_MRHI) || d->fmt == F_RTNOTE) {   /* (an EXT track's, as Tessera MIDI's above) */
        str_cpy(val, N_NOTE[v % 12], 6);
        fmt_int(val + str_len(val), v / 12 - 1);
        fmt_named = 1;
        return;
    }
    if (d == mfx_ed(P_MSCURVE)) {
        fmt_int(val, v - 127);
        *unit = "%";
        return;
    }
#endif
    switch (d->fmt) {
    case F_PCT:                                     /* a 0..100 range (SWG) is its value, others a share of 127 */
        fmt_int(val, d->max == 100 ? v : (v * 100 + 63) / 127);
        *unit = "%";
        break;
    case F_BIPCT:
        fmt_int(val, v * 100 / 64);
        if (v > 0) {
            char t[8];
            fmt_int(t, v * 100 / 64);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "%";
        break;
#if TESSERA_MIDI_ONLY
    case F_CRSLEW:
#endif
    case F_TIME: {
        uint32_t ms10 = time_ms_x10((uint32_t)v);
        if (ms10 < 100u) {
            fmt_fix(val, (int32_t)ms10, 1);
            *unit = "ms";
        } else if (ms10 < 10000u) {
            fmt_int(val, (int32_t)((ms10 + 5u) / 10u));
            *unit = "ms";
        } else {
            fmt_fix(val, (int32_t)(ms10 / 100u), 2);
            if (ms10 >= 100000u)
                fmt_fix(val, (int32_t)(ms10 / 1000u), 1);
            *unit = "s";
        }
        break;
    }
    case F_LFOHZ: {
        uint32_t h = lfo_hz_x100((uint32_t)v);
        if (h < 1000u)
            fmt_fix(val, (int32_t)h, 2);
        else
            fmt_fix(val, (int32_t)(h / 10u), 1);
        *unit = "Hz";
        break;
    }
    case F_CUTOFF: {
        uint32_t h = cutoff_hz((uint32_t)v);
        if (h < 1000u) {
            fmt_int(val, (int32_t)h);
            *unit = "Hz";
        } else {
            fmt_fix(val, (int32_t)(h / 100u), 1);
            *unit = "kHz";
        }
        break;
    }
    case F_DB:
        if (v <= 0) {
            str_cpy(val, "OFF", 6);
        } else {
            int32_t d = level_db_x10((uint32_t)v);   /* whole dB, as MIXER and HOME show it (review 2026-11-13) */
            fmt_int(val, (d + (d < 0 ? -5 : 5)) / 10);
            *unit = "dB";
        }
        break;
    case F_SEMI:
        fmt_int(val, v);
        if (v > 0) {
            char t[8];
            fmt_int(t, v);
            val[0] = '+';
            str_cpy(val + 1, t, 6);
        }
        *unit = "st";
        break;
    case F_ENUM:
        if (d->names == N_ROUTE) {
            v = clamp(v, d->min, d->max);
            /* The panel's compact card fits "13-16"; editor/picker names retain the CH prefix. */
            str_cpy(val, d->names[v] + (v == 1 ? 0 : 2), 6);
        } else if (d->names == N_SCALE && tune_scale())   /* (TUNING: its tuning stands for every SCL, tune.h) */
            str_cpy(val, tune_name(tune_sel - 1u), 6);
        else if (d->names == N_SCALE && uscale_on())  /* (and a USER scale, uscale.h) */
            str_cpy(val, USCALE_NAME[uscale_sel - 1u], 6);
        else
            str_cpy(val, d->names[v < d->min ? d->min : v > d->max ? d->max : v], 6);
        if (d->unit)
            *unit = d->unit;
        break;
    case F_BPM:
        fmt_int(val, v);
        *unit = "BPM";
        break;
    case F_NOTE:
        str_cpy(val, N_NOTE[v % 12], 6);
        break;
    case F_ONOFF:
        str_cpy(val, N_ONOFF[v ? 1 : 0], 6);
        break;
    case F_STEPS:
        fmt_int(val, v);
        *unit = "STEP";
        break;
    case F_OFS: {                                     /* FM6: 0 at the middle of the range (DTN -7..7, TRNS +-24) */
        int32_t o = v - (d->min + d->max) / 2;
        if (o > 0) {
            val[0] = '+';
            fmt_int(val + 1, o);
        } else {
            fmt_int(val, o);
        }
        if (d->unit)
            *unit = d->unit;
        break;
    }
    case F_FMNOTE:                                    /* the DX7 break point: 0 = A-1, 39 = C3 (MIDI 60) */
        str_cpy(val, N_NOTE[(v + 21) % 12], 6);
        fmt_int(val + str_len(val), (v + 21) / 12 - 1);
        break;
    case F_FMFRQ:                                     /* an operator's frequency: CRS its step, FINE the result */
        fm6_freq_text(val, unit, d == &FM6_OPD[FP_FC]);
        break;
    case F_ECHOMS:                                    /* ECHO's delay, 10..367 ms: (110 + 31 v) / 11.025, rounded (long:
                                                       * on to 2.9 s, core.h echo_q) */
        fmt_int(val, (int32_t)((echo_q((uint32_t)v) * 80u + 441u) / 882u));
        *unit = "ms";
        break;
    default:
        if (d->names) {                               /* F_INT with a 0-terminated name list: the range */
            uint32_t k = 0;                           /* split evenly over the names (engine desc hooks) */
            while (d->names[k])
                k++;
            str_cpy(val, d->names[(uint32_t)(clamp(v, d->min, d->max) - d->min) * k / (uint32_t)(d->max - d->min + 1)], 6);
        } else {
            fmt_int(val, v);
        }
        if (d->unit)
            *unit = d->unit;
        break;
    }
}

/* ------------------------------------------------------------ pages --- */
#if TESS_MIDI_FX
#define TXID_CH_RR 0xC0u
#define TXID_CH_RRN 0xC1u
#define TXID_RT_PORT 0xD9u                               /* (the routing's: TX_RT_PORT ..) */
#define TXID_RT_SPLO 0xDAu
#define TXID_RT_SPHI 0xDBu
#define TXID_RT_SPCH 0xDCu
#define TXID_RT_PROG 0xDFu
#define TXID_RT_BANKM 0xE0u
#define TXID_RT_BANKL 0xE1u
#define TXID_RT_VLAT 0xDDu                               /* (Cosmati's VEL LAYER, PROG ABC: pages of their own) */
#define TXID_RT_VLCH 0xDEu
#define TXID_RT_PROGA 0xE2u
#define TXID_MD_ACC 0xF2u                                /* (FX > MODULAR: TX_MD_ACC ..) */
#define TXID_MD_SLIDE 0xF3u
#define TXID_MD_FINE 0xF4u
#define TXID_MD_GATE 0xF5u
#define TXID_SC_A 0xEFu                                  /* (the scenes: TX_SC_A ..) */
#define TXID_SC_B 0xF0u
#define TXID_SC_X 0xF1u
#define TXID_SC_F 0xF6u                                  /* (SCENES FOLLOW, every 8-track build's: KNOB 4) */
#endif
#if TESSERA_MIDI_ONLY
#define TXID_CH_BASSCH 0xBFu                             /* (tessera.h, after this: TX_CH_BASSCH ..; pid.c checks) */
#define TXID_MIDI_CH 0x63u                               /* (FX > CHANNELS' KNOB 4: TX_MIDI_CH, MIDI OUT's channel) */
#define TXID_TPL 0xFDu                                   /* (PROGRAM's DEVICE: TX_TPL) */
#define TXID_PC_STEPS 0x3Cu                              /* (FX > PC SEQ: TX_PC_STEPS, TX_PC_EVERY) */
#define TXID_PC_EVERY 0x3Du
#endif
#if TESS_DLANES
#define TXID_DL_NOTE 0xC2u                               /* (a drum lane's: TX_DL_NOTE ..) */
#define TXID_DL_CH 0xC3u
#define TXID_DL_LEN 0xC4u
#define TXID_DL_DIV 0xC5u
#define TXID_DL_EUCL 0xC6u
#define TXID_DL_ROT 0xC7u
#define TXID_DL_CHANCE 0xC8u
#define TXID_DL_RATCH 0xC9u
#define TXID_DL_COND 0xCAu
#endif
#if TESS_ARP_X
#define TXID_AR_OCTM 0xD0u                               /* (the arp's: TX_AR_OCTM ..) */
#define TXID_AR_RESTART 0xD1u
#define TXID_AR_SRC 0xD2u
#define TXID_AR_LEN 0xD3u
#define TXID_AR_STEP 0xD4u
#define TXID_AR_NOTE 0xD5u
#define TXID_AR_RATCH 0xD6u
#define TXID_AR_ACC 0xD7u
#endif
#if TESSERA_MIDI_ONLY
#define TXID_CR_OUT 0xE5u                                /* (crow's: TX_CR_OUT ..) */
#define TXID_CR_MODE 0xE6u
#define TXID_CR_SRC 0xE7u
#define TXID_CR_SLEW 0xE8u
#define TXID_CR_IN1 0xECu
#define TXID_CR_IN2 0xEDu
#define TXID_II 0xFEu                                    /* (crow ii's TO; its NOTES, 0x2FF: pid.c page_tx) */
#endif
enum { FAM_HOME, FAM_ENV, FAM_LFO, FAM_SCL, FAM_EDIT, FAM_GLO, FAM_SAVE, FAM_ARP, FAM_SEQ, FAM_TRK,
       FAM_FX, FAM_COUNT };
#define FAM_GEN FAM_ARP      /* Tessera: ARP's family holds the generators too (no new family: FAM_COUNT sized state) */
enum { SC_TRACK, SC_GLOBAL, SC_ENGINE, SC_STEP, SC_TRK,   /* SC_TRK: the TRACKS page (ui_input.c tracks_edit) */
       SC_FM6, SC_FMOP, SC_DRUM, SC_DRUMHIT, SC_ORACLE,     /* FM6: its patch, functions; operator fm6_opsel;
                                                           * ORACLE: its patch (oracle_pages.c) */
       SC_TMHOME, SC_TMKNOBS,
       SC_TMTX };                                          /* Tessera MIDI: a page of Tessera's own settings, the track's
                                                           * (its ids TX_*: pid.c page_tx) */                           /* Tessera MIDI: HOME's four knobs; HOME KNOBS, what each
                                                           * does (tmk_desc) */
enum { GR_NONE, GR_ADSR, GR_LFO, GR_STEPS, GR_ARP, GR_SCALE, GR_ROLL, GR_BROWSE, GR_SLOTS, GR_USER, GR_TRK,
       GR_MOD, GR_PATS, GR_SONG, GR_MOTION, GR_CHORD, GR_SLICES,
       GR_FMEG, GR_FMPEG, GR_FMSTORE, GR_SCALE_PICKER, GR_DRUMHIT, GR_PATGRID, GR_EVOLVE, GR_FORM, GR_TWEAK,
       GR_CORDS, GR_TWEAK2, GR_ORGANIC, GR_MATRIX, GR_NOTELEN, GR_TIMING, GR_ENERGY, GR_MIDICH, GR_KEYLINK, GR_CHAIN, GR_ENTRIES, GR_PIECE, GR_LAND, GR_PERF,
       GR_SETTINGS,
       GR_CHCARDS, GR_CHSTEPS,
       GR_MOVES, GR_INPUT, GR_STAGES, GR_BREATH, GR_MAP }; /* NOTES shares GR_ROLL for steps and recorded events; GR_MOVES: an 8-track build's bar moves */

typedef struct {
    const char *title;
    uint8_t fam, scope, graph;
    uint8_t id[4];               /* param ids; 0xFF = empty slot */
} page_t;
#include "oracle_pages.c"       /* ORACLE's pages: its patch as values (or_page_desc, or_page_put) */

#define G_TRK_SEND 0xFDu
#define G_TRK_RECQ 0xFEu                                 /* a global page's column that is the selected track's P_RECQ */
static const page_t PAGES[] = {
    {"FX 1", FAM_FX, SC_TRACK, GR_NONE, {P_FXTYPE, P_FXMIX, P_FXRATE, P_FXCHAR}},
    {"FX 2", FAM_FX, SC_TRACK, GR_NONE, {P_FX2TYPE, P_FX2MIX, P_FX2RATE, P_FX2CHAR}},
    {"FX 3", FAM_FX, SC_TRACK, GR_NONE, {P_FX3TYPE, P_FX3MIX, P_FX3RATE, P_FX3CHAR}},
    {"FX SEND", FAM_FX, SC_GLOBAL, GR_NONE, {G_TRK_SEND, G_FXRETURN, G_FXMODE, 0xFF}},
    {"FX SENDS", FAM_FX, SC_TRACK, GR_NONE, {P_FXSEND, P_FXSEND2, P_FXSEND3, 0xFF}},
#if TESS_INPUT
    {"INPUT", FAM_FX, SC_TRACK, GR_INPUT, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: the audio input into the track, LEVEL
                                                                     * FROM (cord.c cord_in_add) */
#endif
    {"SEND FX 1", FAM_FX, SC_GLOBAL, GR_NONE, {G_MFXTYPE, G_MFXMIX, G_MFXRATE, G_MFXCHAR}},
    {"SEND FX 2", FAM_FX, SC_GLOBAL, GR_NONE, {G_MFX2TYPE, G_MFX2MIX, G_MFX2RATE, G_MFX2CHAR}},
    {"SEND FX 3", FAM_FX, SC_GLOBAL, GR_NONE, {G_MFX3TYPE, G_MFX3MIX, G_MFX3RATE, G_MFX3CHAR}},
    {"ENV", FAM_ENV, SC_TRACK, GR_ADSR, {P_ATK, P_DEC, P_SUS, P_REL}},
#if TESSERA_MIDI_ONLY
    {"ENV CC", FAM_ENV, SC_TRACK, GR_NONE, {P_ECC, P_EDEPTH, P_EBASE, P_MSMOOTH}},   /* (midi_out.c tm_mod_tick; SMOOTH
                                                                                     * the track's, LFO CC's too) */
#else
    {"ENV DEST", FAM_ENV, SC_TRACK, GR_NONE, {P_ED_FLT, P_ED_PIT, P_ED_SHP, 0xFF}},
#endif   /* the former fourth slot: SEQ > TEMPO's QNT */
    /* Tessera: MODS first (where everything is routed), then the sources; LFO DEST, the fixed routes, last */
    {"MODS", FAM_LFO, SC_GLOBAL, GR_CORDS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: the cords (cord.c, ui_cords.c), MOD's
                                                                     * place (MOD hidden: ui.c page_visible) */
    {"MATRIX", FAM_LFO, SC_GLOBAL, GR_MATRIX, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: the mods track by track (ui_matrix.c) */
    {"LFO", FAM_LFO, SC_TRACK, GR_LFO, {P_LRATE, P_LWAVE, P_LPHASE, P_LFADE}},
    {"LFO 2", FAM_LFO, SC_TRACK, GR_LFO, {P_LSYNC, P_LTRIG, P_LPOL, 0xFF}},
    {"MOD", FAM_LFO, SC_TRACK, GR_MOD, {P_M1SRC, 0xFF, P_M1DST, P_M1AMT}},   /* hidden (ui.c): MODS has the routes; kept so the
                                                                      * pages after it keep their numbers */
    {"ORGANIC", FAM_LFO, SC_TRACK, GR_ORGANIC, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: SLOTH SPEED, OCHD RATE (organic.c) */
#if TESS_STAGES
    {"STAGES", FAM_LFO, SC_GLOBAL, GR_STAGES, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: MODS > STAGES' 3..8 values, a stage
                                                                         * EVERY so long (cord.c stg_at) */
#endif
#if TESS_BREATH
    {"BREATH", FAM_LFO, SC_GLOBAL, GR_BREATH, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: MODS > BREATH's LEN, IN, HOLD, DEPTH
                                                                         * (cord.c br_src) */
#endif
#if TESSERA_MIDI_ONLY
    {"LFO CC", FAM_LFO, SC_TRACK, GR_NONE, {P_LCC, P_LDEPTH, P_LBASE, P_MSMOOTH}},
#else
    {"LFO DEST", FAM_LFO, SC_TRACK, GR_NONE, {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP}},
#endif
    {"SCALES", FAM_SCL, SC_TRACK, GR_SCALE_PICKER, {0xFF, P_SCALE, P_ROOT, P_QUANT}},
    {"SCL", FAM_SCL, SC_TRACK, GR_SCALE, {P_ROOT, 0xFF, P_QUANT, P_TRANS}}, /* K2: scale favorite */
    {"KEY", FAM_SCL, SC_GLOBAL, GR_KEYLINK, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: KEY LINK, a row of SCL's list */
    {"CHORD", FAM_SCL, SC_TRACK, GR_CHORD, {P_CHRD, P_VOIC, 0xFF, 0xFF}},   /* SCL again: the chord keys (chord.c);
                                                                          * Tessera MIDI's SPREAD, BASS (page_tx) */
    {"MPC", FAM_SCL, SC_TRACK, GR_NONE, {P_MPCDEG, 0xFF, 0xFF, 0xFF}},   /* the degree of pad H02: a row of SCL's list
                                                                          * (QNT MPC only), not a page of its own */
    {"EDIT 1", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E0, P_E1, P_E2, P_E3}},
    {"EDIT 2", FAM_EDIT, SC_ENGINE, GR_NONE, {P_E4, P_E5, P_E6, P_E7}},
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
    {"ECHO", FAM_EDIT, SC_TRACK, GR_NONE, {P_MECHO, P_METIME, P_MEFADE, P_MEPIT}},   /* an EXT track's MIDI FX in place */
    {"FEEL", FAM_EDIT, SC_TRACK, GR_NONE, {P_MSTRUM, P_MSDIR, P_MVEL, P_MHUMAN}},  /* of its sound (ui.c mfx_page) */
    {"VELOCITY", FAM_EDIT, SC_TRACK, GR_NONE, {P_MVMIN, P_MVMAX, P_MVCURVE, 0xFF}},
    {"PITCH", FAM_EDIT, SC_TRACK, GR_NONE, {P_MDBL, P_MDVEL, P_MRLO, P_MRHI}},
    {"TIMING", FAM_EDIT, SC_TRACK, GR_NONE, {P_MNUDGE, P_MSCURVE, 0xFF, 0xFF}},   /* NUDGE, STRUM CURVE */
    {"CHANNELS", FAM_EDIT, SC_TMTX, GR_NONE, {TXID_CH_RR, TXID_CH_RRN, 0xFF, 0xFF}},   /* its routing (TX_* ids: pid.c
                                                         * page_tx; midi_out.c mo_route, mo_prog_tick, mo_mdcc, mo_gate) */
    {"SPLIT", FAM_EDIT, SC_TMTX, GR_NONE, {TXID_RT_SPLO, TXID_RT_SPHI, TXID_RT_SPCH, 0xFF}},
    {"VEL LAYER", FAM_EDIT, SC_TMTX, GR_NONE, {TXID_RT_VLAT, TXID_RT_VLCH, 0xFF, 0xFF}},
    {"PROGRAM", FAM_EDIT, SC_TMTX, GR_NONE, {TXID_RT_PROG, TXID_RT_BANKM, TXID_RT_BANKL, 0xFF}},
    {"PROG ABC", FAM_EDIT, SC_TMTX, GR_NONE, {TXID_RT_PROGA, TXID_RT_PROGA + 1u, TXID_RT_PROGA + 2u, 0xFF}},   /* (a FORM
                                                         * section's: form_chain.c fc_pc_tick) */
    {"MODULAR", FAM_EDIT, SC_TMTX, GR_NONE, {TXID_MD_ACC, TXID_MD_SLIDE, TXID_MD_GATE, 0xFF}},
#endif
    {"DRUM SOUND",FAM_EDIT,SC_DRUM,GR_NONE,{0,1,2,3}},
    {"DRUM MIX",FAM_EDIT,SC_DRUM,GR_NONE,{0,4,255,255}},
    /* FM6 only (page_visible): the patch as the DX7 has it, its operators (PRESETS picks one), the functions; its
     * STORE after VOICE, last (Theo 2026-11-26) */
    {"ALGO", FAM_EDIT, SC_FM6, GR_NONE, {FP_ALG, FP_FB, FP_OKS, FP_TRNSP}},
    {"FREQ", FAM_EDIT, SC_FMOP, GR_NONE, {FP_FC, FP_FF, FP_DET, FP_MODE}},
    {"OUT", FAM_EDIT, SC_FMOP, GR_NONE, {FP_OL, FP_KVS, FP_AMS, FP_OP}},
    {"EG RATE", FAM_EDIT, SC_FMOP, GR_FMEG, {FP_R1, FP_R1 + 1, FP_R1 + 2, FP_R1 + 3}},
    {"EG LVL", FAM_EDIT, SC_FMOP, GR_FMEG, {FP_L1, FP_L1 + 1, FP_L1 + 2, FP_L1 + 3}},
    {"SCALE", FAM_EDIT, SC_FMOP, GR_NONE, {FP_BP, FP_LD, FP_RD, FP_RS}},
    {"CURVE", FAM_EDIT, SC_FMOP, GR_NONE, {FP_LC, FP_RC, 0xFF, 0xFF}},
    {"PITCH EG", FAM_EDIT, SC_FM6, GR_FMPEG, {FP_PR1, FP_PR1 + 1, FP_PR1 + 2, FP_PR1 + 3}},
    {"PITCH LV", FAM_EDIT, SC_FM6, GR_FMPEG, {FP_PL1, FP_PL1 + 1, FP_PL1 + 2, FP_PL1 + 3}},
    {"FM LFO", FAM_EDIT, SC_FM6, GR_NONE, {FP_LFW, FP_LFS, FP_LFD, FP_LKS}},
    {"FM LFO 2", FAM_EDIT, SC_FM6, GR_NONE, {FP_LPMD, FP_LAMD, FP_LPMS, 0xFF}},
    /* the FM6 function settings (a DX7's function mode, the track's own: saved with the project) */
    {"FM BEND", FAM_EDIT, SC_FM6, GR_NONE, {FP_SIZE + FN_PBUP, FP_SIZE + FN_PBDN, FP_SIZE + FN_PBSTEP, FP_SIZE + FN_VNORM}},
    {"FM PORTA", FAM_EDIT, SC_FM6, GR_NONE, {FP_SIZE + FN_PMODE, FP_SIZE + FN_PTIME, FP_SIZE + FN_GLISS, FP_SIZE + FN_ENGINE}},
    {"FM WH/FT", FAM_EDIT, SC_FM6, GR_NONE, {FP_SIZE + FN_MWR, FP_SIZE + FN_MWA, FP_SIZE + FN_FCR, FP_SIZE + FN_FCA}},
    {"FM BR/AT", FAM_EDIT, SC_FM6, GR_NONE, {FP_SIZE + FN_BCR, FP_SIZE + FN_BCA, FP_SIZE + FN_ATR, FP_SIZE + FN_ATA}},
    /* ORACLE only (page_visible): its patch. FILT ENV and AMP ENV are what ENV visits, LFO MOD and LFO ROUTE come after
     * the track's LFO pages (ui.c native_titles) */
    {"OSC A", FAM_EDIT, SC_ORACLE, GR_NONE, {OV_FREQ_A, OV_WAVE_A, OV_PW_A, OV_SYNC}},
    {"OSC B", FAM_EDIT, SC_ORACLE, GR_NONE, {OV_FREQ_B, OV_FINE_B, OV_WAVE_B, OV_PW_B}},
    {"OSC MIX", FAM_EDIT, SC_ORACLE, GR_NONE, {OV_LVL_A, OV_LVL_B, OV_NOISE, OV_B_MODE}},
    {"FILTER", FAM_EDIT, SC_ORACLE, GR_NONE, {OV_CUT, OV_RES, OV_ENV, OV_KEY}},
    {"POLY MOD", FAM_EDIT, SC_ORACLE, GR_NONE, {OV_PM_ENV, OV_PM_B, OV_PM_DEST, OV_VEL}},
    {"CHARACTER", FAM_EDIT, SC_ORACLE, GR_NONE, {OV_MODEL, OV_VINTAGE, OV_GLIDE, 0xFF}},
    {"FILT ENV", FAM_EDIT, SC_ORACLE, GR_ADSR, {OV_FA, OV_FD, OV_FS, OV_FR}},
    {"AMP ENV", FAM_EDIT, SC_ORACLE, GR_ADSR, {OV_AA, OV_AD, OV_AS, OV_AR}},
    {"LFO MOD", FAM_EDIT, SC_ORACLE, GR_NONE, {OV_RATE, OV_AMT, OV_LWAVE, OV_NMIX}},
    {"LFO ROUTE", FAM_EDIT, SC_ORACLE, GR_NONE, {OV_L_PITCH, OV_L_PW, OV_L_FILT, 0xFF}},
#if MELODEE_PHASE
    /* PHASE only, with EG SPLIT (ui.c page_visible): the envelopes of DCW 1, DCW 2, DCA 2 and DCO (PTCH) in the track parameters
     * FM4 once had (eng_phase.c), their depths */
    {"DCW1 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL}},
    {"DCW2 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL}},
    {"DCA2 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, P_FM3_REL}},
    {"PTCH ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL}},
    {"ENV LVLS", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM1_LEVEL, P_FM2_LEVEL, P_FM3_LEVEL, P_FM4_LEVEL}},
#endif
    {"OP1 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL}},
    {"OP2 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM2_ATK, P_FM2_DEC, P_FM2_SUS, P_FM2_REL}},
    {"OP3 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM3_ATK, P_FM3_DEC, P_FM3_SUS, P_FM3_REL}},
    {"OP4 ENV", FAM_EDIT, SC_TRACK, GR_ADSR, {P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL}},
    {"OP LEVEL", FAM_EDIT, SC_TRACK, GR_NONE, {P_FM1_LEVEL, P_FM2_LEVEL, P_FM3_LEVEL, P_FM4_LEVEL}},
    {"LANES", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN0, P_LN1, P_LN2, P_LN3}},
    {"LANES 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_LN4, P_LN5, P_LN6, P_LN7}},
#if TESSERA_MIDI_ONLY                                   /* (no GLD / GLMOD: the synth's own glide, on LEGATO's overlaps) */
    {"VOICE", FAM_EDIT, SC_TRACK, GR_NONE, {P_VOICE, P_MBEND, 0xFF, P_PRIO}},
    {"HOME KNOBS", FAM_EDIT, SC_TMKNOBS, GR_NONE, {0, 1, 2, 3}},   /* Tessera MIDI: what HOME's four knobs do */
#else
    {"VOICE", FAM_EDIT, SC_TRACK, GR_NONE, {P_VOICE, P_GLIDE, P_GLMODE, P_PRIO}},
#endif
    {"VOICE 2", FAM_EDIT, SC_TRACK, GR_NONE, {P_ALLOC, P_DETUNE, P_PAN, P_MUTE}},
    {"VOICE 3", FAM_EDIT, SC_TRACK, GR_NONE, {P_SPRD, 0xFF, 0xFF, 0xFF}},
    {"STORE", FAM_EDIT, SC_FM6, GR_FMSTORE, {0, 1, 2, 3}},   /* FM6 only: SLOT STORE SEND INIT (ui_input.c act_do); the
                                                          * EDIT pages' last, as the map's Store row */
    /* GLO (review 2026-11-13; LANDSCAPE moved 2026-11-14): the pages to play with first (MIXER, PERF: their keys
     * are the GLO layer's, ui_layer.c mixer_live), then the long form from the smallest element to the biggest
     * (ENTRIES changes once a phrase, CHAIN the sections, PIECE plans the whole piece and drives the others),
     * LANDSCAPE last (its own keys stay live wherever it sits), the device's setup after (SYSTEM, MIDI IN, MIDI OUT).
     * Only the order of this table: the parameters keep their IDs, projects and settings read the same */
    {"MIXER", FAM_GLO, SC_TRK, GR_TRK, {0, 1, 2, 3}},   /* KNOB k track k's LEVEL, OCT- held its PAN; the keys mute,
                                                        * solo, FILL, TAP (ui_input.c tracks_edit) */
    {"PERF", FAM_GLO, SC_GLOBAL, GR_PERF, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: MACRO 1..4, the project's cord sources
                                                                   * (cord.c CS_MACRO1; the Mono look only) */
#if TESSERA_MIDI_ONLY                                   /* (after PERF: the hands-on pages together, MIXER PERF SCENES) */
    {"SCENES", FAM_GLO, SC_TMTX, GR_NONE, {TXID_SC_A, TXID_SC_B, TXID_SC_X, TXID_SC_F}},   /* A, B, XFADE, FOLLOW
                                                                         * (scene.c) */
#endif
    {"ENTRIES", FAM_GLO, SC_GLOBAL, GR_ENTRIES, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: ENTRIES DWELL STYLE FADE; OCT+
                                                                           * held each track's ROLE (entries.c) */
#if CORE_TRACKS > 4                                     /* (tessera.h's TESSERA_TRACKS: not yet defined here) */
    {"MOVES", FAM_GLO, SC_GLOBAL, GR_MOVES, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera, 8 tracks: the bar moves, a letter's
                                                                       * bars of the phrase out per track (entries.c) */
#endif
    {"CHAIN", FAM_GLO, SC_GLOBAL, GR_CHAIN, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: the project's FORM PHRASE WANDER; OCT+
                                                                       * held the REPEATs (form_chain.c) */
    {"PIECE", FAM_GLO, SC_GLOBAL, GR_PIECE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: LENGTH SHAPE PEAK / COUNT END; OCT+ /
                                                                       * OCT- held USER's levels (planner.c) */
#if TESS_MAP
    {"MAP", FAM_GLO, SC_GLOBAL, GR_MAP, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera MIDI: the piece worked out from its
                                                                   * settings, edited at a cursor (ui_map.c) */
#endif
    {"LANDSCAPE", FAM_GLO, SC_GLOBAL, GR_LAND, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: rain on water, played by the
                                                                         * music (ui_land.c; the Mono look only) */
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
    {"SCENES", FAM_GLO, SC_TMTX, GR_NONE, {TXID_SC_A, TXID_SC_B, TXID_SC_X, TESS_LFORM ? TXID_SC_F : 0xFF}},   /* A, B,
                                                         * XFADE: every track's mix and the MACROs (scene.c), on every
                                                         * track; FOLLOW */
#endif
    {"SYSTEM", FAM_GLO, SC_GLOBAL, GR_NONE, {MELODEE_VOICE_BUDGET ? G_BUDGET : 0xFF, G_INFO, G_A4, G_TUNE}},   /* the voices and the CPU they cost,
                                                                               * the tuning (ui_mono.c mo_pic_system) */
    {"MIDI IN", FAM_GLO, SC_GLOBAL, GR_NONE, {G_MIDI, G_DRUMCH, G_ROUTE, G_CLOCK}},   /* what comes in: the port, DRUM's
                                                                                   * channel, ROUT, the clock
                                                                                   * (ui_mono.c mo_pic_midiin) */
    {"MIDI OUT", FAM_GLO, SC_GLOBAL, GR_MIDICH, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: KNOB k track k's channel (midi_out.c) */
#if TESS_OXI && !TESSERA_MIDI_ONLY
    {"KEY TRNS", FAM_GLO, SC_GLOBAL, GR_NONE, {G_KTRNIN, G_KTRN, G_KRUN, 0xFF}},   /* Cosmati, the Daisy: a keyboard
                                                         * transposes the tracks (midi_control.c, seq.c), the project's */
#endif
#if TESSERA_MIDI_ONLY
    {"THRU", FAM_GLO, SC_GLOBAL, GR_NONE, {G_THRU, G_THRUFROM, G_THRUPASS, G_THRUCH}},   /* MIDI IN out again (midi_control.c) */
    {"KEY TRNS", FAM_GLO, SC_GLOBAL, GR_NONE, {G_KTRNIN, G_KTRN, G_KRUN, 0xFF}},   /* a keyboard transposes the tracks
                                                         * (midi_control.c, midi_out.c) */
    {"DEVICES", FAM_GLO, SC_GLOBAL, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* the USB host's DEV 1..4: KNOB k port k's
                                                         * device (midi_out.c tm_dev_knob, ui_mono.c mo_pic_devs) */
    {"CLOCK", FAM_GLO, SC_GLOBAL, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* NOTES OUT, CLOCK OUT, CLOCK TO, CC IN: the
                                                         * device's (the menu's rows until tm14, ui_menu.c tm_clk_knob) */
    {"AUDIO CLK", FAM_GLO, SC_GLOBAL, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* RATE, RIGHT, WIDTH, INV: clock pulses
                                                         * on the headphone jack (midi_out.c ac_knob; the device's, saved: settings_persist.c) */
    {"MONITOR", FAM_GLO, SC_GLOBAL, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* the last MIDI in and out (midi_out.c mon,
                                                                       * ui_mono.c mo_pic_mon) */
    {"ECHO", FAM_GLO, SC_TRACK, GR_NONE, {P_MECHO, P_METIME, P_MEFADE, P_MEPIT}},   /* Tessera MIDI: the FX button's */
    {"FEEL", FAM_GLO, SC_TRACK, GR_NONE, {P_MSTRUM, P_MSDIR, P_MVEL, P_MHUMAN}},  /* (ui.c tm_midi_pages) */
    {"VELOCITY", FAM_GLO, SC_TRACK, GR_NONE, {P_MVMIN, P_MVMAX, P_MVCURVE, 0xFF}},
    {"PITCH", FAM_GLO, SC_TRACK, GR_NONE, {P_MDBL, P_MDVEL, P_MRLO, P_MRHI}},
    {"NUDGE", FAM_GLO, SC_TRACK, GR_NONE, {P_MNUDGE, P_MCLKN, P_MSCURVE, 0xFF}},   /* (not TIMING: ARP's has that name) */
    {"CHANNELS", FAM_GLO, SC_TMTX, GR_NONE, {TXID_CH_RR, TXID_CH_RRN, TXID_CH_BASSCH, TXID_MIDI_CH}},   /* (TX_* ids: midi_out.c mo_route) */
    {"ROUTE", FAM_GLO, SC_TMTX, GR_NONE, {TXID_RT_PORT, TXID_RT_SPLO, TXID_RT_SPHI, TXID_RT_SPCH}},   /* PORT, SPLIT; OCT-
                                                         * held: VEL AT, VEL CH (pid.c page_tx; midi_out.c mo_route) */
    {"PROGRAM", FAM_GLO, SC_TMTX, GR_NONE, {TXID_RT_PROG, TXID_RT_BANKM, TXID_RT_BANKL, TXID_TPL}},   /* OCT- held: PROGRAM A,
                                                         * B, C (midi_out.c mo_prog_tick, form_chain.c fc_pc_tick);
                                                         * DEVICE: the track's device template (tpl.c) */
    {"PC SEQ", FAM_GLO, SC_TMTX, GR_NONE, {TXID_PC_STEPS, TXID_PC_EVERY, 0xFF, 0xFF}},   /* STEPS, EVERY; STEP, PROG: the
                                                         * step's program (pid.c page_tx PG_PCSTEP; midi_out.c pcs_note) */
    {"MODULAR", FAM_GLO, SC_TMTX, GR_NONE, {TXID_MD_ACC, TXID_MD_SLIDE, TXID_MD_FINE, TXID_MD_GATE}},   /* ACC CC, SLIDE CC,
                                                         * FINE (midi_out.c mo_mdcc, mo_centre) */
    {"CROW", FAM_GLO, SC_TMTX, GR_NONE, {TXID_CR_OUT, TXID_CR_MODE, TXID_CR_SRC, TXID_CR_SLEW}},   /* crow's outputs (the
                                                         * project's; OCT- held: RANGE, TRANSPOSE, REF: pid.c page_tx) */
    {"CROW IN", FAM_GLO, SC_TMTX, GR_NONE, {TXID_CR_IN1, TXID_CR_IN2, 0xFF, 0xFF}},   /* its inputs (crow.c) */
    {"CROW II", FAM_GLO, SC_TMTX, GR_NONE, {TXID_II, TXID_II, 0xFF, 0xFF}},   /* JF / W/ on its ii bus: the track's TO,
                                                         * the project's NOTES (crow.c; pid.c page_tx) */
    {"TUNER", FAM_GLO, SC_GLOBAL, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* OUT, AUTO, TRIM, STRETCH: an output tuned by
                                                         * crow's input 1 (crow.c tn; ui_input.c tm_tuner_knob) */
    {"LOOPBACK", FAM_GLO, SC_GLOBAL, GR_NONE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* the timing measured, MIDI OUT into MIDI IN
                                                                         * (midi_out.c lb_*, ui_mono.c mo_pic_loop) */
#endif
    {"PRESETS", FAM_SAVE, SC_GLOBAL, GR_BROWSE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* browser: KNOB 1 LIST, 2 / PRESETS the sounds */
    {"USER", FAM_SAVE, SC_GLOBAL, GR_USER, {0xFF, 0xFF, 0xFF, 0xFF}},       /* user presets: SLOT LOAD ERASE SAVE */
    {"PROJECT", FAM_SAVE, SC_GLOBAL, GR_SLOTS, {G_SLOT, G_BOOT, G_LOAD, G_SAVE}},
    /* GEN, ARP's tap: the note generators, the arpeggiator last; PATTERN stays in SEQ for the step sequencer,
     * upstream's knobs (LEN DIV SWING GATE) again: FEEL, which stood in for them, gone */
    {"GEN", FAM_GEN, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}},   /* Tessera: MODE and the engine's
                                                                                 * three, as on PATTERN */
#if TESS_CH_CARDS
    {"CHORDS", FAM_GEN, SC_TRACK, GR_CHCARDS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* a CHORD track, PROG USER: its chords */
#endif
#if TESS_CH_NOTES
    {"STEPS", FAM_GEN, SC_TRACK, GR_CHSTEPS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* CHORD MOVE BY STEPS: a transpose a strike */
#endif
    {"NOTES", FAM_SEQ, SC_STEP, GR_ROLL, {0, 1, 2, 3}},   /* (STEP, ARP: right after GEN, Theo 2026-10-31) */
    {"DRUM HIT",FAM_SEQ,SC_DRUMHIT,GR_DRUMHIT,{0,1,2,3}},   /* (a DRUM track: beside NOTES, its grid) */
#if TESSERA_MIDI_ONLY
    {"LANE", FAM_SEQ, SC_TMTX, GR_NONE, {TXID_DL_NOTE, TXID_DL_CH, TXID_DL_LEN, TXID_DL_DIV}},   /* a DRUM track's lane, the
                                                         * black keys pick it (drum_lanes.c, dl_page) */
    {"LANE+", FAM_SEQ, SC_TMTX, GR_NONE, {TXID_DL_EUCL, TXID_DL_ROT, TXID_DL_CHANCE, TXID_DL_RATCH}},   /* OCT- held:
                                                         * COND, NUDGE (pid.c page_tx) */
#elif TESS_DLANES
    {"LANE", FAM_SEQ, SC_TMTX, GR_NONE, {TXID_DL_LEN, TXID_DL_DIV, TXID_DL_EUCL, TXID_DL_ROT}},   /* (Cosmati's, the
                                                         * Daisy's: no MIDI OUT NOTE, CH, NUDGE) */
    {"LANE+", FAM_SEQ, SC_TMTX, GR_NONE, {TXID_DL_CHANCE, TXID_DL_RATCH, TXID_DL_COND, 0xFF}},
#endif
    {"EVOLVE", FAM_GEN, SC_TRACK, GR_EVOLVE, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: LOCK EVERY AMOUNT SEED (tessera_evolve_knob) */
    {"FORM", FAM_GEN, SC_TRACK, GR_FORM, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: FORM CONTRAST CLEAR (tessera_form_knob) */
    {"TWEAK", FAM_GEN, SC_TRACK, GR_TWEAK, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: SHIFT DROP HUMAN FOLLOW (tessera_tweak_knob) */
    {"TWEAK 2", FAM_GEN, SC_TRACK, GR_TWEAK2, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: BRANCH TO LOGIC COND (tessera_tweak2_knob) */
    {"LENGTH", FAM_GEN, SC_TRACK, GR_NOTELEN, {0xFF, 0xFF, 0xFF, P_SGATE}},   /* Tessera: NOTE LENGTH's MODE LEN KEYS
                                                                             * (tessera_len_knob), STEP's GATE */
    {"TIMING", FAM_GEN, SC_TRACK, GR_TIMING, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: SUB's RATCH CHANCE (seq_sub.c) */
    {"ENERGY", FAM_GEN, SC_TRACK, GR_ENERGY, {0xFF, 0xFF, 0xFF, 0xFF}},   /* Tessera: the project's ARC RESTS (energy.c) */
    {"ARP", FAM_GEN, SC_TRACK, GR_ARP, {P_AMODE, P_ARATE, P_AOCT, P_AGATE}},
    {"ARP 2", FAM_GEN, SC_TRACK, GR_NONE, {P_ASWING, P_APROB, P_AHOLD, P_AORDER}},
#if TESS_ARP_X                                          /* (after ARP 2: ui.c arp2_page takes the first) */
    {"ARP+", FAM_GEN, SC_TMTX, GR_NONE, {TXID_AR_OCTM, TXID_AR_RESTART, TXID_AR_SRC, TXID_AR_LEN}},   /* the arp's own */
    {"ARP SEQ", FAM_GEN, SC_TMTX, GR_NONE, {TXID_AR_STEP, TXID_AR_NOTE, TXID_AR_RATCH, TXID_AR_ACC}},   /* its steps;
                                                         * OCT- held: LEN, the step's GATE (pid.c page_tx) */
#endif
    {"PATTERN", FAM_SEQ, SC_TRACK, GR_STEPS, {P_SLEN, P_SDIV, P_SSWING, P_SGATE}},
    /* TEMPO: the project's, saved with it; QNT: the selected track's (TIMING's, folded in); GROOVE: midi_out.c
     * mo_groove (Tessera MIDI), seq_sub.c oxi_groove_* (Cosmati, the Daisy) */
#if TESS_OXI
    {"TEMPO", FAM_SEQ, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_TRK_RECQ, G_GROOVE}},
#else
    {"TEMPO", FAM_SEQ, SC_GLOBAL, GR_NONE, {G_BPM, G_SWING, G_TRK_RECQ, 0xFF}},
#endif
    {"PATTERNS", FAM_SEQ, SC_GLOBAL, GR_PATGRID, {0xFF, 0xFF, 0xFF, 0xFF}},   /* the 4 x 8 grid: KNOB k track k's (ui_stage.c) */
    {"SONG", FAM_SEQ, SC_GLOBAL, GR_SONG, {0xFF, 0xFF, 0xFF, 0xFF}},
    {"MOTION", FAM_SEQ, SC_TRACK, GR_MOTION, {0xFF, 0xFF, 0xFF, 0xFF}},
#if TESS_HAS_POINTER
    {"SETTINGS", FAM_GLO, SC_GLOBAL, GR_SETTINGS, {0xFF, 0xFF, 0xFF, 0xFF}},   /* a front end's sections: SETUP's first
                                                         * page, the menu's list (HOME held opens it too; ui.c cs_pages) */
#endif
};
#define NPAGES (sizeof(PAGES) / sizeof(PAGES[0]))

/* FM6's pages: the value in column slot (a copy in fm6_cell) and its descriptor; 0 = none (not an FM6 track) */
static const param_desc_t *fm6_page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = pg->id[slot], tr = song.sel % NTRK;
    const uint8_t *v = fm6_patch[tr];
    const param_desc_t *d;
    *valp = 0;
    if (id == 0xFFu || TSEL->eng_req != ENGI_FM6)
        return 0;
    if (pg->graph == GR_FMSTORE) {
        fm6_cell[slot] = (int16_t)(slot ? 0 : fm6_bslot + 1u);
        d = &FM6_SD[slot & 3u];
    } else if (pg->scope == SC_FMOP) {
        uint32_t k = 5u - fm6_opsel % 6u;               /* the patch keeps the sixth operator first */
        fm6_cell[slot] = (int16_t)(id == FP_OP ? (fm6_on[tr] >> k) & 1u : v[k * FP_OP + id]);
        d = &FM6_OPD[id];
    } else if (id >= FP_SIZE) {
        fm6_cell[slot] = fm6_fn[tr][(id - FP_SIZE) % FM6_NFN];
        d = &FM6_FD[(id - FP_SIZE) % FM6_NFN];
    } else if (id >= FP_PR1 && id < FP_NAME) {
        fm6_cell[slot] = v[id];
        d = &FM6_GD[id - FP_PR1];
    } else {
        return 0;
    }
    *valp = &fm6_cell[slot];
    return d;
}

/* .. and a new value there, into the patch (an edit: the sounding notes follow), the switches or the functions */
static void fm6_page_put(const page_t *pg, uint32_t slot, int32_t val)
{
    uint32_t id = pg->id[slot], tr = song.sel % NTRK;
    uint8_t v[FP_SIZE + 1u];
    if (pg->graph == GR_FMSTORE) {
        if (!slot)
            fm6_bslot = (uint8_t)(val - 1);
        return;
    }
    memcpy(v, fm6_patch[tr], FP_SIZE);
    if (pg->scope == SC_FMOP) {
        uint32_t k = 5u - fm6_opsel % 6u;
        if (id == FP_OP) {
            fm6_on[tr] = (uint8_t)(val ? fm6_on[tr] | 1u << k : fm6_on[tr] & ~(1u << k));
            return;
        }
        v[k * FP_OP + id] = (uint8_t)val;
    } else if (id >= FP_SIZE) {
        fm6_fn_set(tr, (id - FP_SIZE) % FM6_NFN, val);   /* (the track's: saved with the project) */
        return;
    } else {
        v[id] = (uint8_t)val;
    }
    fm6_put_patch(tr, v, 0);
}

#if TESSERA_MIDI_ONLY
/* HOME's knob (SC_TMHOME) or HOME KNOBS' column (SC_TMKNOBS); 0 on HOME: a GEN knob (not a parameter of its own:
 * ui.c tm_gen_cap) */
static const param_desc_t *tmk_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    static param_desc_t d[4];
    static char name[4][8];
    uint32_t k = slot & 3u, what = tmk_what(TSEL, k);
    *valp = &tmk_cell[k];
    if (pg->scope == SC_TMKNOBS) {
        static const char *const KNOB[4] = {"KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"};
        d[k] = (param_desc_t){KNOB[k], F_TMKNOB, 1, TMK_MAX, 1, 0, 0};
        tmk_cell[k] = (int16_t)what;
        return &d[k];
    }
    if (what == TMK_GATE) {
        *valp = &TSEL->p[P_SGATE];
        return track_desc(TSEL, P_SGATE);
    }
    if (what == TMK_XFADE) {                            /* (the project's: ui_input.c edit_param sets it) */
        d[k] = (param_desc_t){"XFADE", F_INT, 0, 127, 0, 0, 0};
        tmk_cell[k] = (int16_t)*sc_xfade();
        return &d[k];
    }
    if (what >= TMK_GENA) {
        *valp = 0;
        return 0;
    }
    if (!tmk_tpl_name(name[k], what)) {                 /* (a device template's control: its name) */
        str_cpy(name[k], "CC ", 8);
        fmt_int(name[k] + 3, (int32_t)what);
    }
    d[k] = (param_desc_t){name[k], F_INT, 0, 127, 64, 0, 0};
    tmk_cell[k] = (int16_t)tmk_value(TSEL, k);
    return &d[k];
}
#endif

static int gen_pattern_page(const page_t *pg);   /* ui.c */
/* GEN on a STEP or ARP track is its pattern page too (PATTERN hidden there, Theo 2026-10-31): MODE, LEN, DIV, GATE;
 * SWING on the pattern's sheet (OCT+ held) */
static const uint8_t GEN_PATTERN_ID[4] = {P_SLEN, P_SLEN, P_SDIV, P_SGATE};
static uint32_t page_id(const page_t *pg, uint32_t slot)
{
    return gen_pattern_page(pg) ? GEN_PATTERN_ID[slot & 3u] : pg->id[slot & 3u];
}
#if TESS_MIDI_FX
/* Tessera MIDI (and Cosmati's EXT track pages): a page's column that is one of Tessera's own settings (TX_*, the
 * selected track's), else 0xFF (pid.c page_tx). page_desc shows a copy of it (tmx_cell), ui_input.c edit_param writes
 * it back */
#if TESSERA_MIDI_ONLY
#define PG_NOTX 0x100u                                  /* (page_tx: none of Tessera's own; 0xFF is TX_II_NOTES) */
#define PG_CRSET 0x101u                                 /* (CROW, OCT- held: SET, an action of crow.c's, no parameter) */
#define PG_PCSTEP 0x102u                                /* (PC SEQ: the step KNOB 4 sets, tessera.pcs_sel; no parameter) */
#define PG_PCPROG 0x103u                                /* (.. and its PROG, tessera.pcs[].prog; no parameter of its own) */
#else
#define PG_NOTX 0xFFu
#endif
#define PG_ARIV 0x104u                                  /* (ARP SEQ, OCT- held, KNOB 3: the arp's INTERVAL, tessera.ar_iv;
                                                         * no parameter: pid.c ariv_cell_desc) */
static uint32_t page_tx(const page_t *pg, uint32_t slot);
#if TESS_DLANES
/* SEQ > LANE, LANE+: a drum lane's pages (the lane tessera.dl_sel, ui.lane, picks) */
#if TESSERA_MIDI_ONLY
static int dl_page(const page_t *pg) { return pg->scope == SC_TMTX && (pg->id[0] == TXID_DL_NOTE || pg->id[0] == TXID_DL_EUCL); }
#else
static int dl_page(const page_t *pg) { return pg->scope == SC_TMTX && (pg->id[0] == TXID_DL_LEN || pg->id[0] == TXID_DL_CHANCE); }
#endif
#endif
#if TESS_ARP_X
/* ARP+, ARP SEQ: the arp's pages (an ARP track's, beside ARP) */
static int ar_page(const page_t *pg) { return pg->scope == SC_TMTX && (pg->id[0] == TXID_AR_OCTM || pg->id[0] == TXID_AR_STEP); }
#endif
static const param_desc_t *page_tx_desc(uint32_t x, uint32_t slot, int16_t **valp);   /* (pid.c) */
static int16_t tmx_cell[4];
#endif
static const param_desc_t *page_desc(const page_t *pg, uint32_t slot, int16_t **valp)
{
    uint32_t id = page_id(pg, slot);
#if TESSERA_MIDI_ONLY
    if (pg->scope == SC_TMHOME || pg->scope == SC_TMKNOBS)
        return tmk_desc(pg, slot, valp);
    if ((id = page_tx(pg, slot)) != PG_NOTX)
        return page_tx_desc(id, slot, valp);
    if (pg->scope == SC_TMTX) { *valp = 0; return 0; }   /* (an empty column: none of the track's own) */
    id = page_id(pg, slot);
#elif TESS_MIDI_FX
    if ((id = page_tx(pg, slot)) != PG_NOTX)
        return page_tx_desc(id, slot, valp);
    if (pg->scope == SC_TMTX) { *valp = 0; return 0; }
    id = page_id(pg, slot);
#endif
    if (pg->scope == SC_ORACLE)
        return or_page_desc(pg, slot, valp);
    if ((pg->scope == SC_FM6 || pg->scope == SC_FMOP) && !MELODEE_FM6) { *valp = 0; return 0; }   /* (left out) */
    if (pg->scope == SC_FM6 || pg->scope == SC_FMOP)
        return fm6_page_desc(pg, slot, valp);
    if(pg->scope==SC_DRUM || pg->scope==SC_DRUMHIT){*valp=0;return 0;}
    if (id == 0xFFu) {
        *valp = 0;
        return 0;
    }
    if (pg->scope == SC_STEP || pg->scope == SC_TRK) {
        *valp = 0;
        return 0;
    }
    if(id==G_TRK_SEND || (pg->scope==SC_TRACK && id==P_FXSEND)){
        static param_desc_t d;*valp=&TSEL->p[P_FXSEND];d=*track_desc(TSEL,P_FXSEND);
        if(song.g[G_FXMODE])d.label="SEND 1";return &d;
    }
    if (id == G_TRK_RECQ) {                          /* (TEMPO's QNT: the selected track's recording quantise) */
        *valp = &TSEL->p[P_RECQ];
        return track_desc(TSEL, P_RECQ);
    }
    if (pg->scope == SC_GLOBAL && id == G_BOOT) {
        boot_cell = settings_boot_last ? (int16_t)BOOT_LAST : settings_boot;   /* (a copy: ui_input.c edit_param writes it back) */
        *valp = &boot_cell;
        return global_desc(id);
    }
    if (pg->scope == SC_GLOBAL && id == G_A4) {
        *valp = &tuning_a4;
        return global_desc(id);
    }
    if (pg->scope == SC_GLOBAL && id == G_BUDGET) {
        *valp = &settings_budget;
        return global_desc(id);
    }
    if (pg->scope == SC_GLOBAL && id == G_DRUMCH) {
        drumch_cell = settings_drumch;                   /* (as BOOT) */
        *valp = &drumch_cell;
        return global_desc(id);
    }
    if (pg->scope == SC_GLOBAL) {
        *valp = &song.g[id];
        return global_desc(id);
    }
    *valp = &TSEL->p[id];
    return track_desc(TSEL, id);
}
/* the value in column slot of a page, as page_desc has it (0: none): what a picture of the page draws */
static int32_t page_value(const page_t *pg, uint32_t slot)
{
    int16_t *vp;
    const param_desc_t *d = page_desc(pg, slot, &vp);
    return d && vp ? *vp : 0;
}
