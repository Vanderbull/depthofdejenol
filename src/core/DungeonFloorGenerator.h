#ifndef DUNGEONFLOORGENERATOR_H
#define DUNGEONFLOORGENERATOR_H

#include <QSet>
#include <QPair>
#include <QRandomGenerator>

// Deterministic dungeon-floor generation, extracted from DungeonDialog so the
// layout can be unit-tested without spinning up the UI.
//
// generateFloorLayout produces the carved tiles (rooms + corridors), the room
// interiors, and the player's starting tile from a seeded RNG. Every new room is
// corridor-linked to the existing tree, so the walkable set is always connected.
// placeStairs picks two distinct walkable tiles (never walls, never the player
// start) for the up/down stairs.

struct DungeonFloorLayout {
    QSet<QPair<int, int>> walkable;   // rooms + corridors (not rock)
    QSet<QPair<int, int>> roomTiles;  // room interiors only (no corridors)
    QPair<int, int> playerStart;      // inside a room, walkable
};

// Consumes `rng`; the same seed always yields the same layout.
DungeonFloorLayout generateFloorLayout(QRandomGenerator& rng, int mapSize, int roomCount);

struct StairPair {
    QPair<int, int> up;
    QPair<int, int> down;
};

// `rock` is the wall set (e.g. m_obstaclePositions); tiles not in it are walkable.
// Returns two distinct walkable tiles, both different from playerStart.
StairPair placeStairs(QRandomGenerator& rng, const QSet<QPair<int, int>>& rock,
                     const QPair<int, int>& playerStart, int mapSize);

#endif // DUNGEONFLOORGENERATOR_H