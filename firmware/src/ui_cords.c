/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* MODS (LFO family; MOD's place: its page hidden, ui.c page_visible; tessera-notes/docs/design/phase2/cords.png): the cords (cord.c)
 * four to a screen, as MOD's rows:
 * "2  [2] ENV -> [4] DECAY  -25 %" over the amount's bar from the middle; the cord KNOB 2 is on: a card. The knobs as
 * MOD's: KNOB 1 the source (--, then the selected track's LFO .., the others' after), 2 the cord, 3 the destination (--, then the selected track's
 * groups, SOUND ..: cu_walk), 4 the amount. A cord without a source is a fixed move: KNOB 4 its OFFSET. OCT+: a bipolar source's direction, +- (both
 * ways from the knob) or + (folded to 0..1: one way, "+" after its name), then GATE (">" after its name, Mono "^": all while the
 * source is over a threshold, none under it; OCT- held + KNOB 4 sets the threshold); the mod's own (cord.h uni), not
 * the LFO page's POL BI/UNI (cord.c cord_lfo_raw); then HOLD ("=" after its name: the source as +-, sampled once a
 * bar of the destination's track and held). A mod of mods (onto M1 AMT ..) adds to its mod's move, or with OCT- held +
 * KNOB 3 right SCALEs it ("M3*": times 0..1, a VCA; cord.c cord_vca_mask). Included by ui_pages.c. */

static int32_t accel(uint32_t role, int32_t s, int32_t range);                       /* ui_input.c */
static int32_t list_accel(uint32_t role, int32_t s, uint32_t total, uint32_t *fast);
static uint8_t cord_ui_sel;                             /* the cord KNOB 2 is on: 0 .. CORD_LIVE - 1 */

/* every frame (ui_input): a route of MOD's that came in (a project, a sound) into a cord (cord.c cord_adopt); no
 * room: MODS FULL, once for each route more left */
static void cu_adopt(void)
{
    static uint32_t was;
    uint32_t left = cord_adopt();
    if (left > was) ui_message("MODS FULL");
    if (left != was) ui.force = 1;
    was = left;
}

#if TESS_MPE
#define CU_SPT0 (CS_ENERGY + 2u)                        /* a track's sources (LFO .. OCHD8, then EOC, IN and SLIDE, added later) */
#else
#define CU_SPT0 (CS_ENERGY + 1u)                        /* a track's sources (LFO .. OCHD8, then EOC and IN, added later) */
#endif
#if TESS_LFO_SLOPE
#define CU_SPTL (CU_SPT0 + 2u)                          /* .. then LFO 90 and LFO X2 */
#else
#define CU_SPTL CU_SPT0
#endif
#define CU_SPT (CU_SPTL + 2u * TESS_HITS)               /* .. then HITS and BUSY */
#define CU_NPRJ0 (CS_EOC - CS_ENERGY)                  /* the project's sources: ENERGY .. BUS B, */
#define CU_NPRJ1 (CU_NPRJ0 + (TESS_BUS_CD ? 2u : 0u))   /* .. then BUS C, BUS D, */
#if TESS_LF_SRC
#define CU_NPRJ (CU_NPRJ1 + (TESSERA_MIDI_ONLY ? 6u : 4u) + (TESS_SIDE ? 1u : 0u) + (TESS_KICK_SRC ? 2u : 0u) + \
                 (TESS_HIT ? 1u : 0u) + (TESS_STAGES ? 1u : 0u) + (TESS_BREATH ? 1u : 0u))   /* .. then CROW 1, CROW 2 (Tessera
                                                         * MIDI's), XFADE, SECTION, PHRASE, PIECE, SIDE (Cosmati's) */
#else
#define CU_NPRJ (CU_NPRJ1 + (TESSERA_MIDI_ONLY ? 6u : TESS_MIDI_FX ? 1u : 0u))   /* .. then XFADE */
#endif
#if TESSERA_MIDI_ONLY
#define CU_XF0 CS_CROW1                                 /* (the first of them) */
#else
#define CU_XF0 CS_XFADE
#endif
#if TESS_SIDE
#define CU_XF1 CS_SIDE                                  /* (the last) */
#elif TESS_LF_SRC
#define CU_XF1 CS_PIECE
#else
#define CU_XF1 CS_XFADE
#endif
#define CU_NSRC (1u + NTRK * CU_SPT + CU_NPRJ)          /* KNOB 1's list: --, track by track from the selected
                                                         * one on (T3: T3, T4, T1, T2), then the project's
                                                         * (ENERGY, the MACROs) once */
static int cu_src_trk(uint32_t s) { return s && !CS_PROJECT(s); }   /* a track's source, not the project's */
/* KNOB 3's list (cu_walk): --, then each track's destinations from the selected track on (T3 selected: T3, T4, T1,
 * T2), group by group (the list's title names the group: "T3 FEEL"), only those that act on the track's
 * MODE (a generator's own on its tracks, the pattern's on STEP tracks; the cord's own always stays), then the
 * project's (the send effects', FILL and TEMPO, the mods') once */
static int cu_global(uint32_t code) { return cord_dest(code) && cord_dest(code)->kind >= CK_GLOBAL; }   /* (CK_CORD too) */
enum { CU_G = 0xF0u, CU_SOUND = CU_G, CU_ENV, CU_LFO, CU_MIX, CU_FX, CU_GEN, CU_FEEL, CU_EVOLVE, CU_ARP, CU_MODS,
       CU_SENDS, CU_PROJECT, CU_PMODS };
static const char CU_GNAME[][8] = {"SOUND", "ENV", "LFO", "MIX", "FX", "GEN", "FEEL", "EVOLVE", "ARP", "MODS",
                                   "SEND FX", "PROJECT", "MODS"};
/* the list's order: a group's mark (CU_SOUND ..), then its codes; every listed code once (ui_test). A track's
 * groups, then the project's (CU_SENDS on); a generator's own first in GEN, the general ones after */
