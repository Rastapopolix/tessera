/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* Tessera's core API: the one front-end interface every build but the FM-1's own runs Tessera through (the web
 * simulator, the plugin, the Daisy for Andamento, the cross-target tests). Events in (keys, buttons, knobs, MIDI,
 * the transport), audio out, the screen, the project as a .tsp record, the parameters by their central ID (pid.h).
 * platform/core/tess_core.c implements it over the shared build (platform/core/core_unit.c).
 *
 * The firmware keeps its state in file-level globals: one core per process (or per loaded copy of the code). Not
 * thread-safe: the caller serialises every call (on the Daisy, a call from the main loop with the audio interrupt
 * guarded, or from the audio callback itself). */
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- the core */
enum { TESS_CORE_BLOCK = 32 };       /* frames of tess_core_block: Tessera's control block (CTL) */
/* the core's own rate: 44,100 as the FM-1 (48,000 in a build made at MELODEE_FS=48000, as the Daisy's) */
uint32_t tess_core_rate(void);
/* the build's tracks: 4 as the FM-1, or 8 (CORE_TRACKS 8: the plugin, Andamento) */
uint32_t tess_core_tracks(void);
/* power-on, once: the device's start (its BPM, scales, the default ink), stopped. The web simulator puts its demos in
 * slots A and B and loads A; the plugin puts them there and starts from a new project (web/sim/sim.c) */
void tess_core_boot(void);

/* ---- audio out. Audio time drives the device's clock, so an offline render plays as real time does. Use one of
 * the two, not both. */
/* n stereo frames (n <= 1024), the device running until they exist. stems: 0, or tess_core_tracks() buffers of n
 * that get each track alone (the FM-1's USB stems: each track's sound after its level, before pan and the bus FX,
 * mono); asked for once, the stems are made from then on (a build with TESS_PLUGIN_IO only; else 0s) */
void tess_core_render(float *l, float *r, float *const *stems, uint32_t n);
/* TESS_CORE_BLOCK stereo frames, interleaved L R, Q15 in int32 (mix_block's output): for a target that runs in
 * fixed blocks from its audio interrupt (the Daisy) */
void tess_core_block(int32_t *out);
/* the frames rendered so far (wraps) */
uint32_t tess_core_frames(void);

/* ---- events in */
/* keys held, bit k = key k (F3 .. G5; 7 = C4) */
void tess_core_keys(uint32_t mask);
/* buttons held, bit b = label b (B_FX .. B_OCTUP: FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+); and, in
 * a build with TESS_HAS_POINTER (the plugin), a front end's own buttons beyond the FM-1's: SHIFT (OCT-'s held layer,
 * never its BACK), OCTAVE DOWN / UP (the keys' octave a step, on any page; both: back to 0). With these, OCT- and OCT+
 * are BACK and OK alone: tess_core_key_words */
enum { TESS_BTN_SHIFT = 1u << 16, TESS_BTN_OCT_DOWN = 1u << 17, TESS_BTN_OCT_UP = 1u << 18,
       TESS_BTN_HELP = 1u << 19,     /* (HELP: KNOB 1's help card, as TESS_ZA_HELP opens one; pressed again, it closes) */
       TESS_BTN_POINTER = 1u << 20 };   /* the buttons first pressed in this call are a mouse's (the window's), not an
                                         * FM-1's: GLO / SEL clicked twice quickly turn two pages (no LOCK), and a layer
                                         * held open stays open when let go, till its button is clicked again (a mouse
                                         * cannot hold it and play the keys) */
void tess_core_buttons(uint32_t mask);
/* 1: the front end shows BACK, OK and SHIFT buttons and octave buttons of its own (Smalti's shell; a build with
 * TESS_HAS_POINTER): the screen's hints name BACK / OK / SHIFT where they said OCT- / OCT+, and OCT- / OCT+ no longer
 * step the octave on Stage or NOTES (TESS_BTN_OCT_DOWN / _UP do). 0 (the start): the FM-1's words and ways. 2: the
 * section buttons below without the key words (Cosmati's shell while an FM-1 on USB plays it: its OCT- / OCT+ as
 * ever, the footer and the page count still the shown section's) */
void tess_core_key_words(int on);
/* With the key words on (Cosmati's shell), the front end's own section buttons, one each, in place of the FM-1's FX
 * SEL ENV LFO EDIT GLO ARP SEQ (HOME, SAVE, PLAY, REC stay): its bit in tess_core_buttons' labels, TESS_BTN_SECTION(s)
 * (pressed: the section's page last used there, again its next, after the last the first), and lit in
 * tess_view_t.lit_buttons while one of its pages shows. The footer's tabs and SELECT then turn through the shown
 * page's section. GEN: the generator, NOTES, ARP, PATTERN, MOTION; SOUND: the engine's pages, ENV; MOD: MODS, MATRIX,
 * the LFOs, ORGANIC; FX; SHAPE: EVOLVE, FORM, TWEAK, LENGTH, TIMING, ENERGY; PIECE: ENTRIES, CHAIN, PIECE, LANDSCAPE,
 * PATTERNS, SONG; MIX: MIXER, PERF; SCALE: SCALES, SCL, KEY, CHORD; SETUP: TEMPO, SYSTEM, MIDI IN, MIDI OUT */
enum { TESS_SEC_GEN, TESS_SEC_SOUND, TESS_SEC_MOD, TESS_SEC_FX, TESS_SEC_SHAPE, TESS_SEC_PIECE, TESS_SEC_MIX,
       TESS_SEC_SCALE, TESS_SEC_SETUP, TESS_SEC_N };
#define TESS_BTN_SECTION(s) (1u << (21u + (uint32_t)(s)))
/* an encoder (knob) turned n detents: role 0 SELECT, 1 ALGORITHM, 2 PRESETS, 3..6 KNOB 1..4 */
void tess_core_enc(uint32_t role, int32_t n);
/* MASTER 0..1023 (the FM-1's pot, squared) */
void tess_core_master(uint32_t v);
uint32_t tess_core_master_get(void);
/* MASTER turned by hand (its knob, not the host's automation): while MIDI LEARN waits for a knob, this is the one. A
 * plugin build only, as a CC learned to MASTER: it sets the core's, and master_learned hands the front end its value
 * (0..1023) once, -1 none new, for the MASTER it keeps itself */
