#include "BankDialog.h"
#include "core/CityDialogSize.h"
#include "TradeDialog.h"
#include "src/items/ItemDatabase.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QDebug>
#include <QStandardItem>

// --- Helper Methods to Read Gold from GSM (per-character, active character) ---
static int bankActiveCharIndex()
{
    int idx = gameStateManager::instance()->getGameValue("ActiveCharacterIndex").toInt();
    return idx < 0 ? 0 : idx;
}

// Pool every party member's on-hand gold into the active character's bank vault
// (spec pool_and_deposit). Each member's on-hand drains to zero; the sum lands
// in the active character's per-character bank balance.
static void poolPartyGoldToActiveBank(int active)
{
    gameStateManager* gsm = gameStateManager::instance();
    QVariantList party = gsm->getGameValue("Party").toList();
    int64_t total = 0;
    for (int idx = 0; idx < party.size(); ++idx) {
        int64_t g = gsm->getGold(idx);
        if (g > 0) {
            gsm->addGold(-static_cast<int>(g), idx);   // drain this member's on-hand
            total += g;
        }
    }
    if (total > 0)
        gsm->addBankGold(total, active);                // into the active character's vault
}

long long BankDialog::getPlayerGold()
{
    return gameStateManager::instance()->getGold(bankActiveCharIndex());
}

long long BankDialog::getBankedGold()
{
    return static_cast<long long>(gameStateManager::instance()->getBankGold(bankActiveCharIndex()));
}

int BankDialog::getFreeSlots()
{
    return gameStateManager::instance()->getGameValue("BankSlotsFree").toInt();
}

// --- Constructor ---
BankDialog::BankDialog(QWidget *parent) :
    QDialog(parent)
{
    setStyleSheet("QDialog { background-color: #1a1a1a; }");
    itemModel = new QStandardItemModel(this);
    playerItemModel = new QStandardItemModel(this);

    if (!gameStateManager::instance()->getGameValue("BankSlotsFree").isValid()) {
         gameStateManager::instance()->setGameValue("BankSlotsFree", QVariant::fromValue(24));
    }

    setupUi();
    createConnections();
    // Keep the account status in sync whenever gold values change in the GSM
    connect(gameStateManager::instance(), &gameStateManager::gameValueChanged,
            this, [this](const QString& key, const QVariant&) {
                if (key == "BankedGold" || key == "CurrentCharacterGold" || key == "PlayerGold") {
                    updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
                }
            });
    populatePlayerInventory();
    populateBankInventory();
    updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
}

