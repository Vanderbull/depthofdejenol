#include "CombatState.h"
#include "StatusEffects.h"
#include <QRandomGenerator>
#include <algorithm>
#include "src/skill/SkillDatabase.h"

CombatState::CombatState() {}

void CombatState::addParticipant(const CombatParticipant& p)
{
    CombatParticipant copy = p;
    copy.id = m_nextEntityId++; // stable handle; never reused
    statusfx::importLegacy(copy); // companions built from flat fields get a component
    m_participants.append(copy);
}

void CombatState::clear() {
    m_participants.clear();
    m_initiativeOrder.clear();
    m_currentRound = 0;
    m_currentTurnIndex = -1;
    m_groups.clear();
    m_selectedGroup = 0;
    m_tickTimer = 0.0f;
}

bool CombatState::addGroup(const QString& templateName, const QList<int>& memberIndices,
                           Attitude attitude, int aggressionChance) {
    if (m_groups.size() >= kMaxGroups) return false;
    if (memberIndices.isEmpty()) return false;
    for (int idx : memberIndices) {
        if (idx < 0 || idx >= m_participants.size()) return false;
        if (m_participants[idx].isPlayer) return false;  // groups hold monsters only
    }
    MonsterGroup g;
    g.index = m_groups.size();
    g.templateName = templateName;
    g.memberIndices = memberIndices;
    g.attitude = attitude;
    g.aggressionChance = qBound(0, aggressionChance, 100);
    m_groups.append(g);
    return true;
}

MonsterGroup* CombatState::group(int index) {
    if (index < 0 || index >= m_groups.size()) return nullptr;
    return &m_groups[index];
}

const MonsterGroup* CombatState::group(int index) const {
    if (index < 0 || index >= m_groups.size()) return nullptr;
    return &m_groups[index];
}

void CombatState::setSelectedGroup(int index) {
    if (index >= 0 && index < m_groups.size()) m_selectedGroup = index;
}

QList<int> CombatState::livingMembers(int groupIdx) const {
    QList<int> result;
    const MonsterGroup* g = group(groupIdx);
    if (!g) return result;
    for (int idx : g->memberIndices) {
        if (idx >= 0 && idx < m_participants.size() && m_participants[idx].isAlive)
            result.append(idx);
    }
    return result;
}

int CombatState::groupAliveCount(int groupIdx) const { return livingMembers(groupIdx).size(); }
bool CombatState::groupAllDead(int groupIdx) const { return groupAliveCount(groupIdx) == 0; }

void CombatState::setGroupAttitude(int groupIdx, Attitude attitude) {
    if (MonsterGroup* g = group(groupIdx)) g->attitude = attitude;
}

AggressionResult CombatState::rollAggression(int groupIdx, QRandomGenerator& rng) {
    AggressionResult r;
    MonsterGroup* g = group(groupIdx);
    if (!g) return r;
    r.previous = g->attitude;
    r.current = g->attitude;
    if (g->attitude == Attitude::Hostile) return r;      // never flips back here
    if (g->aggressionChance <= 0) return r;
    if (rng.bounded(100) < g->aggressionChance) {
        r.flipped = true;
        r.freeOpeningStrike = true;   // free opening strike that tick (design §2)
        r.current = Attitude::Hostile;
        g->attitude = Attitude::Hostile;
    }
    return r;
}

QList<AggressionResult> CombatState::advanceTick(float dt, QRandomGenerator& rng) {
    QList<AggressionResult> results;
    m_tickTimer += dt;
    if (m_tickInterval <= 0.0f) return results;
    if (m_tickTimer < m_tickInterval) return results;   // interval not elapsed
    m_tickTimer = 0.0f;
    for (int i = 0; i < m_groups.size(); ++i) {
        const MonsterGroup* g = group(i);
        if (g && g->attitude != Attitude::Hostile)
            results.append(rollAggression(i, rng));
    }
    return results;
}

void CombatState::rollInitiative() {
    rollInitiative(*QRandomGenerator::global());
}

void CombatState::rollInitiative(QRandomGenerator& rng) {
    m_initiativeOrder.clear();
    QVector<QPair<int, int>> initiatives;  // (initiative, index)
    for (int i = 0; i < m_participants.size(); ++i) {
        int roll = rng.bounded(1, 21);
        int initiative = roll + m_participants[i].speed + m_participants[i].dex / 2;
        initiatives.append({initiative, i});
    }
    // Sort descending by initiative (highest first)
    std::sort(initiatives.begin(), initiatives.end(),
              [](const QPair<int, int>& a, const QPair<int, int>& b) {
                  return a.first > b.first;
              });
    for (const auto& pair : initiatives) {
        m_initiativeOrder.append(pair.second);
    }
}

void CombatState::startRound() {
    m_currentRound++;
    m_currentTurnIndex = -1;
    resetActedFlags();
}

