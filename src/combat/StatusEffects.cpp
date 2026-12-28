#include "StatusEffects.h"

#include "CombatState.h"
#include "src/core/GameConstants.h"

#include <QRandomGenerator>

namespace {

StatusEffect* find(QVector<StatusEffect>& list, StatusType type)
{
    for (auto& e : list)
        if (e.type == type) return &e;
    return nullptr;
}

const StatusEffect* find(const QVector<StatusEffect>& list, StatusType type)
{
    for (const auto& e : list)
        if (e.type == type) return &e;
    return nullptr;
}

void erase(QVector<StatusEffect>& list, StatusType type)
{
    for (auto it = list.begin(); it != list.end(); ++it) {
        if (it->type == type) {
            list.erase(it);
            return;
        }
    }
}

void setOrAppend(QVector<StatusEffect>& list, StatusType type, int remaining)
{
    if (auto* e = find(list, type))
        e->remainingRounds = remaining;
    else
        list.push_back({type, remaining, 0});
}

} // namespace

bool statusfx::has(const CombatParticipant& p, StatusType type)
{
    return find(p.statusEffects, type) != nullptr;
}

int statusfx::remaining(const CombatParticipant& p, StatusType type)
{
    const StatusEffect* e = find(p.statusEffects, type);
    return e ? e->remainingRounds : 0;
}

int statusfx::magnitude(const CombatParticipant& p, StatusType type)
{
    const StatusEffect* e = find(p.statusEffects, type);
    return e ? e->magnitude : 0;
}

void statusfx::apply(CombatParticipant& p, StatusType type, int duration, int magnitude)
{
    switch (type) {
    case StatusType::Slow:
        applySlow(p, duration, magnitude);
        return;
    case StatusType::Poison:
    case StatusType::Blind:
    case StatusType::Fire: {
        if (auto* e = find(p.statusEffects, type)) {
            e->remainingRounds = duration;
            e->magnitude = 0;
        } else {
            p.statusEffects.push_back({type, duration, 0});
        }
        break;
    }
    case StatusType::Confused:
    case StatusType::Stun: {
        const int next = qMax(remaining(p, type), duration);
        setOrAppend(p.statusEffects, type, next);
        break;
    }
    case StatusType::Count:
        return;
    }
    syncLegacy(p);
}

void statusfx::applySlow(CombatParticipant& p, int turns, int percent)
{
    // Restore the previous slow before re-applying, so the speed penalty never
    // stacks with itself (matches the old spell path).
    if (auto* old = find(p.statusEffects, StatusType::Slow))
        p.speed += old->magnitude;

    const int amount = qMax(1, p.speed * percent / 100);
    p.speed = qMax(1, p.speed - amount);

    if (auto* old = find(p.statusEffects, StatusType::Slow)) {
        old->remainingRounds = turns;
        old->magnitude = amount;
    } else {
        p.statusEffects.push_back({StatusType::Slow, turns, amount});
    }
    syncLegacy(p);
}

void statusfx::applyStun(CombatParticipant& p, int turns)
{
    setOrAppend(p.statusEffects, StatusType::Stun, qMax(remaining(p, StatusType::Stun), turns));
    syncLegacy(p);
}

void statusfx::applyStunExact(CombatParticipant& p, int turns)
{
    setOrAppend(p.statusEffects, StatusType::Stun, turns);
    syncLegacy(p);
}

void statusfx::applyConfuse(CombatParticipant& p, int turns)
{
    setOrAppend(p.statusEffects, StatusType::Confused, qMax(remaining(p, StatusType::Confused), turns));
    syncLegacy(p);
}

bool statusfx::remove(CombatParticipant& p, StatusType type)
{
    if (!find(p.statusEffects, type))
        return false;
    if (type == StatusType::Slow) {
        // Removing outside the tick must not leave the target slowed with no
        // record of it; the tick restores speed before erasing.
        p.speed += find(p.statusEffects, StatusType::Slow)->magnitude;
    }
    erase(p.statusEffects, type);
    syncLegacy(p);
    return true;
}

namespace {

// Damage over time, in the old order: poison (1-3), fire (2-5). Returns true
// if the target died; the effect is left in place on death, matching the old
// behaviour (the participant is dead and tick skips it).
bool tickDamage(CombatParticipant& p, StatusType type, const char* label, int minDmg,
                int maxDmg, const char* expireWord, QStringList& messages,
                QRandomGenerator& rng)
{
    StatusEffect* e = find(p.statusEffects, type);
    if (!e)
        return false;

    const int dmg = minDmg + rng.bounded(maxDmg - minDmg + 1);
    p.hp -= dmg;
    messages << QString("%1 takes %2 %3 damage!").arg(p.name).arg(dmg).arg(label);

    if (p.hp <= 0) {
        p.hp = 0;
        p.isAlive = false;
        messages << QString("%1 dies from %2!").arg(p.name).arg(label);
        return true;
    }

    e->remainingRounds--;
    if (e->remainingRounds <= 0) {
        erase(p.statusEffects, type);
        messages << QString("%1 is no longer %2.").arg(p.name).arg(expireWord);
    }
    return false;
}

} // namespace

