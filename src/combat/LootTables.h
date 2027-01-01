#ifndef LOOT_TABLES_H
#define LOOT_TABLES_H

#include <QList>
#include <QString>
#include <QVariantMap>
#include <QRandomGenerator>

#include <vector>

struct DropEntry {
    int item_id = 0;           // Specific ItemId (or -1 for random item of tier)
    int weight = 100;          // Relative drop chance / probability weight
    bool guaranteed_in_lair = false; // True for fixed lair treasures
};

struct LootTable {
    int id = 0;
    int gold_min = 0;
    int gold_max = 0;
    int item_tier_min = 0;     // Scales item quality by dungeon depth
    int item_tier_max = 0;
    int lair_bonus_rolls = 0;  // Extra rolls when spawned in a lair
    int trap_chance_pct = 0;   // Chance the resulting chest/drop is trapped
    int lock_dc = 0;           // Difficulty for Thieving / Open spells
    std::vector<DropEntry> entries;
};

// Builds one loot table per MDATA5 monster row and resolves rolls against the
// same 12-slot data the combat code uses. Item IDs come from Item0-Item9; -1
// means "random item in the table's tier range"; 0/negative other than -1 is
// not a drop. IDs are table indices (1-based) and are unique per row.
class LootTables {
public:
    static QList<LootTable> build(const QList<QVariantMap>& monsterData);

    // Returns an empty table when the monster has no row. The value is copied
    // so callers can hold it without owning monsterData.
    static LootTable tableForMonster(const QString& monsterName,
                                    const QList<QVariantMap>& monsterData);

    // Returns entry indices. A normal fight rolls one weighted entry; a lair
    // roll includes every guaranteed_lair entry once plus
    // 1 + lair_bonus_rolls weighted entries.
    static QList<int> rollIndices(const LootTable& table, bool inLair,
                                 QRandomGenerator& rng);
};

#endif // LOOT_TABLES_H
