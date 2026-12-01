"""Void Market v1 (2026-12-01): the hub's upgrade shop (UVoidMarketWidget, DA_VoidMarket) in the vendor screens' look
(hub/vendors/v2). Upgrades are bought once with Gold (ECurrencyType::Prisms, D-159) and kept for good. Groups:
Starting kit (unlocks, cells, item slots and caps: Crown 2026-12-01) and Earnings (fight gold, run payout).
Bought: ticked; needs another first: locked. A buys after a Yes / No ask (No lit), as the code does. Stand-in values.
Run: python make.py"""
import importlib.util
import os

_HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("vend2", os.path.join(_HERE, "..", "..", "vendors", "v2", "make.py"))
v2 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(v2)
globals().update({k: v for k, v in vars(v2).items() if not k.startswith("__")})
OUT = HERE = _HERE

LIGHT = ELEMENT["Lightning"] if "Lightning" in ELEMENT else CYAN
UPGRADES = [dict(kind="Axe", worn=True),              # Unlock Hand Axe (Generic)
            dict(kind="Adapter", col=LIGHT),          # Storm Band (Resonator)
            dict(kind="Crystal", col=ELEMENT["Water"]),  # more starter spells (Refractor)
            dict(kind="Key", worn=True),              # +1 starting cell (Crown, 2026-12-01)
            dict(kind="Sword"),                       # starter weapons one tier up
            dict(kind="Potion", col=ELEMENT["Water"]),  # +1 starting item slot (Crown, 2026-12-01)
            dict(kind="Potion"),                      # higher item stack caps (Crown, 2026-12-01)
            dict(kind="Stone", col=GOLD_C),           # Spoils I
            dict(kind="Stone", col=GOLD_C, locked=True),  # Spoils II (needs Spoils I)
            dict(kind="Evolution", col=GOLD_C)]       # run-end payout


def chips(d, x, y, labels, lit):
    for i, lab in enumerate(labels):
        w = d.textlength(lab, font=F(13, True)) + 22
        cut(d, (x, y, x + w, y + 30), TEAL if i == lit else PLATE, CYAN if i == lit else STEEL, 5)
        text(d, (x + w / 2, y + 15), lab, 13, True, anchor="mm")
        x += w + 8


def upgrades_left(d, focus):
    panel(d, (GX0, TOP, GX1, BOTTOM))
    text(d, (GX0 + 18, TOP + 14), "Upgrades", 17, True)
    text(d, (GX1 - 16, TOP + 16), "2 of 10 bought", 13, True, DIM, anchor="ra")
    chips(d, GX0 + 18, TOP + 46, ["All", "Starting kit", "Earnings"], 0)
    cell, gap, cols = 62, 10, 5
    ty, tx = TOP + 92, GX0 + 20
    for i in range(cols * 6):
        r, c = divmod(i, cols)
        b = (tx + c * (cell + gap), ty + r * (cell + gap), tx + c * (cell + gap) + cell, ty + r * (cell + gap) + cell)
        if b[3] > BOTTOM - 34:
            break
        if i >= len(UPGRADES):
            empty_tile(d, b)
            continue
        it = UPGRADES[i]
        tile(d, b, it["kind"], None, 1, it.get("col"), it.get("worn", False), it.get("locked", False), i == focus)
    ly, lx = BOTTOM - 18, GX0 + 18
    check_corner(d, lx, ly - 9, 14)
    text(d, (lx + 20, ly), "bought", 13, fill=OFF, anchor="lm")
    lock(d, lx + 84, ly - 3)
    text(d, (lx + 96, ly), "needs another first", 13, fill=OFF, anchor="lm")


def top(d):
    d.text((48, 28), "Void Market", font=T(30), fill=TXT)
    text(d, (48, 66), "Bought once, kept for good", 15, fill=DIM)
    chip(d, 880, 34, "Gold", "1,240", GOLD_C)


def screen_buy():
    im, d = canvas("world")
    top(d)
    upgrades_left(d, 1)
    middle_details(d, "Storm Band", None, "Adapter", LIGHT, "Starting kit  ·  Resonator  ·  unlock",
                   [("Adds", "Storm Band to the Gate's list"), ("Spells", "Spark, Chain Arc"), ("Cells", "1")], [],
                   "A ring that hums before a storm. Once bought, any Resonator can start with it.")
    details_right(d, "If you buy the Storm Band", [("Gold", "1,240", "1,140", None), ("Resonator starter rings", "2", "3", True)],
                  None, "", "")
    footer(d, [("A", "Buy"), ("LB / RB", "Group"), ("B", "Back")])
    return im


def screen_locked():
    im, d = canvas("world")
    top(d)
    upgrades_left(d, 8)
    middle_details(d, "Spoils II", None, "Stone", GOLD_C, "Earnings  ·  rank 2",
                   [("Gold from fights", "+10% more"), ("Needs", "Spoils I")], [],
                   "More from every won fight. Buy Spoils I first.")
    details_right(d, "Can't buy yet", [("Gold from fights", "+10%", "+20%", True)], None, "", "")
    text(d, (SX0 + 18, TOP + 120), "Needs Spoils I first.", 15, True, WARN)
    footer(d, [("LB / RB", "Group"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_buy(), OUT, "1_buy.png")
    save(screen_locked(), OUT, "1b_needs_first.png")
    print("ok")
