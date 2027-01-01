#include "combat/LootTables.h"

#include <QFile>

#include <algorithm>
#include <QString>
#include <QStringList>
#include <QTextStream>
#include <QVariantMap>
#include <QRandomGenerator>

#include <cstdio>

static bool check(bool ok, const char* what)
{
    if (!ok)
        std::fprintf(stderr, "FAIL: %s\n", what);
    return ok;
}

static QList<QString> splitCsvLine(const QString& line)
{
    QList<QString> fields;
    QString current;
    bool quoted = false;
    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (quoted) {
            if (c == '"') {
                if (i + 1 < line.size() && line.at(i + 1) == '"') {
                    current += '"';
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                current += c;
            }
        } else if (c == '"') {
            quoted = true;
        } else if (c == ',') {
            fields.append(current);
            current.clear();
        } else {
            current += c;
        }
    }
    fields.append(current);
    return fields;
}

static QList<QVariantMap> readMdata5(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};

    QTextStream in(&file);
    QList<QVariantMap> rows;
    const QStringList header = splitCsvLine(in.readLine());
    while (!in.atEnd()) {
        const QString line = in.readLine();
        if (line.trimmed().isEmpty())
            continue;
        const QStringList fields = splitCsvLine(line);
        if (fields.size() != header.size())
            continue;
        QVariantMap row;
        for (int i = 0; i < header.size(); ++i)
            row.insert(header.at(i), fields.at(i));
        rows.append(row);
    }
    return rows;
}

int main()
{
    bool ok = true;
    const QList<QVariantMap> data = readMdata5("tools/monsterconverter/data/MDATA5.csv");
    ok = check(!data.isEmpty(), "MDATA5 rows loaded") && ok;
    ok = check(data.size() == 401, "MDATA5 has 401 rows") && ok;

    const QList<LootTable> tables = LootTables::build(data);
    ok = check(tables.size() == 401, "one table per monster row") && ok;

    QSet<int> ids;
    for (const LootTable& table : tables) {
        if (ids.contains(table.id))
            ok = check(false, "table id is unique") && ok;
        else
            ids.insert(table.id);
        ok = check(table.gold_min >= 0 && table.gold_max >= table.gold_min,
                   "gold range is valid") && ok;
        ok = check(table.item_tier_min >= 0 && table.item_tier_max >= table.item_tier_min &&
                   table.item_tier_min <= 4 && table.item_tier_max <= 4,
                   "tier range is valid") && ok;
        ok = check(table.trap_chance_pct >= 0 && table.trap_chance_pct <= 100,
                   "trap chance is 0..100") && ok;
        ok = check(table.lock_dc >= 0, "lock DC is non-negative") && ok;
        // A row with only legacy negative IDs (Pariah) legitimately has no drops.
        for (const DropEntry& entry : table.entries) {
            ok = check(entry.item_id == -1 || entry.item_id > 0,
                       "entry item id is valid") && ok;
            ok = check(entry.weight > 0, "entry weight is positive") && ok;
        }
    }

    const LootTable* goblie = nullptr;
    for (const LootTable& table : tables)
        if (table.id == 1) { goblie = &table; break; }
    ok = check(goblie != nullptr, "Goblie table exists") && ok;
    if (goblie) {
        ok = check(goblie->entries.size() == 9, "Goblie has 9 entries") && ok;
        ok = check(goblie->entries.at(0).item_id == -1, "Goblie first entry is random tier") && ok;
        ok = check(goblie->entries.at(0).weight == 60, "Goblie random weight is boxChance1") && ok;
        ok = check(goblie->entries.at(1).item_id == 24, "Goblie slot 2 item") && ok;
        ok = check(goblie->entries.at(1).weight == 40, "Goblie slot 2 weight is boxChance2") && ok;
        ok = check(goblie->gold_min == 2 && goblie->gold_max == 20,
                   "Goblie gold range") && ok;
        ok = check(goblie->item_tier_min == 0 && goblie->item_tier_max == 0,
                   "Goblie tier range") && ok;
        ok = check(goblie->trap_chance_pct == 20 && goblie->lock_dc == 4,
                   "Goblie trap/lock mapping") && ok;
        ok = check(goblie->lair_bonus_rolls == 0, "Goblie no lair bonus") && ok;
        ok = check(std::all_of(goblie->entries.begin(), goblie->entries.end(),
                               [](const DropEntry& e) { return !e.guaranteed_in_lair; }),
                   "Goblie no guaranteed lair entries") && ok;
    }

    const LootTable lookup = LootTables::tableForMonster("Goblie", data);
    ok = check(lookup.id == 1 && lookup.entries.size() == 9,
               "table lookup by monster name") && ok;
    ok = check(LootTables::tableForMonster("NotAMonster", data).entries.empty(),
               "unknown monster returns empty table") && ok;

    // Lair rolls include guaranteed entries once plus weighted normal rolls.
    LootTable custom;
    custom.id = 99;
    custom.gold_min = 1;
    custom.gold_max = 10;
    custom.item_tier_min = 0;
    custom.item_tier_max = 0;
    custom.lair_bonus_rolls = 2;
    custom.entries = {{10, 50, false}, {20, 50, false}, {30, 100, true}};

    QRandomGenerator rng(1234);
    const QList<int> normal = LootTables::rollIndices(custom, false, rng);
    ok = check(normal.size() == 1, "normal roll has one entry") && ok;
    ok = check(normal.first() != 2, "normal roll excludes guaranteed lair entry") && ok;

    QSet<int> normalSeen;
    for (int i = 0; i < 1000; ++i) {
        const QList<int> roll = LootTables::rollIndices(custom, false, rng);
        ok = check(roll.size() == 1 && roll.first() != 2,
                   "normal rolls always select a normal entry") && ok;
        normalSeen.insert(roll.first());
    }
    ok = check(normalSeen.size() == 2, "weighted normal entries both reachable") && ok;

    const QList<int> lair = LootTables::rollIndices(custom, true, rng);
    ok = check(lair.size() == 4, "lair roll has guaranteed + 3 weighted entries") && ok;
    ok = check(lair.contains(2), "lair roll includes guaranteed entry") && ok;
    for (int index : lair)
        ok = check(index == 0 || index == 1 || index == 2,
                   "lair roll indices are valid") && ok;

    if (!ok)
        return 1;
    std::printf("PASS: 401 per-monster loot tables, roll weights, lair guaranteed/bonus\n");
    return 0;
}
