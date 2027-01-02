# Character ECS (additive slice)

Status: **core + bridge wired for central party/tavern/dungeon/spell/level/status/save paths; PartyEcs owns party membership/active with stable entity links; `Party` remains persistence/projection. Direct-write audit closed; parity/save-load tests pass (`test_character_ecs_parity`, `test_party_ecs`); ECS DTO decision recorded (derived from `Party`, not embedded).**

This slice adds a dedicated ECS for party characters and wires the runtime
bridges into the central paths without replacing the `Party`/`Character`
aggregate or changing the save schema yet. It provides stable entity IDs,
sparse components, per-entity isolation, seed/apply helpers, and a versioned
DTO for the next save/slice.

The ECS owns the runtime core fields it models: identity name, health,
status/defense/buffs, and progression. `Party` is the persistence/projection
snapshot; `PartyManager` load seeds `PartyEcs`/`CharacterEcs`, add/resurrect
paths add through `PartyEcs`, removal/NG+ reseeds from the refreshed Party, and
`packStateForSaving` applies the ECS back into Party before serialization.
`PartyEcs` owns the party roster/active index and stable member entity links;
`CharacterEcs` owns the modeled member core. `PartyInfoDialog` leave and bank/dungeon
active switching use the party ECS-backed central paths. Direct gameplay writers
(PartyManager level/status, GSM XP/mana/aging/add/resurrect/remove, dungeon
damage/rest/combat sync, spell heal, tavern rest/cure) call the ECS bridge after
mutating the Party mirror. All current party/ECS-owned direct writes are synced;
companions/combat participants are out of ECS scope (see below).

## Components

| Component | Fields |
|---|---|
| `CharacterIdentityComponent` | `partyIndex`, `name` |
| `CharacterHealthComponent` | `hp`, `maxHp`, `mana`, `maxMana`, `alive` |
| `CharacterStatusComponent` | `statusFlags`, `defending`, `buffAttack`, `buffDefense` |
| `CharacterProgressionComponent` | `level`, `experience`, `statPoints`, `skillPoints` |

One entity per party member. Entity IDs are stable in a loaded/session ECS and
start at 1; party index is stored in the identity component and a
`partyIndex -> entityId` index.

## Bridge / ownership

- `seedFromParty(const Party&)` is a one-way migration/probe seed. It does not
  make the ECS authoritative on its own.
- `setPartyMember` / `setPartyHealth` / `setPartyStatus` /
  `setPartyProgression` / `setPartyName` write one ECS component and mirror it
  back into the Party snapshot; they are the bridge used by central gameplay
  writers.
- `applyToParty(Party&)` writes all runtime components back into a Party
  snapshot; it rejects a size mismatch. `packStateForSaving` applies the ECS
  before serialization; remove/NG+ reseeds from the refreshed Party.
- `toJson()`/`loadFromJson()` persist the ECS DTO (version 1, IDs, components,
  next ID). **Decision:** the DTO is not embedded in the game save; the Party
  map remains the save snapshot. `packStateForSaving` applies the ECS to Party,
  and loading seeds the ECS from Party. The DTO remains a probe/future path for
  a later ECS expansion; adding it to the save would be a schema/migration
  change, not part of this slice.
- `Party`/`Character` remains the save/progression source of truth for fields
  outside the ECS components. This slice mirrors runtime core fields only; the
  full `Character` binary layout, inventory, guild memberships, skills beyond
  the component, and other data stay in `Character`.

## Probe

`tools/test_character_ecs.cpp` verifies:

- seeding every party member and stable ID/index mapping;
- per-entity isolation (mutating one entity leaves others unchanged);
- component write-back into a Party and rejection of a size mismatch;
- JSON DTO round-trip and re-apply parity;
- `setPartyMember`/health/status/progression/name bridges writing ECS and
  Party mirror, including partial-field updates.

Run from repo root:

```sh
g++ -std=c++20 -fPIC $(pkg-config --cflags Qt6Core) -I. -Isrc \
  tools/test_character_ecs.cpp src/ecs/CharacterEcs.cpp src/core/Logger.cpp \
  $(pkg-config --cflags --libs Qt6Core) -o /tmp/character_ecs_probe
/tmp/character_ecs_probe
```

