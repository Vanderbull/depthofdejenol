#-------------------------------------------------- Project 
# Configuration
#--------------------------------------------------
PRECOMPILED_HEADER = src/stable.h
QT += core gui widgets multimedia network
TARGET = blacklands

# Qt 6 & Silent mode (only outputs warnings/errors)
CONFIG += c++20 silent
QMAKE_PARALLEL_BUILD = 1

# Define a central directory for all build-related files
BUILD_DIR = build
DESTDIR = $$BUILD_DIR/bin

# Differentiate between debug and release objects
CONFIG(debug, debug|release): OBJECTS_DIR = $$BUILD_DIR/obj/debug
CONFIG(release, debug|release): OBJECTS_DIR = $$BUILD_DIR/obj/release

# Playtest tooling: debug builds only (ENABLE_DEBUG_TOOLS); stripped from release.
CONFIG(debug, debug|release): DEFINES += ENABLE_DEBUG_TOOLS
CONFIG(debug, debug|release): SOURCES += src/playtest/PlaytestConsole.cpp
CONFIG(debug, debug|release): HEADERS += src/playtest/PlaytestConsole.h
CONFIG(debug, debug|release): SOURCES += src/playtest/PlaytestOverlay.cpp
CONFIG(debug, debug|release): HEADERS += src/playtest/PlaytestOverlay.h

MOC_DIR = $$BUILD_DIR/moc
RCC_DIR = $$BUILD_DIR/rcc
UI_DIR = $$BUILD_DIR/ui

#--------------------------------------------------
# Compiler & Search Paths
#--------------------------------------------------
QMAKE_RESOURCE_FLAGS += --root /

INCLUDEPATH += $$PWD
INCLUDEPATH += $$PWD/src/include
INCLUDEPATH += $$PWD
INCLUDEPATH += $$PWD/src
INCLUDEPATH += $$PWD
INCLUDEPATH += $$PWD/src
INCLUDEPATH += $$PWD/src/core

#--------------------------------------------------
# Source Files
#--------------------------------------------------
SOURCES += \
    src/core/savegameVersion.cpp \
    src/core/Logger.cpp \
    src/core/gameStateManager.cpp \
    src/partymanager/PartyManager.cpp \
    src/core/audioManager.cpp \
    src/main.cpp \
    src/mainMenu.cpp \
    src/core/ResolutionScaler.cpp \
    src/theCity.cpp \
    src/network_manager/NetworkManager.cpp \
    src/hall_of_records/hallofrecordsdialog.cpp \
    src/create_character/createcharacterdialog.cpp \
    src/character_dialog/CharacterDialog.cpp \
    src/character_dialog/CharacterSheetDialog.cpp \
    src/character_dialog/charactersheet_model.cpp \
    src/character_dialog/mordorcharactersheetdialog.cpp \
    src/library_dialog/library_dialog.cpp \
    src/library_dialog/Library.cpp \
    src/library_dialog/GuildLibraryDialog.cpp \
    src/fontManager.cpp \
    src/automap/automap_dialog.cpp \
    src/game_controller/game_controller.cpp \
    src/load_party_dialog/LoadPartyDialog.cpp \
    src/helplesson/helplesson.cpp \
    src/mordorstatistics/mordorstatistics.cpp \
    src/guilds_dialog/GuildsDialog.cpp \
    src/guilds_dialog/GuildQuestData.cpp \
    src/general_store/GeneralStore.cpp \
    src/morgue_dialog/MorgueDialog.cpp \
    src/seer_dialog/SeerDialog.cpp \
    src/confinement_dialog/ConfinementDialog.cpp \
    src/bank_dialog/BankDialog.cpp \
    src/about_dialog/AboutDialog.cpp \
    src/assemble_party_dialog/AssemblePartyDialog.cpp \
    src/loadingscreen/LoadingScreen.cpp \
    src/race_data/RaceData.cpp \
    src/inventory_dialog/inventorydialog.cpp \
    src/options_dialog/optionsdialog.cpp \
    src/dungeon_dialog/DungeonDialog.cpp \
    src/input/ActionRegistry.cpp \
    src/partyinfo_dialog/partyinfodialog.cpp \
    src/game_resources.cpp \
    src/core/Art.cpp \
    src/engine/core/Rng.cpp \
    src/engine/core/TurnScheduler.cpp \
    src/engine/content/ContentRegistry.cpp \
    src/engine/combat/CombatEngine.cpp \
    src/dungeon_dialog/DungeonMinimap.cpp \
    src/dungeon_dialog/DungeonHandlers.cpp \
    src/event/EventManager.cpp \
    src/update/UpdateManager.cpp \
    src/update/UpdateDialog.cpp \
    src/character.cpp \
    src/skill_book_dialog/SkillBookDialog.cpp src/skill_book_dialog/SkillBookDialog.h \
    src/skill/SkillDatabase.cpp

