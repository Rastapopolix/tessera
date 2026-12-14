/* SPDX-License-Identifier: GPL-3.0-only */
/* The pages the proposal did not draw, in the redesign's language (docs/design: mock/r5_pages, ref/env, lfo, ..):
 * no footer; the header names the page and shows where it is in its family (dots); the sound being edited at the
 * foot; the four knobs as the page needs them, the knob just turned lifted in the track's colour; each page's own
 * picture.
 * CURVE (ENV, LFO, LFO 2): the curve is the page (a panel of 160 rows, drawn in two slices: a canvas holds 124 x 240),
 * a value on each of its segments; the knobs as a slim strip under it.
 * RINGS (the pages of plain values: EDIT, the engines' own ..): a ring a knob (its value under it,
 * a dot at the arc's end) over what the page shapes: a filter's
 * response (a page with a cutoff), FM6's algorithm (its chart), else the sound itself (the scope, smooth, live).
 * NOTES (SEQ > STEP; a melodic track): the roll the whole height (PR_TOP, PR_H: ui_graph.c, in two slices),
 * the knobs as chips under it (the one turning filled).
 * MIXER: Stage's columns as channel strips: the sound, its level (a ring, dB in it) and meter, PAN, MUTE,
 * armed;
 * the selected track's lifted, the knob just turned (its control) in text.
 * Each part remembers what it drew. draw_column draws the knobs in the style col_style asks (pv_column). Included by
 * ui_draw.c */
enum { PV_NONE, PV_CURVE, PV_RINGS, PV_FADERS, PV_MIXER, PV_NOTES, PV_GRID, PV_CORDS };
#define PV_GRID_Y 22                                    /* the drum grid: its panel, rows 22 .. 195 */
#define PV_GRID_H 174
static void list_words(char *d, const char *label, uint32_t n);   /* ui_list.c */
static void menu_words(char *d, const char *s, uint32_t n);         /* ui_menu.c */
#define PV_PANEL_X 4
#define PV_PANEL_W 232
#define PV_SLICE 128                                    /* rows of a panel slice (232 x 128 fits CV_MAX) */
#define PV_CURVE_Y 22                                   /* CURVE: the panel, rows 22 .. 181 */
#define PV_CURVE_H 160
#define PV_STRIP_Y 188                                  /* .. the knobs, 54 x 30, rows 188 .. 217 */
#define PV_STRIP_H 30
#define PV_SOUND_Y 220                                  /* the sound: rows 220 .. 239 */
#define PV_RING_Y 24                                    /* RINGS: a knob 58 x 80 at x 1 + 60 c, rows 24 .. 103 */
#define PV_RING_H 80
#define PV_PIC_Y 108                                    /* .. the picture: 240 x 112, rows 108 .. 219 */
#define PV_PIC_H 112
#define PV_FADER_Y 24                                   /* FADERS: a send 60 x 190 at x 60 c, rows 24 .. 213 */
#define PV_FADER_H 190
#define PV_CHIP_Y 200                                   /* NOTES: a knob a chip, 54 x 18 at CARD_X(c) */
#define PV_CHIP_H 18
static int32_t pv_chip_y = PV_CHIP_Y;                   /* (MOD: its chips at the bottom, no sound line) */
static int32_t pv_strip_y = PV_STRIP_Y;                 /* (the GLO layer: its levels at the top) */

static struct { uint32_t panel, sound; int32_t slice0, gplay, pplay; } pv;   /* gplay, pplay: the step playing drawn
                                                                               * (drum grid, PATTERN; -1 none) */

static uint32_t pv_kind(void)
{
    const page_t *pg = cur_page();
    if (!ui.home && grid_on() && pg->graph == GR_ROLL && !ui.layer)
        return PV_GRID;
    if (ui.home || act_cols() || grid_on())
        return PV_NONE;
    if ((pg->graph == GR_ADSR && (pg->scope == SC_TRACK || pg->scope == SC_ORACLE)) || pg->graph == GR_LFO || pg->graph == GR_FMEG ||
        pg->graph == GR_FMPEG)
        return PV_CURVE;
    if (pg->graph == GR_NONE || pg->graph == GR_ARP || pg->graph == GR_STEPS ||
        pg->graph == GR_CHORD)
        return PV_RINGS;
    if (pg->graph == GR_TRK)
        return PV_MIXER;
    if (pg->graph == GR_ROLL && !drum_track(TSEL))
        return PV_NOTES;
    if (pg->graph == GR_CORDS)
        return PV_CORDS;
    return PV_NONE;
}

