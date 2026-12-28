#include "engine/render/QGraphicsArenaRenderer.h"

#include "core/Art.h"
#include "engine/combat/CombatEngine.h"

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QGraphicsItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QPainter>
#include <QPixmap>
#include <QString>
#include <QStyleOptionGraphicsItem>
#include <QtGlobal>

namespace {

constexpr int kSceneW = 1200;
constexpr int kSceneH = 800;
constexpr int kRowHeight = 128;
constexpr int kRowTop = 132;
constexpr int kPanelW = 520;
constexpr int kPanelH = 112;
constexpr int kPortrait = 96;
constexpr int kPartyX = 32;
constexpr int kMonsterX = 640;

class TextItem : public QGraphicsItem {
public:
    TextItem(const QString& text, const QFont& font, const QColor& color,
             const QRectF& rect)
        : m_text(text), m_font(font), m_color(color), m_rect(rect) {}

    QRectF boundingRect() const override { return m_rect; }

    void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override
    {
        painter->setFont(m_font);
        painter->setPen(m_color);
        painter->drawText(m_rect, Qt::AlignLeft | Qt::AlignTop, m_text);
    }

private:
    QString m_text;
    QFont m_font;
    QColor m_color;
    QRectF m_rect;
};

QGraphicsItem* addText(QGraphicsScene* scene, const QString& text, const QFont& font,
                      const QColor& color, const QPointF& pos, const QSizeF& size)
{
    auto* item = new TextItem(text, font, color, QRectF(pos, size));
    scene->addItem(item);
    return item;
}

const QVariantMap* findBestiaryEntry(const QList<QVariantMap>& bestiary,
                                    const QString& name)
{
    for (const QVariantMap& entry : bestiary) {
        if (entry.value("name").toString() == name)
            return &entry;
    }

    // EncounterBuilder names extras "<base> <n>"; fall back to the base.
    const int space = name.lastIndexOf(' ');
    if (space > 0) {
        bool ok = false;
        const QString suffix = name.mid(space + 1);
        suffix.toInt(&ok);
        if (ok) {
            const QString base = name.left(space);
            for (const QVariantMap& entry : bestiary) {
                if (entry.value("name").toString() == base)
                    return &entry;
            }
        }
    }
    return nullptr;
}

QPixmap partyPortrait(const QString& name, int index)
{
    QPixmap pix(kPortrait, kPortrait);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);

    static const QColor palette[] = {
        QColor("#4c7a9e"), QColor("#8a5a44"), QColor("#5b6e8a"), QColor("#7a6a8a")
    };
    const QColor color = palette[index % 4];

    const QRect ellipse = pix.rect().adjusted(4, 4, -4, -4);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawEllipse(ellipse);
    p.setBrush(Qt::NoBrush);
    p.setPen(QColor("#0b0e12"));
    p.drawEllipse(ellipse);
    p.setPen(QColor("#f2f5f8"));
    p.setFont(QFont("Monospace", 28, QFont::Bold));
    p.drawText(pix.rect(), Qt::AlignCenter, name.left(1).toUpper());
    return pix;
}

