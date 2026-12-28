#include "src/core/SoundEffects.h"

SoundEffects* SoundEffects::instance()
{
    static SoundEffects instance;
    return &instance;
}

bool SoundEffects::play(Type) { return true; }
bool SoundEffects::play(const QString&) { return true; }
QStringList SoundEffects::availableSounds() const { return {}; }
QString SoundEffects::typeName(Type) { return QStringLiteral("stub"); }