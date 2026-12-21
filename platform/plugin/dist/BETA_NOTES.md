# Cosmati: what's in the beta

Cosmati is Tessera as a plugin: the same firmware the FM-1 plays, as a CLAP, VST3 and (on macOS) Audio
Unit instrument, and as a standalone app. The manual for the plugin is
[PLUGIN.md](https://github.com/Rastapopolix/tessera/blob/main/PLUGIN.md) (also on the
[plugin's page](https://rastapopolix.github.io/tessera/plugin/)); everything in the
[manual](https://github.com/Rastapopolix/tessera/blob/main/MANUAL.md) works the same way.

**Until beta 4 it was called Tessera** (Audio Damage makes a plugin of that name). Songs saved with the old name open in
Cosmati; delete the old `Tessera.clap`, `Tessera.vst3`, `Tessera.component` and app first, so your DAW doesn't find it
twice (the install notes say where).

It's a beta: expect some rough edges. Found a problem? Open an issue:
<https://github.com/Rastapopolix/tessera/issues> (the plugin's version, your DAW and its version, your system, the
steps, what you expected and what happened).

## New in beta 18
- **MIDI LEARN, for your controller's knobs:** SETTINGS > MIDI LEARN puts a CC on any knob, and the bindings (up to 16) are
  now saved with your DAW song, separately for each Cosmati. **MASTER** can be learned, and so can values you set with the
  mouse: sliders, track levels and typed values. To clear one binding, turn its knob while learning and press **OCT+**.
  [PLUGIN.md](https://github.com/Rastapopolix/tessera/blob/main/PLUGIN.md#midi-learn-your-controllers-knobs) has the
  steps.
- **The SAMPLES browser** (Ctrl+Shift+B, Cmd+Shift+B on a Mac): your sample folder's kits and files. Arrows or a click play
  one over the music, Enter loads it onto a drum lane, LOAD THE KIT takes the whole folder, and typing finds a file.
- **Layers on your own drum samples:** up to four files a pad, picked by **VELOCITY** or in turn (**CYCLE**). In a kit folder,
  files named for the same drum (`kick_1` to `kick_4`) become that pad's layers; a second one used to land on an empty
  lane.
- **Three more mod sources:** **BREATH** (MOD > BREATH), a slow, uneven swell over 4 to 64 bars for pads and textures; **HITS**, a
  pump from any track's notes; **BUSY**, how much a track has been playing.
- **Tracks that listen to each other:** on a generator's GEN sheet, **Make room** (thins out as another track gets busy), **Fill
  gaps** (plays where the other rests) and **Keep out** (steps off notes that would clash). On ENTRIES' sheet, **Relate**: a
  track SWAPs with another, or goes in and out WITH it.
- **The arp's FROM has AUTO:** while the song runs, the arp plays by itself from the track's own steps, a CHORD track or the
  scale. New projects start on it; songs you already have keep KEYS.
- **Fixes:** FOLLOW RHYTHM NOKICK and AFTER follow the kick on time and play the track's own notes. A one-way mod (KICK,
  GATE ...) onto a CC at a negative amount now pumps instead of holding the CC at 0. QUAD's sheet has one range, not two.
  Songs that use these will sound different.
- **Going back to an older beta:** songs open there without what's new (no bindings, each pad's first sample only, the new
  mod sources dropped). If you save one there, its MIDI LEARN bindings are lost.

## New in beta 17
- **New effects:** **SPRING**, a dub spring tank; **PITCH ECHO** (each repeat shifted -12 to +12 semitones) and
  **REVERSE** (the echo played backwards); **RING**, a ring modulator (FREQ, SHAPE), and **CRUSH** (HOLD, BITS). Plain
  ECHO's TIME goes on to 2.9 s. Three dub siren sounds under FX in the browser: DUB SIREN, PULL UP and WAIL SIREN.
- **Brighter effects:** PHASER, WIDTH, FORMANT, SPIT and TAPE run at the full rate, ECHO, SYNC ECHO, ROOM, REVERB and
  SPRING's tank at half (the FM-1 runs them at a quarter and an eighth): the same settings, the highs kept.
- **Audio in:** **FX > INPUT** puts the plugin's sidechain input through the selected track (its FX, LEVEL, PAN and
  sends; it mutes with the track). The mod sources **SIDE** (the sidechain's level, for ducking) and **HIT** (a gate on
  each hit: onto a track's CLOCK, tap a table and the generator plays along).
- **More mods:** **STAGES** (MOD > STAGES), a stepped source of 3 to 8 values; the **XY pad** on PERF plays MACRO 1
  across and MACRO 2 up.
- **Genre tools** (from Tessera MIDI): PHRASE 32 and 64, the genre FORMs (TECHNO, HOUSE, DUB TECHNO, DNB, BREAKS, GARAGE,
  ELECTRO, HIP-HOP) and their feel, BUILD into a section, FOLLOW RHYTHM NOKICK and AFTER, the KICK mod source, Hat rolls,
  GROOVE SHUF16, 2STEP and JUNGLE with a Groove amount, and CHORD HIT STAB. Also KEY TRNS **RUN HELD** (the tracks play
  only while a key is held) and the arp's **INTERVAL** (OCT's repeats climb 1 to 11 semitones).
