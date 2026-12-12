/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the UI (firmware/src/ui*.c with the sound sources of hostsim.c;
 * the display and the HAL are stubs, the buttons and knobs are driven through them):
 *   SOUNDS     a sound load (PRESETS knob / page, Init sound, user preset) changes the sound only: the
 *              steps, LEN DIV SWING GATE, ARP, SCL, the SLICER and the mix stay the track's. Power-on:
 *              every sequencer empty.
 *   PATTERNS   SEQ > PATTERNS: KNOB 1 PAT (factory patterns, then user presets that hold one), OCT+
 *              LOAD; over the user's steps the REPLACE? dialog (OCT- / OCT+); the PRESETS hint.
 *   UNDO       a load keeps a copy of the track; EDIT held swaps back what the loads changed (again:
 *              redo); browsing keeps the copy from before the first load; power-on and projects: none.
 *   REC        a tap on every screen arms/disarms the selected track; PLAY starts recording, without navigation.
 *              Long REC never clears. On STEP, armed and playing: keys do not write the
 *              cursor step. With the ARP on, the arp's notes are recorded, not the keys.
 *   MIDI IN    GLO > SYSTEM ROUT: four-channel ranges / SEL, note-offs follow their note-ons.
 *   SAVE       NAME opens while playing, the write says "STOP TO SAVE"; a used slot asks OVERWRITE? (OCT+ / OCT-).
 *   ACTIONS    OCT- / OCT+ Esc / Enter off Stage, on release, never both together; the sheets (USER, PROJECT:
 *              a slot's; the pattern's: Clear pattern, TOOLS gone); the OCT LEDs (OCT- lit, OCT+ blinks).
 *   TRACKS     the PRESETS knob does nothing there; KNOB 1 is MUTE.
 *   GRID       SEQ > STEP on a DRUM track: white keys toggle the selected lane's steps of the page, black
 *              keys 1..8 select the lane (and only they play), 9 held = ACC, 10 / 11 the page; KNOB 1..4 STEP
 *              LANE HIT ACC; the key LEDs (hits, the playhead inverted, the lane, ACC, the page keys); a step's
 *              GM notes shown on their lanes and made the lane's own by an edit; live recording into the grid
 *              (lane keys on the grid, GM keys elsewhere; other GM drums as notes; no TIE holds); 12 BEAT from
 *              PATTERNS fills the grid (undo); sound loads keep it, and other engines play it as GM notes.
 *   ROLL       the rolling digits of the card values and the header BPM: strips only, the last frame static,
 *              direction, retarget, the snaps (fast turn, names, shape, page, track, palette, force).
 * Built and run by tests/run_tests.sh. */
#include <stddef.h>
#include <stdint.h>
static uint32_t host_slots[3u * 0x14000u / 4u];          /* USR1..3 (zero: empty), as the flash at 0xA0000 */
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
#define main hostsim_main
#include "hostsim.c"
#undef main
#include "pid_help_unpack.h"                           /* (the packed help texts: test_help_all) */

/* ------------------------------------------------------------ HAL stubs --- */
#include "../platform/core/host_hal.h"           /* the HAL stubs (fm1_*, the screen, the LEDs) */
#include "../firmware/src/core_ui_sources.h"   /* the UI and the projects: the second shared list */
#include "demo_steps.h"
#include "../platform/core/host_boot.h"          /* screen_clear, ui_power_on (main.c melodee_init) */

/* a stretch of sequencer time in one go (mix.c: units, on every clock) */
static void units_block(uint32_t units) { events_block(0); seq_advance(units); }
static int check(const char *what, int ok)
{
    printf("ui: %-74s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

/* power-on with track 1 on a general engine (TRIO; SID until 2026-11-12): for the general user presets, the generic ENV / LFO pages and the
 * knobs on p[] (the general paths, whatever track 1 powers on with) */
static void ui_power_on_general(void)
{
    ui_power_on();
    set_engine_of(&trk[0], 6);
    trk[0].engine = trk[0].eng_req;
}

/* one UI frame (input, then the drawing on the stub display) */
static void frame(void)
{
    host_ticks += 16000u;
    fm1_ms += 16u;
    host_frame_n++;
    ui_input();
    ui_draw();
#ifdef ANN_VER
    ui_speak(fm1_ms);                             /* (as main.c: the screen reader after the drawing) */
#endif
}
static void press(uint32_t label)                 /* a tap: down, a frame, up, a frame */
{
    fm1_ms += 320u; /* Separate navigation taps; dedicated tests exercise double-taps. */
    fm1_in.buttons |= 1u << panel.btn[label];
    host_pressed |= 1u << panel.btn[label];
    frame();
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    frame();
}
static void hold(uint32_t label)                  /* held 0.8 s, then let go */
{
    uint32_t k;
    fm1_ms += 320u; /* Separate navigation taps; dedicated tests exercise double-taps. */
    fm1_in.buttons |= 1u << panel.btn[label];
    host_pressed |= 1u << panel.btn[label];
    for (k = 0; k < 52u; k++)
        frame();
    fm1_in.buttons &= ~(1u << panel.btn[label]);
    frame();
}
static void press(uint32_t label);
static void btn_down(uint32_t label);
static void btn_up(uint32_t label);
static void edit_redo(void)                       /* EDIT held + OCT+: redo a load */
{
    fm1_in.buttons |= 1u << panel.btn[B_EDIT];
    frame();
    press(B_OCTUP);
    fm1_in.buttons &= ~(1u << panel.btn[B_EDIT]);
    frame();
}
static void turn(uint32_t role, int32_t s)
{
    host_enc[panel.enc[role]] += s * panel.dir[role];
    frame();
    host_ticks += 200000u;                        /* (no knob acceleration between the turns: */
    fm1_ms += 200u;                               /* each one a slow detent, loaded at once) */
}
static void stop_transport(void) { transport_req = 0; song.playing = 0; }
/* a sheet: the slot's or the note's (OCT+ tapped: Enter) or the page's (OCT+ held) unless open, KNOB 1 to the row
 * labelled so, OCT+ does it */
static void sheet_do(const char *label)
{
    uint32_t i, n;
    if (pop.on != POP_SHEET) {
        if (oct_enter_ok())
            press(B_OCTUP);
        else
            hold(B_OCTUP);
    }
    if (pop.on != POP_SHEET)
        return;
    for (i = 0; i < pop.n && !str_eq(pop.rows[i].label, label); i++)
        ;
    for (n = 0; n < 16u && pop.sel < i && pop.sel + 1u < pop.n; n++)
        turn(EN_K1, 1);
    for (n = 0; n < 16u && pop.sel > i; n++)
        turn(EN_K1, -1);
    press(B_OCTUP);
}
/* a slot's stored project (its TSP1 record, decoded into proj_scratch) */
static int stored(uint32_t slot) { return proj_bank_len[slot] && tsp_valid(proj_bank_slot[slot], proj_bank_len[slot]); }
static int16_t stored_param(uint32_t slot, uint32_t track, uint32_t id)
{
    return stored(slot) ? proj_scratch.t[track].p[id] : -32768;
}
static uint8_t stored_note(uint32_t slot, uint32_t track, uint32_t step)
{
    return stored(slot) ? proj_scratch.t[track].step[step].note[0] : 0;
}
static int msg_is(const char *s) { return ui.msg_t && str_eq(ui.msg, s); }
static void my_steps(track_t *t)                  /* "recorded" steps */
{
    uint32_t i;
    track_defaults_steps(t);
    for (i = 0; i < 32u; i += 3u) {
        t->step[i].note[0] = (uint8_t)(40 + i);
        t->step[i].n = 1;
        t->step[i].time = ST_NOTE;
        t->step[i].vel = 99;
    }
    t->p[P_SLEN] = 32;
}

static void go_page(uint32_t graph)               /* the page that draws graph */
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == graph)
            break;
    ui.home = 0;
    ui.page = (uint8_t)i;
    page_entered();
}
/* the sound of a track: engine, preset and the parameters that are not the track's own (param_kept) */
static int same_sound(const track_t *a, const track_t *b)
{
    uint32_t i;
    for (i = 0; i < P_COUNT; i++)
        if (!param_kept(i) && a->p[i] != b->p[i])
            return 0;
    return a->eng_req == b->eng_req && a->preset == b->preset;
}

/* sounds never touch the steps; the arp, the scale, the SLICER and the pattern parameters are the track's */
static int test_sound_loads(void)
{
    int bad = 0;
    uint32_t i, empty = 1;
    track_t *t = &trk[0], before;
    ui_power_on();
    for (i = 0; i < NTRK; i++)
        empty &= (uint32_t)seq_is_empty(&trk[i]);
    bad += check("power-on: the four sounds, every sequencer empty, no undo copy", empty && undo.trk == 0 && undo_depth == 0 &&
                 trk[3].eng_req == ENGI_DRUM && trk[3].preset == 0u && trk[0].preset == TRK_DEF[0][1]);
    set_engine_of(t,6);
    my_steps(t);
    t->p[P_E0 + 1] = 77;                          /* a sound edit */
    t->p[P_AMODE] = 2;                            /* and the track's own settings */
    t->p[P_AOCT] = 3;
    t->p[P_SCALE] = 2;
    t->p[P_TRANS] = 5;
    t->p[P_RESERVED45] = 1;
    t->p[P_RESERVED46] = 4;
    t->p[P_SDIV] = 1;
    t->p[P_LEVEL] = 90;
    before = *t;
    turn(EN_PRESET, 1);                           /* HOME: the next preset */
    bad += check("PRESETS on HOME loads the sound: steps, LEN, DIV untouched", t->preset == (uint8_t)((before.preset + 1u) % ENGINES[6]->npresets) &&
                 !memcmp(t->step, before.step, sizeof t->step) && t->p[P_SLEN] == 32 && t->p[P_SDIV] == 1);
    bad += check("..ARP, SCL, the SLICER and the mix stay the track's", t->p[P_AMODE] == 2 && t->p[P_AOCT] == 3 && t->p[P_SCALE] == 2 &&
                 t->p[P_TRANS] == 5 && !t->p[P_RESERVED45] && !t->p[P_RESERVED46] && t->p[P_LEVEL] == 90);
    bad += check("..and no warning about the sequence", !msg_is("T1 SEQ REPLACED"));
    for (i = 0; i < ENGINES[6]->npresets; i++)
        if (str_eq(eng_preset(ENGINES[6], i)->name, "ARP LEAD"))
            break;
    t->p[P_AMODE] = 0;
    t->preset = (uint8_t)(i - 1u);
    turn(EN_PRESET, 1);
    bad += check("ARP LEAD (an arp-named preset) leaves the track arp off", t->preset == i && t->p[P_AMODE] == 0);
    t->p[P_AMODE] = 2;
    before = *t;
    for (i = 0; i < ENGINES[6]->npresets - before.preset + 1u; i++) /* through TRIO's remaining sounds, into next engine */
        turn(EN_PRESET, 1);
    bad += check("browsing on, into another engine: the steps still untouched", t->eng_req != before.eng_req &&
                 !memcmp(t->step, before.step, sizeof t->step) && t->p[P_AMODE] == 2);
    bad += check("browsing keeps the copy from before the first load", undo.trk == 1u && undo.what == UNDO_SOUND &&
                 undo.p[P_E0 + 1] == before.p[P_E0 + 1] && undo.eng == before.eng_req && undo.preset == before.preset);
    t->step[0].note[0] = 99;                      /* recorded after the loads */
    hold(B_EDIT);
    bad += check("EDIT held: the sound back (UNDO T1); steps recorded since stay", same_sound(t, &before) &&
                 t->step[0].note[0] == 99 && msg_is("UNDO T1"));
    bad += check("EDIT held does not open the SAVE pages", ui.home);
    edit_redo();
    bad += check("EDIT + OCT+: the loads again (REDO T1)", t->eng_req != before.eng_req && t->step[0].note[0] == 99 &&
                 msg_is("REDO T1") && ui.home && !song.octave);
    hold(B_EDIT);
    t->p[P_LEVEL] = 50;                           /* a mix change after the undo */
    turn(EN_PRESET, 1);                           /* a load after an undo copies the track as it is now */
    hold(B_EDIT);
    bad += check("a load after the undo: its own copy; the mix (LEVEL) is never swapped", same_sound(t, &before) && t->p[P_LEVEL] == 50);
    press(B_SAVE);
    bad += check("SAVE tap opens the SAVE pages (on release)", !ui.home && cur_page()->fam == FAM_SAVE);
    /* Init sound (set_engine), user preset load: the sound only, undoable; one copy for all tracks */
    ui_power_on();
    my_steps(&trk[1]);
    trk[1].p[P_RESERVED45] = 2;
    before = trk[1];
    track_select(1);
    set_engine(trk[1].eng_req);                   /* Init sound */
    bad += check("Init sound: the sound only (steps and SLICER kept), a copy of T2", undo.trk == 2u &&
                 !memcmp(trk[1].step, before.step, sizeof before.step) && !trk[1].p[P_RESERVED45]);
    track_select(0);
    set_engine_of(&trk[0], 6);                    /* (a general sound) */
    my_steps(&trk[0]);
    trk[0].p[P_SDIV] = 2;
    up_store(3, "MINE");
    bad += check("a user preset keeps its pattern in the record (format unchanged)", up_used(3) && up_rec(3)->note[0] == 40);
    trk[0].p[P_SDIV] = 0;
    track_defaults_steps(&trk[0]);
    trk[0].step[5].note[0] = 33;
    trk[0].step[5].n = 1;
    before = trk[0];
    up_load(3);
    bad += check("a user preset load: the sound only (steps, DIV kept); the copy is now T1's", trk[0].user == 4u && undo.trk == 1u &&
                 !memcmp(trk[0].step, before.step, sizeof before.step) && trk[0].p[P_SDIV] == 0);
    undo_swap();
    bad += check("undo of a user preset load", trk[0].user == 0 && !memcmp(trk[0].step, before.step, sizeof before.step));
    /* project load: no copy, and the old one is gone */
    project_save(1);
    up_load(3);
    project_load(1);
    bad += check("a project load drops the copy and takes none", undo.trk == 0 && undo_depth == 0);
    ui_power_on();
    bad += check("sample engines retired with reserved IDs",!eng_ok(4) && !eng_ok(8) && !eng_ok(13) && !eng_ok(14));
    host_808_kit(t);
    t->preset = 0;                             /* a project written before the factory removal */
    my_steps(t);
    t->p[P_LEVEL] = 71;
    before = *t;
    project_save(0);
    apply_preset_to(t, 0);
    track_defaults_steps(t);
    project_load(0);
    bad += check("saved 808 DRUM keeps every parameter and step with valid display metadata",
                 t->eng_req == ENGI_DRUM && t->preset == 0u && !memcmp(t->p, before.p, sizeof t->p) &&
                 !memcmp(t->step, before.step, sizeof t->step));
    printf("ui: undo level %u bytes\n", (unsigned)sizeof undo);
    return bad;
}

/* the phrases (SEQ > PHRASES, the factory patterns) are gone: no page, a sound load leaves the steps as they are */
static int test_no_phrases(void)
{
    int bad = 0;
    uint32_t i, found = 0;
    track_t *t = &trk[0];
    step_t keep[NSTEP];
    ui_power_on();
    for (i = 0; i < NPAGES; i++)
        found |= str_eq(PAGES[i].title, "PHRASES");
    bad += check("no SEQ > PHRASES page", !found);
    bad += check("the parts power on with empty sequencers", seq_is_empty(&trk[0]) && seq_is_empty(&trk[1]) &&
                 seq_is_empty(&trk[2]) && seq_is_empty(&trk[3]));
    demo_pat16(t, DEMO_ACID);
    memcpy(keep, t->step, sizeof keep);
    set_engine_of(t, ENGI_FM6);
    apply_preset_to(t, 0);
    go_page(GR_BROWSE);
    turn(EN_K2, 1);
    bad += check("a sound load from the browser keeps the steps", !memcmp(keep, t->step, sizeof keep));
    return bad;
}

static void go_title(const char *title);
/* SEQ (Tessera): GEN's MODE first, then what the MODE plays (STEP: NOTES; ARP: NOTES, ARP; a generator: PATTERN),
 * TEMPO PATTERNS SONG always; the ARP button: how it is shaped (EVOLVE, TWEAK, TIMING..; ARP: ARP 2, TWEAK) */
static const char *btn_taps(uint32_t b, char *got, size_t cap, uint32_t n)   /* n taps of b from HOME: the titles */
{
    size_t used = 0;
    got[0] = 0;
    go_home();
    while (n--) {
        press(b);
        used += (size_t)snprintf(got + used, cap - used, "%s%s", used ? " " : "", ui.home ? "HOME" : cur_page()->title);
        if (used >= cap) used = cap - 1u;
    }
    return got;
}
static const char *seq_taps(char *got, size_t cap, uint32_t n) { return btn_taps(B_SEQ, got, cap, n); }
/* PHYS SYMP's CHRD (an F_INT shown as 8 names over 0..127): a click of KNOB 2 is the next name, both ways, to the ends */
static int test_phys_chrd_click(void)
{
    int ok = 1;
    uint32_t i;
    ui_power_on();
    set_engine_of(&trk[0], ENGI_PHYS);
    trk[0].engine = trk[0].eng_req;
    TSEL->p[P_E0] = PM_SYMP;
    TSEL->p[P_E1] = 70;                           /* (MIN: 64..79, inside its range) */
    go_title("EDIT 1");
    turn(EN_K2, 1);
    ok &= TSEL->p[P_E1] == 80;                    /* SUS: 80..95, from its start */
    turn(EN_K2, -1);
    turn(EN_K2, -1);
    ok &= TSEL->p[P_E1] == 48;                    /* MAJ */
    for (i = 0; i < 10u; i++) turn(EN_K2, 1);
    ok &= TSEL->p[P_E1] == 112;                   /* ROOT, and no further */
    for (i = 0; i < 10u; i++) turn(EN_K2, -1);
    ok &= TSEL->p[P_E1] == 0;                     /* OCT */
    return check("PHYS CHRD: one click of KNOB 2 a name (OCT 5TH 4TH MAJ MIN SUS 7TH ROOT), both ways", ok);
}
/* SEQ: what plays; the ARP button: how it is shaped (3.3, issue #441) */
static int test_gen_family(void)
{
    static const char STEP[] = "GEN NOTES TEMPO PATTERNS SONG GEN", STEP_A[] = "EVOLVE TWEAK TIMING EVOLVE",
                      ARP[] = "GEN NOTES ARP TEMPO PATTERNS SONG GEN", ARP_A[] = "TWEAK TWEAK TWEAK",
                      GEN[] = "GEN PATTERN TEMPO PATTERNS SONG GEN",
                      GEN_A[] = "EVOLVE FORM TWEAK TWEAK 2 LENGTH TIMING ENERGY EVOLVE";
    char got[128];
    int bad = 0, in_seq = 0, pattern_seq = 0;
    uint32_t k, n = 0;
    ui_power_on();
    bad += check("SEQ in STEP: GEN NOTES TEMPO PATTERNS SONG, then GEN again (PATTERN: GEN's)",
                 str_eq(seq_taps(got, sizeof got, 6), STEP));
    if (!str_eq(got, STEP)) printf("    got: %s\n", got);
    bad += check("ARP in STEP: STEP EVOLVE, TWEAK (its HUMAN), TIMING (its SHAPE, HUMAN), round again",
                 str_eq(btn_taps(B_ARP, got, sizeof got, 4), STEP_A));
    if (!str_eq(got, STEP_A)) printf("    got: %s\n", got);
    TSEL->p[P_AMODE] = 1;                       /* (ARP: GEN's MODE) */
    bad += check("SEQ in ARP: GEN NOTES ARP (its MODE RATE OCT GATE) TEMPO PATTERNS SONG",
                 str_eq(seq_taps(got, sizeof got, 7), ARP));
    if (!str_eq(got, ARP)) printf("    got: %s\n", got);
    bad += check("ARP in ARP: TWEAK (SHIFT, HUMAN) alone; ARP 2 is ARP's OCT- layer", str_eq(btn_taps(B_ARP, got, sizeof got, 3), ARP_A));
    if (!str_eq(got, ARP_A)) printf("    got: %s\n", got);
    go_title("TWEAK");
    turn(EN_SELECT, 1);
    n = str_eq(cur_page()->title, "TWEAK");
    bad += check("SELECT on the ARP button's lane: its pages only (TWEAK)", n);
    {                                             /* ARP, OCT- held: SWING, PROB, HOLD, ORDER (ARP 2 folded in, beta7) */
        int16_t pr = TSEL->p[P_APROB];
        go_title("ARP");
        n = cur_page()->id[0] == P_AMODE && (oct_leds() & 1u);
        fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
        frame();
        n &= cur_page()->id[0] == P_ASWING && cur_page()->id[1] == P_APROB && cur_page()->id[2] == P_AHOLD &&
             cur_page()->id[3] == P_AORDER;
        turn(EN_K2, -2);
        n &= TSEL->p[P_APROB] != pr;
        fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
        frame(); frame();
        n &= str_eq(cur_page()->title, "ARP") && !ui.home && cur_page()->id[0] == P_AMODE;
        TSEL->p[P_APROB] = pr;
        bad += check("ARP: OCT- lit; held, KNOB 1-4 SWING PROB HOLD ORDER; let go after a turn: ARP, no Back", n);
    }
    {                                             /* MIDI IN, OCT- held: KNOB 4 is PPQN (CLK's place), the rest as they are */
        int16_t clk = song.g[G_CLOCK];
        go_title("MIDI IN");
        n = cur_page()->id[3] == G_CLOCK && (oct_leds() & 1u);
        fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
        frame();
        n &= str_eq(cur_page()->title, "MIDI IN") && cur_page()->id[0] == G_MIDI && cur_page()->id[3] == G_PPQN;
        turn(EN_K4, 1);
        n &= song.g[G_PPQN] == 1 && song.g[G_CLOCK] == clk;
        fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
        frame(); frame();
        n &= str_eq(cur_page()->title, "MIDI IN") && !ui.home && cur_page()->id[3] == G_CLOCK;
        song.g[G_PPQN] = 0;
        bad += check("MIDI IN: OCT- lit; held, KNOB 4 PPQN (CLK kept); let go after a turn: MIDI IN, no Back", n);
    }
    {
        uint32_t tr = song.sel;
        int8_t sh = tessera.evolve[tr].shift;
        go_title("TWEAK");
        turn(EN_K1, 2);
        n = tessera.evolve[tr].shift == sh + 2;
        turn(EN_K2, 3);
        n &= tessera.evolve[tr].drop == 0;
        tessera.evolve[tr].shift = sh;
        bad += check("TWEAK on an ARP track: KNOB 1 SHIFT turns, DROP stays (ARP 2's PROB)", n);
    }
    {
        int16_t *vp;
        const param_desc_t *d1, *d2, *d3;
        int16_t len;
        go_title("GEN");
        TSEL->p[P_AMODE] = 0;
        d1 = page_desc(cur_page(), 1, &vp);
        d2 = page_desc(cur_page(), 2, &vp);
        d3 = page_desc(cur_page(), 3, &vp);
        len = TSEL->p[P_SLEN];
        turn(EN_K2, -1);
        n = d1 && d2 && d3 && str_eq(d1->label, "LEN") && str_eq(d2->label, "DIV") && str_eq(d3->label, "GATE") &&
            TSEL->p[P_SLEN] == len - 1;
        TSEL->p[P_SLEN] = len;
        bad += check("GEN on a STEP track: MODE LEN DIV GATE (PATTERN's, KNOB 2 sets LEN)", n);
    }
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_TURING);
    bad += check("SEQ in a generator: GEN PATTERN TEMPO PATTERNS SONG", str_eq(seq_taps(got, sizeof got, 6), GEN));
    if (!str_eq(got, GEN)) printf("    got: %s\n", got);
    ui.fam_last[FAM_ARP] = 0;
    bad += check("ARP in a generator: EVOLVE FORM TWEAK TWEAK 2 LENGTH TIMING ENERGY, round again",
                 str_eq(btn_taps(B_ARP, got, sizeof got, 8), GEN_A));
    if (!str_eq(got, GEN_A)) printf("    got: %s\n", got);
    bad += check("ARP on a generator's track: the MODE stays (the generator keeps playing)",
                 seqm_get(song.sel) == 1u + TESS_ENG_TURING);
    go_title("LENGTH");                           /* NOTE LENGTH: KNOBS 1-3 its own, a step a turn; KNOB 4 PATTERN's GATE */
    {
        uint32_t tr = song.sel;
        int16_t g = trk[tr].p[P_SGATE];
        turn(EN_K1, 5);
        turn(EN_K2, 1);
        turn(EN_K3, -1);
        turn(EN_K4, 3);
        bad += check("LENGTH: MODE FIXED, LEN 1/4, KEYS 3 a step a turn; KNOB 4 the GATE",
                     tessera.nl_mode[tr] == NL_FIXED && tessera.nl_len[tr] == 3u && tessera.nl_keys[tr] == 3u &&
                     trk[tr].p[P_SGATE] > g);
        turn(EN_K1, -5);
        bad += check("LENGTH: back to STEP", tessera.nl_mode[tr] == NL_STEP);
    }
    go_title("TIMING");                           /* SUB: KNOB 1 RATCH a step a turn, KNOB 2 CHANCE; 3 and 4 nothing */
    {
        uint32_t tr = song.sel;
        turn(EN_K1, 1);
        turn(EN_K1, 4);
        turn(EN_K2, -3);
        turn(EN_K3, 2);
        turn(EN_K4, -2);
        bad += check("TIMING: RATCH x3 a step a turn, CHANCE turned down from 100, KNOB 3 and 4 nothing",
                     tessera.sub_ratch[tr] == 2u && tessera.sub_chance[tr] < 100u && tessera.sub_chance[tr] > 0u &&
                     str_eq(cur_page()->title, "TIMING"));
        turn(EN_K1, -1);
        turn(EN_K1, -1);
        turn(EN_K1, -1);
        bad += check("TIMING: back to x1, kept there", tessera.sub_ratch[tr] == 0u);
        tessera_param_set(tr, TX_SUB_CHANCE, 100);
        uint32_t oct = song.octave, shape = tessera.sub_shape[tr], hum = tessera.sub_human[tr];   /* OCT- held: KNOB 1 SPLIT, KNOB 2 HOW; 3 and 4 nothing, no octave */
        btn_down(B_OCTDN);
        frame();
        turn(EN_K1, 5);
        turn(EN_K2, 1);
        turn(EN_K3, 2);
        turn(EN_K4, -2);
        btn_up(B_OCTDN);
        frame();
        bad += check("TIMING, OCT- held: SPLIT up, HOW PUSH, the rest untouched, no octave",
                     tessera.sub_split[tr] > 0u && tessera.sub_split_how[tr] == TESS_SPLIT_PUSH &&
                     tessera.sub_ratch[tr] == 0u && tessera.sub_shape[tr] == shape && tessera.sub_human[tr] == hum && song.octave == oct);
        tessera_param_set(tr, TX_SUB_SPLIT, 0);
        tessera_param_set(tr, TX_SUB_SPLIT_HOW, 0);
    }
    if (tessera.mode[song.sel] != TESS_ENG_OFF && tessera.mode[song.sel] != TESS_ENG_GRIDS) {
        uint32_t tr = song.sel, oct = song.octave;    /* TWEAK, OCT- held: KNOB 2 HOW, KNOB 3 RHYTHM (KNOB 1 RANDOM) */
        int8_t sh = tessera.evolve[tr].shift;
        go_title("TWEAK");
        btn_down(B_OCTDN);
        frame();
        turn(EN_K2, 1);
        turn(EN_K2, 1);
        turn(EN_K3, 1);
        btn_up(B_OCTDN);
        frame();
        bad += check("TWEAK, OCT- held: HOW CONTRA a step a turn, RHYTHM SOURCE, SHIFT untouched, no octave, no Back",
                     tessera.follow_how[tr] == TESS_FH_CONTRA && tessera.follow_rhy[tr] == TESS_FR_SOURCE &&
                     tessera.evolve[tr].shift == sh && song.octave == oct && !ui.home);
        tessera_param_set(tr, TX_TW_FHOW, 0);
        tessera_param_set(tr, TX_TW_FRHY, 0);
    } else
        bad += check("TWEAK, OCT- held: a generator track to test on", 0);
    go_title("ENERGY");                           /* ENERGY, the project's: KNOB 1 ARC, KNOB 2 RESTS; 3 and 4 nothing */
    {
        turn(EN_K1, 3);
        turn(EN_K2, 5);
        turn(EN_K3, 2);
        turn(EN_K4, -2);
        bad += check("ENERGY: ARC and RESTS turned up from 0 (the project's, whichever track), KNOB 3 and 4 nothing",
                     tessera.en_arc > 0u && tessera.en_rests > tessera.en_arc && str_eq(cur_page()->title, "ENERGY"));
        tessera_param_set(0, TX_EN_ARC, 0);
        tessera_param_set(0, TX_EN_RESTS, 0);
    }
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_OFF);
    TSEL->p[P_AMODE] = 0;
    for (k = 0; k < NPAGES; k++)
        if (PAGES[k].fam == FAM_SEQ && (PAGES[k].graph == GR_EVOLVE || PAGES[k].graph == GR_FORM || PAGES[k].graph == GR_TWEAK ||
                                        PAGES[k].graph == GR_TWEAK2 || PAGES[k].graph == GR_NOTELEN))
            in_seq++;
        else if (PAGES[k].fam == FAM_SEQ && str_eq(PAGES[k].title, "PATTERN"))
            pattern_seq = 1;
    bad += check("EVOLVE, FORM, TWEAK keep ARP's family (no step pages: SEQ shows them); PATTERN is SEQ's", !in_seq && pattern_seq);
    ui_power_on();
    go_title("GEN");
    k = tessera.mode[song.sel];
    turn(EN_K1, 1);
    n = seqm_get(song.sel) == 1u && TSEL->p[P_AMODE] && tessera.mode[song.sel] == TESS_ENG_OFF;
    TSEL->p[P_AMODE] = 3;                         /* (UPDN: kept for ARP's MODE again) */
    turn(EN_K1, 1);
    n &= tessera.mode[song.sel] == TESS_ENG_CHORD && !TSEL->p[P_AMODE];
    turn(EN_K1, 1);
    n &= tessera.mode[song.sel] == TESS_ENG_TURING;
    turn(EN_K1, -1);
    turn(EN_K1, -1);
    n &= TSEL->p[P_AMODE] == 3 && tessera.mode[song.sel] == TESS_ENG_OFF;
    turn(EN_K1, -1);
    bad += check("GEN: KNOB 1 is MODE: STEP, ARP (its MODE kept), CHORD, TURING ..; STEP turns ARP off",
                 k == TESS_ENG_OFF && n && !TSEL->p[P_AMODE] && !seqm_get(song.sel));
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_SERIES);
    turn(EN_K1, 1);
    n = tessera.mode[song.sel] == TESS_ENG_ANSWER;
    turn(EN_K1, 1);
    n &= tessera.mode[song.sel] == TESS_ENG_ANSWER;
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_OFF);
    turn(EN_K1, 20);
    n &= tessera.mode[song.sel] == TESS_ENG_ANSWER;
    turn(EN_K1, -20);
    bad += check("GEN: MODE's knob ends at ANSWER (SERIES, then ANSWER) and turns back to STEP",
                 n && !seqm_get(song.sel) && !TSEL->p[P_AMODE]);
    turn(EN_K1, 2);
    go_title("PATTERN");                          /* (a generator on: PATTERN is upstream's all the same) */
    k = tessera.mode[song.sel];
    {
        int32_t len = TSEL->p[P_SLEN];
        turn(EN_K1, -1);
        bad += check("PATTERN: KNOB 1 is LEN again, the generator left as it is (GEN owns MODE)",
                     tessera.mode[song.sel] == k && TSEL->p[P_SLEN] == len - 1);
    }
    for (k = 0, n = 0; k < NPAGES; k++)
        n += str_eq(PAGES[k].title, "FEEL");
    bad += check("no FEEL page: PATTERN's DIV SWING GATE are reachable again", n == 0);
    go_title("EVOLVE");
    bad += check("GEN's pages are not step pages: the keys play, they write no step", !song.seq_mode);
    return bad;
}

/* AWAKE's step entry (ui_awake.c): on GEN the keys are its steps, silent; a white key picks a step, KNOB 1 sets its A,
 * KNOB 2 its B; the same key lets it go (KNOB 1 MODE, KNOB 2 LEN A again); a page change lets it go too */
static uint32_t key_at(int black, uint32_t p);
static void tap_key(uint32_t k);
static int test_awake_entry(void)
{
    int bad = 0;
    const gen_awake_t *a;
    uint32_t v, w, la, leds;
    ui_power_on();
    go_title("GEN");
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_AWAKE);
    frame();
    a = tessera_awake(song.sel);
    la = a->len_a;
    bad += check("AWAKE on GEN: the keys are its steps, silent (keys mode 2)", awake_entry_on() && song.grid == 2u && !a->edit);
    tap_key(key_at(0, 2));
    v = gen_awake_a(a, 2);
    w = gen_awake_b(a, 2);
    turn(EN_K1, 1);
    turn(EN_K2, 1);
    bad += check("white key 3: step 3 picked; KNOB 1 raises its A, KNOB 2 its B (MODE and LEN A untouched)",
                 a->edit == 0x22u && gen_awake_a(a, 2) == (v < 8u ? v + 1u : 8u) && gen_awake_b(a, 2) == (w < 7u ? w + 1u : 7u) &&
                 tessera.mode[song.sel] == TESS_ENG_AWAKE && a->len_a == la);
    for (v = 0; v < 10u; v++) turn(EN_K1, -1), turn(EN_K2, 1);
    leds = awake_leds();
    bad += check("KNOB 1 down to A's floor (a rest), KNOB 2 up to B's ceiling (7); the step's LED lit",
                 gen_awake_a(a, 2) == 0u && gen_awake_b(a, 2) == 7u && (leds >> key_at(0, 2) & 1u));
    tap_key(key_at(0, 2));
    frame();
    turn(EN_K2, 1);
    turn(EN_K1, 1);
    bad += check("the same key again: let go; KNOB 2 is LEN A, KNOB 1 MODE again (AWAKE to POLY)",
                 !tessera_awake(song.sel)->edit && tessera_awake(song.sel)->len_a == (la < 16u ? la + 1u : 16u) &&
                 tessera.mode[song.sel] == TESS_ENG_POLY);
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_AWAKE);
    tap_key(key_at(0, 7));
    go_title("EVOLVE");
    frame();
    bad += check("a step picked, then another page: let go, the keys play again", !tessera_awake(song.sel)->edit &&
                 !awake_entry_on() && song.grid != 2u);
    return bad;
}

/* CONSTELLATION on GEN: KNOB 4 is SPEED, the track's straight DIVs from the slowest (4BAR) to the fastest (1/32),
 * clockwise faster, stopping at both ends; a triplet DIV (from PATTERN) turns to the straight one next to it; its help
 * its own; AUTO left to the mods */
static int test_constel_speed(void)
{
    static const uint8_t ORDER[8] = {9, 8, 7, 6, 0, 1, 2, 3};   /* (4BAR 2BAR 1/1 1/2 1/4 1/8 1/16 1/32) */
    int bad = 0, n = 1;
    uint32_t i, au;
    ui_power_on();
    go_title("GEN");
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_CONSTEL);
    frame();
    au = tessera_constel(song.sel)->autop;
    for (i = 0; i < 12u; i++) turn(EN_K1 + 3u, -1);
    n &= TSEL->p[P_SDIV] == 9 && tessera_cs_speed(song.sel) == 0u;
    for (i = 1; i < 8u; i++) {
        turn(EN_K1 + 3u, 1);
        n &= TSEL->p[P_SDIV] == ORDER[i] && tessera_cs_speed(song.sel) == i;
    }
    turn(EN_K1 + 3u, 1);
    n &= TSEL->p[P_SDIV] == 3;
    bad += check("CONSTELLATION KNOB 4: SPEED, DIV 4BAR .. 1/32 straight, slow to fast, stopping at both ends; AUTO untouched",
                 n && tessera_constel(song.sel)->autop == au);
    TSEL->p[P_SDIV] = 5;                                /* (16T, set on PATTERN) */
    turn(EN_K1 + 3u, 1);
    n = TSEL->p[P_SDIV] == 2;
    TSEL->p[P_SDIV] = 5;
    turn(EN_K1 + 3u, -1);
    bad += check("..from a triplet: 1/16 faster, 1/8 slower", n && TSEL->p[P_SDIV] == 1);
    help_find(3);
    bad += check("..its help: CONSTELLATION SPEED", help.pid == PID_NONE && help.name && str_eq(help.name, "CONSTELLATION SPEED"));
    TSEL->p[P_SDIV] = 2;
    return bad;
}

/* a generator's FORM, OCT+ held: KNOB 1 DEVELOP (2 % a click), its help, the octave stays; let go, KNOB 1 is FORM */
static int test_form_develop(void)
{
    int bad = 0;
    int32_t oct;
    ui_power_on();
    go_title("GEN");
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_TURING);
    go_title("FORM");
    frame();
    oct = song.octave;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    turn(EN_K1, 1);
    turn(EN_K1, 1);
    turn(EN_K1, 1);
    help_find(0);
    bad += check("FORM, OCT- held: KNOB 1 is DEVELOP (3 clicks: 6 %), its help; FORM itself unchanged",
                 tessera.fm_dev[song.sel] == 6u && help.pid == PID_TESS(TX_FM_DEVELOP) && pid_find(help.pid) &&
                 !tessera.evolve[song.sel].form);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    turn(EN_K1, 1);
    bad += check("..let go: the octave as it was, KNOB 1 is FORM again (AB), DEVELOP kept",
                 song.octave == oct && tessera.evolve[song.sel].form == 1u && tessera.fm_dev[song.sel] == 6u);
    ui_power_on();
    return bad;
}

/* QUAD on GEN, OCT- held (the key grammar, M3): KNOB 2 the column, 3 its MOVE, 4 its EVERY; the octave stays, no sheet
 * opens, its release no Back; let go, the generator's knobs again; the row's RANGE on the GEN sheet (OCT+) */
static int test_quad_cols(void)
{
    int bad = 0;
    uint32_t i;
    int32_t oct;
    ui_power_on();
    go_title("GEN");
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_QUAD);
    frame();
    oct = song.octave;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    turn(EN_K1 + 1u, 1);
    turn(EN_K1 + 1u, 1);                                /* COL 3 */
    turn(EN_K1 + 2u, 1);                                /* its MOVE: DOWN */
    turn(EN_K1 + 3u, 1);
    turn(EN_K1 + 3u, 1);                                /* its EVERY: /4 -> /8 */
    for (i = 0; i < 6u; i++) { frame(); fm1_ms += 200u; host_ticks += 200000u; }   /* (held 1.2 s) */
    help_find(2);
    bad += check("QUAD, OCT- held: KNOB 2 column 3, KNOB 3 its MOVE DOWN, KNOB 4 EVERY /8; its help",
                 tessera.qcol_sel == 2u && (tessera.qcol[2] & 3u) == GEN_QC_DOWN && tessera_quad_every(2) == 8u &&
                 help.pid == PID_TESS(TX_QD_MOVE3) && pid_find(help.pid));
    bad += check("..the octave as it was, no sheet open", song.octave == oct && pop.on != POP_SHEET);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    bad += check("..its release no Back: still GEN", !ui.home && str_eq(cur_page()->title, "GEN"));
    turn(EN_K1 + 2u, -1);
    bad += check("OCT- let go: KNOB 3 is PROB again, the octave still as it was",
                 tessera_quad(song.sel)->prob == 98u && song.octave == oct && tessera_quad_every(2) == 8u);
    turn(EN_K1 + 2u, 1);
    press(B_OCTUP);
    bad += check("OCT+ tapped on QUAD's GEN: nothing to enter, no sheet", !pop.on && song.octave == oct);
    hold(B_OCTUP);
    bad += check("OCT+ held on QUAD's GEN: the generator's sheet, its row RANGE first (8 tracks: then Note range), the "
                 "octave kept", pop.on == POP_SHEET && str_eq(pop.title, "Generator") && str_eq(pop.rows[0].label, "Range") &&
                 (TESS_GEN_FIT ? pop.n == 2u && str_eq(pop.rows[1].label, "Note range") : pop.n == 1u) &&
                 song.octave == oct);
    turn(EN_K2, 1);
    bad += check("..KNOB 2 there: RANGE 1 OCT", tessera_quad(song.sel)->range == GEN_QR_ONE);
    pop_close();
    frame();
    tessera.qcol[2] = 3u << 2;
    tessera_param_set(song.sel, TX_QD_RANGE, 0);
    return bad;
}

/* PATTERN's DIV and ARP's RATE turn slowest to fastest, each triplet between its straight neighbours; the stored
 * values (upstream's order) and the list's rows follow the same order */
static int test_div_order(void)
{
    static const uint8_t ORDER[10] = {9, 8, 7, 6, 0, 4, 1, 5, 2, 3};   /* (4BAR 2BAR 1/1 1/2 1/4 8T 1/8 16T 1/16 1/32) */
    int bad = 0, n = 1;
    uint32_t i;
    ui_power_on();
    go_title("PATTERN");
    TSEL->p[P_SDIV] = 2;
    for (i = 0; i < 12u; i++) turn(EN_K1 + 1u, -1);
    n &= TSEL->p[P_SDIV] == 9;
    for (i = 1; i < 10u; i++) {
        turn(EN_K1 + 1u, 1);
        n &= TSEL->p[P_SDIV] == ORDER[i];
    }
    turn(EN_K1 + 1u, 1);
    n &= TSEL->p[P_SDIV] == 3;
    bad += check("PATTERN DIV: 4BAR 2BAR 1/1 1/2 1/4 8T 1/8 16T 1/16 1/32, a click each, stopping at both ends", n);
    bad += check("..its arc by that order (1/32 full, 4BAR empty)", RATIO(&TP[P_SDIV], 3) == 1000 && RATIO(&TP[P_SDIV], 9) == 0 &&
                 RATIO(&TP[P_SDIV], 0) == 4 * 1000 / 9);
    bad += check("..the list's rows in that order", enum_rows(&TP[P_SDIV]) == 10 && enum_value(&TP[P_SDIV], 0) == 9 &&
                 enum_value(&TP[P_SDIV], 5) == 4 && enum_rank(&TP[P_SDIV], 5) == 7);
    go_title("ARP");
    TSEL->p[P_ARATE] = 1;                               /* 1/8 */
    turn(EN_K1 + 1u, -1);
    n = TSEL->p[P_ARATE] == 4;
    turn(EN_K1 + 1u, 1);
    turn(EN_K1 + 1u, 1);
    bad += check("ARP RATE the same: 1/8 slower is 8T, faster 16T", n && TSEL->p[P_ARATE] == 5);
    TSEL->p[P_SDIV] = 2;
    TSEL->p[P_ARATE] = 2;
    return bad;
}

/* CONSTELLATION on GEN, OCT- held: KNOB 2 LOCK, 3 LEN, 4 FILL; the octave stays, no sheet opens; let go, the
 * generator's knobs again; SIZE on the GEN sheet */
static int test_constel_layer(void)
{
    int bad = 0;
    uint32_t i, tr;
    int32_t oct;
    ui_power_on();
    go_title("GEN");
    tr = song.sel;
    tessera_param_set(tr, TX_MODE, TESS_ENG_CONSTEL);
    tessera_param_set(tr, TX_EV_LOCK, 0);
    tessera_param_set(tr, TX_CS_SIZE, 2);
    frame();
    oct = song.octave;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    for (i = 0; i < 5u; i++) turn(EN_K1 + 1u, 1);       /* LOCK 10 */
    for (i = 0; i < 8u; i++) turn(EN_K1 + 2u, -1);      /* LEN 8 */
    turn(EN_K1 + 3u, 1);                                /* FILL ARP */
    for (i = 0; i < 6u; i++) { frame(); fm1_ms += 200u; host_ticks += 200000u; }   /* (held 1.2 s) */
    help_find(3);
    bad += check("CONSTELLATION, OCT- held: KNOB 2 LOCK 10, KNOB 3 LEN 8, KNOB 4 FILL ARP, SIZE kept; its help",
                 tessera.evolve[tr].lock == 10u && tessera_constel(tr)->len == 8u &&
                 tessera_constel(tr)->fill == GEN_CS_FILL_ARP && tessera_constel(tr)->size == 2u &&
                 help.pid == PID_TESS(TX_CS_FILL) && pid_find(help.pid));
    bad += check("..the octave as it was, no sheet open", song.octave == oct && pop.on != POP_SHEET);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    turn(EN_K1 + 2u, 1);
    bad += check("OCT- let go: KNOB 3 is DENS again, FILL kept", tessera_constel(tr)->dens == 52u &&
                 tessera_constel(tr)->fill == GEN_CS_FILL_ARP && song.octave == oct && !ui.home);
    hold(B_OCTUP);
    turn(EN_K2, 1);
    bad += check("..the GEN sheet: Size, KNOB 2 SIZE 3", pop.on == POP_SHEET && str_eq(pop.rows[0].label, "Size") &&
                 tessera_constel(tr)->size == 3u);
    pop_close();
    frame();
    tessera_param_set(tr, TX_CS_DENS, 50);
    tessera_param_set(tr, TX_CS_LEN, 16);
    tessera_param_set(tr, TX_CS_FILL, 0);
    tessera_param_set(tr, TX_CS_SIZE, 2);
    tessera_param_set(tr, TX_EV_LOCK, 0);
    return bad;
}

/* CHORD USER on GEN with OCT- held: the keys play its chords in, silent (a key's note rounded down to the scale, the
 * first key of a hold a new progression, up to eight), KNOB 4 OCT; no octave, no sheet; its LEN on the GEN sheet */
/* STEP EVOLVE: a STEP track's EVOLVE page: LOCK, EVERY, AMOUNT, CLEAR; the steps as written while it plays, REC held
 * keeps the changes (EDIT held undoes it) */
static int test_step_evolve(void)
{
    static const uint8_t MEL[8] = {60, 62, 64, 0, 67, 65, 0, 72};
    int bad = 0, ok;
    uint32_t i, tr, n;
    step_t as[NSTEP];
    ui_power_on();
    tessera_reset();
    recording_reset();
    track_defaults_steps(TSEL);
    tr = song.sel;
    for (i = 0; i < 8u; i++) {
        TSEL->step[i].n = MEL[i] ? 1u : 0u;
        TSEL->step[i].note[0] = MEL[i];
        TSEL->step[i].time = MEL[i] ? ST_NOTE : ST_REST;
        TSEL->step[i].vel = 100;
    }
    TSEL->p[P_SLEN] = 8;
    TSEL->p[P_SCALE] = 1;
    memcpy(as, TSEL->step, sizeof as);
    go_title("EVOLVE");
    bad += check("STEP EVOLVE: a STEP track has its EVOLVE page", page_visible(ui.page) && cur_page()->graph == GR_EVOLVE &&
                 tessera_step_on(tr));
    turn(EN_K1 + 2u, 40);
    turn(EN_K1 + 0u, 5);
    help_find(2);
    ok = help.pid == PID_TESS(TX_SV_AMOUNT);
    help_find(3);
    bad += check("..KNOB 1 LOCK, 3 AMOUNT (from OFF), their help; 4 CLEAR's", tessera_param_get(tr, TX_SV_AMOUNT) == 80 &&
                 tessera_param_get(tr, TX_SV_LOCK) == 60 && tessera_param_get(tr, TX_SV_EVERY) == 1 && ok &&
                 help.name && str_eq(help.name, "STEP EVOLVE CLEAR"));
    transport_req = 1;
    events_block(1);
    while (cap_step[0] != 40u) events_block(1);         /* two bars and a half */
    n = tessera_step_varied(tr);
    bad += check("..played: steps changed as they play, the steps as written", n > 0u && !memcmp(as, TSEL->step, sizeof as));
    hold(B_REC);
    bad += check("..REC held keeps them: they become the steps, KEPT n STEPS", ui.msg_t && !strncmp(ui.msg, "KEPT ", 5) &&
                 !tessera_step_varied(tr) && memcmp(as, TSEL->step, sizeof as));
    hold(B_EDIT);
    bad += check("..EDIT held: the steps as written again", !memcmp(as, TSEL->step, sizeof as));
    while (cap_step[0] != 80u) events_block(1);
    turn(EN_K1 + 3u, 1);
    bad += check("..KNOB 4 CLEAR: none changed", !tessera_step_varied(tr) && !memcmp(as, TSEL->step, sizeof as));
    turn(EN_K1 + 2u, -40);
    while (cap_step[0] != 120u) events_block(1);
    bad += check("..AMOUNT back to OFF: the steps as written, nothing changed (its off position)",
                 tessera_param_get(tr, TX_SV_AMOUNT) == 0 && !tessera_step_varied(tr) && !memcmp(as, TSEL->step, sizeof as));
    stop_transport();
    track_defaults_steps(TSEL);
    return bad;
}
static int test_chord_user(void)
{
    int bad = 0;
    uint32_t i, tr;
    int32_t oct;
    const gen_chord_t *g;
    static const uint8_t K1[5] = {7, 16, 12, 14, 13};   /* C, A, F, G, F# (C major: I vi IV V, F# rounded down: IV) */
    ui_power_on();
    go_title("GEN");
    tr = song.sel;
    trk[tr].p[P_ROOT] = 0;
    trk[tr].p[P_SCALE] = 1;                             /* (C major) */
    tessera_param_set(tr, TX_MODE, TESS_ENG_CHORD);
    tessera_param_set(tr, TX_CH_PROG, GEN_CH_USER);
    g = tessera_chord(tr);
    frame();
    oct = song.octave;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    bad += check("CHORD USER, OCT- held: the keys are its chords, silent (keys mode 2)", ch_user_entry_on() && song.grid == 2u);
    for (i = 0; i < 5u; i++) {
        fm1_in.notes |= 1u << K1[i]; host_notes |= 1u << K1[i]; frame();
        fm1_in.notes &= ~(1u << K1[i]); frame();
    }
    bad += check("..C A F G F#: I vi IV V IV, five chords", g->ulen == 5u && g->user[0] == 0u && g->user[1] == 5u &&
                 g->user[2] == 3u && g->user[3] == 4u && g->user[4] == 3u && tessera_param_get(tr, TX_CH_ULEN) == 5);
    turn(EN_K1 + 3u, 1);
    help_find(3);
    bad += check("..KNOB 4 OCT +1; its help", g->oct == 1 && help.pid == PID_TESS(TX_CH_OCT) && pid_find(help.pid));
    bad += check("..the octave as it was, no sheet open", song.octave == oct && pop.on != POP_SHEET);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    bad += check("OCT- let go: the keys play again, no Back", !ch_user_entry_on() && song.grid != 2u && !ui.home);
    hold(B_OCTUP);
    turn(EN_K1, 1);
    turn(EN_K1, 1);                                     /* (a row a detent) */
    turn(EN_K2, -1);
    bad += check("..the GEN sheet: Chord, Voicing, Length, Move when, Move by; KNOB 2 on Length: LEN 4", pop.on == POP_SHEET && pop.n == 5u &&
                 str_eq(pop.rows[2].label, "Length") && g->ulen == 4u);
    pop_close();
    frame();
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    fm1_in.notes |= 1u << 9; host_notes |= 1u << 9; frame();   /* D */
    fm1_in.notes = 0; frame();
    bad += check("..held again, the first key a new progression: D alone, ii", g->ulen == 1u && g->user[0] == 1u);
    for (i = 0; i < 9u; i++) {
        fm1_in.notes |= 1u << 7; host_notes |= 1u << 7; frame();
        fm1_in.notes = 0; frame();
    }
    bad += check("..eight at most", g->ulen == GEN_CH_USER_N && g->user[7] == 0u);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    bad += check("..OCT-'s release: no octave, no Back", song.octave == oct && !ui.home && str_eq(cur_page()->title, "GEN"));
    tessera_param_set(tr, TX_CH_OCT, 0);
    tessera_param_set(tr, TX_CH_PROG, GEN_CH_POP);
    return bad;
}

/* TURING / EUCLID on GEN with OCT- held: KNOB 2 SOURCE, KNOB 3 KEEP (STEP as seed), their help; no octave, no sheet;
 * let go, KNOB 2 is LEN again */
static int test_seed_layer(void)
{
    int bad = 0;
    uint32_t i, tr;
    int32_t oct, len;
    ui_power_on();
    go_title("GEN");
    tr = song.sel;
    tessera_param_set(tr, TX_MODE, TESS_ENG_TURING);
    frame();
    oct = song.octave;
    len = tessera_param_get(tr, TX_TUR_LEN);
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    for (i = 0; i < 3u; i++) turn(EN_K1 + 1u, 1);      /* SOURCE T3 */
    for (i = 0; i < 2u; i++) turn(EN_K1 + 2u, 1);      /* KEEP PITCH */
    for (i = 0; i < 6u; i++) { frame(); fm1_ms += 200u; host_ticks += 200000u; }   /* (held 1.2 s) */
    help_find(2);
    bad += check("TURING, OCT- held: KNOB 2 SOURCE T3, KNOB 3 KEEP PITCH; its help; LEN as it was",
                 tessera_param_get(tr, TX_SD_SOURCE) == 3 && tessera_param_get(tr, TX_SD_KEEP) == TESS_SD_PITCH &&
                 help.pid == PID_TESS(TX_SD_KEEP) && pid_find(help.pid) && tessera_param_get(tr, TX_TUR_LEN) == len);
    bad += check("..the octave as it was, no sheet open", song.octave == oct && pop.on != POP_SHEET);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    turn(EN_K1 + 1u, -1);
    bad += check("OCT- let go: KNOB 2 is LEN again, SOURCE kept", tessera_param_get(tr, TX_TUR_LEN) == len - 1 &&
                 tessera_param_get(tr, TX_SD_SOURCE) == 3 && song.octave == oct);
    tessera_param_set(tr, TX_SD_SOURCE, 0);
    tessera_param_set(tr, TX_SD_KEEP, TESS_SD_FREE);
    tessera_param_set(tr, TX_TUR_LEN, len);
    tessera_param_set(tr, TX_MODE, TESS_ENG_OFF);
    return bad;
}

/* EVOLVE's ROLL says what it did (issue #528): stopped, NEW LINE and the seed at once; playing, NEW LINE AT BAR while
 * the seed waits, and nothing when turned back to the seed playing; ROLL ALL (OCT- held, KNOB 1) the same */
static int test_roll_said(void)
{
    int bad = 0;
    uint32_t tr;
    int32_t s0;
    ui_power_on();
    go_title("GEN");
    tr = song.sel;
    tessera_param_set(tr, TX_MODE, TESS_ENG_TURING);
    frame();
    go_title("EVOLVE");
    s0 = tessera_param_get(tr, TX_EV_SEED);
    ui.msg_t = 0;
    turn(EN_K4, 1);
    bad += check("ROLL stopped: a new seed at once, NEW LINE said", tessera.seed[tr] == (uint32_t)s0 + 1u &&
                 !tessera.roll[tr] && msg_is("NEW LINE"));
    song.playing = 1;
    ui.msg_t = 0;
    turn(EN_K4, 1);
    bad += check("..playing: the seed waits for the bar, NEW LINE AT BAR said", tessera.roll[tr] == (uint32_t)s0 + 2u &&
                 msg_is("NEW LINE AT BAR"));
    ui.msg_t = 0;
    turn(EN_K4, -1);
    bad += check("..turned back to the seed playing: nothing waits, nothing said", !tessera.roll[tr] && !ui.msg_t);
    song.playing = 0;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    frame();
    ui.msg_t = 0;
    turn(EN_K1, 1);
    bad += check("ROLL ALL stopped: NEW LINE said", tessera.seed[tr] != (uint32_t)s0 + 1u && msg_is("NEW LINE"));
    turn(EN_K1, -1);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    stop_transport();
    tessera_param_set(tr, TX_MODE, TESS_ENG_OFF);
    return bad;
}

/* Page randomize (#529): GEN and TWEAK with OCT- held, KNOB 1 right draws the page's knobs inside their ranges (every
 * MODE; never MODE, the seed, QUAD LINK, CONSTELLATION AUTO, FOLLOW), left puts them back once; a STEP track: NO
 * GENERATOR and nothing changed; the octave stays */
static int pr_in_range(uint32_t tr, const uint8_t *tx)
{
    for (uint32_t k = 0; k < 3u; k++) {
        const param_desc_t *d;
        int32_t v;
        if (tx[k] == 0xFFu) continue;
        d = pid_desc(PID_TESS(tx[k]), tr);
        v = tessera_param_get(tr, tx[k]);
        if (!d || v < d->min || v > d->max) return 0;
    }
    return tessera.mode[tr] != TESS_ENG_EUCLID ||
           (tessera.euclid[tr].pulses <= tessera.euclid[tr].steps && tessera.euclid[tr].rot < tessera.euclid[tr].steps);
}
static void pr_hold(int on)
{
    if (on) fm1_in.buttons |= 1u << panel.btn[B_OCTDN], host_pressed |= 1u << panel.btn[B_OCTDN];
    else fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
}
/* OCT+ held on GEN: the pattern's sheet only with STEP or ARP (GEN is their pattern page); a generator's
 * pattern is on PATTERN, so GEN opens nothing (Theo 2026-11-10: it opened STEP's sheet) */
static int oct_hold_sheet(void)
{
    uint32_t i;
    pop.on = 0;
    btn_down(B_OCTUP);
    for (i = 0; i < 6u; i++) { frame(); fm1_ms += 200u; host_ticks += 200000u; }   /* (held 1.2 s) */
    btn_up(B_OCTUP);
    frame();
    i = pop.on == POP_SHEET && str_eq(pop.title, "Pattern");
    pop.on = 0;
    ui.force = 1;
    frame();
    return (int)i;
}
static int test_gen_oct_hold(void)
{
    static const uint8_t GENS[] = {TESS_ENG_TURING, TESS_ENG_EUCLID, TESS_ENG_MARKOV, TESS_ENG_MORPH, TESS_ENG_BOUNCE,
                                   TESS_ENG_AWAKE, TESS_ENG_POLY, TESS_ENG_SERIES};
    int bad = 0, none = 1;
    uint32_t tr, i, oct;
    ui_power_on();
    go_title("GEN");
    tr = song.sel;
    tessera_param_set(tr, TX_MODE, TESS_ENG_OFF);
    frame();
    bad += check("GEN, STEP: OCT+ held opens the pattern's sheet", oct_hold_sheet());
    for (i = 0; i < NELEM(GENS); i++) {
        tessera_param_set(tr, TX_MODE, GENS[i]);
        frame();
        none &= !oct_hold_sheet() && str_eq(cur_page()->title, "GEN");
    }
    bad += check("GEN, a generator (TURING .. SERIES): OCT+ held opens no pattern sheet", none);
    oct = (uint32_t)(song.octave + 3);
    press(B_OCTUP);
    bad += check("..OCT+ tapped there: no sheet either, the octave as it was",
                 pop.on != POP_SHEET && (uint32_t)(song.octave + 3) == oct && str_eq(cur_page()->title, "GEN"));
    go_title("PATTERN");
    bad += check("PATTERN, a generator: OCT+ held still opens the pattern's sheet (SWING, Clear motion)",
                 str_eq(cur_page()->title, "PATTERN") && oct_hold_sheet());
    go_title("GEN");
    tessera_param_set(tr, TX_MODE, TESS_ENG_ANSWER);
    frame();
    btn_down(B_OCTUP);
    for (i = 0; i < 6u; i++) { frame(); fm1_ms += 200u; host_ticks += 200000u; }
    btn_up(B_OCTUP);
    frame();
    bad += check("GEN, ANSWER: OCT+ held opens the generator's sheet (Space)", pop.on == POP_SHEET &&
                 str_eq(pop.title, "Generator") && str_eq(pop.rows[0].label, "Space"));
    pop_close();
    frame();
    tessera_param_set(tr, TX_MODE, TESS_ENG_OFF);
    frame();
    return bad;
}
/* the key grammar's M0 (tessera-notes audit-2026-11): a held OCT is never a tap on any page; a knob turned while an OCT is
 * held eats its release; the OCT- LED lit where the page has an OCT- layer */
static int test_oct_grammar_m0(void)
{
    int bad = 0;
    uint32_t tr, i;
    ui_power_on_general();                        /* (track 1 on a general engine: ENV is its ADSR) */
    go_title("GEN");
    tr = song.sel;
    tessera_param_set(tr, TX_MODE, TESS_ENG_TURING);
    frame();
    bad += check("M0: GEN with a generator: the OCT- LED lit (RANDOM's layer)", (oct_leds() & 1u) != 0u);
    go_title("EVOLVE");
    frame();
    bad += check("M0: EVOLVE: the OCT- LED lit (ROLL ALL)", (oct_leds() & 1u) != 0u);
    go_title("FORM");
    frame();
    bad += check("M2: FORM on a generator track: the OCT- LED lit (DEVELOP's layer)", (oct_leds() & 1u) != 0u);
    go_title("ENV");
    frame();
    bad += check("M0: ENV: no OCT- layer, the OCT- LED dark", (oct_leds() & 1u) == 0u);
    go_title("FORM");
    frame();
    hold(B_OCTDN);
    bad += check("M0: FORM, OCT- held and let go: still FORM (once Back, #519 covered only 7 pages)",
                 !ui.home && str_eq(cur_page()->title, "FORM"));
    go_title("ENV");
    frame();
    hold(B_OCTDN);
    bad += check("M0: ENV, OCT- held and let go: still ENV", !ui.home && str_eq(cur_page()->title, "ENV") && !pop.on);
    btn_down(B_OCTUP);
    frame();
    turn(EN_K1, 1);
    btn_up(B_OCTUP);
    frame();
    bad += check("M0: ENV, OCT+ down, a knob turned, let go before the hold: no Enter (no sheet)",
                 !pop.on && str_eq(cur_page()->title, "ENV"));
    press(B_OCTUP);
    bad += check("oct-taps: ENV, OCT+ tapped: nothing to enter, no sheet; the OCT+ LED dark (only held opens it)",
                 !pop.on && !(oct_leds() & 2u));
    hold(B_OCTUP);
    bad += check("oct-taps: ENV, OCT+ held: the sound's sheet", pop.on == POP_SHEET);
    press(B_OCTDN);
    press(B_OCTDN);
    bad += check("oct-taps: OCT- tapped: the sheet closed, then nothing (still ENV; HOME goes to Stage)",
                 !pop.on && !ui.home && str_eq(cur_page()->title, "ENV"));
    go_title("TWEAK");
    tessera_param_set(song.sel, TX_MODE, TESS_ENG_TURING);
    frame();
    fm1_ms += 320u;
    btn_down(B_OCTDN);
    for (i = 0; i < 25u; i++)                           /* 0.4 s: the layer on screen, no knob turned */
        frame();
    btn_up(B_OCTDN);
    frame();
    bad += check("oct-taps: TWEAK, OCT- held 0.4 s (its layer shown) and let go: still TWEAK, never Back (beta5 went to Stage)",
                 !ui.home && str_eq(cur_page()->title, "TWEAK"));
    go_title("FORM");
    frame();
    ui.msg_t = 0;
    hold(B_OCTUP);
    bad += check("M1: FORM, OCT+ held: NO SHEET, still FORM, nothing opened", msg_is("NO SHEET") && !pop.on &&
                 !ui.home && str_eq(cur_page()->title, "FORM"));
    cord_clear();
    cord_set(0, &(cord_t){.src = CS_LFO, .dst = CD_CUTOFF, .amount = 40});
    go_page(GR_CORDS);
    cord_ui_sel = 0;                                    /* (mod 1 picked) */
    frame();
    ui.msg_t = 0;
    hold(B_OCTUP);
    bad += check("M1: MODS, OCT+ held: MODS' sheet (the MIX buses), the mod's BI / UNI unchanged",
                 pop.on == POP_SHEET && str_eq(pop.title, "Mods") && !msg_is("NO SHEET") && !cord_get(0)->uni);
    press(B_OCTDN);
    press(B_OCTUP);
    bad += check("M1: MODS, OCT+ tapped: still the mod's BI / UNI", cord_get(0)->uni != 0u);
    {   /* beta7: CUTOFF and SHAPE named by what they move on the track's engine; nothing there: "" (drawn dim) */
        uint8_t was = trk[0].engine;
        cord_t q = {.src = CS_LFO, .dst = CD_CUTOFF, .dst_trk = 0, .amount = 40};
        const char *a, *b, *w;
        trk[0].engine = 12;                             /* FM6 */
        a = cu_eng_dst(&q), q.dst = CD_SHAPE, b = cu_eng_dst(&q);
        bad += check("MODS: on FM6, CUTOFF is MLVL and SHAPE is FB", a && str_eq(a, "MLVL") && b && str_eq(b, "FB"));
        trk[0].engine = 9;                              /* PHYS: SHAPE moves nothing */
        w = cu_eng_dst(&q), q.dst = CD_GAIN, a = cu_eng_dst(&q);
        bad += check("MODS: on PHYS, SHAPE moves nothing; GAIN keeps its own name", w && !*w && !a);
        trk[0].engine = was;
    }
    settings_mute_q = 0;
    go_page(GR_TRK);                                    /* MIXER: its sheet, MUTES (MENU's setting, not a copy) */
    frame();
    ui.msg_t = 0;
    hold(B_OCTUP);
    bad += check("MIXER, OCT+ held: its sheet, Mutes NOW", pop.on == POP_SHEET && str_eq(pop.title, "Mixer") &&
                 pop.n == 1u && !msg_is("NO SHEET"));
    turn(EN_K1 + 1u, 1);
    bad += check("..KNOB 2 right: BAR, MENU > MUTES' own setting", settings_mute_q == 1u);
    turn(EN_K1 + 1u, 5);
    bad += check("..further: PHRASE, and there it stops", settings_mute_q == 2u);
    press(B_OCTDN);
    settings_mute_q = 0;
    cord_clear();
    for (i = 0; i < NPAGES && PAGES[i].graph != GR_PERF; i++)   /* PERF: its sheet, MOD DEPTH (G9); the page set */
        ;                                               /* by hand (the detailed look this test builds hides PERF) */
    ui.home = 0;
    ui.page = (uint8_t)i;
    page_sheet_open();
    bad += check("G9: PERF's sheet (OCT+ held): Mod depth at 100 %", pop.on == POP_SHEET && str_eq(pop.title, "Perf") &&
                 pop.n == 1u && !msg_is("NO SHEET"));
    turn(EN_K1 + 1u, -30);
    bad += check("G9: KNOB 2 turns it down a percent a detent (70 %)", cord_mdepth_get() == 70u);
    press(B_OCTDN);
    stop_transport();
    project_save(1);
    cord_mdepth_set(100);
    project_load(1);
    bad += check("G9: MOD DEPTH saved with the project (part 45)", cord_mdepth_get() == 70u);
    cord_clear();
    project_save(1);
    project_load(1);
    bad += check("G9: ..none saved: 100 % after a load", cord_mdepth_get() == 100u);
    return bad;
}
static int test_page_random(void)
{
    int bad = 0, range = 1, kept = 1;
    uint32_t tr, m, i, k, seed;
    int32_t oct, was[3], v0 = 0, v1 = 0, v2 = 0, follow;
    ui_power_on();
    go_title("GEN");
    tr = song.sel;
    tessera_param_set(tr, TX_MODE, TESS_ENG_TURING);
    tessera_param_set(tr, TX_TUR_LEN, 8);
    tessera_param_set(tr, TX_TUR_PROB, 50);
    tessera_param_set(tr, TX_TUR_SPAN, 2);
    frame();
    oct = song.octave;
    seed = tessera.seed[tr];
    pr_hold(1);
    ui.msg_t = 0;
    turn(EN_K1, 1);
    bad += check("GEN, OCT- + KNOB 1 right: RANDOMIZED, Turing's LENGTH PROB SPAN in range, MODE and seed kept",
                 msg_is("RANDOMIZED") && tessera.mode[tr] == TESS_ENG_TURING && tessera.seed[tr] == seed &&
                 pr_in_range(tr, GEN_KNOB_TX[TESS_ENG_TURING]) &&
                 (tessera_param_get(tr, TX_TUR_LEN) != 8 || tessera_param_get(tr, TX_TUR_PROB) != 50 ||
                  tessera_param_get(tr, TX_TUR_SPAN) != 2));
    turn(EN_K1, 1);
    ui.msg_t = 0;
    turn(EN_K1, -1);
    bad += check("..left: PUT BACK, the values before the last draw", msg_is("PUT BACK") && pr_in_range(tr, GEN_KNOB_TX[1]));
    tessera_param_set(tr, TX_TUR_LEN, 8);               /* (one level: from known values) */
    tessera_param_set(tr, TX_TUR_PROB, 50);
    tessera_param_set(tr, TX_TUR_SPAN, 2);
    turn(EN_K1, 1);
    turn(EN_K1, -1);
    bad += check("..a draw and back: LENGTH 8, PROB 50, SPAN 2 again", tessera_param_get(tr, TX_TUR_LEN) == 8 &&
                 tessera_param_get(tr, TX_TUR_PROB) == 50 && tessera_param_get(tr, TX_TUR_SPAN) == 2);
    ui.msg_t = 0;
    turn(EN_K1, -1);
    bad += check("..left again: NOTHING TO UNDO", msg_is("NOTHING TO UNDO"));
    for (m = 1; m < TESS_ENG_COUNT; m++) {              /* every MODE, many draws: in range, the excluded ones kept */
        pr_hold(0);
        tessera_param_set(tr, TX_MODE, m);
        frame();
        pr_hold(1);
        seed = tessera.seed[tr];
        for (k = 0; k < 3u; k++) was[k] = GEN_KNOB_TX[m][k] == 0xFFu ? 0 : tessera_param_get(tr, GEN_KNOB_TX[m][k]);
        for (i = 0; i < 24u; i++) {
            turn(EN_K1, 1);
            if (!pr_in_range(tr, GEN_KNOB_TX[m])) range = 0;
            if (tessera.mode[tr] != m || tessera.seed[tr] != seed) kept = 0;
            for (k = 0; k < 3u; k++)
                if ((GEN_KNOB_TX[m][k] == TX_QD_LINK || GEN_KNOB_TX[m][k] == TX_CS_AUTO) &&
                    tessera_param_get(tr, GEN_KNOB_TX[m][k]) != was[k]) kept = 0;
        }
    }
    bad += check("..every MODE, 24 draws: each value in its range (Euclid's inside STEPS)", range);
    bad += check("..MODE, seed, QUAD LINK and CONSTELLATION AUTO never drawn", kept);
    pr_hold(0);
    bad += check("..OCT- let go after the turns: the octave as it was", song.octave == oct);
    go_title("TWEAK");
    tessera_param_set(tr, TX_MODE, TESS_ENG_MARKOV);
    tessera_param_set(tr, TX_TW_FOLLOW, 2);
    follow = tessera_param_get(tr, TX_TW_FOLLOW);
    pr_hold(1);
    {
        static const uint8_t TW[3] = {TX_TW_SHIFT, TX_TW_DROP, TX_TW_HUMAN};
        ui.msg_t = 0;
        turn(EN_K1, 1);
        bad += check("TWEAK, OCT- + KNOB 1: RANDOMIZED, SHIFT DROP HUMAN in range, FOLLOW kept",
                     msg_is("RANDOMIZED") && pr_in_range(tr, TW) && tessera_param_get(tr, TX_TW_FOLLOW) == follow);
    }
    pr_hold(0);
    tessera_param_set(tr, TX_TW_FOLLOW, 0);
    tessera_param_set(tr, TX_MODE, TESS_ENG_OFF);       /* a STEP track */
    tessera_param_set(tr, TX_TW_SHIFT, 3);
    tessera_param_set(tr, TX_TW_DROP, 10);
    tessera_param_set(tr, TX_TW_HUMAN, 20);
    frame();
    pr_hold(1);
    ui.msg_t = 0;
    turn(EN_K1, 1);
    v0 = tessera_param_get(tr, TX_TW_SHIFT), v1 = tessera_param_get(tr, TX_TW_DROP), v2 = tessera_param_get(tr, TX_TW_HUMAN);
    bad += check("..a STEP track: NO GENERATOR, nothing changed", msg_is("NO GENERATOR") && v0 == 3 && v1 == 10 && v2 == 20 &&
                 tessera.mode[tr] == TESS_ENG_OFF);
    pr_hold(0);
    tessera_param_set(tr, TX_TW_SHIFT, 0);
    tessera_param_set(tr, TX_TW_DROP, 0);
    tessera_param_set(tr, TX_TW_HUMAN, 0);
    return bad;
}

/* GRIDS on GEN with OCT- held: KNOB 2..4 KICK, SNR, HAT (2 % a click), their help; no octave, no sheet; a black key
 * picks the fourth part's sound; let go, the knobs are MODE, X, Y, DENS again; the fourth part's level on the GEN sheet */
static int test_grids_layer(void)
{
    int bad = 0;
    uint32_t i, tr;
    int32_t oct;
    ui_power_on();
    go_title("GEN");
    tr = song.sel;
    tessera_param_set(tr, TX_MODE, TESS_ENG_GRIDS);
    frame();
    oct = song.octave;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    for (i = 0; i < 10u; i++) turn(EN_K1 + 1u, -1);    /* KICK 80 */
    turn(EN_K1 + 2u, -1);                               /* SNR 98 */
    turn(EN_K1 + 3u, 1);                                /* HAT 100 (its top) */
    for (i = 0; i < 6u; i++) { frame(); fm1_ms += 200u; host_ticks += 200000u; }   /* (held 1.2 s) */
    help_find(3);
    bad += check("ATLAS, OCT- held: KNOB 2 KICK 80, KNOB 3 SNR 98, KNOB 4 HAT 100; its help",
                 tessera_param_get(tr, TX_GRD_KICK) == 80 && tessera_param_get(tr, TX_GRD_SNR) == 98 &&
                 tessera_param_get(tr, TX_GRD_HAT) == 100 && help.pid == PID_TESS(TX_GRD_HAT) && pid_find(help.pid));
    bad += check("..the octave as it was, no sheet open", song.octave == oct && pop.on != POP_SHEET);
    {   /* black keys 1 3 5 8 10 13 15 17: the drum grid's lanes BD SD CP CH OH TM RS CB */
        static const uint8_t K[4] = {5, 1, 17, 0};
        static const int8_t P4[4] = {1, 1, 4, 4};       /* (CP CLAP; BD, a white key refused) */
        bad += check("..the keys silent (keys mode 2), the fourth part TOM", song.grid == 2u &&
                     !strcmp(tessera_grids_part4_name(tr), "TOM"));
        for (i = 0; i < 4u; i++) {
            fm1_in.notes |= 1u << K[i]; host_notes |= 1u << K[i]; frame();
            fm1_in.notes = 0; frame();
            if (tessera_param_get(tr, TX_GRD_PART4) != P4[i] ||
                strcmp(ui.msg, i == 1u || i == 3u ? "PART4: BLACK" : i ? "PART4: BELL" : "PART4: CLAP"))
                break;
        }
        bad += check("..a black key picks the fourth part's sound (CP CLAP, CB BELL); BD, a white key refused", i == 4u);
    }
    bad += check("..the octave still as it was", song.octave == oct);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    turn(EN_K1 + 3u, 1);
    bad += check("OCT- let go: KNOB 4 is DENS again, the shares kept, no Back", tessera_grids(tr)->dens == 52u &&
                 tessera_param_get(tr, TX_GRD_KICK) == 80 && song.octave == oct && !ui.home);
    hold(B_OCTUP);
    for (i = 0; i < 5u; i++) turn(EN_K2, 2);
    bad += check("..the GEN sheet: Fourth part, KNOB 2 its level 10", pop.on == POP_SHEET &&
                 str_eq(pop.rows[0].label, "Fourth part") && tessera_grids(tr)->toms == 10u);
    pop_close();
    frame();
    tessera_param_set(tr, TX_GRD_DENS, 50);
    for (i = 0; i < 3u; i++) tessera_param_set(tr, TX_GRD_KICK + i, 100);
    tessera_param_set(tr, TX_GRD_TOMS, 0);
    tessera_param_set(tr, TX_GRD_PART4, 0);
    return bad;
}

/* CORDS (ui_cords.c): KNOB 2 the cord, 1 its source, 3 its destination, 4 the move (a fixed cord's: its OFFSET) */
/* MODS: the bar's fill in the left half of row k's bar, below its middle (ui_cords.c cu_bar, the picked row's
 * T_THEME; Mono's mo_cu_bar, T_TEXT); the live mark (T_TEXT) only on Mono */
static uint32_t cords_left(uint32_t k)
{
    uint32_t n = 0, x, y, y0 = CU_Y + k * CU_H + 27u;
    for (y = y0 + 2u; y < y0 + 6u; y++)
        for (x = CU_BAR_X + 2u; x < CU_BAR_X + 102u; x++)
            n += host_screen[y * 240u + x] == swap16(MELODEE_LOOK ? T_TEXT : T_THEME);
    return n;
}
#define UT_MOVES (CORE_TRACKS > 4 ? 1u : 0u)          /* (an 8-track build's MOVES, GLO's page after ENTRIES) */
/* the page order: DRUM HIT beside NOTES (a DRUM track's grid), PERF GLO's first page after MIXER; the menu's MIDI
 * notes row named NOTES OUT (MIDI OUT is the GLO page) */
static int test_page_order(void)
{
    uint32_t i, notes = NPAGES, hit = NPAGES, perf = NPAGES, glob = NPAGES, glo1 = NPAGES, entries = NPAGES, sysp = NPAGES;
    int menu = 0;
    for (i = 0; i < NPAGES; i++) {
        if (str_eq(PAGES[i].title, "NOTES")) notes = i;
        if (str_eq(PAGES[i].title, "DRUM HIT")) hit = i;
        if (str_eq(PAGES[i].title, "PERF")) perf = i;
        if (str_eq(PAGES[i].title, "LANDSCAPE")) glob = i;
        if (str_eq(PAGES[i].title, "ENTRIES")) entries = i;
        if (str_eq(PAGES[i].title, "SYSTEM")) sysp = i;
        if (PAGES[i].fam == FAM_GLO && glo1 == NPAGES) glo1 = i;
    }
    for (i = 0; i < MI_COUNT; i++) {
        if (str_eq(MI_NAME[i], "NOTES OUT")) menu |= 1;
        if (str_eq(MI_NAME[i], "MIDI OUT")) menu |= 2;
    }
    return check("pages: DRUM HIT right after NOTES, GLO: MIXER first, then PERF; the long form ENTRIES, CHAIN, PIECE, LANDSCAPE, then SYSTEM; menu row NOTES OUT",
                 hit == notes + 1u && (CORE_TRACKS <= 4 || str_eq(PAGES[entries + 1u].title, "MOVES")) &&
                 str_eq(PAGES[entries + 1u + UT_MOVES].title, "CHAIN") &&
                 str_eq(PAGES[entries + 2u + UT_MOVES].title, "PIECE") && entries + 3u + UT_MOVES == glob && glob + 1u == sysp &&
                 PAGES[glo1].graph == GR_TRK && glo1 + 1u == perf && menu == 1);
}
static int test_cords_page(void)
{
    int bad = 0;
    uint32_t i;
    int ok;
    const cord_t *c;
    ui_power_on();
    cord_clear();
    go_title("MODS");
    turn(EN_K1 + 1u, 1);
    bad += check("CORDS: KNOB 2 picks the cord (2 of 16)", cord_ui_sel == 1u);
    c = cord_get(1);
    turn(EN_K1 + 2u, 1);
    bad += check("KNOB 3 from --: track 1's first destination (PITCH), a fixed 25 % at once",
                 c->dst == CD_PITCH && c->dst_trk == 0u && c->offset == 25 && !c->amount && cord_count() == 1u);
    turn(EN_K1, 1);
    bad += check("KNOB 1 from --: track 1's LFO, the fixed move become its amount", c->src == CS_LFO && c->src_trk == 0u &&
                 c->amount == 25 && !c->offset);
    fm1_ms += 3000u; host_ticks += 3000000u; frame();   /* (KNOB 1's picker gone: OCT+ would close it) */
    press(B_OCTUP);
    bad += check("OCT+ tapped: the mod UNI (the LFO folded one way), no sheet opens", c->uni && pop.on != POP_SHEET &&
                 !ui.home && cur_page()->graph == GR_CORDS);
    press(B_OCTUP);
    bad += check("..OCT+ again: GATE, its threshold at the LFO's middle", c->uni == CU_GATE && !c->offset &&
                 c->amount == 25 && pop.on != POP_SHEET);
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    turn(EN_K1 + 3u, 5);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    bad += check("..OCT- held + KNOB 4: the GATE's threshold (+5 %), the amount kept, its release no Back",
                 c->uni == CU_GATE && c->offset == 5 && c->amount == 25);
    press(B_OCTUP);
    bad += check("..OCT+ again: HOLD, the threshold gone", c->uni == CU_HOLD && !c->offset && pop.on != POP_SHEET &&
                 msg_is("HOLD A BAR"));
    press(B_OCTUP);
    bad += check("..OCT+ again: BI", !c->uni && !c->offset && pop.on != POP_SHEET);
    fm1_in.buttons |= 1u << panel.btn[B_OCTUP];
    host_pressed |= 1u << panel.btn[B_OCTUP];
    for (i = 0; i < 6u; i++) { frame(); fm1_ms += 200u; host_ticks += 200000u; }   /* (held 1.2 s) */
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTUP]);
    frame();
    bad += check("..OCT+ held on MODS, let go untouched: MODS' sheet (the MIX buses), the mod as it was (BI)",
                 pop.on == POP_SHEET && str_eq(pop.title, "Mods") && str_eq(pop.sub, cord_ui_sel ? "M2" : "M1") &&
                 pop.n == (TESS_BUS_CD ? 9u : 5u) && str_eq(pop.rows[0].label, "Clear mod") && !c->uni);   /* (8 tracks:
                                                                                                     * BUS C, D too) */
    turn(EN_K1, 1);
    turn(EN_K1 + 1u, 1);
    bad += check("..the sheet's KNOB 2 on its first row: BUS A's MODE, SUM to MAX", cord_bus_get(0) == CB_MAX &&
                 tessera_param_get(0, TX_BUSA_MODE) == CB_MAX && pop.on == POP_SHEET);
    turn(EN_K1 + 1u, -1);
    turn(EN_K1 + 1u, -1);
    bad += check("..a MODE goes round: MAX, SUM, back to DIFF", cord_bus_get(0) == CB_DIFF);
    turn(EN_K1, 1);
    turn(EN_K1 + 1u, -1);
    bad += check("..its second row: BUS A's LAG, stops at OFF", pop.sel == 2u && !cord_bus_get(1));
    turn(EN_K1 + 1u, 1);
    turn(EN_K1 + 1u, 1);
    press(B_OCTUP);
    bad += check("..KNOB 2 to 20 ms, OCT+ steps it on (50 ms) and closes the sheet, the mod as it was",
                 cord_bus_get(1) == 3u && pop.on != POP_SHEET && !c->uni && cur_page()->graph == GR_CORDS);
    cord_bus_set(0, CB_SUM); cord_bus_set(1, 0);
    {   /* the sheet's Clear mod: the picked mod empty, its SCALE and CC number gone; again: NOTHING THERE */
        cord_t was = *c;
        uint32_t vm = cord_vca_mask();
        cord_vca_load(vm | 1u << cord_ui_sel);
        cord_cc_set(cord_ui_sel, 9u);
        page_sheet_open();
        press(B_OCTUP);
        ok = !c->src && !c->dst && !c->amount && !c->offset && !c->uni && !((cord_vca_mask() >> cord_ui_sel) & 1u) &&
             cord_cc_num(cord_ui_sel) == 1u && msg_is("MOD CLEARED") && pop.on != POP_SHEET;
        page_sheet_open();
        press(B_OCTUP);
        ok &= msg_is("NOTHING THERE") && cur_page()->graph == GR_CORDS;
        bad += check("MODS sheet, Clear mod (first row, OCT+): the picked mod empty; empty: NOTHING THERE", ok);
        (void)cord_set(cord_ui_sel, &was);
        cord_vca_load(vm);
    }
    press(B_OCTUP);
    turn(EN_K1 + 3u, -3);
    bad += check("KNOB 4: the amount down by 3 (22 %)", c->amount == 22);
    turn(EN_K1, -1);
    bad += check("KNOB 1 back to --: the move kept as its OFFSET", c->src == CS_OFF && c->offset == 22 && !c->amount);
    turn(EN_K1 + 1u, -5);
    bad += check("KNOB 2 stops at cord 1", cord_ui_sel == 0u);
    {   /* the bar: a +- mod's as far below the middle as above (its source swings both ways), a + mod's up only */
        cord_t b = {CS_LFO, 0, CD_LEVEL, 0, 60, 0, 0};
        uint32_t both, one, down;
        cord_set(0, &b); ui.force = 1; frame();
        both = cords_left(0);
        b.uni = 1;
        cord_set(0, &b); ui.force = 1; frame();
        one = cords_left(0);
        b.uni = 0; b.amount = -60;
        cord_set(0, &b); ui.force = 1; frame();
        down = cords_left(0);
        bad += check("MODS bar: a +- mod's both ways from the middle, a + mod's one way (the live mark aside)",
                     both > 40u && one < 6u && down > 40u);
    }
    {   /* a CC mod: OCT+ held + KNOB 3 its CC number (as OCT+ held + KNOB 4 a GATE's threshold), its release no OCT+ */
        cord_t b = {CS_LFO, 0, CD_CC, 0, 60, 0, 0};
        uint32_t n0;
        int ok;
        cord_set(0, &b); cord_ui_sel = 0; ui.force = 1; frame();
        n0 = cord_cc_num(0);
        fm1_ms += 3000u; host_ticks += 3000000u;
        fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
        host_pressed |= 1u << panel.btn[B_OCTDN];
        frame();
        turn(EN_K1 + 2u, 3);
        fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
        frame();
        c = cord_get(0);
        ok = cord_cc_num(0) == n0 + 3u && c->dst == CD_CC && !c->uni && cur_page()->graph == GR_CORDS;
        fm1_ms += 3000u; host_ticks += 3000000u;
        fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
        host_pressed |= 1u << panel.btn[B_OCTDN];
        frame();
        turn(EN_K1 + 2u, 1);
        fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
        frame();
        ok &= cord_cc_num(0) == n0 + 4u && !c->uni && cur_page()->graph == GR_CORDS;
        bad += check("MODS CC mod: OCT- held + KNOB 3 its CC number (+3, then +1), no UNI, no Back from the release", ok);
    }
    {   /* a mod of mods: OCT- held + KNOB 3 right SCALEs its mod (G7, "M3*"), left ADDs again; saved with the project */
        cord_t b = {CS_LFO, 0, CD_M1_AMT + 2u, 0, 60, 0, 0};
        int ok;
        cord_set(0, &b); cord_ui_sel = 0; ui.force = 1; frame();
        fm1_ms += 3000u; host_ticks += 3000000u;
        fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
        host_pressed |= 1u << panel.btn[B_OCTDN];
        frame();
        turn(EN_K1 + 2u, 1);
        fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
        frame();
        c = cord_get(0);
        ok = cord_vca_mask() == 1u && c->dst == CD_M1_AMT + 2u && cur_page()->graph == GR_CORDS &&
             str_eq(cu_dst_mono(c), "M3*");
        bad += check("MODS mod of mods: OCT- held + KNOB 3 right SCALEs M3 (M3*), no Back", ok);
        stop_transport();
        project_save(1);
        cord_clear();
        project_load(1);
        bad += check("..saved with the project (part 44)", cord_vca_mask() == 1u && cord_get(0)->dst == CD_M1_AMT + 2u);
        cord_ui_sel = 0;
        fm1_ms += 3000u; host_ticks += 3000000u;
        fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
        host_pressed |= 1u << panel.btn[B_OCTDN];
        frame();
        turn(EN_K1 + 2u, -1);
        fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
        frame();
        bad += check("..KNOB 3 left: ADD again (M3%)", !cord_vca_mask() && str_eq(cu_dst_mono(cord_get(0)), "M3%") &&
                     cur_page()->graph == GR_CORDS);
    }
    cord_clear();
    return bad;
}

/* MODS while playing (Theo's crash, 2026-10-21): four tracks generating, mods live on them (SLOTH, OCHD, the LFO), a
 * new mod from SLOTH, its destination scrolled with KNOB 3 through every track's list and back (slow detents and fast
 * spins) with the audio running between the turns: the destination's picker drawn, every one of them played */
static void cords_blocks(uint32_t n)
{
    int32_t o[2 * CTL];
    while (n--)
        mix_block(o, CTL);
}
static int test_cords_scroll_playing(void)
{
    int bad = 0;
    uint32_t i, tr, seen = 0;
    cord_t c = {0};
    const cord_t *k;
    ui_power_on();
    cord_clear();
    tessera_param_set(0, TX_MODE, TESS_ENG_TURING);
    tessera_param_set(1, TX_MODE, TESS_ENG_EUCLID);
    tessera_param_set(2, TX_MODE, TESS_ENG_MARKOV);
    tessera_param_set(3, TX_MODE, TESS_ENG_GRIDS);
    c.src = CS_TORPOR; c.src_trk = 0; c.dst = CD_CUTOFF; c.dst_trk = 1; c.amount = 60;
    (void)cord_set(0, &c);
    c.src = CS_APATHY; c.src_trk = 1; c.dst = CD_E1; c.dst_trk = 2; c.amount = -40;
    (void)cord_set(1, &c);
    c.src = CS_OCHD3; c.src_trk = 2; c.dst = CD_GRD_X; c.dst_trk = 3; c.amount = 80;
    (void)cord_set(2, &c);
    c.src = CS_LFO; c.src_trk = 3; c.dst = CD_TUR_PROB; c.dst_trk = 0; c.amount = 100;
    (void)cord_set(3, &c);
    transport_req = 1;
    cords_blocks(400);
    go_title("MODS");
    for (i = 0; i < 4u; i++)
        turn(EN_K1 + 1u, 1);                            /* (a detent a cord) */
    c.src = CS_TORPOR; c.src_trk = 0; c.dst = CD_OFF; c.dst_trk = 0; c.amount = 0; c.offset = 0;
    bad += check("MODS while playing: mod 5 from track 1's SLOTH (TORPOR), no destination",
                 cord_ui_sel == 4u && cord_set(4, &c));
    {                                                   /* KNOB 2 to the next cord: no whole frame (it flickered) */
        uint64_t sent;
        static uint16_t was[240 * 240];
        fm1_ms += 3000u; host_ticks += 3000000u; frame();
        sent = host_sent;
        turn(EN_K1 + 1u, 1);
        sent = host_sent - sent;
        memcpy(was, host_screen, sizeof was);
        ui.force = 1;
        frame();
        bad += check("..KNOB 2 to the next mod while playing: the rows and chips redrawn, not the whole screen",
                     cord_ui_sel == 5u && sent < 240u * 240u * 3u / 4u && !memcmp(was, host_screen, sizeof was));
        turn(EN_K1 + 1u, -1);
    }
    k = cord_get(4);
    for (i = 0; i < CU_NDST + 4u; i++) {                /* (past the end: it stops at the last) */
        turn(EN_K1 + 2u, 1);
        seen |= (k->dst == CD_GRD_Y && k->dst_trk == 3u) << 0;
        cords_blocks(24);
    }
    bad += check("..KNOB 3 a detent at a time through every track's destinations, then the send effects' and the mods' "
                 "moves, FILL, TEMPO, the MIX buses and MOD DEP (once, no track), playing between: the last reached (MOD DEP)",
                 k->dst == CD_MOD_DEPTH && k->dst_trk == 0u && (seen & 1u) && pop.on == POP_PICK);
    {                                                   /* the list: each entry back to itself, the send effects' last */
        uint32_t v, round = 1, globals = 0, ntrk = 0, code, x, once = 1, step_ok = 1, gen_ok;
        int32_t tr;
        cord_t e = *k;
        char t[16];
        for (v = 1; v < CU_NDST; v++) {
            cu_dst_set(&e, v);
            round &= cu_dst_of(&e) == v && cord_dest(e.dst) != 0;
            (void)cu_pick_name(2u, (int32_t)v, &tr);
            if (cu_global(e.dst)) globals++, round &= tr == -1 && ntrk + globals == v;
            else ntrk++, round &= tr == (int32_t)e.dst_trk;
        }
        bad += check("..its list: every entry to its destination and back, the 10 send effects', 16 M AMT, FILL, "
                     "TEMPO, BUS A and B (8 tracks: C, D), MOD DEP once after the tracks', with no track",
                     round && globals == (TESS_BUS_CD ? 33u : 31u));
        for (code = CD_OFF + 1u; code < CD_N; code++) {   /* every listed code in CU_ORDER once (a new one: add it) */
            uint32_t n = 0;
            for (x = 0; x < sizeof CU_ORDER; x++) n += CU_ORDER[x] == code;
            if (n != (cord_dest(code) != 0)) { fprintf(stderr, "ui_test: CU_ORDER has code %u %u times\n", code, n); once = 0; }
        }
        bad += check("..its order (ui_cords.c CU_ORDER): every destination once, in a group", once && CU_ORDER[0] == CU_SOUND);
        {                                               /* (#724: the selected track first, whatever the source) */
            uint8_t was = song.sel;
            song.sel = 0;
            e = *k;                                     /* (T1 SLOTH, T1 selected) */
            cu_dst_set(&e, 1u);
            cu_pick_title(t, 1);
            x = e.dst == CD_PITCH && e.dst_trk == 0u && str_eq(t, "T1 SOUND");
            song.sel = 2;                               /* (T3 selected: a T1 source, no source, ENERGY) */
            cu_dst_set(&e, 1u);
            x = x && e.dst == CD_PITCH && e.dst_trk == 2u;
            e.src = CS_OFF; e.src_trk = 0; e.dst = CD_OFF;
            cu_dst_set(&e, 1u);
            x = x && e.dst == CD_PITCH && e.dst_trk == 2u;
            e.src = CS_ENERGY; e.dst = CD_OFF;
            cu_dst_set(&e, 1u);
            x = x && e.dst == CD_PITCH && e.dst_trk == 2u;
            e.src = CS_LFO; e.src_trk = 0; e.dst = CD_OFF;
            (void)cord_set(4, &e);
            song.sel = was;
            bad += check("..from the selected track on (T1: T1 PITCH first, its title T1 SOUND; T3, whatever the "
                         "source: T3 PITCH)", x);
        }
        gen_ok = cu_acts(CD_TUR_PROB, 0) && !cu_acts(CD_EUC_PULSES, 0) && cu_acts(CD_EUC_PULSES, 1) &&
                 !cu_acts(CD_SEQ_DIR, 0) && cu_acts(CD_EV_AMOUNT, 0) && cu_acts(CD_GLIDE, 0) && cu_acts(CD_GRD_X, 3);
        e.dst = CD_EUC_PULSES; e.dst_trk = 0;             /* (T1 plays Turing: hidden, but the mod's own stays) */
        (void)cord_set(4, &e);
        v = cu_dst_of(&e);
        x = CU_NDST;
        e.dst = CD_OFF;
        (void)cord_set(4, &e);
        bad += check("..a generator's own on its tracks alone (T PROB on Turing's, not E PULSE), the general ones on "
                     "any generator's, DIR on STEP tracks; the mod's own stays (T1 E PULSE listed, then gone)",
                     gen_ok && v != 0u && x == CU_NDST + 1u);
        tessera_param_set(2, TX_MODE, TESS_ENG_OFF);    /* (T3 a STEP track: DIR, ACC LIM; no EV AMT, T PROB) */
        step_ok = cu_acts(CD_SEQ_DIR, 2) && cu_acts(CD_ACC_LIMIT, 2) && !cu_acts(CD_EV_AMOUNT, 2) &&
                  !cu_acts(CD_TUR_PROB, 2) && cu_acts(CD_TW_HUMAN, 2) && cu_acts(CD_SUB_SPLIT, 2);
        tessera_param_set(2, TX_MODE, TESS_ENG_MARKOV);
        bad += check("..a STEP track: the pattern's (DIR, ACC LIM) and those read outside the step (HUMAN, SPLIT)", step_ok);
        e = *k;
        e.src = CS_TORPOR; e.src_trk = 0;
        (void)cord_set(4, &e);
    }
    for (i = 0; i < CU_NDST + 4u; i++) {
        turn(EN_K1 + 2u, -1);
        cords_blocks(24);
    }
    bad += check("..and back to --", k->dst == CD_OFF && cord_count() == 4u);
    for (tr = 0; tr < 3u; tr++) {                       /* fast spins both ways, the audio between the frames */
        for (i = 0; i < 120u; i++) {
            host_enc[panel.enc[EN_K1 + 2u]] += (tr & 1u ? -1 : 1) * panel.dir[EN_K1 + 2u];
            frame();
            cords_blocks(6);
        }
    }
    bad += check("..fast spins of KNOB 3 while playing: the mod still valid, the others kept",
                 k->dst < CD_N && (k->dst == CD_OFF || cord_dest(k->dst)) && k->dst_trk < NTRK && cord_get(2)->dst == CD_GRD_X);
    stop_transport();
    cords_blocks(50);
    cord_clear();
    for (tr = 0; tr < 4u; tr++)
        tessera_param_set(tr, TX_MODE, TESS_ENG_OFF);
    fm1_ms += 3000u; host_ticks += 3000000u; frame();
    return bad;
}

/* TWEAK 2 (Logic and Branches): KNOB 1 BRANCH, KNOB 2 TO (OFF, then each other track with COIN, TOGGLE, LATCH: never
 * this one), KNOB 3 LOGIC (OFF, then AND, OR, XOR, NOT with each other track), KNOB 4 COND through each of its values,
 * each with its help; FX + KNOB 1 a cord to BRANCH */
static int test_tweak2(void)
{
    static const char *const COND[TESS_COND_COUNT] = {"OFF", "1:2", "2:2", "1:4", "2:4", "3:4", "4:4", "1:8", "8:8",
                                                      "FIRST", "!FIRST"};
    const tessera_evolve_t *ev;
    int bad = 0, n = 1;
    uint32_t i;
    ui_power_on();
    cord_clear();
    song.sel = 1;
    tessera_knob(0, TESS_ENG_EUCLID);
    go_title("TWEAK 2");
    ev = &tessera.evolve[1];
    bad += check("TWEAK 2 shown for a generator track, all off", str_eq(cur_page()->title, "TWEAK 2") && !ev->branch &&
                 !ev->br_to && !ev->logic && !ev->cond);
    turn(EN_K1, 25);
    bad += check("KNOB 1: BRANCH 50 %", ev->branch == 50u);
    for (i = 0; i < 3u * (NTRK - 1u); i++) {         /* T1 COIN TGL LATCH, T3 .., T4 .. (track 2 left out) */
        turn(EN_K1 + 1u, 1);
        n &= ev->br_to == (i < 3u ? 1u : i / 3u + 2u) && ev->br_mode == i % 3u;
    }
    turn(EN_K1 + 1u, 1);
    n &= ev->br_to == NTRK && ev->br_mode == TESS_BR_LATCH;   /* (stops at the end) */
    for (i = 0; i < 3u * (NTRK - 1u); i++) turn(EN_K1 + 1u, -1);
    n &= !ev->br_to;
    bad += check("KNOB 2: TO OFF, T1 COIN / TOGGLE / LATCH, T3 .., T4 ..: never this track, OFF again", n);
    n = 1;
    for (i = 0; i < 4u * (NTRK - 1u); i++) {         /* AND T1 T3 T4, OR .., XOR .., NOT .. */
        uint32_t w = i % (NTRK - 1u);
        turn(EN_K1 + 2u, 1);
        n &= ev->logic == 1u + i / (NTRK - 1u) && ev->lg_with == (w == 0u ? 1u : w + 2u);
    }
    for (i = 0; i < 4u * (NTRK - 1u); i++) turn(EN_K1 + 2u, -1);
    n &= ev->logic == TESS_LG_OFF && !ev->lg_with;
    bad += check("KNOB 3: LOGIC OFF, AND / OR / XOR / NOT with T1, T3, T4 (never this track), OFF again", n);
    for (i = 0; i < TESS_COND_COUNT; i++) {
        char what[96];
        if (i) turn(EN_K1 + 3u, 1);
        frame();
        help_find(3);
        snprintf(what, sizeof what, "KNOB 4: COND %s, its name and help", COND[i]);
        bad += check(what, ev->cond == i && str_eq(tessera_cond_name(i), COND[i]) && help.pid == PID_TESS(TX_TW_COND) &&
                     pid_find(help.pid));
    }
    turn(EN_K1 + 3u, 1);
    bad += check("KNOB 4: COND stops at !FIRST", ev->cond == TESS_COND_NFIRST);
    help_find(0);
    n = help.pid == PID_TESS(TX_TW_BRANCH);
    help_find(1);
    n &= help.pid == PID_TESS(TX_TW_BR_TO);
    help_find(2);
    n &= help.pid == PID_TESS(TX_TW_LOGIC);
    bad += check("TWEAK 2's help: BRANCH, BRANCH TO, LOGIC", n);
    fm1_in.buttons |= 1u << panel.btn[B_FX];
    frame();
    turn(EN_K1, 5);
    bad += check("FX + KNOB 1 on TWEAK 2: a cord to track 2's BRANCH, +10 %, BRANCH left", cord_count() == 1u &&
                 cord_get(0)->dst == CD_TW_BRANCH && cord_get(0)->dst_trk == 1u && cord_get(0)->amount == 10 &&
                 ev->branch == 50u);
    fm1_in.buttons &= ~(1u << panel.btn[B_FX]);
    frame();
    frame();
    cord_clear();
    tessera_knob(0, -TESS_ENG_EUCLID);
    song.sel = 0;
    return bad;
}

/* ORGANIC (LFO family, any track): KNOB 1 SLOTH SPEED, KNOB 2 OCHD RATE, their help; a cord from T2 TORPOR */
/* MATRIX (Tessera): the mods track by track; KNOB 1 and 2 pick a cell, 3 its mods one by one, OCT+ opens one in MODS;
 * a card's live mark where a mod moves its knob */
static int test_matrix(void)
{
    static const cord_t C3[3] = {{CS_OCHD1, 0, CD_PAN, 1, 50, 0}, {CS_LFO, 0, CD_LEVEL, 1, 40, 0},
                                 {CS_DRIFT, 2, CD_FX_SEND, 3, 30, 0}};
    int bad = 0;
    uint32_t i, k, lit, dark;
    ui_power_on();
    cord_clear();
    for (k = 0; k < 3u; k++) cord_set(k, &C3[k]);
    go_title("MATRIX");
    bad += check("MATRIX: the page, after MODS in LFO", !ui.home && cur_page()->graph == GR_MATRIX);
    bad += check("...its cells: T1 to T2 two mods, T3 to T4 one, T2 to T1 none",
                 mx_cell(0, 1, 0, &i) == 2u && mx_cell(2, 3, 0, &i) == 1u && mx_cell(1, 0, 0, &i) == 0u);
    lit = mx_level(0, 1);
    dark = mx_level(1, 0);
    bad += check("...a linked cell lit, an empty one dark", lit >= 1u && dark == 0u);
    mx_from = 0; mx_to = 0; mx_k = 0;
    turn(EN_K2, 1);
    bad += check("KNOB 2: the column (TO T2)", mx_to == 1u);
    turn(EN_K3, 1);
    bad += check("KNOB 3: the cell's second mod", mx_k == 1u && mx_cell(0, 1, 1, &i) == 2u && i == 1u);
    turn(EN_K3, 1);
    bad += check("...round to the first", mx_k == 0u);
    turn(EN_K3, 1);
    press(B_OCTUP);
    bad += check("OCT+: that mod in MODS", !ui.home && cur_page()->graph == GR_CORDS && cord_ui_sel == 1u);
    press(B_OCTDN);
    bad += check("..OCT- there: back to MATRIX (opened from it; tessera-notes oct-taps.md)",
                 !ui.home && cur_page()->graph == GR_MATRIX);
    press(B_OCTDN);
    bad += check("..OCT- on MATRIX: nothing (HOME goes to Stage)", !ui.home && cur_page()->graph == GR_MATRIX);
    go_title("MATRIX");
    turn(EN_K1, 1);
    press(B_OCTUP);
    bad += check("...an empty cell: OCT+ does nothing", cur_page()->graph == GR_MATRIX);
    {                                             /* a knob card a mod moves: its live mark */
        int32_t sh;
        bad += check("cord_moves: T2's PAN moved by a mod, T1's not",
                     cord_moves(PID_TRACK(P_PAN), 1, &sh) && !cord_moves(PID_TRACK(P_PAN), 0, &sh));
    }
    cord_clear();
    return bad;
}

/* the mod shortcut (FX held + a knob) on the effects' pages: an insert's MIX / RATE / CHAR and the sends on the track,
 * the send effects' and RETURN for every track (one cord, whichever track is selected); TYPE has none */
static int test_fx_shortcut(void)
{
    int bad = 0;
    int32_t i;
    ui_power_on();
    cord_clear();
    song.sel = 1;
    go_title("FX 2");
    bad += check("FX 2: KNOB 1 TYPE no mod, 2..4 FX2 MIX / RTE / CHR",
                 msc_dest(0) == CD_OFF && msc_dest(1) == CD_FX2_MIX && msc_dest(2) == CD_FX2_RATE &&
                 msc_dest(3) == CD_FX2_CHAR);
    go_title("FX SENDS");
    bad += check("FX SENDS: SEND, SEND 2, SEND 3", msc_dest(0) == CD_FX_SEND && msc_dest(1) == CD_FX_SEND2 &&
                 msc_dest(2) == CD_FX_SEND3);
    go_title("SEND FX 3");
    bad += check("SEND FX 3: TYPE no mod, SF3 MIX / RTE / CHR", msc_dest(0) == CD_OFF && msc_dest(1) == CD_SF3_MIX &&
                 msc_dest(2) == CD_SF3_RATE && msc_dest(3) == CD_SF3_CHAR);
    fm1_in.buttons |= 1u << panel.btn[MSC_BTN];
    msc_knob(2, 10);
    i = msc_find(CD_SF3_RATE, 1);
    bad += check("...FX held, KNOB 3 turned: a cord to SF3 RTE, +20 %, no track of its own",
                 i >= 0 && cord_get((uint32_t)i)->amount == 20 && cord_get((uint32_t)i)->dst_trk == 0u &&
                 cord_get((uint32_t)i)->src == CS_LFO && cord_get((uint32_t)i)->src_trk == 1u);
    song.sel = 3;
    msc_knob(2, 5);
    bad += check("...on track 4: the same cord, +30 %, none more", msc_find(CD_SF3_RATE, 3) == i &&
                 cord_get((uint32_t)i)->amount == 30 && cord_count() == 1u);
    fm1_in.buttons &= ~(1u << panel.btn[MSC_BTN]);
    frame();
    go_title("FX SEND");
    bad += check("FX SEND: RETURN", msc_dest(1) == CD_FX_RETURN);
    cord_clear();
    song.sel = 0;
    return bad;
}

static int test_organic(void)
{
    int bad = 0;
    ui_power_on();
    song.sel = 1;
    go_title("ORGANIC");
    bad += check("ORGANIC shown on a STEP track, SPEED and RATE 50", str_eq(cur_page()->title, "ORGANIC") &&
                 tessera.org_speed[1] == 50u && tessera.org_rate[1] == 50u);
    turn(EN_K1, 10);
    turn(EN_K1 + 1u, -20);
    bad += check("KNOB 1: SLOTH SPEED up, KNOB 2: OCHD RATE down (track 2's only)", tessera.org_speed[1] > 50u &&
                 tessera.org_rate[1] < 50u && tessera.org_speed[0] == 50u && tessera.org_rate[0] == 50u);
    help_find(0);
    bad += check("ORGANIC's help: SLOTH SPEED, OCHD RATE", help.pid == PID_TESS(TX_ORG_SPEED) &&
                 (help_find(1), help.pid == PID_TESS(TX_ORG_RATE)));
    {
        cord_t c = {CS_TORPOR, 1, CD_CUTOFF, 0, 50, 0};
        bad += check("a mod from T2 TIDE 1 (CS_TORPOR): taken, named TIDE 1", cord_set(0, &c) && str_eq(cord_src_name(CS_TORPOR), "TIDE 1") &&
                     str_eq(cord_src_name(CS_OCHD8), "SWARM 8"));
        cord_clear();
    }
    song.sel = 0;
    return bad;
}

/* Mod shortcut (ui_modsc.c): FX held + a knob sets its parameter's cord amount on this track, the value left; SELECT
 * the source; back at 0 the slot is free; a parameter no cord reaches: nothing; FX let go opens no page */
static int test_mod_shortcut(void)
{
    int bad = 0, i;
    cord_t full = {CS_RAND, 1, CD_LEVEL, 1, 10, 0};
    ui_power_on();
    cord_clear();
    tessera_knob(0, TESS_ENG_TURING);
    go_title("TWEAK");
    tessera.evolve[0].drop = 0;
    fm1_in.buttons |= 1u << panel.btn[B_FX];
    frame();
    turn(EN_K1 + 1u, 5);
    bad += check("FX + KNOB 2 on TWEAK: a cord from track 1's LFO to its DROP, +10 %", cord_count() == 1u &&
                 cord_get(0)->src == CS_LFO && cord_get(0)->src_trk == 0u && cord_get(0)->dst == CD_TW_DROP &&
                 cord_get(0)->dst_trk == 0u && cord_get(0)->amount == 10 && msc.on);
    bad += check("...DROP itself left as it was", tessera.evolve[0].drop == 0u);
    turn(EN_K1 + 1u, -10);
    bad += check("...turned back past 0: the same cord, -10 %", cord_count() == 1u && cord_get(0)->amount == -10);
    turn(EN_SELECT, 1);
    bad += check("FX + SELECT: the cord's source the next one (ENV)", cord_get(0)->src == CS_ENV);
    turn(EN_K1 + 3u, 3);
    bad += check("FX + KNOB 4 (FOLLOW, no cord reaches it): no cord, FOLLOW left", cord_count() == 1u && !tessera.evolve[0].follow);
    turn(EN_K1 + 1u, 5);
    bad += check("DROP back to 0: the slot free again", cord_count() == 0u);
    fm1_in.buttons &= ~(1u << panel.btn[B_FX]);
    frame();
    frame();
    bad += check("FX let go: the map closed, TWEAK still shown", !msc.on && str_eq(cur_page()->title, "TWEAK"));
    for (i = 0; i < (int)CORD_LIVE; i++)
        cord_set((uint32_t)i, &full);
    fm1_in.buttons |= 1u << panel.btn[B_FX];
    frame();
    turn(EN_K1 + 2u, 5);
    bad += check("every slot used: MODS FULL, nothing changed", cord_count() == CORD_LIVE && cord_get(0)->dst == CD_LEVEL);
    fm1_in.buttons &= ~(1u << panel.btn[B_FX]);
    frame();
    cord_clear();
    return bad;
}

/* MODS (Tessera): MOD's page gone from LFO's taps, the cords' page in its place; a route that comes in (a project, a
 * sound) is a mod on its track at the next frame; no room: MODS FULL */
static int test_mods_page(void)
{
    char got[160] = "";
    int bad = 0, mod_seen = 0, mods_seen = 0;
    uint32_t k, used = 0;
    cord_t c = {0};
    ui_power_on();
    for (k = 0; k < 8u; k++) {
        press(B_LFO);
        if (!ui.home && str_eq(cur_page()->title, "MOD")) mod_seen = 1;
        if (!ui.home && str_eq(cur_page()->title, "MODS")) mods_seen = 1;
        used += (uint32_t)snprintf(got + used, sizeof got - used, "%s ", ui.home ? "HOME" : cur_page()->title);
        if (used >= sizeof got) used = sizeof got - 1u;
    }
    bad += check("LFO's taps: MODS, no MOD", mods_seen && !mod_seen);
    if (!mods_seen || mod_seen) printf("    got: %s\n", got);
    cord_clear();
    TSEL->p[P_M1SRC] = MS_VEL; TSEL->p[P_M1DST] = MD_CUT; TSEL->p[P_M1AMT] = 32;   /* (a sound saved with a route) */
    frame();
    bad += check("a route that came in: a mod on its track at the next frame, the route gone",
                 cord_count() == 1u && cord_get(0)->src == CS_VEL && cord_get(0)->dst == CD_CUTOFF &&
                 cord_get(0)->amount == 50 && cord_get(0)->dst_trk == song.sel && !TSEL->p[P_M1SRC]);
    for (k = 0; k < CORD_LIVE; k++) {
        c.src = CS_LFO; c.dst = CD_LEVEL; c.amount = (int8_t)(10 + k);
        cord_set(k, &c);
    }
    TSEL->p[P_M2SRC] = MS_AT; TSEL->p[P_M2DST] = MD_PAN; TSEL->p[P_M2AMT] = 20;
    frame();
    bad += check("...sixteen in use: MODS FULL, the route left as it is", msg_is("MODS FULL") && TSEL->p[P_M2SRC] == MS_AT);
    cord_clear();
    frame();
    bad += check("...one freed: the route moves in", cord_count() == 1u && !TSEL->p[P_M2SRC]);
    {                                             /* the source list scrolled: only it and the chips sent (no flash) */
        uint64_t sent;
        go_title("MODS");
        cord_clear();
        cord_ui_sel = 0;
        ui.force = 1;
        frame();
        turn(EN_K1, 1);                           /* (its list opens: the page under it once) */
        host_sent = 0;
        turn(EN_K1, 1);
        sent = host_sent;
        bad += check("MODS: SOURCE turned with its list open: the list and the chips sent, not the page (no flash)",
                     pop.on == POP_PICK && sent > 0 && sent < 112u * 176u + 4u * 60u * 20u);
        if (!(sent < 112u * 176u + 4u * 60u * 20u)) printf("    sent %llu px\n", (unsigned long long)sent);
        bad += check("...eight names in it, above the chips (the values at the bottom stay in view)",
                     (pick_bottom() - 56) / 20 == 8 && 40 + 16 + 8 * 20 <= 220);
        pop_close();
    }
    {                                             /* the activity lights: a cord moving lit, an empty one dark */
        cord_t on = {0};
        uint16_t lit, dark;
        cord_clear();
        on.dst = CD_PAN; on.offset = 100;
        cord_set(0, &on);
        cord_ui_sel = 3;                          /* (no row selected but the last: rows 1 and 3 on the page's colour) */
        ui.force = 1;
        frame();
        lit = host_screen[(uint32_t)(CU_Y + CU_LED_Y + 4) * 240u + CU_LED_X + 4u];
        dark = host_screen[(uint32_t)(CU_Y + 2 * CU_H + CU_LED_Y + 4) * 240u + CU_LED_X + 4u];
        bad += check("MODS: a cord moving its destination fully: its light lit; an empty one: none", lit != dark);
        cord_clear();
    }
    {
        cord_t was = {CS_DRIFT, 0, CD_CUTOFF, 0, 12, 0};
        cord_set(0, &was);                        /* (the last project's: they go) */
    }
    project_new_blank();                          /* (a new project, no template: no mods, automation is opt-in) */
    bad += check("a new project: no mods (all 16 free)", cord_count() == 0u);
    cord_clear();
    return bad;
}

/* help (ui_help.c): every knob of every page a track shows has a help text of its own, none falls through to
 * help_find's fallback (Theo 2026-10-23: SONG, NOTES, PATTERN): every engine on STEP, ARP and every generator
 * MODE (an FM6 track), a DRUM track on STEP and ATLAS; HOME's knobs too */
static int help_all_track(const char *what, int *seen)
{
    uint32_t i, k, home;
    int bad = 0;
    for (home = 0; home < 2u; home++)
        for (i = 0; i < (home ? 1u : NPAGES); i++) {
            if (!home && !page_visible(i)) continue;
            ui.home = (uint8_t)home;
            ui.page = (uint8_t)i;
            for (k = 0; k < 4u; k++) {
                const pid_entry_t *e;
                help_find(k);
                e = help.pid != PID_NONE ? pid_find(help.pid) : 0;
                if (e ? !pid_help(e) || !pid_help(e)[0] || !e->name : !help.name || help.hp == HP_NONE) {
                    if (!seen[home ? NPAGES * 4u + k : i * 4u + k]++)
                        printf("  no help: %s, %s KNOB %u (%s)\n", what, home ? "HOME" : PAGES[i].title, k + 1u,
                               help.name ? help.name : "?");
                    bad++;
                } else if (text_w(&AF_S, e ? e->name : help.name) > 140) {   /* (help_strip: the name in 140 px) */
                    if (!seen[home ? NPAGES * 4u + k : i * 4u + k]++)
                        printf("  help name cut: %s, %s KNOB %u (%s)\n", what, home ? "HOME" : PAGES[i].title, k + 1u,
                               e ? e->name : help.name);
                    bad++;
                }
            }
        }
    ui.home = 0;
    return bad;
}
static int test_help_all(void)
{
    static int seen[(NPAGES + 1u) * 4u];
    static char text[PID_HELP_MAX + 1];
    char what[48];
    uint32_t e, m;
    int bad = 0;
    for (m = 0; m < HP_COUNT; m++) {                    /* (the page texts: each one there, and packed as written) */
        int ok = HELP_PAGE[m].name && HELP_PAGE[m].text && HELP_PAGE[m].text[0] && HP_COUNT == HELP_PAGE_N;
        if (ok) {
            pid_help_unpack(PID_HELP_N + m, text);
            ok = str_eq(text, HELP_PAGE[m].text);
        }
        if (!ok) printf("  HELP_PAGE[%u] (%s) is missing or packs otherwise (tools/gen_help.py)\n", m,
                        HELP_PAGE[m].name ? HELP_PAGE[m].name : "?");
        bad += !ok;
    }
    ui_power_on();
    song.sel = 0;
    for (e = 0; e < NENGINES; e++) {                    /* (every engine this build has, on STEP) */
        if (!ENGINES[e] || !ENGINES[e]->name) continue;
        set_engine_of(TSEL, e);
        TSEL->engine = TSEL->eng_req;
        seqm_set(0, 0);
        snprintf(what, sizeof what, "%s STEP", ENGINES[e]->name);
        bad += help_all_track(what, seen);
    }
    set_engine_of(TSEL, ENGI_FM6);
    TSEL->engine = TSEL->eng_req;
    for (m = 0; m <= TESS_ENG_COUNT; m++) {            /* (STEP, ARP, then every generator) */
        seqm_set(0, (int32_t)m);
        snprintf(what, sizeof what, "FM6 MODE %u", m);
        bad += help_all_track(what, seen);
    }
    seqm_set(0, 0);
    song.sel = 3;                                       /* (a DRUM track) */
    set_engine_of(TSEL, ENGI_DRUM);
    TSEL->engine = TSEL->eng_req;
    seqm_set(3, 0);
    bad += help_all_track("DRUM STEP", seen);
    seqm_set(3, 1 + TESS_ENG_GRIDS);
    bad += help_all_track("DRUM ATLAS", seen);
    seqm_set(3, 0);
    song.sel = 0;
    ui_power_on();
    return check("help: every knob of every page has a text of its own (none falls through), its name fits", !bad);
}

#if MELODEE_ACCESS && !MELODEE_HELP_PACKED
/* the accessible build (MELODEE_ACCESS 1, issue #430): no help cards. ARP held, a knob turns its value as without ARP
 * and no card opens; help_find still names the knob's parameter (MIDI LEARN, the mod shortcut) */
static int test_help_gesture(void)
{
    int bad = 0;
    int32_t was;
    ui_power_on();
    tessera_param_set(0, TX_MODE, TESS_ENG_MARKOV);
    go_title("EVOLVE");
    frame();
    was = tessera_param_get(0, TX_EV_AMOUNT);
    fm1_in.buttons |= 1u << panel.btn[B_ARP];
    frame();
    turn(EN_K1 + 2u, 3);
    frame();
    bad += check("accessible build: ARP held, KNOB 3 on EVOLVE: no help card, AMOUNT turned",
                 !help.on && tessera_param_get(0, TX_EV_AMOUNT) != was);
    help_find(2);
    bad += check("..help_find still names the knob's parameter (MIDI LEARN): EVOLVE AMOUNT",
                 help.pid == PID_TESS(TX_EV_AMOUNT) && pid_find(help.pid));
    fm1_in.buttons &= ~(1u << panel.btn[B_ARP]);
    frame();
    frame();
    ui_power_on();
    return bad;
}
#else
/* help (ui_help.c): ARP held, a knob turned shows its help and changes nothing; letting ARP go opens no page */
static int test_help_gesture(void)
{
    int bad = 0;
    int32_t was;
    ui_power_on();
    tessera_param_set(0, TX_MODE, TESS_ENG_MARKOV);
    go_title("EVOLVE");
    frame();
    was = tessera_param_get(0, TX_EV_AMOUNT);
    fm1_in.buttons |= 1u << panel.btn[B_ARP];
    frame();
    turn(EN_K1 + 2u, 3);
    bad += check("ARP held, KNOB 3 on EVOLVE: AMOUNT's help, AMOUNT itself unchanged",
                 help.on && help.pid == PID_TESS(TX_EV_AMOUNT) && tessera_param_get(0, TX_EV_AMOUNT) == was);
    turn(EN_K1, 1);
    bad += check("...another knob while held: its help instead (LOCK)", help.on && help.pid == PID_TESS(TX_EV_LOCK));
    {   /* one size, 15 px (Theo 2026-10-23): no larger / smaller any more. On EVOLVE, a text that fits the card: turning
         * on or back changes nothing and draws nothing again; one longer than the card scrolls (the card alone) */
        uint32_t k, fits = 0, longer = 0;
        int ok = 1;
        for (k = 0; k < 4u; k++) {
            help.on = 0;                                /* (the knob's first turn: its card, at the top) */
            turn(EN_K1 + k, 1);
            ok &= help.on && help.knob == k && !help.top;
            help.card = 0; ui.force = 0;
            help_knob(k, 1);
            if (help_count() <= HELP_ROWS) fits++, ok &= !help.top && !help.card && !ui.force;
            else longer++, ok &= help.top == 1u && help.card && !ui.force;
            frame();
            help.card = 0; ui.force = 0;
            help_knob(k, -1);
            help_knob(k, -1);
            ok &= !help.top && !ui.force;
        }
        bad += check("..EVOLVE's help cards in the one size (15 px): one that fits stays, one longer scrolls, back to its top",
                     ok && fits && longer);
        help_find(0);
    }
    fm1_in.buttons &= ~(1u << panel.btn[B_ARP]);
    frame();
    frame();
    bad += check("ARP let go: the help closes, and no page opens (still EVOLVE)", !help.on && str_eq(cur_page()->title, "EVOLVE"));
    {   /* GEN's MODE: longer than the card, so turning on scrolls it, to its end; back to the top */
        uint32_t k, n, most = 0;
        int ok;
        go_title("GEN");
        fm1_in.buttons |= 1u << panel.btn[B_ARP];
        frame();
        turn(EN_K1, 1);
        n = help_count();
        ok = help.on && help.pid == PID_TESS(TX_MODE) && n > HELP_ROWS;
        frame();
        help.card = 0; ui.force = 0;
        help_knob(0, 1);                                /* (a scroll: the card alone, not the page under it) */
        ok &= help.top == 1u && help.card && !ui.force;
        frame();
        ok &= !help.card && !ui.force;
        bad += check("GEN's MODE help: a scroll redraws the card alone, not the page under it (no flicker)", ok);
        for (k = 0; k < 40u; k++) {
            help_knob(0, 1);
            most = help.top > most ? help.top : most;
        }
        ok &= most == n - HELP_ROWS && help.top == most;
        for (k = 0; k < 40u; k++) help_knob(0, -1);
        bad += check("GEN's MODE help, longer than the card at 15 px: turning on scrolls to its last line, back to its first",
                     ok && !help.top);
        fm1_in.buttons &= ~(1u << panel.btn[B_ARP]);
        frame();
        frame();
        go_title("EVOLVE");
    }
    {                                             /* a mod with a source, no destination: MODS shows it move */
        int32_t sv;
        uint8_t bk, lv;
        uint32_t i;
        cord_t c = {0};
        cord_clear();
        c.src = CS_LFO; c.src_trk = 0; c.amount = 50;
        cord_set(0, &c);
        trk[0].lfo_fade = 32767;
        trk[0].lfo_val = 20000;
        cord_tick();
        lv = cu_state(0, cord_get(0), &sv, &bk) & 15u;
        for (i = 0; i < 3u; i++) { lfo_units_run += 4000u; mscope_take(0); }
        bad += check("MODS: a source, no destination: moves nothing, its light, mark and scope show the source by its AMOUNT",
                     !cord_live(cord_get(0)) && lv > 1u && sv > 9000 && sv < 11000 && mscope.mv[mscope.col] > 25 &&
                     mscope.mv[mscope.col] < 50);
        cord_clear();
    }
    {                                             /* the selectors' lists (ui_popup.c pick_*) */
        int32_t n, cur, tr;
        {                                         /* TIDE 1, 2, 3 in order in KNOB 1's list; each round trip */
            uint32_t i, at = 0, rt = 1;
            cord_t c = {0};
            for (i = 0; i < CU_NSRC; i++) {
                c.src = (uint8_t)cu_src_at(i, &c.src_trk);
                rt &= cu_src_of(&c) == i;
                if (!c.src_trk && cord_src_name(c.src)[0] == 'T' && cord_src_name(c.src)[1] == 'I')
                    at = at * 10u + (uint32_t)(cord_src_name(c.src)[5] - '0');
            }
            bad += check("MODS: KNOB 1's list has TIDE 1, 2, 3 in order (codes kept); every entry round trips",
                         at == 123u && rt);
        }
        {                                         /* the selected track's sources first (T3: T3, T4, T1, T2), as KNOB 3's */
            uint32_t i, rt = 1;
            uint8_t was = song.sel, t1, t2, tlast, te;
            cord_t c = {0};
            song.sel = 2;
            for (i = 0; i < CU_NSRC; i++) {
                c.src = (uint8_t)cu_src_at(i, &c.src_trk);
                rt &= cu_src_of(&c) == i;
            }
            c.src = (uint8_t)cu_src_at(1u, &t1);
            rt &= c.src == CS_LFO;
            (void)cu_src_at(1u + CU_SPT, &t2);
            (void)cu_src_at(NTRK * CU_SPT, &tlast);
            c.src = (uint8_t)cu_src_at(1u + NTRK * CU_SPT, &te);
            song.sel = was;
            bad += check("MODS: KNOB 1's list from the selected track on (T3: T3 LFO first, then T4 .., T2 last; "
                         "ENERGY after the tracks'); every entry round trips",
                         rt && t1 == 2u && t2 == 3u && tlast == 1u && c.src == CS_ENERGY);
        }
        go_title("MODS");
        cord_clear();
        cord_ui_sel = 0;
        turn(EN_K1, 2);
        bad += check("CORDS: KNOB 1 turned opens its list, on the source chosen (T1 ENV)",
                     pop.on == POP_PICK && pop.col == 0u && pick_list(&n, &cur) && n == (int32_t)CU_NSRC && cur == 2 &&
                     str_eq(pick_name(cur, &tr), "ENV") && tr == 0);
        turn(EN_K1 + 2u, 1);
        bad += check("...KNOB 3: the destinations' list instead (T1 PITCH)", pop.on == POP_PICK && pop.col == 2u &&
                     pick_list(&n, &cur) && n == (int32_t)CU_NDST && cur == 1 && pick_name(cur, &tr) && tr == 0);
        turn(EN_K1 + 1u, 1);
        bad += check("...KNOB 2 (the cord): no list", pop.on != POP_PICK);
        pop_close();
    }
    {
        char v[24];
        tessera_param_set(song.sel, TX_MODE, TESS_ENG_TURING);
        help_value(pid_find(PID_TESS(TX_MODE)), v, sizeof v);
        bad += check("the card's value is a name whole: TURING, not the columns' TURIN", str_eq(v, "TURING"));
        if (!str_eq(v, "TURING")) printf("    got: %s\n", v);
        tessera_param_set(song.sel, TX_MODE, TESS_ENG_OFF);
    }
    go_title("LFO");
    fm1_in.buttons |= 1u << panel.btn[B_ARP];
    frame();
    turn(EN_K1, 1);
    bad += check("a Melodee page (LFO, KNOB 1): found by where the value lives (LFO RATE)",
                 help.on && help.pid == PID_TRACK(P_LRATE) && pid_find(help.pid)->help[0]);
    fm1_in.buttons &= ~(1u << panel.btn[B_ARP]);
    frame();
    frame();
    press(B_ARP);
    bad += check("ARP tapped alone still opens its lane", !ui.home && arp_page(ui.page));
    return bad;
}
#endif

static int test_rec(void)
{
    static const uint8_t FAMS[3] = {FAM_GLO, FAM_SEQ, FAM_ARP};   /* (FAM_GLO at power-on: MIXER) */
    int bad = 0;
    uint32_t k;
    for (k = 0; k < 3u; k++) {
        ui_power_on();
        track_select(2);
        open_family(FAMS[k]);
        press(B_REC);
        bad += check(k == 0 ? "REC on TRACKS: arms the selected track without starting PLAY" :
                     k == 1 ? "REC on SEQ: arms the selected track without starting PLAY" : "REC on ARP: arms the selected track without starting PLAY",
                     song.rec == 4u && transport_req == 0u);
        song.playing = 1;
        transport_req = 0;
        press(B_REC);
        bad += check("REC again disarms (the transport runs on)", song.rec == 0u && transport_req == 0u);
        hold(B_REC);
        bad += check("REC held captures (nothing played: nothing), no arming, no dialog", ui.confirm == CF_NONE && song.rec == 0u &&
                     msg_is("NOTHING PLAYED"));
    }
    ui_power_on();
    press(B_REC);
    bad += check("REC on HOME arms without changing the screen or starting PLAY", ui.home && song.rec == 1u && transport_req == 0u);
    /* STEP page: armed + playing -> the keys record live only */
    ui_power_on();
    go_title("NOTES");                        /* (SEQ opens GEN, its MODE, first) */
    bad += check("SEQ opens STEP", cur_page()->scope == SC_STEP);
    press(B_REC);
    song.playing = 1;
    transport_req = 0;
    fm1_in.notes = host_notes = 1u << 7;
    frame();
    fm1_in.notes = 0;
    frame();
    bad += check("STEP, armed and playing: a key does not write the cursor step", !trk[0].step[0].n && ui.cursor == 0);
    song.rec = 0;
    fm1_in.notes = host_notes = 1u << 7;
    frame();
    fm1_in.notes = 0;
    frame();
    bad += check("STEP, not armed: the key writes the cursor step (and moves on)", trk[0].step[0].n == 1 && ui.cursor == 1);
    /* EDIT + REC on NOTES, armed and playing: CLEAR PATTERN? first; OCT+ clears it, REC stays on; EDIT held undoes */
    ui_power_on();
    go_title("NOTES");
    trk[0].step[2] = (step_t){{64}, 1, ST_NOTE, 0, 0, 100};
    song.rec = 1;
    song.playing = 1;
    transport_req = 0;
    btn_down(B_EDIT); frame(); btn_down(B_REC); frame(); btn_up(B_REC); frame(); btn_up(B_EDIT); frame();
    bad += check("EDIT + REC on NOTES: CLEAR PATTERN? first, REC still on, nothing deleted yet",
                 ui.confirm == CF_CLEAR_SEQ && song.rec == 1u && trk[0].step[2].n == 1);
    press(B_OCTUP);
    bad += check("EDIT + REC, OCT+: the pattern cleared, REC still on for a new take",
                 ui.confirm == CF_NONE && !trk[0].step[2].n && song.rec == 1u && msg_is("PATTERN CLEARED"));
    press(B_REC);
    hold(B_EDIT);
    bad += check("EDIT + REC: REC off, then EDIT held undoes the clear (while recording EDIT held erases)",
                 trk[0].step[2].n == 1 && !song.rec);
    press(B_REC);
    btn_down(B_REC); frame(); btn_down(B_EDIT); frame(); btn_up(B_EDIT); frame(); btn_up(B_REC); frame();
    bad += check("REC + EDIT (REC first): the same question, REC's release no tap", ui.confirm == CF_CLEAR_SEQ && song.rec == 1u);
    press(B_OCTDN);
    bad += check("OCT-: nothing cleared", ui.confirm == CF_NONE && trk[0].step[2].n == 1 && song.rec == 1u);
    /* NOTES with REC on: OCT- / OCT+ the keys' octave (as on Stage), not back / enter */
    {
        uint32_t c4 = kb_map(&trk[0], 0);
        song.octave = 0;
        press(B_OCTDN);
        bad += check("NOTES, REC on: OCT- the keys an octave down, NOTES stays", !ui.home && cur_page()->graph == GR_ROLL &&
                     song.octave == -1 && kb_map(&trk[0], 0) + 12u == c4 && msg_is("KEYS OCT -1"));
        press(B_OCTUP);
        press(B_OCTUP);
        bad += check("NOTES, REC on: OCT+ (on release) up again, past 0", !ui.home && song.octave == 1 && msg_is("KEYS OCT +1") &&
                     !pop.on && (oct_leds() & 2u));
        hold(B_OCTUP);
        bad += check("NOTES, REC on: OCT+ held still the pattern's sheet, the octave as it was", pop.on && song.octave == 1);
        press(B_OCTDN);
        song.rec = 0;
        song.octave = 0;
        press(B_OCTDN);
        bad += check("NOTES, REC off: OCT- does nothing (nothing open; HOME goes to Stage), the octave as it was",
                     !ui.home && song.octave == 0);
    }
    song.rec = 0;
    song.playing = 0;
    /* ARP: the arp's notes are recorded, not the key */
    ui_power_on();
    {
        track_t *t = &trk[0];
        uint32_t i, n = 0, notes = 0;
        t->engine = t->eng_req;
        t->p[P_AMODE] = 1;
        t->p[P_AOCT] = 2;
        t->p[P_APROB] = 127;
        song.rec = 1;
        song.playing = 1;
        input_on(t, 60, 100);
        for (i = 0; i < NSTEP; i++)
            n += t->step[i].n;
        bad += check("ARP on: the key held is not recorded", n == 0);
        arp_tick(t, 1);
        for (i = 0; i < NSTEP; i++)
            if (t->step[i].n)
                notes = t->step[i].note[0];
        bad += check("ARP on: the note the arp plays is recorded", notes == 60u);
        t->p[P_AMODE] = 0;
        input_off(t, 60);
    }
    return bad;
}

static uint32_t gated_notes(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++) n += t->v[i].gate != 0;
    return n;
}

static int test_midi(void)
{
    int bad = 0;
    track_t *a, *b;
    ui_power_on();
    song.sel = 2;
    midi_hint = 0;
    midi_event(0x90, 0, 60, 100); midi_event(0x90, 10, 61, 100);
    bad += check("ROUT CH1-4 (default): channel 1 -> part 1, channels 11 and 10 ignored",
                 song.g[G_ROUTE] == 0 && mn_get(0, 60) == 1u && !mn_get(10, 61) && !midi_track(9));
    bad += check("a note into another track tells the UI", midi_hint == 1u);
    frame(); bad += check("MIDI IN -> T1 shown", msg_is("MIDI IN -> T1"));
    song.g[G_ROUTE] = 1;
    midi_event(0x80, 0, 60, 0); midi_event(0x90, 0, 62, 100);
    bad += check("ROUT changes: note-off releases original owner, new note uses selection",
                 !gated_notes(&trk[0]) && mn_get(0, 62) == 3u && midi_track(3) == &trk[2]);
    song.sel = 1; midi_event(0x80, 0, 62, 0);
    bad += check("note-off after selection follows the note-on's track", !mn_get(0, 62));
    midi_event(0x80, 9, 61, 0);
    ui_power_on();
    song.g[G_ROUTE] = 1;
    midi_event(0x90, 0, 60, 100);
    song.sel = 1;
    midi_event(0x90, 0, 60, 100);
    bad += check("same MIDI channel/pitch on a new selected track releases its old owner",
                 !gated_notes(&trk[0]) && gated_notes(&trk[1]) && mn_get(0, 60) == 2u);
    midi_event(0x80, 0, 60, 0);
    midi_event(0x80, 0, 60, 0);
    bad += check("both note-offs after a MIDI ownership change leave neither track held",
                 !gated_notes(&trk[0]) && !gated_notes(&trk[1]) && !mn_get(0, 60));
    ui_power_on();
    song.sel = 2; song.g[G_ROUTE] = 1;
    midi_event(0x90, 0, 61, 100);
    song.g[G_ROUTE] = 0;
    midi_event(0x90, 0, 61, 100);
    midi_event(0x80, 0, 61, 0);
    bad += check("same channel/pitch across a ROUT change cannot leave its previous part held",
                 !gated_notes(&trk[2]) && !gated_notes(&trk[0]) && !mn_get(0, 61));
    {
        uint32_t hold;
        for (hold = 0; hold < 2u; hold++) {
            ui_power_on();
            song.g[G_ROUTE] = 1;
            trk[0].p[P_AMODE] = 1; trk[0].p[P_AHOLD] = (int16_t)hold;
            midi_event(0x90, 0, 60, 100);
            song.sel = 1;
            midi_event(0x90, 0, 60, 100);
            bad += check("MIDI ownership transfer releases old ARP keys and respects explicit HOLD",
                         !trk[0].arp_phys && trk[0].nheld == hold && mn_get(0, 60) == 2u);
        }
    }
    ui_power_on();
    trk[1].p[P_AMODE] = trk[1].p[P_AHOLD] = 1;
    midi_event(0x90, 0, 60, 100);
    midi_event(0x90, 1, 64, 100);
    song.playing = 1;
    {
        uint32_t i, held = 0;
        for (i = 0; i < MQ; i++) midi_in_event(0x643C9909u);
        midi_in_event(0x003C8908u);                      /* note-off lost to a full ring */
        events_block(CTL);
        for (i = 0; i < NTRK * NVOICE; i++) held += trk[i / NVOICE].v[i % NVOICE].gate;
        bad += check("MIDI overflow releases held notes and latched ARP, keeps transport running",
                     !held && !trk[1].nheld && !trk[1].arp_phys && !mn_get(0, 60) &&
                     !mn_get(1, 64) && !midi_in_overflow && mi_r == mi_w && song.playing);
        midi_in_event(0x643D9009u);
        events_block(CTL);
        bad += check("MIDI accepts a fresh note after overflow recovery", mn_get(0, 61) == 1u && gated_notes(&trk[0]));
    }
    {
        const page_t *pg = &PAGES[page_first(FAM_GLO) + 7u + UT_MOVES];
        int16_t *vp;
        const param_desc_t *d = page_desc(pg, 2, &vp);
        char v[8];
        const char *u;
        param_format(d, 1, v, &u);
        bad += check("GLO > MIDI IN K3: ROUT CH1-4 / SEL", str_eq(pg->title, "MIDI IN") && vp == &song.g[G_ROUTE] && str_eq(v, "SEL"));
        param_format(d, 4, v, &u);
        bad += check("GLO > MIDI IN K3: all four ranges exposed", d->max == 4 && str_eq(v, "13-16"));
        pg=&PAGES[page_first(FAM_GLO) + 6u + UT_MOVES];d=page_desc(pg,0,&vp);
#if MELODEE_VOICE_BUDGET
        bad+=check("GLO > SYSTEM K1: device shared BUDGET",d && str_eq(pg->title,"SYSTEM") && str_eq(d->label,"BUDGET") && vp==&settings_budget && pg->id[0]==G_BUDGET);
#else
        bad+=check("GLO > SYSTEM K1: no BUDGET without the shared budget (the plugin)",str_eq(pg->title,"SYSTEM") && pg->id[0]==0xFF);
#endif
        go_title("SYSTEM");
        int16_t budget = settings_budget;
        ui.hot_t = 0; ui.hot_col = 0xFFu;
        turn(EN_K1 + 1u, 1);
        bad += check("SYSTEM's CPU column (fixed range, nothing to set) does not invert when its knob turns",
                     cur_page()->id[1] == G_INFO && !(ui.hot_t && ui.hot_col == 1u));
        turn(EN_K1, 1);
#if MELODEE_VOICE_BUDGET
        bad += check("BUDGET (an editable column on the same page) still inverts", ui.hot_t != 0 && ui.hot_col == 0u);
#endif
        settings_budget = budget;
#if MELODEE_LOOK
        frame();
        bad += check("SYSTEM's KNOB 2 is an empty slot: no label, no value, no frame (the CPU bar is the readout)",
                     !mo_col[1].used && mo_col[0].used && mo_col[2].used && mo_col[3].used);
#endif
    }
    return bad;
}

static int test_save(void)
{
    int bad = 0, ok;
    uint32_t i;
    ui_power_on();
    set_engine_of(&trk[0], 6);                    /* (a general sound) */
    trk[0].p[P_E1] = 5;
    press(B_SAVE);
    bad += check("SAVE opens USER on its slot, no sheet popped up, without writing a slot",
                 !ui.home && cur_page()->graph == GR_USER && !pop.on && !up_used(0));
    press(B_OCTUP);
    bad += check("..OCT+: the slot's sheet, on Save here", pop.on == POP_SHEET && str_eq(pop.rows[pop.sel].label, "Save here"));
    press(B_OCTUP);
    bad += check("..OCT+ again opens NAME (the automatic name), writes nothing yet",
                 name_on() && nm.kind == NK_USER_SAVE && str_eq(nm.s, nm.ph) && nm.cur == nm.len && !up_used(0));
    press(B_OCTUP);
    {
        char nmb[16], au[16];
        up_name(0, nmb);
        up_auto_name(au, trk[0].eng_req, 0);
        bad += check("..OCT+ again stores the edited sound with that name (SAVE, OCT+, OCT+, OCT+)",
                     !name_on() && up_used(0) && up_value(up_rec(0), P_E1) == 5 && ui.act == 0u && str_eq(nmb, au));
    }
    press(B_SAVE);
    bad += check("SAVE again still cycles to PROJECT", cur_page()->graph == GR_SLOTS);
    go_home();
    press(B_SAVE);
    ok = cur_page()->graph == GR_USER && !pop.on;
    press(B_OCTUP);
    bad += check("SAVE from HOME returns directly to USER (OCT+: its sheet, on Save here), even after visiting PROJECT",
                 ok && pop.on == POP_SHEET && str_eq(pop.rows[pop.sel].label, "Save here"));
    press(B_OCTUP);
    bad += check("direct SAVE still asks before overwriting an occupied slot",
                 ui.confirm == CF_OVR_USER && up_value(up_rec(0), P_E1) == 5);
    press(B_OCTDN);
    ui_power_on();
    set_engine_of(&trk[0], 6);
    song.playing = 1;
    project_save(0);
    bad += check("project save while playing: refused, STOP TO SAVE", !project_used(0) && msg_is("STOP TO SAVE"));
    bad += check("user preset save while playing: refused", up_store(0, "X") == 2 && !up_used(0));
    song.playing = 0;
    transport_req = 1;
    project_save(0);
    bad += check("a pending PLAY cannot save a project", !project_used(0) && msg_is("STOP TO SAVE"));
    bad += check("a pending PLAY cannot save a user preset", up_store(0, "X") == 2 && !up_used(0));
    transport_req = 0;
    chain.armed = 1;
    bad += check("a pending SONG cannot save a user preset", up_store(0, "X") == 2 && !up_used(0));
    chain.armed = 0;
    song.playing = 1;
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == GR_SLOTS)
            break;
    ui.home = 0;
    ui.page = (uint8_t)i;
    page_entered();
    ui.msg_t = 0;
    press(B_OCTUP);
    bad += check("PROJECT: OCT+ opens the slot's sheet, saves nothing", pop.on == POP_SHEET && !project_used(0) && !ui.msg_t);
    sheet_do("Save here");
    bad += check("Save here while playing: NAME opens, nothing written", name_on() && nm.kind == NK_PROJ_SAVE && !project_used(0));
    press(B_OCTUP);
    bad += check("..OCT+ while playing: STOP TO SAVE, NAME stays", name_on() && msg_is("STOP TO SAVE") && !project_used(0));
    press(B_OCTDN);
    bad += check("..OCT- cancels, nothing written", !name_on() && !project_used(0));
    stop_transport();
    sheet_do("Save here");
    bad += check("stopped, an empty slot: Save here opens NAME (no name yet: PROJECT A)", name_on() && nm.kind == NK_PROJ_SAVE &&
                 nm.len == 0u && str_eq(nm.ph, "PROJECT A") && !project_used(0));
    press(B_OCTUP);
    bad += check("..OCT+ saves it unnamed, SAVE dropped", !name_on() && project_used(0) && msg_is("SAVED (RAM)") &&
                 ui.act == 0u);
    sheet_do("Save here");
    bad += check("a used slot: the OVERWRITE? dialog", ui.confirm == CF_OVR_PROJ && ui.confirm_trk == 0);
    trk[0].p[P_E1] = 5;
    press(B_OCTDN);
    bad += check("OCT- keeps the slot", ui.confirm == CF_NONE && stored_param(0, 0, P_E1) != 5);
    sheet_do("Save here");
    press(B_OCTUP);
    bad += check("OCT+ (YES): NAME, the slot not written yet", name_on() && stored_param(0, 0, P_E1) != 5);
    press(B_OCTUP);
    bad += check("OCT+ overwrites it", ui.confirm == CF_NONE && !name_on() && stored_param(0, 0, P_E1) == 5);
    song.playing = 1;
    sheet_do("Rename");
    bad += check("PROJECT Rename while playing: NAME opens (no silent exit)", name_on() && nm.kind == NK_PROJ_RENAME);
    press(B_OCTUP);
    bad += check("..OCT+ while playing: STOP TO SAVE, NAME stays", name_on() && msg_is("STOP TO SAVE"));
    press(B_OCTDN);
    stop_transport();
    trk[0].p[P_LEVEL] = 11;
    sheet_do("Load");
    bad += check("Load: the project back", trk[0].p[P_LEVEL] != 11 && trk[0].p[P_LEVEL] == stored_param(0, 0, P_LEVEL) &&
                 msg_is("LOADED") && ui.act == 0u);
    /* user presets */
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].graph == GR_USER)
            break;
    ui.page = (uint8_t)i;
    page_entered();
    up_store(4, "OLD");
    ui.uslot = 4;
    sheet_do("Save here");
    bad += check("USER Save here over a used slot: the OVERWRITE? dialog", ui.confirm == CF_OVR_USER && ui.confirm_trk == 4u);
    press(B_OCTUP);
    bad += check("YES: NAME with the sound's name (not the old slot's)", name_on() && !str_eq(nm.s, "OLD"));
    press(B_OCTUP);
    {
        char nm[16];
        up_name(4, nm);
        bad += check("OCT+ stores the sound there", ui.confirm == CF_NONE && !str_eq(nm, "OLD"));
    }
    song.playing = 1;
    ui.msg_t = 0;
    sheet_do("Erase");
    bad += check("USER Erase while playing: STOP TO SAVE", msg_is("STOP TO SAVE") && up_used(4));
    stop_transport();
    return bad;
}

static void go_title(const char *title)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !str_eq(PAGES[i].title, title); i++)
        ;
    if (i >= NPAGES) i = 0;                       /* (a page this build leaves out: Tessera MIDI's renders) */
    ui.home = 0;
    ui.page = (uint8_t)i;
    page_entered();
}
static uint32_t oct_leds_seen(int all)            /* over 1 s: the OCT LED bits lit at some point (all: throughout) */
{
    uint32_t k, any = 0, every = 3u;
    for (k = 0; k < 64u; k++) {
        frame();
        any |= oct_leds();
        every &= oct_leds();
    }
    return all ? every : any;
}

/* the action pages: the knobs pick, OCT+ does it, OCT- cancels / goes HOME; the LEDs; chords */
static int test_actions(void)
{
    int bad = 0;
    uint32_t i, found = 0;
    track_t *t = &trk[0];
    ui_power_on();
    press(B_OCTUP);
    bad += check("HOME: OCT+ shifts the octave (lit)", song.octave == 1 && oct_leds() == 2u);
    my_steps(t);
    go_title("PATTERN");                          /* (a page off Stage) */
    fm1_in.buttons |= 1u << panel.btn[B_OCTUP];   /* both together (the UPDATE MODE hold): nothing */
    host_pressed |= 1u << panel.btn[B_OCTUP];
    frame();
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTUP]);
    frame();
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    bad += check("OCT- + OCT+ together off Stage: no sheet, no HOME, no octave change", !pop.on && !ui.home && song.octave == 1);
    go_home();
    fm1_in.buttons |= 1u << panel.btn[B_OCTUP];   /* pressed on HOME, let go on PATTERN: the octave, nothing there */
    host_pressed |= 1u << panel.btn[B_OCTUP];
    frame();
    go_title("PATTERN");
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTUP]);
    frame();
    bad += check("a press that began elsewhere does nothing there", !pop.on && song.octave == 2 && !ui.home);
    press(B_OCTDN);
    bad += check("PATTERN: OCT- does nothing (nothing open; HOME goes to Stage), the octave stays",
                 !ui.home && song.octave == 2);
    /* TOOLS is gone: Clear pattern in the pattern's sheet, Init sound in the sound's */
    for (i = 0; i < NPAGES; i++)
        found |= str_eq(PAGES[i].title, "TOOLS");
    bad += check("no TOOLS page", !found);
    my_steps(t);
    go_title("PATTERN");
    press(B_OCTUP);
    bad += check("PATTERN: OCT+ tapped: nothing to enter, no sheet (tessera-notes oct-taps.md)", !pop.on);
    hold(B_OCTUP);
    bad += check("PATTERN: OCT+ held the pattern's sheet (Clear pattern, Clear motion)", pop.on == POP_SHEET &&
                 pop.rows == SHEET_PATTERN && !seq_is_empty(t));
    sheet_do("Clear pattern");
    bad += check("Clear pattern first asks", ui.confirm == CF_CLEAR_SEQ && !seq_is_empty(t));
    press(B_OCTUP);
    bad += check("OCT+ clears the pattern", seq_is_empty(t) && msg_is("PATTERN CLEARED"));
    go_title("EDIT 1");
    t->p[P_E0] = (int16_t)(t->p[P_E0] + 1);
    sheet_do("Init sound");
    bad += check("the sound's sheet: Init sound first asks", ui.confirm == CF_INIT_SOUND);
    press(B_OCTUP);
    bad += check("OCT+: SOUND INIT", msg_is("SOUND INIT"));
    press(B_OCTDN);
    bad += check("OCT- on a sound page: nothing (HOME goes to Stage)", !ui.home && str_eq(cur_page()->title, "EDIT 1"));
    /* the dialogs and the menu */
    open_family(FAM_SEQ);
    my_steps(t);
    confirm_open(CF_CLEAR_SEQ, song.sel);
    frame();
    bad += check("a dialog: OCT+ blinks, OCT- lit", ui.confirm == CF_CLEAR_SEQ && oct_leds_seen(0) == 3u && oct_leds_seen(1) == 1u);
    fm1_in.buttons |= 1u << panel.btn[B_OCTUP];
    host_pressed |= 1u << panel.btn[B_OCTUP];
    frame();
    bad += check("..it answers on release, not on the press", ui.confirm == CF_CLEAR_SEQ && !seq_is_empty(t));
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTUP]);
    frame();
    bad += check("..OCT+ let go: cleared", ui.confirm == CF_NONE && seq_is_empty(t));
    bad += check("back on SEQ (a STEP track's GEN): OCT- dark (no layer: the key grammar's rule 6), OCT+ dark (nothing to "
                 "enter; held: the pattern's sheet), not the octave", str_eq(cur_page()->title, "GEN") && oct_leds() == 0u &&
                 song.octave);
    return bad;
}

static void key_down(uint32_t k);
static void key_up(uint32_t k);
static void btn_down(uint32_t label);
static void btn_up(uint32_t label);
static uint32_t gates(void);
/* MIXER (2.1): one 4-channel mixer, the GLO layer without holding GLO: KNOB k track k's LEVEL, OCT- held its PAN;
 * black keys mute, white keys solo while held, C4 unmutes all; the keys play no notes there; page buttons leave it */
static int test_tracks(void)
{
    int bad = 0, ok;
    track_t before[NTRK];
    uint32_t k;
    ui_power_on_general();                        /* (track 1 on a general engine: ENV is its ADSR) */
    go_title("MIXER");
    memcpy(before, trk, sizeof before);
    turn(EN_PRESET, 1);
    bad += check("MIXER: the PRESETS knob does nothing", trk[0].preset == before[0].preset && !memcmp(trk[0].p, before[0].p, sizeof before[0].p));
    for (k = 0; k < UI_NT; k++) turn(EN_K1 + k, -(int32_t)(k + 1u));   /* (the panel's four: 1..4 with T1 selected) */
    ok = song.sel == 0u;
    for (k = 0; k < UI_NT; k++) ok &= trk[k].p[P_LEVEL] == before[k].p[P_LEVEL] - (int16_t)(k + 1u) && trk[k].p[P_PAN] == before[k].p[P_PAN];
    bad += check("MIXER: KNOB 1..4 are tracks 1..4's LEVEL (the selected track stays)", ok);
    {
        int8_t oct = song.octave;
        btn_down(B_OCTDN); frame();
        turn(EN_K2, 3);
        btn_up(B_OCTDN); frame();
        bad += check("MIXER, OCT- held: KNOB 2 is track 2's PAN; letting OCT- go shifts no octave, stays on MIXER",
                     trk[1].p[P_PAN] == before[1].p[P_PAN] + 3 && trk[1].p[P_LEVEL] == before[1].p[P_LEVEL] - 2 &&
                     song.octave == oct && !ui.home);
    }
    key_down(key_at(1, 0)); frame(); key_up(key_at(1, 0)); frame();
    ok = trk[0].p[P_MUTE] == 1 && !gates();
    key_down(key_at(1, 2)); frame(); key_up(key_at(1, 2)); frame();
    ok &= trk[2].p[P_MUTE] == 1;
    bad += check("MIXER: a black key mutes its track (F#3 track 1, A#3 track 3), no note sounds", ok);
    key_down(key_at(0, 1)); frame();
    ok = track_solo == 2u && !gates();
    key_up(key_at(0, 1)); frame();
    bad += check("MIXER: a white key solos its track while held (G3: track 2)", ok && track_solo == 0u);
    key_down(key_at(0, 4)); frame(); key_up(key_at(0, 4)); frame();
    bad += check("MIXER: C4 unmutes every track", !trk[0].p[P_MUTE] && !trk[2].p[P_MUTE]);
    press(B_ENV); frame();
    ok = !ui.home && cur_page()->fam == FAM_ENV;
    key_down(key_at(0, 0)); frame();
    ok &= gates() && !trk[0].p[P_MUTE];
    key_up(key_at(0, 0)); frame();
    bad += check("MIXER is not modal: ENV leaves it, and the keys play notes again", ok);
    go_title("MIXER");
    turn(EN_ALGO, 1);
    bad += check("ALGORITHM selects the track", song.sel == 1);
    return bad;
}

/* key k of colour black (1) / white (0) at place p (seq.c key_place) */
static uint32_t key_at(int black, uint32_t p)
{
    uint32_t k;
    for (k = 0; k < 27u; k++)
        if (key_black(k) == black && key_place(k) == p)
            return k;
    return 0;
}
static void tap_key(uint32_t k)                   /* a key down for a frame, then up */
{
    fm1_in.notes |= 1u << k;
    host_notes |= 1u << k;
    frame();
    fm1_in.notes &= ~(1u << k);
    frame();
}
static uint32_t lane_steps(const track_t *t, uint32_t l)   /* bit i: lane l strikes at step i (0..31) */
{
    uint32_t i, m = 0;
    for (i = 0; i < 32u; i++)
        m |= ((step_lanes(&t->step[i]) >> l) & 1u) << i;
    return m;
}

static int test_grid(void)
{
    int bad = 0;
    track_t *t = &trk[0];
    uint32_t i, k, leds, ok;
    ui_power_on();
    set_engine_of(t, ENGI_DRUM);
    t->engine = t->eng_req;
    go_title("NOTES");                        /* (SEQ opens GEN, its MODE, first) */
    frame();
    bad += check("SEQ > STEP on a DRUM track is the grid (keys to the UI), GRID in the footer", grid_on() && song.grid == 1u &&
                 cur_page()->scope == SC_STEP);
    bad += check("the lanes: KICK SNARE CLAP HATCL HATOP TOM RIM BELL on GM 36 38 39 42 46 45 37 56",
                 str_eq(drum_lane_name(t, 0), "KICK") && str_eq(drum_lane_name(t, 7), "BELL") && DRUM_LANE_NOTE[3] == 42 &&
                 DRUM_LANE_NOTE[6] == 37 && drum_lane(41) == DV_TOM && drum_lane(49) == DV_BELL && drum_lane(35) == DV_KICK);
    tap_key(key_at(1, 1));
    bad += check("black key 2: lane 2 (SNARE) selected", ui.lane == 1u);
    tap_key(key_at(0, 4));
    bad += check("white key 5: SNARE on step 5, the cursor there", t->step[4].hit == 1u << DV_SNARE && t->step[4].time == ST_NOTE &&
                 !t->step[4].n && ui.cursor == 4u);
    leds = grid_leds();
    bad += check("LEDs: white key 5 lit, black key 2 lit, ACC and the page keys dark (LEN 16)",
                 (leds >> key_at(0, 4) & 1u) && (leds >> key_at(1, 1) & 1u) && !(leds >> key_at(0, 3) & 1u) &&
                 !(leds >> key_at(1, 0) & 1u) && !(leds >> key_at(1, GK_ACC) & 1u) && !(leds >> key_at(1, GK_PGUP) & 1u));
    song.playing = 1;
    t->seq_idx = 4;
    leds = grid_leds();
    ok = !(leds >> key_at(0, 4) & 1u);
    t->seq_idx = 6;
    leds = grid_leds();
    ok &= (leds >> key_at(0, 6) & 1u) && !(leds >> key_at(0, 4) & 1u) == 0u;
    song.playing = 0;
    bad += check("LEDs: the step playing inverted (a hit goes dark, an empty step lights)", ok);
    tap_key(key_at(0, 4));
    bad += check("white key 5 again: off, an empty step (REST)", !t->step[4].hit && t->step[4].time == ST_REST);
    /* ACC held: the white keys set accents, their LEDs show them */
    fm1_in.notes |= 1u << key_at(1, GK_ACC);
    frame();
    tap_key(key_at(0, 0));
    fm1_in.notes |= 1u << key_at(1, GK_ACC);
    leds = grid_leds();
    ok = t->step[0].hit == 1u << DV_SNARE && t->step[0].acc == 1u << DV_SNARE && (leds >> key_at(0, 0) & 1u) &&
         (leds >> key_at(1, GK_ACC) & 1u);
    tap_key(key_at(0, 0));
    fm1_in.notes |= 1u << key_at(1, GK_ACC);
    leds = grid_leds();
    ok &= t->step[0].hit == 1u << DV_SNARE && !t->step[0].acc && !(leds >> key_at(0, 0) & 1u);
    fm1_in.notes = 0;
    frame();
    leds = grid_leds();
    ok &= (leds >> key_at(0, 0) & 1u) != 0u;
    bad += check("ACC held: a tap adds the hit accented, again drops the accent only; the LEDs show accents", ok);
    /* the knobs: STEP LANE HIT ACC */
    turn(EN_K1, 2);
    turn(EN_K2, 1);
    turn(EN_K3, 1);
    ok = ui.cursor == 2u && ui.lane == 2u && t->step[2].hit == 1u << DV_CLAP;
    turn(EN_K4, 1);
    ok &= t->step[2].acc == 1u << DV_CLAP;
    turn(EN_K3, -1);
    ok &= !t->step[2].hit && !t->step[2].acc && t->step[2].time == ST_REST;
    turn(EN_K4, 1);
    ok &= t->step[2].hit == 1u << DV_CLAP && t->step[2].acc == 1u << DV_CLAP;
    bad += check("KNOB 1 STEP, 2 LANE, 3 HIT on / off, 4 ACC (an accent adds the hit)", ok);
    press(B_EDIT);
    bad += check("EDIT: its pages, as every group button (the grid's steps untouched; Clear hit: the hit's sheet)",
                 cur_page()->fam == FAM_EDIT && t->step[2].hit == 1u << DV_CLAP && !grid_on());
    go_title("NOTES");                                /* (back on the grid) */
    frame();
    cursor_set(3); ui.cursor_dir = 1;
    t->step[2] = (step_t){0};
    t->step[2].time = ST_REST;
    /* pages: LEN 32, the page keys */
    t->p[P_SLEN] = 32;
    leds = grid_leds();
    tap_key(key_at(1, GK_PGUP));
    ok = ui.bank == 1u && ui.cursor == 19u && (leds >> key_at(1, GK_PGUP) & 1u) && (leds >> key_at(1, GK_PGDN) & 1u);
    tap_key(key_at(0, 15));
    ok &= t->step[31].hit == 1u << DV_CLAP;
    tap_key(key_at(1, GK_PGDN));
    ok &= ui.bank == 0u && ui.cursor == 15u;
    t->p[P_SLEN] = 12;
    frame();
    tap_key(key_at(0, 13));
    ok &= !t->step[13].hit && !t->step[13].n;
    bad += check("pages: black keys 11 / 10 up / down (the cursor along); past LEN a key does nothing", ok);
    t->p[P_SLEN] = 16;
    /* a step's GM notes on their lanes */
    t->step[8] = (step_t){{41, 49, 36, 0}, 3, ST_NOTE, 0, SF_ACCENT, 96, 0, 0};
    ok = step_lanes(&t->step[8]) == ((1u << DV_TOM) | (1u << DV_BELL) | (1u << DV_KICK)) &&
         step_accents(&t->step[8]) == step_lanes(&t->step[8]);
    grid_hit(t, 8, DV_TOM, 0);
    ok &= t->step[8].n == 1 && t->step[8].note[0] == 49 && t->step[8].hit == 1u << DV_KICK && (t->step[8].flags & SF_ACCENT);
    grid_acc(t, 8, DV_KICK, 0);
    ok &= !t->step[8].acc && !(t->step[8].flags & SF_ACCENT) && t->step[8].n == 1 && (step_lanes(&t->step[8]) >> DV_BELL & 1u);
    grid_acc(t, 8, DV_BELL, 1);
    ok &= !t->step[8].n && t->step[8].hit == ((1u << DV_KICK) | (1u << DV_BELL)) && t->step[8].acc == 1u << DV_BELL;
    bad += check("GM notes on the grid: a low tom / crash on their lanes; an edit makes the lane its hit", ok);
    /* the keys in the audio ISR: on the grid only the lane keys play */
    kb_prev = 0;
    fm1_in.notes = (1u << key_at(0, 3)) | (1u << key_at(1, 3)) | (1u << key_at(1, GK_ACC));
    keyboard_block();
    ok = kb_note[key_at(0, 3)] == KB_SILENT && kb_note[key_at(1, 3)] == 42u && kb_note[key_at(1, GK_ACC)] == KB_SILENT;
    fm1_in.notes = 0;
    keyboard_block();
    bad += check("grid keys in the ISR: white keys and ACC silent, black key 4 plays HAT CL (42)", ok);
    /* live recording on the grid: armed and playing, a lane key records its hit at the play head */
    track_defaults_steps(t);
    song.rec = 1;
    song.playing = 1;
    t->seq_idx = 5;
    t->seq_pos = 0;
    fm1_in.notes = 1u << key_at(1, 4);
    keyboard_block();
    fm1_in.notes = 0;
    keyboard_block();
    ok = t->step[5].hit == 1u << DV_HATO && !t->step[5].n && t->rskip_n == 0u;
    t->seq_pos = step_samples(t, seq_div_samples((uint32_t)t->p[P_SDIV]), 5) - 10u;   /* late: rounds to step 7 */
    fm1_in.notes = 1u << key_at(1, 0);
    keyboard_block();
    ok &= t->step[5].hit == (1u << DV_HATO) && t->step[6].hit == (1u << DV_KICK) && t->rskip_n == 1u && t->rskip_idx == 6;
    rec_hold(t, 7, 16);
    fm1_in.notes = 0;
    keyboard_block();
    ok &= t->step[7].time == ST_REST && !t->rh_n;
    bad += check("REC on the grid: lane keys round to the nearest step, no TIE holds", ok);
    /* live recording elsewhere (HOME): the GM keys; a lane's note a hit, another GM drum a note */
    go_home();
    frame();
    t->seq_idx = 9;
    t->seq_pos = 0;
    fm1_in.notes = (1u << 7) | (1u << 13) | (1u << 6);   /* C 36 KICK, F# 42 HAT CL, E 35 (a kick 2 st down) */
    keyboard_block();
    fm1_in.notes = 0;
    keyboard_block();
    ok = !song.grid && t->step[9].hit == ((1u << DV_KICK) | (1u << DV_HATC)) && t->step[9].n == 1 && t->step[9].note[0] == 35 &&
         step_lanes(&t->step[9]) == ((1u << DV_KICK) | (1u << DV_HATC));
    song.rec = 0;
    song.playing = 0;
    bad += check("REC on HOME: GM keys quantised into the grid (35 a note on the KICK lane)", ok);
    /* a 16-step BEAT as GM notes into the DRUM track: the grid (step_to_grid) */
    demo_pat16(t, DEMO_BEAT);
    ok = t->p[P_SLEN] == 16 && lane_steps(t, DV_KICK) == ((1u << 0) | (1u << 6) | (1u << 8) | (1u << 11)) &&
         lane_steps(t, DV_SNARE) == ((1u << 4) | (1u << 12)) && lane_steps(t, DV_HATO) == 1u << 14 &&
         lane_steps(t, DV_HATC) == 0xA6AEu && t->step[0].acc == 1u << DV_KICK && t->step[4].acc == 1u << DV_SNARE &&
         t->step[1].acc == 0u && t->step[16].time == ST_REST;
    for (i = 0; i < 16u; i++)
        ok &= t->step[i].n == 0u && !(t->step[i].flags & SF_ACCENT);
    bad += check("BEAT's GM notes into a DRUM track: the grid (hits, the accents on 1 5 9 13)", ok);
    go_title("NOTES");                        /* (SEQ opens GEN, its MODE, first) */
    ui.lane = DV_KICK;
    cursor_set(0);
    leds = grid_leds();
    ok = 1;
    for (i = 0; i < 16u; i++)
        ok &= (leds >> key_at(0, i) & 1u) == ((0x0941u >> i) & 1u);
    bad += check("..its KICK lane on the white key LEDs (1 7 9 12)", ok);
    {   /* the sound changes, the grid stays and plays as GM notes on another engine */
        step_t keep[NSTEP];
        memcpy(keep, t->step, sizeof keep);
        go_home();
        turn(EN_PRESET, 1);
        set_engine_of(t, 6);
        t->engine = t->eng_req;
        ok = !memcmp(keep, t->step, sizeof keep) && !grid_on();
        t->seq_hold = 0;
        t->seq_n = 0;
        seq_step(t, &t->step[0], seq_div_samples((uint32_t)t->p[P_SDIV]), 0);
        ok &= t->seq_n == 1u && t->seq_notes[0] == 36u;
        seq_release(t);
        bad += check("a sound load keeps the grid; on TRIO its hits play as their GM notes", ok);
        hold(B_EDIT);                             /* undo the sound loads: DRUM again */
        set_engine_of(t, ENGI_DRUM);
        t->engine = t->eng_req;
    }
    /* the menu: the keys play again */
    go_page(GR_ROLL);
    frame();
    k = song.grid;
    hold(B_HOME);
    frame();
    bad += check("HOME held (the menu): the keys are no longer the grid's", k == 1u && ui.menu && !song.grid);
    menu_close();
    return bad;
}

static int test_screen(void)
{
    int bad = 0;
    ui_power_on();
    ui_say("STOP TO SAVE", "");
    ui.force = 1;
    ui_draw();
    bad += check("a message keeps the header's transport and BPM (drawn right of x 80)", ui.msg_t != 0);
    ui.uboot = 3;
    ui.menu = 1;
    ui.force = 1;
    ui_draw();
    bad += check("UPDATE MODE countdown drawn over the menu", ui.force == 0);
    ui.uboot = 0;
    ui.menu = 0;
    return bad;
}

/* the sound browser (src/browse.c): a category per factory preset, LIST's ALL FAV RECENT and categories, the slots'
 * categories from their names, knob acceleration (as Felucca 1.4), the pending place of a fast turn (loaded when the
 * knob rests, a key is played or the track changes), RECENT, and undo back to the sound before browsing */
static uint32_t find_preset(uint32_t e, const char *name)
{
    uint32_t k;
    for (k = 0; k < ENGINES[e]->npresets; k++)
        if (str_eq(eng_preset(ENGINES[e], k)->name, name))
            return k;
    return 0xFFFFu;
}
static void spin(uint32_t role, int32_t dir, uint32_t n)   /* a fast turn: a detent a frame (16 ms) */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        host_enc[panel.enc[role]] += dir * panel.dir[role];
        frame();
    }
}
static void rest(void)                                     /* the knob left alone for a while */
{
    uint32_t i;
    for (i = 0; i < 10u; i++)
        frame();
}
static int test_browser(void)
{
    int bad = 0, ok = 1;
    uint32_t i, e, k, c, total, all, sum, src, first, want, f1, f2, f3;
    track_t before;
    ui_power_on();
    PREF_BITS &= (uint8_t)~PREF_ACCEL_OFF;
    list_set(LM_ALL);
    for (e = 0; e < NENGINES; e++)
        if (PRESET_CAT[e] && PRESET_CAT[e][0]) {
            ok &= str_len(PRESET_CAT[e]) == ENGINES[e]->npresets;
            for (k = 0; k < ENGINES[e]->npresets && PRESET_CAT[e][k]; k++)
                ok &= (c = preset_cat(e, k)) >= 1u && c < CAT_N && CAT_LETTER[c] == PRESET_CAT[e][k];
        }
    for (i = 0; i < NENG_SHOWN; i++)
        ok &= (PRESET_CAT[eng_vis(i)] && PRESET_CAT[eng_vis(i)][0]) || eng_vis(i) == ENGI_DRUM || eng_vis(i) == 11u;
    bad += check("BROWSE: a category letter for each factory preset of every engine shown", ok);
    bad += check("BROWSE: factory categories (FM6, the kits)",
                 preset_cat(ENGI_FM6, find_preset(ENGI_FM6, "STEEL DRUM")) == CAT_BELL &&
                 preset_cat(ENGI_DRUM, find_preset(ENGI_DRUM, "909 KIT")) == CAT_DRUM);
    bad += check("BROWSE: a slot's category from its name: a factory sound's of its engine, else its words",
                 cat_guess(ENGI_FM6, "SOLID BASS") == preset_cat(ENGI_FM6, find_preset(ENGI_FM6, "SOLID BASS")) &&
                 cat_guess(ENGI_FM6, "E.PIANO 1") == CAT_KEYS && cat_guess(ENGI_FM6, "SYN-BASS 3") == CAT_BASS &&
                 cat_guess(ENGI_FM6, "PLUCKITY") == CAT_PLUCK && cat_guess(ENGI_FM6, "EPIC LEAD") == CAT_LEAD &&
                 cat_guess(ENGI_FM6, "TUBULAR BEL") == CAT_BELL && cat_guess(ENGI_FM6, "STRINGS 9") == CAT_STRING &&
                 cat_guess(ENGI_DRUM, "ANYTHING") == CAT_DRUM && cat_guess(ENGI_FM6, "MY SOUND") == CAT_OTHER);
    preset_all_pos(&all);
    for (i = 0, sum = 0; i < NELEM(CAT_ORDER); i++) {
        list_set(LM_CAT + i);
        preset_pos(&total);
        sum += total;
        ok = total > 0u;
    }
    bad += check("BROWSE: every sound is in exactly one category (their lists add up to ALL)", sum == all && ok);
    set_engine_of(TSEL, 6);
    up_store(6, "MY TRIO");                                 /* (a general user preset: TRIO's, the track's engine) */
    for (i = 0, sum = 0, ok = 1; i < NENG_SHOWN; i++) {
        e = eng_vis(i);
        list_set(LM_ENG + i);
        preset_pos(&total);
        sum += total;
        for (k = 0, want = 0; k < total; k++) {
            src = preset_at(k, &c);
            ok &= src_engine(src, c) == e;
            want += src == e;
        }
        ok &= want == ENGINES[e]->npresets && str_eq(list_name(LM_ENG + i), ENGINES[e]->name);
    }
    list_set(LM_ENG + eng_rank(6));
    preset_pos(&total);
    for (k = 0, c = 0; k < total; k++)
        c |= preset_at(k, &first) == USER_GENERAL && first == 6u;
    bad += check("BROWSE: an engine's LIST has its sounds alone, every factory one, its user presets too; together ALL",
                 ok && sum == all + 1u && c);
    up_put(6, 0);
    list_set(LM_ENG + eng_rank(ENGI_ORACLE));
    set_engine_of(&trk[1], ENGI_DRUM);
    list_trk[1] = 0;
    bad += check("LIST: a track without its own after an engine's was picked browses its own engine's (RAM only)",
                 trk_list(1) == LM_ENG + eng_rank(ENGI_DRUM) && list_eng && !list_lcat && !favorites.filter);
    list_set(LM_ALL);
    bad += check("LIST: ALL again forgets the engine", !list_eng && trk_list(0) == LM_ALL);
    set_engine_of(TSEL, 6);                                /* (a general sound) */
    up_store(5, "SUB BASS 2");
    list_set(LM_CAT);                                      /* BASS */
    preset_pos(&total);
    for (i = 0, ok = 0; i < total; i++)
        ok |= preset_at(i, &k) == USER_GENERAL && k == 5u;
    bad += check("BROWSE: a user preset joins the category of its name", ok);
    up_put(5, 0);

    go_page(GR_BROWSE);
    list_set(LM_ALL);
    for (i = 0; i < LM_N + 2u; i++)
        turn(EN_K1, 1);
    bad += check("LIST (KNOB 1): ALL FAV RECENT, the categories, the engines, stopping at the last (DRUM)",
                 list_mode() == LM_N - 1u && str_eq(list_name(list_mode()), "DRUM") &&
                 str_eq(list_name(LM_ENG - 1u), "OTHER") && str_eq(list_name(LM_ENG), "FM6"));
    for (i = 0; i < LM_N; i++)
        turn(EN_K1, -1);
    turn(EN_K1, 1);
    turn(EN_K1, 1);
    turn(EN_K1, 1);
    bad += check("LIST: a category is kept with the settings in its byte, FAV stays favorites.filter",
                 list_mode() == LM_CAT && list_lcat == CAT_BASS && !favorites.filter && !list_recent);
    turn(EN_K2, 1);
    cur_entry(&src, &k);
    bad += check("LIST BASS: KNOB 2 loads the next bass", entry_cat(src, k) == CAT_BASS);

    PREF_BITS &= (uint8_t)~PREF_ACCEL_OFF;
    memset(ui.enc_t, 0, sizeof ui.enc_t);
    fm1_ms = 100000u;
    ok = accel_by(EN_K1, 1, 8u, &f1) == 1 && !f1;
    fm1_ms += 10u; ok &= accel_by(EN_K1, 1, 8u, &f2) == 1 && f2;
    fm1_ms += 10u; ok &= accel_by(EN_K1, 1, 8u, 0) == 1;
    fm1_ms += 10u; ok &= accel_by(EN_K1, 1, 8u, 0) == 8;
    fm1_ms += 20u; ok &= accel_by(EN_K1, 1, 8u, 0) == 5;
    fm1_ms += 30u; ok &= accel_by(EN_K1, 1, 8u, 0) == 3;
    fm1_ms += 50u; ok &= accel_by(EN_K1, 1, 8u, 0) == 1;
    fm1_ms += 6u; ok &= accel_by(EN_K1, 3, 8u, 0) == 24;
    fm1_ms += 6u; ok &= accel_by(EN_K1, 1, 3u, 0) == 3;
    fm1_ms += 6u; ok &= accel_by(EN_K1, 1, 16u, 0) == 16;
    fm1_ms += 20u; ok &= accel_by(EN_K1, 1, 16u, 0) == 10;
    fm1_ms += 6u; ok &= accel_by(EN_K1, -1, 8u, &f3) == -1 && !f3;
    fm1_ms += 300u; ok &= accel_by(EN_K1, -1, 8u, &f1) == -1 && !f1;
    bad += check("ACCEL: a step a detent until the 4th quick one, then x3 under 45 ms, x5 under 25, x8 under 12 (capped, "
                 "doubled over 8); a reversal and a pause start over", ok);
    ok = 1;
    for (i = 0; i < 3u; i++) {
        fm1_ms += 30u; ok &= accel_by(EN_K3, 1, 8u, 0) == 1;
    }
    fm1_ms += 300u; ok &= accel_by(EN_K3, 1, 8u, 0) == 1;
    fm1_ms += 30u; ok &= accel_by(EN_K3, 1, 8u, 0) == 1;
    bad += check("ACCEL: three quick clicks, a pause, another: one step each", ok);
    ok = accel(EN_K2, 5, 20) == 5 && desc_range(&(param_desc_t){"X", F_ENUM, 0, 99, 0, 0, 0}) == 0;
    PREF_BITS |= PREF_ACCEL_OFF;
    fm1_ms += 6u; ok &= accel_by(EN_K1, -1, 8u, 0) == -1;
    fm1_ms += 6u; ok &= accel_by(EN_K1, -1, 8u, &f1) == -1 && !f1;
    PREF_BITS &= (uint8_t)~PREF_ACCEL_OFF;
    bad += check("ACCEL: narrow values and lists of names keep a step a detent; MENU KNOB ACCEL OFF: always", ok);

    ui_power_on();                                       /* the browser's keys: OCT- back, OCT+ keep, both to Stage */
    PREF_BITS |= PREF_ACCEL_OFF;
    list_set(LM_ALL);
    set_engine_of(TSEL, ENGI_FM6);
    apply_preset_to(TSEL, 3);
    fm1_ms += 1000u;
    go_page(GR_BROWSE);
    first = list_cur(&total);
    press(B_OCTDN);
    bad += check("BROWSER: OCT- without a load goes to Stage, the sound as it was", ui.home && list_cur(&total) == first);
    go_page(GR_BROWSE);
    turn(EN_K2, 1);
    turn(EN_K2, 1);
    ok = list_cur(&total) == first + 2u;
    press(B_OCTDN);
    bad += check("BROWSER: KNOB 2 browses; OCT- goes back to the sound from before it, to Stage",
                 ok && ui.home && list_cur(&total) == first);
    go_page(GR_BROWSE);
    turn(EN_K2, 1);
    press(B_OCTUP);
    bad += check("BROWSER: OCT+ keeps the sound, to Stage", ui.home && list_cur(&total) == first + 1u);

    go_title("VOICE");                                   /* VOICE's Sound row: PRESETS in place, back to VOICE */
    frame();
    {
        char lb[16], v[16], tag[6], nm[16];
        uint16_t vc;
        uint32_t voice = ui.page;
        lst.row = 0;
        frame();
        list_cap(list_at(list_on(), 0), lb, v, &vc);
        cur_entry(&src, &k);
        entry_label(src, k, tag, nm);
        bad += check("VOICE: its first row is the track's sound, with a '>' (PRESETS behind it)",
                     list_on() && str_eq(lb, "Sound") && str_eq(v, nm) && list_text(0, lb, v, &vc));
        first = list_cur(&total);
        press(B_OCTUP);
        ok = !ui.home && cur_page()->graph == GR_BROWSE && drill_to == 3u;
        turn(EN_K2, 1);
        turn(EN_K2, 1);
        ok &= list_cur(&total) == first + 2u;
        press(B_OCTDN);
        bad += check("VOICE Sound > PRESETS: OCT- (BACK) leaves the sound as it was, back to VOICE's list on its row",
                     ok && !ui.home && ui.page == voice && list_on() && lst.row == 0u && list_cur(&total) == first &&
                     !drill_to);
        press(B_OCTUP);
        turn(EN_K2, 1);
        press(B_OCTUP);
        bad += check("VOICE Sound > PRESETS: OCT+ (OK) keeps the sound picked, back to VOICE",
                     !ui.home && ui.page == voice && lst.row == 0u && list_cur(&total) == first + 1u);
        turn(EN_K2, 1);
        bad += check("VOICE Sound: KNOB 2 browses as the PRESETS knob does", list_cur(&total) == first + 2u);
        press(B_OCTUP);
        turn(EN_SELECT, 1);
        bad += check("VOICE Sound > PRESETS: left another way (SELECT), the way back is forgotten",
                     !drill_to && cur_page()->graph != GR_BROWSE);
    }
    PREF_BITS &= (uint8_t)~PREF_ACCEL_OFF;

    ui_power_on();
    PREF_BITS &= (uint8_t)~PREF_ACCEL_OFF;
    list_set(LM_ALL);
    recent_n = 0;
    set_engine_of(TSEL, ENGI_FM6);
    my_steps(TSEL);
    ui.home = 1;
    fm1_ms += 1000u;
    rest();
    before = *TSEL;
    first = list_cur(&total);
    spin(EN_PRESET, 1, 12);
    want = preset_pos(&total);                             /* (the steps per detent grow with the list's length) */
    bad += check("BROWSE: a fast turn loads its first detent only, the list moves on faster than a step a detent",
                 browse_pending() && want > first + 12u && list_cur(&total) == first + 1u &&
                 !memcmp(TSEL->step, before.step, sizeof before.step));
    e = browse_shown(&k);
    bad += check("BROWSE: HOME's footer and the PRESETS page show the pending sound",
                 e == preset_at(want, &c) && k == c);
    rest();
    bad += check("BROWSE: it loads when the knob rests (120 ms)", !brw.on && list_cur(&total) == want &&
                 !memcmp(TSEL->step, before.step, sizeof before.step));
    undo_swap();
    bad += check("BROWSE: EDIT held (undo) brings back the sound from before browsing",
                 TSEL->eng_req == before.eng_req && TSEL->preset == before.preset && list_cur(&total) == first);
    undo_swap();
    spin(EN_PRESET, 1, 6);
    want = preset_pos(&total);
    fm1_in.notes |= 1u << 3; host_notes |= 1u << 3; frame();
    fm1_in.notes &= ~(1u << 3); frame();
    bad += check("BROWSE: a key played while browsing loads the pending sound at once", !brw.on && list_cur(&total) == want);
    rest();
    spin(EN_PRESET, -1, 6);
    want = preset_pos(&total);
    turn(EN_ALGO, 1);
    bad += check("BROWSE: changing the track loads the pending sound into the track it was meant for",
                 song.sel == 1u && !brw.on && (song.sel = 0, list_cur(&total) == want));
    rest();
    list_set(LM_RECENT);
    preset_pos(&total);
    cur_entry(&src, &k);
    bad += check("RECENT: the sounds browsed, newest first", total >= 3u && preset_at(0, &c) == src && c == k);
    e = recent[0];
    turn(EN_PRESET, 1);
    bad += check("RECENT: browsing it loads the next one and keeps the order", recent[0] == e && preset_pos(&total) == 1u);

    ui_power_on();                                         /* LIST is each track's (upstream Melodee 38aa10b, a user's
                                                            * report: a brass track, then a bass one; PRESETS on the brass
                                                            * track loaded a bass) */
    PREF_BITS |= PREF_ACCEL_OFF;
    go_page(GR_BROWSE);
    list_set(list_cat(CAT_KEYS));
    turn(EN_K2, 1);
    cur_entry(&src, &k);
    ok = entry_cat(src, k) == CAT_KEYS;
    track_select(1);
    list_set(list_cat(CAT_BASS));
    turn(EN_K2, 1);
    cur_entry(&src, &k);
    ok &= song.sel == 1u && entry_cat(src, k) == CAT_BASS;
    track_select(0);
    go_home();
    turn(EN_PRESET, 1);
    cur_entry(&src, &k);
    bad += check("LIST is each track's: PRESETS on the keys track loads keys after the bass track picked BASS",
                 ok && song.sel == 0u && list_mode() == list_cat(CAT_KEYS) && entry_cat(src, k) == CAT_KEYS);
    track_select(1);
    bad += check("LIST: the bass track keeps BASS", list_mode() == list_cat(CAT_BASS));
    track_select(0);
    list_forget();                                         /* (a project loaded) */
    turn(EN_PRESET, 1);
    cur_entry(&src, &k);
    bad += check("LIST: a track without one browses the category of its sound, not the last one picked",
                 list_lcat == CAT_BASS && list_mode() == list_cat(CAT_KEYS) && entry_cat(src, k) == CAT_KEYS);
    track_select(1);
    project_new_blank();
    bad += check("LIST: a new project forgets the tracks' LISTs", !list_trk[0] && !list_trk[1]);
    PREF_BITS &= (uint8_t)~PREF_ACCEL_OFF;
    list_set(LM_ALL);
    return bad;
}

static int test_favorites(void)
{
    int bad = 0;
    uint32_t total, pos;
    track_t before;
    ui_power_on();
    set_engine_of(TSEL,ENGI_FM6);
    my_steps(TSEL);
    TSEL->p[P_AMODE] = 2;
    go_page(GR_BROWSE);
    before = *TSEL;
    turn(EN_K3, 1);
    turn(EN_K1, 1);
    pos = preset_pos(&total);
    bad += check("FAV and LIST mark/filter the current sound without loading or touching its steps",
                 preset_favorite() && favorites.filter && total == 1 && pos == 0 &&
                 !memcmp(TSEL, &before, sizeof before));
    bad += check("one favorite occupies one display row, without repeated copies",
                 preset_visible(pos, total, 0) == 0 && preset_visible(pos, total, 1) == total);
    select_engine(ENGI_DRUM);
    before = *TSEL;
    turn(EN_K3, 1);
    bad += check("a DRUM sound can be a favorite on any track", preset_favorite() &&
                 favorite_has(ENGI_DRUM, 0) && !memcmp(TSEL, &before, sizeof before));
    turn(EN_PRESET, 1);
    bad += check("filtered browsing crosses DRUM and synth sounds while retaining the track's pattern and ARP",
                 TSEL->eng_req == ENGI_FM6 && preset_favorite() && !memcmp(TSEL->step, before.step, sizeof before.step) &&
                 TSEL->p[P_AMODE] == 2);
    turn(EN_K3, -1);
    pos = preset_pos(&total);
    bad += check("unmarking the current sound leaves it loaded even when outside the filtered list",
                 !preset_favorite() && total == 1 && pos == total && TSEL->eng_req == ENGI_FM6);
    turn(EN_PRESET, -1);
    bad += check("browsing from a nonfavorite selects the last favorite", TSEL->eng_req == ENGI_DRUM);
    turn(EN_K3, -1);
    before = *TSEL;
    turn(EN_PRESET, 1);
    bad += check("empty favorites explains LIST ALL and retains the current sound and steps",
                 msg_is("NO FAVORITES") && !memcmp(TSEL, &before, sizeof before));
    turn(EN_K1, -1);
    preset_pos(&total);
    bad += check("LIST ALL restores the full browser without an implicit load", !favorites.filter && total > 1 &&
                 !memcmp(TSEL, &before, sizeof before));
    up_store(31, "Favorite");
    up_load(31);
    turn(EN_K3, 1);
    bad += check("user slot 32 has its own favorite reference", favorite_has(USER_GENERAL, 31) && preset_favorite());
    up_store(31, "Renamed");
    bad += check("overwriting or renaming a user slot retains its star", favorite_has(USER_GENERAL, 31));
    up_put(31, 0);
    bad += check("successful erasure removes the user slot star and source label",
                 !favorite_has(USER_GENERAL, 31) && !up_used(31) && !TSEL->user);
    up_store(31, "New sound");
    bad += check("reusing the erased slot does not restore its old star", !favorite_has(USER_GENERAL, 31));
    return bad;
}

static int test_display_preferences(void)
{
    int bad = 0;
    track_t sounds[NTRK];
    uint16_t before[240 * 240];
    ui_power_on();
    memcpy(sounds, trk, sizeof sounds);
    hold(B_HOME);
    ui.menu_sel = MI_COLOR;
    ui.force = 1; ui_draw();
    memcpy(before, host_screen, sizeof before);
    settings.palette = 0; palette_set(0);
    press(B_OCTUP);
    bad += check("COLOR OCT+ previews the next palette (CONTRAST) without closing the menu",
                 settings.palette == 1 && T_BG == UI_PALETTES[1].bg && ui.menu == 1 && !song.octave &&
                 memcmp(before, host_screen, sizeof before) && !memcmp(sounds, trk, sizeof sounds));
    turn(EN_K2, 1);
    bad += check("COLOR KNOB 2 steps on to SMALTI",
                 settings.palette == 2 && settings.palette == UI_DEFAULT_INDEX);
    bad += check("..its sheet open (Mono: the swatches below the row)", menu_cols == 1);
    press(B_OCTDN);
    bad += check("OCT- folds the sheet first, the menu stays", ui.menu == 1 && !menu_cols);
    press(B_OCTDN);
    bad += check("OCT- leaves display preferences without changing musical state",
                 !ui.menu && settings.palette == UI_DEFAULT_INDEX && !memcmp(sounds, trk, sizeof sounds));
    hold(B_HOME);
    {
        int ok = ui.menu == 1 && ui.menu_sel == MI_COLOR && !menu_cols;   /* HOME held: the list, not the sheet */
        turn(EN_K2, 1); turn(EN_K2, -1);
        ok &= menu_cols == 1 && settings.palette == UI_DEFAULT_INDEX;
        turn(EN_K1, 1);
        ok &= !menu_cols && ui.menu_sel != MI_COLOR;
        bad += check("HOME held: the list first; KNOB 2 on COLOR opens its sheet, KNOB 1 off the row folds it (beta3)", ok);
        press(B_OCTDN);
    }
    return bad;
}

static int test_information(void)
{
    uint16_t header[240 * H_HEAD], battery[240 * H_HEAD];
    track_t sounds[NTRK];
    int bad = 0, quiet = 1;
    uint32_t x, y;
    ui_power_on();
    memcpy(sounds, trk, sizeof sounds);
    hold(B_HOME);
    ui.menu_sel = MI_ABOUT;
    press(B_OCTUP);
    ui_draw();
    bad += check("ABOUT opens one document with scrollable license text and credits", ui.menu == 2 && !ui.menu_scroll && menu_scroll_max() > MENU_DOC_H);
    for (y = 28; y < 102; y++)                          /* (the QR at the top right, by the name) */
        for (x = 158; x < 232; x++)
            if (x < 166 || x >= 224 || y < 36 || y >= 94)
                quiet &= host_screen[y * 240 + x] == swap16(UI_QR_LIGHT);
    bad += check("ABOUT QR keeps its complete white quiet zone", quiet);
    memcpy(header, host_screen, sizeof header);
    turn(EN_PRESET, 3);
    ui_draw();
    bad += check("PRESETS scrolls ABOUT with its header fixed",
                 ui.menu == 2 && ui.menu_scroll > 0 && !memcmp(header, host_screen, sizeof header));
    turn(EN_PRESET, 12);
    ui_draw();
    bad += check("PRESETS continues from ABOUT into CREDITS without changing pages",
                 ui.menu == 2 && ui.menu_scroll > 192 && !memcmp(header, host_screen, sizeof header));
    uint16_t position = ui.menu_scroll;
    press(B_OCTUP);
    bad += check("OCT+ does not switch pages or alter the octave in the document",
                 ui.menu == 2 && ui.menu_scroll == position && song.octave == 0);
    turn(EN_PRESET, 10000);
    turn(EN_PRESET, 10000);
    ui_draw();
    bad += check("the continuous document stops at its final credit",
                 ui.menu == 2 && ui.menu_scroll == menu_scroll_max());
    turn(EN_PRESET, -10000);
    bad += check("scrolling back through CREDITS returns to ABOUT's top", ui.menu == 2 && !ui.menu_scroll);
    press(B_OCTDN);
    bad += check("OCT- returns to the menu without changing sounds or patterns",
                 ui.menu == 1 && !memcmp(sounds, trk, sizeof sounds));
    press(B_OCTUP);
    bad += check("reopening ABOUT starts the continuous document at the top", ui.menu == 2 && !ui.menu_scroll);
    {                                                   /* a crash's record (the crash screen's, kept over its restart) */
        char b[48];
        int32_t plain = menu_scroll_max();
        uint32_t p;
        for (p = 0; p < NPAGES && strcmp(PAGES[p].title, "MODS"); p++)
            ;
        crash_where(b, 0, 7, p, 812345);
        bad += check("a crash's where: the page and the main loop's breadcrumb, the seconds since the start",
                     !strcmp(b, "UI MODS 7, 812 S IN"));
        crash_where(b, 1, 3, p, 59000);
        bad += check("..or the audio interrupt", !strcmp(b, "IN AUDIO, 59 S IN"));
        fm1_crash.magic = FM1_CRASH_MAGIC;
        fm1_crash.vec = 3; fm1_crash.pc = 0x0201A2B4u; fm1_crash.rets = 0x02003C10u;
        fm1_crash.emu = 0x10u; fm1_crash.dbg = 0x200u; fm1_crash.uptime_ms = 812345;
        melodee_dbg.crash_magic = DBG_CRASH_MAGIC;
        melodee_dbg.crash_audio = 0; melodee_dbg.crash_stage = 7; melodee_dbg.crash_page = p;
        ui.force = 1;
        ui_draw();
        bad += check("ABOUT after a crash: LAST CRASH with its numbers and where, before the credits",
                     ui.menu == 2 && menu_scroll_max() >= plain + 4 * 18);
        fm1_crash.magic = 0;
        melodee_dbg.crash_magic = 0;
        bad += check("..none recorded: not there", menu_scroll_max() == plain);
    }
    menu_close();
    ui.msg_t = 0;
    usb.config = 1; usb.suspended = 0;
    song.batt_raw = 530;
    ui.force = 1; draw_head(); ui.force = 0;
    memcpy(battery, host_screen, sizeof battery);
    uint32_t signature = ui.head_sig;
    for (x = 0; x < 4; x++) { fm1_ms += 600; draw_head(); }
    bad += check("USB power shows a steady bolt inside the battery without animation",
                 batt_shown() == 4 && ui.head_sig == signature && !memcmp(battery, host_screen, sizeof battery) &&
                 host_screen[6 * 240 + 217] != 0 && host_screen[9 * 240 + 225] != 0);
    usb.suspended = 1;
    draw_head();
    bad += check("USB suspension restores the battery outline and measured level",
                 batt_shown() == 0 && ui.head_sig != signature && host_screen[6 * 240 + 217] != 0);
    usb.config = 0; usb.suspended = 0;
    song.batt_raw = 531; int levels = batt_shown() == 1;
    song.batt_raw = 561; levels &= batt_shown() == 2;
    song.batt_raw = 591; levels &= batt_shown() == 3;
    bad += check("battery operation retains all three ADC level thresholds", levels);
    return bad;
}

/* MONO is grayscale on every screen: every page of every engine, HOME, the menu, ABOUT, the dialogs */
static int screen_gray(void)
{
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);
        if ((c >> 11) != (c & 31u) || ((c >> 5) & 63u) != (c >> 11) * 2u)
            return 0;
    }
    return 1;
}
static int test_mono_screens(void)
{
    int bad = 0, ok = 1;
    uint32_t e, i, n = 0;
    for (e = 0; e < NENGINES; e++) {
        if (!eng_ok(e))
            continue;                               /* (DIGITAL, retired: never a track's) */
        for (i = 0; i < NPAGES; i++) {
            ui_power_on(); set_engine_of(TSEL, e); song.playing = 1; song.rec = 1;
            ui.home = 0; ui.page = (uint8_t)i; page_entered();
            if (!page_visible(i)) continue;
            screen_clear();
            ui.force = 1; ui_draw();
            ok &= screen_gray();
            n++;
        }
        ui_power_on(); set_engine_of(TSEL, e); go_home();
        ui.force = 1; ui_draw(); ok &= screen_gray();
    }
    for (i = 0; i < 4u; i++) {
        ui_power_on(); song.rec = 3;
        if (i < 2u) { ui.menu = (uint8_t)(i + 1u); ui.menu_scroll = 300; }
        else if (i == 2u) ui.confirm = CF_OVR_PROJ;
        else ui.uboot = 2;
        ui.force = 1; ui_draw(); ok &= screen_gray();
    }
    bad += check("MONO: every pixel of every page, HOME, menu, ABOUT, dialog and countdown is gray", ok && n > 170u);
    for (e = 0; e < NPALETTES; e++) {               /* the other palettes are not gray: the check sees colour */
        ui_power_on(); palette_set(e); ui.force = 1; ui_draw();
        ok = screen_gray();
        if (e == UI_GRAY_INDEX ? !ok : ok) bad += check("palette colour shows on HOME", 0);
    }
    palette_set(UI_GRAY_INDEX);
    return bad;
}

/* ROLL: the rolling digits of the four cards and the header BPM (ui_draw.c roll_*). The GLOBAL page: BPM (also
 * in the header), SWG, CLK (a name), TUNE (signed). A roll frame differs from the static render only inside the
 * value strip, its last frame is the static render; unchanged digits stay; the direction follows the sign; a
 * change mid-roll retargets; a fast turn, another shape, a page / track / palette change and ui.force snap. */
static uint16_t roll_shot[240 * 240];
static void roll_settle_on(const char *page)       /* that page, nothing rolling, no knob hot */
{
    uint32_t k;
    go_title(page);
    ui.hot_t = 0; ui.bpm_t = 0;
    for (k = 0; k < 12u; k++) frame();
}
static void roll_settle(void) { roll_settle_on("SYSTEM"); }   /* (TUNE on KNOB 4) */
/* host_screen against roll_shot: the pixels that differ inside the box (in = 1) or outside it */
static uint32_t roll_diff(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int in)
{
    uint32_t n = 0;
    int32_t x, y;
    for (y = 0; y < 240; y++)
        for (x = 0; x < 240; x++) {
            int inside = x >= x0 && x < x1 && y >= y0 && y < y1;
            if (inside == in && host_screen[y * 240 + x] != roll_shot[y * 240 + x]) n++;
        }
    return n;
}
/* the mean row (x16) of the ink (not the card surface) in columns x0..x1-1, rows y0..y1-1 of a screen */
static int32_t roll_ink_row(const uint16_t *s, int32_t x0, int32_t x1, int32_t y0, int32_t y1)
{
    int32_t x, y, n = 0, sum = 0;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            if (s[y * 240 + x] != swap16(T_BG) && s[y * 240 + x] != swap16(T_LIFT)) {
                n++;                                      /* (a ring's ground, plain or lifted while its knob turns) */
                sum += y * 16;
            }
    return n ? sum / n : -1;
}
static int roll_static_now(void)                  /* the screen is the static render (a forced redraw changes nothing) */
{
    memcpy(roll_shot, host_screen, sizeof roll_shot);
    ui.force = 1;
    ui_draw();
    return roll_diff(0, 0, 0, 0, 0) == 0;
}
/* the pages' knobs are rings (ui_pages.c): column c's cell, its value's row, where its value starts (centred) */
#define RX(c) (1 + 60 * (int32_t)(c))
#define VY (PV_RING_Y + 55)
#define STRIP(c) RX(c), VY, RX(c) + 58, VY + ROLL_H
static int32_t ring_vx(uint32_t c)
{
    int16_t *vp;
    char v[16];
    const char *u;
    const param_desc_t *d = page_desc(cur_page(), c, &vp);
    int32_t uw;
    param_format(d, *vp, v, &u);
    if (str_eq(u, d->label)) u = "";
    uw = u[0] ? text_w(&AF_X, u) + 2 : 0;
    return RX(c) + 29 - (text_w(&AF_M, v) + uw) / 2;
}
static int test_roll(void)
{
    int bad = 0, ok;
    uint32_t k, n, e, id;
    int32_t up, down, st;
    static const struct { const char *a, *b; int d; } DIRS[] = {
        {"120", "121", 1}, {"121", "120", -1}, {"129", "130", 1}, {"-12", "-13", -1}, {"-13", "-12", 1}, {"+5", "+6", 1},
        {"1.25", "1.30", 1}, {"0.9", "0.8", -1}, {"9", "10", 0}, {"0", "-1", 0}, {"+5", "-5", 0}, {"C3", "C4", 0},
        {"1/4", "1/8", 0}, {"OFF", "ON", 0}, {"2X", "4X", 0}, {"120", "120", 0}, {"123456", "123457", 1},
        {"1234567", "1234568", 0}, {"12%", "13%", 0}};

    ok = 1;
    for (k = 0; k < sizeof DIRS / sizeof DIRS[0]; k++)
        if (roll_dir(DIRS[k].a, DIRS[k].b) != DIRS[k].d) { printf("  roll_dir %s -> %s\n", DIRS[k].a, DIRS[k].b); ok = 0; }
    bad += check("roll: numbers of one shape roll by the sign of the change; names, length, sign changes snap", ok);
    ok = 1;                                         /* every page of every engine: names never roll, numbers do */
    n = 0;
    for (e = 0; e < NENGINES; e++)
        for (id = 0; id < NPAGES && eng_ok(e); id++) {
            uint32_t c;
            ui_power_on(); set_engine_of(TSEL, e);
            ui.home = 0; ui.page = (uint8_t)id; page_entered();
            if (!page_visible(id) || PAGES[id].graph == GR_MOD) continue;
            ui.force = 1; ui_draw();
            for (c = 0; c < 4u; c++) {
                int16_t *vp;
                const param_desc_t *d = PAGES[id].scope == SC_GLOBAL || PAGES[id].scope == SC_TRACK ||
                                        PAGES[id].scope == SC_ENGINE ? page_desc(cur_page(), c, &vp) : 0;
                int32_t v, v0;
                if (!d || !d->label || d->label[0] == '-' || ((act_cols() >> c) & 1u)) continue;
                v0 = *vp;
                for (v = d->min; v < d->max && v - d->min < 40; v++) {
                    *vp = (int16_t)v; ui.frame += ROLL_SNAP; draw_columns();
                    *vp = (int16_t)(v + 1); ui.frame += ROLL_SNAP; draw_columns();
                    if (ui.roll[c].from[0] && (d->fmt == F_ENUM || d->fmt == F_NOTE || d->fmt == F_ONOFF)) {
                        printf("  %s/%s %s: %s rolls\n", ENGINES[e]->name, PAGES[id].title, d->label, ui.roll[c].from);
                        ok = 0;
                    }
                    n += ui.roll[c].from[0] != 0;
                }
                *vp = (int16_t)v0;
            }
        }
    ok &= n > 500u;
    bad += check("roll: every page and engine: a name (enum, even ALG 1..8, note, ON/OFF) snaps, numbers roll", ok);

    /* TUNE 0 -> 1 (card 4): a roll of ROLL_FRAMES frames, the last one the static render */
    ui_power_on(); roll_settle();
    turn(EN_K4, 1);
    ok = song.g[G_TUNE] == 1 && str_eq(ui.roll[3].from, "0") && ui.roll[3].dir == 1;
    for (n = 1; ui.roll[3].from[0] && n < 20u; n++) frame();
    ok &= n == ROLL_FRAMES;
    bad += check("roll: a card's value rolls for 9 frames (TUNE 0 -> 1), the value itself at once", ok);
    bad += check("roll: the roll's last frame is pixel-identical to the static render", roll_static_now());

    /* mid-roll: only the value strip differs from the static render */
    ui_power_on(); roll_settle();
    turn(EN_K4, 1); frame(); frame(); frame();
    memcpy(roll_shot, host_screen, sizeof roll_shot);
    ui.force = 1; ui_draw();                       /* (snaps: the static render) */
    ok = roll_diff(STRIP(3), 0) == 0 && roll_diff(STRIP(3), 1) > 20u && !ui.roll[3].from[0];
    bad += check("roll: a mid-roll frame differs from the static render inside the value strip only", ok);

    /* BPM 120 -> 121 (SEQ > TEMPO KNOB 1): the header rolls, the digits 1 and 2 stay; the BPM card too (no unit:
     * the label says BPM: set in M, it rolls like any number) */
    ui_power_on(); roll_settle_on("TEMPO");
    turn(EN_K1, 1);
    ok = song.g[G_BPM] == 121 && str_eq(ui.roll[ROLL_BPM].from, "120") && ui.roll[ROLL_BPM].dir == 1 &&
         str_eq(ui.roll[0].from, "120") && ui.roll[0].dir == 1;
    frame(); frame();
    memcpy(roll_shot, host_screen, sizeof roll_shot);
    ui.force = 1; ui_draw();
    n = roll_diff(BPM_X, 0, BPM_X + BPM_W, H_HEAD, 1);
    ok &= n > 20u && roll_diff(BPM_X, 0, BPM_X + BPM_W, H_HEAD, 0) == roll_diff(STRIP(0), 1);   /* (+ the card's strip) */
    ok &= roll_diff(BPM_X, 0, BPM_X + text_w(&AF_S, "12"), H_HEAD, 1) == 0;
    ok &= roll_diff(ring_vx(0), VY, ring_vx(0) + text_w(&AF_M, "12"), VY + ROLL_H, 1) == 0;
    /* TUNE 10 -> 11 on a card: the 1 stays */
    ui_power_on(); song.g[G_TUNE] = 10; roll_settle();
    turn(EN_K4, 1); frame(); frame();
    memcpy(roll_shot, host_screen, sizeof roll_shot);
    ui.force = 1; ui_draw();
    ok &= song.g[G_TUNE] == 11 && roll_diff(STRIP(3), 1) > 20u && roll_diff(STRIP(3), 0) == 0;
    ok &= roll_diff(ring_vx(3), VY, ring_vx(3) + text_w(&AF_M, "1"), VY + ROLL_H, 1) == 0;
    bad += check("roll: header BPM 120 -> 121 and a card 10 -> 11: only the strip changes, unchanged digits stay put", ok);

    /* the direction: 5 -> 6 and -5 -> -6 at frame 4: the new digit comes from below (up) / above (down) */
    ui_power_on(); song.g[G_TUNE] = 5; roll_settle();
    st = roll_ink_row(host_screen, ring_vx(3), ring_vx(3) + 11, VY, VY + ROLL_H);
    turn(EN_K4, 1); frame(); frame(); frame();
    up = roll_ink_row(host_screen, ring_vx(3), ring_vx(3) + 11, VY, VY + ROLL_H);
    ok = ui.roll[3].dir == 1;
    ui_power_on(); song.g[G_TUNE] = 7; roll_settle();
    turn(EN_K4, -1); frame(); frame(); frame();
    down = roll_ink_row(host_screen, ring_vx(3), ring_vx(3) + 11, VY, VY + ROLL_H);
    ok &= ui.roll[3].dir == -1 && st > 0 && up > st + 16 && down < st - 16;
    ui_power_on(); song.g[G_TUNE] = -5; roll_settle();
    turn(EN_K4, -1);
    ok &= song.g[G_TUNE] == -6 && str_eq(ui.roll[3].from, "-5") && ui.roll[3].dir == -1;
    bad += check("roll: an increase rolls up, a decrease down (-5 -> -6 is down)", ok);

    /* retarget: a change mid-roll restarts from the value it was going to; a fast turn snaps */
    ui_power_on(); song.g[G_TUNE] = 1; roll_settle();
    turn(EN_K4, 1); frame(); frame(); frame();
    turn(EN_K4, 1);
    ok = song.g[G_TUNE] == 3 && str_eq(ui.roll[3].from, "2") && (uint8_t)(ui.frame - ui.roll[3].t0) == 0;
    for (n = 1; ui.roll[3].from[0] && n < 20u; n++) frame();
    ok &= n == ROLL_FRAMES && roll_static_now();
    bad += check("roll: a change mid-roll retargets (from the last value, restarted) and ends static", ok);
    ui_power_on(); song.g[G_TUNE] = 1; roll_settle();
    turn(EN_K4, 1); turn(EN_K4, 1);
    ok = song.g[G_TUNE] == 3 && !ui.roll[3].from[0] && roll_static_now();
    bad += check("roll: a change within 40 ms of the last one snaps (a fast turn)", ok);
    /* the header BPM snapping (a fast turn mid-roll, 99 -> 100): the new value drawn that frame, no roll frame left */
    ui_power_on(); roll_settle_on("TEMPO");
    turn(EN_K1, 1); frame(); turn(EN_K1, 1);
    ok = song.g[G_BPM] == 122 && !ui.roll[ROLL_BPM].from[0] && roll_static_now();
    for (k = 0; k < 6u; k++) turn(EN_K1, 1);
    ok &= song.g[G_BPM] == 128 && roll_static_now();
    ui_power_on(); song.g[G_BPM] = 99; roll_settle_on("TEMPO");
    turn(EN_K1, 1);
    ok &= song.g[G_BPM] == 100 && !ui.roll[ROLL_BPM].from[0] && roll_static_now();
    bad += check("roll: the header BPM snapping (a fast turn, 99 -> 100) shows the new value at once", ok);

    /* snaps: another shape, a name, the page, the track, the palette, ui.force */
    ui_power_on(); roll_settle();
    turn(EN_K4, -1);
    ok = song.g[G_TUNE] == -1 && !ui.roll[3].from[0] && roll_static_now();
    for (k = 0; k < 5u; k++) frame();
    go_title("MIDI IN");
    for (k = 0; k < 12u; k++) frame();
    turn(EN_K4, 1);
    ok &= song.g[G_CLOCK] != 0 && !ui.roll[3].from[0] && roll_static_now();
    bad += check("roll: a sign / length change (0 -> -1) and a name (CLK) snap", ok);
    ok = 1;
    for (k = 0; k < 5u; k++) {
        ui_power_on(); roll_settle();
        turn(EN_K4, 1);
        ok &= ui.roll[3].from[0] != 0;
        if (k == 0) go_title("MIDI IN");
        else if (k == 1) turn(EN_ALGO, 1);
        else if (k == 2) { settings.palette = 1; palette_set(1); }          /* (no ui.force) */
        else if (k == 3) set_engine_of(TSEL, eng_step(TSEL->eng_req, 1));   /* (no ui.force) */
        else ui.force = 1;
        frame();
        ok &= !ui.roll[3].from[0] && !ui.roll[ROLL_BPM].from[0];
    }
    ui_power_on(); roll_settle_on("TEMPO");
    turn(EN_K1, 1);
    ok &= ui.roll[ROLL_BPM].from[0] != 0;
    ui.force = 1; frame();
    ok &= !ui.roll[ROLL_BPM].from[0];
    bad += check("roll: a page, track, palette or engine change and ui.force snap", ok);
    palette_set(UI_GRAY_INDEX);

    /* MONO: every roll frame is gray */
    ui_power_on(); roll_settle();
    ok = 1;
    song.g[G_BPM] += 9;                                  /* (the header rolls too) */
    turn(EN_K4, -1);
    for (k = 0; k < ROLL_FRAMES; k++) { ok &= screen_gray(); frame(); }
    bad += check("roll: MONO roll frames are gray", ok);
    ui_power_on();
    return bad;
}

static void screen_save(const char *dir, const char *name)
{
    char path[512];
    uint32_t i;
    FILE *f;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) return;
    ui.msg_t = 0; ui.hot_t = 0; ui.force = 1;
    ui_draw();
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(host_screen[i]);           /* canvas stores panel-order RGB565 */
        uint8_t b[3] = {(uint8_t)((c >> 11) * 255u / 31u), (uint8_t)(((c >> 5) & 63u) * 255u / 63u), (uint8_t)((c & 31u) * 255u / 31u)};
        fwrite(b, 1, 3, f);
    }
    fclose(f);
}
static void chain_screens(const char *dir)
{
    uint32_t k;
    ui_power_on();
    go_page(GR_SONG);
    screen_save(dir, "song-empty");
    for (k = 0; k < 2u; k++) { my_steps(&trk[0]); project_save(k); }
    chain_config.count = 3;
    chain_config.row[0] = (chain_row_t){0, 2};
    chain_config.row[1] = (chain_row_t){1, 4};
    chain_config.row[2] = (chain_row_t){0, 1};
    ui.song_row = 1;
    screen_save(dir, "song-ready");
    chain_prepare(); events_block(32);
    screen_save(dir, "song-playing");
    seq_stop();
}

/* PATTERNS and SONG (ui_patterns.c): a row's letter is its set of patterns; a pattern's bars follow LEN and DIV */
/* NOTES / the drum grid (ui_popup.c step_enter): OCT+ on a note / hit its sheet, on an empty place NOTHING THERE
 * (Enter opens, never makes: Theo 2026-11-10); OCT+ held: the pattern's sheet */
static int test_step_sheets(void)
{
    int bad = 0;
    track_t *t;
    ui_power_on();
    t = TSEL;
    track_defaults_steps(t);
    t->p[P_SLEN] = 16;
    go_title("NOTES"); cursor_set(4); frame();
    last_note = 62;
    ui.msg_t = 0;
    press(B_OCTUP);
    bad += check("NOTES: OCT+ on an empty step places nothing, no sheet: NOTHING THERE", !t->step[4].n && !pop.on &&
                 song.octave == 0 && msg_is("NOTHING THERE") && !ui.home);
    turn(EN_K2, 1);
    bad += check("..KNOB 2 places the note", t->step[4].n == 1u);
    press(B_OCTUP);
    bad += check("..OCT+ on the note: its sheet (Length, Velocity, Chance, Condition, .., Delete note)", pop.on == POP_SHEET &&
                 pop.rows == SHEET_NOTE && !memcmp(pop.title, "Note ", 5));
    turn(EN_K2, 1);
    bad += check("..KNOB 2 on Length snaps to 1.25 steps", notes_selected(t)<RECORD_MAX && recording[notes_selected(t)].duration*(1u<<REC_EXP(recording[notes_selected(t)]))==5u*RECORD_UNIT/4u && pop.on == POP_SHEET);
    turn(EN_K1, 1); turn(EN_K1, 1); turn(EN_K2, -10);
    bad += check("..Chance: 90 %", step_chance(&t->step[4]) == 90u);
    turn(EN_K1, 1);
    bad += check("..then Condition (Off)", !strcmp(pop.rows[pop.sel].label, "Condition") && !step_cond(&t->step[4]));
    turn(EN_K1, 1); turn(EN_K1, 1); turn(EN_K1, 1); turn(EN_K2, 1); turn(EN_K2, 1); turn(EN_K2, 1); turn(EN_K2, -1);
    bad += check("..Accumulate: +2 a pass, the step's", !strcmp(pop.rows[pop.sel].label, "Accumulate") &&
                 step_climb(&t->step[4]) == 2);
    for (int k = 0; k < 6; k++) turn(EN_K1, 1);
    frame();
    bad += check("..the eleventh row (Delete note) scrolls the sheet two rows", pop.on == POP_SHEET && pop.sel == 10u &&
                 pop.first == 2u);
    for (int k = 0; k < 10; k++) turn(EN_K1, -1);
    frame();
    bad += check("..and back to the top", pop.sel == 0u && pop.first == 0u);
    sheet_do("Slide");
    bad += check("..Slide: on, the sheet closed", (t->step[4].flags & SF_SLIDE) && !pop.on);
    sheet_do("Delete note");
    bad += check("..Delete note: gone", !step_on(&t->step[4]));
    ui.msg_t = 0;
    hold(B_OCTUP);
    bad += check("NOTES: OCT+ held: the pattern's sheet, named once the hold is past (PATTERN SHEET)",
                 pop.on == POP_SHEET && pop.rows == SHEET_PATTERN && msg_is("PATTERN SHEET"));
    sheet_do("Accum mode");
    bad += check("..Accum mode: OCT+ steps WRAP to PING", tessera.acc_mode[trk_index(t)] == TESS_ACC_PING && !pop.on);
    hold(B_OCTUP);
    sheet_do("Accum limit");                            /* (OCT+: 7 to 8) */
    hold(B_OCTUP);
    for (int k = 0; k < 16 && strcmp(pop.rows[pop.sel].label, "Accum limit"); k++) turn(EN_K1, 1);
    turn(EN_K2, -1); turn(EN_K2, -1); turn(EN_K2, -1); turn(EN_K2, -1);
    bad += check("..Accum limit: 8 then KNOB 2 down to 4, the track's", tessera.acc_limit[trk_index(t)] == 4u);
    press(B_OCTDN);
    ui_power_on();
    track_select(3); frame();                           /* T4 DRUM: the grid */
    t = TSEL;
    track_defaults_steps(t);
    go_title("NOTES"); cursor_set(2); ui.lane = 1; frame();
    ui.msg_t = 0;
    press(B_OCTUP);
    bad += check("drum grid: OCT+ on an empty place sets nothing, no sheet: NOTHING THERE", grid_on() &&
                 !((step_lanes(&seq_steps(t)[2]) >> 1) & 1u) && !pop.on && msg_is("NOTHING THERE"));
    turn(EN_K1 + 2u, 1);
    bad += check("..KNOB 3 sets the lane's hit", (step_lanes(&seq_steps(t)[2]) >> 1) & 1u);
    press(B_OCTUP);
    bad += check("..OCT+ on the hit: its sheet (Accent, Chance, Clear hit)", pop.on == POP_SHEET && pop.rows == SHEET_HIT);
    press(B_OCTUP);                                     /* (Accent: on) */
    bad += check("..Accent on", (step_accents(&seq_steps(t)[2]) >> 1) & 1u);
    sheet_do("Clear hit");
    bad += check("..Clear hit: the lane empty there", !((step_lanes(&seq_steps(t)[2]) >> 1) & 1u));
    return bad;
}

/* PATTERNS: OCT- clears what is queued first, then goes to Stage */
/* DIR (seq_dir.c): each direction's order over passes of 5 steps, the pass by time, RAND / DRUNK replayed from PLAY,
 * a new DIR on from the step playing, a song position, NUDGE's next step, saved with the pattern */
static uint32_t dir_run(uint32_t d, uint32_t n, uint8_t *idx, uint32_t *pass)
{
    track_t *t = &trk[0];
    uint32_t i, period;
    stop_transport();
    tessera_param_set(0, TX_SEQ_DIR, (int32_t)d);
    seq_start();
    events_block(32);
    period = seq_div_samples((uint32_t)t->p[P_SDIV]);
    for (i = 0; i < n; i++) {
        if (i) units_block(period);
        idx[i] = (uint8_t)t->seq_idx;
        if (pass) pass[i] = t->seq_pass;
    }
    return period;
}
static int test_step_dir(void)
{
    static const uint8_t WANT[4][12] = {{0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1}, {4, 3, 2, 1, 0, 4, 3, 2, 1, 0, 4, 3},
                                        {0, 1, 2, 3, 4, 3, 2, 1, 0, 1, 2, 3}, {0, 4, 1, 3, 2, 0, 4, 1, 3, 2, 0, 4}};
    track_t *t = &trk[0];
    uint8_t got[24], again[24];
    uint32_t pass[12], i, d, period;
    int bad = 0, ok;
    ui_power_on();
    track_defaults_steps(t);
    t->p[P_SLEN] = 5;
    for (i = 0; i < 5u; i++) t->step[i] = (step_t){{(uint8_t)(60u + i)}, 1, ST_NOTE, 0, 0, 96};
    bad += check("DIR: FWD by default, the pattern's sheet has Direction",
                 tessera_param_get(0, TX_SEQ_DIR) == SEQ_FWD && pid_find(PID_TESS(TX_SEQ_DIR)));
    for (d = 0; d < 4u; d++) {
        dir_run(d, 12, got, pass);
        ok = !memcmp(got, WANT[d], 12);
        for (i = 0; i < 12u; i++) ok &= pass[i] == i / 5u;
        bad += check(d == 0 ? "DIR FWD: 1 2 3 4 5, a pass every 5 steps" : d == 1 ? "DIR BACK: 5 4 3 2 1, a pass every 5 steps" :
                     d == 2 ? "DIR PEND: there and back, the ends once; the pass by time" :
                              "DIR FOLD: 1 5 2 4 3, from the ends inwards, a pass every 5 steps", ok);
    }
    dir_run(SEQ_RAND, 24, got, 0);
    dir_run(SEQ_RAND, 24, again, 0);
    ok = !memcmp(got, again, 24);
    for (i = 1; i < 24u; i++) ok &= got[i] < 5u;
    for (i = 1, d = 0; i < 24u; i++) d |= 1u << got[i];
    bad += check("DIR RAND: any step, the same again after PLAY", ok && d == 0x1Fu);
    dir_run(SEQ_DRUNK, 24, got, 0);
    dir_run(SEQ_DRUNK, 24, again, 0);
    ok = !memcmp(got, again, 24);
    for (i = 1; i < 24u; i++) ok &= (got[i] + 1u) % 5u == got[i - 1] || (got[i - 1] + 1u) % 5u == got[i];
    bad += check("DIR DRUNK: a step on or back each time, the same again after PLAY", ok);
    period = dir_run(SEQ_FWD, 3, got, 0);
    tessera_param_set(0, TX_SEQ_DIR, SEQ_BACK);
    units_block(period);
    ok = t->seq_idx == 1u;
    units_block(period);
    ok &= t->seq_idx == 0u;
    units_block(period);
    ok &= t->seq_idx == 4u && t->seq_pass == 1u;
    bad += check("DIR FWD -> BACK on step 3: on from it (2, 1, 5), the pass on time", ok);
    stop_transport();
    tessera_param_set(0, TX_SEQ_DIR, SEQ_PEND);
    seq_dir_seek(t, 5, 7);
    ok = t->seq_idx == 1u && SEQ_D(t).slot == 2u && SEQ_D(t).back;
    seq_dir_seek(t, 5, 4);
    ok &= t->seq_idx == 4u && SEQ_D(t).back;
    tessera_param_set(0, TX_SEQ_DIR, SEQ_FOLD);
    seq_dir_seek(t, 5, 6);
    ok &= t->seq_idx == 4u && SEQ_D(t).slot == 1u;
    bad += check("DIR: a song position lands where the direction plays", ok);
    t->step[3].sub = 0;
    step_set_nudge(&t->step[3], -8);
    dir_run(SEQ_BACK, 1, got, 0);
    ok = seq_dir_next(t, 5) == 3u;
    t->step[3].sub = 0;
    bad += check("DIR BACK: the next step (a TIE, NUDGE early) is the one before", ok);
    stop_transport();
    tessera_param_set(0, TX_SEQ_DIR, SEQ_FOLD);
    project_save(1);
    tessera_param_set(0, TX_SEQ_DIR, SEQ_FWD);
    project_load(1);
    ok = tessera_param_get(0, TX_SEQ_DIR) == SEQ_FOLD;
    tessera_param_set(0, TX_SEQ_DIR, SEQ_FWD);
    project_save(1);
    project_load(1);
    ok &= tessera_param_get(0, TX_SEQ_DIR) == SEQ_FWD;
    bad += check("DIR: saved with the pattern (part 40 only when one is not FWD)", ok);
    {   /* the pattern sheet's Direction row: a mod moving DIR shows the pattern's and the one playing */
        cord_t c = {(uint8_t)CS_OFF, 0, (uint8_t)CD_SEQ_DIR, 0, 0, 40};   /* (a fixed +40 %: two values on) */
        char v[20];
        song.sel = 0;
        cord_clear();
        nt_dir_v(v);
        ok = str_eq(v, "FWD");
        cord_set(0, &c);
        nt_dir_v(v);
        ok &= str_eq(v, "FWD>PEND");
        cord_clear();
        bad += check("DIR row: FWD; a mod moving it, FWD>PEND (the pattern's, the one playing)", ok);
    }
    return bad;
}
/* HOLD mods: a source sampled on the first step of each bar of the destination's track, held between; saved */
static int test_mod_hold(void)
{
    track_t *t = &trk[0];
    cord_t c = {0};
    uint32_t i, period, spb, ok = 1;
    int bad = 0;
    int16_t v[3];
    ui_power_on();
    cord_clear();
    tessera_param_set(0, TX_MACRO1, 20);
    c.src = CS_MACRO1; c.dst = CD_LEVEL; c.dst_trk = 0; c.amount = 50; c.uni = CU_HOLD;
    cord_set(0, &c);
    seq_start();
    events_block(32);
    period = seq_div_samples((uint32_t)t->p[P_SDIV]);
    spb = tess_steps_per_bar(t);
    v[0] = cord_hval[0];
    tessera_param_set(0, TX_MACRO1, 80);
    for (i = 1; i < spb; i++) { units_block(period); ok &= cord_hval[0] == v[0]; }
    units_block(period);
    v[1] = cord_hval[0];
    bad += check("HOLD: MACRO 1 held through the bar, sampled again on the next bar's first step", ok && v[1] > v[0]);
    stop_transport();
    project_save(1);
    cord_clear();
    project_load(1);
    v[2] = (int16_t)cord_get(0)->uni;
    bad += check("HOLD: saved with the project (part 41)", v[2] == CU_HOLD && cord_hold_mask() == 1u);
    cord_hold_clk_set(0, 3u);                           /* (G2: clocked by T3's notes, saved apart) */
    project_save(1);
    cord_clear();
    project_load(1);
    bad += check("HOLD on T3's notes: saved with the project (part 46)", cord_get(0)->uni == CU_HOLD && cord_hold_clk(0) == 3u);
    go_page(GR_CORDS);
    cord_ui_sel = 0;
    frame();
    fm1_ms += 3000u; host_ticks += 3000000u;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    host_pressed |= 1u << panel.btn[B_OCTDN];
    frame();
    turn(EN_K1, 1);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    bad += check("..OCT- held + KNOB 1: T4's notes, the source kept, no Back", cord_hold_clk(0) == 4u &&
                 cord_get(0)->src == CS_MACRO1 && cur_page()->graph == GR_CORDS);
    cord_clear();
    project_save(1);
    project_load(1);
    bad += check("..none: no HOLD after a load", !cord_hold_mask());
    tessera_param_set(0, TX_MACRO1, 0);
    return bad;
}
static int test_patterns_queue(void)
{
    int bad = 0;
    ui_power_on();
    song.playing = 1;
    go_title("PATTERNS"); frame();
    turn(EN_K1, 1);
    bad += check("PATTERNS playing: KNOB 1 queues track 1's next pattern", trk[0].pattern_next == 1u);
    press(B_OCTDN);
    bad += check("..OCT-: the queue cleared, PATTERNS stays", trk[0].pattern_next == 0xFFu && !ui.home &&
                 msg_is("QUEUE CLEARED"));
    press(B_OCTDN);
    bad += check("..OCT- again: nothing (PATTERNS stays; HOME goes to Stage)", !ui.home && str_eq(cur_page()->title, "PATTERNS"));
    stop_transport();
    return bad;
}

/* Init sound: the engine's INIT (FM6: INIT VOICE after F24, dry); the browser's ENGINE knob loads it, its INIT first
 * in the list. SCALES: no picker over its own list. PATTERNS: OCT+ the pattern's sheet; Copy to (the first empty
 * place, any knob moves it, OCT+ copies, over a pattern in use the question first, OCT- leaves); Delete pattern */
static int test_init_scales_patterns(void)
{
    int bad = 0, ok;
    uint32_t i, b, first;
    char nm[16];
    track_t *t;
    ui_power_on();
    set_engine_of(TSEL, ENGI_FM6);
    ok = TSEL->preset == 0u;
    TSEL->p[P_E0] = 5;
    sound_init_of(TSEL, ENGI_FM6);
    fm6_name(nm, fm6_patch[song.sel]);
    for (i = 0; i < 4u; i++)
        ok &= !TSEL->p[P_RESERVED33 + i];
    bad += check("INIT: FM6's: INIT VOICE (after F24), the DX7 init voice, dry", ok && TSEL->preset == FM6_NFAC &&
                 str_eq(nm, "INIT VOICE") && !TSEL->p[P_E0]);
    set_engine_of(TSEL, ENGI_FM6);
    hold(B_OCTUP);
    sheet_do("Init sound");
    press(B_OCTUP);
    bad += check("INIT: the sound's sheet: Init sound, asked, FM6's INIT VOICE", TSEL->preset == FM6_NFAC &&
                 msg_is("SOUND INIT"));
    go_page(GR_BROWSE); frame();
    list_set(LM_ALL);
    turn(EN_K4, -1);
    bad += check("INIT: the browser's ENGINE knob: DRUM (FM6 first, it last), its first kit", TSEL->eng_req == ENGI_DRUM &&
                 !TSEL->preset);
    turn(EN_K4, 1);
    bad += check("..again: FM6, its INIT VOICE", TSEL->eng_req == ENGI_FM6 && TSEL->preset == FM6_NFAC);
    turn(EN_K2, 1);
    ok = TSEL->eng_req == ENGI_FM6 && !TSEL->preset;
    turn(EN_K2, -1);
    bad += check("..INIT VOICE first in FM6's sounds: KNOB 2 on, F1; back: INIT VOICE", ok && TSEL->eng_req == ENGI_FM6 &&
                 TSEL->preset == FM6_NFAC);
    turn(EN_K2, -1);
    bad += check("..back again: off FM6's sounds", TSEL->eng_req != ENGI_FM6);

    ui_power_on();
    go_title("SCALES"); frame();
    turn(EN_K2, 1);
    ok = pop.on != POP_PICK;
    turn(EN_K3, 1);
    bad += check("SCALES: KNOB 2 (the scale) and KNOB 3 turning: no picker over the list", ok && pop.on != POP_PICK);

    ui_power_on();
    stop_transport();
    go_title("PATTERNS"); frame();
    t = TSEL;
    my_steps(t);
    hold(B_OCTUP);
    bad += check("PATTERNS: OCT+ held: the pattern's sheet (Copy to, Delete pattern)", pop.on == POP_SHEET &&
                 pop.rows == SHEET_PATTERNS);
    for (first = 1; first < NPAT && !pattern_empty(song.sel, first); first++)
        ;
    sheet_do("Copy to\x85");
    bad += check("..Copy to: the pattern, the first empty place", ptc_on() && ui.ptc_src == t->pattern &&
                 ui.ptc_dst == first && first < NPAT);
    turn(EN_K3, 1);
    ok = ui.ptc_dst == first + 1u && t->pattern == 0u;
    turn(EN_K1, -1);
    bad += check("..any knob moves the place (no pattern switched)", ok && ui.ptc_dst == first && t->pattern == 0u);
    hold(B_OCTUP);
    bad += check("..OCT+ held: no sheet while copying", pop.on != POP_SHEET);
    ok = 1;
    for (i = 0; i < NSTEP; i++)
        ok &= !memcmp(&pattern_at(song.sel, first)->step[i], &t->step[i], sizeof t->step[i]);
    bad += check("..OCT+ copies it there, Copy to ends", ok && !ptc_on() && msg_is("PATTERN COPIED") &&
                 !pattern_empty(song.sel, first));
    sheet_do("Copy to\x85");
    b = ui.ptc_dst;
    turn(EN_K1, -10);
    ok = b != first && ui.ptc_dst == first;
    press(B_OCTUP);
    bad += check("..over a pattern in use: the question first", ok && ui.confirm == CF_PASTE_PAT && ptc_on());
    press(B_OCTUP);
    bad += check("..yes: copied", !ui.confirm && !ptc_on() && msg_is("PATTERN COPIED"));
    sheet_do("Copy to\x85");
    press(B_OCTDN);
    bad += check("..OCT- leaves Copy to, PATTERNS stays", !ptc_on() && !ui.home && str_eq(cur_page()->title, "PATTERNS"));
    sheet_do("Delete pattern");
    bad += check("..Delete pattern asks", ui.confirm == CF_DEL_PAT && !seq_is_empty(t));
    press(B_OCTUP);
    bad += check("..yes: the pattern empty", seq_is_empty(t) && pattern_empty(song.sel, t->pattern) &&
                 msg_is("PATTERN DELETED"));
    undo_step(0);
    ok = !seq_is_empty(t);
    undo_step(1);
    bad += check("..EDIT held undoes it, EDIT + OCT+ redoes it", ok && seq_is_empty(t));
    sheet_do("Delete pattern");
    ok = !ui.confirm && msg_is("NOTHING THERE");
    sheet_do("Copy to\x85");
    bad += check("..an empty pattern: nothing to delete, nothing to copy", ok && !ptc_on() && msg_is("NOTHING TO COPY"));
    return bad;
}

#if 0   /* Tessera: MOD hidden (ui.c page_visible), its routes mods (test_mods_page) */
/* MOD as rows: KNOB 2 the route, KNOB 1 its source (its picker), KNOB 3 its destination, KNOB 4 its amount */
static int test_mod_rows(void)
{
    int bad = 0;
    ui_power_on();
    go_title("MOD"); frame();
    turn(EN_K2, 1);
    bad += check("MOD: KNOB 2 the route (2)", mod_ui_slot == 1u);
    turn(EN_K1, 1);
    bad += check("..KNOB 1 its source (LFO), its picker under KNOB 1", TSEL->p[P_M2SRC] == MS_LFO && pop.on == POP_PICK &&
                 pop.col == 0u && !TSEL->p[P_M1SRC]);
    turn(EN_K3, 2);
    bad += check("..KNOB 3 its destination", TSEL->p[P_M2DST] == 2 && !TSEL->p[P_M1DST]);
    turn(EN_K4, 5);
    bad += check("..KNOB 4 its amount", TSEL->p[P_M2AMT] > 0 && !TSEL->p[P_M1AMT]);
    return bad;
}
#endif

/* ENV / LFO on the engines with envelopes and LFOs of their own (ui.c native_titles): their pages, the track's ADSR
 * and ENV DEST hidden; LFO goes on to the track LFO. OCT- on a sound page: Stage; on SCALES: SCL */
static int test_native_env_lfo(void)
{
    int bad = 0, o;
    uint32_t i, found = 0;
    ui_power_on();
    set_engine_of(TSEL, ENGI_FM6);
    open_family(FAM_ENV);
    bad += check("ENV on FM6: the operator's EG", str_eq(cur_page()->title, "EG RATE"));
    for (i = 0; i < NPAGES; i++)
        found |= PAGES[i].fam == FAM_ENV && page_visible(i);
    bad += check("..the track's ADSR and ENV DEST hidden", !found);
    turn(EN_SELECT, 1);
    o = str_eq(cur_page()->title, "EG LVL") && cur_fam() == FAM_ENV;
    turn(EN_SELECT, 1);
    o &= str_eq(cur_page()->title, "PITCH EG");
    turn(EN_SELECT, 1);
    o &= str_eq(cur_page()->title, "PITCH LV");
    turn(EN_SELECT, 1);
    o &= str_eq(cur_page()->title, "PITCH LV") && cur_fam() == FAM_ENV;
    turn(EN_SELECT, -1);
    bad += check("..SELECT turns ENV's pages only (EG RATE, EG LVL, PITCH EG, PITCH LV, stops), ENV lit, never EDIT's",
                 o && str_eq(cur_page()->title, "PITCH EG") && cur_fam() == FAM_ENV);
    ui.fam_last[FAM_EDIT] = 0; go_home();         /* (from EDIT's first: SELECT stops at the last) */
    open_family(FAM_EDIT);
    for (i = 0; i < 12u && !str_eq(cur_page()->title, "EG RATE"); i++) turn(EN_SELECT, 1);
    turn(EN_SELECT, 1);
    bad += check("..from EDIT its EG pages are EDIT's: on to SCALE, EDIT lit",
                 str_eq(cur_page()->title, "EG LVL") && cur_fam() == FAM_EDIT &&
                 (turn(EN_SELECT, 1), str_eq(cur_page()->title, "SCALE")) && cur_fam() == FAM_EDIT);
    ui.fam_last[FAM_LFO] = 0;
    open_family(FAM_LFO);
    bad += check("LFO on FM6: MODS first, as on any engine", str_eq(cur_page()->title, "MODS"));
    for (i = 0; i < 8u && !str_eq(cur_page()->title, "FM LFO"); i++) open_family(FAM_LFO);
    bad += check("..its own LFO after the family's pages (after LFO DEST), then round to MODS",
                 str_eq(cur_page()->title, "FM LFO") && i == 6u && (open_family(FAM_LFO), str_eq(cur_page()->title, "MODS")));
    for (i = 0; i < 8u && !str_eq(cur_page()->title, "FM LFO"); i++) open_family(FAM_LFO);
    turn(EN_SELECT, 1);
    bad += check("..SELECT from FM LFO: stays, the last (not FM BEND)", str_eq(cur_page()->title, "FM LFO") && cur_fam() == FAM_LFO);
    open_family(FAM_LFO); open_family(FAM_LFO); go_home(); open_family(FAM_LFO);
    bad += check("..from elsewhere: the LFO page last used", str_eq(cur_page()->title, "MATRIX"));
    go_home();
    set_engine_of(TSEL, 6);
    open_family(FAM_ENV);
    bad += check("ENV on TRIO: the track's ADSR", str_eq(cur_page()->title, "ENV"));
    ui.fam_last[FAM_LFO] = 0;
    open_family(FAM_LFO);
    bad += check("LFO on TRIO: MODS first, then MATRIX, LFO, LFO 2, ORGANIC, LFO DEST", str_eq(cur_page()->title, "MODS") &&
                 (open_family(FAM_LFO), str_eq(cur_page()->title, "MATRIX")) && (open_family(FAM_LFO), str_eq(cur_page()->title, "LFO")) &&
                 (open_family(FAM_LFO), str_eq(cur_page()->title, "LFO 2")) &&
                 (open_family(FAM_LFO), str_eq(cur_page()->title, "ORGANIC")) &&
                 (open_family(FAM_LFO), str_eq(cur_page()->title, "LFO DEST")));
    go_home();
    open_family(FAM_ENV);
    o = song.octave;
    press(B_OCTDN);
    bad += check("OCT- on a sound page: nothing (HOME goes to Stage), no octave", !ui.home && song.octave == o);
    go_home();
    frame();
    press(B_OCTDN);
    bad += check("OCT- on Stage: an octave down", ui.home && song.octave == o - 1);
    go_title("SCALES");
    press(B_OCTDN);
    bad += check("OCT- on SCALES: back to SCL's list", !ui.home && str_eq(cur_page()->title, "SCL"));
    return bad;
}

/* popups (ui_popup.c): OCT+ held on a sound page its sheet (tapped: nothing to enter), never the octave (Stage only); the
 * sheet's rows; a list knob's picker */
static int test_popups(void)
{
    int bad = 0, o;
    ui_power_on_general();                        /* (EDIT 1: TRIO's, WAVE on KNOB 1 a list knob) */
    ui.home = 0; ui.page = (uint8_t)page_first(FAM_EDIT); page_entered(); frame();
    o = song.octave;
    press(B_OCTUP);
    bad += check("POPUPS: OCT+ tapped on a sound page: nothing to enter, no sheet, no octave", !pop.on && song.octave == o);
    hold(B_OCTUP);
    press(B_OCTDN);
    bad += check("POPUPS: OCT- closes it, the page stays", !pop.on && !ui.home && song.octave == o);
    hold(B_OCTUP);
    bad += check("POPUPS: OCT+ held: the sheet too, no octave", pop.on == POP_SHEET && song.octave == o);
    turn(EN_K1, 1); turn(EN_K1, 1);
    press(B_OCTUP);
    bad += check("POPUPS: KNOB 1 the row, OCT+ does it (Favourite) and closes", !pop.on && preset_favorite());
    hold(B_OCTUP); press(B_OCTDN);
    bad += check("POPUPS: OCT- closes the sheet", !pop.on && !ui.confirm);
    hold(B_OCTUP); press(B_OCTUP);
    bad += check("POPUPS: a destructive row (Init sound) asks first", !pop.on && ui.confirm == CF_INIT_SOUND);
    press(B_OCTDN);
    turn(EN_K1, 1);
    bad += check("POPUPS: a list knob (WAVE) turning: its picker", pop.on == POP_PICK && pop.col == 0u);
    fm1_ms += 2000u; frame();
    bad += check("POPUPS: the picker goes once the knob rests", !pop.on);
    turn(EN_K1, 1); turn(EN_K2, 1);
    bad += check("POPUPS: another knob turning closes it", !pop.on);
    turn(EN_K1, 1); press(B_OCTDN);
    bad += check("POPUPS: OCT- closes the picker (the page stays), no octave", !pop.on && !ui.home && song.octave == o);
    {   /* a list of numbers steps on its card, as its neighbours do: GLO's DRUM channel (OFF, 1-16), FM6's ALG */
        int32_t ch;
        int ok;
        ui_power_on(); go_title("MIDI IN"); frame();
        ch = settings_drumch;
        turn(EN_K2, 1);
        ok = !pop.on && settings_drumch == ch + 1;
        turn(EN_K1, 1);
        ok &= !pop.on;
        turn(EN_K3, 1);
        ok &= pop.on == POP_PICK;
        pop_close();
        go_title("PATTERN"); frame();
        TSEL->p[P_SDIV] = 2;                            /* (1/16) */
        turn(EN_K2, -1);
        ok &= !pop.on && TSEL->p[P_SDIV] == 5;          /* DIV: its value under the knob, no list; 1/16 down: 16T */
        turn(EN_K2, 1);
        ok &= !pop.on && TSEL->p[P_SDIV] == 2;
        set_engine_of(TSEL, ENGI_FM6); go_title("ALGO"); frame(); turn(EN_K1, 1);
        bad += check("POPUPS: DRUM, MIDI, DIV and FM6 ALG step inline; five ROUT choices use a picker", ok && !pop.on);
    }
    {   /* list pages (ui_list.c): KNOB 1 the row, KNOB 2 its value, OCT+ its list (SCL's Scale: SCALES), OCT- Stage */
        ui_power_on(); go_title("VOICE"); frame();
        o = TSEL->p[P_DETUNE];
        turn(EN_K1, 6); turn(EN_K2, 3);                  /* (row 1: Sound, PRESETS) */
        bad += check("LISTS: VOICE 1-3 one list; KNOB 1 to row 7 (VOICE 2's DETUNE), KNOB 2 edits it",
                     TSEL->p[P_DETUNE] == o + 3 && !page_visible(page_titled("VOICE 2")));
        turn(EN_K1, -5);
        press(B_OCTUP);
        bad += check("LISTS: OCT+ on a list value (VOICE): its whole list", pop.on == POP_LIST);
        o = TSEL->p[P_VOICE];
        turn(EN_K1, 1); press(B_OCTUP);
        bad += check("LISTS: KNOB 1 the next name, OCT+ takes it", !pop.on && TSEL->p[P_VOICE] == o + 1);
        go_title("SCL"); frame();
        turn(EN_K1, 2); press(B_OCTUP);
        bad += check("LISTS: SCL's Scale row (after Root and Key link), OCT+: the SCALES page", str_eq(cur_page()->title, "SCALES"));
        go_title("SCL"); frame();
        press(B_OCTDN);
        bad += check("LISTS: OCT- on a list: nothing (HOME goes to Stage)", !ui.home && str_eq(cur_page()->title, "SCL"));
    }
    {   /* KEY LINK (SCL's Key link row, the project's): one ROOT for every melodic track; a drum track keeps its own */
        uint32_t d = NTRK, m = NTRK, k;
        int ok;
        ui_power_on();
        for (k = 0; k < NTRK; k++) {
            if (drum_track(&trk[k])) { if (d == NTRK) d = k; }
            else if (k != song.sel && m == NTRK) m = k;
        }
        go_title("SCL"); frame();
        lst.row = 0;                                    /* (the list's row: the last test's kept) */
        ok = tessera.key_link == 1u && !page_visible(page_titled("KEY"));
        trk[d < NTRK ? d : 0].p[P_ROOT] = 3;
        turn(EN_K2, 2);                                 /* (row 0: Root, up two) */
        ok &= m < NTRK && trk[m].p[P_ROOT] == TSEL->p[P_ROOT] && TSEL->p[P_ROOT] == 2 &&
              (d == NTRK || trk[d].p[P_ROOT] == 3);
        bad += check("KEY LINK: on in a new project, a row of SCL (not a page of its own); Root on one melodic "
                     "track sets them all, the drum track keeps its own", ok);
        turn(EN_K1, 1); turn(EN_K2, -1);                /* (row 1: Key link, OWN) */
        turn(EN_K1, -1); turn(EN_K2, 3);
        ok = !tessera.key_link && TSEL->p[P_ROOT] == 5 && trk[m].p[P_ROOT] == 2;
        bad += check("  OWN: Root is the selected track's alone", ok);
        turn(EN_K1, 1); turn(EN_K2, 1);                 /* (Key link: LINKED again) */
        bad += check("  LINKED again: every melodic track takes the selected track's key",
                     tessera.key_link && trk[m].p[P_ROOT] == 5 && (d == NTRK || trk[d].p[P_ROOT] == 3));
        turn(EN_K1, 6); turn(EN_K2, 1); turn(EN_K2, 1);   /* (row 7, the last but one: Key in B, up two) */
        turn(EN_K1, 1); turn(EN_K2, -1);                /* (the last: Key in C, down one) */
        bad += check("  Key in B / Key in C rows: the CHAIN's KEY B / C, a semitone a detent; ROOT untouched",
                     tessera.fc_key[0] == 2 && tessera.fc_key[1] == -1 && TSEL->p[P_ROOT] == 5);
    }
    {   /* QNT LINK (#755, SCL's row after QNT): LINKED one QNT for every track; OWN each track's, so one track can take
         * MPC pads while another follows the chords */
        uint32_t m = NTRK, k;
        int ok;
        ui_power_on();
        for (k = 0; k < NTRK; k++) {
            trk[k].p[P_QUANT] = Q_OFF;
            if (k != song.sel && m == NTRK) m = k;
        }
        go_title("SCL"); frame();
        lst.row = 0;
        turn(EN_K1, 3); turn(EN_K2, 1);                 /* (row 3: QNT, OFF to SNAP) */
        ok = !tessera.qnt_own && m < NTRK && TSEL->p[P_QUANT] == Q_SNAP && trk[m].p[P_QUANT] == Q_SNAP;
        bad += check("QNT LINK: on in a new project; QNT on one track sets every track's", ok);
        turn(EN_K1, 1); turn(EN_K2, -1);                /* (row 4: QNT link, OWN) */
        turn(EN_K1, -1); turn(EN_K2, 1);                /* (QNT: SNAP to WHITE, this track only) */
        ok = tessera.qnt_own && TSEL->p[P_QUANT] == Q_WHITE && trk[m].p[P_QUANT] == Q_SNAP;
        bad += check("  OWN: QNT is the selected track's alone", ok);
        turn(EN_K1, 1); turn(EN_K2, 1);                 /* (QNT link: LINKED again) */
        bad += check("  LINKED again: every track takes the selected track's QNT",
                     !tessera.qnt_own && trk[m].p[P_QUANT] == Q_WHITE);
        tessera.qnt_own = 0;
        for (k = 0; k < NTRK; k++) trk[k].p[P_QUANT] = Q_OFF;
    }
    {   /* sections (ui_sections.c): PRESETS the next section and back to the page last used; the sound sheet's Page map */
        uint32_t f;
        ui_power_on();
        set_engine_of(TSEL, ENGI_FM6); TSEL->engine = ENGI_FM6; sec.ok = 0;
        ui.home = 0; ui.page = (uint8_t)page_first(FAM_EDIT); page_entered(); frame();
        f = ui.page;
        turn(EN_PRESET, 1);
        o = sec_of(ui.page) == sec_of(f) + 1u;
        turn(EN_PRESET, -1);
        bad += check("SECTIONS: PRESETS the next section, back: the page last used in it", o && ui.page == f);
        sheet_do("Page map");
        o = smap.on;
        press(B_EDIT);
        bad += check("SECTIONS: the sound sheet's Page map opens the map, EDIT closes it", o && !smap.on &&
                     cur_page()->fam == FAM_EDIT);
        sheet_do("Page map");
        o = smap.on && smap.row == 0u && smap.col == 0u;
        turn(EN_K1, 1);
        f = smap.col;
        turn(EN_K1, -1);
        bad += check("SECTIONS: FM6's map, KNOB 1 a click: OPS -> PATCH, a click back: OPS", o && f == 1u && smap.col == 0u);
        turn(EN_K2, 1);
        o = smap.row == 1u;
        turn(EN_K2, 1);
        f = smap.row;
        turn(EN_K2, 3);                                 /* (three detents in one read: three rows) */
        bad += check("..KNOB 2 a click a row: SOUND -> ALGO -> OP1, three at once: OP4", o && f == 2u && smap.row == 5u &&
                     sec.op[smap.row] == 4u);
        press(B_ENV);
        bad += check("..another page's button from the map: ENV, FM6's EG, the map closed", !smap.on &&
                     str_eq(cur_page()->title, "EG RATE"));
        press(B_EDIT);
        press(B_SEQ);
        bad += check("..SEQ from the map: SEQ's page (the track's GEN or steps), the map closed", !smap.on && !ui.home &&
                     cur_page()->fam != FAM_EDIT);
        press(B_EDIT); sheet_do("Page map");
        press(B_LFO);
        bad += check("..LFO from the map: an LFO page (FM6 too), the map closed", !smap.on && !ui.home &&
                     (cur_page()->fam == FAM_LFO || str_prefix(cur_page()->title, "FM LFO")));
        press(B_EDIT); sheet_do("Page map");            /* (EDIT, then the map: LFO's pages are not EDIT's) */
        o = smap.on;
        press(B_HOME);
        bad += check("..HOME from the map: HOME, the map closed", o && !smap.on && ui.home);
        {   /* tessera-notes oct-taps.md: OCT- on a page the map opened goes back to the map; a row lands on the page
             * last used in it (an OP row's tiles have no names) */
            uint8_t pg[8];
            sec.ok = 0; fm6_opsel = 0;                  /* (the sections again: no page used in them yet) */
            ui.home = 0; ui.page = (uint8_t)page_first(FAM_EDIT); page_entered(); frame();
            sheet_do("Page map");
            turn(EN_K2, 2);
            smap_pages(smap.row, pg);
            o = sec.op[smap.row] == 1u && str_eq(PAGES[pg[smap.col]].title, "FREQ");
            turn(EN_K1, 2);
            press(B_OCTUP);
            o &= !smap.on && str_eq(cur_page()->title, "EG RATE") && fm6_opsel == 0u;
            press(B_OCTDN);
            smap_pages(smap.row, pg);
            bad += check("MAP: OP1's row on FREQ (first), its EG RATE opened; OCT- there: the map again, on EG RATE",
                         o && smap.on && sec.op[smap.row] == 1u && pg[smap.col] == ui.page);
            press(B_OCTDN);
            o = !smap.on && str_eq(cur_page()->title, "EG RATE");
            press(B_OCTDN);
            bad += check("..OCT- closes the map; OCT- again: nothing (still EG RATE)", o && !ui.home && !smap.on &&
                         str_eq(cur_page()->title, "EG RATE"));
            sheet_do("Page map");
            turn(EN_K2, 1);
            smap_pages(smap.row, pg);
            o = sec.op[smap.row] == 2u && str_eq(PAGES[pg[smap.col]].title, "FREQ");
            turn(EN_K2, -1);
            smap_pages(smap.row, pg);
            bad += check("..KNOB 2 to OP2: on FREQ (never used), back to OP1: on EG RATE (last used), not the column before",
                         o && sec.op[smap.row] == 1u && str_eq(PAGES[pg[smap.col]].title, "EG RATE"));
            press(B_EDIT);
        }
    }
    go_page(GR_SONG); frame();
    hold(B_OCTUP);
    bad += check("POPUPS: SONG, OCT+ held: the song's sheet (no play)", pop.on == POP_SHEET && !song.playing);
    press(B_OCTUP);
    bad += check("POPUPS: Insert section: a row", !pop.on && chain_config.count == 1u);
    return bad;
}
static int test_song_view(void)
{
    static const uint8_t ROWS[6][NTRK] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {1, 1, 1, 1}, {1, 1, 1, 1}, {2, 0, 0, 0}, {0, 0, 0, 0}};
    char got[7];
    uint32_t i;
    int bad = 0;
    ui_power_on();
    for (i = 0; i < 6u; i++)
        got[i] = row_letter(ROWS, i);
    got[6] = 0;
    bad += check("SONG: rows with the same four patterns share a letter (A A B B C A)", str_eq(got, "AABBCA"));
    TSEL->p[P_SLEN] = 32;
    TSEL->p[P_SDIV] = 2;                              /* 1/16 */
    i = pat_bars(song.sel, TSEL->pattern);
    TSEL->p[P_SDIV] = 0;                              /* 1/4: 32 steps, 8 bars */
    bad += check("SONG: a pattern's bars from its LEN and DIV (32 x 1/16: 2, 32 x 1/4: 8)",
                 i == 2u && pat_bars(song.sel, TSEL->pattern) == 8u);
    return bad;
}
static int test_chain(void)
{
    uint32_t i, k, period, last, n = 32u;
    int bad = 0, ok;
    step_t before[NTRK][NSTEP];
    int16_t timing[NTRK][4], sounds[NTRK][P_COUNT];
    ui_power_on();
    bad += check("SONG empty: PLAY does not start", chain_prepare() == 1 && !transport_req);
    for (k = 0; k < 2u; k++) {
        for (i = 0; i < NTRK; i++) {
            pattern_request(&trk[i], k);
            track_defaults_steps(&trk[i]);
            trk[i].p[P_SLEN] = (int16_t)(2u + k);
            trk[i].step[0] = (step_t){{(uint8_t)(60u + 5u * k), (uint8_t)(64u + 5u * k), (uint8_t)(67u + 5u * k)}, 3, ST_NOTE, 0, 0, 96};
        }
        project_save(k);
    }
    for (i = 0; i < NTRK; i++) {
        pattern_request(&trk[i], 2);
        my_steps(&trk[i]); trk[i].p[P_SLEN] = 9;
        memcpy(before[i], trk[i].step, sizeof before[i]);
        memcpy(timing[i], &trk[i].p[P_SLEN], sizeof timing[i]);
        memcpy(sounds[i], trk[i].p, sizeof sounds[i]);
    }
    chain_config.count = 2;
    chain_config.row[0] = (chain_row_t){0, 2}; chain_config.row[1] = (chain_row_t){1, 1};
    memset(chain_patterns[0], 0, NTRK); memset(chain_patterns[1], 1, NTRK);
    chain_patterns[1][3] = NPAT;
    bad += check("SONG invalid bank refuses before changing any track", chain_prepare() == 1 && !chain.armed &&
        !memcmp(trk[0].step, before[0], sizeof before[0]));
    chain_patterns[1][3] = 1;
    tessera_reset();                                     /* (step tracks: the record keeps generators, and the tests before
                                                          * left one on track 1) */
    project_save(2); chain_defaults(&chain_config); pattern_init(); project_load(2);
    bad += check("SONG bank assignments saved and loaded with all patterns", chain_config.count == 2 &&
        chain_config.row[0].repeat == 2 && chain_patterns[1][3] == 1);
    song.rec = 3;
    bad += check("SONG prepares while stopped, no starts over a pending start", chain_prepare() == 0 && chain_prepare() == 2);
    events_block(n);
    bad += check("SONG starts all tracks at source step 0, recording paused", chain.running && song.playing &&
        !song.rec && trk[0].seq_idx == 0 && seq_steps(&trk[0])[0].n == 3 && trk[0].seq_n == 3 && trk[0].seq_notes[0] == 60);
    period = seq_div_samples((uint32_t)trk[0].p[P_SDIV]);
    units_block(period);
    units_block(period);
    bad += check("SONG first row repeats without a gap", chain.row == 0 && chain.remaining == 1 && trk[0].seq_idx == 0);
    units_block(period);
    units_block(period);
    ok = chain.row == 1 && chain.remaining == 1;
    for (i = 0; i < 4u; i++) {                     /* (a project's tracks: 5..8 are not in one yet) */
        ok &= trk[i].seq_idx == 0 && trk[i].p[P_SLEN] == 3 && seq_steps(&trk[i])[0].note[0] == 65;
        for (k = 0; k < P_COUNT; k++)
            if (k < P_SLEN || k > P_SGATE) ok &= trk[i].p[k] == sounds[i][k];
    }
    bad += check("SONG row change: four tracks together, sounds unchanged", ok);
    open_family(FAM_SEQ);
    for (k = 0; k < NPAGES && cur_page()->scope != SC_STEP; k++) open_family(FAM_SEQ);
    turn(EN_K2, 1); press(B_EDIT); hold(B_REC); hold(B_EDIT);
    bad += check("SONG playing: step edits, clears, recording and undo are blocked", trk[0].step[0].note[0] == 65 && trk[0].step[0].n == 3 && !ui.confirm);
    units_block(period);
    units_block(period);
    units_block(period);
    ok = !song.playing && !chain.running && song.rec == 3;
    for (i = 0; i < NTRK; i++) ok &= !trk[i].seq_n && !memcmp(trk[i].step, before[i], sizeof before[i]) &&
        !memcmp(&trk[i].p[P_SLEN], timing[i], sizeof timing[i]);
    bad += check("SONG end: stops and restores editable patterns, timing and record arms", ok);
    bad += check("SONG source banks stay unchanged", pattern_at(0, 0)->step[0].note[0] == 60 && pattern_at(0, 1)->step[0].n == 3);
    chain_config.row[0].repeat = 1;
    chain_prepare(); events_block(n);
    trk[0].seq_idx = SEQ_D(&trk[0]).slot = 1;
    last = step_samples(&trk[0], seq_div_samples((uint32_t)trk[0].p[P_SDIV]), 1);
    trk[0].seq_pos = last - n + 19u;
    units_block(n);
    ok = chain.row == 1;
    for (i = 0; i < NTRK; i++) ok &= trk[i].seq_pos == 19u && trk[i].seq_idx == 0;
    bad += check("SONG transition preserves fractional block time on all tracks", ok);
    transport_req = 2; events_block(n);
    bad += check("SONG manual STOP restores the previous pattern", !chain.running && !song.playing && !memcmp(trk[0].step, before[0], sizeof before[0]));
    chain_prepare(); events_block(n);
    project_load(0);
    bad += check("PROJECT load during SONG stops it before loading new timing", !chain.running && !song.playing &&
        trk[0].p[P_SLEN] == 2 && trk[0].step[0].note[0] == 60 && !chain_config.count);
    ui_power_on();
    open_family(FAM_SEQ);
    for (k = 0; k < NPAGES && cur_page()->graph != GR_SONG; k++) open_family(FAM_SEQ);
    press(B_PLAY);
    bad += check("SONG page empty PLAY explains how to start", msg_is("ADD A SONG ROW") && !transport_req);
    turn(EN_K3, 1);
    bad += check("SONG KNOB 3 (pattern) adds the first row with one repeat", chain_config.count == 1 && !chain_config.row[0].slot && chain_config.row[0].repeat == 1);
    turn(EN_K1, 1); turn(EN_K3, 1); turn(EN_K3, 1); turn(EN_K4, 2);
    bad += check("SONG KNOB 1 row, 3 pattern, 4 repeats build a chain", chain_config.count == 2 && ui.song_row == 1 &&
        chain_config.row[1].slot == 1 && chain_config.row[1].repeat == 3);
    turn(EN_K2, 1);
    bad += check("SONG KNOB 2 picks the track (2), the song unchanged", song.sel == 1u && chain_config.count == 2);
    turn(EN_K2, -1);
    turn(EN_K4, 30);
    project_save(0);
    chain_config.count = 1;
    chain_config.row[0] = (chain_row_t){0, 1};
    fm1_in.buttons |= (1u << panel.btn[B_OCTUP]) | (1u << panel.btn[B_OCTDN]);
    host_pressed |= fm1_in.buttons; frame();
    fm1_in.buttons = 0; frame();
    bad += check("SONG OCT chord does not start playback or leave the page", !transport_req && !ui.home);
    press(B_OCTUP);
    bad += check("SONG OCT+ on release starts, pending start blocks SAVE", chain.armed && transport_req == 1);
    project_save(3);
    bad += check("SONG pending start cannot write a project", msg_is("STOP TO SAVE") && !project_used(3));
    press(B_PLAY); events_block(32);
    bad += check("SONG PLAY cancels a pending start", !chain.running && !chain.armed && !song.playing);
    uint32_t old_count = chain_config.count;
    turn(EN_K4, 30);
    bad += check("SONG KNOB 4 (repeats) cannot add or clear rows", chain_config.count == old_count);
    for (k = chain_config.count; k < CHAIN_ROWS; k++) { turn(EN_K1, 1); turn(EN_K3, 1); }
    bad += check("SONG append row stays bounded at 16", chain_config.count == CHAIN_ROWS && chain_valid(&chain_config));
    go_title("SONG"); hold(B_OCTUP); sheet_do("Clear song");
    bad += check("Clear song (the song's sheet) requires explicit confirmation", ui.confirm == CF_CLEAR_SONG &&
                 chain_config.count == CHAIN_ROWS);
    press(B_OCTDN);
    bad += check("cancel preserves the full song", chain_config.count == CHAIN_ROWS);
    hold(B_OCTUP); sheet_do("Clear song"); press(B_OCTUP);
    bad += check("confirmed CLEAR SONG keeps musical steps", !chain_config.count && !ui.song_row);
    return bad;
}

/* Product controls are exercised through the actual button/encoder handlers
 * and canvas, including all pages, both fonts and every shipped palette. */
static int test_product_ux(void)
{
    int bad = 0, ok = 1;
    uint32_t i, p, b;
    for (i = 0; i < NPAGES; i++) {
        ui_power_on(); set_engine_of(TSEL, 1);         /* (DIGITAL, retired: no OP pages) */
        ui.home = 0; ui.page = (uint8_t)i; page_entered();
        if (!page_visible(i))
            continue;
        press(B_REC);
        if (PAGES[i].graph == GR_SONG)
            ok &= song.rec == 0 && !transport_req && msg_is("[SEQ] TO RECORD");
        else ok &= song.rec == 1 && transport_req == 0 && ui.page == i && !ui.home;
    }
    bad += check("REC stays on every page, SONG stopped asks for pattern recording", ok);
    ui_power_on(); hold(B_HOME); press(B_REC);
    bad += check("REC in the MENU does nothing (the menu stays, no arm, no transport start)",
                 ui.menu == 1 && song.rec == 0 && !transport_req);
    ui.menu_sel = MI_ABOUT; press(B_OCTUP); press(B_REC);
    bad += check("REC in ABOUT does nothing (the document and its scroll stay)",
                 ui.menu == 2 && !ui.menu_scroll && song.rec == 0 && !transport_req);
    ui_power_on(); press(B_GLO);
    bad += check("GLO directly opens the four-channel MIXER", cur_page()->graph == GR_TRK);
    int16_t len = TSEL->p[P_SLEN], send = TSEL->p[P_RESERVED36], lvl3 = trk[2].p[P_LEVEL];
    turn(EN_K3, -1);
    bad += check("MIXER K3 is track 3's LEVEL, never a sequence length or a send",
                 trk[2].p[P_LEVEL] == lvl3 - 1 && TSEL->p[P_SLEN] == len && TSEL->p[P_RESERVED36] == send);
    {
        int16_t bpm = song.g[G_BPM];
        turn(EN_SELECT, 2);
        bad += check("SELECT on MIXER pages, same as everywhere else (the BPM untouched)",
                     song.g[G_BPM] == bpm && cur_page()->fam == FAM_GLO && cur_page()->graph != GR_TRK);
        go_title("MIXER");
        btn_down(B_GLO); frame();
        turn(EN_SELECT, 2);
        bad += check("GLO held + SELECT on MIXER: still the tempo (+2), the page unchanged",
                     song.g[G_BPM] == bpm + 2 && cur_page()->graph == GR_TRK);
        btn_up(B_GLO); frame();
        song.g[G_BPM] = bpm;
    }
    {
        /* the expected order: PAGES[] itself (as open_global walks it), skipping pages this look hides
         * (e.g. PERF, LANDSCAPE: the Mono look's), so this does not hardcode which pages that is */
        uint8_t exp[NPAGES];
        uint32_t n, nexp = 0, i, f;
        for (i = 0; i < NPAGES; i++)
            if (PAGES[i].fam == FAM_GLO && page_visible(i) && PAGES[i].graph != GR_TRK)   /* (MIXER, the start, not a tap away) */
                exp[nexp++] = (uint8_t)i;
        for (ok = 1, n = 0; n < nexp; n++) {
            for (f = 0; f < 25u; f++) frame();        /* (past the double tap) */
            press(B_GLO);
            ok &= cur_page()->fam == FAM_GLO && str_eq(cur_page()->title, PAGES[exp[n]].title);
        }
        for (f = 0; f < 25u; f++) frame();
        press(B_GLO);
        ok &= cur_page()->graph == GR_TRK;            /* (one more: back to MIXER) */
    }
    bad += check("GLO cycles MIXER > PERF > ENTRIES > CHAIN > PIECE > LANDSCAPE > SYSTEM > MIDI IN > MIDI OUT > MIXER (this look's visible pages)", ok);
    go_title("PIECE");                            /* the planner: LENGTH, SHAPE, PEAK / COUNT, END; USER, OCT- held: a
                                                   * point (KNOB 1), its level (KNOB 2) */
    turn(EN_K1, 2); turn(EN_K2, 5); turn(EN_K3, 1); turn(EN_K4, 1);
    ok = tessera.pl_length == 2u && tessera.pl_shape == 5u && tessera.pl_count == 4u && tessera.pl_end == 1u;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    turn(EN_K2, -1);
    ok &= tessera.pl_shape == 4u && (oct_leds() & 1u) == 0u;   /* (WAVES: no layer, KNOB 2 SHAPE, the OCT- LED dark) */
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    tessera.pl_shape = PL_USER;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    frame();
    ok &= (oct_leds() & 1u) != 0u;
    turn(EN_K1, -9);
    turn(EN_K1, 5);
    turn(EN_K2, -1);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    ok &= tessera.pl_user[5] < 75u &&tessera.pl_shape == PL_USER && !ui.home;
    bad += check("PIECE: KNOB 1 LENGTH, 2 SHAPE (WAVES), 3 its COUNT, 4 END; SHAPE USER, OCT- held (its LED lit) KNOB 1 the "
                 "sixth point, KNOB 2 its level", ok);
    tessera.pl_length = 0; tessera.pl_shape = 0; tessera.pl_count = 3; tessera.pl_end = 0; tessera.pl_user[5] = 75;
    go_title("CHAIN");                            /* the project's FORM, PHRASE, WANDER (form_chain.c) */
    turn(EN_K1, 2); turn(EN_K2, 1); turn(EN_K3, 5);
    ok = tessera.fc_form == 2u && tessera.fc_phrase == 2u && tessera.fc_wander > 0u;
    turn(EN_K1, -9); turn(EN_K2, -9);
    bad += check("CHAIN: KNOB 1 FORM and KNOB 2 PHRASE a step a detent, KNOB 3 WANDER; back to OFF and 4 bars",
                 ok && !tessera.fc_form && !tessera.fc_phrase);
    tessera.fc_wander = 0; tessera.fc_phrase = 1;
    go_title("ENTRIES");                          /* Entries: ENTRIES, DWELL, STYLE, FADE; OCT- held the ROLEs (entries.c),
                                                   * the ORDERs on its sheet */
    turn(EN_K1, 1); turn(EN_K2, 2); turn(EN_K3, -1); turn(EN_K4, 1);
    ok = tessera.et_amount > 0u && tessera.et_dwell == 4u && tessera.et_style == 0u && tessera.et_fade == 3u;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    turn(EN_K3, 2);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    ok &= tessera.et_role[2] == 1u && !ui.home;
    hold(B_OCTUP);
    {   /* (the rows before the ORDERs: Tessera MIDI's Fade CC, an 8-track build's Throw) */
        const uint32_t r0 = (uint32_t)TESSERA_MIDI_ONLY + (TESSERA_TRACKS > 4 ? 1u : 0u);
        for (i = 0; i < 3u + r0; i++) turn(EN_K1, 1);   /* (a row a detent) */
        turn(EN_K2, 1);
        const uint32_t rl = TESS_ET_REL ? 4u : 0u;     /* (after them, an 8-track build's Relate T1..T4) */
        ok &= pop.on == POP_SHEET && pop.n == 4u + r0 + rl && str_eq(pop.rows[3u + r0].label, "Order T4") &&
              (!rl || str_eq(pop.rows[4u + r0].label, "Relate T1")) && tessera.et_order[3] == 1u;
    }
    pop_close();
    frame();
    bad += check("ENTRIES: KNOB 1 ENTRIES, 2 DWELL, 3 STYLE, 4 FADE; OCT- held KNOB 3 track 3's ROLE a step a detent; "
                 "the sheet's Order T4", ok);
    tessera.et_order[3] = 0;
    tessera.et_amount = 0; tessera.et_dwell = 2; tessera.et_style = 1; tessera.et_fade = 2; tessera.et_role[2] = 0;
    go_title("MIDI OUT");                         /* KNOB k track k's MIDI OUT channel: AUTO, 1..16, OFF, a step a turn */
    turn(EN_K2, 3);
    turn(EN_K4, -1);
    turn(EN_K1, 30);
    ok = tessera.midi_ch[1] == 3u && tessera.midi_ch[3] == 0u && tessera.midi_ch[0] == TESS_MIDI_OFF &&
         tessera.midi_ch[2] == 0u && song.sel == 0u;
    turn(EN_K1, -30);
    frame();
    bad += check("GLO > MIDI OUT: KNOB 2 track 2's channel 3, KNOB 4 stays AUTO, KNOB 1 up to OFF and back to AUTO",
                 ok && tessera.midi_ch[0] == 0u);
    help_find(1);
    {
        char v[24];
        help_value(pid_find(help.pid), v, sizeof v);
        bad += check("  ARP held + KNOB 2: MIDI OUT CHANNEL's help, track 2's value (not the selected track's)",
                     help.pid == PID_TESS(TX_MIDI_CH) && str_eq(v, "3"));
    }
    tessera.midi_ch[1] = 0;
    fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
    turn(EN_K2, 2);
    fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
    frame();
    ok = tessera.midi_tr[1] == 2 && tessera.midi_ch[1] == 0u && !ui.home;
    hold(B_OCTUP);
    turn(EN_K1, 1);
    turn(EN_K2, 1);
    for (i = 0; i < 4u; i++) turn(EN_K1, 1);            /* (Drum map T2) */
    press(B_OCTUP);
    ok &= tessera.sound_off[1] == 1u && tessera.midi_dmap[1] == 1u && !pop.on;
    bad += check("MIDI OUT: OCT- held KNOB 2 track 2's TRANSPOSE; the sheet: Sound T2 OFF (KNOB 2), Drum map T2 (OCT+)", ok);
    hold(B_OCTUP);                                      /* (F2: Section PC T2, the sheet's tenth row) */
    for (i = 0; i < 9u; i++) turn(EN_K1, 1);
    turn(EN_K2, 1);
    ok = pop.on && str_eq(pop.rows[pop.sel].label, "Section PC T2") && tessera.sec_pc == 2u;
    press(B_OCTDN);
    bad += check("MIDI OUT's sheet: Section PC T2 ON (KNOB 2), the other tracks OFF", ok && !pop.on && tessera.sec_pc == 2u);
    tessera_param_set(1, TX_SECTION_PC, 0);
    tessera_param_set(1, TX_MIDI_TR, 0);
    tessera_param_set(1, TX_SOUND, 0);
    tessera_param_set(1, TX_MIDI_DMAP, 0);
    go_home(); hold(B_SEQ);
    bad += check("long SEQ opens no page (a modifier, as every hold) and no tap on release", ui.home);
    go_title("PATTERNS");
    turn(EN_SELECT, 1);
    bad += check("  SELECT: SONG next to it", cur_page()->graph == GR_SONG);
    song.rec = 1; chain.armed = 1; press(B_REC);
    bad += check("REC cannot write borrowed patterns while SONG is armed", song.rec == 1 && msg_is("STOP TO RECORD"));
    ui_power_on(); open_family(FAM_EDIT);
    ok = 1;
    for (i = 0; i < 8u; i++) { open_family(FAM_EDIT); ok &= page_visible(ui.page) && !(cur_page()->id[0] >= P_FM1_ATK && cur_page()->id[0] <= P_FM4_LEVEL); }
    bad += check("operator envelope pages are hidden on non-DIGITAL instruments", ok);
    set_engine_of(TSEL, ENGI_DIGITAL); open_family(FAM_EDIT); ok = TSEL->eng_req == ENGI_DIGITAL;   /* (retired: silent) */
    for (i = 0; i < 12u; i++) { ok &= !(cur_page()->id[0] >= P_FM1_ATK && cur_page()->id[0] <= P_FM4_LEVEL); open_family(FAM_EDIT); }
    for (i = 0; i < NPAGES; i++)
        if (PAGES[i].fam == FAM_EDIT && PAGES[i].id[0] >= P_FM1_ATK && PAGES[i].id[0] <= P_FM4_LEVEL)
            ok &= !page_visible(i);
    bad += check("DIGITAL retired: engine 1 asked for loads FM6; the OP ENV / OP LEVEL pages never show", ok);
    ui_power_on(); track_defaults_steps(TSEL); go_title("NOTES"); cursor_set(0); frame();
    turn(EN_K2, 1); press(B_OCTUP); turn(EN_K1, 1); turn(EN_K1, 1); turn(EN_K2, -35);   /* (a note placed; its sheet: Chance) */
    bad += check("CHANCE (the note's sheet) is per step and starts at backward-compatible 100 percent", step_chance(&TSEL->step[0]) == 65 && step_chance(&TSEL->step[1]) == 100);
    turn(EN_K2, -1000); ok = step_chance(&TSEL->step[0]) == 0;
    turn(EN_K2, 1000); ok &= step_chance(&TSEL->step[0]) == 100;
    bad += check("CHANCE controls clamp to 0..100 without changing adjacent steps", ok);
    ui_power_on(); song.rec = 1; seq_start(); go_home();
    int16_t baseline = TSEL->p[P_E0]; turn(EN_K1, 1);
    bad += check("REC plus a sound knob records motion through the UI", motion_count(TSEL) == 1 && motion_enabled(TSEL));
    press(B_PLAY); events_block(32);
    bad += check("stopping returns the original sound after a recorded knob gesture", TSEL->p[P_E0] == baseline);
    go_page(GR_MOTION); turn(EN_K1, -1);
    bad += check("MOTION playback OFF preserves its stored events", !motion_enabled(TSEL) && motion_count(TSEL) == 1);
    sheet_do("Clear all motion");
    bad += check("MOTION: the lane's sheet, Clear all motion always asks confirmation", ui.confirm == CF_CLEAR_MOTION &&
                 motion_count(TSEL) == 1);
    press(B_OCTDN); sheet_do("Clear all motion"); press(B_OCTUP);
    bad += check("confirmed MOTION clear removes events and EDIT hold restores them", motion_count(TSEL) == 0);
    hold(B_EDIT);
    bad += check("motion-clear UNDO restores the recorded events", motion_count(TSEL) == 1);
    press(B_OCTUP);
    bad += check("MOTION: OCT+ on the lane: its sheet (Play, Clear <lane>, Clear all motion)", pop.on == POP_SHEET &&
                 pop.rows == SHEET_MOTION && !memcmp(SHEET_MOTION[1].label, "Clear ", 6));
    press(B_OCTUP);
    bad += check("..Play: on again", motion_enabled(TSEL) && !pop.on);
    sheet_do(mo_clear_label);
    bad += check("..Clear <lane>: its events gone, undoable", motion_count(TSEL) == 0 && msg_is("LANE CLEARED"));
    hold(B_EDIT);
    bad += check("motion-clear UNDO restores the recorded events", motion_count(TSEL) == 1);
    ui_power_on(); ui_leds();
    memset(led_pos, 0xFF, sizeof led_pos);
    led_pos[panel.btn[B_PLAY]] = 1; led_pos[panel.btn[B_REC]] = 2;
    song.playing = song.rec = 1; ok = 1;
    for (i = 0; i < 120u; i++) { fm1_ms += 17; ui_leds(); ok &= (fm1_led[0] & 6u) == 6u; }
    bad += check("PLAY and REC LEDs stay lit across time and audio block phase", ok);
    led_pos_init();
    ok = 1;
    for (p = 0; p < NPALETTES; p++) for (b = 0; b < 1u; b++) {   /* (ENV: its knobs the strip under the curve) */
        uint16_t sound[240 * (240 - PV_SOUND_Y)], columns[240 * PV_STRIP_H];
        ui_power_on(); set_engine_of(TSEL, 6); palette_set(p); settings.zoom = 1;   /* (the generic ENV) */
        open_family(FAM_ENV); frame();
        memcpy(sound, host_screen + PV_SOUND_Y * 240, sizeof sound);
        memcpy(columns, host_screen + PV_STRIP_Y * 240, sizeof columns);
        ui.hot_col = 1; ui.hot_t = 40; ui.force = 1; ui_draw();
        ok &= !memcmp(sound, host_screen + PV_SOUND_Y * 240, sizeof sound);
        int changed = 0;
        for (uint32_t y = 0; y < PV_STRIP_H; y++) for (uint32_t x = 0; x < 240; x++) {
            uint16_t old = columns[y * 240 + x], now = host_screen[(PV_STRIP_Y + y) * 240 + x];
            if (x >= (uint32_t)CARD_X(1) && x < (uint32_t)(CARD_X(1) + CARD_W)) changed |= old != now;   /* (outlined) */
            else ok &= old == now;
        }
        ok &= changed;
    }
    bad += check("all palettes: the knob turning is lifted in place, the others and the page stay", ok);
    bad += check("SAMPLE and SLICE retired from selectors with reserved stored IDs",!eng_ok(4) && !eng_ok(13) && !ENGINES[4]->npresets && !ENGINES[13]->npresets);
    ui_power_on(); return bad;
}

static int test_panel(void)
{
    int bad = 0;
    panel = PANEL_DEFAULT;
    panel.btn[B_PLAY] = panel.btn[B_REC];
    panel_init();
    bad += check("duplicate button mappings recover to the default panel", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
    panel.enc[EN_K1] = panel.enc[EN_K2];
    panel_init();
    bad += check("duplicate knob mappings recover to the default panel", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
    panel.btn[B_PLAY] = 255;
    panel_init();
    bad += check("out-of-range panel data recovers without an invalid shift", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
    panel.dir[EN_K1] = -1;
    panel_init();
    bad += check("a valid reversed knob mapping is retained", panel.dir[EN_K1] == -1);
    return bad;
}

#if MELODEE_LOOK
/* MENU > KNOBS: DIAL (default) or BAR, saved with the favorites (row 8 byte 26, tagged); any other byte reads DIAL */
static int test_knobs_menu(void)
{
    int bad = 0;
    persist_t p;
    ui_power_on();
    KNOBS_SAVED = 0;
    hold(B_HOME);
    ui.menu_sel = MI_KNOBS;
    turn(EN_K2, 1);
    bad += check("KNOBS: the menu's KNOB 2 right: BAR", ui.menu == 1 && KNOBS_BAR);
    turn(EN_K2, -1);
    bad += check("  left: DIAL", !KNOBS_BAR);
    press(B_OCTUP);
    bad += check("  OCT+ toggles: BAR", KNOBS_BAR);
    memset(&p, 0, sizeof p);
    settings_export(&p);
    KNOBS_SAVED = 0;
    bad += check("  saved with the settings", settings_import(&p, sizeof p) && KNOBS_BAR);
    p.favorites.factory[8][26] = 0x01u;
    settings_import(&p, sizeof p);
    bad += check("  an older record (no tag): DIAL", !KNOBS_BAR);
    ui.menu = 0;
    return bad;
}
/* MENU > GROUND (#557): DARK (default) the inks on black, LIGHT each palette's light version on paper; saved in the
 * settings (row 8 byte 29, tagged; any other byte DARK), the palette id unchanged; DARK draws exactly as before */
static int test_ground_menu(void)
{
    int bad = 0;
    persist_t p;
    uint32_t i, pal, ok;
    static uint16_t before[240 * 240];
    ui_power_on();
    ux_ground = 0;
    settings.palette = UI_DEFAULT_INDEX; palette_set(settings.palette);
    ui.force = 1; ui_draw();
    memcpy(before, host_screen, sizeof before);
    hold(B_HOME);
    ui.menu_sel = MI_GROUND;
    turn(EN_K2, 1);
    bad += check("GROUND: the menu's KNOB 2 right: LIGHT, on paper in the ink's light version",
                 ui.menu == 1 && ux_ground && ux.light && T_BG == UI_LIGHT_BG &&
                 T_TEXT == pal_light(UI_DEFAULT_INDEX, 0) && T_TEXT != UI_PALETTES[UI_DEFAULT_INDEX].text);
    for (pal = 0, ok = 1; pal < UI_NPALETTES; pal++) {   /* every palette: its light inks; a MOSAIC's four differ */
        palette_set(pal);
        ok &= T_BG == UI_LIGHT_BG && ux.light && T_TRK(0) == pal_light(pal, 0) && T_ACCENT == pal_light(pal, 4);
        if (UI_PALETTES[pal].trk[0] != UI_PALETTES[pal].trk[1])
            for (i = 1; i < 4u; i++)
                ok &= T_TRK(i) == pal_light(pal, i) && T_TRK(i) != T_TRK(i - 1u) && T_TRK(i) != T_TRK(0);
    }
    bad += check("  every palette has its light inks, a MOSAIC's four all different", ok);
    palette_set(settings.palette);
    turn(EN_K2, -1);
    bad += check("  left: DARK, the palette as it was", !ux_ground && !ux.light &&
                 T_BG == UI_PALETTES[UI_DEFAULT_INDEX].bg && T_TEXT == UI_PALETTES[UI_DEFAULT_INDEX].text);
    press(B_OCTUP);
    bad += check("  OCT+ toggles: LIGHT", ux_ground && T_BG == UI_LIGHT_BG);
    memset(&p, 0, sizeof p);
    settings_export(&p);
    ux_ground = 0;
    bad += check("  saved with the settings, the palette id unchanged (older firmware keeps the ink)",
                 settings_import(&p, sizeof p) && ux_ground && p.favorites.factory[8][29] == GROUND_LIGHT_TAG &&
                 p.palette == palette_to_stored(UI_DEFAULT_INDEX));
    p.favorites.factory[8][29] = 0x01u;
    settings_import(&p, sizeof p);
    bad += check("  an older record (no tag): DARK", !ux_ground);
    {   /* COLOR on LIGHT (beta5): WHITE named BLACK, pure black; RED and HOT PINK hidden, a saved one shown as PINK and
         * itself again on DARK; KNOB 2 skips the hidden */
        uint32_t red = 0, pink = 0, white = 0, orange = 0, k, row = 0;
        for (k = 0; k < UI_NPALETTES; k++) {
            if (str_eq(UI_PALETTES[k].name, "RED")) red = k;
            if (str_eq(UI_PALETTES[k].name, "PINK")) pink = k;
            if (str_eq(UI_PALETTES[k].name, "WHITE")) white = k;
            if (str_eq(UI_PALETTES[k].name, "ORANGE")) orange = k;
        }
        ux_ground = 1;
        settings.palette = (uint8_t)white; palette_set(white);
        ui.menu = 1; ui.menu_sel = MI_COLOR;
        bad += check("  LIGHT: WHITE is pure black, named BLACK (the row too)", T_TEXT == 0x0000u &&
                     str_eq(pal_name(white), "BLACK") && str_eq(menu_value(MI_COLOR, (char[24]){0}, 24), "BLACK"));
        settings.palette = (uint8_t)red; palette_set(red);
        bad += check("  LIGHT: a saved RED shows as PINK, drawn as PINK, still RED", settings.palette == red &&
                     str_eq(pal_name(red), "PINK") && T_TEXT == pal_light(pink, 0));
        bad += check("  LIGHT: ORANGE shows as YELLOW", str_eq(pal_name(orange), "YELLOW"));
        for (k = 0; k < 12u; k++) {                     /* round the inks once with KNOB 2: never RED or HOT PINK */
            turn(EN_K2, 1);
            row |= pal_shown(settings.palette) != settings.palette;
        }
        bad += check("  LIGHT: KNOB 2 on COLOR skips RED, HOT PINK and ORANGE", !row && menu_cols);
        settings.palette = (uint8_t)red;
        ux_ground = 0; palette_set(red);
        bad += check("  DARK: RED is RED again", settings.palette == red && str_eq(pal_name(red), "RED") &&
                     T_TEXT == UI_PALETTES[red].text);
        menu_cols = 0; ui.menu_sel = MI_GROUND;
        settings.palette = UI_DEFAULT_INDEX; palette_set(UI_DEFAULT_INDEX);
    }
    ux_ground = 1;
    press(B_OCTUP);                                     /* LIGHT -> DARK in the menu, then back home */
    press(B_OCTDN);
    ui.force = 1; ui_draw();
    bad += check("  DARK again: HOME draws exactly as before", !ux_ground && ui.menu == 0 &&
                 !memcmp(before, host_screen, sizeof before));
    ux_ground = 0;
    palette_set(settings.palette);
    return bad;
}
/* MENU > LARGE VALUE: AUTO (default) shows the knob turning large only over the output, ON on every page, OFF never;
 * saved with the favorites (row 8 byte 28, tagged); any other byte reads AUTO */
static int test_large_menu(void)
{
    int bad = 0;
    persist_t p;
    ui_power_on();
    LARGE_SAVED = 0;
    hold(B_HOME);
    ui.menu_sel = MI_LARGE;
    turn(EN_K2, 1);
    bad += check("LARGE VALUE: the menu's KNOB 2 right: ON", ui.menu == 1 && LARGE_MODE == LARGE_ON);
    turn(EN_K2, 1);
    bad += check("  right again: OFF", LARGE_MODE == LARGE_OFF);
    turn(EN_K2, -1);
    turn(EN_K2, -1);
    bad += check("  left twice: AUTO", LARGE_MODE == LARGE_AUTO);
    press(B_OCTUP);
    bad += check("  OCT+ steps: ON", LARGE_MODE == LARGE_ON);
    memset(&p, 0, sizeof p);
    settings_export(&p);
    LARGE_SAVED = 0;
    bad += check("  saved with the settings", settings_import(&p, sizeof p) && LARGE_MODE == LARGE_ON);
    p.favorites.factory[8][28] = 0x01u;
    settings_import(&p, sizeof p);
    bad += check("  an older record (no tag): AUTO", LARGE_MODE == LARGE_AUTO);
    ui.menu = 0;
    {   /* where it shows: a picture of the page's own keeps it away in AUTO; the output (TEMPO) does not */
        static const char *const PG[2] = {"EVOLVE", "TEMPO"};
        static const uint8_t WANT[3][2] = {{0, 1}, {1, 1}, {0, 0}};   /* AUTO, ON, OFF: EVOLVE, TEMPO */
        static const uint8_t TAG[3] = {0, LARGE_ON_TAG, LARGE_OFF_TAG};
        for (uint32_t m = 0; m < 3u; m++)
            for (uint32_t k = 0; k < 2u; k++) {
                char what[80];
                LARGE_SAVED = TAG[m];
                ui.home = 0; ui.page = (uint8_t)page_titled(PG[k]); page_entered(); ui.force = 1;
                ui_draw();
                memset(mo_col, 0, sizeof mo_col);
                mo_col[1].used = 1; mo_col[1].hot = 1; str_cpy(mo_col[1].val, "42", sizeof mo_col[1].val);
                snprintf(what, sizeof what, "  %s on %s: %s", (const char *const[]){"AUTO", "ON", "OFF"}[m], PG[k],
                         WANT[m][k] ? "large" : "not");
                bad += check(what, mo_turn() == WANT[m][k]);
            }
        LARGE_SAVED = 0;
    }
    return bad;
}
/* the lit pixels of s drawn at scale sc (ui_mono.c mo_text_s), on a canvas of its own */
static uint32_t text_px(const char *s, int32_t sc)
{
    uint32_t n = 0, i;
    cv_begin(240, 40, MO_BG);
    mo_text_s(s, 0, 0, sc, MO_INK);
    for (i = 0; i < 240u * 40u; i++)
        n += cv_px[i] != swap16(MO_BG);
    return n;
}
/* MENU > TEXT (NORMAL / BOLD) and IDLE (OFF / LANDSCAPE): saved with the favorites in row 8 byte 30 (tag 0xB8, bit 0
 * BOLD, bit 1 LANDSCAPE), any other byte NORMAL and OFF; GROUND's byte 29 and LARGE VALUE's 28 untouched. BOLD: each
 * lit cell of the small font 3 px wide, the large font (sc 2) as it was */
static int test_text_idle_menu(void)
{
    int bad = 0;
    persist_t p;
    uint32_t thin, thin2, i, ok;
    ui_power_on();
    TEXT_IDLE_SAVED = 0;
    thin = text_px("TESSERA 120", 1); thin2 = text_px("TESSERA 120", 2);
    hold(B_HOME);
    ui.menu_sel = MI_TEXT;
    turn(EN_K2, 1);
    bad += check("TEXT: the menu's KNOB 2 right: BOLD", ui.menu == 1 && TEXT_IDLE(TEXT_IDLE_BOLD) &&
                 !TEXT_IDLE(TEXT_IDLE_LAND) && str_eq(menu_value(MI_TEXT, 0, 0), "BOLD"));
    {   /* every lit cell a pixel wider (into a lit neighbour: nothing more), the letters still apart: each 12 px
         * place's last pixel column dark */
        uint32_t bold = text_px("TESSERA 120", 1), gap = 0, y;
        for (i = 11u; i < 240u; i += 12u)
            for (y = 0; y < 40u; y++)
                gap += cv_px[y * 240u + i] != swap16(MO_BG);
        bad += check("  BOLD: the small font's strokes heavier, up to 50 %", bold > thin && bold <= thin + thin / 2u);
        bad += check("  .. the letters 1 px apart", !gap);
        bad += check("  .. the large font as it was", text_px("TESSERA 120", 2) == thin2);
    }
    turn(EN_K2, -1);
    bad += check("  left: NORMAL", !TEXT_IDLE(TEXT_IDLE_BOLD) && !TEXT_IDLE_SAVED && text_px("TESSERA 120", 1) == thin);
    press(B_OCTUP);
    bad += check("  OCT+ toggles: BOLD", TEXT_IDLE(TEXT_IDLE_BOLD));
    ui.menu_sel = MI_IDLE;
    bad += check("IDLE: OFF by default", str_eq(menu_value(MI_IDLE, 0, 0), "OFF"));
    turn(EN_K2, 1);
    bad += check("  KNOB 2 right: LANDSCAPE, BOLD kept", TEXT_IDLE(TEXT_IDLE_LAND) && TEXT_IDLE(TEXT_IDLE_BOLD) &&
                 str_eq(menu_value(MI_IDLE, 0, 0), "LANDSCAPE"));
    memset(&p, 0, sizeof p);
    ux_ground = 1; LARGE_SAVED = LARGE_ON_TAG;
    settings_export(&p);
    bad += check("  saved in row 8 byte 30, GROUND (29) and LARGE VALUE (28) their own",
                 p.favorites.factory[8][30] == (TEXT_IDLE_TAG | 3u) && p.favorites.factory[8][29] == GROUND_LIGHT_TAG &&
                 p.favorites.factory[8][28] == LARGE_ON_TAG);
    TEXT_IDLE_SAVED = 0; ux_ground = 0;
    bad += check("  read back", settings_import(&p, sizeof p) && TEXT_IDLE(TEXT_IDLE_BOLD) && TEXT_IDLE(TEXT_IDLE_LAND) &&
                 ux_ground);
    for (i = ok = 0; i < 256u; i++) {                   /* untagged (the FX key map's 'K' 0x4B among them): off */
        p.favorites.factory[8][30] = (uint8_t)i;
        settings_import(&p, sizeof p);
        ok += ((i & 0xFCu) == TEXT_IDLE_TAG) ? TEXT_IDLE(TEXT_IDLE_BOLD) == !!(i & 1u) && TEXT_IDLE(TEXT_IDLE_LAND) == !!(i & 2u)
                                             : !TEXT_IDLE(TEXT_IDLE_BOLD) && !TEXT_IDLE(TEXT_IDLE_LAND);
    }
    bad += check("  an older record (any other byte): NORMAL, OFF", ok == 256u);
    TEXT_IDLE_SAVED = 0; ux_ground = 0; LARGE_SAVED = 0;
    palette_set(settings.palette);
    ui.menu = 0;
    return bad;
}
/* MENU > IDLE LANDSCAPE: two minutes untouched while playing, LANDSCAPE; the first touch (a button, a key, a knob)
 * only goes back to the page it was on (or HOME); never while stopped, with IDLE OFF, or over the menu */
static int test_idle_land(void)
{
    int bad = 0;
    uint32_t i, ev;
    int16_t v;
    ui_power_on();
    scrn.land = 0;
    TEXT_IDLE_SAVED = 0;
    text_idle_put(TEXT_IDLE_LAND, 1);
    go_title("EVOLVE"); ev = ui.page;
    song.playing = 1;
    frame();
    for (i = 0; i < 7u; i++) { fm1_ms += 17000u; frame(); }   /* 1:59 */
    bad += check("IDLE: 1:59 untouched, still the page", ui.page == ev && !scrn.land);
    fm1_ms += 2000u; frame();
    bad += check("  2:00 playing: LANDSCAPE", !ui.home && cur_page()->graph == GR_LAND && scrn.land);
    for (i = 0; i < 10u; i++) frame();
    bad += check("  .. and it stays", cur_page()->graph == GR_LAND);
    v = TSEL->p[P_MUTE];
    press(B_SEQ);
    bad += check("  a button: back on the page, nothing else done", ui.page == ev && !ui.home && !scrn.land &&
                 TSEL->p[P_MUTE] == v);
    for (i = 0; i < 30u; i++) frame();                  /* (the touch swallowed until let go 300 ms, screen.c) */
    press(B_SEQ);
    bad += check("  .. and its next press acts again (SEQ: GEN)", ui.page != ev);
    ui.home = 1; ui.force = 1; frame();
    fm1_ms += IDLE_MS; frame();
    bad += check("  from HOME: LANDSCAPE", cur_page()->graph == GR_LAND && scrn.land == 2u);
    tessera.macro[0] = 0;
    turn(EN_K1, 1);
    bad += check("  a knob: back HOME, no MACRO moved", ui.home && !scrn.land && !tessera.macro[0]);
    fm1_ms += IDLE_MS; frame();
    tap_key(0);
    bad += check("  a key: back HOME", ui.home && !scrn.land);
    song.playing = 0;
    fm1_ms += IDLE_MS; frame();
    bad += check("  stopped: never", ui.home && !scrn.land);
    song.playing = 1;
    text_idle_put(TEXT_IDLE_LAND, 0);
    fm1_ms += IDLE_MS; frame();
    bad += check("  IDLE OFF: never", ui.home && !scrn.land);
    text_idle_put(TEXT_IDLE_LAND, 1);
    hold(B_HOME);
    fm1_ms += IDLE_MS; frame();
    bad += check("  the menu open: never", ui.menu == 1 && !scrn.land);
    ui.menu = 0; song.playing = 0; TEXT_IDLE_SAVED = 0; scrn.land = 0;
    return bad;
}
/* LARGE VALUE ON: the turned value stays large LARGE_HOLD_MS after the knob stops; AUTO as before (ui.hot_t) */
static int test_large_hold(void)
{
    int bad = 0;
    uint32_t i, m;
    for (m = 0; m < 2u; m++) {
        uint32_t t0, at = 0;
        ui_power_on();
        LARGE_SAVED = m ? LARGE_ON_TAG : 0u;
        go_title("TEMPO"); frame();
        turn(EN_K1, 1);
        t0 = fm1_ms - 200u;                             /* (turn: the frame, then 200 ms) */
        for (i = 0; i < 200u && ui.hot_t; i++) frame();
        at = fm1_ms - t0;
        bad += check(m ? "LARGE VALUE ON: large ~1 s after the knob stops" : "  AUTO: as before (40 frames)",
                     m ? at >= LARGE_HOLD_MS && at < LARGE_HOLD_MS + 40u : at < LARGE_HOLD_MS);
    }
    LARGE_SAVED = 0;
    return bad;
}
/* LANDSCAPE (ui_land.c): notes are drops only while the page shows; stopped and quiet, only the slow ripple draws it again, a ring does */
static uint32_t land_rings(void) { uint32_t n = 0; for (uint32_t i = 0; i < LAND_RIP; i++) n += land.used[i]; return n; }
static int test_landscape(void)
{
    int bad = 0;
    uint32_t sig, i, stars;
    ui_power_on();
    song.playing = 0;
    go_title("PIECE");
    frame();
    trk_note_on(&trk[1], 60, 100);
    bad += check("LANDSCAPE: a note with the page closed is not kept", !land_open && land_ev_at == 0u);
    go_title("LANDSCAPE");
    bad += check("  the page in GLO (Mono look), its scene shown", str_eq(cur_page()->title, "LANDSCAPE") && page_visible(ui.page));
    for (i = 0; i < 300u; i++) frame();                 /* (quiet a while: all the stars) */
    stars = land_stars();
    fm1_ms += 400u - (fm1_ms + 16u) % 400u;             /* (stopped, the reflections ripple a step each 0.4 s) */
    frame();
    sig = mo_signature();
    frame();
    bad += check("  quiet: all the stars, the scene unchanged a frame on", stars == LAND_STARS && mo_signature() == sig);
    trk_note_on(&trk[1], 84, 120);
    trk_note_on(&trk[3], 36, 60);
    frame();
    bad += check("  two notes: two rings, high to the right of low, T4 nearer than T2",
                 land_rings() == 2u && land.x[0] > land.x[1] && land.y[1] > land.y[0]);
    sig = mo_signature();
    frame(); frame(); frame();
    bad += check("  a ring opening: drawn again", mo_signature() != sig);
    for (i = 0; i < 120u; i++) frame();
    bad += check("  gone after its life; the stars thinned by the notes", !land_rings() && land_stars() < LAND_STARS);
    for (i = 0; i < 20u; i++) trk_note_on(&trk[0], 40u + i, 100);
    frame();
    bad += check("  a burst: no more rings than LAND_RIP, the newest kept; only the night's few stars still out",
                 land_rings() == LAND_RIP && land_stars() == LAND_STARS_MIN);
    frame();
    bad += check("  the moon: still where it always was while LENGTH is FREE", land.mx == LAND_MX * 16 && land.my == LAND_MY * 16);
    tessera.pl_length = 1;                              /* (1 minute) */
    go_title("PIECE");
    frame();
    go_title("LANDSCAPE");
    frame();
    bad += check("  a LENGTH, stopped: the moon rising at the left", land.mx == LAND_ML * 16 && land.my == LAND_MB * 16);
    memset(&plan, 0, sizeof plan);
    song.playing = 1;
    bar_n = 0, beat_n = 0;
    plan.at_b = 30u * (uint32_t)FS;                     /* (half the minute played) */
    for (i = 0; i < 400u; i++) frame();
    bad += check("  half the piece played: the moon glided to the top of its arc, half way across",
                 (land.mx >> 4) >= (LAND_ML + LAND_MR) / 2 - 1 && (land.mx >> 4) <= (LAND_ML + LAND_MR) / 2 + 1 &&
                 (land.my >> 4) <= LAND_MT + 1);
    plan.at_b = 60u * (uint32_t)FS;
    plan.ending = 1;
    for (i = 0; i < 300u; i++) frame();
    bad += check("  END STOP's tails: the moon set behind the hills at the right, its reflection gone",
                 (land.my >> 4) > LAND_H + 5 && (land.mx >> 4) >= LAND_MR - 1);
    song.playing = 0;
    i = (uint32_t)land.my;
    for (sig = 0; sig < 50u; sig++) frame();
    bad += check("  stopped: it stays where it was", (uint32_t)land.my == i);
    memset(&plan, 0, sizeof plan);
    song.playing = 1;
    frame();
    bad += check("  played again: rising at the left at once", land.mx == LAND_ML * 16 && land.my == LAND_MB * 16);
    song.playing = 0;
    tessera.pl_length = 0;
    memset(&plan, 0, sizeof plan);
    frame();
    {   /* a fish: once the page has been quiet LAND_FISH_MS, one jump, two dim splashes; a note lets another come */
        uint32_t seen = 0, jumps = 0, was = land.fish;
        trk_note_on(&trk[0], 60, 100);
        frame();
        for (i = 0; i < LAND_FISH_MS / 16u + 200u; i++) {
            frame();
            if (land.fish == 1u && was != 1u) jumps++;
            seen |= land.fish == 1u && land_moving();
            was = land.fish;
        }
        bad += check("  a long silence: a fish jumps, once, drawn again while in the air",
                     jumps == 1u && seen && land.fish == 2u && land_stars() == LAND_STARS);
        for (i = 0; i < 400u; i++) frame();
        bad += check("  then still: no second fish in the same silence", land.fish == 2u && !land_moving());
        trk_note_on(&trk[0], 60, 100);
        frame();
        bad += check("  a note: the next silence may bring one again", land.fish == 0u);
    }
    go_title("PIECE");
    frame();
    i = land_ev_at;
    trk_note_on(&trk[1], 60, 100);
    bad += check("  left: notes not kept again", land_ev_at == i && !land_open);
    return bad;
}
/* LANDSCAPE's places (ui_land.c): a named project's kind of place, what stands on each CHAIN section's shore (one
 * thing a shore, B..D distinct, some bare), the bridge kept clear, still when stopped (the shores meeting:
 * test_land_seam) */
static uint32_t land_name(const char *nm)               /* the place of a project named nm, as LANDSCAPE sees it */
{
    str_cpy(proj_name, nm, sizeof proj_name);
    frame();
    return land_kind();
}
static int test_land_places(void)
{
    int bad = 0, ok;
    uint32_t i, n, sec, k[3] = {0}, cherry = 0, bare = 0, shores = 0, sig;
    int32_t x;
    ui_power_on();
    song.playing = 0;
    tessera_reset();
    go_title("LANDSCAPE");
    bad += check("LANDSCAPE places: CEDAR RAIN islands, UNDERTOW channels, KOTO GARDEN all land",
                 land_name("CEDAR RAIN") == 0u && land_name("UNDERTOW") == 1u && land_name("KOTO GARDEN") == 2u);
    for (ok = 1, sec = 0; sec < 3u; sec++)
        for (x = 0; x < 120; x++) ok &= land_sky(x, sec) > 0;
    bad += check("  all land: no water on any shore; the Buddha on A, no torii", ok && land.el[0] == LE_BUDDHA);
    land_name("CEDAR RAIN");
    bad += check("  CEDAR RAIN (the hero clip): the torii on A where it always stood", land.el[0] == LE_TORII &&
                 land.gx[0] == 60u);
    for (ok = 1, n = 0; n < 600u; n++) {                /* many names: one thing a shore, B..D distinct, the rates */
        char nm[13];
        snprintf(nm, sizeof nm, "PLACE %u", (unsigned)n);
        k[land_name(nm)]++;
        ok &= land.el[0] == (land.kind == 2u ? LE_BUDDHA : LE_TORII);
        for (sec = 1; sec < 4u; sec++) {
            uint32_t e = land.el[sec], j;
            ok &= e == LE_PAGODA || e == LE_LANTERN || e == LE_PINE || e == LE_CHERRY || e == LE_NONE;
            for (j = 1; j < sec; j++) ok &= e == LE_NONE || e != land.el[j];
            cherry += e == LE_CHERRY, bare += e == LE_NONE, shores++;
            ok &= !(e == LE_CHERRY && (land.el[1] == LE_PINE || land.el[2] == LE_PINE || land.el[3] == LE_PINE));
            if (land.kind == 1u && e != LE_NONE)        /* (the bridge: 16 clear columns from what stands by it) */
                ok &= land.gx[sec] + LAND_PIC[e][1] + 16 <= land.bx[sec] - 10 || land.gx[sec] >= land.bx[sec] + 11 + 16;
        }
    }
    bad += check("  600 names: A the torii or (all land) the Buddha; B..D distinct, never two on a shore",
                 ok);
    bad += check("  .. kinds near 5 : 2 : 1, a cherry for the pine about 1 in 6, about 1 shore in 4 bare",
                 k[0] > 320u && k[0] < 420u && k[1] > 110u && k[1] < 190u && k[2] > 45u && k[2] < 110u &&
                 cherry * 18u > shores * 2u / 3u && cherry * 18u < shores * 2u && bare * 4u > shores * 3u / 4u &&
                 bare * 4u < shores * 5u / 4u);
    for (ok = 0, n = 0; n < 600u && !ok; n++) {         /* stopped and quiet: a cherry's petals and a lit lantern hold */
        char nm[13];
        snprintf(nm, sizeof nm, "PLACE %u", (unsigned)n);
        land_name(nm);
        for (sec = 1; sec < 3u; sec++) ok |= land.el[sec] == LE_CHERRY && land.el[3u - sec] == LE_LANTERN;
    }
    for (sec = 1; sec < 3u && land.el[sec] != LE_CHERRY; sec++);
    land.from = land.sec = (uint8_t)sec, land.tt0 = fm1_ms - LAND_TRAV_MS;
    for (i = 0; i < 300u; i++) frame();
    sig = mo_signature();
    for (n = 0, i = 0; i < 100u; i++) {                 /* (1.6 s: only the slow stopped ripple, a step each 0.4 s) */
        frame();
        n += mo_signature() != sig, sig = mo_signature();
    }
    bad += check("  a cherry's shore, stopped and quiet: the petals still, drawn again only as the reflections ripple",
                 ok && n >= 1u && n <= 5u);
    proj_name[0] = 0;
    frame();
    bad += check("  unnamed: nothing on any shore, no bridge", !land.kind && land.el[0] == LE_NONE && land.el[1] == LE_NONE);
    return bad;
}
/* LANDSCAPE's lantern: lit by the music mid-scene, not only as the activity crosses a level (Theo 2026-12-07: it moved
 * only between sections): over a steady stream of notes the glow keeps changing, 4..6, a step each 0.2 s at most;
 * stopped and quiet it settles at 4 (Tessera MIDI: flickers to 5 now and then) */
static int test_land_lantern(void)
{
    int bad = 0, ok = 1;
    uint32_t i, ch = 0, g, was, t0 = 0, seen = 0;
    ui_power_on();
    go_title("LANDSCAPE");
    song.playing = 1;
    for (i = 0; i < 50u; i++) frame();
    was = land_glow();
    for (i = 0; i < 600u; i++) {                        /* (about 8 notes a second, unevenly: a busy middle of a scene) */
        if ((i * 7u + i / 9u * 5u) % 6u == 0u) trk_note_on(&trk[i % 4u], 48u + (i * 5u) % 24u, 90u);
        if (i % 6u == 3u) trk_note_off(&trk[(i + 1u) % 4u], 48u + ((i - 3u) * 5u) % 24u);
        frame();
        g = land_glow();
        seen |= 1u << g;
        ok &= g >= 4u && g <= 6u;
        if (g != was) {
            ok &= (g > was ? g - was : was - g) == 1u && (!ch || fm1_ms - t0 >= 180u);
            ch++, t0 = fm1_ms, was = g;
        }
    }
    bad += check("LANDSCAPE's lantern, a busy scene: the glow keeps changing (4..6, a step each 0.2 s at most)",
                 ok && ch >= 6u && (seen & 0x70u) == 0x70u);
    song.playing = 0;
    for (i = 0; i < 400u; i++) frame();
    bad += check("  stopped and quiet: it settles at 4", land_glow() <= 4u + (uint32_t)TESSERA_MIDI_ONLY);
    return bad;
}
/* LANDSCAPE travelling to a new CHAIN section's shore: the two shores blended where they meet, nothing of the blend
 * left at either end of the travel */
static int test_land_seam(void)
{
    int bad = 0, ok = 1, mid = 0;
    int32_t x;
    ui_power_on();
    song.playing = 0;
    tessera_reset();
    go_title("LANDSCAPE");
    str_cpy(proj_name, "UNDERTOW", sizeof proj_name);
    frame();
    land.from = 0, land.sec = 1;
    land.tt0 = fm1_ms;                                  /* (just set off: A's shore as it was) */
    for (x = 0; x < 120; x++) ok &= land_hill(x) == LAND_H - (land_sky(x, 0) < 0 ? 0 : land_sky(x, 0));
    land.tt0 = fm1_ms - LAND_TRAV_MS;                   /* (arrived: B's as it is) */
    for (x = 0; x < 120; x++) ok &= land_hill(x) == LAND_H - (land_sky(x, 1) < 0 ? 0 : land_sky(x, 1));
    land.tt0 = fm1_ms - LAND_TRAV_MS / 2u;              /* (half way: where they meet, between the two) */
    for (x = 60 - LAND_SEAM; x < 60 + LAND_SEAM; x++) {
        int32_t o = land_sky(x + 60, 0), n = land_sky(x - 60, 1), h = LAND_H - land_hill(x);
        o = o < 0 ? 0 : o, n = n < 0 ? 0 : n;
        mid |= h != (x < 60 ? o : n);
        ok &= h >= (o < n ? o : n) && h <= (o > n ? o : n);
    }
    bad += check("LANDSCAPE travelling A to B: the shores as they were at the start and are at the end, blended between",
                 ok && mid);
    proj_name[0] = 0;
    return bad;
}
/* LANDSCAPE: KNOB 1 to 4 are PERF's MACROs (ui_input.c), the scene in place of their columns; a turned MACRO always
 * shows large across the foot, whatever LARGE VALUE (ui_mono.c mo_turn), and is said as the column (ui_speak.c) */
static int test_land_macros(void)
{
    int bad = 0;
    uint32_t sig, m;
    ui_power_on();
    song.playing = 0;
    tessera_reset();
    scrn.land = 0;
    go_title("LANDSCAPE");
    turn(EN_K1 + 1u, 3);
    turn(EN_K1 + 3u, 200);
    frame();
    bad += check("LANDSCAPE: KNOB 2 MACRO 2 up by 3, KNOB 4 stops at 100", tessera.macro[1] == 3u &&
                 tessera.macro[3] == 100u && !tessera.macro[0] && !tessera.macro[2]);
    bad += check("  the columns are the MACROs (said, shown large)", str_eq(mo_col[1].label, "MACRO 2") &&
                 atoi(mo_col[1].val) == 3 && str_eq(mo_col[1].unit, "%"));
    sig = mo_signature();
    tessera.macro[1] = 41;                              /* (as a learned CC sets it: no ui.force) */
    bad += check("  moved from elsewhere: drawn again", mo_signature() != sig);
    for (m = 0; m < 3u; m++) {                          /* AUTO, ON, OFF: large on LANDSCAPE all the same */
        static const uint8_t TAG[3] = {0, LARGE_ON_TAG, LARGE_OFF_TAG};
        LARGE_SAVED = TAG[m];
        ui.force = 1;
        ui_draw();
        memset(mo_col, 0, sizeof mo_col);
        mo_col[1].used = 1; mo_col[1].hot = 1; str_cpy(mo_col[1].val, "41", sizeof mo_col[1].val);
        bad += check(m == 0u ? "  a MACRO turned: large across the foot (LARGE VALUE AUTO)" :
                     m == 1u ? "  .. ON" : "  .. OFF too (no columns to read it from)", mo_turn() == 1);
    }
    LARGE_SAVED = 0;
    memset(tessera.macro, 0, 4);
    return bad;
}
/* PERF (GLO, Mono look): KNOB k MACRO k, the project's; a mod reads it as a 0..1 source; saved with the project only
 * when one is set (older firmware sees none) */
static int test_perf(void)
{
    int bad = 0;
    uint32_t sig;
    cord_t c = {CS_MACRO2, 3, CD_CUTOFF, 0, 50, 0, 0};
    ui_power_on();
    song.playing = 0;
    tessera_reset();
    go_title("PERF");
    bad += check("PERF: the page in GLO (Mono look), the MACROs at 0", str_eq(cur_page()->title, "PERF") &&
                 page_visible(ui.page) && !tessera.macro[0] && !tessera.macro[3]);
    turn(EN_K1 + 1u, 3);
    turn(EN_K1 + 3u, 200);
    bad += check("  KNOB 2 MACRO 2 up by 3; KNOB 4 stops at 100", tessera.macro[1] == 3u && tessera.macro[3] == 100u &&
                 !tessera.macro[0]);
    cord_set(0, &c);
    tessera.macro[1] = 40;
    bad += check("  a mod reads MACRO 2 as 0..1 whichever track, the project's (no track in its name)",
                 cord_src(CS_MACRO2, 3) == 40 * 32767 / 100 && cord_src(CS_MACRO2, 0) == cord_src(CS_MACRO2, 3) &&
                 !cord_bipolar(CS_MACRO2, 0) && str_eq(cord_src_name(CS_MACRO4), "MACRO 4"));
    frame();
    sig = mo_signature();
    tessera.macro[1] = 41;                              /* (as a learned CC sets it: no ui.force) */
    bad += check("  moved from elsewhere: drawn again", mo_signature() != sig);
    project_save(1);
    tessera.macro[1] = 0; tessera.macro[3] = 0;
    project_load(1);
    bad += check("  saved with the project", tessera.macro[1] == 41u && tessera.macro[3] == 100u);
    {
        project_t *p = &proj_scratch;
        uint32_t len;
        memset(tessera.macro, 0, 4);
        project_capture(p);
        len = tsp_pack(proj_wire_u.raw, p, 1);
        bad += check("  all at 0: no PERF part written", len && tsp_valid(proj_wire_u.raw, len) && !tsp_seen.at[TSP_PERF]);
    }
    cord_clear();
    tessera_reset();
    return bad;
}
/* ROLL turned while playing (B4): its box keeps the seed playing, the one waiting for the bar line dotted under it
 * (and beside it, large, while it turns) until it lands; then that one alone, solid */
static int test_roll_wait(void)
{
    int bad = 0;
    uint32_t tr, sig;
    int32_t s0;
    ui_power_on();
    go_title("GEN");
    tr = song.sel;
    tessera_param_set(tr, TX_MODE, TESS_ENG_TURING);
    frame();
    go_title("EVOLVE");
    s0 = tessera_param_get(tr, TX_EV_SEED);
    song.playing = 1;
    turn(EN_K4, 1);
    frame();
    bad += check("ROLL playing: the seed playing in its box, the one waiting marked (dotted under it)",
                 tessera.roll[tr] == (uint32_t)s0 + 1u && atoi(mo_col[3].val) == s0 && mo_col[3].wait);
    sig = mo_sig;
    turn(EN_K4, 1);
    frame();
    bad += check("  turned on: drawn again (the waiting seed in the signature)", mo_sig != sig && mo_col[3].wait &&
                 atoi(mo_col[3].val) == s0);
    tess_roll_apply(tr);                                /* (the bar line) */
    frame();
    bad += check("  landed: the new seed, solid, nothing waiting", atoi(mo_col[3].val) == s0 + 2 && !mo_col[3].wait);
    turn(EN_K4, 1);
    turn(EN_K4, -1);
    frame();
    bad += check("  turned back to the seed playing: nothing waiting", !tessera.roll[tr] && !mo_col[3].wait);
    stop_transport();
    tessera_param_set(tr, TX_MODE, TESS_ENG_OFF);
    return bad;
}
#endif

/* MENU > TRACK KNOB: LEFT swaps the ALGORITHM and PRESETS knobs' roles; saved with the settings */
static int test_track_knob(void)
{
    int bad = 0;
    persist_t p;
    ui_power_on();
    settings_knob_swap = 0;
    song.sel = 0;
    turn(EN_ALGO, 1);
    bad += check("TRACK KNOB RIGHT (default): ALGORITHM picks the track", song.sel == 1u);
    hold(B_HOME);
    ui.menu_sel = MI_TRACK_KNOB;
    turn(EN_K2, -1);
    bad += check("  the menu's KNOB 2 left: LEFT", ui.menu == 1 && settings_knob_swap == 1u);
    press(B_OCTDN);
    song.sel = 0;
    turn(EN_PRESET, 1);
    bad += check("  LEFT: PRESETS picks the track", !ui.menu && song.sel == 1u);
    turn(EN_ALGO, 1);
    bad += check("  .. and ALGORITHM no longer does", song.sel == 1u);
    memset(&p, 0, sizeof p);
    settings_export(&p);
    settings_knob_swap = 0;
    bad += check("  saved with the settings", settings_import(&p, sizeof p) && settings_knob_swap == 1u);
    p.favorites.factory[15][25] = 0x01u;
    settings_import(&p, sizeof p);
    bad += check("  an older record (no tag): RIGHT", settings_knob_swap == 0u);
    song.sel = 0;
    return bad;
}

/* ------------------------------------------------- the FX hold layer --- */
static void btn_down(uint32_t label) { fm1_in.buttons |= 1u << panel.btn[label]; host_pressed |= 1u << panel.btn[label]; }
static void btn_up(uint32_t label) { fm1_in.buttons &= ~(1u << panel.btn[label]); }
static void key_down(uint32_t k) { fm1_in.notes |= 1u << k; host_notes |= 1u << k; keyboard_block(); }
static void key_up(uint32_t k) { fm1_in.notes &= ~(1u << k); keyboard_block(); }
static void frames(uint32_t ms) { uint32_t i; for (i = 0; i < ms / 16u; i++) frame(); }
static uint32_t gates(void)                        /* voices of every track with their key down */
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NTRK; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].gate != 0;
    return n;
}
static uint32_t white(uint32_t w) { return key_at(0, w); }

static int test_layer(void)
{
    int bad=0,ok;uint32_t i;
#if MELODEE_USB_AUDIO
    /* USB AUDIO: KNOB 2 steps IN+OUT IN OUT OFF, into ua_off_want (main.c applies it 0.6 s after the knob rests: a
     * replug, usb_audio_driver_test.c); the settings keep what the host got */
    ui_power_on();
    ua_off = ua_off_want = 0;
    hold(B_HOME); ui.menu_sel = MI_USB; turn(EN_K2, 1); turn(EN_K2, 1);
    ok = ua_off_want == UA_OFF_PLAY && !ua_off;
    hold(B_HOME);
    ua_off = ua_off_want;                            /* (ua_off_apply) */
    {
        persist_t p = {0};
        p.magic = PERSIST_MAGIC; p.panel = panel;
        settings_export(&p); ua_off = ua_off_want = 0;
        bad += check("menu USB AUDIO (KNOB 2 twice: OUT only): wanted at once, the settings keep it",
                     ok && p.ext.usb_off == UA_OFF_PLAY && settings_import(&p, sizeof p) && ua_off == UA_OFF_PLAY &&
                     ua_off_want == UA_OFF_PLAY);
    }
    ua_off = ua_off_want = 0;
    ua_tracks = ua_tracks_want = 0;
    ui_power_on(); hold(B_HOME); ui.menu_sel = MI_USB_INPUT; turn(EN_K2, 1);
    ok = ua_tracks_want && !ua_tracks && ui.menu;
    press(B_OCTUP); ok &= !ua_tracks_want && ui.menu;
    turn(EN_K2, 1); hold(B_HOME); ua_tracks = ua_tracks_want;
    {
        persist_t p = {.magic = PERSIST_MAGIC, .panel = panel};
        settings_export(&p); ua_tracks = ua_tracks_want = 0;
        bad += check("USB OUTPUT menu and persisted four-track mode",
                     ok && p.favorites.factory[15][26] == 0xA1u && settings_import(&p, sizeof p) && ua_tracks && ua_tracks_want);
        p.favorites.factory[15][26] = 1;
        bad += check("old/unknown USB OUTPUT setting defaults to stereo",
                     settings_import(&p, sizeof p) && !ua_tracks && !ua_tracks_want);
        settings_export(&p);
        bad += check("stereo setting saves without changing PER5 layout",
                     sizeof p == 604 && !p.favorites.factory[15][26]);
        p.favorites.factory[15][26] = 0xA1u;
        usb.up = 1; ua_cap_channels = 2;
        bad += check("live restored USB mode waits for re-enumeration",
                     settings_import(&p, sizeof p) && ua_tracks_want && !ua_tracks && ua_cap_channels == 2);
        usb.up = 0;
    }
    ua_tracks = ua_tracks_want = 0;
    ui_power_on(); hold(B_HOME); ui.menu_sel = MI_USB_VOLUME;
    ok = settings_usb_volume == UA_VOLUME_DEFAULT && ui.menu;
    turn(EN_K2, 3); ok &= settings_usb_volume == 65u;
    turn(EN_K2, 9); ok &= settings_usb_volume == 100u;           /* (stops at 100 %) */
    press(B_OCTUP); ok &= settings_usb_volume == 0u && ui.menu;   /* (OCT+ wraps) */
    turn(EN_K2, -1); ok &= settings_usb_volume == 0u;
    turn(EN_K2, 7); hold(B_HOME);
    {
        persist_t p = {.magic = PERSIST_MAGIC, .panel = panel};
        settings_export(&p); settings_usb_volume = UA_VOLUME_DEFAULT;
        bad += check("USB VOLUME menu: KNOB 2 steps 5 %, OCT+ wraps, the settings keep it",
                     ok && !memcmp(p.favorites.factory[8] + 4, "UV\x01\x23", 4) && settings_import(&p, sizeof p) &&
                     settings_usb_volume == 35u);
        p.favorites.factory[8][7] = 101u;
        bad += check("unknown USB VOLUME setting takes the default",
                     settings_import(&p, sizeof p) && settings_usb_volume == UA_VOLUME_DEFAULT);
        settings_export(&p);
        bad += check("the default USB VOLUME saves nothing", !p.favorites.factory[8][4] && !p.favorites.factory[8][7]);
    }
#endif
    {                                                   /* MIDI LEARN (midi_learn.c, ui_learn.c) */
        ui_power_on(); mlearn_forget();
        hold(B_HOME); ui.menu_sel = MI_MIDI_LEARN; turn(EN_K2, 1);
        ok = !ui.menu && mlearn_on && !mlearn_want.on;
        turn(EN_K1, 1);                                 /* (HOME: the engine's first knob) */
        ok &= mlearn_want.on && mlearn_want.track == song.sel;
        uint32_t pid = mlearn_want.pid, tr = mlearn_want.track;
        midi_event(0xB0, 5, 85, 64); frame();           /* (any channel) */
        ok &= mlearn_count() == 1u && mlearn[0].cc == 85u && mlearn[0].pid == pid && !mlearn_want.on;
        midi_event(0xB0, 5, 64, 127); frame();          /* (the pedal: never learned) */
        ok &= mlearn_count() == 1u;
        midi_event(0xB0, 0, 64, 0);
        hold(B_HOME); hold(B_HOME);                     /* (the menu ends learning) */
        ok &= !mlearn_on && !ui.menu;
        const param_desc_t *d = pid_desc(pid, tr);
        midi_event(0xB0, 9, 85, 0);
        ok &= pid < PID_GLOBAL(0) && trk[tr].p[pid] == d->min;
        midi_event(0xB0, 2, 85, 127);
        ok &= trk[tr].p[pid] == d->max;
        hold(B_HOME); ui.menu_sel = MI_MIDI_LEARN;
        char b[24]; ok &= !strcmp(menu_value(MI_MIDI_LEARN, b, sizeof b), "1 CC");
        turn(EN_K2, -1);                                /* (KNOB 2 left asks first) */
        ok &= mlearn_count() == 1u && ui.menu && !strcmp(menu_value(MI_MIDI_LEARN, b, sizeof b), "FORGET? OCT+");
        press(B_OCTDN); ok &= mlearn_count() == 1u && ui.menu == 1;   /* (OCT-: no, the menu stays) */
        turn(EN_K2, -1); press(B_OCTUP); ok &= !mlearn_count() && ui.menu;
        hold(B_HOME);
        midi_event(0xB0, 2, 85, 0);
        ok &= trk[tr].p[pid] == d->max;                 /* (forgotten: CC 85 is no parameter of the fixed map) */
        bad += check("MIDI LEARN: a knob, then a CC from any channel; the menu ends it, KNOB 2 left asks, OCT+ forgets", ok);
        {                                               /* OCT held layers: a peek let go untouched stays */
            static const char *const PG[5] = {"MIDI OUT", "PIECE", "MODS", "EVOLVE", "ENTRIES"};
            ok = 1;
            for (uint32_t q = 0; q < 5u; q++) {
                go_title(PG[q]); frame();
                btn_down(B_OCTDN); frames(900); btn_up(B_OCTDN); frame(); frame();
                ok &= !ui.home && str_eq(cur_page()->title, PG[q]);
                press(B_OCTDN);
                ok &= !ui.home && str_eq(cur_page()->title, PG[q]);   /* (a tap: nothing open, nothing to go back to) */
            }
            bad += check("OCT- held on MIDI OUT, PIECE, MODS, EVOLVE, ENTRIES and let go untouched: the page stays (a tap too)", ok);
            ok = 1;                                     /* (#519: a knob turned under OCT-, then let go: the page stays) */
            for (uint32_t q = 3; q < 5u; q++) {
                go_title(PG[q]); frame();
                btn_down(B_OCTDN); frame(); turn(EN_K1 + 2u, 1); btn_up(B_OCTDN); frame(); frame();
                ok &= !ui.home && str_eq(cur_page()->title, PG[q]);
            }
            tessera.et_role[2] = 0;
            bad += check("OCT- held on EVOLVE and ENTRIES, a knob turned, let go: the page stays (#519)", ok);
        }
        hold(B_HOME); ui.menu_sel = MI_MIDI_LEARN; turn(EN_K2, 1);
        go_title("PIECE"); frame(); frames(1500);
        ok = mlearn_on && (msg_is("MIDI LEARN ON") || msg_is("OCT- ENDS IT"));   /* (said on the header) */
        press(B_OCTDN);
        bad += check("..learning: the header says so; OCT- ends it, the page stays", ok && !mlearn_on && !ui.home &&
                     str_eq(cur_page()->title, "PIECE") && msg_is("LEARN ENDED"));
    }
    /* release-act: every page button acts when let go */
    {
        static const uint8_t PB[6] = {B_ENV, B_LFO, B_SCL, B_ARP, B_GLO, B_EDIT};
        static const uint8_t PF[6] = {FAM_ENV, FAM_LFO, FAM_SCL, FAM_ARP, FAM_GLO, FAM_EDIT};
        ok = 1;
        for (i = 0; i < 6u; i++) {
            ui_power_on_general();
            btn_down(PB[i]); frame();
            ok &= ui.home;
            btn_up(PB[i]); frame();
            ok &= !ui.home && (PB[i] == B_GLO ? cur_page()->graph == GR_TRK : cur_page()->fam == PF[i]);
            if (PB[i] == B_SCL || PB[i] == B_GLO || PB[i] == B_EDIT)
                continue;                             /* (a layer of their own: held long is a peek) */
            ui_power_on_general();
            hold(PB[i]);                              /* (no layer of their own: a long press is a tap too) */
            ok &= !ui.home && cur_page()->fam == PF[i];
        }
        bad += check("ENV LFO SCL ARP GLO EDIT act when let go, not on press (ENV LFO ARP held long: the same)", ok);
    }
    ui_power_on();
    go_page(GR_ROLL); my_steps(TSEL); ui.cursor = 0;
    btn_down(B_EDIT); frame();
    ok = step_on(&TSEL->step[0]) && ui.cursor == 0;
    btn_up(B_EDIT); frame();
    bad += check("EDIT on STEP opens EDIT when let go, the step kept (Delete note: the note's sheet)",
                 ok && step_on(&TSEL->step[0]) && cur_page()->fam == FAM_EDIT);
    ui_power_on(); hold(B_HOME);
    ok = ui.menu == 1; hold(B_HOME); ok &= !ui.menu;
    go_home(); hold(B_SEQ); ok &= ui.home;
    bad += check("HOME holds (the menu) of 0.7 s; SEQ held opens no page", ok);

    ui_power_on();btn_down(B_FX);frames(800);
    ok=ui.home && !ui.layer && !(kb_mask & (1u<<panel.btn[B_FX]));
    key_down(white(0));frame();ok &= gates()>0 && !kb_layer;
    key_up(white(0));btn_up(B_FX);frame();
    bad += check("FX opens its page on release, with no layer or key capture",ok && !ui.home && cur_page()->fam==FAM_FX && !ui.layer);
    return bad;
}

/* ------------------------------------------------------------ NAME --- */
static void nm_tap(uint32_t k)                    /* a key tapped in NAME: down a frame, up a frame (32 ms) */
{
    fm1_in.notes |= 1u << k; host_notes |= 1u << k; frame();
    fm1_in.notes &= ~(1u << k); frame();
}
static uint32_t nm_black_key(uint32_t f, uint32_t octave)   /* the black key of function f (NB_*: F# G# A# C# D#), octave 0 / 1 */
{
    return key_at(1, f + 5u * octave);
}
static int test_name(void)
{
    int bad = 0, ok;
    uint32_t i, mo;
    char b[16];
    ui_power_on_general();
    go_page(GR_USER);
    ui.uslot = 2;
    sheet_do("Save here");
    up_auto_name(b, TSEL->eng_req, 2);
    bad += check("NAME: USER SAVE into an empty slot opens NAME, prefilled with the automatic name",
                 name_on() && nm.kind == NK_USER_SAVE && nm.slot == 2u && str_eq(nm.s, b) && nm.cur == nm.len);
    for (i = 0; i < 12u; i++) nm_tap(nm_black_key(NB_DEL, 0));
    bad += check("  DELETE removes the character before the cursor, down to empty", nm.len == 0u && nm.cur == 0u && !nm.s[0]);
    /* multi-tap: the same key cycles, another key commits, 0.8 s commits */
    nm_tap(white(0));
    ok = nm.len == 1u && nm.s[0] == 'A' && nm.key == 1u && nm.cur == 0u;
    nm_tap(white(0));
    ok &= nm.s[0] == 'B' && nm.len == 1u;
    nm_tap(white(0));
    bad += check("  a white key types its first letter; tapped again within 0.8 s: the next one, cycling (A B A)",
                 ok && nm.s[0] == 'A' && nm.len == 1u && nm.cur == 0u);
    nm_tap(white(1));
    bad += check("  another key keeps the letter and types its own (A, C)", nm.len == 2u && str_eq(nm.s, "AC") && nm.cur == 1u &&
                 nm.key == 2u);
    frames(800);
    bad += check("  0.8 s without a tap keeps it: the cursor moves on", nm.key == 0u && nm.cur == 2u && str_eq(nm.s, "AC"));
    nm_tap(white(1));
    frames(400);
    nm_tap(white(1));
    bad += check("  a second tap within 0.8 s (0.43 s later) still cycles (C -> D)", str_eq(nm.s, "ACD") && nm.key == 2u);
    frames(800);
    nm_tap(white(4)); nm_tap(white(4)); nm_tap(white(4));   /* IJK: K */
    nm_tap(nm_black_key(NB_SPACE, 1));                       /* SPACE (the upper octave's G#) keeps K first */
    bad += check("  a three-letter key (IJK) cycles to K; SPACE keeps it and adds a space", str_eq(nm.s, "ACDK ") && nm.cur == 5u &&
                 !nm.key);
    nm_tap(nm_black_key(NB_DEL, 1));
    nm_tap(nm_black_key(NB_LEFT, 0));
    nm_tap(nm_black_key(NB_LEFT, 0));
    nm_tap(white(2));                             /* E inserted before D */
    frames(800);
    bad += check("  DELETE, cursor left twice, a letter inserted at the cursor", str_eq(nm.s, "ACEDK") && nm.cur == 3u);
    nm_tap(nm_black_key(NB_RIGHT, 1));
    nm_tap(nm_black_key(NB_RIGHT, 0));
    nm_tap(nm_black_key(NB_RIGHT, 0));
    bad += check("  cursor right stops at the end", nm.cur == 5u);
    /* 123 */
    nm_tap(nm_black_key(NB_MODE, 0));
    nm_tap(white(1)); nm_tap(white(9)); nm_tap(white(15));
    bad += check("  D# switches to 123: one tap, one character (2, 0, +), no cycling", nm.num && str_eq(nm.s, "ACEDK20+") &&
                 nm.cur == 8u && !nm.key);
    nm_tap(nm_black_key(NB_MODE, 1));
    nm_tap(white(15)); nm_tap(white(15)); nm_tap(white(15));
    frames(800);
    bad += check("  back to ABC: the last key (0-.) gives 0, then -, then .", !nm.num && str_eq(nm.s, "ACEDK20+.") && nm.cur == 9u);
    /* the knobs */
    turn(EN_K1, -2);
    turn(EN_K2, 1);
    bad += check("  KNOB 1 moves the cursor, KNOB 2 changes the character there (+ -> SPACE, wrapping)",
                 nm.cur == 7u && str_eq(nm.s, "ACEDK20 ."));
    turn(EN_K2, 5);
    bad += check("  KNOB 2 on: SPACE + 5 = E", nm.s[7] == 'E');
    turn(EN_K1, 9);
    turn(EN_K2, 1);
    bad += check("  KNOB 1 to the end, KNOB 2 adds a character there (A)", str_eq(nm.s, "ACEDK20E.A") && nm.cur == 9u && nm.len == 10u);
    turn(EN_K2, -2);
    bad += check("  .. and turns it back past SPACE to the last symbol (+)", nm.s[9] == '+');
    /* full */
    nm_tap(nm_black_key(NB_RIGHT, 0));
    nm_tap(white(7)); frames(800); nm_tap(white(7)); frames(800);
    ui.msg_t = 0;
    nm_tap(white(7));
    bad += check("  12 characters at most: NAME FULL, nothing typed", nm.len == 12u && msg_is("NAME FULL") && str_eq(nm.s, "ACEDK20E.+PP"));
    /* held DELETE repeats */
    fm1_in.notes |= 1u << nm_black_key(NB_DEL, 0); host_notes |= 1u << nm_black_key(NB_DEL, 0);
    frames(16 * 40);
    fm1_in.notes &= ~(1u << nm_black_key(NB_DEL, 0)); frame();
    bad += check("  DELETE held 0.64 s: one, then it repeats after 0.45 s, every 0.09 s (3 in all)", nm.len == 9u);
    /* the keys never sound, record or send MIDI */
    usb.config = 1; mo = mo_w; song.rec = 1;
    {
        step_t before[NSTEP];
        memcpy(before, TSEL->step, sizeof before);
        key_down(white(3)); key_down(nm_black_key(NB_SPACE, 0)); frame();
        for (i = 0; i < 8u; i++) events_block(CTL);
        ok = !gates() && mo_w == mo && !memcmp(before, TSEL->step, sizeof before) && song.grid == 2u;
        key_up(white(3)); key_up(nm_black_key(NB_SPACE, 0)); frame();
        bad += check("  keys in NAME: no voice, no MIDI, nothing recorded (seq.c: song.grid 2)", ok && mo_w == mo);
    }
    song.rec = 0; usb.config = 0;
    {   /* LEDs: all 27 keys do something; the cycling key blinks */
        uint32_t a, c, t0;
        nm_tap(nm_black_key(NB_DEL, 0)); nm_tap(nm_black_key(NB_DEL, 0));
        nm_tap(white(5));
        t0 = (fm1_ms / 500u + 1u) * 500u;
        fm1_ms = t0; a = name_leds(); fm1_ms = t0 + 250u; c = name_leds();
        nm.t = fm1_ms;                            /* (the letter still cycling) */
        bad += check("  LEDs: every key lit, the cycling key (LM) blinks", ((a | c) == 0x7FFFFFFu) && ((a ^ c) == (1u << white(5))));
    }
    /* cancel */
    {
        uint32_t page = ui.page;
        press(B_OCTDN);
        bad += check("  OCT- cancels: nothing written, back on the USER page", !name_on() && !up_used(2) && ui.page == page && !ui.home);
    }
    /* typing a name and saving it */
    sheet_do("Save here");
    for (i = 0; i < 12u; i++) nm_tap(nm_black_key(NB_DEL, 0));
    nm_tap(white(1)); nm_tap(white(0)); nm_tap(white(0)); nm_tap(nm_black_key(NB_RIGHT, 0));    /* C B */
    nm_tap(nm_black_key(NB_SPACE, 0)); nm_tap(nm_black_key(NB_MODE, 0)); nm_tap(white(1));        /* " 2" */
    nm_tap(nm_black_key(NB_SPACE, 0));                                                           /* a trailing space */
    song.playing = 1;
    press(B_OCTUP);
    bad += check("  OCT+ while playing: STOP TO SAVE, NAME stays", name_on() && msg_is("STOP TO SAVE") && !up_used(2));
    stop_transport();
    press(B_OCTUP);
    up_name(2, b);
    bad += check("  OCT+ stopped: saved as typed, the trailing space dropped (CB 2)", !name_on() && up_used(2) && str_eq(b, "CB 2") &&
                 msg_is("SAVED (RAM)"));
    /* SAVE and EDIT held do nothing in NAME; the FX layer neither */
    sheet_do("Save here"); press(B_OCTUP);        /* (U03 used: OVERWRITE?, YES) */
    bad += check("  overwrite: the dialog, then NAME", name_on() && nm.kind == NK_USER_SAVE);
    ui.msg_t = 0;
    hold(B_SAVE); hold(B_EDIT);
    btn_down(B_FX); frames(600); ok = !ui.layer; btn_up(B_FX); frame();
    bad += check("  EDIT held, FX held: nothing in NAME (no undo, no map, no page)", name_on() && ok && cur_page()->graph == GR_USER &&
                 !ui.msg_t);
    press(B_OCTDN);
    /* rename: the slot's sheet (EDIT itself turns the pages) */
    ui.uslot = 5;
    sheet_do("Rename");
    bad += check("  Rename on an empty slot: EMPTY SLOT", !name_on() && msg_is("EMPTY SLOT") && cur_page()->graph == GR_USER);
    ui.uslot = 2;
    up_load(2);                                   /* (the sound now comes from U03) */
    trk[0].p[P_E0] = 33;                          /* an edit: a rename must not store it */
    sheet_do("Rename");
    bad += check("  Rename on a used slot: NAME with its name", name_on() && nm.kind == NK_USER_RENAME && str_eq(nm.s, "CB 2"));
    nm_tap(nm_black_key(NB_DEL, 0));
    nm_tap(white(10)); nm_tap(white(10));          /* VW: W */
    press(B_OCTUP);
    up_name(2, b);
    bad += check("  OCT+: renamed (CB W), the sound stored there unchanged", !name_on() && str_eq(b, "CB W") &&
                 up_value(up_rec(2), P_E0) != 33 && msg_is("RENAMED (RAM)"));
    sheet_do("Rename");
    for (i = 0; i < 12u; i++) nm_tap(nm_black_key(NB_DEL, 0));
    press(B_OCTUP);
    {
        char au[16];
        up_name(2, b);
        up_auto_name(au, up_rec(2)->engine, 2);
        bad += check("  a name deleted to nothing: the automatic one", str_eq(b, au));
    }
    /* the sound's own name is the prefill */
    trk[0].user = 3;
    ui.uslot = 7;
    sheet_do("Save here");
    up_name(2, b);
    bad += check("  SAVE of a sound that came from U03: prefilled with U03's name", name_on() && str_eq(nm.s, b));
    press(B_OCTDN);
    /* projects */
    go_page(GR_SLOTS);
    song.g[G_SLOT] = 2;
    sheet_do("Save here");
    for (i = 0; i < 4u; i++) { nm_tap(white(7)); nm_tap(white(6)); frames(800); }   /* P N P N .. */
    press(B_OCTUP);
    {
        char pn[16];
        int named = project_name(1, pn);
        bad += check("PROJECT SAVE: NAME, typed, saved: the slot has the name, the project too", named && str_eq(pn, "PNPNPNPN") &&
                     str_eq(proj_name, "PNPNPNPN"));
    }
    proj_name[0] = 0;
    project_load(1);
    bad += check("  loading it brings its name back (the next save's prefill)", str_eq(proj_name, "PNPNPNPN"));
    trk[0].p[P_LEVEL] = 7;
    sheet_do("Rename");
    for (i = 0; i < 4u; i++) nm_tap(nm_black_key(NB_DEL, 1));
    press(B_OCTUP);
    {
        char pn[16];
        project_name(1, pn);
        bad += check("  Rename on a project (PNPN); its music unchanged", str_eq(pn, "PNPN") && stored_param(1, 0, P_LEVEL) != 7 &&
                     msg_is("RENAMED (RAM)"));
    }
    song.g[G_SLOT] = 4;
    sheet_do("Rename");
    bad += check("  Rename on an empty project slot: EMPTY SLOT", !name_on() && msg_is("EMPTY SLOT"));
    song.g[G_SLOT] = 2;
    sheet_do("Rename");
    hold(B_HOME);
    bad += check("  HOME held in NAME: the menu, NAME closed", ui.menu && !name_on());
    hold(B_HOME);
    return bad;
}

/* the EDIT cycle (no ENGINE page: engines are the EDIT layer's) and its memory */
static int engine_cycle(const char *const *want, uint32_t n)   /* EDIT tapped from HOME, then SELECT n - 1 times */
{                                                                 /* (EDIT again: the map, ui_sections.c) */
    uint32_t i;
    int ok = 1;
    go_home(); frame();
    ui.fam_last[FAM_EDIT] = 0;                    /* (the cycle before stopped on its last page: EDIT from its first) */
    for (i = 0; i < n; i++) {
        if (i) turn(EN_SELECT, 1);
        else press(B_EDIT);
        ok &= str_eq(cur_page()->title, want[i]);
    }
    return ok;
}
static int test_edit_cycle(void)
{
    static const char *const CYC_A[] = {"EDIT 1", "EDIT 2", "VOICE", "VOICE"};   /* (SELECT stops at the last) */   /* (VOICE: VOICE 1-3's list) */
    static const char *const CYC_F[] = {"EDIT 1", "EDIT 2", "ALGO", "FREQ", "OUT", "EG RATE", "EG LVL", "SCALE",
                                        "CURVE", "PITCH EG", "PITCH LV", "FM LFO", "FM BEND", "VOICE", "STORE", "STORE"};
    static const char *const CYC_D[] = {"EDIT 1", "EDIT 2", "OP1 ENV", "OP2 ENV", "OP3 ENV", "OP4 ENV",
                                        "OP LEVEL", "VOICE", "VOICE"};
    int bad = 0, ok;
    uint32_t i;
    ui_power_on();
    btn_down(B_EDIT); frame();
    ok = ui.home;
    btn_up(B_EDIT); frame();
    bad += check("EDIT opens EDIT 1, when let go (not on press)", ok && str_eq(cur_page()->title, "EDIT 1"));
    for (i = 0; i < NPAGES; i++)
        ok &= !str_eq(PAGES[i].title, "ENGINE");
    bad += check("no ENGINE page (engines are the EDIT layer's)", ok);
    set_engine_of(TSEL, 6);
    bad += check("EDIT cycle (TRIO): EDIT 1 EDIT 2 VOICE, SELECT stops there", engine_cycle(CYC_A, NELEM(CYC_A)));
    set_engine_of(TSEL, ENGI_FM6);
    bad += check("EDIT cycle (FM6): EDIT 1 EDIT 2, FM6's pages, VOICE, SELECT stops there",
                 TSEL->eng_req == ENGI_FM6 && engine_cycle(CYC_F, NELEM(CYC_F)));
    (void)CYC_D;
    go_title("OP2 ENV"); ui.fam_last[FAM_EDIT] = ui.page;
    set_engine_of(TSEL, 6); frame();
    bad += check("an OP page of a track no longer DIGITAL falls back to EDIT 1", str_eq(cur_page()->title, "EDIT 1"));
    go_title("EDIT 2"); ui.fam_last[FAM_EDIT] = ui.page;
    go_home(); press(B_EDIT);
    bad += check("EDIT remembers its last page (as every family)", str_eq(cur_page()->title, "EDIT 2"));
    return bad;
}

/* SAVE > PROJECT: KNOB 2 BOOT (OFF, A..D: the device's, kept with the settings), SLOT T the template (SAVE keeps the
 * sounds without the patterns, LOAD makes a new project of them on a free slot, no name); power-on (project_boot)
 * loads the BOOT project, else the template; CLK TUNE MIDI ROUT kept as last used (glo_poll, glo_restore) */
static int test_old_storage_ui(void)
{
    int bad = 0; char tag[8], name[16], title[32], detail[40];
    ui_power_on(); stop_transport(); set_engine(9u); up_cache_reset();
    up_rec_t *old = up_rec(0); old->used = UP_USED; old->ver = 1; old->engine = 9u;
    for (uint32_t p = 0; p < NPAGES; p++) if (PAGES[p].graph == GR_USER) { ui.page = (uint8_t)p; break; }
    ui.home = ui.menu = ui.layer = 0; ui.uslot = 0;
    bad += check("old user record appears occupied with OLD FORMAT", slot_row(SK_USER, 0, tag, name) && str_eq(name, "OLD FORMAT"));
    ui.act = 4; act_do(); confirm_text(title, detail);
    bad += check("saving an old user record asks before naming", ui.confirm == CF_OVR_USER && !name_on() && str_eq(detail, "OLD FORMAT"));
    ui_confirm_accept();
    bad += check("old-slot confirmation opens naming without protocol authority", name_on() && !preset_old_write);
    name_close();
    bad += check("cancelled name keeps the old record", up_old(0) && up_rec(0)->ver == 1 && !preset_old_write);
    ui.act = 3; act_do(); ui_confirm_accept();
    bad += check("confirmed old-slot erase clears the record", !up_old(0) && !up_used(0));
    tmpl_old = 1; song.g[G_SLOT] = PROJ_TMPL; go_title("PROJECT"); ui.act = 4; act_do();
    bad += check("saving an old template asks before capture", ui.confirm == CF_OLD_TEMPLATE && tmpl_old);
    ui_confirm_accept();
    bad += check("accepted old template capture clears protection", template_used() && !template_old());
    return bad;
}
static int test_boot_template(void)
{
    int bad = 0, ok;
    uint32_t i;
    char v[16];
    const char *u;
    ui_power_on();
    stop_transport();
    memset(proj_bank_len, 0, sizeof proj_bank_len);
    memset(&tmpl, 0, sizeof tmpl);
    settings_boot = 0;
    go_title("PROJECT");
    song.g[G_SLOT] = 1;
    turn(EN_K2, 1);
    sheet_do("Boot");
    bad += check("PROJECT KNOB 2 to B, its sheet's Boot: BOOT B, the device's (song.g untouched), saved", settings_boot == 2u &&
                 song.g[G_BOOT] == 0 && song.g[G_SLOT] == 2);
    turn(EN_K1, 9);
    param_format(&GP[G_SLOT], song.g[G_SLOT], v, &u);
    bad += check("KNOB 1 past D: SLOT TMPL", song.g[G_SLOT] == PROJ_TMPL && str_eq(v, "TMPL"));
    trk[1].p[P_LEVEL] = 77;
    fm6_fn[1][FN_PBUP] = 7;                              /* (track 2's FM6 bend range: kept too) */
    set_engine_of(&trk[2], ENGI_DRUM);
    trk[2].p[P_E0] = 4;                                  /* (KIT 808) */
    sheet_do("Save as template");
    bad += check("SAVE on TMPL: the template, at once (no NAME, no dialog)", template_used() && !name_on() &&
                 ui.confirm == CF_NONE && (msg_is("TEMPLATE IN RAM") || msg_is("TEMPLATE SAVED")));
    name_rename();
    bad += check("  Rename there: no NAME (the template has no name)", !name_on());
    trk[1].p[P_LEVEL] = 20;
    fm6_fn[1][FN_PBUP] = 2;
    set_engine_of(&trk[2], 6);
    trk[0].step[3].time = ST_NOTE; trk[0].step[3].n = 1; trk[0].step[3].note[0] = 60;
    project_save(0);                                     /* (A used: the template's project goes to B) */
    sheet_do("Load template");
    ok = trk[1].p[P_LEVEL] == 77 && trk[2].eng_req == ENGI_DRUM && trk[2].p[P_E0] == 4 && fm6_fn[1][FN_PBUP] == 7u;
    for (i = 0; i < NTRK; i++)
        ok &= seq_is_empty(&trk[i]);
    bad += check("LOAD on TMPL: its sounds, every pattern empty, SLOT on a free slot (B)", ok &&
                 msg_is("TEMPLATE LOADED") && song.g[G_SLOT] == 2 && proj_cur == PROJ_NO_SLOT);
    trk[1].p[P_LEVEL] = 30;
    project_save(1);                                     /* B: LEVEL 30 */
    trk[1].p[P_LEVEL] = 99;
    settings_boot = 2;
    bootguard.failed = 0;
    project_boot();
    bad += check("power-on, BOOT B: project B, SLOT B", trk[1].p[P_LEVEL] == 30 && song.g[G_SLOT] == 2 && proj_cur == 1u);
    settings_boot = 3;                                   /* C: empty */
    project_boot();
    bad += check("  BOOT C empty: the template, SLOT on a free slot (C)", trk[1].p[P_LEVEL] == 77 && song.g[G_SLOT] == 3);
    trk[1].p[P_LEVEL] = 99;
    bootguard.failed = 1;
    settings_boot = 2;
    project_boot();
    bad += check("  a boot that crashed before: the project skipped (BOOT PROJ SKIP)", trk[1].p[P_LEVEL] == 99 &&
                 msg_is("BOOT PROJ SKIP"));
    bootguard.failed = 0;
    {   /* the settings keep BOOT and the kept GLO values; the template follows them in the record */
        persist_t p = {0};
        p.magic = PERSIST_MAGIC; p.panel = panel;
        song.g[G_TUNE] = 7; song.g[G_ROUTE] = 4;
        song.playing = 0;
        glo_poll();
        ok = settings_glo[1] == 7 && settings_glo[3] == 4;
        settings_export(&p);
        settings_boot = 0; memset(settings_glo, 0, sizeof settings_glo); song.g[G_TUNE] = 0; song.g[G_ROUTE] = 0;
        ok &= settings_import(&p, sizeof p) == 1 && settings_boot == 2u && settings_glo[1] == 7;
        glo_restore();
        bad += check("BOOT and CLK TUNE MIDI ROUT kept with the settings, restored at power-on", ok &&
                     song.g[G_TUNE] == 7 && song.g[G_ROUTE] == 4);
    }
    {   /* BOOT LAST: the slot last saved to or loaded boots; older firmware reads ext.boot, that slot */
        persist_t p = {0};
        const uint32_t k = 1;                            /* (PROJECT's knobs: SLOT, BOOT, LOAD, SAVE) */
        settings_boot = 0; settings_boot_last = 0;
        song.g[G_SLOT] = 2;
        go_title("PROJECT");
        for (i = 0; i < 6u; i++) edit_param(k, 1);
        param_format(&GP[G_BOOT], pid_get(PID_GLOBAL(G_BOOT), 0), v, &u);
        bad += check("BOOT past D: LAST, from SLOT (B)", settings_boot_last && settings_boot == 2u && str_eq(v, "LAST"));
        trk[1].p[P_LEVEL] = 41;
        project_save(3);                                 /* D */
        bad += check("  a save to D: BOOT follows to D", settings_boot_last && settings_boot == 4u);
        project_load(1);
        bad += check("  a load of B: back to B", settings_boot == 2u && trk[1].p[P_LEVEL] == 30);
        trk[1].p[P_LEVEL] = 99;
        project_boot();
        bad += check("  power-on: B, the last loaded", trk[1].p[P_LEVEL] == 30 && proj_cur == 1u);
        p.magic = PERSIST_MAGIC; p.panel = panel;
        settings_export(&p);
        ok = p.ext.boot == 2u && p.favorites.factory[1][2] == BOOTLAST_TAG;
        settings_boot = 0; settings_boot_last = 0;
        ok &= settings_import(&p, sizeof p) == 1 && settings_boot_last && settings_boot == 2u;
        bad += check("  kept with the settings: ext.boot the slot (older firmware boots it), LAST tagged apart", ok);
        sheet_do("Boot");
        bad += check("  the sheet's Boot on a slot: BOOT that slot, LAST off", !settings_boot_last);
        edit_param(k, -1);
        edit_param(k, 1);
        settings_boot_last = 0;
    }
    settings_boot = 0;
    memset(&tmpl, 0, sizeof tmpl);
    memset(proj_bank_len, 0, sizeof proj_bank_len);
    return bad;
}

/* BPM and SWG: SEQ > TEMPO, the project's (saved and loaded with it); SELECT never sets the BPM: it turns the open
 * section's pages both ways (stopping at the ends) and moves the cursor on STEP */
static int test_tempo_select(void)
{
    int bad = 0, ok;
    ui_power_on();
    stop_transport();
    go_title("ENTRIES");
    turn(EN_SELECT, 1);
    if (UT_MOVES) {                                   /* (8 tracks: MOVES after ENTRIES) */
        ok = str_eq(cur_page()->title, "MOVES");
        turn(EN_SELECT, 1);
    } else
        ok = 1;
    ok &= song.g[G_BPM] == 120 && str_eq(cur_page()->title, "CHAIN");
    turn(EN_SELECT, 1);
    ok &= str_eq(cur_page()->title, "PIECE");
    turn(EN_SELECT, 1);
    ok &= str_eq(cur_page()->title, "SYSTEM");
    turn(EN_SELECT, 1);
    ok &= str_eq(cur_page()->title, "MIDI IN");
    turn(EN_SELECT, 1);
    ok &= str_eq(cur_page()->title, "MIDI OUT");
    turn(EN_SELECT, 1);
    ok &= str_eq(cur_page()->title, "MIDI OUT");                /* (the last: SELECT stops, GLO's button wraps) */
    turn(EN_SELECT, -1);
    ok &= str_eq(cur_page()->title, "MIDI IN");
    go_title("MIXER");
    turn(EN_SELECT, -1);
    bad += check("SELECT on GLO: ENTRIES -> CHAIN -> PIECE -> SYSTEM -> MIDI IN -> MIDI OUT, stops at both ends; the BPM untouched",
                 ok && str_eq(cur_page()->title, "MIXER") && song.g[G_BPM] == 120);
    go_title("NOTES");
    cursor_set(4);
    turn(EN_SELECT, 1);
    ok = !str_eq(cur_page()->title, "NOTES") && ui.cursor == 4u;
    turn(EN_SELECT, -1);
    turn(EN_K1, 3);
    bad += check("SELECT on NOTES turns the page (and back); KNOB 1 moves through the steps",
                 ok && ui.cursor == 7u && str_eq(cur_page()->title, "NOTES"));
    go_title("TEMPO");
    turn(EN_K1, 4);
    turn(EN_K2, 10);
    ok = song.g[G_BPM] == 124 && song.g[G_SWING] == 10 && cur_page()->fam == FAM_SEQ;
    memset(proj_bank_len, 0, sizeof proj_bank_len);
    memset(proj_bank_slot, 0, sizeof proj_bank_slot);
    project_save(2);
    song.g[G_BPM] = 90;
    song.g[G_SWING] = 0;
    project_load(2);
    bad += check("SEQ > TEMPO: BPM and SWG, saved and loaded with the project", ok && song.g[G_BPM] == 124 &&
                 song.g[G_SWING] == 10);
    memset(proj_bank_len, 0, sizeof proj_bank_len);
    memset(proj_bank_slot, 0, sizeof proj_bank_slot);
    return bad;
}

/* GLO > MIDI IN KNOB 1: the MIDI column shows USB's or TRS's status (both inputs play), RX for 250 ms after input */
static int test_midi_status(void)
{
    int bad = 0, ok;
    ui_power_on();
    go_title("MIDI IN");
    song.g[G_MIDI] = 0;
    turn(EN_K1, 1);
    ok = song.g[G_MIDI] == 1;
    turn(EN_K1, -1);
    bad += check("MIDI IN KNOB 1: TRS's status, then USB's", ok && song.g[G_MIDI] == 0);
    midi_rx_recent(0);                                   /* (what came before: seen) */
    fm1_ms += 1000;
    ok = !midi_rx_recent(0);
    usb.rx_pkts++;
    ok &= midi_rx_recent(0);
    fm1_ms += 300;
    bad += check("  USB RX for 250 ms after a packet", ok && !midi_rx_recent(0));
    return bad;
}

/* SAVE + REC: the project back to its slot at once ("SAVED B"); playing: stopped first, then saved; a new project:
 * PROJECT on a free slot, SAVE picked; neither button does its own thing (no page, no undo, no arming) */
static int test_quick_save(void)
{
    int bad = 0, i;
    ui_power_on();
    stop_transport();
    memset(proj_bank_len, 0, sizeof proj_bank_len);
    memset(proj_bank_slot, 0, sizeof proj_bank_slot);
    project_save(1);
    trk[0].p[P_LEVEL] = 55;
    btn_down(B_SAVE); frame();
    btn_down(B_REC); frame();
    btn_up(B_REC); btn_up(B_SAVE); frame();
    bad += check("SAVE + REC: back into B at once, SAVED B; no SAVE page, no arming", stored_param(1, 0, P_LEVEL) == 55 &&
                 msg_is("SAVED B") && ui.home && !song.rec);
    trk[0].p[P_LEVEL] = 66;
    song.playing = 1;
    btn_down(B_REC); frame();
    btn_down(B_SAVE); frame();
    btn_up(B_SAVE); btn_up(B_REC); frame();
    bad += check("  REC + SAVE while playing: the transport stops first", transport_req == 2u && stored_param(1, 0, P_LEVEL) == 55);
    song.playing = 0;
    transport_req = 0;
    for (i = 0; i < 3; i++)
        frame();
    bad += check("  .. then the save", stored_param(1, 0, P_LEVEL) == 66 && msg_is("SAVED B"));
    project_load(1);
    proj_cur = PROJ_NO_SLOT;
    btn_down(B_SAVE); frame();
    btn_down(B_REC); frame();
    btn_up(B_REC); btn_up(B_SAVE); frame();
    bad += check("  a new project: PROJECT on a free slot (A), SAVE picked", !ui.home && cur_page()->graph == GR_SLOTS &&
                 song.g[G_SLOT] == 1 && ui.act == 4u && msg_is("NEW: PICK SLOT"));
    memset(proj_bank_len, 0, sizeof proj_bank_len);
    memset(proj_bank_slot, 0, sizeof proj_bank_slot);
    return bad;
}

/* Physical hold controls: SAVE writes once; EDIT owns undo without a navigation layer. */
static int test_save_edit_holds(void)
{
    int bad = 0, ok;
    ui_power_on(); stop_transport();
    project_save(1);
    trk[0].p[P_LEVEL] = 53;
    btn_down(B_SAVE); frame(); frames(800);
    ok = stored_param(1, 0, P_LEVEL) == 53 && msg_is("SAVED B") && ui.home;
    trk[0].p[P_LEVEL] = 61; frames(800);
    btn_up(B_SAVE); frame();
    bad += check("hold SAVE saves the current slot once, release leaves the page unchanged",
                 ok && stored_param(1, 0, P_LEVEL) == 53 && ui.home && !song.rec);
    hold(B_SAVE);
    bad += check("a fresh SAVE hold saves the next edit", stored_param(1, 0, P_LEVEL) == 61);
    song.playing = 1; trk[0].p[P_LEVEL] = 72;
    hold(B_SAVE);
    ok = transport_req == 2u && stored_param(1, 0, P_LEVEL) == 61;
    song.playing = 0; transport_req = 0; frame();
    bad += check("hold SAVE while playing stops transport then saves the project",
                 ok && stored_param(1, 0, P_LEVEL) == 72 && msg_is("SAVED B"));
    ui_power_on(); stop_transport();
    hold(B_SAVE);
    bad += check("hold SAVE for an unsaved project opens its slot chooser without writing",
                 cur_page()->graph == GR_SLOTS && ui.act == 4 && !project_used(0) && !project_used(1));
    ui_power_on_general();
    undo_clear();
    track_t before = *TSEL;
    turn(EN_PRESET, 1); uint32_t preset = TSEL->preset;
    project_save(1); hold(B_SAVE);
    bad += check("hold SAVE preserves the sound and its undo history", TSEL->preset == preset);
    btn_down(B_EDIT); frame(); frames(800);
    ok = same_sound(TSEL, &before) && !ui.ly && !ui.layer && ui.home;
    frames(800); btn_up(B_EDIT); frame();
    bad += check("hold EDIT undoes once and never opens a navigation layer or page",
                 ok && same_sound(TSEL, &before) && ui.home && !ui.ly && !ui.layer);
    int16_t octave = song.octave;
    btn_down(B_EDIT); frame(); press(B_OCTUP); btn_up(B_EDIT); frame();
    bad += check("EDIT + OCT+ redoes on Stage without octave changes or a sheet",
                 TSEL->preset == preset && song.octave == octave && ui.home && !pop.on);
    btn_down(B_OCTDN); frame(); btn_down(B_EDIT); frame();
    btn_up(B_EDIT); frame(); btn_up(B_OCTDN); frame();
    bad += check("OCT- then EDIT also undoes without an EDIT page tap", same_sound(TSEL, &before) && ui.home);
    ui_power_on_general();
    btn_down(B_EDIT); frame(); btn_up(B_EDIT); frame();
    btn_down(B_EDIT); frame(); btn_up(B_EDIT); frame();
    bad += check("double-tap EDIT keeps normal tap navigation without locking a layer", !ui.lock && !ui.ly && !ui.layer && !ui.home);
    ui_power_on_general();
    btn_down(B_EDIT); frame(); key_down(white(0)); frame();
    bad += check("EDIT no longer captures playing keys for held navigation", gates() > 0 && !kb_layer && !ui.layer);
    key_up(white(0)); btn_up(B_EDIT); frame();
    return bad;
}

/* REC + PLAY: armed and playing at once, REC's release no tap (no disarm); REC held: Capture */
static int test_rec_gestures(void)
{
    int bad = 0;
    ui_power_on();
    stop_transport();
    song.rec = 0;
    btn_down(B_REC); frame();
    press(B_PLAY);
    btn_up(B_REC); frame();
    bad += check("REC + PLAY: the track armed, the transport starting, REC's release no disarm",
                 (song.rec & 1u) && transport_req == 1u && msg_is("RECORDING"));
    stop_transport();
    transport_req = 0;
    song.rec = 0;
    hold(B_REC);
    bad += check("REC held: Capture, nothing armed", !song.rec && !transport_req && msg_is("NOTHING PLAYED"));
    go_home();
    press(B_REC);
    bad += check("REC tapped: armed, transport remains stopped", (song.rec & 1u) && transport_req == 0u && ui.home);
    stop_transport();
    transport_req = 0;
    song.rec = 0;
    return bad;
}

/* LIGHTS (menu): the keys that play glow (QNT OFF: the scale's notes; a layout: the keys not silent; a kit: every
 * key), a key sounding is bright (pressed, its note held by MIDI on the track, or the track's sequence playing it as
 * NOTE LIGHTS asks: OFF, STEP, ALL), the idle buttons glow; OFF: as 1.0 */
static uint32_t key_light(uint32_t id)                   /* 2 bright, 1 dim, 0 dark (led id: key k = 14 + k) */
{
    uint8_t q = led_pos[id];
    if (q == 0xFF)
        return 0;
    return (fm1_led[q >> 3] >> (q & 7u)) & 1u ? 2u : (fm1_led_dim[0][q >> 3] >> (q & 7u)) & 1u ? 1u : 0u;
}
static int test_key_lights(void)
{
    int bad = 0, ok;
    uint32_t k, c = 60u - 53u, cs = 61u - 53u;          /* the keys C4 and C#4 */
    ui_power_on();
    ui_leds();                                           /* (its led_pos_init first: then a map of the test's own, */
    for (k = 0; k < 41u; k++)                            /* the host's FM1_KEYMAP being empty) */
        led_pos[k] = (uint8_t)((k % FM1_NCOL) << 3 | (1u + k / FM1_NCOL));
    settings_lights = LIGHTS_MID;
    TSEL->p[P_QUANT] = Q_OFF;
    TSEL->p[P_ROOT] = 0;
    TSEL->p[P_SCALE] = 1;                                /* (C major) */
    frame(); ui_leds();
    bad += check("LIGHTS MID, QNT OFF C MAJ: C glows, C# dark, the dim plane at 1/4, idle buttons glow",
                 key_light(14u + c) == 1u && !key_light(14u + cs) && fm1_led_dim_mask[0] == 3u &&
                 ((fm1_led_dim[1][led_pos[panel.btn[B_LFO]] >> 3] >> (led_pos[panel.btn[B_LFO]] & 7u)) & 1u));
    fm1_in.notes |= 1u << cs;
    frame(); ui_leds();
    bad += check("  a key held bright, out of the scale too", key_light(14u + cs) == 2u);
    fm1_in.notes = 0;
    midi_event(0x90, 0, 64, 100);
    frame(); ui_leds();
    bad += check("  MIDI holding E4 on the track: its key bright", key_light(14u + 64u - 53u) == 2u);
    midi_event(0x80, 0, 64, 0);
    frame(); ui_leds();
    bad += check("  .. and back to its glow when it is let go", key_light(14u + 64u - 53u) == 1u);
    {   /* NOTE LIGHTS: the track's sequence playing E4, within its gate (seq.c seq_notes) */
        uint32_t e4 = 14u + 64u - 53u;
        uint8_t mode0 = tessera.mode[0];
        TSEL->seq_notes[0] = 64u; TSEL->seq_n = 1; song.playing = 1;
        NLIGHT_SAVED = 0;
        frame(); ui_leds();
        bad += check("  NOTE LIGHTS OFF (the default): a step playing E4 leaves its key glowing", key_light(e4) == 1u);
        NLIGHT_SAVED = NLIGHT_STEP_TAG;
        frame(); ui_leds();
        bad += check("  NOTE LIGHTS STEP: a step playing E4, its key bright", key_light(e4) == 2u);
        tessera.mode[0] = TESS_ENG_TURING;
        frame(); ui_leds();
        bad += check("  .. a generator playing E4: its key glowing", key_light(e4) == 1u);
        NLIGHT_SAVED = NLIGHT_ALL_TAG;
        frame(); ui_leds();
        bad += check("  NOTE LIGHTS ALL: the generator's E4 bright", key_light(e4) == 2u);
        tessera.mode[0] = mode0;
        frame(); ui_leds();
        bad += check("  .. and a step's", key_light(e4) == 2u);
        TSEL->seq_n = 0;                                 /* (its gate over: seq.c seq_release) */
        frame(); ui_leds();
        bad += check("  .. back to its glow when the note's gate ends", key_light(e4) == 1u);
        TSEL->seq_n = 1; song.playing = 0;
        frame(); ui_leds();
        bad += check("  .. and nothing lit stopped", key_light(e4) == 1u);
        TSEL->seq_n = 0;
        NLIGHT_SAVED = 0;
    }
    TSEL->p[P_QUANT] = Q_WHITE;
    frame(); ui_leds();
    for (k = 0, ok = 1; k < 27u; k++)
        ok &= key_light(14u + k) == (key_black(k) ? 0u : 1u);
    bad += check("QNT WHITE: the white keys glow, the black ones (silent) dark", ok);
    set_engine_of(TSEL, ENGI_DRUM);
    frame(); ui_leds();
    for (k = 0, ok = 1; k < 27u; k++)
        ok &= key_light(14u + k) == 1u;
    bad += check("a DRUM kit: every key glows", ok);
    settings_lights = LIGHTS_OFF;
    frame(); ui_leds();
    for (k = 0, ok = 1; k < 27u; k++)
        ok &= !key_light(14u + k);
    for (k = 0; k < FM1_NCOL; k++)
        ok &= !fm1_led_dim[1][k];
    bad += check("LIGHTS OFF: no glow, keys or buttons (as Felucca 1.0)", ok);
    settings_lights = LIGHTS_FULL;
    frame(); ui_leds();
    bad += check("LIGHTS FULL: the dim plane every frame", fm1_led_dim_mask[0] == 0u && key_light(14u) == 1u);
    {   /* kept with the settings */
        persist_t p = {0};
        p.magic = PERSIST_MAGIC; p.panel = panel;
        settings_export(&p); settings_lights = LIGHTS_MID;
        bad += check("  LIGHTS kept with the settings", settings_import(&p, sizeof p) && settings_lights == LIGHTS_FULL);
    }
    settings_lights = LIGHTS_AUTO;                       /* AUTO: MID while touched, all dark after 30 s untouched */
    fm1_in.notes |= 1u << cs;
    frame();
    fm1_in.notes = 0;
    frame(); ui_leds();
    bad += check("LIGHTS AUTO, just touched: as MID (C glows, the dim plane at 1/4, idle buttons glow)",
                 key_light(14u + c) == 1u && fm1_led_dim_mask[0] == 3u &&
                 ((fm1_led_dim[1][led_pos[panel.btn[B_LFO]] >> 3] >> (led_pos[panel.btn[B_LFO]] & 7u)) & 1u));
    fm1_ms += LIGHTS_AUTO_MS - 100u;
    frame(); ui_leds();
    bad += check("  29.9 s untouched: still lit", key_light(14u + c) == 1u);
    fm1_ms += 200u;
    frame(); ui_leds();
    for (k = 0, ok = 1; k < FM1_NCOL; k++)
        ok &= !fm1_led[k] && !fm1_led_dim[0][k] && !fm1_led_dim[1][k] && !fm1_led_dim[2][k];
    bad += check("  30 s untouched: every light dark", ok);
    song.playing = 1;
    frame(); ui_leds();
    for (k = 0, ok = 1; k < FM1_NCOL; k++)
        ok &= !fm1_led[k];
    bad += check("  .. the transport running too (PLAY dark)", ok);
    song.playing = 0;
    fm1_in.notes |= 1u << cs;
    frame(); ui_leds();
    bad += check("  the first touch lights them again", key_light(14u + cs) == 2u && key_light(14u + c) == 1u);
    fm1_in.notes = 0;
    frame();
    {
        persist_t p = {0};
        p.magic = PERSIST_MAGIC; p.panel = panel;
        settings_export(&p); settings_lights = LIGHTS_MID;
        bad += check("  AUTO kept with the settings", settings_import(&p, sizeof p) && settings_lights == LIGHTS_AUTO);
    }
    {   /* MENU > NOTE LIGHTS: KNOB 2 OFF, STEP, ALL; saved with the favorites (row 8 byte 31, tagged) */
        persist_t p;
        ui_power_on();
        NLIGHT_SAVED = 0;
        hold(B_HOME);
        ui.menu_sel = MI_NLIGHT;
        turn(EN_K2, 1);
        bad += check("NOTE LIGHTS: the menu's KNOB 2 right: STEP", ui.menu == 1 && NLIGHT_MODE == NLIGHT_STEP);
        turn(EN_K2, 1);
        turn(EN_K2, 1);
        bad += check("  right twice: ALL, and stays", NLIGHT_MODE == NLIGHT_ALL);
        press(B_OCTUP);
        bad += check("  OCT+ steps round: OFF", NLIGHT_MODE == NLIGHT_OFF);
        turn(EN_K2, 1);
        memset(&p, 0, sizeof p);
        settings_export(&p);
        NLIGHT_SAVED = 0;
        bad += check("  saved with the settings", settings_import(&p, sizeof p) && NLIGHT_MODE == NLIGHT_STEP);
        p.favorites.factory[8][31] = 0x01u;
        settings_import(&p, sizeof p);
        bad += check("  an older record (no tag): OFF", NLIGHT_MODE == NLIGHT_OFF);
        ui.menu = 0;
    }
    settings_lights = LIGHTS_MID;
    led_pos_init();
    return bad;
}
#if MELODEE_LOOK
/* LANDSCAPE (as itself or IDLE's; a user on 3.7.5: keys flashing fast with LIGHTS LOW): GLO's keys calm, no
 * blinking; the tracks' black keys at the LIGHTS level (dark at OFF), only what is engaged bright; MIXER's map blinks */
static int test_land_lights(void)
{
    int bad = 0, ok;
    uint32_t k;
    ui_power_on();
    ui_leds();
    for (k = 0; k < 41u; k++)                            /* (key_light's map, as test_key_lights) */
        led_pos[k] = (uint8_t)((k % FM1_NCOL) << 3 | (1u + k / FM1_NCOL));
    {
        uint32_t t0, lit[2] = {0, 0}, br[2] = {0, 0}, bl = 0, dm = 0, i;
        settings_lights = LIGHTS_LOW;
        go_page(GR_LAND);
        for (t0 = 0; t0 < 2u; t0++) {
            fm1_ms += 250u; frame(); ui_leds();
            for (k = 0; k < 27u; k++)
                if (key_light(14u + k)) { lit[t0] |= 1u << k; if (key_light(14u + k) == 2u) br[t0] |= 1u << k; }
        }
        for (k = 0, i = 0; k < 27u; k++)
            if (key_black(k) && key_place(k) < UI_NT) { bl |= 1u << k; i++; }
        for (k = 0; k < 27u; k++)
            if (key_light(14u + k) == 1u) dm |= 1u << k;
        bad += check("LANDSCAPE, LIGHTS LOW: the same keys lit 250 ms apart (no blinking), none bright",
                     lit[0] == lit[1] && !br[0] && !br[1]);
        bad += check("  the four tracks' black keys glow at LOW, nothing else", dm == bl && i == 4u &&
                     fm1_led_dim_mask[0] == LIGHTS_MASK[LIGHTS_LOW]);
        settings_lights = LIGHTS_OFF;
        frame(); ui_leds();
        for (k = 0, ok = 1; k < 27u; k++)
            ok &= !key_light(14u + k);
        bad += check("  LIGHTS OFF: every key dark", ok);
        frame();
        tessera.hold = 1;                                /* (as latched: frame() reads it from the keys) */
        ui_leds();
        for (k = 0, i = 0; k < 27u; k++)
            i += key_light(14u + k) == 2u;
        bad += check("  HOLD on: its key alone bright (engaged)", i == 1u);
        tessera.hold = 0;
        settings_lights = LIGHTS_LOW;
        go_page(GR_TRK);
        for (t0 = 0; t0 < 2u; t0++) {
            fm1_ms += 250u; frame(); ui_leds();
            for (k = 0, lit[t0] = 0; k < 27u; k++)
                lit[t0] |= (key_light(14u + k) == 2u) << k;
        }
        bad += check("  MIXER: its map still blinks", lit[0] != lit[1]);
        settings_lights = LIGHTS_OFF;
        for (t0 = 0; t0 < 2u; t0++) {
            fm1_ms += 250u; frame(); ui_leds();
            for (k = 0, lit[t0] = 0; k < 27u; k++)
                lit[t0] |= (key_light(14u + k) == 2u) << k;
        }
        bad += check("  MIXER, LIGHTS OFF: no blinking, the tracks' keys lit (their state)", lit[0] == lit[1] && lit[0] == bl);
        go_page(GR_PERF);
        for (t0 = 0; t0 < 2u; t0++) {
            fm1_ms += 250u; frame(); ui_leds();
            for (k = 0, lit[t0] = 0; k < 27u; k++)
                lit[t0] |= (key_light(14u + k) == 2u) << k;
        }
        bad += check("  PERF, LIGHTS OFF: the same", lit[0] == lit[1] && lit[0] == bl);
    }
    settings_lights = LIGHTS_MID;
    led_pos_init();
    return bad;
}
#endif

/* FM6's pages (params.c fm6_page_desc / fm6_page_put): the PRESETS knob picks the operator of the operator pages, a
 * knob edits that operator in the track's patch, ON switches it (fm6_on), the function settings are the track's and
 * go with the project; STORE writes the patch into bank slot KNOB 1 and PTCH follows it, not while playing; INIT */
static int test_fm6_pages(void)
{
    int bad = 0;
    uint32_t tr;
    uint8_t *op2, crs;
    char a[12], b[12];
    uint8_t pk[FM6_PACKED], v[FP_SIZE + 1u];
    ui_power_on();
    stop_transport();
    set_engine_of(TSEL, ENGI_FM6);
    tr = song.sel;
    ui.home = 1;
    memcpy(v, fm6_patch[tr], FP_SIZE);
    memcpy(v + FP_NAME, "MY VOICE  ", 10);
    fm6_set_patch(tr, v);
    TSEL->p[P_E6] = 0;
    turn(EN_K4, 20);
    bad += check("FM6 home knob 4 changes DTUN and keeps the imported voice",
                 TSEL->p[P_E6] == 20 && !TSEL->p[P_E7] && !memcmp(v, fm6_patch[tr], FP_SIZE));
    turn(EN_K4, -20);
    bad += check("FM6 home knob 4 returns DTUN to neutral without replacing the voice",
                 !TSEL->p[P_E6] && !memcmp(v, fm6_patch[tr], FP_SIZE));
    go_title("FREQ");
    fm6_opsel = 0;
    turn(EN_PRESET, 1);
    bad += check("FM6 FREQ: PRESETS picks the operator (OP2)", fm6_opsel == 1u && TSEL->eng_req == ENGI_FM6);
    op2 = &fm6_patch[tr][4u * FP_OP];                    /* (the patch keeps operator 6 first) */
    crs = op2[FP_FC];
    turn(EN_K1, crs < 20u ? 2 : -2);
    bad += check("  KNOB 1: OP2's CRS in the patch", op2[FP_FC] == (uint8_t)(crs < 20u ? crs + 2u : crs - 2u));
    go_title("OUT");
    turn(EN_K4, -1);
    bad += check("  OUT ON off: OP2's switch (fm6_on bit 4)", !((fm6_on[tr] >> 4) & 1u) && ((fm6_on[tr] >> 5) & 1u));
    turn(EN_K4, 1);
    bad += check("  .. and on again", (fm6_on[tr] & FM6_ON_ALL) == FM6_ON_ALL);
    go_title("FM BEND"); frame();                        /* (FM6's controllers: one list, ui_list.c) */
    fm6_fn_reset();
    turn(EN_K1, 7); turn(EN_K2, 1);                      /* PORTA ENGINE: row 8 */
    turn(EN_K1, -2); turn(EN_K2, 9);                     /* PORTA TIME: row 6 */
    bad += check("FM PORTA ENGINE, TIME: the track's own (another FM6 track keeps Dexed's)",
                 fm6_fn[tr][FN_ENGINE] == FM6_MARK1 + 1u && fm6_fn[tr][FN_PTIME] == 9u &&
                 fm6_fn[(tr + 1u) % NTRK][FN_ENGINE] == FM6_MARK1 && !fm6_fn[(tr + 1u) % NTRK][FN_PTIME]);
    project_save(3);
    fm6_fn_reset();
    project_load(3);
    bad += check("  saved with the project, back with it", fm6_fn[tr][FN_ENGINE] == FM6_MARK1 + 1u &&
                 fm6_fn[tr][FN_PTIME] == 9u);
    {   /* a project saved before (no function settings in its record): Dexed's */
        uint8_t *raw = proj_bank_slot[3];
        tsp_valid(raw, proj_bank_len[3]);                /* (TSP1: the FM6 part's "function settings" byte 0) */
        raw[tsp_seen.at[TSP_FM6] + sizeof proj_scratch.fm6] = 0;
        tsp_resum(raw);
        project_load(3);
        bad += check("  a project of before: Dexed's", fm6_fn[tr][FN_ENGINE] == FM6_MARK1 && !fm6_fn[tr][FN_PTIME]);
    }
    fm6_fn_reset();
    go_title("STORE");
    turn(EN_K1, 4);
    sheet_do("Save here");
    fm6_name(a, fm6_patch[tr]);
    b[0] = 0;
    if (native_used(ENGI_FM6,4)) {
        memcpy(pk,native_raw(ENGI_FM6,4),FM6_PACKED);
        fm6_unpack(pk, v);
        fm6_name(b, v);
    }
    bad += check("STORE onto F005: native voice in its own preset slot", fm6_bslot == 4u && native_used(ENGI_FM6,4) && str_eq(a, b) &&
                 TSEL->p[P_E7] == 0);
    song.playing = 1;
    ui.msg_t = 0;
    turn(EN_K1, 1);
    sheet_do("Save here");
    bad += check("  STORE while playing: STOP TO SAVE, U06 empty", msg_is("STOP TO SAVE") && !up_used(5) &&
                 TSEL->p[P_E7] == 0);
    stop_transport();
    sheet_do("Init sound");
    fm6_name(a, fm6_patch[tr]);
    fm6_unpack(FM6_INIT, v);
    fm6_name(b, v);
    bad += check("  INIT: the init voice", msg_is("INIT VOICE") && str_eq(a, b));
    set_engine_of(TSEL, 6);
    frame();
    bad += check("an FM6 page of a track no longer FM6 falls back to EDIT 1", str_eq(cur_page()->title, "EDIT 1"));
    return bad;
}

#if MELODEE_SLICE
/* SLICES (EDIT family, a SLICE track: ui_slice.c; the MAN slices of eng_slice.c, ported from hugelton/Felucca#27 by
 * andreahaku): in the EDIT cycle after EDIT 2 on SLICE only; BREAK shows its slices, edits need a user slot; the first
 * edit takes the slices shown (8 equal) as MAN and sets DIV MAN; KNOB 1 the marker (then END), KNOB 2 moves it,
 * KNOB 3 / 4 pick SPLIT / JOIN and OCT+ does it (it stays picked), OCT- drops the pick, then goes HOME; a key picks
 * its slice and the keys of the selected slice are lit; the slot is marked for the store; another engine: EDIT 1 */
static void host_slot_make(uint32_t k)                /* USR k + 1: 2 s at 22.05 kHz, a noise burst every 0.25 s */
{
    smp_user_hdr_t *h = (smp_user_hdr_t *)((uint8_t *)host_slots + k * SMP_USER_SIZE);
    uint8_t *d = (uint8_t *)h + SMP_USER_DATA;
    uint32_t n = 44100u, i, r = 12345u;
    memset(h, 0, SMP_USER_SIZE);
    h->magic = SMP_USER_MAGIC;
    h->version = 1;
    h->nz = 1;
    memcpy(h->name, "TEST", 4);
    h->data_len = n / 2u;
    for (i = 0; i < n / 2u; i++) {                   /* (IMA codes: a burst of random ones, then +-1/8 steps) */
        r = r * 1103515245u + 12345u;
        d[i] = i % 2756u < 400u ? (uint8_t)(r >> 16) : 0x80u;
    }
    h->zone[0].n = n;
    h->zone[0].le = n - 1u;
    h->zone[0].rate = 32768u;                        /* 22050 / 44100, Q16 */
    h->zone[0].root16 = 60 * 16;
    h->zone[0].hi = 127;
}
static int test_slices(void)
{
    static const char *const CYC_S[] = {"EDIT 1", "EDIT 2", "SLICES", "VOICE", "EDIT 1"};
    int bad = 0, ok;
    uint32_t n, j, p0, k, note;
    ui_power_on();
    set_engine_of(TSEL, 13u);                        /* SLICE CHOP: BREAK, 16 */
    bad += check("SLICES: SLICE's EDIT cycle EDIT 1 EDIT 2 SLICES VOICE VOICE 2 EDIT 1", engine_cycle(CYC_S, NELEM(CYC_S)));
    go_page(GR_SLICES); frame();
    n = slice_count();
    p0 = TSEL->p[P_E1];
    turn(EN_K1, 2); turn(EN_K2, 3);
    ok = n == 16u && slice_sel() == 2u && TSEL->p[P_E1] == p0 && msg_is("SRC USR1-3 TO EDIT") && !slice_act_ready(2);
    bad += check("SLICES on BREAK: its 16 slices shown, KNOB 1 picks; edits need USR1-3 (DIV unchanged)", ok);
    TSEL->p[P_E0] = 2;                               /* SRC USR2, empty: BREAK's slices, the slot named */
    frame();
    turn(EN_K2, 1);
    ok = slice_count() == 16u && TSEL->p[P_E1] == p0 && msg_is("USR2 EMPTY");
    TSEL->p[P_E0] = 0;
    bad += check("SLICES on an empty USR2: \"USR2 EMPTY\" (DIV unchanged)", ok);

    host_slot_make(0);
    smp_user_scan(0);
    TSEL->p[P_E0] = 1;                               /* SRC USR1, DIV 8 */
    TSEL->p[P_E1] = 1;
    frame();
    n = slice_count();
    p0 = slice_mark(2);
    turn(EN_K2, 5);
    ok = n == 8u && TSEL->p[P_E1] == SLC_DIV_MAN && msg_is("DIV MAN") && slice_count() == 8u && slice_sel() == 2u &&
         slice_mark(2) > p0 && slc_man_of(slc_get(1)) && (slc_man_save & 1u);
    bad += check("SLICES on USR1: the first KNOB 2 turn takes the 8 slices as MAN (DIV MAN), moves slice 3's start", ok);
    turn(EN_K3, 1);
    ok = ui.act == 3u && act_ready();
    press(B_OCTUP);
    ok &= slice_count() == 9u && slice_sel() == 3u && ui.act == 3u;
    press(B_OCTUP);
    ok &= slice_count() == 10u && slice_sel() == 4u;
    bad += check("SLICES: KNOB 3 picks SPLIT, OCT+ splits the slice (again: it stays picked)", ok);
    turn(EN_K4, 1);
    ok = ui.act == 4u && act_ready();
    press(B_OCTUP);
    ok &= slice_count() == 9u && slice_sel() == 3u;
    turn(EN_K1, -20);
    ok &= slice_sel() == 0u && !act_ready();
    press(B_OCTUP);
    ok &= slice_count() == 9u && msg_is("FIRST SLICE");
    bad += check("SLICES: KNOB 4 picks JOIN, OCT+ joins to the slice before; not the first slice", ok);
    turn(EN_K1, 20);
    p0 = slice_mark(slice_count());
    turn(EN_K2, -4);
    ok = slice_sel() == slice_count() && slice_mark(slice_count()) < p0 && !act_ready();
    bad += check("SLICES: after the last slice the END marker: KNOB 2 trims the tail", ok);
    {   /* DIV set back to a grid: the first touch shows the slot's MAN slices (DIV MAN), it does not replace them */
        slc_man_t keep = *slc_man_of(slc_get(1));
        TSEL->p[P_E1] = 2;                           /* DIV 16 */
        frame();
        turn(EN_K1, -1); turn(EN_K2, 1);
        ok = TSEL->p[P_E1] == SLC_DIV_MAN && msg_is("DIV MAN") && slc_man_of(slc_get(1))->n == keep.n &&
             !memcmp(slc_man_of(slc_get(1))->pos, keep.pos, keep.n * sizeof keep.pos[0]);
        turn(EN_K1, -20); turn(EN_K2, 1);            /* then KNOB 2 edits that table */
        ok &= slc_man_of(slc_get(1))->n == keep.n && memcmp(slc_man_of(slc_get(1))->pos, keep.pos, keep.n * sizeof keep.pos[0]);
        bad += check("SLICES: DIV 16 over a slot's MAN slices: KNOB 2 goes back to them (DIV MAN), keeps them", ok);
    }

    note = 5u;                                       /* (the 6th key: SLICE maps every key) */
    key_down(note); frame(); key_up(note); frame();
    j = slc_note_slice(TSEL->p, kb_map(TSEL, note), slice_count());
    ok = slice_sel() == j && ((slice_leds() >> note) & 1u);
    for (k = 0; k < 27u; k++)
        ok &= ((slice_leds() >> k) & 1u) == (slc_note_slice(TSEL->p, kb_map(TSEL, k), slice_count()) == j);
    bad += check("SLICES: a key picks the slice it plays; the keys of the selected slice are lit", ok);
    btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame();
    ok = ui.act == 0u && !ui.home;
    btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame();
    ok &= ui.home;
    bad += check("SLICES: OCT- drops the pick, then goes HOME", ok);
    go_page(GR_SLICES); frame();
    set_engine_of(TSEL, 6); frame();
    bad += check("SLICES: on another engine the page is not there (EDIT 1)", str_eq(cur_page()->title, "EDIT 1"));
    {   /* the engine changed (the editor's SET between two ui_input passes) while the page is still the current one:
         * its knobs and actions do nothing to the track or the slot */
        track_t before;
        slc_man_t keep;
        set_engine_of(TSEL, 13u);
        TSEL->p[P_E0] = 1;
        TSEL->p[P_E1] = SLC_DIV_MAN;
        go_page(GR_SLICES); frame();
        keep = *slc_man_of(slc_get(1));
        set_engine(6u);                              /* TRIO, as ed_service's SET G_ENGSEL */
        TSEL->p[P_E0] = 1;
        before = *TSEL;
        slc_man_save = 0;
        host_enc[panel.enc[EN_K2]] += 2 * panel.dir[EN_K2];
        host_ticks += 16000u; fm1_ms += 16u;
        ui_input();                                  /* (no ui_draw yet) */
        ok = cur_page()->graph == GR_SLICES && !slice_page_ok() && !act_cols();
        ui.act = 3u;
        act_do();
        ui.act = 0;
        ok &= !memcmp(&before, TSEL, sizeof before) && !slc_man_save && slc_man_of(slc_get(1))->n == keep.n &&
              !memcmp(slc_man_of(slc_get(1))->pos, keep.pos, keep.n * sizeof keep.pos[0]);
        bad += check("SLICES: left by an engine change not yet drawn: KNOB 2 and OCT+ change nothing", ok);
        frame();
    }
    {   /* another sample of the same length uploaded into the slot: the waveform is decoded again */
        int8_t lo0[SP_COLS], hi0[SP_COLS];
        uint8_t *d = (uint8_t *)host_slots + SMP_USER_DATA;
        smp_user_hdr_t *h = (smp_user_hdr_t *)host_slots;
        set_engine_of(TSEL, 13u);
        TSEL->p[P_E0] = 1;
        TSEL->p[P_E1] = 2;
        go_page(GR_SLICES); ui.force = 1; frame();
        memcpy(lo0, sp.lo, sizeof lo0);
        memcpy(hi0, sp.hi, sizeof hi0);
        for (k = 0; k < h->data_len; k++)
            d[k] = 0x80u;                            /* silence, the same length */
        h->crc ^= 1u;
        smp_user_scan(0);                            /* (the upload's END) */
        ui.force = 1; frame();
        ok = memcmp(lo0, sp.lo, sizeof lo0) || memcmp(hi0, sp.hi, sizeof hi0);
        for (k = 0; k < SP_COLS; k++)
            ok &= sp.lo[k] >= -1 && sp.hi[k] <= 1;   /* (near silence) */
        bad += check("SLICES: a re-upload of the same length redraws the waveform", ok);
        set_engine_of(TSEL, 6); frame();
    }
    memset(host_slots, 0, sizeof host_slots);        /* (the other tests: empty slots) */
    smp_user_scan(0);
    slc_man_save = 0;
    return bad;
}
#endif

/* ------------------------------------------------ the GLO SCL layers --- */
static uint32_t black(uint32_t b) { return key_at(1, b); }
static void lay_combo(uint32_t btn, uint32_t k) { btn_down(btn); key_down(k); frame(); }
static void oct_back(void) { btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame(); }
static uint32_t leds_at(uint32_t ms) { fm1_ms = ms; return layer_leds(); }

static int test_quick_layers(void)
{
    static const uint8_t LB[2] = {B_GLO, B_SCL};
    static const uint8_t LL[2] = {LAYER_GLO, LAYER_SCL};
    static const char *const HINT[2] = {"HOLD [GLO] SET", "HOLD [SEL] SET"};
    int bad = 0, ok, flash, hint;
    uint32_t i, k, a, b2, mo;
    /* tap / peek / combo, the hint once */
    ok = 1; hint = 1;
    for (i = 0; i < 2u; i++) {
        ui_power_on_general();                    /* (EDIT 1: the general engines' first page) */
        btn_down(LB[i]);
        for (flash = 0, k = 0; k < 20u; k++) { frame(); flash |= ui.layer; }      /* 0.32 s */
        btn_up(LB[i]); frame();
        ok &= !flash && !ui.home && (LB[i] == B_GLO ? cur_page()->graph == GR_TRK :
                                     LB[i] == B_SCL ? cur_page()->fam == FAM_SCL : str_eq(cur_page()->title, "EDIT 1"));
        if (LB[i] == B_GLO) {                     /* MIXER, PERF: the keys are GLO's already, no hint;
                                                   * ENTRIES: the hint (LANDSCAPE, further on, still no hint there) */
            uint32_t n, m = MELODEE_LOOK ? 2u : 1u;   /* (PERF: the Mono look's) */
            hint &= !msg_is(HINT[i]);
            for (n = 1; n <= m; n++) {
                frames(400);                      /* (past the double tap) */
                press(B_GLO);
                hint &= n < m ? !msg_is(HINT[i]) : msg_is(HINT[i]) && str_eq(cur_page()->title, "ENTRIES");
            }
        } else {
            hint &= msg_is(HINT[i]);
        }
        go_home(); frame();
        btn_down(LB[i]); frames(368);
        ok &= !ui.layer;
        frames(64);
        ok &= ui.layer == LL[i] && ((layer_seen >> LL[i]) & 1u);
        btn_up(LB[i]); frame();
        ok &= ui.home && !ui.layer;
        ui.msg_t = 0;
        press(LB[i]);
        hint &= !msg_is(HINT[i]);
        go_home(); frame();
        btn_down(LB[i]); key_down(white(9)); frame();
        ok &= ui.layer == LL[i] && !gates();
        key_up(white(9)); btn_up(LB[i]); frame();
        ok &= ui.home && !ui.layer;
    }
    bad += check("GLO SCL: a tap opens the page, held past HOLD the map (no page), a key: the map at once", ok);
    bad += check("  after a tap \"HOLD [BTN] SET\" until the layer has been opened once (not on GLO's play pages)", hint);
    {
        persist_t p = {0};
        p.magic = PERSIST_MAGIC; p.panel = panel;
        layer_seen = 0x1Cu;
        settings_export(&p); layer_seen = 0;
        bad += check("  the seen bits are kept with the settings (a spare favorites byte)",
                     settings_import(&p, sizeof p) && layer_seen == 0x1Cu);
    }

    /* GLO: mutes latch (lit = sounding), SOLO while held, UNMUTE ALL, TAP, levels, OCT- */
    ui_power_on();
    usb.config = 1; mo = mo_w;
    lay_combo(B_GLO, black(1));
    ok = trk[1].p[P_MUTE] == 1 && ui.layer == LAYER_GLO && !gates() && mo_w == mo;
    a = leds_at(0); b2 = leds_at(250);
    ok &= ((a & b2) >> black(0)) & 1u && !(((a | b2) >> black(1)) & 1u);           /* T1 sounding lit, T2 muted dark */
    ok &= ((a ^ b2) >> white(0)) & 1u && ((a ^ b2) >> white(7)) & 1u && ((a ^ b2) >> white(5)) & 1u;   /* (D4 HOLD) */
    key_up(black(1)); btn_up(B_GLO); frame();
    bad += check("GLO + black key 2: T2 MUTE latched (SET), silent, no MIDI; LEDs: sounding lit, muted dark", ok &&
                 trk[1].p[P_MUTE] == 1 && !ui.layer);
    lay_combo(B_GLO, black(1)); key_up(black(1)); frame();
    key_down(white(4)); key_up(white(4)); frame();
    lay_combo(B_GLO, black(2)); key_up(black(2)); frame();
    ok = trk[1].p[P_MUTE] == 0 && trk[2].p[P_MUTE] == 1;
    key_down(white(4)); frame(); key_up(white(4)); frame();
    btn_up(B_GLO); frame();
    bad += check("  again: unmuted; C4: UNMUTE ALL", ok && !trk[2].p[P_MUTE] && !trk[1].p[P_MUTE]);
    {   /* MENU MUTES BAR / PHRASE: playing, a mute key waits for the line (blinking), again calls it off */
        uint32_t beat, keep = settings_mute_q, j, at = 0, pw = 0;
        settings_mute_q = 1; seq_start(); beat = seq_beat_samples();
        units_block(beat / 2u);
        lay_combo(B_GLO, black(0)); key_up(black(0)); frame();
        ok = !trk[0].p[P_MUTE] && mute_waiting() == 1u;
        a = leds_at(0); b2 = leds_at(125);
        ok &= ((a ^ b2) >> black(0)) & 1u;                                     /* (its key blinks) */
        btn_up(B_GLO); frame();
        ok &= mute_wait_part(16u) == 2u;                                       /* (MIXER's underline: half a beat gone) */
        units_block(beat * 2u);
        ok &= mute_wait_part(16u) == 10u && mute_wait_part(25u) == 15u;
        for (j = 1; j <= 8u && !at; j++) { units_block(beat / 2u); if (trk[0].p[P_MUTE]) at = j; }
        /* (the line at 4 beats: the block after it, before its steps) */
        bad += check("MUTES BAR: GLO's mute key, playing, lands on the next bar line, not before; the wait gone (MIXER)",
                     ok && at == 4u && !mute_waiting());
        lay_combo(B_GLO, black(1)); key_up(black(1)); btn_up(B_GLO); frame();
        lay_combo(B_GLO, black(1)); key_up(black(1)); btn_up(B_GLO); frame();
        ok = !mute_waiting();
        for (j = 0; j < 10u; j++) units_block(beat);
        bad += check("  pressed again before the line: called off", ok && !trk[1].p[P_MUTE]);
        settings_mute_q = 2;
        lay_combo(B_GLO, black(1)); key_up(black(1)); btn_up(B_GLO); frame();
        ok = mute_wait_part(4u * fc_bars()) == bar_n % fc_bars() * 4u + beat_n;      /* (PHRASE: the phrase gone) */
        for (j = 1; j <= 80u && !pw; j++) { units_block(beat); if (trk[1].p[P_MUTE]) pw = j; }
        bad += check("MUTES PHRASE: on the CHAIN's phrase line; the wait gone counted in the phrase",
                     ok && pw && bar_n % fc_bars() == 0u && bar_n >= fc_bars());
        btn_down(B_GLO); frame(); key_down(white(4)); frame(); key_up(white(4)); btn_up(B_GLO); frame();
        ok = trk[0].p[P_MUTE] && mute_waiting() == 3u;
        stop_transport(); units_block(beat);
        bad += check("  UNMUTE ALL waits too; STOP: the waiting keys land at once", ok && !trk[0].p[P_MUTE] &&
                     !trk[1].p[P_MUTE] && !mute_waiting());
        settings_mute_q = 0;
        seq_start();
        lay_combo(B_GLO, black(2)); key_up(black(2)); btn_up(B_GLO); frame();
        bad += check("MUTES NOW (the default): at once while playing", trk[2].p[P_MUTE] == 1 && !mute_waiting());
        lay_combo(B_GLO, black(2)); key_up(black(2)); btn_up(B_GLO); frame();
        stop_transport(); units_block(beat);
        {
            static persist_t p;
            memset(&p, 0, sizeof p);
            settings_mute_q = 2; settings_export(&p); settings_mute_q = 0;
            ok = settings_import(&p, sizeof p) && settings_mute_q == 2u;
            p.favorites.factory[15][24] &= (uint8_t)~0xC0u;
            settings_import(&p, sizeof p);
            bad += check("  MUTES is saved with the settings; saved before it: NOW", ok && settings_mute_q == 0u);
        }
        settings_mute_q = (uint8_t)keep;
    }
    lay_combo(B_GLO, white(2));
    ok = track_solo == 4u;   /* T3 solo: T1 T2 T4 muted */
    btn_up(B_GLO); frame();
    ok &= track_solo == 4u && ui.layer == LAYER_GLO;                 /* GLO let go first: the solo stays with its key */
    key_up(white(2)); frame();
    bad += check("GLO + A3 held: SOLO T3 (the others muted), lasts while the key is held, not P_MUTE",
                 ok && !track_solo && !trk[0].p[P_MUTE] && !ui.layer);
    song.g[G_BPM] = 100;
    btn_down(B_GLO); frame();
    for (i = 0; i < 3u; i++) { key_down(white(7)); frame(); key_up(white(7)); frames(480); }
    ok = song.g[G_BPM] == 120;
    btn_up(B_GLO); frame();
    song.g[G_CLOCK] = 1;
    lay_combo(B_GLO, white(7)); key_up(white(7)); frame();
    ok &= msg_is("TAP: CLK IS EXT") && song.g[G_BPM] == 120;
    btn_up(B_GLO); frame(); song.g[G_CLOCK] = 0;
    bad += check("GLO + F4 x3 at 0.5 s: TAP 120 BPM; with CLK EXT: dimmed, it says why", ok);
    /* GLO + D4: HOLD while held (lit, said), let go: off; tapped twice: latched past GLO; a further tap lets go */
    lay_combo(B_GLO, white(5));
    ok = tessera.hold && msg_is("HOLD") && ((leds_at(0) & leds_at(250)) >> white(5)) & 1u && !gates();
    frames(500);
    ok &= tessera.hold != 0;
    key_up(white(5)); frame();
    ok &= !tessera.hold && msg_is("HOLD OFF");
    frames(500);                                        /* (a long press, then a slow one: no latch) */
    key_down(white(5)); frame(); key_up(white(5)); frame();
    ok &= !tessera.hold;
    btn_up(B_GLO); frames(500);
    bad += check("GLO + D4: HOLD while held, \"HOLD\" / \"HOLD OFF\", lit; a long press then another: not latched", ok);
    btn_down(B_GLO); frame();
    key_down(white(5)); frame(); key_up(white(5)); frame();
    key_down(white(5)); frame();
    ok = tessera.hold && msg_is("HOLD LATCHED");
    key_up(white(5)); frame(); btn_up(B_GLO); frames(1000);
    ok &= tessera.hold && !ui.layer;
    lay_combo(B_GLO, white(5)); key_up(white(5)); frame();
    ok &= !tessera.hold && msg_is("HOLD OFF");
    btn_up(B_GLO); frames(1000);
    bad += check("  tapped twice: \"HOLD LATCHED\", kept with GLO let go; a further tap: \"HOLD OFF\", no hold", ok &&
                 !tessera.hold);
    go_home(); frame();
    turn(EN_SELECT, 2);
    ok = song.g[G_BPM] == 122 && ui.home && ui.bpm_t;
    btn_down(B_GLO); frame();
    turn(EN_SELECT, -3);
    ok &= song.g[G_BPM] == 119 && ui.layer == LAYER_GLO;
    btn_up(B_GLO); frame();
    ok &= ui.home && !ui.layer;                   /* (a combo: no tap, so no MIXER) */
    song.g[G_CLOCK] = 1;
    turn(EN_SELECT, 1);
    ok &= song.g[G_BPM] == 119 && msg_is("CLOCK IS EXT");
    song.g[G_CLOCK] = 0; song.g[G_BPM] = 120;
    bad += check("SELECT on HOME, and with GLO held: the tempo (a combo, no MIXER); with CLK EXT it says why", ok);
    {
        set_engine_of(TSEL, 6);                   /* (the generic ENV page) */
        int16_t l2 = trk[2].p[P_LEVEL], atk = TSEL->p[P_ATK];
        go_title("ENV");
        btn_down(B_GLO); frame();
        turn(EN_K3, -10);
        ok = trk[2].p[P_LEVEL] == l2 - 10 && TSEL->p[P_ATK] == atk && ui.layer == LAYER_GLO;
        key_down(black(0)); frame(); key_up(black(0)); frame();
        ok &= trk[0].p[P_MUTE] == 1 && song.octave == 0;
        oct_back();
        ok &= trk[2].p[P_LEVEL] == l2 && !trk[0].p[P_MUTE] && song.octave == 0 && ui.layer == LAYER_GLO;
        btn_up(B_GLO); frame();
        bad += check("GLO KNOB 3: T3 LEVEL from any page; OCT-: mutes and levels as it opened, no octave", ok &&
                     str_eq(cur_page()->title, "ENV"));
    }
    {   /* GLO + PRESETS: the sounds from any page (ENV: PRESETS alone does nothing there), the name in the message */
        uint32_t eng = TSEL->eng_req, pre = TSEL->preset, total, want;
        char nm[24];
        turn(EN_PRESET, 1);
        ok = TSEL->eng_req == eng && TSEL->preset == pre;
        btn_down(B_GLO); frame();
        turn(EN_PRESET, 1);
        sound_name(TSEL, nm);
        ok &= (TSEL->eng_req != eng || TSEL->preset != pre) && ui.layer == LAYER_GLO && msg_is(nm);
        turn(EN_PRESET, -1);
        ok &= TSEL->eng_req == eng && TSEL->preset == pre;
        spin(EN_PRESET, 1, 12);                   /* a fast turn: the first detent, then the knob's rest */
        want = preset_pos(&total);
        {
            uint32_t k2, s2;
            char tg[8];
            s2 = browse_shown(&k2);                       /* (first: k2 is set by it, the order of a call's arguments is not) */
            entry_label(s2, k2, tg, nm);                  /* (the message: the sound the list shows, not loaded yet) */
        }
        ok &= browse_pending() && want > list_cur(&total) && msg_is(nm);
        rest();
        ok &= !browse_pending() && list_cur(&total) == want;
        btn_up(B_GLO); frame();
        bad += check("GLO + PRESETS: the track's sounds from any page (alone: the page's), the name shown; a combo", ok &&
                     str_eq(cur_page()->title, "ENV") && !ui.layer);
        btn_down(B_GLO); frame();
        turn(EN_PRESET, 1);
        ok = glo_sound_on();                      /* (draw_layer: the sound view, not the map) */
        turn(EN_K1, 1); turn(EN_K1, -1);
        ok &= !glo_sound_on() && ui.layer == LAYER_GLO;
        turn(EN_PRESET, -1);
        ok &= glo_sound_on();
        btn_up(B_GLO); frame();
        ok &= !glo_sound_on() && !ui.layer && str_eq(cur_page()->title, "ENV");
        btn_down(B_GLO); frames(500);
        ok &= ui.layer == LAYER_GLO && !glo_sound_on();
        btn_up(B_GLO); frame();
        bad += check("  GLO + PRESETS: the sound view in the map's place until GLO is let go or a knob or key of the map is "
                     "used; GLO alone: the map", ok && list_cur(&total) == want);
    }
    song.playing = 1; transport_req = 0;
    btn_down(B_GLO); frame(); press(B_PLAY);
    ok = transport_req == 3u;
    events_block(CTL);
    ok &= song.playing && transport_req == 0u;
    btn_up(B_GLO); frame();
    stop_transport();
    btn_down(B_GLO); frame(); press(B_PLAY);
    ok &= transport_req == 1u;
    btn_up(B_GLO); frame(); transport_req = 0;
    bad += check("GLO + PLAY: RESTART playing (from the top, not stopped); stopped: PLAY", ok);
    usb.config = 0;

    /* SCL: a key is ROOT, KNOB 2 the scale, the LEDs, OCT- */
    ui_power_on();
    TSEL->p[P_ROOT] = 0; TSEL->p[P_SCALE] = 1;                     /* C MAJ */
    lay_combo(B_SCL, black(4));                                    /* D#4 */
    ok = TSEL->p[P_ROOT] == 3 && ui.layer == LAYER_SCL && !gates();
    {
        uint32_t k, same = 1;                                      /* (KEY LINK, on at power-on: every melodic track) */
        for (k = 0; k < NTRK; k++) if (!drum_track(&trk[k]) && trk[k].p[P_ROOT] != 3) same = 0;
        bad += check("SCL + a key with KEY LINK on: the root on every melodic track", same);
    }
    key_up(black(4)); frame();
    key_down(white(1)); key_up(white(1)); frame();                  /* G3 */
    ok &= TSEL->p[P_ROOT] == 7;
    turn(EN_K2, 1);
    ok &= TSEL->p[P_SCALE] == 2;
    a = leds_at(0); b2 = leds_at(250);
    ok &= ((a & b2) >> white(1)) & 1u && ((a & b2) >> white(8)) & 1u;   /* G3 G4: the root, lit */
    ok &= ((a ^ b2) >> white(2)) & 1u && ((a ^ b2) >> black(4)) & 1u;   /* A, A# (G minor): blink */
    ok &= !(((a | b2) >> black(0)) & 1u);                               /* F#: not in G minor, dark */
    btn_up(B_SCL); frame();
    bad += check("SCL + D#4, then G3: ROOT D#, G (latched); KNOB 2: SCL; LEDs: root lit, the scale blinks", ok &&
                 TSEL->p[P_ROOT] == 7 && TSEL->p[P_SCALE] == 2 && ui.home);
    btn_down(B_SCL); frame(); key_down(white(4)); key_up(white(4)); frame(); turn(EN_K2, 3);
    ok = TSEL->p[P_ROOT] == 0 && TSEL->p[P_SCALE] == 5;
    oct_back();
    btn_up(B_SCL); frame();
    bad += check("  OCT- in SCL: ROOT and SCL as the layer opened", ok && TSEL->p[P_ROOT] == 7 && TSEL->p[P_SCALE] == 2);

    /* no layer in the menu or a dialog: GLO + a key plays */
    ui_power_on(); hold(B_HOME);
    btn_down(B_GLO); frame(); key_down(white(3)); frame();
    ok = !ui.layer && gates() > 0 && !kb_layer;
    key_up(white(3)); btn_up(B_GLO); frame();
    bad += check("in the menu: no GLO layer, GLO + a key plays it; GLO let go: no page", ok && ui.menu == 1);
    ui_power_on(); ui.confirm = CF_CLEAR_SEQ;
    btn_down(B_SCL); frames(512);
    ok = !ui.layer;
    btn_up(B_SCL); frame();
    bad += check("in a dialog: SCL held shows no map and taps nothing", ok && ui.confirm == CF_CLEAR_SEQ);
    /* one layer at a time: a second layer button is ignored, its keys stay notes after */
    ui_power_on();
    btn_down(B_GLO); frame(); btn_down(B_EDIT); frame(); key_down(white(1)); frame();
    ok = ui.layer == LAYER_GLO && TSEL->eng_req == trk[0].eng_req && track_solo == 2u;
    key_up(white(1)); btn_up(B_GLO); frame();
    key_down(white(1)); frame();
    ok &= gates() > 0 && !ui.layer;
    key_up(white(1)); btn_up(B_EDIT); frame();
    bad += check("GLO then EDIT: GLO's layer; EDIT ignored (no layer, no page, its keys notes)", ok && ui.home);
    return bad;
}

/* bug fixes (UI): one regression each */
static int test_bughunt_ui(void)
{
    int bad = 0, ok;
    /* 1: REC in NAME, the menu or a dialog: nothing (PLAY cannot stop the transport there) */
    ui_power_on();
    go_page(GR_USER); ui.uslot = 3;
    sheet_do("Save here");                              /* NAME opens */
    press(B_REC);
    bad += check("REC in NAME does nothing (no arm, no transport start); NAME stays",
                 name_on() && !song.rec && !transport_req && !song.playing);
    ui_power_on(); hold(B_HOME); press(B_REC); press(B_PLAY);
    bad += check("REC in the menu does nothing (then PLAY: nothing either)", ui.menu && !song.rec && !transport_req);
    ui_power_on_general();
    up_ui(2, 5);
    go_page(GR_USER); ui.uslot = 5; sheet_do("Save here");
    press(B_REC);
    ok = ui.confirm == CF_OVR_USER && !song.rec && !transport_req;
    press(B_OCTUP);
    bad += check("REC in the OVERWRITE? dialog does nothing; OCT+ then opens NAME", ok && name_on());
    {   /* 2: UNDO of a sound load on an FM6 track: the track's own (edited) patch, not PTCH's factory one */
        uint8_t mine[FP_SIZE + 1u], next[FP_SIZE + 1u];
        ui_power_on();
        track_select(1); frame();
        undo_depth++; set_engine_of(TSEL, ENGI_FM6); undo_depth--;   /* (no undo copy of this) */
        frame();
        memcpy(mine, fm6_patch[1], sizeof mine);
        mine[0] ^= 0x15; mine[5] ^= 0x22; mine[40] ^= 0x07;   /* an edited patch (the editor, a project) */
        fm6_set_patch(1, mine);
        memcpy(mine, fm6_patch[1], FP_SIZE);
        turn(EN_PRESET, 1);                             /* browse one sound */
        memcpy(next, fm6_patch[1], FP_SIZE);
        hold(B_EDIT);                                   /* UNDO */
        frame();
        ok = TSEL->eng_req == ENGI_FM6 && !memcmp(mine, fm6_patch[1], FP_SIZE);
        edit_redo();                                    /* REDO */
        frame();
        bad += check("UNDO of a sound load on FM6: the track's edited patch back; REDO: the load's",
                     ok && memcmp(mine, next, FP_SIZE) && !memcmp(next, fm6_patch[1], FP_SIZE));
        hold(B_EDIT); frame();                          /* (the edited patch again) */

    }
    {   /* 2b: a patch the editor sends between two preset loads is a new starting point: UNDO brings it back */
        uint8_t ed[FP_SIZE + 1u];
        ui_power_on();
        track_select(1); frame();
        undo_depth++; set_engine_of(TSEL, ENGI_FM6); undo_depth--;
        frame();
        turn(EN_PRESET, 1); frame();                    /* load 1 */
        memcpy(ed, fm6_patch[1], sizeof ed);
        ed[0] ^= 0x15; ed[40] ^= 0x07;
        fm6_set_patch(1, ed);                           /* the editor's FM6_PUT */
        memcpy(ed, fm6_patch[1], FP_SIZE);
        turn(EN_PRESET, 1); frame();                    /* load 2 */
        hold(B_EDIT); frame();                          /* UNDO */
        bad += check("UNDO after load, editor patch, load: the editor's patch back",
                     !memcmp(ed, fm6_patch[1], FP_SIZE));
    }
    {   /* the ARP button flashes on the beat while an ARP plays (the bar's first beat longer); dark otherwise */
        uint32_t q, b, r[5];
        ui_power_on(); frame();
        b = seq_beat_samples();
        r[0] = arp_led();                               /* no ARP playing */
        trk[2].p[P_AMODE] = 1; trk[2].nheld = 1; trk[2].held[0] = 60;
        beat_n = 1; beat_pos = 0; r[1] = arp_led();
        beat_pos = b / 3u; r[2] = arp_led();
        beat_n = 0; r[3] = arp_led();
        beat_pos = b * 3u / 4u; r[4] = arp_led();
        bad += check("ARP LED: none without an ARP; flashes on the beat, the bar's first beat longer",
                     r[0] == 2u && r[1] == 1u && r[2] == 0u && r[3] == 1u && r[4] == 0u);
        for (q = 0; q < 4u * b / 128u + 4u; q++) events_block(128);
        bad += check("  the beat counter runs (a bar of blocks wraps the beat of the bar)", beat_n < 4u && beat_pos < b);
        trk[2].p[P_AMODE] = 0; trk[2].nheld = 0;
    }
    /* 3: USER ERASE asks first (ERASE U02?): OCT- keeps the preset, OCT+ erases it */
    ui_power_on_general();
    go_page(GR_USER); ui.uslot = 1;
    up_ui(2, 1);
    sheet_do("Erase");
    ok = ui.confirm == CF_ERASE_USER && ui.confirm_trk == 1u && up_used(1);
    {
        char a[24], b[32];
        confirm_text(a, b);
        ok &= str_eq(a, "ERASE U02?") && b[0];
    }
    press(B_OCTDN);
    ok &= !ui.confirm && up_used(1);
    sheet_do("Erase"); press(B_OCTUP);
    bad += check("USER ERASE: the ERASE U02? dialog; OCT- keeps the preset, OCT+ erases it",
                 ok && !ui.confirm && !up_used(1));
    sheet_do("Erase");
    bad += check("  an empty slot: no dialog, EMPTY SLOT", !ui.confirm && msg_is("EMPTY SLOT"));
    {   /* 5: ALGORITHM does nothing while a layer's button is held (as PRESETS); after it, the track again */
        int16_t r0;
        ui_power_on();
        r0 = trk[0].p[P_ROOT];
        btn_down(B_SCL); frames(500);
        turn(EN_ALGO, 1);
        ok = ui.layer == LAYER_SCL && song.sel == 0u;
        key_down(white(1)); frame(); key_up(white(1)); frame();   /* ROOT on T1 */
        ok &= trk[0].p[P_ROOT] != r0;
        oct_back();
        ok &= trk[0].p[P_ROOT] == r0;
        btn_up(B_SCL); frame();
        btn_down(B_GLO); turn(EN_ALGO, 1);             /* armed, not open yet: ignored too */
        ok &= song.sel == 0u;
        btn_up(B_GLO); frame(); go_home(); frame();
        turn(EN_ALGO, 1);
        bad += check("ALGORITHM ignored with a layer's button held (OCT- puts back all); then T2",
                     ok && song.sel == 1u);
    }
    /* 6: the sheets' clearing rows: nothing there says so (not a question, not STOP TO EDIT) */
    ui_power_on();
    chain_defaults(&chain_config);
    pattern_init();                      /* no song rows */
    go_title("SONG"); frame();
    hold(B_OCTUP); sheet_do("Delete section");
    ok = !ui.confirm && msg_is("NOTHING THERE") && text_w(&AF_S, ui.msg) <= 236 - 106;   /* (fits the header) */
    hold(B_OCTUP); sheet_do("Clear song");
    ok &= !ui.confirm && msg_is("ALREADY EMPTY");
    track_defaults_steps(TSEL);
    chain_config.count = 1; chain_config.row[0].slot = 0; chain_config.row[0].repeat = 1;
    go_title("PATTERN"); frame();
    sheet_do("Clear pattern");                          /* an empty track, the song with a row */
    ok &= !ui.confirm && msg_is("ALREADY EMPTY");
    go_title("SONG"); frame();
    hold(B_OCTUP); sheet_do("Clear song");
    bad += check("the sheets' Delete section / Clear song / Clear pattern with nothing there: NOTHING TO ..; a song: its dialog",
                 ok && ui.confirm == CF_CLEAR_SONG);
    /* 7: REC works in the layers, as PLAY: it arms the track (PLAY starts); the layer stays, no page */
    ok = 1;
    {
        static const uint8_t LB[2] = {B_GLO, B_SCL};
        uint32_t i;
        for (i = 0; i < 2u; i++) {
            ui_power_on();
            btn_down(LB[i]); frame();
            press(B_REC);
            ok &= song.rec == 1u && transport_req == 0u && ui.layer != 0u;
            btn_up(LB[i]); frame();
            ok &= ui.home;
        }
    }
    bad += check("REC in every layer: arms the track without starting PLAY; the layer stays, no page", ok);
    /* 8: the OCT- LED lit in the SET layers (OCT- = UNDO), OCT+ dark; FX (HOLD): the octave as usual */
    ok = 1;
    {
        static const uint8_t LB[2] = {B_GLO, B_SCL};
        uint32_t i;
        for (i = 0; i < 2u; i++) {
            ui_power_on();
            song.octave = 1;                            /* (outside: OCT+ lit) */
            btn_down(LB[i]); frames(500);
            ok &= layer_set_open() && oct_leds_seen(1) == 1u && oct_leds_seen(0) == 1u;
            btn_up(LB[i]); frame();
            ok &= oct_leds() == 2u;
        }
        ui_power_on();
        btn_down(B_FX); frames(500);
        ok &= !ui.layer && ui.home;
        btn_up(B_FX); frame();
    }
    bad += check("SET layers: the OCT- LED lit (UNDO), OCT+ dark; after: the octave; FX: the octave", ok);
    /* 9: no "HOLD [EDIT] SET" over NAME (the slot sheet's Rename) */
    ui_power_on_general();
    layer_seen = 0;
    up_ui(2, 0);
    go_page(GR_USER); ui.uslot = 0; frame();
    ui.msg_t = 0;
    sheet_do("Rename");
    ok = name_on() && !msg_is("HOLD [EDIT] SET");
    ui_power_on();
    layer_seen = 0;
    press(B_EDIT);
    bad += check("Rename on USER: no layer hint over NAME (no retired layer hint)",
                 ok && !msg_is("HOLD [EDIT] SET"));
    return bad;
}

/* the chord keys on the device (chord.c): SCL tapped again is the CHORD page, KNOB 1 CHRD, KNOB 2 VOIC, the graph
 * names the last chord (MONO gray); a sound load keeps them; the SCL layer's KNOB 3 / 4 are CHRD / VOIC, OCT-
 * puts them back */
static int test_chord_page(void)
{
    int bad = 0, ok;
    track_t *t;
    ui_power_on();
    t = TSEL;
    t->p[P_VOICE] = V_POLY;
    go_home(); frame();
    press(B_SCL); frames(400);
    ok = str_eq(cur_page()->title, "SCALES");
    press(B_SCL); frames(400);
    ok &= str_eq(cur_page()->title, "SCL");
    press(B_SCL); frames(400);
    ok &= str_eq(cur_page()->title, "CHORD") && cur_page()->graph == GR_CHORD && cur_page()->fam == FAM_SCL;
    bad += check("SCL cycles SCALES, SCL, then CHORD: the CHORD page (CHRD VOIC, the chord graph)", ok && cur_page()->id[0] == P_CHRD &&
                 cur_page()->id[1] == P_VOIC);
    screen_clear(); ui.force = 1; ui_draw();
    bad += check("  CHRD OFF: the page says what to do, MONO gray", screen_gray());
    turn(EN_K1, 1); frame();
    turn(EN_K2, 1); frame();
    bad += check("  (its own knobs, no list: two settings) KNOB 1: CHRD DIA3, KNOB 2: VOIC OPEN",
                 t->p[P_CHRD] == CH_DIA3 && t->p[P_VOIC] == VC_OPEN && !list_on());
    key_down(7); frame();                                          /* C4 in C (SCALE CHR: the major of C) */
    ok = gates() == 3u && chord_last[song.sel].root == 60;
    screen_clear(); ui.force = 1; ui_draw();
    ok &= screen_gray();
    key_up(7); frame();
    bad += check("  a key plays the chord, the graph shows it (C), MONO gray", ok && !gates());
    t->p[P_CHRD] = CH_MIN7; t->p[P_VOIC] = VC_BASS;
    apply_preset_to(t, 1);
    bad += check("  a sound load keeps CHRD and VOIC (SCL settings)", t->p[P_CHRD] == CH_MIN7 && t->p[P_VOIC] == VC_BASS);
    set_engine_of(t, ENGI_DRUM); t->engine = t->eng_req; frame();
    screen_clear(); ui.force = 1; ui_draw();
    bad += check("  a kit (DRUM): the page says so, MONO gray", chord_kit(t) && screen_gray());
    ui_power_on();
    t = TSEL;
    t->p[P_CHRD] = CH_OFF; t->p[P_VOIC] = VC_CLOSE;
    go_home(); frame();
    btn_down(B_SCL); frames(800);
    ok = ui.layer == LAYER_SCL;
    turn(EN_K3, 2); frame();
    turn(EN_K4, 1); frame();
    ok &= t->p[P_CHRD] == CH_DIA7 && t->p[P_VOIC] == VC_OPEN && t->p[P_QUANT] == 0 && t->p[P_TRANS] == 0;
    turn(EN_K1, 2); frame();
    ok &= t->p[P_ROOT] == 2;
    oct_back();
    btn_up(B_SCL); frame();
    bad += check("SCL layer: KNOB 1 ROOT, 3 CHRD, 4 VOIC (QNT TRN untouched); OCT- puts them back", ok &&
                 t->p[P_CHRD] == CH_OFF && t->p[P_VOIC] == VC_CLOSE && t->p[P_ROOT] == 0 && ui.home);
    btn_down(B_SCL); frames(800);
    screen_clear(); ui.force = 1; ui_draw();
    ok = screen_gray();
    btn_up(B_SCL); frame();
    bad += check("  its map and cards MONO gray", ok);
    return bad;
}

/* the STEP page's piano roll (ui_graph.c graph_roll), read back from the screen: per column the rows whose centre
 * pixel (the bar's middle, x + 6) is a bar colour, against the notes the step sounds (its own; a TIE: the note
 * before's; a REST: none) */
static int32_t pr_note(const step_t *st, uint32_t j)   /* the step's note j (0..3), then its lane hits (-1: none) */
{
    if (j < 4u)
        return j < st->n ? st->note[j] : -1;
    return (st->hit >> (j - 4u)) & 1u ? DRUM_LANE_NOTE[j - 4u] : -1;
}
static int pr_is_bar(uint32_t x, uint32_t y)
{
    uint16_t c = swap16(host_screen[y * 240u + x]);
    return c == T_THEME || c == T_ACCENT || c == T_TEXT;
}
static int pr_columns_match(const track_t *t, uint32_t *nbars)
{
    uint32_t i, r, j, len = (uint32_t)t->p[P_SLEN], base = ui.bank * 16u;
    int ok = 1;
    for (i = 0; i < 16u && base + i < len; i++) {
        uint32_t want = 0, got = 0, s = pr_src(t, base + i, len);
        for (j = 0; s < NSTEP && j < 4u + NLANE; j++) {
            int32_t n = pr_note(&t->step[s], j), rr = (int32_t)proll.lo + PR_ROWS - 1 - n;
            if (n >= 0 && rr >= 0 && rr < PR_ROWS) want |= 1u << rr;
        }
        for (r = 0; r < PR_ROWS; r++)
            if (pr_is_bar((uint32_t)(PR_X0 + (int32_t)i * PR_CW + 6), PR_TOP + PR_Y0 + r * PR_RH + 2u)) got |= 1u << r;
        if (got != want) {
            printf("ui:   roll column %u: rows %05x drawn, %05x wanted\n", base + i, got, want);
            ok = 0;
        }
        for (r = 0; r < PR_ROWS; r++) *nbars += (got >> r) & 1u;
    }
    return ok;
}
static int test_piano_roll(void)
{
    int bad = 0, ok;
    uint32_t i, nb = 0, lo0, steps = 0;
    track_t *t;
    ui_power_on();
    t = TSEL;
    demo_pat16(t, DEMO_ACID);                                         /* ACID: A2..A3, ties, accents, slides */
    t->p[P_ROOT] = 9; t->p[P_SCALE] = 2;
    go_page(GR_ROLL); ui.cursor = 0; ui.bank = 0;
    screen_clear(); ui.force = 1; ui_draw();
    ok = pr_columns_match(t, &nb);
    bad += check("piano roll: ACID's bars drawn at their notes' rows, ties carried, rests empty", ok && nb >= 10u);
    bad += check("  the view holds the page's notes (A2..A3 in 14 rows), MONO gray", proll.lo <= 45 && proll.lo + PR_ROWS - 1 >= 57 &&
                 screen_gray());
    t->p[P_VOICE] = V_POLY;                                           /* chords: up to 4 bars in a column */
    for (i = 0; i < 16u; i += 4u) {
        step_t *s = &t->step[i];
        s->time = ST_NOTE; s->n = 4; s->note[0] = 57; s->note[1] = 60; s->note[2] = 64; s->note[3] = 67;
        t->step[i + 1u].time = ST_TIE;
    }
    nb = 0;
    screen_clear(); ui.force = 1; ui_draw();
    bad += check("  4-note chords stacked, their ties carry all four", pr_columns_match(t, &nb));
    for (i = 0; i < NSTEP; i++) {                                     /* LEN 32, page 2 */
        step_clear(&t->step[i]);
        if (i >= 16u && i % 2u == 0u) { t->step[i].time = ST_NOTE; t->step[i].n = 1; t->step[i].note[0] = (uint8_t)(72 + i % 7u); }
    }
    t->p[P_SLEN] = 32; cursor_set(18);
    nb = 0;
    screen_clear(); ui.force = 1; ui_draw();
    bad += check("  LEN 32, the cursor on page 2: its 16 steps drawn", ui.bank == 1u && pr_columns_match(t, &nb) && nb == 8u);
    lo0 = proll.lo;                                                   /* two octaves up: the view follows in steps */
    for (i = 16; i < 32u; i++) if (t->step[i].n) t->step[i].note[0] += 24;
    for (i = 0; i < 20u && proll.lo != lo0 + 24u; i++) { frame(); steps++; }
    bad += check("  notes moved two octaves: the view follows over frames (not at once), then rests",
                 proll.lo == lo0 + 24u && steps >= 3u && steps < 20u);
    {
        uint32_t sig = ui.graph_sig;
        frame(); frame();
        bad += check("  nothing changed: the graph is not drawn again", ui.graph_sig == sig);
    }
    nb = 0;
    bad += check("  after the follow the bars match again", pr_columns_match(t, &nb));
    key_down(7); frames(200);                                         /* a key held: its row lit on the strip */
    {
        int32_t r = (int32_t)proll.lo + PR_ROWS - 1 - (int32_t)kb_chord[7][0];
        uint16_t c = r >= 0 && r < PR_ROWS ? swap16(host_screen[(PR_TOP + PR_Y0 + (uint32_t)r * PR_RH + 1u) * 240u + PR_KX + 7]) : 0;
        bad += check("  a key held: its row on the keyboard strip is the accent", kb_chn[7] && c == T_ACCENT);
    }
    key_up(7); frames(100);
    return bad;
}

/* bug fixes, second round (UI) */
static uint32_t text_in(int32_t x0, int32_t y0, int32_t x1, int32_t y1)   /* pixels in T_TEXT in the box */
{
    uint32_t n = 0;
    int32_t x, y;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            n += host_screen[y * 240 + x] == swap16(T_TEXT);
    return n;
}
static uint32_t accent_in(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    uint32_t n = 0;
    int32_t x, y;
    uint16_t a = (uint16_t)((T_ACCENT >> 8) | (T_ACCENT << 8));
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            n += host_screen[y * 240 + x] == a;
    return n;
}
static int test_bughunt_ui2(void)
{
    int bad = 0;
    uint32_t i;
    {   /* 1. a layer button pressed under a dialog and still held after it closes: dead, its keys stay notes */
        static const uint32_t BTN[2] = {B_SCL, B_GLO};
        for (i = 0; i < 2u; i++) {
            uint32_t k = white(0), ok;
            ui_power_on(); TSEL->p[P_VOICE] = V_POLY;
            go_home(); frame();
            confirm_open(CF_CLEAR_SEQ, 0); frame();
            btn_down(BTN[i]); frame(); frames(100);
            btn_down(B_OCTDN); frame(); btn_up(B_OCTDN); frame();   /* the dialog closes, the button still held */
            frames(800);
            ok = !ui.confirm && (ui.ly_t0 & LY_DEAD) && !ui.layer && !kb_mask;
            key_down(k); frame();
            ok = ok && kb_note[k] != KB_SILENT && gates() == 1u && !((kb_layer >> k) & 1u) && !ui.layer;
            key_up(k); frame();
            btn_up(BTN[i]); frame();
            bad += check(i ? "dead GLO held from a dialog: no map, the key plays a note"
                           : "dead SCL held from a dialog: no map, the key plays a note", ok);
        }
    }
    {   /* 2. STEP entry with CHRD on writes what the key sounds, as live recording does */
        static const uint32_t KEY[2] = {7u, 8u};                      /* C4, C#4 (out of C major) */
        uint32_t v, j, ok = 1;
        for (v = 0; v < 2u; v++)
            for (j = 0; j < 2u; j++) {
                track_t *t;
                step_t e, r;
                ui_power_on(); t = TSEL; t->p[P_VOICE] = v ? V_MONO : V_POLY; t->p[P_CHRD] = CH_DIA3; t->p[P_SCALE] = 1;
                track_defaults_steps(t); go_page(GR_ROLL); cursor_set(0); frame();
                key_down(KEY[j]); frame();
                e = t->step[0];
                key_up(KEY[j]); frame();
                ok &= e.n == (v ? 1u : 3u) && e.note[0] == 60u && (v || (e.note[1] == 64u && e.note[2] == 67u));
                ui_power_on(); t = TSEL; t->p[P_VOICE] = v ? V_MONO : V_POLY; t->p[P_CHRD] = CH_DIA3; t->p[P_SCALE] = 1;
                track_defaults_steps(t); go_home(); frame();
                song.rec = 1; song.playing = 1; t->seq_idx = 3; t->seq_pos = 0;
                fm1_in.notes = 1u << KEY[j]; keyboard_block();
                r = t->step[3];
                fm1_in.notes = 0; keyboard_block();
                song.rec = 0; song.playing = 0;
                ok &= r.n == e.n && !memcmp(r.note, e.note, e.n);
            }
        bad += check("STEP entry with CHRD: POLY the chord, MONO its root, as live recording writes", ok);
    }
    {   /* 3. MIXER: KNOB k lights strip k's LEVEL ring in text (its own strip, none other); OCT- held: its PAN value
         * (ui_pages.c pv_strip) */
        uint32_t k, j, ok = 1;
        int32_t Y = PV_STRIP_TOP;
        for (k = 0; k < 4u; k++) {
            ui_power_on();
            settings.palette = 1; palette_set(1);
            go_page(GR_TRK); frame(); frame();
            turn(EN_K1 + k, 1);
            ui.force = 1; frame();
            for (j = 0; j < 4u; j++) {
                int32_t X = CARD_X(j);
                uint32_t ring = text_in(X + 7, Y + 50, X + 15, Y + 90);
                ok &= j == k ? ring > 0u : ring == 0u;
            }
        }
        ui_power_on();
        settings.palette = 1; palette_set(1);
        go_page(GR_TRK); frame(); frame();
        btn_down(B_OCTDN); frame();
        turn(EN_K3, 1);
        ui.force = 1; frame();
        ok &= text_in(CARD_X(2) + 5, Y + 145, CARD_X(2) + 26, Y + 157) > 0u &&
              text_in(CARD_X(2) + 7, Y + 50, CARD_X(2) + 15, Y + 90) == 0u;
        btn_up(B_OCTDN); frame();
        bad += check("MIXER: KNOB k lights strip k's LEVEL ring, no other; OCT- held, its PAN", ok);
    }
    {   /* 4. renaming the slot the music came from renames the music: the next SAVE prefills the new name */
        char pn[16];
        uint32_t ok;
        ui_power_on();
        go_page(GR_SLOTS); song.g[G_SLOT] = 2;
        project_save_as(1, "OLD");
        project_save_as(2, "OTHER");
        project_load(1); frame();
        ok = str_eq(proj_name, "OLD");
        project_rename(2, "ELSE");
        ok &= str_eq(proj_name, "OLD");                               /* another slot: the music's name stays */
        sheet_do("Rename");                                           /* rename B on the slot list */
        while (nm.len) { nm_do(NB_DEL); }
        nm_white(13); frames(900);
        str_cpy(nm.s, "NEW", sizeof nm.s); nm.len = nm.cur = 3; nm.key = 0;
        press(B_OCTUP);
        project_name(1, pn);
        ok &= str_eq(pn, "NEW") && str_eq(proj_name, "NEW");
        sheet_do("Save here");                                        /* SAVE to B: OVERWRITE? */
        press(B_OCTUP);                                               /* YES: NAME */
        ok &= name_on() && str_eq(nm.s, "NEW");
        press(B_OCTDN);
        bad += check("rename of the loaded slot: the music's name follows, SAVE prefills it", ok);
    }
    {   /* 5. NAME: PLAY stops a transport started meanwhile (so the name can be saved), never starts it; REC ignored */
        uint32_t ok;
        ui_power_on_general(); go_page(GR_USER); ui.uslot = 3; sheet_do("Save here");
        ok = name_on();
        press(B_PLAY); frame();
        ok &= !transport_req && !song.playing && name_on();          /* stopped: PLAY starts nothing */
        press(B_REC); frame();
        ok &= !song.rec && !transport_req && name_on();
        song.playing = 1;                                             /* an external MIDI Start / the editor */
        press(B_OCTUP);
        ok &= name_on() && msg_is("STOP TO SAVE");
        press(B_REC); frame();
        ok &= !song.rec && !transport_req;
        press(B_PLAY); frame();
        ok &= transport_req == 2u && name_on();                       /* PLAY stops it, NAME stays */
        stop_transport();
        press(B_OCTUP);
        ok &= !name_on() && up_used(3);
        bad += check("NAME: PLAY stops a running transport (never starts), REC ignored, then OCT+ saves", ok);
    }
    {   /* 6. the piano roll's lowest C name ("C-1") stays inside the panel: nothing drawn left of x 3 */
        uint32_t p, x, y, out = 0;
        uint16_t bg;
        for (p = 0; p < NPALETTES; p++) {
            track_t *t;
            uint8_t lo = 0, hi = 127;
            ui_power_on(); t = TSEL; track_defaults_steps(t); t->p[P_SLEN] = 16;
            settings.palette = (uint8_t)p; palette_set(p);
            t->step[0].time = t->step[5].time = ST_NOTE; t->step[0].n = t->step[5].n = 1;
            t->step[0].note[0] = lo; t->step[5].note[0] = hi;
            go_page(GR_ROLL); cursor_set(0); ui.force = 1; frame(); frame();
            bg = (uint16_t)((T_BG >> 8) | (T_BG << 8));
            for (y = PR_TOP; y < PR_TOP + PR_H; y++)
                for (x = 0; x < 3u; x++)
                    out += host_screen[y * 240u + x] != bg;
        }
        bad += check("piano roll: the C-1 label stays inside the panel (every palette)", !out);
    }
    return bad;
}

#ifndef UI_TEST_NO_MAIN
#if !MELODEE_LOOK
/* L is a sparse face (tools/gen_aa_font.py L_CHARS): every string drawn in it has all its glyphs (the detailed look) */
static int test_large_face(void)
{
    static const char *const FIXED[] = {"TESSERA", "0123456789", "C#4 / .."};   /* splash.c, ui_menu.c; ui_draw.c draw_uboot */
    uint32_t i, missing = 0;
    const char *s;
    for (i = 0; i < NB + NE + sizeof FIXED / sizeof FIXED[0]; i++)                              /* ui_input.c setup_show: the control names */
        for (s = i < NB ? B_NAME[i] : i < NB + NE ? E_NAME[i - NB] : FIXED[i - NB - NE]; *s; s++)
            missing += glyph_at(&AF_L, (uint8_t)*s) < 0;
    return check("the L face holds every glyph of the strings drawn in it", !missing);
}
#endif


/* The FM6 algorithm charts (ui_graph.c graph_fm6: FM6_CELL, its routes fm6_routes and feedback operator
 * fm6_fb_op read from fm6_core.c FM6_ALG) against the 32 algorithms of 6-operator FM written out here as
 * "source>destination" routes, the carriers and the feedback destination. MARK I's feedback return comes
 * from OP4 / OP5 on algorithms 4 / 6, while MODERN and OPL return OP6. Also against the core itself: the carriers
 * fm6_carriers (fm6_car_ops), the feedback flags. The layout: the carriers on the bottom row and only they, a modulator one
 * row above everything it modulates, one operator per cell, columns 0..5, at most 4 rows. (The charts as drawn:
 * tests/ui_render.c's lint, fm6_lint.) */
static int test_fm6_charts(void)
{
    static const struct { const char *r, *car; char fb; } ALGS[32] = {
        {"2>1 4>3 5>4 6>5", "13", '6'}, {"2>1 4>3 5>4 6>5", "13", '2'}, {"2>1 3>2 5>4 6>5", "14", '6'},
        {"2>1 3>2 5>4 6>5", "14", '6'}, {"2>1 4>3 6>5", "135", '6'}, {"2>1 4>3 6>5", "135", '6'},
        {"2>1 4>3 5>3 6>5", "13", '6'}, {"2>1 4>3 5>3 6>5", "13", '4'}, {"2>1 4>3 5>3 6>5", "13", '2'},
        {"2>1 3>2 5>4 6>4", "14", '3'}, {"2>1 3>2 5>4 6>4", "14", '6'}, {"2>1 4>3 5>3 6>3", "13", '2'},
        {"2>1 4>3 5>3 6>3", "13", '6'}, {"2>1 4>3 5>4 6>4", "13", '6'}, {"2>1 4>3 5>4 6>4", "13", '2'},
        {"2>1 3>1 5>1 4>3 6>5", "1", '6'}, {"2>1 3>1 5>1 4>3 6>5", "1", '2'}, {"2>1 3>1 4>1 5>4 6>5", "1", '3'},
        {"2>1 3>2 6>4 6>5", "145", '6'}, {"3>1 3>2 5>4 6>4", "124", '3'}, {"3>1 3>2 6>4 6>5", "1245", '3'},
        {"2>1 6>3 6>4 6>5", "1345", '6'}, {"3>2 6>4 6>5", "1245", '6'}, {"6>3 6>4 6>5", "12345", '6'},
        {"6>4 6>5", "12345", '6'}, {"3>2 5>4 6>4", "124", '6'}, {"3>2 5>4 6>4", "124", '3'},
        {"2>1 4>3 5>4", "136", '5'}, {"4>3 6>5", "1235", '6'}, {"4>3 5>4", "1236", '5'},
        {"6>5", "12345", '6'}, {"", "123456", '6'}};
    uint32_t a, k, j, routes = 1, layout = 1, core = 1, feedback = 1;
    for (a = 0; a < 32u; a++) {
        uint8_t m[6], want[6] = {0, 0, 0, 0, 0, 0};
        uint32_t car = 0, ok = 1, fbs = 0;
        const char *s;
        for (s = ALGS[a].r; *s; s++)
            if (*s == '>') want[s[1] - '1'] |= (uint8_t)(1u << (s[-1] - '1'));
        for (s = ALGS[a].car; *s; s++) car |= 1u << (*s - '1');
        fm6_routes(a, m);
        if (memcmp(m, want, 6) || fm6_fb_op(a) != (uint32_t)(ALGS[a].fb - '1')) {
            printf("ui: FM6 algorithm %u: the chart's routes or feedback differ from the written ones\n", a + 1u);
            routes = 0;
        }
        for (k = 0; k < 6u; k++)                                    /* the core: who writes the output, who has FB */
            fbs += (FM6_ALG[a][k] & 0xC0u) == 0xC0u;
        if (fm6_car_ops(a) != car || fbs != 1u) {
            printf("ui: FM6 algorithm %u: fm6_core.c's carriers / feedback differ\n", a + 1u);
            core = 0;
        }
        feedback &= fm6_fb_source(a, FM6_MARK1) == (a == 3u ? 3u : a == 5u ? 4u : (uint32_t)(ALGS[a].fb - '1'));
        feedback &= fm6_fb_source(a, FM6_MODERN) == (uint32_t)(ALGS[a].fb - '1');
        feedback &= fm6_fb_source(a, FM6_OPL) == (uint32_t)(ALGS[a].fb - '1');
        for (k = 0; k < 6u; k++) {
            uint32_t row = FM6_CELL[a][k] >> 4, outs = 0;
            if ((row == 0u) != ((car >> k) & 1u) || (FM6_CELL[a][k] & 0x0Fu) > 5u || row > 3u) ok = 0;
            for (j = 0; j < 6u; j++) {
                if (j != k && FM6_CELL[a][j] == FM6_CELL[a][k]) ok = 0;
                if (m[j] >> k & 1u) { outs++; if (FM6_CELL[a][k] >> 4 != (FM6_CELL[a][j] >> 4) + 1u) ok = 0; }
            }
            if (!outs && !((car >> k) & 1u)) ok = 0;               /* every operator heard */
        }
        if (!ok) { printf("ui: FM6 algorithm %u: the chart's layout is off\n", a + 1u); layout = 0; }
    }
    return check("FM6 charts: the 32 algorithms' routes, carriers and feedback operator equal fm6_core.c's", routes && core) +
           check("FM6 charts: carriers on the bottom row, modulators a row up, one per cell, at most 4 rows", layout) +
           check("FM6 charts: MARK I returns OP4 / OP5 in 4 / 6; MODERN and OPL return the feedback operator", feedback);
}


static int test_home_notes(void)
{
    uint32_t saved[4], root = 99, i, held = 0;
    int bad = 0;
    const char *q;
    ui_power_on();
    bad += check("HOME has no invented notes before the first key", !graph_notes());
    key_down(7); /* C4 */
    bad += check("panel C4 enters HOME after mapping", live_last[0][1] == (1u << 28));
    key_up(7);
    frame();
    bad += check("a panel tap between frames remains visible after release", graph_notes() &&
                 live_last[0][1] == (1u << 28) && !live_held[0][1]);
    ui_power_on();
    TSEL->p[P_QUANT] = Q_MPC;
    midi_event(0x90, 0, 21, 100);
    bad += check("MPC's mapped C4 is displayed, not source MIDI note 21", live_last[0][1] == (1u << 28) && !live_last[0][0]);
    midi_event(0x80, 0, 21, 0);
    ui_power_on();
    midi_event(0x90, 0, 60, 100);
    midi_event(0x90, 1, 60, 100);
    midi_event(0x80, 0, 60, 0);
    bad += check("same pitch on another track remains held in HOME", !live_held[0][1] && live_held[1][1] == (1u << 28));
    midi_event(0xB0, 1, 120, 0);
    bad += check("CC120 clears held HOME notes only on its track", !live_held[1][1] && live_last[1][1] == (1u << 28));
    midi_event(0x90, 1, 64, 100); midi_event(0x80, 1, 64, 0);
    bad += check("each track keeps its own last notes (Stage shows the selected one's)",
                 live_last[0][1] == (1u << 28) && live_last[1][2] == (1u << 0) && !live_last[1][1]);
    ui_power_on(); song.g[G_ROUTE] = 1;   /* Multiple channels share the selected track in SEL. */
    midi_event(0x90, 0, 60, 100);
    midi_event(0x90, 10, 60, 100);
    midi_event(0x80, 0, 60, 0);
    bad += check("overlapping MIDI owners retain the HOME pitch until last release", live_held[0][1] == (1u << 28));
    midi_event(0xB0, 10, 64, 127); midi_event(0x80, 10, 60, 0);
    bad += check("sustain keeps the displayed pitch held", live_held[0][1] == (1u << 28));
    midi_event(0xB0, 10, 64, 0);
    bad += check("pedal-up releases emphasis but retains the last note", !live_held[0][1] && live_last[0][1] == (1u << 28));
    ui_power_on(); set_engine_of(TSEL, ENGI_FM6); events_block(32);
    midi_event(0x90, 0, 60, 100); midi_event(0x90, 0, 64, 100); midi_event(0x90, 0, 67, 100);
    q = chord_of((1u << 0) | (1u << 4) | (1u << 7), 0, &root);
    bad += check("FM6 notes are visible and a major triad is recognized", live_last[0][1] == (1u << 28) &&
                 live_last[0][2] == ((1u << 0) | (1u << 3)) && q && !q[0] && root == 0);
    /* C4 is bit 28 of word 1; E4/G4 are bits 0/3 of word 2. */
    for (i = 0; i < 4u; i++) saved[i] = live_last[0][i];
    input_on(&trk[3], 36, 100); input_off(&trk[3], 36);
    bad += check("drum hits do not replace HOME's last synth chord", !memcmp(saved, live_last[0], sizeof saved) && !live_last[3][1]);
    q = chord_of((1u << 0) | (1u << 4) | (1u << 7), 4, &root);
    bad += check("an inverted major triad resolves its root for slash bass", q && !q[0] && root == 0);
    q = chord_of((1u << 9) | (1u << 0) | (1u << 4) | (1u << 7), 9, &root);
    bad += check("minor seventh chord name retained from next", q && !strcmp(q, "m7") && root == 9);
    for (i = 0; i < 4u; i++) midi_forget_track(i);
    for (i = 0; i < NTRK * 4u; i++) held |= ((uint32_t *)live_held)[i];
    bad += check("panic clears every held bit without erasing the readout", !held && !memcmp(saved, live_last[0], sizeof saved));
    ui_power_on();
    return bad;
}

/* Stage (HOME, ui_stage.c): the selected track's engine's own four knobs, no footer; SEQ > PATTERNS: KNOB k queues track k's pattern; the lights' grammar:
 * dim something there, bright happening now, breathing waiting (the third plane); the DRUM lanes' flashes */
static uint32_t plane_led(uint32_t plane, uint32_t id)          /* led id in dim plane `plane` (0..2) */
{
    uint8_t q = led_pos[id];
    return q != 0xFF && ((fm1_led_dim[plane][q >> 3] >> (q & 7u)) & 1u);
}
static int test_stage(void)
{
    int bad = 0;
    int16_t *vp;
    uint32_t k, before;
    ui_power_on();
    set_engine_of(TSEL, 6);
    go_home();
    frame();
    bad += check("Stage: TRIO's knobs are its EDIT values (CUT RES PW INT2)", stage_page()->scope == SC_ENGINE &&
                 stage_page()->id[0] == P_E5 && stage_page()->id[3] == P_E1 && home_param(0, &vp) && vp == &TSEL->p[P_E5]);
    set_engine_of(TSEL, ENGI_FM6);
    go_home();
    frame();
    {
        const param_desc_t *d = home_param(0, &vp);
        int16_t was = vp ? *vp : -1;
        turn(EN_K1, d && was < d->max ? 1 : -1);
        bad += check("Stage: FM6's KNOB 1 turns its own first value", stage_page()->scope == SC_ENGINE && d && vp &&
                     *vp != was);
    }
    ui_power_on();
    stop_transport();
    go_page(GR_PATGRID);
    turn(EN_K2, 1);
    bad += check("PATTERNS stopped: KNOB 2 switches track 2 to pattern 2 at once", trk[1].pattern == 1u && trk[0].pattern == 0u);
    song.playing = 1;
    turn(EN_K3, 1);
    bad += check("  playing: KNOB 3 queues track 3's pattern 2 for its bar", trk[2].pattern == 0u && trk[2].pattern_next == 1u);
    turn(EN_K3, -1);
    bad += check("  .. back to the one playing: nothing waits", trk[2].pattern_next == 0xFFu);
    {   /* the lights: SEQ held, the pattern keys; REC armed while stopped */
        static const uint8_t PK[NPAT] = {0, 2, 4, 6, 7, 9, 11, 12};
        ui_power_on();
        ui_leds();
        for (k = 0; k < 41u; k++)
            led_pos[k] = (uint8_t)((k % FM1_NCOL) << 3 | (1u + k / FM1_NCOL));
        stop_transport();
        pattern_switch(TSEL, 2); my_steps(TSEL); pattern_switch(TSEL, 0); my_steps(TSEL);
        song.playing = 1;
        TSEL->pattern_next = 5;
        btn_down(B_SEQ);
        frame();
        fm1_ms = 0;                                       /* (the breath at its brightest) */
        ui_leds();
        bad += check("SEQ held: the pattern playing bright, one holding notes dim, the one waiting breathing, empty dark",
                     key_light(14u + PK[0]) == 2u && plane_led(1, 14u + PK[2]) && !key_light(14u + PK[2]) &&
                     plane_led(2, 14u + PK[5]) && !key_light(14u + PK[5]) && !plane_led(1, 14u + PK[5]) &&
                     !key_light(14u + PK[3]) && !plane_led(1, 14u + PK[3]) && !plane_led(2, 14u + PK[3]));
        fm1_ms = 500;                                     /* (the breath's dark step) */
        ui_leds();
        bad += check("  .. the breath goes dark between its swells", !plane_led(2, 14u + PK[5]));
        btn_up(B_SEQ);
        frame();
        stop_transport();
        song.rec = 1;
        fm1_ms = 0;
        ui_leds();
        bad += check("REC armed, stopped: REC breathes (waiting), not lit", plane_led(2, panel.btn[B_REC]) &&
                     !((fm1_led[led_pos[panel.btn[B_REC]] >> 3] >> (led_pos[panel.btn[B_REC]] & 7u)) & 1u));
        song.playing = 1;
        ui_leds();
        bad += check("  .. recording: REC lit", !plane_led(2, panel.btn[B_REC]) &&
                     ((fm1_led[led_pos[panel.btn[B_REC]] >> 3] >> (led_pos[panel.btn[B_REC]] & 7u)) & 1u));
        song.rec = 0;
        led_pos_init();
    }
    ui_power_on();
    track_select(3);
    set_engine_of(TSEL, ENGI_DRUM);
    events_block(4);
    drum_flash[3] = 0;
    input_on(TSEL, 38, 100); input_off(TSEL, 38);
    events_block(2);
    bad += check("a DRUM hit flags its lane for Stage (SNARE)", (drum_flash[3] >> 1) & 1u);
    go_home();
    frame();
    bad += check("  .. Stage takes it and lights the lane's name", !drum_flash[3] && stage.hit_t[1]);
    ui_power_on();
    return bad;
}

/* Phase 4: Capture (REC held: what the selected track played in its last bars, unarmed, into its pattern), the jam log
 * (the patterns played since PLAY, a row per track 1 loop) and TAKE JAM, autosave (stopped and untouched) */
static uint32_t cap_events(const track_t *t)
{
    uint32_t i, n = 0;
    for (i = 0; i < RECORD_MAX; i++)
        if (recording[i].vel && (recording[i].owner & 31u) == recording_owner(t) && recording_present(&recording[i])) n++;
    return n;
}
static int test_capture(void)
{
    int bad = 0;
    uint32_t i, steps;
    ui_power_on();
    recording_reset();
    track_defaults_steps(TSEL);
    TSEL->p[P_SLEN] = 16;
    transport_req = 1;
    events_block(1);                                    /* (PLAY: the sequencer from step 0) */
    for (i = 0; i < 20u; i++) {                         /* a bar and a quarter: notes on steps 2, 6 .. of bar 1 and bar 2 */
        while (cap_step[0] != (uint16_t)i) events_block(1);
        if (i % 4u == 2u) input_on(TSEL, 60 + i, 100);
        events_block(2);
        if (i % 4u == 2u) input_off(TSEL, 60 + i);
    }
    steps = TSEL->p[P_SLEN];
    hold(B_REC);
    bad += check("Capture: an empty pattern takes the bars played (2 bars: LEN 32), every note, nothing armed",
                 TSEL->p[P_SLEN] == 32 && steps == 16 && cap_events(TSEL) == 5u && !song.rec && msg_is("CAPTURED 2 BARS"));
    bad += check("  .. on their steps (2 6 10 14 18), as recorded notes", (TSEL->step[2].flags & SF_RECORDED) &&
                 TSEL->step[2].note[0] == 62 && TSEL->step[18].note[0] == 78 && TSEL->step[14].n == 1u);
    for (uint32_t repeat = 0; repeat < 8u; repeat++) hold(B_REC);
    bad += check("Capture: repeating the same take does not accumulate duplicate playback events", cap_events(TSEL) == 5u);
    hold(B_EDIT);
    bad += check("  EDIT held undoes it (LEN and steps back)", TSEL->p[P_SLEN] == 16 && !TSEL->step[2].n);
    song.rec = 1;
    hold(B_REC);
    bad += check("Capture while the track records: refused", msg_is("RECORDING"));
    song.rec = 0;
    stop_transport();
    {   /* print: REC held on a generator track (EUCLID) takes its last whole bars into STEP and plays them on */
        uint32_t ok = 1, played = 0;
        ui_power_on();
        recording_reset();
        track_defaults_steps(TSEL);
        TSEL->p[P_SLEN] = 16;
        cap_w = cap_from = 0;
        memset(cap_ev, 0, sizeof cap_ev);
        tessera_knob(0, TESS_ENG_EUCLID);
        transport_req = 1;
        events_block(1);
        while (cap_step[0] != 37u) events_block(1);     /* two bars and five steps */
        for (i = 0; i < CAP_N; i++)
            if (cap_ev[i].vel && (cap_ev[i].tr & 127u) == 0u && cap_ev[i].step < 32u) {
                played++;
                ok &= !(cap_ev[i].tr & 128u) && cap_ev[i].dur > 0u;
            }
        hold(B_REC);
        for (i = 0; i < CAP_N; i++)
            if (cap_ev[i].vel && (cap_ev[i].tr & 127u) == 0u && cap_ev[i].step < 32u)
                ok &= TSEL->step[cap_ev[i].step].n >= 1u && TSEL->step[cap_ev[i].step].note[0] == cap_ev[i].note;
        bad += check("print: EUCLID's notes go to Capture closed, with a length", played >= 4u);
        bad += check("  REC held: its two whole bars (not the one playing) on their steps, LEN 32, then STEP",
                     ok && msg_is("PRINTED 2 BARS") && TSEL->p[P_SLEN] == 32 && tessera.mode[0] == TESS_ENG_OFF);
        bad += check("  .. playing on from where it was (step 5 of 32)", TSEL->seq_idx == 5u || TSEL->seq_idx == 6u);
        hold(B_EDIT);
        bad += check("  EDIT held: the generator back, steps and LEN too", tessera.mode[0] == TESS_ENG_EUCLID &&
                     TSEL->p[P_SLEN] == 16 && seq_is_empty(TSEL));
        TSEL->step[3].n = 1; TSEL->step[3].note[0] = 30; TSEL->step[3].time = ST_NOTE;
        hold(B_REC);
        bad += check("  steps written by hand: REPLACE STEPS? first, nothing changed yet", ui.confirm == CF_PRINT &&
                     tessera.mode[0] == TESS_ENG_EUCLID && TSEL->step[3].note[0] == 30);
        press(B_OCTDN);
        bad += check("  .. OCT- keeps them", !ui.confirm && tessera.mode[0] == TESS_ENG_EUCLID && TSEL->step[3].note[0] == 30);
        hold(B_REC);
        press(B_OCTUP);
        bad += check("  .. OCT+ prints over them", !ui.confirm && msg_is("PRINTED 2 BARS") && tessera.mode[0] == TESS_ENG_OFF &&
                     TSEL->step[3].note[0] != 30);
        hold(B_EDIT);
        bad += check("  .. one EDIT held: the hand-written steps and the generator back", tessera.mode[0] == TESS_ENG_EUCLID &&
                     TSEL->step[3].note[0] == 30 && TSEL->p[P_SLEN] == 16);
        track_defaults_steps(TSEL);
        hold(B_REC);
        tessera_knob(0, TESS_ENG_EUCLID);
        hold(B_REC);
        bad += check("  printed (recorded) notes there: CLEAR TO PRINT", msg_is("CLEAR TO PRINT") &&
                     tessera.mode[0] == TESS_ENG_EUCLID && !ui.confirm);
        stop_transport();
        track_defaults_steps(TSEL);
        tessera_knob(0, -TESS_ENG_EUCLID);
        cap_w = cap_from = 0;
        memset(cap_ev, 0, sizeof cap_ev);
    }
    {   /* print with LEN 12: whole passes from a pass's start (not bars), so the printed loop joins up as it played */
        uint32_t ok = 1, played = 0;
        ui_power_on();
        recording_reset();
        track_defaults_steps(TSEL);
        TSEL->p[P_SLEN] = 12;
        cap_w = cap_from = 0;
        memset(cap_ev, 0, sizeof cap_ev);
        tessera_knob(0, TESS_ENG_EUCLID);
        transport_req = 1;
        events_block(1);
        while (cap_step[0] != 29u) events_block(1);     /* two passes of 12 and five steps */
        hold(B_REC);
        for (i = 0; i < CAP_N; i++)
            if (cap_ev[i].vel && (cap_ev[i].tr & 127u) == 0u && cap_ev[i].step < 24u) {
                played++;
                ok &= TSEL->step[cap_ev[i].step].n >= 1u && TSEL->step[cap_ev[i].step].note[0] == cap_ev[i].note;
            }
        bad += check("print, LEN 12: its two whole passes on their steps (LEN 24, not a bar's 16), then STEP",
                     ok && played >= 4u && msg_is("PRINTED 24 STEPS") && TSEL->p[P_SLEN] == 24 &&
                     tessera.mode[0] == TESS_ENG_OFF);
        bad += check("  .. playing on from where it was (step 5 of 24)", TSEL->seq_idx == 5u || TSEL->seq_idx == 6u);
        hold(B_EDIT);
        stop_transport();
        track_defaults_steps(TSEL);
        tessera_knob(0, -TESS_ENG_EUCLID);
        TSEL->p[P_SLEN] = 16;
        cap_w = cap_from = 0;
        memset(cap_ev, 0, sizeof cap_ev);
    }
    {   /* print the ARP (issue #530): REC held on an ARP track takes what the arp played, not the keys, into STEP */
        uint32_t ok = 1, played = 0;
        static const uint8_t HELD[3] = {60, 64, 67};
        ui_power_on();
        recording_reset();
        track_defaults_steps(TSEL);
        TSEL->p[P_SLEN] = 16;
        cap_w = cap_from = 0;
        memset(cap_ev, 0, sizeof cap_ev);
        TSEL->p[P_AMODE] = 1;                           /* (UP) */
        transport_req = 1;
        events_block(1);
        for (i = 0; i < 3u; i++) input_on(TSEL, HELD[i], 100);
        while (cap_step[0] != 37u) events_block(1);     /* two bars and five steps */
        for (i = 0; i < CAP_N; i++)
            if (cap_ev[i].vel && (cap_ev[i].tr & 127u) == 0u && cap_ev[i].step < 32u) {
                played++;
                ok &= !(cap_ev[i].tr & 128u) && cap_ev[i].dur > 0u && cap_ev[i].note % 12u != 1u;
            }
        bad += check("print ARP: the arp's notes go to Capture closed, with a length; the keys held don't",
                     ok && played >= 8u);
        hold(B_REC);
        ok = 1;
        for (i = 0; i < CAP_N; i++)
            if (cap_ev[i].vel && (cap_ev[i].tr & 127u) == 0u && cap_ev[i].step < 32u)
                ok &= TSEL->step[cap_ev[i].step].n >= 1u;
        bad += check("  REC held: two whole bars on their steps, LEN 32, then STEP (ARP off)",
                     ok && msg_is("PRINTED 2 BARS") && TSEL->p[P_SLEN] == 32 && !TSEL->p[P_AMODE] && !seq_is_empty(TSEL));
        hold(B_EDIT);
        bad += check("  EDIT held: the ARP back (UP), steps and LEN too", TSEL->p[P_AMODE] == 1 && TSEL->p[P_SLEN] == 16 &&
                     seq_is_empty(TSEL));
        stop_transport();
        for (i = 0; i < 3u; i++) input_off(TSEL, HELD[i]);
        TSEL->p[P_AMODE] = 0;
        track_defaults_steps(TSEL);
        cap_w = cap_from = 0;
        memset(cap_ev, 0, sizeof cap_ev);
    }
    {   /* the jam log: track 1's loop with pattern 1, then 2 twice, then 1 */
        ui_power_on();
        stop_transport();
        for (i = 0; i < NTRK; i++) trk[i].p[P_SLEN] = 4;
        transport_req = 1;
        events_block(1);
        while (jam.n < 1u) events_block(1);
        pattern_request(&trk[0], 1);
        while (jam.n < 2u) events_block(1);
        while (jam.rep[1] < 2u) events_block(1);
        pattern_request(&trk[0], 0);
        while (jam.n < 3u) events_block(1);
        stop_transport();
        bad += check("jam log: a row per change, repeats counted (1, 2 x2, 1)", jam.n == 3u && jam.pat[0][0] == 0u &&
                     jam.pat[1][0] == 1u && jam.rep[1] == 2u && jam.pat[2][0] == 0u);
        go_page(GR_SONG);
        hold(B_REC);
        bad += check("SONG: REC held takes the jam as the song (empty song: no dialog)", chain_config.count == 3u &&
                     chain_patterns[1][0] == 1u && chain_config.row[1].repeat == 2u && !ui.confirm);
        hold(B_REC);
        bad += check("  over a song with rows: the dialog first", ui.confirm == CF_TAKE_JAM);
        press(B_OCTDN);
        go_home();
    }
    {
        ui_power_on(); recording_reset();
        transport_req = 1; events_block(1);
        uint32_t generation = recording_generation;
        for (uint32_t round = 0; round < 8u; round++) {
            for (uint32_t track = 0; track < NTRK; track++)
                for (uint32_t note = 48; note < 64; note++) input_on(&trk[track], note, 100);
            for (uint32_t track = 0; track < NTRK; track++)
                for (uint32_t note = 48; note < 64; note++) input_off(&trk[track], note);
        }
        uint32_t held = 0;
        for (uint32_t event = 0; event < CAP_N; event++) held += (cap_ev[event].tr >> 7) & 1u;
        bad += check("Background Capture: releases find every retained note across four tracks and ring wraps", !held);
        for (uint32_t repeat = 0; repeat < 3u; repeat++) input_on(TSEL, 72, 100);
        input_off(TSEL, 72);
        held = 0;
        for (uint32_t event = 0; event < CAP_N; event++)
            if (cap_ev[event].note == 72 && (cap_ev[event].tr & 127u) == song.sel) held += (cap_ev[event].tr >> 7) & 1u;
        bad += check("Background Capture: final release closes repeated same-pitch onsets", !held);
        bad += check("Background Capture: unarmed jams never add playback events", recording_generation == generation && !cap_events(TSEL));
        stop_transport();
        cap_w = cap_from = 0; memset(cap_ev, 0, sizeof cap_ev);
    }
    {   /* a busy jam: all four tracks play a note on every step for two and a half bars (160 events); the selected
         * track's capture keeps every one of its 40 (the ring held 128 before: the oldest bar was lost) */
        ui_power_on(); recording_reset();
        for (i = 0; i < 4u; i++) { track_defaults_steps(&trk[i]); trk[i].p[P_SLEN] = 16; }
        cap_w = cap_from = 0; memset(cap_ev, 0, sizeof cap_ev);
        transport_req = 1; events_block(1);
        for (i = 0; i < 40u; i++) {
            uint32_t track;
            while (cap_step[0] != (uint16_t)i) events_block(1);
            for (track = 0; track < 4u; track++) input_on(&trk[track], 48 + track * 12 + i % 12, 100);
            events_block(2);
            for (track = 0; track < 4u; track++) input_off(&trk[track], 48 + track * 12 + i % 12);
        }
        hold(B_REC);
        bad += check("Capture in a busy jam (four tracks, 160 notes): the selected track's 40 notes all kept, LEN 64",
                     cap_w - cap_from >= 160u && cap_events(TSEL) == 40u && TSEL->p[P_SLEN] == 64);
        stop_transport();
        for (i = 0; i < NTRK; i++) track_defaults_steps(&trk[i]);
        recording_reset();
        cap_w = cap_from = 0; memset(cap_ev, 0, sizeof cap_ev);
    }
    {   /* autosave: a project with a slot, changed, stopped, untouched 5 s: saved once; unchanged: no write */
        uint32_t writes;
        ui_power_on();
        stop_transport();
        project_save(1);
        hold(B_HOME); ui.menu_sel = MI_AUTOSAVE;
        turn(EN_K2, -1); turn(EN_K2, -1);
        bad += check("HOME menu AUTOSAVE: KNOB 2 left disables and clamps OFF", ui.menu == 1 && !settings_autosave);
        press(B_OCTUP);
        bad += check("HOME menu AUTOSAVE: OCT+ toggles ON without leaving the menu", ui.menu == 1 && settings_autosave);
        press(B_OCTUP); turn(EN_K2, 1); turn(EN_K2, 1);
        bad += check("HOME menu AUTOSAVE: KNOB 2 right enables and clamps ON", ui.menu == 1 && settings_autosave);
        turn(EN_K2, -1); hold(B_HOME);
        TSEL->p[P_LEVEL] = 55;
        for (i = 0; i < 400u; i++) frame();
        bad += check("autosave OFF: changed, stopped, untouched project stays unsaved", stored_param(1, 0, P_LEVEL) != 55);
        btn_down(B_SAVE); press(B_REC); btn_up(B_SAVE); frame();
        bad += check("autosave OFF: SAVE + REC still saves manually", stored_param(1, 0, P_LEVEL) == 55 && !settings_autosave);
        TSEL->p[P_LEVEL] = 77;
        for (i = 0; i < 400u; i++) frame();
        hold(B_HOME); ui.menu_sel = MI_AUTOSAVE; press(B_OCTUP); hold(B_HOME);
        for (i = 0; i < 100u; i++) frame();
        bad += check("autosave re-enabled: waits a fresh five seconds before saving", stored_param(1, 0, P_LEVEL) == 55);
        writes = stored_param(1, 0, P_LEVEL) == 77;
        for (i = 0; i < 400u; i++) frame();             /* 6.4 s */
        bad += check("autosave: changed, stopped, untouched: back to its slot (B)", !writes && stored_param(1, 0, P_LEVEL) == 77);
        TSEL->p[P_LEVEL] = 66;
        for (i = 0; i < 100u; i++) frame();
        bad += check("  .. not before AUTOSAVE_MS of rest", stored_param(1, 0, P_LEVEL) == 77);
        turn(EN_K1, 1);
        for (i = 0; i < 200u; i++) frame();
        bad += check("  .. and any touch starts the rest again", stored_param(1, 0, P_LEVEL) == 77);
#if TESS_HAS_BATTERY   /* (a target without one: none shown, nothing said) */
        {   /* battery low (no bars, on the battery): BATTERY LOW once, and the next STOP saves at once */
            int ok;
            uint8_t keep_cfg = usb.config, keep_pwr = song.pwr[0];
            int32_t keep_raw = song.batt_raw;
            usb.config = 0; song.pwr[0] = 0; song.batt_raw = 600;
            frame();
            ok = !batt_low;
            song.batt_raw = 520; frame();
            ok &= batt_low && !strcmp(ui.msg, "SAVED B") && !strcmp(ui.msg2, "BATTERY LOW");   /* (stopped, changed) */
            bad += check("battery low, stopped: saved at once (SAVED B, then BATTERY LOW)",
                         ok && stored_param(1, 0, P_LEVEL) == 66);
            ui.msg_t = 0; ui.msg[0] = 0;
            song.batt_raw = 540; frame();
            ok = batt_low && !ui.msg[0];                 /* (one bar back: still low, said once) */
            seq_start(); frame();
            TSEL->p[P_LEVEL] = 44;
            for (i = 0; i < 400u; i++) frame();
            ok &= stored_param(1, 0, P_LEVEL) == 66;     /* (never while playing) */
            stop_transport(); frame(); frame();
            bad += check("  said once; playing: no save; STOP: saved straight away", ok && stored_param(1, 0, P_LEVEL) == 44);
            song.batt_raw = 570; frame();
            seq_start(); frame();
            song.batt_raw = 520; frame();
            bad += check("  going low while playing: BATTERY LOW, SAVES AT STOP", !strcmp(ui.msg, "BATTERY LOW") &&
                         !strcmp(ui.msg2, "SAVES AT STOP"));
            stop_transport(); frame(); frame();
            song.batt_raw = 570; frame();
            {                                            /* (a project with no slot: nowhere to save, it says so) */
                uint8_t keep_cur = proj_cur;
                proj_cur = PROJ_NO_SLOT;
                song.batt_raw = 520; frame();
                bad += check("  an unsaved project: BATTERY LOW, SAVE YOUR WORK (no slot to save to)",
                             !strcmp(ui.msg, "BATTERY LOW") && !strcmp(ui.msg2, "SAVE YOUR WORK"));
                proj_cur = keep_cur;
                song.batt_raw = 570; frame();
            }
            ok = !batt_low;
            song.batt_raw = 520; usb.config = 1; usb.suspended = 0; frame();
            bad += check("  charged past a bar: over; on a computer: never low", ok && !batt_low);
            usb.config = keep_cfg; song.pwr[0] = keep_pwr; song.batt_raw = keep_raw; frame();
        }
#endif
        memset(proj_bank_len, 0, sizeof proj_bank_len);
        memset(proj_bank_slot, 0, sizeof proj_bank_slot);
    }
    ui_power_on();
    return bad;
}

/* undo levels in the cache RAM's UI part (resources.c ui_cache): loads on two tracks, EDIT held twice undoes both
 * (newest first), EDIT + OCT+ redoes the older; without cache RAM one level */
static int test_undo_levels(void)
{
    int bad = 0;
    uint8_t p0, p1;
    resource_host_cache_enabled = 0;
    undo_lv = undo_sram; undo_nlv = UNDO_LV_MAX;
    ui_power_on();
    stop_transport();
    p0 = trk[0].preset;
    turn(EN_PRESET, 1);                                 /* T1: a sound load */
    track_select(1);
    p1 = trk[1].preset;
    turn(EN_PRESET, 1);                                 /* T2: another (a level of its own) */
    hold(B_EDIT);
    hold(B_EDIT);
    bad += check("ordinary SRAM: eight undo levels; EDIT held twice undoes T2's load, then T1's", undo_nlv == UNDO_LV_MAX &&
                 trk[0].preset == p0 && trk[1].preset == p1 && msg_is("UNDO T1"));
    edit_redo();
    bad += check("  EDIT + OCT+ redoes the older first (T1), T2 stays undone", trk[0].preset != p0 && trk[1].preset == p1 &&
                 msg_is("REDO T1"));
    turn(EN_PRESET, 1);                                 /* a new load: the redo levels go */
    edit_redo();
    bad += check("  a new load drops what was left to redo", msg_is("NOTHING TO REDO"));
    undo_lv = undo_sram;
    undo_nlv = UNDO_LV_MAX;
    resource_host_cache_enabled = 0;
    ui_power_on();
    return bad;
}

/* NEW SONG: SAVE > PROJECT, KNOB 1 past TMPL (NEW), KNOB 3 picks it, OCT+ (playing: the transport stops; notes unsaved: the
 * dialog first); KEY: KNOB 1
 * ROOT, 2 SCALE, 3 TEMPO, OCT+; ROLES: KNOB k track k's, OCT+ creates it: the power-on sounds (no template), BASS on
 * track 2 (a BASS sound), the key on every track, the tempo, every pattern empty, no slot */
static int test_new_song(void)
{
    int bad = 0;
    uint32_t i, src, k, empty = 1;
    ui_power_on();
    stop_transport();
    my_steps(&trk[0]);
    go_page(GR_SLOTS);
    for (i = 0; i < 6u; i++) turn(EN_K1, 1);
    bad += check("PROJECT: KNOB 1 past TMPL shows NEW (SLOT itself stays)", ui.proj_new && song.g[G_SLOT] == PROJ_TMPL);
    turn(EN_K3, 1);
    press(B_OCTUP);
    bad += check("  OCT+ on NEW with notes not saved: the dialog first", ui.confirm == CF_NEW_SONG);
    press(B_OCTUP);
    bad += check("  .. then the KEY screen", new_on() && nw.on == 1);
    turn(EN_K1, 1); turn(EN_K1, 1);                     /* D */
    turn(EN_K3, 1);
    press(B_OCTUP);
    bad += check("  OCT+: the ROLES screen", nw.on == 2);
    turn(EN_K2, 1); turn(EN_K2, 1);                     /* track 2: BASS */
    press(B_OCTUP);
    for (k = 0; k < NTRK; k++) empty &= seq_is_empty(&trk[k]);
    song.sel = 1; cur_entry(&src, &k); song.sel = 0;
    bad += check("  OCT+ creates it: HOME, every pattern empty, D on every track, the tempo, track 2 a BASS sound, no slot",
                 !new_on() && ui.home && empty && trk[0].p[P_ROOT] == 2 && trk[3].p[P_ROOT] == 2 && song.g[G_BPM] == nw.bpm &&
                 entry_cat(src, k) == CAT_BASS && proj_cur == PROJ_NO_SLOT && msg_is("NEW SONG"));
    bad += check("  .. and ENTRIES' ROLE: track 2 BASS, the KEEP tracks left as they were (AUTO)",
                 tessera.et_role[1] == 1u && tessera.et_role[0] == 0u && tessera.et_role[2] == 0u && tessera.et_role[3] == 0u);
    go_page(GR_SLOTS);
    for (i = 0; i < 6u; i++) turn(EN_K1, 1);
    turn(EN_K3, 1);
    press(B_OCTUP);
    bad += check("  a new song with nothing in it: no dialog", !ui.confirm && new_on());
    press(B_OCTDN);
    bad += check("  OCT- on KEY cancels", !new_on());
    my_steps(&trk[0]);
    go_page(GR_SLOTS);
    for (i = 0; i < 6u; i++) turn(EN_K1, 1);
    turn(EN_K3, 1);
    song.playing = 1;
    press(B_OCTUP);
    bad += check("  OCT+ on NEW while playing: the transport stops and the dialog opens (as stopped)",
                 transport_req == 2u && ui.confirm == CF_NEW_SONG);
    stop_transport();
    ui_power_on();
    return bad;
}

static int test_boot_maintenance(void)
{
    int bad = 0;
    ui_power_on();
    song.playing = 0;
    boot_work_begin("INITIALIZING PRESETS", 12u);
    uint32_t selected = song.sel;
    int16_t bpm = song.g[G_BPM];
    press(B_PLAY); turn(EN_K1, 4); press(B_OCTUP);
    bad += check("startup maintenance blocks transport, knobs and acknowledgment while writing",
                 boot_work.state == 1u && !song.playing && song.sel == selected && song.g[G_BPM] == bpm);
    boot_work_progress(3u);
    boot_work_end(1);
    ui.menu = 1; ui.confirm = CF_CLEAR_SEQ; ui.uboot = 3; ui.force = 1;
    static uint16_t screen[240 * 240];
    memcpy(screen, host_screen, sizeof screen);
    ui_draw();
    bad += check("startup failure remains above menu, dialogs and update countdown",
                 boot_work.state == 2u && !memcmp(screen, host_screen, sizeof screen));
    settings_screen = SCR_CODE[1]; fm1_ms += 3600000u; ui_draw();
    bad += check("startup failure never times out or sleeps", boot_work.state == 2u && scrn.st == SCR_ON);
    press(B_PLAY); press(B_OCTDN);
    bad += check("startup failure consumes ordinary input until acknowledged", boot_work.state == 2u && !song.playing);
    fm1_in.buttons = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
    host_pressed = fm1_in.buttons; frame(); fm1_in.buttons = 0; frame();
    bad += check("both octave buttons cannot dismiss the startup failure", boot_work.state == 2u);
    press(B_OCTUP);
    bad += check("OCT+ acknowledges startup failure", !boot_work.state && memcmp(screen, host_screen, sizeof screen));
    ui_power_on();
    return bad;
}

/* SEQ held: a pattern key let go and the next pressed between two UI frames switch patterns; neither is copied over
 * the other (from Melodee 1.4.5) */
static int test_pattern_key_handoff(void)
{
    int bad = 0;
    ui_power_on(); stop_transport();
    my_steps(TSEL); TSEL->step[0].note[0] = 48;
    pattern_switch(TSEL, 2); my_steps(TSEL); TSEL->step[0].note[0] = 72;
    pattern_switch(TSEL, 0);
    go_home(); btn_down(B_SEQ); frame();
    key_down(PAT_KEY[0]); frame();
    key_up(PAT_KEY[0]); key_down(PAT_KEY[2]);           /* (one frame: the release and the next press) */
    frame();
    key_up(PAT_KEY[2]); frame();
    btn_up(B_SEQ); frame();
    bad += check("pattern key 1 let go as key 3 goes down: pattern 3 plays, kept as it was, pattern 1 too",
                 TSEL->pattern == 2u && pattern_at(song.sel, 2)->step[0].note[0] == 72u &&
                 pattern_at(song.sel, 0)->step[0].note[0] == 48u);
    ui_power_on();
    return bad;
}

/* Stage's knobs after DRUM SOUND (the page HOME keeps): Stage's cards alone, nothing sent while they rest
 * (from Melodee 1.4.5) */
static int test_stage_knobs_after_drum(void)
{
    int bad = 0;
    uint32_t k;
    uint64_t s0;
    ui_power_on();
    track_select(3);
    set_engine_of(TSEL, ENGI_DRUM);
    go_title("DRUM SOUND");
    frame();
    go_home();
    frame(); frame();
    turn(EN_K1, 1);
    for (k = 0; k < ST_DROP + 2u; k++)
        frame();
    s0 = host_sent;
    frames(160);
    bad += check("Stage after DRUM SOUND: the knobs out, not redrawn over the page's cards each frame",
                 stage.out && host_sent == s0);
    ui_power_on();
    return bad;
}

/* ENV + OCT- / OCT+ on HOME: the selected track's TRANSPOSE an octave down / up (within +-24), both OCTs 0; the keys'
 * octave and ENV's page stay as they were; a DRUM track has none */
static int test_env_oct_transpose(void)
{
    int bad = 0;
    ui_power_on_general();
    track_select(1);
    go_home();
    frame();
    TSEL->p[P_TRANS] = 0;
    btn_down(B_ENV);
    frame();
    press(B_OCTUP);
    bad += check("ENV + OCT+ on HOME: the track's TRANSPOSE +12", TSEL->p[P_TRANS] == 12 && msg_is("TRANSPOSE +12"));
    press(B_OCTUP);
    press(B_OCTUP);
    bad += check("..again: +24 at most", TSEL->p[P_TRANS] == 24 && !trk[0].p[P_TRANS]);
    btn_up(B_ENV);
    frame();
    frame();
    bad += check("..the keys' octave untouched, ENV let go: still HOME", !song.octave && ui.home && pop.on != POP_SHEET);
    btn_down(B_ENV);
    frame();
    press(B_OCTDN);
    bad += check("ENV + OCT-: -12", TSEL->p[P_TRANS] == 12 && msg_is("TRANSPOSE +12"));
    btn_down(B_OCTDN);
    frame();
    btn_down(B_OCTUP);
    frame();
    btn_up(B_OCTUP);
    btn_up(B_OCTDN);
    frame();
    bad += check("ENV + both OCTs: back to 0", TSEL->p[P_TRANS] == 0 && msg_is("TRANSPOSE 0") && !song.octave);
    btn_up(B_ENV);
    frame();
    frame();
    bad += check("..ENV let go: still HOME", ui.home);
    press(B_OCTUP);
    bad += check("OCT+ alone: the keys' octave as before", song.octave == 1 && TSEL->p[P_TRANS] == 0);
    press(B_OCTDN);
    set_engine_of(TSEL, ENGI_DRUM);
    btn_down(B_ENV);
    frame();
    press(B_OCTUP);
    btn_up(B_ENV);
    frame();
    bad += check("a DRUM track: NOT ON DRUMS, nothing moved", msg_is("NOT ON DRUMS") && TSEL->p[P_TRANS] == 0 && !song.octave);
    ui_power_on();
    return bad;
}

#if TESS_HAS_BATTERY
/* the header's battery (ui_draw.c batt_head): its level on the battery, a bolt on external power (a computer, or 5 V
 * at LDO5V); MENU BATTERY WHEN LOW hides it except when low; saved with the settings */
static int test_battery(void)
{
    int bad = 0;
    uint8_t keep_off = settings_batt_off, keep_cfg = usb.config, keep_pwr = song.pwr[0];
    int32_t keep_raw = song.batt_raw;
    settings_batt_off = 0; usb.config = 0; song.pwr[0] = 0;
    song.batt_raw = 600; bad += check("battery: full on the battery, 3 bars", batt_head() == 3);
    song.batt_raw = 570; bad += check("  two bars", batt_head() == 2);
    song.batt_raw = 500; bad += check("  empty", batt_head() == 0);
    song.pwr[0] = 0x20u; song.batt_raw = 570;
    bad += check("  5 V in (P33 LDO5V): the bolt and the level", batt_head() == 4 + 2 && batt_shown() == 4);
    song.pwr[0] = 0; usb.config = 1; usb.suspended = 0;
    bad += check("  a computer: the bolt", batt_head() == 4 + 2);
    usb.config = 0; settings_batt_off = 1;
    bad += check("  WHEN LOW: hidden while it has two bars", batt_head() == -1);
    song.batt_raw = 540;
    bad += check("  WHEN LOW: shown at one bar", batt_head() == 1);
    song.pwr[0] = 0x20u;
    bad += check("  WHEN LOW, on external power: hidden", batt_head() == -1);
    {
        static persist_t p;
        memset(&p, 0, sizeof p);
        settings_export(&p);
        settings_batt_off = 0;
        bad += check("  WHEN LOW is saved with the settings", settings_import(&p, sizeof p) && settings_batt_off == 1u);
        p.favorites.factory[15][24] &= (uint8_t)~0x20u;
        settings_import(&p, sizeof p);
        bad += check("  settings saved before it: ON", settings_batt_off == 0u);
    }
    settings_batt_off = keep_off; usb.config = keep_cfg; song.pwr[0] = keep_pwr; song.batt_raw = keep_raw;
    return bad;
}
#endif

#if MELODEE_VOICE_BUDGET
/* MENU > OVERLOAD (ui.c ovl_tick): the header's four dots blink once when the audio faded voices to catch up, twice when
 * a half was late; nothing for the counts found at power-on; one blink at most every OVL_GAP_MS; OFF never; the totals
 * kept for GLO > SYSTEM; saved with the favorites */
static int test_overload_blink(void)
{
    int bad = 0, lit0, lit1, lit2, lit3;
    uint32_t keep_ms = fm1_ms, t;
    memset(&ovl, 0, sizeof ovl);
    OVL_SAVED = 0;
    ovl_host_sheds = 40; ovl_host_late = 7;             /* (as found: melodee_dbg survives a reset) */
    fm1_ms = 100000; ovl_tick();
    bad += check("overload: the counts at power-on: no blink, no total", !ovl_lit() && !ovl.tot_sheds && !ovl.tot_late);
    ovl_tick();
    bad += check("  nothing new: dark", !ovl_lit());
    ovl_host_sheds++; ovl_tick();
    lit0 = ovl_lit(); fm1_ms += OVL_ON_MS; ovl_tick(); lit1 = ovl_lit();
    bad += check("  voices faded: lit, then dark after OVL_ON_MS, once", lit0 && !lit1 && !ovl.n && ovl.tot_sheds == 1u);
    fm1_ms += 1000; ovl_host_late++; ovl_tick();
    bad += check("  a late half within OVL_GAP_MS: no blink, counted", !ovl_lit() && ovl.tot_late == 1u);
    fm1_ms += OVL_GAP_MS; ovl_host_late++; ovl_tick();
    t = fm1_ms;
    lit0 = ovl_lit(); fm1_ms = t + OVL_ON_MS; ovl_tick(); lit1 = ovl_lit();
    fm1_ms = t + 2u * OVL_ON_MS; ovl_tick(); lit2 = ovl_lit();
    fm1_ms = t + 3u * OVL_ON_MS; ovl_tick(); lit3 = ovl_lit();
    bad += check("  a late half later: twice (lit, dark, lit, dark)", lit0 && !lit1 && lit2 && !lit3 && ovl.tot_late == 2u);
    fm1_ms += 2u * OVL_GAP_MS;
    OVL_SAVED = OVL_OFF_TAG; ovl_host_sheds += 3; ovl_host_late++; ovl_tick();
    bad += check("  OFF: no blink, still counted for SYSTEM", !ovl_lit() && ovl.tot_sheds == 4u && ovl.tot_late == 3u);
    {
        static persist_t p;
        memset(&p, 0, sizeof p);
        settings_export(&p);
        OVL_SAVED = 0;
        bad += check("  OFF is saved with the settings", settings_import(&p, sizeof p) && !OVL_ON);
        p.favorites.factory[8][25] = 3u;                /* (the retired FX key map's bytes) */
        settings_import(&p, sizeof p);
        bad += check("  any other byte there (settings before it): BLINK", OVL_ON);
    }
    OVL_SAVED = 0;
    memset(&ovl, 0, sizeof ovl);
    ovl_host_sheds = ovl_host_late = 0;
    fm1_ms = keep_ms;
    return bad;
}
#endif


/* ARP HOLD (Theo, 3.5-beta7): keys held, ARP 2 KNOB 3 to HOLD ON, keys let go: the arpeggio goes on, stopped and
 * playing; new keys replace the latched chord; HOLD OFF releases it */
static int test_arp_hold_latch(void)
{
    int bad = 0;
    uint32_t play, i, fired;
    /* 0 stopped, 1 playing (CLK INT); 2 CLK USB, stopped, no clock coming in; 3 CLK USB, its clock seen, stopped */
    for (play = 0; play < 4u; play++) {
        static const char *const WHERE[] = {"stopped, CLK INT", "playing, CLK INT", "stopped, CLK USB, no clock",
                                            "stopped, CLK USB, its clock seen"};
        ui_power_on();
        stop_transport();
        TSEL->p[P_AMODE] = 1;
        go_title("ARP");
        song.playing = play == 1u;
        song.g[G_CLOCK] = play >= 2u;
        midi_clock.mode = play == 3u;
        fm1_in.notes |= 1u << 0 | 1u << 4; host_notes |= 1u << 0 | 1u << 4;
        frame(); events_block(CTL);
        fm1_in.buttons |= 1u << panel.btn[B_OCTDN];   /* (ARP, OCT- held: KNOB 3 HOLD) */
        turn(EN_K1 + 2u, 1);
        fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
        events_block(CTL);
        printf("    (%s)\n", WHERE[play]);
        bad += check("ARP HOLD: KNOB 3 on ARP's OCT- layer with keys held turns HOLD ON", TSEL->p[P_AHOLD] == 1);
        fm1_in.notes = 0; frame();
        for (i = 0, fired = 0; i < 6000u; i++) { uint8_t was = TSEL->arp_note; events_block(CTL); fired += TSEL->arp_note && TSEL->arp_note != was; }
        bad += check("..keys let go: the held chord keeps arpeggiating", TSEL->nheld == 2u && fired > 4u);
        fm1_in.notes |= 1u << 7; host_notes |= 1u << 7; frame(); events_block(CTL);
        fm1_in.notes = 0; frame(); events_block(CTL);
        bad += check("..a new key replaces the latched chord", TSEL->nheld == 1u);
        fm1_in.buttons |= 1u << panel.btn[B_OCTDN];
        turn(EN_K1 + 2u, -1);
        fm1_in.buttons &= ~(1u << panel.btn[B_OCTDN]);
        for (i = 0; i < 4u; i++) events_block(CTL);
        bad += check("..HOLD OFF releases it", !TSEL->p[P_AHOLD] && !TSEL->nheld && !TSEL->arp_note);
        midi_clock.mode = 0;
    }
    song.g[G_CLOCK] = 0;
    stop_transport();
    return bad;
}

/* MENU > SIM CONTROL (panel.c sim, ui_input.c sim_*): while the simulator mirrors the panel, the panel plays it only; FX +
 * GLO held 1 s, or the simulator gone, gives the panel back */
static int test_sim_control(void)
{
    int bad = 0;
    uint32_t sel, page;
    ui_power_on();
    stop_transport();
    panel_out = 0;
    hold(B_HOME);
    ui.menu_sel = MI_SIM;
    turn(EN_K2, 1);
    bad += check("SIM CONTROL without the simulator: stays off, the menu up", !sim.on && ui.menu == 1);
    panel_out = 1;
    turn(EN_K2, 1);
    bad += check("  the simulator listening: on, the menu closed, the keys quiet", sim.on == 1u && !ui.menu && kb_remote);
    sel = song.sel;
    page = ui.page;
    turn(EN_ALGO, 1);
    press(B_SEQ);
    press(B_PLAY);
    bad += check("  knobs and buttons do nothing on the FM-1", song.sel == sel && ui.page == page && !transport_req &&
                 !song.playing);
    key_down(5);
    bad += check("  a key plays nothing", gates() == 0u);
    key_up(5);
    btn_down(B_FX);
    btn_down(B_GLO);
    frames(496);
    bad += check("  FX + GLO held 0.5 s: still on", sim.on == 1u);
    frames(608);
    bad += check("  .. 1 s: ended, until both are let go", sim.on == 2u && kb_remote);
    btn_up(B_FX);
    frame();
    bad += check("  .. one let go: still waiting", sim.on == 2u);
    btn_up(B_GLO);
    frame();
    bad += check("  both let go: the panel back, no layer opened", !sim.on && !kb_remote && !ui.ly && !ui.menu);
    turn(EN_ALGO, 1);
    bad += check("  ALGORITHM picks the track again", song.sel != sel);
    sim_enter();
    bad += check("  on again", sim.on == 1u);
    panel_out = 0;
    frame();
    bad += check("  the simulator gone: off", !sim.on && !kb_remote);
    song.sel = 0;
    return bad;
}

/* each page button (GLO too, Theo 2026-11-26; SAVE always USER): back from another button, the page last used in its group, not
 * the first */
static int test_group_last_page(void)
{
    static const uint8_t BTN[] = {B_FX, B_ENV, B_LFO, B_SCL, B_EDIT, B_SEQ, B_ARP, B_GLO};   /* (SAVE: always USER) */
    int bad = 0;
    uint32_t k;
    for (k = 0; k < sizeof BTN; k++) {
        uint32_t first, second, back;
        ui_power_on();
        press(BTN[k]); first = ui.page;
        press(BTN[k]); second = ui.page;
        press(BTN[k] == B_SEQ ? B_FX : B_SEQ);
        press(BTN[k]); back = ui.page;
        bad += check("a group's button again after another's: its page last used", first == second || back == second);
    }
    return bad;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int bad = test_boot_maintenance();
#if !MELODEE_LOOK
    bad += test_large_face();
#endif
    bad += test_group_last_page();
    bad += test_arp_hold_latch();
#if TESS_HAS_BATTERY
    bad += test_battery();
#endif
#if MELODEE_VOICE_BUDGET
    bad += test_overload_blink();
#endif
    bad += test_home_notes();
    bad += test_stage();
    bad += test_capture();
    bad += test_undo_levels();
    bad += test_new_song();
    bad += test_sound_loads();
    bad += test_no_phrases();
    bad += test_rec();
    bad += test_gen_family();
    bad += test_phys_chrd_click();
    bad += test_page_order();
    bad += test_cords_page();
    bad += test_cords_scroll_playing();
    bad += test_mod_shortcut();
    bad += test_tweak2();
    bad += test_organic();
    bad += test_matrix();
    bad += test_fx_shortcut();
    bad += test_help_all();
    bad += test_help_gesture();
    bad += test_mods_page();
    bad += test_midi();
    bad += test_save();
    bad += test_actions();
    bad += test_tracks();
    bad += test_grid();
    bad += test_awake_entry();
    bad += test_constel_speed();
    bad += test_constel_layer();
    bad += test_grids_layer();
    bad += test_seed_layer();
    bad += test_roll_said();
    bad += test_page_random();
    bad += test_oct_grammar_m0();
    bad += test_gen_oct_hold();
    bad += test_chord_user();
    bad += test_step_evolve();
    bad += test_div_order();
    bad += test_quad_cols();
    bad += test_form_develop();
    bad += test_screen();
    bad += test_favorites();
    bad += test_browser();
    bad += test_display_preferences();
    bad += test_information();
    bad += test_chain();
    bad += test_product_ux();
    bad += test_mono_screens();
    bad += test_roll();
    bad += test_panel();
    bad += test_track_knob();
    bad += test_sim_control();
#if MELODEE_LOOK
    bad += test_knobs_menu();
    bad += test_ground_menu();
    bad += test_large_menu();
#endif
    bad += test_layer();
    bad += test_name();
    bad += test_edit_cycle();
    bad += test_fm6_pages();
    bad += test_boot_template();
    bad += test_old_storage_ui();
    bad += test_key_lights();
    bad += test_rec_gestures();
    bad += test_quick_save();
    bad += test_save_edit_holds();
    bad += test_midi_status();
    bad += test_tempo_select();
#if MELODEE_SLICE
#if SMP_USER_SLOTS
    bad += test_slices();
#else
    bad += check("SAMPLE and SLICE unavailable; user sample storage retired", SMP_USER_SLOTS == 0 && !eng_ok(4) && !eng_ok(13) && !eng_ok(14));
#endif
#endif
    bad += test_quick_layers();
    bad += test_chord_page();
    bad += test_song_view();
    bad += test_popups();
    bad += test_native_env_lfo();
    bad += test_step_sheets();
    /* (test_mod_rows: MOD hidden in Tessera, its routes mods: test_mods_page) */
    bad += test_patterns_queue();
    bad += test_step_dir();
    bad += test_mod_hold();
    bad += test_init_scales_patterns();
    bad += test_bughunt_ui();
    bad += test_bughunt_ui2();
    bad += test_piano_roll();
    bad += test_fm6_charts();
    bad += test_pattern_key_handoff();
    bad += test_stage_knobs_after_drum();
    bad += test_env_oct_transpose();

    if (getenv("UI_SCREEN_DIR")) chain_screens(getenv("UI_SCREEN_DIR"));
    printf(bad ? "ui: %d FAILED\n" : "ui: all passed\n", bad);
    return bad ? 1 : 0;
}
#endif
