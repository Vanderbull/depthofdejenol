#include "GeneralStore.h"
#include "core/CityDialogSize.h"
#include "src/core/game_resources.h"
#include "src/core/GoldSinks.h"
#include "src/items/ItemDatabase.h"
#include "src/journal_dialog/JournalDialog.h"
#include <QDebug>

// Find the index of an item by name in a QList<HeldItem>, or -1.
static int findItemByName(const QList<HeldItem>& items, const QString& name) {
    for (int i = 0; i < items.size(); ++i) {
        if (items[i].name == name) return i;
    }
    return -1;
}

// Create a HeldItem from an item name, resolving the ID from the database.
static HeldItem makeHeldItem(const QString& name, bool identified = true) {
    HeldItem item;
    item.name = name;
    item.identified = identified;
    // A fresh item carries a full stack of charges. Without this a bought item
    // has M4ED4 == 0, and the first use/eat decrements it below zero and removes
    // the item immediately (one portion, not a stack).
    item.M4ED4 = 1;
    if (const ItemDef* def = ItemDatabase::instance().byName(name)) {
        item.M4E97 = static_cast<int16_t>(def->id);
        if (def->charges > 0) item.M4ED4 = static_cast<int16_t>(def->charges);
    }
    return item;
}

// Clean item name stored on an inventory row (index in Qt::UserRole, clean
// name in Qt::UserRole+1; the row text may append a " (N)" charge suffix).
static QString inventoryCleanName(const QListWidgetItem* it)
{
    const QString n = it->data(Qt::UserRole + 1).toString();
    return n.isEmpty() ? it->text() : n;
}

GeneralStore::GeneralStore(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("General Store");
    applyCityDialogSize(this);
    setupUi();
    setupStyling();
    loadItemsFromCsv("src/general_store/items.csv");
    populateShopItems();
    populateHeroCombo();
    populatePlayerInventory();
    updateCharacterHeader();
    // --- Frame Timer Setup (~60 FPS update cycle) ---
    m_frameTimer = new QTimer(this);
    connect(m_frameTimer, &QTimer::timeout, this, &GeneralStore::updateFrame);
    m_frameTimer->start(16); // ~60 FPS (1000ms / 60 ≈ 16.6ms)
}

