#include "VictoryReward.h"
#include "LootTables.h"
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

int tierIndexOfItem(const QString& itemName)
{
    const QList<ItemProgression::Tier> tiers = ItemProgression::allTiers();
    for (int i = 0; i < tiers.size(); ++i)
        if (itemName.startsWith(ItemProgression::tierName(tiers.at(i)), Qt::CaseInsensitive))
            return i;
    return -1; // unprefixed item has no tier
}

int randomItemIdForTier(const LootTable& table, int currentDungeonDepth,
                       QRandomGenerator& rng)
{
    const int minTier = qBound(0, table.item_tier_min, 4);
    const int maxTier = qBound(minTier, table.item_tier_max, 4);
    QList<int> candidates;
    for (const ItemDef& item : ItemDatabase::instance().all()) {
        if (item.floor > currentDungeonDepth)
            continue;
        const int tier = tierIndexOfItem(item.name);
        if (tier >= minTier && tier <= maxTier)
            candidates.append(item.id);
    }
    if (candidates.isEmpty())
        return -1;
    return candidates.at(rng.bounded(candidates.size()));
}

const ItemDef* resolveLootEntry(int itemId, const LootTable& table,
                               int currentDungeonDepth, QRandomGenerator& rng)
{
    if (itemId == -1)
        itemId = randomItemIdForTier(table, currentDungeonDepth, rng);
    if (itemId <= 0)
        return nullptr;

    const ItemDef* item = ItemDatabase::instance().byId(itemId);
    if (!item)
        return nullptr;
    if (item->floor > currentDungeonDepth)
        return nullptr;

    // Tier-gated items must be available at this depth. Unprefixed items are
    // legacy items and only need the depth filter above; do not reject them.
    for (ItemProgression::Tier t : ItemProgression::allTiers()) {
        if (item->name.startsWith(ItemProgression::tierName(t), Qt::CaseInsensitive)) {
            if (!ItemProgression::isAvailable(t, currentDungeonDepth))
                return nullptr;
            break;
        }
    }
    return item;
}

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
    const LootTable table = LootTables::tableForMonster(monsterName, monsterData);
    if (!table.entries.empty()) {
        if (table.gold_max > table.gold_min)
            return qRound(QRandomGenerator::global()->bounded(table.gold_min, table.gold_max + 1)
                          * difficultyMultiplier(dungeonLevel, ngPlusLevel));
        if (table.gold_min > 0)
            return qRound(table.gold_min * difficultyMultiplier(dungeonLevel, ngPlusLevel));
        return 0;
    }

    int goldFactor = getGoldFactor(monsterName, monsterData);
    if (goldFactor <= 0) return 0;
    return qRound(goldFactor * (1 + QRandomGenerator::global()->bounded(10))
                  * difficultyMultiplier(dungeonLevel, ngPlusLevel));
}

QStringList VictoryReward::calculateLoot(const QString& monsterName,
                                         const QList<QVariantMap>& monsterData,
                                         int currentDungeonDepth,
                                         int ngPlusLevel,
                                         bool inLair)
{
    QStringList loot;
    const LootTable table = LootTables::tableForMonster(monsterName, monsterData);
    if (!table.entries.empty()) {
        const QList<int> indices = LootTables::rollIndices(
            table, inLair, *QRandomGenerator::global());
        for (int index : indices) {
            if (const ItemDef* item = resolveLootEntry(
                    table.entries.at(index).item_id, table, currentDungeonDepth,
                    *QRandomGenerator::global()))
                loot.append(item->name);
        }

        // The table weight is the drop probability: a rolled entry is awarded
        // (subject to floor/tier validity), not rolled a second time. If every
        // rolled entry was invalid for this depth, fall back to the first valid
        // table entry so a monster still drops something.
        if (loot.isEmpty()) {
            for (const DropEntry& entry : table.entries) {
                if (const ItemDef* item = resolveLootEntry(
                        entry.item_id, table, currentDungeonDepth,
                        *QRandomGenerator::global())) {
                    loot.append(item->name);
                    break;
                }
            }
        }
        if (loot.isEmpty()) {
            // Safety net for table rows whose fixed IDs are out of scope for
            // this depth: still award a valid, depth-available item rather than
            // silently giving nothing.
            for (const ItemDef& item : ItemDatabase::instance().all()) {
                if (resolveLootEntry(item.id, table, currentDungeonDepth,
                                     *QRandomGenerator::global())) {
                    loot.append(item.name);
                    break;
                }
            }
        }
        return loot;
    }

    // Legacy fallback for data without a MDATA5 row.
    const double diff = difficultyMultiplier(currentDungeonDepth, ngPlusLevel);
    QList<int> dropTable = getDropTable(monsterName, monsterData);

    for (int itemId : dropTable) {
        if (itemId <= 0)
            continue;

        const ItemDef* item = ItemDatabase::instance().byId(itemId);
        if (!item)
            continue;

        if (item->floor > currentDungeonDepth)
            continue;

        bool hasTierPrefix = false;
        for (ItemProgression::Tier t : ItemProgression::allTiers()) {
            if (item->name.startsWith(ItemProgression::tierName(t), Qt::CaseInsensitive)) {
                hasTierPrefix = true;
                if (!ItemProgression::isAvailable(t, currentDungeonDepth))
                    hasTierPrefix = false;
                break;
            }
        }
        if (!hasTierPrefix && item->name.startsWith("Bronze", Qt::CaseInsensitive))
            hasTierPrefix = true;
        if (!hasTierPrefix)
            continue;

        int dropChance = qMin(100, static_cast<int>((10 + (5 - qMin(item->rarity, 5)) * 2) * diff));
        if (QRandomGenerator::global()->bounded(100) < dropChance)
            loot.append(item->name);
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
