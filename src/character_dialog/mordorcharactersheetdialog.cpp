#include "mordorcharactersheetdialog.h"

#include <QtWidgets>
#include <QFont>

#include "character.h"
#include "core/gameStateManager.h"
#include "core/GameConstants.h"
#include "core/CityHeader.h"
#include "core/CityDialogSize.h"

namespace {
// Printed as monospace text so lines stay intact and the info can be
// selected/copied. No tables, no scrollbars.
QLabel* mono(QWidget* page, const QString& text) {
    auto* l = new QLabel(text);
    QFont f = l->font();
    f.setStyleHint(QFont::Monospace);
    f.setFamily(QStringLiteral("Monospace"));
    l->setFont(f);
    l->setWordWrap(true);  // never clip a long line; wrap instead
    l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return l;
}
QString yesNo(bool b) { return b ? QStringLiteral("yes") : QStringLiteral("no"); }
QString signedInt(int v) { return (v >= 0 ? QStringLiteral("+") : QString()) + QString::number(v); }

QString itemLine(const SheetItem& it, const QString& slot) {
    if (!it.occupied()) return slot + QStringLiteral(": (empty)");
    return slot + QStringLiteral(": ") + it.name
         + QStringLiteral(" (id ") + QString::number(it.id)
         + ", " + (it.identified ? QStringLiteral("identified") : QStringLiteral("unidentified"))
         + ", " + (it.cursed ? QStringLiteral("cursed") : QStringLiteral("clean"))
         + ", " + QString::number(it.charges) + QStringLiteral(" charges")
         + (it.twoHanded ? QStringLiteral(", two-handed") : QString())
         + QStringLiteral(")");
}
} // namespace

MordorCharacterSheetDialog::MordorCharacterSheetDialog(QWidget *parent)
    : QDialog(parent) {
    setWindowTitle(tr("Character Sheet — Mordor"));
    // Fullscreen like the other city dialogs (top-level window + fullscreen on show).
    applyCityDialogSize(this);

    setStyleSheet(
        "QDialog { background: #1b1b1f; }"
        "QTabWidget::pane { border: 1px solid #3a3a42; top: -1px; background: #232329; }"
        "QTabBar::tab { background: #2b2b32; color: #c8c8d0; padding: 6px 12px; border: 1px solid #3a3a42; }"
        "QTabBar::tab:selected { background: #3a3a44; color: #ffffff; }"
        "QLabel { color: #d0d0d8; }"
        "QPushButton { background: #2b2b32; color: #d8d8e0; border: 1px solid #3a3a42; padding: 4px 12px; }"
        "QPushButton:pressed { background: #3a3a44; }");

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    m_cityHeader = new CityHeader("Character Sheet", this, false);
    root->addWidget(m_cityHeader);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("Member:")));
    m_memberCombo = new QComboBox;
    top->addWidget(m_memberCombo, 1);
    root->addLayout(top);

    m_tabs = new QTabWidget;
    root->addWidget(m_tabs, 1);

    auto* bottom = new QHBoxLayout;
    bottom->addStretch();
    auto* close = new QPushButton(tr("Close"));
    bottom->addWidget(close);
    root->addLayout(bottom);
    connect(close, &QPushButton::clicked, this, &QDialog::close);

    {
        const auto members = gameStateManager::instance()->getPartyMembers();
        const int previous = m_memberCombo->currentIndex();
        QSignalBlocker blocker(m_memberCombo);
        m_memberCombo->clear();
        for (int i = 0; i < members.size(); ++i)
            m_memberCombo->addItem(tr("%1 (Lv %2)").arg(members[i].name).arg(members[i].level));
        if (previous >= 0 && previous < m_memberCombo->count())
            m_memberCombo->setCurrentIndex(previous);
    }
    connect(m_memberCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MordorCharacterSheetDialog::refresh);

    refresh();
}

void MordorCharacterSheetDialog::refresh() {
    const auto members = gameStateManager::instance()->getPartyMembers();
    int idx = m_memberCombo->currentIndex();
    if (idx < 0 || idx >= members.size()) idx = 0;
    if (members.isEmpty()) {
        m_hasModel = false;
        if (m_cityHeader) m_cityHeader->gold()->setGold(0);
        buildTabs();
        return;
    }
    m_model = buildCharacterSheetData(members[idx]);
    m_hasModel = true;
    if (m_cityHeader) m_cityHeader->gold()->setGold(members[idx].gold);
    buildTabs();
}

