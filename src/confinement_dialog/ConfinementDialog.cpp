#include "ConfinementDialog.h"
#include "../core/gameStateManager.h"
#include "core/CityDialogSize.h"
#include "core/GameConstants.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QMessageBox>
#include <QDebug>
#include <QFontDatabase>
#include <QSpacerItem>
#include <QRegularExpressionMatch>
#include <QVariantMap>

ConfinementAndHoldingDialog::ConfinementAndHoldingDialog(QWidget *parent)
    : QDialog(parent)
{
    applyThemeAndWindowSettings();
    setupUi();
    initializeGameState();
    populateStockList();
    connectSignalsAndSlots();
}

void ConfinementAndHoldingDialog::applyThemeAndWindowSettings()
{
    setWindowTitle("Confinement & Holding");
    applyCityDialogSize(this);

    QFont fixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    fixedFont.setPointSize(10);
    setFont(fixedFont);
}

void ConfinementAndHoldingDialog::initializeGameState()
{
    gameStateManager* gsm = gameStateManager::instance();
    
    // A dungeon exit yields a ghost hound — the player now owns it.
    if (gsm->getGameValue("GhostHoundPending").toBool()) {
        gsm->addOwnedCompanion(QStringLiteral("Ghost hound"), 1);
        gsm->setGameValue("GhostHoundPending", false);
    }
}

void ConfinementAndHoldingDialog::populateStockList()
{
    gameStateManager* gsm = gameStateManager::instance();
    buyCreatureListWidget->clear();

    // The shop is a catalog of EVERY monster in the game (MDATA5), each with a
    // market price and the player's current owned count.
    const QList<QVariantMap> monsters = gsm->getMonsterData();
    auto addEntry = [this, gsm](const QString& name) {
        const int cost = monsterBuyCost(name);
        const int owned = gsm->ownedCompanionCount(name);
        QListWidgetItem* item = new QListWidgetItem(
            QStringLiteral("%1   %2   (owned %3)").arg(name, QString::number(cost)).arg(owned));
        buyCreatureListWidget->addItem(item);
        item->setData(Qt::UserRole, name);
        item->setData(Qt::UserRole + 1, cost);
    };

    for (const QVariantMap& m : monsters)
        addEntry(m.value("name").toString());

    // The ghost hound is a special dungeon-exit companion; ensure it is offered.
    bool ghostFound = false;
    for (const QVariantMap& m : monsters) {
        if (m.value("name").toString() == QLatin1String("Ghost hound")) { ghostFound = true; break; }
    }
    if (!ghostFound)
        addEntry(QStringLiteral("Ghost hound"));

    populateCompanionsList(); // keep the Your Companions list in sync
    updateGoldLabel(); // refresh the party-gold header
}

void ConfinementAndHoldingDialog::updateGoldLabel()
{
    goldLabel->setText(QStringLiteral("Party Gold: %1").arg(gameStateManager::instance()->getPartyGold()));
}

void ConfinementAndHoldingDialog::connectSignalsAndSlots()
{
    // Left Column Connections
    connect(bindSelectedCompanionButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::renewCompanionBind);
    connect(realignSelectedCompanionButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::realignSelectedCompanion);
    connect(healSelectedCompanionButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::healSelectedCompanion);

    // Right Column Connections
    connect(buyButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::buyCompanion);
    connect(buyInfoButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::showCompanionInfo);

    // Search & List Selection
    connect(searchLineEdit, &QLineEdit::textChanged, this, &ConfinementAndHoldingDialog::searchCompanion); 
    connect(buyCreatureListWidget, &QListWidget::itemSelectionChanged, this, &ConfinementAndHoldingDialog::updateBuyFieldsFromList);

    // Your Companions list selection + sell/info
    connect(companionsListWidget, &QListWidget::itemSelectionChanged, this, &ConfinementAndHoldingDialog::updateCompanionsSelection);
    connect(sellSelectedCompanionButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::sellSelectedCompanion);
    connect(companionInfoButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::showSelectedCompanionInfo);
    connect(idSelectedCompanionButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::idSelectedCompanion);

    // Exit
    connect(exitButton, &QPushButton::clicked, this, &QDialog::accept);
}

