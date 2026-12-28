#ifndef ENGINE_COMBAT_COMBAT_ENGINE_H
#define ENGINE_COMBAT_COMBAT_ENGINE_H

#include "engine/core/Rng.h"
#include "src/combat/CombatState.h"

#include <QList>
#include <QStringList>
#include <cstdint>

struct CombatOptions
{
    int maxRounds = 500;
};

struct CombatResult
{
    bool victory = false;
    bool defeat = false;
    bool draw = false;
    int rounds = 0;
    QStringList log;
    QList<CombatParticipant> party;
    QList<CombatParticipant> monsters;
};

// Headless facade around the existing combat primitives. The first slice uses a
// simple deterministic policy; the full MonsterAI/UI integration is later.
class CombatEngine
{
public:
    CombatResult run(const QList<CombatParticipant>& party,
                    const QList<CombatParticipant>& monsters,
                    std::uint32_t seed,
                    const CombatOptions& options = {});

private:
    int lowestIndex(const CombatState& state, bool players, Rng& rng) const;
};

#endif // ENGINE_COMBAT_COMBAT_ENGINE_H