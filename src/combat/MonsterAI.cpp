#include "MonsterAI.h"
#include "src/core/GameConstants.h"
#include "src/spell_casting/SpellBook.h"
#include "src/core/gameStateManager.h"
#include <QRandomGenerator>

MonsterAI::MonsterAI(CombatState* state, TurnEngine* engine, CombatActions* actions)
    : m_state(state), m_engine(engine), m_actions(actions) {}

// 6.4c: a thief steals gold from a random living party member (deducted now,
// tracked, and returned on top of the payout on victory).
QString MonsterAI::stealGold(int actorIdx) {
    if (!m_state || !m_engine) return "No combat";
    CombatParticipant& monster = m_state->participant(actorIdx);
    const QList<int> players = m_state->livingPlayerIndices();
    if (players.isEmpty()) return QString("%1 has no one to steal from!").arg(monster.name);
    const int targetIdx = players.at(QRandomGenerator::global()->bounded(players.size()));
    CombatParticipant& target = m_state->participant(targetIdx);
    const int amount = 10 + monster.level * 5 + QRandomGenerator::global()->bounded(25);
    int stolen = amount;
    if (m_gsm && target.charIdx >= 0) {
        const int have = m_gsm->getGold(target.charIdx);
        stolen = qMin(amount, have);
        m_gsm->setGold(have - stolen, target.charIdx);
    }
    m_state->addStolenGold(stolen);
    return QString("%1 steals %2 gold from %3!").arg(monster.name).arg(stolen).arg(target.name);
}

bool MonsterAI::isMonsterTurn() const {
    if (!m_state || !m_engine) return false;
    int idx = m_engine->currentParticipantIndex();
    if (idx < 0) return false;
    return !m_state->participant(idx).isPlayer;
}

MonsterAI::Decision MonsterAI::decide(int actorIdx) const {
    if (!m_state || !m_engine) return Decision::Attack;
    if (actorIdx < 0) actorIdx = m_engine->currentParticipantIndex();
    if (actorIdx < 0) return Decision::Attack;
    const CombatParticipant& monster = m_state->participant(actorIdx);

    // Bosses never run; they fight to the end.
    if (monster.level >= 5) {
        return Decision::Attack;
    }

    if (monster.hp > 0 && monster.maxHp > 0) {
        // Critically wounded (below 10%): always flee.
        if (monster.hp < monster.maxHp / 10) {
            return Decision::Flee;
        }
        // Badly wounded (below 25%): sometimes flee.
        if (monster.hp < monster.maxHp / 4) {
            if (QRandomGenerator::global()->bounded(100) < 40) {
                return Decision::Flee;
            }
        }
    }

    // Spellcasters sometimes open with magic instead of a melee swing.
    if (monster.canCastSpells) {
        if (QRandomGenerator::global()->bounded(100) < 40) {
            return Decision::CastSpell;
        }
    }

    // 6.4c: thieves may steal gold from the party instead of attacking.
    if (monster.canStealGold && m_state->livingPlayerCount() > 0 &&
        QRandomGenerator::global()->bounded(100) < 30) {
        return Decision::Steal;
    }

    // Otherwise attack
    return Decision::Attack;
}

int MonsterAI::chooseTarget(int actorIdx) const {
    if (!m_state || !m_engine) return -1;
    if (actorIdx < 0) actorIdx = m_engine->currentParticipantIndex();
    int monsterIdx = actorIdx;
    if (monsterIdx < 0) return -1;

    // A monster's melee only reaches the front row; a spellcaster (ranged) can
    // pick a back-row target. reachablePlayerIndices() is the single rule.
    const CombatParticipant& monster = m_state->participant(monsterIdx);
    QList<int> livingPlayers = m_state->reachablePlayerIndices(monster.ranged);
    if (livingPlayers.isEmpty()) return -1;

    // Strategy: 60% spread across the party (round-robin by actor so a group of
    // monsters engages different members rather than focusing one), 25% weakest,
    // 15% random.
    int roll = QRandomGenerator::global()->bounded(100);
    if (roll < 60) {
        // Spread: cycle through living players by actor index so a group hits
        // different members (not all on the front/weakest one).
        return livingPlayers[monsterIdx % livingPlayers.size()];
    } else if (roll < 85) {
        // Weakest: lowest HP
        int weakestIdx = livingPlayers.first();
        int weakestHp = m_state->participant(weakestIdx).hp;
        for (int idx : livingPlayers) {
            if (m_state->participant(idx).hp < weakestHp) {
                weakestHp = m_state->participant(idx).hp;
                weakestIdx = idx;
            }
        }
        return weakestIdx;
    } else {
        // Random
        return livingPlayers[QRandomGenerator::global()->bounded(livingPlayers.size())];
    }
}

