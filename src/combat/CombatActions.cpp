#include "CombatActions.h"
#include "src/core/GameConstants.h"
#include "src/core/SoundEffects.h"
#include "src/items/ItemDatabase.h"
#include "src/spell_casting/SpellBook.h"
#include "src/spell_casting/SpellMechanics.h"
#include "src/skill/SkillDatabase.h"
#include <QRandomGenerator>

CombatActions::CombatActions(CombatState* state, TurnEngine* engine)
    : m_state(state), m_engine(engine) {}

bool CombatActions::isPlayerTurn() const {
    if (!m_state || !m_engine) return false;
    int idx = m_engine->currentParticipantIndex();
    if (idx < 0) return false;
    const CombatParticipant& cur = m_state->participant(idx);
    // Human players drive the UI; companions and monsters auto-act.
    return cur.isPlayer && !cur.isCompanion;
}

int CombatActions::attackerSkill(const CombatParticipant& attacker) {
    // Level is the backbone; dexterity adds up to +6, then a hard ceiling so a
    // runaway dex cannot make every attack auto-hit.
    return attacker.level + qBound(0, attacker.dex / 3, 6);
}

int CombatActions::targetArmorClass(const CombatParticipant& target) {
    // Level is the backbone; raw defense is compressed (monster def runs past
    // 300) and capped at +8, so AC stays inside the d20 band at every depth.
    return 10 + target.level / 2 + qBound(0, target.def / 12, 8);
}

namespace {
// Effective attack/defense on a comparable scale for the §5 hit formula.
// Guild combat is non-stacking: the participant carries its ACTIVE guild's
// rating, so it simply adds to this combatant's attack (no stacking).
double effectiveAttack(const CombatParticipant& p) {
    return 10.0 + p.level + qBound(0, p.dex / 3, 6) + p.guildCombat / 10.0;
}
double effectiveDefense(const CombatParticipant& p) {
    return 10.0 + p.level / 2.0 + qBound(0, p.def / 12, 8);
}
// Size modifier: small targets are harder to hit, large easier (§5).
double sizeHitMod(int sizeClass) { return qBound(-0.25, sizeClass * 0.02, 0.25); }
constexpr double kHitCoef = 0.04;  // tunable (A-D) sensitivity
} // namespace

// Explicit-actor attack using the §5 formula: clamped hit chance, size mod,
// per-swing crit (2-4x via critChance), opening backstab (3-4x via
// backstabChance), resistance mitigation, parry/defend halving. Multi-swing
// (attacker.swings, +1 dual-wield) resolves one roll per swing; if the target
// dies mid-swings the caller/group carries the rest. Returns damage dealt, or
// -1 on a full miss / invalid. The legacy attack() keeps the d20 path.
int CombatActions::attackFor(int attackerIdx, int targetIndex, QString& result, bool hitResolved) {
    if (!m_state || !m_engine) { result = "No combat"; return -1; }
    if (attackerIdx < 0) { result = "No attacker"; return -1; }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) { result = "Invalid target"; return -1; }

    CombatParticipant& attacker = m_state->participant(attackerIdx);
    CombatParticipant& target = m_state->participant(targetIndex);
    if (!target.isAlive) { result = "Target is already dead"; return -1; }

    // Confusion: 25% chance to hit a random ally instead (preserve).
    if (attacker.confusionDuration > 0 && QRandomGenerator::global()->bounded(100) < 25) {
        QList<int> allies;
        for (int i = 0; i < m_state->participantCount(); ++i)
            if (i != attackerIdx && m_state->participant(i).isAlive && m_state->participant(i).isPlayer == attacker.isPlayer)
                allies.append(i);
        if (!allies.isEmpty()) {
            int allyIdx = allies[QRandomGenerator::global()->bounded(allies.size())];
            CombatParticipant& ally = m_state->participant(allyIdx);
            int damage = qMax(1, static_cast<int>(attacker.att * attacker.swings * attacker.damageMod / 100.0));
            if (ally.isDefending) damage = qMax(1, damage / 2);
            ally.hp -= damage;
            if (ally.hp <= 0) { ally.hp = 0; ally.isAlive = false;
                result = QString("%1 is confused and hits %2 for %3 damage — %4 is slain!").arg(attacker.name).arg(ally.name).arg(damage).arg(ally.name);
            } else {
                result = QString("%1 is confused and hits %2 for %3 damage!").arg(attacker.name).arg(ally.name).arg(damage);
            }
            return damage;
        }
    }

    int swings = qMax(1, attacker.swings);
    if (attacker.canDualWield) { attacker.canDualWield = false; swings += 1; }  // dual-wield adds a swing (was unreachable)

    int totalDamage = 0;
    bool anyHit = false;
    QString log;

    // The melee streak lives on a *group*: resolve swings across every living
    // member of the target's group, continuing on a kill (next monster) and
    // ending on a miss/non-lethal. This restores carry-over that a single-target
    // loop lost (party couldn't clear a group in its turn -> instant wipe).
    // If the target isn't in any group, fall back to a single target.
    int groupIdx = -1;
    for (int g = 0; g < m_state->groupCount(); ++g) {
        const MonsterGroup* grp = m_state->group(g);
        if (grp && grp->memberIndices.contains(targetIndex)) { groupIdx = g; break; }
    }
    QList<int> targets;
    if (groupIdx >= 0) {
        const MonsterGroup* grp = m_state->group(groupIdx);
        bool targetSeen = false;
        for (int mi : grp->memberIndices) {
            if (!targetSeen && mi == targetIndex) targetSeen = true;
            if (targetSeen && m_state->participant(mi).isAlive) targets.append(mi);
        }
        if (!targetSeen) targets = m_state->livingMembers(groupIdx);  // target not in group -> all living
    } else {
        targets = QList<int>{targetIndex};
    }
    int swingCount = 0;
    const int maxSwings = swings * qMax(1, targets.size());  // hard cap so a no-miss streak can't loop forever
    for (int ti = 0; ti < targets.size() && swingCount < maxSwings; ++ti) {
        const int curIdx = targets[ti];
        if (curIdx < 0 || curIdx >= m_state->participantCount()) continue;
        CombatParticipant& t = m_state->participant(curIdx);
        if (!t.isAlive) continue;
        // a non-lethal hit ends the streak; a kill rolls the next monster.
        for (int s = 0; s < swings && t.isAlive && swingCount < maxSwings; ++s) {
            ++swingCount;
            if (t.isDodged) { t.isDodged = false; log += QString("%1 dodges the strike! "); continue; }
            // Hit chance (§5): clamp(0.50 + (A-D)*k + sizeMod, 0.05, 0.95)
            const double hitChance = qBound(0.05,
                0.50 + (effectiveAttack(attacker) - effectiveDefense(t)) * kHitCoef + sizeHitMod(t.sizeClass),
                0.95);
            bool hit = hitResolved || (QRandomGenerator::global()->bounded(10000) / 10000.0) < hitChance;
            if (!hitResolved && QRandomGenerator::global()->bounded(100) < 5) hit = false;  // small fumble (preserve feel)
            if (!hit) {
                log += QString("%1 misses! ");
                SoundEffects::instance()->play(SoundEffects::Type::Miss);
                result = log; return totalDamage;  // a miss ends the melee streak for the round
            }
            anyHit = true;
            // Per-swing base damage (no swings multiplier — swings are the loop).
            const double levelMult = 1.0 + (attacker.levelScale * attacker.level) / 100.0;
            int dmg = qMax(1, static_cast<int>(attacker.att * attacker.damageMod / 100.0 * levelMult)) + QRandomGenerator::global()->bounded(0, 5);
            bool crit = false;
            // Crit: critChance -> x2-4 (§5).
            if (!hitResolved && attacker.critChance > 0 && QRandomGenerator::global()->bounded(10000) / 10000.0 < attacker.critChance) {
                dmg *= 2 + QRandomGenerator::global()->bounded(3); crit = true;
            }
            // Backstab: backstabChance on the opening swing -> 3-4x (§3).
            else if (s == 0 && attacker.backstabChance > 0 && QRandomGenerator::global()->bounded(10000) / 10000.0 < attacker.backstabChance) {
                dmg *= 3 + QRandomGenerator::global()->bounded(2); crit = true;
            }
            const double physRes = qBound(0.0, t.resistances[0], 0.95);  // per-current target (§5)
            dmg = qMax(1, static_cast<int>(dmg * (1.0 - physRes)));  // resistances (§5)
            if (t.isParried) { t.isParried = false; dmg = qMax(1, dmg / 2); }  // parry consumes
            else if (t.isDefending) dmg = qMax(1, dmg / 2);  // defend stance halves
            t.hp -= dmg;
            totalDamage += dmg;
            if (t.hp <= 0) {
                t.hp = 0; t.isAlive = false;
                log += QString("%1 hits %2 for %3 damage — %4 is slain!").arg(attacker.name).arg(t.name).arg(dmg).arg(t.name);
                SoundEffects::instance()->play(SoundEffects::Type::Death);
                // kill -> continue to the next living monster in the group
                break;
            } else {
                log += QString("%1 hits %2 for %3 damage.").arg(attacker.name).arg(t.name).arg(dmg);
                                SoundEffects::instance()->play(crit ? SoundEffects::Type::CriticalHit : SoundEffects::Type::Hit);
                                result = log; return totalDamage;  // a non-lethal hit ends the melee streak for the round
            }
        }
    }
    result = log;
    if (!anyHit && !hitResolved) return -1;  // all missed/dodged
    return totalDamage;
}

