#ifndef gameStateManager_H
#define gameStateManager_H

extern "C" {
    #include "lua.h"
    #include "lualib.h"
    #include "lauxlib.h"
}

// Project Includes
#include "src/core/GameConstants.h"
#include "src/core/Endgame.h"
#include "src/core/game_resources.h"
#include "src/dataRegistry.h"
#include "audioManager.h"
#include "fontManager.h"
#include "character.h"

#include <QSettings>
#include <QTcpSocket>
#include <QElapsedTimer>
// Qt Core
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QList>
#include <QMap>
#include <QVariant>
#include <QVariantMap>
#include <QPoint>
#include <QTimer>
#include <QDebug>

// Qt GUI & Widgets
#include <QFont>
#include <QPixmap>
#include <QPainter>
#include <QApplication>
#include <QWidget>

// Qt JSON/IO
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>

// Forward declarations
class PartyManager;


class gameStateManager : public QObject
{
    Q_OBJECT

private:
    void packStateForSaving();   // Pulls live data (Party, Location) into m_gameStateData
    void unpackStateAfterLoading(); // Pushes m_gameStateData values back into live objects
    QPixmap m_fontSpriteSheet;

    // --- Play-time tracking (v3.0.0 slice 3.6) ---
    QElapsedTimer m_playTimeTimer;
    qint64 m_playTimeAccumulatedMs = 0;

    GameConstants::GameMode m_currentMode = GameConstants::GameMode::InCity;
    GameConstants::CityLocation m_currentCityLocation = GameConstants::CityLocation::Street;
    // Use a pointer so the compiler doesn't need to know
    // the exact size of PartyManager yet.
    PartyManager* m_partyManager;
    //int m_currentCharacterIndex = 0; 


    QTcpSocket* m_clientSocket;
    int m_tickCounter = 0;

    lua_State* m_L;
    QTimer* m_luaTimer;

    // The recursive engine that converts Lua data types to Qt data types
    QVariant luaToVariant(lua_State* L, int index);

    // The main public/internal call to get data from a Lua file
    QVariantMap loadLuaTable(const QString& filePath, const QString& tableName);
    void loadGameResources();

    QVariantMap loadRawJsonWithWrapper(const QString& filePath);
    void loadCSVData(const QString& filePath, QList<QVariantMap>& targetList);
    //Helper functions
    void initializeGuildLeaders();
    void initializeRaceAges();
    void initializeGameState();
    void initializeConfinementStock();
    void initializeParty();

    const GameConstants::RaceStat& getStatRef(const GameConstants::RaceStats& race, const QString& statName) const;

    explicit gameStateManager(QObject *parent = nullptr);
    gameStateManager(const gameStateManager&) = delete;
    gameStateManager& operator=(const gameStateManager&) = delete;

    dataRegistry m_registry;
    QVariantMap findRaceMap(const QString& raceName) const;
    GameConstants::RaceStats createRaceFromVariant(const QVariant& data) const;
    QString statusKey(GameConstants::EntityStatus effect) const;

public:

    // Getter for the GameStates list
    QVariantList getGameStates() const { return m_gameStateData.value("GameStates").toList(); }

    // --- Global Gold Accessors ---
    // Get gold for the active character or a specific party member
    int64_t getGold(int characterIndex = -1) const;
    // Set exact gold for the active character or a specific party member
    void setGold(int64_t amount, int characterIndex = -1);
    // Add/remove gold for a specific character (supports negative numbers)
    void addGold(int64_t amount, int characterIndex = -1);
    // Per-character bank gold (Character::M579B). Default falls back to shared BankedGold.
    int64_t getBankGold(int characterIndex = -1) const;
    void setBankGold(int64_t amount, int characterIndex = -1);
    void addBankGold(int64_t amount, int characterIndex = -1);
    // Active character index (falls back to the party's first member).
    int getActiveCharacterIndex() const;
    // Per-character spend with insufficient-funds check.
    bool spendGold(int64_t amount, int characterIndex = -1);

