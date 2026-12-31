# The Cosmati manual

**Cosmati** is Tessera in your DAW: the same generative sequencer and sound engines the FM-1 plays, as a **CLAP**,
**VST3** or **Audio Unit** instrument and a standalone app, with eight tracks, a window you can resize, and the mouse
and computer keyboard in charge. This is its own manual. It covers the window, the mouse, the keyboard and the DAW,
and it points to the [FM-1 manual](MANUAL.md) for what each page and generator does, because those are the same.

> **In short:** open Cosmati, press **GENERATE**, and a new piece plays. Use the nine **section buttons** (SCALE, GEN,
> SHAPE, PIECE, SOUND, MOD, FX, MIX, SETUP) to reach every page, the mouse to turn, drag and paint, and the DAW for
> tempo, automation and saving. **Right-click** anything for its help and its menu.

[![Cosmati in EXPANDED: the FM-1's screen with TRACKS beside it, all eight tracks playing STILL TIDE](assets/plugin/plugin-expanded.png)](assets/plugin/plugin-expanded.png)

*EXPANDED: the FM-1's screen and, beside it, TRACKS with all eight tracks (the latest beta, playing STILL TIDE).*

**To get started,** read [Getting started](#getting-started). To have something at your side while you work, print the
**[Quick reference](docs/cheatsheet/cosmati-cheatsheet.pdf)**: the mouse, keys and sections on two pages
([the same as a table](#shortcut-reference)).

**Basics:** the window and how to move around it.

- [Getting started](#getting-started)
- [The window](#the-window)
- [Finding your way: sections, tabs and the page map](#finding-your-way-sections-tabs-and-the-page-map)
- [Using the mouse](#using-the-mouse)
- [The computer keyboard](#the-computer-keyboard)

**Making music:** a piece, its sounds, notes and modulation.

- [Making a piece](#making-a-piece)
- [The sounds](#the-sounds)
- [Your own drum samples](#your-own-drum-samples)
- [Notes, steps and chords](#notes-steps-and-chords)
- [Modulation](#modulation)

**The whole song:** the long form, the mix, tracks, and trying things out.

- [The long form: PIECE, ENTRIES and the song](#the-long-form-piece-entries-and-the-song)
- [Dub tools](#dub-tools)
- [From Tessera MIDI](#from-tessera-midi)
- [Mixing and performing](#mixing-and-performing)
- [Working with tracks](#working-with-tracks)
- [Trying things: dice, locks, A / B and MORPH](#trying-things-dice-locks-a--b-and-morph)

**Files and the DAW:** transport, automation, outputs, saving and the FM-1.

- [In the DAW](#in-the-daw)
- [Saving, and project files](#saving-and-project-files)
- [Playing it from an FM-1, and a MIDI keyboard](#playing-it-from-an-fm-1-and-a-midi-keyboard)
- [Sounds only the plugin has](#sounds-only-the-plugin-has)

**Reference and troubleshooting:**

- [CPU, and when something goes wrong](#cpu-and-when-something-goes-wrong)
- [Shortcut reference](#shortcut-reference)
- [Where each page is explained](#where-each-page-is-explained)

## Getting started

**Try it in your browser.** [Cosmati online](https://rastapopolix.github.io/tessera/webapp/cosmati/) is the same
Cosmati, window and sound, in a current browser (best in Chrome or Edge) on a computer or a tablet: nothing to install.
It opens and saves project files, keeps slots A..D and your project in the browser, and plays from MIDI keyboards (Web
MIDI). It has no DAW, track outputs or user samples; its BENCH page says how well a phone or tablet would run it.

**Install.** Copy the plugin where your DAW looks for plugins and rescan. The steps for each system, the macOS
quarantine command and the downloads are on the [plugin's page](PLUGIN.md#install). In the DAW's list Cosmati is an
instrument from **Rastapopolix**. The standalone app needs no DAW: start it, pick an audio output, and it plays at once.

**First sound.** A new Cosmati opens on a new project: each track has its power-on sound, the patterns are empty and
no generator runs. Three ways to hear something:

1. **Press GENERATE** (the strip at the top of the window). It makes a whole new piece in the style shown beside it:
   sounds, notes, form and mix, from a new seed. Press it again for another. The style (click its name, or use the
   arrows) and **VAR** (how wide each choice may roam, 0 to 100) steer it; the seed is the piece's number, and the
   mouse wheel over it brings back pieces made before. Hold GENERATE half a second to swap the current piece with the
   one before it (BEFORE / AFTER).
2. **Open a demo**: **OPEN** under the keys loads a `.tsp` project, for instance one from the `demos/` folder.
3. **Play it**: press a key on a keyboard routed to Cosmati, or click the on-screen keys. Notes go to the selected
   track, on any MIDI channel.

Then press **PLAY** in the DAW (or in the standalone app). New to Tessera's ideas? Read
[Getting started with Tessera](GETTING_STARTED.md): its first half hour applies here, the buttons simply have other names.

## The window

Cosmati's window is the FM-1's panel redrawn for the mouse: the same screen, knobs and keys, with the screen
reaching everything the mouse can touch. It comes in two layouts:

- **FM-1** is the panel alone, 1000 px wide at 100%.
- **EXPANDED** is wider: a second screen, **TRACKS**, sits beside the FM-1's, showing all eight tracks at once
  (their role, engine, pattern, the bar's 16 steps, level, **M** and **S**), and the header has room for GENERATE,
  **A / B** and **MORPH**. It comes in two layouts: **WIDE** (1500 x 624 at 100%, the knobs and sections right of
  TRACKS) and **TALL** (1120 x 760, for a squarer monitor: the knobs, **A / MORPH / B** and the sections in a band
  under the screens, the keys under that). A new Cosmati opens in WIDE when your screen is wide enough (about
  1600 px), in TALL when it is about 1220 px, and in FM-1 otherwise. Once you pick a MODE, every new window follows it.

**Click the Tessera mark** at the top left for the menu:

| Row | What it does |
|---|---|
| **SKIN** | **NIGHT** (dark) or **DAY** (light). The sun and moon switch in the header does the same. DAY also sets the screen's GROUND to LIGHT, and leaving DAY sets it back (MENU > GROUND can change it again). |
| **INK** | The screen's ink: nine single colours, then MOSAIC, SUNSET, OCEAN and NEON, which colour each track. Hover a swatch for its name. |
| **MODE** | FM-1, or EXPANDED as WIDE (1500 x 624) or TALL (1120 x 760, for a squarer monitor). |
| **SIZE** | The window at 75, 100, 150 or 200% (EXPANDED: 75, 100, 125 or 150%). |
| **FM-1 USB** | Lets an FM-1 on USB play this Cosmati: [see below](#playing-it-from-an-fm-1-and-a-midi-keyboard). |
| **KEYS** | Whether the computer keyboard plays Cosmati when its window has focus. OFF leaves every key to the DAW. |
| **HOVER HELP** | ON shows a value's help text under the screen when the mouse rests on it. |
| **LISTEN** and **SPLIT** | A MIDI channel whose notes steer Cosmati ([below](#a-midi-keyboard-that-steers-the-piece-listen)). |
| **TRACK** | The selected track's COPY, PASTE ONTO, PASTE SOUND ONTO, MOVE UP and MOVE DOWN. |
| **OUTPUTS** | Track outputs as STEREO or MONO pairs ([below](#track-outputs-and-midi-out)). |
| **SAMPLES** | **BROWSE** the sample folder (Ctrl+Shift+B), **EMBED** the drum samples' audio in the DAW project, and the sample **FOLDER...** ([Your own drum samples](#your-own-drum-samples)). |
| **ABOUT** | The plugin's version. |

Esc or a click outside closes it. These are your settings, not the project's: Cosmati remembers the skin, ink, mode and
size for every new window, in any DAW, and a project opens in *your* skin and ink.

**Size.** Pick a SIZE, or **drag the window's corner** for any size from 75% up: a size you dragged to shows lit at the
left of the SIZE row. A HiDPI host's scale (say 125% or 175%) is used as it is. Until you pick one, the window opens no
wider than your screen less room for the DAW's frame, so a small laptop gets a window that fits.

**Crisp screens.** At a size between whole steps (125%, 150%, 175% ..) the screens, the FM-1's and TRACKS, keep every dot
of the 5x7 face the same size: each is drawn at the largest half step that fits (125%: as at 100%; 150% and 175%: as
at 150%), centred in its frame with black round it, while the rest of the window scales as before. With a menu or card
open over a screen it scales with the rest until the card shuts.

**The strip at the top** (EXPANDED, and GENERATE in both): GENERATE with its style, VAR and seed, then **A**, **MORPH**
and **B** (TALL: under KNOB 1-4), then the DAY / NIGHT switch. The **MIDI** lamp beside the mark lights when notes arrive from the DAW.

**The line under the screen** shows the page you are on and, for a few seconds, **toasts**: short notes about things
that happened, such as `LOADED STILL TIDE`, `PASTED T2 ONTO T6`, `CLIP SAVED: <name>`, `DICE: 3 VALUES`,
`SONG PUT BACK BY THE DAW`, `LISTEN: <style>` or `COPIED <value>`.

**The pattern row** (TESSERA's shell, the same line when no toast is showing): the selected track (**T1**), its pattern
(**P3**, or **P3>4** while P4 waits for the bar), then **|<** (P1), **<**, **>**, **>|** (P8) and **PLAY** (a square while
playing). The arrows change the track's pattern as its pattern keys do: at once when stopped, at the next bar when
playing; the playing pattern again undoes a waiting change. While a CHAIN runs they say STOP TO SWITCH.

**Under the keys:** **OPEN**, **SAVE**, **MIDI** (the clip button), PLAY, REC and the 1-4 / 5-8 switch (FM-1 mode only;
EXPANDED shows all eight tracks). **OCT+** over **OCT-** at the left of the keys moves them up or down by an octave, up to
three each way, and both together put them back. They light while the keys are shifted. **SHIFT**, **BACK**, **OK**
and **?** sit under the left knobs and stand for the FM-1's OCT- and OCT+ roles (see [the keyboard](#the-computer-keyboard)).

Cosmati stops moving only while the DAW isn't processing audio: if the window looks frozen, check the audio engine is on.

## Finding your way: sections, tabs and the page map

The FM-1 has a few group buttons with long lists of pages behind them. Cosmati has **nine section buttons**, each named
for what its pages do. Tessera's pages are the same ones, grouped. The top row is **the notes**, what plays, from the
smallest to the largest: HOME, then SCALE (the pitches), GEN (the patterns), SHAPE (the phrase) and PIECE (the whole
piece). The bottom row is **the sound**, how it sounds, in signal-flow order: SOUND (the voice), MOD (its modulation), FX
(the effects), MIX (the levels) and SETUP (the settings). Keys 1 to 9 go the same way.

| Key | Section | Pages |
|---|---|---|
| 0 | **HOME** | the tracks (again on HOME: 1-4, 5-8 in turn) |
| 1 | **SCALE** | SCALES, SCL, KEY, CHORD |
| 2 | **GEN** | the generator, NOTES, ARP, PATTERN, MOTION |
| 3 | **SHAPE** | EVOLVE, FORM, TWEAK, LENGTH, TIMING, ENERGY |
| 4 | **PIECE** | ENTRIES, CHAIN, PIECE, LANDSCAPE, PATTERNS, SONG |
| 5 | **SOUND** | PRESETS (the sound browser), the engine's own pages, then ENV |
| 6 | **MOD** | MODS, MATRIX, the LFOs, ORGANIC, STAGES |
| 7 | **FX** | the effects |
| 8 | **MIX** | MIXER, PERF |
| 9 | **SETUP** | SETTINGS (the MENU's list), TEMPO, SYSTEM, MIDI IN, MIDI OUT |

Then SAVE, PLAY and REC in the slim row underneath.

- **A press** opens the page you last used in that section. **Press again** to step to the next page; after the last
  it wraps to the first, as the FM-1's group buttons do. The section of the page on screen is lit.
- **The footer's tabs** list the section's own pages, so PIECE shows ENTRIES, CHAIN and PIECE, not a mixed list. Click
  a tab for that page, an arrow for the page just past it, or turn the **mouse wheel over the tabs**. The page's place
  (for instance `2/3`) is shown at the header's left.
- **Sideways scroll** (a trackpad swipe, a tilt wheel) steps the page too. It stops at the first and last page.
- **Right-click a section button** to latch the FM-1 button it stands for, so the FM-1's held gestures stay reachable:
  GLO + a key to mute, ARP + a knob for help, and so on.
- **SETUP** opens on SETTINGS, the old MENU: a list with SETUP's tabs under it. Press SETUP again or click a tab and
  the list closes and moves on to TEMPO. BACK goes HOME.
- Keys **1** to **9** are the sections, **0** is HOME, **-** is SAVE and **=** is REC.

**The page map.** Press **Ctrl+M** (Cmd+M on a Mac) for a card with every section's pages by name: GEN to SHAPE on the
first row, PIECE to SETUP on the second, the page you're on lit and the one under the mouse outlined. Click a page to
go there. Esc or a click outside closes it. It works while the section buttons are on, which is Cosmati's own look.

**The arrow keys** move without the mouse (click the window first):

- **Shift+Left / Right**: the previous or next section.
- **Up / Down**: the rows of a list, or SELECT when the page has none.
- **Shift+Up / Down**: the previous or next track.
- **Alt+Up / Down**: move the track ([working with tracks](#working-with-tracks)).
- **Left / Right**: ALGORITHM.

**Mouse back and forward** buttons are BACK and OK. **HOLD: MORE** under OK appears where the page has a sheet: hold
OK to open it. The buttons beside the knobs are named for what they open, with the FM-1's name small under it.

**Your first knobs.** The four columns of a page are KNOB 1 to 4. **SHIFT** (a click latches it) reaches the second set
on pages that have one. The knob labels on the panel follow the page and the SHIFT layer.

## Using the mouse

Hover over something you can use and it gets a thin outline, with its name and value in a box under the screen.

### Values

- **Drag** a value up and down, or **turn the wheel**, as you would turn its knob. **Double-click** puts it back to its default.
- **Shift** with a drag or the wheel turns it in **fine steps**: one detent every 32 px, one per wheel notch, and never sped up.
- **Click** a value whose values are words (an FX's TYPE, GEN's MODE, an LFO's WAVE, FORM, FOLLOW, VOICING ...) and its
  **whole list opens under it**, the word it has now lit. Click a word to set it, or use Up / Down (Left / Right: a
  column) and Enter; the wheel moves through the list; Esc or a click elsewhere closes it. A value with only two words
  (FREE / NOTE) still swaps on a click, and double-click still gives its default.
- **Ctrl-click** (Cmd-click on a Mac) a value to **type it**: a box opens under the screen. Names and numbers both work
  ("-6dB", "1/8", "saw", "440"); Enter sets, Esc closes.
- **Right-click** a value for its menu:

  | | |
  |---|---|
  | **HELP** | its help card (stays until you click) |
  | **DEFAULT** | the default value |
  | **COPY VALUE** and **PASTE VALUE** | paste works across parameters where the copied value fits |
  | **RANDOM** | a random value in its range |
  | **TYPE A VALUE** | the box above |
  | **LOCK** / **UNLOCK** | keeps DICE and MUTATE away from it (a padlock shows) |
  | **DICE THE PAGE**, **PUT BACK** | see [Trying things](#trying-things-dice-locks-a--b-and-morph) |

- Around each **knob ring** a short tick shows where the page's setting sits in its range. When a mod reaches that
  setting, a thin white arc runs from the tick to where the mods have it right now, and moves as they do.

### Lists, sheets and pictures

- **A list** (SCL, the MENU, a list that opens over a page): the wheel scrolls a row a notch, a click moves there,
  dragging up or down changes the row's value, a double-click moves there and presses OK.
- **Click away** with a list, sheet or help card open and it closes, as BACK would. A YES / NO question waits for you.
- **ABOUT and long help cards:** the wheel scrolls the text.
- **The tempo** in a header: drag it or turn the wheel, a BPM a step; double-click for 120. While a DAW plays Cosmati,
  the DAW sets the tempo.
- **Pictures are handles.** The envelopes, filter curves and chart pages are drawn so you can grab them: FM6's envelope
  corners (rates across, levels up and down), a filter's resonant peak (across for CUT, up and down for RES), the
  algorithm chart (click an operator, double-click for its pages), ATLAS's cross-hair, CONSTELLATION's ship and its
  top and bottom brackets (SIZE), MORPH's POS bar (click or drag it), and BOUNCE's ball.
- **Boxed values** (a choice, not a dial): a click steps to the next choice and round again.
- **Home:** click a track's column to select it, double-click to open its sounds. **PATTERNS** and **SONG**:
  click a cell, a letter or a block. **PERF**: click a MACRO's row and, when it drives nothing, a new mod from that macro is
  made in the first free slot (SOURCE MCRn, amount 25%, destination OFF) and MODS opens on it; if it already has one,
  MODS opens on that.

### Drag and drop

- **A sound onto a track** (EXPANDED): in the browser, press a sound and drag. Its name follows the mouse, the
  TRACKS row under it is framed (`INIT ORACLE > T6`), and letting go loads it onto that track. The selected track and the
  browser stay as they were.
- **A mod in MATRIX:** press a cell and drag it onto another. Letting go makes a mod from the first cell's track to the
  second's, in a free MODS slot, with that track's shortcut source (its LFO, unless FX + SELECT picked another) onto
  CUTOFF at 25%, and MODS opens on it so you set the real source and destination. BACK returns to MATRIX.
- **The MIDI clip out into the DAW:** press and drag the **MIDI** button under the keys 8 px or more and the clip
  goes as a `.mid` file onto a DAW track or a folder (Windows and macOS; on Linux a drag saves it as a click does). A
  plain click saves it in Documents/Tessera/MIDI. The clip is the notes played since PLAY while playing, or the first bars
  rendered when stopped.
- **Samples onto a drum track:** drop WAV or AIFF files, or a folder, on the window
  ([Your own drum samples](#your-own-drum-samples)).

### The sound browser

The sound browser (PRESETS) has a **list** on the left (ALL, FAVES, a category, an engine) and the **sounds** on
the right. Click a name to go there; double-click a sound to keep it (OK); BACK puts the track's old sound back.
To open it: **SOUND** (its first page), **Ctrl+B** (Cmd+B) for the selected track, **SOUNDS...** in a track's right-click
menu (HOME's column or a TRACKS row) for that track, or double-click a track's column on HOME. It is also in SAVE's
round, after USER and PROJECT.

- **Audition:** with the transport stopped, a sound you pick (a click, the wheel, or turning LIST or SOUND) plays a
  short phrase on its track so you hear it: root, fifth, octave, root (a drum track plays kick, hat, snare, hat).
  Pressing PLAY, playing a key or loading another sound ends it. While playing, the pattern is what you hear.
- **FIND:** click the count at the top right ("177 SOUNDS") and type. Each key narrows the list to names containing the
  text; the header shows the text and the number of matches. Enter keeps the filter, Esc clears it.
- **Drag a sound** onto a TRACKS row, as above.

### Notes and the drum grid

See [Notes, steps and chords](#notes-steps-and-chords).

## The computer keyboard

Click the window first; keys reach Cosmati only while it has focus. Keys go by where they sit, so any layout works.

- **Z** to **'** and **Q** to **O**: the keys. **1** to **9**, **0**, **-**, **=**: the sections and HOME, SAVE, REC.
- **[** and **]**, or **Esc** and **Enter**: BACK and OK. **Page Up / Page Down**: OCT+ and OCT-. **Shift**: SHIFT, held
  while you hold it (a click on the SHIFT button latches it instead).
- **F1**: the help card of the value under the mouse. **Tab**: the 1-4 / 5-8 switch.
- **Space** (standalone): PLAY / STOP. **Ctrl+O** and **Ctrl+S** (Cmd on a Mac): OPEN and SAVE. In a DAW these stay the DAW's.
- **Ctrl+R**: DICE THE PAGE. **Ctrl+Shift+R**: MUTATE the selected track. **Ctrl+M**: the page map. **Ctrl+B**: the sound browser.
- **Ctrl+C**, **Ctrl+V**, **Ctrl+Shift+V**, **Alt+Up**, **Alt+Down**: copy, paste, paste the sound, move the track.
- Arrow keys: see [Finding your way](#finding-your-way-sections-tabs-and-the-page-map).
- **Naming** a project or preset: just type. Letters, digits, space and `- . _ / # +` go in; Backspace and Delete
  remove, Left / Right move the cursor, Enter is OK, Esc cancels. While NAME is open the keyboard types instead of playing.
- **Naming a track:** **RENAME...** in its right-click menu (or RENAME in the Ctrl+K palette), or double-click its name
  on TRACKS. NAME opens for it on the screen; type up to 8 characters and press Enter. The name is saved with the project
  and shows on TRACKS, HOME and the track's output in the DAW.

With **Ctrl** or **Alt** held, other keys go to the DAW, and to leave every key to the DAW, set **KEYS** to OFF in the menu.

**Key labels.** Where a page gives the keys a job of their own, each key shows it in a tiny label, and hovering says it
in full: MIXER, PERF, LANDSCAPE and GLO held (M1..M8 mute, S1..S8 solo, then ALL, HOLD, FILL, TAP), SEL held (the key
sets the ROOT), SEQ held (PATTERN 1..8), the DRUM grid, AWAKE's steps, CHORD USER and ATLAS's PART 4 with SHIFT held,
a USER scale (each note IN or out) and NAME.

**The scale on the keys.** Where the keys play the selected track's notes, keys that give no new note in the track's
scale fade (silent keys, keys out of the scale, keys that snap to the note below), keys on the **root** carry a dot, and
a CHORD track's current chord is named above OCT+ ("Am7"). It follows QUANTIZE, TRANSPOSE and the octave.

**Button combos with the mouse.** Right-click a button or key (Ctrl-click on a Mac) to latch it: it stays held while
you click the second one, so GLO + a key works with one mouse. Click it again or press Esc to let go.

## Making a piece

Everything that decides what a track plays is in **GEN**: pick a generator, set its knobs, and a pattern appears. The
[generators](MANUAL.md#the-generators) are the same as on the FM-1, and so are [the GEN layer](MANUAL.md#the-gen-layer),
[EVOLVE](MANUAL.md#evolve), [FORM](MANUAL.md#form) and [TWEAK](MANUAL.md#tweak). Cosmati adds three things:

- **GENERATE** makes a whole piece in one press ([Getting started](#getting-started)). Its styles include **WILD**.
- **Seeds replay**: the same seed and style make the same piece, so a piece you like can be made again.
- **LISTEN** lets a MIDI keyboard steer it ([below](#a-midi-keyboard-that-steers-the-piece-listen)).

**SHAPE** holds what turns a pattern into music over time: EVOLVE, FORM, TWEAK, LENGTH, TIMING (swing, humanise) and
ENERGY (how busy the piece is, and the tracks coming in and out). See their chapters in the [manual](MANUAL.md).

## The sounds

**SOUND** shows the selected track's engine pages and then ENV. The engines, FM6 (the six-operator FM synth),
the subtractive and sampled ones, drums and ORACLE, are the manual's [Sounds](MANUAL.md#sounds). Cosmati also has
[engines the FM-1 can't fit](#sounds-only-the-plugin-has).

- **Pick a sound** in the browser (SOUND's first page, **Ctrl+B**, or SOUNDS... in a track's right-click menu), with audition, FIND and drag onto a track ([above](#the-sound-browser)).
- **Right-click a track** for MUTATE, which nudges its sound a little ([Trying things](#trying-things-dice-locks-a--b-and-morph)).
- **FM6's** STORE page is the last of its EDIT pages, after VOICE.
- The **ENV** and filter pages are drawn so the picture is the control ([Pictures are handles](#lists-sheets-and-pictures)).

## Your own drum samples

A DRUM track's **KIT** has a fourth choice after 808, 909 and SID: **USER**, eight pads, one on each lane (KICK, SNARE,
CLAP, HAT C, HAT O, TOM, RIM, BELL). The grid, accents, ATLAS and its genre banks, FLOURISH, mutes and the MIDI drum
notes all play them. A pad with no sample (EMPTY) plays the 808's lane, so a half-filled kit still grooves.

- **Load samples by dropping them** on the window (WAV or AIFF):
  - **one file on a lane** of the GRID page: that lane's pad;
  - **one file anywhere else** (the screen, or a TRACKS row in EXPANDED): that track, on the lane its file name names
    (kick, snare, hat ..), else KICK;
  - **several files or a folder:** a kit, each file to the lane its name names (kick/bd, snare/sd, clap/cp, closed/chh,
    open/ohh, tom, rim/rs/stick, bell/cb/perc). A track that wasn't DRUM becomes DRUM with KIT USER.
- **Layers (up to four files a pad):** in a kit folder, every file whose name says the same lane goes to that pad, in
  name order: `kick_1.wav` to `kick_4.wav` give KICK four layers (name them 1 to 4, softest first). The pad's card then
  has **LAYERS**: **VELOCITY** (soft hits play the first, hard hits the last, in equal steps of velocity) or **CYCLE** (each
  hit the next, in order, round and round). One file dropped on a pad replaces all its layers.
- **A pad's card:** right-click a lane's name (left of the cells) on the GRID: TUNE (-24 to +24), LEVEL, DECAY (END at
  127), START (into the sample), VELOCITY (how much the hit's velocity sets the level), CHOKE (OFF, A or B: a hit cuts its
  group's other pads; the hats start in A) and REVERSE. OK sets them, CANCEL drops them. The title names the sample,
  EMPTY, or MISSING with the file it wants.
- **UNDO SAMPLES** at the end of the track's right-click menu puts its sound and pads back as before the last drop (one
  step; a track paste or move clears it).
- **Saved with the project:** each pad's settings and where its file is. Opening a project finds the files again: the
  path itself, then the **sample folder** (Documents/Cosmati/Samples unless you pick another), then a file of the same
  name and size anywhere in it. A toast says how many loaded or which are missing.
- **In the DAW project** the pads' audio is kept too (up to 32 MB; over that, the paths only), so a song opens complete
  on another computer.
- **SAVE** also copies the samples into a folder beside the project, `MYSONG.samples`, so the two can be zipped and sent;
  OPEN looks there as well.
- **The SAMPLES browser** (**Ctrl+Shift+B**, **SAMPLES > BROWSE** in the menu, or SAMPLE BROWSER in Ctrl+K): the sample
  folder's kits (its folders with WAV or AIFF files in them, also inside folders of folders) and then its loose files.
  The arrows or a click on a file play it to you (over the music, quieter); **Enter** or a double-click loads it onto the
  selected track, on the lane the right column says (its name's lane, else KICK), and the browser stays open for the next.
  A kit opens with **Right** or Enter: **LOAD THE KIT ONTO T..** loads the whole folder as a dropped one; **Left** or
  Backspace goes back. Type to find a sample anywhere in the folder (every word you type, in its name). Esc closes it.
- **SAMPLES** in the menu: **BROWSE** (the browser), **EMBED** (keep the audio in the DAW project, on by default) and
  **FOLDER...** (the sample folder).
- **FIND MISSING...** at the end of a track's right-click menu, when its pads' files weren't found: pick a folder to look in.

- **KIT FROM** (a DRUM track's SOUND sheet: hold OK on a SOUND page): **OWN**, or **T1 to T8**, another DRUM
  track whose kit plays this track's hits: its sounds or samples, chokes, level and FX. Give one kit several tracks,
  each with its own generator (a EUCLID on the kick, another on the hats, ATLAS on the rest): a polyrhythm drum
  machine on one kit, with the hats still choking across tracks. Each track's own MUTE, SOLO and ENTRIES still act on its
  hits; the kit's track mutes only its own. Copying, pasting and moving tracks keep the link pointing at the same kit.

The FM-1 has no KIT USER or KIT FROM: a project with them opens there and plays the 909, each track its own kit.

## Notes, steps and chords

**NOTES** (a STEP track) is a piano roll. All of it is mouse-first:

- **Click a step** to put a note there, at the pitch under the mouse (in key when the track quantises). Click the same
  step at another height, above its notes or lower down in its bar, for a **chord** (up to 4 notes); chord notes are
  drawn at their own pitch, so each can be picked. A MONO voice keeps one note: a click replaces it.
- **Double-click** a note for a **chord in key** on it: its 3rd and 5th in the track's scale. Double-click again to add
  the 7th, and once more to go back to the one note. Double-click an empty step for a note and its triad at once.
- **Drag up or down** on a note to re-pitch it (it steps over the chord's other notes); **Shift-drag** moves the whole chord.
- **Paint:** drag across empty steps to draw a run of notes at the mouse's pitch. Start the drag on a note or chord and
  it paints **copies** of it onto the empty steps it crosses. One stroke is one undo step.
- **Right-drag** across steps **erases** the notes it crosses, ties included; **right-drag** up or down on a note sets
  its **velocity**, four to a detent (as Alt-drag).
- **Alt-drag** across a note sets its **length** (it grows over empty steps only); **Alt-drag** up or down sets its
  **velocity**, four to a detent.
- **Right-click** a note removes it (a chord's tick: that note); right-click **above** a step's notes clears the whole
  step. The wheel on a note moves it too.
- **While the mouse is over the steps** the rows stay put (a place is the same pitch click after click), and the line
  under them says what a click there does: `STEP 3 +G5` adds G5, `STEP 3: E5` picks that note.
- **The drum grid** (a DRUM track's NOTES): click toggles a hit, right-click clears it, a drag across a lane paints
  hits, a right-drag erases them, and dragging up or down on a hit, or the wheel, accents it. An accent is a hit's only
  dynamics in the grid.

**CHORD tracks.** With PROG set to USER, each chord card on GEN is yours to edit with the mouse: drag a card, or use the
wheel, to move that chord's root a scale degree; click the **+** card after the last to add one (up to 8); right-click a
card to remove it (one always stays). Each card has a **quality** (AUTO, maj, min, 7, sus and so on): click the card's
quality to come round to the next, back to AUTO. The quality plays wherever the chord is built, and its name shows on
the card. These are saved in the project, in a part older firmware and the FM-1 skip (they open there with every USER
chord on AUTO). [Harmony](MANUAL.md#harmony-one-key-chord-and-qnt-chrd) explains CHORD and QNT CHRD.

**CHORD MOVE BY NOTES.** On a CHORD track's GEN sheet, **Move by** has one more choice in Cosmati, **NOTES**: on the
strikes **Move when** picks, each of the chord's notes moves by its own amount. Four more rows appear: **Note 1** (the
lowest) to **Note 4** (and any note above it), each -12 to 12, and **Notes in**: **ST** (semitones) or **DEG** (steps of
the track's scale, so the moved notes stay in key). 0 0 +2 -1 in DEG, with Move when LAST, lifts the third note two
degrees and drops the top one a degree on the bar's last strike. Pick NOTES, then open the sheet again for the four rows.
On the FM-1 such a chord moves +1 ST.

**A generator's lane and range.** On a generator track, hold **OCT+** on GEN (or right-click it) for the GEN sheet,
which in Cosmati has two more rows:

- **Drum lane** (a DRUM track only): **ALL** lets the generator's pitches pick the drums, as on the FM-1 (kick, snare,
  hats as the notes fall). **BD**, **SD**, **CP**, **CH**, **OH**, **TM**, **RS** or **CB** puts every hit on that one
  drum, so TURING, EUCLID, MARKOV and the rest give only the rhythm and the accents. Its MIDI out is that drum's note too.
- **Note range**: **1**, **2** or **3 OCT** keeps the notes inside that many octaves from the generator's home note
  (C2 for TURING and MARKOV, C3 for the others), folding the rest in by octaves, so they stay in key and on their beats.
  It works on every generator but ATLAS and CHORD, on top of its own SPAN where it has one. **OFF** plays them as the
  generator gives them.

Both are saved in the project, in a part the FM-1 skips: it plays such a track with ALL and OFF.

## Modulation

**MOD** holds the 32 mods (the FM-1 has 16), the MATRIX, the LFOs and ORGANIC; the [manual's MODS chapter](MANUAL.md#mods-the-modulation-cords)
explains sources and destinations. In Cosmati:

- **MODS:** the wheel scrolls the 32 mods; click one to pick it, drag up or down to change its amount, double-click for
  its type (+-, +, GATE, HOLD). Click a mod's source or destination for its list; it stays open until you click one.
- **32 mods.** M1 AMT to M16 AMT still reach mods 1 to 16 only. Mods 17 to 32 are saved with the project; the FM-1 opens
  it and plays the first 16.
- **Four MIX buses.** Besides BUS A and B, Cosmati has **BUS C** and **BUS D**, as destinations and as sources, each with
  its own MODE (SUM, MAX, MIN, DIFF) and LAG on MODS' sheet (hold OCT+ on MODS). The FM-1 opens a project that uses them
  and leaves the mods into and out of BUS C and D out.
- **SIDE** (last in the sources): the level of whatever plays into Cosmati's **Sidechain** input, 0 to 1. It rises
  at once and falls over about 150 ms, so a kick into the sidechain and SIDE onto a pad's LEVEL at a negative amount
  ducks the pad on every kick; onto CUTOFF, a vocal opens a filter. Nothing on the input: SIDE stays at 0. The FM-1
  opens such a project and leaves the SIDE mods out ([below](#sidechain)).
- **HIT** (after BUILD, before STAGES): a short gate on each hit in the sidechain input, a drum, a contact mic, a clap.
  Onto a track's **CLOCK**, each hit steps the track's generator: tap a table and a TURING or ATLAS track plays along.
  It ignores a steady hiss and a held note (one hit at its start), and hits closer than 40 ms count once. Older
  Cosmati and the FM-1 open such a project without the HIT mods.
- **MATRIX:** click a cell to open its mod, or **drag one cell onto another** to make a mod ([above](#drag-and-drop)).
- **Live motion:** knob rings show the modulated value moving ([above](#values)); MATRIX cells move with their mods.
- **MPE:** each note keeps its own pressure and slide. On MODS, **AT** is each note's pressure and **SLIDE** (the
  plugin only) its slide, e.g. AT onto CUTOFF and SLIDE onto SHAPE. Use ROUT SEL, the plugin's default, so every channel
  plays the selected track. Each note also bends by its own channel's bend (48 semitones, as MPE controllers expect);
  FM6 is the exception: it bends a whole track by its own range.
- **SLOPE** (the plugin and Andamento): each track's LFO can be a function generator, in the spirit of Mutable
  Instruments' Tides and Mannequins' Just Friends. On the LFO page:
  - **WAVE SLOPE, EXP or LOG** is a rise and a fall, straight or curved. **PHS** becomes **SKEW**, where the top is:
    0 shoots straight up and falls slowly (a decay), 64 is a triangle, 127 rises slowly and drops.
  - **TRIG ONCE** starts the LFO with each phrase, as NOTE does, runs one cycle and holds at its end: an envelope you
    can shape and sync. **EOC** fires once, at its end.
  - On MODS, **LFO RST** starts a track's LFO again when a mod rises past half. A gate (EOC, IN, GATE, a STEP track)
    fires a slope; a track's EOC onto another's LFO RST starts one slope as another ends.
  - Two more sources follow a track's LFO: **LFO 90**, its wave a quarter cycle on, and **LFO X2**, at twice its rate
    and locked to it.

  On the FM-1 a SLOPE wave plays as TRI and ONCE as NOTE; mods with LFO RST, LFO 90 or LFO X2 are left out. See the
  recipe [A swell while the drums are out](RECIPES.md#a-swell-while-the-drums-are-out-slope-cosmati).

## The long form: PIECE, ENTRIES and the song

**PIECE** holds the shape over minutes: ENTRIES (which tracks play where), CHAIN (one form for the project), PIECE
(a length and a shape), LANDSCAPE, PATTERNS and SONG. The ideas are in the manual's
[PIECE](MANUAL.md#piece-a-length-and-a-shape) chapters; here is what the mouse adds.

- **PATTERNS:** click a cell to queue that pattern on its track; click a track's number to select it.
- **SONG:** click a section's letter to pick it, or a block to pick its section and track.
- **ENTRIES grid.** The ENTRIES page shows all 8 tracks (1-4 left, 5-8 right), each with a cell for the FORM's letters
  A, B and C, heads under them, and the letter playing bright. A cell is:

  | Cell | Meaning |
  |---|---|
  | the letter (**AUTO**) | ENTRIES decides, as before |
  | filled (**IN**) | always plays there |
  | empty box (**OUT**) | never plays there |
  | half filled (**FADE**) | plays there, fading in over the section's first phrase (when it was out) and out over the last |

  A click cycles AUTO, IN, OUT, FADE (quick clicks each step on); a right-click sets AUTO. Click a letter's head to set
  the whole column, right-click it to clear the column. OUT beats ANCHOR; hand mutes still win; one track always
  plays. The grid also works with ENTRIES at 0, so you can arrange by hand. With FORM OFF, A's column holds for the whole
  piece. A track's number is dim while it is out and blinks before a change. With every cell AUTO the piece plays exactly
  as it did before. The grid is saved in the project (in a part the FM-1 skips: it opens there with plain ENTRIES).
- **PERF:** four MACROs; click a MACRO's row to open or make its mod ([above](#lists-sheets-and-pictures)). The **XY pad** at
  the right plays MACRO 1 across and MACRO 2 up: click to put the point there, drag to move both at once.

## Dub tools

Moves from dub, for any style. They are Cosmati's and the Daisy's (and Tessera MIDI's for the ENTRIES ones); the FM-1
opens such a project and plays it without them.

- **FLOURISH** (hold OK on TIMING for its sheet): a move at the end of every 2, 4 or 8 bars (**WHERE**). **WHAT**:
  **DOUBLE** (each note twice; drums roll), **DROP** (silent), **ECHO** (the notes thrown into the echo) or **OCTAVE** (an
  octave down for a bass, up for the rest; drums roll). **HEAT** 1 is the bar's last step, 2 its last two, 3 harder. It
  fires every time, so the piece replays the same from PLAY.
- **The skank chops:** a CHORD track's **HIT** has two more values: **DOUBLE**, a stab on each "and" and the 16th after
  it, and **BUBBLE**, an organ bubble on every 16th but the beat's. At 8 steps a bar both play OFFBEAT.
- **FOLLOW RHYTHM KICK** (TWEAK): the track plays only on the steps where an ATLAS source's kick played, so a bass locks
  to the kick drum.
- **The genre tools** (as in [Tessera MIDI](MIDI.md#genre-tools)): CHAIN's PHRASE goes to 32 and 64 bars; the grid head's
  menu and CHAIN's sheet have the genre FORMs (TECHNO, HOUSE, DUB TECHNO, DNB, BREAKS, GARAGE, ELECTRO, HIP-HOP) and the
  sheet their feel (tempo, GROOVE, SWING, ATLAS bank, MOVES style); BUILD into a section (a roll, the BUILD mod source, the
  kick or bass cut on its last bar); FOLLOW RHYTHM NOKICK and AFTER; and the KICK mod source, a pump from the ATLAS kicks.
  Also: an ATLAS track's Hat rolls (its GEN sheet), GROOVE SHUF16, 2STEP and JUNGLE with a Groove amount (TEMPO's
  sheet), and CHORD HIT STAB, dub techno's stabs. The MIDI ECHO's CC a repeat and LOUD have no page here (Tessera MIDI had them on its ECHO page until 2026-12-12); a project that has them keeps them.
- **STAGES** (MOD > STAGES, as in [Tessera MIDI](MIDI.md#stages-a-stepped-mod-source)): a stepped mod source of 3 to 8
  values, one stage EVERY 1/16 to 4 bars from PLAY, a stage turned below 0 SKIPped. Pick STAGES as a mod's source.
- **Part mutes per FORM letter:** right-click an ATLAS or drum track's cell in the ENTRIES grid for AUTO and each part
  (KICK, SNARE, HAT, PART 4, or a drum track's eight lanes), "(OUT)" when out there. A click takes a part out of that
  letter or back in: kick and snare out in B leaves the hat alone.
- **THROW ON EXITS** (right-click a letter's head in the ENTRIES grid, or ENTRIES' sheet): when ENTRIES cuts a track out
  on a phrase line, its last hit goes into the echo and rings on after the cut.
- **MOVES** (GLO, after ENTRIES): takes tracks out for single bars inside a phrase, per FORM letter: a 2-bar fake-out,
  the bass out the bar before the return. Each track is a row with the phrase's bars across; click a row to pick the
  track and a bar to take it out or back in. **MOVES** (how many bars, 0-100), **STYLE** (DUB, TECHNO, HOUSE, HIP-HOP,
  DNB) and **DRAW** (turn right to draw them from the seeds, left to undo) write them for you by each track's role. An
  ANCHOR is never cut, and every bar keeps something playing.
- **SPRING**, **SPLASH** and the dub sirens: see [Spring and the dub sirens](#spring-and-the-dub-sirens).
- **PITCH ECHO** and **REVERSE**: see [Pitch echo and reverse echo](#pitch-echo-and-reverse-echo).
- **RING** and **CRUSH**: see [Ring and crush](#ring-and-crush).

## From Tessera MIDI

These came over from Tessera MIDI, the FM-1's sequencer-only firmware, and work the same in Cosmati and on the Daisy.
[MIDI.md](MIDI.md) explains each one at length.

- **SCENES FOLLOW** (SCENES, knob 4): XFADE moves itself. **ARC** follows the PIECE shape, **FORM** gives each FORM letter
  its own place between A and B, **1 BAR** to **8 BAR** glide there over that many bars. OFF: XFADE stays where you put it.
- **SECTION, PHRASE and PIECE** as mod sources (MODS, last in the list): where the FORM is (A, B, C), how far into the
  phrase, and how far into the piece.
- **Roll the form** (PIECE, OCT+ held or right-click): draws new CHAIN, ENTRIES, PIECE and ENERGY settings in their
  ranges and leaves the tracks alone; **Undo** puts the last ones back. CHAIN's sheet has the dub FORMs too.
- **TIMING SHAPE SWELL and FADE:** a ratchet's hits grow louder or softer.
- **A step's PRE and !PRE** (a step's Condition): plays when the track's last step with a condition of its own played,
  or when it did not. **Random note** (a step's sheet): one of the step's notes each time, or with one note one of the
  scale's above it.
- **GROOVE** (SEQ > TEMPO, knob 4): a 16-step feel over every track's sequenced notes, small delays and accents: LAID,
  DRAG, SHUF8, DILLA, SAMBA, SKANK, HUMAN, ACCNT. Live keys stay as played. Saved with the project.
- **ROLL:** hold **GLO + F5** (1/16) or **GLO + G5** (1/32) and the selected track's last step repeats until you let
  go; the track plays on underneath and comes back in place.
- **KEY TRNS** (SETUP > KEY TRNS): a keyboard on the IN channel transposes every track's sequenced notes but the drums
  and ATLAS by its distance from C4, until the next; its notes play nothing. NOW turns it by hand. **RUN** (KNOB 3)
  **HELD**: those tracks play only while you hold a key on IN, as a keyboard-run sequencer; they keep their place in
  time while silent, so they come back on the beat, and letting go of the last key ends their notes. The drums play
  on. Saved with the project.
- **CHORD START and RHYTHM** (a CHORD track's GEN sheet): how many chords into the progression the loop begins, and the
  chords' lengths (EVEN, 2-1-1, 1-1-2, 3-1, PUSH a beat early).
- **BREATH** (MOD > BREATH): a mod source that swells and falls unevenly, a breath each LEN (4 to 64 bars). IN is the share
  spent rising, HOLD the chance of a held top, DEPTH what scales it (FIXED, ENERGY, PIECE).
- **HITS and BUSY** (each track's last mod sources): HITS is a pump on that track's every note; BUSY is how much of the
  last bar it played.
- **Make room, Fill gaps, Keep out** (a generator's GEN sheet, not ATLAS): pick a track, and this one thins out as that one
  gets busy, plays only where it rests, or steps off notes that would clash with the one it holds (Keep out: not CHORD).
- **Relate** (ENTRIES' sheet): a track SWAPs with another (plays while that one is out) or goes in and out WITH it.
- **The arp's FROM AUTO:** held keys first; else, while playing, the track's own NOTES steps, then a CHORD track's chord,
  then the scale's root triad. New projects start on AUTO.
- **CONSTELLATION PLANET** (its GEN sheet): one sky in four has a planet coming round; caught, it plays a four-note figure.
- **EUCL lanes on ATLAS:** on an ATLAS track, a drum lane with EUCL (SEQ > LANE) plays its Euclidean hits on top of the
  groove.
- **LANDSCAPE** stays alive while stopped: the lantern flickers, stars twinkle, the reflections ripple.
- **Chords:** up to six notes, with 9TH, 11TH, 13TH, MIN9, DIM, AUG, M7B5 and 6/9; VOIC adds DROP2 and DROP3; **CHRD
  USER** plays the track's CHORD USER chords from the keys, one per scale degree. On STEPS, OCT- held sets each step's
  own chord type and inversion.
- **The arp:** more MODEs (SHUF, CONV, DIVG, THUMB, PINKY), OCT up to 8, **FAST** past 1/32 (10 to 60 notes a second),
  **ARP+** (OCT MODE, RESTART, FROM another track, LEN) and **ARP SEQ** (up to 16 steps of offsets, rests, ratchets,
  accents and gates). ARP SEQ with OCT- held, KNOB 3, is **INTERVAL**: OCT's repeats climb 1 to 11 semitones each in
  place of an octave (7: in fifths).
- **Drum lanes** (SEQ > LANE and LANE+, a DRUM track): each lane its own **LEN**, **DIV**, **EUCL** and **ROT**, **CHANCE**,
  **RATCH** and **COND**. All 0 plays the grid as before.
- **EXT, a track that only sends MIDI:** the last engine in the list. It makes no sound; its notes go out on the track's
  MIDI OUT channel for a DAW instrument or a hardware synth. GENERATE keeps an EXT track EXT. Its EDIT pages are Tessera
  MIDI's note FX and routing: **ECHO**, **FEEL** (strum, fixed velocity, humanise), **VELOCITY**, **PITCH** (double, fold
  into a range), **TIMING** (nudge later, strum curve), **CHANNELS** (spread over channels), **SPLIT**, **VEL LAYER**,
  **PROGRAM**, **PROG ABC** (a program per FORM letter) and **MODULAR** (accent and slide CCs, gate shape). Older Cosmati
  betas and the FM-1 can't open a project with an EXT track.
- **SCENES** (a page on every track): a crossfader between two mixes, A and B. A scene holds every track's LEVEL, PAN
  and sends, and the four MACROs; **XFADE** moves them all, and is a mod source too.

PRE, RANDOM, the planet, CHORD RHYTHM and SCENES FOLLOW are saved in parts older firmware and the FM-1 Synth skip:
there such steps play every pass, chords play EVEN, and the rest is off.

## Mixing and performing

**MIX** is MIXER and PERF.

- **MIXER** (FM-1 mode): drag or turn the wheel on a strip's level or pan (double-click: default, centre); click the word
  under a strip to mute it, right-click it (or double-click) to solo.
- **MIXER in EXPANDED** turns the TRACKS screen into an **8-strip mixer**, and the FM-1's screen into the selected
  track's **inspector**. Each strip has the track's number and role, a fader with a meter, the level in dB, PAN, its
  FX send or sends (one bar in CHAIN mode, three in SPLIT), **M** and **S**. Faders, sends and PAN take a drag or the wheel;
  double-click for the default; click a strip's head to select the track; M mutes, S latches a solo. The knobs turn the
  selected track's level, pan and first two sends.
- **Keys mute and solo all eight** while MIXER, PERF, LANDSCAPE or GLO is held:

  | Keys | Job |
  |---|---|
  | F#3 G#3 A#3 C#4 (black) | mute T1 to T4 |
  | F3 G3 A3 B3 (white, held) | solo T1 to T4 |
  | C4 D4 E4 F4 | ALL, HOLD, FILL, TAP |
  | F#4 G#4 A#4 C#5 (black) | mute T5 to T8 |
  | G4 A4 B4 C5 (white, held) | solo T5 to T8 |

- **TRACKS rows** (EXPANDED): each has a level meter at its left edge, and its role name flashes when a note starts.
  Click a row to select; double-click to open its EDIT page. **M** mutes (with MENU > MUTES on BAR or PHRASE it blinks
  until the mute happens); **S** solos and stays soloed until clicked again; the wheel on a level turns it. A solo isn't saved.
  Each row also shows its **GEN mode** (STEP dim, or TURN, EUCL, MRKV, ATLS, CHRD ..) and an **L**: LOCK, which keeps
  DICE and MUTATE away from the whole track (saved with the locks). **M**, **S** and **L** over the rows turn that one on
  for all eight tracks, or off when all are on already.
- **Track names** (EXPANDED): double-click a row's name (the role and engine's place, left of the MODE) to name the
  track: the FM-1's screen opens NAME, type up to 8 characters (letters, digits, space, - . _ / # +) and press Enter.
  An empty name means unnamed. The name shows on the row in place of the role and engine, and on HOME. Names are
  saved with the project, come with a track you copy, paste or move, and are the same in Tessera MIDI.
- **The tempo:** a DAW sets it while playing, and a TEMPO mod has no effect then.
- **LIGHTS OFF:** with MENU > LIGHTS at OFF, the keys' can-be-pressed blink on MIXER and PERF stays off.

## Working with tracks

Cosmati has **eight tracks**; the FM-1-size window works on four at a time (the 1-4 / 5-8 switch, Tab, or HOME pressed again on HOME, as in Tessera MIDI), EXPANDED shows all. The header shows which four: 1-4 or 5-8.
TWEAK's FOLLOW and HOLD and TWEAK 2's TO and WITH can name any of the eight.

**Copy, paste and move.** From MENU > TRACK, a track's right-click menu (on HOME's column or a TRACKS row), or the keys:

| | Key | Does |
|---|---|---|
| **COPY TRACK** | Ctrl+C | the track whole: sound, patterns, settings, mods onto it, timed notes and motion, chord qualities and ENTRIES cells, its drum lanes, arp and (an EXT track) routing |
| **PASTE TRACK** | Ctrl+V | replaces the track with the copy. It keeps its own MIDI OUT channel, and **pasted mods and references keep their track numbers** |
| **PASTE SOUND** | Ctrl+Shift+V | only the engine, sound settings and the FM6, ORACLE and DRUM patches |
| **MOVE UP / DOWN** | Alt+Up / Down | swaps with the neighbour and renumbers every reference to them: mods, FOLLOW, BRANCH, LOGIC, HOLD, SOURCE, QUAD LINK, SECTION PC, timed notes, motion |

The copy is shared by every Cosmati in the DAW, so a track copied in one pastes into another. Each paste or move is one
DAW undo step ("PASTE TRACK", "PASTE SOUND", "MOVE TRACK"), and a toast says what happened.

**A track's right-click menu** (HOME's column or a TRACKS row) has SOUNDS..., the copy, paste and move rows, MUTATE
and PUT BACK, **PROPERTIES...** and **RENAME...**. PROPERTIES... opens a card with LEVEL, PAN, MIDI OUT CHANNEL, VOICE
MODE and GENERATOR MODE, and under ADVANCED TRANSPOSE, PATTERN SWING, PATTERN LENGTH, PATTERN DIVISION and GLIDE. Up and
Down pick a row, Left and Right or the wheel change it, a change shows in amber, and OK (Enter) sets them all at once;
CANCEL (Esc) drops them.

## Trying things: dice, locks, A / B and MORPH

- **LOCK** a value (right-click it): a padlock shows, and DICE and MUTATE leave it alone.
- **DICE THE PAGE** (value menu or **Ctrl+R**): rolls the page's four columns around their defaults, up to 40% of each
  range either way. It never rolls MUTE, LEVEL, LENGTH or global settings. A toast says how many changed.
- **MUTATE** (a track's menu, or **Ctrl+Shift+R**): nudges that track's sound by up to 8% of each range: envelope,
  filter, pitch and shape depths, LFO rate and depths, detune, spread, ENGINE 1-8, FX 1's mix, rate and character, and FM6's
  operators.
- **PUT BACK** undoes the last DICE or MUTATE.
- **A / B** (EXPANDED's header): two whole-project snapshots. Click **A** or **B** to switch; you always edit the lit one,
  and it keeps your edits when you switch away. Clicking an empty slot copies the project into it (so A then B gives two
  equal copies to edit apart). **Right-click** (or Shift-click) stores the current project there. A recall is one DAW undo step.
- **MORPH** (once both are stored): drag the handle from A's end to B's end to blend **every setting** on every track and
  globally. Settings shown as words (waveforms, engines, modes) switch to B's at the halfway point; the notes and structure
  stay. While MORPH is in use neither A nor B is lit. A / B shows only in EXPANDED, but the snapshots are kept either way.

**Saved with the DAW song:** locks (state tail `TLCK`) and A / B (`TSNP`), each only once used. A song saved with locks or
A / B stored **won't load in an older plugin build**. Neither is in a `.tsp`.

## In the DAW

### Transport and tempo

- **PLAY** starts every track where it would be if the song had played from the DAW's zero: starting at bar 9 sounds like
  eight bars have passed.
- **The DAW's tempo** drives the clock, changes included; the BPM shown is the DAW's, rounded. The MIDI page reads **DAW**
  where the FM-1 reads INT, **CLK** stays INT and CLOCK OUT off.
- **A loop or a jump** moves Cosmati to that point. **STOP** stops it.

### Program Change steers the piece

A Program Change from a MIDI clip, on any channel:

| Program | Does |
|---|---|
| **0, 1, 2** | the CHAIN goes to section **A, B or C** at the next phrase line. Sent while stopped, the next PLAY starts on it |
| **8 to 15** | every track goes to pattern bank **1 to 8**, each when its pattern comes round (at once while stopped, not while a SONG runs) |

Other numbers do nothing, and nothing is saved: put the changes in a clip. To land on a phrase line, send the change
during the phrase before it.

### Automation

Almost every project setting is a DAW parameter, about 1,700 in all: **MASTER** and PERF's **MACRO 1 to 4** first, then each
track's settings (`T1 LEVEL`, `T3 TURING LENGTH`, grouped under *Track 1/Sound and sequence* and *Track 1/Generator*) and the
song's, under *Song*. Values read as the FM-1 shows them ("SAW", "1/16", "-6dB") and you can type them that way. When a
setting changes on the panel, by loading a project or by Cosmati itself, the DAW hears: MASTER and the MACROs at once, the
rest within a fraction of a second. Not parameters: the device's own settings (A4, MIDI routing) and the MOD cords; the DAW
project saves them.

### Track outputs and MIDI out

- **Track outputs:** besides the stereo mix, eight more outputs, TRACK 1 to TRACK 8, after each track's level and before pan
  and the bus effects. **MENU > OUTPUTS** picks **STEREO** or **MONO** pairs. In CLAP, hosts that switch layouts themselves
  see "Tracks stereo" and "Tracks mono"; VST3 and AU read the setting when loaded. Each output is named after its
  track, "T1 BASS" (the sound's kind) or the name you gave it; CLAP hosts that read port names follow the changes.
- **MIDI out:** every track's notes, each on its own channel (GLO > MIDI OUT; by default 1 to 8), so Tessera's generators
  can play other instruments. NOTES OUT starts at ALL in the plugin; MENU can set it to KEYS or OFF. Only notes go out. When
  the DAW stops or bypasses Cosmati, every note it left on gets its note-off. Not every DAW takes MIDI from an instrument.
- **MIDI clip:** the **MIDI** button under the keys saves, or drags out ([above](#drag-and-drop)), the clip.

### Sidechain

In a DAW, Cosmati's CLAP and VST3 have one audio input, **Sidechain** (stereo). Route a track into it as your DAW does
for a compressor's sidechain; its level is the mod source **SIDE** ([above](#modulation)). Cosmati doesn't hear the input
otherwise: nothing of it reaches the outputs. The standalone app and the AU have no sidechain input for now. On
Andamento, the Daisy's line in feeds SIDE.

### Several Cosmati

Up to **8 Cosmati** in one song, each wholly its own: project, transport, window and parameters. A ninth won't open.

### A MIDI keyboard that steers the piece (LISTEN)

**LISTEN** (menu) sets a MIDI channel (1 to 16, or OFF) whose notes steer Tessera instead of playing it. **SPLIT** (the row
under it) is the first note that sets the key (a C, 12 to 108, given as a note number since DAWs name octaves differently;
48 by default).

- From SPLIT up: what is held sets the key. One note sets the ROOT and keeps the scale; a chord sets its root, and a
  major or minor third above it turns the scale to its major or minor twin.
- Under SPLIT: a note **GENERATES**, with its velocity and pitch as the seed, so a clip that plays the same note makes the
  same piece each time. A white key picks the style (the octave under SPLIT gives styles 1 to 7, the one below 8 to 14, and
  so on); a black key uses the style the strip shows. A toast says `LISTEN: <style>`.

### Echoes on the beat

FX's **SYNC ECHO** repeats on a note value (1/32 to 1/1, triplets and dotted) at the DAW's tempo. The plugin's echo holds
about 3 s, so a 1/2 or a 1/1 rings as set; the FM-1's holds 371 ms.

Plain **ECHO**'s **TIME** goes on past the FM-1's 367 ms: the first half of the knob is the FM-1's 10 to 367 ms, the second
half carries on in 20 ms steps to 2.9 s, for long dub throws that don't follow the beat. On the FM-1 a longer TIME plays as
367 ms.

### Spring and the dub sirens

FX's **SPRING** (after SYNC ECHO) is a dub spring tank: REVERB's eight lines made shorter and run through a chain of
short allpasses first, so a hit comes back with a spring's metallic chirp and flutter. **SIZE** sets the springs'
length, **DECAY** how long they ring (about 1 to 3.5 s). It is Cosmati's and Andamento's: the FM-1, and Cosmati before
it, play a project's SPRING as SYNC ECHO.

**SPLASH**, at the end of the TYPE list, is the other spring: Soft Wax's, the splash of a snare thrown at a tank rather
than SPRING's twang. Two springs of unlike lengths feed each other, so the echoes soon run together, and a hit shakes
the tank as it goes in. **DRIVE** is how hard the hit slams it: low, a small clean splash; past the middle the hit
flattens and its splash stays up long after it. **DECAY** is how long it rings, about 0.6 to 5 s. It suits drums and
short stabs; a held chord comes through with no hiss. For a dub throw, put it on a send FX and lift one snare's send.
It is Cosmati's and Andamento's too: the FM-1 plays a project's SPLASH as SYNC ECHO, and an older Cosmati as the last
effect it has (CRUSH, in beta 18).

Three sounds are dub sirens, under FX in the browser: SID's **DUB SIREN** (a pulse wailing on a triangle LFO at 2 Hz)
and **PULL UP** (a saw rising on a saw LFO, from the bottom at each press), and PHASE's **WAIL SIREN** (a slower wail).
Each loads with the track's LFO on pitch, starting its sweep at each note, and puts SYNC ECHO in FX 1 and SPRING in
FX 2 where those slots are OFF (FX already set on the track are kept). Hold a key for the siren; let go and the echo
and spring carry it.

### Pitch echo and reverse echo

Two more echoes follow SPRING in FX's TYPE list. **PITCH ECHO** shifts each repeat by **PITCH**, -12 to +12 semitones
from the last, so a stab climbs or falls away over some six repeats (+7: in fifths, +12: in octaves). At 0 it is a plain
echo, a touch later. **REVERSE** plays the echo backwards, a **TIME** at a time, so a hit swells up into itself;
**REPEAT** feeds it back as ECHO's does. Both take ECHO's **TIME** (to 2.9 s; REVERSE at most half of it). They are
Cosmati's and Andamento's: the FM-1 and older Cosmati play them as SPRING or SYNC ECHO.

### Ring and crush

Two more come after REVERSE. **RING** is a ring modulator: it multiplies the track by a carrier, so a note turns into
two new pitches, the carrier above and below it, and the note itself drops out (a bell, a robot voice, a metallic
dub stab). **FREQ** sets the carrier, 20 Hz at 0 and an octave up every 16 steps, to about 4.8 kHz; low settings
give a tremolo, high ones clang. **SHAPE** turns the carrier from a sine (two clean sidebands) to a square (a buzzier,
richer ring). **CRUSH** is a bit and rate crusher: **HOLD** holds each sample for up to 64 samples (0: none), which
folds high images down into the sound, and **BITS** takes the 16 bits down to 2. Use MIX for how much. Neither one
takes any memory. They are Cosmati's and Andamento's: the FM-1 and older Cosmati play them as REVERSE or SYNC ECHO.
### Input: play your audio through a track

**FX > INPUT** (after FX SENDS) puts Cosmati's audio input into the selected track, ahead of its FX: you hear it
through the track's three inserts, its LEVEL and PAN, its sends to the FX bus, and it mutes with the track (ENTRIES
and MOVES included). **LEVEL** (KNOB 1) sets how loud (OFF: not at all); **FROM** (KNOB 2) takes both sides as one,
the left or the right. A guitar through SPRING and PITCH ECHO, a drum machine cut in and out by ENTRIES. The input
is the plugin's **sidechain** (CLAP and VST3: route a track's audio to it in your DAW; not in the standalone app or
AU yet); on Andamento it is the line in. The page shows the input's level, or NO INPUT when none has come.

New in the save: older firmware skips a project's INPUT (TSP_INPUT) and hears no input.

## Saving, and project files

**The DAW saves Cosmati with your song.** The saved state is the Tessera project (the same bytes SAVE > PROJECT writes on
the FM-1) plus MASTER, locks and A / B. Open the song again and everything comes back, each Cosmati with its own project. When
the DAW loads a preset, a toast names it, and when the DAW puts the song back (undo / redo) it says so.

**OPEN** and **SAVE**, under the keys:

- **OPEN** loads a `.tsp` project (from the editor, `demos/`, or another Cosmati) or an **FM-1 backup** (the `.json` from the
  backup page or the Hub): slots A to D go into the plugin's slots, then the music it was playing loads. On Windows and
  macOS you can also drop a file on the window.
- **SAVE** writes a `.tsp` under its name, ready for the FM-1's editor or another Cosmati. It offers
  **Documents/Tessera/Presets**: what you save there shows in the DAW's list of presets beside the demos (the VST3 and AU read
  the folder once, when the DAW first loads Cosmati, so a new file shows after the DAW restarts).
- **A `.tsp` from Cosmati opens on the FM-1.** Tracks 5 to 8, the ENTRIES grid and CHORD USER qualities are in parts the FM-1
  skips, so it plays the first four tracks with plain ENTRIES; tracks on the plugin-only sounds play a stand-in.
- **SAVE FOR FM-1** (right-click **SAVE**, or Ctrl+K and type it): pick which four tracks the FM-1 gets, in the order
  you want them as its tracks 1 to 4, then OK and a file name (it offers "NAME FM-1.tsp"). Every reference moves with
  them, as a MOVE UP / DOWN does: mods, FOLLOW, BRANCH and the rest point at the same tracks as before. The project you
  have open is not changed. Motion recorded on a track that comes from 5 to 8 stays behind (the FM-1 keeps motion for
  tracks 1 to 4 only).
- On Linux the file dialogs need `zenity` or `kdialog`.
- **The standalone app asks before quitting** with unsaved changes (Save, Don't Save, Cancel). Playing alone isn't a
  change, but EVOLVE and other layers that rewrite the music as it plays are. In a DAW the DAW keeps the song, so it
  never asks.

**MENU (HOME held)** is the FM-1's, less the rows for the device itself: KNOBS, LARGE VALUE, SCREEN OFF, PANEL GAMMA, CLOCK OUT,
the USB rows, SIM CONTROL and CALIBRATION.

## Playing it from an FM-1, and a MIDI keyboard

An FM-1 running Tessera 3.5.1 or later can play Cosmati from its own knobs, buttons and keys. Connect it by USB and turn on **FM-1
USB** (menu). When it answers, the menu says **FM-1 CONNECTED**.

- **Turn on SIM CONTROL** on the FM-1 so it plays only the plugin. FX and GLO together turn it off again.
- **Windows:** only one program can use the FM-1's MIDI port. Turn the FM-1 off in the DAW's MIDI settings and close the
  editor if it's open. Otherwise the menu says **PORT IN USE**.
- **macOS:** the DAW can keep the FM-1 on, but then its keys reach whatever track the DAW sends them to. Turning it off in the DAW is simplest.
- **Several Cosmati:** the FM-1 plays one at a time; the others say **IN ANOTHER TESSERA**.
- **NO FM-1 FOUND** means none is plugged in or its port has another name. **UPDATE THE FM-1** means it doesn't answer (3.5 or older).
- While an FM-1 plays the instance, its own buttons and groups stay, and the section buttons give way to them.

## Sounds only the plugin has

- **SID**: a whole MOS 6581 or 8580 chip per note, with 32 presets. **SID KIT** and **SID DIGI** are drums from one chip.
- **MACRO**: a macro-oscillator with many synthesis models.
- **PHASE**: phase distortion, two lines of bent-phase waves (saw, square, pulse, double sine, saw-pulse and three resonant
  ones), mixed or ring-modulated, with 33 presets of its own. EDIT 2's EG at SPLIT gives DCW 1, DCW 2, DCA 2 and pitch their
  own envelopes.

The Daisy build (Andamento) has them too. On the FM-1 a SID, MACRO or PHASE track plays FM6's INIT sound instead and a SID kit
plays the 909, so a project still opens and plays there.

**Effects at a higher rate.** The FM-1 runs its effects at a quarter of the sample rate and the reverb's tank at an
eighth, to fit its processor. Cosmati runs PHASER, WIDTH, FORMANT, SPIT and TAPE at the full rate, ECHO, SYNC ECHO and
ROOM at half, and REVERB, SPRING's tank and SPLASH at half: the same settings, with the highs kept and no grit folded in. The
times are the same; the tails come out brighter, and a long DECAY rings closer to its length. A project sounds a little
duller, as before, on the FM-1.

## CPU, and when something goes wrong

On average one Cosmati takes about 2% of one core of a 2.1 GHz desktop processor at 48 kHz; eight take about 20%, less where
the DAW spreads them over cores. There's no shared voice budget as on the FM-1: every track plays as many voices as its engine
has (FM6 16, most 8). If you hear clicks with several Cosmati, raise the audio buffer to 256.

| If | Then |
|---|---|
| The window looks frozen | The DAW's audio engine is off: the window moves only while audio is processed |
| The DAW's list shows Cosmati twice | Delete the old Tessera.clap, .vst3, .component and app from before beta 4 |
| macOS says "damaged" | The beta isn't signed yet: clear the download's quarantine ([install steps](PLUGIN.md#install)) |
| No sound on PLAY | A new project has empty patterns: press GENERATE or open a demo |
| An FM-1 doesn't connect | See [Playing it from an FM-1](#playing-it-from-an-fm-1-and-a-midi-keyboard) |
| A song won't open in an older Cosmati | It was saved with locks or A / B stored: update the plugin |

**Not there yet:** no standalone app on Linux; no Linux drag-out of the MIDI clip; not signed on macOS or Windows; EXPANDED
has no tall layout for square screens.

## Shortcut reference

The printable version of this table, with the mouse as well: the [Quick reference](docs/cheatsheet/cosmati-cheatsheet.pdf).

| Keys | Does |
|---|---|
| Z to ' and Q to O | play the keys |
| 1 to 9, 0, -, = | sections SCALE to SETUP (as on the panel), HOME, SAVE, REC |
| [ ] or Esc Enter | BACK, OK |
| Page Up / Down | OCT+, OCT- |
| Shift | SHIFT, while held |
| F1 | help for the value under the mouse |
| Tab | 1-4 / 5-8 |
| Space | PLAY / STOP (standalone) |
| Ctrl+O, Ctrl+S | OPEN, SAVE (standalone; the DAW's in a DAW) |
| Ctrl+M | the page map |
| Ctrl+B | the sound browser, on the selected track |
| Ctrl+R, Ctrl+Shift+R | DICE THE PAGE, MUTATE the track |
| Ctrl+C, Ctrl+V, Ctrl+Shift+V | copy, paste, paste sound |
| Alt+Up / Down | move the track |
| Shift+Left / Right | previous or next section |
| Up / Down | rows of a list, or SELECT |
| Shift+Up / Down | previous or next track |
| Left / Right | ALGORITHM |
| Ctrl-click a value | type it |
| Shift-drag a value | fine steps |
| Right-click | help and menus |
| Right-click a button or key | latch it |

On a Mac Ctrl is **Cmd** for the shortcuts above, except Ctrl-click, which stays the right-click.

## Where each page is explained

Cosmati's pages are the FM-1's. For what a page's knobs do, the manual's chapter:

| Section | Chapters |
|---|---|
| **GEN** | [The generators](MANUAL.md#the-generators), [the GEN layer](MANUAL.md#the-gen-layer), [SEQ](MANUAL.md#seq-the-mode-and-its-pages) |
| **SOUND** | [Sounds](MANUAL.md#sounds) |
| **MOD** | [MODS](MANUAL.md#mods-the-modulation-cords), [MATRIX](MANUAL.md#matrix), [ORGANIC](MANUAL.md#organic-tide-and-swarm) |
| **SHAPE** | [EVOLVE](MANUAL.md#evolve), [FORM](MANUAL.md#form), [TWEAK](MANUAL.md#tweak), [LENGTH](MANUAL.md#length), [TIMING](MANUAL.md#timing), [ENERGY](MANUAL.md#energy) |
| **PIECE, MIX** | [FORM, ENTRIES, CHAIN, PIECE, PERF, LANDSCAPE](MANUAL.md#form) |
| **SCALE** | [Harmony](MANUAL.md#harmony-one-key-chord-and-qnt-chrd) |
| **SETUP** | [Menu and settings](MANUAL.md#menu-and-settings) |
| Saving | [Saving and older projects](MANUAL.md#saving-and-older-projects) |
| Words | [Glossary](MANUAL.md#glossary), [what a knob does](MANUAL.md#what-a-knob-does) |

Also: [Recipes](RECIPES.md), [the plugin's install and download page](PLUGIN.md), and the
[simulator](https://rastapopolix.github.io/tessera/webapp/sim/).

*Cosmati is free software (GPL-3.0). Credits are in the [manual](MANUAL.md#credits).*
