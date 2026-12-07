# `JournalDialog`

`src/journal_dialog/JournalDialog.cpp` (227 lines) — the persistent journal. A `data/journal.json`
array of `{timestamp, category, text}` entries, filterable by category (All / Quest / Combat /
Exploration / Notes), with a searchable-looking list + detail pane, "Add Note" (multi-line input
appended and re-saved), and "Clear All" (confirm + delete the file).

## Purpose
Let the player record and read notes/entries, filter them by category, and wipe the journal.

## State
- `QList<JournalEntry> m_entries` (in-memory, loaded from disk).
- Widgets: `m_filterCombo`, `m_entryList` (max 200), `m_entryText` (read-only `QTextEdit`),
  `m_addNoteBtn`, `m_clearBtn`, `m_exitBtn`.

## Data sources
- File `data/journal.json`: a JSON array of objects with `timestamp` (ISO), `category`, `text`.
- Reads: `loadEntries()` (parse into `m_entries`); `allEntries()` (static re-read helper).
- Writes: `addEntry(category, text)` (re-read → append → rewrite the array, creating `data/` if needed);
  `clearAll()` (remove the file).

## UI layout
Min 500×400. Category filter row; list (200) | detail `QTextEdit` (read-only); buttons
Add Note / Clear All / Close.

## Method table
| Method | Responsibility |
|---|---|
| ctor | `setupUi`, `loadEntries`, `refreshList`. |
| `setupUi` | Build the filter combo (All/Quest/Combat/Exploration/Notes), list, detail, buttons; wire list change → `onEntrySelected`, combo change → `onFilterChanged`, buttons. |
| `loadEntries` | Clear `m_entries`; parse `data/journal.json` (array of objects) into `JournalEntry` (ISO timestamp, category, text). |
| `refreshList` | Clear the list; filter by category (empty = All); label `[yyyy-MM-dd] <first 40 chars>`; store the index in `UserRole`; select row 0. |
| `onEntrySelected(item)` | Look up by index; render `<b>date</b> — category<br><br>text` as HTML. |
| `onFilterChanged` | `refreshList`. |
| `onAddNoteClicked` | Multi-line input; on non-empty, `addEntry("Notes", text)`, reload, refresh. |
| `onClearClicked` | Confirm "Delete all journal entries?"; clear memory, remove the file, refresh, clear the detail pane. |
| `onExitClicked` | `accept()`. |
| `addEntry(category, text)` | Build a `JournalEntry` with `QDateTime::currentDateTime()`; re-read the file into a local list; append; rewrite the whole array (creating `data/`). |
| `allEntries()` | Re-read the file and return a fresh list. |
| `clearAll()` | Remove the file. |

## Data flow
- Startup: `data/journal.json` → `m_entries` → list.
- Add: input → `addEntry` (read-modify-write the file) → reload → refresh.
- Filter: combo → `refreshList`.
- Clear: confirm → remove file → clear memory/UI.

## Signals / slots
List `currentItemChanged` (lambda) → `onEntrySelected`; combo change → `onFilterChanged`; buttons → add/clear/exit.

## Error handling / edge cases
- Missing/corrupt JSON → empty list (no crash).
- Add-Notes writes the whole array each time (read-modify-write); concurrent writers would race (not expected for a single-user dialog).
- Clear All deletes the file outright (no archive); the list empties.
- The Add Note path hardcodes category "Notes" (no category picker for new notes).

## Integration
- The canonical append point for the rest of the game (`QuestBoardDialog`, `GeneralStore` identify/uncurse, Seer, etc. call `JournalDialog::addEntry`).
- `allEntries()`/`clearAll()` are public helpers for tests/hosts.

## Verification
- `make` + `make check`.
- Manual: add a note (file grows), filter by category, clear (file removed), reopen reloads.
- Regression: add after clear starts from an empty array.