    // Economy ECS surface used by the bank/shop UI and save/load projection.
    QList<HeldItem> getInventory(int characterIndex) const;
    bool depositItem(int characterIndex, int inventoryIndex, QString& reason);
    bool withdrawItem(int characterIndex, int vaultIndex, QString& reason);
    bool partyDepositItems(int activeMember, int& deposited);
    bool partyPoolDeposit(int activeMember, qint64& deposited);

    bool saveFullGameState(const QString& saveName);
    bool loadFullGameState(const QString& saveName);
    void addGameRecord(const GameRecord& record);

    // --- Play-time tracking (v3.0.0 slice 3.6) ---
    // Start the play-time timer. Called when a new game begins.
    void startPlayTime();
    // Stop and persist the accumulated play time.
    void stopPlayTime();
    // Current play time in milliseconds (live).
    qint64 playTimeMs() const;
    // Current play time in seconds (live).
    qint64 playTimeSeconds() const;
    // Play time of the active character in seconds.
    qint64 partyPlayTimeSeconds();
    // New Game Plus cycle count (0 = base game, 1 = NG+1, etc.)
    int getNgPlusLevel() const { return m_gameStateData.value("NGPlusLevel", 0).toInt(); }
    void setNgPlusLevel(int level) { setGameValue("NGPlusLevel", level); }

    // Start a New Game Plus run: keep the party (level, stats, equipment, gold),
    // reset the dungeon, quest chain and play time, and increase NG+ level.
    void startNewGamePlus();

    void checkSettingsFile();
    void initializeResources();
    QPixmap getFontSpriteSheet() const { return m_fontSpriteSheet; }

signals:
    // Emitted when loadFullGameState refuses a save: newer version than this
    // build supports. Carries a user-facing reason string.
    void saveLoadRefused(const QString& saveName, const QString& reason);

public:
    void addItemToInventory(const HeldItem& item);

    // --- Drop / remove ---
    // Remove an item from a character's inventory (drop). Returns false when
    // the index is out of range. Cursed equipped items cannot be dropped.
    bool removeItemFromInventory(int characterIndex, int inventoryIndex, QString& reason);

    // --- Equip / Unequip ---
    bool equipItem(int characterIndex, int inventoryIndex, QString& reason);
    bool unequipItem(int characterIndex, int slotIndex, QString& reason);

    // --- Consumables ---
    bool useConsumable(int characterIndex, int inventoryIndex, QString& effectDescription);

    // --- Item identification ---
    bool identifyItem(int characterIndex, int inventoryIndex, QString& result);

    // --- Cursed items ---
    bool uncurseItem(int characterIndex, int inventoryIndex, QString& result);
    //Character getCurrentCharacter() const;
    //bool hasLivingCharacters() const;
    virtual ~gameStateManager();
    QList<QVariantMap> getMonsterData() const { return m_monsterData; }

    void setGameMode(GameConstants::GameMode newMode);
    void enterLocation(GameConstants::CityLocation location);
    // Helper to get the current state for UI (if needed)
    GameConstants::GameMode currentMode() const { return m_currentMode; }

