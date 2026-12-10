#!/usr/bin/env python3
"""
Generate playtest checklists (CSV) for every entity type:
  - monsters.csv      (401: spawn level/groups, stats, resistances, drops Item0-9, data-present, verified tick)
  - items.csv         (370: stats, shop/library/random-treasure presence, which monsters drop it,
                      spell/scroll links (spellId/spellIndex), quest, verified tick)
  - spells.csv        (105: MDATA2 spell stats + cast reqs + carriedBy items (rods/scrolls), verified tick)
  - quests.csv        (5: kill/fetch quests, target monster/floor, rewards, fetch item, verified tick)
  - races.csv         (6: name/description/stats from races.json, verified tick)
  - guilds.csv        (9: name/description/skills_taught from guilds.json, verified tick)
  - rooms.csv         (900: MDATA11_Room_Data per-room rows, verified tick)
  - dungeon_levels.csv (20 procedural floors: generator, room data, treasure/chest rules, automap, verified tick)
  - menu_buttons.csv   (16 city buttons: opens dialog, key features, status, verified tick)

Run from repo root:  python3 tools/playtest_gen.py
Outputs: docs/playtest/*.csv
"""
import csv, json, os, sys
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MDATA3 = os.path.join(ROOT, "tools/itemconverter/data/MDATA3.csv")
MDATA5 = os.path.join(ROOT, "tools/monsterconverter/data/MDATA5.csv")
MDATA2 = os.path.join(ROOT, "tools/spellconverter/data/MDATA2.csv")
MDATA11 = os.path.join(ROOT, "data/MDATA11_Room_Data.csv")
BESTIARY = os.path.join(ROOT, "data/bestiary.json")
SPELLS_JSON = os.path.join(ROOT, "data/spells.json")
RACES_JSON = os.path.join(ROOT, "data/races.json")
GUILDS_JSON = os.path.join(ROOT, "data/guilds.json")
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

# --- items (MDATA3 authoritative) ---
items = read_csv(MDATA3)
item_by_id = {}
for it in items:
    it["_id"] = as_int(it.get("ID", it.get(" id", 0)), -1)
    item_by_id[it["_id"]] = it
def item_name(iid):
    it = item_by_id.get(iid)
    return it.get("name", f"id:{iid}") if it else f"id:{iid}"
item_names = set(it.get("name", "") for it in items)

# --- spells (MDATA2 authoritative; spells.json is a 49-name curated subset, no ids) ---
spells2 = read_csv(MDATA2) if os.path.exists(MDATA2) else []
spell_by_id = {}
for s in spells2:
    s["_id"] = as_int(s.get("ID"), -1)
    spell_by_id[s["_id"]] = s
def spell_name(sid):
    sp = spell_by_id.get(sid)
    return sp.get("name", f"id:{sid}") if sp else f"id:{sid}"

spj = {}
if os.path.exists(SPELLS_JSON):
    dj = json.load(open(SPELLS_JSON))
    for school, lst in dj.get("spells", {}).items():
        for s in lst:
            spj[s.get("name", "")] = (school, s)

# item -> spell links (spellID primary, spellIndex secondary)
item_spell_links = []
for it in items:
    sid = as_int(it.get("spellID"), 0)
    sidx = as_int(it.get("spellIndex"), 0)
    if sid or sidx:
        item_spell_links.append((it.get("name", ""), sid, sidx))

carried_by = defaultdict(list)
for name, sid, sidx in item_spell_links:
    if sid > 0: carried_by[sid].append(name)
    if sidx > 0: carried_by[sidx].append(name + " [spellIndex]")

# --- monsters (MDATA5) ---
mons = read_csv(MDATA5)
mdata5_names = set(m.get("name", "") for m in mons)
best = {}
bp = os.path.join(ROOT, "data/bestiary.json")
if os.path.exists(bp):
    b = json.load(open(bp))
    for m in b.get("monsters", []):
        best[str(m.get("id"))] = m

def res_list(row):
    out = []
    for col, label in [("ResFire","Fire"),("ResCold","Cold"),("ResElectric","Electric"),("ResMind","Mind"),
                      ("ResPoison","Poison"),("ResDisease","Disease"),("ResMagic","Magic"),("ResPhysical","Physical"),
                      ("ResWeapon","Weapon"),("ResSpell","Spell"),("ResSpecial","Special")]:
        v = as_int(row.get(col, 0))
        if v: out.append(f"{label}:{v}")
    return ";".join(out)

