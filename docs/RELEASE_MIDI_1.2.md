**Tessera MIDI 1.2** lets any track be a drum track, with no new song needed. It also makes the kick pump a single mod, and fixes a bass that plays around the kick. Everything else is as in [Tessera MIDI 1.1](https://github.com/Rastapopolix/tessera/blob/HEAD/docs/RELEASE_MIDI_1.1.md) and [1.0](https://github.com/Rastapopolix/tessera/blob/HEAD/docs/RELEASE_MIDI_1.0.md), whose notes still apply. Everything here is in [the Tessera MIDI manual](https://rastapopolix.github.io/tessera/midi/#drum-tracks-and-lanes).

### 🥁 Any track a drum track
* **MENU > MIDI SETUP > MIDI OUT, hold OCT+**: the sheet now has **Drums T1** to **T4** (PRESETS right first for T5 to T8). ON makes the track a drum track, with its 8 lanes, the LANE pages and, on channel AUTO, the DRUM channel. OFF makes it a note track again.
* Until now the only ways were track 4 of a new project or NEW SONG's DRUMS role.
* It works while playing: the track's notes let go first, so nothing hangs on your gear. Undo puts it back, and the pattern's steps stay as written.

### 🫀 The pump in one mod
* **KICK, HITS or BUSY straight onto a CC at a negative AMOUNT** now does what it says: the CC rests at 127 and falls as the source rises (on each kick or hit, or as the track gets busy). Before, it sent 0 all the time, and the pump needed a bus or MAKE BED.

### 🎸 A bass around the kick
* **FOLLOW RHYTHM NOKICK and AFTER** are on time in any track order. Before, the bass had to be on a higher track than the ATLAS track, or it heard each kick a step late.
* The bass now plays its own notes. Before, it took the drum hits' pitches.

### 📖 Recipes for drum machines and synths
* [Twelve new recipes](https://github.com/Rastapopolix/tessera/blob/HEAD/RECIPES.md#tessera-midi-drum-machines-and-synths) for gear that isn't crow: a drum machine and two synths from one hub, a steady shaker over a moving groove, a bass between the kicks, a pad that ducks on the kick, GROW on two synths, PC SEQ, SCENES that follow the piece, a techno track from the genre FORMs, and more.

### 📦 Installation
Open **[the web installer](https://rastapopolix.github.io/tessera/webapp/installer/)** in Chrome or Edge, connect the FM-1 by USB, choose **Tessera MIDI** and press **Install**. Keep the tab open and the FM-1 connected until the install window says Done. You can also take `tessera-midi-1.2.fwsc` (dual core) or `tessera-midi-1.2-1core.fwsc` (for the few FM-1s that crash with it) from this release.

### ⚠️ Good to know
* **Some projects sound different**: a bass on NOKICK or AFTER plays on time and with its own notes, and a mod from KICK, HITS or BUSY onto a CC at a negative AMOUNT now moves the CC instead of holding it at 0.
* **Projects are otherwise unchanged**: 1.2 adds no settings and no new save parts (a track's drum switch is its sound, which projects already keep), so projects move freely between 1.0, 1.1, 1.2 and Tessera Synth 3.7.x, as before.
* Everything under *Good to know* in [1.0's notes](https://github.com/Rastapopolix/tessera/blob/HEAD/docs/RELEASE_MIDI_1.0.md) still applies, above all: back up with the web editor before you switch builds.
* The identity is **FM-1_812**.
