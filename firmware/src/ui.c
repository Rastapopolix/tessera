/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* MELODEE user interface.
 * Flat: SURF cards and panels on the palette's background, no rules, one type family (Chakra Petch, three sizes), tracks
 * named by circled numerals. Four columns <-> KNOB 1..4. Rendering is lazy:
 * every element remembers what it last drew and is redrawn only on change. */
static int live_rec_sel(void);
static int project_save(uint32_t slot);
static void fm6_store(uint32_t k);                   /* FM6's STORE page: fm6_store.c */
static void fm6_send(void);
static void fm6_init_voice(void);
static void panel_setup(void);
static void project_load(uint32_t slot);
#if TESSERA_MIDI_ONLY
static int project_cur_is(uint32_t slot);       /* RELOAD (PROJECT's sheet on the music's own slot): project.c */
static void project_reload(void);
static void reload_tick(void);
#endif
static int project_used(uint32_t slot);
static int project_old(uint32_t slot);
static int template_old(void);
static void settings_old_accept(void);
static int template_used(void);                 /* SLOT TMPL (PROJ_TMPL): project.c */
static void template_save(void);
static void template_load(void);
static uint32_t chain_prepare(void);
static int up_used(uint32_t k);              /* user presets: upreset.c */
static int up_load(uint32_t k);
static uint32_t up_count(void);
static uint32_t up_nth(uint32_t n);
static uint32_t up_rank(uint32_t slot);
static uint32_t up_engine(uint32_t k);
static void up_name(uint32_t k, char *b);
static void up_slot_label(char *b, uint32_t k);
static void up_ui(uint32_t op, uint32_t k);
static void up_auto_name(char *b, uint32_t e, uint32_t k);   /* naming (ui_name.c) */
static void up_ui_named(uint32_t op, uint32_t k, const char *name);
static uint32_t native_limit(uint32_t e);
static int native_used(uint32_t e, uint32_t k);
static int native_old(uint32_t e, uint32_t k);
static int up_old(uint32_t k);
static int up_old_bank(uint32_t k);
static uint32_t native_count(uint32_t e);
static uint32_t native_nth(uint32_t e, uint32_t n);
static uint32_t native_rank(uint32_t e, uint32_t k);
static void native_name(uint32_t e, uint32_t k, char *out);
static int native_load(uint32_t e, uint32_t k, uint32_t tr);
static const uint8_t *native_raw(uint32_t e, uint32_t k);
static int native_store(uint32_t e,uint32_t k,uint32_t tr,const char *name);
static int native_put(uint32_t e, uint32_t k, const uint8_t *raw);
static uint32_t native_size(uint32_t e);
static int general_sysex_send(uint32_t k);
static int general_sysex_save(uint32_t k,const uint8_t *raw);
static uint32_t library_native(void);
static void confirm_open(uint32_t kind,uint32_t track);
static uint32_t library_engine(void);
static uint32_t user_limit(void);
static int user_used(uint32_t k);
static int user_old(uint32_t k);
static int user_old_bank(uint32_t k);
static void preset_old_allow(uint32_t allow);
static void user_name(uint32_t k, char *out);
static void user_label(char *out, uint32_t k);
static void user_ui_named(uint32_t op, uint32_t k, const char *name);
static void slot_save_sheet(void);              /* ui_slots.c */
static int project_save_as(uint32_t slot, const char *name);
static int project_name(uint32_t slot, char *b);
static int project_rename(uint32_t slot, const char *name);
static int project_erase(uint32_t slot);
static void project_cur_name(char *b);
static uint32_t user_of(const track_t *t)    /* user preset slot its sound came from, USER_NONE = none */
{
    return t->user && (t->user_native ? native_used(t->eng_req,t->user-1u) : up_used(t->user-1u)) ? t->user-1u : USER_NONE;
}
/* an FM6 track's own voice name -> b (cap bytes) when it is not its preset's: a user voice after a project load (the
 * project keeps the patch, not the slot it came from, #744), or a voice sent from the editor. 0: show the preset's
 * name: the patch still has its factory voice's name (an edited factory sound too). Compared with the factory
 * patch, as the preset's name can differ (DX TINE is the ROM's TINE EP), and with the preset's name */
static int fm6_own_name(const track_t *t, char *b, uint32_t cap)
{
#if MELODEE_FM6
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    uint8_t pk[FM6_PACKED];
    const uint8_t *v;
    char nm[11];
    uint32_t i;
    if (t->eng_req != ENGI_FM6 || !e->npresets) return 0;
    v = fm6_patch[(t - trk) % NTRK];
    fm6_factory(t->preset % e->npresets, pk);
    for (i = 0; i < 10u && v[FP_NAME + i] == (pk[118u + i] & 0x7Fu); i++) ;   /* (packed: the name at 118) */
    if (i == 10u) return 0;
    fm6_name(nm, v);
    if (!nm[0]) return 0;
    {   /* or the preset's own name (its first ten characters): the voices past the factory patches (INIT VOICE,
         * ZEN-1's), which fm6_factory does not hold */
        const char *pn = eng_preset(e, t->preset % e->npresets)->name;
        for (i = 0; i < 10u && nm[i] && nm[i] == pn[i]; i++) ;
        if (!nm[i] && (!pn[i] || i == 10u)) return 0;
    }
    str_cpy(b, nm, cap);
    return 1;
#else
    (void)t; (void)b; (void)cap;
    return 0;
#endif
}
static uint32_t up_gen;                      /* bumped on every user bank change (redraws) */
static uint8_t browse_loads, browse_mark;    /* sound loads so far; at the browser's opening (ui_browser.c: back) */
#include "favorites.c"
/* MENU settings in favorites.factory[15][30]: bit 0 retired, bit 1 KNOB ACCEL OFF, bits 2..4 retired (OVERCLOCK until
 * 1.3.4: left as saved, never read); bits 5..7 MIDI OUT and CLOCK OUT (midi_out.c: written by settings_export). */
#define PREF_BITS (favorites.factory[15][30])
#define PREF_ACCEL_OFF 2u
/* MENU > KNOBS (Mono): the four knob columns as dials (the default) or bars; favorites.factory[8][26] tagged BAR, any
 * other byte DIAL (favorites.c) */
#define KNOBS_SAVED (favorites.factory[8][26])
#define KNOBS_BAR_TAG 0xB1u
#if TESS_HOSTED
#define KNOBS_BAR 0                  /* (a DAW: the mouse turns the dials; no KNOBS row) */
#else
#define KNOBS_BAR (KNOBS_SAVED == KNOBS_BAR_TAG)
#endif
/* MENU > LARGE VALUE (Mono): the knob turning, its name and value large across the foot. AUTO (the default) only where
 * the page has no picture of its own (ui_mono.c mo_pic_own: HOME and the pages showing the output), so it never covers
 * what the knob is moving; ON on every page; OFF never, HOME too. favorites.factory[8][28] tagged ON or OFF, any other
 * byte AUTO (Theo 2026-11-06: over CONSTELLATION's sky it hid the move being made) */
#define LARGE_SAVED (favorites.factory[8][28])
#define LARGE_ON_TAG 0xB3u
#define LARGE_OFF_TAG 0xB4u
enum { LARGE_AUTO, LARGE_ON, LARGE_OFF };
#if TESS_HOSTED
#define LARGE_MODE LARGE_AUTO        /* (a DAW: the default, no LARGE VALUE row; the panel's hover card names a zone) */
#else
#define LARGE_MODE (LARGE_SAVED == LARGE_ON_TAG ? LARGE_ON : LARGE_SAVED == LARGE_OFF_TAG ? LARGE_OFF : LARGE_AUTO)
#endif
#define LARGE_HOLD_MS 1000u          /* ON: the value stays large this long after the knob stops (ui_draw.c, ui.hot_ms) */
/* MENU > OVERLOAD (Mono): BLINK (the default) fills the header's four track dots for a moment when the FM-1 runs out
 * of time: once when the audio faded voices to catch up (audio.c shed_voice), twice when a half was late (the DMA moved
 * on: a crackle); OFF never. A voice the BUDGET takes doesn't count (the budget at work, rarely heard). At most one
 * blink every OVL_GAP_MS: a long overload is heard anyway. Pointing at no track, as the faded voice is the quietest, not
 * the cause. GLO > SYSTEM keeps the totals since power-on. favorites.factory[8][25] tagged OFF, any other byte BLINK
 * (row 8 bytes 16..25: the retired FX key map, small numbers) */
#define OVL_SAVED (favorites.factory[8][25])
#define OVL_OFF_TAG 0xBEu
#define OVL_ON (OVL_SAVED != OVL_OFF_TAG)
#define OVL_ON_MS 220u                                  /* a blink: lit this long, then as long dark */
#define OVL_GAP_MS 5000u
#ifndef OVL_SHEDS
static uint32_t ovl_host_sheds, ovl_host_late;          /* the hosts (no audio.c): tests raise them */
#define OVL_SHEDS() ovl_host_sheds
#define OVL_LATE() ovl_host_late
#endif
static struct { uint32_t sheds, late, t0, next, tot_sheds, tot_late; uint8_t n, primed; } ovl;
static void ovl_tick(void)                              /* each UI frame (ui_input) */
{
    uint32_t s = OVL_SHEDS(), l = OVL_LATE(), ds, dl;
    if (!ovl.primed) {                                  /* (the counts as found: melodee_dbg survives a reset) */
        ovl.sheds = s, ovl.late = l, ovl.primed = 1;
        return;
    }
    ds = s - ovl.sheds, dl = l - ovl.late;
    ovl.sheds = s, ovl.late = l;
    ovl.tot_sheds += ds, ovl.tot_late += dl;
    if (ovl.n && fm1_ms - ovl.t0 >= (2u * ovl.n - 1u) * OVL_ON_MS)
        ovl.n = 0;
    if ((ds || dl) && OVL_ON && !ovl.n && (int32_t)(fm1_ms - ovl.next) >= 0) {
        ovl.n = dl ? 2u : 1u;
        ovl.t0 = fm1_ms;
        ovl.next = fm1_ms + OVL_GAP_MS;
    }
}
static int ovl_lit(void) { return ovl.n && (fm1_ms - ovl.t0) % (2u * OVL_ON_MS) < OVL_ON_MS; }   /* the dots filled */
/* MENU > TEXT (Mono): NORMAL or BOLD, the small font's lit cells a pixel wider (ui_mono.c mo_text_s); MENU > IDLE: OFF
 * or LANDSCAPE, untouched IDLE_MS while playing the screen moves to LANDSCAPE, the first touch goes back (screen.c
 * scrn.land). favorites.factory[8][30]: TEXT_IDLE_TAG | bit 0 BOLD | bit 1 LANDSCAPE; any other byte NORMAL and OFF
 * (firmware with the FX key map, before 2026-10-11, kept its tag's 'K' there) */
#define TEXT_IDLE_SAVED (favorites.factory[8][30])
#define TEXT_IDLE_TAG 0xB8u
#define TEXT_IDLE_BOLD 1u
#define TEXT_IDLE_LAND 2u
#define TEXT_IDLE(bit) ((TEXT_IDLE_SAVED & 0xFCu) == TEXT_IDLE_TAG && (TEXT_IDLE_SAVED & (bit)))
#define IDLE_MS 120000u
static void text_idle_put(uint32_t bit, int on)
{
    uint32_t v = (TEXT_IDLE_SAVED & 0xFCu) == TEXT_IDLE_TAG ? TEXT_IDLE_SAVED & 3u : 0u;
    v = on ? v | bit : v & ~bit;
    TEXT_IDLE_SAVED = (uint8_t)(v ? TEXT_IDLE_TAG | v : 0u);
}
/* MENU > NOTE LIGHTS: the keys light while the selected track's sequence plays their notes, for the note's gate (ui_input.c
 * play_key_led; seq.c seq_notes). OFF (the default): only keys pressed or held by MIDI; STEP: a STEP pattern's notes;
 * ALL: the generators' too. favorites.factory[8][31] tagged STEP or ALL, any other byte OFF (row 8 byte 30: TEXT / IDLE) */
#define NLIGHT_SAVED (favorites.factory[8][31])
#define NLIGHT_STEP_TAG 0xBCu
#define NLIGHT_ALL_TAG 0xBDu
enum { NLIGHT_OFF, NLIGHT_STEP, NLIGHT_ALL };
#define NLIGHT_MODE (NLIGHT_SAVED == NLIGHT_STEP_TAG ? NLIGHT_STEP : NLIGHT_SAVED == NLIGHT_ALL_TAG ? NLIGHT_ALL : NLIGHT_OFF)

static uint8_t sync_reload;                  /* engine / preset / project / user preset loaded: editor RELOAD push */

#define ACC T_THEME                /* values, curves */
#define VAL(c) ((void)(c), T_TEXT)   /* a value (the knob just turned: its card tinted and outlined, ui_draw.c) */
#define RATIO(d, v) param_ratio((d), (int32_t)(v))
/* layout (docs/design): header 0..18, four cards 22..66 (54 px at x 4 + 58 c), the panel 70..194 (the graphs live
 * in it; Stage: its own panel and lanes, ui_stage.c), footer 198..240; BG between them */
#define Y_HEAD 0
#define H_HEAD 18
#define Y_LABEL 22                    /* the cards */
#define Y_SEP_END 66
#define CARD_W 54
#define CARD_H 44
#define CARD_X(c) (4 + 58 * (int32_t)(c))
#define Y_GRAPH 70                    /* the panel */
#define H_GRAPH 124
#define Y_FOOT 198
#define H_FOOT 42

