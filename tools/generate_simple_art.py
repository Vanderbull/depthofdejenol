#!/usr/bin/env python3
"""Generate simplified 256x256 monster portraits and item portraits.

Monsters are downscaled and posterized versions of the existing MON*.jpg art.
Items are flat, vector-style icons derived from the MDATA3 sub-item type so the
Library has a visual entry for every item without overwriting source art.
"""
from __future__ import annotations

import csv
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
IMG = ROOT / "resources" / "images"
MON_SIMPLE = IMG / "monsters_simple"
ITEM_DIR = IMG

SIZE = 256
BG = (24, 24, 28)
BORDER = (62, 62, 70)
CREAM = (226, 214, 180)
GOLD = (212, 175, 55)
STEEL = (154, 164, 178)
LEATHER = (139, 90, 43)
CLOTH = (107, 74, 47)
GEM = (120, 200, 180)
POTION = (180, 90, 180)
SCROLL = (210, 190, 150)


def _rounded(draw: ImageDraw.ImageDraw, box, radius, fill=None, outline=None, width=1):
    draw.rounded_rectangle(box, radius=radius, fill=fill, outline=outline, width=width)


def _polygon(draw: ImageDraw.ImageDraw, points, fill, outline=None, width=1):
    draw.polygon(points, fill=fill, outline=outline, width=width)


def _line(draw: ImageDraw.ImageDraw, p1, p2, fill, width=6):
    draw.line([p1, p2], fill=fill, width=width, joint="curve")


def _shade(color, factor: float) -> tuple[int, int, int]:
    return tuple(min(255, max(0, int(c * factor))) for c in color[:3])


