// steammanager.h
#pragma once

#include <QObject>
#include <QTimer>
#include <QString>

#ifdef HAVE_STEAMWORKS
#include "steam_api.h"
#endif

class SteamManager : public QObject {
    Q_OBJECT
public:
    explicit SteamManager(QObject* parent = nullptr);
    ~SteamManager() override;

    bool init();
    void shutdown();
    bool isAvailable() const { return m_initialized; }
    QString personaName() const;

signals:
    void overlayStateChanged(bool active);
    void initialized(bool ok);

private slots:
    void pumpCallbacks();

private:
    bool m_initialized = false;
    QTimer m_callbackTimer;

#ifdef HAVE_STEAMWORKS
    STEAM_CALLBACK(SteamManager, onGameOverlayActivated, GameOverlayActivated_t);
#endif
};
