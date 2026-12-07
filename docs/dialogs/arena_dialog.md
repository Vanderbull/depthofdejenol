# `ArenaDialog`

`src/arena_dialog/ArenaDialog.cpp` (685 lines) — the 10-wave arena challenge. Unlike the
dungeon, the arena is a self-contained, real-time-feeling turn combat that drives the real
combat subsystem (`CombatState`, `TurnEngine`, `CombatActions`, `MonsterAI`,
`CombatDeathHandler`, `EncounterBuilder`) but builds its own participants from party data.

## Purpose
A repeatable survival challenge: survive up to 10 waves of monsters, score kills/damage/rounds,
record the run in `ArenaRecords` and in `HallOfRecords`. Ties into `ArenaWavesCleared` for
achievements. Not the same as a dungeon encounter — no map, no exploration.

## State
Owns (members, see header):
- `std::unique_ptr<CombatState> m_combatState` — participants, initiative, HP, statuses.
- `std::unique_ptr<TurnEngine> m_turnEngine` — turn order / advance.
- `std::unique_ptr<CombatActions> m_combatActions` — attack / cast / use item / isPlayerTurn / tickStatusEffects.
- `std::unique_ptr<MonsterAI> m_monsterAI` — enemy turns.
- `std::unique_ptr<CombatDeathHandler> m_deathHandler` — constructed (processDeaths is intentionally not wired; the arena checks liveness itself).
- Round scalars: `m_currentWave`, `m_totalScore`, `m_totalKills`, `m_totalDamageTaken`, `m_totalRounds`,
  `m_waveResults` (`QList<Arena::WaveResult>`), `m_inCombat`, `m_arenaComplete`.
- File-static scalars: `selectedMonsterIdx`, `waveDamageTaken`, `waveRounds`, `waveKills`.
- Widgets: title, wave, score, party-HP, monster-HP labels, message log, target list, and the
  Start / Fight / Flee / Attack / Defend / Cast Spell / Use Item / Next Wave / Exit buttons.

## Data sources
- Party: `gameStateManager::instance()->getPartyMembers()` (names, hp, maxHp, strength,
  constitution, dexterity, level, mana, maxMana, inventory).
- Ng+ modifier: `gsm->getNgPlusLevel()`.
- Scoring: `Arena::monsterCountForWave`, `Arena::monsterLevelForWave`, `Arena::totalScore`,
  `Arena::arenaName`, `Arena::WaveResult`, `Arena::Score`.
- Persisted: `ArenaWavesCleared` (int), `ArenaRecords` (QVariantList), `CurrentCharacterName`.
- RNG: `QRandomGenerator` via the combat engine (not touched directly in this file).

## UI layout (top → bottom)
1. `m_titleLabel` — `Arena::arenaName()`, centered, Georgia 24pt (scaled).
2. `m_waveLabel` — "Wave N / 10", "Arena Complete!", or "Welcome to the Arena".
3. `m_scoreLabel` — `Score: S | Kills: K | Damage: D`.
4. `m_partyHpLabel` — `Party: Name: cur/max | ...` for living players.
5. `m_monsterHpLabel` — `Monsters: Name: cur/max | ...` for living enemies.
6. `m_messageLog` (`QListWidget`) — chronological combat narrative, auto-scrolls to bottom.
7. `m_targetList` (`QListWidget`) — living non-player participants; row index stored in `Qt::UserRole`.
8. Button row (single expanding row): Start, Fight, Flee, Attack, Defend, Cast Spell, Use Item, Next Wave, Exit.