def draw_icon(draw: ImageDraw.ImageDraw, item_type: int, hue: int) -> None:
    """Draw a flat item icon for an MDATA3 sub-item type."""
    accent = [GOLD, STEEL, LEATHER, CLOTH, GEM, POTION, SCROLL][hue % 7]

    if item_type == 0:  # Hands / gloves
        _rounded(draw, (78, 105, 180, 190), 28, fill=accent, outline=BG, width=4)
        draw.polygon([(115, 115), (150, 115), (150, 175), (115, 175)], fill=accent)
    elif item_type in (1, 3, 4, 6, 7):  # dagger, sword, staff, axe, hammer
        _line(draw, (128, 210), (128, 70), accent, 12)
        if item_type == 1:
            _line(draw, (90, 145), (166, 145), CREAM, 8)
            draw.rectangle((118, 195, 138, 220), fill=accent)
        elif item_type == 3:
            _line(draw, (128, 190), (128, 70), accent, 14)
            _line(draw, (85, 140), (171, 140), CREAM, 10)
            draw.rectangle((118, 200, 138, 225), fill=accent)
        elif item_type == 4:
            _line(draw, (128, 220), (128, 70), accent, 10)
            draw.ellipse((108, 45, 148, 85), fill=accent, outline=BG, width=4)
        elif item_type == 6:
            _line(draw, (128, 220), (128, 80), accent, 12)
            _polygon(draw, [(128, 70), (190, 115), (150, 140), (128, 110)], fill=accent)
        else:
            _line(draw, (128, 220), (128, 80), accent, 12)
            _rounded(draw, (100, 65, 156, 115), 14, fill=accent, outline=BG, width=4)
    elif item_type == 2:  # Cross
        _line(draw, (128, 60), (128, 200), accent, 18)
        _line(draw, (80, 125), (176, 125), accent, 18)
        draw.ellipse((108, 42, 148, 82), fill=accent)
    elif item_type in (5,):  # Mace
        _line(draw, (128, 220), (128, 105), accent, 12)
        draw.ellipse((98, 55, 158, 115), fill=accent, outline=BG, width=5)
    elif item_type in (8, 9, 10):  # Leather / chain / plate armor
        _rounded(draw, (80, 90, 176, 205), 28, fill=accent, outline=BG, width=5)
        for y in range(120, 195, 22):
            _line(draw, (95, y), (161, y), BG, 4)
        if item_type == 9:
            for x in range(95, 170, 22):
                _line(draw, (x, 100), (x + 12, 190), CREAM, 3)
    elif item_type == 11:  # Shield
        # Heater shield with a thick rim, left highlight, inlay and emblem.
        outer = [(88, 105), (128, 70), (168, 105), (172, 148),
                 (150, 192), (128, 224), (106, 192), (84, 148)]
        _polygon(draw, outer, fill=BG)
        _polygon(draw, [(98, 108), (128, 82), (158, 108), (161, 145),
                       (142, 185), (128, 212), (114, 185), (95, 145)], fill=accent)
        _polygon(draw, [(104, 120), (128, 92), (143, 110), (142, 150),
                       (128, 190), (116, 185), (106, 150)], fill=_shade(accent, 1.25))
        inner = [(112, 128), (144, 128), (149, 158), (138, 190),
                 (128, 205), (118, 190), (107, 158)]
        _polygon(draw, inner, fill=CREAM, outline=BG, width=4)
        _polygon(draw, [(128, 145), (148, 168), (128, 195), (108, 168)],
                 fill=GOLD, outline=BG, width=3)
        _line(draw, (128, 140), (128, 200), BG, 4)
        _line(draw, (112, 168), (144, 168), BG, 4)
        for x, y in ((112, 125), (144, 125), (128, 185)):
            draw.ellipse((x - 4, y - 4, x + 4, y + 4), fill=BG)
    elif item_type in (12, 13):  # Cap / helmet
        _rounded(draw, (78, 100, 178, 200), 55, fill=accent, outline=BG, width=5)
        draw.polygon([(105, 105), (128, 70), (151, 105)], fill=accent)
        _line(draw, (128, 70), (128, 115), BG, 6)
    elif item_type in (14, 15):  # Gloves / gauntlets
        _rounded(draw, (88, 110, 170, 205), 28, fill=accent, outline=BG, width=5)
        draw.polygon([(118, 120), (155, 120), (155, 175), (118, 175)], fill=accent)
        _rounded(draw, (150, 135, 185, 180), 18, fill=accent, outline=BG, width=4)
    elif item_type == 16:  # Cloak
        _polygon(draw, [(128, 60), (190, 180), (165, 220), (91, 220), (66, 180)],
                 fill=accent, outline=BG, width=5)
        _line(draw, (128, 85), (128, 205), BG, 8)
    elif item_type == 17:  # Bracers
        _rounded(draw, (80, 145, 176, 195), 18, fill=accent, outline=BG, width=5)
        _rounded(draw, (100, 130, 156, 215), 18, fill=accent, outline=BG, width=5)
    elif item_type == 18:  # Sash
        _rounded(draw, (60, 145, 196, 185), 20, fill=accent, outline=BG, width=5)
        _line(draw, (95, 165), (161, 165), BG, 6)
    elif item_type == 19:  # Belt
        _rounded(draw, (70, 150, 186, 200), 12, fill=accent, outline=BG, width=5)
        draw.ellipse((116, 168, 140, 192), fill=CREAM)
    elif item_type == 20:  # Boots
        _polygon(draw, [(85, 120), (172, 120), (172, 210), (145, 210), (145, 170),
                       (110, 170), (110, 210), (85, 210)], fill=accent, outline=BG, width=5)
    elif item_type == 21:  # Ring
        draw.ellipse((92, 92, 164, 164), outline=accent, width=22)
        draw.ellipse((112, 112, 144, 144), fill=CREAM)
    elif item_type == 22:  # Amulet
        _polygon(draw, [(128, 70), (175, 145), (150, 210), (128, 230), (106, 210), (81, 145)],
                 fill=accent, outline=BG, width=5)
        draw.ellipse((112, 145, 144, 177), fill=CREAM)
    elif item_type == 23:  # Potion
        _rounded(draw, (110, 120, 146, 215), 18, fill=accent, outline=BG, width=5)
        draw.rectangle((120, 70, 136, 140), fill=accent)
        draw.rectangle((104, 60, 152, 90), fill=accent, outline=BG, width=4)
        draw.ellipse((120, 145, 146, 180), fill=CREAM)
    elif item_type == 24:  # Scroll
        _rounded(draw, (78, 95, 178, 200), 18, fill=SCROLL, outline=BG, width=5)
        _rounded(draw, (95, 110, 161, 185), 12, fill=(245, 235, 210), outline=BG, width=3)
        _line(draw, (128, 120), (128, 180), BG, 5)
    elif item_type == 25:  # Tome
        _rounded(draw, (78, 105, 178, 200), 14, fill=SCROLL, outline=BG, width=5)
        _rounded(draw, (92, 120, 164, 185), 8, fill=(245, 235, 210), outline=BG, width=3)
        _line(draw, (128, 125), (128, 180), BG, 6)
    elif item_type == 26:  # Dust
        _rounded(draw, (105, 120, 151, 215), 18, fill=accent, outline=BG, width=5)
        draw.ellipse((118, 145, 138, 175), fill=CREAM)
    elif item_type == 27:  # Crystal
        _polygon(draw, [(128, 65), (175, 145), (150, 210), (128, 225), (106, 210), (81, 145)],
                 fill=accent, outline=BG, width=5)
        _polygon(draw, [(128, 100), (155, 160), (135, 205), (128, 215), (121, 205), (101, 160)],
                 fill=CREAM)
    elif item_type == 28:  # Rod
        _line(draw, (128, 220), (128, 90), accent, 14)
        draw.ellipse((108, 55, 148, 95), fill=accent, outline=BG, width=5)
    elif item_type == 29:  # Stone
        _polygon(draw, [(128, 75), (180, 140), (160, 210), (96, 210), (76, 140)],
                 fill=accent, outline=BG, width=5)
    elif item_type == 30:  # Sphere
        draw.ellipse((82, 82, 174, 174), fill=accent, outline=BG, width=6)
        draw.ellipse((110, 110, 146, 146), fill=CREAM)
    elif item_type == 31:  # Cube
        _rounded(draw, (80, 90, 176, 186), 22, fill=accent, outline=BG, width=6)
        _line(draw, (80, 138), (176, 138), BG, 6)
    elif item_type == 32:  # Artifact
        draw.ellipse((92, 92, 164, 164), fill=accent, outline=BG, width=6)
        _polygon(draw, [(128, 55), (145, 115), (195, 128), (145, 141), (128, 201),
                       (111, 141), (61, 128), (111, 115)], fill=accent, outline=BG, width=4)
    else:  # Misc / guild crest
        _polygon(draw, [(128, 55), (160, 110), (210, 120), (170, 155), (185, 205),
                       (128, 180), (71, 205), (86, 155), (46, 120), (96, 110)],
                 fill=accent, outline=BG, width=5)


