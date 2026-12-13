#include "mainMenu.h"
#include "gameStateManager.h"
#include "audioManager.h"
#include "src/theCity.h"
#include "src/storyDialog.h"
// Dialog and UI Includes
#include "src/hall_of_records/hallofrecordsdialog.h"
#include "src/create_character/createcharacterdialog.h"
#include "src/options_dialog/optionsdialog.h"
#include "src/about_dialog/AboutDialog.h"

#include "src/helplesson/helplesson.h"
#include "src/loadingscreen/LoadingScreen.h"
#include "src/load_party_dialog/LoadPartyDialog.h"
#include "src/assemble_party_dialog/AssemblePartyDialog.h"
#include <QInputDialog>
#include <QRegularExpression>
#include "src/race_data/RaceData.h"
#include "src/core/DungeonLevelState.h"
#include "src/core/ResolutionScaler.h"
#include "test/selftest.h"
#include "src/dungeon_dialog/DungeonDialog.h"
#include <QPushButton>
// Qt Includes
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QApplication>
#include <QKeyEvent>
#include <QScreen>
#include <QMessageBox>
#include <QDebug>
#include <QFile>
#include <QTextStream>
#include <QFileDialog>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFileInfo>
#include <QDateTime>
#include <algorithm>
#include <QPainter>

GameMenu::GameMenu(QWidget *parent)
    : QWidget(parent)
    , m_settings("MyCompany", "MyApp")
    , m_subfolderName(m_settings.value("Paths/SubfolderName", "data/characters").toString())
{
    // 1. Core Engine Initialization
    gameStateManager::instance()->loadFontSprite("resources/images/font_spritesheet_transparent.png");
    gameStateManager::instance()->incrementPartyAge(1);
    EventManager::instance()->loadEvents("./data/events-json");
    // 2. Window Styling and Palette
    QPalette pal = this->palette();
    pal.setColor(QPalette::Window, Qt::black);
    setPalette(pal);
    setAutoFillBackground(true);
    setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                   Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint);
    setWindowTitle("BLACK LANDS");
    // 3. Modular Setup
    setupUI();
    setupConnections();
    loadStyleSheet();
    loadBackgroundImage();
    // 4. Initial State
    refreshContinueState();
    playMenuAudio();
    scaleGeometry();
    EventManager::instance()->update("GAME_START");
    qApp->installEventFilter(this);   // reliable ESC -> last window (menu-only)
}

void GameMenu::setupUI() {
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(40, 30, 40, 30);
    mainLayout->setSpacing(12);

    QFont font;
    font.setPointSize(16);
    font.setBold(true);

    m_continueButton = new QPushButton(tr("Continue"), this);
    m_continueButton->setObjectName("continueButton");
    m_continueButton->setMinimumHeight(50);
    m_continueButton->setFont(font);

    m_newButton = new QPushButton(tr("New Game"), this);
    m_newButton->setObjectName("newGameButton");
    m_newButton->setMinimumHeight(45);
    m_newButton->setFont(font);

    

    m_saveButton = new QPushButton(tr("Save Game"), this);
    m_saveButton->setObjectName("saveGameButton");
    m_saveButton->setMinimumHeight(45);
    m_saveButton->setFont(font);

    m_loadButton = new QPushButton(tr("Load Game"), this);
    m_loadButton->setObjectName("loadGameButton");
    m_loadButton->setMinimumHeight(45);
    m_loadButton->setFont(font);

    m_recordsButton = new QPushButton(tr("Hall of Records"), this);
    m_recordsButton->setObjectName("recordsButton");
    m_recordsButton->setMinimumHeight(40);
    m_recordsButton->setFont(font);

    m_optionsButton = new QPushButton(tr("Options"), this);
    m_optionsButton->setObjectName("optionsButton");
    m_optionsButton->setMinimumHeight(35);
    m_optionsButton->setFont(font);

    m_helpButton = new QPushButton(tr("Help"), this);
    m_helpButton->setObjectName("helpButton");
    m_helpButton->setMinimumHeight(35);
    m_helpButton->setFont(font);

    m_aboutButton = new QPushButton(tr("About"), this);
    m_aboutButton->setObjectName("aboutButton");
    m_aboutButton->setMinimumHeight(35);
    m_aboutButton->setFont(font);

    m_exitButton = new QPushButton(tr("Quit"), this);
    m_exitButton->setObjectName("exitButton");
    m_exitButton->setMinimumHeight(35);
    m_exitButton->setFont(font);

    // Screen-based Resizing
    setMinimumSize(600, 500);
    QScreen *screen = QGuiApplication::primaryScreen();
    if (screen) {
        resize(screen->geometry().width() * 0.5, screen->geometry().height() * 0.75);
    }
}