void BankDialog::setupUi()
{
    setWindowTitle("Bank Deposit/Withdrawal");
    applyCityDialogSize(this);

    QGridLayout *mainLayout = new QGridLayout(this);

    // Row 0: Title
    QLabel *titleLabel = new QLabel("Welcome to the Bank!", this);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet("font-size: 16pt; font-weight: bold; color: #d4af37;");
    mainLayout->addWidget(titleLabel, 0, 0, 1, 5);

    // Row 1: Status
    statusLabel = new QLabel(this);
    statusLabel->setStyleSheet("font-weight: bold;");
    mainLayout->addWidget(statusLabel, 1, 0, 1, 5);

    // Row 2-4: Deposit/Withdraw Gold (left)
    QLabel *depositLabel = new QLabel("Deposit Gold:", this);
    mainLayout->addWidget(depositLabel, 2, 0, Qt::AlignLeft);
    depositLineEdit = new QLineEdit(this);
    depositLineEdit->setPlaceholderText("Enter amount...");
    mainLayout->addWidget(depositLineEdit, 3, 0);
    depositAllButton = new QPushButton("All", this);
    depositAllButton->setAutoDefault(false);
    depositAllButton->setDefault(false);
    mainLayout->addWidget(depositAllButton, 3, 1);

    QLabel *withdrawLabel = new QLabel("Withdraw Gold:", this);
    mainLayout->addWidget(withdrawLabel, 4, 0, Qt::AlignLeft);
    withdrawLineEdit = new QLineEdit(this);
    withdrawLineEdit->setPlaceholderText("Enter amount...");
    mainLayout->addWidget(withdrawLineEdit, 5, 0);
    withdrawAllButton = new QPushButton("All", this);
    withdrawAllButton->setAutoDefault(false);
    withdrawAllButton->setDefault(false);
    mainLayout->addWidget(withdrawAllButton, 5, 1);

    // --- NEW: Item Transfer Section (rows 2-9, cols 2-3) ---
    QLabel *itemTransferLabel = new QLabel("Item Transfer:", this);
    itemTransferLabel->setStyleSheet("font-weight: bold; font-size: 12pt;");
    mainLayout->addWidget(itemTransferLabel, 2, 2, 1, 2);

    // Player inventory list (left side of transfer)
    QLabel *playerInvLabel = new QLabel("Your Inventory", this);
    playerInvLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(playerInvLabel, 3, 2, 1, 1);
    playerListView = new QListView(this);
    playerListView->setModel(playerItemModel);
    playerListView->setSelectionMode(QAbstractItemView::SingleSelection);
    playerListView->setMinimumHeight(180);
    mainLayout->addWidget(playerListView, 4, 2, 4, 1);

    // Deposit / Withdraw buttons (middle)
    depositItemButton = new QPushButton(">> Deposit >>", this);
    depositItemButton->setAutoDefault(false);
    depositItemButton->setMinimumWidth(120);
    withdrawItemButton = new QPushButton("<< Withdraw <<", this);
    withdrawItemButton->setAutoDefault(false);
    withdrawItemButton->setMinimumWidth(120);

    QHBoxLayout *transferBtnLayout = new QHBoxLayout();
    transferBtnLayout->addStretch(1);
    transferBtnLayout->addWidget(depositItemButton);
    transferBtnLayout->addStretch(1);
    transferBtnLayout->addWidget(withdrawItemButton);
    transferBtnLayout->addStretch(1);
    mainLayout->addLayout(transferBtnLayout, 4, 3, 1, 1);

    // Bank vault list (right side of transfer)
    QLabel *bankInvLabel = new QLabel("Bank Vault", this);
    bankInvLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(bankInvLabel, 5, 3, 1, 1);
    itemListView = new QListView(this);
    itemListView->setModel(itemModel);
    itemListView->setSelectionMode(QAbstractItemView::SingleSelection);
    itemListView->setMinimumHeight(180);
    mainLayout->addWidget(itemListView, 6, 3, 4, 1);

    // Row 8-9: Party Options (left)
    QLabel *partyOptionsLabel = new QLabel("Party Actions:", this);
    mainLayout->addWidget(partyOptionsLabel, 7, 0, 1, 2);

    QHBoxLayout *partyHLayout1 = new QHBoxLayout();
    poolAndDepositButton = new QPushButton("Pool & Deposit", this);
    poolAndDepositButton->setAutoDefault(false);
    partyDepositButton = new QPushButton("Party Deposit", this);
    partyDepositButton->setAutoDefault(false);
    partyHLayout1->addWidget(poolAndDepositButton);
    partyHLayout1->addWidget(partyDepositButton);
    mainLayout->addLayout(partyHLayout1, 8, 0, 1, 2);

    partyPoolAndDepositButton = new QPushButton("Party Pool & Deposit", this);
    partyPoolAndDepositButton->setAutoDefault(false);
    mainLayout->addWidget(partyPoolAndDepositButton, 9, 0, 1, 2);

    // Row 9: Info and Exit (right)
    QHBoxLayout *bottomRightLayout = new QHBoxLayout();
    infoButton = new QPushButton("Trade Items", this);
    infoButton->setAutoDefault(false);
    exitButton = new QPushButton("Exit", this);
    exitButton->setAutoDefault(false);
    exitButton->setDefault(false);
    bottomRightLayout->addStretch(1);
    bottomRightLayout->addWidget(infoButton);
    bottomRightLayout->addWidget(exitButton);
    mainLayout->addLayout(bottomRightLayout, 9, 4);

    setLayout(mainLayout);
}

