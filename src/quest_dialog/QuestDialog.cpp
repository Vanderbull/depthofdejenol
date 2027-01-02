#include "QuestDialog.h"

#include "quest_board/QuestBoardDialog.h"
#include "quest_chain_dialog/QuestChainDialog.h"
#include "core/CityDialogSize.h"
#include "core/CityHeader.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QTabWidget>
#include <QCloseEvent>

QuestDialog* QuestDialog::s_instance = nullptr;

QuestDialog::QuestDialog(QWidget *parent) : QDialog(parent)
{
    setupUi();
}

QuestDialog::~QuestDialog() = default;

QuestDialog* QuestDialog::instance()
{
    if (!s_instance) s_instance = new QuestDialog(nullptr);
    return s_instance;
}

void QuestDialog::showDialog(QWidget* parent, bool modal, Tab startTab)
{
    QuestDialog* dlg = instance();
    dlg->m_owner = parent;
    dlg->m_tabs->setCurrentIndex(startTab == Main ? 1 : 0);
    if (startTab == Main) dlg->m_main->refresh();
    else dlg->m_board->refresh();

    if (dlg->isVisible()) {
        dlg->raise();
        dlg->activateWindow();
        return;
    }

    dlg->setModal(modal);
    if (modal) {
        dlg->exec();
    } else {
        dlg->show();
        dlg->raise();
        dlg->activateWindow();
    }
}

void QuestDialog::setupUi()
{
    setWindowTitle(tr("Quests"));
    applyCityDialogSize(this);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(new CityHeader("Quests", this, true));

    m_tabs = new QTabWidget;
    m_board = new QuestBoardDialog(this);
    m_main = new QuestChainDialog(this);
    m_tabs->addTab(m_board, tr("Quest Board"));
    m_tabs->addTab(m_main, tr("Main Quest"));

    // The embedded dialogs keep their own Exit button; hide it so the combined
    // window has exactly one close path.
    for (QPushButton* b : m_board->findChildren<QPushButton*>()) {
        if (b->text() == tr("Exit")) b->hide();
    }
    for (QPushButton* b : m_main->findChildren<QPushButton*>()) {
        if (b->text() == tr("Exit")) b->hide();
    }

    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int index) {
        if (index == 0) m_board->refresh();
        else m_main->refresh();
    });

    mainLayout->addWidget(m_tabs);

    auto *btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    m_exitBtn = new QPushButton(tr("Exit"));
    btnLayout->addWidget(m_exitBtn);
    mainLayout->addLayout(btnLayout);

    connect(m_exitBtn, &QPushButton::clicked, this, &QuestDialog::onExitClicked);
}

void QuestDialog::onExitClicked()
{
    if (m_owner) {
        m_owner->raise();
        m_owner->activateWindow();
    }
    hide();
}

void QuestDialog::closeEvent(QCloseEvent *event)
{
    // Closing the quest window must never tear down or exit the city.
    if (m_owner) {
        m_owner->raise();
        m_owner->activateWindow();
    }
    hide();
    event->accept();
}