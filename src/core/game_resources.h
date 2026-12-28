#ifndef GAME_RESOURCES_H
#define GAME_RESOURCES_H

#include <QHash>
#include <QPixmap>
#include <QIcon>
#include <QString>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
/**
 * @brief Manages all game-related assets (images/pixmaps).
 *
 * It uses a static pattern for single-point access and lazy loading.
 */
class GameResources {
public:
    /**
     * @brief Retrieves the QPixmap associated with a given key.
     * @param key The unique string identifier for the image (e.g., "player_sprite").
     * @return The requested QPixmap. Returns a null QPixmap if not found.
     */
    static QPixmap getPixmap(const QString& key) {
        // Lazy initialization: Load resources only on the first call
        if (s_resources.isEmpty()) {
            loadResources();
        }

        // Return the pixmap (QHash::value returns a default/null value if key doesn't exist)
        return s_resources.value(key);
    }

    /**
     * @brief The shared placeholder icon used for any entity with no specific artwork.
     */
    static QIcon genericIcon() {
        return QIcon(getPixmap("icon_generic"));
    }

    /**
     * @brief Resolve an entity icon: a specific image if one exists in `specificDir`
     *        (matched by normalized file name), otherwise the shared generic placeholder.
     *
     * @param displayName  entity name (e.g. spell/item/monster name) used to match a specific file.
     * @param specificDir  directory to scan for a specific image (e.g. "resources/images/spells");
     *                     empty string forces the generic icon.
     * @return The specific pixmap as a QIcon if found, else the generic icon.
     */
    static QIcon entityIcon(const QString& displayName, const QString& specificDir) {
        auto norm = [](const QString& s) { QString r; for (const QChar c : s) if (c.isLetterOrNumber()) r += c.toLower(); return r; };
        const QString n = norm(displayName);
        if (!specificDir.isEmpty()) {
            const QDir dir(specificDir);
            const auto files = dir.entryList({"*.png", "*.jpg", "*.jpeg", "*.bmp"}, QDir::Files);
            for (const QString& f : files) {
                if (norm(QFileInfo(f).completeBaseName()) == n)
                    return QIcon(QPixmap(specificDir + "/" + f));
            }
        }
        return QIcon(getPixmap("icon_generic"));
    }

    /**
     * @brief Explicitly triggers the loading of all game resources from the file system.
     *
     * This function should be called once during game startup.
     */
    static void loadAllResources() {
        if (s_resources.isEmpty()) {
            loadResources();
        } else {
            qDebug() << "Game resources already loaded (skip).";
        }
    }

private:
    // Declaration of the static storage container (must be defined in a .cpp file)
    static QHash<QString, QPixmap> s_resources;
    QStringList m_failedResources;

    /**
     * @brief Internal function to handle the resource loading logic from the file system.
     */
    static void _loadResources() {
        // --- 1. Define the base path for your resources ---
        // IMPORTANT: This path is RELATIVE to where your executable is run from.
        // A common setup places the assets folder next to the executable.
        const QString RESOURCE_PATH = "resources/images/";

        // Files are loaded explicitly below — no directory scanning needed
        // QDir dir(RESOURCE_PATH);
        // if (!dir.exists()) { ... }
        // QStringList nameFilters;
        // nameFilters << "*.png" << "*.jpg" << "*.jpeg" << "*.gif" << "*.bmp";
        // QFileInfoList fileList = dir.entryInfoList(nameFilters, QDir::Files | QDir::Readable);
        // foreach (const QFileInfo &fileInfo : fileList) { ... }

        // --- 4. Final check and reporting ---
        if (s_resources.isEmpty()) {
            qWarning() << "No game resources were loaded from:" << RESOURCE_PATH;
        } else {
            qDebug() << "Group Successfully loaded" << s_resources.count() << "game resources from the file system.";
        }
    }