int CombatActions::attack(int targetIndex, QString& result, bool hitResolved) {
    if (!m_state || !m_engine) { result = "No combat"; return -1; }
    int attackerIdx = m_engine->currentParticipantIndex();
    if (attackerIdx < 0) { result = "No attacker"; return -1; }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = "Invalid target"; return -1;
    }

    CombatParticipant& attacker = m_state->participant(attackerIdx);
    CombatParticipant& target = m_state->participant(targetIndex);

    if (!target.isAlive) { result = "Target is already dead"; return -1; }

    // Confusion: 25% chance to hit a random ally instead
    if (attacker.confusionDuration > 0 && QRandomGenerator::global()->bounded(100) < 25) {
        // Find a random living ally (same type as attacker)
        QList<int> allies;
        for (int i = 0; i < m_state->participantCount(); ++i) {
            if (i != attackerIdx && m_state->participant(i).isAlive && m_state->participant(i).isPlayer == attacker.isPlayer) {
                allies.append(i);
            }
        }
        if (!allies.isEmpty()) {
            int allyIdx = allies[QRandomGenerator::global()->bounded(allies.size())];
            CombatParticipant& ally = m_state->participant(allyIdx);
            int damage = qMax(1, attacker.att * attacker.swings * attacker.damageMod / 100);
            if (ally.isDefending) damage = qMax(1, damage / 2);
            ally.hp -= damage;
            if (ally.hp <= 0) {
                ally.hp = 0;
                ally.isAlive = false;
                result = QString("%1 is confused and hits %2 for %3 damage — %4 is slain!")
                    .arg(attacker.name).arg(ally.name).arg(damage).arg(ally.name);
            } else {
                result = QString("%1 is confused and hits %2 for %3 damage!")
                    .arg(attacker.name).arg(ally.name).arg(damage);
            }
            return damage;
        }
    }

    // Dodge: the target avoids the next attack entirely this round.
    if (target.isDodged) {
        target.isDodged = false;  // consumed by the save
        result = QStringLiteral("%1 dodges the attack!").arg(target.name);
        return -1;
    }

    // To-hit. Att/Def in this game's data live on wildly different scales: a
    // monster's raw `def` column runs past 300 while a character's armor
    // defense tops out near 50, and monster rows carry no usable Dexterity at
    // all. A raw `10 + def + level` AC therefore made deep floors impossible to
    // hit in EITHER direction (floor 15 needed a 744 on a d20). Both sides are
    // compressed into a bounded band instead: skill grows with level and
    // dexterity, AC with level and defense. Calibrated to a ~55-85% hit rate at
    // every depth — see the balance tests.
    // Blind reduces to-hit by 5.
    int roll = hitResolved ? 0 : QRandomGenerator::global()->bounded(1, 21);
    int blindPenalty = (attacker.statusFlags & GameConstants::Blinded) ? 5 : 0;
    int toHit = roll + attackerSkill(attacker) - blindPenalty;
    int targetAC = targetArmorClass(target);

    if (!hitResolved && roll == 1) {
        result = QString("%1 fumbles the attack!").arg(attacker.name);
        SoundEffects::instance()->play(SoundEffects::Type::Miss);
        return -1;
    }
    if (hitResolved || roll == 20 || toHit >= targetAC) {
        // Hit: damage = att * swings * damageMod/100 * (1 + levelScale * level / 100)
        double levelMultiplier = 1.0 + (attacker.levelScale * attacker.level) / 100.0;
        int baseDamage = qMax(1, static_cast<int>(attacker.att * attacker.swings * attacker.damageMod / 100.0 * levelMultiplier));
        int damage = baseDamage + QRandomGenerator::global()->bounded(0, 5);
        if (!hitResolved && roll == 20) damage *= 2;  // crit
        // Parry: a parried target takes half damage from this blow.
        if (target.isParried) {
            target.isParried = false;  // consumed by the rescue
            damage = qMax(1, damage / 2);
            target.hp -= damage;
            if (target.hp <= 0) {
                target.hp = 0;
                target.isAlive = false;
                result = QStringLiteral("%1 parries and halves the blow! %2 is slain!")
                    .arg(target.name).arg(target.name);
                SoundEffects::instance()->play(SoundEffects::Type::Hit);
            } else {
                result = QStringLiteral("%1 parries and halves the blow!")
                    .arg(target.name);
                SoundEffects::instance()->play(SoundEffects::Type::Hit);
            }
            return damage;
        }
        if (target.isDefending) damage = qMax(1, damage / 2);  // stance halves damage
        target.hp -= damage;
        if (target.hp <= 0) {
            target.hp = 0;
            target.isAlive = false;
            result = QString("%1 hits %2 for %3 damage — %4 is slain!")
                .arg(attacker.name).arg(target.name).arg(damage).arg(target.name);
            SoundEffects::instance()->play(SoundEffects::Type::Death);
        } else {
            result = QString("%1 hits %2 for %3 damage.")
                .arg(attacker.name).arg(target.name).arg(damage);
            SoundEffects::instance()->play((!hitResolved && roll == 20) ? SoundEffects::Type::CriticalHit : SoundEffects::Type::Hit);
        }
        return damage;
    } else {
        result = QStringLiteral("%1 misses %2 (roll %3 vs AC %4).")
            .arg(attacker.name).arg(target.name).arg(roll).arg(targetAC);
        SoundEffects::instance()->play(SoundEffects::Type::Miss);
        return -1;
    }

    // Dual wield: the attacker may make one extra attack against the same
    // target this turn.
    if (attacker.canDualWield) {
        attacker.canDualWield = false;  // consumed by the extra blow
        int roll2 = QRandomGenerator::global()->bounded(1, 21);
        int blindPenalty2 = (attacker.statusFlags & GameConstants::Blinded) ? 5 : 0;
        int toHit2 = roll2 + attackerSkill(attacker) - blindPenalty2;
        int targetAC2 = targetArmorClass(target);

        if (roll2 == 1) {
            result += QStringLiteral(" The second attack fumbles.");
            SoundEffects::instance()->play(SoundEffects::Type::Miss);
        } else if (roll2 == 20 || toHit2 >= targetAC2) {
            double levelMultiplier2 = 1.0 + (attacker.levelScale * attacker.level) / 100.0;
            int baseDamage2 = qMax(1, static_cast<int>(attacker.att * attacker.swings * attacker.damageMod / 100.0 * levelMultiplier2));
            int damage2 = baseDamage2 + QRandomGenerator::global()->bounded(0, 5);
            if (roll2 == 20) damage2 *= 2;
            if (target.isDefending) damage2 = qMax(1, damage2 / 2);
            target.hp -= damage2;
            if (target.hp <= 0) {
                target.hp = 0;
                target.isAlive = false;
                result += QStringLiteral(" The second attack kills %1 for %2 damage!")
                    .arg(target.name).arg(damage2);
                SoundEffects::instance()->play(SoundEffects::Type::Death);
            } else {
                result += QStringLiteral(" The second attack hits for %1 damage.")
                    .arg(damage2);
                SoundEffects::instance()->play(roll2 == 20 ? SoundEffects::Type::CriticalHit : SoundEffects::Type::Hit);
            }
        } else {
            result += QStringLiteral(" The second attack misses.");
            SoundEffects::instance()->play(SoundEffects::Type::Miss);
        }
    }
}

