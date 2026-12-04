/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Melodee UI: the panel (Y_GRAPH .. Y_GRAPH + H_GRAPH) between the cards and the footer: a SURF area
 * (rounded, on BG) holding the page graphs (ADSR, LFO, steps, piano roll, drum grid, scale,
 * MOD, lists: presets, user presets, patterns, project slots, song), the HOME oscilloscope, the
 * instrument diagrams; the MIXER page draws four SURF columns instead. Each graph is redrawn only when
 * graph_signature() changes. The look:
 * curves THEME (2 px), guides and empty marks RAISE, captions MID / DIM, the active thing ACCENT,
 * bars rounded; a list's selected row is a THEME bar with INK text. */
#define PANEL_X0 10                                  /* the graphs' inner area: x 10..230 */
#define PANEL_W 220
#define GOY 11                                       /* graphs drawn on a 100 px scale sit at y 11..111 */

/* Matches voice.c: attack is linear, decay and release are exponential
 * (env += (target - env) * k each tick, ~99 % after the set time). Time
 * axis is the parameter value (the times themselves are exponential). */
/* an ADSR of four values 0..127 between rows top and bot (Stage: the amp envelope while one of its knobs turns) */
static void graph_adsr_v(int32_t va, int32_t vd, int32_t vs, int32_t vr, int32_t top, int32_t bot, uint16_t c)
{
    int32_t a = 4 + va * 50 / 127, d = 6 + vd * 50 / 127, r = 6 + vr * 60 / 127, sus = vs * 1000 / 127;   /* 0..1000 */
    int32_t x0 = 12, x1 = x0 + a, x3 = 226 - r, i, px, py;
    int32_t e = 32768;                                                  /* exp(-4.6 u), Q15 */
#define EGY(lvl) (bot - (lvl) * (bot - top) / 1000)
    cv_rect(PANEL_X0, bot + 2, PANEL_W, 1, T_RAISE);
    cv_line_t(x0, bot, x1, top, c, 2);                                  /* attack: linear */
    px = x1;
    py = top;
    for (i = 1; i <= d; i++) {                                          /* decay: exponential to SUS */
        int32_t lvl;
        e = (e * (32768 - 150733 / d)) >> 15;           /* k^d = exp(-4.6) */
        lvl = sus + ((1000 - sus) * e >> 15);
        cv_line_t(px, py, x1 + i, EGY(lvl), c, 2);
        px = x1 + i;
        py = EGY(lvl);
    }
    cv_line_t(px, py, x3, EGY(sus), c, 2);                               /* sustain */
    px = x3;
    py = EGY(sus);
    e = 32768;
    for (i = 1; i <= r; i++) {                                          /* release: exponential to 0 */
        e = (e * (32768 - 150733 / r)) >> 15;
        cv_line_t(px, py, x3 + i, EGY(sus * e >> 15), c, 2);
        px = x3 + i;
        py = EGY(sus * e >> 15);
    }
#undef EGY
}

/* a generator track's GEN with OCT- held, engine m's (the key grammar, M3): KNOB 1 RANDOM (page_random.c), KNOB 2-4
 * the engine's layer, its settings 1-3 (a fourth: the GEN sheet, ui_popup.c); ui_input.c gen_dn_knob routes the knobs,
 * ui_draw.c pr_draw the cards */
static int gen_dn_on(uint32_t m)
{
    return !ui.home && !ui.menu && !ui.confirm && song.sel < TESSERA_TRACKS && cur_page()->fam == FAM_GEN &&
           cur_page()->graph == GR_STEPS && tessera.mode[song.sel] == m && oct_dn_only();
}
/* QUAD: the grid's columns' COL, MOVE, EVERY (tessera.c tessera_quad_cols_knob; RANGE: the sheet); the picture marks
 * the column */
static int quad_cols_on(void) { return gen_dn_on(TESS_ENG_QUAD); }
/* CONSTELLATION: LOCK, LEN, FILL (tessera.c tessera_constel_layer_knob; SIZE: the sheet) */
static int cs_layer_on(void) { return gen_dn_on(TESS_ENG_CONSTEL); }
/* CHORD: STRUM, its DIR, OCT (CHRD, VOIC, LEN / BREATH: the sheet) */
static int ch_layer_on(void) { return gen_dn_on(TESS_ENG_CHORD); }
/* within the OCT- layer (page_random.c pr_layer_on): a CHORD track's GEN, whose KNOB 2 and 3 are STRUM and its DIR */
static int ch_st_layer_on(void)
{
    return cur_page()->graph == GR_STEPS && song.sel < TESSERA_TRACKS && tessera.mode[song.sel] == TESS_ENG_CHORD;
}
/* CHORD on GEN, PROG USER, OCT- held: the keys are USER's chords, silent (ui_input.c chord_user_keys) */
static int ch_user_entry_on(void) { return ch_layer_on() && tessera_chord(song.sel)->prog == GEN_CH_USER; }
/* GRIDS: KICK, SNR, HAT (tessera.c tessera_grids_layer_knob; the fourth part: the sheet); a black key picks the fourth
 * part's sound */
static int gr_layer_on(void) { return gen_dn_on(TESS_ENG_GRIDS); }
/* ANSWER: SOURCE, ORDER, SHIFT (answer.c tessera_answer_layer_knob; SPACE: the sheet) */
static int an_layer_on(void) { return gen_dn_on(TESS_ENG_ANSWER); }
/* TURING, EUCLID, MARKOV or MORPH: SOURCE, KEEP, GRAVITY (step_seed.c tessera_sd_layer_knob) */
static int sd_layer_on(void)
{
    uint32_t m = song.sel < TESSERA_TRACKS ? tessera.mode[song.sel] : TESS_ENG_OFF;
    return (m == TESS_ENG_TURING || m == TESS_ENG_EUCLID || m == TESS_ENG_MARKOV || m == TESS_ENG_MORPH) && gen_dn_on(m);
}
/* a STEP track's EVOLVE page (STEP EVOLVE) with OCT- held: KNOB 4 is HOW, KNOB 3 PAT GEN (step_evolve.c
 * tessera_sv_layer_knob; KNOB 1 ROLL ALL) */
static int sv_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && song.sel < TESSERA_TRACKS && cur_page()->graph == GR_EVOLVE &&
           tessera_step_on(song.sel) && oct_dn_only();
}
/* the ENERGY page with OCT- held: KNOB 1 is the selected track's DEPTH (tessera.c tessera_en_layer_knob) */
static int en_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && song.sel < TESSERA_TRACKS && cur_page()->graph == GR_ENERGY &&
           oct_dn_only();
}
/* the TIMING page with OCT- held: KNOB 1 is SPLIT, KNOB 2 its HOW (seq_sub.c), any track's */
static int tm_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && song.sel < TESSERA_TRACKS && cur_page()->graph == GR_TIMING &&
           oct_dn_only();
}
#if TESSERA_MIDI_ONLY
/* LANE+ with OCT- held: KNOB 1 the lane's COND, KNOB 2 its NUDGE (pid.c page_tx) */
static int dl_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->scope == SC_TMTX && cur_page()->id[0] == TXID_DL_EUCL &&
           oct_dn_only();
}
#endif
#if TESS_ARP_X
/* ARP SEQ with OCT- held: KNOB 1 the arp's LEN, KNOB 2 the step's GATE (pid.c page_tx) */
static int ar_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->scope == SC_TMTX && cur_page()->id[0] == TXID_AR_STEP &&
           oct_dn_only();
}
#endif
#if TESSERA_MIDI_ONLY
/* ROUTE with OCT- held: VEL AT, VEL CH; PROGRAM with OCT- held: PROGRAM A, B, C; CROW: RANGE, TRANSPOSE, REF (pid.c
 * page_tx) */
static int rt_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->scope == SC_TMTX &&
           (cur_page()->id[0] == TXID_RT_PORT || cur_page()->id[0] == TXID_RT_PROG || cur_page()->id[0] == TXID_CR_OUT) &&
           oct_dn_only();
}
#endif
/* the MIDI OUT page with OCT- held: KNOB k is track k's TRANSPOSE (midi_out.c; each track's SOUND and DRUM MAP: the
 * MIDI OUT sheet, ui_popup.c) */
static int midi_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_MIDICH && oct_dn_only();
}
/* the STEPS page with OCT- held (the 8-track builds): KNOB 2 the step's chord TYPE, KNOB 3 its INV */
static int chs_layer_on(void)
{
#if TESS_CH_SQ
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_CHSTEPS && oct_dn_only();
#else
    return 0;
#endif
}
/* the EVOLVE page with OCT- held: KNOB 1 is ROLL ALL, every generator track's seed (tessera.c tessera_roll_all); KNOB 3
 * PAT GEN and KNOB 4 HOW or GRAVITY (sv_layer_on, ev_layer_on; at the edge, where HOW's long names fit) */
static int rall_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_EVOLVE && oct_dn_only();
}
/* the CHAIN page with OCT- held: KNOB k is place k's REPEAT (form_chain.c) */
static int chain_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_CHAIN &&
           oct_dn_only();
}
/* the ENTRIES page with OCT- held: KNOB k is track k's ROLE (entries.c; each track's ORDER: the ENTRIES sheet) */
static int entries_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_ENTRIES && oct_dn_only();
}
#if TESSERA_TRACKS > 4
/* GLO > MOVES (the bar moves, entries.c): the letter shown and set (mv_let, a cursor, never saved); the white keys
 * toggle the selected track's bars there (white key n: bar n of the phrase) */
static uint8_t mv_let;
static int mv_keys_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && !ui.layer && cur_page()->graph == GR_MOVES && song.sel < TESSERA_TRACKS;
}
/* .. with OCT- held and a drum or ATLAS track selected: the white keys its drum-part mutes in the section shown
 * (white key 1..4 KICK SNARE HAT PART 4, or 1..8 its lanes; step 1's, as ENTRIES with OCT- held sets them) */
static int mv_parts_on(void) { return mv_keys_on() && oct_dn_only() && entries_parts_n(song.sel); }
#else
#define mv_keys_on() 0
#define mv_parts_on() 0
#endif
#if TESSERA_MIDI_ONLY
/* .. and a drum or ATLAS track selected: the white keys its drum-part mutes (entries.c): white key 1..4 (ATLAS: KICK,
 * SNARE, HAT, PART 4) or 1..8 (a drum track's lanes) out or back in, in the letter white key 9, 10, 11 picked (A, B, C;
 * ep_let, a cursor, never saved) */
static uint8_t ep_let;
static int ep_keys_on(void) { return entries_layer_on() && song.sel < TESSERA_TRACKS && entries_parts_n(song.sel); }
#else
#define ep_keys_on() 0
#endif
/* the PIECE page, SHAPE USER, with OCT- held (the key grammar, M3): KNOB 1 picks one of USER's eight points (pl_pt: a
 * cursor, never saved), KNOB 2 sets its level (planner.c); the arc stays in view, the point picked marked on it */
static uint8_t pl_pt;
static int piece_layer(void)
{
    return !ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_PIECE && tessera.pl_shape == PL_USER &&
           oct_dn_only();
}
/* PEAK (ARCH, PLATEAU, VALLEY) or COUNT (WAVES, BUILDS, STEPS) on KNOB 3; RISE, FALL, FLAT, USER: neither */
static int piece_k3(void)
{
    uint32_t s = tessera.pl_shape;
    return s == PL_WAVES || s == PL_BUILDS || s == PL_STEPS ? 2 : s == PL_ARCH || s == PL_PLATEAU || s == PL_VALLEY ? 1 : 0;
}
static const char *const PL_SHAPE_NAME[PL_SHAPES] = {"ARCH", "RISE", "FALL", "PLATEAU", "VALLEY", "WAVES", "BUILDS", "STEPS",
                                                     "FLAT", "USER"};
#if TESSERA_MIDI_ONLY
static const char *const PL_END_NAME[PL_ENDS] = {"STOP", "LOOP", "NEW", "FREE", "NEXT"};
#else
static const char *const PL_END_NAME[PL_ENDS] = {"STOP", "LOOP", "NEW", "FREE"};
#endif
/* the time left as "12:34" ("1:02:03" past an hour) */
static void piece_time(char *b, uint32_t s)
{
    char *o = b;
    if (s >= 3600u) {
        fmt_int(o, (int32_t)(s / 3600u));
        o += str_len(o);
        *o++ = ':';
        *o++ = (char)('0' + s % 3600u / 600u);
        *o++ = (char)('0' + s % 600u / 60u);
    } else {
        fmt_int(o, (int32_t)(s / 60u));
        o += str_len(o);
    }
    *o++ = ':';
    *o++ = (char)('0' + s % 60u / 10u);
    *o++ = (char)('0' + s % 10u);
    *o = 0;
}
static const char *const ET_ROLE_NAME[ET_ROLES] = {"AUTO", "BASS", "RHYTHM", "HARMONY", "MELODY", "ANCHOR",
#if TESSERA_TRACKS > 4
                                                   "TURNS",
#endif
};
static const char *const ET_ORDER_NAME[ET_ORDERS] = {"AUTO", "1ST", "2ND", "3RD", "4TH"};
/* a TRANSPOSE as its knob and the MIDI OUT picture say it: "+12", "0", "-24" */
static void midi_tr_text(char *b, int32_t v)
{
    if (v > 0) b[0] = '+';
    fmt_int(b + (v > 0), v);
}
/* a generator track's EVOLVE page with OCT- held: KNOB 4 is GRAVITY (as on GEN), KNOB 3 PAT GEN (tessera.c
 * tessera_ev_layer_knob; KNOB 1 ROLL ALL) */
static int ev_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && song.sel < TESSERA_TRACKS && cur_page()->graph == GR_EVOLVE &&
           !tessera_step_on(song.sel) && tessera.mode[song.sel] != TESS_ENG_OFF && oct_dn_only();
}
/* a generator track's TWEAK page with OCT- held: KNOBs 2, 3, 4 are FOLLOW's HOW, RHYTHM, HOLD (tessera_tw_layer_knob;
 * KNOB 1 RANDOM, page_random.c) */
static int tw_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && song.sel < TESSERA_TRACKS && cur_page()->graph == GR_TWEAK &&
           tessera.mode[song.sel] != TESS_ENG_OFF && tessera.mode[song.sel] != TESS_ENG_GRIDS && oct_dn_only();
}
/* a generator track's FORM page with OCT- held: KNOB 1 is DEVELOP (tessera.c tessera_fm_layer_knob) */
static int fm_layer_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && song.sel < TESSERA_TRACKS && cur_page()->graph == GR_FORM &&
           tessera.mode[song.sel] != TESS_ENG_OFF && oct_dn_only();
}
/* a page's knob layer is on, OCT- held (the key grammar's rule 2: the GEN engines', STEP EVOLVE's, EVOLVE's, TWEAK's,
 * FORM's, TIMING's, ENERGY's, MIDI OUT's, CHAIN's, ENTRIES', PIECE's): no octave, the cards again */
static int gen_layer_on(void)
{
    return quad_cols_on() || cs_layer_on() || ch_layer_on() || gr_layer_on() || an_layer_on() || sd_layer_on() ||
           sv_layer_on() || ev_layer_on() || tw_layer_on() || fm_layer_on() || en_layer_on() || tm_layer_on() ||
#if TESS_CH_SQ
           chs_layer_on() ||
#endif
#if TESSERA_MIDI_ONLY
           dl_layer_on() || rt_layer_on() ||
#endif
           midi_layer_on() || chain_layer_on() || entries_layer_on() || piece_layer();
}
/* QUAD's LINK as its card shows it: OFF, or "T" and the linked tracks ("T24") */
static void quad_link_text(uint32_t m, char *b)
{
    uint32_t n = 0;
    if (!(m & 15u)) { str_cpy(b, "OFF", 4); return; }
    b[n++] = 'T';
    for (uint32_t i = 0; i < TESSERA_TRACKS; i++)
        if ((m >> i) & 1u) b[n++] = (char)('1' + i);
    b[n] = 0;
}

/* FM6: a DX7 envelope, four rates (a segment's width: slower is wider) and four levels, held at L3 while the key is
 * down, then R4 to L4; it starts at L4 (as the DX7's). r, l: 0..99 each. pitch: a pitch envelope (50 = the note's
 * own pitch, a line there). The column just turned in ACCENT */
static void graph_dxenv(const uint8_t *r, const uint8_t *l, int pitch, uint16_t c)
{
    const page_t *pg = cur_page();
    int32_t x = PANEL_X0, i, top = 6, bot = 88, y0, y1, hot = ui.hot_t ? (int32_t)(ui.hot_col & 3u) : -1;
#define FMY(v) (bot - (v) * (bot - top) / 99)
    cv_rect(PANEL_X0, bot + 2, PANEL_W, 1, T_RAISE);
    if (pitch)
        cv_rect(PANEL_X0, FMY(50), PANEL_W, 1, T_RAISE);   /* the note's own pitch */
    y0 = FMY(l[3]);
    for (i = 0; i < 4; i++) {
        int32_t w = 8 + (99 - r[i]) * 38 / 99, xe;
        uint16_t sc = i == hot ? T_ACCENT : c;
        if (i == 3) {                                    /* held at L3, then the release */
            cv_line_t(x, y0, x + 30, y0, c, 2);
            x += 30;
        }
        xe = x + w;
        y1 = FMY(l[i]);
        cv_line_t(x, y0, xe, y1, (pg->id[0] == FP_L1 || pg->id[0] == FP_PL1) && i == hot ? T_ACCENT : sc, 2);
        x = xe;
        y0 = y1;
    }
    cv_line_t(x, y0, PANEL_X0 + PANEL_W, y0, T_DIM, 2);
#undef FMY
}

static void graph_lfo(const track_t *t, uint16_t c)
{
    int32_t x, uni = t->p[P_LPOL] != 0, z = uni ? 88 : 50, py = z;   /* the zero line: POL UNI (LFO 2) draws 0..+1 over it */
    uint32_t ph = LFO_PH0(t);
    cv_rect(PANEL_X0, z, PANEL_W, 1, T_RAISE);
    for (x = 0; x < PANEL_W; x++) {                  /* two cycles (lfo_wave only reads the track) */
        int32_t w = lfo_wave((track_t *)t, ph + (uint32_t)x * (0xFFFFFFFFu / (PANEL_W / 2u))), y;
        if (t->p[P_LWAVE] == 4)
            w = (int32_t)((x / 20 * 2654435761u) >> 16) - 32768;
        y = uni ? z - (w + 32768) * 38 / 32768 : 50 - w * 38 / 32768;
        if (x)
            cv_line_t(PANEL_X0 + x - 1, py, PANEL_X0 + x, y, c, 2);
        py = y;
    }
}

/* step bar x of step i of a 16-step row: 4 groups, as the footer (9 px bars, 13 px apart, 4 px between groups) */
static int32_t bar_x(uint32_t i) { return 13 + (int32_t)(i % 16u) * 13 + (int32_t)(i % 16u / 4u) * 4; }

/* PATTERN page: the 64 steps as 4 rows of 16 bars (an accent: the accent colour, a tie: a lower bar,
 * empty: a stub), the cursor and the playhead under them */

#include "tessera.h"

/* TURING or MORPH playing from a SOURCE (STEP as seed): its loop as bars by pitch, a step as written in the source
 * solid; one changed from it in the colour, with the step as written over it hollow (its ghost: an empty frame a note
 * dropped, a bar without one a note added). The panel: under them how far the loop is from home, the share of its
 * steps changed (MORPH: its position at the left, as without a SOURCE). 0 = not from a SOURCE */
static int graph_seed_viz(uint32_t tr, int is_panel, uint16_t c, uint16_t bg, uint16_t dim, int32_t y_base)
{
    uint8_t now[16], home[16];
    uint32_t at = 0, len = tessera_sd_loop(tr, now, home, &at), i, k, n = 0;
    int32_t lo = 127, hi = 0, h = is_panel ? 70 : 18, w = is_panel ? 10 : 11, nh;
    if (!len) return 0;
    for (i = 0; i < len; i++)
        for (k = 0; k < 2u; k++) {
            uint32_t e = k ? home[i] : now[i];
            if (e & 0x80u) {
                if ((int32_t)(e & 0x7Fu) < lo) lo = (int32_t)(e & 0x7Fu);
                if ((int32_t)(e & 0x7Fu) > hi) hi = (int32_t)(e & 0x7Fu);
            }
        }
    for (i = 0; i < 16u; i++) {
        int32_t sx = is_panel ? 18 + (int32_t)i * 12 + (int32_t)(i / 4u) * 4 : 13 + (int32_t)i * 13 + (int32_t)(i / 4u) * 4;
        int head = song.playing && i == at, ch = i < len && now[i] != home[i];
        if (i >= len) {
            cv_rect(sx + w / 2 - 1, y_base + h - 3, 2, 2, dim);
            continue;
        }
        n += (uint32_t)ch;
        for (k = 0, nh = 0; k < 2u; k++) {               /* (what plays, then the step as written over it: inside
                                                         * the bar playing, cut into it) */
            uint32_t e = k ? home[i] : now[i];
            int32_t bh = 4 + (hi > lo ? ((int32_t)(e & 0x7Fu) - lo) * (h - 4) / (hi - lo) : 0);
            if (k && !ch) break;
            if (!(e & 0x80u)) {
                if (!k) cv_rrect(sx, y_base + h - 4, w, 4, 1, head ? c : dim, bg);
                continue;
            }
            if (k) cv_frame(sx, y_base + h - bh, w, bh, bh <= nh ? bg : T_TEXT);
            else nh = bh, cv_rrect(sx, y_base + h - bh, w, bh, 1, ch || head ? c : T_TEXT, bg);
        }
        cv_rect(sx, y_base + h + 2, w, head ? 2 : 1, head ? c : dim);
    }
    if (is_panel) {
        if (tessera.mode[tr] == TESS_ENG_MORPH) {
            cv_rect(18, y_base + h + 11, 120, 1, dim);
            cv_rect(18 + (int32_t)tessera_morph(tr)->morph_pos * 116 / 127, y_base + h + 8, 4, 7, c);
        }
        cv_text_r(170, y_base + h + 7, &AF_X, "HOME", T_MID, bg);
        cv_frame(176, y_base + h + 8, 46, 8, dim);
        if (n) cv_rect(177, y_base + h + 9, (int32_t)(n * 44u / len) ? (int32_t)(n * 44u / len) : 1, 6, c);
    }
    return 1;
}

