#include "automap_dialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDebug>
#include <QMessageBox>
#include <QPainter> 
#include <QPen>     
#include <QBrush>   
#include <QPixmap> 
#include <QKeyEvent> // REQUIRED for keyPressEvent implementation

MapViewWidget::MapViewWidget(QWidget *parent) : QWidget(parent) {
    // Styling for the map area
    setStyleSheet("background-color: #000000; border: 3px solid #5D4037;");
    setMinimumSize(400, 400); 
}

void MapViewWidget::setPlayerPosition(int x, int y, int z, const QString& facing, bool visible) {
    playerX = x;
    playerY = y;
    playerZ = z;
    playerFacing = facing;
    playerVisible = visible;
    update();
}

void MapViewWidget::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    int width = this->width();
    int height = this->height();
    // 1. Draw Map Placeholder (Boundary)
    QPen borderPen(QColor("#7FFF00"));
    borderPen.setWidth(1);
    painter.setPen(borderPen);
    painter.drawRect(0, 0, width - 1, height - 1);

    // v6.2.0 slice 6.2e: render the real dungeon map (explored tiles + stairs +
    // exit/entrance + player) when the DungeonDialog supplies map data.
    if (hasMapData()) {
        const int MAP_SIZE = 30;
        const int tileW = qMax(1, width / MAP_SIZE);
        const int tileH = qMax(1, height / MAP_SIZE);
        for (int x = 0; x < MAP_SIZE; ++x)
            for (int y = 0; y < MAP_SIZE; ++y) {
                bool explored = m_map.visited.contains(qMakePair(x, y));
                QColor col = explored ? QColor("#3a3a3a") : QColor("#0a0a0a");
                painter.fillRect(x * tileW, y * tileH, tileW, tileH, col);
            }
        auto drawMark = [&](const QPair<int, int>& p, const QColor& c, const QString& ch) {
            if (p.first < 0 || p.second < 0) return;
            painter.setPen(c);
            painter.setBrush(c);
            int px = p.first * tileW + tileW / 2 - 4;
            int py = p.second * tileH + tileH / 2 - 4;
            painter.drawRect(px, py, 8, 8);
            painter.setBrush(Qt::NoBrush);
            painter.drawText(QRect(px - 6, py - 16, 24, 16), Qt::AlignCenter, ch);
        };
        drawMark(m_map.stairsUp, QColor("#4FC3F7"), "U");
        drawMark(m_map.stairsDown, QColor("#FFB74D"), "D");
        drawMark(m_map.exitPos, QColor("#66BB6A"), "EXIT");
        drawMark(m_map.entrancePos, QColor("#FFCA28"), "IN");
        if (playerVisible) {
            int px = qBound(5, playerX * tileW + tileW / 2 - 4, width - 9);
            int py = qBound(5, playerY * tileH + tileH / 2 - 4, height - 9);
            painter.setBrush(QColor("#FF4500"));
            painter.setPen(QPen(QColor("#FFFFFF"), 2));
            painter.drawEllipse(px, py, 8, 8);
        }
        // Dead-character corpses (only on explored tiles, per fog of war).
        static const QPixmap bodyPixmap("resources/images/minimap/body.png");
        if (!m_map.bodies.isEmpty()) {
            if (bodyPixmap.isNull()) {
                painter.setPen(QPen(Qt::black));
                painter.setBrush(QColor(150, 0, 0));
                for (const auto& p : m_map.bodies) {
                    if (p.first < 0 || p.second < 0) continue;
                    if (!m_map.visited.contains(p)) continue;
                    if (p.first >= MAP_SIZE || p.second >= MAP_SIZE) continue;
                    painter.fillRect(QRect(p.first * tileW + 2, p.second * tileH + 2, tileW - 4, tileH - 4), QBrush(QColor(150, 0, 0)));
                }
            } else {
                for (const auto& p : m_map.bodies) {
                    if (p.first < 0 || p.second < 0) continue;
                    if (!m_map.visited.contains(p)) continue;
                    if (p.first >= MAP_SIZE || p.second >= MAP_SIZE) continue;
                    QPixmap scaled = bodyPixmap.scaled(tileW, tileH,
                                Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                    painter.drawPixmap(p.first * tileW, p.second * tileH, scaled);
                }
            }
        }
        return;
    }

    if (!playerVisible) {
        painter.setPen(QColor("#5D4037"));
        painter.setFont(QFont("Consolas", 14));
        painter.drawText(rect(), Qt::AlignCenter, "Map Data (Position Hidden)");
        return;
    }
    // 2. Draw the Player Marker (The Dot) - fallback when no map data.
    const int MAP_MAX_COORD = 100;
    qreal normalizedX = (qreal)playerX / MAP_MAX_COORD;
    qreal normalizedY = (qreal)playerY / MAP_MAX_COORD; 

    int pixelX = qRound(normalizedX * width);
    int pixelY = qRound(height - (normalizedY * height));

    pixelX = qBound(5, pixelX, width - 5);
    pixelY = qBound(5, pixelY, height - 5);
    
    QBrush dotBrush(QColor("#FF4500"));
    painter.setBrush(dotBrush);
    painter.setPen(QPen(QColor("#FFFFFF"), 2));

    const int DOT_SIZE = 8;
    painter.drawEllipse(pixelX - DOT_SIZE / 2, pixelY - DOT_SIZE / 2, DOT_SIZE, DOT_SIZE);
    
    QPointF start(pixelX, pixelY);
    QPointF end = start;
    int indicatorLength = 10;

    if (playerFacing == "NORTH") end.setY(end.y() - indicatorLength);
    else if (playerFacing == "SOUTH") end.setY(end.y() + indicatorLength);
    else if (playerFacing == "EAST") end.setX(end.x() + indicatorLength);
    else if (playerFacing == "WEST") end.setX(end.x() - indicatorLength);

    QPen arrowPen(QColor("#FFFFFF"));
    arrowPen.setWidth(2);
    painter.setPen(arrowPen);
    painter.drawLine(start, end);
}
// --- AutomapDialog Implementation ---