void CombatActions::defendFor(int actorIdx, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return; }
    if (actorIdx < 0 || actorIdx >= m_state->participantCount()) { result = "No defender"; return; }
    CombatParticipant& defender = m_state->participant(actorIdx);
    defender.hasActed = true;
    // A defensive stance halves all damage taken until the next round.
    defender.isDefending = true;
    result = QString("%1 takes a defensive stance.").arg(defender.name);
}

void CombatActions::defend(QString& result) {
    defendFor(m_engine->currentParticipantIndex(), result);
}

int CombatActions::castSpellFor(int casterIdx, int targetIndex, int spellPower, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return -1; }
    SoundEffects::instance()->play(SoundEffects::Type::SpellCast);
    if (casterIdx < 0 || casterIdx >= m_state->participantCount()) { result = "No caster"; return -1; }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) { result = "Invalid target"; return -1; }

    CombatParticipant& caster = m_state->participant(casterIdx);
    CombatParticipant& target = m_state->participant(targetIndex);
    if (!target.isAlive) { result = "Target is already dead"; return -1; }

    // Spell damage: spellPower + caster.att, mitigated by target resistance (§5).
    int damage = spellPower + caster.att;
    damage = qMax(1, static_cast<int>(damage * (1.0 - qBound(0.0, target.resistances[0], 0.95))));
    target.hp -= damage;
    if (target.hp <= 0) {
        target.hp = 0;
        target.isAlive = false;
        result = QString("%1 casts a spell on %2 for %3 damage — %4 is slain!")
            .arg(caster.name).arg(target.name).arg(damage).arg(target.name);
    } else {
        result = QString("%1 casts a spell on %2 for %3 damage.")
            .arg(caster.name).arg(target.name).arg(damage);
    }
    return damage;
}

int CombatActions::castSpell(int targetIndex, int spellPower, QString& result) {
    return castSpellFor(m_engine->currentParticipantIndex(), targetIndex, spellPower, result);
}

int CombatActions::castSpellAdvanced(int targetIndex, const QString& spellName,
                                     int manaCost, const QString& damageRange,
                                     bool isAoE, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return -1; }
    int casterIdx = m_engine->currentParticipantIndex();
    if (casterIdx < 0) { result = "No caster"; return -1; }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = "Invalid target"; return -1;
    }

    CombatParticipant& caster = m_state->participant(casterIdx);
    CombatParticipant& target = m_state->participant(targetIndex);

    if (!target.isAlive) { result = "Target is already dead"; return -1; }

    // Check mana
    if (caster.mana < manaCost) {
        result = QString("%1 does not have enough mana for %2 (need %3, have %4).")
            .arg(caster.name).arg(spellName).arg(manaCost).arg(caster.mana);
        return -1;
    }

    // Deduct mana
    caster.mana -= manaCost;

    // Parse damage range "min-max"
    int minDmg = 0, maxDmg = 0;
    QStringList parts = damageRange.split('-');
    if (parts.size() == 2) {
        minDmg = parts[0].toInt();
        maxDmg = parts[1].toInt();
    } else {
        minDmg = damageRange.toInt();
        maxDmg = minDmg;
    }
    if (maxDmg < minDmg) maxDmg = minDmg;

    // Roll damage
    int damage = minDmg + QRandomGenerator::global()->bounded(maxDmg - minDmg + 1);

    // Apply damage to target(s)
    int totalDamage = 0;
    QStringList hitNames;

    if (isAoE) {
        // Hit all living participants of the same type as target
        bool targetIsPlayer = target.isPlayer;
        for (int i = 0; i < m_state->participantCount(); ++i) {
            CombatParticipant& p = m_state->participant(i);
            if (p.isAlive && p.isPlayer == targetIsPlayer) {
                p.hp -= damage;
                if (p.hp <= 0) {
                    p.hp = 0;
                    p.isAlive = false;
                }
                totalDamage += damage;
                hitNames.append(p.name);
            }
        }
        result = QString("%1 casts %2 on %3 for %4 damage each!")
            .arg(caster.name).arg(spellName).arg(hitNames.join(", ")).arg(damage);
    } else {
        // Single target
        target.hp -= damage;
        if (target.hp <= 0) {
            target.hp = 0;
            target.isAlive = false;
            result = QString("%1 casts %2 on %3 for %4 damage — %5 is slain!")
                .arg(caster.name).arg(spellName).arg(target.name).arg(damage).arg(target.name);
        } else {
            result = QString("%1 casts %2 on %3 for %4 damage.")
                .arg(caster.name).arg(spellName).arg(target.name).arg(damage);
        }
        totalDamage = damage;
    }

    return totalDamage;
}