void ConfinementAndHoldingDialog::setupUi()
{
    // Gold as a full-width header bar on top, then the two columns side by side.
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);

    goldLabel = new QLabel(this);
    QFont goldFont = goldLabel->font();
    goldFont.setBold(true);
    goldLabel->setFont(goldFont);
    QHBoxLayout *goldHeaderLayout = new QHBoxLayout();
    goldHeaderLayout->addWidget(goldLabel);
    goldHeaderLayout->addStretch();
    mainLayout->addLayout(goldHeaderLayout);

    QHBoxLayout *columnsLayout = new QHBoxLayout();
    columnsLayout->addWidget(createLeftColumn());
    columnsLayout->addWidget(createRightColumn());
    mainLayout->addLayout(columnsLayout);
}

QWidget* ConfinementAndHoldingDialog::createLeftColumn()
{
    QWidget *container = new QWidget(this);
    QVBoxLayout *leftColLayout = new QVBoxLayout(container);
    leftColLayout->setContentsMargins(0, 0, 0, 0);

    // --- Group Box: Your Companions (list of owned companions + sell from list) ---
    QGroupBox *yourCompanionsGroup = new QGroupBox("Your Companions", container);
    QVBoxLayout *yourCompanionsLayout = new QVBoxLayout(yourCompanionsGroup);

    companionsListWidget = new QListWidget(yourCompanionsGroup);
    companionsListWidget->setFont(font());
    companionsListWidget->setMinimumWidth(320); // extend the companion view wider
    companionsListWidget->setMaximumHeight(220); // show more rows; scrolls beyond that
    yourCompanionsLayout->addWidget(companionsListWidget);

    QGridLayout *yourCompanionsButtonsLayout = new QGridLayout();
    sellQuantitySpin = new QSpinBox(yourCompanionsGroup);
    sellQuantitySpin->setMinimum(1);
    sellQuantitySpin->setMaximum(9999);
    sellQuantitySpin->setValue(1);
    sellQuantitySpin->setToolTip("How many of the selected companion to sell.");
    sellSelectedCompanionButton = new QPushButton("Sell Selected", yourCompanionsGroup);
    sellSelectedCompanionButton->setEnabled(false);
    companionInfoButton = new QPushButton("Info", yourCompanionsGroup);
    companionInfoButton->setEnabled(false);
    idSelectedCompanionButton = new QPushButton("ID", yourCompanionsGroup);
    idSelectedCompanionButton->setEnabled(false);
    bindSelectedCompanionButton = new QPushButton("Bind", yourCompanionsGroup);
    bindSelectedCompanionButton->setEnabled(false);
    realignSelectedCompanionButton = new QPushButton("Realign", yourCompanionsGroup);
    realignSelectedCompanionButton->setEnabled(false);
    healSelectedCompanionButton = new QPushButton("Heal", yourCompanionsGroup);
    healSelectedCompanionButton->setEnabled(false);

    // Grid: row 0 = Qty + Sell, row 1 = per-selected actions (shared columns keep them aligned).
    yourCompanionsButtonsLayout->addWidget(new QLabel("Qty:", yourCompanionsGroup), 0, 0);
    yourCompanionsButtonsLayout->addWidget(sellQuantitySpin, 0, 1);
    yourCompanionsButtonsLayout->addWidget(sellSelectedCompanionButton, 0, 2, 1, 2);
    yourCompanionsButtonsLayout->addWidget(companionInfoButton, 1, 0);
    yourCompanionsButtonsLayout->addWidget(idSelectedCompanionButton, 1, 1);
    yourCompanionsButtonsLayout->addWidget(bindSelectedCompanionButton, 1, 2);
    yourCompanionsButtonsLayout->addWidget(realignSelectedCompanionButton, 1, 3);
    yourCompanionsButtonsLayout->addWidget(healSelectedCompanionButton, 1, 4);

    yourCompanionsLayout->addLayout(yourCompanionsButtonsLayout);

    leftColLayout->addWidget(yourCompanionsGroup);
    leftColLayout->addStretch();

    return container;
}

