
#include "src/character_dialog/CharacterDialog.h"
#include "DungeonDialog.h"
#include "src/dungeon_dialog/GameOverDialog.h"
#include "../input/ActionRegistry.h"
#include <QSettings>
#include <QScrollBar>
#include <algorithm>
#include "DungeonHandlers.h"
#include "../core/gameStateManager.h"
#include "../core/audioManager.h"
#include "src/items/ItemDatabase.h"
#include "src/library_dialog/Library.h"
#include "src/library_dialog/BestiaryDialog.h"
#include "character.h"
#include "src/core/DungeonThemes.h"
#include "src/core/LevelTable.h"
#include "src/core/DungeonFloorGenerator.h"
#include "src/core/DungeonLevelState.h"
#include "src/core/MonsterBalance.h"
#include "src/core/BossEncounter.h"
#include "src/core/QuestChainDriver.h"
#include "src/core/DoorAndSearch.h"
#include "src/traps_calculations.h"
#include "src/core/SoundEffects.h"
#include "../event/EventManager.h"
#include "src/spell_casting/SpellCastingDialog.h"
#include "src/spell_casting/SpellBuffersDialog.h"
#include "src/quest_board/QuestBoardDialog.h"
#include "src/quest_chain_dialog/QuestChainDialog.h"
#include "src/core/QuestChainDriver.h"
#include "src/automap/automap_dialog.h"
#include "src/core/Endgame.h"
#include "src/core/AbyssThemes.h"
#include "src/core/DeathRecovery.h"
#include "src/journal_dialog/JournalDialog.h"
#include "src/victory_dialog/VictoryDialog.h"
#include <cmath>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QScrollArea>
#include <QPushButton>
#include <QLabel>
#include <QListWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QMessageBox>
#include <QTextEdit>
#include <QGroupBox>
#include <QKeyEvent>
#include <QTimer>
#include <QtDebug>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QStringList>
#include <QRandomGenerator>
#include <QJsonObject>
#include <QGraphicsPolygonItem>
#include <QScreen>
#include <QGuiApplication>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QInputDialog>
#include <QShowEvent>


// Constants that depend on MAP_SIZE (which is now in the header)
const int TILE_SIZE = 10;
const int MAP_WIDTH_PIXELS = MAP_SIZE * TILE_SIZE; 
const int MAP_HEIGHT_PIXELS = MAP_SIZE * TILE_SIZE; 
const int MAP_MIN = 0;
const int MAP_MAX = MAP_SIZE - 1;

void DungeonDialog::setupControls() {
    // Button table: label -> member function pointer (modern pointer-to-member
    // syntax; replaces the old string-based connect macros — FIXLIST #10).
    QMap<QString, void (DungeonDialog::*)()> buttonConfigs = {
        {"Fight",   &DungeonDialog::on_fightButton_clicked},
        {"Eat",     &DungeonDialog::on_eatButton_clicked},
        {"Spell",   &DungeonDialog::on_spellButton_clicked},
        {"Spell Buffers", &DungeonDialog::on_spellBuffersButton_clicked},
        {"Rest",    &DungeonDialog::on_restButton_clicked},
        {"Talk",    &DungeonDialog::on_talkButton_clicked},
        {"Search",  &DungeonDialog::on_searchButton_clicked},
        {"Disarm",  &DungeonDialog::on_disarmButton_clicked},
        {"Pickup",  &DungeonDialog::on_pickupButton_clicked},
        {"Drop",    &DungeonDialog::on_dropButton_clicked},
        {"Open",    &DungeonDialog::on_openButton_clicked},
        {"Map",     &DungeonDialog::on_mapButton_clicked},
        {"Chest",   &DungeonDialog::on_chestButton_clicked},
        {"Teleport",&DungeonDialog::on_teleportButton_clicked},
        {"Stairs",  &DungeonDialog::on_stairsButton_clicked},
        {"Help",    &DungeonDialog::on_helpButton_clicked},
    };

    // Loop through and create them automatically
    for (auto it = buttonConfigs.begin(); it != buttonConfigs.end(); ++it) {
        QPushButton* btn = new QPushButton(it.key(), this);
        connect(btn, &QPushButton::clicked, this,
                [this, fn = it.value()](bool) { (this->*fn)(); });
        m_controls.insert(it.key(), btn);
    }
}



void DungeonDialog::scaleGeometry() {
    QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen) return;
    QRect available = screen->availableGeometry();
    if (available.isEmpty()) return;

    // Fullscreen like the main menu / city
    setGeometry(available.x(), available.y(), available.width(), available.height());
    setWindowState(Qt::WindowFullScreen);

    if (layout()) {
        layout()->invalidate();
        layout()->activate();
    }
}

void DungeonDialog::showEvent(QShowEvent *event) {
    QDialog::showEvent(event);
    // Re-apply fullscreen on show (the window is a Qt::Window now, so this is
    // immediate and matches the main menu / city).
    scaleGeometry();
    // Dungeon ambience through the single shared music player (one song at a
    // time; respects the Music Vol slider and No Music). The successor window's
    // show (city/menu) switches the track, so no hide-stop is needed here: the
    // dungeon->city path shows the city before closing this dungeon.
    audioManager::instance()->playMusic("qrc:/resources/audio/ogg/dungeonsc.ogg");
}

void DungeonDialog::populateRandomTreasures(int level, int treasureCount, QRandomGenerator& rng)
{
    gameStateManager* gsm = gameStateManager::instance();
    // MDATA3 is loaded into m_itemData in gameStateManager
    const QList<QVariantMap>& allItems = gsm->itemData();
    if (allItems.isEmpty()) {
        qDebug() << "MDATA3 not loaded or empty.";
        return;
    }
    // The theme's treasure count is the number of treasure tiles to place; the
    // old hard-coded 100 ignored it (and the level) and flooded every floor.
    const int targetItems = qMax(0, treasureCount);
    int itemsPlaced = 0;
    int chestCount = 0;
    int attempts = 0;
    const int maxAttempts = 100000;
    while (itemsPlaced < targetItems && attempts < maxAttempts) {
        ++attempts;
        // 1. Pick a random coordinate
        int x = rng.bounded(MAP_SIZE);
        int y = rng.bounded(MAP_SIZE);
        QPair<int, int> pos = {x, y};
        // 2. Ensure it is a floor tile (not a wall, stair or other treasure)
        if (!m_obstaclePositions.contains(pos) && !m_treasurePositions.contains(pos)
            && pos != m_stairsUpPosition && pos != m_stairsDownPosition) {
            // 3. Pick a random item from the MDATA3 list
            int itemIdx = rng.bounded(allItems.size());
            QString itemName = allItems.at(itemIdx).value("name").toString();
            // 4. Add to local level map (for rendering/interaction)
            m_treasurePositions.insert(pos, itemName);
            // 5. Add to the Global Array in gameStateManager
            gsm->addPlacedItem(level, x, y, itemName);
            // 6. 15% of chests are locked and need a specific key.
            if (itemName.contains("Chest") && chestCount < 15) {
                m_lockedChests.insert(pos);
                // Find a key item in the database (e.g. "Copper Key", "Iron Key").
                QString keyName;
                for (const QVariantMap& item : allItems) {
                    QString name = item.value("name").toString();
                    if (name.contains("Key")) {
                        keyName = name;
                        break;
                    }
                }
                if (!keyName.isEmpty()) {
                    m_chestKeys.insert(pos, keyName);
                    chestCount++;
                }
            }
            itemsPlaced++;
        }
    }
    qDebug() << "Successfully placed" << itemsPlaced << "of" << targetItems
             << "treasure items on level" << level;
}

void DungeonDialog::revealAroundPlayer(int x, int y, int z=0)
{
    Q_UNUSED(z);
    // Light radius depends on whether the torch is burning.
    int radius = torchLit() ? 2 : 1;
    for (int dx = -radius; dx <= radius; ++dx) {
        for (int dy = -radius; dy <= radius; ++dy) {
            int nx = x + dx;
            int ny = y + dy;
            if (nx >= 0 && nx < MAP_SIZE && ny >= 0 && ny < MAP_SIZE) {
                m_visitedTiles.insert({nx, ny});
            }
        }
    }
}

// --- Phase 4: Torch / Light ---

bool DungeonDialog::torchLit() const
{
    return m_torchFuel > 0;
}

int DungeonDialog::torchFuel() const
{
    return m_torchFuel;
}

void DungeonDialog::updateTorchState()
{
    if (m_torchFuel > 0) {
        m_torchFuel--;
        if (m_torchFuel == 0) {
            logMessage("<font color='orange'>Your torch sputters and goes out. You are in darkness.</font>");
        } else if (m_torchFuel == 5) {
            logMessage("<font color='orange'>Your torch is burning low.</font>");
        }
    }
    // Persist to the snapshot so fuel survives leaving and returning.
    DungeonLevelRegistry& registry = DungeonLevelRegistry::instance();
    int level = gameStateManager::instance()->getGameValue("DungeonLevel").toInt();
    if (registry.hasLevel(level)) {
        registry.levelForEdit(level).torchTurnsRemaining = m_torchFuel;
    }

    // Caveat 5: bind decay — a companion's bond wears off during dungeon
    // exploration. When it reaches 0 the companion breaks free and turns hostile.
    {
        gameStateManager* gsm = gameStateManager::instance();
        const int decay = 2; // bind points lost per dungeon move (tunable)
        const QMap<QString, int> owned = gsm->getOwnedCompanions();
        for (auto it = owned.cbegin(); it != owned.cend(); ++it) {
            const QString& name = it.key();
            if (it.value() <= 0)
                continue;
            const int bind = gsm->getCompanionBindLevel(name);
            if (bind > 0) {
                const int nb = qMax(0, bind - decay);
                if (nb == 0)
                    logMessage(QString("<font color='red'>%1 has broken free of its bind and is now hostile!</font>").arg(name));
                gsm->setCompanionBindLevel(name, nb);
            }
        }
    }
}

void DungeonDialog::restForTorch()
{
    m_torchFuel = DEFAULT_TORCH_FUEL;
    logMessage("You stop to rest and relight your torch. The flames steady.");
    DungeonLevelRegistry& registry = DungeonLevelRegistry::instance();
    int level = gameStateManager::instance()->getGameValue("DungeonLevel").toInt();
    if (registry.hasLevel(level)) {
        registry.levelForEdit(level).torchTurnsRemaining = m_torchFuel;
    }
}

void DungeonDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    // Defer until the child views have been laid out at the new size, then
    // scale the first-person view to fill the viewport.
    QTimer::singleShot(0, this, [this]() { fitViewport(); });
}

void DungeonDialog::fitViewport()
{
    if (m_graphicsView && m_dungeonScene) {
        m_graphicsView->fitInView(m_dungeonScene->sceneRect(), Qt::KeepAspectRatio);
    }
}

namespace {
// Play-by-play category colors (spec §1–§5).
QString categoryColor(const QString& category)
{
    static const QHash<QString, QString> kColor = {
        {"Combat", "#d8d8d8"}, {"Kills", "#ffd700"}, {"Magic", "#c9a0ff"},
        {"Spawns", "#7ec8e3"}, {"Monster", "#ff9d7e"}, {"Explore", "#9ad0a0"},
        {"Party", "#e3c07a"}, {"System", "#b0b0b0"}, {"Event", "#b0b0b0"},
    };
    const auto it = kColor.constFind(category);
    return it != kColor.end() ? it.value() : QString("#b0b0b0");
}

// A single feed line: colored [Category] tag + rich message (HTML-safe).
QString catTag(const QString& category, const QString& message)
{
    return QString("<span style='color:%1;'><b>[%2]</b></span> %3")
        .arg(categoryColor(category), category, message);
}

// True when a message already carries per-line category tags (the combat tick
// builds a multi-line tagged buffer); logMessage then appends it raw so the
// tags are not re-wrapped in an outer [Event].
bool hasCategoryTag(const QString& s)
{
    return s.contains("[Combat]") || s.contains("[Kills]") || s.contains("[Magic]")
        || s.contains("[Spawns]") || s.contains("[Monster]") || s.contains("[Explore]")
        || s.contains("[Party]") || s.contains("[System]");
}

// Curated classifier for untagged one-liners (exploration/party/reward notices
// that reach logMessage directly rather than the combat tick). Ordered:
// specific phrases before generic keywords; first match wins. Falls back to
// "Event". Combat hits/crits/status are emitted by the tick (already tagged),
// so this only classifies non-combat narrative.
QString categorizeLine(const QString& m)
{
    const auto has = [&](const char* s) { return m.contains(QString::fromUtf8(s), Qt::CaseInsensitive); };
    // Combat resolution/rewards routed through logMessage (not the tick).
    if (has("Victory!") || has("Stolen gold returned")) return "Kills";
    // Spawn/generation notes.
    if (has("monster(s) fall outside")) return "Spawns";
    // Exploration: movement, obstacles, doors, stairs, teleports.
    if (has("dungeon wall") || has("wall blocks your path") || has("solid rock wall")
        || has("solid wall") || has("secret door") || has("hidden door") || has("search reveals")
        || has("pick the lock") || has("unlock the chest") || has("chest lock")
        || has("the door opens") || has("opens the door") || has("locked. It needs")
        || has("stairs") || has("stair") || has("deepest floor") || has("descend")
        || has("teleports you") || has("teleporter") || has("flings you") || has("sunlight")
        || has("The City") || has("The Abyss") || has("Abyssal Heart") || has("turn to the"))
        return "Explore";
    // Hazards & traps.
    if (has("trap") || has("quicksand") || has("swallows") || has("misfires") || has("consumes")
        || has("drains") || has("blinding flash") || has("rune-lever") || has("Rune-lever"))
        return "Explore";
    // Loot & chests & drops.
    if (has("chest") || has("loot") || has("Loot:") || has("treasure chest") || has("already empty")
        || has("monster dropped a") || has("nothing here to pick up") || has("no trap here")
        || (has("gain") && has("gold")))
        return "Explore";
    if (has("Quest reward")) return "Party";
    // Party & resource: inventory, rest/health, encumbrance, companions.
    if (has("Cannot drop") || has("Dropped ") || has("No usable items") || has("inventory")
        || has("pack") || (has("recover") && has("HP")) || has("rest and recover")
        || has("carried body") || has("unconscious") || has("knocked") || has("companion")
        || has("pet") || has("can't equip") || has("can't use"))
        return "Party";
    return "Event";
}
} // namespace

void DungeonDialog::logMessage(const QString& message)
{
    if (!m_messageLog) return;
    QString line;
    if (hasCategoryTag(message)) {
        line = message; // combat tick: per-line [Category] tags already present
    } else {
        const QString cat = categorizeLine(message);
        line = (cat == "Event")
             ? QString("<span style='color:%1;'><b>[Event]</b></span> %2").arg(categoryColor("Event"), message)
             : catTag(cat, message);
    }
    m_messageLog->append(line);
    QScrollBar *sb = m_messageLog->verticalScrollBar();
    sb->setValue(sb->maximum());
}

void DungeonDialog::updateGoldLabel()
{
    // Party gold is the single source of truth for on-hand gold.
    int partyGold = gameStateManager::instance()->getGold();
    if (m_goldLabel) {
        m_goldLabel->setText(QString("You have a total of **%1 Gold**.").arg(partyGold));
    }
}
// --- Party Management Helper Function ---
void DungeonDialog::updatePartyMemberHealth(int row, int damage)
{
    gameStateManager* gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();

    // Defense is handled in combat via CombatActions::defend().
    int finalDamage = damage;

    if (row >= 0 && row < members.size()) {
        Character& c = members[row];
        c.hp = qMax(0, c.hp - finalDamage);

        if (c.hp <= 0 && c.isAlive) {
            DeathRecovery::killCharacter(c, gsm->getGameValue("DungeonLevel").toInt(),
                                         gsm->getGameValue("DungeonX").toInt(),
                                         gsm->getGameValue("DungeonY").toInt());
            // Stash the body in the morgue (data/characters, isAlive=false) so it
            // can be fetched/raised later; the roster is pruned at safe points.
            gsm->saveCharacterToFile(row);
            JournalDialog::addEntry(QStringLiteral("Combat"),
                QStringLiteral("%1 was defeated on floor %2 (%3,%4).")
                    .arg(c.name).arg(gsm->getGameValue("DungeonLevel").toInt())
                    .arg(gsm->getGameValue("DungeonX").toInt())
                    .arg(gsm->getGameValue("DungeonY").toInt()));
            logMessage("You have been defeated!");
            if (DeathRecovery::isPartyWiped(members)) {
                // All dead: stash every body in the morgue and drop them from the
                // roster (party returns to town to rebuild from the morgue).
                gsm->removeDeadFromParty();
                handlePartyWipe();
                return;
            }
            if (row == 0) {
                // Leader down: stash the body, drop the dead from the roster, and
                // return to town (living members remain; raise the leader later).
                gsm->removeDeadFromParty();
                gsm->setGameValue("isAlive", 0);
                this->close();
                emit exitedDungeonToCity();
            }
        }
        updatePartyPanel();
    }
}
// --- Dungeon Management (Movement, Drawing, Encounters) ---
// 6.4e: dropped-item persistence + quicksand hazards.
void DungeonDialog::dropItemOnFloor(int characterIndex, int inventoryIndex)
{
    gameStateManager* gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();
    if (characterIndex < 0 || characterIndex >= members.size()) return;
    if (inventoryIndex < 0 || inventoryIndex >= members[characterIndex].inventory.size()) return;

    const HeldItem item = members[characterIndex].inventory[inventoryIndex];
    // Remove from inventory and place on the floor at the current tile.
    QString reason;
    if (!gsm->removeItemFromInventory(characterIndex, inventoryIndex, reason)) {
        logMessage(QString("<font color='red'>Cannot drop %1: %2</font>").arg(item.name, reason));
        return;
    }
    QPair<int, int> pos = getCurrentPosition();
    m_droppedItems[pos].append(item.name);
    logMessage(QString("<font color='gold'>Dropped %1 on the floor at (%2, %3).</font>")
                   .arg(item.name).arg(pos.first).arg(pos.second));
    drawMinimap();
}

void DungeonDialog::pickUpDroppedItemsAt(QPair<int, int> pos)
{
    gameStateManager* gsm = gameStateManager::instance();
    if (!m_droppedItems.contains(pos)) return;
    int activeIdx = gsm->getGameValue("ActiveCharacterIndex").toInt();
    const QStringList items = m_droppedItems.value(pos);
    for (const QString& itemName : items) {
        HeldItem item;
        item.name = itemName;
        item.identified = false;  // dropped loot starts unidentified
        if (const ItemDef* def = ItemDatabase::instance().byName(itemName)) {
            item.M4E97 = static_cast<int16_t>(def->id);
        }
        gsm->addItemToCharacter(activeIdx, item);
    }
    m_droppedItems.remove(pos);
    drawMinimap();
}

bool DungeonDialog::isQuicksand(QPair<int, int> pos) const
{
    return m_quicksandPositions.contains(pos);
}

void DungeonDialog::movePlayer(int dx, int dy, int dz=0)
{
    Q_UNUSED(dz);
    gameStateManager* gsm = gameStateManager::instance();
    // Drop any bodies left in the roster from an earlier fight/turn (they are
    // stashed in the morgue); the roster is living members only.
    gsm->removeDeadFromParty();
    int currentX = gsm->getGameValue("DungeonX").toInt();
    int currentY = gsm->getGameValue("DungeonY").toInt();
    int currentZ = gsm->getGameValue("DungeonLevel").toInt();
    int newX = currentX + dx;
    int newY = currentY + dy;
    if (newX < MAP_MIN || newX > MAP_MAX || newY < MAP_MIN || newY > MAP_MAX) {
        logMessage("You hit the dungeon wall.");
        return;
    }
    QPair<int, int> newPos = {newX, newY};
    if (m_obstaclePositions.contains(newPos)) {
        logMessage("A solid rock wall blocks your path.");
        return;
    }
    // Door collision: a locked door blocks movement; an undiscovered secret
    // door is indistinguishable from a wall until found.
    if (m_floorDoors.hasDoor(newPos)) {
        const DoorState door = m_floorDoors.doorAt(newPos);
        if (door.secret && !m_visitedTiles.contains(newPos)) {
            logMessage("A solid wall blocks your path.");
            return;
        }
        if (door.locked) {
            // Check if the party holds the key.
            bool hasKey = false;
            auto& members = gsm->getPartyMembers();
            for (const auto& member : members) {
                for (const auto& item : member.inventory) {
                    if (item.name == door.keyName) {
                        hasKey = true;
                        break;
                    }
                }
                if (hasKey) break;
            }
            if (hasKey) {
                // Unlock with the key and pass through.
                m_floorDoors.setDoorLocked(newPos, false);
                logMessage(QString("The %1 turns in the lock; the door opens.").arg(door.keyName));
                JournalDialog::addEntry("Exploration",
                    QString("Unlocked a locked door (key: %1).").arg(door.keyName));
            } else {
                // No key: attempt to pick the lock (PickLock, or Thievery as base).
                const Character actor = gsm->getCurrentCharacter();
                int pickSkill = actor.skillLevel("PickLock");
                if (pickSkill <= 0) pickSkill = actor.skillLevel("Thievery");
                const int dexMod = qMax(0, (actor.dexterity - 10) / 2);
                const int floorLevel = gsm->getGameValue("DungeonLevel").toInt();
                const int dc = 10 + floorLevel;
                QString reason;
                QRandomGenerator rng(QRandomGenerator::global()->generate());
                const auto res = DoorAndSearch::tryPickLock(
                    m_floorDoors.doorAt(newPos), pickSkill, dexMod, dc, rng, reason);
                if (res == DungeonCheckResult::Success) {
                    logMessage(QString("<font color='gold'>You pick the lock; the door opens.</font>"));
                    JournalDialog::addEntry("Exploration", reason);
                } else {
                    logMessage(QString("<font color='orange'>%1</font>").arg(reason));
                    JournalDialog::addEntry("Exploration", reason);
                    return;
                }
            }
        }
        spawnWanderingMonster(); // locked door opened/passed: wandering monsters stir
    }
    syncFloorDoorsToMaps();
    // Record current position as a breadcrumb before moving
    m_breadcrumbPath.append({currentX, currentY});
    if (m_breadcrumbPath.size() > MAX_BREADCRUMBS) {
        m_breadcrumbPath.removeFirst(); // Keep the trail from getting too long
    }
    gsm->setGameValue("DungeonX", newX);
    gsm->setGameValue("DungeonY", newY);

    // Hunger: each step costs 1 hunger. At 0, starvation deals 1 damage per step.
    // A starvation death is a real death: route it through DeathRecovery so the
    // body location is recorded and a journal entry is written, exactly like a
    // combat death. (Previously this called setDead(), which left the body at
    // (0,0,0) and wrote no journal entry — the "starving did not kill" bug.)
    auto& members = gsm->getPartyMembers();
    const int level = gsm->getGameValue("DungeonLevel").toInt();
    const int posX = gsm->getGameValue("DungeonX").toInt();
    const int posY = gsm->getGameValue("DungeonY").toInt();
    for (int i = 0; i < members.size(); ++i) {
        if (members[i].hp <= 0) continue;  // HP is truth: feed/damage hp>0 members
        members[i].consumeHunger(1);
        if (members[i].isStarving()) {
            members[i].hp = qMax(0, members[i].hp - 1);
            if (members[i].hp == 0) {
                DeathRecovery::killCharacter(members[i], level, posX, posY);
                gsm->saveCharacterToFile(i);  // stash body in the morgue
                logMessage(QString("<font color='red'>%1 has starved to death!</font>").arg(members[i].name));
                JournalDialog::addEntry(QStringLiteral("Combat"),
                    QStringLiteral("%1 starved to death on floor %2 (%3,%4).")
                        .arg(members[i].name).arg(level).arg(posX).arg(posY));
            } else {
                logMessage(QString("<font color='orange'>%1 is starving!</font>").arg(members[i].name));
            }
        }
    }
    // If the whole party starved, the run is over — handle it like a combat wipe.
    if (DeathRecovery::isPartyWiped(members)) {
        gsm->removeDeadFromParty();
        handlePartyWipe();
        return;
    }
    // Announce the first step into the low-hunger band (once per crossing).
    announceHungerWarnings();
    revealAroundPlayer(newX, newY);
    updateLocation(QString("Dungeon Level %1, (%2, %3)").arg(currentZ).arg(newX).arg(newY));
    m_visitedTiles.insert({newX, newY});
    updateMinimap(newX, newY, 0);
    DungeonHandlers::handleTreasure(this, newX, newY); // Now only logs chest presence
    DungeonHandlers::handleWater(this, newX, newY);
    DungeonHandlers::handleAntimagic(this, newX, newY);
    DungeonHandlers::handleTrap(this, newX, newY);
    DungeonHandlers::handleChute(this, newX, newY);
    DungeonHandlers::handleExtinguisher(this, newX, newY);

    // 6.4e: quicksand destroys dropped items on this tile (permanent);
    // otherwise stepping on dropped items picks them up.
    if (m_quicksandPositions.contains(newPos)) {
        if (m_droppedItems.contains(newPos)) {
            logMessage("<font color='orange'>Quicksand swallows the dropped items here!</font>");
            m_droppedItems.remove(newPos);
            drawMinimap();
        }
    } else if (m_droppedItems.contains(newPos)) {
        pickUpDroppedItemsAt(newPos);
    }

    DungeonHandlers::handleEncounters(this, newX, newY);
    // Wandering monsters stir as the player moves (dynamic spawns, indefinite
    // respawn — a level is never permanently cleared).
    spawnWanderingMonster();
    DungeonHandlers::handlePit(this, newX, newY); // Added pit check
    
    // v6.2.0 slice 6.2c: stepping on a rune-lever activates it (skill-gated).
    const QPair<int, int> leverPos = qMakePair(newX, newY);
    if (m_floorDoors.hasLever(leverPos) && !m_floorDoors.isSolved(leverPos))
        tryActivatePuzzle(leverPos);
    updateTorchState();
    logMessage(QString("You move to (%1, %2).").arg(newX).arg(newY));

    // Describe the area when stepping into a new room or corridor.
    if (m_roomFloorTiles.contains(newPos) && !m_visitedTiles.contains(newPos)) {
        FloorTheme theme = DungeonThemes::forLevel(currentZ);
        logMessage(QString("<font color='gray'>%1</font>").arg(theme.description));
    }
    // Monsters wander after the player moves.
    moveMonsters();

    drawMinimap();
    renderWireframeView();
    updatePartyPanel();
}

