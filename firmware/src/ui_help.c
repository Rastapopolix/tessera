/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (melodee-tess) */
/* Help (Theo 2026-10-16; tessera-notes/docs/design/phase2/help.png): ARP held, a knob turned shows what it does, its value left as it
 * is: a card over the page, dimmed, with the parameter's name, its value and its text (pid.c). Letting ARP go closes it
 * (and opens no page: ui_input.c). The FM-1's knobs cannot sense a touch, so a turn it is; turning the same knob on
 * scrolls a text longer than the card, back up again.
 * Included by ui_pages.c. */

/* The pages' own knobs, not parameters (pid.c has those): what each one does there, as ui_input.c's handlers do it.
 * The device build packs the texts with pid.c's (tools/gen_help.py reads HELP_PAGE: its entries in HP_ order) */
enum {
    HP_NONE,                                            /* (help_find's fallback: ui_test fails on it) */
    HP_UNUSED, HP_LIST_ROW, HP_CPU, HP_TIMING_STEP, HP_SCALE_FAMILY, HP_SCALE_FAV,
    HP_SLOT_PROJECT, HP_SLOT_USER, HP_SLOT_STORE, HP_MOTION_PLAY, HP_MOTION_LANE,
    HP_NOTES_STEP, HP_NOTES_NOTE, HP_NOTES_LENGTH, HP_NOTES_VEL, HP_GRID_STEP, HP_GRID_LANE, HP_GRID_HIT, HP_GRID_ACC,
    HP_HIT_STEP, HP_HIT_DRUM, HP_HIT_PITCH, HP_HIT_LENGTH,
    HP_DRUM_SOUND, HP_DRUM_TUNE, HP_DRUM_DECAY, HP_DRUM_CHAR, HP_DRUM_LEVEL,
    HP_PATTERNS, HP_SONG_SECTION, HP_SONG_TRACK, HP_SONG_PATTERN, HP_SONG_REPEATS,
    HP_BROWSE_LIST, HP_BROWSE_SOUND, HP_BROWSE_FAV, HP_BROWSE_ENGINE, HP_LIST_SOUND,
    HP_CORD_SRC, HP_CORD_MOD, HP_CORD_DST, HP_CORD_AMT, HP_MX_FROM, HP_MX_TO, HP_MX_MOD, HP_MX_OPEN,
    HP_SV_CLEAR, HP_FORM_CLEAR, HP_QUAD_COL, HP_AWAKE_A, HP_AWAKE_B, HP_POLY_RHY, HP_CONSTEL_SPEED,
#if TESS_CH_SQ
    HP_CH_STYPE, HP_CH_SINV,                            /* STEPS, OCT- held: a step's chord type, inversion (8 tracks) */
#endif
#if TESSERA_MIDI_ONLY
    HP_TM_KNOB, HP_TM_DEV, HP_CHAIN_NOW, HP_EN_REST,    /* HOME KNOBS' columns, DEVICES' ports, CHAIN's and ENERGY's KNOB 4 */
    HP_CLK_NOTES, HP_CLK_OUT, HP_CLK_TO, HP_CLK_CCIN,   /* MIDI SETUP > CLOCK's (ui_menu.c tm_clk_knob) */
    HP_AC_RATE, HP_AC_RIGHT, HP_AC_WIDTH, HP_AC_INV,    /* MIDI SETUP > AUDIO CLK's (midi_out.c ac_knob) */
    HP_CR_SET,                                          /* MIDI SETUP > CROW, OCT- held: SET (crow.c crow_set) */
    HP_TN_OUT, HP_TN_AUTO, HP_TN_TRIM, HP_TN_STR,       /* MIDI SETUP > TUNER's (ui_input.c tm_tuner_knob) */
#if TESS_CELLS
    HP_CL_RULE, HP_CL_DENS, HP_CL_SPAN,                 /* GEN in CELLS: KNOB 2..4 (no ids: tessera.c tess_knob_body) */
#endif
#if TESS_GROW
    HP_GW_PLANT, HP_GW_GEN, HP_GW_ANGLE,                /* GEN in GROW: KNOB 2..4 (likewise) */
#endif
#endif
    HP_FMOP,                                            /* FM6's operator pages: FP_R1 .. FP_OP from here */
    HP_FMVOICE = HP_FMOP + FP_OP + 1,                   /* .. the voice's: FP_PR1 .. FP_TRNSP */
    HP_FMFN = HP_FMVOICE + FP_TRNSP + 1 - FP_PR1,       /* .. the functions: FN_PBUP .. FN_ENGINE */
    HP_ORACLE = HP_FMFN + FM6_NFN,                      /* ORACLE's pages: oracle_pages.c OV_ order */
    HP_PHYS = HP_ORACLE + OV_COUNT,                     /* PHYS's EDIT knobs: MODEL .. EXC, then HARM BEND (MEMB) CHRD
                                                         * SYMP BUZZ (SYMP): PHYS_HELP */
    HP_COUNT = HP_PHYS + 13
};
/* the texts past the FM-1's (its pack, tools/gen_help.py, is HP_COUNT long; these are the 8-track builds' own, plain) */
enum {
    HP_X0 = HP_COUNT - 1,
#if TESS_FLOURISH
    HP_MV_LETTER, HP_MV_DRAW,                           /* GLO > MOVES' KNOB 1 and 4 (entries.c) */
#endif
#if TESS_INPUT
    HP_INPUT,                                           /* FX > INPUT's knobs (cord.c cord_in_add) */
#endif
#if TESS_STAGES
    HP_STAGES,                                          /* MOD > STAGES' knobs (cord.c stg_at) */
#endif
#if TESS_BREATH
    HP_BREATH,                                          /* MOD > BREATH's knobs (cord.c br_src) */
#endif
#if TESS_MAP
    HP_MAP_CUR, HP_MAP_TRK,                             /* GLO > MAP's KNOB 1 and 2 (ui_map.c) */
#endif
    HP_ALL
};
#if MELODEE_HELP_PACKED
typedef struct { const char *name; } help_t;
#define H_(id, n, t) [id] = {n}
#else
typedef struct { const char *name, *text; } help_t;
#define H_(id, n, t) [id] = {n, t}
#endif
static const help_t HELP_PAGE[HP_ALL] = {
    H_(HP_NONE, "KNOB", "No help text for this one yet."),
    H_(HP_UNUSED, "KNOB", "Does nothing on this page."),
    H_(HP_LIST_ROW, "LIST ROW", "Which row of the list KNOB 2 sets. OCT+ on a row opens its whole list of values (on "
                                "Scale: the SCALES page)."),
    H_(HP_CPU, "CPU", "How busy the FM-1 is making the sound, in percent, USB included: the average, then the "
                      "worst moment of the last second. Near 100, notes may drop or the sound crackle: fewer "
                      "voices, effects or tracks playing help."),
    H_(HP_TIMING_STEP, "TIMING", "A generator's: on a STEP track each step has its own ratchet and chance (OCT+ on a "
                                 "note: its sheet). KNOB 3, SHAPE, shapes the steps' ratchets here too."),
    H_(HP_SCALE_FAMILY, "SCALE FAMILY", "Narrows the scales KNOB 2 picks from: all of them, Western, EDO, just, "
                                        "harmonic, historical, regional, non-octave, maqam, the favourites, or "
                                        "USER: the tunings sent from the web editor (TUNING, the project's), then "
                                        "USER1 to USER4, scales of your own: with one picked, a key adds its "
                                        "note or takes it out (the root stays)."),
    H_(HP_SCALE_FAV, "SCALE FAVOURITE", "Right marks the track's scale a favourite, left unmarks it; SCALES lists the "
                                        "favourites together."),
#if TESSERA_MIDI_ONLY
    H_(HP_SLOT_PROJECT, "PROJECT SLOT", "Which project slot, A to D, then the template and New song. OCT+ opens its "
                                        "sheet: Load (Reload on the project's own slot: back as saved, playing on the "
                                        "next bar line), Save here, Rename, Boot, Erase; on New song it starts one."),
#else
    H_(HP_SLOT_PROJECT, "PROJECT SLOT", "Which project slot, A to D, then the template and New song. OCT+ opens its "
                                        "sheet: Load, Save here, Rename, Boot (the project the FM-1 starts with), "
                                        "Erase; on New song it starts one."),
#endif
    H_(HP_SLOT_USER, "USER SLOT", "Which user preset slot. OCT+ opens its sheet: Load, Save here, Rename, Send (over "
                                  "USB), Erase."),
    H_(HP_SLOT_STORE, "STORE SLOT", "Which user preset slot the FM6 sound goes to. OCT+ opens its sheet: Save here, "
                                    "Send (the patch over MIDI), Init sound (a plain sine to start from)."),
    H_(HP_MOTION_PLAY, "MOTION PLAY", "Right plays the knob moves recorded on the track's pattern, left stops them "
                                      "(they stay recorded). OCT+ opens the lane's sheet: Play, Clear the lane, Clear "
                                      "all motion."),
    H_(HP_MOTION_LANE, "MOTION LANE", "Which recorded parameter's lane is picked (the sheet's Clear clears it); the "
                                      "lanes scroll with it."),
    /* SEQ > NOTES (ui_input.c step_edit, notes_event_edit); on a DRUM track the grid (grid_edit) */
    H_(HP_NOTES_STEP, "NOTES STEP", "Moves along the pattern: one note at a time where notes are, one step at a time "
                                    "between them, empty steps too. OCT+ on a note opens its sheet: length, velocity, "
                                    "chance, ratchet, nudge, slide, move, copy, delete; held: the pattern's sheet. "
                                    "The PRESETS knob zooms."),
    H_(HP_NOTES_NOTE, "NOTES NOTE", "The picked note's pitch. QNT OFF: a semitone a detent; QNT on: a note of the "
                                    "scale (CHRD: of the chord), a note off it going to the next one first; with ENV "
                                    "held, a semitone. On an empty step the first turn writes the last note played there."),
    H_(HP_NOTES_LENGTH, "NOTES LENGTH", "How long the picked note lasts, a quarter of a step a detent; with ENV held, "
                                        "a sixteenth, for fine lengths. A long note ties over the steps after it."),
    H_(HP_NOTES_VEL, "NOTES VELOCITY", "How hard the picked note plays, 1 to 127. With ENV held instead: right slides "
                                       "into the next note, left plays it plain."),
    H_(HP_GRID_STEP, "GRID STEP", "The cursor: the step KNOB 3 and 4 edit. A white key toggles the picked lane's hit "
                                  "on its step of the page directly; black keys 10 and 11 turn the page."),
    H_(HP_GRID_LANE, "GRID LANE", "Which drum lane KNOB 3 and 4 edit: kick, snare, clap, hats, tom, rim, bell. The "
                                  "black keys 1 to 8 pick one too, and play it."),
    H_(HP_GRID_HIT, "GRID HIT", "Right puts a hit of the lane on the cursor's step, left takes it off."),
    H_(HP_GRID_ACC, "GRID ACCENT", "Right accents the lane's hit on the cursor's step (it plays louder), left takes the "
                                   "accent off. Black key 9 held with a white key does the same."),
    /* SEQ > DRUM HIT: one hit (drum_hit_edit) */
    H_(HP_HIT_STEP, "HIT STEP", "Moves through the hits one at a time, and over the steps between them. A white key "
                                "picks a step too, and adds or removes the hit there."),
    H_(HP_HIT_DRUM, "HIT DRUM", "Which of the kit's sounds the hit is: the next hit edited or added on this step is "
                                "that one."),
    H_(HP_HIT_PITCH, "HIT PITCH", "Tunes this one hit up or down, up to two octaves, in semitones; the kit's sound "
                                  "stays as it is."),
    H_(HP_HIT_LENGTH, "HIT LENGTH", "How long this one hit lasts, a sixteenth of a step a detent; FREE lets the sound "
                                    "ring its own length."),
    /* EDIT > DRUM SOUND, DRUM MIX (drum_sound_edit) */
    H_(HP_DRUM_SOUND, "DRUM SOUND", "Which of the kit's sounds the other knobs shape. Each sound keeps its own "
                                    "settings, saved with the project."),
    H_(HP_DRUM_TUNE, "DRUM TUNE", "The sound's pitch, up to two octaves up or down, in semitones."),
    H_(HP_DRUM_DECAY, "DRUM DECAY", "How long the sound rings."),
    H_(HP_DRUM_CHAR, "DRUM CHARACTER", "The sound's own colour, named by the sound: the snare's SNAPPY (its wires), "
                                       "the kick's and toms' ATTACK (their click), the others' TONE (brighter or "
                                       "darker)."),
    H_(HP_DRUM_LEVEL, "DRUM LEVEL", "The sound's level in the kit."),
    /* SEQ > PATTERNS (ui_patterns.c patgrid_edit), SONG (edit_param) */
    H_(HP_PATTERNS, "PATTERN", "This track's pattern, one of its 8: its steps, LEN, DIV, SWING and GATE (a generator's "
                               "settings stay the track's). Stopped, it switches at once; playing, when the pattern "
                               "playing ends (dashed till then); while a song plays, not at all. OCT+ opens the "
                               "sheet: Copy to (then any knob picks the place), Delete pattern."),
    H_(HP_SONG_SECTION, "SONG SECTION", "Which section of the song, a row, the other knobs edit; the empty row after "
                                        "the last adds one. PLAY (or OCT+) plays the song, STOP brings back the "
                                        "patterns you had. REC held makes the patterns played since PLAY the song "
                                        "(TAKE JAM). OCT+ held: the song's sheet."),
    H_(HP_SONG_TRACK, "SONG TRACK", "Which track KNOB 3 sets the pattern of (the track selected, as ALGORITHM "
                                    "does)."),
    H_(HP_SONG_PATTERN, "SONG PATTERN", "The pattern the track plays in this section. Turned on the empty row, it "
                                        "adds the section."),
    H_(HP_SONG_REPEATS, "SONG REPEATS", "How many times the section plays before the next one, 1 to 16: a time is "
                                          "one pass of track 1's pattern."),
    /* SAVE > PRESETS (the browser) */
    H_(HP_BROWSE_LIST, "PRESETS LIST", "Which list the sounds come from: all of them, the favourites, the recent "
                                       "ones, a category (bass, lead, pad, keys, drums ..), or one engine's sounds "
                                       "(FM6, ORACLE, TRIO ..)."),
    H_(HP_BROWSE_SOUND, "PRESETS SOUND", "The sounds in the list (the PRESETS knob too); the one shown loads when the "
                                         "knob rests. OCT+ keeps it, OCT- goes back to the sound from before."),
    H_(HP_BROWSE_FAV, "PRESETS FAVOURITE", "Right marks the sound shown a favourite, left unmarks it; FAV lists "
                                           "them."),
    H_(HP_BROWSE_ENGINE, "PRESETS ENGINE", "Switches the track to the next or previous sound engine, at its first "
                                           "sound."),
    H_(HP_LIST_SOUND, "SOUND", "The track's sound. KNOB 2 steps through PRESETS' list as the PRESETS knob does; OCT+ "
                               "opens PRESETS here: OCT+ there keeps the sound picked, OCT- goes back to this one, "
                               "and either returns to this list."),
    /* MODS (the cords: ui_cords.c), MATRIX (ui_matrix.c) */
    H_(HP_CORD_SRC, "MOD SOURCE", "What moves it: a track's LFO, envelope, velocity, key, random, controllers, its "
                                  "gate or note (its generator's or STEP pattern's), CV, or DRIFT, a slow wander, or its TIDE 1-3 or SWARM "
                                  "1-8 (LFO > ORGANIC). -- leaves the mod a fixed move. OCT+: BI swings both ways "
                                  "from the knob, UNI (+) only one way, GATE (>) all or nothing: all while the "
                                  "source is over a threshold (OCT+ held + KNOB 4), HOLD (=) the source taken on "
                                  "each bar of the destination's track and held to the next."),
    H_(HP_CORD_MOD, "MOD", "Which of the 16 mods the other knobs edit."),
    H_(HP_CORD_DST, "MOD DESTINATION", "What it moves, on which track: the voices' pitch, cutoff, shape, gain, a sound "
                                       "setting, a generator's, another mod's amount (M1-M16 AMT) or the "
                                       "project's FILL (held past half)."),
    H_(HP_CORD_AMT, "MOD AMOUNT", "How far, and which way: at a full source, 100 % is the destination's whole range "
                                  "(pitch: an octave)."),
    H_(HP_MX_FROM, "MATRIX FROM", "The track the mods come from: a row of the grid. A lit cell: a mod goes from this "
                                  "track to that one, as bright as it moves its destination now."),
    H_(HP_MX_TO, "MATRIX TO", "The track the mods go to: a column of the grid."),
    H_(HP_MX_MOD, "MATRIX MOD", "Which of the cell's mods, when it has more than one (its number in MODS)."),
    H_(HP_MX_OPEN, "MATRIX OPEN", "OCT+ opens that mod in MODS, to change it."),
    /* GEN, EVOLVE, FORM: the knobs that are no setting */
#if TESS_CH_SQ
    H_(HP_CH_STYPE, "STEP CHORD TYPE", "The chord type this step's strike plays (any HIT but HOLD, whatever MOVE BY "
                                       "says): AUTO the chord's own, else any CHRD, 9TH or DIM say, on the same root. "
                                       "STEPS, OCT- held."),
    H_(HP_CH_SINV, "STEP INVERSION", "How many times this step's chord has its lowest note moved an octave up: ROOT none, "
                                     "INV1 to INV3. STEPS, OCT- held."),
#endif
#if TESS_FLOURISH
    H_(HP_MV_LETTER, "MOVES SECTION", "Which FORM section's bar moves the page shows and the keys set: A, B or C. Each "
                                      "section has its own: a track's bars of the phrase left out, counted from the "
                                      "phrase's start. White key n: bar n of the selected track. A drum or ATLAS track "
                                      "with OCT- held: white keys 1 to 4 (or 1 to 8, its lanes) its parts out there."),
    H_(HP_MV_DRAW, "MOVES DRAW", "Turn right: every section's bar moves drawn from MOVES and STYLE, by each track's ROLE, "
                                 "from the project's SEEDs (the same seeds, the same moves). They replace what was "
                                 "there; edit them with the keys after. Turn left: the moves from before the last DRAW "
                                 "back."),
#endif
#if TESS_MAP
    H_(HP_MAP_CUR, "MAP CURSOR", "A phrase of the piece to look at: the foot says its number, its section, when it "
                                 "plays from PLAY and the tracks out there. It hides 4 seconds after the knob rests. "
                                 "While it shows: OCT+ plays the piece from there, white keys 1 to 8 pick a track."),
    H_(HP_MAP_TRK, "MAP TRACK", "The track KNOB 3 sets, down the map's rows. KNOB 3 says what it does in every section with "
                                "the marker's letter: AUTO, IN, OUT or FADE, marked by the lines along its row."),
#endif
#if TESS_INPUT
    H_(HP_INPUT, "INPUT", "The audio input into the selected track, before its FX: heard through its inserts, LEVEL, "
                          "PAN and sends, muted with it. KNOB 1 how loud (OFF: none), KNOB 2 FROM: both sides, the left "
                          "or the right. In a DAW, route audio to the plugin's sidechain input; on Andamento, the line "
                          "in."),
#endif
#if TESS_STAGES
    H_(HP_STAGES, "STAGES", "A stepped mod source: 3 to 8 values played in turn, one stage EVERY 1/16 to 4 bars "
                            "counted from PLAY, then round again. KNOB 1 how many stages (OFF: none), 2 EVERY, 3 the "
                            "stage shown, 4 its VALUE, 0 to 127; turned below 0, SKIP: the stage is passed over. Route "
                            "it in MODS from the source STAGES."),
#endif
#if TESS_BREATH
#if TESSERA_MIDI_ONLY
    H_(HP_BREATH, "BREATH", "A mod source that breathes: each breath LEN 4 to 64 bars long, give or take a quarter, "
                            "rising over IN percent of it and falling slower over the rest, now and then held at the "
                            "top (HOLD: how often). No two breaths alike, the same each time the piece plays. DEPTH: "
                            "FIXED, ENERGY (deeper as the piece builds) or PIECE (quiet at its start and end). Route it "
                            "in MODS from the source BREATH, to a track's level and filter, for a bed that ebbs and "
                            "flows. OCT+ held: MAKE BED, the mods written for you: Bed (a track), Amount, Style "
                            "AMBIENT or DUB; and Refresh, the selected track's held notes struck again every 1 to "
                            "16 bars, so a sample or a fading patch keeps going."),
#else
    H_(HP_BREATH, "BREATH", "A mod source that breathes: each breath LEN 4 to 64 bars long, give or take a quarter, "
                            "rising over IN percent of it and falling slower over the rest, now and then held at the "
                            "top (HOLD: how often). No two breaths alike, the same each time the piece plays. DEPTH: "
                            "FIXED, ENERGY (deeper as the piece builds) or PIECE (quiet at its start and end). Route it "
                            "in MODS from the source BREATH, to a track's level and filter, for a bed that ebbs and "
                            "flows."),
#endif
#endif
#if TESSERA_MIDI_ONLY
    H_(HP_TM_KNOB, "HOME KNOB", "What this knob plays on HOME, for the selected track (saved with the project): CC 1 "
                                "to 119 on the track's channel, GEN A to C (the generator's own knobs), GATE, or the "
                                "scenes' XFADE."),
    H_(HP_TM_DEV, "DEVICE", "Which device on the hub this DEV number is: a detent moves it to another port (the two "
                            "swap). OCT- held: forgets one that is away, its number free again."),
    H_(HP_CHAIN_NOW, "CHAIN NOW", "Shows the FORM's section playing now. Nothing to set."),
    H_(HP_EN_REST, "ENERGY REST", "Shows how long the rest playing now lasts, in seconds. Nothing to set."),
    H_(HP_CLK_NOTES, "NOTES OUT", "Which notes go out: KEYS only the ones you play on the keys, ALL the steps, the "
                                  "arps, recordings and generators too, OFF none. Each track on its own channel (MIDI "
                                  "OUT). Saved with the FM-1's settings."),
    H_(HP_CLK_OUT, "CLOCK OUT", "ON sends MIDI clock (24 pulses a beat, or MIDI IN's PPQN) with START and STOP while "
                                "the clock is INT. Saved with the FM-1's settings."),
    H_(HP_CLK_TO, "CLOCK TO", "Where the clock, START and STOP go: ALL devices, or one of the hub's DEV 1 to 4 (its "
                              "name). Saved with the FM-1's settings."),
    H_(HP_AC_RATE, "AUDIO CLOCK", "Clock pulses on the headphone jack's left while playing: OFF, 1/4 (a pulse a beat), "
                                  "PO (two a beat: a Pocket Operator's or a Volca's SYNC IN), 1/16 or 24 (24 a beat). "
                                  "Turn the FM-1's volume up. Kept on the FM-1, for every project."),
    H_(HP_AC_RIGHT, "AUDIO CLOCK RIGHT", "The headphone jack's right: RESET a pulse on PLAY, CLOCK the same pulses as "
                                         "the left, OFF nothing."),
    H_(HP_AC_WIDTH, "AUDIO CLOCK WIDTH", "How long each pulse lasts, 1 to 20 ms. Longer for an input that misses short "
                                         "ones; shorter than the time between pulses."),
    H_(HP_AC_INV, "AUDIO CLOCK INVERT", "ON: the pulses go negative, for an input that reacts to the other edge."),
    H_(HP_CR_SET, "CROW SET", "Fills crow's four outputs at once, from the selected track (A) and the next (B). 2 VOICE: "
                              "1 PITCH A, 2 GATE A, 3 PITCH B, 4 GATE B. 2V ENV: the same with ENV for GATE. 4 GATE: "
                              "the selected track and the next three. CLK RST: 1 CLOCK 1/16, 2 RESET, 3 CLOCK 1/4, "
                              "4 CLOCK 1/8. Only MODE and FROM change. Turn back to -- for the outputs as they were; "
                              "let OCT- go to keep them."),
    H_(HP_TN_OUT, "TUNER OUT", "The crow output AUTO, TRIM and STRETCH are for (CROW's OUT): a PITCH output patched "
                               "to the oscillator's 1 V/oct. Patch the oscillator's output to crow's input 1: while "
                               "TUNER is open, input 1 listens to it; left, input 1 does what CROW IN says again."),
    H_(HP_TN_AUTO, "TUNER AUTO", "Turn right: crow plays the output at 0, 1 and 2 V, hears the oscillator, and sets "
                                 "TRIM and STRETCH so its notes land in tune (in the oscillator's own octave); then "
                                 "checks the REF note and two octaves up. About 8 seconds: the page shows BEFORE and "
                                 "AFTER, the worst cents off. Turn left to stop it; stopped, left clears the output's "
                                 "tuning. No steady signal: the old tuning stays."),
    H_(HP_TN_TRIM, "TUNER TRIM", "Moves the output's notes up or down, in cents (a tenth a detent, faster turned). "
                                 "AUTO sets it. Saved with the project."),
    H_(HP_TN_STR, "TUNER STRETCH", "Widens or narrows the output's octaves, in cents an octave from the REF note, for "
                                   "an oscillator that does not track 1 V an octave exactly. AUTO sets it. Saved "
                                   "with the project."),
#if TESS_CELLS
    H_(HP_CL_RULE, "CELLS RULE", "The rule the cells live by, one of nine elementary automata by Wolfram's number: "
                                 "each time round, each cell's next life comes from it and its two neighbours. "
                                 "30 and 45 churn, 90 and 150 make patterns that fold, 110 grows, 184 flows. "
                                 "A new rule sows a new row from the seed."),
    H_(HP_CL_DENS, "CELLS DENS", "How full a new row is sown: each cell's chance to start alive. A row that dies "
                                 "out or stops changing is sown again."),
    H_(HP_CL_SPAN, "CELLS SPAN", "How many octaves of the scale the notes spread over. A cell crowded by live "
                                 "neighbours plays higher and louder than one alone."),
#endif
#if TESS_GROW
    H_(HP_GW_PLANT, "GROW PLANT", "The plant that grows: its rules, rewritten GEN times, then read a step at a "
                                   "time. WEED, BUSH, FERN and VINE branch; TWIG rests between; STAR and KOCH wind "
                                   "with no branches; WILD wanders. A new plant starts from its seed."),
    H_(HP_GW_GEN, "GROW GEN", "How many times the rules are rewritten: each more makes the plant several times "
                               "longer before it comes round, the same shape inside itself."),
    H_(HP_GW_ANGLE, "GROW ANGLE", "How many degrees of the scale each turn moves the note. Branch notes are "
                                   "softer, and ROUTE's VEL AT GEN sends them to a channel of their own."),
#endif
    H_(HP_CLK_CCIN, "MIDI CC IN", "ON: CCs and NRPNs coming in set the tracks' parameters. OFF: they move nothing, for a "
                                  "sequencer that sends CCs to other gear on the same channels. Bend, mod wheel, "
                                  "sustain and aftertouch always play. Saved with the FM-1's settings."),
#endif
    H_(HP_SV_CLEAR, "STEP EVOLVE CLEAR", "Turn: the steps play as written again; the next round starts afresh. REC "
                                         "held instead keeps the changes playing: they become the steps (EDIT held "
                                         "undoes it)."),
    H_(HP_FORM_CLEAR, "FORM CLEAR", "Forgets sections B and C: the phrase playing is A again."),
    H_(HP_QUAD_COL, "QUAD COL", "Which of the grid's four columns KNOB 2 (MOVE) and KNOB 3 (EVERY) set. The picture "
                                "marks it."),
    H_(HP_AWAKE_A, "AWAKE STEP A", "The picked step of loop A: a rest, or a degree of the scale, 1 to 8. KNOB 2 sets "
                                   "the same step of B. The same key again lets the step go (KNOB 1 is MODE again)."),
    H_(HP_AWAKE_B, "AWAKE STEP B", "The picked step of loop B: it lifts A's note by 0 to 7 degrees of the scale. The "
                                   "same key again lets the step go (KNOB 2 is LEN A again)."),
    H_(HP_POLY_RHY, "POLY RHY", "Which of the four rhythms DIV sets."),
    H_(HP_CONSTEL_SPEED, "CONSTELLATION SPEED", "How fast the sky flies by: a column a step, so this is the track's "
                                                "DIV (PATTERN's too), from 4 bars a step to 1/32, straight divisions "
                                                "only, so the notes land on the beat. Hold OCT- for LOCK, LEN, FILL; "
                                                "SIZE is on the GEN sheet."),
    /* FM6's pages (params.c FM6_OPD, FM6_GD, FM6_FD): an operator's (OP1 .. OP6: the PRESETS knob picks it) */
    H_(HP_FMOP + FP_R1, "EG RATE 1", "How fast the operator's envelope rises from L4 to L1 when a key goes down, its "
                                     "attack: 99 at once, 0 very slowly."),
    H_(HP_FMOP + FP_R1 + 1, "EG RATE 2", "How fast the envelope then moves from L1 to L2."),
    H_(HP_FMOP + FP_R1 + 2, "EG RATE 3", "How fast it then moves from L2 to L3, where it stays while the key is held."),
    H_(HP_FMOP + FP_R1 + 3, "EG RATE 4", "How fast it returns to L4 once the key is let go: the release."),
    H_(HP_FMOP + FP_L1, "EG LEVEL 1", "The envelope's first level, reached at R1's speed: 99 the operator at full, 0 "
                                      "silent."),
    H_(HP_FMOP + FP_L1 + 1, "EG LEVEL 2", "The envelope's second level, reached at R2's speed."),
    H_(HP_FMOP + FP_L1 + 2, "EG LEVEL 3", "The level the envelope holds while the key is held: the sustain."),
    H_(HP_FMOP + FP_L1 + 3, "EG LEVEL 4", "The level the envelope starts from and returns to after the key is let go; "
                                          "above 0 the operator never quite stops."),
    H_(HP_FMOP + FP_BP, "BREAK POINT", "The key where LDEP and RDEP start to change the operator's level: LDEP below "
                                       "it, RDEP above it."),
    H_(HP_FMOP + FP_LD, "LEFT DEPTH", "How much the operator's level changes for keys below the break point, the "
                                      "further down the more (LCRV: which way)."),
    H_(HP_FMOP + FP_RD, "RIGHT DEPTH", "How much the operator's level changes for keys above the break point, the "
                                       "further up the more (RCRV: which way)."),
    H_(HP_FMOP + FP_LC, "LEFT CURVE", "How the level changes below the break point: -LIN and -EXP lower it, +LIN and "
                                      "+EXP raise it; LIN evenly, EXP faster further out."),
    H_(HP_FMOP + FP_RC, "RIGHT CURVE", "How the level changes above the break point: -LIN and -EXP lower it, +LIN and "
                                       "+EXP raise it; LIN evenly, EXP faster further out."),
    H_(HP_FMOP + FP_RS, "RATE SCALING", "Higher keys run the operator's envelope faster, as a string dies sooner up "
                                        "high; 0 every key the same."),
    H_(HP_FMOP + FP_AMS, "AMP MOD SENS", "How much the FM LFO's AMD (and a controller sent to A) reaches this "
                                         "operator: 0 none, 3 the most."),
    H_(HP_FMOP + FP_KVS, "VELOCITY SENS", "How much playing harder raises the operator's level: 0 none, 7 the most. "
                                          "On a modulator, harder playing sounds brighter."),
    H_(HP_FMOP + FP_OL, "OUTPUT LEVEL", "The operator's level: a carrier's is how loud it is, a modulator's how much "
                                        "it brightens the operator it feeds (ALG shows which is which)."),
    H_(HP_FMOP + FP_MODE, "OSCILLATOR MODE", "RATIO: the operator's frequency follows the key, a multiple of it (CRS, "
                                             "FINE). FIXED: the same frequency on every key (CRS 1, 10, 100 or 1000 "
                                             "Hz)."),
    H_(HP_FMOP + FP_FC, "FREQ COARSE", "The operator's frequency: in RATIO a multiple of the key's, 0.5, 1, 2 .. 31; "
                                       "in FIXED 1, 10, 100 or 1000 Hz."),
    H_(HP_FMOP + FP_FF, "FREQ FINE", "Raises CRS's frequency by up to almost as much again; the value shows the whole "
                                     "ratio (or the Hz)."),
    H_(HP_FMOP + FP_DET, "DETUNE", "Detunes the operator a little, -7 to +7: a slight detune between operators beats "
                                   "slowly, a fuller sound."),
    H_(HP_FMOP + FP_OP, "OPERATOR ON", "Switches the operator off (silent, and it modulates nothing) or on: to hear "
                                       "what each one adds."),
    /* .. the voice's */
    H_(HP_FMVOICE, "PITCH EG RATE 1", "How fast the pitch moves from PL4 to PL1 when a key goes down."),
    H_(HP_FMVOICE + 1, "PITCH EG RATE 2", "How fast the pitch then moves from PL1 to PL2."),
    H_(HP_FMVOICE + 2, "PITCH EG RATE 3", "How fast it then moves to PL3, where it stays while the key is held."),
    H_(HP_FMVOICE + 3, "PITCH EG RATE 4", "How fast it returns to PL4 once the key is let go."),
    H_(HP_FMVOICE + 4, "PITCH EG LEVEL 1", "The pitch envelope's first level: 50 the note's own pitch, lower below "
                                           "it, higher above."),
    H_(HP_FMVOICE + 5, "PITCH EG LEVEL 2", "The pitch envelope's second level: 50 the note's own pitch."),
    H_(HP_FMVOICE + 6, "PITCH EG LEVEL 3", "The pitch held while the key is: 50 the note's own."),
    H_(HP_FMVOICE + 7, "PITCH EG LEVEL 4", "The pitch a note starts from and returns to after the key is let go: 50 "
                                           "the note's own."),
    H_(HP_FMVOICE + FP_ALG - FP_PR1, "ALGORITHM", "How the six operators are wired, 1 to 32: which are carriers, "
                                                  "heard, and which modulate others (the picture shows it)."),
    H_(HP_FMVOICE + FP_FB - FP_PR1, "FEEDBACK", "How much the operator with a loop modulates itself, 0 to 7: from a "
                                                "pure tone to buzz and noise."),
    H_(HP_FMVOICE + FP_OKS - FP_PR1, "OSCILLATOR SYNC", "ON starts every operator's wave afresh with each note, so "
                                                        "every attack sounds the same; OFF lets them run on."),
    H_(HP_FMVOICE + FP_LFS - FP_PR1, "FM LFO SPEED", "How fast the FM LFO moves."),
    H_(HP_FMVOICE + FP_LFD - FP_PR1, "FM LFO DELAY", "How long after a note starts the FM LFO fades in."),
    H_(HP_FMVOICE + FP_LPMD - FP_PR1, "FM LFO PITCH DEPTH", "How far the FM LFO moves the pitch, vibrato (PMS scales "
                                                            "it)."),
    H_(HP_FMVOICE + FP_LAMD - FP_PR1, "FM LFO AMP DEPTH", "How far the FM LFO moves the operators' levels, tremolo or "
                                                          "a wah on the modulators (each operator's AMS scales it)."),
    H_(HP_FMVOICE + FP_LKS - FP_PR1, "FM LFO KEY SYNC", "ON starts the FM LFO again with each note; OFF lets it run "
                                                        "on."),
    H_(HP_FMVOICE + FP_LFW - FP_PR1, "FM LFO WAVE", "The FM LFO's shape: triangle, saw down, saw up, square, sine, or "
                                                    "a random step each cycle (S&H)."),
    H_(HP_FMVOICE + FP_LPMS - FP_PR1, "PITCH MOD SENS", "How much PMD, and a controller sent to P, moves the pitch: 0 "
                                                       "none, 7 the most."),
    H_(HP_FMVOICE + FP_TRNSP - FP_PR1, "TRANSPOSE", "Moves the whole sound up or down, two octaves at most, in "
                                                    "semitones."),
    /* .. the functions (the track's own, saved with the project) */
    H_(HP_FMFN + FN_PBUP, "BEND UP", "How far the pitch bend wheel bends up, in semitones."),
    H_(HP_FMFN + FN_PBDN, "BEND DOWN", "How far the pitch bend wheel bends down, in semitones."),
    H_(HP_FMFN + FN_PBSTEP, "BEND STEP", "0 bends smoothly; above, the bend moves in steps of that many semitones."),
    H_(HP_FMFN + FN_PMODE, "PORTAMENTO", "When the pitch glides from note to note: PEDAL while the portamento pedal "
                                         "(MIDI CC 65) is down, ON always. TIME sets how long."),
    H_(HP_FMFN + FN_PTIME, "PORTAMENTO TIME", "How long a glide takes (MIDI CC 5 sets it too); 0 no glide."),
    H_(HP_FMFN + FN_GLISS, "GLISSANDO", "ON: a glide moves in semitone steps, not a smooth slide."),
    H_(HP_FMFN + FN_MWR, "WHEEL RANGE", "How far the mod wheel reaches, where W.DST sends it."),
    H_(HP_FMFN + FN_MWA, "WHEEL DESTINATION", "What the mod wheel moves: P the FM LFO's pitch depth (vibrato), A its "
                                              "amp depth (tremolo), E the operators' levels (by their AMS), or a "
                                              "mix."),
    H_(HP_FMFN + FN_FCR, "FOOT RANGE", "How far a foot controller (MIDI CC 4) reaches, where F.DST sends it."),
    H_(HP_FMFN + FN_FCA, "FOOT DESTINATION", "What the foot controller moves: P vibrato, A tremolo, E the operators' "
                                             "levels, or a mix."),
    H_(HP_FMFN + FN_BCR, "BREATH RANGE", "How far a breath controller (MIDI CC 2) reaches, where B.DST sends it."),
    H_(HP_FMFN + FN_BCA, "BREATH DESTINATION", "What the breath controller moves: P vibrato, A tremolo, E the "
                                               "operators' levels, or a mix."),
    H_(HP_FMFN + FN_ATR, "AFTERTOUCH RANGE", "How far pressing a held key harder (aftertouch) reaches, where A.DST "
                                             "sends it."),
    H_(HP_FMFN + FN_ATA, "AFTERTOUCH DEST", "What aftertouch moves: P vibrato, A tremolo, E the operators' levels, or "
                                            "a mix."),
    H_(HP_FMFN + FN_VNORM, "VELOCITY SCALING", "ON scales velocity to the narrower range classic FM sounds were made "
                                               "for; OFF uses all of MIDI's range."),
    H_(HP_FMFN + FN_ENGINE, "FM ENGINE", "How the FM is computed: MODRN clean, MARK I as the first hardware "
                                         "(grittier), OPL as the small FM chips (lo-fi)."),
    H_(HP_ORACLE + 0, "OSC A FREQ", "Oscillator A's pitch in semitones from the note: 12 an octave up, -12 down."),
    H_(HP_ORACLE + 1, "OSC A WAVE", "Oscillator A's waves: SAW, PLS (pulse) or both at once (S+P); OFF leaves it "
                                    "silent."),
    H_(HP_ORACLE + 2, "OSC A PW", "The width of A's pulse: 64 square, lower or higher thinner and more nasal. Only "
                                  "heard with PLS on."),
    H_(HP_ORACLE + 3, "SYNC", "ON: oscillator A restarts with each cycle of B, so tuning A away from B sweeps hard, "
                              "tearing overtones."),
    H_(HP_ORACLE + 4, "OSC B FREQ", "Oscillator B's pitch in semitones from the note; with B MODE FIXED or LO FIX "
                                    "its own frequency, the note ignored."),
    H_(HP_ORACLE + 5, "OSC B FINE", "Tunes B a little sharp of A: a small amount gives the slow beating of two "
                                    "detuned oscillators."),
    H_(HP_ORACLE + 6, "OSC B WAVE", "Oscillator B's waves: SAW, TRI (triangle), PLS (pulse), any mix of them, or OFF."),
    H_(HP_ORACLE + 7, "OSC B PW", "The width of B's pulse: 64 square, lower or higher thinner. Only heard with PLS "
                                  "on."),
    H_(HP_ORACLE + 8, "OSC A LEVEL", "How loud oscillator A is in the mix into the filter."),
    H_(HP_ORACLE + 9, "OSC B LEVEL", "How loud oscillator B is in the mix into the filter."),
    H_(HP_ORACLE + 10, "NOISE LEVEL", "How much white noise goes into the filter, for breath, wind or percussion."),
    H_(HP_ORACLE + 11, "OSC B MODE", "KEY: B follows the notes. FIXED: B keeps its own pitch. LO: B runs very "
                                     "slowly, a second LFO for POLY MOD."),
    H_(HP_ORACLE + 12, "CUTOFF", "Where the 4-pole low-pass filter starts to cut: lower is darker. A cord or knob "
                                 "motion can sweep it."),
    H_(HP_ORACLE + 13, "RESONANCE", "Lifts the filter's sound at the cutoff, up to a whistle: high values let the "
                                    "filter sing on its own."),
    H_(HP_ORACLE + 14, "FILTER ENV AMOUNT", "How far the filter envelope (FILT ENV) opens the cutoff on each note."),
    H_(HP_ORACLE + 15, "FILTER KEY TRACK", "How the cutoff follows the note: OFF the same for all notes, HALF or "
                                           "FULL brighter as notes go up."),
    H_(HP_ORACLE + 16, "FILTER ATTACK", "How long the filter envelope takes to open after a note starts."),
    H_(HP_ORACLE + 17, "FILTER DECAY", "How long the filter envelope then takes to fall to its SUSTAIN level."),
    H_(HP_ORACLE + 18, "FILTER SUSTAIN", "Where the filter envelope stays while a note is held."),
    H_(HP_ORACLE + 19, "FILTER RELEASE", "How long the filter envelope takes to close once the note ends."),
    H_(HP_ORACLE + 20, "AMP ATTACK", "How long a note takes to fade in."),
    H_(HP_ORACLE + 21, "AMP DECAY", "How long a note then takes to fall to its SUSTAIN level."),
    H_(HP_ORACLE + 22, "AMP SUSTAIN", "How loud a note stays while it is held."),
    H_(HP_ORACLE + 23, "AMP RELEASE", "How long a note takes to fade out once it ends."),
    H_(HP_ORACLE + 24, "POLY MOD FENV", "How much the filter envelope moves the POLY MOD destinations, note by note."),
    H_(HP_ORACLE + 25, "POLY MOD OSC B", "How much oscillator B moves the POLY MOD destinations at audio rate: "
                                         "metallic and bell-like sounds."),
    H_(HP_ORACLE + 26, "POLY MOD TO", "Where POLY MOD goes: oscillator A's FREQ, A's PW, the filter (FILT), or a mix "
                                      "of them."),
    H_(HP_ORACLE + 27, "VELOCITY", "What playing harder opens: the filter envelope (FILT), the loudness (AMP), BOTH "
                                   "or neither."),
    H_(HP_ORACLE + 28, "LFO RATE", "How fast the LFO moves, from a slow drift to a fast flutter."),
    H_(HP_ORACLE + 29, "LFO AMOUNT", "How much the LFO moves what LFO ROUTE sends it to."),
    H_(HP_ORACLE + 30, "LFO WAVE", "The LFO's shape: SAW, TRI (triangle), SQR (square) or a mix of them."),
    H_(HP_ORACLE + 31, "LFO NOISE", "Mixes noise into the LFO: higher turns its wobble into random movement."),
    H_(HP_ORACLE + 32, "LFO TO PITCH", "Which oscillators the LFO bends in pitch for vibrato: A, B, both or none."),
    H_(HP_ORACLE + 33, "LFO TO PW", "Which oscillators' pulse width the LFO moves: A, B, both or none."),
    H_(HP_ORACLE + 34, "LFO TO FILTER", "ON: the LFO also sweeps the filter's cutoff."),
    H_(HP_ORACLE + 35, "FILTER MODEL", "Which filter circuit it follows: EARLY the first models', LATE the later "
                                       "ones'. Each colors the resonance its own way."),
    H_(HP_ORACLE + 36, "VINTAGE", "How far each voice drifts from the others in pitch and tone, like an old analog "
                                  "synth warming up."),
    H_(HP_ORACLE + 37, "GLIDE", "How long each note slides in pitch from the last one: 0 none."),
    /* PHYS (eng_phys.c; the knobs' curves keep each one in its musical range) */
    H_(HP_PHYS, "MODEL", "What is played: MODAL a bar, bell or plate; STRNG a plucked or bowed string; MEMB a drum "
                         "head; SYMP a plucked string with three more ringing along, as a sitar's."),
    H_(HP_PHYS + 1, "STRUCTURE", "How the overtones sit. MODAL: left a gong's crowded ones, 16 to 48 in tune (a "
                                 "string's), then stretched, a free bar or chime near 84, a tuned bar (marimba, vibes) at "
                                 "the top. STRNG: left a buzzing bridge, 24 to 48 a plain string, right a stiff, piano-like "
                                 "one. The picture names where it is."),
    H_(HP_PHYS + 2, "BRIGHTNESS", "How bright: the strike's or pluck's tone and how long the high overtones ring. Left "
                                  "a soft mallet, right a hard one. ENV and LFO to FLT move it."),
    H_(HP_PHYS + 3, "DAMPING", "How long it rings: left a short knock, right on and on. With BOW, a drone."),
    H_(HP_PHYS + 4, "POSITION", "Where it is struck or plucked. MODAL: 0 rings every overtone, higher leaves some out "
                                "(hollower). MEMB: from the centre (round) to the rim. STRNG: 0 a plain pluck, higher "
                                "nearer the middle (rounder)."),
    H_(HP_PHYS + 5, "ACCENT", "How much harder a note at full velocity strikes: brighter, longer, louder. Softer notes "
                              "get less of it."),
    H_(HP_PHYS + 6, "BOW", "0: struck or plucked once. Above 0 (MODAL, STRNG) it is bowed instead and sounds while the "
                           "note is held, harder to the right: pads and drones."),
    H_(HP_PHYS + 7, "EXCITER", "Mixes in the strike itself: the mallet's knock, the pick's scrape. 0 none."),
    H_(HP_PHYS + 8, "HARMONICS", "The drum head: left an even one (toms, timpani: overtones out of tune), right a "
                                 "loaded one whose overtones are in tune (a tabla, a hand drum)."),
    H_(HP_PHYS + 9, "BEND", "How far the pitch drops just after the strike, up to an octave: a tom's or a tabla's "
                            "glide."),
    H_(HP_PHYS + 10, "CHORD", "What the three strings ringing along are tuned to above the note: OCT 5TH 4TH MAJ MIN "
                              "SUS 7TH. ROOT holds them on the scale's root, fifth and octave whatever is played: a drone."),
    H_(HP_PHYS + 11, "SYMPATHETIC", "How much the plucked string sets the other three ringing."),
    H_(HP_PHYS + 12, "BUZZ", "How much the plucked string buzzes on its bridge, as a sitar's or a tanpura's."),
};
#if PHYS_ON
static const uint8_t PHYS_HELP[PM_COUNT][8] = {         /* a model's E knobs: HP_PHYS + this */
    {0, 1, 2, 3, 4, 5, 6, 7}, {0, 1, 2, 3, 4, 5, 6, 7}, {0, 8, 2, 3, 4, 5, 9, 7}, {0, 10, 2, 3, 11, 5, 12, 7},
};
#endif
#undef H_

