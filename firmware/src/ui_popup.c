/* SPDX-License-Identifier: GPL-3.0-only */
/* Popups (docs/design: mock/r6_popups, README "Popups"), over the page dimmed (ui_draw.c: drawn under cv_dim).
 * An action sheet: what can be done with the page (OCT+ held; a "..." in the header says there is one) or with the
 * thing its cursor is on: a card from the bottom, its rows; KNOB 1 the row, KNOB 2 a row's value, OCT+ does it (a
 * destructive one asks its question first), OCT- closes.
 * A picker: a knob whose value is a name from a list (a wave, a source, a division; not a list of numbers) turning
 * on a page: the names
 * around its value in a card under its ring; it goes ST_KNOB_MS after the last turn, on OCT- or when another knob
 * turns. The knob edits as ever; the page under it waits. Included by ui_draw.c */
typedef struct {
    const char *label;
    void (*value)(char *b);                             /* its value at the right (0: none) */
    void (*turn)(int32_t s);                            /* KNOB 2 changes it (0: none) */
    void (*act)(void);                                  /* OCT+ does it (0: OCT+ steps the value) */
    uint8_t cf;                                         /* the question it asks first (CF_*), 0 none; with act: act
                                                         * asks it itself (after its checks), the row drawn red;
                                                         * SR_RED: no question, red (a destructive act) */
} sheet_row_t;
#define SR_RED 0xFFu
enum { POP_NONE, POP_SHEET, POP_PICK, POP_LIST };
#define POP_X 6                                         /* a sheet: 228 wide, its rows 20 px, 22 apart from y 28 */
#define POP_W 228
#define POP_ROW 22
#define POP_ROWS 9                                      /* a sheet's rows on the screen at once; more scroll (KNOB 1) */
#define POP_PICK_W 112                                  /* a picker: up to eight names, 20 px each; two whole columns */
static struct {
    uint8_t on, n, sel, col;
    uint8_t first;                                      /* a sheet's first row on the screen (more than POP_ROWS) */
    char title[24], sub[20];
    const sheet_row_t *rows;
    uint32_t t, sig;
} pop;

static void confirm_open(uint32_t kind, uint32_t trk);  /* ui_input.c */
static void edit_param(uint32_t slot, int32_t steps);
static void jam_take(void);
static int name_on(void);
static int new_on(void);
static void menu_words(char *d, const char *s, uint32_t n);   /* ui_menu.c */
static uint32_t slot_kind(void);                        /* ui_slots.c */
static void step_delete_edit(void);                     /* ui_input.c */
static int live_rec_sel(void);
static void slot_save_sheet(void);

static void pop_close(void)
{
    UZ(uz_pick_pin = 0);
    if (pop.on) {
        pop.on = POP_NONE;
        ui.force = 1;
    }
}
static void sheet_open(const char *title, const char *sub, const sheet_row_t *rows, uint32_t n)
{
    str_cpy(pop.title, title, sizeof pop.title);
    str_cpy(pop.sub, sub, sizeof pop.sub);
    pop.rows = rows;
    pop.n = (uint8_t)n;
    pop.sel = pop.first = 0;
    pop.on = POP_SHEET;
    ui.force = 1;
}

/* ----------------------------------------------------- the sheets --- */
/* the sound's (Stage, the sound pages) */
static void ps_save(void)
{
    uint32_t i;
    for (i = 0; i < NPAGES && PAGES[i].graph != GR_USER; i++)
        ;
    ui.home = 0;
    ui.page = (uint8_t)i;
    page_entered();
    slot_save_sheet();                                  /* (OCT+ then: its slot's sheet on Save here) */
}
static void ps_fav_v(char *b) { str_cpy(b, preset_favorite() ? "On" : "Off", 8); }
static void ps_fav(void) { preset_mark(!preset_favorite()); }
static void ps_undo(void) { undo_step(0); }
static const sheet_row_t SHEET_SOUND[] = {
    {"Init sound", 0, 0, 0, CF_INIT_SOUND}, {"Save as user\x85", 0, 0, ps_save, 0}, {"Favourite", ps_fav_v, 0, ps_fav, 0},
    {"Undo last load", 0, 0, ps_undo, 0}, {"Page map", 0, 0, smap_open, 0}};   /* (the map: an EDIT page's only,
                                                         * page_sheet_open; EDIT itself turns the pages, Theo 2026-11-26) */
#if TESS_KIT_FROM
/* a DRUM track's: KIT FROM, another DRUM track's kit for its hits (voice.c kit_track) */
static void kf_v(char *b)
{
    int32_t k = pid_get(PID_TESS(TX_KIT_FROM), song.sel);
    if (!k) { str_cpy(b, "Own", 8); return; }
    b[0] = 'T', b[1] = (char)('0' + k), b[2] = 0;
    if (!drum_track(&trk[(uint32_t)(k - 1) % NTRK])) str_cpy(b + 2, " (own)", 8);   /* (not a DRUM track: its own kit) */
}
static void kf_t(int32_t s)
{
    int32_t k = pid_get(PID_TESS(TX_KIT_FROM), song.sel), n = TESSERA_TRACKS + 1;
    k = (k + (s > 0 ? 1 : n - 1)) % n;
    if (k == (int32_t)song.sel + 1) k = (k + (s > 0 ? 1 : n - 1)) % n;   /* (never itself) */
    pid_set(PID_TESS(TX_KIT_FROM), song.sel, k);
}
static const sheet_row_t SHEET_SOUND_KF[] = {
    {"Init sound", 0, 0, 0, CF_INIT_SOUND}, {"Save as user\x85", 0, 0, ps_save, 0}, {"Favourite", ps_fav_v, 0, ps_fav, 0},
    {"Undo last load", 0, 0, ps_undo, 0}, {"Kit from", kf_v, kf_t, 0, 0}, {"Page map", 0, 0, smap_open, 0}};
#endif
#if TESSERA_MIDI_ONLY
/* Tessera MIDI: no sounds, no presets to save or mark: the track's settings (ENV, LFO, VOICE ..) back to their
 * defaults, and the undo */
static const sheet_row_t SHEET_TM_TRACK[] = {{"Reset settings", 0, 0, 0, CF_INIT_SOUND}, {"Undo last load", 0, 0, ps_undo, 0}};
#endif
/* the song's (SONG) */
static int ps_song_free(void)
{
    if (chain_busy()) {
        ui_message("STOP TO EDIT");
        return 0;
    }
    return 1;
}
static void ps_row_insert(int dup)                     /* a section at the row picked: its copy, or the patterns now */
{
    uint32_t r = ui.song_row < chain_config.count ? ui.song_row : chain_config.count, i, k;
    if (!ps_song_free())
        return;
    if (chain_config.count >= CHAIN_ROWS) {
        ui_message("SONG FULL");
        return;
    }
    for (i = chain_config.count; i > r; i--) {
        chain_config.row[i] = chain_config.row[i - 1u];
        memcpy(chain_patterns[i], chain_patterns[i - 1u], NTRK);
    }
    if (!dup || r >= chain_config.count) {
        for (k = 0; k < NTRK; k++)
            chain_patterns[r][k] = trk[k].pattern;
        chain_config.row[r].repeat = 1;
        chain_config.row[r].slot = chain_patterns[r][0];
    }
    chain_config.count++;
    ui_message(dup ? "SECTION COPIED" : "SECTION ADDED");
}
static void ps_insert(void) { ps_row_insert(0); }
static void ps_dup(void) { ps_row_insert(1); }
static void ps_jam_v(char *b)
{
    fmt_int(b, jam.n);
    str_cpy(b + str_len(b), jam.n == 1u ? " row" : " rows", 6);
}
static void ps_jam(void)
{
    if (!ps_song_free())
        return;
    if (!jam.n)
        ui_message("NO JAM YET");
    else if (chain_config.count)
        confirm_open(CF_TAKE_JAM, 0);
    else
        jam_take();
}
static const sheet_row_t SHEET_SONG[] = {
    {"Insert section", 0, 0, ps_insert, 0}, {"Duplicate section", 0, 0, ps_dup, 0}, {"Delete section", 0, 0, 0, CF_DEL_ROW},
    {"Take jam", ps_jam_v, 0, ps_jam, 0}, {"Clear song", 0, 0, 0, CF_CLEAR_SONG}};

#if TESS_DUB
/* CHAIN (Tessera MIDI, Cosmati): a dub FORM onto the project (entries.c dub_form_apply: the CHAIN's FORM, PHRASE, REPEATs and
 * WANDER, ENTRIES' AMOUNT, DWELL, STYLE and the grid by each track's ROLE). KNOB 2 the FORM, OCT+ writes it; every
 * setting stays editable after (Cosmati: the grid's head menu) */
static uint8_t ch_dub;
static void ch_dub_v(char *b) { str_cpy(b, dub_form_name(ch_dub % dub_form_count()), 12); }
static void ch_dub_t(int32_t s)
{
    uint32_t n = dub_form_count();
    ch_dub = (uint8_t)((ch_dub + n + (s > 0 ? 1u : n - 1u)) % n);
}
static void ch_dub_go(void)
{
#if TESS_GENRE
    if (dub_form_apply(ch_dub % dub_form_count())) ui_message("FORM SET");
#else
    if (dub_form_apply(ch_dub % dub_form_count())) ui_message("DUB FORM SET");
#endif
    ui.force = 1;
}
#if TESS_GENRE
/* the FORM picked's feel (entries.c dub_feel_apply: TEMPO, GROOVE, SWING, ATLAS's BANK, MOVES' STYLE, the BUILD), and
 * the BUILD's own rows (INTO, BARS, ROLL, CUT; OCT+ steps them) */
