#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Put Tessera MIDI (TESSERA_MIDI_ONLY: 8 tracks, no sound; both cores) on an existing site checkout's installer, a
choice of its own beside the beta, or take it off (--off); the release, the beta and the other channels stay. A
release's (version X.Y[.Z], from release.yml's tessera-midi-X.Y packages) shows as "Tessera MIDI"; a test build's
(X.Y[.Z]-tmN, beta.yml) as a test build, with its notes (docs/BETA_NOTES_MIDI.md) under it. Its editor (this
checkout's web/: device templates, CROW II and the rest the release's editor may lack) goes to webapp/editor-midi/,
linked from its choice. --off ends either. With a release, --pages also makes Tessera MIDI's pages again from this checkout
(the project page, which names the release, its manual with its pictures, and webapp/editor/, the same editor); Tessera
Synth's and Cosmati's manuals and downloads stay as published (they go with their own releases), but for the tabs.

  web/publish_midi.py docs --dual tessera-midi-1.0.fwsc --single tessera-midi-1.0-1core.fwsc --pages \\
      --version 1.0 --commit SHA --built-at 2026-12-16T08:00:00Z --notes docs/RELEASE_MIDI_1.0.md

  web/publish_midi.py docs --dual tessera-3.7.7-tm1.fwsc --single tessera-3.7.7-tm1-1core.fwsc \\
      --version 3.7.7-tm1 --commit SHA --built-at 2026-11-28T08:00:00Z [--notes docs/BETA_NOTES_MIDI.md]
  web/publish_midi.py docs --off"""
import argparse
from pathlib import Path
import shutil
import make_manual
from make_site import HERE, copy_editor, home_page, main, release_packages
from publish_beta import read_notes


def publish(out, dual=None, single=None, version=None, commit=None, built_at=None, off=False, notes=None, pages=False):
    release, packages = release_packages(out)
    midi = False if off else {"pkg": {"dual": dual, "single": single}, "version": version, "commit": commit,
                              "builtAt": built_at}
    if midi and notes and Path(notes).exists():
        midi["notes"] = read_notes(notes)
    main(packages["dual"], packages["single"], release, out, midi=midi, installer_only=True)
    if pages:
        if not midi or "-" in version:
            raise SystemExit("--pages: with a release (--version X.Y[.Z])")
        out = Path(out)
        home_page(out, release)
        make_manual.make(out, only={"midi"})
        for kind, names in (("brand", "midi_*.png"), ("video", "tessera-midi-*")):   # (the .srt is for YouTube)
            for f in (HERE.parent / "assets" / kind).glob(names):
                if f.suffix != ".srt":
                    (out / "media" / kind).mkdir(parents=True, exist_ok=True)
                    shutil.copy(f, out / "media" / kind / f.name)
        copy_editor(out / "webapp" / "editor")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out")
    parser.add_argument("--off", action="store_true", help="take Tessera MIDI's test build off the installer")
    parser.add_argument("--dual")
    parser.add_argument("--single")
    parser.add_argument("--version")
    parser.add_argument("--commit")
    parser.add_argument("--built-at")
    parser.add_argument("--notes", help="what is in the test build (docs/BETA_NOTES_MIDI.md), shown on the installer")
    parser.add_argument("--pages", action="store_true", help="a release: the project page, Tessera MIDI's manual and the editor too")
    args = parser.parse_args()
    if not args.off and not all((args.dual, args.single, args.version, args.commit, args.built_at)):
        parser.error("--dual, --single, --version, --commit and --built-at are needed (or --off)")
    publish(args.out, args.dual, args.single, args.version, args.commit, args.built_at, args.off, args.notes, args.pages)