#--------------------------------------------------


#--------------------------------------------------
# Item database
#--------------------------------------------------
# Typed, indexed view of MDATA3. Loaded once; consumers look items up by id or
# name instead of scanning QVariantMaps.
HEADERS += src/items/ItemDatabase.h
HEADERS += src/core/Art.h
HEADERS += src/engine/core/Rng.h
HEADERS += src/engine/core/TurnScheduler.h
HEADERS += src/engine/content/ContentRegistry.h
HEADERS += src/engine/combat/CombatEngine.h
HEADERS += src/engine/render/Renderer.h
SOURCES += src/engine/render/QGraphicsArenaRenderer.cpp
HEADERS += src/engine/render/QGraphicsArenaRenderer.h
HEADERS += src/engine/combat/EnginePreview.h
SOURCES += src/engine/combat/EnginePreview.cpp
HEADERS += src/engine/ui/EngineCombatPreviewDialog.h
SOURCES += src/engine/ui/EngineCombatPreviewDialog.cpp
HEADERS += src/engine/render/WorldRenderer.h
SOURCES += src/engine/render/WorldRenderer.cpp
HEADERS += src/engine/world/WorldFacade.h
SOURCES += src/engine/world/WorldFacade.cpp
HEADERS += src/engine/ui/WorldPreviewDialog.h
SOURCES += src/engine/ui/WorldPreviewDialog.cpp
HEADERS += src/character_dialog/charactersheet_model.h
HEADERS += src/character_dialog/mordorcharactersheetdialog.h
HEADERS += src/library_dialog/Library.h
HEADERS += src/library_dialog/GuildLibraryDialog.h
HEADERS += src/input/ActionRegistry.h
SOURCES += src/items/ItemDatabase.cpp
HEADERS += src/victory_dialog/VictoryDialog.h
SOURCES += src/victory_dialog/VictoryDialog.cpp
HEADERS += src/dungeon_dialog/GameOverDialog.h
SOURCES += src/dungeon_dialog/GameOverDialog.cpp

