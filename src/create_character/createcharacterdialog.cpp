
#include "createcharacterdialog.h"
#include "src/race_data/RaceData.h"
#include "../core/gameStateManager.h"
#include <QScreen>
#include <QGuiApplication>
#include <QMessageBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <QListWidget>
#include <QToolTip>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QSpinBox>
#include <QScrollBar>
#include <QBrush>
#include <QColor>
#include <QVariant>
#include <QDir>
#include <QCoreApplication>
#include <QFileInfo>
// Global constant for the property key used in the SpinBoxes
const static char* PROPERTY_PREVIOUS_VALUE = "previousValue";
// Helper function to update alignment
void CreateCharacterDialog::updateAlignmentOptions(const RaceStats& race) 
{
    // RAII approach to blocking signals: automatically unblocks when 'blocker' goes out of scope
    QSignalBlocker blocker(this->alignmentBox);    
    this->alignmentBox->clear();
    const QStringList allAlignments = GameConstants::ALIGNMENT_NAMES;
    //const QStringList allAlignments = gameStateManager::alignmentNames();
    if (allAlignments.size() < 3) return; // Guard against uninitialized data
    // 1. Filter alignments using a mapping strategy
    QStringList allowed;
    if (race.good == AS_Allowed)    allowed << allAlignments.at(0);
    if (race.neutral == AS_Allowed) allowed << allAlignments.at(1);
    if (race.evil == AS_Allowed)    allowed << allAlignments.at(2);
    if (allowed.isEmpty()) return;
    this->alignmentBox->addItems(allowed);
    // 2. Determine the best default
    // We prefer the system default if available, otherwise fallback to the first allowed item
    const QString systemDefault = allAlignments.value(GameConstants::DEFAULT_ALIGNMENT_INDEX);
    //const QString systemDefault = allAlignments.value(gameStateManager::defaultAlignmentIndex());
    int defaultIndex = this->alignmentBox->findText(systemDefault);
    this->alignmentBox->setCurrentIndex(defaultIndex != -1 ? defaultIndex : 0);
}
// Helper to update guild list styling based on race eligibility and current stats
bool CreateCharacterDialog::guildStatsMet(const QString& guildName) const {
    const auto& allGuilds = gameStateManager::instance()->gameData();
    for (const QVariant g : allGuilds) {
        const QVariantMap guild = g.toMap();
        if (guild["name"].toString() != guildName) continue;
        const QVariantMap reqStats = guild["reqStats"].toMap();
        for (auto it = reqStats.begin(); it != reqStats.end(); ++it) {
            QString statKey = it.key();
            int required = it.value().toInt();
            if (statKey == "Str") statKey = "Strength";
            else if (statKey == "Int") statKey = "Intelligence";
            else if (statKey == "Wis") statKey = "Wisdom";
            else if (statKey == "Con") statKey = "Constitution";
            else if (statKey == "Cha") statKey = "Charisma";
            else if (statKey == "Dex") statKey = "Dexterity";
            auto sb = statSpinBoxes.value(statKey);
            if (!sb) continue; // Unknown/legacy keys (e.g. U7) are not join requirements
            if (sb->value() < required) return false;
        }
        return true;
    }
    return true;
}

