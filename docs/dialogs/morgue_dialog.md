# `MorgueDialog`

`src/morgue_dialog/MorgueDialog.cpp` — the morgue. Services over dead character
save files in `data/characters/`: **Hire Rescuers** and **Grab Body** (both fetch
a body from the dungeon to the city gates, still dead — a coordinate-based NPC
rescuer dispatch), and **Raise Character** (resurrect an in-city body and add it
to the party). Costs scale with level/depth via `GoldSinks`.

## Purpose

Recover the dead (fetch a body + gear home via an NPC rescuer dispatched to its
recorded coordinates) and resurrect them into the party (Raise). Fetch never
revives; Raise is the only action that revives and adds to the party.

## State

- Widgets: welcome label, a button grid (Hire Rescuers / Grab Body / Raise
  Character), Exit.
- No long-lived state; each action re-scans `data/characters/*.json` via
  `fetchDeadCharacterData()`.

## Data sources

- Dead characters: `data/characters/*.json` parsed for `inCity`, `DungeonLevel`,
  `DungeonX`, `DungeonY`, `isAlive`.
- Gold: `gsm->getPartyGold()` (for both the rescue fee and the raise fee).
- Rates: `GoldSinks::rescueCost(level)` (fetch), `GoldSinks::resurrectionCost(
  level, bodyInDungeon)` via `raiseCost(level, bodyInCity)`.
- File ops: `moveBodyToCityInFile` (set inCity/isAlive false/position, HP 0 —
  keeps the body DEAD), `gsm->resurrectCharacterToParty(name)` (raise: revive +
  append to party, preserving living members).

## UI layout

Min width 450. "Morgue Services" label; button grid (Hire Rescuers, Grab Body,
Raise Character spanning 2); Exit (right).

## Method table

| Method | Responsibility |
|---|---|
| ctor | `setupUi`. |
| `setupUi` | Build the label/grid/buttons; wire Hire/Grab/Raise to `onActionClicked` and Exit to `close`. |
| `fetchDeadCharacterData()` | Scan `data/characters/*.json`; read `inCity`, `DungeonLevel`, `DungeonX`, `DungeonY`, `isAlive`; collect those with `isAlive == false` as `DeadCharacterInfo{fileName, inCity, dungeonLevel, dungeonX, dungeonY}`. |
| `moveBodyToCityInFile(fileName)` | Load the file; set `inCity=true`, `isAlive=false`, `HP=0`, `DungeonLevel=0`, `DungeonX=17`, `DungeonY=12`; write indented JSON back. Body stays dead (fetch is recovery, not resurrection). |
| `updateCharacterFile(fileName)` | Alias of `moveBodyToCityInFile`. |
| `calculateRescueCost(level)` | `GoldSinks::rescueCost(level)`. |
| `raiseCost(characterLevel, bodyInCity)` | `GoldSinks::resurrectionCost(level, !bodyInCity)`. |
| `onActionClicked()` | `sender()` button → action; gather the dead list (empty → "No dead heroes"); prompt-select; then: **Hire/Grab (fetch)** — build the body's location string (`Floor L at (X, Y)` or `the city gates`); cost = rescueCost(depth) + 500 if not in city; check party gold; confirm *"Hire an NPC rescuer and dispatch to <loc> to retrieve <name> and gear?"*; spend; `moveBodyToCityInFile`; confirm *"NPC rescuer retrieved <name> and gear from <loc>; body at the city gates (still dead)."* **Raise** — require the body `inCity` and the player in town; fee = raiseCost(level, true) (in-city); check party gold; confirm; spend; `resurrectCharacterToParty(nameWithoutExt)`; confirm. |

## Data flow

- Read: character files (dead scan, incl. coords) → select.
- Fetch: check party gold → confirm (coordinate dispatch shown) → spend →
  rewrite file (inCity, still dead, moved to gates). Gear is retained in the
  file, so the fetch recovers body + gear.
- Raise: require in-city + in town → spend → `resurrectCharacterToParty`
  (revive + append, preserving living members).

## Coordinate-based rescuer dispatch (fetch)

1. The body's location is read from its file: `DungeonLevel`/`DungeonX`/
   `DungeonY` (the death marker — `setDead` leaves them as the recovery point),
   or the city gates if already in town (`inCity`).
2. The confirm dialog shows the exact target, e.g. *"Hire an NPC rescuer and
   dispatch to Floor 7 at (12, 4) to retrieve <name> and gear?"*, plus cost.
3. Cost = `GoldSinks::rescueCost(depth)` (depth-based) + a flat 500 dungeon
   retrieval surcharge when the body is still in the dungeon.
4. On confirm the gold is spent and the body is moved to the city gates
   (`inCity=true`, `isAlive=false`, `HP=0`, coords reset to the gates). The body
   stays dead.

## Gear recovery

A dead character's `Inventory` and `Equipped` are retained in the body file
(`setDead` does not clear them), so fetching the body also recovers its gear.
The body is raised separately via **Raise Character**, which revives it and
appends it to the party (living members preserved).

## Error handling / edge cases

- No dead characters → info and return.
- Fetch: insufficient party gold → funds warning, no charge; a failed file
  rewrite is not explicitly checked after the gold deduction (gold already
  spent) — the success message only shows on true.
- Raise: requires the body fetched (`inCity`) and the player in town, else a
  specific warning; checks party gold before charging; on success revives and
  appends.
- Bodies already in the city are retrieved from the city gates (no dungeon
  surcharge).
- File name handling strips `.json` before `resurrectCharacterToParty`.

## Integration

- Reads/writes the same `data/characters/*.json` the Create/Load/Seer flows use.
- Delegates cost math to `GoldSinks` (rescue + resurrection, in-city vs dungeon).
- Raise reuses `gsm->resurrectCharacterToParty` (append, not replace — preserves
  living members).

## Verification

- `make` (compile). Functional (fetch/raise) is verified by player playtest.
- Manual: with a dead character file carrying dungeon coords, Hire/Grab dispatches
  the rescuer to `Floor L (X,Y)`, charges depth cost + 500, moves the body to the
  city gates still dead with gear intact; Raise (in city, in town) revives and
  appends to the party. Regression: fetch must leave the body dead; Raise must
  refuse an out-of-city body and must not drop living party members.