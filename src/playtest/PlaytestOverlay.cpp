#include "PlaytestOverlay.h"
#include "quest_board/QuestBoardDialog.h"
#include "core/gameStateManager.h"
#include <QLabel>
#include <QTimer>
#include <QGuiApplication>
#include <QScreen>
#include <QVBoxLayout>

PlaytestOverlay::PlaytestOverlay(QWidget *parent) : QWidget(parent) {
    setWindowTitle(tr("Playtest Overlay"));
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);

    m_label = new QLabel(this);
    m_label->setWordWrap(true);
    m_label->setStyleSheet(
        "color: #e8e8e8; background: rgba(15,15,15,215); border: 1px solid #555;"
        " border-radius: 6px; padding: 8px; font-size: 12px;");
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->addWidget(m_label);
    resize(300, 220);

    auto *timer = new QTimer(this);
    timer->setInterval(1000);
    connect(timer, &QTimer::timeout, this, &PlaytestOverlay::refresh);
    refresh();
    timer->start();

    if (QScreen *s = QGuiApplication::primaryScreen())
        move(s->availableGeometry().width() - width() - 20, 20);
}

void PlaytestOverlay::refresh() {
    if (!m_label) return;
    auto *gsm = gameStateManager::instance();
    QString html = QString("<b>Playtest</b> &nbsp;gold: %1<br>").arg(gsm->getPartyGold());
    const auto acc = QuestBoardDialog::acceptedQuests();
    html += QString("Accepted: %1<br>").arg(acc.size());
    for (const QString &id : acc) {
        const BoardQuest q = QuestBoardDialog::questById(id);
        if (q.id.isEmpty()) continue;
        if (q.isFetch)
            html += QString("%1: fetch %2 %3<br>").arg(q.id, q.fetchItem, QuestBoardDialog::questFetched(id) ? "&#10003;" : "...");
        else
            html += QString("%1: kills %2/%3 %4<br>").arg(q.id).arg(QuestBoardDialog::questKills(id)).arg(q.killCount).arg(QuestBoardDialog::isComplete(id) ? "&#10003;" : "");
    }
    m_label->setText(html);
}

PlaytestOverlay *PlaytestOverlay::s_instance = nullptr;

bool PlaytestOverlay::toggle() {
    if (!s_instance) s_instance = new PlaytestOverlay(nullptr);
    if (s_instance->isVisible()) s_instance->hide();
    else s_instance->show();
    return s_instance->isVisible();
}