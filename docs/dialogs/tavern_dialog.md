# `TavernDialog`

`src/tavern_dialog/TavernDialog.cpp` (210 lines) — the inn. Rest (pay by hours × living
members, restore HP/mana/hunger), cure status (poison/blindness), and advance the party's age
by one year. Rates come from `GoldSinks`.

## Purpose
Let the party recover (rest / cure) and age the world at the inn.

## State
- Widgets: `m_goldLabel`, `m_hpLabel`, `m_manaLabel`, `m_statusLabel`, "Hours" `QSpinBox` (1–24,
  default 8), Rest button, Cure Poison / Cure Blindness checkboxes + Cure button,
  "Advance Time (1 year)" button, log `QTextEdit` (max 80), Exit.
- Reads GSM party gold + `getPartyMembers()`; writes back through the same `Character` references.

## Data sources
- Gold: `gsm->getPartyGold()`, `gsm->spendPartyGold(cost)`.
- Members: `gsm->getPartyMembers()` (hp/maxHp, mana/maxMana, hunger/maxHunger, isAlive,
  statusFlags `GameConstants::Poisoned/Blinded`, `removeStatus`, `restoreHunger`, `eatFood`-independent).
- Rates: `GoldSinks::restCostPerHour()`, `curePoisonCost()`, `cureBlindnessCost()`.
- Age: `gsm->incrementPartyAge(1)`.

## UI layout
Min 400×350. Gold / HP / Mana / Status lines; Rest group (Hours + Rest); Cure group
(checkboxes + Cure); Advance Time button; log; Exit (right).

## Method table
| Method | Responsibility |
|---|---|
| ctor | `setupUi`, `refreshStatus`. |
| `setupUi` | Build labels/groups/spin/checkboxes/buttons/log/exit; wire Rest/Cure/Advance/Exit. |
| `refreshStatus` | Party gold; sum living members' HP/Mana; detect any Poisoned/Blinded; render totals + status line. |
| `onRestClicked` | Count living members; `restCost = hours * restCostPerHour * living`; refuse if unaffordable; spend; for each living member set hp=maxHp, mana=maxMana, `restoreHunger(hours*25)`; log; refresh. |
| `onCureClicked` | Require ≥1 checkbox; `cureCost = poison?curePoisonCost:0 + blindness?cureBlindnessCost:0`; refuse if unaffordable; spend; for each living member with the flag, `removeStatus` + `gsm->setCharacterStatus(i, flag, false)`; log; refresh. |
| `onAdvanceTimeClicked` | `gsm->incrementPartyAge(1)`; log; refresh. |
| `onExitClicked` | `accept()`. |
| `restCost(hours, living)` | `hours * GoldSinks::restCostPerHour() * living` (0 if either ≤ 0). |
| `cureCost(poison, blindness)` | Sum the applicable `GoldSinks` cure costs. |

## Data flow
- Read: GSM gold + party → status line.
- Rest: compute cost → `spendPartyGold` → mutate each living `Character` (HP/MP/hunger) → refresh.
- Cure: compute cost → spend → clear flags via `Character::removeStatus` + `gsm->setCharacterStatus` → refresh.
- Advance: `incrementPartyAge` → refresh.

## Signals / slots
Four button clicks → handlers. No external signals.

## Error handling / edge cases
- Rest/Cure refuse with a "Not Enough Gold" warning when the cost exceeds party gold.
- Cure with nothing selected prompts "Select at least one status to cure."
- Rest restores hunger (`hours*25`) — an explicit design choice that inn rest is a paid recovery, not an unpayable tax.
- Advance Time has no cost and no confirmation; it bumps the whole party's age by one year.
- Rest/cure only touch living members (dead are skipped).

## Integration
- Rates centralized in `GoldSinks` (shared with Morgue rescue/resurrection and the bank).
- Writes through `GSM::spendPartyGold` and direct `Character` mutation backed by the party list.

## Verification
- `make` + `make check`.
- Manual: rest enough hours with insufficient gold → refused; affordable → HP/MP/hunger restored and gold deducted; cure clears only the checked flags; advance bumps age.
- Regression: dead members are untouched by rest/cure.