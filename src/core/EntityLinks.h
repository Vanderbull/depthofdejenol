#ifndef ENTITYLINKS_H
#define ENTITYLINKS_H

#include <QList>
#include <QtGlobal>

// Shared combat/floor entity registry (docs/ECS.md stage 6, first additive
// sub-facade). A projection: stable entityId, kind, source index (combat index
// or floor list index), and liveness. The combat/floor aggregates stay the
// source of truth; this is the common scope they are projected into.
enum class EntityKind {
    CombatParticipant,
    FloorChest,
    FloorMonster,
    FloorTrap,
    FloorDoor
};

struct EntityRef {
    quint64 entityId = 0;
    EntityKind kind = EntityKind::CombatParticipant;
    int sourceIndex = -1;
    bool alive = true;

    bool operator==(const EntityRef& o) const
    {
        return entityId == o.entityId && kind == o.kind
               && sourceIndex == o.sourceIndex && alive == o.alive;
    }
};

using EntityRegistry = QList<EntityRef>;

class EntityLinks {
public:
    EntityLinks() = default;
    explicit EntityLinks(const EntityRegistry& registry) : m_entities(registry) {}

    const EntityRegistry& registry() const { return m_entities; }
    int size() const { return m_entities.size(); }

    const EntityRef* find(quint64 entityId) const
    {
        for (const EntityRef& e : m_entities)
            if (e.entityId == entityId) return &e;
        return nullptr;
    }

    const EntityRef* findBySource(EntityKind kind, int sourceIndex) const
    {
        if (sourceIndex < 0) return nullptr;
        for (const EntityRef& e : m_entities)
            if (e.kind == kind && e.sourceIndex == sourceIndex) return &e;
        return nullptr;
    }

    bool add(EntityRef ref)
    {
        if (ref.entityId == 0 || ref.sourceIndex < 0) return false;
        if (find(ref.entityId)) return false;
        if (findBySource(ref.kind, ref.sourceIndex)) return false;
        m_entities.append(ref);
        return true;
    }

    bool remove(quint64 entityId)
    {
        for (int i = 0; i < m_entities.size(); ++i) {
            if (m_entities[i].entityId == entityId) {
                m_entities.removeAt(i);
                return true;
            }
        }
        return false;
    }

    bool setAlive(quint64 entityId, bool alive)
    {
        for (EntityRef& e : m_entities) {
            if (e.entityId == entityId) {
                e.alive = alive;
                return true;
            }
        }
        return false;
    }

    // Replace the projection from a validated snapshot; false leaves the
    // registry unchanged.
    bool rebuild(const EntityRegistry& registry)
    {
        for (int i = 0; i < registry.size(); ++i) {
            const EntityRef& e = registry[i];
            if (e.entityId == 0 || e.sourceIndex < 0) return false;
            for (int j = 0; j < i; ++j) {
                const EntityRef& p = registry[j];
                if (p.entityId == e.entityId) return false;
                if (p.kind == e.kind && p.sourceIndex == e.sourceIndex) return false;
            }
        }
        m_entities = registry;
        return true;
    }

    bool operator==(const EntityLinks& o) const { return m_entities == o.m_entities; }

private:
    EntityRegistry m_entities;
};

#endif // ENTITYLINKS_H