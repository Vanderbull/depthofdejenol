#ifndef ENGINE_WORLD_WORLD_FACADE_H
#define ENGINE_WORLD_WORLD_FACADE_H

#include "core/DungeonFloorGenerator.h"
#include "core/DungeonThemes.h"
#include "core/GameConstants.h"

#include <QList>
#include <QString>
#include <cstdint>

struct World {
    std::uint32_t seed = 0;
    int level = 1;
    int mapSize = 0;
    int roomCount = 0;
    DungeonFloorLayout floor;
    StairPair stairs;
    QPair<int, int> playerPosition;
    FloorTheme theme;
    QList<GameConstants::CityLocation> cityLocations;
};

// Deterministic dungeon floor + stairs + floor theme + the real city locations.
// Matches DungeonDialog::enterLevel: MAP_SIZE 30, 40 rooms, seed level + 12345.
World generateWorld(int mapSize = 30, int roomCount = 40, int level = 1);

// Same floor/theme, but place the real player position/stairs (from the dungeon
// snapshot/save) instead of the generated floor start/placed stairs.
World generateWorld(int mapSize, int roomCount, int level,
                   const QPair<int, int> &playerPosition,
                   const StairPair &stairs);

// Build a world directly from the live DungeonDialog floor (actual obstacles,
// room tiles, player/stairs), rather than regenerating it.
World fromDungeonFloor(const QSet<QPair<int, int>> &walkable,
                       const QSet<QPair<int, int>> &roomTiles,
                       const QPair<int, int> &player,
                       const StairPair &stairs,
                       int level);

QString cityLocationName(GameConstants::CityLocation location);

#endif // ENGINE_WORLD_WORLD_FACADE_H