#include "PlaytestConsole.h"
#include "playtest/PlaytestOverlay.h"
#include "quest_board/QuestBoardDialog.h"
#include "src/library_dialog/BestiaryDialog.h"
#include "src/library_dialog/Library.h"
#include "engine/ui/EngineCombatPreviewDialog.h"
#include "engine/ui/WorldPreviewDialog.h"
#include "core/DungeonLevelState.h"
#include "core/gameStateManager.h"
#include "dungeon_dialog/DungeonDialog.h"
#include "engine/world/WorldFacade.h"
#include "mainMenu.h"
#include <QtWidgets>
#include <QStringList>
#include <QRegularExpression>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QKeyEvent>

// Quote-aware tokenizer: a run inside single/double quotes is one token and
// the quotes are stripped, so multi-word names ('Large Rat') survive splitting.
static QStringList tokenizeCommandLine(const QString &line) {
    QStringList tokens;
    QString current;
    bool inQuotes = false;
    QChar quote;
    for (const QChar &c : line) {
        if (inQuotes) {
            if (c == quote) inQuotes = false;
            else current += c;
        } else if (c == '\'' || c == '"') {
            inQuotes = true;
            quote = c;
        } else if (c.isSpace()) {
            if (!current.isEmpty()) { tokens << current; current.clear(); }
        } else {
            current += c;
        }
    }
    if (!current.isEmpty()) tokens << current;
    return tokens;
}

PlaytestConsole::PlaytestConsole(QWidget *parent) : QWidget(parent) {
    // Always-on-top playtest tool: stay above all game windows/dialogs.
    // Keep Qt::Window so it stays a proper managed window (close/focus/type);
    // dropping it made the window non-interactive.
    setWindowFlags((windowFlags() | Qt::Window | Qt::WindowStaysOnTopHint));
    setWindowTitle(tr("Playtest Console"));
    auto *layout = new QVBoxLayout(this);
    m_output = new QPlainTextEdit(this);
    m_output->setReadOnly(true);
    m_input = new QLineEdit(this);
    m_input->setPlaceholderText(tr("command (type help)"));
    m_input->installEventFilter(this);
    m_output->installEventFilter(this);
    installEventFilter(this); // filter the console's own (background) clicks too
    auto *buttons = new QHBoxLayout;
    auto *closeBtn = new QPushButton(tr("Close"), this);
    buttons->addWidget(closeBtn);
    buttons->addStretch(1);
    layout->addWidget(m_output, 1);
    layout->addWidget(m_input);
    layout->addLayout(buttons);
    connect(m_input, &QLineEdit::returnPressed, this, &PlaytestConsole::onSubmit);
    connect(closeBtn, &QPushButton::clicked, this, &PlaytestConsole::onExit);
    append(tr("Playtest Console (debug build). Type 'help'. Debug-only: use a throwaway/snapshot save."));
}

void PlaytestConsole::showEvent(QShowEvent *e) {
    QWidget::showEvent(e);
    raise();          // bring to front when opened
    activateWindow(); // take focus
    m_input->setFocus();
}

void PlaytestConsole::changeEvent(QEvent *e) {
    QWidget::changeEvent(e);
    if (e->type() == QEvent::WindowActivate)
        m_input->setFocus();  // refocus after a modal dialog opens/closes or on re-activation
}

void PlaytestConsole::append(const QString &line) {
    m_output->appendPlainText(line);
    m_log += line + "\n";
}

void PlaytestConsole::onSubmit() {
    const QString line = m_input->text().trimmed();
    m_input->clear();
    if (line.isEmpty()) return;
    if (m_history.isEmpty() || m_history.last() != line) m_history.append(line);
    m_histPos = m_history.size();
    m_histDraft.clear();
    m_matches.clear(); m_lastApplied.clear(); m_wordStart = -1;
    append("> " + line);
    runCommand(line);
}

void PlaytestConsole::onExit() { hide(); }