void CreateCharacterDialog::updateGuildListStyle(const RaceStats& race) 
{
    if (!this->guildsListWidget) return;

    for (int i = 0; i < this->guildsListWidget->count(); ++i) {
        QListWidgetItem *item = this->guildsListWidget->item(i);
        QString guildName = item->text();

        AlignmentStatus status = race.guildEligibility.value(guildName, AS_Allowed);
        const bool statsMet = guildStatsMet(guildName);
        if (status == AS_Allowed && statsMet) {
            item->setForeground(QBrush(QColor("#ffffff")));
            item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
        } else {
            item->setForeground(QBrush(QColor("#808080")));
            item->setFlags(Qt::NoItemFlags);
        }
    }
    QListWidgetItem *selectedItem = guildsListWidget->currentItem();
    if (selectedItem && !(selectedItem->flags() & Qt::ItemIsEnabled)) {
        // Revert to the default guild (Nomad) when the current pick isn't
        // allowed for this race; Nomad is allowed for every race, so this
        // keeps a valid default instead of dropping to "Select a Guild".
        bool reverted = false;
        for (int i = 0; i < guildsListWidget->count(); ++i) {
            QListWidgetItem *it = guildsListWidget->item(i);
            if (it->text() == "Nomad" && (it->flags() & Qt::ItemIsEnabled)) {
                guildsListWidget->setCurrentItem(it);
                reverted = true;
                break;
            }
        }
        if (!reverted) guildsListWidget->setCurrentItem(nullptr);
    }
}
// Slot implementation to update all race-specific UI elements and reset stat points
void CreateCharacterDialog::updateRaceStats(int index) 
{
    if (index < 0 || index >= raceData.size()) {
        return;
    }
    const RaceStats& selectedRace = raceData.at(index);
    QMap<QString, RaceStat> statMap;
    statMap["Strength"]     = selectedRace.strength;
    statMap["Intelligence"] = selectedRace.intelligence;
    statMap["Wisdom"]       = selectedRace.wisdom;
    statMap["Constitution"] = selectedRace.constitution;
    statMap["Charisma"]     = selectedRace.charisma;
    statMap["Dexterity"]    = selectedRace.dexterity;
    // Use gameStateManager to iterate through stat names
    for (const QString& statName : GameConstants::STAT_NAMES) {
        QSpinBox* spinBox = statSpinBoxes.value(statName);
        if (!spinBox) continue;
        RaceStat raceStat = statMap.value(statName);
        spinBox->blockSignals(true);
        spinBox->setRange(raceStat.min, raceStat.max);
        spinBox->setValue(raceStat.start);
        spinBox->setProperty(PROPERTY_PREVIOUS_VALUE, raceStat.start);
        spinBox->blockSignals(false);
        QLabel* rangeLabel = statRangeLabels.value(statName);
        if (rangeLabel) {
            rangeLabel->setText(QString("(%1-%2)").arg(raceStat.min).arg(raceStat.max));
        }
        QLabel* valueLabel = statValueLabels.value(statName);
        if (valueLabel) {
             valueLabel->setText(QString::number(raceStat.start));
        }
    }
    updateAlignmentOptions(selectedRace);
    updateGuildListStyle(selectedRace);
    gameStateManager::instance()->setGameValue("CurrentCharacterStatPointsLeft", GameConstants::DEFAULT_STAT_POINTS);
    this->statPointsLeftLabel->setText(QString("%1 Stat Points Left").arg(GameConstants::DEFAULT_STAT_POINTS));
    updateSpinBoxLimits();
}

