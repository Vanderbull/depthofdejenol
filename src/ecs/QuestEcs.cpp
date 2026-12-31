#include "QuestEcs.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QVariant>

#include "core/QuestChain.h"

QuestEcs& QuestEcs::instance()
{
    static QuestEcs qs;
    return qs;
}

QuestEcs::QuestEcs()
{
    buildDefinitions();
}

void QuestEcs::buildDefinitions()
{
    m_definitions.clear();

    auto addBoard = [this](const QString& key, const QString& title, const QString& desc,
                          const QString& giver, int floor, const QString& monster,
                          int kills, int gold, int xp, bool fetch, const QString& item) {
        QuestDefinition d;
        d.key = key;
        d.title = title;
        d.description = desc;
        d.giver = giver;
        d.kind = fetch ? QuestKind::BoardFetch : QuestKind::BoardKill;
        d.targetFloor = floor;
        d.targetMonster = monster;
        d.killTarget = kills;
        d.fetchItem = item;
        d.rewardGold = gold;
        d.rewardXp = xp;
        m_definitions.insert(key, d);
    };

    addBoard("kill_rats", "Vermin in the Mines",
             "Rats have overrun the first floor. Cull them.",
             "Guildmaster", 1, "Large Rat", 5, 200, 500, false, {});
    addBoard("kill_goblins", "Goblin Troubles",
             "Goblins raid the supply caravans. Drive them off.",
             "Captain of the Guard", 3, "Goblin", 8, 500, 1500, false, {});
    addBoard("kill_skeletons", "The Restless Dead",
             "Skeletons stir in the crypts. Put them to rest.",
             "Priest of Light", 7, "Skeleton", 10, 1000, 3000, false, {});
    addBoard("kill_orcs", "Orc Warband",
             "An orc warband holds the deep halls. Break them.",
             "Guildmaster", 10, "Orc", 12, 2500, 7500, false, {});
    addBoard("fetch_herb", "Medicinal Herbs",
             "The temple needs moonpetal herbs from the upper floors.",
             "Temple Acolyte", 2, {}, 0, 300, 800, true, "Moonpetal");

    const auto steps = QuestChain::steps();
    for (int i = 0; i < steps.size(); ++i) {
        const QuestStep& s = steps.at(i);
        QuestDefinition d;
        d.key = "main:" + QString::number(i);
        d.title = s.title;
        d.description = s.description;
        d.giver = "The Chain";
        d.kind = QuestKind::MainStep;
        d.rewardGold = s.rewardGold;
        d.rewardXp = s.rewardXp;
        d.bossFloor = s.bossFloor;
        d.requiresDepth = s.requiresDepth;
        d.requiresItem = s.requiresItem;
        d.mainStep = i;
        m_definitions.insert(d.key, d);
    }
}

QuestEcs::MainResult QuestEcs::syncDungeon(int deepestFloor, const QSet<int>& bossFloors,
                                           const QStringList& items)
{
    MainResult result;
    m_deepestFloor = qMax(m_deepestFloor, deepestFloor);
    for (int floor : bossFloors) m_bossFloors.insert(floor);

    const auto steps = QuestChain::steps();
    int next = m_mainStep;
    while (next < steps.size()) {
        const QuestStep& s = steps.at(next);
        bool complete = false;
        if (s.bossFloor > 0) complete = m_bossFloors.contains(s.bossFloor);
        else if (s.requiresDepth > 0) complete = m_deepestFloor >= s.requiresDepth;
        else if (!s.requiresItem.isEmpty()) complete = items.contains(s.requiresItem);

        if (!complete) break;

        if (!m_mainCompleted.contains(next)) {
            m_mainCompleted.insert(next);
            const QString key = "main:" + QString::number(next);
            if (!m_mainRewardsGranted.contains(key)) {
                m_mainRewardsGranted.insert(key);
                MainReward r;
                r.stepIndex = next;
                r.stepId = s.id;
                r.stepTitle = s.title;
                r.gold = s.rewardGold;
                r.xp = s.rewardXp;
                result.rewards.append(r);
            }
        }
        ++next;
    }
    m_mainStep = next;
    m_mainComplete = next >= steps.size();

    // Mirror the party chain into every character's record.
    for (auto it = m_characters.begin(); it != m_characters.end(); ++it) {
        it->mainStep = m_mainStep;
        it->mainCompleted = m_mainCompleted;
        it->mainRewardsGranted = m_mainRewardsGranted;
    }

    result.chainComplete = m_mainComplete;
    return result;
}

