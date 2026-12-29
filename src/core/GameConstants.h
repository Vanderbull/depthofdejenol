#ifndef GAMECONSTANTS_H
#define GAMECONSTANTS_H

#include <QStringList>
#include <QMap>
#include <QVector>
#include <QString>

namespace GameConstants {


    enum EntityStatus {
        Normal    = 0,
        Poisoned  = 1 << 0,
        Blinded   = 1 << 1,
        OnFire    = 1 << 2,
        Alive     = 1 << 3,
        Dead      = 1 << 4,
        Snared    = 1 << 5   // immobilized by a snare trap
    };
    Q_DECLARE_FLAGS(EntityStatuses, EntityStatus)
    
    /* Example
    struct Monster {
      QString name;
      int hp;
      EntityStatuses statuses; // Holds all active effects in one variable
    };
    */

    static const int MAX_PARTY_SIZE = 4;
    // Measurements based on the spritesheet proportions
    static constexpr int SPRITE_WIDTH = 80;   
    static constexpr int SPRITE_HEIGHT = 90;  
    static constexpr int KERNING = 48; // Adjust this to tighten/loosen spacing
    
    static constexpr int FONT_CHAR_WIDTH = 32;
    static constexpr int FONT_CHAR_HEIGHT = 42;
    
    // --- Add these for the Registry ---
    inline const QString CAT_RACES = "Races";
    inline const QString CAT_GUILDS = "Guilds";
    inline const QString CAT_MASTERS = "GuildMasters";

    // --- Race Stat Types ---
    struct RaceStat 
    {
        int start;
        int min;
        int max;
    };

    // Required for m_currentMode in gameStateManager
    enum class GameMode {
        InCity,
        InDungeon,
        Combat,
        MainMenu
    };

    // Required for m_currentCityLocation in gameStateManager
    enum class CityLocation {
        Street,
        Guild,
        GeneralStore,
        Temple,
        Inn,
        Bank,
        Library,
        Confinement,
        Tavern,
        None
    };

    enum AlignmentStatus 
    {
        AS_Allowed,
        AS_NotAllowed,
        AS_Required
    };

    struct RaceStats 
    {
        QString raceName;
        int maxAge;
        int experience;
        RaceStat strength;
        RaceStat intelligence;
        RaceStat wisdom;
        RaceStat constitution;
        RaceStat charisma;
        RaceStat dexterity;
        AlignmentStatus good;
        AlignmentStatus neutral;
        AlignmentStatus evil;
        QMap<QString, AlignmentStatus> guildEligibility; 
    };

    // Race & Age Limits
    inline QMap<QString, int> getRaceAgeLimits() {
        return { {"Human", 80}, {"Elf", 500}, {"Dwarf", 200}, {"Gnome", 150} };
    }

    const int DEFAULT_ALIGNMENT_INDEX = 1; // Neutral
    const int DEFAULT_STAT_POINTS = 40;      //

    // Skills
    const int SKILL_POINTS_PER_LEVEL = 3; // skill points awarded per level-up

    // Character Options
    inline const QStringList STAT_NAMES = {"Strength", "Intelligence", "Wisdom", "Constitution", "Charisma", "Dexterity"};
    inline const QStringList ALIGNMENT_NAMES = {"Good", "Neutral", "Evil"};
    inline const QStringList SEX_OPTIONS = {"Male", "Female"};
    
    // Guild Data
    inline const QStringList GUILD_NAMES = {
        "Nomad", "Paladin", "Warrior", "Villain", "Seeker", 
        "Thief", "Scavenger", "Mage", "Sorcerer", "Wizard", "Healer", "Ninja"
    };

    inline QMap<QString, QString> getGuildMasters() {
        return {
            {"Nomad", "Goch"}, {"Paladin", "Tuadar"}, {"Warrior", "Spore"},
            {"Mage", "Ge'nal"}, {"Healer", "Theshal"}, {"Ninja", "Shadowblade"}
        };
    }
    // Library Dialog
    inline const QString CATEGORY_MAGIC = "Magic Books";
    inline const QString CATEGORY_MONSTERS = "Creatures";
    inline const QString CATEGORY_ITEMS = "Items";

}
Q_DECLARE_OPERATORS_FOR_FLAGS(GameConstants::EntityStatuses)

#endif
