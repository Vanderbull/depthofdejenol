# Combat Module (`src/combat`)

A pure-logic, UI-free turn-based combat subsystem. It composes five collaborating
classes around a `CombatState` and a `TurnEngine`:

```
CombatActions (what a player may do) ─┐
MonsterAI      (what a monster does) ─┼─► TurnEngine ─► CombatState (participants, initiative, rounds)
VictoryReward  (rewards)             │
CombatDeathHandler (deaths/wipe/game over) ─┘
EncounterBuilder (spawn participants from MDATA5)
```

None of these include `<QWidget>`; the UI (`ArenaDialog`, `DungeonDialog` combat)
polls or drives them. Damage/death bookkeeping funnels through here so effects
never poke participant HP directly.

---

## 1. `CombatState` — the model

`CombatState.h` / `.cpp`

Holds participants, initiative order, round counter, and per-participant action
state. No Qt UI.

### 1.1 `CombatParticipant` (per combatant)
- Identity: `name`, `isPlayer`, `isAlive`, `row` (`Front`/`Back`), `ranged`.
- Stats: `hp/maxHp`, `att`, `def`, `speed` (initiative), `dex` (to-hit/initiative),
  `level`, `damageMod` (%), `swings`, `levelScale`, `mana/maxMana`.
- Action state: `hasActed`, `isDefending` (halves incoming damage this round),
  `hasFled`, `deathAnnounced`.
- Skill feats (cleared each round by `resetActedFlags`): `isParried` (next hit
  halved), `isDodged` (next attack misses), `canDualWield` (extra attack this round).
- Abilities: `canPoison`, `canBreathFire`, `canRegenerate`/`regenerateAmount`,
  `canCastSpells`.
- Statuses: `statusFlags` + per-effect durations (`poison/blind/fire/confusion`),
  school mechanics (`slowDuration/slowAmount`, `stunDuration`).
- Monster-only: `level`, `damageMod`, `swings`, `levelScale`, `can*`/`regenerate*`.
- `skillLevels` (skill→level) populated by the UI when a participant is built from a
  `Character`, used by `skillMod`/`skillCheck`.
- Monster fill: monsters default to the front row (no line to hide in); ranged
  attacks/spells/breath can reach the back row.

### 1.2 `CombatState` API
- `addParticipant`, `clear`, `participantCount`, `participant(i)` (ref).
- **Initiative**: `rollInitiative()`, `initiativeOrder()` (indices sorted by speed).
- **Turns**: `startRound()` (rolls initiative, resets acted flags), `nextTurn()`
  (advances to next living participant; `false` when the round is over),
  `currentTurnIndex`, `currentParticipant()`, `currentRound()`, `markActed`,
  `resetActedFlags`.
- **Queries**: `isCombatOver`, `livingPlayerCount`, `livingMonsterCount`,
  `livingPlayerIndices`, `livingMonsterIndices`, `reachablePlayerIndices(ranged)`
  (front row only for melee; all for ranged — this is how a back-row caster is
  protected).
- **Skills**: `skillMod(skillName/id, participantIndex=-1)` = skill level + dex
  bonus; `skillNameForId(skillId)` maps a database id back to a name.

---

## 2. `TurnEngine` — round/turn cycling

`TurnEngine.h` / `.cpp`

Thin wrapper over `CombatState` that the AI/actions use for turn progression:
`startRound` (roll initiative + reset acted), `nextTurn`, `currentRound`,
`isRoundOver`, `currentParticipantIndex`/`Name`, `markCurrentActed`,
`hasCurrentActed`, `isCombatOver`, `combatStatus()`, `livingPlayers()`,
`livingMonsters()`. It owns no state of its own beyond a pointer to `CombatState`.

---

## 3. `CombatActions` — player actions

`CombatActions.h` / `.cpp` (1069 lines — the largest file in the module).

Constructed with `CombatState*` and `TurnEngine*`. Every action mutates state and
returns a result (damage as `int`, or a result string; `SkillCheckResult` for
checks).

- **Skill checks** — `skillCheck(skillId or name, targetIndex, difficulty, result)`
  → `Success/PartialSuccess/Failure`; `disarmTrap` (Thievery), `search`,
  `forage`.
- **Attack** — `attack(targetIndex, result)` → damage or `-1` on miss. To-hit math
  is isolated in `attackerSkill(attacker)` and `targetArmorClass(target)`; both are
  compressed into a bounded d20 band because raw `att`/`def` scales differ wildly
  (monster `def` can exceed 300 vs character armour ~50, and monster rows have no
  usable Dex).
