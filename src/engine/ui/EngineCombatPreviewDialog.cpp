#include "engine/ui/EngineCombatPreviewDialog.h"

#include "engine/combat/EnginePreview.h"
#include "engine/render/QGraphicsArenaRenderer.h"

#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QTextEdit>
#include <QVBoxLayout>

#include <QString>

EngineCombatPreviewDialog::EngineCombatPreviewDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Engine Combat Preview"));

    auto *layout = new QVBoxLayout(this);
    m_title = new QLabel(tr("Engine combat preview"), this);
    layout->addWidget(m_title);

    m_view = new QGraphicsView(this);
    m_view->setRenderHint(QPainter::Antialiasing);
    m_view->setDragMode(QGraphicsView::NoDrag);
    layout->addWidget(m_view, 1);

    m_log = new QTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setMaximumHeight(200);
    layout->addWidget(m_log);

    auto *buttons = new QHBoxLayout;
    auto *rerun = new QPushButton(tr("Run again"), this);
    auto *close = new QPushButton(tr("Close"), this);
    connect(rerun, &QPushButton::clicked, this, &EngineCombatPreviewDialog::rerun);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    buttons->addWidget(rerun);
    buttons->addStretch(1);
    buttons->addWidget(close);
    layout->addLayout(buttons);

    resize(1240, 820);
    loadAndShow();
}

EngineCombatPreviewDialog::~EngineCombatPreviewDialog()
{
    delete m_scene;
}

void EngineCombatPreviewDialog::rerun()
{
    loadAndShow();
}

void EngineCombatPreviewDialog::loadAndShow()
{
    QList<QVariantMap> bestiary;
    QString error;
    if (!enginepreview::loadBestiary(&bestiary, &error)) {
        m_title->setText(tr("Engine combat preview — %1").arg(error));
        m_log->setPlainText(error);
        return;
    }

    const auto encounter = enginepreview::buildEncounter(bestiary);
    const CombatResult result = enginepreview::runEncounter(encounter);

    QGraphicsArenaRenderer renderer;
    QGraphicsScene *scene = renderer.buildScene(
        result, bestiary,
        tr("Engine combat preview — 2x Goblin + 1x Orc"));

    delete m_scene;
    m_scene = scene;
    m_view->setScene(m_scene);

    m_log->setPlainText(result.log.join(QStringLiteral("\n")));
    const QString outcome = result.victory ? tr("VICTORY")
                           : result.defeat ? tr("DEFEAT")
                           : tr("DRAW");
    m_title->setText(tr("Engine combat preview — %1, %2 rounds")
                         .arg(outcome).arg(result.rounds));
}