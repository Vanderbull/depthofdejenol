#include "CharacterSheetDialog.h"
#include "core/CityDialogSize.h"
#include "src/core/game_resources.h"
#include "gameStateManager.h"
#include "character.h"
#include "src/items/ItemDatabase.h"
#include "src/spell_casting/SpellBook.h"
#include "src/skill/SkillDatabase.h"
#include <QtWidgets>
#include <QMessageBox>
#include <QAbstractItemView>
#include <QScrollArea>

CharacterSheetDialog::CharacterSheetDialog(QWidget *parent) : QDialog(parent) {
    setupUi();
    refreshSheet();
    // Refresh when party data changes
    connect(gameStateManager::instance(), &gameStateManager::gameValueChanged,
            this, [this](const QString& key, const QVariant& value) {
        if (key == "party_data") {
            refreshSheet();
        }
    });
}

CharacterSheetDialog::~CharacterSheetDialog() = default;

void CharacterSheetDialog::setupUi() {
    setWindowTitle(tr("Character Sheet"));
    // Normal (not fullscreen) window; content is compacted to fit one screen
    // with no scrolling.
    setWindowFlags(Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                   Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint);
    setMinimumSize(QSize(780, 600));
    resize(QSize(1100, 900));

    // Compact base font so every section fits one window.
    QFont base = font();
    base.setPointSize(9);
    setFont(base);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(8, 8, 8, 8);
    mainLayout->setSpacing(4);

    // Member selector
    auto *selectorLayout = new QHBoxLayout;
    selectorLayout->addWidget(new QLabel(tr("Member:")));
    m_memberCombo = new QComboBox;
    selectorLayout->addWidget(m_memberCombo);
    mainLayout->addLayout(selectorLayout);

    // Identity header
    m_nameLabel = new QLabel;
    m_nameLabel->setStyleSheet("font-weight: bold; font-size: 16px;");
    mainLayout->addWidget(m_nameLabel);

    m_raceLabel = new QLabel;
    m_classLabel = new QLabel;
    m_levelLabel = new QLabel;
    m_xpLabel = new QLabel;
    m_hpLabel = new QLabel;
    m_manaLabel = new QLabel;
    m_hungerLabel = new QLabel;
    m_goldLabel = new QLabel;
    m_playTimeLabel = new QLabel;
    // Compact 3x2 grid instead of nine stacked lines.
    auto *identityGrid = new QGridLayout;
    identityGrid->setHorizontalSpacing(18);
    identityGrid->setVerticalSpacing(1);
    identityGrid->addWidget(m_raceLabel, 0, 0);
    identityGrid->addWidget(m_classLabel, 0, 1);
    identityGrid->addWidget(m_levelLabel, 0, 2);
    identityGrid->addWidget(m_xpLabel, 1, 0);
    identityGrid->addWidget(m_hpLabel, 1, 1);
    identityGrid->addWidget(m_manaLabel, 1, 2);
    identityGrid->addWidget(m_hungerLabel, 2, 0);
    identityGrid->addWidget(m_goldLabel, 2, 1);
    identityGrid->addWidget(m_playTimeLabel, 2, 2);
    mainLayout->addLayout(identityGrid);
    m_statPointsLabel = new QLabel;
    m_statPointsLabel->setStyleSheet("font-weight: bold; color: #2c5f2d;");
    mainLayout->addWidget(m_statPointsLabel);

    mainLayout->addSpacing(10);

    // Stats table — 3 columns: name, value, spend button
    auto *statsGroup = new QGroupBox(tr("Effective Stats"));
    auto *statsLayout = new QVBoxLayout(statsGroup);
    m_statsTable = new QTableWidget(6, 3);
    m_statsTable->setHorizontalHeaderLabels({tr("Stat"), tr("Value"), tr("Spend")});
    m_statsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    statsLayout->addWidget(m_statsTable);
    mainLayout->addWidget(statsGroup);

    // Equipment table
    auto *equipGroup = new QGroupBox(tr("Equipped Items"));
    auto *equipLayout = new QVBoxLayout(equipGroup);
    m_equipTable = new QTableWidget(0, 4);
    m_equipTable->setHorizontalHeaderLabels({tr("Slot"), tr("Item"), tr("Bonus"), tr("Details")});
    m_equipTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    equipLayout->addWidget(m_equipTable);
    mainLayout->addWidget(equipGroup);

    // Guild table
    auto *guildGroup = new QGroupBox(tr("Guilds"));
    auto *guildLayout = new QVBoxLayout(guildGroup);
    m_guildTable = new QTableWidget(0, 2);
    m_guildTable->setHorizontalHeaderLabels({tr("Guild"), tr("Level")});
    m_guildTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    guildLayout->addWidget(m_guildTable);
    mainLayout->addWidget(guildGroup);

    // Spells (non-scrolling label — everything visible at once)
    auto *spellsGroup = new QGroupBox(tr("Known Spells"));
    auto *spellsLayout = new QVBoxLayout(spellsGroup);
    m_spellsText = new QLabel;
    m_spellsText->setWordWrap(true);
    spellsLayout->addWidget(m_spellsText);
    mainLayout->addWidget(spellsGroup);

    // Skill Allocation
    auto *skillGroup = new QGroupBox(tr("Skill Allocation"));
    auto *skillLayout = new QVBoxLayout(skillGroup);

    m_skillTable = new QTableWidget(0, 4);
    m_skillTable->setHorizontalHeaderLabels({tr("Skill"), tr("Level"), tr("Prerequisite"), tr("Cost")});
    m_skillTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    skillLayout->addWidget(m_skillTable);

    m_skillPointsLabel = new QLabel(tr("Skill Points: 0"));
    skillLayout->addWidget(m_skillPointsLabel);

    m_learnSkillButton = new QPushButton(tr("Learn"));
    m_learnSkillButton->setFixedSize(70, 24);
    skillLayout->addWidget(m_learnSkillButton);

    mainLayout->addWidget(skillGroup);

    // (Family, Status, Companion skills, Owned Companions removed —
    //  not core D&D sheet content.)

    // Inventory
    auto *invGroup = new QGroupBox(tr("Inventory"));
    auto *invLayout = new QVBoxLayout(invGroup);
    m_inventoryTable = new QTableWidget(0, 3);
    m_inventoryTable->setHorizontalHeaderLabels({tr("#" ), tr("Item"), tr("Status")});
    m_inventoryTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    invLayout->addWidget(m_inventoryTable);
    m_inventoryPointsLabel = new QLabel;
    invLayout->addWidget(m_inventoryPointsLabel);
    mainLayout->addWidget(invGroup);

    connect(m_learnSkillButton, &QPushButton::clicked, this, &CharacterSheetDialog::onLearnSkill);

    // Exit
    m_exitBtn = new QPushButton(tr("Exit"));
    mainLayout->addWidget(m_exitBtn, 0, Qt::AlignRight);

    connect(m_memberCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &CharacterSheetDialog::onMemberChanged);
    connect(m_exitBtn, &QPushButton::clicked, this, &CharacterSheetDialog::onExitClicked);
}