void PlaytestConsole::runCommand(const QString &line) {
    const QStringList t = tokenizeCommandLine(line);
    if (t.isEmpty()) return;
    const QString cmd = t[0].toLower();
    if (cmd == "help") {
        append(tr("Commands:"));
        append(tr("  quests                     list all board quests + progress"));
        append(tr("  quest accept <id>          accept a quest"));
        append(tr("  quest kill <monster> <floor> [n]   report n kills (default 1)"));
        append(tr("  quest fetch <item>         report a fetch item (must be held)"));
        append(tr("  quest complete <id>        turn in a completed quest (awards rewards)"));
        append(tr("  quest reset                clear all quest progress"));
        append(tr("  flag get <key> / set <key> <0|1>   read/write a global value"));
        append(tr("  inventory give <item> [char] | remove <item> [char] [qty]   give/take items"));
        append(tr("  teleport <x> <y>                  teleport player (same floor, debug)"));
        append(tr("  Up/Down                recall command history   Tab completes command/subcommand"));
        append(tr("  (quote multi-word names, e.g. quest kill 'Large Rat' 1 5)"));
        append(tr("  overlay                    toggle the live quest/gold overlay"));
        append(tr("  engine                    run the engine facade in a preview dialog (debug)"));
        append(tr("  world                     run the dungeon/city world facade in a preview dialog (debug)"));
        append(tr("  snap save <name> / snap load <name>   snapshot/restore quest progress"));
        append(tr("  bug export <name>          write log + state to a bug file"));
    } else if (cmd == "clear") {
        m_output->clear();
    } else if (cmd == "quests") {
        printQuests();
    } else if (cmd == "quest") {
        if (t.size() < 2) { append(tr("usage: quest <accept|kill|fetch|complete|reset> ...")); return; }
        const QString sub = t[1].toLower();
        if (sub == "accept") {
            if (t.size() < 3) { append(tr("usage: quest accept <id>")); return; }
            append(QuestBoardDialog::acceptQuest(t[2])
                       ? tr("accepted ") + t[2]
                       : tr("not accepted (unknown/already): ") + t[2]);
        } else if (sub == "kill") {
            if (t.size() < 4) { append(tr("usage: quest kill <monster> <floor> [n]")); return; }
            const QString mon = t[2];
            const int floor = t[3].toInt();
            const int n = t.size() > 4 ? t[4].toInt() : 1;
            int counted = 0;
            for (int i = 0; i < n; ++i) if (QuestBoardDialog::reportKill(mon, floor)) ++counted;
            // Mirror the real combat path so the Guild Encyclopedia updates:
            // sighting (tier 0) + one kill_count increment per simulated kill
            // (kill_count is monotonic; tiers at 1/5 kills). Unknown names are
            // not recorded (matches the real path, which only sees bestiary
            // creatures in combat).
            const QVariantMap be = BestiaryDialog::entry(mon);
            if (!be.isEmpty()) {
                const int id = be.value("id").toInt();
                Library::recordCreatureSeen(mon, id);
                for (int i = 0; i < n; ++i) Library::recordCreatureKilled(mon, id);
            }
            const QString libNote = be.isEmpty()
                ? tr("  (unknown monster: not in encyclopedia)")
                : tr("  encyclopedia: +%1 kill(s) recorded").arg(n);
            append(tr("reportKill %1 floor %2 x%3 -> %4 counted%5")
                        .arg(mon).arg(floor).arg(n).arg(counted).arg(libNote));
        } else if (sub == "fetch") {
            if (t.size() < 3) { append(tr("usage: quest fetch <item>")); return; }
            append(QuestBoardDialog::reportFetch(t[2])
                       ? tr("fetch reported: ") + t[2]
                       : tr("fetch not reported (item not held?): ") + t[2]);
        } else if (sub == "complete") {
            if (t.size() < 3) { append(tr("usage: quest complete <id>")); return; }
            int gold = 0, xp = 0;
            if (QuestBoardDialog::turnIn(t[2], gold, xp))
                append(tr("completed %1: +%2 gold, +%3 xp").arg(t[2]).arg(gold).arg(xp));
            else
                append(tr("cannot complete (not accepted/complete): ") + t[2]);
        } else if (sub == "reset") {
            QuestBoardDialog::reset();
            append(tr("quest board reset (all progress cleared)"));
        } else {
            append(tr("unknown quest sub-command: ") + sub);
        }
    } else if (cmd == "flag") {
        if (t.size() < 3) { append(tr("usage: flag get <key> | flag set <key> <0|1>")); return; }
        auto *gsm = gameStateManager::instance();
        if (t[1].toLower() == "get") {
            append(QString("%1 = %2").arg(t[2]).arg(gsm->getGameValue(t[2]).toString()));
        } else if (t[1].toLower() == "set") {
            if (t.size() < 4) { append(tr("usage: flag set <key> <0|1>")); return; }
            const bool val = (t[3] == "1" || t[3].toLower() == "true");
            gsm->setGameValue(t[2], val);
            append(QString("flag %1 = %2").arg(t[2]).arg(val ? "true" : "false"));
        } else {
            append(tr("usage: flag get <key> | flag set <key> <0|1>"));
        }
    } else if (cmd == "inventory") {
        if (t.size() < 3) { append(tr("usage: inventory give <item> [char] | inventory remove <item> [char] [qty]")); return; }
        const QString sub = t[1].toLower();
        auto *gsm = gameStateManager::instance();
        const int cur = gsm->getCurrentCharacterIndex();
        if (sub == "give") {
            if (t.size() < 3) { append(tr("usage: inventory give <item> [char]")); return; }
            const QString itemName = t[2];
            const int charIdx = (t.size() > 3) ? t[3].toInt() : cur;
            QString reason;
            if (gsm->addItemToCharacterByName(charIdx, itemName, reason))
                append(tr("gave '%1' to character %2").arg(itemName).arg(charIdx));
            else
                append(tr("give failed: ") + reason);
        } else if (sub == "remove") {
            if (t.size() < 3) { append(tr("usage: inventory remove <item> [char] [qty]")); return; }
            const QString itemName = t[2];
            const int charIdx = (t.size() > 3) ? t[3].toInt() : cur;
            const int qty = (t.size() > 4) ? t[4].toInt() : 1;
            auto &members = gsm->getPartyMembers();
            int removed = 0;
            QString lastReason;
            for (int n = 0; n < qty; ++n) {
                // Slot-based removal: find the first slot holding this item, then
                // drop it; indices shift, so re-scan each iteration.
                int slot = -1;
                if (charIdx >= 0 && charIdx < members.size()) {
                    const auto &inv = members[charIdx].inventory;
                    for (int s = 0; s < inv.size(); ++s)
                        if (inv[s].name == itemName) { slot = s; break; }
                }
                if (slot < 0) break;
                QString reason;
                if (gsm->removeItemFromInventory(charIdx, slot, reason)) { ++removed; lastReason = reason; }
                else { append(tr("remove failed: ") + reason); break; }
            }
            const QString suffix = (removed > 0) ? QString("  [") + lastReason + QString("]") : QString("");
            append(tr("removed %1 x '%2' from character %3%4")
                        .arg(removed).arg(itemName).arg(charIdx).arg(suffix));
        } else {
            append(tr("usage: inventory give <item> [char] | inventory remove <item> [char] [qty]"));
        }
    } else if (cmd == "teleport") {
        if (t.size() < 3) { append(tr("usage: teleport <x> <y>   (same floor, bypasses collision; debug-only)")); return; }
        bool ok1 = false, ok2 = false;
        const int x = t[1].toInt(&ok1);
        const int y = t[2].toInt(&ok2);
        if (!ok1 || !ok2) { append(tr("usage: teleport <x> <y>")); return; }
        auto *gsm = gameStateManager::instance();
        // Set the same position the real movement uses (DungeonX/Y), bypassing
        // collision/terrain. Debug-only; map/minimap refresh on the next
        // move/action; floor changes use stairs/teleporters, not this command.
        gsm->setGameValue("DungeonX", x);
        gsm->setGameValue("DungeonY", y);
        append(tr("teleported to (%1, %2), floor %3 (same floor; collision bypassed; "
                  "map/minimap refresh on next move/action; floor changes via stairs/teleporters)")
                  .arg(x).arg(y).arg(gsm->getGameValue("DungeonLevel").toInt()));
    } else if (cmd == "overlay") {
        append(PlaytestOverlay::toggle() ? tr("overlay shown") : tr("overlay hidden"));
    } else if (cmd == "world") {
        append(tr("opening world preview..."));
        GameMenu *menu = nullptr;
        for (QWidget *w : QApplication::topLevelWidgets())
            if ((menu = qobject_cast<GameMenu *>(w))) break;
        auto *dungeon = menu ? menu->dungeon() : nullptr;
        World world;
        if (dungeon) {
            const auto snap = dungeon->worldSnapshot();
            world = fromDungeonFloor(snap.walkable, snap.roomTiles, snap.player,
                                     snap.stairs, snap.level);
        } else {
            auto *gsm = gameStateManager::instance();
            const int level = gsm->getGameValue("DungeonLevel").toInt();
            const QPair<int, int> player{
                gsm->getGameValue("DungeonX").toInt(),
                gsm->getGameValue("DungeonY").toInt()};
            StairPair stairs{QPair<int, int>{-1, -1}, QPair<int, int>{-1, -1}};
            if (level > 0) {
                if (const LevelSnapshot *snap = DungeonLevelRegistry::instance().level(level))
                    stairs = {snap->stairsUp, snap->stairsDown};
            }
            world = generateWorld(30, 40, level, player, stairs);
        }
        auto *dialog = new WorldPreviewDialog(world, this);
        dialog->exec();
        append(tr("world preview closed"));
        delete dialog;
    } else if (cmd == "engine") {
        append(tr("opening engine combat preview..."));
        auto *dialog = new EngineCombatPreviewDialog(this);
        dialog->exec();
        append(tr("engine preview closed"));
        delete dialog;
    } else if (cmd == "snap") {
        if (t.size() < 3) { append(tr("usage: snap save <name> | snap load <name>")); return; }
        if (t[1].toLower() == "save") snapshotSave(t[2]);
        else if (t[1].toLower() == "load") snapshotLoad(t[2]);
        else append(tr("usage: snap save <name> | snap load <name>"));
    } else if (cmd == "bug") {
        if (t.size() < 3 || t[1].toLower() != "export") { append(tr("usage: bug export <name>")); return; }
        bugExport(t[2]);
    } else {
        append(tr("unknown command: ") + cmd + tr(" (type help)"));
    }
}

