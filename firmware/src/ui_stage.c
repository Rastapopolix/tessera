/* SPDX-License-Identifier: GPL-3.0-only */
/* Melodee's Stage (HOME) and the PATTERNS grid (SEQ > PATTERNS), drawn to the redesign's mockups (docs/design:
 * stage_columns, concept_screens).
 * Stage: the header (its chip: the engine, a kit's name); a column per track: a bar and its role (the sound's
 * category) in its colour, the sound in two lines, the engine, its pattern (the next one dashed beside it while it
 * waits for the bar), the bar playing as 4 x 4 steps, its level as a ring; the selected one lifted and outlined. Under
 * them the panel: the notes the selected track played and their chord in front of its waveform, smooth, dimmed while
 * held (a DRUM track: its lanes, lit as they hit). The first turn of a knob drops the track's four knobs (its engine's,
 * stage_page) down over the columns' tops (ST_DROP frames); while they are out the panel shows what the knob turning
 * shapes and its value; ST_KNOB_MS after the last turn they go and the columns are whole again.
 * Each part remembers what it drew: a column redraws when its sound, pattern, steps or level change, the playhead its
 * steps alone; the panel follows the scope every other frame, drawn last (the SPI, 12 MHz, sends it while the next
 * frame is worked out: a blit right after it would wait for it, lcd_window).
 */
#define ST_COL_Y Y_LABEL                                /* the columns: x CARD_X(k), y 22 .. 174, the cards' width */
#define ST_COL_H 152
#define ST_GRID_Y 84                                    /* .. their steps: 4 x 4, rows 84 .. 121 (a canvas of their own) */
#define ST_GRID_H 38
#define ST_PANEL_Y (ST_COL_Y + ST_COL_H + 4)            /* the panel: y 178 .. 238 */
#define ST_PANEL_H 60
#define ST_KNOB_MS 1500u                                /* the knobs stay this long after the last turn */
#define ST_DROP 4u                                      /* .. and drop in over this many frames */

static struct {
    uint32_t col[NTRK], grid[NTRK];                     /* each column's drawn state, its steps' */
    uint8_t hit_t[NLANE];                               /* frames a DRUM lane's name stays lit */
    uint8_t hit_trk;                                    /* .. of this track */
    uint32_t knob_ms;                                   /* the last knob turn on Stage (| 1), 0 none */
    uint8_t out, drop;                                  /* the knobs out; frames still dropping */
} stage;

static void stage_knob_touch(void) { stage.knob_ms = fm1_ms | 1u; }   /* (ui_input.c: a knob on Stage) */
static int stage_knobs_out(void) { return stage.knob_ms && fm1_ms - (stage.knob_ms & ~1u) < ST_KNOB_MS; }

/* ------------------------------------------------------- the knobs --- */
/* a knob's label: the panel's */
static const char *stage_label(uint32_t k, const param_desc_t *d)
{
    (void)k;
    return d->label;
}
/* a knob's value as Stage shows it */
static void stage_value(const page_t *sp, const param_desc_t *d, int32_t v, char *val, const char **unit)
{
    (void)sp;
    param_format(d, v, val, unit);
}
/* the four cards (while the knobs are out) */
static void stage_columns(void)
{
    const page_t *sp = stage_page();
    uint32_t c;
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        const char *unit;
        char val[12];
        const param_desc_t *d = page_desc(sp, c, &vp);
#if TESSERA_MIDI_ONLY
        if (!d && sp->scope == SC_TMHOME) {             /* (a GEN knob: as GEN's column has it) */
            char gl[12], gv[16], gu[8];
            tm_gen_cap(tmk_what(TSEL, c) - TMK_GENA, gl, gv, gu);
            draw_column(c, gl, gv, gu, VAL(c), -1, ICON_NONE);
            continue;
        }
#endif
        if (!d || !vp || !d->label || d->label[0] == '-') {
            draw_column(c, "", "", "", T_THEME, -1, ICON_NONE);
            continue;
        }
        stage_value(sp, d, *vp, val, &unit);
        draw_column(c, stage_label(c, d), val, unit, VAL(c), d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, *vp),
                    ICON_NONE);
    }
}

/* ------------------------------------------------------- the panel --- */

/* HOME's notes alone (tests/ui_test.c): 1 = there were notes */

/* the filter pictures (stage_filter, ui_pages.c pv_filter, ui_mono.c mo_pic_filter) follow the filter's type */
enum { FLT_LP, FLT_BP, FLT_HP, FLT_NOTCH };
/* the selected track's engine's filter type: the knob that sets it (an enum named LP, BP, HP, NOT(CH): TRIO's MODE, on
 * TONE but not among Stage's knobs), else a low-pass (ORACLE's) */
