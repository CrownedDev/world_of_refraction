"""Portal shop v1 (2026-12-01): the hub's portal shop (D-289, UPortalShopWidget) in the vendor screens' look
(hub/vendors/v2). Tabs Points | Gear (Q / E). Everything here lasts the next run only; paid in Gold
(ECurrencyType::Prisms, D-159). Points: one general point per hero (POINTS_PER_HERO), the player picks the pillar.
Gear: the starter list's weapons and rings (D-288). A buys after a Yes / No ask (No lit), as the code does.
Values are stand-ins. Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("vend2", os.path.join(HERE, "..", "..", "vendors", "v2", "make.py"))
v2 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(v2)
globals().update({k: v for k, v in vars(v2).items() if not k.startswith("__")})
OUT = HERE = os.path.dirname(os.path.abspath(__file__))

PILLARS = [("Mind", "M", (150, 130, 230), "Efficiency, Spell Damage, Crit Damage, Spell Speed"),
           ("Body", "B", (220, 120, 90), "Defence, Action Speed, Raw Damage, Reflex"),
           ("Spirit", "S", (110, 190, 170), "Resistance, Status Multiplier, Luck")]


def top(d, lit):
    vendor_top(d, "Portal Shop", "For the next run only  ·  buying for Garrick", ["Points", "Gear"], lit,
               [("Gold", "1,240", GOLD_C)])


def letter(d, box, ch, col, size):
    cut(d, box, BG, col, 6)
    text(d, ((box[0] + box[2]) / 2, (box[1] + box[3]) / 2), ch, size, True, col, anchor="mm")


def points_left(d, focus, bought=None):
    panel(d, (GX0, TOP, GX1, BOTTOM))
    text(d, (GX0 + 18, TOP + 14), "Pick the pillar", 17, True)
    text(d, (GX1 - 16, TOP + 16), ("1 of 1 bought" if bought is not None else "0 of 1 bought"), 13, True, DIM, anchor="ra")
    y = TOP + 50
    for i, (name, ch, col, _) in enumerate(PILLARS):
        f, own = i == focus, i == bought
        cut(d, (GX0 + 14, y, GX1 - 14, y + 58), TEAL if f else PLATE, CYAN if f else STEEL, 8)
        letter(d, (GX0 + 24, y + 9, GX0 + 64, y + 49), ch, col, 18)
        text(d, (GX0 + 78, y + 10), "+1 " + name, 17, True)
        text(d, (GX0 + 78, y + 34), "1 → 2 for the next run", 13, fill=TXT if f else DIM)
        if own:
            text(d, (GX1 - 28, y + 29), "Bought", 14, True, GOOD, anchor="rm")
        elif bought is not None:
            lock(d, GX1 - 36, y + 26)
        else:
            text(d, (GX1 - 28, y + 29), "150 G", 15, True, GOLD_C, anchor="rm")
        y += 66
    wrap(d, (GX0 + 18, y + 10), "Every run starts at 1 / 1 / 1. One point per hero; you pick where it goes.",
         GX1 - GX0 - 36, 14, DIM, gap=4)


def pillar_middle(d, i):
    name, ch, col, subs = PILLARS[i]
    panel(d, (DX0, TOP, DX1, BOTTOM))
    text(d, (DX0 + 20, TOP + 14), "+1 " + name, 22, True)
    text(d, (DX0 + 20, TOP + 44), "Pillar point  ·  next run only", 14, fill=DIM)
    letter(d, (DX0 + 20, TOP + 74, DX1 - 20, TOP + 234), ch, col, 64)
    y = TOP + 252
    text(d, (DX0 + 20, y), "Raises", 15, fill=DIM)
    wrap(d, (DX0 + 20, y + 24), subs, DX1 - DX0 - 40, 15, TXT, True, gap=5)
    d.line((DX0 + 20, y + 84, DX1 - 20, y + 84), fill=(52, 54, 62))
    wrap(d, (DX0 + 20, y + 98), "Placed at once; it is gone when the run ends.", DX1 - DX0 - 40, 15, DIM, gap=5)


def screen_points():
    im, d = canvas("world")
    top(d, 0)
    points_left(d, 1)
    pillar_middle(d, 1)
    details_right(d, "If you buy +1 Body", [("Body", "1", "2", True), ("Gold", "1,240", "1,090", None)], None, "", "")
    footer(d, [("A", "Buy"), ("R", "Buying for"), ("Q / E", "Tab"), ("B", "Back")])
    return im


def screen_points_bought():
    im, d = canvas("world")
    top(d, 0)
    points_left(d, 0, bought=1)
    pillar_middle(d, 0)
    details_right(d, "Garrick's point for this run is bought", [("Body", "1", "2", True)], None, "", "")
    text(d, (SX0 + 18, TOP + 120), "Only one point per hero.", 15, True, WARN)
    text(d, (SX0 + 18, TOP + 146), "R: buy for another hero.", 14, fill=DIM)
    footer(d, [("R", "Buying for"), ("Q / E", "Tab"), ("B", "Back")])
    return im


GEAR = [dict(kind="Sword", tier="E"), dict(kind="Axe", tier="E"), dict(kind="Bow", tier="E"),
        dict(kind="Shield", tier="E"), dict(kind="Adapter", tier="F"), dict(kind="Adapter", tier="F", col=ELEMENT["Water"]),
        dict(kind="Potion", tier="F", col=ELEMENT["Water"]), dict(kind="Potion", tier="F"), dict(kind="Crystal", tier="F", col=ELEMENT["Fire"]),
        dict(kind="Coat", tier="F"), dict(kind="Coat", tier="E")]


def screen_gear():
    im, d = canvas("world")
    top(d, 1)
    stock_left(d, "For the next run", "11 for sale", ["All", "Sword", "Adapter", "Potion", "Coat"], GEAR, 1, legend="can't buy (why: on the right)", cart=False)
    middle_details(d, "Hand Axe", "E", "Axe", None, "Axe  ·  one hand  ·  next run only",
                   [("Power", "40"), ("Scaling", "Body C"), ("Speed", "Normal"), ("Cells", "1")], [],
                   "Lent for one run: it joins Garrick's gear at the trial's start and leaves when the run ends.")
    details_right(d, "If you buy the Hand Axe", [("For the next run", "0", "1", True), ("Gold", "1,240", "1,140", None)],
                  None, "", "")
    footer(d, [("A", "Buy"), ("R", "Buying for"), ("Y", "Sort"), ("Q / E", "Tab"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_points(), OUT, "1_points.png")
    save(screen_points_bought(), OUT, "1b_points_bought.png")
    save(screen_gear(), OUT, "2_gear.png")
    print("ok")
