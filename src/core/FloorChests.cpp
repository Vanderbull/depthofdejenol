#include "FloorChests.h"

#include <algorithm>

quint32 FloorChests::stableId(const QPair<int, int>& position)
{
    // Tiles are 30x30; the high nibble keeps 0 from being a valid id.
    return 0xF0000000u | (quint32(position.second) << 16) | quint32(position.first);
}

FloorChest* FloorChests::find(QVector<FloorChest>& chests, quint32 id)
{
    for (auto& c : chests)
        if (c.id == id) return &c;
    return nullptr;
}

const FloorChest* FloorChests::find(const QVector<FloorChest>& chests, quint32 id)
{
    for (const auto& c : chests)
        if (c.id == id) return &c;
    return nullptr;
}

FloorChest* FloorChests::atTile(const QPair<int, int>& position)
{
    for (auto& c : m_chests)
        if (c.position == position) return &c;
    return nullptr;
}

const FloorChest* FloorChests::atTile(const QPair<int, int>& position) const
{
    for (const auto& c : m_chests)
        if (c.position == position) return &c;
    return nullptr;
}

FloorChest* FloorChests::byId(quint32 id) { return find(m_chests, id); }
const FloorChest* FloorChests::byId(quint32 id) const { return find(m_chests, id); }

FloorChests FloorChests::fromMaps(const Maps& maps)
{
    FloorChests result;
    QSet<QPair<int, int>> lootPositions;
    for (auto it = maps.lootChests.cbegin(); it != maps.lootChests.cend(); ++it)
        lootPositions.insert(it.key());

    // Loot chests win on a shared tile: the old opening checks m_lootChests
    // before m_treasurePositions.
    for (auto it = maps.lootChests.cbegin(); it != maps.lootChests.cend(); ++it) {
        const QPair<int, int> pos = it.key();
        FloorChest c;
        c.id = stableId(pos);
        c.position = pos;
        c.kind = FloorChest::Kind::Loot;
        c.name = "Loot Chest";
        c.contents = it.value();
        c.opened = maps.openedChests.contains(pos);
        c.locked = maps.lockedChests.contains(pos);
        if (c.locked) c.requiredKey = maps.chestKeys.value(pos);
        c.trapType = maps.chestTraps.value(pos);
        result.m_chests.push_back(c);
    }

    for (auto it = maps.treasurePositions.cbegin(); it != maps.treasurePositions.cend(); ++it) {
        const QPair<int, int> pos = it.key();
        if (lootPositions.contains(pos)) continue; // already a Loot chest
        FloorChest c;
        c.id = stableId(pos);
        c.position = pos;
        c.kind = FloorChest::Kind::Treasure;
        c.name = it.value();
        c.contents = QStringList{ it.value() };
        c.opened = maps.openedChests.contains(pos);
        c.locked = maps.lockedChests.contains(pos);
        if (c.locked) c.requiredKey = maps.chestKeys.value(pos);
        c.trapType = maps.chestTraps.value(pos);
        result.m_chests.push_back(c);
    }

    // Opened tiles with no treasure/loot entry (the old maps drop the contents
    // on open) still need a row so the projection writes openedChests back.
    // A retained trap/lock implies it was a Loot chest, whose old branch left
    // those maps intact.
    for (const auto& pos : maps.openedChests) {
        if (result.atTile(pos)) continue;
        FloorChest c;
        c.id = stableId(pos);
        c.position = pos;
        c.kind = (maps.chestTraps.contains(pos) || maps.lockedChests.contains(pos))
                     ? FloorChest::Kind::Loot
                     : FloorChest::Kind::Treasure;
        c.name = c.kind == FloorChest::Kind::Loot ? "Loot Chest" : QString();
        c.opened = true;
        if (c.kind == FloorChest::Kind::Loot) {
            c.locked = maps.lockedChests.contains(pos);
            if (c.locked) c.requiredKey = maps.chestKeys.value(pos);
            c.trapType = maps.chestTraps.value(pos);
        }
        result.m_chests.push_back(c);
    }

    return result;
}

