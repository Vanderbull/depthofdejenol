#include "CharacterEcs.h"

#include "core/Logger.h"

#include <QJsonArray>
#include <QJsonValue>

namespace {
void logEcsOp(CharacterEntityId entity, const QString& component, const QString& operation,
              const QString& detail)
{
    Logger::instance().logEcs(entity, component,
                             QStringLiteral("%1: %2").arg(operation, detail),
                             Logger::Level::Debug, QStringLiteral("CharacterEcs"));
}
} // namespace

CharacterEcs& CharacterEcs::instance()
{
    static CharacterEcs ecs;
    return ecs;
}

int CharacterEcs::partySize() const
{
    return m_memberEntities.size();
}

bool CharacterEcs::ensureParty(int count)
{
    if (count < 0)
        return false;
    if (count == 0) {
        reset();
        return true;
    }

    for (int index = 0; index < count; ++index) {
        if (m_memberEntities.contains(index))
            continue;
        const CharacterEntityId id = m_nextEntityId++;
        m_memberEntities.insert(index, id);
        m_identities.insert(id, CharacterIdentityComponent{index, QString()});
        m_health.insert(id, CharacterHealthComponent{});
        m_status.insert(id, CharacterStatusComponent{});
        m_progression.insert(id, CharacterProgressionComponent{});
        logEcsOp(id, "CharacterIdentity", "ensureParty",
                 QString("created member=%1 partySize=%2").arg(index).arg(m_memberEntities.size()));
    }
    return true;
}

bool CharacterEcs::seedFromParty(const Party& party)
{
    reset();
    if (!ensureParty(party.members.size()))
        return false;

    for (int index = 0; index < party.members.size(); ++index) {
        const Character& member = party.members.at(index);
        const CharacterEntityId id = m_memberEntities.value(index, 0);
        if (id == 0)
            continue;

        m_identities[id] = CharacterIdentityComponent{index, member.name};
        m_health[id] = CharacterHealthComponent{
            member.hp, member.maxHp, member.mana, member.maxMana, member.isAlive
        };
        m_status[id] = CharacterStatusComponent{
            static_cast<std::uint32_t>(member.statusFlags), member.defending,
            member.buffAttack, member.buffDefense
        };
        m_progression[id] = CharacterProgressionComponent{
            member.level, member.experience, member.statPoints, member.m_skillPoints
        };
        logEcsOp(id, "CharacterIdentity", "seedFromParty",
                 QString("name=%1 level=%2 hp=%3/%4")
                     .arg(member.name)
                     .arg(member.level)
                     .arg(member.hp)
                     .arg(member.maxHp));
    }
    return true;
}

bool CharacterEcs::applyToParty(Party& party) const
{
    if (party.members.size() != m_memberEntities.size())
        return false;

    for (int index = 0; index < party.members.size(); ++index) {
        const CharacterEntityId id = m_memberEntities.value(index, 0);
        if (id == 0)
            return false;

        const auto identityIt = m_identities.constFind(id);
        const auto healthIt = m_health.constFind(id);
        const auto statusIt = m_status.constFind(id);
        const auto progressionIt = m_progression.constFind(id);
        if (identityIt == m_identities.cend() || healthIt == m_health.cend() ||
            statusIt == m_status.cend() || progressionIt == m_progression.cend())
            return false;

        Character& member = party.members[index];
        member.name = identityIt->name;
        member.hp = healthIt->hp;
        member.maxHp = healthIt->maxHp;
        member.mana = healthIt->mana;
        member.maxMana = healthIt->maxMana;
        member.isAlive = healthIt->alive;
        member.statusFlags = static_cast<uint>(statusIt->statusFlags);
        member.defending = statusIt->defending;
        member.buffAttack = statusIt->buffAttack;
        member.buffDefense = statusIt->buffDefense;
        member.level = progressionIt->level;
        member.experience = progressionIt->experience;
        member.statPoints = progressionIt->statPoints;
        member.m_skillPoints = progressionIt->skillPoints;
    }
    return true;
}

bool CharacterEcs::setPartyMember(Party& party, int index, const Character& c)
{
    if (party.members.size() != m_memberEntities.size() || index < 0 ||
        index >= party.members.size())
        return false;
    const CharacterEntityId id = m_memberEntities.value(index, 0);
    if (id == 0)
        return false;

    m_identities[id] = CharacterIdentityComponent{index, c.name};
    m_health[id] = CharacterHealthComponent{
        c.hp, c.maxHp, c.mana, c.maxMana, c.isAlive
    };
    m_status[id] = CharacterStatusComponent{
        static_cast<std::uint32_t>(c.statusFlags), c.defending,
        c.buffAttack, c.buffDefense
    };
    m_progression[id] = CharacterProgressionComponent{
        c.level, c.experience, c.statPoints, c.m_skillPoints
    };
    return applyToParty(party);
}