void graph_tessera_viz(uint32_t tr, int is_panel) {
    if (tr >= TESSERA_TRACKS) return;
    uint32_t mode = tessera.mode[tr];
    uint16_t c = T_THEME;
    uint16_t bg = is_panel ? T_PANEL : T_SURF;
    uint16_t dim = is_panel ? T_LINE : T_RAISE;
    int32_t y_base = is_panel ? 10 : 14;           /* (the panel: tall bars, filling it as GRIDS' lanes do) */

    if (graph_seed_viz(tr, is_panel, c, bg, dim, y_base)) return;
    if (mode == TESS_ENG_TURING) {
        const gen_turing_t *tur = tessera_turing(tr);
        uint32_t len = tur->len ? tur->len : 16u;
        int step_w = is_panel ? 10 : 11;
        int h = is_panel ? 82 : 18;

        for (uint32_t i = 0; i < 16u; i++) {
            int32_t sx = is_panel ? (18 + i * 12 + (i / 4u) * 4) : (13 + i * 13 + (i / 4u) * 4);

            if (i < len) {
                /* Calculate relative pitch height based on historical bit shift */
                uint8_t raw_history = ((tur->reg & (len >= 16u ? 0xFFFFu : ((1u << len) - 1u))) >> (len - 1u - i)) & 0xFFu;
                uint8_t span = tur->oct_span ? tur->oct_span : 1;
                uint32_t step_val = ((raw_history / 7) % span) * 7 + (raw_history % 7);
                uint32_t max_val = (span * 7) - 1;
                int bar_h = 4 + (max_val == 0 ? 0 : (step_val * (h - 4)) / max_val);
                int sy = y_base + (h - bar_h);

                uint32_t bit = (tur->reg >> (len - 1u - i)) & 1u;
                int is_head = (song.playing && i == len - 1u);

                if (bit) {
                    cv_rrect(sx, sy, step_w, bar_h, 1, is_head ? c : T_TEXT, bg);
                } else {
                    cv_rrect(sx, y_base + h - 4, step_w, 4, 1, is_head ? c : dim, bg);
                }

                cv_rect(sx, y_base + h + 2, step_w, 2, c);
            } else {
                cv_rect(sx + (step_w / 2) - 1, y_base + h - 3, 2, 2, dim);
                cv_rect(sx, y_base + h + 2, step_w, 1, dim);
            }
        }
    } else if (mode == TESS_ENG_EUCLID) {
        const gen_euclid_t *euc = tessera_euclid(tr);
        uint32_t len = euc->steps ? euc->steps : 16u;
        uint32_t max_vis = len > 16 ? 32 : 16;
        int h = is_panel ? 82 : 18;

        for (uint32_t i = 0; i < max_vis; i++) {
            int step_w = is_panel ? 10 : 11;
            int32_t sx = 0;

            if (max_vis <= 16) {
                sx = is_panel ? (18 + i * 12 + (i / 4u) * 4) : (13 + i * 13 + (i / 4u) * 4);
            } else {
                step_w = is_panel ? 4 : 5;
                sx = is_panel ? (16 + i * 6) : (13 + i * 6);
            }

            if (i < len) {
                uint32_t active = (uint32_t)gen_euclid_hit((uint8_t)i, (uint8_t)len, euc->pulses, euc->rot);
                int is_head = (song.playing && i == (euc->step_idx + len - 1u) % len);

                if (active) {
                    uint32_t epit = tessera_euclid_pitch(&trk[tr], i);
                    int ebar = 4 + (int)((epit * (uint32_t)(h - 4)) / 14u);
                    cv_rrect(sx, y_base + h - ebar, step_w, ebar, 1, is_head ? c : T_TEXT, bg);
                } else {
                    cv_rrect(sx, y_base + h - 4, step_w, 4, 1, is_head ? c : dim, bg);
                }

                cv_rect(sx, y_base + h + 2, step_w, 2, c);
            } else {
                cv_rect(sx + (step_w / 2) - 1, y_base + h - 3, 2, 2, dim);
                cv_rect(sx, y_base + h + 2, step_w, 1, dim);
            }
        }
    } else if (mode == TESS_ENG_MARKOV) {
        const gen_markov_t *mk = tessera_markov(tr);
        int h = is_panel ? 82 : 18;
        int step_w = is_panel ? 16 : 18;
        int col = is_panel ? 25 : 27;
        int32_t x0 = is_panel ? 18 : 14;
        uint32_t cur = mk->cur_state & 7u;
        uint8_t mrow[8];
        gen_markov_row(mk->tension, cur, mrow);

        for (uint32_t i = 0; i < 8u; i++) {
            int32_t sx = x0 + (int32_t)i * col;
            /* matrix[][] is cumulative: the chance of i is the step up from i-1 */
            uint32_t cum = mrow[i];
            uint32_t prev = i ? mrow[i - 1u] : 0u;
            uint32_t pr = cum > prev ? cum - prev : 0u;
            if (pr > 40u) pr = 40u;
            int bar_h = 3 + (int)(pr * (uint32_t)(h - 3) / 40u);
            int is_cur = (i == cur);

            int rest = is_cur && !mk->last_hit;          /* playhead on a rest: hollow bar, thin dim underline */
            if (rest) {
                cv_rrect(sx, y_base + h - bar_h, step_w, bar_h, 1, c, bg);
                cv_rect(sx + 1, y_base + h - bar_h + 1, step_w - 2, bar_h - 2, bg);
            } else {
                cv_rrect(sx, y_base + h - bar_h, step_w, bar_h, 1, is_cur ? c : T_TEXT, bg);
            }
            cv_rect(sx, y_base + h + 2, step_w, is_cur && !rest ? 2 : 1, is_cur && !rest ? c : dim);
        }
    } else if (mode == TESS_ENG_MORPH) {
        const gen_morph_t *mo = tessera_morph(tr);
        int h = is_panel ? 74 : 18;
        int step_w = is_panel ? 10 : 11;
        int lane = (h - 2) / 2;
        uint32_t cur = mo->step_idx & 0x0Fu;
        int32_t x0 = is_panel ? 18 : 13;
        int32_t sw = is_panel ? 202 : 218;

        for (uint32_t i = 0; i < 16u; i++) {
            int32_t sx = is_panel ? (18 + (int32_t)i * 12 + (int32_t)(i / 4u) * 4)
                                  : (13 + (int32_t)i * 13 + (int32_t)(i / 4u) * 4);
            int ha = (mo->snap_a >> i) & 1u;
            int hb = (mo->snap_b >> i) & 1u;
            int is_head = (song.playing && i == cur);

            /* top lane = snapshot B, bottom lane = snapshot A; the playhead's hits lit, each lane in the other's colour (B's
             * ACCENT reads as TEXT in most palettes: B lit THEME, as TURING's head, A lit TEXT, as GRIDS') */
            if (hb) cv_rrect(sx, y_base, step_w, lane, 1, is_head ? c : T_ACCENT, bg);
            else cv_rect(sx, y_base + lane - 1, step_w, 1, dim);
            if (ha) cv_rrect(sx, y_base + lane + 2, step_w, lane, 1, is_head ? T_TEXT : c, bg);
            else cv_rect(sx, y_base + h - 1, step_w, 1, dim);

            cv_rect(sx, y_base + h + 2, step_w, is_head ? 2 : 1, is_head ? T_TEXT : dim);
        }
        /* morph position: left = A, right = B */
        cv_rect(x0, y_base + h + 9, sw, 1, dim);
        cv_rect(x0 + ((int32_t)mo->morph_pos * (sw - 4)) / 127, y_base + h + 6, 4, 7, c);
    } else if (mode == TESS_ENG_GRIDS) {
        /* three lanes, hat on top, snare, kick at the bottom (with TOMS a fourth, the toms', above the kick): the bar's
         * hits at X, Y, DENSITY and the parts' shares (without this bar's CHAOS), an accent in the accent colour; the
         * playhead under them */
        static const uint8_t ROW[2][GEN_GRIDS_PARTS] = {{2, 1, 0, 0}, {3, 1, 0, 2}};   /* (a part's lane from the top) */
        const gen_grids_t *g = tessera_grids(tr);
        uint32_t steps = gen_grids_steps(tess_steps_per_bar(&trk[tr]));
        uint32_t cur = (g->step_idx + steps - 1u) % steps, four = g->toms != 0u, np = four ? GEN_GRIDS_PARTS : 3u;
        int h = is_panel ? 84 : 18, gap = is_panel ? 4 : 1;   /* (the panel: tall lanes, filling it as the others do) */
        int32_t gy = is_panel ? 10 : y_base;
        int lane = h / (int)np;
        int step_w = steps > 16u ? (is_panel ? 4 : 5) : (is_panel ? 10 : 11);

        for (uint32_t i = 0; i < steps; i++) {
            int32_t sx = steps > 16u ? (is_panel ? 16 + (int32_t)i * 6 : 13 + (int32_t)i * 6)
                                     : (is_panel ? (18 + (int32_t)i * 12 + (int32_t)(i / 4u) * 4)
                                                 : (13 + (int32_t)i * 13 + (int32_t)(i / 4u) * 4));
            int is_head = song.playing && i == cur;
            for (uint32_t p = 0; p < np; p++) {
                int acc;
                int32_t ly = gy + (int32_t)ROW[four][p] * lane;
                if (gen_grids_hit(g, i, steps, p, 0, &acc))
                    cv_rrect(sx, ly, step_w, lane - gap, 1, is_head ? T_TEXT : acc ? T_ACCENT : c, bg);
                else
                    cv_rect(sx, ly + lane - gap - 1, step_w, 1, dim);
            }
            cv_rect(sx, gy + h + 2, step_w, is_head ? 2 : 1, is_head ? T_TEXT : dim);
        }
    } else if (mode == TESS_ENG_BOUNCE) {
        /* the box (its 256 x 256 the panel's; on the older page squeezed into a strip), the balls (all alike), the walls
         * hit on the last step lit */
        const gen_bounce_t *b = tessera_bounce(tr);
        int h = is_panel ? 14 : 18;
        int32_t x0 = is_panel ? 18 : 13, sw = is_panel ? 202 : 218, top = is_panel ? 8 : y_base - 2, bh = is_panel ? 96 : h + 8;
        uint32_t w = b->hit, n = b->balls >= 1u && b->balls <= GEN_BOUNCE_MAX ? b->balls : 1u;
        if (b->balls == GEN_BOUNCE_FALL) {
            /* FALL: the floor (lit on a landing), the leaves tilting with their sway; a landed leaf on the floor, fading
             * as it rests, a bass leaf the track's colour; in a gust, streaks across the box, the wind's way */
            int32_t fy = top + bh - (w ? 2 : 1);
            cv_rect(x0, fy, sw, w ? 2 : 1, w ? T_TEXT : dim);
            static const uint8_t LEAF[4][2] = {{2, 3}, {1, 5}, {0, 5}, {1, 3}};   /* (a row's first pixel and length) */
            if (b->gust)
                for (uint32_t k = 0; k < 4u; k++) {                 /* (a streak beside every other leaf, moving with it) */
                    int32_t gx = x0 + 4 + (int32_t)b->lx[k * 2u] * (sw - 40) / 255 + (b->angle > 45u ? -8 : 8) * (int32_t)b->gust;
                    int32_t gy = top + 6 + (int32_t)((b->ly[k * 2u] + 97u * k) & 255u) * (bh - 20) / 255;
                    cv_rect(gx < x0 ? x0 : gx, gy, 24, 1, dim);
                }
            for (uint32_t k = 0; k < GEN_FALL_LEAVES; k++) {
                int32_t lx = x0 + 2 + (int32_t)b->lx[k] * (sw - 10) / 255, ly = fy - 5 - (int32_t)b->ly[k] * (bh - 10) / 255;
                int tilt = (((int32_t)b->ly[k] + (int32_t)k * 40) & 63) < 32;
                uint16_t lc = b->lt[k] ? (b->lt[k] > 3u ? c : dim) : b->lv[k] & 0x80u ? c : T_TEXT;
                if (b->lt[k]) {                              /* (landed: lying flat) */
                    cv_rect(lx, fy - 2, 6, 2, lc);
                    continue;
                }
                for (uint32_t r = 0; r < 4u; r++)            /* falling: tilted one way or the other as it sways */
                    cv_rect(tilt ? lx + LEAF[r][0] : lx + 6 - LEAF[r][0] - LEAF[r][1], ly + (int32_t)r, LEAF[r][1], 1, lc);
            }
            return;
        }
        cv_rect(x0, top, sw, w & 8u ? 2 : 1, w & 8u ? T_TEXT : dim);                     /* top */
        cv_rect(x0, top + bh - (w & 1u ? 2 : 1), sw, w & 1u ? 2 : 1, w & 1u ? T_TEXT : dim);   /* floor */
        cv_rect(x0, top, w & 2u ? 2 : 1, bh, w & 2u ? T_TEXT : dim);                     /* left */
        cv_rect(x0 + sw - (w & 4u ? 2 : 1), top, w & 4u ? 2 : 1, bh, w & 4u ? T_TEXT : dim);   /* right */
        for (uint32_t k = n; k-- > 0;) {
            int32_t r = 5;
            int32_t bx = x0 + 2 + (int32_t)b->x[k] * (sw - 4 - r) / 255, by = top + bh - 2 - r - (int32_t)b->y[k] * (bh - 4 - r) / 255;
            cv_ball(bx + r / 2, by + r / 2, r, T_TEXT);
        }
    } else if (mode == TESS_ENG_AWAKE) {
        /* loop A (the notes) over loop B (their lift), 16 cells each: A's value a bar its height (1..8; 1 two pixels at
         * least), a rest a dash; B's the lift, "+" and a number on the panel, a bar on the strip (0 a dash); past the loop's length dim; the steps playing lit; the step the keys picked framed */
        const gen_awake_t *a = tessera_awake(tr);
        int32_t ha = is_panel ? 44 : 12, hb = is_panel ? 28 : 6, ya = is_panel ? 10 : y_base, yb = ya + ha + (is_panel ? 14 : 4);
        uint32_t la = a->len_a ? a->len_a : 1u, lb = a->len_b ? a->len_b : 1u;
        uint32_t ca = (a->pos_a + la - 1u) % la, cb = (a->pos_b + lb - 1u) % lb;
        int step_w = is_panel ? 10 : 11;
        if (is_panel) cv_text_c(9, yb + (hb - 12) / 2, &AF_S, "+", T_MID, bg);   /* (row B lifts row A) */
        for (uint32_t i = 0; i < 16u; i++) {
            int32_t sx = is_panel ? (18 + (int32_t)i * 12 + (int32_t)(i / 4u) * 4) : (13 + (int32_t)i * 13 + (int32_t)(i / 4u) * 4);
            uint32_t va = gen_awake_a(a, i), vb = gen_awake_b(a, i);
            int ha_on = song.playing && i == ca, hb_on = song.playing && i == cb;
            if (i >= la) cv_rect(sx, ya + ha - 1, step_w, 1, dim);
            else if (!va) cv_rect(sx, ya + ha - 2, step_w, 2, ha_on ? T_TEXT : dim);
            else cv_rrect(sx, ya + ha - (2 + ((int32_t)va - 1) * (ha - 2) / 7), step_w, 2 + ((int32_t)va - 1) * (ha - 2) / 7, 1,
                          ha_on ? T_TEXT : c, bg);
            if (i >= lb) cv_rect(sx, yb + hb - 1, step_w, 1, dim);
            else if (is_panel) {                            /* B's lift as its number (0 dim), after the row's "+" */
                char d[2] = {(char)('0' + (vb > 7u ? 7u : vb)), 0};
                cv_text_c(sx + step_w / 2, yb + (hb - 12) / 2, &AF_S, d, hb_on ? T_TEXT : vb ? c : T_MID, bg);
            }
            else if (!vb) cv_rect(sx, yb + hb - 2, step_w, 2, hb_on ? T_TEXT : dim);
            else cv_rrect(sx, yb + hb - (2 + ((int32_t)vb - 1) * (hb - 2) / 6), step_w, 2 + ((int32_t)vb - 1) * (hb - 2) / 6, 1,
                          hb_on ? T_TEXT : c, bg);
            if (a->edit && (a->edit & 15u) == i) {         /* the step picked (ui_awake.c): framed, A's and B's */
                cv_rect(sx - 1, ya - 2, step_w + 2, 1, T_TEXT);
                cv_rect(sx - 1, ya + ha + 1, step_w + 2, 1, T_TEXT);
                cv_rect(sx - 1, yb - 2, step_w + 2, 1, T_TEXT);
                cv_rect(sx - 1, yb + hb + 1, step_w + 2, 1, T_TEXT);
            }
        }
    } else if (mode == TESS_ENG_POLY) {
        /* the four rhythms, a lane each: its divider, then the 16 steps of the bar's window, a tick where it lands, the
         * step playing framed, the tick lit when it fires there (OFF: a dim lane; the one RHY picks, its label lit).
         * Under them the four notes, a bar each at its pitch, the one playing lit */
        const gen_poly_t *p = tessera_poly(tr);
        uint32_t n = 7u * (p->span >= 1u && p->span <= 3u ? p->span : 1u), now = (p->tick + GEN_POLY_WRAP - 1u) % GEN_POLY_WRAP, base = now - now % 16u;
        int32_t top = is_panel ? 6 : y_base, lane = is_panel ? LOOK(13, 15) : 5, x0 = is_panel ? 46 : 40, cw = is_panel ? 11 : 12;
        int32_t ny = top + 4 * lane + (is_panel ? 6 : 2), nh = is_panel ? 112 - ny - 6 : 8;
        for (uint32_t r = 0; r < 4u; r++) {
            uint32_t d = p->div[r];
            int32_t ly = top + (int32_t)r * lane;
            if (is_panel) {
                char lb[4] = "OFF";
                if (d) lb[0] = '/', fmt_int(lb + 1, d);
                cv_text(LOOK(12, 4), ly - 1, &AF_S, lb, r == (p->sel & 3u) ? T_TEXT : d ? c : T_MID);
            }
            for (uint32_t i = 0; i < 16u; i++) {
                int32_t sx = x0 + (int32_t)i * cw + (int32_t)(i / 4u) * 2;
                uint32_t st = base + i, on = d && st % d == 0u, cur = song.playing && st == now;
                if (!d) cv_rect(sx, ly + lane - 3, cw - 2, 1, dim);
                else if (on) cv_rect(sx, ly + 1, cw - 2, lane - 3, cur ? T_TEXT : c);
                else cv_rect(sx, ly + lane - 3, cw - 2, 1, dim);
                if (cur && r == 0u) cv_rect(sx, top + 4 * lane - 1, cw - 2, 2, T_TEXT);   /* (the step playing, under all four) */
            }
        }
        for (uint32_t i = 0; i < 4u; i++) {
            int32_t bw = is_panel ? 44 : 40, bx = (is_panel ? 18 : 13) + (int32_t)i * (bw + 8);
            int32_t bh = 3 + (int32_t)(p->pitch[i] > n - 1u ? n - 1u : p->pitch[i]) * (nh - 3) / (int32_t)(n - 1u);
            cv_rect(bx, ny + nh - 1, bw, 1, dim);
            cv_rrect(bx, ny + nh - bh, bw, bh, 2, i == p->pos ? T_TEXT : c, bg);
        }
    } else if (mode == TESS_ENG_CONSTEL) {
        /* the sky scrolling left in three layers (the far two slower, dim: single dots, then pairs); the front layer's
         * stars a plus their size, bright ones lit; the ship mid-sky, its thruster flickering, the crosshair's brackets
         * SIZE rows round its height, the star sounding now ringed. Behind the ship, the stars that sounded as they
         * crossed, joined into a constellation (what was heard). On the panel with LOCK up, the loop below: its stars
         * joined, the one played ringed when the step played the loop instead of the sky (the brackets dim then), a bar
         * where LEN ends it. A step FILL ARP filled: a hollow diamond at the crosshair, at the note it played */
        const gen_constel_t *g = tessera_constel(tr);
        int lock = tessera.evolve[tr].lock != 0;
        int32_t x0 = is_panel ? 18 : 13, sw = is_panel ? 202 : 218, top = is_panel ? 6 : y_base - 2;
        int32_t sh = is_panel ? (lock ? 66 : 96) : 26, cw = sw / 16, sx = x0 + 7 * cw + cw / 2;
        int32_t row = g->ship >> 8, wd = g->size > 7u ? 7 : (int32_t)g->size, i, px = 0, py = 0, pv = 0;
#define CS_Y(r) (top + sh - 3 - (int32_t)(r) * (sh - 6) / (int32_t)(GEN_CS_ROWS - 1u))
        for (uint32_t l = 2; l > 0; l--) {
            uint32_t c0 = (uint32_t)g->col >> l;
            for (i = -7; i < 9; i++) {
                uint32_t st = gen_cs_star(g->sky, c0 + (uint32_t)i, l, 30u);
                int32_t x = sx + i * cw, y;
                if (!st) continue;
                y = CS_Y((st & 15u) - 1u);
                cv_rect(x, y, 1, 1, dim);
                if (l == 1u) cv_rect(x + 2, y, 1, 1, dim);
            }
        }
        for (i = -7; i <= 0; i++) {                         /* (the constellation behind the ship: its lines first) */
            uint32_t st = gen_cs_star(g->sky, (uint32_t)g->col + (uint32_t)i, 0, g->dens);
            int32_t y;
            if (!st || !((g->trail >> (uint32_t)-i) & 1u)) continue;
            y = CS_Y((st & 15u) - 1u);
            if (pv) cv_line(px, py, sx + i * cw, y, c);
            px = sx + i * cw, py = y, pv = 1;
        }
        for (i = -7; i < 9; i++) {
            uint32_t st = gen_cs_star(g->sky, (uint32_t)g->col + (uint32_t)i, 0, g->dens);
            int32_t x = sx + i * cw, y, a;
            int heard = i <= 0 && ((g->trail >> (uint32_t)-i) & 1u);
            if (!st) continue;
            y = CS_Y((st & 15u) - 1u);
            a = 1 + (int32_t)((st >> 6) & 3u) / 2;
            cv_rect(x - a, y, 2 * a + 1, 1, heard || (st >> 4) & 2u ? T_TEXT : i < 0 ? dim : c);
            cv_rect(x, y - a, 1, 2 * a + 1, heard || (st >> 4) & 2u ? T_TEXT : i < 0 ? dim : c);
            if (!i && g->caught) cv_ring(x, y, 9, T_ACCENT);
        }
        {
            int32_t y = CS_Y(row), yt = CS_Y(row + wd > 14 ? 14 : row + wd) - 4, yb = CS_Y(row - wd < 0 ? 0 : row - wd) + 4;
            int32_t f = (int32_t)(g->col & 1u);
            uint16_t bc = g->held ? dim : c;
            cv_rect(sx - 4, yt, 9, 1, bc); cv_rect(sx - 4, yt, 1, 3, bc); cv_rect(sx + 4, yt, 1, 3, bc);
            cv_rect(sx - 4, yb, 9, 1, bc); cv_rect(sx - 4, yb - 2, 1, 3, bc); cv_rect(sx + 4, yb - 2, 1, 3, bc);
            cv_rect(sx - 22, y - 1, 9, 3, T_TEXT);                   /* the ship: body, nose, fins, thruster */
            cv_rect(sx - 13, y, 3, 1, T_TEXT);
            cv_rect(sx - 21, y - 3, 3, 2, T_TEXT);
            cv_rect(sx - 21, y + 2, 3, 2, T_TEXT);
            cv_rect(sx - 25 - 2 * f, y, 3 + 2 * f, 1, T_ACCENT);
            if (g->filled && song.playing) {
                int32_t fy = CS_Y(g->filled - 1u);
                cv_rect(sx - 2, fy - 1, 1, 1, c); cv_rect(sx + 2, fy - 1, 1, 1, c);
                cv_rect(sx - 2, fy + 1, 1, 1, c); cv_rect(sx + 2, fy + 1, 1, 1, c);
                cv_rect(sx - 3, fy, 1, 1, c); cv_rect(sx + 3, fy, 1, 1, c);
                cv_rect(sx - 1, fy - 2, 3, 1, c); cv_rect(sx - 1, fy + 2, 3, 1, c);
            }
        }
#undef CS_Y
        if (is_panel && lock) {
            int32_t ly = top + sh + 8, lh = 22;
            uint32_t now = song.playing && g->held ? (uint32_t)g->held - 1u : 16u, n = g->len >= 1u && g->len <= 16u ? g->len : 16u;
            px = -1;
            cv_rect(x0, ly + lh + 2, (int32_t)n * cw, 1, dim);
            if (n < 16u) cv_rect(x0 + (int32_t)n * cw, ly - 2, 1, lh + 5, c);
            for (uint32_t k = 0; k < n; k++) {
                uint32_t v = g->loop[k];
                int32_t x = x0 + (int32_t)k * cw + cw / 2, y;
                if (!(v & 15u)) {
                    if (k == now) cv_rect(x - 1, ly + lh + 1, 3, 3, T_TEXT);
                    continue;
                }
                y = ly + lh - (int32_t)((v & 15u) - 1u) * lh / (int32_t)(GEN_CS_ROWS - 1u);
                if (px >= 0) cv_line(px, py, x, y, dim);
                px = x, py = y;
            }
            for (uint32_t k = 0; k < n; k++) {
                uint32_t v = g->loop[k];
                int32_t x = x0 + (int32_t)k * cw + cw / 2, y;
                if (!(v & 15u)) continue;
                y = ly + lh - (int32_t)((v & 15u) - 1u) * lh / (int32_t)(GEN_CS_ROWS - 1u);
                cv_rect(x - 1, y - 1, 3, 3, (v >> 4) & 2u ? T_TEXT : c);
                if (k == now) cv_ring(x, y, 9, T_TEXT);
            }
        }
    } else if (mode == TESS_ENG_SERIES) {
        /* the series as a contour: the next 16 steps' degrees as bars (the one playing lit, a line joining their tops
         * behind them, so it never crosses a bar), the loop's length marked under them; LOOP OFF a dashed line, the series
         * running on */
        const gen_series_t *g = tessera_series(tr);
        int32_t x0 = is_panel ? 18 : 13, sw = is_panel ? 202 : 218, top = is_panel ? 10 : y_base - 2;
        int32_t sh = is_panel ? 88 : 26, cw = sw / 16, px = -1, py = 0;
        gen_series_t p = *g;                                 /* (from the step just played) */
        if (p.n) p.n--;
        for (int pass = 0; pass < 2; pass++)                 /* (the line first, the bars over it) */
            for (uint32_t k = 0; k < 16u; k++) {
                uint32_t d = gen_sr_degree(&p, k), cur = song.playing && g->n && k == 0u;
                int32_t x = x0 + (int32_t)k * cw, h = 3 + (int32_t)d * (sh - 3) / 14, y = top + sh - h;
                if (pass) {
                    cv_rect(x + 1, y, cw - 3, h, cur ? T_TEXT : c);
                    continue;
                }
                if (px >= 0) cv_line(px, py, x + cw / 2 - 1, y, dim);
                px = x + cw / 2 - 1, py = y;
            }
        if (is_panel) {
            int32_t ly = top + sh + 8;
            uint32_t l = g->loop;
            if (l) {
                cv_rect(x0 + 1, ly, (int32_t)l * cw - 3, 2, c);
                cv_rect(x0 + 1, ly - 3, 1, 5, c);
                cv_rect(x0 + (int32_t)l * cw - 3, ly - 3, 1, 5, c);
            } else
                for (int32_t x = x0 + 1; x < x0 + sw - 3; x += 6) cv_rect(x, ly, 3, 2, dim);
        }
    } else if (mode == TESS_ENG_ANSWER && tessera_answer(tr)->mode == TESS_AN_BEND) {
        /* BEND: the repeats waiting, on a line of the steps ahead (the nearest at the left), a note a dot at its height
         * (the lowest to the highest waiting), dim once it has repeated twice; the panel: BEND and how many wait */
        int32_t x0 = is_panel ? 18 : 13, sw = is_panel ? 204 : 216, top = is_panel ? 12 : y_base - 2;
        int32_t sh = is_panel ? 60 : 24;
        uint32_t lo = 127, hi = 0, live = 0, span = 2u * tessera_answer(tr)->time + 2u, k;
        char b[16];
        for (k = 0; k < TESS_AN_TAPS; k++)
            if (tess_an.t_left[tr][k]) {
                uint32_t nt = tess_an.t_note[tr][k];
                lo = nt < lo ? nt : lo;
                hi = nt > hi ? nt : hi;
                live++;
            }
        if (!live) lo = 60, hi = 72;
        if (hi < lo + 12u) hi = lo + 12u;
        cv_rect(x0, top + sh + 3, sw, 1, dim);
        for (k = 0; k < TESS_AN_TAPS; k++) {
            uint32_t l = tess_an.t_left[tr][k];
            int32_t x, y;
            if (!l) continue;
            if (l > span) l = span;
            x = x0 + 4 + (int32_t)(l - 1u) * (sw - 8) / (int32_t)(span - 1u);
            y = top + sh - (int32_t)(tess_an.t_note[tr][k] - lo) * sh / (int32_t)(hi - lo);
            cv_rect(x - 2, y - 2, 5, 5, tess_an.t_gen[tr][k] >= 2u ? dim : c);
        }
        if (is_panel) {
            str_cpy(b, "BEND ", sizeof b);
            fmt_int(b + 5, (int32_t)live);
            cv_text(x0, top + sh + 13, &AF_S, live ? b : "PLAY KEYS", c);
        }
    } else if (mode == TESS_ENG_ANSWER) {
        /* the phrase on a staff of its steps: a note a dot at its height (the lowest to the highest played), lines
         * joining them, the one playing ringed; under it what ANSWER does now: LISTENING, an answer of FADE's count
         * (a dot an answer, the played ones dim), LOOPS, or PLAY KEYS. The dots dim as the answers fade */
        const tessera_answer_t *a = tessera_answer(tr);
        int32_t x0 = is_panel ? 18 : 13, sw = is_panel ? 204 : 216, top = is_panel ? 12 : y_base - 2;
        int32_t sh = is_panel ? 60 : 24, px = -1, py = 0;
        uint32_t n = a->n, span = n ? (uint32_t)a->at[n - 1u] + 1u : 1u, lo = 127, hi = 0, ph = tess_an.phase[tr];
        uint32_t cnt = tessera_answer_count(tr), now = tess_an.slot[tr];
        uint16_t dc = ph == TESS_AN_PLAY && cnt && tess_an.ans[tr] * 2u >= cnt ? dim : c;
        char b[16];
        if (span < 8u) span = 8u;
        for (uint32_t i = 0; i < n; i++) {
            lo = a->note[i] < lo ? a->note[i] : lo;
            hi = a->note[i] > hi ? a->note[i] : hi;
        }
        if (hi < lo + 7u) hi = lo + 7u;
        cv_rect(x0, top + sh + 3, sw, 1, dim);
        for (int pass = 0; pass < 2; pass++)            /* (the lines first, the dots over them) */
            for (uint32_t i = 0; i < n; i++) {
                int32_t x = x0 + 4 + (int32_t)a->at[i] * (sw - 8) / (int32_t)(span - 1u);
                int32_t y = top + sh - (int32_t)(a->note[i] - lo) * sh / (int32_t)(hi - lo);
                if (!pass) {
                    if (px >= 0) cv_line(px, py, x, y, dim);
                    px = x, py = y;
                    continue;
                }
                cv_rect(x - 2, y - 2, 5, 5, ph == TESS_AN_HEAR ? T_TEXT : dc);
                if (song.playing && now == i + 1u && (ph == TESS_AN_PLAY || ph == TESS_AN_LOOP)) cv_ring(x, y, 9, T_TEXT);
            }
        if (is_panel) {
            int32_t ly = top + sh + 14;
            if (ph == TESS_AN_HEAR) {
                str_cpy(b, "LISTENING", sizeof b);
            } else if (!n || ph == TESS_AN_IDLE) {
                str_cpy(b, "PLAY KEYS", sizeof b);
            } else if (!cnt) {
                str_cpy(b, "LOOPS", sizeof b);
            } else {
                str_cpy(b, "ANSWER ", sizeof b);
                fmt_int(b + 7, (int32_t)(tess_an.ans[tr] + 1u));
                for (uint32_t k = 0; k < cnt; k++)
                    cv_rect(x0 + sw - (int32_t)(cnt - k) * 8, ly + 4, 5, 5, k < tess_an.ans[tr] ? dim : k == tess_an.ans[tr] ? T_TEXT : c);
            }
            cv_text(x0, ly - 1, &AF_S, b, ph == TESS_AN_HEAR ? T_TEXT : c);
        }
    } else if (mode == TESS_ENG_CHORD) {
        /* the progression as a row of cards, a chord's name each, the one playing filled with a bar under it for how far
         * through it is; the panel adds an octave of keys from C, the playing chord's notes lit (its root ACCENT) */
        static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
        const gen_chord_t *g = tessera_chord(tr);
        int32_t x0 = is_panel ? 18 : 13, sw = is_panel ? 204 : 216, top = is_panel ? 10 : y_base - 2;
        int32_t ch = is_panel ? 40 : 22;
        uint32_t n = gen_chord_len(g), cur = g->n ? g->idx : 0u, pcs = 0, len = gen_chord_steps(g, tess_steps_per_bar(&trk[tr]));
        int32_t cw = sw / (int32_t)n;
        char b[12];
        TEXT_CASE(1);
        for (uint32_t i = 0; i < n; i++) {
            int32_t x = x0 + (int32_t)i * cw;
            uint32_t at = tessera_chord_at(tr, i, b), on = i == cur;
            for (char *q = b; *q; q++)                  /* ("dim" as its symbol: "B\xB0", "C\xB07") */
                if (q[0] == 'd' && q[1] == 'i' && q[2] == 'm') {
                    q[0] = (char)0xB0;
                    for (char *s2 = q + 1; (s2[0] = s2[2]) != 0; s2++)
                        ;
                    break;
                }
            static const aafont_t *const FIT[3] = {&AF_M, &AF_S, &AF_X};
            const aafont_t *f = 0;
            uint16_t tc = on ? bg : c, tb = on ? c : bg;
            for (uint32_t k = is_panel && n <= 4u ? 0u : 1u; k < 3u && !f; k++)   /* (the largest the card holds) */
                if (text_w(FIT[k], b) <= cw - 6) f = FIT[k];
            if (on) pcs = at;
            if (on) cv_rrect(x + 1, top, cw - 3, ch, 3, c, bg);
            else cv_frame(x + 1, top, cw - 3, ch, dim);
            if (f) {
                cv_text_c(x + cw / 2 - 1, top + (ch - f->h) / 2, f, b, tc, tb);
            } else {                                     /* too wide for one line: the root over its quality, the quality
                                                          * in the largest face the cell holds; still too wide (CIRCLE's
                                                          * seven cells): "maj" as "M" ("FM7") */
                uint32_t rl = b[1] == '#' || b[1] == 'b' ? 2u : 1u;
                char r[3] = {b[0], rl > 1u ? b[1] : 0, 0};
                char *qs = b + rl;
                int32_t y = top + (ch - (is_panel ? 26 : 22)) / 2;
                const aafont_t *qf = is_panel && text_w(&AF_S, qs) <= cw - 6 ? &AF_S : &AF_X;
                if (text_w(qf, qs) > cw - 6 && qs[0] == 'm' && qs[1] == 'a' && qs[2] == 'j') {
                    qs[2] = 'M';
                    qs += 2;
                    if (is_panel && text_w(&AF_S, qs) <= cw - 6) qf = &AF_S;
                }
#if MELODEE_LOOK
                if (text_w(qf, qs) > cw - 4 && qs[0] == 'm' && qs[1] == '7' && qs[2] == 'b' && qs[3] == '5')
                    qs[2] = 0, qs[0] = (char)0xF8;      /* (the 5 x 7 face's cells hold two letters: "m7b5" as its symbol) */
                if (text_w(qf, qs) > cw - 4) qs[(cw - 4) / text_w(qf, "M")] = 0;
#endif
                cv_text_c(x + cw / 2 - 1, y, is_panel ? &AF_S : &AF_X, r, tc, tb);
                cv_text_c(x + cw / 2 - 1, y + (is_panel ? LOOK(14, 16) : LOOK(10, 15)), qf, qs, tc, tb);
            }
            if (on && song.playing && g->n) {
                uint32_t in = (g->n - 1u) % len + 1u;
                cv_rect(x + 1, top + ch + 3, (cw - 3) * (int32_t)in / (int32_t)len, 2, T_TEXT);
            }
        }
        TEXT_CASE(0);
        if (is_panel) {
            int32_t ky = top + ch + 12, kw = sw / 12;
            for (uint32_t k = 0; k < 12u; k++) {
                uint32_t lit = (pcs >> k) & 1u, root = k == (pcs >> 12);
                cv_rrect(x0 + (int32_t)k * kw + 1, BLACK[k] ? ky : ky + 8, kw - 3, BLACK[k] ? 26 : 28, 2,
                         !lit ? T_RAISE : root ? T_ACCENT : c, bg);
            }
        }
    } else if (mode == TESS_ENG_QUAD) {
        /* the whole grid whatever track is selected: a row a track, a cell a bar at its pitch (a rest a dash), the cell
         * each QUAD row plays lit; a row not in QUAD dim. Panel, on all four sides: above each column its MOVE (an arrow
         * down or up, RAND a dice's two dots, STOP a dash), below it its EVERY; left each row's track and DIR; right
         * its RANGE and its LINKs (a dot a track, lit when linked). OCT- held: the column KNOB 3 and 4 set lit */
        int32_t top = is_panel ? 13 : y_base, lane = is_panel ? 21 : 6, x0 = is_panel ? 50 : 13, cw = is_panel ? 30 : 50;
        int32_t gap = is_panel ? 4 : 6;
        int layer = quad_cols_on();
        static const char *const QD[GEN_QD_COUNT] = {">", "<", "<>", "?", "="};
        static const char *const QR[GEN_QR_COUNT] = {"3", "1", "2", "+-1"};
        if (is_panel) {
            for (uint32_t i = 0; i < 4u; i++) {
                int32_t cx = x0 + (int32_t)i * (cw + gap) + cw / 2, y = 3;
                uint32_t mv = tessera.qcol[i] & 3u;
                int sel = layer && i == (tessera.qcol_sel & 3u);
                uint16_t mc = sel ? T_TEXT : mv ? c : T_MID;
                char e[4] = {'/', 0, 0, 0};
                if (mv == GEN_QC_DOWN || mv == GEN_QC_UP)
                    for (int32_t k = 0; k < 4; k++)      /* (a triangle, 7 wide, its point the way the cells go) */
                        cv_rect(cx - 3 + k, mv == GEN_QC_DOWN ? y + k : y + 3 - k, 7 - 2 * k, 1, mc);
                else if (mv == GEN_QC_RAND) {
                    cv_rect(cx - 3, y, 2, 2, mc);
                    cv_rect(cx + 1, y + 2, 2, 2, mc);
                } else
                    cv_rect(cx - 3, y + 2, 7, 1, mc);
                fmt_int(e + 1, tessera_quad_every(i));
                cv_text_c(cx, top + 4 * lane - 1, &AF_S, e, sel ? T_TEXT : mv ? c : T_MID, bg);
                if (sel) cv_rect(cx - cw / 2, top - 3, cw, 1, T_TEXT);
            }
        }
        for (uint32_t r = 0; r < TESSERA_TRACKS; r++) {
            const gen_quad_t *q = tessera_quad(r);
            int on = tessera.mode[r] == TESS_ENG_QUAD;
            int32_t ly = top + (int32_t)r * lane;
            if (is_panel) {
                char lb[3] = {'T', (char)('1' + r), 0};
                uint16_t tc = r == tr ? T_TEXT : on ? c : dim;
                cv_text(LOOK(10, 3), ly + (lane - 14) / 2, &AF_S, lb, tc);
                cv_text(LOOK(30, 27), ly + (lane - 14) / 2, &AF_S, QD[q->dir % GEN_QD_COUNT], on ? tc : dim);
                cv_text(x0 + 4 * (cw + gap) + 2, ly + (lane - 14) / 2, &AF_S, QR[q->range % GEN_QR_COUNT], on ? tc : dim);
                for (uint32_t k = 0; k < TESSERA_TRACKS; k++) {   /* (its LINKs: a dot a track, none for its own) */
                    int32_t dx = LOOK(208, 225) + (int32_t)k * LOOK(5, 4), dy = ly + lane / 2 - 1;
                    if (k == r) continue;
                    cv_rect(dx, dy, 3, 3, on && ((q->link >> k) & 1u) ? T_ACCENT : dim);
                }
            }
            for (uint32_t i = 0; i < 4u; i++) {
                int32_t sx = x0 + (int32_t)i * (cw + gap), v = q->cell[i] > 21u ? 21 : q->cell[i];
                int cur = on && i == q->pos;
                uint16_t col = !on ? dim : cur ? T_TEXT : c;
                if (!is_panel) {
                    if (v) cv_rect(sx, ly, cw, lane - 2, col);
                    else cv_rect(sx, ly + lane - 3, cw, 1, col);
                    continue;
                }
                cv_rect(sx, ly + lane - 3, cw, 1, dim);
                if (v) {
                    int32_t bh = 3 + (v - 1) * (lane - 7) / 20;
                    cv_rrect(sx, ly + lane - 4 - bh, cw, bh, 2, col, bg);
                } else {
                    cv_rect(sx + cw / 2 - 4, ly + lane - 7, 8, 2, col);
                }
                if (cur) cv_rect(sx, ly + lane - 2, cw, 2, T_TEXT);   /* (the cell playing, underlined) */
            }
        }
    }
}

