"""After-fight drop screens v1 (2026-12-01). The duplicate-drop choice (UDuplicateDropWidget, D-225, Q-565) is dropped
(Crown): every drop goes to the inventory; the player equips or converts it there. Left: the enemy kit card (UEnemyKitCardWidget, D-225, D-187), drawn as small cards over the dimmed world, in the loadout /
vendor look (cut-corner panels, violet focus, tiles from menus/loadout/v4). Values are stand-ins. Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("lv4", os.path.join(HERE, "..", "..", "..", "menus", "loadout", "v4", "make.py"))
lv4 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(lv4)
from wor_ui import *  # noqa: E402,F401,F403

art, tile = lv4.art, lv4.tile
CX0, CX1 = 300, 980


def piece_card(d, box, head, name, tier, kind, col, lines, lit=False):
    cut(d, box, PLATE if not lit else (44, 36, 66), CYAN if lit else STEEL, 10)
    x0, y0, x1, y1 = box
    text(d, ((x0 + x1) / 2, y0 + 16), head, 13, True, DIM, anchor="mt")
    tile(d, ((x0 + x1) / 2 - 40, y0 + 42, (x0 + x1) / 2 + 40, y0 + 122), kind, tier, 1, col)
    text(d, ((x0 + x1) / 2, y0 + 136), name, 17, True, anchor="mt")
    y = y0 + 166
    for k, v in lines:
        text(d, (x0 + 22, y), k, 14, fill=DIM)
        text(d, (x1 - 22, y), v, 14, True, anchor="ra")
        y += 22


def screen_duplicate():
    im, d = canvas("world")
    box = (CX0, 92, CX1, 640)
    cut(d, box, PANEL, CYAN, 14)
    text(d, ((CX0 + CX1) / 2, 116), "You already have this", 24, True, anchor="mt")
    text(d, ((CX0 + CX1) / 2, 150), "Arming Sword dropped at D. Yours is E.", 15, fill=DIM, anchor="mt")
    piece_card(d, (CX0 + 40, 184, 620, 418), "Yours", "Arming Sword", "E", "Sword", None,
               [("Power", "28"), ("Skill slots", "2")])
    piece_card(d, (660, 184, CX1 - 40, 418), "This one", "Arming Sword", "D", "Sword", None,
               [("Power", "28 → 34"), ("Skill slots", "2 → 3")], lit=True)
    y = 436
    for i, (label, right) in enumerate((("Replace yours", "swap it in"),
                                         ("Add it", "keep both"),
                                         ("Convert", "+40 Essence"))):
        f = i == 0
        cut(d, (CX0 + 40, y, CX1 - 40, y + 44), TEAL if f else PLATE, CYAN if f else STEEL, 8)
        text(d, (CX0 + 60, y + 22), label, 17, True, anchor="lm")
        text(d, (CX1 - 60, y + 22), right, 14, fill=TXT if f else DIM, anchor="rm")
        y += 52
    footer(d, [("↑↓", "Choose"), ("A", "Pick"), ("B", "Keep both")])
    return im


def screen_kit_card():
    im, d = canvas("world")
    box = (CX0, 92, CX1, 476)
    cut(d, box, PANEL, CYAN, 14)
    text(d, (CX0 + 32, 116), "Wandering Duelist", 24, True)
    text(d, (CX0 + 32, 150), "Generic  ·  Mind 1  ·  Body 1  ·  Spirit 1", 15, fill=DIM)
    text(d, (CX0 + 32, 196), "Carries", 15, True, DIM)
    x = CX0 + 32
    for name, kind, tier, col, sub in (("Arming Sword", "Sword", "E", None, "2 slots"),
                                        ("Round Shield", "Shield", "F", None, "1 slot"),
                                        ("Garnet", "Crystal", "F", ELEMENT["Fire"], "Fire")):
        tile(d, (x, 222, x + 72, 294), kind, tier, 1, col)
        text(d, (x + 36, 302), name, 14, True, anchor="mt")
        text(d, (x + 36, 322), sub, 13, fill=DIM, anchor="mt")
        x += 140
    text(d, (CX0 + 32, 372), "Skills", 15, True, DIM)
    x = CX0 + 32
    for sname, kind, col in (("Lunge", "Sword", None), ("Heavy Strike", "Sword", None), ("Thrust", "Sword", None)):
        w = d.textlength(sname, font=F(15, True)) + 54
        cut(d, (x, 398, x + w, 438), PLATE, STEEL, 6)
        art(d, (x + 6, 402, x + 38, 434), kind, col)
        text(d, (x + 44, 418), sname, 15, True, anchor="lm")
        x += w + 10
    footer(d, [("B", "Close")])
    return im


if __name__ == "__main__":
    save(screen_kit_card(), HERE, "2_enemy_kit_card.png")
    print("ok")
