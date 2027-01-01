#ifndef COMBATACTIONS_H
#define COMBATACTIONS_H

#include "CombatState.h"
#include "TurnEngine.h"
#include "character.h"
#include <QRandomGenerator>
#include <QString>

// Combat actions a player can take. Pure logic — no Qt UI dependency.
// Each action modifies CombatState/TurnEngine and returns a result string.
class CombatActions {
public:
    CombatActions(CombatState* state, TurnEngine* engine);

    // Result of a skill check.
    enum class SkillCheckResult { Success, PartialSuccess, Failure };

    // Roll a skill check for the current participant using the skill identified
    // by skillId, against the given difficulty. Sets result to a human-readable
    // message. Returns the result.
    SkillCheckResult skillCheck(int skillId, int targetIndex, int difficulty,
                                QString& result) const;

    // Convenience overload taking a skill name.
        SkillCheckResult skillCheck(const QString& skillName, int targetIndex,
                                   int difficulty, QString& result) const;

        // Explicit-actor overloads: use the passed actor instead of the turn
        // engine's current participant (which may be -1 when the tick engine
        // hasn't advanced). Used by the monster AI, which knows its own index.
        SkillCheckResult skillCheck(const QString& skillName, int actorIdx, int targetIndex,
                                   int difficulty, QString& result) const;
        SkillCheckResult skillCheck(int skillId, int actorIdx, int targetIndex,
                                   int difficulty, QString& result) const;

    // Attempt to disarm a trap. Uses the Thievery skill (skill id from
    // src/skill/SkillDatabase). Returns true on success. Sets result message.
    bool disarmTrap(int targetIndex, int difficulty, QString& result) const;

    // Search for hidden items, tracks, and secrets. Returns true on success.
    // Sets result message.
    bool search(int targetIndex, int difficulty, QString& result) const;

    // Forage for food and water from the environment. Returns true on success.
    // Sets result message.
    bool forage(int difficulty, QString& result) const;

    // Attack: current participant attacks target at targetIndex.
    // Returns damage dealt, or -1 on miss/failure.
    // hitResolved=true skips the to-hit roll (and the nat-1 fumble / nat-20
    // crit) and applies a hit the caller already confirmed — used by enemy
    // actions that resolve the hit through skillCheck() instead. Default false
    // keeps the classic to-hit behaviour for every existing caller.
    int attack(int targetIndex, QString& result, bool hitResolved = false);

    // Explicit-actor variants for the tick engine (design §4/§5): same
    // behaviour but the attacker/caster is given by index instead of the
    // turn's current participant, so a tick can drive players, companions
    // and monsters uniformly. attackFor uses the new §5 formula (clamped hit,
    // size mod, crit 2-4x, backstab, resistances, guild combat).
    int attackFor(int attackerIdx, int targetIndex, QString& result, bool hitResolved = false);
    // RNG-injected variant for deterministic engine runs. The public attackFor
    // keeps the existing global-RNG behavior for the game.
    // singleSwing=true resolves exactly one melee swing (used by the 100 ms
    // real-time engine); the default preserves the multi-swing tick behaviour.
    int attackForRng(int attackerIdx, int targetIndex, QString& result, bool hitResolved,
                    QRandomGenerator& rng, bool singleSwing = false);
    void defendFor(int actorIdx, QString& result);
    int castSpellFor(int casterIdx, int targetIndex, int spellPower, QString& result);

    // To-hit maths, exposed so the balance curve is testable and tunable in
    // one place. Att/Def in the raw data are on very different scales (a
    // monster's `def` runs past 300, a character's armor def is ~50, and
    // monster rows have no usable Dexterity), so both sides are compressed
    // into a bounded d20 band rather than used raw.
    static int attackerSkill(const CombatParticipant& attacker);
    static int targetArmorClass(const CombatParticipant& target);

    // Defend: current participant defends (halves damage taken this round).
    void defend(QString& result);

    // Cast spell: current participant casts spell at target.
    // spellPower determines damage/heal amount.
    int castSpell(int targetIndex, int spellPower, QString& result);

    // Cast spell with mana cost and damage range.
    // spellName: name of the spell (e.g. "Fireball")
    // manaCost: mana deducted from caster
    // damageRange: "min-max" damage range (e.g. "15-30")
    // isAoE: if true, hits all living targets of the same type as targetIndex
    // Returns total damage dealt, or -1 on failure.
    int castSpellAdvanced(int targetIndex, const QString& spellName, int manaCost,
                          const QString& damageRange, bool isAoE, QString& result);

