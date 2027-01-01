#include "ecs/EconomyEcs.h"

#include <QCoreApplication>
#include <QDebug>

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

bool sameInventory(const QList<HeldItem>& lhs, const QList<HeldItem>& rhs)
{
    if (lhs.size() != rhs.size())
        return false;
    for (int i = 0; i < lhs.size(); ++i) {
        if (lhs[i].name != rhs[i].name || lhs[i].M4E97 != rhs[i].M4E97
            || lhs[i].M4ED4 != rhs[i].M4ED4 || lhs[i].identified != rhs[i].identified)
            return false;
    }
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    Party party;
    Character a;
    a.name = "Alice";
    a.gold = 100;
    a.M579B = 50;
    a.inventory = {makeItem("Sword", 10), makeItem("Potion", 20, 3)};
    a.bankInventory = {makeItem("Shield", 30)};

    Character b;
    b.name = "Bob";
    b.gold = 7;
    b.M579B = 0;
    b.inventory = {makeItem("Helm", 40)};
    b.bankInventory = {};

    party.members = {a, b};

    EconomyEcs& economy = EconomyEcs::instance();
    economy.reset();
    if (!economy.loadFromParty(party)) {
        qCritical() << "FAIL: loadFromParty";
        return 1;
    }

    if (economy.partySize() != 2 || economy.gold(0) != 100 || economy.bankGold(0) != 50
        || economy.inventory(0).size() != 2 || economy.bankInventory(0).size() != 1
        || economy.gold(1) != 7 || economy.inventory(1).size() != 1) {
        qCritical() << "FAIL: seed";
        return 1;
    }

    if (!economy.depositGold(0, 30) || economy.gold(0) != 70 || economy.bankGold(0) != 80) {
        qCritical() << "FAIL: deposit gold";
        return 1;
    }
    if (!economy.withdrawGold(0, 20) || economy.gold(0) != 90 || economy.bankGold(0) != 60) {
        qCritical() << "FAIL: withdraw gold";
        return 1;
    }
    if (economy.withdrawGold(0, 1000000)) {
        qCritical() << "FAIL: over-withdraw accepted";
        return 1;
    }
    if (economy.gold(0) != 90 || economy.bankGold(0) != 60) {
        qCritical() << "FAIL: failed withdrawal mutated state";
        return 1;
    }

    if (!economy.depositItem(0, 0)) {
        qCritical() << "FAIL: deposit item";
        return 1;
    }
    if (economy.inventory(0).size() != 1 || economy.bankInventory(0).size() != 2) {
        qCritical() << "FAIL: deposit item state";
        return 1;
    }
    if (!economy.withdrawItem(0, 1)) {
        qCritical() << "FAIL: withdraw item";
        return 1;
    }
    if (economy.inventory(0).size() != 2 || economy.bankInventory(0).size() != 1) {
        qCritical() << "FAIL: withdraw item state";
        return 1;
    }

    qint64 deposited = 0;
    if (!economy.partyPoolDeposit(0, deposited) || deposited != 97
        || economy.gold(0) != 0 || economy.gold(1) != 0 || economy.bankGold(0) != 157) {
        qCritical() << "FAIL: party pool deposit" << deposited;
        return 1;
    }

    int itemDeposited = 0;
    if (!economy.partyDepositItems(0, itemDeposited) || itemDeposited != 3
        || economy.inventory(0).size() != 0 || economy.inventory(1).size() != 0
        || economy.bankInventory(0).size() != 4) {
        qCritical() << "FAIL: party deposit items" << itemDeposited;
        return 1;
    }

    if (!economy.earnGold(1, 100) || economy.gold(1) != 100) {
        qCritical() << "FAIL: earn gold";
        return 1;
    }
    if (!economy.spendGold(1, 30) || economy.gold(1) != 70) {
        qCritical() << "FAIL: spend gold";
        return 1;
    }
    if (economy.spendGold(1, 1000) || economy.gold(1) != 70) {
        qCritical() << "FAIL: over-spend accepted or mutated state";
        return 1;
    }

    if (economy.depositGold(0, 0) || economy.withdrawGold(0, -1)
        || economy.depositGold(99, 1) || economy.depositItem(0, 999)
        || economy.withdrawItem(0, 999)) {
        qCritical() << "FAIL: invalid operation accepted";
        return 1;
    }

    const QJsonObject json = economy.toJson();
    EconomyEcs loaded;
    if (!loaded.loadFromJson(json)) {
        qCritical() << "FAIL: loadFromJson";
        return 1;
    }
    if (loaded.partySize() != 2 || loaded.gold(0) != 0 || loaded.bankGold(0) != 157
        || loaded.gold(1) != 70 || loaded.inventory(0).size() != 0
        || loaded.bankInventory(0).size() != 4
        || !sameInventory(loaded.bankInventory(0), economy.bankInventory(0))) {
        qCritical() << "FAIL: save/load round-trip";
        return 1;
    }

    // Projection/write path: ECS -> Party -> ECS.
    Party projected = party;
    if (!economy.writeToParty(projected)) {
        qCritical() << "FAIL: writeToParty";
        return 1;
    }
    if (projected.members[0].gold != 0 || projected.members[0].M579B != 157
        || projected.members[0].inventory.size() != 0
        || projected.members[0].bankInventory.size() != 4
        || projected.members[1].gold != 70) {
        qCritical() << "FAIL: writeToParty state";
        return 1;
    }
    EconomyEcs projectedEcs;
    if (!projectedEcs.loadFromParty(projected)) {
        qCritical() << "FAIL: loadFromParty projection";
        return 1;
    }
    if (projectedEcs.gold(0) != 0 || projectedEcs.bankGold(0) != 157
        || projectedEcs.gold(1) != 70
        || !sameInventory(projectedEcs.bankInventory(0), economy.bankInventory(0))) {
        qCritical() << "FAIL: projection round-trip";
        return 1;
    }

    // ECS primitives used by the GSM/bank facade.
    EconomyEcs isolated;
    if (!isolated.loadFromParty(party)) {
        qCritical() << "FAIL: isolated seed";
        return 1;
    }
    if (!isolated.addItemToMember(0, makeItem("Scroll", 77, 2))
        || isolated.inventory(0).size() != 3) {
        qCritical() << "FAIL: addItemToMember";
        return 1;
    }
    QString reason;
    if (!isolated.removeItemFromMember(0, 2, reason)
        || isolated.inventory(0).size() != 2) {
        qCritical() << "FAIL: removeItemFromMember";
        return 1;
    }
    if (!isolated.setMemberInventory(0, {makeItem("Test", 88, 4)})
        || isolated.inventory(0).size() != 1
        || isolated.inventory(0)[0].name != "Test") {
        qCritical() << "FAIL: setMemberInventory";
        return 1;
    }
    if (!isolated.setMemberVaultInventory(0, {}) || !isolated.bankInventory(0).isEmpty()) {
        qCritical() << "FAIL: setMemberVaultInventory";
        return 1;
    }
    if (!isolated.setMemberGold(0, 42) || isolated.gold(0) != 42
        || !isolated.setMemberBankGold(0, 99) || isolated.bankGold(0) != 99
        || !isolated.changeBankGold(0, 5) || isolated.bankGold(0) != 104
        || isolated.changeBankGold(0, -1000)) {
        qCritical() << "FAIL: ECS gold/set primitives";
        return 1;
    }

    // 64-bit boundary: the bank withdrawal path must not truncate through int.
    const qint64 kBig = 5'000'000'000;
    const qint64 kSpend = 3'000'000'000;
    if (!isolated.setMemberBankGold(0, kBig) || isolated.gold(0) != 42
        || !isolated.changeBankGold(0, -kSpend) || isolated.bankGold(0) != kBig - kSpend
        || isolated.gold(0) != 42) {
        qCritical() << "FAIL: 64-bit vault debit";
        return 1;
    }
    if (!isolated.earnGold(0, kSpend) || isolated.gold(0) != 42 + kSpend) {
        qCritical() << "FAIL: 64-bit vault credit";
        return 1;
    }
    if (!isolated.setMemberBankGold(0, kBig) || !isolated.setMemberGold(0, 42)
        || !isolated.withdrawGold(0, kSpend)
        || isolated.gold(0) != 42 + kSpend
        || isolated.bankGold(0) != kBig - kSpend) {
        qCritical() << "FAIL: 64-bit ECS gold withdrawal";
        return 1;
    }
    Party hugeParty = party;
    if (!isolated.writeToParty(hugeParty)
        || hugeParty.members[0].gold != 42 + kSpend
        || hugeParty.members[0].M579B != kBig - kSpend) {
        qCritical() << "FAIL: 64-bit Party projection";
        return 1;
    }

    qInfo().nospace() << "PASS: economy ECS 64-bit gold/vault, item transfers, party pool/deposit, save/load, projection, and primitives verified";
    return 0;
}