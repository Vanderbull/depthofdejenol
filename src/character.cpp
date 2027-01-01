#include "character.h"

#include "core/Resistances.h"
#include "GuildCatalog.h"
#include <cmath>
#include "src/items/ItemDatabase.h"
#include "src/core/LevelTable.h"
#include "src/race_data/RaceData.h"
#include "src/skill/SkillDatabase.h"
#include "src/core/GameConstants.h"
#include "src/guilds_dialog/GuildQuestData.h"

// --- Character Implementation ---

// Serialize a HeldItem to a QVariantMap.
static QVariantMap heldItemToMap(const HeldItem& item) {
    QVariantMap m;
    m["id"]         = item.M4E97;
    m["name"]       = item.name;
    m["charges"]    = item.M4ED4;
    m["equipped"]   = item.M5467;
    m["identified"] = item.identified;
    return m;
}

// Deserialize a HeldItem from a QVariantMap.
static HeldItem heldItemFromMap(const QVariantMap& m) {
    HeldItem item;
    item.M4E97      = static_cast<int16_t>(m.value("id", 0).toInt());
    item.name       = m.value("name").toString();
    item.M4ED4      = static_cast<int16_t>(m.value("charges", 0).toInt());
    item.M5467      = static_cast<int16_t>(m.value("equipped", 0).toInt());
    item.identified = m.value("identified", true).toBool();
    return item;
}

// Convert a QStringList of item names (old save format) to QList<HeldItem>.
static QList<HeldItem> inventoryFromNames(const QStringList& names) {
    QList<HeldItem> result;
    for (const QString& name : names) {
        HeldItem item;
        item.name = name;
        if (const ItemDef* def = ItemDatabase::instance().byName(name)) {
            item.M4E97 = static_cast<int16_t>(def->id);
        }
        result.append(item);
    }
    return result;
}

// Load inventory from a QVariant that may be:
//   - QStringList (old save format: list of item names)
//   - QVariantList of strings (same, but stored as QVariantList)
//   - QVariantList of maps (new save format: serialized HeldItem maps)
static QList<HeldItem> loadInventoryFromVariant(const QVariant& var) {
    if (var.typeId() == QMetaType::QStringList) {
        return inventoryFromNames(var.toStringList());
    }
    if (var.typeId() == QMetaType::QVariantList) {
        QVariantList list = var.toList();
        if (list.isEmpty()) return {};
        // Check the first element: if it's a string, treat as old format.
        if (list.first().typeId() == QMetaType::QString) {
            QStringList names;
            for (const QVariant& v : list) names << v.toString();
            return inventoryFromNames(names);
        }
        // New format: list of maps.
        QList<HeldItem> result;
        for (const QVariant& v : list) {
            result.append(heldItemFromMap(v.toMap()));
        }
        return result;
    }
    return {};
}

namespace {
QVariantMap resistanceMapFromMap(const QVariantMap& map)
{
    QVariantMap res = map.value("Resistances").toMap();
    if (res.isEmpty())
        res = map.value("resistances").toMap();
    if (res.isEmpty()) {
        const QStringList& names = resistanceSlotNames();
        for (int i = 0; i < kResistanceSlots; ++i) {
            const QString key = QStringLiteral("Res") + names.at(i);
            if (map.contains(key))
                res.insert(names.at(i), map.value(key));
        }
    }
    return res;
}

void loadResistances(const QVariantMap& map, int16_t out[kResistanceSlots])
{
    const QVariantMap res = resistanceMapFromMap(map);
    const QStringList& names = resistanceSlotNames();
    for (int i = 0; i < kResistanceSlots; ++i) {
        bool ok = false;
        const int value = res.value(names.at(i), 0).toInt(&ok);
        out[i] = qBound<int>(0, value, 100);
        Q_UNUSED(ok)
    }
}
} // namespace

