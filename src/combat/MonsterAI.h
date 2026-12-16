#ifndef MONSTERAI_H
#define MONSTERAI_H

#include "CombatState.h"
#include "TurnEngine.h"
#include "CombatActions.h"
#include <QString>
#include <QList>

class gameStateManager;

// Monster AI — decides what a monster does on its turn. Pure logic, no Qt UI dependency.
// Uses att, def, hits, numGroups from monster data.
class MonsterAI {
public:
    MonsterAI(CombatState* state, TurnEngine* engine, CombatActions* actions);

    // Decide and execute the current monster's action (current participant).
    // Returns a result string describing what happened.
    QString takeTurn();

    // Explicit-actor variant: resolve monster `actorIdx`'s action without
    // relying on the turn engine's current participant (tick engine, §4).
    QString takeTurnFor(int actorIdx);

    // Check if current participant is a monster
    bool isMonsterTurn() const;

    // 6.4c: wire game state for gold deduction during thief steals.
    void setGameState(gameStateManager* gsm) { m_gsm = gsm; }

    // AI decision enum
    enum class Decision { Attack, CastSpell, Flee, Steal };

    // Decide what to do (without executing). actorIdx < 0 => current participant.
    Decision decide(int actorIdx = -1) const;

    // Choose a target for the given monster. actorIdx < 0 => current.
    int chooseTarget(int actorIdx = -1) const;

    // Enemy attack via the 6.1b skill-check path using the §5 attackFor.
    // Returns damage dealt or -1 on a whiff. The monster's combat skill is
    // calibrated at encounter build, so the difficulty scales with its level (depth).
    int skillCheckAttackFor(int monsterIdx, int targetIdx, QString& result);

private:
    CombatState* m_state;
    TurnEngine* m_engine;
    CombatActions* m_actions;

    // 6.4c: game state for deducting stolen gold (set by the dungeon); null until wired.
    gameStateManager* m_gsm = nullptr;
    // Resolve a steal: deduct the target's gold, track the total, return a log line.
    QString stealGold(int actorIdx);
};

#endif // MONSTERAI_H