static void ch_feel_v(char *b)
{
    fmt_int(b, (int32_t)dub_feel_bpm(ch_dub % dub_form_count()));
    str_cpy(b + str_len(b), " BPM", 5);
}
static void ch_feel_go(void)
{
    if (dub_feel_apply(ch_dub % dub_form_count())) ui_message("FEEL SET");
    ui.force = 1;
}
static void ch_bd_turn(uint8_t *f, uint32_t n, int32_t s)
{
    *f = (uint8_t)((*f + n + (s > 0 ? 1u : n - 1u)) % n);
    ui.force = 1;
}
static void ch_into_v(char *b) { static const char *const N[] = {"OFF", "A", "B", "C", "NEW"}; str_cpy(b, N[tessera.bd_into % 5u], 4); }
static void ch_into_t(int32_t s) { ch_bd_turn(&tessera.bd_into, TESS_BD_INTOS + 1u, s); }
static void ch_bars_v(char *b)
{
    fmt_int(b, 1 << (tessera.bd_bars % TESS_BD_NBARS));
    str_cpy(b + str_len(b), " BAR", 5);
}
static void ch_bars_t(int32_t s) { ch_bd_turn(&tessera.bd_bars, TESS_BD_NBARS, s); }
static void ch_roll_v(char *b)
{
    if (!tessera.bd_roll) str_cpy(b, "OFF", 4);
    else b[0] = 'T', b[1] = (char)('0' + tessera.bd_roll % 10u), b[2] = 0;
}
static void ch_roll_t(int32_t s) { ch_bd_turn(&tessera.bd_roll, TESSERA_TRACKS + 1u, s); }
static void ch_cut_v(char *b) { static const char *const N[] = {"OFF", "KICK", "BASS", "BOTH"}; str_cpy(b, N[tessera.bd_cut % 4u], 5); }
static void ch_cut_t(int32_t s) { ch_bd_turn(&tessera.bd_cut, TESS_BD_CUTS, s); }
static const sheet_row_t SHEET_CHAIN[] = {{"Form", ch_dub_v, ch_dub_t, ch_dub_go, SR_RED}, {"Its feel", ch_feel_v, 0, ch_feel_go, SR_RED},
                                          {"Build into", ch_into_v, ch_into_t, 0, 0}, {"Build bars", ch_bars_v, ch_bars_t, 0, 0},
                                          {"Build roll", ch_roll_v, ch_roll_t, 0, 0}, {"Build cut", ch_cut_v, ch_cut_t, 0, 0}};
#else
static const sheet_row_t SHEET_CHAIN[] = {{"Dub form", ch_dub_v, ch_dub_t, ch_dub_go, SR_RED}};
#endif
#endif
#if TESS_LFORM
/* PIECE (Tessera MIDI, Cosmati, the Daisy): roll the form (planner.c tessera_form_roll: CHAIN, ENTRIES, PIECE, ENERGY from a seed, the
 * tracks left alone), or put back what was there before the last roll */
static void pf_roll(void)
{
    tessera_form_roll(fm1_ms ^ (uint32_t)tessera.seed[0] << 16);
    ui_message("FORM ROLLED");
    ui.force = 1;
}
static void pf_undo(void)
{
    ui_message(tessera_form_unroll() ? "ROLL UNDONE" : "NOTHING TO UNDO");
    ui.force = 1;
}
static const sheet_row_t SHEET_PIECE[] = {{"Roll the form", 0, 0, pf_roll, 0}, {"Undo roll", 0, 0, pf_undo, 0}};
#endif

#if TESS_CH_CARDS
/* CHORDS: the cursor's chord (on "+": the last) copied after itself, or taken out */
static uint32_t ch_card_chord(void)
{
    uint32_t n = gen_chord_ulen(&tessera.chord[song.sel % TESSERA_TRACKS]), at = ch_card_at();
    return at < n ? at : n - 1u;
}
static void ch_card_copy(void)
{
    uint32_t at = ch_card_chord();
    if (tessera_chord_card(song.sel, at, TESS_CC_COPY, 0)) ch_card_cur = (uint8_t)(at + 1u);
    else ui_message("USER FULL: 8");
}
static void ch_card_del(void)
{
    if (!tessera_chord_card(song.sel, ch_card_chord(), TESS_CC_DEL, 0)) ui_message("ONE STAYS");
}
static const sheet_row_t SHEET_CHCARDS[] = {{"Copy chord", 0, 0, ch_card_copy, 0},
                                            {"Delete chord", 0, 0, ch_card_del, SR_RED}};
#endif
#if TESS_CH_NOTES
static void ch_steps_clear(void)
{
    uint32_t tr = song.sel % TESSERA_TRACKS, i;
    for (i = 0; i < TESS_CH_SLEN; i++) tessera.ch_stp[tr][i] = 0;
#if TESS_CH_SQ
    for (i = 0; i < TESS_CH_SLEN; i++) tessera.ch_sq[tr][i] = 0;   /* (and their types, inversions) */
#endif
}
static const sheet_row_t SHEET_CHSTEPS[] = {{"All steps to 0", 0, 0, ch_steps_clear, SR_RED}};
#endif

/* the pattern's (NOTES, the drum grid, PATTERN: OCT+ held; TOOLS' Clear pattern lives here) */
static void nt_quantize_v(char *b){str_cpy(b,ui.note_grid==2u?"0.25 step":ui.note_grid==1u?"0.5 step":"1 step",16);}
static void nt_quantize_grid(int32_t s){ui.note_grid=(uint8_t)clamp((int32_t)ui.note_grid+s,0,2);ui.force=1;}
static void nt_quantize(void){ui.note_copy=ui.note_move=0;note_quantize(RECORD_UNIT>>ui.note_grid);ui.force=1;}
/* .. the pitch accumulator's LIMIT and MODE (the track's: step_acc.c; OCT+ steps them) */
static void nt_acclim_v(char *b) { fmt_int(b, tessera_param_get(trk_index(TSEL), TX_ACC_LIMIT)); }
static void nt_acclim(int32_t s)
{
    uint32_t tr = trk_index(TSEL);
    tessera_param_set(tr, TX_ACC_LIMIT, tessera_param_get(tr, TX_ACC_LIMIT) + (s > 0 ? 1 : -1));
}
static void nt_accmode_v(char *b)
{
    static const char *const M[TESS_ACC_MODES] = {"Wrap", "Ping", "Clamp"};
    str_cpy(b, M[tessera_param_get(trk_index(TSEL), TX_ACC_MODE) % TESS_ACC_MODES], 8);
}
static void nt_accmode(int32_t s)                      /* (round: OCT+ goes on past CLAMP to WRAP) */
{
    uint32_t tr = trk_index(TSEL);
    tessera_param_set(tr, TX_ACC_MODE, (tessera_param_get(tr, TX_ACC_MODE) + (s > 0 ? 1 : TESS_ACC_MODES - 1)) %
                                       TESS_ACC_MODES);
}
/* .. its DIR (TX_SEQ_DIR: the pattern's; a mod moving it: "FWD>PEND", the pattern's and the one playing, seq_dir.c).
 * The live part changes at most every 300 ms and stays 1 s after the mod last moved DIR away, so a mod near a boundary
 * no longer flickers the row between "FWD" and "FWD>PEND" a step at a time (3.5-beta7) */
static void nt_dir_v(char *b)
{
    static uint8_t shown, live;
    static uint32_t t_set, t_away;
    const char *const *nm = pid_desc(PID_TESS(TX_SEQ_DIR), 0)->names;
    uint32_t d = (uint32_t)tessera_param_get(trk_index(TSEL), TX_SEQ_DIR) % SEQ_DIRS, now = seq_dir_now(TSEL) % SEQ_DIRS;
    if (now != d) {
        if (!live) shown = (uint8_t)now, t_set = fm1_ms;
        live = 1;
        t_away = fm1_ms;
    } else if (live && fm1_ms - t_away >= 1000u)
        live = 0;
    if (live && now != shown && fm1_ms - t_set >= 300u) shown = (uint8_t)now, t_set = fm1_ms;
    str_cpy(b, nm[d], 8);
    if (live) {
        str_cpy(b + str_len(b), ">", 2);
        str_cpy(b + str_len(b), nm[shown % SEQ_DIRS], 8);
    }
}
static void nt_dir(int32_t s)                          /* (round: OCT+ goes on past DRUNK to FWD) */
{
    uint32_t tr = trk_index(TSEL);
    tessera_param_set(tr, TX_SEQ_DIR, (tessera_param_get(tr, TX_SEQ_DIR) + (s > 0 ? 1 : SEQ_DIRS - 1)) % SEQ_DIRS);
}
/* .. the track's SWING (STEP and ARP: not on GEN's knobs) */
static void nt_swing_v(char *b) { fmt_int(b, TSEL->p[P_SSWING]); str_cpy(b + str_len(b), "%", 2); }
static void nt_swing(int32_t s)
{
    const param_desc_t *d = track_desc(TSEL, P_SSWING);
    TSEL->p[P_SSWING] = (int16_t)clamp(TSEL->p[P_SSWING] + s, d->min, d->max);
    motion_capture(TSEL, P_SSWING, TSEL->p[P_SSWING]);
    ui.force = 1;
}
/* .. and the SEQ tools (seq_tools.c): DOUBLE, HALF, EUCLID's hits and rotation (KNOB 2; OCT+ writes it); SNAP TO SCALE
 * where the keys play notes (a kit, slices: no row) */
#define SHEET_PATTERN_ROWS \
    {"Double", seqt_double_v, 0, seqt_double, 0}, {"Half", seqt_half_v, 0, seqt_half, 0}, \
    {"Euclid", seqt_hits_v, seqt_hits_turn, seqt_euclid, 0}, {"Euclid turn", seqt_rot_v, seqt_rot_turn, seqt_euclid, 0}, \
    {"Direction", nt_dir_v, nt_dir, 0, 0}, \
    {"Accum limit", nt_acclim_v, nt_acclim, 0, 0}, {"Accum mode", nt_accmode_v, nt_accmode, 0, 0}, \
    {"Swing", nt_swing_v, nt_swing, 0, 0}, {"Clear pattern", 0, 0, 0, CF_CLEAR_SEQ}, {"Clear motion", 0, 0, 0, CF_CLEAR_MOTION}
#if TESSERA_MIDI_ONLY                                   /* (DICE: KNOB 2 its density / octaves, OCT+ rolls) */
#define SHEET_DICE {"Dice", seqt_dens_v, seqt_dens_turn, seqt_dice, 0},
#define SHEET_DICE_OCT {"Dice range", seqt_oct_v, seqt_oct_turn, seqt_dice, 0},
#else
#define SHEET_DICE
#define SHEET_DICE_OCT
#endif
static const sheet_row_t SHEET_PATTERN[] = {{"Quantize",nt_quantize_v,nt_quantize_grid,nt_quantize,0},
    {"Snap to scale", 0, 0, seqt_snap, 0}, SHEET_DICE SHEET_DICE_OCT SHEET_PATTERN_ROWS};
static const sheet_row_t SHEET_PATTERN_KIT[] = {{"Quantize",nt_quantize_v,nt_quantize_grid,nt_quantize,0}, SHEET_DICE
    SHEET_PATTERN_ROWS};