static struct {
    uint8_t on, knob;
    uint8_t top;                                        /* the text's first line shown */
    uint8_t card;                                       /* 1: only the card changed (a scroll): drawn alone */
    uint16_t pid;                                       /* PID_NONE: a page's own knob, HELP_PAGE[hp] */
    uint16_t hp;
    const char *name;                                   /* (the pid's or HELP_PAGE's name, or one made up) */
} help;
static uint32_t help_tr;                                /* the track the card's value is (MIDI OUT: its knob's) */
static uint8_t help_inner;                              /* 1: help_find for a list's row (its page, not the list) */
static char help_nbuf[24];                              /* (a name made up: "KNOB 3", "OP2 EG RATE 1", "T3 PATTERN") */
static int list_help_row(uint32_t *page, uint32_t *slot);   /* ui_list.c */
static uint32_t slot_kind(void);                        /* ui_slots.c */
static int motion_page(void);                           /* ui_motion.c */

#if !MELODEE_ACCESS
/* HELP_PAGE[hp]'s text (packed: pid.c's buffer, expanded after pid.c's texts, kept until another one's) */
static const char *help_page_text(uint32_t hp)
{
#if MELODEE_HELP_PACKED
    _Static_assert(HP_COUNT == HELP_PAGE_N, "build/gen/pid_help.h is another ui_help.c's (tools/gen_help.py)");
    return pid_help_at(PID_HELP_N + hp % HP_COUNT);
#else
    return HELP_PAGE[hp % HP_ALL].text;
#endif
}
#endif
static void help_hp(uint32_t hp)
{
    help.pid = PID_NONE;
    help.hp = (uint16_t)hp;
    help.name = HELP_PAGE[hp].name;
}
static void help_named(uint32_t hp, const char *prefix, uint32_t digit)   /* "T3 PATTERN", "OP2 EG RATE 1", "KNOB 3":
                                                                          * the prefix's 1 the digit, then hp's name */
{
    uint32_t n = str_len(prefix), i;
    help_hp(hp);
    str_cpy(help_nbuf, prefix, sizeof help_nbuf);
    for (i = 0; i < n && help_nbuf[i] != '1'; i++)
        ;
    if (i < n) help_nbuf[i] = (char)('1' + digit);
    if (hp != HP_UNUSED)
        str_cpy(help_nbuf + n, HELP_PAGE[hp].name, sizeof help_nbuf - n);
    help.name = help_nbuf;
}
static void help_unused(uint32_t k) { help_named(HP_UNUSED, "KNOB 1", k); }

