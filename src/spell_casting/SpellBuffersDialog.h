#ifndef SPELLBUFFERSDIALOG_H
#define SPELLBUFFERSDIALOG_H

#include <QDialog>
#include <QString>
#include <QMap>
#include <QList>
#include "SpellBook.h"

class QListWidget;
class QPushButton;
class Character;

// Edit per-character spell hotkey buffers: assign known (guild/stat-qualified)
// spells to slots F1-F9, which cast quickly in the dungeon.
class SpellBuffersDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SpellBuffersDialog(QWidget *parent, const QString& characterName);

protected:
    void accept() override; // persist buffers on OK

private slots:
    void onSlotClicked(int slot);
    void onClearAll();

private:
    void refreshSlots();

    QString m_characterName;
    QListWidget* m_spellList = nullptr;
    QPushButton* m_slotButtons[9]{};
    QMap<QString, QString> m_slots; // "1".."9" -> spell name
    QList<SpellDef> m_knownSpells;
};

#endif // SPELLBUFFERSDIALOG_H