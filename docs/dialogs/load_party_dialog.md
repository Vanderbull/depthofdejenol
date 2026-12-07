# `LoadPartyDialog`

`src/load_party_dialog/LoadPartyDialog.cpp` (158 lines) — the load-party picker. Lists
`data/saves/*.json` (newest first), previews the selected save's party (members, deceased
markers, average level), and exposes the chosen path via `selectedPartyPath()` for the caller
to apply. NOTE: selecting Load only closes the dialog — it does not load itself.

## Purpose
Let the player choose a saved game state (a "party"/save) to load, previewing its roster before committing.

## State
- `QListWidget m_partyList` (single selection, file path in `Qt::UserRole`), `m_previewLabel`,
  `m_loadButton`, `m_cancelButton`, `m_selectedPath` (the chosen file).

## Data sources
- `data/saves/*.json` (`QDir::Time` order = newest first).
- Preview: root object with `Party` → `Members[]` (Name, Level, isAlive); entries named
  "Empty Slot"/empty are skipped.

## UI layout
Min 500×400. Title "Select a Party to Load"; list; preview panel (60 min, word-wrapped, sunken);
Load / Cancel.

## Method table
| Method | Responsibility |
|---|---|
| ctor | Title/min size, build list/preview/buttons, wire `itemSelectionChanged` → `onPartySelected`, Load → `onLoadClicked`, Cancel → `onCancelClicked`, `loadPartyList()`. |
| `loadPartyList` | Clear; list `data/saves/*.json` by time; add rows with the full path in `UserRole`. |
| `onPartySelected` | Read the selected JSON; if `Party.Members` exists, build "Party: a, b (deceased) … Members: n | Avg Level: x"; else "No party members found" / "Invalid save file" / "Cannot read file". |
| `onLoadClicked` | If a path is selected, `accept()` (does NOT load — the host uses `selectedPartyPath()`). |
| `onCancelClicked` | `reject()`. |
| `selectedPartyPath()` | Return the chosen file path. |

## Data flow
- Read: `data/saves/*.json` → list; selection → parse → preview.
- Commit: `accept()` + `m_selectedPath` for the caller.

## Signals / slots
List `itemSelectionChanged` → `onPartySelected`; Load/Cancel → handlers.

## Error handling / edge cases
- Missing/corrupt/unreadable file → specific preview messages, no crash.
- Empty party or "Empty Slot"-only entries → "No party members found".
- Load does not perform the actual load; that is the host's job using `selectedPartyPath()`.

## Integration
- Operates on `data/saves/` (the same namespace Assemble Party's autosave writes to).
- Pairs with Assemble Party (save) and the main-game load flow.

## Verification
- `make` + `make check`.
- Manual: list populates newest-first; preview shows members/avg level and marks deceased; Load returns the path via `selectedPartyPath()`.
- Note: no in-dialog loading — verify the host applies `selectedPartyPath()`.