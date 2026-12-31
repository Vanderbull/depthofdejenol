#ifndef QUESTCHAINDIALOG_H
#define QUESTCHAINDIALOG_H

#include <QDialog>
#include <QString>
#include <QList>
#include <QObject>

class QListWidget;
class QListWidgetItem;
class QTextEdit;
class QLabel;
class QPushButton;

// QuestChainDialog: displays the main quest chain to the player.
// Shows the current objective, progress, and rewards for each step.
class QuestChainDialog : public QDialog {
    Q_OBJECT

public:
    explicit QuestChainDialog(QWidget *parent = nullptr);
    ~QuestChainDialog() override;

    // Single shared main-quest window: city and dungeon both open this one
    // dialog instead of creating separate instances.
    static QuestChainDialog* instance();
    static void showDialog(QWidget* parent, bool modal);

private slots:
    void onStepSelected(QListWidgetItem *item);
    void onExitClicked();

public:
    void refresh();

private:
    void setupUi();
    void refreshList();
    void updateDetail();

    QListWidget *m_stepList = nullptr;
    QTextEdit *m_detailText = nullptr;
    QLabel *m_progressLabel = nullptr;
    QLabel *m_activeLabel = nullptr;
    QPushButton *m_exitBtn = nullptr;

    static QuestChainDialog* s_instance;
};

#endif // QUESTCHAINDIALOG_H
