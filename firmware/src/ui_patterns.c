/* SPDX-License-Identifier: GPL-3.0-only */
/* SEQ > PATTERNS and SEQ > SONG, screens of their own drawn to the redesign's mockups (docs/design: concept_screens 3
 * and 4, ref/patterns, ref/song).
 * PATTERNS (SEQ held, or its page): the header, then a row per track: its number in a circle (the selected one
 * filled), a cell per pattern: the one playing filled in the track's colour (how far through it at its foot), the one
 * waiting for the bar dashed, the others with something in them as three bars (their thirds' notes), empty ones an
 * outline. At the foot the song as its sections' letters (the rows with the same four patterns share one), the row
 * playing (else the one SONG picked) lit; no song yet: the rows the jam logged. KNOB k queues track k's pattern.
 * OCT+ the selected track's pattern's sheet (Copy to.., Delete pattern). Copy to: the place it goes framed in the
 * theme's colour on the track's row (the first empty one first), any knob moves it, OCT+ copies (over a pattern in
 * use: the question first), OCT- leaves.
 * SONG: its title, its length, the jam at the right (logging while patterns play without a song; REC held: TAKE);
 * the sections as columns (their letters; four at a time around the row picked, one more to add a row), a track's
 * patterns as blocks in its colour, one pattern over sections in a row as one block; the row picked marked, the
 * selected track's block in it outlined; a song playing: its playhead. At the foot the sections and bars, the row's
 * letter and repeats, how far the song has played. KNOB 1 the row, 2 the track, 3 its pattern in the row, 4 the
 * row's repeats; OCT+ plays, REC held takes the jam (ui_input.c).
 * Each part remembers what it drew. Included by ui_draw.c */

static int ptc_on(void);                                /* PATTERNS' Copy to (below) */
static uint32_t ptc_next(uint32_t from, int32_t dir);

/* ------------------------------------------------------------ shared --- */
/* pattern b of track k holds something: a note, a hit, a recorded note's step */
static int pattern_used(uint32_t k, uint32_t b)
{
    const step_t *s = b == trk[k].pattern ? trk[k].step : pattern_at(k, b)->step;
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        if (step_on(&s[i]) || (s[i].flags & SF_RECORDED))
            return 1;
    return 0;
}
/* pattern b of track k holds nothing at all: no note, no hit, no motion (Copy to there asks nothing) */
static int pattern_empty(uint32_t k, uint32_t b)
{
    uint32_t i;
    if (pattern_used(k, b))
        return 0;
    for (i = 0; i < motion.count; i++)
        if ((motion.event[i].place >> 6) == k && motion_pattern[i] == b)
            return 0;
    return 1;
}
/* track k's pattern b: its steps, length and division (the one playing: the track's own; its bank lags behind) */
static const step_t *pat_steps(uint32_t k, uint32_t b, uint32_t *len, uint32_t *div)
{
    const track_t *t = &trk[k];
    const pattern_t *p = pattern_at(k, b);
    if (b == t->pattern) {
        *len = (uint32_t)t->p[P_SLEN];
        *div = (uint32_t)t->p[P_SDIV];
        return t->step;
    }
    *len = (uint32_t)p->timing[0];
    *div = (uint32_t)p->timing[1];
    return p->step;
}
/* its bars, whole ones up (N_DIV: a step of 1/4 .. 4BAR; steps in 4 bars) */
static uint32_t pat_bars(uint32_t k, uint32_t b)
{
    static const uint8_t SPB4[] = {16, 32, 64, 128, 48, 96, 8, 4, 2, 1};
    uint32_t len, div, s;
    pat_steps(k, b, &len, &div);
    s = SPB4[div < NELEM(SPB4) ? div : 2u];
    len = len ? len : 1u;
    return (len * 4u + s - 1u) / s;
}
/* row r's letter: its four patterns' set; A the first set the song plays, B the next new one .. */
static char row_letter(const uint8_t (*pat)[NTRK], uint32_t r)
{
    uint32_t f, i, j, n = 0;
    for (f = 0; f < r && memcmp(pat[f], pat[r], NTRK); f++)
        ;
    for (i = 0; i < f; i++) {
        for (j = 0; j < i && memcmp(pat[j], pat[i], NTRK); j++)
            ;
        n += j == i;
    }
    return (char)('A' + n % 26u);
}
static uint32_t song_hash(const uint8_t (*pat)[NTRK], const uint8_t *rep, uint32_t n)
{
    uint32_t h = 2166136261u, i, k;
    for (i = 0; i < n; i++)
        for (k = 0; k <= NTRK; k++)
            h = (h ^ (k < NTRK ? pat[i][k] : 64u + rep[i])) * 16777619u;
    return h ^ n * 40503u;
}
static uint32_t fnv1(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }

/* ---------------------------------------------------------- PATTERNS --- */
#define PT_NUM_Y H_HEAD                                 /* the patterns' numbers: rows 18 .. 41 */
#define PT_ROW_Y 42                                     /* a track a row: 38 px, to 194 */
#define PT_ROW_H 38
#define PT_SONG_Y (PT_ROW_Y + 4 * PT_ROW_H)             /* the song: 194 .. 239 */
#define PT_CELL_X(b) (30 + 26 * (int32_t)(b))           /* a cell: 23 x 32 at row y 2 */

static uint32_t pt_prog(const track_t *t)               /* px through the pattern playing (of 17), 0 stopped */
{
    uint32_t len = (uint32_t)t->p[P_SLEN];
    return song.playing && len ? (t->seq_idx % len + 1u) * 17u / len : 0u;
}
/* the song's sections as letters (six around the row playing, else the one SONG picked: lit); no song: the jam's */
static void patterns_draw(void)
{
    mo_patterns();
}
/* a pattern queued on any track (PATTERNS' OCT- clears them before it leaves) */
static int patterns_queued(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        if (trk[k].pattern_next < NPAT)
            return 1;
    return 0;
}
/* KNOB k: track k's next pattern (stopped: at once; playing: at the end of its bar; a song plays: refused); Copy to:
 * any knob the place */
static void patgrid_edit(uint32_t k, int32_t steps)
{
    track_t *t = &trk[k % NTRK];
    if (ptc_on()) {
        ui.ptc_dst = (uint8_t)ptc_next(ui.ptc_dst, steps > 0 ? 1 : -1);
        ui.force = 1;
        return;
    }
    uint32_t from = t->pattern_next < NPAT ? t->pattern_next : t->pattern;
    if (pattern_request(t, (uint32_t)clamp((int32_t)from + (steps > 0 ? 1 : -1), 0, NPAT - 1u)))
        ui_message("STOP TO SWITCH");
    ui.force = 1;
}

/* ----------------------------------------------- PATTERNS: Copy to --- */
static void confirm_open(uint32_t kind, uint32_t trk);  /* ui_input.c */
static int ptc_on(void) { return ui.ptc_on && !ui.home && cur_page()->graph == GR_PATGRID && ui.ptc_trk == song.sel; }
static uint32_t ptc_next(uint32_t from, int32_t dir)    /* the next place that is not the pattern copied (ends kept) */
{
    int32_t b = (int32_t)from + dir;
    if (b == (int32_t)ui.ptc_src)
        b += dir;
    return b < 0 || b >= (int32_t)NPAT ? from : (uint32_t)b;
}
static void ptc_start(void)                             /* the pattern sheet's Copy to: the selected track's pattern */
{
    uint32_t k = song.sel % NTRK, src = trk[k].pattern, i, b = (src + 1u) % NPAT;
    if (chain_busy()) {
        ui_message("STOP TO COPY");
        return;
    }
    if (pattern_empty(k, src)) {
        ui_message("NOTHING TO COPY");
        return;
    }
    for (i = 1; i < NPAT && !pattern_empty(k, (src + i) % NPAT); i++)   /* the first empty place after it */
        ;
    if (i < NPAT)
        b = (src + i) % NPAT;
    ui.ptc_on = 1;
    ui.ptc_trk = (uint8_t)k;
    ui.ptc_src = (uint8_t)src;
    ui.ptc_dst = (uint8_t)b;
    ui.force = 1;
}
static void ptc_paste(int asked)                        /* OCT+: copy it there (over one in use: asked first) */
{
    uint32_t k = ui.ptc_trk % NTRK;
    int rc;
    if (!asked && !pattern_empty(k, ui.ptc_dst)) {
        confirm_open(CF_PASTE_PAT, k);
        return;
    }
    rc = pattern_copy(&trk[k], ui.ptc_src, ui.ptc_dst);
    if (!rc)
        ui.ptc_on = 0;
    ui_message(!rc ? "PATTERN COPIED" : rc == 2 ? "PATTERN FULL" : chain_busy() ? "STOP TO COPY" :
               "PATTERN PLAYING");
    ui.force = 1;
}

