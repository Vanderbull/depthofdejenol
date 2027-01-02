#include "gameStateManager.h"
#include "src/ecs/CharacterEcs.h"
#include "src/ecs/PartyEcs.h"
#include "ecs/EconomyEcs.h"
#include "ecs/QuestEcs.h"
#include "src/partymanager/PartyManager.h"
#include "src/core/savegameVersion.h"
#include "src/core/DungeonLevelState.h"
#include "src/core/AgingRules.h"
#include "src/journal_dialog/JournalDialog.h"
#include "src/library_dialog/Library.h"
#include "src/core/Endgame.h"
#include "src/spell_casting/SpellBook.h"
#include "src/items/ItemDatabase.h"

#include "src/version.h"
//#include "fontManager.h"
#include "src/race_data/RaceData.h"
#include <QRandomGenerator>
#include <QApplication>
#include <QMainWindow>
#include <QWidget>

#include <QDebug>
#include <QVariantList>
#include <QVariantMap>
#include <QMapIterator>
#include <QDateTime>
#include <QFile>
#include <QSaveFile>
#include <QTextStream>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDir>
#include <QMetaType>
#include <QPainter>

void gameStateManager::initializeResources() {
    checkSettingsFile();

    // 1. Call the existing static resource loader
    GameResources::loadAllResources();
    
    // 2. Load the shared font sprite sheet (the "small thing" from the previous step)
    m_fontSpriteSheet.load("resources/images/font_spritesheet_transparent.png");

    // 3. Load the spell book
    SpellBook::instance().load("data/spells.json");

    // 4. Mark resources as loaded in the state map
    setGameValue("ResourcesLoaded",true);
    
    qDebug() << "Game resources and Font SpriteSheet initialized by gameStateManager.";
}

gameStateManager* gameStateManager::instance()
{
    // Thread-safe initialization guaranteed by C++11
    static gameStateManager instance;
    return &instance;
}
// --- The Loader Logic ---
bool gameStateManager::loadGameConfig(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open config:" << filePath;
        return false;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) return false;

    QJsonObject root = doc.object();
    m_registry.clear();

    for (auto it = root.begin(); it != root.end(); ++it) {
        QVariant val = it.value().toVariant();
        if (val.typeId() == QMetaType::QVariantList) {
            m_registry.registerData(it.key(), val.toList());
        } else {
            m_registry.registerData(it.key(), QVariantList() << val);
        }
    }

    return loadFullGameState("autosave");
    //return true;
}

void gameStateManager::refreshUI() {
    // Access members via the manager
    auto& members = m_partyManager->currentParty().members;

    if (members.isEmpty()) {
        qDebug() << "refreshUI called: Party is currently empty.";
        return;
    }

    // Use the manager to get the map representation
    QVariantMap partyData = m_partyManager->getPartyAsMap();
    m_gameStateData["Party"] = partyData;

    // --- Gold sync: keep CurrentCharacterGold/PlayerGold in sync with the active
    // character's per-character gold for backward compatibility with UI elements
    // that still bind to these keys. Per-character gold is the single source of truth.
    int partyGold = getGold(getActiveCharacterIndex());
    m_gameStateData["CurrentCharacterGold"] = QVariant::fromValue(static_cast<qulonglong>(partyGold));
    m_gameStateData["PlayerGold"]        = QVariant::fromValue(static_cast<quint64>(partyGold));
    // --- Bank gold sync: ensure BankedGold key exists, and emit change signals
    if (!m_gameStateData.contains("BankedGold")) {
        m_gameStateData["BankedGold"] = QVariant::fromValue(static_cast<qulonglong>(0));
    }
    emit gameValueChanged("BankedGold", m_gameStateData["BankedGold"]);
    emit gameValueChanged("CurrentCharacterGold", m_gameStateData["CurrentCharacterGold"]);
    emit gameValueChanged("PlayerGold", m_gameStateData["PlayerGold"]);

    // --- Effective stats sync: CurrentCharacter* keys for the character sheet ---
    if (!members.isEmpty()) {
        const Character& c = members[0];
        m_gameStateData["CurrentCharacterStrength"]     = c.effectiveStrength();
        m_gameStateData["CurrentCharacterIntelligence"] = c.effectiveIntelligence();
        m_gameStateData["CurrentCharacterWisdom"]       = c.effectiveWisdom();
        m_gameStateData["CurrentCharacterConstitution"] = c.effectiveConstitution();
        m_gameStateData["CurrentCharacterCharisma"]     = c.effectiveCharisma();
        m_gameStateData["CurrentCharacterDexterity"]    = c.effectiveDexterity();
    }

    emit gameValueChanged("party_data", partyData);
    qDebug() << "UI Refreshed with" << members.size() << "characters.";
}
/*
void gameStateManager::refreshUI() {
    QVariantList partyList;
    for (const auto& character : m_PC) {
        partyList.append(character.toMap());
    }
    
    // Update the master list that the UI/QML binds to
    m_gameStateData["Party"] = partyList;
    
    // If you have specific UI elements bound to "CurrentCharacterHP", 
    // update only those two or three global keys here.
    if (!m_PC.isEmpty()) {
        m_gameStateData["CurrentCharacterHP"] = m_PC[0].hp;
        m_gameStateData["isAlive"] = m_PC[0].isAlive;
    }

    emit gameValueChanged("Party", partyList);
}
*/

// Helper to prevent code duplication
QVariantMap gameStateManager::findRaceMap(const QString& raceName) const {
    QVariantList races = m_registry.getData(GameConstants::CAT_RACES);
    for (const QVariant& v : races) {
        QVariantMap map = v.toMap();
        if (map["raceName"].toString() == raceName) return map;
    }
    return QVariantMap();
}

// --- Using the Registry in existing methods ---
int gameStateManager::getRaceMin(const QString& raceName, const QString& statName) const {
    QVariantList races = m_registry.getData(GameConstants::CAT_RACES);
    for (const QVariant& v : races) {
        QVariantMap map = v.toMap();
        if (map["raceName"].toString() == raceName) {
            // Dynamically fetch the stat based on the string name
            // e.g., "Strength" becomes key "str_min"
            QString key = statName.left(3).toLower() + "_min"; 
            return map[key].toInt();
        }
    }
    return 1;
}

// --- Factory Method ---
GameConstants::RaceStats gameStateManager::createRaceFromVariant(const QVariant& data) const {
    QVariantMap map = data.toMap();
    GameConstants::RaceStats s;
    s.raceName = map["raceName"].toString();
    s.maxAge = map["maxAge"].toInt();
    
    // Helper lambda for nested stats
    auto parse = [&](const QString& p) -> GameConstants::RaceStat {
        return { map[p+"_start"].toInt(), map[p+"_min"].toInt(), map[p+"_max"].toInt() };
    };

    s.strength = parse("str");
    s.intelligence = parse("int");
    // ... add other stats (wisdom, dex, etc)
    
    return s;
}

// Add these helper methods
void gameStateManager::incrementStock(const QString& name)
{
    m_confinementStock[name] = m_confinementStock.value(name, 0) + 1;
}

void gameStateManager::decrementStock(const QString& name)
{
    int current = m_confinementStock.value(name, 0);
    if (current > 0) m_confinementStock[name] = current - 1;
}

QMap<QString, int> gameStateManager::getConfinementStock() const
{
    return m_confinementStock;
}

QMap<QString, int> gameStateManager::getOwnedCompanions() const
{
    QMap<QString, int> result;
    const QVariantMap raw = m_gameStateData.value("OwnedCompanions").toMap();
    for (auto it = raw.begin(); it != raw.end(); ++it)
        result.insert(it.key(), it.value().toInt());
    return result;
}

void gameStateManager::addOwnedCompanion(const QString& name, int count)
{
    if (name.isEmpty() || count <= 0)
        return;
    QVariantMap raw = m_gameStateData.value("OwnedCompanions").toMap();
    raw[name] = raw.value(name, 0).toInt() + count;
    setGameValue("OwnedCompanions", QVariant::fromValue(raw));
    // A newly acquired companion starts bound (100); an existing one keeps its
    // (possibly decayed) bind. Absent bind entries read as intact (not broken).
    QVariantMap binds = m_gameStateData.value("CompanionBindLevels").toMap();
    if (!binds.contains(name))
        binds[name] = 100;
    setGameValue("CompanionBindLevels", QVariant::fromValue(binds));
}

bool gameStateManager::removeOwnedCompanion(const QString& name, int count)
{
    if (name.isEmpty() || count <= 0)
        return false;
    QVariantMap raw = m_gameStateData.value("OwnedCompanions").toMap();
    const int current = raw.value(name, 0).toInt();
    if (current <= 0)
        return false;
    const int remaining = current - count;
    if (remaining > 0)
        raw[name] = remaining;
    else
        raw.remove(name);
    setGameValue("OwnedCompanions", QVariant::fromValue(raw));
    return true;
}

int gameStateManager::ownedCompanionCount(const QString& name) const
{
    return m_gameStateData.value("OwnedCompanions").toMap().value(name, 0).toInt();
}

void gameStateManager::clearOwnedCompanions()
{
    m_gameStateData.remove("OwnedCompanions");
}

int gameStateManager::getCompanionBindLevel(const QString& name) const
{
    return m_gameStateData.value("CompanionBindLevels").toMap().value(name, 0).toInt();
}

bool gameStateManager::renewCompanionBind(const QString& name, int cost)
{
    if (name.isEmpty() || cost <= 0)
        return false;
    if (!spendGold(cost))
        return false;
    QVariantMap raw = m_gameStateData.value("CompanionBindLevels").toMap();
    raw[name] = 100;
    setGameValue("CompanionBindLevels", QVariant::fromValue(raw));
    return true;
}

QString gameStateManager::getCompanionAlignment(const QString& name) const
{
    return m_gameStateData.value("CompanionAlignments").toMap().value(name, "Neutral").toString();
}

void gameStateManager::setCompanionAlignment(const QString& name, const QString& alignment)
{
    if (name.isEmpty())
        return;
    QVariantMap raw = m_gameStateData.value("CompanionAlignments").toMap();
    raw[name] = alignment;
    setGameValue("CompanionAlignments", QVariant::fromValue(raw));
}

bool gameStateManager::companionAlignmentClashes(const QString& name) const
{
    const QString charAlign = m_gameStateData.value("CurrentCharacterAlignment").toString();
    const QString effectiveChar = charAlign.isEmpty() ? QStringLiteral("Neutral") : charAlign;
    return getCompanionAlignment(name) != effectiveChar;
}

int gameStateManager::getCompanionHp(const QString& name) const
{
    const QVariantMap raw = m_gameStateData.value("CompanionHp").toMap();
    return raw.contains(name) ? raw.value(name).toInt() : -1;
}

void gameStateManager::setCompanionHp(const QString& name, int hp)
{
    if (name.isEmpty())
        return;
    QVariantMap raw = m_gameStateData.value("CompanionHp").toMap();
    raw[name] = hp;
    setGameValue("CompanionHp", QVariant::fromValue(raw));
}

uint gameStateManager::getCompanionStatus(const QString& name) const
{
    return static_cast<uint>(m_gameStateData.value("CompanionStatus").toMap().value(name, 0).toInt());
}

void gameStateManager::setCompanionStatus(const QString& name, uint flags)
{
    if (name.isEmpty())
        return;
    QVariantMap raw = m_gameStateData.value("CompanionStatus").toMap();
    raw[name] = static_cast<int>(flags);
    setGameValue("CompanionStatus", QVariant::fromValue(raw));
}

void gameStateManager::healCompanion(const QString& name, int maxHp)
{
    if (name.isEmpty())
        return;
    setCompanionHp(name, qMax(0, maxHp));
    setCompanionStatus(name, 0);
    setCompanionStatusDurations(name, {}); // clear per-condition durations
}

QVariantMap gameStateManager::companionStatusDurations(const QString& name) const
{
    if (name.isEmpty())
        return {};
    return m_gameStateData.value("CompanionStatusDurations").toMap().value(name).toMap();
}

void gameStateManager::setCompanionStatusDurations(const QString& name, const QVariantMap& durations)
{
    if (name.isEmpty())
        return;
    QVariantMap byName = m_gameStateData.value("CompanionStatusDurations").toMap();
    byName[name] = durations;
    setGameValue("CompanionStatusDurations", QVariant::fromValue(byName));
}

void gameStateManager::setCompanionBindLevel(const QString& name, int level)
{
    if (name.isEmpty())
        return;
    QVariantMap binds = m_gameStateData.value("CompanionBindLevels").toMap();
    binds[name] = qBound(0, level, 100);
    setGameValue("CompanionBindLevels", QVariant::fromValue(binds));
}

bool gameStateManager::companionBindBroken(const QString& name) const
{
    // Broken only when the bind level is explicitly 0. An absent entry (legacy
    // save / never bound) counts as intact so old saves stay friendly allies.
    const QVariantMap binds = m_gameStateData.value("CompanionBindLevels").toMap();
    return binds.contains(name) && binds.value(name).toInt() <= 0;
}

int gameStateManager::reviveDownedCompanions()
{
    int revived = 0;
    const QMap<QString, int> owned = getOwnedCompanions();
    for (auto it = owned.cbegin(); it != owned.cend(); ++it) {
        const QString& name = it.key();
        if (it.value() <= 0)
            continue;
        if (getCompanionHp(name) == 0) { // tracked at 0 == downed (-1 == never tracked/full)
            setCompanionHp(name, companionMaxHp(name));
            setCompanionStatus(name, 0);
            setCompanionStatusDurations(name, {});
            ++revived;
        }
    }
    return revived;
}

