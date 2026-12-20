#ifndef PLAYTESTCONSOLE_H
#define PLAYTESTCONSOLE_H

#include <QWidget>
#include <QString>
#include <QStringList>

class QLineEdit;
class QPlainTextEdit;
class QEvent;
class QShowEvent;
class PlaytestOverlay;

// Human playtest console (DEBUG builds only, ENABLE_DEBUG_TOOLS). In-game
// (Ctrl+Shift+Y) command line driving the real quest board / flags / inventory
// / dungeon position, with snapshots, bug export and an overlay toggle.
// Inherits QWidget (not QDialog) so it stays OUT of the game's dialog/window
// stack: GameMenu::enterCity()/onDungeonRequested() delete and re-create the
// theCity/DungeonDialog QDialogs, which used to close a parentless QDialog
// console and drop the player back to the main menu. Supports command history
// (Up/Down) and tab completion (command/subcommand). Debug builds only;
// stripped from release.
class PlaytestConsole : public QWidget {
    Q_OBJECT
public:
    explicit PlaytestConsole(QWidget *parent = nullptr);
    void append(const QString &line);
protected:
    bool eventFilter(QObject *obj, QEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void changeEvent(QEvent *e) override;
private slots:
    void onSubmit();
    void onExit();
private:
    void runCommand(const QString &line);
    void printQuests();
    void snapshotSave(const QString &name);
    void snapshotLoad(const QString &name);
    void bugExport(const QString &name);
    // Command history (Up/Down) + tab completion.
    void historyUp();
    void historyDown();
    void tabComplete();
    void applyCompletion(const QString &completion);
    QLineEdit *m_input = nullptr;
    QPlainTextEdit *m_output = nullptr;
    QString m_log;
    QStringList m_history;
    int m_histPos = 0;             // index into m_history; == m_history.size() means live/draft
    QString m_histDraft;
    QStringList m_matches;         // tab-completion candidate list for cycling
    QString m_lastApplied;
    int m_wordStart = -1;
};

#endif // PLAYTESTCONSOLE_H