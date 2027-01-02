#include "GuildLibraryDialog.h"
#include "Library.h"
#include "BestiaryDialog.h"
#include "core/CityDialogSize.h"
#include "core/CityHeader.h"
#include "gameStateManager.h"
#include "items/ItemDatabase.h"
#include <QtWidgets>
#include <QTabWidget>
#include <QListWidgetItem>

// "???" built without a literal trigraph sequence (??< / ??> etc. in source).
static const QString kUnknown = QString(3, '?');

GuildLibraryDialog::GuildLibraryDialog(QWidget *parent) : QDialog(parent) {
    setWindowTitle(tr("Guild Library"));
    applyCityDialogSize(this);
    setupUi();
    refreshCreatures();
    populateItemFilter();
    refreshItems();
}

void GuildLibraryDialog::setupUi() {
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(new CityHeader("Guild Library", this, true));
    auto *tabs = new QTabWidget;

    // --- Creatures page: list (left) | detail (right) ---
    auto *crewPage = new QWidget;
    auto *cl = new QVBoxLayout(crewPage);
    m_creatureList = new QListWidget;
    m_creatureList->setObjectName(QStringLiteral("creatureList"));
    m_creatureList->setMinimumWidth(260);
    m_creatureText = new QTextEdit;
    m_creatureText->setObjectName(QStringLiteral("creatureDetail"));
    m_creatureText->setReadOnly(true);
    auto *crewRow = new QHBoxLayout;
    crewRow->addWidget(m_creatureList, 0);
    crewRow->addWidget(m_creatureText, 1);
    cl->addLayout(crewRow, 1);
    tabs->addTab(crewPage, tr("Creatures"));

    // --- Items page: category filter + list (left) | detail (right) ---
    auto *itemsPage = new QWidget;
    auto *il = new QVBoxLayout(itemsPage);
    auto *filterRow = new QHBoxLayout;
    filterRow->addWidget(new QLabel(tr("Filter:")));
    m_itemFilter = new QComboBox;
    m_itemFilter->setObjectName(QStringLiteral("itemFilter"));
    filterRow->addWidget(m_itemFilter, 1);
    il->addLayout(filterRow);
    m_itemList = new QListWidget;
    m_itemList->setObjectName(QStringLiteral("itemList"));
    m_itemList->setMinimumWidth(260);
    m_itemText = new QTextEdit;
    m_itemText->setObjectName(QStringLiteral("itemDetail"));
    m_itemText->setReadOnly(true);
    auto *itemRow = new QHBoxLayout;
    itemRow->addWidget(m_itemList, 0);
    itemRow->addWidget(m_itemText, 1);
    il->addLayout(itemRow, 1);
    tabs->addTab(itemsPage, tr("Items"));

    mainLayout->addWidget(tabs, 1);

    // --- Footer ---
    auto *footer = new QHBoxLayout;
    m_countLabel = new QLabel;
    footer->addWidget(m_countLabel);
    footer->addStretch(1);
    m_exitBtn = new QPushButton(tr("Exit"));
    footer->addWidget(m_exitBtn);
    mainLayout->addLayout(footer);

    connect(m_creatureList, &QListWidget::currentItemChanged,
            this, &GuildLibraryDialog::onCreatureSelected);
    connect(m_itemList, &QListWidget::currentItemChanged,
            this, &GuildLibraryDialog::onItemSelected);
    connect(m_itemFilter, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &GuildLibraryDialog::onItemFilterChanged);
    connect(m_exitBtn, &QPushButton::clicked, this, &GuildLibraryDialog::onExitClicked);
}

// ------------------------------------------------------------- lists / filter

void GuildLibraryDialog::refreshCreatures() {
    m_creatureList->clear();
    const QStringList names = Library::discoveredCreatureNames();
    for (const QString& n : names) {
        auto *it = new QListWidgetItem(n, m_creatureList);
        it->setData(Qt::UserRole, n);
    }
    if (m_creatureList->count() > 0) {
        m_creatureList->setCurrentRow(0);
    } else {
        m_creatureText->setHtml(QStringLiteral("<p>%1</p>")
                                   .arg(tr("No creatures discovered yet. Defeat monsters to fill the bestiary.")));
    }
    updateCounts();
}

