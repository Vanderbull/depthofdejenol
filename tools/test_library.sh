#!/usr/bin/env bash
# Build+run the Guild Encyclopedia Library persistence test (test/library_test.cpp).
# Verifies Sections 2+3: data model, discovery tiers, no-spoiler masking
# (unidentified items store no stats), monotonic invariants, and persistence
# across a save/load round-trip (simulating character switch + permadeath,
# since the Library lives in the global save, not per-character files).
# Usage: tools/test_library.sh
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT="$PWD"
OBJ=build/obj/release
OUT=build/test_library

# Ensure the build is current (the test links against the compiled Library object).
make -j"$(nproc)" >/dev/null

g++ -std=gnu++2a -O2 -DQT_NO_DEBUG -DQT_CORE_LIB -DQT_GUI_LIB \
    -I"$ROOT" -I"$ROOT/src" -I"$ROOT/src/core" -I"$ROOT/src/library_dialog" \
    -I/usr/include/x86_64-linux-gnu/qt6 -I/usr/include/x86_64-linux-gnu/qt6/QtCore \
    -I/usr/include/x86_64-linux-gnu/qt6/QtGui \
    test/library_test.cpp \
    "$OBJ/Library.o" \
    -lQt6Core -lQt6Gui \
    -o "$OUT"

QT_QPA_PLATFORM=offscreen "$OUT"