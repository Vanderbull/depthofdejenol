# Data Module (`items`, `skill`, `spell_casting`, `race_data`, `automap`, `event`)

Data-driven subsystems. Everything here is parsed once from external files and
served through typed, lookup-based APIs — consumers should prefer the typed
accessors over searching `QVariantMap` by name.

```
items/           ItemDatabase (MDATA3) + ItemProgression
skill/           SkillDatabase (skills, crafting, companion skills)
spell_casting/   SpellBook (spells.json) + SpellMechanics + casting dialog
race_data/       RaceData / loadGuildData
automap/         minimap / automap rendering
event/           EventManager (JSON events + triggers)
```

---

## 1. Items — `items/ItemDatabase` + `ItemProgression`

`ItemDatabase.h` / `.cpp` (324 lines)

- `ItemSlot::Slot` — `NotEquippable (-1)`, `MainHand`, `OffHand`, `Head`, `Hands`,
  `Body`, `Cloak`, `Wrist`, `Waist`, `Feet`, `Ring`, `Neck`, `Count`; `name(slot)`.
- `ItemDef` — one MDATA3 row mirroring the CSV columns: `id`, `name`, `att/def`,
  `price`, `floor`, `rarity`, `abilities`, `swings`, `specialType`, `spellIndex`,
  `spellID`, `charges`, `guilds` (bitmask), `levelScale`, `damageMod`,
  `alignmentFlags`, `nHands`, `type`, `resistanceFlags`, the six requirement/mod
  stat pairs (`strReq…dexReq`, `strMod…dexMod`), `cursed`, `spellLvl`,
  `classRestricted`, plus derived `slot()`, `equippable()`, `typeName()`,
  `requirementFor(statName)`, `modifierFor(statName)`.
- `ItemDatabase` — singleton; `loadFromCsv(path)` (replaces all items; returns
  false without touching state if the file is empty/unreadable), `isLoaded`,
  `count`, `all()`, `byId(id)`/`byName(name)` (nullptr if missing),
  `toVariantMap(item)` (flat UI view with `typeName`/`slot` added). Internals:
  `QList<ItemDef>` plus `QHash<int,int>` and `QHash<QString,int>` index maps for
  O(1) lookup.

`ItemProgression.h`/.cpp — item progression rules (how items scale/unlock by level
or depth); consumed by character/item logic.

### Where it is used
- `Character::FOOD_TYPE = 35`, `isConsumable`, `equipItem`/`unequipItem`, `useConsumable`
  all reference item types/slots. `HeldItem` carries a cached display `name` and
  `identified` flag resolved from `ItemDatabase`.
- The inventory/shop/general-store dialogs query items through the database.

---

## 2. Skill — `skill/SkillDatabase`

`SkillDatabase.h` / `.cpp` (152 lines)

Static definitions (not loaded from disk in the same way as items/spells):

- `SkillDef { name, description, cost, prerequisite, type, icon }` — `cost` = skill
  points per level, `prerequisite` = must-learn-first skill.
- `craftingRecipes()` → `QVector<CraftingRecipe>` — `{ itemName, skill,
  levelRequirement, ingredients, successRate }`.
- `companionSkills()` → `QVector<CompanionSkill>` — `{ name, description, level,
  cost, type, xpRequired }` (Guard/Attack/Heal/Fetch/Follow).
- `skillDefs()` → `QVector<SkillDef>`.

Driven by `Character::skillLevels` / `learnSkill` / `addSkillPoints` and consumed by
combat (`skillMod`) and the companion system.

---

## 3. Spell casting — `spell_casting/`

- `SpellBook.h`/.cpp (163) — loads `data/spells.json` into `SpellDef { name,
  category, mana, baseLevel, guilds, requiredStats, isCombatSpell, damage
  ("min-max"), description }`. `spellsFor(Character)` returns spells the character
  qualifies for (guild level ≥ baseLevel, member of a teaching guild, all required
  stats met); `newlyLearned(c, guild, newGuildLevel)` after a level-up;
  `canCast(c, name)`; `byName`.
