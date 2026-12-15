# What's new in the Tessera MIDI test build

Shown on the installer under the Tessera MIDI choice while it is a test build (beta/X.Y-tmN: web/publish_midi.py --notes,
from the beta workflow). Only the "## " headings and the "- " lines are shown, as plain text.

Found a problem? Open an issue: <https://github.com/Rastapopolix/tessera/issues> (say "Tessera MIDI", the version,
the steps, what you expected and what happened).

Tessera MIDI 1.0 is out: docs/RELEASE_MIDI_1.0.md. What the test builds before it added (tm1 to tm27) is in this file's
history. New entries go under a heading for the next test build, above Good to know.

## New since 1.0
- LANDSCAPE: when the CHAIN moves to a new section, the rain on the water is left behind with the old shore instead of staying put on the screen.

## Good to know
- No hub needed for one device with its own power (batteries or its own supply): with USB HOST on, a USB-C to USB-C cable straight from the FM-1 works. Tried with an EP-40 and with a second FM-1 running another firmware as a USB MIDI device. A device powered by its USB port, or more than one device, still needs a powered hub.
- Back up with the web editor first. Tessera MIDI keeps bigger projects in the flash the user presets and FM6 voice banks used: once a big project is saved there, those presets are gone when you go back to the standard build.
- A project of more than about 38 KB opens only in Tessera MIDI. A very full one may say PROJECT TOO BIG.
- Back to the synths: choose the standard build in the installer.
- A very long project saved in slot C or D can overwrite the official firmware's radio calibration. Tessera never uses it, but if you go back to the official firmware, its Bluetooth MIDI may not work as well.
