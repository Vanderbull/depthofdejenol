#include "DungeonViewport.h"

#include <QKeyEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QResizeEvent>

#include <algorithm>
#include <cmath>

namespace {
std::vector<std::vector<DungeonViewport::CellType>> makeDefaultMap()
{
    constexpr int n = 21;
    std::vector<std::vector<DungeonViewport::CellType>> map(
        n, std::vector<DungeonViewport::CellType>(n, DungeonViewport::CellType::Wall));

    for (int y = 1; y < n - 1; ++y)
        for (int x = 1; x < n - 1; ++x)
            map[y][x] = DungeonViewport::CellType::Floor;

    // Cross-corridors with doors, plus a couple of down stairs.
    for (int y = 2; y < n - 2; ++y)
        map[y][10] = DungeonViewport::CellType::Wall;
    for (int x = 2; x < n - 2; ++x)
        map[10][x] = DungeonViewport::CellType::Wall;

    map[10][10] = DungeonViewport::CellType::DoorOpen;
    map[10][5] = DungeonViewport::CellType::DoorClosed;
    map[10][15] = DungeonViewport::CellType::DoorOpen;
    map[3][17] = DungeonViewport::CellType::StairsDown;
    map[17][3] = DungeonViewport::CellType::StairsDown;

    // A couple of pillars so the default room is not a single empty hall.
    map[7][7] = DungeonViewport::CellType::Wall;
    map[7][8] = DungeonViewport::CellType::Wall;
    map[8][7] = DungeonViewport::CellType::Wall;

    return map;
}
} // namespace

DungeonViewport::DungeonViewport(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(320, 240);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_map = makeDefaultMap();
    m_px = 10;
    m_py = 11;
    m_dir = Dir::North;
}

void DungeonViewport::setMap(const std::vector<std::vector<CellType>> &map)
{
    if (map.empty() || map.front().empty()) {
        m_map = makeDefaultMap();
        return;
    }
    const int rows = static_cast<int>(map.size());
    const int cols = static_cast<int>(map.front().size());
    bool rectangular = true;
    for (int y = 0; y < rows; ++y) {
        if (static_cast<int>(map[y].size()) != cols) {
            rectangular = false;
            break;
        }
    }
    m_map = rectangular ? map : makeDefaultMap();
}

void DungeonViewport::setPlayer(int x, int y, Dir dir)
{
    if (m_map.empty())
        return;
    m_px = std::clamp(x, 0, static_cast<int>(m_map.front().size()) - 1);
    m_py = std::clamp(y, 0, static_cast<int>(m_map.size()) - 1);
    m_dir = dir;
    update();
}

void DungeonViewport::setFacing(Dir dir)
{
    m_dir = dir;
    update();
}

QPoint DungeonViewport::forwardVec(Dir dir)
{
    switch (dir) {
    case Dir::North: return {0, -1};
    case Dir::East:  return {1, 0};
    case Dir::South: return {0, 1};
    case Dir::West:  return {-1, 0};
    }
    return {0, -1};
}

QPoint DungeonViewport::rightVec(Dir dir)
{
    switch (dir) {
    case Dir::North: return {1, 0};
    case Dir::East:  return {0, 1};
    case Dir::South: return {-1, 0};
    case Dir::West:  return {0, -1};
    }
    return {1, 0};
}

DungeonViewport::CellType DungeonViewport::cellAt(int x, int y) const
{
    if (m_map.empty() || y < 0 || y >= static_cast<int>(m_map.size()))
        return CellType::Wall;
    if (x < 0 || x >= static_cast<int>(m_map[y].size()))
        return CellType::Wall;
    return m_map[y][x];
}

bool DungeonViewport::canEnter(int x, int y) const
{
    const CellType cell = cellAt(x, y);
    return cell != CellType::Wall && cell != CellType::DoorClosed;
}

bool DungeonViewport::moveForward()
{
    const QPoint delta = forwardVec(m_dir);
    if (!canEnter(m_px + delta.x(), m_py + delta.y()))
        return false;
    m_px += delta.x();
    m_py += delta.y();
    emit playerChanged(m_px, m_py, m_dir);
    update();
    return true;
}

bool DungeonViewport::moveBackward()
{
    const QPoint delta = forwardVec(m_dir);
    if (!canEnter(m_px - delta.x(), m_py - delta.y()))
        return false;
    m_px -= delta.x();
    m_py -= delta.y();
    emit playerChanged(m_px, m_py, m_dir);
    update();
    return true;
}

