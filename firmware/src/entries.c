/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Entries (long form, slice 2): tracks drop out and come back on the project's phrase lines. The ENTRIES page (GLO):
 * ENTRIES 0..100 (0 off: every track as set), DWELL 1-8 phrases a track stays in or out at least, STYLE CUT / FADE and
 * FADE 1-4 bars; OCT- held, KNOB k track k's ROLE (also OCT- held on FORM, KNOB 4): AUTO, BASS, RHYTHM, HARMONY,
 * MELODY or ANCHOR (never taken out). AUTO (et_guess_all): CHORD or chords harmony; GRIDS, a kit or NOISE rhythm; notes
 * below C3, or the lowest track a fifth below the rest, bass; else melody (from the settings until heard; a guess
 * holds through a section). OCT- held, KNOB k track k's ORDER: AUTO, 1ST..4TH (et_rank: the order it comes in).
 *   The phrase is the CHAIN's (PHRASE, counted from PLAY, its FORM on or OFF). A section begins where the CHAIN moves
 *   on to its next place (FORM OFF: every 4 phrases). There a number of tracks wanted out is drawn (ENTRIES: how many
 *   may be at most, of the tracks that have played, not ANCHOR, not muted by hand); one more on leaving A. Exits come
 *   on a section's line, all at once, MELODY first, then HARMONY, RHYTHM, BASS; entries one a phrase the other way
 *   round, a melody only over a bass or harmony playing. ORDER set: the numbered tracks come in first, 1ST to 4TH, then
 *   the AUTO ones by ROLE; out the other way round (last in, first out); only an AUTO melody waits for its ground. With ENTRIES above 50 the phrase before a return to A (after two
 *   phrases away or more) drops to the anchors (or the one track lowest in that order), and A comes back with
 *   everything. At least one track always
 *   plays. Each change is decided a bar ahead: the track's mute key on GLO blinks quickly through that bar, and a track
 *   with FLOURISH set comes in on its flourish (the bar's last beat).
 *   A track out is silent like a muted one (no notes, none to MIDI OUT; the mix's level faded or cut; a FADE
 *   fades MIDI OUT's velocity too, entries_vel). Hand wins: a
 *   track muted by hand stays muted; its key on GLO brings an out track back, left alone until the next section; SOLO
 *   is heard whatever Entries says. Every draw is a hash of the SEEDs taken at PLAY, so a piece replays. Included by
 *   tessera.c after form_chain.c.
 *   The arrangement grid (an 8-track build's: Cosmati's ENTRIES grid, Andamento's; tessera.et_grid): a cell a track
 *   and FORM letter (A, B, C; FORM OFF: A's the whole piece). AUTO: Entries decides, as above; IN: plays there; OUT:
 *   never; FADE: in, fading in over the section's first phrase (when it was out) and out over its last (when the next
 *   section has it AUTO or OUT). The rules draw among the AUTO cells only; OUT wins over ANCHOR; hand mutes still win,
 *   and one track still plays. The grid works with ENTRIES 0 too (its AUTO cells then play). Every cell AUTO: no
 *   change at all.
 *   The drum-part mutes (an 8-track build's; tessera.et_parts, TSP_EPART): in a FORM letter, a drum or ATLAS track's
 *   parts left out (its lanes: an ATLAS part by its note's lane, so a lane and a part are one thing). While the letter
 *   plays (from its phrase line: a cut, as STYLE CUT) the track's hits there are dropped; the rest play as the grid and
 *   the rules say. Nothing drawn: a letter's parts are as set. SOLO hears every part.
 *   The bar moves (an 8-track build's; tessera.et_bars, TSP_EBARS; GLO > MOVES): in a FORM letter, a track's bars of
 *   the phrase left out (a 2-bar fake-out, the bass out the bar before the return). Counted from the phrase's line, so
 *   they follow the CHAIN wherever it goes; a cut on the bar line; out if anything says out. SOLO hears every bar. */

enum { ET_AUTO, ET_BASS, ET_RHYTHM, ET_HARMONY, ET_MELODY, ET_ANCHOR,
#if TESSERA_TRACKS > 4
       ET_TURNS,                                      /* (tracks 5..8: takes turns with the track four below, et_heard_out) */
#endif
       ET_ROLES };
#define ET_ORDERS 5u                                  /* ORDER: 0 AUTO, 1ST..4TH */
#define ET_RANK_LO 1u                                 /* the layering order, low (in first, out last) to high */
#define ET_RANK_MEL (4u + ET_MELODY)                  /* an AUTO melody's: the top (it waits for a bass or harmony) */
#define ET_RANK_HI ET_RANK_MEL
#define ET_SECTION 4u                                 /* FORM OFF: a section every 4 phrases */
#if TESSERA_TRACKS > 4
enum { ET_G_AUTO, ET_G_IN, ET_G_OUT, ET_G_FADE };    /* the grid's cells (saved: TSP_EGRID) */
#define ET_G_SECS 3u                                  /* the FORM's letters: A, B, C */
#endif

typedef struct {
    uint32_t seed;                                    /* the SEEDs' hash, at PLAY */
    uint32_t bar;                                     /* the bar last seen (0xFFFFFFFF: none yet) */
    uint32_t pend_p;                                  /* the phrase the pending changes are for */
    uint8_t out;                                      /* the tracks taken out */
    uint8_t pend_in, pend_out;                        /* the changes decided for the next phrase line (the warning) */
    uint8_t lock;                                     /* brought back by hand: left alone until the next section */
    uint8_t heard;                                    /* the tracks the sequencer gave notes since PLAY */
    uint8_t want;                                     /* how many tracks the rules want out now */
    uint8_t pend_sec;                                 /* the line pending is a section's */
    uint8_t final;                                    /* a planned piece's END STOP: every track out, the ANCHORs too */
    uint8_t since[TESSERA_TRACKS];                    /* phrases a track has been in or out since it changed, up to 255 */
    uint16_t avg[TESSERA_TRACKS];                     /* its notes' average, x16 (AUTO's bass), 0 none yet */
    uint8_t guess[TESSERA_TRACKS];                    /* AUTO's guess, held while playing (et_guess_all) */
#if TESSERA_TRACKS > 4
    uint8_t alts;                                     /* TURNS: the tracks 5..8 taking turns (et_alts, at PLAY and each line) */
    uint8_t turn, pend_turn;                          /* TURNS: those heard in place of their partner; on the next line */
    uint8_t fin, fout, gout;                          /* the grid, this phrase: fading in, fading out; its OUT cells */
    uint8_t pend_fin, pend_fout, pend_gout;           /* the same, the next phrase's */
    uint8_t let, pend_let;                            /* the FORM letter playing (0 A; FORM OFF: A), the next phrase's */
#endif
} et_state_t;
/* Entries' state: the live one (et_live, the sequencer's), or a copy the piece map plays forward (tessera_map). The
 * functions that decide take it as ETS; elsewhere ETS is the live one, and `et` reads whichever is in hand */
static et_state_t et_live;
static et_state_t *const ETS = &et_live;
#define et (*ETS)
#define ET_LIVE (ETS == &et_live)                    /* (the map's copy: the levels left alone) */
#if TESSERA_TRACKS > 4
#define ET_ALTS ((uint32_t)et.alts)
#else
#define ET_ALTS 0u                                    /* (four tracks: no TURNS) */
#endif

/* the grid: the tracks whose cell in letter sec is `kind`; 1 if a cell is not AUTO */
#if TESSERA_TRACKS > 4
static uint32_t et_cells(uint32_t sec, uint32_t kind)
{
    uint32_t tr, m = 0, g = tessera.et_grid[sec < ET_G_SECS ? sec : 0u];
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if ((g >> (2u * tr) & 3u) == kind) m |= 1u << tr;
    return m;
}
static int et_parts_on(void)                          /* a drum part out somewhere */
{
    uint32_t i, m = 0;
    for (i = 0; i < sizeof tessera.et_parts; i++) m |= (&tessera.et_parts[0][0])[i];
    return m != 0;
}
static int et_bars_on(void)                           /* a bar move set somewhere */
{
    uint32_t s, tr, m = 0;
    for (s = 0; s < ET_G_SECS; s++)
        for (tr = 0; tr < TESSERA_TRACKS; tr++) m |= tessera.et_bars[s][tr];
    return m != 0;
}
static int et_grid_on(void)
{
    return (tessera.et_grid[0] | tessera.et_grid[1] | tessera.et_grid[2]) != 0 || et_parts_on() || et_bars_on();
}
#else
#define et_grid_on() 0
#endif

static int32_t tess_flourish(const track_t *t, uint32_t tr);
static int32_t tess_trn(const track_t *t, uint32_t tr);
static int32_t tess_key(const track_t *t, uint32_t tr);
static void mute_tick(void);                          /* (MENU MUTES, below) */

static uint32_t et_hash(et_state_t *ETS, uint32_t p, uint32_t salt)    /* a draw: the SEEDs, the phrase, what is drawn */
{
    uint32_t k = et.seed ^ (p * 0x9E3779B9u) ^ (salt * 0xC2B2AE35u);
    k = (k ^ (k >> 16)) * 0x7FEB352Du;
    k = (k ^ (k >> 15)) * 0x846CA68Bu;
    return k ^ (k >> 16);
}
static uint32_t et_count(uint32_t m) { uint32_t n = 0; for (; m; m &= m - 1u) n++; return n; }

/* track tr's register, x16: the notes heard since PLAY; else what its settings say: a generator's middle (C3 and a
 * fifth, its ROOT; ANSWER the keys' C4) and TRN, a STEP pattern its notes' average; 0 none (an empty pattern) */
static uint32_t et_pitch(et_state_t *ETS, uint32_t tr)
{
    const track_t *t = &trk[tr];
    uint32_t i, j, n = 0, sum = 0, len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    if (et.avg[tr]) return et.avg[tr];
    if (tessera.mode[tr] != TESS_ENG_OFF) {
        int32_t p = (tessera.mode[tr] == TESS_ENG_ANSWER ? 60 : 55 + (int32_t)(t->p[P_ROOT] % 12)) + tess_trn(t, tr);
        return (uint32_t)(p < 1 ? 1 : p > 127 ? 127 : p) << 4;
    }
    for (i = 0; i < len && i < NSTEP; i++)
        if (t->step[i].time != ST_REST)
            for (j = 0; j < t->step[i].n && j < 4u; j++) sum += t->step[i].note[j], n++;
    return n ? (sum << 4) / n : 0u;
}
/* 1: a STEP track that plays chords: its keys' CHRD on, or most of its pattern's notes in steps of three or more */
static int et_chords(uint32_t tr)
{
    const track_t *t = &trk[tr];
    uint32_t i, k = 0, c = 0, len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    if (tessera.mode[tr] != TESS_ENG_OFF) return 0;
    if (t->p[P_CHRD]) return 1;
    for (i = 0; i < len && i < NSTEP; i++)
        if (t->step[i].time != ST_REST && t->step[i].n) k++, c += t->step[i].n >= 3u;
    return k && c * 2u > k;
}
/* 1: a track of hits rather than notes: GRIDS, a kit (DRUM; SLICE's slices: the engine's own key map) or NOISE */
static int et_hits(uint32_t tr)
{
    const track_t *t = &trk[tr];
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    return tessera.mode[tr] == TESS_ENG_GRIDS || drum_track(t) || eng_idx(t->eng_req) == ENGI_NOISE ||
           (e->keys && e->keys(t, 0) >= 0);
}
/* AUTO's guesses, the tracks judged together (et.guess): CHORD or a STEP track of chords HARMONY; hits RHYTHM; the
 * rest by register: below C3 BASS, and the lowest a fifth or more below every other track with notes (a HARMONY's
 * too) BASS; else MELODY. Worked out at PLAY and on each section's line, so a guess holds through a section */
static void et_guess_all(et_state_t *ETS)
{
    uint32_t tr, p[TESSERA_TRACKS], lo = TESSERA_TRACKS, next = 0xFFFFu;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        uint32_t g = tessera.mode[tr] == TESS_ENG_CHORD || et_chords(tr) ? ET_HARMONY : et_hits(tr) ? ET_RHYTHM : ET_MELODY;
        p[tr] = g == ET_RHYTHM ? 0u : et_pitch(ETS, tr);
        if (g == ET_MELODY && p[tr] && p[tr] < 48u * 16u) g = ET_BASS;
        et.guess[tr] = (uint8_t)g;
        if (g == ET_MELODY && p[tr] && (lo == TESSERA_TRACKS || p[tr] < p[lo])) lo = tr;
    }
    if (lo == TESSERA_TRACKS) return;
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if (tr != lo && p[tr] && p[tr] < next) next = p[tr];
    if (next != 0xFFFFu && p[lo] + 7u * 16u <= next) et.guess[lo] = ET_BASS;
}
/* track tr's role: as set, or AUTO's guess */
static uint32_t et_role(et_state_t *ETS, uint32_t tr)
{
    uint32_t r = tessera.et_role[tr];
#if TESSERA_TRACKS > 4
    if (r == ET_TURNS && tr < 4u) r = ET_AUTO;        /* (TURNS: a track 5..8's; on 1..4, AUTO) */
#endif
    if (r && r < ET_ROLES) return r;
    return et.guess[tr] ? et.guess[tr] : ET_MELODY;
}
/* track tr's place in the layering order, ET_RANK_LO..ET_RANK_HI: an ORDER set, 1..4; AUTO, after them by ROLE, 4 +
 * BASS..MELODY (no ORDER set anywhere: the role order, as before ORDER); ANCHOR none (ET_RANK_HI + 1: never moved).
 * Tracks of one place take turns as the draw says */
static uint32_t et_rank(et_state_t *ETS, uint32_t tr)
{
    uint32_t o = tessera.et_order[tr], r = et_role(ETS, tr);
    if (r == ET_ANCHOR) return ET_RANK_HI + 1u;
    return o && o < ET_ORDERS ? o : 4u + r;
}
static uint32_t et_mask(et_state_t *ETS, uint32_t role)                /* the tracks of a role */
{
    uint32_t tr, m = 0;
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if (et_role(ETS, tr) == role) m |= 1u << tr;
    return m;
}
uint32_t tessera_role(uint32_t tr) { return et_role(ETS, tr); }   /* (seq_sub.c's FLOURISH: ET_BASS, ET_RHYTHM, ...) */
#if TESS_FLOURISH
_Static_assert(ET_BASS == FL_ROLE_BASS && ET_RHYTHM == FL_ROLE_RHYTHM, "seq_sub.c's FLOURISH reads the roles by number");
#endif
#if TESSERA_TRACKS > 4
/* ---- dub FORMs (Tessadub in Cosmati, step 3; an 8-track build's): a pick that writes the CHAIN (FORM, PHRASE, REPEATs,
 * WANDER 0) and ENTRIES (AMOUNT, DWELL, STYLE, the arrangement grid) for one of five dub structures (tessera-notes
 * docs/design/TESSADUB.md section 4), folded onto three letters. A grid cell by the track's ROLE (AUTO's guess
 * counted): the spine (BASS and RHYTHM, or ANCHOR) and the movers (HARMONY, MELODY); TURNS tracks follow AUTO. Only
 * settings anyone can set by hand, so a piece from one behaves as any other: saved (the grid in TSP_EGRID), replayed
 * the same from PLAY, every cell editable after. Nothing is drawn: the same pick, the same settings */
enum { DF_A = ET_G_AUTO, DF_I = ET_G_IN, DF_O = ET_G_OUT, DF_F = ET_G_FADE };
typedef struct {
    const char *name;
    uint8_t form, phrase, rep[4], amount, dwell, style;
    uint8_t cell[ET_G_SECS][ET_ROLES];                /* [letter][role]: AUTO BASS RHYTHM HARMONY MELODY ANCHOR TURNS */
#if TESS_GENRE
    uint8_t bpm, groove, swing, bank, moves;          /* its feel (dub_feel_apply): TEMPO, GROOVE, SWING, ATLAS's BANK,
                                                       * MOVES' STYLE */
    uint8_t into, bars, cut;                          /* .. and its BUILD (0: OFF) */
#endif
} dub_form_t;
#if TESS_GENRE
/* (the feel's: GROOVE's values, midi_out.c GROOVES; MOVES' STYLEs, MV_RULES) */
enum { DG_OFF, DG_LAID, DG_DRAG, DG_SHUF8, DG_DILLA, DG_SAMBA, DG_SKANK, DG_HUMAN, DG_ACCNT };
enum { DM_DUB, DM_TECHNO, DM_HOUSE, DM_HIPHOP, DM_DNB };
#define DF_FEEL(bpm, grv, swg, bank, mv, into, bars, cut) , bpm, grv, swg, bank, mv, into, bars, cut
#else
#define DF_FEEL(bpm, grv, swg, bank, mv, into, bars, cut)
#endif
static const dub_form_t DUB_FORMS[] = {
    /* VERSION: the riddim (A, twice), a DROP to bass and drums (B), back, a break with the bass out (C): ABAC, 8 bars */
    {"VERSION", 2, 1, {2, 1, 1, 1}, 40, 2, 0, {
        {DF_A, DF_I, DF_I, DF_A, DF_A, DF_I, DF_A},
        {DF_O, DF_I, DF_I, DF_O, DF_O, DF_I, DF_O},
        {DF_O, DF_O, DF_I, DF_I, DF_O, DF_I, DF_O}} DF_FEEL(75, DG_SKANK, 0, GEN_AB_REGGAE, DM_DUB, 0, 2, 0)},
    /* SHOWCASE: the vocal side with the melody leading (A, four phrases), then its dub, the melody out (B): AB */
    {"SHOWCASE", 1, 1, {4, 4, 1, 1}, 30, 2, 1, {
        {DF_A, DF_I, DF_I, DF_A, DF_I, DF_I, DF_A},
        {DF_A, DF_I, DF_I, DF_A, DF_O, DF_I, DF_A},
        {DF_A, DF_A, DF_A, DF_A, DF_A, DF_A, DF_A}} DF_FEEL(75, DG_SKANK, 0, GEN_AB_REGGAE, DM_DUB, 0, 2, 0)},
    /* ROCKERS: the full groove (A), stripped to kick and bass (B), the features over bass and drums by turns (C): ABAC */
    {"ROCKERS", 2, 1, {2, 1, 1, 2}, 50, 1, 0, {
        {DF_I, DF_I, DF_I, DF_I, DF_I, DF_I, DF_A},
        {DF_O, DF_I, DF_I, DF_O, DF_O, DF_I, DF_O},
        {DF_A, DF_I, DF_I, DF_A, DF_A, DF_I, DF_A}} DF_FEEL(80, DG_SKANK, 0, GEN_AB_REGGAE, DM_DUB, 0, 2, 0)},
    /* ROOTS: layers come in by role (A, ENTRIES), an echo breakdown with the drums out (B), back in: AABA, fading */
    {"ROOTS", 4, 1, {2, 1, 2, 2}, 30, 2, 1, {
        {DF_A, DF_A, DF_A, DF_A, DF_A, DF_I, DF_A},
        {DF_O, DF_I, DF_O, DF_I, DF_O, DF_I, DF_O},
        {DF_A, DF_A, DF_A, DF_A, DF_A, DF_A, DF_A}} DF_FEEL(72, DG_SKANK, 0, GEN_AB_DUB, DM_DUB, 0, 2, 0)},
    /* STEPPERS: 16-bar blocks: the build (A, ENTRIES), the drop, everything in (B), a breakdown with no drums or bass
     * (C), the drop again: ABCB */
    {"STEPPERS", 3, 2, {1, 1, 1, 1}, 50, 1, 0, {
        {DF_A, DF_A, DF_A, DF_A, DF_A, DF_I, DF_A},
        {DF_I, DF_I, DF_I, DF_I, DF_I, DF_I, DF_I},
        {DF_A, DF_O, DF_O, DF_I, DF_A, DF_O, DF_A}} DF_FEEL(80, DG_SKANK, 0, GEN_AB_DUB, DM_DUB, 0, 2, 0)},
#if TESS_GENRE
    /* the genre FORMs (the genre tools): A the groove, B the peak (the drop), C the break. Mostly 32-bar phrases as the
     * dance genres count them; with a feel (TEMPO, GROOVE, SWING, ATLAS's BANK, MOVES' STYLE) and a BUILD into B */
    /* TECHNO: the groove twice, the peak, a breakdown with the drums and bass out, the peak twice: ABCB, 32 bars */
    {"TECHNO", 3, 3, {2, 1, 1, 2}, 40, 2, 1, {
        {DF_A, DF_I, DF_I, DF_A, DF_A, DF_I, DF_A},
        {DF_I, DF_I, DF_I, DF_I, DF_I, DF_I, DF_I},
        {DF_A, DF_O, DF_O, DF_I, DF_I, DF_O, DF_A}} DF_FEEL(130, DG_OFF, 0, GEN_AB_TECHNO, DM_TECHNO, 2, 3, TESS_BD_CUT_KICK)},
    /* HOUSE: as TECHNO's shape, swung 16ths, the bass with the kick */
    {"HOUSE", 3, 3, {2, 1, 1, 2}, 35, 2, 1, {
        {DF_A, DF_I, DF_I, DF_A, DF_A, DF_I, DF_A},
        {DF_I, DF_I, DF_I, DF_I, DF_I, DF_I, DF_I},
        {DF_A, DF_O, DF_O, DF_I, DF_I, DF_O, DF_A}} DF_FEEL(124, DG_OFF, 12, GEN_AB_HOUSE, DM_HOUSE, 2, 3, TESS_BD_CUT_KICK)},
    /* DUB TECHNO: long and subtractive: the full groove (A), the drums thinned to the kick, the chords on (B): AABA */
    {"DUB TECHNO", 4, 3, {2, 2, 1, 2}, 50, 3, 1, {
        {DF_A, DF_I, DF_I, DF_A, DF_A, DF_I, DF_A},
        {DF_A, DF_I, DF_O, DF_I, DF_O, DF_I, DF_A},
        {DF_A, DF_A, DF_A, DF_A, DF_A, DF_A, DF_A}} DF_FEEL(120, DG_OFF, 0, GEN_AB_TECHNO, DM_DUB, 0, 2, 0)},
    /* DNB: an intro with the bass out (A), the drop (B), a breakdown with no drums or bass (C), the drop: ABCB, 32 */
    {"DNB", 3, 3, {1, 2, 1, 2}, 40, 2, 0, {
        {DF_A, DF_O, DF_I, DF_A, DF_A, DF_I, DF_A},
        {DF_I, DF_I, DF_I, DF_I, DF_I, DF_I, DF_I},
        {DF_A, DF_O, DF_O, DF_I, DF_I, DF_O, DF_A}} DF_FEEL(174, DG_OFF, 0, GEN_AB_DNB, DM_DNB, 2, 3, TESS_BD_CUT_BOTH)},
    /* BREAKS: the groove (A), the drop (B), back, a breakdown (C): ABAC, 16 bars, a little swing */
    {"BREAKS", 2, 2, {2, 2, 1, 1}, 40, 2, 0, {
        {DF_A, DF_I, DF_I, DF_A, DF_A, DF_I, DF_A},
        {DF_I, DF_I, DF_I, DF_I, DF_I, DF_I, DF_I},
        {DF_A, DF_O, DF_O, DF_I, DF_A, DF_O, DF_A}} DF_FEEL(130, DG_OFF, 10, GEN_AB_BREAKS, DM_DNB, 2, 2, TESS_BD_CUT_KICK)},
    /* GARAGE: verse and drop by turns: AB, 16 bars, a heavy 16th shuffle */
    {"GARAGE", 1, 2, {2, 2, 1, 1}, 35, 2, 0, {
        {DF_A, DF_I, DF_I, DF_A, DF_A, DF_I, DF_A},
        {DF_I, DF_I, DF_I, DF_I, DF_I, DF_I, DF_I},
        {DF_A, DF_A, DF_A, DF_A, DF_A, DF_A, DF_A}} DF_FEEL(132, DG_OFF, 25, GEN_AB_GARAGE, DM_HOUSE, 2, 2, TESS_BD_CUT_BASS)},
    /* ELECTRO: ABAC, 16 bars, straight; the break keeps the drums and drops the bass */
    {"ELECTRO", 2, 2, {2, 1, 2, 1}, 40, 2, 0, {
        {DF_A, DF_I, DF_I, DF_A, DF_A, DF_I, DF_A},
        {DF_I, DF_I, DF_I, DF_I, DF_I, DF_I, DF_I},
        {DF_A, DF_O, DF_I, DF_A, DF_I, DF_I, DF_A}} DF_FEEL(128, DG_OFF, 0, GEN_AB_ELECTRO, DM_TECHNO, 0, 2, 0)},
    /* HIP-HOP: a 16-bar verse (A, two 8-bar phrases), an 8-bar hook with everything in (B): AB */
    {"HIP-HOP", 1, 1, {2, 1, 1, 1}, 25, 1, 0, {
        {DF_A, DF_I, DF_I, DF_A, DF_A, DF_I, DF_A},
        {DF_I, DF_I, DF_I, DF_I, DF_I, DF_I, DF_I},
        {DF_A, DF_A, DF_A, DF_A, DF_A, DF_A, DF_A}} DF_FEEL(90, DG_DILLA, 0, GEN_AB_HIPHOP, DM_HIPHOP, 0, 2, 0)},
#endif
};
#define DUB_FORM_N (sizeof DUB_FORMS / sizeof DUB_FORMS[0])
uint32_t dub_form_count(void) { return DUB_FORM_N; }
const char *dub_form_name(uint32_t n) { return n < DUB_FORM_N ? DUB_FORMS[n].name : ""; }
/* dub FORM n onto the project (the CHAIN's and ENTRIES' settings, the grid by role); 0 if there is none such */
int dub_form_apply(uint32_t n)
{
    const dub_form_t *d;
    uint32_t tr, s, k, g[ET_G_SECS] = {0, 0, 0};
    uint8_t role[TESSERA_TRACKS];
    if (n >= DUB_FORM_N) return 0;
    d = &DUB_FORMS[n];
    if (!song.playing) {                              /* (stopped: AUTO's guess from the settings as they are now) */
        memset(et.avg, 0, sizeof et.avg);
        et_guess_all(ETS);
    }
    for (tr = 0; tr < TESSERA_TRACKS; tr++) role[tr] = (uint8_t)et_role(ETS, tr);
    for (s = 0; s < ET_G_SECS; s++)
        for (tr = 0; tr < TESSERA_TRACKS; tr++) {
            k = role[tr] < ET_ROLES ? role[tr] : 0u;
            g[s] |= (uint32_t)d->cell[s][k] << (2u * tr);
        }
    TESS_IRQ_OFF();
    tessera.fc_form = d->form;
    tessera.fc_phrase = d->phrase;
    tessera.fc_wander = 0;
    for (k = 0; k < 4u; k++) tessera.fc_rep[k] = d->rep[k];
    tessera.et_amount = d->amount;
    tessera.et_dwell = d->dwell;
    tessera.et_style = d->style;
    for (s = 0; s < ET_G_SECS; s++) tessera.et_grid[s] = (uint16_t)g[s];
    TESS_IRQ_ON();
    return 1;
}
#if TESS_GENRE
uint32_t dub_form_genres(void) { return DUB_FORM_N - 5u; }   /* (the genre FORMs: after the five dub ones) */
/* FORM n's feel onto the project: TEMPO, GROOVE, SWING, every ATLAS track's BANK, MOVES' STYLE and the BUILD (its
 * INTO, BARS, CUT; ROLL left as set). Only settings anyone sets by hand; 0 if there is none such */
int dub_feel_apply(uint32_t n)
{
    const dub_form_t *d;
    uint32_t tr;
    if (n >= DUB_FORM_N) return 0;
    d = &DUB_FORMS[n];
    TESS_IRQ_OFF();
    song.g[G_BPM] = d->bpm;
    song.g[G_SWING] = d->swing;
#ifdef G_GROOVE
    song.g[G_GROOVE] = d->groove;
#endif
    for (tr = 0; tr < TESSERA_TRACKS; tr++) tessera.grids[tr].bank = d->bank;
    tessera.mv_style = d->moves;
    tessera.bd_into = d->into;
    tessera.bd_bars = d->bars;
    tessera.bd_cut = d->cut;
    TESS_IRQ_ON();
    return 1;
}
uint32_t dub_feel_bpm(uint32_t n) { return n < DUB_FORM_N ? DUB_FORMS[n].bpm : 0u; }

/* ---- BUILD (the genre tools; CHAIN's sheet): over the last BARS bars of a phrase whose next one brings in letter
 * INTO (or any new letter: NEW), the ROLL track's hits roll x2, then x4, then x8 (seq_sub.c fl_step), the mod source
 * BUILD rises from 0 to 1 (cord.c), and on the build's last bar CUT takes out the kicks, the bass or both
 * (entries_note); all back on the one. The next phrase's letter is worked out once, on a copy (form_chain.c fc_step),
 * so it is what the CHAIN then plays. FORM OFF, stopped, or INTO OFF: nothing */
static const uint8_t TESS_BD_BAR_N[TESS_BD_NBARS] = {1, 2, 4, 8, 16};
static int et_part_kind(uint32_t tr);
static struct { uint32_t p; uint16_t prog; uint8_t yes, cut; } bd;   /* (the phrase decided + 1; 0..1024 into the build) */
static void bd_tick(void)
{
    uint32_t bars = fc_bars(), b = bar_n, n, p, at, all;
    bd.prog = 0, bd.cut = 0;
    if (!tessera.bd_into || !tessera.fc_form || !song.playing) {
        bd.p = 0;
        return;
    }
    n = TESS_BD_BAR_N[tessera.bd_bars % TESS_BD_NBARS];
    if (n > bars) n = bars;
    if (b % bars < bars - n) return;
    p = b / bars;
    if (bd.p != p + 1u) {                             /* (once a phrase: the letter coming, on a copy) */
        fc_st_t s = *fc_at(p);
        uint32_t cur = fc_letter_at(s.pos), into;
        fc_step(&s);
        into = fc_letter_at(s.pos);
        bd.yes = (uint8_t)((s.moved & 1u) && into != cur && (tessera.bd_into > 3u || into + 1u == tessera.bd_into));
        bd.p = p + 1u;
    }
    if (!bd.yes) return;
    at = (b % bars - (bars - n)) * 4u * MIDI_BEAT_UNITS + beat_n * MIDI_BEAT_UNITS + beat_pos % MIDI_BEAT_UNITS;
    all = n * 4u * MIDI_BEAT_UNITS;
    at = at / (all >> 10 ? all >> 10 : 1u);
    bd.prog = (uint16_t)(at < 1u ? 1u : at > 1024u ? 1024u : at);
    if (b % bars == bars - 1u) bd.cut = tessera.bd_cut;
}
/* the hits track tr's step plays while building (0: as it would): x2, x4, x8 by thirds */
static uint32_t entries_build_hits(uint32_t tr)
{
    if (!bd.prog || tessera.bd_roll != tr + 1u) return 0;
    return bd.prog < 342u ? 2u : bd.prog < 683u ? 4u : 8u;
}
int32_t entries_build_src(void) { return (int32_t)bd.prog * 32; }   /* (BUILD, the mod source: Q15) */
/* the note is cut by the build's last bar (KICK: a drum or ATLAS track's kick; BASS: a BASS track's notes) */
static int bd_cut_note(uint32_t tr, uint32_t note)
{
    if (!bd.cut) return 0;
    if ((bd.cut & TESS_BD_CUT_BASS) && et_role(ETS, tr) == ET_BASS) return 1;
    return (bd.cut & TESS_BD_CUT_KICK) && et_part_kind(tr) && note == DRUM_LANE_NOTE[0];
}
#endif
/* the grid's DROP column: the spine in (ANCHOR, or BASS and RHYTHM where there is none), every other track out */
uint32_t dub_drop_column(void)
{
    uint32_t keep = et_mask(ETS, ET_ANCHOR), tr, g = 0;
    if (!keep) keep = et_mask(ETS, ET_BASS) | et_mask(ETS, ET_RHYTHM);
    for (tr = 0; tr < TESSERA_TRACKS; tr++) g |= (uint32_t)(keep >> tr & 1u ? ET_G_IN : ET_G_OUT) << (2u * tr);
    return keep ? g : 0u;
}
#endif
/* the tracks with something to play: a generator, or a STEP pattern with a note (or heard since PLAY) */
static uint32_t et_present(et_state_t *ETS)
{
    uint32_t tr, i, m = et.heard;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        uint32_t len = trk[tr].p[P_SLEN] > 0 ? (uint32_t)trk[tr].p[P_SLEN] : 1u;
        if (tessera.mode[tr] != TESS_ENG_OFF) m |= 1u << tr;
        for (i = 0; i < len && i < NSTEP && !(m >> tr & 1u); i++)
            if (trk[tr].step[i].time != ST_REST) m |= 1u << tr;
    }
    return m;
}
static uint32_t et_hand_muted(void)
{
    uint32_t tr, m = 0;
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if (trk[tr].p[P_MUTE]) m |= 1u << tr;
    return m;
}

/* TURNS (ROLE on tracks 5..8): the track and the one four below take turns. The pair is one place to the rules (the
 * lower track's: in or out as Entries says); in it one of the two is heard, the one drawn on each section's line (the
 * lower one from PLAY and on every return to A). Both need something to play; else the TURNS track plays on, never moved. An
 * 8-track build's (the plugin: GENERATE's alternates); the FM-1 has four tracks and none of this */
#if TESSERA_TRACKS > 4
static uint32_t et_alts(et_state_t *ETS)
{
    uint32_t tr, m = 0, pr = et_present(ETS);
    for (tr = 4; tr < TESSERA_TRACKS; tr++)
        if (tessera.et_role[tr] == ET_TURNS && (pr >> tr & 1u) && (pr >> (tr - 4u) & 1u)) m |= 1u << tr;
    return m;
}
#endif
/* the tracks out as heard: the rules' (et.out), and of each TURNS pair the one not having its turn */
#if TESSERA_TRACKS > 4
static uint32_t et_heard_out(et_state_t *ETS)
{
    uint32_t o = et.out;
    uint32_t tr;
    for (tr = 4; tr < TESSERA_TRACKS; tr++) {
        uint32_t q = tr - 4u;
        if (!(et.alts >> tr & 1u)) continue;
        if ((et.out >> q & 1u) || !(et.turn >> tr & 1u)) o |= 1u << tr;
        else o &= ~(1u << tr);
        if (et.turn >> tr & 1u) o |= 1u << q;
    }
    return o;
}
#else
#define et_heard_out(ETS) ((uint32_t)et.out)
#endif

/* RELATE (ENTRIES' sheet, each track's): SWAP Tn, the track in while Tn is out (a hand mute or nothing to play counts
 * as out) and out while it plays; WITH Tn, in and out with it. Out: the tracks out as decided; the related ones follow
 * it, at once (no DWELL: a reply comes on the line the call ends), two passes for a chain of two. The tracks in
 * `keep` (an ANCHOR, a hand's, a muted one, the grid's) are left as they are */
#if TESS_ET_REL
static uint32_t et_rel_mask(void)                       /* the tracks with a relation (not to themselves) */
{
    uint32_t tr, r, m = 0;
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if ((r = tessera.et_rel[tr]) && r < TESS_ER_N && (r - 1u) % TESSERA_TRACKS != tr) m |= 1u << tr;
    return m;
}
static uint32_t et_rel(et_state_t *ETS, uint32_t out, uint32_t keep)
{
    uint32_t pass, tr, r, gone, m = et_rel_mask() & ~keep, idle = et_hand_muted() | ~et_present(ETS);
    for (pass = 0; pass < 2u && m; pass++)
        for (tr = 0; tr < TESSERA_TRACKS; tr++) {
            if (!(m >> tr & 1u)) continue;
            r = tessera.et_rel[tr];
            gone = (out | idle) >> ((r - 1u) % TESSERA_TRACKS) & 1u;
            if (gone == (r <= TESSERA_TRACKS)) out &= ~(1u << tr);   /* (SWAP and it gone, WITH and it playing: in) */
            else out |= 1u << tr;
        }
    return out;
}
#else
#define et_rel_mask() 0u
#endif

/* everything in, levels full (PLAY, STOP, ENTRIES 0) */
static void et_clear(et_state_t *ETS)
{
    uint32_t tr;
    et.out = et.pend_in = et.pend_out = et.lock = 0;
    et.want = et.final = 0;
#if TESSERA_TRACKS > 4
    et.turn = et.pend_turn = 0;
    et.fin = et.fout = et.gout = et.pend_fin = et.pend_fout = et.pend_gout = 0;
    et.let = et.pend_let = 0;
#endif
    et.pend_p = 0xFFFFFFFFu;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        et.since[tr] = 0;
        if (ET_LIVE) entry_gain[tr] = 32768;
    }
}

/* seq.c seq_start: from the top, the draws from the project's SEEDs */
static void et_start(et_state_t *ETS)                  /* PLAY: the draws from the SEEDs, everything in */
{
    uint32_t tr, h = 0x454E5452u;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) h = (h ^ tessera.seed[tr]) * 16777619u;
    et.seed = h;
    et.bar = 0xFFFFFFFFu;
    et_clear(ETS);
    et_guess_all(ETS);                                /* (AUTO's roles from the settings, for the first section) */
#if TESSERA_TRACKS > 4
    et.alts = (uint8_t)et_alts(ETS);
#endif
}
void entries_play(void)
{
    et.heard = 0;
    memset(et.avg, 0, sizeof et.avg);
    et_start(ETS);
}

/* what the CHAIN does at phrase p: a section begins there; it is a return to A; the next phrase is one, after two
 * phrases or more away (a single phrase away is no breakdown); *let phrase p's letter, *last 1 when the next phrase
 * begins a section, *nlet the next phrase's letter (FORM OFF: A) */
static void et_chain(uint32_t p, const fc_st_t *at, uint32_t *sec, uint32_t *home, uint32_t *home_next, uint32_t *let,
                     uint32_t *last, uint32_t *nlet)
{
    fc_st_t a, b, c;
    *sec = p % ET_SECTION == 0u;
    *last = (p + 1u) % ET_SECTION == 0u;
    *home = *home_next = *let = *nlet = 0;
    if (!tessera.fc_form || !fc_len() || !p) return;
    a = at ? *at : *fc_at(p - 1u);                    /* (the phrase playing, the map's own or the live one; the next
                                                       * two worked out on a copy) */
    b = a;
    fc_step(&b);
    c = b;
    fc_step(&c);
    *sec = b.moved & 1u;
    *home = *sec && !fc_letter_at(b.pos) && fc_letter_at(a.pos);
    *home_next = (c.moved & 1u) && !fc_letter_at(c.pos) && b.away >= 2u;   /* (not a lone phrase away) */
    *let = fc_letter_at(b.pos);
    *nlet = fc_letter_at(c.pos);
    *last = c.moved & 1u;
}

/* the changes for phrase p, a bar before its line: which tracks go out, which come in */
static void et_decide(et_state_t *ETS, uint32_t p, const fc_st_t *at)
{
    uint32_t sec, home, home_next, tr, i, r, n, h;
    uint32_t mute = et_hand_muted(), anchor = et_mask(ETS, ET_ANCHOR), lock = et.lock;
    uint32_t dwell = tessera.et_dwell < 1u ? 1u : tessera.et_dwell > 8u ? 8u : tessera.et_dwell;
    uint32_t can, ready = 0, play, sup, mel = 0;
    uint32_t go_out = 0, come_in = 0, most, wanted, let, last, nlet, gx = 0, rel;
#if TESSERA_TRACKS > 4
    uint32_t g_in, g_out, g_fade;
#endif
    et_chain(p, at, &sec, &home, &home_next, &let, &last, &nlet);
    if (sec) et_guess_all(ETS);                          /* (a new section: AUTO looks again, by what it has heard) */
    sup = et_mask(ETS, ET_BASS) | et_mask(ETS, ET_HARMONY);
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if (et_rank(ETS, tr) == ET_RANK_MEL) mel |= 1u << tr;   /* (the melodies that wait for their ground: AUTO's) */
    if (sec) lock = 0;                                /* (a new section: the hand's tracks are the rules' again) */
#if TESSERA_TRACKS > 4
    et.alts = (uint8_t)et_alts(ETS);
#endif
    rel = et_rel_mask();
    can = et_present(ETS) & ~mute & ~anchor & ~lock & ~ET_ALTS & ~rel;   /* (the tracks the rules may move; TURNS:
                                                       * the pair's lower track stands for both; RELATE's: their own) */
#if TESSERA_TRACKS > 4
    g_fade = et_cells(let, ET_G_FADE) & ~mute;         /* (the grid: its IN, OUT and FADE cells, out of the rules' */
    g_in = (et_cells(let, ET_G_IN) & ~mute) | g_fade;  /* hands) */
    g_out = et_cells(let, ET_G_OUT) & ~mute & ~lock;
    gx = g_in | g_out;
    can &= ~gx;
#endif
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if ((uint32_t)et.since[tr] + 1u >= dwell) ready |= 1u << tr;
    play = et_present(ETS) & ~mute & ~et.out & ~ET_ALTS;   /* (sounding now, as the rules count) */
#if TESSERA_TRACKS > 4
    play &= ~g_out;                                   /* (the grid's OUT: as gone) */
#endif
    most = (et_count(can) * tessera.et_amount + 50u) / 100u;
    if (!(play & anchor) && most >= et_count(can)) most = et_count(can) ? et_count(can) - 1u : 0u;   /* (one plays) */
    h = et_hash(ETS, p, 1u);
    if (home && tessera.et_amount > 50u && !pl_on()) {   /* A comes back with everything (planned: the SHAPE says) */
        et.want = 0;
        come_in = et.out & ~mute;
    } else if (home_next && tessera.et_amount > 50u && !pl_on()) {   /* the phrase before A: down to the anchors */
        uint32_t keep = play & anchor;
        if (!keep)                                    /* (none: the one lowest in the layering order plays on) */
            for (r = ET_RANK_LO; r <= ET_RANK_HI && !keep; r++)
                for (tr = 0; tr < TESSERA_TRACKS && !keep; tr++)
                    if (((play & can) >> tr & 1u) && et_rank(ETS, tr) == r) keep = 1u << tr;
        go_out = play & can & ~keep;
    } else {
        if (pl_on()) {                                /* a planned piece: as many out as its SHAPE is low */
            et.want = (uint8_t)planner_out(p, most);
        } else if (sec) {                             /* a section: how many out, a step up or down */
            int32_t w = (int32_t)et.want;
            if (home) w--;
            else if (!tessera.fc_form || !fc_len()) w += (int32_t)(h % 3u) - 1;
            else w += h % 4u ? 1 : -1;                /* (away from A: mostly thinner) */
            et.want = (uint8_t)(w < 0 ? 0 : w > (int32_t)most ? most : (uint32_t)w);
        } else if (et.want > most) {
            et.want = (uint8_t)most;
        }
        wanted = et.want;
        n = et_count(et.out & ~mute & ~gx & ~rel);
        if (sec && n == wanted && wanted && (h >> 8) % 2u) {   /* (as many as wanted out already: now and then one swaps) */
            for (r = ET_RANK_LO; r <= ET_RANK_HI && !come_in; r++)
                for (i = 0; i < TESSERA_TRACKS && !come_in; i++) {
                    tr = (i + h) % TESSERA_TRACKS;
                    if ((et.out & can & ready) >> tr & 1u && et_rank(ETS, tr) == r && (r != ET_RANK_MEL || (play & sup)))
                        come_in = 1u << tr;
                }
            if (come_in) n--;
        }
        if (n < wanted && (sec || pl_on()))           /* exits: on a section's line (planned: one a phrase between),
                                                       * the top of the order first */
            for (r = ET_RANK_HI; r >= ET_RANK_LO && n < wanted && (sec || !go_out); r--)
                for (i = 0; i < TESSERA_TRACKS && n < wanted && (sec || !go_out); i++) {
                    uint32_t left;
                    tr = (i + (h >> 4)) % TESSERA_TRACKS;
                    if (!((play & can & ready & ~come_in) >> tr & 1u) || et_rank(ETS, tr) != r) continue;
                    left = (play | come_in) & ~go_out & ~(1u << tr);
                    if (!left) continue;              /* (one always plays) */
                    if ((sup >> tr & 1u) && (left & mel) && !(left & sup)) continue;   /* (a melody keeps its ground) */
                    go_out |= 1u << tr;
                    n++;
                }
        if (n > wanted && !come_in)                   /* entries: one a phrase, the ground first */
            for (r = ET_RANK_LO; r <= ET_RANK_HI && !come_in; r++)
                for (i = 0; i < TESSERA_TRACKS && !come_in; i++) {
                    tr = (i + (h >> 12)) % TESSERA_TRACKS;
                    if (!((et.out & ~mute & ~gx & ~rel & ready) >> tr & 1u) || et_rank(ETS, tr) != r) continue;
                    if (r == ET_RANK_MEL && !(play & sup)) continue;   /* (an AUTO melody over a bass or harmony) */
                    come_in = 1u << tr;
                }
    }
#if TESSERA_TRACKS > 4
    if (gx | et.fout) {                               /* the grid: IN and FADE in, OUT out, a faded track out */
        uint32_t after;
        come_in = (come_in | (g_in & et.out)) & ~g_out;
        go_out = (go_out | (g_out & ~et.out) | (et.fout & ~et.out & ~mute & ~g_in)) & ~g_in;
        after = et_present(ETS) & ~mute & ~ET_ALTS & ~((et.out | go_out) & ~come_in);
        if (!after && go_out) go_out &= go_out - 1u;   /* (one still plays: the lowest track) */
    }
#endif
#if TESS_ET_REL
    if (rel) {                                        /* RELATE: the related tracks as their tracks end up */
        uint32_t after = (et.out | go_out) & ~come_in, to = et_rel(ETS, after, mute | anchor | lock | gx);
        if (et_present(ETS) & ~mute & ~ET_ALTS & ~to) come_in = et.out & ~to, go_out = to & ~et.out;   /* (one plays) */
    }
#endif
#if TESSERA_TRACKS > 4
    et.pend_fin = (uint8_t)(sec ? g_fade & (et.out | et.fout) : 0u);
    et.pend_fout = (uint8_t)(last ? g_fade & ~et.pend_fin & ~et_cells(nlet, ET_G_IN) & ~et_cells(nlet, ET_G_FADE) : 0u);
    et.pend_gout = (uint8_t)g_out;
    et.pend_let = (uint8_t)(let < ET_G_SECS ? let : 0u);
#else
    (void)gx, (void)let, (void)last, (void)nlet;
#endif
    et.pend_in = (uint8_t)come_in;
    et.pend_out = (uint8_t)go_out;
    et.pend_sec = (uint8_t)sec;
    et.pend_p = p;
#if TESSERA_TRACKS > 4
    et.pend_turn = et.turn;
    if (sec)                                          /* TURNS: whose turn, each section (A: the lower track's) */
        for (tr = 4; tr < TESSERA_TRACKS; tr++)
            if (!(et.alts >> tr & 1u) || home) et.pend_turn &= (uint8_t)~(1u << tr);
            else if (et_hash(ETS, p, 16u + tr) >> 7 & 1u) et.pend_turn |= (uint8_t)(1u << tr);
            else et.pend_turn &= (uint8_t)~(1u << tr);
#endif
}

/* phrase p's line: the decided changes happen */
static void et_apply(et_state_t *ETS, uint32_t p)
{
    uint32_t tr;
    if (et.pend_p == p) {
        et.out = (uint8_t)((et.out | et.pend_out) & ~et.pend_in);
#if TESSERA_TRACKS > 4
        et.turn = et.pend_turn;
        et.fin = et.pend_fin, et.fout = et.pend_fout, et.gout = et.pend_gout;
        et.let = et.pend_let;                         /* (the drum-part mutes: this letter's, from its line) */
        for (tr = 0; tr < TESSERA_TRACKS; tr++)
            if (et.fin >> tr & 1u && ET_LIVE) entry_gain[tr] = 0;   /* (a FADE in: from silence) */
#endif
        if (et.pend_sec) et.lock = 0;
    }
#if TESSERA_TRACKS > 4
    else
        et.fin = et.fout = 0;                         /* (a fade: one phrase) */
#endif
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if (et.pend_p == p && ((et.pend_in | et.pend_out) >> tr & 1u)) et.since[tr] = 0;
        else if (et.since[tr] < 255u) et.since[tr]++;
    et.pend_in = et.pend_out = 0;
#if TESSERA_TRACKS > 4
    et.pend_fin = et.pend_fout = 0;
#endif
    et.pend_p = 0xFFFFFFFFu;
}

/* seq.c seq_advance, each block before the steps: the phrase lines (a bar line falls at a block's end, so the
 * downbeat's steps play after this) and the levels' fades */
/* a planned piece's start: as many tracks out as its SHAPE is low there, at once (the intro layers in from them) */
static void et_intro(et_state_t *ETS)
{
    uint32_t mute = et_hand_muted(), can = et_present(ETS) & ~mute & ~et_mask(ETS, ET_ANCHOR) & ~ET_ALTS,
             play = et_present(ETS) & ~mute & ~ET_ALTS;
    uint32_t most = (et_count(can) * tessera.et_amount + 50u) / 100u, want, r, tr, n = 0;
    if (!(play & et_mask(ETS, ET_ANCHOR)) && most >= et_count(can)) most = et_count(can) ? et_count(can) - 1u : 0u;
    want = planner_out(0, most);
    for (r = ET_RANK_HI; r >= ET_RANK_LO && n < want; r--)
        for (tr = 0; tr < TESSERA_TRACKS && n < want; tr++)
            if ((can >> tr & 1u) && et_rank(ETS, tr) == r) {
                et.out |= (uint8_t)(1u << tr);
                if (ET_LIVE) entry_gain[tr] = 0;
                n++;
            }
    et.want = (uint8_t)want;
}

/* PLAY: the grid's A cells for the first phrase (OUT out at once, FADE in from silence) */
#if TESSERA_TRACKS > 4
static void et_grid_start(et_state_t *ETS)
{
    uint32_t tr, mute = et_hand_muted(), o = et_cells(0, ET_G_OUT) & ~mute;
    if (!(et_present(ETS) & ~mute & ~ET_ALTS & ~(et.out | o))) o &= o - 1u;   /* (one plays) */
    et.out |= (uint8_t)o;
    et.gout = (uint8_t)o;
    et.fin = (uint8_t)(et_cells(0, ET_G_FADE) & ~mute);
    et.out &= (uint8_t)~(et_cells(0, ET_G_IN) | et.fin);
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if ((o | et.fin) >> tr & 1u && ET_LIVE) entry_gain[tr] = 0;
}
#endif

/* planner.c, a planned piece's END STOP: every track out, the ANCHORs too (its FADE, then the tails) */
static void entries_all_out(void)
{
    et.out = (uint8_t)((1u << TESSERA_TRACKS) - 1u);
    et.pend_in = et.pend_out = 0;
    et.final = 1;
}

/* the first bar's line: a planned piece's intro, the grid's A, RELATE's SWAP tracks out */
static void et_first(et_state_t *ETS)
{
#if TESS_ET_REL
    uint32_t tr;
#endif
    if (pl_on()) et_intro(ETS);
#if TESSERA_TRACKS > 4
    if (et_grid_on()) et_grid_start(ETS);
#endif
#if TESS_ET_REL
    if (et_rel_mask()) {                              /* (RELATE: from the start, a SWAP track out till its track goes) */
        uint32_t mute = et_hand_muted(), to;
        to = et_rel(ETS, et.out, mute | et_mask(ETS, ET_ANCHOR) | (et_grid_on() ? et_cells(0, ET_G_IN) |
                                                                   et_cells(0, ET_G_OUT) | et_cells(0, ET_G_FADE) : 0u));
        if (et_present(ETS) & ~mute & ~ET_ALTS & ~to) {
            for (tr = 0; tr < TESSERA_TRACKS; tr++)
                if ((to & ~et.out) >> tr & 1u && ET_LIVE) entry_gain[tr] = 0;
            et.out = (uint8_t)to;
        }
    }
#endif
}

void entries_tick(uint32_t n)
{
    uint32_t tr, b = bar_n, bars = fc_bars(), step, heard;
    mute_tick();                                      /* (MENU MUTES: before the downbeat's steps) */
#if TESS_GENRE
    bd_tick();                                        /* (BUILD: where the build is) */
#endif
    planner_tick(n);
    fc_pc_tick();                                     /* (SECTION PC: form_chain.c, on the same phrase line) */
    if (et.final && song.playing) {
        /* (the end: everything fades out, nothing decided) */
    } else if (!song.playing || (!tessera.et_amount && !et_grid_on() && !et_rel_mask())) {
        if (et.out || et.pend_in || et.pend_out || et.lock || et_heard_out(ETS)) {   /* (off or stopped: everything
                                                       * back in) */
            et.out = et.pend_in = et.pend_out = et.lock = 0;
#if TESSERA_TRACKS > 4
            et.turn = et.pend_turn = 0;
            et.fin = et.fout = et.gout = 0;
#endif
            et.pend_p = 0xFFFFFFFFu;
        }
#if TESSERA_TRACKS > 4
        et.let = 0;
#endif
        et.bar = song.playing ? b : 0xFFFFFFFFu;
        if (!song.playing) {
            for (tr = 0; tr < TESSERA_TRACKS; tr++) entry_gain[tr] = 32768;
            return;
        }
    } else if (b != et.bar) {
        if (et.bar == 0xFFFFFFFFu && !b) {
            et_first(ETS);
        } else if (et.bar != 0xFFFFFFFFu && b == et.bar + 1u) {
            if (b % bars == bars - 1u) et_decide(ETS, b / bars + 1u, 0);   /* (the phrase coming: decided, warned a bar ahead) */
            else if (b % bars == 0u) et_apply(ETS, b / bars);
        }
        et.bar = b;
    }
#if TESSERA_TRACKS > 4
    if (!et.final) et.out &= (uint8_t)~(et_mask(ETS, ET_ANCHOR) & ~et.gout);   /* (an ANCHOR never drops, set so now: back at
                                                       * once; but where the grid has it OUT) */
#else
    if (!et.final) et.out &= (uint8_t)~et_mask(ETS, ET_ANCHOR);   /* (an ANCHOR never drops, set so now: back at once) */
#endif
    step = tessera.et_style ? 32768u * n / ((tessera.et_fade ? tessera.et_fade : 1u) * 4u * seq_beat_samples() + 1u) + 1u
                            : 32768u;
    heard = et_heard_out(ETS);
#if TESSERA_TRACKS > 4
    if (song.playing && (et.fin | et.fout)) {          /* the grid's FADEs: the level across the phrase */
        uint32_t bars = fc_bars(), beat = seq_beat_samples(), part;
        part = ((b % bars * 4u + beat_n) * beat + beat_pos % beat) / ((bars * 4u * beat >> 10) + 1u);
        part = part > 1024u ? 1024u : part;
        for (tr = 0; tr < TESSERA_TRACKS; tr++)
            if (!(heard >> tr & 1u) && ((et.fin | et.fout) >> tr & 1u))
                entry_gain[tr] = (int32_t)((et.fin >> tr & 1u) ? part : 1024u - part) * 32;
    }
#endif
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        int32_t g = entry_gain[tr], to = (heard >> tr & 1u) ? 0 : 32768, d = to - g;
#if TESSERA_TRACKS > 4
        if ((et.fin | et.fout) >> tr & 1u && !(heard >> tr & 1u)) continue;   /* (set above) */
#endif
        if (d > (int32_t)step) d = (int32_t)step;
        else if (d < -(int32_t)step) d = -(int32_t)step;
        entry_gain[tr] = g + d;
    }
}

#if TESSERA_TRACKS > 4
/* ---- the drum-part mutes. Track tr's parts to pick: an ATLAS track's four (KICK, SNARE, HAT, PART 4: each its
 * note's lane, the bank's snare and PART4 as set), a drum track's lanes (NLANE); 0 none (not a drum track) */
static int et_part_kind(uint32_t tr)                  /* 1 ATLAS, 2 a drum track's lanes, 0 neither */
{
    if (tr >= TESSERA_TRACKS) return 0;
    if (tessera.mode[tr] == TESS_ENG_GRIDS) return 1;
    return tessera.mode[tr] == TESS_ENG_OFF && drum_track(&trk[tr]) ? 2 : 0;
}
uint32_t entries_parts_n(uint32_t tr)
{
    int k = et_part_kind(tr);
    return k == 1 ? GEN_GRIDS_PARTS : k == 2 ? NLANE : 0u;
}
static uint32_t et_part_lanes(uint32_t tr, uint32_t i)   /* part i's lanes (a bit each) */
{
    uint32_t l, m = 0, note;
    if (i >= entries_parts_n(tr)) return 0;
    if (et_part_kind(tr) == 2) return 1u << i;
    note = gen_grids_note(&tessera.grids[tr], i);
    for (l = 0; l < NLANE; l++)
        if (DRUM_LANE_NOTE[l] == note) m |= 1u << l;
    return m;
}
const char *entries_part_name(uint32_t tr, uint32_t i)
{
    static const char *const P[GEN_GRIDS_PARTS] = {"KICK", "SNARE", "HAT", "PART 4"};
    if (i >= entries_parts_n(tr)) return "";
    return et_part_kind(tr) == 1 ? P[i] : drum_lane_name(&trk[tr], i);
}
/* part i of track tr out in letter s: 1 out, 0 plays */
int entries_part_out(uint32_t s, uint32_t tr, uint32_t i)
{
    uint32_t m = et_part_lanes(tr, i);
    return s < ET_G_SECS && m && (tessera.et_parts[s][tr] & m) == m;
}
/* part i of track tr in letter s: out, or back in; its new state (1 out) */
int entries_part_toggle(uint32_t s, uint32_t tr, uint32_t i)
{
    uint32_t m = et_part_lanes(tr, i);
    int out;
    if (s >= ET_G_SECS || !m) return 0;
    out = !entries_part_out(s, tr, i);
    TESS_IRQ_OFF();
    if (out) tessera.et_parts[s][tr] |= (uint8_t)m;
    else tessera.et_parts[s][tr] &= (uint8_t)~m;
    TESS_IRQ_ON();
    return out;
}
/* letter s's parts out on track tr, a bit a part (entries_parts_n of them) */
uint32_t entries_parts_mask(uint32_t s, uint32_t tr)
{
    uint32_t i, m = 0;
    for (i = 0; i < entries_parts_n(tr); i++) m |= (uint32_t)entries_part_out(s, tr, i) << i;
    return m;
}
/* ENTRIES THROW (tessera.et_throw; seq_sub.c fl_step): 1 while track tr leaves on the coming phrase line with a cut: the
 * rules or a grid OUT take it out (STYLE CUT), or a drum part of it goes out in the next letter (always a cut). The
 * exits are decided a bar ahead (et_decide), so its last step before the line is known and thrown to the echo, as
 * FLOURISH's ECHO; then the line cuts it. Nothing drawn: the same exits, the same throws */
static int et_bar_exit(uint32_t tr);
int entries_throw(uint32_t tr)
{
    uint32_t b = 1u << tr;
    if (!tessera.et_throw || !song.playing || tr >= TESSERA_TRACKS || et.final) return 0;
    if (!(et_heard_out(ETS) & b) && et_bar_exit(tr)) return 1;   /* (a bar move takes it out on the next bar's line) */
    if (et.pend_p == 0xFFFFFFFFu) return 0;
    if (!tessera.et_style && (et.pend_out & b) && !(et.pend_in & b) && !(et_heard_out(ETS) & b)) return 1;
    return et_part_kind(tr) &&
           (tessera.et_parts[et.pend_let % ET_G_SECS][tr] & ~tessera.et_parts[et.let % ET_G_SECS][tr]) != 0u &&
           !(et_heard_out(ETS) & b) && !((et.pend_out & ~et.pend_in) & b);
}
/* ---- the bar moves: bar k of the phrase out for track tr in letter s */
int entries_bar_out(uint32_t s, uint32_t tr, uint32_t k)
{
    return s < ET_G_SECS && tr < TESSERA_TRACKS && k < 16u && (tessera.et_bars[s][tr] >> k & 1u);
}
int entries_bar_toggle(uint32_t s, uint32_t tr, uint32_t k)
{
    if (s >= ET_G_SECS || tr >= TESSERA_TRACKS || k >= 16u) return 0;
    TESS_IRQ_OFF();
    tessera.et_bars[s][tr] ^= (uint16_t)(1u << k);
    TESS_IRQ_ON();
    return entries_bar_out(s, tr, k);
}
/* MOVES' bars: the phrase's, 16 at most (a 32- or 64-bar phrase plays its 16 bars' moves again every 16) */
uint32_t entries_moves_bars(void) { uint32_t n = fc_bars(); return n > 16u ? 16u : n; }
uint32_t entries_bar_now(void) { return song.playing ? bar_n % fc_bars() % 16u : 0u; }
/* ---- MOVES' generator (GLO > MOVES, KNOB 2-4): the STYLE's rules a ROLE (AUTO's guess counted), drawn from the SEEDs
 * into the bar patterns, where they can be seen and edited. Per role: the share of a phrase's bars out at MOVES 100
 * (half in letter A, the home), a run's length in bars (for an 8-bar phrase; 4 and 16 scale it), where the first run
 * sits (anywhere, at the phrase's end: out the bar before the return, or at its start), and a role it goes with (the
 * same bars: house's kick and bass) or takes turns with (dub's leads in only where the skank is out). An ANCHOR is
 * never cut, and every bar keeps one track playing */
enum { MV_ANY, MV_END, MV_START };
enum { MV_SAME = 1, MV_TURNS };                       /* (with: the same bars as role `of`, or the other bars) */
typedef struct { uint8_t share, lo, hi, where, with, of; } mv_rule_t;
static const mv_rule_t MV_RULES[][4] = {              /* [style][BASS, RHYTHM, HARMONY, MELODY] */
    {{20, 1, 2, MV_END}, {20, 1, 2, MV_ANY}, {45, 2, 4, MV_ANY}, {0, 0, 0, MV_ANY, MV_TURNS, ET_HARMONY}},   /* DUB */
    {{25, 2, 4, MV_START}, {25, 1, 2, MV_END}, {20, 1, 2, MV_ANY}, {30, 2, 4, MV_ANY}},                     /* TECHNO */
    {{25, 2, 4, MV_END}, {0, 0, 0, MV_ANY, MV_SAME, ET_BASS}, {10, 1, 2, MV_ANY}, {25, 2, 4, MV_ANY}},     /* HOUSE */
    {{0, 0, 0, MV_ANY, MV_SAME, ET_RHYTHM}, {15, 1, 1, MV_END}, {10, 1, 2, MV_ANY}, {20, 1, 2, MV_ANY}},   /* HIP-HOP */
    {{30, 1, 2, MV_END}, {20, 2, 4, MV_START}, {15, 2, 4, MV_ANY}, {25, 2, 4, MV_ANY}},                    /* DNB */
};
#define MV_STYLES (sizeof MV_RULES / sizeof MV_RULES[0])
_Static_assert(MV_STYLES == TESS_MV_STYLES, "MOVES STYLE: a rule set each (pid.c TX_N_MVSTYLE)");
static uint16_t mv_undo[ET_G_SECS][TESSERA_TRACKS];   /* (the patterns before the last DRAW) */
static uint8_t mv_undo_ok;
static uint32_t mv_hash(uint32_t a, uint32_t b, uint32_t c)   /* a draw from the SEEDs: letter, role, what */
{
    uint32_t tr, k = 0x4D4F5645u;
    for (tr = 0; tr < TESSERA_TRACKS; tr++) k = (k ^ tessera.seed[tr]) * 16777619u;
    k ^= a * 0x9E3779B9u ^ b * 0xC2B2AE35u ^ c * 0x27D4EB2Fu;
    k = (k ^ (k >> 16)) * 0x7FEB352Du;
    k = (k ^ (k >> 15)) * 0x846CA68Bu;
    return k ^ (k >> 16);
}
/* role r's bars out in letter s: runs of the rule's length until its share of the phrase's n bars (never all) */
static uint32_t mv_role_bars(const mv_rule_t *u, uint32_t s, uint32_t r, uint32_t n)
{
    uint32_t want = n * u->share * tessera.mv_amount / (s ? 10000u : 20000u), m = 0, i, len, at, h;
    if (want >= n) want = n - 1u;
    for (i = 0; i < 8u && (uint32_t)__builtin_popcount(m) < want; i++) {
        h = mv_hash(s, r, i);
        len = u->lo + h % (u->hi - u->lo + 1u);
        len = len * n / 8u;                           /* (the rule's bars are an 8-bar phrase's) */
        if (!len) len = 1;
        if (len > want - (uint32_t)__builtin_popcount(m)) len = want - (uint32_t)__builtin_popcount(m);
        at = !i && u->where == MV_END ? n - len : !i && u->where == MV_START ? 0u : (h >> 8) % (n - len + 1u);
        m |= ((1u << len) - 1u) << at;
    }
    return m & ((1u << n) - 1u);
}
void entries_moves_draw(void)
{
    const mv_rule_t *rules = MV_RULES[tessera.mv_style % MV_STYLES];
    uint32_t n = entries_moves_bars(), s, r, tr, b, role[TESSERA_TRACKS], m[ET_ROLES], pr = et_present(ETS);
    uint16_t bars[ET_G_SECS][TESSERA_TRACKS];
    if (!song.playing) {                              /* (stopped: AUTO's guess from the settings as they are now) */
        memset(et.avg, 0, sizeof et.avg);
        et_guess_all(ETS);
    }
    for (tr = 0; tr < TESSERA_TRACKS; tr++) {
        role[tr] = et_role(ETS, tr);
        if (role[tr] == ET_TURNS) role[tr] = et_role(ETS, tr - 4u);   /* (TURNS: its partner's) */
    }
    memset(bars, 0, sizeof bars);
    for (s = 0; s < ET_G_SECS; s++) {
        memset(m, 0, sizeof m);
        for (r = ET_BASS; r <= ET_MELODY; r++)        /* (the roles' own first, then those that follow another) */
            if (!rules[r - ET_BASS].with) m[r] = mv_role_bars(&rules[r - ET_BASS], s, r, n);
        for (r = ET_BASS; r <= ET_MELODY; r++) {
            const mv_rule_t *u = &rules[r - ET_BASS];
            if (u->with == MV_SAME) m[r] = m[u->of];
            else if (u->with == MV_TURNS && m[u->of] && tessera.mv_amount)
                m[r] = ~m[u->of] & ((1u << n) - 1u); /* (in only where the other is out) */
        }
        for (tr = 0; tr < TESSERA_TRACKS; tr++)
            if ((pr >> tr & 1u) && role[tr] >= ET_BASS && role[tr] <= ET_MELODY) bars[s][tr] = (uint16_t)m[role[tr]];
        for (b = 0; b < n; b++) {                     /* (every bar: one track plays; the lowest in the order) */
            uint32_t on = 0, keep = TESSERA_TRACKS, best = 0xFFu;
            for (tr = 0; tr < TESSERA_TRACKS; tr++)
                if ((pr >> tr & 1u) && !trk[tr].p[P_MUTE]) {
                    if (!(bars[s][tr] >> b & 1u)) on++;
                    else if (et_rank(ETS, tr) < best) best = et_rank(ETS, tr), keep = tr;
                }
            if (!on && keep < TESSERA_TRACKS) bars[s][keep] &= (uint16_t)~(1u << b);
        }
    }
    TESS_IRQ_OFF();
    memcpy(mv_undo, tessera.et_bars, sizeof mv_undo);
    memcpy(tessera.et_bars, bars, sizeof bars);
    TESS_IRQ_ON();
    mv_undo_ok = 1;
}
int entries_moves_undo(void)
{
    if (!mv_undo_ok) return 0;
    TESS_IRQ_OFF();
    memcpy(tessera.et_bars, mv_undo, sizeof mv_undo);
    TESS_IRQ_ON();
    mv_undo_ok = 0;
    return 1;
}
uint32_t entries_letter_now(void) { return song.playing ? et.let % ET_G_SECS : 0u; }
/* track tr is out on the bar playing (its letter's bar moves) */
static int et_bar_cut(uint32_t tr)
{
    uint32_t m = tessera.et_bars[et.let % ET_G_SECS][tr];
    return m && (m >> (bar_n % fc_bars() % 16u) & 1u);
}
/* the next bar takes track tr out by a bar move (and this one has it in): the next bar's letter, the next phrase's
 * when the next bar begins one (FORM OFF: A) */
static int et_bar_exit(uint32_t tr)
{
    uint32_t bars = fc_bars(), k = (bar_n + 1u) % bars, s = et.let % ET_G_SECS;
    if (!k) s = et.pend_p != 0xFFFFFFFFu ? et.pend_let % ET_G_SECS : s;
    return !et_bar_cut(tr) && (tessera.et_bars[s][tr] >> (k % 16u) & 1u);
}
/* the note a drum or ATLAS track plays is a lane left out in the letter playing */
static int et_part_cut(const track_t *t, uint32_t tr, uint32_t note)
{
    uint32_t l, m = tessera.et_parts[et.let < ET_G_SECS ? et.let : 0u][tr];
    if (!m || !et_part_kind(tr)) return 0;
    (void)t;
    for (l = 0; l < NLANE; l++)
        if ((m >> l & 1u) && DRUM_LANE_NOTE[l] == note) return 1;
    return 0;
}
#endif

/* voice.c trk_note_on: 1 plays the note, 0 leaves it out (the track is out and faded) */
static int entries_note(const track_t *t, uint32_t note)
{
    uint32_t tr = (uint32_t)(t - trk), b;
    if (tr >= TESSERA_TRACKS || !midi_out_seq) return 1;   /* (the keys, MIDI IN: as played) */
    b = 1u << tr;
    et.heard |= (uint8_t)b;
    et.avg[tr] = (uint16_t)(et.avg[tr] ? (int32_t)et.avg[tr] + ((int32_t)(note << 4) - (int32_t)et.avg[tr]) / 8 : (int32_t)(note << 4));
#if TESSERA_MIDI_ONLY
    if (track_solo && !(track_solo & b)) return 0;      /* (SOLO: the others' notes stay in, Entries still hears them) */
#endif
#if TESSERA_TRACKS > 4
    if (song.playing && !(track_solo & b) && (et_part_cut(t, tr, note) || et_bar_cut(tr))) return 0;   /* (a drum part
                                                       * out in this letter, or this bar out: a bar move) */
#if TESS_GENRE
    if (song.playing && !(track_solo & b) && bd_cut_note(tr, note)) return 0;   /* (BUILD's last bar: CUT) */
#endif
#endif
    if (!(et_heard_out(ETS) & b) || (track_solo & b)) return 1;
    if ((et.pend_in & b) && tess_flourish(t, tr)) {   /* (its FLOURISH leads it in) */
        et.out &= (uint8_t)~b;
        entry_gain[tr] = 32768;
        return 1;
    }
    return entry_gain[tr] > 0;
}

/* voice.c trk_note_on: the velocity a sequencer note goes to MIDI OUT with. While a FADE takes a track out or brings
 * it in (its level under full), the velocity is scaled by that level, so a synth on MIDI OUT fades with the FM-1's own
 * sound (one that ignores velocity still cuts). Never under 1: a note-on of 0 is a note-off, and a note the FM-1 still
 * plays, faintly, goes out faintly too, so every note-on keeps its note-off (no floor that drops notes). CUT (the level
 * 0 or full), a level full, SOLO (heard full), the keys and MIDI IN: as played. The FM-1's own voice and LANDSCAPE
 * keep the velocity (the mix fades the level already) */
static uint32_t entries_vel(const track_t *t, uint32_t vel)
{
    uint32_t tr = (uint32_t)(t - trk), g;
    if (!vel || tr >= TESSERA_TRACKS || !midi_out_seq || (track_solo >> tr & 1u) ||
        (g = (uint32_t)entry_gain[tr]) >= 32768u)
        return vel;
#if TESSERA_MIDI_ONLY
    if (tessera.lf[LF_FCC]) return vel;               /* (FADE CC: the fade goes out as a CC, cord.c cord_mix_tick) */
#endif
    vel = (vel > 127u ? 127u : vel) * g >> 15;        /* (as MIDI OUT would send it, 1..127, then scaled) */
    return vel ? vel : 1u;
}

#if TESS_DUB
/* DROP (Tessadub in Cosmati, step 2; RAM only): pressed while playing, on the next bar line every track but the anchors
 * goes out (ENTRIES ROLE ANCHOR; none: BASS and RHYTHM, AUTO's guess counted); pressed again, the same tracks come back
 * on the next bar's one. A press while one waits calls it off. Stopped: at once. Only tracks sounding are taken out,
 * and only those still out are brought back (a hand mute meanwhile is kept); ENTRIES is left alone */
static uint8_t drop_out, drop_pend;                   /* the tracks DROP took out; a change waiting for the line */
static uint8_t drop_keep(void)                        /* the tracks a DROP keeps */
{
    uint32_t k = et_mask(ETS, ET_ANCHOR);
    return (uint8_t)(k ? k : et_mask(ETS, ET_BASS) | et_mask(ETS, ET_RHYTHM));
}
static uint32_t drop_takes(void)                      /* the tracks a DROP now would take out: sounding, not kept */
{
    uint32_t tr, keep = drop_keep(), m = 0;
    if (keep)
        for (tr = 0; tr < TESSERA_TRACKS; tr++)
            if (!(keep >> tr & 1u) && !trk[tr].p[P_MUTE]) m |= 1u << tr;
    return m;
}
static void drop_now(void)
{
    uint32_t tr, take;
    if (drop_out) {                                   /* (back in: those DROP took, still out) */
        for (tr = 0; tr < TESSERA_TRACKS; tr++)
            if (drop_out >> tr & 1u) trk[tr].p[P_MUTE] = 0;
        drop_out = 0;
        return;
    }
    take = drop_takes();                              /* (nothing kept, or nothing to take: no DROP) */
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        if (take >> tr & 1u) {
            trk[tr].p[P_MUTE] = 1;
            tessera_kill(&trk[tr]);
        }
    drop_out = (uint8_t)take;
}
/* DROP's key (GLO / MIXER / LANDSCAPE, Cosmati's TRACKS button): 1 = a DROP now or waiting, 0 = back or called off,
 * -1 = nothing to drop (no ANCHOR, BASS or RHYTHM kept, or every other track muted already): nothing done */
int dub_drop_press(void)
{
    if (!drop_out && !drop_pend && !drop_takes()) return -1;
    if (!song.playing) { drop_pend = 0; drop_now(); }
    else drop_pend ^= 1u;
    return (drop_out != 0) ^ drop_pend;
}
/* DROP for the screens: bit 0 the tracks are out, bit 1 a change waits for the bar line */
uint32_t dub_drop_state(void) { return (drop_out != 0) | (uint32_t)drop_pend << 1; }
uint32_t dub_drop_keep(void) { return drop_keep(); }
#endif
/* MENU MUTES (hand mutes on the beat): GLO's mute keys and C4's UNMUTE ALL, while playing, wait for the next bar line
 * (BAR) or phrase line (PHRASE, the CHAIN's); the key blinks until then, and pressed again it is called off. NOW (0):
 * at once, as before. Stopped: at once. */
static uint8_t mute_pend;                             /* the tracks whose mute key waits for the line */
static uint32_t mute_bar = 0xFFFFFFFFu;               /* the bar last seen playing */
static void mute_now(uint32_t tr)                     /* the mute key's change: muted, or back in */
{
    track_t *t = &trk[tr];
    if (t->p[P_MUTE]) {
        t->p[P_MUTE] = 0;
        (void)entries_hand_in(tr);                    /* (out by Entries meanwhile: back in too) */
    } else if (!entries_hand_in(tr)) {                /* (out by Entries: back in, left alone a section) */
        t->p[P_MUTE] = 1;
        tessera_kill(t);
    }
}
/* GLO's black key tr (all: C4's UNMUTE ALL): now, or on the line MUTES says */
void mute_press(uint32_t tr, int all)
{
    uint32_t i, m = 0;
    for (i = 0; i < TESSERA_TRACKS; i++) m |= (trk[i].p[P_MUTE] != 0) << i;
    if (song.playing && settings_mute_q) {
        mute_pend = all ? (uint8_t)m : (uint8_t)(mute_pend ^ (tr < TESSERA_TRACKS ? 1u << tr : 0u));
    } else if (all) {
        for (i = 0; i < TESSERA_TRACKS; i++) trk[i].p[P_MUTE] = 0;
        mute_pend = 0;
    } else if (tr < TESSERA_TRACKS) {
        mute_now(tr);
    }
}
uint32_t mute_waiting(void)                           /* the keys that blink (and the tracks a DROP will change) */
{
    uint32_t m = mute_pend;
#if TESS_DUB
    if (drop_pend) m |= drop_out ? drop_out : drop_takes();
#endif
    return song.playing ? m : 0u;
}
/* MIXER's underline under a waiting MUTE (ui_mono.c mo_strip): how much of the bar or phrase before its line has gone,
 * in w parts (0..w-1; the bars counted from PLAY, as mute_tick counts them) */
uint32_t mute_wait_part(uint32_t w)
{
    uint32_t n = settings_mute_q < 2u ? 1u : fc_bars(), beat = seq_beat_samples();
    return ((bar_n % n * 4u + beat_n) * beat + beat_pos % beat) * w / (n * 4u * beat);
}
static void mute_tick(void)                           /* entries_tick: a waiting key's line */
{
    uint32_t b = bar_n, tr;
    if (mute_pend && (!song.playing || !settings_mute_q ||
                      (mute_bar != 0xFFFFFFFFu && b != mute_bar && (settings_mute_q < 2u || b % fc_bars() == 0u)))) {
        for (tr = 0; tr < TESSERA_TRACKS; tr++)
            if (mute_pend >> tr & 1u) mute_now(tr);
        mute_pend = 0;
    }
#if TESS_DUB
    if (drop_pend && (!song.playing || (mute_bar != 0xFFFFFFFFu && b != mute_bar))) {   /* (DROP: on the bar line) */
        drop_pend = 0;
        drop_now();
    }
#endif
    mute_bar = song.playing ? b : 0xFFFFFFFFu;
}

/* GLO's mute key on track tr while it is out: back in now, left alone until the next section. 1 if it was out */
int entries_hand_in(uint32_t tr)
{
    uint32_t b = 1u << tr;
    if (tr >= TESSERA_TRACKS || !(et_heard_out(ETS) & b)) return 0;
#if TESSERA_TRACKS > 4
    if (tr >= 4u && (et.alts >> tr & 1u)) et.turn |= (uint8_t)b, et.pend_turn |= (uint8_t)b;   /* (TURNS: its turn) */
    if (tr < 4u && (et.alts >> (tr + 4u) & 1u))
        et.turn &= (uint8_t)~(b << 4), et.pend_turn &= (uint8_t)~(b << 4);
    if (!(et.out & b)) { entry_gain[tr] = 32768; return 1; }
#endif
    et.out &= (uint8_t)~b;
    et.pend_out &= (uint8_t)~b;
    et.lock |= (uint8_t)b;
    et.since[tr] = 0;
    entry_gain[tr] = 32768;
    return 1;
}

/* the ENTRIES page and GLO's keys: the tracks out, those to change on the next line (the warning), each one's role
 * (AUTO's guess shown) */
uint32_t tessera_entries_get(uint32_t *warn, uint8_t role[TESSERA_TRACKS])
{
    uint32_t tr;
    if (warn) {
        uint32_t w = (uint32_t)(et.pend_in | et.pend_out);
#if TESSERA_TRACKS > 4
        uint32_t x = (uint32_t)(et.turn ^ et.pend_turn) & 0xF0u;
        w |= x | x >> 4;                              /* (TURNS: the pair changing hands) */
#endif
        *warn = song.playing && (tessera.et_amount || et_grid_on() || et_rel_mask()) ? w : 0u;
    }
    if (role && !song.playing) {                      /* (stopped: AUTO's guess from the settings as they are now) */
        memset(et.avg, 0, sizeof et.avg);
        et_guess_all(ETS);
    }
    if (role)
        for (tr = 0; tr < TESSERA_TRACKS; tr++) role[tr] = (uint8_t)et_role(ETS, tr);
    return song.playing && (tessera.et_amount || et.final || et_grid_on() || et_rel_mask()) ? et_heard_out(ETS) : 0u;
}

#if TESS_MAP
/* GLO > MAP: the piece played forward from PLAY on copies (the CHAIN's place, Entries' state), with the settings as they
 * are now: each phrase's letter, the tracks out, the planned energy; and while playing the next phrase line where
 * something changes. Playing, what AUTO has heard (its guesses) and the plan's time so far are the live ones; a hand's
 * mutes count as they are now. Nothing live moves (stopped: the plan's clock and the CHAIN's seed set as PLAY sets
 * them, which is what PLAY does next). A planned piece's phrases all (up to TESS_MAP_COLS x 255); else 32 from PLAY,
 * more as it plays on */
static struct {
    uint32_t want;                                    /* keep the state at this phrase + 1 (0: none wanted) */
    uint32_t bar, at;                                 /* the bar it begins on, its time since PLAY in samples */
    et_state_t ent;                                   /* Entries' state as that phrase begins */
    fc_st_t now, before;                              /* the CHAIN's place there, and a phrase before */
} map_go;
void tessera_map_at(tess_map_t *m, uint32_t first, uint32_t per)
{
    static et_state_t sim;
    fc_st_t c, was;
    uint32_t p, col, bars = fc_bars(), playing = song.playing, form = tessera.fc_form && fc_len(), n, cols, end;
    uint32_t moves = tessera.et_amount || et_grid_on() || et_rel_mask(), plet = 0, pout = 0;
    TESS_IRQ_OFF();
    if (!song.playing) {
        planner_play();
        fchain.seed = fc_seed();
    }
    sim = et_live;                                    /* (what it has heard; the rest set as PLAY sets it) */
    TESS_IRQ_ON();
    if (!playing) {
        sim.heard = 0;
        memset(sim.avg, 0, sizeof sim.avg);
    }
    et_start(&sim);
    if (moves) et_first(&sim);
    fc_top(&c, 0);
    was = c;
    m->now = playing ? bar_n / bars : 0xFFFFFFFFu;
    m->planned = (uint8_t)(pl_on() != 0);
    n = planner_phrases();
    if (!n) {
        n = 32;
        if (playing && m->now + 8u > n) n = (m->now + 8u + 15u) & ~15u;
    }
    if (n > TESS_MAP_COLS * 255u) n = TESS_MAP_COLS * 255u;
    if (first > n) first = n;
    cols = n - first < TESS_MAP_COLS ? n - first : TESS_MAP_COLS;
    if (!per) per = cols ? (n - first + cols - 1u) / cols : 1u;
    if (per > 255u) per = 255u;
    cols = (n - first + per - 1u) / per;
    if (cols > TESS_MAP_COLS) cols = TESS_MAP_COLS;
    end = first + cols * per;                         /* (the phrases drawn: first .. end - 1) */
    m->n = n;
    m->first = first;
    m->per = (uint8_t)per;
    m->cols = (uint8_t)cols;
    m->bars = (uint8_t)bars;
    m->moves = (uint8_t)moves;
    m->used = (uint8_t)et_present(&sim);
    m->anchors = (uint8_t)et_mask(&sim, ET_ANCHOR);
    m->muted = (uint8_t)et_hand_muted();
    for (p = 0; p < TESSERA_TRACKS; p++) m->role[p] = (uint8_t)et_role(&sim, p);
    m->next_p = 0xFFFFFFFFu;
    for (p = 0; p < n; p++) {
        uint32_t let = form ? fc_letter_at(c.pos) : 3u, o = moves ? et_heard_out(&sim) : 0u;
        if (p + 1u == map_go.want) map_go.ent = sim, map_go.now = c, map_go.before = was, map_go.want = 0;
        if (p >= first && p < end) {
            col = (p - first) / per;
            if (p == first + col * per) {
                m->let[col] = (uint8_t)(let | (form ? (c.pos & 3u) << 2 : 0u));
                m->out[col] = 0xFF;
                m->en[col] = (uint8_t)(m->planned ? (uint32_t)pl_shape(pl_phrase_at(p)) >> 7 : 0u);
            }
            if (p && (c.moved & 1u)) m->let[col] |= 0x80u;
            m->out[col] &= (uint8_t)o;
        } else if (p >= end && (!playing || m->next_p != 0xFFFFFFFFu))
            break;                                    /* (past the columns, NEXT found or not wanted) */
        if (playing && p > m->now && m->next_p == 0xFFFFFFFFu && (let != plet || o != pout)) {
            m->next_p = p;
            m->next_let = (uint8_t)let;
            m->next_in = (uint8_t)(pout & ~o);
            m->next_out = (uint8_t)(o & ~pout);
        }
        plet = let, pout = o;
        if (p + 1u < n) {
            if (moves) {
                et_decide(&sim, p + 1u, &c);
                et_apply(&sim, p + 1u);
            }
            was = c;
            fc_step(&c);
        }
    }
}
/* MAP's play from phrase p: the piece worked out to there (the map's own way, so it plays on as the map shows), kept
 * for the transport (seq.c transport_req 4) */
int tessera_map_play(tess_map_t *m, uint32_t p)
{
    map_go.want = p + 1u;
    tessera_map(m);
    if (map_go.want) {                                /* (not reached) */
        map_go.want = 0;
        return 0;
    }
    map_go.bar = p * fc_bars();
    map_go.at = pl_t(map_go.bar * 4u);
    return map_go.bar < 43000u;                       /* (seq_seek's 32 bits: six hours at 480 BPM) */
}
uint32_t tessera_map_bar(void) { return map_go.bar; }
void tessera_map_go(void)                             /* seq.c, between blocks: PLAY's state, then that phrase's */
{
    uint32_t tr, heard;
    fchain.now = map_go.now;
    fchain.before = map_go.before;
    fchain.ok = 1;
    plan.last_b = map_go.bar * 4u;
    plan.run = plan.at_b = map_go.at;
    et_live = map_go.ent;
    et_live.bar = map_go.bar;                         /* (its line is done: decided and applied in the copy) */
    heard = tessera.et_amount || et_grid_on() || et_rel_mask() ? et_heard_out(&et_live) : 0u;
    for (tr = 0; tr < TESSERA_TRACKS; tr++)
        entry_gain[tr] = ((heard | et_live.fin) >> tr & 1u) ? 0 : 32768;   /* (out, or fading in: from silence) */
}
#endif
#undef et
