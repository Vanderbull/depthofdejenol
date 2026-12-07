# `QuestChainDialog`

`src/quest_chain_dialog/QuestChainDialog.cpp` (171 lines) — the main-quest tracker. Reads
`DeepestFloor` (or `DungeonLevel`), the set of defeated boss floors from
`DungeonLevelRegistry` (1–15, `bossDefeated`), and the union of the party's held item names;
then renders the `QuestChain` steps with per-step completion, the current step's objective/
description/rewards, or a "Quest Complete" state.

## Purpose
Show the player where they are in the main quest (the Prince of Devils / gate storyline): which
steps are done, which is next, and what it wants.

## State
- Widgets: title, `m_progressLabel` ("Step i of n" / "Quest Complete!"), `m_stepList` (max 250),
  `m_detailText` (read-only `QTextEdit`), Close button.
- Computed per refresh (not stored): `deepestFloor`, `defeatedBosses` (list), `itemsHeld` (unique names).

## Data sources
- `gsm->getGameValue("DeepestFloor")` (fallback `DungeonLevel`).
- `DungeonLevelRegistry` (declared in `src/core/DungeonLevelState.h`, not a `DungeonLevelRegistry.h`) — `hasLevel(i)`, `levelForEdit(i).bossDefeated` for i in 1..15.
- Party inventory union of names (`gsm->getPartyMembers()` → `member.inventory[].name`).
- `src/core/QuestChain.h`: `steps()`, `stepCount()`, `step(i)`, `isStepComplete(step, floor, bosses, items)`,
  `nextStepIndex(...)`, `isChainComplete(...)`, `objectiveText(step)`.

## UI layout
Min 600×450. `<h2>Main Quest</h2>` title; progress label; HBox = step list (250) | detail `QTextEdit`;
Close button.

## Method table
| Method | Responsibility |
|---|---|
| ctor | `setupUi`, `refreshList`, `updateDetail`. |
| `setupUi` | Build title/progress/split(list+detail)/Close; wire list change → `onStepSelected`, Close → accept. |
| `refreshList` | Recompute deepestFloor/defeatedBosses/itemsHeld; for each `QuestChain::steps()` add `"[Done]/[Active] <title>"`. |
| `updateDetail` | Recompute the same inputs; `nextIdx = nextStepIndex(...)`; if chain complete → gold "Quest Complete!" + the gate-closed text; else if `nextIdx >= 0` → "Step i of n" + HTML (title, Objective, description, Rewards: gold/XP); else blank / "No active quest." |
| `onStepSelected` | No-op (detail is global, not per-step). |
| `onExitClicked` | `accept()`. |

## Data flow
- Read: GSM deepest floor/dungeon level, dungeon registry boss flags, party item names, `QuestChain` tables → progress + detail.

## Signals / slots
List `currentItemChanged` (lambda) → `onStepSelected` (no-op); Close → accept.

## Error handling / edge cases
- `deepestFloor` falls back to `DungeonLevel` when `DeepestFloor < 1`.
- Bosses are only counted for levels 1..15 that exist in the registry.
- `itemsHeld` is de-duplicated by name.
- `completedSteps` is computed but unused (dead local).
- Selecting a different list row does not change the detail (it always shows the next step) — `onStepSelected` is intentionally empty.

## Integration
- Consumes `DungeonLevelRegistry` (boss defeats) and `QuestChain` (the authored quest), plus party inventory.
- Complements `QuestBoardDialog` (side quests) — this is the main line.

## Verification
- `make` + `make check`.
- Manual: with no progress show the first step; clear bosses/items to advance steps; completing the chain shows "Quest Complete!".
- Regression: progress recomputes on each open (no stale state).