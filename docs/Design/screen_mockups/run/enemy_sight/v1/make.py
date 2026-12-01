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
scroll_bar = drops1.lv4.scroll_bar

art, tile = drops1.art, drops1.tile
GEAR = [("Sword", "E", None), ("Shield", "F", None), ("Crystal", "F", ELEMENT["Fire"])]
SKILLS = [("Sword", None), ("Sword", None), ("Sword", None)]


def enemy_marker(d, x, y):
    """Stand-in for the enemy in the world: a dim figure and a ground ring."""
    d.ellipse((x - 46, y + 70, x + 46, y + 92), outline=CYAN, width=2)
    d.ellipse((x - 16, y - 40, x + 16, y - 8), fill=(40, 42, 52))
    d.rounded_rectangle((x - 26, y - 4, x + 26, y + 80), 12, fill=(40, 42, 52))


GAINS = [("Arming Sword", "Sword", "E", None, "Weapon  ·  Sword  ·  Power 28"), ("Round Shield", "Shield", "F", None, "Off hand  ·  Shield  ·  Guard 12"),
         ("Garnet", "Crystal", "F", ELEMENT["Fire"], "Crystal  ·  Fire"), ("Lunge", "Sword", "E", None, "Skill  ·  Sword  ·  18 EP"),
         ("Heavy Strike", "Sword", "E", None, "Skill  ·  Sword  ·  24 EP")]


def kit_tag(d, x, y, lit=0):
    """Appraise tag: one row of everything the targeted enemy has; the D-pad (left / right) moves the lit one, whose
    name and line show underneath. The stick still moves the player."""
    box = (x - 170, y - 172, x + 170, y - 12)
    cut(d, box, PANEL, CYAN, 8)
    d.polygon([(x - 9, y - 13), (x + 9, y - 13), (x, y - 2)], fill=CYAN)
    text(d, (box[0] + 14, box[1] + 10), "Wandering Duelist", 16, True)
    text(d, (box[2] - 14, box[1] + 12), "Generic", 13, True, DIM, anchor="ra")
    text(d, (box[0] + 14, box[1] + 34), "Mind 2  ·  Body 3  ·  Spirit 1", 13, fill=TXT)
    gx = box[0] + 14
    for i, (name, kind, tier, col, _) in enumerate(GAINS):
        tile(d, (gx, box[1] + 60, gx + 52, box[1] + 112), kind, tier, 1, col, False, False, i == lit)
        gx += 62
    name, _, _, _, sub = GAINS[lit]
    text(d, (box[0] + 14, box[1] + 122), name, 14, True)
    text(d, (box[0] + 14, box[1] + 141), sub, 12, fill=DIM)
    text(d, (box[2] - 14, box[1] + 141), "%d / %d" % (lit + 1, len(GAINS)), 12, True, DIM, anchor="ra")


def screen():
    im, d = canvas("world")
    enemy_marker(d, 860, 400)
    kit_tag(d, 860, 352)
    footer(d, [("D-pad ◀ ▶", "Look through"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen(), HERE, "1_enemy_tag.png")
    print("ok")
