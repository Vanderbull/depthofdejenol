#ifndef SOUNDEFFECTS_H
#define SOUNDEFFECTS_H

#include <QString>
#include <QStringList>

// Preview-tool stub: the combat action path plays sounds, but the render
// preview has no audio device/Q_OBJECT moc dependency. Replaces the real
// header only for this tool (-I stub first), never for the game.
class SoundEffects
{
public:
    enum class Type {
        Hit, Miss, CriticalHit, SpellCast, Death, Victory, LevelUp,
        Trap, DoorOpen, SecretDoor, Stairs, Rest, Gold, Click, Error
    };

    static SoundEffects* instance();
    bool play(Type type);
    bool play(const QString& name);
    QStringList availableSounds() const;
    static QString typeName(Type type);

private:
    SoundEffects() = default;
    static SoundEffects* m_instance;
};

#endif // SOUNDEFFECTS_H