/* a knob's picker open (ui_draw.c): MODS' and MOD's chips under it as they change, the rest of the page as it was
 * (drawn again when the picker goes); the picker's lowest row: above the chips (220), else above the strips (188) */
static void cu_columns(void);
static void cu_scope_draw(int held);
static int cu_scope_held(void);                         /* (ui_input.c) */
static int32_t pick_bottom(void) { return pv_kind() == PV_CORDS ? 216 : 184; }

#include "ui_cords.c"                                  /* CORDS (Tessera) */
#include "ui_matrix.c"                                 /* MATRIX: the mods track by track (Tessera) */
#include "ui_help.c"                                   /* ARP held + a knob: its help (Tessera) */
#include "ui_modsc.c"                                  /* FX held + a knob: its mod amount (Tessera) */
#include "ui_learn.c"                                  /* MIDI LEARN: a knob, then a CC (upstream 7bd7e4f) */

/* ---------------------------------------------------------- knobs --- */
/* CS_RING: a 58 x 80 cell: the label (9 px, the track's colour), the ring (5 px, KNOB_RING: the newer Elektron dial,
 * filled to its value, no pointer), the value under it; the knob just turned: lifted, outlined */
/* CS_STRIP: a 54 x 30 cell, its label (8 px, the track's colour) over its value (11 px) and unit; the knob just turned:
 * tinted, outlined */
static void pv_column(uint32_t c, const char *label0, const char *val0, const char *unit0, uint16_t vc, int32_t ratio,
                      int hot)
{
    const char *l0 = label0, *v0 = val0, *u0 = unit0;
    (void)ratio;
    if (col_style == CS_CHIP) {
        mo_chip(c, v0, u0, vc, hot, pv_chip_y);
        return;
    }
    mo_strip_col(c, l0, v0, vc, hot, pv_strip_y);
}

/* ---------------------------------------------------------- parts --- */
/* the sound being edited: its track (the numeral, filled in the track's colour), its engine (the track's colour), its
 * name */
static void pv_sound(void)
{
    char nm[20];
    const char *en = ENGINES[eng_idx(TSEL->eng_req)]->name;
    uint32_t sig;
    if(cur_page()->fam==FAM_FX && cur_page()->scope==SC_GLOBAL && cur_page()->id[0]!=G_TRK_SEND){en="SEND / RETURN";memcpy(nm,"ALL TRACKS",11);}
    else sound_name(TSEL, nm);
    sig = str_hash(str_hash(song.sel * 7u + ux.gen * 977u + ux.pal * 31u + ui.page * 2654435761u, en), nm);
    if (!ui.force && sig == pv.sound)
        return;
    pv.sound = sig;
    mo_sound(en, nm);
}
/* knob c's value as the page formats it, and its unit */
static int32_t pv_hot(void) { return ui.hot_t ? (int32_t)(ui.hot_col & 3u) : -1; }

/* ---------------------------------------------------------- CURVE --- */
/* the drum grid (mock/r6_pages STEP): the eight lanes down the panel, 16 steps of the page across; a hit a cell in the
 * track's colour (an accent in text), an empty step a dot (every fourth brighter); the lane picked a band, its name in
 * the track's colour, the cursor a frame on it; the step playing marked over the lanes */
static int32_t pv_grid_play(void)                       /* the step playing on the page shown, -1 */
{
    uint32_t idx = TSEL->seq_idx;
    return song.playing && idx < (uint32_t)TSEL->p[P_SLEN] && idx / 16u == ui.bank ? (int32_t)(idx % 16u) : -1;
}
/* EG RATE / EG LVL: the operators as tabs over the panel, the one shown filled */
#define PV_OPTAB_H 20

