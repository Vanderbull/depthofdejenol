#include "game_resources.h"
#include "ResourceManifest.h"
#include <QDebug>
#include <QImage>
#include <QPixmap>

// Static member definition
QHash<QString, QPixmap> GameResources::s_resources;

bool GameResources::loadResources() {
    if (!ResourceManifest::instance()->load()) {
        qWarning() << "Failed to load resource manifest";
        return false;
    }

    // Load critical (startup) resources
    QStringList criticals = ResourceManifest::instance()->criticalResources();
    for (const QString& name : criticals) {
        if (!ResourceManifest::instance()->loadResource(name)) {
            m_failedResources << name;
            qWarning() << "Failed to load critical resource:" << name;
        }
    }

    // Report failures
    if (!m_failedResources.isEmpty()) {
        qWarning() << "Failed to load resources:" << m_failedResources;
        return false;
    }

    // Report successful loading
    qDebug() << "GameResources: Loaded" << criticals.count() << "critical resources";
    return true;
}

QPixmap GameResources::getPixmap(const QString& key) {
    if (s_resources.isEmpty()) {
        loadResources();
    }
    return s_resources.value(key);
}

void GameResources::loadAllResources() {
    if (s_resources.isEmpty()) {
        loadResources();
    } else {
        qDebug() << "Game resources already loaded (skip).";
    }
}