static struct {
    uint8_t home;
    uint8_t drum_sound;
    uint8_t page;                /* index into PAGES */
    uint8_t fam_last[FAM_COUNT]; /* last page used per family */
    uint8_t via;                 /* the family whose button / SELECT reached this page (ENV, LFO, EDIT), 0: another way;
                                  * an engine's own ENV / LFO pages are EDIT's too (page_scroll) */
    uint8_t bank;                /* SEQ: 16-step bank (follows the cursor) */
    uint8_t pat_key, pat_copy, pat_track;          /* SEQ + white-key bank gesture */
    uint8_t ptc_on, ptc_trk, ptc_src, ptc_dst;     /* PATTERNS' Copy to: track ptc_trk's pattern src to dst
                                                    * (ui_patterns.c) */
    uint8_t cursor;              /* SEQ: step being edited (STEP page KNOB 1 moves it) */
    int8_t cursor_dir;           /* the way KNOB 1 last moved it (-1 left, else right): EDIT's delete moves on so */
    uint16_t note_pick;          /* NOTES: event index + 1; zero chooses the first hit */
    uint8_t erase_gesture, erase_owner; /* an EDIT press captures one track/bank until released */
    uint32_t erase_generation, erase_transport;
    uint8_t note_slot;           /* individual pitch in a manually entered chord */
    uint8_t note_zoom;           /* 16, 8, 4, 2 or 1 steps across the panel */
    uint8_t note_track;
    uint8_t scale_picker_seen;
    uint8_t scale_family;        /* 0 ALL, 1..SCALE_FAMILIES, last FAV */
    uint32_t note_pattern_gen, note_generation;
    recorded_note_t note_identity; /* retain focus when unrelated event storage changes */
    uint8_t entry_open;          /* SEQ: keys held since the first press of this entry */
    uint8_t step_move;           /* a held SELECT modifier gesture: one edit until the modifier is released */
    uint8_t step_oct_used;       /* OCT buttons consumed by EDIT undo or redo */
    uint16_t step_mods, step_used; /* STEP's ENV/SCL buttons awaiting release, and the gestures consumed */
    uint8_t lane;                /* SEQ > STEP on a DRUM track (the grid): the lane the keys and KNOB 3 / 4 edit */
    uint8_t hot_col, hot_t;      /* column whose knob was just turned (drawn white) */
    uint8_t import_refresh, new_active;
    uint8_t name_active;
    uint8_t bulk_hold;
    uint8_t note_copy, note_move, note_grid;
    uint8_t menu;                /* 0 off, 1 list, 2 about + credits (HOME held) */
    uint8_t menu_sel;
    uint16_t menu_scroll;        /* continuous ABOUT + CREDITS position, pixels */
    uint32_t seen_pattern_gen;
    uint32_t menu_sig, home_t0;  /* HOME press time (btn_hold) */
    uint8_t force;               /* full redraw pending */
    uint8_t msg_t;               /* transient message frames */
    uint8_t bpm_t;               /* frames the BPM stays highlighted after a SELECT turn */
    uint8_t act;                 /* action pages: the column whose action OCT+ does, + 1; 0 = none (act_col) */
    uint32_t rec_t0;             /* REC press time (transport only) */
    uint32_t seq_t0;             /* SEQ held: direct SONG entry */
    uint32_t save_t0;            /* SAVE press time (btn_hold: held = project quick save) */
    uint32_t edit_t0;            /* EDIT press time (btn_hold: held = UNDO) */
    uint32_t oct_t0;             /* OCT+ press time (btn_hold: held = the page's sheet, ui_popup.c) */
    uint8_t confirm;             /* the OCT- / OCT+ dialog: CF_*, 0 = none */
    uint8_t confirm_trk;         /* the track it clears, the slot it overwrites */
    uint8_t uslot;               /* SAVE > USER: the selected user preset slot */
    uint8_t song_row;            /* SONG: row selected, count selects the next empty row */
    uint8_t uboot;               /* main.c: seconds left before UPDATE MODE (OCT- + OCT+ held), 0 = none */
    uint8_t proj_new;            /* SAVE > PROJECT: KNOB 1 past TMPL, NEW (a new song: ui_new.c); SLOT unchanged */
    uint16_t hot_ms;             /* fm1_ms of hot_col's last turn (LARGE VALUE ON holds hot_t, LARGE_HOLD_MS) */
    uint32_t ly_t0;              /* the layer button's press time | 1, LY_* bits (ui_layer.c layer_gesture) */
    uint8_t ly;                  /* the layer whose button is down (LAYER_*), 0 = none */
    uint8_t lock; /* double-tapped quick layer */
    uint8_t layer;               /* the layer whose map is shown (LAYER_*), 0 = none */
    uint16_t pg_down;            /* page buttons down (panel ids) that act when let go */
    uint32_t layer_sig;          /* drawn-state cache of the map */
    char msg[24];
    char msg2[24];               /* a second message, shown when the first is over */
    uint32_t enc_t[NE];
    /* drawn-state cache */
    char col[4][40];
    uint32_t graph_sig, head_sig, foot_sig, frame;
    /* rolling digits (ui_draw.c roll_*): the four card values and the header BPM */
    struct {
        char from[7];            /* the value rolling out; "" = idle */
        uint8_t t0;              /* (ui.frame) of the value's last change */
        int8_t dir;              /* +1: it went up (the old digit leaves upward), -1: down */
        uint8_t sig;             /* a card: what its value is of (label, unit, track, engine, palette) */
    } roll[5];
    int16_t roll_bpm;            /* the BPM last drawn */
} ui;


#include "screen.c"

enum { CF_NONE, CF_CLEAR_SEQ, CF_CLEAR_TRK, CF_OVR_PROJ, CF_OVR_USER,
       CF_DEL_ROW, CF_CLEAR_SONG, CF_INIT_SOUND, CF_CLEAR_MOTION, CF_ERASE_USER, CF_TAKE_JAM, CF_NEW_SONG, CF_ERASE_PROJ,
       CF_DEL_PAT, CF_PASTE_PAT, CF_IMPORT, CF_BULK_ERASE, CF_OLD_SETTINGS, CF_OLD_TEMPLATE,
       CF_PRINT, CF_USB_HOST };
                                     /* ui.confirm: REC held on SEQ / ARP, on TRACKS; SAVE over a used slot; a pattern
                                      * over the user's steps; USER ERASE; PATTERNS: Delete pattern, Copy to over a
                                      * pattern in use */

static const page_t *page_over;   /* a quick layer's own four knobs (ui_layer.c), while it edits or draws them */
static uint32_t drum_hit_selected(void);
/* ARP with OCT- held: SWING, PROB, HOLD, ORDER (the ARP 2 page's four, a layer since 3.5-beta7; the page itself is
 * not listed: seqm_page_ok) */
static int oct_dn_only(void);
static const page_t *arp2_page(void)
{
    static uint8_t at;
    if (!at)
        for (at = 1; at < NPAGES && !(PAGES[at].fam == FAM_ARP && PAGES[at].graph == GR_NONE); at++) ;
    return &PAGES[at % NPAGES];
}
static int arp2_on(void) { return !ui.home && !ui.menu && !ui.confirm && PAGES[ui.page].graph == GR_ARP && oct_dn_only(); }
/* MIDI IN, OCT- held (the key grammar's rule 2): KNOB 4 is PPQN, the clock's pulses a beat, in place of CLK. Not one of
 * PAGES (the page numbers stay); the same title, so the picture (ui_mono.c mo_pic_midiin) stays too */
static const page_t MIDIIN2_PAGE = {"MIDI IN", FAM_GLO, SC_GLOBAL, GR_NONE, {G_MIDI, G_DRUMCH, G_ROUTE, G_PPQN}};
static int midiin2_on(void)
{
    const page_t *p = &PAGES[ui.page];
    return !ui.home && !ui.menu && !ui.confirm && p->scope == SC_GLOBAL && p->graph == GR_NONE && p->id[0] == G_MIDI &&
           oct_dn_only();
}
static const page_t *cur_page(void)
{
    return page_over ? page_over : arp2_on() ? arp2_page() : midiin2_on() ? &MIDIIN2_PAGE : &PAGES[ui.page];
}
#if TESS_SCR_COUNT > 1 && MELODEE_LOOK
/* the TRACKS screen shown (the plugin's EXPANDED: tess_core_tracks_view asks for it each frame), and MIXER the page:
 * the strips are there, so the FM-1 screen is the selected track's inspector (Cosmati audit I1; ui_pages.c pv_inspect,
 * ui_input.c tracks_edit, ui_draw.c's knobs) */
static uint32_t t2_seen_ms;
static uint8_t t2_seen;
static int mix_inspect(void)
{
    return t2_seen && fm1_ms - t2_seen_ms < 500u && !ui.home && cur_page()->scope == SC_TRK;
}
static const uint8_t MIX_ID[4] = {P_LEVEL, P_PAN, P_FXSEND, P_FXSEND2};   /* (its knobs) */
#else
#define mix_inspect() 0
#endif

/* the quick layers (ui_layer.c): a button held, the keys and KNOB 1..4 are its shortcuts, its map over the page */
/* the one hold time (the key grammar, tessera-notes audit-2026-11 M0): a button held this long is a hold (btn_hold:
 * OCT+'s sheet, HOME's menu, REC's take ..), and an OCT held this long is never a tap (ui_input.c oct_taps) */
#define OCT_HOLD_MS 700u
#define OCT_TAP_MS 250u                     /* an OCT- let go later was a hold, never Back (oct-taps.md) */
/* OCT- held, not OCT+: a page's second set of knobs (the key grammar's rule 2: FORM, TIMING, ENERGY, CHAIN, MIXER, MODS ..) */
static int oct_dn_only(void)
{
    return ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) && !((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u);
}
enum { LAYER_NONE, LAYER_RESERVED, LAYER_GLO, LAYER_SCL, LAYER_N };
static void draw_layer(void);
static const char *layer_head(void);
static uint32_t layer_leds(void);
static int mixer_live(void);                            /* (ui_layer.c: MIXER's, PERF's, LANDSCAPE's keys: GLO's) */
static uint32_t layer_btn(void);

/* FM operator pages belonged to DIGITAL (retired): they never appear. SLICES:
 * a SLICE track's (ui_slice.c) */
static int list_gone(uint32_t i);                        /* ui_list.c: a page in another's list */
/* ENV / LFO on the engines with envelopes and LFOs of their own (FM6: engine_t.ownenv, the track's
 * ADSR and ENV DEST do nothing there): their own pages (FAM_EDIT, by title). ENV: only those; LFO: the family's pages
 * as on any engine (MODS first: the track LFO modulates any engine and is the matrix's source), then the engine's */
static const char *const *native_titles(uint32_t fam)
{
    static const char *const FM_ENV[] = {"EG RATE", "EG LVL", "PITCH EG", "PITCH LV", 0};
    static const char *const FM_LFO[] = {"FM LFO", 0};
    uint32_t e = TSEL->eng_req;
    static const char *const OR_ENV[] = {"FILT ENV", "AMP ENV", 0};
    static const char *const OR_LFO[] = {"LFO MOD", "LFO ROUTE", 0};
    if (TESSERA_MIDI_ONLY)                              /* (no engine: the track's ENV and LFO, whatever eng_req) */
        return 0;
    if (fam == FAM_ENV)
        return e == ENGI_FM6 ? FM_ENV : MELODEE_ORACLE && e == ENGI_ORACLE ? OR_ENV : 0;
    if (fam == FAM_LFO)
        return e == ENGI_FM6 ? FM_LFO : MELODEE_ORACLE && e == ENGI_ORACLE ? OR_LFO : 0;
    return 0;
}
static int native_page(uint32_t i, uint32_t fam)       /* page i: one of fam's native pages (a prefix of its title) */
{
    const char *const *t = native_titles(fam);
    for (; t && *t; t++)
        if (str_prefix(PAGES[i].title, *t))
            return 1;
    return 0;
}

/* Tessera: SEQ holds the generators' and ARP's pages too (they keep ARP's family, so the keys stay notes there) and
 * shows the track's MODE's only: STEP (NOTES), ARP (ARP, ARP 2), a generator (EVOLVE, FORM, TWEAK); GEN (MODE) and the
 * rest always. MODE: 0 STEP, 1 ARP (ARP's MODE not OFF), 2.. the generators (tessera.mode + 1) */
static uint32_t fam_grp(uint32_t f) { return f == FAM_ARP ? FAM_SEQ : f; }
/* The ARP button's lane: how the track's notes are shaped (Theo, 3.3, after issue #441). A generator's EVOLVE, FORM,
 * TWEAK, TWEAK 2, LENGTH, TIMING, ENERGY; a STEP track's STEP EVOLVE, TWEAK, TIMING; an ARP track's ARP 2 and TWEAK.
 * SEQ keeps what plays: GEN, NOTES, ARP (an ARP track's MODE RATE OCT GATE), PATTERN, TEMPO, PATTERNS, SONG */
static int arp_page(uint32_t i)
{
    uint32_t g;
    if (i >= NPAGES || PAGES[i].fam != FAM_ARP) return 0;
    g = PAGES[i].graph;
    return g == GR_NONE || g == GR_EVOLVE || g == GR_FORM || g == GR_TWEAK || g == GR_TWEAK2 || g == GR_NOTELEN ||
           g == GR_TIMING || g == GR_ENERGY;
}
#if TESSERA_MIDI_ONLY
/* the FX button's pages in Tessera MIDI (tm_midi_pages), in turn; their place in it + 1, 0: not one. The first TM_FX_E
 * are FX's (the effects and the routing), the rest MENU > MIDI SETUP's (the devices, crow: Theo 2026-12-02, sixteen on
 * one button were too many): FAM_TMSET, a family of its own for SELECT and the footer (fam_pages, page_nf) */