/* ---------------------------------------------------------- RINGS --- */

/* which picture: 3 a filter (cut: its knob), 4 FM6's chart, 0 the scope */
/* PATTERN (mock/r6_pages PATTERN): the 64 steps as dots, four rows of 16: a note or a hit the track's colour, a rest
 * a line, past LEN dimmer still; the step playing white; LEN of 64 as the bar under them */
#define PV_STEP_X(s) (22 + (int32_t)((s) % 16u) * 12 + (int32_t)((s) % 16u / 4u) * 4)   /* a step's dot (7 px) */

static uint32_t pv_pic(int32_t *cut, int32_t *res, uint32_t *type)   /* (type: a filter's, ui_stage.c FLT_) */
{
    const page_t *pg = cur_page();
    uint32_t e = TSEL->eng_req % NENGINES, c;
    *cut = -1;
    *res = 0;
    *type = pg->scope == SC_ENGINE ? flt_engine_type() : FLT_LP;   /* (TRIO's MODE; FX FILTER, ORACLE's: low-passes) */
    if (pg->graph == GR_ARP || pg->graph == GR_STEPS)
        return pg->graph == GR_ARP ? 5u : 6u;
    if (pg->fam == FAM_ARP && pg->graph == GR_NONE)     /* ARP 2: the notes it plays too (not GEN's other pages) */
        return 5u;
    if (pg->graph == GR_CHORD)                          /* CHORD: its name, its notes (ui_graph.c) */
        return 8u;
    if ((pg->scope == SC_ENGINE || pg->scope == SC_FM6 || pg->scope == SC_FMOP) && e == ENGI_FM6)
        return 4;
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        const param_desc_t *d = page_desc(pg, c, &vp);
        if (!d || !vp)
            continue;
        if (d->fmt == F_CUTOFF || str_eq(d->label, "CUTOFF")) *cut = *vp;   /* (the Prophet's: by its label) */
        else if (str_eq(d->label, "RES") || str_eq(d->label, "RESO")) *res = *vp;
    }
    return *cut >= 0 ? 3u : pg->fam == FAM_FX ? 9u : 0u;   /* (FX FILTER: its curve, CUT and RES) */
}

/* ---------------------------------------------------------- MIXER --- */
#define PV_STRIP_TOP 22                                 /* a strip: 54 x 212 at CARD_X(k), rows 22 .. 233 */
#define PV_STRIP_ROWS 212
static struct { uint32_t strip[NTRK]; uint8_t meter[NTRK]; } pvm;
static void pv_strip(uint32_t k)
{
    track_t *t = &trk[k];
    uint32_t sel = k == song.sel, mute = t->p[P_MUTE] != 0, arm = (song.rec >> k) & 1u, lvl = trk_level(k), sig;
    uint32_t wait = 0;
    if ((mute_waiting() >> k) & 1u) {                   /* (MENU MUTES: a mute waiting for its line blinks to what it */
        mute ^= (fm1_ms / 250u) & 1u;                   /* will be; under it the wait gone, of 25 cells: mo_strip) */
        wait = 1u + 2u * mute_wait_part(25u);
    }
    uint32_t octp = (uint32_t)oct_dn_only();                /* (OCT- held: the knobs are the pans) */
    uint32_t solo = (track_solo >> k) & 1u, quiet = mute || (track_solo && !solo);   /* (another's solo: silent) */
    uint32_t hot = ui.hot_t && ui.hot_col == k - UI_BASE ? (octp ? 2u : 1u) : 0u;   /* this strip's knob: 1 LEVEL, 2 PAN */
    int32_t pk = t->peak, m, pan = clamp(t->p[P_PAN], -64, 63);
    char nm[16];
    t->peak = 0;
    m = quiet ? 0 : meter_px(pk);
    if (m < pvm.meter[k] - 1)
        m = pvm.meter[k] - 1;                           /* (falls ~2 dB a frame) */
    trk_short_name(k, nm);
    sig = str_hash(1u + sel * 2u + mute * 4u + arm * 8u + hot * 16u + octp * 64u + solo * 128u + quiet * 256u +
                   wait * 512u, nm) +
          lvl * 7919u + (uint32_t)(pan + 128) * 104729u;
    if (!ui.force && sig == pvm.strip[k] && m == pvm.meter[k])
        return;
    pvm.strip[k] = sig;
    pvm.meter[k] = (uint8_t)(m < 0 ? 0 : m);
    mo_strip(k, nm, lvl, pan, sel | mute << 1 | solo << 2 | quiet << 3 | arm << 4 | hot << 5 | octp << 7 | wait << 8,
             pvm.meter[k]);
}

