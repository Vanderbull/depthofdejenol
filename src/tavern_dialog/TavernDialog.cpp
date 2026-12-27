#include "TavernDialog.h"
#include "core/CityDialogSize.h"
#include "gameStateManager.h"
#include "src/core/GoldSinks.h"
#include "character.h"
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

    // Gold display
    m_goldLabel = new QLabel;
    m_goldLabel->setStyleSheet("font-weight: bold; font-size: 14px;");
    mainLayout->addWidget(m_goldLabel);

    // Whole-party status: one line per character (party capped at 4).
    QGroupBox *partyGroup = new QGroupBox(tr("Party"));
    auto *partyLayout = new QVBoxLayout(partyGroup);
    m_partyLabel = new QLabel;
    QFont fixed("Monospace");
    fixed.setStyleHint(QFont::Monospace);
    m_partyLabel->setFont(fixed);
    m_partyLabel->setWordWrap(true);
    partyLayout->addWidget(m_partyLabel);
    mainLayout->addWidget(partyGroup);

    mainLayout->addSpacing(10);

    // Rest section: always 8 hours, full HP/mana/hunger; only the button remains.
    auto *restGroup = new QGroupBox(tr("Rest"));
    auto *restLayout = new QHBoxLayout(restGroup);
    m_restBtn = new QPushButton(tr("Rest"));
    m_restBtn->setToolTip(tr("Rest 8 hours — full HP, mana and hunger"));
    restLayout->addWidget(m_restBtn);
    mainLayout->addWidget(restGroup);

    // Cure section
    auto *cureGroup = new QGroupBox(tr("Cure Status"));
    auto *cureLayout = new QVBoxLayout(cureGroup);
    m_curePoisonCheck = new QCheckBox(tr("Cure Poison"));
    m_cureBlindCheck = new QCheckBox(tr("Cure Blindness"));
    cureLayout->addWidget(m_curePoisonCheck);
    cureLayout->addWidget(m_cureBlindCheck);
    m_cureBtn = new QPushButton(tr("Cure"));
    cureLayout->addWidget(m_cureBtn);
    mainLayout->addWidget(cureGroup);

    // Recruit section
    auto *recruitGroup = new QGroupBox(tr("Recruit Party Member"));
    auto *recruitLayout = new QVBoxLayout(recruitGroup);
    m_recruitBtn = new QPushButton(tr("Create & Recruit Party Member..."));
    recruitLayout->addWidget(m_recruitBtn);
    mainLayout->addWidget(recruitGroup);

    // Advance time
    m_advanceBtn = new QPushButton(tr("Advance Time (1 year)"));
    mainLayout->addWidget(m_advanceBtn);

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
    connect(m_advanceBtn, &QPushButton::clicked, this, &TavernDialog::onAdvanceTimeClicked);
    connect(m_exitBtn, &QPushButton::clicked, this, &TavernDialog::onExitClicked);
    connect(m_recruitBtn, &QPushButton::clicked, this, &TavernDialog::onRecruitClicked);
}

