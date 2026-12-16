/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Melodee UI input: LEDs, knobs and buttons, SEQ step entry, panel setup. */
#include "ui_name.c"                                    /* NAME: naming user presets and projects */
#include "ui_new.c"                                     /* NEW SONG: key, tempo, roles */
static uint8_t oct_eat, oct_deferred;                   /* (below, with OCT's taps; QUAD's OCT- layer uses them first) */
/* ----------------------------------------------------------- LEDs --- */
/* The LED picture is built off-line and copied one byte per column: clearing
 * and relighting would let the 10 kHz scan catch the dark gap and flicker. */
static uint8_t led_pos[41];                        /* (col << 3) | row bit, 0xFF = none */

static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}

static void led_put(uint8_t *nl, uint32_t id, int on)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF && on)
        nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
}
static int led_get(const uint8_t *nl, uint32_t id)
{
    uint8_t q = led_pos[id];
    return q != 0xFF && ((nl[q >> 3] >> (q & 7u)) & 1u);
}

static const uint8_t FAM_BTN[FAM_COUNT] = {B_HOME, B_ENV, B_LFO, B_SCL, B_EDIT, B_GLO, B_SAVE,
                                           B_ARP, B_SEQ, B_GLO, B_FX};   /* GLO: mixer + global settings; REC is transport */

static uint32_t cur_fam(void)                       /* (an engine's own envelope / LFO page: ENV / LFO, ui.c native_page;
                                                     * EDIT when EDIT reached it) */
{
    return ui.home ? FAM_HOME : ui.via == FAM_EDIT ? FAM_EDIT : native_page(ui.page, FAM_ENV) ? FAM_ENV :
           native_page(ui.page, FAM_LFO) ? FAM_LFO : cur_page()->fam;
}

static int layer_set_open(void);                       /* (ui_layer.c) */
/* OCT- / OCT+ shift the octave on Stage (HOME) only; everywhere else, and over Stage's menu, dialogs and popups,
 * they are Esc / Enter (docs/design/README.md, Navigation) */
/* NOTES with REC on (a melodic track): OCT- / OCT+ shift the keys' octave as on Stage (both: back to 0; OCT+ held
 * still the pattern's sheet), not back / enter: the keys play there (Theo 2026-10-31) */
static int grid_on(void);
static int notes_oct(void)
{
    return !ui.home && cur_page()->graph == GR_ROLL && ((song.rec >> song.sel) & 1u) && !grid_on() &&
           !ui.menu && !ui.confirm && !name_on() && !new_on() && !layer_set_open() && !pop.on && !smap.on;
}
static int oct_nav(void)
{
    return !notes_oct() &&
           (!ui.home || ui.menu || ui.confirm || name_on() || new_on() || layer_set_open() || pop.on || smap.on);
}
static void notes_oct_say(void)                         /* (NOTES: no octave LEDs to read it from there) */
{
    char b[4] = {song.octave < 0 ? '-' : '+', (char)('0' + (song.octave < 0 ? -song.octave : song.octave)), 0, 0};
    if (notes_oct())
        ui_say("KEYS OCT ", song.octave ? b : "0");
}
static int oct_enter_ok(void)                           /* OCT+ tapped would do something here (not the sheet: held) */
{
    uint32_t g = ui.home ? GR_NONE : cur_page()->graph;
    return list_on() || slot_kind() || motion_page() || g == GR_SCALE_PICKER || (!TESSERA_MIDI_ONLY && g == GR_BROWSE) || g == GR_ROLL ||
           g == GR_CORDS || g == GR_MATRIX || pop.on || smap.on || ptc_on() || map_keys_on();
}

/* the OCT LEDs, bit 0 OCT-, bit 1 OCT+. In the dialogs, the menu and on action pages OCT- (back) is
 * lit and OCT+ blinks while it would do something; off Stage OCT- lit, OCT+ lit where it enters; on Stage
 * they show the octave shift */
/* a page whose OCT+ held opens nothing and whose OCT+ tapped does nothing either (the key grammar's rule 1: "NO SHEET";
 * a list, a slot, MOTION, SCALES, the browser, Copy to and SONG keep their Enter on a slow press) */
static int oct_no_sheet(void)
{
    return !ui.home && !ui.menu && !ui.confirm && !ui.layer && !name_on() && !new_on() && !oct_enter_ok() &&
           !act_cols();
}
static int oct_dn_page(void)                            /* the page shown has an OCT- layer for the track shown */
{
    uint32_t g = cur_page()->graph;
    if (g == GR_TWEAK || (g == GR_STEPS && cur_page()->fam == FAM_GEN))
        return pr_gen_track(song.sel);                  /* RANDOM (page_random.c; CHORD: STRUM too) */
    if (g == GR_FORM)
        return song.sel < TESSERA_TRACKS && tessera.mode[song.sel] != TESS_ENG_OFF;   /* DEVELOP, CHAIN, SKIP, ROLE */
    if (g == GR_PIECE)
        return tessera.pl_shape == PL_USER;             /* USER's points */
#if TESSERA_TRACKS > 4
    if (g == GR_MOVES)
        return song.sel < TESSERA_TRACKS && entries_parts_n(song.sel);   /* MOVES: a drum track's parts */
#endif
#if TESS_MAP
    if (g == GR_MAP)
        return tessera.pl_length && tessera.pl_shape == PL_USER;   /* MAP: the energy */
#endif
    return g == GR_EVOLVE || g == GR_MIDICH || g == GR_ENTRIES || PAGES[ui.page].graph == GR_ARP ||   /* ROLL ALL,
                                                         * TRANSPOSE, ROLE, ARP's SWING PROB HOLD ORDER, */
           g == GR_TIMING || g == GR_ENERGY || g == GR_CHAIN || g == GR_TRK || g == GR_CORDS ||   /* SPLIT, DEPTH, REPEAT, PAN, CC, */
           (PAGES[ui.page].scope == SC_GLOBAL && g == GR_NONE && PAGES[ui.page].id[0] == G_MIDI);   /* MIDI IN's PPQN */
}
/* GEN or TWEAK, OCT- held (the key grammar, M3): KNOB 2-4 (slot 1-3; KNOB 1 is RANDOM). TWEAK: FOLLOW's HOW,
 * RHYTHM, HOLD; CHORD: STRUM (1 ms detents low, 10 ms high: tessera_strum_knob), its DIR (seq_strum.c), OCT; the other engines with a layer: its settings
 * 1-3 (a fourth: the GEN sheet, ui_popup.c) */
static void gen_dn_knob(uint32_t slot, int32_t steps)
{
    if (cur_page()->graph == GR_TWEAK) {
        if (tw_layer_on()) tessera_tw_layer_knob(slot, steps);
    } else if (ch_st_layer_on()) {
        if (slot == 3u) tessera_chord_oct_knob(steps);
        else if (slot == 1u) tessera_strum_knob(steps);
        else tessera_param_set(song.sel, TX_CH_SDIR, tessera_param_get(song.sel, TX_CH_SDIR) + (steps > 0 ? 1 : -1));
    } else if (quad_cols_on())
        tessera_quad_cols_knob(slot - 1u, steps);
    else if (cs_layer_on())
        tessera_constel_layer_knob(slot - 1u, steps);
    else if (gr_layer_on())
        tessera_grids_layer_knob(slot - 1u, steps);
    else if (an_layer_on())
        tessera_answer_layer_knob(slot - 1u, steps);
    else if (sd_layer_on())
        tessera_sd_layer_knob(slot - 1u, steps);
}
/* MODS' scope (ui_cords.c cu_scope_draw): OCT- held or the scope pinned, nothing over the page */
static int cu_scope_bare(void)
{
    return !ui.menu && !ui.confirm && !pop.on && !ui.layer && !help.on;
}
static int cu_scope_held(void)
{
    return (((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) | cu_pin) && cu_scope_bare();
}
static uint32_t oct_leds(void)
{
    uint32_t blink = ((fm1_ms / 250u) & 1u) == 0u;
    if ((name_on() || new_on()) && !ui.confirm && !ui.menu)   /* NAME, NEW SONG: OCT- cancels, OCT+ (blinking) goes on */
        return 1u | (blink ? 2u : 0u);
    if (layer_set_open())                               /* a SET layer: OCT- puts back (UNDO), OCT+ nothing */
        return 1u;
#if TESS_HAS_POINTER
    if (ui.menu && !ui.confirm)                         /* (a mouse's front end: the rows are clicked; OK lit, no
                                                         * press-me blink) */
        return 1u | (ui.menu == 1u ? 2u : 0u);
#endif
    if (ui.confirm || ui.menu || act_cols())
        return 1u | (blink && (ui.confirm || (ui.menu ? ui.menu == 1u : act_ready())) ? 2u : 0u);
    if (oct_nav())                                      /* a page: OCT- lit where it has a layer (the key grammar's
                                                         * rule 6; Back works on every page); a sheet, the map: lit */
        return (pop.on || smap.on || ui.home || oct_dn_page() ? 1u : 0u) | (oct_enter_ok() ? 2u : 0u);
    return (song.octave < 0 ? 1u : 0u) | (song.octave > 0 ? 2u : 0u);
}

/* the key LEDs on the grid, bit k = key k: the white keys show where the selected lane hits on the page
 * shown (its accents while ACC is held), the step playing inverted (a light walks over them); the black keys
 * the lane selected, ACC while held, the page keys while there is more than one page */
static uint32_t grid_leds(void)
{
    const track_t *t = TSEL;
    uint32_t k, m = 0, len = (uint32_t)t->p[P_SLEN], b = 1u << ui.lane, acc = (uint32_t)black_held(GK_ACC);
    uint32_t ph = song.playing && t->seq_idx < len && t->seq_idx / 16u == ui.bank ? t->seq_idx % 16u : 0xFFu;
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k), on;
        if (!key_black(k)) {
            uint32_t i = ui.bank * 16u + p;
            on = i < len && ((acc ? step_accents(&seq_steps(t)[i]) : step_lanes(&seq_steps(t)[i])) & b) != 0u;
            on ^= (uint32_t)(p == ph);
        } else {
            on = p < NLANE ? p == ui.lane : p == GK_ACC ? acc : len > 16u;
        }
        m |= on << k;
    }
    return m;
}

/* an ARP playing on any part flashes the ARP button on the beat, the bar's first beat longer: 1 lit, 0 dark,
 * 2 no ARP playing */
static uint32_t arp_led(void)
{
    uint32_t k, on = 0, b = seq_beat_samples();
    for (k = 0; k < NPART; k++)
        on |= trk[k].p[P_AMODE] && trk[k].nheld;
    return !on ? 2u : beat_pos < (beat_n ? b / 6u : b / 2u);
}

static const uint8_t PAT_KEY[NPAT] = {0, 2, 4, 6, 7, 9, 11, 12};
static int pattern_keys_on(void)
{
    return !ui.menu && !ui.confirm && !name_on() && !ui.ly && !ui.uboot &&
        (fm1_in.buttons & (1u << panel.btn[B_SEQ]));
}
/* the pattern keys (SEQ held), as the keys show things everywhere: bright the pattern playing (and the one held to copy),
 * dim the others that hold something, breathing the one waiting for the bar; the empty ones dark */
static uint32_t pattern_leds(uint32_t *dim, uint32_t *breath)
{
    uint32_t m = 1u << PAT_KEY[TSEL->pattern], b;
    *dim = *breath = 0;
    for (b = 0; b < NPAT; b++)
        if (b != TSEL->pattern && pattern_used(song.sel, b))
            *dim |= 1u << PAT_KEY[b];
    if (TSEL->pattern_next < NPAT) *breath = 1u << PAT_KEY[TSEL->pattern_next];
    if (ui.pat_key) m |= 1u << PAT_KEY[ui.pat_key - 1u];
    *dim &= ~(m | *breath);
    *breath &= ~m;
    return m;
}
/* Finish a released key before reading a new press: both can arrive in one UI frame (else a quick change from one
 * pattern to the next reads as a copy over it; from Melodee 1.4.5) */
static void pattern_key_release(void)
{
    if (ui.pat_key && (!pattern_keys_on() || !(fm1_in.notes & (1u << PAT_KEY[ui.pat_key - 1u])))) {
        if (!ui.pat_copy) {
            uint32_t bank = ui.pat_key - 1u;
            if (pattern_request(TSEL, bank)) ui_message("STOP TO SWITCH");
            else { char b[12] = "PATTERN "; b[8] = (char)('1' + bank); b[9] = 0; ui_message(b); }
            ui.entry_open = 0; cursor_set(0); ui.force = 1;
            if (song.playing) audition_request = 0;   /* (not a choice of note) */
        }
        ui.pat_key = ui.pat_copy = 0;
    }
}
static void pattern_keys(uint32_t notes)
{
    if (ui.pat_key && ui.pat_track != song.sel) ui.pat_key = ui.pat_copy = 0;
    pattern_key_release();
    if (pattern_keys_on()) {
        for (uint32_t b = 0; b < NPAT; b++) if (notes & (1u << PAT_KEY[b])) {
            ui.seq_t0 |= 2u;
            if (!ui.pat_key) { ui.pat_key = (uint8_t)(b + 1u); ui.pat_track = song.sel; ui.pat_copy = 0; }
            else if (ui.pat_key != b + 1u) {
                int rc = pattern_copy(TSEL, ui.pat_key - 1u, b);
                ui.pat_copy = 1;
                ui_message(rc == 2 ? "PATTERN FULL" : rc ? "STOP TO COPY" : "PATTERN COPIED");
                ui.force = 1;
            }
        }
    }
    pattern_key_release();
}
/* key k of track t as the keys play now (LIGHTS): bright while it sounds (pressed, its note held on the track by
 * a key or MIDI, or the track's sequence playing it as NOTE LIGHTS asks: seq.c seq_notes, for the note's gate), dim when it plays something (a kit's or the slices' own map: every key; QNT OFF or a USER scale
 * being edited: the notes in the scale; the layouts: the keys not silent), else dark */
enum { KL_OFF, KL_DIM, KL_ON };
/* SCALES up with a USER scale picked: the keys edit it (scale_picker.c uscale_keys), each plays and lights by its own
 * note (seq.c kb_chrom) */
static uint8_t uscale_edit(void)
{
    return (uint8_t)(!ui.home && !ui.menu && !ui.confirm && cur_page()->graph == GR_SCALE_PICKER && uscale_on());
}
/* NOTE LIGHTS: note n is one the track's sequence plays now (STEP: a STEP pattern's; ALL: a generator's too) */
static int seq_key_lit(const track_t *t, uint32_t n)
{
    uint32_t m = NLIGHT_MODE, ti = trk_index(t);
    if (m == NLIGHT_OFF || !song.playing)
        return 0;
    if (m == NLIGHT_STEP && ti < TESSERA_TRACKS && tessera.mode[ti] != TESS_ENG_OFF)
        return 0;                                       /* (a generator plays the track: seq.c seq_grid_tick) */
    return audition_seq_has(t, n);
}
static uint32_t play_key_led(const track_t *t, uint32_t k)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    uint32_t n = kb_map(t, k), ti = trk_index(t);
    if (((fm1_in.notes >> k) & 1u) || (n < 128u && (((live_held[ti][n >> 5] >> (n & 31u)) & 1u) || seq_key_lit(t, n))))
        return KL_ON;
    if (n >= 128u)
        return KL_OFF;
    if (e->keys && e->keys(t, k) >= 0)
        return KL_DIM;
    if ((t->p[P_QUANT] == Q_OFF && !micro_active(t)) || kb_chrom)
        return (scale_mask(t) >> ((n + 120u - (uint32_t)t->p[P_ROOT]) % 12u)) & 1u ? KL_DIM : KL_OFF;
    return KL_DIM;
}

static const uint8_t LIGHTS_MASK[LIGHTS_N] = {0, 7, 3, 1, 0, 3};   /* the dim keys' duty: -, 1/8, 1/4, 1/2, all, 1/4 */
#define BTN_DIM_MASK 3u                                         /* idle buttons: 1/4 duty each scan */
/* The lights' grammar, keys and buttons alike: dark nothing there, dim something there, bright happening now, breathing
 * waiting (a pattern for the bar, REC armed before the transport runs, PLAY counting in). Breathing: the third dim plane,
 * its level swept full .. 1/8 .. dark .. 1/8 .. full over a second (BREATH, 125 ms a step; 0xFF: dark) */
static const uint8_t BREATH[8] = {0, 1, 3, 7, 0xFF, 7, 3, 1};
static uint32_t breath_on(void) { return BREATH[(fm1_ms / 125u) & 7u] != 0xFFu; }

/* LANDSCAPE (as itself or IDLE's), GLO not held: its keys calm, for long ambient sets (a user's request on 3.7.5): no
 * blinking, the tracks' black keys at the LIGHTS level (dark at OFF), only what is engaged (a solo, FILL, HOLD) bright */
static int land_calm(void) { return !ui.layer && mixer_live() && cur_page()->graph == GR_LAND; }

static void ui_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nd[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0}, nw[FM1_NCOL] = {0};
    uint32_t k, c, play, lights = settings_lights % LIGHTS_N, pdim = 0, pbr = 0;
    uint32_t fam = cur_fam();
    uint32_t armed = song.rec != 0u, rolling = song.playing != 0u, counting = (uint32_t)seq_counting();
    uint32_t recording_now = (song.rec & ~song.rec_wait) && rolling && !counting && !chain.running;
    static uint8_t ready;
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    if (sim.on) {                                       /* SIM CONTROL: FX and GLO breathe (the way out), the rest dark */
        uint8_t *plane = breath_on() ? fm1_led_dim[2] : fm1_led;
        memset(fm1_led, 0, sizeof fm1_led);
        memset(fm1_led_dim, 0, sizeof fm1_led_dim);
        fm1_led_dim_mask[2] = BREATH[(fm1_ms / 125u) & 7u];
        led_put(plane, panel.btn[B_FX], 1);
        led_put(plane, panel.btn[B_GLO], 1);
        return;
    }
    if (lights == LIGHTS_AUTO && !ui.menu && (int32_t)(fm1_ms - scrn.idle) >= (int32_t)LIGHTS_AUTO_MS) {
        memset(fm1_led, 0, sizeof fm1_led);             /* AUTO, untouched a while: all dark (screen.c scrn.idle) */
        memset(fm1_led_dim, 0, sizeof fm1_led_dim);
        return;
    }
    if (fam == FAM_ARP && !arp_page(ui.page))
        fam = FAM_SEQ;                                  /* (GEN, ARP: SEQ's; the shaping pages: ARP's, ui.c arp_page) */
    if (!ui.layer || FAM_BTN[fam] != layer_btn())
        led_put(nl, panel.btn[FAM_BTN[fam]], 1);
    if ((k = arp_led()) != 2u && (!ui.layer || layer_btn() != B_ARP))
        led_put(nl, panel.btn[B_ARP], FAM_BTN[fam] == B_ARP ? !k : (int)k);   /* (on ARP's page: dark flashes) */
    if (ui.layer)                                       /* the layer's button blinks while its map is up */
        led_put(nl, panel.btn[layer_btn()], ((fm1_ms / 250u) & 1u) == 0u);
    led_put(nl, panel.btn[B_PLAY], rolling && !counting); /* steady transport state, independent of audio block rate; */
    led_put(nw, panel.btn[B_PLAY], counting);           /* counting in: waiting */
    led_put(nl, panel.btn[B_REC], recording_now);
    led_put(nw, panel.btn[B_REC], armed && !recording_now);
    k = oct_leds();
    led_put(nl, panel.btn[B_OCTDN], (int)(k & 1u));
    led_put(nl, panel.btn[B_OCTUP], (int)(k >> 1));
    play = !pattern_keys_on() && !(name_on() && !ui.menu) && !ui.layer && !grid_on() && !awake_entry_on() && !land_calm() &&
           !dl_keys_on() && !sc_keys_on() && !mv_keys_on() && !map_keys_on();
    c = pattern_keys_on() ? pattern_leds(&pdim, &pbr) : name_on() && !ui.menu ? name_leds() : ui.layer || mixer_live() ? layer_leds() :
        grid_on() ? grid_leds() : awake_entry_on() ? awake_leds() :
        dl_keys_on() || sc_keys_on() || mv_keys_on() || map_keys_on() ? 0u : fm1_in.notes & ~kb_layer;   /* the patterns, NAME's keys, the map, the grid, the keys held */
#if TESSERA_TRACKS > 4
    if (mv_keys_on() && !pattern_keys_on())             /* (MOVES: the keys of the selected track's bars out lit; OCT-
                                                         * held on a drum track, its parts out) */
        for (k = 0; k < 27u; k++)
            if (!key_black(k) && (mv_parts_on() ? entries_part_out(mv_let % 3u, song.sel, key_place(k))
                                                : key_place(k) < entries_moves_bars() && entries_bar_out(mv_let % 3u, song.sel, key_place(k))))
                c |= 1u << k;
#endif
#if TESS_MAP
    if (map_keys_on() && !pattern_keys_on() && mp.pick)   /* (MAP, its cursor shown: the track picked) */
        for (k = 0; k < 27u; k++) if (!key_black(k) && key_place(k) == song.sel) c |= 1u << k;
#endif
#if TESS_DLANES
    if (dl_keys_on() && !pattern_keys_on() && !ui.layer)   /* (SEQ > LANE: the lanes' keys, the one picked lit) */
        for (k = 0; k < 27u; k++) if (key_black(k) && key_place(k) == ui.lane % NLANE) c |= 1u << k;
#endif
#if TESSERA_MIDI_ONLY
    if (sc_keys_on() && !pattern_keys_on() && !ui.layer)   /* (SCENES: A's and B's keys lit) */
        for (k = 0; k < 27u; k++)
            if (!key_black(k) && (key_place(k) == tessera.sc_a % TESS_SC_N || key_place(k) == (tessera.sc_b ^ 1u) % TESS_SC_N))
                c |= 1u << k;
#endif
#if MELODEE_SLICE
    if (!ui.layer && !ui.menu && !name_on() && slice_page_on())
        c |= slice_leds();                              /* SLICES: and the keys of the selected slice */
#endif
    for (k = 0; k < 27u; k++) {
        uint32_t lv = play ? play_key_led(TSEL, k) : KL_OFF;   /* playing: the layout, MIDI's notes too (LIGHTS) */
        if (((c >> k) & 1u) && key_black(k) && land_calm()) {
            c &= ~(1u << k);                            /* (LANDSCAPE: a track's key dim) */
            lv = KL_DIM;
        }
        led_put(nl, 14u + k, (int)(((c >> k) & 1u) || lv == KL_ON));
        led_put(nd, 14u + k, lv == KL_DIM && lights != LIGHTS_OFF);
        led_put(nb, 14u + k, (int)((pdim >> k) & 1u));  /* the patterns holding something: selectable, so lit with
                                                         * LIGHTS OFF too (the buttons' plane) */
        led_put(nw, 14u + k, (int)((pbr >> k) & 1u));
    }
    for (k = 0; lights != LIGHTS_OFF && k < NB; k++)   /* the buttons glow when idle (one breathing: not under it) */
        led_put(nb, panel.btn[k], !led_get(nw, panel.btn[k]));
    fm1_led_dim_mask[0] = LIGHTS_MASK[lights];
    fm1_led_dim_mask[1] = BTN_DIM_MASK;
    fm1_led_dim_mask[2] = BREATH[(fm1_ms / 125u) & 7u];
    for (c = 0; c < FM1_NCOL; c++) {
        fm1_led_dim[0][c] = (uint8_t)(nd[c] | nl[c]);   /* first: a key going dim <-> bright never goes dark */
        fm1_led_dim[1][c] = nb[c];
        fm1_led_dim[2][c] = breath_on() ? nw[c] : 0u;
        fm1_led[c] = nl[c];
    }
}

