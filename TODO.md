# TODO — check later

Open items / caveats to revisit. Tracked per LVC slice; verify against a real
build + playtest before closing.

## Fixed — v7.15.0 (all five v7.14.0 companion-combat caveats)
Implemented and verified (clean build 0 errors; `make check` guards pass 3/3).
Playtest to confirm balance:

- [x] **C1 — targeting:** friendly allies now target the lowest-HP living
      monster (finish kills) instead of the first one.
- [x] **C2 — status durations:** per-condition combat durations are persisted
      per companion (`CompanionStatusDurations`) and restored on re-entry, so a
      still-poisoned/blinded companion keeps its remaining rounds. Heal clears
      durations too.
- [x] **C3 — optional participation:** OptionsDialog toggle
      "Companions Fight in Dungeon" (QSettings, default on). Off = companions
      stay stowaways and don't join combat.
- [x] **C4 — downed companions:** auto-revive to full (clear status+durations)
      when the party returns to the city (`GameMenu::onDungeonExitToCity`);
      Confinement Heal still revives mid-dungeon.
- [x] **C5 — bind decay → hostile:** bind decays 2/turn during dungeon
      exploration; at 0 the companion "breaks free" and fights the party as a
      hostile enemy (reuses MonsterAI, attacks the party). New/legacy
      companions start bound (bind 100 / absent=intact); Renew re-binds to 100.

## Playtest watch (edge cases to confirm)
- [ ] Bind decay rate (2/turn) pacing — is a break within a typical run?
- [ ] A broken companion killed in combat stays owned at HP 0 / bind 0 — the
      player must Heal (revive) + Renew (re-bond). Should killing it remove
      ownership instead? Confirm intent.
- [ ] Hostile broken companion is targeted by the player + friendly allies but
      NOT by other monsters (monsters only target players) — asymmetry; playtest.
- [ ] Bind decays per `updateTorchState` call (per move) — confirm it doesn't
      double-decay on any path.
- [ ] The "Companions Fight" toggle is a user preference (QSettings), not
      save-state — intentional, but confirm.

## Regression watch
- [ ] City Seer button (orphaned connect + "Temple" gate) — fixed in code
      (v7.13.1). Confirm the dialog opens for all alignments and
      charges/refresh gold correctly in a real playtest.

## Playtest tooling + quest manager (v7.20.0)
- [x] Slice 1 (done): gated human PlaytestConsole (debug-only, ENABLE_DEBUG_TOOLS),
      in-game via `Ctrl+Shift+Y` hotkey, driving the REAL quest board
      (accept/kill/fetch/complete/reset) + flags + `quests` readout. Release
      stripped (verified via nm). Doc: docs/playtest/PLAYTEST_TOOL.md.
- [x] Slice 2 (done): inspector overlay (in-game via `Ctrl+Shift+O` hotkey +
      `overlay` cmd; live quest progress + gold) + snapshots (`snap save/load`)
      + bug exporter (`bug export`) — all in-game console commands.
- [ ] Slice 3: REMOVED — headless automated harness dropped per user (framework
      is in-game hotkey/console only; no headless/CLI mode). Project `make
      check`/unit tests remain as build gates (not the playtest framework).
- [x] Slice 4 (done): inventory give/remove + same-floor `teleport` wired to the
      real `gameStateManager` (`addItemToCharacterByName` builds a HeldItem via
      ItemDatabase; remove scans `members[idx].inventory` by slot and calls
      `removeItemFromInventory`; teleport sets `DungeonX/Y` game values, bypassing
      collision). Console switched QDialog->QWidget so it stays open and out of
      the dialog stack `GameMenu::enterCity()`/`onDungeonRequested()` re-create
      (no more close-after-command / drop to main menu). Verified: debug+release
      clean, `make check` PASS/FAIL=0, release strips console via nm, debug
      includes it. Doc: PLAYTEST_TOOL.md. Caveats: remove is slot-based (re-scans);
      teleport is same-floor, map/minimap refresh on next move/action, floor
      changes via stairs/teleporters; console item names are single tokens.
- [ ] Quest manager + event bus (FUTURE refactor, tracked): decouple quest
      definitions/progress/rewards into one normalized subsystem emitting events
      the UI + console subscribe to; retire board statics. Would centralize
      payout/subscription; NOT a prerequisite for the tool (tool drives the real
      board now). Adopt only if it simplifies continued development.