CreateCharacterDialog::CreateCharacterDialog(const QVector<RaceStats>& raceData, 
                                             const QVector<QString>& guildData, 
                                             QWidget *parent) 
    : QDialog(parent), 
      raceData(raceData), 
      guildData(guildData)
{
    setWindowTitle("Create Character");
    QFile styleFile(":/src/qss/createcharacterdialog.qss");
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        QTextStream ts(&styleFile);
        this->setStyleSheet(ts.readAll());
        styleFile.close();
    }
    QScreen *screen = QGuiApplication::primaryScreen();
    QRect screenGeometry = screen->geometry();
    int windowWidth = screenGeometry.width() * 0.70;
    int windowHeight = screenGeometry.height() * 0.65;
    setMinimumSize(800, 600);
    resize(windowWidth, windowHeight);
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(30, 30, 30, 30);
    mainLayout->setSpacing(20);
    QHBoxLayout *contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(40);
    // Left Column: Character Info
    QGridLayout *infoLayout = new QGridLayout();
    infoLayout->setSpacing(10);
    infoLayout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    infoLayout->addWidget(new QLabel("Character Name"), 0, 0);
    nameEdit = new QLineEdit("");
    nameEdit->setPlaceholderText("Zuman");
    infoLayout->addWidget(nameEdit, 1, 0, 1, 2);
    infoLayout->addWidget(new QLabel("Race"), 2, 0);
    raceBox = new QComboBox();
    QStringList raceNames;
    for (const RaceStats& race : raceData) {
        raceNames.append(race.raceName);
    }
    raceBox->addItems(raceNames);
    infoLayout->addWidget(raceBox, 3, 0, 1, 2);
    infoLayout->addWidget(new QLabel("Sex"), 4, 0);
    sexBox = new QComboBox();
    sexBox->addItems(GameConstants::SEX_OPTIONS);
    //sexBox->addItems(gameStateManager::sexOptions());
    infoLayout->addWidget(sexBox, 5, 0, 1, 2);
    infoLayout->addWidget(new QLabel("Alignment"), 6, 0);
    alignmentBox = new QComboBox();
    infoLayout->addWidget(alignmentBox, 7, 0, 1, 2);
    contentLayout->addLayout(infoLayout);
    contentLayout->addStretch(1);
    // Middle Column: Stats
    QGridLayout *statsLayout = new QGridLayout();
    statsLayout->setSpacing(10);
    statsLayout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    QLabel *statsTitle = new QLabel("Stats");
    statsTitle->setStyleSheet("font-size: 14pt; font-weight: bold;");
    statsLayout->addWidget(statsTitle, 0, 0, 1, 4, Qt::AlignCenter);
    this->statPointsLeftLabel = new QLabel(QString("%1 Stat Points Left").arg(this->statPoints));
    this->statPointsLeftLabel->setStyleSheet("color: #ff6b6b; font-weight: bold; padding-top: 5px;");
    statsLayout->addWidget(this->statPointsLeftLabel, 7, 0, 1, 4, Qt::AlignCenter);
    const RaceStats& initialRace = raceData.at(0);

    const QStringList statList = GameConstants::STAT_NAMES;
    for (int i = 0; i < statList.size(); ++i) {
        QString statName = statList.at(i);
        statsLayout->addWidget(new QLabel(statName), i + 1, 0);
        QSpinBox *spinBox = new QSpinBox();
        RaceStat initialRaceStat;
        if (statName == "Strength") initialRaceStat = initialRace.strength;
        else if (statName == "Intelligence") initialRaceStat = initialRace.intelligence;
        else if (statName == "Wisdom") initialRaceStat = initialRace.wisdom;
        else if (statName == "Constitution") initialRaceStat = initialRace.constitution;
        else if (statName == "Charisma") initialRaceStat = initialRace.charisma;
        else if (statName == "Dexterity") initialRaceStat = initialRace.dexterity;
        else initialRaceStat = {1, 1, 18};
        spinBox->setRange(initialRaceStat.min, initialRaceStat.min + this->statPoints);
        spinBox->setValue(initialRaceStat.start);
        spinBox->setProperty(PROPERTY_PREVIOUS_VALUE, initialRaceStat.start);
        statsLayout->addWidget(spinBox, i + 1, 1);
        QLabel *rangeLabel = new QLabel(QString("(%1-%2)").arg(initialRaceStat.min).arg(initialRaceStat.max));
        statsLayout->addWidget(rangeLabel, i + 1, 2);
        QLabel *currentValueLabel = new QLabel(QString::number(spinBox->value()));
        currentValueLabel->setAlignment(Qt::AlignCenter);
        currentValueLabel->setStyleSheet("color: #4a86c8; font-weight: bold;");
        statsLayout->addWidget(currentValueLabel, i + 1, 3);
        statSpinBoxes.insert(statName, spinBox);
        statRangeLabels.insert(statName, rangeLabel);
        statValueLabels.insert(statName, currentValueLabel);
	connect(spinBox, QOverload<int>::of(&QSpinBox::valueChanged),
	                  [currentValueLabel, this, spinBox](int newValue)
	        {
	    gameStateManager* gsm = gameStateManager::instance();
	    int currentPoints = gsm->getGameValue("CurrentCharacterStatPointsLeft").toInt();
	    int oldValue = spinBox->property(PROPERTY_PREVIOUS_VALUE).toInt();
	    int change = newValue - oldValue;

	    if (change == 0) return;

	    if (change > 0) {
	        if (currentPoints >= change) { 
	            currentPoints -= change;
	        } else {
	            // ... (warning code)
	            return; 
	        }
	    } else { 
	        currentPoints -= change;
	    }
	    gsm->setGameValue("CurrentCharacterStatPointsLeft", currentPoints);
	    spinBox->setProperty(PROPERTY_PREVIOUS_VALUE, newValue);
            updateSpinBoxLimits();            
            currentValueLabel->setText(QString::number(newValue));
            this->statPointsLeftLabel->setText(QString("%1 Stat Points Left").arg(currentPoints));
            updateGuildListStyle(this->raceData.at(this->raceBox->currentIndex()));
        });
    }
    connect(raceBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     this, &CreateCharacterDialog::updateRaceStats);
    contentLayout->addLayout(statsLayout);
    contentLayout->addStretch(1);
    // Right Column: Guilds
    QVBoxLayout *guildLayout = new QVBoxLayout();
    guildLayout->setAlignment(Qt::AlignTop);
    QLabel *guildsTitle = new QLabel("Guilds Allowed");
    guildsTitle->setStyleSheet("font-size: 14pt; font-weight: bold;");
    guildLayout->addWidget(guildsTitle);
    guildsListWidget = new QListWidget();
    guildsListWidget->addItems(guildData);
    guildsListWidget->setMouseTracking(true);
    m_guildPopup = new QLabel(this);
    m_guildPopup->setWordWrap(true);
    m_guildPopup->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_guildPopup->setAttribute(Qt::WA_ShowWithoutActivating);
    m_guildPopup->setStyleSheet("background: #202020; color: #f0f0f0; border: 1px solid #666; padding: 6px;");
    m_guildPopup->hide();
    connect(guildsListWidget, &QListWidget::itemEntered, this, [this](QListWidgetItem* item) {
        if (!item || !m_guildPopup) return;
        const QString guildName = item->text();
        const auto& allGuilds = gameStateManager::instance()->gameData();
        QStringList lines;
        lines << QString("<b>%1</b>").arg(guildName);
        for (const QVariant g : allGuilds) {
            const QVariantMap guild = g.toMap();
            if (guild["name"].toString() != guildName) continue;
            const QVariantMap reqStats = guild["reqStats"].toMap();
            for (auto it = reqStats.begin(); it != reqStats.end(); ++it) {
                QString statKey = it.key();
                int required = it.value().toInt();
                if (statKey == "Str") statKey = "Strength";
                else if (statKey == "Int") statKey = "Intelligence";
                else if (statKey == "Wis") statKey = "Wisdom";
                else if (statKey == "Con") statKey = "Constitution";
                else if (statKey == "Cha") statKey = "Charisma";
                else if (statKey == "Dex") statKey = "Dexterity";
                auto sb = statSpinBoxes.value(statKey);
                if (!sb) continue;
                const int current = sb->value();
                lines << QString("%1: %2 (have %3)").arg(statKey, QString::number(required), QString::number(current));
            }
            if (lines.isEmpty()) lines << "No stat requirements";
            break;
        }
        m_guildPopup->setText(lines.join("\n"));
        m_guildPopup->adjustSize();
        const QRect localRect = guildsListWidget->visualItemRect(item);
        const QPoint globalTopLeft = guildsListWidget->mapToGlobal(localRect.topLeft());
        const QRect globalRect(globalTopLeft.x(), globalTopLeft.y(), localRect.width(), localRect.height());
        m_guildPopup->move(globalRect.x() - 225, globalRect.y() + globalRect.height());
        m_guildPopup->show();
        m_guildPopup->raise();
    });
    connect(guildsListWidget->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
        if (m_guildPopup) m_guildPopup->hide();
    });
    guildsListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    guildLayout->addWidget(guildsListWidget);
    updateRaceStats(0);
    QLabel *selectedGuildLabel = new QLabel("Selected Guild: Nomad");
    selectedGuildLabel->setStyleSheet("font-weight: bold; padding: 10px; background-color: #2e2e34; border-radius: 5px; color: #e6e3dc;");
    guildLayout->addWidget(selectedGuildLabel);
    connect(guildsListWidget, &QListWidget::currentItemChanged,
                     selectedGuildLabel, [selectedGuildLabel](QListWidgetItem *current) {
                         if (current && (current->flags() & Qt::ItemIsEnabled)) {
                             selectedGuildLabel->setText("Selected Guild: " + current->text());
                         } else {
                             selectedGuildLabel->setText("Selected Guild: Nomad");
                         }
                     });
    contentLayout->addLayout(guildLayout);
    mainLayout->addLayout(contentLayout);
    // Bottom Buttons
    QHBoxLayout *bottomLayout = new QHBoxLayout();
    bottomLayout->setSpacing(20);
    QPushButton *saveButton = new QPushButton("Save Character");
    // Guild selection is required to complete the character (otherwise it starts classless).
    saveButton->setEnabled(false);
    connect(guildsListWidget, &QListWidget::currentItemChanged, this, [saveButton](QListWidgetItem *current) {
        saveButton->setEnabled(current && (current->flags() & Qt::ItemIsEnabled));
    });
    QPushButton *exitButton = new QPushButton("Exit");
    bottomLayout->addWidget(saveButton);
    bottomLayout->addStretch();
    bottomLayout->addWidget(exitButton);
    mainLayout->addLayout(bottomLayout);
    connect(exitButton, &QPushButton::clicked, this, &CreateCharacterDialog::onExitClicked);
    connect(saveButton, &QPushButton::clicked, this, &CreateCharacterDialog::onSaveCharacterClicked);
    // Default starting guild is always Nomad (never the "Select a Guild" placeholder).
    for (int i = 0; i < guildsListWidget->count(); ++i) {
        QListWidgetItem *it = guildsListWidget->item(i);
        if (it->text() == "Nomad" && (it->flags() & Qt::ItemIsEnabled)) {
            guildsListWidget->setCurrentItem(it);
            break;
        }
    }
}

