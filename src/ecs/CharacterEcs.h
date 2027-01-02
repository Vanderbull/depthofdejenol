#ifndef CHARACTER_ECS_H
#define CHARACTER_ECS_H

#include <QHash>
#include <QJsonObject>
#include <QString>
#include <cstdint>

#include "character.h"

using CharacterEntityId = std::uint64_t;

struct CharacterIdentityComponent {
    int partyIndex = -1;
    QString name;
};

struct CharacterHealthComponent {
    int hp = 0;
    int maxHp = 0;
    int mana = 0;
    int maxMana = 0;
    bool alive = true;
};

struct CharacterStatusComponent {
    std::uint32_t statusFlags = 0;
    bool defending = false;
    int buffAttack = 0;
    int buffDefense = 0;
};

struct CharacterProgressionComponent {
    int level = 1;
    int64_t experience = 0;
    int statPoints = 0;
    int skillPoints = 0;
};

// Additive character ECS: one entity per party member with separate identity,
// health/status, and progression components. The Party/Character aggregate
// remains the save/progression source of truth; this core is seeded and probed
// without rewiring the default UI/driver/save path yet.
class CharacterEcs {
public:
    static CharacterEcs& instance();

    int partySize() const;
    bool ensureParty(int count);

    // One-way seed from the Party aggregate for migration/probe setup. The
    // default path still reads/writes Party directly.
    bool seedFromParty(const Party& party);

    // Write the runtime components back into a Party snapshot. Intended for
    // the probe/wiring slice; not called by the default game path yet.
    bool applyToParty(Party& party) const;

    CharacterEntityId entityForPartyIndex(int index) const;
    int partyIndexForEntity(CharacterEntityId entity) const;

    CharacterIdentityComponent* identity(CharacterEntityId entity);
    const CharacterIdentityComponent* identity(CharacterEntityId entity) const;
    CharacterHealthComponent* health(CharacterEntityId entity);
    const CharacterHealthComponent* health(CharacterEntityId entity) const;
    CharacterStatusComponent* status(CharacterEntityId entity);
    const CharacterStatusComponent* status(CharacterEntityId entity) const;
    CharacterProgressionComponent* progression(CharacterEntityId entity);
    const CharacterProgressionComponent* progression(CharacterEntityId entity) const;

    // Authoritative runtime bridges: write a component, mirror it back into the
    // Party snapshot, and return false on a size/entity mismatch.
    bool setPartyMember(Party& party, int index, const Character& c);
    bool setPartyHealth(Party& party, int index, int hp, int maxHp, int mana, int maxMana, bool alive);
    bool setPartyStatus(Party& party, int index, std::uint32_t statusFlags, bool defending,
                       int buffAttack, int buffDefense);
    bool setPartyProgression(Party& party, int index, int level, int64_t experience,
                            int statPoints, int skillPoints);
    bool setPartyName(Party& party, int index, const QString& name);
    bool removeMemberEntity(int index);
    bool seedParty(const Party& party);
    bool syncParty(Party& party);

    QJsonObject toJson() const;
    bool loadFromJson(const QJsonObject& json);
    void reset();

private:
    QHash<int, CharacterEntityId> m_memberEntities;
    QHash<CharacterEntityId, CharacterIdentityComponent> m_identities;
    QHash<CharacterEntityId, CharacterHealthComponent> m_health;
    QHash<CharacterEntityId, CharacterStatusComponent> m_status;
    QHash<CharacterEntityId, CharacterProgressionComponent> m_progression;
    CharacterEntityId m_nextEntityId = 1;
};

#endif // CHARACTER_ECS_H