#ifndef GUILDQUESTDATA_H
#define GUILDQUESTDATA_H

// 6.2f: guild rank progression, guild quests, and per-guild benefits.
// Data is keyed by the 12 AD&D-style guild names from GameConstants::GUILD_NAMES.
// The GuildsDialog reads this alongside Character::guildLevels / GuildExperience.

#include <QString>
#include <QStringList>
#include <QList>
#include <QMap>
#include <QSet>

struct GuildQuest {
    QString id;
    QString name;
    QString description;
    int rewardGold = 0;
    int rewardXp = 0;
    QString rewardSpell;   // informational: spell granted on completion via guild level
    bool repeatable = false;
};

// Per-guild quest list. Returns an empty list for guilds with none defined.
const QList<GuildQuest>& guildQuests(const QString& guild);

// Named rank tier for a guild at a given 1-based level.
QString guildRankName(const QString& guild, int level);

// Rank tier index (1-based) for a guild at a given level.
int guildRankTier(const QString& guild, int level);

// Per-level benefits description for a guild at the given level.
QString guildBenefitsText(const QString& guild, int level);

#endif // GUILDQUESTDATA_H