QVariantMap Character::toMap() const {
    QVariantMap map;
    map["Age"]          = age;
    map["Alignment"]    = "Neutral";
    map["Name"]         = name;
    map["Race"]         = race;
    map["Level"]        = level;
    map["Experience"]   = experience;
    map["HP"]           = hp;
    map["MaxHP"]        = maxHp;
    map["Gold"]         = QVariant::fromValue(static_cast<qlonglong>(gold));
    map["BankGold"]     = QVariant::fromValue(M579B);
    map["Strength"]     = strength;
    map["Intelligence"] = intelligence;
    map["Wisdom"]       = wisdom;
    map["Constitution"] = constitution;
    map["Charisma"]     = charisma;
    map["Dexterity"]    = dexterity;
    map["StatPoints"]   = statPoints;
    map["SkillPoints"] = m_skillPoints;

    QVariantMap resistanceValues;
    const QStringList& resistanceNames = resistanceSlotNames();
    for (int i = 0; i < kResistanceSlots; ++i)
        resistanceValues.insert(resistanceNames.at(i), static_cast<int>(resistances[i]));
    map["Resistances"] = resistanceValues;

    // Serialize skill levels.
    QVariantMap skillLevelMap;
    for (auto it = skillLevels.constBegin(); it != skillLevels.constEnd(); ++it) {
        skillLevelMap[it.key()] = it.value();
    }
    map["SkillLevels"] = skillLevelMap;
    // Serialize school proficiency (slice 6.1d).
    QVariantMap proficiencyMap;
    for (auto it = schoolProficiency.constBegin(); it != schoolProficiency.constEnd(); ++it) {
        proficiencyMap[it.key()] = it.value();
    }
    map["SchoolProficiency"] = proficiencyMap;

    // Serialize spell slots (slice 6.1d).
    QVariantList slotList;
    for (int lvl = 1; lvl <= 3; ++lvl) {
        for (const SpellSlot& slot : spellSlots[lvl]) {
            QVariantMap slotMap;
            slotMap["school"] = slot.school;
            slotMap["level"]  = slot.level;
            slotMap["count"]  = slot.count;
            slotList.append(slotMap);
        }
    }
    map["SpellSlots"] = slotList;

    map["PlayTimeSeconds"] = playTimeSeconds;
    map["Mana"]         = mana;
    map["MaxMana"]      = maxMana;
    map["Hunger"]       = hunger;
    map["MaxHunger"]    = maxHunger;
    map["StatusFlags"] = statusFlags;
    map["isAlive"]      = isAlive;
    map["DungeonLevel"] = dungeonLevel;
    map["DungeonX"]     = dungeonX;
    map["DungeonY"]     = dungeonY;
    map["row"]          = row;

    // Serialize guild levels: include every known guild; unjoined are 0.
    QVariantMap guildMap;
    for (const QString& guild : GameConstants::GUILD_NAMES)
        guildMap[guild] = guildLevel(guild);
    map["GuildLevels"] = guildMap;

    // Serialize guild experience: include every known guild; unjoined are 0.
    QVariantMap guildXpMap;
    for (const QString& guild : GameConstants::GUILD_NAMES)
        guildXpMap[guild] = QVariant::fromValue(guildExperience.value(guild, 0));
    map["GuildExperience"] = guildXpMap;
    // 6.2f: serialize guild quest acceptance/completion.
    QVariantMap acceptedQuestsMap;
    for (auto it = guildAcceptedQuests.constBegin(); it != guildAcceptedQuests.constEnd(); ++it) {
        QVariantList ids;
        for (const QString& id : it.value()) ids.append(id);
        acceptedQuestsMap[it.key()] = ids;
    }
    map["GuildAcceptedQuests"] = acceptedQuestsMap;
    QVariantMap completedQuestsMap;
    for (auto it = guildCompletedQuests.constBegin(); it != guildCompletedQuests.constEnd(); ++it) {
        QVariantList ids;
        for (const QString& id : it.value()) ids.append(id);
        completedQuestsMap[it.key()] = ids;
    }
    map["GuildCompletedQuests"] = completedQuestsMap;

    // Serialize inventory as a list of maps.
    QVariantList invList;
    for (const HeldItem& item : inventory) {
        invList.append(heldItemToMap(item));
    }
    map["Inventory"] = invList;

    // Serialize bank inventory.
    QVariantList bankList;
    for (const HeldItem& item : bankInventory) {
        bankList.append(heldItemToMap(item));
    }
    map["BankInventory"] = bankList;

    // Serialize equipped items.
    QVariantList eqList;
    for (const HeldItem& item : equipped) {
        eqList.append(heldItemToMap(item));
    }
    map["Equipped"] = eqList;

    return map;
}