#define TM_FX_N 23u
#define TM_FX_E 10u
#define FAM_TMSET 0x30u
static uint8_t tm_set_last;                             /* MIDI SETUP's page last used (0: its first) */
/* HOME's third screen, ALL (Theo 2026-12-04, docs: the 8 tracks a row each): HOME on HOME cycles 1-4, 5-8, ALL; kept
 * when HOME is left, so HOME comes back to the screen last used */
static uint8_t tm_all;
static uint32_t tm_fx_at(uint32_t i)
{
    static const char *const ORDER[TM_FX_N] = {"ECHO", "FEEL", "VELOCITY", "PITCH", "NUDGE", "CHANNELS", "ROUTE",
                                               "PROGRAM", "PC SEQ", "MODULAR", "DEVICES", "MIDI OUT", "MIDI IN", "CLOCK", "AUDIO CLK", "THRU", "KEY TRNS",
                                               "MONITOR", "LOOPBACK", "CROW", "CROW IN", "CROW II", "TUNER"};
    uint32_t j;
    for (j = 0; i < NPAGES && j < TM_FX_N; j++)
        if (str_eq(PAGES[i].title, ORDER[j]) && PAGES[i].fam == FAM_GLO) return j + 1u;
    return 0;
}
static uint32_t tm_fx_fam(uint32_t i) { return tm_fx_at(i) > TM_FX_E ? FAM_TMSET : FAM_FX; }   /* (one of them) */
static int tm_devs_page(void)                           /* MIDI SETUP > DEVICES open (its knobs, columns, picture) */
{
    return !ui.home && !ui.menu && cur_page()->graph == GR_NONE && str_eq(cur_page()->title, "DEVICES");
}
static int tm_clk_page(void)                            /* MIDI SETUP > CLOCK open (its knobs, columns) */
{
    return !ui.home && !ui.menu && cur_page()->graph == GR_NONE && str_eq(cur_page()->title, "CLOCK");
}
static const char *tm_clk_value(uint32_t k);            /* ui_menu.c */
static void tm_clk_knob(uint32_t k, int32_t s);
static int tm_aclk_page(void)                           /* MIDI SETUP > AUDIO CLK open (its knobs, columns) */
{
    return !ui.home && !ui.menu && cur_page()->graph == GR_NONE && str_eq(cur_page()->title, "AUDIO CLK");
}
static const char *ac_value(uint32_t k, char *b);       /* midi_out.c */
static void ac_knob(uint32_t k, int32_t s);
static int tm_tuner_page(void)                          /* MIDI SETUP > TUNER open (its knobs, columns, picture; crow.c
                                                         * keeps crow's input 1 a tuner while it is drawn) */
{
    return !ui.home && !ui.menu && cur_page()->graph == GR_NONE && str_eq(cur_page()->title, "TUNER");
}
static const char *tm_tuner_value(uint32_t k, char *b); /* ui_input.c */
static void tm_tuner_knob(uint32_t k, int32_t s);
static uint32_t tm_fx_pages(uint8_t *pg, uint32_t fam)  /* FX's (FAM_FX) or MIDI SETUP's (FAM_TMSET) */
{
    uint32_t i, j, n = 0, set = fam == FAM_TMSET;
    for (i = 0; i < NPAGES; i++)
        if ((j = tm_fx_at(i)) != 0u && (j > TM_FX_E) == set) pg[j - 1u - (set ? TM_FX_E : 0u)] = (uint8_t)i, n++;
    return n;
}
#endif
static int in_fam(uint32_t i, uint32_t fam)
{
#if TESSERA_MIDI_ONLY
    if (tm_fx_at(i)) return fam_grp(fam) == FAM_FX;     /* (FX's, not GLO's: tm_midi_pages) */
#endif
    return fam_grp(PAGES[i].fam) == fam_grp(fam) && !arp_page(i);
}
static uint32_t seqm_get(uint32_t tr)
{
    tr %= NTRK;
    return tr < TESSERA_TRACKS && tessera.mode[tr] ? 1u + tessera.mode[tr] : trk[tr].p[P_AMODE] ? 1u : 0u;
}
/* the MODE knob's order (MODE values as above): STEP, ARP, CHORD first of the generators, then the rest as numbered.
 * Only the knob and its arc: the mode numbers (saves, cords, MIDI, the editor) stay */
static const uint8_t SEQM_ORDER[] = {0, 1, 1 + TESS_ENG_CHORD, 1 + TESS_ENG_TURING, 1 + TESS_ENG_EUCLID,
                                     1 + TESS_ENG_MARKOV, 1 + TESS_ENG_MORPH, 1 + TESS_ENG_GRIDS, 1 + TESS_ENG_BOUNCE,
                                     1 + TESS_ENG_AWAKE, 1 + TESS_ENG_POLY, 1 + TESS_ENG_QUAD, 1 + TESS_ENG_CONSTEL,
                                     1 + TESS_ENG_SERIES,
#if TESS_CELLS
                                     1 + TESS_ENG_CELLS,
#endif
#if TESS_GROW
                                     1 + TESS_ENG_GROW,
#endif
                                     1 + TESS_ENG_ANSWER};
_Static_assert(sizeof SEQM_ORDER == TESS_ENG_COUNT + 1u, "SEQM_ORDER: every MODE once");
static uint32_t seqm_pos(uint32_t m)                    /* a MODE value's place on the knob */
{
    for (uint32_t i = 0; i < sizeof SEQM_ORDER; i++)
        if (SEQM_ORDER[i] == m) return i;
    return 0;
}
static uint32_t seqm_arc(uint32_t m)                    /* a MODE value's arc on GEN's MODE column, 0..1000: STEP at
                                                         * 0, then ARP and the generators in the knob's order, the last
                                                         * at 1000 (Theo, 3.3: STEP and ARP had a box, not a dial) */
{
    return seqm_pos(m) * 1000u / TESS_ENG_COUNT;
}
static uint32_t gen_arc(uint32_t mode) { return seqm_arc(1u + mode); }   /* a generator's */
static void seqm_set(uint32_t tr, int32_t v);
static void seqm_step(uint32_t tr, int32_t steps)       /* the MODE knob: steps along SEQM_ORDER */
{
    int32_t i = (int32_t)seqm_pos(seqm_get(tr)) + steps;
    i = i < 0 ? 0 : i > (int32_t)TESS_ENG_COUNT ? (int32_t)TESS_ENG_COUNT : i;
    seqm_set(tr, SEQM_ORDER[i]);
}
static void seqm_set(uint32_t tr, int32_t v)
{
    static uint8_t arp_last[NTRK];                      /* ARP's MODE before STEP or a generator turned it OFF */
    tr %= NTRK;
    v = v < 0 ? 0 : v > TESS_ENG_COUNT ? TESS_ENG_COUNT : v;
    if ((uint32_t)v == seqm_get(tr)) return;
    if (tr < TESSERA_TRACKS) {
        tessera_awake_select(tr, 16u);                  /* (AWAKE's step picked: let go) */
        tessera_param_set(tr, TX_MODE, v >= 2 ? v - 1 : 0);
    }
    if (v == 1) {
        if (!trk[tr].p[P_AMODE]) {
#if TESS_ARP_X
            if (!arp_last[tr] && tr < TESSERA_TRACKS && !tessera.ar[tr].src)
                tessera.ar[tr].src = TESS_AR_AUTO;          /* (ARP picked: it plays by itself; a KEYS set before, on
                                                             * this track since power-on, is kept) */
#endif
            trk[tr].p[P_AMODE] = (int16_t)(arp_last[tr] ? arp_last[tr] : 1u);   /* (UP) */
        }
    } else if (trk[tr].p[P_AMODE]) {
        arp_last[tr] = (uint8_t)trk[tr].p[P_AMODE];
        trk[tr].p[P_AMODE] = 0;                         /* (seq.c lets its notes go) */
    }
}
#if TESS_CH_NOTES
/* CHORDS: a CHORD track with PROG USER; STEPS: a CHORD track with MOVE BY STEPS (Tessera MIDI: any CHORD track, its
 * steps' TYPE and INV play whatever MOVE BY says, their transposes with STEPS only) */
static int ch_page_on(uint32_t graph)
{
    uint32_t tr = song.sel;
    if (tr >= TESSERA_TRACKS || tessera.mode[tr] != TESS_ENG_CHORD) return 0;
#if TESSERA_MIDI_ONLY
    return graph == GR_CHCARDS ? tessera.chord[tr].prog == GEN_CH_USER : 1;
#else
    return graph == GR_CHCARDS ? tessera.chord[tr].prog == GEN_CH_USER : tessera.ch_by[tr] == TESS_CB_STEPS;
#endif
}
static uint8_t ch_card_cur, ch_step_cur;               /* the pages' cursors: a chord (its length: "+"), a step */
static uint32_t ch_card_at(void)                       /* (kept to the track shown's) */
{
    uint32_t n = gen_chord_ulen(&tessera.chord[song.sel % TESSERA_TRACKS]);
    uint32_t top = n < GEN_CH_USER_N ? n : n - 1u;
    return ch_card_cur > top ? top : ch_card_cur;
}
static uint32_t ch_steps_len(void) { return (uint32_t)tessera_param_get(song.sel % TESSERA_TRACKS, TX_CH_SLEN); }
static uint32_t ch_step_at(void) { return ch_step_cur < ch_steps_len() ? ch_step_cur : ch_steps_len() - 1u; }
#endif
#if TESS_CH_NOTES
static void ch_cards_columns(void);                     /* (ui_draw.c, ui_input.c) */
static void ch_steps_columns(void);
static void ch_cards_knob(uint32_t slot, int32_t s);
static void ch_steps_knob(uint32_t slot, int32_t s);
#endif
static int seqm_page_ok(uint32_t i)                     /* (the page shown stays until it is left, as MOTION) */
{
    const page_t *p = &PAGES[i];
    uint32_t m = seqm_get(song.sel);
    if (!ui.home && ui.page == i) return 1;
    if (p->graph == GR_EVOLVE || p->graph == GR_FORM || p->graph == GR_TWEAK || p->graph == GR_TWEAK2 ||
        p->graph == GR_NOTELEN || p->graph == GR_TIMING || p->graph == GR_ENERGY) return m >= 2u ||
        ((p->graph == GR_EVOLVE || p->graph == GR_TIMING || p->graph == GR_TWEAK) && !m) ||
        (p->graph == GR_TWEAK && m == 1u);              /* (STEP: STEP EVOLVE; TIMING's SHAPE and HUMAN; TWEAK's
                                                         * HUMAN. ARP: TWEAK's SHIFT and HUMAN) */
#if TESS_ARP_X
    if (ar_page(p)) return m == 1u && song.sel < TESSERA_TRACKS;   /* (ARP+, ARP SEQ: an ARP track's) */
#endif
    if (p->fam == FAM_ARP && p->graph == GR_NONE) return 0;   /* (ARP 2: ARP's OCT- layer, arp2_on) */
    if (p->fam == FAM_ARP && p->graph == GR_ARP) return m == 1u;
    if (p->fam == FAM_SEQ && p->graph == GR_ROLL) return m < 2u;
    if (p->fam == FAM_SEQ && p->graph == GR_STEPS) return m >= 2u;   /* PATTERN: STEP and ARP have it on GEN */
    return 1;
}
static int gen_pattern_page(const page_t *pg)          /* (params.c page_id) */
{
    return pg->fam == FAM_GEN && pg->graph == GR_STEPS && seqm_get(song.sel) < 2u;
}

#if TESS_HAS_POINTER
static uint8_t ui_csec;                                 /* (below: the sections on) */
#endif
#if TESSERA_MIDI_ONLY
/* Tessera MIDI: no sound, so no pages that shape one. Gone: the effects (FX opens the MIDI pages instead,
 * tm_midi_pages), the sound's EDIT pages and VOICE 3 (VOICE stays: how a part plays its notes on the gear), PRESETS
 * and USER (SAVE opens PROJECT), SYSTEM (voices, CPU, tuning). ENV and LFO stay, with ENV CC and LFO CC in place of
 * their DEST pages (voice.c tm_mod_tick) */