- **Drums:** **KIT FROM** (a DRUM track's SOUND sheet) plays this track's hits on another DRUM track's kit: several
  generators on one kit, the hats still choking.
- **Editing with the mouse:** on NOTES, double-click a note for a chord in key (again for the 7th), drag from a note to
  paint copies, right-drag to erase or set velocity, right-click above the notes to clear a step. SCALES: click a family
  or scale, double-click for OK. HOME again on HOME switches tracks 1-4 and 5-8.
- **Tracks and the DAW:** **RENAME...** a track (its right-click menu, the Ctrl+K palette, or double-click its name);
  track outputs are named after their tracks; **SAVE FOR FM-1** picks which four tracks the FM-1 gets as its 1 to 4.
- **The window:** EXPANDED comes as **WIDE** or **TALL** (1120 x 760, for a squarer monitor), and the screens stay crisp
  at in-between sizes (125 %, 150 % ..).
- Projects that use any of these open on older betas and the FM-1 without them (new effects play as an older type).

## New in beta 16
- **More from Tessera MIDI:** SCENES FOLLOW (XFADE follows the PIECE shape or the FORM), the SECTION, PHRASE and PIECE
  mod sources, Roll the form on PIECE, a step's PRE / !PRE and Random note, TIMING SHAPE SWELL and FADE, GROOVE (SEQ >
  TEMPO), ROLL (GLO + F5 / G5 held), KEY TRNS (SETUP), CHORD START and RHYTHM, CONSTELLATION's PLANET, EUCL drum lanes
  on ATLAS, and LANDSCAPE alive while stopped. [COSMATI.md](https://github.com/Rastapopolix/tessera/blob/main/COSMATI.md#from-tessera-midi)
  has each one. Projects that use them open on older betas and the FM-1 without them.

## New in beta 15
- **Dropdowns for word values:** click a value made of words (an FX's TYPE, GEN's MODE, an LFO's WAVE, FORM, FOLLOW,
  VOICING ...) and its whole list opens under it; click a word, or the arrows and Enter. Esc or a click away closes it.
- **Ctrl+K (Cmd+K): GO TO.** Type to find any page, action (DICE, MUTATE, COPY TRACK, SAVE ...) or track, Enter goes
  there or does it; the last row searches the sounds.
- **Right-click menus:** each row's shortcut at its right, dotted lines between the groups, an underlined letter to pick
  a row from the keyboard (Up / Down and Enter too), and **PROPERTIES...** on a track's menu: a card with its LEVEL,
  PAN, MIDI OUT CHANNEL, VOICE and GENERATOR MODE and an ADVANCED fold (TRANSPOSE, SWING, LENGTH, DIVISION, GLIDE);
  OK sets them all, CANCEL leaves the track as it was.
- **TRACKS (EXPANDED):** M, S and a new **L (LOCK)** on every row; DICE and MUTATE leave a locked track alone. The
  header's M S L set all eight at once.
- **A pattern row under the screen:** the track's pattern (P3, or P3>4 while the next one waits for the bar), buttons
  for the first, previous, next and last pattern, and PLAY / STOP.
- **PAGES card (Ctrl+M):** arrows move, Enter goes, M or Esc closes. Typed values and FIND have a proper text field.
- **EXT, a track that only sends MIDI** (last in the engine list): its notes go out on its MIDI OUT channel for
  another instrument. EXT tracks get MIDI FX pages (ECHO, FEEL, VELOCITY, PITCH, TIMING), channel routing (SPREAD,
  SPLIT, VEL LAYER), PROGRAM changes, and MODULAR accent / slide CCs and GATE modes.
- **SCENES:** two scenes of every track's LEVEL, PAN and sends plus the four MACROs, with XFADE between them (on the
  SCENES page, as a mod source too).
