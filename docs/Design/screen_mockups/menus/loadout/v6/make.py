"""Loadout v6 (Crown, 2026-12-01): the Loadout handled like the approved Gate Starting kit (run/gate/kit/v5).
Overview: entries on the left (cells on the Gear line), the lit entry's pieces and skill slots in the middle, the
entry's numbers on the right; A selects. Inside an entry: the middle holds choices (LB / RB cycle Main hand, Off hand,
the augment sockets; Y flips to skill slots 1, 2, 3..., empty ones dim), the right the details of what the cursor is
on; B back to the overview. The Skills page tab is gone (skills live inside the entry). Builds on kit v5's helpers.
Names and values are stand-ins (from loadout v2). Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location(
    "k5", os.path.join(HERE, "..", "..", "..", "run", "gate", "kit", "v5", "make.py"))
k5 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(k5)
from wor_ui import *  # noqa: E402,F401,F403

kv4 = k5.kv4
art, entry, gear_head, add_gear, mini_row, mid_tabs, details = (k5.art, k5.entry, k5.gear_head, k5.add_gear,
                                                                k5.mini_row, k5.mid_tabs, k5.details)
LX0, LX1, MX0, MX1, RX0, RX1, TOP, BOTTOM = k5.LX0, k5.LX1, k5.MX0, k5.MX1, k5.RX0, k5.RX1, k5.TOP, k5.BOTTOM
SW, FIRE, EARTH = k5.SW, k5.FIRE, k5.EARTH
SET = "Ashen Blade + Cinder Edge"


def header(d):
    x = tabs(d, 48, 30, ["Sera", "Garrick", "Bram"], 1, lead="LT")
    text(d, (x + 4, 37), "RT", 16, True, CYAN)
    x = tabs(d, 48, 78, ["Equipment", "Apparel"], 0, lead="LB")
    w = int(d.textlength("Cosmetics", font=F(18, True))) + 28
    cut(d, (x, 78, x + w, 112), BG, OFF, 8)
    text(d, (x + 14, 85), "Cosmetics", 18, True, OFF)
    text(d, (x + w + 6, 82), "later", 11, fill=OFF)
    text(d, (x + w + 44, 85), "RB", 16, True, CYAN)
    text(d, (RX1, 36), "Bruiser  ·  2 of 5", 20, True, anchor="ra")


def left(d):
    y = gear_head(d, TOP, 4)
    y = entry(d, y, "Ironheart", "Evolution", None, sub="Garrick's evolution")
    y = entry(d, y, SET, SW, FIRE, sub="Dual blade · Fire · active", focus=True, count="Skills 4/9")
    y = entry(d, y, "Quarry Maul", "Greataxe", None, sub="Hammer · not active", count="Skills 2/4")
    y = add_gear(d, y)
    y = k5.section(d, y + 6, "Items", "3 of 10")  # the pouch's fight-item slots (InventoryConstants::ITEM_SLOTS_START)
    y = entry(d, y, "Healing Draught", "Potion", k5.WATER, sub="x3", sockets=0)
    y = entry(d, y, "Ember Shard", "Crystal", FIRE, sub="Crystal · x2", sockets=0)
    y = entry(d, y, "Smoke Flask", "Potion", None, sub="x1", sockets=0)
    cut(d, (LX0, y, LX1, y + 36), BG, OFF, 8)
    text(d, (LX0 + 16, y + 18), "+  Add item", 15, True, DIM, anchor="lm")


def middle(d, right, labels, lit, filled, items, focus_i, note):
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), SET, 17, True)
    text(d, (MX1 - 16, TOP + 16), right, 13, True, DIM, anchor="ra")
    mid_tabs(d, labels, lit, filled)
    kv4.grid_tiles(d, MX0 + 22, TOP + 96, items, focus_i, rows=4)
    wrap(d, (MX0 + 18, BOTTOM - 40), note, MX1 - MX0 - 36, 14, DIM, gap=4)


# ---- 1: overview (the page opens here; B from inside comes back here).
def screen_overview():
    im, d = canvas()
    header(d)
    left(d)
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "In this set", 17, True)
    x0, x1, y = MX0 + 18, MX1 - 18, TOP + 46
    for lead, name, kind, col in (("Main hand", "Ashen Blade", SW, None), ("Off hand", "Cinder Edge", SW, None),
                                  ("Augment", "Garnet", "Crystal", FIRE)):
        y = mini_row(d, x0, x1, y, lead, name, kind, col)
    y = mini_row(d, x0, x1, y, "+", "Augment socket empty", empty=True)
    text(d, (x0, y + 8), "Skills", 15, True, DIM)
    text(d, (x1, y + 10), "4 / 9", 13, True, DIM, anchor="ra")
    y += 32
    for n, (sname, src, ep) in enumerate((("Slash", "Sword", "0 EP"), ("Quick Cut", "Sword", "0 EP"),
                                         ("Twin Rend", "Dual blade", "5 EP"), ("Flame Arc", "Fire", "6 EP")), 1):
        y = mini_row(d, x0, x1, y, str(n), sname + "   " + src, right=ep)
    mini_row(d, x0, x1, y, "5", "Skill slots 5 – 9 empty", empty=True)
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)
    text(d, (RX0 + 18, TOP + 14), SET, 17, True)
    text(d, (RX0 + 18, TOP + 40), "Dual blade · Fire · active", 14, fill=DIM)
    y = TOP + 76
    for k, v in (("Power", "44"), ("Scaling", "Body B"), ("Speed", "Fast"), ("Element", "Fire"), ("Cells", "2"),
                 ("Skills", "4 of 9")):
        text(d, (RX0 + 18, y), k, 15, fill=DIM)
        text(d, (RX1 - 18, y), v, 15, True, anchor="ra")
        y += 28
    d.line((RX0 + 18, y + 4, RX1 - 18, y + 4), fill=(52, 54, 62))
    wrap(d, (RX0 + 18, y + 16), "A: select it to change its pieces and skills.", RX1 - RX0 - 36, 14, DIM, gap=4)
    footer(d, [("LT / RT", "Member"), ("LB / RB", "Page"), ("↑↓", "Entry"), ("A", "Select"), ("L3", "Set active"),
               ("Y", "Options")])
    return im


OWNED = [dict(kind=SW, tier="C", worn=True), dict(kind=SW, tier="E"), dict(kind=SW, tier="F", count=2),
         dict(kind="Axe", tier="E"), dict(kind="Shield", tier="F"), dict(kind="Shield", tier="E"),
         dict(kind="Greatsword", tier="E", locked=True), dict(kind="Greataxe", tier="F", locked=True),
         dict(kind="Bow", tier="F", locked=True)]


# ---- 2: inside the entry, gear view: LB / RB cycle the slots; the grid holds the owned pieces (worn ticked, what
#         can't go here locked); the right shows the piece under the cursor and what it would change.
def screen_gear():
    im, d = canvas()
    header(d)
    left(d)
    middle(d, "2 cells", ["Main hand", "Off hand", "Augment", "Augment"], 0, [True, True, True, False], OWNED, 1,
           "A equips. Locked: can't go in this slot (why: on the right).")
    details(d, "Iron Sabre", "E", "Main hand · Sword · one hand", SW, None,
            [("Power", "38"), ("Attack power", "52 → 47"), ("Skill slots", "9 → 8"), ("Speed", "Fast")],
            "A plain blade. Changing a piece keeps only the skills the entry can still use.")
    footer(d, [("LB / RB", "Slot"), ("←→↑↓", "Piece"), ("A", "Equip"), ("Y", "Skills"), ("B", "Back")])
    return im


SKILLS = [dict(kind=SW, tier="F", n=1), dict(kind=SW, tier="F", n=2), dict(kind=SW, tier="E", n=3),
          dict(kind=SW, tier="E"), dict(kind=SW, tier="D"), dict(kind="Crystal", col=FIRE, tier="C", n=4),
          dict(kind="Crystal", col=FIRE, tier="F"), dict(kind="Crystal", col=FIRE, tier="E")]


# ---- 3: inside the entry, skills view (Y): LB / RB cycle Skill 1 ... 9 (empty dim); the grid holds every skill the
#         whole entry gives, numbered by the slot it sits in; the right shows the skill under the cursor.
def screen_skills():
    im, d = canvas()
    header(d)
    left(d)
    middle(d, "4 / 9 skills", [str(i) for i in range(1, 10)], 4, [True] * 4 + [False] * 5, SKILLS, 6,
           "Skill 5 is empty. A puts the skill here; on a numbered one, A swaps it in.")
    details(d, "Ember Lash", "F", "Fire skill · from Garnet", "Crystal", FIRE,
            [("EP", "7"), ("Power", "90%"), ("Targets", "One foe"), ("Buildup", "Burn 15")],
            "A whip of flame that clings.", note="A: put in as Skill 5")
    footer(d, [("LB / RB", "Skill slot"), ("←→↑↓", "Skill"), ("A", "Put in"), ("Y", "Gear"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_overview(), HERE, "1_overview.png")
    save(screen_gear(), HERE, "2_gear.png")
    save(screen_skills(), HERE, "3_skills.png")
    print("ok")
