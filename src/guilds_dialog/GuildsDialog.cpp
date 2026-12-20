#include "GuildsDialog.h"
#include "core/CityDialogSize.h"
#include "src/core/GoldSinks.h"
#include "src/library_dialog/library_dialog.h"
#include "src/library_dialog/GuildLibraryDialog.h"
#include "src/spell_casting/SpellBook.h"
#include "src/core/AlignmentSystem.h"
#include <QApplication>
#include <QDebug>
#include <QListWidget> // Needed for QListWidgetItem
#include <QListWidgetItem> // Needed for QListWidgetItem
#include <QVariantList> // Needed for reading the log
#include <QRandomGenerator> // Needed for random number generation
// Assuming gameStateManager is a singleton with an instance() method and a getGameValue() method.
GuildsDialog::GuildsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Guilds");
    applyCityDialogSize(this);
    // --- Left Side Widgets ---
    welcomeLabel = new QLabel("<b><font color='blue' size='4'>Welcome to the Sorcerer's guild!</font></b>");
    welcomeLabel->setAlignment(Qt::AlignCenter);
    guildMasterLabel = new QLabel("<b><font color='red'>GuildMaster</font></b>");
    guildMasterLineEdit = new QLineEdit("Requnix (Level 61)");
    guildMasterLineEdit->setReadOnly(true); // Make it read-only like in the image
    statsRequiredLabel = new QLabel("<b><font color='red'>Stats Required</font></b>");
    statsLabel = new QLabel("Str Int Wis Con Cha Dex\n6  14  13  11  5   8");
    statsLabel->setStyleSheet("border: 1px solid black; padding: 5px; background-color: lightgray;"); // Simulating the box
    statsLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    tooLowLabel = new QLabel("<font color='red'>Your natural stats are too low to join!</font>");
    tooLowLabel->setStyleSheet("font-style: italic;"); // Italicize as in the image
    makeLevelButton = new QPushButton("Make Level");
    reAcquaintButton = new QPushButton("ReAcquaint");
    visitLibraryButton = new QPushButton("Visit the Library");
    guildLibraryButton = new QPushButton("Guild Encyclopedia");
    // Layout for left side buttons
    QVBoxLayout *leftButtonLayout = new QVBoxLayout();
    leftButtonLayout->addWidget(makeLevelButton);
    leftButtonLayout->addWidget(reAcquaintButton);
    leftButtonLayout->addWidget(visitLibraryButton);
    leftButtonLayout->addWidget(guildLibraryButton);
    // Layout for the left side
    QVBoxLayout *leftLayout = new QVBoxLayout();
    leftLayout->addWidget(welcomeLabel);
    leftLayout->addSpacing(20);
    leftLayout->addWidget(guildMasterLabel);
    leftLayout->addWidget(guildMasterLineEdit);
    leftLayout->addSpacing(10);
    leftLayout->addWidget(statsRequiredLabel);
    leftLayout->addWidget(statsLabel);
    leftLayout->addWidget(tooLowLabel);
    // 6.2f: rank + benefits display for the selected guild/level.
    rankLabel = new QLabel("Select a guild to see your rank.", this);
    rankLabel->setWordWrap(true);
    benefitsLabel = new QLabel("Benefits appear at each guild level.", this);
    benefitsLabel->setWordWrap(true);
    benefitsLabel->setStyleSheet("background-color: lightgray; border: 1px solid black; padding: 5px;");
    leftLayout->addWidget(rankLabel);
    leftLayout->addWidget(benefitsLabel);
    leftLayout->addStretch(1); // Push content upwards
    leftLayout->addLayout(leftButtonLayout);
    // --- Right Side Widgets ---
    guildsLabel = new QLabel("<b><font color='red'>Guilds</font></b>");
    guildsListWidget = new QListWidget();
    QStringList guilds = GameConstants::GUILD_NAMES;
    //QStringList guilds = gameStateManager::guildNames();
    for (const QString& guild : guilds) {
        guildsListWidget->addItem(guild);
    }
    expInfoButton = new QPushButton("Exp. Info");
    readGuildLogButton = new QPushButton("Read Guild Log");
    visitButton = new QPushButton("Visit");
    exitButton = new QPushButton("Exit");
    // Layout for right side buttons
    QVBoxLayout *rightButtonLayout = new QVBoxLayout();
    rightButtonLayout->addWidget(expInfoButton);
    rightButtonLayout->addWidget(readGuildLogButton);
    rightButtonLayout->addSpacing(20); // Spacing between the first two and last two buttons
    rightButtonLayout->addWidget(visitButton);
    rightButtonLayout->addWidget(exitButton);
    // Layout for the right side
    QVBoxLayout *rightLayout = new QVBoxLayout();
    rightLayout->addWidget(guildsLabel);
    rightLayout->addWidget(guildsListWidget);
    // 6.2f: quests panel for the selected guild.
    QLabel *questsLabel = new QLabel("<b><font color='red'>Guild Quests</font></b>", this);
    questsListWidget = new QListWidget(this);
    questsListWidget->setMaximumHeight(140);
    acceptQuestButton = new QPushButton("Accept Quest", this);
    completeQuestButton = new QPushButton("Complete Quest", this);
    questStatusLabel = new QLabel("Select a quest.", this);
    questStatusLabel->setWordWrap(true);
    QHBoxLayout *questButtonLayout = new QHBoxLayout();
    questButtonLayout->addWidget(acceptQuestButton);
    questButtonLayout->addWidget(completeQuestButton);
    rightLayout->addWidget(questsLabel);
    rightLayout->addWidget(questsListWidget);
    rightLayout->addLayout(questButtonLayout);
    rightLayout->addWidget(questStatusLabel);
    rightLayout->addLayout(rightButtonLayout);
    // --- Main Layout ---
    QHBoxLayout *mainLayout = new QHBoxLayout(this);
    mainLayout->addLayout(leftLayout, 1); // Give left side more stretch
    mainLayout->addSpacing(20); // Space between left and right columns
    mainLayout->addLayout(rightLayout, 1);
    // --- Connect Signals and Slots ---
    setupConnections();
    // --- Set Initial Guild Selection based on Game State ---
    setInitialGuildSelection();
    // ... after UI setup ...
    reAcquaintButton->setEnabled(false); 
    hasPassedVisitCheck = false;
}

