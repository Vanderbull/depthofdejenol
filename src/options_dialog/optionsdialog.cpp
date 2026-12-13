
#include "optionsdialog.h"
#include "audioManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QCheckBox>
#include <QSlider>
#include <QLabel>
#include <QPushButton>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QString>
#include <QDateTime>
#include <QtGlobal>
#include <QTabWidget>
#include <QScrollArea>
#include <QEvent>
#include <QKeyEvent>
#include <QMessageBox>
#include <QApplication>
#include <QHash>
#include <algorithm>
#include "../input/ActionRegistry.h"

namespace {
// Every Game Settings checkbox persists to the same ini file the rest of the
// game already reads (game_settings.ini), under the [Game] group, keyed by the
// short option name. Loading them back keeps the choices across restarts.
void saveOption(const QString& key, bool checked)
{
    QSettings settings("src/game_settings.ini", QSettings::IniFormat);
    settings.setValue("Game/" + key, checked);
}

void saveMusicVolume(float volume)
{
    QSettings settings("src/game_settings.ini", QSettings::IniFormat);
    settings.setValue("Audio/MusicVolume", qBound(0.0f, volume, 1.0f));
}
} // namespace

// Live keybinding editor: lists every registry action grouped by category with
// its current binding. Click a key to rebind (capture the next key, with
// swap/override/cancel conflict handling); saves to game_settings.ini [Controls/]
// immediately. Reserved actions (e.g. ESC -> main menu) can't be changed.
class KeybindingsEditor : public QWidget
{
public:
    explicit KeybindingsEditor(QWidget* parent = nullptr) : QWidget(parent) { build(); }

protected:
    bool eventFilter(QObject* obj, QEvent* e) override
    {
        if (m_capturing && e->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(e);
            if (ke->key() == Qt::Key_Escape) { cancelCapture(); return true; }
            commitCapture(m_capturingId, ke);
            return true;
        }
        return QWidget::eventFilter(obj, e);
    }

private:
    input::ActionRegistry& reg() { return input::ActionRegistry::instance(); }

    void build()
    {
        reg().load();
        auto* outer = new QVBoxLayout(this);
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        m_rows = new QWidget;
        m_rowsLayout = new QVBoxLayout(m_rows);
        scroll->setWidget(m_rows);
        rebuildRows();
        auto* resetBtn = new QPushButton("Reset to Defaults");
        connect(resetBtn, &QPushButton::clicked, this, [this] {
            reg().resetAll(); reg().save(); rebuildRows(); setStatus("All bindings reset to defaults.");
        });
        outer->addWidget(scroll, 1);
        outer->addWidget(resetBtn);
        m_status = new QLabel("Click a key to rebind it, then press the new key. Esc cancels.");
        m_status->setWordWrap(true);
        outer->addWidget(m_status);
        setFocusPolicy(Qt::StrongFocus);
    }

    void rebuildRows()
    {
        while (m_rowsLayout->count()) {
            QLayoutItem* item = m_rowsLayout->takeAt(0);
            if (QWidget* w = item->widget()) w->deleteLater();
            delete item;
        }
        m_keyButtons.clear();

        QStringList cats;
        for (const auto& d : reg().actions())
            if (!cats.contains(d.category)) cats << d.category;
        auto catRank = [](const QString& c) { return (c == "Movement") ? 0 : (c == "Combat") ? 1 : 2; };
        std::sort(cats.begin(), cats.end(), [&](const QString& a, const QString& b) { return catRank(a) < catRank(b); });

        QFont catFont; catFont.setBold(true);
        for (const QString& cat : cats) {
            auto* h = new QLabel(cat.toUpper()); h->setFont(catFont);
            m_rowsLayout->addWidget(h);
            for (const auto& d : reg().actions()) {
                if (d.category != cat) continue;
                auto* row = new QHBoxLayout;
                row->addWidget(new QLabel(d.label), 1);
                const bool reserved = input::ActionRegistry::isReservedId(d.id);
                auto* btn = new QPushButton(input::ActionRegistry::keyDisplayName(reg().currentKey(d.id)));
                btn->setFocusPolicy(Qt::NoFocus);
                if (reserved) {
                    btn->setToolTip("Reserved — cannot be changed.");
                    btn->setEnabled(false);
                } else {
                    connect(btn, &QPushButton::clicked, this, [this, id = d.id] { startCapture(id); });
                }
                m_keyButtons.insert(d.id, btn);
                row->addWidget(btn);
                m_rowsLayout->addLayout(row);
            }
            m_rowsLayout->addWidget(new QLabel("")); // spacer
        }
    }

