#include "MorgueDialog.h"
#include "core/CityDialogSize.h"
#include "src/core/GoldSinks.h"
#include "gameStateManager.h"
#include "src/core/DeathRecovery.h"
#include <QtWidgets>
#include <QSettings>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>
#include "core/CityHeader.h"

MorgueDialog::MorgueDialog(QWidget *parent) : QDialog(parent)
{
    setupUi();
    applyCityDialogSize(this);
}

MorgueDialog::~MorgueDialog() = default;

void MorgueDialog::setupUi()
{
    setWindowTitle(tr("The Morgue"));
    setMinimumWidth(450);

    auto *mainLayout = new QVBoxLayout(this);
    // Live gold readout, upper-left, using the city-dialog design.
    mainLayout->addWidget(new CityHeader("The Morgue", this, true));

    m_welcomeLabel = new QLabel(tr("Morgue Services"));
    m_welcomeLabel->setAlignment(Qt::AlignCenter);
    m_welcomeLabel->setStyleSheet("font-weight: bold; font-size: 16px; color: #e6e3dc;");
    mainLayout->addWidget(m_welcomeLabel);

    auto *buttonGrid = new QGridLayout();
    m_hireBtn = new QPushButton(tr("Hire Rescuers"));
    m_grabBtn = new QPushButton(tr("Grab Body"));
    m_raiseBtn = new QPushButton(tr("Raise Character"));

    buttonGrid->addWidget(m_hireBtn, 0, 0);
    buttonGrid->addWidget(m_grabBtn, 0, 1);
    buttonGrid->addWidget(m_raiseBtn, 1, 0, 1, 2);
    mainLayout->addLayout(buttonGrid);

    m_exitBtn = new QPushButton(tr("Exit"));
    mainLayout->addWidget(m_exitBtn, 0, Qt::AlignRight);

    connect(m_hireBtn, &QPushButton::clicked, this, &MorgueDialog::onActionClicked);
    connect(m_grabBtn, &QPushButton::clicked, this, &MorgueDialog::onActionClicked);
    connect(m_raiseBtn, &QPushButton::clicked, this, &MorgueDialog::onActionClicked);
    connect(m_exitBtn, &QPushButton::clicked, this, &MorgueDialog::close);
}

QList<DeadCharacterInfo> MorgueDialog::fetchDeadCharacterData() const
{
    QDir dir("data/saves");
    QStringList allFiles = dir.entryList({"char_*.json"}, QDir::Files);
    QList<DeadCharacterInfo> deadList;

    for (const QString &fileName : allFiles) {
        QFile file(dir.absoluteFilePath(fileName));
        if (!file.open(QIODevice::ReadOnly)) continue;
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        file.close();
        if (!doc.isObject()) continue;

        QVariantMap c = doc.toVariant().toMap();
        DeadCharacterInfo info = {fileName, false, 0};
        info.inCity = c.value("inCity", false).toBool();
        info.dungeonLevel = c.value("DungeonLevel").toInt();
        info.dungeonX = c.value("DungeonX", 0).toInt();
        info.dungeonY = c.value("DungeonY", 0).toInt();

        if (!c.value("isAlive", true).toBool()) deadList.append(info);
    }
    return deadList;
}

