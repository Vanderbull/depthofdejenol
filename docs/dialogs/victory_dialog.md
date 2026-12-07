# `VictoryDialog`

`src/victory_dialog/VictoryDialog.cpp` (75 lines) — the frameless, always-on-top victory screen:
a gold title, white body paragraphs, an optional "New Game Plus" button (final victory) and a
"Return to Menu" button, with a 1-second opacity fade-in on a dark navy background.

## Purpose
Display a victory/end-state: title + paragraphs, and (for the final win) offer New Game Plus or
return to the menu.

## State
- Widgets: `m_titleLabel` (Georgia 28 bold, gold `#FFD700`, centered), `m_bodyLabel`
  (Georgia 16, white, centered, word-wrapped, paragraphs joined by blank lines), optional
  `m_ngPlusBtn` ("New Game Plus", only when `isFinalVictory`), `m_quitBtn` ("Return to Menu").
- Window: `Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint`, min 600×400, 40px margins, 20px spacing.
- Fade-in: `QGraphicsOpacityEffect` set to 0 then animated 0→1 over 1000 ms in a `QSequentialAnimationGroup`.

## Data sources
- Constructor args: `title`, `paragraphs` (QStringList, joined with "\n\n"), `isFinalVictory`.
- No GSM, no files.

## UI layout
Centered title, centered wrapped body, button row (NG+ if final, then Return to Menu), dark
`#0A0A1E` window palette.

## Method table
| Method | Responsibility |
|---|---|
| ctor(title, paragraphs, isFinalVictory, parent) | Set frameless/stay-on-top/min size, build labels + buttons, connect NG+ → `startNewGamePlus` and Quit → `accept()`, apply the fade-in animation, set the dark palette. |

## Data flow
Purely presentational. NG+ triggers `startNewGamePlus` (slot declared in the header; the game
handles the actual restart). Return to Menu → `accept()`.

## Signals / slots
`m_ngPlusBtn::clicked` → `startNewGamePlus` (connected twice — see caveats); `m_quitBtn::clicked` → `QDialog::accept`.

## Error handling / edge cases
- `startNewGamePlus` is declared/connected but the restart logic lives elsewhere; the duplicate connection (once inside the `if (isFinalVictory)` block, once in the following `if (m_ngPlusBtn)`) is redundant but harmless.
- Frameless + stay-on-top means no title bar/close button — the only exit is the Return to Menu button (or the OS).
- Body text is HTML-unsafe if `paragraphs` contain markup (rendered as-is).

## Integration
- Shown on victory; NG+ presumably restarts via the slot. No persistent state.

## Verification
- `make` + `make check`.
- Manual: final victory shows the NG+ button; non-final does not; fade-in plays; Return to Menu closes; NG+ triggers the restart path (verify the slot's target).