/* FORM page: one cell per section of the form (tall = A, medium = B, short = C); the playing one is lit
 * and a line under it fills with the bars elapsed */
static void graph_form(const track_t *t, uint16_t c)
{
    uint32_t tr = trk_index(t), pos = 0, bar = 0, of = 0, i, len, w;
    uint8_t seq[4];
    int flash = 0;
    len = tessera_form_get(tr, seq, &pos);
    tessera_phrase(tr, &bar, &of, &flash);
    if (!len) {
        cv_rect(13, 30, 200, 2, T_RAISE);
        return;
    }
    w = (200u - 4u * (len - 1u)) / len;
    for (i = 0; i < len; i++) {
        int32_t x = 13 + (int32_t)(i * (w + 4u)), hh = 18 - 6 * (int32_t)seq[i];
        uint16_t col = i == pos ? (flash ? T_TEXT : c) : T_RAISE;
        cv_rrect(x, 36 - hh, (int32_t)w, hh, 1, col, T_SURF);
        cv_rect(x, 39, (int32_t)w, 1, T_RAISE);
        if (i == pos && of)
            cv_rect(x, 39, (int32_t)(w * (bar + 1u) / of), 2, c);
    }
}

/* EVOLVE page: phrase progress strip, one cell per bar until the next mutation; all cells flash on a mutation */
/* a STEP track's EVOLVE page, under the bars to the next round: its steps as a small roll, the phrase across the
 * panel. A step playing as written: a bar at its pitch; a change: the step as written hollow, what plays now solid in
 * the accent colour (a ratchet split into its hits, a passing note or a ghost in a rest, a dropped note only the
 * hollow one); a drum hit in the middle row. Under it, what HOW does now (SERIAL: the transform's name) and how far the
 * steps are from home: the share playing a change */
