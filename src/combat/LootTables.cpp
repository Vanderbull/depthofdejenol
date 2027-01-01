#include "LootTables.h"

#include <QtGlobal>

namespace {
int dropWeight(const QVariantMap& monster, int slot)
{
    if (slot <= 2) {
        const int box = monster.value(QStringLiteral("boxChance%1").arg(slot), 0).toInt();
        if (box > 0)
            return box;
    }
    return 100;
}

int monsterLevel(const QVariantMap& monster)
{
    const int levelFound = monster.value("levelFound").toInt();
    if (levelFound > 0)
        return levelFound;
    return qMax(1, monster.value("level").toInt());
}

LootTable buildTable(const QVariantMap& monster, int index)
{
    LootTable table;
    table.id = index + 1;
    table.gold_min = qMax(0, monster.value("goldFactor").toInt());
    table.gold_max = table.gold_min * 10;

    const int level = monsterLevel(monster);
    table.item_tier_min = qBound(0, (level - 1) / 4, 4);
    table.item_tier_max = qBound(table.item_tier_min, (level + 2) / 4, 4);

    // MDATA5 has no explicit lair flag or trap DC; these are the closest
    // existing columns. Lair bonus rolls default to zero.
    table.lair_bonus_rolls = 0;
    table.trap_chance_pct = qBound(0, monster.value("lockedChance").toInt(), 100);
    table.lock_dc = qMax(0, monster.value("trapFlags").toInt());

    for (int slot = 0; slot <= 9; ++slot) {
        int itemId = monster.value(QStringLiteral("Item%1").arg(slot), 0).toInt();
        if (itemId == 0)
            continue;
        if (itemId < 0 && itemId != -1)
            itemId = -1; // normalize legacy negative junk to a random-tier roll
        DropEntry entry;
        entry.item_id = itemId;
        entry.weight = qMax(1, dropWeight(monster, slot));
        entry.guaranteed_in_lair = false;
        table.entries.push_back(entry);
    }
    return table;
}
} // namespace

QList<LootTable> LootTables::build(const QList<QVariantMap>& monsterData)
{
    QList<LootTable> tables;
    tables.reserve(monsterData.size());
    for (int i = 0; i < monsterData.size(); ++i)
        tables.append(buildTable(monsterData.at(i), i));
    return tables;
}

LootTable LootTables::tableForMonster(const QString& monsterName,
                                     const QList<QVariantMap>& monsterData)
{
    for (int i = 0; i < monsterData.size(); ++i) {
        if (monsterData.at(i).value("name").toString() == monsterName)
            return buildTable(monsterData.at(i), i);
    }
    return LootTable{};
}

QList<int> LootTables::rollIndices(const LootTable& table, bool inLair,
                                 QRandomGenerator& rng)
{
    QList<int> indices;

    if (inLair) {
        for (int i = 0; i < table.entries.size(); ++i)
            if (table.entries.at(i).guaranteed_in_lair)
                indices.append(i);
    }

    const int rolls = 1 + (inLair ? table.lair_bonus_rolls : 0);
    for (int roll = 0; roll < rolls; ++roll) {
        int totalWeight = 0;
        for (const DropEntry& entry : table.entries) {
            if (entry.guaranteed_in_lair)
                continue; // guaranteed entries are not weighted normal rolls
            if (entry.weight > 0)
                totalWeight += entry.weight;
        }
        if (totalWeight <= 0)
            break;

        int pick = rng.bounded(totalWeight);
        int chosen = -1;
        for (int i = 0; i < table.entries.size(); ++i) {
            const DropEntry& entry = table.entries.at(i);
            if (entry.guaranteed_in_lair)
                continue;
            if (entry.weight <= 0)
                continue;
            if (pick < entry.weight) {
                chosen = i;
                break;
            }
            pick -= entry.weight;
        }
        if (chosen >= 0)
            indices.append(chosen);
    }
    return indices;
}
