#include "EntityLinksBridge.h"

bool registerCombatParticipants(EntityLinks& links, const CombatState& state)
{
    for (int i = 0; i < state.entityCount(); ++i) {
        const CombatParticipant& p = state.participant(i);
        EntityRef ref;
        ref.entityId = p.id;
        ref.kind = EntityKind::CombatParticipant;
        ref.sourceIndex = i;
        ref.alive = p.isAlive;
        if (!links.add(ref)) return false;
    }
    return true;
}

int resolveCombatIndex(EntityLinks& links, EntityId id)
{
    const EntityRef* e = links.find(id);
    if (!e || e->kind != EntityKind::CombatParticipant) return -1;
    return e->sourceIndex;
}

quint64 floorEntityId(EntityKind kind, int x, int y)
{
    return (quint64(static_cast<int>(kind)) << 40)
         | (quint64(x & 0xFFFFF) << 20)
         | quint64(y & 0xFFFFF);
}

bool registerFloorChests(EntityLinks& links, const FloorChests& chests)
{
    FloorChests::Maps maps;
    chests.applyToMaps(maps);

    QSet<QPair<int, int>> seen;
    int idx = 0;
    auto addChest = [&](const QPair<int, int>& pos, bool opened) {
        if (seen.contains(pos)) {
            // The same tile can appear in both the treasure and loot projections;
            // it is one chest. An opened tile must not be left alive.
            if (opened)
                links.setAlive(floorEntityId(EntityKind::FloorChest, pos.first, pos.second), false);
            return true;
        }
        seen.insert(pos);
        EntityRef ref;
        ref.entityId = floorEntityId(EntityKind::FloorChest, pos.first, pos.second);
        ref.kind = EntityKind::FloorChest;
        ref.sourceIndex = idx++;
        ref.alive = !opened;
        return links.add(ref);
    };

    for (auto it = maps.treasurePositions.constBegin(); it != maps.treasurePositions.constEnd(); ++it)
        if (!addChest(it.key(), false)) return false;
    for (auto it = maps.lootChests.constBegin(); it != maps.lootChests.constEnd(); ++it)
        if (!addChest(it.key(), false)) return false;
    for (auto it = maps.openedChests.constBegin(); it != maps.openedChests.constEnd(); ++it)
        if (!addChest(*it, true)) return false;
    return true;
}

bool registerFloorMonsters(EntityLinks& links, const FloorMonsters& monsters)
{
    int idx = 0;
    for (auto it = monsters.monsters().constBegin(); it != monsters.monsters().constEnd(); ++it, ++idx) {
        EntityRef ref;
        ref.entityId = floorEntityId(EntityKind::FloorMonster, it.key().first, it.key().second);
        ref.kind = EntityKind::FloorMonster;
        ref.sourceIndex = idx;
        ref.alive = true;
        if (!links.add(ref)) return false;
    }
    return true;
}

bool registerFloorTraps(EntityLinks& links, const FloorTraps& traps)
{
    int idx = 0;
    for (auto it = traps.traps().constBegin(); it != traps.traps().constEnd(); ++it, ++idx) {
        EntityRef ref;
        ref.entityId = floorEntityId(EntityKind::FloorTrap, it.key().first, it.key().second);
        ref.kind = EntityKind::FloorTrap;
        ref.sourceIndex = idx;
        ref.alive = !traps.isTriggered(it.key());
        if (!links.add(ref)) return false;
    }
    return true;
}

bool registerFloorDoors(EntityLinks& links, const FloorDoors& doors)
{
    int idx = 0;
    for (auto it = doors.doors().constBegin(); it != doors.doors().constEnd(); ++it, ++idx) {
        EntityRef ref;
        ref.entityId = floorEntityId(EntityKind::FloorDoor, it.key().first, it.key().second);
        ref.kind = EntityKind::FloorDoor;
        ref.sourceIndex = idx;
        ref.alive = true;
        if (!links.add(ref)) return false;
    }

    for (auto it = doors.levers().constBegin(); it != doors.levers().constEnd(); ++it, ++idx) {
        EntityRef ref;
        ref.entityId = floorEntityId(EntityKind::FloorDoor, it.key().first, it.key().second);
        ref.kind = EntityKind::FloorDoor;
        ref.sourceIndex = idx;
        ref.alive = !doors.isSolved(it.key());
        if (!links.add(ref)) return false;
    }
    return true;
}