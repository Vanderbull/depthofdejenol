# `PartyInfoDialog`

`src/partyinfo_dialog/partyinfodialog.cpp` (120 lines) — a compact 4-slot party status panel.
Shows each slot's name/race/HP (current/max)/status (dead/poison/disease/healthy), marks the
active member `[ACTIVE]`, and offers Switch To (set the active index) and Leave (remove a member
and append an "Empty Slot"). Refreshes on `Party` / `ActiveCharacterIndex` changes.

## Purpose
A lightweight always-available view of the four party slots plus quick active-member switching
and (experimental) removal.

## State
- `QList<QLabel*> memberLabels` (4), `activeMemberIndex`.
- Reads GSM `Party` (list of maps: Name/Race/HP/MaxHP/Dead/Poisoned/Diseased) and
  `ActiveCharacterIndex`; a local `QVector<QString> partyMembers` cache for the Switch dialog.
- Subscribes to `gameValueChanged` for `Party` and `ActiveCharacterIndex`.

## Data sources
- `gsm->getGameValue("Party").toList()` — 4 slot maps (or fewer, with "(empty slot)" for the remainder).
- `gsm->getGameValue("ActiveCharacterIndex").toInt()`.
- Writes: `setGameValue("ActiveCharacterIndex", idx)` (Switch); `setGameValue("Party", newList)` (Leave).

## UI layout
Min 400×350. Four row labels (rich text, bottom border, 8px margin) showing
`[ACTIVE] Name (Race)` / `HP: cur/max | Status: …`; buttons Switch To / Options / Leave.

## Method table
| Method | Responsibility |
|---|---|
| ctor | Title/flags/min size, build 4 labels + 3 buttons, wire them, `refreshFromGameState`, subscribe to `gameValueChanged`. |
| `refreshFromGameState` | Read `ActiveCharacterIndex` + `updatePartyLabels`. |
| `onGameStateChanged(key, value)` | Refresh when `Party` or `ActiveCharacterIndex` changes. |
| `updatePartyLabels` | Rebuild the 4 labels from the `Party` list: for each slot, read Name/Race/HP/MaxHP/Dead/Poisoned/Diseased; empty/"Empty Slot" → grey "(empty slot)"; else `<b>[ACTIVE] Name (Race)</b>` + `HP: cur/max | Status: …` (DEAD red / Poison / Disease / Healthy). Cache names in `partyMembers`. |
| `onSwitchToClicked` | Pick from `partyMembers` via `QInputDialog::getItem`; set `ActiveCharacterIndex` to the selected index. |
| `onOptionsClicked` | Info placeholder ("Management options coming soon."). |
| `onLeaveClicked` | Confirm; remove `ActiveCharacterIndex` from the `Party` list and append an `"Empty Slot"` map; write back. |

## Data flow
- Read: GSM `Party`/`ActiveCharacterIndex` → labels.
- Switch: dialog index → `setGameValue("ActiveCharacterIndex")`.
- Leave: confirm → mutate the `Party` list → `setGameValue("Party", …)`.

## Signals / slots
Button clicks → handlers; GSM `gameValueChanged(Party|ActiveCharacterIndex)` → `onGameStateChanged` → refresh.

## Error handling / edge cases
- Fewer than 4 party entries → trailing slots render "(empty slot)".
- `partyMembers` is rebuilt on every refresh; Switch uses its index (assumes list order == slot order).
- Leave is destructive and appends an empty slot rather than compacting; it does not check the active index bounds before removing (relies on `partyMembers` being non-empty and the index valid).
- Options is a stub.

## Integration
- Reads/writes the same GSM `Party`/`ActiveCharacterIndex` keys used by the bank, sheet, inventory, and arena.
- Keep in sync with the 4-slot assumption used elsewhere (party max 4).

## Verification
- `make` + `make check`.
- Manual: switch active → label moves; leave the active member → slot empties and an "Empty Slot" is appended; refresh on party change.
- Regression: Leave must keep the list valid (no out-of-range removal).