/* the parameter knob k reaches on the page shown: Tessera's pages by their knobs, CORDS and CLEAR by words, the others
 * by where the knob's value lives (a track's p, the globals); a page's own knobs by what its handler does with them */
#if TESS_MAP
static uint32_t map_help_tx(uint32_t k);                 /* (ui_map.c: what MAP's KNOB 3 or 4 sets at its cursor) */
#endif
static void help_find(uint32_t k)
{
    static const uint8_t EV[4] = {TX_EV_LOCK, TX_EV_EVERY, TX_EV_AMOUNT, TX_EV_SEED};
    static const uint8_t FM[4] = {TX_FM_FORM, TX_FM_CONTRAST, 0xFF, TX_FM_FLOURISH};
    static const uint8_t TW[4] = {TX_TW_SHIFT, TX_TW_DROP, TX_TW_HUMAN, TX_TW_FOLLOW};
    static const uint8_t TW2[4] = {TX_TW_BRANCH, TX_TW_BR_TO, TX_TW_LOGIC, TX_TW_COND};
    static const uint8_t NL[4] = {TX_NL_MODE, TX_NL_LEN, TX_NL_KEYS, 0xFF};   /* (GATE: PATTERN's, below) */
    const page_t *pg = ui.home ? stage_page() : cur_page();
    uint32_t tr = song.sel, x = 0xFFu, lp, ls;
    int16_t *vp;
    help.pid = PID_NONE;
    help.hp = HP_NONE;
    help.name = 0;
    k &= 3u;
    help_tr = song.sel;
#if TESSERA_MIDI_ONLY
    if (!ui.home && page_tx(pg, k) == PG_CRSET) {        /* (CROW's SET: an action, crow.c) */
        help_hp(HP_CR_SET);
        return;
    }
    if (!ui.home && page_tx(pg, k) != PG_NOTX) {         /* (Tessera's own setting on a page: params.c page_tx) */
        help.pid = (uint16_t)PID_TESS(page_tx(pg, k) == PG_ARIV ? TX_AR_OCTM : page_tx(pg, k) >= PG_PCSTEP ? TX_PC_STEPS :
                                      page_tx(pg, k));   /* (PC SEQ's STEP,
                                                         * PROG: STEPS' text, which tells of them) */
        return;
    }
#endif
    if (!help_inner && list_help_row(&lp, &ls)) {       /* a list (SCL, VOICE ..): KNOB 1 the row, KNOB 2 its value */
        if (k == 1u) {                                  /* (the row's own help, as its page has it) */
            uint8_t was = ui.page;
            help_inner = 1;
            ui.page = (uint8_t)lp;
            help_find(ls);
            ui.page = was;
            help_inner = 0;
        } else if (k) {
            help_unused(k);
        } else {
            help_hp(HP_LIST_ROW);
        }
        return;
    }
    if (slot_kind()) {                                  /* PROJECT, USER, STORE: KNOB 1 / 2 the slot (ui_slots.c) */
        if (k < 2u) help_hp(HP_SLOT_PROJECT + (slot_kind() - 1u) % 3u);   /* (SK_PROJECT, SK_USER, SK_FM6) */
        else help_unused(k);
        return;
    }
    if (motion_page()) {                                /* (ui_motion.c motion_knob) */
        if (k < 2u) help_hp(HP_MOTION_PLAY + k);
        else help_unused(k);
        return;
    }
    if (!ui.home && pg->scope == SC_STEP) {             /* NOTES (a DRUM track's: the grid) */
        help_hp((grid_on() ? HP_GRID_STEP : HP_NOTES_STEP) + k);
        return;
    }
    if (pg->scope == SC_DRUMHIT) {
        help_hp(HP_HIT_STEP + k);
        return;
    }
    if (pg->scope == SC_DRUM) {                         /* (ids: 0 the sound, 1..3 its TUNE DECAY character, 4 LEVEL) */
        if (pg->id[k] > 4u) help_unused(k);
        else help_hp(HP_DRUM_SOUND + pg->id[k]);
        return;
    }
    if (pg->scope == SC_TRK) {                          /* MIXER: KNOB k track k's LEVEL, OCT- held its PAN */
        help.pid = (uint16_t)PID_TRACK(oct_dn_only() ? P_PAN : P_LEVEL);
        help_tr = k;
#if TESS_SCR_COUNT > 1
        if (mix_inspect())                              /* (the inspector: the selected track's LEVEL, PAN, SENDs) */
            help.pid = (uint16_t)PID_TRACK(MIX_ID[k & 3u]), help_tr = song.sel;
#endif
        return;
    }
    if (pg->graph == GR_PATGRID) {                      /* PATTERNS: KNOB k track k's */
        help_named(HP_PATTERNS, "T1 ", k);
        return;
    }
    if (pg->graph == GR_SONG || (!TESSERA_MIDI_ONLY && pg->graph == GR_BROWSE)) {   /* (PRESETS as VOICE's Sound row: its own) */
        help_hp(help_inner ? HP_LIST_SOUND : (pg->graph == GR_SONG ? HP_SONG_SECTION : HP_BROWSE_LIST) + k);
        return;
    }
    if (pg->graph == GR_SCALE_PICKER && k == 0u) {      /* (SCALES: KNOB 2 to 4 SCALE ROOT QNT, below) */
        help_hp(HP_SCALE_FAMILY);
        return;
    }
    if (scale_settings_page(pg) && k == 1u) {           /* SCL's FAV */
        help_hp(HP_SCALE_FAV);
        return;
    }
    if (!TESSERA_MIDI_ONLY && (pg->scope == SC_FM6 || pg->scope == SC_FMOP) && pg->graph != GR_FMSTORE) {   /* (FM6's patch, functions) */
        uint32_t id = pg->id[k];
        if (id == 0xFFu) help_unused(k);
        else if (pg->scope == SC_FMOP) help_named(HP_FMOP + id % (FP_OP + 1u), "OP1 ", fm6_opsel % 6u);
        else help_hp(id >= FP_SIZE ? HP_FMFN + (id - FP_SIZE) % FM6_NFN : HP_FMVOICE + (id - FP_PR1) % (HP_FMFN - HP_FMVOICE));
        return;
    }
    if (!TESSERA_MIDI_ONLY && pg->scope == SC_ORACLE) {                       /* ORACLE's patch (oracle_pages.c views) */
        if (pg->id[k] >= OV_COUNT) help_unused(k);
        else help_hp(HP_ORACLE + pg->id[k]);
        return;
    }
    if (pg->graph == GR_TIMING && k < 2u && tr < TESSERA_TRACKS && tessera.mode[tr] == TESS_ENG_OFF && !tm_layer_on()) {
        help_hp(HP_TIMING_STEP);                        /* (a STEP track: SHAPE only, ui_input.c) */
        help.name = k ? "TIMING CHANCE" : "TIMING RATCH";
        return;
    }
    if (pg->scope == SC_GLOBAL && pg->id[k] == G_INFO) {   /* SYSTEM's CPU: a meter, nothing to set */
        help_hp(HP_CPU);
        return;
    }
    if (pg->graph == GR_CORDS || pg->graph == GR_MATRIX) {
        help_hp((pg->graph == GR_CORDS ? HP_CORD_SRC : HP_MX_FROM) + k);
        return;
    }
    if (pr_layer_on() && k) {                          /* (GEN, TWEAK, OCT- held: KNOB 1 RANDOM; CHORD on GEN: KNOB 2 STRUM,
                                                        * 3 DIR, 4 OCT; TWEAK's layer below; a GEN engine's: its knob k
                                                        * on KNOB k + 1) */
        if (ch_st_layer_on()) {
            help.pid = (uint16_t)PID_TESS(k == 1u ? TX_CH_STRUM : k == 2u ? TX_CH_SDIR : TX_CH_OCT);
            return;
        }
        if (!tw_layer_on() && !quad_cols_on() && !cs_layer_on() && !gr_layer_on() && !an_layer_on() && !sd_layer_on()) {
            help_unused(k);
            return;
        }
        if (pg->graph != GR_TWEAK) k--;
    }
    if (pg->graph == GR_EVOLVE && rall_layer_on()) {   /* (EVOLVE, OCT- held: ROLL ALL, ROLL's help; PAT GEN, HOW or GRAVITY) */
        int lay = sv_layer_on() || ev_layer_on();
        if (!k) help.pid = (uint16_t)PID_TESS(TX_EV_SEED);
        else if (k == 2u && lay) help.pid = (uint16_t)PID_TESS(TX_PAT_GEN);
        else if (k == 3u && lay) help.pid = (uint16_t)PID_TESS(sv_layer_on() ? TX_SV_HOW : TX_SD_GRAVITY);
        else help_unused(k);
        return;
    }
    if (pg->graph == GR_TWEAK && tw_layer_on()) {     /* (a generator's TWEAK, OCT- held: FOLLOW's HOW, RHYTHM, HOLD) */
        if (!k) help_unused(k);
        else help.pid = (uint16_t)PID_TESS(k == 3u ? TX_TW_HOLD : k == 2u ? TX_TW_FRHY : TX_TW_FHOW);
        return;
    }
    if (pg->graph == GR_FORM && fm_layer_on()) {       /* (a generator's FORM, OCT- held: DEVELOP, the CHAIN's FOLLOW, SKIP,
                                                        * Entries' ROLE) */
        help.pid = (uint16_t)PID_TESS(k == 3u ? TX_ET_ROLE : k == 2u ? TX_FC_SKIP : k ? TX_FC_FOLLOW : TX_FM_DEVELOP);
        return;
    }
#if TESSERA_MIDI_ONLY
    if (pg->scope == SC_TMKNOBS) {                     /* HOME KNOBS: KNOB k what HOME's knob k plays (no parameter:
                                                        * the track's p, params.c tmk_desc) */
        help_hp(HP_TM_KNOB);
        str_cpy(help_nbuf, "HOME KNOB 1", sizeof help_nbuf);
        help_nbuf[10] = (char)('1' + k);
        help.name = help_nbuf;
        return;
    }
    if (tm_devs_page()) {                              /* DEVICES: KNOB k DEV k's port (ui_input.c) */
        help_named(HP_TM_DEV, "DEV 1 ", k);
        return;
    }
    if (tm_clk_page()) {
        help_hp(HP_CLK_NOTES + k);
        return;
    }
    if (tm_aclk_page()) {
        help_hp(HP_AC_RATE + k);
        return;
    }
    if (tm_tuner_page()) {
        help_hp(HP_TN_OUT + k);
        return;
    }
    if (pg->graph == GR_CHAIN && !chain_layer_on() && k == 3u) {
        help_hp(HP_CHAIN_NOW);
        return;
    }
    if (pg->graph == GR_ENERGY && !en_layer_on() && k == 3u) {
        help_hp(HP_EN_REST);
        return;
    }
#endif
    if (pg->graph == GR_PERF || (TESSERA_MIDI_ONLY && pg->graph == GR_LAND)) {   /* (the project's MACROs; LANDSCAPE's knobs
                                                        * are them too) */
        help.pid = (uint16_t)PID_TESS(TX_MACRO1 + k);
        return;
    }
    if (pg->graph == GR_PIECE) {                       /* (the project's: LENGTH, SHAPE, PEAK / COUNT, END; SHAPE USER,
                                                        * OCT- held: the point picked, its level) */
        if (piece_layer()) {
            if (k < 2u) help.pid = (uint16_t)PID_TESS(TX_PL_USER1 + (pl_pt & 7u));
            else help_unused(k);
        }
        else if (k == 2u && !piece_k3()) help_unused(k);
        else help.pid = (uint16_t)PID_TESS(k == 3u ? TX_PL_END : k == 2u ? (piece_k3() == 2 ? TX_PL_COUNT : TX_PL_PEAK) :
                                           k ? TX_PL_SHAPE : TX_PL_LENGTH);
        return;
    }
    if (pg->graph == GR_ENTRIES) {                     /* (the project's: ENTRIES, DWELL, STYLE, FADE; OCT- held the ROLEs) */
        if (entries_layer_on()) {
#if TESSERA_MIDI_ONLY
            help.pid = (uint16_t)PID_TESS(k ? TX_ET_CELLA + k - 1u : TX_ET_ROLE);   /* (the selected track's) */
            help_tr = song.sel;
#else
            help.pid = (uint16_t)PID_TESS(TX_ET_ROLE);
            help_tr = k;
#endif
        } else
            help.pid = (uint16_t)PID_TESS(k == 3u ? TX_ET_FADE : k == 2u ? TX_ET_STYLE : k ? TX_ET_DWELL : TX_ET_AMOUNT);
        return;
    }
#if TESS_MAP
    if (pg->graph == GR_MAP) {                         /* (the cursor, the track, its cell, the REPEAT or the energy) */
        if (k < 2u) help_hp(k ? HP_MAP_TRK : HP_MAP_CUR);
        else help.pid = (uint16_t)PID_TESS(map_help_tx(k)), help_tr = song.sel;
        return;
    }
#endif
#if TESSERA_TRACKS > 4
    if (pg->graph == GR_MOVES) {                       /* (KNOB 1 the section shown, 2 MOVES, 3 STYLE, 4 DRAW) */
        if (k == 0u) help_hp(HP_MV_LETTER);
        else if (k == 3u) help_hp(HP_MV_DRAW);
        else help.pid = (uint16_t)PID_TESS(k == 1u ? TX_MV_AMOUNT : TX_MV_STYLE);
        return;
    }
#endif
    if (pg->graph == GR_CHAIN) {                       /* (the project's: FORM, PHRASE, WANDER; OCT- held the REPEATs) */
        if (chain_layer_on()) help.pid = (uint16_t)PID_TESS(TX_FC_REP1 + k);
        else if (k == 3u) help_unused(k);
        else help.pid = (uint16_t)PID_TESS(k == 2u ? TX_FC_WANDER : k ? TX_FC_PHRASE : TX_FC_FORM);
        return;
    }
    if (pg->graph == GR_EVOLVE && tessera_step_on(tr)) {   /* STEP EVOLVE */
        static const uint8_t SV[3] = {TX_SV_LOCK, TX_SV_EVERY, TX_SV_AMOUNT};
        if (k == 3u) {
            help_hp(HP_SV_CLEAR);
            return;
        }
        x = SV[k];
    } else if (pg->graph == GR_EVOLVE) x = EV[k];
    else if (pg->graph == GR_TWEAK) x = TW[k];
    else if (pg->graph == GR_TWEAK2) x = TW2[k];
    else if (pg->graph == GR_NOTELEN) x = NL[k];
#if TESS_CH_NOTES
    else if (pg->graph == GR_CHCARDS) x = k == 3u ? TX_CH_ULEN : TX_CH_PROG;
#if TESS_CH_SQ
    else if (pg->graph == GR_CHSTEPS && chs_layer_on() && (k == 1u || k == 2u)) {
        help_hp(k == 1u ? HP_CH_STYPE : HP_CH_SINV);
        return;
    } else if (pg->graph == GR_CHSTEPS && chs_layer_on() && k == 3u) {
        help_unused(k);
        return;
    }
#endif
    else if (pg->graph == GR_CHSTEPS) x = k == 3u ? TX_CH_ODEG : TX_CH_SLEN;
#endif
    else if (pg->graph == GR_TIMING && tm_layer_on()) x = k > 1u ? 0xFFu : k ? TX_SUB_SPLIT_HOW : TX_SUB_SPLIT;
    else if (pg->graph == GR_TIMING) x = k == 3u ? TX_SUB_HUMAN : k == 2u ? TX_SUB_SHAPE : k ? TX_SUB_CHANCE : TX_SUB_RATCH;
    else if (pg->graph == GR_ENERGY && en_layer_on()) x = k ? 0xFFu : TX_EN_DEPTH;
    else if (pg->graph == GR_ENERGY && k < 3u) x = k == 2u ? TX_EN_LEVEL : k ? TX_EN_RESTS : TX_EN_ARC;
    else if (pg->graph == GR_MIDICH) { x = midi_layer_on() ? TX_MIDI_TR : TX_MIDI_CH; help_tr = UI_BASE + k; }   /* (KNOB k:
                                                                                                    * track k's) */
    else if (pg->graph == GR_KEYLINK) x = k == 3u ? TX_QNT_LINK : k ? TX_FC_KEYB + k - 1u : TX_KEY_LINK;
    else if (pg->graph == GR_ORGANIC && k < 2u) x = k ? TX_ORG_RATE : TX_ORG_SPEED;
#if TESS_INPUT
    else if (pg->graph == GR_INPUT) {
        help_hp(HP_INPUT);
        return;
    }
#endif
#if TESS_STAGES
    else if (pg->graph == GR_STAGES) {
        help_hp(HP_STAGES);
        return;
    }
#endif
#if TESS_BREATH
    else if (pg->graph == GR_BREATH) {
        help_hp(HP_BREATH);
        return;
    }
#endif
    else if (pg->graph == GR_FORM) {
        x = FM[k];
        if (x == 0xFFu) {
            help_hp(HP_FORM_CLEAR);
            return;
        }
    } else if (pg->graph == GR_STEPS && pg->fam == FAM_GEN && tr < TESSERA_TRACKS && (k == 0u || tessera.mode[tr] != TESS_ENG_OFF))
    {
        if (!k && quad_cols_on()) {
            help_hp(HP_QUAD_COL);
            return;
        }
        x = k == 0u ? (uint32_t)TX_MODE : GEN_KNOB_TX[tessera.mode[tr] % TESS_ENG_COUNT][k - 1u];
        if (tessera.mode[tr] == TESS_ENG_AWAKE && k <= 1u && tessera_awake(tr)->edit) {   /* (a step picked) */
            help_hp(HP_AWAKE_A + k);
            return;
        }
        if (tessera.mode[tr] == TESS_ENG_POLY && k == 1u) {   /* (RHY: the page's choice, no setting of its own) */
            help_hp(HP_POLY_RHY);
            return;
        }
#if TESS_CELLS
        if (tessera.mode[tr] == TESS_ENG_CELLS && k) {  /* (RULE, DENS, SPAN: no ids of their own) */
            help_hp(HP_CL_RULE + k - 1u);
            return;
        }
#endif
#if TESS_GROW
        if (tessera.mode[tr] == TESS_ENG_GROW && k) {  /* (PLANT, GEN, ANGLE: likewise) */
            help_hp(HP_GW_PLANT + k - 1u);
            return;
        }
#endif
        if (k && quad_cols_on()) {                      /* (QUAD, OCT- held: the columns') */
            uint32_t c = tessera.qcol_sel & 3u;
            help.pid = (uint16_t)PID_TESS(k == 1u ? TX_QD_MOVE1 + c : k == 2u ? TX_QD_EVERY1 + c : TX_QD_RANGE);
            return;
        }
        if (gr_layer_on()) {                            /* (GRIDS, OCT- held: KICK, SNR, HAT) */
            help.pid = (uint16_t)PID_TESS(TX_GRD_KICK + (k & 3u));
            return;
        }
        if (sd_layer_on()) {                            /* (TURING, EUCLID, MARKOV, MORPH, OCT- held: SOURCE, KEEP,
                                                         * GRAVITY) */
            if (k < 2u) help.pid = (uint16_t)PID_TESS(TX_SD_SOURCE + k);
            else if (k == 2u) help.pid = (uint16_t)PID_TESS(TX_SD_GRAVITY);
            else help_unused(k);
            return;
        }
        if (an_layer_on()) {                            /* (ANSWER, OCT- held: SOURCE, ORDER, SHIFT) */
            help.pid = (uint16_t)(k ? PID_TESS(TX_AN_ORDER + (k - 1u)) : PID_TESS(TX_SD_SOURCE));
            return;
        }
        if (cs_layer_on()) {                            /* (CONSTELLATION, OCT- held: LOCK, LEN, FILL) */
            static const uint8_t CSL[4] = {TX_EV_LOCK, TX_CS_LEN, TX_CS_FILL, TX_CS_SIZE};
            help.pid = (uint16_t)PID_TESS(CSL[k & 3u]);
            return;
        }
        if (tessera.mode[tr] == TESS_ENG_CONSTEL && k == 3u) {   /* (SPEED: the track's DIV, in another order) */
            help_hp(HP_CONSTEL_SPEED);
            return;
        }
        if (tessera.mode[tr] == TESS_ENG_POLY && k == 2u) x += tessera_poly(tr)->sel & 3u;
    }
    if (x != 0xFFu) {
        help.pid = (uint16_t)PID_TESS(x);
        return;
    }
#if PHYS_ON
    if (page_desc(pg, k, &vp) && vp >= TSEL->p + P_E0 && vp < TSEL->p + P_E0 + 8 && TSEL->eng_req % NENGINES == ENGI_PHYS) {
        help_hp(HP_PHYS + PHYS_HELP[(uint32_t)TSEL->p[P_E0] % PM_COUNT][vp - TSEL->p - P_E0]);   /* (the engine's own) */
        return;
    }
#endif
    if (page_desc(pg, k, &vp) && vp) {
        if (vp >= TSEL->p && vp < TSEL->p + P_COUNT) help.pid = (uint16_t)PID_TRACK(vp - TSEL->p);
        else if (pg->scope == SC_GLOBAL && pg->id[k] < G_COUNT) help.pid = (uint16_t)PID_GLOBAL(pg->id[k]);
    }                                                   /* (the device's: A4, BUDGET, BOOT, DRUM in copies of their own) */
    if (help.pid == PID_NONE && pg->id[k] == 0xFFu) {   /* (an empty column) */
        help_unused(k);
        return;
    }
    if (help.pid == PID_NONE || !pid_find(help.pid)) {   /* (none of the above: ui_test's help check fails on it) */
        const param_desc_t *d = page_desc(pg, k, &vp);
        help_hp(HP_NONE);
        if (d && d->label && d->label[0]) help.name = d->label;
    }
}