static int midi_page_gone(uint32_t i)
{
    const page_t *pg = &PAGES[i];
    if (pg->fam == FAM_FX || pg->graph == GR_BROWSE || pg->graph == GR_USER || pg->graph == GR_FMSTORE)
        return 1;
    if (str_eq(pg->title, "VOICE 3") || str_eq(pg->title, "SYSTEM"))                    /* (VOICE 3: the stereo spread; SYSTEM: voices, CPU, tuning) */
        return 1;
    return pg->fam == FAM_EDIT && !str_eq(pg->title, "VOICE") && pg->scope != SC_TMKNOBS;
}
#endif
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
static int mfx_page(uint32_t i)                         /* Cosmati's ECHO, FEEL, VELOCITY, PITCH, TIMING, CHANNELS ..
                                                         * MODULAR (params.c) */
{
    const uint8_t *d = PAGES[i].id;
    if (PAGES[i].scope == SC_TMTX) return PAGES[i].id[0] != TXID_SC_A;   /* (and its routing: CHANNELS .. MODULAR;
                                                         * SCENES, the project's, on every track) */
    return PAGES[i].fam == FAM_EDIT && PAGES[i].scope == SC_TRACK &&
           (d[0] == P_MECHO || d[0] == P_MSTRUM || (d[0] == P_MVMIN && d[1] == P_MVMAX) ||
            (d[0] == P_MDBL && d[1] == P_MDVEL) || d[0] == P_MNUDGE);
}
#endif
static int page_visible(uint32_t i)
{
#if TESSERA_MIDI_ONLY
    if (midi_page_gone(i))
        return 0;
#endif
#if TESS_HAS_POINTER
    if (PAGES[i].graph == GR_SETTINGS)                  /* SETTINGS: SETUP's page while the sections are on */
        return ui_csec;
#endif
    if (!seqm_page_ok(i))
        return 0;
#if TESS_CH_NOTES
    if (PAGES[i].graph == GR_CHCARDS || PAGES[i].graph == GR_CHSTEPS)   /* (the one shown stays until it is left) */
        return (!ui.home && ui.page == i) || ch_page_on(PAGES[i].graph);
#endif
    if (PAGES[i].graph == GR_LAND || PAGES[i].graph == GR_PERF)                      /* LANDSCAPE: the Mono look's (ui_land.c) */
        return MELODEE_LOOK;
    if (PAGES[i].graph == GR_MOD)                       /* Tessera: MODS (the cords) instead, MOD's routes become */
        return 0;                                       /* cords (cord.c cord_adopt) */
    if(PAGES[i].fam==FAM_FX && PAGES[i].scope==SC_TRACK && PAGES[i].id[0]==P_FXSEND)
        return song.g[G_FXMODE]!=0;
    if (list_gone(i))
        return 0;
    if (PAGES[i].graph == GR_MOTION)                   /* MOTION: once there is motion (Kerem: an empty page; the one
                                                         * shown stays until it is left) */
        return motion_has_lanes(TSEL) || (!ui.home && ui.page == i);
    if (PAGES[i].fam == FAM_ENV && native_titles(FAM_ENV))   /* (the track's ADSR, ENV DEST: nothing there) */
        return 0;
    if(PAGES[i].scope==SC_DRUM || PAGES[i].scope==SC_DRUMHIT)return drum_track(TSEL);
#if TESS_DLANES
    if (dl_page(&PAGES[i])) return dl_track(TSEL, song.sel);   /* (SEQ > LANE, LANE+: a drum or ATLAS track's) */
#endif
    if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] >= P_LN0 && PAGES[i].id[0] <= P_LN7)
        return drum_track(TSEL);
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
    if (mfx_page(i)) return TSEL->eng_req == ENGI_EXT;   /* an EXT track's MIDI FX, in place of its sound's pages */
    if (PAGES[i].scope == SC_ENGINE && TSEL->eng_req == ENGI_EXT) return 0;
#endif
    if (PAGES[i].scope == SC_FM6 || PAGES[i].scope == SC_FMOP)
        return TSEL->eng_req == ENGI_FM6;              /* FM6's patch, operators and functions */
    if (PAGES[i].scope == SC_ORACLE)
        return MELODEE_ORACLE && TSEL->eng_req == ENGI_ORACLE;   /* ORACLE's patch */
#if MELODEE_SLICE
    if (PAGES[i].graph == GR_SLICES)
        return SMP_USER_SLOTS && ENGINES[TSEL->eng_req % NENGINES] == &ENG_SLICE;
#else
    if (PAGES[i].graph == GR_SLICES)
        return 0;
#endif
#if MELODEE_PHASE
    if (PAGES[i].fam == FAM_EDIT && PAGES[i].id[0] >= P_FM1_ATK && PAGES[i].id[0] <= P_FM4_LEVEL)
        return (str_prefix(PAGES[i].title, "DC") || str_prefix(PAGES[i].title, "PTCH") || str_prefix(PAGES[i].title, "ENV L")) &&
               TSEL->eng_req == ENGI_PHASE && TSEL->p[P_E7];   /* PHASE's EG SPLIT pages (FM4's: never) */
#endif
    return !(PAGES[i].fam == FAM_EDIT && PAGES[i].id[0] >= P_FM1_ATK &&
             PAGES[i].id[0] <= P_FM4_LEVEL);
}

static uint32_t page_first(uint32_t fam)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (in_fam(i, fam) && page_visible(i))
            return i;
    return 0;
}

/* transient message in the top bar, right of the transport and the BPM: a + b */
#ifdef ANN_VER
static void sp_msg(const char *a, const char *b);      /* ui_speak.c */
#endif
static void ui_say(const char *a, const char *b)
{
    uint32_t n;
    str_cpy(ui.msg, a, sizeof ui.msg);
    n = str_len(ui.msg);
    str_cpy(ui.msg + n, b, sizeof ui.msg - n);
    ui.msg_t = 40;
    ui.msg2[0] = 0;
#ifdef ANN_VER
    sp_msg(a, b);                                       /* (the screen reader hears it too: ui_speak.c) */
#endif
}

static void ui_message(const char *s) { ui_say(s, ""); }

#if TESSERA_MIDI_ONLY
/* Tessera MIDI's MASTER knob (no sound to turn up: main.c reads the pot). MENU > MASTER KNOB picks what it plays: OFF
 * (nothing moves unasked), ENERGY (the project's ENERGY LEVEL), one of PERF's MACROs, USB VOL (the device's USB
 * VOLUME: the computer's audio through the FM-1, which iPadOS and macOS give no control for, #1121) or XFADE (SCENES'
 * crossfade A to B). The value is the project's or the device's, not the pot's: after power-on, another destination,
 * or the value changing elsewhere (its page or MENU row, a project load, an undo, the editor, SCENES' FOLLOW) the knob
 * picks it up only once it passes it; until then a turn names the value and the way to it. On HOME, OCT- held and
 * MASTER turned puts the value back to its neutral (0; USB VOL its default, 50 %), picked up again from there. While
 * MASTER KNOB is on, HOME's OCT- therefore moves the octave when let go, and not at all after such a turn (ui_input.c).
 * USB VOL is saved with the settings once the knob has rested TMM_REST ms: one flash write a gesture, not a step.
 * A device setting, in the favorites (row 8 byte 24: MASTER_TAG | 1.. , any other byte OFF: older firmware reads
 * USB VOL and XFADE, appended, as OFF) */
enum { TMM_OFF, TMM_ENERGY, TMM_MACRO1, TMM_USBVOL = TMM_MACRO1 + 4, TMM_XFADE, TMM_N };
#define MASTER_SAVED (favorites.factory[8][24])
#define MASTER_TAG 0xC8u
#define TMM_MOVE 4u                                     /* the pot's steps (of ~1023) it moves before it counts */
#define TMM_RESET 24u                                   /* .. with OCT- held, before the value goes to neutral */
#define TMM_REST 2000u                                  /* USB VOL: saved once the knob rests this long (ms) */
#if !MELODEE_USB_AUDIO
#define UA_VOLUME_DEFAULT 50u
static uint8_t settings_usb_volume = UA_VOLUME_DEFAULT; /* (a build without USB audio: the knob's value kept, unheard) */
#endif
static const char *const TMM_NAME[TMM_N] = {"OFF", "ENERGY", "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4", "USB VOL",
                                            "XFADE"};
static struct {
    uint16_t at;                                        /* the pot where it last counted */
    int16_t wrote;                                      /* the value as the knob last saw it */
    uint8_t dest, caught;                               /* .. of this destination (0: none seen) */
    uint8_t dn;                                         /* HOME's OCT- held: 1 its octave waiting, 2 used to reset */
    uint16_t dn_at;                                     /* .. the pot when it went down */
    uint32_t uv_at;                                     /* USB VOL set by the knob: when (|1; 0: saved) */
} tmm;
static uint32_t tm_master_dest(void)
{
    uint32_t v = (uint32_t)MASTER_SAVED - MASTER_TAG;
    return v < TMM_N ? v : TMM_OFF;
}
static void tm_master_pick(uint32_t dest) { MASTER_SAVED = (uint8_t)(dest ? MASTER_TAG + dest : 0u); }
static int32_t tm_master_value(uint32_t dest)
{
    return dest == TMM_ENERGY ? tessera.en_level : dest == TMM_USBVOL ? (int32_t)settings_usb_volume :
           dest == TMM_XFADE ? (int32_t)tessera.sc_x : tessera.macro[(dest - TMM_MACRO1) & 3u];
}
/* where OCT- held puts it back, and HOME's M is off */
static int32_t tm_master_neutral(uint32_t dest) { return dest == TMM_USBVOL ? (int32_t)UA_VOLUME_DEFAULT : 0; }
static void tm_master_set(uint32_t dest, int32_t v)
{
    if (dest == TMM_USBVOL) {                           /* (audio.c reads it each block; saved when the knob rests) */
        settings_usb_volume = (uint8_t)clamp(v, 0, 100);
        tmm.uv_at = fm1_ms | 1u;
        return;
    }
    tessera_param_set(0, dest == TMM_ENERGY ? TX_EN_LEVEL : dest == TMM_XFADE ? TX_SC_X : TX_MACRO1 + dest - TMM_MACRO1,
                      v);
}
/* the pot's place as the destination's value: its ends a little short of the pot's, ENERGY's middle held at 0 */
static int32_t tm_master_map(uint32_t dest, uint32_t k10)
{
    int32_t x = clamp((int32_t)k10 - 12, 0, 1000), v;
    if (dest == TMM_XFADE)
        return (x * 127 + 500) / 1000;
    if (dest != TMM_ENERGY)
        return (x + 5) / 10;
    v = (x + 2) / 5 - 100;
    return v >= -3 && v <= 3 ? 0 : v;
}
/* "ENERGY -40", "MACRO 2 75", "USB VOL 70%", "XFADE 64" */
static void tm_master_words(char *b, uint32_t dest, uint32_t size)
{
    int32_t v = tm_master_value(dest);
    char n[8];
    str_cpy(b, TMM_NAME[dest], size);
    str_cpy(b + str_len(b), v > 0 && dest == TMM_ENERGY ? " +" : " ", size - str_len(b));
    fmt_int(n, v);
    if (dest == TMM_USBVOL)
        str_cpy(n + str_len(n), "%", 2);
    str_cpy(b + str_len(b), n, size - str_len(b));
}
/* each main loop, the pot's reading (0 .. ~1023) */
static void tm_master_tick(uint32_t k10)
{
    uint32_t dest = tm_master_dest();
    int32_t cur, was, m;
    if (tmm.uv_at && fm1_ms - tmm.uv_at >= TMM_REST) {  /* USB VOL rested: saved (stopped; settings_poll waits) */
        tmm.uv_at = 0;
        settings_save();
    }
    if (!dest) {
        tmm.dest = 0;
        return;
    }
    cur = tm_master_value(dest);
    if (dest != tmm.dest) {                             /* power-on, picked: where the pot stands moves nothing */
        tmm.dest = (uint8_t)dest;
        tmm.at = (uint16_t)k10;
        tmm.wrote = (int16_t)cur;
        tmm.caught = 0;
        return;
    }
    if (cur != tmm.wrote) {                             /* changed elsewhere: picked up again */
        tmm.wrote = (int16_t)cur;
        tmm.caught = 0;
    }
    if (tmm.dn) {                                       /* HOME's OCT- held: a turn puts the value back to neutral */
        if (tmm.dn == 1u && (k10 > tmm.dn_at ? k10 - tmm.dn_at : tmm.dn_at - k10) >= TMM_RESET) {
            char b[24];
            tm_master_set(dest, tm_master_neutral(dest));
            tmm.wrote = (int16_t)tm_master_value(dest);
            tmm.caught = 0;
            tmm.dn = 2;
            tm_master_words(b, dest, sizeof b);
            ui_message(b);
        }
        if (tmm.dn == 2u)
            tmm.at = (uint16_t)k10;                     /* (turning on while held: nothing more) */
        return;
    }
    if ((k10 > tmm.at ? k10 - tmm.at : tmm.at - k10) < TMM_MOVE)
        return;
    was = tm_master_map(dest, tmm.at);
    m = tm_master_map(dest, k10);
    tmm.at = (uint16_t)k10;
    if (!tmm.caught) {
        if ((was - cur) * (m - cur) > 0) {              /* not there yet: the value, and the way to turn */
            char b[24];
            tm_master_words(b, dest, 13);
            str_cpy(b + str_len(b), m < cur ? " >" : " <", 3);
            if (!ui.msg_t || !str_eq(ui.msg, b))
                ui_message(b);
            return;
        }
        tmm.caught = 1;
    }
    if (m != cur) {
        tm_master_set(dest, m);
        tmm.wrote = (int16_t)tm_master_value(dest);
    }
}
#define TM_MASTER_ON_ENERGY() (tm_master_dest() == TMM_ENERGY)
/* column k of the page shown is MASTER KNOB's value (ENERGY's LEVEL, PERF's MACRO) */
static int tm_master_col(uint32_t graph, uint32_t k)
{
    uint32_t dest = tm_master_dest();
    return dest && (dest == TMM_ENERGY ? graph == GR_ENERGY && k == 2u : graph == GR_PERF && k == dest - TMM_MACRO1);
}
/* the value off its neutral (0; USB VOL its default): HOME marks it */
static int tm_master_off_neutral(void)
{
    uint32_t dest = tm_master_dest();
    return dest && tm_master_value(dest) != tm_master_neutral(dest);
}
#else
#define TM_MASTER_ON_ENERGY() 0
#endif

static int chain_busy(void) { return chain.running || chain.armed; }
/* Main loop only, with interrupts enabled. PLAY may be consumed between reads;
 * take one coherent snapshot before a flash operation or song preparation. */
static int transport_busy(void)
{
    int busy;
    fm1_irq_off();
    busy = song.playing || seq_counting() || chain_busy() || transport_req == 1u;
    fm1_irq_on();
    return busy;
}
static void chain_play_ui(void)
{
    uint32_t rc = chain_prepare();
    if (!rc) {
        ui.force = 1;
    } else if (rc >= 3u) {
        char b[8] = "A EMPTY";
        b[0] = (char)('A' + rc - 3u);
        ui_say("PATTERN ", b);
    } else {
        ui_message(rc == 1u ? "ADD A SONG ROW" : "STOP FIRST");
    }
}


