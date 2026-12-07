# `SeerDialog`

`src/seer_dialog/SeerDialog.cpp` (251 lines) — the city seer. Priced, RNG-gated visions:
Character (60% success, random saved character's name/level/guild/floor/position, living or ghost),
Monster (40% success, fixed Gargoyle at the Old Watchtower), and Item (cost scales with depth,
searches placed items; full success / vague floor / failure). Each costs 50 GP (or a depth-scaled fee for items).

## Purpose
Offer fortune-telling services: glimpse a fellow character's fate, locate a monster, or find a
placed item — for a price, with variable reliability.

## State
- Widgets: `welcomeLabel`, `searchLineEdit` (item name), Character / Monster / Item buttons, Exit.
- `loadStyleSheet(widget, sheet)` helper reads `../qss/SeerDialog.qss`.
- `checkAndDeductSeerCost(serviceName)` — the 50 GP gate (static `SEER_COST = 50`).

## Data sources
- Gold: `gsm->getPartyGold()`, `spendPartyGold`.
- Characters: `data/characters/*.json` (Name, Level, GuildLevels, DungeonX/Y/Level, isAlive).
- Items: `gsm->getPlacedItems()` (`PlacedItem{itemName, level, x, y}`), searched by substring.
- Depth: `gsm->getGameValue("DungeonLevel")`.
- RNG: `QRandomGenerator::global()`.

## UI layout
700×400 (min 400×300), qss-styled. Welcome label; item search field; row of Character/Monster/Item
buttons (pushed up); Exit (bottom right).

## Method table
| Method | Responsibility |
|---|---|
| `loadStyleSheet` | Read a qss into a widget (file-not-found → debug only). |
| `checkAndDeductSeerCost(name)` | If party gold ≥ 50, spend 50 and return true; else warn "need 50 gold" and return false. |
| ctor | Load qss, title/resize/min, build widgets/layout, wire the 4 buttons. |
| `on_characterButton_clicked` | Pay 50; list `data/characters/*.json`; if none, "archives empty"; 60% chance → pick a random file, parse Name/Level/GuildLevels/DungeonX/Y/Level/isAlive, render a vision (living vs ghost, guilds joined, floor/position); else "mists remain thick". |
| `on_monsterButton_clicked` | Pay 50; 40% chance → fixed "Gargoyle" at "Old Watchtower (x=15, y=42)"; else "couldn't locate". |
| `on_itemButton_clicked` | Pay `500 + depth*150` (depth ≥ 1); require non-empty search; scan placed items for a substring match; if none → "spent, found nothing"; else roll: <40 full success (item + floor + tile), <75 vague (floor only), else failure (gold already spent). |
| `on_exitButton_clicked` | `accept()`. |

## Data flow
- Read: gold, character files, placed items, depth → render a modal message.
- Write: deduct the fee (before the roll / before the item search) via `spendPartyGold`.

## Signals / slots
Three service buttons + Exit → handlers.

## Error handling / edge cases
- Each service charges before revealing the outcome; failure still costs the fee (by design — "the Seer takes the gold for the effort").
- Item vision: no placed-item match → message and keep the charge; non-numeric/empty search → input warning (before charging).
- Character vision with no characters → friendly empty-archive message (charged).
- Monster vision has a fixed result (Gargoyle / fixed location), not a real search.
- Costs: 50 for character/monster; `500 + depth*150` for items.

## Integration
- Reads `getPlacedItems` (the same placed-item state the item-vision searches) and character save files.
- Writes only party gold.

## Verification
- `make` + `make check`.
- Manual: insufficient gold → refused (no charge); sufficient → fee deducted; item vision with a known placed item can yield full/vague/failure; missing item still charges.
- RNG is global; for deterministic tests inject a seeded generator or stub the roll.