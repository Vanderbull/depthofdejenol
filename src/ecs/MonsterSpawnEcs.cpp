#include "MonsterSpawnEcs.h"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>

namespace {

inline QPair<int, int> tileKey(const QPoint& position)
{
    return {position.x(), position.y()};
}

const char* originName(MonsterOrigin origin)
{
    switch (origin) {
    case MonsterOrigin::Wandering: return "wandering";
    case MonsterOrigin::Lair: return "lair";
    case MonsterOrigin::Boss: return "boss";
    case MonsterOrigin::Respawn: return "respawn";
    case MonsterOrigin::Unknown:
    default: return "unknown";
    }
}

MonsterOrigin originFrom(const QString& name)
{
    if (name == QLatin1String("wandering")) return MonsterOrigin::Wandering;
    if (name == QLatin1String("lair")) return MonsterOrigin::Lair;
    if (name == QLatin1String("boss")) return MonsterOrigin::Boss;
    if (name == QLatin1String("respawn")) return MonsterOrigin::Respawn;
    return MonsterOrigin::Unknown;
}

} // namespace

MonsterSpawnEcs& MonsterSpawnEcs::instance()
{
    static MonsterSpawnEcs world;
    return world;
}

void MonsterSpawnEcs::clear()
{
    m_monsters.clear();
    m_byTile.clear();
    m_nextId = 1;
}

int MonsterSpawnEcs::aliveCount() const
{
    int count = 0;
    for (const MonsterState& monster : m_monsters)
        if (monster.alive) ++count;
    return count;
}

const MonsterState* MonsterSpawnEcs::monster(MonsterEntityId id) const
{
    const auto it = m_monsters.constFind(id);
    return it == m_monsters.cend() ? nullptr : &it.value();
}

MonsterEntityId MonsterSpawnEcs::entityAt(const QPoint& position) const
{
    const auto it = m_byTile.constFind(tileKey(position));
    return it == m_byTile.cend() ? 0 : it.value();
}

bool MonsterSpawnEcs::positionTaken(const QPoint& position) const
{
    return m_byTile.contains(tileKey(position));
}

MonsterEntityId MonsterSpawnEcs::allocateId()
{
    while (m_monsters.contains(m_nextId))
        ++m_nextId;
    return m_nextId++;
}

MonsterEntityId MonsterSpawnEcs::place(const MonsterState& state, bool replaceExisting)
{
    if (state.templateName.isEmpty() || state.position.x() < 0 || state.position.y() < 0)
        return 0;

    if (replaceExisting) {
        const auto existing = m_byTile.constFind(tileKey(state.position));
        if (existing != m_byTile.cend()) {
            m_monsters.remove(*existing);
            m_byTile.erase(existing);
        }
    } else if (m_byTile.contains(tileKey(state.position))) {
        return 0;
    }

    MonsterState placed = state;
    placed.id = allocateId();
    m_monsters.insert(placed.id, placed);
    m_byTile.insert(tileKey(placed.position), placed.id);
    return placed.id;
}

MonsterEntityId MonsterSpawnEcs::spawn(const QString& templateName, const QPoint& position,
                                      MonsterOrigin origin, int variant, bool replaceExisting)
{
    if (templateName.isEmpty() || position.x() < 0 || position.y() < 0)
        return 0;

    MonsterState state;
    state.templateName = templateName;
    state.position = position;
    state.origin = origin;
    state.variant = qMax(1, variant);
    state.alive = true;
    return place(state, replaceExisting);
}

bool MonsterSpawnEcs::despawn(MonsterEntityId id)
{
    const auto it = m_monsters.find(id);
    if (it == m_monsters.end())
        return false;
    const auto tile = m_byTile.constFind(tileKey(it->position));
    if (tile != m_byTile.cend())
        m_byTile.erase(tile);
    m_monsters.erase(it);
    return true;
}

bool MonsterSpawnEcs::move(MonsterEntityId id, const QPoint& to)
{
    auto it = m_monsters.find(id);
    if (it == m_monsters.end())
        return false;

    if (it->position == to)
        return true;
    if (m_byTile.contains(tileKey(to)))
        return false;

    const auto oldTile = m_byTile.constFind(tileKey(it->position));
    if (oldTile != m_byTile.cend())
        m_byTile.erase(oldTile);
    it->position = to;
    m_byTile.insert(tileKey(to), id);
    return true;
}

QVector<MonsterState> MonsterSpawnEcs::aliveMonsters() const
{
    QVector<MonsterState> out;
    for (const MonsterState& monster : m_monsters)
        if (monster.alive)
            out.append(monster);
    std::sort(out.begin(), out.end(), [](const MonsterState& a, const MonsterState& b) {
        return a.id < b.id;
    });
    return out;
}

QVector<MonsterState> MonsterSpawnEcs::allMonsters() const
{
    return aliveMonsters();
}

bool MonsterSpawnEcs::spawnWandering(const FloorSpawnRules& rules, QRandomGenerator& rng)
{
    if (rules.weightedPool.isEmpty() || rules.wanderingChancePercent <= 0)
        return false;
    if (rng.bounded(100) >= rules.wanderingChancePercent)
        return false;
    if (rules.wanderingCandidates.isEmpty())
        return false;

    const int attempts = qMin(16, rules.wanderingCandidates.size() * 4 + 8);
    for (int attempt = 0; attempt < attempts; ++attempt) {
        const QPoint position = rules.wanderingCandidates.at(rng.bounded(rules.wanderingCandidates.size()));
        if (positionTaken(position))
            continue;
        const QString templateName = rules.weightedPool.at(rng.bounded(rules.weightedPool.size()));
        if (spawn(templateName, position, MonsterOrigin::Wandering, 1) != 0)
            return true;
    }
    return false;
}