def _background(hue: int) -> tuple[int, int, int]:
    # Deterministic dark blue/gray per type, with a small color shift by item ID.
    base = [28, 34, 44, 40, 36, 48][hue % 6]
    return (base, base + 6, base + 16)


def generate_items() -> None:
    path = ROOT / "tools" / "itemconverter" / "data" / "MDATA3.csv"
    with path.open(newline="", encoding="utf-8", errors="replace") as fh:
        rows = list(csv.DictReader(fh))
    for row in rows:
        item_id = int(row["ID"])
        item_type = int(row["type"])
        hue = item_type % 7
        img = Image.new("RGB", (SIZE, SIZE), _background(item_type))
        draw = ImageDraw.Draw(img)
        draw.rectangle((12, 12, SIZE - 13, SIZE - 13), outline=BORDER, width=6)
        draw_icon(draw, item_type, hue)
        # A tiny colored corner mark makes same-type items feel distinct.
        mark = (GOLD, STEEL, LEATHER, CLOTH, GEM, POTION, SCROLL)[hue % 7]
        draw.rectangle((20, 214, 44, 214), fill=mark)
        # Match the simplified-monster reduced-palette look.
        img = img.quantize(colors=16, method=Image.Quantize.MEDIANCUT).convert("RGB")
        img.save(ITEM_DIR / f"ITEM{item_id}.jpg", "JPEG", quality=90, optimize=True)


def generate_monsters() -> None:
    MON_SIMPLE.mkdir(parents=True, exist_ok=True)
    for src in sorted(IMG.glob("MON*.jpg")):
        stem = src.stem
        suffix = stem[3:] if stem.startswith("MON") else stem
        if not suffix.isdigit():
            continue
        im = Image.open(src).convert("RGB")
        im = im.resize((SIZE, SIZE), Image.Resampling.LANCZOS)
        im = im.filter(ImageFilter.GaussianBlur(0.6))
        # Same reduced-detail look for every portrait.
        im = im.quantize(colors=16, method=Image.Quantize.MEDIANCUT).convert("RGB")
        im.save(MON_SIMPLE / f"{stem}.jpg", "JPEG", quality=90, optimize=True)


if __name__ == "__main__":
    generate_items()
    generate_monsters()
    print("generated 370 item portraits and simplified monster portraits")