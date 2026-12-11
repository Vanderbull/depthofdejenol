// steammanager.cpp
#include "steammanager.h"

SteamManager::SteamManager(QObject* parent)
    : QObject(parent)
{
    connect(&m_callbackTimer, &QTimer::timeout, this, &SteamManager::pumpCallbacks);
    // ~50-100 ms (10-20 Hz) is plenty for menus/UI; use a shorter interval in fast action loops
    m_callbackTimer.setInterval(50);
}

SteamManager::~SteamManager() {
    shutdown();
}

bool SteamManager::init() {
#ifdef HAVE_STEAMWORKS
    if (m_initialized) {
        return true;
    }

    // Note: when running directly with steam_appid.txt (like "480"),
    // SteamAPI_RestartAppIfNecessary returns false so you stay in your debugger/IDE.
    if (SteamAPI_RestartAppIfNecessary(480)) {
        return false;
    }

    if (!SteamAPI_Init()) {
        m_initialized = false;
        emit initialized(false);
        return false;
    }

    m_initialized = true;
    m_callbackTimer.start();
    emit initialized(true);
    return true;
#else
    emit initialized(false);
    return false;
#endif
}

void SteamManager::shutdown() {
#ifdef HAVE_STEAMWORKS
    m_callbackTimer.stop();
    if (m_initialized) {
        SteamAPI_Shutdown();
        m_initialized = false;
    }
#endif
}

QString SteamManager::personaName() const {
#ifdef HAVE_STEAMWORKS
    if (!m_initialized || !SteamFriends()) {
        return {};
    }
    return QString::fromUtf8(SteamFriends()->GetPersonaName());
#else
    return {};
#endif
}

void SteamManager::pumpCallbacks() {
#ifdef HAVE_STEAMWORKS
    if (m_initialized) {
        SteamAPI_RunCallbacks();
    }
#endif
}

#ifdef HAVE_STEAMWORKS
void SteamManager::onGameOverlayActivated(GameOverlayActivated_t* pCallback) {
    if (pCallback) {
        emit overlayStateChanged(pCallback->m_bActive != 0);
    }
}
#endif
