**Tessera Synth 3.7.7** follows [Tessera 3.7.6](https://github.com/Rastapopolix/tessera/releases/tag/v3.7.6). The standard build now has a name of its own, **Tessera Synth**, next to the Tessera MIDI test build. This release brings fewer clicks when the voices run out and a calmer ORACLE sub bass. Everything in the [3.7](https://github.com/Rastapopolix/tessera/releases/tag/v3.7) to [3.7.6](https://github.com/Rastapopolix/tessera/releases/tag/v3.7.6) notes still applies.

### 🏷️ Tessera Synth
* **The standard build is now called Tessera Synth.** The boot screen reads TESSERA with SYNTH under it, and so does MENU > ABOUT. Nothing else changes: the same features, sounds and projects, and the same file names.
* **Tessera MIDI** is the other build. It makes no sound itself and drives your other gear over MIDI. It is still a test build, with its own version numbers from now on, so it may be ahead of Tessera Synth's. Pick it in the installer under Tessera MIDI if you'd like to try it.

### 🔊 Sound
* **Fewer clicks when the voices run out.** A voice that BUDGET has to take now fades over about 3 ms instead of 0.7 ms.
* **Quiet tails make room first.** While the voice pool is nearly full, release tails under -20 dB fade faster, so BUDGET frees a quiet voice before it has to take a loud one. This applies to the ADSR engines; FM6 and ORACLE keep their own envelopes.
* **ORACLE no longer clicks on a fast sub bass.** Its amp envelope takes at least 2 ms to rise and about 3 ms to fall.
* **Less CPU at idle.** When nothing is sounding, the FM-1 skips the output stage. The sound is the same.

### 🧭 Pages and screens
* **GLO's long-form pages go from smallest to biggest:** ENTRIES, CHAIN, PIECE, then LANDSCAPE. Before, the order was PIECE, CHAIN, ENTRIES. Only the page order has changed: projects and settings read the same.
* **FM6's STORE page now comes last** of its EDIT pages, after VOICE.
* **MIXER and PERF follow MENU > LIGHTS.** At OFF, their keys no longer blink to show what can be pressed. Mute, solo, FILL and HOLD still light, and holding GLO still shows the map.
* **GLO > SYSTEM shows CPU 1 CORE** when the FM-1's second core has stopped. It then renders on one core, with about half the room, until power-off. If you hear crackles on a light load, this tells you why. The screen reader says it too.
* Thanks in ABOUT > CREDITS to u/dreaminganimal and @jfworld.

### 📦 Installation
Open **[rastapopolix.github.io/tessera](https://rastapopolix.github.io/tessera/)** in Chrome or Edge, connect the FM-1 by USB and press **Install**. Keep the tab open and the FM-1 connected until the install window says Done. The installer can also put the official M-VAVE firmware back. You can also take `tessera-3.7.7.fwsc` (dual core) or `tessera-3.7.7-1core.fwsc` from this release.

### ⚠️ Good to know
* **Which projects open where:**
  * Projects from 3.7.6 load and play the same.
  * A project saved on 3.7.7 opens on 3.7.6. There are no new settings or project parts.
  * A Tessera MIDI project opens in Tessera Synth and in Cosmati (the plugin). Tessera Synth plays tracks 1 to 4 and keeps tracks 5 to 8 and the MIDI settings for when the project goes back to Tessera MIDI. Cosmati plays all 8 tracks.
  * A Tessera MIDI project of more than about 38 KB opens only in Tessera MIDI.
* **Before you try Tessera MIDI, back up with the web editor.** Tessera MIDI keeps big projects in the flash that the user presets and FM6 voice banks use. Once a big project is saved there, those presets are gone when you go back to Tessera Synth.
* **Don't lower BUDGET to cure clicks.** A small pool is full most of the time, so every new note has to take a voice. Lower BUDGET only to save CPU.
* Saving user presets U33 to U64 can overwrite the official firmware's radio calibration. Tessera never uses it, but if you go back to the official firmware, its Bluetooth MIDI may not work as well.
* The identity stays **FM-1_837**. M-UPGRADE 3.11 and later recognise it, and the web installer offers 3.7.7 as an update. The 3.7.7 beta is no longer offered: 3.7.7 is the release.
