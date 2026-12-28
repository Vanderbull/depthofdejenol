#include "engine/content/ContentRegistry.h"
#include "engine/combat/CombatEngine.h"

#include "src/combat/EncounterBuilder.h"

#include <QDebug>
#include <QList>
#include <QString>

#include <algorithm>
#include <cstdint>

namespace
{

struct Case
{
    QString label;
    QList<CombatParticipant> monsters;
    std::uint32_t seed;
};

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

QList<CombatParticipant> spawnMonsters(const QList<QVariantMap>& bestiary,
                                      const char* name, int count)
{
    QList<CombatParticipant> monsters;
    for (int i = 0; i < count; ++i) {
        const QList<CombatParticipant> built =
            EncounterBuilder::buildEncounter(name, bestiary, 0, 1);
        if (built.isEmpty()) {
            qCritical().noquote() << "probe: empty encounter for" << name;
            return {};
        }

        CombatParticipant monster = built.first();
        monster.name = (i == 0) ? QString::fromUtf8(name)
                               : QStringLiteral("%1 %2").arg(name).arg(i + 1);
        monsters.append(monster);
    }
    return monsters;
}

QString stateKey(const CombatResult& result)
{
    QString key;
    for (const CombatParticipant& participant : result.party)
        key += QStringLiteral("%1|%2|%3|%4\n")
                   .arg(participant.name)
                   .arg(participant.hp)
                   .arg(participant.maxHp)
                   .arg(participant.isAlive ? 1 : 0);
    for (const CombatParticipant& participant : result.monsters)
        key += QStringLiteral("%1|%2|%3|%4\n")
                   .arg(participant.name)
                   .arg(participant.hp)
                   .arg(participant.maxHp)
                   .arg(participant.isAlive ? 1 : 0);
    return key;
}

bool runCase(const Case& testCase, const QList<CombatParticipant>& party)
{
    CombatEngine engine;

    const CombatResult first = engine.run(party, testCase.monsters, testCase.seed);
    const CombatResult second = engine.run(party, testCase.monsters, testCase.seed);

    const bool deterministic =
        first.log == second.log
        && first.victory == second.victory
        && first.defeat == second.defeat
        && first.draw == second.draw
        && first.rounds == second.rounds
        && stateKey(first) == stateKey(second);

    bool hpOk = true;
    auto checkHp = [&hpOk](const CombatParticipant& participant) {
        if (participant.hp < 0)
            hpOk = false;
    };
    for (const CombatParticipant& participant : first.party)
        checkHp(participant);
    for (const CombatParticipant& participant : first.monsters)
        checkHp(participant);

    const bool ended = first.victory || first.defeat;
    const bool ok = deterministic && ended && hpOk && !first.log.isEmpty();

    qInfo().noquote() << QStringLiteral("[%1] seed %2 -> %3 in %4 rounds, log %5 lines, deterministic %6, hp-ok %7")
        .arg(testCase.label)
        .arg(testCase.seed)
        .arg(first.victory ? QStringLiteral("victory")
             : first.defeat ? QStringLiteral("defeat")
             : QStringLiteral("draw"))
        .arg(first.rounds)
        .arg(first.log.size())
        .arg(deterministic ? QStringLiteral("yes") : QStringLiteral("NO"))
        .arg(hpOk ? QStringLiteral("yes") : QStringLiteral("NO"));

    if (!ok) {
        qCritical().noquote() << "  first log line:"
                             << (first.log.isEmpty() ? QStringLiteral("<empty>") : first.log.first());
        if (!deterministic) {
            qInfo().noquote() << "  first log:";
            for (const QString& line : first.log)
                qInfo().noquote() << "    " << line;
            qInfo().noquote() << "  second log:";
            for (const QString& line : second.log)
                qInfo().noquote() << "    " << line;
        }
    }

    return ok;
}

} // namespace

int main()
{
    QList<QVariantMap> bestiary;
    QString error;
    if (!ContentRegistry::loadBestiary(QStringLiteral("data/bestiary.json"),
                                      &bestiary, &error)) {
        qCritical().noquote() << "probe: cannot load bestiary:" << error;
        return 1;
    }

    if (!ContentRegistry::findMonster(bestiary, QStringLiteral("Goblin"))
        || !ContentRegistry::findMonster(bestiary, QStringLiteral("Orc"))) {
        qCritical().noquote() << "probe: bestiary is missing Goblin/Orc";
        return 1;
    }

    const QList<CombatParticipant> party = {
        makeMember("Aria", 32, 14, 9, 10, 12),
        makeMember("Boren", 24, 11, 6, 13, 16),
        makeMember("Cira", 26, 16, 5, 16, 18),
        makeMember("Dain", 28, 10, 8, 9, 10),
    };

    QList<CombatParticipant> mixed = spawnMonsters(bestiary, "Goblin", 2);
    mixed.append(spawnMonsters(bestiary, "Orc", 1));

    const QList<Case> cases = {
        {QStringLiteral("3x Goblin"), spawnMonsters(bestiary, "Goblin", 3), 0x1001u},
        {QStringLiteral("2x Orc"), spawnMonsters(bestiary, "Orc", 2), 0x2002u},
        {QStringLiteral("2x Goblin + 1x Orc"), mixed, 0x3003u},
    };

    qInfo().noquote() << "Engine probe - bestiary:" << bestiary.size() << "monsters";

    int failures = 0;
    for (const Case& testCase : cases) {
        if (!runCase(testCase, party))
            ++failures;
    }

    qInfo().noquote() << "RESULT:" << (failures == 0 ? QStringLiteral("PASS") : QStringLiteral("FAIL"));
    return failures == 0 ? 0 : 1;
}