void MordorCharacterSheetDialog::buildTabs() {
    m_tabs->clear();
    if (!m_hasModel) {
        auto* page = new QWidget;
        auto* lay = new QVBoxLayout(page);
        lay->addWidget(new QLabel(tr("No party members.")));
        m_tabs->addTab(page, tr("—"));
        return;
    }
    auto* p1 = new QWidget; fillIdentityAttributes(m_model, p1); m_tabs->addTab(p1, tr("Identity & Attributes"));
    auto* p2 = new QWidget; fillVitalsStatus(m_model, p2); m_tabs->addTab(p2, tr("Vitals & Status"));
    auto* p3 = new QWidget; fillEquipment(m_model, p3); m_tabs->addTab(p3, tr("Equipment"));
    auto* p4 = new QWidget; fillBackpack(m_model, p4); m_tabs->addTab(p4, tr("Backpack"));
    auto* p5 = new QWidget; fillSpells(m_model, p5); m_tabs->addTab(p5, tr("Spells"));
    auto* p6 = new QWidget; fillGuildsCompanions(m_model, p6); m_tabs->addTab(p6, tr("Guilds & Companions"));
}

void MordorCharacterSheetDialog::fillIdentityAttributes(const CharacterSheetData& d, QWidget* page) {
    auto* lay = new QVBoxLayout(page);
    QString t;
    t += "Name: " + d.identity.name + "\n";
    t += "Race: " + d.identity.race + "\n";
    t += "Alignment: " + d.identity.alignment + "\n";
    t += "Age: " + QString::number(d.identity.age) + " / max " + QString::number(d.identity.maxAge) + "\n";
    t += "Gold on hand: " + QString::number(d.identity.goldOnHand) + "\n";
    t += "Gold in bank: " + QString::number(d.identity.goldInBank) + "\n";
    t += "Location: floor " + QString::number(d.identity.floor)
        + " (" + QString::number(d.identity.x) + ", " + QString::number(d.identity.y)
        + ") facing " + QString::number(d.identity.facing) + "\n";
    t += "\nAttributes  (natural / item bonus / current drained)\n";
    for (const QString& name : GameConstants::STAT_NAMES) {
        const StatValue sv = d.attributes.value(name);
        t += "  " + name + ": " + QString::number(sv.natural) + " / "
           + signedInt(sv.itemBonus) + " / " + QString::number(sv.currentDrained) + "\n";
    }
    lay->addWidget(mono(page, t));
}

void MordorCharacterSheetDialog::fillVitalsStatus(const CharacterSheetData& d, QWidget* page) {
    auto* lay = new QVBoxLayout(page);
    QString t;
    t += "HP: " + QString::number(d.vitals.hpCurrent) + " / " + QString::number(d.vitals.hpMax) + "\n";
    t += "SP: " + QString::number(d.vitals.spCurrent) + " / " + QString::number(d.vitals.spMax) + "\n";
    t += "Attack: " + QString::number(d.vitals.attack) + "\n";
    t += "Defense: " + QString::number(d.vitals.defense) + "\n";
    t += "A/D components: stat offsets " + QString::number(d.vitals.adStatOffsets)
        + ", item bonuses " + QString::number(d.vitals.adItemBonuses)
        + ", guild " + QString::number(d.vitals.adGuild) + "\n";
    t += "\nResistances:\n";
    for (auto it = d.vitals.resistances.constBegin(); it != d.vitals.resistances.constEnd(); ++it)
        t += "  " + it.key() + ": " + QString::number(it.value()) + "\n";
    t += "\nStatus & conditions:\n";
    t += "  Poisoned: " + yesNo(d.status.poisoned) + "\n";
    t += "  Diseased: " + yesNo(d.status.diseased) + "\n";
    t += "  Paralyzed: " + yesNo(d.status.paralyzed) + "\n";
    t += "  Blind: " + yesNo(d.status.blind) + "\n";
    t += "  Stoned: " + yesNo(d.status.stoned) + "\n";
    t += "  Confined: " + yesNo(d.status.confined) + "\n";
    t += "\nGear abilities (bitmask " + QString::number(d.status.gearAbilities) + "): "
        + (d.status.gearAbilityItems.isEmpty() ? QStringLiteral("none")
                                              : d.status.gearAbilityItems.join(QStringLiteral(", ")))
        + "\n";
    lay->addWidget(mono(page, t));
}

