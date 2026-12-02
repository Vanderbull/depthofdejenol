#!/usr/bin/env python3
"""Generate a minimal QRC with only essential startup resources.
Everything else (monster sprites, wave bands, level maps) stays on disk
for lazy loading during gameplay."""
import os

RESOURCES_DIR = "resources"
QRC_FILE = "resources.qrc"

# Files that are loaded at startup or essential for core functionality
# Pattern: (relative_path_from_project_root, "core"|"lazy")
CORE_FILES = {
    # Audio - essential for gameplay
    "resources/audio/ogg/ASMO.ogg": "core",
    "resources/audio/ogg/BETTER.ogg": "core",
    "resources/audio/ogg/BIRDDIE.ogg": "core",
    "resources/audio/ogg/BIRD.ogg": "core",
    "resources/audio/ogg/BLACKOUT.ogg": "core",
    "resources/audio/ogg/BSTAB.ogg": "core",
    "resources/audio/ogg/BUGDIE.ogg": "core",
    "resources/audio/ogg/BUG.ogg": "core",
    "resources/audio/ogg/BYE.ogg": "core",
    "resources/audio/ogg/CHIT.ogg": "core",
    "resources/audio/ogg/city.ogg": "core",
    "resources/audio/ogg/citysc.ogg": "core",
    "resources/audio/ogg/COLD.ogg": "core",
    "resources/audio/ogg/DEMON.ogg": "core",
    "resources/audio/ogg/DEVIL.ogg": "core",
    "resources/audio/ogg/DI-ANIM.ogg": "core",
    "resources/audio/ogg/DI-DEMON.ogg": "core",
    "resources/audio/ogg/DIE.ogg": "core",
    "resources/audio/ogg/DI-HUMAN.ogg": "core",
    "resources/audio/ogg/DISEASE.ogg": "core",
    "resources/audio/ogg/DI-UNDEA.ogg": "core",
    "resources/audio/ogg/DOG.ogg": "core",
    "resources/audio/ogg/DRAGON.ogg": "core",
    "resources/audio/ogg/DRAIN.ogg": "core",
    "resources/audio/ogg/DROWN.ogg": "core",
    "resources/audio/ogg/DSTSLAM.ogg": "core",
    "resources/audio/ogg/dungeon.ogg": "core",
    "resources/audio/ogg/dungeonsc.ogg": "core",
    "resources/audio/ogg/EXPLOS.ogg": "core",
    "resources/audio/ogg/EXTING.ogg": "core",
    "resources/audio/ogg/FALL.ogg": "core",
    "resources/audio/ogg/FEAR.ogg": "core",
    "resources/audio/ogg/FIRE.ogg": "core",
    "resources/audio/ogg/FOG.ogg": "core",
    "resources/audio/ogg/FOUND.ogg": "core",
    "resources/audio/ogg/gen2.ogg": "core",
    "resources/audio/ogg/gen2sc.ogg": "core",
    "resources/audio/ogg/gen3general.ogg": "core",
    "resources/audio/ogg/gen3.ogg": "core",
    "resources/audio/ogg/gen3sc.ogg": "core",
    "resources/audio/ogg/generalsc.ogg": "core",
    "resources/audio/ogg/GIANT.ogg": "core",
    "resources/audio/ogg/GOBLIN.ogg": "core",
    "resources/audio/ogg/HELLO.ogg": "core",
    "resources/audio/ogg/HELP.ogg": "core",
    "resources/audio/ogg/HIT.ogg": "core",
    "resources/audio/ogg/intro.ogg": "core",
    "resources/audio/ogg/introsc.ogg": "core",
    "resources/audio/ogg/KILL.ogg": "core",
    "resources/audio/ogg/LYCAN.ogg": "core",
    "resources/audio/ogg/MAGE.ogg": "core",
    "resources/audio/ogg/MAGIC2.ogg": "core",
    "resources/audio/ogg/MAGIC.ogg": "core",
    "resources/audio/ogg/main.ogg": "core",
    "resources/audio/ogg/mainsc.ogg": "core",
    "resources/audio/ogg/MAKELEV.ogg": "core",
    "resources/audio/ogg/MESSAGE.ogg": "core",
    "resources/audio/ogg/MOAN.ogg": "core",
    "resources/audio/ogg/MYTHIC.ogg": "core",
    "resources/audio/ogg/OPEN.ogg": "core",
    "resources/audio/ogg/OUCH.ogg": "core",
    "resources/audio/ogg/PARAL.ogg": "core",
    "resources/audio/ogg/PLANTATT.ogg": "core",
    "resources/audio/ogg/POISON.ogg": "core",
    "resources/audio/ogg/RAISE.ogg": "core",
    "resources/audio/ogg/RIP.ogg": "core",
    "resources/audio/ogg/SCURRY.ogg": "core",
    "resources/audio/ogg/SHOCK.ogg": "core",
    "resources/audio/ogg/SLICE.ogg": "core",
    "resources/audio/ogg/SLIME.ogg": "core",
    "resources/audio/ogg/SLIMETR.ogg": "core",
    "resources/audio/ogg/SNAKE.ogg": "core",
    "resources/audio/ogg/SPIT.ogg": "core",
    "resources/audio/ogg/STEAL.ogg": "core",
    "resources/audio/ogg/STONE.ogg": "core",
    "resources/audio/ogg/SWING.ogg": "core",
    "resources/audio/ogg/TELEPORT.ogg": "core",
    "resources/audio/ogg/theme.ogg": "core",
    "resources/audio/ogg/themesc.ogg": "core",
    "resources/audio/ogg/UNDEAD.ogg": "core",
    "resources/audio/ogg/WADE.ogg": "core",
    "resources/audio/ogg/WARRIOR.ogg": "core",
    "resources/audio/ogg/WATER1.ogg": "core",
    "resources/audio/ogg/WATERD.ogg": "core",
    "resources/audio/ogg/WATER.ogg": "core",
    "resources/audio/ogg/WITHER.ogg": "core",
    "resources/audio/ogg/YEECH.ogg": "core",
    # Music (mp3)
    "resources/mp3/mordor.mp3": "core",
    # Core startup images
    "resources/images/bank.png": "core",
    "resources/images/confinement.png": "core",
    "resources/images/dungeon.png": "core",
    "resources/images/exit_icon.png": "core",
    "resources/images/general_store.png": "core",
    "resources/images/guilds.png": "core",
    "resources/images/mordor_art.png": "core",
    "resources/images/morgue.png": "core",
    "resources/images/seer.png": "core",
    "resources/images/antimagic.png": "core",
    "resources/images/box.png": "core",
    "resources/images/chest.png": "core",
    "resources/images/chute.png": "core",
    "resources/images/dig.png": "core",
    "resources/images/door.png": "core",
    "resources/images/dungeonsprites.png": "core",
    "resources/images/extinguisher.png": "core",
    "resources/images/faceeast.png": "core",
    "resources/images/facenorth.png": "core",
    "resources/images/facesouth.png": "core",
    "resources/images/facewest.png": "core",
    "resources/images/filter_sand.png": "core",
    "resources/images/filter_water.png": "core",
    "resources/images/floor_sand.png": "core",
    "resources/images/floor_stone.png": "core",
    "resources/images/floor_water.png": "core",
    "resources/images/fog.png": "core",
    "resources/images/hostile.png": "core",
    "resources/images/introtitle.png": "core",
    "resources/images/tavern.png": "core",
    "resources/images/library.png": "core",
    "resources/images/quest_board.png": "core",
    "resources/images/character_sheet.png": "core",
    "resources/images/bestiary.png": "core",
    "resources/images/journal.png": "core",
    "resources/images/npc.png": "core",
    # Font sprite sheet
    "resources/images/font_spritesheet_transparent.png": "core",
}

def generate_minimal_qrc():
    entries = []
    for fpath, category in CORE_FILES.items():
        rel_path = fpath  # Already relative to project root (QRC is at project root)
        # Normalize path separators for Qt
        rel_path = rel_path.replace(os.sep, '/')
        entries.append((rel_path, category))

    # Sort for deterministic output
    entries.sort(key=lambda x: x[0])

    # Build QRC content
    lines = []
    lines.append('<!DOCTYPE RCC>')
    lines.append('<RCC version="1.0">')
    lines.append('<qresource prefix="/">')

    for entry, category in entries:
        lines.append(f'    <file>{entry}</file>')

    lines.append('</qresource>')
    lines.append('</RCC>')

    qrc_content = '\n'.join(lines)

    # Write to file
    with open(QRC_FILE, 'w') as f:
        f.write(qrc_content)

    core_count = sum(1 for _, c in entries if c == "core")
    print(f"Generated {QRC_FILE} with {len(entries)} entries ({core_count} core, rest lazy)")

if __name__ == '__main__':
    generate_minimal_qrc()
