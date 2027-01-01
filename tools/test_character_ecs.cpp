#include "src/ecs/CharacterEcs.h"

#include <QJsonObject>
#include <QString>

#include <iostream>

namespace {

bool sameCore(const Character& a, const Character& b)
{
    return a.name == b.name
        && a.hp == b.hp && a.maxHp == b.maxHp
        && a.mana == b.mana && a.maxMana == b.maxMana
        && a.isAlive == b.isAlive
        && a.statusFlags == b.statusFlags
        && a.defending == b.defending
        && a.buffAttack == b.buffAttack && a.buffDefense == b.buffDefense
        && a.level == b.level && a.experience == b.experience
        && a.statPoints == b.statPoints && a.m_skillPoints == b.m_skillPoints;
}

bool check(bool ok, const char* what)
{
    if (!ok) {
        std::cerr << "FAIL: " << what << "\n";
        return false;
    }
    return true;
}

} // namespace

int main()
{
    Character a;
    a.name = "A";
    a.hp = 50; a.maxHp = 100;
    a.mana = 30; a.maxMana = 80;
    a.isAlive = true;
    a.statusFlags = 0;
    a.defending = false;
    a.buffAttack = 0; a.buffDefense = 0;
    a.level = 5; a.experience = 1234;
    a.statPoints = 7; a.m_skillPoints = 9;

    Character b;
    b.name = "B";
    b.hp = 20; b.maxHp = 200;
    b.mana = 0; b.maxMana = 120;
    b.isAlive = false;
    b.statusFlags = 0;
    b.defending = true;
    b.buffAttack = 2; b.buffDefense = 3;
    b.level = 9; b.experience = 987654321LL;
    b.statPoints = 11; b.m_skillPoints = 13;

    Character c;
    c.name = "C";
    c.hp = 77; c.maxHp = 77;
    c.mana = 64; c.maxMana = 64;
    c.isAlive = true;
    c.statusFlags = 0;
    c.defending = false;
    c.buffAttack = 0; c.buffDefense = 0;
    c.level = 3; c.experience = 42;
    c.statPoints = 0; c.m_skillPoints = 0;

    Party party;
    party.members.append(a);
    party.members.append(b);
    party.members.append(c);

    CharacterEcs& ecs = CharacterEcs::instance();
    ecs.reset();
    if (!check(ecs.seedFromParty(party), "seedFromParty")) return 1;
    if (!check(ecs.partySize() == 3, "partySize")) return 1;

    const CharacterEntityId id0 = ecs.entityForPartyIndex(0);
    const CharacterEntityId id1 = ecs.entityForPartyIndex(1);
    const CharacterEntityId id2 = ecs.entityForPartyIndex(2);
    if (!check(id0 != 0 && id1 != 0 && id2 != 0, "entity ids")) return 1;
    if (!check(ecs.partyIndexForEntity(id0) == 0 &&
               ecs.partyIndexForEntity(id1) == 1 &&
               ecs.partyIndexForEntity(id2) == 2, "party index/entity mapping")) return 1;

    if (!check(ecs.identity(id0)->name == "A" && ecs.identity(id0)->partyIndex == 0,
               "seed identity 0")) return 1;
    if (!check(ecs.health(id1)->hp == 20 && ecs.health(id1)->maxHp == 200 &&
               ecs.health(id1)->mana == 0 && ecs.health(id1)->maxMana == 120 &&
               !ecs.health(id1)->alive,
               "seed health 1")) return 1;
    if (!check(ecs.status(id1)->defending && ecs.status(id1)->buffAttack == 2 &&
               ecs.status(id1)->buffDefense == 3,
               "seed status 1")) return 1;
    if (!check(ecs.progression(id1)->level == 9 &&
               ecs.progression(id1)->experience == 987654321LL &&
               ecs.progression(id1)->statPoints == 11 &&
               ecs.progression(id1)->skillPoints == 13,
               "seed progression 1")) return 1;

    // Mutate only entity 1; entity 0/2 must stay isolated.
    ecs.health(id1)->hp = 123;
    ecs.health(id1)->maxHp = 200;
    ecs.health(id1)->mana = 45;
    ecs.health(id1)->maxMana = 100;
    ecs.health(id1)->alive = false;
    ecs.status(id1)->statusFlags = 0;
    ecs.status(id1)->defending = false;
    ecs.status(id1)->buffAttack = 4;
    ecs.status(id1)->buffDefense = 5;
    ecs.progression(id1)->level = 10;
    ecs.progression(id1)->experience = 111;
    ecs.progression(id1)->statPoints = 21;
    ecs.progression(id1)->skillPoints = 22;

    if (!check(ecs.health(id0)->hp == 50 && ecs.health(id0)->maxHp == 100,
               "isolation entity 0 health")) return 1;
    if (!check(ecs.health(id2)->hp == 77 && ecs.health(id2)->maxHp == 77,
               "isolation entity 2 health")) return 1;
    if (!check(ecs.progression(id0)->level == 5 && ecs.progression(id2)->level == 3,
               "isolation entity 0/2 progression")) return 1;

    Party changed = party;
    if (!check(ecs.applyToParty(changed), "applyToParty")) return 1;
    if (!check(changed.members[1].hp == 123 && changed.members[1].maxHp == 200 &&
               changed.members[1].mana == 45 && changed.members[1].maxMana == 100 &&
               !changed.members[1].isAlive,
               "apply member 1 health")) return 1;
    if (!check(changed.members[1].buffAttack == 4 && changed.members[1].buffDefense == 5 &&
               changed.members[1].level == 10 && changed.members[1].experience == 111 &&
               changed.members[1].statPoints == 21 && changed.members[1].m_skillPoints == 22,
               "apply member 1 status/progression")) return 1;
    if (!check(sameCore(changed.members[0], party.members[0]) &&
               sameCore(changed.members[2], party.members[2]),
               "apply isolation")) return 1;

    Party shortParty = party;
    shortParty.members.removeLast();
    if (!check(ecs.applyToParty(shortParty) == false, "apply should reject size mismatch")) return 1;

    const QJsonObject json = ecs.toJson();
    CharacterEcs& loaded = CharacterEcs::instance();
    loaded.reset();
    if (!check(loaded.loadFromJson(json), "ECS save/load")) return 1;
    if (!check(loaded.partySize() == 3 &&
               loaded.entityForPartyIndex(0) == id0 &&
               loaded.entityForPartyIndex(1) == id1 &&
               loaded.entityForPartyIndex(2) == id2,
               "ECS save/load ids")) return 1;
    if (!check(loaded.health(id1)->hp == 123 && loaded.health(id1)->maxHp == 200 &&
               loaded.health(id1)->mana == 45 && loaded.health(id1)->maxMana == 100 &&
               !loaded.health(id1)->alive,
               "ECS save/load health")) return 1;
    if (!check(loaded.progression(id1)->level == 10 &&
               loaded.progression(id1)->experience == 111 &&
               loaded.progression(id1)->statPoints == 21 &&
               loaded.progression(id1)->skillPoints == 22,
               "ECS save/load progression")) return 1;

    Party reloaded = party;
    if (!check(loaded.applyToParty(reloaded), "reloaded applyToParty")) return 1;
    if (!check(sameCore(reloaded.members[0], changed.members[0]) &&
               sameCore(reloaded.members[1], changed.members[1]) &&
               sameCore(reloaded.members[2], changed.members[2]),
               "ECS save/load apply parity")) return 1;

    // Authoritative bridge checks: ECS component writes mirror back into Party.
    if (!check(ecs.setPartyMember(party, 0, party.members[0]), "setPartyMember")) return 1;
    Character advanced = party.members[0];
    advanced.hp = 99;
    advanced.maxHp = 150;
    advanced.level = 12;
    advanced.experience = 555;
    advanced.statPoints = 31;
    advanced.m_skillPoints = 17;
    if (!check(ecs.setPartyMember(party, 0, advanced), "setPartyMember advanced")) return 1;
    if (!check(ecs.health(id0)->hp == 99 && ecs.health(id0)->maxHp == 150 &&
               ecs.progression(id0)->level == 12 &&
               ecs.progression(id0)->experience == 555 &&
               ecs.progression(id0)->statPoints == 31 &&
               ecs.progression(id0)->skillPoints == 17,
               "setPartyMember ECS")) return 1;
    if (!check(party.members[0].hp == 99 && party.members[0].maxHp == 150 &&
               party.members[0].level == 12 && party.members[0].experience == 555 &&
               party.members[0].statPoints == 31 && party.members[0].m_skillPoints == 17,
               "setPartyMember Party mirror")) return 1;

    if (!check(ecs.setPartyHealth(party, 1, 111, 222, 33, 44, false),
               "setPartyHealth")) return 1;
    if (!check(ecs.health(id1)->hp == 111 && ecs.health(id1)->maxHp == 222 &&
               ecs.health(id1)->mana == 33 && ecs.health(id1)->maxMana == 44 &&
               !ecs.health(id1)->alive && party.members[1].hp == 111,
               "setPartyHealth components/mirror")) return 1;

    if (!check(ecs.setPartyStatus(party, 2, GameConstants::Poisoned, true, 2, 3),
               "setPartyStatus")) return 1;
    if (!check(ecs.status(id2)->statusFlags == GameConstants::Poisoned &&
               ecs.status(id2)->defending && ecs.status(id2)->buffAttack == 2 &&
               ecs.status(id2)->buffDefense == 3 && party.members[2].statusFlags == GameConstants::Poisoned,
               "setPartyStatus components/mirror")) return 1;

    if (!check(ecs.setPartyProgression(party, 1, 7, 777, 8, 9), "setPartyProgression")) return 1;
    if (!check(ecs.progression(id1)->level == 7 && ecs.progression(id1)->experience == 777 &&
               ecs.progression(id1)->statPoints == 8 && ecs.progression(id1)->skillPoints == 9 &&
               party.members[1].level == 7 && party.members[1].experience == 777,
               "setPartyProgression components/mirror")) return 1;

    if (!check(ecs.setPartyName(party, 0, "A2"), "setPartyName")) return 1;
    if (!check(ecs.identity(id0)->name == "A2" && party.members[0].name == "A2",
               "setPartyName components/mirror")) return 1;

    std::cout << "PASS character ECS\n";
    return 0;
}