// Wandering monsters (dynamic spawns). Triggered by movement, door-opening and
// rest; respawn indefinitely so a level is never permanently cleared. Each
// trigger has a chance (~30%) to stir a single mob (temporary). They never
// occupy a wall/water/pit/stairs/treasure/existing-monster tile.
void DungeonDialog::spawnWanderingMonster()
{
    if (m_isInCombat) return;
    QRandomGenerator rng(QRandomGenerator::global()->generate());
    if (rng.bounded(100) >= 30) return; // ~30% per trigger

    const QPair<int, int> playerPos = getCurrentPosition();
    // Gather free floor tiles within 2 of the player (never a lair/wall/etc.).
    QList<QPair<int, int>> candidates;
    for (int dx = -2; dx <= 2; ++dx) {
        for (int dy = -2; dy <= 2; ++dy) {
            if (dx == 0 && dy == 0) continue;
            QPair<int, int> p(playerPos.first + dx, playerPos.second + dy);
            if (p.first < 0 || p.first >= MAP_SIZE || p.second < 0 || p.second >= MAP_SIZE) continue;
            if (m_obstaclePositions.contains(p)) continue;
            if (m_waterPositions.contains(p) || m_pitPositions.contains(p)) continue;
            if (p == m_stairsUpPosition || p == m_stairsDownPosition) continue;
            if (m_treasurePositions.contains(p)) continue;
            if (m_floorMonsters.contains(p)) continue;
            candidates.append(p);
        }
    }
    if (candidates.isEmpty()) return;
    const QPair<int, int> spawnPos = candidates.at(rng.bounded(candidates.size()));

    // Pick a wandering monster (weighted by the floor's depth band).
    gameStateManager* gsm = gameStateManager::instance();
    const int level = qMax(1, gsm->getGameValue("DungeonLevel").toInt());
    const QList<QVariantMap>& monsterTable = gsm->getMonsterData();
    QStringList thematic = getThematicMonsters(level);
    QString monsterName = thematic.isEmpty() ? "Orc"
        : EncounterBuilder::pickWeightedMonster(thematic, monsterTable, level, rng);
    if (monsterName.isEmpty()) monsterName = "Orc";

    // TEMPORARY: single monster per wandering spawn (no pack roll).
    const int total = 1;
    static const QPair<int, int> ringOffsets[] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1},
        {1, 1}, {-1, -1}, {1, -1}, {-1, 1}
    };
    int spawned = 0;
    QSet<QPair<int, int>> placed;
    auto validRingTile = [&](QPair<int, int> p) -> bool {
        if (p.first < 0 || p.first >= MAP_SIZE || p.second < 0 || p.second >= MAP_SIZE) return false;
        if (m_obstaclePositions.contains(p)) return false;            // wall/rock
        if (m_waterPositions.contains(p) || m_pitPositions.contains(p)) return false;
        if (p == m_stairsUpPosition || p == m_stairsDownPosition) return false;
        if (m_treasurePositions.contains(p)) return false;
        if (m_floorMonsters.contains(p)) return false;
        return !placed.contains(p);
    };
    for (int i = 0; i < total; ++i) {
        const QPair<int, int> p(spawnPos.first + ringOffsets[i].first,
                                spawnPos.second + ringOffsets[i].second);
        if (!validRingTile(p)) continue;
        placed.insert(p);
        m_floorMonsters.spawn(p, monsterName);
        ++spawned;
    }
    if (spawned == 0 && !candidates.isEmpty()) {
        // Ring fully blocked (e.g., alcove): fall back to one valid tile near the player.
        const QPair<int, int> p = candidates.first();
        if (validRingTile(p)) {
            m_floorMonsters.spawn(p, monsterName);
            ++spawned;
        }
    }
    if (spawned > 0)
        logMessage(spawned == 1
            ? QString("<font color='yellow'>%1 stirs nearby!</font>").arg(monsterName)
            : QString("<font color='yellow'>Wandering monsters stir nearby: %1 x%2!</font>")
                  .arg(monsterName).arg(spawned));
    syncFloorMonstersToMaps();
}

int DungeonDialog::distanceBetween(QPair<int, int> a, QPair<int, int> b)
{
    int dx = a.first - b.first;
    int dy = a.second - b.second;
    return static_cast<int>(std::sqrt(dx * dx + dy * dy));
}

bool DungeonDialog::hasLineOfSight(QPair<int, int> from, QPair<int, int> to)
{
    // Bresenham line algorithm — check each tile along the line for walls.
    int x0 = from.first, y0 = from.second;
    int x1 = to.first, y1 = to.second;
    int dx = qAbs(x1 - x0), dy = qAbs(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;

    while (true) {
        if (x0 == x1 && y0 == y1) return true;
        if (m_obstaclePositions.contains(qMakePair(x0, y0))) return false;
        int e2 = 2 * err;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 < dx) { err += dx; y0 += sy; }
    }
}

QVector<QPair<int, int>> DungeonDialog::getWalkableNeighbors(QPair<int, int> pos)
{
    QVector<QPair<int, int>> neighbors;
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dy = -1; dy <= 1; ++dy) {
            if (dx == 0 && dy == 0) continue;
            QPair<int, int> n = {pos.first + dx, pos.second + dy};
            if (n.first < MAP_MIN || n.first > MAP_MAX ||
                n.second < MAP_MIN || n.second > MAP_MAX) continue;
            if (m_obstaclePositions.contains(n)) continue;
            neighbors.append(n);
        }
    }
    return neighbors;
}

#include <queue>
#include <vector>

namespace {
bool aStarWalkable(const QSet<QPair<int, int>>& walls, int minTile, int maxTile, QPair<int, int> t)
{
    return t.first >= minTile && t.first <= maxTile
        && t.second >= minTile && t.second <= maxTile
        && !walls.contains(t);
}

// Octile distance * 100 (int) — admissible for 8-directional movement.
int aStarH(QPair<int, int> a, QPair<int, int> b)
{
    const int dx = qAbs(a.first - b.first);
    const int dy = qAbs(a.second - b.second);
    const int m = qMin(dx, dy);
    const int Mx = qMax(dx, dy);
    return m * 100 + (Mx - m) * 141; // ~octile * 100
}

struct AStarEntry { int f; QPair<int, int> tile; };
struct AStarGreater { bool operator()(const AStarEntry& a, const AStarEntry& b) const { return a.f > b.f; } };

// 8-directional A* with corner-cut prevention. Returns the path from start
// (inclusive) to goal (inclusive), or empty if unreachable / start or goal blocked.
QVector<QPair<int, int>> astarPath(QPair<int, int> start, QPair<int, int> goal,
                                  const QSet<QPair<int, int>>& walls, int minTile, int maxTile)
{
    const int INF = 1000000000;
    if (!aStarWalkable(walls, minTile, maxTile, start) || !aStarWalkable(walls, minTile, maxTile, goal))
        return {};
    if (start == goal) return { start };

    QMap<QPair<int, int>, int> gScore;   // g * 100
    QMap<QPair<int, int>, QPair<int, int>> cameFrom;
    QSet<QPair<int, int>> closed;
    std::priority_queue<AStarEntry, std::vector<AStarEntry>, AStarGreater> open;

    gScore[start] = 0;
    open.push({ aStarH(start, goal), start });

    static const QPair<int, int> dirs[8] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
    };

    while (!open.empty()) {
        const AStarEntry cur = open.top();
        open.pop();
        if (closed.contains(cur.tile)) continue;
        if (cur.tile == goal) {
            QVector<QPair<int, int>> path;
            for (QPair<int, int> t = cur.tile;; t = cameFrom.value(t)) {
                path.prepend(t);
                if (t == start) break;
            }
            return path;
        }
        closed.insert(cur.tile);
        const int g = gScore.value(cur.tile, 0);
        for (const QPair<int, int>& d : dirs) {
            const QPair<int, int> n = { cur.tile.first + d.first, cur.tile.second + d.second };
            if (!aStarWalkable(walls, minTile, maxTile, n)) continue;
            // Corner-cut prevention for diagonals: both orthogonals must be walkable.
            if (d.first != 0 && d.second != 0) {
                if (!aStarWalkable(walls, minTile, maxTile, { cur.tile.first + d.first, cur.tile.second }))
                    continue;
                if (!aStarWalkable(walls, minTile, maxTile, { cur.tile.first, cur.tile.second + d.second }))
                    continue;
            }
            const int step = (d.first != 0 && d.second != 0) ? 141 : 100;
            const int tentative = g + step;
            if (closed.contains(n) && tentative >= gScore.value(n, INF)) continue;
            if (tentative < gScore.value(n, INF)) {
                gScore[n] = tentative;
                cameFrom[n] = cur.tile;
                open.push({ tentative + aStarH(n, goal), n });
            }
        }
    }
    return {}; // no path
}
} // namespace

void DungeonDialog::rebuildFloorMonsters()
{
    m_floorMonsters = FloorMonsters(m_monsterPositions);
}

void DungeonDialog::syncFloorMonstersToMaps()
{
    m_monsterPositions = m_floorMonsters.monsters();
}

void DungeonDialog::rebuildFloorTraps()
{
    m_floorTraps = FloorTraps(m_trapPositions, m_triggeredTraps);
}

void DungeonDialog::syncFloorTrapsToMaps()
{
    m_trapPositions = m_floorTraps.traps();
    m_triggeredTraps = m_floorTraps.triggered();
}

void DungeonDialog::rebuildFloorDoors()
{
    FloorDoors::Doors doors = m_hiddenDoorPositions;
    FloorDoors::Levers levers = m_puzzleLeverChest;
    FloorDoors::Solved solved = m_solvedPuzzles;
    m_floorDoors = FloorDoors(doors, levers, solved);
}

void DungeonDialog::syncFloorDoorsToMaps()
{
    m_hiddenDoorPositions = m_floorDoors.doors();
    m_puzzleLeverChest = m_floorDoors.levers();
    m_puzzleLeverPositions.clear();
    for (const auto& lever : m_floorDoors.levers().keys())
        m_puzzleLeverPositions.insert(lever);
    m_solvedPuzzles = m_floorDoors.solved();
}

void DungeonDialog::moveMonsters()
{
    gameStateManager* gsm = gameStateManager::instance();
    int px = gsm->getGameValue("DungeonX").toInt();
    int py = gsm->getGameValue("DungeonY").toInt();
    QPair<int, int> playerPos = qMakePair(px, py);

    const auto& monsters = m_floorMonsters.monsters();
    QMap<QPair<int, int>, QString> newPositions;
    for (auto it = monsters.begin(); it != monsters.end(); ++it) {
        QPair<int, int> oldPos = it.key();
        QString name = it.value();

        // Chase AI: A* path to the player (navigates around walls) within range.
        int dist = distanceBetween(oldPos, playerPos);
        bool moved = false;
        if (dist <= 8) {
            const QVector<QPair<int, int>> path =
                astarPath(oldPos, playerPos, m_obstaclePositions, MAP_MIN, MAP_MAX);
            if (path.size() >= 2) {
                const QPair<int, int> next = path.at(1); // path[0] == oldPos; step to take
                if (next != playerPos && !m_floorMonsters.contains(next)
                    && !newPositions.contains(next) && !m_obstaclePositions.contains(next)) {
                    newPositions.insert(next, name);
                    moved = true;
                }
            }
        }
        if (!moved && dist <= 6 && hasLineOfSight(oldPos, playerPos)) {
            // Greedy fallback: walkable neighbor closest to the player.
            QVector<QPair<int, int>> neighbors = getWalkableNeighbors(oldPos);
            QPair<int, int> best = oldPos;
            int bestDist = dist;
            for (const QPair<int, int>& n : neighbors) {
                if (n == playerPos) continue;
                if (m_floorMonsters.contains(n)) continue;
                if (newPositions.contains(n)) continue;
                int d = distanceBetween(n, playerPos);
                if (d < bestDist) {
                    bestDist = d;
                    best = n;
                }
            }
            if (best != oldPos) {
                newPositions.insert(best, name);
                moved = true;
            }
        }
        if (!moved) {
            // Wander AI: 25% chance to shuffle one tile in a random direction.
            if (QRandomGenerator::global()->bounded(4) != 0) continue;

            int dx = QRandomGenerator::global()->bounded(-1, 2);
            int dy = QRandomGenerator::global()->bounded(-1, 2);
            if (dx == 0 && dy == 0) continue;

            QPair<int, int> newPos = {oldPos.first + dx, oldPos.second + dy};

            // Bounds + wall check.
            if (newPos.first < MAP_MIN || newPos.first > MAP_MAX ||
                newPos.second < MAP_MIN || newPos.second > MAP_MAX) continue;
            if (m_obstaclePositions.contains(newPos)) continue;

            // Don't step onto the player or another monster (including ones already moved this tick).
            if (newPos == playerPos) continue;
            if (m_floorMonsters.contains(newPos)) continue;
            if (newPositions.contains(newPos)) continue;

            // Move is valid.
            newPositions.insert(newPos, name);
        }
    }

    // Apply moves through the facade (removes the old tile by name, inserts the new one).
    m_floorMonsters.applyMoves(newPositions);
    syncFloorMonstersToMaps();
}

void DungeonDialog::updateCompass(const QString& direction)
{
    m_compassLabel->setText(QString("Facing %1").arg(direction));
}

void DungeonDialog::updateLocation(const QString& location)
{
    m_locationLabel->setText(location);
}

void DungeonDialog::generateRandomObstacles(int roomCount, QRandomGenerator& rng)
{
    m_obstaclePositions.clear();
    m_roomFloorTiles.clear();

    // Pure, seeded layout generation (see DungeonFloorGenerator).
    const DungeonFloorLayout layout = generateFloorLayout(rng, MAP_SIZE, roomCount);

    // m_obstaclePositions is the wall (rock) set: everything not carved.
    for (int x = 0; x < MAP_SIZE; ++x)
        for (int y = 0; y < MAP_SIZE; ++y)
            if (!layout.walkable.contains({x, y}))
                m_obstaclePositions.insert({x, y});

    m_roomFloorTiles = layout.roomTiles;

    gameStateManager* gsm = gameStateManager::instance();
    gsm->setGameValue("DungeonX", layout.playerStart.first);
    gsm->setGameValue("DungeonY", layout.playerStart.second);
}

void DungeonDialog::generateStairs(QRandomGenerator& rng)
{
    gameStateManager* gsm = gameStateManager::instance();
    const QPair<int, int> currentPos = {gsm->getGameValue("DungeonX").toInt(),
                                       gsm->getGameValue("DungeonY").toInt()};
    const StairPair sp = placeStairs(rng, m_obstaclePositions, currentPos, MAP_SIZE);
    m_stairsUpPosition = sp.up;
    m_stairsDownPosition = sp.down;
    // Stairs are walkable, so they are not walls.
    m_obstaclePositions.remove(sp.up);
    m_obstaclePositions.remove(sp.down);
}

void DungeonDialog::generateSpecialTiles(int tileCount, QRandomGenerator& rng)
{
    m_bodyPositions.clear();
    // 1. Reset all containers
    m_antimagicPositions.clear();
    m_extinguisherPositions.clear();
    m_fogPositions.clear();
    m_pitPositions.clear();
    m_rotatorPositions.clear();
    m_studPositions.clear();
    m_chutePositions.clear();
    m_monsterPositions.clear();
    m_floorMonsters = FloorMonsters();
    //m_treasurePositions.clear();
    m_trapPositions.clear();
    m_floorTraps.clearTrapsOnly();
    m_waterPositions.clear();
    m_teleporterPositions.clear();
    m_floorDoors.clearDoorsOnly();
    gameStateManager* gsm = gameStateManager::instance();
int currentLevel = gsm->getGameValue("DungeonLevel").toInt();
    QPair<int, int> playerPos = {gsm->getGameValue("DungeonX").toInt(), gsm->getGameValue("DungeonY").toInt()};
    // Helper A: Get a tile ONLY from a room (No corridors!)
    auto getValidRoomTile = [&]() -> QPair<int, int> {
        if (m_roomFloorTiles.isEmpty()) return {-1, -1};
        QList<QPair<int, int>> roomList = m_roomFloorTiles.values();
        for (int i = 0; i < 100; ++i) {
            QPair<int, int> p = roomList.at(rng.bounded(roomList.size()));
            if (p != m_stairsUpPosition && p != m_stairsDownPosition && p != playerPos) return p;
        }
        return {-1, -1};
    };
    // Helper: Get ANY floor tile (Rooms OR Corridors)
    auto getAnyFloorTile = [&]() -> QPair<int, int> {
        for (int i = 0; i < 500; ++i) {
            int x = rng.bounded(MAP_SIZE);
            int y = rng.bounded(MAP_SIZE);
            QPair<int, int> p = {x, y};
            if (!m_obstaclePositions.contains(p) && p != playerPos && 
                p != m_stairsUpPosition && p != m_stairsDownPosition &&
                !m_treasurePositions.contains(p)) { // Also check if treasure is already there
                return p;
            }
        }
        return {-1, -1};
    };
    // 2. Guaranteed Room-Only Spawns (Chutes & Teleporters)
    // We do these first so they get priority in the rooms
    for (int i = 0; i < 4; ++i) {
        QPair<int, int> cp = getValidRoomTile();
        if (cp.first != -1) m_chutePositions.insert(cp);
        
        QPair<int, int> tp = getValidRoomTile();
        if (tp.first != -1) m_teleporterPositions.insert(tp);
    }
    // 3. General Population Loop
    // Depth-band pool (D-3..D+3) with the doc's offset weights; monsters outside
    // the band are noted and skipped (never a whole-table fallback).
    const QList<QVariantMap>& monsterTable = gameStateManager::instance()->getMonsterData();
    QStringList thematicMonsters = getThematicMonsters(currentLevel);
    const QStringList outsideBand = EncounterBuilder::monstersOutsideBand(monsterTable, currentLevel);
    if (!outsideBand.isEmpty())
        logMessage(QString("%1 monster(s) fall outside this floor's depth band and are not spawned here.")
                       .arg(outsideBand.size()));
    for (int i = 0; i < tileCount; ++i) {
        int roll = rng.bounded(100); // Using 100 for better percentage control
        QPair<int, int> pos;
        // No fixed monster spawn here (no single cap). Laired monsters (fixed
        // coordinates) are generated after this loop; wandering monsters spawn
        // dynamically on movement/door-opening/rest and respawn indefinitely.
        if (roll < 15) {
            // Intentionally empty: monsters are no longer spawned at a fixed rate.
        } else if (roll < 30) { // 15% Treasures
            pos = getAnyFloorTile();
            if (pos.first != -1) m_treasurePositions.insert(pos, "Gold Pouch");
        } 
        else if (roll < 55) { // 10% Water
            pos = getAnyFloorTile();
            if (pos.first != -1) m_waterPositions.insert(pos);
        }
        else if (roll < 65) { // 10% Anti-magic/Extinguisher
            pos = getAnyFloorTile();
            if (pos.first != -1) m_antimagicPositions.insert(pos);
        }
        // Extra Room-Only Chutes/Teleporters via random roll
        else if (roll < 70) { 
            pos = getValidRoomTile();
            if (pos.first != -1) m_chutePositions.insert(pos);
        }
        else if (roll < 75) { // 5% Pits
            pos = getAnyFloorTile();
            if (pos.first != -1) m_pitPositions.insert(pos);
        }
        else if (roll < 85) { // 10% Traps — placed with a type drawn from the floor's danger
            pos = getAnyFloorTile();
            if (pos.first != -1) {
                const char* trapTypes[] = {"Spike", "Poison Needler", "Dart", "Pit Cover", "Snare"};
                int idx = rng.bounded(5);
                m_floorTraps.addTrap(pos, trapTypes[idx]);
            }
        }
        else if (roll < 90) { // 5% Quicksand — destroys dropped items on it
            pos = getAnyFloorTile();
            if (pos.first != -1) m_quicksandPositions.insert(pos);
        }
        
    }
    syncFloorTrapsToMaps();
    // Laired monsters (fixed locations): a fixed number of lairs at
    // predetermined coordinates (room centers / chest tiles) with specific
    // monster types (weighted by the floor's depth band). Their presence is
    // still subject to spawn/respawn chances: leaving, resting in town and
    // returning can repopulate a lair (see the registry respawn).
    {
        const int lairCount = 3;
        const QPair<int, int> playerPos = getCurrentPosition();
        for (int i = 0; i < lairCount; ++i) {
            QPair<int, int> lairPos = getValidRoomTile();
            if (lairPos.first == -1 || m_floorMonsters.contains(lairPos)
                || m_treasurePositions.contains(lairPos)
                || lairPos == m_stairsUpPosition || lairPos == m_stairsDownPosition
                || lairPos == playerPos) {
                lairPos = getAnyFloorTile();
            }
            if (lairPos.first == -1) continue;
            if (m_floorMonsters.contains(lairPos)) continue;
            if (lairPos == m_stairsUpPosition || lairPos == m_stairsDownPosition) continue;
            QString monsterName = thematicMonsters.isEmpty() ? "Orc"
                : EncounterBuilder::pickWeightedMonster(thematicMonsters, monsterTable, currentLevel, rng);
            if (monsterName.isEmpty()) monsterName = "Orc";
            m_floorMonsters.spawn(lairPos, monsterName);
        }
    }
    syncFloorMonstersToMaps();
    if (currentLevel == 1) {
        QList<QPair<int, int>> wallList = m_obstaclePositions.values();
        bool placed = false;
        
        // Shuffle wall list to get a random wall tile for the door
        std::shuffle(wallList.begin(), wallList.end(), std::default_random_engine(rng.generate()));

        for (const auto& wallPos : wallList) {
            // Check 4 cardinal directions for a floor tile
            QList<QPair<int, int>> neighbors = {
                {wallPos.first, wallPos.second - 1}, // North
                {wallPos.first, wallPos.second + 1}, // South
                {wallPos.first - 1, wallPos.second}, // West
                {wallPos.first + 1, wallPos.second}  // East
            };

            for (const auto& neighbor : neighbors) {
                // Check boundaries and ensure neighbor is NOT a wall
                if (neighbor.first >= 0 && neighbor.first < MAP_SIZE && 
                    neighbor.second >= 0 && neighbor.second < MAP_SIZE &&
                    !m_obstaclePositions.contains(neighbor)) {
                    
                    DoorState door;
                    door.position = wallPos;
                    door.secret = true;
                    door.locked = false;
                    door.difficulty = DoorAndSearch::secretDoorDifficulty(currentLevel);
                    m_floorDoors.addDoor(wallPos, door);
                    qDebug() << "Accessible Hidden Door placed in wall at:" << wallPos << " next to floor at:" << neighbor;
                    placed = true;
                    break; 
                }
            }
            if (placed) break;
        }
    }
    syncFloorDoorsToMaps();
}
// --- Constructor Implementation ---
DungeonDialog::DungeonDialog(QWidget *parent, bool startInAbyss)
    : QDialog(parent),
      m_dungeonScene(new QGraphicsScene(this))
{
    gameStateManager* gsm = gameStateManager::instance();
    if (!gameStateManager::instance()) {
        qCritical() << "CRITICAL: gameStateManager is NULL!";
        return; 
    }
    m_standaloneMinimap = new MinimapDialog(this);
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen) {
        QRect screenGeometry = screen->availableGeometry();
        int x = screenGeometry.width() - m_standaloneMinimap->width() - 20; // 20px padding
        int y = 50; // 50px padding from top
        m_standaloneMinimap->move(x, y);
    }
    connect(m_standaloneMinimap, &MinimapDialog::requestMapUpdate, this, &DungeonDialog::drawMinimap);
    setWindowTitle("Dungeon: Depth of Dejenol");
    setMinimumSize(900, 640);
    resize(1280, 800);
    // Make this a normal top-level window (like the main menu / city) so
    // WindowFullScreen is true fullscreen, not a "fullscreen window".
    setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                   Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint);
    scaleGeometry();
    // Load gameStateManager data

    // Retrieve Constitution to calculate a simple placeholder for maximum HP
    // int con = gsm->getGameValue("CurrentCharacterConstitution").toInt();
    //int maxHP = (con > 0) ? con * 5 : 50; 
    // --- Retrieve/Set persistent dungeon state (New GameState logic) ---
    int initialLevel = gsm->getGameValue("DungeonLevel").toInt();
    int initialX = gsm->getGameValue("DungeonX").toInt();
    int initialY = gsm->getGameValue("DungeonY").toInt();

    if (startInAbyss) {
        // Fresh Abyss run entered from the city (6.3c).
        m_inAbyss = true;
        m_abyssFloor = 1;
        m_abyssRegistry.clear();
        initialLevel = 1;
    } else if (gsm->getGameValue("AbyssActive").toBool()) {
        // Restore an in-progress Abyss run from the save (6.3c).
        m_inAbyss = true;
        m_abyssFloor = qMax(1, gsm->getGameValue("AbyssFloor").toInt());
        m_abyssRegistry.loadFromMap(gsm->getGameValue("AbyssRegistry").toMap());
        initialLevel = m_abyssFloor;
    }

    // Set defaults if state data is missing (e.g., first time entering)
    if (initialLevel == 0) {
        initialLevel = 1;
        initialX = MAP_SIZE / 2;
        initialY = MAP_SIZE / 2;
        // Initialize party gold to 1500 for a new game
        gameStateManager::instance()->addGold(1500);
        // Start play-time tracking for this run.
        gameStateManager::instance()->startPlayTime();
        // Save initial defaults to GameState
        gsm->setDungeonLevel(initialLevel);
        gsm->setGameValue("DungeonX", initialX);
        gsm->setGameValue("DungeonY", initialY);
    }
    // -----------------------------------------------------------------
    // --- Main Layout Setup ---
    QHBoxLayout *rootLayout = new QHBoxLayout(this);
    setupControls();

    // MainMenu.qss is inherited down the chain GameMenu -> theCity -> this
    // dialog, and its QPushButton rule pins every button to
    // min-width/max-width 200px. Three 200px columns do not fit in this 320px
    // sidebar, so the action buttons overlapped each other and read as a single
    // mashed pile. Relax the width constraint only; keep a sane minimum height
    // so the buttons stay clickable.
    setStyleSheet(
        "QPushButton { min-width: 0px; max-width: 999px;"
        " min-height: 24px; padding: 4px 2px; font-size: 11px; }");

    QGridLayout *actionLayout = new QGridLayout();
    actionLayout->setSpacing(4);
    actionLayout->setContentsMargins(0, 0, 0, 0);

    QStringList actions = {"Fight", "Spell", "Spell Buffers", "Rest", "Eat", "Talk", "Search", "Pickup", "Drop", "Open", "Map", "Chest", "Teleport", "Exit", "Stairs Up", "Stairs Down"};
    int row = 0, col = 0;
    for (const QString& name : actions) {
        if (m_controls.contains(name)) {
            QPushButton* btn = m_controls[name];
            btn->setMinimumSize(60, 26);
            actionLayout->addWidget(btn, row, col);
            if (++col > 2) { col = 0; row++; } // Grid layout: 3 buttons per row
        }
    }
    // 6.3c: in-dungeon quest access (opens the full main-quest chain).
    QPushButton* questButton = new QPushButton("Quest", this);
    questButton->setMinimumSize(60, 26);
    connect(questButton, &QPushButton::clicked, this, &DungeonDialog::on_questButton_clicked);
    actionLayout->addWidget(questButton, row, col);
    // Stretch columns to fill the sidebar width evenly
    actionLayout->setColumnStretch(0, 1);
    actionLayout->setColumnStretch(1, 1);
    actionLayout->setColumnStretch(2, 1);

    // --- Left Panel: main first-person view (grows) + adventure log ---
    QVBoxLayout *leftPanelLayout = new QVBoxLayout();
    leftPanelLayout->setContentsMargins(0, 0, 0, 0);
    leftPanelLayout->setSpacing(6);

    // The main viewport: the first-person wireframe renderer fills this.
    m_graphicsView = new QGraphicsView(m_dungeonScene);
    m_graphicsView->setRenderHint(QPainter::Antialiasing);
    m_graphicsView->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_graphicsView->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_graphicsView->setFocusPolicy(Qt::NoFocus);
    m_graphicsView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_graphicsView->setMinimumSize(320, 240);
    m_graphicsView->setObjectName("dungeonViewport");
    leftPanelLayout->addWidget(m_graphicsView, 4);

    // The adventure log sits under the viewport.
    QGroupBox *logBox = new QGroupBox("Adventure Log");
    QVBoxLayout *logLayout = new QVBoxLayout(logBox);
    m_messageLog = new QTextBrowser();
    m_messageLog->setReadOnly(true);
    m_messageLog->setFocusPolicy(Qt::NoFocus);
    {
        QFont logFont = m_messageLog->font();
        logFont.setPointSize(9);
        m_messageLog->setFont(logFont);
    }
    logLayout->addWidget(m_messageLog);
    leftPanelLayout->addWidget(logBox, 1);

    rootLayout->addLayout(leftPanelLayout, 3);

    // --- Right Panel: fixed-width sidebar (info, party, minimap, controls) ---
    // The sidebar holds more content than fits at the dialog's minimum height
    // (900x640). A plain QVBoxLayout crushes the widgets together — the action
    // buttons end up overlapping by ~10px each. Wrap the content in a scroll
    // area so widgets keep their real size and the panel scrolls instead.
    QWidget *rightPanel = new QWidget(this);
    rightPanel->setObjectName("dungeonSidebar");
    rightPanel->setFixedWidth(360);
    rightPanel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);

    QScrollArea *sidebarScroll = new QScrollArea(this);
    sidebarScroll->setObjectName("dungeonSidebarScroll");
    sidebarScroll->setWidget(rightPanel);
    sidebarScroll->setWidgetResizable(true);
    sidebarScroll->setFrameShape(QFrame::NoFrame);
    sidebarScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sidebarScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    sidebarScroll->setFixedWidth(360);
    rootLayout->addWidget(sidebarScroll, 0);

    QVBoxLayout *rightPanelLayout = new QVBoxLayout(rightPanel);
    rightPanelLayout->setSpacing(8);
    // 1. Location and Compass
    QGroupBox *infoBox = new QGroupBox("Current Location");
    QGridLayout *infoLayout = new QGridLayout(infoBox);
    m_locationLabel = new QLabel("Dungeon Level 1, (15, 15)"); // Placeholder
    m_locationLabel->setStyleSheet("font-weight: bold;");
    infoLayout->addWidget(m_locationLabel, 0, 0, 1, 2);
    m_compassLabel = new QLabel("Facing North");
    infoLayout->addWidget(m_compassLabel, 1, 0);
    rightPanelLayout->addWidget(infoBox);
    m_objectiveLabel = new QLabel(this);
    m_objectiveLabel->setWordWrap(true);
    m_objectiveLabel->setStyleSheet("color: #cfc;");
    rightPanelLayout->addWidget(m_objectiveLabel);
    // Refresh the party status (per-character HP/XP) on any party change.
    connect(gameStateManager::instance(), &gameStateManager::gameValueChanged,
            this, [this](const QString& key, const QVariant&) {
                if (key == "party_data") updatePartyPanel();
            });
    // 2. Gold Display
    m_goldLabel = new QLabel();
    updateGoldLabel(); // Call to update label with GameState value
    rightPanelLayout->addWidget(m_goldLabel);

    // 3. Party Status Panel (real-time HP)
    QGroupBox* partyBox = new QGroupBox("Party Status");
    QVBoxLayout* partyBoxLayout = new QVBoxLayout(partyBox);
    m_partyStatusList = new QListWidget(partyBox);
    m_partyStatusList->setMaximumHeight(60);
    m_partyStatusList->setFocusPolicy(Qt::NoFocus);
    partyBoxLayout->addWidget(m_partyStatusList);
    m_partyStatusList->setToolTip("Click a party member to switch the active/current character.");
    connect(m_partyStatusList, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        if (!item) return;
        setActiveCharacter(item->data(Qt::UserRole).toInt());
    });
    rightPanelLayout->addWidget(partyBox);

    // 4. Integrated Minimap
    QGroupBox* miniMapBox = new QGroupBox("Automap");
    QVBoxLayout* miniMapBoxLayout = new QVBoxLayout(miniMapBox);
    m_miniMapViewIntegrated = new QGraphicsView(miniMapBox);
    m_miniMapViewIntegrated->setMinimumSize(300, 300);
    m_miniMapViewIntegrated->setFocusPolicy(Qt::NoFocus);
    m_miniMapViewIntegrated->setBackgroundRole(QPalette::Dark);
    miniMapBoxLayout->addWidget(m_miniMapViewIntegrated);
    rightPanelLayout->addWidget(miniMapBox);
    updatePartyPanel();

    // Initialize map state and draw the initial view
    QRandomGenerator initialRng(1 + 12345); 
    // 2. Pass 'initialRng' to the functions as the second argument
    generateRandomObstacles(40, initialRng);  
    generateStairs(initialRng);               
    generateSpecialTiles(20, initialRng);
    drawMinimap();

    // 4. Action Buttons
    //QGridLayout *actionLayout = new QGridLayout();
