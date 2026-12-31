#include "QuestBoardDialog.h"
#include "ecs/QuestEcs.h"
#include "core/CityDialogSize.h"
#include "gameStateManager.h"
#include "character.h"
#include "src/journal_dialog/JournalDialog.h"
#include <QtWidgets>
#include <QMessageBox>

static int activeCharacterIndex()
{
    auto *gsm = gameStateManager::instance();
    int idx = gsm->getActiveCharacterIndex();
    const int count = gsm->getPartyMembers().size();
    if (idx < 0 || idx >= count) idx = 0;
    return idx;
}

static void ensureParty()
{
    QuestEcs::instance().ensureParty(gameStateManager::instance()->getPartyMembers().size());
}

QList<BoardQuest> QuestBoardDialog::availableQuests() {
    ensureParty();
    QList<BoardQuest> quests;
    static const QStringList boardKeys = {
        QStringLiteral("kill_rats"), QStringLiteral("kill_goblins"),
        QStringLiteral("kill_skeletons"), QStringLiteral("kill_orcs"),
        QStringLiteral("fetch_herb")
    };
    for (const QString& key : boardKeys) {
        const QuestDefinition* d = QuestEcs::instance().definition(key);
        if (!d || d->isMain()) continue;
        BoardQuest q;
        q.id = d->key;
        q.title = d->title;
        q.description = d->description;
        q.giver = d->giver;
        q.targetFloor = d->targetFloor;
        q.targetMonster = d->targetMonster;
        q.killCount = d->killTarget;
        q.rewardGold = d->rewardGold;
        q.rewardXp = d->rewardXp;
        q.isFetch = d->kind == QuestKind::BoardFetch;
        q.fetchItem = d->fetchItem;
        quests.append(q);
    }
    return quests;
}

BoardQuest QuestBoardDialog::questById(const QString& id) {
    for (const BoardQuest& q : availableQuests()) {
        if (q.id == id) return q;
    }
    BoardQuest invalid;
    invalid.id = QString();
    return invalid;
}

bool QuestBoardDialog::acceptQuest(const QString& id) {
    BoardQuest q = questById(id);
    if (q.id.isEmpty()) return false;
    if (!QuestEcs::instance().accept(activeCharacterIndex(), id)) return false;
    JournalDialog::addEntry(QStringLiteral("Quest"),
        QStringLiteral("Accepted quest: %1").arg(q.title));
    return true;
}

bool QuestBoardDialog::isAccepted(const QString& id) {
    return QuestEcs::instance().isAccepted(activeCharacterIndex(), id);
}

QStringList QuestBoardDialog::acceptedQuests() {
    return QuestEcs::instance().accepted(activeCharacterIndex());
}

bool QuestBoardDialog::reportKill(const QString& monsterName, int floor) {
    return QuestEcs::instance().reportKill(activeCharacterIndex(), monsterName, floor);
}

bool QuestBoardDialog::reportFetch(const QString& itemId) {
    return QuestEcs::instance().reportFetch(activeCharacterIndex(), itemId);
}

bool QuestBoardDialog::isComplete(const QString& id) {
    return QuestEcs::instance().isComplete(activeCharacterIndex(), id);
}

bool QuestBoardDialog::turnIn(const QString& id, int& goldOut, int& xpOut) {
    ensureParty();
    goldOut = 0;
    xpOut = 0;

    const int idx = activeCharacterIndex();
    if (!QuestEcs::instance().turnIn(idx, id, goldOut, xpOut)) return false;

    auto *gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();
    if (idx >= 0 && idx < members.size()) {
        gsm->addGold(goldOut, idx);
        members[idx].addExperience(xpOut);
    }

    const BoardQuest q = questById(id);
    JournalDialog::addEntry(QStringLiteral("Quest"),
        QStringLiteral("Completed quest: %1 (+%2 gold, +%3 XP)")
            .arg(q.title).arg(goldOut).arg(xpOut));
    return true;
}

void QuestBoardDialog::reset() {
    QuestEcs::instance().reset();
}

void QuestBoardDialog::refresh() {
    refreshList();
    refreshDetail();
}

int QuestBoardDialog::questKills(const QString& id) {
    return QuestEcs::instance().kills(activeCharacterIndex(), id);
}

bool QuestBoardDialog::questFetched(const QString& id) {
    return QuestEcs::instance().fetched(activeCharacterIndex(), id);
}

// --- UI ---

QuestBoardDialog::QuestBoardDialog(QWidget *parent) : QDialog(parent) {
    setupUi();
    refreshList();
}

QuestBoardDialog::~QuestBoardDialog() = default;

