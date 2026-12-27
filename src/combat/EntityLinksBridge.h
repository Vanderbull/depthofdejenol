#ifndef ENTITYLINKS_BRIDGE_H
#define ENTITYLINKS_BRIDGE_H

#include "src/core/EntityLinks.h"
#include "CombatState.h"
#include "src/core/FloorChests.h"
#include "src/core/FloorMonsters.h"
#include "src/core/FloorTraps.h"
#include "src/core/FloorDoors.h"

// Real-entity wiring for the stage 6 scope: project CombatState participants
// and the floor entity tables into EntityLinks (and resolve back). Additive;
// the source aggregates remain the source of truth.
bool registerCombatParticipants(EntityLinks& links, const CombatState& state);

// Migration path: resolve a combat entity id through EntityLinks; returns the
// participant index (or -1). The old CombatState::indexOfEntity remains the
// default/fallback.
int resolveCombatIndex(EntityLinks& links, EntityId id);

// Stable composite id for a floor entity: kind namespace + tile position.
quint64 floorEntityId(EntityKind kind, int x, int y);

bool registerFloorChests(EntityLinks& links, const FloorChests& chests);
bool registerFloorMonsters(EntityLinks& links, const FloorMonsters& monsters);
bool registerFloorTraps(EntityLinks& links, const FloorTraps& traps);
bool registerFloorDoors(EntityLinks& links, const FloorDoors& doors);

#endif // ENTITYLINKS_BRIDGE_H