bool MorgueDialog::moveBodyToCityInFile(const QString &fileName)
{
    QString filePath = "data/saves/" + fileName;
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) return false;

    QVariantMap c = doc.toVariant().toMap();
    // Fetch only: the body stays dead (isAlive=false, HP=0) but rests at the
    // city gates. Raising happens separately (Raise Character) via
    // resurrectCharacterToParty(), which revives and adds it to the party.
    c["inCity"] = true;
    c["isAlive"] = false;
    c["HP"] = 0;
    c["DungeonLevel"] = 0;
    c["DungeonX"] = 17;
    c["DungeonY"] = 12;

    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    file.write(QJsonDocument(QJsonObject::fromVariantMap(c)).toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

bool MorgueDialog::updateCharacterFile(const QString &fileName)
{
    return moveBodyToCityInFile(fileName);
}

int MorgueDialog::calculateRescueCost(int level) const {
    // Rescue cost scales superlinearly with depth (see DeathRecovery).
    return GoldSinks::rescueCost(level);
}

int MorgueDialog::raiseCost(int characterLevel, bool bodyInCity) {
    // GoldSinks::resurrectionCost takes bodyInDungeon, which is the inverse.
    return GoldSinks::resurrectionCost(characterLevel, !bodyInCity);
}

void MorgueDialog::onActionClicked()
{
    auto *btn = qobject_cast<QPushButton*>(sender());
    QString action = btn->text();
    auto* gsm = gameStateManager::instance();

    QList<DeadCharacterInfo> deadChars = fetchDeadCharacterData();
    if (deadChars.isEmpty()) {
        QMessageBox::information(this, tr("Morgue"), tr("No dead heroes found."));
        return;
    }
    QStringList names;
    for (const auto& info : deadChars) names << info.fileName;
    bool ok;
    QString selected = QInputDialog::getItem(this, action, tr("Select Hero:"), names, 0, false, &ok);
    if (!ok || selected.isEmpty()) return;

    DeadCharacterInfo currentInfo;
    for (const auto& info : deadChars) if (info.fileName == selected) { currentInfo = info; break; }

    if (action == tr("Hire Rescuers") || action == tr("Grab Body")) {
        // Coordinate-based rescuer dispatch: hire an NPC rescuer and send them
        // to the body's recorded dungeon coordinates to retrieve the body and
        // its gear. Cost scales with body depth (GoldSinks); the coords are the
        // retrieval target and are shown to the player.
        QString nameOnly = selected;
        if (nameOnly.endsWith(".json")) nameOnly.chop(5);
        const QString location = currentInfo.inCity
            ? tr("the city gates")
            : tr("Floor %1 at (%2, %3)").arg(currentInfo.dungeonLevel)
                                          .arg(currentInfo.dungeonX)
                                          .arg(currentInfo.dungeonY);
        int cost = calculateRescueCost(currentInfo.dungeonLevel);
        if (!currentInfo.inCity) cost += 500;
        if (gsm->getGold() < cost) {
            QMessageBox::warning(this, tr("Funds"), tr("Rescue requires %1 gold.").arg(cost));
            return;
        }
        const QString prompt = currentInfo.inCity
            ? tr("Retrieve %1 and gear from %2? Cost %3 gold.")
                  .arg(nameOnly).arg(location).arg(cost)
            : tr("Hire an NPC rescuer and dispatch to %1 to retrieve %2 and gear? Cost %3 gold.")
                  .arg(location).arg(nameOnly).arg(cost);
        if (QMessageBox::Yes == QMessageBox::question(this, tr("Hire"), prompt)) {
            gsm->spendGold(cost);
            if (moveBodyToCityInFile(selected)) {
                QMessageBox::information(this, tr("Success"),
                    tr("NPC rescuer retrieved %1 and gear from %2; body is at the city gates (still dead).")
                        .arg(nameOnly).arg(location));
            }
        }
    }
    else if (action == tr("Raise Character")) {
        // Raise a body that has already been fetched to the city.
        QString filePath = "data/saves/" + selected;
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly)) {
            QMessageBox::critical(this, tr("Error"), tr("Could not read %1.").arg(selected));
            return;
        }
        QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        file.close();
        QVariantMap c = doc.toVariant().toMap();
        if (!c.value("inCity", false).toBool()) {
            QMessageBox::warning(this, tr("Not Ready"),
                tr("Fetch %1 from the dungeon first.").arg(selected));
            return;
        }
        if (!gsm->isActiveCharacterInCity()) {
            QMessageBox::critical(this, tr("Error"), tr("You are not in the city!"));
            return;
        }
        int level = gsm->getPC().at(0).level;
        int raiseFee = raiseCost(level, true);  // in-city rate
        if (gsm->getGold() < raiseFee) {
            QMessageBox::warning(this, tr("Funds"),
                tr("Raising %1 costs %2 gold (you have %3).")
                    .arg(selected).arg(raiseFee).arg(gsm->getGold()));
            return;
        }
        if (QMessageBox::Yes != QMessageBox::question(this, tr("Raise"),
                tr("Pay %1 gold to raise %2 and add them to the party?")
                    .arg(raiseFee).arg(selected))) {
            return;
        }
        gsm->spendGold(raiseFee);
        QString nameOnly = selected;
        if (nameOnly.endsWith(".json")) nameOnly.chop(5);
        if (gsm->resurrectCharacterToParty(nameOnly)) {
            QMessageBox::information(this, tr("Success"),
                tr("%1 has been raised and returned to the party!").arg(nameOnly));
        } else {
            QMessageBox::critical(this, tr("Error"), tr("Failed to raise %1.").arg(selected));
        }
    }
}
