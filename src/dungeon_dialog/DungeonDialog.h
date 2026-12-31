#ifndef DUNGEONDIALOG_H
#define DUNGEONDIALOG_H

#include <QDialog>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QMap>
#include <QImage>
#include <QKeyEvent>
#include <QSet>
#include <QPair>
#include <QTableWidget>
#include <QTextBrowser>
#include <QGroupBox>
#include <QRandomGenerator>
#include <QHash>
#include <QVector>
#include <QColor>

#include "src/inventory_dialog/inventorydialog.h"
#include "src/partyinfo_dialog/partyinfodialog.h"
#include "src/core/DungeonLevelState.h"
#include "../event/EventManager.h"
#include "../core/gameStateManager.h"
#include "src/combat/CombatState.h"
#include "src/combat/TurnEngine.h"
#include "src/combat/CombatActions.h"
#include "src/combat/MonsterAI.h"
#include "src/combat/EncounterBuilder.h"
#include "src/combat/VictoryReward.h"
#include "src/combat/CombatDeathHandler.h"
#include "src/combat/DeathLoot.h"
#include "src/core/DoorAndSearch.h"
#include "FloorChests.h"
#include "FloorMonsters.h"
#include "src/ecs/MonsterSpawnEcs.h"
#include "FloorTraps.h"
#include "FloorDoors.h"
#include "MiniMapDialog.h"
#include <QObject>

#include "engine/world/WorldFacade.h"

// Forward declarations
class QGraphicsScene;
class QGraphicsView;
class QLabel;
class QPushButton;
class QListWidget;
class QTimer;
class QShowEvent;
class SpellCastingDialog;
struct SpellResult;

// Define MAP_SIZE here to resolve initialization errors in the class definition
const int MAP_SIZE = 30; 
struct TilePos {
    int x, y, z;
    bool operator==(const TilePos& other) const {
        return x == other.x && y == other.y && z == other.z;
    }
};
// Custom hash for TilePos to be used in QSet and QMap
inline uint qHash(const TilePos& key, uint seed) 
{
    return qHash(key.x, seed) ^ qHash(key.y, seed) ^ qHash(key.z, seed);
}

namespace Ui {
    class DungeonDialog;
}

class DungeonDialog : public QDialog
{
    Q_OBJECT
    friend class DungeonHandlers; // allow the handler to see private members
public:
    explicit DungeonDialog(QWidget *parent = nullptr, bool startInAbyss = false);
    //void enterLevel(int level);
    void enterLevel(int level, bool movingUp = false);
    ~DungeonDialog();
    void updateDungeonView(const QImage& dungeonImage);
    void updateCompass(const QString& direction);
    void updateLocation(const QString& location);
    void updateMinimap(int x, int y, int z);
    void scaleGeometry();
    void showEvent(QShowEvent *event) override;
signals:
    void teleporterUsed();

    void exitedDungeonToCity();

    // Left the dungeon via ESC -> back to the main menu (no wipe). The caller
    // (theCity) accepts itself so GameMenu shows the main menu and cleans up.
    void exitedDungeonToMainMenu();

    // Party wiped for good (solo character fell): the caller routes this to
    // the main menu so a fresh character/party must be created.
    void exitedDungeonToGameOver();

    void skillCheckResult(const QString& skillName, CombatActions::SkillCheckResult result);
public slots:
    void on_eatButton_clicked();
    void on_restButton_clicked();

private slots:
    void on_fightButton_clicked();
    // --- NEW MOVEMENT SLOTS ---
    void moveForward();
    void moveBackward();
    void moveStepLeft();  // NEW: Sidestep left
    void moveStepRight(); // NEW: Sidestep right
    void on_rotateLeftButton_clicked();
    void on_rotateRightButton_clicked();
    void on_teleportButton_clicked();