int gameStateManager::companionMaxHp(const QString& name)
{
    for (const QVariantMap& m : getMonsterData()) {
        if (m.value("name").toString() == name) {
            const int hits = m.value("hits", 0).toInt();
            if (hits > 0)
                return hits;
        }
    }
    return 300; // special/unknown companion (e.g. the dungeon-exit ghost hound)
}

QMap<QString, QString> gameStateManager::getSpellBuffers(const QString& characterName) const
{
    QMap<QString, QString> result;
    QVariantMap root = m_gameStateData.value("SpellBuffers").toMap();
    QVariantMap perChar = root.value(characterName).toMap();
    for (auto it = perChar.begin(); it != perChar.end(); ++it)
        result.insert(it.key(), it.value().toString());
    return result;
}

void gameStateManager::setSpellBuffers(const QString& characterName, const QMap<QString, QString>& bufferMap)
{
    QVariantMap root = m_gameStateData.value("SpellBuffers").toMap();
    QVariantMap slotVars;
    for (auto it = bufferMap.begin(); it != bufferMap.end(); ++it)
        slotVars.insert(it.key(), it.value());
    root[characterName] = QVariant::fromValue(slotVars);
    setGameValue("SpellBuffers", QVariant::fromValue(root));
}

void gameStateManager::clearSpellBuffers()
{
    m_gameStateData.remove("SpellBuffers");
}

gameStateManager::gameStateManager(QObject *parent)
    : QObject(parent)
{
    initializeResources();
    m_fontSpriteSheet.load("resources/images/font_spritesheet_transparent.png");

    //loadAllGameResources();
    m_partyManager = new PartyManager(this); // 'this' sets GSM as the parent for memory management
    connect(m_partyManager, &PartyManager::partyUpdated, this, &gameStateManager::refreshUI);

    // 1. Setup Lua (if not already done)
    m_L = luaL_newstate();
    luaL_openlibs(m_L);
    // Close the host escape hatches (io, os.execute, dofile, ...) before any
    // script runs. Everything below relies on this having happened.
    sandboxLua(m_L);

    // Push the build version to Lua. FULL_VERSION already carries its own "v"
    // prefix (e.g. "v642"), so do not add another.
    QString versionStr = QString::fromLatin1(GameConstants::FULL_VERSION);

    lua_pushstring(m_L, versionStr.toUtf8().constData());
    lua_setglobal(m_L, "GameVersion");

    // The human-readable release version (e.g. "2.0.0"), without the build
    // counter. Scripts that show a version to the player use this one.
    lua_pushstring(m_L, QString::fromLatin1(GameConstants::SEMANTIC_VERSION).toUtf8().constData());
    lua_setglobal(m_L, "GameReleaseVersion");


    loadLuaScript("data/scripts/about_info.lua");

    lua_register(m_L, "SetTitle", [](lua_State* L) -> int {
        if (lua_isstring(L, 1)) {
            QString newTitle = QString::fromUtf8(lua_tostring(L, 1));
            qDebug() << "C++: Lua is requesting title change to:" << newTitle;

            const QWidgetList topWidgets = QApplication::topLevelWidgets();
            if (topWidgets.isEmpty()) qDebug() << "C++: No top level widgets found!";

            for (QWidget *widget : topWidgets) {
                // Try casting to QMainWindow
                QMainWindow *mainWin = qobject_cast<QMainWindow *>(widget);
                if (mainWin) {
                    mainWin->setWindowTitle(newTitle);
                    qDebug() << "C++: Found QMainWindow and updated title.";
                    return 0;
                }
                // Fallback: If your main window is just a QWidget and not a QMainWindow
                widget->setWindowTitle(newTitle);
                qDebug() << "C++: Updated title on generic QWidget:" << widget->objectName();
            }
        }
        return 0; 
    });

    // Register C++ functions to Lua
    lua_register(m_L, "GetGold", [](lua_State* L) -> int {
        int64_t gold = gameStateManager::instance()->getGold();
        lua_pushinteger(L, static_cast<lua_Integer>(gold));
        return 1;
    });

    lua_register(m_L, "AddGold", [](lua_State* L) -> int {
        if (lua_isnumber(L, 1)) {
            int64_t amount = static_cast<int64_t>(lua_tointeger(L, 1));
            gameStateManager::instance()->addGold(amount);
        }
        return 0;
    });

    // 2. Setup the Timer
    m_luaTimer = new QTimer(this);
    connect(m_luaTimer, &QTimer::timeout, this, &gameStateManager::onLuaTimerTick);
    
    // Start the timer (10000 ms = 10 seconds)
    m_luaTimer->start(10000); 

    // Inside gameStateManager constructor
    m_clientSocket = new QTcpSocket(this);

    // Connect to the Lua Server
    m_clientSocket->connectToHost("127.0.0.1", 12345);
    connect(m_clientSocket, &QTcpSocket::readyRead, this, &gameStateManager::onServerDataReceived);

    if (m_clientSocket->waitForConnected(1000)) {
        qDebug() << "Connected to Lua Server successfully!";
    } else {
        qDebug() << "Connection to Lua Server failed!";
    }

    qDebug() << "Lua Heartbeat started: Script will run every 10 seconds.";

    fontManager::instance()->setProportionalFont(QFont("Arial", 8));
    fontManager::instance()->setFixedFont(QFont("Courier", 9));

    // If you want to load the sprite sheet at startup:
    fontManager::instance()->loadSpriteSheet("resources/images/font_spritesheet_transparent.png", 
                                             GameConstants::SPRITE_WIDTH, 
                                             GameConstants::SPRITE_HEIGHT, 
                                             GameConstants::KERNING);

    m_autosaveTimer = new QTimer(this);
    connect(m_autosaveTimer, &QTimer::timeout, this, &gameStateManager::handleAutosave);
    // Initialize party members
    initializeParty();
    initializeGameState();
    // You can also initialize a list for the whole party if needed
    initializeConfinementStock();

    // Load monster data from LUA
    loadGameResources();
    // Load monster data from CSV at start
    loadGameData("tools/gamedataconverter/data/MDATA1.js");
    loadSpellData("tools/spellconverter/data/MDATA2.csv");
    loadMonsterData("tools/monsterconverter/data/MDATA5.csv");
    performSanityCheck();
    loadItemData("tools/itemconverter/data/MDATA3.csv");
    loadGeneralStoreData("tools/generalstoreconverter/data/MDATA_Store.csv");
    // Max ages for each race
    initializeRaceAges();
    // Initialize Guild Leaders (Hall of Records)
    initializeGuildLeaders();
    // Initialize race definitions
    m_raceDefinitions = loadRaceData();
    qDebug() << "Loaded" << m_raceDefinitions.size() << "race definitions.";
    qDebug() << "gameStateManager initialized.";
    listGameData();
    m_autosaveTimer->start(30000);
}

void gameStateManager::loadGameData(const QString& filePath) {
    QVariantMap root = loadRawJsonWithWrapper(filePath);
    if (root.isEmpty()) return;

    m_gameData.clear();

    // 1. Handle Version info
    if (root.contains("GameVersion")) {
        m_gameData.append({
            {"DataType", "VersionInfo"},
            {"VersionValue", root["GameVersion"]}
        });
    }

    // 2. Mapping table: { "JSON_Key", "Type_Tag" }
    QMap<QString, QString> typeMappings = {
        {"Guilds", "Guild"},
        {"ItemTypes", "ItemType"},
        {"MonsterTypes", "MonsterType"},
        {"Races", "Race"},
        {"SubItemTypes", "SubItemType"}
    };

    for (auto it = typeMappings.begin(); it != typeMappings.end(); ++it) {
        QVariantList list = root[it.key()].toList();
        for (const QVariant& item : list) {
            QVariantMap map = item.toMap();
            map["DataType"] = it.value(); // Apply the tag
            m_gameData.append(map);
        }
    }

    setGameValue("ResourcesLoaded", true);
    qDebug() << "Total Game Data Entries loaded:" << m_gameData.size();
}

void gameStateManager::loadMonsterData(const QString& filePath) {
    loadCSVData(filePath, m_monsterData);
    // Optional: Keep your specific debug report for monsters here
    if (!m_monsterData.isEmpty()) {
        qDebug() << "First Monster:" << m_monsterData[0]["name"].toString();
    }
}

void gameStateManager::loadSpellData(const QString& filePath) {
    loadCSVData(filePath, m_spellData);
}

void gameStateManager::loadItemData(const QString& filePath) {
    // Keep the legacy QVariantMap list for UI code that still scans it...
    loadCSVData(filePath, m_itemData);

    // ...and build the typed, indexed database alongside it. Everything new
    // should look items up through ItemDatabase.
    ItemDatabase::instance().loadFromCsv(filePath);
}

void gameStateManager::addCharacterExperience(qulonglong amount)
{
    qulonglong currentExp = getGameValue("CurrentCharacterExperience").value<qulonglong>();
    setGameValue("CurrentCharacterExperience", QVariant::fromValue(currentExp + amount));
    qDebug() << "Experience added:" << amount;
}

void gameStateManager::logGuildAction(const QString& actionDescription)
{
    QVariantList logList = m_gameStateData.value("GuildActionLog").toList();
    QString entry = QDateTime::currentDateTime().toString("HH:mm:ss") + " - " + actionDescription;
    logList.append(entry);
    m_gameStateData["GuildActionLog"] = logList;
}

void gameStateManager::printAllGameState() const
{
    qDebug() << "--- START OF GAME STATE DUMP ---";
    QMapIterator<QString, QVariant> i(m_gameStateData);
    while (i.hasNext()) {
        i.next();
        qDebug() << "Key:" << i.key() << " | Value:" << i.value();
    }
    qDebug() << "--- END OF GAME STATE DUMP ---";
}

void gameStateManager::setGameValue(const QString& key, const QVariant& value)
{
    m_gameStateData[key] = value;

    // NOTE: the CurrentCharacter* special-casing was removed in slice 5.4.
    // The live party (getPartyMembers()) is now the single HP source of truth;
    // the CurrentCharacter* keys are no longer written or read by damage,
    // rest, or spell paths.
    
    emit gameValueChanged(key, value);
}

void gameStateManager::setDungeonLevel(int level) {
    setGameValue("DungeonLevel", level);
    // Track deepest floor reached — the quest chain reads this live.
    const int current = getGameValue("DeepestFloor").toInt();
    if (level > current) {
        setGameValue("DeepestFloor", level);
    }
}

// --- Play-time tracking (v3.0.0 slice 3.6) ---
void gameStateManager::startPlayTime() {
    m_playTimeAccumulatedMs = 0;
    m_playTimeTimer.invalidate();
    m_playTimeTimer.start();
    // Ensure the timer is actually valid so playTimeSeconds() returns > 0
    if (!m_playTimeTimer.isValid()) {
        // Fallback: use a static start time if QElapsedTimer fails
        m_playTimeAccumulatedMs = 1;
    }
}

void gameStateManager::stopPlayTime() {
    if (m_playTimeTimer.isValid()) {
        m_playTimeAccumulatedMs += m_playTimeTimer.elapsed();
        m_playTimeTimer.invalidate();
    }
    // Persist the accumulated time to the save data
    setGameValue("PlayTimeSeconds", m_playTimeAccumulatedMs / 1000);
}

qint64 gameStateManager::playTimeMs() const {
    qint64 ms = m_playTimeAccumulatedMs;
    if (m_playTimeTimer.isValid()) {
        ms += m_playTimeTimer.elapsed();
    }
    return ms;
}

qint64 gameStateManager::playTimeSeconds() const {
    return playTimeMs() / 1000;
}

qint64 gameStateManager::partyPlayTimeSeconds() {
    if (getPartyMembers().isEmpty()) return 0;
    return getPartyMembers()[0].playTimeSeconds;
}

QVariant gameStateManager::getGameValue(const QString& key) const
{
    if (key == "HallOfRecords") {
        return QVariant::fromValue(m_hallofrecordsData);
    }
    return m_gameStateData.value(key);
}

bool gameStateManager::areResourcesLoaded() const 
{
    return m_gameStateData.value("ResourcesLoaded").toBool();
}

void gameStateManager::setCharacterPoisoned(bool isP) 
{
    setGameValue("CharacterPoisoned", isP);
    const int active = getActiveCharacterIndex();
    if (active >= 0 && active < m_partyManager->currentParty().members.size())
        setCharacterStatus(active, GameConstants::Poisoned, isP);
}

bool gameStateManager::isCharacterPoisoned() const 
{
    return m_gameStateData.value("CharacterPoisoned").toBool();
}

void gameStateManager::setCharacterBlinded(bool isB)
{
    setGameValue("CharacterBlinded", isB);
    const int active = getActiveCharacterIndex();
    if (active >= 0 && active < m_partyManager->currentParty().members.size())
        setCharacterStatus(active, GameConstants::Blinded, isB);
}

bool gameStateManager::isCharacterBlinded() const 
{
    return m_gameStateData.value("CharacterBlinded").toBool();
}

