# `ConfinementAndHoldingDialog`

`src/confinement_dialog/ConfinementDialog.cpp` (315 lines) — the Holding & Confinement store:
bind companions, identify/realign/sell them, and buy companions from the stock list. Several
actions are currently informational stubs backed by the stock map.

## Purpose
Manage bound companions: acquire (buy), bind (cost), identify (value/GNE), realign ID, and
sell — all against the confinement stock held in GSM (`getConfinementStock` / `incrementStock` /
`decrementStock`).

## State
- Left column: `bindCompLineEdit`/`bindCostLineEdit`/`bindButton`; `identifyCompLineEdit`,
  `identifyValueLineEdit` (read-only), `identifyGneButton`, `identifyInfoButton`,
  `identifySellButton`, `identifyIdButton`, `identifyIdCostLineEdit`.
- Right column: `buyCreatureListWidget` (stock list), `buyCompanionLineEdit`/`buyCostLineEdit`
  (read-only), `buyButton`/`buyInfoButton`, `searchLineEdit`, `exitButton`, `gneLabel`.
- Stock: `gsm->getConfinementStock()` (`QMap<QString,int>`), mutated by `incrementStock`/`decrementStock`.

## Data sources
- Stock: GSM confinement map (name → count/price text).
- Pending dungeon exit: `GhostHoundPending` bool → `incrementStock("Ghost hound")` and clear the flag on open (`initializeGameState`).

## UI layout
850×650, fixed font. Left column: "Bind Companions" group (Comp., Cost, Bind) and
"Identify, Realign & Sell Companions" group (Comp., Value, GNE/Info/Sell/ID buttons, ID Cost).
Right column: "Buy Companions" group (G N E header, stock list, Companion/Cost fields, BUY/INFO,
Search field) plus Exit.

## Method table
| Method | Responsibility |
|---|---|
| ctor | `applyThemeAndWindowSettings`, `setupUi`, `initializeGameState` (flush pending Ghost hound), `populateStockList`, `connectSignalsAndSlots`. |
| `applyThemeAndWindowSettings` | Title, resize 850×650, fixed 10pt font. |
| `initializeGameState` | If `GhostHoundPending`, `incrementStock("Ghost hound")` and clear the flag. |
| `populateStockList` | Rebuild the buy list from `getConfinementStock()` keys. |
| `connectSignalsAndSlots` | Wire bind/identify/sell/realign/buy/info buttons, search text, list selection → `updateBuyFieldsFromList`, exit → accept. |
| `createLeftColumn` / `createRightColumn` | Build the two column widgets (used by `setupUi`). |
| `bindCompanion` | Info + qDebug only (no binding logic). |
| `identifyCompanion` | Info + sets `identifyValueLineEdit` to a fixed "100g 50e 20n" string. |
| `identifyCompanionGNE` | Info only. |
| `sellCompanion` | Info only. |
| `realignCompanionID` | Info only (reports cost field). |
| `buyCompanion` | Decrement stock for the selected name, delete the list item, clear fields (no payment). |
| `showCompanionInfo` | Info only. |
| `searchCompanion` | Case-insensitive substring filter on the stock list. |
| `updateBuyFieldsFromList` | Parse "Name <cost> …" (regex `^(.+?)\s+(\d+)\s+`, fallback split) into the read-only fields; enable BUY/INFO. |

## Data flow
- Read: GSM stock → list; selection → parsed name/cost → read-only fields.
- Buy: `decrementStock(name)` (and drop the row) — note: no gold check.
- Open: pending Ghost hound folded into stock.

## Signals / slots
Buttons/text-changed/selection-changed → the handlers above; Exit → `accept()`.

## Error handling / edge cases
- Most left-column actions are placeholders (dialog + debug), not functional — the UI advertises identify/sell/realign/bind but the logic is unimplemented.
- Buy does not validate funds or a selected item (`selectedCreature` empty → return).
- `delete buyCreatureListWidget->currentItem()` on buy removes the row without repopulating stock from GSM (list can drift from `getConfinementStock` until reopen).
- `GhostHoundPending` is the bridge from dungeon confinement to the holding stock.

## Integration
- Reads/writes GSM confinement stock; consumes the same `HeldItem`/companion model concepts as the sheet and morgue.
- The "Holding & Confinement" service referenced by the manual maps here.

## Verification
- `make` + `make check`.
- Manual: buy reduces stock; search filters; open after a pending hound shows the hound.
- Note: real bind/identify/sell are TODO — cover when implemented.