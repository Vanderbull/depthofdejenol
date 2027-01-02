#include "EconomyEcs.h"

#include "core/Logger.h"

#include <QJsonArray>
#include <QJsonValue>

namespace {

QJsonObject itemToJson(const HeldItem& item)
{
    QJsonObject out;
    out["id"] = static_cast<int>(item.M4E97);
    out["alignment"] = static_cast<int>(item.M4EA1);
    out["charges"] = static_cast<int>(item.M4ED4);
    out["equipped"] = static_cast<int>(item.M5467);
    out["M4EBF"] = static_cast<int>(item.M4EBF);
    out["M56DB"] = static_cast<int>(item.M56DB);
    out["M577E"] = static_cast<int>(item.M577E);
    out["M4EEE"] = static_cast<int>(item.M4EEE);
    out["M572A"] = static_cast<int>(item.M572A);
    out["identified"] = item.identified;
    out["name"] = item.name;
    return out;
}

HeldItem itemFromJson(const QJsonObject& obj)
{
    HeldItem item;
    item.M4E97 = static_cast<int16_t>(obj.value("id").toInt());
    item.M4EA1 = static_cast<int16_t>(obj.value("alignment").toInt());
    item.M4ED4 = static_cast<int16_t>(obj.value("charges").toInt());
    item.M5467 = static_cast<int16_t>(obj.value("equipped").toInt());
    item.M4EBF = static_cast<int16_t>(obj.value("M4EBF").toInt());
    item.M56DB = static_cast<int16_t>(obj.value("M56DB").toInt());
    item.M577E = static_cast<int16_t>(obj.value("M577E").toInt());
    item.M4EEE = static_cast<int16_t>(obj.value("M4EEE").toInt());
    item.M572A = static_cast<int16_t>(obj.value("M572A").toInt());
    item.identified = obj.contains("identified") ? obj.value("identified").toBool() : true;
    item.name = obj.value("name").toString();
    return item;
}

QJsonArray itemsToJson(const QList<HeldItem>& items)
{
    QJsonArray out;
    for (const HeldItem& item : items)
        out.append(itemToJson(item));
    return out;
}

QList<HeldItem> itemsFromJson(const QJsonArray& array)
{
    QList<HeldItem> out;
    for (const QJsonValue& value : array)
        out.append(itemFromJson(value.toObject()));
    return out;
}

} // namespace

namespace {
void logEcsOp(std::uint64_t entity, const QString& component, const QString& operation,
              const QString& detail, Logger::Level level = Logger::Level::Debug)
{
    Logger::instance().logEcs(entity, component,
                             QStringLiteral("%1: %2").arg(operation, detail),
                             level, QStringLiteral("EconomyEcs"));
}
} // namespace

EconomyEcs& EconomyEcs::instance()
{
    static EconomyEcs economy;
    return economy;
}

int EconomyEcs::partySize() const
{
    return m_memberEntities.size();
}

bool EconomyEcs::ensureParty(int count)
{
    if (count < 0)
        return false;
    if (count == 0) {
        reset();
        return true;
    }

    for (int index = 0; index < count; ++index) {
        if (m_memberEntities.contains(index))
            continue;
        const EconomyEntityId id = m_nextEntityId++;
        m_members.insert(id, PartyMemberComponent{index});
        m_vaults.insert(id, VaultComponent{index});
        m_gold.insert(id, GoldComponent{});
        m_vaultGold.insert(id, VaultGoldComponent{});
        m_inventory.insert(id, InventoryComponent{});
        m_equipped.insert(id, EquipmentComponent{});
        m_vaultInventory.insert(id, VaultInventoryComponent{});
        m_memberEntities.insert(index, id);
        logEcsOp(id, "PartyMember", "ensureParty",
                 QString("created member=%1 partySize=%2").arg(index).arg(m_memberEntities.size()));
    }
    return true;
}

