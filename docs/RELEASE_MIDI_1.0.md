**Tessera MIDI 1.0** is the first stable release of Tessera MIDI, the build that turns the FM-1 into a sequencer for your other gear. It makes no sound of its own: every track goes out over MIDI, on USB or through the USB host, or as control voltage through a monome crow. The room the sounds took is spent on sequencing. It comes with a new way to compose: the whole piece on a map, in your browser.

It has its own version numbers, apart from [Tessera Synth](https://github.com/Rastapopolix/tessera/releases/latest)'s. Projects open in both. Everything here is in [the Tessera MIDI manual](https://rastapopolix.github.io/tessera/midi/).

### 🗺️ The Map
* **On the FM-1**: GLO > MAP draws the whole piece before you press PLAY: the sections, the planned energy, and every track coming in and going out, phrase by phrase. While it plays, the foot says what changes next.
* **In the web editor**: the new Map tab draws the same piece larger, with each track's role, a ruler of minutes and the next change in words.
* **Compose on it**: click a track inside a section to keep it in, take it out or fade it. Change the form, the phrase, the length and the entries beside the map, and draw the energy curve by dragging its points.
* **Hear it as you go**: the FM-1 takes each change at once and the map redraws. Undo and Redo step through your changes, Apply keeps them and Discard puts them all back. It works on an Android phone too.

### 🎛️ Eight tracks for your gear
* **8 tracks, 32 mods and no voice limit**: chords of up to six notes on any track. HOME shows four tracks at a time, or all eight with their names and devices.
* **MIDI effects on every track**: ECHO, STRUM, HUMAN, velocity and pitch ranges, a doubled note, and NUDGE from -20 to +20 ms.
* **Routing**: a track to one device or all, splits and velocity layers, a polysynth's voices spread over channels, and Program Changes by section or in turn (PC SEQ).
* **Drum lanes**: each lane with its own note, channel, length and Euclid, and device templates that load your drum machine's pads and name its controls.
* **SCENES**: a crossfader between eight scenes of knob values, by hand or following the form.

### 🔌 The USB host
* **Up to four devices** on a powered USB hub, each keeping its number wherever you plug it in. One device with its own power needs no hub.
* **Clock, thru, a MIDI monitor and a timing check**, a keyboard that transposes or runs the tracks, and clock pulses on the headphone jack.
* **Big Screen**: the FM-1's screen large on a computer or tablet in pfkellogg's FM-1 Big Screen app.

### 🐦 crow, Just Friends and W/
* **Four outputs** as pitch, gates, triggers, envelopes drawn by crow, LFOs, any mod, a clock in step with the bar, or resets on each section, phrase or entry. AUTO tunes a pitch output to your oscillator.
* **Two inputs** as mod sources, gates, a clock, or voltages played as notes in key.
* **Just Friends and W/ over the ii bus**, played as polysynths, one voice a track, in unison, or Just Friends as six drums. Mods move Just Friends' RUN and W/'s wave, FM and low-pass gate with no patch cable.

### 🌱 Generators and the long form
* **New generators**: CELLS, a row of cells that grows by a rule, and GROW, a plant whose branches are the melody. VEL AT GEN sends a generator's second part to another channel.
* **Tracks that listen**: Make room, Fill gaps and Keep out on every generator but ATLAS, and SWAP and WITH, which bring tracks in and out against each other.
* **Genre forms**: techno, house, dub techno, DnB, breaks, garage, electro and hip-hop, with their tempo and groove, 32 and 64-bar phrases, builds into a drop and a pump from the kick or any track.
* **Slow movement**: STAGES, a stepped voltage for the whole project, and BREATH, an uneven rise and fall, with MAKE BED to patch it to a pad.
* **Sets that run for hours**: END NEXT plays one saved project after another, and BOOT LAST starts with the one you used last.

### 🆕 If you were on the last test build (tm26)
* The Map tab in the web editor.
* LANDSCAPE's rain is calmer in busy music, and it leaves with the old shore when the form moves to a new section.
* The firmware is about 12 KB smaller, which leaves room for what comes next.

### 📦 Installation
Open **[the web installer](https://rastapopolix.github.io/tessera/webapp/installer/)** in Chrome or Edge, connect the FM-1 by USB, choose **Tessera MIDI** and press **Install**. Keep the tab open and the FM-1 connected until the install window says Done. To go back, choose Tessera Synth and install again. You can also take `tessera-midi-1.0.fwsc` (dual core) or `tessera-midi-1.0-1core.fwsc` (for the few FM-1s that crash with it) from this release.

### ⚠️ Good to know
* **Back up with the web editor first.** Tessera MIDI keeps big projects in the flash that Tessera Synth's user presets and FM6 voice banks use. Once a big project is saved there, those presets are gone when you go back.
* **Which projects open where**: projects from Tessera Synth 3.7.x and the test builds load. A Tessera MIDI project opens in Tessera Synth, which plays tracks 1 to 4 and keeps the rest for when it goes back. A project of more than about 38 KB opens only in Tessera MIDI.
* **Keep a copy before you open a project elsewhere.** A mod onto Just Friends or W/ makes Tessera Synth, Cosmati and older test builds drop all of that project's mods. The newer sources, such as KICK, BUILD, STAGES, BREATH and HITS, may stop an older test build from opening a project.
* **crow's envelopes and AUTO tuning need crow 3 or later.**
* A very long project in slot C or D can overwrite the official firmware's radio calibration. Tessera never uses it, but if you go back to the official firmware, its Bluetooth MIDI may not work as well.
* The identity is **FM-1_810**. The number is lower than Tessera Synth 3.7's FM-1_837 because Tessera MIDI counts its own versions.

Thanks to everyone who tried the test builds and wrote in, and to the makers whose ideas are in here: HijolGit (Anemoia), jaseknighter (Flora), pfkellogg (FM-1 Big Screen), Spektro (NGEN), and Pencil Research's midi.guide for the device library.