void BankDialog::createConnections()
{
    connect(depositAllButton, &QPushButton::clicked, this, &BankDialog::on_depositAllButton_clicked);
    connect(withdrawAllButton, &QPushButton::clicked, this, &BankDialog::on_withdrawAllButton_clicked);
    connect(depositLineEdit, &QLineEdit::editingFinished, this,
            [this](){ updateDepositValue(depositLineEdit->text()); });
    connect(withdrawLineEdit, &QLineEdit::editingFinished, this,
            [this](){ updateWithdrawValue(withdrawLineEdit->text()); });

    // Item transfer connections
    connect(depositItemButton, &QPushButton::clicked, this, &BankDialog::on_depositItemButton_clicked);
    connect(withdrawItemButton, &QPushButton::clicked, this, &BankDialog::on_withdrawItemButton_clicked);
    connect(itemListView->selectionModel(), &QItemSelectionModel::selectionChanged,
            this, &BankDialog::handleItemSelectionChanged);

    connect(poolAndDepositButton, &QPushButton::clicked, this, &BankDialog::on_poolAndDepositButton_clicked);
    connect(partyDepositButton, &QPushButton::clicked, this, &BankDialog::on_partyDepositButton_clicked);
    connect(partyPoolAndDepositButton, &QPushButton::clicked, this, &BankDialog::on_partyPoolAndDepositButton_clicked);
    connect(infoButton, &QPushButton::clicked, this, &BankDialog::on_infoButton_clicked);
    connect(exitButton, &QPushButton::clicked, this, &BankDialog::on_exitButton_clicked);
}

void BankDialog::updateAccountStatus(long long playerGold, long long bankGold, int freeSlots)
{
    QString statusText = QString("Your Wallet: **%L1 gold** | Bank Vault: **%L2 gold** | Slots Free: **%3**")
                             .arg(playerGold)
                             .arg(bankGold)
                             .arg(freeSlots);
    statusLabel->setText(statusText);
}

void BankDialog::populatePlayerInventory()
{
    playerItemModel->clear();
    gameStateManager* gsm = gameStateManager::instance();
    int activeIdx = gsm->getGameValue("ActiveCharacterIndex").toInt();
    QVariantList party = gsm->getGameValue("Party").toList();
    if (activeIdx >= 0 && activeIdx < party.size()) {
        QVariantMap character = party[activeIdx].toMap();
        if (character.contains("Inventory")) {
            QStringList inventory = character["Inventory"].toStringList();
            for (const QString& item : inventory) {
                playerItemModel->appendRow(new QStandardItem(item));
            }
        }
    }
}

void BankDialog::populateBankInventory()
{
    itemModel->clear();
    QList<HeldItem> bankItems = gameStateManager::instance()->getBankInventory();
    for (const HeldItem& item : bankItems) {
        itemModel->appendRow(new QStandardItem(item.name));
    }
}

void BankDialog::on_depositAllButton_clicked()
{
    int active = bankActiveCharIndex();
    long long onHand = getPlayerGold();
    long long amount = onHand;
    if (amount > 0) {
        gameStateManager::instance()->addGold(-static_cast<int>(amount), active);   // drain active on-hand
        gameStateManager::instance()->addBankGold(amount, active);                  // into active vault
        depositLineEdit->clear();
        QMessageBox::information(this, "Deposit All", QString("Deposited %L1 gold.").arg(amount));
        emit depositGold(amount);
        updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
    } else {
        QMessageBox::warning(this, "Deposit All", "You have no gold to deposit.");
    }
}

void BankDialog::on_withdrawAllButton_clicked()
{
    int active = bankActiveCharIndex();
    long long banked = getBankedGold();
    long long amount = banked;
    if (amount > 0) {
        gameStateManager::instance()->addBankGold(-static_cast<int>(amount), active);   // drain active vault
        gameStateManager::instance()->addGold(static_cast<int>(amount), active);          // into active on-hand
        withdrawLineEdit->clear();
        QMessageBox::information(this, "Withdraw All", QString("Withdrew %L1 gold.").arg(amount));
        emit withdrawGold(amount);
        updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
    } else {
        QMessageBox::warning(this, "Withdraw All", "Your vault has no gold to withdraw.");
    }
}

void BankDialog::on_poolAndDepositButton_clicked()
{
    int active = bankActiveCharIndex();
    long long before = getBankedGold();
    poolPartyGoldToActiveBank(active);
    long long banked = getBankedGold();
    long long deposited = banked - before;
    if (deposited > 0) {
        updateAccountStatus(getPlayerGold(), banked, getFreeSlots());
        QMessageBox::information(this, "Deposit Successful",
            QString("Pooled all party gold. Successfully deposited %L1 gold.").arg(deposited));
        emit depositGold(deposited);
    } else {
        QMessageBox::warning(this, "Deposit Failed", "The party has no gold to pool.");
    }
}

