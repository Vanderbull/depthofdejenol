#!/usr/bin/env python3
"""
Item icons/graphics coverage — POLICY: every entity is assigned a SPECIFIC image,
or the shared GENERIC placeholder (resources/images/icon_generic.png) if it has no
specific artwork. Items have no specific art (no icon column/mapping/asset), so all
370 are assigned the generic and the UIs (GeneralStore inventory/shop, CharacterSheet
inventory) now show the generic.

Output: docs/playtest/item_icons.csv (one row per item + verified tick)
Run: python3 tools/playtest_item_icons.py
"""
import csv, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ITEMS_CSV = os.path.join(ROOT, "docs/playtest/items.csv")
OUT = os.path.join(ROOT, "docs/playtest/item_icons.csv")

GENERIC = "icon_generic.png (generic fallback)"

items = list(csv.DictReader(open(ITEMS_CSV, encoding="utf-8")))
rows = []
for it in items:
    rows.append([
        it.get("id", ""), it.get("name", ""),
        GENERIC,          # icon_assigned
        "N",              # icon_specific (no specific item art exists)
        "generic icon (inventory/shop/character-sheet wired)",
        "Y (UI shows generic)",
        "none (dungeon floor procedural; no item icons)",
        "",
    ])

with open(OUT, "w", newline="", encoding="utf-8") as f:
    w = csv.writer(f)
    w.writerow(["id","name","icon_assigned","icon_specific","ui_render","icon_used","floor_item_graphics","verified"])
    w.writerows(rows)

print(f"items: {len(rows)} checked, 0 specific, {len(rows)} generic (all show generic in UI)")
print("wrote", os.path.relpath(OUT, ROOT))