void GuildsDialog::setupConnections()
{
    // Left side button connections
    connect(makeLevelButton, &QPushButton::clicked, this, &GuildsDialog::on_makeLevelButton_clicked);
    connect(reAcquaintButton, &QPushButton::clicked, this, &GuildsDialog::on_reAcquaintButton_clicked);
    connect(visitLibraryButton, &QPushButton::clicked, this, &GuildsDialog::on_visitLibraryButton_clicked);
    connect(guildLibraryButton, &QPushButton::clicked, this, &GuildsDialog::on_guildLibraryButton_clicked);
    // Right side button connections
    connect(expInfoButton, &QPushButton::clicked, this, &GuildsDialog::on_expInfoButton_clicked);
    connect(readGuildLogButton, &QPushButton::clicked, this, &GuildsDialog::on_readGuildLogButton_clicked);
    connect(visitButton, &QPushButton::clicked, this, &GuildsDialog::on_visitButton_clicked);
    connect(exitButton, &QPushButton::clicked, this, &GuildsDialog::on_exitButton_clicked);
    connect(guildsListWidget, &QListWidget::itemSelectionChanged, this, &GuildsDialog::on_guildsListWidget_itemSelectionChanged);
    // 6.2f: quests.
    connect(acceptQuestButton, &QPushButton::clicked, this, &GuildsDialog::on_acceptQuestButton_clicked);
    connect(completeQuestButton, &QPushButton::clicked, this, &GuildsDialog::on_completeQuestButton_clicked);
    connect(questsListWidget, &QListWidget::itemSelectionChanged, this, &GuildsDialog::on_questsListWidget_itemSelectionChanged);
}
/**
 * @brief Retrieves the current character's guild from gameStateManager, marks it with a '*' and selects it.
 */