// Constructor
AutomapDialog::AutomapDialog(QWidget *parent) 
    : QDialog(parent), 
      isPositionVisible(true), 
      currentX(52), // Mock X position
      currentY(89), // Mock Y position
      currentZ(3), 
      currentFacing("NORTH")
{
    setWindowTitle("Automap");
    setupUI();
    // Pass initial data to the map widget
    mapDisplay->setPlayerPosition(currentX, currentY, currentZ, currentFacing, isPositionVisible);
    updatePositionLabel();
    // Crucial: Ensure the dialog can receive keyboard focus
    setFocusPolicy(Qt::StrongFocus);
}
/**
 * @brief Public interface to move the player's position on the map and update the view.
 */
void AutomapDialog::updatePlayerPosition(int x, int y, const QString &facing) {
    // 1. Update internal state, clamp coordinates for mock data (0-100)
    currentX = qBound(0, x, 100);
    currentY = qBound(0, y, 100);
    currentFacing = facing.toUpper();

    // 2. Update the UI elements
    updatePositionLabel();
    mapDisplay->setPlayerPosition(currentX, currentY, currentZ, currentFacing, isPositionVisible);
    
    qDebug() << "Map position updated to X:" << currentX << "Y:" << currentY << "Facing:" << currentFacing;
}
/**
 * @brief Handles key presses for map movement.
 */
void AutomapDialog::keyPressEvent(QKeyEvent *event) {
    // v6.2.0 slice 6.2e: with a real map, the player dot follows the dungeon,
    // so arrow-key movement is disabled (only Esc closes).
    if (hasMapData() && event->key() != Qt::Key_Escape) {
        event->accept();
        return;
    }
    int newX = currentX;
    int newY = currentY;
    QString newFacing = currentFacing;
    bool handled = true;

    const int STEP = 2; // Movement step size for testing

    switch (event->key()) {
    case Qt::Key_Up:
        newY += STEP; 
        newFacing = "NORTH";
        break;
    case Qt::Key_Down:
        newY -= STEP; 
        newFacing = "SOUTH";
        break;
    case Qt::Key_Left:
        newX -= STEP; 
        newFacing = "WEST";
        break;
    case Qt::Key_Right:
        newX += STEP; 
        newFacing = "EAST";
        break;
    case Qt::Key_Escape:
        // Allow ESC to close the dialog
        this->accept();
        return; 
    default:
        // Key not handled by this function
        handled = false;
        break;
    }

    if (handled) {
        // Call the function to update the map view
        updatePlayerPosition(newX, newY, newFacing);
        event->accept(); // Consume the event so it doesn't propagate
    } else {
        // For unhandled keys, pass the event to the base class
        QDialog::keyPressEvent(event);
    }
}
/**
 * @brief Sets up the main UI layout for the Automap dialog.
 */