void tess_core_master_turned(void);
int32_t tess_core_master_learned(void);
/* a MIDI channel message in, as from USB MIDI: 0 = the queue was full */
uint32_t tess_core_midi(uint32_t status, uint32_t d1, uint32_t d2);
/* per-note expression (a build with TESS_MPE; else nothing, 0): kind TESS_EXPR_PRESSURE or TESS_EXPR_SLIDE (MPE's
 * CC74, a CLAP note's BRIGHTNESS), v 0..127, for the notes that came in on channel ch (-1: every channel) and key (-1:
 * every key of the channel). Queued with the MIDI, so it reaches the note a note-on just before it started. Each note's
 * own AT and SLIDE in the mods (a note not from MIDI keeps the track's). 0 = the queue was full */
enum { TESS_EXPR_PRESSURE, TESS_EXPR_SLIDE };
uint32_t tess_core_note_expr(uint32_t kind, int32_t ch, int32_t key, uint32_t v);
/* a note's own tuning (TESS_MPE: a CLAP note's TUNING; else nothing, 0): cents (-12000..12000) added to the bend of
 * the notes from channel ch (-1: every channel) and key (-1: every key), until their next note-on. 0 = queue full */
uint32_t tess_core_note_tune(int32_t ch, int32_t key, int32_t cents);
/* the audio input (Cosmati's sidechain, the Daisy's line in), n frames at its own rate, -1..1 (r 0: mono, l and r 0:
 * silence): the MODS source SIDE follows its level (a build with TESS_SIDE; else nothing). Feed it before each render */
void tess_core_side(const float *l, const float *r, uint32_t n, uint32_t rate);
/* the transport: 1 play (from where the song is), 0 stop. Does nothing if it is already so */
void tess_core_transport(int play);
uint32_t tess_core_playing(void);

/* ---- MIDI out (Settings > NOTES OUT; each track on its own channel, GLO > MIDI OUT), as USB MIDI packets: the
 * next one whose frame (tess_core_frames' count) has been rendered. 0 = none. A build with TESS_PLUGIN_IO only */
uint32_t tess_core_midi_out(uint32_t *pkt, uint32_t *frame);
/* ---- a Standard MIDI File of notes played (firmware/src/smf.c): format 1, 480 ticks a quarter, 4/4, a track per
 * channel. ev: messages in tick order (ticks from the song's top: tess_core_position() * 480), notes only kept. bars 0:
 * from the bar of the first note to the last message; bars N: from the top for N bars exactly. Its length (more than
 * cap: out holds its start only), 0 no notes. A build with MELODEE_SMF only (the Daisy's; 0 elsewhere) */
typedef struct tess_smf_ev {
    uint32_t tick;
    uint8_t status, d1, d2, pad;
} tess_smf_ev;
uint32_t tess_core_smf(const tess_smf_ev *ev, uint32_t n, uint32_t bpm, const char *name, uint32_t bars, uint8_t *out,
                       uint32_t cap);
/* note-offs for every note MIDI out still has on (they come out of tess_core_midi_out after the next render) */
void tess_core_notes_off(void);
/* CLOCK OUT for a host that is not a DAW (the standalone app): 1 sends MIDI clock (24 a beat), START and STOP out of
 * tess_core_midi_out while the song plays, from the next START; 0 (the default) none. A plugin build only */
void tess_core_clock_out(int on);

/* ---- the screen and the panel */
enum { TESS_NB = 14, TESS_NE = 7, TESS_KEYS = 27, TESS_SCREEN = 240 };
enum { TESS_PIX_RGB565 = 1 };
/* the FM-1's screen as the UI last drew it: w x h pixels, row by row, in format (RGB565, host order). pixels 0: this
 * build keeps no copy of it (the Daisy: Andamento draws its own screens, platform/andamento) */
typedef struct {
    uint32_t w, h, format, draws;    /* draws: pixels sent so far (changes when the screen does) */
    const uint16_t *pixels;
} tess_screen_t;
void tess_core_screen(tess_screen_t *s);
/* the screen's zones (a build whose profile has TESS_HAS_POINTER, the plugin; else none): what a mouse can use, where
 * the page drew it, in screen pixels. A front end finds the first zone under the mouse (the list is in that order) and
 * hands it back to tess_core_zone_do as it got it. KNOB: a value (turn or wheel: a drag, the wheel; double-click: its
 * default); ROW: a list's row (click: the cursor there; double-click: there and OCT+; turn, a drag: its value, or the
 * list moves when the row is the value; wheel: the list moves, a row a notch, up the wheel up the list); KEY: OK,
 * BACK, YES, NO (click); TRACK: HOME's column (click: that track); CELL: a place in a grid (PATTERNS, SONG: click,
 * double-click: its knobs turned to it, one or two; turn or wheel: its first knob); MIXER's strips: MUTE and SOLO
 * (click: as on TRACKS, below), LEVEL and PAN (turn or wheel: its track's; double-click: its default, centre); SCROLL:
 * a text to read (ABOUT, a HELP card: wheel up, up the text; a drag up, further down, as a page is pushed) */
enum { TESS_ZONES = 64 };
enum { TESS_ZONE_KNOB = 1, TESS_ZONE_ROW, TESS_ZONE_KEY, TESS_ZONE_TRACK, TESS_ZONE_CELL = 8, TESS_ZONE_PAN, TESS_ZONE_SCROLL,
       TESS_ZONE_TAB, TESS_ZONE_TEMPO, TESS_ZONE_PICK, TESS_ZONE_POINT };   /* (TAB: a page's tab in the footer, or its arrow; click: that page. TEMPO:
                                            * the header's BPM; turn or wheel: a step each, double-click: 120. A DAW's
                                            * transport keeps its own. PICK: MODS' SOURCE or DESTINATION; click: that
                                            * mod, and its list, kept till a row of it is clicked; turn: its value) */
                                     /* (5..7, TESS_ZONE_MUTE, _SOLO, _LEVEL: below) */
