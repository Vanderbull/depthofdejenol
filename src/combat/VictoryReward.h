#ifndef VICTORYREWARD_H
#define VICTORYREWARD_H

#include <QString>
#include <QStringList>
#include <QList>
#include <QVariantMap>

// Victory rewards: XP, gold, and loot from a defeated monster.
// Uses MDATA5 data for goldFactor, Item0-Item9 drop slots, and levelFound for XP.
class VictoryReward {
public:
    // Calculate XP reward for a defeated monster.
    // XP follows the LevelTable curve (round(30 * level^1.2)) from the monster's
    // base level, floored by the dungeon depth it was killed on so a deep-floor
    // kill is never worth less than a floor-matched monster. dungeonLevel is the
    // dungeon floor of the kill (0 = ignore depth, preserving old behaviour).
    // ngPlusLevel applies the +25%/cycle NG+ reward multiplier (0 = first run).
    static int calculateXp(const QString& monsterName,
                           const QList<QVariantMap>& monsterData,
                           int dungeonLevel = 0,
                           int ngPlusLevel = 0);

    // Calculate gold reward for a defeated monster.
    // gold = goldFactor * random(1, 10) * difficulty multiplier (floor depth + NG+)
    static int calculateGold(const QString& monsterName,
                             const QList<QVariantMap>& monsterData,
                             int dungeonLevel = 0,
                             int ngPlusLevel = 0);

    // Calculate loot drops for a defeated monster using the per-monster
    // LootTable (Item0-Item9, -1 random tier, weights). -1 is resolved to a
    // random item in the table tier band; floor/tier and drop chance filters
    // still apply. inLair adds guaranteed_lair entries and lair bonus rolls.
    // Returns a list of item names.
    static QStringList calculateLoot(const QString& monsterName,
                                     const QList<QVariantMap>& monsterData,
                                     int currentDungeonDepth,
                                     int ngPlusLevel = 0,
                                     bool inLair = false);

    // 6.4d: explicit encounter-difficulty multiplier = NG+ reward multiplier
    // scaled by floor depth (grows +5%/floor beyond the first). Applied to gold
    // and to loot drop chance (raising effective loot tier/rarity with depth).
    static double difficultyMultiplier(int dungeonLevel, int ngPlusLevel);

    // Get the monster's level for XP calculation.
    static int getMonsterLevel(const QString& monsterName,
                               const QList<QVariantMap>& monsterData);

    // Get the monster's gold factor.
    static int getGoldFactor(const QString& monsterName,
                             const QList<QVariantMap>& monsterData);

    // Get the monster's drop table (Item0-Item9 as item IDs).
    static QList<int> getDropTable(const QString& monsterName,
                                   const QList<QVariantMap>& monsterData);
};

#endif // VICTORYREWARD_H
