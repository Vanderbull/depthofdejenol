#ifndef QUESTDIALOG_H
#define QUESTDIALOG_H

#include <QDialog>
#include <QTabWidget>

class QuestBoardDialog;
class QuestChainDialog;
class QPushButton;

// Single quest window for the city: board and main-quest tabs. Both city
// quest buttons and the dungeon quest button open this one dialog.
class QuestDialog : public QDialog {
    Q_OBJECT

public:
    enum Tab { Board, Main };

    explicit QuestDialog(QWidget *parent = nullptr);
    ~QuestDialog() override;

    static QuestDialog* instance();
    static void showDialog(QWidget* parent, bool modal, Tab startTab = Board);

private slots:
    void onExitClicked();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void setupUi();

    QTabWidget *m_tabs = nullptr;
    QuestBoardDialog *m_board = nullptr;
    QuestChainDialog *m_main = nullptr;
    QPushButton *m_exitBtn = nullptr;
    QWidget *m_owner = nullptr;

    static QuestDialog* s_instance;
};

#endif // QUESTDIALOG_H