QWidget* ConfinementAndHoldingDialog::createRightColumn()
{
    QWidget *container = new QWidget(this);
    QVBoxLayout *rightColLayout = new QVBoxLayout(container);
    rightColLayout->setContentsMargins(0, 0, 0, 0);

    QGroupBox *buyGroup = new QGroupBox("Buy Companions", container);
    QVBoxLayout *buyLayout = new QVBoxLayout(buyGroup);

    // G N E Header
    QHBoxLayout *gneHeaderLayout = new QHBoxLayout();
    gneHeaderLayout->addItem(new QSpacerItem(300, 1, QSizePolicy::Fixed, QSizePolicy::Minimum));
    gneLabel = new QLabel("G N E", buyGroup);
    QFont boldFont = gneLabel->font();
    boldFont.setBold(true);
    gneLabel->setFont(boldFont);
    gneHeaderLayout->addWidget(gneLabel);
    buyLayout->addLayout(gneHeaderLayout);

    // List & Fields
    buyCreatureListWidget = new QListWidget(buyGroup);
    buyCreatureListWidget->setFont(font());
    buyCompanionLineEdit = new QLineEdit(buyGroup);
    buyCompanionLineEdit->setReadOnly(true);
    buyCostLineEdit = new QLineEdit(buyGroup);
    buyCostLineEdit->setReadOnly(true);

    buyLayout->addWidget(buyCreatureListWidget);
    buyLayout->addWidget(new QLabel("Companion", buyGroup));
    buyLayout->addWidget(buyCompanionLineEdit);
    buyLayout->addWidget(new QLabel("Cost", buyGroup));
    buyLayout->addWidget(buyCostLineEdit);

    // Buy Buttons
    QHBoxLayout *buyButtonsLayout = new QHBoxLayout();
    buyButton = new QPushButton("BUY", buyGroup);
    buyButton->setEnabled(false);
    buyInfoButton = new QPushButton("INFO", buyGroup);
    buyInfoButton->setEnabled(false);

    buyButtonsLayout->addStretch();
    buyButtonsLayout->addWidget(buyButton);
    buyButtonsLayout->addWidget(buyInfoButton);
    buyLayout->addLayout(buyButtonsLayout);

    buyLayout->addWidget(new QLabel("Search for What?", buyGroup));
    searchLineEdit = new QLineEdit(buyGroup);
    buyLayout->addWidget(searchLineEdit);
    rightColLayout->addWidget(buyGroup);
    rightColLayout->addStretch();

    // Exit Button
    exitButton = new QPushButton("Exit", container);
    QHBoxLayout *exitButtonLayout = new QHBoxLayout();
    exitButtonLayout->addStretch();
    exitButtonLayout->addWidget(exitButton);
    rightColLayout->addLayout(exitButtonLayout);

    return container;
}

void ConfinementAndHoldingDialog::renewCompanionBind()
{
    const QList<QListWidgetItem*> sel = companionsListWidget->selectedItems();
    if (sel.isEmpty()) {
        QMessageBox::warning(this, "Nothing selected",
            "Select a companion in Your Companions to bind.");
        return;
    }

    const QString name = sel.first()->data(Qt::UserRole).toString();
    if (name.isEmpty())
        return;

    gameStateManager* gsm = gameStateManager::instance();
    // Renew cost = the market buy price for the selected companion.
    const int cost = monsterBuyCost(name);
    if (!gsm->renewCompanionBind(name, cost)) {
        QMessageBox::warning(this, "Not enough gold",
            QStringLiteral("Renewing bind for %1 costs %2 gold.")
                .arg(name).arg(cost));
        return;
    }

    populateStockList(); // refresh owned counts + bind level
    qDebug() << "Renewed bind:" << name << "cost" << cost;
    QMessageBox::information(this, "Bind renewed",
        QStringLiteral("Bind renewed for %1 at %2 gold.\nBind level: 100")
            .arg(name).arg(cost));
}