bool EconomyEcs::loadFromParty(const Party& party)
{
    reset();
    if (!ensureParty(party.members.size()))
        return false;

    for (int index = 0; index < party.members.size(); ++index) {
        const Character& member = party.members.at(index);
        const EconomyEntityId id = entityForMember(index);
        if (id == 0)
            continue;

        m_gold[id].onHand = qMax<qint64>(0, member.gold);
        m_vaultGold[id].banked = qMax<int64_t>(0, member.M579B);
        m_inventory[id].items = member.inventory;
        m_equipped[id].items = member.equipped;
        m_vaultInventory[id].items = member.bankInventory;
        logEcsOp(id, "PartyMember", "loadFromParty",
                 QString("gold=%1 bank=%2 inventory=%3 vault=%4")
                     .arg(member.gold).arg(member.M579B)
                     .arg(member.inventory.size()).arg(member.bankInventory.size()));
    }
    Logger::instance().info(QStringLiteral("seeded Party members=%1").arg(party.members.size()),
                           QStringLiteral("EconomyEcs"));
    return true;
}

bool EconomyEcs::depositGold(int member, qint64 amount)
{
    if (amount <= 0) {
        logEcsOp(0, "Gold", "depositGold",
                 QString("member=%1 amount=%2 FAILED: non-positive amount").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "Gold", "depositGold",
                 QString("member=%1 amount=%2 FAILED: unknown member").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    if (amount > m_gold[id].onHand) {
        logEcsOp(id, "Gold", "depositGold",
                 QString("member=%1 amount=%2 FAILED: onHand=%3")
                     .arg(member).arg(amount).arg(m_gold[id].onHand),
                 Logger::Level::Warning);
        return false;
    }

    const qint64 beforeGold = m_gold[id].onHand;
    const qint64 beforeBank = m_vaultGold[id].banked;
    m_gold[id].onHand -= amount;
    m_vaultGold[id].banked += amount;
    logEcsOp(id, "Gold", "depositGold",
             QString("member=%1 amount=%2 onHand %3 -> %4 bank %5 -> %6")
                 .arg(member).arg(amount).arg(beforeGold).arg(m_gold[id].onHand)
                 .arg(beforeBank).arg(m_vaultGold[id].banked));
    return true;
}

bool EconomyEcs::withdrawGold(int member, qint64 amount)
{
    if (amount <= 0) {
        logEcsOp(0, "Gold", "withdrawGold",
                 QString("member=%1 amount=%2 FAILED: non-positive amount").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "Gold", "withdrawGold",
                 QString("member=%1 amount=%2 FAILED: unknown member").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    if (amount > m_vaultGold[id].banked) {
        logEcsOp(id, "Gold", "withdrawGold",
                 QString("member=%1 amount=%2 FAILED: banked=%3")
                     .arg(member).arg(amount).arg(m_vaultGold[id].banked),
                 Logger::Level::Warning);
        return false;
    }

    const qint64 beforeGold = m_gold[id].onHand;
    const qint64 beforeBank = m_vaultGold[id].banked;
    m_vaultGold[id].banked -= amount;
    m_gold[id].onHand += amount;
    logEcsOp(id, "Gold", "withdrawGold",
             QString("member=%1 amount=%2 onHand %3 -> %4 bank %5 -> %6")
                 .arg(member).arg(amount).arg(beforeGold).arg(m_gold[id].onHand)
                 .arg(beforeBank).arg(m_vaultGold[id].banked));
    return true;
}

bool EconomyEcs::partyPoolDeposit(int activeMember, qint64& deposited)
{
    deposited = 0;
    const EconomyEntityId active = entityForMember(activeMember);
    if (active == 0)
        return false;

    qint64 total = 0;
    for (int index = 0; index < partySize(); ++index) {
        const EconomyEntityId id = entityForMember(index);
        if (id == 0)
            continue;
        total += m_gold[id].onHand;
        m_gold[id].onHand = 0;
    }

    if (total <= 0) {
        logEcsOp(active, "Gold", "partyPoolDeposit",
                 QString("active=%1 FAILED: total on-hand gold=0").arg(activeMember),
                 Logger::Level::Warning);
        return false;
    }
    const qint64 beforeBank = m_vaultGold[active].banked;
    m_vaultGold[active].banked += total;
    deposited = total;
    logEcsOp(active, "Gold", "partyPoolDeposit",
             QString("active=%1 pooled=%2 bank %3 -> %4")
                 .arg(activeMember).arg(total).arg(beforeBank).arg(m_vaultGold[active].banked));
    return true;
}

bool EconomyEcs::depositItem(int member, int inventoryIndex)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0 || inventoryIndex < 0 ||
        inventoryIndex >= m_inventory[id].items.size()) {
        logEcsOp(id, "Inventory", "depositItem",
                 QString("member=%1 slot=%2 FAILED: invalid inventory slot")
                     .arg(member).arg(inventoryIndex),
                 Logger::Level::Warning);
        return false;
    }

    const QString name = m_inventory[id].items.at(inventoryIndex).name;
    const int beforeCount = m_inventory[id].items.size();
    m_vaultInventory[id].items.append(m_inventory[id].items.takeAt(inventoryIndex));
    logEcsOp(id, "Inventory", "depositItem",
             QString("member=%1 slot=%2 item='%3' inventory %4 -> %5 vault %6 -> %7")
                 .arg(member).arg(inventoryIndex).arg(name)
                 .arg(beforeCount).arg(m_inventory[id].items.size())
                 .arg(m_vaultInventory[id].items.size() - 1).arg(m_vaultInventory[id].items.size()));
    return true;
}

bool EconomyEcs::withdrawItem(int member, int vaultIndex)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0 || vaultIndex < 0 ||
        vaultIndex >= m_vaultInventory[id].items.size()) {
        logEcsOp(id, "VaultInventory", "withdrawItem",
                 QString("member=%1 slot=%2 FAILED: invalid vault slot")
                     .arg(member).arg(vaultIndex),
                 Logger::Level::Warning);
        return false;
    }

    const QString name = m_vaultInventory[id].items.at(vaultIndex).name;
    const int beforeVault = m_vaultInventory[id].items.size();
    m_inventory[id].items.append(m_vaultInventory[id].items.takeAt(vaultIndex));
    logEcsOp(id, "VaultInventory", "withdrawItem",
             QString("member=%1 slot=%2 item='%3' vault %4 -> %5 inventory %6 -> %7")
                 .arg(member).arg(vaultIndex).arg(name)
                 .arg(beforeVault).arg(m_vaultInventory[id].items.size())
                 .arg(m_inventory[id].items.size() - 1).arg(m_inventory[id].items.size()));
    return true;
}

