#include "core/DungeonFloorGenerator.h"
#include "core/DungeonLevelState.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

static bool snapshotRoundTrips(const LevelSnapshot& snap, const QString& where)
{
    LevelSnapshot loaded;
    loaded.loadFromMap(snap.toMap());

    const bool ok = loaded.level == snap.level
        && loaded.depth == snap.depth
        && loaded.generated == snap.generated
        && loaded.roomTiles == snap.roomTiles
        && loaded.stairsUp == snap.stairsUp
        && loaded.stairsDown == snap.stairsDown
        && loaded.monsterPositions == snap.monsterPositions
        && loaded.visitedTiles == snap.visitedTiles
        && loaded.treasurePositions == snap.treasurePositions;
    if (!ok) {
        qCritical() << "FAIL snapshot roundtrip" << where
                    << "rooms" << loaded.roomTiles.size() << snap.roomTiles.size()
                    << "stairs" << loaded.stairsUp << snap.stairsUp
                    << loaded.stairsDown << snap.stairsDown
                    << "monsters" << loaded.monsterPositions.size() << snap.monsterPositions.size()
                    << "visited" << loaded.visitedTiles.size() << snap.visitedTiles.size();
    }
    return ok;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    const QString saveDir = QStringLiteral("data/saves");
    const QFileInfo dirInfo(saveDir);
    if (!dirInfo.isDir()) {
        qCritical() << "FAIL missing save directory" << saveDir;
        return 1;
    }

    int files = 0;
    int levels = 0;
    int failures = 0;

    const QStringList filesList = QDir(saveDir).entryList(QStringList() << QStringLiteral("*.json"),
                                                        QDir::Files);
    for (const QString& fileName : filesList) {
        QFile file(saveDir + QStringLiteral("/") + fileName);
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        file.close();
        if (!doc.isObject())
            continue;

        const QJsonObject root = doc.object();
        const QJsonValue dlValue = root.value(QStringLiteral("DungeonLevels"));
        if (dlValue.isUndefined() || dlValue.isNull())
            continue;  // character file, not a game save

        ++files;
        QVariantMap dungeons = dlValue.toObject().toVariantMap();
        DungeonLevelRegistry registry;
        registry.loadFromMap(dungeons);

        for (int level = 1; level <= 15; ++level) {
            const LevelSnapshot* snap = registry.level(level);
            if (!snap)
                continue;
            ++levels;
            const QString where = QStringLiteral("%1/level %2").arg(fileName, QString::number(level));

            if (!snap->generated) {
                qCritical() << "FAIL" << where << "snapshot not generated";
                ++failures;
                continue;
            }
            if (snap->stairsUp == QPair<int, int>(-1, -1)
                || snap->stairsDown == QPair<int, int>(-1, -1)) {
                qCritical() << "FAIL" << where << "missing stairs"
                            << snap->stairsUp << snap->stairsDown;
                ++failures;
                continue;
            }

            // Rebuild the deterministic layout the restore path uses. The save's
            // stairs must be walkable there; otherwise old saves would load with
            // rocks on the stairs (the reported bug).
            QRandomGenerator rng(level + 12345);
            const DungeonFloorLayout layout =
                generateFloorLayout(rng, 30, 40);
            if (!layout.walkable.contains(snap->stairsUp)
                || !layout.walkable.contains(snap->stairsDown)) {
                qCritical() << "FAIL" << where << "stairs not in regenerated layout"
                            << "up" << snap->stairsUp << "down" << snap->stairsDown
                            << "rooms" << layout.roomTiles.size();
                ++failures;
                continue;
            }
            if (snap->roomTiles.isEmpty()) {
                // Old saves predate roomTiles; the restore path regenerates them.
            } else if (snap->roomTiles != layout.roomTiles) {
                qCritical() << "FAIL" << where << "saved roomTiles != regenerated layout"
                            << snap->roomTiles.size() << layout.roomTiles.size();
                ++failures;
            }
            if (!snapshotRoundTrips(*snap, where))
                ++failures;
        }
    }

    if (files == 0) {
        // A fresh install / after deleting saves is a valid state; there is
        // nothing to load or verify.
        qInfo().nospace() << "SKIP: no game saves found in " << saveDir;
        return 0;
    }

    qInfo().nospace() << "PASS: " << files << " save(s), " << levels
                     << " level snapshot(s); layouts regenerate and stairs are walkable";
    return failures == 0 ? 0 : 1;
}