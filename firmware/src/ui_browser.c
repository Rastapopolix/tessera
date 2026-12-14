/* SPDX-License-Identifier: GPL-3.0-only */
/* SAVE > PRESETS, the sound browser, a screen of its own drawn to the redesign's mockup (docs/design: concept_screens
 * 2, ref/browser): two columns. At the top the track and the list in its colour, the list's length (a message in its
 * place while there is one). Left, LIST (KNOB 1): ALL, the favourites, RECENT and the categories, the one shown lifted
 * and marked in the track's colour. Right, its sounds (KNOB 2, PRESETS): the one shown in a lifted card (its engine,
 * its place), two before it and three after, fading; the place as a scrollbar; while a fast turn browses (the sound
 * loads when the knob rests) its acceleration as a badge (x4). At the foot the favourite's star (KNOB 3) and the keys:
 * OCT- back (the sound from before the browser, when it loaded one), OCT+ keep; both go back to Stage.
 * Each part remembers what it drew and redraws when that changes. Included by ui_draw.c */
#define BR_TOP_H 26                                     /* the top: rows 0 .. 25 */
#define BR_BODY_H 178                                   /* the columns: rows 26 .. 203 */
#define BR_SIDE_W 72                                    /* LIST: x 0 .. 71, its rule at 70 */
#define BR_LIST_W 166                                   /* the sounds: x 72 .. 237 (a canvas: 166 x 178 fits CV_MAX) */
#define BR_SIDE_ROWS 11u                                /* LIST rows shown */


/* LIST's names on the screen; the categories by CAT_*, the engines as they are named everywhere (FM6, ORACLE) */
static const char *const BR_CAT[CAT_N] = {"-", "Bass", "Lead", "Pad", "Pluck", "Keys", "Drums", "FX", "Other",
                                          "Organ", "Strings", "Brass", "Wind", "Bells"};
static const char *browser_list_name(uint32_t m)
{
    return m == LM_ALL ? "All" : m == LM_FAV ? "Faves" : m == LM_RECENT ? "Recent" : m >= LM_ENG ? list_name(m) :
           BR_CAT[m - LM_CAT < NELEM(CAT_ORDER) ? CAT_ORDER[m - LM_CAT] : CAT_OTHER];
}
static int browser_shown_fav(void)                      /* the sound shown is a favourite */
{
    uint32_t k, src;
    if (!browse_pending())
        return preset_favorite();
    src = preset_at(brw.n, &k);
    return favorite_has(src, k);
}
static int browser_can_back(void) { return browse_loads != browse_mark || browse_pending(); }

/* the top: "2 · BASS" in the track's colour, the list's length (or the message) at the right */



/* the foot: the star (KNOB 3: the sound shown a favourite), the keys OCT- back and OCT+ keep */

static void browser_draw(void)
{
    uint32_t total, cur = preset_pos(&total);
    mo_browser(cur, total);
}

/* OCT+ keeps the sound shown (a pending one loads now), OCT- goes back to the one from before the browser (the loads
 * since are one undo level: ui.c load_begin); either way back to Stage, or to the list whose Sound row opened it */
static void browser_key(int keep)
{
    if (keep) {
        browse_commit();
    } else if (browser_can_back()) {
        brw.on = 0;
        if (browse_loads != browse_mark)
            undo_step(0);
    }
    if (drill_to == 3u && drill_pg < NPAGES) {
        ui.page = drill_pg;
        page_entered();                                 /* (drill_to 0 again) */
        return;
    }
    go_home();
}

#if TESS_HAS_POINTER
/* a sound of the browser (r rows from the one shown) dragged onto track tr's row on the TRACKS screen: that track loads
 * it, as a pick on it would (its engine, then the preset; a user slot through the selected track's own load), and joins
 * RECENT; the selected track stays selected and its browsing goes on */
static void browse_drop(int32_t r, uint32_t tr)
{
    uint32_t total, at, src, k, sel = song.sel;
    int32_t n;
    if (ui.home || cur_page()->graph != GR_BROWSE || tr >= NTRK)
        return;
    at = preset_pos(&total);
    n = (int32_t)at + r;
    if (!total || at >= total || n < 0 || n >= (int32_t)total)
        return;
    if (tr == sel) {                                    /* (its own row: as OK on that sound) */
        brw.on = 0;
        preset_go((uint32_t)n);
        ui.force = 1;
        return;
    }
    src = preset_at((uint32_t)n, &k);
    if (src == USER_NATIVE_FM) {
        native_load(ENGI_FM6, k, tr);
    } else if (src == USER_GENERAL) {
        song.sel = (uint8_t)tr;                         /* (up_load is the selected track's: a moment that one) */
        up_load(k);
        song.sel = (uint8_t)sel;
    } else {
        if (src != trk[tr].eng_req)
            set_engine_of(&trk[tr], src);
        apply_preset_to(&trk[tr], k);
    }
    recent_push(src, k);
    {
        char b[16];
        str_cpy(b, "T", sizeof b);
        fmt_int(b + 1, (int32_t)tr + 1);
        ui_say(b, " LOADED");
    }
    ui.force = 1;
}
#endif
