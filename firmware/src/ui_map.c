/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* GLO > MAP (Tessera MIDI; entries.c tessera_map): the piece worked out from PLAY with its settings as they are now, a
 * column a phrase (a run of them past 100), left to right. Over the whole page below the header (no dials, as
 * LANDSCAPE): the FORM's letters where a section begins; the planned energy, a bar a column (LENGTH FREE: FREE); a row
 * a track that Entries may move (one with notes, not an ANCHOR), its bar where it plays, dotted where it is out, dim
 * where muted by hand; the ANCHORs together as BED. A section's start: a notch down every row. Played columns dim, the
 * phrase playing under a caret. The foot: what comes next (playing), the piece's phrases and length (stopped), or, with
 * KNOB 1 turned, the column under the cursor. Worked out again only when something it reads changes (map_sig).
 * It edits too, at the cursor: KNOB 2 a track (its name on a box), KNOB 3 that track's cell in ENTRIES' grid for the
 * letter there (the stretches it counts in between two lines), KNOB 4 how many phrases that place of the FORM holds
 * (CHAIN's REPEAT); OCT- held, KNOB 4 the energy there (the PIECE's SHAPE USER, the nearest of its eight points). The
 * cursor hidden, a knob's first detent only shows it. While it shows, the white keys pick tracks and OCT+ plays the
 * piece from its phrase (entries.c tessera_map_play).
 * Included by ui_mono.c */
#define MAP_X 18                                        /* the map's columns: x 18 .. 117 */
#define MAP_W 100
#define MAP_ROW0 28                                     /* the first track's row; 9 a row, 8 at most */
#define MAP_DY 9
#define MAP_ROWS 8u
#define MAP_CUR_MS 4000u                                /* the cursor shows this long after KNOB 1 rests */
#define MAP_EDIT_MS 10000u                              /* .. with a track picked, a REPEAT or the energy turned */
enum { MF_LOOK, MF_CELL, MF_REP, MF_EN };               /* the foot at the cursor: the phrase, the track's cell, the REPEAT,
                                                         * the energy */

static tess_map_t mp_map;
static struct {
    uint32_t sig, t;                                    /* what the map was worked out from; KNOB 1 last turned (ms) */
    int32_t cur;                                        /* the cursor's column */
    uint8_t pick, foot;                                 /* a track is picked (song.sel); MF_* */
    uint8_t place, pt;                                  /* KNOB 4: the FORM's place it sets; USER's point */
} mp;

static int map_cur_on(void) { return mp.t && fm1_ms - mp.t < (mp.pick || mp.foot ? MAP_EDIT_MS : MAP_CUR_MS); }
/* the page shown with its cursor: the white keys and OCT+ are the map's */
static int map_keys_on(void)
{
    return !ui.home && !ui.menu && !ui.confirm && !ui.layer && !pop.on && cur_page()->graph == GR_MAP && map_cur_on() && mp_map.cols;
}
static uint32_t map_now_col(void) { return mp_map.now == 0xFFFFFFFFu ? 0u : mp_map.now / (mp_map.per ? mp_map.per : 1u); }

/* everything the map reads: the CHAIN's, Entries' and the PIECE's settings, the SEEDs and MODEs, each track's steps,
 * MUTE and length, the tempo; playing, the phrase and what AUTO has heard */