#--------------------------------------------------
# Combat engine
#--------------------------------------------------
HEADERS += src/combat/CombatState.h
SOURCES += src/combat/CombatState.cpp
HEADERS += src/combat/StatusEffects.h
SOURCES += src/combat/StatusEffects.cpp
HEADERS += src/combat/TurnEngine.h
SOURCES += src/combat/TurnEngine.cpp
HEADERS += src/combat/CombatActions.h
HEADERS += src/combat/RealTimeCombat.h
SOURCES += src/combat/RealTimeCombat.cpp
HEADERS += src/combat/RealTimeCombatEngine.h
SOURCES += src/combat/RealTimeCombatEngine.cpp
HEADERS += src/skill_book_dialog/SkillBookDialog.h
SOURCES += src/combat/CombatActions.cpp
HEADERS += src/combat/MonsterAI.h
SOURCES += src/combat/MonsterAI.cpp
HEADERS += src/combat/EncounterBuilder.h
SOURCES += src/combat/EncounterBuilder.cpp
HEADERS += src/combat/VictoryReward.h
HEADERS += src/combat/LootTables.h
HEADERS += src/ui/DungeonViewport.h
SOURCES += src/combat/VictoryReward.cpp
SOURCES += src/combat/LootTables.cpp
SOURCES += src/ui/DungeonViewport.cpp
HEADERS += src/combat/CombatDeathHandler.h
SOURCES += src/combat/CombatDeathHandler.cpp
HEADERS += src/combat/DeathLoot.h
SOURCES += src/combat/DeathLoot.cpp
HEADERS += src/core/EntityLinks.h
SOURCES += src/core/EntityLinks.cpp
HEADERS += src/combat/EntityLinksBridge.h
SOURCES += src/combat/EntityLinksBridge.cpp
HEADERS += src/core/LevelTable.h
SOURCES += src/core/LevelTable.cpp
HEADERS += src/core/AgingRules.h
SOURCES += src/core/AgingRules.cpp
HEADERS += src/core/DungeonLevelState.h
SOURCES += src/core/DungeonLevelState.cpp
HEADERS += src/core/FloorChests.h
SOURCES += src/core/FloorChests.cpp
HEADERS += src/core/Logger.h
HEADERS += src/core/Resistances.h
HEADERS += src/core/FloorMonsters.h
SOURCES += src/core/FloorMonsters.cpp
HEADERS += src/core/FloorTraps.h
SOURCES += src/core/FloorTraps.cpp
HEADERS += src/core/FloorDoors.h
SOURCES += src/core/FloorDoors.cpp
HEADERS += src/core/DungeonThemes.h
SOURCES += src/core/DungeonThemes.cpp
HEADERS += src/core/DungeonFloorGenerator.h
SOURCES += src/core/DungeonFloorGenerator.cpp
HEADERS += src/core/DoorAndSearch.h
SOURCES += src/core/DoorAndSearch.cpp
HEADERS += src/core/BossEncounter.h
SOURCES += src/core/BossEncounter.cpp
HEADERS += src/core/AbyssThemes.h
SOURCES += src/core/AbyssThemes.cpp
HEADERS += src/core/DeathRecovery.h
SOURCES += src/core/DeathRecovery.cpp
HEADERS += src/core/QuestChain.h
SOURCES += src/core/QuestChain.cpp
HEADERS += src/core/QuestChainDriver.h
SOURCES += src/core/QuestChainDriver.cpp
HEADERS += src/ecs/QuestEcs.h
HEADERS += src/ecs/MonsterSpawnEcs.h
SOURCES += src/ecs/QuestEcs.cpp
SOURCES += src/ecs/MonsterSpawnEcs.cpp
HEADERS += src/ecs/EconomyEcs.h
SOURCES += src/ecs/EconomyEcs.cpp
HEADERS += src/inventory/InventoryOps.h
SOURCES += src/inventory/InventoryOps.cpp
HEADERS += src/ecs/CharacterEcs.h
SOURCES += src/ecs/CharacterEcs.cpp
HEADERS += src/ecs/PartyEcs.h
SOURCES += src/ecs/PartyEcs.cpp
HEADERS += src/core/Endgame.h
SOURCES += src/core/Endgame.cpp
HEADERS += src/core/MonsterBalance.h
SOURCES += src/core/MonsterBalance.cpp
HEADERS += src/spell_casting/SpellMechanics.h
SOURCES += src/spell_casting/SpellMechanics.cpp
HEADERS += src/items/ItemProgression.h
SOURCES += src/items/ItemProgression.cpp
HEADERS += src/core/GoldSinks.h
SOURCES += src/core/GoldSinks.cpp
HEADERS += src/core/GoldHeader.h
SOURCES += src/core/GoldHeader.cpp
HEADERS += src/core/CityHeader.h
SOURCES += src/core/CityHeader.cpp
HEADERS += src/core/ReleaseInfo.h
SOURCES += src/core/ReleaseInfo.cpp
HEADERS += src/core/SoundEffects.h
SOURCES += src/core/SoundEffects.cpp
HEADERS += src/core/AlignmentSystem.h
SOURCES += src/core/AlignmentSystem.cpp
HEADERS += src/tutorial/Tutorial.h
SOURCES += src/tutorial/Tutorial.cpp
HEADERS += src/npc_dialog/NPCDialog.h
SOURCES += src/npc_dialog/NPCDialog.cpp
HEADERS += src/npc_dialog/NPCCatalog.h
SOURCES += src/npc_dialog/NPCCatalog.cpp
HEADERS += src/npc_dialog/NPCDialogModel.h

HEADERS += src/core/GuildCatalog.h
SOURCES += src/core/GuildCatalog.cpp
HEADERS += src/core/AchievementSystem.h
SOURCES += src/core/AchievementSystem.cpp
HEADERS += src/tavern_dialog/TavernDialog.h
SOURCES += src/tavern_dialog/TavernDialog.cpp
HEADERS += src/library_dialog/BestiaryDialog.h
SOURCES += src/library_dialog/BestiaryDialog.cpp
HEADERS += src/journal_dialog/JournalDialog.h
SOURCES += src/journal_dialog/JournalDialog.cpp
HEADERS += src/quest_board/QuestBoardDialog.h
SOURCES += src/quest_board/QuestBoardDialog.cpp
HEADERS += src/quest_dialog/QuestDialog.h
SOURCES += src/quest_dialog/QuestDialog.cpp
HEADERS += src/quest_chain_dialog/QuestChainDialog.h
SOURCES += src/quest_chain_dialog/QuestChainDialog.cpp
HEADERS += src/spell_casting/SpellBook.h
SOURCES += src/spell_casting/SpellBook.cpp

