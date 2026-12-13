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