    QList<Character>& getPartyMembers();
    Party& getParty();
    const QList<Character>& getPC() const;
    bool isActiveCharacterInCity() const;
    void setCurrentMana(int value);
    int getMaxMana() const;
    int getCurrentMana() const;
    QVariantMap getItemStats(const QString& itemName) const;
    Character& getPartyMember(int index);
    bool isWholePartyDead() const;
    int getMonsterXpReward(const QString& monsterName);
    void addExperienceToParty(int totalXp);
    void addExperienceToCharacter(int index, int amount);
    Character getCurrentCharacter() const;
    bool hasLivingCharacters() const;
    int getCurrentCharacterIndex() const { return m_currentCharacterIndex; }
    void setCurrentCharacterIndex(int index) { m_currentCharacterIndex = index; }
    bool savePartyToFile(const QString& filePath);
    bool loadPartyFromFile(const QString& filePath);
    bool addCharacterFromFile(const QString& filePath);
    void addCharacterToParty(const Character& character);
    // Give every living member a starting ration bundle so the first descent
    // is not a guaranteed slow death (slice 5.5).
    void addStartingFoodToParty();
    bool loadLuaScript(const QString& filePath);
    // Strips every Lua capability that can touch the host system (io, package,
    // debug, dofile/loadfile/require, and os.* except date/time). Call once
    // after luaL_openlibs; safe to call twice.
    static void sandboxLua(lua_State* L);
    QString getLuaString(const QString& variableName);
    static gameStateManager* instance();
    bool loadGameConfig(const QString& filePath);
    void refreshUI();
    // --- Race and Stat Definitions ---
    QVector<QString> getAvailableRaces() const;
    int getRaceMin(const QString& raceName, const QString& statName) const;
    int getRaceMax(const QString& raceName, const QString& statName) const;
    int getRaceStart(const QString& raceName, const QString& statName) const {
        for (const auto& race : m_raceDefinitions) {
            if (race.raceName == raceName) return getStatRef(race, statName).start;
        }
        return 1;
    }
    bool isAlignmentAllowed(const QString& raceName, const QString& alignmentName) const {
        for (const auto& race : m_raceDefinitions) {
            if (race.raceName == raceName) {
                if (alignmentName == "Good")    return race.good == GameConstants::AS_Allowed;
                if (alignmentName == "Neutral") return race.neutral == GameConstants::AS_Allowed;
                if (alignmentName == "Evil")    return race.evil == GameConstants::AS_Allowed;
            }
        }
        return false;
    }
    bool isGuildAllowed(const QString& raceName, const QString& guildName) const {
        for (const auto& race : m_raceDefinitions) {
            if (race.raceName == raceName) {
                return race.guildEligibility.value(guildName, GameConstants::AS_Allowed) == GameConstants::AS_Allowed;
            }
        }
        return true;
    }
    void loadRaceDefinitions();
    const QVector<GameConstants::RaceStats>& getRaceDefinitions() const { return m_raceDefinitions; }
    GameConstants::RaceStats getStatsForRace(const QString& raceName) const;
    // --- Font and Rendering ---
    void loadFontSprite(const QString& path);
    void drawCustomText(QPainter* painter, const QString& text, const QPoint& position);
    void setProportionalFont(const QFont& font);
    void setFixedFont(const QFont& font);
    QFont getProportionalFont() const { return fontManager::instance()->proportionalFont(); }
    QFont getFixedFont() const { return fontManager::instance()->fixedFont(); }
    // --- Party and World Objects ---
    struct PlacedItem {
        int level; int x; int y; QString itemName;
    };
    void addPlacedItem(int level, int x, int y, const QString& name) {
        m_placedItems.append({level, x, y, name});
    }
    QList<PlacedItem> getPlacedItems() const { return m_placedItems; }
    QVector<GameConstants::RaceStats> m_raceDefinitions;
    // --- Character Management ---
    void setCharacterGold(int index, qulonglong newGold);
    void updateCharacterGold(int characterIndex, qulonglong amount, bool add = true);
    void updatePartyMemberHP(int index, int newHP);
    // --- Aging and Progression ---
    void incrementPartyAge(int years = 1);
    void processAgingConsequences();
    int getMaxAgeForRace(const QString& raceName) const;
    bool isCharacterPastMaxAge(int index) const;
    static QMap<QString, int> getRaceAgeLimits();
    void addCharacterExperience(qulonglong amount);
    // --- City/Dungeon State ---
    void setInCity(bool inCity) { setGameValue("inCity", inCity); }
    bool isInCity() const { return m_gameStateData.value("inCity", false).toBool(); }
    // --- Data Accessors (M-DATA) ---
    void loadGameData(const QString& filePath);
    void listGameData();
    const QList<QVariantMap>& gameData() const { return m_gameData; }
    void loadSpellData(const QString& filePath);
    const QList<QVariantMap>& spellData() const { return m_spellData; }
    void loadItemData(const QString& filePath);
    const QList<QVariantMap>& itemData() const { return m_itemData; }
    void loadMonsterData(const QString& filePath);
    const QList<QVariantMap>& monsterData() const { return m_monsterData; }
    void loadGeneralStoreData(const QString& filePath);
    const QList<QVariantMap>& generalStoreData() const { return m_generalstoreData; }