bool EconomyEcs::addItemToMember(int member, const HeldItem& item)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "Inventory", "addItemToMember",
                 QString("member=%1 item='%2' FAILED: unknown member")
                     .arg(member).arg(item.name),
                 Logger::Level::Warning);
        return false;
    }
    const int before = m_inventory[id].items.size();
    m_inventory[id].items.append(item);
    logEcsOp(id, "Inventory", "addItemToMember",
             QString("member=%1 item='%2' id=%3 inventory %4 -> %5")
                 .arg(member).arg(item.name).arg(int(item.M4E97)).arg(before).arg(m_inventory[id].items.size()));
    return true;
}

bool EconomyEcs::removeItemFromMember(int member, int inventoryIndex, QString& reason)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0 || inventoryIndex < 0 || inventoryIndex >= m_inventory[id].items.size()) {
        reason = "Invalid inventory slot.";
        logEcsOp(id, "Inventory", "removeItemFromMember",
                 QString("member=%1 slot=%2 FAILED: invalid inventory slot")
                     .arg(member).arg(inventoryIndex),
                 Logger::Level::Warning);
        return false;
    }
    const QString name = m_inventory[id].items.at(inventoryIndex).name;
    const int before = m_inventory[id].items.size();
    m_inventory[id].items.removeAt(inventoryIndex);
    reason = QString("Removed %1.").arg(name);
    logEcsOp(id, "Inventory", "removeItemFromMember",
             QString("member=%1 slot=%2 item='%3' inventory %4 -> %5")
                 .arg(member).arg(inventoryIndex).arg(name)
                 .arg(before).arg(m_inventory[id].items.size()));
    return true;
}