int CombatActions::applySpellDamage(int targetIndex, const QString& spellName,
                                    int damage, bool isAoE, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return -1; }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = "Invalid target"; return -1;
    }

    CombatParticipant& target = m_state->participant(targetIndex);
    if (!target.isAlive) { result = "Target is already dead"; return -1; }

    int totalDamage = 0;
    QStringList hitNames;

    if (isAoE) {
        bool targetIsPlayer = target.isPlayer;
        for (int i = 0; i < m_state->participantCount(); ++i) {
            CombatParticipant& p = m_state->participant(i);
            if (p.isAlive && p.isPlayer == targetIsPlayer) {
                int dmg = damage;
                if (p.isDefending) dmg = qMax(1, dmg / 2);
                p.hp -= dmg;
                if (p.hp <= 0) { p.hp = 0; p.isAlive = false; }
                totalDamage += dmg;
                hitNames.append(p.name);
            }
        }
        result = QString("%1 hits %2 for %3 damage each!")
            .arg(spellName).arg(hitNames.join(", ")).arg(damage);
    } else {
        int dmg = damage;
        if (target.isDefending) dmg = qMax(1, dmg / 2);
        target.hp -= dmg;
        if (target.hp <= 0) {
            target.hp = 0;
            target.isAlive = false;
            result = QString("%1 hits %2 for %3 damage — %2 is slain!")
                .arg(spellName).arg(target.name).arg(dmg);
        } else {
            result = QString("%1 hits %2 for %3 damage.")
                .arg(spellName).arg(target.name).arg(dmg);
        }
        totalDamage = dmg;
    }

    return totalDamage;
}

// Applies a spell's damage using the mechanic its school dictates. Fire spells
// splash to extra targets, cold slows, lightning chains, mind stuns/confuses.
int CombatActions::applySpellDamageBySchool(int targetIndex, const QString& spellName,
                                            int damage, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return -1; }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = "Invalid target"; return -1;
    }

    const SpellDef* spell = SpellBook::instance().byName(spellName);

    // Unknown spell: fall back to a plain single-target hit.
    if (!spell) {
        return applySpellDamage(targetIndex, spellName, damage, false, result);
    }

    const SpellMechanics::School school = SpellMechanics::schoolFor(spell->category);
    const bool targetIsPlayer = m_state->participant(targetIndex).isPlayer;

    // Instant Kill/Banish spells: deal massive damage instead of 9999 one-shot.
    if (spell->damage == "Instant Kill" || spell->damage == "Instant Banish") {
        const int casterIdx = m_engine->currentParticipantIndex();
        const int casterLevel = m_state->participant(casterIdx).level;
        const int massiveDmg = qMax(50, casterLevel * 3);
        CombatParticipant& target = m_state->participant(targetIndex);
        target.hp -= massiveDmg;
        if (target.hp <= 0) { target.hp = 0; target.isAlive = false; }
        result = QString("%1 hits %2 for %3 damage!")
            .arg(spellName).arg(target.name).arg(massiveDmg);
        return massiveDmg;
    }

    // --- Fire: area of effect, +10% damage per extra target ---
    if (school == SpellMechanics::School::Fire && SpellMechanics::isAoe(*spell)) {
        const int targets = SpellMechanics::fireTargets(*spell);
        const int bonusPct = SpellMechanics::fireBonusPerTarget(*spell);
        const int perTarget = qMax(1, damage * (100 + bonusPct) / 100);

        int hit = 0;
        int total = 0;
        QStringList names;
        for (int i = 0; i < m_state->participantCount() && hit < targets; ++i) {
            CombatParticipant& p = m_state->participant(i);
            if (!p.isAlive || p.isPlayer != targetIsPlayer) continue;
            int dmg = perTarget;
            if (p.isDefending) dmg = qMax(1, dmg / 2);
            p.hp -= dmg;
            if (p.hp <= 0) { p.hp = 0; p.isAlive = false; }
            total += dmg;
            names.append(p.name);
            hit++;
        }
        result = QString("%1 erupts in fire, hitting %2 for %3 damage each!")
            .arg(spellName).arg(names.join(", ")).arg(perTarget);
        return total;
    }

    // --- Lightning: chains to extra targets, -20% damage per jump ---
    if (school == SpellMechanics::School::Lightning) {
        const int chains = SpellMechanics::lightningChainTargets(*spell);
        if (chains > 0) {
            const int falloff = SpellMechanics::lightningChainFalloff(*spell);
            int total = 0;
            QStringList names;
            int jump = 0;
            int dmg = damage;
            for (int i = 0; i < m_state->participantCount() && jump <= chains; ++i) {
                CombatParticipant& p = m_state->participant(i);
                if (!p.isAlive || p.isPlayer != targetIsPlayer) continue;
                int hitDmg = qMax(1, dmg * (100 - falloff * jump) / 100);
                if (p.isDefending) hitDmg = qMax(1, hitDmg / 2);
                p.hp -= hitDmg;
                if (p.hp <= 0) { p.hp = 0; p.isAlive = false; }
                total += hitDmg;
                names.append(QString("%1 (%2)").arg(p.name).arg(hitDmg));
                jump++;
            }
            result = QString("%1 arcs between %2 for %3 total damage!")
                .arg(spellName).arg(names.join(", ")).arg(total);
            return total;
        }
    }

    // --- Single-target schools (cold slow, mind stun/confuse, plain damage) ---
    CombatParticipant& target = m_state->participant(targetIndex);
    int dmg = damage;
    if (target.isDefending) dmg = qMax(1, dmg / 2);
    target.hp -= dmg;
    bool slain = false;
    if (target.hp <= 0) {
        target.hp = 0;
        target.isAlive = false;
        slain = true;
    }

    QString extra;

    // --- Cold: slow the target ---
    if (school == SpellMechanics::School::Cold) {
        const int turns = SpellMechanics::coldSlowTurns(*spell);
        const int pct = SpellMechanics::coldSlowPercent(*spell);
        // Restore any previous slow before applying a fresh one, so the speed
        // penalty never stacks with itself.
        target.speed += target.slowAmount;
        target.slowAmount = qMax(1, target.speed * pct / 100);
        target.speed = qMax(1, target.speed - target.slowAmount);
        target.slowDuration = turns;
        extra = QString(" %1 is slowed by %2% for %3 rounds!")
            .arg(target.name).arg(pct).arg(turns);
    }

    // --- Mind: stun, with a chance to confuse ---
    if (school == SpellMechanics::School::Mind && !slain) {
        const int stun = SpellMechanics::mindStunTurns(*spell);
        target.stunDuration = qMax(target.stunDuration, stun);
        extra = QString(" %1 is stunned for %2 rounds!").arg(target.name).arg(stun);

        const int confusePct = SpellMechanics::mindConfuseChance(*spell);
        if (QRandomGenerator::global()->bounded(100) < confusePct) {
            target.confusionDuration = qMax(target.confusionDuration, stun + 1);
            extra += QString(" %1 is confused!").arg(target.name);
        }
    }

    if (slain) {
        result = QString("%1 hits %2 for %3 damage — %2 is slain!%4")
            .arg(spellName).arg(target.name).arg(dmg).arg(extra);
    } else {
        result = QString("%1 hits %2 for %3 damage.%4")
            .arg(spellName).arg(target.name).arg(dmg).arg(extra);
    }
    return dmg;
}

