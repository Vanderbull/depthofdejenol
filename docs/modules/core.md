# Core Module (`src/core`)

The heart of the game. This module owns the **singleton `gameStateManager`** (all
mutable game state), the **`Character`/`Party`** data model, loading of external
data (Lua, JSON, CSV), save/load persistence, and the progression / world-rules
helpers. Most other modules call into `gameStateManager` rather than storing their
own authoritative state.

> File sizes: `gameStateManager.cpp` is 2308 lines and `character.cpp` is 900 — the
> two biggest sources in the repo. Treat them as the reference implementations.

---

## 1. `gameStateManager` — the singleton orchestrator

`src/core/gameStateManager.h` / `.cpp`

A `QObject` singleton (`instance()`), non-copyable, with a private constructor. It
owns every piece of live game state and exposes a large, flat accessor/query API.
Signals: `gameValueChanged(key, value)`, `fontChanged()`, `systemMessage(sender,
message)`, and `saveLoadRefused(saveName, reason)`.

### 1.1 Core responsibilities

| Area | Key API |
|---|---|
| **Game mode / location** | `setGameMode`, `enterLocation`, `currentMode()`, `currentCityLocation()` |
| **Party** | `getPartyMembers()`, `getParty()`, `getPartyMember(i)`, `getCurrentCharacter()`, `getCurrentCharacterIndex()` / `setCurrentCharacterIndex` |
| **Gold** | `getGold(i)`, `addGold`, `setGold`, `getPartyGold`, `addPartyGold`, `spendPartyGold` |
| **Inventory / items** | `addItemToInventory`, `removeItemFromInventory`, `equipItem`, `unequipItem`, `useConsumable`, `identifyItem`, `uncurseItem`, `incrementStock`, `decrementStock`, bank access |
| **XP / levels** | `addExperienceToParty`, `addExperienceToCharacter`, `addCharacterExperience`, `getMonsterXpReward` |
| **Data (MDATA)** | `loadGameData/SpellData/ItemData/MonsterData/GeneralStoreData(...)` and `gameData()`, `spellData()`, `itemData()`, `monsterData()`, `getGame(i)`, `getSpell(i)`, etc. |
| **Generic key/value state** | `setGameValue` / `getGameValue` (backed by `m_gameStateData`), plus typed helpers `isInCity`, `setInCity`, `getIsAlive`, `setIsAlive`, mana helpers |
| **Status effects** | `setGlobalStatus`/`hasGlobalStatus` (`status_<key>`), `setCharacterStatus`/`hasCharacterStatus`, `setStatus`/`hasStatus`, `clearAllStatuses`, plus convenience poison/blinded/fire/isAlive |
| **Guild / log** | `logGuildAction`, `CurrentCharacterGuild` via `get/setGameValue` |
| **Dungeon depth** | `setDungeonLevel` (updates the live `DeepestFloor` the quest chain reads) |
| **Aging / progression** | `incrementPartyAge`, `processAgingConsequences`, `getMaxAgeForRace`, `isCharacterPastMaxAge`, `getRaceAgeLimits` |
| **NG+** | `getNgPlusLevel`/`setNgPlusLevel`, `startNewGamePlus` |
| **Save / load** | `saveFullGameState`, `loadFullGameState` (emits `saveLoadRefused` on newer-version saves), `saveCharacterToFile`, `loadCharacterFromFile`, `savePartyToFile`, `loadPartyFromFile`, `addCharacterFromFile`, autosave (`startAutosave`/`stopAutosave`/`handleAutosave`) |
| **Play time** | `startPlayTime`/`stopPlayTime`, `playTimeMs`, `playTimeSeconds`, `partyPlayTimeSeconds` |
| **Scripting (Lua)** | `loadLuaScript`, `getLuaString`, static `sandboxLua(L)` that strips `io`, `package`, `debug`, `dofile`/`loadfile`/`require`, and unsafe `os.*` |
| **Fonts / rendering** | `loadFontSprite`, `drawCustomText`, `setProportionalFont`, `setFixedFont` (delegates to `fontManager`) |
| **Races** | `getAvailableRaces`, `getRaceMin/Max/Start`, `isAlignmentAllowed`, `isGuildAllowed`, `loadRaceDefinitions`, `getStatsForRace` |
| **Misc** | `addItemToCharacter`, `setCharacterInventory`, `setBankInventory`, `addPlacedItem`, `performSanityCheck`, `printAllGameState`, `areResourcesLoaded`, `getCraftingRecipeResult`, `refreshUI` |