void ConfinementAndHoldingDialog::realignSelectedCompanion()
{
    const QList<QListWidgetItem*> sel = companionsListWidget->selectedItems();
    if (sel.isEmpty()) {
        QMessageBox::warning(this, "Nothing selected",
            "Select a companion in Your Companions to realign.");
        return;
    }

    const QString name = sel.first()->data(Qt::UserRole).toString();
    if (name.isEmpty())
        return;

    gameStateManager* gsm = gameStateManager::instance();
    const QString charAlign = gsm->getGameValue("CurrentCharacterAlignment").toString();
    const QString effectiveChar = charAlign.isEmpty() ? QStringLiteral("Neutral") : charAlign;
    const QString oldAlign = gsm->getCompanionAlignment(name);
    if (oldAlign == effectiveChar) {
        QMessageBox::information(this, "Realign",
            QStringLiteral("%1 is already %2 (matches your alignment).").arg(name, effectiveChar));
        return;
    }

    gsm->setCompanionAlignment(name, effectiveChar);
    populateStockList(); // refresh list + info with the new alignment
    qDebug() << "Realigned" << name << ":" << oldAlign << "->" << effectiveChar;
    QMessageBox::information(this, "Realigned",
        QStringLiteral("%1 realigned from %2 to %3 (your alignment).")
            .arg(name, oldAlign, effectiveChar));
}

QString ConfinementAndHoldingDialog::companionAlignmentText(const QString& name) const
{
    gameStateManager* gsm = gameStateManager::instance();
    const QString align = gsm->getCompanionAlignment(name);
    const QString charAlign = gsm->getGameValue("CurrentCharacterAlignment").toString();
    const QString effectiveChar = charAlign.isEmpty() ? QStringLiteral("Neutral") : charAlign;
    if (align == effectiveChar)
        return QStringLiteral("align: %1").arg(align);
    return QStringLiteral("align: %1 (clashes with %2)").arg(align, effectiveChar);
}

int ConfinementAndHoldingDialog::monsterMaxHp(const QString& name) const
{
    return gameStateManager::instance()->companionMaxHp(name);
}

QString ConfinementAndHoldingDialog::companionHealthText(const QString& name) const
{
    gameStateManager* gsm = gameStateManager::instance();
    const int maxHp = monsterMaxHp(name);
    const int storedHp = gsm->getCompanionHp(name);
    const int curHp = (storedHp < 0) ? maxHp : storedHp;
    const uint status = gsm->getCompanionStatus(name);

    QString statusStr;
    auto appendFlag = [&statusStr, status](uint flag, const QString& label) {
        if (status & flag)
            statusStr = statusStr.isEmpty() ? label : statusStr + QStringLiteral(" + ") + label;
    };
    appendFlag(static_cast<uint>(GameConstants::Poisoned), QStringLiteral("poisoned"));
    appendFlag(static_cast<uint>(GameConstants::Blinded), QStringLiteral("blinded"));
    appendFlag(static_cast<uint>(GameConstants::OnFire), QStringLiteral("on fire"));
    appendFlag(static_cast<uint>(GameConstants::Snared), QStringLiteral("snared"));
    if (statusStr.isEmpty())
        statusStr = QStringLiteral("clean");

    QString text = QStringLiteral("hp: %1/%2").arg(curHp).arg(maxHp);
    if (curHp < maxHp || status != 0)
        text += QStringLiteral(" (%1)").arg(statusStr);
    return text;
}

