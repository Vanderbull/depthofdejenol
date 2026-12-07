# `CharacterSheetDialog`

`src/character_dialog/CharacterSheetDialog.cpp` (474 lines) — the read-mostly character sheet.
Shows identity, effective stats with per-stat spend buttons, equipment, guilds, spells, the
skill table with a Learn action, and the v6.1k extras (spouse/children, status, companions,
inventory). Refreshes on party-data changes and on member switch.

## Purpose
Inspect (and lightly modify) one party member's capabilities: allocate stat points, learn a
skill, view equipment/spells/guilds/companions/inventory. It is the active replacement for
the legacy `CharacterDialog` stub.

## State
- `QComboBox m_memberCombo` (member list), `QLabel` identity block, `QTableWidget m_statsTable`
  (6×3, col 2 = spend button), `m_equipTable` (3 cols), `m_guildTable` (2), `m_spellsText`,
  `m_skillTable` (4 cols) + `m_skillPointsLabel` + `m_learnSkillButton`, `m_spouseLabel`,
  `m_childrenLabel`, `m_statusLabel`, `m_companionTable` (5×3) + `m_companionPointsLabel`,
  `m_inventoryTable` (3, capped at 15 rows) + `m_inventoryPointsLabel`, `m_exitBtn`, and
  `QVector<QPushButton*> m_spendButtons` (kept alive while the table is refreshed).
- Connections: `gameValueChanged("party_data")` → `refreshSheet`; combo `currentIndexChanged`
  → `onMemberChanged`; Learn button → `onLearnSkill`; exit → `accept()`.

## Data sources
- Party: `gsm->getPartyMembers()` (`Character`: name, race, level, experience, hp/maxHp, mana/maxMana,
  hunger/maxHunger, gold, statPoints, baseStat/effectiveStat/raceCapForStat/spendStatPoint,
  guildLevels, companionSkill(i), spouse, children, inventory, isAlive, isHungerLow, isStarving,
  guildLevels, skillLevel/learnSkill/skillPoints).
- Items: `ItemDatabase` (by id/slot, `att`/`def` for equipment bonus), `ItemSlot::name`.
- Spells: `SpellBook::instance()` (`spellsFor(Character)`, `isLoaded`).
- Skills: `skillDefs()` + `Character::skillLevel/learnSkill/skillPoints`.
- Play time: `gsm->playTimeSeconds()`.

## UI layout
Min 500×600. Member combo → name/race/class/level/xp/HP/mana/hunger/gold/playtime/stat points →
Effective Stats table (6 rows, spend button per row) → Equipped Items → Guilds → Known Spells →
Skill Allocation (+points label, Learn button) → Spouse & Family → Status → Companions (5 rows
+ points) → Inventory (≤15 shown + "N more") → Close.

## Method table
| Method | Responsibility |
|---|---|
| ctor | `setupUi`, `refreshSheet`, connect `party_data` → refresh. |
| `setupUi` | Build the entire widget tree (all groups/tables/labels/buttons) and wire the few connections. |
| `refreshSheet` | Rebuild member combo **under a `QSignalBlocker`** (prevents re-entrant `refreshSheet` stack overflow), restore the previous index; if empty show "No party members"; else fill identity, effective stats (with a `+`/disabled-Max spend button per stat gated on points & race cap), equipment (one row per slot via `ItemDatabase::byId` + `M5467==1`), guilds, spells (or "not loaded"), skill table + Learn enablement, spouse/children, status (alive/starving/starving; red if dead), companions (5 fixed skills), and inventory (≤15 rows + remainder note). |
| `onMemberChanged(int)` | `refreshSheet()`. |
| `onSpendStatPoint(int statIndex)` | Resolve stat name; `c.spendStatPoint(name, cap)`; report new value + points left or a specific failure reason (no points / race cap / generic); refresh. |
| `onLearnSkill` | Require a selected row; `c.learnSkill(name, newLevel, error)`; report success or the error; refresh. |
| `onExitClicked` | `accept()`. |

## Data flow
- Read: GSM party → sheets (no write).
- Spend stat point: button → `Character::spendStatPoint` (mutates the party `Character` in place) → refresh.
- Learn skill: `Character::learnSkill` (mutates) → refresh.
- `party_data` GSM change → refresh (keeps the sheet in sync with the rest of the game).

## Signals / slots
`gameValueChanged(party_data)` → refresh; combo index change → refresh; Learn click → `onLearnSkill`; spend-button click (lambda capturing the index) → `onSpendStatPoint`.

## Error handling / edge cases
- `refreshSheet` blocks combo signals during the rebuild — without it the refill re-enters and recurses (stack overflow). This is a deliberate fix.
- Empty party → "No party members", no crash.
- Spend button shows "Max" (disabled) when at the race cap; enabled only with points remaining.
- Inventory capped at 15 displayed rows with an explicit "N more" count.
- Companion table is fixed 5 rows (Guard/Attack/Heal/Fetch/Follow).
- `CharacterDialog` (the legacy header) is a 29-line stub with only a gold label; do not use it — use this dialog.

## Integration
- Writes through `Character` mutators that back GSM party state; no direct GSM writes from here.
- Consumes `ItemDatabase`, `SpellBook`, `skillDefs` — the same registries the combat/shop paths use.

## Verification
- `make` + `make check`.
- Manual: switch members → sheet updates; spend the last point → all buttons disable; learn a skill with points → level/cost update; empty party → no crash.
- Regression: `refreshSheet` must not recurse (QSignalBlocker).