def stat_list(row):
    parts = []
    for col, label in [("StatStr","Str"),("StatInt","Int"),("StatWis","Wis"),("StatCon","Con"),("StatCha","Cha"),("StatDex","Dex")]:
        v = row.get(col, "")
        if v not in ("", None): parts.append(f"{label}:{v}")
    return ";".join(parts)

def drops_of(row):
    out = []
    for i in range(10):
        v = (row.get(f"Item{i}", "") or "").strip()
        if v and v != "0":
            iid = as_int(v, -1)
            if iid <= 0: continue
            out.append(f"{iid}:{item_name(iid)}")
    return out

drops_from = defaultdict(list)
for m in mons:
    for i in range(10):
        v = (m.get(f"Item{i}", "") or "").strip()
        if v and v != "0":
            iid = as_int(v, -1)
            if iid > 0:
                drops_from[iid].append(m.get("name", m.get("id", "?")))

# ---------- monsters.csv ----------
with open(os.path.join(OUT, "monsters.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["id","name","category","level","levelFound","numGroups","ingroup",
                "hits","att","def","damageMod","str","int","wis","con","cha","dex",
                "goldFactor","resistances","stats","dropCount","drops(Item0-9)",
                "bestiaryPresent","mdata5Present","verified"])
    for m in mons:
        mid = as_int(m.get("id", 0), -1)
        b = best.get(str(mid), {})
        drops = drops_of(m)
        w.writerow([
            mid, m.get("name",""), b.get("category",""),
            b.get("level", m.get("levelFound","")),
            m.get("levelFound",""),
            m.get("numGroups",""), m.get("ingroup",""),
            m.get("hits",""), m.get("att",""), m.get("def",""), m.get("damageMod",""),
            m.get("StatStr",""), m.get("StatInt",""), m.get("StatWis",""), m.get("StatCon",""),
            m.get("StatCha",""), m.get("StatDex",""),
            m.get("goldFactor",""), res_list(m), stat_list(m),
            len(drops), "; ".join(drops),
            "Y" if str(mid) in best else "N", "Y", ""
        ])

# ---------- items.csv ----------
with open(os.path.join(OUT, "items.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["id","name","type","att","def","price","floor","rarity","swings","abilities",
                "charges","nHands","shop","library","randomTreasure","dropsFromCount","dropsFrom",
                "fetchQuest","isScroll","spellId","spellName","spellIndex","spellIndexName","verified"])
    for it in items:
        iid = it["_id"]
        df = drops_from.get(iid, [])
        name = it.get("name","")
        fetch = "Y" if "Moonpetal" in name else "N"
        isScroll = "Y" if (it.get("type") == "24" or "scroll" in name.lower()) else "N"
        sid = as_int(it.get("spellID"), 0)
        sidx = as_int(it.get("spellIndex"), 0)
        w.writerow([
            iid, name, it.get("type",""), it.get("att",""), it.get("def",""), it.get("price",""),
            it.get("floor",""), it.get("rarity",""), it.get("swings",""), it.get("abilities",""),
            it.get("charges",""), it.get("nHands",""),
            "Y", "Y", "Y", len(df),
            ("; ".join(df[:12]) + ("; ..." if len(df) > 12 else "")) if df else "",
            fetch, isScroll,
            sid if sid > 0 else "", spell_name(sid) if sid > 0 else "",
            sidx if sidx > 0 else "", spell_name(sidx) if sidx > 0 else "",
            ""
        ])

# ---------- spells.csv (MDATA2 authoritative) ----------
with open(os.path.join(OUT, "spells.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["id","name","Class","Level","damage1","damage2","ReqStr","ReqInt","ReqWis","ReqCon",
                "ReqCha","ReqDex","ReqU7","specialEffect","resistedBy","mana","school","guilds",
                "carriedBy","verified"])
    for s in spells2:
        sid = s["_id"]
        name = s.get("name","")
        school = ""; mana = ""; guilds = ""
        if name in spj:
            school, sj = spj[name]
            mana = sj.get("mana","")
            guilds = ";".join(sj.get("guilds", []) or [])
        w.writerow([
            sid, name, s.get("Class",""), s.get("Level",""), s.get("damage1",""), s.get("damage2",""),
            s.get("ReqStr",""), s.get("ReqInt",""), s.get("ReqWis",""), s.get("ReqCon",""),
            s.get("ReqCha",""), s.get("ReqDex",""), s.get("ReqU7",""), s.get("specialEffect",""),
            s.get("resistedBy",""), mana, school, guilds,
            "; ".join(carried_by.get(sid, [])), ""
        ])

