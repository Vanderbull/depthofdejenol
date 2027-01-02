#ifndef INVENTORY_OPS_H
#define INVENTORY_OPS_H

#include <functional>
#include <QList>
#include <QString>

#include "character.h"

// Shared equipment moves for the inventory ECS and the Character aggregate.
// The ECS owns InventoryComponent/EquipmentComponent; Character::equipItem/
// unequipItem delegate here so both paths enforce exactly the same rules.
using GuildMemberFn = std::function<bool(const QString& guildName)>;

struct EquipStats {
    int strength = 0;
    int intelligence = 0;
    int wisdom = 0;
    int constitution = 0;
    int charisma = 0;
    int dexterity = 0;
};

using EquipStatsFn = std::function<EquipStats()>;

// Moves an item from inventory to equipped. `isGuildMember` supplies the
// guild restriction predicate; `getStats` supplies the character's base stats.
// The ECS/GSM inject both from the live party so the inventory ECS does not
// duplicate guild membership or stat state. When a predicate is empty,
// guild-restricted/stat-gated items are rejected rather than bypassed.
bool equipInventoryItems(QList<HeldItem>& inventory, QList<HeldItem>& equipped,
                         int inventoryIndex, QString& reason,
                         const GuildMemberFn& isGuildMember = {},
                         const EquipStatsFn& getStats = {});

// Moves an equipped item back to inventory. Cursed items cannot be removed.
bool unequipInventoryItems(QList<HeldItem>& equipped, QList<HeldItem>& inventory,
                          int slotIndex, QString& reason);

#endif // INVENTORY_OPS_H