static const uint8_t CU_ORDER[] = {
    CU_SOUND, CD_PITCH, CD_CUTOFF, CD_SHAPE, CD_GAIN, CD_E1, CD_E2, CD_E3, CD_E4, CD_E5, CD_E6, CD_E7, CD_E8,
    CU_ENV, CD_ATTACK, CD_DECAY, CD_SUSTAIN, CD_RELEASE, CD_ENV_FLT, CD_ENV_PIT, CD_ENV_SHP,
    CU_LFO, CD_LFO_RATE, CD_LFO_DEPTH, CD_LFO_PIT, CD_LFO_FLT, CD_LFO_SHP, CD_LFO_AMP,
#if TESS_LFO_SLOPE
    CD_LFO_RST,
#endif
    CU_MIX, CD_LEVEL, CD_PAN, CD_SPREAD, CD_FX_SEND, CD_FX_SEND2, CD_FX_SEND3, CD_PLAY, CD_CC,
    CU_FX, CD_FX1_MIX, CD_FX1_RATE, CD_FX1_CHAR, CD_FX2_MIX, CD_FX2_RATE, CD_FX2_CHAR, CD_FX3_MIX, CD_FX3_RATE,
    CD_FX3_CHAR,
    CU_GEN, CD_TUR_PROB, CD_TUR_LEN, CD_EUC_PULSES, CD_EUC_ROT, CD_MKV_LEAP, CD_MKV_DENS, CD_MRP_POS, CD_GRD_X,
    CD_GRD_Y, CD_GRD_DENS, CD_GRD_KICK, CD_GRD_SNR, CD_GRD_HAT, CD_GRD_TOMS, CD_BNC_SPEED, CD_BNC_ANGLE, CD_AWK_PROB,
    CD_QD_PROB, CD_CS_Y, CD_CS_SIZE, CD_CS_DENS, CD_CS_AUTO, CD_SR_START, CD_CH_PROG, CD_CH_STRUM, CD_CH_SDIR,
    CD_CH_BREATH, CD_AN_VARY, CD_AN_ECHO, CD_AN_SHIFT, CD_AN_SPACE, CD_SEQ_DIR, CD_ACC_LIMIT, CD_TW_SHIFT,
    CD_TW_DROP, CD_TW_BRANCH,
    CU_FEEL, CD_VELO, CD_TW_HUMAN, CD_SUB_HUMAN, CD_SGATE, CD_NL_LEN, CD_SSWING, CD_GLIDE, CD_SUB_SPLIT,
    CD_SUB_RATCH, CD_SUB_CHANCE, CD_CLOCK,
    CU_EVOLVE, CD_EV_AMOUNT, CD_EV_LOCK, CD_SD_GRAVITY, CD_FM_CONTRAST, CD_FM_DEVELOP,
    CU_ARP, CD_ARATE, CD_AGATE, CD_AOCT,
    CU_MODS, CD_ORG_SPEED, CD_ORG_RATE,
    CU_SENDS, CD_SF1_MIX, CD_SF1_RATE, CD_SF1_CHAR, CD_SF2_MIX, CD_SF2_RATE, CD_SF2_CHAR, CD_SF3_MIX, CD_SF3_RATE,
    CD_SF3_CHAR, CD_FX_RETURN,
    CU_PROJECT, CD_FILL, CD_TEMPO,
#if TESSERA_MIDI_ONLY
    CD_JF_RUN, CD_WS_CURVE, CD_WS_RAMP, CD_WS_FMI, CD_WS_FME, CD_WS_LPGT, CD_WS_LPGS,
#endif
    CU_PMODS, CD_M1_AMT, CD_M1_AMT + 1, CD_M1_AMT + 2, CD_M1_AMT + 3, CD_M1_AMT + 4, CD_M1_AMT + 5, CD_M1_AMT + 6,
    CD_M1_AMT + 7, CD_M1_AMT + 8, CD_M1_AMT + 9, CD_M1_AMT + 10, CD_M1_AMT + 11, CD_M1_AMT + 12, CD_M1_AMT + 13,
    CD_M1_AMT + 14, CD_M16_AMT, CD_BUS_A, CD_BUS_B,
#if TESS_BUS_CD
    CD_BUS_C, CD_BUS_D,
#endif
    CD_MOD_DEPTH,
};
/* whether destination code acts on track tr as its MODE is: a generator's own on its tracks, the general generator
 * ones (TWEAK, EVOLVE, FORM, TIMING's RATCH ..) on any generator's, PATTERN DIR and ACCUM on STEP tracks; the rest
 * (read outside the generator's step: seq.c, seq_sub.c cord_tess_get) on any track */
static int cu_acts(uint32_t code, uint32_t tr)
{
    uint32_t m = tr < TESSERA_TRACKS ? tessera.mode[tr] : TESS_ENG_OFF, own;
    switch (code) {
    case CD_TUR_PROB: case CD_TUR_LEN: own = TESS_ENG_TURING; break;
    case CD_EUC_PULSES: case CD_EUC_ROT: own = TESS_ENG_EUCLID; break;
    case CD_MKV_LEAP: case CD_MKV_DENS: own = TESS_ENG_MARKOV; break;
    case CD_MRP_POS: own = TESS_ENG_MORPH; break;
    case CD_GRD_X: case CD_GRD_Y: case CD_GRD_DENS: case CD_GRD_KICK: case CD_GRD_SNR: case CD_GRD_HAT:
    case CD_GRD_TOMS: own = TESS_ENG_GRIDS; break;
    case CD_BNC_SPEED: case CD_BNC_ANGLE: own = TESS_ENG_BOUNCE; break;
    case CD_AWK_PROB: own = TESS_ENG_AWAKE; break;
    case CD_QD_PROB: own = TESS_ENG_QUAD; break;
    case CD_CS_Y: case CD_CS_SIZE: case CD_CS_DENS: case CD_CS_AUTO: own = TESS_ENG_CONSTEL; break;
    case CD_SR_START: own = TESS_ENG_SERIES; break;
    case CD_CH_PROG: case CD_CH_STRUM: case CD_CH_SDIR: case CD_CH_BREATH: own = TESS_ENG_CHORD; break;
    case CD_AN_VARY: case CD_AN_ECHO: case CD_AN_SHIFT: case CD_AN_SPACE: own = TESS_ENG_ANSWER; break;
    case CD_SEQ_DIR: case CD_ACC_LIMIT: return m == TESS_ENG_OFF;
    case CD_TW_DROP: case CD_TW_BRANCH: case CD_NL_LEN: case CD_SUB_RATCH: case CD_SUB_CHANCE: case CD_CLOCK:
    case CD_EV_AMOUNT: case CD_EV_LOCK: case CD_SD_GRAVITY: case CD_FM_CONTRAST: case CD_FM_DEVELOP:
        return m != TESS_ENG_OFF;
    default: return 1;
    }
    return m == own;
}
/* a walk of KNOB 3's list for cord c: its length (n), c's own entry (at), entry `want`'s code, track and group */
typedef struct { uint32_t n, at, code, grp; uint8_t tr; } cu_walk_t;
static void cu_walk(const cord_t *c, uint32_t want, cu_walk_t *w)
{
    uint32_t i, k, g = CU_SOUND, from = song.sel % NTRK;   /* (the selected track first, #724) */
    w->n = 1u, w->at = 0u, w->code = CD_OFF, w->grp = 0u, w->tr = 0u;
    for (i = 0; i <= NTRK; i++) {                       /* the tracks, from the source's on; then (NTRK) the project's */
        uint32_t tr = i < NTRK ? (from + i) % NTRK : 0u;
        for (k = 0; k < sizeof CU_ORDER; k++) {
            uint32_t code = CU_ORDER[k];
            if (code >= CU_G) { g = code; continue; }
            if ((i == NTRK) != (g >= CU_SENDS) || !cord_dest(code)) continue;
#if TESSERA_MIDI_ONLY
            if (!cord_dest_live(code) && c->dst != code) continue;   /* (none in this build: cord.c; the cord's own stays) */
#endif
            if (i < NTRK && !cu_acts(code, tr) && !(c->dst == code && c->dst_trk == tr)) continue;
            if (c->dst == code && (i == NTRK || c->dst_trk == tr)) w->at = w->n;
            if (w->n == want) w->code = code, w->grp = g, w->tr = (uint8_t)tr;
            w->n++;
        }
    }
}
static uint32_t cu_ndst(const cord_t *c) { cu_walk_t w; cu_walk(c, 0u, &w); return w.n; }
#define CU_NDST cu_ndst(cord_get(cord_ui_sel))
/* TIDE listed 1, 2, 3 (its codes: TIDE 1, TIDE 3, TIDE 2, kept so projects load): the two swap places in the list */
static uint32_t cu_tide(uint32_t s) { return s == CS_APATHY ? CS_INERTIA : s == CS_INERTIA ? CS_APATHY : s; }
static uint32_t cu_src_of(const cord_t *c)
{
    if (!c->src) return 0u;
    return cu_src_trk(c->src) ? 1u + (c->src_trk + NTRK - song.sel % NTRK) % NTRK * CU_SPT +
                                    (c->src == CS_EOC ? CS_ENERGY - 1u : c->src == CS_IN ? (uint32_t)CS_ENERGY :
#if TESS_MPE
                                     c->src == CS_SLIDE ? CS_ENERGY + 1u :
#endif
#if TESS_LFO_SLOPE
                                     c->src == CS_LFOQ ? CU_SPT0 : c->src == CS_LFO2X ? CU_SPT0 + 1u :
#endif
#if TESS_HITS
                                     c->src == CS_HITS ? CU_SPTL : c->src == CS_BUSY ? CU_SPTL + 1u :
#endif
                                     cu_tide(c->src) - 1u)
#if TESS_BUS_CD
                              : c->src >= CS_BUSC && c->src <= CS_BUSD ? 1u + NTRK * CU_SPT + CU_NPRJ0 + (c->src - CS_BUSC)
#endif
#if TESS_BREATH
                              : c->src == CS_BREATH ? CU_NSRC - 1u   /* (BREATH: the very last) */
#endif
#if TESS_STAGES
                              : c->src == CS_STAGES ? CU_NSRC - 1u - TESS_BREATH   /* (STAGES: before BREATH) */
#endif
#if TESS_HIT
                              : c->src == CS_HIT ? CU_NSRC - 1u - TESS_STAGES - TESS_BREATH   /* (HIT: before STAGES) */
#endif
#if TESS_KICK_SRC
                              : c->src == CS_KICK || c->src == CS_BUILD ? CU_NSRC - 1u - TESS_HIT - TESS_STAGES - TESS_BREATH - (uint32_t)(CS_BUILD - c->src)   /* (KICK,
                                                          * BUILD: the list's last, after a gap in Tessera MIDI) */
#endif
#if TESS_MIDI_FX
                              : c->src >= CU_XF0 && c->src <= CU_XF1 ? 1u + NTRK * CU_SPT + CU_NPRJ1 + (c->src - CU_XF0)
#endif
                              : 1u + NTRK * CU_SPT + c->src - CS_ENERGY;
}
static uint32_t cu_src_at(uint32_t v, uint8_t *tr)     /* entry v of KNOB 1's list: its source, *tr its track */
{
    *tr = 0;
    if (!v) return CS_OFF;
    v--;
#if TESS_BREATH
    if (v == CU_NSRC - 2u) return CS_BREATH;           /* (BREATH: the very last) */
#endif
#if TESS_STAGES
    if (v == CU_NSRC - 2u - TESS_BREATH) return CS_STAGES;   /* (STAGES: before BREATH) */
#endif
#if TESS_HIT
    if (v == CU_NSRC - 2u - TESS_STAGES - TESS_BREATH) return CS_HIT;   /* (HIT: before STAGES) */
#endif
#if TESS_KICK_SRC
    if (v >= CU_NSRC - 3u - TESS_HIT - TESS_STAGES - TESS_BREATH)
        return CS_BUILD - (CU_NSRC - 2u - TESS_HIT - TESS_STAGES - TESS_BREATH - v);   /* (KICK, BUILD) */
#endif
#if TESS_MIDI_FX
    if (v >= NTRK * CU_SPT + CU_NPRJ1) return CU_XF0 + v - NTRK * CU_SPT - CU_NPRJ1;
#endif
#if TESS_BUS_CD
    if (v >= NTRK * CU_SPT + CU_NPRJ0) return CS_BUSC + v - NTRK * CU_SPT - CU_NPRJ0;
#endif
    if (v >= NTRK * CU_SPT) return CS_ENERGY + v - NTRK * CU_SPT;
    *tr = (uint8_t)((v / CU_SPT + song.sel) % NTRK);  /* (the tracks from the selected one on, as KNOB 3's) */
#if TESS_MPE
    if (v % CU_SPT == CS_ENERGY + 1u) return CS_SLIDE;
#endif
#if TESS_HITS
    if (v % CU_SPT >= CU_SPTL) return v % CU_SPT == CU_SPTL ? CS_HITS : CS_BUSY;
#endif
#if TESS_LFO_SLOPE
    if (v % CU_SPT >= CU_SPT0) return v % CU_SPT == CU_SPT0 ? CS_LFOQ : CS_LFO2X;
#endif
    return v % CU_SPT == CS_ENERGY - 1u ? (uint32_t)CS_EOC : v % CU_SPT == CS_ENERGY ? (uint32_t)CS_IN : cu_tide(1u + v % CU_SPT);
}
static uint32_t cu_dst_of(const cord_t *c)
{
    cu_walk_t w;
    if (!c->dst) return 0u;
    cu_walk(c, 0u, &w);
    return w.at;
}
/* KNOB 3's entry v (1 ..) into c: its destination and track */
static void cu_dst_set(cord_t *c, uint32_t v)
{
    cu_walk_t w;
    cu_walk(c, v, &w);
    c->dst = (uint8_t)w.code;
    c->dst_trk = w.tr;
}

