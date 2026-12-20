#ifndef GUILDSDIALOG_H
#define GUILDSDIALOG_H

#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
//#include <QGroupBox>
#include <QMessageBox>

#include "gameStateManager.h"
#include "GuildQuestData.h"
#include <QObject>

class GuildsDialog : public QDialog
{
    Q_OBJECT

public:
    GuildsDialog(QWidget *parent = nullptr);
    ~GuildsDialog();
private slots:
    // Slots for Left Side Buttons
    void on_makeLevelButton_clicked();
    void on_reAcquaintButton_clicked();
    void on_visitLibraryButton_clicked();
    void on_guildLibraryButton_clicked(); // Persistent guild encyclopedia (Section 4)
    // Slots for Right Side Buttons
    void on_expInfoButton_clicked();
    void on_readGuildLogButton_clicked();
    void on_visitButton_clicked();
    void on_exitButton_clicked();
    void on_guildsListWidget_itemSelectionChanged();
    // 6.2f: guild rank/benefits + quests.
    void on_acceptQuestButton_clicked();
    void on_completeQuestButton_clicked();
    void on_questsListWidget_itemSelectionChanged();
    void updateRankAndBenefits();
    void updateQuestsList();
private:
    // Widgets for the left side
    QLabel *welcomeLabel;
    QLabel *guildMasterLabel;
    QLineEdit *guildMasterLineEdit;
    QLabel *statsRequiredLabel;
    QLabel *statsLabel;
    QLabel *tooLowLabel;
    QPushButton *makeLevelButton;
    QPushButton *reAcquaintButton;
    QPushButton *visitLibraryButton;
    QPushButton *guildLibraryButton; // Persistent guild encyclopedia (Section 4)
    // Widgets for the right side
    QLabel *guildsLabel;
    QListWidget *guildsListWidget;
    QPushButton *expInfoButton;
    QPushButton *readGuildLogButton;
    QPushButton *visitButton;
    QPushButton *exitButton;
    // 6.2f: rank/benefits + quests widgets.
    QLabel *rankLabel;
    QLabel *benefitsLabel;
    QListWidget *questsListWidget;
    QPushButton *acceptQuestButton;
    QPushButton *completeQuestButton;
    QLabel *questStatusLabel;
    void setupConnections(); // Utility function to connect signals and slots
    void setInitialGuildSelection(); // Function to set the selected guild based on GameState
    bool hasPassedVisitCheck = false; // Tracks if the player can re-acquaint
};

#endif // GUILDSDIALOG_H