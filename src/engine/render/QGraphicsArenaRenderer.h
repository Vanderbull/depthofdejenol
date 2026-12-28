#ifndef ENGINE_RENDER_QGRAPHICS_ARENA_RENDERER_H
#define ENGINE_RENDER_QGRAPHICS_ARENA_RENDERER_H

#include "engine/render/Renderer.h"

class QGraphicsArenaRenderer : public Renderer {
public:
    QGraphicsScene* buildScene(const CombatResult& result,
                              const QList<QVariantMap>& bestiary,
                              const QString& title) override;
};

#endif // ENGINE_RENDER_QGRAPHICS_ARENA_RENDERER_H