static uint16_t step_midi_held;                      /* physical MIDI keys held in this entry */
static uint32_t step_midi_keys[16][4];               /* channel/source ownership, before scale and chord */
static void seq_midi_reset(void)                    /* a new page/track ends MIDI step entry */
{
    fm1_irq_off();
    step_midi_r = step_midi_w;
    step_midi_overflow = 0;
    fm1_irq_on();
    step_midi_held = 0;
    memset(step_midi_keys, 0, sizeof step_midi_keys);
}
static void undo_seal(void);
/* a page opened from FM6's map (1) or from MATRIX (2), drill_pg: OCT- goes back there (ui_input.c; tessera-notes
 * oct-taps.md); PRESETS opened from VOICE's Sound row (3), drill_pg that list: OCT+ / OCT- go back to it instead of
 * Stage (ui_browser.c browser_key); any other way to a page forgets it */
static uint8_t drill_to, drill_pg;
#if TESSERA_MIDI_ONLY
static void mx_entered(void);                           /* MATRIX opened: on the selected track's bank (ui_matrix.c) */
#endif
static void page_entered(void)
{
    drill_to = 0;
    const page_t *pg = cur_page();
#if TESSERA_MIDI_ONLY
    if (pg->graph == GR_MATRIX) mx_entered();
#endif
    if (pg->graph == GR_SCALE_PICKER && !ui.scale_picker_seen) {
        ui.scale_family = (uint8_t)(tune_scale() || uscale_on() ? SCALE_FAM_USER :
                                    SCALE_FAMILY[clamp(TSEL->p[P_SCALE], 0, SCALE_TOTAL - 1u)] + 1u);
        ui.scale_picker_seen = 1;
    }
    song.seq_mode = !ui.home && pg->fam == FAM_SEQ;
    ui.entry_open = 0;
    ui.note_pick = 0;
    ui.note_slot = 0;
    ui.note_copy = ui.note_move = 0;
    seq_midi_reset();
    ui.hot_t = 0;                                /* clear the previous page's emphasis */
    ui.act = 0;
    ui.via = 0;
    if (song.sel < TESSERA_TRACKS) tessera_awake_select(song.sel, 16u);   /* (AWAKE's step picked: let go) */
    ui.proj_new = 0;
    ui.ptc_on = 0;
    if (pg->graph == GR_BROWSE) {                /* (OCT- goes back to the sound from before: its loads, a level */
        browse_mark = browse_loads;              /* of their own) */
        undo_seal();
    }
    ui.force = 1;
}

static int step_on(const step_t *st) { return st->time == ST_NOTE && (st->n || st->hit); }

static void step_clear(step_t *st)
{
    st->n = 0;
    st->time = ST_REST;
    st->flags = 0;
    st->vel = 0;
    st->hit = st->acc = 0;
    st->probability = 0;
}

/* ------------------------------------------------------- the DRUM grid --- */
/* SEQ > STEP on a DRUM track is the grid: 8 lanes x the 16 steps of a page. The white keys are the
 * steps of the page shown (a tap toggles the selected lane there), black keys 1..8 select the lane (and play
 * it), black key 9 held is ACC (white keys toggle accents, their LEDs show them), black keys 10 / 11 the page
 * down / up. KNOB 1 STEP, 2 LANE, 3 HIT, 4 ACC edit the cursor step. A sound load never converts the
 * steps: the grid shows a step's notes on their lanes (eng_drum.c step_lanes) and an edit makes the lane its
 * own (grid_own). Live recording on a DRUM track writes hits (seq.c rec_note) */
static int notes_have_recording(const track_t *t);
static int grid_on(void) { return !ui.home && !ui.menu && !ui.confirm && (cur_page()->graph == GR_ROLL || cur_page()->graph == GR_DRUMHIT) && drum_track(TSEL) && (cur_page()->scope==SC_DRUMHIT || !notes_have_recording(TSEL) || (song.playing && (song.rec & (1u << song.sel)))); }   /* (NOTES, DRUM HIT) */

/* black key place p (seq.c key_place) held, 0 = not */
static int black_held(uint32_t p)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (key_black(k) && key_place(k) == p)
            return (int)(((fm1_in.notes & ~kb_layer) >> k) & 1u);
    return 0;
}

/* lane l of step s from now on is its hit alone: the step's lane notes become hits (nothing sounds different),
 * a note of another pitch on the lane (a low tom 41) becomes the lane's own */
static void grid_own(step_t *s, uint32_t l)
{
    uint32_t k, j = 0;
    step_to_grid(s);
    for (k = 0; k < s->n; k++)
        if (drum_lane(s->note[k]) == l)
            s->hit |= (uint8_t)(1u << l);
        else
            s->note[j++] = s->note[k];
    for (k = j; k < 4u; k++)
        s->note[k] = 0;
    s->n = (uint8_t)j;
}

/* lane l of step i: on 1, off 0, toggled 2 */
static void grid_hit(track_t *t, uint32_t i, uint32_t l, uint32_t on)
{
    step_t *s = &t->step[i % NSTEP];
    uint32_t b = 1u << (l % NLANE);
    s->flags &= (uint8_t)~SF_RECORDED;
    if (on == 2u)
        on = !(step_lanes(s) & b);
    if (s->time != ST_NOTE) {                    /* a REST or a TIE: an empty step (nothing to turn off) */
        if (!on)
            return;
        step_clear(s);
        s->time = ST_NOTE;
    }
    grid_own(s, l % NLANE);
    if (on) {
        s->hit |= (uint8_t)b;
    } else {
        s->hit &= (uint8_t)~b;
        s->acc &= (uint8_t)~b;
        if (!s->n && !s->hit)
            step_clear(s);
    }
}

/* the accent of lane l at step i (on 1, off 0, toggled 2); an accent on an empty lane adds the hit */
static void grid_acc(track_t *t, uint32_t i, uint32_t l, uint32_t on)
{
    step_t *s = &t->step[i % NSTEP];
    uint32_t b = 1u << (l % NLANE);
    if (on == 2u)
        on = !(step_accents(s) & b);
    if (on)
        grid_hit(t, i, l, 1);
    if (!(step_lanes(s) & b))
        return;
    grid_own(s, l % NLANE);
    if (s->flags & SF_ACCENT) {                  /* a step accent: each hit's own from now on */
        s->acc |= s->hit;
        s->flags &= (uint8_t)~SF_ACCENT;
    }
    s->acc = (uint8_t)(on ? s->acc | b : s->acc & ~b);
}

/* SEQ cursor: wraps inside the pattern length, the bank follows, a step entry ends */
static void notes_preview(void);
static void notes_preview_start(uint32_t midi);
static uint32_t drum_hit_selected(void);
static void cursor_set(int32_t c)
{
    int32_t len = TSEL->p[P_SLEN] > 0 ? TSEL->p[P_SLEN] : 1;
    ui.cursor = (uint8_t)((c % len + len) % len);
    ui.bank = (uint8_t)(ui.cursor / 16u);
    ui.entry_open = 0;
    ui.note_pick = 0;
    ui.note_slot = 0;
    notes_preview();
}

static void cursor_fix(void)                           /* LEN got shorter: onto the last step */
{
    if (ui.cursor >= (uint32_t)TSEL->p[P_SLEN])
        cursor_set(TSEL->p[P_SLEN] - 1);
}

static void note_name(char *b, uint32_t n)
{
    if (micro_active(TSEL)) {
        int32_t d = (int32_t)n - 60, count = micro_scale(TSEL)->count, cycle = micro_floor(d, count);
        b[0] = 'D';
        fmt_int(b + 1, d - cycle * count + 1);
        if (cycle) {
            uint32_t at = str_len(b);
            b[at] = cycle < 0 ? '-' : '+';
            fmt_int(b + at + 1, cycle < 0 ? -cycle : cycle);
        }
        return;
    }
    str_cpy(b, N_NOTE[n % 12u], 4);
    fmt_int(b + str_len(b), (int32_t)(n / 12u) - 1);
}

static uint32_t fam_pages(uint32_t fam, uint8_t *pg);
#if TESS_HAS_POINTER
/* A front end's own section buttons (Cosmati's shell, tess_core_key_words on; tess_core.h TESS_SEC_*): the pages
 * grouped by what they do, not by the FM-1 button they share. GEN: the generator, NOTES, ARP, PATTERN, MOTION; SOUND:
 * PRESETS (the sound browser, SAVE's too: Theo 2026-11-27), the engine's pages, then ENV's; MOD: LFO's family (MODS, MATRIX, LFOs, ORGANIC); FX; SHAPE: EVOLVE .. ENERGY; PIECE:
 * ENTRIES, CHAIN, PIECE, LANDSCAPE, PATTERNS, SONG; MIX: MIXER, PERF; SCALE: SCL's family; SETUP: TEMPO, SYSTEM, MIDI
 * IN / OUT. HOME and SAVE stay the FM-1's. While on, a section's pages are the footer's tabs and what SELECT turns
 * (fam_pages of FAM_CS + the section); the page list, its families and the FM-1's buttons are unchanged */
enum { UI_SEC_GEN, UI_SEC_SOUND, UI_SEC_MOD, UI_SEC_FX, UI_SEC_SHAPE, UI_SEC_PIECE, UI_SEC_MIX, UI_SEC_SCALE,
       UI_SEC_SETUP, UI_SEC_N };                       /* (tess_core.h's TESS_SEC_*) */
#define FAM_CS 0x40u                                  /* (fam_pages: FAM_CS + a section, a section's pages) */
static uint8_t ui_csec;                                 /* 1: the sections (tess_core_key_words) */
static uint8_t cs_last[UI_SEC_N];                     /* the page last used in each section (0: none yet) */
static uint32_t cs_of(uint32_t i)                       /* page i's section, UI_SEC_N: none (HOME, SAVE, TRACKS) */
{
    const page_t *p = &PAGES[i];
    uint32_t g = p->graph;
    switch (p->fam) {
    case FAM_FX: return UI_SEC_FX;
    case FAM_LFO: return UI_SEC_MOD;
    case FAM_EDIT: case FAM_ENV: return UI_SEC_SOUND;
    case FAM_SCL: return UI_SEC_SCALE;
    case FAM_SAVE: return g == GR_BROWSE ? UI_SEC_SOUND : UI_SEC_N;   /* (USER, PROJECT: SAVE's alone) */
    case FAM_GLO:
#if TESS_MIDI_FX
        if (p->scope == SC_TMTX && p->id[0] == TXID_SC_A) return UI_SEC_MIX;   /* (SCENES: beside MIXER, PERF) */
#endif
        return g == GR_TRK || g == GR_PERF ? UI_SEC_MIX :
               g == GR_PIECE || g == GR_CHAIN || g == GR_ENTRIES || g == GR_LAND || (CORE_TRACKS > 4 && g == GR_MOVES) ?
                   UI_SEC_PIECE : UI_SEC_SETUP;
    case FAM_SEQ:
        return g == GR_PATGRID || g == GR_SONG ? UI_SEC_PIECE : g == GR_NONE ? UI_SEC_SETUP : UI_SEC_GEN;
    case FAM_ARP:
        return arp_page(i) && g != GR_NONE ? UI_SEC_SHAPE : UI_SEC_GEN;
    }
    return UI_SEC_N;
}
/* section s's pages, in order (SOUND: PRESETS, the engine's, then ENV's; SETUP: SETTINGS, then TEMPO, then GLO's) */
static uint32_t cs_pages(uint32_t s, uint8_t *pg)
{
    uint32_t pass, i, n = 0;
    for (pass = 0; pass < 3u; pass++)
        for (i = 0; i < NPAGES; i++) {
            uint32_t f = PAGES[i].fam, at = s == UI_SEC_SOUND ? (PAGES[i].graph == GR_BROWSE ? 0u : f == FAM_ENV ? 2u : 1u) :
                                            s == UI_SEC_SETUP ? (PAGES[i].graph == GR_SETTINGS ? 0u : f == FAM_GLO ? 2u : 1u) : 0u;
            if (cs_of(i) == s && at == pass && page_visible(i)) pg[n++] = (uint8_t)i;
        }
    return n;
}
/* section s's button: from elsewhere the page last used there (first time its first), again the next, after the last
 * the first (as open_family) */
static void cs_open(uint32_t s)
{
    uint8_t pg[NPAGES];
    uint32_t n = s < UI_SEC_N ? cs_pages(s, pg) : 0u, k, last;
    if (!n) return;
    for (k = 0; k < n && pg[k] != ui.page; k++) {}
    if (!ui.home && k < n) ui.page = pg[(k + 1u) % n];
    else {
        last = cs_last[s];
        for (k = 0; k < n && pg[k] != last; k++) {}
        ui.page = pg[k < n ? k : 0u];
    }
    cs_last[s] = ui.page;
    ui.fam_last[fam_grp(PAGES[ui.page].fam)] = ui.page;
    ui.home = 0;
    page_entered();
    ui.via = (uint8_t)fam_grp(PAGES[ui.page].fam);
}
/* the page map (tess_core.c TESS_ZONE_MAP): section s's page k, as its button would show it */
static void cs_go(uint32_t s, uint32_t k)
{
    uint8_t pg[NPAGES];
    uint32_t n = s < UI_SEC_N ? cs_pages(s, pg) : 0u;
    if (k >= n) return;
    ui.page = pg[k];
    cs_last[s] = ui.page;
    ui.fam_last[fam_grp(PAGES[ui.page].fam)] = ui.page;
    ui.home = 0;
    page_entered();
    ui.via = (uint8_t)fam_grp(PAGES[ui.page].fam);
}
#endif
/* the ENV / LFO whose pages SELECT turns (fam_pages) on an engine with its own (native_titles); 0: the page's family's
 * (in_fam). From EDIT the engine's own pages are EDIT's. The sections on: the page's section (FAM_CS + it) */
