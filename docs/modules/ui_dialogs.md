# UI Dialog Reference

Every modal/peek dialog in the game, what it does, its files, the data it touches,
and the conventions they share. Per-dialog deep dives exist for the complex ones
(see `GUILDS_DIALOG.md` for the guilds, and `system.md` for the big screens
`theCity`, `mainMenu`, `DungeonDialog`).

> **Per-dialog deep dives (authoritative).** Every dialog now has a full write-up in
> `docs/dialogs/` — index: [`docs/dialogs/README.md`](../dialogs/README.md). Each covers
> state, the widget tree, a method table, data flow, signals/slots, edge cases, and
> integration. **Where the summary tables below differ from a per-dialog doc, the
> per-dialog doc wins.** These are the docs to consult for anything specific.

> Convention: most dialogs are `QDialog` subclasses with a `setupUi`-style
> constructor, per-button `on_*_button_clicked` slots wired in `setupConnections()`,
> and all state read from / written to `gameStateManager` (or their own small
> member for local UI state). They are thin: no authoritative game state lives here.

---

## Common pattern

- **Construction** — set window title/size, create labels/inputs/buttons/layouts,
  populate from game data, `setupConnections()`, then apply initial state (e.g.
  default selection, disabled buttons).
- **Signals** — `clicked` → `on_<widget>_clicked`; list `itemSelectionChanged` →
  refresh detail panes.
- **Data** — read via `gameStateManager::instance()->getGameValue("…")` and the
  MDATA tables (`gameData()`, `itemData()`, …); write via `setGameValue`,
  `logGuildAction`, character/item APIs.
- **Feedback** — `QMessageBox::information/warning` for results; `setDetailedText`
  for long logs; `qDebug()` for diagnostics (remove before release).
- **Lifecycle** — modal via `exec()`; exit via `accept()`/`reject()`.

---

## Location / hub dialogs

| Dialog | Files | Purpose | Data / notes |
|---|---|---|---|
| **BankDialog** (+ `TradeDialog`) | `bank_dialog/BankDialog.cpp` 461 / `.h` 78; `TradeDialog.cpp` 155 / `.h` 55 | Deposit/withdraw/shop trading; trade sub-dialog | `gameStateManager` bank inventory (`setBankInventory`/`getBankInventory`), gold, stock (`incrementStock`/`decrementStock`), `itemData()` |
| **GeneralStore** | `general_store/GeneralStore.cpp` 729 / `.h` 68 | Shop: browse/purchase/sell goods | `generalStoreData()`, `itemData()`, gold, stock |
| **TavernDialog** | `tavern_dialog/TavernDialog.cpp` 210 / `.h` 53 | Tavern: info, contacts, maybe hire/recovery | `gameStateManager` values, NPC/quest data |
| **TempleDialog** | `temple_dialog/TempleDialog.cpp` 194 / `.h` 43 | Temple: healing, blessings, resurrection | Character HP/hunger, gold, status effects |
| **SeerDialog** | `seer_dialog/SeerDialog.cpp` 251 / `.h` 37 | Seer: prophecies/events | `EventManager` / `gameData()` event entries |
| **NPCDialog** | `npc_dialog/NPCDialog.cpp` 240 / `.h` 66 | NPC conversation/triggers | NPC data, quests, `EventManager` |
| **GuildsDialog** | `guilds_dialog/GuildsDialog.cpp` 415 / `.h` 58 | Browse/visit/level/re-acquire guilds | `GUILD_NAMES`, `gameData()` reqStats, `CurrentCharacterGuild`, `logGuildAction`, `GoldSinks`, `SpellBook` — **see `GUILDS_DIALOG.md`** |
| **ArenaDialog** | `arena_dialog/ArenaDialog.cpp` 685 / `.h` 88 | Arena fight UI | Drives `combat` modules; rewards via `VictoryReward` |
| **ConfinementDialog** | `confinement_dialog/ConfinementDialog.cpp` 315 / `.h` 73 | Imprisonment/confinement flow | `confinementStock` (`getConfinementStock`), character status |
| **LibraryDialog** (+ `BestiaryDialog`) | `library_dialog/library_dialog.cpp` 383 / `.h` 54; `BestiaryDialog.cpp` 417 / `.h` 70 | Library (books/recipes) + bestiary (monsters) | `libraryentriesData`, `monsterData()`, `spellData()` |

## Character / party dialogs

| Dialog | Files | Purpose | Data / notes |
|---|---|---|---|
| **CharacterDialog** | `character_dialog/CharacterDialog.h` 29 (no `.cpp` — legacy stub) | Legacy stub, superseded by CharacterSheetDialog | Declared ctor/slot/`setupUi` never defined; do not use |
| **CharacterSheetDialog** | `character_dialog/CharacterSheetDialog.cpp` 474 / `.h` 73 | Full sheet: stats, skills, spell slots, inventory, companions | `spendStatPoint`, skill/spell APIs, inventory, `ItemDatabase` |
| **PartyInfoDialog** | `partyinfo_dialog/partyinfodialog.cpp` 120 / `.h` 30 | Quick party panel | `Party` / `ActiveCharacterIndex` game values (4-slot roster, Switch/Leave) |
| **CreateCharacterDialog** | `create_character/createcharacterdialog.cpp` 413 / `.h` 60 | Create a character (race/alignment/stats/background) | `loadRaceData`, race stat min/max/start, `spendStatPoint` |
| **AssemblePartyDialog** | `assemble_party_dialog/AssemblePartyDialog.cpp` 260 / `.h` 49 | Build the starting party | Party/character APIs, `saveFullGameState("autosave")` |
| **LoadPartyDialog** | `load_party_dialog/LoadPartyDialog.cpp` 158 / `.h` 38 | Load a party/character file | Lists `data/saves/*.json`; exposes `selectedPartyPath()` to the caller |

