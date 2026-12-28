QT += widgets
CONFIG += c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = world_render_preview

INCLUDEPATH += ../../../src ../../../src/engine/world ../../../src/engine/render ../../../src/core
SOURCES += main.cpp \
    ../../../src/engine/world/WorldFacade.cpp \
    ../../../src/engine/render/WorldRenderer.cpp \
    ../../../src/core/DungeonFloorGenerator.cpp \
    ../../../src/core/DungeonThemes.cpp