# Real-Time Tick-Based Combat (100 ms)

Status: **engine slice**. The new 100 ms engine is implemented and probed; the
existing `DungeonDialog` combat still runs its 2-second tick until the wiring
slice is accepted. The default game path is intentionally unchanged by this
slice.

## Clock

- Fixed **100 ms** base simulation tick (10 Hz).
- `RealTimeCombatEngine` owns the single `QTimer`; `RealTimeCombat` is the pure,
  deterministic core driven by `tick()` for headless probes.
- One tick = one engine tick. `currentTick` starts at 0 and increments before
  resolution; a combatant is due when `currentTick >= nextSwingTick`.

## Attack cooldown

Each participant (`CombatParticipant`) stores:

- `nextSwingTick` — absolute engine tick; 0 means due on the first tick.
- `swingIntervalTicks` — derived/clamped cooldown for the current swing.

On a due tick the combatant performs exactly **one** swing
(`CombatActions::attackForRng(..., singleSwing=true)`), then resets:

```
nextSwingTick = currentTick + swingIntervalTicks
```

The 100 ms adapter stops its timer when the state is combat-over. Headless
probes call `tick()` directly; they never start the QTimer.

## Swing interval

`RealTimeCombat::computeSwingIntervalTicks` starts from 20 ticks (2.0 s) and:

```
ticks -= clamp(weaponSpeed - 100, 0, 80) / 10
ticks -= dex / 8
ticks -= guildCombat / 100
ticks -= hasteTicks
ticks += slowActive ? clamp(slowAmount, 0, 200) / 10 : 0
return clamp(ticks, 6, 40)
```

`weaponSpeed` is 100 = neutral; `guildCombat` is the active guild's combat
rating; Slow is carried by the Slow status/`slowAmount`; haste is `hasteTicks`.
The result is always in **[6,40] ticks = 0.6 s .. 4.0 s**.

## Status ticks

Poison/fire/blind/confusion/slow/stun tick every **10 engine ticks (1 s)** via
`CombatActions::tickStatusEffects(injectedRng)`, preserving the existing
round-based durations while dealing damage in real time. Status ticks use the
same injected RNG as attacks, so runs are deterministic.

## Target/policy

The engine resolves every due combatant in index order, chooses the lowest-HP
enemy (tie: lowest index), and records each swing (`tick`, `actor`, `target`,
`interval`) in `RealTimeCombat::swings()`. Players target monsters/hostile
companions; friendly companions target monsters; hostile companions target
players; monsters target players. Stunned participants are skipped by the
status tick expiry; no manual pending-action/aggression AI is wired in this
slice.

## Verification

`tools/test_real_time_combat.cpp` is a standalone deterministic probe:

- interval formula and [6,40] clamp for fast/slow/default combatants;
- one swing per cooldown and no self-target/duplicate actor-per-tick;
- poison DoT lands on the 1 s status cadence;
- same-seed runs produce identical logs/final HPs;
- terminal state with no HP below 0.

Run (from repo root; same link set as the existing engine probe):

```sh
g++ -std=c++20 -fPIC $(pkg-config --cflags Qt6Core) \
  -I. -Isrc -Isrc/combat -Isrc/engine/core -Isrc/skill \
  tools/test_real_time_combat.cpp \
  src/combat/RealTimeCombat.cpp \
  src/combat/CombatState.cpp src/combat/CombatActions.cpp \
  src/combat/StatusEffects.cpp src/combat/TurnEngine.cpp \
  src/engine/core/Rng.cpp src/engine/core/TurnScheduler.cpp \
  src/skill/SkillDatabase.cpp src/core/MonsterBalance.cpp \
  src/core/Endgame.cpp src/engine/content/ContentRegistry.cpp \
  tools/engine_render/stub/stub_soundeffects.cpp \
  $(pkg-config --cflags --libs Qt6Core) \
  -ffunction-sections -fdata-sections -Wl,--gc-sections \
  -o /tmp/real_time_combat_probe
/tmp/real_time_combat_probe
```

Default path: `DungeonDialog` still uses its 2 s tick and the existing UI.
Wiring the 100 ms engine into `DungeonDialog` is the next slice after this
core/probe is accepted.