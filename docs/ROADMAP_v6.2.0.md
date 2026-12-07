# v6.2.0 — Dungeon Depth & Guild Expansion

## Status: PLANNING

## Overview
v6.1.0 delivered the skill system (slices 6.1a–6.1j). This release makes the
dungeon the centerpiece of the game — it was the stated blocker to keeping the
arena in the build — and expands the guild system, now that the guild dialog is
actively maintained. The new skill system (DisarmTrap, PickLock, Detection,
Search, Stealth) is the foundation for real dungeon puzzles and exploration.

The arena was removed in the commits following the v6.1.0 tag
(`67465fa`, `fb06940`); this version finalizes that consolidation rather than
reintroducing it.

### Version Metadata
- **Current version:** 6.1.0 (tagged v6.1.0)
- **Target version:** 6.2.0
- **Type:** New features / gameplay expansion
- **Goal:** Deepen the dungeon (biomes, procedural generation, combat scaling,
  traps/locks/puzzles, rewards & depth bosses, exploration/minimap) and expand
  guilds (ranks, guild quests, benefits), with a final post-arena consolidation
  slice.

### Version Bump Tasks
- Update `blacklands.pro`:
  - `SEMVER_MAJOR = "6"`
  - `SEMVER_MINOR = "2"`
  - `SEMVER_PATCH = 0`
  - `SEMVER = "6.2.0"`
- Update `version.h.in` accordingly (uses `$$SEMVER`).
- Verify that `make` generates `version.h` with the new semantic version.
- **Verification:** `grep "SEMANTIC_VERSION" version.h` shows `v6.2.0`.

---

## Slices

### Slice 6.2a — Dungeon Biomes & Floor Generation
**Goal:** Make each floor distinct and procedurally varied instead of a single
look/layout, so the dungeon stays interesting across depth.

**Contents:**
- Expand `DungeonThemes` with additional biome themes; assign a theme per floor
  (cycling or depth-driven) so adjacent floors are visually and gameplay-distinct.
- Proceduralize room/corridor layout generation in `DungeonDialog` using a seeded
  RNG for reproducibility; vary room shapes, corridors, and door placement.
- Ensure stairs connect floors in both directions (`StairDirection`); add a
  per-floor depth counter and floor-transition logic.
- Verify: (1) a fixed seed produces an identical floor; (2) consecutive floors
  use different themes (or a seeded, non-trivial sequence); (3) floors connect
  both ways; (4) generation never produces unpassable dead-end layouts.

**Verification:** Self-test that generates N floors from a fixed seed and asserts
determinism + theme variety + bidirectional stair connectivity.

### Slice 6.2b — Dungeon Combat & Encounter Scaling
**Goal:** Make combat difficulty and encounters scale with dungeon depth and theme.

**Contents:**
- Encounter tables keyed by floor depth and theme (composition, not just count).
- Scale monster stats/XP with depth, reusing the `round(30*n^1.2)` curve from
  6.0f and `VictoryReward::calculateXp`; keep the curve non-vacuous.
- Reuse the 6.1b skill-check combat path for enemy actions.
- Verify: (1) deeper floors present harder monsters / different compositions;
  (2) XP rewards follow the level curve; (3) deterministic turn order in tests
  (set actor speed high, e.g. `part.speed = 20`).

**Verification:** Unit test asserting depth-scaling monotonicity and encounter
composition per depth band.

### Slice 6.2c — Traps, Locks & Skill Puzzles
**Goal:** Turn the new survival/thievery skills into concrete dungeon interactions.

**Contents:**
- Wire `DisarmTrap` into trap activation/disarm (currently ~11 trap references in
  `DungeonDialog`); require a skill check and produce/consume trap state.
- Wire `PickLock` into locked doors/chests; `Detection`/`Search` into secret doors
  and hidden items.
- Add simple puzzle interactions (levers/keys) gated on skill checks.
- Update the dungeon dialog UI to show check results; feed results to the journal.
- Verify: (1) high-skill characters disarm/open more often; (2) locked objects
  behave correctly (locked vs unlocked); (3) hidden features become visible after
  a successful Detection/Search check; (4) results are recorded.

**Verification:** Unit/self-test for each skill-gated interaction with
deterministic seeds.

### Slice 6.2d — Dungeon Rewards & Depth Bosses
**Goal:** Give depth a payoff: better loot, key items, and a boss per depth/biome.

**Contents:**
- Depth-scaled loot tables (items, gold, XP) in `DungeonDialog`/reward logic.
- Key items required to progress (gate a path behind a key).
- A boss encounter at defined depth(s)/biome, with telegraphing in the UI.
- Verify: (1) loot/gold/XP scale with depth; (2) key-item gates progression; (3)
  boss spawns at the defined depth; (4) rewards grant the expected amounts.

