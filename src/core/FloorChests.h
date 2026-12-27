#ifndef FLOORCHESTS_H
#define FLOORCHESTS_H

#include <QMap>
#include <QPair>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>
#include <QRandomGenerator>

// One floor chest/loot entity per tile. The six old maps in DungeonDialog are a
// projection of this table (see applyToMaps); the table is the owner while a
// floor is loaded. IDs are tile-derived (stable across rebuilds), not persisted.
struct FloorChest {
    quint32 id = 0;
    QPair<int, int> position;
    enum class Kind : quint8 { Treasure, Loot } kind = Kind::Treasure;
    QString name;          // treasure name, or "Loot Chest"
    QStringList contents;  // one treasure name, or the post-combat loot bundle
    bool opened = false;
    bool locked = false;
    QString requiredKey;
    QString trapType;      // empty = no trap
};

class FloorChests {
public:
    // The six old maps, kept as the persistence/compat shape.
    struct Maps {
        QMap<QPair<int, int>, QString> treasurePositions;
        QMap<QPair<int, int>, QStringList> lootChests;
        QSet<QPair<int, int>> lockedChests;
        QMap<QPair<int, int>, QString> chestKeys;
        QMap<QPair<int, int>, QString> chestTraps;
        QSet<QPair<int, int>> openedChests;

        bool operator==(const Maps& other) const
        {
            return treasurePositions == other.treasurePositions
                && lootChests == other.lootChests
                && lockedChests == other.lockedChests
                && chestKeys == other.chestKeys
                && chestTraps == other.chestTraps
                && openedChests == other.openedChests;
        }
    };

    static FloorChests fromMaps(const Maps& maps);

    // Rebuilds the six old maps from the table. Opened chests are removed from
    // the treasure/loot maps and recorded in openedChests; an opened Loot chest
    // keeps its trap/lock entries, matching the old branch order that paid loot
    // before checking traps/locks.
    void applyToMaps(Maps& maps) const;

    int count() const { return m_chests.size(); }
    const FloorChest* atTile(const QPair<int, int>& position) const;
    FloorChest* atTile(const QPair<int, int>& position);
    const FloorChest* byId(quint32 id) const;
    FloorChest* byId(quint32 id);

    struct OpenInput {
        bool hasKey = false;
        bool pickSucceeded = false;
        bool trapDisarmed = false;
    };

    struct OpenOutcome {
        bool found = false;
        bool opened = false;
        bool alreadyOpened = false;
        bool triggered = false;
        bool locked = false;
        bool unlocked = false;
        enum class UnlockMethod { None, Key, Pick } unlock = UnlockMethod::None;
        int gold = 0;
        QStringList items;
    };

    // Mutates the chest and returns the outcome. No inventory/gold/UI effects.
    // Input order mirrors the old branch order: a Loot bundle pays out before
    // trap/lock checks; a Treasure checks the trap first, then the lock.
    OpenOutcome open(quint32 id, const OpenInput& input, QRandomGenerator& rng);

    // Adds/replaces the post-combat loot chest at a tile (victory path).
    void addLootChest(const QPair<int, int>& position, const QStringList& items,
                     const QString& trapType = QString());

    // Puzzle lever / charm-style helpers that mutate one field without opening.
    void unlockChest(const QPair<int, int>& position);
    void clearTrap(const QPair<int, int>& position);

private:
    QVector<FloorChest> m_chests;

    static FloorChest* find(QVector<FloorChest>& chests, quint32 id);
    static const FloorChest* find(const QVector<FloorChest>& chests, quint32 id);
    static quint32 stableId(const QPair<int, int>& position);
};

#endif // FLOORCHESTS_H
