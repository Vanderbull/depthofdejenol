# Character ECS (additive slice)

Status: **core + bridge wired for central party/tavern/dungeon/spell/level/status/save paths; `Party` remains persistence/projection; remaining direct-write audit.**

This slice adds a dedicated ECS for party characters and wires the runtime
bridges into the central paths without replacing the `Party`/`Character`
aggregate or changing the save schema yet. It provides stable entity IDs,
sparse components, per-entity isolation, seed/apply helpers, and a versioned
DTO for the next save/slice.

The ECS owns the runtime core fields it models: identity name, health,
status/defense/buffs, and progression. `Party` is the persistence/projection
snapshot; `PartyManager` load seeds the ECS, add/resurrect paths ensure the
entity and mirror it back, removal/NG+ reseeds from the refreshed Party, and
`packStateForSaving` applies the ECS back into Party before serialization.
Central gameplay writers (PartyManager level/status, GSM XP/mana/aging/add/resurrect/
remove, dungeon damage/rest/combat sync, spell heal, tavern rest/cure) call the
ECS bridge after mutating the Party mirror. Direct writes to Party/Character
outside those paths must use the bridge or will diverge.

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
  next ID) for the next save/slice.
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

## Remaining wiring slice (not done here)

1. Audit every remaining direct write/read of the ECS-owned fields outside the
   central paths (including `updatePartyMemberHP`, `setCharacterStatus`,
   `Character::addStatus/removeStatus`, and combat participant/companion
   bridges); move them to the ECS bridge or an explicit Party projection hook.
2. Add parity tests for PartyManager/GSM level/status/XP/mana/add/remove/load
   and a save/load round-trip through the real save path.
3. Decide whether the ECS DTO is embedded in the game save or kept derived from
   Party; update save migration/schema docs and UI call sites.
4. Update `docs/ECS.md`/TODO once the remaining audit is closed.