static void graph_step_evolve(const track_t *t, uint32_t tr, uint16_t c)
{
    static const char *const SER[5] = {"", "BACKWARDS", "UPSIDE DOWN", "ROTATE ", "HALF SPEED"};
    const step_t *st = t->step;
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP), i, k, arg = 0, ser = tessera_step_serial(tr, &arg), n = 0;
    int32_t lo = 127, hi = 0, cw = PANEL_W / (int32_t)len, bw = cw > 3 ? cw - 2 : cw > 1 ? cw - 1 : 1;
    char lab[16];
    step_t v;
    for (i = 0; i < len; i++) {                          /* (the pitch range: as written and as played) */
        for (k = 0; k < 2u; k++) {
            const step_t *s = k ? (tessera_step_now(tr, i, &v) ? &v : 0) : &st[i];
            if (s && s->time == ST_NOTE && s->n) {
                if (s->note[0] < lo) lo = s->note[0];
                if (s->note[0] > hi) hi = s->note[0];
            }
        }
    }
    if (lo > hi) lo = hi = 60;
    for (i = 0; i < len; i++) {
        int32_t x = PANEL_X0 + (int32_t)i * cw + (cw - bw) / 2, ch = tessera_step_now(tr, i, &v), y, r;
        const step_t *s = &st[i];
        n += (uint32_t)ch;
        for (k = 0; k < 2u; k++) {                       /* (as written, then the change over it) */
            const step_t *p = k ? &v : s;
            if (k && !ch) break;
            if (p->time != ST_NOTE || (!p->n && !p->hit)) {
                if (!k && !ch) cv_rect(x, 66, bw, 2, T_RAISE);
                continue;
            }
            y = !p->n ? 36 : hi == lo ? 36 : 60 - (p->note[0] - lo) * 48 / (hi - lo);
            if (!k) {
                if (ch) cv_frame(x, y, bw, 5, T_MID);
                else cv_rect(x, y, bw, 5, T_TEXT);
                continue;
            }
            r = p->time == ST_NOTE ? (int32_t)step_ratch(p) : 1;
            if (r > 1 && bw >= 2 * r - 1) {               /* (a ratchet: its hits) */
                int32_t hw = (bw - (r - 1)) / r;
                for (int32_t h = 0; h < r; h++) cv_rect(x + h * (hw + 1), y, hw, 5, c);
            } else {
                cv_rect(x, y, bw, 5, c);
            }
        }
        if (song.playing && i == t->seq_idx) cv_rect(x, 70, bw, 2, c);
    }
    if (ser) {
        str_cpy(lab, SER[ser % 5u], sizeof lab);
        if (ser == TESS_SV_SER_ROT) fmt_int(lab + 7, arg);
    } else {
        str_cpy(lab, pid_desc(PID_TESS(TX_SV_HOW), tr)->names[tessera.sv_how[tr] % TESS_SV_HOWS], sizeof lab);
    }
    cv_text(13, 80, &AF_S, lab, n ? T_TEXT : T_MID);
    cv_text_r(170, 81, &AF_X, "HOME", T_MID, T_SURF);    /* (the meter: empty at home) */
    cv_frame(176, 82, 50, 8, T_LINE);
    if (n) cv_rect(177, 83, (int32_t)(n * 48u / len) ? (int32_t)(n * 48u / len) : 1, 6, c);
}

static void graph_evolve(const track_t *t, uint16_t c)
{
    uint32_t tr = trk_index(t), bar = 0, of = 0, n, i, w;
    int flash = 0, step = tessera_step_on(tr);
    tessera_phrase(tr, &bar, &of, &flash);
    n = of ? of : 1u;
    w = (200u - 2u * (n - 1u)) / n;
    for (i = 0; i < n; i++) {
        int32_t x = 13 + (int32_t)(i * (w + 2u));
        uint16_t col = T_RAISE;
        if (of) {
            if (flash) col = c;
            else if (i < bar) col = T_TEXT;
            else if (i == bar && song.playing) col = c;
        }
        cv_rrect(x, step ? -4 : 20, (int32_t)w, step ? 6 : of ? 16 : 4, 1, col, T_SURF);
    }
    if (step) graph_step_evolve(t, tr, c);
}

/* TWEAK page: one small picture under each card. SHIFT: the note moved off its written pitch (the dashed line);
 * DROP: 8 hits, the share it drops hollow; HUMAN: 5 notes' gates and loudness, uneven as it rises; FOLLOW: the
 * four tracks, the one followed filled in its colour, this one dashed. At their off positions: level, full, even, none lit */
static void graph_tweak(const track_t *t, uint16_t c)
{
    static const uint8_t DROP_ORDER[8] = {3, 6, 0, 5, 2, 7, 1, 4};   /* which hits go first as DROP rises */
    static const int8_t HUM_LEN[5] = {-2, 5, -5, 1, 4}, HUM_VEL[5] = {3, -4, 1, -2, 5};   /* fixed jitter shapes */
    uint32_t tr = trk_index(t), i;
    const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
    int32_t x, y, sh = ev->shift, nd = ((int32_t)ev->drop * 8 + 50) / 100, hu = ev->human;
    /* SHIFT: +-24 over +-40 px around the middle */
    x = CARD_X(0u);
    for (i = 0; i < 9u; i++)
        cv_rect(x + 6 + (int32_t)i * 5, 61, 3, 1, T_MID);
    y = 61 - sh * 40 / 24;
    if (sh) cv_rect(x + 26, y < 61 ? y + 3 : 62, 2, y < 61 ? 61 - y - 3 : y - 62, T_LINE);
    cv_rrect(x + 10, y - 2, 34, 5, 2, sh ? c : T_DIM, T_SURF);
    /* DROP: two rows of four */
    x = CARD_X(1u);
    for (i = 0; i < 8u; i++) {
        int32_t hx = x + 5 + (int32_t)(i % 4u) * 12, hy = 44 + (int32_t)(i / 4u) * 22, gone = 0, k;
        for (k = 0; k < nd; k++)
            if (DROP_ORDER[k] == i) gone = 1;
        if (gone) cv_frame(hx, hy, 9, 14, T_LINE);
        else cv_rrect(hx, hy, 9, 14, 2, c, T_SURF);
    }
    /* HUMAN: gates shortened by up to HUMAN / 2 %, loudness +-HUMAN / 5 as the bar's thickness */
    x = CARD_X(2u);
    for (i = 0; i < 5u; i++) {
        int32_t w = 44 - 44 * (HUM_LEN[i] + 5) * hu / 1000, h = 5 + HUM_VEL[i] * hu / 100;
        cv_rrect(x + 5, 36 + (int32_t)i * 12 + (8 - h) / 2, w, h, 1, hu ? c : T_DIM, T_SURF);
    }
    /* FOLLOW: the tracks as numbered cells */
    x = CARD_X(3u);
    for (i = 0; i < TESSERA_TRACKS; i++) {
        int32_t cx = x + 4 + (int32_t)(i % 2u) * 25, cy = 40 + (int32_t)(i / 2u) * 25;
        char n[2] = {(char)('1' + i), 0};
        if (ev->follow == i + 1u) {                     /* (the track followed: in its own colour) */
            cv_rrect(cx, cy, 21, 21, 3, T_TRK(i), T_SURF);
            cv_text_c(cx + 11, cy + 4, &AF_S, n, T_BG, T_TRK(i));
        } else {
            if (i == tr) cv_dashed(cx, cy, 21, 21, 3, ev->follow ? T_TEXT : T_MID);
            else cv_rrect(cx, cy, 21, 21, 3, T_RAISE, T_SURF);
            cv_text_c(cx + 11, cy + 4, &AF_S, n, i == tr ? T_TEXT : T_MID, i == tr ? T_SURF : T_RAISE);
        }
    }
}

/* TWEAK 2 page. BRANCH: a stem forking in two, the branch to TO as thick as its chance (COIN: both branches shaded by
 * their share);
 * TO: the four tracks as numbered cells (as FOLLOW), the one hits go to filled, this one dashed; LOGIC: 8 steps of
 * this track (top), of WITH's (middle) and what plays (bottom); COND: 8 bars, those a hit may play in filled */
static void graph_tweak2(const track_t *t, uint16_t c)
{
    static const uint8_t ME = 0xD6u, OTHER = 0x4Du;         /* 8 steps' hits, step 1 the low bit */
    uint32_t tr = trk_index(t), i, res = ME;
    const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
    int on = ev->br_to && ev->br_to != tr + 1u, lg = ev->logic && ev->lg_with && ev->lg_with != tr + 1u;
    int32_t x, w;
    /* BRANCH: the stem from the bottom, this track's branch up left, TO's up right. COIN: each branch as strong in
     * colour and as thick as its share of the hits (BRANCH % to TO's, the rest to this one's) */
    x = CARD_X(0u);
    cv_rect(x + 24, 62, 3, 18, T_MID);
    w = on ? 1 + (int32_t)ev->branch * 4 / 100 : 0;
    if (on && ev->br_mode == TESS_BR_COIN) {
        int32_t p = ev->branch > 100u ? 100 : (int32_t)ev->branch;
        cv_line_t(x + 25, 62, x + 8, 40, ux_mix(T_LINE, c, 100 - p), 1 + (100 - p) * 4 / 100);
        cv_line_t(x + 25, 62, x + 42, 40, ux_mix(T_LINE, c, p), w);
        cv_rrect(x + 3, 34, 10, 10, 3, ux_mix(T_RAISE, c, 100 - p), T_SURF);
        cv_rrect(x + 38, 34, 10, 10, 3, ux_mix(T_RAISE, c, p), T_SURF);
    } else {
        cv_line_t(x + 25, 62, x + 8, 40, T_MID, 2);
        if (on && w) cv_line_t(x + 25, 62, x + 42, 40, c, w);
        else cv_line(x + 25, 62, x + 42, 40, T_LINE);
        cv_rrect(x + 3, 34, 10, 10, 3, T_RAISE, T_SURF);
        cv_rrect(x + 38, 34, 10, 10, 3, on && ev->branch ? c : T_RAISE, T_SURF);
    }
    /* TO: the tracks as numbered cells */
    x = CARD_X(1u);
    for (i = 0; i < TESSERA_TRACKS; i++) {
        int32_t cx = x + 4 + (int32_t)(i % 2u) * 25, cy = 40 + (int32_t)(i / 2u) * 25;
        char n[2] = {(char)('1' + i), 0};
        if (on && ev->br_to == i + 1u) {               /* (as FOLLOW: in the track's colour) */
            cv_rrect(cx, cy, 21, 21, 3, T_TRK(i), T_SURF);
            cv_text_c(cx + 11, cy + 4, &AF_S, n, T_BG, T_TRK(i));
        } else {
            if (i == tr) cv_dashed(cx, cy, 21, 21, 3, on ? T_TEXT : T_MID);
            else cv_rrect(cx, cy, 21, 21, 3, T_RAISE, T_SURF);
            cv_text_c(cx + 11, cy + 4, &AF_S, n, i == tr ? T_TEXT : T_MID, i == tr ? T_SURF : T_RAISE);
        }
    }
    /* LOGIC: three rows of 8 steps */
    if (lg) res = ev->logic == TESS_LG_AND ? ME & OTHER : ev->logic == TESS_LG_OR ? ME | OTHER :
                  ev->logic == TESS_LG_XOR ? ME ^ OTHER : ME & ~OTHER & 0xFFu;
    x = CARD_X(2u);
    for (i = 0; i < 8u; i++) {
        int32_t hx = x + 3 + (int32_t)i * 6;
        if ((ME >> i) & 1u) cv_rect(hx, 36, 5, 8, T_MID);
        else cv_rect(hx, 42, 5, 2, T_RAISE);
        if ((OTHER >> i) & 1u) cv_rect(hx, 50, 5, 8, lg ? T_MID : T_DIM);
        else cv_rect(hx, 56, 5, 2, T_RAISE);
        if ((res >> i) & 1u) cv_rrect(hx, 66, 5, 12, 1, lg ? c : T_DIM, T_SURF);
        else cv_rect(hx, 76, 5, 2, T_RAISE);
    }
    /* COND: 8 bars in two rows of four */
    x = CARD_X(3u);
    for (i = 0; i < 8u; i++) {
        static const uint8_t PLAYS[TESS_COND_COUNT] = {0xFF, 0x55, 0xAA, 0x11, 0x22, 0x44, 0x88, 0x01, 0x80, 0x01, 0xFE};
        int32_t hx = x + 5 + (int32_t)(i % 4u) * 12, hy = 40 + (int32_t)(i / 4u) * 22;
        if ((PLAYS[ev->cond % TESS_COND_COUNT] >> i) & 1u) cv_rrect(hx, hy, 9, 14, 2, ev->cond ? c : T_DIM, T_SURF);
        else cv_frame(hx, hy, 9, 14, T_LINE);
    }
}

/* ORGANIC page (LFO family): the track's TIDE, its three circuits as dots on their lines (TIDE 1, 2, 3 from the top,
 * slowest first: organic_out 0, 2, 1; -1 left, +1 right), and its SWARM, eight bars up or down from the middle, slowest left. Live: graph_sig
 * redraws it as they move */
static void mx_graph(uint16_t c);                       /* MATRIX (ui_matrix.c) */
static uint32_t mx_sig(void);
static void graph_organic(const track_t *t, uint16_t c)
{
    static const char *const NAME[3] = {"T1", "T2", "T3"};
    static const uint8_t OUT[3] = {0, 2, 1};            /* (TIDE 2 is organic.c's third circuit, the 3 minute one) */
    uint32_t tr = trk_index(t) % TESSERA_TRACKS, i;
    for (i = 0; i < 3u; i++) {
        int32_t y = 22 + (int32_t)i * 28, v = organic_out(tr, OUT[i]);
        cv_text(PANEL_X0, y - 5, &AF_X, NAME[i], T_MID);
        cv_rect(PANEL_X0 + 26, y, 84, 1, T_RAISE);
        cv_rect(PANEL_X0 + 67, y - 4, 1, 9, T_RAISE);
        cv_ball(PANEL_X0 + 67 + v * 38 / 32767, y, 7, c);
    }
    cv_rect(PANEL_X0 + 120, 50, 100, 1, T_RAISE);
    for (i = 0; i < 8u; i++) {
        int32_t x = PANEL_X0 + 122 + (int32_t)i * 12, h = organic_out(tr, 3u + i) * 38 / 32767;
        if (h > 0) cv_rect(x, 50 - h, 9, h, c);
        else if (h < 0) cv_rect(x, 51, 9, -h, c);
    }
}

/* LENGTH page (NOTE LENGTH, note_len.c): a bar of the track's steps at its DIV (the grid along the bottom), an example
 * rhythm's hits on it (ticks), and above them the notes those hits play, as long as the mode makes them: STEP the
 * step's GATE, FIXED LEN (at most KEYS at once, one row each: a hit past KEYS cuts the one nearest its end, the same as
 * note_len.c), HIT up to the next hit. A note running past the bar is cut at its edge, open there. Grids: STEP */
static void graph_notelen(const track_t *t, uint16_t c)
{
    static const uint8_t HITS[6] = {0, 3, 6, 8, 11, 14};   /* an example rhythm, in 16ths of the bar */
    static const uint8_t LEN32[6] = {1, 2, 4, 8, 16, 32};  /* 1/32 .. 1/1 in 32nds of the bar */
    uint32_t tr = trk_index(t) % TESSERA_TRACKS, m = tessera.nl_mode[tr], keys = tessera.nl_keys[tr], i, k;
    int32_t x0 = PANEL_X0 + 6, w = PANEL_W - 12, bar = w, steps, sw, gate, start[6], end[6], row[6];
    int32_t on_end[NL_KEYS];
    uint32_t div = seq_div_samples((uint32_t)t->p[P_SDIV]), barlen = 4u * seq_beat_samples();
    if (tessera.mode[tr] == TESS_ENG_GRIDS || m >= NL_COUNT) m = NL_STEP;
    if (m != NL_FIXED) keys = 1u;
    if (keys < 1u || keys > NL_KEYS) keys = NL_KEYS;
    steps = div ? (int32_t)((barlen + div / 2u) / div) : 16;
    steps = steps < 1 ? 1 : steps > 32 ? 32 : steps;
    sw = bar / steps;
    gate = sw * (t->p[P_SGATE] ? t->p[P_SGATE] : 64) / 128;
    /* the grid: a tick a step, every 4th taller */
    cv_rect(x0, 92, bar, 1, T_RAISE);
    for (i = 0; i < (uint32_t)steps; i++)
        cv_rect(x0 + (int32_t)i * sw, i % 4u ? 89 : 86, 1, i % 4u ? 3 : 6, T_RAISE);
    /* the hits on the step they fall on, and their notes */
    for (k = 0; k < NL_KEYS; k++) on_end[k] = -1;
    for (i = 0; i < 6u; i++) {
        int32_t s = (int32_t)HITS[i] * steps / 16;
        start[i] = x0 + s * sw;
        if (m == NL_FIXED) end[i] = start[i] + bar * LEN32[tessera.nl_len[tr] % 6u] / 32;
        else if (m == NL_HIT) end[i] = i + 1u < 6u ? x0 + (int32_t)HITS[i + 1u] * steps / 16 * sw : x0 + bar;
        else end[i] = start[i] + (gate > 2 ? gate : 2);
        row[i] = 0;
    }
    for (i = 0; i < 6u; i++) {                          /* (rows: KEYS at most; full: the one ending first is cut) */
        int32_t r = -1, first = -1;
        for (k = 0; k < keys; k++) {
            if (on_end[k] >= 0 && end[on_end[k]] > start[i] && start[on_end[k]] < start[i]) {
                if (first < 0 || end[on_end[k]] < end[on_end[first]]) first = (int32_t)k;
            } else if (r < 0) r = (int32_t)k;
        }
        if (r < 0) {                                    /* all held: the one nearest its end stops here */
            end[on_end[first]] = start[i];
            r = first;
        }
        row[i] = r;
        on_end[r] = (int32_t)i;
    }
    for (i = 0; i < 6u; i++) {
        int32_t y = 22 + row[i] * 15, e = end[i] > x0 + bar ? x0 + bar : end[i], ww = e - start[i] - 1;
        cv_rect(start[i], 80, 2, 6, T_TEXT);            /* the hit */
        if (ww < 2) ww = 2;
        cv_rrect(start[i], y, ww, 11, 2, c, T_SURF);
        if (end[i] > x0 + bar) cv_rect(x0 + bar - 1, y, 1, 11, T_SURF);   /* (it rings on past the bar) */
    }
}

/* TIMING page (SUB, seq_sub.c): a bar of 8 steps, an example rhythm's hits on them; each hit's step split into RATCH's
 * hits, each its share of the GATE. CHANCE below 100: the steps that would not ratchet this time, a hit each, dimmer
 * hits marking the ones skipped (the picture's choice is fixed, not the track's toss). HUMAN: each hit late by its
 * example share of it, the step a 16th at 120 BPM (125 ms), the lines left where they are */