void Character::loadFromMap(const QVariantMap &map) {
    name         = map.value("Name").toString();
    race         = map.value("Race").toString();
    age          = map.value("Age", 18).toInt();
    level        = map.value("Level", 1).toInt();
    experience   = map.value("Experience", 0).toInt();
    hp           = map.value("HP").toInt();
    maxHp        = map.value("MaxHP").toInt();
    gold         = map.value("Gold").toLongLong();
    M579B        = map.value("BankGold").toLongLong();
    loadResistances(map, resistances);
    
    strength     = map.value("Strength").toInt();
    intelligence = map.value("Intelligence").toInt();
    wisdom       = map.value("Wisdom").toInt();
    constitution = map.value("Constitution").toInt();
    charisma     = map.value("Charisma").toInt();
    dexterity    = map.value("Dexterity").toInt();
    // Default 0: saves written before stat points existed simply have none.
    statPoints   = map.value("StatPoints", 0).toInt();
    m_skillPoints  = map.value("SkillPoints", 0).toInt();
    skillLevels.clear();
    // Load school proficiency (slice 6.1d).
    schoolProficiency.clear();
    QVariantMap proficiencyMap = map.value("SchoolProficiency").toMap();
    for (auto it = proficiencyMap.constBegin(); it != proficiencyMap.constEnd(); ++it) {
        schoolProficiency[it.key()] = it.value().toInt();
    }

    // Load spell slots (slice 6.1d).
    spellSlots[1].clear();
    spellSlots[2].clear();
    spellSlots[3].clear();
    QVariantList slotList = map.value("SpellSlots").toList();
    for (const QVariant& s : slotList) {
        SpellSlot slot;
        slot.school = s.toMap().value("school").toString();
        slot.level  = s.toMap().value("level").toInt();
        slot.count  = s.toMap().value("count").toInt();
        if (slot.level >= 1 && slot.level <= 3) {
            spellSlots[slot.level].append(slot);
        }
    }

    QVariantMap skillLevelMap = map.value("SkillLevels").toMap();
    for (auto it = skillLevelMap.constBegin(); it != skillLevelMap.constEnd(); ++it) {
        skillLevels[it.key()] = it.value().toInt();
    }
    playTimeSeconds = map.value("PlayTimeSeconds", 0).toInt();

    mana         = map.value("Mana", 0).toInt();
    maxMana      = map.value("MaxMana", 0).toInt();

    // Default full so saves written before hunger existed do not start starving.
    hunger       = map.value("Hunger", 100).toInt();
    maxHunger    = map.value("MaxHunger", 100).toInt();

    statusFlags  = map.value("StatusFlags", StatusFlag::None).toUInt();
    // Default true so saves written before this field existed still load as alive.
    isAlive      = map.value("isAlive", true).toBool();

    // Repair incomplete HP from legacy saves. MaxHP is never legitimately 0, so
    // a 0/0 character would load as permanently dead. Without this an old save
    // is unplayable.
    if (maxHp <= 0) maxHp = 10;
    if (isAlive && hp <= 0) hp = maxHp;
    
    dungeonLevel = map.value("DungeonLevel", 0).toInt();
    dungeonX     = map.value("DungeonX", 0).toInt();
    dungeonY     = map.value("DungeonY", 0).toInt();

    row          = map.value("row", 0).toInt();

    // Load guild levels; normalize every known guild (unjoined = 0).
    guildLevels.clear();
    for (const QString& guild : GameConstants::GUILD_NAMES) guildLevels[guild] = 0;
    QVariantMap guildMap = map.value("GuildLevels").toMap();
    for (auto it = guildMap.constBegin(); it != guildMap.constEnd(); ++it) {
        if (GameConstants::GUILD_NAMES.contains(it.key(), Qt::CaseInsensitive))
            guildLevels[it.key()] = it.value().toInt();
    }

    guildExperience.clear();
    for (const QString& guild : GameConstants::GUILD_NAMES) guildExperience[guild] = 0;
    QVariantMap guildXpMap = map.value("GuildExperience").toMap();
    for (auto it = guildXpMap.constBegin(); it != guildXpMap.constEnd(); ++it) {
        if (GameConstants::GUILD_NAMES.contains(it.key(), Qt::CaseInsensitive))
            guildExperience[it.key()] = it.value().toLongLong();
    }
    // 6.2f: load guild quest acceptance/completion.
    guildAcceptedQuests.clear();
    QVariantMap acceptedQuestsMap = map.value("GuildAcceptedQuests").toMap();
    for (auto it = acceptedQuestsMap.constBegin(); it != acceptedQuestsMap.constEnd(); ++it) {
        QSet<QString> ids;
        for (const QVariant& v : it.value().toList()) ids.insert(v.toString());
        guildAcceptedQuests[it.key()] = ids;
    }
    guildCompletedQuests.clear();
    QVariantMap completedQuestsMap = map.value("GuildCompletedQuests").toMap();
    for (auto it = completedQuestsMap.constBegin(); it != completedQuestsMap.constEnd(); ++it) {
        QSet<QString> ids;
        for (const QVariant& v : it.value().toList()) ids.insert(v.toString());
        guildCompletedQuests[it.key()] = ids;
    }

    // Load inventory — handle old (QStringList or QVariantList of strings) and
    // new (QVariantList of maps) formats.
    inventory = loadInventoryFromVariant(map.value("Inventory"));
    bankInventory = loadInventoryFromVariant(map.value("BankInventory"));

    // Load equipped items.
    equipped.clear();
    QVariant eqVar = map.value("Equipped");
    if (eqVar.typeId() == QMetaType::QVariantList) {
        for (const QVariant& v : eqVar.toList()) {
            equipped.append(heldItemFromMap(v.toMap()));
        }
    }
}

void Character::addStatus(uint flag) { statusFlags |= flag; }
void Character::removeStatus(uint flag) { statusFlags &= ~flag; }

// --- Equip / Unequip ---

