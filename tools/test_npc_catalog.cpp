#include "npc_dialog/NPCCatalog.h"
#include "npc_dialog/NPCDialogModel.h"

#include <QCoreApplication>
#include <QDebug>
#include <QSet>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    const QList<NPC>& catalog = NPCCatalog::all();
    if (catalog.isEmpty()) {
        qCritical() << "FAIL: NPC catalog is empty";
        return 1;
    }

    QSet<QString> ids;
    for (const NPC& npc : catalog) {
        if (npc.id.isEmpty() || npc.name.isEmpty() || npc.role.isEmpty()
            || npc.location.isEmpty()) {
            qCritical() << "FAIL: incomplete NPC definition" << npc.id << npc.name;
            return 1;
        }
        if (ids.contains(npc.id)) {
            qCritical() << "FAIL: duplicate NPC id" << npc.id;
            return 1;
        }
        ids.insert(npc.id);
        if (NPCCatalog::findById(npc.id) != &npc) {
            qCritical() << "FAIL: findById mismatch for" << npc.id;
            return 1;
        }
        if (!NPCCatalog::findByName(npc.name)) {
            qCritical() << "FAIL: findByName missing for" << npc.name;
            return 1;
        }
    }

    NPCDialogModel model = NPCDialogModel::fromCatalog(catalog);
    if (!model.selectedNpc() || model.selectedNpc()->id != catalog.first().id) {
        qCritical() << "FAIL: model did not select the first catalog entry";
        return 1;
    }

    model.select(catalog.last().id);
    if (!model.selectedNpc() || model.selectedNpc()->id != catalog.last().id) {
        qCritical() << "FAIL: model did not select by ID";
        return 1;
    }

    model.select(QStringLiteral("does-not-exist"));
    if (!model.selectedNpc() || model.selectedNpc()->id != catalog.last().id) {
        qCritical() << "FAIL: model accepted an invalid ID";
        return 1;
    }

    const int expectedHints = catalog.size() == 0 ? 0 : [&] {
        int count = 0;
        for (const NPC& npc : catalog)
            count += npc.hints.size();
        return count;
    }();

    if (NPCCatalog::allHints().size() != expectedHints) {
        qCritical() << "FAIL: allHints count" << NPCCatalog::allHints().size()
                    << "expected" << expectedHints;
        return 1;
    }
    if (NPCCatalog::hintsFromId(catalog.last().id) != catalog.last().hints) {
        qCritical() << "FAIL: hintsFromId mismatch for" << catalog.last().id;
        return 1;
    }

    qInfo().nospace() << "PASS: " << catalog.size()
                     << "NPC(s); stable IDs, model selection, and hints verified";
    return 0;
}