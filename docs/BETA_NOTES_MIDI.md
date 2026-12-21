# What's new in the Tessera MIDI test build

Shown on the installer under the Tessera MIDI choice while it is a test build (beta/X.Y-tmN: web/publish_midi.py --notes,
from the beta workflow). Only the "## " headings and the "- " lines are shown, as plain text.

Found a problem? Open an issue: <https://github.com/Rastapopolix/tessera/issues> (say "Tessera MIDI", the version,
the steps, what you expected and what happened).

Tessera MIDI 1.0 is out: docs/RELEASE_MIDI_1.0.md. What the test builds before it added (tm1 to tm27) is in this file's
history. New entries go under a heading for the next test build, above Good to know.

## New since 1.0: edit the piece on the FM-1's MAP
- GLO > MAP, at the marker KNOB 1 moves: KNOB 2 picks a track, KNOB 3 sets what it does in that section (AUTO, IN, OUT, FADE; every section with that letter, marked along its row), KNOB 4 how many phrases the section lasts. OCT- held, KNOB 4 sets the energy there (PIECE's SHAPE on USER).
- While the marker shows, white keys 1 to 8 pick a track and OK (OCT+) plays the piece from that phrase, stopped or playing. With CLOCK OUT on, other gear gets Song Position and CONTINUE.
- The marker is at the start of its phrase, where its time is (0:00 at the piece's beginning), not in the middle.
- Please tell us: does your other gear land on the right bar when you play from the marker?

## New: make any track a drum track
- MENU > MIDI SETUP > MIDI OUT, hold OCT+: Drums T1 to T4 (tracks 5 to 8: PRESETS right first) turn a track into a drum track, with its 8 lanes and the DRUM channel, or back into a note track. No new song needed, and it works while playing (the track's notes let go first). Undo puts it back.
- Before, the only way was NEW SONG's DRUMS role, or track 4 of a new project.

## Good to know
- No hub needed for one device with its own power (batteries or its own supply): with USB HOST on, a USB-C to USB-C cable straight from the FM-1 works. Tried with an EP-40 and with a second FM-1 running another firmware as a USB MIDI device. A device powered by its USB port, or more than one device, still needs a powered hub.
- Back up with the web editor first. Tessera MIDI keeps bigger projects in the flash the user presets and FM6 voice banks used: once a big project is saved there, those presets are gone when you go back to the standard build.
- A project of more than about 38 KB opens only in Tessera MIDI. A very full one may say PROJECT TOO BIG.
- Back to the synths: choose Tessera Synth in the installer.
- A very long project saved in slot C or D can overwrite the official firmware's radio calibration. Tessera never uses it, but if you go back to the official firmware, its Bluetooth MIDI may not work as well.
