#ifndef TAVERNDIALOG_H
#define TAVERNDIALOG_H

#include <QDialog>
#include <QString>
#include <QList>
#include <QObject>

class QLabel;
class CityHeader;
class QPushButton;
class QTextEdit;

// Tavern/Inn: rest to restore HP/mana, cure status effects.
class TavernDialog : public QDialog {
    Q_OBJECT

public:
    explicit TavernDialog(QWidget *parent = nullptr);
    ~TavernDialog() override;

    // GoldSinks-backed cure pricing, shared with the self-tests. cureCost sums
    // the poison/blindness cures; rest is free.
    static int cureCost(bool poison, bool blindness);

public:
    void onRestClicked();
    void onCureClicked();
    void onExitClicked();
    void onRecruitClicked();

    QTextEdit *m_log = nullptr;

private:
    void setupUi();
    void refreshStatus();

    CityHeader *m_cityHeader = nullptr;
    QLabel *m_partyLabel = nullptr;
    QPushButton *m_restBtn = nullptr;
    QPushButton *m_cureBtn = nullptr;
    QPushButton *m_exitBtn = nullptr;
    QPushButton *m_recruitBtn = nullptr;
};

#endif // TAVERNDIALOG_H