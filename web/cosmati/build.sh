#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Online Cosmati: the plugin's core and window for a browser, into build/cosmati/ (web/cosmati/README.md).
#   web/cosmati/build.sh        (after platform/plugin/gen.py, which makes build/gen/)
# Two WebAssembly modules from the plugin's sources:
#   srv.wasm  the core (platform/plugin/core_defs.txt's options: 8 tracks, SID, SID KIT, PLAITS ..), two private copies
#             (core_copies.h), and srv_web.cpp: runs in the page's AudioWorklet (worklet.js)
#   gui.wasm  the plugin's window, platform/plugin/panel.cpp, and gui_web.cpp: runs on the page's thread (app.js),
#             drawing into a canvas
# Needs Emscripten (emcc): on the PATH, or emsdk in ~/emsdk (or $EMSDK). Serve build/cosmati/ over http(s)
# (python3 -m http.server -d build/cosmati) and open it: AudioWorklet needs a server.
set -e
cd "$(dirname "$0")/../.."
command -v emcc >/dev/null 2>&1 || PATH="${EMSDK:-$HOME/emsdk}/upstream/emscripten:$PATH"
command -v emcc >/dev/null 2>&1 || { echo "emcc not found: install Emscripten (emsdk)"; exit 1; }
for f in core_syms.h plugin_demos.h melodee_tables.h; do
    [ -f build/gen/$f ] || { echo "run platform/plugin/gen.py first (build/gen/$f)"; exit 1; }
done
OUT=build/cosmati
OBJ=build/cosmati-obj
mkdir -p "$OUT" "$OBJ"
P=platform/plugin
MI=firmware/third_party/mi
JOBS=$(nproc 2>/dev/null || echo 4)

# the plugin's core options (core_defs.txt), but its name
set --
while IFS= read -r d; do
    case "$d" in ""|"#"*) continue ;; MELODEE_VERSION=*) d='MELODEE_VERSION="web"' ;; esac
    set -- "$@" "-D$d"
done < $P/core_defs.txt
CORE_FLAGS="-O2 -ffp-contract=off -w -I$P -Iplatform/core -Ibuild/gen -Ifirmware/src"
COMMON="-O2 -fno-exceptions -fno-rtti"

# MACRO's Plaits voice (as CMakeLists.txt's tessera-plaits), once; each object rebuilt only when its source is newer
pids=""
for src in $MI/plaits/dsp/*.cc $MI/plaits/dsp/*/*.cc $MI/plaits/resources.cc $MI/stmlib/dsp/*.cc $MI/stmlib/utils/*.cc firmware/src/macro_glue.cc; do
    o="$OBJ/mi_$(echo "$src" | tr '/' '_' | sed 's/\.cc$/.o/')"
    if [ ! -f "$o" ] || [ "$src" -nt "$o" ]; then
        em++ $COMMON -w -I$MI -Ifirmware/src -DTEST -DPLAITS_LEAN -DPLAITS_SAMPLE_RATE=44100.0f -DPLAITS_SAMPLE_RATE_EXACT \
            -DPLAITS_BLOCK_SIZE=16 -D_USE_MATH_DEFINES -include stdio.h -c "$src" -o "$o" &
        pids="$pids $!"
        [ $(echo $pids | wc -w) -ge "$JOBS" ] && { for p in $pids; do wait $p; done; pids=""; }
    fi
done
for p in $pids; do wait $p; done
# the core, two copies (core_copy.c, each under its own names), and the table of them
for k in 0 1; do
    emcc $CORE_FLAGS "$@" -DTESS_PFX=tc${k}_ -c $P/core_copy.c -o $OBJ/core$k.o &
done
emcc -O2 -I$P -Iplatform/core -DTESS_PLUGIN_COPIES=2 -c $P/core_copies.c -o $OBJ/copies.o
wait
# the audio half
em++ $COMMON -std=c++17 -w -I$P -Iplatform/core -Ibuild/gen -Iweb/cosmati -c web/cosmati/srv_web.cpp -o $OBJ/srv_web.o
for f in projfile midifile midirender; do
    em++ $COMMON -std=c++17 -w -I$P -Iplatform/core -c $P/$f.cpp -o $OBJ/$f.o
done
em++ -O2 --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=1048576 -sINITIAL_MEMORY=67108864 -sALLOW_MEMORY_GROWTH=1 \
    -sFILESYSTEM=0 -o "$OUT/srv.wasm" $OBJ/srv_web.o $OBJ/projfile.o $OBJ/midifile.o $OBJ/midirender.o $OBJ/core0.o $OBJ/core1.o $OBJ/copies.o $OBJ/mi_*.o
# the panel half
em++ $COMMON -std=c++17 -w -I$P -Iplatform/core -Ifirmware/src -Iweb/cosmati -c $P/panel.cpp -o $OBJ/panel.o
em++ $COMMON -std=c++17 -w -I$P -Iplatform/core -Ifirmware/src -Iweb/cosmati -c web/cosmati/gui_web.cpp -o $OBJ/gui_web.o
em++ -O2 --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=1048576 -sINITIAL_MEMORY=33554432 -sALLOW_MEMORY_GROWTH=1 \
    -sFILESYSTEM=0 -o "$OUT/gui.wasm" $OBJ/gui_web.o $OBJ/panel.o
cp web/cosmati/index.html web/cosmati/app.js web/cosmati/worklet.js web/cosmati/wasi.js web/cosmati/bench.html \
    web/cosmati/bench.js "$OUT/"
echo "cosmati  $OUT/srv.wasm $(wc -c < "$OUT/srv.wasm") B, $OUT/gui.wasm $(wc -c < "$OUT/gui.wasm") B   (serve $OUT/ and open index.html)"
