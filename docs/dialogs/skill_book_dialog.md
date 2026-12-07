# `SkillBookDialog`

`src/skill_book_dialog/SkillBookDialog.cpp` (78 lines) — a read-only skill table: columns
Skill / Level / Prerequisite / Cost / Description, rows colored by skill type (Combat gray,
Craft yellow, Social green, Survival blue), populated by `refresh(defs, levels)`.

## Purpose
Show the full skill definitions and the active character's levels in one reference table.

## State
- `QTableWidget m_skillTable` (5 cols), built in the ctor with fixed column widths
  (150/60/120/60/400), no-edit / no-selection, non-editable.
- `refresh(const QVector<SkillDef>& defs, const QMap<QString,int>& levels)` repopulates.

## Data sources
- `defs` — `SkillDef` (name, type, prerequisite, cost, description) from the skill registry.
- `levels` — `QMap<QString,int>` of skill name → learned level (default 0).
- No GSM reads here; the caller supplies both.

## UI layout
Min 700×500. A "Skill Book" group box containing the table. No buttons (read-only; close via the window).

## Method table
| Method | Responsibility |
|---|---|
| ctor | Title "Skill Book", min size, build the group + table (headers, no edit, no selection). |
| `~SkillBookDialog` | `delete m_skillTable` (it is also a layout child; redundant but harmless). |
| `refresh(defs, levels)` | Set row count; per row: name (type-colored background), level (`levels.value(name, 0)`), prerequisite ("None" if empty), cost, description; set column widths. |

## Data flow
- Caller → `refresh(defs, levels)` → table. No persistence.

## Signals / slots
None (no selection/edit). Read-only.

## Error handling / edge cases
- Unknown skill in `levels` → level 0.
- `defs` empty → empty table (no crash).
- Type colors are exact-match on the `type` string ("Combat"/"Craft"/"Social"/"Survival"); other types get no background.

## Integration
- Presents the same `SkillDef` registry the CharacterSheetDialog learns from; the caller supplies the levels map.

## Verification
- `make` + `make check`.
- Manual: refresh with a known defs/levels map → rows/colors/levels correct; empty defs → blank.
- Note: the destructor deletes a layout child (redundant); safe but could rely on Qt parenting.