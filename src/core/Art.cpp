#include "core/Art.h"

#include <QCoreApplication>
#include <QDebug>
#include <QFile>

QHash<QString, QPixmap> Art::s_cache;

QString Art::resolveExisting(const QString& relativePath)
{
    if (relativePath.isEmpty())
        return {};

    // The game may run from the repo root, build/bin, or elsewhere; the build
    // copies resources/ next to the binary, so try all the same locations the
    // bestiary and loaders already use.
    const QStringList candidates = {
        relativePath,
        QCoreApplication::applicationDirPath() + "/" + relativePath,
        QCoreApplication::applicationDirPath() + "/../" + relativePath,
        "../" + relativePath,
    };
    for (const QString& candidate : candidates) {
        if (QFile::exists(candidate))
            return candidate;
    }
    return {};
}

QPixmap Art::pixmap(const QString& relativePath)
{
    if (relativePath.isEmpty())
        return {};

    if (s_cache.contains(relativePath))
        return s_cache.value(relativePath);

    const QString resolved = resolveExisting(relativePath);
    QPixmap pix;
    if (!resolved.isEmpty())
        pix = QPixmap(resolved);

    if (pix.isNull())
        qWarning().noquote() << "Art: missing/unreadable image:" << relativePath;

    // Cache the null result too: a missing asset is a stable content condition,
    // not a per-frame lookup.
    s_cache.insert(relativePath, pix);
    return pix;
}

QString Art::bestiaryImagePath(const QVariantMap& entry)
{
    // The monsters/ folder carries the newer/higher-resolution portraits for
    // picture IDs 1-13; use it when present and fall back to the content image.
    const int picture = entry.value("picture").toInt();
    if (picture > 0) {
        const QString mon =
            QStringLiteral("resources/images/monsters/mon%1.jpg").arg(picture);
        if (!resolveExisting(mon).isEmpty())
            return mon;
    }
    return entry.value("image").toString();
}

QPixmap Art::bestiaryPixmap(const QVariantMap& entry)
{
    return pixmap(bestiaryImagePath(entry));
}

QStringList Art::missingBestiaryImages(const QList<QVariantMap>& entries)
{
    QStringList missing;
    for (const QVariantMap& entry : entries) {
        const QString path = bestiaryImagePath(entry);
        if (path.isEmpty() || pixmap(path).isNull())
            missing << entry.value("name").toString();
    }
    return missing;
}