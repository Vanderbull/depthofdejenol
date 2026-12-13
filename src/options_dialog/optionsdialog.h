#ifndef OPTIONSDIALOG_H
#define OPTIONSDIALOG_H

#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QSlider>
#include <QFont>
#include <QFontDialog>

#include "gameStateManager.h"
#include <QObject>

class QCheckBox;
class QSlider;
class QPushButton;

class OptionsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit OptionsDialog(QWidget *parent = nullptr);
    ~OptionsDialog();

private slots:
    void onOkClicked();
    void onCancelClicked();
    void onDefaultClicked();
    void onNoMusicToggled(bool checked);
    void onSelectProportionalFont();
    void onSelectFixedFont();

public:
    void onBackupClicked();
    void onRestoreClicked();

private:
    void setupUi();
    // Game Settings
    QCheckBox *noPartySoundCheckBox;
    QCheckBox *noMsgDingCheckBox;
    QCheckBox *noHelpSoundCheckBox;
    QCheckBox *noToolbarCheckBox;
    QCheckBox *noAutomapCursorBlinkCheckBox;
    QCheckBox *no3DCheckBox;
    QCheckBox *noStretchBltCheckBox;
    QCheckBox *noLoadAutomapCheckBox;
    QCheckBox *noAutosaveCheckBox;
    QCheckBox *companionsFightCheckBox; // companions join dungeon combat (positive option, default on)
    // Music Settings
    QSlider *musicVolSlider;
    QCheckBox *noMusicCheckBox;
    QSlider *sfxVolSlider;
    QCheckBox *noSoundFxCheckBox;
    QCheckBox *useSoundCanvasMIDICheckBox;
    // Font Settings
    QCheckBox *nonProportionalFontCheckBox;
    QPushButton *propFontButton;
    QPushButton *fixedFontButton;
    QFont currentPropFont;
    QFont currentFixedFont;
    // File Backups
    QLabel *lastBackupLabel;
    QPushButton *backupButton;
    QPushButton *restoreButton;
    // Action Buttons
    QPushButton *okButton;
    QPushButton *cancelButton;
    QPushButton *defaultButton;

};

#endif // OPTIONSDIALOG_H
