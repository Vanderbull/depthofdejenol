QT += core
CONFIG += console c++17
CONFIG -= app_bundle
TEMPLATE = app
TARGET = world_probe

INCLUDEPATH += ../../src ../../src/engine/world ../../src/core
SOURCES += probe.cpp \
    ../../src/engine/world/WorldFacade.cpp \
    ../../src/core/DungeonFloorGenerator.cpp \
    ../../src/core/DungeonThemes.cpp