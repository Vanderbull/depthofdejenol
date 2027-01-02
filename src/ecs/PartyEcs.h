#ifndef PARTY_ECS_H
#define PARTY_ECS_H

#include <cstdint>
#include <QList>

#include "character.h"
#include "src/ecs/CharacterEcs.h"

// Party ECS: one party entity (this class) owning the roster/active index, with
// one Character entity per member owned by CharacterEcs. The Party aggregate is
// the full-character persistence/projection; CharacterEcs owns the modeled member
// core; PartyEcs owns membership/active and the stable member entity links.
using PartyEntityId = std::uint64_t;
constexpr PartyEntityId kPartyEntityId = 0;

struct PartyRosterComponent {
    QList<CharacterEntityId> memberIds;
    int activeIndex = -1; // index into memberIds/Party members, or -1 when empty
};

class PartyEcs {
public:
    static PartyEcs& instance();

    int partySize() const { return m_roster.memberIds.size(); }
    int activeIndex() const { return m_roster.activeIndex; }

    CharacterEntityId memberEntity(int index) const;
    int partyIndexForEntity(CharacterEntityId entity) const;

    bool setActive(int index);
    bool addMember(Party& party, const Character& character, bool makeActive = false);
    bool removeMember(Party& party, int index);
    bool seedFromParty(const Party& party, int activeIndex);

    void reset();

private:
    PartyRosterComponent m_roster;
};

#endif // PARTY_ECS_H