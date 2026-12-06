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
#include "src/message_window/MessageWindow.h"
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
    // Menu audio player (mirrors theCity's QMediaPlayer setup)
    m_menuPlayer = new QMediaPlayer(this);
    m_menuAudioOutput = new QAudioOutput(this);
    m_menuPlayer->setAudioOutput(m_menuAudioOutput);
    if (m_menuAudioOutput) {
    m_menuAudioOutput->setVolume(audioManager::instance()->getMusicVolume());
    }

    connect(audioManager::instance(), &audioManager::musicVolumeChanged, this, [this](float vol) {
    if (m_menuAudioOutput) {
        m_menuAudioOutput->setVolume(vol);
    }
    });
    //m_menuAudioOutput->setVolume(0.3);
    playMenuAudio();
    scaleGeometry();
    EventManager::instance()->update("GAME_START");
    emit logMessageTriggered("GameMenu has successfully initialized.");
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

    m_createCharacterButton = new QPushButton(tr("Create Character"), this);
    m_createCharacterButton->setObjectName("createCharacterButton");
    m_createCharacterButton->setMinimumHeight(45);
    m_createCharacterButton->setFont(font);

    m_assemblePartyButton = new QPushButton(tr("Assemble Party"), this);
    m_assemblePartyButton->setObjectName("assemblePartyButton");
    m_assemblePartyButton->setMinimumHeight(45);
    m_assemblePartyButton->setFont(font);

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
    connect(m_createCharacterButton, &QPushButton::clicked, this, &GameMenu::onCreateCharacterClicked);
    connect(m_assemblePartyButton, &QPushButton::clicked, this, &GameMenu::onAssemblePartyClicked);
    connect(m_saveButton, &QPushButton::clicked, this, &GameMenu::saveGame);
    connect(m_loadButton, &QPushButton::clicked, this, &GameMenu::loadGame);
    connect(m_helpButton, &QPushButton::clicked, this, &GameMenu::onHelpClicked);
    connect(m_recordsButton, &QPushButton::clicked, this, &GameMenu::showRecords);
    connect(m_optionsButton, &QPushButton::clicked, this, &GameMenu::onOptionsClicked);
    connect(m_aboutButton, &QPushButton::clicked, this, &GameMenu::onAboutClicked);
    connect(m_exitButton, &QPushButton::clicked, this, &GameMenu::quitGame);

    // Engine Signals
    connect(EventManager::instance(), &EventManager::eventTriggered, this, &GameMenu::onEventTriggered);

    // Logging Window Setup
    MessagesWindow *loggerWindow = new MessagesWindow();
    connect(this, &GameMenu::logMessageTriggered, loggerWindow, &MessagesWindow::logMessage);
    loggerWindow->show();
}

void GameMenu::loadStyleSheet() {
    QString qssPath = QFileInfo(__FILE__).absolutePath() + "/qss/MainMenu.qss";
    QFile styleFile(qssPath);
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        setStyleSheet(QTextStream(&styleFile).readAll());
    } else {
        qDebug() << "Style file not found at:" << qssPath;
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
    positionCreateCharacterButton();
    positionAssemblePartyButton();
    positionRecordsButton();
}

void GameMenu::refreshContinueState() {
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
            emit logMessageTriggered(tr("Autosave loaded."));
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
    theCity *cityDialog = new theCity(this);
    cityDialog->setAttribute(Qt::WA_DeleteOnClose);
    hide();

    connect(cityDialog, &QDialog::finished, this, [this](int){
        this->refreshContinueState();
        this->show();
    });
    cityDialog->show();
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
            emit logMessageTriggered(tr("Game loaded successfully."));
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
        QMessageBox::information(this, tr("Save Game"),
            tr("Game saved as '%1'.").arg(name));
    } else {
        QMessageBox::critical(this, tr("Save Error"),
            tr("Failed to save the game."));
    }
}

void GameMenu::onCharacterCreated(const QString &characterName) {
    // CreateCharacterDialog already saved the character to data/characters/
    // and added it to the party. Just enter the city.
    emit logMessageTriggered(QString("Character %1 created.").arg(characterName));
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

    // Start with an empty party.
    gameStateManager::instance()->getPartyMembers().clear();

    // A new game requires at least one character. Open the character creation
    // dialog — if the user cancels, no game is started.
    auto *dialog = new CreateCharacterDialog(loadRaceData(), loadGuildData(), this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &CreateCharacterDialog::characterCreated, this, [this](const QString &name) {
        emit logMessageTriggered(QString("Character %1 created.").arg(name));
        // Write the initial game state so Continue works.
        gameStateManager::instance()->saveFullGameState("autosave");
        gameStateManager::instance()->startAutosave(10000);
        enterCity();
    });
    dialog->show();
}

void GameMenu::onCreateCharacterClicked() {
    auto *dialog = new CreateCharacterDialog(loadRaceData(), loadGuildData(), this);
    connect(dialog, &CreateCharacterDialog::characterCreated, this, &GameMenu::onCharacterCreated);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void GameMenu::onAssemblePartyClicked() {
    auto *dialog = new AssemblePartyDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->exec();
}

void GameMenu::onEventTriggered(const GameEvent& event) {
    qDebug() << "Triggered event:" << event.id << event.description;
}

void GameMenu::playMenuAudio() {
    if (!m_menuPlayer) return;
    const QString menuTrack = "qrc:/resources/audio/ogg/themesc.ogg";
    if (m_menuPlayer->source().isEmpty()) {
        m_menuPlayer->setSource(QUrl(menuTrack));
    }
    m_menuPlayer->setLoops(QMediaPlayer::Infinite);
    if (m_menuAudioOutput) {
        m_menuAudioOutput->setVolume(audioManager::instance()->getMusicVolume());
    }
    m_menuPlayer->play();
    m_menuAudioPlaying = true;
}

void GameMenu::stopMenuAudio() {
    m_menuAudioPlaying = false;
    if (!m_menuPlayer) return;
    m_menuPlayer->stop();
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

void GameMenu::positionCreateCharacterButton() {
    if (!m_createCharacterButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.60);

    m_createCharacterButton->setGeometry(x, y, btnWidth, btnHeight);
    m_createCharacterButton->raise(); // Keep above sibling widgets if overlapping
}

void GameMenu::positionAssemblePartyButton() {
    if (!m_assemblePartyButton) return;

    const int btnWidth = 260;
    const int btnHeight = 50;

    // Example: centered horizontally, 62% down the window
    const int x = (width() - btnWidth) / 4;
    const int y = static_cast<int>(height() * 0.65);

    m_assemblePartyButton->setGeometry(x, y, btnWidth, btnHeight);
    m_assemblePartyButton->raise(); // Keep above sibling widgets if overlapping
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
    qDebug() << "GameMenu Destructor.";
}