/* ROLL: NOTES' steps, a piano roll (a step a column, a note's height its pitch): the front end hands it back with x and
 * y set to the mouse's place on the screen (where a drag began), w and h as they were. CLICK: a note on that step at
 * that pitch (a step with notes: one more, a chord of up to 4; on one of them: that one picked); HELP (a right-click):
 * the note there removed; GRAB (the button pressed there), then TURN n (dragged: n rows up, - down): that note's
 * pitch, in key when the track quantises, over its chord's other notes; TURN_CHORD n: the whole chord, its shape kept;
 * WHEEL n: the note under the mouse n rows. As the keys: STOP TO EDIT while a chain plays or the track records. A DRUM
 * track's NOTES (row bit 14): the grid's lanes, a hit for a note: CLICK toggles it, HELP clears it, TURN or WHEEL n on a
 * hit accents it (+) or not (-). Its drags: TESS_ZA_PAINT .. TESS_ZA_DROP, below. DOUBLE (a double-click): a chord in key
 * on the note there (its 3rd and 5th in the scale; again, its 7th; a full chord: that note alone again; the grid: the
 * hit toggled). HELP above a step's notes: the whole step cleared. HOVER n (TESS_ZA_HOVER, below) */
enum { TESS_ZONE_ROLL = 15 };
/* OP: FM6's algorithm chart, an operator's box (row: the operator, 0..5 for OP 1..6). CLICK: that operator picked (as
 * SELECT on its pages); DOUBLE: its pages opened, the one last used there */
enum { TESS_ZONE_OP = 16 };
/* SMAP: a tile of EDIT's sections map (EDIT pressed on an engine's page: a row a section, a tile a page); row: the
 * section * 8 + the tile. CLICK or DOUBLE: that page opened (as the map's cursor moved there, then OCT+) */
enum { TESS_ZONE_SMAP = 17 };
/* CHORD: a card of CHORD USER's progression on GEN (a track whose generator is CHORD, PROG USER); row: its slot (0..7),
 * or the progression's length for the "+" card after it. TURN or WHEEL n: that chord's root n scale degrees up (- down);
 * CLICK on "+": a chord more (a fourth above the last); HELP (a right-click) on a card: that chord gone (one stays) */
enum { TESS_ZONE_CHORD = 18 };
/* EGRID: a cell of ENTRIES' arrangement grid (an 8-track build's ENTRIES page); row: the FORM letter * 16 + the track
 * (0..7), or 0x100 + the letter for its head. CLICK: the cell's next kind, AUTO IN OUT FADE round (a head: every
 * track's cell in that letter, as its first track's next); HELP (a right-click): AUTO again (a head: the column) */
enum { TESS_ZONE_EGRID = 19 };
/* SLIDER: a bar that shows a value (MORPH's POS): role KNOB 1..4's, which it sets. TURN and WHEEL turn that knob; SET n
 * (0..1000, where the mouse is across the bar) sets the value there, min at the left */
enum { TESS_ZONE_SLIDER = 20 };
/* MAP: a page on the page map (Cosmati audit G11; a front end's own picture of tess_view_t's map_*, not drawn by the
 * core): role the section (TESS_SEC_*), row the page's place in it. CLICK: that page (a menu, a dialog closed first) */
enum { TESS_ZONE_MAP = 21 };
/* DROP: the TRACKS screen's DROP (an 8-track build's, core.h TESS_DUB). CLICK: DROP pressed (all but the anchors out on
 * the next bar, again: back in; entries.c dub_drop_press). Its value: OFF, NEXT BAR (waiting) or ON */
enum { TESS_ZONE_DROP = 22 };
/* SEND: NOTES' SEND lane (TESS_HAS_POINTER; SHIFT held or latched on NOTES, tracks 1..4: MOTION's), a step a column;
 * row the step. It writes MOTION events on the echo's send (FX MODE SPLIT with an ECHO slot: that slot's SEND, else FX
 * SEND). CLICK: no event there, one at 127; one there, gone. HELP (a right-click): gone. TURN or WHEEL n: the step's
 * send n x 4 up (- down), an event made from the track's own send where there was none */
enum { TESS_ZONE_SEND = 23 };
/* TLOCK: a TRACKS row's L (Cosmati audit J14; TESS_HAS_POINTER), row the track. CLICK: the track LOCKed, or unlocked:
 * DICE and MUTATE leave its values alone (kept with the locks, tess_core_locks). TRACKS' header has an L too, and an M
 * and an S: those kinds, row -1. CLICK there: every track's on (muted, soloed, LOCKed), or, all on already, off */
enum { TESS_ZONE_TLOCK = 24 };
/* EBAR: a bar of GLO > MOVES (an 8-track build's bar moves; the selected track's row); row: the letter * 256 + the
 * track * 16 + the bar of the phrase. CLICK or DOUBLE: that bar out, or back in (entries.c entries_bar_toggle) */