void AutomapDialog::setupUI() {
    setFixedSize(550, 600); 
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    // --- Header ---
    headerLabel = new QLabel("Mordor Automap", this);
    headerLabel->setStyleSheet("font-size: 22px; font-weight: bold; color: #FFD700; padding: 10px; border-bottom: 2px solid #5D4037;");
    headerLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(headerLabel);
    // --- Position/Status Label ---
    positionLabel = new QLabel(this);
    positionLabel->setStyleSheet("color: #7FFF00; font-size: 14px; padding: 8px; background-color: #121212; border: 1px solid #5D4037;");
    positionLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(positionLabel);
    // --- Map Display Area (MapViewWidget) ---
    mapDisplay = new MapViewWidget(this);
    mainLayout->addWidget(mapDisplay);
    // --- Button Layout (omitted for brevity) ---
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    
    QString buttonStyle = "QPushButton { background-color: #3e2723; color: #FFFFFF; border: 2px solid #5D4037; border-radius: 8px; padding: 10px 15px; }"
                          "QPushButton:hover { background-color: #5d4037; }";

    positionButton = new QPushButton("Hide Party Position", this);
    positionButton->setStyleSheet(buttonStyle);
    positionButton->setCursor(Qt::PointingHandCursor);
    buttonLayout->addWidget(positionButton);

    clearButton = new QPushButton("Clear Map", this);
    clearButton->setStyleSheet(buttonStyle);
    clearButton->setCursor(Qt::PointingHandCursor);
    buttonLayout->addWidget(clearButton);
    
    legendButton = new QPushButton("Map Legend", this);
    legendButton->setStyleSheet(buttonStyle);
    legendButton->setCursor(Qt::PointingHandCursor);
    buttonLayout->addWidget(legendButton);

    closeButton = new QPushButton("Exit", this);
    closeButton->setStyleSheet(buttonStyle);
    closeButton->setCursor(Qt::PointingHandCursor);
    buttonLayout->addStretch();
    buttonLayout->addWidget(closeButton); 
    
    mainLayout->addLayout(buttonLayout);
    // Set dialog background style
    setStyleSheet("QDialog { background-color: #000000; }");
    // --- Connections ---
    connect(closeButton, &QPushButton::clicked, this, &AutomapDialog::onCloseClicked);
    connect(clearButton, &QPushButton::clicked, this, &AutomapDialog::onClearMapClicked);
    connect(positionButton, &QPushButton::clicked, this, &AutomapDialog::onTogglePositionClicked);
    connect(legendButton, &QPushButton::clicked, this, &AutomapDialog::onShowLegendClicked);
    
    setLayout(mainLayout);
}
/**
 * @brief Updates the status label with current coordinates and facing direction.
 */
void AutomapDialog::updatePositionLabel() {
    QString visibility = isPositionVisible ? "VISIBLE" : "HIDDEN";
    
    QString text = QString(
        "Party Position | X: <b>%1</b> Y: <b>%2</b> Z: <b>%3</b> | Facing: <b>%4</b> | Marker: <b>%5</b>"
    ).arg(currentX).arg(currentY).arg(currentZ).arg(currentFacing).arg(visibility);
        
    positionLabel->setText(text);
    // Update button text based on visibility state
    if (isPositionVisible) {
        positionButton->setText("Hide Party Position");
    } else {
        positionButton->setText("Show Party Position");
    }
}

void AutomapDialog::onCloseClicked() {
    this->accept(); 
}

void AutomapDialog::onClearMapClicked() {
    QMessageBox::information(this, tr("Clear Map"), 
        tr("The map data has been cleared. You will need to re-explore the current level."));
}

void AutomapDialog::onTogglePositionClicked() {
    isPositionVisible = !isPositionVisible;
    
    mapDisplay->setPlayerPosition(currentX, currentY, currentZ, currentFacing, isPositionVisible);
    
    updatePositionLabel();
}

void AutomapDialog::onShowLegendClicked() {
    QString legend = 
        "<b>Map Legend:</b>\n\n"
        "- <font color='#FF4500'>●</font>: Your Party's Current Location\n"
        "- '#': Solid Wall\n"
        "- ' ': Open Passage\n"
        "- 'D': Door (Locked or Unlocked)\n"
        "- 'T': Trap Location (Observed)\n"
        "\nConsult the Adventurer's Guide for more details on map icons.";

    QMessageBox::information(this, tr("Map Legend"), legend);
}