bool EconomyEcs::setMemberInventory(int member, const QList<HeldItem>& items)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "Inventory", "setMemberInventory",
                 QString("member=%1 count=%2 FAILED: unknown member").arg(member).arg(items.size()),
                 Logger::Level::Warning);
        return false;
    }
    const int before = m_inventory[id].items.size();
    m_inventory[id].items = items;
    logEcsOp(id, "Inventory", "setMemberInventory",
             QString("member=%1 count %2 -> %3")
                 .arg(member).arg(before).arg(m_inventory[id].items.size()));
    return true;
}

bool EconomyEcs::setMemberVaultInventory(int member, const QList<HeldItem>& items)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "VaultInventory", "setMemberVaultInventory",
                 QString("member=%1 count=%2 FAILED: unknown member").arg(member).arg(items.size()),
                 Logger::Level::Warning);
        return false;
    }
    const int before = m_vaultInventory[id].items.size();
    m_vaultInventory[id].items = items;
    logEcsOp(id, "VaultInventory", "setMemberVaultInventory",
             QString("member=%1 count %2 -> %3")
                 .arg(member).arg(before).arg(m_vaultInventory[id].items.size()));
    return true;
}

bool EconomyEcs::setMemberGold(int member, qint64 amount)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "Gold", "setMemberGold",
                 QString("member=%1 amount=%2 FAILED: unknown member").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    const qint64 before = m_gold[id].onHand;
    m_gold[id].onHand = qMax<qint64>(0, amount);
    logEcsOp(id, "Gold", "setMemberGold",
             QString("member=%1 amount=%2 onHand %3 -> %4")
                 .arg(member).arg(amount).arg(before).arg(m_gold[id].onHand));
    return true;
}

bool EconomyEcs::setMemberBankGold(int member, qint64 amount)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "VaultGold", "setMemberBankGold",
                 QString("member=%1 amount=%2 FAILED: unknown member").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    const qint64 before = m_vaultGold[id].banked;
    m_vaultGold[id].banked = qMax<int64_t>(0, amount);
    logEcsOp(id, "VaultGold", "setMemberBankGold",
             QString("member=%1 amount=%2 banked %3 -> %4")
                 .arg(member).arg(amount).arg(before).arg(m_vaultGold[id].banked));
    return true;
}

bool EconomyEcs::changeBankGold(int member, qint64 delta)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "VaultGold", "changeBankGold",
                 QString("member=%1 delta=%2 FAILED: unknown member").arg(member).arg(delta),
                 Logger::Level::Warning);
        return false;
    }
    if (delta >= 0) {
        const qint64 before = m_vaultGold[id].banked;
        m_vaultGold[id].banked += delta;
        logEcsOp(id, "VaultGold", "changeBankGold",
                 QString("member=%1 delta=%2 banked %3 -> %4")
                     .arg(member).arg(delta).arg(before).arg(m_vaultGold[id].banked));
        return true;
    }
    const qint64 amount = -delta;
    if (amount > m_vaultGold[id].banked) {
        logEcsOp(id, "VaultGold", "changeBankGold",
                 QString("member=%1 delta=%2 FAILED: banked=%3")
                     .arg(member).arg(delta).arg(m_vaultGold[id].banked),
                 Logger::Level::Warning);
        return false;
    }
    const qint64 before = m_vaultGold[id].banked;
    m_vaultGold[id].banked -= amount;
    logEcsOp(id, "VaultGold", "changeBankGold",
             QString("member=%1 delta=%2 banked %3 -> %4")
                 .arg(member).arg(delta).arg(before).arg(m_vaultGold[id].banked));
    return true;
}

