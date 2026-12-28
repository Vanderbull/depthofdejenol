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
    FloorTheme theme;
    QList<GameConstants::CityLocation> cityLocations;
};

// Deterministic dungeon floor + stairs + floor theme + the real city locations.
World generateWorld(std::uint32_t seed, int mapSize = 48, int roomCount = 8,
                    int level = 1);

QString cityLocationName(GameConstants::CityLocation location);

#endif // ENGINE_WORLD_WORLD_FACADE_H