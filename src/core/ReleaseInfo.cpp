#include "ReleaseInfo.h"
#include "src/version.h"
#include <QPair>

QString ReleaseInfo::version() {
    return QString::fromLatin1(GameConstants::SEMANTIC_VERSION);
}

QString ReleaseInfo::versionString() {
    return "v" + version();
}

QString ReleaseInfo::releaseDate() {
    return "2027-01-02";
}

QStringList ReleaseInfo::releaseNotes() {
    return {
        "Phase 1: Core systems — items, equipment, combat, spells, guilds, save/load",
        "Phase 2: Combat — equipment-driven attacks, monster AI, group encounters, status effects",
        "Phase 3: Progression — XP table, level-up gains, guilds, spell learning, aging",
        "Phase 4: Dungeon depth — 15 floors, 15 themes, bosses, keys, secret doors, respawn",
        "Phase 5: Death and consequences — body carrying, resurrection, party wipe, rescue",
        "Phase 6: Win condition — quest chain, final boss, victory, Hall of Records, New Game Plus",
        "Phase 7: Town and quality of life — tavern, quest board, NPCs, alignment, character sheet, bestiary, journal, sound, shortcuts, tutorial",
        "Phase 8: Balance and release — difficulty curve, spell differentiation, item progression, gold sinks, packaging"
    };
}

QStringList ReleaseInfo::changes() {
    return {
        "Combat is tactical: pick targets, see each monster, use front/back rows",
        "Level-ups grant spendable stat points; the pool persists",
        "The main quest chain advances from play and grants its rewards",
        "Play time is tracked and the Hall of Records sorts by it",
        "Saves are versioned, migrated, and newer saves are refused",
        "Combat gives visual feedback on hits and deaths",
        "Core loop wired end to end: fight, loot, equip, level, descend",
        "Monster spellcasting, status effects (poison, blind, confusion, fire)",
        "Loot drops start unidentified; identify/uncurse at the General Store",
        "Bestiary unlocks a monster only once you have met it",
        "Journal records victories, level-ups, quests, deaths and identification",
        "Gold sinks charged for resurrection, identification, uncursing, guild leveling, rest and cures",
        "Aging causes stat decay and death by old age; the body reaches the Morgue"
    };
}

QString ReleaseInfo::systemRequirements() {
    return "Qt 6.0+, 2 GB RAM, 500 MB disk space";
}

QString ReleaseInfo::installerName() {
    return "blacklands-" + version() + "-linux-x64";
}

bool ReleaseInfo::isRelease() {
#ifdef QT_NO_DEBUG
    return true;
#else
    return false;
#endif
}

QString ReleaseInfo::banner() {
    return "Depth of Dejenol " + versionString();
}

