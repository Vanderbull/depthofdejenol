#ifndef COMBATSTATE_H
#define COMBATSTATE_H

#include <QString>
#include <QList>
#include <QMetaType>
#include <QRandomGenerator>

// Which line a combatant stands in. Melee reaches only the front row, so a
// back-row caster is protected while a front-row fighter still stands.
#include <QMap>
#include <QString>

#include "StatusEffects.h"
#include "core/Resistances.h"

enum class CombatRow { Front, Back };

using EntityId = quint32; // 0 == invalid; assigned by CombatState::addParticipant

// A single combat participant (party member or monster).
struct CombatParticipant {
    QString name;
    int hp = 10;
    int maxHp = 10;
    int att = 5;       // attack power
    int def = 5;       // defense
    int speed = 5;     // initiative
    int dex = 5;       // dexterity (to-hit, initiative)
    bool isPlayer = false;
    bool isCompanion = false; // owned companion ally: auto-acts, targetable by monsters
    bool hostile = false;     // broken companion: fights the party as an enemy
    bool isAlive = true;
    int charIdx = -1;      // party index for players (0-based); -1 for monsters/companions
    EntityId id = 0;        // stable entity handle (0 until added to a CombatState)
    bool hasActed = false;  // true once this participant has acted this round
    bool isDefending = false;  // true after Defend; halves incoming damage this round
    bool fightingOff = false;   // true after Disengage (F): this character skips its auto-attack
    bool hasFled = false;      // true once this monster has fled the fight
    bool deathAnnounced = false;  // true once the death message has been emitted

    // v6.1c skill feats and maneuvers (cleared at every round start by
    // resetActedFlags).
    bool isParried = false;    // feat: the next hit against this target is halved
    bool isDodged = false;     // feat: the next attack against this target misses
    bool canDualWield = false; // feat: the next attack this round draws a second blow

    // Position: melee only reaches the front row; ranged attacks and spells
    // reach either. Monsters default to the front (they have no line to hide in).
    CombatRow row = CombatRow::Front;
    // Can this participant strike the back row? Spells and breath are ranged.
    bool ranged = false;

    // Monster-specific
    int level = 1;
    int damageMod = 100;  // percentage (100 = normal)
    int swings = 1;
    int levelScale = 0;   // damage scaling with level

    // Mana (for spellcasting)
    int mana = 0;
    int maxMana = 0;

    // Status effects (canonical component). The flat fields below are a
    // projection written by statusfx::syncLegacy() for UI/save/compat.
    QVector<StatusEffect> statusEffects;

    // Status effects (bitmask from GameConstants::EntityStatus)
    uint statusFlags = 0;
    // Duration (in rounds) for each status effect
    int poisonDuration = 0;
    int blindDuration = 0;
    int fireDuration = 0;
    int confusionDuration = 0;

    // School mechanics (driven by SpellMechanics)
    int slowDuration = 0;   // rounds of cold slow remaining
    int slowAmount = 0;     // speed removed by the slow, restored on expiry
    int stunDuration = 0;   // rounds the participant loses its turn (mind)

    // Monster abilities
    bool canPoison = false;
    bool canBreathFire = false;
    bool canRegenerate = false;
    int regenerateAmount = 0;
    bool canCastSpells = false;
    // 6.4c: thieves steal gold from the party (tracked, returned on victory).
    bool canStealGold = false;

    // Skill levels: skill name -> level. Populated by the UI when building a
    // combat participant from a Character. Used by skillMod()/skillCheck().
    QMap<QString, int> skillLevels;

    // Tick-engine combat modifiers (design §3/§5). Defaults preserve the
    // legacy behaviour when the new formula isn't in play.
    int sizeClass = 0;              // >0 large (easier to hit, more HP scaling), <0 small (evasive)
    int16_t resistances[kResistanceSlots] = {}; // same 0..100 schema as Character; copied at encounter build
    int guildCombat = 0;            // active guild's combat rating (non-stacking; active guild only)
    double backstabChance = 0.0;    // opening/unalerted backstab chance 0-1
    double critChance = 0.0;        // per-swing crit chance 0-1
    int bindStrength = -1;          // >=0: bound companion with this strength; -1: not bound
    int maxBindStrength = 0;

    // Real-time tick combat: 100 ms engine ticks. weaponSpeed is the swing
    // speed stat (100 = neutral); hasteTicks shortens the cooldown; slow is
    // carried by the Slow status/slowAmount and expanded in the interval.
    int weaponSpeed = 100;
    int hasteTicks = 0;
    int nextSwingTick = 0;         // absolute engine tick; 0 = due on the first tick
    int swingIntervalTicks = 20;   // derived/clamped to [6,40] by the engine
    };

    // Hostility attitude for a monster group (design: up to 4 per room, Z/X/C/V slots).
// Z/X/C/V slots). Neutral/Friendly groups can flip to Hostile on a per-tick
// aggression roll; a flip grants that group a free opening strike for the tick.
enum class Attitude { Friendly, Neutral, Hostile };

// A group of instances sharing one monster template. memberIndices are indices
// into CombatState::m_participants (the flat instance list the turn-based
// engine already uses); alive counts derive from those. Additive overlay.
struct MonsterGroup {
    int index = -1;
    QString templateName;
    QList<int> memberIndices;
    Attitude attitude = Attitude::Neutral;
    int aggressionChance = 0;  // 0-100: per-tick chance to flip Neutral/Friendly -> Hostile
};

