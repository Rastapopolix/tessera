/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Melodee UI drawing: the header, the four knob cards, the footer (steps + engine / preset / page)
 * and the frame; the panel between the cards and the footer is ui_graph.c. The layout: SURF cards and panels on
 * BG, rounded corners, no rules, colours from the theme tokens only (gfx.c T_*); THEME is the selected track's
 * colour (labels, gauges, curves), values in TEXT. Type: Chakra Petch, S (12 px) labels, M (15 px) values and the header,
 * L (26 px) big numerals. A card value too wide for M is set in S; free text (names, messages) is ellipsised. */
static void draw_menu(void);
static int name_on(void);                              /* NAME (ui_name.c) */
static void name_draw(void);
static int new_on(void);                               /* NEW SONG (ui_new.c) */
static void new_draw(void);

/* --------------------------------------------------------- drawing --- */
#define COL_W CARD_W                                  /* a card: 57 x 44 at x 3 + 59 c, y 28 */
#define COL_H CARD_H

static int32_t batt_level(void)                         /* thresholds 531 / 561 / 591 on ADC ch3 */
{
    return song.batt_raw >= 591 ? 3 : song.batt_raw >= 561 ? 2 : song.batt_raw >= 531 ? 1 : 0;
}
/* external power: a computer (the USB device configured), or 5 V at the AC79's LDO5V input (P33 0xA1 bit 5, as main.c
 * read it: a hub, a charger) */
static int batt_ext(void)
{
    return (usb.config && !usb.suspended) || (song.pwr[0] & 0x20u);
}
/* 4 means external power (a steady bolt inside the battery), otherwise its level. */
static int32_t batt_shown(void)
{
    if (batt_ext())
        return 4;
    return batt_level();
}
/* the Mono header's battery: -1 none, 0..3 its level, 4 + the level on external power (solid, a bolt in it). MENU
 * BATTERY OFF hides it, except when it runs low (a bar or none, on the battery) */
static int32_t batt_head(void)
{
#if TESS_HAS_BATTERY
    int32_t lvl = batt_level();
    if (batt_ext())
        return settings_batt_off ? -1 : 4 + lvl;
    return lvl <= 1 || !settings_batt_off ? lvl : -1;
#else
    return -1;                                          /* (no battery on this target: never shown) */
#endif
}

/* REC: filled, the selected track ready/recording; outlined, waiting or another track armed. */

/* the header (docs/design, 18 px): at the left a chip in the track's colour naming where you are (Stage: the engine;
 * a page: its title), then the page's dots, or a message in their place (a layer: its name); at the right the BPM
 * (x 208..234), the transport left of it (a song playing: its disc), then leftward the REC mark (filled: the selected
 * track armed; a ring: another one), the octave shift ("+2"), the song's row and a battery glyph only while it runs low. Which track: Stage's
 * columns, the pages' sound bar (pv_sound: its numeral) */
static uint32_t page_sheet(void);                       /* ui_popup.c */
static void list_words(char *d, const char *label, uint32_t n);   /* ui_list.c */
static int sec_on(void);                                /* ui_sections.c */
static uint32_t sec_of(uint32_t i);
static void sec_chip(uint32_t i, char *b, uint32_t n);
static int sec_map_on(void);
static void sound_name(const track_t *t, char *b);
static int ptc_on(void);                                /* ui_patterns.c */
static void head_chip_text(char *b)
{
    const page_t *pg = cur_page();
    uint32_t e = TSEL->eng_req % NENGINES;
    if (new_on()) {                                     /* NEW SONG */
        str_cpy(b, "NEW SONG", 16);
    } else if (ptc_on()) {                              /* PATTERNS' Copy to: "copy 3 to 5" */
        str_cpy(b, "copy 1 to 1", 16);
        b[5] = (char)('1' + ui.ptc_src % NPAT);
        b[10] = (char)('1' + ui.ptc_dst % NPAT);
    } else if (ui.home) {                               /* Stage: the engine (a kit: its name, "909 KIT") */
        if (browse_pending()) { uint32_t kk, s = browse_shown(&kk); e = src_engine(s, kk); }
        if (TESSERA_MIDI_ONLY) sound_name(TSEL, b);   /* (Tessera MIDI: the track's channel) */
        else if (ENGINES[eng_idx(e)] == &ENG_DRUM && !browse_pending()) sound_name(TSEL, b);
        else str_cpy(b, ENGINES[eng_idx(e)]->name, 16);
    } else if (sec_map_on()) {                          /* the map: the engine */
        str_cpy(b, ENGINES[e]->name, 16);
    } else if (pg->graph == GR_ROLL && grid_on()) {     /* the drum grid */
        str_cpy(b, "STEP", 16);
    } else if (pg->graph == GR_FMEG) {                  /* FM6's EG RATE / LVL: "OP3 EG" */
        str_cpy(b, "OP1 EG", 16);
        b[2] = (char)('1' + fm6_opsel % 6u);
    } else if (pg->scope != SC_ENGINE && sec_on()) {   /* an engine in sections: the page's name in its section */
        sec_chip(ui.page, b, 16);
    } else {
        const char *t = pg->scope == SC_ENGINE ? ENGINES[e]->page_title[pg->id[0] != P_E0] : pg->title;
        str_cpy(b, t, 16);
    }
}
/* the page's place in its family: n pages, the page the k-th (an engine in sections: the section's pages) */
static void mo_dhead(const char *chip, const char *msg, int32_t bat);
static uint32_t mo_hold_sig(void);                     /* (OCT+ held: the sheet it opens) */
static uint32_t mo_beat(void);                         /* (PLAY's triangle: the beat) */
static void mo_list_rows(uint32_t n, uint32_t row, uint32_t first, uint32_t vis);
static int list_text(uint32_t r, char *lb, char *v, uint16_t *vc);   /* a list row's texts (ui_list.c) */
static void mo_sound(const char *en, const char *nm);
static void mo_scale_pic(int32_t y, int32_t h);
#if TESSERA_MIDI_ONLY
static void mo_voice_pic(int32_t y, int32_t h, uint32_t row);
#endif
static void mo_confirm(const char *a, const char *b);
static void mo_strip(uint32_t k, const char *nm, uint32_t lvl, int32_t pan, uint32_t flags, int32_t meter);
static void mo_mixer_foot(void);                      /* (ui_mono.c: MIXER's legend and tabs) */
#if TESS_SCR_COUNT > 1
static void mo_inspect(uint32_t k, int32_t meter);     /* (ui_mono.c: MIXER as the selected track's inspector) */
#endif
static void mo_cu_row(uint32_t n, const cord_t *c, int sel, int on);
static void mo_cu_bar(const cord_t *c, int32_t s, int32_t ox);
static void mo_cu_led(uint32_t lv, int32_t ox);
static void mo_scope(int32_t top, int32_t h, int32_t tk, int across);
static void mo_chip(uint32_t c, const char *val, const char *unit, uint16_t vc, int hot, int32_t y);
static void mo_strip_col(uint32_t c, const char *label, const char *val, uint16_t vc, int hot, int32_t y);
static int foot_tabs_on(void);
static int32_t mo_tw(const char *s);
static int32_t mo_text(const char *s, int32_t x, int32_t y, uint16_t c);
static void mo_textc(const char *s, int32_t cx, int32_t y, uint16_t c);
static void mo_inv(const char *s, int32_t x, int32_t y);
static void mo_ascii(char *d, const char *s, uint32_t n);
static void mo_help(const char *name, const char *val, const char *text);
static void mo_browser(uint32_t cur, uint32_t total);
static void mo_patterns(void);
static void mo_song(void);
static void mo_grid_panel(void);
static void mo_scales(uint32_t scale, uint32_t total, uint32_t rank, uint32_t fav);
static void mo_slot_card(const char *tag, const char *nm, int used, const char *d, int boot, int32_t y);
static void mo_foot_line(void);
static void mo_head(void);
static int mo_page_chrome(void);                       /* (ui_mono.c: a slot or list page) */
static void mo_slot_sound(void);
static void mo_slot_row(const char *tag, const char *nm, int used, int boot, int mark, int32_t y, int32_t ty, int32_t th);
static void mo_msc(void);
static void mo_smap(uint32_t cur);
static void draw_head(void)
{
    char b[16], chip[16];
    int32_t bat = batt_head();
    uint32_t low = !batt_ext() && batt_level() <= 1, msg = ui.msg_t || ui.layer;
    uint32_t sig, moved = 0;
    int16_t bpm = song.g[G_BPM];                        /* (read once: what is noted is what is drawn) */
    head_chip_text(chip);
    sig = (uint32_t)seq_erase_active(TSEL) * 8191u + (uint32_t)song.playing * 3u + song.rec * 5u + song.rec_wait * 65537u + (uint32_t)(song.octave + 8) * 11u +
          song.sel * 13131u + (msg ? str_hash(7u, ui.msg_t ? ui.msg : layer_head()) : str_hash(5u, chip)) +
          (ui.bpm_t != 0) * 31u + low * 7777u + (uint32_t)(bat + 1) * 2147483647u + (chain.running ? (chain.row + 1u) * 104729u : 0u) + ux.gen * 977u +
          (ui.home ? 0u : ui.page * 2654435761u) + page_sheet() * 524287u + (uint32_t)gen_layer_on() * 40503u;
    sig += mo_hold_sig() * 7919u + mo_beat() * 15485863u;   /* (OCT+ held: the sheet's line filling; the beat) */
    if (bpm != ui.bpm_drawn) {
        ui.bpm_drawn = bpm;
        moved = 1;
    }
    fmt_int(b, bpm);
    if (!ui.force && sig == ui.head_sig) {
        if (!moved)
            return;                                     /* (Mono: the tempo snaps, drawn with the header) */
    }
    ui.head_sig = sig;
    if (mo_page_chrome()) {                             /* a slot or list page: the page's own header, as the pages
                                                         * beside it in its family (Theo, 2026-11-24) */
        cv_begin(240, H_HEAD + 2, T_BG);
        mo_head();
        cv_blit(0, 0);
        return;
    }
    mo_dhead(chip, seq_erase_active(TSEL) ? "ERASING" : msg ? (ui.msg_t ? ui.msg : layer_head()) : 0, bat);
}
/* full redraw: the strips (header, cards, panel, footer; Stage: its panel and lanes) cover the rest; only the BG
 * between them is filled */
static void stage_frame(void);
static void draw_frame(int stage)
{
    uint32_t i;
    lcd_fill(0, H_HEAD, 240, Y_LABEL - H_HEAD, T_BG);
    lcd_fill(0, Y_SEP_END, 240, Y_GRAPH - Y_SEP_END, T_BG);
    if (stage)
        stage_frame();
    else
        lcd_fill(0, Y_GRAPH + H_GRAPH, 240, Y_FOOT - Y_GRAPH - H_GRAPH, T_BG);
    lcd_fill(0, Y_LABEL, (uint32_t)CARD_X(0), CARD_H, T_BG);
    for (i = 0; i < 4u; i++)                            /* right of each card */
        lcd_fill((uint32_t)(CARD_X(i) + CARD_W), Y_LABEL, i < 3u ? (uint32_t)(CARD_X(i + 1u) - CARD_X(i) - CARD_W) :
                 240u - (uint32_t)(CARD_X(i) + CARD_W), CARD_H, T_BG);
}

/* one card = one knob: LABEL (THEME) / value unit / gauge on a SURF card, redrawn only when it changed.
 * The value is M, or S when M is too wide (engine names, long ENUMs); the unit S after it. The gauge is
 * a 3 px rounded bar: LINE track, THEME fill. The knob just turned (hot): the card outlined in THEME, the label
 * and value in the accent. ratio: 0..1000 for the gauge, -1 = no gauge. icon: ICON_* (icons.c), ICON_AUTO = by label;
 * a label too long to share the card with its icon goes without it.
 * vc: the value's colour (T_THEME, T_DIM inactive, T_ACCENT the knob just turned) */
enum { CS_CARD, CS_STRIP, CS_RING, CS_FADER, CS_CHIP, CS_CAPTURE };   /* how draw_column draws a knob (ui_pages.c;
                                                                      * CS_CAPTURE: kept for a list's rows, ui_list.c) */
static void list_capture(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc);
static uint8_t col_style;                               /* (ui_pages.c pv_column) */
static uint8_t col_quiet;                               /* the next card's value is an aside (ROLL's seed): 9 px, mid */
static uint16_t col_pid = PID_NONE;                     /* the next card's parameter, for its live mark: col_mods */
static int16_t pv_live = -1;                            /* (draw_column to the redesign's rings, ui_pages.c pv_ring) */
/* the next card shows parameter pid of the selected track: with mods on it, draw_column marks on its gauge where they
 * move it now (cord.c cord_moves), as it moves */
static void col_mods(uint32_t pid) { col_pid = (uint16_t)pid; }
static void draw_column(uint32_t c0, const char *label, const char *val, const char *unit, uint16_t vc,
                        int32_t ratio, uint32_t icon);
/* a TX_* setting's card: its label and named value (pid.c's; mods: its live mods marked), lit or dim */
static void col_names(uint32_t c, uint32_t x, int mods, uint32_t v, int on)
{
    const param_desc_t *d = &TX_DESC[x];
    v %= (uint32_t)d->max + 1u;
    if (mods) col_mods(PID_TESS(x));
    draw_column(c, d->label, d->names[v], "", on ? VAL(c) : T_DIM, (int32_t)v * 1000 / d->max, ICON_AUTO);
}
/* GEN's first card: the generator's name (pid.c's MODE names) */
static void col_mode(uint32_t m) { draw_column(0, "MODE", TX_N_MODE[m], "", VAL(0u), (int32_t)gen_arc(m), ICON_AUTO); }
/* a number's card (pid: its live mods, PID_NONE none), lit */
static void col_int(uint32_t c, uint32_t pid, const char *label, int32_t v, const char *unit, int32_t ratio)
{
    char b[12];
    fmt_int(b, v);
    col_mods(pid);
    draw_column(c, label, b, unit, VAL(c), ratio, ICON_AUTO);
}
/* a 0..100 % card (pid: its live mods, PID_NONE none), lit or dim */
static void col_pct(uint32_t c, uint32_t pid, const char *label, uint32_t v, int on)
{
    char b[8];
    fmt_int(b, (int32_t)v);
    col_mods(pid);
    draw_column(c, label, b, "%", on ? VAL(c) : T_DIM, (int32_t)v * 10, ICON_AUTO);
}
static void pv_column(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc, int32_t ratio,
                      int hot);
static void cu_columns(void);                           /* CORDS (ui_cords.c) */
static void mx_columns(void);                           /* MATRIX (ui_matrix.c) */
static uint8_t mo_on;                                   /* a Mono page being drawn: its knobs to mo_capture (ui_mono.c) */
static void mo_capture(uint32_t c, const char *label, const char *val, const char *unit, uint16_t vc, int32_t ratio,
                       int hot);
static void mo_wait(uint32_t c);
static void mo_live(uint32_t c, int32_t live);
static uint8_t col_sh;                                  /* the cards drawn this many to the right (a GEN engine's OCT- layer
                                                         * behind RANDOM, pr_draw); past the fourth: none */