    void on_mapButton_clicked();
    void openAutomap();
    void on_pickupButton_clicked();
    void on_dropButton_clicked();
    void on_spellButton_clicked();
    void on_spellBuffersButton_clicked();
    void on_takeButton_clicked();
    void on_openButton_clicked();
    void on_searchButton_clicked();
    void useStairs();
    void dispatchAction(const QString& actionId, QKeyEvent* event);
    void openHelpOverlay();
    void on_questButton_clicked();   // 6.3c: open the main quest chain in-dungeon
    void on_chestButton_clicked();
    void onEventTriggered(const GameEvent& event);
    void initiateFight();
    void moveMonsters();

    // Monster AI helpers.
    int distanceBetween(QPair<int, int> a, QPair<int, int> b);
    bool hasLineOfSight(QPair<int, int> from, QPair<int, int> to);
    QVector<QPair<int, int>> getWalkableNeighbors(QPair<int, int> pos);
    void on_winBattle_trigger();
    void togglePartyInfo();

    // --- Combat Slots ---
    void on_combatDefendButton_clicked();
    void on_combatUseItemButton_clicked();
    void on_combatSpellButton_clicked();
    void handlePartyWipe();
    void syncCombatToGameState();
    QString autoActCombatTurn(); // auto-act a monster or companion turn
    QStringList getThematicMonsters(int level) const;

public:
    // Start combat with the monster at the given position. Returns true if
    // combat was started. Extracted from on_fightButton_clicked so that
    // handleEncounters can call it when the player steps onto a monster.
    bool startCombatAt(const QPair<int, int>& pos);
    void on_combatFleeButton_clicked();
    bool fleeCombat(); // public: true if the party escaped
    void advanceCombat(); // public for tests
    void handleVictory(); // public for tests
    void on_combatAttackButton_clicked(); // public for tests
    void updateCombatUI(); // public for tests

    // --- Tick-based combat engine (design §1/§4/§6) ---
    // Semi-auto real-time: a tick timer drives per-tick resolution order
    // (player pending/auto-attack -> companions -> enemy groups -> status ->
    // aggression -> victory). Manual attack/defend queue a pending action and
    // resolve immediately; spell/item/flee apply then resolve the rest.
    void toggleDisengage();
    void selectGroup(int index);
    void updateCombatTickUI();
    int participantForCharacter(int charIdx) const;
    void switchActiveCharacter(int dir);
    void ensureActiveCharacterAlive();
    void setActiveCharacter(int charIdx);
    void updateCombatActiveUI();

private:
    void awardBattleLoot();
    void setupControls();
    // --- Spell hotkey buffers ---
    void castSpellBuffer(int slot);
    void applySpellCastResult(const QString& spellName, const SpellResult& result);
    bool antimagicBlocksCasting() const;
    void refreshSpellSlotButtons();
    void handleFalling(); // New method to handle falling through a pit
    QSet<QPair<int, int>> m_bodyPositions;
    SpellCastingDialog* m_castHelper = nullptr; // hidden helper for quick hotkey casts
    QPushButton* m_spellSlotButtons[9]{}; // visible F1-F9 quick-cast buttons

    // v6.3.0 slice 6.3b: Abyss (post-victory) endgame mega-dungeon. A
    // separate registry so Abyss floors 1-10 never collide with the main
    // dungeon's 1-15. The Abyss registry is not serialized with the main
    // dungeon yet (Abyss floors regenerate on save/load — 6.3c).
    bool m_inAbyss = false;
    int m_abyssFloor = 1;
    bool m_abyssRequested = false;   // set by the victory "Enter the Abyss"
    DungeonLevelRegistry m_abyssRegistry;
    void startAbyssRun();
    void updateObjectiveLabel();   // 6.3c
    void syncAbyssState();         // 6.3c: mirror Abyss mode/floor/registry to game values

public:
    PartyInfoDialog *m_charSheet = nullptr; // Track the window here
    QMap<QPair<int, int>, QString> m_monsterPositions; // public for tests
    QPair<int, int> getCurrentPosition() const; // The helper function
    // Actual floor snapshot for the world preview: walkable/room tiles, player,
    // stairs, and the current level. Uses the live dungeon, not a regeneration.
    struct DungeonWorldSnapshot {
        QSet<QPair<int, int>> walkable;
        QSet<QPair<int, int>> roomTiles;
        QPair<int, int> player;
        StairPair stairs;
        int level = 1;
    };
    DungeonWorldSnapshot worldSnapshot() const;
    // Component accessors for the trap handler/refactor (systems, not UI).
    FloorTraps& floorTraps() { return m_floorTraps; }
    const FloorTraps& floorTraps() const { return m_floorTraps; }
    void syncFloorTrapsToMapsForHandlers() { syncFloorTrapsToMaps(); }
    // 6.4e: dropped-item persistence + quicksand hazards.
    void dropItemOnFloor(int characterIndex, int inventoryIndex);
    void pickUpDroppedItemsAt(QPair<int, int> pos);
    bool isQuicksand(QPair<int, int> pos) const;
    // --- Phase 4: Torch / Light ---
    int m_torchFuel = 0;              // turns of light remaining on the current floor
    static const int DEFAULT_TORCH_FUEL = 50;

