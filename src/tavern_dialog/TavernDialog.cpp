#include "TavernDialog.h"
#include "core/CityDialogSize.h"
#include "gameStateManager.h"
#include "src/core/GoldSinks.h"
#include "character.h"
#include "src/ecs/CharacterEcs.h"
#include "src/create_character/createcharacterdialog.h"
#include "src/race_data/RaceData.h"
#include <QtWidgets>
#include <QMessageBox>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QInputDialog>

TavernDialog::TavernDialog(QWidget *parent) : QDialog(parent) {
    setupUi();
    refreshStatus();
}

TavernDialog::~TavernDialog() = default;

void TavernDialog::setupUi() {
    setWindowTitle(tr("The Tavern"));
    applyCityDialogSize(this);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(12, 40, 12, 12);

    // Gold display: fixed upper-left corner of the fullscreen tavern window.
    // No font-size/bold override: match the dungeon's status-bar gold label.
    m_goldLabel = new QLabel(this);
    m_goldLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_goldLabel->setGeometry(12, 8, 600, 24);

    // Whole-party status: one line per character (party capped at 4).
    QGroupBox *partyGroup = new QGroupBox(tr("Party Status"));
    auto *partyLayout = new QVBoxLayout(partyGroup);
    m_partyLabel = new QLabel;
    QFont fixed("Monospace");
    fixed.setStyleHint(QFont::Monospace);
    m_partyLabel->setFont(fixed);
    m_partyLabel->setWordWrap(true);
    partyLayout->addWidget(m_partyLabel);
    mainLayout->addWidget(partyGroup);

    mainLayout->addSpacing(10);

    // Action row: Rest (left) | Cure | Recruit (right)
    auto *actionWidget = new QWidget;
    auto *actionRow = new QHBoxLayout(actionWidget);
    actionWidget->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    m_restBtn = new QPushButton(tr("Rest"));
    m_restBtn->setToolTip(tr("Rest the active character 8 hours — free full HP and mana."));
    actionRow->addWidget(m_restBtn);

    m_cureBtn = new QPushButton(tr("Cure"));
    m_cureBtn->setToolTip(tr("Cure poison and blindness for the whole party."));
    actionRow->addWidget(m_cureBtn);

    m_recruitBtn = new QPushButton(tr("Recruit"));
    actionRow->addWidget(m_recruitBtn);

    mainLayout->addWidget(actionWidget);

    // Log
    m_log = new QTextEdit;
    m_log->setReadOnly(true);
    m_log->setMaximumHeight(80);
    mainLayout->addWidget(m_log);

    // Exit
    m_exitBtn = new QPushButton(tr("Exit"));
    mainLayout->addWidget(m_exitBtn, 0, Qt::AlignRight);

    connect(m_restBtn, &QPushButton::clicked, this, &TavernDialog::onRestClicked);
    connect(m_cureBtn, &QPushButton::clicked, this, &TavernDialog::onCureClicked);
    connect(m_exitBtn, &QPushButton::clicked, this, &TavernDialog::onExitClicked);
    connect(m_recruitBtn, &QPushButton::clicked, this, &TavernDialog::onRecruitClicked);
    m_goldLabel->raise();
}

void TavernDialog::refreshStatus() {
    auto *gsm = gameStateManager::instance();
    const long long partyGold = gsm->getGold(gsm->getActiveCharacterIndex());
    m_goldLabel->setText(tr("Gold: %L1").arg(partyGold));

    // Show the whole party (max 4): one line per character with HP, mana
    // and active status.
    const auto& members = gsm->getPartyMembers();
    const int active = gsm->getCurrentCharacterIndex();

    QStringList lines;
    lines << tr("Party (%1):").arg(members.size());

    for (int i = 0; i < members.size(); ++i) {
        const Character& c = members[i];

        QString line = QString("%1 %2 — HP %3/%4 — Mana %5/%6")
                           .arg(i == active ? QStringLiteral("▶") : QStringLiteral(" "))
                           .arg(c.name)
                           .arg(c.hp).arg(c.maxHp)
                           .arg(c.mana).arg(c.maxMana);

        QStringList statuses;
        if (!c.isAlive || c.hp <= 0) {
            statuses << tr("Dead");
        } else {
            if (c.statusFlags & GameConstants::Poisoned) statuses << tr("Poisoned");
            if (c.statusFlags & GameConstants::Blinded) statuses << tr("Blinded");
            if (c.statusFlags & GameConstants::OnFire) statuses << tr("On fire");
            if (c.statusFlags & GameConstants::Snared) statuses << tr("Snared");
            if (statuses.isEmpty()) statuses << tr("Healthy");
        }
        line += QString(" — %1").arg(statuses.join(", "));
        lines << line;
    }

    m_partyLabel->setText(lines.join("\n"));
}

