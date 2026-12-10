# Adding a Feature — Cookbook

How to extend the game, concretely. Each recipe: files to touch, build step, test,
pitfalls. Verify per VERIFICATION_HARNESS.md; keep slices small (LVC). No commit
without the user's test/approval.

## 0. Every change
- Small, verifiable slice. Build: `make clean && qmake6 blacklands.pro &&
  make -j$(nproc)` (or `make -j` if up-to-date). Expect zero NEW warnings.
- New/changed `.cpp`/`.h` → add to `blacklands.pro` `SOURCES`/`HEADERS`, then
  `qmake6 blacklands.pro`, then `make`.
- Add a selftest check in `test/selftest.cpp` for any behavior the change must
  guarantee — but remember `make check` boots the game (it doesn't run the tests
  headless), so verify logic via the isolated harness (VERIFICATION_HARNESS.md).
- Docs: update `docs/CODE_DOCS.md` or the relevant `docs/modules/` page if the change
  alters behavior/keys/data flow.

## 1. Add a skill
- Definition: `src/skill/SkillDatabase.cpp` (+ `.h` if new fields) — add the skill
  entry (id/name/description/effects/acquisition).
- Tests: `test/equipment_test.cpp` (or the relevant test) — assert the skill's
  behavior/lookup.
- `.pro`: if you added a new `.cpp`/`.h`, add to `SOURCES`/`HEADERS` + `qmake6`.
- UI: if it should appear in a dialog, wire that dialog (e.g. `skill_book_dialog`) —
  remember the include gotcha (`"../skill/SkillDatabase.h"`).
- Pitfall: skill lookup is string-based — keep names consistent; `skillLevel` returns
  0 when unlearned (code relies on that for DisarmTrap/Thievery/PickLock fallbacks).

## 2. Add a UI dialog / screen
- New folder `src/<name>_dialog/` with `<Name>.h`/`.cpp`; add to `blacklands.pro`
  `HEADERS`+`SOURCES`; `qmake6`.
- Include gotcha: files in `src/<x>_dialog/` reaching into core headers use paths
  relative to the subdir (`../core/...`, `../skill/SkillDatabase.h`); the `.pro` needs
  `src` in `INCLUDEPATH`.
- Wire the trigger (button/signal/event) and read/write state through
  `gameStateManager`/`PartyManager` (single source of truth).
- Test: pure logic via isolated harness; UI in-game (the user runs it).

## 3. Add an item / loot entry
- Data: the item database (MDATA3 CSV / `ItemDatabase`) and any JSON definitions —
  add the entry per the data format.
- Logic: if it has special behavior, wire it in the relevant system
  (inventory/use/combat).
- Test: lookup/progression assertions in the relevant test.
- Pitfall: item ids/names must match `ItemDatabase::byName` lookups (dungeon loot
  starts unidentified; identification is a separate step).

## 4. Add a trap / lock / door behavior
- Traps: `m_trapPositions` (type → position) in the dungeon dialog; disarming uses
  DisarmTrap/Thievery via `DoorAndSearch::checkSkill` and **consumes** the trap on
  success (removes from `m_trapPositions`); triggering via
  `DungeonHandlers::handleTrap`.
- Locks/doors: `DoorState` (position/keyName/locked/secret/difficulty) in
  `m_hiddenDoorPositions`; locked doors/chests attempt
  `DoorAndSearch::tryPickLock` (PickLock/Thievery, DC `10+floor`) when no key; the key
  path unlocks via the key name. Secret doors need Detection/Search to reveal
  (`searchForSecretDoors`/`searchForTraps` with `detectionLevel`/`searchLevel`).
- Pitfall: `DungeonCheckResult` is a GLOBAL enum (use `DungeonCheckResult::X`, not
  `DoorAndSearch::DungeonCheckResult::X`). `tryPickLock` unlocks only on Success
  (partial/failure stay shut).

## 5. Add a game value / save field
- Game values: `gsm->setGameValue`/`getGameValue("Key")`; keep keys consistent (grep
  before adding to avoid collisions).
- Save/load: if it must persist, add to BOTH the serialize (`toMap`) and deserialize
  (`loadFromMap`) paths — `loadFromMap` replaces, does not append; missing a field
  silently drops it on save/load (e.g. `isAlive` was lost this way). Party →
  `Party::toMap`/`loadFromMap`.
- Pitfall: never write to a party copy in gameStateManager (PartyManager is the
  single source of truth).

## 6. Add a new source file
- Create `src/<path>/<File>.h`/`.cpp`; add to `blacklands.pro` `SOURCES`/`HEADERS`;
  run `qmake6` + `make`.
- Include paths: relative to the file's location; use the `src` INCLUDEPATH where the
  `.pro` needs it; for a subfolder reaching into another subfolder, use `../...`
  (see the skill_book_dialog gotcha).
- Test: pure logic → isolated harness (scratch, not repo); behavior → selftest check
  (but note the `make check` trap).

## Pitfalls (recap)
- `.pro` is the source of truth for targets; `Makefile` is generated — edit the `.pro`.
- After adding files: `qmake6` then `make` (a stale build without `qmake6` misses new TUs).
- Include paths: subfolder→subfolder needs `../...`; `src` in `INCLUDEPATH` where the
  `.pro` requires it.
- Global vs class-qualified enums (`DungeonCheckResult`).
- Save fields: update both serialize + deserialize.
- Keep harnesses/scripts in the scratch dir, not the repo (don't pollute the build or
  a commit).