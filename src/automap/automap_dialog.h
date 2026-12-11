#ifndef AUTOMAP_DIALOG_H
#define AUTOMAP_DIALOG_H

#include <QDialog>
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QKeyEvent>
#include "gameStateManager.h"
#include <QObject>
#include <QSet>
#include <QPair>

// Forward declarations for efficiency
class QPaintEvent; 

// Dungeon map data passed to the automap so it shows the real explored floor
// instead of a bare position dot (v6.2.0 slice 6.2e: automap integration).
struct DungeonMapData {
    QSet<QPair<int, int>> visited;      // explored tiles (fog cleared)
    QPair<int, int> stairsUp{-1, -1};
    QPair<int, int> stairsDown{-1, -1};
    QPair<int, int> exitPos{-1, -1};    // surface exit (stairs up on floor 1)
    QPair<int, int> entrancePos{-1, -1};// surface entrance (stairs down on floor 1)
    QSet<QPair<int, int>> bodies;      // dead-character corpses on this floor
    int level = 1;
};

class MapViewWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MapViewWidget(QWidget *parent = nullptr);

    void setPlayerPosition(int x, int y, int z, const QString& facing, bool visible);

    // v6.2.0 slice 6.2e: show the real dungeon map (explored tiles + stairs +
    // exit/entrance + player). Call with empty data to fall back to the dot.
    void setMapData(const DungeonMapData& data) { m_map = data; update(); }
    bool hasMapData() const { return m_map.level > 0 || !m_map.visited.isEmpty(); }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    DungeonMapData m_map;

    int playerX = 0;
    int playerY = 0;
    int playerZ = 0;
    QString playerFacing = "NORTH";
    bool playerVisible = true;
};

class AutomapDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AutomapDialog(QWidget *parent = nullptr);
    // Public method to be called by keyPressEvent
    void updatePlayerPosition(int x, int y, const QString &facing);
    // v6.2.0 slice 6.2e: forward the real dungeon map to the map widget.
    void setMapData(const DungeonMapData& data) { if (mapDisplay) mapDisplay->setMapData(data); }
    bool hasMapData() const { return mapDisplay && mapDisplay->hasMapData(); }
    // Getters for current position (optional if keyPressEvent uses currentX/Y directly)
    int getCurrentX() const { return currentX; }
    int getCurrentY() const { return currentY; }
    QString getCurrentFacing() const { return currentFacing; }

protected:
    void keyPressEvent(QKeyEvent *event) override; 

private slots:
    void onCloseClicked();
    void onClearMapClicked();
    void onTogglePositionClicked();
    void onShowLegendClicked();

private:
    void setupUI();
    void updatePositionLabel();
    // UI Components
    MapViewWidget *mapDisplay = nullptr;
    QLabel *headerLabel = nullptr;
    QLabel *positionLabel = nullptr;
    QPushButton *positionButton = nullptr;
    QPushButton *clearButton = nullptr;
    QPushButton *legendButton = nullptr;
    QPushButton *closeButton = nullptr;
    // Internal State
    bool isPositionVisible;
    int currentX;
    int currentY;
    int currentZ;
    QString currentFacing;
};

#endif // AUTOMAP_DIALOG_H
