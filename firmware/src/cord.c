/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Cords (cord.h): the destinations. GATE, SWING, GLIDE and ARP's RATE GATE OCT are read by the sequencer and at its
 * note-ons, outside the block: CK_SEQ moves them around seq_advance too. Left out on purpose:
 *   UNISON DETUNE, VOICE MODE ..: read at a note-on (voice_alloc, mono_play), before the block's modulation
 *   an insert's or a send effect's TYPE, FX MODE: a choice, not an amount
 *   ARP MODE, PATTERN, SCALE ..: a choice, read by the sequencer
 *   TEMPO and the other globals: one value for every track, a cord's amount would be every track's
 *   MODE, FORM, EVERY, ROLL, FOLLOW: a choice or a restart, not an amount to move by
 * tests/cord_test.c keeps the codes against tests/cord_dests.txt (frozen). */
#include "cord.h"

#define V_(c, md, n, f) {c, CK_VOICE, md, PID_NONE, n CD_FULL(f)}
#define B_(c, p, n, f) {c, CK_BLOCK, 0, PID_TRACK(p), n CD_FULL(f)}
#define S_(c, x, n, f) {c, CK_STEP, 0, PID_TESS(x), n CD_FULL(f)}
#define G_(c, g, n, f) {c, CK_GLOBAL, 0, PID_GLOBAL(g), n CD_FULL(f)}
#define Q_(c, p, n, f) {c, CK_SEQ, 0, PID_TRACK(p), n CD_FULL(f)}
#define M_(k) [CD_M1_AMT + k - 1] = {CD_M1_AMT + k - 1, CK_CORD, 0, PID_NONE, "M" #k " AMT" \
                                     CD_FULL("MOD " #k "'s AMOUNT (a fixed mod's OFFSET), turned by another mod")}
static const cord_dest_t CORD_DESTS[CD_N] = {
    [CD_OFF] = {CD_OFF, CK_VOICE, 0, PID_NONE, "--" CD_FULL("nothing")},
    [CD_PITCH] = V_(CD_PITCH, MD_PITCH, "PITCH", "the pitch of each voice: 100 % at a full source is an octave"),
    [CD_CUTOFF] = V_(CD_CUTOFF, MD_CUT, "CUTOFF", "the filter (or the engine's brightness) of each voice"),
    [CD_SHAPE] = V_(CD_SHAPE, MD_SHP, "SHAPE", "the engine's SHAPE of each voice, as ENV DEST SHP moves it"),
    [CD_GAIN] = V_(CD_GAIN, MD_AMP, "GAIN", "each voice's loudness: up opens it from silence, down closes it"),
    [CD_LEVEL] = B_(CD_LEVEL, P_LEVEL, "LEVEL", "the track's level in the mix"),
    [CD_PAN] = B_(CD_PAN, P_PAN, "PAN", "the track's place left to right"),
    [CD_SPREAD] = B_(CD_SPREAD, P_SPRD, "SPREAD", "the stereo spread of the track's voices"),
    [CD_ATTACK] = B_(CD_ATTACK, P_ATK, "ATTACK", "the envelope's attack time"),
    [CD_DECAY] = B_(CD_DECAY, P_DEC, "DECAY", "the envelope's decay time"),
    [CD_SUSTAIN] = B_(CD_SUSTAIN, P_SUS, "SUSTAIN", "the envelope's sustain level"),
    [CD_RELEASE] = B_(CD_RELEASE, P_REL, "RELEASE", "the envelope's release time"),
    [CD_ENV_FLT] = B_(CD_ENV_FLT, P_ED_FLT, "ENV FLT", "how far the envelope moves the filter"),
    [CD_ENV_PIT] = B_(CD_ENV_PIT, P_ED_PIT, "ENV PIT", "how far the envelope moves the pitch"),
    [CD_ENV_SHP] = B_(CD_ENV_SHP, P_ED_SHP, "ENV SHP", "how far the envelope moves SHAPE"),
    [CD_LFO_RATE] = B_(CD_LFO_RATE, P_LRATE, "LFO RTE", "the track LFO's speed"),
    [CD_LFO_DEPTH] = {CD_LFO_DEPTH, CK_DEPTH, MD_DEPTH, PID_NONE, "LFO DEP" CD_FULL("the track LFO's depth, wherever it goes")},
    [CD_LFO_PIT] = B_(CD_LFO_PIT, P_LD_PIT, "LFO PIT", "how far the LFO moves the pitch (vibrato)"),
    [CD_LFO_FLT] = B_(CD_LFO_FLT, P_LD_FLT, "LFO FLT", "how far the LFO moves the filter"),
    [CD_LFO_SHP] = B_(CD_LFO_SHP, P_LD_SHP, "LFO SHP", "how far the LFO moves SHAPE"),
    [CD_LFO_AMP] = B_(CD_LFO_AMP, P_LD_AMP, "LFO AMP", "how far the LFO moves the level (tremolo)"),
    [CD_FX_SEND] = B_(CD_FX_SEND, P_FXSEND, "FX SEND", "how much of the track goes to the effects"),
    [CD_E1] = B_(CD_E1, P_E0, "E1", "the engine's first parameter (its name: the track's engine)"),
    [CD_E2] = B_(CD_E2, P_E1, "E2", "the engine's second parameter"),
    [CD_E3] = B_(CD_E3, P_E2, "E3", "the engine's third parameter"),
    [CD_E4] = B_(CD_E4, P_E3, "E4", "the engine's fourth parameter"),
    [CD_E5] = B_(CD_E5, P_E4, "E5", "the engine's fifth parameter"),
    [CD_E6] = B_(CD_E6, P_E5, "E6", "the engine's sixth parameter"),
    [CD_E7] = B_(CD_E7, P_E6, "E7", "the engine's seventh parameter"),
    [CD_E8] = B_(CD_E8, P_E7, "E8", "the engine's eighth parameter"),
    [CD_TUR_PROB] = S_(CD_TUR_PROB, TX_TUR_PROB, "T PROB", "Turing's PROB: how often its loop changes"),
    [CD_TUR_LEN] = S_(CD_TUR_LEN, TX_TUR_LEN, "T LEN", "Turing's loop length"),
    [CD_EUC_PULSES] = S_(CD_EUC_PULSES, TX_EUC_PULSES, "E PULSE", "Euclid's hits: more or fewer"),
    [CD_EUC_ROT] = S_(CD_EUC_ROT, TX_EUC_ROT, "E ROT", "Euclid's rotation"),
    [CD_MKV_LEAP] = S_(CD_MKV_LEAP, TX_MKV_LEAP, "M LEAP", "Markov's LEAP: how far its notes jump"),
    [CD_MKV_DENS] = S_(CD_MKV_DENS, TX_MKV_DENS, "M DENS", "Markov's density: how many steps play"),
    [CD_MRP_POS] = S_(CD_MRP_POS, TX_MRP_POS, "MP POS", "Morph's blend from rhythm A to B"),
    [CD_TW_SHIFT] = S_(CD_TW_SHIFT, TX_TW_SHIFT, "SHIFT", "TWEAK's SHIFT: transposes the generator's notes"),
    [CD_TW_DROP] = S_(CD_TW_DROP, TX_TW_DROP, "DROP", "TWEAK's DROP: the chance a hit is left out"),
    [CD_TW_HUMAN] = S_(CD_TW_HUMAN, TX_TW_HUMAN, "HUMAN", "TWEAK's HUMAN: velocity and gate variation"),
    [CD_EV_AMOUNT] = S_(CD_EV_AMOUNT, TX_EV_AMOUNT, "EV AMT", "EVOLVE's AMOUNT: how much each mutation changes"),
    [CD_FM_CONTRAST] = S_(CD_FM_CONTRAST, TX_FM_CONTRAST, "CONTR", "FORM's CONTRAST: how different a new section is"),
    [CD_GRD_X] = S_(CD_GRD_X, TX_GRD_X, "AT X", "Atlas' X: across its map of drum patterns"),
    [CD_GRD_Y] = S_(CD_GRD_Y, TX_GRD_Y, "AT Y", "Atlas' Y: down its map of drum patterns"),
    [CD_GRD_DENS] = S_(CD_GRD_DENS, TX_GRD_DENS, "AT DENS", "Atlas' density: how full its parts are"),
    [CD_BNC_SPEED] = S_(CD_BNC_SPEED, TX_BNC_SPEED, "B SPEED", "Bounce's speed: how far the balls move a step"),
    [CD_BNC_ANGLE] = S_(CD_BNC_ANGLE, TX_BNC_ANGLE, "B ANGLE", "Bounce's angle: the balls' paths (FALL: the wind)"),
    [CD_AWK_PROB] = S_(CD_AWK_PROB, TX_AWK_PROB, "A PROB", "Awake's PROB: the chance a note plays"),
    [CD_TW_BRANCH] = S_(CD_TW_BRANCH, TX_TW_BRANCH, "BRANCH", "TWEAK 2's BRANCH: the chance a hit plays on track TO"),
    [CD_QD_PROB] = S_(CD_QD_PROB, TX_QD_PROB, "Q PROB", "Quad's PROB: the chance a cell plays"),
    [CD_CS_Y] = S_(CD_CS_Y, TX_CS_Y, "C Y", "Constellation's Y: the crosshair's height (AUTO OFF)"),
    [CD_CS_SIZE] = S_(CD_CS_SIZE, TX_CS_SIZE, "C SIZE", "Constellation's SIZE: how far from the crosshair a star is caught"),
    [CD_CS_DENS] = S_(CD_CS_DENS, TX_CS_DENS, "C DENS", "Constellation's DENS: how many stars the sky holds"),
    [CD_SR_START] = S_(CD_SR_START, TX_SR_START, "S START", "Series' START: where in the infinity series it plays"),
    [CD_CS_AUTO] = S_(CD_CS_AUTO, TX_CS_AUTO, "C AUTO", "Constellation's AUTO: who steers the ship (OFF, a wander, SEEK)"),
    [CD_CH_PROG] = S_(CD_CH_PROG, TX_CH_PROG, "CH PROG", "Chord's PROG: which progression its chords follow"),
    [CD_GRD_KICK] = S_(CD_GRD_KICK, TX_GRD_KICK, "AT KICK", "Atlas' KICK: how much of its density the kick gets"),
    [CD_GRD_SNR] = S_(CD_GRD_SNR, TX_GRD_SNR, "AT SNR", "Atlas' SNR: how much of its density the snare gets"),
    [CD_GRD_HAT] = S_(CD_GRD_HAT, TX_GRD_HAT, "AT HAT", "Atlas' HAT: how much of its density the hat gets"),
    [CD_GRD_TOMS] = S_(CD_GRD_TOMS, TX_GRD_TOMS, "AT TOMS", "Atlas' TOMS: how many of the near misses play the tom"),
    [CD_AN_VARY] = S_(CD_AN_VARY, TX_AN_VARY, "AN VARY", "Answer's VARY: how much each answer changes the phrase"),
    [CD_SUB_HUMAN] = S_(CD_SUB_HUMAN, TX_SUB_HUMAN, "H TIME", "TIMING's HUMAN: how late a step may play"),
    [CD_FX1_MIX] = B_(CD_FX1_MIX, P_FXMIX, "FX1 MIX", "the track's FX 1: how much of the effect is heard"),
    [CD_FX1_RATE] = B_(CD_FX1_RATE, P_FXRATE, "FX1 RTE", "the track's FX 1 RATE (ECHO: its TIME, gliding; ROOM, REVERB: SIZE)"),
    [CD_FX1_CHAR] = B_(CD_FX1_CHAR, P_FXCHAR, "FX1 CHR", "the track's FX 1 fourth knob (DEPTH, REPEAT, DECAY ..: the effect's)"),
    [CD_FX2_MIX] = B_(CD_FX2_MIX, P_FX2MIX, "FX2 MIX", "the track's FX 2: how much of the effect is heard"),
    [CD_FX2_RATE] = B_(CD_FX2_RATE, P_FX2RATE, "FX2 RTE", "the track's FX 2 RATE (ECHO: its TIME, gliding; ROOM, REVERB: SIZE)"),
    [CD_FX2_CHAR] = B_(CD_FX2_CHAR, P_FX2CHAR, "FX2 CHR", "the track's FX 2 fourth knob (DEPTH, REPEAT, DECAY ..: the effect's)"),
    [CD_FX3_MIX] = B_(CD_FX3_MIX, P_FX3MIX, "FX3 MIX", "the track's FX 3: how much of the effect is heard"),
    [CD_FX3_RATE] = B_(CD_FX3_RATE, P_FX3RATE, "FX3 RTE", "the track's FX 3 RATE (ECHO: its TIME, gliding; ROOM, REVERB: SIZE)"),
    [CD_FX3_CHAR] = B_(CD_FX3_CHAR, P_FX3CHAR, "FX3 CHR", "the track's FX 3 fourth knob (DEPTH, REPEAT, DECAY ..: the effect's)"),
    [CD_FX_SEND2] = B_(CD_FX_SEND2, P_FXSEND2, "SEND 2", "how much of the track goes to SEND FX 2 (FX MODE SPLIT)"),
    [CD_FX_SEND3] = B_(CD_FX_SEND3, P_FXSEND3, "SEND 3", "how much of the track goes to SEND FX 3 (FX MODE SPLIT)"),
    [CD_SF1_MIX] = G_(CD_SF1_MIX, G_MFXMIX, "SF1 MIX", "SEND FX 1's MIX, for every track (the project's)"),
    [CD_SF1_RATE] = G_(CD_SF1_RATE, G_MFXRATE, "SF1 RTE", "SEND FX 1's RATE (ECHO: its TIME, gliding; ROOM, REVERB: SIZE)"),
    [CD_SF1_CHAR] = G_(CD_SF1_CHAR, G_MFXCHAR, "SF1 CHR", "SEND FX 1's fourth knob (DEPTH, REPEAT, DECAY ..: the effect's)"),
    [CD_SF2_MIX] = G_(CD_SF2_MIX, G_MFX2MIX, "SF2 MIX", "SEND FX 2's MIX, for every track (the project's)"),
    [CD_SF2_RATE] = G_(CD_SF2_RATE, G_MFX2RATE, "SF2 RTE", "SEND FX 2's RATE (ECHO: its TIME, gliding; ROOM, REVERB: SIZE)"),
    [CD_SF2_CHAR] = G_(CD_SF2_CHAR, G_MFX2CHAR, "SF2 CHR", "SEND FX 2's fourth knob (DEPTH, REPEAT, DECAY ..: the effect's)"),
    [CD_SF3_MIX] = G_(CD_SF3_MIX, G_MFX3MIX, "SF3 MIX", "SEND FX 3's MIX, for every track (the project's)"),
    [CD_SF3_RATE] = G_(CD_SF3_RATE, G_MFX3RATE, "SF3 RTE", "SEND FX 3's RATE (ECHO: its TIME, gliding; ROOM, REVERB: SIZE)"),
    [CD_SF3_CHAR] = G_(CD_SF3_CHAR, G_MFX3CHAR, "SF3 CHR", "SEND FX 3's fourth knob (DEPTH, REPEAT, DECAY ..: the effect's)"),
    [CD_FX_RETURN] = G_(CD_FX_RETURN, G_FXRETURN, "RETURN", "the send effects' RETURN: how loud they come back, for every track"),
    M_(1), M_(2), M_(3), M_(4), M_(5), M_(6), M_(7), M_(8), M_(9), M_(10), M_(11), M_(12), M_(13), M_(14), M_(15), M_(16),
    [CD_FILL] = {CD_FILL, CK_FILL, 0, PID_NONE, "FILL" CD_FULL("the project's FILL (steps set to FILL / NOT FILL), held while the move is past half")},
    [CD_TEMPO] = {CD_TEMPO, CK_TEMPO, 0, PID_NONE, "TEMPO" CD_FULL("the project's tempo on CLK INT: a full move up doubles it, down halves it (BPM stays as set)")},
    [CD_CC] = {CD_CC, CK_CC, 0, PID_NONE, "CC" CD_FULL("a MIDI CC out on the track's MIDI OUT channel, its number set with OCT- held and KNOB 3")},
    [CD_SUB_SPLIT] = S_(CD_SUB_SPLIT, TX_SUB_SPLIT, "SPLIT", "TIMING's SPLIT: the chance a step plays at half its division"),
    [CD_SEQ_DIR] = S_(CD_SEQ_DIR, TX_SEQ_DIR, "DIR", "the STEP pattern's DIR, stepped: FWD BACK PEND FOLD RAND DRUNK from the pattern's own"),
    [CD_PLAY] = {CD_PLAY, CK_PLAY, 0, PID_NONE, "PLAY" CD_FULL("whether the track's notes sound: while its mods together are at half or more; under it the track plays on unheard (it still leads, as MUTE)")},
    [CD_MOD_DEPTH] = {CD_MOD_DEPTH, CK_MDEPTH, 0, PID_NONE, "MOD DEP" CD_FULL("the project's MOD DEPTH (GLO > PERF's sheet): how much of every mod's move plays, 0..100 %; a MACRO onto it at -100 % turns the patch dry")},
    [CD_BUS_A] = {CD_BUS_A, CK_BUS, 0, PID_NONE, "BUS A" CD_FULL("the project's MIX bus A: its mods combined by its MODE (SUM MAX MIN DIFF), slewed by its LAG, read back by the source BUS A")},
    [CD_CLOCK] = {CD_CLOCK, CK_CLOCK, 0, PID_NONE, "CLOCK" CD_FULL("steps the track's generator on each edge of the source, in place of its DIV (a GATE cord: OFFSET the threshold, a GATE source counts hits); AMOUNT is the division, 100 % every edge, 50 % every second, 33 % every third; negative: the gate closing")},
    [CD_BUS_B] = {CD_BUS_B, CK_BUS, 0, PID_NONE, "BUS B" CD_FULL("the project's MIX bus B: its mods combined by its MODE (SUM MAX MIN DIFF), slewed by its LAG, read back by the source BUS B")},
#if TESS_BUS_CD
    [CD_BUS_C] = {CD_BUS_C, CK_BUS, 0, PID_NONE, "BUS C" CD_FULL("the project's MIX bus C (Cosmati): as BUS A, read back by the source BUS C")},
    [CD_BUS_D] = {CD_BUS_D, CK_BUS, 0, PID_NONE, "BUS D" CD_FULL("the project's MIX bus D (Cosmati): as BUS A, read back by the source BUS D")},
#endif
    [CD_CH_STRUM] = S_(CD_CH_STRUM, TX_CH_STRUM, "STRUM", "CHORD's STRUM: how many ms apart a chord's notes start, at each strike"),
    [CD_CH_SDIR] = S_(CD_CH_SDIR, TX_CH_SDIR, "STR DIR", "CHORD's strum DIR, stepped: UP DOWN ALT from the track's own"),
    [CD_SUB_RATCH] = S_(CD_SUB_RATCH, TX_SUB_RATCH, "RATCH", "TIMING's RATCH: how many times a generator step's notes play, x1 .. x8"),
    [CD_SUB_CHANCE] = S_(CD_SUB_CHANCE, TX_SUB_CHANCE, "R CHANC", "TIMING's CHANCE: how often a step ratchets"),
    [CD_SGATE] = Q_(CD_SGATE, P_SGATE, "GATE", "the track's step GATE: how long its notes hold, a generator's and a STEP pattern's"),
    [CD_NL_LEN] = S_(CD_NL_LEN, TX_NL_LEN, "N LEN", "NOTE LENGTH's LEN, stepped: FIXED's length, from a 32nd note to a bar"),
    [CD_EV_LOCK] = S_(CD_EV_LOCK, TX_EV_LOCK, "LOCK", "EVOLVE's LOCK: how much of a generator's phrase stays (Turing: PROB turned round; Atlas: CHAOS)"),
    [CD_VELO] = {CD_VELO, CK_VEL, 0, PID_NONE, "VELO" CD_FULL("the velocity of the track's notes, at each note-on: 100 % at a full source is the whole 1..127")},
    [CD_SSWING] = Q_(CD_SSWING, P_SSWING, "SWING", "the track's SWING: its even steps later, its odd ones sooner"),
    [CD_GLIDE] = Q_(CD_GLIDE, P_GLIDE, "GLIDE", "the track's GLIDE: at the sequencer's note-ons and its speed in the sound (a live key's note-on: as set)"),
    [CD_SD_GRAVITY] = S_(CD_SD_GRAVITY, TX_SD_GRAVITY, "GRAVITY", "GRAVITY: the pull of a generator's phrase back home"),
    [CD_FM_DEVELOP] = S_(CD_FM_DEVELOP, TX_FM_DEVELOP, "DEVELOP", "FORM's DEVELOP: how far a section varies each time FORM comes back to it"),
    [CD_AN_ECHO] = S_(CD_AN_ECHO, TX_AN_ECHO, "AN ECHO", "ANSWER's ECHO: the chance a note it plays comes back once more"),
    [CD_AN_SHIFT] = S_(CD_AN_SHIFT, TX_AN_SHIFT, "AN SHFT", "ANSWER's SHIFT: how many scale degrees up or down an answer may move"),
    [CD_AN_SPACE] = S_(CD_AN_SPACE, TX_AN_SPACE, "AN SPCE", "ANSWER's SPACE: the rest before each answer"),
    [CD_CH_BREATH] = S_(CD_CH_BREATH, TX_CH_BREATH, "BREATH", "CHORD's BREATH (HIT HOLD): how its voices are struck again, softer"),
    [CD_ACC_LIMIT] = S_(CD_ACC_LIMIT, TX_ACC_LIMIT, "ACC LIM", "a STEP track's ACCUM LIMIT: how far a step's Accumulate climbs, in scale degrees"),
    [CD_ORG_SPEED] = S_(CD_ORG_SPEED, TX_ORG_SPEED, "TIDE SP", "TIDE's SPEED: how fast the track's TIDE 1, 2, 3 drift"),
    [CD_ORG_RATE] = S_(CD_ORG_RATE, TX_ORG_RATE, "SWRM RT", "SWARM's RATE: how fast the track's eight SWARM LFOs run"),
    [CD_ARATE] = Q_(CD_ARATE, P_ARATE, "ARP RTE", "ARP's RATE, stepped through the divisions"),
    [CD_AGATE] = Q_(CD_AGATE, P_AGATE, "ARP GTE", "ARP's GATE: how long its notes hold"),
#if TESSERA_MIDI_ONLY
    [CD_AOCT] = Q_(CD_AOCT, P_AOCT, "ARP OCT", "ARP's OCT: over how many octaves it runs, 1..8"),
#else
    [CD_AOCT] = Q_(CD_AOCT, P_AOCT, "ARP OCT", "ARP's OCT: over how many octaves it runs, 1..4"),
#endif
#if TESS_LFO_SLOPE
    [CD_LFO_RST] = {CD_LFO_RST, CK_LRST, 0, PID_NONE, "LFO RST" CD_FULL("starts the track's LFO again from its cycle's start as the move rises past half: a gate (EOC, IN, GATE) fires a SLOPE, with TRIG ONCE an envelope")},
#endif
#if TESSERA_MIDI_ONLY
#define II_(d, n, h) [d] = {d, CK_II, 0, PID_NONE, n CD_FULL(h ", over crow's ii bus: -5..5 V as the mods move it both ways, 0..5 V one way")}
    II_(CD_JF_RUN, "JF RUN", "Just Friends' RUN (its RUN mode on while a mod goes here)"),
    II_(CD_WS_CURVE, "W/CURVE", "W/ synth's CURVE: square, triangle, sine"),
    II_(CD_WS_RAMP, "W/RAMP", "W/ synth's RAMP: the wave's symmetry, ramp to saw"),
    II_(CD_WS_FMI, "W/FM", "W/ synth's FM INDEX"),
    II_(CD_WS_FME, "W/FMENV", "W/ synth's FM ENV: how much the vactrol moves the FM INDEX"),
    II_(CD_WS_LPGT, "W/LPG", "W/ synth's LPG TIME: drones to blips"),
    II_(CD_WS_LPGS, "W/SYMM", "W/ synth's LPG SYMMETRY: a fast attack to long swells"),
#undef II_
#endif
};
#undef V_
#undef B_
#undef S_
#undef G_
#undef Q_
#undef M_

const cord_dest_t *cord_dest(uint32_t code)
{
    return code < CD_N && CORD_DESTS[code].name ? &CORD_DESTS[code] : 0;
}

/* whether a mod onto destination code does anything in this build (the MODS list and the FX-held shortcut offer only
 * these; a saved one stays as it is). Tessera MIDI: no voices and no track render, so not the voices' (PITCH ..),
 * the ones the render reads (LEVEL, PAN, the envelope's and LFO's knobs, the engine's, the effects'), LFO DEPTH, the
 * send effects', nor GLIDE (no slide goes out over MIDI) */
#if TESSERA_MIDI_ONLY
static int cord_dest_live(uint32_t code)
{
    const cord_dest_t *d = cord_dest(code);
    return d && d->kind != CK_VOICE && d->kind != CK_BLOCK && d->kind != CK_DEPTH && d->kind != CK_GLOBAL &&
           code != CD_GLIDE;
}
#else
#define cord_dest_live(code) (cord_dest(code) != 0)
#endif

/* ------------------------------------------------------------ sources --- */
_Static_assert(CS_LFO == MS_LFO && CS_SLEW == MS_SLEW && CS_EXPR == MS_EXPR, "CS_LFO .. CS_SLEW == mod.c's MS_*");
static const char *const CORD_SRC_NAME[CS_N] = {"--", "LFO", "ENV", "VEL", "KEY", "RAND", "MODW", "AT", "EXPR", "S&H",
                                                "SLEW", "GATE", "NOTE", "CV", "DRIFT", "TIDE 1", "TIDE 3",
                                                "TIDE 2", "SWARM 1", "SWARM 2", "SWARM 3", "SWARM 4", "SWARM 5", "SWARM 6",
                                                "SWARM 7", "SWARM 8", "ENERGY", "MACRO 1",
                                                "MACRO 2", "MACRO 3", "MACRO 4", "BUS A", "BUS B", "EOC", "IN",
#if TESS_MPE
                                                "SLIDE",
#endif
#if TESS_BUS_CD
                                                [CS_BUSC] = "BUS C", [CS_BUSD] = "BUS D",
#endif
#if TESS_LFO_SLOPE
                                                [CS_LFOQ] = "LFO 90", [CS_LFO2X] = "LFO X2",   /* (36-37 unbuilt: 0) */
#endif
#if TESSERA_MIDI_ONLY
                                                [CS_CROW1] = "CROW 1", [CS_CROW2] = "CROW 2", [CS_XFADE] = "XFADE",
#elif TESS_MIDI_FX
                                                [CS_XFADE] = "XFADE",   /* (Cosmati, the Daisy: SCENES' XFADE) */
#endif
#if TESS_LF_SRC
                                                [CS_SECTION] = "SECTION", [CS_PHRASE] = "PHRASE", [CS_PIECE] = "PIECE",
#endif
#if TESS_SIDE
                                                [CS_SIDE] = "SIDE",
#endif
#if TESS_KICK_SRC
                                                [CS_KICK] = "KICK", [CS_BUILD] = "BUILD",
#endif
#if TESS_HIT
                                                [CS_HIT] = "HIT",
#endif
#if TESS_STAGES
                                                [CS_STAGES] = "STAGES",
#endif
#if TESS_BREATH
                                                [CS_BREATH] = "BREATH",
#endif
#if TESS_HITS
                                                [CS_HITS] = "HITS", [CS_BUSY] = "BUSY",
#endif
                                                };   /* (TIDE by speed: CS_TORPOR 1, CS_INERTIA 2, CS_APATHY 3) */
const char *cord_src_name(uint32_t code) { return code < CS_N ? CORD_SRC_NAME[code] : 0; }

/* DRIFT: each track's slow wander, -1..1: a point every 2^14 audio blocks (11.9 s), the way between them eased
 * (smoothstep), the tracks apart in time and in their points. Its clock: the blocks since power-on (cord_tick) */
static uint32_t cord_blocks;
static uint32_t cord_cmask, cord_amask;                 /* (the mods of mods: below, at cord_now) */
static uint32_t cord_tmask, cord_gates, cord_fmask, cord_pmask;   /* (GATE, FILL, TEMPO: below, at cord_now) */
static void cord_amounts(void), cord_gates_tick(void), cord_fill_tick(void), cord_tempo_tick(void), cord_cc_tick(void);
#if TESSERA_MIDI_ONLY
static void cord_mix_tick(void);
#endif
static void cord_bus_tick(void), cord_clock_tick(uint32_t was);
static uint32_t cord_clmask;                            /* CLOCK: bit i, cords[i] is one (cord_clock_tick; seq.c cord_clk_trk) */
static uint8_t cord_clcnt[CORD_LIVE];                   /* ... its edges counted towards its division */
/* MIX buses (below, at cord_bus_tick): busm[b] bit i, cords[i] goes into bus b; out[b], its value now (Q15, the source
 * BUS A / B); y[b] the same, lagged, in Q23 (its fraction kept); set: A MODE, A LAG, B MODE, B LAG */
static uint32_t cord_busm[CORD_NBUS];
static int32_t cord_bus_out[CORD_NBUS], cord_bus_y[CORD_NBUS];
static uint8_t cord_bus_cfg[2u * CORD_NBUS];
#if TESS_BUS_CD
#define CORD_BUS_OF(d) ((d) >= CD_BUS_C ? 2u + (uint32_t)((d) - CD_BUS_C) : (uint32_t)((d) - CD_BUS_A))   /* (a bus's index) */
#define CORD_BUS_ANY (cord_busm[0] | cord_busm[1] | cord_busm[2] | cord_busm[3] | cord_bus_out[0] | cord_bus_out[1] | \
                      cord_bus_out[2] | cord_bus_out[3])
