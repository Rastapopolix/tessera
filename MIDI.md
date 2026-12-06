# The Tessera MIDI manual

> **In short:** a second build of Tessera for driving other gear. It makes no sound of its own: every track goes out
> over MIDI (USB, or the USB host with up to four devices and crow). In return it has 8 tracks, 32 mods, no
> voice limit, MIDI effects, routing, scenes and the modular extras. Choose it in the installer; choose Tessera Synth
> (the standard build) to go back. It has its own version numbers; the projects open in both.

Tessera MIDI is the same firmware with the sound engines and effects taken out and the room used for MIDI. The
sequencer, the generators, the long form (EVOLVE, FORM, ENTRIES, CHAIN, PIECE, LANDSCAPE), ENERGY, harmony and the
mods all work as the [Tessera Synth manual](MANUAL.md) describes. What it adds:

- **8 tracks**, four at a time: ALGORITHM picks the track (past T4: tracks 5 to 8); **PRESETS** on HOME picks the bank
  (right 5-8, left 1-4), on MIDI OUT and MIDI IN too. The header shows the bank.
- **ALL, HOME's third screen**: HOME on HOME goes 1-4, 5-8, ALL and round. ALL shows all 8 tracks a row each: the
  track's number, the device it plays (or a dash), what plays it (TRNG, ECLD ..), its channel (`--` when OFF), its
  pattern, and a light while it sends a note (a dash when muted). The selected track's row is inverted, and the lines
  under the rows say it in words (`T3 TURING CH 3`, its device, POLY or MONO). PRESETS moves the selection up and down
  the rows, the four knobs are the selected track's as on HOME, and OCT- goes back to its bank. HOME comes back to
  whichever screen you used last.
- **Track names**: on ALL, **OK (OCT+)** names the selected track, up to 8 characters, on the same NAME screen projects
  use (the white keys type, the black keys move, space and delete; OCT+ keeps it, OCT- cancels). It works while
  playing. An empty name means unnamed. The name shows on its ALL row (an unnamed track shows its device dim, or a
  dash) and on HOME in place of the channel (`BASS` / `LINE`; one long word: its first four letters, then the next
  four), and the screen reader says it after the track's number. Names are saved with the project; NEW clears them.
  A project with names still opens on older firmware and on Tessera Synth, without the names.
- **32 mods** (16 in the standard build) and **no voice limit**: any track can send chords of up to six notes.
- The 8-track features: the ATLAS genre banks, GEN LANE and RANGE, CHORD USER qualities, chord chops, FOLLOW KICK,
  ENTRIES across 8 tracks, DROP, and the LFO's SLOPE.
- The MIDI effects, routing, scenes, drum lanes and crow support below.
- **More long form**: scenes that follow the piece, fades as CCs, the dub FORMs, a set of projects played one after
  another, three mod sources that know where the piece is, and a dice for the whole form (below).

Not in Tessera MIDI: the sounds (FM6, ORACLE, TRIO, PHYS, DRUM), the effects and sends, PRESETS' sound browser, the
voice BUDGET, stems over USB, GENERATE, and SysEx sounds (DX7 voices and banks). The chapters about them in the
[Tessera Synth manual](MANUAL.md) carry a *Not in Tessera MIDI* note. USB audio still works (a computer or iPad plays through the FM-1), and so does the
AUDIO CLICK.

## What changes on the panel

