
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

// The audio tab sliders are plain QSliders; give them a white track/handle so
// they read clearly on the dialog background. Scoped to the two volume sliders.
void styleAudioSliderWhite(QSlider* slider)
{
    if (!slider) return;
    slider->setStyleSheet(
        "QSlider::groove:horizontal {"
        "  background: #ffffff;"
        "  border: 1px solid #555555;"
        "  height: 8px;"
        "  border-radius: 4px;"
        "}"
        "QSlider::sub-page:horizontal {"
        "  background: #ffffff;"
        "  border-radius: 4px;"
        "}"
        "QSlider::handle:horizontal {"
        "  background: #ffffff;"
        "  border: 1px solid #555555;"
        "  width: 16px;"
        "  height: 16px;"
        "  margin: -4px 0;"
        "  border-radius: 8px;"
        "}");
}
} // namespace

// Modal key-capture dialog: guarantees the next key is delivered to the
// capture target instead of being swallowed by the options dialog/scroll area.
class KeyCaptureDialog : public QDialog
{
public:
    explicit KeyCaptureDialog(QWidget* parent) : QDialog(parent)
    {
        setWindowTitle("Rebind Key");
        setModal(true);
        setFocusPolicy(Qt::StrongFocus);
        auto* layout = new QVBoxLayout(this);
        auto* label = new QLabel("Press the new key (Esc cancels).");
        label->setWordWrap(true);
        layout->addWidget(label);
        setFocus();
    }

    void setCaptured(QKeySequence key) { m_key = key; }

    QKeySequence capturedKey() const { return m_key; }

protected:
    void keyPressEvent(QKeyEvent* e) override
    {
        if (e->key() == Qt::Key_Escape) { reject(); return; }
        const QKeySequence seq(e->key(), e->modifiers());
        if (seq.isEmpty()) return;
        m_key = seq;
        accept();
    }

private:
    QKeySequence m_key;
};

// Live keybinding editor: lists every registry action grouped by category with
// its current binding. Click a key to rebind (capture the next key, with
// swap/override/cancel conflict handling); saves to game_settings.ini [Controls/]
// immediately. Reserved actions (e.g. ESC -> main menu) can't be changed.
class KeybindingsEditor : public QWidget
{
public:
    explicit KeybindingsEditor(QWidget* parent = nullptr) : QWidget(parent) { build(); }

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
        auto* btn = m_keyButtons.value(id);
        if (!btn) return;
        btn->setText("Press a key...");
        btn->setEnabled(false);

        KeyCaptureDialog dlg(this);
        if (dlg.exec() != QDialog::Accepted) {
            btn->setText(input::ActionRegistry::keyDisplayName(reg().currentKey(id)));
            btn->setEnabled(true);
            setStatus("Rebind cancelled.");
            return;
        }
        const QKeySequence key = dlg.capturedKey();
        QKeyEvent ke(QEvent::KeyPress, key[0].key(), key[0].keyboardModifiers());
        commitCapture(id, &ke);
    }

    void cancelCapture()
    {
        rebuildRows();
        setStatus("Rebind cancelled.");
    }

    void commitCapture(const QString& id, QKeyEvent* ke)
    {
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



OptionsDialog::OptionsDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle("Options");
    setFixedSize(850, 550);
    // Set the default font values
    currentPropFont = QFont("Arial", 8);
    currentFixedFont = QFont("Courier New", 9); // Keeping your original Courier default
    setupUi();
    // Connect the buttons to their slots
    connect(okButton, &QPushButton::clicked, this, &OptionsDialog::onOkClicked);
    connect(cancelButton, &QPushButton::clicked, this, &OptionsDialog::onCancelClicked);
    connect(noMusicCheckBox, &QCheckBox::toggled, this, &OptionsDialog::onNoMusicToggled);
    connect(defaultButton, &QPushButton::clicked, this, &OptionsDialog::onDefaultClicked);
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
}

static void styleWhiteCheckBox(QCheckBox* box)
{
    if (!box) return;
    box->setStyleSheet(
        "QCheckBox { color: #ffffff; }"
        "QCheckBox::indicator {"
        "  width: 16px; height: 16px;"
        "  background: #ffffff;"
        "  border: 1px solid #555555;"
        "  border-radius: 2px;"
        "}"
        "QCheckBox::indicator:checked { background: #ffffff; }");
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

    // Custom font picker: dropdown of bundled resources/fonts/Arial styles
    // with a search filter. No system/QFontDialog dependency.
    propFontFilter = new QLineEdit;
    propFontFilter->setPlaceholderText("Search fonts...");
    propFontFilter->setClearButtonEnabled(true);
    fontSettingsLayout->addWidget(propFontFilter);

    propFontCombo = new QComboBox;
    fontSettingsLayout->addWidget(propFontCombo);
    populatePropFontCombo();

    connect(propFontFilter, &QLineEdit::textChanged, this, [this](const QString& text) {
        populatePropFontCombo(text);
    });
    connect(propFontCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &OptionsDialog::onPropFontSelected);

    fontSettingsLayout->addWidget(new QLabel("Non-Proportional Font"));

    // Fixed-width font picker: bundled resources/fonts/Courier styles + search.
    fixedFontFilter = new QLineEdit;
    fixedFontFilter->setPlaceholderText("Search fonts...");
    fixedFontFilter->setClearButtonEnabled(true);
    fontSettingsLayout->addWidget(fixedFontFilter);

    fixedFontCombo = new QComboBox;
    fontSettingsLayout->addWidget(fixedFontCombo);
    populateFixedFontCombo();

    connect(fixedFontFilter, &QLineEdit::textChanged, this, [this](const QString& text) {
        populateFixedFontCombo(text);
    });
    connect(fixedFontCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &OptionsDialog::onFixedFontSelected);

    defaultButton = new QPushButton("Default");
    fontSettingsLayout->addWidget(defaultButton, 0, Qt::AlignCenter);

    // Connect font widgets
    // (Proportional/fixed filters and combos are wired in their setup blocks.)
    QGroupBox *audioBox = new QGroupBox("Music & Sound Settings");
    QVBoxLayout *audioLayout = new QVBoxLayout(audioBox);
    // 1. Music Volume Section
    audioLayout->addWidget(new QLabel("Music Vol."));
    musicVolSlider = new QSlider(Qt::Horizontal);
    musicVolSlider->setRange(0, 100);
    styleAudioSliderWhite(musicVolSlider);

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
    styleAudioSliderWhite(sfxVolSlider);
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

    // --- Tabs ---
    QWidget *gameTab = new QWidget;
    auto *gameLayout = new QVBoxLayout(gameTab);
    gameLayout->addWidget(gameSettingsBox);
    gameLayout->addWidget(fontSettingsBox);
    tabs->addTab(gameTab, "Game");

    tabs->addTab(audioBox, "Audio");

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

    for (QCheckBox* box : findChildren<QCheckBox*>())
        styleWhiteCheckBox(box);
}

