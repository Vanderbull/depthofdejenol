# `TavernDialog`

`src/tavern_dialog/TavernDialog.cpp` (289 lines) — the inn. Rest (always 8 hours, full
HP/mana; living members pay and the whole current party is restored, with
dead/down members revived; cure status (poison/blindness). Rates come from
`GoldSinks`.

## Purpose
Let the party recover (rest / cure) at the inn.

## State
- Widgets: `m_goldLabel`, whole-party status `QLabel` (one line per character: HP/Mana/status),
  Rest button, Cure Poison / Cure Blindness checkboxes + Cure button, Recruit button, log
  `QTextEdit` (max 80), Exit.
- Reads GSM party gold + `getPartyMembers()`; writes back through the same `Character` references.

## Data sources
- Gold: `gsm->getGold()`, `gsm->spendGold(cost)`.
- Members: `gsm->getPartyMembers()` (hp/maxHp, mana/maxMana, isAlive,
  statusFlags `GameConstants::Poisoned/Blinded/OnFire/Snared`, `removeStatus`).
- Rates: `GoldSinks::curePoisonCost()`, `GoldSinks::cureBlindnessCost()`; resting is free.

## UI layout
960×740 fullscreen. Gold line; Party Status group (one line per character, with
statuses); action row: Rest (active character, free, left), Cure (all living
poison/blindness), Recruit (right); log; Exit (right).

## Method table
| Method | Responsibility |
|---|---|
| ctor | `setupUi`, `refreshStatus`. |
| `setupUi` | Build the Party Status group, gold label, buttons/log/exit; wire Rest/Cure/Recruit/Exit. No separate cure checkboxes. |
| `refreshStatus` | Gold (long long); render the Party Status list (HP/Mana/status per character, active marker, dead). |
| `onRestClicked` | Active character only; if alive and full HP/mana, info “already fully rested” and no charge; otherwise free 8-hour rest/revive of that character, log, refresh. |
| `onCureClicked` | Detect poison/blindness among living members; if none, info and no charge; else cost both cure rates, spend, and clear poison/blindness on every living member carrying either; log; refresh. |
| `onRecruitClicked` | Choose create-new vs add-existing; create via `CreateCharacterDialog` or add an existing character; append to party; log; refresh. |
| `onExitClicked` | `accept()`. |
| `rest` | Free; active character only; no gold cost/spend. |
| `cureCost(poison, blindness)` | Sum the applicable `GoldSinks` cure costs; the tavern now calls it with both cures. |

## Data flow
- Read: GSM gold + party → party list.
- Rest: active character only; if already alive and full HP/mana, info/no charge; otherwise free 8-hour restore/revive of that character → refresh.
- Cure: detect poison/blindness among living members; if none, info/no charge; else cost both, spend, clear both flags on every living member; refresh.
- Recruit: create/add a character → append to the party → refresh.

## Signals / slots
Four button clicks (Rest, Cure, Recruit, Exit) → handlers. No external signals.

## Error handling / edge cases
- Cure refuses with a "Not Enough Gold" warning when the cost exceeds party gold; Rest is free and never charges.
- Cure with no living poison/blindness shows "No poison or blindness to cure." and does not charge.
- Rest touches only the active character; revives it if dead/down; an active full-HP/mana character gets “is already fully rested.” and no change.
- The Party Status group is the single per-character status display; the old Cure Status checkboxes are gone.

## Integration
- Rates centralized in `GoldSinks` (shared with Morgue rescue/resurrection and the bank).
- Writes through `GSM::spendGold` and direct `Character` mutation backed by the party list.

## Verification
- `make` + `make check`.
- Manual: rest affects only the active character and is free; active full HP/mana → “already fully rested” popup; otherwise active restored/revived. Cure clears poison/blindness for all living affected members (no selection; no charge when none); recruit adds a member; cure leaves dead untouched while rest revives the active character if dead/down.
- Regression: Cure leaves dead untouched; Rest revives the active character if dead/down.