#include "engine/content/ContentRegistry.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

bool ContentRegistry::loadBestiary(const QString& path,
                                  QList<QVariantMap>* monsters,
                                  QString* error)
{
    if (!monsters) {
        if (error)
            *error = QStringLiteral("monster list output is null");
        return false;
    }

    monsters->clear();

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("cannot open bestiary: %1").arg(path);
        return false;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        if (error)
            *error = QStringLiteral("bestiary root is not an object");
        return false;
    }

    const QJsonArray array = doc.object().value(QStringLiteral("monsters")).toArray();
    if (array.isEmpty()) {
        if (error)
            *error = QStringLiteral("bestiary contains no monsters");
        return false;
    }

    monsters->reserve(array.size());
    for (const QJsonValue& value : array) {
        const QJsonObject object = value.toObject();
        if (object.isEmpty()) {
            if (error)
                *error = QStringLiteral("bestiary contains an empty monster");
            return false;
        }
        monsters->append(object.toVariantMap());
    }
    return true;
}

const QVariantMap* ContentRegistry::findMonster(const QList<QVariantMap>& monsters,
                                               const QString& name)
{
    for (const QVariantMap& monster : monsters) {
        if (monster.value(QStringLiteral("name")).toString() == name)
            return &monster;
    }
    return nullptr;
}