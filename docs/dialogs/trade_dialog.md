# `TradeDialog`

`src/bank_dialog/TradeDialog.cpp` (155 lines) — a lightweight in-memory inventory↔bank transfer
used by `BankDialog`'s "Trade Items" button. It edits two `QStandardItemModel`s and, on Close,
writes the **player side** back to GSM (the bank-side persistence is commented out, so this
dialog is not the authoritative saver — `BankDialog` is).

## Purpose
Quick item transfer between the active character and the bank vault without leaving the bank.

## State
- Constructor-injected models: `QStandardItemModel *playerItemModel`, `*bankItemModel`.
- Widgets: `playerListView`, `bankListView`, Deposit/Withdraw buttons, Close & Save.
- The player model is populated from `Party[ActiveCharacterIndex].Inventory` (string list);
  the bank model is populated from `getBankInventory()` only in the (commented) path — **the
  bank model is left empty on construction** in this file.

## Data sources / sinks
- Read: `gsm->getGameValue("ActiveCharacterIndex")`, `Party[idx].Inventory` (string list).
- Write (player, on close): rebuild `QList<HeldItem>` (name + `M4E97` from `ItemDatabase`) → `gsm->setCharacterInventory(activeIdx, …)`.
- Bank write is **commented out** (`//gsm->setBankInventory(updatedBankItems);`).

## UI layout
Min 600×400. Title "Item Trade: Player <-> Bank"; body = Your Inventory list | (Deposit / Withdraw
buttons) | Bank Vault list; centered "Close & Save Trade".

## Method table
| Method | Responsibility |
|---|---|
| ctor | Null-check the models (return if invalid); clear both; populate the player model from the active character's `Inventory` string list; leave the bank model empty (the `getBankInventory` loop is commented out); `setupUi`; `createConnections`. |
| `setupUi` | Build the title, the three-column HBox (player list | buttons | bank list), and the centered close button. |
| `createConnections` | Deposit/Withdraw/Close → their slots. |
| `moveSelectedItem(sourceView, sourceModel, destModel)` | Take the current row's item from source and append to dest; warn if nothing is selected. |
| `on_depositItemButton_clicked` | `moveSelectedItem(playerListView, playerItemModel, bankItemModel)`. |
| `on_withdrawItemButton_clicked` | `moveSelectedItem(bankListView, bankItemModel, playerItemModel)`. |
| `on_closeButton_clicked` | Rebuild the player `QList<HeldItem>` from `playerItemModel` (resolving `M4E97` via `ItemDatabase`) → `setCharacterInventory(activeIdx, …)`; bank sync is commented out; `accept()`. |
| `~TradeDialog` | Default. |

## Data flow
- Open: GSM `Party[active].Inventory` → player model (bank model empty).
- Move: take/append between models (memory only).
- Close: player model → `QList<HeldItem>` → `setCharacterInventory` → accept.

## Signals / slots
Button clicks → deposit/withdraw/close; selection is via `QListView::currentIndex`.

## Error handling / edge cases
- Null models → constructor returns early (dialog appears with no UI).
- Bank model starts empty (the bank load is commented out) — deposit still works (moves into an empty bank view), but withdraw has nothing until reloaded, and the bank is not persisted here.
- Unknown item names yield `M4E97 == 0` (name-only `HeldItem`).
- Closing persists only the player side; do not treat this as the vault's source of truth (use `BankDialog` for that).

## Integration
- Shares the two models with `BankDialog` (passed by pointer); on accept the bank repopulates from GSM.
- Writes `Character::inventory` via `setCharacterInventory`.

## Verification
- `make` + `make check`.
- Manual: deposit/withdraw move rows; Close writes the player inventory; note the bank side is not persisted by this dialog.
- Regression: no items lost on the player side after a round trip through Close.