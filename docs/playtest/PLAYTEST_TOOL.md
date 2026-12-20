# Playtest Tooling — In-Game Playtest Console + Overlay

Human-operated, **in-game** tool for verifying quest progression, kill counters,
item requirements and reward payouts without a full manual playthrough. It drives
the **real game systems** (quest board, global flags) — not a parallel state
model. Gated behind `ENABLE_DEBUG_TOOLS`, compiled in **debug builds only** and
**stripped from release builds**. Accessed from inside the running game via
hotkeys — there is **no headless/CLI mode**.

## Build

```sh
qmake6 blacklands.pro
make CONFIG=debug -j$(nproc)   # includes the playtest console + overlay
# release build (default) has NO console/overlay and no debug hooks
make -j$(nproc)
```

`ENABLE_DEBUG_TOOLS` is defined by the qmake project for `debug` configurations
only. All `#ifdef ENABLE_DEBUG_TOOLS` code (console, overlay, hotkeys) does not
exist in a release build. Verify both configs build before shipping.

## Debug build parts (what's gated vs always-on)

**Gating mechanism.** The framework compiles only in `debug` configurations via
`blacklands.pro`:
```
CONFIG(debug, debug|release): DEFINES += ENABLE_DEBUG_TOOLS
CONFIG(debug, debug|release): SOURCES += src/playtest/PlaytestConsole.cpp
CONFIG(debug, debug|release): HEADERS += src/playtest/PlaytestConsole.h
CONFIG(debug, debug|release): SOURCES += src/playtest/PlaytestOverlay.cpp
CONFIG(debug, debug|release): HEADERS += src/playtest/PlaytestOverlay.h
```
`ENABLE_DEBUG_TOOLS` is then used in `src/main.cpp` to guard the console/overlay
includes and both hotkey handlers (`Ctrl+Shift+Y` console, `Ctrl+Shift+O`
overlay) inside `#ifdef ENABLE_DEBUG_TOOLS`. A release build does not define it
and does not compile the console/overlay objects, so the symbols are absent
(verified: `nm` on the release binary shows 0 `PlaytestConsole`/`PlaytestOverlay`).

**Debug-only files** (compiled only in debug, stripped from release):
- `src/playtest/PlaytestConsole.h/.cpp` — command console (log, snapshots, bug
  export, overlay toggle).
- `src/playtest/PlaytestOverlay.h/.cpp` — always-on-top overlay + its
  `static toggle()` singleton (created on first use).
- the `ENABLE_DEBUG_TOOLS` blocks in `src/main.cpp` (includes + the two hotkey
  shortcuts).

**Always-on (not gated — compiled in release too):**
- `QuestBoardDialog::questKills/questFetched` — read-only progress accessors
  added for the console; harmless in release, kept public for any future tool.
- `const int DungeonThemes::MAX_DEPTH;` out-of-line definition in
  `src/core/DungeonThemes.cpp` (see below).
- All existing quest/flag APIs the console calls (`acceptQuest`, `reportKill`,
  `reportFetch`, `turnIn`, `reset`, `get/setGameValue`, `getPartyGold`).

**Why the `DungeonThemes::MAX_DEPTH` fix:** `MAX_DEPTH` is an in-class
`static const int`; `EncounterBuilder` passes it by reference via `qMin` (an
ODR-use), which at `-O0` debug needs an out-of-line definition that didn't exist
(link error), while release constant-folds it. Added
`const int DungeonThemes::MAX_DEPTH;` in `DungeonThemes.cpp` — behavior-
preserving and required to build debug.

**Build/verify:** `qmake6 CONFIG+=debug blacklands.pro && make -j$(nproc)` builds
the framework (console/overlay/hotkeys); `qmake6 blacklands.pro && make` builds
release without them; `make check` runs the project gates (currently passes; the standalone headless
console harness was removed per the playtester workflow).

## In-game hotkeys (debug builds)

- `Ctrl+Shift+Y` — toggle the **Playtest Console** (works in city, dungeon,
  dialogs). Commands are typed in its input line; output scrolls in the pane.
- `Ctrl+Shift+O` — toggle the live **overlay** (quest progress + party gold),
  top-right corner, refreshes ~1×/s. (The console also has an `overlay` command.)

## Console commands

| Command | Does |
|---|---|
| `quests` | list every board quest with accepted/done flags and current progress |
| `quest accept <id>` | accept a quest (drives real `QuestBoardDialog`) |
| `quest kill <monster> <floor> [n]` | report n kills to matching kill objectives |
| `quest fetch <item>` | report a fetch objective (item must be held) |
| `quest complete <id>` | turn in a completed quest (awards real gold/XP) |
| `quest reset` | clear all quest progress |
| `flag get <key>` / `flag set <key> <0|1>` | read/write global game values |
| `inventory give <item> [char]` / `inventory remove <item> [char] [qty]` | give/take items via the real party inventory (remove is slot-based) |
| `teleport <x> <y>` | teleport player (same floor, bypass collision; debug) |
| `overlay` | toggle the live overlay |
| `snap save <name>` / `snap load <name>` | snapshot/restore quest progress to `playtest_snapshots/` |
| `bug export <name>` | write console log + current state to `playtest_bugs/` |
| `help`, `clear` | help / clear output |