    void startCapture(const QString& id)
    {
        m_capturingId = id;
        m_capturing = true;
        if (auto* btn = m_keyButtons.value(id)) btn->setText("Press a key...");
        qApp->installEventFilter(this);
        setStatus("Press the new key (Esc cancels).");
    }

    void cancelCapture()
    {
        m_capturing = false;
        m_capturingId.clear();
        qApp->removeEventFilter(this);
        rebuildRows();
        setStatus("Rebind cancelled.");
    }

    void commitCapture(const QString& id, QKeyEvent* ke)
    {
        m_capturing = false;
        m_capturingId.clear();
        qApp->removeEventFilter(this);

        input::ActionRegistry& r = reg();
        const input::ActionDef* d = r.actionById(id);
        if (!d) { rebuildRows(); return; }
        if (r.isReservedId(id)) { rebuildRows(); setStatus("This binding is reserved and can't be changed."); return; }

        const QKeySequence newKey(ke->key(), ke->modifiers());
        if (newKey.isEmpty()) { rebuildRows(); setStatus("Invalid key."); return; }

        const QKeySequence oldKey = r.currentKey(id);
        const QStringList conflicts = r.usersOfKey(newKey, d->context, id);

        if (conflicts.isEmpty()) {
            r.rebind(id, newKey);
            r.save();
            rebuildRows();
            setStatus(QString("%1 bound to %2.").arg(d->label, r.keyDisplayName(newKey)));
            return;
        }

        QStringList otherLabels;
        for (const QString& cid : conflicts)
            if (const auto* o = r.actionById(cid)) otherLabels << o->label;

        QMessageBox box(this);
        box.setWindowTitle("Key Conflict");
        box.setText(QString("%1 is already bound to:\n%2\n\nChoose how to resolve:")
                        .arg(r.keyDisplayName(newKey), otherLabels.join("\n")));
        auto* swapB = box.addButton("Swap with first", QMessageBox::AcceptRole);
        auto* overrideB = box.addButton("Override (unbind those)", QMessageBox::DestructiveRole);
        auto* cancelB = box.addButton("Cancel", QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == swapB) {
            const QString other = conflicts.first();
            r.clear(id);
            r.rebind(other, oldKey);
            r.rebind(id, newKey);
            r.save();
            rebuildRows(); setStatus("Swapped bindings.");
        } else if (box.clickedButton() == overrideB) {
            for (const QString& c : conflicts) r.clear(c);
            r.rebind(id, newKey);
            r.save();
            rebuildRows(); setStatus("Override applied; conflicting bindings cleared.");
        } else {
            rebuildRows(); setStatus("Rebind cancelled.");
        }
    }

    void setStatus(const QString& s) { if (m_status) m_status->setText(s); }

    QWidget* m_rows = nullptr;
    QVBoxLayout* m_rowsLayout = nullptr;
    QLabel* m_status = nullptr;
    QHash<QString, QPushButton*> m_keyButtons;
    QString m_capturingId;
    bool m_capturing = false;
};

void OptionsDialog::onNoMusicToggled(bool checked)
{
    auto *am = audioManager::instance();
    if (checked) {
        // Mute music only (leave SFX to their own slider/checkbox). The single
        // shared player stops and the menu/city ambience won't restart while muted.
        am->setMusicMuted(true);
        am->stopMusic();
        qDebug() << "Music muted. Sound FX slider remains at current level.";
    } else {
        am->setMusicMuted(false);
        am->playMusic("qrc:/resources/audio/ogg/themesc.ogg");
        qDebug() << "Music restored";
    }
}

/**
 * @brief Copies all files from a source directory to a "backup/YYYY-MM-DD" subfolder within it.
 * * It ignores subdirectories within the source folder and only copies individual files.
 * If a file with the same name already exists in the backup destination, it is overwritten.
 * * @param sourceDirPath The absolute or relative path to the directory to backup.
 * @return true if the operation was completely successful, false if errors occurred.
 */