void CreateCharacterDialog::updateSpinBoxLimits() 
{
    int pointsLeft = gameStateManager::instance()->getGameValue("CurrentCharacterStatPointsLeft").toInt();    
    // Get the data for the currently selected race
    const RaceStats& selectedRace = raceData.at(raceBox->currentIndex());
    // Create a local mapping for easy lookup during the loop
    QMap<QString, RaceStat> statMap;
    statMap["Strength"]     = selectedRace.strength;
    statMap["Intelligence"] = selectedRace.intelligence;
    statMap["Wisdom"]       = selectedRace.wisdom;
    statMap["Constitution"] = selectedRace.constitution;
    statMap["Charisma"]     = selectedRace.charisma;
    statMap["Dexterity"]    = selectedRace.dexterity;
    for (const QString& statName : GameConstants::STAT_NAMES) {
        QSpinBox* sb = statSpinBoxes.value(statName);
        if (!sb) continue;
        
        RaceStat raceStat = statMap.value(statName);
        sb->blockSignals(true);        
        // The maximum is the lower of:
        // 1. The absolute racial maximum (e.g., 18)
        // 2. The current value + whatever points are remaining in the pool
        int allowedMax = qMin(raceStat.max, sb->value() + pointsLeft);
        allowedMax = qMax(allowedMax, raceStat.min);

        sb->blockSignals(true);
        sb->setMinimum(raceStat.min);
        sb->setMaximum(allowedMax);
        if (sb->value() < raceStat.min) sb->setValue(raceStat.min);
        if (sb->value() > allowedMax) sb->setValue(allowedMax);
        sb->blockSignals(false);
    }
}