int MonsterAI::skillCheckAttackFor(int monsterIdx, int targetIdx, QString& result)
{
    if (!m_state || !m_engine || !m_actions) { result = "No combat"; return -1; }
    if (targetIdx < 0 || targetIdx >= m_state->participantCount()) { result = "No target"; return -1; }
    if (monsterIdx < 0 || monsterIdx >= m_state->participantCount()) { result = "No monster"; return -1; }
    const CombatParticipant& target = m_state->participant(targetIdx);
    const CombatParticipant& monster = m_state->participant(monsterIdx);
    const QString monsterName = monster.name;

    // Depth-scaled enemy attack via the 6.1b skill-check path, resolving the
    // hit through the §5 attackFor (explicit actor). The monster's
    // "Swordsmanship" level (calibrated at encounter build) encodes its combat
    // skill and scales with its own level (dungeon depth); the difficulty is
    // the target's armor class. A success resolves the hit; a failure whiffs.
    const int difficulty = CombatActions::targetArmorClass(target);
    QString checkResult;
    const auto res = m_actions->skillCheck(QStringLiteral("Swordsmanship"), monsterIdx, targetIdx, difficulty, checkResult);
    if (res != CombatActions::SkillCheckResult::Success) {
        result = QStringLiteral("%1's strike falters. %2").arg(monsterName, checkResult);
        return -1;
    }
    return m_actions->attackFor(monsterIdx, targetIdx, result, /*hitResolved=*/true);
}

// Explicit-actor turn (tick engine, §4): same decisions/targets as takeTurn()
// but for a given monster, resolving hits through the §5 attackFor.
QString MonsterAI::takeTurnFor(int actorIdx) {
    if (!m_state || !m_engine || !m_actions) return "No combat";
    if (actorIdx < 0) actorIdx = m_engine->currentParticipantIndex();
    if (actorIdx < 0) return "No actor";
    if (m_state->participant(actorIdx).isPlayer) return "Not a monster's turn";

    Decision d = decide(actorIdx);
    int monsterIdx = actorIdx;
    QString monsterName = m_state->participant(monsterIdx).name;
    const CombatParticipant& monster = m_state->participant(monsterIdx);

    switch (d) {
    case Decision::Flee: {
        QString result;
        m_actions->flee(result);
        m_state->markActed(actorIdx);
        return result;
    }
    case Decision::Attack: {
        int targetIdx = chooseTarget(actorIdx);
        if (targetIdx < 0) {
            m_state->markActed(actorIdx);
            return QString("%1 has no target!").arg(monsterName);
        }
        QString result;
        int dmg = skillCheckAttackFor(actorIdx, targetIdx, result);
        if (dmg >= 0 && monster.canPoison && m_state->participant(targetIdx).isAlive) {
            QString poisonResult;
            m_actions->applyStatus(targetIdx, GameConstants::Poisoned, 3, poisonResult);
            result += " " + poisonResult;
        }
        m_state->markActed(actorIdx);
        return result;
    }
    case Decision::CastSpell: {
        if (monster.canBreathFire) {
            QString result;
            int totalDamage = 0;
            for (int i = 0; i < m_state->participantCount(); ++i) {
                CombatParticipant& p = m_state->participant(i);
                if (p.isPlayer && p.isAlive) {
                    int damage = 5 + QRandomGenerator::global()->bounded(10) + monster.level;
                    p.hp -= damage;
                    totalDamage += damage;
                    if (p.hp <= 0) { p.hp = 0; p.isAlive = false; }
                    else { QString fireResult; m_actions->applyStatus(i, GameConstants::OnFire, 2, fireResult); }
                }
            }
            result = QString("%1 breathes fire for %2 total damage!").arg(monsterName).arg(totalDamage);
            m_state->markActed(actorIdx);
            return result;
        }
        if (SpellBook::instance().isLoaded()) {
            QList<SpellDef> knownSpells = SpellBook::instance().spellsFor(
                [&]() {
                    Character c;
                    c.name = monster.name;
                    c.level = monster.level;
                    c.strength = monster.att;
                    c.intelligence = monster.att;
                    c.wisdom = monster.att;
                    c.constitution = monster.def;
                    c.charisma = monster.def;
                    c.dexterity = monster.speed;
                    c.mana = 1000;
                    c.maxMana = 1000;
                    return c;
                }()
            );
            if (!knownSpells.isEmpty()) {
                const SpellDef& spell = knownSpells.first();
                int targetIdx = chooseTarget(actorIdx);
                if (targetIdx >= 0) {
                    QString result;
                    m_actions->castSpellBySchool(monsterIdx, targetIdx, spell.name, result);
                    m_state->markActed(actorIdx);
                    return result;
                }
            }
        }
        int targetIdx = chooseTarget(actorIdx);
        if (targetIdx < 0) { m_state->markActed(actorIdx); return QString("%1 has no target!").arg(monsterName); }
        QString result;
        skillCheckAttackFor(actorIdx, targetIdx, result);
        m_state->markActed(actorIdx);
        return result;
    }
    case Decision::Steal: {
        QString r = stealGold(actorIdx);
        m_state->markActed(actorIdx);
        return r;
    }
    }
    m_state->markActed(actorIdx);
    return QString("%1 does nothing.").arg(monsterName);
}