/* ---------------------------------------------------------- input --- */
/* Knob acceleration, after Felucca 1.4 (#52), with fm1-x0x's curve (tuned on the hardware): a slow turn is one step a
 * detent, and a few clicks are one step each however quick. Only a spin speeds up: from the fourth read of a turn,
 * each under ACC_GAP ms a detent after the one before in the same direction, 3 steps a detent under 45 ms, 5 under
 * 25 ms and 8 under 12 ms, so a quick half turn sweeps 0..127. cap: the most for the value (accel, list_accel); a cap
 * over 8 (the tempo, the long lists) doubles them. MENU > KNOB ACCEL OFF (PREF_ACCEL_OFF) keeps every detent one step.
 * The main loop reads the knobs many times a frame (main.c), so a read holds one detent as a rule; a read of several is
 * timed per detent and counts once (a few detents read at once are not a spin). A pause or a reversal starts a new
 * turn, and the sign is always the detents'. *fast (if asked): this detent followed the previous one within ACC_GAP ms,
 * in the same direction (the browser waits for such a turn to rest).
 * ui.enc_t[role]: bits 0..23 the ms of its last read, bit 24 its direction (+1), 25..31 the reads of its turn */
#define ACC_GAP 60u
#define ACC_SPIN 4u
static int32_t accel_by(uint32_t role, int32_t s, uint32_t cap, uint32_t *fast)
{
    uint32_t now = fm1_ms & 0xFFFFFFu, st = ui.enc_t[role % NE], up = s > 0, run = st >> 25, a, dt, m = 1;
    if (fast)
        *fast = 0;
    if ((PREF_BITS & PREF_ACCEL_OFF) || !s)
        return s;
    a = (uint32_t)(s < 0 ? -s : s);
    dt = ((now - st) & 0xFFFFFFu) / a;                  /* ms per detent of this read */
    if (!st || ((st >> 24) & 1u) != up || dt >= ACC_GAP) {
        run = 1;                                        /* a new turn, or reversed */
    } else {
        if (fast)
            *fast = 1;
        run++;
        if (run >= ACC_SPIN)
            m = dt < 12u ? 8u : dt < 25u ? 5u : dt < 45u ? 3u : 1u;
        if (cap > 8u && m > 1u)
            m *= 2u;
        m = m > cap ? cap : m;
    }
    ui.enc_t[role % NE] = now | up << 24 | (run > 127u ? 127u : run) << 25;
    return s * (int32_t)m;
}
/* a value of range steps: none up to 24 (and a list of names passes 0), x3 at most under 100, x8, x16 over 150 */
static int32_t accel(uint32_t role, int32_t s, int32_t range)
{
    return range <= 24 ? s : accel_by(role, s, range < 100 ? 3u : range > 150 ? 16u : 8u, 0);
}
static int32_t desc_range(const param_desc_t *d)     /* (a list of names: no acceleration) */
{
    return d->fmt == F_ENUM ? 0 : d->max - d->min;
}
/* an F_INT shown as names (a range split evenly over them, params.c: PHYS CHRD, NOISE LEN): a click is the next name,
 * landing on the first value it shows (Theo 2026-10-19: not several clicks a name). -> the new value */
static int32_t zone_step(const param_desc_t *d, int32_t v, int32_t steps)
{
    int32_t k = 0, n = d->max - d->min + 1, z;
    while (d->names[k])
        k++;
    if (k >= n)                                       /* (a name a value: FM6 ALG) */
        return clamp(v + steps, d->min, d->max);
    z = clamp((clamp(v, d->min, d->max) - d->min) * k / n + steps, 0, k - 1);
    return d->min + (z * n + k - 1) / k;
}
/* a list of total entries (the sounds, the scales, the user slots): up to x16 over 256 entries */
static int32_t list_accel(uint32_t role, int32_t s, uint32_t total, uint32_t *fast)
{
    return accel_by(role, s, total > 256u ? 16u : total > 64u ? 8u : total > 16u ? 4u : 1u, fast);
}

/* MIXER: KNOB k track k's LEVEL; OCT- held, its PAN (OCT- then a modifier: no octave, no Back). Mute and solo are
 * its keys (ui_layer.c mixer_live), as GLO held */
static void tracks_edit(uint32_t slot, int32_t steps)
{
    track_t *t = &trk[(UI_BASE + slot) % NTRK];
#if TESS_SCR_COUNT > 1
    if (mix_inspect()) {                                /* (the inspector: the selected track's LEVEL, PAN, SEND 1, 2) */
        uint32_t i = MIX_ID[slot & 3u];
        if (slot == 3u && !song.g[G_FXMODE]) return;   /* (CHAIN: one send) */
        t = TSEL;
        t->p[i] = (int16_t)clamp(t->p[i] + accel(EN_K1 + slot, steps, TP[i].max - TP[i].min), TP[i].min, TP[i].max);
        motion_capture(t, i, t->p[i]);
        return;
    }
#endif
    uint32_t pan = (uint32_t)oct_dn_only(), id = pan ? P_PAN : P_LEVEL;
    int16_t *vp = &t->p[id];
    const param_desc_t *d = &TP[id];
    if (pan) {
        oct_eat |= 2u;
        ui.oct_t0 |= 2u;
        oct_deferred = 0;
    }
    *vp = (int16_t)clamp(*vp + accel(EN_K1 + slot, steps, d->max - d->min), d->min, d->max);
    motion_capture(t, id, *vp);
}

/* REC arms the selected track without navigating. During playback it waits for loop zero, then records pass after
 * pass (overdub) until another tap finishes the take (or cancels the wait). EDIT + REC clears the pattern for a new
 * take, REC staying on. On STEP, armed keys audition/record instead of writing the cursor step. */
static void rec_tap(void)
{
    uint8_t bit = (uint8_t)(1u << song.sel);
    if (!ui.home && cur_page()->graph == GR_SONG && !(song.rec & bit)) {
        ui_message("[SEQ] TO RECORD");
        return;
    }
    fm1_irq_off();
    rec_set(TSEL, !(song.rec & bit));
    fm1_irq_on();
    ui.force = 1;                                     /* also refresh the status on MENU / ABOUT */
    if (song.rec_wait & bit)
        ui_message("WAIT FOR LOOP");
    else if ((song.rec & bit) && grid_on())
        ui_message("LANES RECORD");               /* (the white keys stay the steps) */
    else if ((song.rec & bit) && !ui.home && cur_page()->graph == GR_ROLL)
        ui_message("KEYS RECORD");               /* (seq_entry pauses while armed and playing) */
    else if (!(song.rec & bit))
        ui_message("REC OFF");
}

/* REC + PLAY starts an armed track, or queues it for the next loop start if playback
 * already runs; it records until REC again. REC's release then does nothing (no tap, no hold). */
static void rec_play(void)
{
    uint8_t bit = (uint8_t)(1u << song.sel);
    ui.rec_t0 |= 2u;
    if (chain_busy()) {
        ui_message("STOP TO RECORD");
        return;
    }
    if (!ui.home && cur_page()->graph == GR_SONG) {
        ui_message("[SEQ] TO RECORD");
        return;
    }
    fm1_irq_off();
    rec_set(TSEL, 1);
    fm1_irq_on();
    if (!song.playing && !seq_counting())
        transport_req = 1;
    ui.force = 1;
    ui_message(song.rec_wait & bit ? "WAIT FOR LOOP" : "RECORDING");
}

/* SAVE + REC (either pressed while the other is held): the project back to its slot (project.c project_quick_save);
 * playing, the transport stops first and the save follows (qsave_poll). Neither button then does its own thing */
static void project_quick_save(void);
static uint8_t qsave_req;
static void qsave_chord(void)
{
    ui.save_t0 |= 2u;
    ui.rec_t0 |= 2u;
    if (transport_busy()) {
        transport_req = 2;
        ui_message("STOP AND SAVE");
    }
    qsave_req = 1;
}
static void qsave_poll(void)
{
    if (qsave_req && !transport_busy() && !transport_req) {
        qsave_req = 0;
        project_quick_save();
    }
}

/* EDIT + REC (either pressed while the other is held) on NOTES: CLEAR PATTERN? (OCT+ yes), as the sheet's Clear
 * pattern, for a new take: REC stays as it is (the next pass records again). With REC off, EDIT held undoes it (while
 * recording EDIT held erases). Neither button then does its own thing (no EDIT delete or undo, no REC tap) */
static void step_edit_combo(void);
static void clear_chord(void)
{
    ui.rec_t0 |= 2u;
    ui.edit_t0 |= 2u;
    step_edit_combo();
    ui.erase_owner = 0;                                 /* (EDIT held while recording erases: not this time) */
    fm1_irq_off();
    seq_erase_request = 0;
    fm1_irq_on();
    if (!cf_refused(CF_CLEAR_SEQ))
        confirm_open(CF_CLEAR_SEQ, song.sel);
}

/* REC held: Capture. What the selected track played in its last bars while it was not recording (seq.c cap_ev) into
 * its pattern, as recorded notes (timing, velocity and length as played): an empty pattern takes 1, 2 or 4 bars (16, 32
 * or 64 steps), as many as the notes span, its LEN set to it; a pattern with notes the last LEN steps, over them. The
 * bars end at the bar playing when a note in it was played, else at its start. EDIT held undoes it.
 * On a generator track it prints: what the generator played (tessera.c tess_cap) into its STEP pattern as into an
 * empty one, then the track plays that pattern (SEQ MODE STEP) from where it is; EDIT held puts the generator back.
 * Steps there already: REPLACE STEPS? first (over: 1, its OCT+), they go in the same undo; recorded notes there: not
 * (their pool is not in an undo level), CLEAR TO PRINT. On a STEP track playing STEP EVOLVE's changes it keeps
 * them: they become the steps (KEPT n STEPS), EDIT held undoes it */
static void capture_take(int over)
{
    track_t *t = TSEL;
    uint32_t k = song.sel, n = 0, i, now, first = 0xFFFFu, last = 0, end, w, start, put = 0, full = 0, j = 0, from;
    uint32_t gen = k < TESSERA_TRACKS ? tessera.mode[k] : TESS_ENG_OFF;
    uint32_t arp = gen == TESS_ENG_OFF ? (uint32_t)t->p[P_AMODE] : 0u, pr = gen != TESS_ENG_OFF || arp;   /* (a print:
                                                         * a generator's notes, or the ARP's, issue #530) */
    uint64_t touched = 0;
    int empty;
    cap_ev_t captured[CAP_N];
    uint32_t until, slot, len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    if (chain_busy()) { ui_message("STOP TO CAPTURE"); return; }
    if ((song.rec >> k) & 1u) { ui_message("RECORDING"); return; }
    if (pr && tessera_sd_print(k, 0)) {                 /* SOURCE KEYS with a take: the take itself, as steps */
        if (notes_have_recording(t)) { ui_message("CLEAR TO PRINT"); return; }
        if (!seq_is_empty(t) && !over) { confirm_open(CF_PRINT, k); return; }
        load_begin(t, UNDO_PAT);
        fm1_irq_off();
        track_defaults_steps(t);
        w = tessera_sd_print(k, 1);
        t->seq_active = 1;
        fm1_irq_on();
        load_end(t);
        goto said;
    }
    if (!pr && tessera_step_varied(k)) {   /* STEP EVOLVE: the changes playing become the steps */
        char b[16];
        load_begin(t, UNDO_PAT);
        fm1_irq_off();
        n = tessera_step_keep(k);
        fm1_irq_on();
        for (i = 0; i < NSTEP; i++) {
            fm1_irq_off();
            notes_rebuild(t, i);
            fm1_irq_on();
        }
        load_end(t);
        fmt_int(b, (int32_t)n);
        str_cpy(b + str_len(b), n == 1u ? " STEP" : " STEPS", 8);
        ui_say("KEPT ", b);
        return;
    }
    fm1_irq_off();                                      /* the selected track's events of this run: the newest, the oldest */
    now = cap_now(t);
    slot = SEQ_D(t).slot % len;                         /* (the step of the pass playing, in time: a print's passes) */
    from = cap_w - cap_from > CAP_N ? cap_w - CAP_N : cap_from;
    until = cap_w;
    memcpy(captured, cap_ev, sizeof captured);
    fm1_irq_on();
    for (i = from; i != until; i++) {
        const cap_ev_t *e = &captured[i % CAP_N];
        uint32_t back = (uint16_t)((now >> 8) - e->step);
        if ((e->tr & 127u) != k || back >= (pr ? 2u * NSTEP : NSTEP))
            continue;
        n++;
        if (back > last) last = back;
        if (back < first) first = back;
    }
    if (!n) { ui_message("NOTHING PLAYED"); return; }
    if (pr && notes_have_recording(t)) {
        ui_message("CLEAR TO PRINT");
        return;
    }
    if (pr && !seq_is_empty(t) && !over) {
        confirm_open(CF_PRINT, k);                      /* (a print never mixes into steps written by hand) */
        return;
    }
    {   /* (16-bit step counts: they wrap) */
        uint32_t cur = (now >> 8) & 0xFFFFu, pos = pr ? slot : cur & 15u, span;
        end = (uint16_t)(cur - pos + (first <= pos && !pr ? 16u : 0u));   /* a bar's start (a print: the pass's,
                                                                         * whole passes of LEN, the one playing is not done) */
        span = (uint16_t)(end - (uint16_t)(cur - last));
        empty = pr || (seq_is_empty(t) && !notes_have_recording(t));
        w = empty ? (span <= 16u ? 16u : span <= 32u ? 32u : 64u) : len;
        if (pr)                                         /* 1, 2, 4 .. passes, as many as the notes span, up to 64 steps:
                                                         * the loop joins up as the generator played it */
            for (w = len; w < span && 2u * w <= NSTEP; w *= 2u)
                ;
        start = (uint16_t)(end - w);
    }
    load_begin(t, UNDO_PAT);
    if (pr && !seq_is_empty(t)) {                       /* REPLACE STEPS? accepted: in this undo level */
        fm1_irq_off();
        track_defaults_steps(t);
        fm1_irq_on();
    }
    if (empty)
        t->p[P_SLEN] = (int16_t)w;
    for (i = from; i != until; i++) {
        const cap_ev_t *e = &captured[i % CAP_N];
        uint32_t actual = (uint16_t)(e->step - start), on = (uint32_t)e->on << 8, view, dur, exp;
        recorded_note_t r;
        if ((e->tr & 127u) != k || actual >= w)
            continue;                                   /* (another track's; before the bars, or after them) */
        view = on >= RECORD_UNIT / 2u ? (actual + 1u) % w : actual;
        memset(&r, 0, sizeof r);
        r.on = (uint16_t)on;
        r.note = e->note;
        r.vel = e->vel ? e->vel : 1u;
        dur = cap_len(e, now) << 8; exp = 0;
        while (dur > 65535u && exp < 7u) { dur >>= 1; exp++; }
        r.duration = (uint16_t)dur;
        r.owner = REC_OWNER_EXP(recording_owner(t), exp);
#if CORE_TRACKS > 4
        REC_SET_EXP(r, exp);
#endif
        r.step = (uint8_t)(actual | (view != actual ? 64u : 0u) | (!view && actual ? 128u : 0u));
        REC_SET_HITLEN(r, drum_track(t) ? 1u : 0u);
        fm1_irq_off();
        recording_prune(t);
        /* Capturing an overlapping window again must not stack another voice
         * at an onset already kept in this bank. Distinct pitches and times
         * remain independent events; keep existing edits to the first take. */
        uint32_t existing = recording_head[recording_owner(t)];
        for (; existing < RECORD_MAX; existing = recording_next[existing])
            if (recording_active(t, existing) && recording[existing].note == r.note &&
                (recording[existing].step & 63u) == actual && recording[existing].on == r.on)
                break;
        if (existing < RECORD_MAX) { fm1_irq_on(); continue; }
        for (; j < RECORD_MAX && recording[j].vel && (recording_present(&recording[j]) || recording_run[j].left); j++)
            ;
        if (j == RECORD_MAX) { fm1_irq_on(); full = 1; break; }
        if (recording[j].vel) recording_unlink(j);
        recording_restore_note(t, j, r);
        t->step[view].time = ST_NOTE;
        t->step[view].flags |= SF_RECORDED;
        touched |= 1ull << view;
        put++;
        fm1_irq_on();
    }
    for (i = 0; i < NSTEP; i++)
        if ((touched >> i) & 1u) {
            fm1_irq_off();
            notes_rebuild(t, i);
            fm1_irq_on();
        }
    if (put) {
        t->seq_active = 1;
        pattern_dir[k][t->pattern % NPAT] = SEQ_FWD;    /* (written as it sounded: played FWD) */
    }
    if (put && pr) {                                    /* print: the steps play on from the place they were taken */
        fm1_irq_off();
        if (arp) {                                      /* (the ARP off: seq.c lets its notes go) */
            undo.gmode = (uint8_t)(0x80u | arp);
            t->p[P_AMODE] = 0;
        } else {
            undo.gmode = (uint8_t)(gen + 1u);
            tessera_mode_set(k, TESS_ENG_OFF);
        }
        t->seq_idx = SEQ_D(t).slot = (uint16_t)((uint16_t)(cap_step[k] - start) % w);
        fm1_irq_on();
    }
    load_end(t);
    if (!put) { ui_message("NOTHING PLAYED"); return; }
said:
    {
        char b[16];
        fmt_int(b, (int32_t)(w % 16u ? w : w / 16u));
        str_cpy(b + str_len(b), w % 16u ? " STEPS" : w > 16u ? " BARS" : " BAR", 8);
        ui_say(full ? "FULL: " : pr ? "PRINTED " : "CAPTURED ", b);
    }
    ui.force = 1;
}

/* SEQ > SONG TAKE JAM: the patterns played since PLAY (seq.c jam) become the song's rows */
static void jam_take(void)
{
    uint32_t i, k;
    if (chain_busy()) { ui_message("STOP TO EDIT"); return; }
    chain_defaults(&chain_config);
    memset(chain_patterns, 0, sizeof chain_patterns);
    for (i = 0; i < jam.n; i++) {
        for (k = 0; k < NTRK; k++)
            chain_patterns[i][k] = jam.pat[i][k];
        chain_config.row[i].slot = jam.pat[i][0];
        chain_config.row[i].repeat = jam.rep[i];
    }
    chain_config.count = jam.n;
    ui.song_row = 0;
    ui.act = 0;
    ui_message("SONG FROM JAM");
    ui.force = 1;
}

/* Low battery: on the battery, down to no bars (ui_draw.c batt_level 0), BATTERY LOW once (again only after charging
 * past one bar or on external power); from then autosave waits no five seconds: the next STOP saves at once */
static uint8_t batt_low;
static int project_has_slot(void);                      /* (project.c: loaded from or saved to a slot) */
static void batt_poll(void)
{
#if TESS_HAS_BATTERY
    int32_t lvl = batt_level();
    if (!song.batt_raw || batt_ext() || lvl >= 2) {
        batt_low = 0;
    } else if (!batt_low && !lvl) {
        batt_low = 1;
        ui_message("BATTERY LOW");
        if (settings_autosave && project_has_slot()) str_cpy(ui.msg2, "SAVES AT STOP", sizeof ui.msg2);   /* (then, the */
        else str_cpy(ui.msg2, "SAVE YOUR WORK", sizeof ui.msg2);   /* second line; no slot or AUTOSAVE off: yours) */
        ui.msg_t = 120;
    }
#endif
}

/* Autosave: stopped and untouched for AUTOSAVE_MS (no key, button, knob or MIDI), the project back to its slot when it
 * differs from what is there (project.c project_autosave); once per rest. Battery low: as soon as stopped */
#define AUTOSAVE_MS 5000u
static void project_autosave(void);
static void autosave_poll(uint32_t active)
{
    static uint32_t t0, rx;
    static uint8_t done;
    batt_poll();
#if MELODEE_UART
    uint32_t r = usb.rx_pkts + um.bytes;
#else
    uint32_t r = usb.rx_pkts;
#endif
    if (!settings_autosave || active || r != rx || transport_busy() || ui.menu || ui.confirm || name_on() || new_on() || ui.layer || momentary.active ||
        browse_pending() || qsave_req) {
        t0 = fm1_ms;
        rx = r;
        done = 0;
        return;
    }
    if (!done && fm1_ms - t0 >= (batt_low ? 0u : AUTOSAVE_MS)) {
        done = 1;
        project_autosave();
        if (batt_low && ui.msg_t) str_cpy(ui.msg2, "BATTERY LOW", sizeof ui.msg2);   /* (SAVED B, then why) */
    }
}

/* live recording into the selected track now: the STEP page's key entry pauses meanwhile */
static int live_rec_sel(void) { return (song.rec >> song.sel) & 1u; }

/* the OCT- / OCT+ dialog (ui_draw.c draws it); trk: the track or the slot it is about */
/* the grid's page down (-1) / up (+1): the cursor to the same place on it (at most the last step) */
static void page_go(int32_t d)
{
    uint32_t len = (uint32_t)TSEL->p[P_SLEN], pages = (len + 15u) / 16u, b;
    if (pages < 2u)
        return;
    b = (ui.bank + pages + (uint32_t)d) % pages;
    cursor_set((int32_t)(b * 16u + ui.cursor % 16u < len ? b * 16u + ui.cursor % 16u : len - 1u));
}

/* the grid's knobs: 1 STEP (the cursor), 2 LANE, 3 HIT and 4 ACC of the lane at the cursor (right on, left off) */
static void grid_edit(uint32_t slot, int32_t steps)
{
    if (slot == 0u)
        ui.cursor_dir = (int8_t)(steps < 0 ? -1 : 1), cursor_set(ui.cursor + steps);
    else if (slot == 1u)
        ui.lane = (uint8_t)clamp((int32_t)ui.lane + (steps > 0 ? 1 : -1), 0, NLANE - 1);
    else if (slot == 2u)
        grid_hit(TSEL, ui.cursor, ui.lane, steps > 0);
    else
        grid_acc(TSEL, ui.cursor, ui.lane, steps > 0);
}

/* the keys on the grid (presses): a white key toggles the selected lane at its step of the page (its accent
 * while ACC is held) and puts the cursor there; a lane key selects the lane (seq.c plays it); the page keys */
static void drum_hit_key(uint32_t accent);
static void grid_keys(uint32_t pressed)
{
    uint32_t k, len = (uint32_t)TSEL->p[P_SLEN];
    for (k = 0; k < 27u; k++) {
        uint32_t p = key_place(k);
        if (!((pressed >> k) & 1u))
            continue;
        if (!key_black(k)) {
            uint32_t i = ui.bank * 16u + p;
            if (chain_busy()) { ui_message("STOP TO EDIT"); continue; }
            if (i >= len)
                continue;                               /* past LEN: no step there */
            if(cur_page()->scope==SC_DRUMHIT){cursor_set((int32_t)i);drum_hit_key(black_held(GK_ACC));continue;}
            if (black_held(GK_ACC))
                grid_acc(TSEL, i, ui.lane, 2);
            else
                grid_hit(TSEL, i, ui.lane, 2);
            cursor_set((int32_t)i);
        } else if (p < NLANE) {
            ui.lane = (uint8_t)p;
            if(cur_page()->scope==SC_DRUMHIT){ui.drum_sound=(uint8_t)drum_sound_of(TSEL,DRUM_LANE_NOTE[p]);ui.note_pick=0;}
        } else if (p != GK_ACC) {
            page_go(p == GK_PGUP ? 1 : -1);
        }
    }
}