void MordorCharacterSheetDialog::fillEquipment(const CharacterSheetData& d, QWidget* page) {
    auto* lay = new QVBoxLayout(page);
    QString t = "Equipment\n";
    t += itemLine(d.weapon, "Weapon") + "\n";
    t += itemLine(d.offhand, "Offhand") + "\n";
    t += itemLine(d.armor, "Armor") + "\n";
    t += itemLine(d.helm, "Helm") + "\n";
    t += itemLine(d.shield, "Shield") + "\n";
    t += itemLine(d.gloves, "Gloves") + "\n";
    t += itemLine(d.boots, "Boots") + "\n";
    t += itemLine(d.rings, "Rings/Accessories") + "\n";
    lay->addWidget(mono(page, t));
}

void MordorCharacterSheetDialog::fillBackpack(const CharacterSheetData& d, QWidget* page) {
    auto* lay = new QVBoxLayout(page);
    QString t = "Backpack (unequipped)\n";
    const int cap = 30;
    const int n = qMin(d.backpack.size(), cap);
    for (int i = 0; i < n; ++i)
        t += QString("%1. ").arg(i + 1) + d.backpack[i].name
           + QStringLiteral(" (id ") + QString::number(d.backpack[i].id)
           + ", " + (d.backpack[i].identified ? QStringLiteral("identified") : QStringLiteral("unidentified"))
           + ", " + (d.backpack[i].cursed ? QStringLiteral("cursed") : QStringLiteral("clean"))
           + ", " + QString::number(d.backpack[i].charges) + QStringLiteral(" charges)\n");
    if (d.backpack.size() > cap)
        t += "  … " + QString::number(d.backpack.size() - cap) + QStringLiteral(" more not shown\n");
    lay->addWidget(mono(page, t));
}

void MordorCharacterSheetDialog::fillSpells(const CharacterSheetData& d, QWidget* page) {
    auto* lay = new QVBoxLayout(page);
    QString t = "Spells  (school/type · SP cost · highest teaching guild lvl)\n";
    const int cap = 30;
    const int n = qMin(d.spells.size(), cap);
    for (int i = 0; i < n; ++i) {
        const auto& s = d.spells[i];
        t += "  " + s.name + " (" + s.school + ", SP " + QString::number(s.spCost)
           + ", highest teaching guild " + QString::number(s.highestTeachingGuildLevel) + ")\n";
    }
    if (d.spells.size() > cap)
        t += "  … " + QString::number(d.spells.size() - cap) + QStringLiteral(" more not shown\n");
    lay->addWidget(mono(page, t));
}

void MordorCharacterSheetDialog::fillGuildsCompanions(const CharacterSheetData& d, QWidget* page) {
    auto* lay = new QVBoxLayout(page);
    QString active = QStringLiteral("(none)");
    if (d.activeGuildId >= 0 && d.activeGuildId < d.guilds.size())
        active = d.guilds.at(d.activeGuildId).name;
    QString t = "Active guild: " + active + "\n\n";
    t += "Guilds  (id / name / level / xp / active quest)\n";
    if (d.guilds.isEmpty()) t += "  (none)\n";
    for (const auto& g : d.guilds)
        t += "  " + g.name + " (id " + QString::number(g.id) + ", level " + QString::number(g.level)
           + ", xp " + QString::number(g.xp) + ", "
           + (g.activeQuest.isEmpty() ? QStringLiteral("-") : g.activeQuest) + ")\n";
    t += "\nCompanions  (bound / bind level / broken)\n";
    if (d.companions.isEmpty()) t += "  (none)\n";
    for (const auto& c : d.companions)
        t += "  " + c.name + " (" + (c.bound ? QStringLiteral("bound") : QStringLiteral("not bound"))
           + ", bind " + QString::number(c.bindLevel)
           + ", " + (c.broken ? QStringLiteral("broken") : QStringLiteral("intact")) + ")\n";
    lay->addWidget(mono(page, t));
}