static uint32_t map_sig(void)
{
    uint32_t h = 2166136261u, i;
    const uint8_t *p = (const uint8_t *)&tessera.fc_form, *e = (const uint8_t *)(tessera.pl_user + 8);
    for (; p < e; p++) h = (h ^ *p) * 16777619u;
    for (i = 0; i < TESSERA_TRACKS; i++) {
        h = (h ^ tessera.seed[i] ^ (uint32_t)tessera.mode[i] << 16 ^ (uint32_t)trk[i].p[P_MUTE] << 24) * 16777619u;
        h = (h ^ steps_hash(&trk[i]) ^ (uint32_t)trk[i].p[P_SLEN]) * 16777619u;
#if TESS_ET_REL
        h = (h ^ tessera.et_rel[i]) * 16777619u;
#endif
    }
    h = (h ^ (uint32_t)song.g[G_BPM] ^ (uint32_t)song.playing << 16) * 16777619u;
    if (song.playing) h = (h ^ bar_n / fc_bars() ^ et_live.heard << 20) * 16777619u;
    return h | 1u;
}
/* for mo_signature: the map worked out again if it changed; what is drawn (the cursor, the phrase playing) */
static uint32_t map_ui_sig(void)
{
    uint32_t s = map_sig();
    if (s != mp.sig) {
        tessera_map(&mp_map);
        mp.sig = s;
    }
    if (mp.cur >= (int32_t)mp_map.cols) mp.cur = mp_map.cols ? (int32_t)mp_map.cols - 1 : 0;
    return s ^ (uint32_t)map_cur_on() << 3 ^ (uint32_t)mp.cur << 4 ^ map_now_col() << 12 ^
           (uint32_t)(mp.pick | mp.foot << 1 | mp.place << 3 | mp.pt << 5) << 20 ^ song.sel << 28;
}
static uint32_t map_let(uint32_t c) { return mp_map.let[c] & 3u; }   /* (3: FORM OFF) */
static uint32_t map_cell_let(uint32_t c) { return map_let(c) < 3u ? map_let(c) : 0u; }   /* (FORM OFF plays A's cells) */
static void map_touch(uint32_t foot) { mp.t = fm1_ms ? fm1_ms : 1u; mp.foot = (uint8_t)foot; }
/* the cursor shown if it was not, at the column playing: 1 then (a knob's first detent changes nothing) */
static int map_show(void)
{
    if (map_cur_on()) return 0;
    mp.cur = (int32_t)map_now_col();
    if (mp.cur >= (int32_t)mp_map.cols) mp.cur = mp_map.cols ? (int32_t)mp_map.cols - 1 : 0;
    mp.pick = mp.foot = 0;
    return 1;
}
static void map_pick(uint32_t tr)
{
    track_select(tr);
    mp.pick = 1;
    map_touch(MF_CELL);
}
/* KNOB 2: the next track down the rows (the ones Entries moves, then BED's), or up */
static void map_pick_knob(int32_t s)
{
    uint32_t i, n = 0, pass, at = 0xFFu;
    uint8_t l[TESSERA_TRACKS];
    for (pass = 0; pass < 2u; pass++)
        for (i = 0; i < TESSERA_TRACKS; i++)
            if ((mp_map.used >> i & 1u) && (mp_map.anchors >> i & 1u) == pass) {
                if (i == song.sel) at = n;
                l[n++] = (uint8_t)i;
            }
    if (!n) return;
    map_pick(l[at == 0xFFu ? (s > 0 ? 0 : n - 1u) : !mp.pick ? at : (uint32_t)clamp((int32_t)at + s, 0, (int32_t)n - 1)]);
}
/* a KNOB (oct: OCT- held): 1 the cursor, a column a detent (shown first at the column playing); 2 the track; 3 its cell;
 * 4 the REPEAT, or the energy */
static void map_knob(uint32_t k, int32_t s, int oct)
{
    int first = map_show();
    uint32_t c = (uint32_t)mp.cur;
    if (!mp_map.cols || !s) return;
    if (k == 0u) {
        mp.cur = clamp(mp.cur + s, 0, (int32_t)mp_map.cols - 1);
        map_touch(mp.pick ? MF_CELL : MF_LOOK);
    } else if (k == 1u) {
        map_pick_knob(s);
    } else if (k == 2u) {
        uint32_t x = TX_ET_CELLA + map_cell_let(c);
        if (!(mp_map.used >> song.sel & 1u)) {          /* (an empty track has no row: the first that has) */
            map_pick_knob(1);
            return;
        }
        if (!first && mp.pick) tessera_param_set(song.sel, x, tessera_param_get(song.sel, x) + s);
        map_pick(song.sel);
    } else if (oct) {
        if (!mp_map.planned || tessera.pl_shape != PL_USER) {
            ui_message(mp_map.planned ? "SHAPE NOT USER" : "PIECE IS FREE");
            map_touch(mp.pick ? MF_CELL : MF_LOOK);
            return;
        }
        mp.pt = (uint8_t)(((2u * c + 1u) * (PL_POINTS - 1u) + mp_map.cols) / (2u * mp_map.cols));   /* (the nearest) */
        if (!first) tessera_param_set(0, TX_PL_USER1 + mp.pt, (int32_t)tessera.pl_user[mp.pt] + accel(EN_K4, s, 100));
        map_touch(MF_EN);
    } else {
        if (map_let(c) > 2u) {
            ui_message("FORM IS OFF");
            map_touch(mp.pick ? MF_CELL : MF_LOOK);
            return;
        }
        if (mp.foot != MF_REP) {                        /* (this place until KNOB 1 moves on, wherever the map's columns
                                                         * go; the cursor on its section's first phrase) */
            mp.place = mp_map.let[c] >> 2 & 3u;
            if (mp_map.per == 1u)
                while (mp.cur && !(mp_map.let[mp.cur] & 0x80u)) mp.cur--;
        }
        if (!first) tessera_param_set(0, TX_FC_REP1 + mp.place, (int32_t)tessera.fc_rep[mp.place & 3u] + s);
        map_touch(MF_REP);
    }
}
static uint32_t map_help_tx(uint32_t k)                  /* (the help card: KNOB 3 or 4's setting at the cursor) */
{
    uint32_t c = mp.cur < (int32_t)mp_map.cols ? (uint32_t)mp.cur : 0u;
    return k == 2u ? TX_ET_CELLA + map_cell_let(c) : oct_dn_only() ? TX_PL_USER1 + (mp.pt & 7u) :
                                                                   TX_FC_REP1 + (mp_map.let[c] >> 2 & 3u);
}
/* the cursor shown: white key n picks track n */
static void map_keys(uint32_t pressed)
{
    uint32_t k, n;
    if (fm1_in.notes) mp.t = fm1_ms ? fm1_ms : 1u;      /* (held: the cursor stays, so letting go plays nothing) */
    for (k = 0; k < 27u; k++) {
        if (!(pressed >> k & 1u) || key_black(k) || (n = key_place(k)) >= TESSERA_TRACKS) continue;
        if (mp_map.used >> n & 1u) map_pick(n);
        else {
            char m[12] = "T  EMPTY";
            m[1] = (char)('1' + n);
            ui_message(m);
        }
        ui.force = 1;
    }
}
/* OCT+ with the cursor shown: the piece from its phrase */
static void map_play(void)
{
    char m[20] = "FROM PHRASE ";
    uint32_t p = (uint32_t)mp.cur * mp_map.per;
    if (chain_busy() || seq_counting()) return;
    if (song.g[G_CLOCK] && midi_clock.mode) {
        ui_message("CLOCK IS EXT");
        return;
    }
    if (!tessera_map_play(&mp_map, p)) return;
    transport_req = 4;
    fmt_int(p < 999u ? m + 12 : m + 6, (int32_t)p + 1);   /* (the header holds 15: "FROM P1200") */
    ui_message(m);
    mp.t = 0;                                           /* (the foot: what comes next) */
    ui.force = 1;
}