//    m_fightButton = new QPushButton("Fight (F)");
//    m_spellButton = new QPushButton("Spell (S)");
//    m_restButton = new QPushButton("Rest (R)");
//    m_talkButton = new QPushButton("Talk (T)");
//    m_searchButton = new QPushButton("Search (Z)");
//    m_pickupButton = new QPushButton("Pickup (P)");
//    m_dropButton = new QPushButton("Drop (D)");
//    m_openButton = new QPushButton("Open (O)");
//    m_mapButton = new QPushButton("Map (M)");
//    m_chestButton = new QPushButton("Chest (C)"); 
//    m_exitButton = new QPushButton("Exit");
//    m_teleportButton = new QPushButton("Teleport (U)");
//    actionLayout->addWidget(m_fightButton, 0, 0);
//    actionLayout->addWidget(m_spellButton, 0, 1);
//    actionLayout->addWidget(m_restButton, 0, 2);
//    actionLayout->addWidget(m_talkButton, 1, 0);
//    actionLayout->addWidget(m_searchButton, 1, 1);
//    actionLayout->addWidget(m_pickupButton, 1, 2);
//    actionLayout->addWidget(m_dropButton, 2, 0);
//    actionLayout->addWidget(m_openButton, 2, 1);
//    actionLayout->addWidget(m_mapButton, 2, 2);
//    actionLayout->addWidget(m_chestButton, 3, 0);
//    actionLayout->addWidget(m_teleportButton, 3, 1);
//    actionLayout->addWidget(m_exitButton, 3, 2);

    rightPanelLayout->addLayout(actionLayout);

    // 4b. Spell hotkey slots (F1-F9): visible + clickable quick-cast.
    QGroupBox* spellSlotBox = new QGroupBox("Spell Slots (F1-F9)", this);
    QGridLayout* spellSlotGrid = new QGridLayout(spellSlotBox);
    spellSlotGrid->setSpacing(3);
    for (int i = 0; i < 9; ++i) {
        m_spellSlotButtons[i] = new QPushButton(spellSlotBox);
        m_spellSlotButtons[i]->setMinimumSize(100, 24);
        m_spellSlotButtons[i]->setFocusPolicy(Qt::NoFocus); // keep keyboard focus on the dialog
        connect(m_spellSlotButtons[i], &QPushButton::clicked, this, [this, i] { castSpellBuffer(i); });
        spellSlotGrid->addWidget(m_spellSlotButtons[i], i / 3, i % 3);
    }
    rightPanelLayout->addWidget(spellSlotBox);
    refreshSpellSlotButtons();

    // 5. Directional Buttons (Movement)
    QGroupBox *moveBox = new QGroupBox("Movement");
    QGridLayout *moveLayout = new QGridLayout(moveBox);
    m_upButton = new QPushButton("^");
    m_downButton = new QPushButton("v");
    m_leftButton = new QPushButton("<");
    m_rightButton = new QPushButton(">");
    // Rotate
    m_rotateLeftButton = new QPushButton("Rotate L");
    m_rotateRightButton = new QPushButton("Rotate R");
    // Auto-backtrack
    m_backtrackButton = new QPushButton("Back");
    m_backtrackButton->setToolTip("Retrace your steps");
    moveLayout->addWidget(m_rotateLeftButton, 0, 0);
    moveLayout->addWidget(m_upButton, 0, 1);
    moveLayout->addWidget(m_rotateRightButton, 0, 2);
    moveLayout->addWidget(m_leftButton, 1, 0);
    moveLayout->addWidget(m_downButton, 1, 1);
    moveLayout->addWidget(m_rightButton, 1, 2);
    moveLayout->addWidget(m_backtrackButton, 2, 0, 1, 3);
    rightPanelLayout->addWidget(moveBox);
    // 6. Stairs Buttons
    //QHBoxLayout *stairsLayout = new QHBoxLayout();
    //QPushButton *stairsUpButton = new QPushButton("Stairs Up");
    //QPushButton *stairsDownButton = new QPushButton("Stairs Down");
    //stairsLayout->addWidget(stairsUpButton);
    //stairsLayout->addWidget(stairsDownButton);
    //rightPanelLayout->addLayout(stairsLayout);
    // 6. Stairs Buttons
    //QHBoxLayout *stairsLayout = new QHBoxLayout();
    // Connections (Movements)
    connect(m_upButton, &QPushButton::clicked, this, &DungeonDialog::moveForward);
    connect(m_downButton, &QPushButton::clicked, this, &DungeonDialog::moveBackward);
    connect(m_leftButton, &QPushButton::clicked, this, &DungeonDialog::moveStepLeft);
    connect(m_rightButton, &QPushButton::clicked, this, &DungeonDialog::moveStepRight);
    connect(m_rotateLeftButton, &QPushButton::clicked, this, &DungeonDialog::on_rotateLeftButton_clicked);
    connect(m_rotateRightButton, &QPushButton::clicked, this, &DungeonDialog::on_rotateRightButton_clicked);
    connect(m_backtrackButton, &QPushButton::clicked, this, &DungeonDialog::on_backtrackButton_clicked);
    // Connections (Actions)
//    connect(m_fightButton, &QPushButton::clicked, this, &DungeonDialog::on_fightButton_clicked);
//    connect(m_spellButton, &QPushButton::clicked, this, &DungeonDialog::on_spellButton_clicked);
//    connect(m_restButton, &QPushButton::clicked, this, &DungeonDialog::on_restButton_clicked);
//    connect(m_talkButton, &QPushButton::clicked, this, &DungeonDialog::on_talkButton_clicked);
//    connect(m_searchButton, &QPushButton::clicked, this, &DungeonDialog::on_searchButton_clicked);
//    connect(m_pickupButton, &QPushButton::clicked, this, &DungeonDialog::on_pickupButton_clicked);
//    connect(m_dropButton, &QPushButton::clicked, this, &DungeonDialog::on_dropButton_clicked);
//    connect(m_openButton, &QPushButton::clicked, this, &DungeonDialog::on_openButton_clicked);
//    connect(m_mapButton, &QPushButton::clicked, this, &DungeonDialog::on_mapButton_clicked);
//    connect(m_chestButton, &QPushButton::clicked, this, &DungeonDialog::on_chestButton_clicked);
//    connect(m_exitButton, &QPushButton::clicked, this, &DungeonDialog::on_exitButton_clicked);
//    connect(m_teleportButton, &QPushButton::clicked, this, &DungeonDialog::on_teleportButton_clicked);
    // Connections (Stairs)
//    connect(stairsDownButton, &QPushButton::clicked, this, &DungeonDialog::on_stairsDownButton_clicked);
//    connect(stairsUpButton, &QPushButton::clicked, this, &DungeonDialog::on_stairsUpButton_clicked);
    // --- Finalize the viewport ---
    // The wireframe renderer draws into a logical 300x300 coordinate space.
    // Pin the scene rect so the view can scale it up to fill the window.
    m_dungeonScene->setSceneRect(0, 0, 300, 300);
    enterLevel(initialLevel); // Use initialLevel retrieved from GameState
    drawMinimap();
    renderWireframeView();
    QTimer::singleShot(0, this, [this]() { fitViewport(); });
    // Keep focus on the dialog so movement keys work.
    this->setFocusPolicy(Qt::StrongFocus);
    this->setFocus();

    // --- Combat System Setup ---
    m_combatState = new CombatState();
    m_turnEngine = new TurnEngine();
    m_combatActions = new CombatActions(m_combatState, m_turnEngine);
    m_monsterAI = new MonsterAI(m_combatState, m_turnEngine, m_combatActions);
    m_monsterAI->setGameState(gameStateManager::instance());
    m_deathHandler = new CombatDeathHandler(m_combatState, m_turnEngine, m_combatActions, &m_deathLoot);
    m_turnEngine->setCombatState(m_combatState);

    // --- Combat UI ---
    m_combatGroup = new QGroupBox("Combat", this);
    QVBoxLayout* combatLayout = new QVBoxLayout(m_combatGroup);

    m_combatMonsterHpLabel = new QLabel("Monster: -", m_combatGroup);
    m_combatMonsterHpLabel->setStyleSheet("font-weight: bold; color: #ff6b6b;");
    combatLayout->addWidget(m_combatMonsterHpLabel);

    // v3.0.0 slice 3.1: pick the target. One row per living monster; group
    // encounters otherwise collapse into the single label above.
    m_combatTargetList = new QListWidget(m_combatGroup);

    // v3.0.0 slice 3.8: combat visual feedback timer
    m_combatFxTimer = new QTimer(this);
    m_combatFxTimer->setSingleShot(true);
    connect(m_combatFxTimer, &QTimer::timeout, this, [this]() {
        if (m_combatGroup) {
            m_combatGroup->setStyleSheet("");
        }
    });
    m_combatTargetList->setMaximumHeight(90);
    m_combatTargetList->setFocusPolicy(Qt::NoFocus);
    m_combatTargetList->setToolTip("Select the monster to attack, cast at, or use an item on.");
    combatLayout->addWidget(m_combatTargetList);

    QHBoxLayout* combatBtnLayout = new QHBoxLayout();
    m_combatAttackBtn = new QPushButton("Attack", m_combatGroup);
    m_combatDefendBtn = new QPushButton("Defend", m_combatGroup);
    m_combatFleeBtn = new QPushButton("Flee", m_combatGroup);
    m_combatUseItemBtn = new QPushButton("Item", m_combatGroup);
    m_combatSpellBtn = new QPushButton("Spell", m_combatGroup);
    m_combatRowBtn = new QPushButton("Row", m_combatGroup);
        m_combatRowBtn->setToolTip("Move the character whose turn it is. During their turn the acting\n"
                                   "participant is the one the player controls.");
        m_combatGroupLabel = new QLabel("Group: 0", m_combatGroup);

        m_combatAttackBtn->setFocusPolicy(Qt::NoFocus);
        m_combatDefendBtn->setFocusPolicy(Qt::NoFocus);
        m_combatFleeBtn->setFocusPolicy(Qt::NoFocus);
        m_combatUseItemBtn->setFocusPolicy(Qt::NoFocus);
        m_combatSpellBtn->setFocusPolicy(Qt::NoFocus);
        m_combatRowBtn->setFocusPolicy(Qt::NoFocus);

        combatBtnLayout->addWidget(m_combatAttackBtn);
        combatBtnLayout->addWidget(m_combatDefendBtn);
        combatBtnLayout->addWidget(m_combatFleeBtn);
        combatBtnLayout->addWidget(m_combatUseItemBtn);
        combatBtnLayout->addWidget(m_combatSpellBtn);
        combatBtnLayout->addWidget(m_combatRowBtn);
        combatBtnLayout->addWidget(m_combatGroupLabel);
        combatLayout->addLayout(combatBtnLayout);

    m_combatGroup->setVisible(false);
    rightPanelLayout->addWidget(m_combatGroup);

    // Combat button connections
    connect(m_combatAttackBtn, &QPushButton::clicked, this, &DungeonDialog::on_combatAttackButton_clicked);
    connect(m_combatDefendBtn, &QPushButton::clicked, this, &DungeonDialog::on_combatDefendButton_clicked);
    connect(m_combatFleeBtn, &QPushButton::clicked, this, &DungeonDialog::on_combatFleeButton_clicked);
    connect(m_combatUseItemBtn, &QPushButton::clicked, this, &DungeonDialog::on_combatUseItemButton_clicked);
    connect(m_combatSpellBtn, &QPushButton::clicked, this, &DungeonDialog::on_combatSpellButton_clicked);
    connect(m_combatRowBtn, &QPushButton::clicked, this, [this]() {
        // Move the character whose turn it is. During their turn the acting
        // participant is the one the player controls.
        if (!m_inCombat || !m_combatState || !m_turnEngine) return;
        const int idx = activePlayerIndex();
        if (idx < 0) return;
        const CombatParticipant& p = m_combatState->participant(idx);
        if (!p.isPlayer) return;

        togglePlayerRow(idx);
        logMessage(QString("%1 moves to the %2 row.")
                       .arg(p.name)
                       .arg(m_combatState->participant(idx).row == CombatRow::Front
                                ? "front" : "back"));
        updateCombatUI();
    });
}

void DungeonDialog::enterLevel(int level, bool movingUp)
{
    m_breadcrumbPath.clear();
    m_visitedTiles.clear();
    // Clear treasures specifically at the start of level generation
    m_treasurePositions.clear();
    m_lockedChests.clear();
    m_chestKeys.clear();
    gameStateManager* gsm = gameStateManager::instance();

    // Theme drives the floor's population and difficulty. In the Abyss we
    // use the Abyss theme and a separate registry (floors 1-10) so it never
    // collides with the main dungeon's 1-15.
    FloorTheme theme;
    DungeonLevelRegistry* registryPtr;
    if (m_inAbyss) {
        theme = AbyssThemes::forLevel(level);
        registryPtr = &m_abyssRegistry;
        m_abyssFloor = level;
    } else {
        theme = DungeonThemes::forLevel(level);
        registryPtr = &DungeonLevelRegistry::instance();
    }
    DungeonLevelRegistry& registry = *registryPtr;

    // Restoring a floor the party has already visited: keep it as they left it.
    if (registry.hasLevel(level)) {
        const LevelSnapshot* snap = registry.level(level);
        m_monsterPositions = snap->monsterPositions;
        rebuildFloorMonsters();
        m_treasurePositions = snap->treasurePositions;
        m_lootChests = snap->lootChests;
        m_droppedItems = snap->droppedItems;
        m_chestTraps = snap->chestTraps;
        m_visitedTiles = snap->visitedTiles;
        m_stairsUpPosition = snap->stairsUp;
        m_stairsDownPosition = snap->stairsDown;
        m_trapPositions = snap->trapPositions;
        m_triggeredTraps = snap->triggeredTraps;
        rebuildFloorTraps();
        m_openedChests = snap->openedChests;
        // v6.2.0 slice 6.2c: restore lever puzzles.
        m_puzzleLeverPositions = snap->puzzleLeverPositions;
        m_puzzleLeverChest = snap->puzzleLeverChest;
        m_solvedPuzzles = snap->solvedPuzzles;
        rebuildFloorDoors();
        rebuildFloorChests();
        m_roomFloorTiles.clear();

        // Some of the cleared monsters have moved back in.
        QRandomGenerator respawnRng(static_cast<quint32>(level * 7919 + 13));
        const QList<QVariantMap>& table = gameStateManager::instance()->getMonsterData();
        const QStringList bandPool = EncounterBuilder::thematicMonstersForFloor(table, level);
        const QList<QString> weightedPool = EncounterBuilder::weightedExpansion(bandPool, table, level);
        registry.respawnMonsters(level, 0.3, theme.monsterCount, respawnRng, weightedPool, m_obstaclePositions);
        m_monsterPositions = registry.level(level)->monsterPositions;
        rebuildFloorMonsters();

        QPair<int, int> landing = movingUp ? m_stairsDownPosition : m_stairsUpPosition;
        gsm->setDungeonLevel(level);
        gsm->setGameValue("DungeonX", landing.first);
        gsm->setGameValue("DungeonY", landing.second);
        revealAroundPlayer(landing.first, landing.second);
        m_visitedTiles.insert(landing);
        updateLocation(QString("Dungeon Level %1 — %2, (%3, %4)")
                       .arg(level).arg(theme.name).arg(landing.first).arg(landing.second));
        drawMinimap();
        logMessage(QString("You return to **%1** (Level %2).").arg(theme.name).arg(level));
        // Restore torch fuel from the snapshot.
        m_torchFuel = snap->torchTurnsRemaining;
        updateObjectiveLabel();
        syncAbyssState();
        return;
    }

    // 1. Generate the map using Room-and-Corridor logic
    // Seed by level to ensure the layout is deterministic
    QRandomGenerator levelRng(level + 12345);
    // We pass a 'Room Count' instead of 'Obstacle Count'.
    generateRandomObstacles(40, levelRng);
    // 2. Place Stairs and Special Tiles
    // These must be called AFTER generateRandomObstacles so they know where the floor is.
    generateStairs(levelRng);
    // Treasures go on the freshly generated floor (never walls/stairs), from a
    // dedicated seeded RNG so the whole floor is reproducible per level.
    QRandomGenerator treasureRng(static_cast<quint32>(level * 2654435761u) ^ 0x9E3779B9u);
    populateRandomTreasures(level, theme.treasureCount, treasureRng);
    // Scale the number of special tiles with the theme.
    generateSpecialTiles(theme.monsterCount + theme.trapCount, levelRng);
    // v6.2.0 slice 6.2c: place a rune-lever puzzle linked to a locked chest.
    generatePuzzles(levelRng);

    // 3. Boss floors get their guardian placed on a room tile.
    if (theme.isBossFloor && !theme.bossName.isEmpty()) {
        QList<QPair<int, int>> roomTiles = m_roomFloorTiles.values();
        if (!roomTiles.isEmpty()) {
            QPair<int, int> bossPos = roomTiles.at(levelRng.bounded(roomTiles.size()));
            if (bossPos != m_stairsUpPosition && bossPos != m_stairsDownPosition) {
                m_floorMonsters.spawn(bossPos, theme.bossName, /*replaceExisting*/true);
                syncFloorMonstersToMaps();
                logMessage(QString("<font color='red'>A dreadful presence stirs: %1!</font>")
                           .arg(theme.bossName));
            }
        }
    }

    // 4. Determine Landing Position
    // Arrive at the Down stairs if moving Up, or Up stairs if moving Down
    QPair<int, int> landingPos = movingUp ? m_stairsDownPosition : m_stairsUpPosition;

    // 5. Persist this floor so it survives leaving and returning.
    LevelSnapshot snap;
    snap.level = level;
    snap.depth = level;
    snap.generated = true;
    snap.monsterPositions = m_monsterPositions;
    snap.treasurePositions = m_treasurePositions;
    snap.visitedTiles = m_visitedTiles;
    snap.stairsUp = m_stairsUpPosition;
    snap.stairsDown = m_stairsDownPosition;
    snap.trapPositions = m_trapPositions;
    snap.triggeredTraps = m_triggeredTraps;
    snap.openedChests = m_openedChests;
    // v6.2.0 slice 6.2c: persist lever puzzles so returning to the floor keeps them.
    snap.puzzleLeverPositions = m_puzzleLeverPositions;
    snap.puzzleLeverChest = m_puzzleLeverChest;
    snap.solvedPuzzles = m_solvedPuzzles;
    rebuildFloorChests();
    rebuildFloorMonsters();
    syncFloorMonstersToMaps();
    syncFloorTrapsToMaps();
    syncFloorDoorsToMaps();
    registry.store(snap);

    // 6. Update Game State and UI
    gsm->setDungeonLevel(level);
    gsm->setGameValue("DungeonX", landingPos.first);
    gsm->setGameValue("DungeonY", landingPos.second);
    revealAroundPlayer(landingPos.first, landingPos.second);
    m_visitedTiles.insert(landingPos);
    updateLocation(QString("Dungeon Level %1 — %2, (%3, %4)")
                   .arg(level).arg(theme.name).arg(landingPos.first).arg(landingPos.second));
    drawMinimap();
    logMessage(QString("You have entered **%1** (Dungeon Level %2).").arg(theme.name).arg(level));
    // Recommended level hint (v4.0.0 slice 4.5): tell the player how deep they
    // are relative to their party, so a wall is a warning and not a surprise.
    logMessage(QString("<font color='#8fa'>%1</font>")
               .arg(MonsterBalance::floorHint(level)));
    if (!theme.description.isEmpty()) {
        logMessage(QString("<font color='gray'>%1</font>").arg(theme.description));
    }
    // Light a fresh torch on a new floor.
    m_torchFuel = DEFAULT_TORCH_FUEL;
    registry.levelForEdit(level).torchTurnsRemaining = m_torchFuel;
    updateObjectiveLabel();
    syncAbyssState();
}



void DungeonDialog::on_mapButton_clicked()
{
    logMessage("You start looking at your map.");
    if (m_standaloneMinimap->isVisible()) {
        m_standaloneMinimap->hide();
    } else {
        m_standaloneMinimap->show();
        this->activateWindow();
        drawMinimap();
    }
    openAutomap();
}

// Dead-character corpses on a floor, read from the character save files
// (isAlive==false, not yet in the city, on this level) -> (x, y).
QSet<QPair<int, int>> DungeonDialog::deadBodyPositionsOnFloor(int level) const
{
    QSet<QPair<int, int>> bodies;
    const QString dir = "data/characters";
    QDir dirObj(dir);
    if (!dirObj.exists()) return bodies;
    const auto files = dirObj.entryList(QStringList{"*.json"}, QDir::Files);
    for (const auto& fn : files) {
        QFile f(dir + "/" + fn);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        f.close();
        if (!doc.isObject()) continue;
        const QJsonObject obj = doc.object();
        // isAlive missing/null => alive (not a body); explicit false => dead.
        const QJsonValue alive = obj.value("isAlive");
        if (alive.isNull() || alive.toBool()) continue;
        if (obj.value("inCity").toBool()) continue;                   // already home
        if (obj.value("DungeonLevel").toInt() != level) continue;     // other floor
        const int x = obj.value("DungeonX").toInt();
        const int y = obj.value("DungeonY").toInt();
        if (x < 0 || y < 0) continue;
        bodies.insert({x, y});
    }
    return bodies;
}

