#!/usr/bin/env python3
"""
Cross-reference playtest data: join quests -> monster -> dropped items -> spells,
and spells -> carrying item -> where found, into one index.

Outputs (docs/playtest/):
  - quests_xref.md   readable end-to-end chains (one section per quest + a spell->item index)
  - quests_xref.csv  flat, one row per (quest -> drop -> spell) link for spreadsheet filtering

Run from repo root:  python3 tools/playtest_xref.py
Reads the same sources as playtest_gen.py (MDATA2/3/5, QuestBoardDialog.cpp quests).
"""
import csv, json, os, re
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MDATA3 = os.path.join(ROOT, "tools/itemconverter/data/MDATA3.csv")
MDATA5 = os.path.join(ROOT, "tools/monsterconverter/data/MDATA5.csv")
MDATA2 = os.path.join(ROOT, "tools/spellconverter/data/MDATA2.csv")
QUESTS_CPP = os.path.join(ROOT, "src/quest_board/QuestBoardDialog.cpp")
OUT = os.path.join(ROOT, "docs/playtest")
os.makedirs(OUT, exist_ok=True)

def norm(row):
    return { (k or "").strip(): (v if v is not None else "") for k, v in row.items() }
def read_csv(path):
    with open(path, newline="", encoding="utf-8", errors="replace") as f:
        return [norm(r) for r in csv.DictReader(f)]
def as_int(v, default=0):
    try: return int(float(v))
    except (ValueError, TypeError): return default

# --- items (MDATA3) ---
items = read_csv(MDATA3)
item_by_id = {}
for it in items:
    it["_id"] = as_int(it.get("ID", it.get(" id", 0)), -1)
    item_by_id[it["_id"]] = it
def item_name(iid):
    it = item_by_id.get(iid)
    return it.get("name", f"id:{iid}") if it else f"id:{iid}"

def item_spell_links(it):
    """[(spell_id, via, spell_index, spell_index_name)] for spellID (primary) and spellIndex (secondary)."""
    sid = as_int(it.get("spellID"), 0)
    sidx = as_int(it.get("spellIndex"), 0)
    out = []
    if sid > 0: out.append((sid, "spellID", "", ""))
    if sidx > 0: out.append((sidx, "spellIndex", sidx, ""))
    # spellIndex's own name (it is an index into the spell list, resolved by id below)
    return out

def spell_name(sid):
    sp = spell_by_id.get(sid)
    return sp.get("name", f"id:{sid}") if sp else f"id:{sid}"

# --- spells (MDATA2) ---
spells2 = read_csv(MDATA2)
spell_by_id = {}
for s in spells2:
    s["_id"] = as_int(s.get("ID"), -1)
    spell_by_id[s["_id"]] = s

# --- monsters (MDATA5) + drop tables ---
mons = read_csv(MDATA5)
mons_by_name = {}
mons_by_id = {}
for m in mons:
    mons_by_name[m.get("name","")] = m
    mons_by_id[as_int(m.get("id",0),-1)] = m
def monster_drops(m):
    out = []
    for i in range(10):
        v = (m.get(f"Item{i}","") or "").strip()
        if v and v != "0":
            iid = as_int(v,-1)
            if iid > 0: out.append(iid)
    return out
drops_from = defaultdict(list)
for m in mons:
    for iid in monster_drops(m):
        drops_from[iid].append(m.get("name",""))

def floor_of(iid):
    return item_by_id.get(iid, {}).get("floor","")

def where_found(iid, extra_monster=""):
    dfm = drops_from.get(iid, [])
    parts = []
    if dfm: parts.append("dropped by " + ", ".join(sorted(set(dfm))[:6]) + ("..." if len(dfm) > 6 else ""))
    if extra_monster: parts.append(f"also a drop of {extra_monster}")
    parts.append("random floor treasure (any floor)")
    fl = floor_of(iid)
    if fl not in ("", "0"): parts.append(f"(drops only on floors >= item.floor {fl})")
    return "; ".join(parts)

