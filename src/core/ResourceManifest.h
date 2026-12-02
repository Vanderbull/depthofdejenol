#ifndef RESOURCEMATRIXMANAGER_H
#define RESOURCEMATRIXMANAGER_H

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QStringList>

class ResourceManifest : public QObject {
    Q_OBJECT
public:
    static ResourceManifest* instance();

    // Load manifest from resources/manifest.json
    bool load();

    // Check if a resource exists
    bool hasResource(const QString& name) const;

    // Get the file path for a resource
    QString resourcePath(const QString& name) const;

    // Load a resource into memory (returns true if loaded)
    bool loadResource(const QString& name);

    // Get list of critical (startup) resources
    QStringList criticalResources() const;

    // Get list of all resources
    QStringList allResources() const;

    // Report which resources failed to load
    QStringList failedResources() const;

    // Get resource file type (image/audio/etc.)
    QString filePathType(const QString& path) const;

private:
    explicit ResourceManifest(QObject* parent = nullptr);
    static ResourceManifest* m_instance;

    QVariantMap m_data;
    QStringList m_failed;
};

#endif // RESOURCEMATRIXMANAGER_H
