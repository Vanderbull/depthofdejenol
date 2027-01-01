#include "character.h"
#include "combat/CombatState.h"
#include "core/Resistances.h"

#include <QVariantMap>

#include <cstdio>

static bool check(bool ok, const char* what)
{
    if (!ok)
        std::fprintf(stderr, "FAIL: %s\n", what);
    return ok;
}

int main()
{
    bool ok = true;

    // Default human: no natural resistances.
    Character humanChar;
    for (int i = 0; i < kResistanceSlots; ++i)
        ok = check(humanChar.resistances[i] == 0, "default human resistance is zero") && ok;
    int16_t human[kResistanceSlots] = {};
    for (int i = 0; i < kResistanceSlots; ++i)
        ok = check(human[i] == 0, "zero resistance array") && ok;

    // Non-zero schema values, including Physical (slot 7) and U12 (slot 11).
    int16_t c[kResistanceSlots];
    for (int i = 0; i < kResistanceSlots; ++i)
        c[i] = static_cast<int16_t>(i * 8);
    c[0] = 88;   // Fire
    c[7] = 25;   // Physical
    c[11] = 12;  // Unused

    // Combat participant uses the same 12-slot schema and values.
    CombatParticipant p;
    for (int i = 0; i < kResistanceSlots; ++i)
        p.resistances[i] = c[i];
    ok = check(p.resistances[7] == 25, "combat physical slot copied") && ok;
    ok = check(resistanceMitigation(p.resistances, 7) == 0.25,
               "physical mitigation is 25%") && ok;
    ok = check(resistanceMitigation(p.resistances, 0) == 0.88,
               "fire mitigation is 88%") && ok;
    ok = check(resistanceMitigation(p.resistances, 11) == 0.12,
               "U12 slot is exposed but unused") && ok;

    // Monster map inputs: both "ResFire" keys and a "Resistances" object.
    QVariantMap csvLike;
    csvLike.insert("ResFire", 50);
    csvLike.insert("ResPhysical", 25);
    applyResistanceMap(p.resistances, csvLike);
    ok = check(p.resistances[0] == 50, "CSV ResFire copied") && ok;
    ok = check(p.resistances[7] == 25, "CSV ResPhysical copied") && ok;

    QVariantMap jsonLike;
    QVariantMap res;
    res.insert("Fire", 10);
    res.insert("Physical", 40);
    res.insert("U12", 7);
    jsonLike.insert("resistances", res);
    applyResistanceMap(p.resistances, jsonLike);
    ok = check(p.resistances[0] == 10, "JSON resistance object Fire copied") && ok;
    ok = check(p.resistances[7] == 40, "JSON resistance object Physical copied") && ok;
    ok = check(p.resistances[11] == 7, "JSON resistance object U12 copied") && ok;

    if (!ok)
        return 1;
    std::printf("PASS: canonical 12-slot schema, defaults, combat copy, map inputs\n");
    return 0;
}