void GameMenu::setupConnections() {
    // Button Signals
    connect(m_continueButton, &QPushButton::clicked, this, &GameMenu::onContinueClicked);
    connect(m_newButton, &QPushButton::clicked, this, &GameMenu::startNewGame);
    
    connect(m_saveButton, &QPushButton::clicked, this, &GameMenu::saveGame);
    connect(m_loadButton, &QPushButton::clicked, this, &GameMenu::loadGame);
    connect(m_helpButton, &QPushButton::clicked, this, &GameMenu::onHelpClicked);
    connect(m_recordsButton, &QPushButton::clicked, this, &GameMenu::showRecords);
    connect(m_optionsButton, &QPushButton::clicked, this, &GameMenu::onOptionsClicked);
    connect(m_aboutButton, &QPushButton::clicked, this, &GameMenu::onAboutClicked);
    connect(m_exitButton, &QPushButton::clicked, this, &GameMenu::quitGame);

    // Engine Signals
    connect(EventManager::instance(), &EventManager::eventTriggered, this, &GameMenu::onEventTriggered);
}

void GameMenu::loadStyleSheet() {
    QFile styleFile(":/src/qss/MainMenu.qss");
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        setStyleSheet(QTextStream(&styleFile).readAll());
    } else {
        qDebug() << "Style file not found at :/src/qss/MainMenu.qss";
    }
}

void GameMenu::loadBackgroundImage() {
    // Load via QRC (embedded resource) - the manifest system handles the rest at startup
    QPixmap pixmap(":/resources/images/banner.jpg");
    if (!pixmap.isNull()) {
        m_backgroundPixmap = pixmap;
        resizeEvent(nullptr); // Force initial scale
        gameStateManager::instance()->setGameValue("ResourcesLoaded", true);
        qDebug() << "Background image loaded via QRC";
    } else {
        // Fallback: try application directory (for development builds)
        QString imagePath = QDir::cleanPath(qApp->applicationDirPath() + "/introtitle.png");
        if (!pixmap.load(imagePath)) {
            qWarning() << "Failed to load background image from both QRC and filesystem";
        } else {
            m_backgroundPixmap = pixmap;
            resizeEvent(nullptr);
            gameStateManager::instance()->setGameValue("ResourcesLoaded", true);
        }
    }
}

void GameMenu::paintEvent(QPaintEvent *event) {
    QWidget::paintEvent(event);
    // Background is drawn via palette brush in resizeEvent — no debug text.
}