/* the source's name, "+" after it when UNI folds it (cord.c cord_fold_on) */
static const char *cu_src_name(const cord_t *c)
{
    static char b[12];
    if (!c->src) return "--";
    str_cpy(b, cord_src_name(c->src), sizeof b - 1u);
    if (cord_fold_on(c)) str_cpy(b + str_len(b), "+", 2);
    else if (cord_gate(c)) str_cpy(b + str_len(b), LOOK(">", "^"), 2);   /* (Mono: its arrow is a ">") */
    else if (c->uni == CU_HOLD) str_cpy(b + str_len(b), "=", 2);
    return b;
}

/* an effect's RTE / CHR destination as that effect names the knob (FX1 CUT, FX1 RES on a FILTER; FX2 TIM on an ECHO),
 * as the FX page's own labels (params.c track_desc / global_desc); 0 for any other destination. mono: Mono's four
 * characters, the label and the slot (CUT1; a send effect's: S1CT ..) */
static const char *cu_fx_name(const cord_t *c, int mono)
{
    static const struct { char l[7], s[4]; } AB[] = {{"RATE", "RTE"}, {"TIME", "TIM"}, {"SIZE", "SIZ"}, {"CUT", "CUT"},
        {"CHAR", "CHR"}, {"DEPTH", "DPT"}, {"FOCUS", "FOC"}, {"JITTER", "JIT"}, {"BITE", "BIT"}, {"REPEAT", "RPT"},
        {"DECAY", "DCY"}, {"RES", "RES"}, {"DRIVE", "DRV"}, {"FOLD", "FLD"}};
    static char b[8];
    uint32_t slot, knob, i;
    int send;
    const param_desc_t *d;
    const char *ab = 0;
    if (c->dst >= CD_FX1_MIX && c->dst <= CD_FX3_CHAR) send = 0, slot = (c->dst - CD_FX1_MIX) / 3u, knob = (c->dst - CD_FX1_MIX) % 3u;
    else if (c->dst >= CD_SF1_MIX && c->dst <= CD_SF3_CHAR) send = 1, slot = (c->dst - CD_SF1_MIX) / 3u, knob = (c->dst - CD_SF1_MIX) % 3u;
    else return 0;
    if (!knob) return 0;                                /* (MIX: as it is) */
    d = send ? global_desc(G_MFXTYPE + slot * FX_PARAMS + 1u + knob)
             : track_desc(&trk[c->dst_trk % NTRK], P_FXTYPE + slot * FX_PARAMS + 1u + knob);
    for (i = 0; i < sizeof AB / sizeof AB[0] && !ab; i++)
        if (str_eq(d->label, AB[i].l)) ab = AB[i].s;
    if (!ab) return 0;
    if (mono) {                                         /* CUT1 (the track's chip beside it); a send's S1 + two */
        if (send) { b[0] = 'S'; b[1] = (char)('1' + slot); b[2] = ab[0]; b[3] = ab[2]; b[4] = 0; }
        else { str_cpy(b, ab, 4); b[3] = (char)('1' + slot); b[4] = 0; }
        return b;
    }
    b[0] = send ? 'S' : 'F'; b[1] = send ? 'F' : 'X'; b[2] = (char)('1' + slot); b[3] = ' ';
    str_cpy(b + 4, ab, 4);
    return b;
}

