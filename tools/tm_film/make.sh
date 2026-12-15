#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Theo Dainis (melodee-tess)
# Tessera MIDI 1.0's video (assets/video/tessera-midi-1.0.mp4), made again from the code:
#   tools/tm_film/make.sh        writes build/tm_film/tessera-midi-1.0.mp4 (about 8 minutes on two cores)
# Tessera MIDI's firmware, built for this computer, plays the pieces (tests/tm_film.c): its screens are the film's, the
# MIDI and the crow lines it sends are played by Tessera Synth's engines (tests/tm_voices.c) and by approximations of
# the modules (tests/tm_modules.c), and light the cables. The Map tab is the real web editor. Needs gcc, ffmpeg, python3 with numpy, scipy,
# Pillow, OpenCV and Playwright (CHROME=path: a browser of your own), build/gen (./build.sh), and the splash's drawing
# code (INTRO_C: tessera-notes docs/video/3.3/intro_render.c).
# (LANDSCAPE's rain leaving with the old shore needs PR #1395's ui_land.c.)
set -e
cd "$(dirname "$0")/../.."
export TM_FILM="${TM_FILM:-$PWD/build/tm_film}"
INTRO_C="${INTRO_C:-../tessera-notes/docs/video/3.3/intro_render.c}"
mkdir -p "$TM_FILM/film/intro"
FW="-w -O2 -ffp-contract=off -Ibuild/gen -Ifirmware/src -Itests"
MIDI="-DTESSERA_MIDI_ONLY=1 -DMELODEE_PHYS=0 -DMELODEE_ORACLE=0 -DMELODEE_TRIO=0 -DMELODEE_USB_AUDIO=0 -DMELODEE_ACCESS=1
 -DCORE_TRACKS=8 -DMELODEE_VOICE_BUDGET=0 -DTESS_LFO_SLOPE=1 -DTESS_PC_IN=1 -DTESS_GENERATE=0"
COSM="-Iplatform/core -DMELODEE_USB_AUDIO=1 -DMELODEE_ACCESS=0 -DMELODEE_FM6=1 -DMELODEE_PHYS=1 -DMELODEE_PHASE=1
 -DMELODEE_ECHO_RING=65536 -DCORE_TRACKS=8 -DMELODEE_VOICE_BUDGET=0 -DTESS_PC_IN=1 -DTESS_LFO_SLOPE=1"
gcc $FW $MIDI '-DMELODEE_VERSION="v1.0"' -o "$TM_FILM/tm_film" tests/tm_film.c -lm
gcc $FW $MIDI '-DMELODEE_VERSION="v1.0"' -o "$TM_FILM/intro" "$INTRO_C" -lm
gcc $FW $COSM '-DMELODEE_VERSION="film"' -o "$TM_FILM/tm_voices" tests/tm_voices.c -lm
gcc -O3 -ffast-math -w -o "$TM_FILM/tm_modules" tests/tm_modules.c -lm
for s in rig modular map drums grow chords midi slow form moves short; do "$TM_FILM/tm_film" $s "$TM_FILM/film/$s"; done
"$TM_FILM/intro" "$TM_FILM/film/intro" "FM-1 FIRMWARE" yellow
python3 tools/tm_film/mapfilm.py
python3 tools/tm_film/mk_sound.py
python3 tools/tm_film/render.py "$@"
[ $# = 0 ] || exit 0
python3 tools/tm_film/srt.py
(cd "$TM_FILM/film" && ls v*.mp4 | grep -v tmp | sed "s/.*/file '&'/" > list.txt &&
    ffmpeg -y -loglevel error -f concat -safe 0 -i list.txt -i audio.wav -map 0:v -map 1:a -c:v copy -c:a aac -b:a 256k \
        -ar 48000 -movflags +faststart ../tessera-midi-1.0.mp4)
echo "$TM_FILM/tessera-midi-1.0.mp4"
python3 tools/tm_film/short.py     # tessera-midi-1.0-short.mp4
