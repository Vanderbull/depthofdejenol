# ADR-0001: Engine scope and first vertical slice

Status: first slice accepted
Context: `depthofdejenol` is a C++20/Qt6 turn-based RPG. The repo already has `GameStateManager`, content DBs, a tick-based combat core (`CombatState`/`TurnEngine`/`CombatActions`/`EncounterBuilder`), dungeon generation, Qt dialogs, and the `Art` resolver. A general engine from scratch would duplicate that; a Unity/Unreal/3D pivot is a rewrite.

Decision: build an in-house 2D engine framework incrementally in this repo. The simulation core stays Qt-free where practical; content/adapters use Qt Core; Qt Widgets remains the UI. The game view/renderer is a separate layer (`QGraphicsScene`/`QPainter` first). Existing content/save/compatibility remain authoritative until a slice is proven.

Modules:
- `engine/core`: seeded `Rng`, `TurnScheduler`; deterministic, std-only where possible.
- `engine/content`: `ContentRegistry` (bestiary/items/spells), validation; reuses `Art` for assets.
- `engine/world/combat`: `CombatEngine` facade around the existing combat primitives. Simple deterministic policy first; `MonsterAI`/full AI/UI integration later.
- `engine/save`: versioned snapshots/migration around the existing save. No save-format break in the first slice.
- `engine/render`: `Renderer` interface plus a `QGraphicsScene`/`QPainter` adapter; sprites via `Art`; UI remains separate.
- `engine/app`: scene/screen manager, input/audio/debug. Existing dialogs can remain screens/overlays.

Non-goals: 3D/physics/ECS unless the game needs them; a general editor; migrating all dialogs at once; changing the save format without a migration plan; a large C++ test suite. Headless probes verify pure logic; runtime remains player playtest.

First slice: combat encounter, headless plus probe. `CombatEngine` drives the existing primitives with a simple policy (players attack the lowest-HP living monster, monsters attack the lowest-HP living player), injects a local `QRandomGenerator` into initiative and `CombatActions::attackForRng` (the public `attackFor` path keeps the global for the game), and returns a log, winner/loser/draw, rounds, and final participants. `ContentRegistry` loads `data/bestiary.json`. The probe loads the bestiary, runs fixed encounters twice with the same seed, compares logs/final state, checks invariants (no negative HP, combat ended, log non-empty), and exits nonzero on failure. The engine skeleton is built into the game binary but not wired to the UI; the existing combat remains the game authority.

Acceptance: clean debug game build green; probe builds/runs and passes; guards run directly; ADR/TODO updated. Renderer preview implemented (`QGraphicsScene` arena + `Art` sprites; `tools/engine_render/render_preview`); facade/UI wiring implemented (debug `engine` command -> `EngineCombatPreviewDialog` using `CombatEngine` + renderer; existing combat remains authoritative); dungeon/city slice implemented (`engine/world` facade + `WorldRenderer` + `tools/engine_world` probe/render + debug `world` command; existing dungeon/city untouched); dungeon/city content/UI wiring implemented (level-aware facade 1–16 + floor selector + 16-level probe; next: real dungeon/city flow wiring). v7.27.0: world marker alignment (real level/player/stairs from the dungeon/save) + `fromDungeonFloor` source; live DungeonDialog wiring next. v7.27.1: live `DungeonDialog::worldSnapshot()` wired into the `world` command; world-preview segfault fixed (UI built before scene). v7.27.2: per-tile light levels, minimap layering (traps/corpses/items/monsters/player), gold character icon removed, tavern rest heals on HP. v7.27.3: Abyss/Temple routed through the shared city-location handler/grid; both got city-button icon/size/tooltip treatment. v7.27.4: distinct temple/abyss button icons + resources.

Risks: scope creep, save migration, Qt-widget vs game-view split, determinism/turn order, asset gaps. Mitigations: seams, dual-run, one slice at a time, version bumps, commit/push consent.