void ConfinementAndHoldingDialog::healSelectedCompanion()
{
    const QList<QListWidgetItem*> sel = companionsListWidget->selectedItems();
    if (sel.isEmpty()) {
        QMessageBox::warning(this, "Nothing selected",
            "Select a companion in Your Companions to heal.");
        return;
    }

    const QString name = sel.first()->data(Qt::UserRole).toString();
    if (name.isEmpty())
        return;

    gameStateManager* gsm = gameStateManager::instance();
    const int maxHp = monsterMaxHp(name);
    const int storedHp = gsm->getCompanionHp(name);
    const int curHp = (storedHp < 0) ? maxHp : storedHp;
    const uint status = gsm->getCompanionStatus(name);

    if (curHp >= maxHp && status == 0) {
        QMessageBox::information(this, "Heal",
            QStringLiteral("%1 is already at full health with no status conditions.").arg(name));
        return;
    }

    gsm->healCompanion(name, maxHp);
    populateStockList(); // refresh list + info
    qDebug() << "Healed companion:" << name << "from" << curHp << "to" << maxHp;
    QMessageBox::information(this, "Healed",
        QStringLiteral("%1 healed to full HP (%2) and status conditions cured.")
            .arg(name).arg(maxHp));
}

void ConfinementAndHoldingDialog::populateCompanionsList()
{
    gameStateManager* gsm = gameStateManager::instance();
    companionsListWidget->clear();

    const QMap<QString, int> owned = gsm->getOwnedCompanions();
    for (auto it = owned.cbegin(); it != owned.cend(); ++it) {
        const QString name = it.key();
        const int count = it.value();
        const int value = monsterSellValue(name);
        const int bind = gsm->getCompanionBindLevel(name);
        auto *item = new QListWidgetItem(
            QStringLiteral("%1   (x%2)   sell: %3 g   bind: %4/100   %5   %6")
                .arg(name).arg(count).arg(value).arg(bind)
                .arg(companionAlignmentText(name)).arg(companionHealthText(name)),
            companionsListWidget);
        item->setData(Qt::UserRole, name);       // companion name
        item->setData(Qt::UserRole + 1, count);  // owned count
        item->setData(Qt::UserRole + 2, value);  // sell value each
    }
    updateCompanionsSelection(); // keep sell/info buttons coherent
}

void ConfinementAndHoldingDialog::updateCompanionsSelection()
{
    const QList<QListWidgetItem*> sel = companionsListWidget->selectedItems();
    if (sel.isEmpty()) {
        sellSelectedCompanionButton->setEnabled(false);
        companionInfoButton->setEnabled(false);
        idSelectedCompanionButton->setEnabled(false);
        bindSelectedCompanionButton->setEnabled(false);
        realignSelectedCompanionButton->setEnabled(false);
        healSelectedCompanionButton->setEnabled(false);
        return;
    }
    const QString name = sel.first()->data(Qt::UserRole).toString();
    sellSelectedCompanionButton->setEnabled(true);
    companionInfoButton->setEnabled(true);
    idSelectedCompanionButton->setEnabled(true);
    bindSelectedCompanionButton->setEnabled(true);
    realignSelectedCompanionButton->setEnabled(true);
    healSelectedCompanionButton->setEnabled(true);
    if (sellQuantitySpin)
        sellQuantitySpin->setMaximum(qMax(1, gameStateManager::instance()->ownedCompanionCount(name)));
}

