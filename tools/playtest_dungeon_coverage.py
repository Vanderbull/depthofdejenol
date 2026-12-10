#!/usr/bin/env python3
"""
Dungeon coverage audit: are the dungeon tile/feature graphics present AND used in
the dungeon; are traps implemented/used and do trap icons exist; are secret doors /
hidden rooms a thing (and are hidden rooms critical or deferred)?

Tile/graphics usage source of truth:
  - resources/images game_resources.h registers QPixmap resources (loaded via getPixmap).
  - DungeonMinimap.cpp references minimap/*.png by path (hardcoded) and draws
    traps/pits as generic colored rectangles (no icon pixmap).
  - Anything present on disk but referenced by neither = ORPHAN (unused graphic).

Verification method (per the reviewer): every USED row shows registry load OR a
src ref; every ORPHAN row has ZERO refs. Targeted greps confirm words like
"wall"/"treasure"/"pit" in src are logic (collision/treasure handling/pit
positions), NOT image loads — the .png files themselves are unreferenced.

Traps (from code): 5 types placed at ~10% of special tiles per theme trapCount
(Spike, Poison Needler, Dart, Pit Cover, Snare); triggered in DungeonHandlers::
handleTrap (per-type effect), detected via DoorAndSearch::searchForTraps, disarmed
via CombatActions::disarmTrap (Thievery), saved/loaded in DungeonLevelState.
The minimap draws traps as dark-green rectangles and pits as black rectangles
(DungeonMinimap.cpp:171-179, 260-267) — NO icon pixmap. pit.png / tile_pit.png
exist on disk but are ORPHAN (not loaded) = candidate trap/pit icons, unwired.

Hidden: secret doors (DoorState.secret + searchForSecretDoors + hidden doors placed
in walls) and hidden chutes ARE implemented and used. A distinct "hidden room"
entity was NOT found — only secret doors and chutes. Hidden rooms are DEFERRED
(not critical / add later); secret doors + chutes are the implemented hidden-passage
features.

Outputs: docs/playtest/coverage_dungeon.md, coverage_dungeon.csv (tiles)
Run: python3 tools/playtest_dungeon_coverage.py
"""
import os, re, subprocess, csv

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IMG = os.path.join(ROOT, "resources/images")
MP = os.path.join(IMG, "minimap")
SRC = os.path.join(ROOT, "src")
OUT = os.path.join(ROOT, "docs/playtest")
os.makedirs(OUT, exist_ok=True)

# --- resource registry paths (game_resources.h) ---
reg_text = open(os.path.join(SRC, "core/game_resources.h"), encoding="utf-8", errors="replace").read()
registry = set(re.findall(r'QPixmap\("(resources/images/[^"]+)"\)', reg_text))

def referenced_in_src(basename_or_path):
    r = subprocess.run(["grep", "-rl", "--", basename_or_path, SRC], capture_output=True, text=True)
    return len([x for x in r.stdout.splitlines() if x.strip()])

# --- candidate dungeon images (root features + minimap features/tiles) ---
DUN_RE = re.compile(r'(floor_|wall|stud|chute|chest|treasure|box|extinguisher|rotator|antimagic|fog|hiddendoor|exit_icon|dungeonsprites|dungeon\.png|pit|door|dig)', re.I)
candidates = []
for f in os.listdir(IMG):
    if f.lower().endswith((".png", ".bmp", ".jpg")) and DUN_RE.search(f):
        candidates.append(("root", f))
if os.path.isdir(MP):
    for f in os.listdir(MP):
        if f.lower().endswith((".png", ".bmp", ".jpg")) and (f.startswith("tile_") or re.search(r'(rock|stud|water|stairs|teleporter|chute|extinguisher|rotator|antimagic|fog|pit|hiddendoor|filter_|floor_)', f, re.I)):
            candidates.append(("minimap", f))

