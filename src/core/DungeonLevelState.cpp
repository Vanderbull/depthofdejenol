#include "DungeonFloorGenerator.h"
#include "DungeonLevelState.h"
#include <QVariantMap>
#include <QVariantList>

// --- LevelSnapshot ---

namespace {

QVariantList positionsToList(const QSet<QPair<int, int>>& set) {
    QVariantList list;
    for (const auto& p : set) {
        QVariantMap m;
        m["x"] = p.first;
        m["y"] = p.second;
        list.append(m);
    }
    return list;
}

QSet<QPair<int, int>> listToPositions(const QVariantList& list) {
    QSet<QPair<int, int>> set;
    for (const QVariant& v : list) {
        QVariantMap m = v.toMap();
        set.insert(qMakePair(m["x"].toInt(), m["y"].toInt()));
    }
    return set;
}

QVariantList monsterMapToList(const QMap<QPair<int, int>, QString>& map) {
    QVariantList list;
    for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
        QVariantMap m;
        m["x"] = it.key().first;
        m["y"] = it.key().second;
        m["name"] = it.value();
        list.append(m);
    }
    return list;
}

QMap<QPair<int, int>, QString> listToMonsterMap(const QVariantList& list) {
    QMap<QPair<int, int>, QString> map;
    for (const QVariant& v : list) {
        QVariantMap m = v.toMap();
        map.insert(qMakePair(m["x"].toInt(), m["y"].toInt()), m["name"].toString());
    }
    return map;
}

QVariantList lootChestsToList(const QMap<QPair<int, int>, QStringList>& map) {
    QVariantList list;
    for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
        QVariantMap m;
        m["x"] = it.key().first;
        m["y"] = it.key().second;
        m["items"] = it.value();
        list.append(m);
    }
    return list;
}

QMap<QPair<int, int>, QStringList> listToLootChests(const QVariantList& list) {
    QMap<QPair<int, int>, QStringList> map;
    for (const QVariant& v : list) {
        QVariantMap m = v.toMap();
        map.insert(qMakePair(m["x"].toInt(), m["y"].toInt()), m.value("items").toStringList());
    }
    return map;
}

QVariantList droppedItemsToList(const QMap<QPair<int, int>, QStringList>& map) {
    QVariantList list;
    for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
        QVariantMap m;
        m["x"] = it.key().first;
        m["y"] = it.key().second;
        m["items"] = it.value();
        list.append(m);
    }
    return list;
}

QMap<QPair<int, int>, QStringList> listToDroppedItems(const QVariantList& list) {
    QMap<QPair<int, int>, QStringList> map;
    for (const QVariant& v : list) {
        QVariantMap m = v.toMap();
        map.insert(qMakePair(m["x"].toInt(), m["y"].toInt()), m.value("items").toStringList());
    }
    return map;
}

} // namespace

QVariantMap LevelSnapshot::toMap() const {
    QVariantMap m;
    m["level"] = level;
    m["generated"] = generated;
    m["monsters"] = monsterMapToList(monsterPositions);
    m["roomTiles"] = positionsToList(roomTiles);
    m["treasures"] = monsterMapToList(treasurePositions);
    m["lootChests"] = lootChestsToList(lootChests);
    m["droppedItems"] = droppedItemsToList(droppedItems);
    m["openedChests"] = positionsToList(openedChests);
    m["visitedTiles"] = positionsToList(visitedTiles);
    m["collectedItems"] = positionsToList(collectedItems);
    m["unlockedDoors"] = positionsToList(unlockedDoors);
    m["triggeredTraps"] = positionsToList(triggeredTraps);
    m["trapPositions"] = monsterMapToList(trapPositions);

    QVariantMap up;
    up["x"] = stairsUp.first;
    up["y"] = stairsUp.second;
    m["stairsUp"] = up;

    QVariantMap down;
    down["x"] = stairsDown.first;
    down["y"] = stairsDown.second;
    m["stairsDown"] = down;

    m["depth"] = depth;
    m["bossDefeated"] = bossDefeated;

    // Torch / light state.
    m["torchTurns"] = torchTurnsRemaining;
    m["lightRadius"] = lightRadius;
    QVariantList torches;
    for (const QString& t : collectedTorches) torches.append(t);
    m["collectedTorches"] = torches;
    m["collectedItems"] = positionsToList(collectedItems);
    m["unlockedDoors"] = positionsToList(unlockedDoors);
    m["triggeredTraps"] = positionsToList(triggeredTraps);
    m["trapPositions"] = monsterMapToList(trapPositions);
    m["chestTraps"] = monsterMapToList(chestTraps);

    // v6.2.0 slice 6.2c: lever puzzles (lever -> linked chest).
    QVariantList puzzles;
    for (auto it = puzzleLeverChest.constBegin(); it != puzzleLeverChest.constEnd(); ++it) {
        QVariantMap pm;
        pm["leverX"] = it.key().first; pm["leverY"] = it.key().second;
        pm["chestX"] = it.value().first; pm["chestY"] = it.value().second;
        puzzles.append(pm);
    }
    m["puzzles"] = puzzles;
    m["solvedPuzzles"] = positionsToList(solvedPuzzles);
    return m;
}