#if TESSERA_MIDI_ONLY
/* a CC mod's TYPE and number as its row and messages say them (cord.c cord_cct) */
static void cu_cc_text(char *b, uint32_t i)
{
    static const char *const T[CCT_N] = {"CC ", "CC14 ", "NRPN ", "BEND", "PRESS"};
    str_cpy(b, T[cord_cct[i] % CCT_N], 8);
    if (cord_cct[i] < CCT_BEND) fmt_int(b + str_len(b), (int32_t)cord_cc_n14(i));
}
/* the device template on CC mod i's track (FX > PROGRAM's DEVICE, tpl.c): 0 none */
static const tpl_t *cu_tpl(uint32_t i)
{
    int32_t v = tpl_track(cord_get(i)->dst_trk % NTRK);
    return v > 0 ? tpl_params((uint32_t)v - 1u) : 0;
}
/* the control of template t that CC mod i sends (its TYPE and number the same): its index, -1 none */
static int32_t cu_tpl_at(const tpl_t *t, uint32_t i)
{
    uint32_t k;
    for (k = 0; t && cord_cct[i] < CCT_BEND && k < t->n; k++)
        if (TPL_TYPE(t->p[k].msg) == cord_cct[i] && TPL_NUM(t->p[k].msg) == cord_cc_n14(i)) return (int32_t)k;
    return -1;
}
/* that control's name into b (TPL_PNAME + 1 bytes): 1 there ("CUTOFF" in place of "CC 74") */
static int cu_tpl_name(char *b, uint32_t i)
{
    const tpl_t *t = cu_tpl(i);
    int32_t k = cu_tpl_at(t, i);
    if (k < 0) return 0;
    memcpy(b, t->p[k].name, TPL_PNAME);
    b[TPL_PNAME] = 0;
    return 1;
}
#endif
/* a destination's name: E1..E8 by the destination track's engine (as MOD names them); an effect's RTE, CHR by the
 * effect (cu_fx_name) */
static const char *cu_dst_name(const cord_t *c)
{
    const char *fx = cu_fx_name(c, 0);
    if (fx) return fx;
    if (c->dst == CD_CC && c >= cord_get(0) && c < cord_get(0) + CORD_LIVE) {   /* CC OUT: "CC 74", its number */
        static char b[TESSERA_MIDI_ONLY ? 12 : 8];
#if TESSERA_MIDI_ONLY
        if (!cu_tpl_name(b, (uint32_t)(c - cord_get(0))))   /* (a device template's control: its name) */
            cu_cc_text(b, (uint32_t)(c - cord_get(0)));     /* ("CC14 1", "NRPN 300", "BEND", "PRESS") */
#else
        str_cpy(b, "CC ", sizeof b);
        fmt_int(b + 3, (int32_t)cord_cc_num((uint32_t)(c - cord_get(0))));
#endif
        return b;
    }
    if (c->dst >= CD_E1 && c->dst <= CD_E8)
        return mod_dst_name(&trk[c->dst_trk % NTRK], MD_E1 + (c->dst - CD_E1));
    return cord_dest(c->dst) ? cord_dest(c->dst)->name : "--";
}

/* what a track's CUTOFF or SHAPE moves on its engine (MANUAL "CUTOFF and SHAPE per engine"): the knob's name, ""
 * where the engine has nothing there; 0 for any other destination */
static const char *cu_eng_dst(const cord_t *c)
{
    static const struct { uint8_t e; char cut[5], shp[5]; } T[] = {
#if MELODEE_SID
        {3, "CUT", "PW"},                                             /* SID */
#endif
#if MELODEE_PLAITS
        {21, "TMBR", "MRPH"},                                         /* MACRO */
#endif
#if MELODEE_PHASE
        {15, "DCW", "DCW"},                                           /* PHASE: CUT and SHP both bend DCW */
#endif
        {6, "CUT", "PW"}, {19, "CUT", "PW"},                          /* TRIO ORACLE */
        {11, "FREQ", "COLR"}, {5, "VOWL", "BUZZ"},                     /* NOISE VOICE */
        {12, "MLVL", "FB"}, {9, "BRIT", ""},                           /* FM6 PHYS */
    };
    uint32_t i, e;
    if (c->dst != CD_CUTOFF && c->dst != CD_SHAPE) return 0;
    e = trk[c->dst_trk % NTRK].engine;
    for (i = 0; i < sizeof T / sizeof T[0]; i++)
        if (T[i].e == e) return c->dst == CD_CUTOFF ? T[i].cut : T[i].shp;
    return "";                                          /* (WHEEL, DRUM) */
}

/* Mono's four characters for a destination: a mod's move "M3%" (M3 AMT: Mono's abbreviation would read "M3MT"), else
 * the name, abbreviated where it is drawn */
static const char *cu_dst_mono(const cord_t *c)
{
    static char b[8];
    if (c->dst == CD_CC) {                              /* (CC OUT: "CC74", three digits "C119") */
        const char *n;
#if TESSERA_MIDI_ONLY
        if (c >= cord_get(0) && c < cord_get(0) + CORD_LIVE && cu_tpl_name(b, (uint32_t)(c - cord_get(0)))) {
            b[4] = 0;                                   /* (a device template's control: its name's first four) */
            return b;
        }
#endif
        n = cu_dst_name(c) + 3;
        b[0] = 'C'; b[1] = 'C';
        str_cpy(b + (str_len(n) > 2u ? 1 : 2), n, 4);
        return b;
    }
    if (cu_fx_name(c, 1)) return cu_fx_name(c, 1);    /* (an effect's knob: CUT1, S1CT) */
    if (c->dst < CD_M1_AMT || c->dst > CD_M16_AMT) return cu_dst_name(c);
    b[0] = 'M';
    fmt_int(b + 1, (int32_t)(c->dst - CD_M1_AMT + 1u));
    str_cpy(b + str_len(b), cord_vca_mask() >> (uint32_t)(c - cord_get(0)) & 1u ? "*" : "%", 2);   /* (SCALE: "M3*",
                                                         * times; c: one of cords[], as every row's) */
    return b;
}

/* the move's percentage as "+40 %" (an amount, or a fixed cord's offset) */
static int32_t cu_pct(const cord_t *c) { return c->src ? c->amount : c->offset; }
/* the move now (the bar): as a mod of mods turns it (cord.c cord_move), else as set */
static int32_t cu_now(const cord_t *c) { return cord_move((uint32_t)(c - cord_get(0))); }
static void cu_pct_text(char *b, int32_t v)
{
    char n[8];
    fmt_int(n, v < 0 ? -v : v);
    b[0] = v < 0 ? '-' : v > 0 ? '+' : ' ';
    str_cpy(b + 1, n, 8);
    str_cpy(b + str_len(b), " %", 3);
}

/* a chip: the track's number on its colour, then the name */
static void cu_chip(int32_t x, int32_t y, int32_t w, uint32_t tr, const char *s, int on, int has_trk, uint16_t bg)
{
    uint16_t fill = on ? ux_mix(bg, T_THEME, 30) : ux_mix(bg, T_LINE, 50);
    char num[2] = {(char)('1' + (tr & (NTRK - 1u))), 0};
    cv_rrect(x, y, w, 18, 5, fill, bg);
    if (has_trk) {
        cv_rrect(x + 3, y + 3, 12, 12, 3, on ? T_TRK(tr) : T_DIM, fill);
        cv_text_on(x + 6, y + 4, &AF_X, num, T_BG, on ? T_TRK(tr) : T_DIM);
        x += 14;
        w -= 14;
    }
    cv_free_text(x + 4 + (w - 8 - (text_w(&AF_X, s) < w - 8 ? text_w(&AF_X, s) : w - 8)) / 2, y + 4, &AF_X, s,
                 on ? T_TEXT : T_DIM, fill, w - 8);
}

/* MOD SCOPE (gap G14; mscope.c samples, ui_mono.c mo_scope draws): OCT- held on MODS shows the picked mod's move over
 * time under its row, in the other three rows' place; letting go, the rows again. 1 while shown (cu_scope_draw) */
static uint8_t cu_scope;
static uint8_t cu_pin;                                  /* pinned: shown without OCT- (OCT- held + OCT+; OCT- or leaving
                                                         * MODS lets it go; RAM only, never saved; ui_input.c) */