| Where | In Tessera MIDI |
|---|---|
| A track's name | Its MIDI channel (CH 3, or OFF) where the sound's name was; HOME shows what plays it (STEP, TURING ..) and POLY or MONO |
| HOME's panel | Each shown track's latest note as a bar at its pitch (lit while it sounds), in place of the waveform |
| **EDIT** | **VOICE**: POLY or MONO, BEND (your synth's bend range, for microtonal scales) and PRIO |
| **ENV** | ENV (ATK DEC SUS REL, started by every note) and **ENV CC**: CC number, DEPTH, BASE, SMOOTH |
| **LFO** | **LFO CC** in place of LFO DEST: the LFO as a CC swinging around BASE |
| **FX** | The MIDI effects and routing, nine pages (below) |
| **MENU > MIDI SETUP** | DEVICES, MIDI OUT, MIDI IN, CLOCK, THRU, KEY TRNS, MONITOR, LOOPBACK, CROW, CROW IN, CROW II, TUNER. OCT+ opens it, SELECT turns through them; it reopens on the page you used last |
| **MIXER** | LEVEL goes out as CC 7 and PAN as CC 10 when you move them |
| **GLO** | MIXER, PERF, **SCENES**, ENTRIES, MOVES, CHAIN, PIECE, LANDSCAPE |
| **SAVE** | PROJECT; hold SAVE to quick-save |
| **MODS** | Only the destinations that do something over MIDI; ENV and LFO work as sources |
| **MENU** | NOTES OUT, CLOCK OUT, CLOCK TO and MIDI CC IN are on MIDI SETUP > CLOCK; no NOTE PREVIEW (it plays no MIDI) |
| MIDI SETUP > CLOCK's NOTE | ALL by default: the sequencer's notes go out, not only the keys |
| PATTERNS, OCT+ held | **Change on**: a pattern you pick while playing starts at the end of the loop (LOOP, as always), on the next bar line (BAR) or on the next phrase line (PHRASE, FORM's PHRASE length), counted from PLAY. Kept with the device |
| SEQ > TEMPO > **GROOVE** | A feel over every track's sequenced notes: a 16-step template, from PLAY, of small delays and accents. LAID (2 and 4 behind), DRAG, SHUF8 (eighths swung), DILLA, SAMBA, SKANK (the offbeat late), HUMAN, ACCNT (accents, velocity only). The steps follow each track's DIV; notes keep their length; the keys stay as played. Saved with the project; OFF as played |
| GLO + **D5** / **E5** held | **ROLL** (beat repeat): the selected track's last step again every 1/16 (D5) or 1/32 (E5) while held; the track plays on underneath and comes back when you let go (on the synth these keys are THROW) |
| A step's **Condition** | Two more: **PRE** plays when the track's last step with a condition of its own played, **!PRE** when it did not (as on Elektron boxes) |
| A step's **Random note** | On: the step plays one of its notes at random each time, or with one note one of the scale's from it up to the octave. Older firmware opens the project and plays these steps plainly |
| NOTES / PATTERN, OCT+ held | **Dice** rolls a new line: each step of LEN plays at the density (KNOB 2), a note of the track's scale inside **Dice range** octaves round C4; on a drum track the selected lane's hits. Hold EDIT to undo it |
| TIMING SHAPE | Two more: **SWELL** and **FADE** space a ratchet's hits evenly, each one louder (from 30 % of the step's velocity) or softer (down to 30 %): rolls that build or die away |

**HOME KNOBS** (EDIT, the second page): each of HOME's four knobs sends a CC, plays one of the track's own controls (GEN A to C, GATE)
or turns the scenes' **XFADE**. **MENU > MASTER KNOB** plays ENERGY, a MACRO, **USB VOL** (the device's USB VOLUME:
the level of the computer's or iPad's audio through the FM-1, which iPadOS and macOS give no control for; saved once the
knob rests) or **XFADE** (SCENES' crossfade, A to B). It never jumps: after power-on, a project load, another
destination or the value changed elsewhere, it takes over only once turned past the value, and until then shows the value
and which way to turn. HOME shows a small M while the value is away from its neutral (0; USB VOL 50 %); hold OCT- on HOME
and turn MASTER to put it back there. **MIDI PANIC**: hold STOP, or GLO +
PLAY while stopped. On STOP every note ends, then All Notes Off.

## FX: the MIDI effects and the routing

Each page is per track. Every one at 0 or OFF leaves the notes as played.

| Page | Knobs | What it does |
|---|---|---|
| **ECHO** | ECHO, TIME, FADE, PITCH | Repeats each note up to 8 times, TIME apart (1/32 to 1/4, or ms), each FADE % softer and PITCH semitones apart |
| **FEEL** | STRUM, DIR, VEL, HUMAN | STRUM spreads a chord's notes (up to 100 ms, up, down or random); VEL sends every note at one velocity; HUMAN plays notes a little late and softer or harder |
| **VELOCITY** | LOW, HIGH, CURVE | Squeezes every note's velocity into a range |
| **PITCH** | DOUBLE, VEL, LOW, HIGH | DOUBLE adds a note that many semitones away at VEL % velocity; LOW and HIGH fold notes into a range |
| **NUDGE** | NUDGE, CLOCK, STRUM CURVE | NUDGE moves the track -20 to +20 ms against your other gear; CLOCK sends clock notes on its channel (C2 a clock, C#2 run, D2 reset) for MIDI-to-CV modules |
| **CHANNELS** | SPREAD, its channels, BASS | SPREAD sends a POLY track's notes over 2 to 8 channels (by chord, or one after another), for a polysynth with a voice per channel; BASS gives the bass note its own channel |
| **ROUTE** | PORT, SPLIT LOW, HIGH, CH | PORT sends the track to ALL devices or one; SPLIT sends a note range on its own channel. Hold OCT- for a velocity layer: notes that hard or harder on their own channel |
| **PROGRAM** | PROGRAM, BANK, SUB, DEVICE | A Program Change, sent when the project loads and when you set it. Hold OCT- for one per FORM section (A, B, C). DEVICE: the gear on the track, one of your device templates (below) |
| **MODULAR** | ACC, SLIDE, FINE, GATE | A step's accent and slide as CCs (127 or 0, just before the note); FINE detunes the track -50 to +50 cents with pitch bend; GATE: PLAY (as played), TRIG (a 10 ms trigger) or HELD (on until the next note) |

## MIDI SETUP: devices, clock and thru

- **USB HOST** (MENU) on: up to four MIDI devices on a powered hub (DEV 1 to 4), plugged in or out while the others
  play. Each keeps its number by its ID, over power-off and whichever hub port it is in. **DEVICES**: KNOB k picks
  DEV k's device; hold OCT- to forget one that is away. PORT, THRU FROM and CLOCK TO show the device's name, and
  MENU > ABOUT shows each one's name and ID.
- **USB HOST? at start:** USB HOST is never saved, so every start talks to a computer first (updates and the editor
  always work). When no computer has connected 3 seconds after the start screen, Tessera MIDI asks **TURN ON USB
  HOST?**: OCT+ turns it on, OCT- leaves it off. With a computer plugged in it never asks. MENU > **HOST ASK** OFF
  stops the question (kept with the device).
- **MIDI OUT** lists all 8 tracks with their channel and device; its OCT+ sheet sets each track's PORT. **MIDI IN**
  sets what comes in: the port, the drum channel, the routing and the clock.
- **CLOCK**: NOTE (NOTES OUT: KEYS, ALL or OFF), CLK (CLOCK OUT: MIDI clock with START and STOP), TO (CLOCK TO: the
  clock to all devices or one) and CC (MIDI CC IN: ON lets CCs and NRPNs set parameters). Kept with the device.
- **THRU**: OFF, TRACK (notes come in through the track that hears them and go out on its channel) or RAW (as they
  came, to the other devices). FROM picks where from, PASS what passes (notes, CCs, bend, all), CH a new channel.
- **KEY TRNS**: a keyboard transposes the playing tracks. Set IN to its channel: each note there plays nothing and
  moves every track but the drums by its distance from C4 (D4: up 2), until the next note; C4 puts them back. NOW
  shows the transpose and turns it by hand. IN is kept with the device; NOW starts at 0.
- **MONITOR**: the last six MIDI events in and out. **LOOPBACK**: cable MIDI out back into MIDI in and leave the page
  open to measure the timing.
- **The CC map**: on MODS, pick a CC mod and hold OCT-: TYPE (CC, 14-bit CC, NRPN, BEND, PRESSURE), its number and
  channel. To learn one, hold OCT- and move a knob on your gear.

## Drum tracks and lanes

A drum track's 8 lanes (and any track running ATLAS) can each have their own NOTE, channel and NUDGE, CHANCE and
COND, and their own LEN, DIV, EUCL (with ROT) and RATCH: SEQ > **LANE** and **LANE+** (hold OCT- for COND and
NUDGE); a black key picks the lane. Extra pads **X1 to X4** (white keys 1 to 4 on LANE) send a step's other notes,
such as a crash recorded from MIDI IN, for gear with more than 8 pads. All at 0, the grid plays as before.

### Device templates

Like OXI One's instrument definitions, a **device template** tells Tessera MIDI about a piece of gear: its name, the
names and numbers of up to 40 of its controls (CC, 14-bit CC or NRPN) and the notes and channels of its drum pads. The
web editor sends up to 8 of them to the FM-1, which keeps them for every project (they are the device's, not a
project's). Pick one on a track with FX > PROGRAM, KNOB 4 **DEVICE**: on a drum track its pads go into the lanes'
NOTE and CH (and X1 to X4's), so a Rytm or an EP-40 plays its own sounds at once; a pad the template leaves at 0 keeps
the lane's. On MODS, a CC mod on that track shows the template's control by name (CUTOFF in place of CC 74), and
OCT- + KNOB 3 steps through the template's controls, its CC, 14-bit CC or NRPN set at once. The project saves the
template's name; the notes are saved in the lanes, so the project plays the same on an FM-1 without the template,
which then shows NONE.

## Chords and the arp

Chords go up to six notes, with 9TH, 11TH, 13TH, MIN9, DIM, AUG, M7B5 and 6/9; VOIC adds DROP2 and DROP3; SCL >
CHORD adds SPREAD and BASS. The CHORD generator's STEPS page takes a chord type and an inversion per step, and
**CHORDS** (PROG USER) writes a progression a chord at a time. The arp has a **FAST** rate past 1/32 (10 to 60 notes a
second), the modes SHUF, CONV, DIVG, THUMB and PINKY, octaves up to 8, **ARP+** (OCT MODE, RESTART, FROM another
track's notes, LEN) and **ARP SEQ** (16 steps of offsets, rests, ratchets and accents).

## SCENES: a crossfader

**GLO > SCENES**: KNOB 1 picks scene **A**, KNOB 2 scene **B** (1 to 8), KNOB 3 is **XFADE**. A scene holds every
track's HOME knob values, MIXER LEVEL and PAN, and ENV CC's and LFO CC's BASE and DEPTH. XFADE moves each value in a
straight line from A to B and sends it as it changes. To store, rest XFADE at an end and turn the knobs: left stores
into A, right into B. The white keys jump to a scene. XFADE is also a mod source and can sit on a HOME knob. A loaded
project sends nothing until XFADE moves.

## The long form over MIDI

The long-form layers work as in the [Tessera Synth manual](MANUAL.md); Tessera MIDI adds these. Each is off until you set it.

| Where | What it does |
|---|---|
| GLO > SCENES, KNOB 4: **FOLLOW** | XFADE moves by itself while the piece plays, once a scene is stored. **ARC**: with the ENERGY tide (or the PIECE shape, with a PIECE LENGTH): sparse at scene A, full at B. **FORM**: with the CHAIN's section: A at scene A, B at scene B, C halfway, on the section's line. **1, 2, 4 or 8 BAR**: as FORM, gliding there over that many bars. OFF, stopped, or the CHAIN's FORM OFF: XFADE stays where you set it |
| GLO > ENTRIES, OCT+ held: **FADE CC** | How an entry's FADE reaches your gear. OFF: by note velocity. **CC 7**: the track's MIXER LEVEL, scaled by the fade, so held pads and drones fade too. **CC 11**: an expression CC, LEVEL left alone. With a CC the velocity stays as played |
| GLO > CHAIN, OCT+ held: **Dub form** | KNOB 2 picks VERSION, SHOWCASE, ROCKERS, ROOTS or STEPPERS; OCT+ writes it: the CHAIN (FORM, PHRASE, REPEATs, WANDER 0) and ENTRIES (AMOUNT, DWELL, STYLE, the A/B/C grid by each track's ROLE). The row is red because it overwrites them; all of it stays editable |
| GLO > PIECE, KNOB 4: END **NEXT** | At the end the piece fades out as STOP, then the next saved project (A to D, round from SLOT's) loads and plays: a set that can run for hours. With no other project saved, the same one again |
| GLO > PIECE, OCT+ held: **Roll the form** | Rolls the long-form settings and leaves the tracks alone: CHAIN (FORM, PHRASE, WANDER, REPEATs), ENTRIES (AMOUNT, DWELL, STYLE, FADE), PIECE (SHAPE, PEAK, COUNT; a LENGTH only if it was FREE; END kept) and ENERGY (ARC, RESTS). **Undo roll** puts back what was there before the last roll |
| MODS sources **SECTION**, **PHRASE**, **PIECE** | Where the piece is. SECTION: the CHAIN's section (A 0, B half, C full). PHRASE: a ramp from 0 to full over each phrase. PIECE: the time from the start to the PIECE's LENGTH (unlike ENERGY, which follows its shape). Stopped, FORM OFF or LENGTH FREE: 0. They come last in the list, after CROW 1, CROW 2 and XFADE |
| FLOURISH WHAT **ECHO** | Throws the flourish through the track's MIDI ECHO: with FX > ECHO off, 3 repeats a dotted 1/8 apart, each 30 % softer (HEAT 3: 6); with ECHO on, its own repeats, TIME, FADE and PITCH (HEAT 3: all 8) |

> **Try this:** store a sparse scene in A and a full one in B, set CHAIN's FORM to ABAC and SCENES FOLLOW to 2 BAR,
> then roll the form on PIECE and let it play.

## crow over the USB host

- **monome crow** on the powered hub: **CROW** gives its four outputs each a job from a track (PITCH at 1 V per
  octave, GATE, TRIG, ENV, LFO, MOD, CLOCK or RESET) with SLEW; hold OCT- for RANGE, TRANSPOSE and the reference note.
  **CROW IN** takes crow's two inputs as CV (the mod sources CROW 1 and 2), GATE, CLOCK or **NOTE T1..T8**: a pitch
  CV (1 V per octave, the REF note at 0 V) played as notes on that track, as a MIDI keyboard would (its QUANT and
  chord); with the other input on GATE (a Marbles t, a Teletype trigger) each gate plays the CV's note and holds it
  while high, otherwise each new note plays. Nothing goes to crow until
  you set an output, so its own script keeps playing until then. ENV is drawn by crow itself from the track's ATK,
  DEC, SUS and REL (crow 3 or later): smooth, with a line a note instead of a stream. PITCH's SLEW glides only from a
  held note to the next (legato); a note after a rest jumps.
- **CROW's SET** (hold OCT- on CROW, turn KNOB 1) fills all four outputs at once from the selected track (A) and the
  next (B): **2 VOICE** (1 PITCH A, 2 GATE A, 3 PITCH B, 4 GATE B), **2V ENV** (the same with ENV in place of GATE),
  **4 GATE** (the selected track and the next three) or **CLK RST** (1 CLOCK 1/16, 2 RESET, 3 CLOCK 1/4, 4 CLOCK 1/8).
  Only MODE and FROM change; turn back to **--** for the outputs as they were, let OCT- go to keep them.
- **TUNER** (MIDI SETUP, after CROW II): patch an oscillator's output into crow's input 1 and the page shows its note,
  how many cents off (a needle: a block in the middle when within 3 cents) and its Hz, at MENU's A4 and the project's
  TUNE. Input 1 is crow's tuner only while the page is open; leave it and input 1 does what CROW IN says again.
  Opening TUNER takes crow over as setting an output does (its own script stops).
  **AUTO** tunes a PITCH output (KNOB 1, OUT, picks it; patch it to the same oscillator's 1 V/oct): turn KNOB 2 right
  and crow plays 0, 1 and 2 V, hears the oscillator, and sets the output's **TRIM** (cents) and **STRETCH** (cents an
  octave) so its notes land in tune, in the oscillator's own octave. It then checks the REF note and two octaves up
  and shows **BEFORE** and **AFTER**, the worst cents off with the old tuning and the new. About 8 seconds; KNOB 2
  left stops it, and with it stopped clears the output's tuning. No steady signal (NO SIGNAL, UNSTEADY, CHECK THE
  PATCH): the old tuning stays. TRIM and STRETCH can be turned by hand (KNOBs 3 and 4) and are saved with the
  project; an older Tessera MIDI build plays the outputs untuned. crow 3 or later; crow's freq mode works on input 1
  only.

## Projects and going back

- Projects open in both builds. A standard project's sounds are kept unread in Tessera MIDI and saved back, so it
  plays the same when you go back. Tracks 5 to 8 of a Tessera MIDI project are kept by the standard build and play in
  Cosmati.
- Tessera MIDI keeps big projects in the flash the user presets and FM6 voice banks used: once one is saved there,
  those presets are gone when you go back to the standard build. **Back up with the web editor first.** A project of
  more than about 38 KB opens only in Tessera MIDI.
- The web editor's projects and steps work, and it shows Tessera MIDI's own pages (MIDI FX, routing, scenes, crow,
  drum lanes, MIDI SETUP); its sound pages are hidden.
- Older firmware opens a project that uses the long-form settings above and plays without them: END NEXT plays as
  LOOP, and a mod from SECTION, PHRASE or PIECE shows its source as off.
