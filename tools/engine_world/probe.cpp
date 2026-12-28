#include "engine/world/WorldFacade.h"

#include <QCoreApplication>
#include <QDebug>
#include <QSet>
#include <QString>

namespace {

bool floorIsConnected(const World &world)
{
    const auto &walkable = world.floor.walkable;
    if (walkable.isEmpty())
        return true;

    QSet<QPair<int, int>> visited;
    QList<QPair<int, int>> stack{world.floor.playerStart};
    visited.insert(world.floor.playerStart);

    while (!stack.isEmpty()) {
        const QPair<int, int> p = stack.takeLast();
        const int x = p.first, y = p.second;
        const QPair<int, int> neighbors[4] = {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}};
        for (const auto &n : neighbors) {
            if (walkable.contains(n) && !visited.contains(n)) {
                visited.insert(n);
                stack.append(n);
            }
        }
    }
    return visited.size() == walkable.size();
}

bool worldValid(const World &world)
{
    if (world.mapSize <= 1 || world.roomCount <= 0)
        return false;
    if (world.floor.playerStart.first < 0 || world.floor.playerStart.first >= world.mapSize ||
        world.floor.playerStart.second < 0 || world.floor.playerStart.second >= world.mapSize)
        return false;
    if (!world.floor.walkable.contains(world.floor.playerStart))
        return false;
    if (!floorIsConnected(world))
        return false;

    const auto stairValid = [&](QPair<int, int> stair) {
        return stair.first >= 0 && stair.first < world.mapSize &&
               stair.second >= 0 && stair.second < world.mapSize &&
               world.floor.walkable.contains(stair) &&
               stair != world.floor.playerStart;
    };
    return stairValid(world.stairs.up) && stairValid(world.stairs.down) &&
           world.stairs.up != world.stairs.down &&
           world.cityLocations.size() == 9;
}

} // namespace

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    for (int level = 1; level <= DungeonThemes::MAX_DEPTH; ++level) {
        const World a = generateWorld(30, 40, level);
        const World b = generateWorld(30, 40, level);

        if (!worldValid(a) || a.level != level || a.theme.level != level) {
            qCritical().noquote() << "world probe: invalid world for level" << level;
            return 1;
        }
        if (a.floor.walkable != b.floor.walkable ||
            a.floor.roomTiles != b.floor.roomTiles ||
            a.floor.playerStart != b.floor.playerStart ||
            a.stairs.up != b.stairs.up || a.stairs.down != b.stairs.down ||
            a.theme.name != b.theme.name ||
            a.cityLocations != b.cityLocations) {
            qCritical().noquote() << "world probe: level" << level
                                 << "same seed produced different layouts";
            return 1;
        }

        qInfo().noquote() << "world probe level" << level
                         << ":" << a.theme.name
                         << "walkable" << a.floor.walkable.size()
                         << "rooms" << a.floor.roomTiles.size()
                         << "start" << a.floor.playerStart
                         << "up" << a.stairs.up
                         << "down" << a.stairs.down
                         << "city" << a.cityLocations.size()
                         << "deterministic yes"
                         << "valid yes";
    }

    const World first = generateWorld(30, 40, 1);
    const World last = generateWorld(30, 40, DungeonThemes::MAX_DEPTH);
    if (first.floor.walkable == last.floor.walkable &&
        first.floor.roomTiles == last.floor.roomTiles &&
        first.floor.playerStart == last.floor.playerStart &&
        first.stairs.up == last.stairs.up && first.stairs.down == last.stairs.down) {
        qCritical().noquote() << "world probe: floor layout identical across levels";
        return 1;
    }
    qInfo().noquote() << "world probe: cross-level layouts differ yes";
    return 0;
}