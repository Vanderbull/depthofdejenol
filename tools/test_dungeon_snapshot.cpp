#include "core/DungeonLevelState.h"

#include <QCoreApplication>
#include <QDebug>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    LevelSnapshot snap;
    snap.level = 2;
    snap.depth = 2;
    snap.generated = true;
    snap.roomTiles.insert({3, 4});
    snap.roomTiles.insert({5, 6});
    snap.monsterPositions.insert({7, 8}, QStringLiteral("Orc"));

    const QVariantMap saved = snap.toMap();
    LevelSnapshot loaded;
    loaded.loadFromMap(saved);

    if (loaded.level != snap.level || loaded.depth != snap.depth
        || loaded.generated != snap.generated
        || loaded.roomTiles != snap.roomTiles
        || loaded.monsterPositions != snap.monsterPositions) {
        qCritical() << "FAIL: dungeon snapshot roundtrip"
                    << "rooms" << loaded.roomTiles << snap.roomTiles
                    << "monsters" << loaded.monsterPositions << snap.monsterPositions;
        return 1;
    }

    qInfo("PASS: dungeon snapshot roomTiles/monsters roundtrip");
    return 0;
}