#ifndef PARTYLINKS_H
#define PARTYLINKS_H

#include <QList>
#include <QString>

#include "character.h" // Party/Character: the reference source, not copied

// Party/Character reference layer (docs/ECS.md stage 5). The Party aggregate
// stays the source of truth; this is a projection of its roster plus a resolver
// from combat participant fields (charIdx/isPlayer/isCompanion) to a party link.
// No Character data is copied; the facade holds index/name/alive only.
class PartyLinks {
public:
    struct Link {
        int characterIndex = -1;
        QString name;
        bool alive = true;

        bool operator==(const Link& o) const
        {
            return characterIndex == o.characterIndex && name == o.name && alive == o.alive;
        }
    };

    using Roster = QList<Link>;

    PartyLinks() = default;
    explicit PartyLinks(const Roster& roster) : m_roster(roster) {}

    const Roster& roster() const { return m_roster; }
    int size() const { return m_roster.size(); }

    // Roster slot for a party index; nullptr when removed/invalid.
    const Link* link(int characterIndex) const
    {
        if (characterIndex < 0 || characterIndex >= m_roster.size()) return nullptr;
        return &m_roster[characterIndex];
    }

    // Resolve a combat participant to a party member. Players use charIdx
    // (>= 0); companions/monsters/hostile allies have charIdx < 0 and are not
    // party members.
    bool resolve(int charIdx, bool isPlayer, bool isCompanion, Link& out) const
    {
        if (!isPlayer || isCompanion || charIdx < 0 || charIdx >= m_roster.size()) return false;
        out = m_roster[charIdx];
        return true;
    }

    // Rebuild the projection from the Party aggregate (the source of truth).
    void rebuild(const Party& party)
    {
        m_roster.clear();
        for (int i = 0; i < party.members.size(); ++i) {
            Link l;
            l.characterIndex = i;
            l.name = party.members[i].name;
            // Mirror the PartyManager's alive view: runtime HP/flag plus the
            // Dead status that updateMemberStatus toggles.
            l.alive = party.members[i].isAlive
                      && (party.members[i].statusFlags & StatusFlag::Dead) == 0;
            m_roster.append(l);
        }
    }

    // Roster mutations (projection edits/tests; the PartyManager rebuilds from
    // the Party at the seams so the two cannot drift).
    bool addMember(Link link)
    {
        link.characterIndex = m_roster.size();
        m_roster.append(link);
        return true;
    }

    bool removeMember(int characterIndex)
    {
        if (characterIndex < 0 || characterIndex >= m_roster.size()) return false;
        m_roster.removeAt(characterIndex);
        for (int i = characterIndex; i < m_roster.size(); ++i)
            m_roster[i].characterIndex = i;
        return true;
    }

    bool setAlive(int characterIndex, bool alive)
    {
        if (characterIndex < 0 || characterIndex >= m_roster.size()) return false;
        m_roster[characterIndex].alive = alive;
        return true;
    }

    bool operator==(const PartyLinks& o) const { return m_roster == o.m_roster; }

private:
    Roster m_roster;
};

#endif // PARTYLINKS_H