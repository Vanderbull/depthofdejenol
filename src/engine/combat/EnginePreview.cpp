#include "engine/combat/EnginePreview.h"

#include "engine/content/ContentRegistry.h"
#include "src/combat/EncounterBuilder.h"

#include <QCoreApplication>
#include <QFile>
#include <QStringList>

namespace {

CombatParticipant makeMember(const char* name, int hp, int att, int def,
                            int speed, int dex)
{
    CombatParticipant participant;
    participant.name = name;
    participant.hp = hp;
    participant.maxHp = hp;
    participant.att = att;
    participant.def = def;
    participant.speed = speed;
    participant.dex = dex;
    participant.isPlayer = true;
    participant.row = CombatRow::Front;
    participant.skillLevels.insert(QStringLiteral("Swordsmanship"), 5);
    return participant;
}

QList<CombatParticipant> spawn(const QList<QVariantMap>& bestiary,
                              const char* name, int count)
{
    QList<CombatParticipant> monsters;
    for (int i = 0; i < count; ++i) {
        const QList<CombatParticipant> built =
            EncounterBuilder::buildEncounter(name, bestiary, 0, 1);
        if (built.isEmpty())
            return {};

        CombatParticipant monster = built.first();
        monster.name = (i == 0) ? QString::fromUtf8(name)
                               : QStringLiteral("%1 %2").arg(name).arg(i + 1);
        monsters.append(monster);
    }
    return monsters;
}

} // namespace

namespace enginepreview {

bool loadBestiary(QList<QVariantMap>* bestiary, QString* error)
{
    if (!bestiary) {
        if (error) *error = QStringLiteral("bestiary output is null");
        return false;
    }

    const QStringList candidates = {
        QStringLiteral("data/bestiary.json"),
        QStringLiteral("../data/bestiary.json"),
        QCoreApplication::applicationDirPath() + QStringLiteral("/data/bestiary.json"),
        QCoreApplication::applicationDirPath() + QStringLiteral("/../data/bestiary.json"),
    };

    QString lastError;
    for (const QString& path : candidates) {
        if (!QFile::exists(path))
            continue;
        if (ContentRegistry::loadBestiary(path, bestiary, &lastError)) {
            if (!ContentRegistry::findMonster(*bestiary, QStringLiteral("Goblin"))
                || !ContentRegistry::findMonster(*bestiary, QStringLiteral("Orc"))) {
                if (error)
                    *error = QStringLiteral("bestiary is missing Goblin/Orc");
                bestiary->clear();
                return false;
            }
            return true;
        }
    }

    if (error) {
        *error = lastError.isEmpty()
            ? QStringLiteral("bestiary.json not found (tried data/bestiary.json, "
                             "../data/bestiary.json, application-dir/data/bestiary.json, "
                             "application-dir/../data/bestiary.json)")
            : lastError;
    }
    return false;
}

Encounter buildEncounter(const QList<QVariantMap>& bestiary)
{
    Encounter encounter;
    encounter.party = {
        makeMember("Aria", 32, 14, 9, 10, 12),
        makeMember("Boren", 24, 11, 6, 13, 16),
        makeMember("Cira", 26, 16, 5, 16, 18),
        makeMember("Dain", 28, 10, 8, 9, 10),
    };

    encounter.monsters = spawn(bestiary, "Goblin", 2);
    encounter.monsters.append(spawn(bestiary, "Orc", 1));
    return encounter;
}

CombatResult runEncounter(const Encounter& encounter, std::uint32_t seed)
{
    CombatEngine engine;
    return engine.run(encounter.party, encounter.monsters, seed);
}

} // namespace enginepreview