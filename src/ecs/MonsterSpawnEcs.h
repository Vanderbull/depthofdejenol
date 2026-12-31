#ifndef MONSTER_SPAWN_ECS_H
#define MONSTER_SPAWN_ECS_H

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QPoint>
#include <QRandomGenerator>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>

// Monster-spawn ECS: entities are floor monsters; components are position,
// template/variant, origin, and liveness. Systems are explicit spawn/despawn/
// move/respawn operations driven by a caller-supplied seeded RNG. This is the
// target authority for floor monsters; the dialog can be switched over later
// while keeping the current table-based path as a migration/projection.

using MonsterEntityId = quint64;

enum class MonsterOrigin { Wandering, Lair, Boss, Respawn, Unknown };

struct MonsterState {
    MonsterEntityId id = 0;
    QPoint position{-1, -1};
    QString templateName;
    int variant = 1;
    MonsterOrigin origin = MonsterOrigin::Unknown;
    bool alive = true;
};

struct FloorSpawnRules {
    // Expanded weighted pool (e.g. EncounterBuilder::weightedExpansion).
    QStringList weightedPool;

    // Legal tiles near the player, already filtered for walls/water/pits/stairs/
    // treasure/other monsters. The system picks one and spawns one mob.
    QList<QPoint> wanderingCandidates;

    // Candidate room/floor tiles for fixed lairs. If empty, wanderingCandidates
    // are used. The system picks free tiles and spawns lairCount mobs.
    QList<QPoint> lairTiles;

    // Free tiles for registry respawn. The caller must supply these; the ECS
    // does not know the floor layout.
    QList<QPoint> respawnTiles;

    int wanderingChancePercent = 30;
    int lairCount = 3;
    int originalMonsterCount = 0;
    double respawnFraction = 0.3;
};

class MonsterSpawnEcs {
public:
    static MonsterSpawnEcs& instance();

    void clear();
    int monsterCount() const { return m_monsters.size(); }
    int aliveCount() const;
    const MonsterState* monster(MonsterEntityId id) const;
    MonsterEntityId entityAt(const QPoint& position) const;
    bool positionTaken(const QPoint& position) const;

    MonsterEntityId spawn(const QString& templateName, const QPoint& position,
                          MonsterOrigin origin, int variant = 1,
                          bool replaceExisting = false);
    bool despawn(MonsterEntityId id);
    bool move(MonsterEntityId id, const QPoint& to);
    QVector<MonsterState> aliveMonsters() const;
    QVector<MonsterState> allMonsters() const;

    bool spawnWandering(const FloorSpawnRules& rules, QRandomGenerator& rng);
    bool spawnLairs(const FloorSpawnRules& rules, QRandomGenerator& rng);
    bool spawnBoss(const QString& bossName, const QPoint& position,
                   bool replaceExisting = true);
    int respawn(const FloorSpawnRules& rules, QRandomGenerator& rng);

    // Versioned DTO. Never persist component storage directly.
    QJsonObject toJson() const;
    bool loadFromJson(const QJsonObject& json);

    // Migration from the old tile -> template-name snapshot. Assigns sequential
    // IDs in tile order; the caller persists the resulting IDs on the next save.
    int migrateFromMap(const QMap<QPair<int, int>, QString>& monsters);

private:
    MonsterSpawnEcs() = default;
    MonsterEntityId allocateId();
    MonsterEntityId place(const MonsterState& state, bool replaceExisting);

    QHash<MonsterEntityId, MonsterState> m_monsters;
    QHash<QPair<int, int>, MonsterEntityId> m_byTile;
    MonsterEntityId m_nextId = 1;
};

#endif // MONSTER_SPAWN_ECS_H