static uint8_t cu_thr_t;                                /* frames left of a GATE's threshold drawn across (KNOB 4) */
/* the cord shown in row k of four: the screenful, or with the scope under it the picked one alone; CORD_LIVE none */
static uint32_t cu_slot(uint32_t k)
{
    if (cu_scope) return k ? CORD_LIVE : cord_ui_sel;
    return cord_ui_sel / 4u * 4u + k;
}

#define CU_LED_X 9                                      /* 8 x 8 at (9, a row's y + 28) */
#define CU_LED_Y 28
#define CU_BAR_X 24                                     /* the move: 210 x 9 at (24, a row's y + 27), the bar 206 long */
#define CU_BAR_W 210
#define CU_BAR_Y 27
/* cord i's light and move now, as cu_leds keeps them: its key (the light's level 0..8 in the low four bits), *s its
 * share, *bk where its mark is */
static uint8_t cu_state(uint32_t i, const cord_t *c, int32_t *s, uint8_t *bk)
{
    int on = cord_live(c) || cord_src_only(c);           /* (no destination yet: its source, cord.c) */
    int32_t v = *s = on ? cord_share(c) : 0;            /* (no destination: the source by its AMOUNT, as with one) */
    uint8_t lv = (uint8_t)(on ? 1 + clamp((v < 0 ? -v : v) * 7 / 32768, 0, 7) : 0);
    *bk = (uint8_t)(clamp(v, -32768, 32768) * 103 / 32768 + 104);   /* (the mark's x, 1 .. 207) */
    return (uint8_t)(lv | (i == cord_ui_sel) << 4 | (ux.pal & 7u) << 5);
}
static uint8_t cu_led_was[4];                           /* (cu_leds: the step each light shows; a row redrawn: none) */
static uint8_t cu_bar_was[4];                           /* (and where each row's live mark is) */
static int8_t cu_mv_was[4];                             /* (and its move now: a mod of mods turns it) */
static uint8_t cu_rows_sent;                            /* (Mono: cu_rows sent the rows, their moves and lights in them) */
#define CU_Y 22                                         /* the rows: 48 px each from y 22 (as MOD's), the chips at 220 */
#define CU_H 48
static void cu_rows(void)
{
    static uint32_t sig;
    uint32_t k, sg = cord_ui_sel * 7u + ux.gen * 977u + ux.pal * 31u + cu_scope * 7919u;
    for (k = 0; k < CORD_LIVE; k++) {
        const uint8_t *b = (const uint8_t *)cord_get(k);
        uint32_t i;
        for (i = 0; i < sizeof(cord_t); i++)
            sg = (sg ^ b[i]) * 16777619u;
        sg = (sg ^ cord_cc_num(k)) * 16777619u;         /* (a CC mod's number: "CC 74") */
    }
    for (k = 0; k < NTRK; k++)
        sg = (sg ^ trk[k].engine) * 16777619u;          /* (E1..E8's names) */
    if (!ui.force && sg == sig)
        return;
    sig = sg;
    memset(cu_led_was, 0xFF, sizeof cu_led_was);        /* (the rows over their lights and moves: cu_leds again) */
    memset(cu_bar_was, 0xFF, sizeof cu_bar_was);
    UZ(uz_list_set(EN_K2, EN_K4, (int32_t)cord_ui_sel, (int32_t)cu_slot(0), 1));   /* (zones: KNOB 2 the mod, KNOB 4
                                                         * its amount, OCT+ its BI / UNI / GATE / HOLD) */
#if TESS_HAS_POINTER
    if (!cv_under)                                      /* (under a picker: its list's zones stay) */
        uz_begin(UZ_G_LIST);
#endif
    for (k = 0; k < 4u; k++) {
        uint32_t i = cu_slot(k);
        const cord_t *c = cord_get(i);
        int sel = i == cord_ui_sel, on;
        if (i >= CORD_LIVE) continue;
#if TESS_HAS_POINTER
        {                                               /* (zones: its SOURCE and DESTINATION, a click their picker,
                                                         * then the row; Mono cells, mo_cu_row's places) */
            int32_t y = (CU_Y + (int32_t)k * CU_H) / 2;
            char nb[4];
            uz_add(UZ_G_LIST, UZ_PICK, 12, y, 34, 10, EN_K1, EN_K2, (int32_t)i, "SOURCE", cu_src_name(c));
            uz_add(UZ_G_LIST, UZ_PICK, 53, y, 35, 10, EN_K1 + 2, EN_K2, (int32_t)i, "DEST", cu_dst_mono(c));   /* (to x 88: clear of the amount, "+24%" from 92) */
            fmt_int(nb, (int32_t)(i + 1u));
            uz_add(UZ_G_LIST, UZ_ROW, 1, y, 118, CU_H / 2 - 1, EN_K2, EN_K4, (int32_t)i, nb, "MOD");
        }
#endif
        on = cord_live(c);
        uint16_t bg = sel ? T_LIFT : T_BG;
        int32_t a = cu_pct(c);
        char b[16];
#if MELODEE_LOOK
        mo_cu_row(i + 1u, c, sel, on);
        {                                               /* its move and light in the row, sent with it once: not the
                                                         * row blank under them, then they (all four flickered as
                                                         * KNOB 2 scrolled) */
            int32_t s;
            uint8_t bk;
            cu_led_was[k] = cu_state(i, c, &s, &bk);
            cu_bar_was[k] = bk;
            cu_mv_was[k] = (int8_t)cu_now(c);
            cv_oy = CU_BAR_Y;
            mo_cu_bar(c, s, CU_BAR_X);
            cv_oy = CU_LED_Y;
            mo_cu_led(cu_led_was[k] & 15u, CU_LED_X);
            cv_oy = 0;
        }
        cv_blit(0, (uint32_t)(CU_Y + (int32_t)k * CU_H));
        cu_rows_sent = 1;
        continue;
#endif
        cv_begin(240, CU_H, T_BG);
        if (sel) {
            cv_rrect(4, 1, 232, CU_H - 4, 7, T_THEME, T_BG);
            cv_rrect(5, 2, 230, CU_H - 6, 6, bg, T_THEME);
        }
        fmt_int(b, (int32_t)(i + 1u));
        cv_text_on(i + 1u >= 10u ? 8 : 12, 7, &AF_S, b, sel ? T_THEME : T_MID, bg);
        cu_chip(26, 6, 74, c->src_trk, cu_src_name(c), c->src != CS_OFF, cu_src_trk(c->src), bg);
        cv_rect(104, 14, 10, 2, on ? T_MID : T_DIM);    /* an arrow */
        cv_line(110, 11, 113, 14, on ? T_MID : T_DIM);
        cv_line(110, 17, 113, 14, on ? T_MID : T_DIM);
        cu_chip(118, 6, 74, c->dst_trk, cu_dst_name(c), c->dst != CD_OFF, c->dst != CD_OFF && !cu_global(c->dst), bg);
        cu_pct_text(b, a);
        cv_text_r(232, 9, &AF_X, b, on ? (sel ? T_THEME : T_SEC) : T_DIM, bg);
        cv_blit(0, (uint32_t)(CU_Y + (int32_t)k * CU_H));   /* (its move: cu_leds) */
    }
}

/* a row's activity light under its number (tessera-notes/docs/design/phase2/cords.png): how far the cord moves its destination
 * now (cord.c cord_share: the source by the amount, and the offset), in 8 steps of the theme's colour; and its move,
 * the bar from the middle (its AMOUNT, or OFFSET; a +- mod's both ways), with a mark where it moves the destination
 * now. Each its own small
 * canvas, sent when it changes */
