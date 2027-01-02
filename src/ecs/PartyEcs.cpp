#include "PartyEcs.h"

#include "src/core/GameConstants.h"

PartyEcs& PartyEcs::instance()
{
    static PartyEcs ecs;
    return ecs;
}

CharacterEntityId PartyEcs::memberEntity(int index) const
{
    if (index < 0 || index >= m_roster.memberIds.size())
        return 0;
    return m_roster.memberIds.at(index);
}

int PartyEcs::partyIndexForEntity(CharacterEntityId entity) const
{
    for (int i = 0; i < m_roster.memberIds.size(); ++i) {
        if (m_roster.memberIds.at(i) == entity)
            return i;
    }
    return -1;
}

bool PartyEcs::setActive(int index)
{
    if (index < 0 || index >= m_roster.memberIds.size())
        return false;
    m_roster.activeIndex = index;
    return true;
}

bool PartyEcs::addMember(Party& party, const Character& character, bool makeActive)
{
    if (party.members.size() >= GameConstants::MAX_PARTY_SIZE)
        return false;
    // Fail closed if the roster projection is not aligned with the Party; the
    // caller must load/clear through PartyEcs before adding.
    if (m_roster.memberIds.size() != party.members.size())
        return false;

    const int index = party.members.size();
    party.members.append(character);
    if (!CharacterEcs::instance().ensureParty(party.members.size())) {
        party.members.removeLast();
        return false;
    }
    if (!CharacterEcs::instance().setPartyMember(party, index, character)) {
        party.members.removeLast();
        CharacterEcs::instance().removeMemberEntity(index);
        return false;
    }

    const CharacterEntityId id = CharacterEcs::instance().entityForPartyIndex(index);
    if (id == 0) {
        party.members.removeLast();
        CharacterEcs::instance().removeMemberEntity(index);
        return false;
    }

    m_roster.memberIds.append(id);
    if (makeActive || m_roster.activeIndex < 0)
        m_roster.activeIndex = m_roster.memberIds.size() - 1;
    return true;
}

bool PartyEcs::removeMember(Party& party, int index)
{
    if (index < 0 || index >= m_roster.memberIds.size())
        return false;
    if (m_roster.memberIds.size() != party.members.size())
        return false;

    const CharacterEntityId id = m_roster.memberIds.at(index);
    if (id == 0 || CharacterEcs::instance().entityForPartyIndex(index) != id)
        return false;

    const int oldActive = m_roster.activeIndex;
    party.members.removeAt(index);
    CharacterEcs::instance().removeMemberEntity(index);
    m_roster.memberIds.removeAt(index);

    if (oldActive == index) {
        int newActive = -1;
        for (int i = index; i < party.members.size(); ++i) {
            if (party.members.at(i).isAlive) {
                newActive = i;
                break;
            }
        }
        if (newActive < 0) {
            for (int i = index - 1; i >= 0; --i) {
                if (party.members.at(i).isAlive) {
                    newActive = i;
                    break;
                }
            }
        }
        if (newActive < 0 && !party.members.isEmpty())
            newActive = 0;
        m_roster.activeIndex = newActive;
    } else if (oldActive > index) {
        m_roster.activeIndex = oldActive - 1;
    }

    return true;
}

bool PartyEcs::seedFromParty(const Party& party, int activeIndex)
{
    reset();
    if (!CharacterEcs::instance().seedParty(party))
        return false;

    if (party.members.isEmpty()) {
        m_roster.activeIndex = -1;
        return true;
    }

    for (int index = 0; index < party.members.size(); ++index) {
        const CharacterEntityId id = CharacterEcs::instance().entityForPartyIndex(index);
        if (id == 0)
            return false;
        m_roster.memberIds.append(id);
    }

    m_roster.activeIndex = (activeIndex >= 0 && activeIndex < m_roster.memberIds.size())
                               ? activeIndex
                               : 0;
    return true;
}

void PartyEcs::reset()
{
    m_roster = PartyRosterComponent{};
}