bool CombatState::nextTurn() {
    // Find next living participant who hasn't acted
    for (int i = 0; i < m_initiativeOrder.size(); ++i) {
        m_currentTurnIndex++;
        if (m_currentTurnIndex >= m_initiativeOrder.size()) {
            // Round over
            return false;
        }
        int participantIdx = m_initiativeOrder[m_currentTurnIndex];
        CombatParticipant& p = m_participants[participantIdx];
        if (!p.isAlive || p.hasActed) continue;
        // A stunned participant loses its turn: mark it as acted and move on.
        if (p.stunDuration > 0) {
            p.hasActed = true;
            continue;
        }
        return true;
    }
    return false;
}

const CombatParticipant* CombatState::currentParticipant() const {
    if (m_currentTurnIndex < 0 || m_currentTurnIndex >= m_initiativeOrder.size()) {
        return nullptr;
    }
    int idx = m_initiativeOrder[m_currentTurnIndex];
    if (idx < 0 || idx >= m_participants.size()) {
        return nullptr;
    }
    return &m_participants[idx];
}

bool CombatState::isCombatOver() const {
    return livingPlayerCount() == 0 || livingMonsterCount() == 0;
}

int CombatState::livingPlayerCount() const {
    int count = 0;
    for (const auto& p : m_participants) {
        if (p.isPlayer && p.isAlive) count++;
    }
    return count;
}

int CombatState::livingMonsterCount() const {
    int count = 0;
    for (const auto& p : m_participants) {
        if (!p.isPlayer && p.isAlive) count++;
    }
    return count;
}

QList<int> CombatState::livingPlayerIndices() const {
    QList<int> result;
    for (int i = 0; i < m_participants.size(); ++i) {
        if (m_participants[i].isPlayer && m_participants[i].isAlive) {
            result.append(i);
        }
    }
    return result;
}

QList<int> CombatState::livingMonsterIndices() const {
    QList<int> result;
    for (int i = 0; i < m_participants.size(); ++i) {
        if (!m_participants[i].isPlayer && m_participants[i].isAlive) {
            result.append(i);
        }
    }
    return result;
}

QList<int> CombatState::reachablePlayerIndices(bool ranged) const {
    QList<int> result;
    for (int i = 0; i < m_participants.size(); ++i) {
        const CombatParticipant& p = m_participants[i];
        if (!p.isPlayer || !p.isAlive) continue;
        // Ranged (spells, breath) reaches everyone; melee only the front row.
        if (ranged || p.row == CombatRow::Front) result.append(i);
    }
    return result;
}

EntityId CombatState::entityId(int index) const
{
    if (index < 0 || index >= m_participants.size()) return 0;
    return m_participants.at(index).id;
}

int CombatState::indexOfEntity(EntityId id) const
{
    if (id == 0) return -1;
    for (int i = 0; i < m_participants.size(); ++i)
        if (m_participants.at(i).id == id) return i;
    return -1;
}

CombatParticipant* CombatState::participantById(EntityId id)
{
    const int i = indexOfEntity(id);
    return i < 0 ? nullptr : &m_participants[i];
}

const CombatParticipant* CombatState::participantById(EntityId id) const
{
    const int i = indexOfEntity(id);
    return i < 0 ? nullptr : &m_participants[i];
}

void CombatState::markActed(int index) {
    if (index >= 0 && index < m_participants.size()) {
        m_participants[index].hasActed = true;
    }
}

void CombatState::resetActedFlags() {
    for (auto& p : m_participants) {
        p.hasActed = false;
        p.isDefending = false;  // a defensive stance lasts one round
        p.isParried = false;
        p.isDodged = false;
        p.canDualWield = false;
    }
}

int CombatState::skillMod(const QString& skillName, int participantIndex) const {
    if (participantIndex < 0) {
        // Use the current turn's participant if available
        participantIndex = m_currentTurnIndex >= 0 && m_currentTurnIndex < m_initiativeOrder.size()
                               ? m_initiativeOrder[m_currentTurnIndex]
                               : -1;
    }
    if (participantIndex < 0 || participantIndex >= m_participants.size()) return 0;
    const CombatParticipant& p = m_participants[participantIndex];
    QMap<QString, int>::const_iterator it = p.skillLevels.find(skillName);
    int baseLevel = (it != p.skillLevels.end()) ? it.value() : 0;
    // Dexterity adds up to +4 bonus, half a point per point of dex above 10.
    int dexBonus = qMax(0, (p.dex - 10) / 2);
    return baseLevel + dexBonus;
}

int CombatState::skillMod(int skillId, int participantIndex) const {
    if (skillId < 0) return 0;
    QString name = skillNameForId(skillId);
    if (name.isEmpty()) return 0;
    return skillMod(name, participantIndex);
}

QString CombatState::skillNameForId(int skillId) const {
    const QVector<SkillDef>& defs = skillDefs();
    if (skillId < 0 || skillId >= defs.size()) return QString();
    return defs[skillId].name;
}