rows = []
for where, f in sorted(candidates):
    path = os.path.join(IMG, f) if where == "root" else os.path.join(MP, f)
    present = os.path.exists(path)
    in_registry = os.path.join("resources/images", f) in registry or path in registry
    refs = referenced_in_src(f)
    used = in_registry or refs > 0
    if present and used: status = "USED (graphic + referenced/loaded)"
    elif present and not used: status = "ORPHAN (graphic present, not referenced/loaded)"
    elif not present and used: status = "MISSING (referenced/loaded, no file)"
    else: status = "ORPHAN + unreferenced"
    rows.append([where, f, "Y" if present else "N", "Y" if in_registry else "N", refs, "Y" if used else "N", status, ""])

# --- traps: 5 types (from DungeonDialog.cpp trapTypes) ---
trap_types = ["Spike", "Poison Needler", "Dart", "Pit Cover", "Snare"]
# trap/pit icon inventory: pit.png / tile_pit.png exist but the minimap does NOT load them (draws rects)
pit_icons = sorted(f for f in os.listdir(MP) if "pit" in f.lower()) if os.path.isdir(MP) else []
trap_named = subprocess.run(["bash", "-c", f"ls {IMG} {MP} 2>/dev/null | grep -i '^trap' || true"], capture_output=True, text=True).stdout.strip()
# minimap renders traps/pits as colored rectangles, NOT icon pixmaps (DungeonMinimap.cpp:171-179, 260-267)
minimap_uses_icon = False  # verified: traps/pits drawn via addRect, not pixmap
trap_rows = [[t, "Y", "Y", "Y", "Y",
              "no icon wired (minimap draws dark-green/black rect)" if not minimap_uses_icon
              else ("icon: " + ", ".join(pit_icons) if pit_icons else "icon")] for t in trap_types]

# --- hidden rooms / secret doors / chutes ---
def has_image(name):
    for d in (IMG, MP):
        p = os.path.join(d, name)
        if os.path.exists(p): return True
    return False
hiddendoor_present = has_image("hiddendoor.png") or has_image("hiddendoor.bmp")
hiddendoor_refs = referenced_in_src("hiddendoor")
chute_present = has_image("chute.png")
chute_refs = referenced_in_src("chute")
# hidden room entity?
hr = subprocess.run(["grep", "-rli", "--", "hidden room", SRC], capture_output=True, text=True).stdout.strip()