void PlaytestConsole::printQuests() {
    append(QString("%1 quests on the board:").arg(QuestBoardDialog::availableQuests().size()));
    for (const BoardQuest &q : QuestBoardDialog::availableQuests()) {
        const bool acc = QuestBoardDialog::isAccepted(q.id);
        const bool done = QuestBoardDialog::isComplete(q.id);
        QString prog;
        if (q.isFetch)
            prog = tr("fetch %1 (%2/1)").arg(q.fetchItem).arg(QuestBoardDialog::questFetched(q.id) ? 1 : 0);
        else
            prog = tr("kills %1/%2").arg(QuestBoardDialog::questKills(q.id)).arg(q.killCount);
        append(QString("  %1  %2  acc=%3 done=%4  %5")
                    .arg(q.id)
                    .arg(q.title.left(26))
                    .arg(acc ? 1 : 0)
                    .arg(done ? 1 : 0)
                    .arg(prog));
    }
}

void PlaytestConsole::snapshotSave(const QString &name) {
    QDir().mkpath("playtest_snapshots");
    const QString path = "playtest_snapshots/" + name + ".txt";
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) { append(tr("snap save failed: ") + path); return; }
    QTextStream out(&f);
    for (const QString &id : QuestBoardDialog::acceptedQuests()) {
        const BoardQuest q = QuestBoardDialog::questById(id);
        if (q.id.isEmpty()) continue;
        if (q.isFetch)
            out << (QuestBoardDialog::questFetched(id) ? "F " : "f ") << id << "\n";
        else
            out << "K " << id << " " << QuestBoardDialog::questKills(id) << "\n";
    }
    f.close();
    append(tr("snapshot saved: %1 (%2 quests)").arg(path).arg(QuestBoardDialog::acceptedQuests().size()));
}

