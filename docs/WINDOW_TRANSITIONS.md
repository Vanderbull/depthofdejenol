# Window Transitions — depthofdejenol

Reference map of the dialog/window stack and every `zone → zone` transition.
Read alongside `src/mainMenu.cpp`, `src/theCity.cpp`, `src/dungeon_dialog/DungeonDialog.cpp`.

## Ownership / architecture

- `GameMenu` (root `QWidget`) **owns** `m_city` and `m_dungeon` (menu-parented,
  *not* children of each other — the dungeon is de-parented from the city).
  Tracks:
  - `m_lastWindow` — last non-menu window (city or dungeon).
  - `m_dungeonLast` — bool: was the dungeon the most recent zone left to the menu?
- Zones are **kept alive + hidden** across ESC→menu (no `WA_DeleteOnClose`), so
  ESC-return returns to the exact spot. A window is only **deleted** on:
  - `enterCity()` — both old dungeon+city deleted, fresh city built.
  - `onDungeonExitToCity()` — dungeon deleted (city reused/alive).
  - `onDungeonExitToGameOver()` — both deleted, `startNewGame()`.
- The menu installs a `qApp` event filter (`eventFilter`) that catches ESC **only**
  when the **menu** is the active window AND `m_lastWindow` is hidden. Zones
  handle their **own** ESC, so the filter never swallows a zone ESC.

## Transition matrix

| From | Trigger | To | Handler | Dungeon state | `m_lastWindow` / `m_dungeonLast` |
|---|---|---|---|---|---|
| Dungeon | ESC (`keyPressEvent`, no close) | Menu | `onDungeonExitToMenu` | kept alive+**hidden** | `dungeon` / `true` |
| Dungeon | Stairs out / surface exit / `T` | City | `onDungeonExitToCity` | **deleted** (`deleteLater`) | `city` / `false` |
| Dungeon | Solo wipe (party down, solo) | GameOver→new game | `onDungeonExitToGameOver` | deleted (+city deleted) | `nullptr` → `startNewGame()` |
| Dungeon | Multi-char wipe (bodies stay in dungeon) | City | `onDungeonExitToCity` | deleted | `city` / `false` |
| City | Enter dungeon (button) | Dungeon (fresh) | `onDungeonRequested(false)` | created | `dungeon` / (unchanged) |
| City | Enter Abyss (6.3c, guarded by chain complete) | Dungeon (Abyss) | `onDungeonRequested(true)` | created (Abyss) | `dungeon` / (unchanged) |
| City | Exit button / window X / ESC | Menu | `onCityExitToMenu` | — (city kept alive+hidden) | `city` / `false` |
| Menu | ESC (last window hidden) | **Last window** | `showLastWindow` | — | dungeon if `m_dungeonLast` else city |
| Menu | New Game / Continue | City (fresh) | `enterCity()` | old deleted, fresh city | `city` / `false` |

## Back-return rule (why `m_dungeonLast` exists)

`showLastWindow()` picks
`w = (m_dungeonLast && m_dungeon) ? m_dungeon : m_lastWindow`.
So:

- dungeon→menu→back → **dungeon** (`m_dungeonLast = true`).
- city→menu→back → **city** (`m_dungeonLast = false`).
- dungeon→city→menu→back → **city** (correct: last left was the city).

`m_dungeonLast` is set `true` only in `onDungeonExitToMenu`, and `false` in
`onDungeonExitToCity`, `onCityExitToMenu`, and `enterCity`.

## Handlers (`GameMenu`)

- `enterCity()` — deletes old dungeon+city, builds fresh `theCity`, shows it,
  sets last=city / dungeonLast=false.
- `onDungeonRequested(bool startInAbyss)` — stops audio, deletes stale dungeon,
  builds menu-owned `DungeonDialog(this, startInAbyss)` (no `WA_DeleteOnClose`),
  hides city+menu, shows dungeon, last=dungeon. Connects the three dungeon
  signals (`exitedDungeonToGameOver` via `Qt::QueuedConnection`).
- `onDungeonExitToCity()` — deletes dungeon, `city->showFromOverlay()`,
  last=city / dungeonLast=false.
- `onDungeonExitToMenu()` — stops audio, hides dungeon (kept), hides city,
  shows menu, last=dungeon / dungeonLast=true.
- `onDungeonExitToGameOver()` — deletes dungeon+city, shows menu, last=nullptr,
  `startNewGame()`.
- `onCityExitToMenu()` — stops audio, hides city (kept), shows menu,
  last=city / dungeonLast=false.
- `showLastWindow()` — hides siblings, hides menu, shows target (city via
  `showFromOverlay` to resume ambience), `refreshContinueState()`.
- `eventFilter()` (qApp) — ESC + menu active + lastWindow hidden →
  `showLastWindow()`, consume.

## Zone-side ESC / exit

- `theCity`:
  - ESC (`keyPressEvent`) → `emit exitToMenu` (+accept; stays alive/hidden).
  - Exit button (`on_exitButton_clicked`) → `emit exitToMenu`.
  - `closeEvent` (window X) → `emit exitToMenu` + hide + `ignore()` (stays alive).
  - `showFromOverlay()` — show/raise/activate/focus + `playCityAudio()`.
  - Enter dungeon (`on_dungeonButton_clicked`) → `stopCityAudio()` + `dungeonRequested(false)`.
  - Enter Abyss (`on_abyssButton_clicked`, 6.3c, guarded) → `stopCityAudio()` + `dungeonRequested(true)`.
- `DungeonDialog`:
  - ESC (`keyPressEvent`) → `emit exitedDungeonToMainMenu` + accept, **does not
    close** (kept alive for ESC-return).
  - Surface exit / `handleSurfaceExit()` (stairs out / `T`) → persist snapshot,
    `removeDeadFromParty()`, clear Abyss keys, `emit exitedDungeonToCity`, then `close()`.
  - `handlePartyWipe()` — solo → `exitedDungeonToGameOver`; multi → `exitedDungeonToCity`
    (bodies stay in dungeon; return to city to fetch/raise from the morgue).
  - `showEvent` — `scaleGeometry()` (fullscreen) + play `dungeonsc.ogg` ambience
    via the shared player; **no hide-stop** (successor switches track on its own show).

## Audio notes

- Single music source of truth: `audioManager::m_musicPlayer` (one song at a time;
  honors Music Vol slider + No Music).
- ESC→menu (`onDungeonExitToMenu` / `onCityExitToMenu`) calls `stopAllAudio()`
  (menu is silent until a zone shows).
- Dungeon→city shows the city **before** closing the dungeon, so the city's
  `showEvent`/`showFromOverlay` switches to `city.ogg`; a dungeon hide-stop would
  kill city ambience — hence the dungeon has none.

## Invariants / gotchas

- ESC→menu never deletes the zone (that is what makes ESC-return work).
  Deletion only on `enterCity` (both fresh), `onDungeonExitToCity` (dungeon only),
  `onDungeonExitToGameOver` (both).
- Dungeon is de-parented from the city and never reads `parentWidget()`.
- Each zone owns its own ESC; the menu filter is menu-only (guarded by activeWindow
  == menu and lastWindow hidden).
