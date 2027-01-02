#ifndef ECONOMY_ECS_H
#define ECONOMY_ECS_H

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <cstdint>
#include <functional>

#include "character.h"
#include "src/inventory/InventoryOps.h"

using EconomyEntityId = std::uint64_t;

struct GoldComponent {
    qint64 onHand = 0;
};

struct VaultGoldComponent {
    qint64 banked = 0;
};

struct InventoryComponent {
    QList<HeldItem> items;
};

struct EquipmentComponent {
    QList<HeldItem> items;
};

struct VaultInventoryComponent {
    QList<HeldItem> items;
};

struct PartyMemberComponent {
    int index = -1;
    bool alive = true;
};

struct VaultComponent {
    int ownerIndex = -1;
};

// Domain ECS for party/bank economy. One entity per party member carries that
// member's on-hand gold, vault gold, carried inventory, and vault inventory.
// Systems validate all transfers before mutating; UI and the default party path
// are deliberately not rewired in this slice.
class EconomyEcs {
public:
    static EconomyEcs& instance();

    int partySize() const;
    bool ensureParty(int count);

    // One-way migration/seed from the live Party. Call-site rewiring is deferred.
    bool loadFromParty(const Party& party);

    bool depositGold(int member, qint64 amount);
    bool withdrawGold(int member, qint64 amount);
    bool partyPoolDeposit(int activeMember, qint64& deposited);

    bool depositItem(int member, int inventoryIndex);
    bool withdrawItem(int member, int vaultIndex);
    bool partyDepositItems(int activeMember, int& deposited);

    bool addItemToMember(int member, const HeldItem& item);
    bool removeItemFromMember(int member, int inventoryIndex, QString& reason);
    bool setMemberInventory(int member, const QList<HeldItem>& items);
    bool setMemberVaultInventory(int member, const QList<HeldItem>& items);
    bool setMemberGold(int member, qint64 amount);
    bool setMemberBankGold(int member, qint64 amount);
    bool changeBankGold(int member, qint64 delta);

    // Equipment-aware inventory operations. The predicates supply guild
    // membership and base stats from the live Party/Character; the ECS keeps
    // the inventory/equipped components authoritative after the call.
    bool equipMemberItem(int member, int inventoryIndex, QString& reason,
                         const GuildMemberFn& isGuildMember = {},
                         const EquipStatsFn& getStats = {});
    bool unequipMemberSlot(int member, int slotIndex, QString& reason);
    const QList<HeldItem>& equipped(int member) const;

    // Write this entity's economy fields back into the live Party projection.
    // Non-economy Character fields are left untouched.
    bool writeToParty(Party& party) const;

    bool earnGold(int member, qint64 amount);
    bool spendGold(int member, qint64 amount);

    qint64 gold(int member) const;
    qint64 bankGold(int member) const;
    const QList<HeldItem>& inventory(int member) const;
    const QList<HeldItem>& bankInventory(int member) const;

    QJsonObject toJson() const;
    bool loadFromJson(const QJsonObject& json);
    void reset();

public:
    EconomyEcs() = default;

private:
    EconomyEntityId entityForMember(int member) const;
    const InventoryComponent* inventoryComponent(int member) const;
    const VaultInventoryComponent* vaultComponent(int member) const;
    const EquipmentComponent* equipmentComponent(int member) const;

    QHash<EconomyEntityId, GoldComponent> m_gold;
    QHash<EconomyEntityId, VaultGoldComponent> m_vaultGold;
    QHash<EconomyEntityId, InventoryComponent> m_inventory;
    QHash<EconomyEntityId, EquipmentComponent> m_equipped;
    QHash<EconomyEntityId, VaultInventoryComponent> m_vaultInventory;
    QHash<EconomyEntityId, PartyMemberComponent> m_members;
    QHash<EconomyEntityId, VaultComponent> m_vaults;
    QHash<int, EconomyEntityId> m_memberEntities;
    EconomyEntityId m_nextEntityId = 1;
};

#endif // ECONOMY_ECS_H