## Method table (responsibilities)
| Method | Responsibility |
|---|---|
| ctor | Build the five combat objects, set window flags (standard window, min/max/close), `setupUi`, `updateUI`, `scaleGeometry`. |
| `applyScaling(QWidget*)` / `scaleFonts()` / `scaleGeometry()` | High-DPI scaling: fonts via `ResolutionScaler::scaleFontSize`, minimum sizes / button heights via `scaledSize`/`scaleSize`, then recurse into `findChildren<QWidget*>`. `scaleGeometry` makes the window full-screen and refreshes layout. |
| `resizeEvent` | Re-run `scaleGeometry` + layout `activate()` on every resize. |
| `setupUi` | Build the full widget tree, set window title, minimum size (600×500 scaled), connect 9 buttons. |
| `on_startButton_clicked` | Reset wave/score/kills/damage/rounds/waveResults, `m_arenaComplete=false`, clear log, log opener, `startWave(1)`. |
| `startWave(int wave)` | Clear combat; build `monsterCountForWave` monsters (HP `20 + level*5`, ATK `5 + level*2`, DEF `2 + level`, etc., `damageMod = 100 + level*5`, `swings = 1`, `levelScale = level/2`); append party members (HP/MP/strength/dex/level from `Character`, `damageMod = 100`, row = Front for first 2 else Back); roll initiative; start round; log; `updateUI`; `advanceCombat`. |
| `on_fightButton_clicked` | Alias of `on_attackButton_clicked`. |
| `on_attackButton_clicked` | Auto-pick first living non-player if `selectedMonsterIdx` invalid; `combatActions->attack(idx,result)`; log; increment `waveKills` and clear selection if the target died; mark current acted; `advanceCombat`. |
| `on_defendButton_clicked` | Set current participant `isDefending = true`; log; `advanceCombat`. |
| `on_spellButton_clicked` | Requires player turn; casts "Fireball" at `selectedMonsterIdx` (auto-picks if none); on kill increments `waveKills` and clears selection; marks acted; `advanceCombat`. |
| `on_useItemButton_clicked` | Requires player turn; maps current player index → party index (`currentIdx - monsterCount`); finds first Potion/Heal/Bandage in that character's inventory; `combatActions->useItem(itemIdx, hero, result)`; logs; marks acted; `advanceCombat`. |
| `on_fleeButton_clicked` | Logs flee, records score, ends combat, re-enables Start, disables Next Wave, `updateUI`. |
| `on_nextWaveButton_clicked` | If `m_currentWave < 10`, `startWave(m_currentWave + 1)`. |
| `on_exitButton_clicked` | `accept()`. |
| `advanceCombat` | If all monsters dead → `handleVictory`; if all players dead → `handleDefeat`; if not player turn → `monsterAI->takeTurn()`, accumulate `waveDamageTaken` from HP deltas, `nextTurn()` else round-over (`startRound`, `waveRounds++`, `tickStatusEffects`); update log + UI. If player turn → tick status effects only (the action handlers already advanced the turn). |
| `handleVictory` | Append `WaveResult{cleared=true}`, accumulate totals, set `ArenaWavesCleared`, log; if wave ≥ 10 → `m_arenaComplete`, log, `recordScore`; else enable Next Wave; re-enable Start; `updateUI`. |
| `handleDefeat` | Append `WaveResult{cleared=false}`, accumulate totals, `recordScore`, re-enable Start, disable Next Wave, `updateUI`. |
| `recordScore` | Build `Arena::Score` (heroName from `CurrentCharacterName`, wavesCleared, totalKills, totalDamageTaken, totalRounds, `Arena::totalScore(m_waveResults)`), append a record map to `ArenaRecords`, log final score. |
| `updateUI` | Repopulate wave/score/HP/target labels; rebuild target list (row → index); set button enablement (`Start` when not in combat and not complete; combat buttons when in combat and player turn; Flee when in combat; Next Wave when a completed wave exists and wave < 10). |
| `logMessage` | Append to `m_messageLog` + `scrollToBottom`. |
| `clearCombat` | Clear `CombatState`, reset `selectedMonsterIdx`. |

## Data flow
- Start → `startWave` → build `CombatState` participants (monsters first, then party) → `rollInitiative` → `advanceCombat` → monster turn or player turn.
- Player action (`attack`/`castSpell`/`useItem`/`defend`) → mutate `CombatState` → `markActed` → `advanceCombat` → either dispatch `MonsterAI` turn or tick statuses.
- Wave cleared → `handleVictory` → append result, update `ArenaWavesCleared`, maybe `recordScore`.
- Run end (flee/win/loss) → `recordScore` → append to `ArenaRecords` in GSM (persisted via the normal game-state save).

## Signals / slots
All internal; `QPushButton::clicked` → the `on_*Button_clicked` slots. No cross-dialog signals. `Exit` uses `accept()`.

## Error handling / edge cases
- **Double-counted wave clear (bug):** `recordScore` does
  `score.wavesCleared = m_waveResults.size();` then loops and `++` for each `r.cleared`.
  A fully cleared 10-wave run records `20`. Should be `std::count_if(..., &WaveResult::cleared)` or just the cleared count. (See note at end.)
- `on_useItemButton_clicked` computes `partyIdx = currentIdx - monsterCount` by counting non-players; correct because monsters are always added first in `startWave`, but fragile if the composition changes — prefer storing a player→participant map.
- No explicit `isPlayerTurn()` guard on `on_defendButton_clicked` (button disabled when not, but the slot itself does not check).
- Flee records a score with whatever wave progress exists; a flee on wave 1 still appends a `cleared=false` result.
- Monster combatants are named `Wave N Monster M`; party rows use Front/Back by index (only first 2 are Front).
- `m_deathHandler` is constructed but `processDeaths` is never called (arena handles death via `isAlive`).

## Integration
- Consumes `CombatState`/`TurnEngine`/`CombatActions`/`MonsterAI` shared with the dungeon, so arena rules match combat rules (status ticks, initiative, damage scaling).
- Writes `ArenaWavesCleared` (achievement hook) and `ArenaRecords` (Hall of Records / endgame).
- `recordScore` is the single funnel for run results; both victory and defeat call it.

## Verification
- Build: `qmake6 blacklands.pro && make -j$(nproc)`.
- `make check` (RNG-sensitive: set a high actor speed for deterministic turn order if writing an arena test).
- Manual: Start → clear wave 1 with no kills lost → verify `ArenaWavesCleared == 1`; complete all 10 → confirm `ArenaRecords` has one `type:"arena"` entry and that the double-count above is the only anomaly.