void gameStateManager::
setCharacterOnFire(bool isOnFire) 
{
    setGameValue("CharacterOnFire", isOnFire);
    const int active = getActiveCharacterIndex();
    if (active >= 0 && active < m_partyManager->currentParty().members.size())
        setCharacterStatus(active, GameConstants::OnFire, isOnFire);
}
bool gameStateManager::isCharacterOnFire() const 
{
    return m_gameStateData.value("CharacterOnFire").toBool();
}
// Unit tests
void gameStateManager::performSanityCheck() 
{
    qDebug() << "[Sanity Check] Verifying Monster Data...";   
    if (m_monsterData.isEmpty()) {
        qCritical() << "FAIL: Monster data is empty!";
        return;
    }
    // Test Case: Check if ID 0 is Goblie (based on your CSV)
    QVariantMap first = getMonster(0);
    if (first["name"].toString() == "Goblie") {
        qDebug() << "PASS: Index 0 is Goblie.";
    } else {
        qWarning() << "FAIL: Index 0 expected 'Goblie', got" << first["name"].toString();
    }
    // Test Case: Check field type conversion
    bool ok;
    int hits = first["hits"].toInt(&ok);
    if (ok && hits > 0) {
        qDebug() << "PASS: 'hits' column is a valid integer (" << hits << ")";
    } else {
        qWarning() << "FAIL: 'hits' column is not a valid integer.";
    }
}

void gameStateManager::setBankInventory(const QList<HeldItem>& items)
{
    if (!ensureEconomy())
        return;
    const auto& members = m_partyManager->currentParty().members;
    const int idx = getActiveCharacterIndex();
    if (idx < 0 || idx >= members.size())
        return;
    if (!EconomyEcs::instance().setMemberVaultInventory(idx, items))
        return;
    syncEconomyToParty();
    refreshUI();
}


QList<HeldItem> gameStateManager::getBankInventory(int characterIndex) const
{
    if (!ensureEconomy())
        return {};
    const auto& members = m_partyManager->currentParty().members;
    if (characterIndex < 0 || characterIndex >= members.size())
        return {};
    return EconomyEcs::instance().bankInventory(characterIndex);
}

QList<HeldItem> gameStateManager::getBankInventory() const
{
    const int idx = getActiveCharacterIndex();
    return getBankInventory(idx);
}

void gameStateManager::setCharacterInventory(int characterIndex, const QList<HeldItem>& items) {
    if (!ensureEconomy())
        return;
    const auto& members = m_partyManager->currentParty().members;
    if (characterIndex < 0 || characterIndex >= members.size())
        return;
    if (!EconomyEcs::instance().setMemberInventory(characterIndex, items))
        return;
    syncEconomyToParty();
    refreshUI();
}
/*
void gameStateManager::setCharacterInventory(int characterIndex, const QStringList& items) 
{
    // 1. Update the actual "Source of Truth" (the struct)
    if (characterIndex >= 0 && characterIndex < m_currentParty.members.size()) {
        m_currentParty.members[characterIndex].inventory = items;
        
        // 2. Update the legacy Map for UI/Signals (if your UI still uses it)
        QVariantList partyList = m_gameStateData["Party"].toList();
        if (characterIndex < partyList.size()) {
            QVariantMap characterMap = partyList[characterIndex].toMap();
            characterMap["Inventory"] = items;
            partyList[characterIndex] = characterMap;
            m_gameStateData["Party"] = partyList;
        }

        // 3. Trigger the refresh to the UI
        refreshUI(); 
        emit gameValueChanged("party_data", m_currentParty.toMap());
    }
}
*/

/*
void gameStateManager::setCharacterInventory(int characterIndex, const QStringList& items) 
{
    QVariantList party = m_gameStateData["Party"].toList();
    if (characterIndex >= 0 && characterIndex < party.size()) {
        QVariantMap character = party[characterIndex].toMap();
        character["Inventory"] = items;
        party[characterIndex] = character;
        m_gameStateData["Party"] = party;
        emit gameValueChanged("Party", m_gameStateData["Party"]);
    }
}
*/

bool gameStateManager::addItemToCharacter(int index, const HeldItem& item) {
    if (!ensureEconomy())
        return false;
    const auto& members = m_partyManager->currentParty().members;
    if (index < 0 || index >= members.size())
        return false;
    if (!EconomyEcs::instance().addItemToMember(index, item))
        return false;
    syncEconomyToParty();
    refreshUI();
    return true;
}

bool gameStateManager::addItemToCharacterByName(int characterIndex, const QString& itemName, QString& reason) {
    HeldItem item;
    item.name = itemName;
    item.identified = true;
    // Fresh item carries a full stack of charges (matches the store's makeHeldItem).
    item.M4ED4 = 1;
    if (const ItemDef* def = ItemDatabase::instance().byName(itemName)) {
        item.M4E97 = static_cast<int16_t>(def->id);
        if (def->charges > 0) item.M4ED4 = static_cast<int16_t>(def->charges);
    } else {
        reason = QString("Unknown item: %1").arg(itemName);
        return false;
    }
    addItemToCharacter(characterIndex, item);
    reason = QString("Gave %1 to character %2.").arg(itemName).arg(characterIndex);
    return true;
}

/*
void gameStateManager::addItemToCharacter(int characterIndex, const QString& itemName) 
{
    QVariantList party = m_gameStateData["Party"].toList();
    if (characterIndex >= 0 && characterIndex < party.size()) {
        QVariantMap character = party[characterIndex].toMap();
        // Use QVariantList for internal storage to match QVariant compatibility
        QStringList inventory = character["Inventory"].toStringList(); 
        inventory.append(itemName);
        character["Inventory"] = inventory;
        party[characterIndex] = character;
        m_gameStateData["Party"] = party;
        emit gameValueChanged("Party", m_gameStateData["Party"]);
    }
}
*/

void gameStateManager::updateCharacterGold(int characterIndex, qulonglong amount, bool add) {
    Q_UNUSED(characterIndex);
    // Redirect to the active character's per-character gold (shared party gold removed).
    int active = getActiveCharacterIndex();
    if (add) {
        addGold(static_cast<int>(amount), active);
    } else {
        addGold(-static_cast<int>(amount), active);
    }
    refreshUI();
}

/*
void gameStateManager::updateCharacterGold(int characterIndex, qulonglong amount, bool add) 
{
    QVariantList party = m_gameStateData["Party"].toList();
    if (characterIndex >= 0 && characterIndex < party.size()) {
        QVariantMap character = party[characterIndex].toMap();
        qulonglong currentGold = character["CurrentCharacterGold"].toULongLong();
        
        if (add) currentGold += amount;
        else currentGold = (amount > currentGold) ? 0 : currentGold - amount;

        character["CurrentCharacterGold"] = QVariant::fromValue(currentGold);
        party[characterIndex] = character;
        m_gameStateData["Party"] = party;
        emit gameValueChanged("Party", m_gameStateData["Party"]);
    }
}
*/
bool gameStateManager::loadCharacterFromFile(const QString& filePath) {
    if (!filePath.endsWith(".json")) {
        qWarning() << "Only .json character files are supported:" << filePath;
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning() << "Could not open character file:" << filePath;
        return false;
    }

    QByteArray data = file.readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    file.close();

    if (doc.isNull() || !doc.isObject()) {
        qWarning() << "Character file is corrupted or not valid JSON:" << filePath;
        return false;
    }

    QVariantMap characterMap = doc.toVariant().toMap();
    if (characterMap.isEmpty()) {
        qWarning() << "Character file is empty:" << filePath;
        return false;
    }

    Character newChar;
    newChar.loadFromMap(characterMap);
    if (newChar.inventory.isEmpty()) {
        HeldItem rations;
        rations.name = "Rations";
        if (const ItemDef* def = ItemDatabase::instance().byName("Rations")) {
            rations.M4E97 = static_cast<int16_t>(def->id);
        }
        newChar.inventory.append(rations);
    }
    newChar.status = GameConstants::Normal;

    // Replace the party wholesale; PartyManager/PartyEcs resets the roster and
    // re-seeds member entities from the replacement projection.
    Party replacement;
    replacement.members.append(newChar);
    if (!m_partyManager->loadPartyFromMap(replacement.toMap(), 0)) {
        qWarning() << "loadCharacterFromFile: failed to seed replacement party";
        return false;
    }

    // Sync UI bindings
    setGameValue("CurrentCharacterName", newChar.name);
    setGameValue("isAlive", newChar.isAlive ? 1 : 0);

    setCurrentCharacterIndex(0);
    refreshUI();
    return hasLivingCharacters();
}



bool gameStateManager::saveCharacterToFile(int partyIndex)
{
    // Use PartyManager as the single source of truth — m_gameStateData["Party"]
    // may be stale if refreshUI() has not run since the last change.
    auto& members = m_partyManager->currentParty().members;
    if (partyIndex < 0 || partyIndex >= members.size()) return false;

    QVariantMap character = members[partyIndex].toMap();
    QString characterName = character["Name"].toString();

    // This condition triggers your error message
    if (characterName.isEmpty() || characterName == "Empty Slot") {
        qWarning() << "Save aborted: Slot is empty.";
        return false;
    }

    QDir dir;
    if (!dir.exists("data/saves/")) {
        dir.mkpath("data/saves/");
    }

    QString filename = QString("data/saves/char_%1.json").arg(characterName);
    QFile file(filename);
    if (!file.open(QIODevice::WriteOnly)) return false;

    QJsonDocument doc(QJsonObject::fromVariantMap(character));
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    qDebug() << "Successfully saved character:" << characterName;
    return true;
}

void gameStateManager::removeDeadFromParty()
{
    auto& members = m_partyManager->currentParty().members;
    // Iterate backwards so removals do not invalidate pending indices. Each dead
    // body is re-stashed in the morgue (idempotent overwrite) before removal.
    for (int i = members.size() - 1; i >= 0; --i) {
        if (members[i].isAlive) continue;
        saveCharacterToFile(i);
        if (!m_partyManager->removeMember(i)) {
            qWarning() << "removeDeadFromParty: failed removing member" << i;
            return;
        }
    }
    syncEconomyFromParty();
    refreshUI();
}

bool gameStateManager::resurrectCharacterToParty(const QString& name)
{
    QString path = "data/saves/char_" + name + ".json";
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return false;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) return false;

    Character c;
    c.loadFromMap(doc.toVariant().toMap());
    // Revive in memory...
    c.isAlive = true;
    c.hp = c.maxHp > 0 ? c.maxHp : 10;
    c.dungeonLevel = 0;
    c.dungeonX = 17;
    c.dungeonY = 12;
    c.status = GameConstants::Normal;
    if (c.inventory.isEmpty()) {
        HeldItem rations;
        rations.name = "Rations";
        if (const ItemDef* def = ItemDatabase::instance().byName("Rations"))
            rations.M4E97 = static_cast<int16_t>(def->id);
        c.inventory.append(rations);
    }
    // ...and persist the revival so the morgue no longer lists the body.
    QFile wf(path);
    if (wf.open(QIODevice::WriteOnly | QIODevice::Truncate))
        wf.write(QJsonDocument(QJsonObject::fromVariantMap(c.toMap())).toJson(QJsonDocument::Indented));
    wf.close();

    // Append to the party — living members are preserved (unlike loadCharacterFromFile).
    if (!m_partyManager->addMember(c, true))
        return false;
    syncEconomyFromParty();
    refreshUI();
    return true;
}

bool gameStateManager::addExistingCharacterToParty(const QString& name)
{
    // Load the character from its file.
    const QString charPath = "data/saves/char_" + name + ".json";
    QFile cf(charPath);
    if (!cf.open(QIODevice::ReadOnly)) return false;
    QJsonDocument cdoc = QJsonDocument::fromJson(cf.readAll());
    cf.close();
    if (!cdoc.isObject()) return false;
    Character c;
    c.loadFromMap(cdoc.toVariant().toMap());
    if (c.name.isEmpty()) return false;

    // Already in the current party?
    for (const Character& m : m_partyManager->currentParty().members)
        if (m.name == c.name) return false;

    // Remove the character from every OTHER save (move, not duplicate).
    // If removing it empties that save (no party members left anywhere in it),
    // delete the save file. The current save is skipped here: it receives the
    // character below via the in-memory party + save.
    const QString currentSave = m_currentSaveName + ".json";
    QDir saves("data/saves/");
    if (saves.exists()) {
        for (const QString& sf : saves.entryList({"*.json"}, QDir::Files)) {
            if (sf == currentSave) continue;
            const QString spath = "data/saves/" + sf;
            QFile sf2(spath);
            if (!sf2.open(QIODevice::ReadOnly)) continue;
            QJsonDocument sdoc = QJsonDocument::fromJson(sf2.readAll());
            sf2.close();
            if (!sdoc.isObject()) continue;
            QJsonObject root = sdoc.object();
            bool changed = false;
            auto stripFrom = [&](QJsonObject& partyObj) {
                QJsonArray members = partyObj.value("Members").toArray();
                QJsonArray kept;
                for (const auto& v : members) {
                    if (v.toObject().value("Name").toString() == c.name) changed = true;
                    else kept.append(v);
                }
                partyObj["Members"] = kept;
            };
            if (root.contains("Party") && root["Party"].isObject()) {
                QJsonObject party = root["Party"].toObject();
                stripFrom(party);
                root["Party"] = party;
            }
            if (root.contains("GameStates") && root["GameStates"].isArray()) {
                QJsonArray states = root["GameStates"].toArray();
                for (int i = 0; i < states.size(); ++i) {
                    QJsonObject st = states[i].toObject();
                    if (st.contains("Party") && st["Party"].isObject()) {
                        QJsonObject party = st["Party"].toObject();
                        stripFrom(party);
                        st["Party"] = party;
                        states[i] = st;
                    }
                }
                root["GameStates"] = states;
            }
            if (!changed) continue;
            // Does the save still have any party member (top-level or any GameStates)?
            auto partyHasMembers = [](const QJsonObject& partyObj) {
                return !partyObj.value("Members").toArray().isEmpty();
            };
            bool anyMembers = false;
            if (root.contains("Party") && root["Party"].isObject()
                && partyHasMembers(root["Party"].toObject())) {
                anyMembers = true;
            }
            if (!anyMembers && root.contains("GameStates") && root["GameStates"].isArray()) {
                for (const auto& v : root["GameStates"].toArray()) {
                    const QJsonObject st = v.toObject();
                    if (st.contains("Party") && st["Party"].isObject()
                        && partyHasMembers(st["Party"].toObject())) {
                        anyMembers = true;
                        break;
                    }
                }
            }
            if (!anyMembers) {
                // No party members left -> the save is empty, remove it.
                QFile::remove(spath);
            } else {
                QSaveFile out(spath);
                if (out.open(QIODevice::WriteOnly)) {
                    out.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
                    out.commit();
                }
            }
        }
    }

    // Append to the current party (in memory) and persist the current save.
    if (!m_partyManager->addMember(c, true))
        return false;
    syncEconomyFromParty();
    packStateForSaving();
    saveFullGameState(m_currentSaveName);
    return true;
}

