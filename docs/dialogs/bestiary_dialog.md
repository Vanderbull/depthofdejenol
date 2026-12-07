# `BestiaryDialog`

`src/library_dialog/BestiaryDialog.cpp` (417 lines) — the monster bestiary. Loads
`data/bestiary.json` once per process, filters by floor band and name/category search, and
shows a portrait + stat table. A monster's entry is **gated on encounter**: an unmet creature
shows as "???" with no data.

## Purpose
Reference every monster the party has actually faced: floor, hits, attack/defense, groups, gold
factor, stats, resistances, abilities, and walkthrough prose (avg hits/encounter).

## State
- Static `loadBestiary()` (once, cached) reads `data/bestiary.json` trying cwd, binary dir,
  binary dir/.., and `../data/`.
- File-static `QSet<QString> encounteredSet` — names the party has met (persists across dialog
  opens, cleared by `resetEncounters()` for tests).
- Widgets: `m_filterCombo` (All / 1-5 / 6-10 / 11-15 / 16+), `m_searchEdit`, `m_monsterList`
  (max 220), `m_imageLabel`, `m_descriptionText`, `m_countLabel`, `m_exitBtn`.

## Data sources
- `data/bestiary.json` → `monsters[]` with name/id/category/picture/image/hits/att/def/level/
  groups/goldFactor/alignment/type/subtype/size/abilitiesText/walkthroughHits/AD/Group,
  `resistances[]` (`{name,percent}`), `walkthroughResistances[]`, `stats{}`.
- Encounter set: `BestiaryDialog::recordEncounter/isEncountered/encounteredCount/resetEncounters`.

## UI layout
Min 820×560. Filter row (combo + search) | body = list (220) | portrait (min 220) + detail `QTextEdit`
(stretch) | footer count + Close.

## Method table
| Method | Responsibility |
|---|---|
| `loadBestiary()` | Try the four candidate paths; parse JSON; map each monster to a `QVariantMap`, flatten non-zero resistances to "Name N%", non-zero stats to "Key N", drop empty names; stop at the first non-empty candidate. |
| `cached()` | Function-local static — one load per process. |
| `entries()` / `categories()` / `entry(name)` | Expose cached data; `categories()` returns sorted distinct categories. |
| Encounter API | `recordEncounter`, `isEncountered`, `encounteredCount`, `resetEncounters`, `displayName` (name or "???"). |
| `imagePath(entry)` | Resolve the portrait relative to cwd/binary dirs; fall back to the raw path. |
| `setupUi` | Build filter/content/footer; wire list selection, combo change, search change, close. |
| `refreshList` | Filter by floor band + name/category substring; show the real name if met else "???" (grey, tooltip "Not yet encountered"); store the real name in `Qt::UserRole`; update the count label; select the first row. |
| `onMonsterSelected` | Read the real name from `UserRole` and `showEntry(name)`. |
| `showEntry(name)` | If unmet → clear portrait, "???", mystery text. Else load the portrait (or "No image (MON<id>)"), then render an HTML table: Floor, Hits, Attack, Defense, Groups, Gold factor, Stats, Resistances, Abilities, Noted resistances, Avg. hits (A/D), Encounter. |
| `onFilterChanged` / `onSearchChanged` | `refreshList`. |
| `onExitClicked` | `accept()`. |

## Data flow
- Startup: JSON (once) → cache → filtered list.
- Encounter recording (from combat/dungeon) → `encounteredSet` → future shows reveal data.
- Selection → list filter re-render + detail pane.

## Signals / slots
List `currentItemChanged` → `onMonsterSelected`; combo change → `onFilterChanged`; search `textChanged` → `onSearchChanged`; Close → accept.

## Error handling / edge cases
- Unmet monsters are hidden from information: no portrait, no numbers, "???" in the list and pane.
- Missing image → "No image (MON<id>)" placeholder.
- Filters compose (floor band AND search); search matches name or category.
- Encounter set is in-memory (per process); `resetEncounters()` for deterministic tests.
- JSON must be an object with a `monsters` array; otherwise the list is empty.

## Integration
- Encounter recording is the gate — combat/dungeon code must call `recordEncounter(name)` when a monster is first fought.
- Shares the monster domain with the Library (MDATA5) and the game's monster data.

## Verification
- `make` + `make check`.
- Manual: before any encounter all entries are "???"; after `recordEncounter`, the entry reveals portrait/stats; filters and search behave; unmet rows never leak stats.
- Test `resetEncounters()` between cases (static set).