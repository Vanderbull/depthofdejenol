#include "src/combat/RealTimeCombat.h"
#include "src/combat/TurnEngine.h"

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>

#include <iostream>
#include <memory>
#include <string>

namespace {

struct Fixture
{
    CombatState state;
    std::unique_ptr<TurnEngine> engine;
    std::unique_ptr<CombatActions> actions;
    std::unique_ptr<RealTimeCombat> combat;

    Fixture(const QList<CombatParticipant>& party,
            const QList<CombatParticipant>& monsters,
            std::uint32_t seed)
        : engine(std::make_unique<TurnEngine>()),
          actions(std::make_unique<CombatActions>(&state, engine.get()))
    {
        for (const CombatParticipant& p : party)
            state.addParticipant(p);
        for (const CombatParticipant& p : monsters)
            state.addParticipant(p);
        combat = std::make_unique<RealTimeCombat>(state, *actions, seed);
    }

    void run(int maxTicks)
    {
        int guard = 0;
        while (!combat->isCombatOver() && guard++ < maxTicks)
            combat->tick();
    }

    QList<int> finalHp() const
    {
        QList<int> hp;
        for (int i = 0; i < state.participantCount(); ++i)
            hp.append(state.participant(i).hp);
        return hp;
    }
};

CombatParticipant makeParticipant(const char* name,
                                 int hp,
                                 bool isPlayer,
                                 bool isCompanion,
                                 bool hostile,
                                 int dex,
                                 int guildCombat,
                                 int weaponSpeed,
                                 int hasteTicks,
                                 int slowDuration,
                                 int slowAmount,
                                 int poisonDuration)
{
    CombatParticipant p;
    p.name = name;
    p.maxHp = hp;
    p.hp = hp;
    p.att = 10;
    p.def = 5;
    p.speed = qMax(1, dex);
    p.dex = dex;
    p.level = 5;
    p.isPlayer = isPlayer;
    p.isCompanion = isCompanion;
    p.hostile = hostile;
    p.weaponSpeed = weaponSpeed;
    p.hasteTicks = hasteTicks;
    p.slowDuration = slowDuration;
    p.slowAmount = slowAmount;
    p.poisonDuration = poisonDuration;
    if (poisonDuration > 0)
        p.statusFlags |= 0x1; // GameConstants::Poisoned; importLegacy reads it
    p.guildCombat = guildCombat;
    return p;
}

bool contains(const QStringList& lines, const QString& needle)
{
    for (const QString& line : lines) {
        if (line.contains(needle, Qt::CaseInsensitive))
            return true;
    }
    return false;
}

bool checkIntervals(const Fixture& f, const char* label)
{
    const auto& swings = f.combat->swings();
    for (int i = 0; i < swings.size(); ++i) {
        const auto& earlier = swings.at(i);
        if (earlier.actor < 0 || earlier.target < 0 || earlier.actor == earlier.target) {
            std::printf("FAIL %s: invalid swing record\n", label);
            return false;
        }
        for (int j = i + 1; j < swings.size(); ++j) {
            const auto& later = swings.at(j);
            if (later.actor != earlier.actor)
                continue;
            if (later.tick == earlier.tick) {
                std::printf("FAIL %s: %d acted twice in tick %d\n", label, earlier.actor, earlier.tick);
                return false;
            }
            if (later.tick - earlier.tick < earlier.interval) {
                std::printf("FAIL %s: %d acted after %d ticks, interval %d\n",
                            label, later.tick - earlier.tick, earlier.interval);
                std::printf("  actor %d records:\n", earlier.actor);
                for (const auto& r : swings) {
                    if (r.actor == earlier.actor)
                        std::printf("    tick=%d target=%d interval=%d\n", r.tick, r.target, r.interval);
                }
                return false;
            }
        }
    }
    std::printf("  %s: %d swings, cooldowns ok\n", label, swings.size());
    return true;
}

bool testIntervals()
{
    const CombatParticipant fast = makeParticipant("Fast", 100, true, false, false,
                                                  64, 400, 180, 4, 0, 0, 0);
    const CombatParticipant slow = makeParticipant("Slow", 100, true, false, false,
                                                  0, 0, 20, 0, 1, 200, 0);
    const CombatParticipant neutral = makeParticipant("Neutral", 100, true, false, false,
                                                     5, 0, 100, 0, 0, 0, 0);
    const CombatParticipant monster = makeParticipant("Monster", 50, false, false, false,
                                                      10, 0, 100, 0, 0, 0, 0);

    Fixture fastF({fast}, {monster}, 0x1111);
    Fixture slowF({slow}, {monster}, 0x2222);
    Fixture neutralF({neutral}, {monster}, 0x3333);

    if (fastF.combat->swingIntervalTicks(0) != 6) {
        std::printf("FAIL fast interval: %d (expected 6)\n", fastF.combat->swingIntervalTicks(0));
        return false;
    }
    if (slowF.combat->swingIntervalTicks(0) != 40) {
        std::printf("FAIL slow interval: %d (expected 40)\n", slowF.combat->swingIntervalTicks(0));
        return false;
    }
    if (neutralF.combat->swingIntervalTicks(0) != 20) {
        std::printf("FAIL neutral interval: %d (expected 20)\n", neutralF.combat->swingIntervalTicks(0));
        return false;
    }
    std::printf("  intervals: fast=6 slow=40 neutral=20\n");
    return true;
}

bool testPoisonAndTerminal()
{
    CombatParticipant hero = makeParticipant("Hero", 500, true, false, false,
                                            20, 0, 100, 0, 0, 0, 3);
    CombatParticipant monster = makeParticipant("Monster", 400, false, false, false,
                                               20, 0, 100, 0, 0, 0, 0);
    Fixture f({hero}, {monster}, 0x5a5a);
    f.run(1000);

    if (!f.combat->isCombatOver()) {
        std::printf("FAIL poison fixture did not reach terminal state\n");
        return false;
    }
    if (!contains(f.combat->log(), QStringLiteral("poison damage"))) {
        std::printf("FAIL poison damage did not tick\n");
        return false;
    }
    for (int i = 0; i < f.state.participantCount(); ++i) {
        if (f.state.participant(i).hp < 0) {
            std::printf("FAIL negative HP on participant %d\n", i);
            return false;
        }
    }
    std::printf("  poison ticked; terminal=%s\n", f.combat->isCombatOver() ? "yes" : "no");
    return true;
}

bool testDeterminismAndCooldown()
{
    QList<CombatParticipant> party;
    party.append(makeParticipant("A", 120, true, false, false, 20, 0, 100, 0, 0, 0, 0));
    party.append(makeParticipant("B", 120, true, false, false, 12, 0, 100, 0, 0, 0, 0));
    QList<CombatParticipant> monsters;
    monsters.append(makeParticipant("M1", 150, false, false, false, 20, 0, 100, 0, 0, 0, 0));
    monsters.append(makeParticipant("M2", 150, false, false, false, 12, 0, 100, 0, 0, 0, 0));

    Fixture f1(party, monsters, 0xabc123);
    Fixture f2(party, monsters, 0xabc123);
    f1.run(1000);
    f2.run(1000);

    if (!f1.combat->isCombatOver() || !f2.combat->isCombatOver()) {
        std::printf("FAIL deterministic fixture did not terminate\n");
        return false;
    }
    if (f1.combat->log() != f2.combat->log() || f1.finalHp() != f2.finalHp()) {
        std::printf("FAIL same-seed runs diverged\n");
        return false;
    }
    if (!checkIntervals(f1, "determinism")) {
        return false;
    }
    std::printf("  deterministic log/final; terminal; swings=%d\n", f1.combat->swings().size());
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    bool ok = true;
    ok = testIntervals() && ok;
    ok = testPoisonAndTerminal() && ok;
    ok = testDeterminismAndCooldown() && ok;

    if (ok) {
        std::printf("PASS real-time tick combat\n");
        return 0;
    }
    std::printf("FAIL real-time tick combat\n");
    return 1;
}