static void draw_column(uint32_t c0, const char *label, const char *val, const char *unit, uint16_t vc,
                        int32_t ratio, uint32_t icon)
{
    uint32_t c = c0 + col_sh;
    char key[48];
    int hot = c == ui.hot_col && ui.hot_t, snap;
    uint8_t sig;
    int32_t uw, room = COL_W - 10;
    const aafont_t *vf = &AF_M;
    uint32_t n;
    int32_t live = -1, sh;
    int quiet = col_quiet;
    col_quiet = 0;
    if (col_pid != PID_NONE && ratio >= 0 && cord_moves(col_pid, song.sel, &sh))   /* the mods on it, now */
        live = clamp(ratio + sh * 1000 / 32768, 0, 1000);
    col_pid = PID_NONE;
    if (c > 3u) {
        fmt_named = 0;
        return;
    }
    if (mo_on) {                                        /* Mono: the knob's texts to its dial (ui_mono.c) */
        mo_capture(c, label, val, unit, vc, ratio, hot);
        mo_live(c, live);
        fmt_named = 0;
        return;
    }
    if (col_style == CS_CAPTURE) {                      /* a list's row (ui_list.c) */
        list_capture(c, label, val, unit, vc);
        fmt_named = 0;
        return;
    }
    fmt_named = 0;                                      /* (params.c: a name, for this card only) */
    if (quiet)
        vf = &AF_X, vc = T_MID;
    if (str_eq(unit, label))
        unit = "";                                      /* "BPM 124 BPM", "USB OFF USB": the label says it */
    if (icon == ICON_AUTO)
        icon = icon_for_label(label);
    str_cpy(key, label, 12);                            /* cache key: texts + colour + gauge */
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), val, 14);
    str_cpy(key + str_len(key), "|", 2);
    str_cpy(key + str_len(key), unit, 8);
    n = str_len(key);
    /* every RGB565 bit: status colours can change with identical text */
    key[n] = (char)('A' + (vc & 15u));
    key[n + 1] = (char)('A' + ((vc >> 4) & 15u));
    key[n + 2] = (char)('A' + ((vc >> 8) & 15u));
    key[n + 3] = (char)('A' + (vc >> 12));
    key[n + 4] = (char)(' ' + (ratio < 0 ? 0 : 1 + ratio / 20));
    key[n + 5] = (char)(icon == ICON_NONE ? '~' : '!' + icon % 90u);
    key[n + 6] = (char)('0' + hot);
    key[n + 7] = (char)(' ' + (live < 0 ? 0 : 1 + live * 44 / 1000));   /* (the live mark: to the pixel) */
    key[n + 8] = 0;
    uw = unit[0] ? text_w(&AF_X, unit) + 2 : 0;
    if (text_w(vf, val) + uw > room)
        vf = &AF_S;
    if (text_w(vf, val) + uw > room)                    /* ("HARM MIN"): 9 px before it is cut */
        vf = &AF_X;
    if (uw && text_w(vf, val) + uw > room)              /* ("369 /439"): the value keeps its digits, the unit goes */
        unit = "", uw = 0;
    sig = (uint8_t)str_hash(str_hash(song.sel + TSEL->eng_req * 4u + ux.gen * 64u, label), unit);
    snap = ui.force || sig != ui.col_sig[c];            /* what the value is of: label, unit, track, engine, palette */
    if (!snap && str_eq(key, ui.col[c]))
        return;
    if (col_style != CS_CARD) {                         /* the redesign's pages (ui_pages.c): the cell again */
        ui.col_sig[c] = sig;
        str_cpy(ui.col[c], key, sizeof ui.col[c]);
        pv_live = (int16_t)live;
        pv_column(c, label, val, unit, vc, ratio, hot);
        pv_live = -1;
        return;
    }
    return;                                             /* (Mono: every card goes to mo_capture, a list row or a
                                                         * redesign cell above) */
}

/* an action's column (act_cols): picked, the OCT+ keycap (accent while it would do something); else "--" */
static void draw_act_column(uint32_t c, const char *label, uint16_t vc, uint32_t icon)   /* icon: ICON_AUTO = by label */
{
    int picked = act_col() == c + 1u;
    draw_column(c, label, picked ? "[OCT+]" : "--", "", picked ? (act_ready() ? T_ACCENT : T_DIM) : vc, -1, icon);
}

/* the sound's name on the track: a user preset or the engine's preset (b holds 16) */
static void sound_name(const track_t *t, char *b)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    b[0] = 0;
#if TESSERA_MIDI_ONLY
    tm_chan_name(t, b);                                 /* (no sound: where its notes go, ui_graph.c) */
    return;
#endif
    if(t->user_native && user_of(t)<USER_NONE)native_name(t->eng_req,user_of(t),b);
    else if (user_of(t) < UP_SLOTS)
        up_name(user_of(t), b);
    else if (fm6_own_name(t, b, 16)) ;
    else if (e->npresets)
        str_cpy(b, eng_preset(e, t->preset % e->npresets)->name, 16);
}

#if MELODEE_UART
#define MIDI_TRS_STATE "ON"                               /* (the input is on; no cable detection) */
#else
#define MIDI_TRS_STATE "OFF"
#endif
/* SYSTEM's MIDI column: input trs (0 USB, 1 TRS) received something in the last 250 ms (both inputs always play;
 * KNOB 1 only picks the one shown). Sampled whenever the column draws */
static int midi_rx_recent(uint32_t trs)
{
    static uint32_t last[2], at[2];
    static uint8_t seen[2];
#if MELODEE_UART
    uint32_t n = trs ? um.bytes : usb.rx_pkts;
#else
    uint32_t n = trs ? 0u : usb.rx_pkts;
#endif
    if (n != last[trs & 1u]) {
        last[trs & 1u] = n;
        at[trs & 1u] = fm1_ms;
        seen[trs & 1u] = 1;
    }
    return seen[trs & 1u] && fm1_ms - at[trs & 1u] < 250u;
}

#include "ui_sections.c"                                /* the EDIT pages in sections, the map */
#include "ui_stage.c"                                   /* Stage (HOME) */
#include "ui_browser.c"                                 /* SAVE > PRESETS, the sound browser */
#include "ui_patterns.c"                                /* SEQ > PATTERNS, SEQ > SONG */
/* the OCT- layer's columns (the key grammar, M3): KNOB 1 RANDOM (NEW >, BACK < with values kept); CHORD on GEN: KNOB 2
 * STRUM, KNOB 3 its DIR (dim while OFF; seq_strum.c), KNOB 4 OCT. 0: the page's own layer draws KNOB 2-4 (TWEAK's; a GEN
 * engine's, its cards one to the right, col_sh); 1 drawn */