static void graph_timing(const track_t *t, uint16_t c)
{
    static const uint8_t HITS[8] = {1, 0, 1, 1, 0, 1, 0, 1};   /* an example rhythm */
    static const uint8_t SKIP[8] = {0, 0, 37, 74, 0, 11, 0, 90};   /* the % at which each step stops ratcheting */
    static const uint8_t LATE[8] = {40, 0, 100, 10, 0, 70, 0, 25};   /* each hit's example share of HUMAN, % */
    uint32_t tr = trk_index(t) % TESSERA_TRACKS, hits = (tessera.sub_ratch[tr] & 7u) + 1u, ch = tessera.sub_chance[tr], i, k;
    uint32_t sh = tessera.sub_shape[tr] % SUB_SHAPES;
    if (tessera.mode[tr] == TESS_ENG_OFF) { hits = 4u; ch = 100u; }   /* (a STEP track: x4 shows the SHAPE) */
    int32_t x0 = PANEL_X0 + 6, w = PANEL_W - 12, sw = w / 8, g = t->p[P_SGATE] ? t->p[P_SGATE] : 64;
    cv_rect(x0, 92, w, 1, T_RAISE);
    for (i = 0; i < 8u; i++) {
        int32_t x = x0 + (int32_t)i * sw, late = sw * (int32_t)tessera.sub_human[tr] * LATE[i] / 12500;
        cv_rect(x, i % 4u ? 89 : 86, 1, i % 4u ? 3 : 6, T_RAISE);
        if (!HITS[i]) continue;
        x += late < sw / 4 ? late : sw / 4;             /* (HUMAN: a quarter of the step at most) */
        uint32_t n = hits > 1u && SKIP[i] < ch ? hits : 1u;
        int32_t part = sw / (int32_t)n, len = part * g / 128;   /* (part, len: EVEN's; SHAPE moves the hits) */
        if (len < 2) len = 2;
        for (k = 0; k < n; k++) {
            int32_t dy = n > 4u ? 4 : 8, y = 30 + (int32_t)k * dy / 2;   /* (x5..x8: the steps between hits halved) */
            int32_t hx = x + (int32_t)seq_sub_at((uint32_t)sw, k, n, sh);
            int32_t room = (int32_t)seq_sub_at((uint32_t)sw, k + 1u, n, sh) - (int32_t)seq_sub_at((uint32_t)sw, k, n, sh);
            int32_t l = len < room ? len : room;
            cv_rect(hx, 80, 2, 6, T_TEXT);              /* the hit */
            cv_rrect(hx, y, l - 1 > 2 ? l - 1 : 2, 40 - (int32_t)k * dy, 2, c, T_SURF);
        }
        if (n == 1u && hits > 1u)                       /* (CHANCE: this step plays once, its repeats marked) */
            for (k = 1; k < hits; k++)
                cv_rect(x + (int32_t)k * (sw / (int32_t)hits), 80, 2, 6, T_RAISE);
    }
}

/* ENERGY page (energy.c), the project's: a turn of the tide, full above the line, sparse below, as far as ARC swings
 * it, and where it is now (a dot); a rest, the time left on a bar along the top. Live: graph_sig redraws it as it moves */
static void graph_energy(uint16_t c)
{
    int32_t x0 = PANEL_X0 + 6, w = PANEL_W - 12, i, a = tessera.en_arc, at, lv = tessera.en_level * 32767 / 100;
    cv_rect(x0, 50, w, 1, T_RAISE);
    cv_rect(x0, 46, 1, 9, T_RAISE);
    for (i = 0; i < w; i += 2) {                     /* (round LEVEL) */
        int32_t e = en_sin((uint32_t)i, (uint32_t)w) * a / 100 + lv;
        int32_t y = 50 - (e < -32767 ? -32767 : e > 32767 ? 32767 : e) * 36 / 32767;
        cv_rect(x0 + i, y, 2, 2, a || lv ? T_MID : T_RAISE);
    }
    at = (int32_t)en_frac(energy.ph, energy.per, (uint32_t)w);
    if ((a || lv) && song.playing)
        cv_ball(x0 + at, 50 - energy_now() * 36 / 32767, 7, c);
    if (song.playing && energy_resting()) {
        int32_t len = (int32_t)(energy.rest_left / EN_BPS) * w / 18;
        cv_rrect(x0, 6, len < 4 ? 4 : len > w ? w : len, 6, 3, c, T_SURF);
    }
}

/* CHAIN page (form_chain.c), the project's FORM: its places as blocks as long as their REPEATs (A tallest), the place
 * playing filled, its phrases gone along the foot; OFF a line. Under it the tracks that follow (their numbers) */
static void graph_chain(uint16_t c)
{
    uint8_t seq[4];
    uint32_t pos = 0, left = 0, n = tessera_chain_get(seq, &pos, &left), i, tot = 0;
    int32_t x = PANEL_X0 + 6, w = PANEL_W - 12, gap = 4;
    if (!n) {
        cv_rect(x, 36, w, 2, T_RAISE);
        return;
    }
    for (i = 0; i < n; i++) tot += tessera.fc_rep[i] ? tessera.fc_rep[i] : 1u;
    for (i = 0; i < n; i++) {
        uint32_t r = tessera.fc_rep[i] ? tessera.fc_rep[i] : 1u;
        int32_t bw = (w - gap * ((int32_t)n - 1)) * (int32_t)r / (int32_t)tot, hh = 26 - 7 * (int32_t)seq[i];
        char l[2] = {(char)('A' + seq[i] % 3u), 0};
        uint16_t col = i == pos && song.playing ? c : T_RAISE;
        cv_rrect(x, 40 - hh, bw, hh, 1, col, T_SURF);
        cv_text_c(x + bw / 2, 40 - hh + 2, &AF_X, l, i == pos && song.playing ? T_BG : T_TEXT, col);
        if (i == pos && song.playing && r)
            cv_rect(x, 43, bw * (int32_t)(r - left) / (int32_t)r, 2, c);
        x += bw + gap;
    }
    for (i = 0; i < TESSERA_TRACKS; i++) {
        char t[3] = {'T', (char)('1' + i), 0};
        if (fc_follows(i)) cv_text_c(PANEL_X0 + 18 + (int32_t)i * 30, 52, &AF_X, t, T_TRK(i), T_SURF);
    }
}

/* PIECE (planner.c): the SHAPE over the piece, sparse at the foot, full at the top (USER: its eight points, OCT- held
 * the one picked ringed); playing, the play head and the time left; FREE: the curve dim and "FREE" */
static void graph_piece(uint16_t c)
{
    int32_t x0 = PANEL_X0 + 8, w = PANEL_W - 16, top = 6, h = 40, i, py = 0;
    uint32_t at = 0, left = 0, on = (uint32_t)tessera_piece_get(&at, &left), set = tessera.pl_length != 0u;
    int lay = piece_layer();
    char b[24];
    cv_rect(x0, top + h, w, 1, T_RAISE);
    for (i = 0; i <= w; i += 2) {
        int32_t y = top + h - tessera_piece_shape((uint32_t)i * 65536u / (uint32_t)w) * h / 32767;
        if (i) cv_rect(x0 + i - 2, y < py ? y : py, 2, (y < py ? py - y : y - py) + 2, set ? T_MID : T_RAISE);
        py = y;
    }
    if (tessera.pl_shape == PL_USER)
        for (i = 0; i < 8; i++) {
            int32_t px = x0 + i * w / 7, y = top + h - (int32_t)tessera.pl_user[i] * h / 100;
            int hot = lay && i == (int32_t)(pl_pt & 7u);
            cv_ball(px, y, hot ? 6 : 4, hot ? c : T_TEXT);
        }
    if (on && song.playing) {
        int32_t px = x0 + (int32_t)(at * (uint32_t)w >> 16);
        cv_rect(px, top - 2, 2, h + 4, c);
    }
    if (!set) str_cpy(b, "FREE: NOTHING PLANNED", sizeof b);
    else if (song.playing && !on) str_cpy(b, "ENDED: PLAYING ON", sizeof b);
    else {
        piece_time(b, left);
        str_cpy(b + str_len(b), song.playing ? " LEFT" : " LONG", 6);
    }
    cv_text(x0, top + h + 6, &AF_X, b, set ? T_TEXT : T_DIM);
}

/* ENTRIES (entries.c): a row a track, its colour and number, its role (AUTO's guess, "(AUTO)" beside), and where it
 * is: IN, OUT, MUTE (by hand), or "-" not heard yet; its level as a bar (a FADE seen moving); about to change on the
 * next line: the row blinks. Off: the rows dim */
static void graph_entries(void)
{
    uint8_t role[TESSERA_TRACKS];
    uint32_t warn = 0, out = tessera_entries_get(&warn, role), on = tessera.et_amount != 0u, blink = (fm1_ms / 125u) & 1u;
    for (uint32_t k = 0; k < TESSERA_TRACKS; k++) {
        int32_t y = 4 + (int32_t)k * 20, bw = PANEL_W - 182, g = entry_gain[k];
        char n[4], b[24];
        const char *st = trk[k].p[P_MUTE] ? "MUTE" : (out >> k & 1u) ? "OUT" :
                         !(et.heard >> k & 1u) && song.playing ? "-" : "IN";
        uint16_t ink = !on || ((warn >> k & 1u) && blink) ? T_DIM : T_TEXT;
        fmt_int(n, (int32_t)k + 1);
        cv_rrect(PANEL_X0 + 6, y, 17, 17, 3, T_TRK(k), T_SURF);
        cv_text_c(PANEL_X0 + 15, y + 3, &AF_X, n, T_BG, T_TRK(k));
        str_cpy(b, ET_ROLE_NAME[role[k] % ET_ROLES], sizeof b);
        if (!tessera.et_role[k]) str_cpy(b + str_len(b), " (AUTO)", 8);
        if (tessera.et_order[k]) {
            str_cpy(b + str_len(b), " ", 2);
            str_cpy(b + str_len(b), ET_ORDER_NAME[tessera.et_order[k] % ET_ORDERS], 4);
        }
        cv_text(PANEL_X0 + 32, y + 3, &AF_X, b, ink);
        cv_text(PANEL_X0 + 136, y + 3, &AF_X, st, ink);
        cv_rect(PANEL_X0 + PANEL_W - 6 - bw, y + 7, bw, 3, T_RAISE);
        if (on && song.playing) cv_rect(PANEL_X0 + PANEL_W - 6 - bw, y + 7, bw * g / 32768, 3, T_TRK(k));
    }
}

/* MIDI OUT: a row a track, its colour, the channel its notes go out on (AUTO: the one ROUT or DRUM gives it now), and
 * when the menu's NOTES OUT keeps the steps in (KEYS) or sends nothing (OFF), so */
static void graph_midich(void)
{
    for (uint32_t k = 0; k < TESSERA_TRACKS; k++) {
        int32_t y = 4 + (int32_t)k * 20;
        uint32_t ch = midi_out_channel(&trk[k]);
        char n[4], b[40];                               /* ("CHANNEL 16  (ROUT)  -24 ST  SOUND OFF") */
        fmt_int(n, (int32_t)k + 1);
        cv_rrect(PANEL_X0 + 6, y, 17, 17, 3, T_TRK(k), T_SURF);
        cv_text_c(PANEL_X0 + 15, y + 3, &AF_X, n, T_BG, T_TRK(k));
        if (ch == MIDI_OUT_NONE)
            str_cpy(b, "OFF", sizeof b);
        else {
            str_cpy(b, LOOK("CHANNEL ", "CH "), sizeof b);
            fmt_int(n, (int32_t)ch + 1);
            str_cpy(b + str_len(b), n, 4);
            if (!tessera.midi_ch[k]) str_cpy(b + str_len(b), drum_track(&trk[k]) && settings_drumch ? "  (DRUM)" : "  (ROUT)", 10);
            if (k < TESSERA_TRACKS && tessera.midi_tr[k]) {   /* (TRANSPOSE) */
                str_cpy(b + str_len(b), "  ", 3);
                midi_tr_text(b + str_len(b), tessera.midi_tr[k]);
                str_cpy(b + str_len(b), " ST", 4);
            }
        }
        if (tessera.sound_off[k])                       /* (SOUND OFF: no voices, MIDI and the mods only) */
            str_cpy(b + str_len(b), ch == MIDI_OUT_NONE ? "  MODS ONLY" : "  SOUND OFF", 12);
        cv_text(PANEL_X0 + 32, y + 3, &AF_X, b, ch == MIDI_OUT_NONE ? T_DIM : T_TEXT);
    }
    if (settings_midi_out != MIDI_OUT_ALL)
        cv_text(PANEL_X0 + 6, 86, &AF_X, settings_midi_out == MIDI_OUT_OFF ? LOOK("MENU NOTES OUT: OFF, NOTHING SENT", "NOTES OUT: OFF")
                                                                           : LOOK("MENU NOTES OUT: KEYS ONLY", "NOTES OUT: KEYS"), T_DIM);
}

static void graph_steps(const track_t *t, uint16_t c)
{
    uint32_t tr = trk_index(t);
    if (tr < TESSERA_TRACKS && tessera.mode[tr] != TESS_ENG_OFF && cur_page()->fam == FAM_GEN) {   /* (PATTERN: the steps) */
        graph_tessera_viz(tr, 0);
        return;
    }
    uint32_t i, len = (uint32_t)t->p[P_SLEN];
    for (i = 0; i < NSTEP; i++) {
        int32_t x = bar_x(i), y = 4 + (int32_t)(i / 16u) * 24;
        const step_t *st = &seq_steps(t)[i];
        if (i >= len)
            continue;
        if (step_on(st))
            cv_rrect(x, y, 9, 14, 2, (st->flags & SF_ACCENT) ? T_ACCENT : c, T_SURF);
        else if (st->time == ST_TIE)
            cv_rrect(x, y + 8, 9, 6, 1, T_MID, T_SURF);
        else
            cv_rrect(x, y + 11, 9, 3, 1, T_RAISE, T_SURF);
        if (i == ui.cursor)
            cv_rect(x, y + 16, 9, 2, T_ACCENT);
        else if (song.playing && i == t->seq_idx)
            cv_rect(x, y + 16, 9, 2, T_TEXT);
    }
}

/* STEP page (a melodic track): a piano roll of the cursor's 16-step page. PR_ROWS semitone rows of PR_RH px,
 * the highest on top; on the left a keyboard strip (a C key named on it, 9 px) (white keys RAISE, black keys a
 * shorter DIM; a key held on the track: its row ACCENT). Rows out of the track's scale (SCL ROOT / SCALE; CHR: the
 * black keys) are darker (QUIET), a C row closes with a RAISE line; step lines GRID, every 4th RAISE. A note is a bar in
 * its column (an accent: TEXT, the row's full height; the cursor step's notes: ACCENT), chords stacked, lane hits as
 * their notes; a TIE carries the bars of the note before through its column; a REST is empty; a slide is a TEXT
 * diagonal from the end of its bar into the next note. Notes outside the view: a 1 px mark on the edge. The cursor:
 * a TEXT column frame; the playhead: a 1 px ACCENT line. The view (proll.lo, the bottom row) fits the notes of the
 * page, else centres on the cursor's note, and follows in steps (a third of the way per frame); graph_signature()
 * holds it, so a page that does not change is not drawn again. */
#define PR_TOP 22                                   /* the panel's top on the screen (ui_pages.c: NOTES) */
#define PR_H 174                                    /* .. its rows */
#define PR_ROWS 14                                  /* semitones shown (1.17 octaves) */
#define PR_RH 12                                    /* px per row */
#define PR_Y0 6                                     /* the top row (panel y) */
#define PR_X0 22                                    /* the first step column */
#define PR_CW 13                                    /* px per step */
#define PR_KX 8                                     /* the keyboard strip, 12 px (black keys 7; a C key named on it) */
static struct {
    uint8_t lo, trk, init, moving;                    /* lo: the note of the bottom row; moving: on its way */
    uint32_t frame;
    int32_t play;                                     /* the playhead's column drawn (notes_play_x) */
} proll;
static const uint8_t KEY_BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};

static uint32_t pr_src(const track_t *t, uint32_t si, uint32_t len)   /* the step whose notes sound at si (NSTEP: none) */
{
    uint32_t k;
    for (k = 0; k < len && seq_steps(t)[si].time == ST_TIE; k++)
        si = (si + len - 1u) % len;
    return step_on(&seq_steps(t)[si]) ? si : NSTEP;
}
/* the rows lit by keys held on the selected track (bit r: row r from the top) */
static uint32_t pr_held(void)
{
    uint32_t k, i, m = 0;
    for (k = 0; k < 27u; k++)
        if (kb_chn[k] && kb_trk[k] == song.sel)
            for (i = 0; i < kb_chn[k]; i++) {
                int32_t r = (int32_t)proll.lo + PR_ROWS - 1 - kb_chord[k][i];
                if (r >= 0 && r < PR_ROWS)
                    m |= 1u << r;
            }
    return m;
}
static int32_t pr_row_y(int32_t n) { return PR_Y0 + ((int32_t)proll.lo + PR_ROWS - 1 - n) * PR_RH; }
/* NOTES draws original sample times on a timeline. Swing changes the grid
 * spacing; finishing a take with QNT updates its stored/displayed onset. */
static void notes_window(const track_t *t, uint32_t period, uint32_t *a, uint32_t *b)
{
    uint32_t base = notes_base(), end = base + notes_span();
    if (end > (uint32_t)t->p[P_SLEN]) end = (uint32_t)t->p[P_SLEN];
    *a = recording_prefix(t, period, base);
    *b = recording_prefix(t, period, end);
}
static int32_t notes_x(uint32_t at, uint32_t a, uint32_t b)
{
    /* Callers clip to the visible interval before converting to pixels. */
    return PR_X0 + (int32_t)((uint64_t)(at - a) * (16 * PR_CW) / (b - a));
}
/* the playhead's column, -1: stopped or out of the view. The step and the samples into it read as one pair (the audio
 * may step on between the two reads: a step back for a frame) */
