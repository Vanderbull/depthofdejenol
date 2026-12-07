# `MorgueDialog`

`src/morgue_dialog/MorgueDialog.cpp` (201 lines) — the morgue. Three services over dead
character save files in `data/characters/`: Hire Rescuers (pay to move a body to the city
gates), Grab Body (move the body + revive/load the character), and Raise Character
(resurrect the active body-in-city character for a fee). Costs scale with level/depth via `GoldSinks`.

## Purpose
Recover and resurrect the dead: hire rescuers to bring a body home, grab/revive it into play,
or raise a body that is already in the city.

## State
- Widgets: welcome label, a 2×2 button grid (Hire Rescuers / Grab Body / Raise Character), Exit.
- No long-lived state; each action re-scans `data/characters/*.json` via `fetchDeadCharacterData()`.

## Data sources
- Dead characters: `data/characters/*.json` parsed for `inCity`, `DungeonLevel`, `isAlive`.
- Gold: `gsm->getPC()[0].gold` (for the rescue fee check), `gsm->getPartyGold()` (for raising).
- Rates: `GoldSinks::rescueCost(level)`, `GoldSinks::resurrectionCost(level, bodyInDungeon)` (inverted here: `!bodyInCity`).
- File ops: `moveBodyToCityInFile` (set inCity/isAlive/level/position, fix HP), `updateCharacterFile` (alias), `gsm->loadCharacterFromFile(name)`, `gsm->updateCharacterGold(0, cost, false)`, `gsm->isActiveCharacterInCity()`.

## UI layout
Min width 450. "Morgue Services" label; 2×2 grid (Hire Rescuers, Grab Body, Raise Character spanning 2);
Exit (right).

## Method table
| Method | Responsibility |
|---|---|
| ctor | `setupUi`. |
| `setupUi` | Build the label/grid/buttons; wire the 3 actions to `onActionClicked` and Exit to `close`. |
| `fetchDeadCharacterData()` | Scan `data/characters/*.json`; for each, read `inCity`, `DungeonLevel`, `isAlive`; collect those with `isAlive == false` as `DeadCharacterInfo{fileName, inCity, dungeonLevel}`. |
| `moveBodyToCityInFile(fileName)` | Load the file; set `inCity=true`, `isAlive=true`, `DungeonLevel=0`, `DungeonX=17`, `DungeonY=12`; ensure `MaxHP>0` (else 10) and `HP>0` (else MaxHP); write indented JSON back. |
| `updateCharacterFile(fileName)` | Alias of `moveBodyToCityInFile`. |
| `calculateRescueCost(level)` | `GoldSinks::rescueCost(level)`. |
| `raiseCost(characterLevel, bodyInCity)` | `GoldSinks::resurrectionCost(level, !bodyInCity)`. |
| `onActionClicked()` | `sender()` button → action; gather the dead list (if empty → "No dead heroes"); prompt-select; then: **Hire** — cost = rescueCost(level) + 500 if not in city; check `getPC()[0].gold`; confirm; `updateCharacterGold(0, cost, false)`; move body to city; confirm. **Grab Body** — move body to city, then `loadCharacterFromFile(nameWithoutExt)`; confirm. **Raise** — require the selected file equals the active character's (`active + ".json"`) and that the character is in city; fee = `raiseCost(level, true)`; check party gold; confirm; spend; `updateCharacterFile` + `loadCharacterFromFile`; confirm. |

## Data flow
- Read: character files (dead scan) → select.
- Hire: check PC gold → `updateCharacterGold(0, cost, false)` → rewrite the file (inCity/revive/position).
- Grab: rewrite file → `loadCharacterFromFile`.
- Raise: require active + in-city → spend party gold → rewrite file → `loadCharacterFromFile`.

## Signals / slots
Three buttons → `onActionClicked` (dispatches on `sender()->text()`); Exit → close.

## Error handling / edge cases
- No dead characters → info and return.
- Hire: needs PC gold (`getPC()[0].gold`); +500 if the body is still in the dungeon; a failed file rewrite is not explicitly checked after the gold deduction in the Hire path (it checks the move return but still reports success wording only on true — the gold is already spent).
- Grab: a failed rewrite shows a critical error.
- Raise: requires the selected hero to be the active character and in city, else a specific warning; checks party gold before charging; on success reloads.
- `moveBodyToCityInFile` fixes zero HP/MaxHP so a revived character doesn't load as dead.
- File name handling strips `.json` before `loadCharacterFromFile`.

## Integration
- Reads/writes the same `data/characters/*.json` the Create/Load/Seer flows use.
- Delegates cost math to `GoldSinks` (rescue + resurrection, in-city vs dungeon rates).
- Uses `gsm->loadCharacterFromFile` / `updateCharacterGold` / `isActiveCharacterInCity`.

## Verification
- `make` + `make check`.
- Manual: with a dead character file, Hire (moves to city, cost +500 if in dungeon), Grab (revives and loads), Raise (requires active+in-city, charges the in-city rate, reloads).
- Regression: Hire/Grab must not leave a zero-HP file; Raise must refuse a non-active or out-of-city body.