/* PATTERNS' (OCT+): the selected track's pattern; Copy to: its place picked on the grid (ui_patterns.c). Tessera MIDI:
 * Change on, when a pattern picked while playing starts (seq.c settings_pat_q, the device's: KNOB 2 / OCT+ turn it) */
#if TESSERA_MIDI_ONLY
static void pq_v(char *b) { static const char *const N[PQ_N] = {"Loop", "Bar", "Phrase"}; str_cpy(b, N[settings_pat_q % PQ_N], 8); }
static void pq_t(int32_t s)
{
    uint32_t v = settings_pat_q % PQ_N;
    settings_pat_q = (uint8_t)(s > 0 ? (v + 1u < PQ_N ? v + 1u : v) : s < 0 ? (v ? v - 1u : 0u) : (v + 1u) % PQ_N);
    settings_save();
}
static void pq_step(void) { pq_t(0); }
#define SHEET_PATQ , {"Change on", pq_v, pq_t, pq_step, 0}
#else
#define SHEET_PATQ
#endif
static const sheet_row_t SHEET_PATTERNS[] = {{"Copy to\x85", 0, 0, ptc_start, 0}, {"Delete pattern", 0, 0, 0, CF_DEL_PAT} SHEET_PATQ};

/* MUTES (core.h settings_mute_q, saved with the settings): its names and a step (s > 0 on, < 0 back, stopping at the
 * ends; 0 round, MENU's OCT+). MENU > MUTES and MIXER's sheet turn this one setting */
static const char *const MUTE_Q_NAME[3] = {"NOW", "BAR", "PHRASE"};
static void mute_q_step(int32_t s)
{
    uint32_t v = settings_mute_q % 3u;
    settings_mute_q = (uint8_t)(s > 0 ? (v < 2u ? v + 1u : v) : s < 0 ? (v ? v - 1u : 0u) : (v + 1u) % 3u);
}
static void mq_v(char *b) { str_cpy(b, MUTE_Q_NAME[settings_mute_q % 3u], 8); }
static void mq_t(int32_t s) { mute_q_step(s); settings_save(); }
/* MIXER's (OCT+ held, free since the key grammar's M2 moved PAN to OCT- held): MUTES, as MENU > MUTES */
static const sheet_row_t SHEET_MIXER[] = {{"Mutes", mq_v, mq_t, 0, 0}};

/* MODS' (OCT+ held; OCT+ tapped stays the mod's BI / UNI): the project's MIX buses, each one's MODE and LAG (cord.c,
 * TX_BUSA_MODE ..: KNOB 2 turns it, OCT+ steps it; a MODE goes round, a LAG stops at its ends) */
#if TESS_BUS_CD
#define BUS_PID(k) ((k) < 4u ? TX_BUSA_MODE + (k) : TX_BUSC_MODE + (k) - 4u)   /* (C, D: 0x2AB..: not after B's) */
#else
#define BUS_PID(k) (TX_BUSA_MODE + (k))
#endif
static void bus_v(char *b, uint32_t k) { str_cpy(b, pid_desc(PID_TESS(BUS_PID(k)), 0)->names[cord_bus_get(k)], 8); }
static void bus_turn(uint32_t k, int32_t s)
{
    int32_t v = (int32_t)cord_bus_get(k) + (s > 0 ? 1 : -1);
    tessera_param_set(0, BUS_PID(k), k & 1u ? v : (v + CB_MODES) % CB_MODES);
}
#define BUS_ROW_(k) static void bus_v##k(char *b) { bus_v(b, k); } static void bus_t##k(int32_t s) { bus_turn(k, s); }
BUS_ROW_(0) BUS_ROW_(1) BUS_ROW_(2) BUS_ROW_(3)
#if TESS_BUS_CD
BUS_ROW_(4) BUS_ROW_(5) BUS_ROW_(6) BUS_ROW_(7)
#endif
#undef BUS_ROW_
static const sheet_row_t SHEET_MODS[] = {{"Clear mod", 0, 0, cu_clear, SR_RED}, {"Bus A mode", bus_v0, bus_t0, 0, 0}, {"Bus A lag", bus_v1, bus_t1, 0, 0},
    {"Bus B mode", bus_v2, bus_t2, 0, 0}, {"Bus B lag", bus_v3, bus_t3, 0, 0}
#if TESS_BUS_CD
    , {"Bus C mode", bus_v4, bus_t4, 0, 0}, {"Bus C lag", bus_v5, bus_t5, 0, 0}, {"Bus D mode", bus_v6, bus_t6, 0, 0},
    {"Bus D lag", bus_v7, bus_t7, 0, 0}
#endif
    };

/* a page's settings past its eight knobs (the key grammar's rule 3, M3) as a sheet's rows: row k is setting sr.pid[k] of
 * track sr.tr[k], its value as its card says it (params.c param_format), KNOB 2 a step a detent (a percent: as turned),
 * OCT+ a step on (ON / OFF: round) */
#define SR_N (12u + 4u * TESS_BREATH)                   /* (MIDI OUT's: SOUND, DRUM MAP, SECTION PC of four tracks; +4,
                                                         * a generator's GEN with Make room, Fill gaps, Keep out) */
