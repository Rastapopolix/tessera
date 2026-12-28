# The Tessera MIDI manual

> [!WARNING]
> **Before you buy a USB hub: the FM-1 can't power your devices.** Its USB-C port was made for plugging into a
> computer, so when it hosts MIDI gear it puts no power on the cable. You need a **USB-C PD hub that does two things:
> it powers its ports from its own supply, and it passes power up to the FM-1 through its upstream port**, as it would
> charge a laptop. The FM-1 needs that power to find the devices. Many USB-C hubs made for laptops do only the second:
> they run their ports from the computer's power, so on the FM-1 the FM-1 charges but the ports stay dead and nothing
> shows up. A hub's box rarely says which kind it is, and a phone that charges from it proves nothing: the only sure
> test is the FM-1 itself.
>
> **Buy a hub known to work,** or from a shop that takes it back. To try one: plug in its power supply, the FM-1 into
> its upstream port (the one meant for a computer), USB HOST on, and a MIDI device into another port. The device should
> show up on the FM-1 within a few seconds. A device with its own power supply can plug straight into the FM-1, but some
> wait for 5 V from the host before they show up, even on batteries.
>
> **Hubs known to work:** Bonelk Vision USB-C to 6in1 Multiport Hub; Connectland AD-USB-C 9EN1-ALU (USB-C 9-in-1,
> 60 W PD); Belkin USB-C Multimedia Hub (F4U092). Found another one that works? Tell us on
> [GitHub](https://github.com/Rastapopolix/tessera/issues) and it goes on the list.

> **In short:** a second build of Tessera for driving other gear. It makes no sound of its own: every track goes out
> over MIDI (USB, or the USB host with up to four devices and crow). In return it has 8 tracks, 32 mods, no
> voice limit, MIDI effects, routing, scenes and the modular extras. Choose it in the installer; choose Tessera Synth
> (the standard build) to go back. It has its own version numbers; the projects open in both.

This manual describes **Tessera MIDI 1.2** ([what's new](docs/RELEASE_MIDI_1.2.md); the first stable release was
[1.0](docs/RELEASE_MIDI_1.0.md)). MENU > ABOUT shows the version on your FM-1.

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
- The MIDI effects, routing, scenes and drum lanes below, and **crow**: CV and gates out, CV in, and Just Friends and
  W/ played over crow's ii bus.
- **The Map**: the whole piece drawn before you play it, on the FM-1 and, larger, in the web editor, where you can
  also [compose it](#compose-on-the-map-in-the-web-editor).
- **More long form**: scenes that follow the piece, fades as CCs, the dub FORMs, a set of projects played one after
  another, three mod sources that know where the piece is, and a dice for the whole form (below).
- **Genre tools**: genre FORMs with their tempo and groove, 32- and 64-bar phrases, builds into a drop, a bass that
  plays around the kick and a KICK pump (below).

Not in Tessera MIDI: the sounds (FM6, ORACLE, TRIO, PHYS, DRUM), the effects and sends, PRESETS' sound browser, the
voice BUDGET, stems over USB, GENERATE, and SysEx sounds (DX7 voices and banks). The chapters about them in the
[Tessera Synth manual](MANUAL.md) carry a *Not in Tessera MIDI* note. USB audio still works (a computer or iPad plays through the FM-1), and so does the
AUDIO CLICK.

**New here?** [The video](https://rastapopolix.github.io/tessera/#map) shows it in seven minutes.

## First steps

1. **Back up**, then install. Connect the FM-1 directly by USB, open the
   [web editor](https://rastapopolix.github.io/tessera/webapp/editor-midi/) and save a full backup. Then open the
   [web installer](https://rastapopolix.github.io/tessera/webapp/installer/) in Chrome or Edge and choose **Tessera
   MIDI** (dual core; single core only for the few FM-1s that crash with it). To go back later, install the standard
   build the same way.
2. **Connect your gear.** A computer or a USB MIDI synth plugged straight in works at once. For hardware with a USB
   port of its own (a drum machine, a polysynth, crow), turn on **USB HOST** (Tessera MIDI asks at start when no
   computer is there) and plug them into a powered hub on the FM-1: up to four devices. A hub with its own power
   supply (PD) also powers and charges the FM-1 through the same cable. One device with its own power (batteries or
   its own supply) can also plug straight into the FM-1 with a USB-C to USB-C cable, USB HOST on, no hub: tried with
   an EP-40 and with a second FM-1 running another firmware as a USB MIDI device; some devices wait for 5 V from the
   host and need the hub anyway. A device powered by its USB port needs the powered hub, and **not every hub powers its
   ports** (above: test it with a phone). The picture under [MIDI SETUP](#midi-setup-devices-clock-and-thru) shows how it all connects.
3. **Give each track a channel.** Hold **HOME** for the menu, open **MIDI SETUP** and turn SELECT to **MIDI OUT**:
   it lists all 8 tracks with their channel and device, with a knob setting each track's channel. AUTO puts tracks
   1 to 8 on channels 1 to 8; set each track to its synth's channel, or OFF. A drum machine is often on 10, which
   AUTO doesn't reach, so set its track by hand.
4. **Play.** Pick a track with ALGORITHM, press PLAY, and give it a generator as on the standard build (SEQ > GEN,
   MODE TURING). Its notes go out on its channel; MIDI SETUP > **MONITOR** shows them going.
5. **Clock.** MIDI SETUP > **CLOCK**, CLK on: your gear follows Tessera's tempo, START and STOP included.
6. **A modular?** Plug in crow, then MIDI SETUP > **CROW**: output 1 to PITCH from T1, output 2 to GATE from T1, and
   track 1 plays your oscillator. With Just Friends or W/ on crow's ii bus, MIDI SETUP > **CROW II**, TO **JF** or
   **W/**: track 1 plays it, chords and all. See [crow, Just Friends and W/](#crow-just-friends-and-w).

Everything else (generators, FORM, ENTRIES, PIECE, ENERGY, harmony, MODS) works as the
[Tessera Synth manual](MANUAL.md) and [Getting started](GETTING_STARTED.md) describe.

## What changes on the panel

| Where | In Tessera MIDI |
|---|---|
| A track's name | On HOME, its MIDI channel (CH 3, or OFF) where the sound's name was, and what plays it (STEP, TURING ..) and POLY or MONO. Other pages' headers show no channel: the page number sits at the right |
| HOME's panel | Each shown track's latest note as a bar at its pitch (lit while it sounds), in place of the waveform |
| **EDIT** | **VOICE**: POLY or MONO, BEND (your synth's bend range, for microtonal scales) and PRIO |
| **ENV** | ENV (ATK DEC SUS REL, started by every note) and **ENV CC**: CC number, DEPTH, BASE, SMOOTH |
| **LFO** | **LFO CC** in place of LFO DEST: the LFO as a CC swinging around BASE |
| **FX** | The MIDI effects and routing, ten pages (below) |
| **MENU > MIDI SETUP** | DEVICES, MIDI OUT, MIDI IN, CLOCK, AUDIO CLK, THRU, KEY TRNS, MONITOR, LOOPBACK, CROW, CROW IN, CROW II, TUNER. OCT+ opens it, SELECT turns through them; it reopens on the page you used last |
| **MIXER** | LEVEL goes out as CC 7 and PAN as CC 10 when you move them |
| **GLO** | MIXER, PERF, **SCENES**, ENTRIES, MOVES, CHAIN, PIECE, **MAP**, LANDSCAPE |
| **SAVE** | PROJECT; hold SAVE to quick-save |
| PROJECT, KNOB 2 **BOOT** past D: **LAST** | Power-on loads the project you last saved or loaded (an empty slot, or SLOT on the template: a new project, as OFF). A slot's own **Boot** on its sheet sets a fixed slot and turns LAST off. Older Tessera MIDI firmware boots that last slot as a fixed BOOT |
| PROJECT, OCT+ on the project's own slot | **Reload** in place of Load: the project back as you last saved it, after live changes (they are lost). Stopped: at once; playing: on the next bar line, and it plays on from the top. Reload again before the line calls it off |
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
| **ROUTE** | PORT, SPLIT LOW, HIGH, CH | PORT sends the track to ALL devices or one; SPLIT sends a note range on its own channel. Hold OCT- for a velocity layer: notes that hard or harder on their own channel; VEL AT past 127 is GEN, the generator's second part there instead (TURING's changed notes, SERIES' half-speed line, MARKOV's leaps or, under LOCK, MARKOV's and MORPH's fresh notes, AWAKE's lifts, POLY's other rhythms, BOUNCE's other balls, FALL's bass leaves, ANSWER's echoes, CELLS' newborn cells, GROW's branches, EUCLID's hits off the beat, QUAD's changed cells, CONSTELLATION's FILL ARP and planet notes, CHORD's notes new to the chord: the kept ones stay on the track's channel) |
| **PROGRAM** | PROGRAM, BANK, SUB, DEVICE | A Program Change, sent when the project loads and when you set it. Hold OCT- for one per FORM section (A, B, C). DEVICE: the gear on the track, one of your device templates (below) |
| **PC SEQ** | STEPS, EVERY, STEP, PROG | A Program Change sequence: 2 to 8 programs in turn, the next one every EVERY notes the track plays (a chord counts once), from PLAY; each sent just before its note, after the BANK. STEP picks a step, PROG sets its program (AUTO: PROGRAM plus the step's place, so 10, 11, 12 ..). One synth that switches patches fast (Digitone, Rytm) sounds like several instruments taking turns. OFF by default. Older firmware opens the project without it |
| **MODULAR** | ACC, SLIDE, FINE, GATE | A step's accent and slide as CCs (127 or 0, just before the note); FINE detunes the track -50 to +50 cents with pitch bend; GATE: PLAY (as played), TRIG (a 10 ms trigger) or HELD (on until the next note) |

## MIDI SETUP: devices, clock and thru

<p align="center"><img src="assets/brand/midi_setup.png" alt="How to connect Tessera MIDI. Top, USB HOST on: a power supply feeds a powered USB hub's PD input; the FM-1 goes into the hub's upstream port, the devices into its other ports; one USB-C cable carries the FM-1's MIDI out to the hub and brings power back to charge the FM-1. Under the title: or one device with its own power (batteries or a supply) straight into the FM-1 with USB HOST on, no hub. From the hub: crow, whose ii bus goes on to Just Friends and W/ and whose outputs send CV and gates to the modular; a USB-to-MIDI cable into a synth or drum machine with DIN MIDI, or into a MIDI-to-CV Eurorack module; and a synth or drum machine with USB MIDI. Bottom left, USB HOST off: the FM-1 plugged straight into a computer or iPad. Bottom right: the FM-1 with USB HOST on and norns or a computer cannot be connected directly, since both are USB hosts; a USB MIDI host box goes between them." width="720"></p>

- **USB HOST** (MENU) on: up to four MIDI devices on a powered hub (DEV 1 to 4), plugged in or out while the others
  play; or one device with its own power straight in with a USB-C to USB-C cable, no hub. Each keeps its number by its ID, over power-off and whichever hub port it is in. **DEVICES**: KNOB k picks
  DEV k's device; hold OCT- to forget one that is away. PORT, THRU FROM and CLOCK TO show the device's name, and
  MENU > ABOUT shows each one's name and ID.
- **DIN or TRS.** The FM-1 has no MIDI sockets of its own: gear with DIN or 3.5 mm TRS MIDI connects through a
  USB-MIDI cable or interface on the hub (the picture's DIN plug can as well be a TRS one, or a TRS-to-DIN adapter).
  TRS MIDI comes wired two ways, Type A and Type B: use the cable or adapter your gear's manual names, since the
  wrong one passes nothing.
- **The hub's ports.** The FM-1 goes into the hub's **upstream** port (the one meant for a computer; on many PD hubs
  a built-in USB-C cable), the power supply into its **PD** input, and your devices into its other ports. The FM-1 in
  one of the device ports, or the supply in the upstream one, does not work. The hub must power its ports from that
  supply: the FM-1 gives them nothing (a phone charging on one of its ports shows it does). With USB HOST on and no
  USB HOST SCAN under MENU > ABOUT, the FM-1 never saw a device at all: no power on the line.
- **Two hosts don't connect.** With USB HOST on, the FM-1 is a host, as a computer and norns are: plug it into one
  of them only with USB HOST off. To have both, put a USB MIDI host box (or two USB-MIDI interfaces joined by a DIN
  cable) between them.
- **USB HOST? at start:** USB HOST is never saved, so every start talks to a computer first (updates and the editor
  always work). When no computer has connected 3 seconds after the start screen, Tessera MIDI asks **TURN ON USB
  HOST?**: OCT+ turns it on, OCT- leaves it off. With a computer plugged in it never asks. MENU > **HOST ASK** OFF
  stops the question (kept with the device).
- **MIDI OUT** lists all 8 tracks with their channel and device; its OCT+ sheet sets each track's PORT and makes it a drum track or not (DRUMS). **MIDI IN**
  sets what comes in: the port, the drum channel, the routing and the clock.
- **CLOCK**: NOTE (NOTES OUT: KEYS, ALL or OFF), CLK (CLOCK OUT: MIDI clock with START and STOP), TO (CLOCK TO: the
  clock to all devices or one) and CC (MIDI CC IN: ON lets CCs and NRPNs set parameters). Kept with the device.
- **AUDIO CLK**: clock pulses on the headphone jack while playing, for a Volca's or a Pocket Operator's SYNC
  IN or a modular's clock input. KNOB 1 RATE: OFF, 1/4, PO (two a beat: Volca and Pocket Operator sync), 1/16 or 24
  (24 a beat), on the left channel. KNOB 2 RIGHT: RESET (a pulse on PLAY, not a gate held while
  playing: on a Pamela's, set the input to RESET, not RUN), CLOCK (as the left) or OFF. KNOB 3 WIDTH:
  1 to 20 ms. KNOB 4 INV: negative pulses. Turn the FM-1's volume all the way up; the output is made for headphones,
  so some inputs may not see the pulses (a modular's may need it boosted, by a VCA such as Veils). Kept on the FM-1, for
  every project. With crow, its CLOCK and RESET outputs are the
  surer way into a modular.
- **THRU**: OFF, TRACK (notes come in through the track that hears them and go out on its channel) or RAW (as they
  came, to the other devices). FROM picks where from, PASS what passes (notes, CCs, bend, all), CH a new channel.
- **KEY TRNS**: a keyboard transposes the playing tracks. Set IN to its channel: each note there plays nothing and
  moves every track but the drums by its distance from C4 (D4: up 2), until the next note; C4 puts them back. NOW
  shows the transpose and turns it by hand. IN is kept with the device; NOW starts at 0. **RUN** (KNOB 3) **HELD**:
  those tracks play only while you hold a key on IN, as a keyboard-run sequencer; they keep their place in time
  while silent, so they come back on the beat, and letting go of the last key ends their notes. The drums play on.
  Saved with the project (older firmware plays the project as FREE).
- **MONITOR**: the last six MIDI events in and out. **LOOPBACK**: cable MIDI out back into MIDI in and leave the page
  open to measure the timing.
- **The CC map**: on MODS, pick a CC mod and hold OCT-: TYPE (CC, 14-bit CC, NRPN, BEND, PRESSURE), its number and
  channel. To learn one, hold OCT- and move a knob on your gear.

## Drum tracks and lanes

Any track can be a drum track: on MENU > MIDI SETUP > MIDI OUT, hold OCT+ for its sheet and turn **Drums T1** to
**T4** ON (tracks 5 to 8: PRESETS right first), or OFF to make it a note track again. Track 4 of a new project is one
already, and NEW SONG's DRUMS role makes one too. The switch works while playing (the track's notes let go first),
undo puts it back, and the pattern's steps stay as written. A drum track on channel AUTO plays on the DRUM channel
(MIDI SETUP > MIDI IN).

A drum track's 8 lanes can each have their own NOTE, channel and NUDGE, CHANCE and COND, and their own LEN, DIV, EUCL
(with ROT) and RATCH: SEQ > **LANE** and **LANE+** (hold OCT- for COND and NUDGE); a black key picks the lane. A track
running ATLAS has the lanes too: NOTE, channel and NUDGE for its parts, and **EUCL on top of the groove**: a lane with
EUCL plays its Euclidean hits on ATLAS's steps (its own LEN, DIV, ROT, RATCH, CHANCE and COND; velocity varied by
ATLAS's HUMAN, untouched by CHAOS, DROP and ENERGY), layered on ATLAS's parts, so a 5-in-16 rim or a 7-in-12 shaker runs
steady against the moving groove. Pick a lane ATLAS doesn't play (CLAP, OPEN HAT, TOM, RIM or BELL, whichever its fourth
part isn't) for a part of its own. Extra pads **X1 to X4** (white keys 1 to 4 on LANE) send a step's other notes,
such as a crash recorded from MIDI IN, for gear with more than 8 pads. All at 0, the grid plays as before.

### Device templates

Like OXI One's instrument definitions, a **device template** tells Tessera MIDI about a piece of gear: its name, the
names and numbers of up to 40 of its controls (CC, 14-bit CC or NRPN) and the notes and channels of its drum pads. The
web editor sends up to 8 of them to the FM-1, which keeps them for every project (they are the device's, not a
project's): use Tessera MIDI's own editor (the installer's Tessera MIDI choice links it), Projects tab, **Device
templates**, which shows once Tessera MIDI is connected. Pick one on a track with FX > PROGRAM, KNOB 4 **DEVICE**: on a drum track its pads go into the lanes'
NOTE and CH (and X1 to X4's), so a Rytm or an EP-40 plays its own sounds at once; a pad the template leaves at 0 keeps
the lane's. On MODS, a CC mod on that track shows the template's control by name (CUTOFF in place of CC 74), and
OCT- + KNOB 3 steps through the template's controls, its CC, 14-bit CC or NRPN set at once. A HOME knob on one of its CCs shows the name too, on HOME and on EDIT > HOME KNOBS (a 14-bit control's by its first CC,
which the knob moves coarsely: the Digitone's FLTRFR on CC 23). A template can also say which of its controls is the
gear's **CUTOFF**, **RESO**, **LEVEL**, effect **SEND**, **ATTACK** and **DECAY** (the editor's role column, guessed from
the names; a JSON file can give a control a `"role"`), so features that reach for "the filter" of a track's gear find
it. The editor's **HOME** column picks the four controls a track's HOME knobs take when you pick that DEVICE (K1 to K4;
without a pick a knob takes CUTOFF, RESO, ATTACK and DECAY in turn): only knobs left at their default follow the
template, so a knob you set on EDIT > HOME KNOBS stays yours, and an NRPN control can't go on a knob. Firmware from before the roles reads these templates as empty: send them again after going back to it. The project saves the
template's name; the notes are saved in the lanes, so the project plays the same on an FM-1 without the template,
which then shows NONE.

## Chords and the arp

Chords go up to six notes, with 9TH, 11TH, 13TH, MIN9, DIM, AUG, M7B5 and 6/9; VOIC adds DROP2 and DROP3; SCL >
CHORD adds SPREAD and BASS. The CHORD generator's STEPS page takes a chord type and an inversion per step, and
**CHORDS** (PROG USER) writes a progression a chord at a time. The arp has a **FAST** rate past 1/32 (10 to 60 notes a
second), the modes SHUF, CONV, DIVG, THUMB and PINKY, octaves up to 8, **ARP+** (OCT MODE, RESTART, FROM another
track's notes, LEN) and **ARP SEQ** (16 steps of offsets, rests, ratchets and accents). ARP SEQ with OCT- held,
KNOB 3, is **INTERVAL**: OCT, or OCT's repeats climb 1 to 11 semitones each in place of an octave (7: in fifths).
Older firmware plays a project with an INTERVAL in octaves.

**The arp plays by itself.** ARP+'s FROM has a last value, **AUTO**, as an Octatrack's arp: pick MODE ARP on GEN and,
while the transport runs, the track plays an arpeggio with no key held. It plays the first of these it has:

1. the keys held (or MIDI IN), as KEYS does;
2. the track's own steps on NOTES: each step's notes (up to 4) are the arp's chord until the next step with notes, and
   are not played as a chord themselves;
3. the chord of a CHORD track (the first other one);
4. the root chord of the track's scale (its own triad in a scale of 5 to 7 notes, else major), so it always plays.

Stopped, AUTO plays only the keys held. A new project, and ARP picked on a track whose FROM is KEYS, start on AUTO;
turn FROM to KEYS to play only what you hold (picking ARP again then keeps KEYS until the FM-1 is switched off). A
project from before AUTO keeps KEYS, and older firmware reads AUTO as KEYS.

**CONSTELLATION's planet.** Hold OCT+ on GEN for the sheet and turn **Planet** ON: one sky in four then has a ringed planet
that comes round at the same bars every time. Caught as a star is, it plays its chord over four steps into the loop. NONE:
this sky has none (ROLL for another). Off by default.

## CELLS: a growing row

MODE **CELLS** (after Anemoia's TREE, by HijolGit) is a row of 16 cells, one a step. Each time round the row grows
a new generation by a cellular rule: each cell lives or dies by itself and its two neighbours. A live cell plays; the
more live cells around it (two either side), the higher and louder the note, over SPAN octaves of the scale. A row
that dies out or stops changing is sown again. KNOB 2 **RULE** picks the rule (30, 45, 54, 60, 90, 105, 110, 150,
184; 110 by default), KNOB 3 **DENS** how full a new row is sown (1 to 100 %), KNOB 4 **SPAN** 1 to 3 octaves. ROLL
sows a new first row from the seed; PLAY starts from it again; MUTATE turns some cells over. The picture is a tree
that grows a branch each generation. With ROUTE's VEL AT on **GEN**, the newborn cells (alive now, dead the
generation before) go out on VEL CH: the steady part of the pattern on one sound, what changes on another.

## GROW: a plant that grows

MODE **GROW** (after jaseknighter's Flora for norns, an L-system sequencer) grows a plant by rewriting: each letter
of its rules is replaced by the whole rule again, GEN times, and the result is read a step at a time. **F** plays the
note, **G** rests; **+** and **-** move the note up and down; **[** keeps the note and **]** goes back to it, so a
branch wanders off and the melody returns to where the branch left the trunk; **|** turns the plant round, so the
moves after it go the other way; **r** and **!** nudge the note at random, the same nudges each time through. The
notes wrap round three octaves of the scale. The phrase has the same shape inside itself at every size, and each
extra GEN makes it several times longer before it comes round.

KNOB 2 **PLANT** picks one of eight plants: WEED, BUSH, FERN and VINE branch, TWIG rests between its branches, STAR
and KOCH wind with no branches, WILD wanders. KNOB 3 **GEN** is the number of rewrites (1 to 5). KNOB 4 **ANGLE** is
how many degrees of the scale each turn moves (1 to 4). Notes in a branch are softer than the trunk's; set ROUTE's VEL
AT to **GEN** and they go out on VEL CH, so the trunk and its branches can play two instruments. ROLL turns some of
the plant's turns round from the seed (seed 0: the plant as written); MUTATE turns some round; PLAY starts from the
beginning. The picture draws the plant as it grows, the part played so far brighter.

Hold OCT+ on GEN for GROW's sheet: **Age** lets the plant grow as it plays. OFF by default; **EVERY 1**, **2**, **4** or
**8**: after that many times through, it grows a generation, so a short motif becomes its own longer, branching phrase
over the minutes. GEN shows where it started and where it has got to (2>4). Past 5 it starts again as a seedling at
GEN. PLAY, a new PLANT or GEN, or a new Age starts it from GEN again. Older Tessera MIDI test builds (tm23) do not open a
project with a GROW track whose Age is on.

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
| GLO > ENTRIES, OCT+ held: **FADE CC** | How an entry's FADE reaches your gear. OFF: by note velocity. **CC 7**: the track's MIXER LEVEL, scaled by the fade, so held pads and drones fade too. **CC 11**: an expression CC, LEVEL left alone. **CUTOFF**: the track comes in by its filter opening and goes by it closing, the dub way: its DEVICE's CUTOFF control (the editor's role), else CC 74, opened up to its HOME knob's value when a HOME knob is on that CC (else all the way). Only tracks ENTRIES moves are sent it, so other tracks' filters stay where you left them. With a CC the velocity stays as played |
| GLO > ENTRIES, OCT+ held: **Relate T1** to **T8** | Call and response at the arrangement level, each track's (the selected bank's four on the sheet). **SWAP T3**: the track plays while T3 is out (left out by ENTRIES, muted by hand or with nothing to play) and leaves when T3 comes back: a lead that answers the bass, a second drum part that fills when the first drops. **WITH T3**: in and out together with T3 (two tracks that belong together). A related track follows on the phrase line where its track changes, the reply on the line the call ends; ENTRIES' rules leave it alone, and it works with ENTRIES at 0 too (then only the hand's mutes move things). ANCHOR, a track brought in by hand, and the grid's IN, OUT and FADE cells win over it. OFF by default. Older Tessera MIDI firmware ignores it |
| GLO > CHAIN, OCT+ held: **Dub form** | KNOB 2 picks VERSION, SHOWCASE, ROCKERS, ROOTS or STEPPERS; OCT+ writes it: the CHAIN (FORM, PHRASE, REPEATs, WANDER 0) and ENTRIES (AMOUNT, DWELL, STYLE, the A/B/C grid by each track's ROLE). The row is red because it overwrites them; all of it stays editable |
| GLO > **MAP** | The piece worked out from PLAY with the settings as they are now: the CHAIN, ENTRIES and the PIECE, a column a phrase (a run of phrases in a long piece). At the top the FORM's letters where each section begins and the PIECE's planned energy (FREE with no LENGTH); then a row for each track ENTRIES can move, its bar where it plays and a dotted line where it is out, and **BED** for the ANCHORs. A notch down the rows marks each new section; what has played is dim and a caret marks the phrase playing. The foot says what changes next while playing (**3 BARS: B +6 -2 4**: in 3 bars, section B, T6 in, T2 and T4 out), or the piece's phrases and length when stopped (**ENTRIES OFF** when nothing moves). **KNOB 1** moves a marker over the phrases, at the start of each: the foot then gives that phrase's number, section, time from PLAY and the tracks out (**P12 B 3:20 -2 5**); it hides 4 seconds after the knob rests (10 while you edit). Change a setting and the map follows. [Edit the piece at the marker](#edit-on-the-map), or play from it. In the [web editor](#compose-on-the-map-in-the-web-editor) it is larger |
| GLO > **LANDSCAPE**: the boat | While the CHAIN plays, a small boat crosses the water from left to right over each section, so you can see how much of it is left. Its lantern lights for the section's last bar, then the next shore comes in and the boat sets out again. No boat when stopped or with FORM OFF |
| GLO > PIECE, KNOB 4: END **NEXT** | At the end the piece fades out as STOP, then the next saved project (A to D, round from SLOT's) loads and plays: a set that can run for hours. With no other project saved, the same one again |
| GLO > PIECE, OCT+ held: **Roll the form** | Rolls the long-form settings and leaves the tracks alone: CHAIN (FORM, PHRASE, WANDER, REPEATs), ENTRIES (AMOUNT, DWELL, STYLE, FADE), PIECE (SHAPE, PEAK, COUNT; a LENGTH only if it was FREE; END kept) and ENERGY (ARC, RESTS). **Undo roll** puts back what was there before the last roll |
| MODS sources **SECTION**, **PHRASE**, **PIECE** | Where the piece is. SECTION: the CHAIN's section (A 0, B half, C full). PHRASE: a ramp from 0 to full over each phrase. PIECE: the time from the start to the PIECE's LENGTH (unlike ENERGY, which follows its shape). Stopped, FORM OFF or LENGTH FREE: 0. They come last in the list, after CROW 1, CROW 2 and XFADE |
| FLOURISH WHAT **ECHO** | Throws the flourish through the track's MIDI ECHO: with FX > ECHO off, 3 repeats a dotted 1/8 apart, each 30 % softer (HEAT 3: 6); with ECHO on, its own repeats, TIME, FADE and PITCH (HEAT 3: all 8) |

> **Try this:** store a sparse scene in A and a full one in B, set CHAIN's FORM to ABAC and SCENES FOLLOW to 2 BAR,
> then roll the form on PIECE and let it play.

### Edit on the Map

On GLO > MAP, point at a place in the piece with KNOB 1 and change it there. The map redraws as you turn. With the marker
hidden, a knob's first click only brings it back and changes nothing.

| On GLO > MAP | What it does |
|---|---|
| **KNOB 1** | Moves the marker, a phrase a click |
| **KNOB 2** | Picks a track, down the rows (the ANCHORs last, on BED). It is the FM-1's selected track |
| **KNOB 3** | What that track does in the marked section: **AUTO** (ENTRIES decides), **IN** (always plays), **OUT** (never), **FADE** (in and out by fading). It is ENTRIES' grid, so it counts in every section with that letter: lines along the track's row show where |
| **KNOB 4** | How many phrases the marked section lasts, 1 to 8 (CHAIN's REPEAT for that place in the FORM) |
| **OCT-** held, **KNOB 4** | The planned energy there, with PIECE's SHAPE on **USER**: the nearest of its eight points |
| **White keys 1 to 8** | Pick a track, while the marker shows. Hidden, the keys play notes |
| **OK** (OCT+), marker showing | Plays the piece from that phrase, stopped or playing |

Played from the marker, the CHAIN's section, the tracks in and out, the PIECE's time and the planned energy are as the map
shows them there. The generators join at that bar but don't replay what they would have drawn on the way, so their notes
can differ from a play from the top. With CLOCK OUT on, other gear gets Song Position and CONTINUE, so it goes to the same
bar if it follows Song Position (up to bar 1023). On an external clock, the other machine decides where to play from.

Like any change on the FM-1, hold **SAVE** to keep it.

### Compose on the Map, in the web editor

The web editor's **Map** tab draws the same piece as GLO > MAP, but larger and in words, and lets you compose it from
the computer: which tracks play in each section, the order of the sections, how long the piece is and how its energy
rises and falls. The FM-1 keeps playing while you do.

<p align="center"><img src="assets/brand/midi_map.png" alt="The web editor's Map tab. Along the top, a ruler of minutes and the sections: A solid, B hatched, A, C dotted, A, B. Under them the energy curve, then a row a track with its role, T1 HARMONY to T8 ANCHOR: a bar where it plays, a dotted line where it is out. Below, Undo, Redo, the count of changes not applied, Discard and Apply." width="720"></p>

**Open it.** Plug the FM-1 into the computer (USB HOST off) and open
[Tessera MIDI's web editor](https://rastapopolix.github.io/tessera/webapp/editor-midi/) in Chrome or Edge, press
**Connect**, then the **Map** tab. It also works in Chrome on an Android phone or tablet; iPhones and iPads have no Web
MIDI. It needs Tessera MIDI 1.0 or later.

**Read it.** A ruler of minutes; the CHAIN's sections (A solid, B hatched, C dotted); the PIECE's planned energy; and a
row for each track with its ENTRIES ROLE, a bar where it plays and a dotted line where it is out. While the FM-1 plays,
the phrase playing is marked, what has played is dim, and the line above the map says what changes next. Click a phrase,
or use the **Phrase** slider, to read its time, section, energy and the tracks out.

**Change it.** Switch on **Edit the FM-1** (off, the tab only reads):

| On the Map tab | What it changes |
|---|---|
| Click a track's row inside a section | Its cell in ENTRIES' grid for that letter, so in every section with that letter: **IN** (it always plays there), **OUT** (never), **FADE** (in and out by fading), **AUTO** (ENTRIES decides). The map marks them I, O and F |
| **CHAIN** | FORM, PHRASE, WANDER, the REPEATs, KEY B and KEY C |
| **ENTRIES** | AMOUNT, DWELL, STYLE, FADE, FADE CC, THROW |
| **PIECE** | LENGTH, SHAPE, PEAK, COUNT, END |
| **ENERGY** | LEVEL, ARC, RESTS |
| The energy curve, with PIECE's SHAPE on **USER** | Drag its eight points, or select one and use the arrow keys |
| **Each track** | ROLE, ORDER, its cells in A, B and C, CHAIN (FOLLOW or OWN), SKIP and its ENERGY DEPTH |

**Keep it, or not.** Each change goes to the FM-1 at once, so you hear it and the map redraws. The bar under the map
counts the changes you haven't applied, and those settings are outlined:

- **Undo** and **Redo** step through them (Ctrl+Z, and Ctrl+Shift+Z or Ctrl+Y; Cmd on a Mac).
- **Apply** keeps them. **Discard** puts every one of them back.
- Applied changes are in the FM-1's project but not saved yet: hold **SAVE** on the FM-1 to keep them past a power-off.

> **Try this:** set FORM to ABAC, LENGTH to 10 and ENTRIES to 40 %. Click the drums and the bass in B until they show
> **O**, so B is a lull. Set SHAPE to USER and draw a curve that dips in the middle. Press PLAY on the FM-1 and watch it
> follow the map.

### Genre tools

For the dance genres and hip-hop, on top of the long form above. Each is off until you set it.

| Where | What it does |
|---|---|
| GLO > CHAIN, KNOB 2: **PHRASE 32, 64** | Phrases of 32 or 64 bars, as techno, house and DnB count them. MOVES' bars (16 at most) play again every 16 bars. Older firmware and Tessera Synth play such a project in 16-bar phrases |
| GLO > CHAIN, OCT+ held: **Form** | After the five dub FORMs: **TECHNO**, **HOUSE**, **DUB TECHNO**, **DNB**, **BREAKS**, **GARAGE**, **ELECTRO** and **HIP-HOP**. OCT+ writes the CHAIN and ENTRIES as the dub FORMs do: A the groove, B the peak (the drop), C the break (TECHNO, HOUSE, DNB: ABCB in 32-bar phrases, the drums and bass out in C; HIP-HOP: a 16-bar verse and an 8-bar hook) |
| .. **Its feel** | The FORM picked's tempo (shown), GROOVE, SWING, every ATLAS track's genre BANK, MOVES' STYLE and its BUILD: TECHNO 130 BPM, HOUSE 124 and swung, DNB 174, GARAGE 132 with a heavy shuffle, HIP-HOP 90 with DILLA, the dub FORMs 72 to 80 with SKANK. Red: it overwrites them. Pick the FORM, then the feel, or only one of them |
| .. **Build into**, **Build bars**, **Build roll**, **Build cut** | **BUILD** into a section: over the last 1, 2, 4, 8 or 16 bars before the CHAIN moves into A, B or C (or NEW: any new letter), the ROLL track's hits roll x2, then x4, then x8; the mod source **BUILD** rises from 0 to 1 (onto a filter CC, a LEVEL, ENERGY ..); on the build's last bar CUT takes out the kicks (the drum and ATLAS tracks'), the BASS tracks, or both. Everything comes back on the one. Needs the CHAIN's FORM on |
| TWEAK, OCT- held, KNOB 3: FOLLOW RHYTHM **NOKICK**, **AFTER** | Following an ATLAS track: NOKICK plays the track's own hits but never on a kick (a house bass between the kicks); AFTER plays only the step after each kick (a rolling techno bass). The notes are the track's own ([recipe](RECIPES.md#a-bass-between-the-kicks-nokick)). On 1.1 and earlier its track number must be higher than the ATLAS track's, or it hears each kick a step late, and its pitches come from the drum hits. Older firmware plays them as OWN |
| MODS source **KICK** | 1 on each ATLAS kick (any track's, unmuted), falling to 0 over an eighth note. Onto CC 7 or a filter CC with a negative AMOUNT: the sidechain pump, on gear with no sidechain input (or let [MAKE BED](#breath-a-mod-source-that-breathes) write it). The CC rests at 127 and falls by AMOUNT on each kick; on 1.1 and earlier it stays at 0, and the pump needs [a bus](RECIPES.md#a-pad-that-ducks-on-the-kick-make-bed-or-a-bus). Comes last in the list, with BUILD |
| MODS source **HITS** (each track's, after its IN and LFOs) | KICK's pump from any track: 1 on each of that track's notes (unmuted), falling to 0 over an eighth note. T2 HITS onto a pad's CC 7 with a negative AMOUNT ducks the pad on the snare (1.1 and earlier: through a bus, as KICK); a CHORD stab's track pumps the bass. Older Tessera MIDI firmware drops a mod from it |
| MODS source **BUSY** (each track's, after its HITS) | How busy that track has been: how many of the last bar's sixteenths it played (all 16 = full), eased bar to bar (half the way a bar; halving each silent bar). T1 BUSY onto T4's filter CC with a negative AMOUNT: the pad darkens as the drums fill up (1.1 and earlier: through a bus, as KICK). Stopped: 0. Older Tessera MIDI firmware drops a mod from it |
| GEN, OCT+ held (the generator's sheet): **Make room**, **Fill gaps**, **Keep out**, each OFF or a track | Tracks that leave each other space, any generator but ATLAS. **Make room T1**: this track thins out as T1 gets busy (up to three quarters of its notes dropped when T1 plays every sixteenth, the same drops on replay) and fills back in as T1 goes quiet: a lead that steps back when the drums fill. **Fill gaps T1**: it plays only on the sixteenths T1 rests (this bar's when T1 is a lower track, else T1's bar before): hats around the bass, a counter-melody in the lead's gaps. **Keep out T1** (not CHORD): a note a unison or a second from one T1 is holding moves a third or so, in the scale, to the first clear one: a pad and a lead that don't mud each other. A muted track counts as resting. Older Tessera MIDI firmware ignores them |

Hat rolls, GROOVE SHUF16, 2STEP and JUNGLE with its amount, CHORD HIT STAB and the MIDI ECHO's CC and LOUD are in
Cosmati only (they left Tessera MIDI to make room). A Cosmati project that uses them opens here without them:
GROOVE OFF in their place, STAB as OFFBEAT; saving it here drops them.

New in the save: a project with any of these keeps them in a part older firmware skips (TSP_GENRE), and a mod from KICK or
BUILD is kept apart from Tessera Synth, which plays without it. Older Tessera MIDI and Cosmati betas that don't know KICK
or BUILD may not open a project with such a mod.

> **Try this:** four tracks: ATLAS drums, a TURING bass FOLLOWing T1 with RHYTHM NOKICK and QNT CHRD, a CHORD stab, a lead. On
> CHAIN's sheet pick TECHNO, OCT+, then Its feel, OCT+. Set Build roll to the drums' track and give the lead's filter
> CC a mod from BUILD. Press PLAY.
>
> **Dub techno:** a CHORD track on HIT OFFBEAT, its MIDI ECHO at 4 repeats of a dotted 1/8 with FADE 25, and an LFO CC
> slowly on the synth's cutoff. An ATLAS track on the TECHNO bank. Pick DUB TECHNO on CHAIN's sheet.

### STAGES: a stepped mod source

**MOD > STAGES** (after ORGANIC) is one stepped voltage for the whole project, like a 5-step sequencer on a modular:
KNOB 1 sets how many stages play (OFF, 3 to 8), KNOB 2 **EVERY** how long each lasts (1/16, 1/8, 1/4, 1/2, 1, 2 or 4
bars, counted from PLAY), KNOB 3 the stage shown and KNOB 4 its **VALUE**, 0 to 127. Turn VALUE below 0 for **SKIP**:
that stage is passed over, so the loop gets shorter. Pick the source **STAGES** in MODS and send it anywhere: a filter
CC that steps every bar, a TRANSPOSE that walks through a 4-bar progression, a LEVEL. Stopped, it holds the first stage.

New in the save: older firmware skips a project's STAGES (TSP_STAGES) and plays it without it. Tessera Synth plays a
project with a STAGES mod without that mod. Older Tessera MIDI and Cosmati betas may not open a project that has one.

### BREATH: a mod source that breathes

**MOD > BREATH** (after STAGES) is a slow rise and fall for the whole project, for a pad, a drone or a dub-techno
chord bed that should ebb and flow rather than wobble like an LFO. KNOB 1 **LEN**: how long one breath lasts (OFF, 4, 8,
16, 32 or 64 bars, from PLAY). Each breath is a little longer or shorter than that (up to a quarter either way) and
peaks a little higher or lower, so no two are alike, but the piece breathes the same way each time you play it (the
breaths come from track 1's SEED). KNOB 2 **IN**: how much of a breath is spent rising (20 to 50 %; it falls more
slowly over the rest). KNOB 3 **HOLD**: how often a breath holds at the top for a quarter of LEN before it falls.
KNOB 4 **DEPTH**: FIXED; ENERGY, so it breathes deeper as the piece builds; or PIECE, quiet at the PIECE's start and end
and deepest in the middle. Pick the source **BREATH** in MODS and send it to a track's level (CC 7) and, at less depth,
its filter: the screen draws the breath playing and where it has got to.

**MAKE BED** does that patching for you. Hold **OCT+** on MOD > BREATH for its sheet:

| Row | Values | What it does |
|---|---|---|
| **Bed** | OFF, T1..T8 | The track that breathes. Turning it onto a track writes the mods; OFF takes them out again |
| **Amount** | 0..100 % (50) | How deep |
| **Style** | AMBIENT, DUB | Which mods (below) |

| The track's | AMBIENT | DUB |
|---|---|---|
| LEVEL | BREATH: from 100 − Amount % up to full | KICK: full, ducked by half the Amount on each kick |
| CUTOFF | BREATH: half the Amount, around the middle | BREATH: three quarters of the Amount, around the middle |
| SEND | BREATH: up to a quarter of the Amount | BREATH: up to half the Amount |

The mods go to the track's gear: its DEVICE template's LEVEL, CUTOFF and SEND controls (as the editor's role column
picks them; a CC, a 14-bit CC or an NRPN), or without a template CC 7 and CC 74, and no send. They are ordinary mods in
free MODS slots, so you can change or delete them afterwards; turning Bed, Amount or Style again writes the bed's mods
afresh rather than adding more, and leaves your own mods alone. If BREATH's LEN is OFF it is set to 16 bars. Each CC
mod sets its CC while it runs, so the bed's level and cutoff replace the synth's own setting of them. Bed, Amount and
Style aren't saved (the mods are): the sheet reads the bed back from the mods. Cosmati has BREATH but not MAKE BED.

The sheet's last row, **Refresh Tn**, is the selected track's: OFF, or every 1, 2, 4, 8 or 16 BARS its held notes
are struck again at the start of the bar, at the velocity of its last note. A sampled pad or chord that doesn't loop,
or a patch that fades while the key is held, keeps going under a long CHORD hold or a tied step. Each note is struck
again as its note-off then its note-on at once (a new note-on before the old note-off would be ended by that off on
most synths). A bar where the track already played a note isn't struck again, and drum tracks and MICRO tracks are
left alone. Saved with the project; older firmware and Cosmati play the notes held as before.

New in the save: older firmware skips a project's BREATH (part 90) and plays it without it, and drops a mod from
BREATH. Older Tessera MIDI and Cosmati betas may not open a project that has one.

## crow, Just Friends and W/

> **In short:** plug a monome **crow** into the USB host and Tessera MIDI's tracks come out as control voltages:
> pitch, gates, triggers, envelopes, LFOs, mods, a clock and resets that follow the form. crow's two inputs come back
> in as mods, gates, a clock or notes. And over crow's **ii** bus, Tessera MIDI plays **Just Friends** and **W/** as
> polysynths and moves their sound with mods, with no MIDI module in between.

**Connecting.** Turn on MENU > **USB HOST** and plug crow into the powered hub, as you would a MIDI device; it
shares the hub with your MIDI gear. Nothing goes to crow until you give it something
to do (an output, an input, a CROW II track or a mod onto Just Friends or W/), so crow's own script keeps running until
then; once Tessera uses crow, crow's script stops. For Just Friends and W/, connect them to crow's ii header with an ii cable, as
for norns or Teletype. ENV needs **crow 3 or later** (update crow first if it is older). The crow settings are saved with
the project.

The three pages are on **MENU > MIDI SETUP** (SELECT turns to them): **CROW** (the outputs), **CROW IN** (the inputs)
and **CROW II** (Just Friends and W/).

### CROW: the four outputs

KNOB 1 **OUTPUT** picks one of crow's outputs (1 to 4); the other knobs set it. KNOB 2 **MODE** says what it plays,
KNOB 3 **FROM** where from, KNOB 4 **SLEW** how smoothly. Hold **OCT-** for **RANGE**, **TRANSPOSE** and **REF**.

| MODE | FROM | What comes out |
|---|---|---|
| **PITCH** | a track (T1 to T8) | Its latest note at 1 V an octave: the **REF** note (C4 unless you change it) at 0 V, plus TRANSPOSE (-24 to 24) and the track's own. **SLEW** glides from a note still held to the next (legato); a note after a rest jumps, so a glide never smears the start of a phrase |
| **GATE** | a track | 5 V while one of its notes sounds |
| **TRIG** | a track | A short pulse at each of its notes, for envelopes and drums that want a trigger |
| **ENV** | a track | The track's envelope (ENV's ATK, DEC, SUS, REL), drawn by crow itself: smooth, and a short line a note over USB rather than a stream. It follows the track's NUDGE as GATE does. crow 3 or later |
| **LFO** | a track | Its LFO, SLEW smoothing it |
| **MOD** | a mod (MOD 1 to 32) | That mod's value, so any source Tessera has (ENERGY, a TIDE, a PERF macro, SECTION, PHRASE ..) can become a voltage. Give the mod a source and any destination; the output follows it |
| **CLOCK** | a division | A pulse each 1/2, 1/4, 1/8, 1/16 or 1/32, each **BAR**, at the triplets **1/4T**, **1/8T** and **1/16T**, or at each MIDI clock pulse (**PPQN**). Every division counts from the bar lines, so a clock divider or a sequencer downstream stays in phase with the bar, even after a jump in the song |
| **RESET** | an event | A pulse at PLAY and, as FROM says: **PLAY** (only then), **SECT** (each new FORM section), **PHRASE** (each phrase line), **ENTRY** (each time ENTRIES takes a track out or brings one in), **LOOP T1** to **T8** (each time that track's STEP pattern starts again: 16 sixteenth steps, every bar) |

- **RANGE** (OCT- held) sets the voltage ENV, LFO and MOD span: **AUTO** (0 to 5 V, or -5 to 5 V for a source that
  swings both ways, as the LFO), **5V BI** (-5 to 5 V), **0-10V** or **0-5V**.
- **REF** is the note every PITCH output plays at 0 V; set it to the note your oscillator is tuned to at 0 V.
- PHRASE follows the CHAIN's PHRASE length (in bars). SECT needs the CHAIN's FORM on, and ENTRY needs ENTRIES at
  work; without them they fire only at PLAY.
- An output set OFF sends nothing. With every output OFF, nothing goes to crow.
- A PITCH output can be tuned to its oscillator: see TUNER below.

**SET: all four outputs in one turn.** Hold **OCT-** on CROW and turn KNOB 1 (**SET**). It fills the four outputs
from the selected track (A) and the next (B):

| SET | Out 1 | Out 2 | Out 3 | Out 4 |
|---|---|---|---|---|
| **2 VOICE** | PITCH A | GATE A | PITCH B | GATE B |
| **2V ENV** | PITCH A | ENV A | PITCH B | ENV B |
| **4 GATE** | GATE A | GATE B | GATE of the track after | GATE of the one after that |
| **CLK RST** | CLOCK 1/16 | RESET | CLOCK 1/4 | CLOCK 1/8 |

Only MODE and FROM change (SLEW, RANGE and TRANSPOSE stay). Turn back to **--** for the outputs as they were; let
OCT- go to keep the choice.

### CROW IN: the two inputs

KNOB 1 sets input 1, KNOB 2 input 2.

| Setting | What it does |
|---|---|
| **CV** | The voltage, 50 times a second, as the mod source **CROW 1** (or **CROW 2**): -5 to 5 V. Patch it on MODS to anything a mod can move |
| **GATE** | 1 while the input is above 1 V. Into a track's **CLOCK** mod, each gate steps the track: a modular clock or a gate sequence drives it |
| **CLOCK** | Each rising edge is a clock pulse, and Tessera follows it as it follows MIDI clock (MENU's clock in, at its PPQN: 4 for sixteenths) |
| **NOTE T1** to **T8** | The voltage played as notes on that track, 1 V an octave with the REF note at 0 V, as a MIDI keyboard plays it: through the track's QUANT and its chord, and out over MIDI. With the other input on **GATE**, each gate plays the CV's note and holds it while the gate is high (a Marbles X with its t, or a Teletype CV with a trigger). Without a gate, each new note plays and ends the last |

### CROW II: Just Friends and W/

On **CROW II**, KNOB 1 **TO** sends the selected track's notes (ALGORITHM picks the track) over the ii bus, and KNOB 2
**NOTES** says how every track's ii notes end.

| TO | What plays |
|---|---|
| **JF** | Just Friends as a six-voice polysynth: each note takes a free voice, the oldest is stolen. Chords play whole |
| **JF 1** to **JF 6** | That one voice of Just Friends: give each of up to six tracks its own voice for separate lines |
| **W/** | W/ as a four-voice polysynth (W/ set to its synth mode) |
| **W/ 1** to **W/ 4** | That one voice of W/ |
| **JF UNI** | Unison: every note on all six Just Friends voices at once, one big voice (the last note wins), for a thick bass or lead |
| **W/ UNI** | Unison on W/'s four voices |
| **JF KIT** | Just Friends as six drums: synth mode off, and each note triggers one of JF's six channels (IDENTITY to 6N) at the velocity. On a drum track, lanes 1 to 6 play channels 1 to 6 (lanes 7 and 8 nothing); on any other track, C3 is channel 1, C#3 channel 2 .. F3 channel 6, and again each six semitones. The pitch and sound are JF's own (TIME, INTONE, RAMP, CURVE): MODE on TRANSIENT for pings and plucks |
| **OFF** | Nothing over ii |

- **Pitch:** 1 V an octave with **C3 at 0 V** (as Just Friends and W/ expect over ii; the CROW outputs' REF does not
  apply), plus the track's TRANSPOSE. **Velocity** sets the level: 127 is 5 V, so velocity plays as dynamics.
- **NOTES HELD**: a note sounds until its note-off. Set Just Friends' MODE switch to **SUSTAIN**. W/ is gated.
- **NOTES PLUCK**: no note-offs; every note rings out by itself. Set Just Friends' MODE switch to **TRANSIENT**.
  W/ goes into its attack-release mode by itself.
- Tessera turns Just Friends' synth mode on with the first track set to JF (its six voices may ring once) and off
  again with the last.
- **JF KIT** needs synth mode off, so while any track is on JF KIT, the tracks on JF, JF 1 to 6 or JF UNI send
  nothing. Turn JF KIT off and they play again. W/ tracks are not affected.
- STOP and MIDI PANIC let every voice go.
- The track still sends its notes over MIDI on its channel too, and its CROW outputs still play: one track can
  play Just Friends, a MIDI synth and a crow output at once.
  Setting TO from OFF onto JF or W/ says **ALSO MIDI CH 5** (the track's channel) as a reminder; set MIDI OUT's
  CH to OFF if nothing should play there.
- crow passes on at most about 16 ii messages at a time, so Tessera spaces them out: chords and fast lines on several
  tracks are fine, but a note can arrive a little late in a very dense moment.

### Mods onto Just Friends and W/

On **MODS**, KNOB 3's destinations under **PROJECT** include seven that go over the ii bus as voltages, -5 to 5 V at
an amount of 100 %:

| Destination | What it moves |
|---|---|
| **JF RUN** | Just Friends' RUN voltage, as a cable in its RUN jack. Tessera turns RUN mode on while a mod goes here, and off when none does |
| **W/CURVE** | W/'s wave shape |
| **W/RAMP** | W/'s wave symmetry |
| **W/FM** | W/'s FM index |
| **W/FMENV** | How far W/'s envelope moves its FM |
| **W/LPG** | W/'s low-pass gate time: short plucks to long tails |
| **W/SYMM** | W/'s low-pass gate symmetry: the attack against the decay |

A value goes out when it moves by 20 mV, at most about 100 times a second each. They move the whole module, so they
need no CROW II track. Any source works: ENERGY, so the piece's tide
opens W/'s FM as it builds; SECTION, so each FORM section has its own Just Friends shape; or crow's own input,
CROW 1.

> **Try this:** a CHORD track to **JF** (CROW II, NOTES HELD, Just Friends on SUSTAIN), a mod from **ENERGY** to
> **JF RUN**, and ENERGY's **ARC** at 50: the chords change colour as the piece swells and thins. More in the
> [recipes](RECIPES.md#tessera-midi-crow-just-friends-and-w).

### TUNER: AUTO-tune an output

**TUNER** (MIDI SETUP, after CROW II) tunes a crow PITCH output to the oscillator it plays. It is not a tuner you
watch: it shows no note or needle (use your oscillator's or your rack's tuner for that). Patch the oscillator's
output into crow's **input 1**; the page says **SIGNAL ON IN 1** once crow hears it. Input 1 listens only while the
page is open; leave it and input 1 does what CROW IN says again. Opening TUNER takes crow over, as setting an output
does (crow's own script stops).

**AUTO** tunes a PITCH output to the oscillator it plays:

1. Patch crow's PITCH output (KNOB 1, **OUT**, picks it) to the oscillator's 1 V/oct input, and the oscillator's
   output to crow's input 1.
2. Turn **KNOB 2** right. crow plays 0, 1 and 2 V, listens, and sets the output's **TRIM** (cents) and **STRETCH**
   (cents an octave) so its notes land in tune, in the oscillator's own octave.
3. It checks the REF note and two octaves up and shows **BEFORE** and **AFTER**: the worst cents off with the old
   tuning and with the new. About 8 seconds in all.

- KNOB 2 left stops it; turned left again while stopped, it clears the output's tuning.
- No steady signal (**NO SIGNAL**, **UNSTEADY**, **CHECK THE PATCH**): the old tuning stays. Check the patch and
  that the oscillator is not being modulated.
- TRIM and STRETCH can also be turned by hand (KNOBs 3 and 4) and are saved with the project. An older Tessera MIDI
  build plays the outputs untuned.
- While TUNER is open, outputs on LFO, ENV or MOD send a quarter as often, to leave crow time to listen.
- **CROW BUSY**: crow fell behind (its event queue was full), so readings come late. Set outputs you don't need
  for now to OFF while you tune.
- crow 3 or later; crow can measure a frequency on input 1 only.

### crow and older firmware

- A project with a mod onto **JF RUN** or any **W/** destination loses **all its mods** in a build without them
  (Tessera MIDI test builds before tm18, Tessera Synth, Cosmati): its mods are refused together. Keep a copy before
  opening it there.
- Older Tessera MIDI builds play the new CLOCK divisions (1/2, BAR, the triplets) as 1/4, fire a RESET on SECT,
  PHRASE, ENTRY or LOOP only at PLAY, read CROW IN's NOTE T1 to T8 as OFF, and send nothing over CROW II. Builds before
  JF UNI, W/ UNI and JF KIT read a track on them as OFF.

## Projects and going back

- Projects open in both builds. A standard project's sounds are kept unread in Tessera MIDI and saved back, so it
  plays the same when you go back. Tracks 5 to 8 of a Tessera MIDI project are kept by the standard build and play in
  Cosmati.
- Tessera MIDI keeps big projects in the flash the user presets and FM6 voice banks used: once one is saved there,
  those presets are gone when you go back to the standard build. **Back up with the web editor first.** A project of
  more than about 38 KB opens only in Tessera MIDI.
- The web editor's projects and steps work, and it shows Tessera MIDI's own pages (MIDI FX, routing, scenes, crow,
  drum lanes, MIDI SETUP); its sound pages are hidden.
- A project with a mod onto Just Friends or W/ loses all its mods on a build without them: see
  [crow and older firmware](#crow-and-older-firmware).
- Older firmware plays a CELLS or GROW track as TURING; saved there, it stays TURING.
- Older firmware opens a project that uses the long-form settings above and plays without them: END NEXT plays as
  LOOP, and a mod from SECTION, PHRASE or PIECE shows its source as off.
