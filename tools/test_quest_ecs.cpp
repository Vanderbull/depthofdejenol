#include "src/ecs/QuestEcs.h"

#include <QJsonObject>
#include <QVariantMap>

#include <cstdio>
#include <cstdlib>

static int failures = 0;

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main()
{
    QuestEcs& q = QuestEcs::instance();
    q.reset();
    q.ensureParty(2);

    // Board quests are per-character: both accept, but only character 0 progresses.
    check(q.accept(0, "kill_rats"), "char0 accepts kill_rats");
    check(q.accept(1, "kill_rats"), "char1 accepts kill_rats");
    for (int i = 0; i < 5; ++i) q.reportKill(0, "Large Rat", 1);
    for (int i = 0; i < 2; ++i) q.reportKill(1, "Large Rat", 1);
    check(q.kills(0, "kill_rats") == 5, "char0 has 5 kills");
    check(q.kills(1, "kill_rats") == 2, "char1 has 2 kills");
    check(q.isComplete(0, "kill_rats"), "char0 kill_rats complete");
    check(!q.isComplete(1, "kill_rats"), "char1 kill_rats not complete");

    int gold = 0, xp = 0;
    check(q.turnIn(0, "kill_rats", gold, xp), "char0 turn-in succeeds");
    check(gold == 200 && xp == 500, "char0 turn-in rewards");
    check(q.isComplete(0, "kill_rats") && q.isAccepted(0, "kill_rats"), "char0 completed/turned-in tracked");
    check(!q.turnIn(1, "kill_rats", gold, xp), "char1 cannot turn in incomplete");

    check(q.accept(1, "fetch_herb"), "char1 accepts fetch");
    check(q.reportFetch(1, "Moonpetal"), "char1 fetch progresses");
    check(q.isComplete(1, "fetch_herb"), "char1 fetch complete");
    check(!q.reportFetch(0, "Moonpetal"), "char0 does not get char1 fetch");

    // Main quest: depth 1 completes step 0 and grants 100/100 once.
    QuestEcs::MainResult r = q.syncDungeon(1, {}, {});
    check(r.rewards.size() == 1 && r.rewards.first().gold == 100 && r.rewards.first().xp == 100,
          "main step0 reward granted once");
    check(q.mainStep(0) == 1 && q.mainStep(1) == 1, "main step mirrors per character");
    check(q.mainProgressText(0).contains("Step 2 of 6"), "main progress text per character");

    // Boss floor 5 completes step 1.
    r = q.syncDungeon(5, {5}, {});
    check(r.rewards.size() == 1 && r.rewards.first().gold == 1000,
          "main step1 reward granted");
    check(q.mainStep(0) == 2, "main advances to step 3");

    // Re-syncing must not grant duplicate rewards.
    r = q.syncDungeon(5, {5}, {});
    check(r.rewards.isEmpty(), "no duplicate main rewards");

    // Save/load round-trip preserves per-character board and main state.
    const QJsonObject json = q.toJson();
    QuestEcs restored = QuestEcs::instance(); // same singleton; reset/reload below
    restored.reset();
    restored.ensureParty(2);
    check(restored.loadFromJson(json, 2), "load ECS JSON");
    check(restored.kills(0, "kill_rats") == 5, "restored char0 kills");
    check(restored.kills(1, "kill_rats") == 2, "restored char1 kills");
    check(restored.isComplete(0, "kill_rats"), "restored char0 complete");
    check(restored.mainStep(0) == 2 && restored.mainStep(1) == 2, "restored main step");

    // Legacy QuestRewardGiven_* migration marks rewards granted without replay.
    QuestEcs::instance().reset();
    QuestEcs::instance().ensureParty(2);
    QVariantMap legacy;
    legacy["QuestRewardGiven_first_descent"] = true;
    QuestEcs::instance().migrateLegacyRewards(legacy);
    QuestEcs::MainResult legacyResult =
        QuestEcs::instance().syncDungeon(1, {}, {});
    check(legacyResult.rewards.isEmpty(), "legacy reward not replayed");

    if (failures == 0) {
        std::printf("PASS: quest ECS\n");
        return 0;
    }
    std::fprintf(stderr, "%d quest ECS check(s) failed\n", failures);
    return 1;
}