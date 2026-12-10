#!/usr/bin/env python3
"""Regression guard (7.0a): the pinned content target must hold.

Asserts the data tables meet the content target pinned in FINISHED_GAME_PLAN.md
§5 (and ROADMAP_v7.0.0.md §7.0a): 401 monsters, 370 items, 49 spells, 20 level
thresholds, and every 3-level monster depth band populated. Exit 1 if any target
is missed (content dropped below the pinned floor).
"""
import json
import csv
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# Pinned content target (FINISHED_GAME_PLAN.md §5).
TARGET_MONSTERS = 401
TARGET_ITEMS = 370
TARGET_SPELLS = 49
TARGET_LEVELS = 20
# Minimum monsters per 3-level depth band (bands: 1-3, 4-6, 7-9, 10-12, 13-15, 16+).
# Bands 1-5 are the bulk of the dungeon; band 6 (16+) is the sparse endgame band.
MIN_PER_BAND = 20
MIN_PER_BAND_TOP = 5


def _monster_rows():
    # Runtime table is MDATA5.csv (gameStateManager::loadMonsterData); the curated
    # bestiary.json is built from it and used by EncounterBuilder/VictoryReward.
    p = ROOT / "tools/monsterconverter/data/MDATA5.csv"
    if p.exists():
        with p.open(newline="") as f:
            return list(csv.DictReader(f))
    return []


def _band(level_found):
    if level_found <= 3:
        return 1
    if level_found <= 6:
        return 2
    if level_found <= 9:
        return 3
    if level_found <= 12:
        return 4
    if level_found <= 15:
        return 5
    return 6


def main() -> int:
    failures = []

    # Monsters
    rows = _monster_rows()
    if len(rows) < TARGET_MONSTERS:
        failures.append(f"monsters: {len(rows)} < target {TARGET_MONSTERS}")
    bands = {b: 0 for b in range(1, 7)}
    for r in rows:
        try:
            lf = int(r.get("levelFound", 1))
        except ValueError:
            lf = 1
        bands[_band(lf)] += 1
    for b, n in bands.items():
        floor = MIN_PER_BAND_TOP if b == 6 else MIN_PER_BAND
        if n < floor:
            failures.append(f"monster depth band {b}: {n} < minimum {floor}")

    # Items
    p = ROOT / "tools/itemconverter/data/MDATA3.csv"
    n_items = 0
    if p.exists():
        with p.open(newline="") as f:
            n_items = sum(1 for _ in csv.DictReader(f))
    if n_items < TARGET_ITEMS:
        failures.append(f"items: {n_items} < target {TARGET_ITEMS}")

    # Spells (sum across schools)
    p = ROOT / "data/spells.json"
    n_spells = 0
    if p.exists():
        doc = json.loads(p.read_text())
        n_spells = sum(len(v) for v in doc.get("spells", {}).values())
    if n_spells < TARGET_SPELLS:
        failures.append(f"spells: {n_spells} < target {TARGET_SPELLS}")

    # Level thresholds
    p = ROOT / "data/levels.json"
    n_levels = 0
    if p.exists():
        n_levels = len(json.loads(p.read_text()).get("levels", []))
    if n_levels < TARGET_LEVELS:
        failures.append(f"levels: {n_levels} < target {TARGET_LEVELS}")

    if failures:
        print("CONTENT COVERAGE FAIL:")
        for f in failures:
            print(f"  - {f}")
        return 1

    print(f"CONTENT COVERAGE PASS: monsters={len(rows)} (bands {list(bands.values())}), "
          f"items={n_items}, spells={n_spells}, levels={n_levels}")
    return 0


if __name__ == "__main__":
    sys.exit(main())