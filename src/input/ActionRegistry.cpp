#include "ActionRegistry.h"

#include <QSettings>
#include <QFileInfo>
#include <QDebug>

namespace input {
namespace {

const char* kSettingsPath = "src/game_settings.ini";
const char* kGroup = "Controls";

// Actions that must stay reachable: unbinding them can trap the player (ESC is
// the only way out of the dungeon to the main menu).
bool isReserved(const QString& id) { return id == "main.menu"; }

QString seqToString(const QKeySequence& k) { return k.toString(QKeySequence::PortableText); }

} // namespace

ActionRegistry& ActionRegistry::instance()
{
    static ActionRegistry reg;
    return reg;
}

ActionRegistry::ActionRegistry() = default;

void ActionRegistry::buildDefaultActions()
{
    auto add = [this](const QString& id, const QString& label, const QString& category,
                     ActionContext ctx, const QString& key) {
        ActionDef d;
        d.id = id; d.label = label; d.category = category; d.context = ctx;
        d.defaultKey = QKeySequence(key);
        m_actions.append(d);
        m_current.insert(id, d.defaultKey);
    };

    // --- Movement ---
    add("move.forward",   "Move Forward",  "Movement", ActionContext::Exploration, "Up");
    add("move.backward",  "Move Backward", "Movement", ActionContext::Exploration, "Down");
    add("move.left",      "Move Left",     "Movement", ActionContext::Exploration, "Left");
    add("move.right",     "Move Right",    "Movement", ActionContext::Exploration, "Right");
    add("rotate.left",    "Rotate Left",   "Movement", ActionContext::Exploration, "Q");
    add("rotate.right",   "Rotate Right",  "Movement", ActionContext::Exploration, "E");

    // --- Actions / system (exploration) ---
    add("stairs",         "Use Stairs",    "System",   ActionContext::Exploration, "T");
    add("fight",          "Fight",         "Actions",  ActionContext::Exploration, "F");
    add("open",           "Open/Interact", "Actions",  ActionContext::Exploration, "O");
    add("rest",           "Rest",          "Actions",  ActionContext::Exploration, "R");
    add("eat",            "Eat",           "Actions",  ActionContext::Exploration, "H");
    add("spell",          "Cast Spell",    "Actions",  ActionContext::Exploration, "S");
    add("teleport",       "Teleport",      "Actions",  ActionContext::Exploration, "U");
    add("drop",           "Drop",          "Actions",  ActionContext::Exploration, "D");

    // --- UI (exploration) ---
    add("inventory",      "Inventory",     "UI",       ActionContext::Exploration, "I");
    add("character.sheet","Character Sheet","UI",      ActionContext::Exploration, "1");
    add("party.info",     "Party Info",    "UI",       ActionContext::Exploration, "C");
    add("map",            "Toggle Map",    "UI",       ActionContext::Exploration, "M");
    add("reveal.map",     "Reveal Map",    "UI",       ActionContext::Exploration, "V");
    add("spell.buffers",  "Spell Buffers", "UI",       ActionContext::Exploration, "B");
    add("main.menu",      "Main Menu (ESC)","System",  ActionContext::Exploration, "Esc");

    // --- Spell buffer slots (work in combat too) ---
    for (int i = 0; i < 9; ++i) {
        add(QString("spell.buffer.%1").arg(i), QString("Cast Spell Buffer %1").arg(i),
            "Actions", ActionContext::Both, QString("F%1").arg(i + 1));
    }

    // --- Combat (tick engine) ---
    add("combat.auto",        "Auto-Toggle",       "Combat", ActionContext::Combat, "F");
    add("combat.defend",      "Defend",            "Combat", ActionContext::Combat, "D");
    add("combat.group.0",     "Target Group 1",    "Combat", ActionContext::Combat, "Z");
    add("combat.group.1",     "Target Group 2",    "Combat", ActionContext::Combat, "X");
    add("combat.group.2",     "Target Group 3",    "Combat", ActionContext::Combat, "C");
    add("combat.group.3",     "Target Group 4",    "Combat", ActionContext::Combat, "V");
    add("combat.spell",       "Cast Spell",        "Combat", ActionContext::Combat, "S");
    add("combat.next.active", "Next Active Character", "Combat", ActionContext::Combat, "Tab");
    add("combat.prev.active", "Previous Active Character","Combat", ActionContext::Combat, "Backtab");

    // --- Help overlay (accessible anytime): "?" (Shift+Slash) + a Help button ---
    {
        ActionDef d;
        d.id = "help"; d.label = "Help / Keybindings"; d.category = "UI";
        d.context = ActionContext::Both;
        d.defaultKey = QKeySequence(Qt::ShiftModifier | Qt::Key_Slash);
        m_actions.append(d);
        m_current.insert("help", d.defaultKey);
    }
}

void ActionRegistry::load()
{
    if (m_loaded) return;
    if (m_actions.isEmpty()) buildDefaultActions();
    QSettings settings(kSettingsPath, QSettings::IniFormat);
    for (const ActionDef& d : m_actions) {
        const QKeySequence k(settings.value(QString("%1/%2").arg(kGroup, d.id)).toString());
        if (!k.isEmpty()) m_current.insert(d.id, k);
        else m_current.insert(d.id, d.defaultKey);
    }
    m_loaded = true;
}

void ActionRegistry::save() const
{
    QSettings settings(kSettingsPath, QSettings::IniFormat);
    for (const ActionDef& d : m_actions) {
        const QKeySequence k = m_current.value(d.id);
        if (k.isEmpty()) settings.remove(QString("%1/%2").arg(kGroup, d.id));
        else settings.setValue(QString("%1/%2").arg(kGroup, d.id), seqToString(k));
    }
    settings.sync();
}

int ActionRegistry::indexById(const QString& id) const
{
    for (int i = 0; i < m_actions.size(); ++i)
        if (m_actions[i].id == id) return i;
    return -1;
}

const ActionDef* ActionRegistry::actionById(const QString& id) const
{
    const int i = indexById(id);
    return i >= 0 ? &m_actions[i] : nullptr;
}

QKeySequence ActionRegistry::currentKey(const QString& id) const
{
    return m_current.value(id);
}

QKeySequence ActionRegistry::defaultKey(const QString& id) const
{
    const ActionDef* d = actionById(id);
    return d ? d->defaultKey : QKeySequence();
}

QStringList ActionRegistry::usersOfKey(const QKeySequence& key, ActionContext ctx,
                                      const QString& excludeId) const
{
    QStringList out;
    if (key.isEmpty()) return out;
    for (const ActionDef& d : m_actions) {
        if (d.id == excludeId) continue;
        const bool ctxOk = (d.context == ActionContext::Both) || (d.context == ctx);
        if (!ctxOk) continue;
        if (m_current.value(d.id) == key) out.append(d.id);
    }
    return out;
}

QStringList ActionRegistry::rebind(const QString& id, const QKeySequence& key, bool* accepted)
{
    if (accepted) *accepted = true;
    const ActionDef* d = actionById(id);
    if (!d) { if (accepted) *accepted = false; return {}; }
    if (isReservedId(id)) { if (accepted) *accepted = false; return {}; }
    if (key.isEmpty()) { clear(id); return {}; }

    // Conflict within the same context (Both counts against both contexts).
    const QStringList conflicts = usersOfKey(key, d->context, id);
    if (!conflicts.isEmpty()) {
        if (accepted) *accepted = false;
        return conflicts;
    }
    applyBinding(id, key);
    return {};
}

bool ActionRegistry::clear(const QString& id)
{
    if (isReservedId(id)) return false;
    applyBinding(id, QKeySequence());
    return true;
}

void ActionRegistry::applyBinding(const QString& id, const QKeySequence& key)
{
    if (indexById(id) < 0) return;
    if (key.isEmpty()) m_current.remove(id);
    else m_current.insert(id, key);
}

void ActionRegistry::resetAction(const QString& id)
{
    const ActionDef* d = actionById(id);
    if (!d) return;
    applyBinding(id, d->defaultKey);
}

void ActionRegistry::resetAll()
{
    for (const ActionDef& d : m_actions)
        applyBinding(d.id, d.defaultKey);
}

bool ActionRegistry::isReservedId(const QString& id) { return isReserved(id); }

QString ActionRegistry::keyDisplayName(const QKeySequence& key)
{
    if (key.isEmpty()) return QStringLiteral("—");
    // Portable text gives readable names like "F1", "Shift+/".
    return key.toString(QKeySequence::PortableText);
}

} // namespace input