## Management / content dialogs

| Dialog | Files | Purpose | Data / notes |
|---|---|---|---|
| **InventoryDialog** | `inventory_dialog/inventorydialog.cpp` 309 / `.h` 45 | Inventory: view/use/drop/equip, identify, uncurse | `Character::inventory`, `useConsumable`, `equipItem`, `identifyItem`, `uncurseItem`, `ItemDatabase` |
| **JournalDialog** | `journal_dialog/JournalDialog.cpp` 227 / `.h` 61 | Journal / quest log (`data/journal.json`, categories, add/clear) | `JournalDialog::addEntry`, `allEntries`, `clearAll` |
| **QuestBoardDialog** | `quest_board/QuestBoardDialog.cpp` 326 / `.h` 88 | Quest board: take/complete quests | quest data, `gameStateManager` |
| **QuestChainDialog** | `quest_chain_dialog/QuestChainDialog.cpp` 171 / `.h` 39 | Active main-quest chain detail | `QuestChain` + `DungeonLevelRegistry` (`DungeonLevelState.h`) + party items |
| **HallOfRecordsDialog** | `hall_of_records/hallofrecordsdialog.cpp` 186 / `.h` 30 | Hall of Records (guild + endgame best-of) | Persisted `HallOfRecords` `GameRecord`s, `Endgame::ranked`, `AchievementSystem` |
| **MorgueDialog** | `morgue_dialog/MorgueDialog.cpp` 201 / `.h` 52 | Morgue (dead characters) | character files, `DeathRecovery::resurrect`, `GoldSinks` costs |
| **OptionsDialog** | `options_dialog/optionsdialog.cpp` 381 / `.h` 74 | Settings (audio, video, input, etc.) | `QSettings` / game config, font/resource choices |
| **SkillBookDialog** | `skill_book_dialog/SkillBookDialog.cpp` 78 / `.h` 27 | Skill book / learned skills | `skillDefs()`, `Character::skillLevels` |
| **VictoryDialog** | `victory_dialog/VictoryDialog.cpp` 75 / `.h` 27 | Victory/end-state screen (+ optional New Game Plus) | Constructor title/paragraphs/`isFinalVictory`; frameless, stay-on-top, fade-in |
| **AutomapDialog** | `automap/automap_dialog.cpp` 262 / `.h` ~40 | Automap view (marker, facing, legend, position toggle) | Local `MapViewWidget` + mock position until wired to dungeon coords |

## Utility / meta dialogs

| Dialog | Files | Purpose | Data / notes |
|---|---|---|---|
| **AboutDialog** | `about_dialog/AboutDialog.cpp` 53 / `.h` 17 | About/credits/version | `ReleaseInfo`, fixed layout, OK button |
| **UpdateDialog** | `update/UpdateDialog.cpp` 203 / `.h` 47 | Update progress/result | `UpdateManager` |
| **Tutorial / Helplesson** | `helplesson/helplesson.cpp` 828 / `.h` 36; `tutorial/Tutorial.cpp` 158 / `.h` 72 | Help/tutorial overlay and engine | tutorial steps/state |
| **MessageWindow** | `message_window/MessageWindow.cpp` 38 / `.h` 29 | Transient message/toast | transient, non-modal |
| **LoadingScreen** | `loadingscreen/LoadingScreen.cpp` 120 / `.h` 41 | Startup loading screen | startup, resource/audio loading |
| **MordorStatistics** | `mordorstatistics/mordorstatistics.cpp` 80 / `.h` 26 | Statistics display | play time / session stats |

---

## Cross-dialog conventions

1. **No authoritative state in a dialog.** They read/write `gameStateManager` and
   the model classes; never mirror game state into a dialog member except short-lived
   UI selection (e.g. the guilds `"* "` mark).
2. **Modal vs. non-modal.** Content dialogs use `exec()` (modal, blocks); toasts
   (`MessageWindow`) and the loading screen are non-modal/transient.
3. **Feedback loops.** User action → validate → mutate via manager/character →
   `QMessageBox` confirmation or disable the controlling control.
4. **Refresh on selection.** List/detail pairs (`itemSelectionChanged`) re-query the
   detail pane from the authoritative source each time, so there is one source of truth.
5. **Guards.** Selection-required, insufficient-gold, barred-by-alignment, and
   stat-requirement failures are common validation shapes; each dialog warns and
   logs via the appropriate manager API.
6. **Asset keys.** Icons come from `GameResources` keys / `ResourceManifest`; keep
   the key lists in sync or controls render blank.

---

## Where to go deeper

- **Per-dialog deep dives (all of them):** [`docs/dialogs/README.md`](../dialogs/README.md) —
  one doc per dialog (state, widget tree, method table, data flow, signals, edge cases,
  integration). Start here for anything dialog-specific.
- Guilds (most intricate business logic): `docs/GUILDS_DIALOG.md`.
- Core state/character: `docs/modules/core.md`.
- Combat resolution: `docs/modules/combat.md`.
- Items/skills/spells: `docs/modules/data.md`.
- Big screens (city/menu/dungeon): `docs/modules/system.md`.