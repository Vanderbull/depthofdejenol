#include "engine/world/WorldFacade.h"
#include "engine/render/WorldRenderer.h"

#include <QApplication>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QPainter>
#include <QPixmap>
#include <QStringList>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QWidget>

#include <cstdint>
#include <memory>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    const std::uint32_t seed = 0x51ed1u;
    const World world = generateWorld(seed);
    WorldRenderer renderer;
    auto scene = std::unique_ptr<QGraphicsScene>(renderer.buildScene(world));

    QStringList locations;
    for (const auto location : world.cityLocations)
        locations.append(cityLocationName(location));

    QGraphicsView view;
    view.setScene(scene.get());
    view.setWindowTitle(QStringLiteral("World preview"));

    QTextEdit log;
    log.setReadOnly(true);
    log.setMaximumHeight(160);
    log.setPlainText(QStringLiteral("seed %1 | floor 1 — %2 | rooms %3 | "
                                  "start (%4,%5) | up (%6,%7) down (%8,%9) | "
                                  "%10 city locations: %11")
                         .arg(world.seed)
                         .arg(world.theme.name)
                         .arg(world.roomCount)
                         .arg(world.floor.playerStart.first)
                         .arg(world.floor.playerStart.second)
                         .arg(world.stairs.up.first)
                         .arg(world.stairs.up.second)
                         .arg(world.stairs.down.first)
                         .arg(world.stairs.down.second)
                         .arg(world.cityLocations.size())
                         .arg(locations.join(QStringLiteral(", "))));

    auto *central = new QWidget;
    auto *layout = new QVBoxLayout(central);
    layout->addWidget(&view, 1);
    layout->addWidget(&log);
    central->setLayout(layout);
    central->resize(1240, 820);

    const QString savePath = qEnvironmentVariableIsSet("WORLD_SAVE")
        ? qEnvironmentVariable("WORLD_SAVE")
        : QString();
    QString argSave;
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLatin1(argv[i]);
        if (arg == "--save" && i + 1 < argc)
            argSave = QString::fromLatin1(argv[++i]);
    }
    const QString path = !argSave.isEmpty() ? argSave : savePath;

    if (!path.isEmpty()) {
        QPixmap pixmap(1200, 800);
        pixmap.fill(QColor("#0b0e12"));
        QPainter painter(&pixmap);
        scene->render(&painter);
        painter.end();
        if (!pixmap.save(path))
            return 2;
        qInfo().noquote() << "world_preview: wrote" << path << pixmap.size();
        return 0;
    }

    central->show();
    return app.exec();
}