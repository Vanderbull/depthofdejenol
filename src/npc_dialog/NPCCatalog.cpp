#include "NPCCatalog.h"

const QList<NPC>& NPCCatalog::all() {
    static const QList<NPC> npcs = [] {
        auto make = [](const QString& id, const QString& name, const QString& role,
                       const QString& personality, const QString& greeting,
                       const QStringList& hints, const QString& location) {
            NPC n;
            n.id = id;
            n.name = name;
            n.role = role;
            n.personality = personality;
            n.greeting = greeting;
            n.hints = hints;
            n.location = location;
            return n;
        };

        QList<NPC> npcs;
        npcs.append(make("guildmaster_borin", "Guildmaster Borin", "Guildmaster",
                         "Grizzled and pragmatic. Respects strength and gold.",
                         "Another adventurer. The guild always has work for those who survive.",
                         {"Floor 5 has a guardian. Bring a full party and healing potions.",
                          "The deeper you go, the deadlier the monsters. Do not rush.",
                          "Bank your gold. Death in the dungeon costs more than you think."},
                         "Guild Hall"));

        npcs.append(make("captain_rella", "Captain Rella", "Captain of the Guard",
                         "Blunt and no-nonsense. Hates goblins.",
                         "The city walls hold, but the roads do not. Watch your back.",
                         {"Goblins raid caravans on floor 3. They travel in packs.",
                          "Orcs on floor 10 hit like mules. Shield up.",
                          "Report kills to the quest board. The city pays."},
                         "Guard Barracks"));

        npcs.append(make("priest_aldric", "Priest Aldric", "Priest of Light",
                         "Calm and compassionate. Believes in second chances.",
                         "The light watches over you, even in the dark.",
                         {"Skeletons on floor 7 fear holy magic. Bring a priest.",
                          "The crypts are cursed. Cure poison before it kills you.",
                          "Resurrection is possible, but it is not cheap."},
                         "Temple"));

        npcs.append(make("temple_acolyte_mira", "Temple Acolyte Mira", "Temple Acolyte",
                         "Eager and nervous. New to the temple.",
                         "Blessings upon you. The moonpetal herbs grow on floor 2.",
                         {"Moonpetal herbs are needed for healing potions.",
                          "The temple accepts donations. Gold for blessings.",
                          "Evil creatures fear the light. Carry a holy symbol."},
                         "Temple"));

        npcs.append(make("innkeeper_greta", "Innkeeper Greta", "Innkeeper",
                         "Warm and gossipy. Knows everyone's business.",
                         "Welcome, dear. A warm bed and a cold beer await.",
                         {"Rest here to restore HP and mana. It costs gold, but it is worth it.",
                          "Cure poison and blindness before you delve. The dungeon is cruel.",
                          "Time passes quickly in the dark. Do not tarry."},
                         "Tavern"));

        npcs.append(make("librarian_sage", "Librarian Sage", "Librarian",
                         "Quiet and studious. Speaks in riddles.",
                         "Knowledge is power. The library holds many secrets.",
                         {"The bestiary records every monster you have faced.",
                          "Read the journals of fallen heroes. Learn from their mistakes.",
                          "The Prince of Devils waits on floor 15. Prepare well."},
                         "Library"));

        npcs.append(make("seer_elara", "Seer Elara", "Seer",
                         "Cryptic and distant. Sees fragments of the future.",
                         "The threads of fate are tangled. I see... darkness and light.",
                         {"The gate can be closed, but the price is high.",
                          "The Prince is not the only danger. The dungeon itself is alive.",
                          "Trust your party. Alone, you will fall."},
                         "Seer's Tower"));

        npcs.append(make("banker_vex", "Banker Lord Vex", "Banker",
                         "Cold and calculating. Gold is his only god.",
                         "Your gold is safe with us. For a fee.",
                         {"Deposit gold before you delve. The dungeon takes everything.",
                          "Interest accrues over time. Patience is profitable.",
                          "A dead adventurer's gold is forfeit. Do not die."},
                         "Royal Bank"));

        npcs.append(make("blacksmith_dain", "Blacksmith Dain", "Blacksmith",
                         "Gruff and proud. Respects craftsmanship.",
                         "Need steel? I forge the best in the city.",
                         {"Bronze is for beginners. Iron and steel for the serious.",
                          "Adamantite and mithril are found deep. Very deep.",
                          "A sharp blade saves lives. A dull one costs them."},
                         "Blacksmith"));

        npcs.append(make("morgue_keeper_silas", "Morgue Keeper Silas", "Morgue Keeper",
                         "Somber and matter-of-fact. Death is his business.",
                         "Another one for the cold room. What can I do for you?",
                         {"The dead can be resurrected, but the cost scales with level.",
                          "Bodies left in the dungeon can be recovered. For a price.",
                          "Hardcore mode means no resurrection. Choose wisely."},
                         "Morgue"));

        return npcs;
    }();
    return npcs;
}

const NPC* NPCCatalog::findById(const QString& id) {
    for (const NPC& npc : all()) {
        if (npc.id == id)
            return &npc;
    }
    return nullptr;
}

const NPC* NPCCatalog::findByName(const QString& name) {
    for (const NPC& npc : all()) {
        if (npc.name == name)
            return &npc;
    }
    return nullptr;
}

QStringList NPCCatalog::allHints() {
    QStringList hints;
    for (const NPC& npc : all())
        hints.append(npc.hints);
    return hints;
}

QStringList NPCCatalog::hintsFromId(const QString& id) {
    const NPC* npc = findById(id);
    return npc ? npc->hints : QStringList{};
}