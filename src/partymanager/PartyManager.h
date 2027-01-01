#ifndef PARTYMANAGER_H
#define PARTYMANAGER_H

#include <QObject>
#include "character.h"
#include "src/combat/PartyLinks.h"
#include "src/ecs/CharacterEcs.h"

class PartyManager : public QObject {
    Q_OBJECT
public:
    explicit PartyManager(QObject *parent = nullptr);

    // Getters
    Party& currentParty() { return m_party; }
    const PartyLinks& partyLinks() const { return m_links; }
    Character& getMember(int index);
    bool isWholePartyDead() const;

    // Actions
    void addExperienceToParty(int totalXp);
    void addExperienceToCharacter(int index, int amount);
    void updateMemberStatus(int index, bool isAlive);

    // Level-up stat gains
    void applyLevelUpGains(Character& c);
    
    // Data conversion (for UI/Saving)
    QVariantMap getPartyAsMap() const { return m_party.toMap(); }
    void loadPartyFromMap(const QVariantMap &map) { m_party.loadFromMap(map); rebuildPartyLinks(); CharacterEcs::instance().seedParty(m_party); }

signals:
    void partyUpdated(); // Tell the UI to refresh
    void leveledUp(int memberIndex, int newLevel);

private:
    void rebuildPartyLinks();
    Party m_party;
    PartyLinks m_links;
};

#endif
