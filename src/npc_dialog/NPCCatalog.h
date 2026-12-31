#ifndef NPC_CATALOG_H
#define NPC_CATALOG_H

#include <QList>
#include <QString>
#include <QStringList>

// Immutable NPC definitions. IDs are stable keys and must never be derived from
// display text: renames/localization must not change selection or persistence.
struct NPC {
    QString id;          // stable, e.g. "guildmaster_borin"
    QString name;
    QString role;
    QString personality;
    QString greeting;
    QStringList hints;   // dungeon hints
    QString location;    // where in the city
};

// Single source of truth for city NPC definitions. The dialog reads a snapshot
// (NPCDialogModel) for UI rendering; this catalog remains the definition owner.
class NPCCatalog {
public:
    static const QList<NPC>& all();

    // O(1)-style linear lookup is fine at city scale; IDs are the UI key.
    static const NPC* findById(const QString& id);
    static const NPC* findByName(const QString& name);

    static QStringList allHints();
    static QStringList hintsFromId(const QString& id);
};

#endif // NPC_CATALOG_H