// Single source of truth for corpses on a floor: dropped bodies (m_bodyPositions)
// plus dead characters from their save files on this level. Used by both the
// minimaps and the automap so every map view renders identical things.
QSet<QPair<int, int>> DungeonDialog::corpsePositionsOnFloor(int level) const
{
    QSet<QPair<int, int>> bodies = deadBodyPositionsOnFloor(level);
    bodies.unite(m_bodyPositions);
    return bodies;
}

void DungeonDialog::openAutomap()
{
    gameStateManager* gsm = gameStateManager::instance();
    int x = gsm->getGameValue("DungeonX").toInt();
    int y = gsm->getGameValue("DungeonY").toInt();
    int z = gsm->getGameValue("DungeonLevel").toInt();
    QString facing = m_compassLabel->text().replace("Facing ", "").toUpper();

    AutomapDialog* dlg = new AutomapDialog(this);
    // v6.2.0 slice 6.2e: show the real explored map + stairs + exit/entrance
    // instead of the bare position dot. Floor 1's up/down stairs are the
    // surface exit/entrance; deeper floors show only the U/D stairs.
    DungeonMapData data;
    data.visited = m_visitedTiles;
    data.stairsUp = m_stairsUpPosition;
    data.stairsDown = m_stairsDownPosition;
    data.exitPos = (z == 1) ? m_stairsUpPosition : QPair<int, int>{-1, -1};
    data.entrancePos = (z == 1) ? m_stairsDownPosition : QPair<int, int>{-1, -1};
    data.level = z;
    // Same corpse set the minimaps use (single source of truth), so every
    // map view shows identical things.
    data.bodies = corpsePositionsOnFloor(z);
    dlg->setMapData(data);
    dlg->updatePlayerPosition(x, y, facing);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show();
}

void DungeonDialog::on_pickupButton_clicked()
{
    gameStateManager* gsm = gameStateManager::instance();
    QPair<int, int> pos = {
        gsm->getGameValue("DungeonX").toInt(),
        gsm->getGameValue("DungeonY").toInt()
    };
    if (m_treasurePositions.contains(pos)) {
        processTreasureOpening();
    } else {
        logMessage("There is nothing here to pick up.");
    }
}

void DungeonDialog::on_dropButton_clicked() 
{
    gameStateManager* gsm = gameStateManager::instance();

    int x = gsm->getGameValue("DungeonX").toInt();
    int y = gsm->getGameValue("DungeonY").toInt();
    QPair<int, int> pos = {x, y};
    m_bodyPositions.insert(pos);
    
    // Check if the player is actually carrying a body
    // Assuming "IsCarryingBody" is a flag in your gameStateManager
    if (gsm->getGameValue("IsCarryingBody").toBool()) {
        
        // Get current position
        int curX = gsm->getGameValue("DungeonX").toInt();
        int curY = gsm->getGameValue("DungeonY").toInt();
        QPair<int, int> pos = {curX, curY};

        // Logic to check if the player is actually carrying a body would go here
        // For now, we add the tile at the current location
        m_bodyPositions.insert(pos);
        // Update GameState: No longer carrying, and place body on map
        gsm->setGameValue("IsCarryingBody", false);
        
        // You might want to add this to a specific set like m_monsterPositions 
        // or a new m_deadBodyPositions if you want it to persist/be seen.
        // For now, we log the action:
        logMessage("<font color='gray'>You carefully lay the carried body onto the cold stone floor.</font>");
        
        // Refresh view to show the dropped object if applicable
        renderWireframeView();
    } else {
        logMessage("You aren't carrying anything to drop.");
    }
    drawMinimap();
}

void DungeonDialog::on_teleportButton_clicked() 
{ 
    gameStateManager* gsm = gameStateManager::instance();
    int newX, newY;
    QPair<int, int> newPos;
    // 1. Find a random valid location (not a wall)
    do {
        newX = QRandomGenerator::global()->bounded(MAP_SIZE);
        newY = QRandomGenerator::global()->bounded(MAP_SIZE);
        newPos = {newX, newY};
    } while (m_obstaclePositions.contains(newPos));
    // 2. Update the Game State
    gsm->setGameValue("DungeonX", newX);
    gsm->setGameValue("DungeonY", newY);
    // 3. Log the event to the user
    logMessage(QString("A mystical force teleports you to (%1, %2)!")
               .arg(newX).arg(newY));
    // 4. Update the UI
    updateLocation(QString("Dungeon Level %1, (%2, %3)")
                   .arg(gsm->getGameValue("DungeonLevel").toInt()).arg(newX).arg(newY));
    // Refresh the map and trigger encounter checks at the new location
    drawMinimap();
    DungeonHandlers::handleTreasure(this, newX, newY);
    DungeonHandlers::handleTrap(this, newX, newY);
    DungeonHandlers::handleEncounters(this, newX, newY);
    // Emit the signal defined in the header
    emit teleporterUsed();
}

void DungeonDialog::on_fightButton_clicked()
{
    gameStateManager* gsm = gameStateManager::instance();
    QPair<int, int> pos = {
        gsm->getGameValue("DungeonX").toInt(),
        gsm->getGameValue("DungeonY").toInt()
    };

    if (!startCombatAt(pos)) {
        logMessage("There is nothing to fight here.");
    }
}

bool DungeonDialog::startCombatAt(const QPair<int, int>& pos)
{
    if (!m_floorMonsters.contains(pos)) return false;

    gameStateManager* gsm = gameStateManager::instance();
    QString monsterName = m_floorMonsters.nameAt(pos);
    int level = gsm->getGameValue("DungeonLevel").toInt();
    bool isBoss;
    if (m_inAbyss) {
        isBoss = AbyssThemes::isBossFloor(level)
                 && monsterName == AbyssThemes::bossNameForLevel(level);
    } else {
        isBoss = BossEncounter::hasBoss(level) && monsterName == BossEncounter::bossName(level);
    }

    m_combatMonsterName = monsterName;
    m_combatMonsterLevel = level;
    m_combatIsBoss = isBoss;
    m_inCombat = true;

    // Build combat encounter
    m_combatState->clear();
    m_combatState->resetStolenGold();

    // Add party members
    auto& members = gsm->getPartyMembers();
    // HP is the source of truth for participation (consistent with the wipe
    // failsafe in CombatDeathHandler/DeathRecovery): a member with hp > 0 fights
    // even if a stale isAlive flag is false; only hp <= 0 is excluded. A lone
    // hp>0 member must never be dropped here or the fight starts with 0 players
    // and instant-wipes.
    for (int i = 0; i < members.size(); ++i) {
        const Character& c = members[i];
        if (c.hp <= 0) continue;

        CombatParticipant p;
        p.name = c.name;
        p.isPlayer = true;
        p.isAlive = (c.hp > 0);
        p.charIdx = i;
        p.hp = c.hp;
        p.maxHp = c.maxHp;
        p.level = c.level;
        p.att = 5 + c.level + (c.effectiveStrength() - 10) / 2;
        p.def = 10 + (c.effectiveDexterity() - 10) / 2;
        p.speed = c.effectiveDexterity();
        p.dex = c.effectiveDexterity();
        p.mana = c.mana;
        p.maxMana = c.maxMana;

        // Default position: the first two members form the front line, the rest
        // stand behind them. The player can move anyone with the Row button.
        p.row = (i < 2) ? CombatRow::Front : CombatRow::Back;
        // A member holding a bow or casting is not modelled as ranged here;
        // player melee reaches the front line of the enemy, which is everyone
        // (monsters have no row to hide behind), so players stay non-ranged.

        // Add weapon bonus
        for (const HeldItem& item : c.equipped) {
            if (const ItemDef* def = ItemDatabase::instance().byName(item.name)) {
                if (def->slot() == ItemSlot::MainHand || def->slot() == ItemSlot::OffHand) {
                    p.att += def->att;
                }
                if (def->slot() == ItemSlot::Body || def->slot() == ItemSlot::Head ||
                    def->slot() == ItemSlot::OffHand) {
                    p.def += def->def;
                }
            }
        }

        m_combatState->addParticipant(p);
        // Copy the character's skill levels so skill checks can consult them.
        CombatParticipant& combatParticipant = m_combatState->participant(m_combatState->participantCount() - 1);
        combatParticipant.skillLevels = c.skillLevels;
    }

    // Remember the current character's combat participant (the acting player in tick mode).
    if (m_combatState) {
        const QString curName = gsm->getPartyMember(gsm->getCurrentCharacterIndex()).name;
        for (int i = 0; i < m_combatState->participantCount(); ++i)
            if (m_combatState->participant(i).isPlayer && m_combatState->participant(i).name == curName) {
                m_currentCharParticipant = i;
                break;
            }
    }
    // Active character starts as the current character.
    m_activeCharParticipant = m_currentCharParticipant;
    m_activeCharIdx = gsm->getCurrentCharacterIndex();

    // Add monsters
    if (isBoss) {
        // Abyss boss floors (5/10) use the Abyssal boss builder; the main
        // dungeon floor 16 is the Prince (full final-boss stats); other
        // main-dungeon bosses use the standard floor-boss tier.
        QVariantMap bossData;
        if (m_inAbyss) {
            bossData = BossEncounter::buildAbyssBoss(level);
        } else if (level == 16 && monsterName == Endgame::finalBossName()) {
            bossData = Endgame::buildFinalBoss();
        } else {
            bossData = BossEncounter::buildBoss(level);
        }
        CombatParticipant boss;
        boss.name = monsterName;
        boss.isPlayer = false;
        boss.isAlive = true;
        boss.hp = bossData["hp"].toInt();
        boss.maxHp = boss.hp;
        boss.att = bossData["att"].toInt();
        boss.def = bossData["def"].toInt();
        boss.speed = bossData["speed"].toInt();
        boss.dex = bossData["dex"].toInt();
        boss.level = bossData["level"].toInt();
        boss.damageMod = bossData["damageMod"].toInt();
        boss.swings = bossData["swings"].toInt();
        // Calibrate the boss's combat skill so its attack routes through the
        // 6.1b skill-check path (same calibration as regular monsters).
        EncounterBuilder::applyMonsterSkill(boss);
        m_combatState->addParticipant(boss);
    } else {
        // Monster stats come from the game's own MDATA5 table (loaded by
        // gameStateManager): hits = HP, att/def, numGroups x ingroup = the
        // encounter size.
        QList<CombatParticipant> monsters = EncounterBuilder::buildEncounter(
            monsterName, gsm->getMonsterData(),
            gsm->getNgPlusLevel(),
            gsm->getGameValue("DungeonLevel").toInt());
        for (const auto& m : monsters) {
            m_combatState->addParticipant(m);
        }
    }

    // Caveat 3: optional participation — if the setting is off, companions stay
    // stowaways and don't join the fight.
    const QSettings settings("src/game_settings.ini", QSettings::IniFormat);
    const bool companionsFight = settings.value("Game/companionsFight", true).toBool();
    const QMap<QString, int> owned = companionsFight ? gsm->getOwnedCompanions()
                                                     : QMap<QString, int>();
    for (auto it = owned.cbegin(); it != owned.cend(); ++it) {
        const QString& name = it.key();
        if (it.value() <= 0)
            continue;
        const int storedHp = gsm->getCompanionHp(name);
        if (storedHp == 0)
            continue; // downed companion doesn't fight (revives on return to city / Heal)
        const int maxHp = gsm->companionMaxHp(name);
        const int curHp = (storedHp < 0) ? maxHp : qMin(storedHp, maxHp);

        CombatParticipant p;
        p.name = name;
        p.isCompanion = true;   // auto-act (not UI-driven)
        p.isAlive = curHp > 0;
        p.hp = curHp;
        p.maxHp = maxHp;
        // Base offense/defense from the monster table; HP uses the unscaled model max.
        const auto parts = EncounterBuilder::buildEncounter(
            name, gsm->getMonsterData(), gsm->getNgPlusLevel(), level);
        if (!parts.isEmpty()) {
            const CombatParticipant& mp = parts.first();
            p.att = mp.att; p.def = mp.def; p.speed = mp.speed; p.dex = mp.dex;
            p.level = mp.level; p.damageMod = mp.damageMod; p.swings = mp.swings;
        } else {
            p.att = 5; p.def = 5; p.speed = 5; p.dex = 5; p.level = 1;
        }
        p.statusFlags = gsm->getCompanionStatus(name);
        // Restore persisted status durations (caveat 2).
        const QVariantMap durs = gsm->companionStatusDurations(name);
        p.poisonDuration    = durs.value("poison", 0).toInt();
        p.blindDuration     = durs.value("blind", 0).toInt();
        p.fireDuration      = durs.value("fire", 0).toInt();
        p.confusionDuration = durs.value("confusion", 0).toInt();
        p.slowDuration      = durs.value("slow", 0).toInt();
        p.stunDuration      = durs.value("stun", 0).toInt();
        // Caveat 5: a companion whose bind broke (explicitly 0) fights the party
        // as a hostile enemy; otherwise it's a friendly ally.
        p.hostile = gsm->companionBindBroken(name);
        p.isPlayer = !p.hostile; // hostile companions are enemies, not ally targets
        p.row = CombatRow::Front;
        m_combatState->addParticipant(p);
    }

    // Start combat
    m_turnEngine->startRound();
    m_combatGroup->setVisible(true);
    updateCombatUI();

    logMessage(QString("<font color='red'>⚔️ Combat begins with %1!</font>").arg(monsterName));

    // Tick-based combat (design §1/§4): group monsters, resolve the first tick,
    // then run the tick timer (semi-auto real-time).
    buildMonsterGroups();
    QString first = resolveCombatTick(true);
    if (!first.isEmpty()) logMessage(first);
    if (m_inCombat) startCombatTick();

    return true;
}

// --- Combat Action Slots ---
void DungeonDialog::on_combatAttackButton_clicked()
{
    if (!m_inCombat || !m_combatState) return;

    // Manual attack: queue it and let the tick resolve the whole round
    // (attackFor on the acting player, then companions/enemies/status/victory).
    int targetIdx = selectedMonsterIndex();
    if (targetIdx < 0) targetIdx = selectFirstLivingMonster();
    if (targetIdx < 0) return;

    setPendingAction(PendingAction::Attack, targetIdx);
    const QString out = resolveCombatTick(true);
    if (!out.isEmpty()) logMessage(out);
}

void DungeonDialog::on_combatDefendButton_clicked()
{
    if (!m_inCombat || !m_combatState) return;
    setPendingAction(PendingAction::Defend, -1);
    const QString out = resolveCombatTick(true);
    if (!out.isEmpty()) logMessage(out);
}

void DungeonDialog::on_combatFleeButton_clicked()
{
    fleeCombat();
}

bool DungeonDialog::fleeCombat()
{
    if (!m_inCombat || !m_combatActions) return false;

    // Force the current character as the fleer (explicit actor via the
    // combat-state forced cursor; the tick itself uses explicit actors).
    m_combatState->setForcedCurrent(activePlayerIndex());
    QString result;
    const bool fled = m_combatActions->flee(result);
    m_combatState->clearForcedCurrent();
    logMessage(result);

    if (fled) {
        // Remove the monster from the map so the player can step onto this
        // tile again without combat restarting immediately.
        QPair<int, int> pos = getCurrentPosition();
        m_floorMonsters.remove(pos);
        syncFloorMonstersToMaps();
        renderWireframeView();
        drawMinimap();

        stopCombatTick();
        m_inCombat = false;
        m_combatGroup->setVisible(false);
        logMessage("You flee from combat!");
    } else {
        // Failed to flee — monsters/companions/status act this tick (player
        // step skipped: the flee attempt was the player's action).
        stopCombatTick();
        const QString out = resolveCombatTick(false);
        if (!out.isEmpty()) logMessage(out);
        startCombatTick();
    }
    updateCombatUI();
    return fled;
}

void DungeonDialog::on_combatUseItemButton_clicked()
{
    if (!m_inCombat || !m_combatActions) return;

    // Offer the party member's actual usable items instead of guessing at the
    // first name containing "healing". isConsumable() is the same rule
    // Character::useConsumable() enforces, so every listed item really works.
    gameStateManager* gsm = gameStateManager::instance();
    Character& c = gsm->getPartyMember(gsm->getCurrentCharacterIndex());

    QStringList names;
    QList<int> slotIndices;   // 'slots' is a Qt macro, so not a valid name
    for (int i = 0; i < c.inventory.size(); ++i) {
        if (!Character::isConsumable(c.inventory[i])) continue;
        slotIndices << i;
        const HeldItem& item = c.inventory[i];
        QString label = item.name;
        if (item.M4ED4 > 1) label += QString(" (x%1)").arg(item.M4ED4);
        names << label;
    }

    if (slotIndices.isEmpty()) {
        logMessage("No usable items in inventory.");
        return;
    }

    bool ok = false;
    const QString chosen = QInputDialog::getItem(this, "Use Item",
        "Choose an item to use:", names, 0, false, &ok);
    if (!ok || chosen.isEmpty()) return;

    const int listIdx = names.indexOf(chosen);
    if (listIdx < 0 || listIdx >= slotIndices.size()) return;

    const int active = activePlayerIndex();
    if (active < 0) return;

    // Item used immediately (explicit actor via useItemFor), then resolve the
    // rest of the round without a second player step, and resume the tick.
    stopCombatTick();
    QString result;
    m_combatActions->useItemFor(active, slotIndices[listIdx], c, result);
    logMessage(result);
    updateCombatUI();
    syncCombatToGameState();
    const QString out = resolveCombatTick(false);
    if (!out.isEmpty()) logMessage(out);
    startCombatTick();
}

void DungeonDialog::on_combatSpellButton_clicked()
{
    if (!m_inCombat || !m_combatActions) return;
    // The spell dialog casts from the current character; pin the combat-state
    // current participant to the acting player for the dialog's duration.
    m_combatState->setForcedCurrent(activePlayerIndex());
    on_spellButton_clicked();
}

void DungeonDialog::updateCombatTickUI()
{
    if (m_combatGroupLabel && m_combatState)
        m_combatGroupLabel->setText(QString("Group: %1").arg(m_combatState->selectedGroup()));
}

int DungeonDialog::participantForCharacter(int charIdx) const
{
    if (!m_combatState || charIdx < 0) return -1;
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const CombatParticipant& p = m_combatState->participant(i);
        if (p.isPlayer && p.charIdx == charIdx && p.isAlive) return i;
    }
    return -1;
}

void DungeonDialog::switchActiveCharacter(int dir)
{
    if (!m_combatState) return;
    QList<int> charIdxs;
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const CombatParticipant& p = m_combatState->participant(i);
        if (p.isPlayer && p.isAlive) charIdxs.append(p.charIdx);
    }
    std::sort(charIdxs.begin(), charIdxs.end());
    if (charIdxs.isEmpty()) return;
    int pos = charIdxs.indexOf(m_activeCharIdx);
    if (pos < 0) pos = 0;
    int nxt = (pos + dir) % charIdxs.size();
    if (nxt < 0) nxt += charIdxs.size();
    setActiveCharacter(charIdxs[nxt]);
}

void DungeonDialog::setActiveCharacter(int charIdx)
{
    auto* gsm = gameStateManager::instance();
    if (!gsm) return;
    const auto& members = gsm->getPartyMembers();
    if (charIdx < 0 || charIdx >= members.size()) return;
    const Character& c = members[charIdx];
    if (c.hp <= 0) return; // can't switch to a dead member (HP is truth)
    gsm->setCurrentCharacterIndex(charIdx);
    if (m_inCombat && m_combatState) {
        const int p = participantForCharacter(charIdx);
        if (p >= 0) { m_activeCharParticipant = p; m_activeCharIdx = charIdx; }
    }
    updateCombatActiveUI();
    updatePartyPanel();
    logMessage(QString("Active character: %1").arg(c.name));
}

void DungeonDialog::ensureActiveCharacterAlive()
{
    if (!m_combatState) return;
    if (m_activeCharParticipant >= 0 && m_activeCharParticipant < m_combatState->participantCount()) {
        const CombatParticipant& p = m_combatState->participant(m_activeCharParticipant);
        if (p.isPlayer && p.isAlive) return; // active still fine
    }
    // Active died/is invalid: switch to the next living player (by charIdx, wrap).
    QList<int> charIdxs;
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const CombatParticipant& p = m_combatState->participant(i);
        if (p.isPlayer && p.isAlive) charIdxs.append(p.charIdx);
    }
    std::sort(charIdxs.begin(), charIdxs.end());
    if (charIdxs.isEmpty()) { m_activeCharParticipant = -1; m_activeCharIdx = -1; updateCombatActiveUI(); updatePartyPanel(); return; }
    int startChar = -1;
    if (m_activeCharParticipant >= 0 && m_activeCharParticipant < m_combatState->participantCount())
        startChar = m_combatState->participant(m_activeCharParticipant).charIdx;
    int pick = charIdxs.first();
    for (int ci : charIdxs) { if (startChar < 0 || ci > startChar) { pick = ci; break; } }
    setActiveCharacter(pick);
}

void DungeonDialog::updateCombatActiveUI()
{
    // The active/controlling character is shown by the always-visible Party Status
    // (▶ marker on the active member); refresh that. The combat panel no longer
    // carries its own party/active lines.
    updatePartyPanel();
}

void DungeonDialog::updateCombatUI()
{
    if (!m_combatState) return;
    updateCombatTickUI();
    updateCombatActiveUI();

    // Monster HP
    QStringList monsterHp;
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const auto& p = m_combatState->participant(i);
        if (!p.isPlayer && p.isAlive) {
            monsterHp << QString("%1: %2/%3").arg(p.name).arg(p.hp).arg(p.maxHp);
        }
    }
    m_combatMonsterHpLabel->setText("Monster: " + (monsterHp.isEmpty() ? "None" : monsterHp.join(", ")));

    // Target list: one row per living monster, carrying its participant index.
    // The player's choice survives a refresh; if the chosen monster is gone the
    // selection moves to the first living one so play never stalls.
    if (m_combatTargetList) {
        const int previous = selectedMonsterIndex();
        const int actingIdx = m_turnEngine ? m_turnEngine->currentParticipantIndex() : -1;
        m_combatTargetList->blockSignals(true);
        m_combatTargetList->clear();
        for (int i = 0; i < m_combatState->participantCount(); ++i) {
            const auto& p = m_combatState->participant(i);
            if (p.isPlayer || !p.isAlive) continue;

            // One row per monster: name, HP, status. The row that is acting this
            // turn is marked with a marker so the player can see the turn order.
            QString label = QString("%1  %2/%3").arg(p.name).arg(p.hp).arg(p.maxHp);
            const QString status = combatStatusText(p);
            if (!status.isEmpty()) label += "  [" + status + "]";
            if (i == actingIdx) label.prepend("> ");

            auto* item = new QListWidgetItem(label, m_combatTargetList);
            item->setData(Qt::UserRole, i);
            if (i == previous) item->setSelected(true);
        }
        m_combatTargetList->blockSignals(false);

        // Nothing selected (first round, or the target died): pick the first.
        if (selectedMonsterIndex() < 0 && m_combatTargetList->count() > 0) {
            m_combatTargetList->setCurrentRow(0);
        }
    }
}

int DungeonDialog::selectedMonsterIndex() const
{
    if (!m_combatTargetList || !m_combatState) return -1;
    const QListWidgetItem* item = m_combatTargetList->currentItem();
    if (!item) return -1;

    const int idx = item->data(Qt::UserRole).toInt();
    if (idx < 0 || idx >= m_combatState->participantCount()) return -1;
    const auto& p = m_combatState->participant(idx);
    if (p.isPlayer || !p.isAlive) return -1;
    return idx;
}

bool DungeonDialog::togglePlayerRow(int participantIndex)
{
    if (!m_combatState) return false;
    if (participantIndex < 0 || participantIndex >= m_combatState->participantCount()) return false;

    CombatParticipant& p = m_combatState->participant(participantIndex);
    if (!p.isPlayer) return false;

    p.row = (p.row == CombatRow::Front) ? CombatRow::Back : CombatRow::Front;
    return true;
}

// v3.0.0 slice 3.8: combat visual feedback
bool DungeonDialog::combatFxEnabled()
{
    // Read from game state; default to enabled when the key is absent or empty.
    const QVariant v = gameStateManager::instance()->getGameValue("CombatFxEnabled");
    if (!v.isValid() || v.isNull()) return true;
    return v.toBool();
}

void DungeonDialog::flashCombatFx(bool damage)
{
    if (!combatFxEnabled()) return;
    if (!m_combatGroup) return;

    // Flash red on damage, green on heal. The timer clears it after 200ms.
    const QString color = damage ? "rgba(255,0,0,0.3)" : "rgba(0,255,0,0.3)";
    m_combatGroup->setStyleSheet(
        QString("QGroupBox { background-color: %1; }").arg(color));
    if (m_combatFxTimer) {
        m_combatFxTimer->start(200);
    }
}

QString DungeonDialog::combatGroupStyleSheet() const
{
    return m_combatGroup ? m_combatGroup->styleSheet() : QString();
}

QString DungeonDialog::combatStatusText(const CombatParticipant& p)
{
    QStringList parts;
    if (p.poisonDuration > 0) parts << QString("poison %1").arg(p.poisonDuration);
    if (p.fireDuration > 0)   parts << QString("fire %1").arg(p.fireDuration);
    if (p.blindDuration > 0)  parts << QString("blind %1").arg(p.blindDuration);
    if (p.confusionDuration > 0) parts << QString("confused %1").arg(p.confusionDuration);
    if (p.stunDuration > 0)   parts << QString("stunned %1").arg(p.stunDuration);
    if (p.slowDuration > 0)   parts << QString("slowed %1").arg(p.slowDuration);
    if (p.isDefending)        parts << "defending";
    return parts.join(", ");
}

int DungeonDialog::selectFirstLivingMonster()
{
    if (!m_combatState || !m_combatTargetList) return -1;

    // The list may not have been built yet (or was cleared). Rebuild it from
    // the combat state so the fallback never depends on the caller's ordering.
    if (m_combatTargetList->count() == 0) {
        updateCombatUI();
        // updateCombatUI() auto-selects the first monster when it can.
        const int autoPicked = selectedMonsterIndex();
        if (autoPicked >= 0) return autoPicked;
    }

    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const auto& p = m_combatState->participant(i);
        if (p.isPlayer || !p.isAlive) continue;

        // Select the row that carries this index.
        for (int row = 0; row < m_combatTargetList->count(); ++row) {
            QListWidgetItem* item = m_combatTargetList->item(row);
            if (item && item->data(Qt::UserRole).toInt() == i) {
                m_combatTargetList->setCurrentRow(row);
                return i;
            }
        }
    }
    return -1;
}