static void cu_bar(uint32_t k, const cord_t *c, int sel, int32_t s)
{
    uint16_t bg = sel ? T_LIFT : T_BG;
    int on = cord_live(c);
    int32_t a = cu_now(c), m = 104, x = 2 + (a + 100) * 206 / 200, lx = m + clamp(s, -32768, 32768) * 103 / 32768;
    int32_t d = x < m ? m - x : x - m;
#if MELODEE_LOOK
    cv_begin(CU_BAR_W, 9, T_BG);                        /* (Mono: MO_BG) */
    mo_cu_bar(c, s, 0);
    cv_blit(CU_BAR_X, (uint32_t)(CU_Y + (int32_t)k * CU_H + CU_BAR_Y));
    return;
#endif
    cv_begin(CU_BAR_W, 9, bg);
    cv_rect(2, 3, 206, 3, T_LINE);
    if (a)                                              /* (+-: both ways, as mo_cu_bar) */
        cv_rect(cord_bip(c) ? m - d : x < m ? x : m, 3, cord_bip(c) ? 2 * d : d, 3,
                on ? (sel ? T_THEME : ux_mix(bg, T_THEME, 60)) : T_DIM);
    cv_rect(m, 1, 1, 7, T_MID);
    if (on && c->src)                                   /* (a fixed OFFSET: no mark, the bar says it) */
        cv_rect(lx - 1, 0, 3, 9, T_TEXT);
    cv_blit(CU_BAR_X, (uint32_t)(CU_Y + (int32_t)k * CU_H + CU_BAR_Y));
}
static void cu_leds(void)
{
    uint8_t *was = cu_led_was;
    uint32_t k;
    if (cu_rows_sent) {                                 /* (Mono: in the rows just sent. Not again: a mark moved on
                                                         * since went out twice, the selected row flickered as KNOB 4
                                                         * turned its AMOUNT, 3.5-beta5) */
        cu_rows_sent = 0;
        return;
    }
    for (k = 0; k < 4u; k++) {
        uint32_t i = cu_slot(k);
        const cord_t *c = cord_get(i);
        if (i >= CORD_LIVE) continue;
        int32_t s;
        uint8_t bk, key = cu_state(i, c, &s, &bk), lv = key & 15u;
        uint16_t bg = i == cord_ui_sel ? T_LIFT : T_BG;
        if (ui.force || bk != cu_bar_was[k] || cu_now(c) != cu_mv_was[k]) {
            cu_bar_was[k] = bk;
            cu_mv_was[k] = (int8_t)cu_now(c);
            cu_bar(k, c, i == cord_ui_sel, s);
        }
        if (!ui.force && key == was[k])
            continue;
        was[k] = key;
#if MELODEE_LOOK
        cv_begin(8, 8, T_BG);
        mo_cu_led(lv, 0);
#else
        cv_begin(8, 8, bg);
        if (lv)
            cv_disc(4, 4, 6, lv > 1 ? ux_mix(T_DIM, T_THEME, (lv - 1) * 100 / 7) : T_DIM, 0);   /* (T_DIM: on either row) */
#endif
        cv_blit(CU_LED_X, (uint32_t)(CU_Y + (int32_t)k * CU_H + CU_LED_Y));
    }
}

/* every frame on MODS, before the rows: the picked mod sampled (mscope.c; off MODS not), and while OCT- is held
 * the scope under its row, drawn when a column came in */
#if TESSERA_MIDI_ONLY
/* each frame on MODS: OCT- held on a CC mod (not BEND, PRESS) learns, a CC that came sets its number (CC14 keeps its
 * type for 1..31; else a plain CC) and its channel (midi_control.c cu_learn_on) */
static void cu_learn_tick(int held)
{
    int32_t g = cu_learn_got;
    char b[20];
    cu_learn_on = (uint8_t)(held && cord_get(cord_ui_sel)->dst == CD_CC && cord_cct[cord_ui_sel] < CCT_BEND);
    if (g < 0) return;
    cu_learn_got = -1;
    if (!cu_learn_on) return;
    if (cord_cct[cord_ui_sel] != CCT_CC14 || (g & 127) > 31 || !(g & 127)) cord_cc_type(cord_ui_sel, CCT_CC);
    cord_cc_set14(cord_ui_sel, (uint32_t)g & 127u);
    cord_cch[cord_ui_sel] = (uint8_t)((g >> 8 & 15) + 1);
    str_cpy(b, "LEARNED ", sizeof b);
    cu_cc_text(b + str_len(b), cord_ui_sel);
    str_cpy(b + str_len(b), " CH", 4);
    fmt_int(b + str_len(b), cord_cch[cord_ui_sel]);
    ui_message(b);
}
#endif
static void cu_scope_draw(int held)                     /* held: OCT- held, nothing over the page (ui_pages.c) */
{
    static uint32_t was;
    const cord_t *c = cord_get(cord_ui_sel);
    uint32_t key;
#if TESSERA_MIDI_ONLY
    cu_learn_tick(held);
#endif
    mscope_take(cord_ui_sel);
    cu_scope = (uint8_t)(MELODEE_LOOK && held);
    cu_thr_t -= (uint8_t)(cu_thr_t != 0u);
#if MELODEE_LOOK
    key = mscope.col | (uint32_t)mscope.bars << 8 | (uint32_t)cord_ui_sel << 16 | (ux.pal & 7u) << 21 |
          (uint32_t)mscope.full << 24 | (uint32_t)cu_scope << 25 | (ux.gen & 15u) << 26;
    if (cord_gate(c))                                   /* (its threshold, shut or open, across or the wedges) */
        key = key * 31u + (uint8_t)c->offset * 4u + (uint32_t)cord_gate_on(c) * 2u + (cu_thr_t != 0u);
    if (!cu_scope || (!ui.force && key == was)) {
        was = cu_scope ? key : 0u;
        return;
    }
    if (!was || ui.force)                               /* (just opened: the 20 under it, the rows' 144 less 124) */
        lcd_fill(0, CU_Y + CU_H + 124, 240, 3 * CU_H - 124, T_BG);
    was = key;
    cv_begin(240, 124, T_BG);                           /* (the canvas's most, gfx.c CV_MAX: 124 of the rows' 144, */
    mo_scope(2, 58, cu_src_trk(c->src) ? (int32_t)c->src_trk : -1, cu_thr_t != 0u);   /* up to the picked row) */
    cv_blit(0, (uint32_t)(CU_Y + CU_H));
#else
    (void)was, (void)key, (void)c;
#endif
}

/* the chips under the rows (ui_draw.c draw_columns): KNOB 1 the source, 2 the cord, 3 the destination, 4 the move */
static void cu_columns(void)
{
    const cord_t *c = cord_get(cord_ui_sel);
    char val[24], src[16];
    if (c->src && !cu_src_trk(c->src))                  /* (the project's: no track) */
        str_cpy(src, cord_src_name(c->src), sizeof src);
    else if (c->src) {
        src[0] = 'T'; src[1] = (char)('1' + c->src_trk); src[2] = ' ';
        str_cpy(src + 3, cord_src_name(c->src), sizeof src - 3);
    } else
        str_cpy(src, "--", sizeof src);
    draw_column(0, "", src, c->src ? (cord_bip(c) ? "+-" : "+") : "",   /* (the bar: both ways, or one) */
                c->src ? VAL(0u) : T_DIM, -1, ICON_NONE);
    fmt_int(val, (int32_t)cord_ui_sel + 1);
    draw_column(1, "MOD", val, CORD_LIVE > 16u ? "/32" : "/16", VAL(1u), (int32_t)cord_ui_sel * 1000 / (CORD_LIVE - 1u), ICON_NONE);
    if (c->dst && cu_global(c->dst))
        str_cpy(val, LOOK(cu_dst_name(c), cu_dst_mono(c)), sizeof val);
    else if (c->dst) {
        val[0] = 'T'; val[1] = (char)('1' + c->dst_trk); val[2] = ' ';
        str_cpy(val + 3, cu_dst_name(c), sizeof val - 3);
        if (cu_fx_name(c, 1) && LOOK(0, col_style != CS_CAPTURE))
            str_cpy(val, cu_fx_name(c, 1), sizeof val);  /* (Mono's chip: the effect's knob and slot, as the row: CUT1) */
        else if (cu_eng_dst(c) && *cu_eng_dst(c) && LOOK(0, col_style != CS_CAPTURE))
            str_cpy(val + 3, cu_eng_dst(c), sizeof val - 3);   /* (Mono's chip: the engine's knob, as the row: T3ML) */
        else if (cu_eng_dst(c)) {                       /* (CUTOFF, SHAPE: and what it moves, said) */
            str_cpy(val + str_len(val), " ", 2);
            str_cpy(val + str_len(val), *cu_eng_dst(c) ? cu_eng_dst(c) : "NONE", 5);
        }
    } else
        str_cpy(val, "--", sizeof val);
    draw_column(2, "", val, "", c->dst ? VAL(2u) : T_DIM, -1, ICON_NONE);
    cu_pct_text(val, cu_pct(c));
    draw_column(3, c->src ? "" : "OFS", val, "", cu_pct(c) ? VAL(3u) : T_DIM, (cu_pct(c) + 100) * 1000 / 200, ICON_NONE);
}

