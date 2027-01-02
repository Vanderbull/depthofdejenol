#include "GoldHeader.h"

#include <QColor>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QVariant>

#include "gameStateManager.h"

namespace {

QPixmap makeGoldCoinPixmap(int size)
{
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);

    const qreal pad = qMax(1.0, size * 0.08);
    const QRectF coin(pad, pad, size - 2 * pad, size - 2 * pad);

    p.setPen(QPen(QColor("#7a5a1a"), qMax(1, size / 10)));
    p.setBrush(QColor("#d4af37"));
    p.drawEllipse(coin);

    p.setBrush(QColor("#f0d47a"));
    p.drawEllipse(coin.adjusted(2, 2, -2, -2));

    p.setPen(QPen(QColor("#8b6a1f"), 1));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(coin.adjusted(4, 4, -4, -4));

    p.setPen(QColor("#6b4a12"));
    QFont font = p.font();
    font.setPointSizeF(qMax(6.0, size * 0.30));
    font.setBold(true);
    p.setFont(font);
    p.drawText(coin.adjusted(4, 4, -4, -4), Qt::AlignCenter, "G");
    return pix;
}

} // namespace

GoldHeader::GoldHeader(QWidget *parent, bool autoUpdate)
    : QWidget(parent)
{
    setObjectName("goldHeader");

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_icon = new QLabel(this);
    m_icon->setPixmap(makeGoldCoinPixmap(28));
    m_icon->setFixedSize(28, 28);
    m_icon->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    m_label = new QLabel(this);
    m_label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_label->setFixedHeight(28);
    m_label->setStyleSheet("font-weight: bold; font-size: 14px; color: #d4af37;");

    layout->addWidget(m_icon);
    layout->addWidget(m_label);
    layout->addStretch();

    setMinimumHeight(28);
    setMaximumHeight(28);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    if (autoUpdate) {
        if (auto *gsm = gameStateManager::instance()) {
            setGold(gsm->getGold());
            connect(gsm, &gameStateManager::gameValueChanged, this,
                    [this, gsm](const QString& key, const QVariant&) {
                if (key == "party_data" || key == "CurrentCharacterGold"
                    || key == "PlayerGold" || key == "BankedGold") {
                    setGold(gsm->getGold());
                }
            });
        }
    }
}

QString GoldHeader::text() const
{
    return m_label ? m_label->text() : QString();
}

void GoldHeader::setGold(qint64 amount)
{
    m_gold = amount;
    if (m_label)
        m_label->setText(QString("Gold: %1 GP").arg(amount));
}