void GuildLibraryDialog::populateItemFilter() {
    QStringList cats{tr("All")};
    for (const QString& n : Library::discoveredItemNames()) {
        const ItemDef* def = ItemDatabase::instance().byName(n);
        const QString cat = def ? def->typeName() : QStringLiteral("Unknown");
        if (!cats.contains(cat)) cats << cat;
    }
    cats.sort();
    m_itemFilter->clear();
    for (const QString& c : cats) m_itemFilter->addItem(c);
}

void GuildLibraryDialog::refreshItems() {
    m_itemList->clear();
    const QString filter = m_itemFilter->currentText();
    const QStringList names = Library::discoveredItemNames();
    for (const QString& n : names) {
        const ItemDef* def = ItemDatabase::instance().byName(n);
        const QString cat = def ? def->typeName() : QStringLiteral("Unknown");
        if (filter != tr("All") && cat != filter) continue;
        auto *it = new QListWidgetItem(n, m_itemList);
        it->setData(Qt::UserRole, n);
    }
    if (m_itemList->count() > 0) {
        m_itemList->setCurrentRow(0);
    } else {
        m_itemText->setHtml(QStringLiteral("<p>%1</p>")
                               .arg(tr("No items discovered yet. Loot and identify gear to fill it in.")));
    }
    updateCounts();
}

void GuildLibraryDialog::updateCounts() {
    m_countLabel->setText(tr("Creatures: %1  ·  Items: %2 (%3 identified)")
                             .arg(Library::discoveredCreatureCount())
                             .arg(Library::discoveredItemCount())
                             .arg(Library::identifiedItemCount()));
}

// --------------------------------------------------------------- rendering

QStringList GuildLibraryDialog::creatureDropNames(const QString& name) const {
    QStringList out;
    gameStateManager* gsm = gameStateManager::instance();
    if (!gsm) return out;
    for (const QVariantMap& m : gsm->getMonsterData()) {
        if (m.value("name").toString() != name) continue;
        for (int i = 0; i <= 9; ++i) {
            const int id = m.value(QStringLiteral("Item%1").arg(i)).toInt();
            if (id <= 0) continue;
            const ItemDef* def = ItemDatabase::instance().byId(id);
            if (def && !def->name.isEmpty()) out << def->name;
        }
        break;
    }
    return out;
}

QString GuildLibraryDialog::creatureHtml(const QString& name) const {
    const QVariantMap e = BestiaryDialog::entry(name);
    if (e.isEmpty())
        return QStringLiteral("<p>%1</p>").arg(tr("No data available for this creature."));

    const int tier = Library::creatureDetailsTier(name);
    QString html = QStringLiteral("<h2>%1</h2>").arg(name.toHtmlEscaped());
    const QString cat = e.value("category").toString();
    if (!cat.isEmpty()) html += QStringLiteral("<p><b>%1</b></p>").arg(cat.toHtmlEscaped());

    auto row = [&html](const QString& label, const QString& value, bool unlocked) {
        html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                    .arg(label, unlocked ? value.toHtmlEscaped() : kUnknown);
    };

    html += QStringLiteral("<table cellspacing='0' cellpadding='3'>");
    const bool statsUnlocked = tier >= Library::kTierStats;
    const bool fullUnlocked = tier >= Library::kTierFull;

    row(tr("Hits"), QString::number(e.value("hits").toInt()), statsUnlocked);
    row(tr("Attack"), QString::number(e.value("att").toInt()), statsUnlocked);
    row(tr("Defense"), QString::number(e.value("def").toInt()), statsUnlocked);
    row(tr("Level / Floor"), QString::number(e.value("level").toInt()), statsUnlocked);
    row(tr("Groups"), QString::number(e.value("groups").toInt()), statsUnlocked);
    row(tr("Gold factor"), QString::number(e.value("goldFactor").toInt()), statsUnlocked);

    const QStringList stats = e.value("stats").toStringList();
    if (statsUnlocked && !stats.isEmpty())
        html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                    .arg(tr("Stats"), stats.join(", "));
    else
        html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                    .arg(tr("Stats"), kUnknown);

    if (fullUnlocked) {
        const QStringList res = e.value("resistances").toStringList();
        if (!res.isEmpty())
            html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                        .arg(tr("Weaknesses / Resistances"), res.join(", "));
        const QString ab = e.value("abilitiesText").toString();
        if (!ab.isEmpty() && ab.compare(QStringLiteral("None"), Qt::CaseInsensitive) != 0)
            html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                        .arg(tr("Abilities"), ab.toHtmlEscaped());
        const QStringList drops = creatureDropNames(name);
        html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                    .arg(tr("Drops"), drops.isEmpty() ? kUnknown : drops.join(", "));
    } else {
        html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                    .arg(tr("Weaknesses / Resistances"), kUnknown);
        html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                    .arg(tr("Drops"), kUnknown);
    }
    html += QStringLiteral("</table>");

    if (tier == Library::kTierSeen)
        html += QStringLiteral("<p><i>%1</i></p>")
                    .arg(tr("Encountered — defeat it to unlock stats."));
    else if (tier == Library::kTierStats)
        html += QStringLiteral("<p><i>%1</i></p>")
                    .arg(tr("Killed — defeat it more times to unlock weaknesses and drops."));
    return html;
}

