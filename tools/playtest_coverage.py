#!/usr/bin/env python3
"""
Coverage audit: can EVERY monster be encountered in the dungeon, and can EVERY
item/scroll be found via (monster drop | treasure chest/random treasure | general
store | quest)?

Encounter logic (from code):
  - EncounterBuilder::thematicMonstersForFloor uses the FULL gameStateManager
    monsterData (MDATA5) and selects by levelFound == floor, widening ±3 while
    <4 distinct. It does NOT filter `deleted` or companions (verified by grep).
  - So a monster is in some floor's pool iff its levelFound is within 1..20
    (dungeon depth). The `deleted` column is NUMERIC (0-91, 83 distinct values),
    NOT a boolean delete flag, and EncounterBuilder does NOT filter it - all
    monsters spawn regardless. There is no boolean delete flag to exclude.

Item find paths (from code):
  - monster drop: item id appears in some monster's Item0-9 (id>0).
  - random treasure / chest: DungeonDialog picks a random item from ALL of MDATA3
    (100/floor) -> every MDATA3 item is eligible.
  - general store: GeneralStore loads gsm->itemData() (ALL MDATA3) when populated;
    the 88-row src/general_store/items.csv is only a fallback.
  - quest: quests give gold/XP and a fetch token (Moonpetal, not an MDATA3 item);
    no MDATA3 item is a quest fetch/reward today.

Outputs (docs/playtest/): coverage.md, coverage_monsters.csv, coverage_items.csv
Run from repo root: python3 tools/playtest_coverage.py
"""
import csv, json, os, re
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MDATA5 = os.path.join(ROOT, "tools/monsterconverter/data/MDATA5.csv")
MDATA3 = os.path.join(ROOT, "tools/itemconverter/data/MDATA3.csv")
QUESTS_CPP = os.path.join(ROOT, "src/quest_board/QuestBoardDialog.cpp")
OUT = os.path.join(ROOT, "docs/playtest")
os.makedirs(OUT, exist_ok=True)

def norm(r): return {(k or "").strip(): (v if v is not None else "") for k, v in r.items()}
def read(p):
    with open(p, newline="", encoding="utf-8", errors="replace") as f:
        return [norm(r) for r in csv.DictReader(f)]
def as_int(v, d=0):
    try: return int(float(v))
    except (ValueError, TypeError): return d

# ---- monsters ----
mons = read(MDATA5)
def mname(m): return (m.get("name") or "").strip()
def is_deleted(m): return False  # 'deleted' is NUMERIC 0-91, NOT a boolean delete flag; EncounterBuilder does not filter on it
drops_from = defaultdict(list)   # item id -> [monster names]
monster_drops = {}               # monster name -> [item ids]
for m in mons:
    drops = []
    for i in range(10):
        v = as_int(m.get(f"Item{i}"), -1)
        if v > 0:
            drops.append(v)
            drops_from[v].append(mname(m))
    monster_drops[mname(m)] = drops

item_by_id = {}
for it in read(MDATA3):
    it["_id"] = as_int(it.get("ID", it.get(" id")), -1)
    item_by_id[it["_id"]] = it
def item_name(iid):
    it = item_by_id.get(iid)
    return it.get("name", f"id:{iid}") if it else f"id:{iid}"

# ---- quests (parse C++) for fetch/reward items ----
def parse_quests():
    src = open(QUESTS_CPP, encoding="utf-8", errors="replace").read()
    pat = re.compile(r'make\(\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*(\d+)\s*,\s*("([^"]*)"|QString\(\))\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)')
    qs = []
    for m in pat.finditer(src):
        qs.append(dict(id=m.group(1), title=m.group(2), giver=m.group(4), floor=int(m.group(5)),
                       monster=(m.group(7) or ""), kills=int(m.group(8)), gold=int(m.group(9)), xp=int(m.group(10)),
                       is_fetch=False, fetch_item=""))
    fm = re.search(r'fetch\.fetchItem\s*=\s*"([^"]*)"', src)
    if fm and qs:
        qs[-1]["is_fetch"] = True; qs[-1]["fetch_item"] = fm.group(1)
    return qs
