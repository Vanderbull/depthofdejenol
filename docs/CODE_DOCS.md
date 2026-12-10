# Code Documentation — Index

This is the master index for the **depthofdejenol / Blacklands** codebase
(C++20 + Qt 6). It maps every module to its purpose, files, and the detailed
document that covers it. Deep-dive docs live in `docs/modules/`.

Start here for an overview: [`ARCHITECTURE.md`](ARCHITECTURE.md).
Guilds dialog deep-dive: [`GUILDS_DIALOG.md`](GUILDS_DIALOG.md).

---

## AI agent guides (working docs)
- [`AGENTS_GUIDE.md`](AGENTS_GUIDE.md) — build/verify/LVC/conventions/gotchas for
  continuing work (the `make check` trap, no `make test`, include/`.pro`/PartyManager
  pitfalls, pointers to the feature/verification docs).
- [`ADDING_FEATURES.md`](ADDING_FEATURES.md) — cookbook: how to add skills, dialogs,
  items, traps/locks/doors, game values/save fields, and new files.
- [`VERIFICATION_HARNESS.md`](VERIFICATION_HARNESS.md) — how to verify: the
  `make check` trap, the isolated g++ harness recipe (GC flags, scratch dir, the
  DoorAndSearch 41/41 example), adding a selftest check, determinism.
- Root `agents.md` — corrected short entry point (build/verify + links).

Note: `make check` boots the game (it does not run the selftest headless), and there
is no `make test` target — verify logic with `make` + an isolated harness instead.

---

## How the codebase is organised

```
src/
  core/              game state, character, data loading, persistence, progression  (49 files)
  combat/            turn engine, actions, AI, encounters, rewards, deaths           (14 files)
  items/             MDATA3 item database + progression                              (4 files)
  skill/             skill definitions & acquisition                                 (2 files)
  spell_casting/     spell book, mechanics, casting dialog                           (6 files)
  race_data/         race/stat/alignment loading                                     (2 files)
  automap/           minimap / automap rendering                                     (2 + legacy)
  event/             event trigger system                                            (2 files)
  network_manager/   TCP client                                                      (2 files)
  partymanager/      party ownership of characters/gold                              (2 files)
  game_controller/   top-level game flow controller                                  (2 files)
  update/            update dialog + remote update manager                           (4 files)
  tutorial/          tutorial engine                                                 (2 files)
  <dialog>/          one folder per UI dialog (see UI dialogs doc)                   (~50 folders)
  qss/               Qt style sheets
  *.{h,cpp}          entry points, theCity, mainMenu, stable, traps, font, story, DataLoader
```

The game is a turn-based fantasy RPG (D&D-style stat blocks, MDATA3/MDATA5 CSV data,
JSON spells/races). Qt provides the UI; `gameStateManager` is the central
singleton orchestrator that owns the party, the world data, saves, and a sandboxed
Lua script runtime.

---

## Module map

| Module | Files | Purpose | Detail |
|---|---|---|---|
| `core` | 49 | Central game state, character, data loading, save/load, progression, world rules | [core.md](modules/core.md) |
| `combat` | 14 | Turn engine, actions, monster AI, encounters, victory/death | [combat.md](modules/combat.md) |
| `items` | 4 | Item database (MDATA3) and item progression | [data.md](modules/data.md) |
| `skill` | 2 | Skill definitions, acquisition, crafting, companion skills | [data.md](modules/data.md) |
| `spell_casting` | 6 | Spell book, school mechanics, casting dialog | [data.md](modules/data.md) |
| `race_data` | 2 | Race/stat/alignment loading | [data.md](modules/data.md) |
| `automap` | 2 (+1 legacy) | Minimap / automap rendering | [data.md](modules/data.md) |
| `event` | 2 | Event trigger system | [data.md](modules/data.md) |
| `network_manager` | 2 | TCP client to the game server | [system.md](modules/system.md) |
| `partymanager` | 2 | Party ownership of characters/gold | [system.md](modules/system.md) |
| `game_controller` | 2 | Top-level game flow | [system.md](modules/system.md) |
| `update` | 4 | Update dialog + remote update manager | [system.md](modules/system.md) |
| `tutorial` | 2 | Tutorial engine | [system.md](modules/system.md) |
| `loadingscreen` | 2 | Startup loading screen | [system.md](modules/system.md) |
| `mordorstatistics` | 2 | Statistics display | [system.md](modules/system.md) |
| Entry points | — | `main.cpp`, `blacklands.cpp/h`, `fontManager`, `stable`, `traps_calculations`, `storyDialog` | [system.md](modules/system.md) |
| `theCity`, `mainMenu` | 2 each | City hub and main menu (largest UI) | [system.md](modules/system.md) |
| `dungeon_dialog` | 6 | Dungeon exploration, handlers, minimap | [system.md](modules/system.md) |
| `helplesson` | 2 | Tutorial/help overlay | [system.md](modules/system.md) |
| `create_character`, `assemble_party_dialog`, `load_party_dialog`, `character_dialog` | 2 each | Character creation / party management / sheet | [system.md](modules/system.md) |
| All `<x>_dialog` folders | 2 each | One modal dialog each (bank, guilds, inventory, tavern, temple, seer, NPC, library, bestiary, journal, quest board, quest chain, party info, options, hall of records, morgue, confinement, victory, about, assemble party, etc.) | [ui_dialogs.md](modules/ui_dialogs.md) |

---

## File inventory (by module)

Line counts are current and useful for spotting hotspots (large files are
marked ⚡).