#--------------------------------------------------
# Header Files
#--------------------------------------------------
HEADERS += \
    src/core/savegameVersion.h \
    src/core/gameStateManager.h \
    src/partymanager/PartyManager.h \
    src/core/GameConstants.h \
    src/core/audioManager.h \
    src/mainMenu.h \\
    src/theCity.h \
    src/storyDialog.h \
    src/network_manager/NetworkManager.h \
    src/hall_of_records/hallofrecordsdialog.h \
    src/create_character/createcharacterdialog.h \
    src/character_dialog/CharacterDialog.h \
    src/character_dialog/CharacterSheetDialog.h \
    src/library_dialog/library_dialog.h \
    src/automap/automap_dialog.h \
    src/game_controller/game_controller.h \
    src/load_party_dialog/LoadPartyDialog.h \
    src/helplesson/helplesson.h \
    src/mordorstatistics/mordorstatistics.h \
    src/guilds_dialog/GuildsDialog.h \
    src/guilds_dialog/GuildQuestData.h \
    src/general_store/GeneralStore.h \
    src/morgue_dialog/MorgueDialog.h \
    src/seer_dialog/SeerDialog.h \
    src/confinement_dialog/ConfinementDialog.h \
    src/bank_dialog/BankDialog.h \
    src/race_data/RaceData.h \
    src/inventory_dialog/inventorydialog.h \
    src/options_dialog/optionsdialog.h \
    src/dungeon_dialog/DungeonDialog.h \
    src/partyinfo_dialog/partyinfodialog.h \
    src/about_dialog/AboutDialog.h \
    src/assemble_party_dialog/AssemblePartyDialog.h \
    src/loadingscreen/LoadingScreen.h \
    src/core/game_resources.h \
    src/dungeon_dialog/DungeonHandlers.h \
    src/event/EventManager.h \
    src/dungeon_dialog/MinimapDialog.h \
    src/update/UpdateManager.h \
    src/update/UpdateDialog.h \
    src/character.h \
    src/skill/SkillDatabase.h

HEADERS += src/spell_casting/SpellCastingDialog.h
SOURCES += src/spell_casting/SpellCastingDialog.cpp

HEADERS += src/spell_casting/SpellBuffersDialog.h
SOURCES += src/spell_casting/SpellBuffersDialog.cpp

HEADERS += src/fontManager.h
#--------------------------------------------------
# Post-Link Operations
#--------------------------------------------------
# Copy data folder from project root to build/bin/
QMAKE_POST_LINK += $$escape_expand(\\n\\t) $(COPY_DIR) $$quote($$PWD/data) $$quote($$DESTDIR)

# Copy resources folder (all game art) to build/bin/. Without this the binary
# in build/bin finds no artwork and every button/texture renders blank.
QMAKE_POST_LINK += $$escape_expand(\\n\\t) $(COPY_DIR) $$quote($$PWD/resources) $$quote($$DESTDIR)

# Copy the main-menu background to build/bin/. GameMenu::loadBackgroundImage()
# reads it via applicationDirPath(), so the binary in build/bin needs its own
# copy — the one at the repo root only serves the root-level binary.
QMAKE_POST_LINK += $$escape_expand(\\n\\t) $(COPY_FILE) $$quote($$PWD/resources/images/introtitle.png) $$quote($$DESTDIR/introtitle.png)

# Copy final binary back to root for easy execution
QMAKE_POST_LINK += $$escape_expand(\\n\\t) $(COPY_FILE) $$quote($$DESTDIR/$$TARGET) $$quote($$PWD/$$TARGET)

DISTFILES += .gitignore

#--------------------------------------------------
# 3rd Party: Lua 5.5.0 Scripting Engine
#--------------------------------------------------
# Points to the directory where lua.h and .c files live
INCLUDEPATH += $$PWD/3rdparty/lua

