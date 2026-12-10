## Coding Standards
*   **Types (Classes/Structs/Enums):** Use `camelCase` (e.g., `dungeonMap`).
*   **Methods & Functions:** Use `camelCase` (e.g., `loadLevel()`).
*   **Member Variables:** Use `m_camelCase` for private members (e.g., `m_currentFloor`) and `camelCase` for public members.
*   **File Names:** Match the class name (e.g., `GameStateManager.cpp`).

## Build and Verify

    make -j$(nproc)      # build; expect zero new warnings
    # NOTE: there is no `make test` target. `make check` runs `./blacklands --selftest`,
    # but that path boots the game (it does not run the tests headless) and hangs —
    # do not run the game or `make check` unless asked. Verify with `make` (compile)
    # + an isolated harness for pure logic (docs/VERIFICATION_HARNESS.md).

`make check` is therefore NOT a headless gate: the current `--selftest` path sets
QT_QPA_PLATFORM=offscreen but does not call `runSelfTest()`, so it launches the game
and hangs on the welcome loop (pre-existing — hangs on the clean baseline too). Add
a `check(...)` in `test/selftest.cpp` for behavior you must guarantee; the user runs
it (or after the `--selftest` wiring is fixed to call `runSelfTest()`). For logic you
can't exercise in-game, use the isolated harness instead.

`blacklands.pro` declares the `check` target explicitly. qmake only generates its
own `check: first` when the project has not defined one, so declaring it here
survives `qmake` regeneration. Edit the `.pro`, never `Makefile` directly —
`Makefile` is generated.

Note: the game logs heavily during startup (full data dumps), so the self-test
silences Qt logging while it runs; results go straight to stdout.

## State Layer

`PartyManager` is the single source of truth for the party. `gameStateManager`
holds no party copy — read through `getParty()`, `getPartyGold()`,
`getCurrentCharacter()`, `getPartyMember()`, and write through the same paths.
There used to be a second `m_currentParty` mirror; it was removed because the two
drifted and caused stale-gold and stale-inventory bugs.

Party data serialises via `Party::toMap()` / `Party::loadFromMap()`.
`loadFromMap()` replaces the member list, it does not append. Any new field that
must survive a save has to be added to **both** `toMap()` and `loadFromMap()` —
`isAlive` was silently lost this way for a long time.
