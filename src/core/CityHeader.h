#pragma once

#include <QWidget>
#include <QString>

#include "GoldHeader.h"

// City-dialog chrome: gold readout on the left, centered title in the middle.
// Keeps the gold in the top-left while giving every dialog the city's title
// treatment (gold 18pt bold, bottom rule).
class CityHeader : public QWidget
{
    Q_OBJECT

public:
    explicit CityHeader(const QString& title, QWidget *parent = nullptr, bool goldAuto = true);

    GoldHeader *gold() const { return m_gold; }

private:
    GoldHeader *m_gold = nullptr;
};