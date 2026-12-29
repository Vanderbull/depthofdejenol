#include "charactersheet_model.h"

#include <QtGlobal>

#include "character.h"
#include "items/ItemDatabase.h"
#include "spell_casting/SpellBook.h"
#include "core/gameStateManager.h"
#include "core/GameConstants.h"

namespace {

// Core resistance index order (verified in library_dialog.cpp):
//   0 Fire, 1 Cold, 2 Electric, 3 Mind, 4 Poison, 5 Disease, 6 Magic,
//   7 Physical, 8 Weapon, 9 Spell, 10 Special, 11 unused.
// The spec's ten types are Fire..Drain; the core tracks Physical/Weapon/Spell/
// Special instead of Stone/Paralysis/Drain, so those read 0 here.
int coreResistIndex(int specIndex) {
    return (specIndex >= 0 && specIndex <= 6) ? specIndex : -1;
}

SheetItem toSheetItem(const HeldItem& it, const ItemDatabase& db) {
    SheetItem si;
    si.id = it.M4E97;
    si.charges = it.M4ED4;          // HeldItem::M4ED4 = charges
    si.identified = it.identified;
    const ItemDef* def = db.byId(it.M4E97);
    if (def) {
        si.name = it.name.isEmpty() ? def->name : it.name;
        si.cursed = def->cursed;
        si.twoHanded = (def->nHands == 2);
    } else {
        si.name = it.name;
    }
    return si;
}

} // namespace