QString GuildLibraryDialog::itemHtml(const QString& name) const {
    const bool identified = Library::isItemIdentified(name);
    const ItemDef* def = ItemDatabase::instance().byName(name);
    QString html = QStringLiteral("<h2>%1</h2>").arg(name.toHtmlEscaped());

    if (!identified) {
        // Basic info + "Unidentified" tag; NO stats (leak-proof).
        html += QStringLiteral("<p><font color='orange'><b>%1</b></font>").arg(tr("Unidentified"));
        if (def) html += QStringLiteral(" — %1").arg(def->typeName().toHtmlEscaped());
        html += QStringLiteral("</p>");
        html += QStringLiteral("<p>%1</p>")
                    .arg(tr("Identify this item (at the Store or via magic) to reveal its stats."));
        return html;
    }
    if (!def) {
        html += QStringLiteral("<p>%1</p>").arg(tr("Item data unavailable."));
        return html;
    }

    html += QStringLiteral("<p><b>%1</b></p>").arg(def->typeName().toHtmlEscaped());
    html += QStringLiteral("<table cellspacing='0' cellpadding='3'>");
    auto row = [&html](const QString& label, const QString& v) {
        if (!v.isEmpty())
            html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>").arg(label, v.toHtmlEscaped());
    };
    row(tr("Attack"), QString::number(def->att));
    row(tr("Defense"), QString::number(def->def));
    row(tr("Price"), QString::number(def->price));
    row(tr("Floor"), QString::number(def->floor));
    row(tr("Rarity"), QString::number(def->rarity));
    row(tr("Swings"), QString::number(def->swings));
    if (def->charges > 0) row(tr("Charges"), QString::number(def->charges));
    row(tr("Hands"), QString::number(def->nHands));
    if (def->cursed) html += QStringLiteral("<tr><td><b>%1</b></td><td>Yes</td></tr>").arg(tr("Cursed"));
    auto reqRow = [&html](const QString& label, int v) {
        if (v > 0)
            html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                        .arg(label, QString::number(v));
    };
    reqRow(tr("Str req"), def->strReq); reqRow(tr("Int req"), def->intReq);
    reqRow(tr("Wis req"), def->wisReq); reqRow(tr("Con req"), def->conReq);
    reqRow(tr("Cha req"), def->chaReq); reqRow(tr("Dex req"), def->dexReq);
    html += QStringLiteral("</table>");
    return html;
}

void GuildLibraryDialog::showCreature(const QString& name) { m_creatureText->setHtml(creatureHtml(name)); }
void GuildLibraryDialog::showItem(const QString& name) { m_itemText->setHtml(itemHtml(name)); }

// ------------------------------------------------------------------- slots

void GuildLibraryDialog::onCreatureSelected(QListWidgetItem *item) {
    if (!item) return;
    showCreature(item->data(Qt::UserRole).toString());
}

void GuildLibraryDialog::onItemSelected(QListWidgetItem *item) {
    if (!item) return;
    showItem(item->data(Qt::UserRole).toString());
}

void GuildLibraryDialog::onItemFilterChanged(int index) {
    Q_UNUSED(index)
    refreshItems();
}

void GuildLibraryDialog::onExitClicked() { accept(); }