bool backupFilesToDateSubfolder(const QString& sourceDirPath) {
    QDir sourceDir(sourceDirPath);
    // 1. Validate the source directory
    if (!sourceDir.exists()) {
        qDebug() << "Error: Source directory does not exist:" << sourceDirPath;
        return false;
    }
    // 2. Get the current date formatted as "YYYY-MM-DD"
    QString dateString = QDate::currentDate().toString("yyyy-MM-dd");
    // 3. Define the full destination path: sourceDir/backup/YYYY-MM-DD
    QString backupBaseDirPath = sourceDir.absoluteFilePath("backup");
    QString finalBackupDirPath = backupBaseDirPath + QDir::separator() + dateString;
    QDir finalBackupDir(finalBackupDirPath);
    // 4. Create the full directory path (backup/YYYY-MM-DD)
    // QDir::mkpath will create the entire path structure recursively.
    if (!finalBackupDir.mkpath(".")) {
        qDebug() << "Error: Could not create date-stamped backup directory:" << finalBackupDirPath;
        return false;
    }
    qDebug() << "Destination folder path:" << finalBackupDirPath;
    // 5. Get a list of files from the source directory
    // QDir::Files | QDir::NoDotAndDotDot ensures we only process files and ignore "." and ".."
    QStringList files = sourceDir.entryList(QDir::Files | QDir::NoDotAndDotDot);

    bool allSuccessful = true;
    if (files.isEmpty()) {
        qDebug() << "No files found to backup in:" << sourceDirPath;
    }
    // 6. Iterate through the files and copy them
    for (const QString& fileName : files) {
        QString sourceFilePath = sourceDir.absoluteFilePath(fileName);
        QString destFilePath = finalBackupDir.absoluteFilePath(fileName);

        // Remove existing file in destination before copying to ensure a fresh copy (overwrite)
        if (QFile::exists(destFilePath)) {
            if (!QFile::remove(destFilePath)) {
                qDebug() << "Warning: Could not remove existing file (will not copy):" << destFilePath;
                allSuccessful = false;
                continue;
            }
        }
        // The core copying operation
        if (QFile::copy(sourceFilePath, destFilePath)) {
            qDebug() << "Copied:" << fileName;
        } else {
            qDebug() << "Error copying file:" << fileName;
            allSuccessful = false;
        }
    }
    // 7. Final status message
    if (allSuccessful) {
        qDebug() << "\n✅ File backup operation completed successfully to " << dateString << " folder!";
    } else {
        qDebug() << "\n⚠️ File backup operation completed with some errors.";
    }
    return allSuccessful;
}

OptionsDialog::OptionsDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle("Options");
    setFixedSize(850, 550);
    // Set the default font values
    currentPropFont = QFont("MS Sans Serif", 8);
    currentFixedFont = QFont("Courier New", 9); // Keeping your original Courier default
    setupUi();
    // Connect the buttons to their slots
    connect(okButton, &QPushButton::clicked, this, &OptionsDialog::onOkClicked);
    connect(cancelButton, &QPushButton::clicked, this, &OptionsDialog::onCancelClicked);
    connect(noMusicCheckBox, &QCheckBox::toggled, this, &OptionsDialog::onNoMusicToggled);
    connect(defaultButton, &QPushButton::clicked, this, &OptionsDialog::onDefaultClicked);
    // Connect the new Backup/Restore buttons
    connect(backupButton, &QPushButton::clicked, this, &OptionsDialog::onBackupClicked);
    // --- Connect Game Settings Checkboxes ---
    // Each checkbox persists its state to game_settings.ini and restores it on
    // open, so the choice actually survives a restart.
    auto wireOption = [](QCheckBox* box, const QString& key) {
        QSettings settings("src/game_settings.ini", QSettings::IniFormat);
        box->setChecked(settings.value("Game/" + key, false).toBool());
        QObject::connect(box, &QCheckBox::toggled, box, [key](bool checked) {
            saveOption(key, checked);
        });
    };

    wireOption(noPartySoundCheckBox, "NoPartySound");
    wireOption(noMsgDingCheckBox, "NoMsgDing");
    wireOption(noHelpSoundCheckBox, "NoHelpSound");
    wireOption(noToolbarCheckBox, "NoToolbar");
    wireOption(noAutomapCursorBlinkCheckBox, "NoAutomapCursorBlink");
    wireOption(no3DCheckBox, "No3D");
    wireOption(noStretchBltCheckBox, "NoStretchBlt");
    wireOption(noLoadAutomapCheckBox, "NoLoadAutomap");
    wireOption(noAutosaveCheckBox, "NoAutosave");

    // Companions fight in dungeon combat (positive option, default on).
    {
        QSettings settings("src/game_settings.ini", QSettings::IniFormat);
        companionsFightCheckBox->setChecked(settings.value("Game/companionsFight", true).toBool());
        QObject::connect(companionsFightCheckBox, &QCheckBox::toggled, companionsFightCheckBox,
            [](bool checked) { saveOption("companionsFight", checked); });
    }

    // --- Connect Audio Settings Checkboxes ---
    // Note: noMusicCheckBox is already connected to onNoMusicToggled in your original code

    connect(noSoundFxCheckBox, &QCheckBox::toggled, this, [](bool checked) {
        audioManager::instance()->setSfxVolume(checked ? 0.0f : 0.75f);
    });
    connect(restoreButton, &QPushButton::clicked, this, &OptionsDialog::onRestoreClicked);
}