# ---------- quests.csv (parsed from QuestBoardDialog.cpp::availableQuests) ----------
import re as _re
_QUESTS_CPP = os.path.join(ROOT, "src/quest_board/QuestBoardDialog.cpp")
def _parse_quests():
    _src = open(_QUESTS_CPP, encoding="utf-8", errors="replace").read()
    _pat = _re.compile(r'make\(\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*"([^"]*)"\s*,\s*(\d+)\s*,\s*("([^"]*)"|QString\(\))\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)')
    _qs = []
    for _m in _pat.finditer(_src):
        _qs.append(dict(id=_m.group(1), title=_m.group(2), giver=_m.group(4), floor=int(_m.group(5)),
                        monster=(_m.group(7) or ""), kills=int(_m.group(8)), gold=int(_m.group(9)), xp=int(_m.group(10)),
                        is_fetch=False, fetch_item=""))
    _fm = _re.search(r'fetch\.fetchItem\s*=\s*"([^"]*)"', _src)
    if _fm and _qs:
        _qs[-1]["is_fetch"] = True
        _qs[-1]["fetch_item"] = _fm.group(1)
    return _qs

with open(os.path.join(OUT, "quests.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["id","title","giver","targetFloor","targetMonster","killCount","rewardGold","rewardXp",
                "isFetch","fetchItem","targetMonsterInData","fetchItemInItems","verified"])
    for _q in _parse_quests():
        _mon = _q["monster"]; _isfetch = _q["is_fetch"]; _fetchitem = _q["fetch_item"]
        w.writerow([
            _q["id"], _q["title"], _q["giver"], _q["floor"], _mon, _q["kills"], _q["gold"], _q["xp"],
            "Y" if _isfetch else "N", _fetchitem,
            ("Y" if _mon in mdata5_names else "N") if _mon else "",
            ("Y" if _fetchitem in item_names else "N") if _isfetch else "",
            ""
        ])

