#include "FloorDoors.h"

void FloorDoors::addDoor(TilePos pos, const DoorState& door)
{
    m_doors.insert(pos, door);
}

void FloorDoors::addLever(TilePos lever, TilePos chest)
{
    m_levers.insert(lever, chest);
}

void FloorDoors::setDoorLocked(TilePos pos, bool locked)
{
    auto it = m_doors.find(pos);
    if (it != m_doors.end()) it.value().locked = locked;
}

bool FloorDoors::removeDoor(TilePos pos)
{
    return m_doors.remove(pos) > 0;
}

void FloorDoors::markSolved(TilePos pos)
{
    m_solved.insert(pos);
}

void FloorDoors::clearDoorsOnly()
{
    m_doors.clear();
}

void FloorDoors::clearPuzzlesOnly()
{
    m_levers.clear();
    m_solved.clear();
}

void FloorDoors::clear()
{
    m_doors.clear();
    m_levers.clear();
    m_solved.clear();
}

bool FloorDoors::operator==(const FloorDoors& other) const
{
    if (m_levers != other.m_levers || m_solved != other.m_solved) return false;
    if (m_doors.size() != other.m_doors.size()) return false;
    for (auto it = m_doors.constBegin(); it != m_doors.constEnd(); ++it) {
        auto o = other.m_doors.constFind(it.key());
        if (o == other.m_doors.constEnd()) return false;
        const DoorState& a = it.value();
        const DoorState& b = o.value();
        if (a.position != b.position || a.keyName != b.keyName || a.locked != b.locked ||
            a.secret != b.secret || a.difficulty != b.difficulty) return false;
    }
    return true;
}