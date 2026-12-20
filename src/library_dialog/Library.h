#ifndef LIBRARY_H
#define LIBRARY_H

#include <QString>
#include <QStringList>
#include <QVariantMap>

// Persistent, town-wide Guild Encyclopedia shared across every character in
// the Guilds of Marlith. It starts empty and fills out as the party encounters
// monsters, loots items and identifies gear.
//
// Storage: the global save (gameStateManager's m_gameStateData["Library"]),
// flushed on save via packStateForSaving() and restored on loadFullGameState()
// via loadFromSaveMap(). Because it lives in the GLOBAL save — not in any
// per-character file — discoveries/identifications are shared across all
// characters and survive permadeath. A new game has no "Library" key, so the
// Library starts empty.
//
// Keyed by monster/item NAME (the game's runtime identifier); the numeric id is
// stored as metadata when the recording hook provides it. The Library stores
// discovery/PROGRESS only — never hidden stats. Creature stats/weaknesses/drops/
// floor come from the static bestiary and are revealed per discovery tier; item
// stats come from the static item database and are revealed only once
// identified. This guarantees unidentified items cannot leak stats, even from
// the save.
//
// Invariants: monotonic — once discovered/identified, never reverts; kill
// count never decreases.
class Library {
public:
    // Creature discovery tiers, derived from kill_count.
    static constexpr int kTierSeen   = 0; // name only (encountered)
    static constexpr int kTierStats  = 1; // kill_count >= kStatsAfterKills -> stats
    static constexpr int kTierFull   = 2; // kill_count >= kFullAfterKills -> weaknesses/drops/floor
    static constexpr int kStatsAfterKills = 1;
    static constexpr int kFullAfterKills  = 5;

    // --- Write path (wired to game events) ---
    static void recordCreatureSeen(const QString& name, int creatureId = -1);
    static void recordCreatureKilled(const QString& name, int creatureId = -1);
    static void recordItemSeen(const QString& name, int itemId = -1,
                              const QString& category = QString());
    static void recordItemIdentified(const QString& name, int itemId = -1,
                                    const QString& category = QString());

    // --- Read path (UI / queries) ---
    static bool isCreatureDiscovered(const QString& name);
    static bool isItemDiscovered(const QString& name);
    static bool isItemIdentified(const QString& name);
    static int creatureKillCount(const QString& name);
    // 0 = seen (name), 1 = killed>=1 (stats), 2 = killed>=kFullAfterKills (full).
    static int creatureDetailsTier(const QString& name);
    static int discoveredCreatureCount();
    static int discoveredItemCount();
    static int identifiedItemCount();
    static QStringList discoveredCreatureNames();
    static QStringList discoveredItemNames();
    static QStringList identifiedItemNames();

    // --- Persistence (global save) ---
    static QVariantMap toSaveMap();
    static void loadFromSaveMap(const QVariantMap& map);
    static void reset();
};

#endif // LIBRARY_H