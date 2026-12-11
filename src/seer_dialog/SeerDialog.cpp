#include "SeerDialog.h"
#include "core/CityDialogSize.h"
#include <QMessageBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVariantMap>
#include <QStringList>
#include <QCoreApplication>
#include <QDir>

void loadStyleSheet(QWidget* widget, const QString& sheetName) 
{
    QFile file(sheetName);
    if (file.open(QFile::ReadOnly | QFile::Text)) {
        QTextStream ts(&file);
        widget->setStyleSheet(ts.readAll());
        file.close();
    }
}

// Charge `cost` from the party gold if affordable. Returns false (with a
// warning) when the party cannot pay. The caller looks the target up FIRST so
// a missing name never costs gold.
bool SeerDialog::paySeer(int cost)
{
    gameStateManager* gsm = gameStateManager::instance();
    if (gsm->getPartyGold() < cost) {
        QMessageBox::warning(this, "Seer",
            QString("You need %1 gold for this divination.").arg(cost));
        return false;
    }
    gsm->spendPartyGold(cost);
    return true;
}

// Refresh the live party-gold readout shown in the dialog.
void SeerDialog::refreshGoldLabel()
{
    if (!goldLabel) return;
    goldLabel->setText(QString("Party Gold: %1").arg(gameStateManager::instance()->getPartyGold()));
}

// --- Diviners: look up a REAL named target in the game data and reveal its
// actual location/status. Returns an empty string when the name matches nothing.
// All three use the search field (targeted) and replace the old random/hardcoded
// behaviour.

// Character: scan data/characters/*.json for a matching Name.
QString SeerDialog::divineCharacter(const QString& term) const
{
    QDir charDir("data/characters/");
    const auto files = charDir.entryList(QStringList() << "*.json", QDir::Files);
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto& fn : files) {
            QFile file(charDir.absoluteFilePath(fn));
            if (!file.open(QIODevice::ReadOnly)) continue;
            const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            file.close();
            if (!doc.isObject()) continue;
            const QVariantMap c = doc.toVariant().toMap();
            const QString name = c.value("Name").toString();
            const bool exact = name.compare(term, Qt::CaseInsensitive) == 0;
            const bool substr = name.contains(term, Qt::CaseInsensitive);
            if ((pass == 0 && !exact) || (pass == 1 && !substr)) continue;

            const QString level = QString::number(c.value("Level").toInt());
            const QVariantMap guilds = c.value("GuildLevels").toMap();
            QStringList guildList;
            for (auto it = guilds.constBegin(); it != guilds.constEnd(); ++it)
                if (it.value().toInt() > 0) guildList << it.key();
            const QString guild = guildList.isEmpty() ? "None" : guildList.join(", ");
            const bool alive = c.value("isAlive", true).toBool();
            const QString status = alive ? "Living" : "Deceased (ghost)";
            const int dx = c.value("DungeonX", 0).toInt();
            const int dy = c.value("DungeonY", 0).toInt();
            const int dlevel = c.value("DungeonLevel", 0).toInt();
            const bool inCity = c.value("inCity", false).toBool();
            QString loc;
            if (inCity) loc = "the city gates";
            else if (dlevel > 0) loc = QString("Floor %1, [%2, %3]").arg(dlevel).arg(dx).arg(dy);
            else loc = "unknown";

            return QString(
                "<b>%1</b><br/>"
                "Status: %2<br/>"
                "Level: %3 &nbsp; Guilds: %4<br/>"
                "Location: %5")
                .arg(name, status, level, guild, loc);
        }
    }
    return {};
}

// Monster: look the name up in the monster data; reveal the floor it is found
// on (levelFound). No hardcoded placeholders.
QString SeerDialog::divineMonster(const QString& term) const
{
    const auto monsters = gameStateManager::instance()->getMonsterData();
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto& m : monsters) {
            const QString name = m.value("name").toString();
            const bool exact = name.compare(term, Qt::CaseInsensitive) == 0;
            const bool substr = name.contains(term, Qt::CaseInsensitive);
            if ((pass == 0 && !exact) || (pass == 1 && !substr)) continue;
            const int floor = m.value("levelFound", m.value("level", 0)).toInt();
            const int mlevel = m.value("level", floor).toInt();
            return QString("The Seer finds <b>%1</b> on <b>Floor %2</b> (encounter level %3).")
                .arg(name).arg(floor).arg(mlevel);
        }
    }
    return {};
}

// Item: placed items carry an exact tile; otherwise check whether it is a known
// item (exists / obtainable).
QString SeerDialog::divineItem(const QString& term) const
{
    gameStateManager* gsm = gameStateManager::instance();
    // 1. Placed items — exact location.
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto& pi : gsm->getPlacedItems()) {
            const bool exact = pi.itemName.compare(term, Qt::CaseInsensitive) == 0;
            const bool substr = pi.itemName.contains(term, Qt::CaseInsensitive);
            if ((pass == 0 && !exact) || (pass == 1 && !substr)) continue;
            return QString("The Seer pins <b>%1</b> to <b>Floor %2, Tile [%3, %4]</b>.")
                .arg(pi.itemName).arg(pi.level).arg(pi.x).arg(pi.y);
        }
    }
    // 2. Catalog — exists / obtainable.
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto& item : gsm->itemData()) {
            const QString name = item.value("name").toString();
            const bool exact = name.compare(term, Qt::CaseInsensitive) == 0;
            const bool substr = name.contains(term, Qt::CaseInsensitive);
            if ((pass == 0 && !exact) || (pass == 1 && !substr)) continue;
            return QString("<b>%1</b> exists in the world — available at the General Store and in dungeon treasure.")
                .arg(name);
        }
    }
    return {};
}

