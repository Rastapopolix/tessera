#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The web pages' ink picker: MENU > COLOR's nine inks and four colour sets (MOSAIC, SUNSET, OCEAN, NEON) for the
project page, the installer, the editor and the manual, from the firmware's own colours (tools/gen_ui_palettes.py:
the dark inks, and GROUND LIGHT's for the LIGHT page).

Each page gets the same snippet between <!--INKS-BEGIN--> and <!--INKS-END--> (in web/make_manual.py's template, with
its braces doubled). It reads tessera-ink (stored as tessera-theme and tessera-lang are, so every page shares it) and
sets the --i-* properties the page's colours fall back from: --i-ink (the ink: the colour set's track 1), --i-c1 ..
--i-c4 (a colour set's four track colours, for the four patterns), and on the dark page --i-line, --i-surf, --i-raise
(mixed from the ink as the yellow ones were). YELLOW sets none: the page as it always was. It puts a swatch beside the
LIGHT / DARK button (#theme), a menu of the thirteen over it.

  python3 tools/gen_web_inks.py           write the snippet into the pages
  python3 tools/gen_web_inks.py --check   fail when a page's snippet is not this one (tests/run_tests.sh runs it)"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import gen_ui_palettes as P                              # noqa: E402

PAGES = ("web/home/index.html", "web/index_pkg.html", "web/editor.html", "web/make_manual.py")
BEGIN, END = "<!--INKS-BEGIN-->", "<!--INKS-END-->"


def hexc(c):
    return "#%02x%02x%02x" % tuple(c)


def inks():
    """name -> [[the dark page's four], [the light page's four]] (one ink: four the same)"""
    light = dict(P.LIGHT_INKS)
    out = {}
    for p in P.MONO_PALETTES:
        name, dark = p[0], [hexc(c) for c in p[5]]
        ln = P.LIGHT_MOSAIC.get(name) or (P.LIGHT_ONE[name],) * 4
        out[name] = [dark, [hexc(light[n]) for n in ln]]
    return out


def snippet():
    data = json.dumps(inks(), separators=(",", ":"))
    names = json.dumps([p[0] for p in P.MONO_PALETTES])
    return BEGIN + """
<style>/* the ink picker (tools/gen_web_inks.py) */
.inkpick { position: relative; display: inline-grid; place-items: center; width: 26px; height: 26px; flex: none; vertical-align: middle; }
.inkpick i { display: block; width: 14px; height: 14px; border: 1px solid currentColor; }
.inkpick select { position: absolute; inset: 0; width: 100%; height: 100%; opacity: 0; cursor: pointer; font-size: 16px; }
.inkpick:hover i, .inkpick:focus-within i { outline: 2px solid currentColor; outline-offset: 2px; }
</style>
<script id="tessera-inks">/* the page's ink: MENU > COLOR's (tools/gen_web_inks.py, from the firmware's colours), stored as tessera-ink and
   shared by every page; YELLOW (the default) sets nothing. The page's colours fall back from --i-ink, --i-c1 ..
   --i-c4 (a colour set's four), --i-line, --i-surf and --i-raise (the dark page's, mixed from the ink) */
(function () {
  var INKS = """ + data + """, NAMES = """ + names + """, KEY = "tessera-ink", r = document.documentElement;
  var VARS = ["--i-ink", "--i-c1", "--i-c2", "--i-c3", "--i-c4", "--i-line", "--i-surf", "--i-raise"];
  function get() { try { var n = localStorage.getItem(KEY); return INKS[n] ? n : "YELLOW"; } catch (e) { return "YELLOW"; } }
  function mix(c, pc) { return "color-mix(in srgb, " + c + " " + pc + "%, var(--bg))"; }
  function cols(n) { return INKS[n][r.dataset.theme === "light" ? 1 : 0]; }
  function apply() {
    var n = get(), s = r.style, c = cols(n), set = c[1] !== c[0];
    VARS.forEach(function (k) { s.removeProperty(k); });
    if (n !== "YELLOW") {
      s.setProperty("--i-ink", c[0]);
      if (set) for (var j = 0; j < 4; j++) s.setProperty("--i-c" + (j + 1), c[j]);
      if (r.dataset.theme !== "light") {
        s.setProperty("--i-line", mix(c[0], 18)); s.setProperty("--i-surf", mix(c[0], 4)); s.setProperty("--i-raise", mix(c[0], 9));
      }
    }
    swatch();
  }
  function swatch() {
    var i = document.querySelector(".inkpick i"), n = get(), c = cols(n);
    if (!i) return;
    i.style.background = c[1] !== c[0] ? "linear-gradient(90deg," + c[0] + " 0 25%," + c[1] + " 0 50%," + c[2] + " 0 75%," + c[3] + " 0)"
      : n === "YELLOW" ? "var(--ink, var(--fg))" : c[0];
    i.parentNode.querySelector("select").value = n;
  }
  function picker() {
    var t = document.getElementById("theme");
    if (!t || document.querySelector(".inkpick")) return;
    var l = document.createElement("label"), sel = document.createElement("select");
    l.className = "inkpick"; l.title = "COLOR"; sel.setAttribute("aria-label", "COLOR");
    NAMES.forEach(function (n, k) {
      if (k && INKS[n][0][1] !== INKS[n][0][0] && INKS[NAMES[k - 1]][0][1] === INKS[NAMES[k - 1]][0][0]) {
        var o = document.createElement("option"); o.disabled = true; o.textContent = "\\u2500\\u2500\\u2500\\u2500"; sel.appendChild(o);
      }
      var p = document.createElement("option"); p.value = n; p.textContent = n; sel.appendChild(p);
    });
    sel.addEventListener("change", function () { try { localStorage.setItem(KEY, sel.value); } catch (e) { /* no storage */ } apply(); });
    l.appendChild(document.createElement("i")); l.appendChild(sel);
    if (getComputedStyle(t).float === "right") {        /* (a floated row, as the editor's: beside it, floated too) */
      l.style.float = "right"; l.style.marginLeft = "6px"; t.parentNode.insertBefore(l, t.nextSibling);
    } else t.parentNode.insertBefore(l, t);
    swatch();
  }
  apply();
  new MutationObserver(apply).observe(r, { attributes: true, attributeFilter: ["data-theme"] });
  addEventListener("storage", function (e) { if (e.key === KEY) apply(); });
  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", picker); else picker();
})();
</script>
""" + END


def page_text(path, snip):
    return snip.replace("{", "{{").replace("}", "}}") if path.endswith(".py") else snip


def main():
    check = "--check" in sys.argv
    bad = []
    for rel in PAGES:
        f = ROOT / rel
        src = f.read_text(encoding="utf-8")
        want = page_text(rel, snippet())
        m = re.search(re.escape(BEGIN) + ".*?" + re.escape(END), src, re.S)
        if not m:
            if check:
                bad.append(rel + " (no snippet)")
                continue
            i = src.index("</head>")                    # (first time: just before </head>)
            new = src[:i] + want + "\n" + src[i:]
        else:
            new = src[:m.start()] + want + src[m.end():]
        if new != src:
            if check:
                bad.append(rel)
            else:
                f.write_text(new, encoding="utf-8")
    if bad:
        raise SystemExit("ink picker out of date in " + ", ".join(bad) + ": run python3 tools/gen_web_inks.py")
    if check:
        print("ink picker: %d pages, %d inks" % (len(PAGES), len(P.MONO_PALETTES)))


if __name__ == "__main__":
    main()