void BankDialog::on_partyDepositButton_clicked()
{
    gameStateManager* gsm = gameStateManager::instance();
    // Deposit every party member's carried items into the selected (active)
    // character's bank vault, mirroring the gold "Pool & Deposit". The bank is
    // per-character, so all pooled items land in the selected character's vault
    // (members[currentChar].bankInventory). Each member's inventory is drained.
    QVariantList party = gsm->getGameValue("Party").toList();
    QList<HeldItem> bankItems = gsm->getBankInventory();
    int deposited = 0;
    for (int idx = 0; idx < party.size(); ++idx) {
        QVariantMap character = party[idx].toMap();
        QList<HeldItem> memberItems;
        if (character.contains("Inventory")) {
            const QStringList& names = character["Inventory"].toStringList();
            for (const QString& name : names) {
                HeldItem hi;
                hi.name = name;
                if (const ItemDef* def = ItemDatabase::instance().byName(name))
                    hi.M4E97 = static_cast<int16_t>(def->id);
                memberItems.append(hi);
            }
        }
        bankItems.append(memberItems);
        deposited += memberItems.size();
        gsm->setCharacterInventory(idx, QList<HeldItem>());  // drain this member's inventory
    }
    gsm->setBankInventory(bankItems);
    populatePlayerInventory();
    populateBankInventory();
    updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
    QMessageBox::information(this, "Party Deposit",
        QString("Deposited %1 item(s) from the entire party into the selected character's bank vault.")
            .arg(deposited));
}

void BankDialog::on_partyPoolAndDepositButton_clicked()
{
    int active = bankActiveCharIndex();
    long long before = getBankedGold();
    poolPartyGoldToActiveBank(active);
    long long banked = getBankedGold();
    long long deposited = banked - before;
    if (deposited > 0) {
        updateAccountStatus(getPlayerGold(), banked, getFreeSlots());
        QMessageBox::information(this, "Party Deposit",
            QString("Pooled and deposited %L1 gold.").arg(deposited));
    } else {
        QMessageBox::warning(this, "Party Deposit", "You have no gold to pool.");
    }
}

void BankDialog::on_exitButton_clicked()
{
    reject();
}

void BankDialog::on_infoButton_clicked()
{
    TradeDialog tradeDialog(playerItemModel, itemModel, this);
    if (tradeDialog.exec() == QDialog::Accepted) {
        populatePlayerInventory();
        populateBankInventory();
        updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
    }
}

void BankDialog::updateDepositValue(const QString &text)
{
    bool ok;
    long long amount = text.toLongLong(&ok);
    int freeSlots = getFreeSlots();
    depositLineEdit->clear();
    if (ok && amount > 0) {
        int active = bankActiveCharIndex();
        long long onHand = getPlayerGold();
        if (amount <= onHand) {
            gameStateManager::instance()->addGold(-static_cast<int>(amount), active);
            gameStateManager::instance()->addBankGold(amount, active);
            QMessageBox::information(this, "Deposit Complete", QString("Successfully deposited %L1 gold.").arg(amount));
            emit depositGold(amount);
        } else {
            QMessageBox::warning(this, "Deposit Failed", "You do not have that much gold on hand.");
        }
        updateAccountStatus(getPlayerGold(), getBankedGold(), freeSlots);
    } else if (!text.isEmpty()) {
        QMessageBox::warning(this, "Invalid Input", "Please enter a valid positive number for the deposit amount.");
    }
}

void BankDialog::updateWithdrawValue(const QString &text)
{
    bool ok;
    long long amount = text.toLongLong(&ok);
    int freeSlots = getFreeSlots();
    withdrawLineEdit->clear();
    if (ok && amount > 0) {
        int active = bankActiveCharIndex();
        long long banked = getBankedGold();
        if (amount <= banked) {
            gameStateManager::instance()->addBankGold(-static_cast<int>(amount), active);
            gameStateManager::instance()->addGold(static_cast<int>(amount), active);
            QMessageBox::information(this, "Withdrawal Complete", QString("Successfully withdrew %L1 gold.").arg(amount));
            emit withdrawGold(amount);
        } else {
            QMessageBox::warning(this, "Withdrawal Failed", "Your vault does not hold that much gold.");
        }
        updateAccountStatus(getPlayerGold(), getBankedGold(), freeSlots);
    } else if (!text.isEmpty()) {
        QMessageBox::warning(this, "Invalid Input", "Please enter a valid positive number for the withdrawal amount.");
    }
}

