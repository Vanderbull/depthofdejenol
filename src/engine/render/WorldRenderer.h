#ifndef ENGINE_RENDER_WORLD_RENDERER_H
#define ENGINE_RENDER_WORLD_RENDERER_H

#include "engine/world/WorldFacade.h"

#include <QGraphicsScene>

class WorldRenderer {
public:
    QGraphicsScene *buildScene(const World &world);
};

#endif // ENGINE_RENDER_WORLD_RENDERER_H