void ConfinementAndHoldingDialog::sellSelectedCompanion()
{
    const QList<QListWidgetItem*> sel = companionsListWidget->selectedItems();
    if (sel.isEmpty()) {
        QMessageBox::warning(this, "Nothing selected",
            "Select a companion in Your Companions to sell.");
        return;
    }

    const QString name = sel.first()->data(Qt::UserRole).toString();
    gameStateManager* gsm = gameStateManager::instance();
    const int owned = gsm->ownedCompanionCount(name);
    const int qty = sellQuantitySpin ? sellQuantitySpin->value() : 1;
    if (qty < 1)
        return;
    if (qty > owned) {
        QMessageBox::warning(this, "Not enough owned",
            QStringLiteral("You own only %1 of %2.").arg(owned).arg(name));
        return;
    }

    const int valueEach = monsterSellValue(name);
    const int total = valueEach * qty;
    gsm->addGold(total, -1);
    gsm->removeOwnedCompanion(name, qty);
    populateStockList(); // refreshes both the buy catalog and the Your Companions list
    qDebug() << "Sold" << qty << "of" << name << "for" << total;
    QMessageBox::information(this, "Companions sold",
        QStringLiteral("Sold %1 x %2 for %3 gold.\nRemaining owned: %4")
            .arg(qty).arg(name).arg(total).arg(gsm->ownedCompanionCount(name)));
}

void ConfinementAndHoldingDialog::showSelectedCompanionInfo()
{
    const QList<QListWidgetItem*> sel = companionsListWidget->selectedItems();
    if (sel.isEmpty()) {
        QMessageBox::warning(this, "Nothing selected",
            "Select a companion in Your Companions to view info.");
        return;
    }
    showCompanionDetails(sel.first()->data(Qt::UserRole).toString(), "Companion Info");
}

void ConfinementAndHoldingDialog::idSelectedCompanion()
{
    const QList<QListWidgetItem*> sel = companionsListWidget->selectedItems();
    if (sel.isEmpty()) {
        QMessageBox::warning(this, "Nothing selected",
            "Select a companion in Your Companions to identify.");
        return;
    }
    showCompanionDetails(sel.first()->data(Qt::UserRole).toString(), "ID - Companion");
}

void ConfinementAndHoldingDialog::showCompanionDetails(const QString& name, const QString& title)
{
    const int value = monsterBuyCost(name);
    QMessageBox::information(this, title,
        QStringLiteral("%1\n\n%2\n\nBuy: %3 gold | Sell: %4 gold | Owned: %5 | Bind: %6/100 | %7 | %8")
            .arg(name, monsterStatsText(name)).arg(value).arg(monsterSellValue(name))
            .arg(gameStateManager::instance()->ownedCompanionCount(name))
            .arg(gameStateManager::instance()->getCompanionBindLevel(name))
            .arg(companionAlignmentText(name))
            .arg(companionHealthText(name)));
}

void ConfinementAndHoldingDialog::buyCompanion()
{
    const QString name = buyCompanionLineEdit->text().trimmed();
    if (name.isEmpty())
        return;

    gameStateManager* gsm = gameStateManager::instance();
    const int cost = monsterBuyCost(name);
    if (!gsm->spendPartyGold(cost)) {
        QMessageBox::warning(this, "Not enough gold",
            QStringLiteral("You need %1 gold to buy %2.").arg(cost).arg(name));
        return;
    }

    gsm->addOwnedCompanion(name, 1);
    populateStockList(); // refresh owned counts
    buyCompanionLineEdit->clear();
    buyCostLineEdit->clear();
    qDebug() << "Bought companion:" << name << "cost" << cost;
    QMessageBox::information(this, "Companion acquired",
        QStringLiteral("Bought %1 for %2 gold.\nOwned: %3")
            .arg(name).arg(cost).arg(gsm->ownedCompanionCount(name)));
}

void ConfinementAndHoldingDialog::showCompanionInfo()
{
    const QString name = buyCompanionLineEdit->text().trimmed();
    if (name.isEmpty())
        return;

    const int value = monsterBuyCost(name);
    QMessageBox::information(this, "Companion Info",
        QStringLiteral("%1\n\n%2\n\nBuy: %3 gold | Sell: %4 gold | Owned: %5")
            .arg(name, monsterStatsText(name)).arg(value).arg(monsterSellValue(name))
            .arg(gameStateManager::instance()->ownedCompanionCount(name)));
}