static int live_rec_sel(void);
static void notes_event_edit(uint32_t slot, int32_t delta);
static void step_move_edit(int32_t delta);
/* The sound page edits a kit voice; HIT edits only one event, retaining its instrument. */
static uint32_t drum_hit_selected(void)
{
    uint32_t selected=ui.note_pick?ui.note_pick-1u:RECORD_MAX, first=RECORD_MAX;
    for(uint32_t i=recording_head[recording_owner(TSEL)];i<RECORD_MAX;i=recording_next[i]){
        if(!recording_active(TSEL,i) || recording_view(TSEL,&recording[i])!=ui.cursor || drum_sound_of(TSEL,recording[i].note)!=ui.drum_sound%drum_sound_count(TSEL))continue;
        if(i==selected)return i;
        if(first==RECORD_MAX || recording[i].on<recording[first].on)first=i;
    }
    return first;
}
static void drum_sound_edit(uint32_t slot,int32_t delta)
{
    ui.drum_sound%=drum_sound_count(TSEL);
    uint32_t field=cur_page()->id[slot];
    if(!field){ui.drum_sound=(uint8_t)clamp(ui.drum_sound+delta,0,drum_sound_count(TSEL)-1);ui.force=1;return;}
    if(field==255)return;
    fm1_irq_off();
    if(field==4){int8_t *p=&drum_patch[song.sel].c[ui.drum_sound][3];*p=(int8_t)clamp(*p-delta,0,127);}
    else {int8_t *p=&drum_patch[song.sel].c[ui.drum_sound][field-1];*p=(int8_t)clamp(*p+delta,field==1?-24:-64,field==1?24:63);}
    fm1_irq_on();ui.force=1;
}
static void drum_hit_jog(int32_t delta);
static void drum_hit_edit(uint32_t slot,int32_t delta)
{
    ui.drum_sound%=drum_sound_count(TSEL);
    if(!slot){drum_hit_jog(delta);return;}         /* KNOB 1: the hits one by one, the steps */
    if(slot==1){ui.drum_sound=(uint8_t)clamp(ui.drum_sound+delta,0,drum_sound_count(TSEL)-1);ui.lane=(uint8_t)drum_lane(drum_sound_note(TSEL,ui.drum_sound));ui.note_pick=0;ui.force=1;notes_preview();return;}
    if(chain_busy() || live_rec_sel()){ui_message("STOP TO EDIT");return;}
    step_history_end();step_history_finish();fm1_irq_off();step_history_sync_locked();
    uint32_t i=drum_hit_selected(), created=i>=RECORD_MAX;
    recorded_note_t before={0},after;
    if(!created)before=recording_snapshot(i);
    else {
        /* A new edited hit replaces its identical manual/grid hit; all other
         * voices in this step retain their original velocity and playback. */
        for(i=0;i<RECORD_MAX && recording[i].vel;i++);
        if(i==RECORD_MAX){fm1_irq_on();ui_message("RECORDING FULL");return;}
    }
    note_assign(&after,&before);
    if(created){after.note=(uint8_t)drum_sound_note(TSEL,ui.drum_sound);after.vel=96;after.owner=REC_OWNER_EXP(recording_owner(TSEL),1u);after.duration=32768;after.step=ui.cursor;
#if CORE_TRACKS > 4
    if(created)REC_SET_EXP(after,1u);
#endif
        const step_t *st=&TSEL->step[ui.cursor];for(uint32_t j=0;j<st->n;j++)if(drum_sound_of(TSEL,st->note[j])==ui.drum_sound){after.note=st->note[j];break;}after.vel=(uint8_t)(step_accents(st)&(1u<<drum_lane(after.note))?127:st->vel?st->vel:96);}
    if(slot==2)after.pitch=(int8_t)clamp(after.pitch+delta,-24,24);
    else {
        int32_t duration=(int32_t)after.duration*(1u<<REC_EXP(after));
        duration+=clamp(delta,-128,128)*(int32_t)(RECORD_UNIT/16u);
        REC_SET_HITLEN(after,duration>0);duration=clamp(duration,1,128*RECORD_UNIT);
        uint32_t exp=0;while(duration>65535&&exp<7u){duration>>=1;exp++;}
        after.duration=(uint16_t)duration;REC_SET_EXP(after,exp);
    }
    if(!created && !memcmp(&before,&after,sizeof before)){fm1_irq_on();return;}
    note_assign(&step_history.removed,&before);note_assign(&step_history.replacement,&after);step_history.removed_index=(uint16_t)i;step_history.has_removed=1;
    if(!created)recording_remove(TSEL,i);
    recording_restore_note(TSEL,i,after);
    step_t *st=&TSEL->step[ui.cursor];st->time=ST_NOTE;st->flags|=SF_RECORDED;
    uint32_t lane=drum_lane(after.note);
    if(after.note==DRUM_LANE_NOTE[lane])st->hit|=(uint8_t)(1u<<lane);
    else {uint32_t j;for(j=0;j<st->n && st->note[j]!=after.note;j++){}if(j==st->n && st->n<4u)st->note[st->n++]=after.note;}
    step_history.recording_gen=recording_generation;
    ui.note_pick=(uint16_t)(i+1);note_assign(&ui.note_identity,&after);ui.note_generation=recording_generation;
    fm1_irq_on();ui.force=1;notes_preview();
}

static void drum_hit_jog(int32_t delta)
{
    notes_step_jog(delta);uint32_t i=notes_selected(TSEL);
    if(i<RECORD_MAX){ui.drum_sound=(uint8_t)drum_sound_of(TSEL,recording[i].note);ui.lane=(uint8_t)drum_lane(recording[i].note);}
    notes_preview();ui.force=1;
}
static void drum_hit_delete(void)
{
    if(chain_busy() || live_rec_sel()){ui_message("STOP TO EDIT");return;}
    step_history_end();step_history_finish();fm1_irq_off();step_history_sync_locked();
    uint32_t i=drum_hit_selected(),note=drum_sound_note(TSEL,ui.drum_sound%drum_sound_count(TSEL));
    if(i>=RECORD_MAX)for(uint32_t j=0;j<TSEL->step[ui.cursor].n;j++)if(drum_sound_of(TSEL,TSEL->step[ui.cursor].note[j])==ui.drum_sound%drum_sound_count(TSEL)){note=TSEL->step[ui.cursor].note[j];break;}
    if(i<RECORD_MAX){note=recording[i].note;step_history.removed=recording_snapshot(i);memset(&step_history.replacement,0,sizeof step_history.replacement);step_history.removed_index=(uint16_t)i;step_history.has_removed=1;recording_remove(TSEL,i);}
    uint32_t remain=0,same=0;
    for(uint32_t j=recording_head[recording_owner(TSEL)];j<RECORD_MAX;j=recording_next[j])if(recording_active(TSEL,j) && recording_view(TSEL,&recording[j])==ui.cursor){remain++;same|=recording[j].note==note;}
    step_t *st=&TSEL->step[ui.cursor];
    if(!same){uint32_t lane=drum_lane(note);if(note==DRUM_LANE_NOTE[lane]){st->hit&=(uint8_t)~(1u<<lane);st->acc&=(uint8_t)~(1u<<lane);}
        for(uint32_t j=0;j<st->n;j++)if(st->note[j]==note){for(uint32_t k=j;k+1<st->n;k++)st->note[k]=st->note[k+1];st->n--;break;}}
    if(!remain)st->flags&=(uint8_t)~SF_RECORDED;
    if(!st->n && !st->hit && !remain)step_clear(st);
    step_history.recording_gen=recording_generation;ui.note_pick=0;ui.note_generation=recording_generation;fm1_irq_on();ui.force=1;ui_message("HIT CLEARED");
}
static void drum_hit_key(uint32_t accent)
{
    if(chain_busy() || live_rec_sel()){ui_message("STOP TO EDIT");return;}
    uint32_t note=drum_sound_note(TSEL,ui.drum_sound%drum_sound_count(TSEL)),lane=drum_lane(note),present=drum_hit_selected()<RECORD_MAX;
    const step_t *st=&TSEL->step[ui.cursor];present|=note==DRUM_LANE_NOTE[lane] && ((st->hit>>lane)&1u);
    for(uint32_t j=0;j<st->n;j++)present|=drum_sound_of(TSEL,st->note[j])==ui.drum_sound%drum_sound_count(TSEL);
    if(present && !accent){drum_hit_delete();return;}
    drum_hit_edit(2,0);
    if(accent){uint32_t i=drum_hit_selected();if(i<RECORD_MAX){fm1_irq_off();recording[i].vel=127;note_assign(&step_history.replacement,&recording[i]);TSEL->step[ui.cursor].acc|=(uint8_t)(1u<<lane);fm1_irq_on();}}
    notes_preview();
}

/* KNOB 2's note: by the track's scale notes while QNT is on (tessera_pitch_turn), semitones with ENV held; one that
 * would leave 1..127 stays (semitones: at the end) */
static uint32_t pitch_turn(uint32_t note, int32_t steps)
{
    uint32_t env = ui.step_mods & (1u << panel.btn[B_ENV]);
    int32_t n = tessera_pitch_turn(TSEL, (int32_t)note, steps, env != 0u);
    ui.step_used |= (uint16_t)env;
    if (n == (int32_t)note + steps)
        return (uint32_t)clamp(n, 1, 127);
    return n < 1 || n > 127 ? note : (uint32_t)n;
}

static void step_edit(uint32_t slot, int32_t steps)
{
    if (slot == 0u) {                                   /* KNOB 1: the notes one by one, the steps (empty ones too) */
        if (steps) ui.cursor_dir = (int8_t)(steps < 0 ? -1 : 1);   /* (EDIT's delete then moves on this way) */
        if (!ui.entry_open) {
            if (cur_page()->graph == GR_ROLL && !grid_on()) {if(bulk.on||ui.note_move||ui.note_copy)step_move_edit(steps);else notes_step_jog(steps);}
            else cursor_set(ui.cursor + steps);
        }
        return;
    }
    if (live_rec_sel()) { ui_message("STOP RECORDING"); return; }
    if (notes_selected(TSEL) < RECORD_MAX) {
        uint32_t fine = slot == 2u ? ui.step_mods & (1u << panel.btn[B_ENV]) : 0u;
        ui.step_used |= (uint16_t)fine;
        notes_event_edit(fine ? 4u : slot, steps);
        return;
    }
    if (grid_on()) { grid_edit(slot, steps); return; }
    if(slot==2u){uint32_t fine=ui.step_mods&(1u<<panel.btn[B_ENV]);ui.step_used|=(uint16_t)fine;note_manual_length(steps,fine?RECORD_UNIT/16u:RECORD_UNIT/4u);return;}
    fm1_irq_off();
    uint32_t at = notes_manual_start(TSEL);
    if (at >= NSTEP && (slot != 1u || (TSEL->step[ui.cursor].flags & SF_RECORDED))) { fm1_irq_on(); ui_message("SELECT A NOTE"); return; }
    step_t *st = &TSEL->step[at < NSTEP ? at : ui.cursor];
    uint32_t heard = 0;                                 /* (KNOB 2: a note placed or moved sounds) */
    if (slot == 1u) {
        if (!st->n) {
            if (st->flags & SF_RECORDED) { fm1_irq_on(); ui_message("SELECT A NOTE"); return; }
            st->note[0] = last_note; st->n = 1; st->time = ST_NOTE;
            heard = 1;
        } else {
            uint32_t j = notes_manual_slot(st), old = st->note[j];
            st->note[j] = (uint8_t)pitch_turn(old, steps);
            heard = st->note[j] != old;
        }
        last_note = st->note[notes_manual_slot(st)];
    } else if (slot == 2u) {
        ui.step_used |= (uint16_t)(ui.step_mods & (1u << panel.btn[B_ENV]));
        step_note_resize(TSEL, at, (int32_t)step_note_length(TSEL, at) + steps);
    } else if (ui.step_mods & (1u << panel.btn[B_ENV])) {
        ui.step_used |= (uint16_t)(1u << panel.btn[B_ENV]);
        if (steps > 0) st->flags |= SF_SLIDE; else st->flags &= (uint8_t)~SF_SLIDE;
    } else {
        st->vel = (uint8_t)clamp((int32_t)(st->flags & SF_ACCENT ? 127 : st->vel ? st->vel : 96) + steps, 1, 127);
        st->flags &= (uint8_t)~SF_ACCENT;
    }
    fm1_irq_on();
    if (heard && settings_preview) notes_preview_start(1);
}

/* REC armed, stopped: a knob that would record its moves says the transport has to run (motion lands on the step
 * playing) */
static void motion_unplayed(void)
{
    if (((song.rec >> song.sel) & 1u) && !song.playing && !chain_busy())
        ui_message("PLAY TO RECORD");
}
/* an edit of the engine's own patch (its bytes before: old, under motion_guard): its motion (motion.c) */
static void native_motion(const uint8_t *old)
{
    if (!momentary.active && motion_native_edited(TSEL, old))
        motion_unplayed();
}
/* ROLL and ROLL ALL said on the screen (issue #528: a new seed changes values on the other pages, so this one gave
 * no sign): stopped, the new line is there at once; playing, it starts on the next bar line */
static void roll_said(void)
{
    ui_say("NEW LINE", song.playing ? " AT BAR" : "");
}
#if TESSERA_MIDI_ONLY
/* a HOME CC knob turned: its value out on the track's MIDI OUT channel (not with MIDI OUT or the channel OFF; a muted
 * track's too: MUTE stops its notes, the hand still plays the gear) */
static void tm_knob_send(const track_t *t, uint32_t cc, uint32_t v)
{
    uint32_t ch = midi_out_channel(t);
    if (settings_midi_out == MIDI_OUT_OFF || ch == MIDI_OUT_NONE)
        return;
    fm1_irq_off();                                      /* (the queue is the audio interrupt's) */
    mfx_put(trk_index(t), MO_KCC | ch, cc, v, mo_lead(trk_index(t)));   /* (to its PORT, as late as its NUDGE) */
    fm1_irq_on();
}
#endif
#if TESSERA_MIDI_ONLY
/* MIDI SETUP > TUNER's knobs: OUT (CROW's: the output AUTO, TRIM and STRETCH are for), AUTO (right: tune it; left:
 * stop, or not running, its tuning cleared), TRIM, STRETCH (a tenth of a cent a detent, faster turned; crow.c tn) */
