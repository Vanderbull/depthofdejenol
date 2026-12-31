#include "src/ecs/MonsterSpawnEcs.h"

#include <QJsonObject>
#include <QMap>
#include <QRandomGenerator>

#include <cstdio>

static int failures = 0;

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static FloorSpawnRules makeRules()
{
    FloorSpawnRules rules;
    rules.weightedPool = {"Rat", "Goblin", "Orc"};
    rules.wanderingCandidates = {{2, 2}, {2, 3}, {3, 2}, {4, 4}};
    rules.lairTiles = {{5, 5}, {6, 6}, {7, 7}, {8, 8}};
    rules.respawnTiles = {{9, 9}, {10, 10}, {11, 11}, {12, 12}};
    rules.wanderingChancePercent = 100;
    rules.lairCount = 3;
    rules.originalMonsterCount = 10;
    rules.respawnFraction = 0.3;
    return rules;
}

int main()
{
    auto& world = MonsterSpawnEcs::instance();
    world.clear();
    const FloorSpawnRules rules = makeRules();

    // Wandering and lairs use the caller-supplied legal tiles, not a global RNG.
    QRandomGenerator wander(1234);
    check(world.spawnWandering(rules, wander), "wandering spawn");
    check(world.aliveCount() == 1, "one wandering monster");

    QRandomGenerator lairs(4321);
    check(world.spawnLairs(rules, lairs), "lair spawns");
    check(world.aliveCount() == 4, "three lairs plus wandering");

    // Same seed + same rules -> same serialized state.
    world.clear();
    QRandomGenerator replayA(777);
    world.spawnWandering(rules, replayA);
    world.spawnLairs(rules, replayA);
    const QJsonObject first = world.toJson();

    world.clear();
    QRandomGenerator replayB(777);
    world.spawnWandering(rules, replayB);
    world.spawnLairs(rules, replayB);
    check(world.toJson() == first, "deterministic replay");

    // Boss replaces an existing floor monster rather than adding a second one.
    const QPoint bossPos = world.aliveMonsters().first().position;
    check(world.spawnBoss("Dragon", bossPos, true), "boss spawn/replace");
    check(world.aliveCount() == 4, "boss replace keeps count");
    check(world.monster(world.entityAt(bossPos)) != nullptr
          && world.monster(world.entityAt(bossPos))->templateName == "Dragon",
          "boss template");

    // Stable IDs across moves; occupied destination is rejected.
    const MonsterEntityId lairId = world.entityAt(rules.lairTiles.at(1));
    check(lairId != 0, "lair entity id");
    check(world.move(lairId, rules.respawnTiles.first()), "move to free tile");
    check(world.entityAt(rules.respawnTiles.first()) == lairId, "move preserves id");
    check(!world.positionTaken(rules.lairTiles.at(1)), "move frees old tile");
    check(!world.move(lairId, rules.lairTiles.at(2)), "occupied destination rejected");

    check(world.despawn(lairId), "despawn");
    check(!world.positionTaken(rules.respawnTiles.first()), "despawn frees tile");

    // Wandering chance can be disabled by rules; no global RNG is read.
    world.clear();
    FloorSpawnRules noWander = rules;
    noWander.wanderingChancePercent = 0;
    QRandomGenerator zero(9);
    check(!world.spawnWandering(noWander, zero), "0% wandering disabled");

    // Direct spawn rejects an occupied tile.
    world.clear();
    check(world.spawn("Rat", {2, 2}, MonsterOrigin::Wandering) != 0, "direct spawn");
    check(world.spawn("Goblin", {2, 2}, MonsterOrigin::Wandering) == 0,
          "occupied tile rejected");

    // Respawn targets originalCount * fraction and does not exceed it.
    world.clear();
    QRandomGenerator respawnRng(99);
    check(world.respawn(rules, respawnRng) == 3, "respawn 30% of 10");
    check(world.aliveCount() == 3, "respawn count");
    check(world.respawn(rules, respawnRng) == 0, "respawn idempotent at target");

    // Save/load round-trip preserves IDs, positions, templates, and nextId.
    world.clear();
    QRandomGenerator saveRng(31415);
    world.spawnWandering(rules, saveRng);
    world.spawnLairs(rules, saveRng);
    const QJsonObject before = world.toJson();
    check(world.loadFromJson(before), "load monster JSON");
    check(world.toJson() == before, "save/load round-trip");
    check(world.aliveCount() == 4, "save/load count");

    // Migration from the old tile -> name map assigns stable sequential IDs.
    world.clear();
    QMap<QPair<int, int>, QString> legacy;
    legacy.insert({1, 1}, "Rat");
    legacy.insert({2, 2}, "Goblin");
    check(world.migrateFromMap(legacy) == 2, "migrate old map");
    check(world.monster(1) != nullptr && world.monster(1)->templateName == "Rat",
          "migration id 1");
    check(world.monster(2) != nullptr && world.monster(2)->templateName == "Goblin",
          "migration id 2");
    check(world.entityAt({1, 1}) == 1, "migration position");

    if (failures == 0) {
        std::printf("PASS: monster spawn ECS\n");
        return 0;
    }
    std::fprintf(stderr, "%d monster spawn ECS check(s) failed\n", failures);
    return 1;
}