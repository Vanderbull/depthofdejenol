# `CreateCharacterDialog`

`src/create_character/createcharacterdialog.cpp` (413 lines) — the character-creation form.
Three columns (Identity | Stats+points | Guilds), live stat-point accounting, and a JSON
character save written to `data/characters/<name>.json` that is also added to the party.

## Purpose
Create a playable hero: name, race (drives base stats, alignment options, guild eligibility),
sex, alignment, six stats distributed from a pool of `DEFAULT_STAT_POINTS`, a guild, then save
and enter play.

## State
- Inputs: `raceData` (`QVector<RaceStats>`), `guildData` (`QVector<QString>`).
- Widgets: `nameEdit`, `raceBox`, `sexBox`, `alignmentBox`, six `QSpinBox` in `statSpinBoxes`
  (keyed by stat name) with `statRangeLabels`/`statValueLabels`, `guildsListWidget`,
  `statPointsLeftLabel`, `selectedGuildLabel`, and the action buttons.
- `PROPERTY_PREVIOUS_VALUE = "previousValue"` property on each spin box tracks the last committed
  value so the pool can be debited/credited incrementally.
- `this->statPoints` (the starting pool) and `GameConstants::DEFAULT_STAT_POINTS`.

## Data sources
- Races/guilds/alignments/stats from `RaceData`, `GameConstants::STAT_NAMES`, `ALIGNMENT_NAMES`, `SEX_OPTIONS`.
- Point pool: GSM `CurrentCharacterStatPointsLeft` (also mirrored in `statPointsLeftLabel`).
- Output: a `Character` built in `onSaveCharacterClicked`, then `c.toMap()` → JSON.

## UI layout
700/… sized to 70%/65% of screen, min 800×60. Three columns:
- Left: Character Name, Race, Sex, Alignment.
- Middle: Stats title, stat points label (red), then per stat: label | spin box | (min-max) | value.
- Right: Guilds Allowed list (single selection) + "Selected Guild: …" banner.
- Bottom: Race Stats | Guild Stats | Save Character | Tutorial | Exit.
qss loaded from `../qss/createcharacterdialog.qss` relative to the .cpp.

## Method table
| Method | Responsibility |
|---|---|
| `updateAlignmentOptions(RaceStats)` | Block signals, clear `alignmentBox`, keep only alignments the race permits (`good/neutral/evil` from `AlignmentStatus`), default to the system alignment if allowed else first. |
| `updateGuildListStyle(RaceStats)` | For each guild: `race.guildEligibility` → enabled/black or disabled/darkGray; clear a now-invalid selection. |
| `updateRaceStats(int index)` | Rebuild the six spin ranges/values from `raceData[index]`, refresh alignment + guild styling, reset the point pool label to `DEFAULT_STAT_POINTS` and GSM value. |
| `updateSpinBoxLimits()` | For each spin: `max = min(raceStat.max, value + pointsLeft)` (blocks signals while setting). |
| ctor | Load qss, size to screen, build the three columns, wire spin `valueChanged` → pool accounting + `updateSpinBoxLimits`, `raceBox` → `updateRaceStats`, build guild list, `updateRaceStats(0)`, wire action buttons. |
| (spin `valueChanged` lambda) | Read `CurrentCharacterStatPointsLeft`; compute `change = newValue - previous`; debit (or credit) the pool; if insufficient to raise, abort; update previous-value property, `updateSpinBoxLimits`, value label, points label. |
| `onRaceStatsClicked` / `onGuildStatsClicked` / `onTutorialClicked` | Info placeholders (no detail UI). |
| `onSaveCharacterClicked` | Require non-empty name and **zero** remaining points; capture race/sex/alignment/guild; write all `CurrentCharacter*` GSM values; build a `Character` (age 18, level 1, alive, stats, join guild), derive `maxHp/hp = max(10, con*2)` and `maxMana/mana = max(10, wis+int)`; ensure `data/characters/`; write indented JSON; `addCharacterToParty`; emit `characterCreated(name)`; `accept()`. |
| `onExitClicked` | `reject()`. |

## Data flow
- Pool: spin changes → GSM `CurrentCharacterStatPointsLeft` (single source) + label.
- Save: form → GSM `CurrentCharacter*` values → `Character` → `data/characters/<name>.json` (indented JSON) → `addCharacterToParty` → signal.

## Signals / slots
`spinBox::valueChanged` (lambda), `raceBox::currentIndexChanged` → `updateRaceStats`, `guildsListWidget::currentItemChanged` → banner label, buttons → handlers, `characterCreated(QString)` emitted on success.

## Error handling / edge cases
- Cannot save with remaining points (forces full distribution) or with an empty name.
- Derived HP/Mana use `max(10, …)` so a new character is never born at 0 HP/Mana (would load as dead).
- Guild eligibility: disabled guilds are non-selectable; saving with none selected stores guild "None" and the `Character` is built without a guild.
- The `valueChanged` lambda silently aborts an over-budget increase (no dialog) — the spin max is capped by `updateSpinBoxLimits`, so this is a backstop.
- `updateRaceStats` resets the pool to `DEFAULT_STAT_POINTS` on every race change (any spent points are discarded).
- Placeholder-only buttons (Race/Guild Stats, Tutorial) do nothing yet.

## Integration
- Writes into `data/characters/` — the same location the Seer, Morgue, Assemble Party and Load Party read.
- Emits `characterCreated` for the caller to swap into the party/new-game flow.
- Uses `RaceStats`/`AlignmentStatus`/`ItemSlot`-free pure data (no combat).

## Verification
- `make` + `make check`.
- Manual: change race → stats reset, alignment/guild options change, pool resets to default; spend points → max caps drop; save with points left is refused; save produces a valid JSON the game loads and the character appears in the party.
- Regression: new character must have HP>0 and Mana>0.