void GuildsDialog::setInitialGuildSelection()
{
    QString currentGuildName = gameStateManager::instance()->getGameValue("CurrentCharacterGuild").toString();   
    // Only proceed if a guild name is stored
    if (currentGuildName.isEmpty()) {
        return; 
    }
    for (int i = 0; i < guildsListWidget->count(); ++i) {
        QListWidgetItem *item = guildsListWidget->item(i);
        QString itemText = item->text();   
        // 1. Remove the mark if it exists (on all items) before checking
        if (itemText.startsWith("* ")) {
            itemText.remove(0, 2); // Remove "* "
        }
        // 2. Check for exact match against the stored name
        if (itemText == currentGuildName) {
            // Found a match: ensure it is marked and selected
            item->setText("* " + itemText); // Add the mark
            guildsListWidget->setCurrentItem(item);
        } else {
            // No match: ensure it is unmarked (set the cleaned text back)
            item->setText(itemText); 
        }
    }
}
// --- Implementation of Slots ---
void GuildsDialog::on_makeLevelButton_clicked()
{
    gameStateManager* gsm = gameStateManager::instance();

    // Which guild is the player leveling in?
    QListWidgetItem *selectedItem = guildsListWidget->currentItem();
    if (!selectedItem) {
        gsm->logGuildAction("Attempted to make a level, but no guild was selected.");
        QMessageBox::warning(this, "Selection Required",
            "Please select a guild from the list first.");
        return;
    }
    QString guildName = selectedItem->text();
    if (guildName.startsWith("* ")) guildName.remove(0, 2);

    // The active character is index 0.
    Character& c = gsm->getPartyMember(0);

    // Alignment gate: evil barred from good guilds, good barred from evil guilds.
    QString alignmentName = gsm->getGameValue("CurrentCharacterAlignment").toString();
    auto alignment = AlignmentSystem::alignmentFromName(alignmentName);
    if (!AlignmentSystem::canJoinGuild(alignment, guildName)) {
        QStringList barred = AlignmentSystem::barredGuilds(alignment);
        gsm->logGuildAction(QString("Denied entry to %1: alignment %2 is barred.")
            .arg(guildName).arg(alignmentName));
        QMessageBox::warning(this, "Barred by Alignment",
            QString("Your %1 alignment bars you from the %2.\n\nBarred guilds: %3")
                .arg(alignmentName, guildName, barred.join(", ")));
        return;
    }

    // A character must be a member to level. Joining is free and starts at 1.
    if (c.guildLevel(guildName) <= 0) {
        c.joinGuild(guildName);
        gsm->logGuildAction(QString("Joined the %1 at level 1.").arg(guildName));
        QMessageBox::information(this, "Welcome!",
            QString("You have joined the %1. You begin at guild level 1.").arg(guildName));
        return;
    }

    // Leveling costs gold via GoldSinks. The cost scales with the guild level.
    int currentLevel = c.guildLevel(guildName);
    int cost = GoldSinks::guildLevelCost(guildName, currentLevel);
    int partyGold = gsm->getPartyGold();

    if (partyGold < cost) {
        gsm->logGuildAction(QString("Attempted to make a guild level in the %1, but lacked gold.")
                            .arg(guildName));
        QMessageBox::warning(this, "Cannot Level Up",
            QString("You need %1 gold to advance in the %2 (you have %3).")
                .arg(cost).arg(guildName).arg(partyGold));
        return;
    }

    gsm->spendPartyGold(cost);
    int newLevel = c.incrementGuildLevel(guildName);

    gsm->logGuildAction(QString("Advanced to level %1 in the %2 (cost %3 gold).")
                        .arg(newLevel).arg(guildName).arg(cost));

    // Announce any spells this guild level grants.
    QString spellNote;
    SpellBook& sb = SpellBook::instance();
    if (!sb.isLoaded()) sb.load("data/spells.json");
    QList<SpellDef> learned = sb.newlyLearned(c, guildName, newLevel);
    if (!learned.isEmpty()) {
        QStringList names;
        for (const SpellDef& s : learned) names.append(s.name);
        spellNote = QString("\n\nNew spells: %1").arg(names.join(", "));
    }

    QMessageBox::information(this, "Level Up!",
        QString("Congratulations! You have advanced to level %1 in the %2.%3")
            .arg(newLevel).arg(guildName).arg(spellNote));
}

