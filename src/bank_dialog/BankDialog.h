#ifndef BANKDIALOG_H
#define BANKDIALOG_H

#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QListView>
#include <QStandardItemModel>

#include "gameStateManager.h"
#include <QObject>

class QComboBox;
class CityHeader;

class BankDialog : public QDialog
{
    Q_OBJECT

public:
    explicit BankDialog(QWidget *parent = nullptr);
    ~BankDialog();

    QStandardItemModel* getItemModel() { return itemModel; }

signals:
    void depositGold(long long amount);
    void withdrawGold(long long amount);
    void itemDeposited(const QString& itemName);
    void itemWithdrawn(const QString& itemName);

private slots:
    void on_depositAllButton_clicked();
    void on_withdrawAllButton_clicked();
    void on_poolAndDepositButton_clicked();
    void on_partyDepositButton_clicked();
    void on_partyPoolAndDepositButton_clicked();
    void on_exitButton_clicked();
    void updateDepositValue(const QString &text);
    void updateWithdrawValue(const QString &text);
    void handleItemSelectionChanged();
    // NEW: item transfer
    void on_depositItemButton_clicked();
    void on_withdrawItemButton_clicked();

private:
    QLabel *statusLabel;
    CityHeader *m_cityHeader = nullptr;
    // Gold
    QLineEdit *depositLineEdit;
    QPushButton *depositAllButton;
    QLineEdit *withdrawLineEdit;
    QPushButton *withdrawAllButton;
    // Bank vault items
    QListView *itemListView;
    QStandardItemModel *itemModel;
    // Player inventory items
    QListView *playerListView;
    QStandardItemModel *playerItemModel;
    // Transfer buttons
    QPushButton *depositItemButton;
    QPushButton *withdrawItemButton;
    // Party buttons
    QPushButton *poolAndDepositButton;
    QPushButton *partyDepositButton;
    QPushButton *partyPoolAndDepositButton;
    // Bottom buttons
    QPushButton *exitButton;

    void setupUi();
    void createConnections();
    void updateAccountStatus(long long playerGold, long long bankGold, int freeSlots);
    long long getPlayerGold();
    long long getBankedGold();
    int getFreeSlots();
    void populatePlayerInventory();
    void populateBankInventory();
    void populateCharacterCombo();
    int selectedCharacterIndex() const;

    QComboBox *m_characterCombo = nullptr;

private slots:
    void onCharacterSelected(int index);
};

#endif // BANKDIALOG_H