void GeneralStore::setupUi()
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    // --- Top Bar: Character Status & Gold ---
    QHBoxLayout *topHeaderLayout = new QHBoxLayout();
    m_heroLabel = new QLabel("Hero:", this);
    m_heroLabel->setStyleSheet("font-weight: bold; font-size: 14px;");

    m_heroCombo = new QComboBox(this);
    m_heroCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_heroCombo->setMinimumWidth(220);

    m_goldLabel = new QLabel("Gold: 0 GP", this);
    m_goldLabel->setStyleSheet("font-weight: bold; font-size: 14px;");

    topHeaderLayout->addWidget(m_heroLabel);
    topHeaderLayout->addWidget(m_heroCombo);
    topHeaderLayout->addStretch();
    topHeaderLayout->addWidget(m_goldLabel);
    mainLayout->addLayout(topHeaderLayout);
    // --- Main Content Area: Shop (Left) vs Player Inventory (Right) ---
    QHBoxLayout *contentLayout = new QHBoxLayout();
    // Shop Section
    QVBoxLayout *shopLayout = new QVBoxLayout();
    QLabel *shopTitle = new QLabel("<b>Store Items</b>", this);
    m_shopTable = new QTableWidget(0, 3, this);
    m_shopTable->setHorizontalHeaderLabels({"Item", "Type", "Price"});
    // Item stretches to fill the panel; Type/Price are content-sized. Stats/effects
    // are shown in the detail pane on selection, so there is no separate column.
    m_shopTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_shopTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_shopTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);

    m_shopTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_shopTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_shopTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

    shopLayout->addWidget(shopTitle);
    shopLayout->addWidget(m_shopTable);
    // Player Inventory Section
    QVBoxLayout *inventoryLayout = new QVBoxLayout();
    QLabel *inventoryTitle = new QLabel("<b>Your Inventory</b>", this);
    m_playerInventoryList = new QListWidget(this);
    //    m_playerInventoryList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_playerInventoryList->setSelectionMode(QAbstractItemView::ExtendedSelection);

    inventoryLayout->addWidget(inventoryTitle);
    inventoryLayout->addWidget(m_playerInventoryList);

    // Equal stretch: shop list and player inventory split 50/50.
    contentLayout->addLayout(shopLayout, 1);
    contentLayout->addLayout(inventoryLayout, 1);
    mainLayout->addLayout(contentLayout, 3);
    // --- Item Details / Inspection Box ---
    m_itemDetailsText = new QTextEdit(this);
    m_itemDetailsText->setReadOnly(true);
    m_itemDetailsText->setMaximumHeight(80);
    m_itemDetailsText->setPlaceholderText("Select an item from store or inventory to inspect its properties...");
    mainLayout->addWidget(m_itemDetailsText);
    // --- Action Button Row ---
    QHBoxLayout *buttonLayout = new QHBoxLayout();

    m_buyButton = new QPushButton("Buy Item", this);
    m_sellButton = new QPushButton("Sell Item", this);
    m_identifyButton = new QPushButton("Identify (50 GP)", this);
    m_uncurseButton = new QPushButton("Uncurse (100 GP)", this);
    m_combineButton = new QPushButton(QString("Combine Items (%1 GP)").arg(GoldSinks::combineCost()), this);

    buttonLayout->addWidget(m_buyButton);
    buttonLayout->addWidget(m_sellButton);
    buttonLayout->addWidget(m_identifyButton);
    buttonLayout->addWidget(m_uncurseButton);
    buttonLayout->addWidget(m_combineButton);

    // Exit button, pinned to the lower-right corner of the action row
    m_exitButton = new QPushButton("Exit", this);
    buttonLayout->addStretch();
    buttonLayout->addWidget(m_exitButton);
    connect(m_exitButton, &QPushButton::clicked, this, &QDialog::reject);
    mainLayout->addLayout(buttonLayout);

    // --- Signal Connections ---
    connect(m_shopTable, &QTableWidget::itemSelectionChanged, this, &GeneralStore::onShopSelectionChanged);
    connect(m_shopTable, &QTableWidget::cellDoubleClicked, this, &GeneralStore::buySelectedItem);

    connect(m_playerInventoryList, &QListWidget::itemSelectionChanged, this, &GeneralStore::onPlayerInventorySelectionChanged);
    connect(m_playerInventoryList, &QListWidget::itemDoubleClicked, this, &GeneralStore::sellSelectedItem);

    connect(m_buyButton, &QPushButton::clicked, this, &GeneralStore::buySelectedItem);
    connect(m_sellButton, &QPushButton::clicked, this, &GeneralStore::sellSelectedItem);
    connect(m_identifyButton, &QPushButton::clicked, this, &GeneralStore::identifySelectedItem);
    connect(m_uncurseButton, &QPushButton::clicked, this, &GeneralStore::uncurseSelectedItem);
    connect(m_combineButton, &QPushButton::clicked, this, &GeneralStore::combineSelectedItems);
    connect(m_heroCombo, &QComboBox::currentIndexChanged, this, &GeneralStore::onHeroChanged);
}

void GeneralStore::setupStyling()
{
    // Apply cohesive dark fantasy store styling
    setStyleSheet(
        "QDialog { background-color: #2B2B2B; color: #E0E0E0; }"
        "QTableWidget, QListWidget, QTextEdit { background-color: #1E1E1E; color: #DCDCDC; border: 1px solid #444; gridline-color: #333; }"
        "QHeaderView::section { background-color: #3C3F41; color: #FFFFFF; padding: 4px; border: 1px solid #444; }"
        "QPushButton { background-color: #3C3F41; color: #FFFFFF; border: 1px solid #555; padding: 6px 12px; border-radius: 3px; font-weight: bold; }"
        "QPushButton:hover { background-color: #4C5052; border-color: #FFD700; }"
        "QPushButton:disabled { background-color: #2A2A2A; color: #666; border-color: #333; }"
        "QComboBox { background-color: #3C3F41; color: #FFFFFF; border: 1px solid #555; padding: 4px 8px; border-radius: 3px; }"
        "QComboBox:hover { border-color: #FFD700; }"
        "QComboBox QAbstractItemView { background-color: #1E1E1E; color: #DCDCDC; selection-background-color: #4C5052; border: 1px solid #555; }"
    );
}