static struct {
    uint16_t pid[SR_N];
    uint8_t tr[SR_N], n;
    char lb[SR_N][14];
} sr;
static void sr_add(const char *lb, uint32_t pid, uint32_t tr)
{
    if (sr.n >= SR_N) return;
    str_cpy(sr.lb[sr.n], lb, sizeof sr.lb[0]);
    sr.pid[sr.n] = (uint16_t)pid;
    sr.tr[sr.n++] = (uint8_t)tr;
}
static void sr_tracks(const char *lb, uint32_t x)        /* "Sound T1" .. "Sound T4": TX_ x of each track */
{
#if CORE_TRACKS > 4
    for (uint32_t k = UI_BASE; k < UI_BASE + UI_NT; k++) {   /* (the selected track's bank: 1..4 or 5..8) */
#else
    for (uint32_t k = 0; k < TESSERA_TRACKS; k++) {
#endif
        sr_add(lb, PID_TESS(x), k);
        sr.lb[sr.n - 1u][str_len(lb) - 1u] = (char)('1' + k);
    }
}
#if TESS_GENRE
/* the genre tools' sheet rows that are no parameter (no ids left): GROOVE's AMOUNT (TEMPO), HAT ROLLS (an ATLAS track's
 * GEN), the MIDI ECHO's CC, its value, its change a repeat and LOUD (ECHO); saved in TSP_GENRE2 */
enum { SR_GAMT = 0xFF00u, SR_HROLL, SR_ECC, SR_EOPEN, SR_ESTEP, SR_ELOUD, SR_GWAGE, SR_BED, SR_BAMT, SR_BSTY, SR_REFR, SR_EREL, SR_RROOM, SR_RGAPS, SR_RAVOID };   /* (SR_GWAGE: GROW's AGE, in its
                                                         * record's bytes: tessera.c tess_put_cells) */
#if TESS_GENRE2
static const char *const SR_HR_N[TESS_HR_LEVELS] = {"OFF", "SOME", "MORE", "LOTS"};
#endif
#if TESS_BREATH
#define SR_RL(k) (sr.pid[k] == SR_RROOM ? tessera.rl_room : sr.pid[k] == SR_RGAPS ? tessera.rl_gaps : tessera.rl_avoid)
#endif
static int sr_x_v(char *b, uint32_t k)                  /* 1: row k is one of them, b its value */
{
    uint32_t tr = sr.tr[k] % TESSERA_TRACKS;
#if TESS_GENRE2
    int32_t v;
#endif
    switch (sr.pid[k]) {
#if TESS_GENRE2
    case SR_GAMT: v = tessera.grv_amt; break;
    case SR_HROLL: str_cpy(b, SR_HR_N[tessera.hat_roll[tr] % TESS_HR_LEVELS], 12); return 1;
    case SR_ECC:
        if (!tessera.ecc[tr]) { str_cpy(b, "OFF", 12); return 1; }
        str_cpy(b, "CC ", 12);
        fmt_int(b + 3, tessera.ecc[tr]);
        return 1;
    case SR_EOPEN: v = tessera.ecc_open[tr]; break;
    case SR_ESTEP: v = tessera.ecc_step[tr]; break;
    case SR_ELOUD: str_cpy(b, tessera.e_loud[tr] ? "LOUD" : "ALL", 12); return 1;
#endif
#if TESS_BREATH && TESSERA_MIDI_ONLY
    case SR_BED:                                        /* (MODS > BREATH's MAKE BED: tpl.c bed_put) */
        if (!bed_tr) { str_cpy(b, "OFF", 12); return 1; }
        b[0] = 'T', b[1] = (char)('0' + bed_tr), b[2] = 0;
        return 1;
    case SR_BAMT: fmt_int(b, bed_amt); str_cpy(b + str_len(b), "%", 2); return 1;
    case SR_BSTY: str_cpy(b, bed_dub ? "DUB" : "AMBIENT", 12); return 1;
    case SR_REFR: {                                     /* OFF, "1 BAR", "16 BARS" (midi_out.c mo_refresh_tick) */
        static const uint8_t BARS[TESS_RF_N] = {0, 1, 2, 4, 8, 16};
        uint32_t r = tessera.refresh[tr] % TESS_RF_N;
        if (!r) { str_cpy(b, "OFF", 12); return 1; }
        fmt_int(b, BARS[r]);
        str_cpy(b + str_len(b), r == 1u ? " BAR" : " BARS", 12 - str_len(b));
        return 1;
    }
#endif
#if TESS_ET_REL
    case SR_EREL: {                                     /* OFF, "SWAP T3", "WITH T3" (entries.c et_rel) */
        uint32_t r = tessera.et_rel[tr];
        if (!r || r >= TESS_ER_N) { str_cpy(b, "OFF", 12); return 1; }
        str_cpy(b, r <= TESSERA_TRACKS ? "SWAP T1" : "WITH T1", 12);
        b[6] = (char)('1' + (r - 1u) % TESSERA_TRACKS);
        return 1;
    }
#endif
#if TESS_BREATH
    case SR_RROOM: case SR_RGAPS: case SR_RAVOID: {     /* OFF, or "T3" (tessera.c tess_rel_keep, tess_keep_out) */
        uint32_t r = SR_RL(k)[tr];
        if (!r || r > TESSERA_TRACKS) { str_cpy(b, "OFF", 12); return 1; }
        b[0] = 'T', b[1] = (char)('0' + r), b[2] = 0;
        return 1;
    }
#endif
#if TESS_GROW
    case SR_GWAGE: {                                    /* OFF, or "EVERY 2": a generation more each 2 times through */
        uint32_t a = tessera.grow[tr].age;
        if (!a || a >= GEN_GW_AGES) { str_cpy(b, "OFF", 12); return 1; }
        str_cpy(b, "EVERY ", 12);
        fmt_int(b + 6, (int32_t)(1u << (a - 1u)));
        return 1;
    }
#endif
    default: return 0;
    }
#if TESS_GENRE2
    if (sr.pid[k] == SR_ESTEP && v > 0) b++[0] = '+';
    fmt_int(b, v);
    if (sr.pid[k] == SR_GAMT) str_cpy(b + str_len(b), "%", 2);
    return 1;
#endif
}
static int sr_x_turn(uint32_t k, int32_t s)            /* 1: row k is one of them, turned */
{
    uint32_t tr = sr.tr[k] % TESSERA_TRACKS;
    int32_t d = s > 0 ? 1 : -1;
    switch (sr.pid[k]) {
#if TESS_GENRE2
    case SR_GAMT: tessera.grv_amt = (uint8_t)clamp((int32_t)tessera.grv_amt + s, 0, 100); return 1;
    case SR_HROLL: tessera.hat_roll[tr] = (uint8_t)clamp((int32_t)tessera.hat_roll[tr] + d, 0, TESS_HR_LEVELS - 1); return 1;
    case SR_ECC: tessera.ecc[tr] = (uint8_t)clamp((int32_t)tessera.ecc[tr] + d, 0, 119); return 1;   /* (not the
                                                         * channel mode messages, 120..127) */
    case SR_EOPEN: tessera.ecc_open[tr] = (uint8_t)clamp((int32_t)tessera.ecc_open[tr] + s, 0, 127); return 1;
    case SR_ESTEP: tessera.ecc_step[tr] = (int8_t)clamp((int32_t)tessera.ecc_step[tr] + d, -32, 32); return 1;
    case SR_ELOUD: tessera.e_loud[tr] ^= 1u; return 1;
#endif
#if TESS_BREATH && TESSERA_MIDI_ONLY
    case SR_REFR: tessera.refresh[tr] = (uint8_t)clamp((int32_t)tessera.refresh[tr] + d, 0, TESS_RF_N - 1); return 1;
    case SR_BED: case SR_BAMT: case SR_BSTY: {          /* (each turn writes the bed again: its mods, as now) */
        uint32_t was = bed_tr, n;
        char m[24];
        if (sr.pid[k] == SR_BED) bed_tr = (uint8_t)clamp((int32_t)bed_tr + d, 0, TESSERA_TRACKS);
        else if (sr.pid[k] == SR_BAMT) bed_amt = (uint8_t)clamp((int32_t)bed_amt + s, 0, 100);
        else bed_dub ^= 1u;
        n = bed_put(was);
        if (!bed_tr) str_cpy(m, "NO BED", sizeof m);
        else if (!n) str_cpy(m, "NO FREE MOD", sizeof m);
        else {
            str_cpy(m, "BED: ", sizeof m);
            fmt_int(m + 5, (int32_t)n);
            str_cpy(m + str_len(m), n == 1u ? " MOD" : " MODS", sizeof m - str_len(m));
        }
        ui_message(m);
        return 1;
    }
#endif
#if TESS_ET_REL
    case SR_EREL: {                                     /* (a track's own number passed over) */
        int32_t r = clamp((int32_t)tessera.et_rel[tr] + d, 0, (int32_t)TESS_ER_N - 1);
        if (r && (uint32_t)(r - 1) % TESSERA_TRACKS == tr) r = clamp(r + d, 0, (int32_t)TESS_ER_N - 1);
        if (r && (uint32_t)(r - 1) % TESSERA_TRACKS == tr) r -= d;   /* (at an end: back) */
        tessera.et_rel[tr] = (uint8_t)r;
        return 1;
    }
#endif
#if TESS_BREATH
    case SR_RROOM: case SR_RGAPS: case SR_RAVOID: {     /* (the track's own number passed over) */
        uint8_t *a = &SR_RL(k)[tr];
        int32_t r = clamp((int32_t)*a + d, 0, (int32_t)TESSERA_TRACKS);
        if (r == (int32_t)tr + 1) r = clamp(r + d, 0, (int32_t)TESSERA_TRACKS);
        if (r == (int32_t)tr + 1) r -= d;               /* (at an end: back) */
        *a = (uint8_t)r;
        return 1;
    }
#endif
#if TESS_GROW
    case SR_GWAGE:                                      /* (a new AGE: from GEN again, the grown generations gone) */
        tessera.grow[tr].age = (uint8_t)clamp((int32_t)tessera.grow[tr].age + d, 0, GEN_GW_AGES - 1);
        tessera.grow[tr].grown = 0, tessera.grow[tr].thru = 0;
        return 1;
#endif
    default: return 0;
    }
}
#else
#define sr_x_v(b, k) 0
#define sr_x_turn(k, s) 0
#endif
static void sr_v(char *b, uint32_t k)
{
    const param_desc_t *d = pid_desc(sr.pid[k], sr.tr[k]);
    const char *u = "";
    uint32_t n;
    b[0] = 0;
    if (sr_x_v(b, k) || !d) return;
    param_format(d, pid_get(sr.pid[k], sr.tr[k]), b, &u);
#if CORE_TRACKS > 4                                     /* (a sheet row has room for a whole name: ATLAS BANK's HIP-HOP,
                                                         * DOWNTEMPO, not a knob card's five letters; the FM-1 Synth's
                                                         * flash keeps the five) */
    if (d->fmt == F_ENUM && str_len(b) == 5u) {
        int32_t v = clamp(pid_get(sr.pid[k], sr.tr[k]), d->min, d->max);
        const char *w = d->names[v];
        if (str_len(w) > 5u && str_prefix(w, b))          /* (the name cut, not one of its own: ROUTE, a TUNING) */
            str_cpy(b, w, 12);
    }
#endif
#if GEN_CS_PLANET
    if (sr.pid[k] == PID_TESS(TX_CS_PLANET) && tessera_constel(sr.tr[k])->planet &&
        !gen_cs_planet(tessera_constel(sr.tr[k]), ~0u))
        str_cpy(b, "NONE", 12);                         /* (on, but this sky has none: ROLL for another) */
#endif
    n = str_len(b);
    if (u[0] && n < 10u) {                              /* "40%", "2 st" */
        if (u[0] != '%') b[n++] = ' ';
        str_cpy(b + n, u, 6);
    }
}
static void sr_turn(uint32_t k, int32_t s)
{
    const param_desc_t *d = pid_desc(sr.pid[k], sr.tr[k]);
    int32_t v;
#if TESS_GENRE
    if (!s || sr_x_turn(k, s) || !d) return;
#else
    if (!d || !s) return;
#endif
    v = pid_get(sr.pid[k], sr.tr[k]) + (d->fmt == F_PCT ? s : s > 0 ? 1 : -1);
    if (d->max - d->min == 1) v = v > d->max ? d->min : v < d->min ? d->max : v;
    pid_set(sr.pid[k], sr.tr[k], v);
}
#define SR_ROW_(k) static void sr_v##k(char *b) { sr_v(b, k); } static void sr_t##k(int32_t s) { sr_turn(k, s); }
SR_ROW_(0) SR_ROW_(1) SR_ROW_(2) SR_ROW_(3) SR_ROW_(4) SR_ROW_(5) SR_ROW_(6) SR_ROW_(7)
SR_ROW_(8) SR_ROW_(9) SR_ROW_(10) SR_ROW_(11)
#undef SR_ROW_
static const sheet_row_t SHEET_SR[SR_N] = {{sr.lb[0], sr_v0, sr_t0, 0, 0}, {sr.lb[1], sr_v1, sr_t1, 0, 0},
    {sr.lb[2], sr_v2, sr_t2, 0, 0}, {sr.lb[3], sr_v3, sr_t3, 0, 0}, {sr.lb[4], sr_v4, sr_t4, 0, 0},
    {sr.lb[5], sr_v5, sr_t5, 0, 0}, {sr.lb[6], sr_v6, sr_t6, 0, 0}, {sr.lb[7], sr_v7, sr_t7, 0, 0},
    {sr.lb[8], sr_v8, sr_t8, 0, 0}, {sr.lb[9], sr_v9, sr_t9, 0, 0}, {sr.lb[10], sr_v10, sr_t10, 0, 0},
    {sr.lb[11], sr_v11, sr_t11, 0, 0}};
/* GEN on a generator track: the engine's layer setting past KNOB 4 (OCT- held is RANDOM and three of them; CHORD: STRUM,
 * DIR, OCT, so CHRD, VOIC and LEN / BREATH here). The rows; 0: no sheet */