void BankDialog::handleItemSelectionChanged()
{
    QModelIndex index = itemListView->currentIndex();
    if (index.isValid()) {
        qDebug() << "Selected bank item:" << itemModel->data(index, Qt::DisplayRole).toString();
    }
}

// --- NEW: Item deposit ---
void BankDialog::on_depositItemButton_clicked()
{
    if (!playerListView || !playerItemModel || !itemModel) return;
    QModelIndex index = playerListView->currentIndex();
    if (!index.isValid()) {
        QMessageBox::warning(this, "Deposit Item", "Please select an item in your inventory to deposit.");
        return;
    }
    QStandardItem *item = playerItemModel->takeItem(index.row());
    if (!item) return;
    itemModel->appendRow(item);

    // Persist: write updated bank inventory to GSM
    QList<HeldItem> bankItems;
    for (int i = 0; i < itemModel->rowCount(); ++i) {
        QStandardItem *bi = itemModel->item(i);
        if (bi) {
            HeldItem hi;
            hi.name = bi->text();
            if (const ItemDef* def = ItemDatabase::instance().byName(hi.name)) {
                hi.M4E97 = static_cast<int16_t>(def->id);
            }
            bankItems << hi;
        }
    }
    gameStateManager::instance()->setBankInventory(bankItems);

    // Persist: write updated player inventory back to GSM
    QList<HeldItem> playerItems;
    for (int i = 0; i < playerItemModel->rowCount(); ++i) {
        QStandardItem *pi = playerItemModel->item(i);
        if (pi) {
            HeldItem hi;
            hi.name = pi->text();
            if (const ItemDef* def = ItemDatabase::instance().byName(hi.name)) {
                hi.M4E97 = static_cast<int16_t>(def->id);
            }
            playerItems << hi;
        }
    }
    int activeIdx = gameStateManager::instance()->getGameValue("ActiveCharacterIndex").toInt();
    gameStateManager::instance()->setCharacterInventory(activeIdx, playerItems);

    QString name = item->text();
    delete item;
    emit itemDeposited(name);
    QMessageBox::information(this, "Item Deposited", QString("Deposited '%1' to bank.").arg(name));
}

// --- NEW: Item withdraw ---
void BankDialog::on_withdrawItemButton_clicked()
{
    if (!itemListView || !itemModel || !playerItemModel) return;
    QModelIndex index = itemListView->currentIndex();
    if (!index.isValid()) {
        QMessageBox::warning(this, "Withdraw Item", "Please select an item in the bank to withdraw.");
        return;
    }
    QStandardItem *item = itemModel->takeItem(index.row());
    if (!item) return;
    playerItemModel->appendRow(item);

    // Persist
    QList<HeldItem> bankItems;
    for (int i = 0; i < itemModel->rowCount(); ++i) {
        QStandardItem *bi = itemModel->item(i);
        if (bi) {
            HeldItem hi;
            hi.name = bi->text();
            if (const ItemDef* def = ItemDatabase::instance().byName(hi.name)) {
                hi.M4E97 = static_cast<int16_t>(def->id);
            }
            bankItems << hi;
        }
    }
    gameStateManager::instance()->setBankInventory(bankItems);

    QList<HeldItem> playerItems;
    for (int i = 0; i < playerItemModel->rowCount(); ++i) {
        QStandardItem *pi = playerItemModel->item(i);
        if (pi) {
            HeldItem hi;
            hi.name = pi->text();
            if (const ItemDef* def = ItemDatabase::instance().byName(hi.name)) {
                hi.M4E97 = static_cast<int16_t>(def->id);
            }
            playerItems << hi;
        }
    }
    int activeIdx = gameStateManager::instance()->getGameValue("ActiveCharacterIndex").toInt();
    gameStateManager::instance()->setCharacterInventory(activeIdx, playerItems);

    QString name = item->text();
    delete item;
    emit itemWithdrawn(name);
    QMessageBox::information(this, "Item Withdrawn", QString("Withdrew '%1' from bank.").arg(name));
}

BankDialog::~BankDialog()
{
}