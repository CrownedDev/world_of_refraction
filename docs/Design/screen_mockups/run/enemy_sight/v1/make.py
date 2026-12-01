"""Enemy tag v1 (code name: Kit Sight) (draft, 2026-12-01). Crown: the v1 card (run/drops/v1/2_enemy_kit_card.png) is too big for
something seen while roaming a trial. This is a small tag floating over the enemy, shown while the field skill is in
use: name, class, gear as small tiles, skills as small icons with one line of names. Replaces the big card of
UEnemyKitCardWidget (opened by TrialKitSight.cpp:207). Stand-in values. Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("drops1", os.path.join(HERE, "..", "..", "drops", "v1", "make.py"))
drops1 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(drops1)
from wor_ui import *  # noqa: E402,F401,F403

art, tile = drops1.art, drops1.tile
GEAR = [("Sword", "E", None), ("Shield", "F", None), ("Crystal", "F", ELEMENT["Fire"])]
SKILLS = [("Sword", None), ("Sword", None), ("Sword", None)]


def enemy_marker(d, x, y):
    """Stand-in for the enemy in the world: a dim figure and a ground ring."""
    d.ellipse((x - 46, y + 70, x + 46, y + 92), outline=CYAN, width=2)
    d.ellipse((x - 16, y - 40, x + 16, y - 8), fill=(40, 42, 52))
    d.rounded_rectangle((x - 26, y - 4, x + 26, y + 80), 12, fill=(40, 42, 52))


def kit_tag(d, x, y):
    """The tag: 300 x 128, its point on the enemy's head."""
    box = (x - 150, y - 140, x + 150, y - 12)
    cut(d, box, PANEL, CYAN, 8)
    d.polygon([(x - 9, y - 13), (x + 9, y - 13), (x, y - 2)], fill=CYAN)
    text(d, (box[0] + 14, box[1] + 10), "Wandering Duelist", 16, True)
    text(d, (box[2] - 14, box[1] + 12), "Generic", 13, True, DIM, anchor="ra")
    gx = box[0] + 14
    for kind, tier, col in GEAR:
        tile(d, (gx, box[1] + 38, gx + 40, box[1] + 78), kind, tier, 1, col)
        gx += 46
    d.line((gx + 4, box[1] + 40, gx + 4, box[1] + 76), fill=(52, 54, 62))
    sx = gx + 14
    for kind, col in SKILLS:
        cut(d, (sx, box[1] + 42, sx + 32, box[1] + 74), PLATE, STEEL, 4)
        art(d, (sx + 3, box[1] + 45, sx + 29, box[1] + 71), kind, col)
        sx += 38
    text(d, (box[0] + 14, box[1] + 92), "Lunge · Heavy Strike · Thrust", 13, fill=DIM)
    text(d, (box[2] - 14, box[1] + 92), "+1 with it", 13, True, CYAN, anchor="ra")


def screen():
    im, d = canvas("world")
    enemy_marker(d, 860, 400)
    kit_tag(d, 860, 352)
    footer(d, [("RB", "Next enemy"), ("B", "Close")])
    return im


if __name__ == "__main__":
    save(screen(), HERE, "1_enemy_tag.png")
    print("ok")