    /**
     * @brief Loads all game assets into the static hash.
     *
     * IMPORTANT: Use the Qt Resource System path (`:/images/file.png`) for deployment.
     */
    static void loadResources() {
        // --- YOUR IMAGE LOADING GOES HERE ---

        // Example paths (replace these with your actual files/resource paths)
        s_resources.insert("bank", QPixmap("resources/images/bank.png"));
        s_resources.insert("confinement", QPixmap("resources/images/confinement.png"));
        s_resources.insert("dungeon", QPixmap("resources/images/dungeon.png"));
        s_resources.insert("temple", QPixmap("resources/images/temple.jpeg"));
        s_resources.insert("abyss", QPixmap("resources/images/abyss.jpeg"));
        s_resources.insert("engine", QPixmap("resources/images/engine.jpeg"));
        s_resources.insert("exit_icon", QPixmap("resources/images/exit_icon.png"));
        s_resources.insert("general_store", QPixmap("resources/images/general_store.png"));
        s_resources.insert("guilds", QPixmap("resources/images/guilds.png"));
        s_resources.insert("mordor_art", QPixmap("resources/images/mordor_art.png"));
        s_resources.insert("morgue", QPixmap("resources/images/morgue.png"));
        s_resources.insert("seer", QPixmap("resources/images/seer.png"));
        s_resources.insert("antimagic", QPixmap("resources/images/antimagic.png"));
        s_resources.insert("box", QPixmap("resources/images/box.png"));
        s_resources.insert("chest", QPixmap("resources/images/chest.png"));
        s_resources.insert("chute", QPixmap("resources/images/chute.png"));
        s_resources.insert("dig", QPixmap("resources/images/dig.png"));
        s_resources.insert("door", QPixmap("resources/images/door.png"));
        s_resources.insert("dungeonsprites", QPixmap("resources/images/dungeonsprites.png"));
        s_resources.insert("extinguisher", QPixmap("resources/images/extinguisher.png"));
        s_resources.insert("face_east", QPixmap("resources/images/faceeast.png"));
        s_resources.insert("face_north", QPixmap("resources/images/facenorth.png"));
        s_resources.insert("face_south", QPixmap("resources/images/facesouth.png"));
        s_resources.insert("face_west", QPixmap("resources/images/facewest.png"));
        s_resources.insert("filtersand", QPixmap("resources/images/filter_sand.png"));
        s_resources.insert("filterwater", QPixmap("resources/images/filter_water.png"));
        s_resources.insert("floorsand", QPixmap("resources/images/floor_sand.png"));
        s_resources.insert("floorstone", QPixmap("resources/images/floor_stone.png"));
        s_resources.insert("floorwater", QPixmap("resources/images/floor_water.png"));
        s_resources.insert("fog", QPixmap("resources/images/fog.png"));
        s_resources.insert("hostile", QPixmap("resources/images/hostile.png"));
        s_resources.insert("introtitle", QPixmap("resources/images/introtitle.png"));

        // Shared placeholder for any entity (item/spell/monster) with no specific artwork.
        s_resources.insert("icon_generic", QPixmap("resources/images/icon_generic.png"));

        // City-dialog buttons. theCity::loadButtonIcons() requests these keys,
        // so they must be registered here or the buttons render blank.
        s_resources.insert("tavern", QPixmap("resources/images/tavern.png"));
        s_resources.insert("library", QPixmap("resources/images/library.png"));
        s_resources.insert("quest_board", QPixmap("resources/images/quest_board.png"));
        s_resources.insert("character_sheet", QPixmap("resources/images/character_sheet.png"));
        s_resources.insert("bestiary", QPixmap("resources/images/bestiary.png"));
        s_resources.insert("journal", QPixmap("resources/images/journal.png"));
        s_resources.insert("npc", QPixmap("resources/images/npc.png"));

        // Debug output to confirm loading
        qDebug() << "Game resources loaded:" << s_resources.count() << "items.";

        // Report every key whose file failed to load, not just general_store.
        for (auto it = s_resources.constBegin(); it != s_resources.constEnd(); ++it) {
            if (it.value().isNull()) {
                qWarning() << "Missing game resource:" << it.key();
            }
        }
    }

    // Delete constructor/destructor to prevent instantiation (it's a static utility class)
    GameResources() = delete;
    ~GameResources() = delete;
};

#endif // GAME_RESOURCES_H