bool DungeonViewport::strafeLeft()
{
    const QPoint delta = rightVec(m_dir);
    if (!canEnter(m_px - delta.x(), m_py - delta.y()))
        return false;
    m_px -= delta.x();
    m_py -= delta.y();
    emit playerChanged(m_px, m_py, m_dir);
    update();
    return true;
}

bool DungeonViewport::strafeRight()
{
    const QPoint delta = rightVec(m_dir);
    if (!canEnter(m_px + delta.x(), m_py + delta.y()))
        return false;
    m_px += delta.x();
    m_py += delta.y();
    emit playerChanged(m_px, m_py, m_dir);
    update();
    return true;
}

void DungeonViewport::turnLeft()
{
    m_dir = static_cast<Dir>((static_cast<int>(m_dir) + 3) % 4);
    emit playerChanged(m_px, m_py, m_dir);
    update();
}

void DungeonViewport::turnRight()
{
    m_dir = static_cast<Dir>((static_cast<int>(m_dir) + 1) % 4);
    emit playerChanged(m_px, m_py, m_dir);
    update();
}

void DungeonViewport::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_W:
    case Qt::Key_Up:
        if (moveForward()) { event->accept(); return; }
        break;
    case Qt::Key_S:
    case Qt::Key_Down:
        if (moveBackward()) { event->accept(); return; }
        break;
    case Qt::Key_Q:
    case Qt::Key_Left:
        turnLeft();
        event->accept();
        return;
    case Qt::Key_E:
    case Qt::Key_Right:
        turnRight();
        event->accept();
        return;
    case Qt::Key_A:
        if (strafeLeft()) { event->accept(); return; }
        break;
    case Qt::Key_D:
        if (strafeRight()) { event->accept(); return; }
        break;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

void DungeonViewport::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    update();
}

void DungeonViewport::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    drawScene(painter);
}

void DungeonViewport::drawScene(QPainter &painter)
{
    const qreal w = width();
    const qreal h = height();
    if (w <= 0 || h <= 0)
        return;

    const qreal cy = h * 0.5;

    // Ceiling/floor gradients; walls are drawn as ray-cast vertical slices.
    QLinearGradient ceiling(0, 0, 0, cy);
    ceiling.setColorAt(0.0, QColor(16, 14, 12));
    ceiling.setColorAt(0.55, QColor(46, 40, 32));
    ceiling.setColorAt(1.0, QColor(22, 19, 16));
    painter.fillRect(rect(), ceiling);

    QLinearGradient floorGradient(0, cy, 0, h);
    floorGradient.setColorAt(0.0, QColor(42, 36, 29));
    floorGradient.setColorAt(0.45, QColor(62, 52, 41));
    floorGradient.setColorAt(1.0, QColor(24, 20, 17));
    painter.fillRect(rect(), floorGradient);

    painter.setPen(QPen(QColor(255, 235, 200, 45), 1));
    painter.drawLine(QPointF(0, cy), QPointF(w, cy));

    const QPoint fwd = forwardVec(m_dir);
    const QPoint right = rightVec(m_dir);

    // 90-degree horizontal FOV, pinhole projection. The ray parameter is the
    // perpendicular depth, so wall height = focal / depth.
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kFov = kPi / 2.0;
    const double focal = (w * 0.5) / std::tan(kFov * 0.5);
    const double originX = m_px + 0.5;
    const double originY = m_py + 0.5;
    constexpr double kMaxDist = 40.0;
    constexpr double kStep = 0.03;
    constexpr int kSample = 2;

    for (int sx = 0; sx < w; sx += kSample) {
        const double ndc = ((sx + 0.5) / w) * 2.0 - 1.0;
        const double angle = ndc * (kFov * 0.5);
        const double dx = fwd.x() + right.x() * std::tan(angle);
        const double dy = fwd.y() + right.y() * std::tan(angle);

        double dist = 0.0;
        CellType hit = CellType::Floor;
        while (dist < kMaxDist) {
            const double ox = originX + dx * dist;
            const double oy = originY + dy * dist;
            const CellType c = cellAt(static_cast<int>(std::floor(ox)),
                                      static_cast<int>(std::floor(oy)));
            if (c == CellType::Wall || c == CellType::DoorClosed) {
                hit = c;
                break;
            }
            dist += kStep;
        }
        if (hit == CellType::Floor)
            continue;
        const double depth = qMax(0.25, dist);
        const double wallH = focal / depth;
        const QRectF wallRect(sx, cy - wallH * 0.5, kSample + 0.5, wallH);
        const int depthIdx = static_cast<int>(std::clamp(depth, 0.0, 29.0));
        QPainterPath path;
        path.addRect(wallRect);
        drawWall(painter, path, wallRect, depthIdx, false);
        if (hit == CellType::DoorClosed)
            drawDoor(painter, wallRect.adjusted(1, 1, -1, -1), depthIdx);
    }
}

