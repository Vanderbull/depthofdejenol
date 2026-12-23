#ifndef GAMEOVERDIALOG_H
#define GAMEOVERDIALOG_H

#include <QDialog>
#include <QPushButton>

class GameOverDialog : public QDialog
{
    Q_OBJECT
public:
    enum Outcome { ReturnToMainMenu, ReturnToTownRescue };

    explicit GameOverDialog(bool solo, int floorLevel, int partySize, QWidget *parent = nullptr);

    Outcome outcome() const { return m_outcome; }

private:
    Outcome m_outcome = ReturnToMainMenu;
    QPushButton *m_mainMenuBtn = nullptr;
    QPushButton *m_rescueBtn = nullptr; // null when solo (no rescue possible)
};

#endif // GAMEOVERDIALOG_H