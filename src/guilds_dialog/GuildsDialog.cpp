#include <QListWidget>
#include "GuildsDialog.h"
#include "core/CityDialogSize.h"
#include "src/core/GoldSinks.h"
#include "core/CityHeader.h"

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
    statsLabel->setStyleSheet("border: 1px solid black; padding: 5px; background-color: black; color: white;"); // Simulating the box
    statsLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    tooLowLabel = new QLabel("<font color='red'>Your natural stats are too low to join!</font>");
    tooLowLabel->setStyleSheet("font-style: italic;"); // Italicize as in the image
    partyLabel = new QLabel("<b><font color='red'>Party</font></b>", this);
    partyStatusList = new QListWidget(this);
    partyStatusList->setMaximumHeight(120);
    partyStatusList->setToolTip("Click a party member to switch the active character.");
    // Layout for left side buttons
    QVBoxLayout *leftButtonLayout = new QVBoxLayout();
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
    leftLayout->addWidget(partyLabel);
    leftLayout->addWidget(partyStatusList);
    // 6.2f: rank + benefits display for the selected guild/level.
    leftLayout->addStretch(1); // Push content upwards
    leftLayout->addLayout(leftButtonLayout);
    // --- Right Side Widgets ---
    guildsLabel = new QLabel("<b><font color='red'>Guilds</font></b>");
    guildsListWidget = new QListWidget();
    refreshGuildList();
    readGuildLogButton = new QPushButton("Read Guild Log");
    visitButton = new QPushButton("Visit");
    exitButton = new QPushButton("Exit");
    // Layout for right side buttons
    QVBoxLayout *rightButtonLayout = new QVBoxLayout();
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
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(new CityHeader("Guild - 'Where heroes go'", this, true));

    QHBoxLayout *columnsLayout = new QHBoxLayout();
    columnsLayout->addLayout(leftLayout, 1); // Give left side more stretch
    columnsLayout->addSpacing(20); // Space between left and right columns
    columnsLayout->addLayout(rightLayout, 1);
    mainLayout->addLayout(columnsLayout);
    // --- Connect Signals and Slots ---
    setupConnections();
    // --- Set Initial Guild Selection based on Game State ---
    setInitialGuildSelection();
    updatePartyPanel();
    // ... after UI setup ...
    hasPassedVisitCheck = false;
}

void GuildsDialog::setupConnections()
{
    // Left side button connections
    // Right side button connections
    connect(readGuildLogButton, &QPushButton::clicked, this, &GuildsDialog::on_readGuildLogButton_clicked);
    connect(visitButton, &QPushButton::clicked, this, &GuildsDialog::on_visitButton_clicked);
    connect(exitButton, &QPushButton::clicked, this, &GuildsDialog::on_exitButton_clicked);
    connect(guildsListWidget, &QListWidget::itemSelectionChanged, this, &GuildsDialog::on_guildsListWidget_itemSelectionChanged);
    // 6.2f: quests.
    connect(acceptQuestButton, &QPushButton::clicked, this, &GuildsDialog::on_acceptQuestButton_clicked);
    connect(completeQuestButton, &QPushButton::clicked, this, &GuildsDialog::on_completeQuestButton_clicked);
    connect(questsListWidget, &QListWidget::itemSelectionChanged, this, &GuildsDialog::on_questsListWidget_itemSelectionChanged);
    connect(partyStatusList, &QListWidget::itemClicked, this, &GuildsDialog::on_partyStatusList_itemClicked);
}
/**
 * @brief Retrieves the current character's guild from gameStateManager, marks it with a '*' and selects it.
 */
void GuildsDialog::setInitialGuildSelection()
{
    refreshGuildList();
    QString currentGuildName = gameStateManager::instance()->getGameValue("CurrentCharacterGuild").toString();
    if (currentGuildName.isEmpty()) return;
    for (int i = 0; i < guildsListWidget->count(); ++i) {
        QListWidgetItem *item = guildsListWidget->item(i);
        QString itemText = item->text();
        if (itemText.startsWith("* ")) itemText.remove(0, 2);
        int levelMark = itemText.indexOf(" (Lv ");
        if (levelMark >= 0) itemText.truncate(levelMark);
        if (itemText == currentGuildName) {
            guildsListWidget->setCurrentItem(item);
            break;
        }
    }
}