/* the card's value (the screen reader will want it too): as the knobs' columns show it, a name whole ("TURING": the columns cut one to 5) */
static void help_value(const pid_entry_t *e, char *val, uint32_t size)
{
    const param_desc_t *d = e && !(e->flags & PID_F_ACTION) ? pid_desc(e->pid, help_tr) : 0;
    const char *unit = "";
    int32_t v;
    val[0] = 0;
    if (!d)
        return;
    v = pid_get(e->pid, help_tr);
    param_format(d, v, val, &unit);
    if (d->fmt == F_ENUM && d->names && d->names != N_ROUTE)
        str_cpy(val, d->names[clamp(v, d->min, d->max)], size);
    if (e->pid == PID_TESS(TX_SD_SOURCE) && answer_own(help_tr)) str_cpy(val, "OWN PATTERN", size);   /* (ui_draw: OWN) */
    if (unit[0] && str_len(val) + str_len(unit) + 2u < size) {
        str_cpy(val + str_len(val), " ", 2);
        str_cpy(val + str_len(val), unit, 8);
    }
}
#if !MELODEE_ACCESS
/* The card: 228 x 214 under the header, over the page. Its text in one size, 15 px (Theo 2026-10-23: 10 and 12 px were
 * too small to read); a text longer than the card scrolls */