QVector<QuestDefinition> QuestEcs::definitions() const
{
    QVector<QuestDefinition> out;
    for (const auto& entry : m_definitions.values()) out.append(entry);
    return out;
}

const QuestDefinition* QuestEcs::definition(const QString& key) const
{
    auto it = m_definitions.constFind(key);
    return it == m_definitions.cend() ? nullptr : &it.value();
}

CharacterQuestRecord& QuestEcs::record(int index)
{
    auto it = m_characters.find(index);
    if (it == m_characters.end()) {
        CharacterQuestRecord r;
        r.mainStep = m_mainStep;
        it = m_characters.insert(index, r);
    }
    return it.value();
}

const CharacterQuestRecord& QuestEcs::record(int index) const
{
    auto it = m_characters.constFind(index);
    if (it == m_characters.cend()) {
        static const CharacterQuestRecord empty;
        return empty;
    }
    return it.value();
}

bool QuestEcs::accept(int characterIndex, const QString& key)
{
    if (characterIndex < 0 || !m_definitions.contains(key)) return false;
    const QuestDefinition* d = definition(key);
    if (!d || d->isMain()) return false;
    CharacterQuestState& s = record(characterIndex).quests[key];
    if (s.accepted || s.turnedIn) return false;
    s.accepted = true;
    return true;
}

bool QuestEcs::reportKill(int characterIndex, const QString& monster, int floor)
{
    bool any = false;
    auto chars = m_characters.find(characterIndex);
    if (chars == m_characters.end()) return false;
    for (auto it = chars->quests.begin(); it != chars->quests.end(); ++it) {
        CharacterQuestState& s = it.value();
        if (!s.accepted || s.turnedIn) continue;
        const QuestDefinition* d = definition(it.key());
        if (!d || d->isMain() || d->kind != QuestKind::BoardKill) continue;
        if (d->targetMonster != monster) continue;
        if (d->targetFloor != 0 && d->targetFloor != floor) continue;
        if (s.kills >= d->killTarget) continue;
        ++s.kills;
        any = true;
    }
    return any;
}

bool QuestEcs::reportFetch(int characterIndex, const QString& item)
{
    bool any = false;
    auto chars = m_characters.find(characterIndex);
    if (chars == m_characters.end()) return false;
    for (auto it = chars->quests.begin(); it != chars->quests.end(); ++it) {
        CharacterQuestState& s = it.value();
        if (!s.accepted || s.turnedIn) continue;
        const QuestDefinition* d = definition(it.key());
        if (!d || d->isMain() || d->kind != QuestKind::BoardFetch) continue;
        if (d->fetchItem != item) continue;
        if (s.fetched) continue;
        s.fetched = true;
        any = true;
    }
    return any;
}

bool QuestEcs::turnIn(int characterIndex, const QString& key, int& goldOut, int& xpOut)
{
    goldOut = 0;
    xpOut = 0;
    auto it = m_characters.find(characterIndex);
    if (it == m_characters.end()) return false;
    auto qit = it->quests.find(key);
    if (qit == it->quests.end()) return false;
    CharacterQuestState& s = qit.value();
    const QuestDefinition* d = definition(key);
    if (!d || d->isMain() || !s.accepted || s.turnedIn) return false;
    const bool done = d->kind == QuestKind::BoardFetch ? s.fetched : s.kills >= d->killTarget;
    if (!done) return false;
    s.turnedIn = true;
    goldOut = d->rewardGold;
    xpOut = d->rewardXp;
    return true;
}

