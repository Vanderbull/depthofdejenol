# TODO — check later

Open items / caveats to revisit. Tracked per LVC slice; verify against a real
build + playtest before closing.

## Companion combat wiring (v7.13.0) — known caveats
- [ ] Companion AI is minimal: it auto-attacks the FIRST living monster with no
      targeting logic (no nearest/lowest-HP/front-row preference). Add sensible
      targeting and positioning once the basic path is trusted.
- [ ] Combat status DURATIONS are not persisted to the companion model — only
      the status flags are (`CompanionStatus`). The Confinement Heal clears all
      status anyway, but if per-condition duration matters, persist durations too.
- [ ] Companions join EVERY dungeon fight (a balance change). Consider a knob to
      make them optional/stowaways, or scale their participation by floor.
- [ ] Downed companions (HP 0) sit out fights until the Heal revives them —
      confirm that's the desired behavior vs. auto-revive or a "dead" flag.
- [ ] Bind-decay → "breaks free and turns hostile" logic is STILL separate and
      not wired. This slice wires companion HP/status damage + Heal only; the
      hostile/bind-break AI is a separate feature.

## Regression watch
- [ ] Re-test the City Seer button after the 644962f theme refactor: it was
      orphaned (connect lived only in a commented block) and its gate checked
      "Temple" instead of "Seer's Tower". Both fixed in theCity.cpp — confirm
      the dialog opens for all alignments and charges/refresh gold correctly.