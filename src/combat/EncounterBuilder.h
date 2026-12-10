#ifndef ENCOUNTERBUILDER_H
#define ENCOUNTERBUILDER_H

#include "src/combat/CombatState.h"
#include <QString>
#include <QList>
#include <QVariantMap>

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

    // Pure: the thematic monster pool for a floor. Matches levelFound ==
    // floorLevel, widening ±3 while fewer than 4 distinct monsters, and falls
    // back to the whole table so a floor is never empty. Extracted from
    // DungeonDialog::getThematicMonsters so composition is testable without
    // game state and keyed by floor depth (that depth's encounter table).
    static QStringList thematicMonstersForFloor(const QList<QVariantMap>& monsterData,
                                               int floorLevel);

    // Give a monster a combat skill ("Swordsmanship") calibrated so its skill
    // mod equals the existing to-hit stat (CombatActions::attackerSkill),
    // preserving the current hit rate while routing enemy attacks through the
    // 6.1b skill-check path (the mod scales with the monster's level = depth).
    static void applyMonsterSkill(CombatParticipant& p);
};

#endif // ENCOUNTERBUILDER_H