enum { TESS_ZONE_EBAR = 25 };
typedef struct {
    uint16_t x, y, w, h;
    uint8_t kind, group;
    int8_t role, vrole;              /* (the core's: the knob it turns, a row's value knob) */
    int16_t row;                     /* (the core's: a row's place, a key's button label, a track, a cell's turns) */
    char name[16], value[16];        /* what it shows: a front end's hover */
} tess_zone_t;
enum { TESS_ZA_TURN, TESS_ZA_CLICK, TESS_ZA_DOUBLE, TESS_ZA_WHEEL, TESS_ZA_HELP, TESS_ZA_TURN_Y };
enum { TESS_ZA_GRAB = 6, TESS_ZA_TURN_CHORD };   /* (ROLL's: above) */
enum { TESS_ZA_TURN_FINE = 8 };   /* TURN n a detent at a time, never sped up (Shift held: fine steps) */
enum { TESS_ZA_RANDOM = 9 };      /* the zone's parameter (tess_core_zone_param) set to a value at random in its range */
/* ROLL's drags (x, y the mouse's place now): PAINT n, a drag across the steps from where it was pressed: each empty step
 * crossed gets a note at the mouse's pitch if the press was off a note, else a copy of the pressed step's note or chord;
 * n < 0 (a right-drag across) each step crossed loses its note instead (a DRUM track's grid: the pressed lane's hits, on,
 * or off with n < 0); LENGTH n (Alt and a drag across): the pressed note n steps longer, - shorter; VELOCITY n (Alt
 * or a right-drag up or down): its velocity 4 a detent (the grid: TURN on a hit, + accented, - not); DROP: the mouse let
 * go after a drag, the drag's edits one undo step (any zone, or none) */
enum { TESS_ZA_PAINT = 10, TESS_ZA_LENGTH, TESS_ZA_VELOCITY, TESS_ZA_DROP };
/* SOUND (tess_core_tracks_do, on a TRACKS row's TRACK zone): a sound of the browser (SAVE > PRESETS) dragged there and
 * let go, n its SOUND cell's place (the cell's row, low byte: rows from the sound shown); that track loads it, as a pick
 * on it would, and stays unselected. The browser no longer showing: nothing */
enum { TESS_ZA_SOUND = 14 };
/* LINK (a MATRIX cell, CELL with the name "T1>T3"): another cell dragged onto it and let go, n that cell's row (its low
 * byte: rows from the FROM picked): a new mod from that row's track (its FX-held shortcut source, the LFO unless picked)
 * to this cell's column's track, CUTOFF, 25 %, opened in MODS to set its source and destination. MODS full: nothing */
enum { TESS_ZA_LINK = 15 };
/* LOCK (a value's zone, as RANDOM): its parameter locked, or unlocked: DICE and MUTATE leave it alone. DICE (any zone, or
 * none): n 0 the page's values rolled round their defaults (40 % of their range either way; not MUTE, LEVEL or LENGTH);
 * n 1..50 MUTATE: the zone's track (a TRACK zone's; else the selected one) has its sound nudged n % of each range either
 * way (envelope, depths, LFO, ENGINE 1..8, FX 1, FM6's operators); n -1 the last DICE or MUTATE put back */
enum { TESS_ZA_LOCK = 16, TESS_ZA_DICE };
enum { TESS_ZA_SET = 18 };   /* a SLIDER's value set at n / 1000 of its range */
/* DUB (an 8-track build's ENTRIES grid, a letter's head: a front end's right-click menu): n 0 that section a DROP (the
 * spine IN: ANCHOR, or BASS and RHYTHM; the rest OUT); n 1..5 a dub FORM for the whole piece, 1 VERSION 2 SHOWCASE
 * 3 ROCKERS 4 ROOTS 5 STEPPERS, then the genre FORMs 6 TECHNO .. 13 HIP-HOP (the CHAIN, ENTRIES and the grid by role;
 * entries.c dub_form_apply). Kept off the
 * plain clicks on purpose, so other genres aren't steered */
enum { TESS_ZA_DUB = 19 };
enum { TESS_DUB_THROW = 100 };   /* TESS_ZA_DUB's n: ENTRIES THROW turned on, or off (a cut exit's last step to the echo) */
const char *tess_core_dub_form(uint32_t n);   /* dub FORM n's name (TESS_ZA_DUB's n - 1), "" past the last (4 tracks: none) */
/* PART (an 8-track build's ENTRIES grid, a track's cell, not a head: a front end's right-click menu): its drum part n
 * out in that letter, or back in (entries.c; an ATLAS track's KICK SNARE HAT PART 4, a drum track's 8 lanes). The
 * cell's zone has vrole its parts' count (0 none) and role those out, a bit each (as a uint8_t) */
enum { TESS_ZA_PART = 20 };
/* HOVER (NOTES' roll, TESS_HAS_POINTER): n 1 the mouse rests at x, y (screen pixels) over the steps, 0 it left them (a
 * front end sends 0 when the mouse leaves the zone, or the zone goes). While over them the roll's rows stay put (a place
 * the same pitch click after click) and the foot says what a click there does ("STEP 3 +G5") */
enum { TESS_ZA_HOVER = 21 };
/* that cell's drum parts (row: a TESS_ZONE_EGRID zone's): how many (0: not a drum or ATLAS track, a head, 4 tracks),
 * the first max ones' names into names[] and whether each is out there into out[] (1 out); either may be NULL */
uint32_t tess_core_egrid_parts(int32_t row, const char **names, uint8_t *out, uint32_t max);
/* the locks, for a front end's state: out NULL their length; else as many as fit, their length (3 bytes each); load
 * replaces them (a build without TESS_HAS_POINTER: none) */
uint32_t tess_core_locks(uint8_t *out, uint32_t cap);
void tess_core_locks_load(const uint8_t *in, uint32_t len);
/* POINT: a marker in a picture (an envelope's corner, a SHAPE node, a cross-hair) dragged both ways: TURN n its role's
 * knob (left-right; row bit 0: right turns it down), TURN_Y n its vrole's (up-down, + up; row bit 1: up turns it down); either -1: none. The wheel:
 * the up-down knob, else the other; double-click: both to their defaults */
/* HELP (a right-click): on MIXER's MUTE word, that track's solo (on, or off again); a KNOB's or a value ROW's help card, as ARP held + its knob opens it, kept open without ARP:
 * the knobs then as with ARP held (another one's card; the wheel on the card scrolls it), and the next CLICK or DOUBLE
 * on any zone, or a button pressed, closes it (that click does nothing more) */
/* do what the mouse did on zone z: TURN n detents (+ clockwise / up: a drag), CLICK, DOUBLE, WHEEL n notches (+ up). A
 * zone no longer on the screen
 * is let go. Its steps run a millisecond each as the device plays (a row three away: three detents) */