#define CORD_BUS_M (cord_busm[0] | cord_busm[1] | cord_busm[2] | cord_busm[3])
#else
#define CORD_BUS_OF(d) ((uint32_t)((d) - CD_BUS_A))
#define CORD_BUS_ANY (cord_busm[0] | cord_busm[1] | cord_bus_out[0] | cord_bus_out[1])
#define CORD_BUS_M (cord_busm[0] | cord_busm[1])
#endif
static uint32_t cord_ccmask;                            /* (CC OUT: bit i, cords[i] goes out as a CC; at cord_cc_tick) */
/* MOD DEPTH (cord.h cord_mdepth_get): mdmask bit i, cords[i] goes onto it; nsmask, the cords it leaves alone (onto it,
 * a mod of mods, into a bus: what they move is scaled where it lands); set, the setting (0..100); md, it now with
 * its mods (Q15, 32768 all: cord_mdepth_tick) */
static uint32_t cord_mdmask, cord_nsmask;
/* PLAY (cord.h CK_PLAY): playm[t] bit i, cords[i] goes onto track t's PLAY; shut bit t, its notes shut now */
static uint32_t cord_playm[NTRK];
static uint8_t cord_shut;
static void cord_play_tick(void);
#if TESS_LFO_SLOPE
/* LFO RST (cord.h CK_LRST): lrstm[t] bit i, cords[i] goes onto track t's LFO RST; lrst_hi bit t, its mods past half */
static uint32_t cord_lrstm[NTRK];
static uint32_t cord_lrst_hi;
static void cord_lrst_tick(void);
#endif
static uint8_t cord_mdset = 100;
#if TESSERA_MIDI_ONLY
static uint32_t cord_iim;                               /* (crow ii: bit i, cords[i] goes onto a JF / W/ setting) */
#endif
static int32_t cord_md = 32768;
static void cord_mdepth_tick(void);
#if TESS_HIT
static void cord_hit_tick(void);
#endif
void cord_tick(void)
{
    uint32_t was = cord_gates;
    cord_blocks++;
#if TESS_HIT
    cord_hit_tick();
#endif
    if (cord_mdmask || cord_mdset < 100u) cord_mdepth_tick();   /* (first: every move below scaled by it) */
    else cord_md = 32768;
    if (cord_tmask) cord_gates_tick();
    if (cord_clmask) cord_clock_tick(was);
    if (cord_cmask) cord_amounts();
    if (CORD_BUS_ANY) cord_bus_tick();                                                       /* (no cord in: to 0, */
    if (cord_fmask) cord_fill_tick();                                                        /* then nothing) */
    else seq_fill_mod = 0;
    if (cord_pmask) cord_tempo_tick();
    else seq_tempo_q12 = 4096;
    if (cord_ccmask) cord_cc_tick();
#if TESSERA_MIDI_ONLY
    cord_mix_tick();                                    /* (MIXER's LEVEL and PAN out as CC 7 and 10) */
#endif
    if (cord_playm[0] | cord_playm[1] | cord_playm[2] | cord_playm[3]) cord_play_tick();
    else cord_shut = 0;
#if TESS_LFO_SLOPE
    cord_lrst_tick();
#endif
    organic_tick();                                     /* (tessera.c, organic.c) */
    energy_tick();                                      /* (tessera.c, energy.c) */
}
static int32_t cord_point(uint32_t k)
{
    k = (k ^ (k >> 16)) * 0x7FEB352Du;
    k = (k ^ (k >> 15)) * 0x846CA68Bu;
    return clamp((int32_t)((k ^ (k >> 16)) & 0xFFFFu) - 32768, -32767, 32767);
}
static int32_t cord_drift(uint32_t tr)
{
    uint32_t b = cord_blocks + tr * 5101u, k = (b >> 14) + tr * 0x9E3779B9u, f = b & 16383u;
    int32_t a = cord_point(k), c = cord_point(k + 1u);
    int64_t w = ((int64_t)f * f * (3 * 16384 - 2 * (int64_t)f)) >> 28;   /* (Q14) */
    return a + (int32_t)(((int64_t)(c - a) * w) >> 14);
}