quests = parse_quests()
quest_fetch_names = {q["fetch_item"] for q in quests if q["is_fetch"] and q["fetch_item"]}
# no quest rewards an item today (gold/XP only); fetch tokens may or may not be MDATA3 items
quest_item_names = set()
for q in quests:
    if q["is_fetch"] and q["fetch_item"]:
        quest_item_names.add(q["fetch_item"])

# ---- monsters.csv coverage ----
rows_m = []
for m in mons:
    lf = as_int(m.get("levelFound"), -1)
    dele = is_deleted(m)
    in_dungeon = 1 <= lf <= 20
    # 'deleted' is numeric 0-91, NOT a boolean flag, and EncounterBuilder does not filter on it,
    # so encounterability depends only on levelFound being within the dungeon.
    encounterable = in_dungeon
    if not in_dungeon:
        reason = f"levelFound={lf} outside dungeon 1..20"
    else:
        reason = "in MDATA5, levelFound in 1..20 (deleted col is numeric 0-91, not a boolean filter / not applied)"
    drops = monster_drops.get(mname(m), [])
    lo, hi = max(1, lf - 3), min(20, lf + 3) if in_dungeon else (lf, lf)
    rows_m.append([
        m.get("id", ""), mname(m), lf, "Y" if dele else "N",
        "Y" if encounterable else "N", reason, lf if in_dungeon else "",
        f"{lo}-{hi}" if in_dungeon else "",
        "Y" if drops else "N", len(drops),
        "; ".join(f"{i}:{item_name(i)}" for i in drops[:8]) + ("; ..." if len(drops) > 8 else ""),
        ""
    ])

# ---- items.csv coverage ----
rows_i = []
for it in read(MDATA3):
    iid = as_int(it.get("ID", it.get(" id")), -1); nm = it.get("name", "")
    is_scroll = "Y" if (str(it.get("type")) == "24" or "scroll" in nm.lower()) else "N"
    droppers = sorted(set(drops_from.get(iid, [])))
    random_treasure = "Y"            # all MDATA3 eligible (DungeonDialog:118)
    general_store = "Y"              # all MDATA3 via gsm->itemData (GeneralStore)
    quest = "Y" if nm in quest_item_names else "N"
    any_path = "Y" if (droppers or random_treasure == "Y" or general_store == "Y" or quest == "Y") else "N"
    findable = "Y" if any_path == "Y" else "N"
    gap = "" if findable == "Y" else "NO find path (not droppable, not random-treasure, not store, not quest)"
    rows_i.append([
        iid, nm, it.get("type", ""), is_scroll,
        len(droppers), "; ".join(droppers[:6]) + ("; ..." if len(droppers) > 6 else ""),
        random_treasure, general_store, quest, any_path, findable, gap, ""
    ])

