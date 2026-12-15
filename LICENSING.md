# Melodee licensing

Melodee is a modified version of Felucca by Leo Kuroshita (@kurogedelic), Hügelton Instruments
(<https://github.com/hugelton/Felucca>), and keeps Felucca's licensing.

Melodee is free software, licensed under the GNU General Public License, version 3 only
(`GPL-3.0-only`, full text in `LICENSE`). That covers the code and its own assets. A few
bundled or ported parts keep their own licences; they are listed below, and their licence
texts are in `LICENSES/`.

Melodee code and modifications: Copyright (C) 2026 Kerem Kilic (Ellic Studio)\
Retained Felucca portions: Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments\
Tessera code and modifications (melodee-tess): Copyright (C) 2026 Theo Dainis

Copyright notices follow the code's actual origin. Independently written Melodee files
credit Kerem Kilic; mixed files also identify the retained Felucca portions. Unchanged
upstream files and third-party ports retain their original notices. Sharing Felucca's
GPL licence does not make new Melodee code Hügelton Instruments' work.

## What is GPL-3.0-only

Every file in this tree that carries an `SPDX-License-Identifier: GPL-3.0-only` header:

- the firmware: `firmware/` (app, HAL, update loader)
- the build script and tools: `build.sh`, `tools/`
- the web pages (installer, editor) and their tests: `web/` (not the Fukiai font, below)
- the host tests: `tests/`
- the Daisy Seed build for Andamento: `platform/daisy/` (not its linker script, below), and Andamento's screen:
  `platform/andamento/`
- the plugin build: `platform/plugin/` (the CLAP SDK, clap-wrapper and the VST3 SDK it downloads to build are MIT
  and not part of this tree)

Two source files are ports and keep the licence of their originals: `firmware/src/phys_dsp.c`
(DaisySP, MIT) and `firmware/src/phys_symp.c` (Rings, MIT). `firmware/src/fm6_core.c` and
`firmware/src/eng_fm6.c` restate MSFA (Apache-2.0) and Dexed (GPL-3.0-or-later) in C with native fp32 signal arithmetic (below).
The firmware built with them is GPL-3.0-only as a whole.

You may use, study, change and share Melodee under the GPL. If you distribute Melodee, or
firmware derived from it, you must also give your recipients its complete corresponding
source under the same licence. That includes devices that ship with modified Melodee inside.

## Retained Hügelton Instruments material

The following original material is by Hügelton Instruments (Leo Kuroshita).
Melodee's additions and modifications are credited separately in the source files:

| What | Licence | Where |
| --- | --- | --- |
| Original Felucca portions retained in the firmware, tools, web pages and tests | GPL-3.0-only | Source notices; `LICENSE` |
| Felucca 1.6's fix for its issue #236 (rows dark while a storage erase stops the LED scan), ported by hand | GPL-3.0-only | `firmware/src/storage_hw.c` |
| Felucca 1.6.1's safe CPU1 hold (`fm1_cpu1_halt`, release commit a53ecf4), as adapted in Melodee 1.4.3 (keremimo/melodee 6e6a580) | GPL-3.0-only | `firmware/hal/fm1_core1_stop.h` |
| The PHASE engine's waveforms: a C port of the oscillator of CrispyZebra (<https://github.com/hugelton/CrispyZebra>) | GPL-3.0 | `firmware/src/eng_phase.c` |
| LEMONADE SANDWICH's rolls by Thomas Bradley (<https://github.com/TheGrizard/LemonadeSandwich>, `firmware/src/rnd.c` at commit `2098bf4`): GENERATE's fifteen styles, their roles, sounds, keys, registers, generator recipes, cords and levels, ported with the changes listed at the top of the file (repeatable from a seed, VARIATION, before / after as a project record, the long-form layers in place of DRIFT; FALL, TIDE and PHASE named AUTUMN, SHORE and INTERLOCK) | GPL-3.0-only | `firmware/src/generate.c`, `tests/generate_test.c` |
| The panel picture | GPL-3.0-only | `docs/panel.jpg` |
| The web editor's device library for Tessera MIDI's device templates: the names and MIDI numbers of midi.guide's device controls and drum sounds (<https://midi.guide>, <https://github.com/pencilresearch/midi>, by Pencil Research and contributors), converted to JSON by `tools/gen_midi_guide.py` (its commit in the file) | CC BY-SA 4.0 (<https://creativecommons.org/licenses/by-sa/4.0/>): the derived file stays CC BY-SA 4.0 | `web/midi_guide.json` (the tool: GPL-3.0-only) |
| Felucca 1.6.1's update package check (the update entry takes only a package whose flash.bin is an FM-1's size; another board's is refused before anything is erased), ported by hand | GPL-3.0-only | `firmware/src/ota.c`, `tests/ota_test.c`, `tests/ldr_test.c` |
| Anemoia's TREE by HijolGit (<https://github.com/HijolGit/Anemoia>, `firmware/src/anm_core.h` and `firmware/src/dinghy.c` at commit `a2eb70b`): Tessera MIDI's CELLS generator, a row of cells living by one of nine elementary automata, a generation each time round, sown anew when it dies or sticks, the pitch from a cell's crowd, and its picture, the generations as a growing tree; ported to Tessera's generator interface (16 cells, the track's stream, RULE DENS SPAN) | GPL-3.0-only | `firmware/src/gen.c`, `firmware/src/gen.h`, `firmware/src/ui_mono.c` |
| The Fukiai icon font (<https://github.com/hugelton/Fukiai>): the web editor's icons (the firmware draws its own: `tools/gen_icons.py`, GPL-3.0-only; `tools/gen_aa_icons.py` still rasterises Fukiai for comparison) | MIT | `web/fukiai.ttf`, `LICENSES/MIT-Fukiai.txt`, `web/FUKIAI-LICENSE.txt` |

## Third-party material

| What | Licence | Where |
| --- | --- | --- |
| fm1-reader's screen reader protocol, `announce.c` by Charles Vestal (<https://github.com/charlesvestal/fm1-base>, `device/announce.c` at commit `317cb86`, unchanged): the HELLO / WHERE / SAY SysEx the reader on the computer speaks | MPL-2.0 (`LICENSES/MPL-2.0.txt`); not marked Incompatible With Secondary Licenses, so the firmware built with it stays GPL-3.0-only | `firmware/src/announce.c` |
| fm1-reader's words file maker, `gen_words.py` by Charles Vestal (<https://github.com/charlesvestal/fm1-base>, `tools/gen_words.py` at commit `317cb86`, unchanged): `firmware/words.tsv` into the words file the reader fetches (`web/words/`) and the link the device sends | MPL-2.0 (`LICENSES/MPL-2.0.txt`) | `tools/gen_words.py` |
| FM-1 Big Screen's firmware part by Patrick F. Kellogg (pfkellogg, <https://github.com/pfkellogg/fm1-big-screen-builds> `fw/melodee-1.6.1-bigscreen-squeezed.patch` at commit `85b52db`: `screen_mirror.c` and `fm1bs_mirror.c`, the protocol in <https://github.com/pfkellogg/fm1-mirror>): BIG SCREEN, Tessera MIDI's screen and project name over USB SysEx to his FM-1 Big Screen app, folded into one file (the rows wait for the notes, dropped rows drawn again; Big Knobs, Key Lights and the remote presses left out) | MIT (`LICENSES/MIT-fm1-big-screen.txt`) | `firmware/src/screen_mirror.c` |
| fm1-reader's way of saying the screen's text, `spoken()` from `web/words.js` by Charles Vestal (<https://github.com/charlesvestal/fm1-reader>, ported to the page's script unchanged but for quotes): the words file and the common way to say numbers and signs, for the simulator's screen reader | MIT (`LICENSES/MIT-fm1-reader.txt`) | `web/sim/index.html` (the screen reader section) |
| ChoralRoot FM-1 contributors (<https://github.com/Quixotic7/ChoralRootFM1>, v0.16, commit `9c7445cdd7b767c779741d28654fb59cca3acd97`): boot stub, interrupted-update write ordering, commit-marker/CRC compensation, and recovery tests, adapted for Melodee. The shared `CRSTUB` / `CRBM` format is retained. | GPL-3.0-only | `firmware/stub/`, `firmware/loader/ldr_core.c`, `tools/build.py`, `tools/fm1pkg_make.py`, `tests/boot_stub*`, `tests/loader_powercut_test.c` |
| Chakra Petch font by The Chakra Petch Project Authors (<https://github.com/m4rc1e/Chakra-Petch>): the UI text and the keycap labels, rasterised into the firmware at build time (`tools/gen_aa_font.py`, `tools/gen_aa_keycaps.py`; the generated tables are not offered as a font, and the font declares no Reserved Font Name) | SIL OFL 1.1 | `assets/fonts/ChakraPetch-*.ttf`, `LICENSES/OFL-ChakraPetch.txt` |
| Rubik font by The Rubik Project Authors (<https://github.com/googlefonts/rubik>): Melodee's UI face, kept for the `rubik` preset of `tools/gen_aa_font.py` (not in the firmware since Tessera's look) (`tools/gen_aa_font.py`, `tools/gen_aa_keycaps.py`; the generated tables are not offered as a font, and the font declares no Reserved Font Name) | SIL OFL 1.1 | `assets/fonts/Rubik[wght].ttf`, `LICENSES/OFL-Rubik.txt` |
| Inter Tight font by The Inter Project Authors: the panel diagram (`tools/gen_panel_diagram.py`, `docs/panel.jpg`) and the `inter-tight` preset of `tools/gen_aa_font.py` (the firmware's text was Inter Tight up to Melodee 0.13) | SIL OFL 1.1 | `assets/fonts/InterTight[wght].ttf`, `LICENSES/OFL-InterTight.txt` (also `assets/fonts/OFL.txt`) |
| DaisySP by Electrosmith, Corp and Emilie Gillet (<https://github.com/electro-smith/DaisySP>): the PHYS engine's modal and string models and the resonator, ported to fixed point | MIT | `firmware/src/phys_dsp.c`, `LICENSES/MIT-DaisySP.txt` |
| Rings by Emilie Gillet (<https://github.com/pichenettes/eurorack>): the PHYS engine's sympathetic strings, ported to fixed point | MIT | `firmware/src/phys_symp.c`, `LICENSES/MIT-Rings.txt` |
| Plaits and stmlib by Emilie Gillet (<https://github.com/pichenettes/eurorack> `f4cfa76`, <https://github.com/pichenettes/stmlib> `d18def8`): the MACRO engine's synthesis, compiled as C++ with the few changes marked `melodee-tess` (see its README); back from Tessera's history (removed in 4479914), built for the plugin and the Daisy only (`MELODEE_PLAITS`), not the FM-1 | MIT | `firmware/third_party/mi/` (its `LICENSE`, `README.md`), `firmware/src/eng_macro.c`, `firmware/src/macro_glue.cc` |
| reSID by Dag Lem (<https://github.com/libsidplayfp/resid>): the SID engine's and DRUM's SID KIT's model of the MOS 6581 / 8580 (its measured combined waveforms unchanged, its curves restated in C); built for the plugin and the Daisy only (`MELODEE_SID`, `MELODEE_SID_KIT`), not the FM-1 | GPL-2.0-or-later, used under GPL-3.0 | `assets/resid/` (its `README.md`), `firmware/src/eng_sid.c`, `firmware/src/drum_sid.c`, `tools/gen_tables.py` (`sid_tables`) |
| Grids by Emilie Gillet (<https://github.com/pichenettes/eurorack>): the ATLAS generator's map of 25 drum patterns (`grids/resources.cc` node_0..node_24, unchanged) and its way of reading it (`grids/pattern_generator.cc` ReadDrumMap and EvaluateDrums: the blend, CHAOS, the accent), restated in C | GPL-3.0-or-later | `firmware/src/gen_grids.h`, `firmware/src/gen.c` |
| EuroPi's Polyrhythmic Sequencer (Allen Synthesis EuroPi contrib, <https://github.com/Allen-Synthesis/EuroPi>; after the Moog Subharmonicon's rhythm generators): the POLY generator's idea, four clock dividers advancing a four-step pitch sequence, restated in C (no code copied) | CC0-1.0 | `firmware/src/gen.c` |
| initenere, a norns script (<https://norns.community/>): the QUAD generator's idea, a 4 x 4 note matrix whose rows are voices with their own direction and play probability, and one voice's tick moving another (time routing), restated in C (no code copied) | not applicable (idea only) | `firmware/src/gen.c`, `firmware/src/tessera.c` |
| Fall, a norns script by ambalek (<https://norns.community/>, MIT): the idea of BOUNCE's FALL, leaves falling at speeds of their own and playing where they land, then falling again, restated in C (no code copied) | not applicable (idea only) | `firmware/src/gen.c`, `firmware/src/ui_graph.c` |
| Constellation, a norns script by timothy-taylor (<https://norns.community/>, no licence given): the idea of CONSTELLATION, a sky of stars passing a ship whose crosshair catches them into a loop, restated in C (no code copied) | not applicable (idea only) | `firmware/src/gen.c`, `firmware/src/ui_graph.c` |
| nørgård, a norns script (<https://norns.community/>), and Per Nørgård's infinity series: the idea of SERIES, the series worked out from the bits of the step's number, restated in C (no code copied) | not applicable (idea only) | `firmware/src/gen.c` |
| less concepts, a norns script by dan_derks (<https://norns.community/>): the idea of CELLS, eight cells of an elementary automaton picking the notes, restated in C (no code copied) | not applicable (idea only) | `firmware/src/gen.c`, `firmware/src/ui_graph.c` |
| Dreamsequence, a norns script by dstroud (<https://github.com/dstroud/dreamsequence>): the idea of HARM, a note's place in the scale played as that many notes up the chord playing now, restated in C (no code copied) | not applicable (idea only) | `firmware/src/tessera.c`, `firmware/src/seq.c` |
| FM-1 Studio Tess by Inputsignwave (<https://github.com/jamesusmusic/fm1-studio-tess>, Performance 6, `tess_features.c` `features_duration_*`): the NOTE LENGTH page's held-note timing (FIXED, HIT, keys held at once), restated for melodee-tess's sequencer; its MIDI out and one-pass capture are not taken | GPL-3.0-only | `firmware/src/note_len.c` |
| Triple Sloth by Nonlinear Circuits (Andrew Fitch, <https://www.nonlinearcircuits.com/>), with J. C. Sprott's piecewise-linear jerk system (1997): the SLOTH mod sources' idea, three slow chaotic circuits (TORPOR, APATHY, INERTIA), restated in C (no code copied) | not applicable (idea only) | `firmware/src/organic.c` |
| ochd by Instruō and DivKid (<https://www.instruomodular.com/>): the OCHD mod sources' idea, eight free-running LFOs, each faster than the one before and never in step, restated in C (no code copied) | not applicable (idea only) | `firmware/src/organic.c` |
| MSFA (Music Synthesizer for Android, Copyright 2012 Google Inc.) and Dexed (Copyright 2013-2025 Pascal Gauthier, <https://github.com/asb2m10/dexed>; portamento rates by Jean Pierre Cimalando): the FM6 engine restates their synthesis in C with native fp32 signals and discrete DX7 envelopes/ROMs (MSFA's envelopes, pitch envelope, LFO, operator kernels and Dx7Note, Apache-2.0; Dexed's MARK I and OPL engines and its voice handling, GPL-3.0-or-later); their DX7 measurement tables and the tables Dexed computes at start (sine, 2^x, frequency, log-sine / exponent, OPL ROM, detune, LFO, portamento) are used as data. `tests/dexed_ref.cc` builds Dexed's own sources (from a checkout, not in this tree) to compare against. The FM6 factory patches are Felucca's own (F1..F8) and Melodee's own (F9..F24) | Apache-2.0, GPL-3.0-or-later | `firmware/src/fm6_core.c`, `firmware/src/eng_fm6.c`, `tools/gen_tables.py`, `tests/dexed_ref.cc`, `LICENSES/Apache-2.0-msfa.txt` |
| ZEN-1 by aceyprime (<https://github.com/aceyprime/zen-1> 1.1, `firmware/src/dsp/zen_patches.h`) and FuMi-1 by cartesive (<https://github.com/cartesive/fumi-1>, via ZEN-1's `fumi_patches.h`): their own FM6 patches, written as operator settings, as the FM6 presets after INIT VOICE (SOFT PAD .. FURIN from ZEN-1; HYOSHIGI, MOKUGYO, KOTO PLUCK, KOTO RING, KOTO WARM, KUGO HARP from FuMi-1), packed bytes unchanged but for the names; FuMi's patches taken from community banks are not included | GPL-3.0-only | `firmware/src/eng_fm6_zen.h` |
| klattsch by Tony Gies (<https://github.com/tgies/klattsch>): design reference for the VOICE engine; no code copied. Formant data from Klatt (1980) / Hillenbrand et al. (1995) | MIT (klattsch) | credit only |
| libDaisy by Electrosmith (<https://github.com/electro-smith/libDaisy>): the Daisy Seed's hardware library (board, codec, audio, LED), which `platform/daisy/` builds against for Andamento; fetched at build time, not in this tree, and not in the FM-1 firmware. `platform/daisy/tessera_daisy.lds` is its `core/STM32H750IB_qspi.lds` with Tessera's placements added, and keeps its licence | MIT | `platform/daisy/`, `platform/daisy/tessera_daisy.lds`, `LICENSES/MIT-libDaisy.txt` |
| u8g2 by olikraus (<https://github.com/olikraus/u8g2>, `csrc/u8x8_d_ssd1322.c`, `u8x8_d_ssd1322_nhd_128x64`): the SSD1322 register values for Newhaven's 128 x 64 module (its init sequence, column offset and remap), used as data in Andamento's screen driver; no code copied | BSD-2-Clause (u8g2) | `platform/andamento/ssd1322.c` |
| JieLi AC79 SDK by JieLi Technology: three external files go into every `.fwsc` package; the optional RAM recovery helper is in `assets/recovery/` | Apache-2.0 | `LICENSES/Apache-2.0.txt` |

On the device, HOME held > ABOUT opens the information screen; turning PRESETS scrolls on into
CREDITS, a short list of these authors, licences and source URLs.

## JieLi SDK files in the packages (Apache-2.0)

A `.fwsc` package made by `tools/build.py` (with `tools/fm1pkg_make.py`; this is the package the
web installer installs) holds three unmodified files from the JieLi AC79 SDK
(<https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK>, `cpu/wl82/tools/`). They are read from your SDK
checkout at build time (see BUILDING.md); those three SDK files are not in this tree.

| File in the package | What it is |
| --- | --- |
| `uboot.boot` | the first-stage boot loader (SPL) |
| `cfg_tool.bin` | the chip configuration block |
| `eq_cfg_hw.bin` | the default hardware EQ table |

They are licensed under the Apache License, Version 2.0 (`LICENSES/Apache-2.0.txt`), not under
the GPL, and their copyright stays with JieLi Technology. The SDK has no NOTICE file. Apache-2.0
files may be distributed together with GPL-3.0 code; Melodee itself stays GPL-3.0-only.

Every distribution of a package carries the licence texts with it: the release folder
(`tools/build.py --release`) and the site (`web/make_site.py`, next to the package in
`firmware/` and linked from the installer page).

## Standalone ROM recovery tool

The optional `fm1-recover` executables include `assets/recovery/wl82loader.bin`,
an unmodified RAM recovery helper from JieLi's AC79 SDK under Apache-2.0. Its
source version and checksum are recorded in `assets/recovery/README.md`; it is
loaded into RAM, not installed in flash. Copyright remains with JieLi Technology.
This SDK file is included in the source tree and the recovery distributions;
the three SDK files in firmware packages are still read from an external checkout.

Recovery archives carry Melodee's GPL-3.0-only licence, the SDK's Apache-2.0 licence,
and the bundled Python/PyUSB/PyInstaller/libusb notices. libusb is dynamically
loaded under LGPL-2.1-or-later; its corresponding source archive is included,
and `--libusb PATH` allows using a replacement library. PyInstaller's bootloader
exception permits distributing the generated executable under Melodee's licence.

## No vendor firmware material

No M-VAVE material is part of Melodee. The firmware links no vendor code and contains no vendor
data, and the packages hold only Melodee and the three SDK files above. The installer's
"Return to official V15" holds only the official file's size and SHA-256: you select the
official firmware file you downloaded yourself, and it is checked and installed in your browser,
never uploaded or redistributed.

## Contributions

Contributions are welcome under GPL-3.0-only.

## Trademarks

"Felucca" and "Hügelton Instruments" are names of Hügelton Instruments.

"M-VAVE" and "FM-1" are trademarks of their respective owners. Melodee is independent
firmware that runs on FM-1 hardware. It is not affiliated with, endorsed by or supported
by those owners, nor by Hügelton Instruments.

## Radio

Melodee never enables the Bluetooth / Wi-Fi radio of the hardware.
