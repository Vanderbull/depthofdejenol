#ifndef DUNGEON_VIEWPORT_H
#define DUNGEON_VIEWPORT_H

#include <QWidget>
#include <QPoint>
#include <QRectF>

#include <vector>

class QPainter;
class QPainterPath;

// Self-contained first-person, grid-snapped corridor renderer. The widget owns
// its map/player so it can be used standalone; DungeonDialog feeds it the live
// floor and keeps its own game state authoritative.
class DungeonViewport : public QWidget
{
    Q_OBJECT

public:
    enum class CellType {
        Floor,
        Wall,
        DoorClosed,
        DoorOpen,
        StairsDown
    };

    enum class Dir {
        North = 0,
        East = 1,
        South = 2,
        West = 3
    };

    explicit DungeonViewport(QWidget *parent = nullptr);

    void setMap(const std::vector<std::vector<CellType>> &map);
    void setPlayer(int x, int y, Dir dir);
    void setFacing(Dir dir);

    int px() const { return m_px; }
    int py() const { return m_py; }
    Dir facing() const { return m_dir; }

    bool moveForward();
    bool moveBackward();
    bool strafeLeft();
    bool strafeRight();
    void turnLeft();
    void turnRight();

signals:
    void playerChanged(int x, int y, Dir dir);

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    static QPoint forwardVec(Dir dir);
    static QPoint rightVec(Dir dir);

    CellType cellAt(int x, int y) const;
    bool canEnter(int x, int y) const;

    void drawScene(QPainter &painter);
    void drawWall(QPainter &painter, const QPainterPath &path,
                  const QRectF &bounds, int depth, bool sideWall);
    void drawDoor(QPainter &painter, const QRectF &rect, int depth);

    std::vector<std::vector<CellType>> m_map;
    int m_px = 1;
    int m_py = 1;
    Dir m_dir = Dir::North;
};

#endif // DUNGEON_VIEWPORT_H
