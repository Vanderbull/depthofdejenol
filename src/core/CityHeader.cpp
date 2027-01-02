#include "CityHeader.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QSizePolicy>

#include "GoldHeader.h"

CityHeader::CityHeader(const QString& title, QWidget *parent, bool goldAuto)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 4);
    layout->setSpacing(0);

    auto *titleLabel = new QLabel(title, this);
    titleLabel->setObjectName("titleLabel");
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    titleLabel->setStyleSheet(
        "color: #d4af37; font-size: 18pt; font-weight: bold; padding: 4px 0;");
    layout->addWidget(titleLabel);

    // Gold stays at the top-left, floating above the full-width title.
    m_gold = new GoldHeader(this, goldAuto);
    m_gold->setFixedHeight(28);
    m_gold->move(0, 0);
    m_gold->raise();

    setStyleSheet("border-bottom: 1px solid #3c3c42;");
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}