void QuestBoardDialog::setupUi() {
    setWindowTitle(tr("Quest Board"));
    applyCityDialogSize(this);

    auto *mainLayout = new QVBoxLayout(this);

    auto *filterLayout = new QHBoxLayout;
    filterLayout->addWidget(new QLabel(tr("Posted Quests:")));
    m_activeLabel = new QLabel;
    filterLayout->addWidget(m_activeLabel);
    filterLayout->addStretch();
    mainLayout->addLayout(filterLayout);

    m_questList = new QListWidget;
    m_questList->setMaximumWidth(220);
    mainLayout->addWidget(m_questList);

    m_detailText = new QTextEdit;
    m_detailText->setReadOnly(true);
    mainLayout->addWidget(m_detailText);

    m_countLabel = new QLabel;
    mainLayout->addWidget(m_countLabel);

    auto *btnLayout = new QHBoxLayout;
    m_acceptBtn = new QPushButton(tr("Accept Quest"));
    m_turnInBtn = new QPushButton(tr("Turn In"));
    m_turnInBtn->setEnabled(false);
    m_exitBtn = new QPushButton(tr("Exit"));
    btnLayout->addWidget(m_acceptBtn);
    btnLayout->addWidget(m_turnInBtn);
    btnLayout->addStretch();
    btnLayout->addWidget(m_exitBtn);
    mainLayout->addLayout(btnLayout);

    connect(m_questList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current, QListWidgetItem *previous) {
                Q_UNUSED(previous);
                onQuestSelected(current);
            });
    connect(m_acceptBtn, &QPushButton::clicked, this, &QuestBoardDialog::onAcceptClicked);
    connect(m_turnInBtn, &QPushButton::clicked, this, &QuestBoardDialog::onTurnInClicked);
    connect(m_exitBtn, &QPushButton::clicked, this, &QuestBoardDialog::onExitClicked);
}

void QuestBoardDialog::refreshList() {
    ensureParty();
    m_questList->clear();

    const int idx = activeCharacterIndex();
    const auto& members = gameStateManager::instance()->getPartyMembers();
    const QString activeName = (idx >= 0 && idx < members.size()) ? members.at(idx).name : QString();
    m_activeLabel->setText(tr("Active: %1").arg(activeName));

    for (const BoardQuest& q : availableQuests()) {
        QString label = q.title;
        if (isAccepted(q.id)) {
            label += isComplete(q.id) ? tr(" [Done]") : tr(" [Active]");
        }
        new QListWidgetItem(label, m_questList);
    }

    m_countLabel->setText(tr("Accepted: %1").arg(acceptedQuests().size()));

    if (m_questList->count() > 0) {
        m_questList->setCurrentRow(0);
    }
}

void QuestBoardDialog::refreshDetail() {
    QListWidgetItem *item = m_questList->currentItem();
    if (!item) return;

    int row = m_questList->row(item);
    QList<BoardQuest> quests = availableQuests();
    if (row < 0 || row >= quests.size()) return;

    const BoardQuest& q = quests[row];

    QString status;
    if (isComplete(q.id)) {
        status = tr("<b>Status:</b> Complete — return for reward<br>");
    } else if (isAccepted(q.id)) {
        if (q.isFetch) {
            status = tr("<b>Status:</b> Accepted — find the %1<br>").arg(q.fetchItem);
        } else {
            int kills = QuestEcs::instance().kills(activeCharacterIndex(), q.id);
            status = tr("<b>Status:</b> Accepted — %1 / %2 killed<br>")
                .arg(kills).arg(q.killCount);
        }
    } else {
        status = tr("<b>Status:</b> Not accepted<br>");
    }

    m_detailText->setHtml(tr("<b>%1</b><br>"
                              "<i>Posted by: %2</i><br><br>"
                              "%3<br>"
                              "<b>Reward:</b> %4 gold, %5 XP<br>"
                              "%6")
        .arg(q.title)
        .arg(q.giver)
        .arg(q.description)
        .arg(q.rewardGold)
        .arg(q.rewardXp)
        .arg(status));

    // Turn In is only meaningful for a completed, accepted quest.
    m_turnInBtn->setEnabled(isComplete(q.id));
    m_acceptBtn->setEnabled(!isAccepted(q.id));
}

void QuestBoardDialog::onQuestSelected(QListWidgetItem *item) {
    Q_UNUSED(item)
    refreshDetail();
}

void QuestBoardDialog::onAcceptClicked() {
    QListWidgetItem *item = m_questList->currentItem();
    if (!item) return;

    int row = m_questList->row(item);
    QList<BoardQuest> quests = availableQuests();
    if (row < 0 || row >= quests.size()) return;

    const BoardQuest& q = quests[row];

    if (isAccepted(q.id)) {
        QMessageBox::information(this, tr("Quest Board"),
                                 tr("You have already accepted this quest."));
        return;
    }

    acceptQuest(q.id);
    refreshList();
    refreshDetail();
}

void QuestBoardDialog::onTurnInClicked() {
    QListWidgetItem *item = m_questList->currentItem();
    if (!item) return;

    int row = m_questList->row(item);
    QList<BoardQuest> quests = availableQuests();
    if (row < 0 || row >= quests.size()) return;

    const BoardQuest& q = quests[row];

    if (!isComplete(q.id)) {
        QMessageBox::information(this, tr("Quest Board"),
                                 tr("This quest is not complete yet."));
        return;
    }

    int gold = 0, xp = 0;
    if (turnIn(q.id, gold, xp)) {
        QMessageBox::information(this, tr("Quest Board"),
                                 tr("Quest turned in!\nReward: %1 gold, %2 XP.")
                                     .arg(gold).arg(xp));
        refreshList();
        refreshDetail();
    }
}

void QuestBoardDialog::onExitClicked() {
    accept();
}