static int32_t notes_play_x(const track_t *t)
{
    const volatile track_t *v = t;
    uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]), a, b, idx = 0, pos = 0, k, at;
    if (!song.playing)
        return -1;
    for (k = 0; k < 4u; k++) {
        idx = v->seq_idx;
        pos = v->seq_pos;
        if (idx == v->seq_idx)
            break;
    }
    if (pos >= 0x7FFFFFFFu)
        return -1;
    notes_window(t, period, &a, &b);
    at = recording_prefix(t, period, idx) + pos;
    return at >= a && at < b ? notes_x(at, a, b) : -1;
}
static void notes_follow(const track_t *t)
{
    uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]), a, b, chosen = notes_selected(t);
    notes_window(t, period, &a, &b);
    int32_t lo = 127, hi = -1;
    for (uint32_t i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i]) {
        if (!recording_active(t, i)) continue;
        uint32_t at = recording_raw_on(t, &recording[i], period);
        if (at < a || at >= b) continue;
        int32_t note = recording[i].note;
        if (note < lo) lo = note;
        if (note > hi) hi = note;
    }
    for (uint32_t si = 0; si < step_pattern_len(t); si++) {
        uint32_t source = pr_src(t, si, step_pattern_len(t));
        if (source == NSTEP || (seq_steps(t)[source].flags & SF_RECORDED)) continue;
        uint32_t at = recording_prefix(t, period, si);
        if (at < a || at >= b) continue;
        for (uint32_t j = 0; j < seq_steps(t)[source].n; j++) {
            int32_t note = seq_steps(t)[source].note[j];
            if (note < lo) lo = note;
            if (note > hi) hi = note;
        }
    }
    int32_t center = hi < 0 ? last_note : (lo + hi + 1) / 2;
    if (hi - lo >= PR_ROWS) {
        uint32_t at = notes_manual_start(t);
        if (chosen < RECORD_MAX) center = recording[chosen].note;
        else if (at < NSTEP && t->step[at].n) center = t->step[at].note[notes_manual_slot(&t->step[at])];
    }
    int32_t target = clamp(center - PR_ROWS / 2, 0, 128 - PR_ROWS);
    if (proll.frame == ui.frame && proll.init && !ui.force) return;
    int snap = ui.force || !proll.init || proll.trk != song.sel || ui.frame != proll.frame + 1u;
    int32_t d = target - proll.lo;
    proll.lo = (uint8_t)(snap ? target : proll.lo + (d / 3 ? d / 3 : d > 0 ? 1 : d < 0 ? -1 : 0));
    proll.moving = proll.lo != target; proll.trk = song.sel; proll.frame = ui.frame; proll.init = 1;
}
static void notes_bar(const track_t *t, uint32_t i, uint32_t period, uint32_t a, uint32_t b, uint16_t c, int selected)
{
    recorded_note_t snapshot = recording_snapshot(i);
    const recorded_note_t *r = &snapshot;
    uint32_t loop = recording_loop(t, period), at = recording_raw_on(t, r, period);
    uint64_t gate = (uint64_t)r->duration * (1u << REC_EXP(*r)) * period / RECORD_UNIT;
    if (!gate) gate = 1;
    if (gate > loop) gate = loop;
    int32_t y = pr_row_y(r->note), bottom = PR_Y0 + PR_ROWS * PR_RH;
    for (int32_t wrap = -1; wrap <= 0; wrap++) {
        int64_t start = (int64_t)at + (int64_t)wrap * loop, end = start + gate;
        if (end <= a || start >= b) continue;
        int32_t x = notes_x(start < a ? a : start, a, b), xe = notes_x(end > b ? b : end, a, b);
        if (xe < x + 2) xe = x + 2;
        if (xe > PR_X0 + 16 * PR_CW) xe = PR_X0 + 16 * PR_CW;
        if (y < PR_Y0 || y >= bottom) {
            cv_rect(x, y < PR_Y0 ? PR_Y0 : bottom - 1, xe - x, 1, c);
        } else {
            cv_rect(x, y + 1, xe - x, PR_RH - 2, c);
            if (selected) cv_frame(x, y, xe - x, PR_RH, T_TEXT);
            /* An onset tick keeps two close hits visible when tails overlap. */
            if (start >= a) cv_rect(x, y, 1, PR_RH, selected ? T_TEXT : T_MID);
        }
    }
}
static void graph_recorded_notes(const track_t *t, uint16_t c)
{
    uint32_t period = seq_div_samples((uint32_t)t->p[P_SDIV]), a, b, chosen = notes_selected(t);
    notes_window(t, period, &a, &b);
    notes_follow(t);
    uint32_t held = pr_held();
    int32_t bottom = PR_Y0 + PR_ROWS * PR_RH;
    for (int32_t row = 0; row < PR_ROWS; row++) {
        int32_t note = (int32_t)proll.lo + PR_ROWS - 1 - row, y = PR_Y0 + row * PR_RH;
        if (!(micro_active(t) ? ((note - 60) & 1) == 0 : scale_mask(t) == 0xFFFu ? !KEY_BLACK[note % 12] : (scale_mask(t) >> ((note - t->p[P_ROOT] + 120) % 12)) & 1u)) cv_rect(PR_X0, y, 16 * PR_CW + 1, PR_RH, T_QUIET);   /* (out of the scale: darker) */
        cv_rect(PR_KX, y, !micro_active(t) && KEY_BLACK[note % 12] ? 7 : 12, PR_RH - 1, !micro_active(t) && KEY_BLACK[note % 12] ? T_DIM : T_RAISE);
        if ((held >> row) & 1u) cv_rect(PR_KX, y, 12, PR_RH - 1, T_ACCENT);
        if (micro_active(t) ? ((note - 60) % (int32_t)scale_note_period(t) == 0) : note % 12 == 0) {
            char name[8];
            if (micro_active(t)) str_cpy(name, "D1", sizeof name); else note_name(name, (uint32_t)note);
            cv_text_on(PR_KX, y, &AF_X, name, T_MID, T_RAISE);
        }
    }
    uint32_t base = notes_base(), end = base + notes_span();
    if (end > (uint32_t)t->p[P_SLEN]) end = (uint32_t)t->p[P_SLEN];
    for (uint32_t step = base; step <= end; step++) {
        int32_t x = notes_x(recording_prefix(t, period, step), a, b);
        cv_rect(x, PR_Y0, 1, bottom - PR_Y0, step % 4u ? T_GRID : T_RAISE);
    }
    if (proll.play >= 0) cv_rect(proll.play, PR_Y0, 1, bottom - PR_Y0, T_ACCENT);   /* (set by the caller: notes_play_x) */
    /* Manual notes use the same time axis and selection language. Ties
     * appear as a continuous note, including a tail wrapping into this view. */
    uint32_t selected_start = notes_manual_start(t);
    for (uint32_t si = base; si < end; si++) {
        uint32_t source = pr_src(t, si, step_pattern_len(t));
        if (source == NSTEP || (seq_steps(t)[source].flags & SF_RECORDED)) continue;
        const step_t *st = &seq_steps(t)[source];
        int32_t x = notes_x(recording_prefix(t, period, si), a, b);
        int32_t xe = notes_x(recording_prefix(t, period, si + 1u), a, b);
        for (uint32_t j = 0; j < st->n; j++) {
            int32_t y = pr_row_y(st->note[j]);
            int selected = (bulk.on&&bulk_has(source)) || (chosen >= RECORD_MAX && source == selected_start && (j == notes_manual_slot(st) || (st->n > 1u && ui.hot_t && (ui.hot_col == 2u || ui.hot_col == 3u))));
            /* (a note tied on: no gap at its column's end, one bar) */
            int32_t lead = source == si ? 2 : 0, cont = si + 1u < end && pr_src(t, si + 1u, step_pattern_len(t)) == source;
            if (y < PR_Y0 || y >= bottom) { cv_rect(x + 1, y < PR_Y0 ? PR_Y0 : bottom - 1, xe - x - 1, 1, c); continue; }
            cv_rect(x + lead, y + 1, xe - x - lead - (cont ? 0 : 1), PR_RH - 2, selected ? T_ACCENT : c);
            if (selected) cv_frame(x + (source == si ? 1 : 0), y, xe - x - (source == si ? 2 : 0), PR_RH, T_TEXT);
            if (st->climb && source == si) {           /* (Accumulate: a caret over a climbing note, under a falling one) */
                int32_t cy = step_climb(st) > 0 ? y - 1 : y + PR_RH, d = step_climb(st) > 0 ? 1 : -1;
                if (cy - 2 * d >= PR_Y0 && cy - 2 * d < bottom)
                    for (int32_t r = 0; r < 3; r++) cv_rect(x + lead + r, cy - r * d, 5 - 2 * r, 1, T_TEXT);
            }
            uint32_t next = (si + 1u) % step_pattern_len(t);
            const step_t *ns = &seq_steps(t)[next];
            if (!j && (st->flags & SF_SLIDE) && si + 1u < end && ns->time == ST_NOTE && ns->n) {
                int32_t ny = clamp(pr_row_y(ns->note[0]), PR_Y0, bottom - PR_RH);
                cv_line(xe - 2, y + 2, xe + 2, ny + 2, T_TEXT);
            }
        }
    }
    for (uint32_t si = base; si < end; si++) {          /* STEP EVOLVE: what a changed step plays now, dashed (its
                                                         * ghost note; the step stays as written) */
        step_t v;
        if (!tessera_step_now(trk_index(t), si, &v) || v.time != ST_NOTE) continue;
        int32_t x = notes_x(recording_prefix(t, period, si), a, b), xe = notes_x(recording_prefix(t, period, si + 1u), a, b);
        for (uint32_t j = 0; j < v.n && j < 4u; j++) {
            int32_t y = pr_row_y(v.note[j]);
            if (y >= PR_Y0 && y < bottom) cv_dashed(x + 2, y, xe - x - 3, PR_RH, 1, T_TEXT);
        }
    }
    for (uint32_t i = recording_head[recording_owner(t)]; i < RECORD_MAX; i = recording_next[i])
        if (i != chosen && recording_active(t, i)) notes_bar(t, i, period, a, b, bulk.on&&bulk_note_has(i)?T_ACCENT:c, bulk.on&&bulk_note_has(i));
    if (chosen < RECORD_MAX) notes_bar(t, chosen, period, a, b, T_ACCENT, 1);
    if (ui.cursor >= base && ui.cursor < end) {         /* the cursor's column, last: its right side is the next step's
                                                         * line, its left a tied note's bar (both drawn over it before) */
        int32_t x = notes_x(recording_prefix(t, period, ui.cursor), a, b), xe = notes_x(recording_prefix(t, period, ui.cursor + 1u), a, b);
        cv_frame(x, PR_Y0 - 2, xe - x + 1, bottom - PR_Y0 + 4, T_TEXT);
    }
}

/* SEQ > STEP on a DRUM track: the grid, 8 lanes x the 16 steps of the page shown. Lanes by their two-letter
 * names (BD SD CP CH OH TM RS CB; CG CL CY on the other kits). A hit is a rounded square (accented: the
 * accent), an empty step a dot (brighter on the beats and on the selected lane); the selected lane is
 * underlaid RAISE, the cursor framed in TEXT; a TEXT bar over the step playing */
static void graph_grid(const track_t *t, uint16_t c)
{
    uint32_t l, i, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u;
    int32_t y0 = 6;
    for (l = 0; l < NLANE; l++) {
        int32_t y = y0 + 4 + (int32_t)l * 14;
        int sel = l == ui.lane;
        uint16_t row = sel ? T_RAISE : T_SURF;
        if (sel)
            cv_rrect(6, y, 226, 14, 3, T_RAISE, T_SURF);
        cv_text_on(10, y - 1, &AF_S, drum_lane_abbr(t, l), sel ? T_ACCENT : T_MID, row);   /* ink rows 2 .. 11, as the hits */
        for (i = 0; i < 16u && base + i < len; i++) {
            const step_t *st = &seq_steps(t)[base + i];
            uint32_t b = 1u << l;
            int32_t x = 44 + (int32_t)i * 12;
            if (step_lanes(st) & b)
                cv_rrect(x, y + 2, 10, 10, 2, (step_accents(st) & b) ? T_ACCENT : c, row);
            else
                cv_rect(x + 4, y + 6, 2, 2, i % 4u == 0u || sel ? T_MID : T_DIM);
            if (sel && base + i == ui.cursor)          /* the cursor: a 1 px frame */
                cv_frame(x - 1, y + 1, 12, 12, T_TEXT);
        }
    }
    if (song.playing && t->seq_idx < len && t->seq_idx / 16u == ui.bank)
        cv_rect(44 + (int32_t)(t->seq_idx % 16u) * 12, y0 - 1, 10, 3, T_TEXT);
}
/* SCL: the 12 keys as rounded bars (black keys high, white keys low): in the scale THEME, the root the
 * accent, out of the scale RAISE */
static void graph_scale(const track_t *t, uint16_t c)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    const micro_scale_t *s = micro_scale(t);
    if (s) {
        char label[24];
        fmt_int(label, s->count);
        str_cpy(label + str_len(label), " DEGREES / PERIOD", 20);
        cv_text_c(120, 8, &AF_S, label, T_MID, T_SURF);
        cv_rect(12, 91, 216, 1, T_RAISE);
        for (uint32_t d = 0; d <= s->count; d++) {
            int32_t x = 12 + s->pitch[d] * 216 / s->pitch[s->count];
            cv_rect(x, d ? 48 : 36, 2, d ? 42 : 54, d ? c : T_ACCENT);
        }
        return;
    }
    uint32_t i, mask = scale_mask(t);
    for (i = 0; i < 12u; i++) {
        uint32_t deg = (i + 12u - (uint32_t)t->p[P_ROOT]) % 12u;
        int32_t x = 13 + (int32_t)i * 18;
        uint16_t col = (mask >> deg) & 1u ? (deg == 0u ? T_ACCENT : c) : T_RAISE;
        cv_rrect(x + 3, BLACK[i] ? 6 : 38, 10, 52, 3, col, T_SURF);
    }
}
/* CHORD (SCL 2): the chord's name ("Cm7": the last one the track played; before any, the one on its ROOT from
 * C4) over the keys from the C below its lowest note (two octaves, three for a wide one): its notes THEME, its
 * root's ACCENT, the others RAISE. OFF or a kit: what to do instead */
static void panel_note(const char *a, const char *b, const char *c);
static void graph_chord(const track_t *t, uint16_t c)
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    uint8_t nn[CHORD_MAX];
    uint32_t n, i, j, k = trk_index(t), lo, cnt, w;
    int32_t r;
    uint16_t mask;
    char b[12];
    const char *cap = "LAST";
    if (!t->p[P_CHRD]) {
        panel_note("CHORD KEYS OFF", LOOK("[K1] DIA3: IN-KEY CHORDS", "[K1] DIA3: IN KEY"), 0);   /* (the title says what they are) */
        return;
    }
    if (chord_kit(t)) {
        panel_note("NO CHORDS ON KITS", 0, 0);
        return;
    }
    if (micro_active(t)) {
        if (chord_last[k].n) {
            n = chord_last[k].n;
            for (i = 0; i < n; i++) nn[i] = chord_last[k].note[i];
        } else n = chord_make(t, 60u, nn, &r, &mask);
        cv_text_c(120, 10, &AF_S, "SCALE DEGREES", T_MID, T_SURF);
        for (i = 0; i < n; i++) {
            note_name(b, nn[i]);
            cv_text_c(30 + (int32_t)i * 60, 55, &AF_S, b, i ? c : T_ACCENT, T_SURF);
        }
        return;
    }
    if (chord_last[k].n) {
        r = chord_last[k].root;
        mask = chord_last[k].mask;
        n = chord_last[k].n;
        for (i = 0; i < n; i++)
            nn[i] = chord_last[k].note[i];
    } else {
        n = chord_make(t, (uint32_t)(60 + t->p[P_ROOT]), nn, &r, &mask);
        cap = "ON ROOT";
    }
    if (trk_vmode(t) != V_POLY)
        cap = "ROOT ONLY";                              /* MONO / LEGATO / UNISON */
    chord_name(b, (uint32_t)r, mask);
    TEXT_CASE(1);
    cv_text_on(14, 8, &AF_M, b, T_TEXT, T_SURF);
    TEXT_CASE(0);
    cv_text_r(226, 12, &AF_S, cap, T_MID, T_SURF);
    lo = nn[0] - nn[0] % 12u;
    cnt = nn[n - 1u] - lo < 24u ? 24u : 36u;
    w = 216u / cnt;
    for (i = 0; i < cnt; i++) {
        uint32_t note = lo + i, on = 0;
        int32_t x = 12 + (int32_t)(i * w);
        for (j = 0; j < n; j++)
            on |= nn[j] == note;
        cv_rrect(x, BLACK[note % 12u] ? 36 : 62, (int32_t)w - 2, 48, w > 6u ? 3 : 2,
                 !on ? T_RAISE : note % 12u == (uint32_t)r % 12u ? T_ACCENT : c, T_SURF);
    }
}


static uint32_t steps_hash(const track_t *t)
{
    uint32_t h = 2166136261u, i;
    for (i = 0; i < NSTEP; i++) {
        const step_t *st = &seq_steps(t)[i];
        h = (h ^ (st->note[0] + st->n * 128u + st->time * 1024u + st->flags * 4096u + st->note[1] * 65536u)) *
            16777619u;
        h = (h ^ (st->hit | (uint32_t)st->acc << 8 | (uint32_t)st->note[2] << 16 | (uint32_t)st->note[3] << 24)) * 16777619u;
    }
    return h;
}

static uint32_t str_hash(uint32_t h, const char *s)
{
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return h;
}

#if MELODEE_SLICE
/* SLICES (ui_slice.c): the waveform from the marker before the selected one to the one after it (the selected
 * slice tinted, its marker the accent, outside the slices DIM), under it the whole material with every marker and
 * the view; then the selected slice's length and the source */
static void graph_slices(void)
{
    uint32_t a, b, len, n = slice_count(), j = slice_sel(), i, src, div, ma, mb;
    char t[20], u[12];
    if (!slice_src(&src, &div) || !n) {
        panel_note("NO SAMPLE", "SRC: BREAK OR USR1-3", 0);
        return;
    }
    slice_view(&a, &b, &len);
    slice_env(a, b);
    ma = slice_mark(0);
    mb = slice_mark(n);
#define SPX(p) (12 + (int32_t)((uint32_t)((p) - a) * SP_COLS / (b - a)))   /* p in [a, b] */
    if (j < n) {                                     /* the selected slice */
        uint32_t s0 = slice_mark(j), s1 = slice_mark(j + 1u);
        int32_t x0 = SPX(s0 > a ? s0 : a), x1 = SPX(s1 < b ? s1 : b);
        if (x1 > x0)
            cv_rect(x0, 6, x1 - x0, 80, T_TINT);
    }
    for (i = 0; i < SP_COLS; i++) {
        uint32_t p = a + (uint32_t)((uint32_t)i * (b - a) / SP_COLS);
        cv_line(12 + (int32_t)i, 46 - sp.hi[i] * 38 / 64, 12 + (int32_t)i, 46 - sp.lo[i] * 38 / 64,
                p >= ma && p < mb ? T_THEME : T_DIM);
    }
    for (i = 0; i <= n; i++) {                       /* the markers in the view (the selected one last: on top) */
        uint32_t p = slice_mark(i);
        if (i != j && p >= a && p <= b)
            cv_rect(SPX(p), 4, 1, 84, T_MID);
    }
    {
        uint32_t p = slice_mark(j);
        if (p >= a && p <= b)
            cv_rect(SPX(p) > 226 ? 226 : SPX(p), 2, 2, 88, T_ACCENT);
    }
#undef SPX
    cv_rrect(12, 96, (int32_t)SP_COLS, 3, 1, T_RAISE, T_SURF);   /* the whole: every marker, the view */
    for (i = 0; i <= n; i++)
        cv_rect(12 + (int32_t)((uint32_t)slice_mark(i) * (SP_COLS - 1u) / len), 94, 1, 7, i == j ? T_ACCENT : T_MID);
    {
        int32_t x0 = 12 + (int32_t)((uint32_t)a * SP_COLS / len), x1 = 12 + (int32_t)((uint32_t)b * SP_COLS / len);
        cv_rect(x0, 103, x1 - x0 < 2 ? 2 : x1 - x0, 2, T_THEME);
    }
    str_cpy(t, "LEN ", sizeof t);
    slice_time(u, j < n ? slice_mark(j + 1u) - slice_mark(j) : len - mb);
    str_cpy(t + 4, u, sizeof t - 4);
    str_cpy(t + str_len(t), " S", sizeof t - str_len(t));
    cv_text(12, 106, &AF_S, t, T_MID);
    cv_text_r(228, 106, &AF_S, src ? N_SLC_SRC[src] : "BREAK", src ? T_THEME : T_DIM, T_SURF);
}
#endif

/* WHEEL: the nine drawbars as rounded bars over RAISE slots (the bars of the knob just turned: the accent),
 * their footages under them */
#if MELODEE_LEGACY_EXTRAS
static void graph_wheel(const track_t *t, uint16_t c)
{
    uint32_t k;
    static const char *const names[9] = {"16", "5.3", "8", "4", "2.7", "2", "1.6", "1.3", "1"};
    for (k = 0; k < 9u; k++) {
        int32_t x = 11 + (int32_t)k * 25, level = drw_level(t->p, k);
        if (t->p[P_E4] && k == 8u) level = 0; /* DSP's percussion cancels the 1-foot bar. */
        int hot = ui.hot_t && cur_page()->id[0] == P_E0 &&
                  (ui.hot_col == 0u || ui.hot_col == (k < 2u ? 1u : k < 4u ? 2u : 3u));
        cv_rrect(x + 7, 2, 4, 73, 2, T_RAISE, T_SURF);
        if (level) cv_rrect(x + 3, 75 - level * 8, 12, level * 8, 3, hot ? T_ACCENT : c, T_SURF);
        else cv_rrect(x + 3, 73, 12, 2, 1, hot ? T_ACCENT : T_DIM, T_SURF);
        cv_text_c(x + 9, 82, &AF_S, names[k], T_MID, T_SURF);
    }
}
#endif
/* The FM charts' parts: an operator box 21 x 17 (rows 23 px apart, columns 24), junction dots, Manhattan routes */
#define FM_BH 17
static void fm_dot(int32_t x, int32_t y, uint16_t c) { cv_rect(x - 1, y - 1, 3, 3, c); }
/* a Manhattan route, 1 px: down from (x0, y0) to the jog row jy, across to x1, down to y1 */
static void fm_route(int32_t x0, int32_t y0, int32_t x1, int32_t jy, int32_t y1, uint16_t c)
{
    cv_rect(x0, y0, 1, jy - y0, c);
    cv_rect(x0 < x1 ? x0 : x1, jy, (x0 < x1 ? x1 - x0 : x0 - x1) + 1, 1, c);
    cv_rect(x1, jy, 1, y1 - jy, c);
}
/* a feedback loop on the operator box at (x, y): out of its right side, up, back in on top with an arrow */
static void fm_loop(int32_t x, int32_t y, uint16_t c)
{
    cv_rect(x + 11, y + 5, 5, 1, c);
    cv_rect(x + 15, y - 4, 1, 9, c);
    cv_rect(x, y - 4, 15, 1, c);
    cv_rect(x, y - 4, 1, 4, c);
    cv_line(x - 2, y - 3, x - 1, y - 2, c); cv_line(x + 2, y - 3, x + 1, y - 2, c);
}
/* A return from a lower operator, outside the right edge of the whole stack. */
static void fm_stack_loop(int32_t x, int32_t from_y, int32_t to_y, uint16_t c)
{
    cv_rect(x + 11, from_y + 5, 5, 1, c);
    cv_rect(x + 15, to_y - 4, 1, from_y + 10 - to_y, c);
    cv_rect(x, to_y - 4, 15, 1, c);
    cv_rect(x, to_y - 4, 1, 4, c);
    cv_line(x - 2, to_y - 3, x - 1, to_y - 2, c); cv_line(x + 2, to_y - 3, x + 1, to_y - 2, c);
}
/* the output bus under the carriers (the leftmost at cl, the rightmost at cr) at y bus, an arrow out on the right */
static void fm_bus(int32_t cl, int32_t cr, int32_t bus)
{
    cv_rect(cl, bus, cr + 24 - cl, 1, T_MID);
    cv_line(cr + 20, bus - 3, cr + 23, bus, T_MID); cv_line(cr + 20, bus + 3, cr + 23, bus, T_MID);
}

#ifndef FM6_CHART_HOOK
#define FM6_CHART_HOOK(kind, a, b) ((void)0)   /* ui_render.c (host tests): the chart's parts one by one (its lint) */
#endif
enum { FMH_BOX, FMH_ROUTE, FMH_CAR, FMH_BUS, FMH_FB, FMH_LABEL, FMH_END };
/* FM6's 32 algorithms as charts. FM6_CELL: per operator 1..6 its cell, the column in 24 px steps (bits 0..2) and
 * the row above the output bus (bits 4..5; row 0 = the carriers). The routes, the carriers and the feedback
 * operator are fm6_core.c's FM6_ALG itself (fm6_routes, fm6_car_ops, fm6_fb_op). ui_test.c checks the cells
 * against them (a modulator one row above what it modulates, the carriers on the bottom row and only they, one
 * operator per cell) and the routes against the 32 algorithms written out; ui_render.c lints every chart as drawn
 * (no route through a box or touching another route, no two boxes overlapping, all inside the panel). The cells:
 * a search for the fewest and shortest bends, the operators numbered left to right. */
