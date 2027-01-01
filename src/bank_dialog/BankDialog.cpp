#include "BankDialog.h"
#include "core/CityDialogSize.h"
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QDebug>
#include <QStandardItem>
#include <QComboBox>

// --- Helper Methods to Read Gold from GSM (per-character, selected character) ---
static int fallbackActiveCharIndex()
{
    int idx = gameStateManager::instance()->getGameValue("ActiveCharacterIndex").toInt();
    return idx < 0 ? 0 : idx;
}

int BankDialog::selectedCharacterIndex() const
{
    if (m_characterCombo) {
        const int idx = m_characterCombo->currentData().toInt();
        if (idx >= 0)
            return idx;
    }
    return fallbackActiveCharIndex();
}

long long BankDialog::getPlayerGold()
{
    return gameStateManager::instance()->getGold(selectedCharacterIndex());
}

long long BankDialog::getBankedGold()
{
    return static_cast<long long>(gameStateManager::instance()->getBankGold(selectedCharacterIndex()));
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
    populateCharacterCombo();
    connect(m_characterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &BankDialog::onCharacterSelected);
    // Keep the account status in sync whenever gold values change in the GSM
    connect(gameStateManager::instance(), &gameStateManager::gameValueChanged,
            this, [this](const QString& key, const QVariant&) {
                if (key == "party_data") {
                    populateCharacterCombo();
                    populatePlayerInventory();
                    populateBankInventory();
                    updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
                    return;
                }
                if (key == "BankedGold" || key == "CurrentCharacterGold" || key == "PlayerGold")
                    updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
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
    mainLayout->addWidget(titleLabel, 0, 0, 1, 6);

    // Row 1: Status + party member selector
    statusLabel = new QLabel(this);
    statusLabel->setStyleSheet("font-weight: bold;");
    mainLayout->addWidget(statusLabel, 1, 0, 1, 4);

    QLabel *characterLabel = new QLabel("Character:", this);
    mainLayout->addWidget(characterLabel, 1, 4, Qt::AlignRight | Qt::AlignVCenter);

    m_characterCombo = new QComboBox(this);
    m_characterCombo->setMinimumWidth(220);
    mainLayout->addWidget(m_characterCombo, 1, 5);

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

    // Row 9: Exit (right)
    QHBoxLayout *bottomRightLayout = new QHBoxLayout();
    exitButton = new QPushButton("Exit", this);
    exitButton->setAutoDefault(false);
    exitButton->setDefault(false);
    bottomRightLayout->addStretch(1);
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
    const int selected = selectedCharacterIndex();
    for (const HeldItem& item : gsm->getInventory(selected))
        playerItemModel->appendRow(new QStandardItem(item.name));
}

void BankDialog::populateCharacterCombo()
{
    if (!m_characterCombo)
        return;

    m_characterCombo->blockSignals(true);
    m_characterCombo->clear();

    gameStateManager* gsm = gameStateManager::instance();
    const auto& members = gsm->getPartyMembers();
    const int active = gsm->getActiveCharacterIndex();
    int selectedRow = -1;

    for (int i = 0; i < members.size(); ++i) {
        const Character& member = members.at(i);
        if (member.name.isEmpty() || member.name == "Empty Slot" || !member.isAlive)
            continue;

        QString label = QString("%1. %2").arg(i + 1).arg(member.name);
        m_characterCombo->addItem(label, i);
        if (i == active)
            selectedRow = m_characterCombo->count() - 1;
    }

    if (selectedRow < 0 && m_characterCombo->count() > 0)
        selectedRow = 0;
    m_characterCombo->setCurrentIndex(selectedRow);

    const int selected = m_characterCombo->currentData().toInt();
    if (selected >= 0 && selected != gsm->getActiveCharacterIndex()) {
        gsm->setCurrentCharacterIndex(selected);
        gsm->setGameValue("ActiveCharacterIndex", selected);
    }

    m_characterCombo->blockSignals(false);
}

void BankDialog::onCharacterSelected(int index)
{
    Q_UNUSED(index)
    if (!m_characterCombo)
        return;

    const int selected = m_characterCombo->currentData().toInt();
    if (selected < 0)
        return;

    gameStateManager* gsm = gameStateManager::instance();
    gsm->setCurrentCharacterIndex(selected);
    gsm->setGameValue("ActiveCharacterIndex", selected);

    populatePlayerInventory();
    populateBankInventory();
    updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
}

void BankDialog::populateBankInventory()
{
    itemModel->clear();
    QList<HeldItem> bankItems =
        gameStateManager::instance()->getBankInventory(selectedCharacterIndex());
    for (const HeldItem& item : bankItems) {
        itemModel->appendRow(new QStandardItem(item.name));
    }
}

void BankDialog::on_depositAllButton_clicked()
{
    int active = selectedCharacterIndex();
    long long onHand = getPlayerGold();
    long long amount = onHand;
    if (amount > 0) {
        gameStateManager::instance()->addGold(-amount, active);   // drain active on-hand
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
    int active = selectedCharacterIndex();
    long long banked = getBankedGold();
    long long amount = banked;
    if (amount > 0) {
        gameStateManager::instance()->addBankGold(-amount, active);   // drain active vault
        gameStateManager::instance()->addGold(amount, active);          // into active on-hand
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
    int active = selectedCharacterIndex();
    qint64 deposited = 0;
    if (gameStateManager::instance()->partyPoolDeposit(active, deposited) && deposited > 0) {
        updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
        QMessageBox::information(this, "Deposit Successful",
            QString("Pooled all party gold. Successfully deposited %L1 gold.").arg(deposited));
        emit depositGold(deposited);
    } else {
        QMessageBox::warning(this, "Deposit Failed", "The party has no gold to pool.");
    }
}

void BankDialog::on_partyDepositButton_clicked()
{
    const int active = selectedCharacterIndex();
    int deposited = 0;
    if (gameStateManager::instance()->partyDepositItems(active, deposited)) {
        populatePlayerInventory();
        populateBankInventory();
        updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
        QMessageBox::information(this, "Party Deposit",
            QString("Deposited %1 item(s) from the entire party into the selected character's bank vault.")
                .arg(deposited));
    } else {
        QMessageBox::warning(this, "Party Deposit", "The party has no items to deposit.");
    }
}

void BankDialog::on_partyPoolAndDepositButton_clicked()
{
    int active = selectedCharacterIndex();
    qint64 deposited = 0;
    if (gameStateManager::instance()->partyPoolDeposit(active, deposited) && deposited > 0) {
        updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());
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

void BankDialog::updateDepositValue(const QString &text)
{
    bool ok;
    long long amount = text.toLongLong(&ok);
    int freeSlots = getFreeSlots();
    depositLineEdit->clear();
    if (ok && amount > 0) {
        int active = selectedCharacterIndex();
        long long onHand = getPlayerGold();
        if (amount <= onHand) {
            gameStateManager::instance()->addGold(-amount, active);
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
        int active = selectedCharacterIndex();
        long long banked = getBankedGold();
        if (amount <= banked) {
            gameStateManager::instance()->addBankGold(-amount, active);
            gameStateManager::instance()->addGold(amount, active);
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
    const QString name = playerItemModel->item(index.row())->text();
    QString reason;
    if (!gameStateManager::instance()->depositItem(selectedCharacterIndex(), index.row(), reason)) {
        QMessageBox::warning(this, "Deposit Item", reason);
        return;
    }

    populatePlayerInventory();
    populateBankInventory();
    updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());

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
    const QString name = itemModel->item(index.row())->text();
    QString reason;
    if (!gameStateManager::instance()->withdrawItem(selectedCharacterIndex(), index.row(), reason)) {
        QMessageBox::warning(this, "Withdraw Item", reason);
        return;
    }

    populatePlayerInventory();
    populateBankInventory();
    updateAccountStatus(getPlayerGold(), getBankedGold(), getFreeSlots());

    emit itemWithdrawn(name);
    QMessageBox::information(this, "Item Withdrawn", QString("Withdrew '%1' from bank.").arg(name));
}

BankDialog::~BankDialog()
{
}