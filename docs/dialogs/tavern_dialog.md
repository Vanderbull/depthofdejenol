# `TavernDialog`

`src/tavern_dialog/TavernDialog.cpp` (289 lines) — the inn. Rest (always 8 hours, full
HP/mana/hunger; every living member pays and is restored), cure status
(poison/blindness). Rates come from `GoldSinks`.

## Purpose
Let the party recover (rest / cure) at the inn.

## State
- Widgets: `m_goldLabel`, whole-party status `QLabel` (one line per character: HP/Mana/Hunger/status),
  Rest button, Cure Poison / Cure Blindness checkboxes + Cure button, Recruit button, log
  `QTextEdit` (max 80), Exit.
- Reads GSM party gold + `getPartyMembers()`; writes back through the same `Character` references.

## Data sources
- Gold: `gsm->getGold()`, `gsm->spendGold(cost)`.
- Members: `gsm->getPartyMembers()` (hp/maxHp, mana/maxMana, hunger/maxHunger, isAlive,
  statusFlags `GameConstants::Poisoned/Blinded/OnFire/Snared`, `removeStatus`, `restoreHunger`).
- Rates: `GoldSinks::restCostPerHour()`, `curePoisonCost()`, `cureBlindnessCost()`.

## UI layout
960×740 fullscreen. Gold line; party list (one line per character); Cure Status checkboxes group; action row: Rest (left), Cure, Recruit (right); log; Exit (right).

## Method table
| Method | Responsibility |
|---|---|
| ctor | `setupUi`, `refreshStatus`. |
| `setupUi` | Build labels/groups/buttons/log/exit; wire Rest/Cure/Recruit/Exit. |
| `refreshStatus` | Party gold; render the whole-party list (HP/Mana/Hunger/status, active marker, dead). |
| `onRestClicked` | `hours = 8`; count living members; `cost = restCost(8, living)`; refuse if unaffordable; spend; restore hp/maxHp, mana/maxMana, `restoreHunger(8*25)` for every living member; log; refresh. |
| `onCureClicked` | Require ≥1 checkbox; `cost = poison?curePoisonCost:0 + blindness?cureBlindnessCost:0`; refuse if unaffordable; spend; for each living member with the flag, `removeStatus` + `gsm->setCharacterStatus(i, flag, false)`; log; refresh. |
| `onRecruitClicked` | Choose create-new vs add-existing; create via `CreateCharacterDialog` or add an existing character; append to party; log; refresh. |
| `onExitClicked` | `accept()`. |
| `restCost(hours, living)` | `hours * GoldSinks::restCostPerHour() * living` (0 if either ≤ 0). |
| `cureCost(poison, blindness)` | Sum the applicable `GoldSinks` cure costs. |

## Data flow
- Read: GSM gold + party → party list.
- Rest: `hours=8`, count living, cost = 8 * rate * living → spend → restore every living member → refresh.
- Cure: compute cost → spend → clear flags via `Character::removeStatus` + `gsm->setCharacterStatus` → refresh.
- Recruit: create/add a character → append to the party → refresh.

## Signals / slots
Four button clicks (Rest, Cure, Recruit, Exit) → handlers. No external signals.

## Error handling / edge cases
- Rest/Cure refuse with a "Not Enough Gold" warning when the cost exceeds party gold.
- Cure with nothing selected prompts "Select at least one status to cure."
- Rest restores hunger (`8*25`) — an explicit design choice that inn rest is a paid recovery, not an unpayable tax.
- Rest/cure only touch living members (dead are skipped).

## Integration
- Rates centralized in `GoldSinks` (shared with Morgue rescue/resurrection and the bank).
- Writes through `GSM::spendGold` and direct `Character` mutation backed by the party list.

## Verification
- `make` + `make check`.
- Manual: rest with insufficient gold → refused; affordable → all living restored and charged; cure clears only the checked flags; recruit adds a member; dead members untouched.
- Regression: dead members are untouched by rest/cure.