## Audit / parity / persistence decision (done)

- `updatePartyMemberHP`: no callers; repointed to the live Party and ECS
  (`hp = newHP`, `setPartyMember`, refresh `m_gameStateData["Party"]`) so the
  map and runtime cannot diverge if it is ever called.
- `setCharacterStatus`: now writes the ECS/statusFlags and mirrors back into
  Party, and updates the legacy `Character::status` mirror. The tavern cure's
  `removeStatus` + `setCharacterStatus(false)` path stays idempotent.
- `setCharacterPoisoned`/`setCharacterBlinded`/`setCharacterOnFire`: now route
  the active Character through `setCharacterStatus` (ECS/statusFlags and legacy
  mirror) and keep the global `Character*` keys as mirrors.
- `Character::addStatus/removeStatus`: now update both `statusFlags` and the
  legacy `EntityStatuses` mirror; all in-repo callers are in paths that sync:
  DeathRecovery via DungeonDialog, Aging via GSM processAging, PartyManager,
  Tavern; `DungeonHandlers` poison/snare and the chest blackout now call
  `setPartyMember`/`seedParty` after the low-level writes.
- Combat/companion: combat participants are ephemeral snapshots; companions
  persist in game-state map keys (`CompanionHp`/`CompanionStatus`/etc.) and are
  not ECS entities. Party/ECS owns party characters; no companion/combat ECS
  bridge is created. Out of ECS scope until a separate companion-entity
  decision (if a companion entity is added, it needs its own ownership and
  bridges; combat participants should not become persistent ECS entities).
- Parity: `tools/test_character_ecs_parity.cpp` passes — PartyManager load,
  `addExperienceToCharacter` (level-up), `updateMemberStatus` (Dead), save map
  reload, and Party/ECS parity after each mutation.
- Persistence decision: the Party map is the game save snapshot; the ECS DTO is
  **not** embedded. `packStateForSaving` applies the ECS to Party before
  serialization; loading seeds the ECS from Party. No schema/migration change;
  the DTO remains probe/future-only for a later ECS expansion.

Run parity probe (after a qmake build; moc files from the build tree):

```sh
g++ -std=c++20 -fPIC $(pkg-config --cflags Qt6Widgets Qt6Multimedia) \
  -I. -Isrc -Isrc/core -Isrc/partymanager -Isrc/journal_dialog \
  -Isrc/spell_casting -Isrc/items -I3rdparty/lua \
  tools/test_character_ecs_parity.cpp \
  src/partymanager/PartyManager.cpp src/ecs/CharacterEcs.cpp \
  src/core/Logger.cpp src/core/LevelTable.cpp \
  src/spell_casting/SpellBook.cpp src/spell_casting/SpellMechanics.cpp \
  src/skill/SkillDatabase.cpp src/character.cpp src/items/ItemDatabase.cpp \
  build/moc/moc_PartyManager.cpp build/moc/moc_SoundEffects.cpp \
  build/moc/moc_audioManager.cpp \
  src/core/SoundEffects.cpp src/journal_dialog/JournalDialog.cpp \
  src/core/audioManager.cpp \
  $(pkg-config --cflags --libs Qt6Widgets Qt6Multimedia) \
  -ffunction-sections -fdata-sections -Wl,--gc-sections \
  -o /tmp/character_ecs_parity_probe
/tmp/character_ecs_parity_probe
```

Expected: `PASS character ECS parity/save-load`.

## Residual (out of ECS scope)

1. Companion/combat ECS scope: companions are a separate persistence domain;
   combat participants are ephemeral. If a companion entity is added later, it
   needs its own entity type/ownership and bridges; this slice intentionally
   leaves party/ECS-owned core and PartyEcs membership/active complete and does
   not convert companions or combat participants into ECS entities.
2. A future ECS expansion beyond the Party core fields (inventory, guild
   memberships, skills beyond the component) would be a schema/migration
   decision; the current core, bridge audit, parity test, and save/load decision
   are complete.