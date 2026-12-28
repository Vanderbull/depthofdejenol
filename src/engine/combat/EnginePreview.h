#ifndef ENGINE_COMBAT_ENGINE_PREVIEW_H
#define ENGINE_COMBAT_ENGINE_PREVIEW_H

#include "engine/combat/CombatEngine.h"

#include <QList>
#include <QString>
#include <QVariantMap>
#include <cstdint>

namespace enginepreview {

struct Encounter {
    QList<CombatParticipant> party;
    QList<CombatParticipant> monsters;
};

// Load data/bestiary.json from the usual repo/build/bin locations and verify
// the two monsters used by the fixed preview encounter.
bool loadBestiary(QList<QVariantMap>* bestiary, QString* error = nullptr);

// The fixed preview encounter: the standard four, 2x Goblin + 1x Orc.
Encounter buildEncounter(const QList<QVariantMap>& bestiary);

// Run the engine facade. Default seed keeps the preview deterministic.
CombatResult runEncounter(const Encounter& encounter, std::uint32_t seed = 0x3003u);

} // namespace enginepreview

#endif // ENGINE_COMBAT_ENGINE_PREVIEW_H