void tess_core_zone_do(const tess_zone_t *z, uint32_t action, int32_t n);
/* a character typed on a computer keyboard while NAME is open (tess_view_t.typing; a build with TESS_HAS_POINTER):
 * a letter, digit, space or one of - . _ / # + at the cursor (letters upper case; anything else is ignored), or one
 * of these: */
enum { TESS_TEXT_BACK = 8, TESS_TEXT_OK = 13, TESS_TEXT_CANCEL = 27, TESS_TEXT_LEFT = 0x110, TESS_TEXT_RIGHT,
       TESS_TEXT_DELETE };          /* BACK: the character before the cursor; OK, CANCEL: as OCT+, OCT-; DELETE: the
                                     * one at it */
void tess_core_text(uint32_t ch);
/* a click away from what tess_view_t.closable says is open (the panel's empty space, the screen where no zone is): a
 * pinned help card closes, else a picker or sheet as BACK closes it. Nothing when nothing is (or a YES / NO is) */
void tess_core_away(void);
/* the zone the mouse rests on (HOVER HELP: a front end's setting), or 0 for none: its help text, as its knob's help card
 * has it, comes back in tess_view_t.hover_help (a value's column, a list's row with a value, a mod's row) */
void tess_core_hover(const tess_zone_t *z);
/* what the FM-1 panel shows */
typedef struct {
    uint16_t screen[TESS_SCREEN * TESS_SCREEN];   /* RGB565 (host order) */
    uint32_t lit_buttons, lit_keys, dim_buttons, dim_keys, breath_buttons, breath_keys;   /* lit_buttons bit 14: PLAY green */
    uint32_t screen_draws, playing, master;   /* master 0..1023 */
    uint32_t ink;                    /* MENU > COLOR's choice now (tess_core_ink_at's i) */
    uint32_t track;                  /* the selected track, 0 .. tess_core_tracks() - 1 (8 tracks: its bank, track & 4) */
    uint32_t zone_count, zone_gen;   /* the screen's zones (above), and a count that changes when they do */
    tess_zone_t zones[TESS_ZONES];
    uint32_t typing;                 /* 1: NAME is open (a name being typed): a computer keyboard types into it
                                      * (tess_core_text) rather than playing the keys */
    /* each key's job on this page, where the page gives the keys one (a build with TESS_HAS_POINTER; else, and where the
     * keys just play, empty): short, 1-3 characters for a label over the key ("M3", "P5", "ACC"); long, its meaning
     * ("T3 MUTE", "PATTERN 5", "PART 4: TOM") */
    char key_short[TESS_KEYS][4], key_long[TESS_KEYS][16];
    tess_zone_t hover;               /* the zone tess_core_hover was given (kind 0: none), and its help text: what its
                                      * knob's help card says ("" none; a build with TESS_HAS_POINTER and the cards) */
    char hover_help[384];
    uint32_t closable;               /* 1: a picker, a sheet or a help card the mouse opened is over the page, which a
                                      * click away closes (tess_core_away); not a YES / NO question (a build with
                                      * TESS_HAS_POINTER; else 0) */
    uint32_t sheet;                  /* 1: the page has a sheet, which OCT+ (OK) held opens (a build with TESS_HAS_POINTER;
                                      * else 0) */
    /* KNOB 1..4's settings now, for a front end's knob rings (Cosmati audit G8; a build with TESS_HAS_POINTER): where
     * each one's value is in its range, 0..1000 (-1: the knob sets nothing there), and where the mods have it now (-1:
     * no mod reaches it) */
    int16_t knob_at[4], knob_mod[4];
    uint64_t locked;                 /* bit i: zones[i]'s parameter is LOCKed (TESS_ZA_LOCK) */
    uint32_t dice_back;              /* 1: a DICE or MUTATE can be put back (TESS_ZA_DICE -1) */
    /* the keys and the scale (Cosmati audit G10; a build with TESS_HAS_POINTER, else 0 and ""): where the keys play
     * the selected track's notes (no job on the page, not a drum kit's map), key_dim bit k: key k gives no new note in
     * its scale (silent, out of key, or the note the key below it gives); key_root bit k: it plays the scale's root.
     * key_chord: the chord the CHORD track plays now ("Am7"; "" none) */
    uint32_t key_dim, key_root;
    char key_chord[12];
    /* the page map (Cosmati audit G11; with the section buttons on, else map_n all 0): section s's pages in order,
     * map_n[s] of them (at most 16), each one's name ("LANDSCAPE", an engine's own page title); the page shown,
     * section map_sec (TESS_SEC_N: none, HOME) at place map_at. TESS_ZONE_MAP goes to one */
    uint8_t map_n[TESS_SEC_N], map_sec, map_at;
    char map_name[TESS_SEC_N][16][12];
    /* the selected track's pattern (Cosmati audit J15; a build with TESS_HAS_POINTER, else 0 and 0xFF): the one playing
     * (0..7: P1..P8), and the one it changes to at the bar (0xFF: none waiting) */
    uint8_t pattern, pattern_next;
} tess_view_t;
void tess_core_view(tess_view_t *v);
/* DRUM's KIT USER (user drum samples, an 8-track build with TESS_KIT_USER; else nothing, 0): pad (0..7, the lanes KICK
 * SNARE CLAP HAT C HAT O TOM RIM BELL) of track tr given a sample: data, len samples, 16-bit mono at tess_core_rate,
 * kept by the front end until the pad is given another (or 0, len 0: EMPTY, the 808's lane plays), and its name. A
 * hit already playing it stops first. 0 done, 1 refused */
uint32_t tess_core_pad(uint32_t tr, uint32_t pad, const int16_t *data, uint32_t len, const char *name);
/* a pad's setting (TESS_PAD_*): its value, or set it (clamped; TUNE -24..24, LEVEL DECAY VEL 0..127, START 0..100,
 * CHOKE 0 OFF 1 A 2 B, REVERSE 0..1, MODE 0 VELOCITY 1 CYCLE); pad_get also: TESS_PAD_LEN its samples (0 EMPTY),
 * TESS_PAD_NLAYER the layers it plays (0..TESS_PAD_LAYERS: the first and the ones after it with a sample, in a row) */