/* phrase p's time from PLAY in seconds at the TEMPO (4 beats a bar) */
static uint32_t map_secs(uint32_t p)
{
    uint32_t bpm = (uint32_t)song.g[G_BPM];
    return p * mp_map.bars * 240u / (bpm ? bpm : 120u);
}
static void map_add(char *b, uint32_t size, const char *w, int32_t n)   /* " w" (or " n", w 0) after b */
{
    uint32_t l = str_len(b);
    if (l + 1u >= size) return;
    b[l++] = ' ';
    if (w) str_cpy(b + l, w, size - l);
    else fmt_int(b + l, n);
}
/* the tracks of m after b: "2 5" (said: "T2 T5"), packed "25" when spaced would pass 20 characters */
static void map_trks(char *b, uint32_t size, uint32_t m, int say)
{
    uint32_t i, n = str_len(b), sp = (uint32_t)say, k = 0;
    for (i = 0; i < TESSERA_TRACKS; i++) k += m >> i & 1u;
    sp |= n + 2u * k <= 21u;
    for (i = 0; i < TESSERA_TRACKS && n + 4u < size; i++)
        if (m >> i & 1u) {
            if (sp && b[n - 1u] != '-' && b[n - 1u] != '+') b[n++] = ' ';
            if (say) b[n++] = 'T';
            b[n++] = (char)('1' + i);
        }
    b[n] = 0;
}
static void map_time(char *b, uint32_t size, uint32_t s, int say)
{
    if (!say) {
        piece_time(b + str_len(b), s);
        return;
    }
    if (s >= 3600u) {                                   /* (said: "1 HOUR 2 MINUTES", "3 MINUTES 20") */
        map_add(b, size, 0, (int32_t)(s / 3600u));
        map_add(b, size, s < 7200u ? "HOUR" : "HOURS", 0);
    }
    if (s < 60u) {                                      /* ("40 SECONDS") */
        map_add(b, size, 0, (int32_t)s);
        map_add(b, size, "SECONDS", 0);
        return;
    }
    map_add(b, size, 0, (int32_t)(s % 3600u / 60u));
    map_add(b, size, s % 3600u / 60u == 1u ? "MINUTE" : "MINUTES", 0);
    if (s < 3600u && s % 60u) map_add(b, size, 0, (int32_t)(s % 60u));
}
/* the foot's line (say: in words for the screen reader) */
static void map_line(char *b, uint32_t size, int say)
{
    const tess_map_t *m = &mp_map;
    uint32_t i, l;
    b[0] = 0;
    if (map_cur_on() && m->cols) {                      /* the cursor's column: P12 B 3:20 -2 5 */
        uint32_t c = (uint32_t)mp.cur, o = m->out[c] & m->used & ~m->anchors;
        static const char *const CELL[4] = {"AUTO", "IN", "OUT", "FADE"};
        l = m->let[c] & 3u;
        if (mp.foot == MF_REP) {                        /* KNOB 4: "B PLAYS 3 PHRASES" */
            b[0] = (char)('A' + fc_letter_at(mp.place)), b[1] = 0;
            str_cpy(b + 1, " PLAYS", size - 1u);
            map_add(b, size, 0, tessera.fc_rep[mp.place & 3u]);
            map_add(b, size, tessera.fc_rep[mp.place & 3u] == 1u ? "PHRASE" : "PHRASES", 0);
            return;
        }
        if (mp.foot == MF_EN) {                         /* OCT-, KNOB 4: "ENERGY 4 OF 8: 75%" */
            str_cpy(b, "ENERGY", size);
            map_add(b, size, 0, mp.pt + 1);
            str_cpy(b + str_len(b), " OF 8: ", size - str_len(b));
            fmt_int(b + str_len(b), tessera.pl_user[mp.pt & 7u]);
            str_cpy(b + str_len(b), "%", size - str_len(b));
            return;
        }
        str_cpy(b, say ? "PHRASE" : "P", size);
        if (say) map_add(b, size, 0, (int32_t)(c * m->per + 1u));
        else fmt_int(b + 1, (int32_t)(c * m->per + 1u));
        if (l < 3u) {
            str_cpy(b + str_len(b), say ? ", SECTION  " : "  ", size - str_len(b));
            b[str_len(b) - 1u] = (char)('A' + l);
        }
        i = str_len(b);
        str_cpy(b + i, say ? "," : " ", size - i);
        map_time(b, size, map_secs(c * m->per), say);
        if (mp.foot == MF_CELL) {                       /* a track picked, its cell there: P12 B 3:20 T4 OUT */
            const char *w = CELL[tessera_param_get(song.sel, TX_ET_CELLA + map_cell_let(c)) & 3];
            if (!say && str_len(b) + 4u + str_len(w) > 20u) b[i] = 0;   /* (no room: without the time) */
            str_cpy(b + str_len(b), say ? ", T" : " T", size - str_len(b));
            fmt_int(b + str_len(b), (int32_t)song.sel + 1);
            map_add(b, size, w, 0);
            return;
        }
        if (o) {
            str_cpy(b + str_len(b), say ? ", OUT" : " -", size - str_len(b));
            map_trks(b, size, o, say);
        }
    } else if (m->now != 0xFFFFFFFFu) {                 /* playing: 3 BARS: B +6 -2 4 */
        if (m->next_p == 0xFFFFFFFFu) {
            str_cpy(b, "NO CHANGE AHEAD", size);
            return;
        }
        i = m->next_p * m->bars - bar_n;
        fmt_int(b, (int32_t)i);
        str_cpy(b + str_len(b), i == 1u ? " BAR" : " BARS", size - str_len(b));
        if (say) str_cpy(b + str_len(b), " TO", size - str_len(b));
        else str_cpy(b + str_len(b), ":", size - str_len(b));
        if (m->next_let < 3u) {
            str_cpy(b + str_len(b), say ? " SECTION  " : "  ", size - str_len(b));
            b[str_len(b) - 1u] = (char)('A' + m->next_let);
        }
        for (i = 0; i < 2u; i++) {
            uint32_t t = i ? m->next_out : m->next_in;
            if (!t) continue;
            str_cpy(b + str_len(b), say ? "," : i ? " -" : " +", size - str_len(b));
            map_trks(b, size, t, say);
            if (say) str_cpy(b + str_len(b), i ? " OUT" : " IN", size - str_len(b));
        }
    } else if (!m->moves) {
        str_cpy(b, "ENTRIES OFF", size);
    } else {                                            /* stopped: 32 PHRASES 4:16 */
        fmt_int(b, (int32_t)m->n);
        str_cpy(b + str_len(b), say ? " PHRASES," : " PHRASES ", size - str_len(b));
        map_time(b, size, map_secs(m->n), say);
    }
}

