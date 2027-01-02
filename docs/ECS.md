# ECS Architecture Review — Depths of Dejenol

> Status: analysis + additive wiring. `PartyEcs` now owns party membership/active
> with stable entity links; `CharacterEcs` core/bridges are wired into central
> party/tavern/dungeon/spell/level/status/save paths. `Party` remains the
> persistence/projection snapshot and save. Direct-write audit is closed for
> party/ECS-owned fields: `setCharacterStatus`/poison/blind/fire now update
> the ECS and the legacy `Character::status` mirror, `updatePartyMemberHP` is
> repointed to live Party/ECS, and poison/snare/blackout paths sync after the
> low-level status writes. `tools/test_character_ecs_parity.cpp` passes
> PartyManager/XP/status/save-load parity; `tools/test_party_ecs.cpp` passes
> membership/add/cap/active-fallback/remove/reload parity. The inventory/equipment
> slice is also wired: `EconomyEcs` owns an `EquipmentComponent`,
> `InventoryOps` holds the shared equip/unequip rules, and
> `tools/test_inventory_ecs.cpp` passes. `Party` remains the
> persistence/projection snapshot and save. The ECS DTO remains
> derived from `Party`, not embedded in the game save. Residual: companion/combat
> ECS scope is a separate domain (combat participants are ephemeral; companions
> persist in game-state map keys). See `docs/CHARACTER_ECS.md`,
> `docs/PARTY_ECS.md`, and `docs/engine/INVENTORY_ECS.md`.

## 1. Verdict

The repository does not have an ECS: there are no stable entity IDs, no component
storage, and no system scheduler. It has Qt/OOP aggregates plus one flat combat
list.

There are, however, three genuinely ECS-shaped seams:

1. **Combat state** — a flat participant list with queries over it.
2. **Combat actions and AI** — systems that accept an explicit actor instead of
   relying on ambient "current turn" state.
3. **Encounter spawning** — bestiary rows instantiated into combat participants.

The strongest justification for ECS here is not performance. A party of four and
small monster counts do not need cache-coherent SoA iteration. The justification is
that the same creature currently exists in two stores with no shared identity — the
floor knows a monster only as a name on a tile, while combat knows it as a full
participant with HP, statuses, and abilities — and that status effects are
represented in several overlapping ways.

## 2. What already has ECS shape

| Existing piece | Evidence | Why it maps |
|---|---|---|
| `CombatState` as an entity table | `QList<CombatParticipant>` plus initiative order (`src/combat/CombatState.h:213-223`); queries such as `livingPlayerIndices`, `livingMonsterIndices`, `reachablePlayerIndices` filter the flat list (`src/combat/CombatState.cpp:159-208`) | Registry plus query pattern. Entities are list slots; behavior asks questions of the list. |
| `CombatParticipant` as a component bag | One struct holds HP, ATT/DEF/SPEED/DEX, `statusFlags`, duration counters, monster abilities, skills, size/resistances (`src/combat/CombatState.h:17-93`) | This is "entity plus every component in one struct" — the thing ECS separates. It also mixes player-only and monster-only fields (`isPlayer`, `charIdx`, `canPoison`, `canBreathFire`). |
| Explicit-actor systems | `attackFor`, `defendFor`, and `castSpellBySchool(casterIdx, ...)` take an actor index instead of the current turn (`src/combat/CombatActions.h:61-62,114`) | Systems already accept explicit actors, which is what makes tick, AI, and replay drivers possible. |
| `MonsterAI` as behavior | Pure logic with no Qt dependency; `Decision` enum, `decide()`, `chooseTarget()`, `takeTurnFor()` (`src/combat/MonsterAI.h:32-44`) | AI decides intent; `CombatActions` resolves it. A clean behavior/seam split. |
| `MonsterGroup` as an overlay | Groups are a parallel list of member indices, not owner fields on each participant (`src/combat/CombatState.h:95-109`) | Essentially a relationship/component pattern already. |
| `EncounterBuilder` as archetype instancing | Bestiary/monster row → `CombatParticipant` (`src/combat/EncounterBuilder.cpp:45`), with a "TEMPORARY: one monster per spawn" note (`EncounterBuilder.h:12-14`) | Data-driven spawn logic; ECS archetypes formalize this without changing the contract. |
| `EventManager` as a hook | Trigger equality plus a `resolved` flag and an `eventTriggered` signal (`src/event/EventManager.cpp:56-66`) | Not a bus: no subscribers or dispatch. TODO.md:66 already tracks a future quest event bus. |

## 3. What blocks a direct ECS refactor

### 3.1 `Character` is the persistence and progression aggregate

`Character` contains runtime fields, every `MTypes.h` binary field, inventory lists,
fixed 41-slot arrays, guild maps, skills, and companions
(`src/character.h:79-389`). It also has a binary layout and
`toMap()`/`loadFromMap()` serialization.

ECS must not define the save schema. Keep `Character` as the profile/progression
aggregate; runtime entities should reference it through something like a
`PlayerLink(characterIndex)`. If runtime state diverges from the save shape, add a
snapshot DTO and a versioned migration — do not let component layout determine the
file format.

