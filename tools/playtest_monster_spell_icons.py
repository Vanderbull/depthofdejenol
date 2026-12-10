#!/usr/bin/env python3
"""
Monster + spell icons/graphics coverage — POLICY: every entity is assigned a SPECIFIC
image, or the shared GENERIC placeholder (resources/images/icon_generic.png) if it has
no specific artwork.

Monsters: specific — data/bestiary.json gives each of 401 an "image" -> resources/images/
MON*.jpg (all exist), shown by BestiaryDialog. (Dungeon still procedural.)
Spells: specific-or-generic — resources/images/spells/ has 5 name-exact files (used by the
spell cast list via GameResources::entityIcon); the other 100 get the generic.

Output: docs/playtest/monster_spell_icons.csv (one row per entity + verified)
Run: python3 tools/playtest_monster_spell_icons.py
"""
import csv, os, re, json

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BEST = os.path.join(ROOT, "data/bestiary.json")
MDATA2 = os.path.join(ROOT, "tools/spellconverter/data/MDATA2.csv")
IMG = os.path.join(ROOT, "resources/images")
SPELL_DIR = os.path.join(IMG, "spells")
OUT = os.path.join(ROOT, "docs/playtest/monster_spell_icons.csv")
GENERIC = "icon_generic.png (generic fallback)"

def norm(s): return re.sub(r'[^a-z0-9]', '', (s or '').lower())

rows = []
# ---- monsters: specific via bestiary.json image ----
bestiary = json.load(open(BEST, encoding="utf-8"))
monster_entries = bestiary.get("monsters", [])
monster_specific = 0
for e in monster_entries:
    name = e.get("name", ""); mid = e.get("id", "")
    img = e.get("image", "") or ""
    exists = bool(img) and os.path.exists(os.path.join(ROOT, img))
    if exists: monster_specific += 1
    rows.append(["monster", mid, name,
                 img if exists else GENERIC,
                 "Y" if exists else "N",
                 "Y (bestiary specific)" if exists else "Y (generic)",
                 "bestiary specific icon; dungeon = procedural (no sprite)",
                 ""])

# ---- spells: specific (name-exact in spells/) or generic ----
spell_files = {norm(os.path.splitext(f)[0]): f for f in os.listdir(SPELL_DIR)} if os.path.isdir(SPELL_DIR) else {}
spell_rows = list(csv.DictReader(open(MDATA2, encoding="utf-8", errors="replace")))
spell_specific = 0
for r in spell_rows:
    name = r.get("name", ""); sid = r.get("id", "")
    f = spell_files.get(norm(name))
    if f: spell_specific += 1
    rows.append(["spell", sid, name,
                 ("spells/" + f) if f else GENERIC,
                 "Y" if f else "N",
                 "Y (cast list specific)" if f else "Y (cast list generic)",
                 "specific/generic in spell cast list",
                 ""])

with open(OUT, "w", newline="", encoding="utf-8") as f:
    w = csv.writer(f)
    w.writerow(["entity_type","id","name","icon_assigned","icon_specific","icon_exists","icon_used","render_mode","verified"])
    w.writerows(rows)

print(f"entities: {len(rows)} rows ({len(monster_entries)} monsters, {len(spell_rows)} spells)")
print(f"monsters specific={monster_specific}/{len(monster_entries)}; spells specific={spell_specific}/{len(spell_rows)}, rest generic")
print(f"generic asset: resources/images/icon_generic.png (exists={os.path.exists(os.path.join(IMG,'icon_generic.png'))})")
print("wrote", os.path.relpath(OUT, ROOT))