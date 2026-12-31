# Monster Spawning ECS

Status: first slice is implemented and wired. `MonsterSpawnEcs` owns the floor
monster authority; `FloorMonsters` is a projection/migration input and the
combat encounter still reads that projection.

## Why

The current floor model has no stable identity:

- `FloorMonsters` is a `QMap<TilePos, QString>` from tile to template name
  (`src/core/FloorMonsters.h`, `DungeonDialog.h:431`).
- `EncounterBuilder` builds combat participants from bestiary rows and is
  explicitly one monster per spawn (`EncounterBuilder.h:12-14`, `.cpp:132`).
- Death removes a tile by name (`removeOneNamed`), and movement moves names
  between tiles. Duplicate names or multiple instances make that ambiguous.
- `EntityLinksBridge` projects floor monsters into stable composite IDs, but the
  source table remains authoritative and does not drive systems.

The ECS gives each floor monster a stable ID and explicit components/systems, so
spawn, move, despawn, and respawn are deterministic operations with one owner.

## Target ownership

- `MonsterSpawnEcs` owns floor monster entities: stable ID, position, template,
  variant, origin, liveness.
- Combat participants remain scoped combat entities; their HP/status are not
  floor components.
- `Character`/party/progression remain aggregates, not ECS entities.
- `LevelSnapshot.monsterPositions` / `FloorMonsters` are migration input and a
  projection during the transition; the ECS becomes the sole floor-monster
  authority after the wiring slice.

## Components

| Component | Purpose |
|---|---|
| `MonsterEntityId` (stable `quint64`) | Identity across movement, death, save/load. |
| `Position` (`QPoint`) | Floor tile; one monster per tile. |
| `MonsterTemplate` (name + variant) | Bestiary lookup/display; variant handles duplicate instances. |
| `Origin` (Wandering/Lair/Boss/Respawn/Unknown) | Respawn/debug/audit metadata. |
| `Alive` | Liveness; current slice despawns on death so corpses/loot stay separate. |

Combat data is not copied into the floor entity. The combat system creates a
participant from the template and gives it its own HP/status; death returns an
event that despawns the floor entity (or creates a corpse/loot entity later).

## Systems

- `spawnWandering`: caller supplies legal candidate tiles and a weighted pool;
  roll chance, pick a free tile, pick a template, spawn `Wandering`.
- `spawnLairs`: caller supplies room/floor candidates; spawn up to `lairCount`
  free tiles with `Lair` origin.
- `spawnBoss`: spawn a boss at a fixed tile, replacing an occupant.
- `respawn`: target = `originalMonsterCount * respawnFraction`; place the
  deficit on caller-supplied free tiles with `Respawn` origin.
- `move`: atomic move with occupancy check; stable ID preserved.
- `despawn`: remove entity and tile index.
- `toJson`/`loadFromJson`: versioned DTO; `migrateFromMap` for the old
  tile -> name snapshot.

The caller supplies legal tiles and the expanded weighted pool. The ECS does
not know walls, water, pits, stairs, treasure, or the bestiary; those remain
floor/content inputs. This keeps spawn rules testable and avoids a second
source of truth for geometry.

## Current behavior

- Level lairs/boss spawn only when the party leaves the level, immediately
  before the leave snapshot. Floor generation/entry leaves the floor empty.
- Returning restores the snapshot; there is no 30% respawn on return.
- Wandering triggers are not invoked during exploration; the ECS helper remains
  for deferred/future use. Legacy `Unknown` migrated monsters are not duplicated
  on leave.
- Spawn candidates come from retained room tiles (persisted/restored) or, for
  old saves without a layout, visited floor tiles; walls/stairs are excluded.
- Restoring a level regenerates the deterministic wall/room layout and removes
  the snapshot stairs from obstacles; stale obstacles from the previous floor
  cannot block stairs/rooms.
- Chutes and pit falls use the same leave path as stairs: spawn lairs/boss and
  store the current floor before entering the next level, so they do not bypass
  the leave spawn/save.
- Entering the dungeon from the city rebuilds the ECS from the floor and spawns
  missing lairs/boss, then stores the floor; level-to-level transitions still
  spawn on leave.
- Move/despawn through the floor facade.
- Current code has explicit `TEMPORARY: one monster per spawn`; packs/variants
  are a later system slice.

The wiring slice translated the existing candidate/ring logic into the ECS
candidate lists and route sprawl through `MonsterSpawnEcs::spawnWandering`,
`spawnLairs`, `spawnBoss`, `respawn`, `move`, and `despawn`. The leave-trigger
slice added `spawnLevelMonstersOnLeave()` and removed generation/return spawning;
`FloorMonsters`/`m_monsterPositions` remain projections for combat encounters,
rendering, and persistence. The probe asserts ECS invariants, not the old RNG
call stream.

## Persistence / migration

- DTO version 1: `version`, `nextId`, monsters with id/x/y/template/variant/
  origin/alive.
- IDs and next ID are persisted; spawn/load reuse IDs, not positions, as identity.
- Legacy migration: `LevelSnapshot.monsterPositions` (tile -> name) and
  `FloorMonsters` are imported in tile order with sequential IDs, origin
  `Unknown`; the next save persists IDs.
- Return restores the snapshot; monsters are not respawned on return. On leave,
  missing lairs/boss are spawned before the snapshot; `Unknown` legacy entries
  are not duplicated.
- No reward/reputation re-grant on migration; this is entity state only.
- If the old map and ECS disagree during transition, the ECS wins after the
  wiring slice; the old map is not a second writer.

## Determinism

- Every system takes a caller-supplied `QRandomGenerator&`; no global RNG reads.
- Spawn order is deterministic for a seeded run; the probe replays the same seed
  and compares serialized state.
- Stable IDs are assigned sequentially at spawn and preserved by `move`/save.

## Non-goals / later slices

- Pack/group spawning and variant templates (current builder is one per spawn).
- Corpses, loot contents, trap/chest/door entities; those are separate ECS
  domains with their own ownership decisions.
- Companion ownership/joins; combat/floor entity bridging.
- UI/rendering; the dialog projects the ECS.

## Verification

- Headless probe (`tools/test_monster_spawn_ecs.cpp`): wandering/lair spawn,
  deterministic replay, boss replace, stable-ID move, occupied rejection,
  despawn, 0% chance, respawn target/idempotence, save/load round-trip, legacy
  migration.
- Snapshot roundtrip probe (`tools/test_dungeon_snapshot.cpp`): `roomTiles`
  and monsters survive `toMap`/`loadFromMap`.
- Savegame load probe (`tools/test_dungeon_savegame.cpp`): loads every
  `data/saves/*.json` dungeon map, backfills old `roomTiles`, regenerates the
  layout, and verifies stairs are walkable.
- Clean build and `make check`.
- Runtime/feel is the player's playtest after the wiring slice.

## Next slices

1. Add variant/pack components and spawn rules; replace the one-per-spawn
   builder behavior behind the same systems.
2. Decide whether wandering should also spawn on leave (currently its triggers
   are dormant during exploration).
3. Add corpse/loot entities and combat death events; remove name-based
   `removeOneNamed`.
4. Delete `FloorMonsters`/snapshot monster maps once parity and save/load are
   proven.