bool Character::equipItem(int inventoryIndex, QString& reason) {
    if (inventoryIndex < 0 || inventoryIndex >= inventory.size()) {
        reason = "Invalid inventory index.";
        return false;
    }

    HeldItem item = inventory[inventoryIndex];
    const ItemDef* def = ItemDatabase::instance().byName(item.name);
    if (!def) {
        reason = QString("Unknown item: %1").arg(item.name);
        return false;
    }

    if (!def->equippable()) {
        reason = QString("%1 cannot be equipped.").arg(item.name);
        return false;
    }

    // Check stat requirements.
    struct { const char* name; int req; int stat; } checks[] = {
        {"Strength",     def->strReq, strength},
        {"Intelligence", def->intReq, intelligence},
        {"Wisdom",       def->wisReq, wisdom},
        {"Constitution", def->conReq, constitution},
        {"Charisma",     def->chaReq, charisma},
        {"Dexterity",    def->dexReq, dexterity},
    };
    for (const auto& c : checks) {
        if (c.req > c.stat) {
            reason = QString("Requires %1 %2 (you have %3).")
                         .arg(c.req).arg(c.name).arg(c.stat);
            return false;
        }
    }

    // Check guild restrictions: each bit in def->guilds maps to a guild in
    // GameConstants::GUILD_NAMES. The character must be a member of at least
    // one of the required guilds.
    if (def->guilds != 0) {
        const QStringList guildNames = GameConstants::GUILD_NAMES;
        bool hasRequiredGuild = false;
        for (int bit = 0; bit < guildNames.size(); ++bit) {
            if (def->guilds & (1 << bit)) {
                const QString& guildName = guildNames.at(bit);
                if (guildLevel(guildName) > 0) {
                    hasRequiredGuild = true;
                    break;
                }
            }
        }
        if (!hasRequiredGuild) {
            reason = QString("%1 requires membership in a specific guild.")
                         .arg(item.name);
            return false;
        }
    }

    // Check nHands: two-handed weapons need both MainHand and OffHand free.
    ItemSlot::Slot slot = def->slot();
    if (def->nHands == 2) {
        // Check if both hands are free.
        bool mainHandFree = true;
        bool offHandFree = true;
        for (const HeldItem& eq : equipped) {
            if (eq.M4E97 == 0) continue; // empty slot
            const ItemDef* eqDef = ItemDatabase::instance().byName(eq.name);
            if (!eqDef) continue;
            if (eqDef->slot() == ItemSlot::MainHand) mainHandFree = false;
            if (eqDef->slot() == ItemSlot::OffHand) offHandFree = false;
        }
        if (!mainHandFree || !offHandFree) {
            reason = "Two-handed weapon requires both hands free.";
            return false;
        }
    } else {
        // Check if the target slot is already occupied.
        for (const HeldItem& eq : equipped) {
            if (eq.M4E97 == 0) continue;
            const ItemDef* eqDef = ItemDatabase::instance().byName(eq.name);
            if (!eqDef) continue;
            if (eqDef->slot() == slot) {
                reason = QString("Slot already occupied by %1.").arg(eq.name);
                return false;
            }
        }
    }

    // Equip: mark equipped and ensure the item ID is resolved, then add to
    // the equipped list and remove from inventory.
    item.M5467 = 1;
    item.M4E97 = def->id;
    equipped.append(item);
    inventory.removeAt(inventoryIndex);
    return true;
}

bool Character::unequipItem(int slotIndex, QString& reason) {
    if (slotIndex < 0 || slotIndex >= equipped.size()) {
        reason = "Invalid slot index.";
        return false;
    }

    HeldItem item = equipped[slotIndex];
    if (item.M4E97 == 0) {
        reason = "Slot is empty.";
        return false;
    }

    // Cursed items cannot be unequipped.
    if (const ItemDef* def = ItemDatabase::instance().byName(item.name)) {
        if (def->cursed) {
            reason = QString("%1 is cursed and cannot be removed. Uncurse it first.").arg(item.name);
            return false;
        }
    }

    // Move back to inventory.
    inventory.append(item);
    equipped.removeAt(slotIndex);
    return true;
}

// --- Effective stats (base + equipped modifiers) ---

int Character::effectiveStrength() const {
    int total = strength;
    for (const HeldItem& item : equipped) {
        if (const ItemDef* def = ItemDatabase::instance().byName(item.name)) {
            total += def->strMod;
        }
    }
    return total;
}

int Character::effectiveIntelligence() const {
    int total = intelligence;
    for (const HeldItem& item : equipped) {
        if (const ItemDef* def = ItemDatabase::instance().byName(item.name)) {
            total += def->intMod;
        }
    }
    return total;
}

int Character::effectiveWisdom() const {
    int total = wisdom;
    for (const HeldItem& item : equipped) {
        if (const ItemDef* def = ItemDatabase::instance().byName(item.name)) {
            total += def->wisMod;
        }
    }
    return total;
}

int Character::effectiveConstitution() const {
    int total = constitution;
    for (const HeldItem& item : equipped) {
        if (const ItemDef* def = ItemDatabase::instance().byName(item.name)) {
            total += def->conMod;
        }
    }
    return total;
}

int Character::effectiveCharisma() const {
    int total = charisma;
    for (const HeldItem& item : equipped) {
        if (const ItemDef* def = ItemDatabase::instance().byName(item.name)) {
            total += def->chaMod;
        }
    }
    return total;
}

int Character::effectiveDexterity() const {
    int total = dexterity;
    for (const HeldItem& item : equipped) {
        if (const ItemDef* def = ItemDatabase::instance().byName(item.name)) {
            total += def->dexMod;
        }
    }
    return total;
}

int Character::effectiveStat(const QString& statName) const {
    const QString s = statName.trimmed().toLower();
    if (s == "strength")     return effectiveStrength();
    if (s == "intelligence") return effectiveIntelligence();
    if (s == "wisdom")       return effectiveWisdom();
    if (s == "constitution") return effectiveConstitution();
    if (s == "charisma")     return effectiveCharisma();
    if (s == "dexterity")    return effectiveDexterity();
    return 0;
}

