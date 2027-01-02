#pragma once

#include <QWidget>
#include <QString>

class QLabel;

// Compact city-dialog gold readout: drawn coin + "Gold: N GP", anchored left.
// When autoUpdate is true it follows the active/party gold changes emitted by
// gameStateManager; dialogs that need a specific character pass false and call
// setGold() themselves.
class GoldHeader : public QWidget
{
    Q_OBJECT

public:
    explicit GoldHeader(QWidget *parent = nullptr, bool autoUpdate = true);

    void setGold(qint64 amount);
    QString text() const;
    qint64 gold() const { return m_gold; }

private:
    QLabel *m_icon = nullptr;
    QLabel *m_label = nullptr;
    qint64 m_gold = 0;
};