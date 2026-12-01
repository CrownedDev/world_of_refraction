"""Void Market v1 (Crown, 2026-12-01): the hub's upgrade shop (UVoidMarketWidget, DA_VoidMarket) in the vendor screens'
look (hub/vendors/v2), handled like Hades' Mirror of Night: each upgrade is a passive with ranks (pips on its tile),
or an unlock (one buy). Groups: Passives | Unlocks. Paid in Gold (ECurrencyType::Prisms, D-159), kept for good.
A buys the next rank after a Yes / No ask (No lit). Names are stand-ins (Crown's). Run: python make.py"""
import importlib.util
import os

_HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("vend2", os.path.join(_HERE, "..", "..", "vendors", "v2", "make.py"))
v2 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(v2)
globals().update({k: v for k, v in vars(v2).items() if not k.startswith("__")})
OUT = HERE = _HERE

LIGHT = ELEMENT["Lightning"] if "Lightning" in ELEMENT else CYAN
# (kind, col, rank, ranks): ranks 1 = an unlock. Passives first, then unlocks.
UPGRADES = [("Key", None, 1, 3),                      # starting cells +1 per rank (Crown, 2026-12-01)
            ("Potion", ELEMENT["Water"], 0, 3),       # starting item slots +1 per rank
            ("Potion", None, 0, 3),                   # starting item caps +1 per rank
            ("Sword", None, 0, 2),                    # starter weapons one tier up per rank
            ("Stone", GOLD_C, 1, 2),                  # Gold from fights +10% per rank
            ("Evolution", GOLD_C, 0, 2),              # run-end payout +10% per rank
            ("Stone", None, 0, 3),                    # loot chance: more drops (adds to Spirit's Luck)
            ("Crystal", GOLD_C, 0, 3),                # better finds: drops come at higher tiers (Dead Cells' Forge)
            ("Evolution", ELEMENT["Water"], 0, 1),    # second wind: each hero back once per run (Hades' Death Defiance)
            ("Stone", ELEMENT["Fire"], 0, 3),         # starting Prisms for each run
            ("Key", ELEMENT["Water"], 0, 2),          # rerolls per run (Hades' Fated Persuasion)
            ("Coat", None, 0, 2),                     # safe leaving: early leave keeps more than 50%
            ("Potion", LIGHT, 1, 5),                  # inventory slots: +2 per rank, 10 -> 20, You only (Crown, 2026-12-01)
            ("Axe", None, 1, 5),                      # unlock: Hand Axe; ranks 2-4 raise its tier F -> E -> D -> C -> B
            ("Adapter", LIGHT, 0, 5),                 # unlock: Storm Band; then tier up to B
            ("Crystal", ELEMENT["Water"], 0, 5)]      # unlock: starter spells; then their tier up to B

UNLOCKS_FROM = 13  # tiles from here are unlocks: rank 1 unlocks at F, ranks 2-5 raise the tier to B


def chips(d, x, y, labels, lit):
    for i, lab in enumerate(labels):
        w = d.textlength(lab, font=F(13, True)) + 22
        cut(d, (x, y, x + w, y + 30), TEAL if i == lit else PLATE, CYAN if i == lit else STEEL, 5)
        text(d, (x + w / 2, y + 15), lab, 13, True, anchor="mm")
        x += w + 8


def pips(d, cx, y, rank, ranks, r=4):
    x = cx - (ranks - 1) * (r * 2 + 4) / 2
    for i in range(ranks):
        c = CYAN if i < rank else None
        d.regular_polygon((x + i * (r * 2 + 4), y, r), 4, rotation=45, fill=c, outline=None if c else STEEL)


