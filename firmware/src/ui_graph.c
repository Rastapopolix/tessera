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
#if !TESS_MAP
#define map_keys_on() 0                                /* (GLO > MAP, its cursor shown: ui_map.c) */
#endif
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
        int32_t top = is_panel ? 6 : y_base, lane = is_panel ? 15 : 5, x0 = is_panel ? 46 : 40, cw = is_panel ? 11 : 12;
        int32_t ny = top + 4 * lane + (is_panel ? 6 : 2), nh = is_panel ? 112 - ny - 6 : 8;
        for (uint32_t r = 0; r < 4u; r++) {
            uint32_t d = p->div[r];
            int32_t ly = top + (int32_t)r * lane;
            if (is_panel) {
                char lb[4] = "OFF";
                if (d) lb[0] = '/', fmt_int(lb + 1, d);
                cv_text(4, ly - 1, &AF_S, lb, r == (p->sel & 3u) ? T_TEXT : d ? c : T_MID);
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
                if (text_w(qf, qs) > cw - 4 && qs[0] == 'm' && qs[1] == '7' && qs[2] == 'b' && qs[3] == '5')
                    qs[2] = 0, qs[0] = (char)0xF8;      /* (the 5 x 7 face's cells hold two letters: "m7b5" as its symbol) */
                if (text_w(qf, qs) > cw - 4) qs[(cw - 4) / text_w(qf, "M")] = 0;
                cv_text_c(x + cw / 2 - 1, y, is_panel ? &AF_S : &AF_X, r, tc, tb);
                cv_text_c(x + cw / 2 - 1, y + (is_panel ? 16 : 15), qf, qs, tc, tb);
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
                cv_text(3, ly + (lane - 14) / 2, &AF_S, lb, tc);
                cv_text(27, ly + (lane - 14) / 2, &AF_S, QD[q->dir % GEN_QD_COUNT], on ? tc : dim);
                cv_text(x0 + 4 * (cw + gap) + 2, ly + (lane - 14) / 2, &AF_S, QR[q->range % GEN_QR_COUNT], on ? tc : dim);
                for (uint32_t k = 0; k < TESSERA_TRACKS; k++) {   /* (its LINKs: a dot a track, none for its own) */
                    int32_t dx = 225 + (int32_t)k * 4, dy = ly + lane / 2 - 1;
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

/* EVOLVE page: phrase progress strip, one cell per bar until the next mutation; all cells flash on a mutation */

/* ORGANIC page (LFO family): the track's TIDE, its three circuits as dots on their lines (TIDE 1, 2, 3 from the top,
 * slowest first: organic_out 0, 2, 1; -1 left, +1 right), and its SWARM, eight bars up or down from the middle, slowest left. Live: graph_sig
 * redraws it as they move */
static uint32_t mx_sig(void);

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

/* CHORD (SCL 2): the chord's name ("Cm7": the last one the track played; before any, the one on its ROOT from
 * C4) over the keys from the C below its lowest note (two octaves, three for a wide one): its notes THEME, its
 * root's ACCENT, the others RAISE. OFF or a kit: what to do instead */
static void panel_note(const char *a, const char *b, const char *c);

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
/* the output bus under the carriers (the leftmost at cl, the rightmost at cr) at y bus, an arrow out on the right */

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
        h ^= (ou | wn << 4 | (wn ? (fm1_ms / 125u) & 1u : 0u) << 8 | (uint32_t)song.playing << 9 | (uint32_t)et_live.heard << 10 |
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
/* the MIXER's meters (ui_pages.c pv_strip, ui_mono.c): TS_MH px of meter, 60 dB */
#define TS_MH 32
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


/* oscilloscope of the output, triggered on a rising zero crossing: a RAISE centre line, the trace 2 px */
static int16_t scope_snap[SCOPE_N];          /* audio.c scope_buf, held still to draw: one screen at a time (this scope, the
                                              * stage wave) */