static void tm_tuner_knob(uint32_t k, int32_t s)
{
    uint32_t o = tessera.cr_sel % TESS_CR_OUTS;
    crow_tuner_keep();
    if (!s) return;
    if (k == 0u && !crow_tuner_busy()) tessera_param_set(0, TX_CR_OUT, (int32_t)o + 1 + (s > 0 ? 1 : -1));
    else if (k == 1u && (s > 0 || crow_tuner_busy())) crow_tuner_auto(s);
    else if (k == 1u) tessera.crt.trim[o] = tessera.crt.str[o] = 0;
    else if (k >= 2u && !crow_tuner_busy()) {
        int16_t *v = k == 2u ? &tessera.crt.trim[o] : &tessera.crt.str[o];
        *v = (int16_t)clamp(*v + accel(EN_K1 + k, s, 2 * TESS_CRT_MAX), -TESS_CRT_MAX, TESS_CRT_MAX);
    }
}
static const char *tm_tuner_value(uint32_t k, char *b)  /* (b: 8 bytes) */
{
    uint32_t o = tessera.cr_sel % TESS_CR_OUTS;
    if (k == 0u) { fmt_int(b, (int32_t)o + 1); return b; }
    if (k == 1u && crow_tuner_busy()) {                 /* (its step, "2/5") */
        b[0] = (char)('1' + tn.step), b[1] = '/', b[2] = '5', b[3] = 0;
        return b;
    }
    if (k == 1u) return tn.st == TN_FAIL ? "FAIL" : tessera.crt.trim[o] || tessera.crt.str[o] ? "ON" : "OFF";
    tn_cents(b, k == 2u ? tessera.crt.trim[o] : tessera.crt.str[o], 1);
    return b;
}
#endif
static void edit_param(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    const page_t *pg = cur_page();
    const param_desc_t *d;
    int32_t v;
    if (pg->graph == GR_SLOTS && slot == 0u && (ui.proj_new || (steps > 0 && song.g[G_SLOT] == PROJ_TMPL))) {
        ui.proj_new = steps > 0;                        /* past TMPL: NEW (SLOT itself stays) */
        if (!ui.proj_new && ui.act == 4u) ui.act = 0;
        return;
    }
    if (pg->graph == GR_PATGRID) {                      /* PATTERNS: KNOB k queues track k's (ui_stage.c) */
        patgrid_edit(UI_BASE + slot, steps);           /* (8 tracks: the selected track's bank) */
        return;
    }
    if (pg->graph == GR_CORDS) {                        /* CORDS (ui_cords.c) */
        if (slot == 0u && oct_dn_only() && cu_hclk_knob(steps)) {
            oct_eat |= 1u;                              /* (OCT- held: a HOLD mod's clock; its release no Back) */
            return;
        }
#if TESSERA_MIDI_ONLY
        if ((slot == 1u || slot == 3u) && oct_dn_only() && (slot == 1u ? cu_cct_knob(steps) : cu_cch_knob(steps))) {
            oct_eat |= 1u;                              /* (OCT- held: a CC mod's TYPE, its channel) */
            return;
        }
#endif
        if (slot == 3u && oct_dn_only() && cu_thresh_knob(steps)) {
            oct_eat |= 1u;                              /* (OCT- held: a GATE's threshold; its release no Back) */
            return;
        }
        if (slot == 2u && oct_dn_only() && (cu_cc_knob(steps) || cu_vca_knob(steps))) {
            oct_eat |= 1u;                              /* (OCT- held: a CC mod's number, a mod of mods' ADD /
                                                         * SCALE; its release no Back) */
            return;
        }
        cu_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_MATRIX) {                       /* MATRIX (ui_matrix.c) */
        mx_knob(slot, steps);
        return;
    }
    if (pg->graph == GR_SONG) {                       /* KNOB 1 the section, 2 the track, 3 its pattern there, 4 the
                                                       * section's repeats (TAKE JAM: REC held) */
        if (slot == 0u) {
            ui.song_row = (uint8_t)clamp((int32_t)ui.song_row + steps, 0,
                chain_config.count < CHAIN_ROWS ? chain_config.count : CHAIN_ROWS - 1u);
            return;
        }
        if (slot == 1u) {
            track_select((uint32_t)clamp((int32_t)song.sel + (steps > 0 ? 1 : -1), 0, NTRK - 1));
            return;
        }
        if (chain_busy()) { ui_message("STOP TO EDIT"); return; }
        if (slot == 3u && ui.song_row >= chain_config.count)
            return;                                 /* (repeats of the column to add: none yet; KNOB 3 adds it) */
        if (ui.song_row >= chain_config.count) {
            chain_row_t *r = &chain_config.row[ui.song_row];
            r->slot = 0;
            if (ui.song_row) memcpy(chain_patterns[ui.song_row], chain_patterns[ui.song_row - 1u], NTRK);
            else for (uint32_t k = 0; k < NTRK; k++) chain_patterns[ui.song_row][k] = trk[k].pattern;
            r->repeat = 1;
            chain_config.count = ui.song_row + 1u;
            if (slot == 2u) return;
        }
        if (slot == 2u)
            chain_patterns[ui.song_row][song.sel] = (uint8_t)clamp((int32_t)chain_patterns[ui.song_row][song.sel] + steps, 0, NPAT - 1u);
        chain_config.row[ui.song_row].slot = chain_patterns[ui.song_row][0];
        if (slot == 3u)
            chain_config.row[ui.song_row].repeat = (uint8_t)clamp((int32_t)chain_config.row[ui.song_row].repeat + steps, 1, 16);
        return;
    }
    if (chain_busy() && (pg->scope == SC_STEP || pg->graph == GR_STEPS ||
        0)) {
        ui_message("STOP TO EDIT"); return;
    }
    if (pr_layer_on()) {                            /* GEN, TWEAK, OCT- held: KNOB 1 page randomize (page_random.c), KNOB
                                                     * 2-4 the page's layer (the key grammar, M3) */
        if (slot == 0u && steps) page_random(steps > 0 ? 1 : -1);
        else if (slot && steps) gen_dn_knob(slot, steps);
        oct_eat |= 1u;                                  /* (its release is no OCT-) */
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_EVOLVE && rall_layer_on()) {   /* EVOLVE, OCT- held: KNOB 1 ROLL ALL (right new, left back); KNOB 3
                                                        * PAT GEN, KNOB 4 HOW (STEP EVOLVE) or GRAVITY (the layer's 3, 0) */
        uint32_t k = slot == 3u ? 0u : slot == 2u ? 3u : 1u;
        if (slot == 0u) {
            if (steps && tessera_roll_all(steps > 0 ? 1 : -1)) roll_said();
        } else if (sv_layer_on())
            tessera_sv_layer_knob(k, steps);
        else if (ev_layer_on())
            tessera_ev_layer_knob(k, steps);
        oct_eat |= 1u;                                  /* (its release is no OCT-) */
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_EVOLVE) {                   /* (ROLL: 128 seeds, a quick turn across them) */
        int32_t was = slot == 3u ? tessera_param_get(song.sel, TX_EV_SEED) : 0;
        tessera_evolve_knob(slot, slot == 3u ? accel(EN_K1 + slot, steps, 128) : steps);
        if (slot == 3u && !tessera_step_on(song.sel) && tessera_param_get(song.sel, TX_EV_SEED) != was &&
            (!song.playing || tessera.roll[song.sel % TESSERA_TRACKS]))
            roll_said();                            /* (playing, turned back to the seed playing: nothing waits) */
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_TWEAK) {                    /* (a STEP track: HUMAN alone; an ARP track: SHIFT and HUMAN) */
        if (slot == 2u || (slot == 0u && seqm_get(song.sel) == 1u) || song.sel >= TESSERA_TRACKS ||
            tessera.mode[song.sel] != TESS_ENG_OFF)
            tessera_tweak_knob(slot, steps);
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_TWEAK2) {
        tessera_tweak2_knob(slot, steps);
        ui.force = 1;
        return;
    }
#if TESS_CH_NOTES
    if (pg->graph == GR_CHCARDS || pg->graph == GR_CHSTEPS) {
        if (steps && ch_page_on(pg->graph)) {
            if (pg->graph == GR_CHCARDS) ch_cards_knob(slot, steps);
            else ch_steps_knob(slot, steps);
        }
        ui.force = 1;
        return;
    }
#endif
    if (pg->graph == GR_NOTELEN && slot < 3u) {         /* (KNOB 4, GATE: PATTERN's, as any parameter) */
        tessera_len_knob(slot, steps);
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_KEYLINK) {                  /* KEY LINK: right LINKED (every melodic track takes the selected
                                                     * track's key), left OWN */
        if (slot == 0u && steps && (steps > 0) != (tessera.key_link != 0)) {
            tessera_param_set(0, TX_KEY_LINK, steps > 0);
            if (tessera.key_link) scale_share(TSEL);
        }
        if ((slot == 1u || slot == 2u) && steps)        /* KEY B / C: a semitone a detent */
            tessera_param_set(0, TX_FC_KEYB + slot - 1u, tessera.fc_key[slot - 1u] + steps);
        if (slot == 3u && steps && (steps > 0) == (tessera.qnt_own != 0)) {   /* QNT LINK: right LINKED (every track
                                                     * takes the selected track's QNT and MPC degree), left OWN */
            tessera_param_set(0, TX_QNT_LINK, steps > 0);
            if (!tessera.qnt_own) scale_share(TSEL);
        }
        ui.force = 1;
        return;
    }
#if TESSERA_MIDI_ONLY
    if (tm_devs_page()) {                           /* DEVICES: KNOB k port k's device, a port a detent; OCT- held: an
                                                     * away device forgotten (midi_out.c tm_dev_knob) */
        int forget = oct_dn_only();
        tm_dev_knob(slot, steps, forget);
        if (forget) oct_eat |= 1u;                      /* (its release is no OCT-) */
        ui.force = 1;
        return;
    }
    if (tm_clk_page()) {                            /* CLOCK: KNOB k row k, a step a detent (ui_menu.c) */
        tm_clk_knob(slot, steps);
        ui.force = 1;
        return;
    }
    if (tm_aclk_page()) {                           /* AUDIO CLK: KNOB k row k, a step a detent (midi_out.c) */
        ac_knob(slot, steps);
        if (steps) settings_save();                 /* (the device's: settings_persist.c ACLK_TAG; written when stopped) */
        ui.force = 1;
        return;
    }
    if (tm_tuner_page()) {                          /* TUNER: OUT, AUTO, TRIM, STRETCH (below) */
        tm_tuner_knob(slot, steps);
        ui.force = 1;
        return;
    }
#endif
    if (pg->graph == GR_MIDICH && midi_layer_on()) {   /* MIDI OUT, OCT- held: KNOB k track k's TRANSPOSE, a semitone a
                                                        * detent (SOUND, DRUM MAP: the MIDI OUT sheet) */
        if (slot < UI_NT)                               /* (8 tracks: the selected track's bank) */
            tessera_param_set(UI_BASE + slot, TX_MIDI_TR, tessera_param_get(UI_BASE + slot, TX_MIDI_TR) + steps);
        oct_eat |= 1u;                                  /* (its release is no OCT-) */
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_MIDICH) {                   /* MIDI OUT: KNOB k track k's channel, a step a detent */
        if (slot < UI_NT)                               /* (8 tracks: the selected track's bank) */
            tessera_param_set(UI_BASE + slot, TX_MIDI_CH, tessera_param_get(UI_BASE + slot, TX_MIDI_CH) + steps);
        ui.force = 1;
        return;
    }
#if TESSERA_TRACKS > 4
    if (pg->graph == GR_MOVES) {                    /* MOVES: KNOB 1 the section shown (A B C), 2 MOVES, 3 STYLE, 4 DRAW
                                                     * (right: drawn; left: the last DRAW undone) */
        if (slot == 0u) mv_let = (uint8_t)(steps > 0 ? (mv_let < 2u ? mv_let + 1u : 2u) : (mv_let ? mv_let - 1u : 0u));
        else if (slot == 1u) tessera_param_set(0, TX_MV_AMOUNT, (int32_t)tessera.mv_amount + accel(EN_K1 + slot, steps, 50));
        else if (slot == 2u) tessera_param_set(0, TX_MV_STYLE, (int32_t)tessera.mv_style + steps);
        else if (steps > 0) {
            char m[24] = "DRAWN: ";                     /* (the title bar holds 15 letters: "DRAWN: HIP-HOP" fits) */
            static const char *const ST[TESS_MV_STYLES] = {"DUB", "TECHNO", "HOUSE", "HIP-HOP", "DNB"};
            entries_moves_draw();
            str_cpy(m + 7, ST[tessera.mv_style % TESS_MV_STYLES], sizeof m - 7);
            ui_message(m);
        } else
            ui_message(entries_moves_undo() ? "MOVES UNDONE" : "NOTHING TO UNDO");
        ui.force = 1;
        return;
    }
#endif
#if TESS_MAP
    if (pg->graph == GR_MAP) {                      /* MAP: the cursor, a track, its cell, the REPEAT (ui_map.c); OCT-
                                                     * held, KNOB 4 the energy */
        map_knob(slot, steps, oct_dn_only());
        if (oct_dn_only()) oct_eat |= 1u;           /* (its release is no OCT-) */
        ui.force = 1;
        return;
    }
#endif
    if (pg->graph == GR_CHAIN) {                    /* CHAIN, the project's: FORM, PHRASE a step a detent, WANDER a
                                                     * percent; OCT+ held: KNOB k place k's REPEAT */
        int layer = chain_layer_on();
        tessera_chain_knob(slot, slot == 2u && !layer ? accel(EN_K1 + slot, steps, 100) : steps, layer);
        if (layer) {
            oct_eat |= 2u;
            ui.oct_t0 |= 2u;
            oct_deferred = 0;
        }
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_PERF || pg->graph == GR_LAND) {   /* PERF and LANDSCAPE: KNOB k MACRO k, the project's, a
                                                     * percent a detent (faster turned) */
        tessera_param_set(0, TX_MACRO1 + slot, (int32_t)tessera.macro[slot & 3u] + accel(EN_K1 + slot, steps, 100));
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_PIECE) {                    /* PIECE, the project's: LENGTH, SHAPE, END a step a detent, PEAK a
                                                     * percent (COUNT a step); SHAPE USER, OCT- held: KNOB 1 a point of
                                                     * the eight, KNOB 2 its level (USER 1-4 layer 1, 5-8 layer 2) */
        if (piece_layer()) {
            if (slot == 0u && steps)
                pl_pt = (uint8_t)clamp((int32_t)pl_pt + steps, 0, 7);
            else if (slot == 1u)
                tessera_piece_knob(pl_pt & 3u, accel(EN_K1 + slot, steps, 100), 1 + ((pl_pt >> 2) & 1));
            oct_eat |= 1u;                              /* (its release is no OCT-) */
        } else
            tessera_piece_knob(slot, slot == 2u && piece_k3() == 1 ? accel(EN_K1 + slot, steps, 100) : steps, 0);
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_ENTRIES) {                  /* ENTRIES, the project's: ENTRIES 2 a detent, DWELL, STYLE, FADE a
                                                     * step; OCT- held: KNOB k track k's ROLE (ORDER: the sheet) */
        int layer = entries_layer_on();
#if TESSERA_MIDI_ONLY
        if (layer)                                      /* (Tessera MIDI: the selected track's ROLE, A, B, C) */
            tessera_entries_knob(slot, steps, 3);
        else
#endif
        tessera_entries_knob(layer ? UI_BASE + slot : slot, slot == 0u && !layer ? accel(EN_K1 + slot, steps, 50) : steps,
                             layer);                    /* (OCT- held, 8 tracks: the selected track's bank) */
        if (layer)
            oct_eat |= 1u;                              /* (its release is no OCT-) */
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_ENERGY && en_layer_on()) {  /* ENERGY, OCT- held: the selected track's DEPTH */
        tessera_en_layer_knob(slot, accel(EN_K1 + slot, steps, 100));
        oct_eat |= 2u;
        ui.oct_t0 |= 2u;
        oct_deferred = 0;
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_ENERGY) {                   /* ENERGY, the project's: ARC, RESTS, LEVEL as percents (KNOB 4: none) */
        if (slot < 3u) {
            uint32_t x = slot == 2u ? TX_EN_LEVEL : slot ? TX_EN_RESTS : TX_EN_ARC;
            tessera_param_set(0, x, tessera_param_get(0, x) + accel(EN_K1 + slot, steps, slot == 2u ? 200 : 100));
        }
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_TIMING && tm_layer_on()) {  /* TIMING, OCT+ held: SPLIT as a percent, its HOW a step a turn */
        if (slot < 2u) {
            uint32_t x = slot ? TX_SUB_SPLIT_HOW : TX_SUB_SPLIT;
            tessera_param_set(song.sel, x, tessera_param_get(song.sel, x) +
                              (slot ? (steps > 0 ? 1 : steps < 0 ? -1 : 0) : accel(EN_K1, steps, 100)));
        }
        oct_eat |= 2u;
        ui.oct_t0 |= 2u;
        oct_deferred = 0;
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_TIMING) {                   /* SUB: RATCH a step a turn, CHANCE as a percent, SHAPE a step a turn,
                                                     * HUMAN a ms (a STEP track: SHAPE and HUMAN; its RATCH is each step's) */
        if (slot < 4u && song.sel < TESSERA_TRACKS && (slot >= 2u || tessera.mode[song.sel] != TESS_ENG_OFF)) {
            uint32_t x = slot == 3u ? TX_SUB_HUMAN : slot == 2u ? TX_SUB_SHAPE : slot ? TX_SUB_CHANCE : TX_SUB_RATCH;
            int32_t d = slot == 1u ? accel(EN_K1 + slot, steps, 100) : slot == 3u ? accel(EN_K1 + slot, steps, TESS_HUMAN_MS) :
                        (steps > 0 ? 1 : steps < 0 ? -1 : 0);
            tessera_param_set(song.sel, x, tessera_param_get(song.sel, x) + d);
        }
        ui.force = 1;
        return;
    }
#if TESS_INPUT
    if (pg->graph == GR_INPUT) {                    /* INPUT: LEVEL (OFF 1..127), FROM (L+R, L, R) */
        if (slot < 2u && song.sel < TESSERA_TRACKS) {
            uint32_t tr = song.sel;
            int32_t v;
            if (slot == 0u) {
                v = (int32_t)tessera.in_lvl[tr] + accel(EN_K1 + slot, steps, 127);
                tessera.in_lvl[tr] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
            } else {
                v = (int32_t)tessera.in_src[tr] + (steps > 0 ? 1 : steps < 0 ? -1 : 0);
                tessera.in_src[tr] = (uint8_t)(v < 0 ? 0 : v >= (int32_t)TESS_IN_SRCS ? TESS_IN_SRCS - 1u : v);
            }
        }
        ui.force = 1;
        return;
    }
#endif
#if TESS_BREATH
    if (pg->graph == GR_BREATH) {                   /* BREATH: LEN (OFF 4..64 bars), IN %, HOLD %, DEPTH */
        int32_t d = steps > 0 ? 1 : steps < 0 ? -1 : 0, v;
        if (slot == 0u) {
            v = (int32_t)tessera.bre_len + d;
            tessera.bre_len = (uint8_t)(v < 0 ? 0 : v >= (int32_t)TESS_BR_LENS ? TESS_BR_LENS - 1u : v);
        } else if (slot == 1u) {
            v = (int32_t)tessera.bre_in + accel(EN_K1 + slot, steps, 30);
            tessera.bre_in = (uint8_t)(v < (int32_t)TESS_BR_IN0 ? TESS_BR_IN0 : v > (int32_t)TESS_BR_IN1 ? TESS_BR_IN1 : v);
        } else if (slot == 2u) {
            v = (int32_t)tessera.bre_hold + accel(EN_K1 + slot, steps, 100);
            tessera.bre_hold = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
        } else if (slot == 3u) {
            v = (int32_t)tessera.bre_depth + d;
            tessera.bre_depth = (uint8_t)(v < 0 ? 0 : v >= (int32_t)TESS_BR_DEPTHS ? TESS_BR_DEPTHS - 1u : v);
        }
        ui.force = 1;
        return;
    }
#endif
#if TESS_STAGES
    if (pg->graph == GR_STAGES) {                   /* STAGES: OFF 3..8, EVERY, the stage shown, its value (SKIP below 0) */
        int32_t d = steps > 0 ? 1 : steps < 0 ? -1 : 0, v;
        uint32_t s = tessera.stg_sel % TESS_STG_N;
        if (slot == 0u) {
            v = tessera.stg_n ? (int32_t)tessera.stg_n + d : d > 0 ? 3 : 0;
            tessera.stg_n = (uint8_t)(v < 3 ? 0 : v > (int32_t)TESS_STG_N ? TESS_STG_N : v);
        } else if (slot == 1u) {
            v = (int32_t)tessera.stg_every + d;
            tessera.stg_every = (uint8_t)(v < 0 ? 0 : v >= (int32_t)TESS_STG_EVN ? TESS_STG_EVN - 1u : v);
        } else if (slot == 2u) {
            uint32_t n = tessera.stg_n ? tessera.stg_n : TESS_STG_N;
            v = (int32_t)s + d;
            tessera.stg_sel = (uint8_t)(v < 0 ? 0 : v >= (int32_t)n ? n - 1u : v);
        } else if (slot == 3u) {
            v = tessera.stg_val[s] == TESS_STG_SKIP ? -1 : tessera.stg_val[s];
            v += accel(EN_K1 + slot, steps, 127);
            tessera.stg_val[s] = (uint8_t)(v < 0 ? TESS_STG_SKIP : v > 127 ? 127 : v);
        }
        ui.force = 1;
        return;
    }
#endif
    if (pg->graph == GR_ORGANIC) {                  /* SLOTH SPEED, OCHD RATE (the others: none) */
        if (slot < 2u && song.sel < TESSERA_TRACKS) {
            uint32_t x = slot ? TX_ORG_RATE : TX_ORG_SPEED;
            tessera_param_set(song.sel, x, tessera_param_get(song.sel, x) + accel(EN_K1 + slot, steps, 100));
        }
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_FORM && fm_layer_on()) {    /* a generator's FORM, OCT- held: DEVELOP */
        tessera_fm_layer_knob(slot, steps);
        oct_eat |= 2u;
        ui.oct_t0 |= 2u;
        oct_deferred = 0;
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_FORM) {
        tessera_form_knob(slot, steps);
        if (slot == 2u && song.sel < TESSERA_TRACKS) {   /* Mono: CLEAR says it acted, or why not */
            ui_message(tessera.evolve[song.sel].form ? "CLEARED" : "FORM OFF");
            mo_flash(2u);
        }
        ui.force = 1;
        return;
    }
    if (pg->graph == GR_STEPS && pg->fam == FAM_GEN) {   /* GEN: the generator's knobs (PATTERN: upstream's) */
        uint32_t sel_tr = song.sel;
        if (sel_tr < TESSERA_TRACKS) {
            if (slot == 0u && !(tessera.mode[sel_tr] == TESS_ENG_AWAKE && tessera_awake(sel_tr)->edit)) {
                seqm_step(sel_tr, steps);                      /* MODE: STEP ARP and the generators (ui.c) */
                ui.force = 1;
                return;
            }
            if (slot == 0u || tessera.mode[sel_tr] != TESS_ENG_OFF) {
                tessera_knob(slot, steps);
                ui.force = 1;
                return;
            }
        }
    }
    if(pg->scope==SC_DRUM){drum_sound_edit(slot,steps);return;}
    if(pg->scope==SC_DRUMHIT){drum_hit_edit(slot,steps);return;}
    if (pg->scope == SC_STEP) {
        step_edit(slot, steps);
        return;
    }
    if (pg->scope == SC_TRK) {
        tracks_edit(slot, steps);
        return;
    }
    if (pg->graph == GR_SCALE_PICKER) {
        scale_picker_edit(slot, slot == 1u ? list_accel(EN_K1 + slot, steps, scale_picker_count(), 0) : steps);
        return;
    }
    if (scale_settings_page(pg) && slot == 1u) {
        scale_picker_mark(steps > 0);
        return;
    }
    if (!TESSERA_MIDI_ONLY && pg->graph == GR_BROWSE) {   /* the browser's two columns: KNOB 1 LIST (ALL FAV RECENT, the categories), 2 the
                                     * sounds in it (as PRESETS); 3 FAV, 4 the next / previous engine */
        if (slot == 1u) {
            browse_turn(EN_K2, steps);
            return;
        }
        browse_commit();                                  /* (the others act on the sound shown: load it first) */
        if (slot == 3u) {
            select_engine(eng_step(TSEL->eng_req, steps));
        } else if (slot == 2u) {
            preset_mark(steps > 0);
        } else if (slot == 0u) {                          /* ALL FAV RECENT, the categories (no wrap) */
            uint32_t m = (uint32_t)clamp((int32_t)list_mode() + (steps > 0 ? 1 : -1), 0, (int32_t)LM_N - 1);
            if (m != list_mode()) {
                list_set(m);
                ui.force = 1;
                settings_save();
            }
        }
        return;
    }
#if MELODEE_SLICE
    if (pg->graph == GR_SLICES && slot < 2u) {           /* SLICES: KNOB 1 the marker, 2 moves it (ui_slice.c) */
        if (slice_page_ok())                              /* (the engine changed before ui_draw left the page) */
            slice_knob(slot, steps);
        return;
    }
#endif
    if ((act_cols() >> slot) & 1u) {                      /* an action's knob picks it (right) or drops it (left); */
        ui.act = steps > 0 ? (uint8_t)(slot + 1u) : ui.act == slot + 1u ? 0u : ui.act;   /* (OCT+ does it: act_do) */
        return;
    }
    if (!TESSERA_MIDI_ONLY && pg->graph == GR_USER) {     /* KNOB 1 the slot (Tessera MIDI: no USER, ui_slots.c) */
        if (slot == 0u)
            ui.uslot = (uint8_t)clamp((int32_t)ui.uslot + list_accel(EN_K1, steps, user_limit(), 0), 0, user_limit() - 1);
        return;
    }
    d = page_desc(pg, slot, &vp);
    if (!d || !vp || d->max == d->min)
        return;
    v = d->fmt == F_INT && d->names ? zone_step(d, *vp, steps)
                                    : enum_order(d) ? enum_turn(d, *vp, steps)
                                    : enum_step(d, *vp, clamp(*vp + accel(EN_K1 + slot, steps, desc_range(d)), d->min, d->max));
#if TESS_ARP_X
    if (vp == &TSEL->p[P_ARATE] && steps > 0 && v == *vp && v == 3 && song.sel < TESSERA_TRACKS) {
        tessera_param_set(song.sel, TX_AR_FAST, 1);     /* (RATE past 1/32, its fastest: FAST, 10 Hz; back left past
                                                         * 10 Hz: FAST OFF, RATE 1/32 again; pid.c page_tx) */
        return;
    }
#endif
    *vp = (int16_t)v;
#if TESSERA_MIDI_ONLY
    if (pg->scope == SC_TMKNOBS) {                      /* (copies: params.c tmk_desc) */
        TSEL->p[TMK_ASG[slot & 3u]] = (int16_t)v;
        return;
    }
    if (vp == &tmx_cell[slot & 3u]) {                   /* (a copy: params.c page_tx) */
        if (dl_layer_on() || ar_layer_on() || rt_layer_on()) oct_eat |= 2u, ui.oct_t0 |= 2u, oct_deferred = 0;   /* (LANE
                                                         * PLAY's, ARP SEQ's, ROUTE's, PROGRAM's
                                                         * layer: OCT- moves nothing) */
        if (page_tx(pg, slot) == PG_CRSET) crow_set(v); /* (CROW's SET: the outputs filled, crow.c) */
        else if (page_tx(pg, slot) >= PG_PCSTEP) pcs_cell_set(page_tx(pg, slot), v);   /* (PC SEQ: STEP, PROG; pid.c) */
        else {
            uint32_t tr = song.sel % TESSERA_TRACKS, was = tessera.ii.to[tr], ch;
            tessera_param_set(tr, page_tx(pg, slot), v);
            if (page_tx(pg, slot) == TX_II && !was && tessera.ii.to[tr] &&
                (ch = midi_out_channel(&trk[tr])) != MIDI_OUT_NONE) {   /* (OFF to JF or W/: its notes still go out
                                                         * on its MIDI channel, so a synth there plays them too;
                                                         * MIDI OUT's CH OFF stops that. Theo 2026-12-08) */
                char m[16] = "ALSO MIDI CH ";
                fmt_int(m + 13, (int32_t)ch + 1);
                ui_message(m);
            }
        }
        return;
    }
    if (pg->scope == SC_TMHOME && vp == &tmk_cell[slot & 3u]) {
        if (tmk_what(TSEL, slot) == TMK_XFADE) { tessera.sc_x = (uint8_t)clamp(v, 0, 127); return; }   /* (scene.c plays it) */
        TSEL->p[TMK_VAL[slot & 3u]] = (int16_t)(v ^ TMK_XOR);
        tm_knob_send(TSEL, tmk_what(TSEL, slot), (uint32_t)v);
        return;
    }
#endif
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
    if (vp == &tmx_cell[slot & 3u]) {                   /* (a copy: an EXT track's routing, the arp's, pid.c page_tx) */
#if TESS_ARP_X
        if (ar_layer_on()) oct_eat |= 2u, ui.oct_t0 |= 2u, oct_deferred = 0;   /* (ARP SEQ's layer: OCT- moves nothing) */
        if (page_tx(pg, slot) == PG_ARIV) { tessera.ar_iv[song.sel % TESSERA_TRACKS] = (uint8_t)clamp(v, 0, 11); return; }
#endif
        tessera_param_set(song.sel % TESSERA_TRACKS, page_tx(pg, slot), v);
        return;
    }
#endif
#if !TESSERA_MIDI_ONLY   /* (Tessera MIDI: no FM6, ORACLE or engine page, midi_page_gone) */
    if (pg->scope == SC_FM6 || pg->scope == SC_FMOP) {   /* (a copy of FM6's value: written back there) */
        uint8_t old[MO_NATIVE_N];
        uint32_t f = motion_guard();
        motion_native_peek(TSEL, old);
        fm6_page_put(pg, slot, v);
        native_motion(old);
        motion_unguard(f);
        return;
    }
    if (pg->scope == SC_ORACLE) {                        /* (ORACLE's: into its patch, as FM6's) */
        uint8_t old[MO_NATIVE_N];
        uint32_t f = motion_guard();
        motion_native_peek(TSEL, old);
        or_page_put(pg, slot, v);
        native_motion(old);
        motion_unguard(f);
        return;
    }
#endif
    if (pg->scope == SC_GLOBAL && pg->id[slot] == G_BOOT) {   /* BOOT: the device's (settings), saved */
#if BOOT_LAST_ON
        settings_boot_last = v == (int32_t)BOOT_LAST;
#endif
        settings_boot = (uint8_t)(!settings_boot_last ? v : song.g[G_SLOT] >= 1 && song.g[G_SLOT] <= 4 ? song.g[G_SLOT] : 0);
                                                        /* (LAST: from SLOT, the music's; an empty one, or the
                                                         * template, boots as OFF till a save or a load) */
        settings_save();
        return;
    }
    if (pg->scope == SC_GLOBAL && (pg->id[slot] == G_A4 || pg->id[slot] == G_BUDGET)) {
        settings_save();
        return;
    }
    if (pg->scope == SC_GLOBAL && pg->id[slot] == G_DRUMCH) { /* DRUM: the device's too */
        settings_drumch = (uint8_t)v;
        settings_save();
        return;
    }
    if ((pg->scope != SC_GLOBAL || pg->id[slot]==G_TRK_SEND) && !momentary.active) {
        motion_capture(TSEL, (uint32_t)(vp - TSEL->p), *vp);
        if (motion_param((uint32_t)(vp - TSEL->p)))
            motion_unplayed();
    }
    if (pg->scope == SC_TRACK && vp - TSEL->p == P_SCALE)
        tune_sel = uscale_sel = 0;                      /* (SCL turned: its scale again, not TUNING's or USER's) */
    if (pg->scope == SC_TRACK && scale_shared((uint32_t)(vp - TSEL->p)))
        scale_share(TSEL);
}

