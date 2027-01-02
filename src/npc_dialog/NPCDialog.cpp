#include "NPCDialog.h"
#include "core/CityDialogSize.h"
#include "core/CityHeader.h"
#include <QtWidgets>
#include <QMessageBox>

QList<NPC> NPCDialog::allNPCs() {
    return NPCCatalog::all();
}

NPC NPCDialog::npcByName(const QString& name) {
    const NPC* npc = NPCCatalog::findByName(name);
    return npc ? *npc : NPC{};
}

QStringList NPCDialog::allHints() {
    return NPCCatalog::allHints();
}

QStringList NPCDialog::hintsFrom(const QString& name) {
    const NPC* npc = NPCCatalog::findByName(name);
    return npc ? npc->hints : QStringList{};
}

// --- UI ---

NPCDialog::NPCDialog(QWidget *parent) : QDialog(parent) {
    setupUi();
    m_model = NPCDialogModel::fromCatalog(NPCCatalog::all());
    refreshList();
}

NPCDialog::~NPCDialog() = default;

void NPCDialog::setupUi() {
    setWindowTitle(tr("NPCs"));
    applyCityDialogSize(this);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(new CityHeader("NPCs", this, true));

    auto *filterLayout = new QHBoxLayout;
    filterLayout->addWidget(new QLabel(tr("NPCs:")));
    mainLayout->addLayout(filterLayout);

    m_npcList = new QListWidget;
    m_npcList->setMaximumWidth(200);
    mainLayout->addWidget(m_npcList);

    m_detailText = new QTextEdit;
    m_detailText->setReadOnly(true);
    mainLayout->addWidget(m_detailText);

    m_nameLabel = new QLabel;
    m_nameLabel->setStyleSheet("font-weight: bold; font-size: 14px;");
    mainLayout->addWidget(m_nameLabel);

    m_roleLabel = new QLabel;
    mainLayout->addWidget(m_roleLabel);

    auto *btnLayout = new QHBoxLayout;
    m_talkBtn = new QPushButton(tr("Talk"));
    m_hintBtn = new QPushButton(tr("Hints"));
    m_exitBtn = new QPushButton(tr("Exit"));
    btnLayout->addWidget(m_talkBtn);
    btnLayout->addWidget(m_hintBtn);
    btnLayout->addStretch();
    btnLayout->addWidget(m_exitBtn);
    mainLayout->addLayout(btnLayout);

    connect(m_npcList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current, QListWidgetItem *previous) {
                Q_UNUSED(previous);
                onNPCSelected(current);
            });
    connect(m_talkBtn, &QPushButton::clicked, this, &NPCDialog::onTalkClicked);
    connect(m_hintBtn, &QPushButton::clicked, this, &NPCDialog::onHintClicked);
    connect(m_exitBtn, &QPushButton::clicked, this, &NPCDialog::onExitClicked);
}

void NPCDialog::refreshList() {
    const QString previous = m_model.selectedId;
    m_npcList->clear();

    for (const NPC& n : m_model.npcs) {
        auto* item = new QListWidgetItem(n.name, m_npcList);
        item->setData(Qt::UserRole, n.id);
    }

    int row = -1;
    for (int i = 0; i < m_npcList->count(); ++i) {
        if (m_npcList->item(i)->data(Qt::UserRole).toString() == previous) {
            row = i;
            break;
        }
    }
    if (row < 0 && m_npcList->count() > 0)
        row = 0;
    if (row >= 0)
        m_npcList->setCurrentRow(row);
}

void NPCDialog::refreshDetail() {
    QListWidgetItem *item = m_npcList->currentItem();
    if (!item) return;

    m_model.select(item->data(Qt::UserRole).toString());
    const NPC* n = m_model.selectedNpc();
    if (!n) return;

    m_nameLabel->setText(n->name);
    m_roleLabel->setText(tr("Role: %1 — %2").arg(n->role, n->location));

    m_detailText->setHtml(tr("<b>%1</b><br><i>%2</i><br><br>"
                              "<b>Personality:</b> %3<br><br>"
                              "<b>Greeting:</b> \"%4\"")
        .arg(n->name, n->role, n->personality, n->greeting));
}

void NPCDialog::onNPCSelected(QListWidgetItem *item) {
    if (!item) return;
    m_model.select(item->data(Qt::UserRole).toString());
    refreshDetail();
}

void NPCDialog::onTalkClicked() {
    QListWidgetItem *item = m_npcList->currentItem();
    if (!item) return;
    m_model.select(item->data(Qt::UserRole).toString());
    const NPC* n = m_model.selectedNpc();
    if (!n) return;

    m_detailText->setHtml(tr("<b>%1</b><br><i>%2</i><br><br>"
                              "<b>Personality:</b> %3<br><br>"
                              "<b>Greeting:</b> \"%4\"")
        .arg(n->name, n->role, n->personality, n->greeting));
}

void NPCDialog::onHintClicked() {
    QListWidgetItem *item = m_npcList->currentItem();
    if (!item) return;
    m_model.select(item->data(Qt::UserRole).toString());
    const NPC* n = m_model.selectedNpc();
    if (!n) return;

    QStringList lines;
    for (const QString& hint : n->hints) {
        lines << tr("• %1").arg(hint);
    }

    m_detailText->setHtml(tr("<b>%1</b><br><i>%2</i><br><br>"
                              "<b>Dungeon Hints:</b><br>%3")
        .arg(n->name, n->role, lines.join("<br>")));
}

void NPCDialog::onExitClicked() {
    accept();
}
