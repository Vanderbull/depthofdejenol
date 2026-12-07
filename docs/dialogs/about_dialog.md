# `AboutDialog`

`src/about_dialog/AboutDialog.cpp` (53 lines) — the About/credits box: fixed 650×500, a scroll
area with a rich-text block (title + "Credits: Coded by Rixxter") and an OK button (default).
No version lookup, no game-state access.

## Purpose
Show the game title and credits.

## State
- Widgets: a `QScrollArea` (resizable, no frame) containing a `QWidget` with a `QVBoxLayout`
  holding `infoText` (rich text, word-wrapped, top-aligned) and a stretch; an OK button
  (default) centered in an HBox.

## Data sources
- Hardcoded `aboutText`: `<h2>DEPTH OF DEJENOL: BLACKLANDS</h2><p><b>Credits:</b> Coded by Rixxter</p>`.
- No `getGameVersionInfo`, no game-state-manager access.

## UI layout
Fixed 650×500; scroll area (expands) + OK button row (stretched, OK at the right).

## Method table
| Method | Responsibility |
|---|---|
| ctor | Title "Depth of Dejenol: Blacklands", fixed size, clear the context-help button flag, `setupUi`. |
| `setupUi` | Build the scroll area + content label + OK button; wire OK → `accept()`. |
| `~AboutDialog` | Default. |

## Data flow
None (static text). OK → `accept()`.

## Signals / slots
OK `clicked` → `QDialog::accept`.

## Error handling / edge cases
- Fixed size; the scroll area accommodates longer text.
- No dynamic data, so no failure modes.

## Integration
- Standalone credits dialog.

## Verification
- `make` + `make check`.
- Manual: OK closes; content scrolls if it overflows.
- Note: the repo-eval report claiming a `getGameVersionInfo` null-check here is **incorrect** — that method does not exist in this file (see `repo-eval/reports/src__about_dialog__AboutDialog.cpp.md`).