int Character::effectiveAttack() const {
    // Base: STR + DEX/2 (DEX also governs turn order/arrival).
    int attack = strength + dexterity / 2;

    // Guild/skill: active (highest-level) guild; Warrior/splinters add
    // attack power and crit, defensive guilds add a modest guard bonus.
    const QStringList guildNames = GameConstants::GUILD_NAMES;
    int bestLevel = 0;
    QString bestGuild;
    for (int bit = 0; bit < guildNames.size(); ++bit) {
        const QString& g = guildNames.at(bit);
        const int lvl = guildLevel(g);
        if (lvl > bestLevel) { bestLevel = lvl; bestGuild = g; }
    }
    if (bestLevel > 0) {
        const bool melee = bestGuild.contains("Warrior", Qt::CaseInsensitive)
                        || bestGuild.contains("Knight", Qt::CaseInsensitive)
                        || bestGuild.contains("Rogue", Qt::CaseInsensitive)
                        || bestGuild.contains("Thief", Qt::CaseInsensitive);
        const bool guard = bestGuild.contains("Guard", Qt::CaseInsensitive)
                        || bestGuild.contains("Paladin", Qt::CaseInsensitive)
                        || bestGuild.contains("Cleric", Qt::CaseInsensitive)
                        || bestGuild.contains("Wizard", Qt::CaseInsensitive);
        if (melee) attack += bestLevel / 2;
        if (guard) attack += bestLevel / 4;
    }
    // Skills: combat proficiency (Warrior) adds attack power/crit.
    const int warriorSkill = skillLevel("Warrior");
    if (warriorSkill > 0) attack += warriorSkill / 2;

    // Equipment: weapon att (plus spell/buff attack).
    for (const HeldItem& it : equipped) {
        if (it.M5467 != 1) continue;
        if (const ItemDef* def = ItemDatabase::instance().byId(it.M4E97)) {
            attack += def->att;
        }
    }
    attack += buffAttack;
    return attack;
}

int Character::effectiveDefense() const {
    // Base: CON/2.
    int defense = constitution / 2;

    // Guild/skill: active guild defensive contribution.
    const QStringList guildNames = GameConstants::GUILD_NAMES;
    int bestLevel = 0;
    QString bestGuild;
    for (int bit = 0; bit < guildNames.size(); ++bit) {
        const QString& g = guildNames.at(bit);
        const int lvl = guildLevel(g);
        if (lvl > bestLevel) { bestLevel = lvl; bestGuild = g; }
    }
    if (bestLevel > 0) {
        const bool guard = bestGuild.contains("Guard", Qt::CaseInsensitive)
                        || bestGuild.contains("Paladin", Qt::CaseInsensitive)
                        || bestGuild.contains("Cleric", Qt::CaseInsensitive)
                        || bestGuild.contains("Wizard", Qt::CaseInsensitive);
        if (guard) defense += bestLevel / 3;
    }
    const int warriorSkill = skillLevel("Warrior");
    if (warriorSkill > 0) defense += warriorSkill / 4;

    // Equipment: armor/shield/helm/rings etc. (item def).
    for (const HeldItem& it : equipped) {
        if (it.M5467 != 1) continue;
        if (const ItemDef* def = ItemDatabase::instance().byId(it.M4E97)) {
            defense += def->def;
        }
    }

    // Defend stance: permanent for the combat commitment, persists even if
    // paralyzed. Buffs stack on top.
    if (defending) defense += 3;
    defense += buffDefense;
    return defense;
}

int Character::baseStat(const QString& statName) const {
    const QString s = statName.trimmed().toLower();
    if (s == "strength")     return strength;
    if (s == "intelligence") return intelligence;
    if (s == "wisdom")       return wisdom;
    if (s == "constitution") return constitution;
    if (s == "charisma")     return charisma;
    if (s == "dexterity")    return dexterity;
    return 0;
}

int Character::raceCapForStat(const QString& statName) const {
    const QString s = statName.trimmed().toLower();
    const QVector<RaceStats> races = loadRaceData();
    for (const RaceStats& r : races) {
        if (r.raceName.compare(race, Qt::CaseInsensitive) != 0) continue;
        if (s == "strength")     return r.strength.max;
        if (s == "intelligence") return r.intelligence.max;
        if (s == "wisdom")       return r.wisdom.max;
        if (s == "constitution") return r.constitution.max;
        if (s == "charisma")     return r.charisma.max;
        if (s == "dexterity")    return r.dexterity.max;
    }
    return 0;  // race or stat not found — "no cap known"
}

const CompanionSkill& Character::companionSkill(int index) const {
    static CompanionSkill empty;
    if (index < 0 || index >= 5) return empty;
    return m_companionSkills[index];
}

bool Character::spendStatPoint(const QString& statName, int cap) {
    if (statPoints <= 0) return false;

    const QString s = statName.trimmed().toLower();
    int* target = nullptr;
    if (s == "strength")          target = &strength;
    else if (s == "intelligence") target = &intelligence;
    else if (s == "wisdom")       target = &wisdom;
    else if (s == "constitution") target = &constitution;
    else if (s == "charisma")     target = &charisma;
    else if (s == "dexterity")    target = &dexterity;
    if (!target) return false;

    // A cap of 0 or less means "no cap known" — still allow the spend rather
    // than silently blocking progress.
    if (cap > 0 && *target >= cap) return false;

    *target += 1;
    statPoints -= 1;
    return true;
}


