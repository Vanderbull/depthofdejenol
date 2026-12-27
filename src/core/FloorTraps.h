#ifndef FLOORTRAPS_H
#define FLOORTRAPS_H

#include <QMap>
#include <QSet>
#include <QPair>
#include <QString>

// Floor traps as one component: tile -> trap type, plus the tiles that have
// already fired. The dialog's maps are projections; the registry/snapshot is
// persistence. Rebuild/sync at the seams documented in DungeonDialog.
class FloorTraps {
public:
    using TilePos = QPair<int, int>;
    using Traps = QMap<TilePos, QString>;
    using Triggered = QSet<TilePos>;

    FloorTraps() = default;
    FloorTraps(const Traps& traps, const Triggered& triggered = {})
        : m_traps(traps), m_triggered(triggered) {}

    const Traps& traps() const { return m_traps; }
    const Triggered& triggered() const { return m_triggered; }
    int count() const { return m_traps.size(); }
    bool contains(TilePos pos) const { return m_traps.contains(pos); }
    QString typeAt(TilePos pos) const { return m_traps.value(pos); }
    bool isTriggered(TilePos pos) const { return m_triggered.contains(pos); }

    // Generation inserts/replaces a trap on a tile (QMap semantics, as before).
    void addTrap(TilePos pos, const QString& type);

    // Disarm/consume: removes the trap and any trigger. The dialog refuses to
    // disarm an already-triggered trap before calling this; this is the data op.
    bool disarm(TilePos pos);

    // Can fire: present and not yet triggered. Does not mark.
    bool canTrigger(TilePos pos) const;

    // Mark after the effect (the handler applies the effect, then marks, matching
    // the current order). Absent tiles are not marked.
    void markTriggered(TilePos pos);

    // Composite transition: returns the type and marks it fired; empty if it
    // cannot fire (absent or already triggered). The dialog handler uses the
    // canTrigger/markTriggered split to preserve the current effect-then-mark
    // order; this is the semantic shortcut for callers/tests.
    QString trigger(TilePos pos);

    void clear();

    // Generation clears the trap map but (in the current code) leaves the
    // triggered set alone; mirror that reset exactly.
    void clearTrapsOnly();

    bool operator==(const FloorTraps& other) const
    {
        return m_traps == other.m_traps && m_triggered == other.m_triggered;
    }

private:
    Traps m_traps;
    Triggered m_triggered;
};

#endif // FLOORTRAPS_H