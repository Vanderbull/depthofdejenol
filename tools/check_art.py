#!/usr/bin/env python3
"""Art audit for the bestiary: which portraits come from monsters/mon*.jpg,
which fall back to the content MON*.jpg, and which referenced/monster-folder
files are missing or unreferenced.

Run directly: python3 tools/check_art.py
Exit 0 when every bestiary entry resolves to an existing portrait; unreferenced
files are reported as warnings (they may be intentional alternates/art in flight).
"""
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BESTIARY = os.path.join(ROOT, "data", "bestiary.json")
MONSTERS_DIR = os.path.join(ROOT, "resources", "images", "monsters")


def exists(rel):
    return bool(rel) and os.path.exists(os.path.join(ROOT, rel))


def main():
    with open(BESTIARY, encoding="utf-8") as fh:
        data = json.load(fh)

    missing = []
    via_mon = 0
    via_content = 0
    referenced_mon = set()

    for monster in data.get("monsters", []):
        picture = monster.get("picture")
        image = monster.get("image", "")
        mon = ""
        if isinstance(picture, int) and picture > 0:
            mon = f"resources/images/monsters/mon{picture}.jpg"

        chosen = mon if mon and exists(mon) else image
        if chosen == mon and exists(mon):
            via_mon += 1
            referenced_mon.add(mon)
        else:
            via_content += 1

        if not exists(chosen):
            missing.append(
                (
                    monster.get("name", "?"),
                    picture,
                    image,
                    mon,
                )
            )

    unreferenced = []
    if os.path.isdir(MONSTERS_DIR):
        for name in sorted(os.listdir(MONSTERS_DIR)):
            if not name.lower().endswith((".png", ".jpg", ".jpeg", ".bmp")):
                continue
            rel = f"resources/images/monsters/{name}"
            if rel not in referenced_mon:
                unreferenced.append(name)

    print(f"Bestiary entries: {len(data.get('monsters', []))}")
    print(f"Portraits from monsters/mon*.jpg: {via_mon}")
    print(f"Portraits from content MON*.jpg: {via_content}")
    print(f"Missing required portraits: {len(missing)}")
    for name, picture, image, mon in missing:
        print(f"  MISSING  {name}  (picture={picture}, content={image!r}, mon={mon!r})")
    print(f"Unreferenced files in resources/images/monsters/: {len(unreferenced)}")
    for name in unreferenced:
        print(f"  ORPHAN   {name}")

    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())