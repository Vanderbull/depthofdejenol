# Parallel Bevy Implementation — depthofdejenol

Status: plan (not started). This documents a **second, parallel implementation** of the
same game using the Bevy engine (Rust), alongside the existing C++/Qt6 version.
This is **not** a migration/rewrite: the C++/Qt6 codebase stays as-is and is the
specification. No cutover; neither implementation replaces the other (unless a later
decision says so).

## 1. Goal & scope
- Build a Bevy (Rust) version of depthofdejenol that plays the same game, in parallel
  with the existing C++/Qt6 build.
- "Same game" = same rules, content, and features as the C++ reference. Parity is the
  target; start with a vertical slice and expand iteratively.
- Out of scope here: replacing/migrating the C++ app (that would be a strangler-fig —
  a different plan).

## 2. Reference implementation (the spec)
Grounded facts about the C++/Qt6 original (`src/`):
- Rendering: Qt6 Widgets + QGraphicsView/QGraphicsScene/QGraphicsItem for the 2D
  dungeon and minimap; QPainter; **no OpenGL** (2D app).
- Audio: Qt multimedia (`audioManager`/`SoundEffects`).
- Networking: a Qt network layer (`src/network_manager/NetworkManager` + references in
  `gameStateManager`/`UpdateManager`) — confirm whether it is real multiplayer or IPC.
- Sim loop: tick-based ("Timer Tick" in `gameStateManager`/`EventManager`).
- Scale: ~43k LOC C++ (src+test) across ~20 dialogs/menus. Key dirs: `core` (~6.7k),
  `dungeon_dialog` (~4.2k), `combat` (~2.6k), `spell_casting` (~1.1k), plus many
  dialogs (library, store, character, bank, inventory, options, quests, automap,
  guilds, confinement, etc.).
- Content/data: `data/*.json`, `gamedata.json`, `resources/` (images/audio). Saves are
  handled in `gameStateManager` (existing format).
- Tests: `test/selftest.cpp` (`runSelfTest`/`runEquipmentTest`/`runSkillTest`) plus
  isolated harnesses (e.g., the DoorAndSearch harness) — these are the behavioral spec
  / parity oracle.

## 3. Core principle
The C++/Qt6 codebase is the contract: its behavior, data, and tests define "same." The
Bevy build is constructed from that spec. Single-source content/assets; ported tests as
the parity oracle; differential testing where feasible.

## 4. Setup
- Separate Bevy crate/workspace (repo subdir or separate repo), pinned Bevy version,
  own `cargo build`/`cargo test` (headless). Two toolchains (make/qmake vs cargo);
  keep both green.
- Shared content: Bevy reads the C++ `data/*.json`, `gamedata.json`, `resources/`
  directly, or via a synced/vendored snapshot — single source for content. Decide:
  live read vs generated snapshot vs vendored copy (affects build coupling).
- Layout: monorepo subdir vs separate repo — decides asset/build/CI sharing.

## 5. Spec & parity (what "same" means)
- **Port pure logic first**: skills/locks/traps (`DoorAndSearch`), combat math
  (`CombatActions`/`TurnEngine`/`EncounterBuilder`/`MonsterAI`), seeded dungeon-gen
  (`DungeonFloorGenerator`), items (`ItemDatabase`), spells (`spell_casting`) — into
  Rust with tests mirroring the C++ selftest/harness. Establishes a rules core with
  parity tests before UI.
- **Differential testing**: same seed/inputs → C++ harness vs Rust, compare outputs
  (combat rolls, gen layouts). Requires aligning RNG + determinism (match
  `QRandomGenerator` semantics or inject a shared RNG). Strongest parity check for
  rules/gen.
- **Content parity**: Bevy loads the same data; verify item/stat/level/quest tables
  match.
- **UI parity is subjective** → define a feature/screen checklist vs C++ (not pixel
  parity).

## 6. First vertical slice (prove Bevy end-to-end)
A small slice exercising the whole Bevy stack, playable + headless-tested, mirroring a
C++ slice: seeded dungeon gen → Bevy 2D view (camera/pan/zoom; replaces
QGraphicsScene) → move/explore → a few combat encounters (Bevy systems) → 1–2 dialogs
(egui) → save/load. Validates architecture (2D + UI + loop + data) before expansion.

## 7. UI stack
Bevy 2D for the world/dungeon/minimap; **egui** (via `bevy_egui`) for the dialog-heavy
shell/inventory/character/shop (or Bevy UI) — prototype 2–3 screens to choose. egui is
usually fastest for CRPG forms/menus.

## 8. Milestones (small verifiable increments; LVC adapted to cargo)
Per slice: `cargo build` + `cargo test` (ported + differential parity) → report →
permission → commit → tag → push; budget in hours. After the vertical slice, expand
feature-wise: combat/spells → more dialogs → quests/guilds/bank/store/automap, etc.,
tracking the chosen C++ baseline.

## 9. Sync / drift (parallel-specific risk)
The C++ version is actively changing (6.2 in progress). Decide the spec baseline:
freeze a C++ tag (e.g., v6.2.0) as the Bevy target (pragmatic — not replacing, so a
fixed baseline is fine) and re-baseline intentionally, vs tracking the active C++
continuously (perpetual catch-up). Single-sourced content limits content-drift; ported/
differential tests limit behavior-drift. Accept UI/UX may diverge by design.

## 10. Risks
- Full parity is large (~43k LOC) — vertical slice first, expand iteratively; full
  parity is a long effort.
- Parity drift / "same" is fuzzy (especially UI/UX).
- Bevy API churn; UI ergonomics for complex dialogs (prototype early).
- Double maintenance/CI for two implementations.

## 11. Open decisions (recommended defaults)
1. Permanent parallel (two living games) vs trial/experiment (maybe replace later). —
   Default: permanent parallel.
2. First vertical slice — the one in §6. — Default: yes.
3. Spec baseline — freeze C++ v6.2.0 as the Bevy target. — Default: freeze a tag.
4. Saves — own Bevy format (simplest) or compat with C++ saves. — Default: own format,
   compat later if wanted.
5. Network — single-player only, or match the Qt multiplayer layer
   (`bevy_replicon`/lightyear). — Default: single-player for the slice.
6. Why Bevy (Rust preference / platform / performance / learning)? — shapes priorities.

## 12. First steps
1. This document.
2. Scaffold the Bevy cargo project: loads existing assets, renders one screen
   headless (`cargo build`/`cargo test`, no window) — validates toolchain + asset
   pipeline.
3. Slice 1: port pure logic with Rust tests (mirror the C++ harness, e.g.,
   DoorAndSearch/skills/combat) + a headless vertical-slice skeleton.

## Appendix: Qt → Bevy mapping (quick reference)
| Qt now | Bevy / Rust |
|---|---|
| QGraphicsView/Scene/Item (dungeon + minimap 2D) | Bevy 2D (tiles/entities/sprites) + camera |
| Widgets dialogs/menus (~20) | egui (`bevy_egui`) and/or Bevy UI — per screen |
| Tick loop (`gameStateManager`/`EventManager`) | Bevy schedules/systems |
| Qt multimedia (audio) | `bevy_audio` |
| Qt network (`NetworkManager`) | `bevy_replicon`/lightyear if multiplayer; drop/simplify if IPC |
| QSettings/save files | serde + file IO (keep/convert existing save format) |
| `data/*.json`, `resources/` | Bevy asset loader (filesystem) |
| C++ core (combat, skills, AI, gen, items, spells) | Rust systems/libs — port rules; C++ selftest/harness = spec |