#define HELP_X 6
#define HELP_Y 22
#define HELP_W 228
#define HELP_H 214
#define HELP_TW 204                                     /* (the text's width) */
#define HELP_FONT (&AF_M)
#define HELP_T0 30
#define HELP_T1 190
#define HELP_LH 18u
#define HELP_TEXT_W(f, s) (mo_tw(s) * 2)
#define HELP_ROWS ((HELP_T1 - HELP_T0) / HELP_LH)       /* (the lines the card shows) */

/* text's words wrapped to lines of HELP_TW px in font f: each line's start and length (at most max of them); returns
 * how many lines it takes (all of them, also past max) */
static uint32_t help_wrap(const aafont_t *f, const char *text, uint16_t *at, uint8_t *len, uint32_t max)
{
    char line[64];
    uint32_t i = 0, start = 0, n = 0, lines = 0;
    while (text && text[start]) {
        uint32_t end = i;
        while (text[end] && text[end] != ' ') end++;
        if (end - start < sizeof line) {
            memcpy(line, text + start, end - start);
            line[end - start] = 0;
        }
        if ((end - start >= sizeof line || HELP_TEXT_W(f, line) > HELP_TW) && n) {   /* (the line up to the last word) */
            if (lines < max) at[lines] = (uint16_t)start, len[lines] = (uint8_t)(n - start);
            lines++;
            start = i = n + 1u;
            n = 0;
            continue;
        }
        if (!text[end]) {
            if (lines < max) at[lines] = (uint16_t)start, len[lines] = (uint8_t)(end - start < 63u ? end - start : 63u);
            return lines + 1u;
        }
        n = end;
        i = end + 1u;
    }
    return lines;
}
static const char *help_text(void)
{
    const pid_entry_t *e = help.pid != PID_NONE ? pid_find(help.pid) : 0;
    return e ? pid_help(e) : help_page_text(help.hp);
}
static uint32_t help_count(void)
{
    uint16_t at[1];
    uint8_t len[1];
    return help_wrap(HELP_FONT, help_text(), at, len, 0);
}

