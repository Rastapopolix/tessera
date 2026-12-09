<!-- Draft for the first Tessera MIDI release (was RELEASE_3.8.md, the joint release dropped 2026-12-03: Tessera Synth shipped as 3.7.7 and Tessera MIDI gets its own version numbers). Rename to docs/RELEASE_<version>.md when it is cut; the Tessera Synth parts below already shipped in 3.7.7. -->
**Tessera 3.8** follows [Tessera 3.7.6](https://github.com/Rastapopolix/tessera/releases/tag/v3.7.6) and comes in two builds: the standard one you know, and **Tessera MIDI**, a new build that turns the FM-1 into a sequencer for your other gear. Same version, same projects, one installer. Everything in the [3.7](https://github.com/Rastapopolix/tessera/releases/tag/v3.7) to [3.7.6](https://github.com/Rastapopolix/tessera/releases/tag/v3.7.6) notes still applies.

### 🎛️ Tessera MIDI
A second build for driving synths, drum machines and modulars. It makes no sound of its own: every track goes out over MIDI, on USB or through the USB host. In return it gets room for things the standard build has no space for. Choose **Tessera MIDI** in the installer; choose the standard build to go back. The manual has [a chapter on it](https://rastapopolix.github.io/tessera/manual/#tessera-midi).

* **8 tracks**, four at a time (PRESETS on HOME picks 1-4 or 5-8), **32 mods**, and **no voice limit**: chords of up to six notes on any track.
* **The 8-track features**: the ATLAS genre banks, GEN LANE and RANGE, CHORD USER qualities, chord chops, FOLLOW KICK, ENTRIES across 8 tracks with a grid you set by hand, DROP, and the LFO's SLOPE.
* **MIDI effects** on FX, per track: ECHO, FEEL (strum, fixed velocity, humanise), VELOCITY and PITCH ranges with a DOUBLE note, TIMING (NUDGE -20 to +20 ms, clock notes for MIDI-to-CV modules).
* **Routing**: CHANNELS sets the track's MIDI channel (KNOB 4) and spreads a polysynth's notes over several channels; ROUTE sends a track to one device, a SPLIT range or a velocity layer to their own channels; PROGRAM sends a Program Change at load and one for each FORM section.
* **The USB host**: up to four devices on a powered hub, each keeping its number by its ID (MIDI SETUP > DEVICES), with CLOCK TO, THRU (TRACK or RAW), a MIDI MONITOR and a LOOPBACK timing check.
* **For modulars**: monome crow over the USB host (four outputs as pitch, gates, triggers, envelopes, LFOs, clock; two inputs as CV, gate or clock), and FX > MODULAR (accent and slide as CCs, FINE tune, GATE as played, trigger or held).
* **CV in as notes**: CROW IN's NOTE T1 to T8 plays a pitch CV from a modular (Marbles, Teletype, a sequencer) as notes on a track, through its QUANT and chord, held by a gate on the other input or note by note. Older Tessera MIDI builds read the setting as OFF.
* **crow routing in one turn**: hold OCT- on CROW and turn KNOB 1 (SET) for 2 VOICE (pitch and gate from the selected track and the next), 2V ENV (pitch and envelope), 4 GATE or CLK RST (clocks and a reset). Turn back to -- to undo. It sets the outputs' ordinary settings, so any Tessera MIDI build plays the result.
* **A tuner, and crow outputs that tune themselves**: MIDI SETUP > TUNER shows the note, cents and Hz of an oscillator patched into crow's input 1. AUTO plays a PITCH output into that oscillator at three voltages, listens, and sets the output's TRIM and STRETCH so its notes land in tune, showing the cents off before and after. Saved with the project; older Tessera MIDI builds play those outputs untuned.
* **crow draws the envelope**: an ENV output is now crow's own envelope, shaped from the track's ATK, DEC, SUS and REL (crow 3 or later), smooth and with a line a note instead of a stream of values. PITCH's SLEW glides only between held notes: a note after a rest jumps.
* **Just Friends and W/ over crow's ii bus** (MIDI SETUP > CROW II): each track's notes to Just Friends' six voices or W/ synth's four, shared (chords included) or one voice a track, level from velocity. NOTES HELD lets a note sound until its note-off (JF on SUSTAIN); PLUCK sends no note-offs (JF on TRANSIENT). STOP and MIDI PANIC let every voice go.
* **JF UNI, W/ UNI and JF KIT** (CROW II, TO): JF UNI plays each note on all six Just Friends voices at once, W/ UNI on W/'s four; JF KIT turns JF into six drums (synth mode off): a drum track's lanes 1 to 6, or C3 to F3 on another track, trigger IDENTITY to 6N at the velocity. While a track is on JF KIT, the JF synth tracks send nothing.
* **Mods onto Just Friends and W/**: MODS can now go to JF RUN and to W/ synth's CURVE, RAMP, FM INDEX, FM ENV, LPG TIME and LPG SYMMETRY over crow's ii bus (-5 to 5 V), so ENERGY, an LFO or a macro moves the module's sound as well as its notes. **A project with one of these mods loses all its mods in a build without them** (older Tessera MIDI test builds, the standard build, Cosmati): its mods are refused together.
* **crow clock and reset follow the form**: a CLOCK output also divides by 1/2, a BAR and the triplets 1/4T, 1/8T and 1/16T, all on the bar lines. A RESET output fires at PLAY and, as its FROM says, at each new FORM section (SECT), each phrase line (PHRASE), when ENTRIES takes a track out or brings one in (ENTRY), or when a track's STEP pattern starts again (LOOP T1 to T8): a reset for a sequencer, a script trigger for Teletype. Older builds play the new divisions as 1/4 and fire such a RESET only at PLAY.
* **SCENES**: GLO > SCENES crossfades every track's HOME knobs, level, pan and CC envelopes between two of eight scenes; XFADE is also a mod source, a HOME knob and a MASTER KNOB choice.
* **MENU > MASTER KNOB** turns the master knob into a controller: ENERGY, a MACRO, SCENES' XFADE, or **USB VOL**, the level of a computer's or iPad's audio through the FM-1 (iPadOS and macOS give no volume control for it). It never jumps: it takes over once turned past the current value, and shows which way to turn until then.
* **Drum lanes**: each lane of a drum track (or any ATLAS track) with its own note, channel, NUDGE, length and Euclid, plus four extra pads. On ATLAS, a Euclidean lane plays on top of the groove.
* **ENV CC and LFO CC**: each track's envelope and LFO as CCs; MIXER's LEVEL and PAN go out as CC 7 and 10.
* **HOME** shows each track's notes where the waveform was; **MIDI PANIC**: hold STOP.
* **BIG SCREEN**: Tessera MIDI's screen big on a computer or tablet in pfkellogg's FM-1 Big Screen app, over the USB cable; nothing to turn on, and the notes always go out first.
* **A rare planet in CONSTELLATION** (GEN sheet, PLANET): one sky in four has a planet coming round at the same bars; caught, it plays its chord in the scale over four steps into the loop. Off by default; older Tessera MIDI builds open the project with no planet.
* **LANDSCAPE** lives on when stopped: the stars twinkle, the lantern flickers and the reflections ripple; while playing, the lantern flickers with the music.
* **CHORD START and RHYTHM** (the CHORD generator's GEN sheet): START begins the progression on another of its chords (POP from 2 is the anthem order vi IV I V); RHYTHM gives the chords their own lengths: 2-1-1, 1-1-2 and 3-1 in halves of BARS, or PUSH, each change a beat early.

### 🔊 Sound (standard build)
* **ORACLE doesn't click on a fast sub bass**: its amp envelope takes at least 2 ms to rise and about 3 ms to fall.
* **A voice taken by BUDGET fades over about 3 ms** instead of one block, so a low BUDGET no longer clicks on every note. Quiet tails end sooner while the voices are nearly all in use, and the FM-1 does less work when nothing is sounding.

### 🧭 Pages and screens
* **GLO's long-form pages go smallest to biggest**: ENTRIES, CHAIN, PIECE, then LANDSCAPE. LANDSCAPE's bridges always reach the land.
* **FM6's STORE page is last** of its EDIT pages, after VOICE.
* **MIXER and PERF follow MENU > LIGHTS**: at OFF their keys no longer blink.
* **GLO > SYSTEM shows CPU 1 CORE** when the second core has retired, so a crackle on a light load can be told apart.

### 📦 Installation
Open **[rastapopolix.github.io/tessera](https://rastapopolix.github.io/tessera/)** in Chrome or Edge, connect the FM-1 by USB, pick the build and press **Install**, then keep the tab open and the FM-1 connected until the install window says Done. The installer can also put the official M-VAVE firmware back. Or take one of the files from this release: `tessera-3.8.fwsc` (dual core) or `tessera-3.8-1core.fwsc`, and for Tessera MIDI `tessera-midi-3.8.fwsc` or `tessera-midi-3.8-1core.fwsc`.

### ⚠️ Good to know
* **Projects from 3.7.6 load and play the same** in both builds. A project saved in the standard 3.8 opens on 3.7.6.
* **Before you try Tessera MIDI, back up with the web editor.** It keeps big projects in the flash the user presets and FM6 voice banks used: once a big project is saved there, those presets are gone when you go back to the standard build. A project of more than about 38 KB opens only in Tessera MIDI.
* A Tessera MIDI project opens in the standard build and in Cosmati: tracks 5 to 8 are kept (Cosmati plays them), and its MIDI settings are kept for when it goes back. Settings added in the test builds after 3.7.7-tm12 (scenes' extra values, MODULAR) are skipped by older Tessera MIDI test builds. A chord RHYTHM is skipped too: older builds play those chords EVEN (START plays everywhere). So are the CROW II settings: older builds send nothing to Just Friends or W/.
* A very long project saved in slot C or D of Tessera MIDI, or user presets U33 to U64 in the standard build, can overwrite the official firmware's radio calibration. Tessera never uses it, but back on the official firmware its Bluetooth MIDI may not work as well.
* The identity is **FM-1_838** for both builds: M-UPGRADE 3.11 and later recognise it, and the web installer offers 3.8 as an update.