### 1.2 State storage model

- **`m_gameStateData` (`QVariantMap`)** — the generic "everything else" bag. All
  `setGameValue`/`getGameValue` traffic goes here. Many features add their own keys
  (`CurrentCharacterGuild`, `CurrentCharacterAlignment`, `CurrentCharacterStrength`,
  `CurrentCharacterExperience`, `inCity`, `isAlive`, `NGPlusLevel`, `DeepestFloor`,
  `status_<key>`, …). This is the fastest thing to extend but the least type-safe;
  prefer the typed helpers where they exist.
- **Typed members** — `QList<QVariantMap> m_gameData / m_spellData / m_itemData /
  m_monsterData / m_characterData / m_guildmastersData / m_automapData /
  m_guildlogsData / m_dungeonstuffData / m_dungeonlayoutData / m_existingpartiesData /
  m_libraryentriesData / m_hallofrecordsData / m_confinementcreaturesData` hold the
  loaded MDATA tables. `m_confinementStock` is a `QMap<QString,int>` stock count.
- **`m_raceDefinitions`** — `QVector<GameConstants::RaceStats>` (race/min/max/start
  per stat + good/neutral/evil + guild eligibility).
- **Party** — a `PartyManager* m_partyManager` plus `m_currentCharacterIndex`; the
  party is `QList<Character>` (see §2).
- **Timing** — `QElapsedTimer m_playTimeTimer` + `m_playTimeAccumulatedMs` for
  play-time tracking.
- **Network** — `QTcpSocket* m_clientSocket`, `m_tickCounter`, `m_L` (Lua state),
  `m_luaTimer` (script tick), `m_autosaveTimer`.

### 1.2.1 Save/load

`saveFullGameState` packs the live party/location (`packStateForSaving`) into
`m_gameStateData` and serialises; `loadFullGameState` unmarshals and pushes back
(`unpackStateAfterLoading`). Refusals (save newer than build) surface through the
`saveLoadRefused(signal)` so the UI can explain, not crash. `savegameVersion.cpp`
holds the version-compatibility logic. Character and party files are separate,
smaller save artefacts (`saveCharacterToFile`, `savePartyToFile`, …).

### 1.2.2 Data loading

- `loadLuaScript` / `loadLuaTable` / `luaToVariant` — Lua data is converted
  recursively into `QVariant`. `sandboxLua` is applied once after `luaL_openlibs`.
- `loadRawJsonWithWrapper`, `loadCSVData` — JSON-with-wrapper and CSV importers
  used by the MDATA loaders.
- `loadGameData` and friends parse their file into the matching `m_*Data` list;
  `getGame(i)`/`getSpell(i)`/`getItem(i)`/`getMonster(i)` are range-checked
  accessors that return an empty map on out-of-range.

### 1.2.3 Item / inventory operations

Equip/unequip, consumable use, identification, and uncursing are implemented as
**operations that take a `reason` out-param and return `bool`** (e.g.
`equipItem`, `useConsumable`). Cursed equipped items cannot be dropped; these guards
live in the manager/character layer. `Character::isConsumable` defines which item
types (potions/scrolls/tomes) are usable.

---

## 2. `Character` / `Party` — `src/character.h` / `character.cpp`

A `Character` is a self-contained record with a rich set of computed/derived
behaviour. It bundles:

- **Identity & growth**: `name`, `race`, `age` (default 18), `level`, `experience`,
  `hp`/`maxHp`, `gold`, `playTimeSeconds`.
- **Stats**: `strength/intelligence/wisdom/constitution/charisma/dexterity`
  (base), `statPoints` (unspented, slice 3.4), and derived
  `effective*()` = base + equipment modifiers.
- **Skills (v6.1.0, slices 6.1a–6.1h)**: `skillPoints`, `skillLevels`
  (name→level), `addSkillPoints/learnSkill/skillLevel`; `schoolProficiency` and
  per-level `spellSlots` (slice 6.1d); companion skills `m_companionSkills[5]`
  (`commandCompanion`, `trainCompanion`, …).
- **Resources**: `mana/maxMana`, `hunger/maxHunger` (0 = starving, `isStarving`,
  `isHungerLow`, `HUNGER_LOW_PERCENT`, `consumeHunger`/`restoreHunger`, `eatFood`,
  `isFood`/`foodIndices`/`hasFood`; `FOOD_TYPE = 35` deliberately not 22).
- **Lifecycle (v5.3.0, slice 5.2)**: `spouse`, `children`, `isEligibleForMarriage`,
  `marry`, `addChild`, `canRetire` (age ≥ 70), `inheritFrom` (stats = max of current
  and half ancestor, gold +10%), `setDead`, `resurrect`, `addStatus`/`removeStatus`.
- **Guild progression**: `guildLevels` (name→level), `guildExperience`,
  `guildLevel/joinGuild/incrementGuildLevel/totalGuildLevels/guildXpToNextLevel/
  addGuildExperience`.
- **Inventory**: `inventory` (41), `bankInventory` (41), `equipped` (12 slots by
  `ItemSlot`), `equipItem`/`unequipItem`.
- **Binary-compat record**: a large set of `Mxxxx` int16/float/int64 fields that
  mirror the original MTypes.h layout (stats arrays, 41-slot inventory/bank, 36
  equipped shorts, 16 `GuildStatus`, 5 `Companion`, kills/deaths/playtime counters,
  resistances, etc.), retained so saves remain compatible. The runtime fields are
  the authoritative ones for game logic; the `Mxxxx` block is the on-disk/binary
  representation.
- **Serialization**: `toMap()` / `loadFromMap()` (runtime fields only).

`Party` is `{ QList<Character> members; int sharedGold; }` with `toMap`/
`loadFromMap`.

### 2.1 Stat & equip rules

- `spendStatPoint(stat, cap)` refuses when the pool is empty, the stat is unknown,
  or the stat is at its cap (`raceCapForStat` for the race limit).
- `effectiveStat(name)` = base + equipped mods; `baseStat(name)` = base only (so
  spending raises base, not the equipment bonus).
- `equipItem`/`unequipItem` validate the slot/type and report failures via `reason`.

### 2.2 Status flags

`GameConstants::EntityStatus` provides `Poisoned/Blinded/OnFire/Dead/Snared/…`; the
`StatusFlag` namespace aliases them into one bitmask so a character's single
`statusFlags` cannot collide (see `character.h` tail comment).

---

## 3. Data definitions & constants

### `GameConstants.h` (`src/core/GameConstants.h`)
Namespaces/enums/constants shared everywhere: stat names (`STAT_NAMES`), alignment
names, guild names (`GUILD_NAMES`, 11), guild masters, entity status flags, race
stat structs (`RaceStat`/`RaceStats`, start/min/max, good/neutral/evil, guild
eligibility), `AS_Allowed`/`AS_NotAllowed`, game modes, city locations, item/status
bit flags. This is the single source of truth for cross-module names.

### `race_data/RaceData.cpp/.h`
Thin loaders: `loadRaceData()` → `QVector<RaceStats>`, `loadGuildData()` → guild
names. Populates the race/stat/alignment tables used by the manager and creation.