void OptionsDialog::onOkClicked() {
    accept();
}

void OptionsDialog::onCancelClicked() {
    reject();
}

void OptionsDialog::onDefaultClicked() {
    // 1. Reset the font variables to the requested defaults
    currentPropFont = QFont("Arial", 8);
    currentFixedFont = QFont("Courier", 9);
    propFontPointSize = 8;
    fixedFontPointSize = 9;

    // 2. Refresh both font dropdowns to the default styles
    populatePropFontCombo();
    populateFixedFontCombo();

    // 3. (Optional) Apply the default font to the application immediately
    // QGuiApplication::setFont(currentPropFont);

    qDebug() << "Fonts reset to default: Arial and Courier";
}

void OptionsDialog::populatePropFontCombo(const QString& filter)
{
    if (!propFontCombo) return;

    struct Style {
        const char* label;
        QFont::Weight weight;
        bool italic;
    };
    static const Style styles[] = {
        {"Arial Regular", QFont::Normal, false},
        {"Arial Bold", QFont::Bold, false},
        {"Arial Italic", QFont::Normal, true},
        {"Arial Bold Italic", QFont::Bold, true},
    };

    int current = 0;
    if (currentPropFont.weight() == QFont::Bold && currentPropFont.italic()) current = 3;
    else if (currentPropFont.weight() == QFont::Bold) current = 1;
    else if (currentPropFont.italic()) current = 2;
    else current = 0;

    propFontCombo->clear();
    int selected = -1;
    const QString needle = filter.trimmed();
    for (int i = 0; i < 4; ++i) {
        const QString label = styles[i].label;
        if (needle.isEmpty() || label.contains(needle, Qt::CaseInsensitive)) {
            propFontCombo->addItem(label, i);
            if (i == current) selected = propFontCombo->count() - 1;
        }
    }
    if (selected < 0 && propFontCombo->count() > 0) selected = 0;
    propFontCombo->setCurrentIndex(selected);
}

void OptionsDialog::onPropFontSelected(int index)
{
    if (index < 0) return;
    static const QFont::Weight weights[] = {QFont::Normal, QFont::Bold, QFont::Normal, QFont::Bold};
    static const bool italics[] = {false, false, true, true};
    currentPropFont = QFont("Arial", propFontPointSize, weights[index], italics[index]);
    gameStateManager::instance()->setProportionalFont(currentPropFont);
    qDebug() << "Proportional font updated to:" << currentPropFont.family()
             << currentPropFont.pointSize() << currentPropFont.weight()
             << currentPropFont.italic();
}

void OptionsDialog::populateFixedFontCombo(const QString& filter)
{
    if (!fixedFontCombo) return;

    struct Style {
        const char* label;
        QFont::Weight weight;
        bool italic;
    };
    static const Style styles[] = {
        {"Courier Regular", QFont::Normal, false},
        {"Courier Bold", QFont::Bold, false},
        {"Courier Italic", QFont::Normal, true},
        {"Courier Bold Italic", QFont::Bold, true},
    };

    int current = 0;
    if (currentFixedFont.weight() == QFont::Bold && currentFixedFont.italic()) current = 3;
    else if (currentFixedFont.weight() == QFont::Bold) current = 1;
    else if (currentFixedFont.italic()) current = 2;
    else current = 0;

    fixedFontCombo->clear();
    int selected = -1;
    const QString needle = filter.trimmed();
    for (int i = 0; i < 4; ++i) {
        const QString label = styles[i].label;
        if (needle.isEmpty() || label.contains(needle, Qt::CaseInsensitive)) {
            fixedFontCombo->addItem(label, i);
            if (i == current) selected = fixedFontCombo->count() - 1;
        }
    }
    if (selected < 0 && fixedFontCombo->count() > 0) selected = 0;
    fixedFontCombo->setCurrentIndex(selected);
}

void OptionsDialog::onFixedFontSelected(int index)
{
    if (index < 0) return;
    static const QFont::Weight weights[] = {QFont::Normal, QFont::Bold, QFont::Normal, QFont::Bold};
    static const bool italics[] = {false, false, true, true};
    currentFixedFont = QFont("Courier", fixedFontPointSize, weights[index], italics[index]);
    gameStateManager::instance()->setFixedFont(currentFixedFont);
    qDebug() << "Fixed font updated to:" << currentFixedFont.family()
             << currentFixedFont.pointSize() << currentFixedFont.weight()
             << currentFixedFont.italic();
}

OptionsDialog::~OptionsDialog() {}