# --- quests (parse QuestBoardDialog.cpp::availableQuests) ---
def parse_quests():
    src = open(QUESTS_CPP, encoding="utf-8", errors="replace").read()
    # make(id, title, desc, giver, floor, monster, kills, gold, xp)  -- 9 args, monster may be QString()
    pat = re.compile(r'make\(\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*(\d+)\s*,\s*("([^"]*)"|QString\(\))\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)')
    quests = []
    for m in pat.finditer(src):
        quests.append(dict(id=m.group(1), title=m.group(2), desc=m.group(3), giver=m.group(4), floor=int(m.group(5)),
                           monster=(m.group(7) or ""), kills=int(m.group(8)), gold=int(m.group(9)), xp=int(m.group(10)),
                           is_fetch=False, fetch_item=""))
    # fetch item assignment applies to the last (fetch) quest
    fm = re.search(r'fetch\.fetchItem\s*=\s*"([^"]*)"', src)
    if fm and quests:
        quests[-1]["is_fetch"] = True
        quests[-1]["fetch_item"] = fm.group(1)
    return quests

def find_monster(name):
    # EXACT match only (MDATA5 priority). No fuzzy/substring matching: a quest target that
    # is not an exact MDATA5 monster name is wrong data and must be reported, not guessed.
    if not name: return None
    return mons_by_name.get(name)

def fmt_spell(sid):
    sp = spell_by_id.get(sid)
    if not sp: return f"id:{sid} (not in MDATA2)"
    return (f"{sp.get('name','')} (Class {sp.get('Class','')}, Lv {sp.get('Level','')}, "
            f"dmg {sp.get('damage1','')}-{sp.get('damage2','')}, "
            f"ReqWis {sp.get('ReqWis','')}/ReqCon {sp.get('ReqCon','')}/ReqU7 {sp.get('ReqU7','')})")

# ---------- build flat rows ----------
rows = []          # flat (quest -> drop -> spell) links
spell_index_rows = []  # spell -> carrying item -> where found

def add_link(q, monster, drop_iid, via, spell_id):
    it = item_by_id.get(drop_iid, {})
    rows.append([
        q["id"], q["title"], "fetch" if q["is_fetch"] else "kill",
        monster or q["monster"], q["floor"], q["kills"], q["gold"], q["xp"],
        drop_iid, item_name(drop_iid), "Y" if (it.get("type")=="24" or "scroll" in it.get("name","").lower()) else "N",
        spell_id, spell_name(spell_id) if spell_id > 0 else "",
        via, fmt_spell(spell_id) if spell_id > 0 else "",
        where_found(drop_iid, monster or ""),
        ""
    ])

for q in parse_quests():
    # resolve target monster (exact, else fuzzy candidates)
    resolved = find_monster(q["monster"])
    if isinstance(resolved, tuple):
        real_m, cands = resolved
        monster_label = f"{real_m.get('name','')} (candidates: {', '.join(cands)})"
    elif resolved:
        real_m = resolved
        monster_label = real_m.get("name","")
    else:
        real_m = None
        monster_label = q["monster"] + " (NOT FOUND in MDATA5 by name)"

    if q["is_fetch"]:
        # fetch quest: the fetch item is the link; if it's an MDATA3 item, show its spell links
        fi = None
        for iid, it in item_by_id.items():
            if it.get("name","") == q["fetch_item"]:
                fi = iid; break
        if fi is not None:
            for sid, via, _, _ in item_spell_links(item_by_id[fi]):
                add_link(q, "", fi, via, sid)
            if not any(r[3] == "" and r[9] == q["fetch_item"] for r in rows):
                # no spell link, but still a fetch item row
                rows.append([q["id"], q["title"], "fetch", "", q["floor"], q["kills"], q["gold"], q["xp"],
                             fi, q["fetch_item"], "N", "", "", "", f"fetch token (item, no spell link)",
                             where_found(fi, ""), ""])
        else:
            rows.append([q["id"], q["title"], "fetch", "", q["floor"], q["kills"], q["gold"], q["xp"],
                         "", q["fetch_item"], "N", "", "", "",
                         f"fetch token '{q['fetch_item']}' is NOT an MDATA3 item (quest herb/token)",
                         "n/a (quest token)", ""])
        continue

    # kill quest: each drop of the target monster that carries a spell (spellID/spellIndex)
    drops = monster_drops(real_m) if real_m else []
    if not drops:
        _why = ("target not in MDATA5 (wrong data)" if real_m is None
                else "no item drops (Item0-9 -1/empty)")
        rows.append([q["id"], q["title"], "kill", monster_label, q["floor"], q["kills"], q["gold"], q["xp"],
                     "", "", "N", "", "", "", _why, "", ""])
        continue
    for iid in drops:
        it = item_by_id.get(iid, {})
        links = item_spell_links(it)
        if not links:
            # still record the drop (no spell) so the tester sees it
            rows.append([q["id"], q["title"], "kill", monster_label, q["floor"], q["kills"], q["gold"], q["xp"],
                         iid, item_name(iid), "Y" if (it.get("type")=="24" or "scroll" in it.get("name","").lower()) else "N",
                         "", "", "", "no spell on this item", where_found(iid, monster_label), ""])
        else:
            for sid, via, _, _ in links:
                add_link(q, monster_label, iid, via, sid)

