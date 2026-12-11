# Finished-Game Plan & Architecture — depthofdejenol

**Status:** living north star. This document defines what the *finished game* is and how
every version/slice is **derived from it**, so slices are planned from the target rather
than added reactively. It is the single source of truth for scope; the
`docs/ROADMAP_vX.Y.Z.md` files are slices of it (see §4).

**Why this exists:** until now each version/slice improved what was there without a shared
picture of the end state. This doc fixes the target (§1), the architecture that gets there
(§2), and the derivation process (§4), so every slice answers: *which pillar /
finished-game capability does this advance, and how is it verified?*

**Grounding:** facts below come from `src/`, `data/`, `ROADMAP_v6.1.0`/`v6.2.0`,
`ARCHITECTURE.md`, `CODE_DOCS.md`, `modules/*`, `FIXLIST.md`, `README.md`, and
`BEVY_PARALLEL_PLAN.md`. Anything not confirmed in source is marked *(unverified)*
rather than invented.

---

## 1. The finished game (the target)

### 1.1 What it is
A single-player desktop CRPG / dungeon-crawler clone of *Mordor: Depth of Dejenol*,
implemented in C++20 + Qt6 (~43k LOC src+test; ~20 dialogs/menus — per
`BEVY_PARALLEL_PLAN.md`). The C++/Qt6 build is primary. A parallel Bevy/Rust
reimplementation is a separate workstream (§2.3) and does not change this definition.
The player creates a party, descends a deep procedural dungeon, and grows through
tactical combat, skills, magic, crafting, companions, guilds, and quests toward a
defined endgame.

### 1.2 Design pillars — every slice must serve at least one
1. **Dungeon-first exploration & discovery** — depth, biomes, procedural layout,
   traps/locks/puzzles, fog/minimap, stairs/connectivity. (The dungeon is the
   centerpiece; the arena was removed to make this real.)
2. **Tactical, skill-driven combat & build choice** — turn-based combat where
   actions/disarms/locks/etc. are skill-gated; builds via skills, feats, spell slots,
   crafting, companions.
3. **Meaningful progression & payoff** — levels/skill points, depth-scaled loot/XP,
   key-item gates, bosses, guild ranks/benefits, skill-based quest rewards.
4. **A complete narrative arc with a real endgame** — a coherent main questline →
   final boss → post-victory endgame (Abyss mega-dungeon + NG+ + achievements) with an
   explicit win/endgame condition. *(Biggest gap: the pieces exist — `Endgame`,
   `BossEncounter`, `AbyssThemes`, `DeathRecovery`, NG+ intent per v4.0.0 — but the
   integrated, beatable spine and win condition are Phase 2.)*
5. **Cohesive UX and a stable, tested, maintainable codebase** — consistent dialogs/UX
   and a codebase that is clean (no dead code/ODR/old-signal macros), covered by
   tests-as-contract, and safe to keep extending.

### 1.3 The finished loop & win/endgame condition
Create/configure party → descend the dungeon (biomes/depth, traps/locks/puzzles,
depth-scaled combat, rewards/bosses, exploration/minimap) → grow (skills/spells/
crafting/companions/guilds/quests) → complete the main quest → **beat the final boss**
→ enter the **Abyss endgame mega-dungeon** → complete it → **New Game+** (carry
progress) → accumulate achievements.

**Win/endgame condition (target):** defeating the final boss unlocks the endgame;
completing the endgame enables NG+; achievements track completion. The exact
trigger/state machine must be pinned in Phase 2 — currently `Endgame`/`BossEncounter`
exist, but an integrated end-to-end beatable arc with a defined win state is **not
confirmed** (see §5).

### 1.4 Scope (in/out) & content target
- **In scope:** the systems above (dungeon, combat, skills/magic/crafting/companions,
  guilds, quests, items/economy, save/load, audio, single-player).
- **Out of scope:** the Bevy build is parallel, not a replacement; no engine rewrite of
  the C++ app; no platform port beyond desktop Qt6 (unless decided).
- **Content target (to pin in Phase 3):** a defined floor for "complete" — e.g. a set
  number of depths/biomes and populated monster/item/quest/level tables, plus a
  start-to-finish playable arc. Exact numbers are an open decision (§5); the plan
  requires the target be **stated before Phase 3 is called done.**

### 1.5 Definition of done (the finished game)
- A player can start new, play the dungeon (6.2 content) and main quest, beat the final
  boss, complete the Abyss endgame, and start NG+ — without fatal errors or softlocks.
- All slices' tests green (`make check` PASS, stable), no stale references to removed
  features, no arena/leftover-dead-code regressions.
- Content meets the pinned scope target; balance/UX coherent; `FIXLIST.md` ongoing debt
  resolved or explicitly tracked.

---

## 2. Architecture (current → target)