def upgrades_left(d, focus):
    panel(d, (GX0, TOP, GX1, BOTTOM))
    text(d, (GX0 + 18, TOP + 14), "Upgrades", 17, True)
    text(d, (GX1 - 16, TOP + 16), "4 of 49 ranks", 13, True, DIM, anchor="ra")
    chips(d, GX0 + 18, TOP + 46, ["All", "Passives", "Unlocks"], 0)
    cell, gap, cols = 62, 10, 5
    ty, tx = TOP + 92, GX0 + 20
    for i in range(cols * 6):
        rr, c = divmod(i, cols)
        b = (tx + c * (cell + gap), ty + rr * (cell + gap), tx + c * (cell + gap) + cell, ty + rr * (cell + gap) + cell)
        if b[3] > BOTTOM - 34:
            break
        if i >= len(UPGRADES):
            empty_tile(d, b)
            continue
        kind, col, rank, ranks = UPGRADES[i]
        done = rank == ranks
        not_yet = i >= UNLOCKS_FROM and rank == 0  # an unlock not bought yet: not usable, shown locked
        tile(d, (b[0], b[1], b[2], b[3]), kind, None, 1, col, done, not_yet, i == focus)  # pips show the rank
        if ranks > 1:
            pips(d, (b[0] + b[2]) / 2, b[3] - 8, rank, ranks)
    ly, lx = BOTTOM - 18, GX0 + 18
    pips(d, lx + 6, ly, 1, 1)
    text(d, (lx + 16, ly), "rank bought", 13, fill=OFF, anchor="lm")
    check_corner(d, lx + 110, ly - 9, 14)
    text(d, (lx + 130, ly), "all bought", 13, fill=OFF, anchor="lm")
    lock(d, lx + 216, ly - 3)
    text(d, (lx + 228, ly), "not unlocked", 13, fill=OFF, anchor="lm")


def top(d):
    d.text((48, 28), "Void Market", font=T(30), fill=TXT)
    text(d, (48, 66), "Bought once, kept for good", 15, fill=DIM)
    chip(d, 880, 34, "Gold", "1,240", GOLD_C)


def screen_passive():
    im, d = canvas("world")
    top(d)
    upgrades_left(d, 4)
    middle_details(d, "Spoils", None, "Stone", GOLD_C, "Passive  ·  rank 1 of 2",
                   [], [], "More Gold from every won fight.")
    pips(d, DX1 - 40, TOP + 26, 1, 2, r=6)
    details_right(d, "", [("Rank up", "+10%", "+20%", True), ("Gold", "1,240", "940", None)], None, "", "")
    footer(d, [("A", "Buy rank"), ("LB / RB", "Group"), ("B", "Back")])
    return im


def screen_pouch():
    """Pouch slots moved here from the Jeweler (Crown, 2026-12-01): only your own pouch; was ItemSlotUpgrade, per member."""
    im, d = canvas("world")
    top(d)
    upgrades_left(d, 12)
    middle_details(d, "Inventory Slots", None, "Potion", LIGHT, "Passive  ·  rank 1 of 5  ·  you only",
                   [("Item slots", "12 of 20")], [], "Two more inventory slots per rank. How much each slot stacks doesn't change.")
    pips(d, DX1 - 60, TOP + 26, 1, 5, r=6)
    details_right(d, "", [("Item slots", "12", "14", True), ("Gold", "1,240", "840", None)], None, "", "")
    footer(d, [("A", "Buy rank"), ("LB / RB", "Group"), ("B", "Back")])
    return im


def screen_unlock():
    im, d = canvas("world")
    top(d)
    upgrades_left(d, 14)
    middle_details(d, "Storm Band", None, "Adapter", LIGHT, "Unlock  ·  for everyone",
                   [("Spells", "Spark, Chain Arc"), ("Cells", "1")], [], "A ring that hums before a storm.")
    details_right(d, "", [("Unlock", "Locked", "F", True), ("Gold", "1,240", "1,140", None)],
                  None, "", "")
    footer(d, [("A", "Unlock"), ("LB / RB", "Group"), ("B", "Back")])
    return im


def screen_unlock_tier():
    im, d = canvas("world")
    top(d)
    upgrades_left(d, 13)
    middle_details(d, "Hand Axe", "F", "Axe", None, "Unlock  ·  rank 1 of 5",
                   [("Power", "34"), ("Scaling", "Body C"), ("Speed", "Normal"), ("Cells", "1")], [],
                   "A short woodsman's axe.")
    pips(d, DX1 - 60, TOP + 26, 1, 5, r=6)
    details_right(d, "", [("Rank up", "F", "E", True), ("Gold", "1,240", "990", None)], None, "", "")
    footer(d, [("A", "Buy rank"), ("LB / RB", "Group"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_passive(), OUT, "1_passive.png")
    save(screen_pouch(), OUT, "1b_pouch.png")
    save(screen_unlock(), OUT, "2_unlock.png")
    save(screen_unlock_tier(), OUT, "2b_unlock_tier.png")
    print("ok")