void GuildsDialog::refreshGuildList()
{
    if (!guildsListWidget) return;
    gameStateManager* gsm = gameStateManager::instance();
    if (!gsm) return;
    const int idx = qBound(0, gsm->getCurrentCharacterIndex(), gsm->getPartyMembers().size() - 1);
    Character& c = gsm->getPartyMember(idx);
    QString current = c.primaryGuildName();
    // The game's current guild is authoritative for the active member.
    const QString activeGuild = gsm->getGameValue("CurrentCharacterGuild").toString();
    if (!activeGuild.isEmpty() && c.guildLevel(activeGuild) > 0) current = activeGuild;

    guildsListWidget->clear();
    for (const QString& guild : GameConstants::GUILD_NAMES) {
        const int lvl = c.guildLevel(guild);
        QString text = guild;
        text += QString(" (Lv %1)").arg(lvl);
        if (guild == current) text = "* " + text;
        guildsListWidget->addItem(text);
    }
}
// --- Implementation of Slots ---
void GuildsDialog::on_partyStatusList_itemClicked(QListWidgetItem* item)
{
    if (!item) return;
    const int idx = item->data(Qt::UserRole).toInt();
    if (idx < 0) return;
    gameStateManager::instance()->setCurrentCharacterIndex(idx);
    refreshGuildList();
    updatePartyPanel();
}

void GuildsDialog::updatePartyPanel()
{
    if (!partyStatusList) return;
    partyStatusList->clear();

    gameStateManager* gsm = gameStateManager::instance();
    if (!gsm) return;
    const auto& members = gsm->getPartyMembers();
    const int active = gsm->getCurrentCharacterIndex();

    for (int i = 0; i < members.size(); ++i) {
        const Character& c = members[i];
        const bool isActive = (i == active);
        QString hpText;
        if (c.hp > 0) hpText = QString("%1/%2").arg(c.hp).arg(c.maxHp);
        else hpText = "DEAD";
        const QString levelText = (c.level > 0) ? QString("Lv %1").arg(c.level) : "Lv 1";
        const QString guildName = (i == active)
            ? [gsm, &c] {
                QString g = gsm->getGameValue("CurrentCharacterGuild").toString();
                return (!g.isEmpty() && c.guildLevel(g) > 0) ? g : c.primaryGuildName();
              }()
            : c.primaryGuildName();
        const int guildLevel = guildName.isEmpty() ? 0 : c.guildLevel(guildName);
        QString text = QString("%1%2 — %3 — Guild: %4%5")
                           .arg(isActive ? QStringLiteral("▶ ") : QString())
                           .arg(c.name)
                           .arg(hpText)
                           .arg(guildName.isEmpty() ? QStringLiteral("None") : guildName)
                           .arg(guildLevel > 0 ? QString(" (Lv %1)").arg(guildLevel)
                                               : QStringLiteral(" (Lv 0)"));
        QListWidgetItem* item = new QListWidgetItem(text);
        item->setData(Qt::UserRole, i);
        QColor color = (c.hp > 0) ? QColor(Qt::green) : QColor(Qt::red);
        item->setForeground(color);
        partyStatusList->addItem(item);
    }
}


void GuildsDialog::on_expInfoButton_clicked()
{
    // Removed: exp info is no longer exposed in the guild dialog.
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
    const int levelMark = guildName.indexOf(" (Lv ");
    if (levelMark >= 0) guildName.truncate(levelMark);

    // The active/selected party member is the one whose guild changes.
    const int memberIdx = gsm->getCurrentCharacterIndex();
    Character& c = gsm->getPartyMember(memberIdx);
    if (memberIdx < 0) return;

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
        // Join/switch the selected party member's primary guild.
        c.joinGuild(guildName);
        gsm->setGameValue("CurrentCharacterGuild", guildName);
        gsm->logGuildAction(QString("%1 visited/joined the %2.").arg(c.name, guildName));
        refreshGuildList();
        updatePartyPanel();
        gsm->logGuildAction("Visited " + guildName + ". Requirements met.");
        QMessageBox::information(this, "Welcome",
            "The Guildmaster welcomes " + c.name + " to the " + guildName + "!");
    } else {
        tooLowLabel->show();
        hasPassedVisitCheck = false;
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
    // Clean selection marker and level suffix if present
    if (guildName.startsWith("* ")) guildName.remove(0, 2);
    const int levelMark = guildName.indexOf(" (Lv ");
    if (levelMark >= 0) guildName.truncate(levelMark);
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
    // 6.2f: refresh rank/benefits + quests for the new selection.
    updateRankAndBenefits();
    updateQuestsList();
}

GuildsDialog::~GuildsDialog() {}

// --- 6.2f: guild rank/benefits + quests ---

void GuildsDialog::updateRankAndBenefits()
{
    // Rank/benefits text removed; keep the slot for future use.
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
    gameStateManager::instance()->addGold(rewardGold);
    c.addExperience(rewardXp);
    gameStateManager::instance()->logGuildAction(QString("Completed guild quest '%1' in the %2 (reward %3 gold, %4 xp).")
        .arg(item->text()).arg(guildName).arg(rewardGold).arg(rewardXp));
    QString msg = QString("Quest complete: %1\nReward: %2 gold, %3 xp.")
        .arg(item->text()).arg(rewardGold).arg(rewardXp);
    if (!rewardSpell.isEmpty()) msg += "\n(Spell reward " + rewardSpell + " via guild progression.)";
    updateQuestsList();
    QMessageBox::information(this, "Quest Complete", msg);
}