void LevelSnapshot::loadFromMap(const QVariantMap& map) {
    level = map.value("level").toInt();
    depth = map.value("depth", level).toInt();
    generated = map.value("generated", false).toBool();
    monsterPositions = listToMonsterMap(map.value("monsters").toList());
    roomTiles = listToPositions(map.value("roomTiles").toList());
    treasurePositions = listToMonsterMap(map.value("treasures").toList());
    lootChests = listToLootChests(map.value("lootChests").toList());
    droppedItems = listToDroppedItems(map.value("droppedItems").toList());
    openedChests = listToPositions(map.value("openedChests").toList());
    visitedTiles = listToPositions(map.value("visitedTiles").toList());
    collectedItems = listToPositions(map.value("collectedItems").toList());
    unlockedDoors = listToPositions(map.value("unlockedDoors").toList());

    QVariantMap up = map.value("stairsUp").toMap();
    stairsUp = qMakePair(up.value("x", -1).toInt(), up.value("y", -1).toInt());
    QVariantMap down = map.value("stairsDown").toMap();
    stairsDown = qMakePair(down.value("x", -1).toInt(), down.value("y", -1).toInt());

    bossDefeated = map.value("bossDefeated", false).toBool();

    // Torch / light state.
    torchTurnsRemaining = map.value("torchTurns", 0).toInt();
    lightRadius = map.value("lightRadius", 2).toInt();
    QVariantList torches = map.value("collectedTorches").toList();
    for (const QVariant& v : torches) collectedTorches.append(v.toString());
    collectedItems = listToPositions(map.value("collectedItems").toList());
    unlockedDoors = listToPositions(map.value("unlockedDoors").toList());
    triggeredTraps = listToPositions(map.value("triggeredTraps").toList());
    trapPositions = listToMonsterMap(map.value("trapPositions").toList());
    chestTraps = listToMonsterMap(map.value("chestTraps").toList());

    // v6.2.0 slice 6.2c: lever puzzles (lever -> linked chest).
    puzzleLeverPositions.clear(); puzzleLeverChest.clear(); solvedPuzzles.clear();
    for (const QVariant& v : map.value("puzzles").toList()) {
        QVariantMap pm = v.toMap();
        const QPair<int, int> lever{pm.value("leverX", 0).toInt(), pm.value("leverY", 0).toInt()};
        const QPair<int, int> chest{pm.value("chestX", 0).toInt(), pm.value("chestY", 0).toInt()};
        puzzleLeverChest.insert(lever, chest);
        puzzleLeverPositions.insert(lever);
    }
    solvedPuzzles = listToPositions(map.value("solvedPuzzles").toList());
}

// --- DungeonLevelRegistry ---

DungeonLevelRegistry& DungeonLevelRegistry::instance() {
    static DungeonLevelRegistry instance;
    return instance;
}

void DungeonLevelRegistry::clear() {
    m_levels.clear();
}

bool DungeonLevelRegistry::hasLevel(int level) const {
    return m_levels.contains(level) && m_levels.value(level).generated;
}

const LevelSnapshot* DungeonLevelRegistry::level(int level) const {
    auto it = m_levels.constFind(level);
    if (it == m_levels.constEnd()) return nullptr;
    return &it.value();
}

LevelSnapshot& DungeonLevelRegistry::levelForEdit(int level) {
    return m_levels[level];
}

void DungeonLevelRegistry::store(const LevelSnapshot& snapshot) {
    m_levels[snapshot.level] = snapshot;
}

int DungeonLevelRegistry::respawnMonsters(int level, double fraction,
                                          int originalMonsterCount,
                                          QRandomGenerator& rng,
                                          const QStringList& monsterPool,
                                          const QSet<QPair<int, int>>& walls) {
    auto it = m_levels.find(level);
    if (it == m_levels.end() || !it.value().generated) return 0;
    if (monsterPool.isEmpty()) return 0;  // no pool to draw from

    LevelSnapshot& snap = it.value();
    int current = snap.monsterPositions.size();
    int target = static_cast<int>(originalMonsterCount * fraction);
    int toPlace = qMax(0, target - current);
    if (toPlace == 0) return 0;

    // Free tiles: treasure positions and the stairs are off limits.
    int placed = 0;
    for (int attempt = 0; attempt < toPlace * 20 && placed < toPlace; ++attempt) {
        int x = rng.bounded(30);
        int y = rng.bounded(30);
        QPair<int, int> pos = qMakePair(x, y);

        if (snap.monsterPositions.contains(pos)) continue;
        if (snap.treasurePositions.contains(pos)) continue;
        if (pos == snap.stairsUp || pos == snap.stairsDown) continue;
        if (walls.contains(pos)) continue;  // never spawn a monster on a wall/rock tile

        const QString monster = monsterPool.at(rng.bounded(monsterPool.size()));
        snap.monsterPositions.insert(pos, monster);
        placed++;
    }
    return placed;
}

QVariantMap DungeonLevelRegistry::toMap() const {
    QVariantMap m;
    QVariantList list;
    for (auto it = m_levels.constBegin(); it != m_levels.constEnd(); ++it) {
        list.append(it.value().toMap());
    }
    m["levels"] = list;
    return m;
}

void DungeonLevelRegistry::loadFromMap(const QVariantMap& map) {
    m_levels.clear();
    for (const QVariant& v : map.value("levels").toList()) {
        LevelSnapshot snap;
        snap.loadFromMap(v.toMap());
        // Old saves predate roomTiles. Regenerate the deterministic room layout
        // so restored floors do not fall back to a tiny visited set and saves
        // written later carry the layout. Non-empty saves are authoritative.
        if (snap.generated && snap.roomTiles.isEmpty()) {
            QRandomGenerator rng(snap.level + 12345);
            const DungeonFloorLayout layout = generateFloorLayout(rng, 30, 40);
            snap.roomTiles = layout.roomTiles;
        }
        m_levels[snap.level] = snap;
    }
}