void GameMenu::resizeEvent(QResizeEvent *event) {
    if (!m_backgroundPixmap.isNull()) {
        QPalette palette;
        palette.setBrush(QPalette::Window, m_backgroundPixmap.scaled(size(),
                         Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
        setPalette(palette);
    }
    QWidget::resizeEvent(event);
    positionContinueButton();
    positionQuitButton();
    positionAboutButton();
    positionNewButton();
    positionLoadButton();
    positionSaveButton();
    positionHelpButton();
    positionOptionsButton();
    
    positionRecordsButton();
}

void GameMenu::refreshContinueState() {
    // Paused from a live game: Continue is hidden (ESC resumes the live session;
    // Load Game/New Game cover alternatives). Only a cold menu offers Continue.
    if (m_pausedFromGame) {
        m_continueButton->setVisible(false);
        return;
    }

    QString autosavePath = "data/saves/autosave.json";
    QFile autosaveFile(autosavePath);

    if (!autosaveFile.exists()) {
        m_continueButton->setVisible(false);
        //m_partyPreviewLabel->setVisible(false);
        return;
    }

    // Check if autosave is valid JSON with a living party
    if (!autosaveFile.open(QIODevice::ReadOnly)) {
        m_continueButton->setVisible(false);
        //m_partyPreviewLabel->setVisible(false);
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(autosaveFile.readAll());
    autosaveFile.close();

    if (doc.isNull() || doc.isEmpty() || !doc.isObject()) {
        m_continueButton->setVisible(false);
        //m_partyPreviewLabel->setVisible(false);
        return;
    }

    QJsonObject root = doc.object();
    bool hasLiving = false;
    if (root.contains("Party") && root["Party"].isObject()) {
        QJsonObject party = root["Party"].toObject();
        QJsonArray members = party.value("Members").toArray();
        for (const QJsonValue &v : members) {
            QJsonObject member = v.toObject();
            QString name = member.value("Name").toString();
            bool alive = member.value("isAlive").toBool(true);
            int hp = member.value("HP").toInt(0);
            if (name != "Empty Slot" && !name.isEmpty() && alive && hp > 0) {
                hasLiving = true;
                break;
            }
        }
    }

    if (!hasLiving) {
        m_continueButton->setVisible(false);
        //m_partyPreviewLabel->setVisible(false);
        return;
    }

    m_continueButton->setVisible(true);
    m_continueButton->setEnabled(true);
    //m_partyPreviewLabel->setVisible(true);
    //m_partyPreviewLabel->setText(partyPreviewText());
}

QString GameMenu::partyPreviewText() const {
    QString autosavePath = "data/saves/autosave.json";
    QFile file(autosavePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return tr("Cannot read save");
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (doc.isNull() || !doc.isObject()) {
        return tr("Invalid save");
    }

    QJsonObject root = doc.object();
    QStringList memberNames;
    int totalLevel = 0;
    int memberCount = 0;

    if (root.contains("Party") && root["Party"].isObject()) {
        QJsonObject party = root["Party"].toObject();
        QJsonArray members = party.value("Members").toArray();
        for (const QJsonValue &v : members) {
            QJsonObject member = v.toObject();
            QString name = member.value("Name").toString();
            int level = member.value("Level").toInt(1);
            bool alive = member.value("isAlive").toBool(true);
            if (name != "Empty Slot" && !name.isEmpty()) {
                memberNames.append(name + (alive ? "" : " (deceased)"));
                totalLevel += level;
                memberCount++;
            }
        }
    }

    if (memberCount == 0) {
        return tr("No party members");
    }

    return tr("Party: %1 — %2 members — avg level %3")
        .arg(memberNames.join(", "))
        .arg(memberCount)
        .arg(totalLevel / memberCount);
}

void GameMenu::applyScaling(QWidget* widget) {
    if (!widget) return;
    // Scale fonts
    QFont font = widget->font();
    font.setPointSize(static_cast<int>(ResolutionScaler::instance().scaleFontSize(font.pointSizeF())));
    widget->setFont(font);

    // Scale minimum sizes
    if (widget->minimumSize().width() > 0 || widget->minimumSize().height() > 0) {
        QSize minSize = widget->minimumSize();
        minSize = ResolutionScaler::instance().scaledSize(minSize);
        widget->setMinimumSize(minSize);
    }

    // NOTE: Widget geometry is NOT scaled here - the layout system
    // handles positioning based on the new window size

    // Recurse into children
    QList<QWidget*> children = widget->findChildren<QWidget*>();
    for (QWidget* child : children) {
        applyScaling(child);
    }
}

void GameMenu::scaleFonts() {
    applyScaling(this);
}

void GameMenu::scaleGeometry() {
    QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen) return;

    QRect available = screen->availableGeometry();
    if (available.isEmpty()) return;

    // Set window to full screen
    setGeometry(available.x(), available.y(), available.width(), available.height());
    setWindowState(Qt::WindowFullScreen);

    // Scale all widgets
    applyScaling(this);

    // Refresh the layout to recalculate widget positions
    if (layout()) {
        layout()->invalidate();
        layout()->activate();
    }
}

void GameMenu::onContinueClicked() {
    audioManager::instance()->stopAllAudio();
    if (gameStateManager::instance()->loadFullGameState("autosave")) {
        if (gameStateManager::instance()->hasLivingCharacters()) {
            enterCity();
        } else {
            QMessageBox::warning(this, tr("Load Error"),
                                 tr("The autosave party is deceased."));
        }
    } else {
        QMessageBox::warning(this, tr("Load Error"),
                             tr("Failed to load autosave."));
    }
}

void GameMenu::enterCity() {
    audioManager::instance()->stopAllAudio();

    // Fresh entry from the menu: drop any leftover zone windows and build a
    // fresh city (matches the old behavior of a new city per enterCity).
    if (m_dungeon) { m_dungeon->hide(); m_dungeon->disconnect(this); m_dungeon->deleteLater(); m_dungeon = nullptr; }
    if (m_city)   { m_city->hide();   m_city->disconnect(this);   m_city->deleteLater();   m_city = nullptr; }
    m_lastWindow = nullptr;

    m_city = new theCity(this);
    connect(m_city, &theCity::dungeonRequested, this, &GameMenu::onDungeonRequested);
    connect(m_city, &theCity::exitToMenu, this, &GameMenu::onCityExitToMenu);

    hide();
    m_city->show(); m_city->raise(); m_city->activateWindow(); m_city->setFocus();
    m_lastWindow = m_city;
    m_dungeonLast = false;
    refreshContinueState();
}

void GameMenu::onDungeonRequested(bool startInAbyss) {
    audioManager::instance()->stopAllAudio();
    // Defensive: no stale dungeon should exist when entering from the city.
    if (m_dungeon) { m_dungeon->disconnect(this); m_dungeon->deleteLater(); m_dungeon = nullptr; }

    // The dungeon is owned by the menu (NOT a child of the city) so it can be
    // kept alive across ESC->menu and returned to exactly where the player left
    // it. The menu owns its lifetime (no WA_DeleteOnClose).
    m_dungeon = new DungeonDialog(this, startInAbyss);
    m_dungeon->setAttribute(Qt::WA_DeleteOnClose, false);
    connect(m_dungeon, &DungeonDialog::exitedDungeonToCity, this, &GameMenu::onDungeonExitToCity);
    connect(m_dungeon, &DungeonDialog::exitedDungeonToMainMenu, this, &GameMenu::onDungeonExitToMenu);
    connect(m_dungeon, &DungeonDialog::exitedDungeonToGameOver, this, &GameMenu::onDungeonExitToGameOver, Qt::QueuedConnection);

    if (m_city) m_city->hide();
    this->hide();
    m_dungeon->show(); m_dungeon->raise(); m_dungeon->activateWindow(); m_dungeon->setFocus();
    m_lastWindow = m_dungeon;
}

void GameMenu::onDungeonExitToCity() {
    // Surface exit or party wipe (bodies stay in the dungeon): the dungeon has
    // closed; drop it and return to the still-alive city.
    DungeonDialog *d = m_dungeon;
    m_dungeon = nullptr;
    if (d) { d->disconnect(this); d->deleteLater(); }
    if (m_city) {
        m_city->showFromOverlay();
        m_lastWindow = m_city;
        m_dungeonLast = false;
    } else {
        enterCity();
    }
    // Caveat 4: auto-revive downed companions when back in the city (safe point).
    const int revived = gameStateManager::instance()->reviveDownedCompanions();
    if (revived > 0)
        qDebug() << "Revived" << revived << "downed companion(s) on return to the city.";
    refreshContinueState();
}

void GameMenu::onDungeonExitToMenu() {
    // ESC in the dungeon -> main menu, but KEEP the dungeon alive (hidden) so
    // ESC on the menu returns to it at the exact spot the player left it.
    audioManager::instance()->stopAllAudio();
    if (m_dungeon) m_dungeon->hide();   // NOT deleted — kept for ESC-return
    // Ensure the city is fully hidden/behind so the menu is the sole active
    // window and ESC can't be intercepted by it.
    if (m_city) m_city->hide();
    this->show(); this->activateWindow(); this->setFocus();
    if (m_dungeon) m_lastWindow = m_dungeon;
    m_dungeonLast = true;
    m_pausedFromGame = true;
    refreshContinueState();
}

void GameMenu::onDungeonExitToGameOver() {
    // Solo death -> game over -> fresh character/party. Drop both zone windows.
    DungeonDialog *d = m_dungeon; m_dungeon = nullptr;
    if (d) { d->disconnect(this); d->deleteLater(); }
    theCity *c = m_city; m_city = nullptr;
    if (c) { c->disconnect(this); c->deleteLater(); }
    m_lastWindow = nullptr;
    m_pausedFromGame = false;   // session ended: menu is not a pause anymore
    this->show(); this->activateWindow(); this->setFocus();
    refreshContinueState();
    startNewGame();
}

void GameMenu::onCityExitToMenu() {
    // City exit / ESC / window close -> main menu; keep the city alive (hidden)
    // so ESC can return to it as the last window.
    audioManager::instance()->stopAllAudio();
    if (m_city) m_city->hide();
    this->show(); this->activateWindow(); this->setFocus();
    if (m_city) m_lastWindow = m_city;
    m_dungeonLast = false;
    m_pausedFromGame = true;
    refreshContinueState();
}

void GameMenu::showLastWindow() {
    // Prefer the dungeon when the player most recently left it, so
    // dungeon->menu->back returns to the dungeon and never the city.
    QWidget *w = (m_dungeonLast && m_dungeon) ? m_dungeon : m_lastWindow;
    if (!w) return;
    // Hide every OTHER zone window first so a stale city/dungeon can never
    // sit on top of the one we're returning to.
    if (m_city && m_city != w) m_city->hide();
    if (m_dungeon && m_dungeon != w) m_dungeon->hide();
    this->hide();
    if (w == m_dungeon && m_dungeon) {
        m_dungeon->show(); m_dungeon->raise(); m_dungeon->activateWindow(); m_dungeon->setFocus();
    } else if (w == m_city && m_city) {
        m_city->showFromOverlay();
    } else {
        w->show(); w->raise(); w->activateWindow(); w->setFocus();
    }
    refreshContinueState();
}

bool GameMenu::eventFilter(QObject *obj, QEvent *ev) {
    if (ev->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(ev);
        if (ke->key() == Qt::Key_Escape
            && QApplication::activeWindow() == this
            && !QApplication::activeModalWidget() && !QApplication::activePopupWidget()
            && m_lastWindow && !m_lastWindow->isVisible()) {
            showLastWindow();
            return true; // consume: handled
        }
    }
    return QWidget::eventFilter(obj, ev);
}

void GameMenu::loadGame() {
    LoadPartyDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted) {
        return;
    }

    QString filePath = dlg.selectedPartyPath();
    if (filePath.isEmpty()) {
        return;
    }

    // Extract the save name from the path (e.g. "data/saves/autosave.json" → "autosave")
    QFileInfo fi(filePath);
    QString saveName = fi.completeBaseName();

    if (gameStateManager::instance()->loadFullGameState(saveName)) {
        if (gameStateManager::instance()->hasLivingCharacters()) {
            enterCity();
        } else {
            QMessageBox::warning(this, tr("Load Error"),
                                 tr("The saved party is deceased."));
        }
    } else {
        QMessageBox::warning(this, tr("Load Error"),
                             tr("Failed to load the save file."));
    }
}

void GameMenu::saveGame() {
    bool ok;
    QString name = QInputDialog::getText(this, tr("Save Game"),
        tr("Save name:"), QLineEdit::Normal, tr("save"), &ok);
    if (!ok || name.isEmpty()) return;

    // Sanitize: no path separators, no ..
    name = name.replace(QRegularExpression("[^a-zA-Z0-9_\\-]"), "_");

    if (gameStateManager::instance()->saveFullGameState(name)) {
        gameStateManager::instance()->setCurrentSaveName(name);
        QMessageBox::information(this, tr("Save Game"),
            tr("Game saved as '%1'.").arg(name));
    } else {
        QMessageBox::critical(this, tr("Save Error"),
            tr("Failed to save the game."));
    }
}

void GameMenu::onCharacterCreated(const QString &characterName) {
    // CreateCharacterDialog already saved the character to data/characters/
    // and added it to the party. New game => the current save is the autosave.
    // Reset it so a later tavern recruit (move) strips the character from the
    // correct saves instead of a stale one.
    gameStateManager::instance()->setCurrentSaveName("autosave");
    gameStateManager::instance()->startAutosave(10000); // 10s intervals
    enterCity();
}

void GameMenu::quitGame() {
    qApp->quit();
}

// Dialog Launchers
void GameMenu::showRecords() {
    (new HallOfRecordsDialog(this))->show();
}

void GameMenu::onOptionsClicked() {
    (new OptionsDialog(this))->show();
}

void GameMenu::onAboutClicked() {
    (new AboutDialog(this))->show();
}

void GameMenu::onHelpClicked() {
    (new HelpLessonDialog(this))->show();
}

void GameMenu::startNewGame() {
    audioManager::instance()->stopAllAudio();

    // Clear any leftover dungeon / placed-item state from a previous game so
    // a fresh start never inherits stale floors or items.
    DungeonLevelRegistry::instance().clear();

    // Start with an empty party and no carried companions.
    gameStateManager::instance()->getPartyMembers().clear();
    gameStateManager::instance()->clearOwnedCompanions();
    gameStateManager::instance()->clearSpellBuffers();

    // A new game requires at least one character. Open the character creation
    // dialog — if the user cancels, no game is started.
    auto *dialog = new CreateCharacterDialog(loadRaceData(), loadGuildData(), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &CreateCharacterDialog::characterCreated, this, [this](const QString &name) {
        // A new game always starts from the autosave. Track it as the current
        // save so a later tavern recruit (move) strips characters from the
        // correct saves instead of a stale named one left over from the last
        // game/save.
        gameStateManager::instance()->setCurrentSaveName("autosave");
        // Write the initial game state so Continue works.
        gameStateManager::instance()->saveFullGameState("autosave");
        gameStateManager::instance()->startAutosave(10000);
        enterCity();
    });
    dialog->show();
}



void GameMenu::onEventTriggered(const GameEvent& event) {
    qDebug() << "Triggered event:" << event.id << event.description;
}

void GameMenu::playMenuAudio() {
    // Route through the single shared music player (enforces one song at a time).
    audioManager::instance()->playMusic("qrc:/resources/audio/ogg/themesc.ogg");
}

void GameMenu::stopMenuAudio() {
    // Stop music only; SFX are handled separately (noSoundFx / SFX slider).
    audioManager::instance()->stopMusic();
}

void GameMenu::closeEvent(QCloseEvent *event) {
    stopMenuAudio();
    QWidget::closeEvent(event);
}

void GameMenu::hideEvent(QHideEvent *event) {
    stopMenuAudio();
    QWidget::hideEvent(event);
}

void GameMenu::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    playMenuAudio();
}

void GameMenu::positionContinueButton() {
    if (!m_continueButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.20);

    m_continueButton->setGeometry(x, y, btnWidth, btnHeight);
    m_continueButton->raise(); // Keep above sibling widgets if overlapping
}

void GameMenu::positionQuitButton() {
    if (!m_exitButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.25);

    m_exitButton->setGeometry(x, y, btnWidth, btnHeight);
    m_exitButton->raise(); // Keep above sibling widgets if overlapping
}

void GameMenu::positionAboutButton() {
    if (!m_aboutButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.30);

    m_aboutButton->setGeometry(x, y, btnWidth, btnHeight);
    m_aboutButton->raise(); // Keep above sibling widgets if overlapping
}

void GameMenu::positionNewButton() {
    if (!m_newButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.35);

    m_newButton->setGeometry(x, y, btnWidth, btnHeight);
    m_newButton->raise(); // Keep above sibling widgets if overlapping
}

void GameMenu::positionLoadButton() {
    if (!m_loadButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.40);

    m_loadButton->setGeometry(x, y, btnWidth, btnHeight);
    m_loadButton->raise(); // Keep above sibling widgets if overlapping
}

void GameMenu::positionSaveButton() {
    if (!m_saveButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.45);

    m_saveButton->setGeometry(x, y, btnWidth, btnHeight);
    m_saveButton->raise(); // Keep above sibling widgets if overlapping
}

void GameMenu::positionHelpButton() {
    if (!m_helpButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.50);

    m_helpButton->setGeometry(x, y, btnWidth, btnHeight);
    m_helpButton->raise(); // Keep above sibling widgets if overlapping
}

void GameMenu::positionOptionsButton() {
    if (!m_optionsButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.55);

    m_optionsButton->setGeometry(x, y, btnWidth, btnHeight);
    m_optionsButton->raise(); // Keep above sibling widgets if overlapping
}

void GameMenu::positionRecordsButton() {
    if (!m_recordsButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.70);

    m_recordsButton->setGeometry(x, y, btnWidth, btnHeight);
    m_recordsButton->raise(); // Keep above sibling widgets if overlapping
}

GameMenu::~GameMenu() {
    qApp->removeEventFilter(this);
    qDebug() << "GameMenu Destructor.";
}