static uint32_t page_nf(void)
{
    uint32_t fam = fam_grp(cur_page()->fam);
#if TESS_HAS_POINTER
    if (ui_csec && cs_of(ui.page) < UI_SEC_N) return FAM_CS + cs_of(ui.page);
#endif
    if ((ui.via == FAM_ENV || ui.via == FAM_LFO) && native_page(ui.page, ui.via)) return ui.via;
#if TESSERA_MIDI_ONLY
    if (tm_fx_at(ui.page)) return tm_fx_fam(ui.page);   /* (FX's pages, MIDI SETUP's: tm_midi_pages) */
#endif
    if (arp_page(ui.page)) return FAM_ARP;              /* (ARP, ARP 2: fam_pages) */
    return (fam == FAM_ENV || fam == FAM_LFO) && native_titles(fam) ? fam : 0u;
}
/* SELECT: the open section's pages, both ways, stopping at the first and the last (the group's button wraps, the knob
 * does not: Theo 2026-11-26; pages the track does not show skipped). On an engine with its
 * own ENV / LFO (FM6): from ENV or LFO the pages that button visits (fam_pages), so ENV's EG pages do not run on into
 * EDIT's; from EDIT all of EDIT's, its EG pages among them */
static void page_scroll(int32_t dir)
{
    uint32_t fam = fam_grp(cur_page()->fam), n, i = ui.page, nf = page_nf();
    if (nf) {
        uint8_t pg[NPAGES];
        uint32_t k;
        n = fam_pages(nf, pg);
        for (k = 0; k < n && pg[k] != ui.page; k++) {}
        if (!n)
            return;
        i = k >= n ? pg[0] : dir > 0 ? pg[k + (k + 1u < n)] : pg[k - (k > 0u)];
        fam = nf;
    } else {
        for (n = i; (dir > 0 ? ++n < NPAGES : n-- > 0u) && !(in_fam(n, fam) && page_visible(n));) {}
        if (n < NPAGES)
            i = n;
    }
    if (i == ui.page)
        return;
    ui.page = (uint8_t)i;
#if TESSERA_MIDI_ONLY
    if (fam == FAM_TMSET) {                             /* (MIDI SETUP's: its own last, FX's family for the rest) */
        tm_set_last = ui.page;
        fam = FAM_FX;
        page_entered();
        ui.via = (uint8_t)fam;
        return;
    }
#endif
#if TESS_HAS_POINTER
    if (fam >= FAM_CS) {                                /* (a section's: its last, and the page's family's) */
        cs_last[fam - FAM_CS] = ui.page;
        fam = fam_grp(PAGES[i].fam);
    }
#endif
    ui.fam_last[fam] = ui.page;
    page_entered();
    ui.via = (uint8_t)fam;
}

/* the pages a family's button visits, in order: on an engine with its own (native_titles) ENV its pages only, LFO
 * the family's then its own; n = 0: none */
static uint32_t fam_pages(uint32_t fam, uint8_t *pg)
{
    uint32_t i, n = 0;
#if TESSERA_MIDI_ONLY
    if (fam == FAM_FX || fam == FAM_TMSET) return tm_fx_pages(pg, fam);
#endif
#if TESS_HAS_POINTER
    if (fam >= FAM_CS) return cs_pages(fam - FAM_CS, pg);
#endif
    for (i = 0; fam == FAM_ENV && i < NPAGES; i++)
        if (native_page(i, fam) && page_visible(i))
            pg[n++] = (uint8_t)i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == fam && page_visible(i) && !native_page(i, fam) && (fam != FAM_ARP || arp_page(i))
#if TESSERA_MIDI_ONLY
            && !tm_fx_at(i)                             /* (FX's, not GLO's: tm_midi_pages) */
#endif
            )
            pg[n++] = (uint8_t)i;
    for (i = 0; fam == FAM_LFO && i < NPAGES; i++)
        if (native_page(i, fam) && page_visible(i))
            pg[n++] = (uint8_t)i;
    return n;
}
static int fam_has(uint32_t fam, uint32_t page)         /* page: one the family's button visits */
{
    return page < NPAGES && (native_page(page, fam) || PAGES[page].fam == fam) && page_visible(page);
}

/* a group's button: from elsewhere the page last used there (first time its first; SAVE always USER), again the next
 * one, after the last the first (the button wraps; SELECT stops at the ends: page_scroll). One routine for every
 * group (Theo 2026-11-26: the buttons act alike) */
#if TESSERA_MIDI_ONLY
/* Tessera MIDI's FX button (no effects): ECHO .. TIMING (the MIDI FX), CHANNELS, ROUTE, PROGRAM, in turn: its own
 * family (fam_pages FAM_FX, page_nf, so SELECT, the footer's tabs and the position count these, not GLO's), from
 * elsewhere the one last used. MENU > MIDI SETUP opens the rest (tm_setup_open) */
static int tm_midi_pages(void)
{
    uint8_t pg[TM_FX_N];
    uint32_t k, n = tm_fx_pages(pg, FAM_FX);
    if (n < TM_FX_E) return 0;
    for (k = 0; k < n && pg[k] != ui.page; k++) {}
    if (!ui.home && k < n) ui.page = pg[(k + 1u) % n];
    else {
        for (k = 0; k < n && pg[k] != ui.fam_last[FAM_FX]; k++) {}
        ui.page = pg[k < n ? k : 0u];
    }
    ui.fam_last[FAM_FX] = ui.page;
    ui.home = 0;
    page_entered();
    ui.via = (uint8_t)FAM_FX;
    return 1;
}
static void tm_setup_open(void)                         /* MENU > MIDI SETUP: its page last used, first time DEVICES */
{
    uint8_t pg[TM_FX_N];
    uint32_t k, n = tm_fx_pages(pg, FAM_TMSET);
    if (!n) return;
    for (k = 0; k < n && pg[k] != tm_set_last; k++) {}
    ui.page = tm_set_last = pg[k < n ? k : 0u];
    ui.home = 0;
    page_entered();
    ui.via = (uint8_t)FAM_FX;
}
#endif
static void open_family(uint32_t fam)
{
#if TESSERA_MIDI_ONLY
    if (fam == FAM_FX && tm_midi_pages())
        return;
#endif
    if (fam == FAM_ARP || ((fam == FAM_ENV || fam == FAM_LFO) && native_titles(fam))) {   /* ARP's lane (ui.c
                                                         * arp_page); ENV / LFO of FM6 */
        uint8_t pg[NPAGES];
        uint32_t n = fam_pages(fam, pg), k, last = ui.fam_last[fam];
        for (k = 0; k < n && pg[k] != ui.page; k++) {}
        if (!n)
            return;
        if (!ui.home && k < n)
            ui.page = pg[(k + 1u) % n];                 /* again: the next one */
        else if (fam == FAM_ARP) {                      /* the page last used, first time the lane's first (ARP 2 is
                                                         * ARP's OCT- layer, not listed) */
            for (k = 0; k < n && pg[k] != last; k++) {}
            if (k >= n)
                for (k = 0; k < n && PAGES[pg[k]].graph != GR_NONE; k++) {}
            ui.page = pg[k < n ? k : 0u];
        } else                                          /* the page last used (ENV: the engine's), else the first */
            ui.page = (fam == FAM_LFO || native_page(last, fam)) && fam_has(fam, last) ? (uint8_t)last : pg[0];
    } else if (!ui.home && in_fam(ui.page, fam)) {   /* same button again: next page */
        uint32_t n, i = ui.page;
        for (n = 0; n < NPAGES; n++) {
            i = (i + 1u) % NPAGES;
            if (in_fam(i, fam) && page_visible(i)) break;
        }
        ui.page = (uint8_t)i;
    } else if (fam == FAM_SAVE && !TESSERA_MIDI_ONLY) {   /* (Tessera MIDI: no sounds to save; SAVE: PROJECT, below) */
        uint32_t i;
        for (i = 0; i < NPAGES; i++)
            if (PAGES[i].graph == GR_USER) break;
        ui.page = (uint8_t)i;                         /* SAVE enters the sound save screen directly (always: the quick
                                                       * save SAVE, OCT+, OCT+, OCT+ is muscle memory) */
    } else {
        ui.page = ui.fam_last[fam] && in_fam(ui.fam_last[fam], fam) && page_visible(ui.fam_last[fam]) ? ui.fam_last[fam]
                                                                          : (uint8_t)page_first(fam);
    }
    ui.fam_last[fam] = ui.page;
    ui.home = 0;
    page_entered();
    ui.via = (uint8_t)fam;
    if (fam == FAM_SAVE && cur_page()->graph == GR_USER)
        slot_save_sheet();                       /* SAVE: USER; OCT+ then its slot's sheet on Save here (ui_slots.c) */
}

static void go_home(void)
{
    ui.home = 1;
    drill_to = 0;
    ui.entry_open = 0;
    ui.hot_t = 0;
    song.seq_mode = 0;
    ui.force = 1;
}

/* ------------------------------------------------------- track setup --- */
static int seq_is_empty(const track_t *t)
{
    uint32_t i;
    for (i = 0; i < NSTEP; i++)
        if (t->step[i].n || t->step[i].hit)
            return 0;
    return 1;
}

/* UNDO of loads. A sound load (a factory or user preset, an engine jump, TOOLS INIT, the editor's PRESET / G_ENGSEL /
 * UP_LOAD) changes the sound only; a Capture changes the steps and the pattern
 * parameters only. Each first copies the track as it was into a level; EDIT held swaps back what the latest level's
 * loads changed (held again: the level before, EDIT + OCT+ redoes), so steps recorded after a sound load, or a sound
 * edited after a pattern load, stay as they are. Loads in a row on one track with nothing changed in between (the
 * PRESETS knob through the list, one pattern after the other, an editor audition) keep the copy from before the first,
 * so the undo goes back past the whole browse. Eight levels fit in ordinary SRAM,
 * leaving the data cache available for flash reads. Not snapshotted: power-on, projects (a project load drops them all) */
enum { UNDO_SOUND = 1, UNDO_PAT = 2 };
#include "step_snapshot.h"
typedef struct {
    uint8_t trk;                 /* track + 1, 0 = nothing to undo */
    uint8_t keep;                /* the track is as the last load left it (after): a next load keeps the copy */
    uint8_t what;                /* UNDO_SOUND | UNDO_PAT: what the loads since the copy changed (undo_step) */
    uint8_t eng, preset, user, user_native, patn;
    uint8_t gmode;               /* a print (capture_take on a generator track): its SEQ MODE + 1; on an ARP track
                                  * 0x80 | ARP's MODE (0x80 alone: STEP, the redo's); 0 = not one */
    uint8_t fm6[FP_SIZE + 1u];   /* the track's complete patch */
    uint8_t oracle[OR_N];        /* .. and its ORACLE patch */
    drum_patch_t drum;
    int16_t p[P_COUNT];
    step_snapshot_t step[NSTEP];
    motion_store_t motion_backup; /* one track only, swaps with the shared event pool on undo */
    uint32_t pattern_gen;
    uint32_t after;              /* track_sig right after the last load */
    uint32_t pat;                /* pat_sig[] of the copy */
    uint32_t t_ms;               /* time of the last load (the editor's SETs after it belong to it) */
} undo_t;
#define UNDO_LV_MAX 8u
_Static_assert(UNDO_LV_MAX * sizeof(undo_t) <= UI_CACHE_BYTES, "undo levels fit the cache RAM's UI part");
static undo_t undo_sram[UNDO_LV_MAX] __attribute__((section(".pool")));
static undo_t *undo_lv = undo_sram;
static uint8_t undo_nlv = UNDO_LV_MAX, undo_top, undo_cnt;   /* levels; undoable 0 .. top-1, redoable top .. cnt-1 */
static undo_t *undo_last(void) { return &undo_lv[undo_top ? undo_top - 1u : 0u]; }
#define undo (*undo_last())      /* the latest level (tests, the layers: undo.keep); none: level 0 */
static void undo_clear(void) { undo_top = undo_cnt = 0; undo_lv[0].trk = undo_lv[0].keep = 0; }
static void undo_levels(void)    /* the cache RAM's UI part once it is there (boot self-test passed) */
{
    uint8_t *c = ui_cache();
    if (c && undo_lv == undo_sram) {
        undo_lv = (undo_t *)(void *)c;
        undo_nlv = UNDO_LV_MAX;
        undo_clear();
    }
}
static uint8_t undo_depth;       /* loads nest (an engine jump loads its first preset): the outer one counts;
                                  * melodee_init / project_load raise it to take no copy at all */
static uint32_t pat_sig[NTRK];   /* steps_sig of the pattern the last pattern load put into each track: such
                                  * steps, untouched, are replaced by the next pattern without asking */
static uint8_t pat_last[NTRK];   /* that pattern's list index + 1, 0 = none */

