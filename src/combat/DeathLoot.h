#ifndef DEATHLOOT_H
#define DEATHLOOT_H

#include <QString>
#include <QStringList>
#include <QPair>
#include <QList>
#include <QSet>
#include <QtGlobal>

// Death/loot event queue (docs/ECS.md stage 3). One event per death/victory,
// deduped by a stable key; the existing CombatDeathHandler/VictoryReward remain
// the old path and still do their work. The queue is consumed by the quest
// driver/UI via takeEvents(); it does not change the save schema.
class DeathLoot {
public:
    enum class Kind { Death, VictoryLoot };

    struct Event {
        Kind kind = Kind::Death;
        quint32 key = 0;             // stable dedupe key (participant id / combat id)
        int characterIndex = -1;     // party index for player deaths
        QString name;
        QPair<int, int> corpsePos = {-1, -1};
        QStringList loot;
        int gold = 0;
        int xp = 0;

        bool operator==(const Event& o) const
        {
            return kind == o.kind && key == o.key && characterIndex == o.characterIndex &&
                   name == o.name && corpsePos == o.corpsePos && loot == o.loot &&
                   gold == o.gold && xp == o.xp;
        }
    };

    DeathLoot() = default;

    // Returns false (and does not enqueue) when the key was already seen.
    bool enqueueDeath(quint32 key, int characterIndex, const QString& name,
                      const QPair<int, int>& corpsePos, const QStringList& loot,
                      int gold, int xp)
    {
        if (m_keys.contains(keyString(Kind::Death, key))) return false;
        Event e;
        e.kind = Kind::Death;
        e.key = key;
        e.characterIndex = characterIndex;
        e.name = name;
        e.corpsePos = corpsePos;
        e.loot = loot;
        e.gold = gold;
        e.xp = xp;
        m_keys.insert(keyString(Kind::Death, key));
        m_pending.append(e);
        return true;
    }

    bool enqueueVictoryLoot(quint32 key, const QString& name,
                           const QStringList& loot, int gold, int xp)
    {
        if (m_keys.contains(keyString(Kind::VictoryLoot, key))) return false;
        Event e;
        e.kind = Kind::VictoryLoot;
        e.key = key;
        e.name = name;
        e.loot = loot;
        e.gold = gold;
        e.xp = xp;
        m_keys.insert(keyString(Kind::VictoryLoot, key));
        m_pending.append(e);
        return true;
    }

    int pending() const { return m_pending.size(); }
    QList<Event> takeEvents()
    {
        QList<Event> out = m_pending;
        m_pending.clear();
        m_keys.clear();
        return out;
    }
    void clear()
    {
        m_pending.clear();
        m_keys.clear();
    }

    bool operator==(const DeathLoot& o) const { return m_pending == o.m_pending; }

private:
    static QString keyString(Kind kind, quint32 key)
    {
        return (kind == Kind::Death ? QStringLiteral("death:") : QStringLiteral("victory:"))
               + QString::number(key);
    }

    QList<Event> m_pending;
    QSet<QString> m_keys;
};

#endif // DEATHLOOT_H