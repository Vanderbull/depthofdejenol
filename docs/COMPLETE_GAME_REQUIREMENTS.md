# Complete Game Requirements Checklist (depthofdejenol)

**Purpose:** the per-item checklist to finish the game — each row is an entity with its
version target, stats/features, source, and a Done box, so you can read one row (e.g.
Bronze Sword), know which version it's due in and exactly what stats/features it must
have, and tick it off. The machine-readable list is **`docs/content_requirements.csv`**
(861 rows, generated from the real data). This doc is the key/format; the CSV is the
checklist.

See also: `CITY_BUILDINGS.md` (city buildings + the item→system traceability and the
"adding an item" workflow), `COMPLETE_GAME_INVENTORY.md` (audio/algorithms/minimap/3D, not
stat-rows), and `FINISHED_GAME_PLAN.md` (phases/version rule/definition of done).

---

## The format (one row per entity)

| column | meaning |
|---|---|
| `id` | data id (item/monster id, spell name, level, race, guild) |
| `name` | display name |
| `type` | item / monster / spell / level / race / guild |
| `version` | version it should be implemented/finished by (see rule) |
| `stats` | key numeric stats, straight from the source |
| `features` | qualitative features (category, resistances, guilds, flags, etc.) |
| `source` | the data file the row came from |
| `done` | checkbox — tick when implemented **and** verified at that version |

## Worked example — Bronze Sword (the row you asked for)

From the MDATA3 item data, item id 8 (runtime file `tools/itemconverter/data/MDATA3.csv`):

| id | name | type | version | stats | features | source | done |
|---|---|---|---|---|---|---|---|
| 8 | Bronze Sword | item | 7.0.0 | att 3, def 0, price 350, swings 1, type 3 | rarity 51, floor 0, abilities 0, cursed 0, classRestricted -1 | MDATA3 (tools/itemconverter/data/MDATA3.csv at runtime) | [ ] |

Other bronze weapons/armour in the same table (id — name): 31 Bronze Dagger, 41 Bronze
Mace, 22 Bronze Battle Axe, 58 Bronze Chain Mail, 65 Bronze Plate Mail, 165 Bronze
Shield, 75 Bronze Helmet, 138 Bronze Bracers.

(For reference, a monster row: 288 Aboleth — hits 65, att 92, def 25, level 1, category
Slimes, resistances Mind/Poison/Disease. A spell row: "Flame Bolt" — mana 10,
base_level 1, damage 5-10, school Fire, guilds [Mages Guild], required intelligence 10.)

## Version rule

- **Default = 7.0.0** (Phase 3 "content completeness" in `FINISHED_GAME_PLAN.md`) for
  content present in the data that needs finishing/verification there.
- The roadmap **promotes dungeon-critical subsets to 6.2.0** (Phase 1) and **endgame
  content to 6.3.0** (Phase 2) as slices are assigned. Version is a recommended default,
  not a per-item schedule — adjust per the roadmap (I can differentiate if you tell me
  which items are dungeon/endgame-critical).

## What the 861 rows cover

| type | count | source |
|---|---|---|
| item | 370 | MDATA3 item data (runtime: `tools/itemconverter/data/MDATA3.csv`) |
| monster | 401 | `data/bestiary.json` |
| spell | 49 | `data/spells.json` (by school) |
| level | 20 | `data/levels.json` |
| race | 6 | `data/races.json` + `gamedata.json` |
| guild | 15 | `data/guilds.json` + `gamedata.json` |

The 370 item rows were generated from the `data/MDATA3.csv` copy; the runtime authoritative
file is `tools/itemconverter/data/MDATA3.csv` (same 370 items / 35-col schema; the two copies
differ in bytes and `data/` has no runtime consumer — the item editor writes the `tools/` path).
If you edit the runtime file, regenerate this matrix from it so stats match what the game loads.

## Adding an item — exact edits (verified)

Full detail in `CITY_BUILDINGS.md`. Each system only picks up an item if its data says so:

1. **Define the item** in the authoritative runtime file `tools/itemconverter/data/MDATA3.csv`
   (the item editor writes this same path; `data/MDATA3.csv` is a divergent non-runtime copy):
   `name, ID, att, def, price, floor, rarity, abilities, swings, type, charges, …` (35-col).
   → exists in `ItemDatabase` + `gsm->itemData()` → **shop-eligible**, resolvable for
   drops/treasure/quests/bank.
2. **Monster drop** (optional): add its `ID` to the target monster's `Item0..Item9` in
   `tools/monsterconverter/data/MDATA5.csv` (the combat monster data). **Not** `bestiary.json`
   (it has no `Item0..Item9`). Filtered by `floor ≤ depth`, tier, and a rarity-based roll.
3. **Dungeon treasure** (optional): add a `PlacedItem` in `DungeonDialog` (chest/treasure) with
   the item name/level/x/y → reachable and seer-findable (`addPlacedItem`, `DungeonDialog.cpp:124`).
4. **Fetch quest** (optional): set `BoardQuest.fetchItem` to the item id.
5. **Shop-only extra** (optional): also add to `src/general_store/items.csv` (35-col) — only used
   when GSM `itemData()` is empty.

Gotchas: drops come from MDATA5 `Item0..Item9`, not bestiary.json; `items.csv` is the shop
fallback, not the primary catalog; an item in a drop/treasure list but not in the item database
won't resolve (`byId`/`byName` null → skipped).

## How to use

Filter the CSV by `type`/`version`; tick `done` when the entity is implemented and
verified at that version. The CSV is the checklist; this doc is the key and the rules.

## Definition of done — "complete game"

- All entity rows ticked, or explicitly deferred with a reason.
- Content target pinned and met (`FINISHED_GAME_PLAN` §1.4).
- Audio (15 music + SFX), algorithms, and minimap per `COMPLETE_GAME_INVENTORY.md` —
  implemented or consciously out of scope.
- The `.MDR`/`.cs` bulk decoded and covered (see gap below).
- No stale references; builds/tests green.

## Scope / gaps (honest)

- This checklist covers the **structured** data (the 861 rows above). The bulk
  original-Mordor `.MDR`/`.cs` data — characters, dungeon maps/rooms, party, library,
  hall of records, confinement, etc. — is **not** row-enumerated here. Recovering every
  row needs `data/decode.sh` / `game_data_loader` (a task).
- Audio/algorithms/minimap/3D live in `COMPLETE_GAME_INVENTORY.md`, not as stat-rows
  here; I can add them as done-tracked rows if you want one unified checklist.
- Runtime data-path note: authoritative item/spell/monster/store CSVs live under
  `tools/*converter/data/` (MDATA2/3/5, MDATA_Store); `data/*.csv` and `data/*.json` are
  curated copies/derivatives. Prefer the `tools/*converter/data/` files when editing what
  the game actually loads (see `CITY_BUILDINGS.md`).
