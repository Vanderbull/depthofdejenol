# `ConfinementAndHoldingDialog`

`src/confinement_dialog/ConfinementDialog.cpp` — the Holding & Confinement store:
bind companions, identify/realign/sell them, and buy companions. The shop is a catalog of
ALL monsters in the game (MDATA5); every action uses real monster data and gold, and ownership
persists in the save (`OwnedCompanions`).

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
- Shop: a catalog of every MDATA5 monster (+ ghost hound) with market price and owned count (`getMonsterData()` + `getOwnedCompanions()`).
- Pending dungeon exit: `GhostHoundPending` bool → own a `Ghost hound` (`addOwnedCompanion`) and clear the flag on open (`initializeGameState`).

## UI layout
850×650, fixed font. Left column: "Bind Companions" group (Comp., Cost, Bind) and
"Identify, Realign & Sell Companions" group (Comp., Value, GNE/Info/Sell/ID buttons, ID Cost).
Right column: "Buy Companions" group (G N E header, stock list, Companion/Cost fields, BUY/INFO,
Search field) plus Exit.

## Method table
| Method | Responsibility |
|---|---|
| ctor | `applyThemeAndWindowSettings`, `setupUi`, `initializeGameState` (flush pending Ghost hound → own it), `populateStockList`, `connectSignalsAndSlots`. |
| `applyThemeAndWindowSettings` | Title, fullscreen city size, fixed 10pt font. |
| `initializeGameState` | If `GhostHoundPending`, `addOwnedCompanion("Ghost hound", 1)` and clear the flag. |
| `populateStockList` | Rebuild the buy list as a catalog of ALL monsters from `getMonsterData()` (plus a ghost-hound entry if absent); each item carries the name (UserRole) and buy cost (UserRole+1) and shows `name   cost   (owned N)`. |
| `connectSignalsAndSlots` | Wire bind/identify/sell/realign/buy/info buttons, search text, list selection → `updateBuyFieldsFromList`, exit → accept. |
| `createLeftColumn` / `createRightColumn` | Build the two column widgets (used by `setupUi`). |
| `bindCompanion` | Spend gold (entered cost or market price) → `addOwnedCompanion`; refreshes list. |
| `identifyCompanion` | Look up the monster, show real stats + market/sell value in the value field and a message. |
| `identifyCompanionGNE` | Show the monster's gold value (G N E). |
| `sellCompanion` | Requires ownership; pays sell value (half of buy), decrements owned; refreshes list. |
| `realignCompanionID` | Charges the ID cost (if any), then re-shows the monster's value. |
| `buyCompanion` | Spend market price → `addOwnedCompanion`; refreshes list (no more stock row-delete). |
| `showCompanionInfo` | Show stats + buy/sell/owned for the selected monster. |
| `searchCompanion` | Case-insensitive substring filter on the catalog. |
| `updateBuyFieldsFromList` | Read name/cost from item data (UserRole/UserRole+1), not text parsing; enable BUY/INFO. |
| `findMonster` / `monsterBuyCost` / `monsterSellValue` / `monsterStatsText` | Helpers: exact+case-insensitive lookup in MDATA5; price = max(1, goldFactor)*10 (ghost hound 75000, else 1000); sell = buy/2; stats text. |

## Data flow
- Read: GSM stock → list; selection → parsed name/cost → read-only fields.
- Buy/Bind: `spendPartyGold(cost)` then `addOwnedCompanion`; Sell: requires ownership, `addGold(sellValue)` then `removeOwnedCompanion`. Persisted via `OwnedCompanions` in the save.
- Open: pending Ghost hound folded into stock.

## Signals / slots
Buttons/text-changed/selection-changed → the handlers above; Exit → `accept()`.

## Error handling / edge cases
- Buy/Bind/Sell validate gold (`spendPartyGold` fails → warning) and ownership (Sell on unowned → warning); unknown names → "Unknown companion".
- The buy list is a live catalog of all 401 monsters + ghost hound, rebuilt after buy/sell so owned counts never drift.
- `clearOwnedCompanions()` runs on new game so companions don't leak into a fresh save.
- `GhostHoundPending` is the bridge from dungeon confinement to the holding stock.

## Integration
- Reads/writes GSM confinement stock; consumes the same `HeldItem`/companion model concepts as the sheet and morgue.
- The "Holding & Confinement" service referenced by the manual maps here.

## Verification
- `make` + `make check`.
- Manual: buy reduces stock; search filters; open after a pending hound shows the hound.
- Manual: buy/bind/sell/identify across many monsters (incl. multi-word names); owned counts update and persist through save/load; new game clears companions.