static uint32_t fnv(uint32_t h, const void *p, uint32_t n)
{
    const uint8_t *b = (const uint8_t *)p;
    while (n--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
static uint32_t steps_sig(const track_t *t) { return fnv(2166136261u, t->step, sizeof t->step); }
static uint32_t track_sig(const track_t *t)      /* the sound (an FM6 track's patch too), the steps */
{
    uint8_t id[4] = {t->eng_req, t->preset, t->user, t->user_native};
    uint32_t h = fnv(fnv(steps_sig(t), t->p, sizeof t->p), id, 3), k = trk_index(t);
    h = fnv(h, fm6_patch[k], sizeof fm6_patch[k]); /* (a patch the editor sent between two loads) */
    h = fnv(h, or_patch_of(t), OR_N);
    h = fnv(h,&drum_patch[k],sizeof(drum_patch_t));
    for (uint32_t j = 0; j < motion.count; j++)
        if ((motion.event[j].place >> 6) == k) h = fnv(h, &motion.event[j], sizeof motion.event[j]);
    return h ^ ((motion.on >> k) & 1u);
}

static const param_desc_t *home_param(uint32_t k,int16_t **vp);
static int scale_shared(uint32_t id);
static struct {
    uint8_t active, track, count, native;
    int16_t *ptr[P_COUNT+G_COUNT], value[P_COUNT+G_COUNT];
    uint8_t fm[FP_SIZE+1u], fn[FM6_NFN], on, oracle[OR_N];
} momentary;
static void momentary_restore(void)
{
    if(!momentary.active)return;
    uint32_t tr=momentary.track;fm1_irq_off();
    if(momentary.native==1){fm6_put_patch(tr,momentary.fm,0);memcpy(fm6_fn[tr],momentary.fn,FM6_NFN);fm6_on[tr]=momentary.on;}
    if(momentary.native==2)memcpy(or_patch[tr],momentary.oracle,OR_N);
    for(uint32_t i=0;i<momentary.count;i++)*momentary.ptr[i]=momentary.value[i];
    momentary.active=momentary.count=momentary.native=0;fm1_irq_on();ui.force=1;
}
static const page_t *stage_page(void);
static void momentary_take(uint32_t slot)
{
    const page_t *pg=ui.home?stage_page():cur_page();int16_t *vp;const param_desc_t *d;   /* (HOME: Stage's knobs) */
    if(!(fm1_in.buttons&(1u<<panel.btn[B_LFO])) || pg->graph==GR_FMSTORE)return;
    d=page_desc(pg,slot,&vp);
    if(!d || !vp || d->max==d->min)return;
    uint32_t native=pg->scope==SC_FM6 || pg->scope==SC_FMOP?1:pg->scope==SC_ORACLE?2:0;
    if(!native && pg->scope!=SC_TRACK && pg->scope!=SC_ENGINE &&
       !(pg->scope==SC_GLOBAL && (pg->id[slot]<=G_SWING)))return;
    if(!native && pg->scope==SC_TRACK && scale_shared((uint32_t)(vp-TSEL->p)))return;
    if(!momentary.active){momentary.track=song.sel;momentary.active=1;}
    if(native && !momentary.native){
        uint32_t tr=song.sel;fm1_irq_off();momentary.native=(uint8_t)native;
        memcpy(momentary.fm,fm6_patch[tr],sizeof momentary.fm);memcpy(momentary.fn,fm6_fn[tr],FM6_NFN);momentary.on=fm6_on[tr];
        memcpy(momentary.oracle,or_patch_of(&trk[tr]),OR_N);
        fm1_irq_on();
    }
    if(!native){uint32_t i;for(i=0;i<momentary.count && momentary.ptr[i]!=vp;i++);
        if(i==momentary.count && i<P_COUNT+G_COUNT){momentary.ptr[i]=vp;momentary.value[i]=*vp;momentary.count++;}}
    ui.pg_down&=(uint16_t)~(1u<<panel.btn[B_LFO]);
}
static void load_begin(track_t *t, uint32_t what)
{
    undo_t *u;
    momentary_restore();
    uint32_t i = trk_index(t);
    if (what & UNDO_SOUND)
        cord_sound_load(i);                             /* (Tessera: the cords its last sound brought go: cord.c) */
    if (undo_depth++)
        return;
    browse_loads++;
    motion_restore(t);
    undo_levels();
    u = undo_last();
    if (undo_top && u->keep && u->pattern_gen == t->pattern_gen && u->trk == i + 1u && track_sig(t) == u->after) {
        u->what |= (uint8_t)what;                 /* browsing on: the copy from before the first load stays */
        motion_reset(t);
        return;
    }
    u->keep = 0;
    if (undo_top == undo_nlv) {                   /* full: the oldest level goes (no memmove in libc.c) */
        uint32_t k;
        for (k = 0; k + 1u < undo_nlv; k++)
            memcpy(&undo_lv[k], &undo_lv[k + 1u], sizeof *undo_lv);
        undo_top--;
    }
    u = &undo_lv[undo_top++];                     /* a new level (the redoable ones go) */
    undo_cnt = undo_top;
    u->trk = (uint8_t)(i + 1u);
    u->keep = 0;
    u->pattern_gen = t->pattern_gen;
    u->what = (uint8_t)what;
    u->gmode = 0;
    u->eng = t->eng_req;
    u->preset = t->preset;
    u->user = t->user;
    u->user_native=t->user_native;
    memcpy(u->p, t->p, sizeof u->p);
    step_snapshot_save(u->step, t->step);
    memcpy(u->fm6, fm6_patch[i], FP_SIZE);
    memcpy(u->oracle, or_patch_of(t), OR_N);
    u->drum=drum_patch[i];
    u->pat = pat_sig[i];
    u->patn = pat_last[i];
    motion_snapshot_track(t, &u->motion_backup);
    motion_reset(t);
}

static void load_end(track_t *t)
{
    if (--undo_depth || !undo_top)
        return;
    motion_rebase(t);
    undo.after = track_sig(t);
    undo.keep = 1;
    undo.t_ms = fm1_ms;
}

/* the editor's SET right after a load on the selected track (an audition: G_ENGSEL, then the patch's
 * values): part of that load, the copy from before it stays */
static void load_extend(track_t *t)
{
    if (undo_top && undo.keep && undo.trk == trk_index(t) + 1u && fm1_ms - undo.t_ms < 1500u) {
        undo.after = track_sig(t);
        undo.t_ms = fm1_ms;
    }
}

static int param_kept(uint32_t i);
static int note_clear_history(int redo);

/* EDIT held (redo 0) / EDIT + OCT+ (redo 1): what a level's loads changed (what) and its copy change places, so its
 * redo is the same swap. The sound: engine, preset and its parameters (not param_kept); the pattern: the steps and LEN
 * DIV SWING GATE. The mix (LEVEL PAN MUTE) stays: no load changes it */
static void undo_step(int redo)
{
    if(note_clear_history(redo))return;
    track_t *t;
    undo_t *u;
    uint32_t i;
    char b[4] = {'T', 0, 0, 0};
    if (redo ? undo_top >= undo_cnt : !undo_top) {
        ui_message(redo ? "NOTHING TO REDO" : "NOTHING TO UNDO");
        return;
    }
    u = &undo_lv[redo ? undo_top : undo_top - 1u];
    t = &trk[(u->trk - 1u) % NTRK];
    if (u->pattern_gen != t->pattern_gen) { undo_clear(); ui_message(redo ? "NOTHING TO REDO" : "NOTHING TO UNDO"); return; }
    motion_restore(t);
    motion_store_t current_motion;
    motion_snapshot_track(t, &current_motion);
    if (motion_replace_track(t, &u->motion_backup) != 0) {
        ui_message("MOTION FULL");
        return;
    }
    u->motion_backup = current_motion;
    fm1_irq_off();                                /* the audio ISR must not see half a sound */
    if (u->what & UNDO_SOUND) {
        uint8_t e = t->eng_req, pr = t->preset, us = t->user, un=t->user_native;
        panic_req |= (uint8_t)(1u << trk_index(t));
        t->eng_req = u->eng;
        t->preset = u->preset;
        t->user = u->user;
        t->user_native=u->user_native;
        u->eng = e;
        u->preset = pr;
        u->user = us;
        u->user_native=un;
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept(i)) {
                int16_t v = t->p[i];
                t->p[i] = u->p[i];
                u->p[i] = v;
            }
    }
    if (u->what & UNDO_PAT) {
        uint32_t ps = pat_sig[trk_index(t)];
        uint8_t pn = pat_last[trk_index(t)];
        pat_sig[trk_index(t)] = u->pat;
        u->pat = ps;
        pat_last[trk_index(t)] = u->patn;
        u->patn = pn;
        for (i = P_SLEN; i <= P_SGATE; i++) {
            int16_t v = t->p[i];
            t->p[i] = u->p[i];
            u->p[i] = v;
        }
        for (i = 0; i < NSTEP; i++) {
            step_t s = t->step[i];
            t->step[i] = step_snapshot_get(&u->step[i]);
            step_snapshot_put(&u->step[i], &s);
        }
        if (u->gmode & 0x80u) {                         /* a print of the ARP: the ARP back (its redo: STEP again) */
            uint8_t m = (uint8_t)t->p[P_AMODE];
            t->p[P_AMODE] = (int16_t)(u->gmode & 0x7Fu);
            u->gmode = (uint8_t)(0x80u | m);
        } else if (u->gmode && trk_index(t) < TESSERA_TRACKS) {   /* a print: the generator back (its redo: STEP again) */
            uint8_t m = tessera.mode[trk_index(t)];
            tessera_mode_set(trk_index(t), u->gmode - 1u);
            u->gmode = (uint8_t)(m + 1u);
        }
    }
    fm1_irq_on();
    if (u->what & UNDO_SOUND) {                 /* FM6: the track's patch as it was (edited, a project's, a
                                                   * converted DIGITAL sound), preserved with the sound */
        uint32_t tr = trk_index(t);
        uint8_t v[FP_SIZE + 1u];
        memcpy(v, fm6_patch[tr], FP_SIZE);
        fm6_set_patch(tr, u->fm6);
        memcpy(u->fm6, v, FP_SIZE);
        {drum_patch_t dp=drum_patch[tr];drum_patch[tr]=u->drum;u->drum=dp;}
        {uint8_t o[OR_N];memcpy(o,or_patch_of(t),OR_N);fm1_irq_off();memcpy(or_patch[tr],u->oracle,OR_N);fm1_irq_on();memcpy(u->oracle,o,OR_N);}
    }
    u->keep = 0;                                /* the next load copies the track as it is now */
    undo_top = (uint8_t)(redo ? undo_top + 1u : undo_top - 1u);
    if (undo_top) undo_lv[undo_top - 1u].keep = 0;
    if (t == TSEL)
        sync_reload = 1;
    b[1] = (char)('1' + trk_index(t));
    ui_say(redo ? "REDO " : "UNDO ", b);
    ui.force = 1;
}
static void undo_swap(void) { undo_step(0); }
static void undo_seal(void) { if (undo_top) undo_lv[undo_top - 1u].keep = 0; }   /* the next load: a level of its own */

static void track_defaults_steps(track_t *t)
{
    uint32_t i, guard = motion_guard();
    recording_clear(t);
    motion_reset(t);
    for (i = 0; i < NSTEP; i++)
        step_clear(&t->step[i]);
    motion_unguard(guard);
}

/* the track's settings, not the sound's: what a sound load (factory or user preset, an engine jump,
 * TOOLS INIT) leaves alone. The mix (LEVEL, PAN, MUTE: the TRACKS faders), the arpeggiator (ARP, ARP 2),
 * the scale and key map (SCL), the pattern parameters (LEN, DIV, SWING, GATE),
 * which chops whatever the track plays in time with its sequencer */
static int param_kept(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE || (i >= P_AMODE && i <= P_SGATE) ||
           i == P_CHRD || i == P_VOIC || i == P_MPCDEG || i == P_RECQ || param_fx(i) || param_fx_send(i);
}

/* SCL is the song's: one scale for every part, kept the same in each track's own slots (the formats and the editor
 * keep them per track). QNT and the MPC degree too while QNT LINK is on (OWN, tessera.qnt_own: each track's, #755),
 * and ROOT while KEY LINK is on (tessera.key_link), on every melodic track (a drum track keeps its own); otherwise
 * ROOT, and TRN always, stay the track's */
static int scale_shared(uint32_t id)
{
    return id == P_SCALE || ((id == P_QUANT || id == P_MPCDEG) && !tessera.qnt_own) ||
           (id == P_ROOT && tessera.key_link);
}
/* q: QNT and the MPC degree too (scale_share: while QNT LINK is on; a project's load: never, its own are kept) */
static void scale_share_q(const track_t *from, int q)
{
    uint32_t k;
    for (k = 0; k < NPART; k++) {
        trk[k].p[P_SCALE] = from->p[P_SCALE];
        if (q) {
            trk[k].p[P_QUANT] = from->p[P_QUANT];
            trk[k].p[P_MPCDEG] = (int16_t)clamp(from->p[P_MPCDEG], 1, (int32_t)scale_count(from));
        }
        if (tessera.key_link && !drum_track(&trk[k]) && !drum_track(from))
            trk[k].p[P_ROOT] = from->p[P_ROOT];
    }
}
static void scale_share(const track_t *from) { scale_share_q(from, !tessera.qnt_own); }

#include "scale_picker.c"

/* a retired preset kept as an alias, so stored preset numbers stay valid: SAMPLE 1, once TRANH, is PIANO
 * (tools/gen_samples.py SMP_SET_ORIG). It loads as the original; browsing skips it. -> the preset k stands for */
static uint32_t preset_orig(const engine_t *e, uint32_t k) { (void)e; return k; }
static uint32_t preset_rank(const engine_t *e, uint32_t k) { (void)e; return k; }
#define preset_shown(e) (ENGINES[e]->npresets)


#if TESS_SPRING
/* the dub sirens (Tessadub, 8-track builds): a factory preset that is more than its engine's settings: the track's LFO
 * on pitch (NOTE: each press starts the sweep from its bottom), FX 1 SYNC ECHO and FX 2 SPRING where those slots are OFF
 * (a load keeps the track's FX, param_kept). Engine, preset,
 * then LFO RATE WAVE PIT, ECHO MIX TIME REPEAT, SPRING MIX SIZE DECAY (fx.c; params.c N_ECHODIV: TIME 66 1/8 dotted,
 * 74 1/4) */
static const uint8_t SIREN_X[][11] = {
    {3u, 32u, 70u, 1u, 40u, 55u, 66u, 80u, 35u, 80u, 64u},   /* SID DUB SIREN: a triangle at 2 Hz, +-7 semitones */
    {3u, 33u, 44u, 2u, 56u, 50u, 74u, 70u, 30u, 90u, 70u},   /* SID PULL UP: a rising saw at 0.5 Hz */
    {15u, 33u, 57u, 1u, 52u, 50u, 66u, 76u, 40u, 70u, 80u},  /* PHASE WAIL SIREN: a slow wail at 1 Hz */
};
static void siren_extras(track_t *t, uint32_t e, uint32_t pi)
{
    for (uint32_t k = 0; k < NELEM(SIREN_X); k++) {
        const uint8_t *x = SIREN_X[k];
        if (x[0] != e || x[1] != pi)
            continue;
        t->p[P_LRATE] = x[2]; t->p[P_LWAVE] = x[3]; t->p[P_LD_PIT] = x[4];
        if (!t->p[P_FXTYPE]) {                        /* (the FX are the track's, kept by a load: only an empty slot) */
            t->p[P_FXTYPE] = 12; t->p[P_FXMIX] = x[5]; t->p[P_FXRATE] = x[6]; t->p[P_FXCHAR] = x[7];
        }
        if (!t->p[P_FX2TYPE]) {
            t->p[P_FX2TYPE] = 13; t->p[P_FX2MIX] = x[8]; t->p[P_FX2RATE] = x[9]; t->p[P_FX2CHAR] = x[10];
        }
    }
}
#endif
/* preset pi of the engine the track asked for: the sound only (not the steps, not param_kept) */
static void apply_preset_to(track_t *t, uint32_t pi)
{
    const engine_t *e = ENGINES[t->eng_req % NENGINES];
    uint32_t i;
    load_begin(t, UNDO_SOUND);
    panic_req |= (uint8_t)(1u << trk_index(t));       /* MONO/POLY may change: release what sounds */
    t->user = 0; t->user_native=0;
    if (t == TSEL)
        sync_reload = 1;
    if (!e->npresets) {
        load_end(t);
        return;
    }
    pi = preset_orig(e, pi % e->npresets);
    t->preset = (uint8_t)pi;
    memset(&drum_patch[t-trk],0,sizeof(drum_patch_t));
    for (i = 0; i < P_E0; i++)                        /* the rest of the sound to its defaults: a preset */
        if (!param_kept(i))                           /* sounds the same after any edit */
#if TESS_MIDI_FX && !TESSERA_MIDI_ONLY
            t->p[i] = param_desc_of(t->eng_req % NENGINES, i)->def;   /* (EXT: its MIDI FX off) */
#else
            t->p[i] = TP[i].def;
#endif
    const preset_t *pr = eng_preset(e, pi);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)pr->e[i];
    t->p[P_ATK] = pr->env[0];
    t->p[P_DEC] = pr->env[1];
    t->p[P_SUS] = pr->env[2];
    t->p[P_REL] = pr->env[3];
    if (!TESSERA_MIDI_ONLY)                           /* (Tessera MIDI: that is ENV CC's number) */
        t->p[P_ED_FLT] = pr->fenv;
    t->p[P_VOICE] = pr->mono ? V_LEGATO : V_POLY;   /* mono presets keep the legato feel */
#if TESS_SPRING
    siren_extras(t, t->eng_req % NENGINES, pi);
#endif
    fm6_track_loaded(t);                              /* FM6: the preset's patch */
    or_track_loaded(t);                               /* ORACLE: the preset's patch */
    load_end(t);
}