void OptionsDialog::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    QTabWidget *tabs = new QTabWidget(this);

    // Game Settings Group
    QGroupBox *gameSettingsBox = new QGroupBox("Game Settings");
    QGridLayout *gameSettingsLayout = new QGridLayout(gameSettingsBox);
    noPartySoundCheckBox = new QCheckBox("No Party Sound");
    noMsgDingCheckBox = new QCheckBox("No Msg. Ding");
    noHelpSoundCheckBox = new QCheckBox("No HELP Sound");
    noToolbarCheckBox = new QCheckBox("No Toolbar");
    noAutomapCursorBlinkCheckBox = new QCheckBox("No Automap Cursor Blink");
    no3DCheckBox = new QCheckBox("No 3-D");
    noStretchBltCheckBox = new QCheckBox("No StretchBlt");
    noLoadAutomapCheckBox = new QCheckBox("No Load Automap");
    noAutosaveCheckBox = new QCheckBox("No Autosave");
    companionsFightCheckBox = new QCheckBox("Companions Fight in Dungeon");

    gameSettingsLayout->addWidget(noPartySoundCheckBox, 0, 0);
    gameSettingsLayout->addWidget(no3DCheckBox, 0, 1);
    gameSettingsLayout->addWidget(noMsgDingCheckBox, 1, 0);
    gameSettingsLayout->addWidget(noStretchBltCheckBox, 1, 1);
    gameSettingsLayout->addWidget(noHelpSoundCheckBox, 2, 0);
    gameSettingsLayout->addWidget(noLoadAutomapCheckBox, 2, 1);
    gameSettingsLayout->addWidget(noToolbarCheckBox, 3, 0);
    gameSettingsLayout->addWidget(noAutosaveCheckBox, 3, 1);
    gameSettingsLayout->addWidget(noAutomapCursorBlinkCheckBox, 4, 0);
    gameSettingsLayout->addWidget(companionsFightCheckBox, 5, 0);

    // Font Settings Group
    QGroupBox *fontSettingsBox = new QGroupBox("Font Settings");
    QVBoxLayout *fontSettingsLayout = new QVBoxLayout(fontSettingsBox);

    fontSettingsLayout->addWidget(new QLabel("Proportional Font"));

    // Create the button and set its text to the default font name
    propFontButton = new QPushButton(currentPropFont.family() + " (" + QString::number(currentPropFont.pointSize()) + ")");
    fontSettingsLayout->addWidget(propFontButton);

    fontSettingsLayout->addWidget(new QLabel("Non-Proportional Font"));
    fixedFontButton = new QPushButton(currentFixedFont.family() + " (" + QString::number(currentFixedFont.pointSize()) + ")");
    fontSettingsLayout->addWidget(fixedFontButton);

    defaultButton = new QPushButton("Default");
    fontSettingsLayout->addWidget(defaultButton, 0, Qt::AlignCenter);

    // Connect font buttons
    connect(propFontButton, &QPushButton::clicked, this, &OptionsDialog::onSelectProportionalFont);
    connect(fixedFontButton, &QPushButton::clicked, this, &OptionsDialog::onSelectFixedFont);

    // --- Combined Audio Settings Group ---
    QGroupBox *audioBox = new QGroupBox("Music & Sound Settings");
    QVBoxLayout *audioLayout = new QVBoxLayout(audioBox);
    // 1. Music Volume Section
    audioLayout->addWidget(new QLabel("Music Vol."));
    musicVolSlider = new QSlider(Qt::Horizontal);
    musicVolSlider->setRange(0, 100);

    QSettings settings("src/game_settings.ini", QSettings::IniFormat);
    const float currentMusicVol = audioManager::instance()->getMusicVolume();
    const float initialMusicVol = qBound(0.0f, settings.value("Audio/MusicVolume", currentMusicVol).toFloat(), 1.0f);
    audioManager::instance()->setMusicVolume(initialMusicVol);
    musicVolSlider->setValue(qRound(initialMusicVol * 100.0f));

    connect(musicVolSlider, &QSlider::valueChanged, this, [](int value) {
        const float vol = static_cast<float>(value) / 100.0f;
        audioManager::instance()->setMusicVolume(vol);
        saveMusicVolume(vol);
    });

    connect(audioManager::instance(), &audioManager::musicVolumeChanged, this, [this](float vol) {
        if (!musicVolSlider) return;
        const int targetPercent = qRound(qBound(0.0f, vol, 1.0f) * 100.0f);
        if (musicVolSlider->value() != targetPercent) {
            const QSignalBlocker blocker(musicVolSlider);
            musicVolSlider->setValue(targetPercent);
        }
    });

    noMusicCheckBox = new QCheckBox("No Music");
    connect(noMusicCheckBox, &QCheckBox::toggled, this, &OptionsDialog::onNoMusicToggled);

    QHBoxLayout *musicRow = new QHBoxLayout;
    musicRow->addWidget(musicVolSlider);
    musicRow->addWidget(noMusicCheckBox);
    audioLayout->addLayout(musicRow);
    // 2. SFX Volume Section (Now inside the same group)
    audioLayout->addWidget(new QLabel("Sfx Vol."));
    sfxVolSlider = new QSlider(Qt::Horizontal);
    sfxVolSlider->setRange(0, 100);
    sfxVolSlider->setValue(static_cast<int>(audioManager::instance()->getSfxVolume() * 100.0f));

    connect(sfxVolSlider, &QSlider::valueChanged, this, [](int value) {
        float vol = static_cast<float>(value) / 100.0f;
        audioManager::instance()->setSfxVolume(vol);
    });

    noSoundFxCheckBox = new QCheckBox("No Sound FX");
    // Sync the checkbox with the SFX volume: checked == muted (volume 0).
    {
        const QSignalBlocker blocker(noSoundFxCheckBox);
        noSoundFxCheckBox->setChecked(audioManager::instance()->getSfxVolume() <= 0.0f);
    }
    QHBoxLayout *sfxRow = new QHBoxLayout;
    sfxRow->addWidget(sfxVolSlider);
    sfxRow->addWidget(noSoundFxCheckBox);
    audioLayout->addLayout(sfxRow);

    // File Backups Group
    QGroupBox *fileBackupsBox = new QGroupBox("File Backups");
    QVBoxLayout *fileBackupsLayout = new QVBoxLayout(fileBackupsBox);
    lastBackupLabel = new QLabel(""); // Placeholder date
    backupButton = new QPushButton("Backup");
    restoreButton = new QPushButton("Restore");
    fileBackupsLayout->addWidget(lastBackupLabel, 0, Qt::AlignCenter);
    fileBackupsLayout->addWidget(backupButton);
    fileBackupsLayout->addWidget(restoreButton);

    // --- Tabs ---
    QWidget *gameTab = new QWidget;
    auto *gameLayout = new QVBoxLayout(gameTab);
    gameLayout->addWidget(gameSettingsBox);
    gameLayout->addWidget(fontSettingsBox);
    tabs->addTab(gameTab, "Game");

    tabs->addTab(audioBox, "Audio");
    tabs->addTab(fileBackupsBox, "Backups");

    // Keybindings tab (live rebinding, single source of truth)
    QWidget *kbTab = new QWidget;
    auto *kbLayout = new QVBoxLayout(kbTab);
    auto *kbEditor = new KeybindingsEditor(kbTab);
    kbLayout->addWidget(kbEditor, 1);
    tabs->addTab(kbTab, "Keybindings");

    mainLayout->addWidget(tabs, 1);

    // OK and Cancel Buttons
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    okButton = new QPushButton("OK");
    cancelButton = new QPushButton("Cancel");
    buttonLayout->addStretch();
    buttonLayout->addWidget(okButton);
    buttonLayout->addWidget(cancelButton);
    mainLayout->addLayout(buttonLayout);
}