bool QuestEcs::isAccepted(int characterIndex, const QString& key) const
{
    auto it = m_characters.constFind(characterIndex);
    if (it == m_characters.cend()) return false;
    auto qit = it->quests.constFind(key);
    return qit != it->quests.cend() && qit.value().accepted;
}

bool QuestEcs::isComplete(int characterIndex, const QString& key) const
{
    auto it = m_characters.constFind(characterIndex);
    if (it == m_characters.cend()) return false;
    auto qit = it->quests.constFind(key);
    if (qit == it->quests.cend()) return false;
    const CharacterQuestState& s = qit.value();
    const QuestDefinition* d = definition(key);
    if (!d || d->isMain()) return false;
    if (d->kind == QuestKind::BoardFetch) return s.fetched;
    return s.kills >= d->killTarget;
}

int QuestEcs::kills(int characterIndex, const QString& key) const
{
    auto it = m_characters.constFind(characterIndex);
    if (it == m_characters.cend()) return 0;
    auto qit = it->quests.constFind(key);
    return qit == it->quests.cend() ? 0 : qit.value().kills;
}

bool QuestEcs::fetched(int characterIndex, const QString& key) const
{
    auto it = m_characters.constFind(characterIndex);
    if (it == m_characters.cend()) return false;
    auto qit = it->quests.constFind(key);
    return qit != it->quests.cend() && qit.value().fetched;
}

QStringList QuestEcs::accepted(int characterIndex) const
{
    QStringList out;
    auto it = m_characters.constFind(characterIndex);
    if (it == m_characters.cend()) return out;
    for (auto qit = it->quests.constBegin(); qit != it->quests.cend(); ++qit) {
        if (qit.value().accepted) out.append(qit.key());
    }
    return out;
}

void QuestEcs::ensureParty(int count)
{
    if (count < 0) count = 0;
    for (int i = 0; i < count; ++i) {
        if (!m_characters.contains(i)) {
            CharacterQuestRecord r;
            r.mainStep = m_mainStep;
            m_characters.insert(i, r);
        }
    }
}

QString QuestEcs::mainProgressText(int characterIndex) const
{
    auto it = m_characters.constFind(characterIndex);
    const int step = it == m_characters.cend() ? m_mainStep : it->mainStep;
    const auto steps = QuestChain::steps();
    if (m_mainComplete || step >= steps.size()) {
        return QString("Main quest complete — the Prince of Devils is dead.");
    }
    if (step < 0 || step >= steps.size()) return QString("Main quest: no active step.");
    const QuestStep& s = steps.at(step);
    return QString("Step %1 of %2: %3").arg(step + 1).arg(steps.size()).arg(s.title);
}

int QuestEcs::mainStep(int characterIndex) const
{
    auto it = m_characters.constFind(characterIndex);
    return it == m_characters.cend() ? m_mainStep : it->mainStep;
}

bool QuestEcs::isMainComplete(int characterIndex) const
{
    auto it = m_characters.constFind(characterIndex);
    if (it == m_characters.cend()) return m_mainComplete;
    return it->mainStep >= QuestChain::steps().size() || m_mainComplete;
}

