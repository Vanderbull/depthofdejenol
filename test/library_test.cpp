// Persistence proof for the Guild Encyclopedia Library (Sections 2+3).
// Verifies: a new game starts empty; discoveries/identifications persist across
// a save/load round-trip (simulating a character switch + permadeath, since the
// Library lives in the GLOBAL save, not per-character files); creature tiers
// derive from kill_count; unidentified items store no hidden stats (leak-proof);
// and invariants are monotonic (kill_count increments, identified never reverts).
#include <QCoreApplication>
#include <QDebug>
#include <QVariantMap>
#include "src/library_dialog/Library.h"

static int g_fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { qDebug() << "FAIL:" << msg; ++g_fail; } else qDebug() << "PASS:" << msg; } while (0)

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);

    // 1. New game starts empty (no "Library" key in a fresh save).
    Library::reset();
    CHECK(Library::discoveredCreatureCount() == 0, "new game: 0 creatures discovered");
    CHECK(Library::discoveredItemCount() == 0, "new game: 0 items discovered");

    // 2. Record a creature (seen, then killed twice) and items (seen / identified).
    Library::recordCreatureSeen("Goblin", 0);
    Library::recordCreatureKilled("Goblin", 0);
    Library::recordCreatureKilled("Goblin", 0);
    Library::recordItemSeen("Sword", 100, "weapon");
    Library::recordItemIdentified("Sword", 100, "weapon");
    Library::recordItemSeen("Ring", 200, "ring");  // picked up but NOT identified

    CHECK(Library::isCreatureDiscovered("Goblin"), "Goblin discovered");
    CHECK(Library::creatureKillCount("Goblin") == 2, "Goblin kill_count == 2");
    CHECK(Library::creatureDetailsTier("Goblin") == Library::kTierStats,
          "Goblin tier == stats (2 kills < 5)");
    CHECK(Library::isItemDiscovered("Sword"), "Sword discovered");
    CHECK(Library::isItemIdentified("Sword"), "Sword identified");
    CHECK(Library::isItemDiscovered("Ring"), "Ring discovered (picked up)");
    CHECK(!Library::isItemIdentified("Ring"), "Ring NOT identified (unidentified hides stats)");
    CHECK(Library::identifiedItemCount() == 1, "exactly 1 identified item");
    CHECK(Library::discoveredItemCount() == 2, "2 items discovered");

    // 3. Tier escalation: kill Goblin 3 more (total 5) -> full details.
    for (int i = 0; i < 3; ++i) Library::recordCreatureKilled("Goblin", 0);
    CHECK(Library::creatureKillCount("Goblin") == 5, "Goblin kill_count == 5 after 3 more kills");
    CHECK(Library::creatureDetailsTier("Goblin") == Library::kTierFull,
          "Goblin tier == full at 5 kills");

    // 4. Monotonic invariants: kill_count never decreases; identified never reverts.
    Library::recordCreatureKilled("Goblin", 0);
    CHECK(Library::creatureKillCount("Goblin") == 6, "kill_count monotonic (6 after +1)");
    Library::recordItemIdentified("Ring", 200, "ring");  // identify the ring
    CHECK(Library::isItemIdentified("Ring"), "Ring now identified");
    CHECK(Library::isItemIdentified("Sword"), "Sword still identified (no revert)");

    // 5. Persistence round-trip: simulate the global save (toSaveMap) then a
    //    load (loadFromSaveMap) — as reloading after a character switch or
    //    permadeath. Because the Library lives in the global save, it must
    //    survive and stay shared (not per-character).
    QVariantMap saved = Library::toSaveMap();
    Library::reset();                 // fresh in-memory state (character switch)
    Library::loadFromSaveMap(saved);  // restore from the global save (permadeath-safe)
    CHECK(Library::isCreatureDiscovered("Goblin"), "Goblin still discovered after reload");
    CHECK(Library::creatureKillCount("Goblin") == 6, "Goblin kill_count == 6 after reload (monotonic)");
    CHECK(Library::creatureDetailsTier("Goblin") == Library::kTierFull, "Goblin still full tier after reload");
    CHECK(Library::isItemIdentified("Sword"), "Sword still identified after reload");
    CHECK(Library::isItemIdentified("Ring"), "Ring still identified after reload");
    CHECK(Library::discoveredCreatureCount() == 1, "1 creature after reload");
    CHECK(Library::discoveredItemCount() == 2, "2 items after reload");
    CHECK(Library::identifiedItemCount() == 2, "2 identified items after reload");

    // 6. Unidentified item stores NO stats (leak-proof): the saved entry has
    //    identity/discovery metadata only — no stat/effect keys.
    Library::reset();
    Library::recordItemSeen("Amulet", 300, "ring");  // never identified
    QVariantMap saved2 = Library::toSaveMap();
    const QVariantMap items = saved2.value("items").toMap();
    const QVariantMap amulet = items.value("Amulet").toMap();
    CHECK(!amulet.contains("known_stats") && !amulet.contains("stats")
              && !amulet.contains("effects") && !amulet.contains("magical"),
          "Amulet entry stores no hidden stats (leak-proof)");
    CHECK(!amulet.value("identified", false).toBool(), "Amulet entry not identified in save");

    // 7. Reset returns to empty.
    Library::reset();
    CHECK(Library::discoveredCreatureCount() == 0 && Library::discoveredItemCount() == 0,
          "reset returns to empty");

    if (g_fail == 0) {
        qDebug() << "=== LIBRARY PASS: all checks ===";
        return 0;
    }
    qDebug() << "=== LIBRARY FAIL:" << g_fail << "check(s) ===";
    return 1;
}