enum { TESS_PAD_TUNE, TESS_PAD_LEVEL, TESS_PAD_DECAY, TESS_PAD_START, TESS_PAD_VEL, TESS_PAD_CHOKE, TESS_PAD_REV,
       TESS_PAD_MODE, TESS_PAD_LEN, TESS_PAD_NLAYER };
enum { TESS_PAD_VELOCITY, TESS_PAD_CYCLE, TESS_PAD_LAYERS = 4 };
int32_t tess_core_pad_get(uint32_t tr, uint32_t pad, uint32_t which);
uint32_t tess_core_pad_set(uint32_t tr, uint32_t pad, uint32_t which, int32_t v);
/* track tr a DRUM track playing KIT USER (its engine changed to DRUM first when it is not one; its pads kept): 0 done,
 * 1 refused (no such track, or a build without the USER kit) */
uint32_t tess_core_kit_user(uint32_t tr);
/* where pad's file is (KIT USER; saved with the project, TSP_SMPL): a path (the front end's: relative to its sample
 * folder, or whole), the file's size and a short hash, to find it again. ref_set: 0 done, 1 refused (no such pad, or
 * a path of TESS_PAD_REF or more bytes); a pad set EMPTY (tess_core_pad len 0) loses it. ref: 1 a path there (copied,
 * NUL ended, cut to cap), 0 none. pads_loaded: a count that steps each time a project's load set the pads (their
 * settings and paths, no sample held): the front end then loads their files again */
enum { TESS_PAD_REF = 112 };
uint32_t tess_core_pad_ref_set(uint32_t tr, uint32_t pad, const char *path, uint32_t size, uint32_t hash);
uint32_t tess_core_pad_ref(uint32_t tr, uint32_t pad, char *path, uint32_t cap, uint32_t *size, uint32_t *hash);
uint32_t tess_core_pads_loaded(void);
/* samples 6: a pad's layers 2..4 (layer 1..3; 0 is tess_core_pad's sample): a sample (as tess_core_pad's: the front
 * end's, 0 / len 0 none) and where its file is (as pad_ref_set / pad_ref; layer 0: those). MODE plays them: VELOCITY
 * the hit's velocity in equal bands, the first the softest; CYCLE each hit the next, in order. A pad set EMPTY loses its
 * layers too. 0 done, 1 refused (no such pad or layer) */
uint32_t tess_core_pad_layer(uint32_t tr, uint32_t pad, uint32_t layer, const int16_t *data, uint32_t len);
uint32_t tess_core_pad_layer_ref_set(uint32_t tr, uint32_t pad, uint32_t layer, const char *path, uint32_t size, uint32_t hash);
uint32_t tess_core_pad_layer_ref(uint32_t tr, uint32_t pad, uint32_t layer, char *path, uint32_t cap, uint32_t *size,
                                 uint32_t *hash);
/* the DRUM grid's lane (0 KICK .. 7 BELL) under (x, y), in screen pixels, while the selected track's grid is on the
 * screen (NOTES of a DRUM track); -1 elsewhere. For a front end's drop of a sample on a lane */
int32_t tess_core_lane_at(int32_t x, int32_t y);
/* the selected track (0 .. tess_core_tracks() - 1), and selecting one as KNOB 1 on TRACKS does (its sound, pages and
 * pattern; 8 tracks: the panel's bank of four with it). The selection happens at the UI's next pass */
uint32_t tess_core_track(void);
void tess_core_track_select(uint32_t t);
/* the tracks' names (an 8-track build's, the Daisy's: TESS_TNAMES; saved with the project, TSP_TNAME; else none, each
 * call refused). name: track tr's into buf (cap bytes, NUL ended; "" unnamed), its length. name_set: sets it, kept to the
 * NAME screen's set (capitals, digits, - . _ / # + and spaces; letters made capitals, others dropped), at most
 * TESS_TRACK_NAME characters, "" unnamed: 0 done, 1 refused (no such track, or a build without names). rename: selects
 * the track and opens the FM-1 screen's NAME for it at the UI's next pass (typed as tess_core_text; OK writes it), as OK
 * on Tessera MIDI's ALL does */
enum { TESS_TRACK_NAME = 8 };
uint32_t tess_core_track_name(uint32_t tr, char *buf, uint32_t cap);
uint32_t tess_core_track_name_set(uint32_t tr, const char *name);
void tess_core_track_rename(uint32_t tr);
/* track tr's label for a host (Cosmati audit G15: its audio output's name): "T1 " and its name if named, else its sound's
 * category as the browser files it (PAD, BASS, DRUM ..), else "T1" alone; into buf (cap bytes, NUL ended), its length */
uint32_t tess_core_track_label(uint32_t tr, char *buf, uint32_t cap);
/* the selected track to pattern bank (0..7: P1..P8), as its pattern key asks (Cosmati audit J15, a front end's
 * transport row; TESS_HAS_POINTER, else nothing): stopped, at once; playing, at the bar (bank the one playing: the
 * change waiting undone); not while a CHAIN runs ("STOP TO SWITCH"). The screen says which */
void tess_core_pattern(uint32_t bank);

/* ---- screen 2, TRACKS (a build whose profile has a second screen, TESS_SCR_COUNT 2: the plugin's EXPANDED mode; else
 * w and h 0 and nothing drawn). Every track at once, a row each (number, role, engine, pattern, the 16 steps of the bar
 * playing with the playhead, level, M, S), the selected one boxed; drawn when asked, at the size asked: 480 x 240 (2 px
 * a cell of the 5 x 7 face) or a small one such as 128 x 64 (1 px a cell, 21 characters a row: Andamento's screen).
 * While MIXER is the page (480 x 240): a strip a track instead (number and role, a fader with a meter, the level in dB,
 * PAN, the FX sends, M, S) */
