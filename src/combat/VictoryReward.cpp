#include "VictoryReward.h"
#include "src/items/ItemDatabase.h"
#include "src/items/ItemProgression.h"
#include "src/core/SoundEffects.h"
#include "src/core/Endgame.h"
#include <QRandomGenerator>
#include <cmath>

namespace {

// Monster rows exist in two shapes in this repo: the older MDATA5-style rows
// used by the self-tests ("levelFound") and the curated data/bestiary.json
// rows ("level"). Read whichever is present.
int monsterLevel(const QVariantMap& m)
{
    if (m.contains("levelFound")) return m.value("levelFound").toInt();
    return m.value("level", 1).toInt();
}

const QVariantMap* findMonster(const QString& monsterName,
                               const QList<QVariantMap>& monsterData)
{
    for (const QVariantMap& m : monsterData) {
        if (m["name"].toString() == monsterName) return &m;
    }
    return nullptr;
}

} // namespace

int VictoryReward::calculateXp(const QString& monsterName,
                               const QList<QVariantMap>& monsterData,
                               int dungeonLevel,
                               int ngPlusLevel)
{
    int level = getMonsterLevel(monsterName, monsterData);
    if (dungeonLevel > level) level = dungeonLevel;
    // Use the same XP curve as LevelTable: round(30 * level^1.2)
    // This keeps monster XP proportional to the level curve. Flooring the
    // effective level at the dungeon depth means reward grows with how deep
    // the party pushes: a monster killed on floor 10 is worth at least the
    // XP of a level-10 monster, so deeper floors stay worth the risk.
    int base = qRound(30.0 * std::pow(level, 1.2));
    // 7.0b: apply the NG+ reward multiplier (+25%/cycle) to XP, matching gold.
    return qRound(base * Endgame::ngPlusRewardMultiplier(ngPlusLevel));
}

// 6.4d: explicit encounter-difficulty multiplier = NG+ reward multiplier
// scaled by floor depth (+5%/floor beyond the first). Applied to gold and to
// loot drop chance (raising effective loot tier/rarity on deeper floors).
double VictoryReward::difficultyMultiplier(int dungeonLevel, int ngPlusLevel)
{
    const double ngMult = Endgame::ngPlusRewardMultiplier(ngPlusLevel);
    const double depthMult = 1.0 + qMax(0, dungeonLevel - 1) * 0.05;
    return ngMult * depthMult;
}

int VictoryReward::calculateGold(const QString& monsterName,
                                 const QList<QVariantMap>& monsterData,
                                 int dungeonLevel,
                                 int ngPlusLevel)
{
    int goldFactor = getGoldFactor(monsterName, monsterData);
    if (goldFactor <= 0) return 0;
    return qRound(goldFactor * (1 + QRandomGenerator::global()->bounded(10))
                  * difficultyMultiplier(dungeonLevel, ngPlusLevel));
}

QStringList VictoryReward::calculateLoot(const QString& monsterName,
                                         const QList<QVariantMap>& monsterData,
                                         int currentDungeonDepth,
                                         int ngPlusLevel)
{
    QStringList loot;
    QList<int> dropTable = getDropTable(monsterName, monsterData);
    const double diff = difficultyMultiplier(currentDungeonDepth, ngPlusLevel);

    for (int itemId : dropTable) {
        if (itemId <= 0) continue;

        // Look up item in item data
        const ItemDef* item = ItemDatabase::instance().byId(itemId);
        if (!item) continue;

        // Filter by dungeon depth
        if (item->floor > currentDungeonDepth) continue;

        // Filter by ItemProgression tier: items from a tier that has not
        // unlocked yet (e.g. Mithril on floor 1) do not drop.
        // Only apply tier-gating when the item name actually carries a tier
        // prefix; unprefixed items keep the depth filter above.
        bool hasTierPrefix = false;
        for (ItemProgression::Tier t : ItemProgression::allTiers()) {
            if (item->name.startsWith(ItemProgression::tierName(t), Qt::CaseInsensitive)) {
                hasTierPrefix = true;
                if (!ItemProgression::isAvailable(t, currentDungeonDepth)) hasTierPrefix = false;
                break;
            }
        }
        if (!hasTierPrefix && item->name.startsWith("Bronze", Qt::CaseInsensitive)) {
            // Bronze items are always available from floor 1.
            hasTierPrefix = true;
        }
        if (!hasTierPrefix) continue;

        // Roll for drop chance: base 10% + rarity bonus, scaled by the explicit
        // difficulty multiplier (6.4d) — deeper/harder floors drop loot more,
        // raising the effective loot tier/rarity on higher floors.
        int dropChance = qMin(100, static_cast<int>((10 + (5 - qMin(item->rarity, 5)) * 2) * diff));
        if (QRandomGenerator::global()->bounded(100) < dropChance) {
            loot.append(item->name);
        }
    }

    return loot;
}

int VictoryReward::getMonsterLevel(const QString& monsterName,
                                   const QList<QVariantMap>& monsterData)
{
    if (const QVariantMap* m = findMonster(monsterName, monsterData)) {
        return monsterLevel(*m);
    }
    return 1;
}

int VictoryReward::getGoldFactor(const QString& monsterName,
                                 const QList<QVariantMap>& monsterData)
{
    if (const QVariantMap* m = findMonster(monsterName, monsterData)) {
        return m->value("goldFactor").toInt();
    }
    return 0;
}

QList<int> VictoryReward::getDropTable(const QString& monsterName,
                                       const QList<QVariantMap>& monsterData)
{
    QList<int> dropTable;
    if (const QVariantMap* m = findMonster(monsterName, monsterData)) {
        // Item0 through Item9
        for (int i = 0; i <= 9; ++i) {
            QString key = QString("Item%1").arg(i);
            int itemId = m->value(key).toInt();
            if (itemId > 0) {
                dropTable.append(itemId);
            }
        }
    }
    return dropTable;
}