void PlaytestConsole::snapshotLoad(const QString &name) {
    const QString path = "playtest_snapshots/" + name + ".txt";
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) { append(tr("snap load failed: ") + path); return; }
    QuestBoardDialog::reset();
    QTextStream in(&f);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;
        const QStringList parts = line.split(' ');
        if (parts.size() < 2) continue;
        const BoardQuest q = QuestBoardDialog::questById(parts[1]);
        if (q.id.isEmpty()) continue;
        QuestBoardDialog::acceptQuest(parts[1]);
        if (parts[0] == "K" && parts.size() >= 3) {
            const int n = parts[2].toInt();
            for (int i = 0; i < n; ++i) QuestBoardDialog::reportKill(q.targetMonster, q.targetFloor);
        } else if (parts[0] == "F") {
            QuestBoardDialog::reportFetch(q.fetchItem);
        }
    }
    f.close();
    append(tr("snapshot loaded: %1 (%2 quests)").arg(path).arg(QuestBoardDialog::acceptedQuests().size()));
}

void PlaytestConsole::bugExport(const QString &name) {
    QDir().mkpath("playtest_bugs");
    const QString path = "playtest_bugs/" + name + ".txt";
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) { append(tr("bug export failed: ") + path); return; }
    QTextStream out(&f);
    out << "Playtest bug export\n";
    out << "Party gold: " << gameStateManager::instance()->getGold() << "\n";
    out << "Accepted quests:\n";
    for (const QString &id : QuestBoardDialog::acceptedQuests()) {
        const BoardQuest q = QuestBoardDialog::questById(id);
        if (q.id.isEmpty()) continue;
        out << "  " << id << "  "
            << (q.isFetch ? QString("fetch ") + q.fetchItem
                         : QString("kills %1/%2").arg(QuestBoardDialog::questKills(id)).arg(q.killCount))
            << (QuestBoardDialog::isComplete(id) ? "  [complete]" : "") << "\n";
    }
    out << "\n--- console log ---\n" << m_log;
    f.close();
    append(tr("bug exported: %1").arg(path));
}

