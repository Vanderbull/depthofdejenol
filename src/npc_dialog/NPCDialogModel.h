#ifndef NPC_DIALOG_MODEL_H
#define NPC_DIALOG_MODEL_H

#include "NPCCatalog.h"

#include <QList>
#include <QString>

// Pure dialog snapshot: a catalog copy plus the selected stable ID. No Qt widgets,
// no lookup by display text. The dialog renders this; the catalog owns definitions.
struct NPCDialogModel {
    QList<NPC> npcs;
    QString selectedId;

    static NPCDialogModel fromCatalog(const QList<NPC>& catalog,
                                      const QString& selectedId = QString()) {
        NPCDialogModel model;
        model.npcs = catalog;

        if (!selectedId.isEmpty()) {
            for (const NPC& npc : catalog) {
                if (npc.id == selectedId) {
                    model.selectedId = selectedId;
                    return model;
                }
            }
        }
        model.selectedId = catalog.isEmpty() ? QString() : catalog.first().id;
        return model;
    }

    const NPC* npcById(const QString& id) const {
        for (const NPC& npc : npcs) {
            if (npc.id == id)
                return &npc;
        }
        return nullptr;
    }

    const NPC* selectedNpc() const {
        return npcById(selectedId);
    }

    void select(const QString& id) {
        if (npcById(id))
            selectedId = id;
    }
};

#endif // NPC_DIALOG_MODEL_H