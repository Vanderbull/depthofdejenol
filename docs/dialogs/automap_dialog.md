# `AutomapDialog`

`src/automap/automap_dialog.cpp` (262 lines) — the automap: a `MapViewWidget` that paints the
player as an arrow/dot on a 100×100 coordinate space, plus a dialog with a position label,
Hide/Show Party Position, Clear Map, Map Legend, and Close. Movement is keyboard-driven for
the demo (arrow keys move by 2 and face a direction). NOTE: this is a self-contained
mock/dialog — it does not read live dungeon position from GSM.

## Purpose
Provide a map view with a position marker and a facing indicator, plus visibility toggle and
legend. Currently driven by explicit `updatePlayerPosition` calls and local keyboard input.

## State
- `MapViewWidget` (a `QWidget`): `playerX/Y/Z`, `playerFacing`, `playerVisible`; `setPlayerPosition`
  and a `paintEvent` that draws a border, the player dot (8px, `#FF4500`, white 2px pen) and a
  10px direction arrow (N/S/E/W). Coordinates are normalized by `/100`, y flipped.
- `AutomapDialog`: `isPositionVisible`, `currentX=52`, `currentY=89`, `currentZ=3`,
  `currentFacing="NORTH"` (mock), `mapDisplay`, `headerLabel`, `positionLabel`,
  `positionButton`, `clearButton`, `legendButton`, `closeButton`.

## Data sources
- None from GSM/GameState — the position is dialog-local mock data (52, 89, 3, NORTH). Position
  updates come from `updatePlayerPosition(x, y, facing)` (called by the host) or arrow keys.

## UI layout
Fixed 550×600. Header ("Mordor Automap", gold, bottom border); position/status label
(green on `#121212`); `MapViewWidget` (black, `#5D4037` border, min 400×400); button row
(Hide/Show Party Position, Clear Map, Map Legend, Close).

## Method table
| Method | Responsibility |
|---|---|
| `MapViewWidget::setPlayerPosition` | Store x/y/z/facing/visible; `update()`. |
| `MapViewWidget::paintEvent` | Draw border; if not visible draw "Map Data (Position Hidden)"; else normalize x/y by 100, flip y, clamp to 5…w-5/h-5, draw the dot and the facing arrow. |
| `AutomapDialog` ctor | Title, `setupUI`, seed the map with the mock position, update the label, `setFocusPolicy(StrongFocus)`. |
| `updatePlayerPosition(x, y, facing)` | Clamp x/y to 0..100, uppercase facing, update label + map widget. |
| `keyPressEvent` | Arrows move by `STEP=2` and set facing; Escape accepts; unhandled keys pass to the base. |
| `setupUI` | Build header/label/map/button row, apply the dark stylesheet, wire the 4 buttons. |
| `updatePositionLabel` | Render `X/Y/Z | Facing | Marker: VISIBLE/HIDDEN` and toggle the position button text. |
| `onCloseClicked` | `accept()`. |
| `onClearMapClicked` | Info only ("map cleared…"). |
| `onTogglePositionClicked` | Flip `isPositionVisible`, re-render the map + label. |
| `onShowLegendClicked` | Info with the legend text (dot, walls, passages, doors, traps). |

## Data flow
- Position: `updatePlayerPosition` (host) or arrow keys → dialog fields → `mapDisplay` + label.
- Visibility toggle → `setPlayerPosition(..., visible)` → repaint.
- No persistence, no GSM.

## Signals / slots
`keyPressEvent` (override) moves the mock cursor; buttons → the `on_*Clicked` slots.

## Error handling / edge cases
- Coordinates are clamped 0..100 and pixels clamped inside the widget.
- Arrow keys only (no WASD); Escape closes.
- Clear Map is a placeholder (no clearing logic).
- Position is NOT synchronized to the live game — it is mock data until the host calls `updatePlayerPosition`.

## Integration
- Designed to be driven by the host via `updatePlayerPosition`; not yet wired to dungeon position in this file.

## Verification
- `make` + `make check`.
- Manual: arrow keys move the dot/change facing; Hide blanks the map and flips the button text; Legend/Close work.
- Note: integration with real dungeon coordinates is TODO.