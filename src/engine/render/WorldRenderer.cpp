#include "engine/render/WorldRenderer.h"

#include <QBrush>
#include <QGraphicsItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QPen>
#include <QString>
#include <QStyleOptionGraphicsItem>

#include <algorithm>
#include <cmath>

namespace {

class TextItem : public QGraphicsItem {
public:
    TextItem(const QString &text, const QFont &font, const QColor &color)
        : m_text(text), m_font(font), m_color(color) {}

    QRectF boundingRect() const override
    {
        QFontMetricsF fm(m_font);
        return QRectF(0, 0, fm.horizontalAdvance(m_text), fm.height());
    }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *,
               QWidget *) override
    {
        painter->setFont(m_font);
        painter->setPen(m_color);
        painter->drawText(QRectF(0, 0, boundingRect().width(), boundingRect().height()),
                         Qt::AlignLeft | Qt::AlignTop, m_text);
    }

private:
    QString m_text;
    QFont m_font;
    QColor m_color;
};

QGraphicsItem *addText(QGraphicsScene *scene, const QString &text, const QFont &font,
                      const QColor &color, double x, double y)
{
    auto *item = new TextItem(text, font, color);
    item->setPos(x, y);
    scene->addItem(item);
    return item;
}

} // namespace

QGraphicsScene *WorldRenderer::buildScene(const World &world)
{
    auto *scene = new QGraphicsScene(0, 0, 1200, 800);
    scene->setBackgroundBrush(QBrush(QColor("#0b0e12")));

    const QFont titleFont(QStringLiteral("Monospace"), 16, QFont::Bold);
    const QFont labelFont(QStringLiteral("Monospace"), 11);
    const QFont smallFont(QStringLiteral("Monospace"), 9);

    addText(scene, QStringLiteral("World preview — dungeon floor + city"), titleFont,
            QColor("#e8ecf1"), 24, 18);

    const int panelW = 760;
    const int panelH = 640;
    const int px = 24;
    const int py = 72;
    const int tile = std::max(1, std::min(panelW / world.mapSize,
                                         panelH / world.mapSize));
    const int gridW = tile * world.mapSize;
    const int gridH = tile * world.mapSize;

    for (int y = 0; y < world.mapSize; ++y) {
        for (int x = 0; x < world.mapSize; ++x) {
            const QPair<int, int> p{x, y};
            QColor color("#1a1f26");
            if (world.floor.walkable.contains(p)) {
                color = world.floor.roomTiles.contains(p)
                            ? QColor("#2b3440")
                            : QColor("#3a4450");
            }
            auto *tileItem = scene->addRect(px + x * tile, py + y * tile, tile, tile,
                                           QPen(QColor("#0b0e12")), QBrush(color));
            Q_UNUSED(tileItem);
        }
    }

    auto *start = scene->addRect(px + world.floor.playerStart.first * tile + tile * 0.25,
                                py + world.floor.playerStart.second * tile + tile * 0.25,
                                tile * 0.5, tile * 0.5, QPen(), QBrush(QColor("#d8b45a")));
    Q_UNUSED(start);

    const auto drawStair = [&](QPair<int, int> stair, const QColor &color) {
        if (stair.first < 0 || stair.second < 0 || stair.first >= world.mapSize ||
            stair.second >= world.mapSize)
            return;
        scene->addRect(px + stair.first * tile + tile * 0.15,
                       py + stair.second * tile + tile * 0.15,
                       tile * 0.7, tile * 0.7, QPen(), QBrush(color));
    };
    drawStair(world.stairs.up, QColor("#6ab0e3"));
    drawStair(world.stairs.down, QColor("#e39a6a"));

    addText(scene, QStringLiteral("Floor 1 — %1").arg(world.theme.name),
            QFont(labelFont.family(), 14, QFont::Bold), QColor("#e8ecf1"), px, py - 24);
    addText(scene, world.theme.description, smallFont, QColor("#9aa6b2"), px, py + gridH + 8);

    const int cityX = px + gridW + 36;
    const int cityW = 1200 - cityX - 24;
    scene->addRect(cityX, py, cityW, panelH, QPen(QColor("#2b333c")),
                   QBrush(QColor("#11151b")));

    addText(scene, QStringLiteral("City — %1 locations").arg(world.cityLocations.size()),
            QFont(labelFont.family(), 13, QFont::Bold), QColor("#e8ecf1"),
            cityX + 12, py + 12);

    int y = py + 44;
    for (const auto location : world.cityLocations) {
        addText(scene, cityLocationName(location), labelFont, QColor("#c9d1da"),
                cityX + 24, y);
        y += 26;
    }

    addText(scene, QStringLiteral("seed %1  |  map %2x%3  |  %4 rooms")
                 .arg(world.seed)
                 .arg(world.mapSize)
                 .arg(world.mapSize)
                 .arg(world.roomCount),
            smallFont, QColor("#6f7b88"), px, py + gridH + 30);

    return scene;
}