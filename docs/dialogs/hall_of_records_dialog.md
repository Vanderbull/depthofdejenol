# `HallOfRecordsDialog`

`src/hall_of_records/hallofrecordsdialog.cpp` (186 lines) — the Hall of Records: guild-leader
records (name/guild/achievement/value) plus four ranked endgame sections (Highest Level, Most
Gold, Deepest Floor, Fastest Completion) built from persisted `GameRecord`s, with an
Achievements button and a Close button.

## Purpose
Showcase the persistent achievements/records: who holds each guild record and the top five
heroes per endgame category, plus an achievements count.

## State
- Built once in the constructor from GSM (`GuildLeaders`, `HallOfRecords` lists) and
  `Endgame::ranked(records, category)`.
- Widgets: title, a `QScrollArea` with a two-column `QVBoxLayout` (left: guild leaders + Highest
  Level + Most Gold; right: Deepest Floor + Fastest Completion), a "Close Hall" button, and an
  "Achievements" button.
- `refresh()` currently just `accept()`s (reopen to rebuild).

## Data sources
- `gsm->getGameValue("GuildLeaders")` — list of maps with Achievement/Name/Guild/RecordValue/RecordUnit.
- `gsm->getGameValue("HallOfRecords")` — list of `GameRecord` (loaded via `GameRecord::loadFromMap`).
- `Endgame::ranked(records, category)` — sorted per category; each entry rendered with `heroName`,
  the category value (`Level N`, `N gold`, `Floor N`, `formattedTime()`), and a 🏆 if `won`.
- `AchievementSystem::unlockedCount()/totalCount()` for the Achievements button.

## UI layout
Min 1000×600. Title "Records & Masters of Abilities"; scroll area (2 columns of records);
footer: Close Hall (right); below: Achievements (right).

## Method table
| Method | Responsibility |
|---|---|
| ctor | Set min size/title, build root layout; title; scroll area + container + HBox of two columns; render guild leaders (map into left column, `locale.toString` for ull values + unit); load `HallOfRecords` into `QList<GameRecord>`; call `buildRankedSection` twice per column; wire Close → accept and Achievements → `on_achievementsButton_clicked`. |
| `buildRankedSection(parentLayout, header, category)` | Reload records, `Endgame::ranked`, add a purple header label; if empty add "(no records yet)"; else for the top 5 add "heroName — value 🏆" labels. |
| `refresh()` | `accept()` (reopen to refresh). |
| `on_achievementsButton_clicked` | Show "Unlocked: X / Y" via `AchievementSystem`. |

## Data flow
- Read: GSM `GuildLeaders`/`HallOfRecords` + `Endgame::ranked` + `AchievementSystem` → render. No writes.

## Signals / slots
Close → `accept()`; Achievements → `on_achievementsButton_clicked`.

## Error handling / empty records
- Empty `GuildLeaders` → no leader entries (columns still render).
- Empty category → "(no records yet)".
- `RecordValue` may be ull (formatted via `QLocale`) or a string; unit appended if present.

## Integration
- Reads the same persisted `HallOfRecords` the Arena writes (`type:"arena"` entries) and endgame records.
- `ArenaDialog::recordScore` feeds `HallOfRecords`; this dialog is the viewer.

## Verification
- `make` + `make check`.
- Manual: with records present, each section shows the top 5; empty → placeholder; Achievements shows the count.
- Note: `refresh()` does not rebuild in place — it closes; reopen to see updates.