CharacterSheetData buildCharacterSheetData(const Character& c) {
    CharacterSheetData d;
    const ItemDatabase& items = ItemDatabase::instance();

    // 1. Identity -----------------------------------------------------------
    d.identity.name = c.name;
    d.identity.race = c.race;
    {
        // M4EBF is an index into ALIGNMENT_NAMES {Good, Neutral, Evil}.
        int ai = c.M4EBF;
        if (ai < 0) ai = 0;
        if (ai > 2) ai = 2;
        d.identity.alignment = GameConstants::ALIGNMENT_NAMES.at(ai);
    }
    d.identity.age = c.age;
    {
        // MaxAge from the race table (Human 80 / Elf 500 / Dwarf 200 / Gnome 150).
        const auto limits = GameConstants::getRaceAgeLimits();
        const auto it = limits.constFind(c.race);
        d.identity.maxAge = (it != limits.end()) ? it.value() : 0;
    }
    d.identity.goldOnHand = c.gold;
    d.identity.goldInBank = static_cast<int>(c.M579B);
    d.identity.floor = c.dungeonLevel;
    d.identity.x = c.dungeonX;
    d.identity.y = c.dungeonY;
    d.identity.facing = 0;   // core does not track facing yet

    // 2. Attributes: natural / itemBonus / currentDrained ---------------------
    for (const QString& name : GameConstants::STAT_NAMES) {
        StatValue sv;
        sv.natural = c.baseStat(name);
        sv.itemBonus = c.effectiveStat(name) - c.baseStat(name);
        // The core tracks no stat drains, so current == natural + itemBonus.
        sv.currentDrained = sv.natural + sv.itemBonus;
        d.attributes.insert(name, sv);
    }

    // 3. Vitals & derived ----------------------------------------------------
    d.vitals.hpCurrent = c.hp;
    d.vitals.hpMax = c.maxHp;   // tracked max (CON + guild levels; ignores item CON)
    d.vitals.spCurrent = c.mana;
    // SP max per spec: natural INT*5 + natural WIS*5 (ignores item INT/WIS).
    d.vitals.spMax = c.baseStat("Intelligence") * 5 + c.baseStat("Wisdom") * 5;

    // A/D: "stat offsets + equipped item bonuses + single highest guild A/D".
    // The equipped-item term is well-defined; the stat-offset rule and the
    // per-guild A/D amount are not implemented/tracked by the core, so those
    // components are exposed as 0 and A/D currently reflects item bonuses.
    int itemAtt = 0, itemDef = 0;
    for (const HeldItem& it : c.equipped) {
                // The Equipped list is authoritative; the persisted flag can be stale (e.g. old saves). // equipped only
        const ItemDef* def = items.byId(it.M4E97);
        if (!def) continue;
        itemAtt += def->att;
        itemDef += def->def;
    }
    // A/D baseline: stat offsets (STR/DEX -> attack, CON/WIS -> defense) +
    // equipped item att/def + known combat spell attack/defense bonuses.
    const int statAttack = (c.effectiveStrength() + c.effectiveDexterity()) / 2;
    const int statDefense = (c.effectiveConstitution() + c.effectiveWisdom()) / 2;
    int spellAttack = 0, spellDefense = 0;
    const SpellBook& spellBook = SpellBook::instance();
    if (spellBook.isLoaded()) {
        for (const SpellDef& sp : spellBook.spellsFor(c)) {
            if (!sp.isCombatSpell) continue;
            spellAttack += sp.attackBonus;
            spellDefense += sp.defenseBonus;
        }
    }
    d.vitals.adStatOffsets = statAttack + statDefense;
    d.vitals.adItemBonuses = itemAtt + itemDef;
    d.vitals.adGuild = 0;
    d.vitals.attack = c.effectiveAttack();
    d.vitals.defense = c.effectiveDefense();

    // Resistances: the spec's ten types. Fire..Magic from core indices 0..6;
    // Stone/Paralysis/Drain are not tracked by the core (it uses
    // Physical/Weapon/Spell/Special) and read 0.
    const QStringList resNames = {"Fire", "Cold", "Electric", "Mind", "Poison",
                                 "Disease", "Magic", "Stone", "Paralysis", "Drain"};
    for (int i = 0; i < 10; ++i) {
        const int coreIdx = coreResistIndex(i);
        d.vitals.resistances.insert(resNames[i],
                                    (coreIdx >= 0) ? c.resistances[coreIdx] : 0);
    }

    // 4. Status & conditions -------------------------------------------------
    d.status.poisoned = (c.statusFlags & GameConstants::Poisoned) != 0;
    d.status.blind = (c.statusFlags & GameConstants::Blinded) != 0;
    // EntityStatus has no bits for diseased/paralyzed/stoned/confined yet.
    d.status.diseased = false;
    d.status.paralyzed = false;
    d.status.stoned = false;
    d.status.confined = false;
    // Passive abilities granted by equipped gear (ItemDef::abilities bitmask).
    quint32 mask = 0;
    QStringList abilityItems;
    for (const HeldItem& it : c.equipped) {
        // The Equipped list is authoritative; the persisted flag can be stale (old saves).
        const ItemDef* def = items.byId(it.M4E97);
        if (!def || !def->abilities) continue;
        mask |= static_cast<quint32>(def->abilities);
        abilityItems.append(def->name);
    }
    d.status.gearAbilities = mask;
    d.status.gearAbilityItems = abilityItems;

    // 5. Guilds -------------------------------------------------------------
    int bestLevel = -1;
    for (auto it = c.guildLevels.constBegin(); it != c.guildLevels.constEnd(); ++it) {
        const QString& name = it.key();
        const int level = it.value();
        CharacterSheetData::GuildEntry ge;
        ge.id = GameConstants::GUILD_NAMES.indexOf(name);
        ge.name = name;
        ge.level = level;
        ge.xp = c.guildExperience.value(name, 0);
        // Active quest = first accepted-but-not-completed quest for this guild.
        const auto accepted = c.guildAcceptedQuests.value(name);
        const auto completed = c.guildCompletedQuests.value(name);
        for (const QString& q : accepted) {
            if (!completed.contains(q)) { ge.activeQuest = q; break; }
        }
        d.guilds.append(ge);
        if (level > bestLevel) { bestLevel = level; d.activeGuildId = ge.id; }
    }

    // 6. Equipment (8 spec slots) & backpack --------------------------------
    auto slotItem = [&](int coreSlot) -> SheetItem {
        for (const HeldItem& it : c.equipped) {
            // The Equipped list is authoritative; the persisted flag can be stale (e.g. old saves).
            const ItemDef* def = items.byId(it.M4E97);
            if (!def || def->slot() != coreSlot) continue;
            return toSheetItem(it, items);
        }
        return SheetItem{};
    };
    d.weapon = slotItem(ItemSlot::MainHand);
    d.armor = slotItem(ItemSlot::Body);
    d.helm = slotItem(ItemSlot::Head);
    d.gloves = slotItem(ItemSlot::Hands);
    d.boots = slotItem(ItemSlot::Feet);
    d.rings = slotItem(ItemSlot::Ring);
    if (!d.rings.occupied()) d.rings = slotItem(ItemSlot::Neck);  // fold Neck in
    // The core has a single off-hand slot; spec separates Offhand and Shield.
    d.offhand = slotItem(ItemSlot::OffHand);
    d.shield = d.offhand;   // same core slot (documented)
    // A two-handed weapon blocks the off-hand slot.
    if (d.weapon.twoHanded) d.offhand = SheetItem{};

    // Backpack = unequipped items (c.inventory).
    for (const HeldItem& it : c.inventory) {
        d.backpack.append(toSheetItem(it, items));
    }

    // 6. Equipment: map equipped HeldItems to the 8 spec slots.
    auto setSlot = [&](ItemSlot::Slot slot, SheetItem& out) {
        out = SheetItem{};
        for (const HeldItem& it : c.equipped) {
            // The Equipped list is authoritative; the persisted flag can be stale (e.g. old saves).
            const ItemDef* def = items.byId(it.M4E97);
            if (!def || def->slot() != slot) continue;
            out.name = it.name;
            out.id = it.M4E97;
            out.identified = it.identified;
            out.cursed = def->cursed;
            out.charges = it.M4ED4;
            out.twoHanded = (def->nHands == 2);
            return;
        }
    };
    setSlot(ItemSlot::MainHand, d.weapon);
    setSlot(ItemSlot::OffHand, d.offhand);
    setSlot(ItemSlot::Body, d.armor);
    setSlot(ItemSlot::Head, d.helm);
    setSlot(ItemSlot::OffHand, d.shield);   // single off-hand slot mirrors shield
    setSlot(ItemSlot::Hands, d.gloves);
    setSlot(ItemSlot::Feet, d.boots);
    setSlot(ItemSlot::Ring, d.rings);

    // 7. Spells -------------------------------------------------------------
    const SpellBook& sb = SpellBook::instance();
    if (sb.isLoaded()) {
        for (const SpellDef& s : sb.spellsFor(c)) {
            CharacterSheetData::SpellEntry se;
            se.name = s.name;
            se.school = s.category;                       // school/type
            se.spCost = s.mana;                           // SP cost
            int highest = 0;
            for (const QString& g : s.guilds)             // effectiveness scales
                highest = qMax(highest, c.guildLevel(g)); // by highest teaching guild
            se.highestTeachingGuildLevel = highest;
            d.spells.append(se);
        }
    }

    // 8. Companions (owned/bound + bind state from the game state manager) ----
    auto* gsm = gameStateManager::instance();
    const auto owned = gsm->getOwnedCompanions();
    for (auto it = owned.constBegin(); it != owned.constEnd(); ++it) {
        CharacterSheetData::CompanionEntry ce;
        ce.name = it.key();
        ce.bindLevel = gsm->getCompanionBindLevel(it.key());
        ce.broken = gsm->companionBindBroken(it.key());
        ce.bound = !ce.broken;
        d.companions.append(ce);
    }

    return d;
}