int CombatActions::castSpellBySchool(int targetIndex, const QString& spellName, QString& result) {
    const int casterIdx = m_engine ? m_engine->currentParticipantIndex() : -1;
    return castSpellBySchool(casterIdx, targetIndex, spellName, result);
}

// Explicit-caster cast spell: uses the passed caster instead of the turn
// engine's current participant (which may be -1 when the tick engine hasn't
// advanced). Used by the monster AI, which knows its own index.
int CombatActions::castSpellBySchool(int casterIdx, int targetIndex, const QString& spellName, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return -1; }
    if (casterIdx < 0) { result = "No caster"; return -1; }

    const SpellDef* spell = SpellBook::instance().byName(spellName);
    if (!spell) { result = QString("Unknown spell: %1").arg(spellName); return -1; }

    CombatParticipant& caster = m_state->participant(casterIdx);
    if (caster.mana < spell->mana) {
        result = QString("%1 does not have enough mana for %2 (need %3, have %4).")
            .arg(caster.name).arg(spellName).arg(spell->mana).arg(caster.mana);
        return -1;
    }

    // Roll damage from the spell's own range; non-damage spells carry no range.
    int damage = 0;
    if (!spell->damage.isEmpty()) {
        QStringList parts = spell->damage.split('-');
        int minDmg = parts.value(0).toInt();
        int maxDmg = parts.size() == 2 ? parts.value(1).toInt() : minDmg;
        if (maxDmg < minDmg) maxDmg = minDmg;
        damage = minDmg + QRandomGenerator::global()->bounded(maxDmg - minDmg + 1);
    }

    caster.mana -= spell->mana;
    SoundEffects::instance()->play(SoundEffects::Type::SpellCast);

    // A control-only spell (no damage) still applies its mechanic.
    if (damage <= 0) {
        return applySpellDamageBySchool(targetIndex, spellName, 0, result);
    }
    return applySpellDamageBySchool(targetIndex, spellName, damage, result);
}

int CombatActions::castHeal(int targetIndex, int healAmount, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return -1; }
    int casterIdx = m_engine->currentParticipantIndex();
    if (casterIdx < 0) { result = "No caster"; return -1; }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = "Invalid target"; return -1;
    }

    CombatParticipant& caster = m_state->participant(casterIdx);
    CombatParticipant& target = m_state->participant(targetIndex);

    if (!target.isAlive) { result = "Target is already dead"; return -1; }

    int actualHeal = qMin(healAmount, target.maxHp - target.hp);
    target.hp += actualHeal;

    result = QString("%1 heals %2 for %3 HP.")
        .arg(caster.name).arg(target.name).arg(actualHeal);
    return actualHeal;
}

bool CombatActions::hasEnoughMana(int manaCost) const {
    if (!m_state || !m_engine) return false;
    int casterIdx = m_engine->currentParticipantIndex();
    if (casterIdx < 0) return false;
    return m_state->participant(casterIdx).mana >= manaCost;
}

void CombatActions::applyStatus(int targetIndex, uint statusFlag, int duration, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return; }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = "Invalid target"; return;
    }

    CombatParticipant& target = m_state->participant(targetIndex);
    target.statusFlags |= statusFlag;

    // Set duration based on status type
    if (statusFlag & GameConstants::Poisoned) {
        target.poisonDuration = duration;
    } else if (statusFlag & GameConstants::Blinded) {
        target.blindDuration = duration;
    } else if (statusFlag & GameConstants::OnFire) {
        target.fireDuration = duration;
    }

    QString statusName;
    if (statusFlag & GameConstants::Poisoned) statusName = "Poisoned";
    else if (statusFlag & GameConstants::Blinded) statusName = "Blinded";
    else if (statusFlag & GameConstants::OnFire) statusName = "On Fire";
    else statusName = "Affected";

    result = QString("%1 is now %2 for %3 rounds!")
        .arg(target.name).arg(statusName).arg(duration);
}

bool CombatActions::hasStatus(int index, uint statusFlag) const {
    if (!m_state || index < 0 || index >= m_state->participantCount()) return false;
    return (m_state->participant(index).statusFlags & statusFlag) != 0;
}

int CombatActions::getStatusDuration(int index, uint statusFlag) const {
    if (!m_state || index < 0 || index >= m_state->participantCount()) return 0;
    const CombatParticipant& p = m_state->participant(index);
    if (statusFlag & GameConstants::Poisoned) return p.poisonDuration;
    if (statusFlag & GameConstants::Blinded) return p.blindDuration;
    if (statusFlag & GameConstants::OnFire) return p.fireDuration;
    return 0;
}