void FloorChests::applyToMaps(Maps& maps) const
{
    maps.treasurePositions.clear();
    maps.lootChests.clear();
    maps.lockedChests.clear();
    maps.chestKeys.clear();
    maps.chestTraps.clear();
    maps.openedChests.clear();

    for (const auto& c : m_chests) {
        if (c.opened) {
            maps.openedChests.insert(c.position);
            if (c.kind == FloorChest::Kind::Loot) {
                // The old loot branch does not clear trap/lock maps.
                if (c.locked) {
                    maps.lockedChests.insert(c.position);
                    maps.chestKeys.insert(c.position, c.requiredKey);
                }
                if (!c.trapType.isEmpty())
                    maps.chestTraps.insert(c.position, c.trapType);
            }
            continue;
        }

        if (c.kind == FloorChest::Kind::Loot) {
            maps.treasurePositions.insert(c.position, "Loot Chest");
            maps.lootChests.insert(c.position, c.contents);
        } else {
            maps.treasurePositions.insert(c.position, c.name);
        }

        if (c.locked) {
            maps.lockedChests.insert(c.position);
            maps.chestKeys.insert(c.position, c.requiredKey);
        }
        if (!c.trapType.isEmpty())
            maps.chestTraps.insert(c.position, c.trapType);
    }
}

FloorChests::OpenOutcome FloorChests::open(quint32 id, const OpenInput& input,
                                          QRandomGenerator& rng)
{
    OpenOutcome outcome;
    FloorChest* chest = find(m_chests, id);
    if (!chest)
        return outcome;

    outcome.found = true;
    if (chest->opened) {
        outcome.alreadyOpened = true;
        return outcome;
    }

    if (chest->kind == FloorChest::Kind::Loot) {
        // Current branch order: a loot bundle pays out before trap/lock checks,
        // and the old code leaves those maps untouched. Frozen as current.
        outcome.items = chest->contents;
        chest->opened = true;
        chest->contents.clear();
        outcome.opened = true;
        return outcome;
    }

    if (!chest->trapType.isEmpty()) {
        if (!input.trapDisarmed) {
            chest->trapType.clear();
            outcome.triggered = true;
            return outcome;
        }
        chest->trapType.clear(); // disarmed
    }

    if (chest->locked) {
        if (input.hasKey) {
            chest->locked = false;
            chest->requiredKey.clear();
            outcome.unlocked = true;
            outcome.unlock = OpenOutcome::UnlockMethod::Key;
        } else if (input.pickSucceeded) {
            chest->locked = false;
            chest->requiredKey.clear();
            outcome.unlocked = true;
            outcome.unlock = OpenOutcome::UnlockMethod::Pick;
        } else {
            outcome.locked = true;
            return outcome;
        }
    }

    if (chest->contents.size() == 1 && chest->contents.at(0).contains("Gold")) {
        outcome.gold = rng.bounded(500, 5000); // old range: 500..4999
    } else {
        outcome.items = chest->contents;
    }

    chest->opened = true;
    chest->contents.clear();
    outcome.opened = true;
    return outcome;
}

void FloorChests::addLootChest(const QPair<int, int>& position,
                              const QStringList& items,
                              const QString& trapType)
{
    if (FloorChest* existing = atTile(position)) {
        // Victory loot replaces whatever was on the tile (the old code overwrote
        // the treasure/loot entries). Normal placement has no chest there.
        existing->kind = FloorChest::Kind::Loot;
        existing->name = "Loot Chest";
        existing->contents = items;
        existing->opened = false;
        existing->locked = false;
        existing->requiredKey.clear();
        existing->trapType = trapType;
        return;
    }

    FloorChest chest;
    chest.id = stableId(position);
    chest.position = position;
    chest.kind = FloorChest::Kind::Loot;
    chest.name = "Loot Chest";
    chest.contents = items;
    chest.trapType = trapType;
    m_chests.push_back(chest);
}

void FloorChests::unlockChest(const QPair<int, int>& position)
{
    if (FloorChest* chest = atTile(position)) {
        chest->locked = false;
        chest->requiredKey.clear();
    }
}

void FloorChests::clearTrap(const QPair<int, int>& position)
{
    if (FloorChest* chest = atTile(position))
        chest->trapType.clear();
}
