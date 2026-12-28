QT += core gui widgets
CONFIG += c++20
CONFIG += debug
CONFIG -= release

TARGET = render_preview

INCLUDEPATH += $$PWD/stub \
    $$PWD/../.. \
    $$PWD/../../src \
    $$PWD/../../src/combat \
    $$PWD/../../src/engine/core \
    $$PWD/../../src/engine/content \
    $$PWD/../../src/engine/combat \
    $$PWD/../../src/engine/render

SOURCES += main.cpp \
    $$PWD/stub/stub_soundeffects.cpp \
    ../../src/engine/core/Rng.cpp \
    ../../src/engine/core/TurnScheduler.cpp \
    ../../src/engine/content/ContentRegistry.cpp \
    ../../src/engine/combat/CombatEngine.cpp \
    ../../src/engine/combat/EnginePreview.cpp \
    ../../src/engine/render/QGraphicsArenaRenderer.cpp \
    ../../src/combat/CombatState.cpp \
    ../../src/combat/TurnEngine.cpp \
    ../../src/combat/CombatActions.cpp \
    ../../src/combat/EncounterBuilder.cpp \
    ../../src/core/MonsterBalance.cpp \
    ../../src/core/Endgame.cpp \
    ../../src/core/Art.cpp \
    ../../src/skill/SkillDatabase.cpp \
    ../../src/combat/StatusEffects.cpp

QMAKE_CXXFLAGS += -ffunction-sections -fdata-sections
QMAKE_LFLAGS += -Wl,--gc-sections

HEADERS += ../../src/engine/render/Renderer.h \
    ../../src/engine/render/QGraphicsArenaRenderer.h