static uint32_t flt_engine_type(void)
{
    uint32_t i;
    for (i = 0; i < 8u; i++) {
        const param_desc_t *d = track_desc(TSEL, P_E0 + i);
        int32_t v = TSEL->p[P_E0 + i];
        const char *n;
        if (!d || d->fmt != F_ENUM || !d->names || !str_eq(d->names[0], "LP") || v < d->min || v > d->max)
            continue;
        n = d->names[v - d->min];
        return str_eq(n, "BP") ? FLT_BP : str_eq(n, "HP") ? FLT_HP : str_prefix(n, "NOT") ? FLT_NOTCH : FLT_LP;
    }
    return FLT_LP;
}
/* the response's height over the flat level (1/16 px) d px from the cutoff: the resonance's peak (peak high, w wide in
 * px^2), then the slope s (1/16 px a px; a band-pass half of it on each side); a notch dips deep, narrower as the
 * resonance rises (TRIO's damping 2.0 .. 0.25) */
static int32_t flt_curve(uint32_t type, int32_t d, int32_t w, int32_t peak, int32_t s, int32_t deep, int32_t res)
{
    int32_t bump = peak * w / (w + d * d), ad = d < 0 ? -d : d, lp = bump - (d > 0 ? d * s : 0), bp = bump - ad * s / 2;
    if (type == FLT_NOTCH) {
        int32_t q = 8 - clamp(res, 0, 127) * 7 / 127, nw = w * q * q / 9 + 1;
        return -deep * nw / (nw + d * d);
    }
    return type == FLT_BP ? bp : type == FLT_HP ? bump - (d < 0 ? ad * s : 0) : lp;
}

/* While the knobs are out, the panel shows what the one turning shapes behind the notes: a filter's response (cutoff,
 * resonance, type), an envelope (its attack .. release); 0 = nothing to show */
enum { SP_NONE, SP_FILTER, SP_ENV };
static uint32_t stage_picture(int32_t *v)
{
    const page_t *sp = stage_page();
    uint32_t hot = ui.hot_col & 3u, id = sp->id[hot], k;
    if (!stage.out)                                     /* (the frame's: the clock may pass ST_KNOB_MS while it draws) */
        return SP_NONE;
    if (sp->scope != SC_ENGINE)
        return SP_NONE;
    if (id >= P_ATK && id <= P_REL) {
        for (k = 0; k < 4u; k++)
            v[k] = TSEL->p[P_ATK + k];
        return SP_ENV;
    }
    {   /* an engine's filter: its F_CUTOFF knob, the RES beside it, its type */
        int32_t cut = -1, res = 0;
        for (k = 0; k < 4u; k++) {
            const param_desc_t *d = track_desc(TSEL, sp->id[k]);
            if (d->fmt == F_CUTOFF) cut = (int32_t)k;
            else if (str_eq(d->label, "RES")) res = TSEL->p[sp->id[k]];
        }
        if (cut < 0 || (hot != (uint32_t)cut && !str_eq(track_desc(TSEL, id)->label, "RES")))
            return SP_NONE;
        v[0] = TSEL->p[sp->id[cut]];
        v[1] = res;
        v[2] = (int32_t)flt_engine_type();
        return SP_FILTER;
    }
}

static void stage_panel_hits(void)                      /* every frame: the DRUM lanes hit since the last one */
{
    uint8_t f[NTRK];
    uint32_t k, sel = song.sel % NTRK, l;
    fm1_irq_off();
    for (k = 0; k < NTRK; k++) {
        f[k] = drum_flash[k];
        drum_flash[k] = 0;
    }
    fm1_irq_on();
    if (stage.hit_trk != sel + 1u) {
        stage.hit_trk = (uint8_t)(sel + 1u);
        memset(stage.hit_t, 0, sizeof stage.hit_t);
    }
    for (l = 0; l < NLANE; l++)
        stage.hit_t[l] = (f[sel] >> l) & 1u ? 10u : stage.hit_t[l] ? stage.hit_t[l] - 1u : 0u;
}

/* ------------------------------------------------------ the columns --- */
/* track k's sound as a list entry (browse.c cur_entry, which reads the selected track) */
static void stage_entry(uint32_t k, uint32_t *src, uint32_t *kk)
{
    uint8_t s = song.sel;
    song.sel = (uint8_t)k;
    cur_entry(src, kk);
    song.sel = s;
}
/* column k's 4 x 4 steps (the bar playing): hits in the track's colour, the playhead larger in text, the rest in line;
 * a canvas of 50 x ST_GRID_H at the column's (2, ST_GRID_Y), clear of the level's ring under it */

/* the BG around the columns and the panel (a full redraw: the canvases cover the rest) */
static void stage_frame(void)
{
    uint32_t k;
    for (k = 0; k <= NTRK; k++) {                       /* left of each column, right of the last */
        uint32_t x0 = k ? (uint32_t)(CARD_X(k - 1u) + CARD_W) : 0u, x1 = k < NTRK ? (uint32_t)CARD_X(k) : 240u;
        lcd_fill(x0, ST_COL_Y, x1 - x0, ST_COL_H, T_BG);
    }
    lcd_fill(0, ST_COL_Y + ST_COL_H, 240, ST_PANEL_Y - ST_COL_Y - ST_COL_H, T_BG);
    lcd_fill(0, ST_PANEL_Y + ST_PANEL_H, 240, 240u - ST_PANEL_Y - ST_PANEL_H, T_BG);
}
