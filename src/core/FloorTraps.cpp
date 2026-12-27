#include "FloorTraps.h"

void FloorTraps::addTrap(TilePos pos, const QString& type)
{
    m_traps.insert(pos, type);
}

bool FloorTraps::disarm(TilePos pos)
{
    const bool had = m_traps.remove(pos) > 0;
    m_triggered.remove(pos);
    return had;
}

bool FloorTraps::canTrigger(TilePos pos) const
{
    return m_traps.contains(pos) && !m_triggered.contains(pos);
}

void FloorTraps::markTriggered(TilePos pos)
{
    if (m_traps.contains(pos)) m_triggered.insert(pos);
}

QString FloorTraps::trigger(TilePos pos)
{
    if (!canTrigger(pos)) return QString();
    m_triggered.insert(pos);
    return m_traps.value(pos);
}

void FloorTraps::clear()
{
    m_traps.clear();
    m_triggered.clear();
}

void FloorTraps::clearTrapsOnly()
{
    m_traps.clear();
}