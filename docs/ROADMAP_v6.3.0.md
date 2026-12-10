# Roadmap — v6.3.0 — Endgame & Narrative Spine

Phase 2 (FINISHED_GAME_PLAN.md §3). Goal: define and implement the main
questline and the final-boss → endgame win condition; wire `Endgame` /
`BossEncounter` / `AbyssThemes` / `DeathRecovery` / NG+ into a beatable
arc; integrate 6.2d bosses into the arc; endgame content & balance.

Status: 6.2.0 complete (committed). 6.3.0 complete — 6.3a/6.3b/6.3c committed and player-verified.

## 6.3a — Final boss integration & win condition

Wire `Endgame::buildFinalBoss()` (the Prince of Devils, 5000 HP) as the
floor-15 boss instead of `BossEncounter::buildBoss(15)` (tier 3: att 90,
def 39, level 30, swings 4). `buildFinalBoss` is currently defined but
never called, so the final boss is the weaker tier-3 boss. The win path
itself is already wired: defeat floor-15 Prince → `handleVictory` →
`bossDefeated[15]` → `QuestChainDriver::advance()` → chain complete →
`VictoryDialog` (final) → NG+ (`startNewGamePlus`) + Hall of Records.
Questline data exists: `QuestChain` 6 steps, step 5 = `prince_of_devils`
on floor 15.

- [x] Floor-15 boss builds with `buildFinalBoss` stats (Prince).
- [x] Defeat Prince → VictoryDialog → NG+ fires (player-verified).
- [x] `bossDefeated` + quest advance persist across save/load.

## 6.3b — Abyss endgame reachability

`AbyssThemes` (10 floors) / `BossEncounter::buildAbyssBoss` /
`abyssBossXp` / achievements (`abyss_1/5/10`) exist, but `AbyssFloor` is
only read (AchievementSystem) — there is no entry point and no Abyss
dungeon mode, so the post-victory Abyss is not playable.

- [x] "Enter the Abyss" reachable from the victory flow.
- [x] Abyss floors generate with `AbyssThemes`; boss floors 5/10 use
      `buildAbyssBoss`; final Abyssal Heart on floor 10.
- [x] Defeat the Heart → NG+ / final victory (player-verified).

## 6.3c — Questline integration & endgame balance/NG+

- Show the current main-quest objective during play
  (`QuestChainDriver::progressText` / `QuestChainDialog`) — reachable and
  clear.
- Balance the Prince (`buildFinalBoss`) and Abyss bosses (endgame-hard but
  beatable); NG+ carry-over (`startNewGamePlus`) + multipliers verified.
- [x] Next objective visible/accessible in-dungeon.
- [x] Prince/Abyss balance tuned (player-verified).
- [x] NG+ carry-over + multipliers work end-to-end.