static int pr_draw(void)
{
    uint32_t tr = song.sel, c = 1;
    draw_column(0, "RANDOM", pr_gen_track(tr) && pr_back_ok(tr) ? "BACK <" : "NEW >", "", pr_gen_track(tr) ? VAL(0u) : T_DIM,
                -1, ICON_AUTO);
    if (ch_st_layer_on()) {
        char v[8];
        uint32_t sm = tessera.ch_strum[tr], sd = tessera.ch_sdir[tr] % TESS_STR_DIRS;
        fmt_int(v, (int32_t)sm);
        col_mods(PID_TESS(TX_CH_STRUM));
        draw_column(1, "STRUM", sm ? v : "OFF", sm ? "ms" : "", VAL(1u),     /* (the bar by detent: the fine low end shows) */
                    (int32_t)(tess_strum_detent(sm) * 1000u / TESS_STRUM_DETENTS), ICON_AUTO);
        col_names(2, TX_CH_SDIR, 1, sd, sm != 0);
        int32_t o = tessera_chord(tr)->oct;
        v[0] = o > 0 ? '+' : o < 0 ? '-' : '0';
        v[1] = o ? (char)('0' + (o < 0 ? -o : o)) : 0;
        v[2] = 0;
        col_mods(PID_TESS(TX_CH_OCT));
        draw_column(3, "OCT", v, "", VAL(3u), (o + 2) * 1000 / 4, ICON_AUTO);
        return 1;
    }
    if (tw_layer_on())
        return 0;
    if (quad_cols_on() || cs_layer_on() || gr_layer_on() || an_layer_on() || sd_layer_on()) {
        col_sh = 1;
        return 0;
    }
    for (; c < 4u; c++) draw_column(c, "", "", "", T_DIM, -1, ICON_NONE);
    return 1;
}
static void draw_columns_(void)
{
    if (ui.home)                                        /* Stage: its knobs drop in when turned (ui_stage.c stage_knobs);
                                                         * the page left (DRUM SOUND ..) draws none under them */
        return;
    if(cur_page()->scope==SC_DRUM){
        char v[12];uint32_t sound=ui.drum_sound%drum_sound_count(TSEL);const int8_t *c=drum_patch[song.sel].c[sound];
        draw_column(0,"DRUM",drum_sound_name(TSEL,sound),"",VAL(0u),-1,ICON_AUTO);
        if(cur_page()->id[1]==4){fmt_int(v,127-c[3]);draw_column(1,"LEVEL",v,"",VAL(1u),-1,ICON_AUTO);draw_column(2,"","","",T_THEME,-1,ICON_NONE);draw_column(3,"","","",T_THEME,-1,ICON_NONE);return;}
        fmt_int(v,c[0]);draw_column(1,"TUNE",v,"ST",VAL(1u),-1,ICON_PITCH);
        fmt_int(v,c[1]+64);draw_column(2,"DECAY",v,"",VAL(2u),-1,ICON_GATE);
        fmt_int(v,c[2]+64);draw_column(3,(drum_is909(TSEL)?drum_character(sound):drum_issid(TSEL)?"SNAP":sound==D9_SD?"SNAPPY":"TONE"),v,"",VAL(3u),-1,ICON_AUTO);return;
    }
    if(cur_page()->scope==SC_DRUMHIT){
        char v[12];uint32_t i=drum_hit_selected();const recorded_note_t *r=i<RECORD_MAX?&recording[i]:0;
        fmt_int(v,ui.cursor+1);draw_column(0,"STEP",v,"",VAL(0u),-1,ICON_AUTO);
        draw_column(1,"DRUM",drum_sound_name(TSEL,ui.drum_sound%drum_sound_count(TSEL)),"",VAL(1u),-1,ICON_AUTO);
        fmt_int(v,r?r->pitch:0);draw_column(2,"PITCH",v,"ST",VAL(2u),-1,ICON_PITCH);
        if(r && REC_HITLEN(*r)){uint32_t x=((uint32_t)r->duration*(1u<<REC_EXP(*r))*100u+RECORD_UNIT/2)/RECORD_UNIT;fmt_int(v,x/100);str_cpy(v+str_len(v),".",2);if(x%100<10)str_cpy(v+str_len(v),"0",2);fmt_int(v+str_len(v),x%100);}
        else str_cpy(v,"FREE",sizeof v);
        draw_column(3,"LENGTH",v,"",VAL(3u),-1,ICON_GATE);return;
    }
    if (pr_layer_on() && pr_draw())                     /* GEN, TWEAK, OCT- held: RANDOM (page_random.c) and the layer */
        return;

    uint32_t c;
    char val[12];
    const char *unit;
#if TESS_SCR_COUNT > 1
    if (mix_inspect()) {                                /* MIXER as the inspector: the selected track's */
        static const char *const NM[4] = {"LEVEL", "PAN", "SEND 1", "SEND 2"};
        for (c = 0; c < 4u; c++) {
            uint32_t i = MIX_ID[c];
            param_format(&TP[i], TSEL->p[i], val, &unit);
            draw_column(c, c == 2u && !song.g[G_FXMODE] ? "FX SEND" : NM[c], c == 3u && !song.g[G_FXMODE] ? "--" : val,
                        c == 3u && !song.g[G_FXMODE] ? "" : unit, VAL(c), RATIO(&TP[i], TSEL->p[i]), ICON_AUTO);
        }
        return;
    }
#endif
    if (cur_page()->scope == SC_TRK) {                 /* MIXER: KNOB k track k's LEVEL, OCT- held its PAN */
        static const char *const NAME[2][4] = {{"T1 LVL", "T2 LVL", "T3 LVL", "T4 LVL"}, {"T1 PAN", "T2 PAN", "T3 PAN", "T4 PAN"}};
        uint32_t pan = (uint32_t)oct_dn_only();
        for (c = 0; c < 4u; c++) {
            const track_t *t = &trk[c];
            if (pan) {
                param_format(&TP[P_PAN], t->p[P_PAN], val, &unit);
                draw_column(c, NAME[1][c], val, unit, VAL(c), RATIO(&TP[P_PAN], t->p[P_PAN]), param_icon(&TP[P_PAN], t->p[P_PAN]));
            } else {
                uint32_t lvl = trk_level(c);
                param_format(&TP[P_LEVEL], (int32_t)lvl, val, &unit);   /* (0: OFF) */
                draw_column(c, NAME[0][c], val, unit, lvl && !t->p[P_MUTE] ? VAL(c) : T_DIM, (int32_t)lvl * 1000 / 127, ICON_AUTO);
            }
        }
        return;
    }
    if (cur_page()->graph == GR_SCALE_PICKER) {
        uint32_t scale = scale_picker_selected();
        draw_column(0, "FAMILY", scale_family_short(ui.scale_family), "", VAL(0u), -1, ICON_X_FOLDER);
        draw_column(1, "SCALE", scale_pick_name(scale), "", VAL(1u), -1, ICON_NONE);
        param_format(&TP[P_ROOT], TSEL->p[P_ROOT], val, &unit);
        draw_column(2, "ROOT", val, unit, VAL(2u), -1, ICON_AUTO);
        param_format(&TP[P_QUANT], TSEL->p[P_QUANT], val, &unit);
        draw_column(3, "QNT", val, unit, VAL(3u), -1, ICON_AUTO);
        return;
    }
#if MELODEE_SLICE
    if (cur_page()->graph == GR_SLICES) {                /* SLICE POS, then SPLIT JOIN (ui_slice.c) */
        uint32_t n = slice_count(), j = slice_sel(), src, div, ok = slice_src(&src, &div) && src;
        char u[8];
        if (j < n) {
            fmt_int(val, (int32_t)j + 1);
            str_cpy(u, "/", 8);
            fmt_int(u + 1, (int32_t)n);
        } else {
            str_cpy(val, n ? "END" : "--", sizeof val);
            u[0] = 0;
        }
        draw_column(0, "SLICE", val, u, VAL(0u), -1, ICON_SLICE);
        slice_time(val, slice_mark(j));
        draw_column(1, "POS", val, "S", ok ? VAL(1u) : T_DIM, -1, ICON_AUTO);
        draw_act_column(2, "SPLIT", ok ? T_THEME : T_DIM, ICON_AUTO);
        draw_act_column(3, "JOIN", ok ? T_THEME : T_DIM, ICON_AUTO);
        return;
    }
#endif
    if (cur_page()->graph == GR_FORM) {
        uint32_t tr = song.sel;
        const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
        if (fm_layer_on()) {                            /* a generator's FORM, OCT- held: DEVELOP (lit with a FORM on) */
            col_pct(0, PID_TESS(TX_FM_DEVELOP), "DEVLP", tessera.fm_dev[tr], ev->form || fc_follows(tr));
            {                                           /* (the CHAIN's FOLLOW / OWN and SKIP: lit with its FORM on) */
                int32_t own = tessera_param_get(tr, TX_FC_FOLLOW);
                draw_column(1, "CHAIN", own ? "OWN" : "FOLLOW", "", tessera.fc_form ? VAL(1u) : T_DIM, own * 1000, ICON_AUTO);
                col_pct(2, PID_NONE, "SKIP", tessera.fc_skip[tr], tessera.fc_form && !own);
            }
            draw_column(3, "ROLE", ET_ROLE_NAME[tessera.et_role[tr] % ET_ROLES], "", tessera.et_amount ? VAL(3u) : T_DIM,
                        (int32_t)tessera.et_role[tr] * 200, ICON_AUTO);   /* (Entries' ROLE: lit with ENTRIES on) */
            return;
        }
        draw_column(0, "FORM", tessera_form_name(ev->form), "", VAL(0u), (int32_t)ev->form * 1000 / 6, ICON_AUTO);
        col_pct(1, PID_TESS(TX_FM_CONTRAST), "CONTR", ev->contrast, 1);
        draw_column(2, "CLEAR", "TURN", "", VAL(2u), -1, ICON_AUTO);
        {
            char w3[16];
            int32_t fl = ev->flourish;
            if (!fl) str_cpy(w3, "OFF", sizeof w3);
            else { w3[0] = fl < 0 ? '-' : '+'; fmt_int(w3 + 1, (uint32_t)(fl < 0 ? -fl : fl)); }
            draw_column(3, "FLRSH", w3, fl ? "st" : "", VAL(3u), (fl + 12) * 1000 / 24, ICON_AUTO);
        }
        return;
    }
    if (cur_page()->graph == GR_TWEAK) {
        uint32_t tr = song.sel;
        const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
        char w0[16], w3[8];
        int32_t sh = ev->shift;
        w0[0] = sh < 0 ? '-' : '+';
        fmt_int(w0 + 1, (uint32_t)(sh < 0 ? -sh : sh));
        if (ev->follow) {                               /* (a HOLD set under OCT-: shown as T3H2) */
            uint32_t h = tr < TESSERA_TRACKS ? tessera.follow_hold[tr] : 0u;
            w3[0] = 'T'; w3[1] = (char)('0' + ev->follow); w3[2] = 0;
            if (h) { w3[2] = 'H'; w3[3] = (char)('0' + h); w3[4] = 0; }
        }
        else str_cpy(w3, "OFF", sizeof w3);
        if (tw_layer_on()) {                            /* OCT- held: FOLLOW's HOW, RHYTHM, HOLD (lit while following;
                                                         * KNOB 1 RANDOM, pr_draw) */
            uint32_t h = tessera.follow_hold[tr], fh = tessera.follow_how[tr] % TESS_FH_COUNT;
            uint32_t fr = tessera.follow_rhy[tr] % TESS_FR_COUNT;
            char w4[4] = {'T', (char)('0' + h), 0, 0};
            col_names(1, TX_TW_FHOW, 0, fh, ev->follow != 0);
            col_names(2, TX_TW_FRHY, 0, fr, ev->follow != 0);
            draw_column(3, "HOLD", h ? w4 : "OFF", "", ev->follow ? VAL(3u) : T_DIM, (int32_t)h * 1000 / TESSERA_TRACKS,
                        ICON_AUTO);
            return;
        }
        if (tr < TESSERA_TRACKS && tessera.mode[tr] == TESS_ENG_OFF) {   /* (a STEP track: HUMAN alone; ARP: SHIFT too) */
            if (seqm_get(tr) == 1u) {
                col_mods(PID_TESS(TX_TW_SHIFT));
                draw_column(0, "SHIFT", w0, "st", VAL(0u), (sh + 24) * 1000 / 48, ICON_AUTO);
            } else
            draw_column(0, "SHIFT", "--", "", T_DIM, -1, ICON_NONE);
            draw_column(1, "DROP", "--", "", T_DIM, -1, ICON_NONE);
            col_pct(2, PID_TESS(TX_TW_HUMAN), "HUMAN", ev->human, 1);
            draw_column(3, "FOLLOW", "--", "", T_DIM, -1, ICON_NONE);
            return;
        }
        col_mods(PID_TESS(TX_TW_SHIFT));
        draw_column(0, "SHIFT", w0, ev->follow ? "deg" : "st", VAL(0u), (sh + 24) * 1000 / 48, ICON_AUTO);   /* (following: scale degrees) */
        col_pct(1, PID_TESS(TX_TW_DROP), "DROP", ev->drop, 1);
        col_pct(2, PID_TESS(TX_TW_HUMAN), "HUMAN", ev->human, 1);
        draw_column(3, "FOLLOW", w3, "", VAL(3u), (int32_t)ev->follow * 1000 / TESSERA_TRACKS, ICON_AUTO);
        return;
    }
    if (cur_page()->graph == GR_ORGANIC) {
        uint32_t tr = song.sel < TESSERA_TRACKS ? song.sel : 0u;
        char w0[8], w1[8];
        fmt_int(w0, tessera.org_speed[tr]);
        fmt_int(w1, tessera.org_rate[tr]);
        draw_column(0, "SPEED", w0, "", VAL(0u), (int32_t)tessera.org_speed[tr] * 10, ICON_AUTO);   /* SLOTH's */
        draw_column(1, "RATE", w1, "", VAL(1u), (int32_t)tessera.org_rate[tr] * 10, ICON_AUTO);    /* OCHD's */
        draw_column(2, "", "", "", T_DIM, -1, ICON_NONE);
        draw_column(3, "", "", "", T_DIM, -1, ICON_NONE);
        return;
    }
#if TESS_INPUT
    if (cur_page()->graph == GR_INPUT) {                 /* INPUT (cord.c): the selected track's LEVEL and FROM */
        static const char *const FROM[TESS_IN_SRCS] = {"L+R", "L", "R"};
        uint32_t tr = song.sel < TESSERA_TRACKS ? song.sel : 0u, v = tessera.in_lvl[tr];
        char w0[8];
        fmt_int(w0, v);
        draw_column(0, "LEVEL", v ? w0 : "OFF", "", VAL(0u), (int32_t)v * 1000 / 127, ICON_AUTO);
        draw_column(1, "FROM", FROM[tessera.in_src[tr] % TESS_IN_SRCS], "", v ? VAL(1u) : T_DIM,
                    (int32_t)(tessera.in_src[tr] % TESS_IN_SRCS) * 500, ICON_AUTO);
        draw_column(2, "", "", "", T_DIM, -1, ICON_NONE);
        draw_column(3, "", "", "", T_DIM, -1, ICON_NONE);
        return;
    }
#endif
#if TESS_BREATH
    if (cur_page()->graph == GR_BREATH) {                /* BREATH (cord.c br_src): LEN, IN, HOLD, DEPTH */
        static const char *const LEN[TESS_BR_LENS] = {"OFF", "4 BAR", "8 BAR", "16 BAR", "32 BAR", "64 BAR"};
        static const char *const DEP[TESS_BR_DEPTHS] = {"FIXED", "ENERGY", "PIECE"};
        uint32_t n = tessera.bre_len % TESS_BR_LENS;
        char w1[8], w2[8];
        fmt_int(w1, tessera.bre_in);
        fmt_int(w2, tessera.bre_hold);
        draw_column(0, "LEN", LEN[n], "", VAL(0u), (int32_t)n * 1000 / (TESS_BR_LENS - 1u), ICON_AUTO);
        draw_column(1, "IN", w1, "%", n ? VAL(1u) : T_DIM,
                    ((int32_t)tessera.bre_in - (int32_t)TESS_BR_IN0) * 1000 / (int32_t)(TESS_BR_IN1 - TESS_BR_IN0), ICON_AUTO);
        draw_column(2, "HOLD", w2, "%", n ? VAL(2u) : T_DIM, (int32_t)tessera.bre_hold * 10, ICON_AUTO);
        draw_column(3, "DEPTH", DEP[tessera.bre_depth % TESS_BR_DEPTHS], "", n ? VAL(3u) : T_DIM,
                    (int32_t)(tessera.bre_depth % TESS_BR_DEPTHS) * 500, ICON_AUTO);
        return;
    }
#endif
#if TESS_STAGES
    if (cur_page()->graph == GR_STAGES) {                /* STAGES (cord.c): how many, EVERY, the stage shown, its value */
        static const char *const EV[TESS_STG_EVN] = {"1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BAR", "4 BAR"};
        uint32_t n = tessera.stg_n, s = tessera.stg_sel % TESS_STG_N, v = tessera.stg_val[s];
        char w0[8], w2[8], w3[8];
        fmt_int(w0, n);
        fmt_int(w2, s + 1u);
        fmt_int(w3, v);
        draw_column(0, "STAGES", n ? w0 : "OFF", "", VAL(0u), n ? (int32_t)n * 1000 / TESS_STG_N : 0, ICON_AUTO);
        draw_column(1, "EVERY", EV[tessera.stg_every % TESS_STG_EVN], "", n ? VAL(1u) : T_DIM,
                    (int32_t)(tessera.stg_every % TESS_STG_EVN) * 1000 / (TESS_STG_EVN - 1u), ICON_AUTO);
        draw_column(2, "STAGE", w2, "", n ? VAL(2u) : T_DIM, (int32_t)s * 1000 / (TESS_STG_N - 1u), ICON_AUTO);
        draw_column(3, "VALUE", v == TESS_STG_SKIP ? "SKIP" : w3, "", n ? VAL(3u) : T_DIM,
                    v == TESS_STG_SKIP ? 0 : (int32_t)v * 1000 / 127, ICON_AUTO);
        return;
    }
#endif
    if (cur_page()->graph == GR_KEYLINK) {               /* KEY (SCL's row): KEY LINK, the project's */
        draw_column(0, "KEY", tessera.key_link ? "LINKED" : "OWN", "", VAL(0u), tessera.key_link ? 1000 : 0, ICON_AUTO);
        for (uint32_t k = 0; k < 2u; k++) {             /* (KEY B / C: the CHAIN's sections, form_chain.c; FORM OFF dim) */
            char w[8];
            int32_t v = tessera.fc_key[k];
            midi_tr_text(w, v);
            draw_column(k + 1u, k ? "KEY C" : "KEY B", w, "st", tessera.fc_form ? VAL(k + 1u) : T_DIM, (v + 12) * 1000 / 24, ICON_AUTO);
        }
        draw_column(3, TESSERA_MIDI_ONLY ? "QNT LINK" : "QNT", tessera.qnt_own ? "OWN" : "LINKED", "", VAL(3u),
                    tessera.qnt_own ? 0 : 1000, ICON_AUTO);  /* (Tessera MIDI: not "Quantize" twice in SCL's list) */
        return;
    }
    if (cur_page()->graph == GR_PIECE && piece_layer()) {   /* PIECE, SHAPE USER, OCT- held: KNOB 1 a point, KNOB 2 its
                                                             * level (the point marked on the arc) */
        uint32_t p = pl_pt & 7u;
        col_int(0, PID_NONE, "POINT", (int32_t)((int32_t)p + 1), "", (int32_t)p * 1000 / 7);
        col_pct(1, PID_NONE, "LEVEL", tessera.pl_user[p], 1);
        draw_column(2, "", "", "", T_DIM, -1, ICON_NONE);
        draw_column(3, "", "", "", T_DIM, -1, ICON_NONE);
        return;
    }
    if (cur_page()->graph == GR_PERF || cur_page()->graph == GR_LAND) {   /* PERF: the four MACROs (cord.c CS_MACRO1);
                                                         * LANDSCAPE the same, not drawn (the scene in their place)
                                                         * but turned, said and shown large (ui_mono.c mo_turn) */
        for (uint32_t k = 0; k < 4u; k++) {
            col_pct(k, PID_NONE, cord_src_name(CS_MACRO1 + k), tessera.macro[k], 1);
#if TESSERA_MIDI_ONLY
            if (tm_master_dest() == TMM_MACRO1 + k) {   /* (MASTER KNOB's: marked M) */
                char v[8];
                fmt_int(v, tessera.macro[k]);
                draw_column(k, cord_src_name(CS_MACRO1 + k), v, "M", VAL(k), (int32_t)tessera.macro[k] * 10, ICON_AUTO);
            }
#endif
        }
        return;
    }
    if (cur_page()->graph == GR_PIECE) {                 /* PIECE (planner.c), the project's: LENGTH, SHAPE, PEAK / COUNT, END */
        char w1[8], w3[8];
        uint32_t set = tessera.pl_length != 0u, k3 = (uint32_t)piece_k3();
        fmt_int(w1, PL_MIN[tessera.pl_length % PL_LENGTHS]);
        fmt_int(w3, k3 == 2u ? tessera.pl_count : tessera.pl_peak);
        draw_column(0, "LENGTH", set ? w1 : "FREE", set ? "min" : "", VAL(0u), (int32_t)tessera.pl_length * 1000 / 21, ICON_AUTO);
        draw_column(1, "SHAPE", PL_SHAPE_NAME[tessera.pl_shape % PL_SHAPES], "", set ? VAL(1u) : T_DIM,
                    (int32_t)tessera.pl_shape * 1000 / 9, ICON_AUTO);
        draw_column(2, k3 == 2u ? "COUNT" : "PEAK", k3 ? w3 : "-", k3 == 1u ? "%" : "", set && k3 ? VAL(2u) : T_DIM,
                    k3 == 2u ? ((int32_t)tessera.pl_count - 2) * 1000 / 6 : k3 ? (int32_t)tessera.pl_peak * 10 : -1, ICON_AUTO);
        draw_column(3, "END", PL_END_NAME[tessera.pl_end % PL_ENDS], "", set ? VAL(3u) : T_DIM, (int32_t)tessera.pl_end * (TESSERA_MIDI_ONLY ? 250 : 333), ICON_AUTO);
        return;
    }
#if TESSERA_MIDI_ONLY
    if (cur_page()->graph == GR_ENTRIES && entries_layer_on() && song.sel < TESSERA_TRACKS) {   /* ENTRIES, OCT- held:
                                                                                                  * the selected
                                                                                                  * track's ROLE, A B C */
        static const char *const CELL[4] = {"AUTO", "IN", "OUT", "FADE"};
        static const char *const NM[3] = {"A", "B", "C"};
        uint32_t tr = song.sel;
        draw_column(0, "ROLE", ET_ROLE_NAME[tessera.et_role[tr] % ET_ROLES], "", VAL(0u), (int32_t)tessera.et_role[tr] * 200,
                    ICON_AUTO);
        for (uint32_t s = 0; s < 3u; s++) {
            uint32_t c = tessera.et_grid[s] >> (2u * tr) & 3u, n = entries_parts_n(tr), m = entries_parts_mask(s, tr), i, j = 0;
            char u[10];                                 /* (a drum track: its parts out there, -KS; 8 lanes: -3) */
            if (m) {
                u[j++] = '-';
                if (n == 4u)
                    for (i = 0; i < 4u; i++) { if (m >> i & 1u) u[j++] = "KSHP"[i]; }
                else
                    for (i = 0; i < n; i++) j += m >> i & 1u;
                if (n != 4u) u[1] = (char)('0' + j - 1u), j = 2;
            }
            u[j] = 0;
            draw_column(s + 1u, ep_keys_on() && ep_let % 3u == s ? (const char *)(s == 0 ? "A KEY" : s == 1 ? "B KEY" : "C KEY")
                                                                : NM[s],
                        CELL[c], u, VAL(s + 1u), (int32_t)c * 333, ICON_AUTO);
        }
        return;
    }
#endif
#if TESSERA_TRACKS > 4
    if (cur_page()->graph == GR_MOVES) {                 /* MOVES (entries.c): the letter shown, the CHAIN's PHRASE */
        static const char *const NM[3] = {"A", "B", "C"};
        draw_column(0, "SECTION", NM[mv_let % 3u], "", VAL(0u), (int32_t)(mv_let % 3u) * 500, ICON_AUTO);
        col_pct(1, PID_NONE, "MOVES", tessera.mv_amount, 1);
        col_names(2, TX_MV_STYLE, 0, tessera.mv_style, 1);
        draw_column(3, "DRAW", "TURN", "", VAL(3u), -1, ICON_AUTO);
        return;
    }
#endif
    if (cur_page()->graph == GR_ENTRIES && entries_layer_on()) {   /* ENTRIES, OCT- held: each track's ROLE */
        static const char *const NM[TESSERA_TRACKS] = {"ROLE 1", "ROLE 2", "ROLE 3", "ROLE 4"
#if CORE_TRACKS > 4
                                                       , "ROLE 5", "ROLE 6", "ROLE 7", "ROLE 8"
#endif
                                                       };
        for (uint32_t k = UI_BASE; k < UI_BASE + UI_NT; k++)   /* (8 tracks: the selected track's bank) */
            draw_column(k - UI_BASE, NM[k], ET_ROLE_NAME[tessera.et_role[k] % ET_ROLES], "", VAL(k - UI_BASE),
                        (int32_t)tessera.et_role[k] * 200, ICON_AUTO);
        return;
    }
    if (cur_page()->graph == GR_ENTRIES) {               /* ENTRIES (entries.c), the project's: ENTRIES, DWELL, STYLE, FADE */
        char w1[8], w2[4], w4[4];
        uint32_t on = tessera.et_amount != 0u;
        fmt_int(w1, tessera.et_amount);
        fmt_int(w2, tessera.et_dwell);
        fmt_int(w4, tessera.et_fade);
        draw_column(0, "ENTRIES", on ? w1 : "OFF", on ? "%" : "", VAL(0u), (int32_t)tessera.et_amount * 10, ICON_AUTO);
        draw_column(1, "DWELL", w2, "ph", on ? VAL(1u) : T_DIM, ((int32_t)tessera.et_dwell - 1) * 1000 / 7, ICON_AUTO);
        draw_column(2, "STYLE", tessera.et_style ? "FADE" : "CUT", "", on ? VAL(2u) : T_DIM, (int32_t)tessera.et_style * 1000, ICON_AUTO);
        draw_column(3, "FADE", w4, "bar", on && tessera.et_style ? VAL(3u) : T_DIM, ((int32_t)tessera.et_fade - 1) * 1000 / 3, ICON_AUTO);
        return;
    }
    if (cur_page()->graph == GR_CHAIN && chain_layer_on()) {   /* CHAIN, OCT+ held: each place's REPEAT (past the FORM: dim) */
        uint8_t sq[4];
        uint32_t ps = 0, lf = 0, n = tessera_chain_get(sq, &ps, &lf);
        for (uint32_t k = 0; k < 4u; k++) {
            char nm[8] = {'R', 'E', 'P', ' ', (char)(k < n ? 'A' + sq[k] % 3u : '1' + k), 0}, w[4];
            fmt_int(w, tessera.fc_rep[k]);
            draw_column(k, nm, w, "x", k < n ? VAL(k) : T_DIM, ((int32_t)tessera.fc_rep[k] - 1) * 1000 / 7, ICON_AUTO);
        }
        return;
    }
    if (cur_page()->graph == GR_CHAIN) {                 /* CHAIN (form_chain.c), the project's: FORM, PHRASE, WANDER, now */
        uint8_t sq[4];
        uint32_t ps = 0, lf = 0, n = tessera_chain_get(sq, &ps, &lf);
        char w1[4], w3[4] = {'-', '-', 0, 0};
        fmt_int(w1, fc_bars());
        if (n && song.playing) w3[0] = (char)('A' + sq[ps] % 3u), w3[1] = 0;
        draw_column(0, "FORM", tessera_form_name(tessera.fc_form), "", VAL(0u), (int32_t)tessera.fc_form * 1000 / 6, ICON_AUTO);
#if TESS_PHRASE_LONG
        draw_column(1, "PHRASE", w1, "bar", n ? VAL(1u) : T_DIM, (int32_t)tessera.fc_phrase * 250, ICON_AUTO);
#else
        draw_column(1, "PHRASE", w1, "bar", n ? VAL(1u) : T_DIM, (int32_t)tessera.fc_phrase * 500, ICON_AUTO);
#endif
        col_pct(2, PID_NONE, "WANDER", tessera.fc_wander, n != 0u);
        draw_column(3, "NOW", w3, "", T_DIM, -1, ICON_NONE);
        return;
    }
#if TESSERA_MIDI_ONLY
    if (tm_devs_page()) {                               /* DEVICES: each port's device (its name playing; AWAY) */
        static const char *const NAME[4] = {"DEV 1", "DEV 2", "DEV 3", "DEV 4"};
        for (uint32_t k = 0; k < 4u; k++) {
            uint32_t id, st = tm_dev(k, &id);
            char w[6];
            str_cpy(w, tm_dev_nm[k], sizeof w);         /* (five letters, as any knob's name: the picture has more) */
            draw_column(k, NAME[k], st == 2u ? w : st ? "AWAY" : "--", "", st == 2u ? VAL(k) : T_DIM, -1, ICON_NONE);
        }
        return;
    }
    if (tm_clk_page()) {                                /* CLOCK: NOTES OUT, CLOCK OUT, CLOCK TO, CC IN */
        static const char *const NAME[4] = {"NOTE", "CLK", "TO", "CC"};   /* (CLK as MIDI IN's) */
        for (uint32_t k = 0; k < 4u; k++) {
            char w[6];
            str_cpy(w, tm_clk_value(k), sizeof w);     /* (a device's name: five letters) */
            draw_column(k, NAME[k], w, "", VAL(k), -1, ICON_NONE);
        }
        return;
    }
    if (tm_tuner_page()) {                              /* TUNER: OUT, AUTO, TRIM, STRETCH (cents; dim: not a PITCH out) */
        static const char *const NAME[4] = {"OUT", "AUTO", "TRIM", "STRETCH"};
        int pitch = tessera.crow.o[tessera.cr_sel % TESS_CR_OUTS].mode == CR_PITCH;
        for (uint32_t k = 0; k < 4u; k++) {
            char b[8], w[6];
            str_cpy(w, tm_tuner_value(k, b), sizeof w);
            draw_column(k, NAME[k], w, k >= 2u ? "ct" : "", k && !pitch ? T_DIM : VAL(k), -1, ICON_NONE);
        }
        return;
    }
    if (tm_aclk_page()) {                               /* AUDIO CLK: RATE, RIGHT, WIDTH, INV */
        static const char *const NAME[4] = {"RATE", "RIGHT", "WIDTH", "INV"};
        for (uint32_t k = 0; k < 4u; k++) {
            char b[8], w[6];
            str_cpy(w, ac_value(k, b), sizeof w);
            draw_column(k, NAME[k], w, "", VAL(k), -1, ICON_NONE);
        }
        return;
    }
#endif
#if TESSERA_MIDI_ONLY                                   /* (the knobs' labels: T1 .. T8, as the picture; "TRACK n" reads
                                                         * TRCK four times over in four letters) */
