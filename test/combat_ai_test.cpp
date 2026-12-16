// Runtime proof for the "No actor / No caster" battle bug.
// The monster AI must act using its EXPLICIT index, not the turn engine's
// (unadvanced) currentParticipantIndex(), which is -1 when the tick engine
// hasn't advanced. Verifies the explicit-actor/caster overloads.
#include <QCoreApplication>
#include <QDebug>
#include <QString>
#include <QList>
#include "src/combat/CombatState.h"
#include "src/combat/TurnEngine.h"
#include "src/combat/CombatActions.h"
#include "src/combat/MonsterAI.h"
#include "src/spell_casting/SpellBook.h"

static int g_fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { qDebug() << "FAIL:" << msg; ++g_fail; } else qDebug() << "PASS:" << msg; } while (0)

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    // Load the spell database so the caster-aware cast can be exercised.
    SpellBook::instance().load(QStringLiteral("data/spells.json"));
    CombatState state;
    TurnEngine engine;
    engine.setCombatState(&state);
    CombatActions actions(&state, &engine);
    MonsterAI ai(&state, &engine, &actions);

    CombatParticipant hero;
    hero.name = "Hero";
    hero.isPlayer = true;
    hero.charIdx = 0;
    hero.hp = hero.maxHp = 200;
    hero.att = 15; hero.def = 10; hero.speed = 10; hero.dex = 10;
    state.addParticipant(hero);

    CombatParticipant goblin;
    goblin.name = "Goblin";
    goblin.isPlayer = false;
    goblin.hp = goblin.maxHp = 80;
    goblin.att = 12; goblin.def = 8; goblin.speed = 10; goblin.dex = 10;
    goblin.level = 2;
    goblin.mana = 500; goblin.maxMana = 500;
    goblin.skillLevels.insert(QStringLiteral("Swordsmanship"), 8);
    state.addParticipant(goblin);

    state.addGroup(QStringLiteral("Goblin"), QList<int>{1}, Attitude::Hostile, 0);

    // 1. Primary tick path: takeTurnFor with the EXPLICIT monster index.
    QString r1 = ai.takeTurnFor(1);
    qDebug() << "takeTurnFor(1) ->" << r1;
    CHECK(!r1.contains(QStringLiteral("No actor")), "takeTurnFor: no 'No actor'");
    CHECK(!r1.contains(QStringLiteral("No caster")), "takeTurnFor: no 'No caster'");
    CHECK(!r1.contains(QStringLiteral("No monster")), "takeTurnFor: no 'No monster'");
    CHECK(!r1.contains(QStringLiteral("Invalid target")), "takeTurnFor: no 'Invalid target'");
    CHECK(!r1.isEmpty(), "takeTurnFor: produced an action");
    CHECK(r1.contains(QStringLiteral("Goblin")), "takeTurnFor: attributed to Goblin");

    // 2. Actor-aware skill check directly (the line-128 fix).
    QString r2;
    auto res2 = actions.skillCheck(QStringLiteral("Swordsmanship"), 1, 0, 12, r2);
    qDebug() << "actor-aware skillCheck ->" << r2;
    CHECK(!r2.contains(QStringLiteral("No actor")), "skillCheck(actor): no 'No actor'");
    CHECK(r2.contains(QStringLiteral("Goblin")), "skillCheck(actor): attributed to Goblin");
    CHECK(res2 != CombatActions::SkillCheckResult::Failure || r2.contains("Goblin"),
          "skillCheck(actor): valid result (not a bare failure)");

    // 3. Caster-aware spell cast directly (the line-217/325 fix).
    QString r3;
    int dmg = actions.castSpellBySchool(1, 0, QStringLiteral("Fireball"), r3);
    qDebug() << "caster-aware castSpellBySchool ->" << r3 << "dmg:" << dmg;
    CHECK(!r3.contains(QStringLiteral("No caster")), "castSpellBySchool(caster): no 'No caster'");
    CHECK(dmg > 0 || r3.contains(QStringLiteral("Goblin")), "castSpellBySchool(caster): cast by Goblin");

    // 4. Legacy current-participant overload with a FORCED current (the player
    //    spell-button path) still works and does NOT depend on the engine index.
    state.setForcedCurrent(0);
    QString r4;
    auto res4 = actions.skillCheck(QStringLiteral("Swordsmanship"), 0, 12, r4);
    qDebug() << "forced-current legacy skillCheck ->" << r4;
    CHECK(!r4.contains(QStringLiteral("No actor")), "legacy skillCheck(forced): no 'No actor'");
    CHECK(r4.contains(QStringLiteral("Hero")), "legacy skillCheck(forced): attributed to Hero");
    state.clearForcedCurrent();

    // 5. Player spell path: legacy castSpellBySchool with forced current (Hero)
    //    works — the UI sets the forced current, not the turn engine.
    state.setForcedCurrent(0);
    QString r5;
    int dmg5 = actions.castSpellBySchool(1, QStringLiteral("Fireball"), r5);
    qDebug() << "legacy castSpellBySchool(forced Hero) ->" << r5 << "dmg:" << dmg5;
    CHECK(!r5.contains(QStringLiteral("No caster")), "legacy castSpellBySchool(forced): no 'No caster'");
    CHECK(dmg5 > 0 || r5.contains(QStringLiteral("Hero")), "legacy castSpellBySchool(forced): cast by Hero");
    state.clearForcedCurrent();

    qDebug() << "=== " << (g_fail == 0 ? "ALL PASS" : "FAILURES") << ": " << g_fail << " failure(s) ===";
    return g_fail == 0 ? 0 : 1;
}