static uint32_t gen_sheet_rows(void)
{
    uint32_t tr = song.sel, m = tr < TESSERA_TRACKS ? tessera.mode[tr] : TESS_ENG_OFF;
    sr.n = 0;
    if (m == TESS_ENG_QUAD) sr_add("Range", PID_TESS(TX_QD_RANGE), tr);
    else if (m == TESS_ENG_CONSTEL) {
        sr_add("Size", PID_TESS(TX_CS_SIZE), tr);
#if GEN_CS_PLANET
        sr_add("Planet", PID_TESS(TX_CS_PLANET), tr);
#endif
    }
    else if (m == TESS_ENG_GRIDS) {
        sr_add("Fourth part", PID_TESS(TX_GRD_TOMS), tr);
#if TESS_ATLAS_BANKS
        sr_add("Bank", PID_TESS(TX_GRD_BANK), tr);    /* (the map X and Y scan: ALL or a genre's) */
#endif
#if TESS_GENRE2
        sr_add("Hat rolls", SR_HROLL, tr);              /* (tessera.c tess_hat_roll) */
#endif
    }
#if TESS_GROW && TESS_GENRE
    else if (m == TESS_ENG_GROW) sr_add("Age", SR_GWAGE, tr);   /* (the plant grows as it plays) */
#endif
    else if (m == TESS_ENG_ANSWER) {                    /* (REPLY: SPACE and CHORD; BEND: TIME and BREAK in their */
        if (tessera_answer(tr)->mode == TESS_AN_BEND) { /* rows; MODE the third in both) */
            sr_add("Time", PID_TESS(TX_AN_TIME), tr);
            sr_add("Break", PID_TESS(TX_AN_BREAK), tr);
        } else {
            sr_add("Space", PID_TESS(TX_AN_SPACE), tr);
            sr_add("Chord", PID_TESS(TX_AN_CHORD), tr);
        }
        sr_add("Mode", PID_TESS(TX_AN_MODE), tr);
    }
    else if (m == TESS_ENG_CHORD) {
        sr_add("Chord", PID_TRACK(P_CHRD), tr);
        sr_add("Voicing", PID_TRACK(P_VOIC), tr);
        if (tessera_chord(tr)->prog == GEN_CH_USER) sr_add("Length", PID_TESS(TX_CH_ULEN), tr);
        else sr_add("Breath", PID_TESS(TX_CH_BREATH), tr);
#if TESS_CH_RHY
        sr_add("Start", PID_TESS(TX_CH_START), tr);
        sr_add("Rhythm", PID_TESS(TX_CH_RHY), tr);
#endif
        sr_add("Move when", PID_TESS(TX_CH_WHEN), tr);
        sr_add("Move by", PID_TESS(TX_CH_BY), tr);
#if TESS_CH_NOTES
        if (tessera.ch_by[tr] == TESS_CB_NOTES) {       /* (BY NOTES: each note's offset, and their unit) */
            sr_add("Note 1", PID_TESS(TX_CH_OFS1), tr);
            sr_add("Note 2", PID_TESS(TX_CH_OFS2), tr);
            sr_add("Note 3", PID_TESS(TX_CH_OFS3), tr);
            sr_add("Note 4", PID_TESS(TX_CH_OFS4), tr);
            sr_add("Notes in", PID_TESS(TX_CH_ODEG), tr);
        }
        if (tessera.ch_by[tr] == TESS_CB_STEPS) {       /* (BY STEPS: the length, the unit; the values: STEPS) */
            sr_add("Steps", PID_TESS(TX_CH_SLEN), tr);
            sr_add("Notes in", PID_TESS(TX_CH_ODEG), tr);
        }
#endif
    }
#if TESS_GEN_FIT
    if (m != TESS_ENG_OFF && m != TESS_ENG_GRIDS && m != TESS_ENG_CHORD) {   /* (any generator whose notes go through
                                                                              * tessera.c's tick: tess_fit_*) */
        if (drum_track(&trk[tr])) sr_add("Drum lane", PID_TESS(TX_GN_LANE), tr);
        if (m != TESS_ENG_QUAD) sr_add("Note range", PID_TESS(TX_GN_RANGE), tr);   /* (QUAD: its own Range, above) */
    }
#endif
#if TESS_BREATH
    if (m != TESS_ENG_OFF && m != TESS_ENG_GRIDS) {     /* (any generator but ATLAS: what it leaves to another track) */
        sr_add("Make room", SR_RROOM, tr);
        sr_add("Fill gaps", SR_RGAPS, tr);
        if (m != TESS_ENG_CHORD) sr_add("Keep out", SR_RAVOID, tr);
    }
#endif
    return sr.n;
}

/* the step's: NOTES' note at the cursor (KNOB 2 its length, velocity, chance), the drum grid's hit of the lane there */
static void st_cap(uint32_t c, char *b)                 /* NOTES' column c as its chip shows it (draw_columns) */
{
    lrow_t rw;
    char lb[12];
    uint16_t vc;
    rw.page = cur_page()->title;
    rw.slot = (uint8_t)c;
    list_cap(&rw, lb, b, &vc);
}
static step_t *st_at(void)                              /* the note's step (else the cursor's) */
{
    uint32_t s = grid_on() ? NSTEP : notes_manual_start(TSEL);
    return &TSEL->step[s < NSTEP ? s : ui.cursor];
}
static int st_free(void)                                /* (a step edit now: not while a song plays, not recording) */
{
    if (chain_busy()) { ui_message("STOP TO EDIT"); return 0; }
    if (live_rec_sel()) { ui_message("STOP RECORDING"); return 0; }
    return 1;
}
static void nt_len_v(char *b)                          /* "3 steps" */
{
    uint32_t n;
    st_cap(2u, b);
    n = str_len(b);
    if (n && n < 9u && ((b[0] >= '0' && b[0] <= '9') || b[0] == '<') && b[n - 1] >= '0' && b[n - 1] <= '9')
        str_cpy(b + n, str_eq(b, "1") ? " step" : " steps", 8);
}
static void nt_len(int32_t s) { edit_param(2u, s > 0 ? 1 : -1); }
static void nt_vel_v(char *b) { st_cap(3u, b); }
static void nt_vel(int32_t s) { edit_param(3u, s); }
static void nt_chance_v(char *b)
{
    fmt_int(b, (int32_t)step_chance(st_at()));
    str_cpy(b + str_len(b), " %", 3);
}
static void nt_chance(int32_t s)
{
    step_t *st = st_at();
    if (st_free())
        step_set_chance(st, (uint32_t)clamp((int32_t)step_chance(st) + s, 0, 100));
}
#if TESS_OXI
static void nt_cond_v(char *b)                          /* the step's condition: "Off", "1:4", "!FILL", "PRE" */
{
    static const char *const SC_NAME[SC_XCOUNT] = {"Off", "1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "3:4", "4:4", "1:8",
                                                   "8:8", "FILL", "!FILL", "FIRST", "!FIRST", "PRE", "!PRE"};
    str_cpy(b, SC_NAME[step_condx(st_at())], 8);
}
static void nt_cond(int32_t s)
{
    step_t *st = st_at();
    if (!st_free())
        return;
    fm1_irq_off();
    step_set_condx(st, (uint32_t)clamp((int32_t)step_condx(st) + (s > 0 ? 1 : -1), SC_OFF, SC_XCOUNT - 1));
    fm1_irq_on();
}
static void nt_rnd_v(char *b) { str_cpy(b, st_at()->sub & STEP_RND ? "On" : "Off", 8); }   /* RANDOM (core.h STEP_RND) */
static void nt_rnd(void)
{
    if (!st_free())
        return;
    fm1_irq_off();
    st_at()->sub ^= STEP_RND;
    fm1_irq_on();
}
#define SHEET_NOTE_RND {"Random note", nt_rnd_v, 0, nt_rnd, 0},
#else
static void nt_cond_v(char *b)                          /* the step's condition: "Off", "1:4", "!FILL" */
{
    static const char *const SC_NAME[SC_COUNT] = {"Off", "1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "3:4", "4:4", "1:8",
                                                  "8:8", "FILL", "!FILL", "FIRST", "!FIRST"};
    str_cpy(b, SC_NAME[step_cond(st_at())], 8);
}
static void nt_cond(int32_t s)
{
    step_t *st = st_at();
    if (!st_free())
        return;
    fm1_irq_off();
    step_set_cond(st, (uint32_t)clamp((int32_t)step_cond(st) + (s > 0 ? 1 : -1), SC_OFF, SC_COUNT - 1));
    fm1_irq_on();
}
#define SHEET_NOTE_RND
#endif
static void nt_ratch_v(char *b) { b[0] = 'x'; fmt_int(b + 1, (int32_t)step_ratch(st_at())); }   /* the step's RATCH */
static void nt_ratch(int32_t s)
{
    step_t *st = st_at();
    if (!st_free())
        return;
    fm1_irq_off();
    step_set_ratch(st, (uint32_t)clamp((int32_t)step_ratch(st) + (s > 0 ? 1 : -1), 1, 8));
    fm1_irq_on();
}
static void nt_nudge_v(char *b)                        /* the step's NUDGE: "+3/16" of a step, "0" on its line */
{
    int32_t v = step_nudge(st_at());
    if (!v) { str_cpy(b, "0", 4); return; }
    b[0] = v > 0 ? '+' : '-';
    fmt_int(b + 1, v > 0 ? v : -v);
    str_cpy(b + str_len(b), "/16", 4);
}
static void nt_nudge(int32_t s)
{
    step_t *st = st_at();
    if (!st_free())
        return;
    fm1_irq_off();
    step_set_nudge(st, clamp(step_nudge(st) + (s > 0 ? 1 : -1), -8, 7));
    fm1_irq_on();
}
static void nt_climb_v(char *b)                        /* the step's Accumulate: "+2" degrees a pass, "Off" */
{
    int32_t v = step_climb(st_at());
    if (!v) { str_cpy(b, "Off", 4); return; }
    b[0] = v > 0 ? '+' : '-';
    fmt_int(b + 1, v > 0 ? v : -v);
}
static void nt_climb(int32_t s)
{
    step_t *st = st_at();
    if (!st_free())
        return;
    fm1_irq_off();
    step_set_climb(st, step_climb(st) + (s > 0 ? 1 : -1));
    fm1_irq_on();
}
static void nt_slide_v(char *b) { str_cpy(b, st_at()->flags & SF_SLIDE ? "On" : "Off", 8); }
static void nt_slide(void)
{
    if (!st_free())
        return;
    fm1_irq_off();
    st_at()->flags ^= SF_SLIDE;
    fm1_irq_on();
}
static void nt_delete(void)
{
    if (st_free())
        step_delete_edit();
}
static void nt_copy(void) { if(st_free())note_copy_arm(); }
static const sheet_row_t SHEET_NOTE[] = {{"Length", nt_len_v, nt_len, 0, 0}, {"Velocity", nt_vel_v, nt_vel, 0, 0},
    {"Chance", nt_chance_v, nt_chance, 0, 0}, {"Condition", nt_cond_v, nt_cond, 0, 0},
    {"Ratchet", nt_ratch_v, nt_ratch, 0, 0}, {"Nudge", nt_nudge_v, nt_nudge, 0, 0},
    {"Accumulate", nt_climb_v, nt_climb, 0, 0}, {"Slide", nt_slide_v, 0, nt_slide, 0}, SHEET_NOTE_RND
    {"Move note",0,0,note_move_arm,0}, {"Copy note",0,0,nt_copy,0}, {"Delete note", 0, 0, nt_delete, SR_RED}};
static const sheet_row_t SHEET_REC_NOTE[] = {{"Length", nt_len_v, nt_len, 0, 0}, {"Velocity", nt_vel_v, nt_vel, 0, 0},
    {"Move note",0,0,note_move_arm,0}, {"Copy note",0,0,nt_copy,0}, {"Delete note", 0, 0, nt_delete, SR_RED}};