- **From Tessera MIDI:** six-note chords and new shapes (9TH, 11TH, 13TH, MIN9, DIM, AUG, M7B5, 6/9), CHRD USER,
  DROP2 / DROP3 voicing, and on STEPS a step's own chord type and inversion; the bigger arp (more MODEs, OCT up to 8,
  FAST rates, ARP+ and a 16-step ARP SEQ); DRUM lanes with their own LEN, DIV, EUCL + ROT, CHANCE, RATCH and COND.
  A four-note chord with +OCT now keeps its fifth.
- **Your own drum samples (early):** DRUM's KIT has a fourth kit, **USER**. Drop a WAV or AIFF on a drum lane of the
  grid, on the screen or on a TRACKS row, or drop a whole folder for a kit (files go to lanes by name: kick, snare,
  hat ...). Empty pads play the 808. **Not saved yet:** a reopened song plays the 808 again, and there's no pad page
  yet. No file drop on Linux.
- The big value readout names a knob in full (ACC: ACCENT, PROG: PROGRAM).
- Projects with an EXT track don't open in beta 14 or earlier, or on the FM-1. The FM-1 plays the other new things
  without them (KIT USER as 909).

## New in beta 14
- **The section buttons in a new order.** Top row, the notes (what plays), from the smallest to the largest: HOME,
  SCALE, GEN, SHAPE, PIECE. Bottom row, the sound (how it sounds), in signal-flow order: SOUND, MOD, FX, MIX, SETUP.
  The number keys follow the panel: **1 SCALE, 2 GEN, 3 SHAPE, 4 PIECE, 5 SOUND, 6 MOD, 7 FX, 8 MIX, 9 SETUP** (GEN
  was 1), 0 HOME.
- **32 mods** (the FM-1 has 16) and **four MIX buses**: BUS C and D besides A and B, as sources and destinations, each
  with its MODE and LAG on MODS' sheet.
- **A generator's Drum lane and Note range** (GEN sheet): on a DRUM track every hit of TURING, EUCLID and the rest on
  one drum, or any generator's notes kept inside 1 to 3 octaves, folded in key.
- **CHORD MOVE BY NOTES:** each of the chord's four notes moved by its own amount (-12 to 12, in semitones or scale
  degrees) on the strikes MOVE WHEN picks.
- **Cleaner sound:** ORACLE's fast attacks and releases no longer click on a low sub bass, and a voice BUDGET takes
  fades out over about 3 ms instead of cutting.
- **The mouse:** dragging the filter's peak (and any picture's handle) moves evenly, never jumping to its ends (Shift:
  finer); click anywhere on ATLAS's map to put the cross-hair there; click a track's row on MIDI IN / MIDI OUT to select
  it (MIDI OUT: double-click for its sheet); BACK and ROLES / CREATE are clickable on NEW SONG; clicking a sound list
  no longer opens a help card by mistake.
- The FM-1 opens projects that use the new features and plays them without them (16 mods, buses A and B, ALL / OFF,
  CHORD +1 ST). Projects that use them don't open in beta 13 or earlier.

## In this beta
- Windows (64-bit): CLAP, VST3 and the standalone app.
- macOS 10.15 or later, Apple silicon and Intel: CLAP, VST3, Audio Unit and the standalone app.
- Linux (x86-64): CLAP and VST3.
- **Tessera's own look** (the window opens in it), or any of the FM-1's eight colours: the Tessera mark at the top left
  opens the menu (SHELL, INK, MODE, SIZE, FM-1 USB, ABOUT).
- **EXPANDED:** a wider window with a second screen, TRACKS, beside the FM-1's: every track on a row of its own (its
  steps, level, M and S). It opens by itself when your screen has room; MODE in the menu switches it.