    bool m_isInCombat = false;
    QSet<QPair<int, int>> m_roomFloorTiles; // Tracks tiles that are part of rooms
    MinimapDialog *m_standaloneMinimap = nullptr;
    QList<QPair<int, int>> m_breadcrumbPath; // Stores the history of player positions
    const int MAX_BREADCRUMBS = 50;           // Limits the length of the trail
    enum MonsterAttitude {
        Hostile,
        Neutral,
        Friendly
    };
    // Core State Members
    QGraphicsScene *m_dungeonScene;
    bool m_chestFound;
    MonsterAttitude m_currentMonsterAttitude;
    // UI Member Widgets
    QLabel *m_locationLabel;
    QLabel *m_compassLabel;
    QLabel *m_objectiveLabel = nullptr;   // current main-quest objective (6.3c)
    QTextBrowser *m_messageLog;
    // Buttons
    QMap<QString, QPushButton*> m_controls;
    // Gold Management Members
    QLabel *m_goldLabel;
    void updateGoldLabel();
    PartyInfoDialog *m_partyInfoDialog;
    // Health Management Helper
    void updatePartyMemberHealth(int row, int damage);

    // Combat System (from src/combat/)
    CombatState* m_combatState = nullptr;
    TurnEngine* m_turnEngine = nullptr;
    CombatActions* m_combatActions = nullptr;
    MonsterAI* m_monsterAI = nullptr;
    CombatDeathHandler* m_deathHandler = nullptr;
    DeathLoot m_deathLoot;
    quint32 m_victoryLootKey = 0;
    bool m_inCombat = false;
    QString m_combatMonsterName;
    int m_combatMonsterLevel = 1;
    bool m_combatIsBoss = false;

    // Combat UI elements
    QPushButton* m_combatAttackBtn = nullptr;
    QPushButton* m_combatDefendBtn = nullptr;
    QPushButton* m_combatFleeBtn = nullptr;
    QPushButton* m_combatUseItemBtn = nullptr;
    QPushButton* m_combatSpellBtn = nullptr;
    QPushButton* m_combatRowBtn = nullptr;   // v3.0.0 slice 3.3: front/back toggle
    QLabel* m_combatGroupLabel = nullptr;    // tick mode: selected monster group (Z/X/C/V)
    QLabel* m_combatMonsterHpLabel = nullptr;
    QGroupBox* m_combatGroup = nullptr;

    // --- v3.0.0 slice 3.1: target selection ---
    // The player chooses which monster to hit; group encounters add one row per
    // monster. Rows carry the participant index in Qt::UserRole.
    QListWidget* m_combatTargetList = nullptr;
    QTimer* m_combatFxTimer = nullptr;   // v3.0.0 slice 3.8: clears flash effect