bool Character::learnSkill(const QString& skillName, int& newLevel, QString& error) {
    const QVector<SkillDef>& skills = skillDefs();
    bool found = false;
    const SkillDef* def = nullptr;
    for (const SkillDef& s : skills) {
        if (s.name == skillName) {
            def = &s;
            found = true;
            break;
        }
    }
    if (!found) {
        error = QStringLiteral("Unknown skill: %1").arg(skillName);
        return false;
    }

    if (!def->prerequisite.isEmpty()) {
        int prereqLevel = skillLevel(def->prerequisite);
        if (prereqLevel < 1) {
            error = QStringLiteral("Prerequisite skill '%1' not learned.").arg(def->prerequisite);
            return false;
        }
    }

    if (m_skillPoints < def->cost) {
        error = QStringLiteral("Not enough skill points. Need %1, have %2.")
                    .arg(def->cost).arg(m_skillPoints);
        return false;
    }

    m_skillPoints -= def->cost;

    int currentLevel = skillLevel(skillName);
    newLevel = currentLevel + 1;
    skillLevels[skillName] = newLevel;

    error.clear();
    return true;
}

void Character::addSkillPoints(int points) {
    m_skillPoints += points;
}

int Character::skillPoints() const {
    return m_skillPoints;
    return m_skillPoints;
    return m_skillPoints;
}

int Character::skillLevel(const QString& skillName) const {
    return skillLevels.value(skillName, 0);
}



// --- Spell slots (slice 6.1d): Magic Proficiency & Spell Slots ---

int Character::schoolProficiencyFor(const QString& school) const {
    return schoolProficiency.value(school, 0);
}

void Character::setSchoolProficiency(const QString& school, int level) {
    schoolProficiency[school] = qBound(0, level, 3);
}

void Character::increaseSchoolProficiency(const QString& school) {
    int current = schoolProficiency.value(school, 0);
    if (current < 3) {
        schoolProficiency[school] = current + 1;
    }
}

void Character::addSpellSlot(const QString& school, int level, int count) {
    if (level < 1 || level > 3) return;
    if (count <= 0) return;
    SpellSlot slot;
    slot.school = school;
    slot.level = level;
    slot.count = count;
    spellSlots[level].append(slot);
}

int Character::spellSlotCount(const QString& school, int level) const {
    if (level < 1 || level > 3) return 0;
    int total = 0;
    for (const SpellSlot& slot : spellSlots[level]) {
        if (slot.school == school) {
            total += slot.count;
        }
    }
    return total;
}

bool Character::spendSpellSlot(const QString& school, int level) {
    if (level < 1 || level > 3) return false;
    int count = spellSlotCount(school, level);
    if (count <= 0) return false;
    for (int i = 0; i < spellSlots[level].size(); ++i) {
        if (spellSlots[level][i].school == school) {
            spellSlots[level][i].count--;
            if (spellSlots[level][i].count <= 0) {
                spellSlots[level].removeAt(i);
            }
            return true;
        }
    }
    return false;
}

// --- Consumables ---

bool Character::isConsumable(const HeldItem& item) {
    const ItemDef* def = ItemDatabase::instance().byName(item.name);
    if (!def) return false;
    // Only potions (23), scrolls (24) and tomes (25) are consumable — the same
    // rule useConsumable() enforces.
    return def->type == 23 || def->type == 24 || def->type == 25;
}

bool Character::isFood(const HeldItem& item) {
    const ItemDef* def = ItemDatabase::instance().byName(item.name);
    if (!def) return false;
    // Food is its own type (35). Type 22 is Amulets — the old eatFood() ate
    // jewellery because it gated on 22, and no real food item existed.
    return def->type == FOOD_TYPE;
}

QList<int> Character::foodIndices(const QList<HeldItem>& inventory) {
    QList<int> indices;
    for (int i = 0; i < inventory.size(); ++i) {
        if (isFood(inventory[i])) indices.append(i);
    }
    return indices;
}

bool Character::hasFood(const QList<HeldItem>& inventory) {
    for (const HeldItem& item : inventory) {
        if (isFood(item)) return true;
    }
    return false;
}

