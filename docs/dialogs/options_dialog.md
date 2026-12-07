# `OptionsDialog`

`src/options_dialog/optionsdialog.cpp` (381 lines) — the Game Options screen: game toggles
persisted to `src/game_settings.ini` under `[Game]`, music/SFX sliders + No Music/No Sound FX,
font selection (proportional/fixed, pushed to GSM), and a date-stamped file Backup/Restore.

## Purpose
Let the player configure: 9 game checkboxes (sound/toolbar/3D/stretch/autoload/autosave/
automap-cursor), music & SFX volume, mute toggles, fonts, and backup/restore the working
directory files.

## State
- Fonts: `currentPropFont` (MS Sans Serif 8), `currentFixedFont` (Courier New 9); buttons
  `propFontButton`/`fixedFontButton` show "Family (size)".
- Game toggles wired with `wireOption(box,key)` → load from `Game/<key>`, save on toggle.
- Audio: `musicVolSlider` (0-100), `sfxVolSlider`, `noMusicCheckBox`, `noSoundFxCheckBox`.
- Backups: `lastBackupLabel`, `backupButton`, `restoreButton`.
- OK/Cancel.

## Data sources
- `src/game_settings.ini` (`QSettings`, IniFormat): `[Game]/<key>` booleans, `[Audio]/MusicVolume`.
- Live audio: `audioManager::instance()` (`setMusicVolume/getMusicVolume/setSfxVolume/getSfxVolume/setSfxVolume`, `musicVolumeChanged` signal, `stopAllAudio`, `playMusic`, `setSfxVolume`).
- Fonts → `gsm->setProportionalFont/setFixedFont`.
- Backup/restore: `QDir` copy of the cwd into `backup/YYYY-MM-DD/` and back.

## UI layout
Fixed 850×550. Top grid: Game Settings group (9 checkboxes, 2 cols) | Font Settings group
(prop font button, fixed font button, Default) ; Audio group (Music Vol slider + No Music,
Sfx Vol slider + No Sound FX); File Backups group (last-backup label, Backup, Restore);
OK/Cancel row.

## Helpers (file-static)
- `saveOption(key, checked)` → `[Game]/<key>`.
- `saveMusicVolume(v)` → `[Audio]/MusicVolume` clamped 0..1.
- `backupFilesToDateSubfolder(dir)` → copy cwd files (files only) into `backup/<today>/`, overwriting same-named files; returns all-success.
- `restoreFilesFromDateSubfolder(dir)` → copy `backup/<today>/*` back over cwd; returns all-success.

## Method table
| Method | Responsibility |
|---|---|
| ctor | Set window/title/fixed size/fonts, `setupUi`, wire OK/Cancel/No Music/Default/Backup/Restore, `wireOption` the 9 game toggles, wire No Sound FX → setSfxVolume(0 or 0.75). |
| `setupUi` | Build the grid/group tree and sliders (music volume seeded from ini or audioManager; sfx from audioManager). |
| `onNoMusicToggled(checked)` | Checked → `stopAllAudio`; unchecked → `playMusic("resources/waves/main.wav")`. |
| `onOkClicked` / `onCancelClicked` | `accept()` / `reject()`. |
| `onDefaultClicked` | Reset fonts to the two defaults and update the button labels. |
| `onBackupClicked` / `onRestoreClicked` | Run the copy helpers on "."; on success set `Last Backup: <today>`. |
| `onSelectProportionalFont` | `QFontDialog::getFont` → store + update label + `gsm->setProportionalFont`. |
| `onSelectFixedFont` | Modal `QFontDialog` → store + update label + `gsm->setFixedFont`. |

## Data flow
- Toggles → ini (immediate, live).
- Sliders → audioManager (live) + ini for music; sfx volume is live-only.
- Font pick → GSM (live).
- Backup/Restore → filesystem copies.

## Signals / slots
Button/checkbox/slider signals → handlers; `audioManager::musicVolumeChanged` → sync the slider (with `QSignalBlocker`).

## Error handling / edge cases
- Music volume is clamped 0..1 and seeded from ini if present, else the audio manager.
- Slider↔manager sync is guarded to avoid loops.
- Backup/restore operate on the cwd (files only, no recursion) and overwrite; a missing backup folder just fails (debug log).
- No Sound FX sets SFX to 0.0 or 0.75 (the "normal" level is hardcoded).
- Backup/restore run on the game's working directory — running from the build dir backs up build outputs.

## Integration
- Persists to the same `game_settings.ini` the rest of the game reads.
- Fonts flow into GSM for all windows; audio flows into `audioManager`.

## Verification
- `make` + `make check`.
- Manual: toggle a setting → restart → persists; move music slider → audio + ini update; Backup → Restore round-trips files; font change applies app-wide.
- Note: No Sound FX hardcodes 0.75 as "on" — confirm that matches the intended default.