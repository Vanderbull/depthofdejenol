#ifndef REALTIME_COMBAT_H
#define REALTIME_COMBAT_H

#include "CombatActions.h"
#include "CombatState.h"

#include <QList>
#include <QStringList>
#include <QRandomGenerator>
#include <cstdint>

// Deterministic 100 ms real-time combat core.
//
// One tick is one fixed 100 ms simulation step. Every living combatant carries
// nextSwingTick; when currentTick >= nextSwingTick it performs exactly one
// swing and sets nextSwingTick = currentTick + swingIntervalTicks. The interval
// is derived from weapon speed, Dexterity, haste/slow and the active guild
// rating, and is clamped to [6,40] ticks (0.6 s .. 4.0 s).
//
// Status effects tick on a separate 1 s cadence (10 engine ticks) so the
// existing round-based durations keep their meaning while poison/fire still
// deal damage in real time. The QTimer adapter is RealTimeCombatEngine.
class RealTimeCombat
{
public:
    struct SwingRecord
    {
        int tick = 0;
        int actor = -1;
        int target = -1;
        int interval = 0;
    };

    RealTimeCombat(CombatState& state, CombatActions& actions, std::uint32_t seed);

    static constexpr int kTickMs = 100;
    static constexpr int kStatusTickTicks = 10; // 1 s status tick

    void tick();
    int currentTick() const { return m_currentTick; }
    int tickRateMs() const { return kTickMs; }
    int swingIntervalTicks(int index) const;
    int nextSwingTick(int index) const;
    bool isCombatOver() const { return m_state.isCombatOver(); }
    const QStringList& log() const { return m_log; }
    const QList<SwingRecord>& swings() const { return m_swings; }

    static int computeSwingIntervalTicks(const CombatParticipant& p);

private:
    void advanceTick();
    int chooseTarget(int actorIndex) const;

    CombatState& m_state;
    CombatActions& m_actions;
    QRandomGenerator m_rng;
    int m_currentTick = 0;
    QStringList m_log;
    QList<SwingRecord> m_swings;
};

#endif // REALTIME_COMBAT_H