void OptionsDialog::onOkClicked() {
    accept();
}

void OptionsDialog::onCancelClicked() {
    reject();
}

void OptionsDialog::onDefaultClicked() {
    // 1. Reset the font variables to the requested defaults
    currentPropFont = QFont("MS Sans Serif", 8);
    currentFixedFont = QFont("Courier New", 9);

    // 2. Update the button labels to reflect the reset
    propFontButton->setText(currentPropFont.family() + " (" + QString::number(currentPropFont.pointSize()) + ")");
    fixedFontButton->setText(currentFixedFont.family() + " (" + QString::number(currentFixedFont.pointSize()) + ")");

    // 3. (Optional) Apply the default font to the application immediately
    // QGuiApplication::setFont(currentPropFont);

    qDebug() << "Fonts reset to default: MS Sans Serif and Courier New";
}

/**
 * @brief Restores files from the "backup/YYYY-MM-DD" subfolder back to the source directory.
 */
bool restoreFilesFromDateSubfolder(const QString& sourceDirPath) {
    QString dateString = QDate::currentDate().toString("yyyy-MM-dd");
    QString backupPath = sourceDirPath + "/backup/" + dateString;
    QDir backupDir(backupPath);

    if (!backupDir.exists()) {
        qDebug() << "Error: No backup found for today at" << backupPath;
        return false;
    }

    QStringList files = backupDir.entryList(QDir::Files | QDir::NoDotAndDotDot);
    bool allSuccessful = true;

    for (const QString& fileName : files) {
        QString src = backupDir.absoluteFilePath(fileName);
        QString dest = QDir(sourceDirPath).absoluteFilePath(fileName);

        if (QFile::exists(dest)) QFile::remove(dest);
        if (QFile::copy(src, dest)) {
            qDebug() << "Restored:" << fileName;
        } else {
            allSuccessful = false;
        }
    }
    return allSuccessful;
}