- `SpellMechanics.h`/.cpp (120) — school-aware differentiation:
  `schoolFor(category)`, `schoolName`, fire (AoE targets + per-target bonus),
  cold (slow turns + speed %), lightning (chain targets + falloff), mind (stun
  turns + confuse chance), plus `isAoe`, `isCrowdControl`,
  `mechanicDescription`, `spellsInSchool`. `CombatActions::applySpellDamageBySchool`
  and `castSpellBySchool` use this so spells resolve by school, not just damage.
- `SpellCastingDialog.cpp` ⚡568 / `.h` 93 — the UI: picks a target/spell, checks
  mana and requirements, calls into `SpellBook`/`SpellMechanics` and applies damage
  via the combat layer (or the dialog when not in combat).

`CombatActions::castSpellAdvanced/applySpellDamageBySchool/castSpellBySchool` are the
entry points that bind `SpellBook` + `SpellMechanics` into the combat resolution.

---

## 4. Race data — `race_data/RaceData`

`RaceData.h` / `.cpp` (57) — thin loaders: `loadRaceData()` →
`QVector<RaceStats>`, `loadGuildData()` → guild names. Types are aliases of
`GameConstants::RaceStat/RaceStats/AlignmentStatus` and `AS_Allowed/AS_NotAllowed`.
Feeds `gameStateManager::loadRaceDefinitions` and character creation
(`getRaceMin/Max/Start`, `isAlignmentAllowed`, `isGuildAllowed`).

---

## 5. Automap — `automap/automap_dialog`

`automap_dialog.cpp` (262) / `.h` (76) — the minimap/automap view:
grid/legend rendering, player position, explored/fog handling, and the legend
overlays. (`automap_dialog_old.h` is a legacy header kept for reference.)

`traps_calculations.h` (47) — trap placement/disarm arithmetic helpers used by the
dungeon and `CombatActions::disarmTrap`.

---

## 6. Events — `event/EventManager`

`EventManager.h` / `.cpp` (71) — `GameEvent { id, type (Dungeon/Town/Character),
description, trigger, effect, resolved, extraData }`, `Q_DECLARE_METATYPE` so it
can ride queued signals. `loadEvents(file)`, `update(trigger, context)` scans
events whose trigger matches and marks them resolved, emitting `eventTriggered`;
`currentEvents()` returns the active set. A simple, declarative world-event engine
backed by JSON.

---

## 7. Resource loading (supporting the data layer)

- `core/game_resources.h` — `GameResources::getPixmap(key)` lazy image cache
  (~40 keys → `resources/images/*.png`, logs missing keys). Keys include city
  button icons (`tavern`, `library`, `quest_board`, `character_sheet`,
  `bestiary`, `journal`, `npc`, …).
- `core/ResourceManifest.h` — loads `resources/manifest.json`; `hasResource`,
  `resourcePath`, `loadResource`, `criticalResources`, `failedResources`, `filePathType`.
- `core/audioManager` / `core/SoundEffects` — music/SFX helpers (see also the
  audio work: theme/city loops and SFX).

---

## Data flow (data module)

```
MDATA3.csv ──► ItemDatabase.loadFromCsv ──► ItemDef rows + id/name indexes
spells.json ──► SpellBook.load ──► SpellDef list
races/gold/… ──► loadRaceData / loadGuildData ──► GameConstants structures
events.json ──► EventManager.loadEvents ──► GameEvent list
manifest.json ──► ResourceManifest.load ──► resource index
```

**Rules**
1. Parse once, serve typed lookups. Don't re-scan `QVariantMap` by name when a
   typed accessor exists.
2. `ItemDatabase::byId/byName` return nullptr when missing — check before use.
3. `loadFromCsv` is atomic (replaces only on success).
4. Spell/hobby/skill definitions are static; spells are the only JSON-driven list.