### `core` (49 files)
`gameStateManager.cpp` ⚡2308 / `.h` 404 · `character.cpp` 900 · `ReleaseInfo.cpp` 96 / `.h` 42 ·
`ResourceManifest.cpp` 137 / `.h` 46 · `savegameVersion.cpp` 91 / `.h` 37 · `LevelTable.cpp` 101 / `.h` 46 ·
`GoldSinks.cpp` 84 / `.h` 45 · `AlignmentSystem.cpp` 85 / `.h` 43 · `AgingRules.cpp` 70 / `.h` 35 ·
`Endgame.cpp` 132 / `.h` 65 · `BossEncounter.cpp` 86 / `.h` 45 · `DeathRecovery.cpp` 123 / `.h` 70 ·
`DoorAndSearch.cpp` 98 / `.h` 60 · `DungeonLevelState.cpp` 196 / `.h` 85 · `MonsterBalance.cpp` 182 / `.h` 78 ·
`QuestChain.cpp` 123 / `.h` 64 · `QuestChainDriver.cpp` 152 / `.h` 46 · `AchievementSystem.cpp` 220 / `.h` 63 ·
`ResolutionScaler.cpp` 23 / `.h` 39 · `game_resources.cpp` 49 / `.h` 139 ·
`DungeonThemes.cpp` 114 / `.h` 50 · `AbyssThemes.cpp` 90 / `.h` 31 · `GameConstants.h` 135 ·
`audioManager.cpp` 62 / `.h` 39 · `SoundEffects.cpp` 98 / `.h` 54 · `savegameVersion`, `LevelTable`, etc.

### `combat` (14 files)
`CombatActions.cpp` ⚡1069 / `.h` 159 · `CombatState.cpp` 169 / `.h` 139 · `EncounterBuilder.cpp` 202 / `.h` 35 ·
`MonsterAI.cpp` 190 / `.h` 38 · `TurnEngine.cpp` 95 / `.h` 45 · `VictoryReward.cpp` 129 / `.h` 45 ·
`CombatDeathHandler.cpp` 88 / `.h` 50

### `items` / `skill` / `spell_casting` / `race_data` / `automap` / `event`
`ItemDatabase.cpp` 324 / `.h` 109 · `ItemProgression.cpp` 103 / `.h` 47 ·
`SkillDatabase.cpp` 152 / `.h` 45 ·
`SpellBook.cpp` 163 / `.h` 65 · `SpellMechanics.cpp` 120 / `.h` 62 · `SpellCastingDialog.cpp` ⚡568 / `.h` 93 ·
`RaceData.cpp` 57 / `.h` 19 · `automap_dialog.cpp` 262 / `.h` 76 (+ `_old.h` 76) · `EventManager.cpp` 71 / `.h` 42

### `network_manager` / `partymanager` / `game_controller` / `update` / `tutorial` / misc
`NetworkManager.cpp` 74 / `.h` 47 · `PartyManager.cpp` 143 / `.h` 37 ·
`game_controller.cpp` 50 / `.h` 21 · `UpdateDialog.cpp` 203 / `.h` 47 · `UpdateManager.cpp` 254 / `.h` 43 ·
`Tutorial.cpp` 158 / `.h` 72 · `LoadingScreen.cpp` 120 / `.h` 41 ·
`mordorstatistics.cpp` 80 / `.h` 26 · `fontManager.cpp` 90 / `.h` 45 · `stable.h` 39 ·
`traps_calculations.h` 47 · `storyDialog.h` 133 · `DataLoader.h` 71 · `dataRegistry.h` 42

### Entry points & large UI
`main.cpp` 147 · `blacklands.cpp` 161 / `.h` 4 · `mainMenu.cpp` ⚡726 / `.h` 97 ·
`theCity.cpp` ⚡761 / `.h` 114 · `dungeon_dialog/DungeonDialog.cpp` ⚡3201 / `.h` 362 ·
`DungeonHandlers.cpp` 156 / `.h` 21 · `DungeonMinimap.cpp` 394 (+ `MinimapDialog.h` 59) ·
`helplesson.cpp` 828 / `.h` 36 · `createcharacterdialog.cpp` 413 / `.h` 60 ·
`assemble_party_dialog.cpp` 260 / `.h` 49 · `load_party_dialog.cpp` 158 / `.h` 38 ·
`character_dialog.cpp` 195 / `.h` 29 · `CharacterSheetDialog.cpp` 474 / `.h` 73

### Dialog modules (2 files each)
`about_dialog` · `bank_dialog` (+`TradeDialog` 155) ·
`character_dialog` · `confinement_dialog` (315) · `general_store` (729) ·
`guilds_dialog` (415 — see GUILDS_DIALOG.md) · `hall_of_records` (186) ·
`inventory_dialog` (309) · `journal_dialog` (227) · `library_dialog` (+`BestiaryDialog` 417) ·
`morgue_dialog` (201) · `npc_dialog` (240) · `options_dialog` (381) ·
`partyinfo_dialog` (120) · `quest_board` (326) · `quest_chain_dialog` (171) ·
`seer_dialog` (251) · `skill_book_dialog` (78) · `tavern_dialog` (210) ·
`temple_dialog` (194) · `victory_dialog` (75) · `load_party_dialog` (158) ·
`assemble_party_dialog` (260) · `create_character` (413)

---

## Reading order (suggested)

1. **ARCHITECTURE.md** — how the engine is layered.
2. **core.md** — `gameStateManager` + `Character` are the heart of everything.
3. **combat.md** — how a fight is resolved.
4. **data.md** — where stats, items, skills, and spells come from.
5. **system.md** — entry points, networking, update, tutorial, the big UI screens.
6. **ui_dialogs.md** — the modal dialog catalogue.

If you are changing one feature, start at the module doc, then the GuildsDialog
doc for the guild-specific precedent.