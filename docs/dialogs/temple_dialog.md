# `TempleDialog`

`src/temple_dialog/TempleDialog.cpp` (194 lines) — the temple. Heal the party (100 GP),
cure ailments (50 GP: poison/blindness/fire), or resurrect a dead member (via
`DeathRecovery::resurrect` with a fee deducted from the purse).

## Purpose
Temple services: full heal, cure combat ailments, and resurrection of a dead party member.

## State
- Widgets: `m_goldLabel`, `m_hpLabel`, `m_manaLabel`, `m_partyList` (per-member lines),
  Heal (100g) / Cure (50g) / Resurrect / Exit buttons, log `QTextEdit` (max 80).
- Reads/writes GSM party gold + `getPartyMembers()` (and `DeathRecovery` for resurrection).

## Data sources
- Gold: `gsm->getPartyGold()`, `spendPartyGold(cost)`.
- Members: `gsm->getPartyMembers()` (hp/maxHp, mana/maxMana, isAlive, statusFlags).
- Resurrection: `DeathRecovery::resurrect(Character&, BodyLocation{loc valid/inCity}, int& gold, QString& reason)` — the fee is deducted from the passed-in gold (the code diffs before/after and calls `spendPartyGold`).

## UI layout
Min 400×300. Gold / HP / Mana lines; party list; Heal/Cure/Resurrect/Exit buttons; log; (Exit uses `close()`).

## Method table
| Method | Responsibility |
|---|---|
| ctor | Title "Temple - 'Pray you will win'", min 400×300, `setupUi`, `refreshStatus`. |
| `setupUi` | Build labels/list/buttons/log; wire Heal/Cure/Resurrect/Exit. |
| `refreshStatus` | Party gold; rebuild the per-member list (name/level/alive/HP/MP); sum living HP and Mana into the totals. |
| `onHealClicked` | Cost 100; refuse if unaffordable; for each living member with hp<max or mana<max, fill both; if any changed, spend 100, play `SoundEffects::Rest`, log; else log "already full"; refresh. |
| `onCureClicked` | Cost 50; refuse if unaffordable; for each living member with Poisoned/Blinded/OnFire, remove those three flags; if any cured, spend 50, play Rest, log; else log "nothing to cure"; refresh. |
| `onResurrectClicked` | Find the first dead member; build a `BodyLocation{valid=true, inCity=true}`; snapshot gold; call `DeathRecovery::resurrect(dead, loc, partyGold, reason)`; spend the delta; play Rest; log the reason; refresh. |
| `onExitClicked` | `close()`. |

## Data flow
- Read: GSM gold + party → status/list.
- Heal: fill stats → `spendPartyGold(100)` → refresh.
- Cure: clear flags → `spendPartyGold(50)` → refresh.
- Resurrect: `DeathRecovery::resurrect` mutates the character and its gold out-param → `spendPartyGold(delta)` → refresh.

## Signals / slots
Three button clicks → handlers; Exit → close.

## Error handling / edge cases
- Heal/Cure refuse with a funds warning and don't mutate when unaffordable.
- Heal only spends if someone was actually below max (avoids charging for a full party).
- Cure only spends if an ailment was actually present.
- Resurrect: if nobody is dead it logs "No one needs resurrection"; otherwise it relies on `DeathRecovery` (which returns a reason string and may fail — logged, no charge on failure via the delta).
- `BodyLocation` is hard-coded to `inCity = true`, so the in-city resurrection rate applies.

## Integration
- Resurrection delegates to `DeathRecovery` (shared with the Morgue), keeping one cost/law implementation.
- `SoundEffects::Rest` feedback on successful heal/cure/raise.

## Verification
- `make` + `make check`.
- Manual: heal a wounded party (cost 100 only if damaged), cure poison/blind/fire (cost 50 only if affected), resurrect a dead member (fee per `DeathRecovery`, in-city rate), and confirm a full/nothing case doesn't charge.
- Regression: resurrection failure must not deduct gold.