/* t's LFO -1..1 before its FADE, whatever its POL (voice.c folds POL UNI's to 0..1: unfolded back) */
static int32_t cord_lfo_raw(const track_t *t)
{
    int32_t v = t->lfo_val;
    if (t->p[P_LPOL]) v = v * 2 - 32768;
    return v > 32767 ? 32767 : v;
}
/* track tr's source s now (Q15): mod.c's (ENV: the latest note's envelope, one block late; the LFO with its FADE),
 * the generator's or the STEP pattern's (GATE, NOTE; CV the generator's only) */
#if TESSERA_MIDI_ONLY
static int32_t crow_src(uint32_t i);                    /* crow.c: crow's input i */
#endif
#if TESS_LF_SRC
/* SECTION, PHRASE, PIECE (Tessera MIDI, Cosmati, the Daisy): where the piece is now, Q15 0..32767 (form_chain.c, planner.c) */
static int32_t cord_where(uint32_t s)
{
    uint32_t bars = fc_bars(), beat = seq_beat_samples(), x, left;
    if (!song.playing) return 0;
    if (s == CS_SECTION)
        return tessera.fc_form && fchain.ok ? (int32_t)fc_letter_at(fchain.now.pos) * 16383 + (fc_letter_at(fchain.now.pos) > 1u) : 0;
    if (s == CS_PHRASE)
        return beat ? (int32_t)(((bar_n % bars * 4u + beat_n) * beat + beat_pos % beat) / (bars * 4u) * 1024u / beat * 32u) : 0;
    return tessera_piece_get(&x, &left) && x < 65536u ? (int32_t)(x >> 1) : 0;
}
#endif
#if TESS_SIDE
/* SIDE: the audio input's level, an envelope follower: the louder of its two sides, up within ~2 ms, down by ~150 ms
 * (to a third), Q15 0..32767. Fed by tess_core_side before each render, at the input's own rate */
static float side_env, side_up, side_down;
static uint32_t side_rate;
static int32_t cord_side;
#if TESS_HIT
/* HIT: an onset detector beside SIDE's follower: a fast follower (up ~1 ms, down ~20 ms) over 1.5 times a slow one
 * (up ~10 ms, down ~60 ms) and over a floor (-34 dBFS) is a hit, then none for HIT_GAP ms. Hits are counted as they come
 * in (a host's block at a time) and played out a block at a time (cord_hit_tick): 1 for HIT_ON blocks, then 0 for at
 * least HIT_OFF, so each is an edge for a CLOCK cord, at most HIT_MAX waiting */
#define HIT_GAP 40u
#define HIT_ON 4u
#define HIT_OFF 4u
#define HIT_MAX 4u
static float hit_fast, hit_slow, hit_kf[2], hit_ks[2];
static uint32_t hit_gap, hit_wait, hit_left;
static int32_t cord_hit;
static void cord_hit_tick(void)                         /* (each audio block: cord_tick) */
{
    if (hit_left) {
        if (--hit_left == HIT_OFF) cord_hit = 0;
    } else if (hit_wait) {
        hit_wait--;
        hit_left = HIT_ON + HIT_OFF;
        cord_hit = 32767;
    }
}
#endif
#if TESS_INPUT
static void cord_in_feed(const float *l, const float *r, uint32_t n, uint32_t rate);
#endif
static void cord_side_feed(const float *l, const float *r, uint32_t n, uint32_t rate)
{
    float e = side_env;
    if (rate != side_rate) {
        side_rate = rate;
        side_up = 1.0f - expf(-1.0f / (0.002f * (float)rate));
        side_down = expf(-1.0f / (0.15f * (float)rate));
#if TESS_HIT
        hit_kf[0] = 1.0f - expf(-1.0f / (0.001f * (float)rate)), hit_kf[1] = 1.0f - expf(-1.0f / (0.02f * (float)rate));
        hit_ks[0] = 1.0f - expf(-1.0f / (0.01f * (float)rate)), hit_ks[1] = 1.0f - expf(-1.0f / (0.06f * (float)rate));
#endif
    }
    for (uint32_t k = 0; k < n; k++) {
        float a = l ? fabsf(l[k]) : 0.0f, b = r ? fabsf(r[k]) : 0.0f;
        if (b > a) a = b;
        if (a > 1.0f) a = 1.0f;                         /* (a hot input: no longer a fall) */
        e = a > e ? e + (a - e) * side_up : e * side_down;
#if TESS_HIT
        hit_fast += (a - hit_fast) * hit_kf[a < hit_fast];
        hit_slow += (a - hit_slow) * hit_ks[a < hit_slow];
        if (hit_gap) hit_gap--;
        else if (hit_fast > 0.02f && hit_fast > 1.5f * hit_slow + 0.01f) {
            hit_gap = HIT_GAP * rate / 1000u;
            if (hit_wait < HIT_MAX) hit_wait++;
        }
#endif
    }
    side_env = e < 1e-9f ? 0.0f : e;                    /* (no denormals left in silence) */
    cord_side = (int32_t)(side_env >= 1.0f ? 32767.0f : side_env * 32767.0f);
#if TESS_INPUT
    cord_in_feed(l, r, n, rate);
#endif
}
#endif
#if TESS_INPUT
/* INPUT: the audio input at FS for the tracks that take it (FX > INPUT). cord_in_feed: at the input's own rate,
 * resampled (linear) into a ring of Q15 pairs; cord_in_block: a block of it, the same for every track (mix_block),
 * none waiting: silence; more than IN_KEEP waiting (the input's clock ahead of the core's): the oldest dropped */
#define IN_RING 4096u
#define IN_KEEP 1024u
static int16_t in_ring[IN_RING][2];
static uint32_t in_w, in_r, in_frac, in_on;            /* (in_frac: Q16, where the next FS sample falls after in_last) */
static float in_last[2];
static int16_t in_blk[CTL][2];
static int16_t in_q15(float x) { return (int16_t)(x >= 1.0f ? 32767.0f : x <= -1.0f ? -32767.0f : x * 32767.0f); }
static void cord_in_feed(const float *l, const float *r, uint32_t n, uint32_t rate)
{
    uint32_t step = (uint32_t)((uint64_t)rate * 65536u / FS), k;
    in_on = 0;
    for (k = 0; k < TESSERA_TRACKS; k++) in_on |= tessera.in_lvl[k];
    if (!in_on || !step) {                              /* (no track takes it: nothing kept, the ring empty) */
        in_r = in_w, in_frac = 0, in_last[0] = in_last[1] = 0.0f;
        return;
    }
    for (k = 0; k < n; k++) {
        float a = l ? l[k] : 0.0f, b = r ? r[k] : a;
        while (in_frac < 65536u) {
            float f = (float)in_frac * (1.0f / 65536.0f);
            in_ring[in_w % IN_RING][0] = in_q15(in_last[0] + (a - in_last[0]) * f);
            in_ring[in_w % IN_RING][1] = in_q15(in_last[1] + (b - in_last[1]) * f);
            in_w++;
            in_frac += step;
        }
        in_frac -= 65536u;
        in_last[0] = a, in_last[1] = b;
    }
    if (in_w - in_r > IN_KEEP) in_r = in_w - IN_KEEP;
}
static void cord_in_block(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n && i < CTL; i++)
        if (in_on && in_r != in_w) in_blk[i][0] = in_ring[in_r % IN_RING][0], in_blk[i][1] = in_ring[in_r % IN_RING][1], in_r++;
        else in_blk[i][0] = in_blk[i][1] = 0;
}
/* the input into track t's block (mono: the pair's average, or one side), at its INPUT level; 1 it took it */
static int cord_in_add(const track_t *t, int32_t *b, int32_t *spread, uint32_t n, int rendered)
{
    uint32_t tr = (uint32_t)(t - trk), i, s;
    int32_t g;
    if (tr >= TESSERA_TRACKS || !tessera.in_lvl[tr]) return 0;
    g = (int32_t)tessera.in_lvl[tr] * 258, s = tessera.in_src[tr];   /* (Q15: 127 at 1) */
    if (!rendered) {
        memset(b, 0, n * sizeof *b);
        if (spread) memset(spread, 0, n * sizeof *spread);
    }
    for (i = 0; i < n && i < CTL; i++) {
        int32_t x = s == TESS_IN_L ? in_blk[i][0] : s == TESS_IN_R ? in_blk[i][1] : (in_blk[i][0] + in_blk[i][1]) >> 1;
        x = x * g >> 15;
        b[i] += x;                                      /* (SPREAD's other signal, the voices' difference: left) */
    }
    return 1;
}
#endif
#if TESS_STAGES
/* STAGES (Elta Solar's 5-step, MODS > STAGES): the stage playing, from PLAY, one each EVERY; the stages left out
 * (TESS_STG_SKIP) close up, so 5 stages with one out is a loop of 4. Stopped: the first stage's. All out or OFF: 0 */
static uint32_t stg_at(void)                            /* (the stage playing; TESS_STG_N none: the picture's too) */
{
    uint32_t n = tessera.stg_n, on[TESS_STG_N], m = 0, i, pos, beat = seq_beat_samples();
    if (n < 3u || n > TESS_STG_N) return TESS_STG_N;
    for (i = 0; i < n; i++)
        if (tessera.stg_val[i] != TESS_STG_SKIP) on[m++] = i;
    if (!m) return TESS_STG_N;
    if (!song.playing) return on[0];
    pos = (bar_n * 4u + beat_n) * 4u + (beat ? beat_pos % beat * 4u / beat : 0u);   /* (sixteenths since PLAY) */
    return on[(pos >> (tessera.stg_every % TESS_STG_EVN)) % m];
}
static int32_t stg_src(void)
{
    uint32_t i = stg_at();
    return i < TESS_STG_N ? (int32_t)tessera.stg_val[i] * 32767 / 127 : 0;
}
#endif
#if TESS_BREATH
/* BREATH (MODS > BREATH; docs: BREATHE): an uneven breath from PLAY. Each breath is LEN bars -25..+23 %, its top 70..100 %,
 * a held top a quarter of LEN long at HOLD's chance; it rises over IN % of its length and falls over the rest, eased at
 * both ends. Each breath's dice come from track 1's SEED, so a piece breathes the same when played again. DEPTH: as
 * drawn, times ENERGY, or times a hump over the PIECE (quiet at its start and end; no PIECE running: as drawn).
 * Stopped, LEN OFF: 0. Time in sixteenths x 16 (BR_U) */
