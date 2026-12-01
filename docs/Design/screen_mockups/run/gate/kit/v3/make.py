"""The Gate's Starting kit, v3 (Crown, 2026-12-01): v1's layout, the left list renamed "Kit equipment".
The left list holds the gear only (weapon, items; no Skill 1 / Skill 2 rows): the weapon row shows its picked skills
underneath. With a weapon row lit, the middle shows the weapon grid; Y flips it to that weapon's skills: the weapon
at the top, its skills below, picked in a numbered order (1, 2). A later Void Market upgrade may allow two weapons:
then Y on the skills view switches weapon. B on the skills view returns to the weapon grid (Crown). Names are stand-ins. Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("lv4", os.path.join(HERE, "..", "..", "..", "..", "menus", "loadout", "v4", "make.py"))
lv4 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(lv4)
from wor_ui import *  # noqa: E402,F401,F403

art, tile, empty_tile, check_corner, lock = lv4.art, lv4.tile, lv4.empty_tile, lv4.check_corner, lv4.lock

TOP, BOTTOM = 134, 660
LX0, LX1 = 48, 448      # left: Kit equipment
MX0, MX1 = 466, 878     # middle: weapons, or the lit weapon's skills (Y)
RX0, RX1 = 896, 1232    # right: details of the focused tile
MEMBERS = ["You", "Broken Darkness Lord", "Water Lord"]
SW, AX, BW = "Sword", "Axe", "Bow"
WATER, FIRE, EARTH = ELEMENT["Water"], ELEMENT["Fire"], ELEMENT["Earth"]


def top(d, member, saved=True):
    x = tabs(d, 48, 30, MEMBERS, member, lead="Q")
    text(d, (x + 4, 37), "E", 16, True, CYAN)
    d.text((48, 84), "Starting kit", font=T(30), fill=TXT)
    text(d, (RX1, 50), "Saved" if saved else "Not set", 18, True, GOOD if saved else WARN, anchor="ra")
    text(d, (RX1, 76), "Every trial starts with this." if saved else "Trials start on the class kit.", 15, fill=DIM, anchor="ra")


def number_badge(d, box, n):
    x1, y0 = box[2], box[1]
    cut(d, (x1 - 24, y0 + 2, x1 - 2, y0 + 24), TEAL, CYAN, 4)
    text(d, (x1 - 13, y0 + 13), str(n), 14, True, anchor="mm")


def kit_equipment(d, cls, rows, lit):
    """rows: (slot, name, kind, col, extra, skills). A weapon row lists its picked skills under it, numbered."""
    panel(d, (LX0, TOP, LX1, BOTTOM))
    text(d, (LX0 + 18, TOP + 14), "Kit equipment", 17, True)
    text(d, (LX1 - 16, TOP + 16), cls, 14, True, DIM, anchor="ra")
    y = TOP + 50
    for i, (slot, name, kind, col, extra, skills) in enumerate(rows):
        f = i == lit
        h = 56 + (22 * len(skills) + 6 if skills else 0)
        cut(d, (LX0 + 16, y, LX1 - 16, y + h), TEAL if f else PLATE, CYAN if f else STEEL, 8)
        ib = (LX0 + 24, y + 6, LX0 + 68, y + 50)
        if kind:
            cut(d, ib, BG, STEEL, 5)
            art(d, (ib[0] + 5, ib[1] + 5, ib[2] - 5, ib[3] - 5), kind, col)
        else:
            cut(d, ib, BG, OFF, 5)
            text(d, ((ib[0] + ib[2]) / 2, (ib[1] + ib[3]) / 2), "+", 22, True, OFF, anchor="mm")
        text(d, (LX0 + 82, y + 8), slot, 13, fill=TXT if f else DIM)
        text(d, (LX0 + 82, y + 26), name, 18, True, TXT if kind else OFF)
        if extra:
            text(d, (LX1 - 30, y + 28), extra, 16, True, TXT if f else DIM, anchor="rm")
        sy = y + 56
        for n, s in enumerate(skills or [], 1):
            cut(d, (LX0 + 82, sy, LX0 + 100, sy + 18), BG if not s else (TEAL if not f else PLATE), OFF if not s else CYAN, 3)
            text(d, (LX0 + 91, sy + 9), str(n), 12, True, OFF if not s else TXT, anchor="mm")
            text(d, (LX0 + 110, sy + 9), s or "empty", 15, s is not None, (TXT if f else DIM) if s else OFF, anchor="lm")
            sy += 22
        y += h + 8


def grid_tiles(d, x, y, items, focus_i, cols=5, rows=3, cell=66, gap=10):
    for i in range(cols * rows):
        r, c = divmod(i, cols)
        b = (x + c * (cell + gap), y + r * (cell + gap), x + c * (cell + gap) + cell, y + r * (cell + gap) + cell)
        if i >= len(items):
            empty_tile(d, b)
            continue
        it = items[i]
        tile(d, b, it["kind"], it.get("tier"), it.get("count", 1), it.get("col"), it.get("worn", False),
             it.get("locked", False), i == focus_i)
        if it.get("n"):
            number_badge(d, b, it["n"])


def middle_weapons(d, items, focus_i, y_hint="Skills"):
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "Weapons", 17, True)
    text(d, (MX1 - 16, TOP + 16), "%d in the starter list" % len(items), 13, True, DIM, anchor="ra")
    grid_tiles(d, MX0 + 22, TOP + 52, items, focus_i, rows=4)
    legend(d, "Y: this weapon's skills.")


def middle_skills(d, weapons, lit_w, kind, skills, focus_i, slots):
    """The lit weapon at the top (Y switches weapon when there are two), its skills below, numbered as picked."""
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "Skills", 17, True)
    picked = sum(1 for s in skills if s.get("n"))
    text(d, (MX1 - 16, TOP + 16), "%d / %d picked" % (picked, slots), 13, True, DIM, anchor="ra")
    # the weapon strip: one plate per weapon in the kit; the lit one is the weapon these skills are for
    x = MX0 + 18
    for i, (wname, wkind) in enumerate(weapons):
        lit = i == lit_w
        w = 170
        cut(d, (x, TOP + 46, x + w, TOP + 100), TEAL if lit else PLATE, CYAN if lit else STEEL, 8)
        cut(d, (x + 6, TOP + 51, x + 50, TOP + 95), BG, STEEL, 5)
        art(d, (x + 11, TOP + 56, x + 45, TOP + 90), wkind)
        text(d, (x + 56, TOP + 73), wname, 14, True, TXT if lit else DIM, anchor="lm")
        x += w + 10
    if len(weapons) > 1:
        glyph(d, x + 14, TOP + 73, "Y", 12)
    grid_tiles(d, MX0 + 22, TOP + 118, skills, focus_i, rows=3)
    legend(d, "Pick in the order you want them; A on a numbered one takes it out.")


def legend(d, note):
    wrap(d, (MX0 + 18, BOTTOM - 72), note, MX1 - MX0 - 36, 14, DIM, gap=4)
    ly = BOTTOM - 18
    check_corner(d, MX0 + 18, ly - 9, 14)
    text(d, (MX0 + 38, ly), "in the kit", 13, fill=OFF, anchor="lm")
    lock(d, MX0 + 128, ly - 3)
    text(d, (MX0 + 140, ly), "already in another row", 13, fill=OFF, anchor="lm")


def details(d, name, tier, type_line, kind, col, stats, blurb, note=None, note_col=CYAN):
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)
    text(d, (RX0 + 18, TOP + 14), name, 21, True)
    if tier:
        tier_badge(d, RX0 + 34 + d.textlength(name, font=F(21, True)), TOP + 26, tier, 11)
    text(d, (RX0 + 18, TOP + 44), type_line, 14, fill=DIM)
    pic = (RX0 + 18, TOP + 70, RX1 - 18, TOP + 200)
    cut(d, pic, BG, STEEL, 10)
    cx = (pic[0] + pic[2]) / 2
    art(d, (cx - 58, pic[1] + 6, cx + 58, pic[3] - 6), kind, col)
    y = TOP + 218
    for label, value in stats:
        text(d, (RX0 + 18, y), label, 15, fill=DIM)
        text(d, (RX1 - 18, y), value, 15, True, anchor="ra")
        y += 26
    y += 6
    d.line((RX0 + 18, y, RX1 - 18, y), fill=(52, 54, 62))
    y = wrap(d, (RX0 + 18, y + 10), blurb, RX1 - RX0 - 36, 15, DIM, gap=5)
    if note:
        wrap(d, (RX0 + 18, y + 6), note, RX1 - RX0 - 36, 15, note_col, gap=4, bold=True)


def rows_one(skills=("Quick Strike", "Heavy Attack")):
    return [("Weapon", "Arming Sword", SW, None, None, list(skills)),
            ("Item 1", "Healing Draught", "Potion", WATER, "x2", None),
            ("Item 2", "Add item", None, None, None, None)]


WEAPONS = [dict(kind=SW, tier="F", worn=True), dict(kind=AX, tier="F"), dict(kind=BW, tier="F"), dict(kind="Shield", tier="F")]
SWORD_SKILLS = lambda a, b: [dict(kind=SW, tier="F", n=a), dict(kind=SW, tier="F", n=b), dict(kind=SW, tier="E"), dict(kind=SW, tier="E")]


# ---- 1: Weapon row lit, the weapon grid.
def screen_weapon():
    im, d = canvas()
    top(d, 0)
    kit_equipment(d, "Generic", rows_one(), 0)
    middle_weapons(d, WEAPONS, 0)
    details(d, "Arming Sword", "F", "Sword · one hand", SW, None,
            [("Power", "24"), ("Scaling", "Body D"), ("Speed", "Normal"), ("Skill slots", "2")],
            "A plain soldier's blade. A new weapon keeps only the skills it can use.")
    footer(d, [("Q / E", "Member"), ("↑↓", "Row"), ("A", "Pick"), ("Y", "Skills"), ("B", "Back")])
    return im


# ---- 2: Y flipped the middle to the sword's skills: the weapon on top, skills below; one picked, A adds as 2.
def screen_skills():
    im, d = canvas()
    top(d, 0)
    kit_equipment(d, "Generic", rows_one(("Quick Strike", None)), 0)
    middle_skills(d, [("Arming Sword", SW)], 0, SW, SWORD_SKILLS(1, None), 1, 2)
    details(d, "Heavy Attack", "F", "Sword skill · one target", SW, None,
            [("EP", "14"), ("Power", "55"), ("Targets", "One"), ("Hits", "1")],
            "A slow, two-handed blow.", note="A: put in as 2")
    footer(d, [("Q / E", "Member"), ("A", "Pick"), ("B", "Weapons")])
    return im


# ---- 3: two weapons (a possible Void Market upgrade): Y switches which weapon's skills are shown.
def screen_two_weapons():
    im, d = canvas()
    top(d, 0)
    rows = [("Weapon 1", "Arming Sword", SW, None, None, ["Quick Strike", "Heavy Attack"]),
            ("Weapon 2", "Hand Axe", AX, None, None, ["Cleave", None]),
            ("Item 1", "Healing Draught", "Potion", WATER, "x2", None)]
    kit_equipment(d, "Generic", rows, 1)
    axe = [dict(kind=AX, tier="F", n=1), dict(kind=AX, tier="F"), dict(kind=AX, tier="E")]
    middle_skills(d, [("Arming Sword", SW), ("Hand Axe", AX)], 1, AX, axe, 1, 2)
    details(d, "Split", "F", "Axe skill · one target", AX, None,
            [("EP", "12"), ("Power", "48"), ("Targets", "One"), ("Hits", "1")],
            "Brings the axe straight down.", note="A: put in as 2")
    footer(d, [("Q / E", "Member"), ("A", "Pick"), ("Y", "Next weapon"), ("B", "Weapons")])
    return im


# ---- 4: the Add item row lit: starter items no other row holds, then None.
def screen_item():
    im, d = canvas()
    top(d, 0)
    kit_equipment(d, "Generic", rows_one(), 2)
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "Items", 17, True)
    text(d, (MX1 - 16, TOP + 16), "Starter items · 3", 13, True, DIM, anchor="ra")
    grid_tiles(d, MX0 + 22, TOP + 52, [dict(kind="Potion", col=WATER, locked=True), dict(kind="Potion", col=FIRE),
                                       dict(kind="Potion", col=EARTH)], 1, rows=4)
    legend(d, "Each comes as 2. A on the one in this row takes it out.")
    details(d, "Ember Tonic", None, "Item · x2 in the kit", "Potion", FIRE,
            [("Effect", "Fire Amp +2"), ("Lasts", "3 turns")], "Warms the blood before a fight.", note="A: put in")
    footer(d, [("Q / E", "Member"), ("↑↓", "Row"), ("A", "Pick"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_weapon(), HERE, "1_weapon.png")
    save(screen_skills(), HERE, "2_skills.png")
    save(screen_two_weapons(), HERE, "3_two_weapons.png")
    save(screen_item(), HERE, "4_add_item.png")
    print("ok")
