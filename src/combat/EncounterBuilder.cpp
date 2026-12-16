#include "EncounterBuilder.h"
#include "CombatActions.h"
#include "src/core/Endgame.h"
#include "src/core/MonsterBalance.h"
#include <QVariantMap>
#include <QList>
#include <QString>

namespace {

// The monster tables in this repo come in two shapes: the older MDATA5-style
// rows used by the self-tests ("numGroups", "levelFound", "StatDex") and the
// curated data/bestiary.json rows ("groups", "level", stats.Dexterity). Read
// whichever is present so both sources work.
int readInt(const QVariantMap& m, const QString& a, const QString& b, int fallback = 0)
{
    if (m.contains(a)) return m.value(a).toInt();
    if (m.contains(b)) return m.value(b).toInt();
    return fallback;
}

int readStat(const QVariantMap& m, const QString& legacyKey, const QString& statName)
{
    if (m.contains(legacyKey)) return m.value(legacyKey).toInt();
    const QVariantMap stats = m.value("stats").toMap();
    if (stats.contains(statName)) return stats.value(statName).toInt();
    return 0;
}

int offsetWeight(int offset)
{
    if (offset <= -2) return 20;   // D-3 / D-2 legacy fodder
    if (offset == -1) return 25;   // D-1 sub-tier
    if (offset == 0)  return 35;   // D on-depth standard
    if (offset == 1)  return 15;   // D+1 deep scout
    return 5;                      // D+2 / D+3 out-of-depth
}

int bandLow(int floorLevel)  { return qMax(1, floorLevel - 3); }
int bandHigh(int floorLevel) { return qMin(DungeonThemes::MAX_DEPTH, floorLevel + 3); }
int bandOf(int offset) { return offset <= -2 ? 0 : offset == -1 ? 1 : offset == 0 ? 2 : offset == 1 ? 3 : 4; }

} // namespace