bool EconomyEcs::writeToParty(Party& party) const
{
    for (int index = 0; index < party.members.size(); ++index) {
        const EconomyEntityId id = entityForMember(index);
        if (id == 0)
            return false;
        Character& member = party.members[index];
        member.gold = m_gold.value(id).onHand;
        member.M579B = m_vaultGold.value(id).banked;
        member.inventory = m_inventory.value(id).items;
        member.equipped = m_equipped.value(id).items;
        member.bankInventory = m_vaultInventory.value(id).items;
    }
    Logger::instance().debug(QStringLiteral("projected Party members=%1").arg(party.members.size()),
                            QStringLiteral("EconomyEcs"));
    return true;
}

bool EconomyEcs::partyDepositItems(int activeMember, int& deposited)
{
    deposited = 0;
    const EconomyEntityId active = entityForMember(activeMember);
    if (active == 0)
        return false;

    for (int index = 0; index < partySize(); ++index) {
        const EconomyEntityId id = entityForMember(index);
        if (id == 0)
            continue;
        QList<HeldItem>& source = m_inventory[id].items;
        for (const HeldItem& item : source)
            m_vaultInventory[active].items.append(item);
        deposited += source.size();
        source.clear();
    }
    if (deposited > 0)
        logEcsOp(active, "Inventory", "partyDepositItems",
                 QString("active=%1 deposited=%2")
                     .arg(activeMember).arg(deposited));
    else
        logEcsOp(active, "Inventory", "partyDepositItems",
                 QString("active=%1 FAILED: no items").arg(activeMember),
                 Logger::Level::Warning);
    return deposited > 0;
}

