# Roadmap — v7.0.0 — Content Completeness & Scope (Phase 3)

Phase 3 (FINISHED_GAME_PLAN.md §3). Goal: pin and meet the content target, tune endgame
balance, and deliver a verified start→finish playthrough. Content tables are complete
against the original Mordor data (401 monsters / 370 items / 49 spells / 20 levels /
16 main + 10 Abyss floors); 7.0a locks that as a regression guard, 7.0b balances,
7.0c proves the full arc end-to-end.

Status: 7.0a/7.0b/7.0c complete (content pinned, balance/NG+ tuned and verified, full start→finish playthrough passes — player-verified). 7.0.0 releasable.

## 7.0a — Pin content target & coverage regression

- [x] Content target pinned (FINISHED_GAME_PLAN §5): 401 monsters / 370 items /
      49 spells / 20 levels / 16+10 floors, all six monster depth bands populated.
- [x] `tools/check_content_coverage.py` wired into `check.commands` — asserts the
      pinned counts + per-band coverage; fails the build if content drops below target.

## 7.0b — Balance

- Endgame (Prince / Abyss bosses) endgame-hard but beatable; NG+ multipliers
  (monsters +50%/cycle, gold +25%/cycle) verified end-to-end.
- 7.0b code fix: XP reward now applies the +25%/cycle NG+ multiplier (was
  gold-only) — `VictoryReward::calculateXp` gained the multiplier and the boss
  bonus (`BossEncounter::bossXp`) is scaled too, matching `calculateGold`.
- [x] Prince/Abyss/abyss-boss difficulty tuned to the pinned target (player-verified).
- [x] NG+ carry-over + multipliers verified across a full NG+ cycle (player-verified).

## 7.0c — Verified start→finish playthrough

- [x] Full run: new → dungeon (16 floors) → questline → Prince → Abyss (10) → NG+
      completes without fatal errors/softlocks (player-verified; agent fixes findings).
- [x] All findings from 7.0c resolved or explicitly tracked in FIXLIST.md.