void statusfx::tick(CombatParticipant& p, QStringList& messages, QRandomGenerator& rng)
{
    if (!p.isAlive)
        return;

    if (tickDamage(p, StatusType::Poison, "poison", 1, 3, "poisoned", messages, rng)) {
        syncLegacy(p);
        return; // old code skipped the rest of the participant on death
    }

    if (tickDamage(p, StatusType::Fire, "fire", 2, 5, "on fire", messages, rng)) {
        syncLegacy(p);
        return;
    }

    if (StatusEffect* e = find(p.statusEffects, StatusType::Blind)) {
        e->remainingRounds--;
        if (e->remainingRounds <= 0) {
            erase(p.statusEffects, StatusType::Blind);
            messages << QString("%1 is no longer blinded.").arg(p.name);
        }
    }

    if (StatusEffect* e = find(p.statusEffects, StatusType::Confused)) {
        e->remainingRounds--;
        if (e->remainingRounds <= 0) {
            erase(p.statusEffects, StatusType::Confused);
            messages << QString("%1 is no longer confused.").arg(p.name);
        }
    }

    if (StatusEffect* e = find(p.statusEffects, StatusType::Slow)) {
        e->remainingRounds--;
        if (e->remainingRounds <= 0) {
            p.speed += e->magnitude;
            e->magnitude = 0;
            erase(p.statusEffects, StatusType::Slow);
            messages << QString("%1 is no longer slowed.").arg(p.name);
        }
    }

    if (StatusEffect* e = find(p.statusEffects, StatusType::Stun)) {
        e->remainingRounds--;
        if (e->remainingRounds <= 0) {
            erase(p.statusEffects, StatusType::Stun);
            messages << QString("%1 recovers from the stun.").arg(p.name);
        }
    }

    if (p.canRegenerate && p.hp < p.maxHp) {
        const int heal = qMin(p.regenerateAmount, p.maxHp - p.hp);
        p.hp += heal;
        messages << QString("%1 regenerates %2 HP.").arg(p.name).arg(heal);
    }

    syncLegacy(p);
}

// Game path: keeps the historical global RNG for existing callers.
void statusfx::tick(CombatParticipant& p, QStringList& messages)
{
    tick(p, messages, *QRandomGenerator::global());
}

void statusfx::importLegacy(CombatParticipant& p)
{
    if (!p.statusEffects.isEmpty())
        return;

    auto addBit = [&](StatusType type, uint bit, int duration) {
        if ((p.statusFlags & bit) || duration > 0)
            p.statusEffects.push_back({type, duration, 0});
    };
    addBit(StatusType::Poison, GameConstants::Poisoned, p.poisonDuration);
    addBit(StatusType::Blind, GameConstants::Blinded, p.blindDuration);
    addBit(StatusType::Fire, GameConstants::OnFire, p.fireDuration);

    if (p.confusionDuration > 0)
        p.statusEffects.push_back({StatusType::Confused, p.confusionDuration, 0});
    if (p.stunDuration > 0)
        p.statusEffects.push_back({StatusType::Stun, p.stunDuration, 0});
    if (p.slowDuration > 0)
        p.statusEffects.push_back({StatusType::Slow, p.slowDuration, p.slowAmount});
}

void statusfx::syncLegacy(CombatParticipant& p)
{
    uint flags = p.statusFlags & ~(uint(GameConstants::Poisoned) | uint(GameConstants::Blinded) |
                                  uint(GameConstants::OnFire));
    int poison = 0, blind = 0, fire = 0, confuse = 0, slow = 0, stun = 0, slowAmount = 0;

    for (const auto& e : p.statusEffects) {
        switch (e.type) {
        case StatusType::Poison:
            flags |= GameConstants::Poisoned;
            poison = e.remainingRounds;
            break;
        case StatusType::Blind:
            flags |= GameConstants::Blinded;
            blind = e.remainingRounds;
            break;
        case StatusType::Fire:
            flags |= GameConstants::OnFire;
            fire = e.remainingRounds;
            break;
        case StatusType::Confused:
            confuse = e.remainingRounds;
            break;
        case StatusType::Slow:
            slow = e.remainingRounds;
            slowAmount = e.magnitude;
            break;
        case StatusType::Stun:
            stun = e.remainingRounds;
            break;
        case StatusType::Count:
            break;
        }
    }

    p.statusFlags = flags;
    p.poisonDuration = poison;
    p.blindDuration = blind;
    p.fireDuration = fire;
    p.confusionDuration = confuse;
    p.slowDuration = slow;
    p.slowAmount = slowAmount;
    p.stunDuration = stun;
}