### 3.2 Floor entities are strings, and there are two stores

`m_monsterPositions` is a `QMap<QPair<int,int>, QString>` from tile to monster name
(`src/dungeon_dialog/DungeonDialog.cpp:697,1097`). `LevelSnapshot` stores chests,
treasure, dropped items, traps, doors, stairs, torches, and puzzle state as
tile-keyed maps/sets of names, booleans, and item-name lists
(`src/core/DungeonLevelState.h:21-57`).

There is no stable entity ID and no per-entity state in the world. Combat holds the
real instance only while combat is active. That produces the symptoms ECS would
fix: corpse and loot persistence, respawn counts, chest contents and locks, trap
firing, and companion ownership. `IDEA.md` describes corpses remaining where a
party fell and a rescue party retrieving them; TODO items C1–C5 cover companion
combat edge cases. These need one entity with `Position` + template + alive/dead +
contents + state.

### 3.3 Status effects exist in several representations

`CombatParticipant` has a `statusFlags` bitmask plus separate
`poison/blind/fire/confusion` duration counters, plus `slowAmount/slowDuration` and
`stunDuration` (`src/combat/CombatState.h:58-75`). `Character` also has
`statusFlags` (`src/character.h:147`). `statusFlags` has 32 references.

A small `StatusEffect` list would unify this. Derive the bitmask through one owner
for UI and save compatibility; do not keep the bitmask and the list as equally
authoritative.

### 3.4 Identity is index-based

`charIdx` appears 45 times, and party indices are used throughout. That is workable
for a fixed four-person party, but brittle once corpses, companions, and floor loot
need to outlive a combat or be referenced across systems. A stable `EntityId` helps;
it is not required for combat alone.

### 3.5 `gameStateManager` is a god object

`gameStateManager.cpp` is roughly 2,300 lines and owns party, world data, saves, Lua,
and UI notifications (`docs/CODE_DOCS.md`). `getParty()` merely delegates to
`PartyManager` (`src/core/gameStateManager.cpp:2197-2203`). ECS should live
underneath it, not replace it; persistence, Lua, and UI integration stay there.

## 4. Workload and fit

- **Turn-based.** Systems are driven by actions, turns, rounds, or the combat tick
  (`src/dungeon_dialog/DungeonDialog.cpp:2672` uses a ~2 s tick timer), not a per-frame
  loop.
- **Small, fixed party.** Up to four player characters. ECS's main performance
  argument — many entities with similar components — is weak here.
- **High content volume, low entity count.** Bestiary, item, skill, and race tables
  are large, but the number of live entities at once is modest. Content-driven
  instantiation and behavior composition are the real wins.
- **What ECS buys:** separable state, independent queries, data-driven spawns,
  deterministic testability, and behavior composition without class explosion.
- **What it costs:** a cross-cutting diff, a save/UI seam, and explicit ownership
  decisions. It does not buy meaningful frame-time improvement at this scale.

**Fit:** good for combat entities and floor interactables; not for the character
profile, progression, guilds, inventory, or UI dialogs. Keep those as aggregates or
services.

## 5. Ownership fork: floor versus combat

Resolve this before designing any sync layer. A sync layer without one owner drifts.

| Fact | Proposed owner | Notes |
|---|---|---|
| Monster presence on a floor tile | Floor | Spawned/despawned by floor systems. |
| Monster template/archetype | Floor | Or an archetype reference; not a copied stat block. |
| Combatant HP/status while in combat | Combat | Scoped combat entity, authoritative only during combat. |
| Death, corpse, and loot facts | Floor | Applied from combat events at a defined boundary. |
| Chest/trap/door/stairs state | Floor | Tile entity components. |
| Party member profile, gold, progression | `Character`/`Party` aggregate | Not an entity component. |

**Boundary rule:** encounter start creates a combat-scoped participant from the floor
entity; combat end emits death/loot events; the floor applies them and keeps or
removes the corpse. Floor leave/return requires combat to be ended, and unsynced
combat state is a bug. Each fact has one writer; the other store is a projection.

**Alternative:** one entity per monster with a `CombatActive` scope, where HP/status
live in the entity and are dormant outside combat. This has simpler ownership but
more refactoring. Consider it if the rescue/corpse flow later requires the floor to
authoritative combat state. Do not add a generic bidirectional sync; that is how
drift happens.

## 6. Proposed components and systems

Split by aspect, not by class. Do not split Warrior/Mage/Thief into components;
class or archetype becomes data or a discriminator component. Keep key-valued data
(skills by name, guild levels) in a component when the schema is sparse — ECS does
not require primitive arrays. Treat effective stats and status bitmasks as derived
or cached by one owner.

