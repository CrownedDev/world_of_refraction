"""Portal shop v1 (Crown, 2026-12-01): a vendor at the trial's entrance rest spot (a row on the rest menu, like the
Blacksmith), in the vendor screens' look (hub/vendors/v2). Sells gear, adapters, items and apparel for this run, paid in
the trial's money, Prisms (ECurrencyType::Gold, D-159). Pillar points are not sold here: the entrance rest spot's
Level up does that (run/rest_spot/v2). A buys after a Yes / No ask (No lit), as the code does. Stand-in values.
Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("vend2", os.path.join(HERE, "..", "..", "..", "hub", "vendors", "v2", "make.py"))
v2 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(v2)
globals().update({k: v for k, v in vars(v2).items() if not k.startswith("__")})
OUT = HERE = os.path.dirname(os.path.abspath(__file__))

def top(d):
    """No tabs: the shop only sells."""
    d.text((48, 28), "Portal Shop", font=T(30), fill=TXT)
    text(d, (48, 66), "Entrance rest spot  ·  for this run  ·  goes to the inventory", 15, fill=DIM)
    chip(d, 880, 34, "Prisms", "240", GOLD_C)


GEAR = [dict(kind="Sword", tier="E"), dict(kind="Axe", tier="E"), dict(kind="Bow", tier="E"),
        dict(kind="Shield", tier="E"), dict(kind="Adapter", tier="F"), dict(kind="Adapter", tier="F", col=ELEMENT["Water"]),
        dict(kind="Potion", tier="F", col=ELEMENT["Water"]), dict(kind="Potion", tier="F"), dict(kind="Crystal", tier="F", col=ELEMENT["Fire"]),
        dict(kind="Coat", tier="F"), dict(kind="Coat", tier="E")]


def screen_gear():
    im, d = canvas("world")
    top(d)
    stock_left(d, "Stock", "11 for sale", ["All", "Sword", "Adapter", "Potion", "Coat"], GEAR, 1, legend="can't buy (why: on the right)", cart=False)
    middle_details(d, "Hand Axe", "E", "Axe", None, "Axe  ·  one hand  ·  this run",
                   [("Power", "40"), ("Scaling", "Body C"), ("Speed", "Normal"), ("Cells", "1")], [],
                   "Goes to the party inventory; give it to anyone from there. Leaves when the run ends.")
    details_right(d, "If you buy the Hand Axe", [("In the inventory", "0", "1", True), ("Prisms", "240", "140", None)],
                  None, "", "")
    footer(d, [("A", "Buy"), ("Y", "Sort"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_gear(), OUT, "1_buy.png")
    print("ok")
