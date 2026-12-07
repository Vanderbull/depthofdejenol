# `CharacterDialog` (legacy stub)

`src/character_dialog/CharacterDialog.h` (29 lines) — a leftover header-only `QDialog` subclass.
There is **no `CharacterDialog.cpp`**: the class declares a constructor/destructor, a
`updateGameStateValue(const QString&, const QVariant&)` slot, a `QLabel *m_goldValueLabel`, and a
`setupUi()` private helper. None of these are defined in this header, and no implementation
exists, so the type is not the working character UI.

## Purpose
None in practice — superseded by `CharacterSheetDialog` (the real sheet with stat/skill spending,
equipment, companions, inventory, etc.).

## State
- `QLabel *m_goldValueLabel` (declared, never populated here).
- Declared-but-undefined: ctor/dtor defaults, `updateGameStateValue`, `setupUi`.

## Data sources
- None implemented.

## UI layout
None (no `setupUi` definition).

## Method table
| Symbol | Status |
|---|---|
| `CharacterDialog(QWidget*)` | Declared, not defined here (no .cpp). |
| `~CharacterDialog` | Declared default. |
| `updateGameStateValue(key, value)` | Declared slot, not defined here. |
| `setupUi()` | Declared private, not defined here. |
| `m_goldValueLabel` | Declared pointer, never assigned. |

## Data flow
None. Do not use this class.

## Error handling / edge cases
- Linking this class would fail (undefined ctor/setupUi/slot) unless a .cpp exists elsewhere — there is none, confirming it is dead.
- Retained only for historical compatibility; the gold-label intent suggests it was an early "character gold" popup.

## Integration
- None. Safe to delete or leave unused; do not route gameplay to it.

## Verification
- `make` + `make check` (the class is not compiled/used, so it does not affect the build).
- If you intend to remove it, confirm nothing includes/instantiates it first.