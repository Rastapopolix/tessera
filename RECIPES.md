# Tessera recipes and tips

Short, tested ways to get somewhere with Tessera. Each uses only what the firmware has; the page and knob names
are the ones on the screen, and [MANUAL.md](MANUAL.md) explains each page in full. Where a step names a page, tap
the button in brackets until it shows: GEN, NOTES and PATTERN are under **SEQ**; EVOLVE, FORM, TWEAK, TWEAK 2, LENGTH, TIMING
and ENERGY under **ARP**; MODS, MATRIX
and ORGANIC under **LFO**, SCL and CHORD under **SEL**.

Recipes tagged **(3.5)** need a feature that is new in 3.5 (the MIX buses, EOC, CLOCK, PLAY, MOD DEPTH,
scaling and HOLD mods, DIR, CHORD STRUM and the new chord kinds). Update with the
[web installer](https://rastapopolix.github.io/tessera/webapp/installer/) (a project that uses them does not load on older firmware). Recipes
without a tag work on 3.4.1 too. The keys are 3.5's: **OCT+ held** is the page's sheet, **OCT- held** its second
knobs. Recipes tagged **(3.6.1)** need 3.6.1 or later (the IN source). For the long patches that use these features (Krell, long gates, stepped chaos, the brake), see
[GENERATIVE.md](GENERATIVE.md).

**New here?** Start with [First steps: you have a loop, what next?](#first-steps-you-have-a-loop-what-next).
Or [start from a demo](#start-from-a-demo): load the piece nearest to what you want and change it.

**On Tessera MIDI?** The recipes work there too, with MIDI gear in place of the sounds. Its own are at the end: for
[drum machines and synths](#tessera-midi-drum-machines-and-synths), and for
[crow, Just Friends and W/](#tessera-midi-crow-just-friends-and-w).

**Recipes**

- [Start from a demo](#start-from-a-demo)
- [A first generative patch in a minute](#a-first-generative-patch-in-a-minute)
- [A drone that breathes](#a-drone-that-breathes)
- [Chords that lead, melodies that follow (QNT CHRD)](#chords-that-lead-melodies-that-follow-qnt-chrd)
- [Your own progression (CHORD USER)](#your-own-progression-chord-user)
- [Two tracks answering each other (BRANCH)](#two-tracks-answering-each-other-branch)
- [A harmony line that follows (FOLLOW)](#a-harmony-line-that-follows-follow)
- [A harmony on your own melody (FOLLOW CHORD)](#a-harmony-on-your-own-melody-follow-chord)
- [Any modulation, in harmony (FOLLOW HARM, 3.6)](#any-modulation-in-harmony-follow-harm-36)
- [Atlas: a groove with fills](#atlas-a-groove-with-fills)
- [Atlas: variations that repeat (FORM)](#atlas-variations-that-repeat-form)
- [Atlas: movement that repeats (an LFO on X or Y)](#atlas-movement-that-repeats-an-lfo-on-x-or-y)
- [Polyrhythms: POLY and QUAD](#polyrhythms-poly-and-quad)
- [Notes that travel between tracks (QUAD columns)](#notes-that-travel-between-tracks-quad-columns)
- [A melody you can come back to (CONSTELLATION)](#a-melody-you-can-come-back-to-constellation)
- [A slow lead from the infinity series (SERIES)](#a-slow-lead-from-the-infinity-series-series)
- [Leaves in the wind (FALL)](#leaves-in-the-wind-fall)
- [Pads from sparse notes (LENGTH HIT)](#pads-from-sparse-notes-length-hit)
- [Entries and arrangements (COND and FORM)](#entries-and-arrangements-cond-and-form)
- [From generator to pattern (print, then STEP EVOLVE)](#from-generator-to-pattern-print-then-step-evolve)
- [Movement over minutes (TIDE and SWARM)](#movement-over-minutes-tide-and-swarm)
- [Drift, then come home (GRAVITY on EVOLVE)](#drift-then-come-home-gravity-on-evolve)
- [A filter sweep on FM6 (the FILTER effect)](#a-filter-sweep-on-fm6-the-filter-effect)
- [A fill on the last bar (Condition and FILL)](#a-fill-on-the-last-bar-condition-and-fill)
- [A line that climbs (Accumulate)](#a-line-that-climbs-accumulate)
- [Returns that vary (FORM DEVELOP)](#returns-that-vary-form-develop)
- [A pad that opens slowly (ORACLE)](#a-pad-that-opens-slowly-oracle)
- [Mallets, bells and drums (PHYS)](#mallets-bells-and-drums-phys)
- [Play it in, layer by layer (REC)](#play-it-in-layer-by-layer-rec)
- [Your phrase, answered (ANSWER SOURCE)](#your-phrase-answered-answer-source)
- [Driving another synth (MIDI OUT)](#driving-another-synth-midi-out)
- [A piece that plays itself (PIECE, CHAIN and ENTRIES)](#a-piece-that-plays-itself-piece-chain-and-entries)
- [One knob for a big build (PERF macros)](#one-knob-for-a-big-build-perf-macros)
- [Drops that land on the bar (MUTES)](#drops-that-land-on-the-bar-mutes)
- [Your controller's knobs, kept (MIDI LEARN)](#your-controllers-knobs-kept-midi-learn)
- [An LFO for another synth's filter (mods out as CC)](#an-lfo-for-another-synths-filter-mods-out-as-cc)
- [A bass that takes a note a bar (FOLLOW HOLD)](#a-bass-that-takes-a-note-a-bar-follow-hold)
- [Loosen a 1/8 line (TIMING SPLIT)](#loosen-a-18-line-timing-split)
- [A pad that swells every cycle (a lagged bus, 3.5)](#a-pad-that-swells-every-cycle-a-lagged-bus-35)
- [A fill every four bars (EOC, 3.5)](#a-fill-every-four-bars-eoc-35)
- [Dub throws while the drums are out (IN, 3.6.1)](#dub-throws-while-the-drums-are-out-in-361)
- [A melody that steps on another track's notes (CLOCK, 3.5)](#a-melody-that-steps-on-another-tracks-notes-clock-35)
- [A part that comes and goes (PLAY, 3.5)](#a-part-that-comes-and-goes-play-35)
- [A pattern that turns round on a gate (DIR, 3.5)](#a-pattern-that-turns-round-on-a-gate-dir-35)
- [Steps, not sweeps (HOLD, 3.5)](#steps-not-sweeps-hold-35)
- [A cord that opens and closes (scaling a mod, 3.5)](#a-cord-that-opens-and-closes-scaling-a-mod-35)
- [A brake for the whole patch (MOD DEPTH, 3.5)](#a-brake-for-the-whole-patch-mod-depth-35)
- [A strummed chord pad (STRUM, 3.5)](#a-strummed-chord-pad-strum-35)

**Tessera MIDI: drum machines and synths**

- [A drum machine and two synths from one hub](#a-drum-machine-and-two-synths-from-one-hub)
- [A steady shaker over a moving groove (LANE's EUCL)](#a-steady-shaker-over-a-moving-groove-lanes-eucl)
- [A bass between the kicks (NOKICK)](#a-bass-between-the-kicks-nokick)
- [A pad that ducks on the kick (MAKE BED, or a bus)](#a-pad-that-ducks-on-the-kick-make-bed-or-a-bus)
- [A plant on two synths (GROW)](#a-plant-on-two-synths-grow)
- [Two lines that leave each other room](#two-lines-that-leave-each-other-room)
- [One synth that sounds like four (PC SEQ)](#one-synth-that-sounds-like-four-pc-seq)
- [A crossfader that follows the piece (SCENES)](#a-crossfader-that-follows-the-piece-scenes)
- [A techno track in a few turns (the genre FORMs)](#a-techno-track-in-a-few-turns-the-genre-forms)
- [Transpose the whole set from a keyboard (KEY TRNS)](#transpose-the-whole-set-from-a-keyboard-key-trns)
- [A Volca or a Pocket Operator in time (AUDIO CLK)](#a-volca-or-a-pocket-operator-in-time-audio-clk)
- [Arrange on the FM-1, with no computer (GLO > MAP)](#arrange-on-the-fm-1-with-no-computer-glo--map)

**Tessera MIDI: crow, Just Friends and W/**

- [A modular voice from a track](#a-modular-voice-from-a-track)
- [Just Friends as a six-voice chord synth](#just-friends-as-a-six-voice-chord-synth)
- [A line a voice: Just Friends as six monosynths](#a-line-a-voice-just-friends-as-six-monosynths)
- [A fat unison bass on Just Friends (JF UNI)](#a-fat-unison-bass-on-just-friends-jf-uni)
- [Just Friends as a drum kit (JF KIT)](#just-friends-as-a-drum-kit-jf-kit)
- [W/ that opens as the piece builds](#w-that-opens-as-the-piece-builds)
- [Just Friends' RUN from the form](#just-friends-run-from-the-form)
- [Resets and triggers that follow the form](#resets-and-triggers-that-follow-the-form)
- [A clock that keeps to the bar](#a-clock-that-keeps-to-the-bar)
- [Marbles plays Tessera (CV in as notes)](#marbles-plays-tessera-cv-in-as-notes)
- [A modular LFO that moves Tessera](#a-modular-lfo-that-moves-tessera)
- [In tune in eight seconds (TUNER and AUTO)](#in-tune-in-eight-seconds-tuner-and-auto)
- [A ten-minute piece from the computer (the web editor's Map)](#a-ten-minute-piece-from-the-computer-the-web-editors-map)
- [Two modular voices in one turn (CROW's SET)](#two-modular-voices-in-one-turn-crows-set)

**[Tips](#tips)**

---

## Start from a demo

The [demo projects](demos/README.md) are finished pieces, each made for a kind of music. Pick the one nearest to what
you want, load it, press **PLAY**, then change the one thing named below: it's quicker than starting from nothing, and
you hear at once what the change does. Put a demo on the FM-1 with the web editor's **Projects** > **Demo projects**
(it asks before it writes, and only the slots you pick change).

| You want | Load | Then change | Recipes |
|---|---|---|---|
| An evolving ambient piece | **SLOW LIGHT** | **GLO > PIECE**: LENGTH and SHAPE; **GLO > CHAIN**: FORM AABA to ABAC, for a third section | [A piece that plays itself](#a-piece-that-plays-itself-piece-chain-and-entries), [Movement over minutes](#movement-over-minutes-tide-and-swarm) |
| A bed that runs for an hour | **STILL TIDE** | Track 1, GEN: **PROG** DRONE to **WALK**, so the drone moves through the scale | [A drone that breathes](#a-drone-that-breathes), [Drift, then come home](#drift-then-come-home-gravity-on-evolve) |
| A slowly changing cinematic texture | **PAPER KITES** | Tracks 1 and 2, PATTERN: **LEN** (11 and 13; try 7 and 9) | [Polyrhythms](#polyrhythms-poly-and-quad), [A melody you can come back to](#a-melody-you-can-come-back-to-constellation) |
| A drone that never moves, with a voice over it | **EMBER FIELD** | Track 4, FORM: **CONTR** and **DEVELOP**, for how far each section strays | [Returns that vary](#returns-that-vary-form-develop) |
| A melody that answers itself | **UNDERTOW** | Track 1, NOTES: write your own call; track 2's answers follow it at once | [Your phrase, answered](#your-phrase-answered-answer-source) |
| A melody with harmonies of its own | **UNDERTOW** | Track 2: MODE **EUCLID**, then TWEAK **FOLLOW T1**, HOW **CHORD**, RHYTHM **SOURCE**: a harmony under each note of the call | [A harmony on your own melody](#a-harmony-on-your-own-melody-follow-chord), [A harmony line that follows](#a-harmony-line-that-follows-follow) |
| Two parts that trade notes | **KOTO GARDEN** | Track 1, GEN sheet (hold **OCT+**): the columns' moves | [Notes that travel between tracks](#notes-that-travel-between-tracks-quad-columns) |
| Plucked strings and hand drums | **CEDAR RAIN** | **SCL** (everything follows); track 1, EVOLVE: **ROLL** for a new figure | [A first generative patch](#a-first-generative-patch-in-a-minute), [From generator to pattern](#from-generator-to-pattern-print-then-step-evolve) |
| A slow groove with space | **LOW HARBOUR** | Track 3: MODE **ATLAS**, for drums that vary themselves | [Atlas: a groove with fills](#atlas-a-groove-with-fills), [A fill on the last bar](#a-fill-on-the-last-bar-condition-and-fill) |

The demos are all slow (80 BPM or under). For a faster groove, start from the
[first patch](#a-first-generative-patch-in-a-minute) and the ATLAS recipes, and give it a length with
[MUTES](#drops-that-land-on-the-bar-mutes) and [PERF macros](#one-knob-for-a-big-build-perf-macros) to play it live.

## First steps: you have a loop, what next?

A loop that sounds good is the best place to start. These moves turn it into music that develops, easiest first.
Stop after any of them: each one is optional, and everything automatic starts switched off. Keys: **OCT+** tap =
Enter, **OCT+ held** = the page's sheet, **OCT-** tap = Back, **OCT- held** = the page's second set of knobs.
Moves tagged **3.5** need Tessera 3.5.

### 1. Play with it live

Mutes, fills and one big knob make a loop a performance, and cost nothing to try.

- **GLO** opens the MIXER. The **black keys** (F#3 G#3 A#3 C#4) mute tracks 1 to 4; **C4** brings them all back.
  **E4** holds FILL.
- Hold **OCT+** on MIXER for its sheet, **Mutes: BAR**, so a mute lands on the next bar line (**3.5**; on 3.4.1 use
  MENU > MUTES).
- **GLO > PERF** has four macros; they do something once a mod uses them (see [One knob for a big build](#one-knob-for-a-big-build-perf-macros)).

<p align="center"><img src="assets/gallery/mixer.png" alt="MIXER" width="240"><br><sub>You should see MIXER: a level per track, and the mutes on the black keys.</sub></p>

**Try:** drop the drums on a bar line, then bring them back one bar later.

### 2. Let it change by itself

On a generator track, EVOLVE changes the phrase every few bars, so the loop never wears out.

- **ARP**, tap to EVOLVE. **EVERY 4**, **AMOUNT** about 30.
- **ROLL** (KNOB 4) is the track's seed: each click is a new line. Turn back to get the last one again.
- Hold **OCT-**, **KNOB 4** is **GRAVITY**: the line drifts and then comes home.

<p align="center"><img src="assets/gallery/gen_evolve_grav.png" alt="EVOLVE with OCT- held" width="240"><br><sub>You should see EVOLVE with OCT- held: GRVT (GRAVITY) on KNOB 4.</sub></p>

**Try:** EVERY 4, AMOUNT 30, GRAVITY 50, and listen for a minute. See
[Drift, then come home](#drift-then-come-home-gravity-on-evolve).

### 3. Vary it with a second pattern, or a direction

Each track has 8 patterns. Copy yours, change a few notes, and you have an answer to the first.

- **SEQ** held opens PATTERNS: a cell per pattern. KNOB 1 to 4 pick the next pattern of tracks 1 to 4.
- **SEQ**, tap to SONG: put patterns in order, each with its repeats. **PLAY** plays the song.
- **3.5:** hold **OCT+** on PATTERN or NOTES, and the **Direction** row plays the same notes
  FWD, BACK, PEND, FOLD, RAND or DRUNK.

<p align="center"><img src="assets/gallery/pattern_dir.png" alt="PATTERN's sheet, Direction FOLD" width="240"><br><sub>You should see PATTERN's sheet with Direction on FOLD (3.5).</sub></p>

**Try:** set a STEP track's Direction to **FOLD**: the same notes, a new tune.

### 4. Give it an arc

ENERGY is the project's mood over minutes: sparse and soft, then busy and loud, then back.

- **ARP**, tap to ENERGY. Turn **ARC** up to about 50.
- A drone or a bass that should stay put: hold **OCT-** and set **DEPTH 0** on that track.

<p align="center"><img src="assets/gallery/gen_energy.png" alt="ENERGY" width="240"><br><sub>You should see ENERGY: the arc over minutes, and where the piece is on it.</sub></p>

**Try:** ARC 50, **RESTS** 20, and let it run for five minutes.

### 5. Bring tracks in and out

ENTRIES takes tracks out and back in on phrase lines, so a layered loop thins and fills without your hands.

- **GLO**, tap to ENTRIES. **ENTRIES** about 50, **STYLE FADE**.
- Hold **OCT-** to give each track a **ROLE**; set a pad to **ANCHOR** and it never leaves.

<p align="center"><img src="assets/gallery/glo_entries.png" alt="ENTRIES" width="240"><br><sub>You should see ENTRIES: each track's role, and whether it is IN or OUT.</sub></p>

**Try:** ENTRIES 50, and watch the picture show which tracks are IN and OUT.

### 6. Build sections

FORM gives a track a verse and a chorus. CHAIN makes the whole project change section together, like a band
going into the chorus.

- **ARP**, tap to FORM: **FORM ABAC**, **CONTR** about 40.
- **GLO**, tap to CHAIN: **FORM ABAC**, **PHRASE 8**. Tracks whose own FORM is OFF follow it.

<p align="center"><img src="assets/gallery/gen_form.png" alt="FORM ABCB" width="240"> <img src="assets/gallery/glo_chain.png" alt="CHAIN ABAC" width="240"><br><sub>You should see FORM (a track's own sections) and CHAIN (the whole project's).</sub></p>

**Try:** CHAIN ABAC, PHRASE 8, then play for two minutes. See
[Returns that vary](#returns-that-vary-form-develop) to keep the returns from sounding the same.

### 7. Give it a length and an ending

PIECE plans the whole thing: a length, a shape and an end. It steers CHAIN, ENTRIES and ENERGY along the shape.

- **GLO**, tap to PIECE: **LENGTH 10 min**, **SHAPE ARCH**, **END STOP**.
- Press **PLAY**: it starts sparse, peaks, thins out and stops by itself. Try 5 min first to hear the whole shape.

<p align="center"><img src="assets/gallery/glo_piece.png" alt="PIECE, 20 min ARCH" width="240"><br><sub>You should see PIECE: the shape, where you are on it and the time left.</sub></p>

**Try:** LENGTH 5 min, ARCH, END STOP. Full recipe: [A piece that plays itself](#a-piece-that-plays-itself-piece-chain-and-entries).

### 8. Add one moving part

One slow cord is enough to make a pad breathe.

- Hold **FX** and turn a knob (a cutoff, a level): a cord from the track's LFO to that knob, its amount set
  as you turn. Then set a slow RATE on **LFO**.
- **3.5:** on **LFO > MODS**, hold **OCT-** to watch the picked mod move over time (MOD SCOPE). Let go and the
  rows come back.

<p align="center"><img src="assets/gallery/mods_scope.png" alt="MOD SCOPE: an LFO on a track's knob" width="240"><br><sub>You should see MOD SCOPE (OCT- held on MODS): the picked mod over time.</sub></p>

**Try:** an LFO on cutoff at about +30 %, RATE slow, and watch it in MOD SCOPE.
(The filter on FM6 is an effect: [A filter sweep on FM6](#a-filter-sweep-on-fm6-the-filter-effect).)

### 9. Keep it

- Hold **REC** on a generator track to **print** what it played into STEP: ordinary notes, which never change unless
  you change them. **EDIT** held undoes it.
- Tap **REC** to record keys over the loop, pass after pass; tap again to stop.
- **SAVE + REC** (or hold **SAVE**) saves the project to its slot; playback stops first.

<p align="center"><img src="assets/gallery/project.png" alt="The project slots after a save" width="240"><br><sub>You should see the project's slots, with the one you saved.</sub></p>

**Try:** print a line you like, then save.

That is enough for a piece. For full patches see the recipes below, [GENERATIVE.md](GENERATIVE.md) for deeper
patching, and the [glossary](MANUAL.md#glossary) for any term that is new.

---

## A first generative patch in a minute

<p align="center"><img src="assets/gallery/gen_turing.png" alt="TURING" width="240"></p>

1. Power on. Track 1 is **KUGO HARP**, track 2 **KOTO WARM**, track 3 **FLUTE**, track 4 the **808 KIT**, in
   KUMOI on E.
2. Track 1 (KUGO HARP): **SEQ** for GEN, **MODE** to **TURING**. Press **PLAY**: a looping melody in the track's scale.
3. **PROB** at about 20: the loop changes a little each time round. At 0 (Lock) it holds.
4. Track 4: MODE **ATLAS**, **DENS** at 50. A drum groove under it.
5. Track 1 again, **EVOLVE**: turn **ROLL** a click at a time until you like the line. The number is its seed: write
   it down and you can always come back to it.
6. **SEL** on track 1 to change the scale; the generator follows at once.

## A drone that breathes

A held chord that changes slowly, for ambient beds.

<p align="center"><img src="assets/gallery/gen_chord_drone.png" alt="CHORD, PROG DRONE" width="240"></p>

1. Track 1: **PRESETS**, **GLASS PAD** (an FM6 pad). GEN, MODE **CHORD**, **PROG DRONE** (the I chord alone), **BARS 4**, **HIT HOLD**.
2. Hold **OCT+** on GEN for its sheet: **Chord DIA7** (a seventh in the scale), **Voicing OPEN**. Then hold **OCT-**:
   **OCT −1** (KNOB 4) for weight.
3. **MODS**: a cord from **T1 TIDE 1** (TIDE's slowest circuit) to **T1 CUTOFF**, amount about +30 %.
4. A second cord from **T1 SWARM 2** to **T1 PAN**, about +20 %: the pad drifts across the stereo field.
5. For a drone that moves through the scale, set PROG to **WALK**: four chords from the seed, and EVOLVE (EVERY 8,
   AMOUNT 30) changes one now and then.

Hear it in **STILL TIDE** (track 1).

## Chords that lead, melodies that follow (QNT CHRD)

<p align="center"><img src="assets/gallery/gen_chord.png" alt="CHORD" width="240"></p>

1. Track 2: **PRESETS**, **STRING MACH** (a TRIO pad). MODE **CHORD**, **PROG POP**, **BARS 1**, **HIT BEAT**.
2. Track 3 (FLUTE): MODE **MARKOV**, **LEAP 30**, **DENS 60**.
3. On track 3, **SEL**: **QNT** to **CHRD**. Its notes now snap to the chord track 2 plays, so the melody always
   fits the harmony. The keys and MIDI input snap too, so you can play along on track 3.
4. Try PROG **2-5-1** or **CIRCLE** for a jazzier walk; the melody follows every change.

## Your own progression (CHORD USER)

1. A CHORD track: **PROG USER**.
2. Hold **OCT-** on GEN and play the roots on the keys, one key a chord: for example C, A, F, G. The keys are silent
   while you enter. Notes outside the scale round down into it.
3. Let OCT- go. **Length** (the GEN sheet, OCT+ held) is now 4; shorten it to leave the last chords out.
4. The chords' kind comes from **Chord** on the same sheet: OFF for triads, **DIA7** for sevenths.

## Two tracks answering each other (BRANCH)

1. Two melodic tracks, for example track 1 KUGO HARP and track 3 FLUTE. Track 3: MODE **TURING**.
2. Track 3, **TWEAK 2**: **TO** to **T1 COIN**, **BRANCH 40 %**. About four hits in ten now play on the harp.
3. **TOGGLE** instead of COIN alternates: at 100 % every other hit goes across, a strict call and response.
4. **LATCH** tosses once a bar: whole bars swap between the two sounds.
5. The tosses replay with the seed. A cord from a **SWARM** to **BRANCH** sweeps how often hits cross over.

## A harmony line that follows (FOLLOW)

1. Track 3 plays a generator melody.
2. Track 2: any generator, then **TWEAK**: **FOLLOW T3**, **SHIFT +2**. Track 2 plays track 3's pitches two scale
   steps up, in its own scale and its own rhythm.
3. **SHIFT −7** for a line an octave below in a seven-note scale. **DROP 50** thins the harmony so it only answers
   now and then.
4. **3.5:** mute track 3 on MIXER (the black key for it): track 2 keeps playing the harmony, so the melody can be
   a leader you never hear. On 3.4.1 a muted leader stops its followers; set its MIDI OUT to SOUND OFF instead.

## A harmony on your own melody (FOLLOW CHORD)

Write or play in a melody, and let another track harmonise it, note for note, without a wrong note.

1. Track 1 holds your melody: a STEP track with the notes written in on **NOTES**, or played in with **REC**.
2. Track 2: any generator (its own notes are not used; **EUCLID** is fine), in the same key on **SCL**. On
   **TWEAK**: **FOLLOW T1**.
3. Still on **TWEAK**, hold **OCT-**: **KNOB 2** sets **HOW** to **CHORD**, **KNOB 3** sets **RHYTHM** to **SOURCE**.
   Track 2 now plays with each note of your melody a third, fifth or seventh of the chord on it, the one nearest its
   last note, so the harmony moves smoothly.
4. Other ways to go: **HOW CONTRA** for a line that moves against yours, **CANON2** for your melody again two notes
   later (a round), **BASS** for a bass on beats 1 and 3. **RHYTHM BOTH** lets the generator add notes of its own in
   between.

Keep the melody on a lower track number than the harmony: the harmony then lands on the same step.

## Any modulation, in harmony (FOLLOW HARM, 3.6)

An LFO, a random source or a slow TIDE picks which note of the chord plays, and a CHORD track decides what the chord
is: any modulation becomes a melody that follows the progression. After the CV harmonizer in Dreamsequence (a norns
script by dstroud), the idea only. It works because SHIFT on a track that FOLLOWs with **HOW HARM** counts chord notes,
not semitones: SHIFT 0 is the chord's root, 1 its third, 2 its fifth, 3 the root an octave up, and so on.

1. Track 1, the chords: GEN, MODE **CHORD**, **PROG POP** (or your own, [CHORD USER](#your-own-progression-chord-user)).
   A pad sound.
2. Track 2, the rhythm: **STEP**, with the same note (C4) on the steps where notes should play, every 1/8 or an
   uneven pattern. Mute it on MIXER: a muted track keeps playing unheard, and track 3 still follows it.
3. Track 3, the voice: any generator (its own notes are replaced; TURING with PROB 0 is fine). On **TWEAK**:
   **FOLLOW T2**, and hold **OCT-**: **KNOB 2** **HOW HARM**, **KNOB 3** **RHYTHM SOURCE**. Leave **SHIFT** at 0, the
   centre the modulation moves around.
4. **MODS**: a cord into **T3 SHIFT**, a small amount to start (a step of SHIFT is a whole chord note), then more
   until the range sounds right:
   - **LFO**, slow: a line that rises and falls through the chord tones.
   - **RAND**, or **S&H**: a random chord tone on each note, as a random voltage would give.
   - Any of these with the cord's kind on **HOLD** (press **OCT+** on MODS until it shows): the source taken once a
     bar, so the line changes register on the bar and stays there.
   - **TIDE** or **SWARM**: drift over minutes that never quite repeats.
   - **MACRO 1** (PERF): steer it by hand.
5. **PLAY**. When the progression moves on, the same modulation lands on the new chord's notes. A note held through
   a change keeps its pitch; the next one is counted into the new chord.

- For a line with more of its own movement, FOLLOW a melodic generator (**MARKOV**, **TURING**) instead of the
  silent STEP track: HOW HARM turns its line into chord tones, and the cord on SHIFT moves it further.
- Two voices: set up track 4 the same way, following T2, with **SHIFT 2** or another source.
- With **SCL > QNT HARM** instead, the keys, MIDI IN and the generators are counted into the chord the same way, but
  SHIFT stays in semitones there: use FOLLOW for this recipe.

Needs 3.6 or later (HOW HARM); a project that uses it does not load on older firmware.

## Atlas: a groove with fills

<p align="center"><img src="assets/gallery/gen_grids.png" alt="ATLAS" width="240"></p>

1. Track 4 (808 KIT): MODE **ATLAS**, **X** and **Y** where you like the groove, **DENS 60**.
2. Hold **OCT+** on GEN for its sheet: **Fourth part 40** brings in the hits the kick and snare only just miss, so
   fills follow the groove. Hold **OCT-** and press a **black key** to put that part on **CLAP**, **OPEN HAT**,
   **RIM** or **BELL** instead.
3. Still holding OCT-: **HAT 30** thins the hats (KNOB 4), **KICK 100** keeps the kick full (KNOB 2).
4. **TWEAK 2**: **COND 4:4** on a second ATLAS track, with the fourth part on CLAP and DENS high, gives a fill on
   every fourth bar only.

## Atlas: variations that repeat (FORM)

FORM turns an ATLAS track into a short song form: sections A, B and C, each a point on the Atlas map, played in an
order such as AABA. A section played again comes back exactly, so the variations repeat.

1. GEN: **MODE ATLAS**; set **X** and **Y** (where on the map) and **DENS** (how full). This is section A.
2. EVOLVE: **EVERY** sets how long each section lasts: 1, 2, 4, 8 or 16 bars. (Turning FORM on with EVERY OFF sets
   4 bars.)
3. FORM: **FORM** picks the order: AB, ABAC, ABCB, AABA, ABCA or AABC. The whole form lasts the sections times
   EVERY: AB at 2 bars repeats every 4 bars, AABA at 4 bars every 16.
4. FORM: **CONTR** (contrast) sets how far a new section moves from the one before: low, a small change of pattern;
   high, a different groove.
5. For exact repeats, take out the other randomness: EVOLVE **LOCK** at 100 (for ATLAS, LOCK is CHAOS turned round:
   100 is no chaos), and TWEAK **DROP** and **HUMAN** at 0. A lower LOCK brings back a little variation in every bar
   on top of the form.
6. FORM **FLRSH**, TWEAK **SHIFT** and **FOLLOW** do nothing on an ATLAS track (they would change which drum plays).

Shaping the sections by hand:

- While a section plays, turn **X** and **Y**: the section keeps where you leave them and plays from there every
  time it comes round. (DENS is one setting for the whole track, not per section.)
- FORM **CLEAR** forgets B and C: the section playing becomes A, and B and C are made again from it by CONTR when
  they are next reached.
- **ROLL** on EVOLVE picks the track's seed, which decides how B and C are pushed away from A.

EVOLVE without FORM (EVERY and AMOUNT set, FORM OFF) is the other way round: every EVERY bars X and Y take a random
step of up to AMOUNT, so the groove keeps wandering and does not come back.

## Atlas: movement that repeats (an LFO on X or Y)

A cord from an LFO synced to the bars moves the point across the map in a loop, the same every time. FORM can be on
as well: the sections set the point, the LFO moves around it.

1. On the ATLAS track, the LFO pages:
   - **LFO 2**: **SYNC** to **4BAR**, **2BAR** or **1/1** (the loop's length); **TRIG** to **FREE**. TRIG NOTE (the
     default) restarts the LFO with every note, and a drum track plays nearly every step, so the LFO would hardly
     move. FREE starts it on PLAY and keeps it in time with the bars.
   - **LFO**: **WAVE** SIN or TRI sweeps back and forth; SAW ramps and jumps back; SQR swaps between two points (an
     A/B change every half loop). **PHS** sets where in its loop it starts. **FADE** at 0.
   - **LFO DEST**: leave PIT, FLT, SHP and AMP at 0, so the LFO moves only the cord, not the drum sound.
2. **MODS**: a cord with source **LFO** (this track's), destination **AT X** (or **AT Y**, **AT DENS**, **AT TOMS**) on
   this track, and an amount: how far it moves X from the knob's setting.
3. For a figure on the map, move X and Y with two different loops: a second cord from another track's LFO (with its
   own SYNC, say 2BAR against 4BAR) to **AT Y**. With that track's LFO DEST at 0 its sound stays as it is.

Not for repeating: **DRIFT** wanders freely, and **RAND** and the LFO's **S&H** wave pick new values. They make a
groove that keeps changing, which is the other use.

## Polyrhythms: POLY and QUAD

**Inside one track (POLY):**

<p align="center"><img src="assets/gallery/gen_poly.png" alt="POLY" width="240"> <img src="assets/gallery/gen_quad.png" alt="QUAD" width="240"></p>

1. MODE **POLY**. Its four notes step on whenever one of its rhythms fires. By default rhythm 1 is **/4** and
   rhythm 2 **/3**: 4 against 3.
2. **RHY 3**, then **DIVISION /5**: a third rhythm against the other two. Where rhythms land together the note
   plays once, louder, so the accents show the pattern.
3. **SPAN 2** spreads the four notes over two octaves.

**Across tracks (QUAD):**

1. Tracks 1, 2 and 3: MODE **QUAD**. They share one 4 x 4 grid of notes, a row each.
2. Give each a different **DIV** on **PATTERN**: 1/16, 8T and 1/8. Each plays its row at its own speed, and the
   rows drift against each other.
3. Track 3: **DIR PEND** (back and forth) or **RAND**.

## Notes that travel between tracks (QUAD columns)

1. Two or more tracks in **QUAD**, as above.
2. Hold **OCT-** on GEN. KNOB 2 picks a column, KNOB 3 its **MOVE** (**DOWN**: each note moves a track down,
   track 4's to track 1), KNOB 4 its **EVERY** (/4: every four steps of the first QUAD track).
3. Set a different MOVE on another column (UP, or RAND). A phrase on one track now turns up on the next a few beats
   later, as a canon.
4. **Range** (the GEN sheet, OCT+ held) **1 OCT** folds every row into one octave from the root: tighter, more like a
   riff.
5. **LINK** on GEN: a fast QUAD track pulls slower ones along. With DIR **HOLD** a track plays only when the linked
   one moves it.

Hear it in **KOTO GARDEN** (tracks 1 and 2).

## A melody you can come back to (CONSTELLATION)

<p align="center"><img src="assets/gallery/gen_constel.png" alt="CONSTELLATION" width="240"></p>

1. MODE **CONSTL**, **DENS 60**, **SPEED 1/16**. The stars that cross the crosshair play.
2. Hold **OCT+** for the GEN sheet: **Size 3** catches stars three rows either side, for wider leaps. Then hold
   **OCT-**: **LEN 8** and **LOCK 70**: most
   steps now play the eight-step loop of stars already caught, so a phrase forms and repeats with small changes.
3. **FILL ARP** fills the steps between stars with the last four stars, low to high and softer.
4. Let the ship steer itself: **MODS**, a cord with no source (`--`) to **C AUTO** on this track, offset to taste:
   low values wander slowly, **SEEK** flies to the next star.
5. **Y** sets where the melody sits; a slow LFO or SWARM on **C Y** moves it up and down the sky.

## A slow lead from the infinity series (SERIES)

<p align="center"><img src="assets/gallery/gen_series.png" alt="SERIES" width="240"></p>

1. MODE **SERIES** on a lead sound (BELLS or an FM6 tine). PATTERN **DIV 1/8** or slower.
2. **INTV 1**: close, stepwise lines. **INTV 3** or **4**: wider leaps (folded back into two octaves).
3. **LOOP OFF** never repeats; **LOOP 8** repeats eight notes as a motif. EVOLVE (EVERY 8) picks new STARTs, so the
   motif moves on now and then.
4. **LENGTH** page: **HIT**, so each note rings until the next one.

Hear it in **KOTO GARDEN** (track 3, the flute).

## Leaves in the wind (FALL)

<p align="center"><img src="assets/gallery/gen_fall.png" alt="BOUNCE in FALL" width="240"></p>

1. MODE **BOUNCE**, **BALLS** turned past 4 to **Fall**. Eight leaves fall and play where they land: left low, right
   high, one in seven an octave down.
2. **ANGLE** is now **WIND**: the middle is calm; turning it leans the melody low or high. Further out, gusts send the
   leaves down together, in bursts.
3. **MODS**: a cord from a **SWARM** (SWARM 3, about 25 s a turn) to **B ANGLE**: the wind rises and falls.
4. **SPEED** slower (10 to 20) for a sparse, rain-like part.

Hear it in **STILL TIDE** (track 3, through the FILTER effect).

## Pads from sparse notes (LENGTH HIT)

1. Any generator on a pad sound (**PRESETS**: GLASS PAD, STRING MACH). Set **DENS** or **PROB** so it plays few notes.
2. **LENGTH** page: **LENGTH HIT**. Each note holds until the next hit, so rests let notes ring and the line turns
   into a slowly changing pad.
3. For plucks instead: **FIXED**, **LEN 1/16**, **KEYS 2**.

## Entries and arrangements (COND and FORM)

1. Give two tracks the same **EVERY** (EVOLVE) and turn **FORM** on both, for example AABA on the drums and ABAC on
   the bass. Their sections change together.
2. **TWEAK 2**, **COND**: **!FIRST** keeps a track silent for the first bar after PLAY (or each section start, with
   FORM on), so it enters late. **1:4** plays only on the first bar of every four; **4:4** only on the last, for a
   turnaround.
3. **CONTR** high on the bass and low on the drums: the bass moves a lot between sections, the groove only a little.
4. **FLRSH +7** on a melodic track moves the notes on the last beat of every phrase up a fifth, a small pickup into
   the next.

## From generator to pattern (print, then STEP EVOLVE)

1. Let a generator play until you hear a line you like.
2. Hold **REC**: its last bars go into the track's STEP pattern (PRINTED), and the track switches to STEP and plays
   on without a gap. Hold **EDIT** to undo, which brings the generator back.
3. Now it is ordinary steps: edit notes on **NOTES**, or the keys.
4. **EVOLVE** (STEP EVOLVE): **AMOUNT 30**, **EVERY 2**, **LOCK 50**. The steps you wrote are varied as they play:
   a note moved, one dropped, a ghost note. The steps themselves do not change.
5. Like a variation? Hold **REC** to keep it (KEPT n STEPS). **CLEAR** goes back to the steps as written.

## Movement over minutes (TIDE and SWARM)

1. **LFO** to **ORGANIC** on any track: **SPEED** and **RATE** at 50 to start.
2. **MODS**: **T1 TIDE 3** (about a minute a turn) to **T2 CUTOFF**; **T1 TIDE 2** (about 3 minutes) to **T3 FX
   SEND**; **T1 SWARM 5** (about 10 s) to **T4 AT DENS**.
3. Press **OCT+** on a mod to make it **+** (one way): it moves only up from the knob, never below, which is often what you
   want for FX SEND and density.
4. **MATRIX** shows the patch at a glance: rows are sources, columns destinations, lit as they move.
5. Because PLAY restarts TIDE and SWARM from the seed, the same project unfolds the same way each time.

## Drift, then come home (GRAVITY on EVOLVE)

<p align="center"><img src="assets/gallery/gen_evolve_grav.png" alt="EVOLVE with OCT- held: GRAVITY" width="240"></p>

1. Track 3 (BELLS): MODE **TURING**, **PROB 0** (Lock), and turn **ROLL** on EVOLVE until you like the loop.
2. **EVOLVE**: **EVERY 2**, **AMOUNT 40**. Every two bars the line changes a little, and keeps going further.
3. Hold **OCT-** on EVOLVE: **GRAVITY 30** (KNOB 4). Now about one round in three brings a changed note back instead, so the
   melody wanders and returns. At 70 it stays close to home; at 0 it wanders freely.
4. Home is the loop as you last set it: turn a knob or ROLL and that becomes the new home.

## A filter sweep on FM6 (the FILTER effect)

FM6 has no filter of its own; the FILTER effect gives it one.

<p align="center"><img src="assets/gallery/fx_filter.png" alt="FX 1 on FILTER: its curve" width="240"></p>

1. Track 1 (load **GLASS PAD** with **PRESETS**): **FX**, the **FX 1** page: **FX** to **FILTER**, **MIX** full, **CUT** about halfway,
   **RES** a third up.
2. Hold **FX** and turn **CUT** (KNOB 3) to the right: a cord from the track's LFO to the cutoff, its amount set
   as you turn.
3. On **LFO**, a slow RATE: the pad opens and closes. For a sweep over minutes, set the cord's source to
   **TIDE 2** or **DRIFT** on MODS instead.
4. For a dub-style echo that bends, put **ECHO** on FX 2 and a slow cord on its TIME (FX2 RTE): the repeats glide in
   pitch like a tape's.

## A fill on the last bar (Condition and FILL)

1. Track 4 (808 KIT) on STEP, a groove on the drum grid (**NOTES**).
2. Write a run of snare or tom hits on the last four steps. On each, **OCT+** for the hit's sheet: **Condition**
   **4:4**. They play on every fourth pass only.
3. For a fill on demand, set another few hits to **FILL** instead, and the kick on the last beat to **!FILL**.
   Hold **GLO** and **E4** (on MIXER, PERF or LANDSCAPE, E4 alone) while the bar plays: the fill comes in and the kick drops out.
4. On 3.5 a slow LFO can hold FILL for you:
   [A fill every four bars](#a-fill-every-four-bars-eoc-35).

## A line that climbs (Accumulate)

1. A STEP track with a short pattern, four or five notes (**PATTERN**: **LEN 5**).
2. **NOTES**, **OCT+** on the first note: **Accumulate +2**. Each time round it plays two scale degrees higher.
3. Hold **OCT+** on NOTES for the pattern's sheet: **Accum limit 7**, **Accum mode Ping**: it climbs an octave,
   then comes back down. A second note at **−1** falls against it.
4. **PLAY** starts it again from the notes as written.

## Returns that vary (FORM DEVELOP)

FORM brings its sections back exactly; DEVELOP lets each return vary a little, so the piece keeps its shape but
never repeats itself note for note.

1. A melodic track: MODE **TURING**, **PROB 0** so the loop itself holds still.
2. **EVOLVE**: **EVERY 4**. **FORM**: **ABAC**, **CONTR 40**: four sections of four bars, A coming back every
   eight bars.
3. Hold **OCT-** on FORM: **DEVELOP 40**. Each time A comes back it is A varied by about that much: a note or two
   changed. The section itself is kept, so the next return starts from A again: after an hour
   it is still the same A, varied, not something that has drifted away.
4. Hold **OCT-** on EVOLVE: **GRAVITY 30** (KNOB 4). About one return in three is exact, so the original comes back now and
   then.
5. **DEVELOP 0** (the default) gives exact returns again. Between 30 and 50 the returns sound like a player
   ornamenting the same phrase; above 70 they wander further each time.

## A pad that opens slowly (ORACLE)

1. Track 1: **PRESETS**, **WARM PAD** (an ORACLE sound). MODE **CHORD**, **PROG DRONE**, **HIT HOLD**, **BARS 2**.
2. **EDIT** to **FILTER**: **CUTOFF** down to about 40, **ENV AMT** 60. On **FILT ENV**, **ATK** about 100: each
   chord starts dark and opens over a few seconds.
3. **CHARACTER**: **VINTAGE** 50. The voices drift apart a little in pitch and tone, like an old analogue synth.
4. **MACRO** (the first EDIT page): hold **FX** and turn **CUT** (KNOB 1) to the right: a cord from the track's LFO to the cutoff. On
   **LFO** a slow RATE, or on **MODS** set the cord's source to **TIDE 2** for a swell over minutes.
5. For a darker, rounder bass under it, track 2 on **SUB BASS** (ORACLE) and a slow TURING; ORACLE takes more of the
   FM-1 than an FM6 voice, so keep the bass sparse (DENS low) when two ORACLE tracks play.

## Mallets, bells and drums (PHYS)

1. Track 1: **PRESETS**, **MARIMBA** (a PHYS sound). MODE **MARKOV**, and **DIV 1/8** on PATTERN: a mallet line
   that wanders.
2. Track 2: **SINGING BOWL** or **GONG** on **CHORD**, **PROG DRONE**, **HIT HOLD**: a long metal swell under it.
3. Track 3: **HAND DRUM** on **ATLAS** for a groove struck rather than synthesized; **TOMS** or **TIMPANI** for
   deeper ones.
4. **EDIT** on a PHYS track: **STRC** changes the material (MODAL: a bar, a chime, a marimba's tuning), **BRIT** how
   bright it sounds, **DAMP** how long it rings. Every knob stays in its musical range, so turn freely.
5. For bowed sounds, try **BOWED METAL** or **BOWED STRING** on a slow TURING or a CHORD drone: they swell in, so
   give them long notes.

## Play it in, layer by layer (REC)

1. Track 1 on **STEP** (**SEQ**, GEN, KNOB 1). **NOTES** is the next page.
2. **PLAY**, then tap **REC**. It waits for the pattern's start (**WAIT FOR LOOP**), then records what you play on
   the keys.
3. Keep playing: every pass records on top of the last, so you can lay down a bass note first, then fill in. Tap
   **REC** again to stop.
4. Need another octave? **OCT-** / **OCT+** on NOTES while recording (both together: back to the middle).
5. Start over: **EDIT** + **REC** on NOTES, then **OCT+** for CLEAR PATTERN. REC stays on for a fresh take.
6. **QNT** (TEMPO) snaps the take to the grid when you stop.

## Your phrase, answered (ANSWER SOURCE)

1. Record a short line into track 1's STEP pattern (above), up to 8 notes.
2. Track 2: MODE **ANSWER**, a different sound (a PHYS bell answering an FM6 piano works well).
3. Hold **OCT-** on GEN and turn **KNOB 2** (SOURCE) to **T1**: track 1's pattern is now the call.
4. **VARY** about 40 %: each answer changes a little more. **FADE** sets how many answers before it rests; past 16
   (LOOPS) it keeps answering forever.
5. Change the STEP pattern and the answers change with it, as ANSWER reads it again before each answer.

Hear it in **UNDERTOW**: track 1 is the call, track 2 the answers.

## Driving another synth (MIDI OUT)

<p align="center"><img src="assets/gallery/midi_out.png" alt="GLO > MIDI OUT" width="240"></p>

1. Hold **HOME** for the menu: **NOTES OUT** to **ALL**. The steps, the ARP and every generator now go out over USB
   MIDI, each track on its own channel: AUTO gives 1 to 4 (GLO > MIDI IN ROUT at CH1-4; the drum track on its DRUM
   channel), or pick each track's channel, or OFF, on **GLO > MIDI OUT**.
2. **CLOCK OUT** on: the other synth or DAW follows Tessera's tempo, START and STOP included.
3. Turn the track's **LEVEL** down on the MIXER if you only want to hear the other synth.

---

## A piece that plays itself (PIECE, CHAIN and ENTRIES)

A piece with an intro, a build, a peak and an ending, that plays for half an hour with no hands on it. Three pages work
together: CHAIN gives the tracks shared sections, ENTRIES brings tracks in and out, and PIECE plans the whole shape.

<p align="center"><img src="assets/gallery/glo_piece.png" alt="PIECE" width="240"> <img src="assets/gallery/glo_chain.png" alt="CHAIN" width="240"> <img src="assets/gallery/glo_entries.png" alt="ENTRIES" width="240"></p>

1. Start from a few generator tracks playing together (the [first patch](#a-first-generative-patch-in-a-minute) is
   enough): a melody, a pad or chords, and ATLAS drums.
2. **GLO > CHAIN**: **FORM ABAC**, **PHRASE 8**, **WANDER** about 20 (now and then the next section is chosen rather
   than read). Tracks whose own FORM is OFF follow it.
3. On each generator track, **FORM**: **CONTR** about 40, so B and C sound different from A.
4. **GLO > ENTRIES**: **ENTRIES 50**, **STYLE FADE**. Hold **OCT-** and set the pad's ROLE to **ANCHOR** if it should
   never leave.
5. **ENERGY** (on any generator track's ARP pages): **ARC** about 60, so the shape is heard in how busy and loud the
   tracks play.
6. **GLO > PIECE**: **LENGTH 30 min**, **SHAPE ARCH**, **PEAK** about 60 %, **END STOP**. Press **PLAY**.

The piece starts sparse, layers in, peaks a little past the middle, thins and fades out at the end. It comes from the
tracks' seeds, so PLAY plays it again the same way; set END to **NEW** for a new piece each time (an installation that
never repeats), or **LOOP** for the same one again. To hear a whole shape quickly before you commit, try LENGTH 5 min
first.

Hear it in **SLOW LIGHT**, **CEDAR RAIN** or **UNDERTOW**: all three set PIECE, CHAIN and ENTRIES.

## One knob for a big build (PERF macros)

A single knob that builds the whole track up: filters open, the reverb grows, the drums get busier and the tempo
pushes a little.

<p align="center"><img src="assets/gallery/glo_perf.png" alt="PERF" width="240"></p>

1. **LFO > MODS**, a free mod: **KNOB 1** (source) to **MACRO 1**, **KNOB 3** (destination) to **T1 CUTOFF**,
   **KNOB 4** about +60 %.
2. Another mod from **MACRO 1** to **T1 FX SEND**, about +40 %: more reverb or echo as it builds.
3. Another from **MACRO 1** to **T4 AT DENS** (an ATLAS drum track), about +40 %: the groove fills in.
4. One more from **MACRO 1** to **TEMPO**, about +5 %: a slight push (with CLK on INT).
5. **GLO > PERF**: turn **KNOB 1** up for the build, back down for the breakdown. The page shows how many mods each
   macro drives.

**3.5:** one more mod, from **MACRO 1** to **MOD DEP** at -100 %, and the same knob also takes the whole patch to
dry (see [A brake for the whole patch](#a-brake-for-the-whole-patch-mod-depth-35)).

Give **MACRO 2** the opposite job (negative amounts on levels and cutoffs) for a breakdown on another knob. The macros
are saved with the project, so the build is there next time.

## Drops that land on the bar (MUTES)

Mute and unmute by hand, and let Tessera put the change on the beat for you.

1. **MENU > MUTES**: **BAR** (or **PHRASE** for bigger moves, on the CHAIN's phrase lines).
2. While playing, hold **GLO** and press the black key for track 4 (or press it on MIXER). The key blinks quickly: the
   drums drop out on the next bar line.
3. Press it again on a later bar to bring them back on the line. Changed your mind before the line? Press it again
   while it blinks to call it off.
4. **3.5:** hold **OCT+** on MIXER for its sheet, **Mutes**: the same setting as the menu's, at hand while you
   play the mute keys. A muted generator track still leads the tracks that follow it.

## Your controller's knobs, kept (MIDI LEARN)

Put Tessera's knobs on the knobs of your MIDI controller, once, and keep them through power-off.

1. Hold **HOME** for the menu, go to **MIDI LEARN** and turn **KNOB 2** right (or press **OCT+**). The screen says
   **LEARN: A KNOB**.
2. Turn a knob on any page, for example **CUTOFF** on track 1. The screen names it and asks **SEND A CC**.
3. Move a knob on your controller. The screen confirms it (**CC 21 =** then **T1 CUTOFF**).
4. Repeat for up to 16 knobs. While learning, the header says **MIDI LEARN ON**; press **OCT-** (or hold **HOME**
   for the menu) to end it.

The learned knobs work on any page and from any MIDI channel, and are the device's, not a project's: they stay
when you load another project and after power-off (they are saved once the music stops). To start again, turn
**KNOB 2** left on the MIDI LEARN row: it asks **FORGET? OCT+**, and OCT+ forgets them all (OCT- keeps them).

## An LFO for another synth's filter (mods out as CC)

Tessera's mods can move an outside synth's settings over USB MIDI: an LFO, a TIDE or a generator's CV becomes a
control change.

1. **MENU > NOTES OUT**: **KEYS** or **ALL** (anything but OFF).
2. **GLO > MIDI OUT**: set track 2's channel to the synth's channel. If the track should play nothing itself, hold
   **OCT-** and set it to SOUND OFF: it becomes a lane of CCs.
3. **LFO > MODS**, a free mod: source **T2 LFO** (or **T2 TIDE 2** for a slow, uneven sweep), destination **T2 CC**,
   amount 100 %. Set its CC number to the synth's filter (74 on many synths; the keys for it are in the manual's
   [CC out](MANUAL.md#mods-the-modulation-cords)). The destination shows it: **T2 CC 74**.
4. **LFO** on track 2: **RATE** for how fast it sweeps.

A value goes out only when it changes. Nothing is sent while the track is muted or its channel is OFF.

## A bass that takes a note a bar (FOLLOW HOLD)

A bass that follows the melody, but takes its note only once a bar, so it moves like a real bass line instead of
copying every note.

1. Track 3 plays a melody (TURING, say).
2. Track 2 is the bass: a generator for its rhythm (EUCLID, **STEPS 16**, **PULSE 4**), **TWEAK > FOLLOW T3**,
   **SHIFT −7** for an octave down (while following, SHIFT counts
   scale steps: −7 is an octave in a seven-note scale).
3. A track that plays once a bar decides when the bass takes a new note: track 1 as **EUCLID**, **STEPS 16**,
   **PULSE 1**, set to SOUND OFF with its channel OFF on **GLO > MIDI OUT** so it stays silent.
4. On track 2, hold **OCT-** on **TWEAK** and set **HOLD** to **T1** (KNOB 4).

The bass now plays its own rhythm on the note the melody had at the bar line. HOLD on a track with random hits (DROP,
BRANCH) samples at random moments instead.

## Loosen a 1/8 line (TIMING SPLIT)

A line on the grid, broken up now and then the way a player would: a quick pair of 1/16s here, a note pushed late there.

<p align="center"><img src="assets/gallery/gen_timing_split.png" alt="TIMING with OCT- held: SPLIT and HOW" width="240"></p>

1. Any melodic track at **DIV 1/8**: a generator, or a STEP track with a line written in.
2. On **TIMING**, hold **OCT-**: **KNOB 1** sets **SPLIT 20 %**, **KNOB 2** sets **HOW** to **MIX**.
3. Too busy, or not enough? Turn SPLIT. **ROLL** on EVOLVE gives a new set of tosses, and the generator's notes stay.

The bar's first step stays on the grid. A mod on **SPLIT** (an LFO or TIDE) brings the looser bars in and out.

## A pad that swells every cycle (a lagged bus, 3.5)

A bus with a Lag turns a short pulse into a soft rise and fall, and one bus can move several things. Here the pad's own
LFO cycle starts a swell (EOC, the end of the cycle, is a gate on every track).

<p align="center"><img src="assets/gallery/mods_bus.png" alt="MODS sheet: Bus A mode and lag" width="240"></p>

1. Track 1 with **PRESETS** on **GLASS PAD**, on a long pad (LENGTH HIT, or CHORD with HIT HOLD). **LFO 2**: **SYNC 2BAR**, **TRIG FREE**.
2. **MODS**: mod 1 from **T1 EOC** to **BUS A** (the end of KNOB 3's list), **+100**.
3. Hold **OCT+** on MODS for its sheet: **Bus A lag 500 ms** (KNOB 1 the row, KNOB 2 the value), **OCT-** to close.
4. Mod 2 from **BUS A** (the end of KNOB 1's list) to **T1 CUTOFF**, **+40**. Mod 3 from **BUS A** to **T1 FX SEND**,
   **+30**: the pad opens and gets wetter with every cycle, with one lag to set, not two.

A longer Lag is a slower, softer swell. Hold **OCT-** on mod 2 to watch the bus. The same bus fed by another track's
notes is in [GENERATIVE.md](GENERATIVE.md#an-envelope-from-another-tracks-notes).

## A fill every four bars (EOC, 3.5)

EOC gives a gate once per LFO cycle. A slow LFO synced to the bars makes it a clock for fills, with no condition on
any step.

1. Track 4 (808 KIT) on a groove with some steps set to **FILL** (see [A fill on the last bar](#a-fill-on-the-last-bar-condition-and-fill)).
2. **LFO 2** on track 4: **SYNC 4BAR**, **TRIG FREE**.
3. **MODS**: a mod from **T4 EOC** to **FILL** (near the end of KNOB 3's list), **+100**. EOC is already a 0 to 1
   source, so the mod starts at **+**; tap **OCT+** once for **^**, a GATE.

FILL is held for the eighth of the cycle after each wrap (half a bar every four bars), and the GLO layer's FILL lights
while it is. SYNC **2BAR** for a fill every second bar. For a note on each cycle instead, send EOC to CLOCK: the Krell
in [GENERATIVE.md](GENERATIVE.md#an-envelope-that-plays-itself).

## Dub throws while the drums are out (IN, 3.6.1)

An echo thrown on a skank now and then, at uneven gaps, and only while Entries has the drums out. **IN** is a track's
source: high while the track is heard, low while MUTE, SOLO or Entries has it out. A track's GATE goes on while it is
out (its notes still play, unheard), so it cannot tell you; IN can.

1. Track 1 plays an offbeat chord; track 4 the drums. **ENTRIES** on (GLO > ENTRIES), so the drums leave now and then.
2. **SEND FX 1** on **ECHO**, its MIX at 127. Track 1's **FX SEND** at 0: the skank is dry.
3. **MODS**, mod 1: **T1 EOC** to **T1 FX SEND**, **+100**, tapped to **^** (a GATE). Each cycle of track 1's LFO opens
   the send for an eighth of the cycle; the echo's repeats ring on after it closes.
4. Mod 2: **T1 S&H** to **T1 LFO RTE**, about **+40**, and track 1's LFO with SYNC **OFF** and a slow RATE: each cycle
   has its own length, so the throws come at uneven gaps.
5. Mod 3: **T4 IN** to **M1 AMT**, **-100**, made a scaler (**OCT-** held, **KNOB 3** right: **M1\*** on the row). While
   the drums play it closes mod 1; while they are out the throws get through. With Entries' STYLE on FADE it closes as
   the drums fade back in.

For a dub tail that swells, add **T4 IN** to **SF1 CHR** at **-30**: more repeats while the drums are out.

## A swell while the drums are out (SLOPE, Cosmati)

A pad that opens up each time Entries takes the drums out, then closes again: one slope of the LFO, started by the
drums leaving. Cosmati and Andamento only (the LFO's SLOPE waves, TRIG ONCE and LFO RST).

1. Track 2 plays a pad; track 4 the drums. **ENTRIES** on (GLO > ENTRIES), so the drums leave now and then.
2. Track 2's **LFO**: WAVE **LOG**, **SKEW** about **110** (a long rise, a short fall), SYNC **2BAR**, TRIG **ONCE**,
   POL **UNI**. It now runs one two-bar swell and rests at the bottom.
3. **MODS**, mod 1: **T4 IN** to **T2 LFO RST**, **-100**, OFFSET **+100**. While the drums play it sits at 0; when
   they leave it jumps to 100 %, past half, and starts the swell.
4. Mod 2: **T2 LFO** to **T2 CUTOFF**, about **+60**, tapped to **+**: the filter follows the swell.

To answer the swell, add **T2 EOC** to **T3 LFO RST** at **+100**, with track 3's LFO also on TRIG ONCE: the moment
track 2's swell ends, track 3's starts. On the FM-1 the LFO plays as a TRI on NOTE and the LFO RST mod is left out.

## A melody that steps on another track's notes (CLOCK, 3.5)

A mod onto **CLOCK** makes a generator step on a gate's edges instead of its own DIV.

1. Track 1 plays a sparse generator. Track 3 plays a generator (TURING on BELLS).
2. **MODS**: a mod from **T1 GATE** to **T3 CLOCK**, **+50**. Track 3 now plays a step on every second note of track
   1, and never on its own.
3. **+100** is every note, **+33** every third. A **negative** amount steps when the note ends. DIV on PATTERN is
   still the step's length and the fastest it steps.

Two tracks that play together without sharing a grid: the melody follows the other player's hands. STOP and PLAY start
it again from the first step.

## A part that comes and goes (PLAY, 3.5)

**PLAY** is a destination on each track: while the mods on it reach half, the track is heard; under half it plays on
unheard (so tracks that follow it keep their place). One GATE cord makes a gated voice.

1. Track 2 plays a generator (MARKOV).
2. **LFO** on track 2: **WAVE SQR**; **LFO 2**: **SYNC 2BAR**, **TRIG FREE**. Leave the LFO DEST depths at 0.
3. **MODS**: a mod from **T2 LFO** to **T2 PLAY** (near the end of track 2's destinations), **+100**; tap **OCT+**
   twice for **^**. Track 2 is heard for two bars, silent for two.

For a part that arrives on no schedule, use `T2 TIDE 2^ -> T2 PLAY` instead (tap OCT+ twice for ^): it comes in for a
few minutes and goes. More in [GENERATIVE.md](GENERATIVE.md#a-voice-that-comes-and-goes-with-the-tide).

## A pattern that turns round on a gate (DIR, 3.5)

A STEP pattern has a direction (FWD, BACK, PEND, RAND, DRUNK) and a mod can move it.

<p align="center"><img src="assets/gallery/pattern_dir.png" alt="PATTERN's sheet, Direction FOLD" width="240"></p>

1. Track 3 on **STEP** with a short line written on **NOTES** (LEN 8 on PATTERN).
2. Track 2 **LFO**: **WAVE SQR**; **LFO 2**: **SYNC 2BAR**, **TRIG FREE**.
3. **MODS**: a mod from **T2 LFO** to **T3 DIR**, **+20**; tap **OCT+** twice for **^**. Each 20 % of move is one
   direction along the list: while the gate is high the line plays BACK, then FWD again.

**+40** reaches PEND. Without the GATE, `T2 S&H -> T3 DIR` picks a new direction from the LFO's random values. DIR is
read at each step and never moves the playhead; a generator track does not use it. On 3.4.1 the direction is set on
the pattern's sheet, with no mod.

## Steps, not sweeps (HOLD, 3.5)

A HOLD mod takes its source once and keeps it, as a sample and hold: a slow source turns into steps.

1. **MODS**: a mod from **T1 TIDE 3** to **T1 CUTOFF**, **+50**. Tap **OCT+** three times: **=**, HOLD. The cutoff is
   taken on the first step of each bar and stays.
2. Clock it by another voice instead: hold **OCT-** on the mod and turn **KNOB 1** to **HOLD ON T2 NOTES**. Now it
   takes a new place on every note track 2 plays.
3. Try `T3 DRIFT=` to **T3 PAN**, held on T2's notes too.

A held mod onto DIR or a generator's setting changes the line on the bar line. The long version:
[GENERATIVE.md](GENERATIVE.md#a-sample-and-hold-clocked-by-another-voice).

## A cord that opens and closes (scaling a mod, 3.5)

A mod of mods normally adds to another mod's amount. Hold OCT- and it scales instead, like a VCA on the cord.

<p align="center"><img src="assets/gallery/mods_new.png" alt="MODS: a GATE turns mod 2's amount (M2*)" width="240"></p>

1. **MODS**: mod 3 from **T1 LFO** to **T1 CUTOFF**, **+60**: a plain filter sweep.
2. Mod 4 from **T2 GATE** to **M3 AMT** (after the send effects in KNOB 3's list), **+100**. Hold **OCT-** on mod 4
   and turn **KNOB 3** right: the row shows **M3\***.
3. Mod 3 now moves the filter only while track 2 plays; the sweep keeps its own amount. A **negative** amount closes it
   instead (a duck).

`T4 ENV` as the scaler shapes the sweep with each of track 4's notes. KNOB 3 left adds again. A gate on a mod is also
in [GENERATIVE.md](GENERATIVE.md#long-gates) (Try next). On 3.4.1 the same cords add instead.

## A brake for the whole patch (MOD DEPTH, 3.5)

One control for how much of every mod plays, 0 to 100 %. At 0 the patch is dry; at 100 (the default) it is as you set it.

1. Any patch with a few cords, playing.
2. **GLO** for PERF (the page after MIXER); hold **OCT+** for PERF's sheet: **Mod depth**, **KNOB 2**. Turn it down to
   hear the patch settle.
3. To play it with a knob: **MODS**, a mod from **MACRO 1** to **MOD DEP** (the end of KNOB 3's list), **-100**. On
   PERF, **KNOB 1** up now takes the patch to dry.

Offsets and a GATE's threshold stay put; a cord onto MOD DEP is not scaled by it. A **GATE** onto FILL at 100 % stops
holding FILL once the depth is under 50 %. For the feedback version, see
[GENERATIVE.md](GENERATIVE.md#a-brake-for-any-feedback-patch).

## A strummed chord pad (STRUM, 3.5)

A chord whose notes start a little apart, as a played one.

<p align="center"><img src="assets/gallery/chord_strum.png" alt="CHORD with OCT- held: STRUM 40 ms, DOWN" width="240"></p>

1. Track 1 (GLASS PAD): GEN, MODE **CHORD**, **PROG POP**, **BARS 1**, **HIT HOLD**.
2. Hold **OCT-** on GEN: **KNOB 2** **STRUM 100** (OFF, 1 to 250 ms: by 1 up to 10, by 5 up to 60, then by 10),
   **KNOB 3** **DIR UP** (DOWN or ALT as well).
3. Hold **OCT+** on GEN for its sheet: **Chord** **SUS2**, **ADD9**, **MAJ6** or **7SUS4**, fixed shapes on any
   note, in place of triads.
4. HIT **BEAT** or **STEP** with **STRUM 20** and **DIR ALT** gives guitar-like stabs. A short stab strums tighter, and
   all the notes end together.

MIDI OUT sends the notes spread too. On 3.4.x the chords play together, and SUS2, 7SUS4, ADD9 and MAJ6 as power chords.

---

## Tessera MIDI: drum machines and synths

These need **Tessera MIDI** (choose it in the installer) and gear with MIDI: a drum machine, a synth or two. No modular.
**MIDI SETUP** is in the menu (hold HOME); SELECT turns through its pages. On the sheets (OCT+ held), KNOB 1 picks the row
and KNOB 2 changes it. The [Tessera MIDI manual](MIDI.md) has every setting.

### A drum machine and two synths from one hub

1. Plug the FM-1 into a powered hub's upstream port and your gear into its other ports. At start, answer **TURN ON USB
   HOST?** with OCT+. Gear with DIN or TRS MIDI goes through a USB-MIDI cable.
2. **MIDI SETUP > MIDI OUT**: set track 4 (the drum track) to the drum machine's channel, often 10, and tracks 1 and 2 to
   your synths' channels. Hold **OCT+** there and set each track's **Port** to its own device, so two machines on the same
   channel don't answer together.
3. Give them something to play: track 4 MODE **ATLAS**, track 1 **TURING**, track 2 **CHORD**. Press PLAY.
4. A drum plays the wrong sound? Select track 4, then **SEQ > LANE**: a black key picks the drum, KNOB 1 **NOTE** its note
   on your machine.
5. **MIDI SETUP > CLOCK**: KNOB 2 **CLK** on. Your gear's own sequencers, arps and delays now follow Tessera's tempo.
6. Nothing sounds? **MIDI SETUP > MONITOR** shows each note going out, with its channel.

### A steady shaker over a moving groove (LANE's EUCL)

1. Track 4 on MODE **ATLAS**, a groove you like.
2. **SEQ > LANE**: a black key to pick a drum ATLAS isn't playing (RIM, BELL, TOM ..), and its **NOTE** if your machine
   needs another.
3. **LANE+**: KNOB 1 **EUCL 5**. Five hits now spread evenly over the lane, on top of the groove.
4. **LANE**: KNOB 3 **LEN 12**. The lane comes round every 12 steps against ATLAS's 16, so it lands somewhere new each bar.
5. Change X, Y or DENS: the groove moves and the lane stays as it is.

### A bass between the kicks (NOKICK)

1. Track 4 on MODE **ATLAS**, track 2 on **CHORD**, the bass on **track 5**: MODE **TURING**.
2. Track 5, **TWEAK**: KNOB 4 **FOLLOW T4**. Hold **OCT-** and turn KNOB 3, RHYTHM, to **NOKICK**. The bass keeps its own
   line but never lands on a kick.
3. **SEL > SCL**: KNOB 3 **QNT CHRD**, so each note moves to the nearest one of track 2's chord, and KNOB 4 **TRN** down an
   octave or two.
4. **AFTER** in place of NOKICK plays only the step after each kick: a rolling techno bass.
5. Move ATLAS's X and Y: the bass makes way for the new kicks by itself.

On Tessera MIDI 1.1 and earlier the bass has to be on a higher track than the drums, as here, or it hears each kick a step
late; and it takes its notes from the drum hits, which is why QNT CHRD matters there (leave TRN at 0).

### A pad that ducks on the kick (MAKE BED, or a bus)

A sidechain pump, for synths with no sidechain input.

**On the kick, the quick way.** It needs an ATLAS track for the kicks, and a pad on track 3.

1. **LFO**, tap to **BREATH**, and hold **OCT+** for its sheet.
2. **Bed** to **T3**, **Style** to **DUB**. Tessera writes the mods: the pad's volume (CC 7) drops on each kick and is back
   an eighth note later, and its filter (CC 74) opens and closes slowly.
3. **Amount** sets how deep: at 100 % the volume halves on each kick.

**On any track's notes.** To duck on a snare, or on a chord stab, make one mod on **LFO > MODS**: source **T2 HITS** (the
track that ducks it), destination **T3 CC**, its number 7 (OCT- held, KNOB 3), amount **−50 %**. The volume rests at full and
halves on each of track 2's notes; −100 % drops it to nothing.

On Tessera MIDI 1.1 and earlier that mod sends 0 all the time and the pad stays silent. There, build it from three mods
(KNOB 2 picks the mod), with a bus to keep the volume up in between:

| Mod | Source | Destination | Amount |
|---|---|---|---|
| 1 | `--` | **BUS A** | +100 % |
| 2 | **T2 HITS** | **BUS A** | −100 % |
| 3 | **BUS A** | **T3 CC** 7 | +100 % |

### A plant on two synths (GROW)

1. Track 1: MODE **GROW**. KNOB 2 **PLANT FERN**, KNOB 3 **GEN 3**, KNOB 4 **ANGLE 2**.
2. **FX > ROUTE**, hold **OCT-**: **VEL AT** all the way right, past 127, to **GEN**, and **VEL CH** to your second synth's
   channel. The trunk plays the first synth, the branches the second.
3. Both synths must hear the track: leave **PORT** on **ALL**, or put them on one device.
4. Hold **OCT+** on GEN and set **Age** to **EVERY 4**: the plant grows a generation after every four times through, so a
   short motif turns into a long branching line over the minutes.
5. **CELLS** works the same way: the notes that have just come alive go to the second synth.

### Two lines that leave each other room

1. Two busy tracks, a bass on track 1 and a lead on track 2, each on its own generator.
2. Track 2: hold **OCT+** on GEN for its sheet, **Fill gaps** to **T1**. The lead now plays only where the bass rests.
3. Too strict? **Fill gaps** OFF and **Make room T1** instead: the lead thins out as the bass gets busy, and fills back in as
   it goes quiet.
4. A pad on track 3: **Keep out T2** moves any of its notes that would rub against one the lead is holding.

### One synth that sounds like four (PC SEQ)

For a synth that changes patches quickly, such as a Digitone.

1. Put four sounds that belong together in four programs: a pluck, a bell, a bass, a noise.
2. A track on a simple line: MODE **EUCLID** or **TURING**. Set it to the synth's channel.
3. **FX > PC SEQ**: KNOB 1 **STEPS 4**, KNOB 2 **EVERY 1**. KNOB 3 **STEP** picks each step, KNOB 4 **PROG** its program.
4. Each note now has the next sound. An odd number of STEPS against the line's LEN keeps the pairing moving.
5. Notes cut off or late? Try **EVERY 4** or more: some synths need a moment to change.

### A crossfader that follows the piece (SCENES)

1. **EDIT > HOME KNOBS**: give each track's four knobs the CCs you would reach for, such as filter, decay and reverb send.
2. **GLO > SCENES**: KNOB 1 **A 1**, KNOB 2 **B 2**. Turn KNOB 3 **XFADE** all the way left, then go to HOME and set the knobs
   for a sparse, dark mix. That is scene A.
3. Back on SCENES, XFADE all the way right, then set HOME's knobs for the full, bright one. That is scene B.
4. Turn XFADE: every filter, decay and send on every synth moves together.
5. Let the piece do it: **GLO > CHAIN**, **FORM ABAC**, then SCENES' KNOB 4 **FOLLOW** to **4 BAR**. Each time the form moves, the
   mix glides to its scene over four bars.

### A techno track in a few turns (the genre FORMs)

1. Four tracks: **ATLAS** on track 4, a bass on track 5 (NOKICK or AFTER, [above](#a-bass-between-the-kicks-nokick)), a
   **CHORD** stab on track 2, a lead on track 3.
2. **GLO > CHAIN**, hold **OCT+**: **Form** to **TECHNO**, then press OCT+. It writes the sections and which tracks play in each:
   A the groove, B the peak, C the break with the drums and bass out.
3. **Its feel**, and OCT+ again: 130 BPM, ATLAS's techno bank and a build. Both rows are red because they overwrite what was
   there, so save first if you want it back.
4. **Build roll** to **T4**: before the peak the drums roll, faster and faster, and the kick drops out for the last bar.
5. **LFO > MODS**, a free mod: source **BUILD**, destination **T3 CC**, 100 %, its number (OCT- held, KNOB 3) your synth's
   **reverb send** or **resonance**. It rises through the build and is 0 the rest of the time, so a filter cutoff would stay
   shut in between.
6. Press PLAY. Try **HOUSE**, **DNB** or **DUB TECHNO** on the same four tracks.

### Transpose the whole set from a keyboard (KEY TRNS)

1. A MIDI keyboard on the hub, on a channel no track uses, such as 16.
2. **MIDI SETUP > KEY TRNS**: KNOB 1 **IN 16**.
3. Press D4: every track but the drums moves up two semitones. C4 brings them home.
4. **RUN** (KNOB 3) **HELD**: those tracks play only while you hold a key, and come back on the beat. The drums play on, so
   you can drop everything else out with one finger.

### A Volca or a Pocket Operator in time (AUDIO CLK)

1. A cable from the FM-1's headphone jack to the Volca's or Pocket Operator's SYNC IN.
2. **MIDI SETUP > AUDIO CLK**: KNOB 1 **RATE PO**, KNOB 2 **RIGHT OFF**.
3. Turn the FM-1's volume all the way up and press PLAY. If it misses beats, raise **WIDTH**, then try **INV**.

### Arrange on the FM-1, with no computer (GLO > MAP)

Needs Tessera MIDI 1.1 or later.

1. **GLO > CHAIN**: **FORM ABAC**. **GLO > ENTRIES**: KNOB 1 to about **40 %**.
2. **GLO > MAP**: the whole piece, a row a track. KNOB 1 moves a marker along it; stop it in a **B**.
3. KNOB 2 to the drums, KNOB 3 to **OUT**: they are out of every B. KNOB 2 to the lead, KNOB 3 to **FADE**.
4. KNOB 4 makes that section longer or shorter.
5. Press **OCT+** to play from the marker, so you hear the change without waiting for it. With CLOCK OUT on, gear that follows
   Song Position goes to the same bar.
6. Hold **SAVE** to keep it. For a larger map, with the energy curve to draw, see
   [A ten-minute piece from the computer](#a-ten-minute-piece-from-the-computer-the-web-editors-map).

---

## Tessera MIDI: crow, Just Friends and W/

These need **Tessera MIDI** (choose it in the installer) and a monome **crow** on the USB host's hub; Just Friends and
W/ connect to crow's ii header. The pages are on **MIDI SETUP** (hold HOME for the menu, then MIDI SETUP; SELECT turns
through its pages). The [Tessera MIDI manual](MIDI.md#crow-just-friends-and-w) has every setting.

### A modular voice from a track

1. **CROW**: KNOB 1 to output **1**, MODE **PITCH**, FROM **T1**. Patch output 1 to your oscillator's 1 V/oct input.
2. KNOB 1 to output **2**, MODE **ENV**, FROM **T1**. Patch it to a VCA or a low-pass gate. (crow 3 or later; on an
   older crow use **GATE** into the module's own envelope.)
3. Hold **OCT-** and set **REF** to the note your oscillator plays at 0 V (C4 if you tuned it there).
4. Track 1 plays it: steps, a generator, the arp. The envelope follows the track's **ENV** page (ATK, DEC, SUS, REL).
5. For legato glides, set output 1's **SLEW** to about 20: tied notes glide, a note after a rest jumps.

### Just Friends as a six-voice chord synth

1. Just Friends' MODE switch on **SUSTAIN**, its RANGE switch on **SOUND**.
2. A track with chords: SEQ > GEN, MODE **CHORD**.
3. **CROW II**: KNOB 1 TO **JF**, KNOB 2 NOTES **HELD**. Just Friends' six voices ring once as its synth mode comes
   on, then play the chords, the oldest note giving way when a seventh comes.
4. For plucked chords, NOTES **PLUCK** and Just Friends' switch on **TRANSIENT**: no note-offs, each voice rings out.
5. Velocity sets each voice's level: FX > FEEL's **VEL** at 0 keeps the generator's dynamics.

### A line a voice: Just Friends as six monosynths

1. Up to six tracks, each with its own line (a TURING, a bass with FOLLOW, an AWAKE ...).
2. **CROW II**: select each track with ALGORITHM and set TO to its own voice: **JF 1**, **JF 2**, **JF 3** ...
3. Each track now plays only its voice, so a bass on JF 1 never steals the melody's voice on JF 6.

### A fat unison bass on Just Friends (JF UNI)

1. Just Friends' MODE switch on **SUSTAIN**, its RANGE switch on **SOUND**.
2. A bass track: SEQ > GEN, a low line (a TURING, or a bass with **FOLLOW**).
3. **CROW II**: KNOB 1 TO **JF UNI**. Every note plays on all six voices at once, one big voice; the last note
   played is the one you hear.
4. JF's own knobs shape the stack: RAMP and CURVE for the tone, and Tessera's VEL for the level.
5. On W/, **W/ UNI** stacks its four voices the same way.

### Just Friends as a drum kit (JF KIT)

1. Just Friends' MODE switch on **TRANSIENT**, RANGE on **SOUND**. TIME sets the pitch, INTONE spreads the six
   channels apart, RAMP and CURVE the click and decay.
2. A drum track, or any track running MODE **ATLAS**.
3. **CROW II**: KNOB 1 TO **JF KIT**. Tessera turns JF's synth mode off; lanes 1 to 6 (kick, snare, ...) now
   ping JF's channels IDENTITY to 6N, at the velocity, so ATLAS's accents and ghost notes come through.
4. On a melodic track instead, C3 to F3 play channels 1 to 6, and again each six semitones up and down.
5. While a track is on JF KIT, other tracks set to JF send nothing (JF is out of synth mode). W/ keeps playing:
   W/ on the bass, JF on the drums.

### W/ that opens as the piece builds

1. A track to **W/** on CROW II (W/ in its synth mode), NOTES **PLUCK**.
2. **ARP**, tap to **ENERGY**, and turn **ARC** to about 50: the piece swells and thins over minutes.
3. **LFO > MODS**, a free mod: KNOB 1 source **ENERGY**, KNOB 3 destination **W/FM** (under PROJECT), KNOB 4 about
   60 %. The busier the piece, the brighter W/.
4. A second mod: source **ENERGY**, destination **W/LPG**, about 40 %: longer tails at the peaks, short plucks in the
   quiet parts.

### Just Friends' RUN from the form

1. Just Friends playing from a track (as above), then a mod: source **SECTION**, destination **JF RUN**, 100 %.
2. Set GLO > CHAIN's **FORM** to **ABAC**. Tessera turns Just Friends' RUN mode on, and each section (A, B, C) gives
   it its own RUN voltage, so its timbre changes on the section lines.
3. For a slow sweep instead, use the track's **LFO** as the source, at a slow RATE.

### Resets and triggers that follow the form

A sequencer or a Teletype script that knows where the piece is:

1. **CROW**: an output, MODE **RESET**, FROM **SECT**. It fires at PLAY and at each new FORM section. Patch it to a
   sequencer's reset input, so its pattern starts again at every A, B and C.
2. Another output, MODE **RESET**, FROM **PHRASE**: a trigger on every phrase line (GLO > CHAIN's PHRASE sets how
   many bars). Into a Teletype trigger input, its script runs at each phrase.
3. **ENTRY** fires each time ENTRIES takes a track out or brings one in; **LOOP T1** to **T8** each time that
   track's STEP pattern starts again: a reset for a module that should follow a pattern of odd length.

### A clock that keeps to the bar

1. **CROW**: an output, MODE **CLOCK**, FROM **1/16** into a clocked sequencer; another, FROM **BAR**, into its reset
   or a slow divider.
2. For swung modular parts against Tessera's straight ones, try **1/8T** or **1/16T**: the triplets meet the bar
   lines, so everything comes back together on the one.
3. Every division counts from the bar lines, not from the last pulse, so a song position or a CHAIN jump never puts
   the modular out of phase.

### Marbles plays Tessera (CV in as notes)

1. Marbles' **X1** into crow's input 1, its **t1** into input 2.
2. **CROW IN**: KNOB 1 **NOTE T3**, KNOB 2 **GATE**.
3. Each gate on t1 plays X1's voltage as a note on track 3, held while the gate is high, through the track's
   **QUANT** and its chord: Marbles' random voltages come out in Tessera's key, on the track's MIDI channel.
4. With KNOB 2 OFF, each new voltage plays a note and ends the last.

### A modular LFO that moves Tessera

1. An LFO (or a Maths, a Triple Sloth ...) into crow's input 1. **CROW IN**: KNOB 1 **CV**.
2. **LFO > MODS**: source **CROW 1**, destination anything: a generator's density, the arp's rate, a CC on another
   synth. The modular now plays a part in the patch.

### In tune in eight seconds (TUNER and AUTO)

1. **CROW**: output 1 on **PITCH** from your track, patched to the oscillator's 1 V/oct input.
2. Patch the oscillator's output into crow's **input 1** too.
3. Tune the oscillator's coarse knob close to the REF note (C4 unless you changed it), by ear or with your rack's
   tuner. Then open **MIDI SETUP > TUNER**: it says **SIGNAL ON IN 1** once crow hears the oscillator.
4. KNOB 1 **OUT** on **1**, then turn **KNOB 2** right: crow plays three voltages, listens, and sets output 1's
   TRIM and STRETCH. **BEFORE** and **AFTER** show the worst cents off, before and after.
5. Patch the oscillator back to your mixer. The tuning is saved with the project.

### A ten-minute piece from the computer (the web editor's Map)

Four to eight tracks that each sound right on their own, and nothing arranged yet. No crow needed.

1. Plug the FM-1 into the computer (USB HOST off), open
   [Tessera MIDI's web editor](https://rastapopolix.github.io/tessera/webapp/editor-midi/), **Connect**, and switch on
   **Edit the FM-1**. Open the **Map** tab.
2. Under **CHAIN**, set FORM to **ABAC**. Under **PIECE**, set LENGTH to **10**. Under **ENTRIES**, turn ENTRIES up to
   about **40 %**. The map now shows a whole piece, with tracks coming and going.
3. In the **Each track** table, give each track its ROLE, and **ANCHOR** to one that should never stop (a drone, a
   hat).
4. On the map, click the drums and the bass inside a **B** section until both show **O**: they drop out of every B.
   Click the lead in **C** until it shows **F**: it fades in and out there.
5. Set PIECE's SHAPE to **USER** and drag the energy curve: low at the start, a dip for the second B, its top near the
   end.
6. Press PLAY on the FM-1 and watch the map follow. **Undo** steps back, **Discard** puts everything back, **Apply**
   keeps it. Then hold **SAVE** on the FM-1.

### Two modular voices in one turn (CROW's SET)

1. Select track 1 (ALGORITHM), then on **CROW** hold **OCT-** and turn KNOB 1 to **2 VOICE**. Let OCT- go.
2. Outputs 1 and 2 are now track 1's PITCH and GATE, outputs 3 and 4 track 2's. Patch two oscillators and two
   envelopes (or two low-pass gates).
3. **2V ENV** gives crow's own envelopes in place of the gates (crow 3 or later); **CLK RST** turns crow into a clock
   and reset source for the rest of the modular.

---

## Tips

**Getting the most out of Tessera**

- Start small: one generator and one drum track. Add a layer only when the first ones sound right; four busy tracks
  at once are hard to judge.
- Pick the scale (**SCL**) early. Every generator plays in it, so it sets the mood more than any other setting.
- Keep what you like before you experiment: note the seed on **ROLL**, hold **REC** to print a line into steps, or
  save the project.
- Movement is more interesting when it is slow. A TIDE or a slow LFO on a filter or a send, at a small amount, keeps
  a loop alive for much longer than a fast one.
- When EVOLVE wanders too far, turn up **GRAVITY** (OCT- on EVOLVE) rather than turning EVOLVE off: it still moves,
  but comes home.
- A drone or a bass that should stay steady through ENERGY's tide: hold OCT- on ENERGY and set **DEPTH 0** on it.
- A track at SOUND OFF (OCT- held on GLO > MIDI OUT) is a free modulation lane: its GATE and NOTE (a generator's or a
  written STEP pattern's) and a generator's CV still drive mods on the other tracks.
- For long pieces, try the plan on a short PIECE LENGTH first, to hear the whole shape, then make it longer.
- Crackles mean the FM-1 is out of breath: lower **BUDGET** (GLO > SYSTEM) or thin the busiest track.

**Finding your way**

- Every knob's job is in the [MANUAL](MANUAL.md) under its page, and every parameter in the
  [parameter reference](docs/PARAMETERS.md).
- **EDIT** on an EDIT page opens the map of the sound's pages: KNOB 1 across, KNOB 2 down, OCT+ opens. Any other
  page button leaves it for its own page.
- In lists (the menu, SCL, VOICE, sheets), **KNOB 1 picks the row and KNOB 2 changes it**.
- Prefer the left knob for picking tracks? MENU > **TRACK KNOB LEFT**.
- The large value at the foot of the screen covering what you want to watch, or too small to read from where you
  stand? MENU > **LARGE VALUE**: AUTO (the default) shows it only on pages without a picture, ON on every page, OFF
  never. The knob's own column always shows its value.
- Hold **GLO** and turn **PRESETS** to change the selected track's sound from any page. The sound's name shows large
  while GLO is held; let go to carry on where you were.

**Building up live**

- MENU > **MUTES BAR** (or PHRASE) puts your mutes on the beat, so you can press early and let it land.
- **MIDI LEARN** in the menu puts any knob on your controller, and remembers it after power-off.
- Add tracks while the others play: a generator you pick on another track **joins in time**, on the same beat and
  bar, so a drum groove dropped under a playing chord lands right.

**Seeds and repeatability**

- The small number on **ROLL** is the track's seed. Note the ones you like: the same seed with the same settings
  always plays the same line.
- **PLAY** restarts every generator's random choices, and TIDE and SWARM, from the top: with EVERY OFF a project
  sounds the same every time. Set EVERY to let it drift.
- On TURING, **PROB 0** (Lock) freezes the loop you are hearing; turn it up a little to let it evolve again.

**Mods**

- A **PERF** macro is a source for as many mods as you like: one knob on GLO > PERF can move a whole
  build.
- Hold **FX** and turn a knob for the quickest mod: it makes the cord for you. Turn SELECT while FX is held to pick
  another source.
- A cord with no source (`--`) is a fixed offset: use it to set things that have no knob, such as **C AUTO**.
- A knob with a mod on it shows a moving mark: you can see what the cords are doing without opening MODS.
- **OCT+** on MATRIX jumps straight to that cord in MODS.
- **3.5:** hold **OCT-** on MODS to see what the picked mod does: its move over time (a line) over its source
  (faint dots), a GATE's threshold as a wedge at each edge. Let go and the rows come back. Turn **KNOB 4** while
  holding to move a threshold and watch the gate follow. Hold **OCT+** there for the MIX buses.
- **3.5:** a bus (BUS A, BUS B) is a mixer of mods you can use as one source: send several cords in, or one
  envelope out to many places, and set the amounts once. Its **Mode** SUM, MAX, MIN or DIFF is OR, AND and XOR for gates.
- A mod's **+-** moves both ways from the knob, **+** only up; the bar shows which. It is the mod's own setting, not
  the LFO's POL. The lists name each source and destination with its track (**T2 GATE**).

**Saving and safety**

- **SAVE + REC** saves the project to its slot at once (stopping playback first).
- **EDIT held + OCT-** undoes, **+ OCT+** redoes.
- If your FM-1 crashes with the standard firmware, use the `-1core` build. After a crash, MENU > ABOUT shows what
  happened until power-off: please add a photo of it to a bug report.
