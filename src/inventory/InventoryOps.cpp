#include "InventoryOps.h"

#include "core/GameConstants.h"
#include "items/ItemDatabase.h"

bool equipInventoryItems(QList<HeldItem>& inventory, QList<HeldItem>& equipped,
                        int inventoryIndex, QString& reason,
                        const GuildMemberFn& isGuildMember,
                        const EquipStatsFn& getStats)
{
    if (inventoryIndex < 0 || inventoryIndex >= inventory.size()) {
        reason = "Invalid inventory index.";
        return false;
    }

    HeldItem item = inventory[inventoryIndex];
    const ItemDef* def = ItemDatabase::instance().byName(item.name);
    if (!def) {
        reason = QString("Unknown item: %1").arg(item.name);
        return false;
    }

    if (!def->equippable()) {
        reason = QString("%1 cannot be equipped.").arg(item.name);
        return false;
    }

    const EquipStats stats = getStats ? getStats() : EquipStats{};

    // Check stat requirements. If no stat provider is supplied, any requirement
    // rejects rather than assuming the character qualifies.
    struct { const char* name; int req; int stat; } checks[] = {
        {"Strength",     def->strReq,     stats.strength},
        {"Intelligence", def->intReq,     stats.intelligence},
        {"Wisdom",       def->wisReq,     stats.wisdom},
        {"Constitution", def->conReq,     stats.constitution},
        {"Charisma",     def->chaReq,     stats.charisma},
        {"Dexterity",    def->dexReq,     stats.dexterity},
    };
    for (const auto& c : checks) {
        if (c.req > c.stat) {
            reason = QString("Requires %1 %2 (you have %3).")
                         .arg(c.req).arg(c.name).arg(c.stat);
            return false;
        }
    }

    // Check guild restrictions: each bit in def->guilds maps to a guild in
    // GameConstants::GUILD_NAMES. The character must be a member of at least
    // one of the required guilds.
    if (def->guilds != 0) {
        if (!isGuildMember) {
            reason = QString("%1 requires guild membership.").arg(item.name);
            return false;
        }
        const QStringList guildNames = GameConstants::GUILD_NAMES;
        bool hasRequiredGuild = false;
        for (int bit = 0; bit < guildNames.size(); ++bit) {
            if (def->guilds & (1 << bit)) {
                const QString& guildName = guildNames.at(bit);
                if (isGuildMember(guildName)) {
                    hasRequiredGuild = true;
                    break;
                }
            }
        }
        if (!hasRequiredGuild) {
            reason = QString("%1 requires membership in a specific guild.").arg(item.name);
            return false;
        }
    }

    // Check nHands: two-handed weapons need both MainHand and OffHand free.
    ItemSlot::Slot slot = def->slot();
    if (def->nHands == 2) {
        bool mainHandFree = true;
        bool offHandFree = true;
        for (const HeldItem& eq : equipped) {
            if (eq.M4E97 == 0) continue; // empty slot
            const ItemDef* eqDef = ItemDatabase::instance().byName(eq.name);
            if (!eqDef) continue;
            if (eqDef->slot() == ItemSlot::MainHand) mainHandFree = false;
            if (eqDef->slot() == ItemSlot::OffHand) offHandFree = false;
        }
        if (!mainHandFree || !offHandFree) {
            reason = "Two-handed weapon requires both hands free.";
            return false;
        }
    } else {
        // Check if the target slot is already occupied.
        for (const HeldItem& eq : equipped) {
            if (eq.M4E97 == 0) continue;
            const ItemDef* eqDef = ItemDatabase::instance().byName(eq.name);
            if (!eqDef) continue;
            if (eqDef->slot() == slot) {
                reason = QString("Slot already occupied by %1.").arg(eq.name);
                return false;
            }
        }
    }

    // Equip: mark equipped and ensure the item ID is resolved, then add to
    // the equipped list and remove from inventory.
    item.M5467 = 1;
    item.M4E97 = def->id;
    equipped.append(item);
    inventory.removeAt(inventoryIndex);
    return true;
}

bool unequipInventoryItems(QList<HeldItem>& equipped, QList<HeldItem>& inventory,
                          int slotIndex, QString& reason)
{
    if (slotIndex < 0 || slotIndex >= equipped.size()) {
        reason = "Invalid slot index.";
        return false;
    }

    HeldItem item = equipped[slotIndex];
    if (item.M4E97 == 0) {
        reason = "Slot is empty.";
        return false;
    }

    // Cursed items cannot be unequipped.
    if (const ItemDef* def = ItemDatabase::instance().byName(item.name)) {
        if (def->cursed) {
            reason = QString("%1 is cursed and cannot be removed. Uncurse it first.").arg(item.name);
            return false;
        }
    }

    // Move back to inventory.
    inventory.append(item);
    equipped.removeAt(slotIndex);
    return true;
}