void GeneralStore::updateFrame()
{
    updateCharacterHeader();
}

void GeneralStore::updateCharacterHeader()
{
    auto *gsm = gameStateManager::instance();
    const int heroIdx = selectedHeroIndex();
    const int bankIdx = (heroIdx >= 0) ? heroIdx : gsm->getActiveCharacterIndex();
    m_goldLabel->setText(QString("Gold: %1 GP (Bank: %2 GP)")
                             .arg(gsm->getGold())
                             .arg(gsm->getBankGold(bankIdx)));
}

int GeneralStore::selectedHeroIndex() const
{
    return m_heroCombo ? m_heroCombo->currentIndex() : -1;
}

void GeneralStore::onHeroChanged(int /*index*/)
{
    updateCharacterHeader();
    populatePlayerInventory();
    m_itemDetailsText->clear();
}

void GeneralStore::populateHeroCombo()
{
    auto *gsm = gameStateManager::instance();
    const QList<Character> &party = gsm->getPC();
    const int previous = m_heroCombo->currentIndex();
    m_heroCombo->blockSignals(true);
    m_heroCombo->clear();
    for (int i = 0; i < party.size(); ++i) {
        const Character &c = party.at(i);
        m_heroCombo->addItem(QString("%1 (%2 Lvl %3)")
                                 .arg(c.name).arg(c.race).arg(c.level), i);
    }
    int target = previous;
    if (target < 0 || target >= party.size())
        target = gsm->getCurrentCharacterIndex();
    if (target < 0 || target >= party.size())
        target = party.isEmpty() ? -1 : 0;
    m_heroCombo->setCurrentIndex(target);
    m_heroCombo->blockSignals(false);
}
void GeneralStore::loadItemsFromCsv(const QString& filePath)
{
    m_availableShopItems.clear();
    // 1. Try loading from global game state manager first
    QList<QVariantMap> globalItems = gameStateManager::instance()->itemData();
    if (!globalItems.isEmpty()) {
        m_availableShopItems = globalItems;
        return;
    }
    // 2. Read from CSV file directly
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Failed to open CSV file:" << filePath << "- Loading fallback items.";

        m_availableShopItems = {
            {{"name", "Healing Potion"}, {"type", "Consumable"}, {"cost", 25}, {"desc", "Restores 20 HP."}, {"stats", "+20 HP"}},
            {{"name", "Iron Longsword"}, {"type", "Weapon"},     {"cost", 150}, {"desc", "Standard issue blade."}, {"stats", "+5 Atk"}},
            {{"name", "Leather Armor"},  {"type", "Armor"},      {"cost", 100}, {"desc", "Light protection."},     {"stats", "+2 AC"}},
            {{"name", "Rations"},        {"type", "Food"},       {"cost", 5},   {"desc", "Sustained food supply."}, {"stats", "None"}}
        };
        return;
    }

    QTextStream in(&file);

    auto parseCsvLine = [](const QString& line) -> QStringList {
        QStringList fields;
        QString currentField;
        bool inQuotes = false;

        for (int i = 0; i < line.length(); ++i) {
            QChar ch = line.at(i);
            if (ch == '"') {
                inQuotes = !inQuotes;
            } else if (ch == ',' && !inQuotes) {
                fields.append(currentField.trimmed());
                currentField.clear();
            } else {
                currentField.append(ch);
            }
        }
        fields.append(currentField.trimmed());
        return fields;
    };

    if (in.atEnd()) return;
    QString headerLine = in.readLine();
    QStringList headers = parseCsvLine(headerLine);

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;

        QStringList values = parseCsvLine(line);
        QVariantMap itemMap;

        for (int i = 0; i < headers.size() && i < values.size(); ++i) {
            // Convert headers to lowercase to avoid case-sensitivity bugs ("Cost" vs "cost")
            QString key = headers[i].trimmed().toLower();
            QString val = values[i].trimmed();

            // Handle price / cost column variations
            if (key == "cost" || key == "price" || key == "gp" || key.contains("cost") || key.contains("price")) {
                // Strip non-digit characters (e.g. "150 GP" or "$150" -> "150")
                QString digitsOnly = val;
                digitsOnly.remove(QRegularExpression("[^0-9]"));

                bool ok;
                int costVal = digitsOnly.toInt(&ok);
                // Store under both "cost" and "price" to ensure compatibility
                itemMap["cost"] = ok ? costVal : 0;
                itemMap["price"] = ok ? costVal : 0;
            } else {
                itemMap[key] = val;
            }
        }

        if (!itemMap.isEmpty()) {
            m_availableShopItems.append(itemMap);
        }
    }

    file.close();
}

