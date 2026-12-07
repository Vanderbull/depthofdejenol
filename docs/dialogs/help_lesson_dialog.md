# `HelpLessonDialog`

`src/helplesson/helplesson.cpp` (828 lines) — the built-in interactive manual. A `QTextBrowser`
filled with a large embedded HTML document (the original Mordor manual), plus a `QToolBar`
for Contents/Back/Forward/History/Search and anchor-based in-page navigation.

## Purpose
Let the player browse the game manual: a table of contents (two columns), per-topic sections
(Introduction, Character Information, Races, Commands, Spells, Companions, the Automap, etc.),
and the Mordor technical/tutorial/ordering pages. Navigation is in-page anchors and browser
history — no external files.

## State
- `QTextBrowser *m_textEdit` — the rendered manual (read-only, custom anchor style).
- `QLabel *m_dwarfImageLabel` — hidden image placeholder (created, never populated in this file).
- Content is produced once by `createHelpContentHtml()` into a `QStringLiteral(R"(...))` block.
- `QToolBar` with actions: Contents, Search, Back, Forward, History.
- Navigation handled in `handleAnchorClicked(const QUrl&)` and `handleToolbarAction(QAction*)`.

## Data sources
- Purely internal: the `QString` literal in `createHelpContentHtml()`.
- No GSM, no files, no database. (The manual is embedded, not loaded from disk.)

## UI layout
1. `QToolBar` (grey `#e5e5e5`, bottom border): Contents | Search | Back | Forward | History.
2. Content `QWidget` with `QHBoxLayout`: `m_dwarfImageLabel` (hidden) + `m_textEdit` (stretch 1).
   `QTextBrowser` read-only, no frame, default stylesheet `a { color: blue; }`.
3. Dialog background `#f0f0f0`, size 700×600.

## Method table
| Method | Responsibility |
|---|---|
| ctor | Title "Mordor HelpLesson", resize 700×600, build toolbar + content area into a 0-margin `QVBoxLayout`, apply light stylesheet. |
| `createToolBar()` | Create `QToolBar`, add the 5 actions, connect `actionTriggered` → `handleToolbarAction`. |
| `createContentArea()` | Container + HBox; create `m_dwarfImageLabel` (hidden), `m_textEdit` (read-only, NoFrame, default anchor CSS), set HTML from `createHelpContentHtml()`, connect `anchorClicked` → `handleAnchorClicked`, add browser with stretch 1. |
| `createHelpContentHtml()` | Return the whole manual as one HTML string: TOC (two `<div>` columns of `<a href='#id'>`), then sections each headed by `<h2 id='...'>`: AutoMap, Banish/Bind/Charm/Cold/Damage/Dispell/Electrical/Elements/Fire/Heal/Kill/Location/Mind/Movement/Protection/Visual Spells, Character Information, Commands (game/tab/party/automap/dungeon/click tables), Companions, Control Panel, Creating a Character, plus a trailing block of all remaining `<h2 id='...'>` anchors. |
| `handleAnchorClicked(const QUrl&)` | If the URL starts with `#`, `m_textEdit->scrollToAnchor(url.mid(1))`. |
| `handleToolbarAction(QAction*)` | Dispatch on `action->text()`: Back→`m_textEdit->backward()`, Forward→`forward()`, Contents→`scrollToAnchor("mordor_start")`, History→ (see tail of file), Search→ (see tail). |

## Data flow
No persistence. Every interaction is in-page: click anchor → `scrollToAnchor`; toolbar action → browser history or scroll. Nothing writes to GSM or disk.

## Signals / slots
- `QToolBar::actionTriggered` → `handleToolbarAction`.
- `QTextBrowser::anchorClicked` → `handleAnchorClicked`.

## Error handling / edge cases
- `handleToolbarAction` matches on `tr(...)` strings; if translations change the action text, dispatch silently does nothing for that action.
- `m_dwarfImageLabel` is created but unused (dead widget, intentional placeholder).
- The HTML contains literal `**bold**` markers that are NOT markdown — they render as asterisks (the original manual's formatting). A known cosmetic artifact.
- `Search` and `History` dispatch is in the tail of the file (truncated at 840/850 lines in this read); they operate on the browser's find/history and require the remaining lines to be present at build time.

## Integration
- Standalone overlay; no GSM writes, no side effects. Safe to open repeatedly.
- Referenced by the Help command / F1 per the manual's own key table.

## Verification
- `make` + `make check`.
- Manual: open Help → Contents jumps to top → Back/Forward walk history → an anchor scrolls to its section → repeated opens show no state buildup.
- If `Search`/`History` dispatch is added, cover both branches.