bool MonsterSpawnEcs::spawnLairs(const FloorSpawnRules& rules, QRandomGenerator& rng)
{
    if (rules.weightedPool.isEmpty())
        return false;

    const QList<QPoint>& candidates =
        rules.lairTiles.isEmpty() ? rules.wanderingCandidates : rules.lairTiles;
    if (candidates.isEmpty())
        return false;

    int spawned = 0;
    const int attempts = candidates.size() * 8 + 32;
    for (int attempt = 0; attempt < attempts && spawned < rules.lairCount; ++attempt) {
        const QPoint position = candidates.at(rng.bounded(candidates.size()));
        if (positionTaken(position))
            continue;
        const QString templateName = rules.weightedPool.at(rng.bounded(rules.weightedPool.size()));
        if (spawn(templateName, position, MonsterOrigin::Lair, 1) != 0)
            ++spawned;
    }
    return spawned > 0;
}

bool MonsterSpawnEcs::spawnBoss(const QString& bossName, const QPoint& position,
                               bool replaceExisting)
{
    if (bossName.isEmpty() || position.x() < 0 || position.y() < 0)
        return false;
    return spawn(bossName, position, MonsterOrigin::Boss, 1, replaceExisting) != 0;
}

int MonsterSpawnEcs::respawn(const FloorSpawnRules& rules, QRandomGenerator& rng)
{
    if (rules.weightedPool.isEmpty() || rules.originalMonsterCount <= 0
        || rules.respawnTiles.isEmpty())
        return 0;

    const int target = qMax(0,
        static_cast<int>(rules.originalMonsterCount * rules.respawnFraction));
    const int toPlace = qMax(0, target - aliveCount());
    if (toPlace == 0)
        return 0;

    int placed = 0;
    const int attempts = toPlace * 20;
    for (int attempt = 0; attempt < attempts && placed < toPlace; ++attempt) {
        const QPoint position = rules.respawnTiles.at(rng.bounded(rules.respawnTiles.size()));
        if (positionTaken(position))
            continue;
        const QString templateName = rules.weightedPool.at(rng.bounded(rules.weightedPool.size()));
        if (spawn(templateName, position, MonsterOrigin::Respawn, 1) != 0)
            ++placed;
    }
    return placed;
}

QJsonObject MonsterSpawnEcs::toJson() const
{
    QJsonObject root;
    root["version"] = 1;
    root["nextId"] = static_cast<double>(m_nextId);

    QJsonArray monsters;
    for (const MonsterState& monster : allMonsters()) {
        QJsonObject entry;
        entry["id"] = static_cast<double>(monster.id);
        entry["x"] = monster.position.x();
        entry["y"] = monster.position.y();
        entry["template"] = monster.templateName;
        entry["variant"] = monster.variant;
        entry["origin"] = QString::fromLatin1(originName(monster.origin));
        entry["alive"] = monster.alive;
        monsters.append(entry);
    }
    root["monsters"] = monsters;
    return root;
}

bool MonsterSpawnEcs::loadFromJson(const QJsonObject& json)
{
    QHash<MonsterEntityId, MonsterState> loaded;
    QHash<QPair<int, int>, MonsterEntityId> byTile;

    const QJsonArray monsters = json.value("monsters").toArray();
    MonsterEntityId nextId = 1;

    for (const QJsonValue& value : monsters) {
        const QJsonObject entry = value.toObject();
        if (!entry.value("id").isDouble())
            return false;
        const double idValue = entry.value("id").toDouble();
        MonsterEntityId id = static_cast<MonsterEntityId>(idValue);
        if (id == 0 || loaded.contains(id))
            return false;

        if (!entry.value("x").isDouble() || !entry.value("y").isDouble())
            return false;
        const int x = static_cast<int>(entry.value("x").toDouble());
        const int y = static_cast<int>(entry.value("y").toDouble());
        if (x < 0 || y < 0)
            return false;

        const QString templateName = entry.value("template").toString();
        if (templateName.isEmpty())
            return false;

        const QPoint position(x, y);
        if (byTile.contains(tileKey(position)))
            return false;

        MonsterState monster;
        monster.id = id;
        monster.position = position;
        monster.templateName = templateName;
        monster.variant = qMax(1, entry.value("variant").toInt(1));
        monster.origin = originFrom(entry.value("origin").toString());
        monster.alive = entry.value("alive").toBool();
        if (!monster.alive)
            continue;

        loaded.insert(id, monster);
        byTile.insert(tileKey(position), id);
        nextId = qMax<MonsterEntityId>(nextId, id + 1);
    }

    if (json.value("nextId").isDouble())
        nextId = qMax<MonsterEntityId>(nextId,
            static_cast<MonsterEntityId>(json.value("nextId").toDouble()));

    m_monsters = loaded;
    m_byTile = byTile;
    m_nextId = nextId;
    return true;
}

int MonsterSpawnEcs::migrateFromMap(const QMap<QPair<int, int>, QString>& monsters)
{
    int migrated = 0;
    for (auto it = monsters.constBegin(); it != monsters.constEnd(); ++it) {
        const QPoint position(it.key().first, it.key().second);
        if (position.x() < 0 || position.y() < 0 || positionTaken(position))
            continue;
        if (spawn(it.value(), position, MonsterOrigin::Unknown, 1) != 0)
            ++migrated;
    }
    return migrated;
}