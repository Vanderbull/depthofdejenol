#include "FloorMonsters.h"

bool FloorMonsters::spawn(TilePos pos, const QString& name, bool replaceExisting)
{
    if (m_monsters.contains(pos) && !replaceExisting)
        return false;
    m_monsters.insert(pos, name);
    return true;
}

bool FloorMonsters::remove(TilePos pos)
{
    return m_monsters.remove(pos) > 0;
}

bool FloorMonsters::removeOneNamed(const QString& name)
{
    for (auto it = m_monsters.begin(); it != m_monsters.end(); ++it) {
        if (it.value() == name) {
            m_monsters.erase(it);
            return true;
        }
    }
    return false;
}

bool FloorMonsters::move(TilePos from, TilePos to)
{
    if (!m_monsters.contains(from)) return false;
    if (m_monsters.contains(to)) return false;
    const QString name = m_monsters.value(from);
    m_monsters.remove(from);
    m_monsters.insert(to, name);
    return true;
}

void FloorMonsters::applyMoves(const Monsters& newPositions)
{
    for (auto it = newPositions.constBegin(); it != newPositions.constEnd(); ++it) {
        for (auto old = m_monsters.begin(); old != m_monsters.end(); ++old) {
            if (old.value() == it.value()) {
                m_monsters.erase(old);
                break;
            }
        }
        m_monsters.insert(it.key(), it.value());
    }
}