enum { TESS_TRACKS_W = 480, TESS_TRACKS_H = 240, TESS_TRACKS_ZONES = 72 };
/* its zones (the plugin: TESS_HAS_POINTER), in the order a hit is looked for: TESS_ZONE_MUTE, _SOLO, _TLOCK (row -1: the
 * header's, every track), _LEVEL (role -1 the
 * level, 0..2 FX SEND 1..3) and TESS_ZONE_PAN (MIXER's strips) (row: the track), then TESS_ZONE_TRACK, the rows (a
 * strip's head) */
enum { TESS_ZONE_MUTE = 5, TESS_ZONE_SOLO, TESS_ZONE_LEVEL };
typedef struct {
    uint32_t w, h;                   /* as drawn (0 0: no TRACKS page in this build) */
    uint16_t screen[TESS_TRACKS_W * TESS_TRACKS_H];   /* RGB565 (host order), w x h of it, row by row */
    uint32_t zone_count;
    tess_zone_t zones[TESS_TRACKS_ZONES];
} tess_tracks_t;
void tess_core_tracks_view(tess_tracks_t *v, uint32_t w, uint32_t h);
/* what the mouse did on a TRACKS zone, as tess_tracks_t gave it: a row's CLICK selects that track (as
 * tess_core_track_select), its DOUBLE selects it and opens its EDIT page; M's CLICK is GLO's mute key (MENU MUTES: now, or waits for the bar or phrase); S's CLICK
 * latches that track's solo, or lets it go (GLO's white keys solo while held; this one stays); TURN n on the level, a
 * send or PAN: it n steps, DOUBLE its default. Mute and the level are the project's, saved as ever; the latched solo is not, as GLO's isn't */
void tess_core_tracks_do(const tess_zone_t *z, uint32_t action, int32_t n);

/* ---- a track copied, pasted, moved (an 8-track build's; a 4-track build: none, each call refused). A copy is bytes a
 * front end may keep or hand to another instance of the same build (tess_track.c has the layout).
 * copy: track's copy into out, its length (0 = cap too small; tess_core_tsp_max() always holds one).
 * paste: a copy into track: TESS_PASTE_TRACK the track whole (its MIDI OUT channel stays the target's; its mods and
 * references keep their track numbers; its routing, drum lanes and arp come with it), TESS_PASTE_SOUND the sound alone
 * (as a user preset load: the target's routing, lanes and arp kept). 0 done, 1 refused.
 * swap: tracks a and b change places whole, every reference to them (mods, FOLLOW, BRANCH, LOGIC, SOURCE, QUAD LINK,
 * timed notes, motion; the selected track) renumbered: a move up or down. 0 done, 1 refused. Motion is tracks 1..4's:
 * a track moved or pasted past 4 has none */
enum { TESS_PASTE_TRACK = 0, TESS_PASTE_SOUND = 1 };
uint32_t tess_core_track_copy(uint32_t track, uint8_t *out, uint32_t cap);
uint32_t tess_core_track_paste(uint32_t track, uint32_t what, const uint8_t *in, uint32_t len);
uint32_t tess_core_track_swap(uint32_t a, uint32_t b);

/* ---- the project, as a .tsp record (TSP1: byte for byte what SAVE > PROJECT writes on the FM-1) */
/* the music as it is now: its length, 0 = failed/too big */
uint32_t tess_core_save(uint8_t *out, uint32_t cap);
/* a record in, as SAVE > PROJECT loads one: 0 loaded, 1 not a record this firmware reads */
uint32_t tess_core_load(const uint8_t *in, uint32_t len);
/* the largest record */
uint32_t tess_core_tsp_max(void);
/* the project slots A..D (0..3), as the FM-1 keeps them (no flash here: they last as long as the core) */
uint32_t tess_core_slot_get(uint32_t slot, uint8_t *out, uint32_t cap);   /* its length, 0 = empty */
uint32_t tess_core_slot_put(uint32_t slot, const uint8_t *in, uint32_t len);   /* 0 done, 1 not a record */
void tess_core_slot_load(uint32_t slot);                                /* as SAVE > PROJECT > LOAD */
void tess_core_project_new(void);                                       /* a new project: nothing plays (slots kept) */
/* the device's MIDI and tuning setup (ROUT, DRUM's channel, NOTES OUT, TUNE, MIDI LEARN's bindings), which a project
 * load leaves alone: for a front end to keep with its own state (the plugin's, in the DAW project). save: its length
 * (TESS_SETUP_MAX at most), 0 = cap too small; load: 0 done, 1 not a setup this core reads */
#define TESS_SETUP_MAX 128u
uint32_t tess_core_setup_save(uint8_t *out, uint32_t cap);
uint32_t tess_core_setup_load(const uint8_t *in, uint32_t len);
/* 1, once, when a MIDI LEARN binding was made, cleared or forgotten since last asked (a setup loaded: not a change) */
uint32_t tess_core_setup_changed(void);

/* ---- parameters by central ID (firmware/src/pid.h: a track's P_* 0x000.., the project's G_* 0x100.., Tessera's TX_*
 * 0x200..). track 0..3 for a per-track one (else ignored) */
typedef struct {
    const char *name;                /* "TURING LEN", "LFO RATE" */
    int32_t min, max, def;
    uint32_t per_track;              /* 1: one value per track */
    uint32_t settable;               /* 1: tess_core_param_set sets it (0: a device setting, or no range) */
    int32_t span_min, span_max;      /* the widest range it can have: an engine's knob over every engine (ENGINE 1..8
                                      * change range with the track's engine), else min..max */
} tess_param_t;
/* the n-th parameter in ID order (n < tess_core_param_count): its ID; info filled. PID 0xFFFF past the end */
uint32_t tess_core_param_count(void);
uint32_t tess_core_param_at(uint32_t n, uint32_t track, tess_param_t *info);
/* 1 and info filled if pid is a parameter (actions such as LOAD are not) */
uint32_t tess_core_param_info(uint32_t pid, uint32_t track, tess_param_t *info);
int32_t tess_core_param_get(uint32_t pid, uint32_t track);
/* the stored value, clamped, as a project load sets it: 0 not settable (an action, a device setting) */
uint32_t tess_core_param_set(uint32_t pid, uint32_t track, int32_t v);
/* a key from outside (the plugin's LISTEN: a chord played to it): ROOT 0..11 on every melodic track (a drum track
 * keeps its own); minor 1 / 0 turns the song's scale to its minor / major twin (MAJ <-> MIN, PEN <-> MPEN; another
 * scale stays), -1 keeps the scale. 1 if anything changed */