// Example of how to correctly update HP in the Game State
void gameStateManager::updatePartyMemberHP(int index, int newHP) 
{
    auto& members = m_partyManager->currentParty().members;
    if (index < 0 || index >= members.size())
        return;
    Character& c = members[index];
    c.hp = qMax(0, newHP);
    CharacterEcs::instance().setPartyMember(m_partyManager->currentParty(), index, c);
    // Keep the persisted game-state projection in step with the live Party/ECS.
    m_gameStateData["Party"] = m_partyManager->getPartyAsMap();
    refreshUI();
}

void gameStateManager::listGameData() {
    // Remove the () and the instance() call
    QList<QVariantMap> dataList = m_gameData; 

    qDebug() << "--- START m_gameData LOG ---";
    for (int i = 0; i < dataList.size(); ++i) {
        qDebug() << "Record" << i + 1 << ":" << dataList.at(i);
    }
}

void gameStateManager::startAutosave(int intervalms) {
    if (m_autosaveTimer) {
        m_autosaveTimer->start(intervalms);
        qDebug() << "Autosave started with interval:" << intervalms << "ms";
    }
}

void gameStateManager::stopAutosave() {
    if (m_autosaveTimer) m_autosaveTimer->stop();
}

void gameStateManager::handleAutosave() {
    qDebug() << "Triggering periodic autosave...";

    // Check if a character is actually loaded before saving
    QString currentHero = getGameValue("CurrentCharacterName").toString();
    if (currentHero.isEmpty() || currentHero == "Empty Slot") {
        return;
    }

    qDebug() << "Autosaving character:" << currentHero;

    // Sync the live UI/Game values to the Party structure first
    refreshUI();

    // Save the full game state (party + inventory + everything)
    if (saveFullGameState("autosave")) {
        qDebug() << "Autosave successful.";
    } else {
        qWarning() << "Autosave failed!";
    }
}

// 1. Static helper for the raw data
QMap<QString, int> gameStateManager::getRaceAgeLimits()
{
    return {
        {"Human", 100}, {"Elf", 400}, {"Giant", 225},
        {"Gnome", 300}, {"Dwarf", 275}, {"Ogre", 265},
        {"Morloch", 175}, {"Osiri", 325}, {"Troll", 285}
    };
}

int gameStateManager::getMaxAgeForRace(const QString& raceName) const
{
    // Check dynamic state first (e.g., m_gameStateData["MaxHumanAge"])
    QString key = QString("Max%1Age").arg(raceName);
    if (m_gameStateData.contains(key)) {
        return m_gameStateData.value(key).toInt();
    }
    
    // Fallback to the constants you provided
    static const QMap<QString, int> defaultAges = {
        {"Human", 100}, {"Elf", 400}, {"Giant", 225},
        {"Gnome", 300}, {"Dwarf", 275}, {"Ogre", 265},
        {"Morloch", 175}, {"Osiri", 325}, {"Troll", 285}
    };
    return defaultAges.value(raceName, 100); 
}

bool gameStateManager::isCharacterPastMaxAge(int index) const
{
    if (index < 0 || index >= m_partyManager->currentParty().members.size()) return false;

    const Character& c = m_partyManager->currentParty().members.at(index);
    int maxAge = getMaxAgeForRace(c.race); // Now resolves!
    
    return (c.age >= maxAge); // Now resolves!
}

void gameStateManager::incrementPartyAge(int years)
{
    // 1. Update the internal Character structs (m_PC)
    for (int i = 0; i < m_partyManager->currentParty().members.size(); ++i) {
        if (m_partyManager->currentParty().members[i].name != "Empty Slot") {
            m_partyManager->currentParty().members[i].age += years;
        }
    }

    // 2. Sync changes back to the QVariantMap for the UI
    QVariantList partyList = m_gameStateData["Party"].toList();
    for (int i = 0; i < partyList.size(); ++i) {
        QVariantMap characterMap = partyList[i].toMap();
        if (characterMap["Name"].toString() != "Empty Slot") {
            characterMap["Age"] = m_partyManager->currentParty().members[i].age;
            partyList[i] = characterMap;
        }
    }
    
    // 3. Update master state and notify UI
    m_gameStateData["Party"] = partyList;
    emit gameValueChanged("Party", partyList);

    // 4. Update the "CurrentCharacterAge" global value if index 0 changed

    qDebug() << "The party has aged by" << years << "year(s).";
    
    // 5. Check if anyone died of natural causes
    processAgingConsequences();
}

void gameStateManager::processAgingConsequences() {
    if (m_partyManager->currentParty().members.isEmpty()) return;

    // Delegate to AgingRules, which is the single definition of how aging works
    // (race-specific decay threshold and max age, with death at max age). This
    // used to be duplicated here with a hardcoded `age > 70` and a flat 10%
    // chance, which meant the tested rules were dead and an untested copy ran.
    bool changed = false;
    QStringList messages;
    QList<int> oldAgeDeathIndices;

    for (int memberIdx = 0; memberIdx < m_partyManager->currentParty().members.size(); ++memberIdx) {
        Character& pc = m_partyManager->currentParty().members[memberIdx];
        if (pc.name == "Empty Slot") continue;
        if (!pc.isAlive) continue;

        // incrementPartyAge already advanced the age; here we only apply the
        // consequences (decay / death) without aging again.
        const QStringList events = AgingRules::applyYearOfAging(pc, 0);
        if (!events.isEmpty()) {
            CharacterEcs::instance().setPartyMember(m_partyManager->currentParty(),
                memberIdx, pc);
            changed = true;
            messages += events;

            // Death by old age is a real death: the body goes to the Morgue
            // (i.e. the character file is saved dead) and the journal records it.
            if (!pc.isAlive) {
                const QString msg = events.join(QStringLiteral(" "));
                JournalDialog::addEntry(QStringLiteral("Exploration"),
                    QStringLiteral("%1").arg(msg));
                oldAgeDeathIndices.append(memberIdx);
            }
        }
    }

    for (const QString& m : messages) {
        qDebug() << "Aging:" << m;
    }

    // Save the bodies of anyone who just died of old age so the Morgue sees them.
    // refreshUI() first: saveCharacterToFile reads m_gameStateData["Party"], which
    // is synced from the party structs there.
    if (!oldAgeDeathIndices.isEmpty()) {
        refreshUI();
        for (int idx : oldAgeDeathIndices) {
            saveCharacterToFile(idx);
        }
    }

    if (changed) {
        emit gameValueChanged("party_data", m_partyManager->getPartyAsMap());
    }
}

void gameStateManager::setProportionalFont(const QFont& font) {
    // Simply delegate to the specialized manager
    fontManager::instance()->setProportionalFont(font);
}

void gameStateManager::setFixedFont(const QFont& font) {
    fontManager::instance()->setFixedFont(font);
}
void gameStateManager::loadFontSprite(const QString& path) {
    fontManager::instance()->loadSpriteSheet(path, 
                                             GameConstants::SPRITE_WIDTH, 
                                             GameConstants::SPRITE_HEIGHT, 
                                             GameConstants::KERNING);
}

void gameStateManager::drawCustomText(QPainter* painter, const QString& text, const QPoint& position) {
    // gameStateManager no longer calculates rows/cols! 
    // It just tells the fontManager to do it.
    fontManager::instance()->drawSpriteText(painter, text, position);
}

void gameStateManager::loadRaceDefinitions() {
    m_raceDefinitions = {
        // Human
        {"Human", 100, 3, {4,4,17}, {4,4,18}, {4,4,18}, {6,6,17}, {5,5,18}, {6,6,18}, 
         GameConstants::AS_Allowed, GameConstants::AS_Allowed, GameConstants::AS_Allowed, {}},
        // Elf
        {"Elf", 400, 7, {3,3,15}, {7,7,20}, {7,7,20}, {3,3,16}, {3,3,18}, {3,3,18}, 
         GameConstants::AS_Allowed, GameConstants::AS_Allowed, GameConstants::AS_NotAllowed, {}},
        // ... (Add the rest of the races from your RaceData.cpp here)
    };

    // After loading the list, you can initialize your game state map 
    // using the dynamic data instead of hardcoded numbers:
    for(const auto& race : m_raceDefinitions) {
        m_gameStateData[race.raceName + "MaxAge"] = race.maxAge;
    }
}

GameConstants::RaceStats gameStateManager::getStatsForRace(const QString& raceName) const {
    for (const auto& stats : m_raceDefinitions) {
        if (stats.raceName == raceName) return stats;
    }
    return {}; // Return empty if not found
}
const GameConstants::RaceStat& gameStateManager::getStatRef(const GameConstants::RaceStats& race, const QString& statName) const {
    if (statName == "Strength")     return race.strength;
    if (statName == "Intelligence") return race.intelligence;
    if (statName == "Wisdom")       return race.wisdom;
    if (statName == "Constitution") return race.constitution;
    if (statName == "Charisma")     return race.charisma;
    return race.dexterity;
}

QVector<QString> gameStateManager::getAvailableRaces() const {
    QVector<QString> names;
    for (const auto& race : m_raceDefinitions) {
        names.append(race.raceName);
    }
    return names;
}

void gameStateManager::initializeGuildLeaders()
{
    QVariantList guildLeadersList;

    // Helper lambda to package the data into a QVariantMap
    auto addLeader = [&](QString ach, QString name, QString date, QVariant val, QString unit) {
        QVariantMap record;
        record["Achievement"] = ach;
        record["Name"] = name;
        record["Date"] = date;
        record["RecordValue"] = val;
        record["RecordUnit"] = unit;
        guildLeadersList.append(record);
    };

    // The legacy records
    addLeader("Strongest", "Goch", "4/15/2001", 25, "Strength");
    addLeader("Smartest", "Tuadar", "5/9/2001", 25, "Intelligence");
    addLeader("Wisest", "Tuadar", "11/24/2000", 25, "Wisdom");
    addLeader("Healthiest", "Spore", "5/17/2002", 22, "Constitution");
    addLeader("Most Attractive", "Tuadar", "4/17/2001", 23, "Charisma");
    addLeader("Quickest", "Healer", "5/17/2002", 27, "Dexterity");
    addLeader("Deadliest Creature Defeated", "Healer", "5/17/2002", "Giant Leech", "Creature");
    addLeader("Most Experienced Explorer", "Crashland", "5/17/2002", QVariant::fromValue((qulonglong)1322451), "Total Experience");
    addLeader("Wealthiest Explorer", "Tuadar", "5/14/2001", QVariant::fromValue((qulonglong)1022531528), "Gold in the Bank");
    addLeader("Master of Fighting", "Morgul", "Original RecordHolder", 17, "Fighting Skill");
    addLeader("Master of Magic", "Spore", "5/16/2002", 17, "Spell Knowledge & Power");
    addLeader("Master of Thieving", "Healer", "5/17/2002", 22, "Thieving Skill");

    // Store it in the master game state
    m_gameStateData["GuildLeaders"] = guildLeadersList;
}

void gameStateManager::initializeRaceAges()
{
    QVariantList MaxRaceAgesList;

    // Helper lambda to package the data into a QVariantMap
    auto addRaceAge = [&](QString raceName, QVariant val) {
        QVariantMap record;
        record["Race"] = raceName;
        record["Age"] = val;
        MaxRaceAgesList.append(record);
    };

    addRaceAge("Human",100);
    addRaceAge("Elf",400);
    addRaceAge("Giant",225);
    addRaceAge("Gnome",300);
    addRaceAge("Dwarf",275);
    addRaceAge("Ogre",265);
    addRaceAge("Morloch",175);
    addRaceAge("Osiri",325);
    addRaceAge("Troll",285);

    m_gameStateData["MaxRaceAge"] = MaxRaceAgesList;

    // Max ages for each race
    //m_gameStateData["MaxHumanAge"] = 100;
    //m_gameStateData["MaxElfAge"] = 400;
    //m_gameStateData["MaxGiantAge"] = 225;
    //m_gameStateData["MaxGnomeAge"] = 300;
    //m_gameStateData["MaxDwarfAge"] = 275;
    //m_gameStateData["MaxOgreAge"] = 265;
    //m_gameStateData["MaxMorlochAge"] = 175;
    //m_gameStateData["MaxOsiriAge"] = 325;
    //m_gameStateData["MaxTrollAge"] = 285;
}

