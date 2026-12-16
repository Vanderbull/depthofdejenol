#!/usr/bin/env bash
# Build+run the combat-AI regression test (test/combat_ai_test.cpp).
# Verifies the monster AI resolves its actions with the EXPLICIT actor/caster
# index, not the turn engine's (unadvanced) currentParticipantIndex(), so a
# monster attack/spell never logs "No actor"/"No caster".
# Usage: tools/test_combat_ai.sh
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"
OBJ=build/obj/release
OUT=build/test_combat_ai

# Ensure the build is current (the test links against the main objects).
make -j"$(nproc)" >/dev/null

g++ -std=gnu++2a -O2 -DQT_NO_DEBUG -DQT_CORE_LIB -DQT_GUI_LIB -DQT_WIDGETS_LIB \
    -DQT_MULTIMEDIA_LIB -DQT_NETWORK_LIB \
    -I"$ROOT" -I"$ROOT/src" -I"$ROOT/src/core" -I"$ROOT/src/skill" \
    -I"$ROOT/src/spell_casting" -I"$ROOT/src/items" -I"$ROOT/3rdparty/lua" \
    -I/usr/include/x86_64-linux-gnu/qt6 -I/usr/include/x86_64-linux-gnu/qt6/QtCore \
    -I/usr/include/x86_64-linux-gnu/qt6/QtGui -I/usr/include/x86_64-linux-gnu/qt6/QtWidgets \
    -I/usr/include/x86_64-linux-gnu/qt6/QtMultimedia -I/usr/include/x86_64-linux-gnu/qt6/QtNetwork \
    test/combat_ai_test.cpp \
    $(find "$OBJ" -name "*.o" ! -name "main.o") \
    -lQt6Core -lQt6Gui -lQt6Widgets -lQt6Multimedia -lQt6Network -lGL -lpthread \
    -o "$OUT"

QT_QPA_PLATFORM=offscreen "$OUT"