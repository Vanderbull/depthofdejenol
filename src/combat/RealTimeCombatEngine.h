#ifndef REALTIME_COMBAT_ENGINE_H
#define REALTIME_COMBAT_ENGINE_H

#include "RealTimeCombat.h"

#include <QList>
#include <QObject>
#include <QTimer>
#include <QRandomGenerator>
#include <memory>

// QTimer adapter for RealTimeCombat. One 100 ms timer drives one simulation
// tick; headless/probe code calls RealTimeCombat::tick() directly.
class RealTimeCombatEngine : public QObject
{
    Q_OBJECT

public:
    explicit RealTimeCombatEngine(QObject *parent = nullptr);

    bool begin(const QList<CombatParticipant>& party,
               const QList<CombatParticipant>& monsters,
               std::uint32_t seed);
    bool start();
    void stop();

    // Manual tick (headless/tests); the running QTimer path uses onTick().
    void tick();

    int currentTick() const;
    int tickRateMs() const;
    int swingIntervalTicks(int index) const;
    int nextSwingTick(int index) const;
    bool isCombatOver() const;
    const CombatState& state() const;
    const QStringList& log() const;
    const QList<RealTimeCombat::SwingRecord>& swings() const;

private slots:
    void onTick();

private:
    std::unique_ptr<CombatState> m_state;
    std::unique_ptr<TurnEngine> m_turnEngine;
    std::unique_ptr<CombatActions> m_actions;
    std::unique_ptr<RealTimeCombat> m_combat;
    QTimer m_timer;
    bool m_ready = false;
};

#endif // REALTIME_COMBAT_ENGINE_H