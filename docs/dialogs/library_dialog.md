# `LibraryDialog`

`src/library_dialog/library_dialog.cpp` (383 lines) — the library of knowledge. Three
categories (Magic Books / Monsters / Items) loaded from converter CSVs, a live search filter,
an inspector pane, and an "Add New Entry" editor (in-memory only).

## Purpose
Read reference material: spells, monsters, and items, grouped by category, searchable, with a
description pane. (Also exposes an in-memory add-entry affordance, but nothing is persisted.)

## State
- `QMap<QString, QMap<QString, QString>> knowledgeBase` — category → (name → HTML description).
- Widgets: `headerLabel`, `categoryComboBox` (Magic/Monsters/Items), `searchField`,
  `bookList` (max 250), `descriptionText` (read-only `QTextEdit`), `addItemButton`, `closeButton`,
  `countLabel`.

## Data sources
- `tools/monsterconverter/data/MDATA5.csv` → Monsters (att/def/id/hits/numGroups/picID/resistances/flags/stats/items…).
- `tools/spellconverter/data/MDATA2.csv` → Magic Books (Level/Class/damage1-2/ReqInt/ReqWis).
- `tools/itemconverter/data/MDATA3.csv` → Items (price/cursed/att/def/swings/StrReq/DexReq).
- Parsing: header→index map, then a simple `line.split(',')` (note: no quote handling — commas inside fields would corrupt rows).

## UI layout
Fixed 650×500. Header; row with Category combo + Search field; body = list (250) | description;
bottom = Add New Entry | Close Library | contents count ("Library Contents: N Spells | M Creatures | K Items").

## Method table
| Method | Responsibility |
|---|---|
| ctor | `loadKnowledge`, `setupUI`, default category = Magic, select first item. |
| `setupUI` | Build header/controls/body/bottom; wire list selection, close, add, category change (clears search), search text. |
| `loadKnowledge` | Clear `knowledgeBase`; for each CSV call a `loadCSV` lambda that maps headers→indices, reads rows, and inserts `descFormatter(parts, columnMap)` under the category. Three formatters render monster/spell/item details as HTML. |
| `updateList(category)` | Rebuild `bookList` from the category map, apply the current search filter, select/select-first visible item, or show a "corrupt/missing" error if the category is absent. |
| `updateCountLabel` | Populate the bottom counts from the three category sizes. |
| `onItemSelected(item)` | Look up the name in the current category and render `<h2>name</h2><p>desc</p>` into the pane. |
| `onCategoryChanged(name)` | `updateList(name)`. |
| `onSearchTextChanged(text)` | Hide/show rows by case-insensitive substring; if the current row is hidden, select the first visible (and show it) or clear. |
| `onAddItemClicked` | Three-step input (category, name, description); refuse duplicates; insert into `knowledgeBase`; update counts; switch category/select the new row. (In-memory only — not saved.) |
| `onCloseClicked` | `accept()`. |

## Data flow
- Startup: CSVs → `knowledgeBase` → list/description.
- Search/category → filter/rebuild the list.
- Add (in-memory) → map + counts + selection.

## Signals / slots
List `currentItemChanged` → `onItemSelected`; combo `currentIndexChanged` (lambda) → clear search + `onCategoryChanged`; search `textChanged` → `onSearchTextChanged`; buttons → add/close.

## Error handling / edge cases
- Missing CSV → category simply has no entries (logged via qDebug), not a crash.
- Absent category → "Knowledge Base … corrupt or missing" in the pane.
- Search auto-selects the first visible row and refreshes the description.
- CSV split is naive (no quoted-comma support) — a data-format caveat.
- Add-Entry is not persisted (lost on close).

## Integration
- Read-only against the converter CSVs; shares the item/monster domain with Bestiary (separate load) and ItemDatabase.

## Verification
- `make` + `make check`.
- Manual: switch categories (counts update), search filters and auto-selects, add an entry (appears, then disappears on reopen).
- Note the CSV parser limitation if data gains quoted commas.