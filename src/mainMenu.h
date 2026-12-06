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
    void onCreateCharacterClicked();
    void onAssemblePartyClicked();

private:
    void positionContinueButton();
    void positionQuitButton();
    void positionAboutButton();
    void positionNewButton();
    void positionLoadButton();
    void positionSaveButton();
    void positionHelpButton();
    void positionOptionsButton();
    void positionCreateCharacterButton();
    void positionAssemblePartyButton();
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

    QMediaPlayer *m_menuPlayer = nullptr;
    QAudioOutput *m_menuAudioOutput = nullptr;
    bool m_menuAudioPlaying = false;
    void playMenuAudio();
    void stopMenuAudio();

    QLabel *m_titleLabel = nullptr;
    QLabel *m_versionLabel = nullptr;
    QLabel *m_partyPreviewLabel = nullptr;
    QPushButton *m_continueButton = nullptr;
    QPushButton *m_newButton = nullptr;
    QPushButton *m_createCharacterButton = nullptr;
    QPushButton *m_assemblePartyButton = nullptr;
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

signals:
    void logMessageTriggered(const QString &message);

};

#endif // MAINMENU_H