void gameStateManager::initializeGameState()
{
    QVariantList GameStateList;

    // Helper lambda to package the data into a QVariantMap
    auto addGameStateString = [&](QVariant resourcesLoaded, QVariant inCity) {
        QVariantMap record;
        record["ResourcesLoaded"] = resourcesLoaded;
        record["inCity"] = inCity;
        record["ActiveCharacterIndex"] = 0;
        record["CurrentCharacterSex"] = GameConstants::SEX_OPTIONS.at(0);
        record["CurrentCharacterStatPointsLeft"] = GameConstants::DEFAULT_STAT_POINTS;
        record["CurrentCharacterHP"] = 50;
	record["CurrentCharacterLevel"] = 1;
	record["CurrentCharacterAge"] = 16;
	record["CurrentCharacterExperience"] = QVariant::fromValue((qulonglong)0);
	record["CurrentCharacterGold"] = QVariant::fromValue((qulonglong)1500);
	record["CurrentMana"] = 50;
	record["MaxMana"] = 50;
	// --- Empty Character Identity ---
	record["CurrentCharacterName"] = "";
	record["CurrentCharacterRace"] = "";
	record["CurrentCharacterGuild"] = "";
	// --- Base Stats ---
	record["CurrentCharacterStrength"] = 0;
	record["CurrentCharacterIntelligence"] = 0;
	record["CurrentCharacterWisdom"] = 0;
	record["CurrentCharacterConstitution"] = 0;
	record["CurrentCharacterCharisma"] = 0;
	record["CurrentCharacterDexterity"] = 0;
	// --- World & Progression ---
	record["PlayerScore"] = 0;
	record["DungeonLevel"] = 1;
	record["DungeonX"] = 17;
	record["DungeonY"] = 12;
	record["BankedGold"] = QVariant::fromValue((qulonglong)0);
	record["BankInventory"] = QStringList();
	record["GhostHoundPending"] = false;
	record["GuildActionLog"] = QVariantList();
        // --- Global Status States ---
        record["CharacterPoisoned"] = false;
        record["CharacterBlinded"] = false;
        record["CharacterDiseased"] = false;
        record["isAlive"] = 1;
        record["GameVersion"] = "Version 0.0";
	record["Party"] = m_partyManager->getPartyAsMap();

        GameStateList.append(record);
    };

    addGameStateString(false,false);

    m_gameStateData["GameStates"] = GameStateList;

    // --- Initial UI/Location State ---
//    m_gameStateData["ResourcesLoaded"] = false;
//    m_gameStateData["inCity"] = false;
    //m_gameStateData["ActiveCharacterIndex"] = 0;
    // --- Current Character Defaults ---
//    m_gameStateData["CurrentCharacterSex"] = GameConstants::SEX_OPTIONS.at(0);
    //m_gameStateData["CurrentCharacterAlignment"] = GameConstants::ALIGNMENT_NAMES.at(GameConstants::DEFAULT_ALIGNMENT_INDEX);
//    m_gameStateData["CurrentCharacterStatPointsLeft"] = GameConstants::DEFAULT_STAT_POINTS;
//    m_gameStateData["CurrentCharacterHP"] = 50;
//    m_gameStateData["MaxCharacterHP"] = 50;
//    m_gameStateData["CurrentCharacterLevel"] = 1;
    //m_gameStateData["CurrentCharacterAge"] = 16;
//    m_gameStateData["CurrentCharacterExperience"] = QVariant::fromValue((qulonglong)0);
//    m_gameStateData["CurrentCharacterGold"] = QVariant::fromValue((qulonglong)1500);
//    m_gameStateData["CurrentMana"] = 50;
//    m_gameStateData["MaxMana"] = 50;

    // --- Empty Character Identity ---
//    m_gameStateData["CurrentCharacterName"] = "";
//    m_gameStateData["CurrentCharacterRace"] = "";
//    m_gameStateData["CurrentCharacterGuild"] = "";

    // --- Base Stats ---
//    m_gameStateData["CurrentCharacterStrength"] = 0;
//    m_gameStateData["CurrentCharacterIntelligence"] = 0;
//    m_gameStateData["CurrentCharacterWisdom"] = 0;
//    m_gameStateData["CurrentCharacterConstitution"] = 0;
//    m_gameStateData["CurrentCharacterCharisma"] = 0;
//    m_gameStateData["CurrentCharacterDexterity"] = 0;

    // --- World & Progression ---
//    m_gameStateData["PlayerScore"] = 0;
//    m_gameStateData["DungeonLevel"] = 1;
//    m_gameStateData["DungeonX"] = 17;
//    m_gameStateData["DungeonY"] = 12;
//    m_gameStateData["BankedGold"] = QVariant::fromValue((qulonglong)0);
//    m_gameStateData["BankInventory"] = QStringList();
//    m_gameStateData["GhostHoundPending"] = false;
//    m_gameStateData["GuildActionLog"] = QVariantList();

    // --- Global Status States ---
//    m_gameStateData["CharacterPoisoned"] = false;
//    m_gameStateData["CharacterBlinded"] = false;
//    m_gameStateData["CharacterDiseased"] = false;
//    m_gameStateData["isAlive"] = 1;
}

void gameStateManager::initializeConfinementStock() {
    // Starting stock for the confinement area
    m_confinementStock.clear();
    m_confinementStock.insert("Kobold", 1);
    m_confinementStock.insert("Orc", 1);
    m_confinementStock.insert("Clean-Up", 1);
    m_confinementStock.insert("Black Bear", 1);
    m_confinementStock.insert("Giant Owl", 1);
    m_confinementStock.insert("Giant Spider", 1);
    m_confinementStock.insert("Giant Centipede", 1);
    m_confinementStock.insert("Zombie", 1);
    m_confinementStock.insert("Footpad", 1);
    m_confinementStock.insert("Gredlan Rogue", 1);
    m_confinementStock.insert("Ghost hound", 0);
    m_confinementStock.insert("Skeleton", 0);
}

void gameStateManager::initializeParty() {
    m_partyManager->clearParty();
    for (int i = 0; i < GameConstants::MAX_PARTY_SIZE; ++i) {
        QVariantMap character;
        character["Name"] = "Empty Slot";
        character["Level"] = 0;
        character["Experience"] = 0;
        character["HP"] = 0;
        character["MaxHP"] = 0;
        character["CurrentCharacterGold"] = 1500;
        character["Race"] = "Human";
        character["Age"] = 16;
        character["Strength"] = 0;
        character["Intelligence"] = 0;
        character["Wisdom"] = 0;
        character["Constitution"] = 0;
        character["Charisma"] = 0;
        character["Dexterity"] = 0;

        character["Poisoned"] = 0;
        character["Blinded"] = 0;
        character["Diseased"] = 0;
        character["isAlive"] = 0;
        character["Inventory"] = QStringList();

        // 1. Convert the character data into the actual Character struct and add
        // to the party through PartyEcs (membership + member entity).
        Character c;
        c.loadFromMap(character);
        if (!m_partyManager->addMember(c, false)) {
            qWarning() << "initializeParty: failed adding empty slot" << i;
            return;
        }
    }
    // Ensure the 'party' QVariantList is populated with four empty slots.
    // This is also kept in sync by packStateForSaving() on save.
    m_gameStateData["Party"] = m_partyManager->getPartyAsMap();

    emit gameValueChanged("party_data", m_partyManager->getPartyAsMap());

    syncEconomyFromParty();
}

void gameStateManager::loadCSVData(const QString& filePath, QList<QVariantMap>& targetList)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Could not open CSV file:" << filePath;
        return;
    }

    targetList.clear();
    QTextStream in(&file);
    
    if (in.atEnd()) return;

    // 1. Parse Headers
    QString headerLine = in.readLine();
    QStringList headers = headerLine.split(',');
    for (QString& header : headers) header = header.trimmed();

    // 2. Parse Rows
    while (!in.atEnd()) {
        QString line = in.readLine();
        if (line.trimmed().isEmpty()) continue;

        QStringList fields = line.split(',');
        
        if (fields.size() >= headers.size()) {
            QVariantMap entry;
            for (int i = 0; i < headers.size(); ++i) {
                entry[headers[i]] = fields[i].trimmed();
            }
            targetList.append(entry);
        }
    }
    file.close();
    qDebug() << "Loaded" << targetList.size() << "entries from" << filePath;
}

QVariantMap gameStateManager::loadRawJsonWithWrapper(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Could not open file:" << filePath;
        return QVariantMap();
    }

    QString fileContent = file.readAll();
    file.close();

    // Find the JSON boundaries
    int firstBrace = fileContent.indexOf('{');
    int lastBrace = fileContent.lastIndexOf('}');
    
    if (firstBrace == -1 || lastBrace == -1) {
        qWarning() << "File structure invalid (no JSON found):" << filePath;
        return QVariantMap();
    }

    QString jsonString = fileContent.mid(firstBrace, (lastBrace - firstBrace) + 1);
    QJsonDocument doc = QJsonDocument::fromJson(jsonString.toUtf8());
    
    if (doc.isNull() || !doc.isObject()) {
        qWarning() << "Failed to create JSON object from:" << filePath;
        return QVariantMap();
    }

    return doc.object().toVariantMap();
}

QVariant gameStateManager::luaToVariant(lua_State* L, int index) {
    int type = lua_type(L, index);
    
    switch (type) {
        case LUA_TNUMBER:
            return lua_tonumber(L, index);
        case LUA_TSTRING:
            return QString::fromUtf8(lua_tostring(L, index));
        case LUA_TBOOLEAN:
            return (bool)lua_toboolean(L, index);
        case LUA_TTABLE: {
            QVariantMap map;
            QVariantList list;
            bool isArray = true;
            int n = 0;

            lua_pushnil(L); // Start iteration
            while (lua_next(L, index < 0 ? index - 1 : index) != 0) {
                // Determine if this looks like an array (numeric keys 1, 2, 3...)
                if (isArray) {
                    if (lua_type(L, -2) == LUA_TNUMBER) {
                        n++;
                        if (lua_tonumber(L, -2) != n) isArray = false;
                    } else {
                        isArray = false;
                    }
                }
                
                QVariant val = luaToVariant(L, -1);
                if (!isArray) {
                    QString key = QString::fromUtf8(lua_tostring(L, -2));
                    map[key] = val;
                } else {
                    list.append(val);
                }
                lua_pop(L, 1); // Remove value, keep key for next iteration
            }
            return isArray ? QVariant(list) : QVariant(map);
        }
        default:
            return QVariant();
    }
}

QVariantMap gameStateManager::loadLuaTable(const QString& filePath, const QString& tableName) {
    qDebug() << "Attempting to load Lua from:" << QDir::current().absoluteFilePath(filePath);

    lua_State* L = luaL_newstate();
    luaL_openlibs(L);

    if (luaL_dofile(L, filePath.toUtf8().constData()) != LUA_OK) {
        qWarning() << "LUA ERROR (File):" << lua_tostring(L, -1);
        lua_close(L);
        return QVariantMap();
    }

    lua_getglobal(L, tableName.toUtf8().constData());
    
    // Safety check: Is it actually a table?
    if (!lua_istable(L, -1)) {
        qWarning() << "LUA ERROR: Table" << tableName << "not found in" << filePath;
        lua_close(L);
        return QVariantMap();
    }

    // Convert the Lua table to a QVariant (This will be a QVariantList for your Monsters)
    QVariant result = luaToVariant(L, -1);
    lua_close(L);

    // This ensures that back in loadGameResources, monsterData["Monsters"] exists.
    QVariantMap finalMap;
    finalMap.insert(tableName, result); 
    return finalMap;
}

void gameStateManager::loadGameResources() {
    qDebug() << "--- Global Resource Load Started ---";
    // Define what we want to load: { "Lua_File_Path", "Table_Name", "DataType_Tag", "Target_List_Pointer" }
    struct ResourceJob {
        QString path;
        QString table;
        QString tag;
        QList<QVariantMap>* target;
    };

    QVector<ResourceJob> jobs = {
        {"data/MonsterData.lua", "Monsters", "MonsterType", &m_monsterData},
        // You can add more here as you convert them:
        // {"data/ItemData.lua", "Items", "ItemType", &m_itemData},
    };

    for (const auto& job : jobs) {
        QVariantMap data = loadLuaTable(job.path, job.table);
        
        if (data.contains(job.table)) {
            job.target->clear();
            QVariantList rawList = data[job.table].toList();

            for (const QVariant& item : rawList) {
                QVariantMap m = item.toMap();
                m["DataType"] = job.tag; // Tag it so the engine knows what it is
                job.target->append(m);
            }
            qDebug() << "Loaded" << job.target->size() << job.tag << "entries.";
        } else {
            qWarning() << "Failed to load" << job.tag << "from" << job.path;
        }
    }

    setGameValue("ResourcesLoaded", true);
    qDebug() << "--- Global Resource Load Complete ---";
}


