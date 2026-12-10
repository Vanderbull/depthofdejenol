# Verification & Testing — How to Prove a Change

The agent does not run the game (the user runs it). Verification = compile + isolated
logic harnesses + (when permitted) the user running the game. `make check` is **not**
a usable headless gate (see below).

## The `make check` trap (read first)
- `make check` = `check: first` → `./blacklands --selftest`.
- The current `--selftest` path sets `QT_QPA_PLATFORM=offscreen` but does **not** call
  `runSelfTest()`; it launches the game (LoadingScreen → `welcome_message` → main loop
  → timer ticks/autosave) and hangs. So `make check` boots the game, not the tests.
  (Pre-existing: it hangs on the clean baseline too.)
- Therefore: do not run the game binary or `make check` unless the user explicitly
  asks. There is also **no `make test` target** (agents.md/GEMINI.md notes this are
  stale).

## What to run instead
1. **Build**: `make clean && qmake6 blacklands.pro && make -j$(nproc)` (or
   `make -j$(nproc)` if up-to-date). Expect zero NEW warnings (the pre-existing
   `openAutomap` unused-`z` warning is not yours). `MAKE_EXIT 0` = compiles/links.
2. **Pure logic**: an isolated headless harness (below) — no GUI, no game loop, no
   autosave.
3. **Behavior needing the live game/save/TurnEngine**: the user runs the game; you
   provide the harness/recipe and report what remains unverified.

## Isolated headless harness (the working recipe)
From the repo root — keep the harness + binary in the SCRATCH dir (not the repo, e.g.
`~/.hermes/profiles/gamedev/cache/scratch`) so it never pollutes the build or a commit:

```bash
g++ -std=c++20 -fPIC \
  $(pkg-config --cflags Qt6Core) -I. -Isrc -Isrc/<module> \
  -ffunction-sections -fdata-sections \
  harness.cpp \
  src/<module>/File1.cpp src/<module>/File2.cpp \
  $(pkg-config --cflags --libs Qt6Core) \
  -Wl,--gc-sections -o /tmp/harness
/tmp/harness   # exit 0 = pass
```

- **Why the GC flags**: a game `.cpp` is one TU with many methods; without
  `-ffunction-sections -fdata-sections` + `-Wl,--gc-sections`, the linker resolves
  every symbol the unreferenced methods touch (SpellBook, SoundEffects, ItemDatabase,
  …) → walls of `undefined reference` that look like missing files. GC discards
  unreachable sections; keep only what you exercise + transitive deps.
- **Pick sources by reachability** (the `.cpp` files defining the called functions +
  direct deps), not whole subsystems. An `undefined reference` to symbol X = X's
  defining `.cpp` is missing from the list — add it. Link Qt once via `pkg-config`.
- **Good for**: pure logic needing neither GUI nor live state — calibration
  invariants, table/composition queries, scaling curves, reward math, the
  DoorAndSearch skill/pick/search logic.
- **Not for**: anything needing a constructed `TurnEngine`/input loop, rendering, or
  the save system — those need the live game (the user runs it).

## Example: the DoorAndSearch harness (41/41, exit 0)
Re-runs the exact selftest DoorAndSearch cases — canOpen/tryOpen table,
`secretDoorDifficulty` 10/14/24, `trapDetectionDifficulty` 9/12/16, the seeded
high/low (4242) + distant (seed 1) + adjacent (seed 99) tests, `searchRoll` range,
`count==size`, 3×3 range filter — **plus** the new paths: `skillCheckRoll` range,
`checkSkill` bands + paired same-seed skill dominance, `tryPickLock`
(unlocked-immediate / high-skill-unlocks / zero-skill-vs-DC40-fails / DC scaling),
`detectionLevel`/`searchLevel` superset, and trap distant/range/`count==size`. Use it
as the template: include the game `.cpp` + a `main` that asserts invariants and exits
non-zero on failure. It proved the DoorAndSearch rewrite didn't regress the tested
functions and the new skill/pick/search-level paths work.

## Adding a selftest check (test/selftest.cpp)
- Add `check(condition, "name", optional detail)` in the relevant section; the suite
  reports "N passed, M failed" and exits non-zero on failure.
- Limitation: you generally can't run it headless via `make check` (that boots the
  game). So for logic you can't exercise in-game, prefer the isolated harness; add
  the selftest check as the durable regression for when the user runs the suite (or
  after the `--selftest` wiring is fixed to call `runSelfTest()`).
- Deterministic RNG: pin seeds (e.g. `QRandomGenerator rng(4242)`) for
  reproducibility; for rate/turn-order tests set a fixed order (high speed, e.g.
  `part.speed = 20`).

## Assert the invariant, not representation
- If a change derives a stored value that decomposes (`stored = composite − part`),
  assert the composite equals the old behavior, not that an intermediate is
  non-negative. Build realistic fixtures from the game's own stat rules (e.g. monsters
  get `dex = 8 + 2*level` when the table has no Dexterity) — an unrealistic fixture
  can make a correct implementation look wrong.
- Test the branch you added **and** that the default/pre-existing path is unchanged
  (a defaulted argument must be behavior-identical).

## When you can't run the game
- Compile (`make`) + isolated harness (pure logic) + report what remains unverified
  (live UI/save/TurnEngine) honestly. Don't claim runtime verification you didn't do.