    // Apply pre-resolved spell damage to combat participants. Use this when the
    // damage (and mana cost) were already computed elsewhere — e.g. by the
    // spell-casting dialog — so the effect still flows through the combat layer
    // (death handling, HP bookkeeping) instead of poking participant HP.
    // isAoE hits every living participant of the same type as targetIndex.
    // Returns total damage dealt, or -1 on failure.
    int applySpellDamage(int targetIndex, const QString& spellName, int damage,
                         bool isAoE, QString& result);

    // School-aware variant of applySpellDamage: looks the spell up in the
    // SpellBook and applies the mechanic its school dictates (fire AoE, cold
    // slow, lightning chain, mind stun/confuse) via SpellMechanics. Falls back
    // to a single-target hit when the spell is unknown.
    // Returns total damage dealt, or -1 on failure.
    int applySpellDamageBySchool(int targetIndex, const QString& spellName,
                                 int damage, QString& result);

    // Cast a spell the school-aware way: resolves the spell in the SpellBook,
    // checks and deducts mana, rolls damage from the spell's own range, then
    // applies the school mechanic. Returns total damage dealt, or -1 on failure.
    int castSpellBySchool(int targetIndex, const QString& spellName, QString& result);

    // Explicit-caster overload: uses the passed caster instead of the turn
    // engine's current participant (which may be -1 when the tick engine
    // hasn't advanced). Used by the monster AI, which knows its own index.
    int castSpellBySchool(int casterIdx, int targetIndex, const QString& spellName, QString& result);

    // Heal spell: current participant heals target.
    // healAmount: base healing amount
    int castHeal(int targetIndex, int healAmount, QString& result);

    // Check if caster has enough mana
    bool hasEnoughMana(int manaCost) const;

    // Status effects
    // Apply a status effect to a target for a duration (in rounds)
    void applyStatus(int targetIndex, uint statusFlag, int duration, QString& result);

    // Check if a participant has a status effect
    bool hasStatus(int index, uint statusFlag) const;

    // Get remaining duration of a status effect
    int getStatusDuration(int index, uint statusFlag) const;

    // Tick all status effects at round end. Returns a list of messages.
    QStringList tickStatusEffects();
    // Deterministic engine overload: advances statuses with the injected RNG.
    QStringList tickStatusEffects(QRandomGenerator& rng);

    // Check if a participant is blinded (reduces to-hit)
    bool isBlinded(int index) const;

    // Check if a participant is confused (risks friendly fire)
    bool isConfused(int index) const;

    // Check if a participant is poisoned (DoT)
    bool isPoisoned(int index) const;

    // Check if a participant is on fire (DoT)
    bool isOnFire(int index) const;

    // Remove a status effect from a participant (cure/cleanse).
    void cureStatus(int targetIndex, uint statusFlag, QString& result);

    // Use item: current participant uses consumable item from `user`'s
    // inventory. itemIndex is the inventory index of the item. The effect is
    // applied to both the combat participant and the Character, and the item
    // is consumed. Returns false when the item is missing or unusable.
    bool useItem(int itemIndex, Character& user, QString& result);
    // Explicit-actor variant (tick engine): the actor is the given participant
    // index rather than the turn engine's current participant.
    bool useItemFor(int actorIdx, int itemIndex, Character& user, QString& result);

    // Flee: attempt to flee combat. Returns true on success.
    bool flee(QString& result);

    // Check if current participant is a player (can take actions)
    bool isPlayerTurn() const;

    // Feats and maneuvers (combat skills with cost 0 and no prerequisite).
    // Each rolls a skill check against `difficulty`; on success it sets a
    // per-round flag that modifies the next action in the same round:
    //   Parry   - the target is marked parried: the next hit on them is halved.
    //   Dodge   - the target is marked dodging: the next attack on them misses.
    //   DualWield - the actor is marked ready: one extra attack follows in this
    //               turn (handled by attack()).
    //   ShieldBash - the target is bashed for 1d6 and stunned for one round.
    CombatActions::SkillCheckResult parry(int targetIndex, int difficulty, QString& result) const;
    CombatActions::SkillCheckResult dodge(int targetIndex, int difficulty, QString& result) const;
    CombatActions::SkillCheckResult dualWield(int targetIndex, int difficulty, QString& result) const;
    CombatActions::SkillCheckResult shieldBash(int targetIndex, int difficulty, QString& result) const;

    // Look up the skill id for a skill name (index into skillDefs()); -1 if not
    // found.
    int skillIdForName(const QString& skillName) const;

private:
    CombatState* m_state;
    TurnEngine* m_engine;
};

#endif // COMBATACTIONS_H
