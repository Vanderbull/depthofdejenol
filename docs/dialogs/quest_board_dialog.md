# `QuestBoardDialog`

`src/quest_board/QuestBoardDialog.cpp` (326 lines) — the city quest board. A static board of
five quests (four kill targets with floor/monster/kill-count, one fetch), with accept, kill/fetch
reporting, completion, and turn-in (gold + XP to the party). State is file-static so it survives
the dialog being reopened within a process.

## Purpose
Let the player browse posted quests, accept one, report kills/fetches to track progress, and
turn in completed quests for reward. Purely local (no persistence file — resets on restart via `reset()`).

## State (file-static)
- `QStringList s_accepted` — accepted quest ids.
- `QMap<QString,int> s_kills` — kills reported per quest id.
- `QMap<QString,bool> s_fetched` — fetch quests reported.
- These live in an anonymous namespace, shared across all `QuestBoardDialog` instances in the process.

## Data sources
- `availableQuests()` builds five `BoardQuest` entries:
  | id | title | giver | floor | monster | kills | gold | xp | fetch |
  |---|---|---|---|---|---|---|---|---|
  | kill_rats | Vermin in the Mines | Guildmaster | 1 | Giant Rat | 5 | 200 | 500 | – |
  | kill_goblins | Goblin Troubles | Captain of the Guard | 3 | Goblin | 8 | 500 | 1500 | – |
  | kill_skeletons | The Restless Dead | Priest of Light | 7 | Skeleton | 10 | 1000 | 3000 | – |
  | kill_orcs | Orc Warband | Guildmaster | 10 | Orc Warrior | 12 | 2500 | 7500 | – |
  | fetch_herb | Medicinal Herbs | Temple Acolyte | 2 | – | 0 | 300 | 800 | Moonpetal |
- Rewards: on turn-in, `gsm->addPartyGold(rewardGold)` and `c.addExperience(rewardXp)` to every living member.
- Journal: `JournalDialog::addEntry("Quest", …)` on accept and turn-in.

## UI layout
Min 500×400. Posted Quests label | quest list (max 220) | detail `QTextEdit` | count label
| Accept Quest | Turn In (disabled until complete) | Close.

## Method table
| Method | Responsibility |
|---|---|
| `availableQuests()` | Build the five `BoardQuest` structs (fetch one marked `isFetch`/`fetchItem="Moonpetal"`). |
| `questById(id)` | Look up by id; returns an empty-id `BoardQuest` if absent. |
| `acceptQuest(id)` | Refuse unknown/duplicate; append to `s_accepted`; journal "Accepted quest: …". |
| `isAccepted(id)` | Membership in `s_accepted`. |
| `acceptedQuests()` | Copy of `s_accepted`. |
| `reportKill(monster, floor)` | For each accepted kill quest matching monster (+floor if `targetFloor != 0`) with kills < required, increment; return whether any advanced. |
| `reportFetch(itemId)` | For each accepted fetch quest matching the item, mark fetched once; return whether any advanced. |
| `isComplete(id)` | Fetch → `s_fetched`; kill → `s_kills >= killCount`; requires accepted. |
| `turnIn(id, &gold, &xp)` | If complete: add gold to party, XP to living members, remove id from all three maps, journal "Completed quest: … (+gold, +XP)", return true. |
| `reset()` | Clear all three maps. |
| ctor / `setupUi` | Build list/detail/count/buttons; wire list selection → `onQuestSelected`, Accept, Turn In, Close. |
| `refreshList` | Rebuild list with `[Active]`/`[Done]` suffixes; count accepted. |
| `refreshDetail` | Render title/giver/desc/reward/status (Complete / Accepted–kills / Accepted–fetch / Not accepted); enable Turn In only when complete and Accept only when not accepted. |
| `onQuestSelected` | `refreshDetail`. |
| `onAcceptClicked` | Guard duplicate; accept; refresh list + detail. |
| `onTurnInClicked` | Guard complete; `turnIn`; report reward; refresh. |
| `onExitClicked` | `accept()`. |

## Data flow
- Accept → `s_accepted` (+journal).
- Kill/fetch → `reportKill`/`reportFetch` (called by the combat/exploration code, not this dialog) → update `s_kills`/`s_fetched`.
- Turn In → `turnIn` → GSM gold/XP + journal + clear maps.

## Signals / slots
Internal only; `currentItemChanged` → `onQuestSelected`, button clicks → accept/turn-in/exit.

## Error handling / edge cases
- Turn In is gated on `isComplete` and on the quest being accepted.
- Duplicate accept is refused.
- Kill reports only count if the quest is accepted and (for floor-specific quests) the floor matches; counts stop at `killCount`.
- Fetch quests need no floor/monster; a single `reportFetch` completes them.
- State is in-memory only: restarting loses accepted/completed quests (call `reset()` in tests).

## Integration
- Reports are the contract with combat/dungeon code: `reportKill(name, floor)` / `reportFetch(itemId)`.
- Rewards go through GSM (`addPartyGold`, `Character::addExperience`) and are journaled.

## Verification
- `make` + `make check`.
- Manual: accept each quest, report exactly enough kills/fetches, confirm Turn In enables and pays the right gold/XP; over-reporting is clamped.
- Test `reset()` between cases (static state).