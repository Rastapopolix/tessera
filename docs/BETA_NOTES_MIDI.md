# What's new in the Tessera MIDI test build

Shown on the installer under the Beta choice when the beta is a Tessera MIDI build (beta/X.Y-tmN: web/publish_beta.py
--notes, from the beta workflow). Only the "## " headings and the "- " lines are shown, as plain text.

Found a problem? Open an issue: <https://github.com/Rastapopolix/tessera/issues> (say "Tessera MIDI", the version,
the steps, what you expected and what happened).

## Tessera MIDI: the FM-1 as a sequencer for your other gear
- New to it? The manual: https://rastapopolix.github.io/tessera/midi/ (first steps, every page, crow, Just Friends and W/).
- No sound of its own: everything goes out over MIDI (USB, or USB host).
- For modulars: monome crow on the USB host (CV and gates out, CV in), and Just Friends and W/ played over crow's ii bus.
- 8 tracks instead of 4, four at a time: ALGORITHM picks the track (past T4: tracks 5 to 8), PRESETS on HOME picks the bank (right 5-8, left 1-4). The header shows the bank.
- 32 mods instead of 16, and no voice limit: any track can send full chords.
- The 8-track features: the ATLAS genre banks, GEN LANE and RANGE, CHORD USER qualities, chord chops, FOLLOW KICK, ENTRIES across 8 tracks, DROP.
- SLOPE (a rise and fall LFO) and Program Change in.
- The buttons: FX opens ECHO, FEEL, VELOCITY, PITCH, NUDGE (the MIDI FX), CHANNELS, ROUTE, PROGRAM and MODULAR. MENU > MIDI SETUP opens DEVICES, MIDI OUT, MIDI IN, CLOCK, AUDIO CLK, THRU, KEY TRNS, MONITOR, LOOPBACK, CROW, CROW IN, CROW II and TUNER. EDIT opens VOICE (POLY or MONO, PRIO, ALLOC, MUTE). SAVE opens PROJECT; hold SAVE to quick-save. The sound and effect pages are gone.
- HOME shows the selected track's MIDI channel (CH 3, or OFF) where a sound's name was, and what plays each track (STEP, TURING ..). Other pages show the page number at the right of the header.
- NOTES OUT (MIDI SETUP > CLOCK) is ALL: the sequencer's notes go out, not only the keys.

## New in tm3
- MIDI FX, on FX: the ECHO page repeats each note (up to 8, TIME 1/32 to 1/4), each FADE % softer and PITCH semitones apart.
- The FEEL page: STRUM spreads a chord's notes (up to 100 ms, DIR up, down or random); VEL sends every note at one velocity (0: as played); HUMAN plays notes a little late and softer or harder, at random.
- ENV: each track has an envelope again (ATK DEC SUS REL), started by every note. ENV CC sends it as a CC (CC number, DEPTH, BASE; DEPTH 0 sends nothing).
- LFO CC (in place of LFO DEST): the track's LFO as a CC, swinging around BASE. ENV and LFO now also work as mod sources.
- MIXER: LEVEL goes out as CC 7 and PAN as CC 10 when you move them.
- MODS lists only destinations that do something over MIDI (no filter, shape, pitch ..).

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
- MIDI SETUP > LOOPBACK measures the timing: cable MIDI out back into MIDI in and leave the page open.

## New in tm5
- Fixed: NOTES OUT could come up KEYS (only the keys went out) on a unit set to ALL in the standard build. It now starts at ALL and keeps what you choose in MENU > NOTES OUT.
- Fixed: settings were not saved once a note had played.
- Drum lanes: each of a drum track's 8 lanes can have its own NOTE, channel and NUDGE, CHANCE and COND, and its own LEN, DIV, EUCL (with ROT) and RATCH. SEQ > LANE and LANE+ (hold OCT- for COND and NUDGE); a black key picks the lane. All at 0: the grid plays as before.
- Chords: up to 6 notes, and 9TH, 11TH, 13TH, MIN9, DIM, AUG, M7B5 and 6/9. VOIC adds DROP2 and DROP3; SCL > CHORD adds SPREAD (+1 to +3 octaves) and BASS (the root 1 or 2 octaves below).
- FX > CHANNELS: SPREAD sends a POLY track's notes over 2 to 8 channels (by chord or one after another), for polysynths with a voice per channel; BASS gives the bass note its own channel.
- Per step on the CHORD generator's STEPS page: a chord type and an inversion (hold OCT-, KNOB 2 and 3; with MOVE BY STEPS).
- CHRD USER: the keys play your CHORD USER chords, one a key.
- STRUM CURVE (FX > TIMING): the strum speeds up (below 0) or slows down (above 0).
- PRESETS picks tracks 1-4 or 5-8 on MIDI OUT and MIDI IN too. Tracks 5-8 show their channel in the header.
- USB AUDIO is just ON or OFF (the computer playing through the FM-1).

