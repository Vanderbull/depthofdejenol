#ifndef CONFINEMENTANDHOLDINGDIALOG_H
#define CONFINEMENTANDHOLDINGDIALOG_H

#include <QDialog>
#include <QLineEdit>
#include <QPushButton>
#include <QListWidget>
#include <QLabel>
#include <QSpinBox>
#include <QRegularExpression>

#include "gameStateManager.h"
#include <QObject>

class CityHeader;

class ConfinementAndHoldingDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ConfinementAndHoldingDialog(QWidget *parent = nullptr);
    ~ConfinementAndHoldingDialog() = default;

private slots:
    // Action Slots
    void renewCompanionBind();
    void realignSelectedCompanion();
    void healSelectedCompanion();
    void idSelectedCompanion();
    void buyCompanion();
    void showCompanionInfo();
    void searchCompanion();
    void updateBuyFieldsFromList();

    // Owned-companions list (view + sell from list)
    void sellSelectedCompanion();
    void showSelectedCompanionInfo();

    // Companion data helpers (monster table lookup + pricing + owned counts).
    QVariantMap findMonster(const QString& name) const;
    int monsterBuyCost(const QString& name) const;
    int monsterSellValue(const QString& name) const;
    QString monsterStatsText(const QString& name) const;
    void showCompanionDetails(const QString& name, const QString& title);
    QString companionAlignmentText(const QString& name) const;
    int monsterMaxHp(const QString& name) const;
    QString companionHealthText(const QString& name) const;

private:
    // Initialization Helpers
    void setupUi();
    void applyThemeAndWindowSettings();
    void initializeGameState();
    void populateStockList();
    void connectSignalsAndSlots();

    // Owned-companions list (view + sell from list)
    void populateCompanionsList();
    void updateCompanionsSelection();
    void updateGoldLabel();

    // UI Builders
    QWidget* createLeftColumn();
    QWidget* createRightColumn();

    // UI Controls - Bind/Realign/Heal Selected (in Your Companions)
    QPushButton *bindSelectedCompanionButton = nullptr;
    QPushButton *realignSelectedCompanionButton = nullptr;
    QPushButton *healSelectedCompanionButton = nullptr;

    // UI Controls - Buy Section
    QListWidget *buyCreatureListWidget = nullptr;
    QLineEdit *buyCompanionLineEdit = nullptr;
    QLineEdit *buyCostLineEdit = nullptr;
    QLineEdit *searchLineEdit = nullptr;
    QPushButton *buyButton = nullptr;
    QPushButton *buyInfoButton = nullptr;
    QPushButton *exitButton = nullptr;
    QLabel *gneLabel = nullptr;

    // UI Controls - Header
    CityHeader *m_cityHeader = nullptr;

    // UI Controls - Your Companions (list + sell from list)
    QListWidget *companionsListWidget = nullptr;
    QSpinBox *sellQuantitySpin = nullptr;
    QPushButton *sellSelectedCompanionButton = nullptr;
    QPushButton *companionInfoButton = nullptr;
    QPushButton *idSelectedCompanionButton = nullptr;
};

#endif // CONFINEMENTANDHOLDINGDIALOG_H