uint32_t tess_core_key(uint32_t root, int32_t minor);
/* the value v as the FM-1's screen shows it ("SAW", "1/16", "250ms", "42%"), into out (cap bytes, terminated): its
 * length, 0 if pid is not a parameter */
uint32_t tess_core_param_text(uint32_t pid, uint32_t track, int32_t v, char *out, uint32_t cap);
/* the value v as a word, whole (a build with TESS_HAS_POINTER: Cosmati audit J11's lists): a name as the page shows it,
 * not cut to the FM-1's five letters ("PHASER", "FORMANT"; tess_core_param_text: "PHASE", "FORMA"); anything else as
 * tess_core_param_text. A value typed (tess_core_zone_type) takes either */
uint32_t tess_core_param_word(uint32_t pid, uint32_t track, int32_t v, char *out, uint32_t cap);

/* ---- a value typed (the plugin: TESS_HAS_POINTER). zone_param: the parameter a screen zone turns (a value's column,
 * KNOB 1..4; MIXER's LEVEL, PAN, a send): 1 with its central ID and track, 0 none (a list's row, an action, a page's own
 * knob). zone_type: text typed for that zone ("440", "-6 dB", "1/8", "SAW", any case, spaces or not) sets it: a name or a
 * value as the screen shows it, else the value whose shown number is nearest. 0 set, 1 refused. The browser's FIND cell
 * (its count): the text filters the list to the sounds whose name has it, any case; "" shows them all again */
uint32_t tess_core_zone_param(const tess_zone_t *z, uint32_t *pid, uint32_t *track);
uint32_t tess_core_zone_type(const tess_zone_t *z, const char *text);
/* the shown page's eight knobs, for a host's controller knobs (the plugin: CLAP remote controls; a build with
 * TESS_HAS_POINTER, else none): pid[k] / track[k] (8 each) the central ID and track KNOB k + 1 sets (k 0..3), then with
 * OCT- held (k 4..7, on a page with an OCT- layer; a knob that sets the same both ways only once); pid 0xFFFF: none
 * (an action, a list's row, a page's own knob). name: the page's title (cap bytes, terminated). How many there are */
uint32_t tess_core_page_knobs(uint32_t *pid, uint32_t *track, char *name, uint32_t cap);

/* ---- a DAW's transport (a build with TESS_HOST_CLOCK). Each host block while the DAW plays, before its audio, and
 * once when it stops. playing: its PLAY; bpm: its tempo; beats: its position at the block's start (quarter notes
 * from its zero). With CLK INT, Tessera follows it: PLAY starts every track where it would be after playing from the
 * DAW's zero (Song Position), its beat position drives the clock (fractional tempos, tempo changes, no drift), a jump
 * (a loop, a locate) seeks again; STOP stops. has_pos 0: a transport with no position (start and stop only, Tessera's
 * own BPM). */
void tess_core_host(int playing, int has_pos, double bpm, double beats);
/* PERF's MACRO 1..4 (k 0..3), 0..100: the project's, cord sources */
uint32_t tess_core_macro(uint32_t k);
void tess_core_macro_set(uint32_t k, uint32_t v);
/* where the song is, in quarter notes from its top (the bar and beat counters); the BPM shown */
double tess_core_position(void);
uint32_t tess_core_bpm(void);
/* the Mono look's ink by name, as MENU > COLOR sets it ("YELLOW", "HOT PINK": tools/gen_ui_palettes.py MONO_INK): 1 if
 * set, 0 for an unknown name or a build without the Mono look. A device setting: not in the project */
uint32_t tess_core_ink(const char *name);
/* MENU > GROUND: 1 LIGHT (the light inks, on paper), 0 DARK; the setting as it is now. A device setting, as the ink */
uint32_t tess_core_ground(int light);
/* MENU > COLOR's choices: how many (0 without the Mono look); for i below that, choice i's name and its four track
 * colours as 0xRRGGBB (alike for one ink; MOSAIC, SUNSET, OCEAN, NEON differ). name or rgb may be 0 */
uint32_t tess_core_ink_at(uint32_t i, const char **name, uint32_t rgb[4]);

/* ---- GENERATE (a build with TESS_GENERATE: firmware/src/generate.c): a whole piece in one press, from a style and a
 * seed. The piece is an ordinary project (every setting one a player could make), from a new project: the same style,
 * seed and variation give the same .tsp. Playing, it plays on; stopped, it stays stopped */
enum { TESS_GEN_KEEP_TEMPO = 1 };    /* tess_core_generate's flags: the tempo as it is (a DAW or MIDI clock drives) */
/* the styles: how many (0: a build without GENERATE), and style s's name ("AUTUMN", "WOZZA" ..) */
uint32_t tess_core_gen_styles(void);
const char *tess_core_gen_style(uint32_t s);
/* a new piece: style, seed (0 reads as 1), variation 0..100 (how wide each pick is in its range; 100 as the styles were
 * tuned). The project before it is kept for tess_core_gen_swap. 0 made, 1 refused */
uint32_t tess_core_generate(uint32_t style, uint32_t seed, uint32_t variation, uint32_t flags);
/* before / after: the project before the last piece and what is there now change places. 0 done, 1 nothing kept */
uint32_t tess_core_gen_swap(void);
/* the last piece's style, seed and variation (each may be 0): 1, or 0 none yet */
uint32_t tess_core_gen_last(uint32_t *style, uint32_t *seed, uint32_t *variation);

#ifdef __cplusplus
}
#endif