    // --- Tick-based combat engine state (design §1/§4/§6) ---
    QTimer* m_combatTickTimer = nullptr;
    int m_tickIntervalMs = 2000;            // ~2s per combat tick (design §1)
    enum class PendingAction { None, Attack, Defend, Spell, Item, Flee };
    PendingAction m_pending = PendingAction::None;
    int m_pendingTarget = -1;
    bool m_autoAttack = true; // default: whole party auto-fights (no toggle — always on)
    QRandomGenerator m_rng;                 // aggression rolls (seeded at combat start)
    int m_currentCharParticipant = -1;      // combat participant index of the current character (acting player in tick mode)
    int m_activeCharParticipant = -1;     // active/controlling character's participant (switchable in combat)
    int m_activeCharIdx = -1;             // active/controlling character's party index
    float m_tickDt = 0.0f;

    void buildMonsterGroups();                          // group flat monsters by template (Hostile)
    int activePlayerIndex() const;
    int firstLivingMemberOfGroup(int groupIdx) const;
    int firstLivingMonsterInHostileGroup() const;
    bool isMonsterInAnyGroup(int participantIdx) const;
    void provokeMonsterGroupOf(int monsterIdx);         // Slice 6: attacking a group makes it Hostile
    QString resolveCombatTick(bool includePlayerAction = true);
    void startCombatTick();
    void stopCombatTick();
    void onCombatTickTimeout();
    void setPendingAction(PendingAction a, int target = -1);

    // Index of the monster the player has selected, or -1 when none is chosen.
    // Reads the selection list, so it is the same value the Attack button uses.
    int selectedMonsterIndex() const;
    // Select the first living monster (used when nothing is selected, and after
    // the selected monster dies so keyboard-only play keeps working).
    int selectFirstLivingMonster();

    // Short human-readable status for a combat row: "poison 3", "fire 2",
    // "blind", "stunned", "slowed". Empty when the participant is clean.
    // Static and free of UI state so the self-tests can check it directly.
    static QString combatStatusText(const CombatParticipant& p);

    // v3.0.0 slice 3.3: move a party member between the front and back row.
    // Melee only reaches the front, so this is how a caster is protected.
    // Returns the member's new row, or false when the index is not a player.
    bool togglePlayerRow(int participantIndex);

    // v3.0.0 slice 3.8: flash the combat panel red on damage, green on heal.
    // `true` = damage (red), `false` = heal (green). No-op when combatFxEnabled is false.
    void flashCombatFx(bool damage);
    // Is combat visual feedback enabled? Reads game state (default on).
    static bool combatFxEnabled();
    // Current stylesheet of the combat group (for testing flash effects).
    QString combatGroupStyleSheet() const;

    // --- v5.0.0 slice 5.1: hunger is visible ---
    // One party-panel row's text: name, level, HP and hunger.
    // Static and free of UI state so the self-tests can check it directly.
    static QString partyMemberStatusText(const Character& c);
    // The colour a party-panel row is drawn in: red for dead/starving, yellow
    // for low HP or low hunger, green when healthy.
    static QColor partyMemberColor(const Character& c);
    // The message shown when a member crosses into the low-hunger band.
    // Empty when the member is not low.
    static QString hungerWarningMessage(const Character& c);
    // Announce any member that has just crossed into the low-hunger band.
    // Fires once per crossing (not every step) and returns how many were
    // announced. Called after each move.
    int announceHungerWarnings();

    // --- v5.0.0 slice 5.2: eating ---
    // Inventory index of the first food item a party member holds, or -1.
    // Static and UI-free so the self-tests can check it directly.
    static int firstFoodIndex(const Character& c);
    // The active member's first food slot (-1 when none). Public for tests.
    int foodInventoryIndex(int memberIndex) const;
    // Eat the active member's first food item. Returns true when a meal was
    // eaten. Public for tests; also bound to the Eat action and the 'F' key.
    bool eatFromInventory();