Snapshots capture accepted kill quests (with kill counts) and fetch quests
(fetched/pending); `snap load` resets and re-applies them.

## Guild Encyclopedia (Section 4) — city button

The persistent Guild Encyclopedia (a `GuildLibraryDialog`, tabs **Creatures** /
**Items**) is reached from the city grid via the new **Guild Encyclopedia** button
(`encyclopediaButton` in `theCity.cpp`, wired through `handleLocationClick`). It
reads the **persistent Library** (`Library`, global-save backed — not a parallel
model):

- **Creatures tab**: discovered creatures; stats masked as `???` until the kill
  count unlocks them (tier 0 = seen → stats locked, tier 1 = stats, tier 2 =
  full incl. weaknesses/resistances/drops). Tiers from `recordCreatureSeen` /
  `recordCreatureKilled` (stats @1, full @5).
- **Items tab**: discovered items, filterable by category. Unidentified items show
  **no stats** (leak-proof) and are tagged `Unidentified`; identifying (Store or
  magic) reveals the real stats from the item database. Tiers from
  `recordItemSeen` / `recordItemIdentified`.

Tiers are monotonic and the library leaks no hidden stats (statics are only
written by the real encounter/loot/identify hooks). The offscreen smoke harness
that once validated this dialog was removed per the no-headless rule — the dialog
is exercised in-game via the city button.

Inventory and teleport are now wired to the real systems: `inventory give`
appends a `HeldItem` (name/ID/charges resolved via `ItemDatabase`) through
`gameStateManager::addItemToCharacterByName`; `inventory remove` scans the
character's slots and drops them via `removeItemFromInventory` (slot-based,
cursed items still blocked). `teleport <x> <y>` sets the `DungeonX`/`DungeonY`
game values directly (bypasses collision/terrain). Caveats: `remove` is slot-
based (re-scans after each drop); teleport is same-floor and the map/minimap
refresh on the next move/action — use stairs/teleporters for floor changes.
Fetch objectives still require the item to be in the party inventory.

## Safety

- Debug builds only. Never load a save you care about; snapshot or use a
  throwaway save before injecting quest progress or flags.
- The console drives real systems, so `quest reset`, `snap load` and `flag set`
  mutate real state. Use a snapshot before experimenting.
- A failed/unknown command prints a usage line and changes nothing.

## How it maps to the current implementation

- Quest progress lives in `QuestBoardDialog` statics (`s_accepted`/`s_kills`/
  `s_fetched`), matching `reportKill(targetMonster, targetFloor)` and
  `reportFetch(itemId)` against the real quest definitions. `questKills`/
  `questFetched` are read-only accessors added for the console; `turnIn` awards
  the real rewards; `reset` clears (already marked "for testing").
- Flags use `gameStateManager::getGameValue`/`setGameValue` (global save values).
- No separate quest state is maintained — the console/overlay drive the real
  board, so what the playtester sees is what the game will use.
- Inventory/teleport drive the real `gameStateManager`: give appends a
  `HeldItem` (via `addItemToCharacterByName`, charges from `ItemDatabase`);
  remove scans `party.members[idx].inventory` by slot and calls
  `removeItemFromInventory` (cursed blocked); teleport sets `DungeonX`/`DungeonY`
  (the same values real movement writes), bypassing collision.
- The console inherits `QWidget`, not `QDialog`, so it stays out of the dialog
  stack that `GameMenu::enterCity()`/`onDungeonRequested()` re-create — it no
  longer closes after a command or drops the player to the main menu.

## FUTURE IMPROVEMENTS (documented, not built here)

A dedicated **quest manager + event bus** would be the cleaner long-term
architecture: a single normalized quest subsystem owning definitions, per-quest
progress (kills/fetch/stage), and reward/payout logic, emitting events the UI
and console subscribe to. That would let the playtest console and UI observe
progress via the bus instead of reading board statics, and centralize reward
payouts. It is a refactor, not a prerequisite for this tool (which works against
the current real board). Tracked as a task; adopted only if it simplifies
continued development.

## Notes

- No headless/CLI mode: the framework is in-game only (hotkeys + console). The
  standalone headless harnesses were removed per the playtester's workflow; the
  project's own `make check` gates and unit tests remain as build verification
  (not part of the playtest framework).