QList<CombatParticipant> EncounterBuilder::buildEncounter(
    const QString& monsterName,
    const QList<QVariantMap>& monsterData,
    int ngPlusLevel,
    int floorLevel)
{
    QList<CombatParticipant> result;
    const double ngMult = Endgame::ngPlusMonsterMultiplier(ngPlusLevel);
    const double floorMult = MonsterBalance::statMultiplier(floorLevel);

    // Find the monster in the data
    QVariantMap monsterInfo;
    for (const QVariantMap& m : monsterData) {
        if (m["name"].toString() == monsterName) {
            monsterInfo = m;
            break;
        }
    }

    if (monsterInfo.isEmpty()) {
        // Fallback: create a generic monster
        CombatParticipant p;
        p.name = monsterName;
        p.isPlayer = false;
        p.hp = 20;
        p.maxHp = 20;
        p.att = 8;
        p.def = 5;
        p.speed = 5;
        p.dex = 5;
        p.level = 1;
        p.damageMod = 100;
        p.swings = 1;
        p.levelScale = 0;
        result.append(p);
        return result;
    }

    // Three monster-table shapes exist in this repo, and "hits" means different
    // things in each:
    //   MDATA5 rows   (gameStateManager): hits = HP, numGroups = groups,
    //                                     ingroup = monsters per group
    //   bestiary rows (data/bestiary.json): hits = HP, groups = group count
    //   legacy test rows: hits = monsters per group, HP from Constitution
    // `ingroup` only exists in the MDATA5 shape, which is what tells them apart.
    const bool mdataShape   = monsterInfo.contains("ingroup");
    const bool bestiaryShape = !mdataShape &&
                               monsterInfo.contains("level") && monsterInfo.contains("groups");

    int numGroups = readInt(monsterInfo, "numGroups", "groups", 1);
    int perGroup;
    if (mdataShape)          perGroup = qMax(1, monsterInfo.value("ingroup").toInt());
    else if (bestiaryShape)  perGroup = 1;
    else                     perGroup = qMax(1, monsterInfo.value("hits").toInt());

    // Group sizes: up to 4 groups per encounter; pack groups up to 4 members.
    numGroups = qBound(1, numGroups, 4);
    perGroup = qBound(1, perGroup, 4);
    // Total monsters in the encounter.
    int totalMonsters = numGroups * perGroup;
    if (totalMonsters < 1) totalMonsters = 1;

    // Base HP. MDATA5 and bestiary rows carry it directly in "hits"; legacy
    // rows build it from Constitution.
    int baseHp;
    if (mdataShape || bestiaryShape) {
        baseHp = monsterInfo.value("hits").toInt();
    } else {
        baseHp = readStat(monsterInfo, "StatCon", "Constitution") * 2 + 10;
    }
    if (baseHp < 5) baseHp = 20;
    int baseAtt = monsterInfo["att"].toInt();
    int baseDef = monsterInfo["def"].toInt();
    int baseSpeed = readStat(monsterInfo, "StatDex", "Dexterity");
    int baseDex = baseSpeed;
    int baseLevel = readInt(monsterInfo, "levelFound", "level", 1);
    if (baseLevel < 1) baseLevel = 1;
    // The MDATA5 table carries no usable Dexterity (every row is 0), which
    // left monsters with a dead initiative and to-hit stat. Derive one from the
    // monster's level so it can act and land blows: floor 1 ≈ 10, floor 15 ≈ 38.
    if (baseDex <= 0) {
        baseDex = 8 + 2 * baseLevel;
        baseSpeed = baseDex;
    }
    int baseDamageMod = monsterInfo["damageMod"].toInt();
    if (baseDamageMod <= 0) baseDamageMod = 100;
    // Attacks per round. Only an explicit "swings" column sets this; "hits" is
    // HP in the real tables, so it must never be read as a swing count.
    int baseSwings = monsterInfo.value("swings", 1).toInt();
    if (baseSwings < 1) baseSwings = 1;
    if (baseSwings > 4) baseSwings = 4;  // keep multi-attack sane

    // Create individual monsters with slight variation
    for (int i = 0; i < totalMonsters; ++i) {
        CombatParticipant p;
        p.name = getMonsterName(monsterName, i + 1);
        p.isPlayer = false;

        // Slight HP variation (±10%)
        int hpVariation = baseHp / 10;
        p.hp = baseHp + (i % 3 - 1) * hpVariation;  // -1, 0, +1 variation
        if (p.hp < 1) p.hp = 1;
        p.maxHp = p.hp;

        // New Game Plus scaling: monsters get stronger each cycle.
        // MonsterBalance scaling: monsters get stronger on deeper floors.
        const double totalMult = ngMult * floorMult;
        p.hp = qMax(1, qRound(p.hp * totalMult));
        p.maxHp = p.hp;
        p.att = qMax(1, qRound(baseAtt * totalMult));
        p.def = qMax(1, qRound(baseDef * totalMult));
        p.speed = baseSpeed;
        p.dex = baseDex;
        p.level = baseLevel;
        p.damageMod = baseDamageMod;
        p.swings = baseSwings;
        p.levelScale = 0;  // Monsters don't scale with level by default

        // Set abilities based on monster name and bestiary category.
        QString lowerName = monsterName.toLower();
        QString category = monsterInfo.value("category").toString().toLower();
        if (lowerName.contains("spider") || lowerName.contains("snake") ||
            lowerName.contains("scorpion") || lowerName.contains("centipede") ||
            category == "insects" || category == "reptiles") {
            p.canPoison = true;
        }
        if (lowerName.contains("dragon") || lowerName.contains("demon") ||
            lowerName.contains("devil") || lowerName.contains("fire") ||
            category == "dragons" || category == "demons" || category == "devils") {
            p.canBreathFire = true;
        }
        if (lowerName.contains("troll") || lowerName.contains("ooze") ||
            lowerName.contains("slime") || category == "slimes") {
            p.canRegenerate = true;
            p.regenerateAmount = 2 + baseLevel / 2;
        }
        if (lowerName.contains("mage") || lowerName.contains("wizard") ||
            lowerName.contains("sorcerer") || lowerName.contains("enchanter") ||
            category == "mages") {
            p.canCastSpells = true;
        }
        // 6.4c: thieves steal gold from the party (tracked, returned on victory).
        if (lowerName.contains("thief") || lowerName.contains("rogue") ||
            lowerName.contains("bandit") || lowerName.contains("spy") ||
            lowerName.contains("assassin") || lowerName.contains("cutpurse") ||
            lowerName.contains("scoundrel") ||
            monsterInfo.value("abilitiesText").toString().contains("Can Steal")) {
            p.canStealGold = true;
        }

        // Ranged: a spellcaster or a fire-breather can strike the back row.
        // Everything else is melee and can only reach the front.
        p.ranged = p.canCastSpells || p.canBreathFire;

        // Give the monster its calibrated combat skill (see applyMonsterSkill)
        // so its attack routes through the 6.1b skill-check path.
        applyMonsterSkill(p);

        result.append(p);
    }

    return result;
}

// In-band thematic pool for a floor: home levels [D-3, D+3] clamped 1..MAX_DEPTH.
// Never empty (the band includes floorLevel, which has monsters); no whole-table
// fallback. Out-of-band monsters are reported by monstersOutsideBand.
QStringList EncounterBuilder::thematicMonstersForFloor(const QList<QVariantMap>& monsterData,
                                                      int floorLevel)
{
    const int lo = bandLow(floorLevel);
    const int hi = bandHigh(floorLevel);
    QStringList monsters;
    for (const QVariantMap& m : monsterData) {
        const int lf = m.value("levelFound").toInt();
        if (lf >= lo && lf <= hi) {
            const QString name = m.value("name").toString();
            if (!name.isEmpty() && !monsters.contains(name))
                monsters << name;
        }
    }
    if (monsters.isEmpty()) {
        // Defensive: the band includes floorLevel, which always has monsters in
        // the shipped table. If it ever didn't, use exact floorLevel (never the
        // whole table) so the floor is still spawnable.
        for (const QVariantMap& m : monsterData) {
            if (m.value("levelFound").toInt() == floorLevel) {
                const QString name = m.value("name").toString();
                if (!name.isEmpty() && !monsters.contains(name))
                    monsters << name;
            }
        }
    }
    return monsters;
}

