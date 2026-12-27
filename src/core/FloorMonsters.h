#ifndef FLOORMONSTERS_H
#define FLOORMONSTERS_H

#include <QMap>
#include <QPair>
#include <QString>

// Floor monsters as one component: tile -> monster template name. The dialog's
// m_monsterPositions is the projection; the registry/snapshot is persistence.
// Rebuild/sync at the seams documented in DungeonDialog.
class FloorMonsters {
public:
    using TilePos = QPair<int, int>;
    using Monsters = QMap<TilePos, QString>;

    FloorMonsters() = default;
    explicit FloorMonsters(const Monsters& monsters) : m_monsters(monsters) {}

    const Monsters& monsters() const { return m_monsters; }
    int count() const { return m_monsters.size(); }
    bool contains(TilePos pos) const { return m_monsters.contains(pos); }
    QString nameAt(TilePos pos) const { return m_monsters.value(pos); }

    // Spawn; false when occupied unless replaceExisting (the boss overwrite).
    bool spawn(TilePos pos, const QString& name, bool replaceExisting = false);

    bool remove(TilePos pos);

    // Remove the first tile (QMap order) carrying the name. The combat death
    // handler removes one tile per dead participant and relies on this order.
    bool removeOneNamed(const QString& name);

    // Single-tile move; false when occupied or the source is absent.
    bool move(TilePos from, TilePos to);

    // Apply a batch of moves. Names are unique per floor (the current model);
    // the old position is removed by name, matching the dialog's apply loop.
    void applyMoves(const Monsters& newPositions);

    bool operator==(const FloorMonsters& other) const
    {
        if (m_monsters.size() != other.m_monsters.size()) return false;
        for (auto it = m_monsters.constBegin(); it != m_monsters.constEnd(); ++it) {
            const auto found = other.m_monsters.constFind(it.key());
            if (found == other.m_monsters.constEnd() || found.value() != it.value())
                return false;
        }
        return true;
    }

private:
    Monsters m_monsters;
};

#endif // FLOORMONSTERS_H