#ifndef GENERALSTORE_H
#define GENERALSTORE_H

#include <QDialog>
#include <QTableWidget>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>

#include "gameStateManager.h"
#include "core/CityHeader.h"
#include <QObject>

class GeneralStore : public QDialog
{
    Q_OBJECT

public:
    explicit GeneralStore(QWidget *parent = nullptr);
    ~GeneralStore() override = default;

    // The stock the shop is currently offering (public for tests). Each entry
    // mirrors MDATA3 plus a resolved `typeName`.
    const QList<QVariantMap>& availableShopItems() const { return m_availableShopItems; }

private slots:
    void updateFrame();
    void onShopSelectionChanged();
    void onPlayerInventorySelectionChanged();
    void onHeroChanged(int index);
    void buySelectedItem();
    void sellSelectedItem();
    void identifySelectedItem();
    void uncurseSelectedItem();
    void combineSelectedItems();

private:
    void setupUi();
    void populateShopItems();
    void populatePlayerInventory();
    void updateCharacterHeader();
    void populateHeroCombo();
    int selectedHeroIndex() const;
    void loadItemsFromCsv(const QString& filePath);

    // Dynamic UI Elements
    QLabel *m_heroLabel = nullptr;
    QComboBox *m_heroCombo = nullptr;
    CityHeader *m_cityHeader = nullptr;

    QTableWidget *m_shopTable = nullptr;
    QListWidget *m_playerInventoryList = nullptr;

    QTextEdit *m_itemDetailsText = nullptr;

    QPushButton *m_buyButton = nullptr;
    QPushButton *m_sellButton = nullptr;
    QPushButton *m_identifyButton = nullptr;
    QPushButton *m_uncurseButton = nullptr;
    QPushButton *m_combineButton = nullptr;
    QPushButton *m_exitButton = nullptr;

    QList<QVariantMap> m_availableShopItems;
    QTimer *m_frameTimer = nullptr;
};

#endif // GENERALSTORE_H