bool Character::useConsumable(int inventoryIndex, QString& effectDescription) {
    if (inventoryIndex < 0 || inventoryIndex >= inventory.size()) {
        effectDescription = "Invalid inventory index.";
        return false;
    }

    HeldItem item = inventory[inventoryIndex];
    const ItemDef* def = ItemDatabase::instance().byName(item.name);
    if (!def) {
        effectDescription = QString("Unknown item: %1").arg(item.name);
        return false;
    }

    // Only potions (23), scrolls (24), and tomes (25) are consumable.
    if (def->type != 23 && def->type != 24 && def->type != 25) {
        effectDescription = QString("%1 cannot be used.").arg(item.name);
        return false;
    }

    // Apply effect based on spellIndex / spellID.
    // For now, healing potions restore HP, mana potions restore mana.
    // This is a simplified system — full spell resolution comes in Phase 2.
    QString nameLower = item.name.toLower();
    if (nameLower.contains("healing") || nameLower.contains("health")) {
        int healAmount = 10 + (def->spellLvl * 5);
        hp = qMin(maxHp, hp + healAmount);
        effectDescription = QString("Restored %1 HP.").arg(healAmount);
    } else if (nameLower.contains("mana")) {
        int manaAmount = 10 + (def->spellLvl * 5);
        mana = qMin(maxMana, mana + manaAmount);
        effectDescription = QString("Restored %1 mana.").arg(manaAmount);
    } else if (nameLower.contains("strength")) {
        // Temporary buff — for now just show a message.
        // Full buff system comes in Phase 2.
        effectDescription = "You feel stronger! (Buff not yet implemented)";
    } else if (nameLower.contains("intelligence")) {
        effectDescription = "Your mind sharpens! (Buff not yet implemented)";
    } else if (nameLower.contains("cure") || nameLower.contains("poison")) {
        // Cure poison. The flag is StatusFlag::Poisoned (1 << 0); the old
        // literal 0x02 was Blinded, so this used to cure the wrong status.
        if (statusFlags & StatusFlag::Poisoned) {
            statusFlags &= ~StatusFlag::Poisoned;
            effectDescription = "Poison cured!";
        } else {
            effectDescription = "No poison to cure.";
        }
    } else {
        effectDescription = QString("Used %1. (Effect not yet implemented)").arg(item.name);
    }

    // Decrement charges.
    item.M4ED4--;
    if (item.M4ED4 <= 0) {
        inventory.removeAt(inventoryIndex);
        effectDescription += " The item is consumed.";
    } else {
        inventory[inventoryIndex] = item;
    }

    return true;
}

// --- Food / hunger ---

void Character::consumeHunger(int amount) {
    if (amount <= 0) return;
    hunger = qMax(0, hunger - amount);
}

void Character::restoreHunger(int amount) {
    if (amount <= 0) return;
    hunger = qMin(maxHunger, hunger + amount);
}

bool Character::eatFood(int inventoryIndex, QString& effectDescription) {
    if (inventoryIndex < 0 || inventoryIndex >= inventory.size()) {
        effectDescription = "Invalid inventory index.";
        return false;
    }

    HeldItem item = inventory[inventoryIndex];
    const ItemDef* def = ItemDatabase::instance().byName(item.name);
    if (!def) {
        effectDescription = QString("Unknown item: %1").arg(item.name);
        return false;
    }

    // Only real food (type 35) can be eaten. The old check used type 22, which
    // is Amulets — so it accepted jewellery and rejected every actual meal.
    if (!isFood(item)) {
        effectDescription = QString("%1 is not food.").arg(item.name);
        return false;
    }

    // Food restores hunger based on spellLvl (10 + spellLvl*5, min 10).
    int restoreAmount = qMax(10, 10 + def->spellLvl * 5);
    restoreHunger(restoreAmount);
    effectDescription = QString("You eat the %1. (+%2 hunger)")
                            .arg(item.name).arg(restoreAmount);

    // Decrement charges.
    item.M4ED4--;
    if (item.M4ED4 <= 0) {
        inventory.removeAt(inventoryIndex);
        effectDescription += " The food is consumed.";
    } else {
        inventory[inventoryIndex] = item;
    }

    return true;
}

void Character::setDead() {
    addStatus(StatusFlag::Dead);
    hp = 0;
    isAlive = false;
    // The body stays where it fell; dungeonLevel/X/Y are the recovery marker.
}

void Character::resurrect() {
    removeStatus(StatusFlag::Dead);
    isAlive = true;
    if (hp <= 0) hp = 1;
}

void Character::addExperience(int amount) {
    if (amount <= 0 || !isAlive) return;

    experience += amount;

    // Level-up thresholds come from the data-driven table (data/levels.json).
    LevelTable& lt = LevelTable::instance();
    int newLevel = lt.levelForXp(experience);

    while (level < newLevel) {
        level++;

        // Boost stats on level up
        maxHp += 5;
        hp = maxHp; // Heal on level up
        maxMana += 5;
        mana = maxMana;

        // Award skill points on level up
        m_skillPoints += GameConstants::SKILL_POINTS_PER_LEVEL;
    }
}

// --- Guild progression ---

int Character::guildLevel(const QString& guildName) const {
    // The serialized map is authoritative when it has a grown level (>1), so an
    // older membership entry (e.g. level 1 from before the migration) cannot
    // override it.
    const int mapLevel = guildLevels.value(guildName, 0);
    if (mapLevel > 1) return mapLevel;
    for (const auto& m : guildMemberships)
        if (m.guildName.compare(guildName, Qt::CaseInsensitive) == 0) return m.level;
    return mapLevel;
}

void Character::joinGuild(const QString& guildName) {
    const GuildDef* def = GuildCatalog::instance().byName(guildName);
    for (auto& m : guildMemberships)
        if (m.guildName.compare(guildName, Qt::CaseInsensitive) == 0) {
            // Idempotent join: never downgrade an existing member. A saved
            // level >1 in the map is authoritative; otherwise ensure level 1.
            const int mapLevel = guildLevels.value(guildName, 0);
            m.level = mapLevel > 1 ? mapLevel : qMax(1, m.level);
            m.pinned = true;
            for (auto& other : guildMemberships) other.pinned = false;
            guildLevels[guildName] = qMax(mapLevel, m.level);
            guildExperience[guildName] = guildExperience.value(guildName, 0);
            return;
        }
    GuildMembership m;
    m.guildName = guildName;
    m.guildId = def ? def->id : -1;
    // Preserve a saved level (e.g. legacy map data) instead of resetting to 1.
    const int mapLevel = guildLevels.value(guildName, 0);
    m.level = qMax(1, mapLevel > 1 ? mapLevel : 1);
    m.xp = 0;
    m.pinned = true;
    // The new guild becomes the character's current/primary guild.
    for (auto& other : guildMemberships) other.pinned = false;
    guildMemberships.append(m);
    // Keep legacy maps in sync for save compatibility.
    guildLevels[guildName] = qMax(mapLevel, m.level);
    guildExperience[guildName] = guildExperience.value(guildName, 0);
}

