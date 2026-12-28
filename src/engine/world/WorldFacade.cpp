#include "engine/world/WorldFacade.h"

#include <QRandomGenerator>
#include <QSet>
#include <QStringList>

// Same floor/theme, but place the real player position/stairs (from the dungeon
// snapshot/save) instead of the generated floor start/placed stairs.
World generateWorld(int mapSize, int roomCount, int level,
                   const QPair<int, int> &playerPosition,
                   const StairPair &stairs)
{
    World world = generateWorld(mapSize, roomCount, level);
    world.playerPosition = playerPosition;
    world.stairs = stairs;
    return world;
}

// Build a world directly from the live DungeonDialog floor (actual obstacles,
// room tiles, player/stairs), rather than regenerating it.
World fromDungeonFloor(const QSet<QPair<int, int>> &walkable,
                       const QSet<QPair<int, int>> &roomTiles,
                       const QPair<int, int> &player,
                       const StairPair &stairs,
                       int level)
{
    World world;
    world.seed = static_cast<std::uint32_t>(level) + 12345u;
    world.level = level;
    world.mapSize = 30;
    world.roomCount = 40;
    world.floor.walkable = walkable;
    world.floor.roomTiles = roomTiles;
    world.floor.playerStart = player;
    world.playerPosition = player;
    world.stairs = stairs;
    world.theme = DungeonThemes::forLevel(level);
    for (int i = 0; i <= int(GameConstants::CityLocation::Tavern); ++i) {
        if (i != int(GameConstants::CityLocation::None))
            world.cityLocations.append(static_cast<GameConstants::CityLocation>(i));
    }
    return world;
}

QString cityLocationName(GameConstants::CityLocation location)
{
    switch (location) {
    case GameConstants::CityLocation::Street:
        return QStringLiteral("Street");
    case GameConstants::CityLocation::Guild:
        return QStringLiteral("Guild");
    case GameConstants::CityLocation::GeneralStore:
        return QStringLiteral("General Store");
    case GameConstants::CityLocation::Temple:
        return QStringLiteral("Temple");
    case GameConstants::CityLocation::Inn:
        return QStringLiteral("Inn");
    case GameConstants::CityLocation::Bank:
        return QStringLiteral("Bank");
    case GameConstants::CityLocation::Library:
        return QStringLiteral("Library");
    case GameConstants::CityLocation::Confinement:
        return QStringLiteral("Confinement");
    case GameConstants::CityLocation::Tavern:
        return QStringLiteral("Tavern");
    case GameConstants::CityLocation::None:
        break;
    }
    return QStringLiteral("Unknown");
}

World generateWorld(int mapSize, int roomCount, int level)
{
    World world;
    world.seed = static_cast<std::uint32_t>(level) + 12345u;
    world.level = level;
    world.mapSize = mapSize;
    world.roomCount = roomCount;

    QRandomGenerator rng(world.seed);
    world.floor = generateFloorLayout(rng, mapSize, roomCount);

    QSet<QPair<int, int>> rock;
    for (int y = 0; y < mapSize; ++y) {
        for (int x = 0; x < mapSize; ++x) {
            if (!world.floor.walkable.contains({x, y}))
                rock.insert({x, y});
        }
    }
    world.stairs = placeStairs(rng, rock, world.floor.playerStart, mapSize);
    world.playerPosition = world.floor.playerStart;
    world.theme = DungeonThemes::forLevel(level);

    for (int i = 0; i <= int(GameConstants::CityLocation::Tavern); ++i) {
        if (i != int(GameConstants::CityLocation::None))
            world.cityLocations.append(static_cast<GameConstants::CityLocation>(i));
    }
    return world;
}