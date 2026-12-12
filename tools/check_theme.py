#!/usr/bin/env python3
"""Guard: theme invariants for the depthofdejenol Qt6 app.

Fails if any of these regress:
  1. a known light/low-contrast hex remnant reappears in src/ (qss/inline/h)
  2. the dark palette is not wired in main.cpp (Theme::applyDarkPalette +
     BlackLandsStyle)
  3. a qss is loaded from the filesystem (__FILE__) instead of the embedded
     :/src/qss/... resource

Read-only. Exit 0 on pass, 1 on fail.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"

# Hexes that were light/low-contrast remnants in the dark theme.
LIGHT_REMNANTS = ("#e5e5e5", "#c0c0c0", "#2c3e50", "#c00000", "#f0f0f0")
EXTS = ("*.cpp", "*.qss", "*.h", "*.html")


def check_light_remnants():
    errs = []
    for ext in EXTS:
        for f in SRC.rglob(ext):
            try:
                text = f.read_text(errors="ignore")
            except OSError:
                continue
            low = text.lower()
            for c in LIGHT_REMNANTS:
                if c.lower() in low:
                    errs.append(f"{f.relative_to(ROOT)}: light remnant {c}")
    return errs


def check_theme_wired():
    errs = []
    main = (SRC / "main.cpp").read_text(errors="ignore")
    if "Theme::applyDarkPalette" not in main:
        errs.append("src/main.cpp: Theme::applyDarkPalette not wired")
    if "BlackLandsStyle" not in main:
        errs.append("src/main.cpp: BlackLandsStyle not wired")
    return errs


def check_qss_embedded():
    """qss must load from :/src/qss/... not the filesystem (__FILE__)."""
    errs = []
    for f in SRC.rglob("*.cpp"):
        text = f.read_text(errors="ignore")
        if "__FILE__" in text and re.search(r'qss', text, re.IGNORECASE):
            errs.append(f"{f.relative_to(ROOT)}: qss loaded via __FILE__ filesystem path")
    return errs


def main():
    errs = check_light_remnants() + check_theme_wired() + check_qss_embedded()
    if errs:
        print("THEME CHECK: FAIL")
        for e in errs:
            print(f"  - {e}")
        return 1
    print("THEME CHECK PASS: no light remnants; Theme wired; qss embedded")
    return 0


if __name__ == "__main__":
    sys.exit(main())