- **Defend** — `defend(result)` (halves incoming damage this round).
- **Casting** — `castSpell(target, spellPower, result)`; `castSpellAdvanced(target,
  spellName, manaCost, "min-max" damageRange, isAoE, result)`; `applySpellDamage`
  (pre-resolved damage flows through death handling); `applySpellDamageBySchool`
  (looks the spell up and applies its school mechanic via `SpellMechanics`);
  `castSpellBySchool` (resolve → check/deduct mana → roll from the spell's range →
  apply school mechanic); `castHeal`.
- **Items** — `useItem(itemIndex, Character& user, result)` applies the effect to
  both the `CombatParticipant` and the `Character`, then consumes the item.
- **Status effects** — `applyStatus`, `hasStatus`, `getStatusDuration`,
  `tickStatusEffects` (round-end), `cureStatus`, and queries `isBlinded`/
  `isConfused`/`isPoisoned`/`isOnFire` (blinded reduces to-hit, confused risks
  friendly fire, poisoned/fire are DoT).
- **Flee / turn** — `flee`, `isPlayerTurn`.
- **Feats/maneuvers** — `parry`, `dodge`, `dualWield`, `shieldBash`: each rolls a
  check and sets a per-round flag that modifies the next action (parry halves the
  next hit; dodge makes the next attack miss; dual-wield adds an attack;
  shield-bash deals 1d6 and stuns one round). `skillIdForName` maps a name to its
  database id.
- **Mana** — `hasEnoughMana(cost)`.

---

## 4. `MonsterAI`

`MonsterAI.h` / `.cpp`

Decides and executes a monster's turn: `takeTurn()` returns a description;
`isMonsterTurn()`; `decide()` → `Attack/CastSpell/Flee`; `chooseTarget()`. Uses
att/def and group data from the monster record. Kept separate from actions so the
decision logic is testable independently.

---

## 5. `EncounterBuilder`

`EncounterBuilder.h` / `.cpp`

Builds a `QList<CombatParticipant>` from an MDATA5 monster entry:
`buildEncounter(monsterName, monsterData, ngPlusLevel, floorLevel)`. `numGroups`
× `hits` determines spawn count; `MonsterBalance` scales stats by floor
(1.0 at floor 1) and NG+; `getGroupSize` and `getMonsterName(base, index)`
("Orc 1", "Orc 2") are helpers for the UI.

---

## 6. `VictoryReward`

`VictoryReward.h` / `.cpp`

From an MDATA5 entry: `calculateXp` (`levelFound * 100`), `calculateGold`
(`goldFactor * rand(1,10) * NG+ multiplier`), `calculateLoot` (rolls
`Item0–Item9` drops, filtering by item floor vs current dungeon depth), plus
`getMonsterLevel`, `getGoldFactor`, `getDropTable`.

---

## 7. `CombatDeathHandler`

`CombatDeathHandler.h` / `.cpp`

Bridges combat to party/game state: `isPartyWipe`, `isVictory`,
`deadPartyMemberCount`, `livingPartyMemberCount`, `processDeaths()` (call after
each action; returns messages), `handleGameOver()` (→ true on wipe), `reviveAllPartyMembers()`
(1 HP recovery), `isPartyMemberDead`, `getDeadPartyMemberNames`. Works with
`core/DeathRecovery.cpp` for the recovery flow.

---

## 8. Data flow (combat)

```
EncounterBuilder.buildEncounter ──► QList<CombatParticipant> ──► CombatState
                                                              │ rollInitiative / startRound
                                                              ▼
                                                    TurnEngine (turn cycling)
                                                              │
                          CombatActions ──(player actions)────┤
                          MonsterAI   ──(monster turns)──────┤
                                                              ▼
                                            death/status ticking ──► CombatDeathHandler
                                                              │
                                                    VictoryReward (XP/gold/loot)
                                                              │
                                                              ▼
                                              gameStateManager (XP/gold/items)
```

---

## 9. Invariants & gotchas

1. Melee reaches only the front row; ranged/spells/breach reach back — enforce via
   `reachablePlayerIndices(ranged)`, not ad-hoc checks.
2. `hasActed`/`isParried`/`isDodged`/`canDualWield` are cleared at round start —
   do not read them mid-round assuming persistence.
3. Attack damage returns `-1` on miss/failure; treat `-1` as "no damage", not a
   large negative.
4. Monster `def` can be huge and monster rows lack Dex — always use
   `attackerSkill`/`targetArmorClass`, never raw `att`/`def`.
5. Pre-resolved spell damage must go through `applySpellDamage(…BySchool)` so death
   and HP bookkeeping stay in the combat layer.
6. Monsters default to the front row; don't assume back-row monsters exist.