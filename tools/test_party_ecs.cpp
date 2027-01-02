#include <QCoreApplication>
#include <QDebug>

#include "src/partymanager/PartyManager.h"
#include "src/ecs/CharacterEcs.h"
#include "src/ecs/PartyEcs.h"

static int failures = 0;

static bool check(bool ok, const char* label)
{
    if (ok) {
        qDebug().noquote() << "PASS:" << label;
    } else {
        ++failures;
        qCritical().noquote() << "FAIL:" << label;
    }
    return ok;
}

static Character makeCharacter(const QString& name, int level, int hp, bool alive)
{
    Character c;
    c.name = name;
    c.level = level;
    c.experience = 0;
    c.hp = hp;
    c.maxHp = hp;
    c.mana = 10;
    c.maxMana = 10;
    c.isAlive = alive;
    c.status = GameConstants::Normal;
    c.statusFlags = 0;
    c.defending = false;
    return c;
}

static bool partyParity(const Party& p)
{
    for (int i = 0; i < p.members.size(); ++i) {
        const Character& c = p.members.at(i);
        const CharacterEntityId id = CharacterEcs::instance().entityForPartyIndex(i);
        if (id == 0)
            return false;
        const CharacterIdentityComponent* ident = CharacterEcs::instance().identity(id);
        const CharacterHealthComponent* health = CharacterEcs::instance().health(id);
        const CharacterStatusComponent* status = CharacterEcs::instance().status(id);
        const CharacterProgressionComponent* progression = CharacterEcs::instance().progression(id);
        if (!ident || ident->name != c.name)
            return false;
        if (!health || health->hp != c.hp || health->maxHp != c.maxHp ||
            health->mana != c.mana || health->maxMana != c.maxMana ||
            health->alive != c.isAlive)
            return false;
        if (!status || status->statusFlags != c.statusFlags)
            return false;
        if (!progression || progression->level != c.level || progression->experience != c.experience)
            return false;
    }
    return true;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    Party p;
    p.members << makeCharacter("A", 1, 20, true)
              << makeCharacter("B", 2, 30, true)
              << makeCharacter("C", 3, 40, true);

    PartyManager pm;
    if (!pm.loadPartyFromMap(p.toMap(), 1)) {
        qCritical() << "FAIL: initial load";
        return 1;
    }

    check(pm.currentParty().members.size() == 3, "initial party size 3");
    check(PartyEcs::instance().partySize() == 3, "initial PartyEcs size 3");
    check(pm.activeIndex() == 1 && PartyEcs::instance().activeIndex() == 1, "initial active index 1");
    check(partyParity(pm.currentParty()), "initial Party/CharacterEcs parity");
    for (int i = 0; i < 3; ++i)
        check(PartyEcs::instance().memberEntity(i) == CharacterEcs::instance().entityForPartyIndex(i),
              QString("member entity link %1").arg(i).toUtf8().constData());

    Character d = makeCharacter("D", 4, 50, true);
    check(pm.addMember(d, false), "add fourth member");
    check(pm.currentParty().members.size() == 4, "party size 4 after add");
    check(pm.activeIndex() == 1, "active stays 1 when not made active");
    check(PartyEcs::instance().activeIndex() == 1, "PartyEcs active stays 1");
    check(partyParity(pm.currentParty()), "parity after add");
    check(PartyEcs::instance().partySize() == 4, "PartyEcs size 4 after add");

    Character e = makeCharacter("E", 5, 60, true);
    check(!pm.addMember(e, false), "fifth add rejected at cap");
    check(pm.currentParty().members.size() == 4 && pm.activeIndex() == 1, "cap leaves state unchanged");

    check(pm.removeMember(0), "remove non-active index 0");
    check(pm.currentParty().members.size() == 3, "party size 3 after remove");
    check(pm.activeIndex() == 0, "active shifts to 0 after earlier removal");
    check(partyParity(pm.currentParty()), "parity after remove");
    check(pm.setActiveCharacter(2), "set active 2");
    check(pm.activeIndex() == 2 && PartyEcs::instance().activeIndex() == 2, "PartyEcs active 2");
    check(pm.removeMember(0), "remove non-active index 0 (party was [B,C,D], active D)");
    check(pm.currentParty().members.size() == 2, "party size 2 after remove");
    check(pm.activeIndex() == 1, "active shifts from 2 to 1 after earlier removal");
    check(partyParity(pm.currentParty()), "parity after remove with active shift");

    check(pm.removeMember(1), "remove active index 1");
    check(pm.currentParty().members.size() == 1, "party size 1 after active remove");
    check(pm.activeIndex() == 0, "active falls back to remaining member");
    check(partyParity(pm.currentParty()), "parity after active remove");

    check(pm.removeMember(0), "remove active last member");
    check(pm.currentParty().members.isEmpty(), "party empty after last remove");
    check(pm.activeIndex() == -1 && PartyEcs::instance().activeIndex() == -1, "active -1 when empty");

    Character f = makeCharacter("F", 6, 70, true);
    check(pm.addMember(f, false), "add member to empty party");
    check(pm.currentParty().members.size() == 1 && pm.activeIndex() == 0,
          "new member is active in empty party");
    check(partyParity(pm.currentParty()), "parity after empty-party add");

    QVariantMap saved = pm.getPartyAsMap();
    PartyManager reloaded;
    if (!reloaded.loadPartyFromMap(saved, 0)) {
        qCritical() << "FAIL: reload";
        return 1;
    }
    check(reloaded.currentParty().members.size() == 1, "reload size 1");
    check(reloaded.activeIndex() == 0 && PartyEcs::instance().activeIndex() == 0,
          "reload active 0");
    check(partyParity(reloaded.currentParty()), "parity after reload");
    check(PartyEcs::instance().memberEntity(0) == CharacterEcs::instance().entityForPartyIndex(0),
          "reload entity link");

    if (!failures) {
        qDebug().noquote() << "PASS: PartyEcs membership/active/parity/save-load probe";
        return 0;
    }
    qCritical().noquote() << "FAIL:" << failures << "check(s)";
    return 1;
}