void gameStateManager::onLuaTimerTick() {

    if (!hasLivingCharacters()) {
        qDebug() << "Timer Tick: No living characters found. Skipping logic.";
        return; 
    }
    // 1. Run your existing local heartbeat script
    if (luaL_dofile(m_L, "data/scripts/heartbeat.lua") != LUA_OK) {
        qWarning() << "LUA ERROR:" << lua_tostring(m_L, -1);
    }

    // 2. Send a "Tick" message to the Lua Server
    if (m_clientSocket->state() == QAbstractSocket::ConnectedState) {
        m_tickCounter++;
        
        // The server.lua expects a line (ending in \n)
        QString message = QString("Tick #%1 from %2\n")
                            .arg(m_tickCounter)
                            .arg(m_partyManager->currentParty().members.isEmpty() ? "UnknownHero" : m_partyManager->currentParty().members[0].name);
        
        m_clientSocket->write(message.toUtf8());
        m_clientSocket->flush(); // Ensure data is sent immediately
    }
}

void gameStateManager::sandboxLua(lua_State* L) {
    if (!L) return;

    // 1. Drop whole libraries that can reach the host system.
    static const char* const kHostLibs[] = { "io", "package", "debug", nullptr };
    for (int i = 0; kHostLibs[i]; ++i) {
        lua_pushnil(L);
        lua_setglobal(L, kHostLibs[i]);
    }

    // 2. Drop the file-loading entry points. The engine loads its own scripts
    //    through luaL_dofile in C++, so scripts never need these.
    static const char* const kFileFuncs[] = {
        "dofile", "loadfile", "require", "load", "loadstring", nullptr
    };
    for (int i = 0; kFileFuncs[i]; ++i) {
        lua_pushnil(L);
        lua_setglobal(L, kFileFuncs[i]);
    }

    // 3. Keep only the harmless half of the `os` table. The shipped heartbeat
    //    script uses os.date/os.time; everything that executes, spawns, reads or
    //    writes must go, or a script (or an injected string) can shell out.
    lua_getglobal(L, "os");
    if (lua_istable(L, -1)) {
        static const char* const kDangerousOs[] = {
            "execute", "exit", "remove", "rename", "tmpname", "getenv", "setlocale",
            nullptr
        };
        for (int i = 0; kDangerousOs[i]; ++i) {
            lua_pushnil(L);
            lua_setfield(L, -2, kDangerousOs[i]);
        }
    }
    lua_pop(L, 1);
}

void gameStateManager::onServerDataReceived() {
    // Messages from the multiplayer server are DATA, never code.
    //
    // This used to hand the raw bytes to luaL_dostring(), which meant anything
    // that could reach the socket (the bundled server binds 0.0.0.0, so that is
    // the whole LAN) could run arbitrary Lua in the client. Parse a fixed
    // message set instead and re-emit the text; nothing here is executed.
    while (m_clientSocket->canReadLine()) {
        const QByteArray line = m_clientSocket->readLine().trimmed();
        if (line.isEmpty()) continue;

        const QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isNull() || !doc.isObject()) {
            // Not one of ours — log it and move on. Never interpreted.
            qDebug() << "Server said (unrecognised, ignored):" << line;
            continue;
        }

        const QJsonObject obj = doc.object();
        const QString type = obj.value("type").toString();

        if (type == "chat") {
            emit systemMessage(obj.value("sender").toString(),
                               obj.value("message").toString());
        } else if (type == "player_join") {
            emit systemMessage("", QString("%1 has entered the city.")
                                       .arg(obj.value("username").toString()));
        } else if (type == "player_leave") {
            emit systemMessage("", QString("%1 has left the city.")
                                       .arg(obj.value("username").toString()));
        } else {
            qDebug() << "Server message of unhandled type:" << type;
        }
    }
}

QString gameStateManager::statusKey(GameConstants::EntityStatus effect) const {
    switch(effect) {
        case GameConstants::Poisoned: return "status_poisoned";
        case GameConstants::Blinded:  return "status_blinded";
        case GameConstants::OnFire:   return "status_onfire";
        case GameConstants::Alive:    return "isAlive";
        default: return "status_unknown";
    }
}

void gameStateManager::setStatus(GameConstants::EntityStatus effect, bool active) {
    setGameValue(statusKey(effect), active);
}

bool gameStateManager::hasStatus(GameConstants::EntityStatus effect) const {
    return getGameValue(statusKey(effect)).toBool();
}

void gameStateManager::setCharacterStatus(int index, GameConstants::EntityStatus effect, bool active) {
    if (index < 0 || index >= m_partyManager->currentParty().members.size()) return;

    Character& c = m_partyManager->currentParty().members[index];
    if (active)
        c.addStatus(effect);
    else
        c.removeStatus(effect);
    // Keep the legacy EntityStatuses mirror in step with the ECS/statusFlags owner.
    c.status.setFlag(effect, active);
    CharacterEcs::instance().setPartyMember(m_partyManager->currentParty(), index, c);

    // Notify UI that the party state has changed
    emit gameValueChanged("party_data", m_partyManager->getPartyAsMap());
}

/*
void gameStateManager::setCharacterStatus(int index, GameConstants::EntityStatus effect, bool active) {
    if (index < 0 || index >= m_PC.size()) return;

    if (active) {
        // This now works because status is EntityStatuses (QFlags)
        m_PC[index].status |= effect; 
    } else {
        // .setFlag is a member of QFlags, which we just enabled
        m_PC[index].status.setFlag(effect, false);
    }
    
    emit gameValueChanged("party_status_updated", index);
}
*/

QString gameStateManager::getLuaString(const QString& variableName) {
    if (!m_L) return QString();

    // Push the global variable onto the Lua stack
    lua_getglobal(m_L, variableName.toUtf8().constData());
    
    if (lua_isstring(m_L, -1)) {
        QString result = QString::fromUtf8(lua_tostring(m_L, -1));
        lua_pop(m_L, 1); // Clean up stack
        return result;
    }
    
    lua_pop(m_L, 1);
    return QString();
}

bool gameStateManager::loadLuaScript(const QString& filePath) {
    if (!m_L) return false;

    if (luaL_dofile(m_L, filePath.toUtf8().constData()) != LUA_OK) {
        qWarning() << "Lua Error:" << lua_tostring(m_L, -1);
        lua_pop(m_L, 1); // Remove error message
        return false;
    }
    
    qDebug() << "Successfully loaded Lua script:" << filePath;
    return true;
}

void gameStateManager::addCharacterToParty(const Character& character) {
    if (!m_partyManager->addMember(character, false))
        return;

    // Notify the UI by sending the whole party map
    // This replaces the old way of updating the 'party' QVariantList
    emit gameValueChanged("party_data", m_partyManager->getPartyAsMap());
    
    qDebug() << "Added" << character.name << "to the party. Total size:" << m_partyManager->currentParty().members.size();
}

void gameStateManager::addStartingFoodToParty() {
    // Two rations per living member so the first descent is playable, not a
    // guaranteed slow death (slice 5.5). Resolve the item ID from the same
    // database the store uses, and seed charges so each is a real stack.
    ItemDatabase& db = ItemDatabase::instance();
    const ItemDef* def = db.byName("Rations");
    for (auto& c : m_partyManager->currentParty().members) {
        if (!c.isAlive) continue;
        HeldItem ration;
        ration.name = "Rations";
        ration.identified = true;
        if (def) {
            ration.M4E97 = static_cast<int16_t>(def->id);
            ration.M4ED4 = def->charges > 0 ? static_cast<int16_t>(def->charges) : 1;
        } else {
            ration.M4ED4 = 1;
        }
        c.inventory << ration;
    }
}

bool gameStateManager::savePartyToFile(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) return false;

    // Use the Party struct's built-in toMap()
    QVariantMap data = m_partyManager->getPartyAsMap();
    
    QJsonDocument doc = QJsonDocument::fromVariant(data);
    file.write(doc.toJson());
    file.close();
    return true;
}

bool gameStateManager::loadPartyFromFile(const QString& filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) return false;

    // Use the Party struct's built-in loadFromMap()
    //m_currentParty.loadFromMap(doc.toVariant().toMap());
    if (!m_partyManager->loadPartyFromMap(doc.toVariant().toMap(), 0))
        return false;

    // Refresh the UI/QML layer
    emit gameValueChanged("party_data", m_partyManager->getPartyAsMap());
    syncEconomyFromParty();
    return true;
}


bool gameStateManager::addCharacterFromFile(const QString& filePath) {
    if (!filePath.endsWith(".json")) {
        qWarning() << "Only .json character files are supported:" << filePath;
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;

    QByteArray data = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) return false;

    QVariantMap characterMap = doc.toVariant().toMap();
    if (characterMap.isEmpty()) return false;

    Character newChar;
    newChar.loadFromMap(characterMap);
    newChar.status = GameConstants::Normal;
    if (!m_partyManager->addMember(newChar, false)) {
        qWarning() << "Party is full or add failed; character not added:" << filePath;
        return false;
    }

    emit gameValueChanged("party_data", m_partyManager->getPartyAsMap());
    syncEconomyFromParty();
    return true;
}

bool gameStateManager::hasLivingCharacters() const {
    // 1. Safety check: If the party list itself is empty, no one is living.
    if (m_partyManager->currentParty().members.isEmpty()) {
        return false;
    }

    // 2. Iterate through the members of the struct
    for (const Character &character : m_partyManager->currentParty().members) {
        
        // 3. Define "Living" criteria:
        // - Name is not the default "Empty Slot"
        // - currentHP is greater than 0
        // - Status is 0 (assuming 0 = Healthy/Alive in your system)
        if (character.name != "Empty Slot" &&
            character.hp > 0 &&
            character.isAlive)
        {
            return true; // We found at least one living hero!
        }
    }

    // 4. If the loop finishes without returning, everyone is dead or gone.
    return false;
}

Character gameStateManager::getCurrentCharacter() const {
    const auto& members = m_partyManager->currentParty().members;
    if (members.isEmpty()) return Character();
    const int idx = getActiveCharacterIndex();
    if (idx >= 0 && idx < members.size())
        return members[idx];
    return members.front();
}
/*
void gameStateManager::addExperienceToParty(int totalXp) {
    if (m_currentParty.members.isEmpty()) return;

    // Filter for living members only
    QList<int> livingIndices;
    for (int i = 0; i < m_currentParty.members.size(); ++i) {
        if (m_currentParty.members[i].isAlive) {
            livingIndices.append(i);
        }
    }

    if (livingIndices.isEmpty()) return;

    int xpPerMember = totalXp / livingIndices.size();
    for (int index : livingIndices) {
        addExperienceToCharacter(index, xpPerMember);
    }
}
*/

void gameStateManager::addExperienceToCharacter(int index, int amount) {
    auto& members = m_partyManager->currentParty().members;

    if (index < 0 || index >= members.size()) return;

    // Update the struct via the manager's data
    members[index].experience += amount;

    // Keep "PlayerExperience" (read by DungeonDialog's XP label) in sync with
    // the party's living members' total experience.
    quint64 totalXp = 0;
    for (const Character& c : members) {
        if (c.isAlive) totalXp += static_cast<quint64>(c.experience);
    }
    setGameValue("PlayerExperience", totalXp);

    // Level Up Check
    int nextLevelThreshold = members[index].level * 1000;
    if (members[index].experience >= nextLevelThreshold) {
        members[index].level++;
        qDebug() << members[index].name << "leveled up to" << members[index].level;
    }
    CharacterEcs::instance().setPartyMember(m_partyManager->currentParty(), index, members[index]);
    refreshUI();
}

Character& gameStateManager::getPartyMember(int index) {
    return m_partyManager->getMember(index);
}

void gameStateManager::addExperienceToParty(int totalXp) {
    m_partyManager->addExperienceToParty(totalXp);
}

bool gameStateManager::isWholePartyDead() const {
    return m_partyManager->isWholePartyDead();
}

/*
Character& gameStateManager::getPartyMember(int index) {
    // Safety check to prevent crashing if index is out of bounds
    if (index >= 0 && index < m_currentParty.members.size()) {
        return m_currentParty.members[index];
    }
    return m_currentParty.members[0]; 
}
*/

/*
bool gameStateManager::isWholePartyDead() const {
    for (const auto& member : m_currentParty.members) {
        if (member.isAlive) return false;
    }
    return true;
}
*/

QVariantMap gameStateManager::getItemStats(const QString& itemName) const {
    // Prefer the typed database: one indexed lookup instead of a linear scan.
    if (const ItemDef* def = ItemDatabase::instance().byName(itemName)) {
        return ItemDatabase::toVariantMap(*def);
    }

    // Fall back to the raw CSV rows (covers anything loaded before the
    // database, e.g. shop-only items).
    for (const QVariantMap& item : m_itemData) {
        if (item["name"].toString() == itemName) {
            return item;
        }
    }
    return QVariantMap(); // Return empty if not found
}


// --- gameStateManager.cpp ---

QList<Character>& gameStateManager::getPartyMembers() {
    return m_partyManager->currentParty().members;
}

Party& gameStateManager::getParty() {
    return m_partyManager->currentParty();
}

const QList<Character>& gameStateManager::getPC() const {
    return m_partyManager->currentParty().members;
}

