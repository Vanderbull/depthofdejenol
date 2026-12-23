#include "GameOverDialog.h"
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QString>

GameOverDialog::GameOverDialog(bool solo, int floorLevel, int partySize, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Game Over");
    setMinimumWidth(440);

    auto *title = new QLabel("GAME OVER");
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22pt; font-weight: bold; color: #ff5b5b; padding: 4px;");

    QString msg = QStringLiteral("Your party has been wiped out on floor %1.").arg(floorLevel);
    if (solo)
        msg += QStringLiteral("\n\nYour last character has fallen. A new party must be created to continue.");
    else
        msg += QStringLiteral("\n\nAll %1 party members are down.").arg(partySize);

    auto *body = new QLabel(msg);
    body->setAlignment(Qt::AlignCenter);
    body->setWordWrap(true);
    body->setStyleSheet("font-size: 12pt; color: #e0e0e0; padding: 8px;");

    m_mainMenuBtn = new QPushButton("Return to Main Menu");
    m_mainMenuBtn->setDefault(true);
    connect(m_mainMenuBtn, &QPushButton::clicked, this, [this] { m_outcome = ReturnToMainMenu; accept(); });

    m_rescueBtn = nullptr;
    if (!solo) {
        m_rescueBtn = new QPushButton("Return to Town (Rescue Party)");
        connect(m_rescueBtn, &QPushButton::clicked, this, [this] { m_outcome = ReturnToTownRescue; accept(); });
        m_rescueBtn->setStyleSheet(
            "background-color: #3a3a40; color: #e0e0e0; border: 1px solid #2a2a30;"
            " border-radius: 4px; padding: 8px 16px; font-size: 12pt;");
    }

    auto *buttons = new QHBoxLayout();
    buttons->addStretch();
    buttons->addWidget(m_mainMenuBtn);
    if (m_rescueBtn) buttons->addWidget(m_rescueBtn);
    buttons->addStretch();

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->addWidget(title);
    layout->addWidget(body);
    layout->addLayout(buttons);

    // Dark theme matching the game's palette.
    setStyleSheet(
        "QDialog { background-color: #1a1a1a; }"
        "QPushButton { background-color: #4a86c8; color: #ffffff; border: 1px solid #3c3c42;"
        "  border-radius: 4px; padding: 8px 16px; font-size: 12pt; font-weight: bold; }"
        "QPushButton:hover { background-color: #3b6ea5; }");
}