static void mo_pic_map(void)
{
    const tess_map_t *m = &mp_map;
    uint32_t c, r, nr = 0, cw = MAP_W / (m->cols ? m->cols : 1u), played = m->now == 0xFFFFFFFFu ? 0u : map_now_col(),
                movers = m->used & ~m->anchors, bed = m->used & m->anchors;
    int32_t lx = -99, x, y, sely = -1;                  /* (the picked track's row) */
    uint8_t row[MAP_ROWS];
    char b[24];
    for (r = 0; r < TESSERA_TRACKS && nr < MAP_ROWS - (bed != 0u); r++)
        if (movers >> r & 1u) row[nr++] = (uint8_t)r;
    if (bed) row[nr++] = 0xFF;                          /* (the ANCHORs: BED) */
    mo_text("EN", 2, 19, MO_DIM);
    if (!m->planned) mo_text("FREE", MAP_X, 19, MO_DIM);
    for (r = 0; r < nr; r++) {
        char n[4] = {'T', (char)('1' + row[r]), 0, 0};
        y = MAP_ROW0 + (int32_t)(r * MAP_DY);
        if (map_cur_on() && mp.pick && (row[r] == 0xFF ? bed >> song.sel & 1u : row[r] == song.sel)) {
            sely = y;
            mo_invc(row[r] == 0xFF ? "BED" : n, row[r] == 0xFF ? 1 : 2, y, MO_HOT);
        } else if (row[r] == 0xFF) mo_text("BED", 0, y, MO_INK);
        else mo_text(n, 2, y, m->muted >> row[r] & 1u ? mo_tdim(row[r]) : MO_TRK(row[r]));
    }
    for (c = 0; c < m->cols; c++) {
        uint32_t l = m->let[c] & 3u, dim = c < played;
        x = MAP_X + (int32_t)(c * cw);
        if ((c == 0u || (m->let[c] & 0x80u)) && l < 3u && x >= lx + 6) {   /* (a letter over the one before: left out) */
            char h[2] = {(char)('A' + l), 0};
            mo_text(h, x, 11, dim ? MO_DIM : MO_INK);
            lx = x;
        }
        if (m->planned)                                 /* (at least a pixel: the plan is there) */
            mo_fill(x, 26 - 1 - (int32_t)(m->en[c] * 6u / 255u), (int32_t)cw, 1 + (int32_t)(m->en[c] * 6u / 255u),
                    dim ? MO_DIM : MO_INK);
        for (r = 0; r < nr; r++) {
            uint32_t tr = row[r], out = tr == 0xFFu ? (m->out[c] & bed) == bed : m->out[c] >> tr & 1u;
            uint16_t ink = dim ? MO_DIM : tr == 0xFFu ? MO_INK : m->muted >> tr & 1u ? mo_tdim(tr) : MO_TRK(tr);
            y = MAP_ROW0 + (int32_t)(r * MAP_DY) + 1;
            if (!out) mo_fill(x, y, (int32_t)cw, 5, ink);
            else for (int32_t i = x & 1; i < (int32_t)cw; i += 2) mo_px(x + i, y + 2, ink);   /* (dotted: out) */
        }
        if (sely >= 0 && map_cell_let(c) == map_cell_let((uint32_t)mp.cur)) {   /* where the picked cell counts */
            mo_hl(x, sely, (int32_t)cw, MO_HOT);
            mo_hl(x, sely + 6, (int32_t)cw, MO_HOT);
        }
        if (c && (m->let[c] & 0x80u) && nr)             /* a section's start: a notch down the rows */
            mo_vl(x, MAP_ROW0, (int32_t)(nr * MAP_DY), MO_BG);
    }
    if (m->now != 0xFFFFFFFFu && m->cols) {             /* the phrase playing: a caret under the energy */
        x = MAP_X + (int32_t)(played * cw + cw / 2u);
        mo_hl(x - 1, 26, 3, MO_HOT);
        mo_px(x, 27, MO_HOT);
    }
    if (map_cur_on() && m->cols) {                      /* the cursor: a dotted line down the rows where its phrase starts */
        c = (uint32_t)mp.cur;                           /* (the foot's time), left of it: cut into the bar before */
        x = MAP_X + (int32_t)(c * cw) - 1;
        for (y = MAP_ROW0 - 1; y < MAP_ROW0 + (int32_t)(nr * MAP_DY); y += 2) {
            uint32_t tr = row[(uint32_t)(y - MAP_ROW0 + 1) / MAP_DY % MAP_ROWS], yy = (uint32_t)(y - MAP_ROW0) % MAP_DY;
            uint32_t on = c && y >= MAP_ROW0 && yy >= 1u && yy <= 5u &&
                          !(tr == 0xFFu ? (m->out[c - 1u] & bed) == bed : m->out[c - 1u] >> tr & 1u);
            mo_px(x, y, on ? MO_BG : MO_HOT);
        }
    }
    map_line(b, sizeof b, 0);
    b[20] = 0;
    mo_text(b, 0, 101, map_cur_on() ? MO_HOT : MO_INK);
}