# Core Lua Sources (Excluding lua.c and luac.c to avoid main() conflicts)
SOURCES += \
    $$PWD/3rdparty/lua/lapi.c \
    $$PWD/3rdparty/lua/lcode.c \
    $$PWD/3rdparty/lua/lctype.c \
    $$PWD/3rdparty/lua/ldebug.c \
    $$PWD/3rdparty/lua/ldo.c \
    $$PWD/3rdparty/lua/ldump.c \
    $$PWD/3rdparty/lua/lfunc.c \
    $$PWD/3rdparty/lua/lgc.c \
    $$PWD/3rdparty/lua/llex.c \
    $$PWD/3rdparty/lua/lmem.c \
    $$PWD/3rdparty/lua/lobject.c \
    $$PWD/3rdparty/lua/lopcodes.c \
    $$PWD/3rdparty/lua/lparser.c \
    $$PWD/3rdparty/lua/lstate.c \
    $$PWD/3rdparty/lua/lstring.c \
    $$PWD/3rdparty/lua/ltable.c \
    $$PWD/3rdparty/lua/ltm.c \
    $$PWD/3rdparty/lua/lundump.c \
    $$PWD/3rdparty/lua/lvm.c \
    $$PWD/3rdparty/lua/lzio.c \
    $$PWD/3rdparty/lua/lauxlib.c \
    $$PWD/3rdparty/lua/lbaselib.c \
    $$PWD/3rdparty/lua/lcorolib.c \
    $$PWD/3rdparty/lua/ldblib.c \
    $$PWD/3rdparty/lua/liolib.c \
    $$PWD/3rdparty/lua/lmathlib.c \
    $$PWD/3rdparty/lua/loadlib.c \
    $$PWD/3rdparty/lua/loslib.c \
    $$PWD/3rdparty/lua/lstrlib.c \
    $$PWD/3rdparty/lua/ltablib.c \
    $$PWD/3rdparty/lua/lutf8lib.c \
    $$PWD/3rdparty/lua/linit.c

# Ensure the C compiler is used for these files
QMAKE_CFLAGS += -std=c11
DEFINES += LUA_COMPAT_5_3

# --- Suppression of the 'tmpnam' warning ONLY on Linux ---
linux {
    DEFINES += LUA_USE_LINUX
}

# --- If you eventually port to Windows, you can add specific needs here ---
win32 {
    # Windows-specific Lua defines would go here if needed
    # DEFINES += LUA_USE_WINDOWS
}

# 1. Capture the data from the system
VERSION_HASH = $$system(git rev-parse --short HEAD)
VERSION_DATE = $$system(date +%Y-%m-%d_%H:%M:%S)
COMMIT_COUNT = $$system(git rev-list --count HEAD)

# 2. Calculate the version integer (Commit 1 = v0)
VERSION_INT = $$num_add($$COMMIT_COUNT, -1)
lessThan(VERSION_INT, 0): VERSION_INT = 0

# Semantic version: v<major>.<minor>.<patch>
# Bump MAJOR for the first finishable release or a fundamental rework.
# Bump MINOR for new features/mechanics. Bump PATCH for fixes/balance/polish.
SEMVER_MAJOR = "7"
SEMVER_MINOR = "30"
SEMVER_PATCH = 0
SEMVER = \"$${SEMVER_MAJOR}.$${SEMVER_MINOR}.$${SEMVER_PATCH}\"

# 3. Tell qmake to use the template
QMAKE_SUBSTITUTES += src/version.h.in

# 4. VERY IMPORTANT: Add literal quotes to the variables
# This ensures they appear as "9629655" in version.h instead of 9629655
VERSION_HASH = \"$$VERSION_HASH\"
VERSION_DATE = \"$$VERSION_DATE\"
VERSION_INT  = \"v$$VERSION_INT\"

#--------------------------------------------------
# Verification
#--------------------------------------------------
# Declaring `check` here overrides the default generated target (qmake only
# adds `check: first` when the project has not defined it), so `make check`
# runs the static guard scripts (orphaned systems, arena symbols, content
# coverage, theme). There is no built-in test binary built or run.
QMAKE_EXTRA_TARGETS += check
check.target = check
check.depends = first
check.commands = python3 $$quote($$PWD/tools/check_orphaned_systems.py) && python3 $$quote($$PWD/tools/check_no_arena_symbols.py) && python3 $$quote($$PWD/tools/check_content_coverage.py) && python3 $$quote($$PWD/tools/check_theme.py)

HEADERS += src/core/CityDialogSize.h

#--------------------------------------------------
# UI Theme (QPalette + QProxyStyle)
#--------------------------------------------------
HEADERS += src/ui/Theme.h \
           src/ui/BlackLandsStyle.h
SOURCES += src/ui/Theme.cpp \
           src/ui/BlackLandsStyle.cpp

# Include QRC resource file
RESOURCES += resources.qrc
QMAKE_RESOURCE_FLAGS += --root /