void GeneralStore::populateShopItems()
{
    m_shopTable->setRowCount(0);

    for (int i = 0; i < m_availableShopItems.size(); ++i) {
        const QVariantMap& item = m_availableShopItems[i];
        m_shopTable->insertRow(i);

        QString name = item.value("name").toString();
        // MDATA3 stores `type` as a number; show the readable name instead.
        QString type = item.value("typeName").toString();
        if (type.isEmpty()) {
            if (const ItemDef* def = ItemDatabase::instance().byName(name)) {
                type = def->typeName();
            } else {
                type = item.value("type").toString();
            }
        }
        // Flexible price lookup
        int cost = 0;
        if (item.contains("cost")) {
            cost = item.value("cost").toInt();
        } else if (item.contains("price")) {
            cost = item.value("price").toInt();
        } else if (item.contains("gp")) {
            cost = item.value("gp").toInt();
        }
        // Create table items (stats/effects are shown in the detail pane on
        // selection, so there is no separate stats column).
        QTableWidgetItem *nameItem  = new QTableWidgetItem(name);
        QTableWidgetItem *typeItem  = new QTableWidgetItem(type);
        QTableWidgetItem *costItem  = new QTableWidgetItem(QString("%1 GP").arg(cost));

        costItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        // Store entire QVariantMap in UserRole on the primary item
        nameItem->setData(Qt::UserRole, item);
        nameItem->setIcon(GameResources::entityIcon(name, "")); // items: no specific art -> generic

        m_shopTable->setItem(i, 0, nameItem);
        m_shopTable->setItem(i, 1, typeItem);
        m_shopTable->setItem(i, 2, costItem);
    }
}

void GeneralStore::populatePlayerInventory()
{
    m_playerInventoryList->clear();
    const int heroIdx = selectedHeroIndex();
    if (heroIdx < 0) return;
    const auto &party = gameStateManager::instance()->getPC();
    if (heroIdx >= party.size()) return;
    const Character &current = party.at(heroIdx);
    for (int idx = 0; idx < current.inventory.size(); ++idx) {
        const HeldItem& item = current.inventory[idx];
        // Show the charge count for charged items (potions/scrolls/wands/orbs/
        // charged rings-amulets) so half-used ones are easy to spot. The clean
        // name is stored separately (the row text is not the identity — sell/
        // identify/uncurse and reselects use the stored values).
        QString label = item.name;
        if (const ItemDef* def = ItemDatabase::instance().byId(item.M4E97)) {
            if (def->charges > 0)
                label += QString(" (%1)").arg(item.M4ED4);
        }
        QListWidgetItem* it = new QListWidgetItem(label);
        it->setIcon(GameResources::entityIcon(item.name, ""));
        it->setData(Qt::UserRole, idx);             // inventory index (combine)
        it->setData(Qt::UserRole + 1, item.name);   // clean name (sell/identify/uncurse)
        m_playerInventoryList->addItem(it);
    }
}