# ---------- races.csv (from races.json) ----------
if os.path.exists(RACES_JSON):
    rj = json.load(open(RACES_JSON))
    with open(os.path.join(OUT, "races.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["name","description","stats","source","verified"])
        for r in rj.get("races", []):
            st = r.get("stats", {})
            stats = ";".join(f"{k}:{v}" for k, v in st.items())
            w.writerow([r.get("name",""), r.get("description",""), stats, "data/races.json", ""])

# ---------- guilds.csv (from guilds.json) ----------
if os.path.exists(GUILDS_JSON):
    gg = json.load(open(GUILDS_JSON))
    with open(os.path.join(OUT, "guilds.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["name","description","skills_taught","source","verified"])
        for g in gg.get("guilds", []):
            w.writerow([g.get("name",""), g.get("description",""),
                        "; ".join(g.get("skills_taught", []) or []), "data/guilds.json", ""])

# ---------- rooms.csv (from MDATA11_Room_Data.csv) ----------
if os.path.exists(MDATA11):
    with open(os.path.join(OUT, "rooms.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["room_index","area_number","bit_mask_currency_hex","verified"])
        for r in read_csv(MDATA11):
            w.writerow([r.get("Room_Index",""), r.get("Area_Number",""),
                        r.get("BitMask_Currency_Hex",""), ""])

# ---------- dungeon_levels.csv (20 procedural floors) ----------
with open(os.path.join(OUT, "dungeon_levels.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["level","floorGeneration","roomData","randomTreasures","lockedChests","automap","verified"])
    for lvl in range(1, 21):
        w.writerow([lvl, "procedural (DungeonFloorGenerator)", "MDATA11_Room_Data.csv",
                    "100 random MDATA3 items (incl. every item)", "15% of 'Chest' items locked + key",
                    "DATA08Automap", ""])

# ---------- menu_buttons.csv (16 city buttons) ----------
buttons = [
    ("General Store","GeneralStore dialog","Buy/Sell/Identify/Uncurse/Combine; party gold; catalog=MDATA3 or items.csv","Full"),
    ("Seer","SeerDialog","Character(50)/Item(500+depth*150)/Monster(50) visions; alignment gate; Monster=stub","Full (Monster stub)"),
    ("Bank","BankDialog","Deposit/withdraw gold+items; Party Pool&Deposit; Trade Items; Party Deposit=stub","Full (Party Deposit stub)"),
    ("Tavern","TavernDialog","Rest(hours)/Cure(poison,blind)/Advance Time; GoldSinks costs","Full"),
    ("Morgue","MorgueDialog","Raise/Hire/Grab dead; raiseCost via GoldSinks","Full (header-verified)"),
    ("Guilds","GuildsDialog","Guild list; Make Level/Re-acquaint/Visit Library/Log/Visit","Full (header-verified)"),
    ("Confinement","ConfinementAndHoldingDialog","Bind/Identify/Sell/Realign/Buy companions; ghost hound","Full (header-verified)"),
    ("Quest Board","QuestBoardDialog","Accept/Turn In fetch+kill quests; rewards","Full (header-verified)"),
    ("Main Quest Chain","QuestChainDialog","Read-only main-quest steps/progress/rewards","Full (read-only, header-verified)"),
    ("Library","LibraryDialog","Knowledge books (items/monsters/spells); search; Add New Entry (session-only)","Full"),
    ("Bestiary","BestiaryDialog","Monster reference (bestiary.json); encounter tracking; filter/search","Full"),
    ("Dungeon","DungeonDialog","Enter dungeon; procedural floors; random treasures; automap","Full"),
    ("Character Sheet","CharacterSheet dialog","View/edit character stats & equipment","Full (view)"),
    ("Journal","JournalDialog","View journal log","Full (view)"),
    ("Talk to NPCs","NPCDialog","NPC dialogue","Full (view)"),
    ("Exit","—","Leave city / return to main menu","Full"),
]
with open(os.path.join(OUT, "menu_buttons.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["button","opens","keyFeatures","status","verified"])
    for b in buttons:
        w.writerow([b[0], b[1], b[2], b[3], ""])

print("wrote:")
for fn in ["monsters.csv","items.csv","spells.csv","quests.csv","races.csv","guilds.csv",
           "rooms.csv","dungeon_levels.csv","menu_buttons.csv"]:
    p = os.path.join(OUT, fn)
    print(f"  {fn}: {sum(1 for _ in open(p))-1} data rows")

# examples
print("\n--- example monster (first row) ---")
with open(os.path.join(OUT,"monsters.csv")) as f:
    print(json.dumps(next(csv.DictReader(f)), indent=1, ensure_ascii=False))
print("\n--- example item (Bronze Sword, id 8) ---")
with open(os.path.join(OUT,"items.csv")) as f:
    for r in csv.DictReader(f):
        if r["id"]=="8": print(json.dumps(r, indent=1, ensure_ascii=False)); break
print("\n--- example spell (Lightning Bolt, id 78) ---")
with open(os.path.join(OUT,"spells.csv")) as f:
    for r in csv.DictReader(f):
        if r["id"]=="78": print(json.dumps(r, indent=1, ensure_ascii=False)); break
print("\n--- example item carrying Lightning Bolt (Rod of Lightning, id 224) ---")
with open(os.path.join(OUT,"items.csv")) as f:
    for r in csv.DictReader(f):
        if r["id"]=="224": print(json.dumps(r, indent=1, ensure_ascii=False)); break
print("\n--- example scroll (Scroll of Negrun) ---")
with open(os.path.join(OUT,"items.csv")) as f:
    for r in csv.DictReader(f):
        if r["name"]=="Scroll of Negrun": print(json.dumps(r, indent=1, ensure_ascii=False)); break
print("\n--- example quest (fetch_herb) ---")
with open(os.path.join(OUT,"quests.csv")) as f:
    for r in csv.DictReader(f):
        if r["id"]=="fetch_herb": print(json.dumps(r, indent=1, ensure_ascii=False)); break
print("\n--- example race (first) ---")
with open(os.path.join(OUT,"races.csv")) as f:
    print(json.dumps(next(csv.DictReader(f)), indent=1, ensure_ascii=False))
print("\n--- example guild (first) ---")
with open(os.path.join(OUT,"guilds.csv")) as f:
    print(json.dumps(next(csv.DictReader(f)), indent=1, ensure_ascii=False))
print("\n--- example room (first) ---")
with open(os.path.join(OUT,"rooms.csv")) as f:
    print(json.dumps(next(csv.DictReader(f)), indent=1, ensure_ascii=False))
print("\n--- example dungeon level 1 ---")
with open(os.path.join(OUT,"dungeon_levels.csv")) as f:
    print(next(csv.DictReader(f)))
print("\n--- example menu button (General Store) ---")
with open(os.path.join(OUT,"menu_buttons.csv")) as f:
    for r in csv.DictReader(f):
        if r["button"]=="General Store": print(json.dumps(r, indent=1)); break
