#include "CombatDeathHandler.h"
#include "src/core/SoundEffects.h"

CombatDeathHandler::CombatDeathHandler(CombatState* state, TurnEngine* engine, CombatActions* actions,
                                       DeathLoot* loot)
    : m_state(state), m_engine(engine), m_actions(actions), m_loot(loot) {}

bool CombatDeathHandler::isPartyWipe() const {
    if (!m_state) return false;
    if (m_state->livingPlayerCount() != 0) return false;
    // Failsafe: a wipe only counts when every party member is actually dead by
    // HP (<=0). A member flagged dead but still holding HP is not a wipe, so a
    // game over can never fire while anyone is alive.
    for (int i = 0; i < m_state->participantCount(); ++i) {
        const CombatParticipant& p = m_state->participant(i);
        if (p.isPlayer && p.hp > 0) return false;
    }
    return true;
}

bool CombatDeathHandler::isVictory() const {
    if (!m_state) return false;
    return m_state->livingMonsterCount() == 0;
}

int CombatDeathHandler::deadPartyMemberCount() const {
    if (!m_state) return 0;
    int count = 0;
    for (int i = 0; i < m_state->participantCount(); ++i) {
        if (m_state->participant(i).isPlayer && !m_state->participant(i).isAlive) {
            count++;
        }
    }
    return count;
}

int CombatDeathHandler::livingPartyMemberCount() const {
    if (!m_state) return 0;
    return m_state->livingPlayerCount();
}

QStringList CombatDeathHandler::processDeaths() {
    QStringList messages;
    if (!m_state) return messages;

    for (int i = 0; i < m_state->participantCount(); ++i) {
        CombatParticipant& p = m_state->participant(i);
        // A death is announced exactly once. `!hasActed` is not a reliable
        // "just died" test — participants who die before their turn also have
        // it false — so track the announcement with its own flag.
        if (p.isPlayer && !p.isAlive && !p.deathAnnounced) {
            p.deathAnnounced = true;
            messages.append(QString("%1 has fallen!").arg(p.name));
            SoundEffects::instance()->play(SoundEffects::Type::Death);
            // docs/ECS.md stage 3: additive death event (deduped by participant id);
            // the announcement/sound above remains the old path.
            if (m_loot) m_loot->enqueueDeath(p.id, p.charIdx, p.name, {-1, -1}, {}, 0, 0);
        }
    }

    return messages;
}

bool CombatDeathHandler::handleGameOver() {
    if (!m_state) return false;
    return isPartyWipe();
}

void CombatDeathHandler::reviveAllPartyMembers() {
    if (!m_state) return;

    for (int i = 0; i < m_state->participantCount(); ++i) {
        CombatParticipant& p = m_state->participant(i);
        if (p.isPlayer && !p.isAlive) {
            p.isAlive = true;
            p.hp = 1;
        }
    }
}

bool CombatDeathHandler::isPartyMemberDead(int combatIndex) const {
    if (!m_state || combatIndex < 0 || combatIndex >= m_state->participantCount()) {
        return false;
    }
    const CombatParticipant& p = m_state->participant(combatIndex);
    return p.isPlayer && !p.isAlive;
}

QStringList CombatDeathHandler::getDeadPartyMemberNames() const {
    QStringList names;
    if (!m_state) return names;

    for (int i = 0; i < m_state->participantCount(); ++i) {
        const CombatParticipant& p = m_state->participant(i);
        if (p.isPlayer && !p.isAlive) {
            names.append(p.name);
        }
    }
    return names;
}