QString MonsterAI::takeTurn() {
    if (!m_state || !m_engine || !m_actions) return "No combat";
    if (!isMonsterTurn()) return "Not a monster's turn";

    Decision d = decide();
    int monsterIdx = m_engine->currentParticipantIndex();
    QString monsterName = m_state->participant(monsterIdx).name;
    const CombatParticipant& monster = m_state->participant(monsterIdx);

    switch (d) {
    case Decision::Flee: {
        QString result;
        m_actions->flee(result);
        m_engine->markCurrentActed();
        return result;
    }
    case Decision::Attack: {
        int targetIdx = chooseTarget();
        if (targetIdx < 0) {
            m_engine->markCurrentActed();
            return QString("%1 has no target!").arg(monsterName);
        }
        QString result;
        // Enemy attack via the 6.1b skill-check path (depth-scaled; the
        // monster's combat skill is calibrated at encounter build).
        int dmg = skillCheckAttackFor(monsterIdx, targetIdx, result);
        // Apply poison only when the attack actually landed.
        if (dmg >= 0 && monster.canPoison && m_state->participant(targetIdx).isAlive) {
            QString poisonResult;
            m_actions->applyStatus(targetIdx, GameConstants::Poisoned, 3, poisonResult);
            result += " " + poisonResult;
        }

        m_engine->markCurrentActed();
        return result;
    }
    case Decision::CastSpell: {
        // Monster casts a spell (fire breath, etc.)
        if (monster.canBreathFire) {
            // Fire breath hits all players and sets them on fire.
            QString result;
            int totalDamage = 0;
            for (int i = 0; i < m_state->participantCount(); ++i) {
                CombatParticipant& p = m_state->participant(i);
                if (p.isPlayer && p.isAlive) {
                    int damage = 5 + QRandomGenerator::global()->bounded(10) + monster.level;
                    p.hp -= damage;
                    totalDamage += damage;
                    if (p.hp <= 0) {
                        p.hp = 0;
                        p.isAlive = false;
                    } else {
                        // Set on fire for 2 rounds (DoT handled by tickStatusEffects).
                        QString fireResult;
                        m_actions->applyStatus(i, GameConstants::OnFire, 2, fireResult);
                    }
                }
            }
            result = QString("%1 breathes fire for %2 total damage!").arg(monsterName).arg(totalDamage);
            m_engine->markCurrentActed();
            return result;
        }
        // Generic spell casting via SpellBook
        if (SpellBook::instance().isLoaded()) {
            QList<SpellDef> knownSpells = SpellBook::instance().spellsFor(
                [&]() {
                    Character c;
                    c.name = monster.name;
                    c.level = monster.level;
                    c.strength = monster.att;
                    c.intelligence = monster.att;
                    c.wisdom = monster.att;
                    c.constitution = monster.def;
                    c.charisma = monster.def;
                    c.dexterity = monster.speed;
                    c.mana = 1000;
                    c.maxMana = 1000;
                    return c;
                }()
            );
            if (!knownSpells.isEmpty()) {
                const SpellDef& spell = knownSpells.first();
                int targetIdx = chooseTarget();
                if (targetIdx >= 0) {
                    QString result;
                    m_actions->castSpellBySchool(monsterIdx, targetIdx, spell.name, result);
                    m_engine->markCurrentActed();
                    return result;
                }
            }
        }
        // Fallback: regular attack via the 6.1b skill-check path
        int targetIdx = chooseTarget();
        if (targetIdx < 0) {
            m_engine->markCurrentActed();
            return QString("%1 has no target!").arg(monsterName);
        }
        QString result;
        skillCheckAttackFor(monsterIdx, targetIdx, result);
        m_engine->markCurrentActed();
        return result;
    }
    case Decision::Steal: {
        QString r = stealGold(m_engine->currentParticipantIndex());
        m_engine->markCurrentActed();
        return r;
    }
    }

    m_engine->markCurrentActed();
    return QString("%1 does nothing.").arg(monsterName);
}