#define MIDICH_NAMES {"T1", "T2", "T3", "T4", "T5", "T6", "T7", "T8"}
#elif CORE_TRACKS > 4
#define MIDICH_NAMES {"TRACK 1", "TRACK 2", "TRACK 3", "TRACK 4", "TRACK 5", "TRACK 6", "TRACK 7", "TRACK 8"}
#else
#define MIDICH_NAMES {"TRACK 1", "TRACK 2", "TRACK 3", "TRACK 4"}
#endif
    if (cur_page()->graph == GR_MIDICH && midi_layer_on()) {   /* MIDI OUT, OCT- held: each track's TRANSPOSE */
        static const char *const NAME[TESSERA_TRACKS] = MIDICH_NAMES;
        for (uint32_t k = UI_BASE; k < UI_BASE + UI_NT; k++) {   /* (8 tracks: the selected track's bank) */
            char w[8];
            int32_t v = tessera.midi_tr[k];
            midi_tr_text(w, v);
            draw_column(k - UI_BASE, NAME[k], w, "st", VAL(k - UI_BASE), (v + TESS_MIDI_TR) * 1000 / (2 * TESS_MIDI_TR), ICON_AUTO);
        }
        return;
    }
    if (cur_page()->graph == GR_MIDICH) {                /* MIDI OUT: each track's channel (AUTO, 1..16, OFF) */
        static const char *const NAME[TESSERA_TRACKS] = MIDICH_NAMES;
        const param_desc_t *d = pid_desc(PID_TESS(TX_MIDI_CH), 0);
        for (uint32_t k = UI_BASE; k < UI_BASE + UI_NT; k++) {   /* (8 tracks: the selected track's bank) */
            uint32_t v = tessera.midi_ch[k] % (TESS_MIDI_OFF + 1u);
            draw_column(k - UI_BASE, NAME[k], d->names[v], "", VAL(k - UI_BASE), (int32_t)v * 1000 / (int32_t)TESS_MIDI_OFF,
                        ICON_AUTO);
        }
        return;
    }
    if (cur_page()->graph == GR_ENERGY && en_layer_on()) {   /* ENERGY, OCT- held: the selected track's DEPTH */
        col_pct(0, PID_TESS(TX_EN_DEPTH), "DEPTH", tessera.en_depth[song.sel % TESSERA_TRACKS], 1);
        draw_column(1, "", "", "", T_DIM, -1, ICON_NONE);
        draw_column(2, "", "", "", T_DIM, -1, ICON_NONE);
        draw_column(3, "", "", "", T_DIM, -1, ICON_NONE);
        return;
    }
    if (cur_page()->graph == GR_ENERGY) {                /* ENERGY (energy.c), the project's: ARC, RESTS, LEVEL, a rest */
        char w2[8], w3[8];
        int32_t lv = tessera.en_level;
        uint32_t left = energy.rest_left / EN_BPS;
        if (lv > 0) { w2[0] = '+'; fmt_int(w2 + 1, lv); }
        else fmt_int(w2, lv);
        fmt_int(w3, (int32_t)left + 1);
        col_pct(0, PID_NONE, "ARC", tessera.en_arc, 1);
        col_pct(1, PID_NONE, "RESTS", tessera.en_rests, 1);
        col_mods(PID_TESS(TX_EN_LEVEL));
        draw_column(2, "LEVEL", w2, TESSERA_MIDI_ONLY && TM_MASTER_ON_ENERGY() ? "M" : "", VAL(2u), (lv + 100) * 5,
                    ICON_AUTO);
        draw_column(3, "REST", song.playing && energy_resting() ? w3 : "--", song.playing && energy_resting() ? "s" : "",
                    song.playing && energy_resting() ? T_TEXT : T_MID, -1, ICON_NONE);
        return;
    }
    if (cur_page()->graph == GR_TIMING && tm_layer_on()) {   /* TIMING, OCT+ held: SPLIT, HOW (dim at 0) */
        uint32_t tr = song.sel % TESSERA_TRACKS, sp = tessera.sub_split[tr], how = tessera.sub_split_how[tr] % TESS_SPLIT_HOWS;
        col_pct(0, PID_TESS(TX_SUB_SPLIT), "SPLIT", sp, 1);
        col_names(1, TX_SUB_SPLIT_HOW, 0, how, sp != 0);
        draw_column(2, "", "", "", T_DIM, -1, ICON_NONE);
        draw_column(3, "", "", "", T_DIM, -1, ICON_NONE);
        return;
    }
    if (cur_page()->graph == GR_TIMING) {                /* SUB (seq_sub.c): RATCH, its CHANCE (dim at x1), SHAPE, HUMAN */
        uint32_t tr = song.sel % TESSERA_TRACKS, r = tessera.sub_ratch[tr], ch = tessera.sub_chance[tr];
        uint32_t sh = tessera.sub_shape[tr] % SUB_SHAPES, step_trk = tessera.mode[tr] == TESS_ENG_OFF, hu = tessera.sub_human[tr];
#if TESS_OXI
        static const char *const SHAPE[SUB_SHAPES] = {"EVEN", "ACCEL", "DECEL", "SWELL", "FADE"};
#define SHAPE_DIAL 250
#else
        static const char *const SHAPE[3] = {"EVEN", "ACCEL", "DECEL"};
#define SHAPE_DIAL 500
#endif
        static const char *const RATCH[8] = {"x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8"};
        char w3[8];
        fmt_int(w3, hu);
        if (step_trk) {                                   /* (a STEP track: RATCH a step's, in its sheet) */
            draw_column(0, "RATCH", "STEP", "", T_DIM, -1, ICON_NONE);
            draw_column(1, "", "", "", T_DIM, -1, ICON_NONE);
            draw_column(2, "SHAPE", SHAPE[sh], "", VAL(2u), (int32_t)sh * SHAPE_DIAL, ICON_AUTO);
        } else {
            draw_column(0, "RATCH", RATCH[r & 7u], "", VAL(0u), (int32_t)(r & 7u) * 1000 / 7, ICON_AUTO);
            col_pct(1, PID_NONE, "CHANCE", ch, r != 0u);
            draw_column(2, "SHAPE", SHAPE[sh], "", r ? VAL(2u) : T_DIM, (int32_t)sh * SHAPE_DIAL, ICON_AUTO);
        }
        col_mods(PID_TESS(TX_SUB_HUMAN));
        draw_column(3, "HUMAN", w3, "ms", VAL(3u), (int32_t)hu * 1000 / (int32_t)TESS_HUMAN_MS, ICON_AUTO);
        return;
    }
    if (cur_page()->graph == GR_NOTELEN) {               /* NOTE LENGTH (note_len.c); LEN and KEYS FIXED's alone */
        uint32_t tr = song.sel % TESSERA_TRACKS, m = tessera.nl_mode[tr], fixed = m == NL_FIXED;
        static const char *const MODE[NL_COUNT] = {"STEP", "FIXED", "HIT"};
        static const char *const LEN[6] = {"1/32", "1/16", "1/8", "1/4", "1/2", "1/1"};
        char k2[8];
        int16_t *vp;
        const param_desc_t *d = page_desc(cur_page(), 3u, &vp);
        fmt_int(k2, tessera.nl_keys[tr]);
        draw_column(0, "LENGTH", MODE[m % NL_COUNT], "", VAL(0u), (int32_t)m * 1000 / (NL_COUNT - 1), ICON_AUTO);
        draw_column(1, "LEN", fixed ? LEN[tessera.nl_len[tr] % 6u] : "--", "", fixed ? VAL(1u) : T_DIM,
                    fixed ? (int32_t)tessera.nl_len[tr] * 1000 / 5 : -1, ICON_AUTO);
        draw_column(2, "KEYS", fixed ? k2 : "--", "", fixed ? VAL(2u) : T_DIM,
                    fixed ? ((int32_t)tessera.nl_keys[tr] - 1) * 1000 / 3 : -1, ICON_AUTO);
        if (d && vp) {                                   /* STEP's GATE (PATTERN's): dim while another mode holds */
            param_format(d, *vp, val, &unit);
            draw_column(3, d->label, val, unit, m == NL_STEP ? VAL(3u) : T_DIM, RATIO(d, *vp), param_icon(d, *vp));
        }
        return;
    }
