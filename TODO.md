# TODO — check later

Open items / caveats to revisit. Tracked per LVC slice; verify against a real
build + playtest before closing.

## Art / rendering (first slice)
- Bestiary now prefers resources/images/monsters/mon<picture>.jpg for pictures
  1-13, falls back to MON*.jpg, and reports missing portraits.
  tools/check_art.py: 401 entries, 121 via mon, 280 via MON, 0 missing; 43
  unreferenced files (mostly generated PNGs, plus MON1.png/mage.jpg/mon13.png).
  Mapping/adoption of the unreferenced art is a later slice.

## Engine / rendering (first slice)
- ADR-0001 + core `Rng`/`TurnScheduler` + `ContentRegistry` (bestiary) +
  `CombatEngine` facade over existing `CombatState`/`TurnEngine`/`CombatActions`;
  `tools/engine_probe` deterministic encounter probe. Renderer preview:
  `src/engine/render` (`Renderer` seam + `QGraphicsArenaRenderer`, QGraphicsScene
  arena with Art portraits/HP bars) and `tools/engine_render/render_preview`
  (GUI + `--save` PNG). Game build green; probe PASS 3/3; preview builds and
  offscreen-renders 1200x800. Facade/UI wiring: debug-only `engine` command opens
  `EngineCombatPreviewDialog` (CombatEngine + renderer + log; existing combat
  untouched). Dungeon/city slice: `engine/world` WorldFacade + `WorldRenderer` +
  `tools/engine_world` probe/render + debug `world` command (existing dungeon/city
  untouched). Dungeon/city content/UI wiring: level-aware WorldFacade (1–16) +
  floor selector in `WorldPreviewDialog` + 16-level probe; next: real dungeon/city
  flow wiring. v7.26.2: world generation aligned to the real dungeon (30x30/40
  rooms/level+12345); markers/stairs still need the real-flow wiring.

## Fixed — v7.15.0 (all five v7.14.0 companion-combat caveats)
Implemented and verified (clean build 0 errors; `make check` guards pass 3/3).
Playtest to confirm balance:

- [x] **C1 — targeting:** friendly allies now target the lowest-HP living
      monster (finish kills) instead of the first one.
- [x] **C2 — status durations:** per-condition combat durations are persisted
      per companion (`CompanionStatusDurations`) and restored on re-entry, so a
      still-poisoned/blinded companion keeps its remaining rounds. Heal clears
      durations too.
- [x] **C3 — optional participation:** OptionsDialog toggle
      "Companions Fight in Dungeon" (QSettings, default on). Off = companions
      stay stowaways and don't join combat.
- [x] **C4 — downed companions:** auto-revive to full (clear status+durations)
      when the party returns to the city (`GameMenu::onDungeonExitToCity`);
      Confinement Heal still revives mid-dungeon.
- [x] **C5 — bind decay → hostile:** bind decays 2/turn during dungeon
      exploration; at 0 the companion "breaks free" and fights the party as a
      hostile enemy (reuses MonsterAI, attacks the party). New/legacy
      companions start bound (bind 100 / absent=intact); Renew re-binds to 100.

## Playtest watch (edge cases to confirm)
- [ ] Bind decay rate (2/turn) pacing — is a break within a typical run?
- [ ] A broken companion killed in combat stays owned at HP 0 / bind 0 — the
      player must Heal (revive) + Renew (re-bond). Should killing it remove
      ownership instead? Confirm intent.
- [ ] Hostile broken companion is targeted by the player + friendly allies but
      NOT by other monsters (monsters only target players) — asymmetry; playtest.
- [ ] Bind decays per `updateTorchState` call (per move) — confirm it doesn't
      double-decay on any path.
- [ ] The "Companions Fight" toggle is a user preference (QSettings), not
      save-state — intentional, but confirm.

## Regression watch
- [ ] City Seer button (orphaned connect + "Temple" gate) — fixed in code
      (v7.13.1). Confirm the dialog opens for all alignments and
      charges/refresh gold correctly in a real playtest.

## Playtest tooling + quest manager (v7.20.0)
- [x] Slice 1 (done): gated human PlaytestConsole (debug-only, ENABLE_DEBUG_TOOLS),
      in-game via `Ctrl+Shift+Y` hotkey, driving the REAL quest board
      (accept/kill/fetch/complete/reset) + flags + `quests` readout. Release
      stripped (verified via nm). Doc: docs/playtest/PLAYTEST_TOOL.md.
- [x] Slice 2 (done): inspector overlay (in-game via `Ctrl+Shift+O` hotkey +
      `overlay` cmd; live quest progress + gold) + snapshots (`snap save/load`)
      + bug exporter (`bug export`) — all in-game console commands.
