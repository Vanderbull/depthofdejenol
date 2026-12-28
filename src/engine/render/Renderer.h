#ifndef ENGINE_RENDER_RENDERER_H
#define ENGINE_RENDER_RENDERER_H

#include <QGraphicsScene>
#include <QList>
#include <QString>
#include <QVariantMap>

struct CombatResult;

// Renderer seam for the engine view. The QGraphics adapter lives in
// QGraphicsArenaRenderer.cpp; the preview tool owns the scene and any UI.
class Renderer {
public:
    virtual ~Renderer() = default;

    // Build a read-only view of a CombatResult. The returned scene is owned by
    // the caller; the renderer does not parent it.
    virtual QGraphicsScene* buildScene(const CombatResult& result,
                                      const QList<QVariantMap>& bestiary,
                                      const QString& title) = 0;
};

#endif // ENGINE_RENDER_RENDERER_H