namespace {
QStringList playtestCommands() {
    return {"quests","quest","flag","inventory","teleport","overlay","engine","world","snap","bug","help","clear"};
}
QStringList playtestSubcommands(const QString &cmd) {
    if (cmd == "quest")     return {"accept","kill","fetch","complete","reset"};
    if (cmd == "flag")      return {"get","set"};
    if (cmd == "inventory") return {"give","remove"};
    if (cmd == "snap")      return {"save","load"};
    return {};
}
QString commonPrefixOf(const QStringList &v) {
    if (v.isEmpty()) return {};
    QString p = v.first();
    for (const QString &s : v) while (!s.startsWith(p)) p.chop(1);
    return p;
}
int wordStartAt(const QString &text, int pos) {
    return text.lastIndexOf(' ', pos - 1) + 1;
}
} // namespace

bool PlaytestConsole::eventFilter(QObject *obj, QEvent *e) {
    if (e->type() == QEvent::MouseButtonPress) {
        // A modal dialog can steal focus; clicking the console must activate
        // it and put the caret back in the input so typing resumes.
        activateWindow();
        raise();
        m_input->setFocus();
        return false; // let the click through to the target widget
    }
    if (obj == m_input && e->type() == QEvent::KeyPress) {
        const auto *ke = static_cast<const QKeyEvent *>(e);
        switch (ke->key()) {
        case Qt::Key_Up:    historyUp();   return true;
        case Qt::Key_Down:  historyDown(); return true;
        case Qt::Key_Tab:   tabComplete(); return true;
        case Qt::Key_Backtab: {
            const int pos = m_input->cursorPosition();
            const int ws = wordStartAt(m_input->text(), pos);
            if (!m_matches.isEmpty() && m_wordStart == ws
                && m_input->text().mid(ws, pos - ws) == m_lastApplied) {
                const int idx = m_matches.indexOf(m_lastApplied);
                const int prev = (idx - 1 + m_matches.size()) % m_matches.size();
                m_lastApplied = m_matches.at(prev);
                applyCompletion(m_lastApplied);
            }
            return true;
        }
        default:
            // Any other key leaves history/completion navigation so typing or
            // cursor movement starts fresh on the next Tab/Up/Down.
            if (m_histPos != m_history.size()) { m_histPos = m_history.size(); m_histDraft.clear(); }
            m_matches.clear(); m_lastApplied.clear(); m_wordStart = -1;
            return QWidget::eventFilter(obj, e); // let QLineEdit handle typing/cursor
        }
    }
    return QWidget::eventFilter(obj, e);
}

