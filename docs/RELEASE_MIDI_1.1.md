**Tessera MIDI 1.1** puts the Map under your fingers: GLO > MAP now edits the piece on the FM-1 itself, and plays it from any phrase. It also follows a clock that never sends START. Everything else is as in [Tessera MIDI 1.0](https://github.com/Rastapopolix/tessera/blob/HEAD/docs/RELEASE_MIDI_1.0.md), whose notes still apply. Everything here is in [the Tessera MIDI manual](https://rastapopolix.github.io/tessera/midi/#edit-on-the-map).

### 🗺️ Edit the piece on the FM-1
* **KNOB 1** moves the marker over the phrases, as before. **KNOB 2** picks a track, and **KNOB 3** sets its ENTRIES cell for the section at the marker: AUTO, IN, OUT or FADE. The map draws a line along the track's row wherever that section plays, so you see every place the change lands.
* **KNOB 4** sets how many times that place repeats (its REPEAT). **OCT- held, KNOB 4** sets the planned energy there, with the PIECE's SHAPE on USER (the nearest of its eight points).
* While the marker shows, **white keys 1 to 8** pick a track.
* The marker now sits at the start of its phrase, where the foot's time is. With the marker hidden, a knob's first turn only shows it.

### ▶️ Play from any phrase
* **OCT+ plays from the phrase at the marker**, stopped or playing. The CHAIN, ENTRIES and the piece's clock pick up where the map says they would be at that phrase.
* **Your other gear follows**: with CLOCK OUT on, the FM-1 sends Song Position and CONTINUE, so a drum machine or sequencer that follows Song Position goes to the same bar (up to bar 1023; from phrase 1 it sends START).
* The generators join at that bar: what they would have played on the way there isn't replayed, so the notes can differ from a play from the top. On an external clock the FM-1 says CLOCK IS EXT, and the other machine decides where to play from.

### ⏱️ A clock without START
* With **CLK** on USB or TRS, the outside clock's pulses now **set the tempo even if no START ever comes**: a host whose transport never stops, or a plugin loaded while the host is already playing ([#1404](https://github.com/Rastapopolix/tessera/issues/1404)). They still start nothing by themselves.
* **PLAY on the FM-1 follows those pulses**, locked to them, as it already followed a master that had sent STOP. A START, CONTINUE or STOP from the master works as before.

### 📦 Installation
Open **[the web installer](https://rastapopolix.github.io/tessera/webapp/installer/)** in Chrome or Edge, connect the FM-1 by USB, choose **Tessera MIDI** and press **Install**. Keep the tab open and the FM-1 connected until the install window says Done. You can also take `tessera-midi-1.1.fwsc` (dual core) or `tessera-midi-1.1-1core.fwsc` (for the few FM-1s that crash with it) from this release.

### ⚠️ Good to know
* **Projects are unchanged**: 1.1 adds no settings and saves projects as 1.0 does, so projects move freely between 1.0, 1.1 and Tessera Synth 3.7.x, as before.
* Everything under *Good to know* in [1.0's notes](https://github.com/Rastapopolix/tessera/blob/HEAD/docs/RELEASE_MIDI_1.0.md) still applies, above all: back up with the web editor before you switch builds.
* The identity is **FM-1_811**.