void ConfinementAndHoldingDialog::searchCompanion()
{
    QString searchText = searchLineEdit->text().trimmed();
    qDebug() << "Searching for: " << searchText;

    for (int i = 0; i < buyCreatureListWidget->count(); ++i) {
        QListWidgetItem *item = buyCreatureListWidget->item(i);
        bool matches = item->text().contains(searchText, Qt::CaseInsensitive);
        item->setHidden(!matches);
    }
}

void ConfinementAndHoldingDialog::updateBuyFieldsFromList()
{
    QList<QListWidgetItem*> selectedItems = buyCreatureListWidget->selectedItems();
    if (selectedItems.isEmpty()) {
        buyCompanionLineEdit->clear();
        buyCostLineEdit->clear();
        buyButton->setEnabled(false);
        buyInfoButton->setEnabled(false);
        return;
    }

    QListWidgetItem* selectedItem = selectedItems.first();
    const QString companionName = selectedItem->data(Qt::UserRole).toString().trimmed();
    bool costOk = false;
    const int companionCost = selectedItem->data(Qt::UserRole + 1).toInt(&costOk);

    if (companionName.isEmpty()) {
        // Fallback for items without data (should not occur with the catalog).
        const QString fullText = selectedItem->text().trimmed();
        QRegularExpression rx("^(.+?)\\s+(\\d+)\\s+");
        const QRegularExpressionMatch match = rx.match(fullText);
        if (match.hasMatch()) {
            buyCompanionLineEdit->setText(match.captured(1).trimmed());
            buyCostLineEdit->setText(match.captured(2));
        } else {
            buyCompanionLineEdit->setText(fullText);
            buyCostLineEdit->clear();
        }
    } else {
        buyCompanionLineEdit->setText(companionName);
        buyCostLineEdit->setText(costOk ? QString::number(companionCost)
                                        : QString::number(monsterBuyCost(companionName)));
    }
    qDebug() << "Selected: " << buyCompanionLineEdit->text() << ", Cost: " << buyCostLineEdit->text();
    buyButton->setEnabled(true);
    buyInfoButton->setEnabled(true);
}

QVariantMap ConfinementAndHoldingDialog::findMonster(const QString& name) const
{
    const QString want = name.trimmed();
    if (want.isEmpty())
        return QVariantMap();

    const QList<QVariantMap> monsters = gameStateManager::instance()->getMonsterData();
    for (const QVariantMap& m : monsters) {
        if (m.value("name").toString() == want)
            return m;
    }
    const QString wantLower = want.toLower();
    for (const QVariantMap& m : monsters) {
        if (m.value("name").toString().toLower() == wantLower)
            return m;
    }
    return QVariantMap();
}

int ConfinementAndHoldingDialog::monsterBuyCost(const QString& name) const
{
    const QVariantMap m = findMonster(name);
    if (!m.isEmpty()) {
        // MDATA5 goldFactor is the kill-gold factor; price a companion off it.
        const int goldFactor = m.value("goldFactor").toInt();
        return qMax(1, goldFactor) * 10;
    }
    // Special companion not present in MDATA5 (e.g. the dungeon-exit ghost hound).
    if (name == QLatin1String("Ghost hound"))
        return 75000;
    return 1000;
}

int ConfinementAndHoldingDialog::monsterSellValue(const QString& name) const
{
    // Shop margin: sell at half the buy price.
    return monsterBuyCost(name) / 2;
}

QString ConfinementAndHoldingDialog::monsterStatsText(const QString& name) const
{
    const QVariantMap m = findMonster(name);
    if (m.isEmpty())
        return QStringLiteral("%1 (special companion — no MDATA5 stats)").arg(name);
    return QStringLiteral("%1\nLevel: %2\nHits: %3\nAtk: %4\nDef: %5\nGold factor: %6")
        .arg(name)
        .arg(m.value("levelFound", m.value("level", 0)).toInt())
        .arg(m.value("hits", 0).toInt())
        .arg(m.value("att", 0).toInt())
        .arg(m.value("def", 0).toInt())
        .arg(m.value("goldFactor", 0).toInt());
}
