# `GeneralStore`

`src/general_store/GeneralStore.cpp` (729 lines) — the city shop. Buy from the store,
sell/identify/uncurse/combine from the active character's inventory. A live ~60 FPS frame
timer keeps the character/gold header current.

## Purpose
Single shopfront: browse a catalog (from `items.csv` or GSM item data), purchase with party
gold, and service the active character's inventory (sell half-value, identify, uncurse,
craft). All gold movement goes through party gold — there is no per-character wallet here.

## State
- `QList<QVariantMap> m_availableShopItems` — catalog rows (parsed from CSV or GSM `itemData()`).
- Widgets: `m_charInfoLabel`, `m_goldLabel`, `m_shopTable` (4 cols: Item/Type/Price/Stats+Effect),
  `m_playerInventoryList` (extended selection), `m_itemDetailsText` (inspection pane),
  and buttons Buy / Sell / Identify (50 GP) / Uncurse (100 GP) / Combine.
- `m_frameTimer` (`QTimer`, 16 ms ≈ 60 FPS) → `updateFrame` → `updateCharacterHeader`.

## Data sources
- Catalog: `gameStateManager::itemData()` if non-empty; else `src/general_store/items.csv`
  (fallback 4 hardcoded items if the CSV is missing).
- Item identity/stats: `ItemDatabase::instance().byName/byId`, `ItemDef` (typeName, slot, att/def, charges, price…).
- Character/gold: `gsm->getCurrentCharacter()`, `getCurrentCharacterIndex()`,
  `getPartyGold()`, `spendPartyGold`, `addItemToCharacter`, `setCharacterInventory`,
  `getItemStats`, `getCraftingRecipeResult`, `updateCharacterGold`.
- Costs: `GoldSinks::identificationCost()` (50), `GoldSinks::uncurseCost()` (100).

## UI layout
Top bar: `Hero: <name> (<race> Lvl <lvl>)` (left), `Gold: <char> GP (Party: <p> GP, Bank: <b> GP)` (right).
Body: shop table (weight 3) | inventory list (weight 2).
Bottom: inspection `QTextEdit` (max 80 px), then action buttons.
Dark styling via inline `setStyleSheet` (`#2B2B2B` dialog, `#1E1E1E` lists, gold hover).

## Helpers (file-static)
- `findItemByName(items, name)` — index by `HeldItem::name`, else `-1`.
- `makeHeldItem(name, identified = true)` — builds a `HeldItem` with `M4ED4 = 1` then overrides with `def->charges` when `> 0`. This is the fix that stops a freshly bought stack from being consumed entirely on first use (a 0-charge stack would decrement below zero and vanish).

## Method table
| Method | Responsibility |
|---|---|
| ctor | `setupUi`, `setupStyling`, `loadItemsFromCsv("src/general_store/items.csv")`, `populateShopItems`, `populatePlayerInventory`, `updateCharacterHeader`, start 16 ms frame timer. |
| `setupUi` | Build header/content/inspection/button layouts; table selection = SingleRow, no edit; wire itemSelectionChanged, cellDoubleClicked→buy, inventory itemSelectionChanged, itemDoubleClicked→sell, and the 5 action buttons. |
| `setupStyling` | Apply the dark-fantasy qss. |
| `updateFrame` | Frame tick → `updateCharacterHeader` (debug qDebug left in place). |
| `updateCharacterHeader` | Resolve active character + party gold + `BankedGold`; render the header. Reads age defensively (guards empty `Party.Members` — the earlier `.first()` UB/crash). Emits extensive debug dumps of the first game-state record. |
| `loadItemsFromCsv(path)` | Prefer GSM `itemData()`; else parse CSV with a quote-aware splitter; map `cost`/`price`/`gp` (strip non-digits) into both `cost` and `price`; lowercase headers; append non-empty maps. Fallback catalog on open failure. |
| `populateShopItems` | One row per catalog item: name, resolved `typeName` (or numeric `type`), cost, and a joined `key: value` stats string (falling back to `desc`); full map cached in column-0 `Qt::UserRole`. |
| `populatePlayerInventory` | Rebuild list from active character's `inventory` (names only). |
| `onShopSelectionChanged` | Inspect selected catalog row: name/type/price/desc/extra stats into the pane. |
| `onPlayerInventorySelectionChanged` | Inspect selected inventory item via `getItemStats`; show estimated value (price/2) or generic text. |
| `buySelectedItem` | Resolve cost; `spendPartyGold(cost)`; on success `addItemToCharacter(activeIdx, makeHeldItem(name))`; refresh header + inventory. |
| `sellSelectedItem` | Remove named item from active inventory; `setCharacterInventory`; sell value = `getItemStats(...).price/2` (min 5); `updateCharacterGold(activeIdx, value, true)`; refresh. |
| `identifySelectedItem` | Require an unidentified item (`Unidentified`/`?` prefix); check `GoldSinks::identificationCost()`; `spendPartyGold`; rename via `getItemStats().trueName` (or strip prefixes); set `identified`; reselect; log to Journal ("Exploration"). |
| `uncurseSelectedItem` | Require cursed item (`cursed` flag or "Cursed"/"(Cursed)"); `GoldSinks::uncurseCost()`; spend; rename via `uncursedName` (or strip prefixes); reselect; log to Journal. |
| `combineSelectedItems` | Require ≥2 selected; resolve `getCraftingRecipeResult(a,b)` with Herb+Flask→Healing Potion and 2×Iron Ore→Iron Bar fallbacks; remove both ingredients; append crafted item; refresh; log. |

## Data flow
- Buy: click/double-click shop row → `spendPartyGold(cost)` (party purse) → `addItemToCharacter(activeIdx, HeldItem)`.
- Sell: inventory row → remove → `setCharacterInventory` → `updateCharacterGold(+value)`.
- Identify/Uncurse: rename `HeldItem` in place, set `identified`, deduct fee, journal entry.
- Combine: remove two, append result.
- Header: every mutation → `updateCharacterHeader` (and the 16 ms timer as a backstop).

## Signals / slots
`itemSelectionChanged`, `cellDoubleClicked`, `itemDoubleClicked`, `clicked` → the handlers above. No external signals; the frame timer is the only periodic source.

## Error handling / edge cases
- Missing CSV → fallback catalog (not an error to the player).
- `updateCharacterHeader` was hardened against an empty `Party.Members` (was UB via `.first()`).
- Buy checks `spendPartyGold` and shows cost vs. party gold on failure.
- Identify/Uncurse are no-ops with an info message if the item is already identified / not cursed.
- Combine requires ≥2 selection and warns if no recipe resolves.
- Sell has a minimum value of 5 GP; unidentified items still sell at their base price.
- `updateCharacterHeader` leaves verbose `qDebug()` dumps in the hot path (cosmetic, but noisy in logs).

## Integration
- Uses `GoldSinks` for identification/uncurse fees (single source of truth with Tavern).
- Journals identifications/curse-lifts via `JournalDialog::addEntry("Exploration", …)`.
- Catalog falls back to `ItemDatabase`, so items not in `items.csv` still resolve.

## Verification
- `make` + `make check`.
- Manual: buy a stack (verify `M4ED4` = `def->charges`, not 1); sell it and confirm it decrements one at a time; identify/uncurse cost 50/100 and journal; combine Herb+Flask.
- Add a regression test for `makeHeldItem` charges if it ever regresses.