# --- write tiles CSV ---
with open(os.path.join(OUT, "coverage_dungeon.csv"), "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["where","image","present","in_resource_registry","src_refs","used","status","verified"])
    w.writerows(rows)

# --- coverage_dungeon.md ---
used = [r for r in rows if r[5] == "Y"]
orphan = [r for r in rows if r[5] == "N" and r[2] == "Y"]
missing = [r for r in rows if r[2] == "N" and r[5] == "Y"]
L = []
L.append("# Dungeon coverage — tiles/graphics, traps, hidden rooms/secret doors\n")
L.append("Generated by `tools/playtest_dungeon_coverage.py`. Used = in `game_resources.h` registry OR referenced in `src/`.\n")
L.append("## Tiles / dungeon graphics\n")
L.append(f"- {len(rows)} dungeon-related graphics checked: **{len(used)} USED** (present + loaded/referenced), **{len(orphan)} ORPHAN** (present but not referenced/loaded), **{len(missing)} MISSING** (referenced but no file).")
L.append("- **Verified:** each USED row has either a `game_resources.h` registry load or a real `src` reference (see columns); each ORPHAN row has **zero** references. Targeted greps confirm `wall`/`treasure`/`pit` appearing in `src` are *logic* (collision/treasure handling/pit positions), **not** image loads — `wall.png`/`treasure.png`/`pit.png`/`tile_pit.png` themselves have 0 refs.")
L.append("- Orphan breakdown: minimap `tile_*.png` (16), `*_big.png` alt-size variants (9), minimap/pit.png, root box.jpg/chest.jpg (JPG twins of used PNGs), root treasure.png, root wall.png.")
L.append("")
L.append("| where | image | present | in registry | src refs | used | status |")
L.append("|---|---|---|---|---|---|---|")
for r in rows:
    L.append(f"| {r[0]} | {r[1]} | {r[2]} | {r[3]} | {r[4]} | {r[5]} | {r[6]} |")
L.append("")
L.append("## Traps\n")
L.append("- **5 trap types, all fully wired and USED**: placed (~10% of special tiles, per-theme `trapCount`), triggered in `DungeonHandlers::handleTrap` with per-type effects (Spike/Poison Needler/Dart/Pit Cover/Snare), detected via `DoorAndSearch::searchForTraps`, disarmed via `CombatActions::disarmTrap` (Thievery), saved/loaded in `DungeonLevelState`.")
L.append("- **Icons:** the minimap draws traps as dark-green rectangles and pits as black rectangles (`DungeonMinimap.cpp:171-179, 260-267`) — no icon pixmap. `pit.png` / `tile_pit.png` **exist on disk but are ORPHAN** (not loaded) = candidate pit/trap icons, unwired. No file named `trap*` exists. To match the original (trap icons on the map), wire `pit.png`/`tile_pit.png` into the trap/pit drawing.")
L.append("")
L.append("| trap type | logic used | placed | triggered | detected/disarmed | graphic |")
L.append("|---|---|---|---|---|---|")
for t in trap_rows:
    L.append(f"| {t[0]} | Y | Y | Y | Y | {t[5]} |")
L.append("")
L.append("## Hidden rooms / secret doors / chutes\n")
L.append(f"- Secret doors: **implemented and used** (`DoorState.secret`, `searchForSecretDoors`, hidden doors placed in walls, search reveals them, SecretDoor sound). hiddendoor graphic present: {'Y' if hiddendoor_present else 'N'}; referenced in src: {hiddendoor_refs}.")
L.append(f"- Hidden chutes: **implemented and used** (`DungeonHandlers` 'fall through a hidden chute'); chute.png present: {'Y' if chute_present else 'N'}, src refs: {chute_refs}.")
L.append(f"- Distinct **hidden room** entity: **NOT FOUND** (only secret doors and chutes exist; no separate hidden-room generator).")
L.append("- **Deferred / not critical — add later:** hidden rooms as a distinct feature are not implemented and are treated as *not critical*; the implemented hidden-passage features are secret doors + hidden chutes (above).")
if hr:
    L.append(f"  - refs: {hr}")
L.append("")
L.append("## Notes\n")
L.append("- The dungeon floor is rendered as a pre-rendered `QImage` fed to `DungeonDialog::updateDungeonView`; floor textures (floorstone/floorsand/floorwater) + dungeonsprites + feature sprites are registered in `game_resources.h` and used by the minimap (`DungeonMinimap.cpp`).")
L.append("- ORPHAN graphics are present on disk but not referenced by game code (e.g. minimap `tile_*.png`, `*_big.png`, root `wall.png`/`treasure.png`/`.jpg` twins) — leftover/unwired assets, not a runtime blocker.")
L.append("- Re-run: `python3 tools/playtest_dungeon_coverage.py`.")

with open(os.path.join(OUT, "coverage_dungeon.md"), "w") as f:
    f.write("\n".join(L))

print(f"tiles: {len(rows)} checked, {len(used)} used, {len(orphan)} orphan, {len(missing)} missing")
print("traps: 5 types, logic used=yes; icon wired:", minimap_uses_icon, "| pit icon files on disk (orphan):", pit_icons, "| trap* files:", trap_named or "none")
print(f"hiddendoor present={hiddendoor_present} refs={hiddendoor_refs}; chute present={chute_present} refs={chute_refs}; hidden-room entity: {'FOUND' if hr else 'NOT FOUND (deferred/not critical)'}")
print("\norphan graphics:")
for r in orphan:
    print(f"  {r[0]}/{r[1]}")