# spell -> carrying item -> where found (all item-carried spell links, incl. Lightning Bolt)
item_spell_link_seen = set()
for iid, it in item_by_id.items():
    for sid, via, _, _ in item_spell_links(it):
        key = (iid, sid, via)
        if key in item_spell_link_seen: continue
        item_spell_link_seen.add(key)
        spell_index_rows.append([
            sid, spell_name(sid), iid, it.get("name",""), it.get("type",""), it.get("charges",""),
            floor_of(iid), via, fmt_spell(sid), where_found(iid, ""), ""
        ])

# ---------- write MD ----------
def md_cell(s):
    return str(s).replace("|", "\\|").replace("\n", " ")

lines = []
lines.append("# Playtest cross-reference (quests -> monster -> item -> spell, and spell -> item -> where found)")
lines.append("")
lines.append("Generated by `tools/playtest_xref.py` from MDATA2/3/5 + `QuestBoardDialog.cpp`. "
             "One row per link; tick `verified` (last column) when confirmed in-game. "
             "Re-run after changing data. Companion: `playtest_gen.py` (the per-type CSVs).")
lines.append("")
lines.append("## How to read a chain")
lines.append("")
lines.append("- **kill quest**: target monster -> its drops (`Item0-9`) -> any drop that is a scroll/rod "
             "carrying a spell (`spellID` primary / `spellIndex` secondary) -> the spell's stats -> where you find it.")
lines.append("- **fetch quest**: the `fetchItem` token. If it is not an MDATA3 item it is a quest herb/token "
             "(e.g. Moonpetal) — verify where it comes from; there is no item/spell link.")
lines.append("- **spell -> item -> where found** index (below) is the reverse: which rod/scroll carries a spell "
             "and where that item appears (monster drops / random floor treasure).")
lines.append("")
lines.append("Honest notes: spawn has no explicit min/max floor table (use `levelFound`/`numGroups`; "
             "verify in combat); drop chance is per-item rarity-based (~`10 + (5-min(rarity,5))*2`) and "
             "passes `floor <= depth`; random treasure = 100 MDATA3 items/floor, any item (incl. rods/scrolls); "
             "many items set BOTH `spellID` and `spellIndex` to different spells — verify which actually casts; "
             "no fixed per-scroll/rod level table; `bit_mask`/quest-token names may differ from MDATA5/MDATA3 "
             "names (candidates listed where not found).")
lines.append("")

