#include "LoadPartyDialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QHeaderView>

namespace {
// Read the "Members" array from a save file (empty if missing/malformed).
static QJsonArray partyMembersFromSave(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (doc.isNull() || !doc.isObject()) return {};
    const QJsonObject root = doc.object();
    if (root.contains("Party") && root["Party"].isObject())
        return root["Party"].toObject().value("Members").toArray();
    return {};
}
} // namespace

LoadPartyDialog::LoadPartyDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Load Party"));
    setMinimumSize(500, 400);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);

    // Title
    QLabel *titleLabel = new QLabel(tr("Select a Party to Load"));
    QFont titleFont = titleLabel->font();
    titleFont.setPointSize(14);
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    mainLayout->addWidget(titleLabel);

    // Party list
    m_partyList = new QListWidget(this);
    m_partyList->setSelectionMode(QAbstractItemView::SingleSelection);
    mainLayout->addWidget(m_partyList);

    // Preview
    m_previewLabel = new QLabel(tr("Select a party to preview"));
    m_previewLabel->setWordWrap(true);
    m_previewLabel->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    m_previewLabel->setMinimumHeight(150);
    mainLayout->addWidget(m_previewLabel);

    // Buttons
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    m_loadButton = new QPushButton(tr("Load"), this);
    m_cancelButton = new QPushButton(tr("Cancel"), this);
    buttonLayout->addStretch();
    buttonLayout->addWidget(m_loadButton);
    buttonLayout->addWidget(m_cancelButton);
    mainLayout->addLayout(buttonLayout);

    connect(m_partyList, &QListWidget::itemSelectionChanged, this, &LoadPartyDialog::onPartySelected);
    connect(m_loadButton, &QPushButton::clicked, this, &LoadPartyDialog::onLoadClicked);
    connect(m_cancelButton, &QPushButton::clicked, this, &LoadPartyDialog::onCancelClicked);

    loadPartyList();
}

LoadPartyDialog::~LoadPartyDialog() = default;

void LoadPartyDialog::loadPartyList()
{
    m_partyList->clear();
    m_selectedPath.clear();

    // List saved game states from data/saves/ only.
    // Individual character files in data/characters/ are not game states —
    // they are managed by Assemble Party / Create Character.
    QStringList filters;
    filters << "*.json";
    QDir savesDir("data/saves");

    if (savesDir.exists()) {
        QFileInfoList saves = savesDir.entryInfoList(filters, QDir::Files, QDir::Time);
        for (const QFileInfo &fi : saves) {
            // Show a dead-count on the entry when the saved party has losses.
            QString display = fi.completeBaseName();
            int dead = 0;
            for (const QJsonValue &v : partyMembersFromSave(fi.absoluteFilePath())) {
                const QJsonObject m = v.toObject();
                const QString n = m.value("Name").toString();
                if (n == "Empty Slot" || n.isEmpty()) continue;
                if (!m.value("isAlive").toBool(true)) ++dead;
            }
            if (dead > 0) display += QString(" — %1 dead").arg(dead);
            QListWidgetItem *item = new QListWidgetItem(display);
            item->setData(Qt::UserRole, fi.absoluteFilePath());
            m_partyList->addItem(item);
        }
    }
}

void LoadPartyDialog::onPartySelected()
{
    QListWidgetItem *item = m_partyList->currentItem();
    if (!item) {
        m_previewLabel->setText(tr("Select a party to preview"));
        return;
    }

    m_selectedPath = item->data(Qt::UserRole).toString();

    // Try to read party info from the file
    QFile file(m_selectedPath);
    if (!file.open(QIODevice::ReadOnly)) {
        m_previewLabel->setText(tr("Cannot read file"));
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (doc.isNull() || doc.isEmpty()) {
        m_previewLabel->setText(tr("Invalid save file"));
        return;
    }

    QJsonObject root = doc.object();

    // Extract party info with explicit alive/dead status per member
    QStringList lines;
    int alive = 0, dead = 0, totalLevel = 0;

    if (root.contains("Party") && root["Party"].isObject()) {
        const QJsonArray members = root["Party"].toObject().value("Members").toArray();
        for (const QJsonValue &v : members) {
            const QJsonObject member = v.toObject();
            const QString name = member.value("Name").toString();
            const int level = member.value("Level").toInt(1);
            const bool isAlive = member.value("isAlive").toBool(true);
            if (name == "Empty Slot" || name.isEmpty()) continue;
            if (isAlive) { ++alive; lines.append(tr("%1 (Lv %2) — Alive").arg(name).arg(level)); }
            else         { ++dead;  lines.append(tr("%1 (Lv %2) — Dead").arg(name).arg(level)); }
            totalLevel += level;
        }
    }

    if (lines.isEmpty()) {
        m_previewLabel->setText(tr("No party members found"));
        return;
    }

    const int memberCount = alive + dead;
    const QString partyName = QFileInfo(m_selectedPath).completeBaseName();
    QString preview = tr("Party: %1\nMembers: %2 (%3 alive, %4 dead)\nAvg Level: %5\n\n%6")
        .arg(partyName)
        .arg(memberCount)
        .arg(alive)
        .arg(dead)
        .arg(memberCount ? totalLevel / memberCount : 0)
        .arg(lines.join("\n"));

    m_previewLabel->setText(preview);
}

void LoadPartyDialog::onLoadClicked()
{
    if (m_selectedPath.isEmpty()) {
        return;
    }
    accept();
}

void LoadPartyDialog::onCancelClicked()
{
    reject();
}

QString LoadPartyDialog::selectedPartyPath() const
{
    return m_selectedPath;
}