void GeneralStore::onShopSelectionChanged()
{
    int row = m_shopTable->currentRow();
    if (row < 0 || row >= m_shopTable->rowCount()) return;

    m_playerInventoryList->clearSelection();
    // Retrieve the item map stored in Qt::UserRole from column 0
    QTableWidgetItem *nameItemWidget = m_shopTable->item(row, 0);
    if (!nameItemWidget) return;

    QVariantMap item = nameItemWidget->data(Qt::UserRole).toMap();
    if (item.isEmpty()) return;
    // Standard headers to exclude from dynamic stat listing
    static const QSet<QString> headerKeys = {
        "name", "type", "cost", "price", "gp"
    };

    QString name = item.value("name").toString();
    QString type = item.value("typeName").toString();
    if (type.isEmpty()) {
        if (const ItemDef* def = ItemDatabase::instance().byName(name)) {
            type = def->typeName();
        } else {
            type = item.value("type").toString();
        }
    }
    int cost = item.contains("cost") ? item.value("cost").toInt() : item.value("price").toInt();
    // Build html string for description and stats
    QString html = QString("<b>%1</b> (%2) — <b>Price: %3 GP</b><br>").arg(name, type).arg(cost);
    // Add description first if present
    if (item.contains("desc") && !item["desc"].toString().isEmpty()) {
        html += QString("<i>%1</i><br>").arg(item["desc"].toString());
    }
    // Collect all remaining stats from the CSV
    QStringList extraStats;
    for (auto it = item.constBegin(); it != item.constEnd(); ++it) {
        QString key = it.key();
        // Skip standard header fields and desc (handled above)
        if (headerKeys.contains(key) || key == "desc") continue;

        QString valueStr = it.value().toString().trimmed();
        if (valueStr.isEmpty()) continue;
        // Capitalize the stat key for clean display (e.g. "atk" -> "Atk")
        QString capitalizedKey = key;
        if (!capitalizedKey.isEmpty()) {
            capitalizedKey[0] = capitalizedKey[0].toUpper();
        }

        extraStats.append(QString("<b>%1:</b> %2").arg(capitalizedKey, valueStr));
    }

    if (!extraStats.isEmpty()) {
        html += "<br><b>Stats:</b> " + extraStats.join(" | ");
    }

    m_itemDetailsText->setText(html);
}

void GeneralStore::onPlayerInventorySelectionChanged()
{
    QListWidgetItem *selected = m_playerInventoryList->currentItem();
    if (!selected) return;

    m_shopTable->clearSelection();
    QString itemName = inventoryCleanName(selected);
    QVariantMap stats = gameStateManager::instance()->getItemStats(itemName);

    if (!stats.isEmpty()) {
        m_itemDetailsText->setText(QString("<b>%1</b><br>Estimated Value: %2 GP")
                                       .arg(itemName)
                                       .arg(stats.value("price", 10).toLongLong() / 2));
    } else {
        m_itemDetailsText->setText(QString("<b>%1</b><br>Standard inventory item.").arg(itemName));
    }
}

void GeneralStore::buySelectedItem()
{
    int row = m_shopTable->currentRow();
    if (row < 0 || row >= m_availableShopItems.size()) return;

    const QVariantMap& item = m_availableShopItems[row];
    int cost = 0;
    if (item.contains("cost")) {
        cost = item.value("cost").toInt();
    } else if (item.contains("price")) {
        cost = item.value("price").toInt();
    } else if (item.contains("gp")) {
        cost = item.value("gp").toInt();
    }

    QString itemName = item["name"].toString();

    const int activeIdx = selectedHeroIndex();
    if (activeIdx < 0) return;

    // All purchases use party gold exclusively
    if (!gameStateManager::instance()->spendGold(cost)) {
        QMessageBox::warning(this, "Insufficient Gold",
            QString("You do not have enough gold to purchase this item. Cost: %1 GP, Party gold: %2 GP.")
                .arg(cost).arg(gameStateManager::instance()->getGold()));
        return;
    }

    gameStateManager::instance()->addItemToCharacter(activeIdx, makeHeldItem(itemName));

    updateCharacterHeader();
    populatePlayerInventory();
}