// --- New Slot Implementations ---

void OptionsDialog::onBackupClicked() {
    qDebug() << "--- Starting Backup ---";
    if (backupFilesToDateSubfolder(".")) {
        lastBackupLabel->setText("Last Backup: " + QDate::currentDate().toString("yyyy-MM-dd"));
    }
}

void OptionsDialog::onRestoreClicked() {
    qDebug() << "--- Starting Restore ---";
    if (restoreFilesFromDateSubfolder(".")) {
        lastBackupLabel->setText("Last Backup: " + QDate::currentDate().toString("yyyy-MM-dd"));
        qDebug() << "Restore complete.";
    }
}

void OptionsDialog::onSelectProportionalFont() {
    bool ok;
    QFont font = QFontDialog::getFont(&ok, currentPropFont, this, "Select Proportional Font");
    if (ok) {
        currentPropFont = font;
        propFontButton->setText(font.family() + " (" + QString::number(font.pointSize()) + ")");

        // Push to Global Manager
        gameStateManager::instance()->setProportionalFont(font);
        qDebug() << "Proportional font updated to:" << font.family();
    }
}

void OptionsDialog::onSelectFixedFont() {
    QFontDialog dialog(currentFixedFont, this);
    dialog.setWindowTitle("Select Fixed-Width Font");

    if (dialog.exec() == QDialog::Accepted) {
        QFont font = dialog.selectedFont();
        currentFixedFont = font;
        fixedFontButton->setText(font.family() + " (" + QString::number(font.pointSize()) + ")");

        // Push to Global Manager
        gameStateManager::instance()->setFixedFont(font);
        qDebug() << "Fixed font updated to:" << font.family();
    }
}

OptionsDialog::~OptionsDialog() {}
