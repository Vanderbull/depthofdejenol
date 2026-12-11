#ifndef MAINMENU_H
#define MAINMENU_H

#include <QWidget>
#include <QDialog>
#include <QSettings>
#include <QMediaPlayer>
#include <QAudioOutput>

#include "./src/event/EventManager.h"

class QLabel;
class QPushButton;
class QListWidget;
class theCity;
class DungeonDialog;

class GameMenu : public QWidget {
    Q_OBJECT
public:
    explicit GameMenu(QWidget *parent = nullptr);
    ~GameMenu();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    // App-wide ESC filter: returns to the last window only while the menu is
    // the active window; never swallows the dungeon/city ESC.
    bool eventFilter(QObject *obj, QEvent *ev) override;

private slots:
    void startNewGame();
    void loadGame();
    void saveGame();
    void showRecords();
    void quitGame();
    void onOptionsClicked();
    void onAboutClicked();
    void onHelpClicked();
    void onContinueClicked();
    void enterCity();
    void onEventTriggered(const GameEvent& event);
    void onCharacterCreated(const QString &characterName);

    // Window manager: the city and dungeon are owned by the menu (not parented
    // to each other) and tracked so ESC can return to the last one.
    void onDungeonRequested(bool startInAbyss);
    void onDungeonExitToCity();
    void onDungeonExitToMenu();
    void onDungeonExitToGameOver();
    void onCityExitToMenu();
    void showLastWindow();

private:
    void positionContinueButton();
    void positionQuitButton();
    void positionAboutButton();
    void positionNewButton();
    void positionLoadButton();
    void positionSaveButton();
    void positionHelpButton();
    void positionOptionsButton();
    void positionRecordsButton();

    void setupUI();
    void setupConnections();
    void loadStyleSheet();
    void loadBackgroundImage();
    void refreshContinueState();
    QString partyPreviewText() const;
    void applyScaling(QWidget* widget);
    void scaleFonts();
    void scaleGeometry();

    void playMenuAudio();
    void stopMenuAudio();

    QLabel *m_titleLabel = nullptr;
    QLabel *m_versionLabel = nullptr;
    QLabel *m_partyPreviewLabel = nullptr;
    QPushButton *m_continueButton = nullptr;
    QPushButton *m_newButton = nullptr;
    QPushButton *m_saveButton = nullptr;
    QPushButton *m_loadButton = nullptr;
    QPushButton *m_recordsButton = nullptr;
    QPushButton *m_helpButton = nullptr;
    QPushButton *m_optionsButton = nullptr;
    QPushButton *m_aboutButton = nullptr;
    QPushButton *m_exitButton = nullptr;
    QSettings m_settings;
    QString m_subfolderName;
    QPixmap m_backgroundPixmap;

    // Owned zone windows (decoupled from each other; the menu is the window
    // manager). The dungeon is NOT a child of the city.
    theCity *m_city = nullptr;
    DungeonDialog *m_dungeon = nullptr;
    // Last non-menu window to return to on ESC (null if none).
    QWidget *m_lastWindow = nullptr;
    // True when the dungeon was the most recent zone left to the menu, so
    // ESC-return prefers the dungeon over the city (dungeon->menu->back).
    bool m_dungeonLast = false;
    // True when the menu is showing as a pause from a live game (ESC/exit to
    // menu mid-game): Continue is hidden then; ESC returns to the last window.
    bool m_pausedFromGame = false;
};

#endif // MAINMENU_H
