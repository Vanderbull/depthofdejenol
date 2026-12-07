# `InventoryDialog`

`src/inventory_dialog/inventorydialog.cpp` (309 lines) — the active character's inventory:
three tabs (Inventory / Equipped / Spells) with equip, unequip, use, drop, info, and identify,
plus an effective-stats panel showing base vs. modified six abilities.

## Purpose
Let the player inspect and manage the active character's carried items and equipment, use
consumables/food, drop, identify (10 GP), and read item statistics.

## State
- `QTabWidget tabWidget` with three pages; `inventoryList`, `equippedList`, `spellsList`
  (`QListWidget`); action buttons `equipButton`, `unequipButton`, `useButton`, `dropButton`,
  `infoButton`, `identifyButton`; `effectiveStatsLabel`; `itemInfoMap` (two fallback descriptors).
- GSM `gameValueChanged("party_data")` → `loadInventoryData`.
- `initializeItemData()` seeds `itemInfoMap` with "Short Sword" and "Leather Armor" fallbacks.

## Data sources
- Active character: `gsm->getCurrentCharacter()` / `getCurrentCharacterIndex()` / `getPartyMembers()[idx]`.
- Item metadata: `gsm->itemData()` (maps), `ItemDatabase` (`byName`, `ItemDef` with type/slot/att/def/
  price/strMod…/reqs/cursed/nHands).
- Mutations: `gsm->equipItem/unequipItem/removeItemFromInventory/useConsumable`, `Character::eatFood`,
  `gsm->spendPartyGold(10)`, `item.identified = true` (via the member list).
- Effective stats: `Character::effectiveStrength/Intelligence/Wisdom/Constitution/Charisma/Dexterity` vs. the base fields.

## UI layout
Fixed 700×500. Left: `QTabWidget` (Inventory / Equipped / Spells), each a `QListWidget`.
Right: vertical button column (Equip, Unequip, Use, Drop, Info, Identify) then an
"Effective Stats" panel (STR/INT/WIS/CON/CHA/DEX each as `eff (base)`).

## Method table
| Method | Responsibility |
|---|---|
| ctor | Title/fixed size, `initializeItemData`, `setupUi`, `loadInventoryData`, subscribe `party_data` → reload. |
| `setupUi` | Build tabs/lists/buttons/effective-stats panel; wire the 6 buttons. |
| `loadInventoryData` | Rebuild inventory list (prefixing unidentified with "Unknown ") and equipped list; refresh effective stats. |
| `updateEffectiveStatsPanel` | Render each ability as `effective (base)`. |
| `itemTooltip(itemName)` | Build an HTML tooltip from `ItemDef`: type/slot/att/def/price, ability mods, requirements, cursed, two-handed. (Not wired to a signal in this file — available for list tooltips.) |
| `initializeItemData` | Seed the two fallback descriptors. |
| `onEquipButtonClicked` | `gsm->equipItem(activeIdx, invRow, reason)`; reload or warn with reason. |
| `onUnequipButtonClicked` | `gsm->unequipItem(activeIdx, slotRow, reason)`; reload or warn. |
| `onDropButtonClicked` | Refuse unless on the Inventory tab; `gsm->removeItemFromInventory(activeIdx, invRow, reason)`; reload or warn. |
| `onInfoButtonClicked` | Look up the current tab's item in `gsm->itemData()`; dump all fields (skipping `DataType`/empty) or the fallback descriptor. |
| `onUseButtonClicked` | Route to `Character::eatFood` if the slot is food, else `gsm->useConsumable`; report the effect string; reload. |
| `onIdentifyButtonClicked` | Refuse if already identified; require 10 GP; spend; set `identified`; reload. |

## Data flow
- Render: GSM character → lists + effective-stats panel.
- Equip/Unequip/Drop/Use/Identify → GSM mutators (or the member's `HeldItem`) → reload + (for identify) journal-free UI refresh.
- `party_data` change → full reload (keeps tabs in sync).

## Signals / slots
Six button clicks → handlers; GSM `gameValueChanged("party_data")` → reload.

## Error handling / edge cases
- Drop on the Equipped/Spells tab is blocked with "Unequip the item before dropping it." (cursed items cannot be dropped — handled in GSM).
- Use distinguishes food (eat) from consumables; the effect string is shown to the player.
- Identify costs a flat 10 GP and is refused with a funds message.
- Info falls back to `itemInfoMap` when the item is absent from `itemData()`.
- `itemTooltip` is defined but not yet connected (latent).

## Integration
- Writes go through GSM (`equipItem`, `unequipItem`, `removeItemFromInventory`, `useConsumable`, `spendPartyGold`) so the save and other views stay consistent.
- Shares `ItemDatabase`/`itemData()` with the store, bank, and sheet.

## Verification
- `make` + `make check`.
- Manual: equip/unequip an item (stats panel changes), drop only from Inventory, eat food vs. use a potion, identify costs 10 GP, Info shows DB fields.
- Regression: cursed items cannot be dropped.