void CharacterSheetDialog::refreshSheet() {
    auto *gsm = gameStateManager::instance();
    const auto& members = gsm->getPartyMembers();

    // Populate member combo. Filling it emits currentIndexChanged, which is
    // wired to onMemberChanged -> refreshSheet; without blocking that signal
    // the refill re-enters this function and recurses until the stack blows.
    const int previous = m_memberCombo->currentIndex();
    {
        const QSignalBlocker blocker(m_memberCombo);
        m_memberCombo->clear();
        for (int i = 0; i < members.size(); ++i) {
            m_memberCombo->addItem(tr("%1 (Lv %2)").arg(members[i].name).arg(members[i].level));
        }
        if (previous >= 0 && previous < m_memberCombo->count()) {
            m_memberCombo->setCurrentIndex(previous);
        }
    }

    if (members.isEmpty()) {
        m_nameLabel->setText(tr("No party members"));
        return;
    }

    int idx = m_memberCombo->currentIndex();
    if (idx < 0 || idx >= members.size()) idx = 0;
    const Character& c = members[idx];

    // Identity
    m_nameLabel->setText(c.name);
    m_raceLabel->setText(tr("Race: %1").arg(c.race));
    m_classLabel->setText(tr("Class: %1").arg(c.guildLevels.isEmpty() ? tr("None") : c.guildLevels.keys().first()));
    m_levelLabel->setText(tr("Level: %1").arg(c.level));
    m_xpLabel->setText(tr("Experience: %1").arg(c.experience));
    m_hpLabel->setText(tr("HP: %1 / %2").arg(c.hp).arg(c.maxHp));
    m_manaLabel->setText(tr("Spell Points: %1 / %2").arg(c.mana).arg(c.maxMana));
    m_hungerLabel->setText(tr("Hunger: %1 / %2 (%3%)")
                           .arg(c.hunger).arg(c.maxHunger).arg(c.hungerPercent()));
    // Warn in colour when the member is running low, so the sheet agrees with
    // the dungeon party panel.
    m_hungerLabel->setStyleSheet(c.isHungerLow() ? "color: #b8860b; font-weight: bold;"
                                                 : QString());
    m_goldLabel->setText(tr("Gold: %1   (banked: %2)").arg(c.gold).arg(c.M579B));

    // Play time — show elapsed time for this run (HH:MM:SS).
    const qint64 secs = gsm->playTimeSeconds();
    const qint64 h = secs / 3600;
    const qint64 m = (secs % 3600) / 60;
    const qint64 s = secs % 60;
    m_playTimeLabel->setText(tr("Play Time: %1:%2:%3")
        .arg(h, 2, 10, QChar('0'))
        .arg(m, 2, 10, QChar('0'))
        .arg(s, 2, 10, QChar('0')));

    // Stat point pool — the player must see what they have to spend.
    m_statPointsLabel->setText(tr("Stat Points: %1").arg(c.statPoints));

    // Effective stats — with per-stat spend buttons (v3.0.0 slice 3.4)
    QStringList statNames = {tr("Strength"), tr("Intelligence"), tr("Wisdom"),
                             tr("Constitution"), tr("Charisma"), tr("Dexterity")};
    m_statsTable->setRowCount(statNames.size());
    m_spendButtons.clear();
    for (int i = 0; i < statNames.size(); ++i) {
        m_statsTable->setItem(i, 0, new QTableWidgetItem(statNames[i]));
        m_statsTable->setItem(i, 1, new QTableWidgetItem(QString("%1 (base %2)").arg(c.effectiveStat(statNames[i])).arg(c.baseStat(statNames[i]))));

        // Each row gets a spend button. Disabled when the pool is empty or the
        // stat is at its race cap — the player can see exactly what is left.
        const int cap = c.raceCapForStat(statNames[i]);
        const bool canSpend = c.statPoints > 0 && (cap <= 0 || c.baseStat(statNames[i]) < cap);
        auto* btn = new QPushButton(canSpend ? tr("+") : tr("Max"));
        btn->setEnabled(canSpend);
        btn->setFixedSize(30, 20);
        btn->setProperty("statIndex", i);
        connect(btn, &QPushButton::clicked, this, [this, btn]() {
            onSpendStatPoint(btn->property("statIndex").toInt());
        });
        m_spendButtons.append(btn);
        m_statsTable->setCellWidget(i, 2, btn);
    }
    m_statsTable->setColumnWidth(2, 45);

    // Equipped items — look up slot from ItemDatabase via item ID
    m_equipTable->setRowCount(0);
    for (int slot = 0; slot < ItemSlot::Count; ++slot) {
        bool found = false;
        for (const auto& item : c.equipped) {
            if (item.M5467 != 1) continue;
            const ItemDef* def = ItemDatabase::instance().byId(item.M4E97);
            if (!def || def->slot() != slot) continue;
            int row = m_equipTable->rowCount();
            m_equipTable->insertRow(row);
            m_equipTable->setItem(row, 0, new QTableWidgetItem(ItemSlot::name(static_cast<ItemSlot::Slot>(slot))));
            m_equipTable->setItem(row, 1, new QTableWidgetItem(item.name));
            QString bonus;
            if (def->att > 0) bonus += tr("+%1 att ").arg(def->att);
            if (def->def > 0) bonus += tr("+%1 def").arg(def->def);
            auto appendMod = [&](const char* label, int mod) {
                if (mod > 0) bonus += tr("+%1 %2 ").arg(mod).arg(QString::fromLatin1(label));
                else if (mod < 0) bonus += tr("%1 %2 ").arg(mod).arg(QString::fromLatin1(label));
            };
            appendMod("STR", def->strMod);
            appendMod("INT", def->intMod);
            appendMod("WIS", def->wisMod);
            appendMod("CON", def->conMod);
            appendMod("CHA", def->chaMod);
            appendMod("DEX", def->dexMod);
            m_equipTable->setItem(row, 2, new QTableWidgetItem(bonus.isEmpty() ? tr("-") : bonus));
            // Requirements / cursed / hands — plain ItemDef data (read-only).
            QString details;
            if (def->strReq > 0) details += QString("STR>=%1  ").arg(def->strReq);
            if (def->intReq > 0) details += QString("INT>=%1  ").arg(def->intReq);
            if (def->wisReq > 0) details += QString("WIS>=%1  ").arg(def->wisReq);
            if (def->conReq > 0) details += QString("CON>=%1  ").arg(def->conReq);
            if (def->chaReq > 0) details += QString("CHA>=%1  ").arg(def->chaReq);
            if (def->dexReq > 0) details += QString("DEX>=%1  ").arg(def->dexReq);
            if (def->cursed) details += tr("Cursed  ");
            if (def->nHands == 2) details += tr("Two-handed  ");
            m_equipTable->setItem(row, 3, new QTableWidgetItem(details.trimmed().isEmpty() ? tr("-") : details));
            found = true;
            break;
        }
        if (!found) {
            int row = m_equipTable->rowCount();
            m_equipTable->insertRow(row);
            m_equipTable->setItem(row, 0, new QTableWidgetItem(ItemSlot::name(static_cast<ItemSlot::Slot>(slot))));
            m_equipTable->setItem(row, 1, new QTableWidgetItem(tr("(empty)")));
            m_equipTable->setItem(row, 2, new QTableWidgetItem(tr("-")));
            m_equipTable->setItem(row, 3, new QTableWidgetItem(tr("-")));
        }
    }

    // Guilds
    m_guildTable->setRowCount(0);
    for (auto it = c.guildLevels.begin(); it != c.guildLevels.end(); ++it) {
        int row = m_guildTable->rowCount();
        m_guildTable->insertRow(row);
        m_guildTable->setItem(row, 0, new QTableWidgetItem(it.key()));
        m_guildTable->setItem(row, 1, new QTableWidgetItem(QString::number(it.value())));
    }

    // Spells
    SpellBook& sb = SpellBook::instance();
    if (sb.isLoaded()) {
        QList<SpellDef> spells = sb.spellsFor(c);
        if (spells.isEmpty()) {
            m_spellsText->setText(tr("No spells known."));
        } else {
            QStringList lines;
            for (const auto& s : spells) {
                QString extra = tr("mana %1").arg(s.mana);
                extra += tr(", req. guild level %1").arg(s.baseLevel);
                if (!s.guilds.isEmpty()) extra += tr(", guilds: %1").arg(s.guilds.join(", "));
                if (!s.requiredStats.isEmpty()) {
                    QStringList stats;
                    for (auto it = s.requiredStats.cbegin(); it != s.requiredStats.cend(); ++it)
                        stats << it.key() + tr(">=%1").arg(it.value());
                    extra += tr(", stats: %1").arg(stats.join(", "));
                }
                lines << tr("%1 (%2)").arg(s.name, extra);
            }
            m_spellsText->setText(lines.join("\n"));
        }
    } else {
        m_spellsText->setText(tr("Spell book not loaded."));
    }

    // Skill Allocation
    const QVector<SkillDef>& skills = skillDefs();
    m_skillTable->setRowCount(skills.size());
    for (int i = 0; i < skills.size(); ++i) {
        const SkillDef& def = skills[i];
        m_skillTable->setItem(i, 0, new QTableWidgetItem(def.name));
        m_skillTable->setItem(i, 1, new QTableWidgetItem(QString::number(c.skillLevel(def.name))));
        m_skillTable->setItem(i, 2, new QTableWidgetItem(def.prerequisite.isEmpty() ? tr("None") : def.prerequisite));
        m_skillTable->setItem(i, 3, new QTableWidgetItem(QString::number(def.cost)));
    }

    m_skillPointsLabel->setText(tr("Skill Points: %1").arg(c.skillPoints()));

    // Enable the learn button if the player has skill points
    m_learnSkillButton->setEnabled(c.skillPoints() > 0);

    // ============================================================
    // v6.1k: Additional character data
    // ============================================================

    // (Family, Status, Companion skills, Owned Companions population
    //  removed — not core D&D sheet content.)

    // Inventory
    m_inventoryTable->setRowCount(0);
    int invCount = 0;
    for (const auto& item : c.inventory) {
        if (invCount >= 15) break; // Limit to 15 items to prevent overflow
        int row = m_inventoryTable->rowCount();
        m_inventoryTable->insertRow(row);
        m_inventoryTable->setItem(row, 0, new QTableWidgetItem(QString::number(row + 1)));
        QTableWidgetItem* nameItem = new QTableWidgetItem(item.name);
        nameItem->setIcon(GameResources::entityIcon(item.name, "")); // items: no specific art -> generic
        m_inventoryTable->setItem(row, 1, nameItem);
        m_inventoryTable->setItem(row, 2, new QTableWidgetItem(item.identified ? tr("Identified") : tr("Unknown")));
        invCount++;
    }
    if (c.inventory.size() > 15) {
        m_inventoryPointsLabel->setText(tr("Inventory: %1 more items not shown").arg(c.inventory.size() - 15));
    } else {
        m_inventoryPointsLabel->setText(tr("Inventory: %1 items").arg(c.inventory.size()));
    }
    adjustSize();
}

