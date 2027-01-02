#ifndef PARTYMANAGER_H
#define PARTYMANAGER_H

#include <QObject>
#include "character.h"
#include "src/ecs/CharacterEcs.h"
#include "src/ecs/PartyEcs.h"

class PartyManager : public QObject {
    Q_OBJECT
public:
    explicit PartyManager(QObject *parent = nullptr);

    // Getters
    Party& currentParty() { return m_party; }
    Character& getMember(int index);
    bool isWholePartyDead() const;

    // Party-level ECS roster/active systems. The Party aggregate remains the
    // full-character persistence/projection; PartyEcs owns membership/active.
    bool addMember(const Character& character, bool makeActive = false);
    bool removeMember(int index);
    bool setActiveCharacter(int index);
    int activeIndex() const { return PartyEcs::instance().activeIndex(); }
    void clearParty();

    // Actions
    void addExperienceToParty(int totalXp);
    void addExperienceToCharacter(int index, int amount);
    void updateMemberStatus(int index, bool isAlive);

    // Level-up stat gains
    void applyLevelUpGains(Character& c);
    
    // Data conversion (for UI/Saving)
    QVariantMap getPartyAsMap() const { return m_party.toMap(); }
    bool loadPartyFromMap(const QVariantMap &map, int activeIndex = 0);

signals:
    void partyUpdated(); // Tell the UI to refresh
    void leveledUp(int memberIndex, int newLevel);

private:
    Party m_party;
};

#endif