void GuildsDialog::on_reAcquaintButton_clicked()
{
    QListWidgetItem *selectedItem = guildsListWidget->currentItem();
    gameStateManager* gsm = gameStateManager::instance();
    // 1. Check if a guild is selected
    if (!selectedItem) {
        gsm->logGuildAction("Attempted to re-acquaint, but no guild was selected.");
        QMessageBox::warning(this, "Selection Required", "Please select a guild from the list first to re-acquaint.");
        return;
    }
    // 2. Get the full item text and remove the visual mark (* )
    QString newGuildName = selectedItem->text();
    if (newGuildName.startsWith("* ")) {
        newGuildName.remove(0, 2); 
    }
    // 3. Update the Game State Manager
    gsm->setGameValue("CurrentCharacterGuild", newGuildName);
    gsm->logGuildAction(QString("Re-acquainted with the %1 guild.").arg(newGuildName));
    // 4. Provide confirmation feedback
    QMessageBox::information(this, "Acquaintance Made", 
        QString("You have successfully re-acquainted yourself with the %1 guild.").arg(newGuildName));
    // 5. Refresh the list to move the visual mark
    setInitialGuildSelection();
    // 6. Reset the visit check state and gray out the button
    // This ensures they must "Visit" again if they switch selections later.
    hasPassedVisitCheck = false;
    reAcquaintButton->setEnabled(false);
}

void GuildsDialog::on_visitLibraryButton_clicked()
{
    // Implementation to open the LibraryDialog
    // Note: Assuming LibraryDialog is correctly defined and available via the include
    LibraryDialog library(this);
    library.exec(); // Execute as a modal dialog
}

void GuildsDialog::on_guildLibraryButton_clicked()
{
    // Persistent Guild Encyclopedia (Section 4). Read-only over the global
    // Library save; leaves the old manual LibraryDialog (Visit the Library) untouched.
    GuildLibraryDialog library(this);
    library.exec(); // Execute as a modal dialog
}

void GuildsDialog::on_expInfoButton_clicked()
{
    // 1. Get Game State Manager instance
    gameStateManager* gsm = gameStateManager::instance();
    // 2. Retrieve the current character experience (stored as qulonglong)
    qulonglong currentExp = gsm->getGameValue("CurrentCharacterExperience").value<qulonglong>();
    // 3. Retrieve the current level for display context
    int currentLevel = gsm->getGameValue("CurrentCharacterLevel").toInt();
    // 4. Format the information string
    QString infoMessage = QString("Current Level: %1\nTotal Experience: %2").arg(currentLevel).arg(currentExp);
    // 5. Display the information
    QMessageBox::information(this, "Character Experience Info", infoMessage);
}

void GuildsDialog::on_readGuildLogButton_clicked()
{
    // 1. Get the log list from the Game State Manager
    QVariantList logList = gameStateManager::instance()->getGameValue("GuildActionLog").toList();
    QString logContent;
    if (logList.isEmpty()) {
        logContent = "The Guild Log is currently empty.";
    } else {
        // 2. Join the list entries into a single string, separated by newlines
        // Reverse the list to show the newest actions first
        for (int i = logList.count() - 1; i >= 0; --i) {
            logContent += logList.at(i).toString() + "\n";
        }
        // Remove trailing newline if it exists (not strictly needed with setDetailedText)
        if (!logContent.isEmpty()) {
            logContent.chop(1);
        }
    }
    // 3. Display the log content using a message box with detailed text
    QMessageBox logBox(this);
    logBox.setWindowTitle("Guild Action Log");
    logBox.setText("Recent Guild Activities (Scroll down for details):");
    logBox.setDetailedText(logContent);
    logBox.setIcon(QMessageBox::Information);
    logBox.exec();
}