    // --- Phase 3: Movement & UI ---
    // Integrated minimap (in the main layout, not a popup)
    QGraphicsView* m_miniMapViewIntegrated = nullptr;
    // Party status panel
    QListWidget* m_partyStatusList = nullptr;
    void updatePartyPanel();
    // v5.0.0 slice 5.1: indices of members already warned about low hunger,
    // so the crossing is announced once rather than every step.
    QSet<int> m_hungerWarned;
    // Auto-backtrack
    void on_backtrackButton_clicked();
    // Diagonal movement
    void moveDiagonalForwardLeft();
    void moveDiagonalForwardRight();
    // --- Phase 4: Torch / Light ---
    void updateTorchState();
    void restForTorch();
    bool torchLit() const;
    int torchFuel() const;
    // Per-tile light level: 0 unexplored/dark, 1 explored but outside the
    // torch, 2 lit by the torch. Used by the minimap/3D shading.
    int lightLevelAt(int x, int y) const;
    // Map generation/management
    // Change all coordinate-based containers to use TilePos
    QSet<TilePos> m_visitedTiles3D; 
    QSet<TilePos> m_obstaclePositions3D;
    QSet<TilePos> m_chutePositions3D;
    QMap<TilePos, QString> m_monsterPositions3D;
    QMap<TilePos, QString> m_treasurePositions3D;
    QSet<QPair<int, int>> m_obstaclePositions;
    void generateRandomObstacles(int obstacleCount, QRandomGenerator& rng);
    void generateStairs(QRandomGenerator& rng); 
    void generateSpecialTiles(int tileCount, QRandomGenerator& rng);
    QPair<int, int> m_stairsUpPosition; 
    QPair<int, int> m_stairsDownPosition; 
    // Special Tile Position Sets (Combined list)
    QSet<QPair<int, int>> m_antimagicPositions; // implemented
    QSet<QPair<int, int>> m_extinguisherPositions; // implemented 
    QSet<QPair<int, int>> m_fogPositions; // implemented
    QSet<QPair<int, int>> m_pitPositions; // implemented
    QSet<QPair<int, int>> m_rotatorPositions; // implemented
    QSet<QPair<int, int>> m_studPositions; // implemented
    QSet<QPair<int, int>> m_chutePositions; // implemeted
    QSet<QPair<int, int>> m_waterPositions; // implemented
    QSet<QPair<int, int>> m_teleporterPositions; // implemented
    QMap<QPair<int, int>, DoorState> m_hiddenDoorPositions;
    // Map data
    // In the private section of DungeonDialog class
    QSet<QPair<int, int>> m_visitedTiles; // Tracks which (x, y) coordinates have been seen
    QMap<QPair<int, int>, QString> m_treasurePositions;
    // Post-combat loot chests (6.4a): tile -> the loot item names inside the
    // chest spawned on defeat. The tile is also marked in m_treasurePositions
    // with "Loot Chest" so the existing Open/Chest flow detects it; the items
    // live here and are awarded (unidentified) when the chest is opened.
    QMap<QPair<int, int>, QStringList> m_lootChests;
    // 6.4e: persistent dropped items on the floor (tile -> item names). The
    // inventory Drop places items here; they persist across leaving/returning
    // and vanish only in hazards (quicksand destroys them). Stepping on a tile
    // with dropped items picks them up (unless the tile is quicksand).
    QMap<QPair<int, int>, QStringList> m_droppedItems;
    QSet<QPair<int, int>> m_quicksandPositions;
    QMap<QPair<int, int>, QString> m_trapPositions;
    // Chest traps (6.4b): tile -> trap type rigged on a chest (post-combat loot
    // chest or room chest). Must be disarmed (Thievery/DisarmTrap, using
    // traps_calculations) before opening; failure triggers the effect instead
    // of awarding the loot. "Charm of Opening" can disarm it instead.
    QMap<QPair<int, int>, QString> m_chestTraps;
    QSet<QPair<int, int>> m_lockedChests;      // chests that need a key
    QMap<QPair<int, int>, QString> m_chestKeys; // chest pos -> key name
    QSet<QPair<int, int>> m_openedChests;      // chests already opened
    FloorChests m_floorChests;                  // canonical chest/loot table; the maps above are projections
    FloorMonsters m_floorMonsters;               // canonical floor-monster table; the map above is a projection
    MonsterEntityId m_combatFloorEntityId = 0;    // floor entity for the current combat tile
    QSet<QPair<int, int>> m_triggeredTraps;
    FloorTraps m_floorTraps;                      // canonical floor-trap table; the maps above are projections
    // v6.2.0 slice 6.2c: lever puzzles. Stepping on a lever requires a skill
    // check; on success it unlocks a linked locked chest (no key needed).
    QSet<QPair<int, int>> m_puzzleLeverPositions;      // lever tiles
    QMap<QPair<int, int>, QPair<int, int>> m_puzzleLeverChest; // lever -> chest
    QSet<QPair<int, int>> m_solvedPuzzles;             // levers already activated
    FloorDoors m_floorDoors;                           // canonical doors/levers/solved; the maps above are projections
    void generatePuzzles(QRandomGenerator& rng);
    void tryActivatePuzzle(const QPair<int, int>& leverPos);
    QMap<QString, QString> m_MonsterAttitude;
    enum class StairDirection {
        Up,
        Down
    };
    // Dead-character corpses on a floor, read from the character save files
    // (isAlive==false, not yet in the city, on this level) -> (x, y).
    QSet<QPair<int, int>> deadBodyPositionsOnFloor(int level) const;
    // Single source of truth for corpses on a floor: dropped bodies + dead
    // characters from their save files. Shared by minimaps and the automap so
    // every map view renders identical things.
    QSet<QPair<int, int>> corpsePositionsOnFloor(int level) const;
    void drawMinimap();
    void handleMovement(int actionIndex);
    void handleSurfaceExit();
    void transitionLevel(StairDirection direction);
    void leaveFloorAndEnterLevel(int nextLevel, bool movingUp = false);
    void tryUseStairs(bool goingUp);
    void storeCurrentFloorSnapshot();
    void rotate(int step);
    void movePlayer(int dx, int dy, int dz);
    // Helper functions
    void logMessage(const QString& message); 
    void spawnMonsters(const QString& monsterType, int count);
    // Wandering helper: retained for deferred/future spawning, but not invoked
    // during exploration in this slice; lairs/boss spawn on level exit.
    void spawnWanderingMonster();
    void spawnLevelMonstersOnLeave();
    void revealAroundPlayer(int x, int y, int z);
    void populateRandomTreasures(int level, int treasureCount, QRandomGenerator& rng);
    void processTreasureOpening();
    void rebuildFloorChests();
    void syncFloorChestsToMaps();
    void syncFloorMonstersToMaps();
    void rebuildEcsFromMaps();
    void syncEcsToFloorMonsters();
    MonsterSpawnEcs& monsterEcs() { return MonsterSpawnEcs::instance(); }
    void ensureMonsterEcsLoaded();
    void despawnCombatMonster();
    bool hasLivingCombatMonster() const;
    void rebuildFloorTraps();
    void syncFloorTrapsToMaps();
    void rebuildFloorDoors();
    void syncFloorDoorsToMaps();
    // 6.4b: apply the effect of a chest trap (teleporter/blackout/fate/
    // item-destroy) when a trapped chest is opened without being disarmed.
    void applyChestTrapEffect(const QPair<int, int>& pos, const QString& trapType);
    void keyPressEvent(QKeyEvent *event) override;
    // Main first-person wireframe view (fills the left panel).
    QGraphicsView* m_graphicsView;
    void fitViewport();
    bool isWallAt(int x, int y);
    bool isWallAtSide(int x, int y, const QString& side);
    void renderWireframeView();
    void drawBrickPattern(const QPolygon& wallPoly, int depth);
    void  drawChute(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB);
    void drawMonster(int d, int xL, int xR, int yB, const QString& monsterName, int groupCount);
    void drawTeleporter(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB);
    void drawSpinner(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB);
    void drawWater(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB);
    void drawAntimagic(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB);

protected:
    void resizeEvent(QResizeEvent *event) override;
};

#endif // DUNGEONDIALOG_H