int Character::incrementGuildLevel(const QString& guildName) {
    if (guildLevel(guildName) <= 0) {
        joinGuild(guildName);
        return 1;
    }
    for (auto& m : guildMemberships)
        if (m.guildName.compare(guildName, Qt::CaseInsensitive) == 0) { m.level += 1; break; }
    guildLevels[guildName] = guildLevel(guildName);
    return guildLevel(guildName);
}

bool Character::acceptGuildQuest(const QString& guildName, const QString& questId) {
    if (guildLevel(guildName) <= 0) return false;  // must be a guild member
    // Re-accepting a completed quest is only allowed if it is repeatable.
    if (guildCompletedQuests.value(guildName).contains(questId)) {
        bool repeatable = false;
        for (const GuildQuest& q : guildQuests(guildName)) {
            if (q.id == questId) { repeatable = q.repeatable; break; }
        }
        if (!repeatable) return false;
    }
    guildAcceptedQuests[guildName].insert(questId);
    return true;
}

bool Character::completeGuildQuest(const QString& guildName, const QString& questId) {
    auto it = guildAcceptedQuests.find(guildName);
    if (it == guildAcceptedQuests.end() || !it->contains(questId)) return false;  // not accepted
    it->remove(questId);
    guildCompletedQuests[guildName].insert(questId);
    return true;
}

QString Character::guildRankName(const QString& guildName) const {
    return ::guildRankName(guildName, guildLevel(guildName));
}

QString Character::primaryGuildName() const {
    // Legacy saves store guild levels in the map, not the membership vector.
    if (guildMemberships.isEmpty()) {
        const auto it = guildLevels.constBegin();
        if (it != guildLevels.constEnd()) {
            // Non-const access through a mutable view is handled by the caller's
            // sync; see ensureGuildMemberships(). This fallback is only for
            // read-only queries, so return the first known guild name.
            for (auto it2 = guildLevels.constBegin(); it2 != guildLevels.constEnd(); ++it2) {
                if (it2.value() > 0) return it2.key();
            }
        }
    }
    for (const auto& m : guildMemberships)
        if (m.pinned) return m.guildName;
    // Fallback: first membership (old saves may not have pinned).
    if (!guildMemberships.isEmpty()) return guildMemberships.first().guildName;
    return QString();
}

int Character::totalGuildLevels() const {
    int total = 0;
    for (const auto& m : guildMemberships) total += m.level;
    return total;
}

qint64 Character::guildXpToNextLevel(const QString& guildName) const {
    const GuildDef* def = GuildCatalog::instance().byName(guildName);
    const int lvl = guildLevel(guildName);
    if (lvl <= 0) return 0;
    if (!def) return static_cast<qint64>(LevelTable::instance().xpForLevel(lvl));
    if (lvl >= def->prog.maxLevel) return 0; // maxed
    // Catalog progression: expFactor * level^levelMod (rounded).
    const double cost = def->prog.expFactor * std::pow(static_cast<double>(lvl), def->prog.levelMod);
    return static_cast<qint64>(std::ceil(cost));
}

bool Character::addGuildExperience(const QString& guildName, qint64 amount) {
    if (amount <= 0) return false;
    if (guildLevel(guildName) <= 0) joinGuild(guildName);

    for (auto& m : guildMemberships)
        if (m.guildName.compare(guildName, Qt::CaseInsensitive) == 0) {
            m.xp += amount;
            const GuildDef* def = GuildCatalog::instance().byName(guildName);
            while (m.level > 0 && (!def || m.level < def->prog.maxLevel)) {
                const qint64 need = guildXpToNextLevel(guildName);
                if (need <= 0 || m.xp < need) break;
                m.xp -= need;
                m.level += 1;
                if (m.hpGained < 5) m.hpGained += 5;
            }
            guildLevels[guildName] = m.level;
            guildExperience[guildName] = m.xp;
            return true;
        }
    return false;
}

// --- Party Implementation ---

QVariantMap Party::toMap() const {
    QVariantMap map;
    QVariantList charList;

    for (int i = 0; i < members.size(); ++i) {
        charList.append(members.at(i).toMap());
    }
    map["Members"] = charList;
    map["PLUTTEN"] = "PLUTTEN";
    return map;
}

void Party::loadFromMap(const QVariantMap &map) {
    // Replacing a party means replacing it: without this clear, every load
    // appends the saved members to whatever is already in memory and the
    // party doubles in size each time.
    members.clear();

    QVariantList charList = map.value("Members").toList();

    for (int i = 0; i < charList.size(); ++i) {
        Character c;
        c.loadFromMap(charList.at(i).toMap());
        members.append(c);
    }
}