void GeneralStore::sellSelectedItem()
{
    QListWidgetItem *selected = m_playerInventoryList->currentItem();
    if (!selected) return;

    QString itemName = inventoryCleanName(selected);
    const int activeIdx = selectedHeroIndex();
    if (activeIdx < 0) return;
    const auto &party = gameStateManager::instance()->getPC();
    if (activeIdx >= party.size()) return;
    Character current = party.at(activeIdx);

    int itemIdx = findItemByName(current.inventory, itemName);
    if (itemIdx >= 0) {
        current.inventory.removeAt(itemIdx);
        gameStateManager::instance()->setCharacterInventory(activeIdx, current.inventory);

        int sellValue = gameStateManager::instance()->getItemStats(itemName).value("price", 10).toLongLong() / 2;
        if (sellValue <= 0) sellValue = 5;

        gameStateManager::instance()->updateCharacterGold(activeIdx, sellValue, true);

        updateCharacterHeader();
        populatePlayerInventory();
        m_itemDetailsText->clear();
    }
}

void GeneralStore::identifySelectedItem()
{
    // 1. Ensure an item from the player's inventory is selected
    QListWidgetItem *selectedItem = m_playerInventoryList->currentItem();
    if (!selectedItem) {
        QMessageBox::information(this, "Identify Item", "Please select an item from your inventory to identify.");
        return;
    }
    QString rawItemName = inventoryCleanName(selectedItem);
    const int activeIdx = selectedHeroIndex();
    if (activeIdx < 0) return;
    const auto &party = gameStateManager::instance()->getPC();
    if (activeIdx >= party.size()) return;
    Character current = party.at(activeIdx);
    // 2. Check if the item is already identified
    // (Assuming unidentified items follow a naming convention or meta-property)
    if (!rawItemName.startsWith("Unidentified") && !rawItemName.contains("?")) {
        QMessageBox::information(this, "Identify Item", "This item has already been identified!");
        return;
    }
    // 3. Gold Verification (e.g., standard fee of 50 GP)
    const qulonglong identifyFee = GoldSinks::identificationCost();

    if (gameStateManager::instance()->getGold() < static_cast<int>(identifyFee)) {
        // Handle insufficient gold
        QMessageBox::warning(this, "Insufficient Gold", 
                             QString("You need %1 GP to identify an item. You only have %2 GP.")
                             .arg(identifyFee)
                             .arg(gameStateManager::instance()->getGold()));
        return;
    }

    // Deduct from party gold (single source of truth)
    gameStateManager::instance()->spendGold(static_cast<int>(identifyFee));

    // 4. Resolve the true item identity
    QVariantMap itemStats = gameStateManager::instance()->getItemStats(rawItemName);
    QString identifiedName = itemStats.value("trueName").toString();
    if (identifiedName.isEmpty()) {
        identifiedName = rawItemName;
        identifiedName.remove("Unidentified ").remove("?");
    }

    int itemIdx = findItemByName(current.inventory, rawItemName);
    if (itemIdx >= 0) {
        current.inventory[itemIdx].name = identifiedName;
        current.inventory[itemIdx].identified = true;
        gameStateManager::instance()->setCharacterInventory(activeIdx, current.inventory);
    }
    // 6. Refresh UI Views & Show Outcome
    updateCharacterHeader();
    populatePlayerInventory();
    // Reselect the renamed item in the list (it stayed at inventory index itemIdx).
    if (itemIdx >= 0 && itemIdx < m_playerInventoryList->count())
        m_playerInventoryList->setCurrentItem(m_playerInventoryList->item(itemIdx));
    // Update inspection pane and notify player
    m_itemDetailsText->setText(QString("<b>Identified: %1</b><br>%2")
                                   .arg(identifiedName)
                                   .arg(itemStats.value("desc", "The true nature of this item has been revealed.").toString()));

    QMessageBox::information(this, "Item Identified", 
                             QString("The shopkeeper inspects the item...\n\nIt is a %1!").arg(identifiedName));

    JournalDialog::addEntry(QStringLiteral("Exploration"),
        QStringLiteral("Identified %1 (fee %2 gold)").arg(identifiedName).arg(identifyFee));
}
void GeneralStore::uncurseSelectedItem()
{
    // 1. Ensure an item from the player's inventory is selected
    QListWidgetItem *selectedItem = m_playerInventoryList->currentItem();
    if (!selectedItem) {
        QMessageBox::information(this, "Uncurse Item", "Please select an item from your inventory to uncurse.");
        return;
    }
    QString rawItemName = inventoryCleanName(selectedItem);
    const int activeIdx = selectedHeroIndex();
    if (activeIdx < 0) return;
    const auto &party = gameStateManager::instance()->getPC();
    if (activeIdx >= party.size()) return;
    Character current = party.at(activeIdx);
    // 2. Query item metadata to check for cursed status
    QVariantMap itemStats = gameStateManager::instance()->getItemStats(rawItemName);
    bool isCursed = itemStats.value("cursed", false).toBool() || rawItemName.contains("Cursed", Qt::CaseInsensitive);

    if (!isCursed) {
        QMessageBox::information(this, "Uncurse Item", "This item does not appear to be cursed!");
        return;
    }
    // 3. Gold Verification (standard uncurse fee via GoldSinks)
    const qulonglong uncurseFee = GoldSinks::uncurseCost();

    if (gameStateManager::instance()->getGold() < static_cast<int>(uncurseFee)) {
        // Handle insufficient gold
        QMessageBox::warning(this, "Insufficient Gold", 
                             QString("The uncurse ritual costs %1 GP. You only have %2 GP.")
                             .arg(uncurseFee)
                             .arg(gameStateManager::instance()->getGold()));
        return;
    }

    // Deduct uncurse fee from party gold (single source of truth)
    gameStateManager::instance()->spendGold(static_cast<int>(uncurseFee));

    // 4. Resolve uncursed item name
    // Check if itemStats defines a clean name, otherwise strip "Cursed " prefix
    QString uncursedName = itemStats.value("uncursedName").toString();
    if (uncursedName.isEmpty()) {
        uncursedName = rawItemName;
        uncursedName.remove("Cursed ", Qt::CaseInsensitive);
        uncursedName.remove("(Cursed)", Qt::CaseInsensitive);
        uncursedName = uncursedName.trimmed();
    }
    // 5. Update Inventory in Game State
    int itemIdx = findItemByName(current.inventory, rawItemName);
    if (itemIdx >= 0) {
        current.inventory[itemIdx].name = uncursedName;
        gameStateManager::instance()->setCharacterInventory(activeIdx, current.inventory);
    }
    // 6. Refresh UI Views & Show Outcome
    updateCharacterHeader();
    populatePlayerInventory();
    // Reselect the cleansed item in the list (it stayed at inventory index itemIdx).
    if (itemIdx >= 0 && itemIdx < m_playerInventoryList->count())
        m_playerInventoryList->setCurrentItem(m_playerInventoryList->item(itemIdx));
    // Update details pane and notify player
    m_itemDetailsText->setText(QString("<b>Cleansed: %1</b><br>The dark aura surrounding this item has dissipated.")
                                   .arg(uncursedName));

    QMessageBox::information(this, "Curse Lifted", 
                             QString("The shopkeeper recites an incantation...\n\nThe dark magic binding %1 has been lifted!")
                             .arg(rawItemName));

    JournalDialog::addEntry(QStringLiteral("Exploration"),
        QStringLiteral("Lifted the curse on %1 (fee %2 gold)").arg(uncursedName).arg(uncurseFee));
}
void GeneralStore::combineSelectedItems()
{
    QList<QListWidgetItem*> selectedItems = m_playerInventoryList->selectedItems();
    if (selectedItems.size() != 2) {
        QMessageBox::information(this, "Combine Items",
            "Select exactly two items to combine (hold Ctrl or Shift to select two).");
        return;
    }

    const int activeIdx = selectedHeroIndex();
    if (activeIdx < 0) return;
    const auto &party = gameStateManager::instance()->getPC();
    if (activeIdx >= party.size()) return;
    Character current = party.at(activeIdx);

    // Resolve the exact inventory entries (populatePlayerInventory stores the
    // inventory index in Qt::UserRole — needed so duplicate names don't pick
    // the wrong charge stack).
    int idx1 = selectedItems[0]->data(Qt::UserRole).toInt();
    int idx2 = selectedItems[1]->data(Qt::UserRole).toInt();
    if (idx1 == idx2 || idx1 < 0 || idx2 < 0 ||
        idx1 >= current.inventory.size() || idx2 >= current.inventory.size()) {
        QMessageBox::warning(this, "Combine Failed", "Could not resolve the selected items.");
        return;
    }
    const HeldItem a = current.inventory[idx1];
    const HeldItem b = current.inventory[idx2];

    // Rule: must be identical — same item (id), alignment, and identified status.
    if (a.M4E97 != b.M4E97 || a.M4EA1 != b.M4EA1 ||
        a.identified != b.identified || a.name != b.name) {
        QMessageBox::warning(this, "Cannot Combine",
            "Only identical items can be combined (same name, alignment, and identified status).");
        return;
    }
    // Rule: only charged items (potions/scrolls/wands/orbs/charged rings-amulets).
    // Non-charged equipment (swords/armor) has no charges and cannot be combined
    // into upgraded versions.
    const ItemDef* def = ItemDatabase::instance().byId(a.M4E97);
    if (!def || def->charges <= 0) {
        QMessageBox::warning(this, "Cannot Combine",
            "Only charged items (potions, scrolls, wands, orbs, charged rings/amulets) can be "
            "combined; non-charged equipment cannot.");
        return;
    }
    // Both must still have charges to merge.
    if (a.M4ED4 <= 0 || b.M4ED4 <= 0) {
        QMessageBox::warning(this, "Cannot Combine",
            "Both items must have charges remaining to combine.");
        return;
    }
    // Charge cap (~99): refuse if the sum would exceed it, so no charges are
    // silently wasted. (def->charges is the item's count, not a max — the rules'
    // example of two 3-charge potions -> 6 requires a higher cap.)
    constexpr int kChargeCap = 99;
    const int combinedCharges = a.M4ED4 + b.M4ED4;
    if (combinedCharges > kChargeCap) {
        QMessageBox::warning(this, "Cannot Combine",
            QString("Combining would exceed the charge cap of %1 (current: %2 + %3).")
                .arg(kChargeCap).arg(a.M4ED4).arg(b.M4ED4));
        return;
    }
    // Rule: costs a small gold fee (like Identify/Uncurse), from party gold.
    const int fee = GoldSinks::combineCost();
    if (gameStateManager::instance()->getGold() < fee) {
        QMessageBox::warning(this, "Insufficient Gold",
            QString("You need %1 GP to combine items. You only have %2 GP.")
                .arg(fee).arg(gameStateManager::instance()->getGold()));
        return;
    }
    gameStateManager::instance()->spendGold(fee);

    // Merge: one item with the summed charges (same id/alignment/identified/name).
    HeldItem merged = a;
    merged.M4ED4 = static_cast<int16_t>(combinedCharges);
    // Remove the two originals (high index first), then append the merged item.
    const int hi = qMax(idx1, idx2);
    const int lo = qMin(idx1, idx2);
    current.inventory.removeAt(hi);
    current.inventory.removeAt(lo);
    current.inventory.append(merged);
    gameStateManager::instance()->setCharacterInventory(activeIdx, current.inventory);

    // Refresh UI & highlight the merged item.
    populatePlayerInventory();
    // The merged item is appended last, so it is the last row.
    if (m_playerInventoryList->count() > 0)
        m_playerInventoryList->setCurrentItem(m_playerInventoryList->item(m_playerInventoryList->count() - 1));
    m_itemDetailsText->setText(QString(
        "<b>Combined: %1</b><br>%2 + %3 charges -> %4 charges (fee %5 GP).")
        .arg(merged.name).arg(a.M4ED4).arg(b.M4ED4).arg(merged.M4ED4).arg(fee));

    QMessageBox::information(this, "Combine Success",
        QString("You combined two %1 items (%2 + %3 charges) into one with %4 charges.\nFee: %5 GP.")
            .arg(merged.name).arg(a.M4ED4).arg(b.M4ED4).arg(merged.M4ED4).arg(fee));
}