static int ht_acc_on(void) { return (step_accents(&seq_steps(TSEL)[ui.cursor]) >> ui.lane) & 1u; }
static void ht_acc_v(char *b) { str_cpy(b, ht_acc_on() ? "On" : "Off", 8); }
static void ht_acc(void) { edit_param(3u, ht_acc_on() ? -1 : 1); }
static void ht_clear(void) { edit_param(2u, -1); }
static const sheet_row_t SHEET_HIT[] = {{"Accent", ht_acc_v, 0, ht_acc, 0}, {"Chance", nt_chance_v, nt_chance, 0, 0},
    {"Condition", nt_cond_v, nt_cond, 0, 0}, {"Ratchet", nt_ratch_v, nt_ratch, 0, 0}, {"Nudge", nt_nudge_v, nt_nudge, 0, 0}, {"Clear hit", 0, 0, ht_clear, SR_RED}};

/* OCT+ on NOTES / the drum grid: on a note or a hit its sheet; an empty place NOTHING THERE (Enter opens, never
 * makes). 0: not such a page */
static int step_enter(void)
{
    char t[24], sub[12];
    uint32_t chosen, start;
    if (ui.home || ui.layer || ui.menu || cur_page()->graph != GR_ROLL)
        return 0;
    str_cpy(sub, "step ", sizeof sub);
    fmt_int(sub + 5, (int32_t)ui.cursor + 1);
    if (grid_on()) {
        if (!((step_lanes(&seq_steps(TSEL)[ui.cursor]) >> ui.lane) & 1u))
            goto none;                                  /* (Enter opens, never makes: KNOB 3 or a key sets a hit) */
        str_cpy(t, drum_lane_abbr(TSEL, ui.lane), sizeof t);   /* "SD \xB7 step 5" */
        str_cpy(t + str_len(t), " \xB7 ", 4);
        str_cpy(t + str_len(t), sub, sizeof t - str_len(t));
        sheet_open(t, "", SHEET_HIT, NELEM(SHEET_HIT));
        return 1;
    }
    chosen = notes_selected(TSEL);
    start = notes_manual_start(TSEL);
    if (chosen >= RECORD_MAX && !(start < NSTEP && TSEL->step[start].n)) {
none:                                                   /* (KNOB 2 or a key places a note; Theo 2026-11-10) */
        ui_message("NOTHING THERE");
        return 1;
    }
    str_cpy(t, "Note ", sizeof t);
    st_cap(1u, t + 5);
    if (chosen < RECORD_MAX)
        sheet_open(t, sub, SHEET_REC_NOTE, NELEM(SHEET_REC_NOTE));
    else
        sheet_open(t, sub, SHEET_NOTE, NELEM(SHEET_NOTE));
    return 1;
}

/* the page's sheet: 0 none, 1 the sound's, 2 the song's, 3 the pattern's, 4 PATTERNS', 5 MODS', 6 a generator's (GEN),
 * 7 MIDI OUT's, 8 ENTRIES', 9 PERF's (MOD DEPTH), 10 MIXER's (MUTES), 11 TIMING's (FLOURISH), 12 CHORDS', 13 STEPS',
 * 14 CHAIN's (a dub FORM) */
static uint32_t page_sheet(void)
{
    uint32_t fam;
    if (ui.menu || ui.confirm || ui.layer || pop.on || name_on() || new_on() || slot_kind() || ptc_on())
        return 0;
    if (ui.home)
        return 1;
    if (cur_page()->graph == GR_CORDS)
        return 5;                                       /* (MODS: OCT+ tapped is the mod's BI / UNI, held its sheet) */
#if TESS_CH_CARDS
    if (cur_page()->graph == GR_CHCARDS)
        return ch_page_on(GR_CHCARDS) ? 12u : 0u;      /* (CHORDS: the chord copied or taken out) */
#endif
#if TESS_CH_NOTES
    if (cur_page()->graph == GR_CHSTEPS)
        return ch_page_on(GR_CHSTEPS) ? 13u : 0u;      /* (STEPS: all back to 0) */
#endif
    if (cur_page()->graph == GR_MATRIX)
        return 0;                                       /* (MATRIX: OCT+ opens the mod in MODS, tapped or held) */
    if (cur_page()->graph == GR_SONG)
        return 2;
    if (cur_page()->graph == GR_MIDICH)
        return 7;                                       /* (each track's SOUND, DRUM MAP and SECTION PC) */
    if (cur_page()->graph == GR_ENTRIES)
        return 8;                                       /* (each track's ORDER) */
    if (cur_page()->graph == GR_PERF)
        return 9;                                       /* (the project's MOD DEPTH) */
    if (cur_page()->graph == GR_TRK)
        return 10;                                      /* (MIXER: MUTES, the device's) */
#if TESS_DUB
    if (cur_page()->graph == GR_CHAIN)
        return 14;                                      /* (CHAIN: a dub FORM, an 8-track build's) */
#endif
#if TESS_LFORM
    if (cur_page()->graph == GR_PIECE)
        return 15;                                      /* (PIECE: roll the form, an 8-track build's) */
#endif
#if TESS_FLOURISH
    if (cur_page()->graph == GR_TIMING && song.sel < TESSERA_TRACKS)
        return 11;                                      /* (TIMING: the track's FLOURISH, an 8-track build's) */
#endif
    if (cur_page()->graph == GR_PATGRID)
        return 4;
    if (cur_page()->graph == GR_ROLL || (cur_page()->graph == GR_STEPS && (cur_page()->fam != FAM_GEN || gen_pattern_page(cur_page()))))
        return 3;                                       /* (GEN: only STEP and ARP's pattern page; a generator's is PATTERN) */
    if (cur_page()->graph == GR_STEPS)
        return gen_sheet_rows() ? 6u : 0u;              /* (a generator's GEN: its layer's fourth setting, CHORD's three, ANSWER's three) */
#if TESS_BREATH && TESSERA_MIDI_ONLY
    if (cur_page()->graph == GR_BREATH)
        return 18;                                      /* (BREATH: MAKE BED, tpl.c) */
#endif
#if TESS_GENRE2 && defined(G_GROOVE)
    if (cur_page()->scope == SC_GLOBAL && cur_page()->id[3] == G_GROOVE)
        return 16;                                      /* (TEMPO: GROOVE's AMOUNT; ECHO CC and LOUD have no sheet in
                                                         * Cosmati: Tessera MIDI's ECHO page had it) */
#endif
    fam = cur_page()->fam;
    return fam == FAM_EDIT || fam == FAM_ENV || fam == FAM_LFO || fam == FAM_FX ? 1u : 0u;
}
static void page_sheet_open(void)
{
    char nm[20];
    switch (page_sheet()) {
    case 1:
#if TESSERA_MIDI_ONLY
        str_cpy(nm, "Track 1", sizeof nm);
        nm[6] = (char)('1' + song.sel % NTRK);
        sheet_open(nm, "settings", SHEET_TM_TRACK, NELEM(SHEET_TM_TRACK));
#else
        sound_name(TSEL, nm);
#if TESS_KIT_FROM
        if (drum_track(TSEL)) {                         /* (a DRUM track's: KIT FROM before the map) */
            sheet_open(nm[0] ? nm : "Sound", ENGINES[eng_idx(TSEL->eng_req)]->name, SHEET_SOUND_KF,
                       NELEM(SHEET_SOUND_KF) - !sec_on());
            break;
        }
#endif
        sheet_open(nm[0] ? nm : "Sound", ENGINES[eng_idx(TSEL->eng_req)]->name, SHEET_SOUND,
                   NELEM(SHEET_SOUND) - !sec_on());     /* (Page map: on an EDIT page of an engine in sections) */
#endif
        break;
    case 2:
        fmt_int(nm, chain_config.count);
        str_cpy(nm + str_len(nm), chain_config.count == 1u ? " section" : " sections", 10);
        sheet_open("Song", nm, SHEET_SONG, NELEM(SHEET_SONG));
        break;
    case 3:
        str_cpy(nm, "T1", sizeof nm);
        nm[1] = (char)('1' + song.sel % NTRK);
        if (seqt_melodic(TSEL))
            sheet_open("Pattern", nm, SHEET_PATTERN, NELEM(SHEET_PATTERN));
        else
            sheet_open("Pattern", nm, SHEET_PATTERN_KIT, NELEM(SHEET_PATTERN_KIT));
        break;
    case 4: {                                           /* "Pattern 3", "T2" */
        char t[12] = "Pattern 1";
        t[8] = (char)('1' + TSEL->pattern % NPAT);
        str_cpy(nm, "T1", sizeof nm);
        nm[1] = (char)('1' + song.sel % NTRK);
        sheet_open(t, nm, SHEET_PATTERNS, NELEM(SHEET_PATTERNS));
        break;
    }
    case 5:
        fmt_int(nm + 1, (int32_t)cord_ui_sel + 1);     /* (the picked mod, which Clear mod clears: M3) */
        nm[0] = 'M';
        sheet_open("Mods", nm, SHEET_MODS, NELEM(SHEET_MODS));
        break;
    case 6:
        str_cpy(nm, "T1", sizeof nm);
        nm[1] = (char)('1' + song.sel % NTRK);
        sheet_open("Generator", nm, SHEET_SR, gen_sheet_rows());
        break;
    case 7:
        sr.n = 0;
#if TESSERA_MIDI_ONLY                                   /* (Tessera MIDI: no sound to turn off; each track's PORT,
                                                         * FX > ROUTE's, beside its channel) */
        sr_tracks("Port T1", TX_RT_PORT);
#else
        sr_tracks("Sound T1", TX_SOUND);
#endif
        sr_tracks("Drum map T1", TX_MIDI_DMAP);
        sr_tracks("Section PC T1", TX_SECTION_PC);
        sheet_open("MIDI out", TESSERA_MIDI_ONLY ? "port, map, PC" : "sound, map, PC", SHEET_SR, sr.n);
        break;
    case 8:
        sr.n = 0;
#if TESSERA_MIDI_ONLY
        sr_add("Fade CC", PID_TESS(TX_ET_FCC), 0);     /* (how a FADE reaches the gear: cord.c cord_mix_tick) */
#endif
#if TESSERA_TRACKS > 4
        sr_add("Throw", PID_TESS(TX_ET_THROW), 0);     /* (a cut exit's last step to the echo: entries.c) */
#endif
        sr_tracks("Order T1", TX_ET_ORDER);
#if TESS_ET_REL
        for (uint32_t k = UI_BASE; k < UI_BASE + UI_NT; k++) {   /* (each track's RELATE, the bank's: SWAP or WITH
                                                         * another) */
            sr_add("Relate T1", SR_EREL, k);
            sr.lb[sr.n - 1u][8] = (char)('1' + k);
        }
#endif
        sheet_open("Entries", TESSERA_MIDI_ONLY ? "fade, throw, relate" : TESSERA_TRACKS > 4 ? "throw, relate" : "order",
                   SHEET_SR, sr.n);
        break;
    case 9:
        sr.n = 0;
        sr_add("Mod depth", PID_TESS(TX_MOD_DEPTH), 0);
        sheet_open("Perf", "the project's", SHEET_SR, sr.n);
        break;
    case 10:
        sheet_open("Mixer", "mutes", SHEET_MIXER, NELEM(SHEET_MIXER));
        break;
#if TESS_CH_CARDS
    case 12:
        str_cpy(nm, "Chord 1", sizeof nm);
        nm[6] = (char)('1' + ch_card_chord());
        sheet_open("Chords", nm, SHEET_CHCARDS, NELEM(SHEET_CHCARDS));
        break;
#endif
#if TESS_CH_NOTES
    case 13:
        sheet_open("Steps", "transposes", SHEET_CHSTEPS, NELEM(SHEET_CHSTEPS));
        break;
#endif
#if TESS_DUB
    case 14:
#if TESS_GENRE
        sheet_open("Chain", "forms, build", SHEET_CHAIN, NELEM(SHEET_CHAIN));
#else
        sheet_open("Chain", "dub form", SHEET_CHAIN, NELEM(SHEET_CHAIN));
#endif
        break;
#endif
#if TESS_LFORM
    case 15:
        sheet_open("Piece", "the form", SHEET_PIECE, NELEM(SHEET_PIECE));
        break;
#endif
#if TESS_FLOURISH
    case 11:                                            /* (WHERE, WHAT, HEAT: seq_sub.c fl_step) */
        sr.n = 0;
        sr_add("Where", PID_TESS(TX_FL_WHERE), song.sel);
        sr_add("What", PID_TESS(TX_FL_WHAT), song.sel);
        sr_add("Heat", PID_TESS(TX_FL_HEAT), song.sel);
        str_cpy(nm, "T1", sizeof nm);
        nm[1] = (char)('1' + song.sel % NTRK);
        sheet_open("Flourish", nm, SHEET_SR, sr.n);
        break;
#endif
#if TESS_GENRE2
    case 16:
        sr.n = 0;
        sr_add("Groove amount", SR_GAMT, 0);
        sheet_open("Tempo", "groove", SHEET_SR, sr.n);
        break;
#endif
#if TESS_BREATH && TESSERA_MIDI_ONLY
    case 18:                                            /* (BREATH: MAKE BED; Bed and Style read back from the mods) */
        bed_read();
        sr.n = 0;
        sr_add("Bed", SR_BED, 0);
        sr_add("Amount", SR_BAMT, 0);
        sr_add("Style", SR_BSTY, 0);
        sr_add("Refresh T1", SR_REFR, song.sel % TESSERA_TRACKS);   /* (the selected track's held notes, struck again) */
        sr.lb[sr.n - 1u][9] = (char)('1' + song.sel % TESSERA_TRACKS);
        sheet_open("Breath", "make bed", SHEET_SR, sr.n);
        break;
#endif
    default:
        break;
    }
}