/* OCT+ on an action page: the picked action. A load stays picked (browse and load again); the others
 * are dropped once done. Flash writes only while stopped; over the user's data: the dialog */
static void act_do(void)
{
    uint32_t c = act_col(), id, k = (uint32_t)song.g[G_SLOT] - 1u;
    if (!c--)
        return;
    if (cur_page()->graph == GR_SONG) {
        if (song.playing || seq_counting() || chain_busy()) transport_req = 2;
        else chain_play_ui();
        return;
    }
#if MELODEE_SLICE
    if (cur_page()->graph == GR_SLICES) {                 /* SPLIT / JOIN: stays picked (split again, join again) */
        if (slice_page_ok())
            slice_act(c);
        return;
    }
#endif
#if !TESSERA_MIDI_ONLY   /* (Tessera MIDI: no FM6, ORACLE or engine page, midi_page_gone) */
    if (cur_page()->graph == GR_FMSTORE) {                /* FM6: 1 STORE (into fm6_bslot), 2 SEND, 3 INIT */
        if (c == 1u) {
            if (transport_busy()) ui_message("STOP TO SAVE");
            else if (native_used(ENGI_FM6,fm6_bslot) || native_old(ENGI_FM6,fm6_bslot)) confirm_open(CF_OVR_USER, fm6_bslot);
            else fm6_store(fm6_bslot);
        }
        else if (c == 2u)
            fm6_send();
        else if (c == 3u)
            fm6_init_voice();
        ui.act = 0;
        return;
    }
#endif
    if (!TESSERA_MIDI_ONLY && cur_page()->graph == GR_USER) {   /* 1 LOAD, 2 ERASE, 3 SAVE (the NAME screen first) */
        if (c > 1u)
            ui.act = 0;
        ui.uslot %= user_limit();
        if (c == 2u && (user_used(ui.uslot) || user_old(ui.uslot)) && !transport_busy())
            confirm_open(CF_ERASE_USER, ui.uslot);        /* ERASE: the dialog first */
        else if (c != 3u)
            user_ui_named(c - 1u, ui.uslot, 0);
        else if (user_used(ui.uslot) || user_old(ui.uslot))
            confirm_open(CF_OVR_USER, ui.uslot);
        else
            name_open(NK_USER_SAVE, ui.uslot);
        return;
    }
    id = cur_page()->id[c & 3u];
    if (id != G_LOAD)
        ui.act = 0;
    if (id == G_LOAD && ui.proj_new) {                  /* NEW: a new song (unsaved changes: the dialog first); playing,
                                                         * the transport stops first, as SAVE + REC's (new_create checks) */
        if (transport_busy()) transport_req = 2;
        if (project_dirty()) confirm_open(CF_NEW_SONG, 0);
        else new_open();
        ui.act = 0;
        return;
    }
    if (song.g[G_SLOT] == PROJ_TMPL && (id == G_LOAD || id == G_SAVE)) {   /* the template: no name, no dialog */
        if (id == G_LOAD)
            template_load();
        else
            if (template_old()) confirm_open(CF_OLD_TEMPLATE, 0); else template_save();
        return;
    }
    switch (id) {
    case G_LOAD:
        project_load(k);
        break;
    case G_SAVE:                                          /* the NAME screen writes it */
        if (project_used(k) || project_old(k))     /* (an old record too: only replaced when asked) */
            confirm_open(CF_OVR_PROJ, k);
        else
            name_open(NK_PROJ_SAVE, k);
        break;
    case G_CLRSEQ:
        if (chain_busy()) { ui_message("STOP TO EDIT"); break; }
        confirm_open(CF_CLEAR_SEQ, song.sel);
        break;
    default:                                              /* G_INITSND */
        sound_init_of(TSEL, TSEL->eng_req);               /* the engine's INIT (the steps stay) */
        ui_message("SOUND INIT");
        ui.force = 1;
        break;
    }
}

/* ENV + OCT- / OCT+ on HOME: the selected track's TRANSPOSE (SCL's TRN) an octave down / up, within its +-24;
 * both OCTs: 0. A DRUM track has none. The keys' own octave stays on OCT alone */
static uint8_t env_oct_used;                            /* ENV held for it: its release opens no page */
static void track_oct_shift(int32_t d)
{
    char b[8];
    int32_t v;
    if (drum_track(TSEL)) {
        ui_message("NOT ON DRUMS");
        return;
    }
    v = d ? clamp(TSEL->p[P_TRANS] + d, -24, 24) : 0;
    TSEL->p[P_TRANS] = (int16_t)v;
    b[0] = v > 0 ? '+' : 0;
    fmt_int(b + (v > 0), v);
    ui_say("TRANSPOSE ", b);
    ui.force = 1;
}

/* OCT- / OCT+ as Esc / Enter (oct_nav): on release, and only a press that began there; both down together
 * (UPDATE MODE, main.c) is no tap. Bit 0 OCT-, bit 1 OCT+ */
static uint8_t oct_eat;                                 /* OCT taps not to come (held for a sheet, used in a combo) */
static uint8_t oct_deferred;                            /* OCT+ pressed on Stage (its sheet when held): the octave on
                                                         * release */
/* a held OCT- is a hold, never a tap (the key grammar, M0; issue #519 had it on seven pages): held past OCT_TAP_MS on
 * any page it is never Back (its layer shows from the first frame: letting go returns; tessera-notes oct-taps.md, 3.5-beta5
 * had 700 ms and a short look at TWEAK's layer went to Stage). OCT+ has no layer since M3: held, it opens the
 * page's sheet or says NO SHEET (btn_hold eats its release), and where it Enters it still does on release however long
 * (PATTERNS' Copy to: OCT+ pastes). The menu, dialogs, sheets and the map keep their taps */
static int oct_hold_page(uint32_t k)                    /* k 0 OCT-, 1 OCT+ */
{
    return !k && !(ui.home || ui.menu || ui.confirm || pop.on || smap.on || name_on() || new_on());
}
static uint32_t oct_taps(uint32_t pressed, int here)
{
    static uint8_t down, chord;
    static uint32_t t_down[2];
    uint32_t dn = panel.btn[B_OCTDN], up = panel.btn[B_OCTUP], k;
    uint32_t now = ((fm1_in.buttons >> dn) & 1u) | ((fm1_in.buttons >> up) & 1u) << 1, tap;
    uint32_t edge = ((pressed >> dn) & 1u) | ((pressed >> up) & 1u) << 1;
    for (k = 0; k < 2u; k++)
        if ((edge >> k) & 1u)
            t_down[k] = fm1_ms;
    if (here)
        down |= (uint8_t)edge;
    if (now == 3u)
        chord = 1;
    tap = down & ~now;
    for (k = 0; k < 2u; k++)
        if (((tap >> k) & 1u) && fm1_ms - t_down[k] > OCT_TAP_MS && oct_hold_page(k))
            tap &= ~(1u << k);
    down &= (uint8_t)now;
    if (chord) {
        tap = 0;
        chord = now != 0u;
    }
    tap &= ~(uint32_t)oct_eat;
    oct_eat &= (uint8_t)now;
    return tap;
}

/* SEQ step entry, acid style: the keys pressed together (POLY: up to 4 notes, MONO:
 * the last one) become the cursor step; releasing all keys moves on. With CHRD on a key
 * writes what it sounds, as live recording does: POLY its chord, MONO the chord's root */
static int step_page(void) { return !ui.home && (cur_page()->scope == SC_STEP || cur_page()->scope==SC_DRUMHIT); }   /* SEQ > NOTES, DRUM HIT */
/* ENV / SCL / EDIT held on STEP: their note gestures (SELECT resizes, moves; EDIT + OCT-/+ undoes, redoes; EDIT tapped
 * deletes), armed and playing too. EDIT held alone undoes instead of deleting. */
static int step_modifier_context(void)
{
    return step_page() && (!drum_track(TSEL) || !grid_on() || (cur_page()->graph == GR_ROLL && live_rec_sel())) &&
           !ui.menu && !ui.confirm && !ui.ly && !name_on();
}
static uint32_t step_modifier_mask(void)                /* (EDIT: NOTES only) */
{
    if (grid_on() && live_rec_sel()) return 1u << panel.btn[B_EDIT];
    return (1u << panel.btn[B_ENV]) | (1u << panel.btn[B_SCL]) |
           (cur_page()->graph == GR_ROLL ? 1u << panel.btn[B_EDIT] : 0u);
}

/* An EDIT chord is not a delete tap. Remember it across page/track changes
 * and through release-frame encoder detents, just like undo/redo chords. */
static void step_edit_combo(void)
{
    ui.step_used |= (uint16_t)(ui.step_mods & (1u << panel.btn[B_EDIT]));
    if (ui.edit_t0) ui.edit_t0 |= 2u;
}

static void step_length_edit(int32_t delta)
{
    if (cur_page()->graph == GR_ROLL && notes_selected(TSEL) < RECORD_MAX) { notes_event_edit(2, delta); return; }
    uint32_t at, n = 0;
    fm1_irq_off();
    at = cur_page()->graph == GR_ROLL ? notes_manual_start(TSEL) : step_note_start(TSEL, ui.cursor);
    if (at < NSTEP)
        n = step_note_resize(TSEL, at, (int32_t)step_note_length(TSEL, at) + delta);
    fm1_irq_on();
    if (n) {
        char b[8];
        fmt_int(b, (int32_t)n);
        ui_say("LEN ", b);
    } else {
        ui_message("SELECT A NOTE");
    }
    ui.force = 1;
}

static void step_move_edit(int32_t delta)
{
    if(bulk.on || ui.note_move || ui.note_copy || (ui.step_mods&(1u<<panel.btn[B_ENV]))) {
        note_move_snapped(delta,RECORD_UNIT/4u,ui.note_copy);ui.note_copy=0;return;
    }
    if (cur_page()->graph == GR_ROLL && notes_selected(TSEL) < RECORD_MAX) { notes_event_edit(0, delta); return; }
    uint32_t at,to;fm1_irq_off();at=cur_page()->graph==GR_ROLL?notes_manual_start(TSEL):step_note_start(TSEL,ui.cursor);
    to=step_note_move(TSEL,at,delta);fm1_irq_on();
    if(to<NSTEP){uint8_t entry=ui.entry_open;cursor_set((int32_t)to);ui.entry_open=entry;ui_message(to==at?"NEXT NOTE":"NOTE MOVED");}
    else ui_message("SELECT A NOTE");ui.force=1;
}

/* Edit one event atomically; neighbours and original fractional timing survive. */
static void notes_event_edit(uint32_t slot, int32_t delta)
{
    if (chain_busy()) { ui_message("STOP TO EDIT"); return; }
    if (live_rec_sel()) { ui_message("STOP RECORDING"); return; }
    step_history_end(); step_history_finish();
    fm1_irq_off();
    step_history_sync_locked();
    uint32_t i = notes_selected(TSEL);
    if (i >= RECORD_MAX) { fm1_irq_on(); return; }
    recorded_note_t before = recording_snapshot(i), after;
    note_assign(&after,&before);
    uint32_t oldview = recording_view(TSEL, &before);
    if (slot == 0u) {
        uint32_t len = step_pattern_len(TSEL);
        int32_t actual = ((int32_t)(before.step & 63u) + delta) % (int32_t)len;
        if (actual < 0) actual += len;
        uint32_t view = (actual + ((before.step & 64u) != 0u)) % len;
        if (notes_manual_occupied(TSEL, view)) {
            fm1_irq_on(); ui_message("STEP OCCUPIED"); return;
        }
        after.step = (uint8_t)(actual | (before.step & 64u) | (!view && actual ? 128u : 0u));
    } else if (slot == 1u) {
        if(drum_track(TSEL))after.pitch=(int8_t)clamp(before.pitch+delta,-24,24);
        else after.note=(uint8_t)pitch_turn(before.note,delta);
    }
    else if (slot == 2u || slot == 4u) {
        int32_t duration = (int32_t)before.duration * (1u << REC_EXP(before));
        uint32_t quantum=slot==4u?RECORD_UNIT/16u:RECORD_UNIT/4u;
        duration=clamp(note_snap(duration,delta,quantum),(int32_t)quantum,128*RECORD_UNIT);
        uint32_t exp=0;while(duration>65535&&exp<7u){duration>>=1;exp++;}
        after.duration=(uint16_t)duration;REC_SET_EXP(after,exp);
        if(drum_track(TSEL))REC_SET_HITLEN(after,1u);
    } else after.vel = (uint8_t)clamp((int32_t)before.vel + delta, 1, 127);
    if (!memcmp(&before, &after, sizeof before)) { fm1_irq_on(); return; }
    step_history.state[step_history_index()].selection = ui.note_pick;
    step_history.state[step_history_index()].cursor = ui.cursor;
    note_assign(&step_history.removed,&before); note_assign(&step_history.replacement,&after);
    step_history.removed_index = (uint16_t)i; step_history.has_removed = 1;
    recording_remove(TSEL, i); recording_restore_note(TSEL, i, after);
    uint32_t view = recording_view(TSEL, &after);
    TSEL->step[view].time = ST_NOTE; TSEL->step[view].flags |= SF_RECORDED;
    notes_rebuild(TSEL, oldview);
    if (view != oldview) notes_rebuild(TSEL, view);
    step_history.recording_gen = recording_generation;
    if (slot == 0u) cursor_set(after.step & 63u);
    ui.note_pick = (uint16_t)(i + 1u); note_assign(&ui.note_identity,&after);
    ui.note_generation = recording_generation;
    fm1_irq_on(); ui.force = 1;
    if (slot == 1u && settings_preview) notes_preview_start(1);   /* (KNOB 2: its new pitch) */
}

static void notes_delete_edit(void)
{
    if (chain_busy()) { ui_message("STOP TO EDIT"); return; }
    if (live_rec_sel()) { ui_message("STOP RECORDING"); return; }
    step_history_end();
    step_history_finish();
    fm1_irq_off();
    step_history_sync_locked(); /* a recorder ISR could have run since the frame's first sync */
    uint32_t i = notes_selected(TSEL);
    if (i >= RECORD_MAX) {
        fm1_irq_on();
        ui_message("NO NOTE PICKED");
        return;
    }
    /* One event delta per history entry keeps undo bounded without copying
     * all 1,024 events for each of the eight edits. */
    step_history.state[step_history_index()].selection = ui.note_pick;
    step_history.state[step_history_index()].cursor = ui.cursor;
    step_history.removed = recording_snapshot(i);
    step_history.removed_index = (uint16_t)i;
    step_history.has_removed = 1;
    memset(&step_history.replacement, 0, sizeof step_history.replacement);
    uint32_t view = recording_view(TSEL, &recording[i]);
    notes_cycle(1);
    recording_remove(TSEL, i);
    notes_rebuild(TSEL, view);
    step_history.recording_gen = recording_generation; /* accept only this protected UI mutation */
    ui.note_generation = recording_generation;
    if (ui.note_pick == i + 1u) ui.note_pick = 0;
    notes_selected(TSEL);
    fm1_irq_on();
    ui_message("NOTE DELETED");
    ui.force = 1;
}

static void step_delete_edit(void)
{
    if(cur_page()->graph==GR_ROLL&&bulk.on){notes_bulk_delete();return;}
    if (cur_page()->graph == GR_ROLL && notes_selected(TSEL) < RECORD_MAX) { notes_delete_edit(); return; }
    if (cur_page()->graph == GR_ROLL) {
        uint32_t start = notes_manual_start(TSEL);
        if (start < NSTEP && TSEL->step[start].n > 1u) {
            fm1_irq_off();
            step_t *st = &TSEL->step[start];
            uint32_t j = notes_manual_slot(st);
            for (; j + 1u < st->n; j++) st->note[j] = st->note[j + 1u];
            st->n--; ui.note_slot = 0; fm1_irq_on(); ui_message("NOTE DELETED"); return;
        }
        if (TSEL->step[ui.cursor].flags & SF_RECORDED) { ui_message("SELECT A NOTE"); return; }
    }
    uint32_t at;
    step_history_end();                              /* deletion is separate from a held entry */
    step_history_finish();
    fm1_irq_off();
    at = step_note_start(TSEL, ui.cursor);
    step_delete(TSEL, ui.cursor);
    fm1_irq_on();
    cursor_set((int32_t)(at < NSTEP ? at : ui.cursor) + (ui.cursor_dir < 0 ? -1 : 1));   /* (on the way KNOB 1 went) */
    ui_message(at < NSTEP ? "NOTE CLEARED" : "STEP CLEARED");
}

/* the cursor step takes notes n[0..cnt) (a key's chord, or what a MIDI note played): the first of an entry starts
 * the step afresh. MONO / LEGATO / UNISON (not a kit): one note, the first */
static void seq_entry_notes(const uint8_t *n, uint32_t cnt)
{
    track_t *t = TSEL;
    step_t *st = &t->step[ui.cursor];
    uint32_t i, j;
    if (!cnt)
        return;
    if (!ui.entry_open) {
        step_history.cursor_before = ui.cursor;
        ui.entry_open = 1;
        if (!settings_chord_add) st->n = 0;
        st->flags &= (uint8_t)~SF_RECORDED;
        st->time = ST_NOTE;
    }
    if (t->p[P_VOICE] && !ENGINES[t->engine]->oneshot) {   /* (drums: hits stack as a chord) */
        st->note[0] = n[0];
        st->n = 1;
    } else {
        for (i = 0; i < cnt; i++) {
            for (j = 0; j < st->n && st->note[j] != n[i]; j++)
                ;
            if (j < st->n && settings_chord_add) {
                for(uint32_t k=j+1;k<st->n;k++)st->note[k-1]=st->note[k]; st->n--;
            } else if (j == st->n) {
                if(st->n<4u)st->note[st->n++]=n[i]; else ui_message("CHORD FULL");
            }
        }
    }
}

/* Complete entry after knobs, so the final SELECT detent still edits the note being released. */
static void seq_entry_finish(void)
{
    uint32_t held = fm1_in.notes & ~kb_layer, k;
    for (k = 0; k < 27u; k++)
        if ((held >> k) & 1u && kb_map(TSEL, k) == KB_SILENT)
            held &= ~(1u << k);
    if (ui.entry_open && !held && !step_midi_held) {
        uint32_t n = step_note_length(TSEL, ui.cursor);
        if(settings_chord_add)ui.entry_open=0; else cursor_set(ui.cursor + (n ? n : 1u));
        step_history_end();                          /* two MIDI taps in one UI frame remain separate edits */
    }
}

static void seq_midi_events(int accept)
{
    if (!accept) {
        seq_midi_reset();
        return;
    }
    if (step_midi_overflow) {
        seq_midi_reset();
        if (accept && ui.entry_open) {
            ui.entry_open = 0;
            ui_message("MIDI INPUT BUSY");
        }
        return;
    }
    while (step_midi_r != step_midi_w) {
        uint32_t e;
        RING_PUBLISH();
        e = step_midi_q[step_midi_r % STEP_MIDI_Q];
        step_midi_r++;
        if (!accept || ((e >> 8) & 3u) != song.sel)
            continue;
        uint32_t ch = (e >> 12) & 15u, src = (e >> 16) & 127u, bit = 1u << (src % 32u);
        uint32_t *keys = &step_midi_keys[ch][src / 32u];
        if (e & (1u << 11)) {                            /* all off */
            step_midi_held = 0;
            memset(step_midi_keys, 0, sizeof step_midi_keys);
            seq_entry_finish();
        } else if (e & (1u << 10)) {
            if (!step_midi_held)
                seq_entry_finish();                  /* another tap starts a separate entry, even in one frame */
            uint8_t note = (uint8_t)(e & 127u);
            if (!(*keys & bit))
                step_midi_held++;
            *keys |= bit;
            seq_entry_notes(&note, 1);
            last_note = note;
        } else if (*keys & bit) {
            *keys &= ~bit;
            step_midi_held--;
        }
    }
}

/* the keys pressed together (POLY: up to 4, MONO: the first) and the MIDI notes held become the cursor step; SELECT
 * sets its length while they are held; when the last is let go the cursor moves past the note */
static void seq_entry(uint32_t pressed)
{
    track_t *t = TSEL;
    uint32_t k;
    for (k = 0; k < 27u; k++) {
        uint8_t ch[CHORD_MAX];
        int32_t r;
        uint16_t mask;
        uint32_t note;
        if (!((pressed >> k) & 1u))
            continue;
        note = kb_map(t, k);
        if (note == KB_SILENT)
            continue;
        seq_entry_notes(ch, chord_make(t, note, ch, &r, &mask));   /* (CHRD OFF, a kit: the note alone) */
        last_note = (uint8_t)note;
    }
    seq_midi_events(1);
}

/* HOME / REC / SAVE / EDIT: tap on release, hold 0.7 s fires once. t0 = press time | 1,
 * bit 1 = fired (or swallowed: then the release is no tap either) */
enum { BT_NONE, BT_TAP, BT_HOLD };
static uint32_t btn_hold(uint32_t *t0, uint32_t label, uint32_t now, int hold_ok)
{
    uint32_t tap;
    if ((fm1_in.buttons >> panel.btn[label]) & 1u) {
        if (!*t0)
            *t0 = (now | 1u) & ~2u;
        else if (hold_ok && !(*t0 & 2u) && now - (*t0 & ~3u) > OCT_HOLD_MS * 1000u * FM1_TICKS_PER_US) {
            *t0 |= 2u;
            return BT_HOLD;
        }
        return BT_NONE;
    }
    tap = *t0 && !(*t0 & 2u);
    *t0 = 0;
    return tap ? BT_TAP : BT_NONE;
}

/* the quick layers: ui_layer.c (included after this file) */
static void layer_masks(void);
static void layer_lock_input(uint32_t pressed);
static void layer_arm(uint32_t pressed, uint32_t now);
static uint32_t layer_held(void);
static uint32_t layer_gesture(uint32_t now, uint32_t combo);
static void layer_show(void);
static void layer_tap(uint32_t l);
static void layer_keys(uint32_t keys);
static void layer_knob(uint32_t k, int32_t s);
static int layer_play(void);
static int layer_set_open(void);
static uint32_t layer_oct(uint32_t pressed, uint32_t oct);
static int layer_allowed(void);
static uint32_t ly_bit(uint32_t l);
static void bpm_turn(int32_t s);
static void glo_preset_turn(int32_t s);

/* a page button let go (they act on release; a layer's own button: layer_gesture) */
static void page_tap(uint32_t b)
{
    uint32_t f;
    if (b == B_EDIT && ui.erase_gesture) return;
    if (b == B_EDIT && smap.on) {                       /* the map open: EDIT closes it */
        smap_close();
        return;
    }
    /* (EDIT, as every group's button: its pages, again the next one. Its old page actions are on the sheets now:
     * the map on the SOUND sheet, Clear hit / Delete note on the hit's or note's, Rename on the slot's; Theo
     * 2026-11-26) */
    for (f = FAM_HOME + 1u; f < FAM_COUNT; f++)       /* (GLO: FAM_GLO before FAM_TRK; ARP: its lane, open_family) */
        if (FAM_BTN[f] == b) {
            open_family(f);
            return;
        }
}