/*
bool gameStateManager::isActiveCharacterInCity() const {
    auto& members = m_partyManager->currentParty().members;
    if (members.isEmpty()) return true;
    
    int idx = m_currentCharacterIndex;
    if (idx >= 0 && idx < members.size()) {
        return members[idx].DungeonLevel == 0;
    }
    return members[0].DungeonLevel == 0;
}
*/
void gameStateManager::setCurrentMana(int value) {
    auto& members = m_partyManager->currentParty().members;
    const int idx = getActiveCharacterIndex();
    if (idx >= 0 && idx < members.size()) {
        members[idx].mana = value;
        CharacterEcs::instance().setPartyMember(m_partyManager->currentParty(),
            idx, members[idx]);
        refreshUI();
    }
}

int gameStateManager::getMaxMana() const {
    const auto& members = m_partyManager->currentParty().members;
    const int idx = getActiveCharacterIndex();
    if (idx >= 0 && idx < members.size())
        return members[idx].maxMana;
    return 0;
}

int gameStateManager::getCurrentMana() const {
    const auto& members = m_partyManager->currentParty().members;
    const int idx = getActiveCharacterIndex();
    if (idx >= 0 && idx < members.size())
        return members[idx].mana;
    return 0;
}

bool gameStateManager::isActiveCharacterInCity() const {
    const auto& members = m_partyManager->currentParty().members;
    if (members.isEmpty()) return true;

    const int idx = getActiveCharacterIndex();
    if (idx >= 0 && idx < members.size()) {
        return members[idx].dungeonLevel == 0;
    }
    return members.front().dungeonLevel == 0;
}
void gameStateManager::setGameMode(GameConstants::GameMode newMode) {
    if (m_currentMode == newMode) return;
    m_currentMode = newMode;
    // Architect's Note: When mode changes, we often need to swap UI pages
    qDebug() << "Game Mode changed to:" << static_cast<int>(newMode);
}

void gameStateManager::enterLocation(GameConstants::CityLocation location) {
    if (m_currentCityLocation == location) return;
    m_currentCityLocation = location;
    m_gameStateData["currentLocation"] = static_cast<int>(location);
    // Emit a signal so the rest of the app knows the location changed
    emit gameValueChanged("currentLocation", static_cast<int>(location));
    qDebug() << "Player entered:" << static_cast<int>(location);
}

void gameStateManager::addItemToInventory(const HeldItem& item) {
    if (!ensureEconomy())
        return;
    const auto& members = m_partyManager->currentParty().members;
    const int idx = getActiveCharacterIndex();
    if (idx < 0 || idx >= members.size())
        return;
    if (!EconomyEcs::instance().addItemToMember(idx, item))
        return;
    syncEconomyToParty();
    refreshUI();
    qDebug() << "Added" << item.name << "to inventory. New count:"
             << EconomyEcs::instance().inventory(idx).size();
}

bool gameStateManager::removeItemFromInventory(int characterIndex, int inventoryIndex, QString& reason) {
    if (!ensureEconomy()) {
        reason = "Economy unavailable.";
        return false;
    }
    const auto& members = m_partyManager->currentParty().members;
    if (characterIndex < 0 || characterIndex >= members.size()) {
        reason = "Invalid character.";
        return false;
    }

    const auto& inventory = EconomyEcs::instance().inventory(characterIndex);
    if (inventoryIndex < 0 || inventoryIndex >= inventory.size()) {
        reason = "Invalid inventory slot.";
        return false;
    }

    const QString itemName = inventory[inventoryIndex].name;
    if (const ItemDef* def = ItemDatabase::instance().byName(itemName)) {
        if (def->cursed) {
            reason = QString("%1 is cursed and cannot be dropped.").arg(itemName);
            return false;
        }
    }

    if (!EconomyEcs::instance().removeItemFromMember(characterIndex, inventoryIndex, reason)) {
        if (reason.isEmpty())
            reason = "Failed to remove item.";
        return false;
    }
    syncEconomyToParty();
    refreshUI();
    return true;
}

bool gameStateManager::equipItem(int characterIndex, int inventoryIndex, QString& reason) {
    if (!ensureEconomy()) {
        reason = "Economy unavailable.";
        return false;
    }

    const auto& members = m_partyManager->currentParty().members;
    if (characterIndex < 0 || characterIndex >= members.size()) {
        reason = "Invalid character index.";
        return false;
    }

    const auto isGuildMember = [this, characterIndex](const QString& guild) {
        const auto& members = m_partyManager->currentParty().members;
        return characterIndex >= 0 && characterIndex < members.size()
               && members[characterIndex].guildLevel(guild) > 0;
    };

    const Character& source = members[characterIndex];
    const EquipStats stats{source.strength, source.intelligence, source.wisdom,
                          source.constitution, source.charisma, source.dexterity};

    if (!EconomyEcs::instance().equipMemberItem(characterIndex, inventoryIndex, reason,
                                               isGuildMember,
                                               [stats]() { return stats; }))
        return false;

    if (!syncEconomyToParty()) {
        reason = "Failed to refresh party projection.";
        return false;
    }
    refreshUI();
    return true;
}

bool gameStateManager::unequipItem(int characterIndex, int slotIndex, QString& reason) {
    if (!ensureEconomy()) {
        reason = "Economy unavailable.";
        return false;
    }

    if (!EconomyEcs::instance().unequipMemberSlot(characterIndex, slotIndex, reason))
        return false;

    if (!syncEconomyToParty()) {
        reason = "Failed to refresh party projection.";
        return false;
    }
    refreshUI();
    return true;
}

bool gameStateManager::useConsumable(int characterIndex, int inventoryIndex, QString& effectDescription) {
    auto& members = m_partyManager->currentParty().members;
    if (characterIndex < 0 || characterIndex >= members.size()) {
        effectDescription = "Invalid character index.";
        return false;
    }
    bool ok = members[characterIndex].useConsumable(inventoryIndex, effectDescription);
    if (ok) {
        syncEconomyFromParty();
        refreshUI();
    }
    return ok;
}

bool gameStateManager::identifyItem(int characterIndex, int inventoryIndex, QString& result) {
    auto& members = m_partyManager->currentParty().members;
    if (characterIndex < 0 || characterIndex >= members.size()) {
        result = "Invalid character index.";
        return false;
    }
    auto& inv = members[characterIndex].inventory;
    if (inventoryIndex < 0 || inventoryIndex >= inv.size()) {
        result = "Invalid inventory index.";
        return false;
    }
    if (inv[inventoryIndex].identified) {
        result = "Item is already identified.";
        return false;
    }
    inv[inventoryIndex].identified = true;
    Library::recordItemIdentified(inv[inventoryIndex].name, inv[inventoryIndex].M4E97);
    result = QString("Identified: %1").arg(inv[inventoryIndex].name);
    syncEconomyFromParty();
    refreshUI();
    return true;
}

bool gameStateManager::uncurseItem(int characterIndex, int inventoryIndex, QString& result) {
    auto& members = m_partyManager->currentParty().members;
    if (characterIndex < 0 || characterIndex >= members.size()) {
        result = "Invalid character index.";
        return false;
    }
    auto& inv = members[characterIndex].inventory;
    if (inventoryIndex < 0 || inventoryIndex >= inv.size()) {
        result = "Invalid inventory index.";
        return false;
    }
    const ItemDef* def = ItemDatabase::instance().byName(inv[inventoryIndex].name);
    if (!def || !def->cursed) {
        result = "Item is not cursed.";
        return false;
    }
    // Uncurse: clear the cursed flag by renaming (strip "Cursed " prefix).
    QString cleanName = inv[inventoryIndex].name;
    cleanName.remove("Cursed ", Qt::CaseInsensitive);
    cleanName.remove("(Cursed)", Qt::CaseInsensitive);
    cleanName = cleanName.trimmed();
    inv[inventoryIndex].name = cleanName;
    // Update ID from the clean name.
    if (const ItemDef* cleanDef = ItemDatabase::instance().byName(cleanName)) {
        inv[inventoryIndex].M4E97 = static_cast<int16_t>(cleanDef->id);
    }
    result = QString("Uncursed: %1").arg(cleanName);
    syncEconomyFromParty();
    refreshUI();
    return true;
}

// Move from LoadingScreen to gameStateManager
void gameStateManager::checkSettingsFile() {
    QSettings settings("src/game_settings.ini", QSettings::IniFormat);
    bool configOK = settings.contains("Graphics/ResolutionWidth");
    setGameValue("ConfigIntegrityOK", configOK);
}

bool gameStateManager::saveFullGameState(const QString& saveName) {
    // 1. Ensure the directory exists
    QDir dir;
    if (!dir.exists("data/saves/")) {
        dir.mkpath("data/saves/");
    }

    // 2. Prepare the data (Sync live objects to the map)
    packStateForSaving();

    // 3. Write atomically via QSaveFile. QFile::rename() refuses to overwrite an
    //    existing destination, so the old write-to-.tmp-then-rename approach
    //    failed on every save after the first one (e.g. the periodic autosave,
    //    which targets the same path over and over). QSaveFile writes to a
    //    temporary file and atomically replaces the target on commit().
    QString filePath = QString("data/saves/%1.json").arg(saveName);
    QSaveFile file(filePath);

    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "Failed to create save file:" << filePath << file.errorString();
        return false;
    }

    // 4. Convert the QVariantMap to JSON and write
    QJsonDocument doc = QJsonDocument::fromVariant(m_gameStateData);
    if (file.write(doc.toJson()) < 0) {
        qWarning() << "Failed to write save file:" << filePath << file.errorString();
        file.cancelWriting();
        return false;
    }

    // 5. Atomic replace (commit closes the file and renames the temp over target)
    if (!file.commit()) {
        qWarning() << "Failed to commit save file:" << filePath << file.errorString();
        return false;
    }

    qDebug() << "Full game state saved to:" << filePath;
    return true;
}

bool gameStateManager::loadFullGameState(const QString& saveName) {
    QFile file("data/saves/" + saveName + ".json");
    if (!file.open(QIODevice::ReadOnly)) return false;

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    // Guard against a truncated or empty save wiping all live state.
    if (doc.isNull() || doc.isEmpty()) {
        qWarning() << "Save file is not valid JSON:" << saveName;
        return false;
    }
    QVariantMap loaded = doc.toVariant().toMap();
    if (loaded.isEmpty()) {
        qWarning() << "Save file has no data:" << saveName;
        return false;
    }

    // Refuse a save written by a newer build. Loading it would silently
    // truncate fields this build does not know about.
    const int saveVer = SavegameVersion::versionOf(loaded);
    if (!SavegameVersion::isLoadable(saveVer)) {
        qWarning() << "Refusing to load save" << saveName << ": version"
                   << saveVer << "is newer than this build (max"
                   << SavegameVersion::MAX_LOADABLE_VERSION << ")";
        emit saveLoadRefused(saveName,
            QString("Sparfilen är skapad av en nyare version (v%1). "
                    "Uppgradera spelet för att ladda den.")
                .arg(saveVer));
        return false;
    }

    // Migrate older saves to the current schema before unpacking.
    if (saveVer < SavegameVersion::CURRENT_SAVE_VERSION) {
        SavegameVersion::migrate(loaded);
        qDebug() << "Migrated save" << saveName << "from v" << saveVer
                 << "to v" << SavegameVersion::CURRENT_SAVE_VERSION;
    }

    // Restore play time from the save (v3.0.0 slice 3.6).
    const qint64 savedPlayTime = loaded.value("PlayTimeSeconds", 0).toLongLong();
    m_playTimeAccumulatedMs = savedPlayTime * 1000;
    if (savedPlayTime > 0 && !m_playTimeTimer.isValid()) {
        m_playTimeTimer.start();
    }

    m_gameStateData = loaded;
    Library::loadFromSaveMap(loaded.value("Library").toMap());
    m_currentSaveName = saveName;  // track which save is current

    // unpackStateAfterLoading() restores the Party from m_gameStateData; doing
    // it here as well would load the party twice.
    unpackStateAfterLoading();

    // Restore the ECS quest world (per-character board quests, main-chain
    // mirror, dungeon progress) and re-derive it from live dungeon state.
    {
        const auto& members = m_partyManager->currentParty().members;
        QuestEcs::instance().loadFromJson(QJsonObject::fromVariantMap(loaded.value("QuestEcs").toMap()), members.size());
        QuestEcs::instance().migrateLegacyRewards(loaded);

        int deepest = m_gameStateData.value("DeepestFloor").toInt();
        if (deepest < 1) deepest = m_gameStateData.value("DungeonLevel").toInt();
        QSet<int> bosses;
        for (int i = 1; i <= 15; ++i) {
            if (DungeonLevelRegistry::instance().hasLevel(i)
                && DungeonLevelRegistry::instance().levelForEdit(i).bossDefeated) {
                bosses.insert(i);
            }
        }
        QStringList items;
        for (const Character& member : members) {
            for (const auto& item : member.inventory) {
                if (!items.contains(item.name)) items.append(item.name);
            }
        }
        // Sync-only: rewards are not re-applied on load; the ECS marks which
        // rewards were already granted.
        QuestEcs::instance().syncDungeon(deepest, bosses, items);
    }

    // Migrate legacy shared bank gold ("BankedGold") into the active character's
    // per-character vault (M579B) for saves written before per-character bank
    // gold existed. Only when the vault is empty and legacy gold is present, so
    // fresh saves (which use M579B) are never touched.
    {
        const int64_t legacyBank = m_gameStateData.value("BankedGold").toLongLong();
        const int active = getActiveCharacterIndex();
        auto& members = m_partyManager->currentParty().members;
        if (active >= 0 && active < members.size() && members[active].M579B == 0 && legacyBank > 0) {
            members[active].M579B = legacyBank;
            m_gameStateData.remove("BankedGold");
            qInfo() << "Migrated legacy bank gold" << legacyBank
                    << "to active character" << active << "per-char vault";
        }
    }
    syncEconomyFromParty();
    return true;
}