// Result of a per-tick aggression roll for one group.
struct AggressionResult {
    bool flipped = false;
    bool freeOpeningStrike = false;  // true when this tick the group flipped to Hostile
    Attitude previous = Attitude::Neutral;
    Attitude current = Attitude::Neutral;
};

// Pure combat state — no Qt UI dependency. Holds participants, initiative order,
// round counter, and per-participant action state.
class CombatState {
public:
    CombatState();

    // Participant management
    void addParticipant(const CombatParticipant& p);
    void clear();
    int participantCount() const { return m_participants.size(); }

    // Initiative
    void rollInitiative();
    void rollInitiative(QRandomGenerator& rng);
    const QList<int>& initiativeOrder() const { return m_initiativeOrder; }

    // Turn cycling
    void startRound();
    bool nextTurn();            // advances to next living participant; false if round over
    int currentTurnIndex() const { return m_currentTurnIndex; }
    const CombatParticipant* currentParticipant() const;
    // Non-const accessor: may return the forced current (one-off legacy action).
    CombatParticipant* currentParticipant() {
        if (m_forcedCurrent >= 0 && m_forcedCurrent < m_participants.size()) return &m_participants[m_forcedCurrent];
        return const_cast<CombatParticipant*>(static_cast<const CombatState*>(this)->currentParticipant());
    }
    void setForcedCurrent(int idx) { m_forcedCurrent = idx; }
    void clearForcedCurrent() { m_forcedCurrent = -1; }
    int currentRound() const { return m_currentRound; }

    // Queries
    bool isCombatOver() const;
    int livingPlayerCount() const;
    int livingMonsterCount() const;
    QList<int> livingPlayerIndices() const;
    QList<int> livingMonsterIndices() const;

    // Living players a melee attack can reach: the front row only. When
    // `ranged` is true (a spell or breath weapon) every living player is in
    // reach. Used by MonsterAI so a back-row caster is protected.
    QList<int> reachablePlayerIndices(bool ranged) const;

    // Direct access for combat resolution
    CombatParticipant& participant(int index) { return m_participants[index]; }
    const CombatParticipant& participant(int index) const { return m_participants[index]; }

    // Stable entity handles (stage 2). The index remains the storage key and
    // every index-based API above keeps working; IDs are unique, non-zero, and
    // never reused (even across clear()).
    EntityId entityId(int index) const;
    int indexOfEntity(EntityId id) const;
    CombatParticipant* participantById(EntityId id);
    const CombatParticipant* participantById(EntityId id) const;
    int entityCount() const { return m_participants.size(); }

    // Skill checks: return skill level + dex bonus for a skill name.
    // participantIndex defaults to the current turn's participant.
    int skillMod(const QString& skillName, int participantIndex = -1) const;
    int skillMod(int skillId, int participantIndex = -1) const;

    // Query for the skill name associated with a skill id (index into
    // src/skill/SkillDatabase::skillDefs()). Returns an empty string if the id
    // is out of range.
    QString skillNameForId(int skillId) const;

    // Mark a participant as having acted this round
    void markActed(int index);

    // Reset hasActed for all participants (call at round start)
    void resetActedFlags();

    // ---- Monster groups (design: up to 4 per room, Z/X/C/V slots) ----
    // Additive to the flat participant list: the turn-based engine keeps using
    // m_participants; groups are an overlay for the tick-based engine.
    static constexpr int kMaxGroups = 4;

    bool addGroup(const QString& templateName, const QList<int>& memberIndices,
                  Attitude attitude = Attitude::Neutral, int aggressionChance = 0);
    int groupCount() const { return m_groups.size(); }
    MonsterGroup* group(int index);
    const MonsterGroup* group(int index) const;
    int selectedGroup() const { return m_selectedGroup; }
    void setSelectedGroup(int index);
    QList<int> livingMembers(int groupIdx) const;   // alive member indices
    int groupAliveCount(int groupIdx) const;
    bool groupAllDead(int groupIdx) const;
    void setGroupAttitude(int groupIdx, Attitude attitude);

    // Per-tick aggression roll (design §2): a Neutral/Friendly group with
    // aggressionChance > 0 rolls to flip to Hostile; a flip grants a free
    // opening strike that tick. Hostile groups never flip back here.
    AggressionResult rollAggression(int groupIdx, QRandomGenerator& rng);

    // Tick driver: accumulate dt; when the tick interval elapses, roll
    // aggression for every Neutral/Friendly group and reset the timer.
    // Returns the per-group results (empty until the interval elapses).
    QList<AggressionResult> advanceTick(float dt, QRandomGenerator& rng);

    // 6.4c: gold stolen by thieves this combat, returned on victory.
    int stolenGoldThisCombat = 0;
    int stolenGold() const { return stolenGoldThisCombat; }
    void addStolenGold(int g) { stolenGoldThisCombat += g; }
    void resetStolenGold() { stolenGoldThisCombat = 0; }

private:
    QList<CombatParticipant> m_participants;
    QList<int> m_initiativeOrder;  // indices into m_participants, sorted by initiative
    int m_currentRound = 0;
    int m_currentTurnIndex = -1;   // index into m_initiativeOrder
    int m_forcedCurrent = -1;    // >=0 overrides the initiative cursor (one-off legacy action)
    QList<MonsterGroup> m_groups;
    int m_selectedGroup = 0;
    EntityId m_nextEntityId = 1; // 0 is the invalid id
    float m_tickTimer = 0.0f;
    float m_tickInterval = 2.0f;  // seconds per combat tick (design: ~2-3s)
};

#endif // COMBATSTATE_H