### `LevelTable` / `AgingRules` / `Endgame` / `MonsterBalance` / `BossEncounter`
- **LevelTable** — XP/level curve and level-gated data.
- **AgingRules** — per-race aging consequences and max ages (backed by
  `getRaceAgeLimits`).
- **Endgame** — endgame progression/flags.
- **MonsterBalance** — monster stat scaling by dungeon floor (1.0 at floor 1) and
  NG+.
- **BossEncounter** — boss definitions/behaviour.

### `GoldSinks`
`guildLevelCost(guild, level)` — the gold cost curve for guild advancement (used by
`GuildsDialog::on_makeLevelButton_clicked`).

### `AlignmentSystem`
`alignmentFromName`, `canJoinGuild`, `barredGuilds` — the good/evil guild gates
used by the visit and make-level flows.

### `QuestChain` / `QuestChainDriver` / `AchievementSystem` / `DeathRecovery` / `ResolutionScaler` / `Arena`
- **QuestChain** (+Driver) — the quest chain model and driver; reads live
  `DeepestFloor` set by `setDungeonLevel`.
- **AchievementSystem** — unlock tracking.
- **DeathRecovery** — post-wipe recovery flow (used with `CombatDeathHandler`).
- **ResolutionScaler** — UI scaling.
- **Arena** — arena/boss encounter plumbing.

### `ReleaseInfo` / `savegameVersion` / `ResourceManifest` / `DungeonThemes` / `AbyssThemes`
- **ReleaseInfo** — version/release-date metadata.
- **savegameVersion** — save-format compatibility.
- **ResourceManifest** — loads `resources/manifest.json`, tracks critical/failed
  resources.
- **DungeonThemes / AbyssThemes** — thematic definitions for dungeon visuals.

### `game_resources` / `ResourceManifest` / `audioManager` / `SoundEffects`
- **game_resources.h** — static `GameResources::getPixmap(key)` lazy image cache
  (~40 keys mapping to `resources/images/*.png`; missing files logged). Note the
  key list includes the city-dialog button icons (`tavern`, `library`,
  `quest_board`, `character_sheet`, `bestiary`, `journal`, `npc`, …).
- **ResourceManifest** — manifest-driven resource presence/loading.
- **audioManager** / **SoundEffects** — music/SFX playback helpers.

### Persistence helpers
`GameResources`, `fontManager`, `ResourceManifest`, and the save-version logic
together let the game detect missing assets and incompatible saves instead of
crashing silently.

---

## 4. Data flow (core)

```
external files (Lua / JSON / CSV)
        │ loadGameData/SpellData/ItemData/MonsterData/… / loadLuaScript
        ▼
gameStateManager  ── m_*Data tables, m_gameStateData, m_raceDefinitions
   │                    │
   │ getPartyMember/…    │ setGameValue / setCharacterStatus …
   ▼                    ▼
Character / Party   generic key/value state, statuses, gold, inventory
   │                    │
   ▼                    ▼
UI dialogs / combat  (read queries, issue operations with reason out-params)
        │
        ▼
saveFullGameState / saveCharacterToFile  (packStateForSaving → serialise)
```

**Rule of thumb:** the manager is the single writer for shared state; `Character`
owns its own fields; UI and combat query and mutate through the manager/character
APIs, not by reaching into each other's internals.

---

## 5. Invariants & gotchas

1. `gameStateManager` is a singleton and non-copyable — always go through
   `instance()`; do not construct.
2. `getGame/getSpell/getItem/getMonster` return empty maps on out-of-range — check.
3. `setDungeonLevel` must drive `DeepestFloor` live; quest logic reads it there.
4. `sandboxLua` strips dangerous libs; do not add them back for game scripts.
5. Save incompatibilities are reported via `saveLoadRefused`, not exceptions.
6. The `Mxxxx` binary fields mirror the original format — do not reorder/remove
   without bumping the save version.
7. `Character::FOOD_TYPE = 35` (not 22) is the corrected food type; keep it.
8. Status bits live in one `statusFlags` namespace to avoid collisions.