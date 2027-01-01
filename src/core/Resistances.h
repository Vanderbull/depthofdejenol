#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QtGlobal>

#include <cstdint>

// The canonical 12-slot resistance schema used by Character and the combat
// snapshot. Values are 0..100; combat mitigation is value/100.
inline constexpr int kResistanceSlots = 12;

inline const QStringList& resistanceSlotNames()
{
    static const QStringList names = {
        QStringLiteral("Fire"), QStringLiteral("Cold"), QStringLiteral("Electric"),
        QStringLiteral("Mind"), QStringLiteral("Poison"), QStringLiteral("Disease"),
        QStringLiteral("Magic"), QStringLiteral("Physical"), QStringLiteral("Weapon"),
        QStringLiteral("Spell"), QStringLiteral("Special"), QStringLiteral("U12")
    };
    return names;
}

inline int resistanceSlotByName(const QString& name)
{
    const QStringList& names = resistanceSlotNames();
    return names.indexOf(name);
}

// 0..100 -> 0..1 mitigation, clamped to the engine's 95% cap.
inline double resistanceMitigation(const int16_t (&values)[kResistanceSlots], int slot)
{
    if (slot < 0 || slot >= kResistanceSlots)
        return 0.0;
    return qBound<double>(0.0, static_cast<double>(values[slot]) / 100.0, 0.95);
}

// Accept either the converter's "Resistances" object (Fire..U12) or the
// binary/CSV-style "ResFire".. keys. Clamps to the canonical 0..100 range.
inline void applyResistanceMap(int16_t out[kResistanceSlots], const QVariantMap& data)
{
    QVariantMap res = data.value("Resistances").toMap();
    if (res.isEmpty())
        res = data.value("resistances").toMap();
    const bool hasObject = !res.isEmpty();
    const QStringList& names = resistanceSlotNames();
    for (int i = 0; i < kResistanceSlots; ++i) {
        int value = 0;
        if (hasObject)
            value = res.value(names.at(i), 0).toInt();
        else
            value = data.value(QStringLiteral("Res") + names.at(i), 0).toInt();
        out[i] = static_cast<int16_t>(qBound<int>(0, value, 100));
    }
}