// Merges all live objects (Party, current location, etc.) into the master map
void gameStateManager::packStateForSaving() {
    if (!syncEconomyToParty())
        qWarning() << "Economy ECS projection was not refreshed before save";
    auto& party = m_partyManager->currentParty();
    if (party.members.size() != CharacterEcs::instance().partySize()
        || !CharacterEcs::instance().applyToParty(party))
        CharacterEcs::instance().seedParty(party);
    // 1. Convert the live Party object into a QVariantMap
    // Use the PartyManager's party (the live runtime source of truth) so that
    // gold and other runtime changes are captured on save.
    m_gameStateData["Party"] = m_partyManager->currentParty().toMap();

    // 2. Sync other live variables that might have changed
    m_gameStateData["currentMode"] = static_cast<int>(m_currentMode);
    m_gameStateData["currentLocation"] = static_cast<int>(m_currentCityLocation);
    m_gameStateData["confinementStock"] = QVariant::fromValue(m_confinementStock);
    //m_gameStateData["bank"] = getBankInventory();
    m_gameStateData["lastSaved"] = QDateTime::currentDateTime().toString();

    // 4. Persist dungeon floor state (monsters, traps, visited tiles, torch).
    m_gameStateData["DungeonLevels"] = DungeonLevelRegistry::instance().toMap();
    m_gameStateData["Library"] = Library::toSaveMap();
    m_gameStateData["QuestEcs"] = QuestEcs::instance().toJson();

    // 5. Version for save schema compatibility.
    m_gameStateData["SaveVersion"] = SavegameVersion::CURRENT_SAVE_VERSION;

    // 5b. Stop the play timer so the persisted value is exact.
    stopPlayTime();

    // 5b. Play time (v3.0.0 slice 3.6) — persist accumulated seconds.
    m_gameStateData["PlayTimeSeconds"] = playTimeSeconds();

    // 5c. New Game Plus level (v4.0.0 slice 4.1).
    m_gameStateData["NGPlusLevel"] = getNgPlusLevel();

    // 6. Persist Hall of Records (game records from completed runs).
    QVariantList hallRecords;
    for (const QVariantMap& rec : m_hallofrecordsData) {
        hallRecords.append(rec);
    }
    m_gameStateData["HallOfRecords"] = hallRecords;
}

// Distributes data from the master map back into live objects after a load
void gameStateManager::unpackStateAfterLoading() {
    // 1. Restore the Party into the single runtime source of truth.
    //    Everything else (getCurrentCharacter, getPC, ...) reads
    //    through PartyManager, so this is the only copy that needs updating.
    if (m_gameStateData.contains("Party")) {
        QVariantMap partyMap = m_gameStateData["Party"].toMap();
        const int activeIndex = m_gameStateData.value("ActiveCharacterIndex").toInt();
        if (!m_partyManager->loadPartyFromMap(partyMap, activeIndex)) {
            qWarning() << "unpackStateAfterLoading: failed to seed PartyEcs from saved Party";
        }
        syncEconomyFromParty();
    }

    // 2. Restore Global States
    m_currentMode = static_cast<GameConstants::GameMode>(m_gameStateData.value("currentMode", 0).toInt());
    m_currentCityLocation = static_cast<GameConstants::CityLocation>(m_gameStateData.value("currentLocation", 0).toInt());

    // 3. Restore dungeon floor state (monsters, traps, visited tiles, torch).
    if (m_gameStateData.contains("DungeonLevels")) {
        DungeonLevelRegistry::instance().loadFromMap(
            m_gameStateData.value("DungeonLevels").toMap());
    }

    // 4. Restore Hall of Records (game records from completed runs).
    m_hallofrecordsData.clear();
    if (m_gameStateData.contains("HallOfRecords")) {
        QVariantList hallRecords = m_gameStateData["HallOfRecords"].toList();
        for (const QVariant& v : hallRecords) {
            m_hallofrecordsData.append(v.toMap());
        }
    }

    // 5. Trigger UI updates so the game reflects the new state
    refreshUI();
}

void gameStateManager::addGameRecord(const GameRecord& record)
{
    m_hallofrecordsData.append(record.toMap());
    emit gameValueChanged("HallOfRecords", QVariant::fromValue(m_hallofrecordsData));
}

QString gameStateManager::getCraftingRecipeResult(const QString& item1, const QString& item2)
{
    auto matches = [&](const QString& a, const QString& b) {
        return (item1.contains(a, Qt::CaseInsensitive) && item2.contains(b, Qt::CaseInsensitive)) ||
               (item1.contains(b, Qt::CaseInsensitive) && item2.contains(a, Qt::CaseInsensitive));
    };

    if (matches("Herb", "Flask"))        return "Healing Potion";
    if (matches("Iron Ore", "Iron Ore")) return "Iron Bar";

    return QString();
}

// --- Economy ECS facade ---
// The ECS is authoritative for gold/items. Party is a projection for legacy
// APIs/saves; syncEconomyToParty() refreshes it after every economy write.

bool gameStateManager::ensureEconomy() const {
    if (m_economySynced)
        return true;
    m_economySynced = EconomyEcs::instance().loadFromParty(m_partyManager->currentParty());
    if (!m_economySynced)
        qWarning() << "Economy ECS failed to load from Party";
    return m_economySynced;
}

bool gameStateManager::syncEconomyFromParty() {
    m_economySynced = EconomyEcs::instance().loadFromParty(m_partyManager->currentParty());
    if (!m_economySynced)
        qWarning() << "Economy ECS failed to load from Party";
    return m_economySynced;
}

bool gameStateManager::syncEconomyToParty() {
    if (!m_economySynced)
        return syncEconomyFromParty();
    const bool ok = EconomyEcs::instance().writeToParty(m_partyManager->currentParty());
    if (!ok)
        qWarning() << "Economy ECS failed to write to Party";
    return ok;
}

int gameStateManager::economyIndex(int characterIndex) const {
    auto& members = m_partyManager->currentParty().members;
    if (characterIndex >= 0 && characterIndex < members.size())
        return characterIndex;
    const int active = getActiveCharacterIndex();
    return (active >= 0 && active < members.size()) ? active : 0;
}

int64_t gameStateManager::getGold(int characterIndex) const {
    const int idx = economyIndex(characterIndex);
    if (!ensureEconomy())
        return 0;
    return EconomyEcs::instance().gold(idx);
}

void gameStateManager::setGold(int64_t amount, int characterIndex) {
    if (!ensureEconomy())
        return;
    const int idx = economyIndex(characterIndex);
    if (!EconomyEcs::instance().setMemberGold(idx, amount))
        return;
    syncEconomyToParty();
    refreshUI();
}

void gameStateManager::addGold(int64_t amount, int characterIndex) {
    if (!ensureEconomy())
        return;
    const int idx = economyIndex(characterIndex);
    const bool ok = amount >= 0
        ? EconomyEcs::instance().earnGold(idx, amount)
        : EconomyEcs::instance().spendGold(idx, -amount);
    if (!ok)
        return;
    syncEconomyToParty();
    refreshUI();
}

int64_t gameStateManager::getBankGold(int characterIndex) const {
    const int idx = economyIndex(characterIndex);
    if (!ensureEconomy())
        return 0;
    return EconomyEcs::instance().bankGold(idx);
}

void gameStateManager::setBankGold(int64_t amount, int characterIndex) {
    if (!ensureEconomy())
        return;
    const int idx = economyIndex(characterIndex);
    if (!EconomyEcs::instance().setMemberBankGold(idx, amount))
        return;
    syncEconomyToParty();
    refreshUI();
}

void gameStateManager::addBankGold(int64_t amount, int characterIndex) {
    if (!ensureEconomy())
        return;
    const int idx = economyIndex(characterIndex);
    if (!EconomyEcs::instance().changeBankGold(idx, amount))
        return;
    syncEconomyToParty();
    refreshUI();
}

int gameStateManager::getActiveCharacterIndex() const {
    const int idx = m_partyManager->activeIndex();
    const auto& members = m_partyManager->currentParty().members;
    if (idx < 0 || idx >= members.size())
        return 0;
    return idx;
}

bool gameStateManager::setCurrentCharacterIndex(int index)
{
    if (!m_partyManager->setActiveCharacter(index))
        return false;
    setGameValue("ActiveCharacterIndex", index);
    refreshUI();
    return true;
}

bool gameStateManager::removePartyMember(int index)
{
    if (!m_partyManager->removeMember(index))
        return false;
    if (!syncEconomyFromParty())
        qWarning() << "removePartyMember: economy sync failed after party removal";
    refreshUI();
    return true;
}
bool gameStateManager::spendGold(int64_t amount, int characterIndex) {
    if (!ensureEconomy())
        return false;
    const int idx = economyIndex(characterIndex);
    if (!EconomyEcs::instance().spendGold(idx, amount))
        return false;
    syncEconomyToParty();
    refreshUI();
    return true;
}

QList<HeldItem> gameStateManager::getInventory(int characterIndex) const
{
    if (!ensureEconomy())
        return {};
    return EconomyEcs::instance().inventory(economyIndex(characterIndex));
}

bool gameStateManager::depositItem(int characterIndex, int inventoryIndex, QString& reason)
{
    if (!ensureEconomy()) {
        reason = "Economy unavailable.";
        return false;
    }
    const int idx = economyIndex(characterIndex);
    if (!EconomyEcs::instance().depositItem(idx, inventoryIndex)) {
        reason = "Invalid inventory slot.";
        return false;
    }
    if (!syncEconomyToParty()) {
        reason = "Economy sync failed.";
        return false;
    }
    refreshUI();
    return true;
}

bool gameStateManager::withdrawItem(int characterIndex, int vaultIndex, QString& reason)
{
    if (!ensureEconomy()) {
        reason = "Economy unavailable.";
        return false;
    }
    const int idx = economyIndex(characterIndex);
    if (!EconomyEcs::instance().withdrawItem(idx, vaultIndex)) {
        reason = "Invalid vault slot.";
        return false;
    }
    if (!syncEconomyToParty()) {
        reason = "Economy sync failed.";
        return false;
    }
    refreshUI();
    return true;
}

bool gameStateManager::partyDepositItems(int activeMember, int& deposited)
{
    deposited = 0;
    if (!ensureEconomy())
        return false;
    if (!EconomyEcs::instance().partyDepositItems(activeMember, deposited))
        return false;
    syncEconomyToParty();
    refreshUI();
    return true;
}

bool gameStateManager::partyPoolDeposit(int activeMember, qint64& deposited)
{
    deposited = 0;
    if (!ensureEconomy())
        return false;
    if (!EconomyEcs::instance().partyPoolDeposit(activeMember, deposited))
        return false;
    syncEconomyToParty();
    refreshUI();
    return true;
}

// v4.0.0 slice 4.1: New Game Plus — keep the party, reset the world.
void gameStateManager::startNewGamePlus() {
    // 1. Increase NG+ level.
    const int newLevel = getNgPlusLevel() + 1;
    setNgPlusLevel(newLevel);

    // 2. Reset dungeon state (monsters, traps, visited tiles, torch).
    DungeonLevelRegistry::instance().clear();

    // 3. Reset quest chain progress.
    // QuestChain state is stored in game values; clear all quest-related keys.
    QStringList keysToRemove;
    for (const QString& key : m_gameStateData.keys()) {
        if (key.startsWith("Quest") || key.startsWith("quest") ||
            key.startsWith("QuestRewardGiven_")) {
            keysToRemove.append(key);
        }
    }
    for (const QString& key : keysToRemove) {
        m_gameStateData.remove(key);
    }
    QuestEcs::instance().reset();

    // 4. Reset play time.
    m_playTimeAccumulatedMs = 0;
    m_playTimeTimer.invalidate();
    m_gameStateData["PlayTimeSeconds"] = 0;

    // 5. Reset dungeon level to 1.
    setDungeonLevel(1);

    // 6. Reset party HP/mana to full (but keep level, stats, equipment, gold).
    for (Character& c : getPartyMembers()) {
        c.hp = c.maxHp;
        c.mana = c.maxMana;
        c.isAlive = true;
    }
    CharacterEcs::instance().seedParty(m_partyManager->currentParty());

    // 7. 6.3c: clear the Abyss run so New Game Plus begins in the main dungeon.
    setGameValue("AbyssActive", false);
    setGameValue("AbyssRegistry", QVariantMap());
    setGameValue("AbyssFloor", 0);
    // 8. Save the new state.
    packStateForSaving();
}

void gameStateManager::loadGeneralStoreData(const QString& filePath) {
    loadCSVData(filePath, m_generalstoreData);
    qDebug() << "Loaded" << m_generalstoreData.size() << "general store entries from" << filePath;
}

gameStateManager::~gameStateManager() {
    if (m_L) lua_close(m_L);
}
