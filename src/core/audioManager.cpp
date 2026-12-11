#include "audioManager.h"
#include <QUrl>

audioManager* audioManager::m_instance = nullptr;

audioManager* audioManager::instance() {
    if (!m_instance) m_instance = new audioManager();
    return m_instance;
}

audioManager::audioManager(QObject* parent) : QObject(parent) {
    m_musicPlayer = new QMediaPlayer(this);
    m_musicOutput = new QAudioOutput(this);
    m_musicPlayer->setAudioOutput(m_musicOutput);
    m_musicOutput->setVolume(0.0f); // Default 0% (mute by default)
}

void audioManager::playMusic(const QString& trackName) {
    // "No Music" checked: never start a track.
    if (m_musicMuted) {
        stopMusic();
        return;
    }
    // Single-song guard: if this exact track is already playing, do nothing
    // (prevents restarting ambience on every location click / show).
    if (m_currentMusicTrack == trackName
        && m_musicPlayer->playbackState() != QMediaPlayer::StoppedState) {
        return;
    }
    m_currentMusicTrack = trackName;
    m_musicPlayer->setSource(QUrl(trackName));
    m_musicPlayer->setLoops(QMediaPlayer::Infinite);
    m_musicPlayer->play();
}

void audioManager::stopMusic() {
    m_currentMusicTrack.clear();
    if (m_musicPlayer->playbackState() != QMediaPlayer::StoppedState) {
        m_musicPlayer->stop();
    }
}

void audioManager::setMusicMuted(bool muted) {
    m_musicMuted = muted;
    if (muted) {
        stopMusic();
    }
}

void audioManager::playSound(const QString& effectName) {
    // If not in cache, load it
    if (!m_sfxCache.contains(effectName)) {
        QSoundEffect* effect = new QSoundEffect(this);
        effect->setSource(QUrl(effectName));
        m_sfxCache.insert(effectName, effect);
    }

    QSoundEffect* sound = m_sfxCache.value(effectName);
    sound->setVolume(m_sfxVolume);
    sound->play();
}

void audioManager::setMusicVolume(float volume) {
    const float clamped = qBound(0.0f, volume, 1.0f);
    m_musicOutput->setVolume(clamped);
    emit musicVolumeChanged(clamped);
}

void audioManager::setSfxVolume(float volume) {
    m_sfxVolume = volume;
    for (QSoundEffect* effect : m_sfxCache.values()) {
        effect->setVolume(volume);
    }
}
void audioManager::stopAllAudio() {
    // 1. Stop the Background Music (single shared player)
    stopMusic();

    // 2. Stop all cached Sound Effects
    for (QSoundEffect* effect : m_sfxCache.values()) {
        if (effect->isPlaying()) {
            effect->stop();
        }
    }
}