    QVariantMap getGame(int index) const {
        return (index >= 0 && index < m_gameData.size()) ? m_gameData[index] : QVariantMap();
    }
    QVariantMap getSpell(int index) const {
        return (index >= 0 && index < m_spellData.size()) ? m_spellData[index] : QVariantMap();
    }
    QVariantMap getItem(int index) const {
        return (index >= 0 && index < m_itemData.size()) ? m_itemData[index] : QVariantMap();
    }
    QVariantMap getMonster(int index) const {
        return (index >= 0 && index < m_monsterData.size()) ? m_monsterData[index] : QVariantMap();
    }
    // --- Inventory and Stock ---
    void incrementStock(const QString& name);
    void decrementStock(const QString& name);
    QMap<QString, int> getConfinementStock() const;

    // Owned monster companions (bought or bound), persisted via the game state.
    QMap<QString, int> getOwnedCompanions() const;
    void addOwnedCompanion(const QString& name, int count = 1);
    bool removeOwnedCompanion(const QString& name, int count = 1);
    int ownedCompanionCount(const QString& name) const;
    void clearOwnedCompanions();

    int getCompanionBindLevel(const QString& name) const;
    bool renewCompanionBind(const QString& name, int cost);
    // Per-companion moral alignment (Good/Neutral/Evil); defaults to Neutral.
    QString getCompanionAlignment(const QString& name) const;
    void setCompanionAlignment(const QString& name, const QString& alignment);
    bool companionAlignmentClashes(const QString& name) const;
    // Companion HP / status (companions are not Character objects; tracked separately).
    int getCompanionHp(const QString& name) const;            // -1 if never tracked (= full)
    void setCompanionHp(const QString& name, int hp);
    uint getCompanionStatus(const QString& name) const;
    void setCompanionStatus(const QString& name, uint flags);
    void healCompanion(const QString& name, int maxHp);        // full HP + clear status/durations; no aging
    int companionMaxHp(const QString& name);                  // max HP from monster data (hits), fallback 300
    // Persisted per-companion status durations (rounds remaining per condition).
    QVariantMap companionStatusDurations(const QString& name) const;  // poison/blind/fire/confusion/slow/stun
    void setCompanionStatusDurations(const QString& name, const QVariantMap& durations);
    // Bind level (0-100). A companion is "broken/hostile" only when bind is
    // explicitly 0; an absent entry (legacy save) counts as intact (friendly).
    void setCompanionBindLevel(const QString& name, int level);
    bool companionBindBroken(const QString& name) const;
    // Revive any companion at 0 HP to full (clears status + durations). Returns count.
    int reviveDownedCompanions();

    // Per-character spell hotkey buffers (slot "1".."9" -> spell name), persisted.
    QMap<QString, QString> getSpellBuffers(const QString& characterName) const;
    void setSpellBuffers(const QString& characterName, const QMap<QString, QString>& slots);
    void clearSpellBuffers();
    void setBankInventory(const QList<HeldItem>& items);
    QList<HeldItem> getBankInventory() const;
    QList<HeldItem> getBankInventory(int characterIndex) const;
    void setCharacterInventory(int characterIndex, const QList<HeldItem>& items);
    bool addItemToCharacter(int characterIndex, const HeldItem& item);
    bool addItemToCharacterByName(int characterIndex, const QString& itemName, QString& reason);
    // --- Persistence ---
    bool loadCharacterFromFile(const QString& characterName);
    bool saveCharacterToFile(int partyIndex);
    // Remove every dead member from the active roster, stashing each body in the
    // morgue (data/saves) first so it can be fetched/raised later.
    void removeDeadFromParty();
    // Revive data/saves/<name>.json and APPEND it to the party (preserving
    // living members) — used by the morgue raise. Does not clear the party.
    bool resurrectCharacterToParty(const QString& name);
    // Move an existing character (data/saves/<name>.json) into the current
    // party, removing it from any other save's party first. False if it is
    // already in the current party or cannot be read.
    bool addExistingCharacterToParty(const QString& name);
    QString currentSaveName() const { return m_currentSaveName; }
    void setCurrentSaveName(const QString& name) { m_currentSaveName = name; }
    //bool verifySaveGame(const QString& characterName);
    //bool repairSaveGame(const QString& characterName);
    void startAutosave(int intervalms = 10000);
    void stopAutosave();
    // --- Global Values System ---
    void setGameValue(const QString& key, const QVariant& value);
    QVariant getGameValue(const QString& key) const;