lines.append("## Quest chains (one section per quest)")
lines.append("")
lines.append("## Quest chains (one section per quest)")
lines.append("")
for q in parse_quests():
    qrows = [r for r in rows if r[0] == q["id"]]
    lines.append(f"### {q['title']}  (`{q['id']}`)")
    lines.append("")
    lines.append(f"- type: **{'fetch' if q['is_fetch'] else 'kill'}** | giver: {q['giver']} | "
                 f"target floor: {q['floor']} | kills needed: {q['kills']} | reward: **{q['gold']} gold, {q['xp']} XP**")
    if q["is_fetch"]:
        lines.append(f"- fetch item: **{q['fetch_item']}**")
    else:
        lines.append(f"- target monster: **{q['monster']}**")
    lines.append("")
    if q["is_fetch"]:
        if any(r[12] for r in qrows):
            drops = [r for r in qrows if r[9]]
            lines.append("| drop item | id | isScroll | spell (via) | spell stats | where found |")
            lines.append("|---|---|---|---|---|---|")
            for r in drops:
                spell = f"{r[12]} ({r[13]})" if r[12] else "(none)"
                lines.append("| " + " | ".join(md_cell(x) for x in [r[9], r[8], r[10], spell, r[14], r[15]]) + " |")
        else:
            lines.append(f"- **{q['fetch_item']}** is not an MDATA3 item (quest herb/token) — "
                         f"verify where it comes from; there is no item/spell link.")
    else:
        real = find_monster(q["monster"])
        drops = [r for r in qrows if r[9]]
        if real is None:
            lines.append(f"- target monster **{q['monster']}** is NOT in MDATA5 by that exact name "
                         f"— wrong quest data; change it to an MDATA5 monster (exact name).")
        elif not drops:
            lines.append(f"- target monster **{q['monster']}** is in MDATA5 (id {real.get('id')}) but "
                         f"drops no items (Item0-9 -1/empty) — no item/spell links to resolve.")
        else:
            lines.append("| drop item | id | isScroll | spell (via) | spell stats | where found |")
            lines.append("|---|---|---|---|---|---|")
            for r in drops:
                spell = f"{r[12]} ({r[13]})" if r[12] else "(none)"
                lines.append("| " + " | ".join(md_cell(x) for x in [r[9], r[8], r[10], spell, r[14], r[15]]) + " |")
    lines.append("")

lines.append("## Spell -> carrying item -> where found (all item-carried spells)")
lines.append("")
lines.append("| spell id | spell | carrying item id | carrying item | item type | charges | item floor | via | spell stats | where found |")
lines.append("|---|---|---|---|---|---|---|---|---|---|")
for r in spell_index_rows:
    lines.append("| " + " | ".join(md_cell(x) for x in r[:10]) + " |")
lines.append("")

with open(os.path.join(OUT, "quests_xref.md"), "w") as f:
    f.write("\n".join(lines))

# ---------- write CSV ----------
with open(os.path.join(OUT, "quests_xref.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["quest_id","quest_title","quest_type","target_monster","target_floor","kills_required",
               "reward_gold","reward_xp","drop_item_id","drop_item_name","drop_item_is_scroll",
               "spell_id","spell_name","spell_via","spell_stats","where_found","verified"])
    for r in rows:
        w.writerow(r)

print(f"quests_xref.md: {len(parse_quests())} quests, {len(rows)} link rows")
print(f"quests_xref.csv: {len(rows)} data rows, {len(spell_index_rows)} spell->item index entries")
print("\n--- Lightning Bolt spell->item index rows ---")
for r in spell_index_rows:
    if r[0] == 78 or "Lightning Bolt" in r[1]:
        print(json.dumps(r, indent=1, ensure_ascii=False) if False else " | ".join(str(x) for x in r[:10]))
print("\n--- fetch_herb rows ---")
for r in rows:
    if r[0] == "fetch_herb":
        print(" | ".join(str(x) for x in r[:16]))
print("\n--- quests whose target monster was NOT found exactly (candidates) ---")
for q in parse_quests():
    if q["is_fetch"]: continue
    res = find_monster(q["monster"])
    if isinstance(res, tuple) or res is None:
        print(f"  {q['id']}: '{q['monster']}' -> " + ("NOT FOUND" if res is None else f"matched '{res[0].get('name')}' cands={res[1][:5]}"))