#define BR_U 16u
static const uint8_t BR_BARS[TESS_BR_LENS] = {0, 4, 8, 16, 32, 64};
static struct { uint32_t i, at, len, hold, key; uint32_t peak; } br = {0, 0, 0, 0, 0xFFFFFFFFu, 0};
static void br_set(uint32_t i, uint32_t at)             /* breath i, starting at at: its length, held top, peak */
{
    uint32_t x = (uint32_t)tessera.seed[0] * 0x9E3779B1u ^ (i + 1u) * 0x85EBCA77u ^ (uint32_t)tessera.bre_len * 0xC2B2AE3Du;
    uint32_t base = (uint32_t)BR_BARS[tessera.bre_len % TESS_BR_LENS] * 16u * BR_U;
    x ^= x >> 15, x *= 0x2C1B3C6Du, x ^= x >> 12, x *= 0x297A2D39u, x ^= x >> 15;
    br.i = i, br.at = at;
    br.len = base / 64u * (48u + (x & 31u));
    br.hold = (x >> 5) % 100u < tessera.bre_hold ? base / 4u : 0u;
    br.peak = 22937u + ((x >> 12) & 1023u) * 9830u / 1023u;
}
static uint32_t br_ease(uint32_t x)                     /* 0..32767 -> 0..32767, slow at both ends (smoothstep) */
{
    uint32_t x2 = x * x >> 15;
    return x2 * (98304u - 2u * x) >> 16;
}
static uint32_t br_shape(uint32_t t)                    /* the breath now at t into it: 0..32767 times its peak */
{
    uint32_t in = tessera.bre_in < TESS_BR_IN0 ? TESS_BR_IN0 : tessera.bre_in > TESS_BR_IN1 ? TESS_BR_IN1 : tessera.bre_in;
    uint32_t rise = br.len / 100u * in, fall = br.len - rise, v;
    if (!rise || !fall) return 0;
    if (t < rise) v = br_ease(t * 32767u / rise);
    else if (t < rise + br.hold) v = 32767u;
    else v = t - rise - br.hold >= fall ? 0u : 32767u - br_ease((t - rise - br.hold) * 32767u / fall);
    return v * br.peak >> 15;
}
static uint32_t br_now(void)                            /* where PLAY has got to, BR_U a sixteenth; the breath there */
{
    uint32_t beat = seq_beat_samples(), pos = (bar_n * 4u + beat_n) * 4u * BR_U + (beat ? beat_pos % beat * 4u * BR_U / beat : 0u);
    uint32_t key = tessera.bre_len | (uint32_t)tessera.bre_hold << 8 | (uint32_t)tessera.seed[0] << 16;
    if (key != br.key || pos < br.at) br.key = key, br_set(0, 0);
    while (br.len && pos >= br.at + br.len + br.hold) br_set(br.i + 1u, br.at + br.len + br.hold);
    return pos - br.at;
}
static int32_t br_src(void)
{
    uint32_t v, x, left;
    if (!song.playing || !tessera.bre_len || tessera.bre_len >= TESS_BR_LENS) return 0;
    v = br_shape(br_now());
    if (tessera.bre_depth == TESS_BR_ENERGY) v = v * (uint32_t)energy_now() >> 15;
    else if (tessera.bre_depth == TESS_BR_PIECE && tessera_piece_get(&x, &left) && x < 65536u)
        v = v * ((x >> 1) * (32768u - (x >> 1)) >> 13) >> 15;   /* (4p(1 - p): 0 at the ends, 1 halfway) */
    return (int32_t)(v > 32767u ? 32767u : v);
}
#endif
#if TESS_KICK_SRC || TESS_HITS
/* KICK and HITS: 1 on the hit at `at` (tess_beat_units; 0xFFFFFFFF none), down to 0 over an eighth, as (1 - x)^2 */
static int32_t cord_pump(uint32_t at)
{
    uint32_t dt = tess_beat_units() - at, f;
    if (!song.playing || at == 0xFFFFFFFFu || dt >= MIDI_BEAT_UNITS / 2u) return 0;
    f = (MIDI_BEAT_UNITS / 2u - dt) * 32767u / (MIDI_BEAT_UNITS / 2u);
    return (int32_t)(f * f / 32767u);
}
#endif
static int32_t cord_src(uint32_t s, uint32_t tr)
{
    const track_t *t = &trk[tr % NTRK];
#if TESS_STAGES
    if (s == CS_STAGES) return stg_src();
#endif
#if TESS_BREATH
    if (s == CS_BREATH) return br_src();
#endif
#if TESSERA_MIDI_ONLY
    if (s == CS_CROW1 || s == CS_CROW2) return crow_src(s - CS_CROW1);
#endif
#if TESS_LF_SRC
    if (s >= CS_SECTION && s <= CS_PIECE) return cord_where(s);
#endif
#if TESS_SIDE
    if (s == CS_SIDE) return cord_side;
#if TESS_HIT
    if (s == CS_HIT) return cord_hit;
#endif
#endif
#if TESS_KICK_SRC
    if (s == CS_KICK) return cord_pump(tessera.kick_at);
#if TESS_HITS
    if (s == CS_HITS) return cord_pump(tessera.hit_at[tr % TESSERA_TRACKS]);
    if (s == CS_BUSY) return song.playing ? (int32_t)tessera_busy(tr % TESSERA_TRACKS) : 0;
#endif
    if (s == CS_BUILD) return entries_build_src();
#endif
#if TESS_MIDI_FX
    if (s == CS_XFADE) return tessera.sc_x * 32767 / 127;
#endif
    if (s == CS_GATE)                                   /* (a STEP track's: while its step's notes or its ARP's sound) */
        return tr < TESSERA_TRACKS && (tessera.mode[tr] != TESS_ENG_OFF ? tessera.active_gate[tr] : t->seq_n || t->arp_note) ?
               32767 : 0;
    if (s == CS_NOTE)                                   /* (a STEP track's: seq.c keeps its last, 0 before its first) */
        return tr < TESSERA_TRACKS && (tessera.mode[tr] != TESS_ENG_OFF || tessera.last_note[tr]) ? mod_key(tessera.last_note[tr]) : 0;
    if (s == CS_CV)
        return tr < TESSERA_TRACKS && tessera.mode[tr] != TESS_ENG_OFF ? tessera.cv[tr] : 0;
    if (s == CS_DRIFT)
        return cord_drift(tr % NTRK);
    if (s == CS_ENERGY)
        return energy_now();
    if (s == CS_EOC)                                    /* (the LFO's cycle start: voice.c lfo_eoc, the first eighth) */
        return lfo_eoc_now(t) ? 32767 : 0;
    if (s == CS_IN)                                     /* (heard: MUTE, SOLO and Entries' level, as the mix sets it) */
        return mix_to(t, tr % NTRK) >= 32767 ? 32767 : mix_to(t, tr % NTRK);
#if TESS_MPE
    if (s == CS_SLIDE)                                  /* (the latest note's, as VEL: mod.c mod_mpe) */
        return mod_mpe(t, &t->v[t->m_vi % NVOICE], CS_SLIDE);
#endif
#if TESS_LFO_SLOPE
    if (s == CS_LFOQ || s == CS_LFO2X)                  /* (the LFO's wave at a quarter cycle on, or twice its phase:
                                                         * bipolar whatever its POL, with its FADE, as CS_LFO) */
        return mulq15(lfo_wave(t, s == CS_LFOQ ? t->lfo_ph + 0x40000000u : t->lfo_ph << 1), t->lfo_fade);
#endif
#if TESS_BUS_CD
    if (s == CS_BUSC || s == CS_BUSD)                   /* (BUS C, D: as A, B) */
        return cord_bus_out[2u + (s - CS_BUSC)];
#endif
    if (s >= CS_BUSA)                                   /* (the MIX buses, the project's: one block late) */
        return cord_bus_out[(s - CS_BUSA) & 1u];
    if (s >= CS_MACRO1)                                 /* (PERF's, the project's: 0..1) */
        return (int32_t)tessera.macro[(s - CS_MACRO1) & 3u] * 32767 / 100;
    if (s >= CS_TORPOR)
        return organic_out(tr, s - CS_TORPOR);
    if (s == CS_LFO)
        return mulq15(cord_lfo_raw(t), t->lfo_fade);
    return mod_tsrc(t, s, mulq15(t->lfo_val, t->lfo_fade));
}
/* as mod.c's MS_BIPOLAR (the LFO bipolar whatever its POL: cord_lfo_raw) */
static int cord_bipolar(uint32_t s, uint32_t tr)
{
    (void)tr;
#if TESS_LFO_SLOPE
    if (s == CS_LFOQ || s == CS_LFO2X) return 1;
#endif
#if TESS_BUS_CD
    if (s == CS_BUSC || s == CS_BUSD) return 1;
#endif
#if TESSERA_MIDI_ONLY
    if (s == CS_CROW1 || s == CS_CROW2) return 1;
#endif
    return s == CS_NOTE || s == CS_DRIFT || (s >= CS_TORPOR && s < CS_MACRO1) || s == CS_LFO || (s >= CS_BUSA && s < CS_EOC) ||
           (s < CS_GATE && MS_BIPOLAR(s));             /* (CV: 0..1) */
}

/* a cord's polarity: its source bipolar, unless UNI folds it to 0..1. For the LFO the mod's BI/UNI alone decides: the
 * LFO page's POL shapes its own DEPTH routes, not the mods */
static int cord_bip(const cord_t *c) { return (!c->uni || c->uni == CU_HOLD) && cord_bipolar(c->src, c->src_trk); }
static int cord_fold_on(const cord_t *c) { return c->uni == CU_UNI && cord_bipolar(c->src, c->src_trk); }
static int cord_gate(const cord_t *c) { return c->src && (c->uni == CU_GATE || c->dst == CD_CLOCK); }   /* (CLOCK: always) */
static int cord_gate_on(const cord_t *c);
static int32_t cord_hold_val(const cord_t *c);
static int32_t cord_fold(const cord_t *c, int32_t x) { return cord_fold_on(c) ? (x + 32768) >> 1 : x; }
/* a cord's source now, folded when UNI. A track's LFO is folded before its FADE and (own: the DEPTH gain of the track
 * the cord is on, 32767 none) its DEPTH scale it, as the LFO's own POL UNI is (voice.c): faded in or turned down, a UNI
 * mod goes to 0, not to half its amount */
/* a mod with a source and no destination yet: it moves nothing, but MODS shows its source moving (its light, its mark,
 * MOD SCOPE), so a source can be seen before it is sent somewhere (3.5-beta7); by its AMOUNT (and OFFSET) as with a
 * destination, so turning AMOUNT shows at once what the mod will send */
static int cord_src_only(const cord_t *c) { return c->src && c->dst == CD_OFF; }
static int32_t cord_val(const cord_t *c, int32_t own)
{
    if (!c->src) return 0;
    if (cord_gate(c)) return cord_gate_on(c) ? 32767 : 0;
    if (c->uni == CU_HOLD) return cord_hold_val(c);
    if (c->src == CS_LFO && cord_fold_on(c)) {
        const track_t *s = &trk[c->src_trk % NTRK];
        int32_t x = mulq15((cord_lfo_raw(s) + 32768) >> 1, s->lfo_fade);
        return own < 32767 ? mulq15(x, own) : x;
    }
    return cord_fold(c, cord_src(c->src, c->src_trk));
}

/* ------------------------------------------------------------ the cords --- */
static cord_t cords[CORD_MAX];
_Static_assert(CD_FILL == 100 && CD_TEMPO == 101 && CD_CC == 102 && CD_SUB_SPLIT == 103 && CD_SEQ_DIR == 104 &&
               CD_BUS_A == 105 && CD_BUS_B == 106 && CD_MOD_DEPTH == 107 && CD_PLAY == 108 && CD_CH_STRUM == 110 &&
               CD_SGATE == 114 && CD_VELO == 117 && CD_ACC_LIMIT == 126 && CD_AOCT == 131 && CS_MACRO4 == 30 && CS_BUSA == 31 && CS_BUSB == 32 && CS_EOC == 33 && CS_IN == 34,
               "cord codes are saved: never renumbered");
#if TESS_MPE
_Static_assert(CS_SLIDE == 35, "cord codes are saved: never renumbered");
#endif
#if TESS_BUS_CD
_Static_assert(CS_BUSC == 36 && CS_BUSD == 37 && CD_BUS_C == 132 && CD_BUS_D == 133, "cord codes are saved: never renumbered");
#endif
#if TESS_KICK_SRC
_Static_assert(CS_KICK == 47 && CS_BUILD == 48, "cord codes are saved: never renumbered (KICK, BUILD the list's last: ui_cords.c)");
#endif
#if TESS_HIT
_Static_assert(CS_HIT == 49 && CS_N == 50 + TESS_STAGES + TESS_BREATH + 2 * TESS_HITS, "cord codes are saved: never renumbered (HIT before STAGES, the list's last: ui_cords.c)");
#endif
#if TESS_STAGES
_Static_assert(CS_STAGES == 50 && CS_N == 51 + TESS_BREATH + 2 * TESS_HITS, "cord codes are saved: never renumbered (STAGES the list's last but BREATH: ui_cords.c)");
#endif
#if TESS_BREATH
_Static_assert(CS_BREATH == 51 && CS_N == 52 + 2 * TESS_HITS, "cord codes are saved: never renumbered (BREATH the project's very last: ui_cords.c)");
#endif
#if TESS_HITS
_Static_assert(CS_HITS == 52 && CS_BUSY == 53 && CS_N == 54, "cord codes are saved: never renumbered (HITS and BUSY a track's, the last of each track's: ui_cords.c)");
#endif
#if TESS_SIDE
_Static_assert(CS_SIDE == 46 && TESS_LF_SRC && CS_PIECE == 45, "cord codes are saved: never renumbered (SIDE follows PIECE: ui_cords.c)");
#endif
#if TESS_LFO_SLOPE || TESS_BUS_CD
#if TESS_LFO_SLOPE
_Static_assert(CS_LFOQ == 38 && CS_LFO2X == 39 && CD_LFO_RST == 134, "cord codes are saved: never renumbered");
#endif
#define CORD_SRC_OK(s) ((s) < CS_N && CORD_SRC_NAME[s])   /* (a gap: a code another build has: SLIDE, BUS C, D, LFO 90 ..) */
#else
#define CORD_SRC_OK(s) ((s) < CS_N)
#endif
/* CC OUT: each cord's CC number (0..119), the value it last sent (0xFF none yet) and the block it went at */
static uint8_t cord_ccn[CORD_LIVE] = {[0 ... CORD_LIVE - 1] = 1}, cord_cc_was[CORD_LIVE] = {[0 ... CORD_LIVE - 1] = 0xFF};
static uint16_t cord_cc_at[CORD_LIVE];
#if TESSERA_MIDI_ONLY
static int32_t cord_cc_sm[CORD_LIVE] = {[0 ... CORD_LIVE - 1] = -1};   /* SMOOTH's (midi_out.c tm_slew) */
/* Tessera MIDI's CC map (MODS, a CC mod, OCT- held: KNOB 2 TYPE, KNOB 3 its number, KNOB 4 its channel): what the mod
 * sends, CC (7 bits, CC 0..119), CC14 (14 bits: CC n 1..31 its coarse part, n + 32 its fine), NRPN (14 bits: 99 98
 * the number 0..16383, then 6 and 38), BEND (pitch bend, around the centre for a two-way source) or PRESS (channel
 * pressure); on the track's channel or its own (1..16). Saved after the routing in TSP_ROUTE (project_tsp.c). All
 * 0: a 7-bit CC on the track's channel, as before */
