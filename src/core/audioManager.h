#ifndef audioManager_H
#define audioManager_H

#include <QObject>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QSoundEffect>
#include <QMap>

class audioManager : public QObject {
    Q_OBJECT

public:
    static audioManager* instance();

    // Controls
    void playMusic(const QString& trackName);
    void playSound(const QString& effectName);
    void setMusicVolume(float volume); // 0.0 to 1.0
    float getMusicVolume() const { return m_musicOutput->volume(); }
    void setSfxVolume(float volume);
    float getSfxVolume() const { return m_sfxVolume; }
    void stopAllAudio();
    void stopMusic();          // Stop background music only (leaves SFX running)
    void setMusicMuted(bool muted); // "No Music" checkbox state
    bool isMusicMuted() const { return m_musicMuted; }

private:
    explicit audioManager(QObject* parent = nullptr);
    static audioManager* m_instance;

    QMediaPlayer* m_musicPlayer;
    QAudioOutput* m_musicOutput;
    // Cache for sound effects to prevent lag on playback
    QMap<QString, QSoundEffect*> m_sfxCache;

    float m_sfxVolume = 0.0f; // 0.0 = muted by default
    QString m_currentMusicTrack; // Track currently loaded on m_musicPlayer (single-song guard)
    bool m_musicMuted = false;   // "No Music" checkbox: suppress all music playback
signals:
    void musicVolumeChanged(float volume);
};

#endif
