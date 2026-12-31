#ifndef NPCDIALOG_H
#define NPCDIALOG_H

#include <QDialog>
#include <QString>
#include <QStringList>
#include <QList>
#include <QObject>

#include "NPCCatalog.h"
#include "NPCDialogModel.h"

class QListWidget;
class QListWidgetItem;
class QTextEdit;
class QLabel;
class QPushButton;

// NPC dialog: talk to city NPCs for personality and dungeon hints.
// The dialog addresses NPCs by stable ID through NPCDialogModel; the legacy
// name-based helpers below remain for compatibility.
class NPCDialog : public QDialog {
    Q_OBJECT

public:
    explicit NPCDialog(QWidget *parent = nullptr);
    ~NPCDialog() override;

    // All NPCs in the city.
    static QList<NPC> allNPCs();

    // An NPC by name, or an invalid NPC (empty name) when not found.
    static NPC npcByName(const QString& name);

    // Hints from all NPCs.
    static QStringList allHints();

    // Hints from a specific NPC.
    static QStringList hintsFrom(const QString& name);

private slots:
    void onNPCSelected(QListWidgetItem *item);
    void onTalkClicked();
    void onHintClicked();
    void onExitClicked();

private:
    void setupUi();
    void refreshList();
    void refreshDetail();

    QListWidget *m_npcList = nullptr;
    QTextEdit *m_detailText = nullptr;
    QLabel *m_nameLabel = nullptr;
    QLabel *m_roleLabel = nullptr;
    QPushButton *m_talkBtn = nullptr;
    QPushButton *m_hintBtn = nullptr;
    QPushButton *m_exitBtn = nullptr;
    NPCDialogModel m_model;
};

#endif // NPCDIALOG_H
