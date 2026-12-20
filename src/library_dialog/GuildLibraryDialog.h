#ifndef GUILDLIBRARYDIALOG_H
#define GUILDLIBRARYDIALOG_H

#include <QDialog>
#include <QString>

class QTabWidget;
class QListWidget;
class QListWidgetItem;
class QTextEdit;
class QComboBox;
class QLabel;
class QPushButton;

// Persistent Guild Encyclopedia UI (plan Section 4). Two tabs:
//   Creatures — discovered monsters; detail shows only fields unlocked by the
//               creature's discovery tier, masking the rest as "???".
//   Items     — filterable list of discovered gear; full stats only when
//               identified, otherwise "Unidentified" + basic info (no stats).
// Read-only over the persistent Library (global save). Opens from the
// Guilds/Marlith town screen. Does not modify the old manual LibraryDialog.
class GuildLibraryDialog : public QDialog {
    Q_OBJECT
public:
    explicit GuildLibraryDialog(QWidget *parent = nullptr);

private slots:
    void onCreatureSelected(QListWidgetItem *item);
    void onItemSelected(QListWidgetItem *item);
    void onItemFilterChanged(int index);
    void onExitClicked();

private:
    void setupUi();
    void refreshCreatures();
    void populateItemFilter();
    void refreshItems();
    void updateCounts();
    void showCreature(const QString& name);
    void showItem(const QString& name);
    QString creatureHtml(const QString& name) const;
    QString itemHtml(const QString& name) const;
    QStringList creatureDropNames(const QString& name) const;

    QListWidget *m_creatureList = nullptr;
    QTextEdit *m_creatureText = nullptr;
    QListWidget *m_itemList = nullptr;
    QTextEdit *m_itemText = nullptr;
    QComboBox *m_itemFilter = nullptr;
    QLabel *m_countLabel = nullptr;
    QPushButton *m_exitBtn = nullptr;
};

#endif // GUILDLIBRARYDIALOG_H