SeerDialog::SeerDialog(QWidget *parent)
    : QDialog(parent)
{
    // 1. Get the directory of THIS .cpp file
    // __FILE__ is a built-in macro that gives the path to SeerDialog.cpp
    QFileInfo fileInfo(__FILE__);
    QString dir = fileInfo.absolutePath();
    // 2. Build the path to the .qss file in the same folder
    QString qssPath = dir + "/../qss/SeerDialog.qss";
    // 3. Load and apply the style
    QFile styleFile(qssPath);
    if (styleFile.open(QFile::ReadOnly | QFile::Text)) {
        QTextStream ts(&styleFile);
        this->setStyleSheet(ts.readAll());
        styleFile.close();
    } else {
        qDebug() << "Style file not found at:" << qssPath;
    }
    setWindowTitle("The Seer");
    applyCityDialogSize(this);
    // --- Widgets ---
    welcomeLabel = new QLabel("Welcome to the City Seer! Enter a name, then choose a target.", this);
    welcomeLabel->setObjectName("welcomeLabel"); // Assign ID for CSS targeting
    welcomeLabel->setAlignment(Qt::AlignCenter);
    characterButton = new QPushButton("Character", this);
    monsterButton = new QPushButton("Monster", this);
    itemButton = new QPushButton("Item", this);
    exitButton = new QPushButton("Exit", this);
    // Define and initialize the search field
    searchLineEdit = new QLineEdit(this);
    searchLineEdit->setPlaceholderText("Enter the name to divine...");
    searchLineEdit->setObjectName("searchField");
    // Live party-gold readout (refreshed before/after each divination)
    goldLabel = new QLabel(this);
    goldLabel->setObjectName("goldLabel");
    goldLabel->setAlignment(Qt::AlignRight);
    refreshGoldLabel();
    // --- Layouts ---
    buttonLayout = new QHBoxLayout();
    buttonLayout->addWidget(characterButton);
    buttonLayout->addWidget(monsterButton);
    buttonLayout->addWidget(itemButton);
    mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(welcomeLabel);
    mainLayout->addWidget(searchLineEdit);
    mainLayout->addWidget(goldLabel, 0, Qt::AlignRight);
    mainLayout->addLayout(buttonLayout);
    mainLayout->addStretch(); // Pushes buttons to the top
    mainLayout->addWidget(exitButton, 0, Qt::AlignRight); // Align exit button to the bottom right
    // --- Connections ---
    connect(characterButton, &QPushButton::clicked, this, &SeerDialog::on_characterButton_clicked);
    connect(monsterButton, &QPushButton::clicked, this, &SeerDialog::on_monsterButton_clicked);
    connect(itemButton, &QPushButton::clicked, this, &SeerDialog::on_itemButton_clicked);
    connect(exitButton, &QPushButton::clicked, this, &SeerDialog::on_exitButton_clicked);
    // Set layout for the dialog
    setLayout(mainLayout);
}

void SeerDialog::on_characterButton_clicked()
{
    refreshGoldLabel();
    const QString term = searchLineEdit->text().trimmed();
    if (term.isEmpty()) { QMessageBox::warning(this, "The Seer", "Enter a character name to divine."); return; }
    const QString info = divineCharacter(term);
    if (info.isEmpty()) { QMessageBox::information(this, "The Seer", QString("The Seer finds no character named '%1'.").arg(term)); return; }
    if (!paySeer(50)) return;
    refreshGoldLabel();
    QMessageBox::information(this, "Seer Insight", info);
}

void SeerDialog::on_monsterButton_clicked()
{
    refreshGoldLabel();
    const QString term = searchLineEdit->text().trimmed();
    if (term.isEmpty()) { QMessageBox::warning(this, "The Seer", "Enter a monster name to divine."); return; }
    const QString info = divineMonster(term);
    if (info.isEmpty()) { QMessageBox::information(this, "The Seer", QString("The Seer finds no monster named '%1'.").arg(term)); return; }
    if (!paySeer(50)) return;
    refreshGoldLabel();
    QMessageBox::information(this, "Seer Insight", info);
}

void SeerDialog::on_itemButton_clicked()
{
    refreshGoldLabel();
    const QString term = searchLineEdit->text().trimmed();
    if (term.isEmpty()) { QMessageBox::warning(this, "The Seer", "Enter an item name to divine."); return; }
    const QString info = divineItem(term);
    if (info.isEmpty()) { QMessageBox::information(this, "The Seer", QString("The Seer finds no item named '%1'.").arg(term)); return; }
    int depth = gameStateManager::instance()->getGameValue("DungeonLevel").toInt();
    if (depth < 1) depth = 1;
    const int cost = 500 + depth * 150;
    if (!paySeer(cost)) return;
    refreshGoldLabel();
    QMessageBox::information(this, "Seer Insight", info);
}

void SeerDialog::on_exitButton_clicked()
{
    accept();
}

SeerDialog::~SeerDialog(){}