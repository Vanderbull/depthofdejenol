#include "Library.h"

#include <QDateTime>
#include <QMetaType>

namespace {

constexpr const char* kVersion = "1";

// In-memory single source of truth. Flushed to the global save on
// packStateForSaving() (save/autosave) and restored from it on
// loadFullGameState() (loadFromSaveMap). New game => empty (no "Library" key).
QVariantMap& data()
{
    static QVariantMap d;
    if (!d.contains("version"))
        d["version"] = QString::fromLatin1(kVersion);
    return d;
}

QVariantMap creaturesMap(const QVariantMap& d)
{
    return d.value("creatures").toMap();
}

QVariantMap itemsMap(const QVariantMap& d)
{
    return d.value("items").toMap();
}

QString nowIso()
{
    return QDateTime::currentDateTime().toString(Qt::ISODate);
}

// Drop entries with an empty key (corrupt/hand-edited saves) so the map stays
// well-formed. Called on load; record paths never produce empty keys.
void pruneDeadEntries(QVariantMap& d)
{
    auto prune = [](QVariantMap& m) {
        for (auto it = m.begin(); it != m.end(); ) {
            if (it.key().trimmed().isEmpty())
                it = m.erase(it);
            else
                ++it;
        }
    };
    QVariantMap creatures = d.value("creatures").toMap();
    prune(creatures);
    d["creatures"] = QVariant::fromValue(creatures);
    QVariantMap items = d.value("items").toMap();
    prune(items);
    d["items"] = QVariant::fromValue(items);
    if (!d.contains("version"))
        d["version"] = QString::fromLatin1(kVersion);
}

} // namespace

// ---------------------------------------------------------------- write path

void Library::recordCreatureSeen(const QString& name, int creatureId)
{
    if (name.trimmed().isEmpty()) return;
    QVariantMap d = data();
    QVariantMap creatures = creaturesMap(d);
    QVariantMap e = creatures.value(name).toMap();
    if (e.isEmpty()) {
        e["id"] = creatureId;
        e["kill_count"] = 0;
        e["first_seen"] = nowIso();
    } else if (creatureId >= 0) {
        e["id"] = creatureId; // backfill id if it was unknown
    }
    creatures[name] = e;
    d["creatures"] = QVariant::fromValue(creatures);
    data() = d;
}

void Library::recordCreatureKilled(const QString& name, int creatureId)
{
    if (name.trimmed().isEmpty()) return;
    QVariantMap d = data();
    QVariantMap creatures = creaturesMap(d);
    QVariantMap e = creatures.value(name).toMap();
    if (e.isEmpty()) {
        // Killed without ever being "seen" still counts as discovered.
        e["id"] = creatureId;
        e["kill_count"] = 0;
        e["first_seen"] = nowIso();
    } else if (creatureId >= 0) {
        e["id"] = creatureId;
    }
    // Monotonic: kill_count only increments.
    e["kill_count"] = e.value("kill_count", 0).toInt() + 1;
    creatures[name] = e;
    d["creatures"] = QVariant::fromValue(creatures);
    data() = d;
}

void Library::recordItemSeen(const QString& name, int itemId, const QString& category)
{
    if (name.trimmed().isEmpty()) return;
    QVariantMap d = data();
    QVariantMap items = itemsMap(d);
    QVariantMap e = items.value(name).toMap();
    if (e.isEmpty()) {
        e["id"] = itemId;
        e["category"] = category;
        e["discovered"] = true;
        e["identified"] = false; // unidentified: stats hidden (we store none)
        e["first_seen"] = nowIso();
        e["identified_at"] = QString();
    } else {
        if (itemId >= 0) e["id"] = itemId;
        if (!category.isEmpty()) e["category"] = category;
        e["discovered"] = true; // never reverts
    }
    items[name] = e;
    d["items"] = QVariant::fromValue(items);
    data() = d;
}

void Library::recordItemIdentified(const QString& name, int itemId, const QString& category)
{
    if (name.trimmed().isEmpty()) return;
    QVariantMap d = data();
    QVariantMap items = itemsMap(d);
    QVariantMap e = items.value(name).toMap();
    if (e.isEmpty()) {
        // Identifying an item that was never logged still records it as seen+identified.
        e["id"] = itemId;
        e["category"] = category;
        e["discovered"] = true;
        e["identified"] = true;
        e["first_seen"] = nowIso();
        e["identified_at"] = nowIso();
    } else {
        if (itemId >= 0) e["id"] = itemId;
        if (!category.isEmpty()) e["category"] = category;
        e["discovered"] = true;
        e["identified"] = true; // monotonic: stays identified
        if (e.value("identified_at").toString().isEmpty())
            e["identified_at"] = nowIso();
    }
    items[name] = e;
    d["items"] = QVariant::fromValue(items);
    data() = d;
}

// ---------------------------------------------------------------- read path

bool Library::isCreatureDiscovered(const QString& name)
{
    return creaturesMap(data()).contains(name);
}

bool Library::isItemDiscovered(const QString& name)
{
    const QVariantMap items = itemsMap(data());
    return items.contains(name) && items.value(name).toMap().value("discovered", true).toBool();
}

bool Library::isItemIdentified(const QString& name)
{
    const QVariantMap items = itemsMap(data());
    if (!items.contains(name)) return false;
    return items.value(name).toMap().value("identified", false).toBool();
}

int Library::creatureKillCount(const QString& name)
{
    return creaturesMap(data()).value(name).toMap().value("kill_count", 0).toInt();
}

int Library::creatureDetailsTier(const QString& name)
{
    const int kills = creatureKillCount(name);
    if (kills >= kFullAfterKills) return kTierFull;
    if (kills >= kStatsAfterKills) return kTierStats;
    return kTierSeen;
}

int Library::discoveredCreatureCount()
{
    return creaturesMap(data()).size();
}

int Library::discoveredItemCount()
{
    const QVariantMap items = itemsMap(data());
    int n = 0;
    for (const QVariant& v : items)
        if (v.toMap().value("discovered", true).toBool()) ++n;
    return n;
}

int Library::identifiedItemCount()
{
    const QVariantMap items = itemsMap(data());
    int n = 0;
    for (const QVariant& v : items)
        if (v.toMap().value("identified", false).toBool()) ++n;
    return n;
}

QStringList Library::discoveredCreatureNames()
{
    QStringList out = creaturesMap(data()).keys();
    out.sort();
    return out;
}

QStringList Library::discoveredItemNames()
{
    QStringList out;
    const QVariantMap items = itemsMap(data());
    for (auto it = items.cbegin(); it != items.cend(); ++it)
        if (it.value().toMap().value("discovered", true).toBool()) out << it.key();
    out.sort();
    return out;
}

QStringList Library::identifiedItemNames()
{
    QStringList out;
    const QVariantMap items = itemsMap(data());
    for (auto it = items.cbegin(); it != items.cend(); ++it)
        if (it.value().toMap().value("identified", false).toBool()) out << it.key();
    out.sort();
    return out;
}

// ---------------------------------------------------------------- persistence

QVariantMap Library::toSaveMap()
{
    QVariantMap d = data();
    pruneDeadEntries(d);
    return d;
}

void Library::loadFromSaveMap(const QVariantMap& map)
{
    QVariantMap d = map;
    pruneDeadEntries(d);
    if (!d.contains("version"))
        d["version"] = QString::fromLatin1(kVersion);
    data() = d;
}

void Library::reset()
{
    QVariantMap d;
    d["version"] = QString::fromLatin1(kVersion);
    d["creatures"] = QVariantMap{};
    d["items"] = QVariantMap{};
    data() = d;
}