enum { CCT_CC, CCT_CC14, CCT_NRPN, CCT_BEND, CCT_PRESS, CCT_N };
static uint8_t cord_cct[CORD_MAX], cord_cch[CORD_MAX], cord_cnm[CORD_MAX];   /* TYPE, channel (0 the track's), NRPN's
                                                         * number's high 7 bits (its low: cord_ccn) */
static uint16_t cord_cc_w14[CORD_LIVE];                 /* the 14-bit value sent last */
static uint32_t cord_cc_hi(uint32_t i)                  /* the number's highest for its TYPE */
{
    return cord_cct[i] == CCT_CC14 ? 31u : cord_cct[i] == CCT_NRPN ? 16383u : cord_cct[i] >= CCT_BEND ? 0u : 119u;
}
#endif
uint32_t cord_cc_num(uint32_t i) { return i < CORD_LIVE ? cord_ccn[i] : 1u; }
void cord_cc_set(uint32_t i, uint32_t n)
{
    if (i >= CORD_LIVE) return;
    cord_ccn[i] = (uint8_t)(n > 119u ? 119u : n);
    cord_cc_was[i] = 0xFF;                              /* (the new number: its value goes out at once) */
#if TESSERA_MIDI_ONLY
    cord_cc_w14[i] = 0xFFFFu;
#endif
}
#if TESSERA_MIDI_ONLY
static uint32_t cord_cc_n14(uint32_t i) { return cord_cct[i] == CCT_NRPN ? (uint32_t)cord_cnm[i] << 7 | (cord_ccn[i] & 127u) : cord_ccn[i]; }
static void cord_cc_set14(uint32_t i, uint32_t n)       /* the number, its TYPE's range (NRPN: both halves) */
{
    if (i >= CORD_LIVE) return;
    if (n > cord_cc_hi(i)) n = cord_cc_hi(i);
    if (cord_cct[i] == CCT_CC14 && !n) n = 1;           /* (CC 0 is Bank Select) */
    cord_ccn[i] = (uint8_t)(n & 127u);
    cord_cnm[i] = (uint8_t)(cord_cct[i] == CCT_NRPN ? n >> 7 : 0u);
    cord_cc_was[i] = 0xFF;
    cord_cc_w14[i] = 0xFFFFu;
}
static void cord_cc_type(uint32_t i, uint32_t t)        /* TYPE t, the number kept where it fits */
{
    if (i >= CORD_LIVE || t >= CCT_N) return;
    uint32_t n = cord_cc_n14(i);
    cord_cct[i] = (uint8_t)t;
    cord_cc_set14(i, n);
    cord_cc_sm[i] = -1;                                 /* (SMOOTH from the new value: another scale) */
}
#endif
/* per destination track, the cords that reach it (bit i: cords[i]): mask in the audio block, smask at the step.
 * envsrc: bit t, a cord reads track t's ENV (its voices report it only with mod.c active: mod_begin keeps it on) */
static uint32_t cord_mask[NTRK], cord_smask[NTRK];
/* velm bit i: cords[i] goes onto a VELO (CK_VEL); qall, a CK_SEQ cord (cord_seq_begin; also in mask: the render's
 * GLIDE); omask bit t, a cord moves track t's TIDE SPEED or SWARM RATE (organic.c, each block) */
static cord_mask_t cord_velm, cord_qall;
static uint8_t cord_omask;
static uint8_t cord_envsrc;
/* the mods of mods (CK_CORD): cmask bit i, cords[i] is an M AMT cord; amask bit i, one turns cords[i]; now[i], cords[i]'s
 * move (its AMOUNT, a fixed cord's OFFSET) as they make it this block (cord_amounts), else as set */
static int8_t cord_now[CORD_MAX];
/* GATE (cord.h CU_GATE): tmask bit i, cords[i] is one; gates bit i, its source is over its threshold now (cord_tick).
 * fmask: the cords onto FILL (cord_tmask .. above, at cord_tick) */
/* cord_adopt: bit i, cords[i] came with track t's sound (a route of it, unedited since) and goes with it; sig the
 * sound it came with; fresh: the cords just loaded (a project's routes are the project's: kept) */
static cord_mask_t cord_adopted[NTRK];
/* HOLD (cord.h CU_HOLD): hmask bit i, cords[i] is one; hval[i], its source as its destination track's bar began */
static cord_mask_t cord_hmask;
static int16_t cord_hval[CORD_LIVE];
static uint8_t cord_hclk[CORD_LIVE];                    /* (its clock: 0 the bar, 1..4 a track's notes; cord.h) */
/* SCALE (cord.h cord_vca_mask): vmask bit i, cords[i] (a mod of mods) multiplies its target's move */
static cord_mask_t cord_vmask;
static uint32_t cord_adopt_sig[NTRK];
static uint8_t cord_fresh = 1;

/* cords[i]'s bit of a mask; a copy of a cord (not in cords[]): none */
static int cord_bit(uint32_t m, const cord_t *c)
{
    return c >= cords && c < cords + CORD_LIVE && ((m >> (uint32_t)(c - cords)) & 1u);
}
/* a cord that moves something: a destination and a move, or a mod of mods that may give it one */
static int cord_live(const cord_t *c)
{
    return c->dst != CD_OFF && (c->amount || c->offset || cord_bit(cord_amask, c)) && cord_dest(c->dst);
}
/* cord c's move now (-100..100 %): its AMOUNT with a source, its OFFSET without, as the mods of mods turn it */
static int32_t cord_amount(const cord_t *c)
{
    int32_t a = !c->src ? 0 : cord_bit(cord_amask, c) ? cord_now[c - cords] : c->amount;
    return cord_md < 32768 && !cord_bit(cord_nsmask, c) ? a * cord_md / 32768 : a;   /* (MOD DEPTH) */
}
static int32_t cord_offset(const cord_t *c)
{
    if (c->src) return cord_gate(c) ? 0 : c->offset;    /* (a GATE's OFFSET is its threshold) */
    return cord_bit(cord_amask, c) ? cord_now[c - cords] : c->offset;
}
/* a GATE's threshold (Q15, its OFFSET of the source's range: -100..100 % of a bipolar one, 0..100 % of a 0..1 one) and
 * whether it is open: over the threshold by a step (HYST) to open, at it or under to close, so a slow source near it
 * does not chatter. cords[i]: as cord_tick found it this block; a copy: now, without the memory */
#define CORD_HYST 256
static int32_t cord_thresh(const cord_t *c) { return (32768 * c->offset) / 100; }
static int cord_gate_now(const cord_t *c, int was)
{
    int32_t x = cord_src(c->src, c->src_trk), th = cord_thresh(c);
    return was ? x > th : x > th + CORD_HYST;
}
static int cord_gate_on(const cord_t *c)
{
    if (c >= cords && c < cords + CORD_LIVE) return (int)((cord_gates >> (uint32_t)(c - cords)) & 1u);
    return cord_gate_now(c, 0);
}
static __attribute__((noinline)) void cord_gates_tick(void)
{
    uint32_t m = cord_tmask, i, g = 0;
    for (i = 0; m; i++, m >>= 1)
        if ((m & 1u) && cord_gate_now(&cords[i], (int)((cord_gates >> i) & 1u))) g |= 1u << i;
    cord_gates = g;
}
static void cord_masks(void);
static int32_t cord_hold_val(const cord_t *c)
{
    return cord_bit(cord_hmask, c) ? cord_hval[c - cords] : cord_src(c->src, c->src_trk);
}
void cord_hold_bar(uint32_t tr)
{
    uint32_t m = cord_hmask, i;
    for (i = 0; m; i++, m >>= 1)
        if ((m & 1u) && !cord_hclk[i] && cords[i].dst_trk == tr) cord_hval[i] = (int16_t)cord_src(cords[i].src, cords[i].src_trk);
}
/* tessera.c tessera_hold_hit: track tr has just played a note; the HOLD mods clocked by its notes sample */
static void cord_hold_note(uint32_t tr)
{
    uint32_t m = cord_hmask, i;
    for (i = 0; m; i++, m >>= 1)
        if ((m & 1u) && cord_hclk[i] == tr + 1u) cord_hval[i] = (int16_t)cord_src(cords[i].src, cords[i].src_trk);
}
uint32_t cord_hold_clk(uint32_t i) { return i < CORD_LIVE ? cord_hclk[i] : 0u; }
void cord_hold_clk_set(uint32_t i, uint32_t v)
{
    if (i < CORD_LIVE && ((cord_hmask >> i) & 1u)) cord_hclk[i] = (uint8_t)(v > 4u ? 0u : v);
}
int cord_hold_clk_pack_at(uint8_t *out, uint32_t first)   /* (CORD_HCLK_BYTES: 16 mods, a nibble each) */
{
    uint32_t i, any = 0;
    for (i = 0; i < 16u; i += 2u) {
        uint32_t k = first + i;
        out[i / 2u] = k + 1u < CORD_LIVE ? (uint8_t)(cord_hclk[k] | cord_hclk[k + 1u] << 4) : 0u;
        any |= out[i / 2u];
    }
    return any != 0u;
}
void cord_hold_clk_load_at(const uint8_t *in, uint32_t first)
{
    for (uint32_t i = 0; i < 16u; i++) cord_hold_clk_set(first + i, (in[i / 2u] >> (4u * (i & 1u))) & 15u);
}
int cord_hold_clk_pack(uint8_t *out) { return cord_hold_clk_pack_at(out, 0); }
void cord_hold_clk_load(const uint8_t *in) { cord_hold_clk_load_at(in, 0); }
uint32_t cord_hold_mask(void) { return cord_hmask; }
void cord_hold_load(uint32_t m)
{
    uint32_t i;
    TESS_IRQ_OFF();
    for (i = 0; i < CORD_LIVE; i++)
        if (((m >> i) & 1u) && cords[i].src && cords[i].uni == CU_BI) cords[i].uni = CU_HOLD;
    cord_masks();
    TESS_IRQ_ON();
}
uint32_t cord_vca_mask(void) { return cord_vmask; }
void cord_vca_load(uint32_t m)
{
    TESS_IRQ_OFF();
    cord_vmask = (cord_mask_t)m;
    cord_masks();
    TESS_IRQ_ON();
}
int32_t cord_move(uint32_t i)
{
    const cord_t *c = cord_get(i);
    return !c ? 0 : c->src ? cord_amount(c) : cord_offset(c);
}
static void cord_masks(void)
{
    uint32_t i, t;
    for (t = 0; t < NTRK; t++) cord_mask[t] = cord_smask[t] = 0;
    cord_omask = 0;
    cord_qall = cord_velm = 0;
    cord_envsrc = 0;
    cord_gmask = 0;
    cord_cmask = cord_amask = 0;
    cord_tmask = cord_fmask = cord_pmask = cord_ccmask = 0;
    cord_busm[0] = cord_busm[1] = 0;
#if TESS_BUS_CD
    cord_busm[2] = cord_busm[3] = 0;
#endif
    cord_mdmask = 0;
#if TESSERA_MIDI_ONLY
    cord_iim = 0;
#endif
    cord_clmask = 0;
    cord_clk_trk = 0;
    memset(cord_clcnt, 0, sizeof cord_clcnt);              /* (a cord edited: its divisions count afresh) */
    for (t = 0; t < NTRK; t++) cord_playm[t] = 0;
#if TESS_LFO_SLOPE
    for (t = 0; t < NTRK; t++) cord_lrstm[t] = 0;      /* (cord_lrst_hi kept: a gate held stays held, no new edge) */
#endif
    for (i = 0, t = 0; i < CORD_LIVE; i++)              /* (HOLD: a new one samples now, not 0 until its bar) */
        if (cords[i].uni == CU_HOLD && cords[i].src) {
            if (!((cord_hmask >> i) & 1u)) cord_hval[i] = (int16_t)cord_src(cords[i].src, cords[i].src_trk);
            t |= 1u << i;
        } else
            cord_hclk[i] = 0;                           /* (not HOLD: by the bar again, when it is) */
    cord_hmask = (cord_mask_t)t;
    for (i = 0; i < CORD_LIVE; i++) {                   /* (the mods of mods first: the cords they turn are live) */
        const cord_t *c = &cords[i];
        uint32_t j = (uint32_t)c->dst - CD_M1_AMT;
        cord_now[i] = (int8_t)(c->src ? c->amount : c->offset);
        if (j >= CORD_MAMT) cord_vmask &= (cord_mask_t)~(1u << i);   /* (SCALE: only onto an M AMT) */
        if (j < CORD_MAMT && (c->amount || c->offset) && j != i &&
            !(cords[j].dst >= CD_M1_AMT && cords[j].dst <= CD_M16_AMT)) {   /* (one level: not onto an M AMT cord) */
            cord_cmask |= 1u << i;
            cord_amask |= 1u << j;
        }
    }
    for (i = 0; i < CORD_LIVE; i++) {
        const cord_t *c = &cords[i];
        uint32_t kind;
        if (c->src == CS_ENV && (cord_live(c) || cord_src_only(c)))   /* (one shown alone too: its voices report) */
            cord_envsrc |= (uint8_t)(1u << c->src_trk);
        if (!cord_live(c)) continue;
        kind = cord_dest(c->dst)->kind;
        if (cord_gate(c)) cord_tmask |= 1u << i;
        if (kind == CK_CLOCK) {                         /* (cord_clock_tick; a track with one live is clocked by it) */
            cord_clmask |= 1u << i;
            if (c->amount || cord_bit(cord_amask, c)) cord_clk_trk |= (uint8_t)(1u << c->dst_trk);
            continue;
        }
        if (kind == CK_CORD) continue;                  /* (cord_amounts: cord_cmask) */
        if (kind == CK_FILL) {                          /* (cord_fill_tick) */
            cord_fmask |= 1u << i;
            continue;
        }
        if (kind == CK_TEMPO) {                         /* (cord_tempo_tick) */
            cord_pmask |= 1u << i;
            continue;
        }
        if (kind == CK_CC) {                            /* (cord_cc_tick) */
            cord_ccmask |= 1u << i;
            continue;
        }
        if (kind == CK_BUS) {                           /* (cord_bus_tick) */
            cord_busm[CORD_BUS_OF(c->dst)] |= 1u << i;
            continue;
        }
        if (kind == CK_MDEPTH) {                        /* (cord_mdepth_tick) */
            cord_mdmask |= 1u << i;
            continue;
        }
#if TESSERA_MIDI_ONLY
        if (kind == CK_II) {                            /* (crow.c ii_mods) */
            cord_iim |= 1u << i;
            continue;
        }
#endif
        if (kind == CK_PLAY) {                          /* (cord_play_tick) */
            cord_playm[c->dst_trk] |= 1u << i;
            continue;
        }
#if TESS_LFO_SLOPE
        if (kind == CK_LRST) {                          /* (cord_lrst_tick) */
            cord_lrstm[c->dst_trk] |= 1u << i;
            continue;
        }
#endif
        if (kind == CK_VEL) {                           /* (cord_vel) */
            cord_velm |= (cord_mask_t)(1u << i);
            continue;
        }
        if (kind == CK_SEQ) cord_qall |= (cord_mask_t)(1u << i);   /* (cord_seq_begin; and the render's, below) */
        if (c->dst == CD_ORG_SPEED || c->dst == CD_ORG_RATE) cord_omask |= (uint8_t)(1u << c->dst_trk);
        if (kind == CK_STEP) cord_smask[c->dst_trk] |= 1u << i;
        else if (kind == CK_GLOBAL) cord_gmask |= 1u << i;
        else cord_mask[c->dst_trk] |= 1u << i;
    }
    cord_clk_pend &= cord_clk_trk;
    cord_nsmask = cord_mdmask | cord_cmask | CORD_BUS_M | cord_clmask;   /* (CLOCK: AMOUNT a division,
                                                         * not a move) */
}