// Weighted pick by the doc's per-BAND depth offsets (each band totals its weight;
// within a band monsters are equally likely).
QString EncounterBuilder::pickWeightedMonster(const QStringList& pool,
                                              const QList<QVariantMap>& monsterData,
                                              int floorLevel, QRandomGenerator& rng)
{
    if (pool.isEmpty()) return {};
    QMap<QString, int> levelByName;
    QMap<int, int> countByBand;
    for (const QVariantMap& m : monsterData)
        levelByName[m.value("name").toString()] = m.value("levelFound").toInt();
    for (const QString& n : pool)
        countByBand[bandOf(levelByName.value(n, floorLevel) - floorLevel)] += 1;
    QVector<double> weights;
    weights.reserve(pool.size());
    double total = 0.0;
    for (const QString& n : pool) {
        const int off = levelByName.value(n, floorLevel) - floorLevel;
        const double w = offsetWeight(off) / double(countByBand.value(bandOf(off), 1));
        weights.append(w);
        total += w;
    }
    if (total <= 0.0) return pool.first();
    double roll = rng.generateDouble() * total;
    for (int i = 0; i < pool.size(); ++i) {
        roll -= weights.at(i);
        if (roll < 0.0) return pool.at(i);
    }
    return pool.last();
}

// Weighted bag so a uniform pick over the result matches pickWeightedMonster
// (used for respawnMonsters, which uniform-picks from its pool).
QList<QString> EncounterBuilder::weightedExpansion(const QStringList& pool,
                                                   const QList<QVariantMap>& monsterData,
                                                   int floorLevel, int scale)
{
    QList<QString> out;
    if (pool.isEmpty()) return out;
    QMap<QString, int> levelByName;
    QMap<int, int> countByBand;
    for (const QVariantMap& m : monsterData)
        levelByName[m.value("name").toString()] = m.value("levelFound").toInt();
    for (const QString& n : pool)
        countByBand[bandOf(levelByName.value(n, floorLevel) - floorLevel)] += 1;
    for (const QString& n : pool) {
        const int off = levelByName.value(n, floorLevel) - floorLevel;
        const int reps = qMax(1, qRound(offsetWeight(off) * double(scale)
                                       / double(countByBand.value(bandOf(off), 1)) / 100.0));
        for (int r = 0; r < reps; ++r) out.append(n);
    }
    return out;
}

// Monsters outside [D-3, D+3] clamped 1..MAX_DEPTH — "doesn't fit this floor".
QStringList EncounterBuilder::monstersOutsideBand(const QList<QVariantMap>& monsterData,
                                                  int floorLevel)
{
    const int lo = bandLow(floorLevel);
    const int hi = bandHigh(floorLevel);
    QStringList out;
    for (const QVariantMap& m : monsterData) {
        const int lf = m.value("levelFound").toInt();
        if (lf < lo || lf > hi) {
            const QString name = m.value("name").toString();
            if (!name.isEmpty() && !out.contains(name)) out << name;
        }
    }
    return out;
}

// Calibrate the monster's "Swordsmanship" skill level so its skill mod equals
// the existing to-hit stat (CombatActions::attackerSkill), preserving the
// current hit rate while routing enemy attacks through the 6.1b skill-check
// path (the mod scales with the monster's level, i.e. dungeon depth).
void EncounterBuilder::applyMonsterSkill(CombatParticipant& p)
{
    const int dexBonus = qMax(0, (p.dex - 10) / 2);
    p.skillLevels.insert(QStringLiteral("Swordsmanship"),
                        CombatActions::attackerSkill(p) - dexBonus);
}

int EncounterBuilder::getGroupSize(const QString& monsterName,
                                   const QList<QVariantMap>& monsterData)
{
    for (const QVariantMap& m : monsterData) {
        if (m["name"].toString() == monsterName) {
            const bool bestiaryShape = m.contains("level") || m.contains("groups");
            int numGroups = readInt(m, "numGroups", "groups", 1);
            int perGroup = bestiaryShape ? 1 : m["hits"].toInt();
            int total = numGroups * perGroup;
            if (total < 1) total = 1;
            if (total > 10) total = 10;
            return total;
        }
    }
    return 1;  // Default: 1 monster
}

QString EncounterBuilder::getMonsterName(const QString& baseName, int index)
{
    if (index <= 1) return baseName;
    return QString("%1 %2").arg(baseName).arg(index);
}