void TavernDialog::refreshStatus() {
    auto *gsm = gameStateManager::instance();
    int partyGold = gsm->getGold();
    m_goldLabel->setText(tr("Party Gold: %1").arg(partyGold));

    // Show the whole party (max 4): one line per character with HP, mana,
    // hunger and active status, plus a totals line.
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
        if (c.maxHunger > 0)
            line += QString(" — Hunger %1/%2").arg(c.hunger).arg(c.maxHunger);

        QStringList statuses;
        if (!c.isAlive || c.hp <= 0) {
            statuses << tr("Dead");
        } else {
            if (c.statusFlags & GameConstants::Poisoned) statuses << tr("Poisoned");
            if (c.statusFlags & GameConstants::Blinded) statuses << tr("Blinded");
            if (c.statusFlags & GameConstants::OnFire) statuses << tr("On fire");
            if (c.statusFlags & GameConstants::Snared) statuses << tr("Snared");
            if (c.maxHunger > 0) {
                if (c.isStarving()) statuses << tr("Starving");
                else if (c.isHungerLow()) statuses << tr("Hungry");
            }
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

    // Everyone alive pays and is restored: they eat and may need mana/hunger.
    const auto& members = gsm->getPartyMembers();
    int livingCount = 0;
    for (const auto& c : members) if (c.isAlive) livingCount++;

    int cost = restCost(hours, livingCount);
    if (cost > gsm->getGold()) {
        QMessageBox::warning(this, tr("Not Enough Gold"),
            tr("Resting %1 hours costs %2 gold.").arg(hours).arg(cost));
        return;
    }

    if (!gsm->spendGold(cost)) {
        QMessageBox::warning(this, tr("Error"), tr("Failed to spend gold."));
        return;
    }

    // Restore HP, mana and hunger for all living members.
    auto& mutableMembers = gsm->getPartyMembers();
    for (auto& c : mutableMembers) {
        if (!c.isAlive) continue;
        c.hp = c.maxHp;
        c.mana = c.maxMana;
        c.restoreHunger(hours * 25);
    }

    m_log->append(tr("Rested %1 hours. Restored HP, mana and hunger for %2 members. (-%3 gold)")
                      .arg(hours).arg(livingCount).arg(cost));
    refreshStatus();
}

void TavernDialog::onCureClicked() {
    auto *gsm = gameStateManager::instance();
    bool curePoison = m_curePoisonCheck->isChecked();
    bool cureBlind = m_cureBlindCheck->isChecked();

    if (!curePoison && !cureBlind) {
        QMessageBox::information(this, tr("Cure"), tr("Select at least one status to cure."));
        return;
    }

    int cost = cureCost(curePoison, cureBlind);

    if (cost > gsm->getGold()) {
        QMessageBox::warning(this, tr("Not Enough Gold"),
                             tr("Curing costs %1 gold.").arg(cost));
        return;
    }

    if (!gsm->spendGold(cost)) {
        QMessageBox::warning(this, tr("Error"), tr("Failed to spend gold."));
        return;
    }

    // Apply cures to all affected members
    auto& members = gsm->getPartyMembers();
    for (int i = 0; i < members.size(); ++i) {
        if (!members[i].isAlive) continue;
        if (curePoison && (members[i].statusFlags & GameConstants::Poisoned)) {
            members[i].removeStatus(GameConstants::Poisoned);
            gsm->setCharacterStatus(i, GameConstants::Poisoned, false);
        }
        if (cureBlind && (members[i].statusFlags & GameConstants::Blinded)) {
            members[i].removeStatus(GameConstants::Blinded);
            gsm->setCharacterStatus(i, GameConstants::Blinded, false);
        }
    }

    QStringList cured;
    if (curePoison) cured << tr("Poison");
    if (cureBlind) cured << tr("Blindness");

    m_log->append(tr("Cured %1. (-%2 gold)").arg(cured.join(", ")).arg(cost));
    refreshStatus();
}

void TavernDialog::onAdvanceTimeClicked() {
    auto *gsm = gameStateManager::instance();
    gsm->incrementPartyAge(1);
    m_log->append(tr("Time advances by 1 year."));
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
    QDir dir("data/characters/");
    if (dir.exists()) {
        for (const QString& f : dir.entryList({"*.json"}, QDir::Files)) {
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

int TavernDialog::restCost(int hours, int livingMembers) {
    if (hours <= 0 || livingMembers <= 0) return 0;
    return hours * GoldSinks::restCostPerHour() * livingMembers;
}

int TavernDialog::cureCost(bool poison, bool blindness) {
    int cost = 0;
    if (poison) cost += GoldSinks::curePoisonCost();
    if (blindness) cost += GoldSinks::cureBlindnessCost();
    return cost;
}