int cord_set(uint32_t i, const cord_t *c)
{
    uint32_t t;
    if (i >= CORD_LIVE || !CORD_SRC_OK(c->src) || c->src_trk >= NTRK || !cord_dest(c->dst) || c->dst_trk >= NTRK ||
        c->amount < -100 || c->amount > 100 || c->offset < -100 || c->offset > 100 || c->uni > CU_HOLD)
        return 0;
    TESS_IRQ_OFF();
    cords[i] = *c;
    if (cord_dest(c->dst)->kind >= CK_GLOBAL) cords[i].dst_trk = 0;   /* (the project's: no track of its own) */
    cord_masks();
    TESS_IRQ_ON();
    for (t = 0; t < NTRK; t++)                          /* (edited: the project's now) */
        cord_adopted[t] &= (cord_mask_t)~(1u << i);
    return 1;
}
const cord_t *cord_get(uint32_t i) { return i < CORD_MAX ? &cords[i] : 0; }
/* every cord off, the interrupt left as it is (tessera_reset: a project load, NEW, a restore). The masks first: the
 * audio interrupt never finds a cord it was told of half cleared */
static void cord_reset(void)
{
    uint32_t t;
    for (t = 0; t < NTRK; t++) cord_mask[t] = cord_smask[t] = cord_adopted[t] = 0;
    cord_omask = 0;
    cord_qall = cord_velm = 0;
    cord_envsrc = 0;
    cord_gmask = 0;
    cord_cmask = cord_amask = 0;
    cord_tmask = cord_gates = cord_fmask = cord_pmask = cord_ccmask = cord_clmask = 0;
    cord_clk_trk = cord_clk_pend = 0;
    cord_hmask = cord_vmask = 0;
    memset(cord_hclk, 0, sizeof cord_hclk);
    cord_mdmask = cord_nsmask = 0;
#if TESSERA_MIDI_ONLY
    cord_iim = 0;
#endif
    cord_shut = 0;
    for (t = 0; t < NTRK; t++) cord_playm[t] = 0;
#if TESS_LFO_SLOPE
    for (t = 0; t < NTRK; t++) cord_lrstm[t] = 0;
    cord_lrst_hi = 0;
#endif
    cord_mdset = 100;
    cord_md = 32768;
    cord_busm[0] = cord_busm[1] = 0;                    /* (the buses: SUM, no LAG, at rest) */
    cord_bus_out[0] = cord_bus_out[1] = cord_bus_y[0] = cord_bus_y[1] = 0;
#if TESS_BUS_CD
    cord_busm[2] = cord_busm[3] = 0;
    cord_bus_out[2] = cord_bus_out[3] = cord_bus_y[2] = cord_bus_y[3] = 0;
#endif
    memset(cord_bus_cfg, 0, sizeof cord_bus_cfg);
    cord_fresh = 1;
    memset(cords, 0, sizeof cords);
    memset(cord_now, 0, sizeof cord_now);
    memset(cord_ccn, 1, sizeof cord_ccn);
    memset(cord_cc_was, 0xFF, sizeof cord_cc_was);
#if TESSERA_MIDI_ONLY
    memset(cord_cct, 0, sizeof cord_cct);
    memset(cord_cch, 0, sizeof cord_cch);
    memset(cord_cnm, 0, sizeof cord_cnm);
    memset(cord_cc_w14, 0xFF, sizeof cord_cc_w14);
#endif
}
void cord_clear(void)
{
    TESS_IRQ_OFF();
    cord_reset();
    TESS_IRQ_ON();
}

/* ------------------------------------------------------------ saved (project.c, the Tessera object) --- */
/* the cords as saved: CORD_MAX x 6 bytes, src src_trk dst dst_trk amount offset (CORD_LIVE in use, the rest kept 0);
 * UNI is src_trk's top bit (saved before it: 0, BI as they played), GATE the next (older firmware: a track past
 * NTRK, the block refused) */
#define CORD_PK_BYTES (CORD_MAX * 6u)
static void cord_pack(uint8_t *out)
{
    uint32_t i;
    for (i = 0; i < CORD_MAX; i++, out += 6) {
        const cord_t *c = &cords[i];
        uint32_t u = c->uni == CU_HOLD ? CU_BI : c->uni;   /* (HOLD: BI, the part TSP_MHOLD marks it) */
        out[0] = c->src; out[1] = (uint8_t)(c->src_trk | (u & 1u) << 7 | (u >> 1) << 6); out[2] = c->dst; out[3] = c->dst_trk;
        out[4] = (uint8_t)c->amount; out[5] = (uint8_t)c->offset;
    }
}
/* a saved block -> got: every cord checked (a code, a track, a percentage out of range): 1 all good, 0 refused */
static int cord_parse(const uint8_t *in, cord_t *got)
{
    uint32_t i;
    for (i = 0; i < CORD_MAX; i++, in += 6) {
        cord_t *c = &got[i];
        c->src = in[0]; c->src_trk = in[1] & 0x3Fu; c->uni = (uint8_t)(in[1] >> 7 | (in[1] >> 5 & 2u)); c->dst = in[2]; c->dst_trk = in[3];
        c->amount = (int8_t)in[4]; c->offset = (int8_t)in[5];
        if (c->dst == CD_RETIRED_CL_RULE) memset(c, 0, sizeof *c);   /* (to CELLS' RULE, cut: the cord gone) */
        if (!CORD_SRC_OK(c->src) || c->src_trk >= NTRK || c->dst >= CD_N || !cord_dest(c->dst) || c->dst_trk >= NTRK ||
            c->amount < -100 || c->amount > 100 || c->offset < -100 || c->offset > 100 || c->uni > CU_GATE)
            return 0;
        if (cord_dest(c->dst)->kind >= CK_GLOBAL) c->dst_trk = 0;
    }
    return 1;
}
/* the checks alone, nothing changed (project.c reads a record before it replaces anything) */
static int cord_check(const uint8_t *in)
{
    cord_t got[CORD_MAX];
    return cord_parse(in, got);
}
/* a saved block -> the cords: every cord checked first (refused whole, nothing changed); 1 loaded, 0 refused. Main
 * loop */
static int cord_unpack(const uint8_t *in)
{
    cord_t got[CORD_MAX];
    uint32_t i;
    if (!cord_parse(in, got)) return 0;
    TESS_IRQ_OFF();
    memcpy(cords, got, sizeof cords);
    cord_vmask = 0;                                     /* (SCALE: the part TSP_MVCA, after) */
    memset(cord_hclk, 0, sizeof cord_hclk);             /* (HOLD's clocks: the part TSP_MHCLK, after) */
    cord_masks();
    TESS_IRQ_ON();
    for (i = 0; i < NTRK; i++) cord_adopted[i] = 0;
    cord_fresh = 1;
    return 1;
}
uint32_t cord_count(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < CORD_LIVE; i++) n += cord_live(&cords[i]);
    return n;
}

/* a cord's move, as a share of the destination's range (Q15, 32768 = all of it): amount x source + offset */
static int32_t cord_share(const cord_t *c)
{
    int32_t x = cord_val(c, 32767);
    return (x * cord_amount(c)) / 100 + (32768 * cord_offset(c)) / 100;
}
/* what the mods move parameter pid of track tr by now (Q15 of its range, as cord_share; the knob cards' live marks,
 * ui_draw.c). 0: no mod reaches it (the voice destinations PITCH .. GAIN, LFO DEP have no knob: never). A send
 * effect's: whatever tr */
static int cord_moves(uint32_t pid, uint32_t tr, int32_t *share)
{
    uint32_t i;
    int n = 0;
    *share = 0;
    for (i = 0; i < CORD_LIVE; i++) {
        const cord_t *c = &cords[i];
        if (!cord_live(c) || cord_dest(c->dst)->kind >= CK_CORD || cord_dest(c->dst)->pid != pid ||
            (c->dst_trk != tr && cord_dest(c->dst)->kind != CK_GLOBAL)) continue;
        *share += cord_share(c);
        n = 1;
    }
    return n;
}
/* that share of a range of span steps, to the nearest (25 % of 0..32: 8) */
static int32_t cord_steps(int32_t share, int32_t span) { return (share * span + 16384) >> 15; }
/* mod.c's AMT (-64..64 = the whole of it) of a percentage */
static int32_t cord_amt(int32_t pct) { return (pct * 64) / 100; }

/* mod.c mod_begin, for track t (cord_mask: some cord reaches it): the LFO DEPTH cords on g (mod.c's DEPTH gain) */
static __attribute__((noinline)) int32_t cord_depth(const track_t *t, int32_t g)
{
    uint32_t m = cord_mask[t - trk], i;
    for (i = 0; m; i++, m >>= 1) {
        const cord_t *c = &cords[i];
        if (!(m & 1u) || c->dst != CD_LFO_DEPTH) continue;
        if (c->src && cord_amount(c))
            g = mulq15(g, mod_gain(cord_bip(c) ? MS_LFO : MS_ENV, cord_val(c, 32767),
                                   cord_amt(cord_amount(c))));
        if (cord_offset(c))
            g = mulq15(g, mod_gain(MS_ENV, 32768, cord_amt(cord_offset(c))));   /* (32768: the whole) */
    }
    return g;
}

/* mod.c mod_begin, for track t: the voice cords into mod's per-track terms, the parameter cords into off[] (the
 * offsets of mod.kid's parameters, as the MOD slots' are: by mod.c's sums, so a route made a cord moves as it did).
 * lfo: t's LFO as mod_begin has it (its DEPTH on it), for t's own LFO */
static __attribute__((noinline)) void cord_block(track_t *t, int32_t *off, int32_t lfo)
{
    uint32_t m = cord_mask[t - trk], i, j, tr = (uint32_t)(t - trk);
    for (i = 0; m; i++, m >>= 1) {
        const cord_t *c = &cords[i];
        const cord_dest_t *d;
        int32_t x;
        if (!(m & 1u)) continue;
        d = cord_dest(c->dst);
        if (c->src == CS_LFO && c->src_trk == tr && !c->uni) {   /* its own LFO, BI: as mod_begin has it */
            int32_t g = mod.ldep < 32767 ? mulq15(t->lfo_fade, mod.ldep) : t->lfo_fade;
            x = t->p[P_LPOL] ? lfo * 2 - g : lfo;      /* (POL UNI's 0..g back to -g..g: cord_lfo_raw) */
        } else
            x = cord_val(c, c->src_trk == tr ? mod.ldep : 32767);
        if (d->kind == CK_VOICE) {
            int32_t a = cord_amount(c), o = cord_offset(c);
            mod.amp |= d->md == MD_AMP;
            if (c->src && a && MS_VOICE(c->src) && c->src_trk == (uint8_t)(t - trk) && !cord_fold_on(c) && !cord_gate(c) &&
                c->uni != CU_HOLD &&
                mod.nv < NMSLOT + CORD_LIVE) {          /* its own voices' ENV VEL KEY RAND: each voice its own, as */
                mod.vsrc[mod.nv] = c->src;              /* MOD's routes (mod_voice) */
                mod.vdst[mod.nv] = (uint8_t)d->md;
                mod.vamt[mod.nv++] = (int8_t)cord_amt(a);
            } else if (c->src && a)
                mod_voice_add(cord_bip(c) ? MS_LFO : MS_ENV, d->md, x, cord_amt(a), &mod.pit,
                              &mod.cut, &mod.shp, &mod.gain);
            if (o)
                mod_voice_add(MS_ENV, d->md, 32768, cord_amt(o), &mod.pit, &mod.cut, &mod.shp, &mod.gain);
        } else if (d->kind == CK_BLOCK || d->kind == CK_SEQ) {   /* (SEQ: GLIDE's speed in the render) */
            uint32_t id = d->pid;
            const param_desc_t *pd = id >= P_E0 ? &ENGINES[t->engine]->edit[id - P_E0] : &TP[id];
            for (j = 0; j < mod.nk && mod.kid[j] != id; j++)
                ;
            if (j == mod.nk) {
                mod.kid[j] = (uint8_t)id;
                mod.keep[j] = t->p[id];
                off[j] = 0;
                mod.nk++;
            }
            if (c->src && cord_amount(c))               /* (mod_begin's: AMT 64 the whole range) */
                off[j] += (((x * cord_amt(cord_amount(c))) >> 6) * (pd->max - pd->min)) >> 15;
            if (cord_offset(c))
                off[j] += cord_steps((32768 * cord_offset(c)) / 100, pd->max - pd->min);
        }
    }
}

/* each block with a mod of mods (cord_tick): the moves it turns, the set one and its share (all of it: 100 %); then
 * times the SCALE mods' gains (Q15, 0..1: their share, AMOUNT +; 1 + it, AMOUNT -: a source that closes it) */
static __attribute__((noinline)) void cord_amounts(void)
{
    int32_t add[CORD_LIVE] = {0}, g[CORD_LIVE];
    uint32_t m = cord_cmask, i;
    for (i = 0; i < CORD_LIVE; i++) g[i] = 32768;
    for (i = 0; m; i++, m >>= 1)
        if (m & 1u) {
            const cord_t *c = &cords[i];
            uint32_t j = c->dst - CD_M1_AMT;
            int32_t s = cord_share(c), o = (32768 * cord_offset(c)) / 100, f;
            int dry = cord_md < 32768 && c->src && !cords[j].src;   /* (MOD DEPTH onto a fixed mod: here; onto one
                                                                     * with a source: at its use, cord_amount) */
            if (dry) s = o + (((s - o) * cord_md) >> 15);
            if (!((cord_vmask >> i) & 1u)) {
                add[j] += s;
                continue;
            }
            f = clamp((c->src ? c->amount : c->offset) < 0 ? 32768 + s : s, 0, 32768);
            if (dry) f = 32768 - (((32768 - f) * cord_md) >> 15);   /* (at 0: open, the fixed mod as set) */
            g[j] = (g[j] * f) >> 15;
        }
    for (i = 0, m = cord_amask; m; i++, m >>= 1)
        if (m & 1u) {
            const cord_t *c = &cords[i];
            int32_t v = clamp((c->src ? c->amount : c->offset) + (add[i] * 100 + (add[i] < 0 ? -16384 : 16384)) / 32768,
                              -100, 100);
            cord_now[i] = (int8_t)((v * g[i] + (v < 0 ? -16384 : 16384)) / 32768);
        }
}