/* messages of things that happened elsewhere (a load, the editor, MIDI in): after this frame's own */
static void ui_notices(void)
{
    static uint32_t midi_t, midi_last;
    if (ui.msg_t && str_eq(ui.msg, "WAIT FOR LOOP") && !(song.rec_wait & (1u << song.sel)))
        ui_message(rec_on(TSEL) ? "RECORDING" : "REC OFF");
    if (motion_full) { motion_full = 0; ui_message("MOTION FULL"); }
    if (et_swapped) {                                   /* (ENTRIES ORDER swapped: "T2 NOW AUTO") */
        char m[8] = "T1 NOW ";
        m[1] = (char)('0' + et_swapped);
        ui_say(m, ET_ORDER_NAME[tessera.et_order[(et_swapped - 1u) % TESSERA_TRACKS] % ET_ORDERS]);
        et_swapped = 0;
    }
    if (recording_quant_blocked) { recording_quant_blocked = 0; ui_message("QNT STEP TAKEN"); }
    if (midi_hint) {                                    /* MIDI notes into a track that is not selected */
        uint32_t h = midi_hint;
        midi_hint = 0;
        if (!ui.msg_t && (h != midi_last || fm1_ms - midi_t > 4000u)) {
            char b[4] = {'T', (char)('0' + h), 0, 0};
            ui_say("MIDI IN -> ", b);
            midi_last = h;
            midi_t = fm1_ms;
        }
    }
}

/* SELECT or KNOB 1 turned on STEP with ENV held: the cursor's note longer / shorter; SCL held: it moves (ties, chord,
 * velocity and all); a key or MIDI note held while entering: its length. 0: none of them held (the turn is the
 * cursor's or the pages') */
static int step_gesture(int32_t s)
{
    uint32_t env = 1u << panel.btn[B_ENV], scl = 1u << panel.btn[B_SCL];
    if (!step_modifier_context() || !((ui.step_mods & (env | scl)) || ui.entry_open))
        return 0;
    ui.step_used |= (uint16_t)(ui.step_mods & (env | scl));
    if (chain_busy()) {
        ui_message("STOP TO EDIT");
    } else if (ui.step_mods & scl) {
        ui.step_move = 1;
        step_move_edit(s);
    } else if (ui.step_mods & env) {
        ui.step_move = 1;
        step_length_edit(s);
    } else {
        step_length_edit(s);
    }
    ui.force = 1;
    return 1;
}

/* Capture one erase gesture and publish its scope to the audio sequencer. */
static void seq_erase_update(uint32_t pressed)
{
    uint32_t ed = 1u << panel.btn[B_EDIT], rec = 1u << panel.btn[B_REC];
    int context = !ui.home && cur_page()->graph == GR_ROLL && !ui.menu && !ui.confirm &&
                  !name_on() && !ui.ly && live_rec_sel() && !chain_busy();
    if ((pressed & ed) && context) {
        ui.erase_gesture = 1;
        ui.erase_owner = (uint8_t)(recording_owner(TSEL) + 1u);
        ui.erase_generation = TSEL->pattern_gen;
        ui.erase_transport = seq_erase_transport;
        fm1_irq_off();
        seq_erase_seen[song.sel] = 0;
        fm1_irq_on();
    }
    if (ui.erase_gesture) {
        ui.step_used |= (uint16_t)ed; /* release is never an additional delete tap */
        if (!context || ui.erase_owner != recording_owner(TSEL) + 1u || ui.erase_generation != TSEL->pattern_gen || ui.erase_transport != seq_erase_transport)
            ui.erase_owner = 0;
    }
    uint32_t request = ui.erase_owner && context && (fm1_in.buttons & ed) ?
        0x80000000u | ((ed | rec) << 16) | (ui.erase_owner - 1u) : 0u;
    fm1_irq_off();
    seq_erase_button = (uint16_t)ed;
    seq_erase_generation = ui.erase_generation;
    seq_erase_request = request;
    fm1_irq_on();
    if (!(fm1_in.buttons & ed)) { ui.erase_gesture = ui.erase_owner = 0; }
}

/* KNOB k turned s on the page shown: what it edits there, its card hot */
#ifdef ANN_VER
static void sp_turn(uint32_t k);                       /* ui_speak.c */
#endif
#if TESS_CH_NOTES
/* CHORDS: KNOB 1 the chord (past the last: "+"), 2 its root, 3 its type (either on "+": a chord added), 4 the length
 * (right: a chord added; left: the last one gone) */
static void ch_cards_knob(uint32_t slot, int32_t s)
{
    uint32_t tr = song.sel, n = gen_chord_ulen(&tessera.chord[tr]), at = ch_card_at();
    int32_t d = s > 0 ? 1 : -1;
    if (slot == 0u) {
        ch_card_cur = (uint8_t)clamp((int32_t)at + d, 0, (int32_t)(n < GEN_CH_USER_N ? n : n - 1u));
    } else if (slot == 3u) {
        if (d > 0 && !tessera_chord_card(tr, 0, TESS_CC_ADD, 0)) ui_message("USER FULL: 8");
        else if (d < 0) tessera_chord_card(tr, n - 1u, TESS_CC_DEL, 0);
        ch_card_cur = (uint8_t)at;
    } else if (at == n) {
        tessera_chord_card(tr, 0, TESS_CC_ADD, 0);
        ch_card_cur = (uint8_t)at;
    } else {
        tessera_chord_card(tr, at, slot == 1u ? TESS_CC_ROOT : TESS_CC_TYPE, d);
        ch_card_cur = (uint8_t)at;
    }
}
/* STEPS: KNOB 1 the step, 2 its transpose, 3 the length, 4 semitones or scale degrees; 8 tracks, OCT- held: 2 the
 * step's chord type, 3 its inversion */
static void ch_steps_knob(uint32_t slot, int32_t s)
{
    uint32_t tr = song.sel, at = ch_step_at();
    int32_t d = s > 0 ? 1 : -1;
    if (slot == 0u) ch_step_cur = (uint8_t)clamp((int32_t)at + d, 0, (int32_t)ch_steps_len() - 1);
#if TESS_CH_SQ
    else if (chs_layer_on()) {                          /* (OCT- held: KNOB 2 the step's TYPE, 3 its INV) */
        if (slot == 1u || slot == 2u) tessera_chord_sq(tr, at, slot == 2u, d);
        oct_eat |= 2u;
        ui.oct_t0 |= 2u;
        oct_deferred = 0;
    }
#endif
    else if (slot == 1u) tessera_chord_step(tr, at, d);
    else if (slot == 2u) tessera_param_set(tr, TX_CH_SLEN, (int32_t)ch_steps_len() + d);
    else tessera_param_set(tr, TX_CH_ODEG, d > 0);
}
#endif

/* knob k on one of Tessera's own pages (their values kept by tessera.c, not a page_desc): no picker, the value hot */
static int tess_knob(const page_t *pg, uint32_t k)
{
    uint8_t g = pg->graph;
    return g == GR_EVOLVE || g == GR_FORM || g == GR_TWEAK || g == GR_TWEAK2 || g == GR_ORGANIC || g == GR_MATRIX ||
           g == GR_TIMING || g == GR_ENERGY || g == GR_MIDICH || g == GR_CHAIN || g == GR_ENTRIES || g == GR_PIECE ||
           (CORE_TRACKS > 4 && g == GR_MOVES) || (TESS_INPUT && g == GR_INPUT) || (TESS_STAGES && g == GR_STAGES) || (TESS_BREATH && g == GR_BREATH) ||
           g == GR_LAND || g == GR_PERF || g == GR_KEYLINK || (TESS_MAP && g == GR_MAP) || (g == GR_NOTELEN && k < 3u) ||
#if TESS_CH_NOTES
           g == GR_CHCARDS || g == GR_CHSTEPS ||
#endif
           (song.sel < TESSERA_TRACKS && g == GR_STEPS && pg->fam == FAM_GEN && (k == 0u || tessera.mode[song.sel] != TESS_ENG_OFF));
}
static void page_knob(uint32_t k, int32_t s)
{
    const page_t *pg = cur_page();
    int16_t *hv;
#ifdef ANN_VER
    sp_turn(k);                                         /* (the screen reader says it once it is still) */
#endif
    if (!pop.on && help_knob(k, s))                    /* ARP held: the knob's help, the value left (ui_help.c) */
        return;
    if (!pop.on && msc_knob(k, s))                     /* FX held: the knob's mod amount, the value left (ui_modsc.c) */
        return;
    if (mlearn_on && !pop.on)                          /* MIDI LEARN: this knob's parameter waits for a CC (ui_learn.c) */
        mlearn_take(k);
    if ((ui.home || pg->scope == SC_STEP || pg->scope == SC_TRK || ((pg->scope==SC_DRUM || pg->scope==SC_DRUMHIT) && pg->id[k]!=255) || page_desc(pg, k, &hv) ||
        (pg->graph == GR_USER && k == 0u)
        || pg->graph == GR_SONG || pg->graph == GR_PATGRID || pg->graph == GR_SCALE_PICKER || (scale_settings_page(pg) && k == 1u)
        || (pg->graph == GR_SLICES && k < 2u) || tess_knob(pg, k))   /* (not an empty column; Tessera's own pages'
                                                         * values invert as the rest do) */
        && !(pg->scope == SC_GLOBAL && pg->id[k] < G_COUNT && GP[pg->id[k]].min == GP[pg->id[k]].max)) {   /* a
         * fixed-range global (SYSTEM's CPU: a meter, nothing to set, ui_help.c) is not a knob to invert */
        ui.hot_col = (uint8_t)k;
        ui.hot_t = 40;
        ui.hot_ms = (uint16_t)fm1_ms;
    }
    if (list_on()) {                                    /* a list page: KNOB 1 the row, KNOB 2 its value (ui_list.c) */
        list_knob(k, s);
        return;
    }
    if (slot_kind()) {                                  /* a slot page: KNOB 1 / 2 the slot (ui_slots.c) */
        if (k < 2u)
            edit_param(0, s);
        return;
    }
    if (motion_page()) {                                /* MOTION: KNOB 2 the lane, KNOB 1 Play (ui_motion.c) */
        motion_knob(k, s);
        return;
    }
    momentary_take(k);
    if (ui.home) {                                      /* Stage: the selected track's engine's four, as its pages; they
                                                         * drop in */
        stage_knob_touch();
#if TESSERA_MIDI_ONLY
        if (tmk_what(TSEL, k) >= TMK_GENA && tmk_what(TSEL, k) < TMK_GATE) {   /* a GEN knob: GEN's KNOB 2..4, as
                                                         * on its page */
            uint32_t g = tmk_what(TSEL, k) - TMK_GENA;
            uint8_t page = ui.page;
            ui.home = 0;
            ui.page = (uint8_t)tm_gen_page();
            edit_param(1u + g, s);
            ui.page = page;
            ui.home = 1;
            return;
        }
#endif
        page_over = stage_page();
        edit_param(k, s);
        page_over = 0;
    } else {
        edit_param(k, s);
        if (arp2_on() || midiin2_on()) oct_eat |= 1u;   /* (ARP, MIDI IN, OCT- held: its release is no Back) */
        pg = cur_page();
        if (!tess_knob(pg, k))                          /* (Tessera's own pages: no picker) */
            pick_touch(k);                              /* a name from a long list: its picker (ui_popup.c) */
    }
}

/* CHORD USER with OCT- held on GEN: each key pressed the next chord, its root the key's note (rounded down to the
 * scale: tessera.c); the first key of a hold starts a new progression. Silent (keys_mode); OCT-'s release then does
 * nothing else */
static uint8_t ch_user_first = 1;
static void chord_user_keys(uint32_t pressed)
{
    for (uint32_t k = 0; k < 27u; k++) {
        uint32_t n;
        char m[16];
        if (!((pressed >> k) & 1u)) continue;
        n = tessera_chord_user_key(song.sel, 53u + k, ch_user_first);
        ch_user_first = 0;
        oct_eat |= 1u;
        if (!n) {
            ui_message("USER FULL: 8");
        } else {
            str_cpy(m, "USER: ", sizeof m);
            fmt_int(m + 6, (int32_t)n);
            str_cpy(m + str_len(m), n == 1u ? " CHORD" : " CHORDS", sizeof m - str_len(m));
            ui_message(m);
        }
        ui.force = 1;
    }
}

/* GRIDS, OCT- held on GEN: a black key picks the fourth part's sound, the drum grid's lane of that key (TOM, CLAP, OPEN
 * HAT, RIM, BELL; the kick, snare and closed hat are the other three parts) */
#if TESS_DLANES
/* SEQ > LANE, LANE+: black key 1..8 picks lane 1..8 (the grid's too: ui.lane), white key 1..4 the extra pad X1..X4
 * (tessera.dx; Tessera MIDI's), said by its name */
static void dl_keys(uint32_t pressed)
{
    uint8_t *sel = &tessera.dl_sel[song.sel % TESSERA_TRACKS];
    for (uint32_t k = 0; k < 27u; k++) {
        if (!(pressed >> k & 1u)) continue;
        if (key_black(k) && key_place(k) < NLANE) {
            ui.lane = (uint8_t)key_place(k);
            *sel = (uint8_t)(ui.lane % TESS_DL_N);
            if (song.sel < TESSERA_TRACKS && tessera.mode[song.sel] == TESS_ENG_GRIDS) {   /* (ATLAS: which part plays
                                                                                          * it: "TOM: ATLAS P4") */
                static const char *const PART[GEN_GRIDS_PARTS] = {"KICK", "SNARE", "HAT", "P4"};
                char m[24];
                uint32_t parts = tessera_grids_lane_parts(song.sel, ui.lane), p, n = 0;
                str_cpy(m, drum_lane_name(TSEL, ui.lane), sizeof m);
                str_cpy(m + str_len(m), parts ? ": ATLAS " : ": NOT ATLAS'S", sizeof m - str_len(m));
                for (p = 0; p < GEN_GRIDS_PARTS; p++)
                    if (parts >> p & 1u) {
                        if (n++) str_cpy(m + str_len(m), "+", sizeof m - str_len(m));
                        str_cpy(m + str_len(m), PART[p], sizeof m - str_len(m));
                    }
                if ((parts & 8u) && !tessera.grids[song.sel].toms) str_cpy(m + str_len(m), " OFF", sizeof m - str_len(m));
                ui_message(m);
            } else
                ui_message(drum_lane_name(TSEL, ui.lane));
            ui.force = 1;
        }
#if TESSERA_MIDI_ONLY
        else if (!key_black(k) && key_place(k) < TESS_DX_N) {
            char m[8] = "EXTRA ";
            m[6] = (char)('1' + key_place(k));
            *sel = (uint8_t)(TESS_DL_N + key_place(k));
            ui_message(m);
            ui.force = 1;
        }
#endif
    }
}
#endif
#if TESSERA_MIDI_ONLY
/* GLO > SCENES: white key n jumps to scene n at once: XFADE to B's end if it is B, else to A's with n A (a scene not
 * stored yet takes the knobs as they are: scene.c) */
static void sc_keys(uint32_t pressed)
{
    for (uint32_t k = 0; k < 27u; k++) {
        char m[8] = "SCENE ";
        uint32_t n = key_place(k);
        if (!(pressed >> k & 1u) || key_black(k) || n >= TESS_SC_N) continue;
        if (n == (tessera.sc_b ^ 1u) % TESS_SC_N) tessera.sc_x = 127;
        else tessera.sc_a = (uint8_t)n, tessera.sc_x = 0;
        m[6] = (char)('1' + n);
        ui_message(m);
        ui.force = 1;
    }
}
#else
#define sc_keys(p) ((void)(p))
#endif
#if TESSERA_TRACKS > 4
/* GLO > MOVES: white key n toggles bar n of the phrase, the selected track's, in the letter shown */
static void mv_keys(uint32_t pressed)
{
    for (uint32_t k = 0; k < 27u; k++) {
        uint32_t n = key_place(k), tr = song.sel;
        char m[24];
        if (mv_parts_on()) {                            /* (OCT- held, a drum track: its parts in the section shown) */
            if (!(pressed >> k & 1u) || key_black(k) || n >= entries_parts_n(tr)) continue;
            oct_eat |= 1u;                              /* (its release is no OCT-) */
            m[0] = (char)('A' + mv_let % 3u), m[1] = ':', m[2] = ' ', m[3] = 0;
            {
                int out = entries_part_toggle(mv_let % 3u, tr, n);
                str_cpy(m + 3, entries_part_name(tr, n), sizeof m - 3);
                str_cpy(m + str_len(m), out ? " OUT" : " IN", sizeof m - str_len(m));
            }
            ui_message(m);
            ui.force = 1;
            continue;
        }
        if (!(pressed >> k & 1u) || key_black(k) || n >= entries_moves_bars()) continue;
        m[0] = 'T', m[1] = (char)('1' + tr % 9u), m[2] = ' ', m[3] = (char)('A' + mv_let % 3u), m[4] = ' ';
        str_cpy(m + 5, "BAR ", sizeof m - 5);
        fmt_int(m + 9, (int32_t)n + 1);
        str_cpy(m + str_len(m), entries_bar_toggle(mv_let % 3u, tr, n) ? " OUT" : " IN", sizeof m - str_len(m));
        ui_message(m);
        ui.force = 1;
    }
}
#else
#define mv_keys(p) ((void)(p))
#endif
#if TESSERA_MIDI_ONLY
static void ep_keys(uint32_t pressed)
{
    for (uint32_t k = 0; k < 27u; k++) {
        uint32_t n = key_place(k), tr = song.sel;
        char m[24];
        if (!(pressed >> k & 1u) || key_black(k)) continue;
        oct_eat |= 1u;                                  /* (its release is no OCT-) */
        m[0] = (char)('A' + ep_let % 3u), m[1] = ':', m[2] = ' ', m[3] = 0;
        if (n >= 8u && n < 11u) {                       /* (white 9, 10, 11: the letter the keys set) */
            ep_let = (uint8_t)(n - 8u);
            str_cpy(m, "PARTS IN A", sizeof m);
            m[9] = (char)('A' + ep_let);
        } else if (n < entries_parts_n(tr)) {
            int out = entries_part_toggle(ep_let % 3u, tr, n);
            str_cpy(m + 3, entries_part_name(tr, n), sizeof m - 3);
            str_cpy(m + str_len(m), out ? " OUT" : " IN", sizeof m - str_len(m));
        } else {
            continue;
        }
        ui_message(m);
        ui.force = 1;
    }
}
#else
#define ep_keys(p) ((void)(p))
#endif
static void grids_part4_keys(uint32_t pressed)
{
    for (uint32_t k = 0; k < 27u; k++) {
        char m[20];
        if (!((pressed >> k) & 1u)) continue;
        oct_eat |= 1u;
        if (key_black(k) && key_place(k) < NLANE && tessera_grids_part4_note(song.sel, DRUM_LANE_NOTE[key_place(k)])) {
            str_cpy(m, "PART4: ", sizeof m);
            str_cpy(m + 7, tessera_grids_part4_name(song.sel), sizeof m - 7);
            ui_message(m);
        } else {
            ui_message("PART4: BLACK");
        }
        ui.force = 1;
    }
}

static int bulk_context(void)
{
    return !ui.home&&!ui.menu&&!ui.confirm&&!ui.layer&&!pop.on&&!name_on()&&!sx_import.count&&
        ((slot_kind()&&slot_kind()!=SK_PROJECT)||(cur_page()->graph==GR_ROLL&&!grid_on()));
}
static int bulk_jog(int32_t delta)
{
    if(!bulk_context()||!(fm1_in.buttons&(1u<<panel.btn[B_OCTUP])))return 0;
    uint32_t slots=slot_kind(),cur=slots?slot_cur(slots):ui.cursor;
    if(!bulk.on||bulk.on==2u){bulk.anchor=(uint16_t)cur;bulk.engine=(uint8_t)library_engine();bulk.track=song.sel;bulk.pattern=TSEL->pattern;bulk.generation=TSEL->pattern_gen;}
    bulk.on=1;uint32_t limit=slots?user_limit():step_pattern_len(TSEL);
    uint32_t to=(uint32_t)clamp((int32_t)cur+delta,0,(int32_t)limit-1);
    if(slots==SK_FM6)fm6_bslot=(uint8_t)to;else if(slots)ui.uslot=(uint8_t)to;else cursor_set((int32_t)to);
    bulk.end=(uint16_t)to;ui.bulk_hold=0;oct_eat|=2u;ui.oct_t0|=2u;ui.force=1;ui_message(slots?"PRESETS PICKED":"Moving..");return 1;
}
static void notes_bulk_copy(void){note_copy_arm();}
static const sheet_row_t SHEET_NOTE_BULK[]={{"Move: KNOB 1",0,0,note_move_arm,0},{"Copy: KNOB 1",0,0,notes_bulk_copy,0},{"Quantize",nt_quantize_v,nt_quantize_grid,nt_quantize,0},{"Delete selected",0,0,notes_bulk_delete,0},{"Clear selection",0,0,bulk_clear,0}};
static void notes_bulk_sheet_open(void){sheet_open("Selected notes","",SHEET_NOTE_BULK,NELEM(SHEET_NOTE_BULK));}