void PlaytestConsole::historyUp() {
    if (m_history.isEmpty()) return;
    if (m_histPos == m_history.size()) m_histDraft = m_input->text();
    if (m_histPos > 0) {
        --m_histPos;
        m_input->setText(m_history.at(m_histPos));
        m_input->setCursorPosition(m_input->text().length());
    }
    m_matches.clear(); m_lastApplied.clear(); m_wordStart = -1;
}

void PlaytestConsole::historyDown() {
    if (m_history.isEmpty()) return;
    if (m_histPos < m_history.size()) {
        ++m_histPos;
        if (m_histPos == m_history.size()) m_input->setText(m_histDraft);
        else m_input->setText(m_history.at(m_histPos));
        m_input->setCursorPosition(m_input->text().length());
    }
    m_matches.clear(); m_lastApplied.clear(); m_wordStart = -1;
}

void PlaytestConsole::tabComplete() {
    const int pos = m_input->cursorPosition();
    const int ws = wordStartAt(m_input->text(), pos);
    const QString current = m_input->text().mid(ws, pos - ws);
    // Cycle if the current word is exactly the last completion we applied.
    if (!m_matches.isEmpty() && m_wordStart == ws && current == m_lastApplied) {
        const int idx = m_matches.indexOf(m_lastApplied);
        const int next = (idx + 1) % m_matches.size();
        m_lastApplied = m_matches.at(next);
        applyCompletion(m_lastApplied);
        return;
    }
    // Fresh completion: first token = command, else subcommand of the command.
    const QString text = m_input->text();
    const bool firstToken = (ws == 0);
    QStringList candidates = firstToken ? playtestCommands()
                                       : playtestSubcommands(text.split(' ').value(0).toLower());
    QStringList matches;
    for (const QString &c : candidates)
        if (c.startsWith(current, Qt::CaseInsensitive)) matches << c;
    if (matches.isEmpty()) { m_matches.clear(); m_lastApplied.clear(); m_wordStart = -1; return; }
    m_matches = matches;
    m_wordStart = ws;
    const QString prefix = commonPrefixOf(matches);
    m_lastApplied = prefix;
    applyCompletion(prefix);
}

void PlaytestConsole::applyCompletion(const QString &completion) {
    QString text = m_input->text();
    const int pos = m_input->cursorPosition();
    text.replace(m_wordStart, pos - m_wordStart, completion);
    m_input->setText(text);
    m_input->setCursorPosition(m_wordStart + completion.length());
}