#include "src/ui/DungeonViewport.h"

#include <QApplication>
#include <QImage>
#include <QPainter>
#include <QSet>
#include <QVector>

#include <cstdio>
#include <vector>

namespace {
bool paintsNonBlank(DungeonViewport &viewport, const char *label)
{
    const QSize size = viewport.size();
    if (size.width() <= 0 || size.height() <= 0) {
        std::printf("FAIL %s: widget has no size\n", label);
        return false;
    }

    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    viewport.render(&painter);
    painter.end();

    QSet<QRgb> colors;
    int opaquePixels = 0;
    int minGray = 255;
    int maxGray = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QRgb px = image.pixel(x, y);
            if (qAlpha(px) != 0) {
                ++opaquePixels;
                colors.insert(px);
                const int gray = qGray(px);
                minGray = std::min(minGray, gray);
                maxGray = std::max(maxGray, gray);
            }
        }
    }

    std::printf("  %s: %dx%d opaque=%d colors=%d range=%d..%d\n",
                label, image.width(), image.height(), opaquePixels,
                colors.size(), minGray, maxGray);
    return opaquePixels > 0 && colors.size() >= 24 && maxGray - minGray >= 40;
}
} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);

    DungeonViewport viewport;
    viewport.resize(640, 480);
    viewport.show();
    if (!paintsNonBlank(viewport, "default map")) {
        std::printf("FAIL default map did not paint a non-blank scene\n");
        return 1;
    }

    std::vector<std::vector<DungeonViewport::CellType>> map(
        5, std::vector<DungeonViewport::CellType>(5, DungeonViewport::CellType::Wall));
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x)
            map[y][x] = DungeonViewport::CellType::Floor;
    map[2][2] = DungeonViewport::CellType::DoorClosed;

    viewport.setMap(map);
    viewport.setPlayer(2, 3, DungeonViewport::Dir::North);

    if (viewport.moveForward()) {
        std::printf("FAIL closed door was passable\n");
        return 1;
    }
    if (viewport.moveBackward()) {
        if (viewport.px() != 2 || viewport.py() != 4) {
            std::printf("FAIL backward movement: (%d,%d)\n", viewport.px(), viewport.py());
            return 1;
        }
    } else {
        std::printf("FAIL backward movement blocked\n");
        return 1;
    }

    viewport.turnRight();
    if (viewport.facing() != DungeonViewport::Dir::East) {
        std::printf("FAIL turnRight\n");
        return 1;
    }
    if (!viewport.moveForward()) {
        std::printf("FAIL forward movement after turn\n");
        return 1;
    }
    if (!viewport.strafeLeft()) {
        std::printf("FAIL strafeLeft\n");
        return 1;
    }

    viewport.setPlayer(2, 2, DungeonViewport::Dir::South);
    viewport.turnLeft();
    if (!viewport.moveForward()) {
        std::printf("FAIL forward movement into open floor\n");
        return 1;
    }
    if (!paintsNonBlank(viewport, "custom map")) {
        std::printf("FAIL custom map did not paint a non-blank scene\n");
        return 1;
    }

    std::printf("PASS dungeon viewport renderer/controls\n");
    return 0;
}