/* Confirmed writes are infrequent; keep their dispatch out of every input frame. */
static void ui_confirm_accept(void)
{
    uint32_t kind = ui.confirm;
    ui.confirm = 0;
    ui.force = 1;
    if(kind==CF_OLD_SETTINGS){settings_old_accept();settings_save();
#if MELODEE_USB_HOST && TESSERA_MIDI_ONLY
    } else if (kind == CF_USB_HOST) {                  /* USB HOST? at start: yes (uh_task switches the port) */
        uh.want = 1;
#endif
    } else if(kind==CF_OLD_TEMPLATE){settings_old_accept();template_save();
#if !TESSERA_MIDI_ONLY                                  /* (Tessera MIDI: no presets, ui_slots.c slot_kind) */
    } else if(kind==CF_IMPORT){preset_old_allow(1);sysex_commit();preset_old_allow(0);
    } else if(kind==CF_BULK_ERASE){bulk_erase();
#endif
    } else if (kind == CF_OVR_PROJ) {                  /* overwrite: the NAME screen writes it */
        name_open(NK_PROJ_SAVE, ui.confirm_trk & 3u);
#if !TESSERA_MIDI_ONLY
    } else if (kind == CF_OVR_USER) {
        name_open(NK_USER_SAVE, ui.confirm_trk);
    } else if (kind == CF_ERASE_USER) {
        user_ui_named(1u, ui.confirm_trk, 0);
#endif
    } else if (kind == CF_ERASE_PROJ) {
        project_erase(ui.confirm_trk & 3u);
    } else if (kind == CF_CLEAR_MOTION) {
        track_t *t = &trk[ui.confirm_trk % NTRK];
        if (!chain_busy()) { load_begin(t, UNDO_PAT); motion_clear(t); load_end(t); ui_message("MOTION CLEARED"); }
    } else if (kind == CF_DEL_ROW) {
        uint32_t r = ui.confirm_trk;
        if (!chain_busy() && r < chain_config.count) {
            for (; r + 1u < chain_config.count; r++) {
                chain_config.row[r] = chain_config.row[r + 1u];
                memcpy(chain_patterns[r], chain_patterns[r + 1u], NTRK);
            }
            chain_config.count--;
            if (ui.song_row > chain_config.count) ui.song_row = chain_config.count;
            ui_message("ROW DELETED");
        }
    } else if (kind == CF_TAKE_JAM) {
        jam_take();
    } else if (kind == CF_PRINT) {
        if (ui.confirm_trk == song.sel) capture_take(1);
    } else if (kind == CF_NEW_SONG) {
        new_open();
    } else if (kind == CF_CLEAR_SONG) {
        if (!chain_busy()) { chain_defaults(&chain_config); memset(chain_patterns, 0, sizeof chain_patterns); ui.song_row = 0; ui_message("SONG CLEARED"); }
    } else if (kind == CF_PASTE_PAT) {          /* PATTERNS' Copy to over a pattern in use */
        if (ui.ptc_on && ui.ptc_trk == ui.confirm_trk)
            ptc_paste(1);
    } else if (kind == CF_INIT_SOUND) {
        if (!chain_busy()) { sound_init_of(TSEL, TSEL->eng_req); ui_message(TESSERA_MIDI_ONLY ? "SETTINGS RESET" : "SOUND INIT"); }
    } else {
        track_t *t = &trk[ui.confirm_trk % NTRK];
        if(recording_head[recording_owner(t)]<RECORD_MAX){
            if(!note_clear_pattern(t))return;
        }else{
            load_begin(t, UNDO_PAT);
            track_defaults_steps(t);
            load_end(t);
        }
        t->nheld = 0;                           /* and the latched arp chord */
        t->arp_phys = 0;
        if (kind == CF_CLEAR_TRK) {
            char b[12] = "1 CLEARED";
            b[0] = (char)('1' + ui.confirm_trk);
            ui_say("TRACK ", b);
        } else {
            ui_message(kind == CF_DEL_PAT ? "PATTERN DELETED" : "PATTERN CLEARED");
        }
    }
}

#if MELODEE_USB_HOST && TESSERA_MIDI_ONLY
/* USB HOST? at start (Tessera MIDI; main.c, every loop): every boot is a USB device (usb_host.c), so a computer can
 * always update it. When no computer has taken the port UH_ASK_MS after the splash, it asks once whether to host the
 * USB gear instead: OCT+ turns USB HOST on, OCT- leaves it off. A computer arriving while it asks calls it off; past
 * UH_ASK_LATE (a menu or a dialog open all that time) it no longer asks. MENU > HOST ASK OFF: never */
#define UH_ASK_MS 3000u
#define UH_ASK_LATE 30000u
static uint8_t uh_ask;                                  /* 0 not started, 1 waiting, 2 asking, 3 done */
static uint32_t uh_ask_t0;
static void uh_boot_ask(uint32_t now)
{
    if (uh_ask == 3u)
        return;
    if (!uh_ask) {
        uh_ask = 1u;
        uh_ask_t0 = now;
    }
    if (usb.config || uh.want || settings_host_no || now - uh_ask_t0 > UH_ASK_LATE) {
        if (uh_ask == 2u && ui.confirm == CF_USB_HOST) {
            ui.confirm = 0;
            ui.force = 1;
        }
        uh_ask = 3u;
    } else if (uh_ask == 2u) {
        if (ui.confirm != CF_USB_HOST)
            uh_ask = 3u;                                /* answered */
    } else if (now - uh_ask_t0 >= UH_ASK_MS && !ui.menu && !ui.confirm && !ui.layer && !pop.on && !name_on() &&
               !new_on()) {
        confirm_open(CF_USB_HOST, 0);
        uh_ask = 2u;
    }
}
#endif

/* SIM CONTROL (panel.c sim; the menu turns it on while the simulator mirrors the panel, panel_out): the keys go quiet
 * (seq.c kb_remote) and every note playing stops; the UI takes no input but the knobs' turns, which PANEL sends on
 * (panel_enc). The screen shows how to take the panel back (ui_draw.c draw_sim) and stays on */
static void sim_enter(void)
{
    if (!panel_out)
        return;
    memset(&sim, 0, sizeof sim);
    sim.on = 1;
    kb_remote = 1;
    panic_req = (1u << NTRK) - 1u;                      /* (every track's notes off: seq.c) */
    menu_close();
    ui_message("SIM CONTROL ON");                       /* (the screen reader says it: the card is no page) */
}
static void sim_leave(void)
{
    sim.on = 0;
    kb_remote = 0;
    ui.force = 1;
    ui_message("PANEL BACK");
}
static int sim_input(void)                              /* ui_input, every pass: 1 = the pass is the simulator's */
{
    uint32_t k, pair = (1u << panel.btn[B_FX]) | (1u << panel.btn[B_GLO]);
    if (!sim.on)
        return 0;
    for (k = 0; k < NE; k++)
        (void)panel_enc(k);
    panel_moved = 0;
    scrn.idle = fm1_ms;
    if (scrn.st != SCR_ON)
        scr_wake();
    if (sim.on == 2) {                                  /* ended by FX + GLO: theirs until both are let go */
        if (!(fm1_in.buttons & pair))
            sim_leave();
    } else if (!panel_out) {                            /* the simulator gone (editor.c ed_panel) */
        sim_leave();
    } else if ((fm1_in.buttons & pair) != pair) {
        sim.t0 = 0;
    } else if (!sim.t0) {
        sim.t0 = fm1_ms | 1u;
    } else if (fm1_ms - sim.t0 >= SIM_EXIT_MS) {
        sim.on = 2;
    }
    return 1;
}

