#ifndef INVENTORYDIALOG_H
#define INVENTORYDIALOG_H

#include <QDialog>
#include <QTabWidget>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include "gameStateManager.h"
#include <QObject>

class DungeonDialog;

class InventoryDialog : public QDialog {
    Q_OBJECT
public:
    explicit InventoryDialog(QWidget *parent = nullptr);
    ~InventoryDialog();
    void setDungeon(DungeonDialog* d) { m_dungeon = d; }
private slots:
    void onEquipButtonClicked();
    void onUnequipButtonClicked();
    void onDropButtonClicked();
    void onInfoButtonClicked();
    void onUseButtonClicked();
    void onIdentifyButtonClicked();
private:
    void setupUi();
    void initializeItemData();
    void loadInventoryData();
    void updateEffectiveStatsPanel();
    QString itemTooltip(const QString& itemName) const;
    QTabWidget *tabWidget;
    QListWidget *inventoryList;
    QListWidget *equippedList;
    QListWidget *spellsList;
    QPushButton *equipButton;
    QPushButton *unequipButton;
    QPushButton *useButton;
    QPushButton *dropButton;
    QPushButton *infoButton;
    QPushButton *identifyButton;
    QLabel *effectiveStatsLabel;
    DungeonDialog *m_dungeon = nullptr;
    // A map to store item descriptions and stats
    QMap<QString, QString> itemInfoMap;
};

#endif // INVENTORYDIALOG_H
