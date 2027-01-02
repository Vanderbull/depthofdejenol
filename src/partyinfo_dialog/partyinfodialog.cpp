#include "partyinfodialog.h"
#include "core/CityDialogSize.h"
#include "core/CityHeader.h"
#include "gameStateManager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QMessageBox>
#include <QInputDialog>

PartyInfoDialog::PartyInfoDialog(QWidget *parent) 
    : QDialog(parent), activeMemberIndex(0) 
{
    setWindowTitle("Party Information");
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    applyCityDialogSize(this);
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(new CityHeader("Party Information", this, true));

    for (int i = 0; i < 4; ++i) {
        QLabel *rowLabel = new QLabel("(empty slot)", this);
        rowLabel->setTextFormat(Qt::RichText); 
        rowLabel->setStyleSheet("margin-bottom: 8px; border-bottom: 1px solid #444;");
        memberLabels.append(rowLabel);
        mainLayout->addWidget(rowLabel);
    }
    QHBoxLayout *controlsLayout = new QHBoxLayout();
    QPushButton *switchBtn = new QPushButton("Switch To", this);
    QPushButton *optionsBtn = new QPushButton("Options", this);
    QPushButton *leaveBtn = new QPushButton("Leave", this);
    connect(switchBtn, &QPushButton::clicked, this, &PartyInfoDialog::onSwitchToClicked);
    connect(optionsBtn, &QPushButton::clicked, this, &PartyInfoDialog::onOptionsClicked);
    connect(leaveBtn, &QPushButton::clicked, this, &PartyInfoDialog::onLeaveClicked);
    controlsLayout->addWidget(switchBtn);
    controlsLayout->addWidget(optionsBtn);
    controlsLayout->addWidget(leaveBtn);
    mainLayout->addLayout(controlsLayout);
    refreshFromGameState();
    connect(gameStateManager::instance(), &gameStateManager::gameValueChanged,
            this, &PartyInfoDialog::onGameStateChanged);
}

PartyInfoDialog::~PartyInfoDialog() {}

void PartyInfoDialog::refreshFromGameState() 
{
    activeMemberIndex = gameStateManager::instance()->getActiveCharacterIndex();
    updatePartyLabels();
}


void PartyInfoDialog::onGameStateChanged(const QString& key, const QVariant& value) 
{
    Q_UNUSED(value);
    if (key == "Party" || key == "ActiveCharacterIndex") {
        refreshFromGameState();
    }
}

void PartyInfoDialog::updatePartyLabels() 
{
    partyMembers.clear();
    partyMemberIndices.clear();
    QVariantList partyData = gameStateManager::instance()->getGameValue("Party").toList();    
    for (int i = 0; i < 4; ++i) {
        if (i < partyData.size()) {
            QVariantMap charMap = partyData[i].toMap();
            QString name = charMap.value("Name").toString();
            if (name.isEmpty() || name == "Empty Slot") {
                memberLabels[i]->setText("<font color='gray'>(empty slot)</font>");
                continue;
            }
            partyMembers.append(name);
            partyMemberIndices.append(i);
            // Data Extraction
            QString race = charMap.value("Race", "Unknown").toString();
            int hp = charMap.value("HP").toInt();
            int maxHp = charMap.value("MaxHP").toInt();
            // Status Logic
            QStringList status;
            if (charMap.value("Dead").toBool()) status << "<font color='red'>DEAD</font>";
            else {
                if (charMap.value("Poisoned").toBool()) status << "Poison";
                if (charMap.value("Diseased").toBool()) status << "Disease";
                if (status.isEmpty()) status << "Healthy";
            }
            QString activeMarker = (i == activeMemberIndex) ? "<b>[ACTIVE] " : "";
            QString activeSuffix = (i == activeMemberIndex) ? "</b>" : "";
            // UI Rendering
            memberLabels[i]->setText(QString(
                "%1%2 (%3)%4<br/>"
                "&nbsp;&nbsp;HP: %5/%6 | Status: <i>%7</i>")
                .arg(activeMarker).arg(name).arg(race).arg(activeSuffix)
                .arg(hp).arg(maxHp).arg(status.join(", ")));
        } else {
            memberLabels[i]->setText("<font color='gray'>(empty slot)</font>");
        }
    }
}

void PartyInfoDialog::onSwitchToClicked() 
{
    if (partyMembers.isEmpty()) return;
    const int activePos = partyMemberIndices.indexOf(activeMemberIndex);
    bool ok;
    QString item = QInputDialog::getItem(this, "Switch Active", "Select member:", partyMembers,
                                        activePos >= 0 ? activePos : 0, false, &ok);
    if (ok && !item.isEmpty()) {
        const int pos = partyMembers.indexOf(item);
        if (pos >= 0)
            gameStateManager::instance()->setCurrentCharacterIndex(partyMemberIndices.at(pos));
    }
}

void PartyInfoDialog::onOptionsClicked() 
{
    QMessageBox::information(this, "Options", "Management options coming soon.");
}

void PartyInfoDialog::onLeaveClicked() 
{
    const int activePos = partyMemberIndices.indexOf(activeMemberIndex);
    if (activePos < 0) return;
    const QString name = partyMembers.at(activePos);
    if (QMessageBox::question(this, "Leave", "Remove " + name + "?") == QMessageBox::Yes) {
        if (!gameStateManager::instance()->removePartyMember(activeMemberIndex))
            QMessageBox::warning(this, "Leave", "Could not remove that party member.");
    }
}
