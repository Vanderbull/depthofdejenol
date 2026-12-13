# Playtest — Tick-Based Combat (v7.16.0)

Build: `make -j$(nproc)` (clean rebuild exit 0). Run `blacklands`, enter the
dungeon, and fight a room with 1–2 monsters. Watch the combat log panel and the
combat group bar (Group: N / Auto button).

## Combat controls (tick mode)
- Buttons: Attack, Defend, Flee, Item, Spell, Row, Auto (checkable), Group label.
- Keys **in combat**: `F` toggle auto, `D` defend, `Z/X/C/V` select groups 0–3,
  `S` spell. Movement/menus are blocked in combat.
- **Outside combat** (must still work): WASD move, QE rotate, T stairs, F fight,
  O open, R rest, H eat, S spell, U teleport, I inventory, C character sheet,
  1 char dialog, D drop, M minimap, V reveal map, Escape menu.
- Tick = ~2 s. Each tick: aggression roll → your action (or auto-attack) →
  companions auto-attack/bind-decay → hostile monsters act → deaths/status →
  victory/wipe.

## Scenarios (do in order, note expected vs actual)

1. **Basic tick, auto OFF.** Enter a monster room (or Fight). Confirm the log shows
   the opening and that monsters act each ~2 s. Confirm your character does NOT
   attack until you press Attack. *Pass:* you wait for input; enemies act; no freeze.
2. **Auto ON + group targeting.** Press F (or Auto). Confirm you auto-attack the
   selected group each tick. Press Z/X/C/V to switch 0–3; confirm the next attacks
   hit the newly selected group's front living monster. *Pass:* fires each tick on
   the selected group; label updates; exactly one player action per tick (no double).
3. **Defend.** Press D (or Defend). Confirm reduced incoming damage next ticks vs.
   attacking. *Pass:* defense reduces damage; no auto-attack while defending.
4. **Hostility / aggression / provocation.** If a Neutral/Friendly group exists:
   confirm it may flip Hostile on a tick with a free opening strike ("turns hostile!
   (free opening strike)") and your auto-attack is skipped that tick. Then attack it
   while neutral → confirm it turns Hostile immediately and fights back. *Pass:*
   flips/provocation work; free strike skips your auto that tick.
5. **Companions + bind break.** With a bound companion: confirm it auto-attacks a
   hostile group each tick. Over ticks, confirm bind decays and eventually
   "bind broke — it turns hostile" and it fights as an enemy (watch group count). *Pass:*
   companion attacks; bind decays; break → hostile group acts.
6. **Multi-monster group + deaths.** Fight a group with several instances of one
   monster ("base 1/2/3"). Confirm swings carry to the next monster when the front
   dies; each monster acts each tick. Kill one → confirm it's removed from the map
   (no lingering target) and the group advances. *Pass:* swings spill; deaths logged
   + map cleaned; front advances.
7. **Item / Spell / Flee resolve the round once.** Use an Item: confirm it applies,
   the rest of the round resolves, the tick resumes, and NO second player attack
   from the same tick (correct actor = current character). Cast a Spell: confirm
   damage to the selected/first monster, round resolves, no double player step,
   tick resumes, caster = current character (check if multi-party). Flee: success =
   combat ends, monsters removed, re-enter OK; failure = you stay in combat and
   monsters/companions act that tick, tick resumes. *Pass:* exactly one resolution
   per action; correct actor; timer resumes; flee success cleans the map.
8. **Victory / wipe.** Kill the last monster → tick stops, rewards/XP, combat bar
   hides. Let the party wipe (or solo die) → tick stops, game-over/respawn, no
   phantom ticks after combat ends. *Pass:* timer stops on end; no leaked ticks.
9. **Edge cases.** Room with >4 distinct monster templates → monsters still act
   (safety loop), note how many groups formed (cap 4). Queued spells Shift+# mid-
   combat → cast + resolve. Chest action `o` mid-combat (if allowed) → resolves.
   Bind break while auto ON → no hang/crash (group cap). *Pass:* no hang/crash.
10. **Regression (outside combat).** All non-combat keys/buttons above still work;
    combat Exit is lower-right labeled "Exit"; About/mainMenu untouched.

## Report back (per issue)
- What you did: room/monster, party + companions, auto on/off, selected group,
  the action (Attack/Defend/Item/Spell/Flee/key).
- What happened: log lines (copy the relevant ones).
- Expected vs actual. Screenshot/log excerpt if handy.
- If it hung/crashed: the last log line before it stopped.

Note: logic was NOT unit-tested (your testers' lane); this list is the manual
verification pass. Balance knobs: tick interval `m_tickIntervalMs` (2 s),
aggression/chance in `CombatState`, damage formula in `CombatActions::attackFor`.