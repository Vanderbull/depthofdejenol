#include "engine/ui/WorldPreviewDialog.h"

#include "engine/render/WorldRenderer.h"

#include <QComboBox>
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

WorldPreviewDialog::WorldPreviewDialog(QWidget *parent, int level,
                                      const QPair<int, int> &playerPosition,
                                      const StairPair &stairs)
    : QDialog(parent), m_level(level), m_playerPosition(playerPosition),
      m_stairs(stairs)
{
    buildUi();
    build();
}

void WorldPreviewDialog::buildUi()
{
    setWindowTitle(tr("World preview"));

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

    auto *levelRow = new QHBoxLayout;
    auto *levelLabel = new QLabel(tr("Floor:"), this);
    auto *levelBox = new QComboBox(this);
    for (int level = 1; level <= DungeonThemes::MAX_DEPTH; ++level)
        levelBox->addItem(QString::number(level), level);
    connect(levelBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int index) {
                m_level = index + 1;
                build();
            });
    levelRow->addWidget(levelLabel);
    levelRow->addWidget(levelBox);
    levelRow->addStretch(1);
    layout->addLayout(levelRow);

    resize(1240, 820);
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
    if (m_playerPosition.first >= 0)
        m_world = generateWorld(30, 40, m_level, m_playerPosition, m_stairs);
    else
        m_world = generateWorld(30, 40, m_level);
    build(m_world);
}

void WorldPreviewDialog::build(const World &world)
{
    m_world = world;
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
        QString("seed %1 | floor %2 — %3 | rooms %4 | player (%5,%6) | "
                "up (%7,%8) down (%9,%10) | %11 city locations: %12")
            .arg(m_world.seed)
            .arg(m_world.level)
            .arg(m_world.theme.name)
            .arg(m_world.roomCount)
            .arg(m_world.playerPosition.first)
            .arg(m_world.playerPosition.second)
            .arg(m_world.stairs.up.first)
            .arg(m_world.stairs.up.second)
            .arg(m_world.stairs.down.first)
            .arg(m_world.stairs.down.second)
            .arg(m_world.cityLocations.size())
            .arg(locations));

    const QString outcome = QStringLiteral("Floor %1 — %2")
                             .arg(m_world.level)
                             .arg(m_world.theme.name);
    m_title->setText(tr("World preview — %1").arg(outcome));
}