static const uint8_t FM6_CELL[32][6] = {
    {0x00, 0x10, 0x01, 0x11, 0x21, 0x31}, {0x00, 0x10, 0x02, 0x12, 0x22, 0x32}, {0x00, 0x10, 0x20, 0x01, 0x11, 0x21},
    {0x00, 0x10, 0x20, 0x01, 0x11, 0x21}, {0x00, 0x10, 0x01, 0x11, 0x02, 0x12}, {0x00, 0x10, 0x01, 0x11, 0x02, 0x12},
    {0x00, 0x10, 0x01, 0x11, 0x12, 0x22}, {0x00, 0x10, 0x01, 0x12, 0x11, 0x21}, {0x00, 0x10, 0x02, 0x12, 0x13, 0x23},
    {0x00, 0x10, 0x20, 0x01, 0x11, 0x12}, {0x00, 0x10, 0x20, 0x01, 0x11, 0x12}, {0x00, 0x10, 0x03, 0x12, 0x13, 0x14},
    {0x00, 0x10, 0x02, 0x11, 0x12, 0x13}, {0x00, 0x10, 0x01, 0x11, 0x20, 0x21}, {0x00, 0x10, 0x02, 0x12, 0x21, 0x22},
    {0x01, 0x10, 0x11, 0x21, 0x12, 0x22}, {0x01, 0x12, 0x10, 0x20, 0x11, 0x21}, {0x01, 0x10, 0x12, 0x11, 0x21, 0x31},
    {0x00, 0x10, 0x20, 0x01, 0x02, 0x11}, {0x00, 0x01, 0x10, 0x02, 0x12, 0x13}, {0x00, 0x01, 0x10, 0x02, 0x03, 0x12},
    {0x00, 0x10, 0x01, 0x02, 0x03, 0x12}, {0x00, 0x01, 0x11, 0x02, 0x03, 0x12}, {0x00, 0x01, 0x02, 0x03, 0x04, 0x13},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x13}, {0x00, 0x01, 0x11, 0x02, 0x12, 0x13}, {0x00, 0x01, 0x11, 0x03, 0x13, 0x14},
    {0x00, 0x10, 0x01, 0x11, 0x21, 0x02}, {0x00, 0x01, 0x02, 0x12, 0x03, 0x13}, {0x00, 0x01, 0x02, 0x12, 0x22, 0x03},
    {0x00, 0x01, 0x02, 0x03, 0x04, 0x14}, {0x00, 0x01, 0x02, 0x03, 0x04, 0x05}};
/* algorithm a's routes: m[i] bit j: operator j + 1 modulates operator i + 1. FM6_ALG runs the operators sixth
 * first, each reading a bus (or none) and writing one (or adding to it): who wrote a bus modulates its reader */
static void fm6_routes(uint32_t a, uint8_t *m)
{
    const uint8_t *f = FM6_ALG[a & 31u];
    uint8_t bus[4] = {0, 0, 0, 0};
    uint32_t k;
    for (k = 0; k < 6u; k++) {
        uint32_t op = 5u - k, in = (f[k] >> 4) & 3u, o = f[k] & 3u;
        m[op] = in ? bus[in] : 0u;
        bus[o] = (uint8_t)(((f[k] & FM6_OADD) ? bus[o] : 0u) | 1u << op);
    }
}
/* the operator with feedback in algorithm a (0..5: operator 1..6) */
static uint32_t fm6_fb_op(uint32_t a)
{
    uint32_t k;
    for (k = 0; k < 5u && (FM6_ALG[a & 31u][5u - k] & 0xC0u) != 0xC0u; k++)
        ;
    return k;
}
/* MARK I returns OP4 / OP5 in algorithms 4 / 6; MODERN and OPL return OP6 itself. */
static uint32_t fm6_fb_source(uint32_t a, uint32_t eng)
{
    uint32_t k, src = fm6_fb_op(a);
    if (eng == FM6_MARK1)
        for (k = 0; k < 6u; k++)
            if (FM6_ALG[a & 31u][k] & FM6_FBOUT)
                src = 5u - k;
    return src;
}
/* the carriers of algorithm a: bit k operator k + 1 (fm6_carriers counts the sixth first) */
static uint32_t fm6_car_ops(uint32_t a)
{
    uint32_t c = fm6_carriers(a), r = 0, k;
    for (k = 0; k < 6u; k++)
        r |= (c >> (5u - k) & 1u) << k;
    return r;
}
/* the algorithm FM6 plays on track t (0..31): ALG, or the patch's at PAT */
static uint32_t fm6_alg_of(const track_t *t)
{
    return t->p[P_E0] >= 1 && t->p[P_E0] <= 32 ? (uint32_t)t->p[P_E0] - 1u : fm6_patch[(t - trk) % NTRK][FP_ALG] & 31u;
}
/* FM6's EDIT pages: the algorithm, drawn as graph_fm draws DIGITAL's, "ALG 05" top left. Carriers THEME with INK
 * numerals, modulators RAISE with THEME ones; an operator at output level 0: a DIM numeral (a carrier on RAISE).
 * Routes THEME, the feedback loop MID (DIM at feedback 0), the output bus MID. The knob just turned in ACCENT:
 * ALG and PTCH the label, FB the loop, MLVL the routes, MRAT MEG VMOD the modulators, DTUN AEG the carriers. */
static void graph_fm6(const track_t *t, uint16_t c)
{
    uint32_t alg = fm6_alg_of(t), k, j, car = fm6_car_ops(alg), top = 0, hi = 0, fbop = fm6_fb_op(alg), hotset = 0;
    uint32_t fbsrc = fm6_fb_source(alg, fm6_fn[(t - trk) % NTRK][FN_ENGINE]);
    uint32_t hot = ui.hot_t ? (uint32_t)cur_page()->id[ui.hot_col & 3u] : 0u;
    const uint8_t *pt = fm6_patch[(t - trk) % NTRK];
    int32_t x[6], y[6], bus, cl = 240, cr = 0, fb = clamp(pt[FP_FB] + t->p[P_E1], 0, 7);
    uint8_t m[6], fan[6] = {0, 0, 0, 0, 0, 0};
    uint16_t rc = hot == P_E2 ? T_ACCENT : c;
    char b[7] = {'A', 'L', 'G', ' ', (char)('0' + (alg + 1u) / 10u), (char)('0' + (alg + 1u) % 10u), 0};
    if (cur_page()->scope == SC_FMOP)                /* FM6's operator pages: the operator they show */
        hotset = 1u << (fm6_opsel % 6u), hot = 0;
    else if (cur_page()->scope == SC_FM6)
        hot = 0;                                     /* (their columns are no macros) */
    else if (hot == P_E3 || hot == P_E4 || hot == P_E5)
        hotset = 63u & ~car;
    else if (hot == P_E6 || hot == P_E7)
        hotset = car;
    fm6_routes(alg, m);
    for (k = 0; k < 6u; k++) {
        uint32_t col = FM6_CELL[alg][k] & 7u, row = FM6_CELL[alg][k] >> 4;
        hi = col > hi ? col : hi;
        top = row > top ? row : top;
        for (j = 0; j < 6u; j++)
            fan[j] += (uint8_t)(m[k] >> j & 1u);
    }
    bus = 50 + (27 + 23 * (int32_t)top) / 2;         /* the chart centred on the 100 px scale */
    for (k = 0; k < 6u; k++) {
        x[k] = 120 + (int32_t)(FM6_CELL[alg][k] & 7u) * 24 - (int32_t)hi * 12;
        y[k] = bus - 6 - FM_BH - 23 * (int32_t)(FM6_CELL[alg][k] >> 4);
        if (car >> k & 1u) { cl = x[k] < cl ? x[k] : cl; cr = x[k] > cr ? x[k] : cr; }
    }
    for (k = 0; k < 6u; k++) {                       /* into k: its sources down to its jog row, across, down */
        for (j = 0; j < 6u; j++)
            if (m[k] >> j & 1u) {
                FM6_CHART_HOOK(FMH_ROUTE, j, k);
                fm_route(x[j], y[j] + FM_BH, x[k], y[k] - 3, y[k], rc);
                if (fan[j] > 1u) fm_dot(x[j], y[k] - 3, rc);          /* one operator modulating several */
                if (m[k] & (m[k] - 1u)) fm_dot(x[k], y[k] - 3, rc);   /* several modulating one */
            }
        if (car >> k & 1u) {
            FM6_CHART_HOOK(FMH_CAR, k, 0);
            cv_rect(x[k], y[k] + FM_BH, 1, bus - y[k] - FM_BH, T_MID);
            if (x[k] != cl) fm_dot(x[k], bus, T_MID);
        }
    }
    FM6_CHART_HOOK(FMH_BUS, 0, 0);
    fm_bus(cl, cr, bus);
    FM6_CHART_HOOK(FMH_FB, fbop, fbsrc);
    if (fbsrc != fbop)
        fm_stack_loop(x[fbop], y[fbsrc], y[fbop], hot == P_E1 ? T_ACCENT : fb ? T_MID : T_DIM);
    else
        fm_loop(x[fbop], y[fbop], hot == P_E1 ? T_ACCENT : fb ? T_MID : T_DIM);
    for (k = 0; k < 6u; k++) {
        uint32_t on = pt[(5u - k) * FP_OP + FP_OL] != 0, fill_c = (car >> k & 1u) && on;
        uint16_t f = hotset >> k & 1u ? T_ACCENT : c, fill = fill_c ? f : T_RAISE;
        char n[2] = {(char)('1' + k), 0};
        FM6_CHART_HOOK(FMH_BOX, k, 0);
        cv_rrect(x[k] - 10, y[k], 21, FM_BH, 3, fill, T_SURF);
        cv_text_c(x[k] + 1, y[k] + 1, &AF_S, n, fill_c ? T_INK : on ? f : T_DIM, fill);
    }
    FM6_CHART_HOOK(FMH_LABEL, 0, 0);
    cv_text(10, 4 - GOY, &AF_S, b, hot == P_E0 || hot == P_E7 ? T_ACCENT : T_MID);
    FM6_CHART_HOOK(FMH_END, alg, 0);
}

/* Save-bank validity is expensive (CRC/import). Refresh it once per redraw or
 * twice per second, rather than parsing four projects on every UI frame. */
static char graph_pname[4][13];                       /* .. and the slots' names ("" none) */
static uint32_t graph_pname_sig;
static int graph_project_used(uint32_t slot)
{
    static uint32_t ms, frame;
    static uint8_t mask, ready;
    if (!ready || fm1_ms - ms >= 500u || (ui.force && frame != ui.frame)) {
        uint32_t i; mask = 0;
        for (i = 0; i < 4u; i++) mask |= (uint8_t)((project_name(i, graph_pname[i]) != 0) << i);
        graph_pname_sig = fnv(2166136261u, graph_pname, sizeof graph_pname);
        ready = 1; ms = fm1_ms; frame = ui.frame;
    }
    return (mask >> (slot & 3u)) & 1u;
}
static const char *graph_project_name(uint32_t slot)  /* (after graph_project_used) */
{
    return graph_pname[slot & 3u];
}

/* play 0: without the playhead of NOTES and the drum grid (ui_pages.c sends it alone) */
static uint32_t graph_sig(int play)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    uint32_t h = 2166136261u, i;
    if (ui.home)
        return h ^ (ui.frame / 2u);                  /* scope: redraw every other frame */
    h ^= (uint32_t)pg->graph * 131u + TSEL->eng_req + song.sel * 7777u + ui.page * 1291u;
    if (pg->graph == GR_NONE || pg->graph == GR_ARP || pg->graph == GR_MOTION) h ^= ui.frame / 2u;
    for (i = 0; i < P_COUNT; i++)
        h = (h ^ (uint32_t)t->p[i]) * 16777619u;
    h ^= (uint32_t)TSEL->preset * 7u + (uint32_t)song.g[G_SLOT] * 13u + TSEL->user * 257u + up_gen * 7919u;
    if (pg->graph == GR_ROLL && !grid_on()) {
        uint32_t chosen = notes_selected(t);
        notes_follow(t);
        h ^= bulk.on*37u + bulk.anchor*41u + bulk.end*43u;
        h ^= recording_generation * 7919u + chosen * 40503u + ui.note_zoom * 104729u + ui.cursor * 613u + ui.note_slot * 937u + proll.lo * 3001u + (ui.hot_t && (ui.hot_col == 2u || ui.hot_col == 3u) ? 8191u : 0u);
        if (song.playing && (song.rec & (1u << trk_index(t)))) h ^= ui.frame / 2u;
        h = (h ^ steps_hash(t)) * 16777619u;
        h ^= (uint32_t)song.g[G_SWING] * 65537u + pr_held() * 15331u;
        if (play) h ^= (uint32_t)(notes_play_x(t) + 1) * 31u;
    }
    if (pg->graph == GR_CHORD) {                     /* the last chord played */
        h = (h ^ (chord_last[song.sel].root + 131u * chord_last[song.sel].mask)) * 16777619u;
        for (i = 0; i < CHORD_MAX; i++)
            h = (h ^ chord_last[song.sel].note[i]) * 16777619u;
        h ^= (uint32_t)t->engine * 389u;             /* (MONO and kits follow the sounding engine) */
    }
    if (!TESSERA_MIDI_ONLY && (pg->scope == SC_FM6 || pg->scope == SC_FMOP)) {   /* (Tessera MIDI: no FM6, ORACLE or engine page, midi_page_gone) */
        h ^= fm6_pgen[song.sel % NTRK] * 2654435761u + fm6_on[song.sel % NTRK] * 40503u + fm6_opsel * 131u +
             up_gen * 104729u;
        for (i = 0; i < FM6_NFN; i++)
            h = (h ^ fm6_fn[song.sel % NTRK][i]) * 16777619u;
    }
#if MELODEE_SLICE
    if (pg->graph == GR_SLICES && slice_page_ok()) h ^= slice_sig();
#endif
    if (!TESSERA_MIDI_ONLY && pg->scope == SC_ENGINE && ((MELODEE_LEGACY_EXTRAS && t->eng_req % NENGINES == 7u) || t->eng_req % NENGINES == ENGI_FM6))
        h ^= (ui.hot_t ? ui.hot_col + 1u : 0u) * 65537u;
    if (!TESSERA_MIDI_ONLY && pg->scope == SC_ENGINE && t->eng_req % NENGINES == ENGI_FM6)   /* the patch (PAT's algorithm, levels, FB) */
        h ^= (fm6_pgen[(t - trk) % NTRK] + 1u) * 2246822519u + fm6_fn[(t - trk) % NTRK][FN_ENGINE] * 40503u;
    if (pg->graph == GR_STEPS || pg->graph == GR_EVOLVE || pg->graph == GR_FORM || pg->graph == GR_ROLL || pg->graph == GR_DRUMHIT) {
        uint32_t ph = song.playing ? t->seq_idx : 0xFFFFu;
        if (pg->graph != GR_STEPS && (ph / 16u != ui.bank || (!play && pg->graph == GR_ROLL)))
            ph = 0xFFFFu;                            /* the roll shows the cursor's bank only */
        h ^= steps_hash(t) + ph * 31u + ui.cursor * 7919u + ui.lane * 104723u + ui.bank * 613u;
        h ^= tessera_sig(trk_index(t)) * 2654435761u;
    }
#if TESS_CH_NOTES
    if ((pg->graph == GR_CHCARDS || pg->graph == GR_CHSTEPS) && trk_index(t) < TESSERA_TRACKS) {
        uint32_t tr = trk_index(t), i, v = ch_card_cur | ch_step_cur << 8 | (uint32_t)tessera.ch_at[tr] << 16 |
                                          (uint32_t)tessera.ch_slen[tr] << 24;
        const gen_chord_t *g = &tessera.chord[tr];
        for (i = 0; i < TESS_CH_SLEN; i++) v = v * 31u + (uint8_t)tessera.ch_stp[tr][i];
#if TESS_CH_SQ
        for (i = 0; i < TESS_CH_SLEN; i++) v = v * 31u + tessera.ch_sq[tr][i];
        v ^= (uint32_t)chs_layer_on() * 977u;
#endif
        for (i = 0; i < GEN_CH_USER_N; i++) v = v * 31u + g->user[i] + 64u * g->uq[i];
        h ^= (v + g->ulen * 7u + g->rot * 131u + g->idx * 4099u + g->prog * 65537u + g->hit * 524287u +
              tessera.ch_odeg[tr] * 8191u + tessera.ch_by[tr] * 131071u + (uint32_t)song.playing * 3u +
              (uint32_t)tessera.mode[tr] * 1000003u) * 2246822519u;
    }
#endif
    if (pg->graph == GR_TWEAK && trk_index(t) < TESSERA_TRACKS) {   /* (its values live outside the track's p[]) */
        const tessera_evolve_t *ev = &tessera.evolve[trk_index(t)];
        h ^= ((uint32_t)(uint8_t)ev->shift | (uint32_t)ev->drop << 8 | (uint32_t)ev->human << 16 | (uint32_t)ev->follow << 24) * 2246822519u ^
             ((uint32_t)tessera.follow_hold[trk_index(t)] | (uint32_t)tessera.follow_how[trk_index(t)] << 8 |
              (uint32_t)tessera.follow_rhy[trk_index(t)] << 16) * 40503u;
    }
    if (pg->graph == GR_TIMING && trk_index(t) < TESSERA_TRACKS)    /* (SUB lives in tessera) */
        h ^= ((uint32_t)tessera.sub_ratch[trk_index(t)] | (uint32_t)tessera.sub_chance[trk_index(t)] << 8 |
              (uint32_t)t->p[P_SGATE] << 16 | (uint32_t)tessera.sub_human[trk_index(t)] << 24) * 2246822519u ^
             ((uint32_t)tessera.sub_split[trk_index(t)] | (uint32_t)tessera.sub_split_how[trk_index(t)] << 8) * 40503u;
    if (pg->graph == GR_NOTELEN && trk_index(t) < TESSERA_TRACKS)   /* (NOTE LENGTH lives in tessera, DIV in the song) */
        h ^= ((uint32_t)tessera.nl_mode[trk_index(t)] | (uint32_t)tessera.nl_len[trk_index(t)] << 8 |
              (uint32_t)tessera.nl_keys[trk_index(t)] << 16 | (uint32_t)tessera.mode[trk_index(t)] << 24 ^
              (uint32_t)song.g[G_BPM]) * 2246822519u;
    if (pg->graph == GR_MIDICH)                      /* (the channels, and what AUTO follows) */
        h ^= ((uint32_t)tessera.midi_ch[0] | (uint32_t)tessera.midi_ch[1] << 5 | (uint32_t)tessera.midi_ch[2] << 10 |
              (uint32_t)tessera.midi_ch[3] << 15 | (uint32_t)song.g[G_ROUTE] << 20 | (uint32_t)settings_drumch << 23 |
              (uint32_t)settings_midi_out << 28) * 2246822519u ^
             ((uint32_t)(uint8_t)tessera.midi_tr[0] | (uint32_t)(uint8_t)tessera.midi_tr[1] << 8 |
              (uint32_t)(uint8_t)tessera.midi_tr[2] << 16 | (uint32_t)(uint8_t)tessera.midi_tr[3] << 24) * 3266489917u
             ^ ((uint32_t)tessera.sound_off[0] | (uint32_t)tessera.sound_off[1] << 1 | (uint32_t)tessera.sound_off[2] << 2 |
                (uint32_t)tessera.sound_off[3] << 3) * 2654435761u;
    if (pg->graph == GR_CHAIN) {                     /* (it moves: the place playing, its phrases; the settings) */
        uint8_t sq[4];
        uint32_t ps = 0, lf = 0;
        (void)tessera_chain_get(sq, &ps, &lf);
        h ^= ((uint32_t)tessera.fc_form | (uint32_t)tessera.fc_wander << 4 | ps << 12 | lf << 14 | (uint32_t)song.playing << 18 |
              (uint32_t)(fc_follows(0) | fc_follows(1) << 1 | fc_follows(2) << 2 | fc_follows(3) << 3) << 20) * 2246822519u ^
             ((uint32_t)tessera.fc_rep[0] | (uint32_t)tessera.fc_rep[1] << 4 | (uint32_t)tessera.fc_rep[2] << 8 |
              (uint32_t)tessera.fc_rep[3] << 12 | (uint32_t)tessera.fc_phrase << 16) * 3266489917u;
    }
    if (pg->graph == GR_PIECE) {                     /* (it moves: the play head, the time left; the settings) */
        uint32_t px = 0, lf = 0;
        int on = tessera_piece_get(&px, &lf);
        h ^= ((uint32_t)tessera.pl_length | (uint32_t)tessera.pl_shape << 5 | (uint32_t)tessera.pl_peak << 9 |
              (uint32_t)tessera.pl_count << 16 | (uint32_t)tessera.pl_end << 20 | (uint32_t)on << 22 | (uint32_t)song.playing << 23 |
              (uint32_t)(piece_layer() ? 1u + pl_pt : 0u) << 24) * 2246822519u ^ (px >> 8 | lf << 9) * 3266489917u ^
             ((uint32_t)tessera.pl_user[0] | (uint32_t)tessera.pl_user[1] << 7 | (uint32_t)tessera.pl_user[2] << 14 |
              (uint32_t)tessera.pl_user[3] << 21) * 40503u ^
             ((uint32_t)tessera.pl_user[4] | (uint32_t)tessera.pl_user[5] << 7 | (uint32_t)tessera.pl_user[6] << 14 |
              (uint32_t)tessera.pl_user[7] << 21) * 69069u;
    }
    if (pg->graph == GR_ENTRIES) {                   /* (it moves: who is out, the warning, the fades; the settings) */
        uint8_t ro[TESSERA_TRACKS];
        uint32_t wn = 0, ou = tessera_entries_get(&wn, ro);
        h ^= (ou | wn << 4 | (wn ? (fm1_ms / 125u) & 1u : 0u) << 8 | (uint32_t)song.playing << 9 | (uint32_t)et.heard << 10 |
              (uint32_t)tessera.et_amount << 16 | (uint32_t)tessera.et_style << 24) * 2246822519u ^
             ((uint32_t)ro[0] | (uint32_t)ro[1] << 4 | (uint32_t)ro[2] << 8 | (uint32_t)ro[3] << 12 | (uint32_t)tessera.et_dwell << 16 |
              (uint32_t)tessera.et_fade << 20 | (uint32_t)(trk[0].p[P_MUTE] | trk[1].p[P_MUTE] << 1 | trk[2].p[P_MUTE] << 2 |
              trk[3].p[P_MUTE] << 3) << 24) * 3266489917u ^
             (uint32_t)((entry_gain[0] >> 11) | (entry_gain[1] >> 11) << 5 | (entry_gain[2] >> 11) << 10 | (entry_gain[3] >> 11) << 15) * 40503u;
    }
    if (pg->graph == GR_ENERGY)                      /* (it moves: the tide, a rest; the settings) */
        h ^= ((uint32_t)tessera.en_arc | (uint32_t)tessera.en_rests << 8 | (uint32_t)song.playing << 16) * 2246822519u ^
             (uint32_t)(energy_now() >> 9) * 31u ^ (energy.rest_left / EN_BPS) * 7919u ^ en_frac(energy.ph, energy.per, 110u) * 104729u;
    if (pg->graph == GR_MATRIX)                      /* (it moves with the mods: ui_matrix.c) */
        h ^= mx_sig() * 2246822519u;
    if (pg->graph == GR_ORGANIC)                     /* (it moves: a step a few pixels apart) */
        for (uint32_t i = 0; i < 11u; i++) h = h * 31u + (uint32_t)(organic_out(trk_index(t), i) >> 11);
    if (pg->graph == GR_TWEAK2 && trk_index(t) < TESSERA_TRACKS) {
        const tessera_evolve_t *ev = &tessera.evolve[trk_index(t)];
        h ^= ((uint32_t)ev->branch | (uint32_t)ev->br_to << 8 | (uint32_t)ev->br_mode << 12 | (uint32_t)ev->logic << 16 |
              (uint32_t)ev->lg_with << 20 | (uint32_t)ev->cond << 24) * 2654435761u;
    }
    return h;
}
static uint32_t graph_signature(void) { return graph_sig(1); }
/* 4-letter engine tags of the preset list */
static const char *eng_abbr(const char *name)
{
    static const char *const A[][2] = {
#if MELODEE_SID
                                       {"SID", "SID"},
#endif
#if MELODEE_PLAITS
                                       {"MACRO", "MACR"},
#endif
#if MELODEE_PHASE
                                       {"PHASE", "PHAS"},
#endif
                                       {"SAMPLE", "SMPL"}, {"VOICE", "VOCL"}, {"TRIO", "TRIO"}, {"WHEEL", "WHEL"},
                                       {"GRAIN", "GRAN"}, {"PHYS", "PHYS"}, {"DRUM", "DRUM"},
                                       {"NOISE", "NOIS"}, {"FM6", "FM6"}, {"SLICE", "SLCE"}};
    uint32_t i;
    for (i = 0; i < sizeof A / sizeof A[0]; i++)
        if (str_eq(name, A[i][0]))
            return A[i][1];
    return name;
}