/* a clearing row with nothing there to clear (or a song playing): says so instead of asking; 0 = ask */
static int cf_refused(uint32_t cf)
{
    int edit = cf == CF_DEL_ROW || cf == CF_CLEAR_SONG || cf == CF_CLEAR_SEQ || cf == CF_CLEAR_MOTION || cf == CF_DEL_PAT;
    if (edit && chain_busy())
        ui_message("STOP TO EDIT");
    else if ((cf == CF_DEL_ROW && ui.song_row >= chain_config.count) ||
             (cf == CF_DEL_PAT && pattern_empty(song.sel % NTRK, TSEL->pattern)))
        ui_message("NOTHING THERE");
    else if ((cf == CF_CLEAR_SONG && !chain_config.count) || (cf == CF_CLEAR_SEQ && seq_is_empty(TSEL)) ||
             (cf == CF_CLEAR_MOTION && !motion_count(TSEL)))
        ui_message("ALREADY EMPTY");
    else
        return 0;
    return 1;
}

/* KNOB 1 the row, KNOB 2 its value; OCT+ does it (its question first), OCT- closes (oct: bit 0 OCT-, bit 1 OCT+) */
static void sheet_input(int32_t k1, int32_t k2, uint32_t oct)
{
    const sheet_row_t *r;
    if (k1)
        pop.sel = (uint8_t)clamp((int32_t)pop.sel + (k1 > 0 ? 1 : -1), 0, (int32_t)pop.n - 1);
    r = &pop.rows[pop.sel % pop.n];
    if (k2 && r->turn)
        r->turn(k2);
    if (oct & 1u) {
        pop_close();
    } else if (oct & 2u) {
        pop_close();
        if (r->act)
            r->act();
        else if (r->cf && !cf_refused(r->cf))
            confirm_open(r->cf, r->cf == CF_DEL_ROW ? ui.song_row : song.sel);
        else if (r->turn)
            r->turn(1);
    }
}

/* ---------------------------------------------------- the pickers --- */
/* knob c turned on a page: its picker when its value is a name from a long list; another knob: the picker goes.
 * Not on a screen of its own: SCALES is the scales' list itself (Kerem: the picker covered it) */
static int own_screen(void);                            /* ui_draw.c */
#if MELODEE_LOOK                                        /* the Mono look's lists (ui_mono.c) */
static void mo_sheet(void);
static void mo_pick(int32_t col, int32_t count, int32_t cur, int32_t first, int32_t rows);
static void mo_vlist(const char *title, const char *const *names, int32_t count, int32_t sel, int32_t now,
                     int32_t first, int32_t rows);
#endif
/* a list of numbers (a MIDI channel, an algorithm, an envelope step; one name such as OFF among them): its value steps
 * on the card as MIDI's and ROUT's do, no picker (Kerem, 2026-10-11) */
static int pick_numbers(const param_desc_t *d)
{
    uint32_t named = 0;
    int32_t v;
    for (v = d->min; v <= d->max; v++) {
        const char *s = d->names[v];
        while (*s >= '0' && *s <= '9')
            s++;
        named += *s || s == d->names[v];
    }
    return named <= 1u;
}
static void pick_touch(uint32_t c)
{
    int16_t *vp;
    const param_desc_t *d;
    if (pop.on == POP_PICK && pop.col != c)
        pop_close();
    if (ui.home || pop.on == POP_SHEET || own_screen())
        return;
    if (cur_page()->graph == GR_CORDS) {                /* CORDS: its source and destination lists (ui_cords.c) */
        int32_t n, i;
        if (!cu_pick(c, &n, &i))
            return;
        d = 0;
    } else {
    d = page_desc(cur_page(), c, &vp);
    if (!d || !vp || d->fmt != F_ENUM || !d->names || d->max - d->min < 4 || pick_numbers(d) || enum_order(d) ||
        d->names == N_AMODE || d->names == N_CHRD || d->names == N_VOIC || d->names == N_FX || d->names == N_LWAVE ||
        d->names == N_FMLFW)
        return;                                         /* (DIV, ARP RATE, TEMPO's QNT, LFO SYNC: their value under the knob, slow to
                                                         * fast; beta7: the list read as a drop-down. ARP MODE, CHORD's
                                                         * CHRD and VOIC, FX: short names, under the knob too; Theo,
                                                         * 2026-11-12; the LFOs' WAVE, its shape drawn: 2026-11-24) */
    }
    if (pop.on != POP_PICK)
        ui.force = 1;                                   /* (the page dimmed under it) */
    pop.on = POP_PICK;
    pop.col = (uint8_t)c;
    pop.t = fm1_ms;
}
static void pick_poll(void)                             /* ST_KNOB_MS after the last turn: gone */
{
    if (pop.on == POP_PICK && !UZ_PICK_PIN && fm1_ms - pop.t > ST_KNOB_MS)
        pop_close();
}