QStringList CombatActions::tickStatusEffects() {
    QStringList messages;
    if (!m_state) return messages;

    for (int i = 0; i < m_state->participantCount(); ++i) {
        CombatParticipant& p = m_state->participant(i);
        if (!p.isAlive) continue;

        // Poison DoT: 1-3 damage per round
        if (p.statusFlags & GameConstants::Poisoned) {
            int damage = 1 + QRandomGenerator::global()->bounded(3);
            p.hp -= damage;
            messages.append(QString("%1 takes %2 poison damage!").arg(p.name).arg(damage));
            if (p.hp <= 0) {
                p.hp = 0;
                p.isAlive = false;
                messages.append(QString("%1 dies from poison!").arg(p.name));
                continue;
            }
            p.poisonDuration--;
            if (p.poisonDuration <= 0) {
                p.statusFlags &= ~GameConstants::Poisoned;
                messages.append(QString("%1 is no longer poisoned.").arg(p.name));
            }
        }

        // On Fire DoT: 2-5 damage per round
        if (p.statusFlags & GameConstants::OnFire) {
            int damage = 2 + QRandomGenerator::global()->bounded(4);
            p.hp -= damage;
            messages.append(QString("%1 takes %2 fire damage!").arg(p.name).arg(damage));
            if (p.hp <= 0) {
                p.hp = 0;
                p.isAlive = false;
                messages.append(QString("%1 dies from fire!").arg(p.name));
                continue;
            }
            p.fireDuration--;
            if (p.fireDuration <= 0) {
                p.statusFlags &= ~GameConstants::OnFire;
                messages.append(QString("%1 is no longer on fire.").arg(p.name));
            }
        }

        // Blind duration
        if (p.statusFlags & GameConstants::Blinded) {
            p.blindDuration--;
            if (p.blindDuration <= 0) {
                p.statusFlags &= ~GameConstants::Blinded;
                messages.append(QString("%1 is no longer blinded.").arg(p.name));
            }
        }

        // Confusion duration
        if (p.confusionDuration > 0) {
            p.confusionDuration--;
            if (p.confusionDuration <= 0) {
                messages.append(QString("%1 is no longer confused.").arg(p.name));
            }
        }

        // Cold slow: the speed penalty is restored when it expires.
        if (p.slowDuration > 0) {
            p.slowDuration--;
            if (p.slowDuration <= 0) {
                p.speed += p.slowAmount;
                p.slowAmount = 0;
                messages.append(QString("%1 is no longer slowed.").arg(p.name));
            }
        }

        // Mind stun: the participant loses its turn while it lasts.
        if (p.stunDuration > 0) {
            p.stunDuration--;
            if (p.stunDuration <= 0) {
                messages.append(QString("%1 recovers from the stun.").arg(p.name));
            }
        }

        // Regeneration: monsters with canRegenerate heal each round.
        if (p.canRegenerate && p.isAlive && p.hp < p.maxHp) {
            int heal = qMin(p.regenerateAmount, p.maxHp - p.hp);
            p.hp += heal;
            messages.append(QString("%1 regenerates %2 HP.").arg(p.name).arg(heal));
        }
    }

    return messages;
}

bool CombatActions::isBlinded(int index) const {
    return hasStatus(index, GameConstants::Blinded);
}

bool CombatActions::isConfused(int index) const {
    if (!m_state || index < 0 || index >= m_state->participantCount()) return false;
    return m_state->participant(index).confusionDuration > 0;
}

bool CombatActions::isPoisoned(int index) const {
    return hasStatus(index, GameConstants::Poisoned);
}

bool CombatActions::isOnFire(int index) const {
    return hasStatus(index, GameConstants::OnFire);
}

void CombatActions::cureStatus(int targetIndex, uint statusFlag, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return; }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = "Invalid target"; return;
    }

    CombatParticipant& target = m_state->participant(targetIndex);
    if ((target.statusFlags & statusFlag) == 0) {
        result = QString("%1 is not affected.").arg(target.name);
        return;
    }

    target.statusFlags &= ~statusFlag;
    if (statusFlag & GameConstants::Poisoned) target.poisonDuration = 0;
    if (statusFlag & GameConstants::Blinded) target.blindDuration = 0;
    if (statusFlag & GameConstants::OnFire) target.fireDuration = 0;

    QString statusName;
    if (statusFlag & GameConstants::Poisoned) statusName = "poisoned";
    else if (statusFlag & GameConstants::Blinded) statusName = "blinded";
    else if (statusFlag & GameConstants::OnFire) statusName = "on fire";
    else statusName = "affected";

    result = QString("%1 is no longer %2.").arg(target.name).arg(statusName);
}

bool CombatActions::useItem(int itemIndex, Character& user, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return false; }
    return useItemFor(m_engine->currentParticipantIndex(), itemIndex, user, result);
}

bool CombatActions::useItemFor(int actorIdx, int itemIndex, Character& user, QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return false; }
    if (actorIdx < 0 || actorIdx >= m_state->participantCount()) { result = "No user"; return false; }

    if (itemIndex < 0 || itemIndex >= user.inventory.size()) {
        result = "No such item.";
        return false;
    }

    const QString itemName = user.inventory[itemIndex].name;
    const QString lower = itemName.toLower();

    // Resolve the effect on the combat participant, then consume the item via
    // Character::useConsumable so inventory HP/charges stay authoritative.
    CombatParticipant& participant = m_state->participant(actorIdx);

    if (lower.contains("healing") || lower.contains("health")) {
        const ItemDef* def = ItemDatabase::instance().byName(itemName);
        int healAmount = 10 + (def ? def->spellLvl * 5 : 0);
        int actual = qMin(healAmount, participant.maxHp - participant.hp);
        participant.hp += actual;
        result = QString("%1 uses %2 and restores %3 HP.")
                     .arg(participant.name).arg(itemName).arg(actual);
    } else if (lower.contains("mana")) {
        const ItemDef* def = ItemDatabase::instance().byName(itemName);
        int manaAmount = 10 + (def ? def->spellLvl * 5 : 0);
        int actual = qMin(manaAmount, participant.maxMana - participant.mana);
        participant.mana += actual;
        result = QString("%1 uses %2 and restores %3 mana.")
                     .arg(participant.name).arg(itemName).arg(actual);
    } else if (lower.contains("cure") || lower.contains("poison")) {
        bool had = (participant.statusFlags & GameConstants::Poisoned) != 0;
        participant.statusFlags &= ~GameConstants::Poisoned;
        participant.poisonDuration = 0;
        result = had ? QString("%1 uses %2 — the poison is cured.")
                           .arg(participant.name).arg(itemName)
                     : QString("%1 uses %2 — nothing to cure.")
                           .arg(participant.name).arg(itemName);
    } else {
        result = QString("%1 uses %2.").arg(participant.name).arg(itemName);
    }

    // Consume: apply the real inventory effect (decrements charges / removes).
    QString effect;
    user.useConsumable(itemIndex, effect);

    participant.hasActed = true;
    return true;
}

bool CombatActions::flee(QString& result) {
    if (!m_state || !m_engine) { result = "No combat"; return false; }
    int idx = m_engine->currentParticipantIndex();
    if (idx < 0) { result = "No fleer"; return false; }

    CombatParticipant& fleer = m_state->participant(idx);

    // Flee roll: d20 + speed vs a base of 12, adjusted by the pursuers. A
    // faster pack is harder to outrun and being surrounded is harder still,
    // but the speed term is capped so an extreme gap does not make escape
    // impossible outright.
    int roll = QRandomGenerator::global()->bounded(1, 21);
    int fastestPursuer = 0;
    int pursuers = 0;
    for (int i = 0; i < m_state->participantCount(); ++i) {
        const CombatParticipant& p = m_state->participant(i);
        if (p.isAlive && p.isPlayer != fleer.isPlayer) {
            fastestPursuer = qMax(fastestPursuer, p.speed);
            pursuers++;
        }
    }
    int speedGap = qMax(0, fastestPursuer - fleer.speed);
    int escapeTarget = 12 + qMin(8, speedGap / 5) + qMax(0, pursuers - 1) * 2;
    int fleeRoll = roll + fleer.speed;

    if (fleeRoll >= escapeTarget) {
        // A fleeing monster leaves the fight for good; a fleeing player is
        // handled by the caller (the combat UI closes), so it must not be
        // marked dead here.
        if (!fleer.isPlayer) {
            fleer.hasFled = true;
            fleer.isAlive = false;
        }
        result = QString("%1 flees successfully!").arg(fleer.name);
        return true;
    } else {
        result = QString("%1 fails to flee!").arg(fleer.name);
        return false;
    }
}