/* CLOCK (cord.h CK_CLOCK): an edge of cords[i]'s gate counts towards its division n (AMOUNT: 100 % every edge, 50 % every
 * second, 33 % every third .. 6 % every 16th; a mod of mods on the AMOUNT turns it live); every n-th arms the track's
 * step (seq.c cord_clk_pend, taken by seq_grid_tick). Only while the transport plays */
static void cord_clock_edge(uint32_t i)
{
    int32_t a = cord_amount(&cords[i]);
    uint32_t n;
    if (a < 0) a = -a;
    if (!a || !song.playing || ((cord_clk_new >> cords[i].dst_trk) & 1u)) return;
    n = (100u + (uint32_t)a / 2u) / (uint32_t)a;
    if (++cord_clcnt[i] >= (n > 16u ? 16u : n)) {
        cord_clcnt[i] = 0;
        cord_clk_pend |= (uint8_t)(1u << cords[i].dst_trk);
    }
}
/* tessera_hold_hit: track tr played a note. A positive CLOCK cord from its GATE counts the hit (the gate's level would
 * lose notes that run into each other); the clocked track steps at once if it comes later in the block's order */
static void cord_clock_hit(uint32_t tr)
{
    uint32_t m = cord_clmask, i;
    for (i = 0; m; i++, m >>= 1)
        if ((m & 1u) && cords[i].src == CS_GATE && cords[i].src_trk == tr && cord_amount(&cords[i]) > 0) cord_clock_edge(i);
}
/* each block with a CLOCK cord (cord_tick, after the gates): its gate opened (a positive AMOUNT) or closed (negative)
 * since the block before; was: cord_gates then. Stopped: nothing armed, the divisions at 0, and the gates' state goes on,
 * so a gate already open at PLAY is no edge */
static __attribute__((noinline)) void cord_clock_tick(uint32_t was)
{
    uint32_t m = cord_clmask, i;
    cord_clk_new = 0;
    if (!song.playing) {
        cord_clk_pend = 0;
        memset(cord_clcnt, 0, sizeof cord_clcnt);
        return;
    }
    for (i = 0; m; i++, m >>= 1) {
        int32_t a = cord_amount(&cords[i]);
        if (!(m & 1u) || (cords[i].src == CS_GATE && a > 0)) continue;
        if ((((cord_gates ^ was) >> i) & 1u) && (((cord_gates >> i) & 1u) == (a > 0 ? 1u : 0u))) cord_clock_edge(i);
    }
}

/* each block with a mod onto FILL (cord_tick): FILL held while their moves together reach half (seq.c seq_fill_mod,
 * with the GLO layer's FILL) */
static __attribute__((noinline)) void cord_fill_tick(void)
{
    int32_t s = 0;
    uint32_t m = cord_fmask, i;
    for (i = 0; m; i++, m >>= 1)
        if (m & 1u) s += cord_share(&cords[i]);
    seq_fill_mod = s >= 16384;
}

/* each block with a mod onto TEMPO (cord_tick): CLK INT's tempo times 2^move (mix.c seq_tempo_q12), half to double;
 * the moves together, eased between the eighths of an octave */
static __attribute__((noinline)) void cord_tempo_tick(void)
{
    static const uint16_t EXP2[17] = {2048, 2233, 2435, 2656, 2896, 3158, 3444, 3756, 4096, 4467, 4871, 5312, 5793,
                                      6317, 6889, 7512, 8192};   /* 4096 * 2^(k / 8 - 1) */
    int32_t s = 0, x;
    uint32_t m = cord_pmask, i, k;
    for (i = 0; m; i++, m >>= 1)
        if (m & 1u) s += cord_share(&cords[i]);
    x = clamp(s, -32768, 32768) + 32768;                /* 0 .. 65536: k eighths and a remainder of 4096 */
    k = (uint32_t)x >> 12;
    seq_tempo_q12 = (uint16_t)(k >= 16u ? EXP2[16] : EXP2[k] + (((int32_t)EXP2[k + 1u] - EXP2[k]) * (x & 4095) >> 12));
}

#if TESSERA_MIDI_ONLY
/* Tessera MIDI: a track's MIXER LEVEL and PAN out as CC 7 (volume) and CC 10 (pan, 64 the centre) on its MIDI OUT
 * channel, each block one (cord_tick): when it changes, and all of them again at PLAY and on a project load
 * (cord_mix_resend), so the gear plays at the project's levels; not at boot (the gear's own levels stand until PLAY
 * or a turn). Not with MIDI OUT OFF or the track's channel OFF (owed until it is on); a muted track still sends them
 * (MUTE stops its notes). ENTRIES FADE CC (tessera.lf[LF_FCC]): CC 7, LEVEL times the track's Entries level (mix.c
 * entry_gain), so a fade reaches a held note; CC 11, that level alone as an expression CC (0..127); CUTOFF, the
 * track's filter (tpl.c tpl_cut_cc) opened by it up to the track's HOME knob on that CC (none: all the way), only for
 * a track ENTRIES has moved since PLAY or the load (cord_fmoved), so the filters of the tracks it leaves alone stay
 * where their gear has them */
static uint8_t cord_fmoved;
static int16_t cord_mix_was[NTRK][3];                  /* the values last sent (or seen at boot), -1: none yet, -2: owed */
static void cord_mix_resend(void)                       /* (seq.c midi_out_start, project.c project_load) */
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        if (cord_mix_was[k][0] != -1) cord_mix_was[k][0] = cord_mix_was[k][1] = cord_mix_was[k][2] = -2;   /* (before boot's
                                                         * look: no) */
    cord_fmoved = 0;
}
static void cord_mix_tick(void)
{
    static uint8_t seen;
    uint32_t k, j;
    if (!seen) {
        for (k = 0; k < NTRK; k++) cord_mix_was[k][0] = cord_mix_was[k][1] = cord_mix_was[k][2] = -1;
        seen = 1;
    }
    if (settings_midi_out == MIDI_OUT_OFF) return;
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        uint32_t ch = midi_out_channel(t), fcc = tessera.lf[LF_FCC], n = fcc >= FCC_11 ? 3u : 2u, cc2 = 11u, q;
        int32_t v[3], g = k < TESSERA_TRACKS ? entry_gain[k] : 32768, top = 127;
        v[0] = clamp(t->p[P_LEVEL], 0, 127);
        if (fcc == FCC_7) v[0] = (v[0] * g + 16384) >> 15;
        v[1] = clamp(t->p[P_PAN] + 64, 0, 127);
        if (fcc == FCC_CUT) {                           /* (CUTOFF: a track ENTRIES moved, up to its HOME knob there) */
            if (g < 32768) cord_fmoved |= (uint8_t)(1u << k);
            if (!(cord_fmoved >> k & 1u)) n = 2u;
            cc2 = tpl_cut_cc(k);
            for (q = 0; q < 4u; q++)
                if (tmk_what(t, q) == cc2) { top = (int32_t)tmk_value(t, q); break; }
        }
        v[2] = (top * g + 16384) >> 15;
        for (j = 0; j < n; j++) {
            if (cord_mix_was[k][j] == -1) { cord_mix_was[k][j] = (int16_t)v[j]; continue; }   /* (boot: as it is) */
            if (v[j] == cord_mix_was[k][j] || ch == MIDI_OUT_NONE) continue;
            cord_mix_was[k][j] = (int16_t)v[j];
            midi_out_event(0x0Bu | mo_port(k) << 4 | (0xB0u | ch) << 8 | (j == 2u ? cc2 : j ? 10u : 7u) << 16 | (uint32_t)v[j] << 24);
            return;                                     /* (one CC a block: a project load's 16 go out over 16) */
        }
    }
}
#endif
/* a mod onto CC's share: a one-way source (0..1) at a negative AMOUNT closes the CC from the top, as onto PLAY and a
 * mod's AMOUNT (KICK at -50 % onto CC 7: 127, down to 64 on the kick; from 0 down there was nothing to send). An OFFSET
 * of its own (MAKE BED's) is the rest value as it is */
static int32_t cord_cc_share(const cord_t *c)
{
    return cord_share(c) + (c->src && c->amount < 0 && !cord_bip(c) && !cord_offset(c) ? 32768 : 0);
}
/* each block with a mod onto CC (cord_tick): its value out on its track's MIDI OUT channel, when it changed and
 * at most every 12 blocks (~9 ms) a mod, so a fast LFO does not flood the cable. 0..127: a source both ways centred
 * on 64 (the whole range at 100 %), one way (and a fixed mod's OFFSET) from 0 up, at a negative AMOUNT from 127 down. Not with MIDI OUT OFF, the track's
 * channel OFF or the track muted */
static __attribute__((noinline)) void cord_cc_tick(void)
{
    uint32_t m = cord_ccmask, i;
    if (settings_midi_out == MIDI_OUT_OFF) return;
    for (i = 0; m; i++, m >>= 1) {
        const cord_t *c = &cords[i];
        const track_t *t;
        uint32_t ch;
        int32_t s, v;
#if TESSERA_MIDI_ONLY
        uint32_t k, ty, n, lead;
        if (!(m & 1u)) continue;                        /* (SMOOTH eases it every block: midi_out.c tm_slew) */
#else
        if (!(m & 1u) || (uint16_t)(cord_blocks - cord_cc_at[i]) < 12u) continue;
#endif
        t = &trk[c->dst_trk % NTRK];
        ch = midi_out_channel(t);
        if (ch == MIDI_OUT_NONE || t->p[P_MUTE]) continue;
        s = cord_cc_share(c);
#if TESSERA_MIDI_ONLY
        k = c->dst_trk % NTRK;
        ty = cord_cct[i];
        if (ty == CCT_CC || ty == CCT_PRESS) {          /* 7 bits, as CC OUT always was */
            v = c->src && cord_bip(c) ? 64 + (s * 64 >> 15) : (s * 127 + 16384) >> 15;
            v = v < 0 ? 0 : v > 127 ? 127 : v;
        } else {                                        /* 14 bits, 0..16383 (two-way: 8192 the centre) */
            v = c->src && cord_bip(c) ? 8192 + (s * 8192 >> 15) : (s * 16383 + 16384) >> 15;
            v = v < 0 ? 0 : v > 16383 ? 16383 : v;
        }
        v = tm_slew(&cord_cc_sm[i], v, t, CTL);
        if ((uint16_t)(cord_blocks - cord_cc_at[i]) < 12u) continue;
        if (ty == CCT_CC || ty == CCT_PRESS ? (uint32_t)v == cord_cc_was[i] : (uint32_t)v == cord_cc_w14[i]) continue;
        cord_cc_was[i] = (uint8_t)v;
        cord_cc_w14[i] = (uint16_t)v;
        cord_cc_at[i] = (uint16_t)cord_blocks;
        if (cord_cch[i]) ch = cord_cch[i] - 1u;         /* (its own channel) */
        lead = mo_lead(k);                              /* (NUDGE: with the track's notes, as ENV CC) */
        n = cord_ccn[i];
        if (ty == CCT_BEND) mfx_put(k, ch | 0x80u, (uint32_t)v & 127u, (uint32_t)v >> 7, lead);
        else if (ty == CCT_PRESS) mfx_put(k, ch | MO_KAT, 0, (uint32_t)v, lead);
        else if (ty == CCT_NRPN) {
            mfx_put(k, ch | MO_KCC, 99, cord_cnm[i], lead);
            mfx_put(k, ch | MO_KCC, 98, n & 127u, lead);
            mfx_put(k, ch | MO_KCC, 6, (uint32_t)v >> 7, lead);
            mfx_put(k, ch | MO_KCC, 38, (uint32_t)v & 127u, lead);
        } else if (ty == CCT_CC14) {
            mfx_put(k, ch | MO_KCC, n, (uint32_t)v >> 7, lead);
            mfx_put(k, ch | MO_KCC, n + 32u, (uint32_t)v & 127u, lead);
        } else
            mfx_put(k, ch | MO_KCC, n, (uint32_t)v, lead);
#else
        v = c->src && cord_bip(c) ? 64 + (s * 64 >> 15) : (s * 127 + 16384) >> 15;
        v = v < 0 ? 0 : v > 127 ? 127 : v;
        if ((uint32_t)v == cord_cc_was[i]) continue;
        cord_cc_was[i] = (uint8_t)v;
        cord_cc_at[i] = (uint16_t)cord_blocks;
        midi_out_event(0x0Bu | (0xB0u | ch) << 8 | (uint32_t)cord_ccn[i] << 16 | (uint32_t)v << 24);
#endif
    }
}

/* each block with a mod into a bus, or a bus not yet at rest (cord_tick): each bus's cords combined by its MODE
 * (their shares, as cord_share: SUM clamped to -1..1, MAX, MIN, DIFF |a - b| of the first two), then slewed by its
 * LAG. Both are worked out from the cords first and only then stored: a cord reading a bus (into a bus too) reads
 * it as it was the block before, so a bus fed back into itself is a stable one-block loop (with a negative amount
 * a slow swing, bounded by the clamp). LAG: the steps of a whole 0..1 move a block, Q23 (CTL samples at FS) */
#define CORD_LAG_(ms) ((int32_t)(8388352LL * 1000 / ((FS / CTL) * (int64_t)(ms))))
static const int32_t CORD_LAG_STEP[CB_LAGS] = {0, CORD_LAG_(10), CORD_LAG_(20), CORD_LAG_(50), CORD_LAG_(100),
    CORD_LAG_(200), CORD_LAG_(500), CORD_LAG_(1000), CORD_LAG_(2000), CORD_LAG_(5000), CORD_LAG_(10000),
    CORD_LAG_(20000)};
#undef CORD_LAG_
static __attribute__((noinline)) void cord_bus_tick(void)
{
    int32_t now[CORD_NBUS];
    uint32_t b;
    for (b = 0; b < CORD_NBUS; b++) {
        uint32_t m = cord_busm[b], mode = cord_bus_cfg[2u * b], i, n = 0;
        int32_t v = 0;
        for (i = 0; m; i++, m >>= 1) {
            int32_t s;
            if (!(m & 1u)) continue;
            s = cord_share(&cords[i]);
            if (!n++ || mode == CB_SUM) v = n > 1u ? v + s : s;
            else if (mode == CB_MAX) v = s > v ? s : v;
            else if (mode == CB_MIN) v = s < v ? s : v;
            else if (n == 2u) v -= s;                   /* (DIFF: the first two) */
        }
        if (mode == CB_DIFF && v < 0) v = -v;
        now[b] = clamp(v, -32767, 32767);
    }
    for (b = 0; b < CORD_NBUS; b++) {
        int32_t st = CORD_LAG_STEP[cord_bus_cfg[2u * b + 1u] % CB_LAGS], y = cord_bus_y[b], t = now[b] * 256;
        if (!st || (t > y ? t - y : y - t) <= st) y = t;
        else y += t > y ? st : -st;
        cord_bus_y[b] = y;
        cord_bus_out[b] = y / 256;
    }
}
uint32_t cord_bus_get(uint32_t k) { return k < 2u * CORD_NBUS ? cord_bus_cfg[k] : 0u; }
void cord_bus_set(uint32_t k, int32_t v)
{
    if (k < 2u * CORD_NBUS) cord_bus_cfg[k] = (uint8_t)clamp(v, 0, (k & 1u) ? (int32_t)CB_LAGS - 1 : CB_MODES - 1);
}
int32_t cord_bus_now(uint32_t b) { return cord_bus_out[b % CORD_NBUS]; }

