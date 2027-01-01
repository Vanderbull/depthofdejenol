#include "EconomyEcs.h"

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
        m_vaultInventory.insert(id, VaultInventoryComponent{});
        m_memberEntities.insert(index, id);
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
        m_vaultInventory[id].items = member.bankInventory;
    }
    return true;
}

bool EconomyEcs::depositGold(int member, qint64 amount)
{
    if (amount <= 0)
        return false;
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    if (amount > m_gold[id].onHand)
        return false;

    m_gold[id].onHand -= amount;
    m_vaultGold[id].banked += amount;
    return true;
}

bool EconomyEcs::withdrawGold(int member, qint64 amount)
{
    if (amount <= 0)
        return false;
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    if (amount > m_vaultGold[id].banked)
        return false;

    m_vaultGold[id].banked -= amount;
    m_gold[id].onHand += amount;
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

    if (total <= 0)
        return false;
    m_vaultGold[active].banked += total;
    deposited = total;
    return true;
}

bool EconomyEcs::depositItem(int member, int inventoryIndex)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0 || inventoryIndex < 0 ||
        inventoryIndex >= m_inventory[id].items.size())
        return false;

    m_vaultInventory[id].items.append(m_inventory[id].items.takeAt(inventoryIndex));
    return true;
}

bool EconomyEcs::withdrawItem(int member, int vaultIndex)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0 || vaultIndex < 0 ||
        vaultIndex >= m_vaultInventory[id].items.size())
        return false;

    m_inventory[id].items.append(m_vaultInventory[id].items.takeAt(vaultIndex));
    return true;
}

bool EconomyEcs::addItemToMember(int member, const HeldItem& item)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    m_inventory[id].items.append(item);
    return true;
}

bool EconomyEcs::removeItemFromMember(int member, int inventoryIndex, QString& reason)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0 || inventoryIndex < 0 || inventoryIndex >= m_inventory[id].items.size()) {
        reason = "Invalid inventory slot.";
        return false;
    }
    const QString name = m_inventory[id].items.at(inventoryIndex).name;
    m_inventory[id].items.removeAt(inventoryIndex);
    reason = QString("Removed %1.").arg(name);
    return true;
}

bool EconomyEcs::setMemberInventory(int member, const QList<HeldItem>& items)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    m_inventory[id].items = items;
    return true;
}

bool EconomyEcs::setMemberVaultInventory(int member, const QList<HeldItem>& items)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    m_vaultInventory[id].items = items;
    return true;
}

bool EconomyEcs::setMemberGold(int member, qint64 amount)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    m_gold[id].onHand = qMax<qint64>(0, amount);
    return true;
}

bool EconomyEcs::setMemberBankGold(int member, qint64 amount)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    m_vaultGold[id].banked = qMax<int64_t>(0, amount);
    return true;
}

bool EconomyEcs::changeBankGold(int member, qint64 delta)
{
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    if (delta >= 0) {
        m_vaultGold[id].banked += delta;
        return true;
    }
    const qint64 amount = -delta;
    if (amount > m_vaultGold[id].banked)
        return false;
    m_vaultGold[id].banked -= amount;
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
        member.bankInventory = m_vaultInventory.value(id).items;
    }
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
    return deposited > 0;
}

bool EconomyEcs::earnGold(int member, qint64 amount)
{
    if (amount <= 0)
        return false;
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    m_gold[id].onHand += amount;
    return true;
}

bool EconomyEcs::spendGold(int member, qint64 amount)
{
    if (amount <= 0)
        return false;
    const EconomyEntityId id = entityForMember(member);
    if (id == 0)
        return false;
    if (amount > m_gold[id].onHand)
        return false;
    m_gold[id].onHand -= amount;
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
    return true;
}

void EconomyEcs::reset()
{
    m_gold.clear();
    m_vaultGold.clear();
    m_inventory.clear();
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