/* ------------------------------------------------ a value's list --- */
/* OCT+ on a list page's row whose value is a name from a list: the whole list (KNOB 2, OCT+ takes it, OCT- closes) */
/* Compact enum lists omit retired empty entries without changing stored IDs. */
static int32_t enum_rows(const param_desc_t *d)
{
    int32_t count=0;for(int32_t v=d->min;v<=d->max;v++)count+=d->names[v-d->min][0]!=0;return count;
}
static int32_t enum_rank(const param_desc_t *d,int32_t value)
{
    if(enum_order(d))return enum_order_pos(d,value);   /* (N_DIV: slow to fast) */
    int32_t rank=0;for(int32_t v=d->min;v<value;v++)rank+=d->names[v-d->min][0]!=0;return rank;
}
static int32_t enum_value(const param_desc_t *d,int32_t rank)
{
    if(enum_order(d))return enum_order(d)[clamp(rank,0,d->max-d->min)];
    for(int32_t v=d->min;v<=d->max;v++)if(d->names[v-d->min][0] && !rank--)return v;return d->min;
}
static struct { uint8_t page, slot; int16_t sel; } vl;
static const param_desc_t *vlist_desc(int16_t **vp) { return page_desc(&PAGES[vl.page], vl.slot, vp); }
static void vlist_open(uint8_t page, uint8_t slot)
{
    int16_t *vp;
    const param_desc_t *d;
    vl.page = page;
    vl.slot = slot;
    d = vlist_desc(&vp);
    if (!d || !vp)
        return;
    vl.sel = *vp;
    pop.on = POP_LIST;
    ui.force = 1;
}
static void vlist_input(int32_t k1, uint32_t oct)   /* KNOB 1 the row, as the lists */
{
    int16_t *vp;
    const param_desc_t *d = vlist_desc(&vp);
    if (!d || !vp) {
        pop_close();
        return;
    }
    if (k1)
        vl.sel = (int16_t)enum_turn(d, vl.sel, k1 > 0 ? 1 : -1);
    if (oct & 1u) {
        pop_close();
    } else if (oct & 2u) {                              /* (its page edits it, as if it were shown) */
        uint8_t pg = ui.page;
        int32_t steps = vl.sel - *vp;
        ui.page = vl.page;
        if (steps)
            edit_param(vl.slot, steps);
        ui.page = pg;
        pop_close();
    }
}
static void vlist_draw(void)
{
    int16_t *vp;
    const param_desc_t *d = vlist_desc(&vp);
    int32_t i, n, first, h, y0, top;
    uint32_t sig;
    char b[20];
    if (!d || !vp || !d->names) {
        pop_close();
        return;
    }
    n = enum_rows(d) < 7 ? enum_rows(d) : 7;
    sig = (uint32_t)(vl.sel + 1) * 7919u + vl.page * 131u + ux.gen * 977u + ux.pal * 31u;
    if (!ui.force && sig == pop.sig)
        return;
    pop.sig = sig;
    first = clamp(enum_rank(d,vl.sel) - 3, 0, enum_rows(d) - n);
#if MELODEE_LOOK
    {
        char nm[7][20], t[20];
        const char *np[7];
        for (i = 0; i < n; i++) {
            menu_words(nm[i], d->names[enum_value(d, first + i) - d->min], sizeof nm[i]);
            np[i] = nm[i];
        }
        menu_words(t, d->label, sizeof t);
        mo_vlist(t, np, enum_rows(d), enum_rank(d, vl.sel), enum_rank(d, *vp), first, n);
        return;
    }
#endif
    h = 30 + n * 20 + 6;
    y0 = 236 - h;
    for (top = 0; top < h; ) {                          /* in slices between rows (a canvas holds 124 rows) */
        int32_t sh = h - top <= 124 ? h - top : 28 + (top + 124 - 28) / 20 * 20 - top;
        cv_begin(POP_W, (uint32_t)sh, T_BG);
        cv_oy = -top;
        cv_rrect(0, 0, POP_W, h, 10, T_LINE, T_BG);
        cv_rrect(1, 1, POP_W - 2, h - 2, 9, T_SURF, T_LINE);
        menu_words(b, d->label, sizeof b);
        if (top == 0)
            cv_text_on(10, 8, &AF_S, b, T_TEXT, T_SURF);
        for (i = 0; i < n; i++) {
            int32_t v = enum_value(d,first + i), y = 28 + i * 20, on = v == vl.sel, cur = v == *vp;
            uint16_t bg = on ? T_LIFT : T_SURF;
            if (y + 20 <= top || y >= top + sh)
                continue;
            if (on) {
                cv_rect(1, y, POP_W - 2, 18, T_LIFT);
                cv_rect(1, y, 3, 18, T_THEME);
            }
            menu_words(b, d->names[v - d->min], sizeof b);
            cv_free_text(10, y + 2, &AF_S, b, on ? T_TEXT : T_SEC, bg, POP_W - 40);
            if (cur)                                    /* (the value now: a dot) */
                cv_disc(POP_W - 14, y + 9, 6, T_THEME, 0);
        }
        cv_oy = 0;
        cv_blit(POP_X, (uint32_t)(y0 + top));
        top += sh;
    }
}

/* ------------------------------------------------------- drawing --- */
static void sheet_draw(void)
{
    uint32_t i, sig = str_hash(pop.sel * 7u + pop.n * 131u + ux.gen * 977u + ux.pal * 31u, pop.title);
    uint32_t vis = pop.n < POP_ROWS ? pop.n : POP_ROWS;
    int32_t h = 34 + (int32_t)vis * POP_ROW, y0 = 236 - h, top;
    char v[20];
    if (pop.sel < pop.first)                            /* (the row picked stays on the screen) */
        pop.first = pop.sel;
    else if (pop.sel >= pop.first + vis)
        pop.first = (uint8_t)(pop.sel - vis + 1u);
    if (pop.first + vis > pop.n)
        pop.first = (uint8_t)(pop.n - vis);
    sig = str_hash(sig + pop.first * 7919u, pop.sub);
    for (i = 0; i < pop.n; i++)
        if (pop.rows[i].value) {
            pop.rows[i].value(v);
            sig = str_hash(sig, v);
        }
    if (!ui.force && sig == pop.sig)
        return;
    pop.sig = sig;
#if MELODEE_LOOK
    mo_sheet();
    return;
#endif
    for (top = 0; top < h; ) {                          /* in slices between rows (a canvas holds 124 rows) */
        int32_t sh = h - top <= 124 ? h - top : 28 + (top + 124 - 28) / POP_ROW * POP_ROW - top;
        cv_begin(POP_W, (uint32_t)sh, T_BG);
        cv_oy = -top;
        cv_rrect(0, 0, POP_W, h, 10, T_LINE, T_BG);
        cv_rrect(1, 1, POP_W - 2, h - 2, 9, T_SURF, T_LINE);
        cv_text_on(10, 8, &AF_S, pop.title, T_TEXT, T_SURF);
        if (pop.sub[0])
            cv_text_r(POP_W - 10, 9, &AF_X, pop.sub, T_MID, T_SURF);
        if (pop.first)                                  /* (rows above: a mark over the first, below: under the last) */
            for (i = 0; i < 3u; i++) cv_rect(POP_W / 2 - (int32_t)i, 23 + (int32_t)i, 1 + 2 * (int32_t)i, 1, T_MID);
        if (pop.first + vis < pop.n)
            for (i = 0; i < 3u; i++) cv_rect(POP_W / 2 - (int32_t)i, h - 3 - (int32_t)i, 1 + 2 * (int32_t)i, 1, T_MID);
        for (i = pop.first; i < pop.first + vis; i++) {
            const sheet_row_t *r = &pop.rows[i];
            int32_t y = 28 + (int32_t)(i - pop.first) * POP_ROW;
            int on = i == pop.sel;
            uint16_t bg = on ? T_LIFT : T_SURF;
            if (y + POP_ROW <= top || y >= top + sh)
                continue;
            if (on) {
                cv_rect(1, y, POP_W - 2, 20, T_LIFT);
                cv_rect(1, y, 3, 20, T_THEME);
            }
            cv_text_on(10, y + 3, &AF_S, r->label, r->cf ? T_REC : on ? T_TEXT : T_SEC, bg);
            if (r->value) {
                r->value(v);
                cv_text_r(POP_W - 10, y + 3, &AF_S, v, on ? T_THEME : T_MID, bg);
            }
        }
        cv_oy = 0;
        cv_blit(POP_X, (uint32_t)(y0 + top));
        top += sh;
    }
}
/* the picker's list: its length, the value's entry, entry i's name and track (-1: none). An enum's names; MODS
 * (the cords): its own (ui_cords.c) */
static int pick_list(int32_t *count, int32_t *cur)
{
    int16_t *vp;
    const param_desc_t *d;
    if (cur_page()->graph == GR_CORDS)
        return cu_pick(pop.col, count, cur);
    d = page_desc(cur_page(), pop.col, &vp);
    if (!d || !vp || !d->names)
        return 0;
    *count = enum_rows(d);
    *cur = enum_rank(d, *vp);
    return 1;
}
static const char *pick_name(int32_t i, int32_t *tr)
{
    int16_t *vp;
    const param_desc_t *d;
    int32_t v;
    *tr = -1;
    if (cur_page()->graph == GR_CORDS)
        return cu_pick_name(pop.col, i, tr);
    d = page_desc(cur_page(), pop.col, &vp);
    v = enum_value(d, i);
    return d->names[v - d->min];
}
static void pick_draw(void)
{
    int32_t x, i, count, cur;
    uint32_t sig;
    if (!pick_list(&count, &cur)) {
        pop_close();
        return;
    }
    sig = (uint32_t)(cur + 1) * 7919u + pop.col * 131u + ux.gen * 977u + ux.pal * 31u + cord_ui_sel * 37u;
#if TESSERA_MIDI_ONLY
    if (cur_page()->graph == GR_CORDS) sig += cu_pick_sig() * 65537u;   /* (a CC mod's number turning: OCT- + KNOB 3) */
#endif
    if (!ui.force && sig == pop.sig)
        return;
    pop.sig = sig;
    {
    int32_t most = (pick_bottom() - 40 - 16) / 20;     /* (8 over MODS' chips, 6 over a page's strips) */
    int32_t rows = count < most ? count : most, h = 16 + rows * 20;
    int32_t first = clamp(cur - (rows - 1) / 2, 0, count - rows);   /* the names around it, the list's ends kept */
    x = 4 + 60 * (int32_t)(pop.col < 3u ? pop.col : 2u);   /* its column and the next (the last: the two last), whole:
                                                         * a neighbour's value is under it entirely or not at all */
#if MELODEE_LOOK
    mo_pick((int32_t)pop.col, count, cur, first, rows);
    return;
#endif
    cv_begin(POP_PICK_W, (uint32_t)h, T_BG);
    cv_rrect(0, 0, POP_PICK_W, h, 10, T_LINE, T_BG);
    cv_rrect(1, 1, POP_PICK_W - 2, h - 2, 9, T_SURF, T_LINE);
    for (i = 0; i < rows; i++) {
        int32_t n = first + i, y = 8 + i * 20, far = n - cur > 1 || cur - n > 1, tr, tx = 12;
        uint16_t bg = n == cur ? T_LIFT : T_SURF;
        const char *name = pick_name(n, &tr);
        char b[16];
        if (tr >= 0 || cur_page()->graph == GR_CORDS)
            str_cpy(b, name, sizeof b);                 /* (a cord's: as its chips name it, "LFO RTE") */
        else
            list_words(b, name, sizeof b);
        if (n == cur) {
            cv_rrect(4, y - 1, POP_PICK_W - 8, 20, 5, T_THEME, T_SURF);
            cv_rrect(5, y, POP_PICK_W - 10, 18, 4, T_LIFT, T_THEME);
        }
        if (tr >= 0) {                                  /* a cord's: the track's number on its colour (as the rows') */
            char num[2] = {(char)('1' + (tr & (NTRK - 1))), 0};
            cv_rrect(10, y + 3, 12, 12, 3, T_TRK((uint32_t)tr), bg);
            cv_text_on(13, y + 4, &AF_X, num, T_BG, T_TRK((uint32_t)tr));
            tx = 27;
        }
        cv_free_text(tx, y + 2, &AF_S, b, n == cur ? T_TEXT : far ? T_MID : T_SEC, bg, POP_PICK_W - 8 - tx);
    }
    cv_blit((uint32_t)x, 40);
    }
}
static void pop_draw(void)
{
    if (pop.on == POP_SHEET)
        sheet_draw();
    else if (pop.on == POP_PICK)
        pick_draw();
    else if (pop.on == POP_LIST)
        vlist_draw();
}