- **SIZE:** 100, 150 or 200% (EXPANDED: 100 or 125%); drag the window's corner and it snaps from one size to the next.
- Eight tracks and 32 mods. In FM-1 mode the 1-4 / 5-8 switch (or Tab) picks which four the panel works on. All eight are saved,
  with the DAW song and in a `.tsp`.
- **The mouse on the screen:** turn the wheel or drag a value; the wheel scrolls lists and texts; click a row, a slot,
  a pattern, a section, an ink or a mixer strip's MUTE / SOLO; double-click for OK or a default.
- **The computer keyboard** plays it, as in the web simulator, and types names (NAME) directly.
- A new Cosmati opens on an empty project and plays nothing until it gets notes; the demos are in slots A and B, in
  the DAW's preset list, and in the `demos/` folder. The standalone app opens with STILL TIDE playing.
- The DAW's transport, tempo, loops and jumps drive Cosmati; its undo takes back GENERATE and preset loads.
- Nine stereo outputs: the main mix, then TRACK 1 to TRACK 8 on their own.
- MIDI in plays the selected track (ROUT SEL) or tracks 1 to 8 on channels 1 to 8; Program Change picks sections and
  banks; an **MPE** controller plays with per-note bends and pressure. MIDI out sends each track's notes on its own
  channel, and MIDI under the keys writes what played as a MIDI clip.
- About 1,700 settings as DAW parameters you can automate, with the FM-1's names and values.
- **Presets in the DAW's list** (CLAP, VST3 and Audio Unit): the demos, and what you SAVE into Documents/Tessera/Presets.
- Up to 8 Cosmati in one song, each with its own project.
- OPEN and SAVE: `.tsp` projects and FM-1 backups (the `.json` from the Hub or the backup page). A `.tsp` from the
  plugin opens on the FM-1 too.
- **FM-1 USB:** an FM-1 on USB plays the plugin, its knobs and keys and screen.
- Sounds only the plugin has: SID, the SID drum kit and SID DIGI, MACRO, and PHASE (phase distortion in the manner of
  the CZ-1). On the FM-1 those tracks play FM6's INIT sound instead.
- FX **SYNC ECHO**: an echo on note values (1/32 to 1/1, triplets, dotted) at the DAW's tempo, up to about 3 s.

## Not there yet
- PHASE comes with 33 presets of its own, not the CZ-1's original tones.
- No standalone app on Linux.
- Not signed on macOS or Windows (see below).
- DRUM, MOTION and MODS don't take the mouse yet: use the panel's knobs and keys there.
- The device's own settings (A4, the MIDI routing) and the MOD cords aren't DAW parameters; set them on the panel.

## Good to know
- **Unsigned on macOS:** macOS will call the plugins "damaged" or say they "can't be verified" until you clear the
  download's quarantine. INSTALL-macos.txt has the one Terminal line.
- **Unsigned on Windows:** SmartScreen may warn about Cosmati.exe the first time: More info, then Run anyway.
- Signing would take both away; it costs about USD 99 a year with Apple, plus a Windows certificate. If you'd like to
  help get Cosmati signed: [ko-fi.com/Rastapopolix](https://ko-fi.com/Rastapopolix).
- The window moves only while the DAW's audio engine runs.
- Some DAWs keep Tab for themselves; click the 1-4 / 5-8 switch instead.
- If you hear clicks with several Cosmati, raise the audio buffer to 256 samples.
- With a busy jam on all eight tracks, capture-to-loop may not hold everything you played.

## Please try
- Your DAW: does Cosmati load, play, and come back as you left it after saving and reopening the song?
- On a Mac: Logic or GarageBand (Audio Unit), Live (VST3), Bitwig or Reaper (CLAP); a Retina and a non-Retina screen.
- EXPANDED on your screen, and SIZE; drag the window's corner in the standalone app.
- The presets in your DAW's list, in each format you use.
- Route TRACK 5 to 8 to their own channels and play MIDI on channels 5 to 8; an MPE controller if you have one.
- Two or three Cosmati in one song, each with its own project.
- OPEN an FM-1 backup and a demo `.tsp`; SAVE one and open it on your FM-1.