#if TESS_CH_NOTES
    if (cur_page()->graph == GR_CHCARDS) { ch_cards_columns(); return; }
    if (cur_page()->graph == GR_CHSTEPS) { ch_steps_columns(); return; }
#endif
    if (cur_page()->graph == GR_TWEAK2) {
        static const char *const BRM[TESS_BR_COUNT] = {"COIN", "TGL", "LTCH"};
        static const char *const LGN[TESS_LG_COUNT] = {"OFF", "AND", "OR", "XOR", "NOT"};
        uint32_t tr = song.sel;
        const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
        char w0[16], w1[8], w3[8];
        int on = ev->br_to && ev->br_to != tr + 1u, lg = ev->logic && ev->lg_with && ev->lg_with != tr + 1u;
        fmt_int(w0, ev->branch);
        if (on) { w1[0] = 'T'; w1[1] = (char)('0' + ev->br_to); w1[2] = 0; }
        else str_cpy(w1, "OFF", sizeof w1);
        if (lg) { w3[0] = 'T'; w3[1] = (char)('0' + ev->lg_with); w3[2] = 0; }
        else w3[0] = 0;
        col_mods(PID_TESS(TX_TW_BRANCH));
        draw_column(0, "BRANCH", w0, "%", on ? VAL(0u) : T_DIM, (int32_t)ev->branch * 10, ICON_AUTO);   /* (no TO: idle) */
        draw_column(1, "TO", w1, on ? BRM[ev->br_mode % TESS_BR_COUNT] : "", VAL(1u),
                    on ? (int32_t)(1u + (ev->br_to - 1u - (ev->br_to - 1u > tr)) * TESS_BR_COUNT + ev->br_mode) * 1000 /
                         (int32_t)((TESSERA_TRACKS - 1) * TESS_BR_COUNT) : 0, ICON_AUTO);   /* (8 tracks: 21 places) */
        draw_column(2, "LOGIC", LGN[lg ? ev->logic % TESS_LG_COUNT : 0u], w3, VAL(2u), lg ? (int32_t)ev->logic * 1000 / 4 : 0,
                    ICON_AUTO);
        draw_column(3, "COND", tessera_cond_name(ev->cond), "", VAL(3u), (int32_t)ev->cond * 1000 / (TESS_COND_COUNT - 1),
                    ICON_AUTO);
        return;
    }
    if (cur_page()->graph == GR_EVOLVE) {
        uint32_t tr = song.sel;
        const tessera_evolve_t *ev = &tessera.evolve[tr < TESSERA_TRACKS ? tr : 0u];
        char e0[16], e1[16], e2[16], e3[16], e0u[8] = "", e1u[8] = "", e2u[8] = "%";
        int lk = tessera_lock_get(tr);
        uint32_t pg;                                    /* (PAT GEN: KNOB 4 of the OCT- layer) */
        if (rall_layer_on()) {                          /* EVOLVE, OCT- held: ROLL ALL; PAT GEN; HOW (STEP EVOLVE) or GRAVITY
                                                         * (lit with EVERY on) at the edge, where HOW's names fit */
            uint32_t g = 0, sv = (uint32_t)sv_layer_on(), lay = sv || ev_layer_on();
            for (uint32_t i = 0; i < TESSERA_TRACKS; i++) g += tessera.mode[i] != TESS_ENG_OFF;
            col_mods(PID_TESS(TX_EV_SEED));
            draw_column(0, "ROLL ALL", tessera_roll_all_back() ? "BACK <" : "NEW >", "", g ? VAL(0u) : T_DIM, -1, ICON_AUTO);
            draw_column(1, "", "", "", T_DIM, -1, ICON_NONE);
            if (!lay) {
                draw_column(2, "", "", "", T_DIM, -1, ICON_NONE);
                draw_column(3, "", "", "", T_DIM, -1, ICON_NONE);
                return;
            }
            pg = tessera.pat_gen[tr] ? 1u : 0u;
            col_mods(PID_TESS(TX_PAT_GEN));
            draw_column(2, "PAT GEN", pg ? "ON" : "OFF", "", pg ? VAL(2u) : T_DIM, (int32_t)pg * 1000, ICON_AUTO);
            if (sv) {
                uint32_t how = tessera.sv_how[tr] % TESS_SV_HOWS;
                col_names(3, TX_SV_HOW, 1, how, 1);
            } else {
                uint32_t gv = tessera.sd_grav[tr];
                col_pct(3, PID_TESS(TX_SD_GRAVITY), "GRAVITY", gv, ev->every && !ev->form);
            }
            return;
        }
        if (tessera_step_on(tr)) {                      /* STEP EVOLVE: LOCK, EVERY, AMOUNT, CLEAR (the steps changed) */
            uint32_t every = tessera.sv_every[tr], amount = tessera.sv_amount[tr], n = tessera_step_varied(tr);
            fmt_int(e0, (uint32_t)lk);
            if (!every) str_cpy(e1, "OFF", sizeof e1);
            else { fmt_int(e1, tessera_every_bars(every)); str_cpy(e1u, "BAR", sizeof e1u); }
            if (!amount) { str_cpy(e2, "OFF", sizeof e2); e2u[0] = 0; }
            else fmt_int(e2, amount);
            if (n) fmt_int(e3, n);
            else str_cpy(e3, "--", sizeof e3);
            draw_column(0, "LOCK", e0, "%", VAL(0u), lk * 10, ICON_AUTO);
            draw_column(1, "EVERY", e1, e1u, VAL(1u), (int32_t)every * 1000 / 5, ICON_AUTO);
            draw_column(2, "AMOUNT", e2, e2u, VAL(2u), (int32_t)amount * 10, ICON_AUTO);
            draw_column(3, "CLEAR", e3, n ? (n == 1u ? "STEP" : "STEPS") : "", n ? VAL(3u) : T_DIM, -1, ICON_AUTO);
            return;
        }
        if (lk < 0) str_cpy(e0, "--", sizeof e0);
        else { fmt_int(e0, (uint32_t)lk); str_cpy(e0u, "%", sizeof e0u); }
        if (!ev->every) str_cpy(e1, "OFF", sizeof e1);
        else { fmt_int(e1, tessera_every_bars(ev->every)); str_cpy(e1u, "BAR", sizeof e1u); }
        fmt_int(e2, ev->amount);
        draw_column(0, "LOCK", e0, e0u, VAL(0u), lk < 0 ? -1 : lk * 10, ICON_AUTO);
        draw_column(1, "EVERY", e1, e1u, VAL(1u), (int32_t)ev->every * 1000 / 5, ICON_AUTO);
        col_mods(PID_TESS(TX_EV_AMOUNT));
        draw_column(2, "AMOUNT", e2, e2u, VAL(2u), (int32_t)ev->amount * 10, ICON_AUTO);
        if (tr >= TESSERA_TRACKS || tessera.mode[tr] == TESS_ENG_OFF || !tessera.seed[tr]) str_cpy(e3, "--", sizeof e3);
        else fmt_int(e3, tessera.seed[tr]);           /* (picked when a generator is first selected or played) */
        col_quiet = 1;                                  /* ROLL: each step a new line; the seed small, to find one again */
        draw_column(3, "ROLL", e3, "", VAL(3u), -1, ICON_AUTO);
        if (mo_on && e3[0] != '-' && tessera.roll[tr]) mo_wait(3u + col_sh);   /* a seed waiting for the bar line: beside
                                                         * the one playing, dotted (ui_mono.c mo_cols) */
        return;
    }
    if (cur_page()->graph == GR_STEPS && cur_page()->fam == FAM_GEN) {   /* (PATTERN: upstream's columns) */
        uint32_t tr = song.sel;
        if (tr < TESSERA_TRACKS) {
            uint32_t m = tessera.mode[tr];
            char v1[16], v2[16], v3[16], u2[8] = "";
            if (m == TESS_ENG_OFF) {
                draw_column(0, "MODE", seqm_get(tr) ? "ARP" : "STEP", "", VAL(0u), (int32_t)seqm_arc(seqm_get(tr)), ICON_AUTO);
                for (c = 1u; c < 4u; c++) {
                    int16_t *vp;
                    const param_desc_t *d = page_desc(cur_page(), c, &vp);
                    if (d && d->label && d->label[0] != '-') {
                        param_format(d, *vp, val, &unit);
                        draw_column(c, d->label, val, unit, VAL(c),
                                    d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, *vp),
                                    param_icon(d, *vp));
                    }
                }
                return;
            } else if (sd_layer_on()) {                     /* TURING .. MORPH, OCT- held: SOURCE, KEEP, GRAVITY (KNOB 2-4:
                                                             * col_sh) */
                uint32_t src = tessera.sd_src[tr], kp = tessera.sd_keep[tr], gv = tessera.sd_grav[tr];
                col_mods(PID_TESS(TX_SD_SOURCE));
                draw_column(0, "SOURCE", pid_desc(PID_TESS(TX_SD_SOURCE), tr)->names[src % (TESS_SD_KEYS + 1u)], "",
                            VAL(0u), (int32_t)src * 1000 / TESS_SD_KEYS, ICON_AUTO);
                col_mods(PID_TESS(TX_SD_KEEP));
                draw_column(1, "KEEP", pid_desc(PID_TESS(TX_SD_KEEP), tr)->names[kp % TESS_SD_KEEPS], "",
                            src ? VAL(1u) : T_DIM, (int32_t)kp * 1000 / (TESS_SD_KEEPS - 1), ICON_AUTO);
                fmt_int(v3, gv);
                col_mods(PID_TESS(TX_SD_GRAVITY));
                draw_column(2, "GRAVITY", v3, "%", src || (tessera.evolve[tr].every && !tessera.evolve[tr].form) ?
                            VAL(2u) : T_DIM, (int32_t)gv * 10, ICON_AUTO);
                draw_column(3, "", "", "", T_DIM, -1, ICON_NONE);
            } else if (m == TESS_ENG_TURING) {
                const gen_turing_t *tur = tessera_turing(tr);
                uint8_t tlen = tur->len ? tur->len : 16;
                col_mode(TESS_ENG_TURING);
                col_int(1, PID_TESS(TX_TUR_LEN), "LEN", (int32_t)(tlen), "/16", (int32_t)(tlen - 1u) * 1000 / 15);
                if (tur->prob == 0) {
                    str_cpy(v2, "LOCK", sizeof v2);
                } else {
                    fmt_int(v2, tur->prob);
                    str_cpy(u2, "%", sizeof u2);
                }
                col_mods(PID_TESS(TX_TUR_PROB));
                draw_column(2, "PROB", v2, u2, VAL(2u), (int32_t)tur->prob * 10, ICON_AUTO);
                col_int(3, PID_NONE, "SPAN", (int32_t)(tur->oct_span), "OCT", (int32_t)(tur->oct_span > 1 ? tur->oct_span - 1 : 0) * 1000 / 2);
            } else if (m == TESS_ENG_EUCLID) {
                const gen_euclid_t *euc = tessera_euclid(tr);
                uint32_t esteps = euc->steps ? euc->steps : 16;
                col_mode(TESS_ENG_EUCLID);
                col_int(1, PID_NONE, "STEPS", (int32_t)(esteps), "", (int32_t)(esteps - 1u) * 1000 / 31);
                col_int(2, PID_TESS(TX_EUC_PULSES), "PULSE", (int32_t)(euc->pulses), "", (int32_t)euc->pulses * 1000 / 32);
                col_int(3, PID_TESS(TX_EUC_ROT), "ROT", (int32_t)(euc->rot), "", (int32_t)euc->rot * 1000 / 31);
            } else if (m == TESS_ENG_MARKOV) {
                const gen_markov_t *mk = tessera_markov(tr);
                uint32_t moct = mk->oct_span ? mk->oct_span : 1;
                uint32_t dens = (mk->density >= 5 && mk->density <= 100) ? mk->density : 100;
                col_mode(TESS_ENG_MARKOV);
                col_pct(1, PID_TESS(TX_MKV_LEAP), "LEAP", mk->tension, 1);
                col_pct(2, PID_TESS(TX_MKV_DENS), "DENS", dens, 1);
                col_int(3, PID_NONE, "SPAN", (int32_t)(moct), "OCT", (int32_t)(moct - 1u) * 1000 / 2);
            } else if (m == TESS_ENG_BOUNCE) {
                const gen_bounce_t *b = tessera_bounce(tr);
                col_mode(TESS_ENG_BOUNCE);
                col_int(1, PID_TESS(TX_BNC_SPEED), "SPEED", (int32_t)(b->speed), "", (int32_t)(b->speed - 1u) * 1000 / 63);
                fmt_int(v2, b->balls == GEN_BOUNCE_FALL ? (int32_t)b->angle - 45 : (int32_t)b->angle);
                col_mods(PID_TESS(TX_BNC_ANGLE));
                if (b->balls == GEN_BOUNCE_FALL)                /* FALL: ANGLE is the WIND, calm in the middle */
                    draw_column(2, "WIND", v2, "", VAL(2u), (int32_t)b->angle * 1000 / 90, ICON_AUTO);
                else
                    draw_column(2, "ANGLE", v2, "DEG", VAL(2u), (int32_t)b->angle * 1000 / 90, ICON_AUTO);
                fmt_int(v3, b->balls);
                draw_column(3, "BALLS", b->balls == GEN_BOUNCE_FALL ? "FALL" : v3, "", VAL(3u),
                            (int32_t)(b->balls - 1u) * 1000 / (GEN_BOUNCE_FALL - 1u), ICON_AUTO);
            } else if (m == TESS_ENG_AWAKE) {
                const gen_awake_t *a = tessera_awake(tr);
                if (a->edit) {                                  /* a step picked (ui_awake.c): KNOB 1 its A, KNOB 2 its B */
                    uint32_t i = a->edit & 15u, va = gen_awake_a(a, i), vb = gen_awake_b(a, i);
                    char l0[8] = {'A', ' ', 0}, l1[8] = {'B', ' ', 0}, v0[8];
                    fmt_int(l0 + 2, i + 1u);
                    fmt_int(l1 + 2, i + 1u);
                    if (va) fmt_int(v0, va);
                    else str_cpy(v0, "REST", sizeof v0);
                    draw_column(0, l0, v0, "", VAL(0u), (int32_t)va * 1000 / 8, ICON_AUTO);
                    v1[0] = '+';
                    fmt_int(v1 + 1, vb);
                    draw_column(1, l1, v1, "", VAL(1u), (int32_t)vb * 1000 / 7, ICON_AUTO);
                } else {
                    col_mode(TESS_ENG_AWAKE);
                    col_int(1, PID_NONE, "LEN A", (int32_t)(a->len_a), "", (int32_t)(a->len_a - 1u) * 1000 / 15);
                }
                col_int(2, PID_NONE, "LEN B", (int32_t)(a->len_b), "", (int32_t)(a->len_b - 1u) * 1000 / 15);
                col_pct(3, PID_TESS(TX_AWK_PROB), "PROB", a->prob, 1);
            } else if (m == TESS_ENG_POLY) {
                const gen_poly_t *p = tessera_poly(tr);
                uint32_t d = p->div[p->sel & 3u];
                col_mode(TESS_ENG_POLY);
                col_int(1, PID_NONE, "RHY", (int32_t)((p->sel & 3u) + 1u), "/4", (int32_t)(p->sel & 3u) * 1000 / 3);
                if (d) v2[0] = '/', fmt_int(v2 + 1, d);    /* (every d steps: "/4", no unit) */
                else str_cpy(v2, "OFF", sizeof v2);
                draw_column(2, "DIV", v2, u2, VAL(2u), (int32_t)d * 1000 / 16, ICON_AUTO);
                col_int(3, PID_NONE, "SPAN", (int32_t)(p->span), "OCT", (int32_t)(p->span - 1u) * 500);
            } else if (m == TESS_ENG_QUAD) {
                static const char *const QDIR[GEN_QD_COUNT] = {"FWD", "BACK", "PEND", "RAND", "HOLD"};
                static const char *const QMOVE[GEN_QC_COUNT] = {"STOP", "DOWN", "UP", "RAND"};
                static const char *const QRANGE[GEN_QR_COUNT] = {"3 OCT", "1 OCT", "2 OCT", "+-1"};
                const gen_quad_t *q = tessera_quad(tr);
                if (quad_cols_on()) {                           /* OCT- held: the columns' (KNOB 2-4, col_sh; RANGE: the
                                                                 * sheet) */
                    uint32_t c = tessera.qcol_sel & 3u, mv = tessera.qcol[c] & 3u, ev = tessera.qcol[c] >> 2;
                    col_int(0, PID_NONE, "COL", (int32_t)(c + 1u), "", (int32_t)c * 1000 / 3);
                    draw_column(1, "MOVE", QMOVE[mv], "", VAL(1u), (int32_t)mv * 1000 / (GEN_QC_COUNT - 1), ICON_AUTO);
                    v2[0] = '/', fmt_int(v2 + 1, tessera_quad_every(c));
                    draw_column(2, "EVERY", v2, "", VAL(2u), (int32_t)ev * 1000 / (GEN_QC_EVERY_N - 1), ICON_AUTO);
                    draw_column(3, "RANGE", QRANGE[q->range % GEN_QR_COUNT], "", VAL(3u),
                                (int32_t)(q->range % GEN_QR_COUNT) * 1000 / (GEN_QR_COUNT - 1), ICON_AUTO);
                    return;
                }
                col_mode(TESS_ENG_QUAD);
                draw_column(1, "DIR", QDIR[q->dir % GEN_QD_COUNT], "", VAL(1u), (int32_t)(q->dir % GEN_QD_COUNT) * 1000 / (GEN_QD_COUNT - 1), ICON_AUTO);
                col_pct(2, PID_TESS(TX_QD_PROB), "PROB", q->prob, 1);
                quad_link_text(q->link, v3);
                draw_column(3, "LINK", v3, "", VAL(3u), (int32_t)(q->link & 15u) * 1000 / 15, ICON_AUTO);
            } else if (m == TESS_ENG_SERIES) {
                const gen_series_t *g = tessera_series(tr);
                col_mode(TESS_ENG_SERIES);
                col_int(1, PID_TESS(TX_SR_START), "START", (int32_t)(g->start), "", (int32_t)g->start * 1000 / 127);
                col_int(2, PID_NONE, "INTV", (int32_t)(g->intv), "", ((int32_t)g->intv - 1) * 1000 / 6);
                if (g->loop) fmt_int(v3, g->loop);
                else str_cpy(v3, "OFF", sizeof v3);
                draw_column(3, "LOOP", v3, "", VAL(3u), (int32_t)g->loop * 1000 / GEN_SR_LOOP, ICON_AUTO);
#if TESS_CELLS
            } else if (m == TESS_ENG_CELLS) {                   /* RULE (Wolfram's number), DENS, SPAN */
                const gen_cells_t *g = tessera_cells(tr);
                col_mode(TESS_ENG_CELLS);
                col_int(1, PID_NONE, "RULE", (int32_t)GEN_CL_RULE[g->rule % GEN_CL_RULES], "",
                        (int32_t)(g->rule % GEN_CL_RULES) * 1000 / (GEN_CL_RULES - 1));
                col_pct(2, PID_NONE, "DENS", g->dens, 1);
                col_int(3, PID_NONE, "SPAN", (int32_t)g->span, "OCT", ((int32_t)g->span - 1) * 500);
#endif
#if TESS_GROW
            } else if (m == TESS_ENG_GROW) {                   /* PLANT (its name), GEN, ANGLE */
                const gen_grow_t *g = tessera_grow(tr);
                char v1[6];
                col_mode(TESS_ENG_GROW);
                str_cpy(v1, tessera_grow_name(g->plant), sizeof v1);
                draw_column(1, "PLANT", v1, "", VAL(1u), (int32_t)(g->plant % GEN_GW_PLANTS) * 1000 / (GEN_GW_PLANTS - 1),
                            ICON_AUTO);
                if (g->grown) {                                 /* (AGE: GEN, then the rewrites it has grown to, "2>4") */
                    char v2[6];
                    fmt_int(v2, (int32_t)g->gens);
                    v2[1] = '>';
                    fmt_int(v2 + 2, (int32_t)gen_gw_gens(g));
                    draw_column(2, "GEN", v2, "", VAL(2u), ((int32_t)gen_gw_gens(g) - 1) * 1000 / (GEN_GW_GMAX - 1), ICON_AUTO);
                } else
                    col_int(2, PID_NONE, "GEN", (int32_t)g->gens, "", ((int32_t)g->gens - 1) * 1000 / (GEN_GW_GMAX - 1));
                col_int(3, PID_NONE, "ANGLE", (int32_t)g->ang, "", ((int32_t)g->ang - 1) * 1000 / (GEN_GW_AMAX - 1));
#endif
            } else if (m == TESS_ENG_CHORD) {
                const gen_chord_t *g = tessera_chord(tr);
                col_mode(TESS_ENG_CHORD);
                col_names(1, TX_CH_PROG, 1, g->prog, 1);
                col_names(2, TX_CH_BARS, 0, g->bars, 1);
                col_names(3, TX_CH_HIT, 0, g->hit, 1);
            } else if (m == TESS_ENG_ANSWER) {
                const tessera_answer_t *a = tessera_answer(tr);
                if (an_layer_on()) {                            /* OCT- held: SOURCE, ORDER, SHIFT (SPACE: the sheet) */
                    const param_desc_t *dor = pid_desc(PID_TESS(TX_AN_ORDER), tr);
                    uint32_t src = tessera.sd_src[tr] % (TESSERA_TRACKS + 1u);
                    draw_column(0, "SOURCE", answer_own(tr) ? "OWN" : pid_desc(PID_TESS(TX_SD_SOURCE), tr)->names[src],
                                "", VAL(0u),
                                (int32_t)src * 1000 / TESSERA_TRACKS, ICON_AUTO);
                    draw_column(1, "ORDER", dor->names[a->order % TESS_AN_ORDERS], "", VAL(1u),
                                (int32_t)(a->order % TESS_AN_ORDERS) * 1000 / (TESS_AN_ORDERS - 1), ICON_AUTO);
                    fmt_int(v2, a->shift);
                    draw_column(2, "SHIFT", a->shift ? v2 : "OFF", "", VAL(2u), (int32_t)a->shift * 1000 / 7, ICON_AUTO);
                    if (a->mode == TESS_AN_BEND) {              /* (BEND: its TIME in SPACE's place) */
                        fmt_int(v3, a->time);
                        draw_column(3, "TIME", v3, "", VAL(3u), (int32_t)a->time * 1000 / (int32_t)TESS_AN_TIME_MAX,
                                    ICON_AUTO);
                        return;
                    }
                    col_pct(3, PID_NONE, "SPACE", a->space, 1);
                    return;
                }
                col_mode(TESS_ENG_ANSWER);
                fmt_int(v1, a->vary);
                col_mods(PID_TESS(TX_AN_VARY));
                draw_column(1, "VARY", a->vary ? v1 : "OFF", a->vary ? "%" : "", VAL(1u), (int32_t)a->vary * 10, ICON_AUTO);
                fmt_int(v2, a->echo);
                draw_column(2, "ECHO", a->echo ? v2 : "OFF", a->echo ? "%" : "", VAL(2u), (int32_t)a->echo * 10, ICON_AUTO);
                if (tessera_answer_count(tr)) fmt_int(v3, (int32_t)tessera_answer_count(tr));
                else if (a->mode == TESS_AN_BEND) str_cpy(v3, "NEVER", sizeof v3);   /* (BEND: no loops, on and on) */
                else str_cpy(v3, pid_desc(PID_TESS(TX_AN_LEN), tr)->names[a->len % TESS_AN_LENS], sizeof v3);
                draw_column(3, tessera_answer_count(tr) || a->mode == TESS_AN_BEND ? "FADE" : "LOOPS", v3, "", VAL(3u), (int32_t)a->fade * 10, ICON_AUTO);
            } else if (m == TESS_ENG_CONSTEL) {
                const gen_constel_t *c = tessera_constel(tr);
                if (cs_layer_on()) {                            /* OCT- held: LOCK, LEN, FILL (SIZE: the sheet) */
                    uint32_t lk = tessera.evolve[tr].lock;
                    col_pct(0, PID_TESS(TX_EV_LOCK), "LOCK", lk, 1);
                    col_int(1, PID_NONE, "LEN", (int32_t)(c->len), "", ((int32_t)c->len - 1) * 1000 / 15);
                    draw_column(2, "FILL", c->fill == GEN_CS_FILL_ARP ? "ARP" : "OFF", "", VAL(2u),
                                (int32_t)(c->fill == GEN_CS_FILL_ARP) * 1000, ICON_AUTO);
                    col_int(3, PID_TESS(TX_CS_SIZE), "SIZE", (int32_t)(c->size), "", (int32_t)c->size * 1000 / 7);
                    return;
                }
                col_mode(TESS_ENG_CONSTEL);
                fmt_int(v1, c->y);
                col_mods(PID_TESS(TX_CS_Y));
                draw_column(1, "Y", c->autop ? "AUTO" : v1, "", VAL(1u), (int32_t)c->y * 1000 / (GEN_CS_ROWS - 1u), ICON_AUTO);
                col_pct(2, PID_TESS(TX_CS_DENS), "DENS", c->dens, 1);
                str_cpy(v3, N_DIV[TSEL->p[P_SDIV] % 10], sizeof v3);   /* SPEED: the track's DIV, slow to fast */
                draw_column(3, "SPEED", v3, "", VAL(3u), (int32_t)tessera_cs_speed(tr) * 1000 / (TESS_CS_SPEEDS - 1u), ICON_AUTO);
            } else if (m == TESS_ENG_GRIDS) {
                const gen_grids_t *g = tessera_grids(tr);
                if (gr_layer_on()) {                            /* OCT- held: KICK, SNR, HAT (the fourth part: the sheet) */
                    const char *p4 = tessera_grids_part4_name(tr);
                    static const char *const GRL[3] = {"KICK", "SNR", "HAT"};
                    for (uint32_t k = 0; k < 3u; k++) {
                        col_pct(k, PID_TESS(TX_GRD_KICK + k), GRL[k], 100u - g->thin[k], 1);
                    }
                    fmt_int(v3, g->toms);
                    col_mods(PID_TESS(TX_GRD_TOMS));
                    if (g->toms) draw_column(3, p4, v3, "%", VAL(3u), (int32_t)g->toms * 10, ICON_AUTO);
                    else draw_column(3, p4, "OFF", "", VAL(3u), 0, ICON_AUTO);
                    return;
                }
                col_mode(TESS_ENG_GRIDS);
                col_int(1, PID_TESS(TX_GRD_X), "X", (int32_t)(g->x), "", (int32_t)g->x * 1000 / 255);
                col_int(2, PID_TESS(TX_GRD_Y), "Y", (int32_t)(g->y), "", (int32_t)g->y * 1000 / 255);
                col_pct(3, PID_TESS(TX_GRD_DENS), "DENS", g->dens, 1);
            } else {
                const gen_morph_t *mo = tessera_morph(tr);
                int32_t pa = (int32_t)(mo->step_idx >> 4) & 7;
                int32_t pb = (int32_t)mo->oct_span & 7;
                col_mode(TESS_ENG_MORPH);
                col_int(1, PID_TESS(TX_MRP_POS), "POS", (int32_t)(mo->morph_pos), "/127", (int32_t)mo->morph_pos * 1000 / 127);
                col_int(2, PID_NONE, "SNP A", (int32_t)(pa + 1), "/8", pa * 1000 / 7);
                col_int(3, PID_NONE, "SNP B", (int32_t)(pb + 1), "/8", pb * 1000 / 7);
            }
            return;
        }
    }
    if (cur_page()->graph == GR_CORDS) {                 /* (ui_cords.c) */
        cu_columns();
        return;
    }
    if (cur_page()->graph == GR_MATRIX) {                /* (ui_matrix.c) */
        mx_columns();
        return;
    }
    if (cur_page()->graph == GR_ROLL && !grid_on()) {
        uint32_t chosen = notes_selected(TSEL), start = notes_manual_start(TSEL);
        const step_t *st = start < NSTEP ? &TSEL->step[start] : 0;
        int selected = chosen < RECORD_MAX || (st && st->n);
        char sn[12], u[12];
        fmt_int(sn, (int32_t)ui.cursor + 1); u[0] = '/'; fmt_int(u + 1, TSEL->p[P_SLEN]);
        draw_column(0, ui.note_copy?"COPY":bulk.on||ui.note_move?"MOVE":"STEP", sn, bulk.on||ui.note_move?"":u, VAL(0u), -1, ICON_AUTO);
        uint32_t pitch = chosen < RECORD_MAX ? recording[chosen].note : st && st->n ? st->note[notes_manual_slot(st)] : last_note;
        note_name(sn, pitch);
        if(chosen<RECORD_MAX && drum_track(TSEL))fmt_int(sn,recording[chosen].pitch);
        draw_column(1, "PITCH", sn, chosen<RECORD_MAX && drum_track(TSEL)?"ST":"", selected ? VAL(1u) : T_DIM, -1, ICON_PITCH);
        if (chosen < RECORD_MAX) {
            uint32_t hundredths = ((uint32_t)recording[chosen].duration * (1u << REC_EXP(recording[chosen])) * 100u + RECORD_UNIT / 2u) / RECORD_UNIT;
            if (!hundredths) str_cpy(sn, "<.01", sizeof sn);
            else {
                fmt_int(sn, (int32_t)(hundredths / 100u));
                if (hundredths % 100u) {
                    str_cpy(sn + str_len(sn), ".", 2);
                    uint32_t fraction = hundredths % 100u;
                    if (fraction < 10u) str_cpy(sn + str_len(sn), "0", 2);
                    fmt_int(sn + str_len(sn), (int32_t)fraction);
                }
            }
        } else if (selected) fmt_int(sn, (int32_t)step_note_length(TSEL, start));
        else str_cpy(sn, "--", sizeof sn);
        draw_column(2, "LENGTH", sn, chosen >= RECORD_MAX && st && st->n > 1u ? "ALL" : "", selected ? VAL(2u) : T_DIM, -1, ICON_GATE);
        if (chosen >= RECORD_MAX && st && (ui.step_mods & (1u << panel.btn[B_ENV]))) {
            draw_column(3, "SLIDE", st->flags & SF_SLIDE ? "ON" : "OFF", "", VAL(3u), -1, ICON_SLIDE);
            return;
        }
        if (selected) fmt_int(sn, chosen < RECORD_MAX ? recording[chosen].vel : st->flags & SF_ACCENT ? 127 : st->vel ? st->vel : 96);
        else str_cpy(sn, "--", sizeof sn);
        draw_column(3, "VEL", sn, chosen >= RECORD_MAX && st && st->n > 1u ? "ALL" : "", selected ? VAL(3u) : T_DIM, -1, ICON_ACCENT);
        return;
    }
    if (cur_page()->scope == SC_STEP && drum_track(TSEL)) {   /* the grid: STEP LANE HIT ACC */
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        uint32_t b = 1u << ui.lane, on = (step_lanes(st) & b) != 0u, ac = (step_accents(st) & b) != 0u;
        char sn[8], sl[8];
        fmt_int(sn, (int32_t)ui.cursor + 1);
        str_cpy(sl, "/", 8);
        fmt_int(sl + 1, TSEL->p[P_SLEN]);
        draw_column(0, "STEP", sn, sl, VAL(0u), -1, ICON_AUTO);
        draw_column(1, "", drum_lane_name(TSEL, ui.lane), "", VAL(1u), -1, ICON_AUTO);   /* (its chip: "Snare") */
        draw_column(2, "HIT", on ? "ON" : "--", "", on ? VAL(2u) : T_DIM, -1, ICON_AUTO);
        draw_column(3, "ACC", ac ? "ON" : "--", "", ac ? VAL(3u) : T_DIM, -1, ICON_AUTO);
        return;
    }
    if (cur_page()->scope == SC_STEP) {
        static const char *const TIME_N[3] = {"NOTE", "TIE", "REST"};
        const step_t *st = &seq_steps(TSEL)[ui.cursor];
        char u[8];
        uint32_t cnt = st->n, first = st->note[0], l;
        for (l = NLANE; l-- > 0;)                         /* (lane hits count as their notes) */
            if ((st->hit >> l) & 1u) {
                cnt++;
                if (!st->n)
                    first = DRUM_LANE_NOTE[l];
            }
        if (cnt) {
            note_name(val, first);
            u[0] = 0;
            if (cnt > 1) {
                str_cpy(u, "+", 8);
                fmt_int(u + 1, (int32_t)cnt - 1);
            }
        } else {
            str_cpy(val, "--", 12);
            u[0] = 0;
        }
        {
            static const char *const FLAG_N[4] = {"-", "ACC", "SLD", "A+S"};
            char sn[8], sl[8];
            fmt_int(sn, (int32_t)ui.cursor + 1);
            str_cpy(sl, "/", 8);
            fmt_int(sl + 1, TSEL->p[P_SLEN]);
            draw_column(0, "STEP", sn, sl, VAL(0u), -1, ICON_AUTO);
            draw_column(1, "NOTE", val, u, step_on(st) ? VAL(1u) : T_DIM, -1, ICON_AUTO);
            draw_column(2, "TIME", TIME_N[st->time % 3u], "", VAL(2u), -1, ICON_AUTO);
            draw_column(3, "FLAG", FLAG_N[(st->flags & SF_ACCENT ? 1u : 0u) | (st->flags & SF_SLIDE ? 2u : 0u)], "",
                        VAL(3u), -1, ICON_AUTO);
        }
        return;
    }
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        if (scale_settings_page(cur_page()) && c == 1u) {
            draw_column(c, "FAV", scale_pick_fav(scale_picker_selected()) ? "ON" : "OFF", "", VAL(c), -1, ICON_X_STAR);
            continue;
        }
        const param_desc_t *d = page_desc(cur_page(), c, &vp);
        if (!d || !d->label || d->label[0] == '-') {
            draw_column(c, "", "", "", T_THEME, -1, ICON_AUTO);
            continue;
        }
        if (cur_page()->id[c] == G_MIDI && cur_page()->scope == SC_GLOBAL) {   /* KNOB 1: which input's status */
#if TESS_HOSTED
            uint32_t any = midi_rx_recent(0) || midi_rx_recent(1);   /* (inside a DAW: the DAW's MIDI, RX while notes come) */
            draw_column(c, "MIDI", "DAW", any ? "RX" : "", any ? T_ACCENT : T_THEME, -1, ICON_AUTO);
            continue;
#endif
            uint32_t trs = song.g[G_MIDI] != 0, rx = midi_rx_recent(trs);
            str_cpy(val, trs ? "TRS" : "USB", 12);
            unit = rx ? "RX" : trs ? MIDI_TRS_STATE :
                   !usb.up ? "OFF" : usb.config ? "ON" : usb.setups ? "ENUM" : usb.sof_seen ? "BUS" : "WAIT";
            draw_column(c, "MIDI", val, unit, rx ? T_ACCENT : T_THEME, -1, ICON_AUTO);
            continue;
        }
        if ((act_cols() >> c) & 1u) {
            draw_act_column(c, d->label, T_THEME, ICON_AUTO);
            continue;
        }
        if (cur_page()->scope == SC_GLOBAL && ui.proj_new && (cur_page()->id[c] == G_SLOT || cur_page()->id[c] == G_SAVE)) {
            draw_column(c, d->label, cur_page()->id[c] == G_SLOT ? "NEW" : "--", "",   /* SLOT past TMPL: NEW (no SAVE) */
                        cur_page()->id[c] == G_SLOT ? VAL(c) : T_DIM, -1, ICON_AUTO);
            continue;
        }
        if (cur_page()->id[c] == G_INFO && cur_page()->scope == SC_GLOBAL) {   /* Theo 2026-11-14: SYSTEM's KNOB 2 is an
             * empty slot -- no label, no frame. CPU has nothing to set (ui_help.c) and its number duplicated the CPU
             * bar further down, raw and unsmoothed; SYSTEM's VOICES / CPU bars (mo_pic_system) are the one readout. */
            draw_column(c, "", "", "", T_THEME, -1, ICON_AUTO);
            continue;
        }
        {
            param_format(d, *vp, val, &unit);
            if(d->names==N_FX && *vp>=0 && *vp<FX_COUNT)
                str_cpy(val,N_FX[*vp],sizeof val);   /* (Mono: the whole name, ui_mono.c mo_fit shortens it: FILTR) */
        }
        if (vp >= TSEL->p && vp < TSEL->p + P_COUNT)     /* a track parameter: the mods on it, live */
            col_mods(PID_TRACK(vp - TSEL->p));
        else if (vp >= song.g && vp < song.g + G_COUNT)  /* the project's (the send effects): theirs */
            col_mods(PID_GLOBAL(vp - song.g));
        draw_column(c, d->label, val, unit,
                    vp == &TSEL->p[P_LRATE] && TSEL->p[P_LSYNC] ? T_DIM : VAL(c),   /* LFO 2 SYNC on: RATE does nothing */
                    d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, *vp), param_icon(d, *vp));
    }
}
#if TESS_CH_NOTES
static void ch_cards_columns(void)
{
    static const char *const ROMAN[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
    uint32_t tr = song.sel % TESSERA_TRACKS, n, at, q, d;
    const gen_chord_t *g = &tessera.chord[tr];
    const param_desc_t *chrd = param_desc_of(0, P_CHRD);
    char a[8], len[4];
    if (!ch_page_on(GR_CHCARDS)) return;
    n = gen_chord_ulen(g), at = ch_card_at();
    if (at < n) fmt_int(a, (int32_t)at + 1);
    else str_cpy(a, "+", sizeof a);
    fmt_int(len, (int32_t)n);
    q = at < n ? g->uq[(at + g->rot) % n] : 0u;
    d = at < n ? gen_chord_degree(g, at) : 0u;
    draw_column(0, "CHORD", a, "", VAL(0u), (int32_t)at * 1000 / 7, ICON_AUTO);
    draw_column(1, "ROOT", at < n ? ROMAN[d] : "ADD", "", VAL(1u), at < n ? (int32_t)d * 1000 / 6 : -1, ICON_AUTO);
    draw_column(2, "TYPE", at >= n ? "ADD" : q && q <= CH_QMAX ? chrd->names[q] : "AUTO", "", VAL(2u),
                at < n ? (int32_t)q * 1000 / (int32_t)CH_QMAX : -1, ICON_AUTO);
    draw_column(3, "LEN", len, "", VAL(3u), (int32_t)(n - 1u) * 1000 / 7, ICON_AUTO);
}
static void ch_steps_columns(void)
{
    uint32_t tr = song.sel % TESSERA_TRACKS, n, at;
    char s[4], v[6], len[4];
    int32_t x;
    if (!ch_page_on(GR_CHSTEPS)) return;
    n = ch_steps_len(), at = ch_step_at();
    x = tessera.ch_stp[tr][at];
    fmt_int(s, (int32_t)at + 1);
    v[0] = x < 0 ? '-' : '+';
    fmt_int(v + 1, x < 0 ? -x : x);
    fmt_int(len, (int32_t)n);
    draw_column(0, "STEP", s, "", VAL(0u), (int32_t)at * 1000 / (TESS_CH_SLEN - 1), ICON_AUTO);
#if TESS_CH_SQ
    if (chs_layer_on()) {                               /* (OCT- held: the step's TYPE and INV) */
        static const char *const INV[4] = {"ROOT", "INV1", "INV2", "INV3"};
        uint32_t q = tessera.ch_sq[tr][at] & TESS_SQ_TYPE, i = (uint32_t)tessera.ch_sq[tr][at] >> TESS_SQ_INV;
        draw_column(1, "TYPE", q && q <= CH_QMAX ? N_CHRD[q] : "AUTO", "", VAL(1u), (int32_t)q * 1000 / CH_QMAX, ICON_AUTO);
        draw_column(2, "INV", INV[i & 3u], "", VAL(2u), (int32_t)i * 1000 / 3, ICON_AUTO);
        draw_column(3, "", "", "", T_DIM, -1, ICON_NONE);
        return;
    }
#endif
#if TESSERA_MIDI_ONLY
    draw_column(1, "TRANS", x ? v : "0", "", tessera.ch_by[tr] == TESS_CB_STEPS ? VAL(1u) : T_DIM, (x + 12) * 1000 / 24,
                ICON_AUTO);                             /* (dim: plays with MOVE BY STEPS only) */
#else
    draw_column(1, "TRANS", x ? v : "0", "", VAL(1u), (x + 12) * 1000 / 24, ICON_AUTO);
#endif
    draw_column(2, "LEN", len, "", VAL(2u), (int32_t)(n - 1u) * 1000 / (TESS_CH_SLEN - 1), ICON_AUTO);
    draw_column(3, "IN", tessera.ch_odeg[tr] ? "DEG" : "ST", "", VAL(3u), tessera.ch_odeg[tr] * 1000, ICON_AUTO);
}
#endif
static void draw_columns(void)
{
    draw_columns_();
    col_sh = 0;
}

/* SIM CONTROL (panel_link.c pn.sim, ui_input.c sim_input): the panel plays the web simulator; how to take it back, and FX + GLO
 * held as a bar filling for PN_SIM_EXIT_MS */
static void draw_sim(void)
{
    static uint32_t shown;
    uint32_t w = pn.sim.on == 2u ? 200u : pn.sim.t0 ? (fm1_ms - pn.sim.t0) * 200u / PN_SIM_EXIT_MS : 0u;
    if (w > 200u)
        w = 200u;
    if (ui.force) {
        lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
        ui.head_sig = ~0u;
        draw_text_box(0, 60, 240, &AF_M, "SIM CONTROL", T_THEME, 1);
        draw_text_box(0, 96, 240, &AF_S, "THE PANEL PLAYS", T_TEXT, 1);
        draw_text_box(0, 114, 240, &AF_S, "THE SIMULATOR", T_TEXT, 1);
        draw_text_box(0, 150, 240, &AF_S, "HOLD FX + GLO", T_MID, 1);
        draw_text_box(0, 168, 240, &AF_S, "TO TAKE IT BACK", T_MID, 1);
        shown = ~0u;
    }
    if (w != shown) {
        lcd_fill(20, 200, 200, 6, T_DIM);
        if (w)
            lcd_fill(20, 200, w, 6, T_THEME);
        shown = w;
    }
}

/* UPDATE MODE countdown (main.c: OCT- + OCT+ held): over everything, the menu and the dialogs too */
static void draw_uboot(void)
{
    static uint8_t shown;
    char d[4] = {(char)('0' + ui.uboot % 10u), 0, 0, 0};
    if (!ui.force && shown == ui.uboot)
        return;
    shown = ui.uboot;
    lcd_fill(0, H_HEAD, 240, 240 - H_HEAD, T_BG);
    ui.head_sig = ~0u;
    draw_text_box(0, 76, 240, &AF_M, "UPDATE MODE IN", T_TEXT, 1);
    draw_text_box(0, 102, 240, &AF_L, d, T_THEME, 1);
    draw_text_box(0, 150, 240, &AF_S, "LET GO TO CANCEL", T_MID, 1);
    ui.force = 0;
    scr_shown();
}

/* the OCT- / OCT+ dialog: what it does (ui.confirm, ui.confirm_trk) on two lines, on a surface */
#define DLG_X 16
#define DLG_Y 58
#define DLG_W 208
#define DLG_H 124
static void confirm_text(char *a, char *b)
{
    uint32_t k = ui.confirm_trk;
    b[0] = 0;
    switch (ui.confirm) {
    case CF_CLEAR_TRK:
        str_cpy(a, "CLEAR TRACK 1?", 24);
        a[12] = (char)('1' + k % NTRK);
        break;
    case CF_OVR_PROJ:
        str_cpy(a, "OVERWRITE PROJECT A?", 24);
        a[18] = (char)('A' + (k & 3u));
        if (!project_name(k & 3u, b) || !b[0])          /* the project's name, else what SONG plays from it */
            str_cpy(b, "Its song and patterns change", 32);
        break;
    case CF_ERASE_PROJ:
        str_cpy(a, "ERASE PROJECT A?", 24);
        a[14] = (char)('A' + (k & 3u));
        if (!project_name(k & 3u, b) || !b[0])
            str_cpy(b, "Its song and patterns go", 32);
        break;
    case CF_DEL_ROW:
        str_cpy(a, "DELETE SONG ROW?", 24);
        break;
    case CF_CLEAR_SONG:
        str_cpy(a, "CLEAR SONG ORDER?", 24);
        break;
    case CF_NEW_SONG:                                   /* what is lost */
        str_cpy(a, "START A NEW SONG?", 24);
        str_cpy(b, "Unsaved changes", 24);
        break;
    case CF_PRINT:                                      /* REC held on a generator track with steps (capture_take) */
        str_cpy(a, "REPLACE STEPS?", 24);
        str_cpy(b, "With the generator's bars", 32);
        break;
    case CF_TAKE_JAM:                                   /* the rows it replaces */
        str_cpy(a, "SONG FROM JAM?", 24);
        fmt_int(b, (int32_t)chain_config.count);
        str_cpy(b + str_len(b), " rows replaced", 16);
        break;
    case CF_INIT_SOUND:
        str_cpy(a, TESSERA_MIDI_ONLY ? "RESET THE SETTINGS?" : "INITIALIZE SOUND?", 24);
        break;
    case CF_DEL_PAT:                                    /* PATTERNS: the track's pattern, its notes and motion */
        str_cpy(a, "DELETE PATTERN 1?", 24);
        a[15] = (char)('1' + trk[k % NTRK].pattern % NPAT);
        str_cpy(b, "Track 1 \xB7 notes and motion", 32);
        b[6] = (char)('1' + k % NTRK);
        break;
    case CF_PASTE_PAT:                                  /* PATTERNS' Copy to over a pattern in use */
        str_cpy(a, "REPLACE PATTERN 1?", 24);
        a[16] = (char)('1' + ui.ptc_dst % NPAT);
        str_cpy(b, "Track 1 \xB7 with pattern 1", 32);
        b[6] = (char)('1' + k % NTRK);
        b[str_len(b) - 1u] = (char)('1' + ui.ptc_src % NPAT);
        break;
    case CF_CLEAR_MOTION:
        str_cpy(a, "CLEAR T1 MOTION?", 24); a[7] = (char)('1' + k % NTRK);
        break;
    case CF_OVR_USER:
        if (user_old_bank(k)) { str_cpy(a, "REPLACE OLD BANK?", 24); str_cpy(b, "All 16 old slots replaced", 32); break; }
        str_cpy(a, "OVERWRITE ", 24);
        user_label(a + str_len(a), k);
        str_cpy(a + str_len(a), "?", 2);
        user_name(k, b);                             /* the sound stored there */
        break;
    case CF_IMPORT:
        for (uint32_t slot = sx_import.first; slot < sx_import.first + sx_import.count; slot++) {
            if (sx_import.general ? up_old_bank(slot) : native_old(sx_import.engine, slot)) {
                str_cpy(a, "REPLACE OLD BANKS?", 24); str_cpy(b, "All slots in old banks replaced", 32); return;
            }
        }
        str_cpy(a,"OVERWRITE USER SLOTS?",24);
        fmt_int(b,sx_import.count);str_cpy(b+str_len(b)," incoming patches",20);break;
    case CF_BULK_ERASE:
        str_cpy(a,"ERASE SELECTED PRESETS?",24);
        str_cpy(b,"Selected slots will be empty",32);break;
    case CF_ERASE_USER:
        if (user_old_bank(k)) { str_cpy(a, "ERASE OLD BANK?", 24); str_cpy(b, "All 16 old slots erased", 32); break; }
        str_cpy(a, "ERASE ", 24);
        user_label(a + str_len(a), k);
        str_cpy(a + str_len(a), "?", 2);
        user_name(k, b);
        break;
#if MELODEE_USB_HOST && TESSERA_MIDI_ONLY
    case CF_USB_HOST:                                   /* (ui_input.c uh_boot_ask: no computer on the port) */
        str_cpy(a, "TURN ON USB HOST?", 24);
        str_cpy(b, "No computer: play USB gear", 32);
        break;
#endif
    case CF_OLD_SETTINGS:
        str_cpy(a, "REPLACE OLD SETTINGS?", 24);
        str_cpy(b, "Old settings/template replaced", 32);
        break;
    case CF_OLD_TEMPLATE:
        str_cpy(a, "REPLACE OLD TEMPLATE?", 24);
        str_cpy(b, "Old settings/template replaced", 32);
        break;
    default:
        str_cpy(a, "CLEAR T1 SEQUENCE?", 24);     /* the header (T1..T4) is hidden */
        a[7] = (char)('1' + k % NTRK);
        break;
    }
}
/* the question (docs/design: mock/r5_pages, ref/dialog): a card over the page dimmed (ui_draw: drawn under cv_dim):
 * the warning in a tinted ring, the question in words, its detail, OCT- as "↶ No" and OCT+ as "✓ Yes" (the track's
 * colour) */
static void confirm_words(char *s)                      /* "OVERWRITE PROJECT A?" -> "Overwrite project A?" */
{
    uint32_t i;
    for (i = 1; s[i]; i++) {
        int single = s[i - 1] == ' ' && (s[i + 1] == '?' || !s[i + 1]);   /* (a slot's letter at the end) */
        if (s[i] >= 'A' && s[i] <= 'Z' && !single)
            s[i] = (char)(s[i] + 32);
    }
}
static void draw_confirm(void)
{
    char a[24], b[32];
    confirm_text(a, b);
    confirm_words(a);
    mo_confirm(a, b);
}

#include "ui_pages.c"                                   /* the redesign's other pages (R5) */
#include "ui_list.c"                                    /* list pages */
#include "ui_popup.c"                                   /* action sheets, pickers */
#include "ui_slots.c"                                   /* PROJECT, USER, the STOREs: their slots */
#include "ui_motion.c"                                  /* MOTION: its lanes */
#include "ui_scales.c"                                  /* SCALES: a screen of its own */
#include "ui_awake.c"                                   /* AWAKE's step entry on GEN */
#include "ui_mono.c"                                    /* the Mono look */
static int own_screen(void)                             /* a page drawn whole by its own code, no cards or footer */
{
    uint32_t g = cur_page()->graph;
    return !ui.home && ((!TESSERA_MIDI_ONLY && g == GR_BROWSE) || g == GR_PATGRID || g == GR_SONG || g == GR_SCALE_PICKER);
}
/* the foot has the page tabs, the header then no dots: the sound's strip (ui_pages.c pv_sound) on the pages pv_draw
 * draws with it, draw_foot's second row on the rest (not the notes', which end before it); not MIXER's, MOD's or
 * CORDS' (no foot) */
static int foot_tabs_on(void)
{
    uint32_t k = pv_kind(), g = cur_page()->graph;
    if (ui.home || own_screen())
        return 0;                                       /* (Mono: a slot page has its family's tabs too, as its
                                                         * neighbours, PROJECT / USER / STORE and the lists: Theo
                                                         * 2026-11-24; MOTION too, 2026-11-26) */
    if (k == PV_NONE)
        return !(g == GR_ROLL && (!grid_on() || live_rec_sel()));
    return k == PV_CURVE || k == PV_RINGS || k == PV_FADERS || k == PV_NOTES || k == PV_GRID || k == PV_CORDS;
}
/* the page (or Stage): its own screen, the redesign's, else its cards, panel and footer */
static void draw_page(void)
{
    if (!ui.home && !page_visible(ui.page)) {          /* an OP page (DIGITAL's, retired): EDIT 1 */
        ui.page = (uint8_t)page_first(FAM_EDIT);
        page_entered();
    }
    cursor_fix();
    if (!own_screen() && slot_kind()) {          /* a slot page (ui_slots.c) */
        slot_draw();
    } else if (!own_screen() && motion_page()) {        /* MOTION's lanes (ui_motion.c) */
        motion_draw();
    } else if (!own_screen() && list_on()) {            /* a list page (ui_list.c) */
        list_draw();
    } else if (!own_screen() && (pv_kind() == PV_CURVE || pv_kind() == PV_RINGS || pv_kind() == PV_NOTES)) {   /* Mono:
                                                         * the knob pages, NOTES */
        mono_page();
        return;
    } else if (!own_screen() && pv_kind()) {            /* the redesign's other pages (ui_pages.c) */
        pv_draw();
    } else if (own_screen()) {                          /* the browser, PATTERNS, SONG: screens of their own */
        if (!TESSERA_MIDI_ONLY && cur_page()->graph == GR_BROWSE)
            browser_draw();
        else if (cur_page()->graph == GR_SCALE_PICKER)
            scales_draw();
        else if (cur_page()->graph == GR_SONG)
            song_draw();
        else {
            draw_head();
            patterns_draw();
        }
    } else {
        if (!ui.home) {                                 /* Mono: the whole page, its footer too (ui_mono.c) */
            mono_page();
            return;
        }
        mono_stage();                                   /* .. Stage too */
        return;
    }
    melodee_dbg.stage = 6;
}
/* MENU > IDLE LANDSCAPE: IDLE_MS untouched while playing, on a page with nothing over it, the screen moves to
 * LANDSCAPE, as it is (no page_entered: the page left keeps its state); the first touch only goes back (screen.c
 * scr_input). The screen reader hears nothing of either (ui_speak.c) */
static void scr_idle(void)
{
    uint32_t i;
    if (!TEXT_IDLE(TEXT_IDLE_LAND) || scrn.land || !song.playing || ui.menu || ui.confirm || ui.layer || pop.on ||
        name_on() || (int32_t)(fm1_ms - scrn.idle) < (int32_t)IDLE_MS)
        return;
    for (i = 0; i < NPAGES && PAGES[i].graph != GR_LAND; i++) ;
    if (i >= NPAGES || (!ui.home && ui.page == i))
        return;
    scrn.land = (uint8_t)(1u + ui.home);
    scrn.land_pg = ui.page;
    ui.home = 0;
    ui.page = (uint8_t)i;
    ui.force = 1;
}
static void ui_draw_frame(void);
static void ui_draw(void)                               /* (gfx.c: the fills wait for the frame's canvases) */
{
    gfx_frame(1);
    ui_draw_frame();
#if TESSERA_MIDI_ONLY
    if (dice.frame != 0xFFu)
        mo_dice();                                      /* (DICE's roll over whatever is shown: seq_tools.c) */
#endif
    gfx_frame(0);
}
static void ui_draw_frame(void)
{
    if (boot_work.state) {
        scrn.idle = fm1_ms;                          /* maintenance/errors never sleep or get covered */
        if (ui.force) { boot_work_draw(); ui.force = 0; }
        return;
    }
    if (!scr_frame()) return;
    if (!pn.sim.on && !ui.uboot) scr_idle();
    ui.frame++;
    UZ(uz_frame());                                     /* (a forced frame: the screen's zones drawn anew) */
    if (palette_track(song.sel))                       /* THEME is the selected track's colour */
        ui.force = 1;
    if(seq_counting()) { char text[24]="COUNT IN ";fmt_int(text+9,(int32_t)cin_left);
        ui_message(text); }
    else if(!memcmp(ui.msg,"COUNT IN ",9))ui.msg_t=0;

    if (ui.uboot) {
        draw_uboot();
        draw_head();
        return;
    }
    if (pn.sim.on) {
        draw_sim();
        draw_head();
        ui.force = 0;
        return;
    }
    if (ui.menu) {
        draw_menu();
        ui.force = 0;
        return;
    }
    if (ui.confirm) {                                   /* the OCT- / OCT+ dialog */
        if (ui.force) {                                 /* over the page, dimmed (each canvas darkened as it goes) */
            uint8_t cf = ui.confirm;
            ui.confirm = 0;
            cv_dim = cv_under = 1;
            draw_page();
            cv_dim = cv_under = 0;
            ui.confirm = cf;
            ui.force = 1;
            draw_confirm();
            ui.force = 0;
        }
        draw_head();                                    /* recording remains visible over confirmations */
        return;
    }
    if (help.on) {                                      /* ARP held + a knob: its help over the page, dimmed (ui_help.c) */
        if (ui.force) {
            cv_dim = cv_under = 1;
            draw_page();
            cv_dim = cv_under = 0;
            ui.force = 1;
            help_draw();
            ui.force = 0;
        } else if (help.card) {
            help_draw();                                /* (a scroll or a size: the card alone, no flicker) */
        }
        draw_head();
        return;
    }
    if (msc.on) {                                       /* FX held + a knob: the four knobs' mod amounts (ui_modsc.c) */
        if (ui.force) {
            cv_dim = cv_under = 1;
            draw_page();
            cv_dim = cv_under = 0;
        }
        if (ui.force || msc.card) {                     /* (a turn: the card alone, no flicker) */
            ui.force = 1;
            msc_draw();
            ui.force = 0;
        }
        msc.card = 0;
        draw_head();
        return;
    }
    if (smap.on && (ui.home || cur_page()->fam != FAM_EDIT || ui.layer))
        smap.on = 0;
    if (smap.on) {                                      /* an engine's map (ui_sections.c) */
        smap_draw();
        ui.force = 0;
        return;
    }
    pick_poll();
    if (pop.on) {                                       /* a popup over the page, dimmed (ui_popup.c); a knob's picker
                                                         * over it as it is (it comes with every turn of a list knob:
                                                         * dimming sent the whole screen twice, ~150 ms on the SPI) */
        if (ui.force) {
            cv_dim = pop.on != POP_PICK;
            cv_under = 1;
            draw_page();
            cv_dim = cv_under = 0;
            ui.force = 1;
        } else if (pop.on == POP_PICK) {
#if TESSERA_MIDI_ONLY
            draw_head();                                /* (its message: MODS' OCT- + KNOB 3 names each CC as it turns,
                                                         * the list open; drawn when it changed) */
#endif
        }
        melodee_dbg.stage = 7;
        pop_draw();
        ui.force = 0;
        return;
    }
    if (name_on()) {                                    /* NAME: a user preset's or a project's (ui_name.c) */
        name_draw();
        return;
    }
    if (new_on()) {                                     /* NEW SONG (ui_new.c) */
        new_draw();
        return;
    }
    if (ui.layer) {                                     /* a layer's map over the page (ui_layer.c) */
        if (ui.force)
            draw_frame(0);
        draw_head();
        draw_layer();
        if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
            str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
            ui.msg2[0] = 0;
            ui.msg_t = 60;
        }
        if (ui.hot_t)
            ui.hot_t--;
        if (ui.bpm_t)
            ui.bpm_t--;
        ui.force = 0;
        return;
    }
    draw_page();
    if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {     /* the second message (ui_notices) */
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
    if (ui.bpm_t)
        ui.bpm_t--;
    if (ui.hot_t > 1u || (ui.hot_t && (LARGE_MODE != LARGE_ON ||
                                       (uint16_t)(fm1_ms - ui.hot_ms) >= LARGE_HOLD_MS)))
        ui.hot_t--;                                     /* (LARGE VALUE ON: large until LARGE_HOLD_MS after the turn) */
    ui.force = 0;
    scr_shown();
}