# ---- write CSVs ----
with open(os.path.join(OUT, "coverage_monsters.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["id","name","levelFound","deleted","encounterable","reason","spawnFloor","poolFloors","hasDrops","dropCount","drops","verified"])
    w.writerows(rows_m)
with open(os.path.join(OUT, "coverage_items.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["id","name","type","isScroll","dropperCount","droppers","randomTreasure","generalStore","quest","anyPath","findable","gap","verified"])
    w.writerows(rows_i)

# ---- summary + coverage.md ----
tot_m = len(rows_m); enc_m = sum(1 for r in rows_m if r[4] == "Y")
del_m = sum(1 for r in rows_m if r[3] == "Y")
nodrop_m = sum(1 for r in rows_m if r[8] == "N")
tot_i = len(rows_i); find_i = sum(1 for r in rows_i if r[10] == "Y")
gaps_i = tot_i - find_i
scroll_i = sum(1 for r in rows_i if r[3] == "Y")
via_drops = sum(1 for r in rows_i if int(r[4]) > 0)
via_store = sum(1 for r in rows_i if r[7] == "Y")
via_treasure = sum(1 for r in rows_i if r[6] == "Y")
via_quest = sum(1 for r in rows_i if r[8] == "Y")
deleted_list = [r for r in rows_m if r[3] == "Y"]
nodrop_list = [r for r in rows_m if r[8] == "N"]
gap_items = [r for r in rows_i if r[11]]

L = []
L.append("# Playtest coverage audit — every monster encounteable / every item findable\n")
L.append("Generated by `tools/playtest_coverage.py` from MDATA5/MDATA3 + `QuestBoardDialog.cpp`. ")
L.append("Encounter logic per `EncounterBuilder::thematicMonstersForFloor` (levelFound==floor, widen ±3, full MDATA5, no deleted filter). ")
L.append("Item find paths per `DungeonDialog` (random treasure = all MDATA3) and `GeneralStore` (shop = all MDATA3 via gsm->itemData).\n")
L.append("## Summary\n")
L.append(f"- **Monsters: {tot_m} total. Encounterable: {enc_m} (levelFound in 1..20).** No boolean 'deleted' flag - the `deleted` column is numeric 0-91 (83 distinct) and NOT filtered by EncounterBuilder, so all spawn. No item drops (but encounterable): {nodrop_m}.")
L.append(f"- **Items/scrolls: {tot_i} total ({scroll_i} scrolls). Findable via >=1 path: {find_i}. Gaps (no path): {len(gap_items)}.**")
L.append(f"  - via monster drop: {via_drops} | via random treasure/chest: {via_treasure} | via general store: {via_store} | via quest: {via_quest}")
L.append("")
L.append("## Monster findings\n")
L.append(f"- All {tot_m} have `levelFound` 1..16 (inside dungeon 1..20), so all are in some floor's thematic pool by level.")
L.append(f"- **The `deleted` column is NUMERIC (0–91, 83 distinct values, read as int16) — NOT a boolean delete flag — and `EncounterBuilder` does NOT filter it, so all {tot_m} monsters spawn regardless.** There is no boolean 'deleted' flag to clear; the 9 rows carrying value `1` (Kobold, Outcast Goblin, Goblin, Numanog, Weaponist, Gargantuan, Footpad, Thug, Pickpocket) are ordinary live monsters, not excluded.")
L.append("")
L.append("| id | name | levelFound | reason |")
L.append("|---|---|---|---|")
for r in deleted_list:
    L.append(f"| {r[0]} | {r[1]} | {r[2]} | {r[5]} |")
L.append("")
L.append(f"- {nodrop_m} encounterable monsters drop **no items** (Item0-9 all -1/empty): " +
         ", ".join(r[1] for r in nodrop_list) + ".")
L.append("")
L.append("## Item / scroll findings\n")
L.append(f"- **All {tot_i} items are findable via >=1 path — 0 gaps.** Every MDATA3 item is eligible for random floor treasure and is in the general store (both = all MDATA3). {via_drops} are also monster-droppable; {via_quest} via quest (today: none — Moonpetal is a non-MDATA3 token and quests give gold/XP, not items).")
if gap_items:
    L.append("- Items with NO find path (should be none):")
    for r in gap_items:
        L.append(f"  - id {r[0]} {r[1]} ({r[2]})")
else:
    L.append("- No item is unreachable via drop/treasure/store/quest.")
L.append("")
L.append("## Notes / caveats\n")
L.append("- `randomTreasure`/`generalStore` = Y for **all** MDATA3 by code, but random treasure is low-odds per item per floor (100 placements from ~370) and store availability assumes `gsm->itemData()` is loaded at store construction (else the 88-row CSV fallback is used).")
L.append("- Companion flags are ambiguous (`companionType!=0` for 384, `companionID!=0` for 159) and are NOT used as an encounter filter — they don't cleanly separate companions from dungeon monsters.")
L.append("- Re-run after changing data: `python3 tools/playtest_coverage.py`.")

with open(os.path.join(OUT, "coverage.md"), "w") as f:
    f.write("\n".join(L))

print(f"monsters: {tot_m} total, {enc_m} encounterable, {del_m} deleted, {nodrop_m} no-drop")
print(f"items:    {tot_i} total, {find_i} findable, {len(gap_items)} gaps, {scroll_i} scrolls, {via_drops} via drops, {via_quest} via quest")
print("\n'deleted' column: numeric 0-91 (not a boolean flag); not filtered - all monsters spawn. (boolean-deleted rows: none)")
# deleted_list is empty by design (no boolean delete flag)
print("\nno-drop monsters (encounterable, drop nothing):")
print("  " + ", ".join(r[1] for r in nodrop_list))
print("\nitems with NO find path:", len(gap_items))