/* each block with MOD DEPTH under 100 % or a mod onto it (cord_tick): the setting plus its mods' shares (theirs
 * unscaled: cord_nsmask), 0..100 % */
static __attribute__((noinline)) void cord_mdepth_tick(void)
{
    int32_t s = (int32_t)cord_mdset * 32768 / 100;
    uint32_t m = cord_mdmask, i;
    for (i = 0; m; i++, m >>= 1)
        if (m & 1u) s += cord_share(&cords[i]);
    cord_md = clamp(s, 0, 32768);
}
uint32_t cord_mdepth_get(void) { return cord_mdset; }
#if TESSERA_MIDI_ONLY
/* crow ii (crow.c ii_mods): the mods onto destination d (CD_JF_RUN ..) together, Q15 as cord_share; 0: none goes there */
static int cord_ii(uint32_t d, int32_t *s)
{
    uint32_t m = cord_iim, i;
    int n = 0;
    *s = 0;
    for (i = 0; m; i++, m >>= 1)
        if (m & 1u && cords[i].dst == d) *s += cord_share(&cords[i]), n = 1;
    return n;
}
#endif

/* each block with a mod onto a PLAY (cord_tick): a track shut while its mods together are under half. MOD DEPTH moves
 * the half with their moves (at 0 every track plays: the patch dry; above it a gate opens and shuts as set) */
static __attribute__((noinline)) void cord_play_tick(void)
{
    uint32_t t, i, m, shut = 0;
    for (t = 0; t < NTRK; t++) {
        int32_t s = 0;
        for (i = 0, m = cord_playm[t]; m; i++, m >>= 1)
            if (m & 1u) s += cord_share(&cords[i]);
        if (cord_playm[t] && s < (16384 * cord_md) >> 15) shut |= 1u << t;
    }
    cord_shut = (uint8_t)shut;
}
#if TESS_LFO_SLOPE
/* each block (cord_tick): a track's LFO started again from its cycle's start (core.h LFO_PH0) as its LFO RST mods
 * together rise past half; SYNC's carried remainder with it, so a synced slope runs its note value from the edge.
 * Its S&H value stays (a new one comes at the cycle's end) */
static __attribute__((noinline)) void cord_lrst_tick(void)
{
    uint32_t t, i, m, hi = 0;
    for (t = 0; t < NTRK; t++) {
        int32_t s = 0;
        if (!cord_lrstm[t]) continue;
        for (i = 0, m = cord_lrstm[t]; m; i++, m >>= 1)
            if (m & 1u) s += cord_share(&cords[i]);
        if (s < 16384) continue;
        hi |= 1u << t;
        if (!((cord_lrst_hi >> t) & 1u)) {
            trk[t].lfo_ph = LFO_PH0(&trk[t]);
            lfo_sync_rem[t] = 0;
        }
    }
    cord_lrst_hi = hi;
}
#endif
int cord_play_shut(uint32_t tr) { return (int)((cord_shut >> (tr & (NTRK - 1u))) & 1u); }
void cord_mdepth_set(int32_t v) { cord_mdset = (uint8_t)clamp(v, 0, 100); }

/* fx.c fx_bus_settings (cord_gmask: some cord reaches them): the send effects' settings g (song.g from G_MFXTYPE to
 * G_FXRETURN) as their cords move them this block, within each one's range */
void cord_fx_bus(int16_t *g)
{
    int32_t off[G_FXRETURN - G_MFXTYPE + 1] = {0};
    uint32_t m = cord_gmask, i;
    for (i = 0; m; i++, m >>= 1) {
        const cord_t *c = &cords[i];
        uint32_t id;
        if (!(m & 1u)) continue;
        id = cord_dest(c->dst)->pid - PID_GLOBAL(0);
        off[id - G_MFXTYPE] += cord_steps(cord_share(c), GP[id].max - GP[id].min);
    }
    for (i = 0; i < NELEM(off); i++)
        if (off[i]) g[i] = (int16_t)clamp(g[i] + off[i], GP[G_MFXTYPE + i].min, GP[G_MFXTYPE + i].max);
}

/* ------------------------------------------------------------ the default patch --- */
/* a new project's mods: none (automation is opt-in; until 1.3.3 each track's CUTOFF and FX SEND wandered by DRIFT).
 * Old projects and templates keep their own (none: as saved) */
void cord_defaults(void)
{
    cord_clear();
}

/* ------------------------------------------------------------ MOD's routes --- */
/* Tessera: MODS (the cords) take the place of MOD's four routes a track. A route that comes in (a project or a sound
 * saved with one, the editor's) becomes a cord on its track, the same move: SRC the source, DST its destination
 * (VIB: LFO PIT, DEPTH: LFO DEP), AMT (-64..63, 64 = all) the percentage whose cord_amt is AMT again; an LFO route of a
 * track at POL UNI the cord + (mod.c read that LFO 0..1; a cord reads it -1..1: cord_lfo_raw). The routes of a
 * sound go with it: loading another sound on the track takes the cords that came with the last one away, unless one
 * was edited. A project's are its own. Main loop (ui_input); returns the routes left (no free cord: they stay, and
 * play as before, until one is) */
static const uint8_t CORD_OF_MD[MD_N] = {[MD_PITCH] = CD_PITCH, [MD_CUT] = CD_CUTOFF, [MD_SHP] = CD_SHAPE,
    [MD_AMP] = CD_GAIN, [MD_PAN] = CD_PAN, [MD_RATE] = CD_LFO_RATE, [MD_VIB] = CD_LFO_PIT, [MD_E1] = CD_E1,
    [MD_E1 + 1] = CD_E2, [MD_E1 + 2] = CD_E3, [MD_E1 + 3] = CD_E4, [MD_E1 + 4] = CD_E5, [MD_E1 + 5] = CD_E6,
    [MD_E1 + 6] = CD_E7, [MD_E1 + 7] = CD_E8, [MD_DEPTH] = CD_LFO_DEPTH};
static uint8_t cord_sound_gen[NTRK];
void cord_sound_load(uint32_t tr) { cord_sound_gen[tr % NTRK]++; }   /* ui.c load_begin: a sound loads on track tr */
static int cord_empty(const cord_t *c) { return !c->src && !c->dst && !c->amount && !c->offset; }
uint32_t cord_adopt(void)
{
    uint32_t tr, k, i, left = 0, fresh = cord_fresh;
    cord_fresh = 0;
    for (tr = 0; tr < NTRK; tr++) {
        track_t *t = &trk[tr];
        uint32_t sig = cord_sound_gen[tr];
        if (cord_adopted[tr] && sig != cord_adopt_sig[tr]) {   /* another sound: the last one's cords go */
            TESS_IRQ_OFF();
            for (i = 0; i < CORD_LIVE; i++)
                if ((cord_adopted[tr] >> i) & 1u) memset(&cords[i], 0, sizeof cords[i]);
            cord_masks();
            TESS_IRQ_ON();
            cord_adopted[tr] = 0;
        }
        for (k = 0; k < 4u; k++) {
            int16_t *p = &t->p[P_M1SRC + 3u * k];
            uint32_t s = (uint32_t)p[0], d = (uint32_t)p[1];
            int32_t a = p[2], pct = (a < 0 ? -a : a) * 100;
            cord_t c = {0};
            if (!p[0] && !p[1] && !p[2])
                continue;
            if (s && s < MS_N && d < MD_N && CORD_OF_MD[d] && a) {
                c.src = (uint8_t)s; c.src_trk = (uint8_t)tr;
                c.uni = (uint8_t)(s == MS_LFO && t->p[P_LPOL]);
                c.dst = CORD_OF_MD[d]; c.dst_trk = (uint8_t)tr;
                pct = clamp((pct + 63) / 64, 0, 100);   /* (up: cord_amt rounds down, to AMT again) */
                c.amount = (int8_t)(a < 0 ? -pct : pct);
                for (i = 0; i < CORD_LIVE && memcmp(&cords[i], &c, sizeof c); i++)
                    ;                                   /* (the same cord there: an undo, the sound again) */
                if (i == CORD_LIVE)
                    for (i = 0; i < CORD_LIVE && !cord_empty(&cords[i]); i++)
                        ;
                if (i == CORD_LIVE) {
                    left++;
                    continue;
                }
            } else
                i = CORD_LIVE;                          /* (a route that moves nothing: gone) */
            TESS_IRQ_OFF();
            if (i < CORD_LIVE) {
                cords[i] = c;
                cord_masks();
            }
            p[0] = p[1] = p[2] = 0;
            TESS_IRQ_ON();
            if (i < CORD_LIVE && !fresh) {
                cord_adopted[tr] |= (cord_mask_t)(1u << i);
                cord_adopt_sig[tr] = sig;
            }
        }
    }
    return left;
}

/* ------------------------------------------------------------ at the generator's step --- */
static struct { uint8_t n, x[CORD_LIVE]; int16_t base[CORD_LIVE], set[CORD_LIVE]; } cord_held;   /* (a Tessera
                                                         * setting each: at most one a live cord) */

/* tessera_clock_step, before the step: the Tessera cords of track tr into its settings (tessera_param_poke: no side
 * effect; PULSES within STEPS ..) */
static __attribute__((noinline)) void cord_step_begin(uint32_t tr)
{
    uint32_t m = cord_smask[tr], i, j;
    int32_t off[CORD_LIVE];
    cord_held.n = 0;
    for (i = 0; m; i++, m >>= 1) {
        const cord_t *c = &cords[i];
        const cord_dest_t *d;
        const param_desc_t *pd;
        uint32_t x;
        if (!(m & 1u)) continue;
        d = cord_dest(c->dst);
        x = d->pid - PID_TESS(0);
        pd = pid_desc(d->pid, tr);
        for (j = 0; j < cord_held.n && cord_held.x[j] != x; j++)
            ;
        if (j == cord_held.n) {
            cord_held.x[j] = (uint8_t)x;
            cord_held.base[j] = (int16_t)tessera_param_get(tr, x);
            off[j] = 0;
            cord_held.n++;
        }
        off[j] += cord_steps(cord_share(c), pd->max - pd->min);
    }
    for (j = 0; j < cord_held.n; j++) {
        tessera_param_poke(tr, cord_held.x[j], cord_held.base[j] + off[j]);
        cord_held.set[j] = (int16_t)tessera_param_get(tr, cord_held.x[j]);
    }
}
/* after it: the stored settings back; one the step itself changed (an EVOLVE mutation): that change kept */
static __attribute__((noinline)) void cord_step_end(uint32_t tr)
{
    uint32_t j;
    for (j = 0; j < cord_held.n; j++) {
        int32_t now = tessera_param_get(tr, cord_held.x[j]);
        tessera_param_poke(tr, cord_held.x[j], now == cord_held.set[j] ? cord_held.base[j] :
                                               now - (cord_held.set[j] - cord_held.base[j]));
    }
    cord_held.n = 0;
}
/* a Tessera setting of track tr as its cords make it now (seq_sub.c: HUMAN, outside the generator's step) */
static __attribute__((noinline)) int32_t cord_tess_get(uint32_t tr, uint32_t x)
{
    int32_t v;
    if (tr >= TESSERA_TRACKS || !cord_smask[tr]) return tessera_param_get(tr, x);
    cord_step_begin(tr);
    v = tessera_param_get(tr, x);
    cord_step_end(tr);
    return v;
}

/* ------------------------------------------------------------ at the sequencer --- */
/* CK_SEQ: around seq.c seq_advance (outside the render, where mod_begin moves them), the track parameters the sequencer
 * reads (GATE, SWING, GLIDE at its note-ons, ARP's RATE GATE OCT) as their cords make them, each cord in turn within
 * the parameter's range; after it each one's move taken off again, the last cord first, so a change made inside stays
 * (motion playback), as cord_step_end. qmove[i]: cords[i]'s move as made (a span is at most 127) */
static int8_t cord_qmove[CORD_LIVE];
static __attribute__((noinline)) void cord_seq_begin(void)
{
    uint32_t m = cord_qall, i;
    for (i = 0; m; i++, m >>= 1) {
        const cord_t *c = &cords[i];
        const param_desc_t *pd;
        int16_t *p, was;
        if (!(m & 1u)) continue;
        pd = &TP[cord_dest(c->dst)->pid];
        p = &trk[c->dst_trk].p[cord_dest(c->dst)->pid];
        was = *p;
        *p = (int16_t)clamp(was + cord_steps(cord_share(c), pd->max - pd->min), pd->min, pd->max);
        cord_qmove[i] = (int8_t)(*p - was);
    }
}
static __attribute__((noinline)) void cord_seq_end(void)
{
    uint32_t i = CORD_LIVE;
    while (i--)
        if ((cord_qall >> i) & 1u) {
            const cord_t *c = &cords[i];
            const param_desc_t *pd = &TP[cord_dest(c->dst)->pid];
            int16_t *p = &trk[c->dst_trk].p[cord_dest(c->dst)->pid];
            *p = (int16_t)clamp(*p - cord_qmove[i], pd->min, pd->max);
        }
}

/* VELO (CK_VEL): a note-on's velocity on track tr, its cords' shares added (100 %: the whole 1..127) */
__attribute__((noinline)) uint32_t cord_vel(uint32_t tr, uint32_t vel)
{
    uint32_t m = cord_velm, i;
    int32_t s = 0;
    if (!m || !vel) return vel;
    for (i = 0; m; i++, m >>= 1)
        if ((m & 1u) && cords[i].dst_trk == tr) s += cord_share(&cords[i]);
    return (uint32_t)clamp((int32_t)vel + (s * 127 + (s < 0 ? -16384 : 16384)) / 32768, 1, 127);
}

/* organic.c organic_tick, each block: track tr's TIDE SPEED and SWARM RATE as their cords make them (0: none on them) */
static __attribute__((noinline)) int cord_org(uint32_t tr, int32_t *speed, int32_t *rate)
{
    if (tr >= TESSERA_TRACKS || !((cord_omask >> tr) & 1u)) return 0;
    cord_step_begin(tr);
    *speed = tessera_param_get(tr, TX_ORG_SPEED);
    *rate = tessera_param_get(tr, TX_ORG_RATE);
    cord_step_end(tr);
    return 1;
}
