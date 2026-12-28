#include "engine/combat/CombatEngine.h"

#include "engine/core/TurnScheduler.h"
#include "src/combat/CombatActions.h"
#include "src/combat/TurnEngine.h"

#include <QRandomGenerator>
#include <climits>
#include <vector>

CombatResult CombatEngine::run(const QList<CombatParticipant>& party,
                              const QList<CombatParticipant>& monsters,
                              std::uint32_t seed,
                              const CombatOptions& options)
{
    CombatResult result;

    CombatState state;
    for (const CombatParticipant& participant : party)
        state.addParticipant(participant);
    for (const CombatParticipant& participant : monsters)
        state.addParticipant(participant);

    TurnEngine engine;
    engine.setCombatState(&state);
    CombatActions actions(&state, &engine);

    // The existing combat primitives use the injected local RNG; the facade
    // seeds it per run. The engine Rng handles policy ties.
    Rng rng(seed);
    QRandomGenerator combatRng(seed);

    QStringList log;
    state.rollInitiative(combatRng);
    state.startRound();

    const int maxRounds = options.maxRounds > 0 ? options.maxRounds : 500;
    int guard = 0;

    while (!engine.isCombatOver() && state.currentRound() <= maxRounds
           && guard++ < maxRounds * 1000) {
        std::vector<int> order(state.initiativeOrder().begin(),
                              state.initiativeOrder().end());
        TurnScheduler scheduler(order, [&state](int index) {
            return state.participant(index).isAlive && !state.participant(index).hasActed;
        });

        int index = -1;
        while (scheduler.next(index)) {
            const CombatParticipant& actor = state.participant(index);
            if (!actor.isAlive)
                continue;

            const int target = lowestIndex(state, !actor.isPlayer, rng);
            if (target < 0)
                break;

            QString line;
            actions.attackForRng(index, target, line, false, combatRng);
            state.markActed(index);
            log.append(line);

            if (engine.isCombatOver())
                break;
        }

        if (engine.isCombatOver())
            break;
        if (!engine.isRoundOver()) {
            result.draw = true;
            break;
        }

        actions.tickStatusEffects(combatRng);
        state.startRound();
    }

    result.rounds = state.currentRound();
    result.party.reserve(party.size());
    for (int i = 0; i < party.size(); ++i)
        result.party.append(state.participant(i));
    result.monsters.reserve(monsters.size());
    for (int i = 0; i < monsters.size(); ++i)
        result.monsters.append(state.participant(party.size() + i));

    if (state.livingMonsterCount() == 0)
        result.victory = true;
    else if (state.livingPlayerCount() == 0)
        result.defeat = true;
    else
        result.draw = true;

    result.log = log;
    return result;
}

int CombatEngine::lowestIndex(const CombatState& state, bool players, Rng& rng) const
{
    int bestHp = INT_MAX;
    QList<int> candidates;

    const QList<int>& indices = players ? state.livingPlayerIndices()
                                       : state.livingMonsterIndices();
    for (int index : indices) {
        const CombatParticipant& participant = state.participant(index);
        if (participant.hp < bestHp) {
            bestHp = participant.hp;
            candidates.clear();
            candidates.append(index);
        } else if (participant.hp == bestHp) {
            candidates.append(index);
        }
    }

    if (candidates.isEmpty())
        return -1;
    return candidates.at(rng.range(candidates.size()));
}