// Skill check implementations ----------------------------------------------
CombatActions::SkillCheckResult CombatActions::skillCheck(int skillId, int targetIndex, int difficulty,
                                           QString& result) const {
    if (!m_state || !m_engine) {
        result = QStringLiteral("No combat");
        return CombatActions::SkillCheckResult::Failure;
    }
    int actorIdx = m_engine->currentParticipantIndex();
    if (actorIdx < 0) {
        result = QStringLiteral("No actor");
        return CombatActions::SkillCheckResult::Failure;
    }
    const CombatParticipant& actor = m_state->participant(actorIdx);
    int mod = m_state->skillMod(skillId, actorIdx);
    int roll = QRandomGenerator::global()->bounded(1, 21);
    int total = roll + mod;
    bool success = total >= difficulty;
    bool partial = total >= (difficulty - 5);
    CombatActions::SkillCheckResult res = success ? CombatActions::SkillCheckResult::Success
                                   : (partial ? CombatActions::SkillCheckResult::PartialSuccess
                                             : CombatActions::SkillCheckResult::Failure);

    result = QStringLiteral("%1 makes a %2 check (skill level %3, dex mod %4) — roll %5 "
                            "vs difficulty %6: %7")
                 .arg(actor.name)
                 .arg(m_state->skillNameForId(skillId))
                 .arg(mod)
                 .arg(qMax(0, (actor.dex - 10) / 2))
                 .arg(roll)
                 .arg(difficulty)
                 .arg(res == CombatActions::SkillCheckResult::Success ? QStringLiteral("SUCCESS")
                        : (res == CombatActions::SkillCheckResult::PartialSuccess
                               ? QStringLiteral("PARTIAL SUCCESS")
                               : QStringLiteral("FAILURE")));

    return res;
}

CombatActions::SkillCheckResult CombatActions::skillCheck(const QString& skillName, int targetIndex,
                                           int difficulty, QString& result) const {
    const QVector<SkillDef>& defs = skillDefs();
    int skillId = -1;
    for (int i = 0; i < defs.size(); ++i) {
        if (defs[i].name == skillName) {
            skillId = i;
            break;
        }
    }
    if (skillId < 0) {
        result = QStringLiteral("Unknown skill: %1").arg(skillName);
        return CombatActions::SkillCheckResult::Failure;
    }
    return skillCheck(skillId, targetIndex, difficulty, result);
}

// Explicit-actor skill check: uses the passed actor instead of the turn
// engine's current participant (which may be -1 when the tick engine hasn't
// advanced). Used by the monster AI, which knows its own index.
CombatActions::SkillCheckResult CombatActions::skillCheck(int skillId, int actorIdx, int targetIndex,
                                            int difficulty, QString& result) const {
    if (!m_state || !m_engine) {
        result = QStringLiteral("No combat");
        return CombatActions::SkillCheckResult::Failure;
    }
    if (actorIdx < 0 || actorIdx >= m_state->participantCount()) {
        result = QStringLiteral("No actor");
        return CombatActions::SkillCheckResult::Failure;
    }
    const CombatParticipant& actor = m_state->participant(actorIdx);
    int mod = m_state->skillMod(skillId, actorIdx);
    int roll = QRandomGenerator::global()->bounded(1, 21);
    int total = roll + mod;
    bool success = total >= difficulty;
    bool partial = total >= (difficulty - 5);
    CombatActions::SkillCheckResult res = success ? CombatActions::SkillCheckResult::Success
                                   : (partial ? CombatActions::SkillCheckResult::PartialSuccess
                                             : CombatActions::SkillCheckResult::Failure);
    result = QStringLiteral("%1 makes a %2 check (skill level %3, dex mod %4) — roll %5 "
                            "vs difficulty %6: %7")
                 .arg(actor.name)
                 .arg(m_state->skillNameForId(skillId))
                 .arg(mod)
                 .arg(qMax(0, (actor.dex - 10) / 2))
                 .arg(roll)
                 .arg(difficulty)
                 .arg(res == CombatActions::SkillCheckResult::Success ? QStringLiteral("SUCCESS")
                        : (res == CombatActions::SkillCheckResult::PartialSuccess
                               ? QStringLiteral("PARTIAL SUCCESS")
                               : QStringLiteral("FAILURE")));
    return res;
}

CombatActions::SkillCheckResult CombatActions::skillCheck(const QString& skillName, int actorIdx, int targetIndex,
                                           int difficulty, QString& result) const {
    const QVector<SkillDef>& defs = skillDefs();
    int skillId = -1;
    for (int i = 0; i < defs.size(); ++i) {
        if (defs[i].name == skillName) {
            skillId = i;
            break;
        }
    }
    if (skillId < 0) {
        result = QStringLiteral("Unknown skill: %1").arg(skillName);
        return CombatActions::SkillCheckResult::Failure;
    }
    return skillCheck(skillId, actorIdx, targetIndex, difficulty, result);
}

bool CombatActions::disarmTrap(int targetIndex, int difficulty, QString& result) const {
    const QVector<SkillDef>& defs = skillDefs();
    int thieveryId = -1;
    for (int i = 0; i < defs.size(); ++i) {
        if (defs[i].name == QStringLiteral("Thievery")) {
            thieveryId = i;
            break;
        }
    }
    if (thieveryId < 0) {
        result = QStringLiteral("Thievery skill not found in skill database");
        return false;
    }
    CombatActions::SkillCheckResult res = skillCheck(thieveryId, targetIndex, difficulty, result);
    return res == CombatActions::SkillCheckResult::Success;
}

// ---- Skill feat and maneuver checks -------------------------------------------------

int CombatActions::skillIdForName(const QString& skillName) const {
    const QVector<SkillDef>& defs = skillDefs();
    for (int i = 0; i < defs.size(); ++i) {
        if (defs[i].name == skillName) {
            return i;
        }
    }
    return -1;
}