/* ----------------------------------------------------------- draw --- */
static void pv_draw(void)
{
    uint32_t kind = pv_kind(), sig;
    int32_t px;
    if (kind == PV_GRID) {
        if (ui.force)
            lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
        draw_head();
        col_style = CS_CHIP;
        draw_columns();
        col_style = CS_CARD;
        pv_sound();
        sig = graph_sig(0);
        px = pv_grid_play();
        if (ui.force || sig != ui.graph_sig || px != pv.gplay) {   /* (the step playing alone: cv_blit sends its mark) */
            ui.graph_sig = sig;
            pv.gplay = px;
            mo_grid_panel();
        }
        return;
    }
    if (kind == PV_CORDS) {                             /* (as MOD: the rows, the chips under them; the lights) */
        if (ui.force)
            lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
        draw_head();
        cu_scope_draw(cu_scope_held());                 /* (MOD SCOPE while OCT- is held: first, the rows follow) */
        cu_rows();
        cu_leds();
        col_style = CS_CHIP;
        pv_chip_y = -1;                      /* (Mono: no chips, the picked row says it all; the page tabs */
        draw_columns();                                 /* in their place, as every page: Theo 2026-11-26) */
        pv_chip_y = PV_CHIP_Y;
        col_style = CS_CARD;
        if (ui.force)
            mo_foot_line();
        pv_sound();
        return;
    }
    if (kind == PV_MIXER) {
        uint32_t k;
#if TESS_SCR_COUNT > 1
        static uint8_t was;                             /* (the inspector on or off: drawn whole, its zones anew) */
        if ((uint8_t)mix_inspect() != was) {
            was = (uint8_t)mix_inspect();
            ui.force = 1;
            uz_frame();
        }
#endif
        if (ui.force)
            lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
        draw_head();
#if TESS_SCR_COUNT > 1
        if (mix_inspect()) {                            /* (EXPANDED: the strips on TRACKS; here the selected track) */
            static uint32_t isig;
            static uint8_t im;
            track_t *t = TSEL;
            int32_t m = meter_px(t->peak);
            uint32_t sig;
            t->peak = 0;
            if (m < im - 1) m = im - 1;
            sig = (uint32_t)song.sel * 3u + (uint32_t)t->p[P_LEVEL] * 7u + (uint32_t)(t->p[P_PAN] + 64) * 131u +
                  (uint32_t)t->p[P_MUTE] * 17u + ((track_solo >> song.sel) & 1u) * 19u + (uint32_t)song.g[G_FXMODE] * 23u +
                  (ui.hot_t ? ui.hot_col + 1u : 0u) * 29u;
            for (k = 0; k < FX_SLOTS; k++)
                sig = sig * 31u + (uint32_t)t->p[P_FXSEND + k] + (uint32_t)t->p[P_FXTYPE + k * FX_PARAMS] * 257u +
                      (uint32_t)song.g[G_MFXTYPE + k * FX_PARAMS] * 65537u + (uint32_t)song.g[G_MFXMIX + k * FX_PARAMS] * 8191u;
            if (ui.force || sig != isig || m != im) {
                isig = sig, im = (uint8_t)(m < 0 ? 0 : m);
                mo_inspect(song.sel, im);
            }
            if (ui.force)
                mo_mixer_foot();
            return;
        }
#endif
        for (k = UI_BASE; k < UI_BASE + UI_NT; k++)     /* (8 tracks: the selected track's bank) */
            pv_strip(k);
        if (ui.force)
            mo_mixer_foot();                            /* the keys' legend, the GLO tabs */
        return;
    }
}