/* the engine's defaults and its preset pi. With the audio IRQ off: the ISR sees the old engine with
 * its values or the new one with its own (voice.c engine_block), never one with the other's */
static void engine_load_of(track_t *t, uint32_t ei, uint32_t pi)
{
    const engine_t *e = ENGINES[ei % NENGINES];
    uint32_t i;
    load_begin(t, UNDO_SOUND);
    fm1_irq_off();
    t->eng_req = (uint8_t)(ei % NENGINES);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e->edit[i].def;
    apply_preset_to(t, pi);
    fm1_irq_on();
    load_end(t);
}
/* the engine's defaults and its first preset */
static void set_engine_of(track_t *t, uint32_t ei) { engine_load_of(t, ei, 0u); }

/* the engine's own starting point, nothing changed: its INIT preset (FM6: "INIT .."), else
 * its first (DRUM: the 808 kit) */
static uint32_t preset_init(uint32_t e)
{
    const engine_t *en = ENGINES[e % NENGINES];
    uint32_t k;
    for (k = 0; k < en->npresets; k++) {
        const char *n = eng_preset(en, k)->name;
        if (n[0] == 'I' && n[1] == 'N' && n[2] == 'I' && n[3] == 'T' && (n[4] == ' ' || !n[4]))
            return k;
    }
    return 0;
}
/* Init sound (the sound's sheet, the browser's ENGINE knob): the engine's INIT, the steps
 * stay */
static void sound_init_of(track_t *t, uint32_t ei) { engine_load_of(t, ei, preset_init(ei)); }

static void apply_preset(uint32_t pi) { apply_preset_to(TSEL, pi); }
static void set_engine(uint32_t ei) { set_engine_of(TSEL, ei); }

static void track_defaults(track_t *t)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    track_defaults_steps(t);
}

/* switch engine (its INIT sound: one starts a sound from there, the browser's next turn its presets) and say so */
static void select_engine(uint32_t e)
{
    sound_init_of(TSEL, e);
    ui_say("ENGINE ", ENGINES[TSEL->eng_req]->name);
    ui.force = 1;
}

#include "browse.c"                     /* the PRESETS list: LIST, categories, RECENT, browsing */

static int preset_favorite(void)
{
    uint32_t k = user_of(TSEL);
    uint32_t e=TSEL->eng_req;   /* (a native user sound: FM6's, the only native engine) */
    return favorite_has(k<USER_NONE ? (TSEL->user_native?USER_NATIVE_FM:USER_GENERAL) : e,k<USER_NONE?k:TSEL->preset);
}
static void preset_mark(int on)
{
    uint32_t k = user_of(TSEL);
    uint32_t e=TSEL->eng_req;
    if (favorite_set(k<USER_NONE ? (TSEL->user_native?USER_NATIVE_FM:USER_GENERAL) : e,k<USER_NONE?k:TSEL->preset,on)) {
        ui.force = 1;
        settings_save();
    }
}

static void preset_hinted(void) { ui.force = 1; }  /* after a sound load (the phrases it suggested: gone, 2026-10-10) */

static void preset_go(uint32_t n)                    /* load list index n into the selected track (the sound only) */
{
    uint32_t k, e = preset_at(n, &k);
    if(e==USER_NATIVE_FM){native_load(ENGI_FM6,k,song.sel);}
    else if (e == USER_GENERAL) {
        up_load(k);
    } else {
        if (e != TSEL->eng_req) {
            set_engine(e);
            ui_say("ENGINE ", ENGINES[TSEL->eng_req]->name);
        }
        apply_preset(k);
    }
    recent_loaded();
    preset_hinted();
#if TESS_HAS_POINTER
    audition_start();                                   /* (stopped: the sound heard, browse.c) */
#endif
}

/* The selected track's engine only: its factory presets, then the used user presets
 * made with it (slot order). List index of the current sound; *total the length */
static uint32_t eng_list_pos(uint32_t *total)
{
    uint32_t e = TSEL->eng_req % NENGINES, np = ENGINES[e]->npresets, u = user_of(TSEL), k, n = 0;
    uint32_t cur = np ? TSEL->preset % np : 0u;
    uint32_t nn=native_count(e);
    if(TSEL->user_native && u<USER_NONE)cur=np+native_rank(e,u);
    for (k = 0; k < UP_SLOTS; k++)
        if (up_used(k) && up_engine(k) == e) {
            if (!TSEL->user_native && k == u)
                cur = np + nn + n;
            n++;
        }
    *total = np + nn + n;
    return cur;
}

static void eng_list_step(int32_t direction)         /* the next / previous sound of the engine (wraps) */
{
    uint32_t total, cur = eng_list_pos(&total), e = TSEL->eng_req % NENGINES, np = ENGINES[e]->npresets, k, n;
    if (total < 2u)
        return;
    n = (cur + (direction > 0 ? 1u : total - 1u)) % total;
    if (n < np) {
        apply_preset(n);
    } else {
        n -= np;
        if(n<native_count(e)){native_load(e,native_nth(e,n),song.sel);recent_loaded();preset_hinted();return;}
        n-=native_count(e);
        for (k = 0; k < UP_SLOTS; k++)
            if (up_used(k) && up_engine(k) == e && !n--) {
                up_load(k);
                break;
            }
    }
    recent_loaded();
    preset_hinted();
}

/* Seven display rows. ALL is a carousel; FAV, RECENT and a category use a bounded window.
 * Return total for an empty row; a current sound not in the list shows the start. */
static uint32_t preset_visible(uint32_t cur, uint32_t total, uint32_t row)
{
    uint32_t first, last;
    if (!total || row >= 7u) return total;
    if (list_mode() == LM_ALL)
        return (cur + total * 4u + row - 3u) % total;
    first = cur < total && cur > 3u ? cur - 3u : 0u;
    last = total > 7u ? total - 7u : 0u;
    if (first > last) first = last;
    return first + row < total ? first + row : total;
}

/* Stage's (HOME's) four knobs: the selected track's engine's EDIT values (engine_t .knob), a page of their scope,
 * edited and drawn as its pages are (ui_input.c edit_param, ui_stage.c) */
static page_t stage_pg;
#if TESSERA_MIDI_ONLY
/* GEN's page, for HOME's GEN knobs; its knob 1 + g as it is drawn (ui_draw.c) */
static uint32_t tm_gen_page(void)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !(PAGES[i].fam == FAM_GEN && PAGES[i].graph == GR_STEPS); i++) {}
    return i;
}
static int tm_gen_cap(uint32_t g, char *label, char *val, char *unit);
#endif
static const page_t *stage_page(void)
{
    uint32_t e = eng_idx(TSEL->eng_req), k;
    stage_pg.title = "STAGE";
    stage_pg.fam = FAM_HOME;
    stage_pg.graph = GR_NONE;
    stage_pg.scope = SC_ENGINE;
    for (k = 0; k < 4u; k++)
        stage_pg.id[k] = ENGINES[e]->knob[k];
#if TESSERA_MIDI_ONLY
    stage_pg.scope = SC_TMHOME;                     /* (no engine: the track's HOME KNOBS, params.c tmk_desc) */
    for (k = 0; k < 4u; k++)
        stage_pg.id[k] = (uint8_t)k;
#endif
    return &stage_pg;
}
/* HOME: what KNOB k edits (0: nothing there) */
static const param_desc_t *home_param(uint32_t k, int16_t **vp)
{
    return page_desc(stage_page(), k & 3u, vp);
}

/* select track i (KNOB 1 on TRACKS, the editor): its sound, pages and pattern from now on */
static void track_select(uint32_t i)
{
    if (i >= NTRK || i == song.sel)
        return;
    browse_commit();                             /* (a sound still pending loads into the track it was meant for) */
    momentary_restore();
    song.sel = (uint8_t)i;
    ui.entry_open = 0;
    ui.note_copy = ui.note_move = 0;
    seq_midi_reset();                            /* (MIDI notes held for the other track enter nothing here) */
    ui.hot_t = 0;
    ui.cursor = 0;
    ui.bank = 0;
    sync_reload = 1;
    ui.force = 1;
}

static int slice_page_ok(void) { return 0; }
static int slice_page_on(void) { return 0; }

/* ---------------------------------------------------- action pages --- */
/* Pages whose purpose is an action (SONG, EDIT > SLICES): the knobs pick, OCT+ does it, OCT- cancels
 * the picked action or goes HOME (ui_input.c). The slot pages (PROJECT, USER, the STOREs: ui_slots.c) do their
 * actions from a slot's sheet, through act_do too */
static uint32_t act_cols(void)                   /* the columns that are actions, a bit each; 0 = not such a page */
{
    const page_t *pg = cur_page();
    if (ui.home)
        return 0;
    if (pg->graph == GR_SONG)
        return 1u;                               /* PLAY / STOP (also the PLAY button; TAKE JAM: REC held) */
    if (pg->graph == GR_SLICES)
        return slice_page_ok() ? 12u : 0u;       /* SPLIT JOIN (a SLICE track only) */
    return 0;
}

/* the action OCT+ does: its column + 1, 0 = none picked yet */
static uint32_t act_col(void)
{
    if (!ui.home && cur_page()->graph == GR_SONG) return 1u;
    return ui.act;
}

static const char *act_name(uint32_t c)          /* column c's action (the footer hint) */
{
    if (cur_page()->graph == GR_SONG)
        return song.playing || chain_busy() ? "STOP" : "PLAY";
    return c == 3u ? "JOIN" : "SPLIT";           /* (SLICES) */
}

/* the picked action would do something now (OCT+ blinks) */
static int act_ready(void)
{
    uint32_t c = act_col();
    if (!c--)
        return 0;
    if (cur_page()->graph == GR_SONG)
        return song.playing || chain_busy() || chain_config.count;
#if MELODEE_SLICE
    if (cur_page()->graph == GR_SLICES)
        return slice_act_ready(c);
#endif
    return !chain_busy();
}

#include "seq_edit.c"                             /* SEQ > STEP: a note's length, its move, its deletion */
#include "seq_notes.c"                            /* NOTES: select original hits without snapping them */
static int note_tools_history(int redo);
#include "seq_undo.c"                             /* .. and the eight edits EDIT held undoes */

static void confirm_open(uint32_t kind, uint32_t trk)
{
    ui.confirm = (uint8_t)kind;
    ui.confirm_trk = (uint8_t)trk;
    ui.act = 0;
    ui.force = 1;
}


#include "sysex_library.c"                       /* staged imports and USB library exports */

#include "note_tools.c"
#include "seq_tools.c"                            /* the Pattern sheet's DOUBLE, HALF, EUCLID */

#include "ui_boot.c"                            /* visible progress before boot flash maintenance */