void CreateCharacterDialog::leaveEvent(QEvent *event)
{
    if (m_guildPopup) m_guildPopup->hide();
    QDialog::leaveEvent(event);
}

void CreateCharacterDialog::onSaveCharacterClicked() 
{
    //gameStateManager::instance()->syncActiveCharacterToParty();
    gameStateManager::instance()->refreshUI();
    QString characterName = nameEdit->text().trimmed();
    if (characterName.isEmpty()) {
        QMessageBox::warning(this, "Save Error", "Please enter a **Character Name** before saving.");
        return;
    }
    int remainingPoints = gameStateManager::instance()->getGameValue("CurrentCharacterStatPointsLeft").toInt();
    if (remainingPoints > 0) {
        QMessageBox::warning(this, "Stat Points Remaining", QString("You must spend the remaining **%1** stat point(s).").arg(remainingPoints));
        return;
    }
    QListWidgetItem* selectedGuildItem = guildsListWidget->currentItem();
    QString selectedGuild = (selectedGuildItem && (selectedGuildItem->flags() & Qt::ItemIsEnabled)) ? selectedGuildItem->text() : "None";
    if (selectedGuild == "None") {
        QMessageBox::warning(this, "Save Error", "Please **select a Guild** to complete your character (otherwise it starts classless).");
        return;
    }
    // Update Game State Manager 
    gameStateManager* gsm = gameStateManager::instance();
    gsm->setGameValue("CurrentCharacterName", characterName);
    gsm->setGameValue("CurrentCharacterRace", raceBox->currentText());
    gsm->setGameValue("CurrentCharacterSex", sexBox->currentText());
    gsm->setGameValue("CurrentCharacterAlignment", alignmentBox->currentText());
    gsm->setGameValue("CurrentCharacterGuild", selectedGuild);
    // Set the initial survival status to true for a new character
    gsm->setGameValue("CurrentCharacterIsAlive", 1);
    // Use the central list to save values
    for (const QString& statName : GameConstants::STAT_NAMES) {
        QSpinBox* spin = statSpinBoxes.value(statName);
        if (spin) {
            gsm->setGameValue(QString("CurrentCharacter%1").arg(statName), spin->value());
        }
    }
    gsm->setGameValue("CurrentCharacterStatPointsLeft", this->statPoints);
    // Build a real Character so the save is a complete JSON savegame.
    Character c;
    c.name = characterName;
    c.race = raceBox->currentText();
    c.age = 18;
    c.level = 1;
    c.isAlive = true;
    for (const QString& statName : GameConstants::STAT_NAMES) {
        QSpinBox* spin = statSpinBoxes.value(statName);
        if (!spin) continue;
        const int v = spin->value();
        if      (statName == "Strength")     c.strength     = v;
        else if (statName == "Intelligence") c.intelligence = v;
        else if (statName == "Wisdom")       c.wisdom       = v;
        else if (statName == "Constitution") c.constitution = v;
        else if (statName == "Charisma")     c.charisma     = v;
        else if (statName == "Dexterity")    c.dexterity    = v;
    }
    if (selectedGuild != "None") c.joinGuild(selectedGuild);
    // Starting HP/Mana are derived from the build; a new character must not be
    // saved at 0 HP or it would load as dead.
    c.maxHp = qMax(10, c.constitution * 2);
    c.hp = c.maxHp;
    c.maxMana = qMax(10, c.wisdom + c.intelligence);
    c.mana = c.maxMana;

    // Save under the path the game reads characters from. The working directory
    // is where the game was launched, so this is always relative to it.
    QDir dir("data/saves/");
    if (!dir.exists()) dir.mkpath(".");

    QString filename = dir.filePath("char_" + characterName + ".json");
    QFile file(filename);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::critical(this, "Save Error",
                              QString("Could not write the character to:\n%1").arg(filename));
        return;
    }
    file.write(QJsonDocument(QJsonObject::fromVariantMap(c.toMap())).toJson(QJsonDocument::Indented));
    file.close();

    // Put the new character into the party so New Game / the city can use it.
    gameStateManager::instance()->addCharacterToParty(c);

    QMessageBox::information(this, "Save Character", QString("Character **%1** saved successfully.").arg(characterName));
    emit characterCreated(characterName);
    QDialog::accept();
}

void CreateCharacterDialog::onExitClicked() 
{
    this->reject();
}

CreateCharacterDialog::~CreateCharacterDialog() {}
