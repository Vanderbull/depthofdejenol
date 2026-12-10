#include "GuildQuestData.h"

#include <QMap>
#include <QList>

namespace {

// Generic rank tiers by level index (0-based within the tier table).
const QStringList kGenericRanks = {
    "Initiate", "Adept", "Master", "Grandmaster", "Arch", "Legend", "Transcendent"
};

// Per-guild rank flavour overrides for selected levels (guilds not listed use kGenericRanks).
const QMap<QString, QMap<int, QString>> kGuildRankFlavour = {
    {"Mage",     {{1, "Adept"}, {2, "Archmage"}, {3, "Archmage"}, {4, "Archmage"}}},
    {"Sorcerer", {{1, "Adept"}, {2, "Archmage"}, {3, "Archmage"}}},
    {"Wizard",   {{1, "Adept"}, {2, "Archmage"}, {3, "Archmage"}}},
    {"Healer",   {{1, "Adept"}, {2, "Cleric"}, {3, "High Priest"}}},
    {"Paladin",  {{1, "Adept"}, {2, "Paladin"}, {3, "Holy Knight"}}},
    {"Thief",    {{1, "Adept"}, {2, "Rogue"}, {3, "Master Thief"}}},
    {"Ninja",    {{1, "Adept"}, {2, "Shinobi"}, {3, "Shadow Blade"}}},
    {"Warrior",  {{1, "Adept"}, {2, "Soldier"}, {3, "Warlord"}}},
    {"Nomad",    {{1, "Adept"}, {2, "Ranger"}, {3, "Wayfarer"}}},
};

const QMap<QString, QList<GuildQuest>> kQuests = {
    {"Nomad", {
        {"nomad_track", "Follow the Trail", "Trace a merchant caravan into the hills and report its route.", 40, 120, "", false},
        {"nomad_water", "Find the Spring", "Locate a hidden spring in the badlands before the dry season.", 60, 150, "", true},
    }},
    {"Paladin", {
        {"paladin_oath", "Swear the Oath", "Vow to protect the village of Emberford and drive off the raiders.", 80, 200, "", false},
        {"paladin_guard", "Guard the Gate", "Hold the eastern gate against the goblin warband.", 120, 300, "", false},
    }},
    {"Warrior", {
        {"warrior_duel", "Settle the Duel", "Defeat the champion of the Iron League in single combat.", 100, 250, "", false},
        {"warrior_train", "Train the Recruits", "Lead the village recruits through their first drill.", 50, 150, "", true},
    }},
    {"Villain", {
        {"villain_scheme", "The Plot", "Infiltrate the town and plant the bandit signal.", 90, 220, "", false},
        {"villain_heist", "The Vault", "Crack the guild vault and steal the reliquary.", 150, 350, "", false},
    }},
    {"Seeker", {
        {"seeker_mystery", "Solve the Riddle", "Decode the elder's riddle at the standing stones.", 70, 180, "", false},
        {"seeker_pilgrim", "Complete the Pilgrimage", "Visit all three shrines and return to the temple.", 110, 280, "", false},
    }},
    {"Thief", {
        {"thief_heist", "The Market Heist", "Lift the merchant's purse without being seen.", 80, 200, "", false},
        {"thief_escape", "Escape the Trap", "Breach the guildhouse lock and slip out before the guard patrols.", 130, 320, "", false},
    }},
    {"Scavenger", {
        {"scav_scrap", "Gather Scrap", "Collect 20 chunks of scrap from the ruins.", 40, 130, "", true},
        {"scav_relic", "Find the Relic", "Recover the shattered relic from the crater.", 120, 300, "", false},
    }},
    {"Mage", {
        {"mage_study", "Study the Arcana", "Read three forbidden tomes in the library.", 90, 240, "", false},
        {"mage_crystal", "Channel the Crystal", "Channel a living crystal to mastery without shattering it.", 140, 350, "", false},
    }},
    {"Sorcerer", {
        {"sorc_rune", "Break the Rune", "Disrupt the blood rune before it completes.", 120, 320, "", false},
        {"sorc_summon", "Summon the Familiar", "Bind a familiar in the ruined circle.", 100, 280, "", true},
    }},
    {"Wizard", {
        {"wizard_grimoire", "Recover the Grimoire", "Retrieve the lost grimoire from the tower.", 150, 400, "", false},
        {"wizard_portal", "Open the Portal", "Stabilize the unstable portal at the world's edge.", 200, 500, "", false},
    }},
    {"Healer", {
        {"healer_plague", "Cure the Plague", "Find the source of the plague and treat the village.", 100, 260, "", false},
        {"healer_heal", "Heal the Wounded", "Treat the wounded after the battle at the ford.", 80, 220, "", true},
    }},
    {"Ninja", {
        {"ninja_shadow", "Shadow the Target", "Follow the target through the market without detection.", 90, 240, "", false},
        {"ninja_infilt", "Infiltrate the Fort", "Reach the fortress keep and steal the war plans.", 180, 450, "", false},
    }},
};

const QList<GuildQuest> kEmptyQuests;

} // namespace

const QList<GuildQuest>& guildQuests(const QString& guild)
{
    auto it = kQuests.constFind(guild);
    return it != kQuests.constEnd() ? it.value() : kEmptyQuests;
}

QString guildRankName(const QString& guild, int level)
{
    if (level <= 0) return QString();
    auto fit = kGuildRankFlavour.constFind(guild);
    if (fit != kGuildRankFlavour.constEnd()) {
        auto lvlIt = fit->constFind(level);
        if (lvlIt != fit->constEnd()) return lvlIt.value();
    }
    const int tierIndex = level - 1;
    if (tierIndex < kGenericRanks.size()) return kGenericRanks.at(tierIndex);
    return kGenericRanks.last();
}

int guildRankTier(const QString& guild, int level)
{
    Q_UNUSED(guild)
    if (level <= 0) return 0;
    const int tierIndex = level - 1;
    if (tierIndex < kGenericRanks.size()) return tierIndex + 1;
    return kGenericRanks.size();
}

QString guildBenefitsText(const QString& guild, int level)
{
    Q_UNUSED(guild)
    if (level <= 0) return QString();
    QStringList lines;
    lines << QString("Guild level %1 — %2").arg(level).arg(guildRankName(guild, level));
    lines << "Spells learned at this level via guild progression.";
    if (level >= 3) lines << "Training bonus: +1 to skill gains.";
    if (level >= 5) lines << "Guild discount: 10% off guild purchases.";
    if (level >= 7) lines << "Priority access: first pick of guild quest rewards.";
    return lines.join("\n");
}
