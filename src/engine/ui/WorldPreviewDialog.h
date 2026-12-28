#ifndef ENGINE_UI_WORLD_PREVIEW_DIALOG_H
#define ENGINE_UI_WORLD_PREVIEW_DIALOG_H

#include "engine/world/WorldFacade.h"

#include <QDialog>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QList>
#include <QTextEdit>
#include <QWidget>

class QLabel;

// Debug/playtest view of the world facade: a generated dungeon floor + stairs
// + city locations, rendered as a QGraphicsScene. Existing dungeon/city UI
// remains authoritative.
class WorldPreviewDialog : public QDialog {
    Q_OBJECT
public:
    explicit WorldPreviewDialog(const World &world, QWidget *parent = nullptr)
        : QDialog(parent), m_world(world)
    {
        buildUi();
        build(m_world);
    }
    explicit WorldPreviewDialog(QWidget *parent = nullptr,
                               int level = 1,
                               const QPair<int, int> &playerPosition = {-1, -1},
                               const StairPair &stairs =
                                   {QPair<int, int>{-1, -1}, QPair<int, int>{-1, -1}});
    ~WorldPreviewDialog() override;

private slots:
    void regenerate();

private:
    void buildUi();
    void build();
    void build(const World &world);

    QGraphicsView *m_view = nullptr;
    QTextEdit *m_log = nullptr;
    QLabel *m_title = nullptr;
    QGraphicsScene *m_scene = nullptr;
    World m_world;
    int m_level = 1;
    QPair<int, int> m_playerPosition{-1, -1};
    StairPair m_stairs{QPair<int, int>{-1, -1}, QPair<int, int>{-1, -1}};
    std::uint32_t m_seed = 0x51ed1u;
};

#endif // ENGINE_UI_WORLD_PREVIEW_DIALOG_H