- [ ] Slice 3: REMOVED — headless automated harness dropped per user (framework
      is in-game hotkey/console only; no headless/CLI mode). Project `make
      check`/unit tests remain as build gates (not the playtest framework).
- [x] Slice 4 (done): inventory give/remove + same-floor `teleport` wired to the
      real `gameStateManager` (`addItemToCharacterByName` builds a HeldItem via
      ItemDatabase; remove scans `members[idx].inventory` by slot and calls
      `removeItemFromInventory`; teleport sets `DungeonX/Y` game values, bypassing
      collision). Console switched QDialog->QWidget so it stays open and out of
      the dialog stack `GameMenu::enterCity()`/`onDungeonRequested()` re-create
      (no more close-after-command / drop to main menu). Verified: debug+release
      clean, `make check` PASS/FAIL=0, release strips console via nm, debug
      includes it. Doc: PLAYTEST_TOOL.md. Caveats: remove is slot-based (re-scans);
      teleport is same-floor, map/minimap refresh on next move/action, floor
      changes via stairs/teleporters; console item names are single tokens.
- [ ] Quest manager + event bus (FUTURE refactor, tracked): decouple quest
      definitions/progress/rewards into one normalized subsystem emitting events
      the UI + console subscribe to; retire board statics. Would centralize
      payout/subscription; NOT a prerequisite for the tool (tool drives the real
      board now). Adopt only if it simplifies continued development.

## Combat-controls spec (manual) — pending slices
v7.22.0 DONE (pushed 10e6a3b): disengage (F) replaces the removed auto-toggle;
combat is now always auto-fight (manual single-active mode deleted).
Each slice below = one LVC commit with its own semver bump (new mechanic = MINOR):

- [ ] **Running away** — allow movement in combat (currently blocked,
      DungeonDialog `if (m_inCombat) ignore`) + retreat out of a room. The
      flee-encounter action (PendingAction::Flee) exists but is not the same as
      walking/retreating. Biggest slice (combat movement is a real-time/grid
      concern; also affects the "move freely in combat" rule).
- [ ] **Steal & escape** — thieving class (Thief/Scavenger/Ninja) opens a chest
      during combat (o), grabs loot, runs. `o`=Open Chest exists (non/combat)
      and post-combat loot chests exist, but the "thief opens chest DURING
      combat, steals, runs" flow is not wired. Needs a player-thief gate +
      combat chest-open + escape.
- [ ] **Charm → fighting companion** — charm spells exist (SpellCastingDialog
      sets effectApplied="Charm") and companions/bind exist, but no runtime
      wiring adds a charmed monster as a combatant that fights for you. Wire
      the charmed monster into the party/combat as a companion.

Caveats / open questions from the disengage slice (v7.22.0):
- [ ] Disengage targets the ACTIVE/controlling character, not a "selected"
      cursor — the tick engine has no separate selection. Confirm intent (or add
      a selection cursor).
- [ ] "Disengage… focus on moving out of the room" — stop-attacking works, but
      movement is still blocked in combat; the actual room-exit needs the
      running-away slice above.
## ECS slices
- [x] Character ECS wiring: core/probe + central bridges wired (`src/ecs/CharacterEcs`, PartyManager/GSM/Dungeon/Tavern/Spell, pack/load sync); Party remains persistence/projection. Audit/parity/DTO decision closed: `setCharacterStatus`/poison/blind/fire update ECS + legacy mirror; `updatePartyMemberHP` repointed; poison/snare/blackout sync; `tools/test_character_ecs_parity.cpp` passes PartyManager/XP/status/save-load; Party map is the save snapshot and the ECS DTO is not embedded.
- [x] Party ECS membership/active: `src/ecs/PartyEcs.{h,cpp}` owns roster/active + stable entity links; PartyManager/GSM central add/remove/active/resurrect; `CharacterEcs::removeMemberEntity` reindexes in index order; `tools/test_party_ecs.cpp` passes add/cap/active/remove/empty/reload parity. Party map + `ActiveCharacterIndex` remain the save; PartyLinks removed as stale projection. Residual: companion/combat ECS scope separate.
- [x] Inventory/equipment ECS: `EconomyEcs` owns `EquipmentComponent`; `src/inventory/InventoryOps.{h,cpp}` holds shared list rules/guards; `Character::equipItem/unequipItem` delegate; `gameStateManager` equip/unequip calls ECS-first and refreshes Party; `tools/test_inventory_ecs.cpp` passes seed/stat/guild/slot/two-handed/cursed rejections, invalid no-mutation, Party projection, JSON round-trip, and Character parity. `docs/engine/INVENTORY_ECS.md`; `Party` remains projection/save. Residual: Character/guild ECS separate.