/* KNOB 1's and 3's lists for the picker (ui_popup.c): their length and the cord's entry; 0: no list on that knob */
static int cu_pick(uint32_t col, int32_t *count, int32_t *cur)
{
    const cord_t *c = cord_get(cord_ui_sel);
    if (col != 0u && col != 2u)
        return 0;
    *count = (int32_t)(col ? CU_NDST : CU_NSRC);
    *cur = (int32_t)(col ? cu_dst_of(c) : cu_src_of(c));
    return 1;
}
/* entry i of a list: its name, its track (-1: none, the "--" first; the project's ENERGY and send effects) */
static const char *cu_pick_name(uint32_t col, int32_t i, int32_t *tr)
{
    cord_t c = {0};
    *tr = -1;
    if (i <= 0)
        return "--";
    if (col == 0u) {
        uint8_t t;
        uint32_t s = cu_src_at((uint32_t)i, &t);
        if (cu_src_trk(s)) *tr = t;                     /* (ENERGY, the MACROs: the project's) */
        return cord_src_name(s);
    }
    c = *cord_get(cord_ui_sel);                         /* (its source and destination: the list's order) */
    cu_dst_set(&c, (uint32_t)i);
    *tr = cu_global(c.dst) ? -1 : c.dst_trk;
#if TESSERA_MIDI_ONLY
    if (c.dst == CD_CC && i == (int32_t)cu_dst_of(cord_get(cord_ui_sel)))
        return cu_dst_name(cord_get(cord_ui_sel));      /* (the mod's own CC: its number, "CC 3", or the template's
                                                         * name; cu_dst_name names only a mod in the table) */
#endif
    return cu_dst_name(&c);
}
#if TESSERA_MIDI_ONLY
/* the picked mod's CC map (TYPE, number, channel) for the picker's signature: OCT- held + KNOB 3 turns the number with
 * the list open, which redraws as it turns (ui_popup.c pick_draw) */
static uint32_t cu_pick_sig(void)
{
    return cord_cc_n14(cord_ui_sel) * 17u + cord_cct[cord_ui_sel] * 5u + cord_cch[cord_ui_sel] * 257u;
}
#endif

/* KNOB 3's list's title: the group of entry i, "T3 FEEL" (the project's: "SEND FX"); "" for -- */
static void cu_pick_title(char *b, int32_t i)
{
    cu_walk_t w;
    b[0] = 0;
    if (i <= 0) return;
    cu_walk(cord_get(cord_ui_sel), (uint32_t)i, &w);
    if (!w.grp) return;
    if (w.grp < CU_SENDS)
        b[0] = 'T', b[1] = (char)('1' + w.tr), b[2] = ' ', b[3] = 0;
    str_cpy(b + str_len(b), CU_GNAME[w.grp - CU_G], 12);
}

/* entry i's label in Mono's list (ui_mono.c mo_pick): "T1 SLEW", as KNOB 1's and 3's values ("T1 LFO", the rows'
 * codes T1SL); the project's without a track. b: 20 bytes */
static void cu_pick_label(char *b, uint32_t col, int32_t i, int32_t *tr)
{
    const char *s = cu_pick_name(col, i, tr);
    b[0] = 0;
    if (*tr >= 0)
        b[0] = 'T', b[1] = (char)('1' + (*tr & (NTRK - 1))), b[2] = ' ', b[3] = 0;
    str_cpy(b + str_len(b), s, 20u - str_len(b));
}

/* OCT+ on MODS: how the cord reads its source, +- -> + -> GATE -> HOLD -> +- (a source that is 0..1 already: + ->
 * GATE -> HOLD -> +). To
 * GATE: the threshold (OFFSET) starts at the middle of a bipolar source, at 50 % of a 0..1 one */
static void cu_polarity(void)
{
    cord_t c = *cord_get(cord_ui_sel);
    int bip;
    if (!c.src) {
        ui_message("NO SOURCE");
        return;
    }
    bip = cord_bipolar(c.src, c.src_trk);
    c.uni = c.uni == CU_HOLD ? (bip ? CU_BI : CU_UNI) : c.uni == CU_GATE ? CU_HOLD : c.uni == CU_UNI || !bip ? CU_GATE : CU_UNI;
    c.offset = c.uni == CU_GATE ? (bip ? 0 : 50) : 0;
    (void)cord_set(cord_ui_sel, &c);
    if (c.uni == CU_GATE) {
        char b[24];
        str_cpy(b, "GATE OVER ", sizeof b);
        cu_pct_text(b + str_len(b), c.offset);
        ui_message(b);
    } else
        ui_message(c.uni == CU_HOLD ? "HOLD A BAR" : c.uni ? "+ ONE WAY" : "+- BOTH WAYS");   /* (HOLD: OCT- held +
                                                         * KNOB 1 its clock, HOLD ON T1 NOTES ..) */
    ui.force = 1;
}
/* MODS' sheet, Clear mod: the picked mod back to empty (no source, destination or move, +-; not a SCALE, CC 1). Mods
 * that move it (M AMT) stay. Nothing set: NOTHING THERE */
static void cu_clear(void)
{
    static const cord_t none;                           /* (CS_OFF, CD_OFF, 0, 0, CU_BI) */
    const cord_t *c = cord_get(cord_ui_sel);
    if (!c->src && !c->dst && !c->amount && !c->offset) {
        ui_message("NOTHING THERE");
        return;
    }
    (void)cord_set(cord_ui_sel, &none);
    cord_vca_load(cord_vca_mask() & ~(1u << cord_ui_sel));
    cord_cc_set(cord_ui_sel, 1u);
#if TESSERA_MIDI_ONLY
    cord_cct[cord_ui_sel] = cord_cch[cord_ui_sel] = cord_cnm[cord_ui_sel] = 0;
#endif
    ui_message("MOD CLEARED");
    ui.force = 1;
}
/* OCT- held + KNOB 4 on a GATE mod: its threshold (ui_input.c: OCT-'s tap eaten) */
static int cu_thresh_knob(int32_t steps)
{
    cord_t c = *cord_get(cord_ui_sel);
    char b[24];
    if (!cord_gate(&c)) return 0;
    c.offset = (int8_t)clamp(c.offset + accel(EN_K1 + 3u, steps, 200), cord_bipolar(c.src, c.src_trk) ? -100 : 0, 100);
    (void)cord_set(cord_ui_sel, &c);
    str_cpy(b, "GATE OVER ", sizeof b);
    cu_pct_text(b + str_len(b), c.offset);
    ui_message(b);
    cu_thr_t = 64;                                      /* (about a second, then the wedges at the edges again) */
    return 1;
}

