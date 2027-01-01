#include "RealTimeCombatEngine.h"

#include "TurnEngine.h"

RealTimeCombatEngine::RealTimeCombatEngine(QObject *parent)
    : QObject(parent)
{
    m_timer.setInterval(RealTimeCombat::kTickMs);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &RealTimeCombatEngine::onTick);
}

bool RealTimeCombatEngine::begin(const QList<CombatParticipant>& party,
                                const QList<CombatParticipant>& monsters,
                                std::uint32_t seed)
{
    stop();
    m_state = std::make_unique<CombatState>();
    for (const CombatParticipant& p : party)
        m_state->addParticipant(p);
    for (const CombatParticipant& p : monsters)
        m_state->addParticipant(p);

    m_turnEngine = std::make_unique<TurnEngine>();
    m_turnEngine->setCombatState(m_state.get());
    m_actions = std::make_unique<CombatActions>(m_state.get(), m_turnEngine.get());
    m_combat = std::make_unique<RealTimeCombat>(*m_state, *m_actions, seed);
    m_ready = true;
    return true;
}

bool RealTimeCombatEngine::start()
{
    if (!m_ready || !m_combat)
        return false;
    if (m_timer.isActive())
        return true;
    m_timer.start();
    return true;
}

void RealTimeCombatEngine::stop()
{
    m_timer.stop();
}

void RealTimeCombatEngine::tick()
{
    if (!m_ready || !m_combat)
        return;
    m_combat->tick();
    if (m_combat->isCombatOver())
        stop();
}

void RealTimeCombatEngine::onTick()
{
    tick();
}

int RealTimeCombatEngine::currentTick() const
{
    return m_combat ? m_combat->currentTick() : 0;
}

int RealTimeCombatEngine::tickRateMs() const
{
    return m_combat ? m_combat->tickRateMs() : RealTimeCombat::kTickMs;
}

int RealTimeCombatEngine::swingIntervalTicks(int index) const
{
    return m_combat ? m_combat->swingIntervalTicks(index) : -1;
}

int RealTimeCombatEngine::nextSwingTick(int index) const
{
    return m_combat ? m_combat->nextSwingTick(index) : -1;
}

bool RealTimeCombatEngine::isCombatOver() const
{
    return m_combat && m_combat->isCombatOver();
}

const CombatState& RealTimeCombatEngine::state() const
{
    static const CombatState empty;
    return m_state ? *m_state : empty;
}

const QStringList& RealTimeCombatEngine::log() const
{
    static const QStringList empty;
    return m_combat ? m_combat->log() : empty;
}

const QList<RealTimeCombat::SwingRecord>& RealTimeCombatEngine::swings() const
{
    static const QList<RealTimeCombat::SwingRecord> empty;
    return m_combat ? m_combat->swings() : empty;
}