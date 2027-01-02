#include "src/partymanager/PartyManager.h"
#include "src/ecs/CharacterEcs.h"

#include <QCoreApplication>
#include <QString>
#include <QVariantMap>

#include <iostream>

namespace {

bool check(bool ok, const char* what)
{
    if (!ok) {
        std::cerr << "FAIL: " << what << "\n";
        return false;
    }
    return true;
}

bool partyMatchesEcs(PartyManager& pm, const char* label)
{
    Party& party = pm.currentParty();
    CharacterEcs& ecs = CharacterEcs::instance();
    if (!check(party.members.size() == ecs.partySize(), label)) return false;

    for (int i = 0; i < party.members.size(); ++i) {
        const CharacterEntityId id = ecs.entityForPartyIndex(i);
        if (id == 0 || !check(ecs.partyIndexForEntity(id) == i, "party index mapping")) return false;

        const Character& c = party.members[i];
        const CharacterIdentityComponent* identity = ecs.identity(id);
        const CharacterHealthComponent* health = ecs.health(id);
        const CharacterStatusComponent* status = ecs.status(id);
        const CharacterProgressionComponent* progression = ecs.progression(id);
        if (!identity || !health || !status || !progression) {
            std::cerr << "FAIL: missing component for member " << i << "\n";
            return false;
        }

        if (!check(identity->name == c.name && identity->partyIndex == i,
                   "identity mirror")) return false;
        if (!check(health->hp == c.hp && health->maxHp == c.maxHp &&
                   health->mana == c.mana && health->maxMana == c.maxMana &&
                   health->alive == c.isAlive, "health mirror")) return false;
        if (!check(status->statusFlags == c.statusFlags &&
                   status->defending == c.defending &&
                   status->buffAttack == c.buffAttack &&
                   status->buffDefense == c.buffDefense, "status mirror")) return false;
        if (!check(progression->level == c.level &&
                   progression->experience == c.experience &&
                   progression->statPoints == c.statPoints &&
                   progression->skillPoints == c.m_skillPoints,
                   "progression mirror")) return false;
    }
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    Character a;
    a.name = "Parity A";
    a.hp = 50; a.maxHp = 100;
    a.mana = 30; a.maxMana = 80;
    a.isAlive = true;
    a.statusFlags = 0;
    a.defending = false;
    a.buffAttack = 0; a.buffDefense = 0;
    a.level = 5; a.experience = 1234;
    a.statPoints = 7; a.m_skillPoints = 9;

    Character b;
    b.name = "Parity B";
    b.hp = 20; b.maxHp = 200;
    b.mana = 0; b.maxMana = 120;
    b.isAlive = false;
    b.statusFlags = 0;
    b.defending = true;
    b.buffAttack = 2; b.buffDefense = 3;
    b.level = 9; b.experience = 987654321LL;
    b.statPoints = 11; b.m_skillPoints = 13;

    Party party;
    party.members.append(a);
    party.members.append(b);

    PartyManager pm;
    pm.loadPartyFromMap(party.toMap());
    if (!partyMatchesEcs(pm, "initial Party/ECS parity")) return 1;

    // Level/XP path: PartyManager mutates the Party mirror, then the ECS bridge
    // must keep the runtime components and Party projection aligned.
    pm.addExperienceToCharacter(0, 12345);
    if (!partyMatchesEcs(pm, "post-XP Party/ECS parity")) return 1;
    if (!check(pm.currentParty().members[0].level > 5, "XP level-up applied")) return 1;

    // Status path: updateMemberStatus toggles Dead through the same bridge.
    pm.updateMemberStatus(1, false);
    if (!partyMatchesEcs(pm, "post-status Party/ECS parity")) return 1;
    if (!check(pm.currentParty().members[1].statusFlags & StatusFlag::Dead,
               "Dead status persisted in Party/ECS")) return 1;
    if (!check(pm.currentParty().members[1].status.testFlag(GameConstants::Dead),
               "legacy status mirror updated by low-level status write")) return 1;

    // Save/load: the Party map is the persistence snapshot; reloading must
    // seed the ECS from it and reproduce the same core state.
    const QVariantMap saved = pm.getPartyAsMap();
    PartyManager reloaded;
    reloaded.loadPartyFromMap(saved);
    if (!check(reloaded.currentParty().members.size() == 2,
               "reloaded party size")) return 1;
    if (!partyMatchesEcs(reloaded, "reloaded Party/ECS parity")) return 1;
    if (!check(reloaded.currentParty().members[0].level ==
               pm.currentParty().members[0].level &&
               reloaded.currentParty().members[1].statusFlags ==
                   pm.currentParty().members[1].statusFlags,
               "reloaded core parity")) return 1;

    std::cout << "PASS character ECS parity/save-load\n";
    return 0;
}