void TavernDialog::onRestClicked() {
    auto *gsm = gameStateManager::instance();
    const int hours = 8;   // resting is always 8 hours / full recovery

    auto& members = gsm->getPartyMembers();
    if (members.isEmpty()) {
        QMessageBox::information(this, tr("Rest"), tr("There are no party members to rest."));
        return;
    }

    const int active = gsm->getCurrentCharacterIndex();
    if (active < 0 || active >= members.size()) {
        QMessageBox::information(this, tr("Rest"), tr("There is no active party member."));
        return;
    }

    auto& target = members[active];
    if (target.isAlive && !(target.statusFlags & StatusFlag::Dead) &&
        target.hp == target.maxHp && target.mana == target.maxMana) {
        QMessageBox::information(this, tr("Rest"),
                                 tr("%1 is already fully rested.").arg(target.name));
        return;
    }

    const bool wasDead = !target.isAlive || target.hp <= 0 ||
                        (target.statusFlags & StatusFlag::Dead);
    target.hp = target.maxHp;
    target.mana = target.maxMana;
    target.isAlive = true;
    target.removeStatus(StatusFlag::Dead);
    CharacterEcs::instance().setPartyMember(gsm->getParty(), active, target);

    m_log->append(tr("Rested %1 for %2 hours%3.")
                      .arg(target.name)
                      .arg(hours)
                      .arg(wasDead ? tr(" (revived)") : QString()));
    refreshStatus();
}

void TavernDialog::onCureClicked() {
    auto *gsm = gameStateManager::instance();

    // The party status panel is the source of truth; cure every living
    // party member carrying poison or blindness. No per-status selection.
    auto& members = gsm->getPartyMembers();
    bool hasPoison = false;
    bool hasBlind = false;
    for (const auto& member : members) {
        if (!member.isAlive)
            continue;
        if (member.statusFlags & GameConstants::Poisoned)
            hasPoison = true;
        if (member.statusFlags & GameConstants::Blinded)
            hasBlind = true;
    }
    if (!hasPoison && !hasBlind) {
        QMessageBox::information(this, tr("Cure"),
                                 tr("No poison or blindness to cure."));
        return;
    }

    int cost = cureCost(true, true);

    if (cost > gsm->getGold()) {
        QMessageBox::warning(this, tr("Not Enough Gold"),
                             tr("Curing costs %1 gold.").arg(cost));
        return;
    }

    if (!gsm->spendGold(cost)) {
        QMessageBox::warning(this, tr("Error"), tr("Failed to spend gold."));
        return;
    }

    for (int i = 0; i < members.size(); ++i) {
        auto& member = members[i];
        if (!member.isAlive)
            continue;
        if (member.statusFlags & GameConstants::Poisoned) {
            member.removeStatus(GameConstants::Poisoned);
            gsm->setCharacterStatus(i, GameConstants::Poisoned, false);
        }
        if (member.statusFlags & GameConstants::Blinded) {
            member.removeStatus(GameConstants::Blinded);
            gsm->setCharacterStatus(i, GameConstants::Blinded, false);
        }
    }

    CharacterEcs::instance().seedParty(gsm->getParty());

    QStringList cured;
    if (hasPoison) cured << tr("Poison");
    if (hasBlind) cured << tr("Blindness");

    m_log->append(tr("Cured %1. (-%2 gold)").arg(cured.join(", ")).arg(cost));
    refreshStatus();
}

void TavernDialog::onExitClicked() {
    accept();
}

void TavernDialog::onRecruitClicked()
{
    auto *gsm = gameStateManager::instance();

    bool ok;
    QStringList options = {tr("Create new character"), tr("Add existing character")};
    QString choice = QInputDialog::getItem(this, tr("Recruit Party Member"),
        tr("How should the party member be added?"), options, 0, false, &ok);
    if (!ok) return;

    if (choice == options[0]) {
        // Create a new character and append them to the current party
        // (CreateCharacterDialog calls addCharacterToParty). No new game.
        auto *dlg = new CreateCharacterDialog(loadRaceData(), loadGuildData(), this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        connect(dlg, &CreateCharacterDialog::characterCreated, this, [this](const QString& name) {
            m_log->append(tr("Recruited %1 to the party.").arg(name));
            refreshStatus();
        });
        dlg->show();
        return;
    }

    // Add an EXISTING character (not currently in the party). If they belong to
    // another party (another save), addExistingCharacterToParty removes them from
    // that save first, so they end up only in the current party.
    QStringList available;
    QDir dir("data/saves/");
    if (!dir.exists()) return;
    const QStringList filters = {"char_*.json"};
    for (const QString& f : dir.entryList(filters, QDir::Files)) {
        QFile file(dir.filePath(f));
        if (!file.open(QIODevice::ReadOnly)) continue;
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        file.close();
        if (!doc.isObject()) continue;
        QString name = doc.toVariant().toMap().value("Name").toString();
        if (name.isEmpty()) continue;
        bool inParty = false;
        for (const Character& m : gsm->getPartyMembers())
            if (m.name == name) { inParty = true; break; }
        if (!inParty) available.append(name);
    }
    if (available.isEmpty()) {
        QMessageBox::information(this, tr("Recruit"), tr("No available characters to add."));
        return;
    }
    bool ok2;
    QString picked = QInputDialog::getItem(this, tr("Recruit Party Member"),
        tr("Select an existing character to add (removed from their current party):"),
        available, 0, false, &ok2);
    if (!ok2 || picked.isEmpty()) return;

    if (gsm->addExistingCharacterToParty(picked)) {
        m_log->append(tr("Added %1 to the party (removed from their previous party).").arg(picked));
        refreshStatus();
    } else {
        QMessageBox::warning(this, tr("Recruit"), tr("Could not add %1.").arg(picked));
    }
}

int TavernDialog::cureCost(bool poison, bool blindness) {
    int cost = 0;
    if (poison) cost += GoldSinks::curePoisonCost();
    if (blindness) cost += GoldSinks::cureBlindnessCost();
    return cost;
}