/* a list row (17 px): the selected one a THEME bar with INK text; tag at x 14, free text from x 54 to x1 */
#define LIST_Y(k) (3 + 17 * (int32_t)(k))
static void list_row(int32_t y, int sel, const char *tag, uint16_t tc, const char *name, uint16_t nc, int32_t x1)
{
    uint16_t bg = sel ? T_THEME : T_SURF;
    if (sel)
        cv_rrect(6, y, 228, 16, 4, T_THEME, T_SURF);
    cv_text_on(14, y + 1, &AF_S, tag, sel ? T_INK : tc, bg);
    cv_free_text(54, y + 1, &AF_S, name, sel ? T_INK : nc, bg, x1 - 54);
}
/* an empty list: a title and a hint, centred */
static void note_line(int32_t y, const char *s, uint16_t fg)   /* centred S; "[K2] ADD PATTERN": a key hint */
{
    uint32_t n;
    int32_t id = kc_tag(s, &n);
    if (id < 0) {
        cv_text_c(120, y, &AF_S, s, fg, T_SURF);
        return;
    }
    s += n;
    while (*s == ' ')
        s++;
    cv_text_on(cv_keycap(120 - kh_w((uint32_t)id, s) / 2, y + 1, (uint32_t)id, T_KEY, T_INK, T_SURF) + KH_GAP, y,
               &AF_S, s, fg, T_SURF);
}
static void panel_note(const char *a, const char *b, const char *c)
{
    cv_text_c(120, 30, &AF_M, a, T_TEXT, T_SURF);
    if (b) note_line(60, b, T_MID);
    if (c) note_line(82, c, T_DIM);
}

/* preset browser: the global list (every engine), the current one selected; tag DIM, name TEXT,
 * favourites starred (the accent), the selected row's suggested pattern at its right */

/* a list entry's tag and name, as the browser shows them: "FM6" "SOFT PAD", "F012" (native), "U07" (user preset) */
static void entry_label(uint32_t e, uint32_t k, char *tag, char *nm)
{
    if (e == USER_NATIVE_FM) {
        uint32_t eng = src_engine(e, k);
        tag[0] = 'F';
        tag[1] = (char)('0' + (k + 1u) / 100u);
        tag[2] = (char)('0' + (k + 1u) / 10u % 10u);
        tag[3] = (char)('0' + (k + 1u) % 10u);
        tag[4] = 0;
        native_name(eng, k, nm);
    } else if (e == USER_GENERAL) {
        up_slot_label(tag, k);
        up_name(k, nm);
    } else {
        str_cpy(tag, eng_abbr(ENGINES[e % NENGINES]->name), 6);
        str_cpy(nm, eng_preset(ENGINES[e % NENGINES], k)->name, 13);
    }
}
/* MIXER page: four SURF columns, one under each card: the circled numeral (filled and in the accent:
 * the selected track) with a REC / ARM / MUTE badge (P_MUTE, KNOB 1), the sound's short name (a MUTE badge
 * when armed and muted), the LEVEL knob (dB inside) with the output meter beside it, then the PAN
 * knobs with their values. Knobs: a 270 degree ring, the track RAISE, the value arc THEME (the knob just
 * turned: ACCENT; muted: DIM); PAN from 12 o'clock. Each column is its own canvas with its own signature:
 * while the transport runs only the meters move. */
#define TS_MY 39                                     /* meter slot: column rows 39 .. 70 */
#define TS_MH 32
#define KB_X 4                                       /* LEVEL knob: box 4..37 x 37..70, centre (21, 54) */
#define KB_Y 37
#define KS_Y 86                                      /* PAN knob: boxes 86..105, centres x 15 and 42 */
static struct {
    uint32_t col[NTRK];
    uint8_t meter[NTRK];
} ts;

static int32_t meter_px(int32_t a)                   /* |sample| (Q15) -> px: 60 dB over the slot */
{
    int32_t lg = 0, v;
    if (a < 64)
        return 0;
    while ((a >> lg) > 1)
        lg++;
    v = lg * 8 + (((a << 3) >> lg) & 7);             /* 8 log2(a): 48 (-54 dB) .. 128 (+6 dB) */
    return clamp((v - 48) * (TS_MH - 2) / 80, 0, TS_MH - 2);
}

/* a knob's ring: 270 degrees (7:30 .. 4:30 o'clock), 2 px, anti-aliased, from the quadrant mask of its size
 * (tools/gen_aa_keycaps.py: coverage and angle; the other three quadrants mirror it, no trigonometry here).
 * Box top-left (x, y), outer radius r. Angles: 1/1024 turn from 12 o'clock, clockwise, -384 .. 384; the value
 * arc is lo .. hi (in vc), the rest of the ring the track (tr); bg lies under the ring */
#define KA_END 384
static void knob_arc(int32_t x, int32_t y, int32_t r, const uint8_t *cov, const uint8_t *ang, int32_t lo, int32_t hi,
                     uint16_t tr, uint16_t vc, uint16_t bg)
{
    const uint16_t *rt = ramp(tr, bg), *rv = ramp(vc, bg);
    int32_t i, j, m;
    for (j = 0; j < r; j++)
        for (i = 0; i < r; i++) {
            uint32_t k = (uint32_t)(j * r + i), a = (cov[k >> 1] >> ((k & 1u) ? 0 : 4)) & 15u;
            int32_t q = ang[k];
            if (!a)
                continue;
            for (m = 0; m < 4; m++) {                /* top right, bottom right, bottom left, top left */
                int32_t s = m == 0 ? q : m == 1 ? 512 - q : m == 2 ? q - 512 : -q;
                int32_t px = m < 2 ? x + r + i : x + r - 1 - i, py = (m == 0 || m == 3 ? y + r - 1 - j : y + r + j) + cv_oy;
                if (s < -KA_END || s > KA_END || (uint32_t)px >= cv_w || (uint32_t)py >= cv_h)
                    continue;
                cv_px[(uint32_t)py * cv_w + (uint32_t)px] = (s >= lo && s <= hi ? rv : rt)[a];
            }
        }
}
/* value v of lo..hi as an arc: from the start, or (bipolar, lo < 0) from 12 o'clock with a 1 px nub at 0 */
static void knob(int32_t x, int32_t y, int32_t r, const uint8_t *cov, const uint8_t *ang, int32_t v, int32_t lo,
                 int32_t hi, uint16_t vc)
{
    int32_t a0, a1;
    if (lo < 0) {
        int32_t s = v * KA_END / (v < 0 ? -lo : hi);
        a0 = (s < 0 ? s : 0) - 8;
        a1 = (s > 0 ? s : 0) + 8;
    } else {
        a0 = -KA_END;
        a1 = v > lo ? -KA_END + (v - lo) * 2 * KA_END / (hi - lo) : -KA_END - 1;
    }
    knob_arc(x, y, r, cov, ang, a0, a1, T_RAISE, vc, T_SURF);
}

static uint32_t trk_level(uint32_t c) { return (uint32_t)trk[c].p[P_LEVEL] & 127u; }   /* LEVEL 0..127 */

#if TESSERA_MIDI_ONLY
/* Tessera MIDI: no sound; where the UI names a track's sound it names where its notes go: "CH 3", or "OFF" (MIDI OUT
 * OFF), and "MIDI" where it names the engine */
static void tm_chan_name(const track_t *t, char *b)
{
    uint32_t ch = midi_out_channel(t);
    if (ch >= 16u) { str_cpy(b, "OFF", 4); return; }
    str_cpy(b, "CH ", 4);
    fmt_int(b + 3, (int32_t)ch + 1);
}
#define TM_ENG(name) "MIDI"
#else
#define TM_ENG(name) (name)
#endif
static void trk_short_name(uint32_t c, char *b)      /* the track's sound, b holds 13 */
{
    const track_t *t = &trk[c];
#if TESSERA_MIDI_ONLY
    tm_chan_name(t, b);
    return;
#endif
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    if(user_of(t)<USER_NONE && t->user_native)native_name(t->eng_req,user_of(t),b);
    else if (user_of(t) < UP_SLOTS)up_name(user_of(t), b);
    else if (fm6_own_name(t, b, 13)) ;
    else if (e->npresets)
        str_cpy(b, eng_preset(e, t->preset % e->npresets)->name, 13);
    else
        str_cpy(b, e->name, 13);
}

/* HOME note/chord names: the same recognizer as next, with the 1.0 fonts and palette. */
static const struct {
    uint16_t iv;                                     /* bit i: i semitones over the root */
    char q[8];
} CHORDS[] = {                                       /* simplest first: a chord off its bass takes the first that fits */
    {0x091, ""}, {0x089, "m"}, {0x049, "dim"}, {0x111, "aug"}, {0x0A1, "sus4"}, {0x085, "sus2"},
    {0x491, "7"}, {0x891, "maj7"}, {0x489, "m7"}, {0x449, "m7b5"}, {0x249, "dim7"}, {0x4A1, "7sus4"},
    {0x291, "6"}, {0x289, "m6"}, {0x095, "add9"}, {0x08D, "madd9"}, {0x0B1, "add11"}, {0x0A9, "madd11"},
    {0x889, "mM7"}, {0x511, "7#5"}, {0x451, "7b5"}, {0x911, "maj7#5"}, {0x849, "dimM7"},
    {0x495, "9"}, {0x895, "maj9"}, {0x48D, "m9"}, {0x4A5, "9sus4"}, {0x295, "6/9"}, {0x28D, "m6/9"},
    {0x493, "7b9"}, {0x499, "7#9"}, {0x4D1, "7#11"}, {0x591, "7b13"}, {0x8D1, "maj7#11"},
    /* 11ths and 13ths, also without the 5th or the 9th */
    {0x4B5, "11"}, {0x4AD, "m11"}, {0x4A9, "m11"}, {0x42D, "m11"},
    {0x695, "13"}, {0x691, "13"}, {0x615, "13"}, {0x611, "13"},
    {0x6AD, "m13"}, {0x68D, "m13"}, {0x689, "m13"}, {0x60D, "m13"},
    {0xA95, "maj13"}, {0xA91, "maj13"}, {0xA15, "maj13"},
    /* 7ths and 9ths without the 5th */
    {0x411, "7"}, {0x811, "maj7"}, {0x409, "m7"}, {0x415, "9"}, {0x815, "maj9"}, {0x40D, "m9"},
    {0x413, "7b9"}, {0x419, "7#9"}, {0x851, "maj7#11"},
};
#define NCHORDS (sizeof CHORDS / sizeof CHORDS[0])

/* the chord of pitch classes pcs, *root its root: on the bass when it makes one,
 * else the simplest on another root (shown "/bass") */
static const char *chord_of(uint32_t pcs, uint32_t bass, uint32_t *root)
{
    uint32_t i, k, best = NCHORDS;
    for (i = 0; i < 12u; i++) {
        uint32_t r = (bass + i) % 12u, iv = ((pcs >> r) | (pcs << (12u - r))) & 0xFFFu;
        if (!((pcs >> r) & 1u))
            continue;
        for (k = 0; k < best; k++)
            if (CHORDS[k].iv == iv) {
                best = k;
                *root = r;
                break;
            }
        if (!i && best < NCHORDS)
            break;                                   /* on the bass: no slash */
    }
    return best < NCHORDS ? CHORDS[best].q : 0;
}

/* the lowest of n notes (note[] holds the first 8) that fit in w px of font f, "C4 E4 G4",
 * " .." when some are left out; returns how many are shown */
static uint32_t notes_fit(char *b, const uint8_t *note, uint32_t n, const aafont_t *f, int32_t w)
{
    uint32_t m, i;
    for (m = n < 8u ? n : 8u; m > 1u; m--) {
        b[0] = 0;
        for (i = 0; i < m; i++) {
            if (i)
                str_cpy(b + str_len(b), " ", 2);
            note_name(b + str_len(b), note[i]);
        }
        if (m < n)
            str_cpy(b + str_len(b), " ..", 4);
        if (text_w(f, b) <= w)
            return m;
    }
    note_name(b, note[0]);
    return 1;
}

/* oscilloscope of the output, triggered on a rising zero crossing: a RAISE centre line, the trace 2 px */
static int16_t scope_snap[SCOPE_N];          /* audio.c scope_buf, held still to draw: one screen at a time (this scope, the
                                              * stage wave) */
static void graph_scope(uint16_t c, int32_t top, int32_t h)
{
    int16_t *snap = scope_snap;
    uint32_t w = scope_w, i, trig = 0;
    int32_t cy = top + h / 2, py = cy, x, peak = 1500;
    for (i = 0; i < SCOPE_N; i++) {
        snap[i] = scope_buf[(w + i) & (SCOPE_N - 1u)];
        if (snap[i] > peak)
            peak = snap[i];
        else if (-snap[i] > peak)
            peak = -snap[i];
    }
    for (i = 1; i < SCOPE_N - 240u; i++)
        if (snap[i - 1] < 0 && snap[i] >= 0) {
            trig = i;
            break;
        }
    cv_rect(PANEL_X0, cy, PANEL_W, 1, T_RAISE);
    for (x = 0; x < PANEL_W; x++) {
        int32_t y = cy - snap[trig + (uint32_t)x] * (h / 2 - 10) / peak;   /* auto-scaled */
        if (x)
            cv_line_t(PANEL_X0 - 1 + x, py, PANEL_X0 + x, y, c, 2);
        py = y;
    }
}

/* Each arrangement row selects one bank per track. graph_y, graph_h: the panel's place (ui_pages.c: under its rings) */
static int32_t graph_y = Y_GRAPH, graph_h = H_GRAPH, graph_oy = GOY;   /* (graph_oy: the 100 px scale's top) */
/* the page's picture on the current canvas, its top at canvas row oy (draw_graph: 0; the Mono look's picture area) */
static void graph_body(int32_t oy)
{
    const page_t *pg = cur_page();
    const track_t *t = TSEL;
    uint16_t c = ACC;
    cv_oy = oy + graph_oy;                           /* graphs on a 100 px scale */
    switch (pg->graph) {
    case GR_LFO:
        graph_lfo(t, c);
        break;
    case GR_FORM:
        graph_form(t, c);
        break;
    case GR_EVOLVE:
        graph_evolve(t, c);
        break;
    case GR_TWEAK:
        cv_oy = oy;
        graph_tweak(t, c);
        break;
    case GR_TWEAK2:
        cv_oy = oy;
        graph_tweak2(t, c);
        break;
    case GR_ORGANIC:
        graph_organic(t, c);
        break;
    case GR_NOTELEN:
        graph_notelen(t, c);
        break;
    case GR_TIMING:
        graph_timing(t, c);
        break;
    case GR_ENERGY:
        graph_energy(c);
        break;
    case GR_MIDICH:
        cv_oy = oy;
        graph_midich();
        break;
    case GR_CHAIN:
        graph_chain(c);
        break;
    case GR_PIECE:
        graph_piece(c);
        break;
    case GR_ENTRIES:
        cv_oy = oy;
        graph_entries();
        break;
    case GR_MATRIX:
        mx_graph(c);
        break;
    case GR_STEPS:
        graph_steps(t, c);
        break;
    case GR_DRUMHIT:
    case GR_ROLL:
        cv_oy = oy;
        if (grid_on()) graph_grid(t, c);
        else { proll.play = notes_play_x(t); graph_recorded_notes(t, c); }
        break;
    case GR_SCALE:
        if (scale_settings_page(pg)) {
            cv_oy = oy;
            cv_text_fit(12, 3, &AF_S, scale_pick_title(scale_picker_selected()), T_TEXT, T_SURF, 216);
            cv_oy = oy + 20;
        }
        graph_scale(t, c);
        break;
    case GR_CHORD:
        cv_oy = oy;
        graph_chord(t, c);
        break;
#if MELODEE_SLICE
    case GR_SLICES:
        cv_oy = oy;
        graph_slices();
        break;
#endif
    case GR_FMEG: {                                  /* FM6: operator fm6_opsel's envelope */
        const uint8_t *op = &fm6_patch[song.sel % NTRK][(5u - fm6_opsel % 6u) * FP_OP];
        graph_dxenv(op + FP_R1, op + FP_L1, 0, c);
        break;
    }
    case GR_FMPEG:                                   /* FM6: the pitch envelope */
        graph_dxenv(fm6_patch[song.sel % NTRK] + FP_PR1, fm6_patch[song.sel % NTRK] + FP_PL1, 1, c);
        break;
    default:
#if MELODEE_LEGACY_EXTRAS
        if (pg->scope == SC_ENGINE && t->eng_req % NENGINES == 7u) graph_wheel(t, c);
        else
#endif
        if ((pg->scope == SC_ENGINE || pg->scope == SC_FM6 || pg->scope == SC_FMOP) &&
                 t->eng_req % NENGINES == ENGI_FM6) graph_fm6(t, c);   /* EDIT 1 and 2, FM6's pages */
        else { cv_oy = oy; graph_scope(c, 0, H_GRAPH); }
        break;
    }
}
static void draw_graph(void)
{
    uint32_t sig;
    sig = graph_signature();
    if (!ui.force && sig == ui.graph_sig)
        return;
    ui.graph_sig = sig;
    cv_begin(240, (uint32_t)graph_h, T_BG);
    cv_rrect(3, 0, 234, graph_h, 5, T_SURF, T_BG);   /* the panel */
    cv_bg = T_SURF;                                  /* (text drawn with cv_text lands on it) */
    if (ui.home) {                                   /* (Stage draws its own panel: ui_stage.c) */
        cv_oy = 0;
        graph_scope(ACC, 0, H_GRAPH);
    } else {
        graph_body(0);
    }
    cv_oy = 0;
    cv_blit(0, (uint32_t)graph_y);
}

/* Draw a parameter bar with a live LFO ghost modulation indicator */
static void draw_modulated_param_bar(int32_t x, int32_t y, int32_t w, int32_t h,
                                      int16_t base_val, int16_t live_val, 
                                      int16_t min, int16_t max, uint16_t c)
{
    int32_t range = max - min;
    if (range <= 0) range = 1;

    /* 1. Draw background track frame */
    cv_rrect(x, y, w, h, 1, T_RAISE, T_SURF);

    /* 2. Draw base encoder value (solid anchor bar) */
    int32_t base_w = ((int32_t)(base_val - min) * w) / range;
    base_w = clamp(base_w, 0, w);
    cv_rrect(x, y, base_w, h, 1, T_DIM, T_SURF);

    /* 3. Draw live LFO modulated range (ghost / dynamic fill) */
    int32_t live_w = ((int32_t)(live_val - min) * w) / range;
    live_w = clamp(live_w, 0, w);
    
    if (live_w > base_w) {
        cv_rrect(x + base_w, y + 1, live_w - base_w, h - 2, 1, c, T_SURF);
    } else if (live_w < base_w) {
        cv_rrect(x + live_w, y + 1, base_w - live_w, h - 2, 1, T_TEXT, T_SURF);
    }
}
