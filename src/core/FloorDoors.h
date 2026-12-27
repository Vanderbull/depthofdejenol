#ifndef FLOORDOORS_H
#define FLOORDOORS_H

#include <QMap>
#include <QSet>
#include <QPair>
#include <QString>

#include "DoorAndSearch.h" // core; DoorState is the door value type

// Hidden doors, rune levers, and solved levers as one component: door tile ->
// DoorState, lever tile -> chest tile, and the solved lever set. The dialog's
// maps are projections; the registry/snapshot is persistence. Rebuild/sync at
// the seams documented in DungeonDialog.
class FloorDoors {
public:
    using TilePos = QPair<int, int>;
    using Doors = QMap<TilePos, DoorState>;
    using Levers = QMap<TilePos, TilePos>; // lever -> chest
    using Solved = QSet<TilePos>;

    FloorDoors() = default;
    FloorDoors(const Doors& doors, const Levers& levers, const Solved& solved = {})
        : m_doors(doors), m_levers(levers), m_solved(solved) {}

    const Doors& doors() const { return m_doors; }
    const Levers& levers() const { return m_levers; }
    const Solved& solved() const { return m_solved; }
    bool empty() const { return m_doors.isEmpty() && m_levers.isEmpty() && m_solved.isEmpty(); }

    bool hasDoor(TilePos pos) const { return m_doors.contains(pos); }
    DoorState doorAt(TilePos pos) const { return m_doors.value(pos); }
    DoorState& doorAt(TilePos pos) { return m_doors[pos]; }

    bool hasLever(TilePos pos) const { return m_levers.contains(pos); }
    TilePos leverChest(TilePos pos) const { return m_levers.value(pos); }
    bool isSolved(TilePos pos) const { return m_solved.contains(pos); }

    // Generation inserts/replaces a door or lever (QMap semantics, as before).
    void addDoor(TilePos pos, const DoorState& door);
    void addLever(TilePos lever, TilePos chest);

    // Movement/key/pick unlock and puzzle success.
    void setDoorLocked(TilePos pos, bool locked);
    bool removeDoor(TilePos pos);
    void markSolved(TilePos pos);

    // Reset seams: the generator clears only one half at a time (the old
    // generateSpecialTiles cleared hidden doors, generatePuzzles/startAbyssRun
    // cleared levers+solved); mirror those exactly.
    void clearDoorsOnly();
    void clearPuzzlesOnly();
    void clear();

    bool operator==(const FloorDoors& other) const;

private:
    Doors m_doors;
    Levers m_levers;
    Solved m_solved;
};

#endif // FLOORDOORS_H