#include "ResourceManifest.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonValue>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>

ResourceManifest* ResourceManifest::m_instance = nullptr;

ResourceManifest* ResourceManifest::instance() {
    if (!m_instance) m_instance = new ResourceManifest();
    return m_instance;
}

ResourceManifest::ResourceManifest(QObject* parent) : QObject(parent) {}

bool ResourceManifest::load() {
    // Try multiple candidate paths (relative, build/bin, embedded QRC)
    QStringList paths = {
        "resources/manifest.json",
        "build/bin/resources/manifest.json",
        ":/resources/manifest.json"
    };

    for (const QString& path : paths) {
        QFile file(path);
        if (file.open(QIODevice::ReadOnly)) {
            QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            if (!doc.isEmpty()) {
                m_data = doc.object().toVariantMap();
                qDebug() << "ResourceManifest loaded from:" << path;
                return true;
            }
        }
    }

    qWarning() << "ResourceManifest: could not find manifest.json";
    return false;
}

bool ResourceManifest::hasResource(const QString& name) const {
    if (m_data.contains("resources") && m_data["resources"].canConvert(QMetaType::QVariantMap)) {
        QVariantMap resources = m_data["resources"].toMap();
        return resources.contains(name);
    }
    return false;
}

QString ResourceManifest::resourcePath(const QString& name) const {
    if (!m_data.contains("resources") || !m_data["resources"].canConvert(QMetaType::QVariantMap)) {
        return QString();
    }

    QVariantMap resources = m_data["resources"].toMap();
    if (resources.contains(name) && resources[name].canConvert(QMetaType::QVariantMap)) {
        QVariantMap res = resources[name].toMap();
        if (res.contains("path")) {
            return res["path"].toString();
        }
    }
    return QString();
}

bool ResourceManifest::loadResource(const QString& name) {
    QString path = resourcePath(name);
    if (path.isEmpty()) {
        m_failed.append(name);
        qWarning() << "ResourceManifest" << name << "has no path in manifest";
        return false;
    }

    QFile file(path);
    if (!file.exists()) {
        m_failed.append(name);
        qWarning() << "ResourceManifest" << name << "not found at" << path;
        return false;
    }

    // Try to load the file into memory based on type
    QString type = filePathType(path);
    if (type == "image") {
        // QImage can be loaded from QFile
        // Store in a QHash<QString, QImage> or similar
        qDebug() << "Loading image resource:" << name << path;
    } else if (type == "audio") {
        // QSoundEffect or QMediaPlayer can load from file path
        qDebug() << "Loading audio resource:" << name << path;
    } else {
        qWarning() << "Unknown resource type for" << name;
        return false;
    }

    return true;
}

QString ResourceManifest::filePathType(const QString& path) const {
    // Simple heuristic based on file extension
    QString ext = QFileInfo(path).suffix().toLower();
    if (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "gif" || ext == "bmp") {
        return "image";
    } else if (ext == "ogg" || ext == "mp3" || ext == "wav" || ext == "mid" || ext == "midi") {
        return "audio";
    }
    return "unknown";
}

QStringList ResourceManifest::criticalResources() const {
    QStringList result;
    if (!m_data.contains("resources") || !m_data["resources"].canConvert(QMetaType::QVariantMap)) {
        return result;
    }

    QVariantMap resources = m_data["resources"].toMap();
    for (auto it = resources.begin(); it != resources.end(); ++it) {
        if (it.value().canConvert(QMetaType::QVariantMap)) {
            QVariantMap res = it.value().toMap();
            if (res.contains("priority") && res["priority"].toString() == "critical") {
                result << it.key();
            }
        }
    }
    return result;
}

QStringList ResourceManifest::allResources() const {
    QStringList result;
    if (m_data.contains("resources") && m_data["resources"].canConvert(QMetaType::QVariantMap)) {
        result = m_data["resources"].toMap().keys();
    }
    return result;
}

QStringList ResourceManifest::failedResources() const {
    return m_failed;
}