void GuildsDialog::on_visitButton_clicked()
{
    gameStateManager* gsm = gameStateManager::instance();
    QListWidgetItem *selectedItem = guildsListWidget->currentItem();

    if (!selectedItem) {
        QMessageBox::warning(this, "No Selection", "Please select a guild first.");
        return;
    }
    QString guildName = selectedItem->text();
    if (guildName.startsWith("* ")) guildName.remove(0, 2);

    // Alignment gate: evil barred from good guilds, good barred from evil guilds.
    QString alignmentName = gsm->getGameValue("CurrentCharacterAlignment").toString();
    auto alignment = AlignmentSystem::alignmentFromName(alignmentName);
    if (!AlignmentSystem::canJoinGuild(alignment, guildName)) {
        QStringList barred = AlignmentSystem::barredGuilds(alignment);
        gsm->logGuildAction(QString("Denied entry to %1: alignment %2 is barred.")
            .arg(guildName).arg(alignmentName));
        QMessageBox::warning(this, "Barred by Alignment",
            QString("Your %1 alignment bars you from the %2.\n\nBarred guilds: %3")
                .arg(alignmentName, guildName, barred.join(", ")));
        return;
    }

    // 1. Fetch Selected Guild Requirements from gameData
    QVariantMap selectedGuildData;
    for (const QVariantMap& guild : gsm->gameData()) {
        if (guild["name"].toString() == guildName) {
            selectedGuildData = guild;
            break;
        }
    }
    if (selectedGuildData.isEmpty()) return;
    QVariantMap reqs = selectedGuildData["reqStats"].toMap();
    // 2. Fetch Player's Natural Stats using your specific keys
    int pStr = gsm->getGameValue("CurrentCharacterStrength").toInt(); 
    int pInt = gsm->getGameValue("CurrentCharacterIntelligence").toInt();
    int pWis = gsm->getGameValue("CurrentCharacterWisdom").toInt();
    int pCon = gsm->getGameValue("CurrentCharacterConstitution").toInt();
    int pCha = gsm->getGameValue("CurrentCharacterCharisma").toInt();
    int pDex = gsm->getGameValue("CurrentCharacterDexterity").toInt();
    #ifndef QT_DEBUG
    // --- DEBUG SECTION ---
    qDebug() << "--- Guild Visit Debug ---";
    qDebug() << "Guild Name:" << guildName;
    qDebug() << "Player Stats (Str/Int/Wis/Con/Cha/Dex):" 
             << pStr << pInt << pWis << pCon << pCha << pDex;
    qDebug() << "Required Stats (Str/Int/Wis/Con/Cha/Dex):" 
             << reqs["Str"].toInt() << reqs["Int"].toInt() << reqs["Wis"].toInt() 
             << reqs["Con"].toInt() << reqs["Cha"].toInt() << reqs["Dex"].toInt();
    // ---------------------
    #endif
    // 3. Compare Stats
    bool meetsReqs = (pStr >= reqs["Str"].toInt() &&
                      pInt >= reqs["Int"].toInt() &&
                      pWis >= reqs["Wis"].toInt() &&
                      pCon >= reqs["Con"].toInt() &&
                      pCha >= reqs["Cha"].toInt() &&
                      pDex >= reqs["Dex"].toInt());
    // 4. Update UI and Provide Feedback
    if (meetsReqs) {
        tooLowLabel->hide();
        hasPassedVisitCheck = true; 
        reAcquaintButton->setEnabled(true); 
        gsm->logGuildAction("Visited " + guildName + ". Requirements met.");
        QMessageBox::information(this, "Welcome", "The Guildmaster welcomes you to the " + guildName + "!");
    } else {
        tooLowLabel->show();
        hasPassedVisitCheck = false;
        reAcquaintButton->setEnabled(false); 
        gsm->logGuildAction("Visited " + guildName + " but failed stat requirements.");
        QMessageBox::warning(this, "Denied", "Your natural stats are too low to join the " + guildName + ".");
    }
}

