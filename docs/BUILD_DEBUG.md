# Building (Debug) & Testing

Build system: **qmake6** (`blacklands.pro`) → generated **Makefile** → GNU Make.
All intermediates/binary live under `build/` (`BUILD_DIR = build` in the .pro).

- Objects split by config: `build/obj/debug/` vs `build/obj/release/`
  (`CONFIG(debug,...)` / `CONFIG(release,...)` → `OBJECTS_DIR`).
- Binary: `build/bin/blacklands` (data/resources are copied there by the .pro).
- C++20 (`CONFIG += c++20`), compiler `g++`, flags `-pipe -g -std=gnu++2a -Wall -Wextra`.

> The generated `Makefile` bakes in the qmake configuration at generation time.
> If you change the config (e.g. debug↔release), regenerate it (see below) before `make`.

## Debug build

The working tree's Makefile is generated with `CONFIG+=debug` (debug objects,
`-DENABLE_DEBUG_TOOLS`, playtest hooks compiled in). To build:

```
make -j$(nproc)
# binary: build/bin/blacklands
```

To explicitly (re)generate the Makefile in debug and build:

```
qmake6 -o Makefile blacklands.pro CONFIG+=debug
make -j$(nproc)
```

Clean debug build (full rebuild):

```
make clean
qmake6 -o Makefile blacklands.pro CONFIG+=debug
make -j$(nproc)
```

Release build (for comparison/shipping):

```
qmake6 -o Makefile blacklands.pro CONFIG+=release
make -j$(nproc)
```

## Test

```
make check
```

Gate: expect `PASS` with `FAIL=0`. (The working style requires a green build +
`make check` before trusting a change / committing.)

## Compile a single file / object

Build just one object (flags/includes handled by make):

```
make build/obj/debug/DungeonDialog.o
```

Or the literal compile command (example for `DungeonDialog.cpp`):

```
g++ -c -pipe -g -std=gnu++2a -Wall -Wextra -D_REENTRANT -DENABLE_DEBUG_TOOLS \
  -DLUA_COMPAT_5_3 -DLUA_USE_LINUX -DQT_WIDGETS_LIB -DQT_MULTIMEDIA_LIB -DQT_GUI_LIB \
  -DQT_NETWORK_LIB -DQT_CORE_LIB \
  -I. -Isrc -Isrc/core -I3rdparty/lua -Ibuild/moc \
  -I/usr/include/x86_64-linux-gnu/qt6 \
  -I/usr/include/x86_64-linux-gnu/qt6/QtWidgets \
  -I/usr/include/x86_64-linux-gnu/qt6/QtMultimedia \
  -I/usr/include/x86_64-linux-gnu/qt6/QtGui \
  -I/usr/include/x86_64-linux-gnu/qt6/QtNetwork \
  -I/usr/include/x86_64-linux-gnu/qt6/QtCore \
  -I/usr/lib/x86_64-linux-gnu/qt6/mkspecs/linux-g++ \
  -o build/obj/debug/DungeonDialog.o src/dungeon_dialog/DungeonDialog.cpp
```

## Debug vs release

- **debug** adds `-DENABLE_DEBUG_TOOLS` and compiles the playtest tooling
  (`src/playtest/PlaytestConsole.cpp`, `PlaytestOverlay.h/.cpp`); `-g` debug symbols.
- **release** strips the debug tools/playtest hooks (per the .pro `CONFIG(debug,...)` rules).
- RNG-sensitive rate tests need a deterministic turn order (e.g. set an actor's speed high)
  when relevant.

## Notes

- `qmake` must be re-run whenever `blacklands.pro` or the build config changes, or the
  generated `Makefile` won't pick it up.
- The `Makefile` is a generated artifact; prefer regenerating via `qmake6` over hand-editing.
