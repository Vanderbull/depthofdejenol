#ifndef GUILD_CATALOG_H
#define GUILD_CATALOG_H

#include <QVector>
#include <QString>
#include <QStringList>
#include <array>

// Static, immutable guild/class definitions loaded once at startup from
// MDATA1_guilds.csv. Player state stays in a lightweight membership component.
struct GuildRequirements {
    int reqStr = 0, reqInt = 0, reqWis = 0, reqCon = 0, reqCha = 0, reqDex = 0;
    int reqU7 = 0;
    int alignment = 0;       // alignment mask/flag (preserved)
    quint16 raceMask = 0;    // bit per race; eligibility = (race_bit & mask) != 0
};

struct GuildProgression {
    int averageHits = 0;
    int maxLevel = 0;
    int MH = 0;
    double expFactor = 1.0;
    double levelMod = 1.0;
    int questPercentage = 0;
};

struct GuildDef {
    int id = -1;
    QString name;
    GuildRequirements reqs;
    GuildProgression prog;
    std::array<float, 7> abilityRates{};   // abilityrate_0..6
    std::array<float, 38> spellStuff{};    // spellstuff_0..37 (mixed int/float source)
    // Preserved unknowns for loader round-trip parity.
    int u3 = 0, u7 = 0, u8 = 0, u12 = 0, u13 = 0, u14 = 0, u15 = 0, u16 = 0, u17 = 0, u18 = 0;
};

class GuildCatalog {
public:
    static GuildCatalog& instance();

    bool loadFromCsv(const QString& path);
    int size() const { return m_guilds.size(); }
    const GuildDef* byIndex(int id) const { return id >= 0 && id < m_guilds.size() ? &m_guilds[id] : nullptr; }
    const GuildDef* byName(const QString& name) const;
    const GuildDef* byRaceEligibility(const QString& raceName) const; // helper for joins

private:
    QVector<GuildDef> m_guilds;
};

#endif // GUILD_CATALOG_H