void GuildsDialog::on_exitButton_clicked()
{
    // Closes the dialog
    this->accept();
}

void GuildsDialog::on_guildsListWidget_itemSelectionChanged()
{
    QListWidgetItem *item = guildsListWidget->currentItem();
    if (!item) return;
    QString guildName = item->text();
    // Clean selection marker if present
    if (guildName.startsWith("* ")) {
        guildName.remove(0, 2); 
    }
    // 1. Update the Welcome Label
    welcomeLabel->setText(QString("<b><font color='blue' size='4'>Welcome to the %1's guild!</font></b>").arg(guildName));
    // 2. Fetch the Master from gameStateManager
    QMap<QString, QString> masters = GameConstants::getGuildMasters();
    //QMap<QString, QString> masters = gameStateManager::guildMasters();
    QString masterName = masters.value(guildName, "Unknown Master");
    // 3. Update Stats Required from gameStateManager (MDATA1)
    const QList<QVariantMap>& allGuilds = gameStateManager::instance()->gameData();
    QVariantMap selectedGuildData;
    // Search for the guild entry matching the selected name
    for (const QVariantMap& guild : allGuilds) {
        if (guild["name"].toString() == guildName) {
            selectedGuildData = guild;
            break;
        }
    }
    // 4. Update the stats label if the guild was found
    if (!selectedGuildData.isEmpty()) {
        // reqStats is a nested object in MDATA1.js
        QVariantMap reqStats = selectedGuildData["reqStats"].toMap();
        // Format the stats string based on the keys in MDATA1.js
        QString statsText = QString("Str  Int  Wis  Con  Cha  Dex\n"
                                        "%1   %2   %3   %4   %5   %6")
                .arg(reqStats["Str"].toInt(), -4)  // Maps to %1
                .arg(reqStats["Int"].toInt(), -5)  // Maps to %2
                .arg(reqStats["Wis"].toInt(), -5)  // Maps to %3
                .arg(reqStats["Con"].toInt(), -5)  // Maps to %4
                .arg(reqStats["Cha"].toInt(), -5)  // Maps to %5
                .arg(reqStats["Dex"].toInt());     // Maps to %6
        statsLabel->setText(statsText);
    } else {
        statsLabel->setText("Str Int Wis Con Cha Dex\n--  --  --  --  --  --");
    }
    // 3. Update the LineEdit
    guildMasterLineEdit->setText(masterName);
    // RESET the visit check when selection changes
    hasPassedVisitCheck = false;
    reAcquaintButton->setEnabled(false);
    // 6.2f: refresh rank/benefits + quests for the new selection.
    updateRankAndBenefits();
    updateQuestsList();
}

GuildsDialog::~GuildsDialog() {}

// --- 6.2f: guild rank/benefits + quests ---

void GuildsDialog::updateRankAndBenefits()
{
    QString guildName = guildsListWidget->currentItem() ? guildsListWidget->currentItem()->text() : QString();
    if (guildName.startsWith("* ")) guildName.remove(0, 2);
    if (guildName.isEmpty()) {
        rankLabel->setText("Select a guild to see your rank.");
        benefitsLabel->setText("Benefits appear at each guild level.");
        return;
    }
    Character& c = gameStateManager::instance()->getPartyMember(0);
    int lvl = c.guildLevel(guildName);
    rankLabel->setText(QString("<b>%1</b> — guild level %2 (%3)")
        .arg(guildName).arg(lvl).arg(c.guildRankName(guildName)));
    benefitsLabel->setText(guildBenefitsText(guildName, lvl));
}