### 2.1 Current (grounded)
- **UI/render:** Qt6 Widgets + QSS; 2D dungeon/minimap via QGraphicsView/Scene/Item;
  ~20 dialogs/menus (main menu, character create/sheet, city/theCity, dungeon, combat,
  spell casting, inventory, shop/store, bank, quests, journal, automap, guilds,
  bestiary, confinement, temple, tavern, arena-removed, options, about, loading,
  tutorial, …). See `modules/ui_dialogs.md`, `CODE_DOCS.md`.
- **Core/systems:** `gameStateManager` (singleton state + save), `EventManager`
  (tick/events), `audioManager`/`SoundEffects` (QMediaPlayer/QSoundEffect, QRC),
  `ResolutionScaler`, `NetworkManager` (local TCP/IPC; Lua RCE fixed — treat as
  single-player/IPC unless proven multiplayer), `fontManager`, `savegameVersion`.
- **Combat:** `CombatState`, `TurnEngine`, `CombatActions`, `MonsterAI`,
  `EncounterBuilder`, `VictoryReward`, `CombatDeathHandler`, skill-check path
  (`DoorAndSearch`/`checkSkill`).
- **Dungeon:** `DungeonDialog` (large), `DungeonHandlers`, `DungeonMinimap`,
  `DungeonLevelState`, `DungeonThemes`/`AbyssThemes`, seeded generation
  (`DungeonFloorGenerator`), `DoorAndSearch` (skills/locks/traps/search).
- **Content/items/spells:** `ItemDatabase`/`ItemProgression`, `SkillDatabase` + skill
  defs, `SpellBook`/`SpellMechanics`/`SpellCastingDialog`, race/guild data,
  `data/*.json` + `gamedata.json`.
- **Quests/guilds/endgame:** `QuestChain`/`QuestChainDriver`/board, `GuildsDialog`
  (+ ranks/quests/benefits in 6.2f), `Endgame`, `BossEncounter`, `AbyssThemes`,
  `DeathRecovery`, `AchievementSystem`.
- **Tests:** `test/selftest.cpp` (`runSelfTest`/`runEquipmentTest`/`runSkillTest`) +
  isolated harnesses (e.g. DoorAndSearch) — the behavioral spec / parity oracle.
  `make check` = selftest + orphaned-systems check (note: `--selftest` wiring hangs in
  practice — known; use isolated harness / `make` for verification).

### 2.2 Target (same base, no rewrite)
The C++/Qt6 app is primary and evolves incrementally (LVC); no rewrite/strangler is
needed for the C++ track. The Bevy build is a separate parallel implementation (§2.3).
Target seams that make the finished game reachable and safe to extend:
- **Rules-core vs UI boundary:** push pure rules (combat math, skill checks, gen,
  items, spells, quest rewards) into testable core/`DoorAndSearch`-style helpers; keep
  dialogs as orchestration/UX. (Already partial — formalize.)
- **Determinism/seedability:** seeded, reproducible generation and rolls (required for
  tests and Bevy differential parity).
- **Content/data pipeline:** single-source content (`data/*.json`, `gamedata.json`)
  loaded consistently; content tables maintainable and validated.
- **Save/versioning:** stable, versioned save format (`savegameVersion`); migration
  path; explicit NG+ carry-over.
- **Endgame integration:** `Endgame`/`BossEncounter`/`AbyssThemes`/`Recovery`/NG+
  wired into a real, beatable arc with a defined win state (Phase 2).
- **Test-as-contract:** selftest/harnesses mirror behavior; port to Bevy as parity
  oracle; keep `make check` green; removed features become regressions (orphaned-
  systems check).
- **Hygiene:** resolve ongoing `FIXLIST.md` debt (dead code, `SIGNAL/SLOT` →
  pointer-to-member, header/includes/ODR/build hygiene, filename/case hygiene).

### 2.3 Bevy (Rust) — deferred post-finished-game modernization
- **NOT part of finishing the C++ game.** Once the C++ game is finished (Phases 1–4
  above, target v7.0.0/Phase 4), a Bevy (Rust) parallel build is a *later
  modernization* task: reimplement the same game, with C++/Qt6 as the spec/contract.
- Vertical slice first (seeded gen → 2D view → move/explore → a few combat encounters
  → 1–2 egui dialogs → save/load), ported logic + differential tests (same
  seed/inputs vs C++ harness), own saves.
- Baseline: freeze a C++ tag (the finished-game tag) as the Bevy target; re-baseline
  intentionally, not continuously. UI parity is a feature/screen checklist, not pixel
  parity. Single-player for the slice.
- This track does not drive or block C++ finishing; it shares content/assets and the
  ported tests as the contract. (Open: permanent parallel vs trial — §5, deferred.)

### 2.4 Evolution model (LVC, non-negotiable)
Code change → build (`make clean && qmake6 blacklands.pro && make -j$(nproc)`) →
test (`make check` when permitted; else isolated harness/`make`) → report → permission
→ commit → tag → push. Serious features require a real `.cpp` change (infra-only is a
miss). No commit without the user's test and approval. Never run the game/`make check`
by default (it boots the window). Docs/build artifacts are not a feature.

---

## 3. Master roadmap (phases → slices derived from the pillars)

