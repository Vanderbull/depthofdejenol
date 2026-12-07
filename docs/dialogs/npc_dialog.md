# `NPCDialog`

`src/npc_dialog/NPCDialog.cpp` (240 lines) — the city NPC directory. A static roster of ten
NPCs (name, role, personality, greeting, hints, location); browse the list, read a profile,
talk (re-show the greeting), or reveal that NPC's dungeon hints.

## Purpose
Give the player a browsable reference to the city's NPCs: who they are, where they are, how
they speak, and dungeon hints they dispense.

## State
- `QListWidget m_npcList` (max 200), `m_detailText` (read-only `QTextEdit`), `m_nameLabel`,
  `m_roleLabel`, buttons Talk / Hints / Close.
- Data is produced by `allNPCs()` each call (static array of 10 `NPC`); `npcByName(name)`,
  `allHints()` (flattened), `hintsFrom(name)`.

## Data sources
- `allNPCs()` — 10 entries: Guildmaster Borin (Guild Hall), Captain Rella (Guard Barracks),
  Priest Aldric (Temple), Temple Acolyte Mira (Temple), Innkeeper Greta (Tavern),
  Librarian Sage (Library), Seer Elara (Seer's Tower), Banker Lord Vex (Royal Bank),
  Blacksmith Dain (Blacksmith), Morgue Keeper Silas (Morgue). Each has 3 hints.

## UI layout
Min 500×400. "NPCs:" label | list (200) | detail `QTextEdit` | name label (bold 14) |
role label ("Role: <role> — <location>") | Talk | Hints | Close.

## Method table
| Method | Responsibility |
|---|---|
| `allNPCs()` | Build the 10 `NPC` structs (name/role/personality/greeting/hints/location). |
| `npcByName(name)` | Lookup by exact name; empty `NPC` if absent. |
| `allHints()` | Concatenate every NPC's hints. |
| `hintsFrom(name)` | That NPC's hints, or empty. |
| ctor / `setupUi` | Build the window; wire list selection → `onNPCSelected`, Talk, Hints, Close. |
| `refreshList` | Add each NPC name; select the first. |
| `refreshDetail` | Fill name/role/detail with personality + greeting (HTML). |
| `onNPCSelected` | `refreshDetail`. |
| `onTalkClicked` | Re-render the profile (name/role/personality/greeting). |
| `onHintClicked` | Render the profile plus "Dungeon Hints:" as a bulleted list. |
| `onExitClicked` | `accept()`. |

## Data flow
Read-only. List selection or button → look up by name → render into the detail pane. No GSM, no persistence.

## Signals / slots
List `currentItemChanged` → `onNPCSelected`; Talk/Hints/Close → handlers.

## Error handling / edge cases
- Unknown/empty selection is a no-op (`n.name.isEmpty()` guards).
- `allHints()`/`hintsFrom()` are static helpers; `hintsFrom` returns empty for unknown names.
- Talk and the initial detail show the same profile; Hints appends the bullet list.

## Integration
- Read-only reference; the location strings cross-reference the Tavern/Temple/Seer/Morgue/Blacksmith dialogs.
- Hints feed the manual's advice (e.g. floor 7 skeletons, floor 10 orcs, moonpetal on floor 2).

## Verification
- `make` + `make check`.
- Manual: browse all 10, Talk/Hints render, unknown name is a no-op.