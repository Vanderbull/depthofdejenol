#include "QuestChainDialog.h"
#include "ecs/QuestEcs.h"
#include "core/CityDialogSize.h"
#include "src/core/QuestChain.h"
#include "gameStateManager.h"
#include <QtWidgets>
#include <QMessageBox>

QuestChainDialog* QuestChainDialog::s_instance = nullptr;

QuestChainDialog* QuestChainDialog::instance()
{
    if (!s_instance) s_instance = new QuestChainDialog(nullptr);
    return s_instance;
}

void QuestChainDialog::showDialog(QWidget* parent, bool modal)
{
    Q_UNUSED(parent);
    QuestChainDialog* dlg = instance();
    dlg->refreshList();
    dlg->updateDetail();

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

static void ensureParty()
{
    QuestEcs::instance().ensureParty(gameStateManager::instance()->getPartyMembers().size());
}

QuestChainDialog::QuestChainDialog(QWidget *parent) : QDialog(parent) {
    setupUi();
    refreshList();
    updateDetail();
}

QuestChainDialog::~QuestChainDialog() = default;

void QuestChainDialog::setupUi() {
    setWindowTitle(tr("Main Quest"));
    applyCityDialogSize(this);

    auto *mainLayout = new QVBoxLayout(this);

    // Title
    auto *titleLabel = new QLabel(tr("<h2>Main Quest</h2>"));
    titleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(titleLabel);

    // Progress
    m_progressLabel = new QLabel(tr(""));
    m_progressLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(m_progressLabel);

    m_activeLabel = new QLabel;
    m_activeLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(m_activeLabel);

    // Split layout: step list on left, detail on right
    auto *splitLayout = new QHBoxLayout;

    // Step list
    m_stepList = new QListWidget;
    m_stepList->setMaximumWidth(250);
    splitLayout->addWidget(m_stepList);

    // Detail text
    m_detailText = new QTextEdit;
    m_detailText->setReadOnly(true);
    splitLayout->addWidget(m_detailText);

    mainLayout->addLayout(splitLayout);

    // Buttons
    auto *btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    m_exitBtn = new QPushButton(tr("Exit"));
    btnLayout->addWidget(m_exitBtn);
    mainLayout->addLayout(btnLayout);

    connect(m_stepList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current, QListWidgetItem *previous) {
                Q_UNUSED(previous);
                onStepSelected(current);
            });
    connect(m_exitBtn, &QPushButton::clicked, this, &QuestChainDialog::onExitClicked);
}

void QuestChainDialog::refreshList() {
    ensureParty();
    gameStateManager* gsm = gameStateManager::instance();
    const int idx = gsm->getActiveCharacterIndex();
    const auto& members = gsm->getPartyMembers();
    m_activeLabel->setText(tr("Active: %1").arg(idx >= 0 && idx < members.size() ? members.at(idx).name : QString()));

    const int step = QuestEcs::instance().mainStep(idx);
    const bool complete = QuestEcs::instance().isMainComplete(idx);
    const QList<QuestStep> steps = QuestChain::steps();
    m_stepList->clear();
    for (int i = 0; i < steps.size(); ++i) {
        QString status;
        if (complete || i < step) {
            status = "[Done]";
        } else if (i == step) {
            status = "[Active]";
        } else {
            status = "[Locked]";
        }
        m_stepList->addItem(QString("%1 %2").arg(status).arg(steps.at(i).title));
    }

    if (complete) {
        m_progressLabel->setText(tr("Main quest complete"));
    } else {
        m_progressLabel->setText(tr("Step %1 of %2").arg(step + 1).arg(steps.size()));
    }
}

void QuestChainDialog::updateDetail() {
    ensureParty();
    gameStateManager* gsm = gameStateManager::instance();
    const int idx = gsm->getActiveCharacterIndex();
    const int step = QuestEcs::instance().mainStep(idx);
    const bool complete = QuestEcs::instance().isMainComplete(idx);
    const QList<QuestStep> steps = QuestChain::steps();

    if (complete || step >= steps.size()) {
        m_progressLabel->setText(tr("Main quest complete"));
        m_detailText->setHtml(tr("<h3>The Prince of Devils is defeated!</h3>"
                                "<p>You have completed the main quest. The gate is closed forever.</p>"));
        return;
    }
    if (step < 0 || step >= steps.size()) {
        m_progressLabel->setText(tr(""));
        m_detailText->setHtml(tr("<p>No active quest.</p>"));
        return;
    }

    const QuestStep& s = steps.at(step);
    m_progressLabel->setText(tr("Step %1 of %2").arg(step + 1).arg(steps.size()));

    QString html = tr("<h3>%1</h3>").arg(s.title);
    html += tr("<p><b>Objective:</b> %1</p>").arg(QuestChain::objectiveText(s));
    html += tr("<p>%1</p>").arg(s.description);
    html += tr("<hr>");
    html += tr("<p><b>Rewards:</b></p>");
    html += tr("<ul>");
    if (s.rewardGold > 0) html += tr("<li>%1 gold</li>").arg(s.rewardGold);
    if (s.rewardXp > 0) html += tr("<li>%1 XP</li>").arg(s.rewardXp);
    html += tr("</ul>");
    m_detailText->setHtml(html);
}

void QuestChainDialog::onStepSelected(QListWidgetItem *item) {
    Q_UNUSED(item);
    // Detail is already updated in updateDetail()
}

void QuestChainDialog::onExitClicked() {
    accept();
}

void QuestChainDialog::refresh() {
    refreshList();
    updateDetail();
}