bool CharacterEcs::setPartyHealth(Party& party, int index, int hp, int maxHp, int mana,
                                 int maxMana, bool alive)
{
    if (party.members.size() != m_memberEntities.size() || index < 0 ||
        index >= party.members.size())
        return false;
    const CharacterEntityId id = m_memberEntities.value(index, 0);
    if (id == 0)
        return false;
    m_health[id] = CharacterHealthComponent{hp, maxHp, mana, maxMana, alive};
    return applyToParty(party);
}

bool CharacterEcs::setPartyStatus(Party& party, int index, std::uint32_t statusFlags,
                                 bool defending, int buffAttack, int buffDefense)
{
    if (party.members.size() != m_memberEntities.size() || index < 0 ||
        index >= party.members.size())
        return false;
    const CharacterEntityId id = m_memberEntities.value(index, 0);
    if (id == 0)
        return false;
    m_status[id] = CharacterStatusComponent{statusFlags, defending, buffAttack, buffDefense};
    return applyToParty(party);
}

bool CharacterEcs::setPartyProgression(Party& party, int index, int level, int64_t experience,
                                      int statPoints, int skillPoints)
{
    if (party.members.size() != m_memberEntities.size() || index < 0 ||
        index >= party.members.size())
        return false;
    const CharacterEntityId id = m_memberEntities.value(index, 0);
    if (id == 0)
        return false;
    m_progression[id] = CharacterProgressionComponent{
        level, experience, statPoints, skillPoints
    };
    return applyToParty(party);
}

bool CharacterEcs::setPartyName(Party& party, int index, const QString& name)
{
    if (party.members.size() != m_memberEntities.size() || index < 0 ||
        index >= party.members.size())
        return false;
    const CharacterEntityId id = m_memberEntities.value(index, 0);
    if (id == 0)
        return false;
    m_identities[id] = CharacterIdentityComponent{index, name};
    return applyToParty(party);
}

bool CharacterEcs::removeMemberEntity(int index)
{
    if (index < 0 || index >= m_memberEntities.size())
        return false;
    const CharacterEntityId id = m_memberEntities.value(index, 0);
    if (id == 0)
        return false;

    // Reindex the party-index map in index order; entity IDs and
    // per-entity components are stable, so removed entities are not reused.
    QHash<int, CharacterEntityId> remapped;
    for (int oldIndex = 0; oldIndex < m_memberEntities.size(); ++oldIndex) {
        const CharacterEntityId id = m_memberEntities.value(oldIndex, 0);
        if (id == 0)
            continue;
        const int newIndex = oldIndex > index ? oldIndex - 1 : oldIndex;
        remapped.insert(newIndex, id);
    }
    m_memberEntities = remapped;
    m_identities.remove(id);
    m_health.remove(id);
    m_status.remove(id);
    m_progression.remove(id);
    return true;
}

bool CharacterEcs::seedParty(const Party& party) { return seedFromParty(party); }
bool CharacterEcs::syncParty(Party& party) { return applyToParty(party); }

CharacterEntityId CharacterEcs::entityForPartyIndex(int index) const
{
    return m_memberEntities.value(index, 0);
}

int CharacterEcs::partyIndexForEntity(CharacterEntityId entity) const
{
    for (auto it = m_memberEntities.cbegin(); it != m_memberEntities.cend(); ++it) {
        if (it.value() == entity)
            return it.key();
    }
    return -1;
}

CharacterIdentityComponent* CharacterEcs::identity(CharacterEntityId entity)
{
    return m_identities.contains(entity) ? &m_identities[entity] : nullptr;
}

const CharacterIdentityComponent* CharacterEcs::identity(CharacterEntityId entity) const
{
    const auto it = m_identities.constFind(entity);
    return it != m_identities.cend() ? &it.value() : nullptr;
}

CharacterHealthComponent* CharacterEcs::health(CharacterEntityId entity)
{
    return m_health.contains(entity) ? &m_health[entity] : nullptr;
}

const CharacterHealthComponent* CharacterEcs::health(CharacterEntityId entity) const
{
    const auto it = m_health.constFind(entity);
    return it != m_health.cend() ? &it.value() : nullptr;
}