/* OCT- held + KNOB 3 on a CC mod: its CC number, 0..119 (ui_input.c: OCT-'s tap eaten; KNOB 4 a GATE's threshold) */
static int cu_cc_knob(int32_t steps)
{
    const cord_t *c = cord_get(cord_ui_sel);
    char b[12];
    if (c->dst != CD_CC) return 0;
#if TESSERA_MIDI_ONLY
    if (cord_cct[cord_ui_sel] >= CCT_BEND) return 1;    /* (BEND, PRESS: no number) */
    {
        const tpl_t *t = cu_tpl(cord_ui_sel);
        if (t && t->n) {                                /* (a device template on the track: its controls, a detent each,
                                                         * TYPE and number together) */
            char m[20];
            int32_t k = cu_tpl_at(t, cord_ui_sel), n = (int32_t)t->n;
            k = k < 0 ? (steps > 0 ? 0 : n - 1) : clamp(k + (steps > 0 ? 1 : -1), 0, n - 1);
            cord_cc_type(cord_ui_sel, TPL_TYPE(t->p[k].msg));
            cord_cc_set14(cord_ui_sel, TPL_NUM(t->p[k].msg));
            memcpy(m, t->p[k].name, TPL_PNAME);
            m[TPL_PNAME] = 0;
            str_cpy(m + str_len(m), " ", 2);
            cu_cc_text(m + str_len(m), cord_ui_sel);   /* ("CUTOFF CC 74") */
            ui_message(m);
            return 1;
        }
    }
    cord_cc_set14(cord_ui_sel, (uint32_t)clamp((int32_t)cord_cc_n14(cord_ui_sel) +
                                               accel(EN_K1 + 2u, steps, (int32_t)cord_cc_hi(cord_ui_sel) + 1), 0,
                                               (int32_t)cord_cc_hi(cord_ui_sel)));
    cu_cc_text(b, cord_ui_sel);
#else
    cord_cc_set(cord_ui_sel, (uint32_t)clamp((int32_t)cord_cc_num(cord_ui_sel) + accel(EN_K1 + 2u, steps, 120), 0, 119));
    str_cpy(b, "CC ", sizeof b);
    fmt_int(b + 3, (int32_t)cord_cc_num(cord_ui_sel));
#endif
    ui_message(b);                                      /* (no ui.force: the row redraws by its signature, which
                                                         * holds the CC numbers; a whole frame flickered under the list) */
    return 1;
}

#if TESSERA_MIDI_ONLY
/* OCT- held + KNOB 2 on a CC mod: its TYPE (CC CC14 NRPN BEND PRESS); + KNOB 4 (not a GATE mod: its threshold): its
 * channel, the track's or 1..16 (cord.c cord_cct, cord_cch; ui_input.c: OCT-'s tap eaten) */
static int cu_cct_knob(int32_t steps)
{
    char b[12];
    if (cord_get(cord_ui_sel)->dst != CD_CC) return 0;
    cord_cc_type(cord_ui_sel, (uint32_t)clamp((int32_t)cord_cct[cord_ui_sel] + (steps > 0 ? 1 : -1), 0, CCT_N - 1));
    cu_cc_text(b, cord_ui_sel);
    ui_message(b);
    return 1;
}
static int cu_cch_knob(int32_t steps)
{
    cord_t c = *cord_get(cord_ui_sel);
    char b[12];
    if (c.dst != CD_CC || cord_gate(&c)) return 0;
    cord_cch[cord_ui_sel] = (uint8_t)clamp((int32_t)cord_cch[cord_ui_sel] + (steps > 0 ? 1 : -1), 0, 16);
    cord_cc_was[cord_ui_sel] = 0xFF;
    cord_cc_w14[cord_ui_sel] = 0xFFFFu;
    str_cpy(b, "CH ", sizeof b);
    if (cord_cch[cord_ui_sel]) fmt_int(b + 3, cord_cch[cord_ui_sel]);
    else str_cpy(b + 3, "TRACK", 6);
    ui_message(b);
    return 1;
}
#endif
/* OCT- held + KNOB 1 on a HOLD mod: its clock, BAR (its destination track's) or T1 .. T4's notes (cord.c cord_hold_clk;
 * ui_input.c: OCT-'s tap eaten). Another mod: KNOB 1 its source, as without OCT- */
static __attribute__((noinline)) int cu_hclk_knob(int32_t steps)
{
    char b[20];
    uint32_t v;
    if (cord_get(cord_ui_sel)->uni != CU_HOLD || !steps) return 0;
    v = (uint32_t)clamp((int32_t)cord_hold_clk(cord_ui_sel) + (steps > 0 ? 1 : -1), 0, 4);
    cord_hold_clk_set(cord_ui_sel, v);
    if (!v) str_cpy(b, "HOLD A BAR", sizeof b);
    else {
        str_cpy(b, "HOLD ON T1 NOTES", sizeof b);
        b[9] = (char)('0' + v);
    }
    ui_message(b);
    return 1;
}

/* OCT- held + KNOB 3 on a mod of mods: ADD (left; its share added to the mod's move) or SCALE (right; the move times
 * it, a VCA) (ui_input.c: OCT-'s tap eaten; a CC mod's KNOB 3 its number) */
static __attribute__((noinline)) int cu_vca_knob(int32_t steps)
{
    uint32_t bit = 1u << cord_ui_sel;
    if ((uint32_t)(cord_get(cord_ui_sel)->dst - CD_M1_AMT) >= CORD_MAMT) return 0;
    cord_vca_load(steps > 0 ? cord_vca_mask() | bit : cord_vca_mask() & ~bit);
    ui_message(steps > 0 ? "SCALES IT" : "ADDS TO IT");
    ui.force = 1;
    return 1;
}

/* a knob on CORDS (ui_input.c edit_param) */
static void cu_knob(uint32_t slot, int32_t steps)
{
    cord_t c = *cord_get(cord_ui_sel);
    int32_t v;
    if (slot == 1u) {                                   /* (no ui.force: the rows, their lights and the chips redraw
                                                         * by their own signatures; a whole frame flickered) */
        cord_ui_sel = (uint8_t)clamp((int32_t)cord_ui_sel + (steps > 0 ? 1 : -1), 0, CORD_LIVE - 1);
        return;
    }
    if (slot == 0u) {
        v = clamp((int32_t)cu_src_of(&c) + list_accel(EN_K1, steps, CU_NSRC, 0), 0, CU_NSRC - 1);
        c.src = (uint8_t)cu_src_at((uint32_t)v, &c.src_trk);
        if (c.uni >= CU_GATE && !c.src) { c.uni = CU_BI; c.offset = 0; }   /* (no source: no gate, no threshold; */
        if (c.uni == CU_GATE && c.offset < 0 && !cord_bipolar(c.src, c.src_trk)) c.offset = 0;   /* 0..1: none under 0) */
        if (c.src && !c.amount && c.uni != CU_GATE) { c.amount = c.offset; c.offset = 0; }   /* (one move shown: a fixed move becomes */
        if (!c.src && c.amount) { c.offset = c.amount; c.amount = 0; }   /* the source's, and back) */
    } else if (slot == 2u) {
        int was = c.dst != CD_OFF;
        v = clamp((int32_t)cu_dst_of(&c) + list_accel(EN_K1 + 2u, steps, CU_NDST, 0), 0, CU_NDST - 1);
        if (v) cu_dst_set(&c, (uint32_t)v);
        else c.dst = CD_OFF, c.dst_trk = 0u;
        if (!was && c.dst && !c.amount && !c.offset) {  /* (connected: a move to hear at once) */
            if (c.src) c.amount = 50;
            else c.offset = 25;
        }
    } else {
        v = clamp(cu_pct(&c) + accel(EN_K1 + 3u, steps, 200), -100, 100);
        if (c.src) c.amount = (int8_t)v;
        else c.offset = (int8_t)v;
    }
    (void)cord_set(cord_ui_sel, &c);
    if (slot == 3u)                                     /* (SOURCE, DESTINATION: their list over the page, which */
        ui.force = 1;                                   /* stays as it is under it: the chips alone, cu_under) */
}
