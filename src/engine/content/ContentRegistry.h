#ifndef ENGINE_CONTENT_CONTENT_REGISTRY_H
#define ENGINE_CONTENT_CONTENT_REGISTRY_H

#include <QList>
#include <QString>
#include <QVariantMap>

// Content registry for engine-owned data. The first slice loads the curated
// bestiary so combat/content tests do not depend on game-state boot.
class ContentRegistry
{
public:
    static bool loadBestiary(const QString& path,
                            QList<QVariantMap>* monsters,
                            QString* error = nullptr);
    static const QVariantMap* findMonster(const QList<QVariantMap>& monsters,
                                         const QString& name);
};

#endif // ENGINE_CONTENT_CONTENT_REGISTRY_H