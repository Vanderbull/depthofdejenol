# System Module (entry points, big screens, infrastructure)

Everything that is not the core data model, the combat engine, or the per-dialog
reference: the application entry points, the city hub, the main menu, the dungeon
exploration screen, the character/party flows, and the support services
(network, update, tutorial, load screens, fonts, story).

See [ui_dialogs.md](ui_dialogs.md) for the modal dialog catalogue and
[core.md](core.md) for `gameStateManager`/`Character` (which these all drive).

---

## 1. Entry points

- `src/main.cpp` (147) — `QApplication`, constructs `gameStateManager::instance()`,
  the font/resource managers, and starts the flow (loading screen → main menu /
  game).
- `src/blacklands.cpp` (161) / `.h` (4) — the application class (window setup,
  event loop, high-level lifecycle). Version strings live in `src/core/ReleaseInfo`
  and the `SEMVER_*` macros in `blacklands.pro`.
- `src/fontManager.cpp` / `.h` — proportional + fixed font management
  (`fontManager::instance()`), used by `gameStateManager` for `drawCustomText`.
- `src/stable.h` — compatibility/pragmas.
- `src/storyDialog.h` — reusable story/narrative dialog base.
- `src/DataLoader.h` / `src/dataRegistry.h` — data-loading and registry plumbing
  used by the game-state manager and converters.
- `src/traps_calculations.h` — trap arithmetic (also referenced from the data doc).

---

## 2. The city hub — `src/theCity.cpp` / `.h`

⚡761 / 114. The main in-city screen (the hub connecting all locations and
dialogs). Responsibilities include:

- Building the location UI and navigation,
- Loading city button icons via `GameResources` keys (`tavern`, `library`,
  `quest_board`, `character_sheet`, `bestiary`, `journal`, `npc`, `guilds`, …),
- Playing the city ambience (own `QMediaPlayer` + `QAudioOutput` loop),
- Hosting/forwarding to the location dialogs (tavern, library, guilds, shop,
  temple, seer, NPCs, quest board, party info, etc.),
- Game-state transitions (`enterLocation`, game mode changes) into `gameStateManager`.

It is the largest UI screen after the dungeon; changes here ripple widely.

---

## 3. Main menu — `src/mainMenu.cpp` / `.h`

⚡726 / 97. The main menu dialog. Owns a `QMediaPlayer` + `QAudioOutput` for the
looped theme (`qrc:/resources/audio/ogg/theme.ogg`, volume 0.5, infinite loops),
plus new-game / load / options / exit actions. `playMenuMusic()` sets the source,
optionally pumps `processEvents()` to let the source load, sets infinite loops,
and plays; diagnostics log state/error. The audio path is the reference pattern
for menu music; the city uses an analogous `playCityAudio()` in `theCity`.

---

## 4. Dungeon exploration — `src/dungeon_dialog/`

- `DungeonDialog.cpp` ⚡3201 / `.h` 362 — the main exploration screen: map rendering
  (via `DungeonMinimap`), room/stair/door handling, combat transitions, and the
  interaction loop. Largest file in the project.
- `DungeonHandlers.cpp` / `.h` — extracted room/event handlers.
- `DungeonMinimap.cpp` (394) + `MinimapDialog.h` (59) — minimap/automap rendering.
- `automap/automap_dialog.cpp` (262) — the standalone automap view (see data.md).

Dungeon depth is written live through `gameStateManager::setDungeonLevel` so the
quest chain and monster scaling stay in sync.

---

## 5. Character & party flows

- `create_character/createcharacterdialog.cpp` (413) / `.h` (60) — character
  creation: race/alignment/stat allocation (using `statPoints` and `spendStatPoint`),
  background, and initial party setup.
- `assemble_party_dialog/AssemblePartyDialog.cpp` (260) / `.h` (49) — build the
  starting party.
- `load_party_dialog/LoadPartyDialog.cpp` (158) / `.h` (38) — load an existing
  party/character file.
- `character_dialog/CharacterDialog.cpp` (195) / `.h` (29) — character overview/edit.
- `character_dialog/CharacterSheetDialog.cpp` (474) / `.h` (73) — detailed sheet:
  stats, skills, spell slots, inventory, companions, etc. (`spendStatPoint`,
  skill learning, spell slot management).
- `partymanager/PartyManager.cpp` (143) / `.h` (37) — party ownership/access used
  by `gameStateManager` (`getPartyMembers`, current character, gold aggregation).
- `partyinfo_dialog/partyinfodialog.cpp` (120) / `.h` (30) — quick party info panel.

These all read/write through `gameStateManager` and `Character` (core.md).

---

## 6. Support services

- `network_manager/NetworkManager.cpp` (74) / `.h` (47) — `QTcpSocket` client to
  the game server; receives text and emits `gameStateManager::systemMessage`
  (parsed, never executed). `gameStateManager` owns the socket and its
  `onServerDataReceived` slot.
- `update/UpdateManager.cpp` (254) / `.h` (43) + `UpdateDialog.cpp` (203) / `.h` (47)
  — checks for/performs remote updates and shows the update dialog.
- `tutorial/Tutorial.cpp` (158) / `.h` (72) — tutorial engine/steps.
- `loadingscreen/LoadingScreen.cpp` (120) / `.h` (41) — startup loading screen.
- `message_window/MessageWindow.cpp` (38) / `.h` (29) — transient message/toast
  window.
- `mordorstatistics/mordorstatistics.cpp` (80) / `.h` (26) — statistics display.
- `helplesson/helplesson.cpp` (828) / `.h` (36) — help/tutorial overlay.
- `victory_dialog/VictoryDialog.cpp` (75) / `.h` (27) — combat-victory dialog
  (feeds `VictoryReward` results).
- `confinement_dialog/ConfinementDialog.cpp` (315) / `.h` (73) — confinement
  (imprisonment) flow; reads/writes `confinementStock` via `gameStateManager`.

---

## System data flow (selected)

```
main → LoadingScreen → GameMenu / (saved game) → theCity hub ──► location dialogs
                                                                    │
                              dungeon_dialog ◄──────────────────────┘
                                    │  (combat via ArenaDialog/combat modules)
                              gameStateManager (state, saves, data, Lua)
```

---

## Invariants & gotchas

1. All shared state is written through `gameStateManager`; the big screens
   (`theCity`, `mainMenu`, `DungeonDialog`) are consumers/coordinators, not owners
   of authoritative state.
2. Dungeon depth must go through `setDungeonLevel` so quests and monster balance
   stay consistent.
3. Audio for the menu/city is a looped `QMediaPlayer` + `QAudioOutput`; on a
   machine with no audio device the player can remain `StoppedState` — verify the
   audio sink exists when diagnosing "no sound".
4. Keep `mainMenu`/`theCity` icon keys in sync with `GameResources` and
   `resources/manifest.json`, or buttons render blank.
5. Network text is display-only (`systemMessage`); never execute server strings as
   code.