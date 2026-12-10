#!/usr/bin/env python3
"""Regression guard (6.2g): the arena was removed; assert no arena symbols remain.

Scans src/, test/ (if present) and blacklands.pro for the arena symbols that
must not exist. Skips build/, .git/, 3rdparty/. Exit 1 if any found.
"""
import sys
from pathlib import Path

SYMBOLS = [
    "ArenaDialog", "Arena::", "ArenaRecords", "ArenaWavesCleared",
    "arenaButton", "on_arenaButton",
]
ROOT = Path(__file__).resolve().parent.parent
SKIP_PREFIXES = ("build/", ".git/", "3rdparty/")


def main() -> int:
    targets = [ROOT / "blacklands.pro"]
    for sub in ("src", "test"):
        d = ROOT / sub
        if d.exists():
            targets.extend(p for p in d.rglob("*") if p.is_file())
    failures = []
    for path in targets:
        try:
            rel = path.relative_to(ROOT).as_posix()
        except ValueError:
            continue
        if rel.startswith(SKIP_PREFIXES):
            continue
        try:
            text = path.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        for sym in SYMBOLS:
            if sym in text:
                failures.append(f"{rel}: contains '{sym}'")
    if failures:
        print("Arena regression check FAIL")
        for f in failures:
            print(f"  {f}")
        return 1
    print("Arena regression check PASS: no arena symbols in src/, test/, blacklands.pro")
    return 0


if __name__ == "__main__":
    sys.exit(main())