bool EconomyEcs::earnGold(int member, qint64 amount)
{
    if (amount <= 0) {
        logEcsOp(0, "Gold", "earnGold",
                 QString("member=%1 amount=%2 FAILED: non-positive amount").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "Gold", "earnGold",
                 QString("member=%1 amount=%2 FAILED: unknown member").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    const qint64 before = m_gold[id].onHand;
    m_gold[id].onHand += amount;
    logEcsOp(id, "Gold", "earnGold",
             QString("member=%1 amount=%2 onHand %3 -> %4")
                 .arg(member).arg(amount).arg(before).arg(m_gold[id].onHand));
    return true;
}

bool EconomyEcs::spendGold(int member, qint64 amount)
{
    if (amount <= 0) {
        logEcsOp(0, "Gold", "spendGold",
                 QString("member=%1 amount=%2 FAILED: non-positive amount").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        logEcsOp(0, "Gold", "spendGold",
                 QString("member=%1 amount=%2 FAILED: unknown member").arg(member).arg(amount),
                 Logger::Level::Warning);
        return false;
    }
    if (amount > m_gold[id].onHand) {
        logEcsOp(id, "Gold", "spendGold",
                 QString("member=%1 amount=%2 FAILED: onHand=%3")
                     .arg(member).arg(amount).arg(m_gold[id].onHand),
                 Logger::Level::Warning);
        return false;
    }
    const qint64 before = m_gold[id].onHand;
    m_gold[id].onHand -= amount;
    logEcsOp(id, "Gold", "spendGold",
             QString("member=%1 amount=%2 onHand %3 -> %4")
                 .arg(member).arg(amount).arg(before).arg(m_gold[id].onHand));
    return true;
}

qint64 EconomyEcs::gold(int member) const
{
    const EconomyEntityId id = entityForMember(member);
    return id == 0 ? 0 : m_gold.value(id).onHand;
}

qint64 EconomyEcs::bankGold(int member) const
{
    const EconomyEntityId id = entityForMember(member);
    return id == 0 ? 0 : m_vaultGold.value(id).banked;
}

const QList<HeldItem>& EconomyEcs::inventory(int member) const
{
    static const QList<HeldItem> empty;
    const InventoryComponent* component = inventoryComponent(member);
    return component ? component->items : empty;
}

const QList<HeldItem>& EconomyEcs::bankInventory(int member) const
{
    static const QList<HeldItem> empty;
    const VaultInventoryComponent* component = vaultComponent(member);
    return component ? component->items : empty;
}

const QList<HeldItem>& EconomyEcs::equipped(int member) const
{
    static const QList<HeldItem> empty;
    const EquipmentComponent* component = equipmentComponent(member);
    return component ? component->items : empty;
}

bool EconomyEcs::equipMemberItem(int member, int inventoryIndex, QString& reason,
                                const GuildMemberFn& isGuildMember,
                                const EquipStatsFn& getStats)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        reason = QString("Unknown member %1").arg(member);
        logEcsOp(0, "Equipment", "equipMemberItem",
                 QString("member=%1 FAILED: unknown member").arg(member),
                 Logger::Level::Warning);
        return false;
    }

    const auto inventoryIt = m_inventory.find(id);
    const auto equippedIt = m_equipped.find(id);
    if (inventoryIt == m_inventory.cend() || equippedIt == m_equipped.cend()) {
        reason = "Inventory entity is missing.";
        logEcsOp(id, "Equipment", "equipMemberItem",
                 QString("member=%1 FAILED: missing components").arg(member),
                 Logger::Level::Warning);
        return false;
    }

    QList<HeldItem>& inventory = inventoryIt.value().items;
    QList<HeldItem>& equipped = equippedIt.value().items;
    const int beforeInventory = inventory.size();
    const int beforeEquipped = equipped.size();

    if (!equipInventoryItems(inventory, equipped, inventoryIndex, reason,
                            isGuildMember, getStats)) {
        logEcsOp(id, "Equipment", "equipMemberItem",
                 QString("member=%1 inventory=%2 FAILED: %3")
                     .arg(member).arg(inventoryIndex).arg(reason),
                 Logger::Level::Warning);
        return false;
    }

    logEcsOp(id, "Equipment", "equipMemberItem",
             QString("member=%1 inventory=%2 -> %3, equipped %4 -> %5")
                 .arg(member).arg(beforeInventory).arg(inventory.size())
                 .arg(beforeEquipped).arg(equipped.size()));
    return true;
}

bool EconomyEcs::unequipMemberSlot(int member, int slotIndex, QString& reason)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0) {
        reason = QString("Unknown member %1").arg(member);
        logEcsOp(0, "Equipment", "unequipMemberSlot",
                 QString("member=%1 FAILED: unknown member").arg(member),
                 Logger::Level::Warning);
        return false;
    }

    const auto equippedIt = m_equipped.find(id);
    const auto inventoryIt = m_inventory.find(id);
    if (equippedIt == m_equipped.cend() || inventoryIt == m_inventory.cend()) {
        reason = "Inventory entity is missing.";
        logEcsOp(id, "Equipment", "unequipMemberSlot",
                 QString("member=%1 FAILED: missing components").arg(member),
                 Logger::Level::Warning);
        return false;
    }

    QList<HeldItem>& equipped = equippedIt.value().items;
    QList<HeldItem>& inventory = inventoryIt.value().items;
    const int beforeEquipped = equipped.size();
    const int beforeInventory = inventory.size();

    if (!unequipInventoryItems(equipped, inventory, slotIndex, reason)) {
        logEcsOp(id, "Equipment", "unequipMemberSlot",
                 QString("member=%1 slot=%2 FAILED: %3")
                     .arg(member).arg(slotIndex).arg(reason),
                 Logger::Level::Warning);
        return false;
    }

    logEcsOp(id, "Equipment", "unequipMemberSlot",
             QString("member=%1 slot=%2 equipped %3 -> %4, inventory %5 -> %6")
                 .arg(member).arg(slotIndex).arg(beforeEquipped).arg(equipped.size())
                 .arg(beforeInventory).arg(inventory.size()));
    return true;
}