Each phase's slices are tagged with the pillar(s) they advance (§1.2). Per-version
`ROADMAP_vX.Y.Z.md` files are slices of this master.

| Phase | Target version | Pillar(s) | Slices (derived) | Status |
|---|---|---|---|---|
| 1 — Dungeon depth | 6.2.0 | 1,2,3,5 | 6.2a biomes/gen; 6.2b combat scaling; 6.2c traps/locks/puzzles; 6.2d rewards/bosses; 6.2e exploration/minimap; 6.2f guild expansion; 6.2g arena consolidation | 6.1 tagged; 6.2 planned — 6.2c in progress in working tree (search/disarm/picklock/journal) |
| 2 — Endgame & narrative spine | 6.3.0 | 4 (+1,3) | define+implement the main questline and the final-boss→endgame win condition; wire `Endgame`/`BossEncounter`/`AbyssThemes`/`DeathRecovery`/NG+ into a beatable arc; endgame content/balance; integrate 6.2d bosses into the arc | planned |
| 3 — Content completeness & scope | 7.0.0 | 1,3,4 | populate content to the pinned target (depths/biomes, monster/item/quest/level tables); balance; a verified start→finish playthrough | planned |
| 4 — Tech debt, modernization & polish | ongoing / cross-cutting | 5 | resolve `FIXLIST.md` ongoing items (dead code, signal/slot modernization, hygiene); QA/balance/UX; save robustness; performance | ongoing |

Bevy (Rust) is **not** a finish-game phase — it is deferred to a post-finished-game
modernization task (see §2.3).

Sequencing/dependencies: Phase 1 is near-term and mostly scoped; Phase 2 depends on
Phase 1 dungeon content + a pinned win condition; Phase 3 depends on Phase 2's endgame
arc and needs the content target pinned; Phase 4 runs cross-cutting. 6.2g
(consolidation) can land early. Detailed per-version slices live in the next
`ROADMAP_vX.Y.Z.md`, each citing the pillars above.

---

## 4. How a slice is derived (the process)
1. **Pick from the master:** a slice must serve ≥1 pillar and advance a named
   finished-game capability (e.g. "traps/locks/puzzles → Pillars 1+2, makes the
   dungeon a real puzzle space"). If it serves none, it's out of scope for this plan.
2. **Define goal/contents/verify** in the per-version roadmap, with concrete
   verification (deterministic test where possible; RNG-sensitive tests need
   deterministic turn order, e.g. high actor speed).
3. **Dependency check:** order by dependency (foundations before consumers — e.g.
   6.2c depends on the 6.1 survival skills; Phase 2 depends on Phase 1 content + a
   pinned win condition).
4. **Build → test → report → permission → commit → tag → push** (§2.4). No commit
   without the user's test/approval.
5. **Update the master** if the finished-game definition, scope target, or architecture
   seams change — so the north star stays truthful.

**Slice definition of done:** builds clean; tests pass (or isolated harness where
`make check` can't run headless); verification criteria met; no stale references to
removed things; documented in the per-version roadmap; master still accurate.

**Dependency graph (high level):** 6.1 skills → 6.2c traps/locks/puzzles →
6.2d rewards/bosses → Phase 2 endgame arc/win condition → Phase 3 content completeness
→ Phase 4 debt/polish (cross-cutting). Bevy parallel shares content/tests but is
independent.

---

## 5. Open decisions to pin (shape the finished game)
1. **Bevy:** deferred — a post-finished-game modernization task (see §2.3), not part of
   finishing the C++ game. The permanent-parallel-vs-trial decision is deferred with it.
2. **Content target numbers for Phase 3 — PINNED (7.0.0):** 401 monsters (MDATA5.csv/bestiary.json, levels 1–16, all six 3-level bands populated), 370 items (MDATA3.csv), 49 spells across 18 schools (spells.json), 20 level thresholds (levels.json), 16 main dungeon floors + 10 Abyss floors. Content tables are complete against the original Mordor data; 7.0a locks this as a regression guard, 7.0b tunes balance, 7.0c is the verified start→finish playthrough.
3. **Main story:** authored questline vs emergent/procedural narrative? Affects
   Phase 2 scope.
4. **Win/endgame specifics:** exact final-boss trigger, endgame-completion → NG+
   gating, achievements scope.
5. **Save compatibility:** own format vs C++ save compat (Bevy); migration/NG+ rules.
6. **Network:** single-player/IPC only, or real multiplayer (affects scope/architecture).

---

## Cross-links
- Architecture (current/target detail, key files): `ARCHITECTURE.md`; module
  inventory/deep dives: `CODE_DOCS.md` + `modules/*.md`; guilds: `GUILDS_DIALOG.md`;
  known issues: `FIXLIST.md`; per-version slices: `ROADMAP_v6.1.0.md`,
  `ROADMAP_v6.2.0.md`, …; Bevy parallel: `BEVY_PARALLEL_PLAN.md`; versioning/slicing
  rules: `VERSIONING.md`, `SEMVER.md`.
