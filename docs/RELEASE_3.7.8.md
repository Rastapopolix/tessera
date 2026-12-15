**Tessera Synth 3.7.8** follows [Tessera Synth 3.7.7](https://github.com/Rastapopolix/tessera/releases/tag/v3.7.7) with one fix: an outside MIDI clock that never sends a Start now sets the tempo. Nothing else changes. Everything in the [3.7](https://github.com/Rastapopolix/tessera/releases/tag/v3.7) to [3.7.7](https://github.com/Rastapopolix/tessera/releases/tag/v3.7.7) notes still applies.

### 🕰️ MIDI clock
* **An outside clock's pulses set the tempo even without a Start.** Some hosts never send one: a DAW whose transport never stops, or a plugin loaded while the host plays. With CLK on USB or TRS, the FM-1 used to ignore that input's pulses until a Start, Continue or Stop came, and kept playing at its own tempo. Now the pulses set the tempo on HOME as soon as they come, and they still start nothing on their own ([#1404](https://github.com/Rastapopolix/tessera/issues/1404)).
* **PLAY follows them.** Press PLAY on the FM-1 and it runs locked to those pulses, as it already did after a master's Stop. A single stray pulse can't take over PLAY: the clock counts only once it has measured a tempo.
* A Start, Continue or Stop from the clock works as before.
* Thanks to @zecarodil-debug for the report and the steps to reproduce it.

### 📦 Installation
Open **[rastapopolix.github.io/tessera](https://rastapopolix.github.io/tessera/)** in Chrome or Edge, connect the FM-1 by USB and press **Install**. Keep the tab open and the FM-1 connected until the install window says Done. The installer can also put the official M-VAVE firmware back. You can also take `tessera-3.7.8.fwsc` (dual core) or `tessera-3.7.8-1core.fwsc` from this release.

### ⚠️ Good to know
* **Projects and settings are the same as 3.7.7's,** both ways: no new settings or project parts.
* 3.7.8 is 3.7.7 with this one fix. The work since 3.7.7 (the map page, LANDSCAPE's calmer rain) comes with the next Tessera Synth release.
* The identity stays **FM-1_837**. M-UPGRADE 3.11 and later recognise it, and the web installer offers 3.7.8 as an update.