QJsonObject QuestEcs::toJson() const
{
    QJsonObject root;
    root["version"] = 1;
    root["deepestFloor"] = m_deepestFloor;

    QJsonArray bosses;
    for (int f : m_bossFloors) bosses.append(f);
    root["bossFloors"] = bosses;

    QJsonArray chars;
    for (auto it = m_characters.cbegin(); it != m_characters.cend(); ++it) {
        QJsonObject c;
        c["index"] = it.key();
        c["mainStep"] = it->mainStep;
        QJsonArray completed;
        for (int s : it->mainCompleted) completed.append(s);
        c["mainCompleted"] = completed;
        QJsonArray rewards;
        for (const QString& r : it->mainRewardsGranted) rewards.append(r);
        c["mainRewardsGranted"] = rewards;

        QJsonObject quests;
        for (auto qit = it->quests.cbegin(); qit != it->quests.cend(); ++qit) {
            QJsonObject q;
            q["accepted"] = qit.value().accepted;
            q["kills"] = qit.value().kills;
            q["fetched"] = qit.value().fetched;
            q["turnedIn"] = qit.value().turnedIn;
            quests.insert(qit.key(), q);
        }
        c["quests"] = quests;
        chars.append(c);
    }
    root["characters"] = chars;

    root["mainStep"] = m_mainStep;
    QJsonArray completed;
    for (int s : m_mainCompleted) completed.append(s);
    root["mainCompleted"] = completed;
    QJsonArray rewards;
    for (const QString& r : m_mainRewardsGranted) rewards.append(r);
    root["mainRewardsGranted"] = rewards;
    root["mainComplete"] = m_mainComplete;
    return root;
}

bool QuestEcs::loadFromJson(const QJsonObject& json, int partySize)
{
    reset();
    ensureParty(qMax(0, partySize));

    m_deepestFloor = json.value("deepestFloor").toInt();
    for (const QJsonValue& v : json.value("bossFloors").toArray()) m_bossFloors.insert(v.toInt());

    const QJsonArray chars = json.value("characters").toArray();
    for (const QJsonValue& v : chars) {
        const QJsonObject c = v.toObject();
        const int index = c.value("index").toInt(-1);
        if (index < 0) continue;
        CharacterQuestRecord r;
        r.mainStep = c.value("mainStep").toInt(0);
        for (const QJsonValue& v2 : c.value("mainCompleted").toArray()) r.mainCompleted.insert(v2.toInt());
        for (const QJsonValue& v2 : c.value("mainRewardsGranted").toArray()) r.mainRewardsGranted.insert(v2.toString());
        const QJsonObject quests = c.value("quests").toObject();
        for (auto it = quests.begin(); it != quests.end(); ++it) {
            const QJsonObject q = it.value().toObject();
            CharacterQuestState s;
            s.accepted = q.value("accepted").toBool(false);
            s.kills = q.value("kills").toInt(0);
            s.fetched = q.value("fetched").toBool(false);
            s.turnedIn = q.value("turnedIn").toBool(false);
            r.quests.insert(it.key(), s);
        }
        m_characters.insert(index, r);
    }

    m_mainStep = json.value("mainStep").toInt(0);
    for (const QJsonValue& v : json.value("mainCompleted").toArray()) m_mainCompleted.insert(v.toInt());
    for (const QJsonValue& v : json.value("mainRewardsGranted").toArray()) m_mainRewardsGranted.insert(v.toString());
    m_mainComplete = json.value("mainComplete").toBool(false);
    return true;
}

void QuestEcs::reset()
{
    m_characters.clear();
    m_deepestFloor = 0;
    m_bossFloors.clear();
    m_mainStep = 0;
    m_mainCompleted.clear();
    m_mainRewardsGranted.clear();
    m_mainComplete = false;
}

void QuestEcs::migrateLegacyRewards(const QVariantMap& gameStateData)
{
    const auto steps = QuestChain::steps();
    for (auto it = gameStateData.cbegin(); it != gameStateData.cend(); ++it) {
        QString key = it.key();
        if (!key.startsWith("QuestRewardGiven_")) continue;
        const QString stepId = key.mid(QString("QuestRewardGiven_").size());
        for (int i = 0; i < steps.size(); ++i) {
            if (steps.at(i).id != stepId) continue;
            const QString rewardKey = "main:" + QString::number(i);
            m_mainRewardsGranted.insert(rewardKey);
            for (auto c = m_characters.begin(); c != m_characters.end(); ++c)
                c->mainRewardsGranted.insert(rewardKey);
            break;
        }
    }
}