// --- Tick-based combat engine (design §1/§4/§6) ---
int DungeonDialog::activePlayerIndex() const {
    if (!m_combatState) return -1;
    if (m_activeCharParticipant >= 0 && m_activeCharParticipant < m_combatState->participantCount()
        && m_combatState->participant(m_activeCharParticipant).isPlayer
        && m_combatState->participant(m_activeCharParticipant).isAlive)
        return m_activeCharParticipant;
    if (m_currentCharParticipant >= 0 && m_currentCharParticipant < m_combatState->participantCount()
        && m_combatState->participant(m_currentCharParticipant).isAlive)
        return m_currentCharParticipant;
    for (int i = 0; i < m_combatState->participantCount(); ++i)
        if (m_combatState->participant(i).isPlayer && m_combatState->participant(i).isAlive)
            return i;
    return -1;
}

int DungeonDialog::firstLivingMemberOfGroup(int groupIdx) const {
    if (!m_combatState) return -1;
    const QList<int> living = m_combatState->livingMembers(groupIdx);
    return living.isEmpty() ? -1 : living.first();
}

int DungeonDialog::firstLivingMonsterInHostileGroup() const {
    if (!m_combatState) return -1;
    for (int g = 0; g < m_combatState->groupCount(); ++g) {
        if (m_combatState->group(g)->attitude != Attitude::Hostile) continue;
        const int t = firstLivingMemberOfGroup(g);
        if (t >= 0) return t;
    }
    return -1;
}

bool DungeonDialog::isMonsterInAnyGroup(int participantIdx) const {
    if (!m_combatState) return false;
    for (int g = 0; g < m_combatState->groupCount(); ++g)
        for (int mi : m_combatState->group(g)->memberIndices)
            if (mi == participantIdx) return true;
    return false;
}

void DungeonDialog::provokeMonsterGroupOf(int monsterIdx) {
    if (!m_combatState) return;
    for (int g = 0; g < m_combatState->groupCount(); ++g) {
        for (int mi : m_combatState->group(g)->memberIndices) {
            if (mi == monsterIdx) {
                // Slice 6: attacking a Neutral/Friendly group forces it Hostile.
                if (m_combatState->group(g)->attitude != Attitude::Hostile)
                    m_combatState->setGroupAttitude(g, Attitude::Hostile);
                return;
            }
        }
    }
}

// Strip a trailing instance number ("Orc 2" -> "Orc") so combat participants
// can be matched against map tiles, which store the base monster name.
static QString monsterTemplateName(const QString& name)
{
    const int space = name.lastIndexOf(' ');
    if (space > 0) {
        bool ok = false;
        const QString suffix = name.mid(space + 1);
        if (suffix.size() <= 3 && suffix.toInt(&ok) && ok) return name.left(space);
    }
    return name;
}

void DungeonDialog::buildMonsterGroups() {
    if (!m_combatState) return;
    // Group the flat monster instances by template (strip a trailing " <digits>"
    // instance suffix). Players and companions are not monster groups; companions
    // auto-act and, if their bind breaks, spawn as their own Hostile group (§4).
    QMap<QString, QList<int>> groups;
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const CombatParticipant& p = m_combatState->participant(i);
        if (p.isPlayer || p.isCompanion) continue;
        groups[monsterTemplateName(p.name)].append(i);
    }
    for (auto it = groups.constBegin(); it != groups.constEnd(); ++it)
        m_combatState->addGroup(it.key(), it.value(), Attitude::Hostile, 0);
    if (m_combatState->groupCount() > 0) m_combatState->setSelectedGroup(0);
}

QString DungeonDialog::resolveCombatTick(bool includePlayerAction) {
    if (!m_inCombat || !m_combatState || !m_combatActions || !m_monsterAI) return "";
    QString out;
    ensureActiveCharacterAlive();
    const int active = activePlayerIndex();
    const int floorLvl = gameStateManager::instance()->getGameValue("DungeonLevel").toInt();
    const QString floorSuffix = QString(" — Floor %1").arg(floorLvl);

    // Categorized feed emission (spec §1–§5): each line carries its [Category].
    auto logLine = [&](const QString& category, const QString& message) {
        out += catTag(category, message) + "\n";
    };
    auto isKillMessage = [](const QString& m) {
        return m.contains("kills", Qt::CaseInsensitive) || m.contains("slain", Qt::CaseInsensitive)
            || m.contains("killed", Qt::CaseInsensitive) || m.contains("has fallen", Qt::CaseInsensitive);
    };

    // Spawn detection: snapshot roles up front so genuine arrivals/summons
    // (new monster indices) log as [Spawns], while a companion that turns
    // hostile (bind break) is NOT re-reported as a spawn.
    QSet<int> monsterBefore, companionBefore;
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const CombatParticipant& p = m_combatState->participant(i);
        if (p.isPlayer) continue;
        if (p.isCompanion) companionBefore.insert(i);
        else if (p.isAlive) monsterBefore.insert(i);
    }

    // 1. Aggression roll (§6): per non-hostile group. A flip grants a free
    //    opening strike and skips the party's AUTO-ATTACK this tick (manual
    //    pending actions still resolve).
    bool freeStrike = false;
    for (int g = 0; g < m_combatState->groupCount(); ++g) {
        if (m_combatState->group(g)->attitude == Attitude::Hostile) continue;
        const AggressionResult r = m_combatState->rollAggression(g, m_rng);
        if (r.flipped) {
            freeStrike = true;
            logLine("Monster", QString("%1 turns hostile! (free opening strike)").arg(m_combatState->group(g)->templateName));
        }
    }

    // 2. Party action. With auto-fight (default ON) every living party member
    //    acts: the active uses a queued manual Attack/Defend if the player
    //    targeted one; everyone else (and the active with no manual) auto-attacks
    //    a valid enemy. Without auto-fight, only the active acts (manual/auto).
    if (includePlayerAction && active >= 0) {
        const int xpPerHit = qMax(1, qRound(1.0 + floorLvl * 0.5));
        auto attackForXp = [&](int attackerIdx, int targetIdx) {
            QString r;
            const int dmg = m_combatActions->attackFor(attackerIdx, targetIdx, r);
            if (dmg > 0) {
                gameStateManager::instance()->addExperienceToParty(xpPerHit);
                r += QString(" · XP +%1").arg(xpPerHit);
            }
            const bool kill = isKillMessage(r);
            logLine(kill ? "Kills" : "Combat", r + (kill ? floorSuffix : QString()));
            return dmg;
        };
        if (m_autoAttack) {
            for (int i = 0; i < m_combatState->participantCount(); ++i) {
                CombatParticipant& p = m_combatState->participant(i);
                if (!p.isPlayer || p.hostile || !p.isAlive) continue;
                if (i == active && m_pending != PendingAction::None) {
                    const PendingAction act = m_pending;
                    const int tgt = m_pendingTarget;
                    m_pending = PendingAction::None;
                    if (act == PendingAction::Attack) {
                        int t = tgt;
                        if (t < 0) t = firstLivingMemberOfGroup(m_combatState->selectedGroup());
                        if (t < 0) t = selectFirstLivingMonster();
                        if (t >= 0) { provokeMonsterGroupOf(t); attackForXp(i, t); }
                    } else if (act == PendingAction::Defend) {
                        QString r; m_combatActions->defendFor(i, r); logLine("Combat", r);
                    }
                    // Spell/Item/Flee: applied immediately by their handlers; the active already acted.
                } else if (!freeStrike && !p.fightingOff) {
                    int t = firstLivingMemberOfGroup(m_combatState->selectedGroup());
                    if (t < 0) t = selectFirstLivingMonster();
                    if (t >= 0) { provokeMonsterGroupOf(t); attackForXp(i, t); }
                }
            }
        }
    }

    // 3. Companions: bind-decay (§4) + auto-attack a hostile group.
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        CombatParticipant& c = m_combatState->participant(i);
        if (!c.isCompanion || c.hostile || !c.isAlive) continue;
        if (c.bindStrength >= 0) {
            c.bindStrength--;
            if (c.bindStrength <= 0) {
                // Bind broke: the companion becomes a Hostile monster group (§4).
                c.hostile = true; c.isPlayer = false;
                m_combatState->addGroup(c.name, QList<int>{i}, Attitude::Hostile, 0);
                logLine("Monster", QString("%1's bind broke — it turns hostile!").arg(c.name));
                continue;
            }
        }
        const int t = firstLivingMonsterInHostileGroup();
        if (t >= 0 && t != i) {
            QString r; m_combatActions->attackFor(i, t, r);
            const bool kill = isKillMessage(r);
            logLine(kill ? "Kills" : "Party", r + (kill ? floorSuffix : QString()));
        }
    }

    // 4. Enemy group actions: each living monster in a Hostile group acts (§4/§6).
    for (int g = 0; g < m_combatState->groupCount(); ++g) {
        if (m_combatState->group(g)->attitude != Attitude::Hostile) continue;
        for (int mi : m_combatState->livingMembers(g)) {
            const QString r = m_monsterAI->takeTurnFor(mi);
            if (!r.isEmpty()) logLine("Monster", r);
        }
    }
    // Safety: any living non-player non-companion monster not grouped acts.
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const CombatParticipant& p = m_combatState->participant(i);
        if (p.isPlayer || p.isCompanion || !p.isAlive) continue;
        if (!isMonsterInAnyGroup(i)) { const QString r = m_monsterAI->takeTurnFor(i); if (!r.isEmpty()) logLine("Monster", r); }
    }
    // Genuine arrivals/summons this tick (new monster indices) — a companion
    // that turned hostile keeps its old index and is excluded via companionBefore.
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const CombatParticipant& p = m_combatState->participant(i);
        if (p.isPlayer || p.isCompanion || !p.isAlive) continue;
        if (!monsterBefore.contains(i) && !companionBefore.contains(i))
            logLine("Spawns", QString("%1 arrived/summoned (Floor %2)").arg(p.name).arg(floorLvl));
    }

    // 4b. Deaths: log them and drop dead monsters from the map positions.
    for (const QString& d : m_deathHandler->processDeaths())
        logLine("Kills", d + floorSuffix);
    // Remove ONE map tile per dead monster. Erasing by name (every tile carrying
    // a dead monster's name) used to wipe an entire pack off the map when a single
    // member died — drop the tile for the monster that actually died instead.
    bool removedPos = false;
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const CombatParticipant& p = m_combatState->participant(i);
        if (p.isPlayer || p.isCompanion || p.isAlive) continue;
        if (m_floorMonsters.removeOneNamed(monsterTemplateName(p.name)))
            removedPos = true;
    }
    if (removedPos) {
        syncFloorMonstersToMaps();
        renderWireframeView(); drawMinimap();
    }

    // 5. Tick status effects (per tick instead of per round).
    for (const QString& s : m_combatActions->tickStatusEffects()) logLine("Magic", s);

    // 6. Victory/cleanup.
    if (m_combatState->isCombatOver()) {
        if (m_deathHandler->isVictory()) handleVictory();
        else if (m_deathHandler->isPartyWipe()) { gameStateManager::instance()->removeDeadFromParty(); handlePartyWipe(); }
        stopCombatTick();
        return out;
    }

    // 7. UI + sync.
    updateCombatUI();
    syncCombatToGameState();
    return out;
}

void DungeonDialog::startCombatTick() {
    if (!m_combatTickTimer) {
        m_combatTickTimer = new QTimer(this);
        connect(m_combatTickTimer, &QTimer::timeout, this, &DungeonDialog::onCombatTickTimeout);
    }
    m_rng.seed(QRandomGenerator::system()->generate());
    m_combatTickTimer->setInterval(m_tickIntervalMs);
    m_combatTickTimer->start();
}

void DungeonDialog::stopCombatTick() {
    if (m_combatTickTimer) m_combatTickTimer->stop();
}

void DungeonDialog::onCombatTickTimeout() {
    const QString out = resolveCombatTick(true);
    if (!out.isEmpty()) logMessage(out);
    updatePartyPanel(); // live combat HP/row in the always-visible party status
}

void DungeonDialog::setPendingAction(PendingAction a, int target) {
    m_pending = a;
    m_pendingTarget = target;
}

void DungeonDialog::toggleDisengage() {
    if (!m_combatState) return;
    const int active = activePlayerIndex();
    if (active < 0 || active >= m_combatState->participantCount()) return;
    CombatParticipant& p = m_combatState->participant(active);
    if (!p.isPlayer) return;
    p.fightingOff = !p.fightingOff;
    logMessage(QString("%1 %2")
               .arg(p.name, p.fightingOff
                        ? QStringLiteral("disengaged — will skip auto-attack")
                        : QStringLiteral("re-engaged — will auto-attack")));
    updateCombatUI();
}

void DungeonDialog::selectGroup(int index) {
    if (!m_combatState) return;
    if (index >= 0 && index < m_combatState->groupCount()) {
        m_combatState->setSelectedGroup(index);
        updateCombatUI();
    }
}

void DungeonDialog::advanceCombat() {
    if (!m_inCombat || !m_turnEngine || !m_combatState) return;

    // Check combat end
    if (m_combatState->isCombatOver()) {
        if (m_deathHandler->isVictory()) {
            handleVictory();
        } else if (m_deathHandler->isPartyWipe()) {
            gameStateManager::instance()->removeDeadFromParty();
            handlePartyWipe();
        }
        return;
    }

    // Advance to next turn
    if (!m_turnEngine->nextTurn()) {
        // Round over — start new round
        m_turnEngine->startRound();
        // Tick status effects
        QStringList statusMsgs = m_combatActions->tickStatusEffects();
        for (const QString& msg : statusMsgs) logMessage(msg);
    }

    // If a monster or companion's turn, auto-act it
    if (m_turnEngine->hasCurrentParticipant() && !m_combatActions->isPlayerTurn()) {
        QString aiResult = autoActCombatTurn();
        logMessage(aiResult);
        // Flash red if the monster hit a player (damage feedback)
        if (aiResult.contains("damage") || aiResult.contains("slain")) {
            flashCombatFx(true);
        }
        QStringList deaths = m_deathHandler->processDeaths();
        for (const QString& d : deaths) logMessage(d);
        syncCombatToGameState();
        updateCombatUI();
        advanceCombat();  // Recurse until player turn or combat ends
    }
}