#if TESSERA_MIDI_ONLY
static void scene_tick(void);                           /* (scene.c) */
static uint32_t tm_stop_t0;                             /* PLAY's press that stopped the transport | 1, while held */
static void tm_panic(void) { midi_out_panic(); ui_message("ALL NOTES OFF"); }
#endif
static void ui_input(void)
{
    uint32_t pressed = fm1_input_edges(0), notes = fm1_input_note_edges(), now = fm1_ticks(), id, b, k;
    mlearn_poll();                                      /* (MIDI LEARN: a CC for the knob picked) */
    ovl_tick();                                         /* (MENU > OVERLOAD: the header's dots, ui.c) */
#if TESSERA_MIDI_ONLY
    scene_tick();                                       /* (GLO > SCENES: XFADE played, scene.c) */
#endif
    if (mlearn_end_key(pressed))                        /* (learning: OCT- ends it, nothing else) */
        pressed &= ~(1u << panel.btn[B_OCTDN]);
#if MLEARN_PLUS
    if (mlearn_clear_key(pressed)) {                    /* (a knob waits: OCT+ clears its CC, nothing else, held too) */
        pressed &= ~(1u << panel.btn[B_OCTUP]);
        ui.oct_t0 = now | 3u;
    }
#endif
    mlearn_show();
    if (boot_work.state) {
        for (k = 0; k < NE; k++) (void)panel_enc(k);
        panel_moved = 0;
        boot_work_input(pressed);
        return;
    }
    if (sim_input())
        return;
    if(ui.import_refresh){pop.on=0;brw.on=0;ui.import_refresh=0;ui.force=1;}
    cu_adopt();                                         /* (Tessera: MOD's routes into MODS, ui_cords.c) */
    if (scr_input(pressed, notes)) return;
    if (notes)
        browse_commit();                              /* a key played while browsing: hear the sound shown */
    browse_poll();
    layer_lock_input(pressed);
    if(momentary.active && (pressed&(1u<<panel.btn[B_OCTUP]))){
        momentary.active=momentary.count=momentary.native=0;pressed&=~(1u<<panel.btn[B_OCTUP]);ui_message("KEPT");
    }
#if TESS_HAS_POINTER
    if (ui.menu && !ui.confirm) {                       /* a page button over the menu: the menu goes, the press opens
                                                         * its page as anywhere else (the FM-1: swallowed, as before) */
        static const uint8_t PG[] = {B_FX, B_SCL, B_ENV, B_LFO, B_EDIT, B_GLO, B_SAVE, B_ARP, B_SEQ};
        uint32_t m = 0;
        for (k = 0; k < NELEM(PG); k++)
            m |= 1u << panel.btn[PG[k]];
        if (pressed & m)
            menu_leave();
    }
#endif
#if TESSERA_MIDI_ONLY
    if (tm_stop_t0) {                                   /* STOP (PLAY) held on 0.7 s: MIDI PANIC (midi_out.c) */
        if (!((fm1_in.buttons >> panel.btn[B_PLAY]) & 1u)) tm_stop_t0 = 0;
        else if (now - (tm_stop_t0 & ~1u) > OCT_HOLD_MS * 1000u * FM1_TICKS_PER_US) { tm_stop_t0 = 0; tm_panic(); }
    }
#endif
    uint32_t bank_notes = notes;
    uint32_t home = btn_hold(&ui.home_t0, B_HOME, now, 1);
    uint32_t rec = btn_hold(&ui.rec_t0, B_REC, now, !ui.menu && !ui.confirm && !name_on());   /* held: MIXER */
    uint32_t seq = btn_hold(&ui.seq_t0, B_SEQ, now, !ui.menu && !ui.confirm);
    uint32_t save = btn_hold(&ui.save_t0, B_SAVE, now, !ui.menu && !ui.confirm);
    uint32_t edit = btn_hold(&ui.edit_t0, B_EDIT, now, !ui.menu && !ui.confirm && !name_on() && !new_on() && !ui.ly);
    uint32_t octup = btn_hold(&ui.oct_t0, B_OCTUP, now, page_sheet() != 0u || oct_no_sheet());   /* held: the page's sheet */
    uint32_t oct;
    if (octup == BT_HOLD) {
        oct_eat |= 2u;                                  /* (its release is no OCT+) */
        oct_deferred = 0;
        if(bulk_context()){ui.bulk_hold=1;if(!slot_kind()&&!bulk.on)ui_message("PATTERN SHEET");}else if(page_sheet())page_sheet_open();else ui_message("NO SHEET");   /* (QUAD, CONSTELLATION on
                                                         * GEN: their layer; NOTES: the sheet named, a hold told from a tap) */
    } else if (octup == BT_TAP && oct_deferred) {
        song.octave += song.octave < 3 ? 1 : 0;         /* (OCT+ pressed on a page with a sheet: on release) */
        notes_oct_say();
    }
    if (octup != BT_NONE || !((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u))
        oct_deferred = 0;
#if TESSERA_MIDI_ONLY
    if (tmm.dn && !((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u)) {   /* HOME's OCT- let go, MASTER not turned */
        if (tmm.dn == 1u) {
            song.octave -= song.octave > -3 ? 1 : 0;
            notes_oct_say();
        }
        tmm.dn = 0;
    }
#endif
    {
        static uint8_t qc_was;                          /* a generator's OCT+ layer shown or gone: the cards again */
        uint8_t qc = (uint8_t)gen_layer_on();
        if (qc != qc_was) qc_was = qc, ui.force = 1;
    }
    if(ui.bulk_hold && !(fm1_in.buttons&(1u<<panel.btn[B_OCTUP]))){
        if(bulk_context()){if(bulk.on&&!slot_kind())notes_bulk_sheet_open();else if(!bulk.on)page_sheet_open();}ui.bulk_hold=0;
    }
    oct = oct_taps(pressed, oct_nav());
    if (ui.home || cur_page()->graph != GR_CORDS)       /* (off MODS: the scope's pin let go) */
        cu_pin = 0;
    uint32_t lay, knob_layer, combo = 0, lytap, lkeys;
    int32_t s, ks[4] = {0, 0, 0, 0};
    seq_erase_update(pressed);
    if (ui.erase_gesture || ui.ly || ui.menu || ui.confirm || name_on() || new_on()) {
        if (ui.edit_t0) ui.edit_t0 |= 2u;
        edit = BT_NONE;
    }
    if (step_modifier_context()) {
        ui.step_mods |= (uint16_t)(pressed & step_modifier_mask());
        uint32_t ed = 1u << panel.btn[B_EDIT];
        if ((ui.step_mods & ed) && ((pressed & ~ed) || notes || step_midi_r != step_midi_w)) step_edit_combo();
    } else {
        ui.step_mods = ui.step_used = ui.step_oct_used = ui.step_move = 0;
    }
    uint32_t ed = 1u << panel.btn[B_EDIT], octmask = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
    uint32_t edit_oct = !ui.ly && !ui.menu && !ui.confirm && !name_on() && !new_on() && (fm1_in.buttons & ed) &&
        (pressed & (ed | octmask)) ? fm1_in.buttons & octmask : 0u;
    if (edit_oct) {
        uint32_t dir = ((edit_oct >> panel.btn[B_OCTDN]) & 1u) | (((edit_oct >> panel.btn[B_OCTUP]) & 1u) << 1);
        step_edit_combo();
        edit = BT_NONE;
        ui.oct_t0 |= 2u;
        oct_deferred = 0;
        ui.step_oct_used |= (uint8_t)dir;
        oct_eat |= (uint8_t)dir;
        oct &= ~dir;
    }
    uint32_t env_oct = ui.home && !ui.ly && !ui.menu && !ui.confirm && !name_on() && !new_on() && !pop.on &&
        (fm1_in.buttons & (1u << panel.btn[B_ENV])) ? pressed & octmask : 0u;
    if (env_oct) {                                      /* ENV + OCT- / OCT+ on HOME: the track an octave down / up */
        uint32_t dir = ((env_oct >> panel.btn[B_OCTDN]) & 1u) | (((env_oct >> panel.btn[B_OCTUP]) & 1u) << 1);
        ui.oct_t0 |= 2u;                                /* (OCT+ then neither a tap nor the sheet) */
        oct_deferred = 0;
        oct_eat |= (uint8_t)dir;
        oct &= ~dir;
        env_oct_used = 1;
        track_oct_shift((fm1_in.buttons & octmask) == octmask ? 0 : dir & 2u ? 12 : -12);
    }
    oct = layer_oct(pressed, oct);                      /* (a SET layer's OCT-: put back) */
    layer_arm(pressed, now);
    layer_masks();                                      /* seq.c: keys pressed with a layer's button are its own */
    lay = layer_held();
    /* The armed layer owns the release frame too. Read each knob once: the scan ISR can publish another
     * detent after a take, which must wait for the next frame rather than edit the underlying page. */
    knob_layer = ui.ly && layer_allowed();
    if (knob_layer)
        for (k = 0; k < 4u; k++)
            ks[k] = panel_enc(EN_K1 + k);
    {   /* a key pressed with the button: a combo (its edge, or the ISR already took it); then not the grid's or a step's */
        static uint32_t kb_seen;
        lkeys = kb_layer & ~kb_seen;
        combo = lay && (notes || lkeys);
        kb_seen = kb_layer;
    }
    if (lay)
        lkeys |= notes & ~fm1_in.notes;                 /* (tapped and let go already) */
    notes &= ~kb_layer;
    if (knob_layer)
        for (k = 0; k < 4u; k++)
            if (ks[k]) combo = 1;
    if (knob_layer && ui.ly == LAYER_GLO && (s = panel_enc(EN_SELECT)) != 0) {   /* GLO + SELECT: the tempo, a combo */
        combo = 1;
        bpm_turn(s);
    }
    if (knob_layer && ui.ly == LAYER_GLO && !TESSERA_MIDI_ONLY && (s = panel_enc(EN_PRESET)) != 0) {   /* GLO + PRESETS: the
                                                         * sounds, a combo (Tessera MIDI: none) */
        combo = 1;
        glo_preset_turn(s);
    }
    if (lay) {                                          /* a layer's button held: keys, knobs and buttons are combos */
        combo |= (pressed & ~ly_bit(ui.ly)) != 0u;
        notes = 0;                                      /* (the keys are the layer's, not the grid's or a step's) */
        if (pressed & (1u << panel.btn[B_SAVE]))       /* no save, no page */
            ui.save_t0 |= 2u;
        if (pressed & (1u << panel.btn[B_HOME]))       /* no menu, no HOME */
            ui.home_t0 |= 2u;
        if (pressed & (1u << panel.btn[B_SEQ]))
            ui.seq_t0 |= 2u;
        s=panel_enc(EN_PRESET);
        panel_enc(EN_ALGO);                             /* (another track: OCT- puts back the layer's track only) */
    }
    lytap = layer_gesture(now, combo);
    layer_masks();
    layer_show();
    layer_keys(lkeys);
    for (k = 0; k < 4u; k++)
        if (lay && ks[k]) {
            layer_knob(k, ks[k]);
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
    song.grid = (uint8_t)keys_mode();                 /* (the menu, a dialog: the keys play again; NAME: silent) */
    kb_chrom = uscale_edit();
    if (!step_page() || drum_track(TSEL) || ui.menu || ui.confirm || name_on() || lay || live_rec_sel() || chain_busy())
        seq_midi_events(0);                         /* discard events during modal/layer input too */
    if (ui.seen_pattern_gen != TSEL->pattern_gen) {
        if (ui.seen_pattern_gen) { seq_midi_reset(); ui.entry_open = ui.step_move = ui.note_move = ui.note_copy = 0; cursor_set(0); ui.force = 1; if (song.playing) audition_request = 0; }
        ui.seen_pattern_gen = TSEL->pattern_gen;
    }
    if(bulk.on && (ui.home || slot_kind()==SK_PROJECT || bulk.track!=song.sel || bulk.pattern!=TSEL->pattern || bulk.engine!=library_engine() ||
       (!slot_kind() && (cur_page()->graph!=GR_ROLL || (bulk.on==1u?bulk.generation!=TSEL->pattern_gen:bulk.generation!=recording_generation)))))bulk_clear();
    step_history_sync();                                /* (seq_undo.c: a change from elsewhere: a fresh history) */
    if (home == BT_HOLD) {                              /* HOME held: open the menu, or leave it */
        if (ui.menu) {
        momentary_restore();
            menu_close();
        } else {
            ui.menu = 1;
            ui.menu_sel = 0;
            menu_cols = 0;                              /* (the list first: COLOR's sheet on KNOB 2) */
            ui.confirm = 0;                             /* (a clear dialog is cancelled, NAME too) */
            name_close();
            new_close();
            ui.force = 1;
            song.seq_mode = 0;
        }
    }
#if TESS_HAS_POINTER
    if (!ui.menu && !ui.home && !ui.home_t0 && home != BT_TAP && cur_page()->graph == GR_SETTINGS) {   /* SETUP's SETTINGS page: the menu's list (its */
        ui.menu = 1;                                    /* BACK: HOME, menu_close; a section or a tab: that page) */
        ui.menu_sel = 0;
        menu_cols = 0;
        ui.confirm = 0;
        name_close();
        new_close();
        ui.force = 1;
        song.seq_mode = 0;
    }
#endif
    if (ui.menu || ui.confirm || name_on()) {
        /* REC does nothing in the menu, a dialog or NAME (no transport start there) */
    } else if (chain_busy() && rec == BT_TAP) {
        ui_message("STOP TO RECORD");
    } else if (rec == BT_TAP) {
        rec_tap();
    } else if (rec == BT_HOLD) {
        if (!ui.home && cur_page()->graph == GR_SONG)    /* SONG: TAKE JAM (the jam's rows as the song) */
            ps_jam();
        else
            capture_take(0);
    }
#if TESS_HAS_POINTER
    if (ui.menu && home == BT_TAP) {                    /* (a mouse's front end: HOME tapped leaves the menu for HOME,
                                                         * however it opened) */
        momentary_restore();
        menu_close();
    }
#endif
    if (ui.menu) {
        momentary_restore();                                      /* HOME / SAVE / REC taps do nothing here */
        if (ui.save_t0)
            ui.save_t0 |= 2u;
        ui.pg_down = 0;
        if (!ui.home_t0)
            menu_input(oct);
        return;
    }
    if (name_on() && !ui.confirm) {                     /* NAME: the keys type, KNOB 1 / 2, OCT+ / OCT- (ui_name.c); */
        if (ui.save_t0)                                 /* SAVE does nothing */
            ui.save_t0 |= 2u;
        if (((pressed >> panel.btn[B_PLAY]) & 1u) && (song.playing || seq_counting() || chain_busy()) &&
            !nm_track())                                /* (a track's name: written playing, PLAY left alone) */
            transport_req = 2;                          /* PLAY stops a transport started meanwhile (MIDI Start, the
                                                         * editor) so the name can be saved; it never starts one */
        ui.pg_down = 0;
        name_input(notes, oct);
        return;
    }
    if (new_on() && !ui.confirm) {                      /* NEW SONG: its knobs, OCT+ / OCT-, HOME cancels (ui_new.c) */
        if (ui.save_t0)
            ui.save_t0 |= 2u;
        ui.pg_down = 0;
        new_input(oct, home == BT_TAP);
        return;
    }
    if (save == BT_HOLD && !ui.confirm) {
        qsave_chord();
        qsave_poll();
    } else if (save == BT_TAP && !ui.confirm)
        open_family(FAM_SAVE);
    if (!ui.confirm && !lay && (edit == BT_HOLD || edit_oct)) {
        uint32_t dir = ((edit_oct >> panel.btn[B_OCTDN]) & 1u) | (((edit_oct >> panel.btn[B_OCTUP]) & 1u) << 1);
        step_edit_combo();
        step_history_end();
        if (chain_busy()) ui_message("STOP TO UNDO");
        else if (dir == 3u) ui_message("ONE OCT AT ONCE");
        else if (edit_oct) {
            if (step_page()) {
                if (!step_history_apply(dir == 2u)) ui_message(dir == 2u ? "NOTHING TO REDO" : "NOTHING TO UNDO");
            } else undo_step(dir == 2u);
        } else if (!(step_page() && step_history_apply(0))) undo_swap();
    } else if (edit == BT_TAP && !(ui.step_mods & ed) && !ui.confirm &&
               pop.on != POP_SHEET && pop.on != POP_LIST) {
        page_tap(B_EDIT);
    }
    if (ui.confirm) {                                   /* OCT- cancels, OCT+ does it; nothing else reacts */
        if (oct & 2u) {
            ui_confirm_accept();
        } else if (oct & 1u) {
            ui.confirm = 0;
            ui.force = 1;
        }
        ui.pg_down = 0;
        enc_drop();
        return;
    }
    if (smap.on) {                                      /* the map: KNOB 1 / 2, OCT+ / OCT- (ui_sections.c); EDIT */
        int32_t k1 = panel_enc(EN_K1), k2 = panel_enc(EN_K2);   /* closes it too (page_tap) */
        smap_input(k1, k2, oct);
        if (lytap)
            layer_tap(lytap);
        for (id = 0; id < 14u; id++) {                  /* FX ENV LFO ARP pressed: their page when let go, below */
            uint32_t pb = panel_btn_of(id);
            if (((pressed >> id) & 1u) && !lay && (pb == B_FX || pb == B_ENV || pb == B_LFO || pb == B_ARP))
                ui.pg_down |= (uint16_t)(1u << id);
        }
        if (seq == BT_TAP || home == BT_TAP) {          /* SEQ, HOME: as from any page */
            smap_close();
            if (seq == BT_TAP) open_family(FAM_SEQ);
            else go_home();
        }
        b = ui.pg_down & ~fm1_in.buttons;
        ui.pg_down &= (uint16_t)~b;
        for (id = 0; b; id++, b >>= 1)
            if (b & 1u) {
                uint32_t pb = panel_btn_of(id);
                if (pb != B_EDIT) smap_close();         /* another page's button: the map closes, its page opens (as
                                                         * from any page; FM6's ENV and LFO pages are EDIT's too) */
                page_tap(pb);
            }
        if (smap.on) enc_drop_but(1u << EN_K1 | 1u << EN_K2);   /* (a click of theirs since: the next frame's) */
        else enc_drop();
        return;
    }
    if (pop.on == POP_SHEET || pop.on == POP_LIST) {   /* an action sheet, a value's list: KNOB 1 / 2, OCT+ / OCT-
                                                         * (ui_popup.c) */
        int32_t k1 = panel_enc(EN_K1), k2 = panel_enc(EN_K2);
        if (pop.on == POP_LIST) vlist_input(k1, oct);
        else sheet_input(k1, k2, oct);
        ui.pg_down = 0;
        if (pop.on) enc_drop_but(1u << EN_K1 | 1u << EN_K2);   /* (still open: a click of theirs since, the next frame's) */
        else enc_drop();
        step_history_end();                             /* (a note's sheet: its CHANCE, LENGTH, ... edits undo too) */
        return;
    }
    if (lytap)                                          /* a layer's button acts on release (held: the layer) */
        layer_tap(lytap);
    if (seq == BT_TAP) {                                /* (SEQ held: the pattern keys, never a page: Theo 2026-11-26) */
        open_family(FAM_SEQ);
    }
    if (home == BT_TAP) {                               /* HOME acts on release: a hold opens the menu */
#if TESSERA_MIDI_ONLY
        if (ui.home) {                                  /* Tessera MIDI, on HOME already: 1-4, 5-8 (the selected track's
                                                         * twin: T2, T6), then ALL, then 1-4 again */
            if (tm_all) {
                tm_all = 0;
                if (song.sel >= 4u) track_select(song.sel ^ 4u);
            } else if (song.sel >= 4u) {
                tm_all = 1;                             /* (the screen reader says ALL TRACKS: ui_speak.c) */
            } else {
                track_select(song.sel ^ 4u);
            }
            ui.force = 1;
        } else
#elif CORE_TRACKS > 4
        if (ui.home) {                                  /* the other 8-track builds (Cosmati, the Daisy), on HOME
                                                         * already: 1-4, 5-8 in turn (the selected track's twin), as
                                                         * Tessera MIDI without its ALL (TRACKS shows the eight:
                                                         * Theo 2026-12-10) */
            track_select(song.sel ^ 4u);
            ui.force = 1;
        } else
#endif
            go_home();
    }
    cursor_fix();                                       /* LEN may have changed (knob, editor, load) */
    if (step_page() && live_rec_sel() && !ui.step_mods) { /* armed: follow recording
                                                         * (not while ENV / SCL are held: a note edit) */
        uint32_t idx = !song.playing || TSEL->seq_pos == 0x7FFFFFFFu ? 0u : TSEL->seq_idx;
        if (ui.cursor != idx)
            cursor_set((int32_t)idx);
    }
    {   /* SAVE + REC: the quick save; EDIT + REC on NOTES: clear the pattern */
        uint32_t sv = 1u << panel.btn[B_SAVE], rc = 1u << panel.btn[B_REC], ed = 1u << panel.btn[B_EDIT];
        if (((pressed & rc) && (fm1_in.buttons & sv)) || ((pressed & sv) && (fm1_in.buttons & rc)))
            qsave_chord();
        qsave_poll();
        if (((pressed & rc) && (fm1_in.buttons & ed)) || ((pressed & ed) && (fm1_in.buttons & rc)))
            if (!ui.home && cur_page()->graph == GR_ROLL && !ui.menu && !ui.confirm && !name_on() && !pop.on)
                clear_chord();
    }
    for (id = 0; id < 14u; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        if ((ui.step_mods >> id) & 1u)
            continue;
        b = panel_btn_of(id);
        switch (b) {
        case B_PLAY:
            if ((fm1_in.buttons >> panel.btn[B_REC]) & 1u) {   /* REC + PLAY: record now */
                rec_play();
                break;
            }
            if (layer_play())                           /* (GLO held: RESTART) */
                break;
            if (song.playing || seq_counting() || chain_busy()) {
                transport_req = 2;
#if TESSERA_MIDI_ONLY
                tm_stop_t0 = now | 1u;                  /* (held on: MIDI PANIC, below) */
#endif
            } else if (!ui.home && cur_page()->graph == GR_SONG)
                chain_play_ui();
            else
                transport_req = 1;
            break;
        case B_SEQ:
        case B_REC:                                     /* tap / hold: above */
        case B_SAVE:
        case B_GLO:
        case B_SCL:
        case B_EDIT:
        case B_HOME:
            break;
        case B_OCTDN:
        case B_OCTUP: {
            uint32_t both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]), bit = b == B_OCTUP ? 2u : 1u;
            if ((edit_oct | env_oct) & (1u << id))
                break;
            if (pop.on == POP_PICK) {                   /* a picker: either closes it (ui_popup.c) */
                pop_close();
                oct_eat |= (uint8_t)bit;
                break;
            }
            if (act_cols() || layer_set_open() || list_on())   /* action, list pages: enter / back (below); SET layers:
                                                                 * OCT- */
                break;
            if (!ui.home && cur_page()->graph == GR_BROWSE) {   /* the browser: OCT- back, OCT+ keep (ui_browser.c) */
                browser_key(b == B_OCTUP);
                oct_eat |= (uint8_t)bit;
                break;
            }
            if (!ui.home && cur_page()->graph == GR_CORDS && cu_scope_bare() && !name_on() &&
                !new_on() && (b == B_OCTDN ? cu_pin : (fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u)) {   /* MODS: OCT- held
                                                         * + OCT+ pins the scope, OCT- lets it go */
                cu_pin = (uint8_t)(b == B_OCTUP && !cu_pin);   /* (no Back, no BI / UNI) */
                oct_eat |= (uint8_t)bit;
                ui_message(cu_pin ? "SCOPE PINNED" : "SCOPE FREE");
                break;
            }
            if (oct_nav())                              /* off Stage: Esc / Enter, on release (below) */
                break;
#if TESS_HAS_POINTER
            if (uz_key_words)                           /* (Smalti's BACK / OK: no octave; its OCT- / OCT+ step it,
                                                         * tess_core_buttons) */
                break;
#endif
#if TESSERA_MIDI_ONLY
            if (ui.home && tm_all) {                    /* ALL: OCT- back to the selected track's bank; OCT+ names the
                                                         * selected track (ui_name.c NK_TRACK); no octave either */
                if (b == B_OCTDN) {
                    tm_all = 0;
                    ui.force = 1;
                } else {
                    name_open(NK_TRACK, song.sel % TESSERA_TRACKS);
                }
                oct_eat |= (uint8_t)bit;
                break;
            }
#endif
            if ((fm1_in.buttons & both) == both) {
#if TESSERA_MIDI_ONLY
                tmm.dn = 0;
#endif
                song.octave = 0;
                ui.oct_t0 |= 2u;                        /* (OCT+ then neither a tap nor a sheet) */
                oct_deferred = 0;
                notes_oct_say();
            } else if (b == B_OCTUP && page_sheet()) {
                oct_deferred = 1;                       /* Stage, NOTES: OCT+ on release, held: the sheet */
                ui.force = 1;
#if TESSERA_MIDI_ONLY
            } else if (b == B_OCTDN && ui.home && tm_master_dest()) {   /* (MASTER KNOB on: the octave when let
                                                         * go, as held it may reset MASTER's value: ui.c) */
                tmm.dn = 1;
                tmm.dn_at = tmm.at;
#endif
            } else {
                song.octave += b == B_OCTDN ? (song.octave > -3 ? -1 : 0) : (song.octave < 3 ? 1 : 0);
                notes_oct_say();
            }
            break;
        }
        default:                                        /* page buttons (GLO SCL ENV LFO EDIT ARP): when let go */
            if (!lay)                                   /* (with a layer held: swallowed) */
                ui.pg_down |= (uint16_t)(1u << id);
            break;
        }
    }
    if(momentary.active)ui.pg_down&=(uint16_t)~(1u<<panel.btn[B_LFO]);
    if (env_oct_used) {                                 /* (ENV used for a transpose: its release opens no page) */
        ui.pg_down &= (uint16_t)~(1u << panel.btn[B_ENV]);
        if (!(fm1_in.buttons & (1u << panel.btn[B_ENV])))
            env_oct_used = 0;
    }
    msc_frame();                                        /* (FX held for a mod amount: its release opens no page) */
    if (help.on) {                                      /* (ARP held for help: its release opens no page) */
        ui.pg_down &= (uint16_t)~(1u << panel.btn[B_ARP]);
        if (!(fm1_in.buttons & (1u << panel.btn[B_ARP])) && !UZ_HELP_PIN) {   /* (a card the mouse opened: a click
                                                                                * closes it, tess_core.c) */
            help.on = 0;
            ui.force = 1;
        }
    }
    b = ui.pg_down & ~fm1_in.buttons;
    ui.pg_down &= (uint16_t)~b;
    for (id = 0; b; id++, b >>= 1)
        if (b & 1u)
            page_tap(panel_btn_of(id));
    if(bulk.on && !slot_kind() && !ui.home && cur_page()->graph==GR_ROLL && (oct&2u)){
        notes_bulk_sheet_open();oct=0;
    } else if((bulk.on||ui.note_move||ui.note_copy)&&(oct&1u)){bulk_clear();oct=0;}
    if (list_on() && (oct & 2u)) {                      /* a list page: OCT+ the row's list */
        list_enter();
    } else if (!ui.home && cur_page()->graph == GR_MATRIX && (oct & 2u)) {   /* MATRIX: OCT+ opens the mod in MODS */
        mx_open();
    } else if (!ui.home && cur_page()->graph == GR_CORDS && (oct & 2u)) {    /* MODS: OCT+ the mod's BI / UNI */
        cu_polarity();
    } else if (act_cols() && (oct & 2u)) {              /* action pages: OCT+ does the picked action, */
        act_do();
    } else if (act_cols() && ui.act && (oct & 1u)) {    /* OCT- drops it (none picked: Back, below) */
        ui.act = 0;
    } else if (oct_nav() && !ui.layer && (oct & 2u)) {  /* any other page: OCT+ Enter what is under the cursor (a slot,
                                                         * a note); nothing to enter: nothing (the sheet is OCT+ held;
                                                         * tessera-notes oct-taps.md) */
        if (ptc_on())                                   /* PATTERNS' Copy to: there */
            ptc_paste(0);
#if TESS_MAP
        else if (map_keys_on())                         /* MAP, its cursor shown: the piece from there */
            map_play();
#endif
        else if (slot_kind())
            slot_enter();
        else if (motion_page())
            motion_enter();
        else if (cur_page()->graph == GR_SCALE_PICKER)  /* SCALES: done, SCL's list */
            scales_back();
        else
            step_enter();
    } else if (oct_nav() && !ui.layer && (oct & 1u)) {  /* OCT- Back: SCALES to SCL's list, a page opened from the map
                                                         * or MATRIX back there; on any other page nothing (HOME goes
                                                         * to Stage; OCT- there is the knob layer's key) */
        uint32_t p = page_titled("SCL");
        if (str_eq(cur_page()->title, "SCALES") && p < NPAGES) {
            ui.page = (uint8_t)p;
            page_entered();
        } else if (ptc_on()) {                          /* PATTERNS' Copy to: left, the page stays */
            ui.ptc_on = 0;
            ui.force = 1;
        } else if (str_eq(cur_page()->title, "PATTERNS") && patterns_queued()) {   /* PATTERNS: the queue first */
            uint32_t k, f = motion_guard();
            for (k = 0; k < NTRK; k++)
                trk[k].pattern_next = 0xFFu;
            motion_unguard(f);
            ui_message("QUEUE CLEARED");
            ui.force = 1;
        } else if (drill_to && ui.page == drill_pg) {
            if (drill_to == 1u) {
                smap_open();                            /* (the map: on the tile of this page) */
            } else if ((p = page_titled("MATRIX")) < NPAGES) {
                ui.page = (uint8_t)p;
                page_entered();
            }
            drill_to = 0;
        }
    }
    if (!ch_user_entry_on()) ch_user_first = 1;       /* (OCT- let go: the next key starts a new progression) */
    song.grid = (uint8_t)keys_mode();                 /* (seq.c: the keys are the grid's) */
#if MELODEE_SLICE
    if (notes && slice_page_on())                       /* SLICES: a key picks the slice it plays */
        slice_keys_pick(notes);
#endif
    if (notes && (kb_chrom = uscale_edit()))
        uscale_keys(notes);                             /* SCALES, a USER scale: the keys edit it (scale_picker.c) */
    pattern_keys(bank_notes);
    if (pattern_keys_on() || ui.pat_key) {
        seq_midi_events(0);
    } else if (awake_entry_on()) {                     /* AWAKE's steps (ui_awake.c) */
        awake_keys(notes);
        seq_midi_events(0);
    } else if (ch_user_entry_on()) {                   /* CHORD USER, OCT- held: its chords */
        chord_user_keys(notes);
        seq_midi_events(0);
    } else if (mv_keys_on()) {                         /* GLO > MOVES: the keys toggle the selected track's bars */
        mv_keys(notes);
        seq_midi_events(0);
#if TESS_MAP
    } else if (map_keys_on()) {                        /* GLO > MAP, its cursor shown: the keys pick tracks */
        map_keys(notes);
        seq_midi_events(0);
#endif
    } else if (ep_keys_on()) {                         /* ENTRIES, OCT- held, a drum track: its parts out per letter */
        ep_keys(notes);
        seq_midi_events(0);
    } else if (gr_layer_on()) {                        /* GRIDS, OCT- held: the fourth part's sound */
        grids_part4_keys(notes);
        seq_midi_events(0);
#if TESS_DLANES
    } else if (dl_keys_on()) {                         /* SEQ > LANE, LANE+: a black key picks the lane */
        dl_keys(notes);
        seq_midi_events(0);
#endif
#if TESSERA_MIDI_ONLY
    } else if (sc_keys_on()) {                         /* GLO > SCENES: a white key jumps to its scene */
        sc_keys(notes);
        seq_midi_events(0);
#endif
    } else if (song.grid) {
        if (!seq_erase_active(TSEL)) grid_keys(notes);
        else seq_midi_events(0);
    } else if (song.seq_mode && cur_page()->graph == GR_ROLL) {   /* NOTES */
        if (live_rec_sel()) {                           /* armed and playing: the keys and MIDI record live, */
            ui.entry_open = 0;                          /* not into the cursor step too */
            seq_midi_events(0);
        } else if (!chain_busy() && notes_selected(TSEL) >= RECORD_MAX && !(TSEL->step[ui.cursor].flags & SF_RECORDED)) {
            seq_entry(notes);
        } else {
            seq_midi_events(0);
            if (notes)
                ui_message("STOP TO EDIT");
        }
    } else {
        seq_midi_events(0);                             /* (MIDI enters steps on SEQ > STEP only) */
    }

    s = panel_enc(EN_PRESET);
    if (s) step_edit_combo();
    if (s && !ui.home && cur_page()->graph == GR_SCALE_PICKER) {
        scale_picker_step(list_accel(EN_PRESET, s, scale_picker_count(), 0));
#if TESSERA_MIDI_ONLY
    } else if (s && (ui.home || cur_page()->graph == GR_MIDICH || str_eq(cur_page()->title, "MIDI IN"))) {
                                                        /* Tessera MIDI, no sounds to browse: PRESETS on HOME, MIDI OUT
                                                         * and MIDI IN picks the bank, right 5-8, left 1-4 (the selected
                                                         * track's twin: T2, T6) */
        if (ui.home && tm_all)                          /* (ALL: the selection down or up the eight rows) */
            track_select((uint32_t)clamp((int32_t)(song.sel % 8u) + (s > 0 ? 1 : -1), 0, 7));
        else
            track_select(s > 0 ? song.sel % 4u + 4u : song.sel % 4u);
#endif
    } else if (!TESSERA_MIDI_ONLY && s && (ui.home || cur_page()->graph == GR_BROWSE)) {   /* (Tessera MIDI: HOME above) */
        /* PRESETS browses the selected part's sounds (all engines, then user presets) on HOME and the
         * PRESETS page only (never the steps); elsewhere (TRACKS too, where one records) a stray turn
         * would throw away the sound being edited */
        browse_turn(EN_PRESET, s);                       /* past the factory ones: user presets */
    } else if (s && !ui.home && cur_page()->graph == GR_ROLL && !grid_on()) {
        ui.note_zoom = (uint8_t)clamp((int32_t)ui.note_zoom + s, 0, 4);
        ui.force = 1;
    } else if (s && sec_on()) {                         /* an engine in sections: the next / previous one (FM6's
                                                         * operators are sections: ui_sections.c) */
        sec_turn(s);
    } else if (s && !ui.home && !TESSERA_MIDI_ONLY && cur_page()->scope == SC_FMOP) {   /* FM6's operator pages: the operator */
        fm6_opsel = (uint8_t)clamp((int32_t)fm6_opsel + (s > 0 ? 1 : -1), 0, 5);
        ui.force = 1;
    }
    if ((s = panel_enc(EN_ALGO)) != 0) {           /* ALGORITHM: the selected track, on every page */
        step_edit_combo();
        track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
    }
    if ((s = panel_enc(EN_SELECT)) != 0) {          /* SELECT: pages; with SEQ / a step key / ENV / SCL: below */
        step_edit_combo();
        if (!pop.on && msc_select(s)) {                 /* FX held: the mod shortcut's source (ui_modsc.c) */
        } else if(bulk_jog(s)) {
        } else if (pattern_keys_on()) {
            ui.seq_t0 |= 2u;
            uint32_t from = TSEL->pattern_next < NPAT ? TSEL->pattern_next : TSEL->pattern;
            if (pattern_request(TSEL, (uint32_t)clamp((int32_t)from + s, 0, NPAT - 1u))) ui_message("STOP TO SWITCH");
            ui.force = 1;
        } else if (step_gesture(s)) {                   /* ENV / SCL / a key held: the note's length, its place */
        } else if (ui.home) {                           /* HOME: the tempo (GLO held, any page: above; MIXER
                                                         * pages, #691) */
            bpm_turn(s);
        } else {                                        /* the section's pages (the notes, the hits: KNOB 1) */
            page_scroll(s);
        }
    }
    for (k = 0; !knob_layer && k < 4u; k++) {
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        step_edit_combo();
        oct_eat |= (uint8_t)(((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) |   /* (an OCT held: a combo, its release no tap) */
                             (((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) << 1));
        if(k<2u && bulk_jog(s))continue;
        if (k == 0u && cur_page()->graph == GR_ROLL && step_gesture(s))   /* KNOB 1 too, as SELECT (ENV / SCL / a key
                                                                         * held) */
            continue;
        page_knob(k, s);
    }
    if (step_modifier_context()) {
        seq_entry_finish();                             /* final SELECT detent precedes key release */
        uint32_t released = ui.step_mods & ~fm1_in.buttons;
        for (k = 0; k < 14u; k++) if ((released >> k) & 1u) {
            uint32_t bit = 1u << k;
            ui.step_mods &= (uint16_t)~bit;
            if (!(ui.step_used & bit)) {
                b = panel_btn_of(k);
                open_family(b == B_ENV ? FAM_ENV : b == B_EDIT ? FAM_EDIT : FAM_SCL);   /* tapped: its pages, as
                                                         * anywhere (Delete note: the note's sheet) */
            }
            ui.step_used &= (uint16_t)~bit;
        }
        ui.step_oct_used &= (uint8_t)(((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) |
                                     (((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u) << 1));
        ui.step_move = (ui.step_mods & ui.step_used) != 0u;
    }

    if(momentary.active && !(fm1_in.buttons&(1u<<panel.btn[B_LFO])))momentary_restore();
    seq_erase_update(0);
    autosave_poll(pressed || bank_notes || fm1_in.buttons || fm1_in.notes || ui.hot_t);
    if (recording_full) { recording_full = 0; ui_message("RECORDING FULL"); }
    step_history_end();                                 /* (seq_undo.c: this frame's STEP edit) */
    ui_notices();
}

/* ---------------------------------------------------- panel setup --- */
/* 30 s without input: give up and keep the old table (a stuck key cannot hang the boot) */
#define SETUP_IDLE_MS 30000u
static void setup_title(void)
{
    lcd_fill(0, 0, 240, 240, T_BG);
    draw_text_box(0, 8, 240, &AF_M, "CALIBRATION", T_TEXT, 1);
    draw_text_box(0, 32, 240, &AF_S, "TEACH EACH CONTROL", T_MID, 1);
    lcd_fill(16, 56, 208, 1, T_LINE);
}
static void setup_show(const char *what, const char *name)     /* "PRESS" / "TURN RIGHT", the control */
{
    draw_text_box(0, 80, 240, &AF_S, what, T_MID, 1);
    draw_text_box(0, 100, 240, &AF_L, name, T_THEME, 1);
}
static void panel_setup(void)
{
    uint32_t i, used = 0, t0 = fm1_ms;
    const panel_t old = panel;
    setup_title();
    while (fm1_in.buttons) {                             /* wait for OCT-/OCT+ release */
        fm1_wdt_feed();
        if (fm1_ms - t0 > SETUP_IDLE_MS)
            goto timeout;
    }
    fm1_input_edges(0);
    for (i = 0; i < NB; i++) {
        uint32_t p = 0, id;
        setup_show("PRESS", B_NAME[i]);
        t0 = fm1_ms;
        while (!(p & ~used)) {
            fm1_wdt_feed();
            p |= fm1_input_edges(0);
            if (fm1_ms - t0 > SETUP_IDLE_MS)
                goto timeout;
        }
        for (id = 0; id < 14u; id++)
            if (((p & ~used) >> id) & 1u)
                break;
        panel.btn[i] = (uint8_t)id;
        used |= 1u << id;
    }
    used = 0;
    for (i = 0; i < NE; i++) {
        uint32_t e;
        int32_t st = 0;
        setup_show("TURN RIGHT", E_NAME[i]);
        for (e = 0; e < 7u; e++)
            fm1_enc_take(e);
        t0 = fm1_ms;
        for (;;) {
            fm1_wdt_feed();
            if (fm1_ms - t0 > SETUP_IDLE_MS)
                goto timeout;
            for (e = 0; e < 7u; e++)
                if (!((used >> e) & 1u) && (st = fm1_enc_take(e)) != 0)
                    break;
            if (e < 7u)
                break;
        }
        panel.enc[i] = (uint8_t)e;
        panel.dir[i] = (int8_t)(st > 0 ? 1 : -1);
        used |= 1u << e;
        fm1_delay_ms(300);
        fm1_enc_take(e);
    }
    panel.magic = PANEL_MAGIC;
    lcd_fill(0, 0, 240, 240, T_BG);
    ui.force = 1;
    return;
timeout:
    panel = old;
    lcd_fill(0, 0, 240, 240, T_BG);
    ui.force = 1;
    ui_message("SETUP CANCELLED");
}