    // Set dungeon level and track the deepest floor reached. DeepestFloor is
    // what the quest chain reads, so it must update live — not only on save.
    void setDungeonLevel(int level);
    void logGuildAction(const QString& actionDescription);
    // --- Status Flags ---
    // For World Events: setGlobalStatus("WorldOnFire", true);
    void setGlobalStatus(const QString& key, bool active) {
        setGameValue("status_" + key, active);
    }
    bool hasGlobalStatus(const QString& key) const {
        return getGameValue("status_" + key).toBool();
    }
    void setCharacterStatus(int index, GameConstants::EntityStatus effect, bool active);
    bool hasCharacterStatus(int index, GameConstants::EntityStatus effect) const;
    void setStatus(GameConstants::EntityStatus effect, bool active);
    bool hasStatus(GameConstants::EntityStatus effect) const;
    void clearAllStatuses();
    void setCharacterPoisoned(bool isPoisoned);
    bool isCharacterPoisoned() const;
    void setCharacterBlinded(bool isBlinded);
    bool isCharacterBlinded() const;
    void setCharacterOnFire(bool isOnFire);
    bool isCharacterOnFire() const;
    void setIsAlive(int alive) { setGameValue("isAlive", alive); }
    int getIsAlive() const { return m_gameStateData.value("isAlive").toInt(); }
    void setMaxMana(int maxMana) { setGameValue("MaxMana", maxMana); }
    bool spendMana(int cost) {
        int current = getCurrentMana();
        if (current >= cost) {
            setCurrentMana(current - cost);
            return true;
        }
        return false;
    }
    void restoreMana(int amount) {
        setCurrentMana(getCurrentMana() + amount);
    }
    // --- Diagnostics ---
    void performSanityCheck();
    void printAllGameState() const;
    bool areResourcesLoaded() const;
    QString getCraftingRecipeResult(const QString& item1, const QString& item2);

signals:
    void gameValueChanged(const QString& key, const QVariant& value);
    void fontChanged();
    // Text from the multiplayer server, already parsed and never executed.
    void systemMessage(const QString& sender, const QString& message);

public:
    void handleAutosave();

private slots:
    void onLuaTimerTick();
    void onServerDataReceived();

private:
    bool ensureEconomy() const;
    bool syncEconomyFromParty();
    bool syncEconomyToParty();
    int economyIndex(int characterIndex) const;

    int m_currentCharacterIndex = 0;
    mutable bool m_economySynced = false;
    QList<PlacedItem> m_placedItems;
    QString m_currentSaveName = "autosave";
    QVariantMap m_gameStateData;
    QMap<QString, int> m_confinementStock;
    QList<QVariantMap> m_gameData;
    QList<QVariantMap> m_spellData;
    QList<QVariantMap> m_itemData;
    QList<QVariantMap> m_characterData;
    QList<QVariantMap> m_monsterData;
    QList<QVariantMap> m_generalstoreData;
    QList<QVariantMap> m_guildmastersData;
    QList<QVariantMap> m_automapData;
    QList<QVariantMap> m_guildlogsData;
    QList<QVariantMap> m_dungeonstuffData;
    QList<QVariantMap> m_dungeonlayoutData;
    QList<QVariantMap> m_existingpartiesData;
    QList<QVariantMap> m_libraryentriesData;
    QList<QVariantMap> m_hallofrecordsData;
    QList<QVariantMap> m_confinementcreaturesData;

    QTimer *m_autosaveTimer = nullptr;
};

#endif // gameStateManager_H
