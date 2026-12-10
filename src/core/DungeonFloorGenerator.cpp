#include "DungeonFloorGenerator.h"

#include <QList>
#include <QDebug>

namespace {
struct Room {
    int x, y, w, h;
};

// BFS flood from the spawn over the walkable set. Procedural generation must
// never leave an unreachable island: every walkable tile must be reachable from
// the player start. The carver links each room to the existing tree, so this
// should always hold; the check proves it instead of assuming it.
bool floorLayoutIsConnected(const DungeonFloorLayout& layout)
{
    if (layout.walkable.isEmpty()) return true;
    QSet<QPair<int, int>> visited;
    QList<QPair<int, int>> stack;
    visited.insert(layout.playerStart);
    stack.append(layout.playerStart);
    while (!stack.isEmpty()) {
        const QPair<int, int> p = stack.takeLast();
        const int x = p.first, y = p.second;
        const QPair<int, int> neighbors[4] = {
            {x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}
        };
        for (const auto& n : neighbors) {
            if (layout.walkable.contains(n) && !visited.contains(n)) {
                visited.insert(n);
                stack.append(n);
            }
        }
    }
    return visited.size() == layout.walkable.size();
}
} // namespace

DungeonFloorLayout generateFloorLayout(QRandomGenerator& rng, int mapSize, int roomCount)
{
    DungeonFloorLayout layout;
    const int max = mapSize - 1;

    // Start from solid rock and carve rooms + corridors out of it.
    QSet<QPair<int, int>> rock;
    for (int x = 0; x < mapSize; ++x)
        for (int y = 0; y < mapSize; ++y)
            rock.insert({x, y});

    auto carveTile = [&rock](int x, int y) { rock.remove({x, y}); };
    auto carveRoom = [&](const Room& r) {
        for (int x = r.x; x < r.x + r.w; ++x)
            for (int y = r.y; y < r.y + r.h; ++y) {
                carveTile(x, y);
                layout.roomTiles.insert({x, y});
            }
    };

    QList<Room> rooms;
    QList<Room> queue;

    // Seed room in a random corner.
    const int startX = (rng.bounded(2) == 0) ? 1 : max - 5;
    const int startY = (rng.bounded(2) == 0) ? 1 : max - 5;
    Room seedRoom = { startX, startY, rng.bounded(3, 6), rng.bounded(3, 6) };
    if (seedRoom.x + seedRoom.w > mapSize) seedRoom.w = mapSize - seedRoom.x;
    if (seedRoom.y + seedRoom.h > mapSize) seedRoom.h = mapSize - seedRoom.y;

    carveRoom(seedRoom);
    rooms.append(seedRoom);
    queue.append(seedRoom);
    int created = 1;

    // Sprout rooms outward from the existing tree until we hit the target.
    while (!queue.isEmpty() && created < roomCount) {
        Room current = queue.takeAt(rng.bounded(queue.size()));

        QList<int> dirs = {0, 1, 2, 3}; // 0=N 1=E 2=S 3=W
        for (int i = 0; i < 4; ++i)
            dirs.swapItemsAt(i, rng.bounded(4)); // randomize direction order

        for (int dir : dirs) {
            if (created >= roomCount) break;

            const int corridorLen = rng.bounded(2, 6);
            const int w = rng.bounded(3, 7);
            const int h = rng.bounded(3, 7);

            const int cx = current.x + current.w / 2;
            const int cy = current.y + current.h / 2;

            // Perpendicular bend (seeded) so corridors are sometimes L-shaped.
            const int bend = rng.bounded(-2, 3);

            // Room rect (rx,ry,w,h) plus a target tile on its near edge that is
            // guaranteed to be INSIDE the room.
            int rx = 0, ry = 0, tx = 0, ty = 0;
            if (dir == 0) {      // North: room above
                const int topY = current.y - corridorLen;
                rx = cx + bend - w / 2;
                ry = topY - h;
                tx = rx + w / 2;
                ty = ry + h - 1;             // bottom row (inside)
            } else if (dir == 2) { // South: room below
                const int topY = current.y + current.h + corridorLen;
                rx = cx + bend - w / 2;
                ry = topY;
                tx = rx + w / 2;
                ty = ry;                     // top row (inside)
            } else if (dir == 1) { // East: room right
                rx = current.x + current.w + corridorLen;
                ry = cy + bend - h / 2;
                tx = rx;                     // left column (inside)
                ty = ry + h / 2;
            } else {             // West: room left
                rx = current.x - corridorLen - w;
                ry = cy + bend - h / 2;
                tx = rx + w - 1;             // right column (inside)
                ty = ry + h / 2;
            }

            // Keep the room inside the map and clear of existing rooms (1-tile buffer).
            if (rx <= 0 || ry <= 0 || rx + w > max || ry + h > max) continue;
            bool overlaps = false;
            for (const Room& r : rooms) {
                if (rx < r.x + r.w + 1 && rx + w > r.x - 1 &&
                    ry < r.y + r.h + 1 && ry + h > r.y - 1) {
                    overlaps = true;
                    break;
                }
            }
            if (overlaps) continue;

            // L-shaped corridor from the current room centre to that target,
            // carved inclusively so both rooms are guaranteed to be linked.
            const bool horizontalFirst = (rng.bounded(2) == 0);
            if (horizontalFirst) {
                for (int x = cx; ; x += (tx >= cx ? 1 : -1)) { carveTile(x, cy); if (x == tx) break; }
                for (int y = cy; ; y += (ty >= cy ? 1 : -1)) { carveTile(tx, y); if (y == ty) break; }
            } else {
                for (int y = cy; ; y += (ty >= cy ? 1 : -1)) { carveTile(cx, y); if (y == ty) break; }
                for (int x = cx; ; x += (tx >= cx ? 1 : -1)) { carveTile(x, ty); if (x == tx) break; }
            }

            const Room next = { rx, ry, w, h };
            carveRoom(next);
            rooms.append(next);
            queue.append(next);
            ++created;
        }
    }

    // walkable = everything carved (rock minus walls).
    for (int x = 0; x < mapSize; ++x)
        for (int y = 0; y < mapSize; ++y)
            if (!rock.contains({x, y}))
                layout.walkable.insert({x, y});

    layout.playerStart = { rooms[0].x + 1, rooms[0].y + 1 };
    // Prove connectivity (6.2a): the carver builds a tree, but verify no
    // unreachable island slipped in rather than assuming it.
    if (!floorLayoutIsConnected(layout))
        qWarning() << "DungeonFloorGenerator: walkable set is not fully connected "
                   << "(walkable=" << layout.walkable.size() << ")";
    return layout;
}

StairPair placeStairs(QRandomGenerator& rng, const QSet<QPair<int, int>>& rock,
                     const QPair<int, int>& playerStart, int mapSize)
{
    StairPair sp;
    do {
        sp.up = { rng.bounded(mapSize), rng.bounded(mapSize) };
    } while (sp.up == playerStart || rock.contains(sp.up));

    do {
        sp.down = { rng.bounded(mapSize), rng.bounded(mapSize) };
    } while (sp.down == playerStart || sp.down == sp.up || rock.contains(sp.down));

    return sp;
}