#!/usr/bin/env python3
"""The drawn page's words (src/parts/lang_words.ipp) against what the page asks for: every tr("...")
and trf("...") of src/parts, the choice names it title-cases (menu_names), the actions' names
(src/controls.hpp, kActions) and the names it draws by themselves (marks, chips, tabs, presets).
Lists each English text without a line, and each line missing a language, and exits 1 on any.

    python3 tools/check_words.py [--list]   (--list: every English text the page asks for)
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PARTS = ROOT / "src/parts"
# A string as written in C++: its literals and the OPENRAC_UI_ macros between them, as one text.
LIT = r'"(?:[^"\\]|\\.)*"'
PIECES = rf'(?:{LIT}|OPENRAC_UI_[A-Z0-9_]+)(?:\s*(?:{LIT}|OPENRAC_UI_[A-Z0-9_]+))*'


def text_of(pieces):
    out = []
    for m in re.finditer(rf'{LIT}|OPENRAC_UI_[A-Z0-9_]+', pieces):
        t = m.group(0)
        out.append(bytes(t[1:-1], "utf-8").decode("unicode_escape").encode("latin-1").decode("utf-8") if t.startswith('"') else "{" + t + "}")
    return "".join(out)


def title_case(t):
    out, start = [], True
    for i, ch in enumerate(t):
        small = i > 0 and t[i:i + 3] == "to "
        out.append(ch.upper() if start and not small else ch)
        start = ch == " "
    return "".join(out)


def asked():
    want = set()
    for p in PARTS.glob("*.ipp"):
        if p.name.startswith("lang"):
            continue
        s = p.read_text()
        for m in re.finditer(rf'\btrf?\(\s*({PIECES})', s):
            want.add(text_of(m.group(1)))
        # the ternaries inside tr( ... ? "a" : "b"): each literal of a tr call's argument
        for m in re.finditer(r'\btr\(([^;]*?)\);', s, re.S):
            for lit in re.finditer(rf'({PIECES})', m.group(1)):
                want.add(text_of(lit.group(1)))
    settings = (PARTS / "settings.ipp").read_text()
    for arr in ("kLockNames", "kStyleNames", "kDistanceNames", "kAimNames", "kInvertNames", "kCrouchNames",
                "kAutoNames", "kGameSpeedNames", "kVerticalNames"):
        m = re.search(rf'{arr}\[\] = \{{([^}}]*)\}}', settings)
        for lit in re.findall(LIT, m.group(1)):
            want.add(title_case(text_of(lit)))
    for m in re.finditer(rf'\{{"\w+", [\d.]+f, ({LIT})\}}', settings):  # the turn speeds' presets
        want.add(text_of(m.group(1)))
    controls = (ROOT / "src/controls.hpp").read_text()
    m = re.search(r"kActions\{\{(.*?)\}\};", controls, re.S)
    for name in re.findall(rf'\{{"\w+", ({LIT})\}}', m.group(1)):
        want.add(title_case(text_of(name)))
    # Drawn by name: the tabs, the marks under the sliders, the controller's chips, other mods.
    want |= {"Buttons", "Camera", "UYA", "Deadlocked", "Off", "Quick Select", "Fire", "Jump", "Wrench",
             "Walk, Run", "Look Around", "Contextual Wrench mod", "Auto Gadgets mod"}
    want.discard("")
    return {w for w in want if re.search(r"[A-Za-z]", w) and w not in ("L1", "L2", "R1", "R2", "L3", "Dead Aim")}


def table():
    s = (PARTS / "lang_words.ipp").read_text()
    rows = {}
    for m in re.finditer(rf'\{{\s*({PIECES})\s*,\s*({PIECES})\s*,\s*({PIECES})\s*,\s*({PIECES})\s*,\s*({PIECES})\s*\}}', s):
        rows[text_of(m.group(1))] = [text_of(m.group(i)) for i in range(2, 6)]
    return rows


def main():
    want, have = asked(), table()
    if "--list" in sys.argv:
        for w in sorted(want):
            print(w)
        return 0
    problems = 0
    for w in sorted(want):
        if w not in have:
            print("no line:", w)
            problems += 1
        elif any(not t for t in have[w]):
            print("missing a language:", w)
            problems += 1
        else:
            tokens = set(re.findall(r"\{[A-Z0-9_]+\}|\{\d\}", w))
            for lang, t in zip(("fr", "de", "es", "it"), have[w]):
                if set(re.findall(r"\{[A-Z0-9_]+\}|\{\d\}", t)) != tokens:
                    print(f"{lang} lacks a button or a {{n}} of:", w)
                    problems += 1
    # The game's font draws these as its icons or blanks (& Cross, # Square, @ Circle, ^ Triangle, $ TM).
    icons = set("#$%&=@[\\]^_{|}~")
    for w in sorted(want):
        for lang, t in zip(("en", "fr", "de", "es", "it"), [w] + have.get(w, [])):
            t = re.sub(r"\{[A-Z0-9_]+\}|\{\d\}", "", t)  # (a button's or a number's place)
            if icons & set(t):
                print(f"{lang} has a character the font draws as an icon ({''.join(sorted(icons & set(t)))}):", w)
                problems += 1
    for w in sorted(set(have) - want):
        print("unused line:", w)
    print(f"{len(want)} texts, {len(have)} lines, {problems} problem(s)")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
