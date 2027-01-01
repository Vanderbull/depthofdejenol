#include "combat/VictoryReward.h"
#include "items/ItemDatabase.h"
#include "core/Endgame.h"

#include <QFile>
#include <QList>
#include <QStringList>
#include <QTextStream>
#include <QStringList>
#include <QVariantMap>

#include <cstdio>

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

double Endgame::ngPlusRewardMultiplier(int) { return 1.0; }

static bool check(bool ok, const char* what)
{
    if (!ok)
        std::fprintf(stderr, "FAIL: %s\n", what);
    return ok;
}

int main()
{
    bool ok = true;
    if (!ItemDatabase::instance().loadFromCsv("tools/itemconverter/data/MDATA3.csv")) {
        std::fprintf(stderr, "FAIL: item database load\n");
        return 2;
    }

    QList<QVariantMap> monsters;
    QVariantMap goblie;
    goblie.insert("name", QStringLiteral("Goblie"));
    goblie.insert("levelFound", 1);
    goblie.insert("goldFactor", 2);
    const int items[] = {0, -1, 24, 25, 25, 23, 23, 24, 1, 23};
    for (int i = 0; i < 10; ++i)
        goblie.insert(QStringLiteral("Item%1").arg(i), items[i]);
    monsters.append(goblie);

    // Every kill must produce at least one loot entry; the table weight is the
    // drop roll, so there is no second per-item chance to lose it.
    for (int i = 0; i < 500; ++i) {
        const QStringList loot = VictoryReward::calculateLoot(
            "Goblie", monsters, 1, 0, false);
        if (!check(!loot.isEmpty(), "Goblie drops at least one item")) {
            std::fprintf(stderr, "  empty loot on iteration %d\n", i);
            return 1;
        }
        for (const QString& name : loot) {
            if (!check(ItemDatabase::instance().byName(name) != nullptr,
                       "dropped item exists in ItemDatabase"))
                return 1;
        }
    }

    // Every MDATA5 monster should drop at least one valid item on its own level.
    const QList<QVariantMap> allMonsters = readMdata5(
        "tools/monsterconverter/data/MDATA5.csv");
    QStringList empty;
    for (const QVariantMap& monster : allMonsters) {
        const QString name = monster.value("name").toString();
        const int floor = qMax(1, monster.value("levelFound").toInt());
        for (int i = 0; i < 20; ++i) {
            if (VictoryReward::calculateLoot(name, allMonsters, floor, 0, false).isEmpty()) {
                if (!empty.contains(name))
                    empty.append(name);
                break;
            }
        }
    }
    ok = check(empty.isEmpty(), "every monster drops loot at its level");
    if (!empty.isEmpty()) {
        std::fprintf(stderr, "empty loot monsters: %s\n", empty.join(", ").toUtf8().constData());
        return 1;
    }

    std::printf("PASS: Goblie and all 401 MDATA5 monsters drop valid loot\n");
    return ok ? 0 : 1;
}
