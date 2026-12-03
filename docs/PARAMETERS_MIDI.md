# Parameters: Tessera MIDI

Every setting of Tessera MIDI, the build for driving other gear (no sound of its own, 8 tracks), with its number, generated from `firmware/src/pid.c` by `tests/pid_test.c` built as Tessera MIDI (`PID_UPDATE=1 sh tests/run_tests.sh` rewrites it; the suite fails when it is out of date). The numbers are the same as the standard build's ([PARAMETERS.md](PARAMETERS.md)); the MIDI pages' settings are numbered 0x2BC and up. Some of Melodee's track numbers hold a MIDI setting here (ECHO, STRUM ..): the name says which. The mods are as in the standard build, without the sound's destinations, and with CROW 1, CROW 2 and XFADE as sources.

## Track settings (one value per track)

| ID | Name | Range | Default | What it does |
| --- | --- | --- | --- | --- |
| 0x000 | LEVEL | 0 to 127 | 104 | The track's volume in the mix. |
| 0x001 | ENV ATTACK | 0 to 127 | 10 | How long a note takes to reach full level. |
| 0x002 | ENV DECAY | 0 to 127 | 70 | How long it then takes to fall to SUSTAIN. |
| 0x003 | ENV SUSTAIN | 0 to 127 | 90 | The level a held note stays at. |
| 0x004 | ENV RELEASE | 0 to 127 | 60 | How long a note takes to fade once let go. |
| 0x005 | ENV CC | 1 to 119 | 74 | The CC the envelope sends on the track's MIDI channel, each note starting it again: 74 is often brightness, 1 the mod wheel. |
| 0x006 | ENV CC DEPTH | -64 to 63 | 0 | How far the envelope moves its CC from BASE, up or (below 0) down. 0: no CC sent. |
| 0x007 | ENV CC BASE | 0 to 127 | 0 | The CC's value with the envelope at rest. |
| 0x008 | RECORD QUANTIZE | OFF, 1/4, 1/8, 1/16, 1/32, 8T, 16T, 1/2, 1/1, 2BAR, 4BAR | OFF | Moves a recorded take onto this grid when recording ends; OFF keeps the timing as played. |
| 0x009 | LFO RATE | 0 to 127 | 60 | How fast the track's LFO moves. |
| 0x00A | LFO WAVE | SIN, TRI, SAW, SQR, S&H, SLOPE, EXP, LOG | SIN | The LFO's shape: sine, triangle, saw, square, a random step each cycle (S&H), or a SLOPE: a rise and a fall, straight, EXP or LOG. On the FM-1 a SLOPE plays as TRI. |
| 0x00B | LFO PHASE | 0 to 127 | 0 | Where in its cycle the LFO starts. With a SLOPE wave it is SKEW: where the top is, from straight up and a long fall (0), a triangle (64), to a long rise (127). |
| 0x00C | LFO FADE | 0 to 127 | 0 | How long the LFO takes to fade in after a note starts. |
| 0x00D | LFO CC | 1 to 119 | 1 | The CC the track's LFO sends on its MIDI channel: 1 is often the mod wheel. |
| 0x00E | LFO CC DEPTH | -64 to 63 | 0 | How far the LFO swings its CC either side of BASE. 0: no CC sent. |
| 0x00F | LFO CC BASE | 0 to 127 | 64 | The CC's middle: where the LFO swings around. |
| 0x010 | LFO TO LEVEL | 0 to 127 | 0 | How far the LFO moves the level (tremolo). |
| 0x011 | ARP MODE | OFF, UP, DN, UPDN, RND, ORD, REPEAT, DNUP, RND1, SHUF, CONV, DIVG, THUMB, PINKY | OFF | The arpeggio: UP, DN down, UPDN up then down, DNUP down then up, RND a new random note each step, RND1 one random order kept until the held notes change, ORD as the keys were pressed, REPEAT the last note, SHUF a new order each time round, CONV from the outside in, DIVG from the middle out, THUMB the first note between each of the others, PINKY the last; OFF: none. |
| 0x012 | ARP RATE | 1/4, 1/8, 1/16, 1/32, 8T, 16T, 1/2, 1/1, 2BAR, 4BAR | 1/16 | How often the arpeggiator plays a note. Past 1/32: FAST, 10 to 60 notes a second. |
| 0x013 | ARP OCTAVES | 1 to 8 | 1 | How many octaves the arpeggio climbs through, 1 to 8 (in ARP+'s OCT MODE). |
| 0x014 | ARP GATE | 1 to 127 | 64 | How long each arpeggio note lasts, as a share of its step. |
| 0x015 | ARP SWING | 0 to 100 % | 0 | Delays every second arpeggio note, for a swung feel. ARP, OCT- held, KNOB 1. |
| 0x016 | ARP PROBABILITY | 0 to 127 | 127 | The chance each arpeggio note plays. ARP, OCT- held, KNOB 2. |
| 0x017 | ARP HOLD | OFF, ON | OFF | ON keeps the arpeggio going after the keys are let go. ARP, OCT- held, KNOB 3. |
| 0x018 | ARP ORDER | NOTE, PLAY | NOTE | NOTE: the held notes from low to high; PLAY: in the order they were pressed. MODE ORD always plays them as pressed. ARP, OCT- held, KNOB 4. |
| 0x019 | ROOT | 0 to 11 | 0 | The scale's key note. |
| 0x01A | SCALE | CHR, MAJ, MIN, DOR, MIX, PEN, MPEN, HARM, PHRY, LYD, LOC, MEL, BLUES, WHOLE, DIMHW, DIMWH, 5EDO, 7EDO, 9EDO, 10EDO, 13EDO, 14EDO, 15EDO, 16EDO, 17EDO, 18EDO, 19EDO, 20EDO, 21EDO, 22EDO, 23EDO, 24EDO, 26EDO, 27EDO, 29EDO, 31EDO, 34EDO, 36EDO, 41EDO, 53EDO, JI-MAJ, JI-MIN, JI-12, JI-7L, JI-7, HARM8, HARM16, PARTCH, HARRIS, PYTH, MT-1/4, MT-1/3, MT-1/6, WERCK3, KIRN3, VALLOT, YOUNG2, RAST-J, SABA-J, SHRUTI, SLENDR, PELOG, BP-ET, BP-JI, RAST, BAYATI, HIJAZ, SABA, HUSAYN, SIKAH, IN, YO, HIRA, IWATO, KUMOI, RYUK | CHR | The scale the keys and the generators play in. SCALES' USER family has four of your own, USER1 to USER4, made on the keys. |
| 0x01B | QUANTIZE | OFF, SNAP, WHITE, ALL, MPC, CHRD, HARM | OFF | How the keys meet the scale: OFF plays every key (a microtonal scale tunes the keys nearest its degrees; one of over 12 degrees: every degree, a key each), SNAP moves a note into the scale, WHITE puts the scale on the white keys, ALL and MPC lay it out over the keys or MPC pads; CHRD snaps the keys, MIDI and the generators to the nearest note of the chord a CHORD track plays (no CHORD track: as SNAP). HARM counts instead: each note of the scale up plays the next note of that chord up, the white keys from C4 on, so a scale run is an arpeggio that changes with the chords. Not OFF: KNOB 2 on NOTES moves a note by the scale's notes (CHRD, HARM: the chord's). Notes already written stay: Snap to scale in the pattern's sheet (OCT+ held) moves them onto the scale, once. |
| 0x01C | TRANSPOSE | -24 to 24 semitones | 0 | Moves the track's notes up or down by semitones. |
| 0x01D | PATTERN LENGTH | 1 to 64 | 16 | How many steps the track's pattern has. Each of its 8 patterns keeps its own. |
| 0x01E | PATTERN DIVISION | 1/4, 1/8, 1/16, 1/32, 8T, 16T, 1/2, 1/1, 2BAR, 4BAR | 1/16 | How long one step is. Each of the track's 8 patterns keeps its own. |
| 0x01F | PATTERN SWING | 0 to 100 % | 0 | Delays every second step, for a swung feel. Each of the track's 8 patterns keeps its own. |
| 0x020 | PATTERN GATE | 1 to 127 | 64 | How long each step's note lasts, as a share of the step. Each of the track's 8 patterns keeps its own. |
| 0x021 | MIDI ECHO | OFF, 1, 2, 3, 4, 5, 6, 7, 8 | OFF | Repeats each note the track sends, up to 8 times: an echo for any gear. OFF: none. |
| 0x022 | ECHO TIME | 1/32, 16T, 1/16, 8T, 16D, 1/8, 8D, 1/4, 10ms, 20ms, 30ms, 40ms, 50ms, 75ms, 100ms, 150ms, 200ms, 300ms, 400ms, 500ms | 1/8 | The time between the echoes: a part of the beat, 1/32 to 1/4 (T triplet, D dotted), or 10 to 500 ms whatever the tempo. |
| 0x023 | ECHO FADE | 0 to 100 % | 30 | How much softer each echo is than the one before, in %: 0 keeps them all as loud. |
| 0x024 | ECHO PITCH | -12 to 12 semitones | 0 | How far each echo moves, in semitones: 12 climbs an octave a repeat, 0 repeats the note. |
| 0x025 | VOICE MODE | POLY, MONO, LEG, UNI | POLY | POLY plays chords; MONO one note at a time; LEG(ATO) one at a time, a note played while one is held not starting again; UNI stacks detuned voices on one note. |
| 0x026 | GLIDE | 0 to 127 | 0 | How long a note takes to slide to the next. |
| 0x027 | PAN | -64 to 63 | 0 | The track's place from left to right. |
| 0x028 | MUTE | OFF, ON | OFF | ON silences the track; it keeps playing in time. |
| 0x029 | GLIDE MODE | RATE, TIME | RATE | RATE: the slide's speed is fixed; TIME: every slide takes the same time, however far. |
| 0x02A | NOTE PRIORITY | LAST, LOW, HIGH | LAST | Which note sounds in MONO when several are held: the last, the lowest or the highest. |
| 0x02B | VOICE ALLOCATION | ROT, REUSE | ROT | ROT gives each new note the next free voice; REUSE the free voice last nearest its pitch (smoother glides). |
| 0x02C | UNISON DETUNE | 0 to 127 | 40 | How far apart UNI's stacked voices are tuned. |
| 0x02D | STRUM | 0 to 84 | 0 | Spreads the notes of a chord out, this long apart, like a strummed guitar: a few ms tight, up to ~440 ms a slow roll. OFF: together. |
| 0x02E | STRUM DIR | UP, DOWN, RAND | UP | The order of a strum: UP low to high, DOWN high to low, RAND a new order each chord. |
| 0x02F | MIDI VELOCITY | 0 to 127 | 0 | Every note the track sends at this velocity. 0: as played. |
| 0x030 | MIDI HUMAN | 0 to 100 % | 0 | Plays each note a little late (up to 20 ms) and softer or harder (up to 20), at random. |
| 0x031 | MOD 1 SOURCE | OFF, LFO, ENV, VEL, KEY, RAND, MODW, AT, EXPR, S&H, SLEW | OFF | MOD route 1: what moves the destination (LFO, envelope, velocity, key, random, the controllers). |
| 0x032 | MOD 1 DESTINATION | OFF, PITCH, CUT, SHP, AMP, PAN, RATE, VIB, E1, E2, E3, E4, E5, E6, E7, E8, DEPTH | OFF | MOD route 1: what is moved (pitch, filter, shape, level, pan, LFO rate or depth, the engine's own). |
| 0x033 | MOD 1 AMOUNT | -64 to 63 | 0 | MOD route 1: how far, and which way. |
| 0x034 | MOD 2 SOURCE | OFF, LFO, ENV, VEL, KEY, RAND, MODW, AT, EXPR, S&H, SLEW | OFF | MOD route 2: what moves the destination (LFO, envelope, velocity, key, random, the controllers). |
| 0x035 | MOD 2 DESTINATION | OFF, PITCH, CUT, SHP, AMP, PAN, RATE, VIB, E1, E2, E3, E4, E5, E6, E7, E8, DEPTH | OFF | MOD route 2: what is moved (pitch, filter, shape, level, pan, LFO rate or depth, the engine's own). |
| 0x036 | MOD 2 AMOUNT | -64 to 63 | 0 | MOD route 2: how far, and which way. |
| 0x037 | MOD 3 SOURCE | OFF, LFO, ENV, VEL, KEY, RAND, MODW, AT, EXPR, S&H, SLEW | OFF | MOD route 3: what moves the destination (LFO, envelope, velocity, key, random, the controllers). |
| 0x038 | MOD 3 DESTINATION | OFF, PITCH, CUT, SHP, AMP, PAN, RATE, VIB, E1, E2, E3, E4, E5, E6, E7, E8, DEPTH | OFF | MOD route 3: what is moved (pitch, filter, shape, level, pan, LFO rate or depth, the engine's own). |
| 0x039 | MOD 3 AMOUNT | -64 to 63 | 0 | MOD route 3: how far, and which way. |
| 0x03A | MOD 4 SOURCE | OFF, LFO, ENV, VEL, KEY, RAND, MODW, AT, EXPR, S&H, SLEW | OFF | MOD route 4: what moves the destination (LFO, envelope, velocity, key, random, the controllers). |
| 0x03B | MOD 4 DESTINATION | OFF, PITCH, CUT, SHP, AMP, PAN, RATE, VIB, E1, E2, E3, E4, E5, E6, E7, E8, DEPTH | OFF | MOD route 4: what is moved (pitch, filter, shape, level, pan, LFO rate or depth, the engine's own). |
| 0x03C | MOD 4 AMOUNT | -64 to 63 | 0 | MOD route 4: how far, and which way. |
| 0x03D | VELOCITY LOW | 1 to 127 | 1 | The softest velocity the track sends: every note's velocity is fitted between LOW and HIGH. |
| 0x03E | VELOCITY CURVE | LIN, SOFT, HARD | LIN | How the velocities spread between LOW and HIGH: LIN as played, SOFT the soft notes louder, HARD the soft notes softer. |
| 0x040 | PITCH LOW | 0 to 127 | 0 | The lowest note the track sends: a note below climbs by octaves until it is in. C-1: none. |
| 0x041 | VELOCITY HIGH | 1 to 127 | 127 | The hardest velocity the track sends. LOW over HIGH turns the velocities round. |
| 0x042 | PITCH DOUBLE | -24 to 24 semitones | 0 | Every note the track sends also this many semitones on: 12 an octave up, 7 a fifth. 0: none. Not on a drum track. |
| 0x043 | CC SMOOTH | 0 to 100 | 0 | Eases the track's ENV CC, LFO CC and the mods onto CC to each new value over this long, so the gear moves smoothly, not in steps. OFF: at once. |
| 0x044 | PITCH HIGH | 0 to 127 | 127 | The highest note the track sends: a note above falls by octaves until it is in. G9: none. |
| 0x046 | DOUBLE VELOCITY | 1 to 100 % | 100 | The doubled note's velocity, a % of the note's. |
| 0x047 | BEND RANGE | -1 to 22 | 0 | A microtonal scale's notes go out as the nearest semitone and, on a MONO or LEGATO track, a pitch bend for the rest: set this to the synth's own bend range (most: 2). |
| 0x04D | NUDGE | -20 to 20 ms | 0 | Everything the track sends goes out this many ms later, or earlier below 0, to line up gear that answers late. While a track is earlier, all the other MIDI waits that long instead. |
| 0x04F | CLOCK NOTES | OFF, 1/4, 1/8, 1/16, 1/32, PPQN | OFF | The track also sends the clock as notes on its channel, for a MIDI-to-CV module's gates: C2 a short note each 1/4 .. 1/32 or each clock pulse, C#2 held while playing (RUN), D2 at PLAY (RESET). TRANSPOSE moves all three. |
| 0x050 | STRUM CURVE | 27 to 227 % | 127 | How STRUM spaces a chord's notes in its time: 0 evenly, below 0 closer and closer (the strum speeds up), above 0 further and further apart (it slows down). |
| 0x051 | CHORD | OFF, DIA3, DIA7, MAJ, MIN, DOM7, MAJ7, MIN7, SUS4, POW, SUS2, 7SUS4, ADD9, MAJ6, 2NDS, 4THS, 5THS, 9TH, 11TH, 13TH, MIN9, DIM, AUG, M7B5, 6/9, USER | OFF | One key plays a chord: in the scale (DIA3, DIA7; 2NDS, 4THS, 5THS stacked) or a fixed kind (MAJ, MIN, 7ths, SUS4, POWER, SUS2, 7SUS4, ADD9, MAJ6, 9TH, 11TH, 13TH, MIN9, DIM, AUG, M7B5, 6/9: up to six notes); USER, a palette: key by key in the scale, the track's CHORD USER chords in turn, an octave up each time round (none yet: DIA3; with QNT off, a key outside the scale plays the chord of the scale note below it). OFF plays one note. |
| 0x052 | CHORD VOICING | CLOSE, OPEN, INV1, INV2, +OCT, DROP2, DROP3 | CLOSE | How the chord's notes are spread: close, open, an inversion, with the root an octave down, or DROP2 / DROP3 (the second or third note from the top an octave down). |
| 0x053 | MPC DEGREE | 1 to 12 | 1 | With QUANTIZE MPC: the scale degree the pad H02 plays. |
| 0x054 | DRUM KICK | 0 to 127 | 127 | The kick's level in the kit. |
| 0x055 | DRUM SNARE | 0 to 127 | 127 | The snare's level in the kit. |
| 0x056 | DRUM CLAP | 0 to 127 | 127 | The clap's level in the kit. |
| 0x057 | DRUM CLOSED HAT | 0 to 127 | 127 | The closed hi-hat's level in the kit. |
| 0x058 | DRUM OPEN HAT | 0 to 127 | 127 | The open hi-hat's level in the kit. |
| 0x059 | DRUM TOM | 0 to 127 | 127 | The tom's level in the kit. |
| 0x05A | DRUM RIM | 0 to 127 | 127 | The rimshot's level in the kit. |
| 0x05B | DRUM BELL | 0 to 127 | 127 | The bell's level in the kit. |
| 0x05C | LFO SYNC | OFF, 4BAR, 2BAR, 1/1, 1/2, 1/4, 1/8, 8T, 1/16, 16T, 1/32, 8BAR, 16BAR, 32BAR, 64BAR | OFF | Ties the LFO to the tempo: one cycle every bar, beat or step chosen, up to 64 bars; OFF runs at its own RATE. |
| 0x05D | LFO TRIGGER | NOTE, FREE, ONCE | NOTE | NOTE starts the LFO again with each note; FREE lets it run on; ONCE starts it as NOTE, runs one cycle and holds at its end, an envelope (EOC fires there). On the FM-1 ONCE plays as NOTE. |
| 0x05E | LFO POLARITY | BI, UNI | BI | BI moves both ways from the setting; UNI only one way. For this page's depths: a mod from the LFO has its own + or +- (OCT+ on MODS). |
| 0x05F | STEREO SPREAD | 0 to 127 | 0 | Spreads the track's voices from left to right. |
| 0x060 | FX 1 TYPE | OFF, PHASER, WIDTH, FORMANT, TAPE, SPIT, ECHO, ROOM, REVERB, CHORUS, FILTER, DRIVE, SYNC ECHO | OFF | The track's insert effect 1. |
| 0x061 | FX 1 MIX | 0 to 127 | 0 | How much of insert effect 1 is heard. |
| 0x062 | FX 1 RATE | 0 to 127 | 60 | Insert effect 1's speed (its time or size, by the effect). |
| 0x063 | FX 1 CHARACTER | 0 to 127 | 64 | Insert effect 1's character (its depth, decay or the like, by the effect). |
| 0x064 | FX 2 TYPE | OFF, PHASER, WIDTH, FORMANT, TAPE, SPIT, ECHO, ROOM, REVERB, CHORUS, FILTER, DRIVE, SYNC ECHO | OFF | The track's insert effect 2. |
| 0x065 | FX 2 MIX | 0 to 127 | 0 | How much of insert effect 2 is heard. |
| 0x066 | FX 2 RATE | 0 to 127 | 60 | Insert effect 2's speed (its time or size, by the effect). |
| 0x067 | FX 2 CHARACTER | 0 to 127 | 64 | Insert effect 2's character (its depth, decay or the like, by the effect). |
| 0x068 | FX 3 TYPE | OFF, PHASER, WIDTH, FORMANT, TAPE, SPIT, ECHO, ROOM, REVERB, CHORUS, FILTER, DRIVE, SYNC ECHO | OFF | The track's insert effect 3. |
| 0x069 | FX 3 MIX | 0 to 127 | 0 | How much of insert effect 3 is heard. |
| 0x06A | FX 3 RATE | 0 to 127 | 60 | Insert effect 3's speed (its time or size, by the effect). |
| 0x06B | FX 3 CHARACTER | 0 to 127 | 64 | Insert effect 3's character (its depth, decay or the like, by the effect). |
| 0x06C | FX SEND | 0 to 127 | 0 | How much of the track goes to the effects (the first send effect when they are SPLIT). |
| 0x06D | FX SEND 2 | 0 to 127 | 0 | How much of the track goes to send effect 2 (FX MODE SPLIT). |
| 0x06E | FX SEND 3 | 0 to 127 | 0 | How much of the track goes to send effect 3 (FX MODE SPLIT). |
| 0x06F | ENGINE 1 | 0 to 0 | 0 | The engine's parameter 1: what it is depends on the track's engine (its name on the EDIT pages). |
| 0x070 | ENGINE 2 | 0 to 0 | 0 | The engine's parameter 2: what it is depends on the track's engine (its name on the EDIT pages). |
| 0x071 | ENGINE 3 | 0 to 0 | 0 | The engine's parameter 3: what it is depends on the track's engine (its name on the EDIT pages). |
| 0x072 | ENGINE 4 | 0 to 0 | 0 | The engine's parameter 4: what it is depends on the track's engine (its name on the EDIT pages). |
| 0x073 | ENGINE 5 | 0 to 0 | 0 | The engine's parameter 5: what it is depends on the track's engine (its name on the EDIT pages). |
| 0x074 | ENGINE 6 | 0 to 0 | 0 | The engine's parameter 6: what it is depends on the track's engine (its name on the EDIT pages). |
| 0x075 | ENGINE 7 | 0 to 0 | 0 | The engine's parameter 7: what it is depends on the track's engine (its name on the EDIT pages). |
| 0x076 | ENGINE 8 | 0 to 0 | 0 | The engine's parameter 8: what it is depends on the track's engine (its name on the EDIT pages). |

## Global settings

| ID | Name | Range | Default | What it does |
| --- | --- | --- | --- | --- |
| 0x100 | TEMPO | 40 to 240 | 120 | The project's speed in beats per minute. |
| 0x101 | SWING | 0 to 100 % | 0 | Delays every second step of every track, for a swung feel. |
| 0x102 | CLOCK SOURCE | INT, USB, TRS | INT | Where the tempo comes from: the FM-1 itself, USB MIDI or the TRS MIDI input. |
| 0x103 | TUNE | -50 to 50 | 0 | Fine tuning of every track, in cents. |
| 0x104 | CLOCK PPQN | 24, 48, 4, 8, 12 | 24 | MIDI clock pulses per beat, for the clock the FM-1 follows and CLOCK OUT. 24 is the MIDI standard; 48 for a clock that plays twice as fast; 4, 8 or 12 for gear that sends or expects fewer. MIDI IN, OCT- held: KNOB 4. |
| 0x105 | MIDI THRU | OFF, TRACK, RAW | TRACK | What comes in on MIDI IN goes out again: TRACK, through the track that hears it (its channel, TRANSPOSE, MIDI FX and PORT: playing a synth from a keyboard through the FM-1); RAW, as it came, on its channel or CH's, to every device but the one it came from; OFF, nothing (a computer that sends the notes back). MIDI SETUP > THRU. (The device's, not the project's.) |
| 0x106 | THRU FROM | ALL, USB, TRS, DEV 1, DEV 2, DEV 3, DEV 4 | ALL | Which input THRU passes on: ALL, USB (a computer), TRS, or one device on the USB HOST. MIDI SETUP > THRU. (The device's, not the project's.) |
| 0x107 | THRU PASS | NOTES, +CC, +BEND, ALL | NOTES | What THRU passes on: NOTES; +CC, notes and controllers (the pedal too); +BEND, also pitch bend and pressure; ALL, also Program Change. MIDI SETUP > THRU. (The device's, not the project's.) |
| 0x108 | THRU CHANNEL | SAME, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 | SAME | RAW THRU onto one channel, 1 to 16: a keyboard on any channel plays one synth. SAME: each on its own channel. MIDI SETUP > THRU. (The device's, not the project's.) |
| 0x109 | KEY TRANSPOSE IN | OFF, CH1, CH2, CH3, CH4, CH5, CH6, CH7, CH8, CH9, CH10, CH11, CH12, CH13, CH14, CH15, CH16 | OFF | A keyboard transposes the playing tracks: its notes on this channel play nothing, each one moves every track but the drums by its distance from C4, until the next. OFF: none. MIDI SETUP > KEY TRNS. (The device's, not the project's.) |
| 0x10A | KEY TRANSPOSE | -24 to 24 semitones | 0 | The transpose the last note on KEY TRANSPOSE IN set, in semitones (C4: none); turn it by hand too. Not saved. MIDI SETUP > KEY TRNS. (The device's, not the project's.) |
| 0x10B | GROOVE | OFF, LAID, DRAG, SHUF8, DILLA, SAMBA, SKANK, HUMAN, ACCNT | OFF | A feel over every track's sequenced notes, a 16-step template of small delays and accents from PLAY: LAID (2 and 4 behind), DRAG, SHUF8 (eighths swung), DILLA, SAMBA, SKANK (the offbeat late), HUMAN, ACCNT (accents, velocity only). Live keys stay as played. Saved with the project. SEQ > TEMPO. |
| 0x10C | MIDI INPUT | USB, TRS | USB | Which MIDI input plays the tracks: USB or TRS. |
| 0x10D | DRUM MIDI CHANNEL | OFF, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 | OFF | The MIDI channel the first drum track listens to and sends on (MIDI OUT). OFF (the default): it follows ROUT like the other tracks. 10 is General MIDI's drum channel. (The device's, not the project's.) |
| 0x10E | MIDI ROUTING | CH1-8, SEL, CH5-12, CH9-16, CH13-16 | CH1-8 | Which MIDI channels reach which tracks: four channels to the four tracks, or every channel to the selected track (SEL). MIDI OUT sends each track on the same channels (SEL: 1 to 4). |
| 0x110 | PROJECT SLOT | (a button) |  | The project slot LOAD and SAVE use. |
| 0x111 | BOOT PROJECT | OFF, A, B, C, D | OFF | The project loaded when the FM-1 starts; OFF starts a new one. (The device's, not the project's.) |
| 0x112 | PROJECT LOAD | (a button) |  | Loads the project in the slot. |
| 0x113 | PROJECT SAVE | (a button) |  | Saves the project to the slot. |
| 0x114 | ENGINE | (a button) |  | The selected track's sound engine. |
| 0x115 | A4 TUNING | 400 to 480 Hz | 440 | The pitch of A4 for the whole device, in hertz. (The device's, not the project's.) |
| 0x116 | CLEAR SEQUENCE | (a button) |  | Empties the selected track's pattern (it asks first). |
| 0x117 | INIT SOUND | (a button) |  | Resets the selected track's sound to its engine's starting point. |
| 0x11B | SEND FX 1 TYPE | OFF, PHASER, WIDTH, FORMANT, TAPE, SPIT, ECHO, ROOM, REVERB, CHORUS, FILTER, DRIVE, SYNC ECHO | OFF | Send effect 1, shared by every track. |
| 0x11C | SEND FX 1 MIX | 0 to 127 | 127 | How much of send effect 1 is heard. |
| 0x11D | SEND FX 1 RATE | 0 to 127 | 60 | Send effect 1's speed (its time or size, by the effect). |
| 0x11E | SEND FX 1 CHARACTER | 0 to 127 | 64 | Send effect 1's character (its depth, decay or the like, by the effect). |
| 0x11F | SEND FX 2 TYPE | OFF, PHASER, WIDTH, FORMANT, TAPE, SPIT, ECHO, ROOM, REVERB, CHORUS, FILTER, DRIVE, SYNC ECHO | OFF | Send effect 2, shared by every track. |
| 0x120 | SEND FX 2 MIX | 0 to 127 | 127 | How much of send effect 2 is heard. |
| 0x121 | SEND FX 2 RATE | 0 to 127 | 60 | Send effect 2's speed (its time or size, by the effect). |
| 0x122 | SEND FX 2 CHARACTER | 0 to 127 | 64 | Send effect 2's character (its depth, decay or the like, by the effect). |
| 0x123 | SEND FX 3 TYPE | OFF, PHASER, WIDTH, FORMANT, TAPE, SPIT, ECHO, ROOM, REVERB, CHORUS, FILTER, DRIVE, SYNC ECHO | OFF | Send effect 3, shared by every track. |
| 0x124 | SEND FX 3 MIX | 0 to 127 | 127 | How much of send effect 3 is heard. |
| 0x125 | SEND FX 3 RATE | 0 to 127 | 60 | Send effect 3's speed (its time or size, by the effect). |
| 0x126 | SEND FX 3 CHARACTER | 0 to 127 | 64 | Send effect 3's character (its depth, decay or the like, by the effect). |
| 0x127 | FX RETURN | 0 to 127 | 100 | The level of the send effects in the mix. |
| 0x128 | FX MODE | CHAIN, SPLIT | CHAIN | CHAIN: one send through all three effects in a row; SPLIT: a send to each effect of its own. |
| 0x129 | VOICE BUDGET | 8 to 32 pts | 16 | How much sound work the FM-1 shares out between the tracks; lower leaves more headroom, higher allows more voices. (The device's, not the project's.) |

## Tessera (one value per track)

| ID | Name | Range | Default | What it does |
| --- | --- | --- | --- | --- |
| 0x200 | GENERATOR MODE | STEP, TURING, EUCLID, MARKOV, MORPH, ATLAS, BOUNCE, AWAKE, POLY, QUAD, CONSTL, SERIES, CHORD, ANSWER | STEP | SEQ and ARP show the pages of the MODE only. STEP plays the track's own steps; ARP the keys held, as an arpeggio; CHORD plays a progression's chords in the track's scale (QNT CHRD: the other tracks follow them); TURING, EUCLID, MARKOV and MORPH make its notes; ATLAS plays kick, snare, hat and toms (best on a DRUM track); BOUNCE plays where a ball hits the walls of its box; AWAKE adds two loops of its own lengths; POLY steps four notes on four rhythms; QUAD plays the track's row of a four by four grid the tracks share; CONSTL (CONSTELLATION) plays the stars of a passing sky as they cross a ship's crosshair; SERIES plays Per Norgard's infinity series; ANSWER answers what you play on its keys. |
| 0x201 | TURING LENGTH | 2 to 16 steps | 16 | How many steps the register loops over before it comes round again. |
| 0x202 | TURING PROB | 0 to 100 % | 0 | The chance a step changes as it comes round: 0 locks the loop, 100 is new every pass. |
| 0x203 | TURING SPAN | 1 to 3 oct | 2 | How many octaves the notes spread over. |
| 0x204 | EUCLID STEPS | 1 to 32 steps | 16 | The rhythm's length in steps. |
| 0x205 | EUCLID PULSES | 0 to 32 | 4 | How many hits, spread as evenly as they go over STEPS (at most STEPS). |
| 0x206 | EUCLID ROTATION | 0 to 31 | 0 | Turns the rhythm round by this many steps (fewer than STEPS). |
| 0x207 | MARKOV LEAP | 0 to 100 % | 25 | How far each note jumps from the last: 0 moves to its neighbours, 100 leaps widely. |
| 0x208 | MARKOV DENSITY | 5 to 100 % | 70 | The chance a step plays a note; the others rest. |
| 0x209 | MARKOV SPAN | 1 to 3 oct | 2 | How many octaves the notes spread over. |
| 0x20A | MORPH POSITION | 0 to 127 | 64 | Blends rhythm A (0) into rhythm B (full). |
| 0x20B | MORPH RHYTHM A | 0 to 7 | 0 | Rhythm A: one of eight preset patterns. |
| 0x20C | MORPH RHYTHM B | 0 to 7 | 2 | Rhythm B: one of eight preset patterns. |
| 0x20D | EVOLVE LOCK | 0 to 100 % | 0 | How much of the phrase stays when EVOLVE mutates it: 100 loops it, 0 is new every time. Turing's is its PROB turned round, Atlas' its CHAOS; Constellation's the chance a step plays its loop instead of the sky; Euclid, Bounce, Awake, Poly and Quad have none. |
| 0x20E | EVOLVE EVERY | OFF, 1, 2, 4, 8, 16 | OFF | Bars between mutations; OFF keeps the phrase as it is. |
| 0x20F | EVOLVE AMOUNT | 0 to 100 % | 30 | How much changes at each mutation. |
| 0x210 | EVOLVE ROLL | 1 to 128 | 1 | The track's seed, 1 to 128: each one a line of its own, the same every time. Playing, a new one starts on the next bar line. OCT- held on EVOLVE, KNOB 1: ROLL ALL, every generator track a new seed at once; turn left to get the last ones back. |
| 0x211 | FORM | OFF, AB, ABAC, ABCB, AABA, ABCA, AABC | OFF | The order the sections play in (A, B, C), each EVERY bars long; OFF plays one phrase. |
| 0x212 | FORM CONTRAST | 0 to 100 % | 60 | How different a new section is from the one before it. |
| 0x213 | FORM FLOURISH | -12 to 12 semitones | 0 | Semitones added on the last beat of every phrase; 0 is off. |
| 0x214 | TWEAK SHIFT | -24 to 24 semitones | 0 | Transposes the notes by semitones; while following, by scale steps from the followed note. |
| 0x215 | TWEAK DROP | 0 to 100 % | 0 | The chance a hit is left out, whatever the generator. |
| 0x216 | TWEAK HUMAN | 0 to 100 % | 0 | Varies each note's velocity and length a little, as a player would: at 100 up to 20 softer or louder and up to half as long; the same each time the piece plays. STEP tracks too. The timing: TIMING's HUMAN. |
| 0x217 | TWEAK FOLLOW | OFF, T1, T2, T3, T4, T5, T6, T7, T8 | OFF | Plays another track's pitch, SHIFT away, in this track's scale; OFF is its own. |
| 0x218 | ATLAS X | 0 to 255 | 128 | Where on the map of drum patterns, left to right; between two, a blend of both. |
| 0x219 | ATLAS Y | 0 to 255 | 128 | Where on the map of drum patterns, top to bottom; between two, a blend of both. |
| 0x21A | ATLAS DENSITY | 0 to 100 % | 50 | How full the kick, snare, hat and toms are: 0 silent, 100 every hit the map offers. Hold OCT- on GEN for each part's own: KICK, SNR, HAT; TOMS is on the GEN sheet. |
| 0x21B | BOUNCE SPEED | 1 to 64 | 24 | How far the ball travels each step: faster, more wall hits, more notes. In FALL, how fast the leaves fall. |
| 0x21C | BOUNCE ANGLE | 0 to 90 | 37 | The ball's path from the floor, in degrees: 0 and 90 go back and forth, an angle between draws a longer loop. EVOLVE nudges it. In FALL it is the WIND: the middle is calm, lower blows the leaves left (the melody leans low), higher right (high); further out, gusts hurry them down together. |
| 0x21D | BOUNCE BALLS | 1 to 5 | 1 | How many balls: each one more starts from a place and an angle of its own, so they cross; balls hitting on the same step play together, three notes at most. Past 4, FALL: eight leaves fall at speeds of their own and play where they land (left low, right high; one in seven an octave down), rest, and fall again. |
| 0x21E | AWAKE LENGTH A | 1 to 16 | 8 | Steps in loop A, the melody: its values are degrees of the scale or rests. ROLL draws them, EVOLVE changes a few; a white key picks a step: KNOB 1 its A, KNOB 2 its B. |
| 0x21F | AWAKE LENGTH B | 1 to 16 | 7 | Steps in loop B, which lifts the melody up the scale; a length other than A's shifts it against A. |
| 0x220 | AWAKE PROB | 0 to 100 % | 100 | The chance each of A's notes plays: 100 every one, lower leaves gaps. |
| 0x221 | POLY RHYTHM 1 | OFF, /1, /2, /3, /4, /5, /6, /7, /8, /9, /10, /11, /12, /13, /14, /15, /16 | /4 | Every how many steps rhythm 1 moves the four notes on (OFF: never). Rhythms that land together play once, louder: 4 against 3 is a polyrhythm. |
| 0x222 | POLY RHYTHM 2 | OFF, /1, /2, /3, /4, /5, /6, /7, /8, /9, /10, /11, /12, /13, /14, /15, /16 | /3 | Every how many steps rhythm 2 moves the four notes on (OFF: never). |
| 0x223 | POLY RHYTHM 3 | OFF, /1, /2, /3, /4, /5, /6, /7, /8, /9, /10, /11, /12, /13, /14, /15, /16 | OFF | Every how many steps rhythm 3 moves the four notes on (OFF: never). |
| 0x224 | POLY RHYTHM 4 | OFF, /1, /2, /3, /4, /5, /6, /7, /8, /9, /10, /11, /12, /13, /14, /15, /16 | OFF | Every how many steps rhythm 4 moves the four notes on (OFF: never). |
| 0x225 | POLY SPAN | 1 to 3 | 1 | Octaves the four notes spread over; ROLL draws them, EVOLVE moves them a little. |
| 0x226 | TWEAK BRANCH | 0 to 100 % | 0 | The chance a hit plays on track TO's sound instead of this one's, so two tracks answer each other; 0 is off. The tosses replay with the SEED. |
| 0x227 | TWEAK BRANCH TO | OFF, T1, T2, T3, T4, T5, T6, T7, T8 | OFF | The track a branched hit plays on; OFF keeps every hit here. Turned on: COIN tosses each hit, TOGGLE switches side on a toss won, LATCH tosses once a bar. |
| 0x228 | TWEAK BRANCH MODE | COIN, TOGGLE, LATCH | COIN | COIN tosses each hit; TOGGLE switches side on a toss won (100 alternates); LATCH tosses once a bar and keeps the bar's hits on one side. |
| 0x229 | TWEAK LOGIC | OFF, AND, OR, XOR, NOT | OFF | Combines the hits with track WITH's: AND plays only when both hit, OR when either does, XOR when one does, NOT only when the other rests; OFF is its own. |
| 0x22A | TWEAK LOGIC WITH | OFF, T1, T2, T3, T4, T5, T6, T7, T8 | OFF | The track LOGIC reads: a lower track's hit on this step, a higher one's on the step before. |
| 0x22B | TWEAK COND | OFF, 1:2, 2:2, 1:4, 2:4, 3:4, 4:4, 1:8, 8:8, FIRST, !FIRST | OFF | The bars a hit may play in, counted from PLAY (with FORM on, from the section's start): 1:4 is the first bar of every four; FIRST only the first, !FIRST the rest. |
| 0x22C | TIDE SPEED | 0 to 100 | 50 | How fast the track's TIDE drifts (mods: TIDE 1, 2, 3, three slow chaotic circuits): 50 is about 17, 3 and 1 minutes a turn; each 12.5 more twice as fast. |
| 0x22D | SWARM RATE | 0 to 100 | 50 | How fast the track's eight SWARM LFOs run: 50 is 64 s for SWARM 1 down to 2.4 s for SWARM 8; each 12.5 more twice as fast. |
| 0x22E | QUAD DIRECTION | FWD, BACK, PEND, RAND, HOLD | FWD | How the track's playhead moves along its row of the grid: forward, back, back and forth, at random; HOLD rests on its own steps and moves only when a LINK moves it. |
| 0x22F | QUAD PROB | 0 to 100 % | 100 | The chance each of the row's notes plays: 100 every one, lower leaves gaps. |
| 0x230 | QUAD LINK | OFF, T1, T2, T12, T3, T13, T23, T123, T4, T14, T24, T124, T34, T134, T234, T1234 | OFF | Other QUAD tracks this one's steps also move on, one, two or all three, each played for this step's gate: slow tracks pulled along by a fast one, or HOLD tracks played only by this one. |
| 0x231 | NOTE LENGTH | STEP, FIXED, HIT | STEP | How long the generator holds its notes. STEP: the step's GATE. FIXED: LEN, whatever DIV. HIT: until the next hit, so rests let notes ring on. Atlas keeps STEP. |
| 0x232 | NOTE LENGTH LEN | 1/32, 1/16, 1/8, 1/4, 1/2, 1/1 | 1/8 | FIXED's length, from a 32nd note to a bar (1/1), at the tempo the note starts. |
| 0x233 | NOTE LENGTH KEYS | 1 to 4 | 4 | FIXED: how many notes may hold at once. One more ends the note nearest its end; the same pitch again ends the one before. |
| 0x234 | CONSTELLATION Y | 0 to 14 | 7 | The height of the ship's crosshair in the sky: the stars crossing it play as they cross, so it sets where the melody sits. AUTO steers it instead. |
| 0x235 | CONSTELLATION DENS | 0 to 100 % | 50 | How many stars the sky holds: more stars, more notes. |
| 0x236 | CONSTELLATION SIZE | 0 to 7 | 2 | How many rows either side of the crosshair a star still plays in: 0 only its own row, higher a wider melody. The GEN sheet (OCT+ held), Size. |
| 0x237 | CONSTELLATION AUTO | OFF, 1, 2, 3, 4, 5, 6, 7, 8, 9, SEEK | OFF | Who steers the ship: OFF your Y; 1 to 9 a wander of its own, faster further up; SEEK flies towards the next star. Set by a mod (no knob of its own). |
| 0x238 | SERIES START | 0 to 127 | 0 | Where in the infinity series the melody begins: each START a different line, all of them alike at every scale. EVOLVE picks new ones. |
| 0x239 | SERIES INTV | 1 to 7 | 1 | How many degrees of the scale a step of the series is: 1 close and stepwise, higher wider leaps (folded back into two octaves). |
| 0x23A | SERIES LOOP | OFF, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 | OFF | OFF lets the series run on, never repeating; 1 to 16 plays that many steps of it round and round. |
| 0x23E | QUAD RANGE | 3 OCT, 1 OCT, 2 OCT, +-1 | 3 OCT | The octaves the row's notes fold into: 3 OCT as they are, 1 OCT or 2 OCT from the root up, +-1 an octave either side of it. The GEN sheet (OCT+ held), Range. |
| 0x23F | QUAD MOVE 1 | STOP, DOWN, UP, RAND | STOP | How a column of QUAD's grid moves its cells between the four rows: STOP, DOWN (each note a track down, track 4's to track 1), UP, or RAND (a jump of 1 to 3 rows). Rows not in QUAD turn too, keeping the notes. OCT- held on GEN: KNOB 2 the column, KNOB 3 its MOVE. |
| 0x240 | QUAD MOVE 2 | STOP, DOWN, UP, RAND | STOP | How a column of QUAD's grid moves its cells between the four rows: STOP, DOWN (each note a track down, track 4's to track 1), UP, or RAND (a jump of 1 to 3 rows). Rows not in QUAD turn too, keeping the notes. OCT- held on GEN: KNOB 2 the column, KNOB 3 its MOVE. |
| 0x241 | QUAD MOVE 3 | STOP, DOWN, UP, RAND | STOP | How a column of QUAD's grid moves its cells between the four rows: STOP, DOWN (each note a track down, track 4's to track 1), UP, or RAND (a jump of 1 to 3 rows). Rows not in QUAD turn too, keeping the notes. OCT- held on GEN: KNOB 2 the column, KNOB 3 its MOVE. |
| 0x242 | QUAD MOVE 4 | STOP, DOWN, UP, RAND | STOP | How a column of QUAD's grid moves its cells between the four rows: STOP, DOWN (each note a track down, track 4's to track 1), UP, or RAND (a jump of 1 to 3 rows). Rows not in QUAD turn too, keeping the notes. OCT- held on GEN: KNOB 2 the column, KNOB 3 its MOVE. |
| 0x243 | QUAD EVERY 1 | /1, /2, /3, /4, /6, /8, /16 | /4 | How often a column moves: every 1 to 16 steps of the first QUAD track. OCT- held on GEN: KNOB 2 the column, KNOB 4 its EVERY. |
| 0x244 | QUAD EVERY 2 | /1, /2, /3, /4, /6, /8, /16 | /4 | How often a column moves: every 1 to 16 steps of the first QUAD track. OCT- held on GEN: KNOB 2 the column, KNOB 4 its EVERY. |
| 0x245 | QUAD EVERY 3 | /1, /2, /3, /4, /6, /8, /16 | /4 | How often a column moves: every 1 to 16 steps of the first QUAD track. OCT- held on GEN: KNOB 2 the column, KNOB 4 its EVERY. |
| 0x246 | QUAD EVERY 4 | /1, /2, /3, /4, /6, /8, /16 | /4 | How often a column moves: every 1 to 16 steps of the first QUAD track. OCT- held on GEN: KNOB 2 the column, KNOB 4 its EVERY. |
| 0x247 | CONSTELLATION LEN | 1 to 16 | 16 | How many steps the loop of stars is, 1 to 16: with LOCK up a short phrase repeats. OCT- held on GEN, KNOB 3. |
| 0x248 | CONSTELLATION FILL | OFF, ARP | OFF | What the steps between stars play: OFF a rest, ARP the last four stars again, low to high and softer. OCT- held on GEN, KNOB 4. |
| 0x249 | CHORD PROG | POP, 50S, 2-5-1, CIRCLE, TWO, DRONE, WALK, USER | POP | The progression, on the degrees of the track's scale: POP I V vi IV, 50S I vi IV V, 2-5-1 ii V I I, CIRCLE the scale's fifths down, TWO I IV, DRONE I alone; WALK four chords of the track's SEED (ROLL another, EVOLVE changes one); USER up to eight of your own: hold OCT- on GEN and play their roots on the keys, one key a chord (rounded down to the scale; letting OCT- go ends it). SCL CHORD's CHRD and VOIC shape the chords (CHRD OFF: triads); they are on the GEN sheet, OCT on OCT- held, KNOB 4. |
| 0x24A | CHORD BARS | 1/2, 1, 2, 4 | 1 | How long each chord lasts: half a bar, 1, 2 or 4 bars. |
| 0x24B | CHORD HIT | HOLD, BEAT, STEP, OFFBEAT, DOUBLE, BUBBLE | HOLD | How the chord plays: HOLD once, held to the next chord; BEAT struck again every beat; STEP every step, for the step's GATE; OFFBEAT a short stab on the off-beats, the "and" halfway between the beats (reggae's skank), for the step's GATE: at 1/8 an eighth at most, at 1/16 a sixteenth, and SWING moves it with the step (at 1/8 the "and" is the swung step). |
| 0x24C | CHORD OCT | -2 to 2 | 0 | The chords' register, -2 to +2 octaves from their home around C3. OCT- held on GEN, KNOB 4; SCL CHORD's CHRD and VOIC are on the GEN sheet. |
| 0x24D | ATLAS KICK | 0 to 100 % | 100 | How much of DENSITY the kick gets: 100 all of it, 50 half, 0 none (the kick silent). OCT- held on GEN, KNOB 2. |
| 0x24E | ATLAS SNARE | 0 to 100 % | 100 | How much of DENSITY the snare gets: 100 all of it, 0 none. OCT- held on GEN, KNOB 3. |
| 0x24F | ATLAS HAT | 0 to 100 % | 100 | How much of DENSITY the closed hat gets: 100 all of it, 0 none. OCT- held on GEN, KNOB 4. |
| 0x250 | ATLAS TOMS | 0 to 100 % | 0 | A fourth part, on the tom or the sound PART4 picks: the hits the kick and snare only just miss, so fills follow the groove. 0 none; up, misses further under the line play too (DENSITY scales it). The GEN sheet (OCT+ held), Fourth part; OCT- held on GEN, a black key picks the sound. |
| 0x251 | CHORD USER LEN | 1 to 8 | 4 | How many of USER's chords play, 1 to 8: playing them in on the keys (OCT- held on GEN) sets it; shorten it to leave the last ones out. The GEN sheet, Length. |
| 0x252 | STEP EVOLVE LOCK | 0 to 100 % | 50 | A STEP track's EVOLVE page: how much of the variation stays from round to round. 100 holds it, 0 makes a fresh one each time. |
| 0x253 | STEP EVOLVE EVERY | OFF, 1, 2, 4, 8, 16 | 1 | A STEP track's EVOLVE page: bars between rounds of changes; OFF plays the steps as written. |
| 0x254 | STEP EVOLVE AMOUNT | 0 to 100 % | 0 | A STEP track's EVOLVE page: how many steps play a change, 100 half of them: a note moved by a degree or two or an octave, a step dropped, two notes swapped, a ghost note in a rest. 0 plays the steps as written; the steps themselves never change until REC held keeps the changes. |
| 0x255 | ATLAS PART4 | TOM, CLAP, HATOP, RIM, BELL | TOM | The fourth part's sound: TOM, CLAP, HATOP (the open hat), RIM or BELL, the DRUM lanes besides the kick, snare and closed hat. Hold OCT- on GEN and press its black key (as on the drum grid: CP OH TM RS CB). |
| 0x256 | TIMING RATCH | x1, x2, x3, x4, x5, x6, x7, x8 | x1 | Plays each step's notes 1 to 8 times in equal parts of the step, a ratchet; x1 plays them once, as written. Each hit gets its share of the step's GATE. Notes NOTE LENGTH holds (FIXED, HIT) and BRANCHed ones play once. |
| 0x257 | TIMING CHANCE | 0 to 100 % | 100 | How often a step ratchets: 100 every step, 0 none. The toss replays with the track's SEED. |
| 0x258 | CHORD BREATH | 0 to 100 % | 0 | With HIT HOLD, the chord breathes: each voice is struck again, softer, on a slow cycle of its own (11 to 19 s), and the same chord again is tied over instead of struck (DRONE: one long chord). BREATH is the chance a voice above the lowest sits a cycle out, one at a time; 0 is off. The GEN sheet (OCT+ held), Breath (USER: Length there). |
| 0x259 | ENERGY ARC | 0 to 100 % | 0 | The project's slow tide, the same for every track: over 3 to 6 minutes it swings from the tracks as set to sparse and back. At the sparse end the generator tracks leave out up to 70 % more of their hits and play up to 16 softer, at the full end they take back their DROP and play up to 12 louder; ARC is how far it swings, round LEVEL, 0 off. It is the cord source ENERGY too (to a filter, a send). |
| 0x25A | ENERGY RESTS | 0 to 100 % | 0 | How often the music rests: 8 to 18 s with the generator tracks silent (a CHORD track's held chord and its BREATH go on), at 100 about every 4 minutes, near 0 about every 20, sooner while ARC's tide is sparse. 0 off. |
| 0x25B | ANSWER VARY | 0 to 100 % | 30 | How much each answer changes the phrase you played: a note moved a degree or two, an octave, left out or swapped with the next. Each answer changes it a little more. 0 answers it as played. |
| 0x25C | ANSWER ECHO | 0 to 100 % | 20 | The chance a note it plays comes back once more, at half its velocity, 3 to 8 steps later, one in four an octave up. 0 off. |
| 0x25D | ANSWER FADE | 0 to 100 % | 33 | How long it remembers: 1 answer at 0 to 16 at 99, each softer than the last, then it rests until you play again. Past 16 it never forgets: the notes play on as four loops of different lengths, SHORT, MID or LONG (LEN), so it never quite repeats. |
| 0x25E | ANSWER ORDER | PLAYED, REVERSE, SHUFFLE | PLAYED | The order of the notes in an answer, over the rhythm you played: PLAYED, REVERSE or SHUFFLE (a new order each answer). OCT- held on GEN, KNOB 3. |
| 0x25F | ANSWER SHIFT | 0 to 7 | 2 | Each answer is moved up or down by up to this many degrees of the scale, a new amount each time. 0 keeps it where you played it. OCT- held on GEN, KNOB 4. |
| 0x260 | ANSWER SPACE | 0 to 100 % | 25 | The rest before each answer: 0 answers straight away, 100 waits 4 bars. A bar without a key ends the phrase you play. The GEN sheet (OCT+ held), Space. |
| 0x261 | ANSWER LEN | SHORT, MID, LONG | MID | With FADE at 100, the lengths of the four loops the notes play on, in steps: SHORT 5 7 11 13, MID 13 17 23 29, LONG 23 29 31 37. FADE turned past 16. |
| 0x262 | TIMING SHAPE | EVEN, ACCEL, DECEL, SWELL, FADE | EVEN | Where a ratchet's hits fall in their step: EVEN in equal parts, ACCEL closer and closer (a roll that speeds up), DECEL further and further apart (a bounce). SWELL and FADE: in equal parts, each hit louder (from 30 %) or softer (down to 30 %). The track's, for its RATCH and for every step's Ratchet on a STEP track. |
| 0x263 | MIDI OUT CHANNEL | AUTO, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, OFF | AUTO | The MIDI channel this track's notes go out on over USB, so each track can play its own instrument. AUTO follows MIDI IN's ROUT (CH1-4: tracks on 1 to 4), a drum track the DRUM channel; OFF sends none of its notes. Saved with the project. Which notes go out at all is MIDI SETUP > CLOCK's NOTES: KEYS, ALL or OFF. MIDI SETUP > MIDI OUT, a knob for each track. |
| 0x264 | KEY LINK | OWN, LINKED | LINKED | LINKED: one key for the whole project. Changing ROOT on any melodic track sets it on the others too, as the scale always is; drum tracks keep theirs. OWN: each track its own ROOT. Turning it on gives every track the selected track's key. SCL's Key link row; on in a new project, saved with it. |
| 0x265 | SOURCE | OFF, T1, T2, T3, T4, KEYS | OFF | A STEP pattern for TURING, EUCLID, MARKOV or MORPH to play from: T1 to T4 is that track's pattern playing now (this track's own too), which stays as written. KEYS: a take played on this track's keys or MIDI IN (up to 16 notes; a bar without a key ends it, the next note starts a new one; REC held prints it to STEP). TURING loops its first LEN steps and PROB changes them a step at a time; EUCLID plays its notes in order on its hits; MARKOV learns what follows what in it (LEAP: jumps anywhere); MORPH blends it (A) with a variation of it (B). OFF, or a pattern without notes: the generator's own. ANSWER: the pattern's first 16 notes are its call, read again before each answer; the keys then just play. A track with a generator: the notes it plays are the call. OCT- held on GEN, KNOB 2. |
| 0x266 | KEEP | FREE, RHYTHM, PITCH | FREE | With a SOURCE, what stays as written. FREE: a step's pitch or its hit may change. RHYTHM: only the pitches change (EUCLID: the source's own rhythm, on EUCLID's pitches). PITCH: only the hits come and go (MARKOV: the notes in written order). OCT- held on GEN, KNOB 3. |
| 0x267 | TIMING HUMAN | 0 to 60 ms | 0 | Plays each step a little late, as a player behind the beat: up to this many ms, a new amount each step, never early and never more than a quarter of the step. The same each time the piece plays. 0 on the grid. STEP tracks too (with a step's NUDGE). TWEAK's HUMAN varies velocity and length. |
| 0x268 | ACCUM LIMIT | 1 to 14 | 7 | How far a step's Accumulate takes its notes, in scale degrees from the note as written: 7 is an octave of a 7-note scale. The pattern's sheet (OCT+ held on NOTES). |
| 0x269 | ACCUM MODE | WRAP, PING, CLAMP | WRAP | What a step's Accumulate does at LIMIT. WRAP: back to the note as written, and on again. PING: turns round and comes back. CLAMP: stays there. PLAY and a new pattern start it again. |
| 0x26A | GRAVITY | 0 to 100 % | 0 | The pull home. With EVERY on, this share of EVOLVE's rounds moves the generator back toward its settings as you last set them, instead of changing it: it drifts, then comes home. With a SOURCE, this share of the steps plays the source as written at its place. 0: none. OCT- held on EVOLVE or GEN, KNOB 4. |
| 0x26B | EVOLVE HOW | DRIFT, ADORN, SERIAL | DRIFT | What STEP EVOLVE's rounds do to the steps. DRIFT: moves by scale degrees, octave jumps, drops, swaps and ghost notes. ADORN, ornaments that only add: ratchets, octave jumps, neighbour notes, passing notes in the rests. SERIAL: the whole phrase at once: backwards, upside down, rotated or half of it at half speed; AMOUNT is the chance of one a round, LOCK of it staying. OCT- held on EVOLVE, KNOB 4. |
| 0x26C | ENERGY LEVEL | -100 to 100 | 0 | The project's energy, played by hand: ARC's tide swings round it. Up, the generator tracks take back their DROP and play up to 12 louder; down, they leave out hits and play softer. EVOLVE changes less when low, more when high. 0: as set. |
| 0x26D | ENERGY DEPTH | 0 to 100 % | 100 | How much ENERGY (its LEVEL, ARC's tide, RESTS) moves this track. 100 all of it, 0 an anchor that plays as set whatever the energy. OCT- held on ENERGY, KNOB 1. |
| 0x26E | FORM DEVELOP | 0 to 100 % | 0 | How far a section varies each time FORM comes back to it: it stays recognisable but is never quite the same. The section itself is kept, so the next return starts from it again. GRAVITY is the chance a return stays exact. 0: every return exact. OCT- held on FORM, KNOB 1. |
| 0x26F | MIDI OUT TRANSPOSE | -48 to 48 st | 0 | Moves this track's notes up or down on their way out over MIDI, in semitones (12 an octave), for an instrument or a MIDI-to-CV module that plays them too high or too low. The track's own sound is unchanged; a note moved past MIDI's range is not sent. 0: as played. Saved with the project. OCT- held on MIDI SETUP > MIDI OUT, a knob for each track. |
| 0x270 | TUNING | OFF, USR1, USR2, USR3, USR4 | OFF | A tuning of your own for the whole project, as the scale is: USR1 to USR4 play the Scala (.scl) files sent from the web editor (PROJECTS, Tunings), saved with the project. The keys, the generators, QNT and chords play its degrees; ROOT and TRN move it. OFF, or an empty slot, plays SCL's scale. SCL > SCALES, the USER family. |
| 0x271 | SOUND | ON, OFF | ON | OFF: this track plays no sound of its own, so it takes none of the FM-1's voices. Its notes still go out over MIDI on its channel, and its GATE, NOTE and CV still move the mods: a track for an outside synth, or a lane that only modulates the others. ON: as always. Saved with the project. GLO > MIDI OUT's sheet (OCT+ held), Sound T1 to T4. |
| 0x272 | CHAIN FORM | OFF, AB, ABAC, ABCB, AABA, ABCA, AABC | OFF | One FORM for the whole project: on each phrase line it moves to its next letter, and every generator track that FOLLOWs moves with it to its own A, B or C, so the tracks' sections line up. OFF: each track as set (its own FORM, or none). GLO > CHAIN, KNOB 1. |
| 0x273 | CHAIN PHRASE | 4, 8, 16 | 8 | How long a phrase of the CHAIN is: 4, 8 or 16 bars, counted from PLAY. The letters change on its lines. GLO > CHAIN, KNOB 2. |
| 0x274 | CHAIN WANDER | 0 to 100 % | 0 | 0 plays the CHAIN's FORM as written, round and round. Up, the next letter is more often chosen than read: A comes back the longer the music is away, a new letter only after a return to A, and each phrase away makes the next new section more different. The same piece from PLAY each time. GLO > CHAIN, KNOB 3. |
| 0x275 | CHAIN REPEAT 1 | 1 to 8 x | 1 | How many phrases the CHAIN's first letter plays, 1 to 8. GLO > CHAIN, OCT+ held, KNOB 1. |
| 0x276 | CHAIN REPEAT 2 | 1 to 8 x | 1 | How many phrases the CHAIN's second letter plays, 1 to 8. GLO > CHAIN, OCT+ held, KNOB 2. |
| 0x277 | CHAIN REPEAT 3 | 1 to 8 x | 1 | How many phrases the CHAIN's third letter plays, 1 to 8. GLO > CHAIN, OCT+ held, KNOB 3. |
| 0x278 | CHAIN REPEAT 4 | 1 to 8 x | 1 | How many phrases the CHAIN's fourth letter plays, 1 to 8. GLO > CHAIN, OCT+ held, KNOB 4. |
| 0x279 | FORM FOLLOW | FOLLOW, OWN | FOLLOW | FOLLOW: this track's sections change with the CHAIN's letters, on its phrase lines (its EVERY waits meanwhile). OWN: it keeps its own FORM. Not set, a track follows while its own FORM is OFF. Only while the CHAIN's FORM is on. OCT- held on FORM, KNOB 2. |
| 0x27A | FORM SKIP | 0 to 100 % | 0 | The chance this track stays in its section one phrase longer where the CHAIN moves on, then catches up; never twice running. 0: always with the CHAIN. OCT- held on FORM, KNOB 3. |
| 0x27B | ENTRIES | 0 to 100 % | 0 | 0: every track plays as set. Up, tracks drop out and come back on the CHAIN's phrase lines: how many may be out at once, up to all but one. Exits come where a section begins, melody first; entries one a phrase, bass first. Above 50 the phrase before a return to A thins to the anchors and A comes back full. A muted track stays muted; its key on GLO brings an out track back. GLO > ENTRIES, KNOB 1. |
| 0x27C | ENTRIES DWELL | 1 to 8 ph | 2 | The phrases a track stays in or out at least before Entries moves it again, 1 to 8. GLO > ENTRIES, KNOB 2. |
| 0x27D | ENTRIES STYLE | CUT, FADE | FADE | How a track leaves and comes back: CUT at once on the phrase line, or FADE over FADE bars from it. GLO > ENTRIES, KNOB 3. |
| 0x27E | ENTRIES FADE | 1 to 4 bar | 2 | The bars a FADE takes, 1 to 4. GLO > ENTRIES, KNOB 4. |
| 0x27F | ENTRIES ROLE | AUTO, BASS, RHYTHM, HARMONY, MELODY, ANCHOR, TURNS | AUTO | What the track is to Entries: BASS comes in first and goes last, then RHYTHM, HARMONY, MELODY (a melody only over a bass or harmony). ANCHOR is never taken out. AUTO: CHORD or chords harmony, ATLAS, drums or NOISE rhythm, the lowest track (a fifth below the rest, or below C3) bass, else melody. GLO > ENTRIES with OCT- held, or OCT- held on FORM, KNOB 4. |
| 0x280 | PIECE LENGTH | FREE, 1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 45, 60, 75, 90, 120, 180, 240 | FREE | FREE: the music plays on unplanned. A length, 1 minute to 4 hours: the piece is planned to it from PLAY, its SHAPE steering ENERGY (ARC how far), ENTRIES (how many tracks play) and the CHAIN (further away near the top, A in the last part). At the tempo now: a faster tempo, more bars. GLO > PIECE, KNOB 1. |
| 0x281 | PIECE SHAPE | ARCH, RISE, FALL, PLATEAU, VALLEY, WAVES, BUILDS, STEPS, FLAT, USER | ARCH | The piece's arc from sparse to full: ARCH one climax at PEAK; RISE a build to the end; FALL starts full and dissolves; PLATEAU a long hold round PEAK; VALLEY full with a breakdown at PEAK; WAVES COUNT swells; BUILDS COUNT rises each dropped at once; STEPS terraces; FLAT steady; USER your eight levels. All but RISE and FALL begin and end sparse. GLO > PIECE, KNOB 2. |
| 0x282 | PIECE PEAK | 0 to 100 % | 62 | Where the climax of ARCH, PLATEAU, VALLEY or STEPS sits, as a share of the length (62 %: the golden section). GLO > PIECE, KNOB 3. |
| 0x283 | PIECE COUNT | 2 to 8  | 3 | How many swells (WAVES), builds (BUILDS) or terraces (STEPS), 2 to 8. GLO > PIECE, KNOB 3. |
| 0x284 | PIECE END | STOP, LOOP, NEW, FREE, NEXT | STOP | At the end of the LENGTH: STOP lets the tracks fade and the tails ring, then stops; LOOP plays the same piece again; NEW draws new SEEDs and plays a new piece; FREE plays on unplanned; NEXT fades out as STOP, then loads the next saved project and plays it (older firmware: LOOP). GLO > PIECE, KNOB 4. |
| 0x285 | PIECE USER 1 | 0 to 100 % | 10 | SHAPE USER: the level at the piece's start. GLO > PIECE, OCT- held: KNOB 1 point 1, KNOB 2 its level. |
| 0x286 | PIECE USER 2 | 0 to 100 % | 30 | SHAPE USER: the level a seventh in. GLO > PIECE, OCT- held: KNOB 1 point 2, KNOB 2 its level. |
| 0x287 | PIECE USER 3 | 0 to 100 % | 55 | SHAPE USER: the level two sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 3, KNOB 2 its level. |
| 0x288 | PIECE USER 4 | 0 to 100 % | 80 | SHAPE USER: the level three sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 4, KNOB 2 its level. |
| 0x289 | PIECE USER 5 | 0 to 100 % | 100 | SHAPE USER: the level four sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 5, KNOB 2 its level. |
| 0x28A | PIECE USER 6 | 0 to 100 % | 75 | SHAPE USER: the level five sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 6, KNOB 2 its level. |
| 0x28B | PIECE USER 7 | 0 to 100 % | 40 | SHAPE USER: the level six sevenths in. GLO > PIECE, OCT- held: KNOB 1 point 7, KNOB 2 its level. |
| 0x28C | PIECE USER 8 | 0 to 100 % | 10 | SHAPE USER: the level at the end. GLO > PIECE, OCT- held: KNOB 1 point 8, KNOB 2 its level. |
| 0x28D | MACRO 1 | 0 to 100 % | 0 | A hand control for the whole project, 0 to 100 %. On its own it does nothing: pick MACRO as a mod's SOURCE (MODS) and send it anywhere, to as many places as you like. GLO > PERF, KNOB 1 to 4. |
| 0x28E | MACRO 2 | 0 to 100 % | 0 | A hand control for the whole project, 0 to 100 %. On its own it does nothing: pick MACRO as a mod's SOURCE (MODS) and send it anywhere, to as many places as you like. GLO > PERF, KNOB 1 to 4. |
| 0x28F | MACRO 3 | 0 to 100 % | 0 | A hand control for the whole project, 0 to 100 %. On its own it does nothing: pick MACRO as a mod's SOURCE (MODS) and send it anywhere, to as many places as you like. GLO > PERF, KNOB 1 to 4. |
| 0x290 | MACRO 4 | 0 to 100 % | 0 | A hand control for the whole project, 0 to 100 %. On its own it does nothing: pick MACRO as a mod's SOURCE (MODS) and send it anywhere, to as many places as you like. GLO > PERF, KNOB 1 to 4. |
| 0x291 | FOLLOW HOLD | OFF, T1, T2, T3, T4, T5, T6, T7, T8 | OFF | Sample and hold for FOLLOW: the followed track's note is taken only when the HOLD track plays, and this track keeps playing it in its own rhythm until the next one. OFF: a new note on each of its own hits. TWEAK, OCT- held, KNOB 4. |
| 0x292 | KEY B | -12 to 12 semitones | 0 | A key change for the CHAIN's section: while the project plays it, every track that FOLLOWs the CHAIN moves its notes this many semitones, scale and all (+5 a fourth up, +7 a fifth, -2 a tone down). STEP tracks move too; drum tracks and OWN tracks keep theirs. A is the key as set. 0: no change. SCL's Key in B and Key in C rows; saved with the project. |
| 0x293 | KEY C | -12 to 12 semitones | 0 | A key change for the CHAIN's section: while the project plays it, every track that FOLLOWs the CHAIN moves its notes this many semitones, scale and all (+5 a fourth up, +7 a fifth, -2 a tone down). STEP tracks move too; drum tracks and OWN tracks keep theirs. A is the key as set. 0: no change. SCL's Key in B and Key in C rows; saved with the project. |
| 0x294 | TIMING SPLIT | 0 to 100 % | 0 | The chance a step plays at half its division: 1/8 to 1/16. HOW says what it does. Never the bar's first step, nor a step that ratchets or ties. The same each time the piece plays; ROLL gives new tosses. 0 off. OCT- held on TIMING, KNOB 1. |
| 0x295 | TIMING HOW | DOUBLE, PUSH, MIX | DOUBLE | What a SPLIT step does. DOUBLE: the note, then a neighbouring note of the scale halfway through the step (a drum: the same hit). PUSH: the note halfway through the step, late only. MIX: tosses for one or the other. OCT- held on TIMING, KNOB 2. |
| 0x296 | FOLLOW HOW | SAME, CHORD, CONTRA, BASS, CANON1, CANON2, CANON3, CANON4, CANON5, CANON6, CANON7, CANON8, HARM | SAME | How FOLLOW turns the other track's note. SAME: that note, SHIFT degrees away. CHORD: the third, fifth or seventh of the chord on it, whichever is nearest this track's last note. CONTRA: moves the other way, mirrored around the first note followed. BASS: an octave or two down, on beats 1 and 3 only. CANON1..8: its note that many notes back. HARM: each note of the scale up the other track goes, the next note up of the chord a CHORD track plays, SHIFT chord notes away (no CHORD track: as SAME). TWEAK, OCT- held, KNOB 2. |
| 0x297 | FOLLOW RHYTHM | OWN, SOURCE, BOTH, KICK | OWN | When a following track plays. OWN: on its own hits. SOURCE: only when the followed track has played a note, so the two move together (a lower track number lands on the same step). BOTH: its own hits and the other's. TWEAK, OCT- held, KNOB 3. |
| 0x298 | PAT GEN | OFF, ON | OFF | ON: each of the track's 8 patterns keeps its own MODE, the generator's knobs, SEED and EVOLVE's EVERY, AMOUNT and LOCK, so switching pattern (by hand, PATTERNS, SONG) switches the generator, which starts again from the pattern's SEED. Turning it ON gives all 8 the settings as they are; COPY copies them with the steps. FORM, TWEAK and the rest stay the track's. OFF: the generator's settings are the track's. EVOLVE, OCT- held, KNOB 3. |
| 0x299 | MIDI OUT DRUM MAP | GM, ROW | GM | The notes a drum track or ATLAS sends out over MIDI. GM: General MIDI's drum notes (kick 36, snare 38, closed hat 42). ROW: one note a drum in a row from 36, in the order of a drum machine's tracks such as the Analog Rytm's: kick, snare, rim, clap, -, low tom, -, -, closed hat, open hat, -, bell. TRANSPOSE moves the row onto the machine's first note. MIDI OUT's sheet (OCT+ held), Drum map T1 to T4. |
| 0x29A | ENTRIES ORDER | AUTO, 1ST, 2ND, 3RD, 4TH | AUTO | When the track comes in: 1ST to 4TH, one a phrase in that order, and out the other way round (last in, first out). AUTO: by ROLE, after the numbered tracks. ANCHOR still never goes out; only AUTO tracks wait for a bass or harmony. GLO > ENTRIES' sheet (OCT+ held), Order T1 to T4. A number another track holds: the two swap. |
| 0x29B | PATTERN DIR | FWD, BACK, PEND, FOLD, RAND, DRUNK | FWD | The order the STEP pattern plays its steps in, each pattern its own. FWD: 1 to the end. BACK: the end to 1. PEND: there and back, the ends once. FOLD: from the ends inwards, 1, the end, 2, .. RAND: any step. DRUNK: a step on or back at random. A pass is still LEN steps, so conditions, Accumulate and pattern changes keep the bar. The pattern's sheet (OCT+ held), Direction. |
| 0x29C | CHORD STRUM | 0 to 250 ms | 0 | A chord's notes start this many ms apart, as a strummed chord (in all at most half its length). OFF: together. OCT- held on GEN, KNOB 2. |
| 0x29D | CHORD DIR | UP, DOWN, ALT | UP | A strum's first note: UP the lowest, DOWN the highest, ALT turns round each strike. OCT- held on GEN, KNOB 3. |
| 0x29E | BUS A MODE | SUM, MAX, MIN, DIFF | SUM | How the mods into BUS A combine. SUM: added, -1..1. MAX: the highest (two gates: either, OR). MIN: the lowest (both, AND). DIFF: how far apart the first two are (two gates: one or the other, XOR). The source BUS A reads the result a block later. MODS' sheet (OCT+ held). |
| 0x29F | BUS A LAG | OFF, 10 ms, 20 ms, 50 ms, 100 ms, 200 ms, 500 ms, 1 s, 2 s, 5 s, 10 s, 20 s | OFF | A slew on BUS A: the time a whole move from 0 to 1 takes, up or down. A gate into a lagged bus rises and falls as an envelope. OFF: none. MODS' sheet (OCT+ held). |
| 0x2A0 | BUS B MODE | SUM, MAX, MIN, DIFF | SUM | How the mods into BUS B combine. SUM: added, -1..1. MAX: the highest (two gates: either, OR). MIN: the lowest (both, AND). DIFF: how far apart the first two are (two gates: one or the other, XOR). The source BUS B reads the result a block later. MODS' sheet (OCT+ held). |
| 0x2A1 | BUS B LAG | OFF, 10 ms, 20 ms, 50 ms, 100 ms, 200 ms, 500 ms, 1 s, 2 s, 5 s, 10 s, 20 s | OFF | A slew on BUS B: the time a whole move from 0 to 1 takes, up or down. A gate into a lagged bus rises and falls as an envelope. OFF: none. MODS' sheet (OCT+ held). |
| 0x2A2 | MOD DEPTH | 0 to 100 % | 100 | How much of every mod's move plays, 0 to 100 %: the moving part (AMOUNT times its source) of each mod, FILL, TEMPO and CC ones too; never an OFFSET, so fixed mods, a CC's base and a GATE's threshold stay. 0: the patch dry. A mod onto MOD DEP (a MACRO) rides it. A GATE onto FILL at 100 % stops holding FILL under 50 %. GLO > PERF's sheet (OCT+ held). |
| 0x2A3 | ANSWER CHORD | ARP, TRUE | ARP | ARP: notes played together are spread one a step apart (the old behaviour, so an answer never surprises an old project). TRUE: they share the step and answer back as a real chord. The GEN sheet (OCT+ held), Chord. |
| 0x2A4 | ANSWER MODE | REPLY, BEND | REPLY | REPLY: it waits for your phrase to end (a bar without a key), then SPACE, then answers it (as before). BEND: it does not wait. Every note comes back TIME steps later while you play, again and again, softer and more changed each time: a delay with a mind of its own. FADE: how many repeats (at the top, on and on). VARY: how far each repeat drifts. SHIFT: the repeats climb or sink, up to that many degrees a bar, a new way each bar. ORDER: the first repeats play your line reversed or shuffled. BREAK: the glitches. VARY, SHIFT, ECHO and BREAK at 0: a plain delay. The GEN sheet (OCT+ held), Mode. |
| 0x2A5 | ANSWER TIME | 1 to 16 | 3 | BEND: the steps between a note and its repeat, and between repeats: 1 to 16 (3: a dotted eighth at 16 steps a bar). The GEN sheet (OCT+ held), Time. |
| 0x2A6 | ANSWER BREAK | 0 to 100 % | 0 | BEND: the chance a repeat glitches, this once: it slips a step early or late, skips, stutters (again a step later) or jumps back to a note you played a little before. 0: never. The GEN sheet (OCT+ held), Break. |
| 0x2A7 | QNT LINK | OWN, LINKED | LINKED | LINKED: one QNT for the whole project, and one MPC degree: changing either on any track sets it on every track. OWN: each track its own, so one track can take MPC pads while others follow the chords (CHRD) or HARM. Turning it on gives every track the selected track's. SCL's QNT link row; on in a new project, saved with it. |
| 0x2A8 | SECTION PC | OFF, ON | OFF | ON: when the CHAIN goes to section A, B or C, the track sends Program Change 0, 1 or 2 on its MIDI OUT channel, so a sequencer or a groovebox on that channel switches its pattern or scene with the piece's form. Sent on the phrase line, before its first notes, and at PLAY; a repeat of the same section sends nothing. Nothing with FORM OFF, MIDI OUT OFF or the track's channel OFF. MIDI OUT's sheet (OCT+ held), Section PC T1 to T4. |
| 0x2A9 | CHORD MOVE WHEN | OFF, LAST, LAST 2, ODD, CHANGE, RAND | OFF | Which strikes of a BEAT, STEP or OFFBEAT chord move (BY), back home on the next: LAST the bar's last, LAST 2, ODD every second, CHANGE the last before a new chord, RAND one a bar. GEN sheet. |
| 0x2AA | CHORD MOVE BY | -2 ST, -1 ST, +1 ST, +2 ST, +3 ST, +1 DEG, +2 DEG, INV+, INV-, OCT+, TOP, LEAD, NOTES, STEPS | +2 ST | How far a strike moves: the whole shape by semitones (ST), up the scale in key (DEG), turned over (INV), an octave, the top note a degree (TOP), or the next chord a semitone below (LEAD). GEN sheet. |
| 0x2AB | BUS C MODE | SUM, MAX, MIN, DIFF | SUM | How the mods into BUS C combine, as BUS A's: SUM, MAX (either, OR), MIN (both, AND), DIFF (the first two apart, XOR). The source BUS C reads the result a block later. MODS' sheet (OCT+ held). |
| 0x2AC | BUS C LAG | OFF, 10 ms, 20 ms, 50 ms, 100 ms, 200 ms, 500 ms, 1 s, 2 s, 5 s, 10 s, 20 s | OFF | A slew on BUS C, as BUS A's: the time a whole move from 0 to 1 takes. OFF: none. MODS' sheet (OCT+ held). |
| 0x2AD | BUS D MODE | SUM, MAX, MIN, DIFF | SUM | How the mods into BUS D combine, as BUS A's: SUM, MAX (either, OR), MIN (both, AND), DIFF (the first two apart, XOR). The source BUS D reads the result a block later. MODS' sheet (OCT+ held). |
| 0x2AE | BUS D LAG | OFF, 10 ms, 20 ms, 50 ms, 100 ms, 200 ms, 500 ms, 1 s, 2 s, 5 s, 10 s, 20 s | OFF | A slew on BUS D, as BUS A's: the time a whole move from 0 to 1 takes. OFF: none. MODS' sheet (OCT+ held). |
| 0x2AF | ATLAS BANK | ALL, DUB, REGGAE, TECHNO, HIP-HOP, DNB, HOUSE, AMBIENT, BREAKS, ELECTRO, GARAGE, HALFTIME, DOWNTEMPO, AFRO | ALL | The map X and Y scan: ALL is the original one, the others a genre's own. In each, Y picks one of five feels of the genre and X goes from its bare skeleton to its fullest, so the grid never leaves the genre. DUB, REGGAE and AFRO play the snare part on the rim, TECHNO, HOUSE and ELECTRO on the clap. GEN sheet. |
| 0x2B2 | FLOURISH WHERE | OFF, BAR 2, BAR 4, BAR 8 | OFF | When the track plays its FLOURISH: on the last bar of every 2, 4 or 8 bars since PLAY, every time, so the piece stays a composition. OFF: never. TIMING sheet. |
| 0x2B3 | FLOURISH WHAT | DOUBLE, DROP, ECHO, OCTAVE | DOUBLE | The move, after whatever the generator or the steps play: DOUBLE each note twice (drums a roll), DROP silent, ECHO the track thrown to the echo (over MIDI: its notes repeat, as FX > ECHO), OCTAVE an octave away (bass down, the rest up; drums a roll). Always in key. TIMING sheet. |
| 0x2B4 | FLOURISH HEAT | 1, 2, 3 | 1 | How much: 1 the bar's last step, 2 its last two, 3 the last two harder (a faster roll, ECHO with REPEAT lifted). TIMING sheet. |
| 0x2B5 | GEN LANE | ALL, BD, SD, CP, CH, OH, TM, RS, CB | ALL | On a DRUM track, the drum every note of the generator plays: ALL lets its pitches pick the drums (kick, snare, hats as the notes fall), BD to CB keep every hit on that one, so the generator gives only the rhythm and the accents. Other tracks: no effect. GEN sheet. |
| 0x2B6 | GEN RANGE | OFF, 1 OCT, 2 OCT, 3 OCT | OFF | Keeps any generator's notes inside 1, 2 or 3 octaves from its home note (C2 for TURING and MARKOV, C3 for the others), folding the rest in by octaves, so they stay in key. SPAN still spreads them first. OFF: as the generator plays. GEN sheet. |
| 0x2B7 | CHORD NOTE 1 | -12 to 12 | 0 | With MOVE BY NOTES, how far the chord's lowest note moves on the strikes MOVE WHEN picks, -12 to 12, in semitones or scale degrees (IN). GEN sheet. |
| 0x2B8 | CHORD NOTE 2 | -12 to 12 | 0 | With MOVE BY NOTES, how far the chord's second note moves, as NOTE 1. GEN sheet. |
| 0x2B9 | CHORD NOTE 3 | -12 to 12 | 0 | With MOVE BY NOTES, how far the chord's third note moves, as NOTE 1. GEN sheet. |
| 0x2BA | CHORD NOTE 4 | -12 to 12 | 0 | With MOVE BY NOTES, how far the chord's fourth note (and any above it) moves, as NOTE 1. GEN sheet. |
| 0x2BB | CHORD NOTES IN | ST, DEG | ST | MOVE BY NOTES' offsets in semitones (ST) or steps of the track's scale (DEG: the moved notes stay in key). GEN sheet. |
| 0x2BC | CHORD STEPS | 1 to 16 | 4 | With MOVE BY STEPS, how many strikes the transposes run over, 1 to 16: each strike of a chord (any HIT but HOLD) takes the next one, from PLAY and round. Set them on the STEPS page, in semitones or scale degrees (IN); 0 leaves a strike as it is. |
| 0x2BD | CHORD SPREAD | OFF, +1, +2, +3 | OFF | Opens a chord over 1 to 3 octaves more: its lowest note stays, its top note goes up them all, the notes between in proportion. After VOIC; OFF leaves the chord as VOIC makes it. SCL > CHORD. |
| 0x2BE | CHORD BASS | OFF, -1, -2 | OFF | Adds the chord's root 1 or 2 octaves down, below every other note: for a bass synth on its own channel (BASS CH). Only a chord of two notes or more; a full six-note chord gives up its fifth. OFF: no bass note. SCL > CHORD. |
| 0x2BF | BASS CHANNEL | SAME, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 | SAME | The MIDI channel BASS's note goes out on: SAME, the track's own, or 1 to 16. The chords the track makes as it plays (keys, MIDI in, the CHORD generator); notes recorded into steps go out as they are. FX > CHANNELS. |
| 0x2C0 | CHANNEL SPREAD | OFF, CHORD, ROUND | OFF | Spreads a POLY track's notes over COUNT channels from its own, for a synth with a voice a channel: CHORD puts each note of a chord (played, or a step's) on the next channel up (the lowest on the track's), ROUND each new note on the next channel with nothing playing. A microtonal scale then bends each note on its own channel. MONO tracks and kits stay on one channel; ECHO's repeats follow their note. OFF: one channel. FX > CHANNELS. |
| 0x2C1 | CHANNEL COUNT | 2 to 8 | 6 | How many channels SPREAD uses, 2 to 8, from the track's own up (past 16: round to 1). FX > CHANNELS. |
| 0x2C2 | LANE NOTE | 0 to 127 | 0 | The note a drum lane sends: AUTO, the track's DRUM MAP (GM: the kick 36, the snare 38 .. ROW: a row from 36), or any note, for a drum machine with its own map. The black keys pick the lane. SEQ > LANE. |
| 0x2C3 | LANE CHANNEL | SAME, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 | SAME | The MIDI channel a drum lane sends on: SAME, the track's, or 1 to 16, so one drum track plays several machines. SEQ > LANE. |
| 0x2C4 | LANE LENGTH | 0 to 64 | 0 | A drum lane's own length, 1 to 64 steps, against the track's: a lane of 3 or 7 steps drifts over a bar of 16 (polymeter). It reads the grid's steps from the first. 0: the track's LEN (TRK). SEQ > LANE. |
| 0x2C5 | LANE DIVISION | TRK, 1/4, 1/8, 1/16, 1/32, 8T, 16T, 1/2, 1/1, 2BAR, 4BAR | TRK | A drum lane's own step length, 1/4 to 4 bars, against the track's DIV: hats in 1/32 over a kick in 1/16. TRK: the track's DIV and swing. SEQ > LANE. |
| 0x2C6 | LANE EUCLID | 0 to 64 | 0 | Plays this many hits spread as evenly as they go over the lane's length (a Euclidean rhythm) in place of the lane's hits on the grid, which stay as they were. 0: the grid. SEQ > LANE+. |
| 0x2C7 | LANE ROTATE | 0 to 63 | 0 | Turns the lane's Euclidean rhythm this many steps on. Only with EUCL. SEQ > LANE+. |
| 0x2C8 | LANE CHANCE | 0 to 100 % | 100 | The chance each hit of the lane plays, on top of the step's own CHANCE. 100: every hit. SEQ > LANE+. |
| 0x2C9 | LANE RATCHET | STEP, x1, x2, x3, x4, x5, x6, x7, x8 | STEP | Plays each hit of the lane 1 to 8 times in equal parts of its step, in place of the step's RATCH: rolls on the hats only. STEP: the step's own. SEQ > LANE+. |
| 0x2CA | LANE CONDITION | OFF, 1:2, 2:2, 1:3, 2:3, 3:3, 1:4, 2:4, 3:4, 4:4, 1:8, 8:8, FILL, !FILL, 1ST, !1ST | OFF | A condition the lane's hits must meet as well as the step's: 1:2 every other pass of the lane, FILL while FILL is held, 1ST the first pass (!1ST all but). OFF: every pass. SEQ > LANE+ (Tessera MIDI: OCT- held). |
| 0x2CB | LANE NUDGE | -20 to 20 ms | 0 | Sends the lane's notes up to 20 ms late or early, on top of the step's NUDGE and the track's: a hat a little behind the beat, or a slow machine lined up. Early makes the others wait (as the track's NUDGE). SEQ > LANE+, OCT- held. |
| 0x2CC | ENTRIES A | AUTO, IN, OUT, FADE | AUTO | What the track does in the FORM's A sections. AUTO: ENTRIES decides. IN: the track always plays there. OUT: never. FADE: it plays, fading in over the section's first phrase and out over its last. GLO > ENTRIES with OCT- held, the selected track's, KNOB 2. |
| 0x2CD | ENTRIES B | AUTO, IN, OUT, FADE | AUTO | What the track does in the FORM's B sections. AUTO: ENTRIES decides. IN: the track always plays there. OUT: never. FADE: it plays, fading in over the section's first phrase and out over its last. GLO > ENTRIES with OCT- held, the selected track's, KNOB 3. |
| 0x2CE | ENTRIES C | AUTO, IN, OUT, FADE | AUTO | What the track does in the FORM's C sections. AUTO: ENTRIES decides. IN: the track always plays there. OUT: never. FADE: it plays, fading in over the section's first phrase and out over its last. GLO > ENTRIES with OCT- held, the selected track's, KNOB 4. |
| 0x2CF | ARP FAST | OFF, 10HZ, 12HZ, 15HZ, 20HZ, 25HZ, 30HZ, 40HZ, 50HZ, 60HZ | OFF | The arp at 10 to 60 notes a second, whatever the tempo: chords that buzz as one tone. Turn ARP's RATE past 1/32. At the top of GATE each note is tied to the next, so a LEGATO synth slides without starting its envelope again. OFF: RATE's division. |
| 0x2D0 | ARP OCTAVE MODE | UP, UP/DN, EACH | UP | How the arp goes through its octaves: UP, all the notes an octave at a time, then the next; UP/DN, up and back down; EACH, each note through all its octaves before the next. ARP+. |
| 0x2D1 | ARP RESTART | OFF, CHORD, BAR | OFF | When the arp's pattern (and its steps) starts again from the top: OFF, only at the first key; CHORD, at each new note or chord; BAR, on each bar line. ARP+. |
| 0x2D2 | ARP FROM | KEYS, T1, T2, T3, T4, T5, T6, T7, T8 | KEYS | What the arp plays: KEYS, the notes held (or from MIDI IN); T1 to T8, the notes that track plays, such as a CHORD track's chord (mute that track to hear only the arp). ARP+. |
| 0x2D3 | ARP STEPS LENGTH | 0 to 16 | 0 | The arp's own sequence, 1 to 16 steps: each arp note takes the next step's offset, ratchet, accent and gate; a rest leaves a gap and the note waits. OFF: none. ARP+, ARP SEQ with OCT- held. |
| 0x2D4 | ARP STEP | 1 to 16 | 1 | Which of the arp's steps ARP SEQ edits. |
| 0x2D5 | ARP STEP NOTE | -25 to 24 | 0 | The step's offset, -24 to +24 semitones, added to the arp's note; all the way left: REST. ARP SEQ. |
| 0x2D6 | ARP STEP RATCHET | x1, x2, x3, x4 | x1 | Plays the step's note 1 to 4 times in equal parts of it. ARP SEQ. |
| 0x2D7 | ARP STEP ACCENT | OFF, ON | OFF | ON plays the step's note at full velocity. ARP SEQ. |
| 0x2D8 | ARP STEP GATE | AUTO, 10%, 25%, 50%, 75%, 100%, TIE | AUTO | The step's note length: AUTO, the arp's GATE; 10 to 100 % of the step; TIE, held into the next note (a LEGATO synth slides). ARP SEQ, OCT- held. |
| 0x2D9 | PORT | ALL, DEV 1, DEV 2, DEV 3, DEV 4 | ALL | Where the track's MIDI goes with the USB HOST on and several devices on the hub: ALL, to every device; DEV 1 to DEV 4, to that device only (ABOUT lists them by name). The computer, with the FM-1 as a USB device, gets every track. FX > ROUTE. |
| 0x2DA | SPLIT LOW | 0 to 127 | 0 | The lowest note (as played) of the SPLIT's range. FX > ROUTE. |
| 0x2DB | SPLIT HIGH | 0 to 127 | 127 | The highest note (as played) of the SPLIT's range. FX > ROUTE. |
| 0x2DC | SPLIT CHANNEL | OFF, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 | OFF | The notes from LOW to HIGH go out on this channel instead of the track's, the rest on the track's: a bass on one synth and chords on another from one part. OFF: no split. FX > ROUTE. |
| 0x2DD | VELOCITY LAYER | 0 to 127 | 0 | Notes played this hard or harder (1 to 127) go out on VEL CH instead: a second sound for the loud notes. Over the SPLIT. OFF: none. FX > ROUTE, OCT- held. |
| 0x2DE | VELOCITY LAYER CHANNEL | OFF, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 | OFF | The channel of the VELOCITY LAYER's notes. OFF: none. FX > ROUTE, OCT- held. |
| 0x2DF | PROGRAM | 0 to 128 | 0 | A Program Change (1 to 128) the track sends on its channel when the project loads and when set, after its BANK: the sound or pattern the gear should play. OFF: none. FX > PROGRAM. |
| 0x2E0 | BANK | 0 to 128 | 0 | Bank Select (CC 0, 0 to 127) sent before the PROGRAM. OFF: none. FX > PROGRAM. |
| 0x2E1 | SUB BANK | 0 to 128 | 0 | Bank Select's fine part (CC 32, 0 to 127) sent before the PROGRAM. OFF: none. FX > PROGRAM. |
| 0x2E2 | PROGRAM A | 0 to 128 | 0 | The Program Change the track sends when the FORM goes to an A section (with the BANK). OFF: none, or SECTION PC's. FX > PROGRAM, OCT- held. |
| 0x2E3 | PROGRAM B | 0 to 128 | 0 | The Program Change the track sends when the FORM goes to a B section. OFF: none, or SECTION PC's. FX > PROGRAM, OCT- held. |
| 0x2E4 | PROGRAM C | 0 to 128 | 0 | The Program Change the track sends when the FORM goes to a C section. OFF: none, or SECTION PC's. FX > PROGRAM, OCT- held. |
| 0x2E5 | CROW OUTPUT | 1 to 4 | 1 | Which of crow's four outputs MIDI SETUP > CROW sets. crow (monome) on the USB host's hub takes lines of Lua over USB: the FM-1 plays its outputs and reads its inputs. |
| 0x2E6 | CROW MODE | OFF, PITCH, GATE, TRIG, ENV, LFO, MOD, CLOCK, RESET | OFF | What the output plays. PITCH: the track's latest note, 1 V an octave (REF 0 V). GATE: 5 V while a note of the track sounds. TRIG: a short pulse at each of its notes. ENV, LFO: the track's envelope or LFO as a voltage. MOD: a mod's value. CLOCK: a pulse each division from PLAY. RESET: a pulse at PLAY. OFF: nothing (all OFF: nothing goes to crow). The first one set stops crow's own script. MIDI SETUP > CROW. |
| 0x2E7 | CROW FROM | 0 to 31 | 0 | PITCH to LFO: the track (T1 to T8). MOD: the mod (MOD 1 to 32). CLOCK: the division, 1/4 to 1/32 or each clock pulse (PPQN). MIDI SETUP > CROW. |
| 0x2E8 | CROW SLEW | 0 to 100 | 0 | PITCH: the glide to each note. ENV, LFO, MOD: the smoothing (at least 9 ms). OFF: none. MIDI SETUP > CROW. |
| 0x2E9 | CROW RANGE | AUTO, 5V BI, 0-10V, 0-5V | AUTO | ENV, LFO, MOD: the voltage they span. AUTO: 0 to 5 V, or -5 to 5 V for a two-way source (the LFO); 5V BI (-5 to 5 V), 0-10V, 0-5V. MIDI SETUP > CROW, OCT- held. |
| 0x2EA | CROW TRANSPOSE | -24 to 24 st | 0 | PITCH: semitones added to the notes, -24 to 24 (the track's TRANSPOSE too). FX > CROW, OCT- held. |
| 0x2EB | CROW REFERENCE | 0 to 127 | 60 | The note PITCH outputs play at 0 V, every output's (C4 by default). MIDI SETUP > CROW, OCT- held. |
| 0x2EC | CROW INPUT 1 | OFF, CV, GATE, CLOCK | OFF | What crow's input 1 does. CV: its voltage, 50 times a second, as the mod source CROW 1 (-5 to 5 V). GATE: 1 while it is above 1 V (into a track's CLOCK mod, each gate steps the track). CLOCK: each rising edge a MIDI clock pulse from crow (MENU's clock in follows it at its PPQN: 4 for sixteenths). OFF: none. MIDI SETUP > CROW IN. |
| 0x2ED | CROW INPUT 2 | OFF, CV, GATE, CLOCK | OFF | As INPUT 1, for crow's input 2 (the mod source CROW 2). MIDI SETUP > CROW IN. |
| 0x2EE | EXTRA PAD IN | 0 to 127 | 0 | On a drum or ATLAS track, an extra pad X1 to X4 (SEQ > LANE, white keys 1 to 4): the note in the steps it catches, beside the 8 lanes (a crash, another pad recorded from MIDI IN). It goes out as NOTE (AUTO: the same) on CH. OFF: none. |
| 0x2EF | SCENE A | 1 to 8 | 1 | The scene at XFADE's left end, 1 to 8: every track's four HOME knob values (a CC's value or GATE). With XFADE all the way left, turning a HOME knob stores it in A. GLO > SCENES. |
| 0x2F0 | SCENE B | 1 to 8 | 2 | The scene at XFADE's right end, 1 to 8; with XFADE all the way right, turning a HOME knob stores it in B. GLO > SCENES. |
| 0x2F1 | XFADE | 0 to 127 | 0 | Crossfades every track's HOME knobs from scene A (0) to scene B (127), sending each CC as it moves, as a crossfader between two mixes. GLO > SCENES. |
| 0x2F2 | ACCENT CC | 0 to 119 | 0 | A CC that tells the track's accents apart: 127 just before an accented step's note, 0 before the others (sent when it changes), for an accent input through a MIDI-to-CV module. OFF: none. FX > MODULAR. |
| 0x2F3 | SLIDE CC | 0 to 119 | 0 | A CC that tells the track's slides apart: 127 just before a sliding step's note, 0 before the others, for a slide or glide input through a MIDI-to-CV module. OFF: none. FX > MODULAR. |
| 0x2F4 | FINE TUNE | -50 to 50 ct | 0 | Tunes the track's notes -50 to +50 cents, as a pitch bend sent before them (EDIT > VOICE's BEND sets the synth's bend range), to tune an oscillator by ear. FX > MODULAR. |
| 0x2F5 | GATE MODE | PLAY, TRIG, HELD | PLAY | How long the track's notes stay on. PLAY: as the steps and keys play them. TRIG: 10 ms each, for an envelope or drum module that wants a trigger. HELD: until the track's next note, a gate always open between notes (LEGATO or UNISON: the next note first, so the gear glides). FX > MODULAR. |
| 0x2F6 | SCENES FOLLOW | OFF, ARC, FORM, 1 BAR, 2 BAR, 4 BAR, 8 BAR | OFF | Moves XFADE by itself while the piece plays. ARC: with the ENERGY tide (with a PIECE LENGTH, its shape), sparse at scene A, full at B. FORM: with the CHAIN's section, A at scene A, B at scene B, C halfway, on the section's line; 1 to 8 BAR: the same, gliding there over that many bars. OFF: XFADE as you set it. GLO > SCENES, KNOB 4. |
| 0x2F7 | ENTRIES FADE CC | OFF, CC 7, CC 11 | OFF | How a track's ENTRIES FADE reaches the gear. OFF: by the notes' velocity. CC 7: its MIXER LEVEL sent lower and higher as it fades (a held pad or drone fades too). CC 11: an expression CC from 0 to 127, LEVEL left alone. GLO > ENTRIES, OCT+ held. |
