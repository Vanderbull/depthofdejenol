# Fighting — Tick Combat Design & Playtest Tasks (v7.16.0)

Reference for how combat SHOULD work (design doc §1–§6, as implemented) and the
manual playtest tasks. Logic was not unit-tested (testers' lane); this is the
manual verification pass. Balance knobs: `m_tickIntervalMs` (2 s),
aggression/chance in `CombatState`, formula in `CombatActions::attackFor`.

---

## Part 1 — How fighting should work (spec)

### Model
- Tick-based, semi-auto real-time. Combat inside the current dungeon tile/room;
  **no movement grid**. Leaving the tile (step/flee/teleport) aborts the encounter.
- A real-time timer fires a **Combat Tick (Round) every ~2–3 s** while in the dungeon.

### Encounter composition
- **Player:** up to 4 characters; each may hold up to 4 bound monster companions.
  Only active party members + bound companions act in the room.
- **Enemy:** up to **4 Monster Groups (Group 0–3)** per room; each group holds 1..K
  instances of ONE monster template, sharing a UI slot (**Z/X/C/V** hotkeys).

### Hostility state machine (§2)
- Each group starts **Hostile / Neutral / Friendly** (monster type, alignment,
  charisma/guild checks).
- If any group starts Hostile → combat starts immediately.
- **Per-tick aggression roll** in rooms with Neutral/Friendly groups. If a group
  flips to Hostile on a tick it gets a **free opening strike** that tick, skipping
  the party's automated actions for that round (manual pending actions still resolve).
- **Provocation:** pressing Fight (f), casting an offensive spell, or using an
  offensive item forces target groups Hostile.

### Stats & modifiers (§3)
Every combatant (Player/Companion/Monster): Attack (A) & Defense (D) from active
guild combat rating + weapon/armor + STR/DEX + buffs. **Swings/round** 1..M from
level/DEX/guild Multiple Swings. **Size**: smaller = higher evasion (harder to hit),
larger = survivability/HP scaling. Guild combat abilities **non-stacking** (only the
active guild applies): Fighting (hit/damage), Critical Hit (% per swing, 2–4× or
instant-kill low-tier), Backstabbing (% opening strike), Thieving/Perception
(chest `o` mid-combat / detect hidden). **Elemental/status resistances** 0–100% vs
Fire/Cold/Electrical/Mind/Magic/Poison/Disease/Acid/Stone/Paralysis.

### Per-tick resolution order (§4)
1. **Player action:** manual override (buffed spell/item via Shift+#, or chest `o`)
   executes; or **Defend (d)** → skips attacking, gets a Defense multiplier this
   tick; or **Auto-attack (f, engaged)** → targets the selected group (0–3),
   executes N swings sequentially, and if a swing kills the front monster the
   remaining swings carry to the next monster in the same group (or spill over).
2. **Companion actions:** each bound companion auto-attacks (and its bind decays;
   when it breaks it becomes a Hostile group and fights as an enemy).
3. **Enemy group actions:** each living monster in each Hostile group acts (melee
   swings / ranged-breath elemental / spellcasting).
4. **Status ticks**, then **victory/party-wipe** → end combat.

### Damage formula (§5)
Hit chance (clamped): `clamp(0.50 + (A−D)·k_hit + SizeMod, 0.05, 0.95)`.
Then apply: crit (2–4×), backstab (high-multiplier opening strike), elemental
resistances (mitigation %), active-guild-only combat. Damage = base × hit × mods.

### Data structures (§6)
`CombatState`: participants (per-instance HP), `MonsterGroup` (template, member
indices, attitude), `AggressionResult`, `kMaxGroups=4`, `addGroup/group()/
groupCount()/setSelectedGroup()/livingMembers()/groupAliveCount()/groupAllDead()/
setGroupAttitude()/rollAggression()/advanceTick()`. `CombatParticipant` tick
modifiers: `sizeClass`, `resistances[10]`, `guildCombat`, `backstabChance`,
`critChance`, `bindStrength`/`maxBindStrength`. `DungeonDialog`: tick timer
(`m_combatTickTimer`, `m_tickIntervalMs`), `m_pending` (queued action), `m_autoAttack`,
`m_rng`, `m_currentCharParticipant`, `m_currentTick`/`m_tickDt`.

---

## Part 2 — Playtest tasks (do in order; note expected vs actual)

**Prep:** run `blacklands`, enter the dungeon, fight a 1–2 monster room. Watch the
combat log + group bar (`Group: N` / Auto). In-combat controls: buttons
Attack/Defend/Flee/Item/Spell/Row/Auto; keys **F** auto, **D** defend,
**Z/X/C/V** groups 0–3, **S** spell. Movement/menus blocked in combat. Tick ≈ 2 s.
(Outside combat: WASD/QE/T/F/O/R/H/S/U/I/C/1/D/M/V/Escape must all still work;
combat Exit is lower-right "Exit"; About/mainMenu untouched.)

1. **Basic tick, auto OFF.** Enter a monster room (or Fight). Confirm monsters act
   each ~2 s and your char does NOT attack until you press Attack. → *You wait for
   input; enemies act; no freeze.*
2. **Auto ON + group targeting.** Press F/Auto. Confirm auto-attack on the selected
   group each tick. Press Z/X/C/V to switch 0–3; confirm next attacks hit the new
   group's front living monster. → *Fires each tick on selected group; label updates;
   exactly one player action/tick (no double).*
3. **Defend.** Press D/Defend. Confirm reduced incoming damage next ticks vs
   attacking. → *Defense reduces damage; no auto-attack while defending.*
4. **Hostility / aggression / provocation.** If a Neutral/Friendly group exists:
   confirm it may flip Hostile on a tick with a free opening strike ("turns hostile!
   (free opening strike)") and your auto is skipped that tick. Then attack it while
   neutral → confirm it turns Hostile immediately and fights back. → *Flips/provocation
   work; free strike skips your auto that tick.*
5. **Companions + bind break.** With a bound companion: confirm it auto-attacks a
   hostile group each tick. Over ticks, confirm bind decays then "bind broke — it
   turns hostile" and it fights as an enemy (watch group count). → *Companion attacks;
   bind decays; break → hostile group acts.*
6. **Multi-monster group + deaths.** Fight a group with several instances of one
   monster ("base 1/2/3"). Confirm swings carry to the next monster when the front
   dies; each monster acts each tick. Kill one → confirm it's removed from the map
   (no lingering target) and the group advances. → *Swings spill; deaths logged +
   map cleaned; front advances.*
7. **Item/Spell/Flee resolve the round once.** Item: applies, rest of round resolves,
   tick resumes, **no second player attack** same tick (actor = current char). Spell:
   damage to selected/first monster, round resolves, no double step, tick resumes,
   caster = current char (check multi-party). Flee: success = combat ends, monsters
   removed, re-enter OK; failure = you stay in combat, monsters/companions act that
   tick, tick resumes. → *Exactly one resolution per action; correct actor; timer
   resumes; flee success cleans map.*
8. **Victory / wipe.** Kill the last monster → tick stops, rewards/XP, combat bar
   hides. Let the party wipe (or solo die) → tick stops, game-over/respawn, no
   phantom ticks after combat ends. → *Timer stops on end; no leaked ticks.*
9. **Edge cases.** Room with >4 distinct monster templates → monsters still act
   (safety loop), note groups formed (cap 4). Queued spells Shift+# mid-combat →
   cast + resolve. Chest `o` mid-combat (if allowed) → resolves. Bind break while
   auto ON → no hang/crash. → *No hang/crash.*
10. **Regression (outside combat).** All non-combat keys/buttons still work; combat
    Exit lower-right "Exit"; About/mainMenu untouched.

**Report per issue:** what you did (room/monster, party+companions, auto on/off,
group, action) → log lines → expected vs actual → screenshot/excerpt if handy →
if hung/crashed, the last log line before it stopped.