/* ui_input.c: knob k turned s with ARP held; 1 = its help shown (the turn does nothing else). The first turn shows it;
 * turning on the same knob scrolls a text longer than the card, back up again. A scroll draws the card alone
 * (help.card), not the page under it again: drawing that first showed the page for a moment, a flicker */
static int help_knob(uint32_t k, int32_t s)
{
    if ((!(fm1_in.buttons & (1u << panel.btn[B_ARP])) && !UZ_HELP_PIN) || ui.menu || ui.confirm || ui.layer)   /* (a
                                                         * popup: ui_input.c; UZ_HELP_PIN: a card the mouse opened) */
        return 0;
    if (!help.on || help.knob != k) {
        help_find(k);
        help.knob = (uint8_t)k;
        help.top = 0;
        help.on = 1;
        ui.force = 1;
        return 1;
    }
    if (s > 0 && help.top + HELP_ROWS < help_count()) help.top++;
    else if (s < 0 && help.top) help.top--;
    else return 1;
    help.card = 1;
    return 1;
}

/* a strip of the card (a canvas holds 240 x 124 at most), each drawing the whole card at cv_oy = -its top: the name in
 * the theme's colour, the value right, the text, what the knob does next under a line */
static void help_strip(int32_t top, int32_t h, const char *name, const char *val, const char *text)
{
    const aafont_t *f = HELP_FONT;
    uint16_t at[64];
    uint8_t len[64];
    char line[64];
    uint32_t n = help_wrap(f, text, at, len, 64), rows = HELP_ROWS, i;
    int32_t y = HELP_T0;
    const char *hint;
    cv_begin(HELP_W, (uint32_t)h, T_BG);
    cv_oy = -top;                                       /* (as ui_motion.c: the card drawn whole, this strip of it) */
    cv_rrect(0, 0, HELP_W, HELP_H, 8, T_THEME, T_BG);
    cv_rrect(1, 1, HELP_W - 2, HELP_H - 2, 7, T_SURF, T_THEME);
    cv_free_text(12, 10, &AF_S, name ? name : "", T_THEME, T_SURF, 140);
    if (val[0]) cv_text_r(HELP_W - 12, 12, &AF_X, val, T_TEXT, T_SURF);
    for (i = help.top; i < n && i < 64u && i < help.top + rows; i++, y += (int32_t)HELP_LH) {
        memcpy(line, text + at[i], len[i]);
        line[len[i]] = 0;
        cv_text_on(12, y, f, line, T_TEXT, T_SURF);
    }
    if (n > rows) {                                     /* (a scroll bar: the lines shown of all of them) */
        int32_t th = HELP_T1 - HELP_T0 - 4, bh = th * (int32_t)rows / (int32_t)n;
        cv_rect(HELP_W - 7, HELP_T0, 2, th, T_LINE);
        cv_rect(HELP_W - 7, HELP_T0 + th * (int32_t)help.top / (int32_t)n, 2, bh > 6 ? bh : 6, T_THEME);
    }
    if (n > rows && help.top + rows < n) hint = "Clockwise: more.  Back: up.";
    else if (help.top) hint = "Back: up.";
    else hint = "ARP held: turn a knob for its help";
    cv_rect(12, HELP_H - 24, HELP_W - 24, 1, T_LINE);
    cv_free_text(12, HELP_H - 19, &AF_X, hint, T_DIM, T_SURF, HELP_W - 24);
    cv_oy = 0;
    cv_blit(HELP_X, (uint32_t)(HELP_Y + top));
}
static void help_draw(void)
{
    const pid_entry_t *e = help.pid != PID_NONE ? pid_find(help.pid) : 0;
    char val[24];
    if (!ui.force && !help.card)
        return;
    help.card = 0;
    help_value(e, val, sizeof val);
    mo_help(e ? e->name : help.name, val, help_text());
}
#else                                                   /* the accessible build: ARP held + a knob turns it as ever */
static int help_knob(uint32_t k, int32_t s) { (void)k; (void)s; return 0; }
static void help_draw(void) {}
#endif
