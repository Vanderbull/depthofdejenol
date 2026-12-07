# `AssemblePartyDialog`

`src/assemble_party_dialog/AssemblePartyDialog.cpp` (260 lines) — the party builder. Two columns
(Current Party | Available Characters) loaded from `data/characters/*.json`; move characters
between them with Add/Remove, preview the roster (members/alive/avg level), validate, and save
via `saveFullGameState("autosave")`.

## Purpose
Let the player compose the active party from saved character files and persist the result as an
autosave.

## State
- `QListWidget m_partyList` (current party), `m_availableList` (available, file path in `Qt::UserRole`),
  `m_addButton`, `m_removeButton`, `m_previewLabel`, `m_saveButton`, `m_cancelButton`.
- Source of truth: `gsm->getPartyMembers()` (current) and `data/characters/*.json` (available).

## Data sources
- Current party: `gsm->getPartyMembers()` (`Character`: name, race, level, isAlive).
- Available: each `data/characters/*.json` (Name, Race, Level, isAlive).
- Save: `gsm->saveFullGameState("autosave")`.

## UI layout
Min 700×500. Title "Assemble Your Party"; HBox: Current Party list | Available Characters list;
Add → / ← Remove buttons (stretched); preview panel ("Party: … Members: n | Alive: n | Avg Level: n");
Save Party / Cancel.

## Method table
| Method | Responsibility |
|---|---|
| ctor | Title/min size, build the two lists + buttons + preview, wire Add/Remove/Save/Cancel, `refreshLists()`. |
| `refreshLists` | Clear both; render the current party (or "(empty)"); load available characters from disk; `updatePreview`. |
| `loadAvailableCharacters` | Scan `data/characters/*.json` (sorted by name), parse Name/Race/Level/isAlive, add a row with the file path in `UserRole`; skip nameless/invalid. |
| `updatePreview` | From the current party: join names, count members/alive, avg level; or "No party members". |
| `onAddClicked` | Take the selected available row, read its JSON, `Character::loadFromMap`, refuse if a same-named character is already in the party, `addCharacterToParty`, play `SoundEffects::LevelUp`, refresh. |
| `onRemoveClicked` | Remove the current row (by index) from the party list; refresh. |
| `onSaveClicked` | Require ≥1 member and ≥1 living; `saveFullGameState("autosave")`; success → info + `accept()`; failure → critical. |
| `onCancelClicked` | `reject()`. |

## Data flow
- Read: party (GSM) + character files (disk) → lists/preview.
- Add: file → `Character` → `addCharacterToParty` (GSM) → refresh.
- Remove: party list index → remove → refresh.
- Save: modified party → `saveFullGameState("autosave")` → accept.

## Signals / slots
Button clicks → the four handlers; list `currentItemChanged` is not used (selection is implicit).

## Error handling / edge cases
- Add refuses duplicates by name and invalid/unreadable files (warning).
- Remove is guarded by row bounds and does nothing without a selection.
- Save refuses an empty party or one with no living member (specific warnings) and surfaces save failures.
- Available list is rebuilt from disk each refresh; the "Current" side is the live GSM party.
- Removing a character does not delete its file — only the party membership changes.

## Integration
- Uses the same `data/characters/` and `GSM` party APIs as Create/Load/Seer/Morgue.
- `saveFullGameState("autosave")` persists the full game (including the modified party) — the only dialog that writes an autosave.

## Verification
- `make` + `make check`.
- Manual: add/remove characters, preview counts, save with an empty/all-dead party → refused, valid save → autosave written and dialog closes.
- Regression: duplicate names refused; a removed character stays on disk.