#include "RealTimeCombat.h"

#include <QString>

namespace {
int targetIsEnemy(const CombatParticipant& actor, const CombatParticipant& target)
{
    if (actor.hostile)
        return target.isPlayer;
    if (actor.isPlayer)
        return !target.isPlayer || target.hostile;
    if (actor.isCompanion)
        return !target.isPlayer && !target.isCompanion;
    return target.isPlayer; // monster
}
} // namespace

RealTimeCombat::RealTimeCombat(CombatState& state, CombatActions& actions, std::uint32_t seed)
    : m_state(state), m_actions(actions), m_rng(seed)
{
    for (int i = 0; i < m_state.participantCount(); ++i) {
        auto& p = m_state.participant(i);
        p.nextSwingTick = 0;
        p.swingIntervalTicks = computeSwingIntervalTicks(p);
    }
    m_log << QStringLiteral("Real-time combat started (100 ms tick; swing cooldown 6-40 ticks).");
}

int RealTimeCombat::computeSwingIntervalTicks(const CombatParticipant& p)
{
    // 20 ticks = 2.0 s at neutral. Weapon speed, Dex, guild combat and haste
    // shorten; Slow lengthens. The final clamp is the spec's hard bound.
    int ticks = 20;
    ticks -= qBound(0, p.weaponSpeed - 100, 80) / 10;
    ticks -= p.dex / 8;
    ticks -= p.guildCombat / 100;
    ticks -= p.hasteTicks;
    if (p.slowDuration > 0)
        ticks += qBound(0, p.slowAmount, 200) / 10;
    return qBound(6, ticks, 40);
}

int RealTimeCombat::swingIntervalTicks(int index) const
{
    return index >= 0 && index < m_state.participantCount()
        ? m_state.participant(index).swingIntervalTicks
        : -1;
}

int RealTimeCombat::nextSwingTick(int index) const
{
    return index >= 0 && index < m_state.participantCount()
        ? m_state.participant(index).nextSwingTick
        : -1;
}

int RealTimeCombat::chooseTarget(int actorIndex) const
{
    if (actorIndex < 0 || actorIndex >= m_state.participantCount())
        return -1;

    const CombatParticipant& actor = m_state.participant(actorIndex);
    int best = -1;
    for (int i = 0; i < m_state.participantCount(); ++i) {
        if (i == actorIndex)
            continue;
        const CombatParticipant& target = m_state.participant(i);
        if (!target.isAlive || !targetIsEnemy(actor, target))
            continue;
        if (best < 0) {
            best = i;
            continue;
        }
        const CombatParticipant& current = m_state.participant(best);
        if (target.hp < current.hp || (target.hp == current.hp && i < best))
            best = i;
    }
    return best;
}

void RealTimeCombat::advanceTick()
{
    ++m_currentTick;

    // Resolve every combatant whose cooldown is due. Each acts at most once per
    // tick; a miss/invalid action still advances its cooldown.
    for (int i = 0; i < m_state.participantCount(); ++i) {
        auto& actor = m_state.participant(i);
        if (!actor.isAlive || m_currentTick < actor.nextSwingTick)
            continue;

        actor.swingIntervalTicks = computeSwingIntervalTicks(actor);
        const int target = chooseTarget(i);
        if (target < 0) {
            actor.nextSwingTick = m_currentTick + actor.swingIntervalTicks;
            continue;
        }

        QString result;
        const int damage = m_actions.attackForRng(i, target, result, false, m_rng, true);
        Q_UNUSED(damage);
        m_swings.append({m_currentTick, i, target, actor.swingIntervalTicks});
        if (!result.isEmpty())
            m_log << QStringLiteral("[tick %1] %2").arg(m_currentTick).arg(result);
        actor.nextSwingTick = m_currentTick + actor.swingIntervalTicks;
    }

    // Status ticks are independent of swings: poison/fire tick once per second,
    // while blind/confusion/slow/stun durations still count in rounds.
    if (m_currentTick % kStatusTickTicks == 0) {
        const QStringList messages = m_actions.tickStatusEffects(m_rng);
        for (const QString& message : messages)
            m_log << QStringLiteral("[tick %1] %2").arg(m_currentTick).arg(message);
    }

    if (m_state.isCombatOver())
        m_log << (m_state.livingPlayerCount() == 0 ? "Defeat" : "Victory");
}

void RealTimeCombat::tick()
{
    if (m_state.isCombatOver())
        return;
    advanceTick();
}