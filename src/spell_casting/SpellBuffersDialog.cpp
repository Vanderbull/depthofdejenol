#include "SpellBuffersDialog.h"
#include "../core/gameStateManager.h"
#include "character.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>

SpellBuffersDialog::SpellBuffersDialog(QWidget* parent, const QString& characterName)
    : QDialog(parent)
    , m_characterName(characterName)
{
    setWindowTitle("Spell Buffers");
    resize(560, 480);

    auto* layout = new QVBoxLayout(this);

    auto* info = new QLabel(
        QString("Spell hotkey buffers for %1\n"
                "Pick a known spell, then click a slot F1-F9 to assign it "
                "(click an occupied slot with nothing selected to clear it).\n"
                "In the dungeon, F1-F9 cast the assigned spells immediately.")
            .arg(characterName), this);
    info->setWordWrap(true);
    layout->addWidget(info);

    // Left: known spells (guild/stat-qualified for the current character).
    auto* leftGroup = new QGroupBox("Known Spells", this);
    auto* leftLayout = new QVBoxLayout(leftGroup);
    m_spellList = new QListWidget(leftGroup);
    leftLayout->addWidget(m_spellList);
    layout->addWidget(leftGroup);

    // Right: the nine hotkey slots.
    auto* rightGroup = new QGroupBox("Hotkey Slots (F1-F9)", this);
    auto* rightLayout = new QVBoxLayout(rightGroup);
    for (int i = 0; i < 9; ++i) {
        m_slotButtons[i] = new QPushButton(rightGroup);
        m_slotButtons[i]->setMinimumHeight(28);
        connect(m_slotButtons[i], &QPushButton::clicked, this, [this, i] { onSlotClicked(i); });
        rightLayout->addWidget(m_slotButtons[i]);
    }
    auto* clearAll = new QPushButton("Clear All", rightGroup);
    connect(clearAll, &QPushButton::clicked, this, &SpellBuffersDialog::onClearAll);
    rightLayout->addWidget(clearAll);
    layout->addWidget(rightGroup);

    // Snapshot the current character's known spells.
    gameStateManager* gsm = gameStateManager::instance();
    const auto members = gsm->getPartyMembers();
    const Character* current = nullptr;
    const QString want = gsm->getGameValue("CurrentCharacterName").toString();
    for (const Character& c : members) {
        if (c.name == want) { current = &c; break; }
    }
    if (!current && !members.isEmpty())
        current = &members[0];
    if (current)
        m_knownSpells = SpellBook::instance().spellsFor(*current);

    for (const SpellDef& s : m_knownSpells) {
        auto* item = new QListWidgetItem(QString("%1  [%2 mana]").arg(s.name).arg(s.mana));
        item->setData(Qt::UserRole, s.name);
        m_spellList->addItem(item);
    }
    if (m_knownSpells.isEmpty())
        m_spellList->addItem("No known spells (raise a guild / meet stat requirements)");

    // Load existing buffers.
    m_slots = gsm->getSpellBuffers(characterName);
    refreshSlots();

    auto* btnLayout = new QHBoxLayout;
    auto* ok = new QPushButton("OK", this);
    auto* cancel = new QPushButton("Cancel", this);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    btnLayout->addStretch();
    btnLayout->addWidget(ok);
    btnLayout->addWidget(cancel);
    layout->addLayout(btnLayout);
}

void SpellBuffersDialog::refreshSlots()
{
    for (int i = 0; i < 9; ++i) {
        const QString key = QString::number(i + 1);
        const QString assigned = m_slots.value(key);
        m_slotButtons[i]->setText(QString("F%1: %2")
                                     .arg(i + 1)
                                     .arg(assigned.isEmpty() ? "(empty)" : assigned));
    }
}

void SpellBuffersDialog::onSlotClicked(int slot)
{
    const QString key = QString::number(slot + 1);
    QListWidgetItem* sel = m_spellList->currentItem();
    if (sel) {
        m_slots[key] = sel->data(Qt::UserRole).toString();
    } else if (m_slots.contains(key)) {
        m_slots.remove(key); // occupied slot, nothing selected -> clear
    }
    refreshSlots();
}

void SpellBuffersDialog::onClearAll()
{
    m_slots.clear();
    refreshSlots();
}

void SpellBuffersDialog::accept()
{
    gameStateManager::instance()->setSpellBuffers(m_characterName, m_slots);
    QDialog::accept();
}