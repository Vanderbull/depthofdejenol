#ifndef ART_H
#define ART_H

#include <QHash>
#include <QList>
#include <QPixmap>
#include <QString>
#include <QStringList>
#include <QVariantMap>

// Shared art loading: resolve content image paths against cwd/binary/root,
// cache pixmaps, and provide data-driven bestiary portraits with a fallback.
class Art
{
public:
    static QPixmap pixmap(const QString& relativePath);
    static QString bestiaryImagePath(const QVariantMap& entry);
    static QPixmap bestiaryPixmap(const QVariantMap& entry);
    static QStringList missingBestiaryImages(const QList<QVariantMap>& entries);

private:
    static QString resolveExisting(const QString& relativePath);
    static QHash<QString, QPixmap> s_cache;
};

#endif // ART_H