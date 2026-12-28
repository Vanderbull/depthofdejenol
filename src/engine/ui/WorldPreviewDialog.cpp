#include "engine/ui/WorldPreviewDialog.h"

#include "engine/render/WorldRenderer.h"

#include <QGraphicsScene>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QRandomGenerator>
#include <QStringList>
#include <QTextEdit>
#include <QVBoxLayout>

#include <cstdint>
#include <limits>

WorldPreviewDialog::WorldPreviewDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(tr("World Preview"));

    auto *layout = new QVBoxLayout(this);
    m_title = new QLabel(tr("World preview"), this);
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
    auto *regenerate = new QPushButton(tr("Regenerate"), this);
    auto *close = new QPushButton(tr("Close"), this);
    connect(regenerate, &QPushButton::clicked, this, &WorldPreviewDialog::regenerate);
    connect(close, &QPushButton::clicked, this, &QDialog::reject);
    buttons->addWidget(regenerate);
    buttons->addStretch(1);
    buttons->addWidget(close);
    layout->addLayout(buttons);

    resize(1240, 820);
    build();
}

WorldPreviewDialog::~WorldPreviewDialog() { delete m_scene; }

void WorldPreviewDialog::regenerate()
{
    m_seed = QRandomGenerator::system()->bounded(
        1u, std::numeric_limits<std::uint32_t>::max());
    build();
}

void WorldPreviewDialog::build()
{
    m_world = generateWorld(m_seed);

    WorldRenderer renderer;
    QGraphicsScene *scene = renderer.buildScene(m_world);

    delete m_scene;
    m_scene = scene;
    m_view->setScene(m_scene);

    const QString locations = [this]() {
        QStringList names;
        for (const auto location : m_world.cityLocations)
            names.append(cityLocationName(location));
        return names.join(QStringLiteral(", "));
    }();
    m_log->setPlainText(
        QString("seed %1 | floor 1 — %2 | rooms %3 | start (%4,%5) | "
                "up (%6,%7) down (%8,%9) | %10 city locations: %11")
            .arg(m_world.seed)
            .arg(m_world.theme.name)
            .arg(m_world.roomCount)
            .arg(m_world.floor.playerStart.first)
            .arg(m_world.floor.playerStart.second)
            .arg(m_world.stairs.up.first)
            .arg(m_world.stairs.up.second)
            .arg(m_world.stairs.down.first)
            .arg(m_world.stairs.down.second)
            .arg(m_world.cityLocations.size())
            .arg(locations));

    const QString outcome = QStringLiteral("Floor 1 — %1").arg(m_world.theme.name);
    m_title->setText(tr("World preview — %1").arg(outcome));
}