## New in tm6
- The arp: turn RATE past 1/32 for FAST, 10 to 60 notes a second whatever the tempo (GATE at the top ties the notes, so a LEGATO synth slides). New modes SHUF, CONV, DIVG, THUMB and PINKY; OCT up to 8.
- ARP+ page: OCT MODE (UP, BOUNCE, EACH), RESTART (on a new chord or on the bar), FROM (the arp plays another track's notes, such as a CHORD track's chord), LEN (the arp's own steps).
- ARP SEQ page: up to 16 arp steps, each a note offset or a rest, a ratchet and an accent (hold OCT- for LEN and the step's GATE). All off: the arp plays as before.
- ENTRIES, arrange by hand: the page shows a grid, a cell for each track in the FORM's sections A, B and C. AUTO: ENTRIES decides; IN: the track always plays there; OUT: never; FADE: it plays, fading in and out.
- Hold OCT- on ENTRIES to set the selected track: KNOB 1 its ROLE, KNOB 2, 3 and 4 its A, B and C cells. Every cell on AUTO: nothing changes.
- A step's chord TYPE and INV now play whatever MOVE BY is set to; channel SPREAD by CHORD spreads a step's chord too.
- The long-form pages go smallest to biggest: ENTRIES, CHAIN, PIECE, then LANDSCAPE. LANDSCAPE's bridges always reach the land.
- Fixed: a project with ENTRIES ROLE TURNS on tracks 1 to 4 saved but would not load (TURNS is for tracks 5 to 8; 1 to 4 now stop at ANCHOR).
- Left out, to make room for what comes next: GENERATE; sounds sent as SysEx (DX7 voices and banks, Tessera presets) are ignored; the web editor's preset, sample and audio statistics views don't answer (projects, steps and the rest work).

## New in tm7
- USB host: up to four MIDI devices at once on a powered hub (DEV 1 to 4). MENU > ABOUT shows each one's name and ID. A device can be plugged in or out while the others play.
- FX > ROUTE (each track): PORT sends the track to ALL devices or one (DEV 1 to 4). SPLIT sends a note range on its own channel; hold OCT- for a velocity layer (notes that hard or harder on their own channel).
- FX > PROGRAM: a Program Change with BANK and SUB, sent when a project loads and when you set it. Hold OCT- for a program for each FORM section A, B and C.
- MENU > CLOCK TO: the clock, START and STOP to all devices or one.
- GLO > THRU replaces NOTES THRU: OFF, TRACK (as before: through the track that hears it) or RAW (as it came, to the other devices). FROM picks where it comes from, PASS what passes (notes, CCs, bend, all), CH a new channel.
- The CC map: on MODS, pick a CC mod and hold OCT-: TYPE (CC, 14-bit CC, NRPN, BEND, PRESSURE), its number and channel. Mods onto CCs and HOME's CC knobs now follow the track's NUDGE.
- Learn: on MODS, a CC mod picked, hold OCT- and move a knob on your gear: the mod takes its CC and channel.
- GLO > MONITOR: the last six MIDI events in and out.

## New in tm8
- monome crow over USB host: plug crow (powered from your case) into the FM-1's powered hub and turn USB HOST on. MENU > ABOUT shows "DEV n CROW". Nothing is sent to crow until you set an output, so its own script keeps playing until then.
- FX > CROW: crow's four outputs, each OFF, PITCH (1 V per octave from a reference note), GATE, TRIG, ENV, LFO, MOD, CLOCK or RESET, from a track, with SLEW. Hold OCT- for RANGE (5V BI, 0-10V, 0-5V), TRANSPOSE and the reference note. STOP and MIDI PANIC set the gates low. PITCH, GATE and TRIG follow the track's NUDGE.
- FX > CROW IN: crow's two inputs as CV (the mod sources CROW 1 and CROW 2), GATE (steps a track through its CLOCK mod) or CLOCK (a clock in).
- The drum lanes' second page is now LANE+ (its tab read LANY).

## New in tm9
- Fixed: with the USB host on, a device that is quiet while idle (a Digitone) was found but then not played, and the hub was lost (ABOUT: HUB FAIL); a device that keeps sending (an EP-40, crow) worked. A quiet device now gives the hub back to the others when they need it.
- A long device name keeps the model: ABOUT shows DEV 1 DIGITONE (not ELEKTRON DIG).

## New in tm10
- Drum lanes on ATLAS: any track running ATLAS has SEQ > LANE now, not only the drum track. Give the kick, snare, hats and the fourth part each its own channel and note (a drum machine with a channel per pad, on tracks 5 to 8 too).
- Extra pads X1 to X4: on SEQ > LANE, white keys 1 to 4 pick them. IN is a note in the steps beside the 8 lanes (a crash, another pad recorded from MIDI IN); it goes out as NOTE on CH. For gear with more than 8 pads (12 on an Analog Rytm, 10 on an EP-40).
- DRUM HIT: KNOB 2 now picks the 8 lanes in the grid's order (KICK, SNARE, CLAP, HATCL, HATOP, TOM, RIM, BELL), not a synth kit's 16 sounds.
- NEW > ROLES shows only the roles (DRUMS, BASS, CHORDS, LEAD, PAD), no sound names.

## New in tm11
- Device ports: each USB device keeps its DEV 1 to 4 by its ID, over power-off and whichever hub port it is in. FX > DEVICES swaps two or forgets one; PORT, THRU FROM and CLOCK TO show the device's name, and MIDI OUT shows each track's device (its OCT+ sheet sets each track's PORT).
- Every FX page shows its place (1/15 to 15/15) in the header, and the footer tabs read MOUT, MIN and CRIN.
- NEW > ROLES reaches tracks 5 to 8: PRESETS picks the bank, as on HOME.

## New in tm12
- Fewer pages on FX: ECHO, FEEL, VELOCITY, PITCH, TIMING, CHANNELS, ROUTE and PROGRAM. The setup pages (DEVICES, MIDI OUT, MIDI IN, THRU, MONITOR, LOOPBACK, CROW, CROW IN) moved to MENU > MIDI SETUP: OCT+ opens it, SELECT turns through them, and it reopens on the page you used last.
- The headers agree: every page with others shows its place (ENTRIES too), and FX, MIDI SETUP and GLO pages no longer show the channel where the place goes.

## New in tm13
- GLO > SCENES: a crossfader. KNOB 1 picks scene A, KNOB 2 scene B (1 to 8), KNOB 3 is XFADE. A scene holds every track's HOME knob values, MIXER LEVEL and PAN, and ENV CC's and LFO CC's BASE and DEPTH; XFADE moves them from A to B and sends each as it changes.
- To store a scene, rest XFADE at an end and turn the knobs: all the way left stores into A, right into B. On SCENES the white keys jump to a scene. A loaded project sends nothing until XFADE moves.
- XFADE is also a mod source (after CROW 1 and CROW 2), and HOME KNOBS can put it on a HOME knob.
- FX > MODULAR (the last FX page): ACC CC and SLIDE CC send a step's accent and slide as a CC (127 or 0, just before the note); FINE tunes the track -50 to +50 cents with pitch bend; GATE: PLAYED, TRIG (10 ms, for envelopes and drum modules) or HELD (on until the track's next note).
- HOME: each track's latest note shows as a bar at its pitch where the flat waveform was, lit while it sounds.

## New in tm14
- MIDI SETUP > CLOCK: NOTES OUT, CLOCK OUT, CLOCK TO and MIDI CC IN, moved from MENU (they keep what you set). NOTE PREVIEW is gone from MENU: it played no MIDI.
- FX's TIMING page is NUDGE now (ARP's TIMING keeps its name).
- MATRIX opens on the selected track: on tracks 5 to 8 it shows the 5-8 grid.
- Every page shows its place (2/9) in the header again, FX's and GLO's too.
- Clearer names: MIDI OUT's knobs T1 to T8; MODULAR's ACC, SLIDE and GATE PLAY; GROOVE ACCNT; ARP+ OCT MODE UP/DN; LANE COND 1ST and !1ST; a lane's LEN TRK; THRU CH SAME; LOOPBACK says PATCH OUT TO IN.
- Help and the screen reader now cover HOME KNOBS, DEVICES, CLOCK, CHAIN's NOW and ENERGY's REST. LANDSCAPE's knobs are the MACROs, so MIDI LEARN works there too.

## New in tm15: long-form shaping
- GLO > CHAIN, OCT+ held: Dub form. KNOB 2 picks VERSION, SHOWCASE, ROCKERS, ROOTS or STEPPERS; OCT+ sets the CHAIN and ENTRIES for it, and tracks drop in and out by role.
- GLO > PIECE, OCT+ held: Roll the form picks CHAIN, ENTRIES, PIECE and ENERGY settings from a seed and leaves the tracks alone. Undo roll puts back what was there before.
- PIECE END NEXT: at the end the piece fades out, then loads and plays the next saved project (A to D, round). A set of projects can play for hours.
- GLO > SCENES, KNOB 4 FOLLOW: XFADE moves by itself. ARC follows the ENERGY tide; FORM follows the CHAIN's section (A, B, C); 1 to 8 BAR glide there over that many bars.
- GLO > ENTRIES, OCT+ held, FADE CC: a fade can go out as CC 7 (the track's LEVEL) or CC 11 (expression), so held pads and drones fade too.
- New mod sources SECTION, PHRASE and PIECE (last in MODS' list): where the piece is, to open a filter over each phrase or move a CC per section.
- FLOURISH WHAT ECHO now repeats the flourish through the track's MIDI ECHO (or 3 dotted-1/8 repeats when ECHO is off).
- A project using SCENES FOLLOW, FADE CC or the new mod sources opens on tm14, but without those; END NEXT plays as LOOP there.

## New in tm16: ALL, all 8 tracks on one screen, and track names
- HOME on HOME now goes 1-4, 5-8, ALL and round. ALL shows every track a row each: its number, the device it plays, what plays it (TRNG, ECLD ..), its channel, its pattern and a light while it sends a note. A muted track is dim.
- PRESETS moves the selection up and down; the knobs are the selected track's, as on HOME; OCT- goes back to its bank of four. HOME returns to the screen you used last.
- Track names: OK (OCT+) on ALL names the selected track (8 characters, the NAME screen; works while playing). The name shows on ALL and on HOME in place of the channel, and is saved with the project. A project with names opens on older betas and on Tessera Synth without the names.

## New in tm16: a clock on the headphone jack (a test)
- MENU > MIDI SETUP > AUDIO CLK (after CLOCK): clock pulses on the headphone jack while playing, for a Volca's or a Pocket Operator's SYNC IN or a modular's clock input.
- KNOB 1 RATE: OFF, 1/4 (a pulse a beat), PO (two a beat: Volca and Pocket Operator sync), 1/16 or 24 (24 a beat). The pulses are on the left channel.
- KNOB 2 RIGHT: RESET (a pulse on PLAY, for a reset input), CLOCK (the same pulses as the left) or OFF.
- KNOB 3 WIDTH: each pulse 1 to 20 ms. KNOB 4 INV: the pulses negative, for an input that reacts to the other edge.
- Turn the FM-1's volume all the way up. Its output is made for headphones, so some modular inputs may not see the pulses: tell us which work and which don't.
- Kept on the FM-1 since tm19 (before: OFF at each start).

## Also new in tm16
- Device names keep the model: an Analog Rytm shows as RYTM (not ANALOG R), an Analog Four MKII as FOUR.
- SEQ > LANE on an ATLAS track: picking a lane says which ATLAS part plays it ("TOM: ATLAS P4", "RIM: ATLAS SNARE" on banks whose snare is a rim, "CLAP: NOT ATLAS'S"), so you know which lane's NOTE and CH to set.

## New in tm17: drum parts per section (dub mutes)
- ENTRIES can now leave parts of a drum track out in a FORM section: drop the kick and snare in B and only the hat plays on, or keep a lone rim in C.
- Hold OCT- on ENTRIES with an ATLAS or drum track selected. White keys 9, 10 and 11 pick section A, B or C. White keys 1 to 4 take KICK, SNARE, HAT and PART 4 out or back in (a drum track: white keys 1 to 8, its lanes). The screen says which, e.g. "B: KICK OUT".
- The cells under KNOB 2 to 4 show the parts out there (-KS: kick and snare out); on the grid a cell with parts out has its top right corner cut.
- The parts change on the section's line, as STYLE CUT does. SOLO hears every part. Every part on: nothing changes.
- Saved with the project. Older betas and Tessera Synth open such a project with every part playing.
- THROW (ENTRIES, hold OCT+, the sheet): ON, and a track ENTRIES cuts out on a section's line (STYLE CUT, a grid OUT, or a drum part going out) has its last step before the line thrown into the MIDI ECHO, so its ghost rings on after the cut (the track's ECHO off: 3 repeats a dotted 1/8 apart). Saved with the project; older betas open it with THROW off.

## New in tm17: bar moves (GLO > MOVES)
- A new page after ENTRIES: take a track out for single bars inside a section, such as a 2-bar fake-out, the bass out the bar before everything comes back, or the skank off for 4.
- It shows the selected track's bank of four, a row each, the phrase's bars across (CHAIN's PHRASE sets 4, 8 or 16). KNOB 1 picks section A, B or C. White key n takes bar n of the selected track out or back in, and its key lights while it's out.
- Or let it draw them: KNOB 2 MOVES (how much gets cut), KNOB 3 STYLE (DUB, TECHNO, HOUSE, HIP-HOP, DNB), turn KNOB 4 right to DRAW every section's moves from each track's ROLE, left to undo. The same SEEDs always draw the same moves; edit them with the keys after. DUB: the bass out the bar before the return, drum fake-outs, the skank out for runs with the leads only in its gaps.
- A drum or ATLAS track: hold OCT- on MOVES and white keys 1 to 4 take KICK, SNARE, HAT and PART 4 out of the section shown (a drum track: 1 to 8, its lanes).
- The bars count from each phrase's start, so they follow the CHAIN wherever it goes; the same section always plays the same. A cut on the bar line; with THROW on, the last hit before it echoes. SOLO hears every bar.
- Saved with the project. Older betas and Tessera Synth open it with every bar playing.

## New in tm18: two more MASTER KNOB choices
- MENU > MASTER KNOB > USB VOL: the master knob sets USB VOLUME, the level of your computer's or iPad's audio through the FM-1 (iPadOS and macOS give you no volume control for it). It never jumps to full: after power-on, or after USB VOLUME changes in MENU, it takes over only once turned past the level; until then it shows the level and which way to turn. Saved once the knob rests. HOME shows the small M while it is away from 50 %; hold OCT- on HOME and turn MASTER to put it back to 50 %.
- MENU > MASTER KNOB > XFADE: the master knob plays SCENES' crossfade, A to B, with the same pick-up. OCT- held and MASTER turned goes back to A.
- An older beta reads either choice as OFF.

## New in tm18: Just Friends and W/ over crow's ii bus
- MIDI SETUP > CROW II (after CROW IN): KNOB 1 TO sends the selected track's notes to Just Friends or W/ on crow's ii bus. JF: Just Friends as a six-voice polysynth (chords included, the oldest note stolen); JF 1 to JF 6: one voice, so each track can have its own. W/: W/'s synth mode, four voices; W/ 1 to W/ 4: one voice.
- KNOB 2 NOTES, every track's: HELD (a note sounds until its note-off; Just Friends' MODE switch on SUSTAIN) or PLUCK (no note-offs; JF on TRANSIENT, W/ in its attack-release mode). Velocity sets the level; C3 is 0 V, with the track's TRANSPOSE. STOP and MIDI PANIC let every voice go.
- Mods onto Just Friends and W/: on MODS, under PROJECT, JF RUN (RUN mode goes on while a mod goes there) and W/CURVE, W/RAMP, W/FM, W/FMENV, W/LPG and W/SYMM, -5 to 5 V. ENERGY, SECTION or an LFO can now move the module's sound as well as its notes.
- More TO choices: JF UNI (each note on all six JF voices at once: one fat voice), W/ UNI (the same on W/'s four), and JF KIT (JF as six drums, synth mode off: a drum track's or ATLAS's lanes 1 to 6, or C3 to F3 on another track, ping IDENTITY to 6N at the velocity; JF's own knobs set the pitch and sound). While a track is on JF KIT, tracks on JF send nothing.
- A project with one of these mods loses all its mods on an older beta, Tessera Synth or Cosmati. Older betas send nothing over CROW II.
- Please tell us: does JF KIT's velocity come through as you'd expect from ATLAS's accents, and does switching JF KIT off bring JF's synth tracks back cleanly?

## New in tm18: crow follows the form
- CROW's CLOCK has 1/2, BAR and the triplets 1/4T, 1/8T and 1/16T, and every division now counts from the bar lines, so a modular stays in phase with the bar after a jump.
- A RESET output fires at PLAY and, as its FROM says, at each new FORM section (SECT), each phrase line (PHRASE), when ENTRIES takes a track out or brings one in (ENTRY), or when a track's STEP pattern starts again (LOOP T1 to T8): a reset for a sequencer, a script trigger for Teletype.
- An ENV output is now drawn by crow itself (crow 3 or later): smooth, a short line a note instead of a stream. It follows the track's NUDGE.
- PITCH's SLEW glides only from a held note to the next; a note after a rest jumps.
- CROW IN's NOTE T1 to T8: a pitch CV played as notes on that track, through its QUANT and chord; with the other input on GATE, each gate plays the CV's note and holds it (a Marbles X and its t, a Teletype CV and trigger).
- Older betas play the new divisions as 1/4, fire such a RESET only at PLAY and read NOTE T1 to T8 as OFF.

## Also new in tm18
- ATLAS's genre banks take 30 KB less of the flash (packed, unpacked at start): room for what you ask for next. They should play exactly as before.

## New in tm18: crow routing in one turn
- MIDI SETUP > CROW, hold OCT- and turn KNOB 1 (SET): 2 VOICE sets out 1 PITCH and out 2 GATE from the selected track, out 3 PITCH and out 4 GATE from the next; 2V ENV the same with ENV for GATE; 4 GATE four gates from the selected track and the next three; CLK RST out 1 CLOCK 1/16, out 2 RESET, out 3 CLOCK 1/4, out 4 CLOCK 1/8.
- Only MODE and FROM change (SLEW, RANGE and TRANSPOSE stay). Turn back to -- and the outputs are as they were; let OCT- go to keep the choice. RANGE, TRANSPOSE and REF stay on KNOBs 2 to 4.

## New in tm18: TUNER and AUTO tune for crow
- MIDI SETUP > TUNER (after CROW II): patch an oscillator's output into crow's input 1. The page shows its note, the cents off on a needle (a block in the middle within 3 cents) and its Hz, at MENU's A4 and the project's TUNE. Input 1 is the tuner's only while TUNER is open; leave it and input 1 does what CROW IN says again.
- AUTO: KNOB 1 (OUT) picks a PITCH output, patched to that oscillator's 1 V/oct. Turn KNOB 2 right: crow plays 0, 1 and 2 V, listens, and sets the output's TRIM and STRETCH so its notes land in tune (in the oscillator's own octave), then checks the REF note and two octaves up. About 8 seconds; the page shows BEFORE and AFTER, the worst cents off. KNOB 2 left stops it; stopped, it clears the output's tuning.
- No steady signal: NO SIGNAL ON IN 1, UNSTEADY or CHECK THE PATCH, and the old tuning stays. TRIM and STRETCH (KNOBs 3 and 4) can also be turned by hand; both are saved with the project. An older beta plays the outputs untuned.
- Please tell us: does TUNER read the same as a hardware tuner, low notes (around 55 Hz) and high (around 880 Hz)? How close is AFTER, and does it stay in tune over a few octaves? This is the first time it meets a real crow.

## New in tm19: a rare planet in CONSTELLATION
- On CONSTELLATION, hold OCT+ on GEN for the sheet: PLANET ON (under Size). One sky in four then has a planet, a ringed disc in the lower half of the sky, coming round at the same bars every time (every 4 to 16 bars at 1/16). The sheet says NONE when this sky has none: ROLL for another.
- Catch it as you catch a star (within SIZE of the crosshair) and it plays its chord in the scale over four steps, up, down or up and back (each planet its own), louder each, the last note long; the sky's stars wait meanwhile. The figure goes into the loop, so LOCK can keep it. Miss it and nothing happens. AUTO SEEK steers for it; a wander meets it now and then.
- Off by default, so your projects play as before. Saved with the project; an older beta opens it with no planet.
- Please tell us: is it rare enough to be a find but often enough to be worth chasing?

## New in tm19: LANDSCAPE and QUAD
- LANDSCAPE's lantern now flickers with the music in the middle of a scene, brighter as notes stand out, easing back when they settle. Before, its glow sat at full from about a note a second.
- While stopped, the stars twinkle, the lantern flickers now and then and the reflections ripple slowly, so the night stays alive.
- QUAD with tracks 5 to 8: its picture shows the selected track's four (T1-T4 or T5-T8), not eight rows running over the footer.

## New in tm19: a quicker TUNER
- TUNER's needle follows a new note in about 0.2 s: crow smooths its own reading over about half a second, and TUNER now shows where that reading is heading.
- While TUNER is open, crow outputs on LFO, ENV or MOD send a quarter as often, so crow has time to listen.
- CROW BUSY under the needle: crow fell behind and its readings come late. Please tell us if you see it, and what your CROW outputs were set to; and whether TUNER still lags by seconds.

## New in tm19: device template names on HOME
- With a device template on the track (FX > PROGRAM, DEVICE), a HOME knob on one of its CCs shows the control's name (CUTOFF in place of CC74), on HOME and on EDIT > HOME KNOBS.

## New in tm19: AUDIO CLK is kept
- MENU > MIDI SETUP > AUDIO CLK's RATE, RIGHT, WIDTH and INV are kept on the FM-1 (for every project) and come back at power-on, like CLOCK's settings.
- RIGHT's RESET is a pulse on PLAY, not a gate: on a modular clock like Pamela's, set its input to RESET, not RUN.

## New in tm19: its own web editor
- The installer's Tessera MIDI choice links Tessera MIDI's own editor. Use it with Tessera MIDI: Projects tab, Device templates, to send your templates to the FM-1.
- With Tessera MIDI connected, the editor's Sound tab reads Track, and the synth's demo sounds are hidden.

## New in tm20
- HOME's knobs show a device template's 14-bit controls by name too (the Digitone's FLTRFR on CC 23), not only its plain CCs. The knob sends the first CC, which moves the control coarsely.
- Pictures on three pages: SEQ > TEMPO shows two beats with the swing, the groove and the QNT grid, and the beat in ms; EDIT > VOICE shows notes going in and what goes out for the row picked (POLY, MONO, LEGATO, UNISON, PRIORITY, ALLOCATION, MUTE); FX > CHANNELS shows a chord's notes going to their channels (SPREAD, COUNT, BASS).
- CROW II: setting a track's TO from OFF onto Just Friends or W/ shows ALSO MIDI CH 5 (its channel), since the track's notes still go out over MIDI too. Set the track's MIDI channel to OFF if nothing should play there.
- GLO > PROGRAM shows the track's DEVICE template by its whole name under the knobs (DIGITONE, ANLGRYTM): the DVC knob only has room for five letters.
- Fixed: CHAIN's T8 chip ran off the screen with 8 tracks following; MOVES' message is now DRAWN: and the style (it was cut, MOVES DRAWN: TE).
- The scale picker: under a one-line name (JUST MAJOR, CHROMATIC) the note count no longer has a blank line above it.

## New in tm21
- Naming (a track, a project): with the cursor at the end, KNOB 2 starts the new character from the one before it, not from SPACE. Its first detent gives the same letter again (for LL, SS), the next ones move on from there. The first character still starts from SPACE.
- MODS: on a CC mod, holding OCT- and turning KNOB 3 now shows the number in the list as it turns (T1 CC 3, or the device template's name), and the header follows each turn. Before, the list said only CC and the header lagged a step, so the number showed only once the list closed.
- CROW IN, NOTE with the other input on GATE: a short trigger (Marbles' t) now plays a note of at least 50 ms. Before, a trigger shorter than about 5 ms gave a note under a millisecond long, which many synths did not sound, so notes came through only now and then. A longer gate still plays as long as it is high.

## New in tm22
- CROW IN with other USB devices on the hub: gates into crow (NOTE on one input, GATE on the other) no longer go missing. With any second device plugged in, two gates in three could be lost; the FM-1 now keeps listening to crow while the other devices have nothing to send, and still reads their MIDI in at least every 8 ms. A gate whose end was lost on the way no longer swallows the next one either.
- SOURCE (TURING, EUCLID, MARKOV, MORPH, ANSWER: hold OCT- on GEN) reaches T5 to T8. Before, it stopped at T4, and T5 showed as KEYS.
- Euclidean lanes on ATLAS: on an ATLAS track, a lane with EUCL set (SEQ > LANE+) plays its Euclidean hits on top of the groove, with its own NOTE, channel, LEN, DIV, ROT, RATCH, CHANCE and COND; HUMAN varies its velocity, CHAOS, DROP and ENERGY leave it steady. Pick a lane ATLAS doesn't play (CLAP, OPEN HAT, TOM, RIM or BELL, whichever its fourth part isn't) for a 5-in-16 rim or a 7-in-12 shaker against the groove. Lanes without EUCL do nothing on ATLAS, as before.
- Projects: nothing new is saved, so tm21 and older open tm22's projects as before. They play an ATLAS track's EUCL lanes as nothing (the groove alone), and SOURCE T5 to T8 as tm22 does, only under the wrong name.
- New to devices: tm22's changes pass the tests on a computer but have not yet met a real crow, hub or Big Screen app. Please tell us how they do (Please try, below).

## New in tm22: BIG SCREEN
- Tessera MIDI's screen big on a computer or tablet, in pfkellogg's FM-1 Big Screen app (<https://github.com/pfkellogg/fm1-mirror>), over the USB cable. Nothing to turn on: open the app with the FM-1 plugged in. The app's title shows the project's name (TESSERA MIDI before it has one).
- The notes come first: the screen goes out only between them, so a busy page may follow a moment late, never the other way round.

## New in tm22: MIDI CH on FX > CHANNELS
- FX > CHANNELS: KNOB 4 is the selected track's MIDI CH (AUTO, 1 to 16, OFF), the same setting as MIDI SETUP > MIDI OUT, so a track's channel can be set without leaving it. The picture's channel boxes start from it (AUTO as it works out).

## New in tm23: page headers
- The page number (3/6) always sits at the right of the header, before the battery and the track dots. The selected track's channel (CH 1) is gone from the pages' headers: it moved the page number about, and the track dots already say which track you are on. HOME still shows the channel, as do MIDI SETUP > MIDI OUT and FX > CHANNELS.
- SCALES (SCL's first page) has a header like the other pages: SCALES and the count of scales in the family, its page number 1/3, the battery and the track dots.

## New in tm23: RELOAD and PC SEQ
- SAVE > PROJECT, OCT+ on the project's own slot: **RELOAD** in place of LOAD puts the project back as you last saved it, after live changes (they are lost). Stopped: at once; playing: on the next bar line, and it plays on from the top. RELOAD again before the line calls it off.
- FX > **PC SEQ**: a Program Change sequence, 2 to 8 programs in turn, the next one every EVERY notes the track plays (a chord counts once), from PLAY. STEP picks a step, PROG its program (AUTO: PROGRAM plus the step's place). One synth that switches patches fast sounds like several instruments taking turns. OFF by default; older firmware opens the project without it.

## New in tm23: genre tools
- GLO > CHAIN, KNOB 2: **PHRASE 32** and **64**, as techno, house and DnB count them.
- GLO > CHAIN, OCT+ held: genre FORMs **TECHNO**, **HOUSE**, **DUB TECHNO**, **DNB**, **BREAKS**, **GARAGE**, **ELECTRO**, **HIP-HOP**, each writing the CHAIN and ENTRIES; **Its feel** sets the tempo, GROOVE, SWING, the ATLAS banks and MOVES to match.
- **BUILD** into a section: the last 1 to 16 bars before the CHAIN moves on, the ROLL track's hits roll faster, the mod source BUILD rises from 0 to 1, and CUT can drop the kicks or the bass on the last bar. Everything comes back on the one.
- FOLLOW RHYTHM **NOKICK** (the track's hits, never on a kick) and **AFTER** (only the step after each kick), and the mod source **KICK** for a sidechain pump on gear without a sidechain input.
- **Hat rolls** (GEN on an ATLAS track, OCT+ held: SOME, MORE, LOTS), GROOVE **SHUF16**, **2STEP** and **JUNGLE** with a **Groove amount**, a CHORD HIT **STAB** for dub techno, and the MIDI ECHO's **Echo CC** (each repeat moves a CC, so the echoes get darker) and Echo on **LOUD** (only accents echo).
- Projects: older firmware plays without these; older test builds may not open a project with a KICK or BUILD mod.

## New in tm23: KEY RUN, arp INTERVAL, STAGES
- MIDI SETUP > KEY TRNS, KNOB 3 **RUN HELD**: the tracks play only while you hold a key on IN, as a keyboard-run sequencer. They keep their place in time while silent, so they come back on the beat. The drums play on. Older firmware plays the project as FREE.
- ARP SEQ, OCT- held, KNOB 3 **INTERVAL**: OCT's repeats climb 1 to 11 semitones each in place of an octave (7: in fifths). Older firmware plays them in octaves.
- MOD > **STAGES**: one stepped voltage for the project, 3 to 8 stages of 0 to 127, each EVERY 1/16 to 4 bars; a stage set to SKIP is passed over. Pick the source STAGES in MODS and send it anywhere. Older test builds may not open a project with a STAGES mod.

## New in tm23: CELLS
- MODE **CELLS** (after Anemoia's TREE by HijolGit): a row of 16 cells, one a step, growing a new generation each time round by a cellular rule. A live cell plays, higher and louder the more live cells around it. KNOB 1 RULE (nine rules, 110 by default), 2 DENS (how full a new row is sown), 3 SPAN (1 to 3 octaves). The picture is a tree that grows a branch each generation.
- Projects: older builds play a CELLS track as TURING.

## New in tm23: VEL AT GEN
- FX > ROUTE, OCT- held: turn VEL AT past 127 to **GEN** and the generator's second part goes out on VEL CH instead of the velocity's loud notes, so one generator plays two sounds:
  - **TURING**: the notes a flipped bit has just changed (for the steps the new bit is in the note, LENGTH steps at most 8): the loop on one synth, its mutations on another.
  - **SERIES**: every second step, the same melody inside it at half speed.
  - **GROW**: its branches (below).
  - Other generators send nothing there yet.
- Projects: older Tessera MIDI builds read VEL AT GEN as OFF (the track's notes all on its channel).

## New in tm23: GROW
- MODE **GROW** (after jaseknighter's Flora for norns): a plant grown by L-system rules and played as it grows. F plays, G rests, + and - move the note, [ and ] branch off and come back. KNOB 1 PLANT (WEED, BUSH, FERN, TWIG, STAR, VINE, WILD, KOCH), 2 GEN (1 to 5 rewrites: each makes the phrase several times longer, the same shape inside itself), 3 ANGLE (scale degrees a turn). The picture draws the plant.
- With ROUTE's VEL AT on **GEN**, GROW's branch notes go out on VEL CH: the trunk on one sound, the branches on another.
- Projects: older builds play a GROW track as TURING.

## New in tm24: VEL AT GEN for more generators
- ROUTE's VEL AT **GEN** (OCT- held) now has a second part on more generators:
  - **MARKOV**: its leaps, a fourth or wider from the last note. With LOCK up (EVOLVE), the fresh notes instead, the loop on the track's channel; **MORPH** the same under LOCK.
  - **AWAKE**: the steps loop B lifts.
  - **POLY**: the notes rhythm 1 isn't in (the first rhythm on, when 1 is OFF).
  - **BOUNCE**: the hits ball 1 isn't in. **FALL**: the bass leaves, note by note.
  - **CELLS**: the newborn cells, alive now and dead the generation before (none on a row just sown).
  - **ANSWER**: its ECHOes, a dub send for the answers.
  - **EUCLID**: the hits off the beat, the ones on it on the track's channel.
  - **QUAD**: a cell that changed since its place last played (a column moving, EVOLVE), the row as it was on the track's channel.
  - **CONSTELLATION**: FILL ARP's notes and a planet's figure, the stars on the track's channel.
  - **CHORD**: the notes new to the chord, the ones it keeps from the chord before (and the first chord) on the track's channel: the common tones hold on one sound while the moving voices change on another.
  - ATLAS, a drum generator, sends nothing there. A note played on the keys always goes to the track's channel.

## New in tm24: BOOT LAST
- SAVE > PROJECT, KNOB 2 **BOOT** past D: **LAST**. Power-on loads the project you last saved or loaded (an empty slot: a new project, as OFF). A slot's own **Boot** on its sheet turns LAST off. Older builds boot that slot as a fixed BOOT. (Tessera MIDI only: the Synth build has no flash left for it.)

## New in tm24: Make room, Fill gaps, Keep out
- A generator's GEN sheet (OCT+ held) has three rows at the end, each OFF or a track:
  - **Make room**: this track thins out as that one gets busy, and fills back in as it goes quiet (a lead stepping back when the drums fill).
  - **Fill gaps**: it plays only where that track rests (hats around the bass, a counter-melody in the lead's gaps).
  - **Keep out** (not CHORD): its notes stay off a unison or a second with the notes that track holds (a pad and a lead that don't mud each other).
- Projects: older builds ignore them.

## New in tm24: HITS, a pump from any track
- MODS has a new source on every track, **HITS** (after the track's IN and LFOs). It is 1 on each of that track's notes, falling to 0 over an eighth note, KICK's shape from any track. Send T2's HITS to a pad's level (CC 7) with a negative AMOUNT and the pad ducks on the snare, or let a chord stab pump the bass.
- And **BUSY** after it: how many of the last bar's sixteenths the track played (all 16: full), eased from bar to bar. T1's BUSY onto a pad's filter CC with a negative AMOUNT darkens the pad as the drums get busier.
- Projects: older builds drop a mod from HITS or BUSY.

## New in tm24: GROW ages
- GROW's sheet (OCT+ held on GEN): **Age**. OFF by default; EVERY 1, 2, 4 or 8: after that many times through, the plant grows a generation (up to 5, then a seedling at GEN again), so it starts as a short motif and becomes its own longer, branching phrase over the minutes. GEN shows the growth (2>4). PLAY starts it from GEN again.
- Projects: tm23 does not open a project with a GROW track whose Age is on; earlier builds play that track as TURING.

## Editor: an EP-40 Riddim template
- The editor's device library (Projects > Device templates) has the **EP-40 Riddim**: its drum pads are group A's twelve, so on a drum track (FX > PROGRAM, DEVICE) the kick, snare, clap and hats land on the pads General MIDI's notes do (kick on ".", snare on "enter", clap on "1", closed hat on "4", tom on "7", open hat on "8", rim on "0"), the bell on "2", and X1 to X4 on "3", "5", "6" and "9". Groups B to D stay free for pitched sounds, such as a supertone given its own MIDI channel in the EP-40's sound edit, on a track of their own. Its controls: vibrato (CC 1), FX knobs X and Y (CC 12, 13), sustain (CC 64).
- For a drum track, use it rather than the EP-133 template, whose four pads are groups A to D and put the snare, clap and closed hat on groups B to D.

## New in tm25: crow's pulses
- Fixed: crow outputs set to CLOCK, RESET or TRIG gave no pulses at all. The FM-1 set each one low after giving crow its pulse, and on crow setting a voltage replaces the output's action, so every pulse after went to 0 V. Each now gets its pulse back after the 0 V, and again after STOP.

## New in tm26: a boat on LANDSCAPE, the piece on a MAP
- LANDSCAPE: while the CHAIN plays, a boatman in a kasa poles a small roofed boat across the water over each section, left to right, so you can see when the next section is coming. Its lantern lights for the section's last bar, then the scene travels to the next shore and the boat sets out again from the left. It counts every phrase of the letter in a row (A twice in a row is one crossing) and follows WANDER's moves.
- GLO > MAP, after PIECE: the whole piece worked out from the CHAIN, ENTRIES and PIECE settings as they are now, before you press PLAY. A column a phrase: the FORM's letters where sections begin, the planned energy, and a row per track that ENTRIES moves (a bar where it plays, dotted where it is out), with BED for the ANCHORs. Playing, what has played turns dim and the foot says what changes next, such as 3 BARS: B +6 -2 4. KNOB 1 moves a cursor: the foot gives that phrase's number, section, time and tracks out. Change a setting and the map redraws. It is the same piece PLAY then plays.

## New in tm27: the Map in the web editor, calmer rain
- The web editor has a **Map** tab for the same piece, read from the FM-1 (it needs tm27 or later: tm26's MAP page does not answer the editor): every track with its ENTRIES ROLE (AUTO's guess shown), a ruler of minutes, the sections (A solid, B hatched, C dotted) and the planned energy, the phrase playing and the next change in words ("Next change at phrase 9 (1:04): section B, T6 in, T2 out"). Click a phrase or use the slider to read it. It refreshes every 2 seconds while the tab is open and only reads, so it works while the editor is read-only.
- Compose on the Map tab: switch on Edit the FM-1 and the tab shows the CHAIN, ENTRIES, PIECE and ENERGY settings, and a table of each track's ROLE, ORDER, grid cells (A, B, C), CHAIN, SKIP and ENERGY DEPTH. Click a track inside a section to step it through IN, OUT, FADE and AUTO for every section with that letter (marked I, O, F on the map). With SHAPE USER, drag the energy curve's eight points (or select one and use the arrow keys). Each change goes to the FM-1 at once and the map redraws, as a preview: the bar under the map counts the changes not yet applied. Apply keeps them, Discard puts them all back, Undo and Redo step through them (Ctrl+Z, Ctrl+Shift+Z). Save the project on the FM-1 to keep it after a power-off.
- The web editor on a phone or tablet (Chrome on Android; iOS has no Web MIDI): bigger buttons, menus, sliders and boxes, taller map rows and energy points for a finger, and the Map's Undo / Apply bar stays at the bottom of the screen while you compose.
- LANDSCAPE's rain is calmer in busy music: a track makes a drop at most every 0.4 s and the water at most about 7 a second, so the rings open and fade instead of flickering. A track quiet for a second still rains at once, and sparse music rains every note as before.
- LANDSCAPE: when the CHAIN moves to a new section, the rain on the water is left behind with the old shore instead of staying put on the screen.

## Good to know
- No hub needed for one device with its own power (batteries or its own supply): with USB HOST on, a USB-C to USB-C cable straight from the FM-1 works. Tried with an EP-40 and with a second FM-1 running another firmware as a USB MIDI device. A device powered by its USB port, or more than one device, still needs a powered hub.
- Back up with the web editor first. Tessera MIDI keeps bigger projects in the flash the user presets and FM6 voice banks used: once a big project is saved there, those presets are gone when you go back to the standard build.
- A project of more than about 38 KB opens only in Tessera MIDI. A very full one may say PROJECT TOO BIG.
- Back to the synths: choose the standard build in the installer.
- A very long project saved in slot C or D can overwrite the official firmware's radio calibration. Tessera never uses it, but if you go back to the official firmware, its Bluetooth MIDI may not work as well.

## Please try
- tm27: GLO > SYSTEM's CPU (average and peak) against tm26, with eight busy generator tracks, chords, ECHO or STRUM and crow on; and MIDI timing with a fast clock out (240 BPM) over a long session (tm27 builds the sequencer for size to free 12 KB of flash). The web editor's Map tab: compose a piece with Apply, Discard and Undo, also on an Android phone.
- Tracks 5 to 8: select them, record into them, and check their notes go out on their channels.
- Save and load an 8-track project, and a 3.7.6 project.
- Drive your gear for a while: notes, clock, CCs from the mods.
- One device straight into the FM-1 with USB HOST on, no hub: tell us which devices work (battery-powered or on their own supply), and whether any device powered by its USB port does.
- MIDI FX: echoes and strums on a synth, and that every note still ends when you stop.
- ENV CC and LFO CC on a filter cutoff (CC 74 is common).
- Stop with chords, ECHO, STRUM and DOUBLE playing: nothing should hang.
- Microtonal on a MONO track into a synth with the same bend range.
- The click while recording, and USB audio from a computer or iPad together with MIDI.
- AUDIO CLK into a Volca, a Pocket Operator or a modular clock input: which RATE, WIDTH and volume work, and which inputs don't see it.
- ALL and track names: HOME cycling 1-4, 5-8, ALL; PRESETS on ALL; naming a track while playing; a named project opened on tm15.
- NUDGE against your other gear, and MIDI SETUP > LOOPBACK: send us its figures.
- Drum lanes into a drum machine: a lane on its own note and channel, polymeter lengths, EUCL; ATLAS on tracks 5 to 8 with a channel a drum; an extra pad (X1) on a crash recorded from MIDI IN.
- Six-note chords and channel SPREAD into a polysynth with a voice per channel.
- The FAST arp into a MONO or LEGATO synth, and with an external clock; the arp FROM a CHORD track.
- ENTRIES' grid: set a track IN for A and OUT for B, and check it follows the FORM.
- The new pictures on TEMPO, EDIT > VOICE, FX > CHANNELS and GLO > PROGRAM: tell us if one shows something the gear does not do.
- crow: GATE then PITCH from a track into an oscillator (an octave is an octave), TRIG and CLOCK into a clocked module, ENV and LFO as smooth voltages, crow's inputs as CV and clock; crow together with a MIDI device on the hub, and unplugged and back while playing.
- The USB host, in this order: your one device as before (ABOUT's first line should read ROOT FS HUB 09, not HUB FAIL); two devices, each track on its own PORT; plugging one in or out while the other plays; a fourth device.
- Device ports: each device keeps its DEV 1 to 4 by its ID, over power-off and whichever hub port it is in. FX > DEVICES: KNOB k picks DEV k's device, OCT- held forgets one that is away. PORT, THRU FROM and CLOCK TO show the device's name; MIDI OUT shows each track's device, and its OCT+ sheet sets each track's PORT.
- crow ii (tm18): a CHORD track to JF with NOTES HELD and PLUCK; six tracks on JF 1 to JF 6; a track to W/ (does a HELD note let go?); STOP with every voice sounding.
- crow ENV (tm18, crow 3 or later): into a VCA, with fast and slow ATK and REL; legato PITCH glides with SLEW.
- crow follows the form (tm18): RESET on SECT, PHRASE, ENTRY and LOOP into a sequencer's reset or Teletype; CLOCK on BAR and the triplets into a clocked module.
- Mods onto JF RUN and W/'s FM and LPG from ENERGY or an LFO; CV notes from Marbles or Teletype on CROW IN.
- ATLAS's genre banks (tm18): your ATLAS projects should sound exactly as on tm17.
- MASTER KNOB > USB VOL with an iPad or Mac playing through the FM-1: no jump at power-on, the level kept after a power cycle; MASTER KNOB > XFADE between two scenes.
- SCENES: store two scenes, crossfade them by hand and with XFADE as a mod; MODULAR's accent and slide CCs into a MIDI-to-CV module, TRIG and HELD gates, FINE against another oscillator.
- Dub mutes (tm17): in a FORM with sections A, B and C, take the kick and snare out of B on ENTRIES (OCT- held, white keys 10 then 1 and 2) and check they drop and come back exactly on the section lines; THROW on and the last hit echoes.
- tm22: CROW IN gates (Pamela's Pro Workout, Marbles' t) with one or more USB MIDI devices on the hub, and those devices' MIDI in still prompt; an ATLAS track with a EUCL lane on a free pad; SOURCE T5 to T8 on EUCLID and ANSWER; FX > CHANNELS' KNOB 4 on T2 changes only T2's channel (MIDI SETUP > MIDI OUT).
- tm19: the TUNER with an oscillator into crow's input 1 (how fast the needle settles, and whether CROW BUSY shows); a device template on a track, its names on HOME and MODS; AUDIO CLK after a power cycle; PLANET ON in CONSTELLATION.
- BIG SCREEN: open FM-1 Big Screen on a Mac or PC with the FM-1 on USB; play all 8 tracks while it shows the screen and listen for anything late or missing; change pages, open the menu, name a project.
- Bar moves (tm17): GLO > MOVES, take a bass out for the last bar of a section; then try DRAW with each STYLE (DUB, TECHNO, HOUSE, HIP-HOP, DNB) and tell us which ones sound right and which don't.