CombatActions::SkillCheckResult CombatActions::parry(int targetIndex, int difficulty, QString& result) const {
    // The defender at targetIndex rolls Parry against the incoming difficulty.
    // On success the defender is marked parried: the next hit on them is
    // halved for the rest of the round.
    if (!m_state || !m_engine) {
        result = QStringLiteral("No combat");
        return SkillCheckResult::Failure;
    }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = QStringLiteral("Invalid target");
        return SkillCheckResult::Failure;
    }
    const CombatParticipant& defender = m_state->participant(targetIndex);
    if (!defender.isAlive) {
        result = QStringLiteral("Target is already dead");
        return SkillCheckResult::Failure;
    }
    const int skillId = skillIdForName(QStringLiteral("Parry"));
    if (skillId < 0) {
        result = QStringLiteral("Parry skill not found in skill database");
        return SkillCheckResult::Failure;
    }
    int mod = m_state->skillMod(skillId, targetIndex);
    int roll = QRandomGenerator::global()->bounded(1, 21);
    int total = roll + mod;
    bool success = total >= difficulty;
    bool partial = total >= (difficulty - 5);
    SkillCheckResult res = success ? SkillCheckResult::Success
                             : (partial ? SkillCheckResult::PartialSuccess
                                       : SkillCheckResult::Failure);
    result = QStringLiteral("%1 makes a %2 check (skill level %3, dex mod %4) — roll %5 "
                            "vs difficulty %6: %7")
                 .arg(defender.name)
                 .arg(m_state->skillNameForId(skillId))
                 .arg(mod)
                 .arg(qMax(0, (defender.dex - 10) / 2))
                 .arg(roll)
                 .arg(difficulty)
                 .arg(res == SkillCheckResult::Success ? QStringLiteral("SUCCESS")
                           : (res == SkillCheckResult::PartialSuccess
                                  ? QStringLiteral("PARTIAL SUCCESS")
                                  : QStringLiteral("FAILURE")));
    if (res == SkillCheckResult::Success) {
        CombatParticipant& defenderRef = m_state->participant(targetIndex);
        defenderRef.isParried = true;
    }
    return res;
}

CombatActions::SkillCheckResult CombatActions::dodge(int targetIndex, int difficulty, QString& result) const {
    // The defender at targetIndex rolls Dodge against the incoming difficulty.
    // On success the defender is marked dodging: the next attack on them misses.
    if (!m_state || !m_engine) {
        result = QStringLiteral("No combat");
        return SkillCheckResult::Failure;
    }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = QStringLiteral("Invalid target");
        return SkillCheckResult::Failure;
    }
    const CombatParticipant& defender = m_state->participant(targetIndex);
    if (!defender.isAlive) {
        result = QStringLiteral("Target is already dead");
        return SkillCheckResult::Failure;
    }
    const int skillId = skillIdForName(QStringLiteral("Dodge"));
    if (skillId < 0) {
        result = QStringLiteral("Dodge skill not found in skill database");
        return SkillCheckResult::Failure;
    }
    int mod = m_state->skillMod(skillId, targetIndex);
    int roll = QRandomGenerator::global()->bounded(1, 21);
    int total = roll + mod;
    bool success = total >= difficulty;
    bool partial = total >= (difficulty - 5);
    SkillCheckResult res = success ? SkillCheckResult::Success
                             : (partial ? SkillCheckResult::PartialSuccess
                                       : SkillCheckResult::Failure);
    result = QStringLiteral("%1 makes a %2 check (skill level %3, dex mod %4) — roll %5 "
                            "vs difficulty %6: %7")
                 .arg(defender.name)
                 .arg(m_state->skillNameForId(skillId))
                 .arg(mod)
                 .arg(qMax(0, (defender.dex - 10) / 2))
                 .arg(roll)
                 .arg(difficulty)
                 .arg(res == SkillCheckResult::Success ? QStringLiteral("SUCCESS")
                           : (res == SkillCheckResult::PartialSuccess
                                  ? QStringLiteral("PARTIAL SUCCESS")
                                  : QStringLiteral("FAILURE")));
    if (res == SkillCheckResult::Success) {
        CombatParticipant& defenderRef = m_state->participant(targetIndex);
        defenderRef.isDodged = true;
    }
    return res;
}

CombatActions::SkillCheckResult CombatActions::dualWield(int targetIndex, int difficulty, QString& result) const {
    // The current actor rolls DualWield; on success they may spend the
    // dual-wield ready to make one extra attack against the same target this
    // turn.
    if (!m_state || !m_engine) {
        result = QStringLiteral("No combat");
        return SkillCheckResult::Failure;
    }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = QStringLiteral("Invalid target");
        return SkillCheckResult::Failure;
    }
    const int actorIdx = m_engine->currentParticipantIndex();
    if (actorIdx < 0) {
        result = QStringLiteral("No actor");
        return SkillCheckResult::Failure;
    }
    const CombatParticipant& actor = m_state->participant(actorIdx);
    if (!actor.isAlive) {
        result = QStringLiteral("Actor is already dead");
        return SkillCheckResult::Failure;
    }
    SkillCheckResult res = skillCheck(skillIdForName(QStringLiteral("DualWield")),
                                       targetIndex, difficulty, result);
    if (res == SkillCheckResult::Success) {
        CombatParticipant& actorRef = m_state->participant(actorIdx);
        actorRef.canDualWield = true;
    }
    return res;
}

CombatActions::SkillCheckResult CombatActions::shieldBash(int targetIndex, int difficulty, QString& result) const {
    // The current actor rolls ShieldBash against the target; on success the
    // target is bashed for 1d6 and stunned for one round.
    if (!m_state || !m_engine) {
        result = QStringLiteral("No combat");
        return SkillCheckResult::Failure;
    }
    if (targetIndex < 0 || targetIndex >= m_state->participantCount()) {
        result = QStringLiteral("Invalid target");
        return SkillCheckResult::Failure;
    }
    const CombatParticipant& target = m_state->participant(targetIndex);
    if (!target.isAlive) {
        result = QStringLiteral("Target is already dead");
        return SkillCheckResult::Failure;
    }
    const int actorIdx = m_engine->currentParticipantIndex();
    if (actorIdx < 0) {
        result = QStringLiteral("No actor");
        return SkillCheckResult::Failure;
    }
    const CombatParticipant& actor = m_state->participant(actorIdx);
    if (!actor.isAlive) {
        result = QStringLiteral("Actor is already dead");
        return SkillCheckResult::Failure;
    }
    SkillCheckResult res = skillCheck(skillIdForName(QStringLiteral("ShieldBash")),
                                       targetIndex, difficulty, result);
    if (res == SkillCheckResult::Success) {
        CombatParticipant& targetRef = m_state->participant(targetIndex);
        const int bashDamage = 1 + QRandomGenerator::global()->bounded(6);
        targetRef.hp -= bashDamage;
        if (targetRef.hp <= 0) {
            targetRef.hp = 0;
            targetRef.isAlive = false;
            result = QStringLiteral("%1 is bashed by %2 for %3 damage and knocked prone!")
                .arg(target.name).arg(actor.name).arg(bashDamage);
            SoundEffects::instance()->play(SoundEffects::Type::Hit);
        } else {
            targetRef.stunDuration = 1;
            result = QStringLiteral("%1 is bashed by %2 for %3 damage and stunned for a round!")
                .arg(target.name).arg(actor.name).arg(bashDamage);
            SoundEffects::instance()->play(SoundEffects::Type::Hit);
        }
    }
    return res;
}