QJsonObject EconomyEcs::toJson() const
{
    QJsonArray members;
    const int size = partySize();
    for (int index = 0; index < size; ++index) {
        const EconomyEntityId id = entityForMember(index);
        if (id == 0)
            continue;

        QJsonObject out;
        out["index"] = index;
        out["entity"] = QString::number(id);
        out["onHand"] = m_gold.value(id).onHand;
        out["banked"] = static_cast<double>(m_vaultGold.value(id).banked);
        out["inventory"] = itemsToJson(m_inventory.value(id).items);
        out["equipped"] = itemsToJson(m_equipped.value(id).items);
        out["bankInventory"] = itemsToJson(m_vaultInventory.value(id).items);
        members.append(out);
    }

    QJsonObject root;
    root["version"] = 1;
    root["partySize"] = size;
    root["nextEntityId"] = QString::number(m_nextEntityId);
    root["members"] = members;
    return root;
}

bool EconomyEcs::loadFromJson(const QJsonObject& json)
{
    if (json.value("version").toInt() != 1)
        return false;
    const int size = json.value("partySize").toInt();
    if (size < 0)
        return false;

    reset();

    if (!json.value("members").isArray())
        return false;
    const QJsonArray members = json.value("members").toArray();
    for (const QJsonValue& value : members) {
        const QJsonObject in = value.toObject();
        const int index = in.value("index").toInt();
        if (index < 0 || index >= size)
            return false;

        bool ok = false;
        const qulonglong entity = in.value("entity").toString().toULongLong(&ok);
        if (!ok || entity == 0 || m_memberEntities.contains(index) || m_gold.contains(entity))
            return false;

        const EconomyEntityId id = entity;
        m_members.insert(id, PartyMemberComponent{index});
        m_vaults.insert(id, VaultComponent{index});
        m_gold.insert(id, GoldComponent{qMax<qint64>(0, in.value("onHand").toVariant().toLongLong())});
        m_vaultGold.insert(id, VaultGoldComponent{qMax<int64_t>(0, static_cast<qint64>(in.value("banked").toDouble()))});
        m_inventory.insert(id, InventoryComponent{itemsFromJson(in.value("inventory").toArray())});
        QList<HeldItem> equipped;
        if (in.value("equipped").isArray())
            equipped = itemsFromJson(in.value("equipped").toArray());
        m_equipped.insert(id, EquipmentComponent{equipped});
        m_vaultInventory.insert(id, VaultInventoryComponent{itemsFromJson(in.value("bankInventory").toArray())});
        m_memberEntities.insert(index, id);
        m_nextEntityId = qMax<EconomyEntityId>(m_nextEntityId, entity + 1);
    }

    if (!ensureParty(size))
        return false;

    bool nextOk = false;
    const qulonglong persistedNext = json.value("nextEntityId").toString().toULongLong(&nextOk);
    if (nextOk)
        m_nextEntityId = qMax<EconomyEntityId>(m_nextEntityId, persistedNext);
    Logger::instance().info(QStringLiteral("loaded ECS JSON entities=%1").arg(size),
                           QStringLiteral("EconomyEcs"));
    return true;
}

void EconomyEcs::reset()
{
    Logger::instance().info(QStringLiteral("reset entities=%1").arg(m_memberEntities.size()),
                           QStringLiteral("EconomyEcs"));
    m_gold.clear();
    m_vaultGold.clear();
    m_inventory.clear();
    m_equipped.clear();
    m_vaultInventory.clear();
    m_members.clear();
    m_vaults.clear();
    m_memberEntities.clear();
    m_nextEntityId = 1;
}

EconomyEntityId EconomyEcs::entityForMember(int member) const
{
    return m_memberEntities.value(member, 0);
}

const InventoryComponent* EconomyEcs::inventoryComponent(int member) const
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return nullptr;
    const auto it = m_inventory.constFind(id);
    return it == m_inventory.cend() ? nullptr : &it.value();
}

const VaultInventoryComponent* EconomyEcs::vaultComponent(int member) const
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return nullptr;
    const auto it = m_vaultInventory.constFind(id);
    return it == m_vaultInventory.cend() ? nullptr : &it.value();
}

const EquipmentComponent* EconomyEcs::equipmentComponent(int member) const
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return nullptr;
    const auto it = m_equipped.constFind(id);
    return it == m_equipped.cend() ? nullptr : &it.value();
}