/* -------------------------------------------------------------- SONG --- */
#define SG_TOP_H 26                                     /* the title: rows 0 .. 25 */
#define SG_LAB_H 18                                     /* the sections' letters: 26 .. 43 */
#define SG_ROW_Y (SG_TOP_H + SG_LAB_H)                  /* a track a row: 36 px, 44 .. 187 */
#define SG_ROW_H 36
#define SG_FOOT_Y (SG_ROW_Y + 4 * SG_ROW_H)             /* the foot: 188 .. 239 */
#define SG_COL_W 56                                     /* a section: x 8 + 56 j, four shown */
#define SG_COLS 4u
static struct { uint32_t first, ncols, sel, total, bars, play; int32_t px; } sg;   /* this frame's */

static uint32_t sg_row_bars(uint32_t r)                 /* a row's bars: its longest pattern's (x its repeats) */
{
    uint32_t k, b = 1;
    for (k = 0; k < NTRK; k++)
        if (pat_bars(k, chain_patterns[r][k]) > b)
            b = pat_bars(k, chain_patterns[r][k]);
    return b * chain_config.row[r].repeat;
}
/* the window (four sections around the row picked or playing), the song's bars, the playhead's x (-1 none) */
static void sg_frame(void)
{
    uint32_t n = chain_config.count, r;
    sg.ncols = n < CHAIN_ROWS ? n + 1u : CHAIN_ROWS;     /* (and one to add a row) */
    sg.sel = ui.song_row < sg.ncols ? ui.song_row : sg.ncols - 1u;
    r = chain.running ? chain.row : sg.sel;
    sg.first = r > 1u ? r - 1u : 0u;
    if (sg.ncols > SG_COLS && sg.first > sg.ncols - SG_COLS)
        sg.first = sg.ncols - SG_COLS;
    if (sg.ncols <= SG_COLS)
        sg.first = 0;
    for (r = 0, sg.bars = 0, sg.play = 0; r < n; r++) {
        uint32_t b = sg_row_bars(r);
        if (chain.running && r < chain.row)
            sg.play += b;
        sg.bars += b;
    }
    sg.px = -1;
    if (chain.running && chain.row < n) {               /* how far through its row, its repeats */
        const track_t *t = &trk[0];
        uint32_t len = t->p[P_SLEN] ? (uint32_t)t->p[P_SLEN] : 1u, rep = chain_config.row[chain.row].repeat;
        uint32_t done = rep > chain.remaining ? rep - chain.remaining : 0u, at = done * len + t->seq_idx % len;
        if (chain.row >= sg.first && chain.row < sg.first + SG_COLS)
            sg.px = 8 + SG_COL_W * (int32_t)(chain.row - sg.first) + (int32_t)(at * SG_COL_W / (rep * len));
        sg.play += sg_row_bars(chain.row) * at / (rep * len);
    }
}
static void song_draw(void)
{
    sg_frame();
    mo_song();
}
