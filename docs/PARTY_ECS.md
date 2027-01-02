# Party ECS (membership/active)

Status: **implemented in `src/ecs/PartyEcs.{h,cpp}`.** `PartyEcs` owns the party
membership roster and active index with stable per-member entity links to
`CharacterEcs`; `Party` remains the full-character persistence/projection and
the save snapshot. This is the party/ECS membership slice; it does not replace
the `Party`/`Character` aggregate or the save schema.

## Model

- One party entity: `PartyEcs` (`kPartyEntityId = 0`), holding
  `PartyRosterComponent { QList<CharacterEntityId> memberIds; int activeIndex; }`.
- One `CharacterEcs` entity per party member. Entity IDs are stable in a
  loaded/session ECS and start at 1; `PartyEcs` stores IDs, not party indices, so
  membership changes do not renumber entities.
- The `Party` aggregate is the projection/save source: full characters, party
  order, and the `ActiveCharacterIndex` save key. `PartyEcs` is the runtime
  membership/active authority. `CharacterEcs` owns the modeled member core
  (identity/health/status/progression) and is seeded from `Party` on load.

## Systems / bridges

- `PartyEcs::seedFromParty(party, activeIndex)` resets the roster, seeds
  `CharacterEcs`, and builds `memberIds` from stable entity IDs. Active is
  clamped to a valid index or `0` for a non-empty party, `-1` for empty.
- `PartyEcs::addMember(party, character, makeActive)` enforces
  `GameConstants::MAX_PARTY_SIZE`, requires the roster/Party sizes to agree
  (fail closed), appends through `CharacterEcs`, and links the new entity. If the
  roster was empty or `makeActive` is set, it becomes active; otherwise the
  current active is preserved.
- `PartyEcs::removeMember(party, index)` removes the Party member, removes the
  `CharacterEcs` entity with `removeMemberEntity`, and drops the roster ID. If
  the removed index was active, it selects the next living member after the
  removal, then the previous living member, then `0`; otherwise it decrements
  the active index when the removed index was before it. Empty party => `-1`.
- `PartyEcs::setActive(index)` validates and updates the active index.
- `PartyManager::addMember/removeMember/setActiveCharacter/activeIndex` delegate
  to `PartyEcs` and emit `partyUpdated`. `clearParty()` resets both ECS stores;
  `loadPartyFromMap(map, activeIndex)` loads the Party projection and seeds
  `PartyEcs`/`CharacterEcs`.
- `GameStateManager::setCurrentCharacterIndex(index)` writes the active index to
  the party ECS, the `ActiveCharacterIndex` save key, and refreshes the UI.
  `getActiveCharacterIndex()` reads the party ECS (with a bounded fallback to
  `0`). `removePartyMember(index)` uses the party ECS removal, syncs economy,
  and refreshes.
- `removeDeadFromParty` removes through the party ECS; dead bodies are saved
  before removal. `resurrectCharacterToParty` / `addExistingCharacterToParty`
  add through the party ECS and make the new member active.
- `initializeParty` clears the party and adds the four empty slots through the
  party ECS. `loadCharacterFromFile` replaces the party wholesale through a
  seeded party load. `loadPartyFromFile`/`unpackStateAfterLoading` load the
  Party map and the persisted active index through `PartyManager`.
- UI read-only paths (`PartyInfoDialog`, `BankDialog`, `DungeonDialog`) use
  `getActiveCharacterIndex()`. `PartyInfoDialog` uses the party ECS-backed
  `removePartyMember`; `BankDialog`/dungeon switching use
  `setCurrentCharacterIndex`.

`CharacterEcs::removeMemberEntity(index)` now reindexes the party-index map in
index order (not hash order), removes the entity's components, and preserves
stable entity IDs for remaining members. This avoids the stale entity/party-index
shift that would otherwise make Party/CharacterEcs parity fail after removals.

## Persistence / save decision

There is **no separate PartyEcs DTO embedded in the save**. The Party map is the
full-character save snapshot; the active index is the already-persisted
`ActiveCharacterIndex` key. PartyEcs membership/active is derived/seeded from
those two on load and is the runtime authority. This avoids a parallel roster
and a second save schema while keeping membership/active owned by the ECS at
runtime. `packStateForSaving` still applies `CharacterEcs` to `Party` before
serialization; `unpackStateAfterLoading` seeds `PartyEcs` from the Party map plus
active index. No schema/migration change is required for this slice.

## Probe

`tools/test_party_ecs.cpp` covers add/cap, active preservation, non-active and
active removal (with active fallback), empty-party add, entity links, Party/
CharacterEcs parity after every mutation, and reload/save-load parity. It passes
all checks. The probe compiles with `PartyManager`, `PartyEcs`, `CharacterEcs`,
and their existing dependencies (moc for `PartyManager`/`JournalDialog`, plus
audio/level/spell/character/race/guild/skill sources used by those modules).

Residual: companion/combat ECS scope remains separate (combat participants are
ephemeral; companions persist in game-state map keys). `src/combat/PartyLinks.*`
was a stale Party projection and was removed from the build/files; no other
module references it.