void GuildsDialog::updateQuestsList()
{
    QString guildName = guildsListWidget->currentItem() ? guildsListWidget->currentItem()->text() : QString();
    if (guildName.startsWith("* ")) guildName.remove(0, 2);
    questsListWidget->clear();
    if (guildName.isEmpty()) {
        questStatusLabel->setText("Select a guild to see its quests.");
        return;
    }
    Character& c = gameStateManager::instance()->getPartyMember(0);
    for (const GuildQuest& q : guildQuests(guildName)) {
        QString marker;
        if (c.guildCompletedQuests.value(guildName).contains(q.id)) marker = "[done] ";
        else if (c.guildAcceptedQuests.value(guildName).contains(q.id)) marker = "[active] ";
        questsListWidget->addItem(marker + q.name);
        // Store the quest id in the item data for the accept/complete handlers.
        questsListWidget->item(questsListWidget->count() - 1)->setData(Qt::UserRole, q.id);
    }
    if (questsListWidget->count() == 0)
        questStatusLabel->setText("This guild has no quests defined.");
    else
        questStatusLabel->setText("Select a quest, then Accept or Complete.");
}

void GuildsDialog::on_questsListWidget_itemSelectionChanged()
{
    auto *item = questsListWidget->currentItem();
    questStatusLabel->setText(item ? QString("Selected: %1").arg(item->text())
                                  : QString("Select a quest."));
}

void GuildsDialog::on_acceptQuestButton_clicked()
{
    auto *item = questsListWidget->currentItem();
    if (!item) {
        QMessageBox::warning(this, "No Quest", "Select a quest first.");
        return;
    }
    QString guildName = guildsListWidget->currentItem()->text();
    if (guildName.startsWith("* ")) guildName.remove(0, 2);
    const QString questId = item->data(Qt::UserRole).toString();
    Character& c = gameStateManager::instance()->getPartyMember(0);
    if (c.acceptGuildQuest(guildName, questId)) {
        gameStateManager::instance()->logGuildAction(QString("Accepted guild quest '%1' in the %2.")
                                                    .arg(item->text()).arg(guildName));
        updateQuestsList();
        QMessageBox::information(this, "Quest Accepted", "You have accepted: " + item->text());
    } else {
        QMessageBox::warning(this, "Cannot Accept", "You cannot accept that quest now.");
    }
}

void GuildsDialog::on_completeQuestButton_clicked()
{
    auto *item = questsListWidget->currentItem();
    if (!item) {
        QMessageBox::warning(this, "No Quest", "Select a quest first.");
        return;
    }
    QString guildName = guildsListWidget->currentItem()->text();
    if (guildName.startsWith("* ")) guildName.remove(0, 2);
    const QString questId = item->data(Qt::UserRole).toString();
    Character& c = gameStateManager::instance()->getPartyMember(0);
    if (!c.completeGuildQuest(guildName, questId)) {
        QMessageBox::warning(this, "Not Accepted", "Accept the quest before completing it.");
        return;
    }
    // Grant rewards.
    int rewardGold = 0, rewardXp = 0;
    QString rewardSpell;
    for (const GuildQuest& q : guildQuests(guildName)) {
        if (q.id == questId) { rewardGold = q.rewardGold; rewardXp = q.rewardXp; rewardSpell = q.rewardSpell; break; }
    }
    gameStateManager::instance()->addPartyGold(rewardGold);
    c.addExperience(rewardXp);
    gameStateManager::instance()->logGuildAction(QString("Completed guild quest '%1' in the %2 (reward %3 gold, %4 xp).")
        .arg(item->text()).arg(guildName).arg(rewardGold).arg(rewardXp));
    QString msg = QString("Quest complete: %1\nReward: %2 gold, %3 xp.")
        .arg(item->text()).arg(rewardGold).arg(rewardXp);
    if (!rewardSpell.isEmpty()) msg += "\n(Spell reward " + rewardSpell + " via guild progression.)";
    updateQuestsList();
    QMessageBox::information(this, "Quest Complete", msg);
}
