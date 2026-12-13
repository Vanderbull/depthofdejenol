#pragma once
// Central input-action registry — the single source of truth for every logical
// action. Feeds the in-game help overlay (read-only) and the Options keybinding
// tab (rebind), and backs dungeon key dispatch so rebinds actually take effect.
#include <QString>
#include <QKeySequence>
#include <QVector>
#include <QHash>
#include <QStringList>

namespace input {

enum class ActionContext { Exploration, Combat, Both };

struct ActionDef {
    QString id;             // stable id, e.g. "move.forward"
    QString label;          // display label, e.g. "Move Forward"
    QString category;       // "Movement", "Combat", "UI", "System"
    ActionContext context = ActionContext::Exploration;
    QKeySequence defaultKey;
};

class ActionRegistry {
public:
    static ActionRegistry& instance();

    void load();                    // read bindings from game_settings.ini [Controls/]
    void save() const;              // write current bindings to game_settings.ini
    void resetAll();                // reset every binding to its default
    void resetAction(const QString& id);

    const QVector<ActionDef>& actions() const { return m_actions; }
    int indexById(const QString& id) const;
    const ActionDef* actionById(const QString& id) const;
    QKeySequence currentKey(const QString& id) const;   // empty = unbound
    QKeySequence defaultKey(const QString& id) const;

    // Rebind id to key. On conflict, returns the ids of other actions in the
    // same context currently using that key (empty = success). `accepted` is
    // false when the rebind was rejected (reserved id / invalid key).
    QStringList rebind(const QString& id, const QKeySequence& key, bool* accepted = nullptr);

    // Unbind id (no key). Rejected for reserved ids.
    bool clear(const QString& id);

    // Ids of non-excluded actions in ctx currently using key (for conflict UI).
    QStringList usersOfKey(const QKeySequence& key, ActionContext ctx,
                           const QString& excludeId = QString()) const;

    static bool isReservedId(const QString& id);   // can't be cleared/rebind away
    static QString keyDisplayName(const QKeySequence& key);

private:
    ActionRegistry();
    void buildDefaultActions();
    void applyBinding(const QString& id, const QKeySequence& key);

    QVector<ActionDef> m_actions;
    QHash<QString, QKeySequence> m_current;   // id -> current key (empty = unbound)
    bool m_loaded = false;
};

} // namespace input