QPixmap monsterPortrait(const QVariantMap* entry)
{
    if (!entry)
        return QPixmap();
    QPixmap pix = Art::bestiaryPixmap(*entry);
    if (pix.isNull())
        return QPixmap();
    return pix.scaled(kPortrait, kPortrait, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

QPixmap placeholderPortrait(const QString& name)
{
    QPixmap pix(kPortrait, kPortrait);
    pix.fill(QColor("#20262d"));
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor("#39424d"));
    p.setPen(Qt::NoPen);
    p.drawEllipse(pix.rect().adjusted(6, 6, -6, -6));
    p.setPen(QColor("#e8ecf1"));
    p.setFont(QFont("Monospace", 24, QFont::Bold));
    p.drawText(pix.rect(), Qt::AlignCenter, name.left(1).toUpper());
    return pix;
}

void drawParticipant(QGraphicsScene* scene,
                     const CombatParticipant& participant,
                     int x, int y,
                     const QVariantMap* entry,
                     bool isMonster,
                     int portraitIndex)
{
    scene->addRect(x, y, kPanelW, kPanelH,
                   QPen(QColor("#2b333c")), QBrush(QColor("#171c22")));

    QPixmap portrait = isMonster ? monsterPortrait(entry) : partyPortrait(participant.name, portraitIndex);
    if (portrait.isNull())
        portrait = placeholderPortrait(participant.name);
    auto* pixmapItem = scene->addPixmap(portrait);
    pixmapItem->setPos(x + 12, y + 8);

    addText(scene, participant.name,
            QFont("Monospace", 16, QFont::Bold),
            participant.isAlive ? QColor("#e8ecf1") : QColor("#b24b4b"),
            QPointF(x + 124, y + 10), QSizeF(320, 24));

    const int barX = x + 124;
    const int barY = y + 62;
    const int barW = 240;
    const int barH = 16;
    scene->addRect(barX, barY, barW, barH,
                   QPen(Qt::NoPen), QBrush(QColor("#0b0e12")));

    const double ratio = participant.maxHp > 0
        ? qBound(0.0, double(participant.hp) / participant.maxHp, 1.0)
        : 0.0;
    const int hpW = qRound(barW * ratio);
    const QColor hpColor = participant.hp * 2 >= participant.maxHp
        ? QColor("#4caf50")
        : (participant.hp * 2 >= participant.maxHp / 2 ? QColor("#d9a441") : QColor("#c94b4b"));
    if (hpW > 0)
        scene->addRect(barX, barY, hpW, barH, QPen(Qt::NoPen), QBrush(hpColor));

    addText(scene, QStringLiteral("HP %1/%2").arg(participant.hp).arg(participant.maxHp),
            QFont("Monospace", 12), QColor("#9aa6b2"),
            QPointF(barX, barY - 20), QSizeF(220, 20));

    if (!participant.isAlive)
        addText(scene, QStringLiteral("SLAIN"),
                QFont("Monospace", 14, QFont::Bold), QColor("#d96b6b"),
                QPointF(barX, y + 86), QSizeF(160, 22));
}

} // namespace

QGraphicsScene* QGraphicsArenaRenderer::buildScene(const CombatResult& result,
                                                  const QList<QVariantMap>& bestiary,
                                                  const QString& title)
{
    auto* scene = new QGraphicsScene(0, 0, kSceneW, kSceneH);
    scene->setBackgroundBrush(QBrush(QColor("#101418")));

    addText(scene, title,
            QFont("Monospace", 22, QFont::Bold), QColor("#e8ecf1"),
            QPointF(24, 14), QSizeF(900, 32));

    const QString outcome = result.victory ? QStringLiteral("VICTORY")
                           : result.defeat ? QStringLiteral("DEFEAT")
                           : QStringLiteral("DRAW");
    const QColor outcomeColor = result.victory ? QColor("#6cc47a")
                               : result.defeat ? QColor("#d96b6b")
                               : QColor("#d9a441");
    addText(scene, QStringLiteral("%1 — %2 rounds").arg(outcome).arg(result.rounds),
            QFont("Monospace", 18, QFont::Bold), outcomeColor,
            QPointF(24, 52), QSizeF(700, 28));

    addText(scene, QStringLiteral("PARTY"),
            QFont("Monospace", 14, QFont::Bold), QColor("#8fa0b0"),
            QPointF(kPartyX, 96), QSizeF(300, 22));

    addText(scene, QStringLiteral("MONSTERS"),
            QFont("Monospace", 14, QFont::Bold), QColor("#8fa0b0"),
            QPointF(kMonsterX, 96), QSizeF(300, 22));

    for (int i = 0; i < result.party.size(); ++i)
        drawParticipant(scene, result.party.at(i), kPartyX,
                        kRowTop + i * kRowHeight, nullptr, false, i);

    for (int i = 0; i < result.monsters.size(); ++i) {
        const CombatParticipant& monster = result.monsters.at(i);
        drawParticipant(scene, monster, kMonsterX,
                        kRowTop + i * kRowHeight,
                        findBestiaryEntry(bestiary, monster.name), true, 0);
    }

    addText(scene,
            QStringLiteral("CombatEngine facade — final state. Log in the preview window."),
            QFont("Monospace", 11), QColor("#6f7b88"),
            QPointF(24, kSceneH - 32), QSizeF(900, 20));

    return scene;
}