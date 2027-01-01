#pragma once
// Character sheet data model (view-model / DTO) inspired by Mordor:
// The Depths of Dejenol (1995).
//
// This is a pure snapshot derived from the live game state (Character,
// ItemDatabase, SpellBook, and companion-bind state in the game state
// manager). It does not modify core game data — it projects it into the
// eight sections the sheet needs. Derivations that depend on rules the core
// does not implement (e.g. the exact A/D "stat offset" and per-guild A/D
// amounts, or status flags the core has no bit for) are exposed as
// components/fields with a clear comment rather than silently invented.

#include <QString>
#include <QStringList>
#include <QMap>
#include <QVector>
#include <QList>
#include <cstdint>

class Character;   // forward declaration; build takes a const reference

// A single item as shown on the sheet. id == -1 means an empty slot/backpack
// slot is not applicable (backpack entries always have a real id).
struct SheetItem {
    QString name;
    int id = -1;
    bool identified = true;
    bool cursed = false;
    int charges = 0;
    bool twoHanded = false;   // weapon requires two hands to wield
    bool occupied() const { return id != -1; }
};

// One attribute as three values, per the spec:
//   natural        = base stat, before item bonuses / drains
//   itemBonus      = sum of equipped-item modifiers
//   currentDrained = natural + itemBonus (the core tracks no stat drains yet,
//                   so this currently equals natural + itemBonus)
struct StatValue {
    int natural = 0;
    int itemBonus = 0;
    int currentDrained = 0;
};

struct CharacterSheetData {
    // 1. Identity ---------------------------------------------------------
    struct Identity {
        QString name;
        QString race;
        QString alignment;          // Good / Neutral / Evil
        int age = 0;
        int maxAge = 0;             // from race (Human 80 / Elf 500 / Dwarf 200 / Gnome 150)
        qint64 goldOnHand = 0;
        qint64 goldInBank = 0;
        int floor = 0;
        int x = 0;
        int y = 0;
        int facing = 0;             // core does not track facing yet (0 = unknown)
    } identity;

    // 2. Attributes (by stat name: Strength, Intelligence, ...) -------------
    QMap<QString, StatValue> attributes;

    // 3. Vitals & derived stats ---------------------------------------------
    struct Vitals {
        int hpCurrent = 0;
        int hpMax = 0;              // tracked max (CON + guild levels; ignores item CON)
        int spCurrent = 0;
        int spMax = 0;              // natural INT*5 + natural WIS*5 (ignores item INT/WIS)
        int attack = 0;
        int defense = 0;
        // A/D components, per "stat offsets + equipped item bonuses + highest guild A/D".
        // statOffsets and guildA/D are exposed but 0 until the rules/core exist.
        int adStatOffsets = 0;
        int adItemBonuses = 0;      // equipped item att/def sum
        int adGuild = 0;            // highest-guild A/D (not tracked by core yet)
        // Resistances: the spec's ten types. Fire..Magic come from the core's
        // resistances[0..6]; Stone/Paralysis/Drain are not tracked by the core
        // (it uses Physical/Weapon/Spell/Special) and read 0 here.
        QMap<QString, int> resistances;
    } vitals;

    // 4. Status & conditions ------------------------------------------------
    struct Status {
        bool poisoned = false;
        bool diseased = false;      // not tracked by core EntityStatus yet
        bool paralyzed = false;     // not tracked by core EntityStatus yet
        bool blind = false;
        bool stoned = false;        // not tracked by core EntityStatus yet
        bool confined = false;      // not tracked by core EntityStatus yet
        quint32 gearAbilities = 0;  // passive abilities granted by equipped gear (bitmask)
        QStringList gearAbilityItems;  // which equipped items grant them
    } status;

    // 5. Guilds -------------------------------------------------------------
    struct GuildEntry {
        int id = -1;                // index into GameConstants::GUILD_NAMES
        QString name;
        int level = 0;
        qint64 xp = 0;
        QString activeQuest;        // first accepted-but-not-completed quest, "" if none
    };
    int activeGuildId = -1;         // highest-level guild (core has no separate active-guild field)
    QVector<GuildEntry> guilds;

    // 6. Equipment (8 spec slots) & inventory (backpack) ---------------------
    SheetItem weapon;      // MainHand
    SheetItem offhand;     // OffHand (blocked/empty if a two-handed weapon is equipped)
    SheetItem armor;       // Body
    SheetItem helm;        // Head
    SheetItem shield;      // OffHand (core has a single off-hand slot; mirrors offhand)
    SheetItem gloves;      // Hands
    SheetItem boots;       // Feet
    SheetItem rings;       // Ring (+ Neck folded in)
    QList<SheetItem> backpack;   // unequipped items (c.inventory)

    // 7. Spells -------------------------------------------------------------
    struct SpellEntry {
        QString name;
        QString school;        // school/type (SpellDef::category)
        int spCost = 0;        // SpellDef::mana
        int highestTeachingGuildLevel = 0;  // effectiveness scales by this
    };
    QVector<SpellEntry> spells;

    // 8. Companions ---------------------------------------------------------
    struct CompanionEntry {
        QString name;
        bool bound = false;    // owned and bind intact (not broken)
        int bindLevel = 0;     // 0..100
        bool broken = false;
    };
    QVector<CompanionEntry> companions;
};

// Build the model from live state. Uses ItemDatabase, SpellBook and the game
// state manager (companion bind/owned) internally.
CharacterSheetData buildCharacterSheetData(const Character& c);