void DungeonDialog::handleVictory()
{
    stopCombatTick();
    gameStateManager* gsm = gameStateManager::instance();
    int level = gsm->getGameValue("DungeonLevel").toInt();

    // Calculate rewards from the same monster table the encounter came from.
    const QList<QVariantMap>& monsters = gsm->getMonsterData();
    int xp = VictoryReward::calculateXp(m_combatMonsterName, monsters, level, gsm->getNgPlusLevel());
    // Pass the NG+ cycle so the reward multiplier actually applies: without it
    // New Game Plus was all cost and no reward.
    int gold = VictoryReward::calculateGold(m_combatMonsterName, monsters, level, gsm->getNgPlusLevel());
    QStringList loot = VictoryReward::calculateLoot(m_combatMonsterName, monsters, level, gsm->getNgPlusLevel());

    // docs/ECS.md stage 3: one victory-loot event per victory, deduped by a
    // per-victory key; the reward/chest flow below remains the old path.
    ++m_victoryLootKey;
    m_deathLoot.enqueueVictoryLoot(m_victoryLootKey, m_combatMonsterName, loot, gold, xp);

    // Persistent Guild Encyclopedia: record the defeat (loot drops are
    // recorded when the chest is opened).
    {
        const QVariantMap be = BestiaryDialog::entry(m_combatMonsterName);
        Library::recordCreatureKilled(m_combatMonsterName, be.isEmpty() ? -1 : be.value("id").toInt());
    }

    // Boss bonus (NG+ reward multiplier applies to boss XP too, 7.0b)
    if (m_combatIsBoss) {
        xp = qRound(BossEncounter::bossXp(level) * Endgame::ngPlusRewardMultiplier(gsm->getNgPlusLevel()));
    }

    // Award rewards
    gsm->addExperienceToParty(xp);
    gsm->addGold(gold);

    // 6.4c: return gold stolen by thieves during the fight, on top of payout.
    if (m_combatState) {
        const int stolen = m_combatState->stolenGold();
        if (stolen > 0) {
            gsm->addGold(stolen);
            logMessage(QString("<font color='gold'>💰 Stolen gold returned: +%1 (thieves defeated).</font>").arg(stolen));
            m_combatState->resetStolenGold();
        }
    }

    // Award guild experience to living party members
    for (int i = 0; i < gsm->getParty().members.size(); ++i) {
        Character& member = gsm->getPartyMember(i);
        if (member.hp <= 0) continue;  // HP is truth: award XP to living members
        for (auto it = member.guildLevels.constBegin(); it != member.guildLevels.constEnd(); ++it) {
            member.addGuildExperience(it.key(), xp);
        }
    }

    // Report kill to the quest board so kill-quests progress.
    QuestBoardDialog::reportKill(m_combatMonsterName, level);

    logMessage(QString("<font color='gold'>🏆 Victory! Gained %1 XP and %2 gold.</font>").arg(xp).arg(gold));

    // Journal: record the victory.
    JournalDialog::addEntry(QStringLiteral("Combat"),
        QStringLiteral("Defeated %1 on floor %2 (+%3 XP, +%4 gold)")
            .arg(m_combatMonsterName).arg(level).arg(xp).arg(gold));
    if (m_combatIsBoss) {
        JournalDialog::addEntry(QStringLiteral("Combat"),
            QStringLiteral("Slew the boss %1 on floor %2!")
                .arg(m_combatMonsterName).arg(level));
    }

    // Loot is handed out via a post-combat treasure chest on the defeat tile
    // (6.4a) instead of being dumped directly into inventory. Gold was already
    // paid out above (addGold). The chest is opened later via the existing
    // Chest/Open flow and awards its contents unidentified.
    const QPair<int, int> lootPos = { gsm->getGameValue("DungeonX").toInt(),
                                     gsm->getGameValue("DungeonY").toInt() };
    if (!loot.isEmpty()) {
        QString trapType;
        if (QRandomGenerator::global()->bounded(100) < 45) {
            static const QStringList trapTypes = {"Teleporter", "Blackout", "Fate", "Item Destroyer"};
            trapType = trapTypes.at(QRandomGenerator::global()->bounded(trapTypes.size()));
        }
        m_floorChests.addLootChest(lootPos, loot, trapType);
        syncFloorChestsToMaps();
        logMessage(QString("<font color='gold'>📦 A treasure chest holds %1 loot item(s). Open it to claim.</font>").arg(loot.size()));
        // 6.4b: rig the chest with a trap (45% chance).
        if (!trapType.isEmpty())
            logMessage(QString("<font color='orange'>The chest is rigged with a %1 trap! Disarm it or cast Charm of Opening before opening.</font>").arg(trapType));
    }

    // Remove monster from map
    QPair<int, int> pos = { gsm->getGameValue("DungeonX").toInt(),
                            gsm->getGameValue("DungeonY").toInt() };
    m_floorMonsters.remove(pos);
    syncFloorMonstersToMaps();

    // Boss defeated?
    if (m_combatIsBoss) {
        DungeonLevelRegistry::instance().levelForEdit(level).bossDefeated = true;
    }

    // Advance the main quest chain. This grants any newly earned quest rewards
    // and reports whether the chain just completed.
    QuestChainDriver::AdvanceResult questResult = QuestChainDriver::advance();
    updateObjectiveLabel();   // 6.3c: refresh the in-dungeon objective
    for (const auto& reward : questResult.grantedRewards) {
        logMessage(QString("<font color='gold'>📜 Quest reward: +%1 gold, +%2 XP (%3)</font>")
                       .arg(reward.gold).arg(reward.xp).arg(reward.stepTitle));
    }

    m_inCombat = false;
    m_combatGroup->setVisible(false);

    // Abyss completion: defeating the Heart (the floor-10 Abyss boss) ends
    // the endgame mega-dungeon -> New Game Plus.
    if (m_inAbyss && gsm->getGameValue("DungeonLevel").toInt() == 10 && m_combatIsBoss) {
        logMessage("<font color='gold'>💀 The Abyssal Heart is destroyed. The Abyss is still.</font>");
        VictoryDialog* dlg = new VictoryDialog("The Abyss Ends",
            QStringList{"The Abyssal Heart falls. The dark below is still, "
                       "and the way home is open."}, true, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        connect(dlg, &VictoryDialog::startNewGamePlus, gsm, [gsm]() {
            gsm->startNewGamePlus();
        });
        dlg->exec();
        drawMinimap();
        renderWireframeView();
        return;
    }

    // Check for final victory: the quest chain is complete (Prince of Devils dead).
    if (questResult.chainJustCompleted) {
        QString title = Endgame::victoryTitle();
        QStringList paragraphs = Endgame::victoryParagraphs();
        VictoryDialog* dlg = new VictoryDialog(title, paragraphs, true, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        connect(dlg, &VictoryDialog::startNewGamePlus, gsm, [gsm]() {
            gsm->startNewGamePlus();
        });
        connect(dlg, &VictoryDialog::startAbyss, this, [this, dlg]() {
            m_abyssRequested = true;
            dlg->accept();
        });
        // Record the run for the Hall of Records.
        GameRecord rec;
        rec.heroName = gsm->getPartyMembers().isEmpty() ? "Unknown" : gsm->getPartyMembers()[0].name;
        rec.highestLevel = gsm->getPartyMembers().isEmpty() ? 1 : gsm->getPartyMembers()[0].level;
        rec.mostGold = gsm->getGold();
        rec.deepestFloor = level;
        // Record actual play time for the Hall of Records. This was
        // previously hardcoded to 0, which made the fastest-completion
        // category impossible to set.
        rec.completionTimeSeconds = gsm->playTimeSeconds();
        rec.won = true;
        gsm->addGameRecord(rec);
        dlg->exec();
        if (m_abyssRequested) {
            m_abyssRequested = false;
            startAbyssRun();
            return;
        }
    }

    drawMinimap();
    renderWireframeView();
}

void DungeonDialog::startAbyssRun()
{
    // Begin the post-victory Abyss mega-dungeon at floor 1 with a clean
    // registry so it never collides with the main dungeon's floors 1-15.
    m_inAbyss = true;
    m_abyssFloor = 1;
    m_abyssRegistry.clear();

    // Reset the member floor state so the Abyss generates cleanly.
    m_monsterPositions.clear();
    m_floorMonsters = FloorMonsters();
    m_treasurePositions.clear();
    m_visitedTiles.clear();
    m_lockedChests.clear();
    m_chestKeys.clear();
    m_openedChests.clear();
    m_triggeredTraps.clear();
    m_floorTraps = FloorTraps();
    m_stairsUpPosition = {-1, -1};
    m_stairsDownPosition = {-1, -1};
    m_floorDoors.clearPuzzlesOnly();
    m_roomFloorTiles.clear();
    m_bodyPositions.clear();
    m_MonsterAttitude.clear();

    gameStateManager* gsm = gameStateManager::instance();
    gsm->setDungeonLevel(1);
    gsm->setGameValue("AbyssFloor", 1);

    enterLevel(1, false);
    drawMinimap();
    renderWireframeView();
    logMessage("<font color='purple'>You descend into The Abyss, the dark beneath the dead.</font>");
}

// 6.3c: open the full main-quest chain while in a dungeon.
void DungeonDialog::on_questButton_clicked()
{
    QuestChainDialog* qc = new QuestChainDialog(this);
    qc->setAttribute(Qt::WA_DeleteOnClose);
    qc->exec();
}

// 6.3c: refresh the sidebar objective label from the current quest step.
void DungeonDialog::updateObjectiveLabel()
{
    if (m_objectiveLabel) {
        m_objectiveLabel->setText(QString("<b>Quest:</b> %1").arg(QuestChainDriver::progressText()));
    }
}

// 6.3c: mirror the Abyss mode/floor/registry into the game values so a
// mid-Abyss save/reload restores the run (and the city knows it is active).
void DungeonDialog::syncAbyssState()
{
    gameStateManager* gsm = gameStateManager::instance();
    if (m_inAbyss) {
        gsm->setGameValue("AbyssActive", true);
        gsm->setGameValue("AbyssFloor", m_abyssFloor);
        gsm->setGameValue("AbyssRegistry", m_abyssRegistry.toMap());
    } else {
        gsm->setGameValue("AbyssActive", false);
    }
}

void DungeonDialog::handlePartyWipe()
{
    stopCombatTick();
    gameStateManager* gsm = gameStateManager::instance();
    const auto& party = gsm->getPartyMembers();
    const bool solo = party.size() <= 1;

    logMessage("<font color='red'>💀 Your party has been defeated!</font>");
    gsm->setGameValue("isAlive", 0);

    JournalDialog::addEntry(QStringLiteral("Combat"),
        QStringLiteral("The party was wiped out on floor %1.")
            .arg(gsm->getGameValue("DungeonLevel").toInt()));

    m_inCombat = false;
    m_combatGroup->setVisible(false);

    // Game-over scene BEFORE leaving the dungeon / returning to the menu.
    GameOverDialog dlg(solo,
                       gsm->getGameValue("DungeonLevel").toInt(),
                       party.size(), this);
    const GameOverDialog::Outcome outcome =
        (dlg.exec() == QDialog::Accepted) ? dlg.outcome()
                                         : GameOverDialog::ReturnToMainMenu;
    this->close();

    if (outcome == GameOverDialog::ReturnToTownRescue && !solo) {
        // Multi-wipe: player chose to return to town to recover/raise the bodies.
        emit exitedDungeonToCity();
    } else {
        // Game over (solo, or player chose main menu): route to menu + new game.
        logMessage("<font color='red'>Game over — your party has been defeated.</font>");
        emit exitedDungeonToGameOver();
    }
}

// Re-save the current floor so exploration (fog/visited tiles), traps, opened
// chests and torch survive leaving and coming back. The snapshot is written at
// generation only; without this, returning restores the stale generation state.
void DungeonDialog::storeCurrentFloorSnapshot()
{
    DungeonLevelRegistry& registry = DungeonLevelRegistry::instance();
    // The facade is canonical; refresh the projections before copying them into
    // the snapshot. If the facade was not built (shouldn't happen after
    // enterLevel), rebuild from the maps rather than dropping them.
    if (m_floorChests.count() == 0
        && (!m_treasurePositions.isEmpty() || !m_lootChests.isEmpty()
            || !m_openedChests.isEmpty() || !m_chestTraps.isEmpty()
            || !m_lockedChests.isEmpty() || !m_chestKeys.isEmpty()))
        rebuildFloorChests();
    syncFloorChestsToMaps();
    if (m_floorMonsters.count() == 0 && !m_monsterPositions.isEmpty())
        rebuildFloorMonsters();
    syncFloorMonstersToMaps();
    if (m_floorTraps.count() == 0 && !m_trapPositions.isEmpty())
        rebuildFloorTraps();
    syncFloorTrapsToMaps();
    if (m_floorDoors.empty() && (!m_hiddenDoorPositions.isEmpty() || !m_puzzleLeverPositions.isEmpty()
        || !m_puzzleLeverChest.isEmpty() || !m_solvedPuzzles.isEmpty()))
        rebuildFloorDoors();
    syncFloorDoorsToMaps();
    const int level = gameStateManager::instance()->getGameValue("DungeonLevel").toInt();
    LevelSnapshot snap;
    snap.level = level;
    snap.depth = level;
    snap.generated = true;
    snap.monsterPositions = m_monsterPositions;
    snap.treasurePositions = m_treasurePositions;
    snap.visitedTiles = m_visitedTiles;
    snap.stairsUp = m_stairsUpPosition;
    snap.stairsDown = m_stairsDownPosition;
    snap.trapPositions = m_trapPositions;
    snap.triggeredTraps = m_triggeredTraps;
    snap.openedChests = m_openedChests;
    snap.lootChests = m_lootChests;
    snap.droppedItems = m_droppedItems;
    snap.chestTraps = m_chestTraps;
    // v6.2.0 slice 6.2c: persist lever puzzles on save/exit.
    snap.puzzleLeverPositions = m_puzzleLeverPositions;
    snap.puzzleLeverChest = m_puzzleLeverChest;
    snap.solvedPuzzles = m_solvedPuzzles;
    snap.torchTurnsRemaining = m_torchFuel;
    // The boss flag lives in the snapshot (not a member); carry it over.
    if (const LevelSnapshot* existing = registry.level(level))
        snap.bossDefeated = existing->bossDefeated;
    registry.store(snap);
}

void DungeonDialog::syncCombatToGameState()
{
    gameStateManager* gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();
    int memberIdx = 0;
    for (int i = 0; i < m_combatState->participantCount(); ++i) {
        const auto& p = m_combatState->participant(i);
        if (p.isCompanion) {
            // Persist companion HP/status/durations so the Confinement Heal can
            // restore them and re-entering combat keeps remaining conditions.
            gsm->setCompanionHp(p.name, qMax(0, p.hp));
            gsm->setCompanionStatus(p.name, p.statusFlags);
            QVariantMap durs;
            durs["poison"] = p.poisonDuration;
            durs["blind"] = p.blindDuration;
            durs["fire"] = p.fireDuration;
            durs["confusion"] = p.confusionDuration;
            durs["slow"] = p.slowDuration;
            durs["stun"] = p.stunDuration;
            gsm->setCompanionStatusDurations(p.name, durs);
            continue;
        }
        if (p.isPlayer && memberIdx < members.size()) {
            bool wasAlive = members[memberIdx].isAlive;
            members[memberIdx].hp = p.hp;
            members[memberIdx].isAlive = p.isAlive;
            // If the character just died, record body location for the Morgue
            if (!p.isAlive && wasAlive) {
                int level = gsm->getGameValue("DungeonLevel").toInt();
                int x = gsm->getGameValue("DungeonX").toInt();
                int y = gsm->getGameValue("DungeonY").toInt();
                DeathRecovery::killCharacter(members[memberIdx], level, x, y);
                gsm->saveCharacterToFile(memberIdx);  // stash body in the morgue
                JournalDialog::addEntry(QStringLiteral("Combat"),
                    QStringLiteral("%1 fell in battle on floor %2 (%3,%4).")
                        .arg(members[memberIdx].name).arg(level).arg(x).arg(y));
            }
            memberIdx++;
        }
    }
    updatePartyPanel();
}

QString DungeonDialog::autoActCombatTurn()
{
    if (!m_turnEngine->hasCurrentParticipant())
        return QString();
    const int idx = m_turnEngine->currentParticipantIndex();
    const CombatParticipant& cur = m_combatState->participant(idx);
    const int floorLvl = gameStateManager::instance()->getGameValue("DungeonLevel").toInt();
    const QString floorSuffix = QString(" — Floor %1").arg(floorLvl);
    auto isKill = [](const QString& m) {
        return m.contains("kills", Qt::CaseInsensitive) || m.contains("slain", Qt::CaseInsensitive)
            || m.contains("killed", Qt::CaseInsensitive) || m.contains("has fallen", Qt::CaseInsensitive);
    };
    if (cur.isCompanion && cur.hostile) {
        // Broken companion: fight the party like an enemy (MonsterAI targets players).
        return catTag("Monster", m_monsterAI->takeTurn());
    }
    if (cur.isCompanion) {
        // Friendly ally: target the lowest-HP living monster (finish kills).
        const auto monsters = m_combatState->livingMonsterIndices();
        if (monsters.isEmpty())
            return catTag("Monster", QString("%1 has no target!").arg(cur.name));
        int target = monsters.first();
        int lowest = m_combatState->participant(target).hp;
        for (int mi : monsters) {
            const CombatParticipant& m = m_combatState->participant(mi);
            if (m.hp < lowest) { lowest = m.hp; target = mi; }
        }
        QString result;
        m_combatActions->attack(target, result, false);
        m_turnEngine->markCurrentActed();
        const bool kill = isKill(result);
        return catTag(kill ? "Kills" : "Party", result + (kill ? floorSuffix : QString()));
    }
    return catTag("Monster", m_monsterAI->takeTurn()); // normal monster
}

void DungeonDialog::updatePartyPanel()
{
    if (!m_partyStatusList) return;
    m_partyStatusList->clear();

    gameStateManager* gsm = gameStateManager::instance();
    if (!gsm) return;
    auto& members = gsm->getPartyMembers();
    const bool inCombat = m_inCombat && m_combatState;
    const int activeChar = inCombat ? m_activeCharIdx : gsm->getCurrentCharacterIndex();

    const auto rowText = [](CombatRow r) { return r == CombatRow::Front ? QStringLiteral("front") : QStringLiteral("back"); };
    auto addMember = [&](const QString& name, bool isPlayer, int charIdx, bool alive,
                         int hp, int maxHp, const Character* member, bool showRow, CombatRow row) {
        const bool active = isPlayer && charIdx == activeChar;
        const QString hpText = (alive && hp > 0) ? QString("%1/%2").arg(hp).arg(maxHp) : QStringLiteral("DEAD");
        const int hunger = member ? member->hunger : -1;
        const int maxHunger = member ? member->maxHunger : -1;

        // Per-character XP: current XP / total XP needed for the next level.
        QString xpText;
        if (member) {
            const LevelTable& lt = LevelTable::instance();
            const int xp = member->experience;
            const int level = member->level;
            xpText = (level >= lt.maxLevel())
                ? QStringLiteral("XP MAX")
                : QStringLiteral("XP %1/%2").arg(xp).arg(lt.totalXpForLevel(level + 1));
        }

        QString text = QString("%1%2%3")
                           .arg(active ? QStringLiteral("▶ ") : QString())
                           .arg(name)
                           .arg(showRow ? QString(" [%1]").arg(rowText(row)) : QString());
        if (!xpText.isEmpty()) text += QString(": %1").arg(xpText);
        text += QString(" — %1").arg(hpText);
        if (hunger >= 0) text += QString(" — Hunger %1/%2").arg(hunger).arg(maxHunger);

        QListWidgetItem* item = new QListWidgetItem(text);
        item->setData(Qt::UserRole, (isPlayer && charIdx >= 0) ? charIdx : -1);
        QColor color;
        if (!alive || hp <= 0) color = QColor(Qt::red);
        else if (hp * 100 / qMax(1, maxHp) < 30 || (hunger >= 0 && hunger * 100 / qMax(1, maxHunger) <= 30)) color = QColor(Qt::yellow);
        else color = QColor(Qt::green);
        item->setForeground(color);
        m_partyStatusList->addItem(item);
    };

    if (inCombat) {
        // Live fighting view: party participants (players + companions) with the
        // current formation row and per-instance HP. Players are clickable to
        // switch the active character; companions act on their own.
        for (int i = 0; i < m_combatState->participantCount(); ++i) {
            const CombatParticipant& p = m_combatState->participant(i);
            if (!p.isPlayer && !p.isCompanion) continue; // party only (skip monsters)
            const Character* c = (p.isPlayer && p.charIdx >= 0 && p.charIdx < members.size()) ? &members[p.charIdx] : nullptr;
            addMember(p.name, p.isPlayer, p.charIdx, p.isAlive, p.hp, p.maxHp,
                      c, true, p.row);
        }
    } else {
        // Out of combat: all party members (no reliable formation row outside a fight).
        for (int i = 0; i < members.size(); ++i) {
            const Character& c = members[i];
            addMember(c.name, true, i, c.hp > 0, c.hp, c.maxHp, &c, false, CombatRow::Front);
        }
    }
}

// --- v5.0.0 slice 5.1: hunger is visible ---

QString DungeonDialog::partyMemberStatusText(const Character& c)
{
    QString status;
    if (c.hp <= 0) {
        status = "DEAD";
    } else {
        int pct = (c.maxHp > 0) ? (c.hp * 100 / c.maxHp) : 0;
        status = QString("%1/%2 HP (%3%)").arg(c.hp).arg(c.maxHp).arg(pct);
    }
    // Hunger rides alongside HP so the drain is visible before it kills.
    return QString("%1 (Lv %2) — %3 — Hunger %4/%5")
        .arg(c.name).arg(c.level).arg(status).arg(c.hunger).arg(c.maxHunger);
}

QColor DungeonDialog::partyMemberColor(const Character& c)
{
    if (!c.isAlive || c.hp <= 0 || c.isStarving()) {
        return QColor(Qt::red);
    }
    if (c.isHungerLow() || c.hp * 100 / qMax(1, c.maxHp) < 30) {
        return QColor(Qt::yellow);
    }
    return QColor(Qt::green);
}

QString DungeonDialog::hungerWarningMessage(const Character& c)
{
    if (!c.isHungerLow()) return QString();
    return QString("<font color='orange'>%1 is getting hungry.</font>").arg(c.name);
}

int DungeonDialog::announceHungerWarnings()
{
    gameStateManager* gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();

    // Drop warnings for members that no longer exist (party shrank).
    for (auto it = m_hungerWarned.begin(); it != m_hungerWarned.end(); ) {
        if (*it >= members.size()) it = m_hungerWarned.erase(it);
        else ++it;
    }

    int announced = 0;
    for (int i = 0; i < members.size(); ++i) {
        const Character& c = members[i];
        if (c.isHungerLow()) {
            // Warn once per crossing: only when this member was not already low.
            if (!m_hungerWarned.contains(i)) {
                logMessage(hungerWarningMessage(c));
                m_hungerWarned.insert(i);
                ++announced;
            }
        } else {
            // Back above the band: arm the warning for the next crossing.
            m_hungerWarned.remove(i);
        }
    }
    return announced;
}

// --- v5.0.0 slice 5.2: eating ---

int DungeonDialog::firstFoodIndex(const Character& c)
{
    const QList<int> idx = Character::foodIndices(c.inventory);
    return idx.isEmpty() ? -1 : idx.first();
}

int DungeonDialog::foodInventoryIndex(int memberIndex) const
{
    gameStateManager* gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();
    if (memberIndex < 0 || memberIndex >= members.size()) return -1;
    return firstFoodIndex(members[memberIndex]);
}

bool DungeonDialog::eatFromInventory()
{
    gameStateManager* gsm = gameStateManager::instance();
    const int idx = gsm->getCurrentCharacterIndex();
    auto& members = gsm->getPartyMembers();
    if (idx < 0 || idx >= members.size()) return false;

    Character& c = members[idx];
    const int foodSlot = firstFoodIndex(c);
    if (foodSlot < 0) {
        logMessage(QString("<font color='orange'>%1 has no food to eat.</font>").arg(c.name));
        return false;
    }

    QString effect;
    if (!c.eatFood(foodSlot, effect)) {
        logMessage(QString("<font color='red'>%1</font>").arg(effect));
        return false;
    }
    logMessage(QString("<font color='green'>%1</font>").arg(effect));
    updatePartyPanel();
    return true;
}

void DungeonDialog::on_eatButton_clicked()
{
    eatFromInventory();
}

void DungeonDialog::on_backtrackButton_clicked()
{
    if (m_breadcrumbPath.isEmpty()) {
        logMessage("You have no trail to follow back.");
        return;
    }

    // Pop the last breadcrumb and move there
    QPair<int, int> prev = m_breadcrumbPath.takeLast();
    gameStateManager* gsm = gameStateManager::instance();

    // Move directly to the previous position (bypassing direction logic)
    gsm->setGameValue("DungeonX", prev.first);
    gsm->setGameValue("DungeonY", prev.second);
    m_visitedTiles.insert(prev);
    revealAroundPlayer(prev.first, prev.second);
    updateLocation(QString("Dungeon Level %1, (%2, %3)")
                   .arg(gsm->getGameValue("DungeonLevel").toInt())
                   .arg(prev.first).arg(prev.second));
    logMessage(QString("You retrace your steps to (%1, %2).").arg(prev.first).arg(prev.second));

    // Trigger handlers at the new position
    DungeonHandlers::handleTreasure(this, prev.first, prev.second);
    DungeonHandlers::handleTrap(this, prev.first, prev.second);
    DungeonHandlers::handleEncounters(this, prev.first, prev.second);

    drawMinimap();
    renderWireframeView();
    updatePartyPanel();
}

void DungeonDialog::moveDiagonalForwardLeft()
{
    // Move forward then sidestep left
    QString facing = m_compassLabel->text();
    int dx = 0, dy = 0;
    if (facing == "Facing North") { dx = -1; dy = -1; }
    else if (facing == "Facing South") { dx = 1; dy = 1; }
    else if (facing == "Facing East") { dx = 1; dy = -1; }
    else if (facing == "Facing West") { dx = -1; dy = 1; }
    movePlayer(dx, dy);
}

void DungeonDialog::moveDiagonalForwardRight()
{
    QString facing = m_compassLabel->text();
    int dx = 0, dy = 0;
    if (facing == "Facing North") { dx = 1; dy = -1; }
    else if (facing == "Facing South") { dx = -1; dy = 1; }
    else if (facing == "Facing East") { dx = 1; dy = 1; }
    else if (facing == "Facing West") { dx = -1; dy = -1; }
    movePlayer(dx, dy);
}

// DungeonDialog.cpp
QPair<int, int> DungeonDialog::getCurrentPosition()
{
    gameStateManager* gsm = gameStateManager::instance();
    return qMakePair(gsm->getGameValue("DungeonX").toInt(), 
                     gsm->getGameValue("DungeonY").toInt());
}

void DungeonDialog::on_takeButton_clicked() 
{ 
    logMessage("You try to take something, but there is nothing there."); 
}

void DungeonDialog::on_searchButton_clicked() 
{
    gameStateManager* gsm = gameStateManager::instance();
    QPair<int, int> currentPos = getCurrentPosition();
    int floorLevel = gsm->getGameValue("DungeonLevel").toInt();
    if (floorLevel < 1) floorLevel = 1;

    int wisdom = gsm->getGameValue("CurrentCharacterWisdom").toInt();
    int intelligence = gsm->getGameValue("CurrentCharacterIntelligence").toInt();

    // Detection / Search skill bonuses wire the survival skills into searching.
    const Character actor = gsm->getCurrentCharacter();
    const int detectionLevel = actor.skillLevel("Detection");
    const int searchLevel = actor.skillLevel("Search");

    // Hidden doors on this floor, as searchable DoorStates.
    QMap<QPair<int, int>, DoorState> doors;
    for (auto it = m_floorDoors.doors().constBegin(); it != m_floorDoors.doors().constEnd(); ++it) {
        DoorState d = it.value();
        d.position = it.key();
        d.secret = true;
        d.difficulty = DoorAndSearch::secretDoorDifficulty(floorLevel);
        doors.insert(it.key(), d);
    }

    QList<QPair<int, int>> found;
    QRandomGenerator rng(QRandomGenerator::global()->generate());
    int count = DoorAndSearch::searchForSecretDoors(doors, currentPos.first, currentPos.second,
                                                    wisdom, intelligence, found, rng, detectionLevel);

    if (count > 0) {
        for (const QPair<int, int>& pos : found) {
            logMessage(QString("Your search reveals a hidden door at %1, %2!")
                       .arg(pos.first).arg(pos.second));
            SoundEffects::instance()->play(SoundEffects::Type::SecretDoor);
            // Add to visited tiles so it stays on the map.
            m_visitedTiles.insert(pos);
        }
        drawMinimap(); // Redraw map to show the discovered door
        JournalDialog::addEntry("Exploration",
            QString("Detection revealed %1 hidden door(s) on floor %2.")
                .arg(count).arg(floorLevel));
    }

    // Also search for traps in the same 3x3 area.
    QList<QPair<int, int>> foundTraps;
    int trapCount = DoorAndSearch::searchForTraps(m_floorTraps.traps(), currentPos.first, currentPos.second,
                                                  wisdom, intelligence, floorLevel, foundTraps, rng, searchLevel);
    if (trapCount > 0) {
        for (const QPair<int, int>& pos : foundTraps) {
            logMessage(QString("You notice a trap at %1, %2!")
                       .arg(pos.first).arg(pos.second));
            SoundEffects::instance()->play(SoundEffects::Type::SecretDoor);
            m_visitedTiles.insert(pos);
        }
        drawMinimap();
        JournalDialog::addEntry("Exploration",
            QString("Search revealed %1 trap(s) on floor %2.")
                .arg(trapCount).arg(floorLevel));
    } else if (count == 0) {
        logMessage("You search the area but find nothing hidden.");
        JournalDialog::addEntry("Exploration",
            QString("Search of floor %1 found nothing hidden.").arg(floorLevel));
    }
}
void DungeonDialog::on_talkButton_clicked()
{
    logMessage("You try talking, but the silence replies.");
}

void DungeonDialog::on_disarmButton_clicked()
{
    gameStateManager* gsm = gameStateManager::instance();
    QPair<int, int> pos = {
        gsm->getGameValue("DungeonX").toInt(),
        gsm->getGameValue("DungeonY").toInt()
    };

    FloorTraps& traps = m_floorTraps;
    // Check if there is a trap at the player's position.
    if (!traps.contains(pos)) {
        logMessage("There is no trap here to disarm.");
        return;
    }

    // Already triggered traps cannot be disarmed.
    if (traps.isTriggered(pos)) {
        logMessage("The trap has already been triggered.");
        return;
    }

    QString trapType = traps.typeAt(pos);
    int floorLevel = gsm->getGameValue("DungeonLevel").toInt();

    const auto& members = gsm->getPartyMembers();
    if (members.isEmpty()) {
        logMessage("No party member to disarm the trap.");
        return;
    }

    // Active character makes the check; prefer the dedicated DisarmTrap
    // skill, falling back to the general Thievery base.
    const Character actor = gsm->getCurrentCharacter();
    const QString disarmSkillName =
        (actor.skillLevel("DisarmTrap") > 0) ? QString("DisarmTrap") : QString("Thievery");
    const int disarmSkill = actor.skillLevel(disarmSkillName);
    const int dexMod = qMax(0, (actor.dexterity - 10) / 2);
    const int difficulty = 10 + floorLevel; // increases with dungeon depth

    QRandomGenerator rng(QRandomGenerator::global()->generate());
    const auto checkResult = DoorAndSearch::checkSkill(disarmSkill, dexMod, difficulty, rng);

    // Notify the UI of the skill check result.
    const CombatActions::SkillCheckResult signalResult =
        (checkResult == DungeonCheckResult::Success)
            ? CombatActions::SkillCheckResult::Success
        : (checkResult == DungeonCheckResult::PartialSuccess)
            ? CombatActions::SkillCheckResult::PartialSuccess
            : CombatActions::SkillCheckResult::Failure;
    emit skillCheckResult(disarmSkillName, signalResult);

    if (checkResult == DungeonCheckResult::Success) {
        // Disarm and consume the trap (it no longer exists).
        traps.disarm(pos);
        syncFloorTrapsToMaps();
        logMessage(QString("<font color='green'>You successfully disarm the %1 trap!</font>").arg(trapType));
        SoundEffects::instance()->play(SoundEffects::Type::SecretDoor);
        JournalDialog::addEntry("Exploration",
            QString("Disarmed a %1 trap on floor %2.").arg(trapType).arg(floorLevel));
    } else if (checkResult == DungeonCheckResult::PartialSuccess) {
        // Partial success: trap triggers but the player weakened it.
        logMessage(QString("<font color='orange'>You partially disarm the %1 trap; it triggers anyway!</font>").arg(trapType));
        JournalDialog::addEntry("Exploration",
            QString("Partial disarm of a %1 trap (it triggered).").arg(trapType));
        DungeonHandlers::handleTrap(this, pos.first, pos.second);
    } else {
        // Failure: trap fully triggers.
        logMessage(QString("<font color='red'>You fail to disarm the %1 trap!</font>").arg(trapType));
        JournalDialog::addEntry("Exploration",
            QString("Failed to disarm a %1 trap (it triggered).").arg(trapType));
        DungeonHandlers::handleTrap(this, pos.first, pos.second);
    }

    drawMinimap();
}

void DungeonDialog::on_chestButton_clicked() 
{
    processTreasureOpening();
}

void DungeonDialog::initiateFight() {}

void DungeonDialog::on_winBattle_trigger() {}

void DungeonDialog::onEventTriggered(const GameEvent& ) { }

void DungeonDialog::keyPressEvent(QKeyEvent *event)
{
    qDebug() << "Key Pressed:" << event->key();

    // Single source of truth: resolve the pressed key to a logical action via
    // the registry (context-aware), then dispatch. Rebinding in Options takes
    // effect immediately because dispatch reads the live binding.
    input::ActionRegistry& reg = input::ActionRegistry::instance();
    reg.load();

    const auto ctx = m_inCombat ? input::ActionContext::Combat : input::ActionContext::Exploration;
    const QKeySequence seq(event->key(), event->modifiers());
    QString actionId;
    for (const input::ActionDef& d : reg.actions()) {
        const bool ctxOk = (d.context == input::ActionContext::Both) || (d.context == ctx);
        if (!ctxOk) continue;
        if (reg.currentKey(d.id) == seq) { actionId = d.id; break; }
    }
    if (actionId.isEmpty()) {
        if (m_inCombat) { event->ignore(); return; }   // block movement/menus in combat
        QDialog::keyPressEvent(event);
        return;
    }
    dispatchAction(actionId, event);
}

void DungeonDialog::dispatchAction(const QString& actionId, QKeyEvent* event)
{
    auto accept = [&] { event->accept(); };

    if (actionId == "move.forward")     { moveForward(); accept(); }
    else if (actionId == "move.backward")  { moveBackward(); accept(); }
    else if (actionId == "move.left")      { moveStepLeft(); accept(); }
    else if (actionId == "move.right")     { moveStepRight(); accept(); }
    else if (actionId == "rotate.left")    { on_rotateLeftButton_clicked(); accept(); }
    else if (actionId == "rotate.right")   { on_rotateRightButton_clicked(); accept(); }
    else if (actionId == "stairs")         { useStairs(); accept(); }
    else if (actionId == "fight")          { on_fightButton_clicked(); accept(); }
    else if (actionId == "open")           { on_openButton_clicked(); accept(); }
    else if (actionId == "rest")           { on_restButton_clicked(); accept(); }
    else if (actionId == "eat")            { eatFromInventory(); accept(); }
    else if (actionId == "spell")          { on_spellButton_clicked(); accept(); }
    else if (actionId == "teleport")       { on_teleportButton_clicked(); accept(); }
    else if (actionId == "drop")           { on_dropButton_clicked(); accept(); }
    else if (actionId == "inventory") {
        logMessage("Inventory Key Pressed");
        InventoryDialog *inventory = new InventoryDialog(this);
        inventory->setDungeon(this);
        inventory->setAttribute(Qt::WA_DeleteOnClose);
        inventory->show(); inventory->raise(); inventory->activateWindow();
        accept();
    }
    else if (actionId == "character.sheet") {
        logMessage("Opening Character Dialog...");
        CharacterDialog *charDialog = new CharacterDialog(this);
        charDialog->setAttribute(Qt::WA_DeleteOnClose);
        charDialog->show(); charDialog->raise(); charDialog->activateWindow();
        accept();
    }
    else if (actionId == "party.info")     { togglePartyInfo(); accept(); }
    else if (actionId == "map") {
        if (m_standaloneMinimap) {
            if (m_standaloneMinimap->isVisible()) { m_standaloneMinimap->hide(); logMessage("Map closed."); }
            else { m_standaloneMinimap->show(); this->activateWindow(); m_standaloneMinimap->raise();
                   drawMinimap(); logMessage("Map opened. Press V to reveal the entire map."); }
        }
        accept();
    }
    else if (actionId == "reveal.map") {
        if (m_standaloneMinimap) {
            bool on = !m_standaloneMinimap->isRevealAllEnabled();
            m_standaloneMinimap->setRevealAll(on);
            if (!m_standaloneMinimap->isVisible()) m_standaloneMinimap->show();
            this->activateWindow(); m_standaloneMinimap->raise();
            logMessage(on ? "Revealing entire map." : "Restoring map fog.");
        }
        accept();
    }
    else if (actionId == "spell.buffers")  { on_spellBuffersButton_clicked(); accept(); }
    else if (actionId == "main.menu")      { event->accept(); emit exitedDungeonToMainMenu(); }
    else if (actionId == "help")           { openHelpOverlay(); accept(); }
    else if (actionId.startsWith("spell.buffer.")) {
        bool ok = false;
        const int idx = actionId.section(".", -1).toInt(&ok);
        if (ok) castSpellBuffer(idx);
        accept();
    }
    else if (actionId.startsWith("combat.")) {
        if (actionId == "combat.disengage")      toggleDisengage();
        else if (actionId == "combat.defend")     { setPendingAction(PendingAction::Defend, -1);
                                                    { const QString o = resolveCombatTick(true); if (!o.isEmpty()) logMessage(o); } }
        else if (actionId.startsWith("combat.group.")) { bool ok=false; selectGroup(actionId.section(".", -1).toInt(&ok)); }
        else if (actionId == "combat.spell")       on_combatSpellButton_clicked();
        else if (actionId == "combat.next.active") switchActiveCharacter(1);
        else if (actionId == "combat.prev.active") switchActiveCharacter(-1);
        accept();
    }
    else {
        QDialog::keyPressEvent(event);
    }
}

void DungeonDialog::openHelpOverlay()
{
    input::ActionRegistry& reg = input::ActionRegistry::instance();
    reg.load();

    auto* dlg = new QDialog(this);
    dlg->setWindowTitle("Help / Keybindings");
    dlg->setMinimumSize(400, 480);
    auto* lay = new QVBoxLayout(dlg);

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    auto* content = new QWidget;
    auto* cl = new QVBoxLayout(content);

    QStringList cats;
    for (const auto& d : reg.actions())
        if (!cats.contains(d.category)) cats << d.category;
    // Keep Movement first, Combat near the top, then the rest in definition order.
    auto catRank = [&](const QString& c) {
        if (c == "Movement") return 0;
        if (c == "Combat") return 1;
        return 2;
    };
    std::sort(cats.begin(), cats.end(), [&](const QString& a, const QString& b) { return catRank(a) < catRank(b); });

    QFont catFont; catFont.setBold(true);
    for (const QString& cat : cats) {
        auto* h = new QLabel(cat.toUpper());
        h->setFont(catFont);
        cl->addWidget(h);
        for (const auto& d : reg.actions()) {
            if (d.category != cat) continue;
            auto* row = new QHBoxLayout;
            row->addWidget(new QLabel(d.label));
            row->addStretch();
            row->addWidget(new QLabel(input::ActionRegistry::keyDisplayName(reg.currentKey(d.id))));
            cl->addLayout(row);
        }
        cl->addWidget(new QLabel("")); // spacer
    }
    scroll->setWidget(content);
    lay->addWidget(scroll, 1);

    auto* close = new QPushButton("Close");
    connect(close, &QPushButton::clicked, dlg, &QDialog::close);
    lay->addWidget(close, 0, Qt::AlignRight);

    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->show(); dlg->raise(); dlg->activateWindow();
}

void DungeonDialog::on_helpButton_clicked()
{
    openHelpOverlay();
}
// Suppress unused parameter warnings
void DungeonDialog::spawnMonsters(const QString& , int ) 
{
}

void DungeonDialog::on_restButton_clicked()
{
    gameStateManager* gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();
    if (members.isEmpty()) return;
    Character& c = members[0];
    int healAmount = qMax(1, c.constitution / 2);
    int oldHp = c.hp;
    int newHp = qMin(c.maxHp, oldHp + healAmount);
    c.hp = newHp;
    logMessage(QString("You rest and recover %1 HP.").arg(newHp - oldHp));
    updatePartyPanel();
    // Resting also relights the torch.
    restForTorch();
    SoundEffects::instance()->play(SoundEffects::Type::Rest);
    // Wandering monsters stir while resting (dynamic spawns, indefinite respawn).
    spawnWanderingMonster();
}

void DungeonDialog::on_stairsButton_clicked()
{
    useStairs();
}

// One context-aware stairs action: which way you go depends on which stair
// tile you are standing on, so a single button/key replaces the old Up/Down pair.
void DungeonDialog::useStairs()
{
    gameStateManager* gsm = gameStateManager::instance();
    QPair<int, int> currentPos = {
        gsm->getGameValue("DungeonX").toInt(),
        gsm->getGameValue("DungeonY").toInt()
    };

    if (currentPos == m_stairsUpPosition) {
        logMessage("Taking shortcut: Climbing up...");
        transitionLevel(StairDirection::Up);
    } else if (currentPos == m_stairsDownPosition) {
        logMessage("Taking shortcut: Descending down...");
        transitionLevel(StairDirection::Down);
    } else {
        logMessage("There are no stairs here to use.");
    }
}

void DungeonDialog::on_openButton_clicked()
{
    processTreasureOpening();
}

void DungeonDialog::updateDungeonView(const QImage& dungeonImage)
{
    m_dungeonScene->clear();
    QPixmap pixmap = QPixmap::fromImage(dungeonImage);
    m_dungeonScene->addPixmap(pixmap);
    m_dungeonScene->setSceneRect(pixmap.rect());
    if (m_graphicsView && m_graphicsView->scene() == m_dungeonScene) {
        m_graphicsView->fitInView(m_dungeonScene->sceneRect(), Qt::KeepAspectRatio);
    }
}



void DungeonDialog::on_rotateLeftButton_clicked()
{
    rotate(-1);
}

void DungeonDialog::on_rotateRightButton_clicked()
{
    rotate(1);
}

void DungeonDialog::moveForward()
{
    // Index 0: Forward, 1: Backward, 2: Left, 3: Right
    handleMovement(0); 
}

void DungeonDialog::moveBackward()
{
    // Index 0: Forward, 1: Backward, 2: Left, 3: Right
    handleMovement(1); 
}
void DungeonDialog::moveStepLeft()
{
    // Index 0: Forward, 1: Backward, 2: Left, 3: Right
    handleMovement(2); 
}

void DungeonDialog::moveStepRight() {
    // Index 0: Forward, 1: Backward, 2: Left, 3: Right
    handleMovement(3); 
}

void DungeonDialog::handleMovement(int actionIndex) 
{
    // Map current facing to a list of vectors
    static const QMap<QString, QVector<QPoint>> moveMap = {
        {"Facing North", {QPoint(0,-1), QPoint(0,1),  QPoint(-1,0), QPoint(1,0)}}, // Right is (+1, 0)
        {"Facing South", {QPoint(0,1),  QPoint(0,-1), QPoint(1,0),  QPoint(-1,0)}}, // Right is (-1, 0)
        {"Facing East",  {QPoint(1,0),  QPoint(-1,0), QPoint(0,-1), QPoint(0,1)}},  // Right is (0, +1)
        {"Facing West",  {QPoint(-1,0), QPoint(1,0),  QPoint(0,1),  QPoint(0,-1)}}  // Right is (0, -1)
    };
    QString facing = m_compassLabel->text(); //
    if (moveMap.contains(facing)) {
        QPoint delta = moveMap[facing][actionIndex];
        movePlayer(delta.x(), delta.y()); //
    }
}

void DungeonDialog::rotate(int step) 
{
    // List must match the layout of your compass logic
    static const QStringList dirs = {"North", "East", "South", "West"};    
    // Find current index
    int currentIdx = dirs.indexOf(m_compassLabel->text().mid(7));
    // Calculate new index using modulo to wrap around
    // Adding 4 ensures the result is positive when turning left from North (index 0)
    int nextIdx = (currentIdx + step + 4) % 4;
    updateCompass(dirs[nextIdx]);
    logMessage(QString("You turn to the %1.").arg(step > 0 ? "right" : "left"));
    drawMinimap();
    renderWireframeView();
}

void DungeonDialog::transitionLevel(StairDirection direction)
{
    gameStateManager* gsm = gameStateManager::instance();
    // Drop dead bodies from the roster (stashed in the morgue) before a level
    // change; the roster is living members only.
    gsm->removeDeadFromParty();
    // Retrieve current position once
    int currentZ = gsm->getGameValue("DungeonLevel").toInt();
    QPair<int, int> currentPos = { 
        gsm->getGameValue("DungeonX").toInt(), 
        gsm->getGameValue("DungeonY").toInt() 
    };
    // Use the Enum to pick the correct target
    bool isGoingUp = (direction == StairDirection::Up);
    QPair<int, int> targetStair = isGoingUp ? m_stairsUpPosition : m_stairsDownPosition;
    if (currentPos != targetStair) {
        logMessage("There are no stairs here to take.");
        return;
    }
    // Persist the floor we're leaving so fog/exploration and state survive.
    storeCurrentFloorSnapshot();
    if (isGoingUp) {
        int newLevel = currentZ - 1;
        if (newLevel >= 1) {
            logMessage(QString("You take the **stairs up** to Level %1.").arg(newLevel));
            enterLevel(newLevel, true);
            SoundEffects::instance()->play(SoundEffects::Type::Stairs);
        } else {
            handleSurfaceExit();
        }
    } else {
        int newLevel = currentZ + 1;
        if (newLevel > DungeonThemes::MAX_DEPTH) {
            logMessage(QString("<font color='gray'>You are at the deepest floor — the way down ends here.</font>"));
            return;
        }

        // Boss floors: the guardian must fall before the stairs will work.
        if (BossEncounter::hasBoss(currentZ)) {
            const LevelSnapshot* snap = DungeonLevelRegistry::instance().level(currentZ);
            bool bossDefeated = snap ? snap->bossDefeated : false;
            if (!BossEncounter::canDescend(currentZ, bossDefeated)) {
                logMessage(QString("<font color='red'>%1</font>")
                           .arg(BossEncounter::blockedMessage(currentZ)));
                return;
            }
        }

        logMessage(QString("You take the **stairs down** to Level %1.").arg(newLevel));
        enterLevel(newLevel, false);
        SoundEffects::instance()->play(SoundEffects::Type::Stairs);
    }
}

void DungeonDialog::handleSurfaceExit()
{
    // Log the exit for the user
    logMessage("You climb the stairs and emerge into the bright sunlight of The City.");
    // Persist the floor before leaving so fog/exploration and state survive.
    storeCurrentFloorSnapshot();
    // Drop dead bodies from the roster (they are in the morgue) before returning
    // to town; the player fetches/raises them there.
    gameStateManager::instance()->removeDeadFromParty();
    // 6.3c: leaving the Abyss to the city -> the next dungeon is the main one.
    if (m_inAbyss) {
        gameStateManager::instance()->setGameValue("AbyssActive", false);
        gameStateManager::instance()->setGameValue("AbyssRegistry", QVariantMap());
    }
    // 1. Emit the signal so the parent/manager knows we are leaving
    emit exitedDungeonToCity();
    // 2. Close the dungeon dialog
    this->close();
}

void DungeonDialog::rebuildFloorChests()
{
    FloorChests::Maps maps;
    maps.treasurePositions = m_treasurePositions;
    maps.lootChests = m_lootChests;
    maps.lockedChests = m_lockedChests;
    maps.chestKeys = m_chestKeys;
    maps.chestTraps = m_chestTraps;
    maps.openedChests = m_openedChests;
    m_floorChests = FloorChests::fromMaps(maps);
}

void DungeonDialog::syncFloorChestsToMaps()
{
    FloorChests::Maps maps;
    maps.treasurePositions = m_treasurePositions;
    maps.lootChests = m_lootChests;
    maps.lockedChests = m_lockedChests;
    maps.chestKeys = m_chestKeys;
    maps.chestTraps = m_chestTraps;
    maps.openedChests = m_openedChests;
    m_floorChests.applyToMaps(maps);
    m_treasurePositions = maps.treasurePositions;
    m_lootChests = maps.lootChests;
    m_lockedChests = maps.lockedChests;
    m_chestKeys = maps.chestKeys;
    m_chestTraps = maps.chestTraps;
    m_openedChests = maps.openedChests;
}

void DungeonDialog::processTreasureOpening()
{
    gameStateManager* gsm = gameStateManager::instance();
    const QPair<int, int> pos = {
        gsm->getGameValue("DungeonX").toInt(),
        gsm->getGameValue("DungeonY").toInt()
    };
    const FloorChest* entity = m_floorChests.atTile(pos);
    if (!entity)
        return;

    if (entity->opened) {
        logMessage("<font color='gray'>The chest is already empty.</font>");
        return;
    }

    // Post-combat loot bundle: the old branch order pays the bundle before any
    // trap/lock check and leaves those maps intact (quirk frozen in FloorChests).
    if (entity->kind == FloorChest::Kind::Loot) {
        const auto out = m_floorChests.open(entity->id, { false, false, false },
                                           *QRandomGenerator::global());
        if (out.opened) {
            const int activeIdx = gsm->getGameValue("ActiveCharacterIndex").toInt();
            for (const QString& itemName : out.items) {
                HeldItem lootItem;
                lootItem.name = itemName;
                lootItem.identified = false;  // dungeon loot starts unidentified

                // Persistent Guild Encyclopedia: loot is seen (unidentified;
                // stats stay hidden until identified).
                const ItemDef* lootDef = ItemDatabase::instance().byName(itemName);
                Library::recordItemSeen(itemName, lootDef ? lootDef->id : -1);
                if (lootDef)
                    lootItem.M4E97 = static_cast<int16_t>(lootDef->id);
                gsm->addItemToCharacter(activeIdx, lootItem);
                logMessage(QString("<font color='gold'>💰 Loot: %1 (unidentified)</font>").arg(itemName));
            }
            syncFloorChestsToMaps();
            drawMinimap();
        }
        return;
    }

    const QString trapType = entity->trapType;
    const QString requiredKey = entity->requiredKey;
    const bool wasLocked = entity->locked;

    bool trapDisarmed = true;
    if (!trapType.isEmpty()) {
        const Character actor = gsm->getCurrentCharacter();
        const QString disarmSkillName =
            (actor.skillLevel("DisarmTrap") > 0) ? QString("DisarmTrap") : QString("Thievery");
        const int disarmSkill = actor.skillLevel(disarmSkillName);
        const int dexMod = qMax(0, (actor.dexterity - 10) / 2);
        const int floorLevel = gsm->getGameValue("DungeonLevel").toInt();
        // Wire traps_calculations: the disarm chance informs the check DC.
        const double disarmPct = disarmTrapChance(actor.dexterity, actor.wisdom,
                floorLevel,
                disarmSkillName == "Thievery" ? 1.0 : 0.0,
                /*mLvl*/ 1, floorLevel);
        const int difficulty = qBound(2, static_cast<int>(disarmPct), 98);
        QRandomGenerator rng(QRandomGenerator::global()->generate());
        const auto checkResult = DoorAndSearch::checkSkill(disarmSkill, dexMod, difficulty, rng);
        if (checkResult != DungeonCheckResult::Success) {
            // Old behaviour: the trap fires and the chest stays closed. The
            // facade call consumes/clears the trap and returns the trigger.
            m_floorChests.open(entity->id, { false, false, false }, *QRandomGenerator::global());
            logMessage(QString("<font color='red'>The %1 trap triggers as you open the chest!</font>").arg(trapType));
            applyChestTrapEffect(pos, trapType);
            syncFloorChestsToMaps();
            drawMinimap();
            return;
        }
    }

    bool hasKey = false;
    bool pickSucceeded = false;
    QString pickReason;
    if (wasLocked) {
        bool keyHeld = false;
        for (const auto& member : gsm->getPartyMembers()) {
            for (const auto& item : member.inventory) {
                if (item.name == requiredKey) {
                    keyHeld = true;
                    break;
                }
            }
            if (keyHeld) break;
        }
        if (keyHeld) {
            hasKey = true;
        } else {
            // No key: attempt to pick the lock (PickLock, or Thievery as base).
            const Character actor = gsm->getCurrentCharacter();
            int pickSkill = actor.skillLevel("PickLock");
            if (pickSkill <= 0) pickSkill = actor.skillLevel("Thievery");
            const int dexMod = qMax(0, (actor.dexterity - 10) / 2);
            const int dc = 10 + gsm->getGameValue("DungeonLevel").toInt();
            DoorState doorState{ pos, requiredKey, /*locked*/true, /*secret*/false, /*difficulty*/0 };
            QRandomGenerator rng(QRandomGenerator::global()->generate());
            const auto res = DoorAndSearch::tryPickLock(doorState, pickSkill, dexMod, dc, rng, pickReason);
            pickSucceeded = (res == DungeonCheckResult::Success);
        }
    }

    const auto out = m_floorChests.open(entity->id,
                                      { hasKey, pickSucceeded, trapDisarmed },
                                      *QRandomGenerator::global());

    if (!trapType.isEmpty() && trapDisarmed)
        logMessage(QString("<font color='green'>You disarm the %1 trap on the chest!</font>").arg(trapType));

    if (out.unlocked) {
        if (out.unlock == FloorChests::OpenOutcome::UnlockMethod::Key) {
            logMessage(QString("<font color='gold'>You unlock the chest with the %1!</font>").arg(requiredKey));
            JournalDialog::addEntry("Exploration",
                QString("Unlocked a locked chest (key: %1).").arg(requiredKey));
        } else {
            logMessage("<font color='gold'>You pick the chest lock; it opens.</font>");
            JournalDialog::addEntry("Exploration", pickReason);
        }
    }

    if (out.opened) {
        const int activeIdx = gsm->getGameValue("ActiveCharacterIndex").toInt();
        for (const QString& itemName : out.items) {
            HeldItem lootItem;
            lootItem.name = itemName;
            lootItem.identified = false;  // dungeon loot starts unidentified
            if (const ItemDef* def = ItemDatabase::instance().byName(itemName)) {
                lootItem.M4E97 = static_cast<int16_t>(def->id);
            }
            gsm->addItemToCharacter(activeIdx, lootItem);
            logMessage(QString("You found a %1 and added it to your inventory!").arg(itemName));
        }
        if (out.gold > 0) {
            gsm->addGold(out.gold);
            logMessage(QString("You gain %L1 Gold.").arg(out.gold));
        }
        syncFloorChestsToMaps();
        drawMinimap();
        return;
    }

    if (out.locked) {
        logMessage(QString("<font color='orange'>The chest is locked. It needs the %1. (%2)</font>")
                   .arg(requiredKey, pickReason));
        JournalDialog::addEntry("Exploration",
            QString("Failed to pick locked chest (%1): %2").arg(requiredKey, pickReason));
        syncFloorChestsToMaps();
        return;
    }

    // Unreachable for a chest that existed and was not opened/locked/triggered.
    syncFloorChestsToMaps();
}

// 6.4b: apply the effect of a chest trap when a trapped chest is opened
// without being disarmed (teleporter/blackout/fate/item-destroy).
void DungeonDialog::applyChestTrapEffect(const QPair<int, int>& pos, const QString& trapType)
{
    Q_UNUSED(pos);
    gameStateManager* gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();
    if (members.isEmpty()) return;
    QRandomGenerator rng(QRandomGenerator::global()->generate());

    if (trapType == "Teleporter") {
        const int nx = 1 + rng.bounded(28);
        const int ny = 1 + rng.bounded(28);
        gsm->setGameValue("DungeonX", nx);
        gsm->setGameValue("DungeonY", ny);
        logMessage(QString("<font color='magenta'>The chest's teleporter flings you to (%1, %2)!</font>").arg(nx).arg(ny));
        revealAroundPlayer(nx, ny);
        drawMinimap();
    } else if (trapType == "Blackout") {
        for (auto& m : members) {
            if (m.isAlive) m.addStatus(StatusFlag::Blinded);
        }
        logMessage("<font color='magenta'>A blinding flash erupts from the chest — you are all Blinded!</font>");
    } else if (trapType == "Fate") {
        const int lost = rng.bounded(50, 500);
        const int before = gsm->getGold();
        const int after = qMax(0, before - lost);
        gsm->setGold(after);
        logMessage(QString("<font color='magenta'>Fate strikes: the chest drains %1 gold (now %2).</font>").arg(lost).arg(after));
    } else if (trapType == "Item Destroyer") {
        const int idx = rng.bounded(members.size());
        auto& inv = members[idx].inventory;
        if (!inv.isEmpty()) {
            const int slot = rng.bounded(inv.size());
            logMessage(QString("<font color='magenta'>An item-destroying trap consumes '%1'!</font>").arg(inv[slot].name));
            inv.removeAt(slot);
        }
    } else {
        logMessage(QString("The chest's %1 trap misfires (no effect).").arg(trapType));
    }
}
// v6.2.0 slice 6.2c: place a rune-lever linked to a locked chest. The lever
// sits on a free walkable tile adjacent to the chest; stepping on it and
// succeeding at a skill check unlocks the chest (no key needed).
void DungeonDialog::generatePuzzles(QRandomGenerator& rng)
{
    Q_UNUSED(rng);
    m_floorDoors.clearPuzzlesOnly();
    if (m_lockedChests.isEmpty()) return;

    const QPair<int, int> chest = *m_lockedChests.begin();
    const QPair<int, int> neighbors[4] = {
        {chest.first + 1, chest.second}, {chest.first - 1, chest.second},
        {chest.first, chest.second + 1}, {chest.first, chest.second - 1}
    };
    QPair<int, int> lever;
    bool found = false;
    for (const auto& n : neighbors) {
        if (n.first < 0 || n.first >= MAP_SIZE || n.second < 0 || n.second >= MAP_SIZE) continue;
        if (m_obstaclePositions.contains(n)) continue;
        if (m_treasurePositions.contains(n)) continue;
        if (n == m_stairsUpPosition || n == m_stairsDownPosition) continue;
        if (m_lockedChests.contains(n)) continue;
        lever = n; found = true; break;
    }
    if (!found) return;  // no adjacent free tile; skip this floor's puzzle

    m_floorDoors.addLever(lever, chest);
    syncFloorDoorsToMaps();
    logMessage(QString("<font color='gold'>A rune-lever sits beside the locked chest at (%1, %2).</font>")
               .arg(lever.first).arg(lever.second));
}

// v6.2.0 slice 6.2c: stepping on a lever requires a skill check; on success
// (or partial success) the linked chest unlocks. Failure leaves it shut and
// retryable. High skill raises the odds of Success vs. Failure.
void DungeonDialog::tryActivatePuzzle(const QPair<int, int>& leverPos)
{
    if (m_floorDoors.isSolved(leverPos)) return;
    auto it = m_floorDoors.levers().constFind(leverPos);
    if (it == m_floorDoors.levers().constEnd()) return;
    const QPair<int, int> chest = it.value();

    gameStateManager* gsm = gameStateManager::instance();
    const Character actor = gsm->getCurrentCharacter();
    int skill = actor.skillLevel("DisarmTrap");
    if (skill <= 0) skill = actor.skillLevel("Thievery");
    const int dexMod = qMax(0, (actor.dexterity - 10) / 2);
    const int floorLevel = qMax(1, gsm->getGameValue("DungeonLevel").toInt());
    const int dc = 10 + floorLevel;

    QString reason;
    QRandomGenerator rng(QRandomGenerator::global()->generate());
    const auto res = DoorAndSearch::checkSkill(skill, dexMod, dc, rng);
    if (res == DungeonCheckResult::Success || res == DungeonCheckResult::PartialSuccess) {
        m_floorDoors.markSolved(leverPos);
        m_lockedChests.remove(chest);
        m_chestKeys.remove(chest);
        m_floorChests.unlockChest(chest);
        syncFloorChestsToMaps();
        syncFloorDoorsToMaps();
        logMessage(QString("<font color='gold'>The rune-lever clicks; the chest at (%1, %2) unlocks.</font>")
                   .arg(chest.first).arg(chest.second));
        JournalDialog::addEntry("Exploration",
            QString("Pulled the rune-lever at (%1, %2) and unlocked the chest there.")
                .arg(leverPos.first).arg(leverPos.second));
    } else {
        logMessage(QString("<font color='orange'>The rune-lever jams (%1). You need a better check.</font>").arg(reason));
        JournalDialog::addEntry("Exploration",
            QString("Failed to pull the rune-lever at (%1, %2): %3")
                .arg(leverPos.first).arg(leverPos.second).arg(reason));
    }
    drawMinimap();
}

bool DungeonDialog::isWallAt(int x, int y) {
    // Check if the coordinates are outside the map boundaries
    if (x < 0 || x >= MAP_SIZE || y < 0 || y >= MAP_SIZE) {
        return true; 
    }
    // Check if the position is in our obstacle set
    return m_obstaclePositions.contains({x, y});
}

bool DungeonDialog::isWallAtSide(int x, int y, const QString& side) {
    // Retrieve the current facing direction from the UI label
    QString facing = m_compassLabel->text(); 
    int targetX = x;
    int targetY = y;

    // Relative logic: If facing North, "left" is West (-1, 0).
    // If facing South, "left" is East (+1, 0), etc.
    if (facing == "Facing North") {
        targetX = (side == "left") ? x - 1 : x + 1;
    } else if (facing == "Facing South") {
        targetX = (side == "left") ? x + 1 : x - 1;
    } else if (facing == "Facing East") {
        targetY = (side == "left") ? y - 1 : y + 1;
    } else if (facing == "Facing West") {
        targetY = (side == "left") ? y + 1 : y - 1;
    }

    return isWallAt(targetX, targetY);
}

void DungeonDialog::renderWireframeView() {
    m_dungeonScene->clear();
    m_dungeonScene->setBackgroundBrush(Qt::black);

    gameStateManager *gsm = gameStateManager::instance();
    int px = gsm->getGameValue("DungeonX").toInt();
    int py = gsm->getGameValue("DungeonY").toInt();
    QString facing = m_compassLabel->text();

    const int w = 300; 
    const int h = 300;
    
    // Perspective points
    int xs[] = {0, 75, 120, 150}; 
    int ys[] = {0, 75, 120, 150};

    // TEMPORARY: single-monster spawns. Each map tile is one mob; no stack
    // grouping/count is drawn. (Re-enable the adjacency grouping with packs.)

    for (int d = 2; d >= 0; --d) {
        // 1. Calculate tile coordinates for the CENTER path
        int tx = px, ty = py;
        int dx = 0, dy = 0; 
        if (facing.contains("North")) dy = -1;
        else if (facing.contains("South")) dy = 1;
        else if (facing.contains("East"))  dx = 1;
        else if (facing.contains("West"))  dx = -1;

        tx += (dx * d);
        ty += (dy * d);

        // 2. Calculate coordinates for adjacent tiles (Left/Right) at this depth
        // This is necessary to see if the side-corridor is blocked by a wall
        int lx = tx + dy, ly = ty - dx; // Left tile relative to facing
        int rx = tx - dy, ry = ty + dx; // Right tile relative to facing

        // Wall Checks
        bool wallFront      = isWallAt(tx, ty);
        bool wallLeftSide   = isWallAtSide(tx, ty, "left");  // The plane parallel to you
        bool wallRightSide  = isWallAtSide(tx, ty, "right"); // The plane parallel to you
        bool wallInLeftTile = isWallAt(lx, ly);              // The wall inside the side corridor
        bool wallInRightTile = isWallAt(rx, ry);             // The wall inside the side corridor

        // Screen coordinates for this depth
        int xL = xs[d];     int xR = w - xs[d];
        int yT = ys[d];     int yB = h - ys[d];
        int nxL = xs[d+1];  int nxR = w - xs[d+1];
        int nyT = ys[d+1];  int nyB = h - ys[d+1];

        // --- 1. FLOOR & CEILING (Full Span) ---
        QPolygon floor, ceil;
        floor << QPoint(0, yB) << QPoint(w, yB) << QPoint(w, nyB) << QPoint(0, nyB);
        ceil << QPoint(0, yT) << QPoint(w, yT) << QPoint(w, nyT) << QPoint(0, nyT);
        
        int floorCol = qMax(0, 40 - (d * 10));
        int ceilR = qMax(0, 80 - (d * 20)); // Brown base
        m_dungeonScene->addPolygon(floor, QPen(Qt::NoPen), QBrush(QColor(floorCol, floorCol, floorCol)));
        m_dungeonScene->addPolygon(ceil, QPen(Qt::NoPen), QBrush(QColor(ceilR, qMax(0, 50-(d*15)), qMax(0, 30-(d*10)))));

        // --- 2. SIDE-FACING WALLS (Corridor Walls) ---
        int sideWallCol = qMax(0, 80 - (d * 15));
        if (wallLeftSide) {
            QPolygon p; p << QPoint(xL, yT) << QPoint(nxL, nyT) << QPoint(nxL, nyB) << QPoint(xL, yB);
            m_dungeonScene->addPolygon(p, QPen(Qt::black), QBrush(QColor(sideWallCol, sideWallCol, sideWallCol)));
            drawBrickPattern(p, d);
        }
        if (wallRightSide) {
            QPolygon p; p << QPoint(xR, yT) << QPoint(nxR, nyT) << QPoint(nxR, nyB) << QPoint(xR, yB);
            m_dungeonScene->addPolygon(p, QPen(Qt::black), QBrush(QColor(sideWallCol, sideWallCol, sideWallCol)));
            drawBrickPattern(p, d);
        }

        // --- 3. FRONT-FACING WALLS IN SIDE CORRIDORS ---
        // If there is NO side wall blocking the view, check if the adjacent tile has a wall
        int sideRoomWallCol = qMax(0, 65 - (d * 15));
        if (!wallLeftSide && wallInLeftTile) {
            // Draw a wall on the left wing of the screen
            m_dungeonScene->addRect(0, yT, xL, yB - yT, QPen(Qt::black), QBrush(QColor(sideRoomWallCol, sideRoomWallCol, sideRoomWallCol)));
        }
        if (!wallRightSide && wallInRightTile) {
            // Draw a wall on the right wing of the screen
            m_dungeonScene->addRect(xR, yT, w - xR, yB - yT, QPen(Qt::black), QBrush(QColor(sideRoomWallCol, sideRoomWallCol, sideRoomWallCol)));
        }
        
        bool hasAntimagic = m_antimagicPositions.contains({tx, ty});

        // 1. Draw floor/ceiling
        // ... 

        // 2. Draw Antimagic effect on the floor
        if (hasAntimagic) {
            drawAntimagic(d, xL, xR, yB, nxL, nxR, nyB);
        }
        // Identify if tile is water (Adjust based on your tile type logic)
        // Assuming you have a set or map for water tiles
        bool hasWater = m_waterPositions.contains({tx, ty});

        // 1. Draw floor and ceiling first
        // ... (existing floor drawing) ...

        // 2. Draw Water on top of the floor
        if (hasWater) {
            drawWater(d, xL, xR, yB, nxL, nxR, nyB);
        }

        // 1. Check if this tile is a Spinner (Rotator)
        bool hasSpinner = m_rotatorPositions.contains({tx, ty});

        // ... (Existing Floor, Ceiling, and Side Wall rendering)

        // 2. Draw the Spinner effect
        if (hasSpinner) {
            drawSpinner(d, xL, xR, yB, nxL, nxR, nyB);
        }

        // 1. Check for teleporter at this map coordinate
        bool hasTeleporter = m_teleporterPositions.contains({tx, ty});

        // ... existing Floor/Ceiling/Side Wall rendering ...

        // 2. Draw the Teleporter effect on the floor
        if (hasTeleporter) {
            drawTeleporter(d, xL, xR, yB, nxL, nxR, nyB);
        }

        // Check if there is a monster at this coordinate
        const bool hasMonster = m_floorMonsters.contains({tx, ty});
        const QString monsterName = hasMonster ? m_floorMonsters.nameAt({tx, ty}) : QString();
        // TEMPORARY: single-monster spawns. Each tile is one mob; no stack count.
        const int groupCount = hasMonster ? 1 : 0;

        // ... (draw floor and side walls)

        // Draw the monster if present (billboard + name/count label)
        if (hasMonster) {
            drawMonster(d, xL, xR, yB, monsterName, groupCount);
        }   

        // --- 4. FRONT WALL (Main Path) ---
        if (wallFront) {
            int frontCol = qMax(0, 110 - (d * 20));
            m_dungeonScene->addRect(xL, yT, xR - xL, yB - yT, QPen(Qt::black), QBrush(QColor(frontCol, frontCol, frontCol)));
        }
        
        // 1. Check if there is a chute at this specific map tile
        bool hasChute = m_chutePositions.contains({tx, ty});
        // 2. Draw the chute on top of the floor
        if (hasChute) {
            drawChute(d, xL, xR, yB, nxL, nxR, nyB);
        }
    }
}

void DungeonDialog::drawBrickPattern(const QPolygon& wallPoly, int depth) 
{
    Q_UNUSED(depth);
    QRect bounds = wallPoly.boundingRect();
    QPen mortarPen(QColor(40, 40, 40, 150)); // Semi-transparent dark gray
    mortarPen.setWidth(1);

    int rows = 6;    // Number of brick layers
    int columns = 4; // Number of bricks per row
    
    // Calculate row height
    double rowHeight = static_cast<double>(bounds.height()) / rows;

    for (int i = 1; i < rows; ++i) {
        int y = bounds.top() + (i * rowHeight);
        
        // Find left and right edges of the polygon at this specific Y height
        // to ensure bricks don't float outside the perspective wall
        int xMin = bounds.right();
        int xMax = bounds.left();
        
        // Basic scan-line logic to keep lines inside the trapezoid
        for (int x = bounds.left(); x <= bounds.right(); ++x) {
            if (wallPoly.containsPoint(QPoint(x, y), Qt::OddEvenFill)) {
                xMin = qMin(xMin, x);
                xMax = qMax(xMax, x);
            }
        }

        // Draw horizontal mortar line
        if (xMin < xMax) {
            m_dungeonScene->addLine(xMin, y, xMax, y, mortarPen);
            
            // Draw vertical "staggered" mortar lines
            double colWidth = static_cast<double>(xMax - xMin) / columns;
            double offset = (i % 2 == 0) ? 0 : colWidth / 2; // Stagger bricks
            
            for (int j = 0; j <= columns; ++j) {
                int vx = xMin + (j * colWidth) + offset;
                if (vx > xMin && vx < xMax) {
                    m_dungeonScene->addLine(vx, y, vx, y - rowHeight, mortarPen);
                }
            }
        }
    }
}

void DungeonDialog::drawChute(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB) {
    // We want the chute to be in the center of the tile floor
    // Calculate a 40% width/depth hole
    double margin = 0.3;     
    // Interpolate points for the "hole" on the floor
    int cxL = xL + (xR - xL) * margin;
    int cxR = xR - (xR - xL) * margin;
    int cnxL = nxL + (nxR - nxL) * margin;
    int cnxR = nxR - (nxR - nxL) * margin;
    // Perspective depth for the floor (yB to nyB)
    int cyNear = yB;
    int cyFar = yB + (nyB - yB) * 0.6; // The hole doesn't take the whole tile

    QPolygon chuteHole;
    chuteHole << QPoint(cxL, cyNear) << QPoint(cxR, cyNear) 
              << QPoint(cnxR, cyFar) << QPoint(cnxL, cyFar);
    // Draw the "void" (black hole)
    m_dungeonScene->addPolygon(chuteHole, QPen(Qt::black), QBrush(Qt::black));
    // Draw inner "walls" of the chute for a 3D effect
    QPolygon leftInner;
    leftInner << QPoint(cxL, cyNear) << QPoint(cnxL, cyFar) 
              << QPoint(cnxL, cyFar + 10) << QPoint(cxL, cyNear + 10);
    
    int depthShade = qMax(0, 30 - (d * 10));
    m_dungeonScene->addPolygon(leftInner, QPen(Qt::NoPen), QBrush(QColor(depthShade, depthShade, depthShade)));
}

void DungeonDialog::drawMonster(int d, int xL, int xR, int yB, const QString& monsterName, int groupCount) {
    // Calculate size based on depth
    // d=0 (Near): Large, d=2 (Far): Small
    int monsterWidth = (xR - xL) * 0.6; 
    int monsterHeight = monsterWidth * 1.2;
    
    // Center horizontally, sit on the floor (yB)
    int centerX = xL + (xR - xL) / 2;
    int xPos = centerX - (monsterWidth / 2);
    int yPos = yB - monsterHeight;

    // Depth shading: make monsters darker in the distance
    int shade = qMax(0, 200 - (d * 60));
    QColor monsterColor(shade, 0, 0); // Dark red silhouette

    // Prefer the bestiary image when available; else the silhouette billboard.
    static QMap<QString, QString> imagePaths;   // name -> resolved image path
    static QMap<QString, QPixmap> imageCache;   // name -> pixmap (null when unavailable)
    if (imagePaths.isEmpty()) {
        const QStringList bestiaryCandidates = {
            QStringLiteral("data/bestiary.json"),
            QCoreApplication::applicationDirPath() + QStringLiteral("/data/bestiary.json"),
            QCoreApplication::applicationDirPath() + QStringLiteral("/../data/bestiary.json"),
            QStringLiteral("../data/bestiary.json"),
        };
        for (const QString& bp : bestiaryCandidates) {
            QFile file(bp);
            if (!file.exists() || !file.open(QIODevice::ReadOnly)) continue;
            const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            file.close();
            if (!doc.isObject()) continue;
            const QJsonArray arr = doc.object().value(QStringLiteral("monsters")).toArray();
            for (const QJsonValue& v : arr) {
                const QJsonObject o = v.toObject();
                const QString name = o.value(QStringLiteral("name")).toString();
                const QString rel = o.value(QStringLiteral("image")).toString();
                if (name.isEmpty() || rel.isEmpty()) continue;
                const QStringList cands = { rel,
                    QCoreApplication::applicationDirPath() + '/' + rel,
                    QCoreApplication::applicationDirPath() + "/../" + rel,
                    "../" + rel };
                for (const QString& p : cands) {
                    if (QFile::exists(p)) { imagePaths.insert(name, p); break; }
                }
            }
            break;
        }
    }
    QPixmap pix;
    if (imageCache.contains(monsterName)) {
        pix = imageCache.value(monsterName);
    } else {
        const QString path = imagePaths.value(monsterName);
        if (!path.isEmpty()) {
            pix = QPixmap(path);
            if (pix.isNull()) imageCache.insert(monsterName, QPixmap());
            else imageCache.insert(monsterName, pix);
        } else {
            imageCache.insert(monsterName, QPixmap());
        }
    }

    int spriteTop = yPos;
    if (!pix.isNull()) {
        // Draw the bestiary image into the billboard footprint, sitting on the floor.
        const QPixmap scaled = pix.scaled(monsterWidth, monsterHeight, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const int ix = centerX - scaled.width() / 2;
        const int iy = yB - scaled.height();
        auto pixmapItem = m_dungeonScene->addPixmap(scaled);
        pixmapItem->setPos(ix, iy);
        spriteTop = iy;
    } else {
        // Draw a simple head and body (billboard style) fallback.
        QRect body(xPos, yPos + (monsterHeight * 0.3), monsterWidth, monsterHeight * 0.7);
        QRect head(centerX - (monsterWidth / 4), yPos, monsterWidth / 2, monsterHeight * 0.4);
        m_dungeonScene->addEllipse(head, QPen(Qt::black), QBrush(monsterColor));
        m_dungeonScene->addRect(body, QPen(Qt::black), QBrush(monsterColor));
    }

    // Name (+ count when part of a same-named group) label above the sprite
    const QString label = (groupCount > 1)
        ? QStringLiteral("%1 x%2").arg(monsterName).arg(groupCount)
        : monsterName;
    QFont labelFont;
    labelFont.setPointSize(qMax(6, 9 - d));   // shrink/fade with depth
    labelFont.setBold(true);
    auto labelItem = m_dungeonScene->addText(label, labelFont);
    labelItem->setDefaultTextColor(QColor(255, 240, 180, qMax(90, 235 - d * 60)));
    const QRectF br = labelItem->boundingRect();
    labelItem->setPos(centerX - br.width() / 2.0, spriteTop - br.height() - 3);
}

void DungeonDialog::drawTeleporter(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB) 
{
    Q_UNUSED(nxR);
    Q_UNUSED(nxL);
    // Calculate the center and size of the tile floor
    int centerX = xL + (xR - xL) / 2;
    int centerY = yB + (nyB - yB) / 2;    
    // Scale radius based on depth
    int baseRadius = (xR - xL) / 3;
    // Create a shimmering effect with multiple ellipses
    for (int i = 0; i < 3; ++i) {
        int r = baseRadius - (i * (baseRadius / 4));
        QRectF glowRect(centerX - r, centerY - (r / 2), r * 2, r); // Flattened for perspective
        // Alternating cyan/blue glow
        QColor glowColor = (i % 2 == 0) ? QColor(0, 255, 255, 150) : QColor(0, 100, 255, 100);
        // Depth shading: make it dimmer in the distance
        int alpha = glowColor.alpha() - (d * 30);
        glowColor.setAlpha(qMax(0, alpha));
        m_dungeonScene->addEllipse(glowRect, QPen(Qt::white, 1), QBrush(glowColor));
    }
    // Optional: Add some "sparkles" (small white dots)
    for (int j = 0; j < 5; ++j) {
        int sx = centerX + (QRandomGenerator::global()->bounded(baseRadius * 2) - baseRadius);
        int sy = centerY + (QRandomGenerator::global()->bounded(baseRadius) - (baseRadius / 2));
        m_dungeonScene->addRect(sx, sy, 1, 1, QPen(Qt::white), QBrush(Qt::white));
    }
}

void DungeonDialog::drawSpinner(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB) {
    // Calculate the center of the tile floor using both near and far bounds
    int centerX = (xL + xR + nxL + nxR) / 4;
    int centerY = (yB + nyB) / 2;    
    // Scale the size of the spinner based on the available floor width at this depth
    int radius = (xR - xL) / 3;
    QPen spinnerPen(QColor(200, 200, 0), 2); 
    // Depth shading to make it darker in the distance
    int alpha = qMax(0, 200 - (d * 50));
    spinnerPen.setColor(QColor(200, 200, 0, alpha));
    // Define the bounding rect for the ellipse/arcs, flattened for perspective
    QRectF arcRect(centerX - radius, centerY - (radius / 2), radius * 2, radius);
    // QGraphicsScene doesn't have addArc; we use QPainterPath instead
    for (int i = 0; i < 4; ++i) {
        QPainterPath path;
        int startAngle = i * 90; // Angles in QPainterPath are in degrees
        int spanAngle = 60;
        
        path.arcMoveTo(arcRect, startAngle);
        path.arcTo(arcRect, startAngle, spanAngle);
        
        m_dungeonScene->addPath(path, spinnerPen);
    }
    // Add a center point (uses near/far center)
    m_dungeonScene->addEllipse(centerX - 2, centerY - 1, 4, 2, spinnerPen, QBrush(spinnerPen.color()));
}

void DungeonDialog::drawWater(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB) {
    // 1. Create the water surface polygon (the floor area)
    QPolygon waterPoly;
    waterPoly << QPoint(xL, yB) << QPoint(xR, yB) << QPoint(nxR, nyB) << QPoint(nxL, nyB);
    // Deep blue color, semi-transparent so you can still see the floor/chutes
    int alpha = qMax(0, 180 - (d * 40));
    QColor waterColor(0, 105, 148, alpha); // Sea Blue
    m_dungeonScene->addPolygon(waterPoly, QPen(Qt::NoPen), QBrush(waterColor));
    // 2. Add "Ripples" (shimmering lines)
    QPen ripplePen(QColor(255, 255, 255, qMax(0, 100 - (d * 30))));
    ripplePen.setWidth(1);
    // Draw 3 horizontal lines at different depths within the tile
    for (int i = 1; i <= 3; ++i) {
        double ratio = i / 4.0;
        // Interpolate Y position between near (yB) and far (nyB)
        int ry = yB + (nyB - yB) * ratio;
        // Interpolate X width based on perspective
        int rxL = xL + (nxL - xL) * ratio;
        int rxR = xR + (nxR - xR) * ratio;
        // Draw a partial shimmering line (not the whole width for a natural look)
        int rippleWidth = (rxR - rxL) * 0.6;
        int rippleStart = rxL + (rxR - rxL) * 0.2;
        
        m_dungeonScene->addLine(rippleStart, ry, rippleStart + rippleWidth, ry, ripplePen);
    }
}
void DungeonDialog::drawAntimagic(int d, int xL, int xR, int yB, int nxL, int nxR, int nyB) {
    // Define the floor polygon for clipping or reference
    QPolygon floorPoly;
    floorPoly << QPoint(xL, yB) << QPoint(xR, yB) << QPoint(nxR, nyB) << QPoint(nxL, nyB);
    // Color: A muted, "dulling" purple or gray
    int alpha = qMax(0, 120 - (d * 30));
    QColor fieldColor(100, 100, 150, alpha); 
    // Draw a subtle tint first
    m_dungeonScene->addPolygon(floorPoly, QPen(Qt::NoPen), QBrush(fieldColor));
    // Draw "Static" lines (cross-hatch pattern)
    QPen staticPen(QColor(200, 200, 255, qMax(0, 150 - (d * 40))));
    staticPen.setWidth(1);

    int lines = 5;
    for (int i = 0; i <= lines; ++i) {
        double ratio = (double)i / lines;

        // Vertical-ish lines (converging towards vanishing point)
        int xNear = xL + (xR - xL) * ratio;
        int xFar = nxL + (nxR - nxL) * ratio;
        m_dungeonScene->addLine(xNear, yB, xFar, nyB, staticPen);

        // Horizontal lines (interpolated by depth)
        int yHoriz = yB + (nyB - yB) * ratio;
        int xHLeft = xL + (nxL - xL) * ratio;
        int xHRight = xR + (nxR - xR) * ratio;
        m_dungeonScene->addLine(xHLeft, yHoriz, xHRight, yHoriz, staticPen);
    }
}

void DungeonDialog::togglePartyInfo() {
    if (m_charSheet) {
        m_charSheet->close();
        m_charSheet = nullptr; 
        return;
    }

    m_charSheet = new PartyInfoDialog(this);
    // 1. ADD Qt::WindowDoesNotAcceptFocus
    // This allows the main window to keep keyboard focus for movement
    m_charSheet->setWindowFlags(Qt::Tool | 
                                Qt::WindowStaysOnTopHint | 
                                Qt::WindowDoesNotAcceptFocus |
                                Qt::CustomizeWindowHint | 
                                Qt::WindowTitleHint | 
                                Qt::WindowCloseButtonHint);

    m_charSheet->setAttribute(Qt::WA_DeleteOnClose);
    connect(m_charSheet, &QObject::destroyed, this, [this]() { m_charSheet = nullptr; });
    // 2. Use show() but DO NOT call activateWindow() or raise()
    // activateWindow() is what forces the focus change; we want to avoid that.
    m_charSheet->show();
    // 3. Position in Bottom-Right
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen) {
        QRect screenGeometry = screen->availableGeometry();
        int dialogWidth = m_charSheet->frameGeometry().width();
        int dialogHeight = m_charSheet->frameGeometry().height();
        int padding = 10;

        m_charSheet->move(screenGeometry.width() - dialogWidth - padding,
                          screenGeometry.height() - dialogHeight - padding);
    }
}

void DungeonDialog::on_spellButton_clicked() 
{ 
    if (antimagicBlocksCasting()) {
        logMessage("<font color='purple'>An antimagic field prevents you from casting spells here!</font>");
        return;
    }

    // Open the spell casting dialog
    SpellCastingDialog* spellDialog = new SpellCastingDialog(this, m_inCombat);
    spellDialog->setAttribute(Qt::WA_DeleteOnClose);

    // Connect spell effects to dungeon actions
    connect(spellDialog, &SpellCastingDialog::spellCast, this,
            [this](const QString& spellName, const SpellResult& result) {
                applySpellCastResult(spellName, result);
            });

    spellDialog->exec();
}

// Apply a resolved cast result: combat damage (school-aware) and/or teleport.
void DungeonDialog::applySpellCastResult(const QString& spellName, const SpellResult& result)
{
    logMessage(QString("<font color='cyan'>%1</font>").arg(result.message));

    // 6.4b: Charm of Opening disarms a chest trap on/adjacent to the player.
    if (spellName == "Charm of Opening") {
        const QPair<int, int> cur = getCurrentPosition();
        const QPair<int, int> nb[4] = { {cur.first+1,cur.second},{cur.first-1,cur.second},{cur.first,cur.second+1},{cur.first,cur.second-1} };
        QPair<int, int> target = {-1, -1};
        if (m_chestTraps.contains(cur)) target = cur;
        else for (const auto& n : nb) { if (m_chestTraps.contains(n)) { target = n; break; } }
        if (target.first >= 0) {
            m_chestTraps.remove(target);
            m_floorChests.clearTrap(target);
            syncFloorChestsToMaps();
            logMessage(QString("<font color='green'>Charm of Opening dispels the chest trap at (%1, %2)!</font>").arg(target.first).arg(target.second));
        } else {
            logMessage("Charm of Opening: no trapped chest in sight.");
        }
        return;
    }

    // Handle damage to a monster if in combat (tick engine: the spell was the
    // player action; resolve the rest of the round without a second player step).
    if (m_inCombat && m_combatState && m_combatActions) {
        if (result.damageDealt > 0) {
            int targetIdx = selectedMonsterIndex();
            if (targetIdx < 0) targetIdx = selectFirstLivingMonster();
            if (targetIdx >= 0) {
                QString dmgResult;
                m_combatActions->applySpellDamageBySchool(targetIdx, spellName, result.damageDealt, dmgResult);
                logMessage(QString("<font color='yellow'>%1</font>").arg(dmgResult));

                if (!m_combatState->participant(targetIdx).isAlive) {
                    QPair<int, int> pos = getCurrentPosition();
                    m_floorMonsters.remove(pos);
                    syncFloorMonstersToMaps();
                    renderWireframeView();
                    drawMinimap();
                }
            }
        }

        QStringList deaths = m_deathHandler->processDeaths();
        for (const QString& d : deaths) logMessage(d);
        syncCombatToGameState();
        updateCombatUI();

        // Tick engine: resolve the round (player step skipped — the spell acted)
        // and resume the tick timer.
        m_combatState->clearForcedCurrent();
        stopCombatTick();
        const QString out = resolveCombatTick(false);
        if (!out.isEmpty()) logMessage(out);
        startCombatTick();
    }

    // Handle teleport spell
    if (result.effectApplied == "Teleport") {
        on_teleportButton_clicked();
    }
}

// Quick-cast the spell bound to a hotkey slot (0-8 == F1-F9).
void DungeonDialog::castSpellBuffer(int slot)
{
    gameStateManager* gsm = gameStateManager::instance();
    const QString charName = gsm->getGameValue("CurrentCharacterName").toString();
    if (charName.isEmpty()) {
        logMessage("No current character for spell buffers.");
        return;
    }
    const QMap<QString, QString> buffers = gsm->getSpellBuffers(charName);
    const QString key = QString::number(slot + 1);
    if (!buffers.contains(key)) {
        logMessage(QString("No spell assigned to F%1. Open Spell Buffers (B) to assign one.").arg(slot + 1));
        return;
    }
    if (antimagicBlocksCasting()) {
        logMessage("<font color='purple'>An antimagic field prevents you from casting spells here!</font>");
        return;
    }

    if (!m_castHelper)
        m_castHelper = new SpellCastingDialog(this, m_inCombat);
    m_castHelper->setCastInCombat(m_inCombat);

    SpellResult result;
    if (!m_castHelper->castPreparedSpell(buffers.value(key), result)) {
        logMessage(QString("<font color='red'>Cannot cast %1 (unknown, non-combat in combat, or not enough mana).</font>").arg(buffers.value(key)));
        return;
    }
    logMessage(QString("<font color='cyan'>%1</font>").arg(result.message));
    applySpellCastResult(buffers.value(key), result);
}

bool DungeonDialog::antimagicBlocksCasting() const
{
    gameStateManager* gsm = gameStateManager::instance();
    const QPair<int, int> pos = { gsm->getGameValue("DungeonX").toInt(), gsm->getGameValue("DungeonY").toInt() };
    return m_antimagicPositions.contains(pos);
}

// Refresh the F1-F9 slot button labels from the current character's buffers.
void DungeonDialog::refreshSpellSlotButtons()
{
    const QString charName = gameStateManager::instance()->getGameValue("CurrentCharacterName").toString();
    const QMap<QString, QString> buffers = gameStateManager::instance()->getSpellBuffers(charName);
    for (int i = 0; i < 9; ++i) {
        const QString key = QString::number(i + 1);
        const QString spell = buffers.value(key);
        if (!m_spellSlotButtons[i])
            continue;
        m_spellSlotButtons[i]->setText(QString("F%1: %2").arg(i + 1).arg(spell.isEmpty() ? "(empty)" : spell));
        m_spellSlotButtons[i]->setToolTip(spell.isEmpty()
            ? QString("No spell assigned to F%1. Press B or open Spell Buffers to assign one.").arg(i + 1)
            : QString("F%1: %2 — quick-cast (works in dungeon/combat)").arg(i + 1).arg(spell));
    }
}

void DungeonDialog::on_spellBuffersButton_clicked()
{
    const QString charName = gameStateManager::instance()->getGameValue("CurrentCharacterName").toString();
    if (charName.isEmpty()) {
        QMessageBox::information(this, "Spell Buffers", "No current character.");
        return;
    }
    auto* dlg = new SpellBuffersDialog(this, charName);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->exec();
    refreshSpellSlotButtons(); // refresh after editing (assign/clear)
}

void DungeonDialog::awardBattleLoot() {
    gameStateManager* gsm = gameStateManager::instance();
    // Retrieve the full item list loaded into gameStateManager
    const QList<QVariantMap>& allItems = gsm->itemData();
    if (allItems.isEmpty()) return;

    // Select a random item from the database
    int itemIdx = QRandomGenerator::global()->bounded(allItems.size());
    QString itemName = allItems.at(itemIdx).value("name").toString();

    // Store the item in the character's inventory
    HeldItem lootItem;
    lootItem.name = itemName;
    lootItem.identified = false;  // dungeon loot starts unidentified
    if (const ItemDef* def = ItemDatabase::instance().byName(itemName)) {
        lootItem.M4E97 = static_cast<int16_t>(def->id);
    }
    gsm->addItemToInventory(lootItem);

    // Show the item to the player in the message log
    logMessage(QString("<font color='gold'>The monster dropped a %1!</font>").arg(itemName));
}

QStringList DungeonDialog::getThematicMonsters(int level) const
{
    // Encounter composition is keyed by floor depth and lives in the pure
    // EncounterBuilder::thematicMonstersForFloor (depth-keyed thematic pool,
    // ±3 widening, never-empty fallback) so it is testable without game state.
    const QList<QVariantMap>& table = gameStateManager::instance()->getMonsterData();
    return EncounterBuilder::thematicMonstersForFloor(table, level);
}

DungeonDialog::~DungeonDialog(){}
