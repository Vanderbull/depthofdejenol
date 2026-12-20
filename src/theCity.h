#ifndef theCity_H
#define theCity_H

#include "src/inventory_dialog/inventorydialog.h"
#include <QDialog>
#include <QToolButton>
#include <QLabel>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QListWidget>
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QMediaPlayer>
#include <QAudioOutput>
#include "src/core/ResolutionScaler.h"
#include "src/library_dialog/GuildLibraryDialog.h"

class TempleDialog;
class QCloseEvent;

class theCity : public QDialog
{
    Q_OBJECT

public:
    explicit theCity(QWidget *parent = nullptr);
    ~theCity();

    void processLocation(GameConstants::CityLocation location);
    void applyScaling(QWidget* widget);
    void scaleFonts();
    void scaleGeometry();

    // Re-show this window as the active top-level window (used when the main
    // menu returns here after a dungeon trip or ESC navigation). Keeps the
    // window alive between trips instead of accepting/closing it.
    void showFromOverlay();

signals:
    // The GameMenu owns the dungeon window (decoupled from the city); the
    // city only announces that the player wants to enter it.
    void dungeonRequested(bool startInAbyss);
    // The player asked to leave the city for the main menu (exit button,
    // ESC, or window close). The window stays alive and hidden so the menu
    // can return to it as the last window.
    void exitToMenu();

private slots:
    void handleLocationClick();
    // Existing Action Slots
    
    void on_generalStoreButton_clicked();
    void on_morgueButton_clicked();
    void on_guildsButton_clicked();
    void on_dungeonButton_clicked();
    void on_confinementButton_clicked();
    void on_seerButton_clicked();
    void on_templeButton_clicked();
    void on_bankButton_clicked();
    void on_tavernButton_clicked();
    void on_libraryButton_clicked();
    void on_questBoardButton_clicked();
    void on_questChainButton_clicked();
    void on_bestiaryButton_clicked();
    void on_journalButton_clicked();
    void on_npcButton_clicked();
    void on_exitButton_clicked();
    void on_abyssButton_clicked();   // 6.3c: enter the Abyss (when the Prince is dead)

    // Multiplayer Slots
    void sendChatMessage();
    void handlePlayerJoined(QString name);
    void handlePlayerLeft(QString name);
    void handleChatReceived(QString from, QString message);

private:
    void playCityAudio();
    void stopCityAudio();
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    // Scaling members
    float m_scaleFactor;
    void setupScaleFactor();
    void applyScaling();
    void applyScalingToWidget(QWidget* widget);
    void scaleFont(QFont& font);
    void scaleLayout(QLayout* layout);
    // UI Elements - Header & Grid
    QLabel *titleLabel;
    QToolButton *generalStoreButton;
    QToolButton *morgueButton;
    QToolButton *guildsButton;
    QToolButton *dungeonButton;
    QToolButton *confinementButton;
    QToolButton *seerButton;
    QToolButton *templeButton;
    QToolButton *bankButton;
    QToolButton *tavernButton;
    QToolButton *libraryButton;
    QToolButton *questBoardButton;
    QToolButton *questChainButton;
    QToolButton *characterSheetButton;
    QToolButton *bestiaryButton;
    QToolButton *encyclopediaButton; // Persistent Guild Encyclopedia (Section 4)
    QToolButton *journalButton;
    QToolButton *npcButton;
    QToolButton *exitButton;
    QToolButton *abyssButton = nullptr;   // 6.3c: re-enter the Abyss (post-Prince)
    

    // UI Elements - Multiplayer
    QListWidget *playerList;
    QTextEdit *chatDisplay;
    QLineEdit *chatInput;
    QPushButton *sendButton;

    // Helper Functions
    void setupUi();
    void setupStyling();
    void loadButtonIcons();
    void setupMultiplayerConnections();

    // Standalone
    bool isOfflineMode = false;
    void startOfflineMode();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
};

#endif // theCity_H