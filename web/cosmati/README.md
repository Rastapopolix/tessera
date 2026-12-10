# Cosmati online

Cosmati, the plugin (platform/plugin), in a browser: the same 8-track core with the plugin's engines (SID, SID KIT,
PLAITS: `platform/plugin/core_defs.txt`) and the same window (`platform/plugin/panel.cpp`), on a desktop or a tablet.
A phone's screen is too small for the window as it is.

## How it is built

Two WebAssembly modules, from the plugin's own sources:

| Module | Runs in | What it is |
|---|---|---|
| `srv.wasm` | the page's AudioWorklet (`worklet.js`) | the core, two private copies (`core_copies.h`: one plays, the other is SAVE FOR FM-1's and MIDI's spare), and `srv_web.cpp`: what the plugin instance does for its window (`tessera_clap.cpp`): the window's input between blocks, the view ~30 times a second, the project files, GENERATE, A / B, TRACK, the cards |
| `gui.wasm` | the page's thread (`app.js`) | the plugin's window (`panel.cpp`) and `gui_web.cpp`: the mouse and the keys handed to it as the plugin's GUIs do (`gui_x11.cpp`), the window drawn into a canvas |

The two talk in `wire.h`'s messages (a kind byte, then little-endian fields; the core's view crosses as its bytes,
both modules being built by the same compiler). `app.js` and `worklet.js` carry them without reading them, except
the few for the page itself (`TO_PAGE` and up): a file to save, the browser's storage, MIDI out, the open picker.
What the plugin's window asks its instance at once (a value's words, a card's rows) comes back a frame later.

The panel runs in its web mode (`Panel::set_web`): its menu has no SIZE (the page fits the browser's window), FM-1 USB,
LISTEN, SPLIT, OUTPUTS, CLOCK or SAMPLES. The plugin leaves it off.

## What works

- Everything on the panel the plugin has: the FM-1's pages, the sections, GENERATE, A / B and MORPH, TRACKS (MODE
  WIDE or TALL), the cards, the word lists, the right-click menus, HOVER HELP, the skins and inks, the computer
  keyboard (as the plugin's), Ctrl+O / Ctrl+S and the other shortcuts.
- OPEN and SAVE through the browser's file pickers (a .tsp, or an FM-1 backup .json); SAVE FOR FM-1; MIDI (a .mid
  clip: the notes since PLAY, or 16 bars from the top when stopped); DEMOS in the bar.
- The browser keeps slots A..D (SAVE > PROJECT), the project as it is (every 3 seconds) and the window's settings
  (IndexedDB and localStorage), so a visit carries on from the last.
- Web MIDI (MIDI in the bar): every input plays Cosmati; MIDI OUT sends the tracks' notes to a port.
- Touch: one finger is the mouse; RIGHT CLICK in the bar (touch screens only) makes the next tap a right-click.
- CPU in the bar (the share of real time the core takes) and `bench.html`, which runs the core on the device as fast
  as it goes with each demo and draws the window, for a phone or tablet before trying it.

## Not here

No DAW sync, track outputs or stems; no user samples (KIT USER); no LISTEN; no FM-1 link; no CLOCK OUT. Safari on an
iPhone or iPad has no Web MIDI. A phone layout is a later phase.

## Build and run

Needs Emscripten (6.0.12, as the web simulator; on the PATH, or emsdk in `~/emsdk`) and the plugin's generated headers:

```
python3 platform/plugin/gen.py            # build/gen/ (Pillow with Raqm, fontTools, clang, nm), as the plugin
web/cosmati/build.sh                       # build/cosmati/: index.html, bench.html, srv.wasm, gui.wasm, the scripts
node web/cosmati/test_cosmati.mjs          # both halves wired together, without a browser
python3 -m http.server -d build/cosmati    # then open http://localhost:8000 (AudioWorklet needs a server)
```

The workflow `cosmati-web.yml` builds and tests it on pull requests that touch it, and keeps `build/cosmati/` as the
run's artifact.
