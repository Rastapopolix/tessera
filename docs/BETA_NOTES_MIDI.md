# What's new in the Tessera MIDI test build

Shown on the installer under the Beta choice when the beta is a Tessera MIDI build (beta/X.Y-tmN: web/publish_beta.py
--notes, from the beta workflow). Only the "## " headings and the "- " lines are shown, as plain text.

Found a problem? Open an issue: <https://github.com/Rastapopolix/tessera/issues> (say "Tessera MIDI", the version,
the steps, what you expected and what happened).

## Tessera MIDI: the FM-1 as a sequencer for your other gear
- No sound of its own: everything goes out over MIDI (USB, or USB host).
- 8 tracks instead of 4, four at a time: ALGORITHM picks the track (past T4: tracks 5 to 8), PRESETS on HOME picks the bank (right 5-8, left 1-4). The header shows the bank.
- 32 mods instead of 16, and no voice limit: any track can send full chords.
- The 8-track features: the ATLAS genre banks, GEN LANE and RANGE, CHORD USER qualities, chord chops, FOLLOW KICK, ENTRIES across 8 tracks, DROP.
- SLOPE (a rise and fall LFO) and Program Change in.
- The buttons: FX opens ECHO, FEEL, VELOCITY, PITCH and TIMING (the MIDI FX), MIDI OUT (each track's channel and transpose), MIDI IN, then LOOPBACK. EDIT opens VOICE (POLY or MONO, PRIO, ALLOC, MUTE). SAVE opens PROJECT; hold SAVE to quick-save. The sound and effect pages are gone.
- Where a sound's name was, a track shows its MIDI channel (CH 3, or OFF); HOME shows what plays each track (STEP, TURING ..).
- NOTES OUT is ALL: the sequencer's notes go out, not only the keys.

## New in tm3
- MIDI FX, on FX: the ECHO page repeats each note (up to 8, TIME 1/32 to 1/4), each FADE % softer and PITCH semitones apart.
- The FEEL page: STRUM spreads a chord's notes (up to 100 ms, DIR up, down or random); VEL sends every note at one velocity (0: as played); HUMAN plays notes a little late and softer or harder, at random.
- ENV: each track has an envelope again (ATK DEC SUS REL), started by every note. ENV CC sends it as a CC (CC number, DEPTH, BASE; DEPTH 0 sends nothing).
- LFO CC (in place of LFO DEST): the track's LFO as a CC, swinging around BASE. ENV and LFO now also work as mod sources.
- MIXER: LEVEL goes out as CC 7 and PAN as CC 10 when you move them.
- MODS lists only destinations that do something over MIDI (no filter, shape, pitch ..).

## ENTRIES: arrange by hand
- The ENTRIES page shows a grid: each track has a cell for the FORM's sections A, B and C. AUTO (the letter): ENTRIES decides. IN (filled): the track always plays there. OUT (an empty box): never. FADE (half filled): it plays, fading in and out.
- Hold OCT- on ENTRIES to set the selected track: KNOB 1 its ROLE, KNOB 2, 3 and 4 its A, B and C cells. Its row is outlined. Select another track to set its row.
- The grid works with ENTRIES at 0 too. Leave every cell on AUTO and nothing changes.

## Chords, a step further
- CHORDS (a CHORD track with PROG USER, on SEQ after GEN): your progression a chord at a time. KNOB 1 the chord, 2 its root, 3 its type (AUTO or any CHRD type), 4 how many chords. Turn 2 or 3 on + to add one; hold OCT+ to copy or delete one.
- Move by STEPS (the GEN sheet): every strike of a BEAT, OFFBEAT, DOUBLE, BUBBLE or STEP chord gets its own transpose. The STEPS page: KNOB 1 the step, 2 its transpose (-12 to 12), 3 how many steps (up to 16), 4 semitones or scale degrees. Older firmware opens such a project and plays +1 ST on the strikes MOVE WHEN picks.

## New in tm4
- No note hangs on STOP: every note ends, then All Notes Off. MIDI PANIC: hold STOP, or GLO + PLAY while stopped.
- FX has three more pages. VELOCITY: LOW, HIGH and CURVE squeeze every note's velocity into a range. PITCH: LOW and HIGH fold notes into a range, DOUBLE adds a note that many semitones away (VEL its % velocity). TIMING: NUDGE moves a track -20 to +20 ms, CLOCK sends clock notes on the track's channel (C2 a clock, C#2 run, D2 reset) for MIDI-to-CV modules.
- SMOOTH (on ENV CC and LFO CC) glides the CCs instead of stepping.
- Microtonal scales over MIDI: a MONO track bends each note to its pitch (BEND on the VOICE page: set it to your synth's bend range). POLY tracks play the nearest semitone.
- HOME KNOBS: HOME's four knobs send a CC each, or play the track's own controls. MENU > MASTER KNOB plays ENERGY or a MACRO.
- MENU > NOTES THRU: notes from MIDI IN go out on their track's channel (on by default).
- USB audio is back: a computer or iPad can play through the FM-1 while it sends MIDI.
- AUDIO CLICK stays, for recording along with the FM-1 itself. GLD and GLMOD are gone from VOICE.
- Steadier timing: clock first, then note offs, ons and CCs; CCs thinned when the cable is busy; a repeated note waits 1.5 ms after its off; a smoother clock in; Song Position before START; ECHO's synced TIME follows the tempo (or set it in ms).
- FX > LOOPBACK measures the timing: cable MIDI out back into MIDI in and leave the page open.

## Good to know
- Back up with the web editor first. Tessera MIDI keeps bigger projects in the flash the user presets and FM6 voice banks used: once a big project is saved there, those presets are gone when you go back to the standard build.
- A project of more than about 38 KB opens only in Tessera MIDI. A very full one may say PROJECT TOO BIG.
- Back to the synths: choose the standard build in the installer.

## Please try
- Tracks 5 to 8: select them, record into them, and check their notes go out on their channels.
- Save and load an 8-track project, and a 3.7.6 project.
- Drive your gear for a while: notes, clock, CCs from the mods.
- MIDI FX: echoes and strums on a synth, and that every note still ends when you stop.
- ENV CC and LFO CC on a filter cutoff (CC 74 is common).
- Stop with chords, ECHO, STRUM and DOUBLE playing: nothing should hang.
- Microtonal on a MONO track into a synth with the same bend range.
- The click while recording, and USB audio from a computer or iPad together with MIDI.
- NUDGE against your other gear, and FX > LOOPBACK: send us its figures.
