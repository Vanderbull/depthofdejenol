# `BankDialog`

`src/bank_dialog/BankDialog.cpp` (461 lines) — the city bank. Deposit/withdraw gold
(including All / Pool & Deposit / party variants) and transfer items between the active
character's inventory and the bank vault, persisting both back to GSM after each move.

## Purpose
Two-part vault: (1) gold ledger (wallet ↔ `BankedGold`), and (2) an item vault
(`getBankInventory` / `setBankInventory`) that mirrors `TradeDialog`'s logic but with full
persistence after every item move.

## State
- Models: `QStandardItemModel itemModel` (bank vault), `playerItemModel` (active character's inventory).
- Widgets: title, `statusLabel`, deposit/withdraw line edits + All buttons, item-transfer columns
  (`playerListView` ← `itemListView` with Deposit/Withdraw buttons), party-action buttons
  (Pool & Deposit, Party Deposit, Party Pool & Deposit), `infoButton` (opens `TradeDialog`),
  `exitButton`.
- Connections to GSM `gameValueChanged` for `BankedGold` / `CurrentCharacterGold` / `PlayerGold`.
- Signals emitted: `depositGold(qlonglong)`, `withdrawGold(qlonglong)`, `itemDeposited(QString)`, `itemWithdrawn(QString)`.

## Data sources
- Wallet: `gsm->getPartyGold()`; bank: `gsm->getGameValue("BankedGold")`; free slots:
  `gsm->getGameValue("BankSlotsFree")` (defaults to 24 on first use).
- Item vault: `gsm->getBankInventory()` / `setBankInventory(QList<HeldItem>)`.
- Active inventory: `gsm->getGameValue("Party")[idx]["Inventory"]` / `setCharacterInventory(idx, …)`.
- Item ids resolved via `ItemDatabase::byName(...).id` into `HeldItem::M4E97`.

## UI layout
Grid: title row; status row; gold deposit (label + line + All) and withdraw (label + line + All);
item-transfer block (Your Inventory list | buttons | Bank Vault list); party actions
(Pool & Deposit, Party Deposit, Party Pool & Deposit); bottom-right (Trade Items, Exit).

## Method table
| Method | Responsibility |
|---|---|
| ctor | Create the two models; default `BankSlotsFree` to 24 if absent; `setupUi`; `createConnections`; subscribe to gold changes; populate both inventories and the status line. |
| `setupUi` | Build the grid layout and all widgets/buttons. |
| `createConnections` | Wire All buttons, line-edit `editingFinished` → value handlers, item deposit/withdraw, vault selection change, party buttons, info/exit. |
| `getPlayerGold` / `getBankedGold` / `getFreeSlots` | Read-only GSM accessors. |
| `updateAccountStatus(player, bank, slots)` | Render `Wallet: X gold | Vault: Y gold | Slots Free: Z`. |
| `populatePlayerInventory` | Rebuild `playerItemModel` from the active character's `Inventory` string list. |
| `populateBankInventory` | Rebuild `itemModel` from `getBankInventory()` (names). |
| `on_depositAllButton_clicked` | Move all party gold → bank; emit `depositGold`; refresh. |
| `on_withdrawAllButton_clicked` | Move all bank gold → party; emit `withdrawGold`; refresh. |
| `on_poolAndDepositButton_clicked` | Pool party gold into the bank (spend + set bank); emit `depositGold`. |
| `on_partyDepositButton_clicked` | Info placeholder ("Depositing only Party-tagged items."). |
| `on_partyPoolAndDepositButton_clicked` | Pool + deposit party gold; no signal. |
| `on_infoButton_clicked` | Open `TradeDialog(playerItemModel, itemModel)`; on accept repopulate both + status. |
| `updateDepositValue(text)` | Parse; if ≤ wallet, spend + add to bank, emit, refresh; else warn (insufficient). |
| `updateWithdrawValue(text)` | Parse; if ≤ bank, subtract bank + add to party, emit, refresh; else warn. |
| `handleItemSelectionChanged` | Debug-log the selected vault item. |
| `on_depositItemButton_clicked` | Move selected inventory item into the vault model; rebuild `HeldItem` lists with `M4E97`; `setBankInventory` + `setCharacterInventory`; emit `itemDeposited`; inform. |
| `on_withdrawItemButton_clicked` | Move selected vault item into the inventory model; persist both; emit `itemWithdrawn`; inform. |

## Data flow
- Gold: edit/All → validate against wallet or vault → `spendPartyGold`/`addPartyGold` + set `BankedGold` → emit + refresh. `depositAll`/`withdrawAll`/`pool` are convenience wrappers over the same arithmetic.
- Items: move a row between models → re-derive `QList<HeldItem>` (resolving `M4E97`) → `setBankInventory` + `setCharacterInventory` → inform.
- Trade: `TradeDialog` edits the same two models in memory and persists on its own Close; on accept the bank repopulates.

## Signals / slots
Button/line-edit signals → the handlers; GSM `gameValueChanged` → `updateAccountStatus`. Outbound signals `depositGold`/`withdrawGold`/`itemDeposited`/`itemWithdrawn` for the host to react to.

## Error handling / edge cases
- Deposit/withdraw validate against the correct balance and warn on insufficient funds or non-numeric input.
- `Party Deposit` is a stub (no party-tagging logic implemented).
- Item moves persist `HeldItem` ids; if an item name is unknown to `ItemDatabase`, `M4E97` stays 0 (name-only).
- `TradeDialog`'s bank sync is partially commented out (only the player side is written there); this bank dialog is the authoritative path for vault persistence.
- Free slots are read but not enforced on item deposit.

## Integration
- Shares the item-transfer models with `TradeDialog` (passed by pointer), so closing trade returns control here.
- Writes `BankedGold`, vault inventory, and active character inventory — all GSM-persisted.

## Verification
- `make` + `make check`.
- Manual: deposit/withdraw All and exact amounts; deposit an item then confirm the vault model and the save file both reflect it; withdraw returns it; open Trade Items and round-trip an item.
- Regression: no item loss between the two lists after a round trip.