CharacterStatusComponent* CharacterEcs::status(CharacterEntityId entity)
{
    return m_status.contains(entity) ? &m_status[entity] : nullptr;
}

const CharacterStatusComponent* CharacterEcs::status(CharacterEntityId entity) const
{
    const auto it = m_status.constFind(entity);
    return it != m_status.cend() ? &it.value() : nullptr;
}

CharacterProgressionComponent* CharacterEcs::progression(CharacterEntityId entity)
{
    return m_progression.contains(entity) ? &m_progression[entity] : nullptr;
}

const CharacterProgressionComponent* CharacterEcs::progression(CharacterEntityId entity) const
{
    const auto it = m_progression.constFind(entity);
    return it != m_progression.cend() ? &it.value() : nullptr;
}

QJsonObject CharacterEcs::toJson() const
{
    QJsonObject root;
    root["version"] = 1;
    root["nextEntityId"] = QString::number(m_nextEntityId);

    QJsonArray members;
    for (auto it = m_memberEntities.cbegin(); it != m_memberEntities.cend(); ++it) {
        const int index = it.key();
        const CharacterEntityId id = it.value();
        const auto identity = m_identities.constFind(id);
        const auto health = m_health.constFind(id);
        const auto status = m_status.constFind(id);
        const auto progression = m_progression.constFind(id);
        if (identity == m_identities.cend() || health == m_health.cend() ||
            status == m_status.cend() || progression == m_progression.cend())
            continue;

        QJsonObject member;
        member["entityId"] = QString::number(id);
        member["partyIndex"] = index;
        member["name"] = identity->name;
        member["hp"] = health->hp;
        member["maxHp"] = health->maxHp;
        member["mana"] = health->mana;
        member["maxMana"] = health->maxMana;
        member["alive"] = health->alive;
        member["statusFlags"] = static_cast<int>(status->statusFlags);
        member["defending"] = status->defending;
        member["buffAttack"] = status->buffAttack;
        member["buffDefense"] = status->buffDefense;
        member["level"] = progression->level;
        member["experience"] = QString::number(progression->experience);
        member["statPoints"] = progression->statPoints;
        member["skillPoints"] = progression->skillPoints;
        members.append(member);
    }
    root["members"] = members;
    return root;
}

bool CharacterEcs::loadFromJson(const QJsonObject& json)
{
    if (json.value("version").toInt() != 1)
        return false;

    reset();
    const QJsonArray members = json.value("members").toArray();
    for (const QJsonValue& value : members) {
        const QJsonObject member = value.toObject();
        bool ok = false;
        const CharacterEntityId id = member.value("entityId").toString().toULongLong(&ok);
        if (!ok || id == 0)
            return false;
        const int index = member.value("partyIndex").toInt();
        if (index < 0 || m_memberEntities.contains(index))
            return false;

        const std::uint32_t statusFlags =
            static_cast<std::uint32_t>(member.value("statusFlags").toInt());
        const int64_t experience = member.value("experience").toString().toLongLong(&ok);
        if (!ok)
            return false;

        const int hp = member.value("hp").toInt();
        const int maxHp = member.value("maxHp").toInt();
        const int mana = member.value("mana").toInt();
        const int maxMana = member.value("maxMana").toInt();
        const bool alive = member.value("alive").toBool();
        const bool defending = member.value("defending").toBool();
        const int buffAttack = member.value("buffAttack").toInt();
        const int buffDefense = member.value("buffDefense").toInt();
        const int level = member.value("level").toInt();
        const int statPoints = member.value("statPoints").toInt();
        const int skillPoints = member.value("skillPoints").toInt();

        m_memberEntities.insert(index, id);
        m_identities.insert(id, CharacterIdentityComponent{index, member.value("name").toString()});
        m_health.insert(id, CharacterHealthComponent{hp, maxHp, mana, maxMana, alive});
        m_status.insert(id, CharacterStatusComponent{
            statusFlags, defending, buffAttack, buffDefense
        });
        m_progression.insert(id, CharacterProgressionComponent{
            level, experience, statPoints, skillPoints
        });

        if (id + 1 > m_nextEntityId)
            m_nextEntityId = id + 1;
    }

    bool ok = false;
    const CharacterEntityId next = json.value("nextEntityId").toString().toULongLong(&ok);
    if (ok && next + 1 > m_nextEntityId)
        m_nextEntityId = next + 1;
    return true;
}

void CharacterEcs::reset()
{
    m_memberEntities.clear();
    m_identities.clear();
    m_health.clear();
    m_status.clear();
    m_progression.clear();
    m_nextEntityId = 1;
}