#include "ConfinementDialog.h"
#include "../core/gameStateManager.h"
#include "core/CityDialogSize.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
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
    connect(bindButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::renewCompanionBind);
    connect(identifyGneButton, &QPushButton::clicked, this, &ConfinementAndHoldingDialog::identifyCompanionGNE);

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
    QHBoxLayout *mainLayout = new QHBoxLayout(this);
    mainLayout->setSpacing(20);

    goldLabel = new QLabel(this);
    QFont goldFont = goldLabel->font();
    goldFont.setBold(true);
    goldLabel->setFont(goldFont);
    QHBoxLayout *goldHeaderLayout = new QHBoxLayout();
    goldHeaderLayout->addWidget(goldLabel);
    goldHeaderLayout->addStretch();
    mainLayout->addLayout(goldHeaderLayout);

    mainLayout->addWidget(createLeftColumn());
    mainLayout->addWidget(createRightColumn());
}

QWidget* ConfinementAndHoldingDialog::createLeftColumn()
{
    QWidget *container = new QWidget(this);
    QVBoxLayout *leftColLayout = new QVBoxLayout(container);
    leftColLayout->setContentsMargins(0, 0, 0, 0);

    // --- Group Box: Bind Companions ---
    QGroupBox *bindGroup = new QGroupBox("Bind Companions", container);
    QVBoxLayout *bindLayout = new QVBoxLayout(bindGroup);
    bindCompLineEdit = new QLineEdit(bindGroup);
    bindCostLineEdit = new QLineEdit(bindGroup);
    bindButton = new QPushButton("Bind", bindGroup);

    bindLayout->addWidget(new QLabel("Comp.", bindGroup));
    bindLayout->addWidget(bindCompLineEdit);
    bindLayout->addWidget(new QLabel("Cost", bindGroup));
    bindLayout->addWidget(bindCostLineEdit);
    bindLayout->addWidget(bindButton);
    leftColLayout->addWidget(bindGroup);

    // --- Group Box: Identify & Realign Companions ---
    QGroupBox *identifyGroup = new QGroupBox("Identify & Realign Companions", container);
    QVBoxLayout *identifyLayout = new QVBoxLayout(identifyGroup);
    
    identifyCompLineEdit = new QLineEdit(identifyGroup);
    identifyValueLineEdit = new QLineEdit(identifyGroup);
    identifyValueLineEdit->setReadOnly(true);

    identifyLayout->addWidget(new QLabel("Comp.", identifyGroup));
    identifyLayout->addWidget(identifyCompLineEdit);
    identifyLayout->addWidget(new QLabel("Value", identifyGroup));
    identifyLayout->addWidget(identifyValueLineEdit);

    // Buttons layout
    QHBoxLayout *identifyButtonsLayout = new QHBoxLayout();
    identifyGneButton = new QPushButton("GNE", identifyGroup);

    int buttonWidth = 60;
    identifyGneButton->setFixedWidth(buttonWidth);

    identifyButtonsLayout->addStretch();
    identifyButtonsLayout->addWidget(identifyGneButton);
    identifyButtonsLayout->addStretch();
    
    identifyLayout->addLayout(identifyButtonsLayout);
    
    leftColLayout->addWidget(identifyGroup);

    // --- Group Box: Your Companions (list of owned companions + sell from list) ---
    QGroupBox *yourCompanionsGroup = new QGroupBox("Your Companions", container);
    QVBoxLayout *yourCompanionsLayout = new QVBoxLayout(yourCompanionsGroup);

    companionsListWidget = new QListWidget(yourCompanionsGroup);
    companionsListWidget->setFont(font());
    companionsListWidget->setMaximumHeight(160); // keep the dialog compact; list scrolls internally
    yourCompanionsLayout->addWidget(companionsListWidget);

    QHBoxLayout *yourCompanionsButtonsLayout = new QHBoxLayout();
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

    yourCompanionsButtonsLayout->addWidget(new QLabel("Qty:", yourCompanionsGroup));
    yourCompanionsButtonsLayout->addWidget(sellQuantitySpin);
    yourCompanionsButtonsLayout->addStretch();
    yourCompanionsButtonsLayout->addWidget(sellSelectedCompanionButton);
    yourCompanionsButtonsLayout->addWidget(companionInfoButton);
    yourCompanionsButtonsLayout->addWidget(idSelectedCompanionButton);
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
    const QString name = bindCompLineEdit->text().trimmed();
    if (name.isEmpty())
        return;

    gameStateManager* gsm = gameStateManager::instance();
    // Renew cost: use the entered cost if set, otherwise the market price.
    bool costOk = false;
    int cost = bindCostLineEdit->text().trimmed().toInt(&costOk);
    if (!costOk || cost <= 0)
        cost = monsterBuyCost(name);

    if (!gsm->renewCompanionBind(name, cost)) {
        QMessageBox::warning(this, "Not enough gold",
            QStringLiteral("Renewing bind for %1 costs %2 gold.").arg(name).arg(cost));
        return;
    }

    bindCompLineEdit->clear();
    bindCostLineEdit->clear();
    populateStockList(); // refresh owned counts
    qDebug() << "Renewed bind:" << name << "cost" << cost;
    QMessageBox::information(this, "Bind renewed",
        QStringLiteral("Bind renewed for %1 at %2 gold.\nBind level: 100")
            .arg(name).arg(cost));
}

void ConfinementAndHoldingDialog::identifyCompanionGNE()
{
    const QString name = identifyCompLineEdit->text().trimmed();
    if (name.isEmpty())
        return;

    const int value = monsterBuyCost(name);
    identifyValueLineEdit->setText(QStringLiteral("G N E value: %1 g").arg(value));
    QMessageBox::information(this, "G N E",
        QStringLiteral("%1\nGold value (G N E): %2 gold.").arg(name).arg(value));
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
        auto *item = new QListWidgetItem(
            QStringLiteral("%1   (x%2)   sell: %3 g").arg(name).arg(count).arg(value),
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
        return;
    }
    const QString name = sel.first()->data(Qt::UserRole).toString();
    sellSelectedCompanionButton->setEnabled(true);
    companionInfoButton->setEnabled(true);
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

    const QString name = sel.first()->data(Qt::UserRole).toString();
    const int value = monsterBuyCost(name);
    QMessageBox::information(this, "Companion Info",
        QStringLiteral("%1\n\n%2\n\nBuy: %3 gold | Sell: %4 gold | Owned: %5")
            .arg(name, monsterStatsText(name)).arg(value).arg(monsterSellValue(name))
            .arg(gameStateManager::instance()->ownedCompanionCount(name)));
}

void ConfinementAndHoldingDialog::idSelectedCompanion()
{
    const QList<QListWidgetItem*> sel = companionsListWidget->selectedItems();
    if (sel.isEmpty()) {
        QMessageBox::warning(this, "Nothing selected",
            "Select a companion in Your Companions to identify.");
        return;
    }

    const QString name = sel.first()->data(Qt::UserRole).toString();
    const int value = monsterBuyCost(name);
    QMessageBox::information(this, "ID - Companion",
        QStringLiteral("%1\n\n%2\n\nBuy: %3 gold | Sell: %4 gold | Owned: %5")
            .arg(name, monsterStatsText(name)).arg(value).arg(monsterSellValue(name))
            .arg(gameStateManager::instance()->ownedCompanionCount(name)));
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
