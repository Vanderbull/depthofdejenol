#ifndef ENCOUNTERBUILDER_H
#define ENCOUNTERBUILDER_H

#include "src/combat/CombatState.h"
#include "src/core/DungeonThemes.h"
#include <QString>
#include <QList>
#include <QVariantMap>
#include <QRandomGenerator>

// Builds a group of monsters from MDATA5 data.
// Uses numGroups (number of groups) and hits (monsters per group) to determine
// how many monsters spawn and their stats.
class EncounterBuilder {
public:
    // Build a list of CombatParticipants for a monster encounter.
    // monsterName: the monster type (e.g. "Orc", "Rattlesnake")
    // monsterData: the full monster data list from gameStateManager
    // ngPlusLevel: 0 = base game, 1 = NG+1 (monsters 50% stronger), etc.
    // floorLevel: the dungeon floor the encounter happens on. MonsterBalance
    //            scales monster stats by this floor (1.0 at floor 1).
    // Returns a list of CombatParticipant objects ready for combat.
    static QList<CombatParticipant> buildEncounter(
        const QString& monsterName,
        const QList<QVariantMap>& monsterData,
        int ngPlusLevel = 0,
        int floorLevel = 1);

    // Get the number of monsters that would spawn for this type.
    static int getGroupSize(const QString& monsterName,
                            const QList<QVariantMap>& monsterData);

    // Get a display name for a specific monster in a group (e.g. "Orc 1", "Orc 2").
    static QString getMonsterName(const QString& baseName, int index);

    // Pure: the in-band thematic monster pool for a floor. Candidates are the
    // monsters whose home level (levelFound) falls in [floorLevel-3, floorLevel+3]
    // clamped to 1..DungeonThemes::MAX_DEPTH, de-duplicated, first-appearance
    // order. Never empty (the band includes floorLevel, which has monsters) and
    // there is NO whole-table fallback. Monsters outside the band are out-of-band
    // (see monstersOutsideBand) and are not spawned here.
    static QStringList thematicMonstersForFloor(const QList<QVariantMap>& monsterData,
                                               int floorLevel);

    // Weighted pick over the pool by the doc's depth-offset BAND weights
    // (per-band, not per-monster): offset<=-2 (D-3/D-2) 20%, -1 25%, 0 (D) 35%,
    // +1 15%, >=+2 (D+2/D+3 out-of-depth) 5%. Within a band, monsters are
    // equally likely. Returns the chosen name, or empty if the pool is empty.
    static QString pickWeightedMonster(const QStringList& pool,
                                       const QList<QVariantMap>& monsterData,
                                       int floorLevel, QRandomGenerator& rng);

    // Weighted bag expansion: repeats each pool monster so a uniform pick over
    // the result matches pickWeightedMonster. Feeds DungeonLevelRegistry::
    // respawnMonsters (which uniform-picks from its pool).
    static QList<QString> weightedExpansion(const QStringList& pool,
                                           const QList<QVariantMap>& monsterData,
                                           int floorLevel, int scale = 1000);

    // Monsters whose home level is outside [floorLevel-3, floorLevel+3] clamped
    // to 1..MAX_DEPTH — i.e. "doesn't fit this floor". Callers log/note these.
    static QStringList monstersOutsideBand(const QList<QVariantMap>& monsterData,
                                          int floorLevel);

    // Give a monster a combat skill ("Swordsmanship") calibrated so its skill
    // mod equals the existing to-hit stat (CombatActions::attackerSkill),
    // preserving the current hit rate while routing enemy attacks through the
    // 6.1b skill-check path (the mod scales with the monster's level = depth).
    static void applyMonsterSkill(CombatParticipant& p);
};

#endif // ENCOUNTERBUILDER_H
