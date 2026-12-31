#ifndef QUEST_ECS_H
#define QUEST_ECS_H

#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QVariantMap>

// Lightweight quest ECS: entities are quest definitions and party characters;
// components are QuestDefinition / CharacterQuestRecord / party dungeon+main
// state. Systems are the explicit accept/report/turn-in/sync methods. The
// existing Qt dialogs and QuestChainDriver are projections over this world;
// saves store a versioned DTO, never the component layout itself.

enum class QuestKind { BoardKill, BoardFetch, MainStep };

struct QuestDefinition {
    QString key;
    QString title;
    QString description;
    QString giver;
    QuestKind kind = QuestKind::BoardKill;

    // Board kill/fetch targets.
    int targetFloor = 0;
    QString targetMonster;
    int killTarget = 0;
    QString fetchItem;

    // Main-step conditions (mirrors QuestStep).
    int bossFloor = 0;
    int requiresDepth = 0;
    QString requiresItem;

    int rewardGold = 0;
    int rewardXp = 0;
    int mainStep = -1;

    bool isMain() const { return kind == QuestKind::MainStep; }
};

struct CharacterQuestState {
    bool accepted = false;
    int kills = 0;
    bool fetched = false;
    bool turnedIn = false;
};

struct CharacterQuestRecord {
    QMap<QString, CharacterQuestState> quests; // board quest keys
    int mainStep = 0;                         // mirror of party main step
    QSet<int> mainCompleted;                  // mirror of party main steps
    QSet<QString> mainRewardsGranted;          // mirror of party granted rewards
};

struct MainReward {
    int stepIndex = -1;
    QString stepId;
    QString stepTitle;
    int gold = 0;
    int xp = 0;
};

class QuestEcs {
public:
    static QuestEcs& instance();

    void ensureParty(int count);
    int partySize() const { return m_characters.size(); }

    // Board systems (per character).
    bool accept(int characterIndex, const QString& key);
    bool reportKill(int characterIndex, const QString& monster, int floor);
    bool reportFetch(int characterIndex, const QString& item);
    bool turnIn(int characterIndex, const QString& key, int& goldOut, int& xpOut);
    bool isAccepted(int characterIndex, const QString& key) const;
    bool isComplete(int characterIndex, const QString& key) const;
    int kills(int characterIndex, const QString& key) const;
    bool fetched(int characterIndex, const QString& key) const;
    QStringList accepted(int characterIndex) const;

    QVector<QuestDefinition> definitions() const;
    const QuestDefinition* definition(const QString& key) const;

    // Main-quest system: dungeon progress drives the chain; per-character
    // records mirror the party chain. Returns rewards the caller must grant.
    struct MainResult {
        bool chainComplete = false;
        QVector<MainReward> rewards;
    };
    MainResult syncDungeon(int deepestFloor, const QSet<int>& bossFloors,
                          const QStringList& items);

    QString mainProgressText(int characterIndex) const;
    int mainStep(int characterIndex) const;
    bool isMainComplete(int characterIndex) const;

    // Save/load DTO + legacy QuestRewardGiven_* migration.
    QJsonObject toJson() const;
    bool loadFromJson(const QJsonObject& json, int partySize);
    void reset();
    void migrateLegacyRewards(const QVariantMap& gameStateData);

private:
    QuestEcs();
    void buildDefinitions();
    CharacterQuestRecord& record(int index);
    const CharacterQuestRecord& record(int index) const;

    QHash<QString, QuestDefinition> m_definitions;
    QHash<int, CharacterQuestRecord> m_characters;
    int m_deepestFloor = 0;
    QSet<int> m_bossFloors;
    int m_mainStep = 0;
    QSet<int> m_mainCompleted;
    QSet<QString> m_mainRewardsGranted;
    bool m_mainComplete = false;
};

#endif // QUEST_ECS_H