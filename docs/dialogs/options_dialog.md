# `OptionsDialog`

`src/options_dialog/optionsdialog.cpp` — the Game Options screen: game toggles
persisted to `src/game_settings.ini` under `[Game]`, music/SFX sliders + No Music/No Sound FX,
font selection (proportional/fixed, pushed to GSM), and live keybindings rebinding.

## Purpose
Let the player configure: 9 game checkboxes (sound/toolbar/3D/stretch/autoload/autosave/
automap-cursor) + companions, music & SFX volume, mute toggles, fonts, and keybindings.

## State
- Fonts: `currentPropFont` (MS Sans Serif 8), `currentFixedFont` (Courier New 9); buttons
  `propFontButton`/`fixedFontButton` show "Family (size)".
- Game toggles wired with `wireOption(box,key)` → load from `Game/<key>`, save on toggle.
- Audio: `musicVolSlider` (0-100), `sfxVolSlider`, `noMusicCheckBox`, `noSoundFxCheckBox`.
- OK/Cancel.

## Data sources
- `src/game_settings.ini` (`QSettings`, IniFormat): `[Game]/<key>` booleans, `[Audio]/MusicVolume`.
- Live audio: `audioManager::instance()` (`setMusicVolume/getMusicVolume/setSfxVolume/getSfxVolume`, `musicVolumeChanged` signal, `stopAllAudio`, `playMusic`).
- Fonts → `gsm->setProportionalFont/setFixedFont`.

## UI layout
Fixed 850×550. Tabs: Game (Game Settings group: 9 checkboxes + companions, 2 cols; Font Settings group: prop font button, fixed font button, Default), Audio (Music Vol slider + No Music, Sfx Vol slider + No Sound FX), Keybindings (KeybindingsEditor). OK/Cancel row.

## Helpers (file-static)
- `saveOption(key, checked)` → `[Game]/<key>`.
- `saveMusicVolume(v)` → `[Audio]/MusicVolume` clamped 0..1.

## Method table
| Method | Responsibility |
|---|---|
| ctor | Set window/title/fixed size/fonts, `setupUi`, wire OK/Cancel/No Music/Default, `wireOption` the 9 game toggles, wire No Sound FX → setSfxVolume(0 or 0.75). |
| `setupUi` | Build the tab tree and groups/sliders (music volume seeded from ini or audioManager; sfx from audioManager). |
| `onNoMusicToggled(checked)` | Checked → `stopAllAudio`; unchecked → `playMusic("resources/waves/main.wav")`. |
| `onOkClicked` / `onCancelClicked` | `accept()` / `reject()`. |
| `onDefaultClicked` | Reset fonts to the two defaults and update the button labels. |
| `onSelectProportionalFont` | `QFontDialog::getFont` → store + update label + `gsm->setProportionalFont`. |
| `onSelectFixedFont` | Modal `QFontDialog` → store + update label + `gsm->setFixedFont`. |

## Data flow
- Toggles → ini (immediate, live).
- Sliders → audioManager (live) + ini for music; sfx volume is live-only.
- Font pick → GSM (live).
- Keybindings → live rebinding (single source of truth).

## Signals / slots
Button/checkbox/slider signals → handlers; `audioManager::musicVolumeChanged` → sync the slider (with `QSignalBlocker`).

## Error handling / edge cases
- Music volume is clamped 0..1 and seeded from ini if present, else the audio manager.
- Slider↔manager sync is guarded to avoid loops.
- No Sound FX sets SFX to 0.0 or 0.75 (the "normal" level is hardcoded).

## Integration
- Persists to the same `game_settings.ini` the rest of the game reads.
- Fonts flow into GSM for all windows; audio flows into `audioManager`.

## Verification
- `make` + `make check`.
- Manual: toggle a setting → restart → persists; move music slider → audio + ini update; font change applies app-wide.
- Note: No Sound FX hardcodes 0.75 as "on" — confirm that matches the intended default.