void CharacterSheetDialog::onMemberChanged(int index) {
    Q_UNUSED(index)
    refreshSheet();
}

void CharacterSheetDialog::onSpendStatPoint(int statIndex) {
    auto *gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();
    if (members.isEmpty()) return;

    int idx = m_memberCombo->currentIndex();
    if (idx < 0 || idx >= members.size()) idx = 0;

    const QStringList statNames = {tr("Strength"), tr("Intelligence"), tr("Wisdom"),
                                   tr("Constitution"), tr("Charisma"), tr("Dexterity")};
    if (statIndex < 0 || statIndex >= statNames.size()) return;

    const QString& statName = statNames[statIndex];
    Character& c = members[idx];
    const int cap = c.raceCapForStat(statName);

    if (c.spendStatPoint(statName, cap)) {
        QMessageBox::information(this, tr("Stat Increased"),
            tr("%1 increased to %2 (%3 points left)")
                .arg(statName)
                .arg(c.effectiveStat(statName))
                .arg(c.statPoints));
    } else {
        QString reason;
        if (c.statPoints <= 0) reason = tr("No stat points left — level up to earn more.");
        else if (cap > 0 && c.baseStat(statName) >= cap)
            reason = tr("%1 has reached its race cap of %2.").arg(statName).arg(cap);
        else reason = tr("Cannot increase %1.").arg(statName);
        QMessageBox::warning(this, tr("Cannot Increase"), reason);
    }
    refreshSheet();
}

void CharacterSheetDialog::onLearnSkill() {
    auto *gsm = gameStateManager::instance();
    auto& members = gsm->getPartyMembers();
    if (members.isEmpty()) return;

    int idx = m_memberCombo->currentIndex();
    if (idx < 0 || idx >= members.size()) idx = 0;

    Character& c = members[idx];

    int row = m_skillTable->currentRow();
    if (row < 0 || row >= m_skillTable->rowCount()) {
        QMessageBox::warning(this, tr("No Skill Selected"),
                             tr("Please select a skill to learn."));
        return;
    }

    QString skillName = m_skillTable->item(row, 0)->text();

    int newLevel = 0;
    QString error;
    if (c.learnSkill(skillName, newLevel, error)) {
        QMessageBox::information(this, tr("Skill Learned"),
                                 tr("Learned %1. New level: %2.")
                                 .arg(skillName).arg(newLevel));
    } else {
        QMessageBox::warning(this, tr("Cannot Learn Skill"), error);
    }

    refreshSheet();
}

void CharacterSheetDialog::onExitClicked() {
    accept();
}
