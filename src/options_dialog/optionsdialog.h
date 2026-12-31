#ifndef OPTIONSDIALOG_H
#define OPTIONSDIALOG_H

#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QSlider>
#include <QFont>
#include <QComboBox>
#include <QLineEdit>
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
    QComboBox *propFontCombo;
    QLineEdit *propFontFilter;
    int propFontPointSize = 8;
    QComboBox *fixedFontCombo;
    QLineEdit *fixedFontFilter;
    int fixedFontPointSize = 9;
    QFont currentPropFont;
    QFont currentFixedFont;
    void populatePropFontCombo(const QString& filter = QString());
    void onPropFontSelected(int index);
    void populateFixedFontCombo(const QString& filter = QString());
    void onFixedFontSelected(int index);
    // Action Buttons
    QPushButton *okButton;
    QPushButton *cancelButton;
    QPushButton *defaultButton;

};

#endif // OPTIONSDIALOG_H