**Verification:** Tests for reward scaling, key gating, and boss spawn conditions.

### Slice 6.2e — Exploration & Minimap Quality
**Goal:** Improve navigation and discovery in the dungeon.

**Contents:**
- Improve `DungeonMinimap`: unexplored fog, revealed secret doors after
  `Detection`, room/shape clarity, stairs indicator.
- Integrate the minimap with the automap and the dungeon exit/entrance.
- Lighting/visibility if present; ensure stairs/exit are discoverable.
- Verify: (1) minimap shows explored area and hides unexplored; (2) secret doors
  appear after `Detection`; (3) stairs/exit are shown/marked.

**Verification:** Self-test for minimap reveal logic and stair/exit marking.

### Slice 6.2f — Guild Expansion
**Goal:** Build on the maintained `GuildsDialog` (commit `3f35993`) with ranks,
guild quests, and per-guild benefits.

**Contents:**
- Guild ranks beyond the current join/level; rank-up costs (gold/XP) and
  benefits.
- Guild quests with rewards recorded in the journal.
- Per-guild benefits (e.g., spell access, training) wired to the skill system.
- Verify: (1) rank advancement requires/charges the correct costs; (2) benefits
  apply; (3) guild quests complete and reward; (4) journal records entries.

**Verification:** Unit tests for rank costs/benefits and quest completion.

### Slice 6.2g — Post-Arena Consolidation & Regression
**Goal:** Close out the arena removal and lock in the cleanup with a regression
test.

**Contents:**
- Remove the now-empty `src/arena_dialog/` directory.
- Add a regression test asserting no arena symbols (`ArenaDialog`, `Arena::`,
  `ArenaRecords`, `ArenaWavesCleared`, `arenaButton`, `on_arenaButton`) exist in
  `src`/`test`/`*.pro`.
- Confirm `blacklands.pro` references no arena sources; rebuild clean.
- Verify: `make` clean; the new regression test fails if any arena symbol returns.

---

## Version Bump Steps (perform before the slices)
1. Edit `blacklands.pro`:
   - `SEMVER_MAJOR = "6"`, `SEMVER_MINOR = "2"`, `SEMVER_PATCH = 0`,
     `SEMVER = "6.2.0"`.
2. Run `qmake6 blacklands.pro` to regenerate `version.h`.
3. Confirm `version.h` contains the new semantic version.

---

## Verification Criteria
- Per slice: build clean (`make`), run the self-test suite, add/adjust tests.
- Combined: `make check` passes (`PASS=*** FAIL=0`), stable across consecutive runs.
- The game boots without fatal errors (manual QA, windowed).
- No arena references remain in active code/tests/build files.

---

## Timeline Estimate (approx. per slice)
| Slice | Estimated Work Hours |
|-------|----------------------|
| 6.2a (Biomes & generation) | 10 |
| 6.2b (Combat & scaling) | 8 |
| 6.2c (Traps/locks/puzzles) | 10 |
| 6.2d (Rewards & bosses) | 8 |
| 6.2e (Exploration/minimap) | 6 |
| 6.2f (Guild expansion) | 10 |
| 6.2g (Consolidation & regression) | 3 |

---

## Notes & Dependencies
- Dungeon is the largest module (`DungeonDialog.cpp` ~3.2k lines plus
  `DungeonMinimap`, `DungeonHandlers`, `DungeonLevelState`); slices 6.2a–6.2e all
  touch it and should be sequenced 6.2a → 6.2b → 6.2c → 6.2d → 6.2e.
- 6.2c depends on the 6.1g survival skills (DisarmTrap, PickLock, Detection,
  Search) and the 6.1b combat skill checks.
- 6.2f depends on the maintained `GuildsDialog` and the 6.1 skill system.
- 6.2g is independent and can land early as a small consolidation.
- Budget is tracked in hours only (no currency in docs).
- **Prerequisite:** finalize the v6.1.0 release step (RELEASE_NOTES entry — still
  absent, RELEASE_NOTES.md currently stops at v6.0.0 — plus tag/push) before
  tagging v6.2.0.
- Release still requires `RELEASE_NOTES.md` + tag + push (separate LVC
  permission); this roadmap is planning only.

---

## Completion Checklist
- [ ] `blacklands.pro` updated to 6.2.0; `version.h` regenerated
- [ ] All slices implemented and unit-tested
- [ ] `make` builds without errors
- [ ] `make check` passes all tests (PASS=*** FAIL=0)
- [ ] No arena references in src/test/pro; empty `src/arena_dialog/` removed
- [ ] Roadmap updated with final status
- [ ] Git tag `v6.2.0` created and pushed (with release approval)