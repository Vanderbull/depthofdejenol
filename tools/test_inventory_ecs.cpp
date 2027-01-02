#include "ecs/EconomyEcs.h"

#include <QCoreApplication>
#include <QDebug>
#include <QJsonObject>
#include <QString>

#include "items/ItemDatabase.h"

namespace {

HeldItem makeItem(const char* name, int16_t id, int16_t charges = 1)
{
    HeldItem item;
    item.name = name;
    item.M4E97 = id;
    item.M4ED4 = charges;
    item.identified = false;
    return item;
}

bool sameItem(const HeldItem& lhs, const HeldItem& rhs)
{
    return lhs.name == rhs.name && lhs.M4E97 == rhs.M4E97
        && lhs.M4ED4 == rhs.M4ED4 && lhs.identified == rhs.identified
        && lhs.M5467 == rhs.M5467;
}

bool sameItems(const QList<HeldItem>& lhs, const QList<HeldItem>& rhs)
{
    if (lhs.size() != rhs.size()) return false;
    for (int i = 0; i < lhs.size(); ++i)
        if (!sameItem(lhs[i], rhs[i])) return false;
    return true;
}

bool hasItem(const QList<HeldItem>& items, const char* name, int16_t id)
{
    for (const HeldItem& item : items)
        if (item.name == name && item.M4E97 == id) return true;
    return false;
}

int inventoryIndex(const EconomyEcs& economy, int member, const char* name, int16_t id)
{
    const QList<HeldItem>& items = economy.inventory(member);
    for (int i = 0; i < items.size(); ++i)
        if (items[i].name == name && items[i].M4E97 == id) return i;
    return -1;
}

int equippedIndex(const EconomyEcs& economy, int member, const char* name, int16_t id)
{
    const QList<HeldItem>& items = economy.equipped(member);
    for (int i = 0; i < items.size(); ++i)
        if (items[i].name == name && items[i].M4E97 == id) return i;
    return -1;
}

bool require(bool condition, const char* message)
{
    if (!condition) {
        qCritical().noquote() << "FAIL:" << message;
        return false;
    }
    return true;
}

bool requireEq(bool condition, const char* message)
{
    if (!condition) {
        qCritical().noquote() << "FAIL:" << message;
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    if (!ItemDatabase::instance().loadFromCsv("tools/itemconverter/data/MDATA3.csv")) {
        qCritical() << "FAIL: load MDATA3";
        return 1;
    }

    Party party;
    Character a;
    a.name = "Alice";
    a.strength = 20;
    a.intelligence = 20;
    a.wisdom = 20;
    a.constitution = 20;
    a.charisma = 20;
    a.dexterity = 20;
    a.gold = 100;
    a.M579B = 50;
    a.inventory = {
        makeItem("Iron Sword", 9),
        makeItem("Bronze Sword", 8),
        makeItem("Leather Armor", 49),
        makeItem("Wooden Shield", 164),
        makeItem("Backlash Sword", 10),
        makeItem("Thief Sword", 11),
        makeItem("Gnarled Hands", 1),
        makeItem("Studded Leather Armor", 52),
        makeItem("Potion of Intelligence", 172),
    };
    a.equipped = { makeItem("Thief's Cap", 319) }; // pre-equipped head item
    party.members = { a };

    EconomyEcs& economy = EconomyEcs::instance();
    auto resetScenario = [&]() {
        economy.reset();
        return economy.loadFromParty(party);
    };

    if (!resetScenario()) {
        qCritical() << "FAIL: loadFromParty";
        return 1;
    }
    if (!requireEq(economy.partySize() == 1, "party size"))
        return 1;
    if (!requireEq(economy.inventory(0).size() == 9, "inventory seed size"))
        return 1;
    if (!requireEq(economy.equipped(0).size() == 1, "equipped seed size"))
        return 1;
    if (!requireEq(hasItem(economy.equipped(0), "Thief's Cap", 319), "pre-equipped item seed"))
        return 1;

    QString reason;

    const auto guildAll = [](const QString&) { return true; };
    const auto guildNone = [](const QString&) { return false; };
    const auto statsHigh = []() {
        EquipStats stats{20, 20, 20, 20, 20, 20};
        return stats;
    };
    const auto statsLow = []() {
        EquipStats stats{0, 0, 0, 0, 0, 0};
        return stats;
    };

    // Stat rejection: Gnarled Hands requires Strength 10 / Dexterity 6.
    if (!requireEq(!economy.equipMemberItem(0, inventoryIndex(economy, 0, "Gnarled Hands", 1), reason, guildAll, statsLow),
                  "low-stat item was accepted"))
        return 1;
    if (!reason.contains("Requires"))
        qCritical().noquote() << "FAIL: stat rejection reason:" << reason;

    // Guild rejection: Bronze Sword requires a guild; callback false.
    if (!requireEq(!economy.equipMemberItem(0, inventoryIndex(economy, 0, "Bronze Sword", 8), reason, guildNone, statsHigh),
                  "guild-restricted item accepted without guild"))
        return 1;
    if (!reason.contains("guild"))
        qCritical().noquote() << "FAIL: guild rejection reason:" << reason;

    // Guild acceptance: Bronze Sword with a guild callback; should equip.
    if (!requireEq(economy.equipMemberItem(0, inventoryIndex(economy, 0, "Bronze Sword", 8), reason, guildAll, statsHigh),
                  "guild-approved sword not equipped"))
        return 1;
    if (!requireEq(hasItem(economy.equipped(0), "Bronze Sword", 8), "bronze sword in equipped"))
        return 1;
    if (!requireEq(!hasItem(economy.inventory(0), "Bronze Sword", 8), "bronze sword still in inventory"))
        return 1;

    // Non-equippable item rejection.
    if (!requireEq(!economy.equipMemberItem(0, inventoryIndex(economy, 0, "Potion of Intelligence", 172), reason, guildAll, statsHigh),
                  "non-equippable item accepted"))
        return 1;
    if (!reason.contains("cannot be equipped"))
        qCritical().noquote() << "FAIL: non-equippable reason:" << reason;

    // Slot occupied: Leather Armor (Body), then a second body item.
    if (!requireEq(economy.equipMemberItem(0, inventoryIndex(economy, 0, "Leather Armor", 49), reason, guildAll, statsHigh),
                  "leather armor not equipped"))
        return 1;
    if (!requireEq(!economy.equipMemberItem(0, inventoryIndex(economy, 0, "Studded Leather Armor", 52), reason, guildAll, statsHigh),
                  "second body item equipped over occupied slot"))
        return 1;

    // Two-handed: Backlash Sword needs both hands free; the equipped sword and
    // shield occupy the hands.
    if (!requireEq(economy.equipMemberItem(0, inventoryIndex(economy, 0, "Wooden Shield", 164), reason, guildAll, statsHigh),
                  "wooden shield not equipped"))
        return 1;
    if (!requireEq(!economy.equipMemberItem(0, inventoryIndex(economy, 0, "Backlash Sword", 10), reason, guildAll, statsHigh),
                  "two-handed weapon equipped with hands occupied"))
        return 1;

    // Invalid indices leave state unchanged.
    const auto inventoryBefore = economy.inventory(0);
    const auto equippedBefore = economy.equipped(0);
    if (!requireEq(!economy.equipMemberItem(0, 999, reason,
                                            [](const QString&) { return true; }),
                  "invalid inventory index accepted"))
        return 1;
    if (!requireEq(!economy.unequipMemberSlot(0, 999, reason),
                  "invalid equipped slot accepted"))
        return 1;
    if (!requireEq(sameItems(economy.inventory(0), inventoryBefore)
                   && sameItems(economy.equipped(0), equippedBefore),
                  "failed inventory operation mutated state"))
        return 1;

    // Cursed unequip rejection on a clean scenario.
    if (!resetScenario())
        return 1;
    if (!requireEq(economy.equipMemberItem(0, inventoryIndex(economy, 0, "Gnarled Hands", 1), reason, guildAll, statsHigh),
                  "cursed hands not equipped"))
        return 1;
    if (!requireEq(!economy.unequipMemberSlot(0, equippedIndex(economy, 0, "Gnarled Hands", 1), reason),
                  "cursed item unequipped"))
        return 1;

    // Projection parity: ECS -> Party -> ECS.
    if (!resetScenario())
        return 1;
    if (!requireEq(economy.equipMemberItem(0, inventoryIndex(economy, 0, "Bronze Sword", 8), reason, guildAll, statsHigh),
                  "projection setup sword not equipped"))
        return 1;
    Party projected = party;
    if (!requireEq(economy.writeToParty(projected), "writeToParty"))
        return 1;
    if (!requireEq(sameItems(projected.members[0].inventory, economy.inventory(0))
                   && sameItems(projected.members[0].equipped, economy.equipped(0)),
                  "Party projection mismatch"))
        return 1;
    economy.reset();
    if (!requireEq(economy.loadFromParty(projected), "reseed from Party"))
        return 1;
    if (!requireEq(sameItems(economy.inventory(0), projected.members[0].inventory)
                   && sameItems(economy.equipped(0), projected.members[0].equipped),
                  "reseed from Party lost inventory/equipped"))
        return 1;

    // JSON round-trip preserves equipment.
    const QJsonObject json = economy.toJson();
    economy.reset();
    if (!requireEq(economy.loadFromJson(json), "loadFromJson"))
        return 1;
    if (!requireEq(sameItems(economy.inventory(0), projected.members[0].inventory)
                   && sameItems(economy.equipped(0), projected.members[0].equipped),
                  "JSON round-trip lost inventory/equipped"))
        return 1;

    // Default Character::equipItem/unequipItem still use the shared helper.
    Character legacy;
    legacy.name = "Legacy";
    legacy.strength = legacy.intelligence = legacy.wisdom = 20;
    legacy.constitution = legacy.charisma = legacy.dexterity = 20;
    legacy.inventory = { makeItem("Leather Armor", 49) };
    legacy.equipped = {};
    legacy.joinGuild("Mage");
    QString legacyReason;
    if (!requireEq(legacy.equipItem(0, legacyReason), "Character::equipItem failed"))
        return 1;
    if (!requireEq(hasItem(legacy.equipped, "Leather Armor", 49), "Character equipped item"))
        return 1;
    if (!requireEq(legacy.unequipItem(0, legacyReason), "Character::unequipItem failed"))
        return 1;
    if (!requireEq(hasItem(legacy.inventory, "Leather Armor", 49), "Character unequipped item"))
        return 1;

    qInfo() << "PASS: inventory equipment ECS seed, stat/guild/slot/two-handed/"
               "cursed rejections, Party projection, JSON round-trip, and "
               "Character helper parity verified";
    return 0;
}