void DungeonViewport::drawWall(QPainter &painter, const QPainterPath &path,
                              const QRectF &bounds, int depth, bool sideWall)
{
    if (bounds.isEmpty() || path.isEmpty())
        return;

    // Keep walls readable at the distances where the generated dungeon puts
    // its room boundaries (often 4-8 cells away). The old steep fade made the
    // whole room collapse into the floor gradient.
    const double shade = qMax(0.85, 1.0 - depth * 0.06);
    QColor base = sideWall ? QColor(78, 69, 57) : QColor(108, 95, 76);
    base = QColor(qRound(base.red() * shade),
                  qRound(base.green() * shade),
                  qRound(base.blue() * shade));

    QLinearGradient grad(bounds.topLeft(), bounds.bottomLeft());
    grad.setColorAt(0.0, base.lighter(118));
    grad.setColorAt(0.45, base);
    grad.setColorAt(1.0, base.darker(128));

    painter.save();
    painter.setClipPath(path);
    painter.fillPath(path, base);

    // A translucent vertical shade keeps the brickwork readable while still
    // giving the wall distance/height shading. The opaque gradient pass was
    // invisible over the solid base; this overlay is drawn after it.
    QLinearGradient shadeGrad(bounds.topLeft(), bounds.bottomLeft());
    shadeGrad.setColorAt(0.0, QColor(255, 255, 255, 26));
    shadeGrad.setColorAt(0.45, QColor(0, 0, 0, 0));
    shadeGrad.setColorAt(1.0, QColor(0, 0, 0, 70));
    painter.fillPath(path, shadeGrad);

    QPen mortar(QColor(0, 0, 0, 80), 1);
    painter.setPen(mortar);
    for (int i = 1; i <= 4; ++i) {
        const double y = bounds.top() + bounds.height() * i / 5.0;
        painter.drawLine(QPointF(bounds.left(), y), QPointF(bounds.right(), y));
    }
    for (int i = 0; i < 7; ++i) {
        const double x = bounds.left() + bounds.width() * (i + 0.5) / 7.0;
        painter.drawLine(QPointF(x, bounds.top()), QPointF(x, bounds.bottom()));
    }

    // Inner-edge bevel so corners read against the corridor.
    painter.setPen(QPen(base.lighter(145), 1));
    if (sideWall)
        painter.drawLine(QPointF(bounds.left(), bounds.top()),
                        QPointF(bounds.left(), bounds.bottom()));
    else
        painter.drawLine(QPointF(bounds.left(), bounds.top()),
                        QPointF(bounds.left(), bounds.bottom()));
    painter.restore();

    painter.setPen(QPen(QColor(0, 0, 0, 190), 1));
    painter.drawPath(path);

}

void DungeonViewport::drawDoor(QPainter &painter, const QRectF &rect, int depth)
{
    if (rect.isEmpty())
        return;

    painter.fillRect(rect, QColor(16, 13, 11));

    QRectF frame = rect.adjusted(2, 2, -2, -2);
    painter.setPen(QPen(QColor(42, 34, 26), 3));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(frame);

    // Recessed plank opening.
    QRectF opening = frame.adjusted(6, 8, -6, -8);
    painter.fillRect(opening, QColor(28, 22, 18));

    // Crossbars.
    painter.setPen(QPen(QColor(92, 68, 44), 3));
    painter.drawLine(opening.topLeft(), opening.bottomLeft());
    painter.drawLine(opening.topRight(), opening.bottomRight());
    painter.drawLine(opening.topLeft(), opening.topRight());
    painter.drawLine(QPointF(opening.center().x(), opening.top()),
                    QPointF(opening.center().x(), opening.bottom()));

    // Handle.
    painter.setPen(QPen(QColor(20, 16, 12), 1));
    painter.setBrush(QColor(220, 184, 92));
    painter.drawEllipse(QPointF(opening.center().x() + opening.width() * 0.22,
                               opening.center().y()),
                        4.0, 4.0);

    QColor tinted = QColor(18, 15, 12);
    tinted.setAlphaF(qBound(0.0, 1.0 - depth * 0.12, 1.0));
    painter.setPen(QPen(tinted, 1));
}