| Current | Component(s) | System (trigger → inputs → outputs/events → completion) |
|---|---|---|
| `CombatParticipant` | `Health`, `CombatStats`, `Skills`, `StatusEffects`, `MonsterAbilities`, `PlayerLink` | Action resolution: action/actor/target → damage/status changes/events → action resolved and targets updated. Status tick: round/tick → entity IDs → decremented durations, expired effects, events. Death/despawn: death event → entity → remove/mark, emit loot/corpse. |
| `MonsterGroup` | `GroupId`, `Attitude` | Turn order: round start → initiative inputs → explicit order. Aggression: tick → group IDs → attitude changes and free-strike events. |
| Floor tile → monster name | `Position`, `Template/Archetype`, `Alive` | Spawn: floor/encounter → definition/position → entity. Move: actor input → position → collision/occupancy checks. Despawn: death/leave → entity → remove. |
| Chest / loot / trap / door | `Contents`, `Locked`, `Opened`, `TrapType`, `State` | Open/trigger: input chest/tile → state check → contents released or damage/effect applied, plus events. |
| `EventManager` entries | Event record plus named subscribers | Dispatch: trigger/context → matching events → subscribers (death, reward, quest, UI). |

Status component sketch:

```cpp
struct StatusEffect {
    StatusType type;
    int remainingRounds;
    int sourceId;
    int magnitude;
};
// entity holds std::vector<StatusEffect>; one owner derives the bitmask for UI/save
```

Keep action resolution, status ticking, death/loot, and AI decision separate. AI
decides intent; a separate system resolves it. Make turn order explicit and test it;
ordering is gameplay, not an implementation detail. Avoid systems that read ambient
current-turn state or a global singleton — explicit actor arguments enable tick,
AI, and replay drivers.

## 7. Staged migration

Each stage is additive, has one seam, a rollback point, and a check that both the new
and unchanged paths work. Ask before removing any feature or header; callers may live
outside the module being read.

| Stage | Scope | Rollback | Check |
|---|---|---|---|
| 0 | Decide and document the ownership fork (floor vs combat) and the boundary rule. | N/A (docs only) | Boundary rule reviewed by someone who will implement it. |
| 1 | Additive `World`/`EntityId` and component storage in combat only. Keep `CombatParticipant` working as a builder/view. | Old path stays intact. | Build clean + isolated harness; new path and default path both pass. |
| 2 | `StatusEffects` component and status tick; derive the bitmask; migrate reads. | Keep bitmask writes until parity. | Expiry, stacking, unknown type, and unchanged-default behavior. |
| 3 | Death/loot system and event queue; wire `CombatDeathHandler`, `VictoryReward`, and the quest driver. | Revert stage 3 callers; keep storage. | Death produces exactly one loot/corpse event; no duplicate loot; default combat unchanged. |
| 4 | Floor entities, one feature at a time: chests/loot, then monsters, then traps/doors. Keep old maps as a fallback until parity. | Keep old map path per feature. | Parity tests for chest open, loot persistence, respawn counts, and trap firing. |
| 5 | Party membership/active and `CharacterEcs` core wired: `PartyEcs` roster/active + stable entity links, `PartyManager`/GSM central add/remove/active/resurrect, and save/load parity. Keep `Party` as the full-character save/projection. | Keep `Party` as-is. | Save/load, membership/add/remove/active, and Party/ECS parity probes. |
| 6 | Only then consider unifying combat and floor entities into one scope. | Revert to stage 5 model. | Same harness plus save/load and live playtest by the user. |

## 8. Non-goals and risks

- Do not ECS-ify `Character`, progression, or guilds in the same pass.
  `CharacterEcs` models the core and `PartyEcs` owns membership/active; the full
  `Character`/guild ECS remains a later slice. Carried/equipped inventory is now
  ECS-ified in `EconomyEcs` with `Party`/`Character` projections and shared
  `InventoryOps` rules; see `docs/engine/INVENTORY_ECS.md`. Companions/combat
  participants stay out of ECS scope.
- Do not add a heavy framework for four party members. A hand-rolled registry of
  roughly 200 lines, or reusing the existing flat-list pattern, is enough. Framework
  choice is secondary to ownership clarity.
- Do not build a per-frame loop for a turn-based game.
- Do not let UI widgets read component storage. Keep a presenter or the existing
  `gameValueChanged` notification path.
- Do not let component layout define save formats. Keep explicit DTOs and a versioned
  migration if runtime state diverges.
- This is a shipping game with frequent small slices; a big-bang rewrite is not
  appropriate. Additive stages with parity checks keep rollback possible.

## 9. Verification

- Build clean: `make clean && qmake6 blacklands.pro && make -j$(nproc)`, expecting
  zero new warnings.
- Use the isolated pure-logic harness described in `docs/VERIFICATION_HARNESS.md`:
  no GUI, no game loop, no autosave. Pin deterministic seeds. Test the new branch and
  the unchanged default.
- `make check` runs static guard scripts only; it is not behavioral proof.
- Do not run the game unless asked.
- **This document is static analysis.** Nothing has been built or exercised. Claims
  about current behavior are backed by file/line references above; runtime behavior,
  saves, and UI integration remain unverified until a stage is implemented and tested.