QList<QPair<QString, QString>> ReleaseInfo::versionHistory() {
    return {
        {"7.27.35", "2026-12-31 — monster spawn ECS first slice: added additive MonsterSpawnEcs with stable IDs, position/template/origin/liveness components, wandering/lair/boss/respawn/move/despawn systems, versioned JSON, legacy map migration, and a deterministic headless probe."},
        {"7.27.37", "2026-12-31 — monsters spawn only when the party leaves the level: generation/entry no longer spawn lairs/boss; spawnLevelMonstersOnLeave spawns missing lairs/boss before the leave snapshot; return restores the snapshot without the 30% respawn; wandering triggers are not invoked during exploration; legacy Unknown monsters are not duplicated. Spawn candidates use retained room tiles (persisted/restored) or visited floor tiles for old saves; never walls/stairs. Restoring a level regenerates its deterministic wall/room layout and removes snapshot stairs from obstacles, so stale walls cannot block the stairs up. Loading an old save with empty roomTiles backfills them from the deterministic layout, so restored floors do not fall back to a tiny visited set and saves written later carry the layout. Chutes and pit falls now use the same leave path (spawn + store the current floor) as stairs, so those transitions no longer bypass monster spawning/saving. Entering the dungeon from the city also rebuilds the ECS from the floor and spawns missing lairs/boss, storing the floor; level-to-level transitions still spawn on leave."},
        {"7.27.36", "2026-12-31 — wired DungeonDialog through MonsterSpawnEcs: ECS sole floor-monster authority, ECS-driven wandering/lair/boss/respawn/move/despawn, combat-floor entity removed once on victory/flee, FloorMonsters restored as projection; per-tile death removal removed to stop early pack wipes; party-wipe cleanup removes the floor entity only when no combat monster remains alive; combat start reads the ECS entity directly."},
        {"7.27.34", "2026-12-31 — richer adventure log + debug combat math: combat log names targets and shows HP; defend states damage halving; debug builds append effective attack/defense, hit chance/roll/fumble, base and damage rolls, crit/backstab multiplier, resistance, parry/defend, final damage and target HP; legacy d20 attack included."},
        {"7.27.33", "2026-12-31 — Quest close fix + dungeon movement buttons removed: QuestDialog now hides and returns focus to the owning city instead of rejecting/closing out of it; dungeon Movement group buttons (^ v < >, Rotate L/R, Back) removed while keyboard movement remains."},
        {"7.27.31", "2026-12-31 — ECS quests + combined city quest dialog: per-character quest ECS with save/load/migration, shared QuestDialog with Board default and Main Quest tab, city main button removed, and dialog close no longer re-enters the main menu."},
        {"7.20.0", "2026-12-23 — Combat feed categorization + 1-man combat wipe fix: message feed tags every line by the 5-section category spec (per-hit XP, floor-tagged kills, spawn detection, classifier; no unsubstituted placeholders), and party participation is gated on hp>0 (not a stale isAlive flag) so a half-alive lone member is no longer dropped at combat start (0 living players -> instant game over); hunger/switch/XP/panel reconciled to the same HP-is-truth rule."},
        {"7.19.3", "2026-12-23 — Create-Character Guild Default + Combat Wipe/XP Fixes: create-character defaults to Nomad (pre-selected, label \"Selected Guild: Nomad\", reverts to Nomad when a race disallows the pick); removed the placeholder Tutorial button. Combat: melee streak now carries across the target monster group on a kill (was single-swing) ending on miss/non-lethal with per-monster resistance + maxSwings cap; per-hit XP on successful party hits; wipe failsafe requires every party member hp<=0 so a game over can't fire on a half-alive party."},
        {"7.19.2", "2026-12-20 — Playtest console focus/input fix with city subwindows + Guild Encyclopedia (Section 4) docs: non-modal city dialogs keep the in-game console input alive (always-on-top window, refocus, click-focus), and the persistent Guild Library is documented"},
        {"7.19.1", "2026-12-20 — Tick Combat, Companion/Party UI & Input/Options Polish: tick-based semi-auto real-time combat engine, companions fight in dungeon combat, Confinement companion-management pass, party-status/active-member UI, central input-action registry with help overlay + Options keybindings, weighted depth-band spawning, quicksand hazard removal, battle \"No actor\"/\"No caster\" fix"},
        {"7.0.0", "2026-12-11 — Content Completeness & Scope: content target pinned (401/370/49/20/15+10) with coverage guard, endgame/NG+ balance tuned, and a verified start→finish playthrough (7.0a–7.0c)"},
        {"6.1.0", "2026-11-02 — Skill & Ability System Overhaul: skill database, Character skill-point management, CharacterSheetDialog allocation UI, SkillBookDialog, companion skills, quest rewards, combat skill checks, spell slots, crafting skills (all 11 slices 6.1a-6.1k)"},
        {"6.0.0", "2026-10-12 — Spell & Balance Fix: mana +5/level, XP curve 30*n^1.2, Thunderclap/Storm spells, instant kill fix, monster XP fix"},
        {"5.9.0", "2026-10-12 — Dead Code Removal: removed 17 standalone prototype files from src/"},
        {"5.8.0", "2026-10-12 — Wire & Cleanup Round 4: removed dead SenderWindow class"},
        {"5.7.0", "2026-10-12 — Wire & Cleanup Round 3: removed dead ShortcutHelp class"},
        {"5.6.0", "2026-10-12 — Wire & Cleanup Round 2: removed dead DungeonMap, hid helplesson dwarf image placeholder, options backup timestamp updates"},
        {"5.5.0", "2026-10-12 — Wire & Cleanup: arena status effects tick, PlayerExperience wiring, partyUpdated signal test, RaceData guild eligibility test, removed dead code (bankpane/, legacy PartyManager)"},
        {"5.4.0", "2026-10-12 — Main Menu & Save System redesign: New Game requires a character, Load/Save complete game state, Assemble Party dialog replaces Character List"},
        {"5.3.0", "2026-10-12 — Aging & Lifecycle: characters age over time with race-specific decay and max age, coming-of-age ceremony at 18, retirement eligibility at 70, all lifecycle data persists in JSON saves"},
        {"5.2.0", "2026-10-12 — Savegame revamp: autosave uses PartyManager as single source of truth, party building from individual character files (1–4 members with their own inventory/equipment/hunger/guild data), CharacterListDialog preview with party size and clear selection, LoadPartyDialog with party preview showing members and levels, JSON-only save format (legacy .lua/.txt removed)"},
        {"5.1.0", "2026-10-12 — Main Menu redesign: Continue button with party preview, Load Party dialog, clear visual hierarchy, fixed grid collision, removed debug text"},
        {"5.0.0", "2026-10-12 — Survival: hunger is visible, food exists and can be bought and eaten, starvation death is a real death with a body and journal entry, one HP source of truth, a town resupply loop, and a whole party can be loaded at once (all 8 slices 5.1–5.8)"},
        {"4.0.0", "2026-10-11 — Endgame depth and replayability: New Game Plus carries the party and scales rewards, the Abyss mega-dungeon and Arena are wired, 25 achievements unlock and persist, and a balance pass fixes monster AC and dexterity so a full run is winnable in 10–15 hours (all 7 slices 4.1–4.6)"},
        {"3.0.0", "2026-10-11 — Tactical combat and character growth: all 9 v3.0.0 slices wired (target selection, per-monster display, front/back row, stat allocation, quest chain driver, play time, save versioning, combat visual feedback, repo hygiene)"},
        {"2.0.0", "2026-10-10 — Core loop complete: all 14 v2.0.0 slices wired (combat, equipment, XP, loot, death, persistence, monster spells, status effects, town, item ID, bestiary, journal, gold sinks, aging)"},
        {"1.0.0", "2026-10-10 — First finishable release: victory sequence, Hall of Records, New Game Plus, and the six orphaned systems wired in"},
        {"0.1.0", "2026-10-10 — Phase 0: security hardening and latent breakage fixes"},
        {"0.0", "2026-10-07 — Game systems built (8 phases)"},
        {"0.9.0", "2026-10-01 — Phase 7 complete"},
        {"0.8.0", "2026-09-28 — Phase 6 complete"},
        {"0.7.0", "2026-09-20 — Phase 5 complete"},
        {"0.6.0", "2026-09-15 — Phase 4 complete"},
        {"0.5.0", "2026-09-10 — Phase 3 complete"},
        {"0.4.0", "2026-09-05 — Phase 2 complete"},
        {"0.3.0", "2026-09-01 — Phase 1 complete"}
    };
}
