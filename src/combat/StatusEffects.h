#ifndef STATUSEFFECTS_H
#define STATUSEFFECTS_H

#include <QStringList>
#include <QRandomGenerator>
#include <QVector>
#include <QtGlobal>

struct CombatParticipant;

// The combat status component: one entry per active effect. The flat duration
// fields and statusFlags bitmask on CombatParticipant are a projection written
// by syncLegacy() for the UI, the companion save adapter, and
// CombatState::nextTurn(); the component is the owner.
enum class StatusType : quint8 {
    Poison = 0,
    Blind,
    Fire,
    Confused,
    Slow,
    Stun,
    Count
};

struct StatusEffect {
    StatusType type = StatusType::Poison;
    int remainingRounds = 0;
    int magnitude = 0; // Slow: speed removed while active
};

namespace statusfx {

bool has(const CombatParticipant& p, StatusType type);
int remaining(const CombatParticipant& p, StatusType type);
int magnitude(const CombatParticipant& p, StatusType type);

// Applies or refreshes one effect. Confused/Stun use max(existing, duration);
// Poison/Blind/Fire refresh to duration. Slow is applied through applySlow
// (it changes speed) or apply(p, Slow, turns, percent).
void apply(CombatParticipant& p, StatusType type, int duration, int magnitude = 0);
void applySlow(CombatParticipant& p, int turns, int percent);
void applyStun(CombatParticipant& p, int turns);       // max, like the spell path
void applyStunExact(CombatParticipant& p, int turns);  // overwrite, like shield bash
void applyConfuse(CombatParticipant& p, int turns);     // max

// Removes the effect and updates the projection; returns true if one was removed.
bool remove(CombatParticipant& p, StatusType type);

// Advances every status on one participant by one tick and regenerates if the
// creature can. Appends messages in the same order the old tick used.
// Pass an injected RNG for deterministic engine runs; the two-argument form
// keeps the game path on the global RNG.
void tick(CombatParticipant& p, QStringList& messages, QRandomGenerator& rng);
void tick(CombatParticipant& p, QStringList& messages);

// Imports the flat fields into the component (no-op if already populated) and
// writes the component back to the flat fields, preserving non-status bits.
void importLegacy(CombatParticipant& p);
void syncLegacy(CombatParticipant& p);

} // namespace statusfx

#endif // STATUSEFFECTS_H
