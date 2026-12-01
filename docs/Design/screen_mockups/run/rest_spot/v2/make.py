"""Rest spot v2 (2026-12-01): the slice's rest pages in the approved look (vendors v2, inventory v4), updated to what
the code does now (RestSpotWidget.cpp, LevelDropWidget.cpp, TrialRestSpot.cpp). Changes from v1: the strip is the run
wallet, Prisms (ECurrencyType::Gold shows as Prisms in a run, GameNamesSpec.cpp:81, D-159; Extract shows the hub pay,
Gold + Dormant Essence); a vendor row at an anvil / ritual tree (D-214); Level up sells points at some spots (D-289:
start area 1 per hero at RUN_START_SPOT_POINT_PRICE 20, found spots no limit at 2x); the revive row names the foe
(MakeReviveRowText); Extract pays 50% (LEAVE_EARLY_SHARE). Give / trade is not drawn: it is the Inventory screen
(menus/inventory/v4). Run: python make.py"""
import os
import sys
from PIL import Image, ImageDraw

OUT = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(OUT, "..", "..", "..", "_kit"))
from wor_ui import *  # noqa: E402,F401

PARTY = [("You", 119, 71), ("Broken Darkness Lord", 121, 72), ("Water Lord", 124, 75)]
FOE = "Cinder Warden"
ARROW = "→"
DASH = "—"


def dim(im, k=0.55):
    im = Image.blend(im, Image.new("RGB", im.size, (0, 0, 0)), k)
    return im, ImageDraw.Draw(im)


def vbar(d, x, y, w, frac, col, value, h=20):
    bar(d, x, y, w, frac, col, h)
    text(d, (x + w / 2, y + h / 2), value, 13, True, anchor="mm")


def strip(d, prisms="1,420", x=1080):
    """The run wallet: ECurrencyType::Gold, shown as Prisms in a run."""
    return chip(d, x, 44, "Prisms", prisms, EP)


ROWS = [("Level up", "+1"), ("Inventory", None), ("Blacksmith", None), ("Revive the " + FOE, "1 of 3"),
        ("Invite", None), ("Extract", None)]


def menu(d, focus, rows=ROWS, voting=False):
    title(d, "Rest spot", "Anvil · Ember Trial")
    strip(d)
    for i, (lab, right) in enumerate(rows):
        y = 140 + i * 56
        off = voting and lab.startswith("Revive")
        row(d, (48, y, 440, y + 48), "Revive: vote open" if off else lab, focus == i, right=None if off else right, size=19)


def restored(d):
    panel(d, (470, 140, 880, 330))
    text(d, (490, 152), "The party is restored.", 20, True, CYAN)
    for i, (n, hp, ep) in enumerate(PARTY):
        y = 194 + i * 42
        text(d, (490, y), n if len(n) < 14 else n[:13] + "…", 17, True)
        vbar(d, 630, y, 110, 1, ROSE, "%d/%d" % (hp, hp))
        vbar(d, 748, y, 110, 1, EP, "%d/%d" % (ep, ep))


def side(d, head, body, lines=(), note=None):
    panel(d, (905, 140, 1232, 520), focus=True)
    text(d, (925, 152), head, 20, True)
    y = wrap(d, (925, 186), body, 290, 16)
    y += 14
    for lab, val, col in lines:
        text(d, (925, y), lab, 16, fill=DIM)
        text(d, (1212, y), val, 16, True, col, anchor="ra")
        y += 30
    if note:
        wrap(d, (925, 470), note, 290, 14, DIM)


# ---- 1: rest menu. Resting is automatic on arrival; the right panel previews the lit row.
im, d = canvas("world")
im, d = dim(im, 0.45)
menu(d, 0)
restored(d)
side(d, "Level up", "Place the pillar points your party has banked.",
     [("You", "+1", CYAN), ("Broken Darkness Lord", DASH, OFF), ("Water Lord", DASH, OFF)],
     "Points are sold here at a high price: under Level up.")
footer(d, [("A", "Select"), ("B", "Close")])
save(im, OUT, "1_rest_menu.png")

# ---- 1b: the vendor row lit (anvil = Blacksmith, ritual tree = Spiritualist; none at a plain spot).
im, d = canvas("world")
im, d = dim(im, 0.45)
menu(d, 2)
restored(d)
side(d, "Blacksmith", "Opens the Blacksmith's screen: upgrade and repair gear.",
     note="Only at an anvil. A ritual tree has the Spiritualist.")
footer(d, [("A", "Select"), ("B", "Close")])
save(im, OUT, "1b_rest_menu_vendor.png")


# ---- 2: Level up. One member at a time (LT / RT), three pillar rows, then the Rest point row: points for sale here
#         (Crown, 2026-12-01: "1 available", "None"; start area 1 per hero, found spots no limit, mini-boss spots none). Points to place sit beside the Prisms. A on
#         the Rest point row buys a point; with no points to place, A on a pillar buys one and places it there.
def counter(d, x, label, value):
    d.regular_polygon((x + 10, 56, 9), 4, rotation=45, fill=CYAN)
    d.text((x + 26, 56), value, font=F(18, True), fill=TXT, anchor="lm")
    vx = x + 32 + int(d.textlength(value, font=F(18, True)))
    d.text((vx, 56), label, font=F(15), fill=DIM, anchor="lm")
    return vx + int(d.textlength(label, font=F(15))) + 24


def level_up(lit, points, for_sale, prisms, price, afford=True):
    im, d = canvas("world")
    im, d = dim(im, 0.6)
    x = tabs(d, 48, 30, ["You", "Broken Darkness Lord", "Water Lord"], 0, lead="LT")
    text(d, (x + 4, 37), "RT", 16, True, CYAN)
    x = counter(d, 920, "Points", str(points))
    strip(d, prisms, x)
    title(d, "You", None, y=84)
    pillars = [("Mind", 1, "Efficiency, Spell Damage, Crit Damage, Spell Speed"),
               ("Body", 5, "Defence, Action Speed, Raw Damage, Reflex"),
               ("Spirit", 1, "Resistance, Status Multiplier, Luck")]
    on_rest = lit == 3
    buying = (points == 0 or on_rest) and for_sale > 0
    can_act = (points > 0 and not on_rest) or (buying and afford)
    for i, (p, v, subs) in enumerate(pillars):
        y = 150 + i * 112
        f = i == lit
        cut(d, (48, y, 700, y + 100), TEAL if f else PLATE, CYAN if f else STEEL, 10)
        text(d, (68, y + 12), p, 26, True)
        text(d, (68, y + 52), "Scales " + subs, 15, fill=TXT if f else DIM)
        text(d, (580, y + 20), "%d / 7" % v, 30, True, anchor="ra")
        if f and can_act:
            text(d, (598, y + 28), "%s %d" % (ARROW, v + 1), 24, True, CYAN)
    # The Rest point row: what this rest spot sells.
    y = 150 + 3 * 112 + 8
    sold_out = for_sale == 0
    cut(d, (48, y, 700, y + 72), TEAL if on_rest else PLATE, CYAN if on_rest else STEEL, 10)
    text(d, (68, y + 12), "Rest point", 22, True, OFF if sold_out else TXT)
    text(d, (68, y + 44), "None" if sold_out else "%d available" % for_sale, 15, fill=OFF if sold_out else DIM)
    if not sold_out:
        d.regular_polygon((548, y + 36, 9), 4, rotation=45, fill=EP)
        text(d, (680, y + 36), "%d Prisms" % price, 20, True, EP if afford else KILL, anchor="rm")
    # Right panel: the lit row.
    panel(d, (730, 150, 1232, 350), focus=True)
    if on_rest:
        text(d, (750, 162), "Rest point", 24, True)
        d.line((750, 206, 1214, 206), fill=STEEL)
        if sold_out:
            text(d, (750, 224), "None.", 16, True, DIM)
        else:
            text(d, (750, 224), "Buy a point to place: %d Prisms" % price, 18, True, TXT if afford else OFF)
            if not afford:
                text(d, (750, 254), "Not enough Prisms", 15, True, KILL)
    else:
        p, v = pillars[lit][0], pillars[lit][1]
        text(d, (750, 162), "%s %d %s %d" % (p, v, ARROW, v + 1) if can_act else p, 24, True)
        d.line((750, 206, 1214, 206), fill=STEEL)
        if buying:
            d.regular_polygon((760, 234, 8), 4, rotation=45, fill=EP)
            text(d, (776, 234), "Buy and place: %d Prisms" % price, 18, True, TXT if afford else OFF, anchor="lm")
            if not afford:
                text(d, (776, 262), "Not enough Prisms", 15, True, KILL, anchor="lm")
        elif points == 0:
            text(d, (750, 224), "No points to place.", 16, True, DIM)
    wrap(d, (750, 296), "Points are for this run only. 7 is the cap; a point past it banks as +1 extra.", 464, 15, DIM)
    if on_rest:
        keys = [("A", "Buy")] if buying and afford else []
    else:
        keys = [("A", "Place")] if points else [("A", "Buy and place")] if buying and afford else []
    footer(d, keys + [("B", "Done")])
    return im


save(level_up(1, 1, 1, "1,420", 20), OUT, "2_level_up.png")
save(level_up(1, 0, 1, "1,420", 20), OUT, "2a_level_up_buy.png")
save(level_up(3, 0, 1, "1,420", 20), OUT, "2d_level_up_rest_point.png")
save(level_up(3, 0, 1, "12", 20, afford=False), OUT, "2b_level_up_cant_afford.png")
# A mini-boss spot sells none; its free point is already added to Points (GiveFreePoints, D-289).
save(level_up(1, 1, 0, "1,400", 20), OUT, "2c_level_up_mini_boss.png")

# ---- 3: co-op revive vote. Everyone outside a fight must agree.
im, d = canvas("world")
im, d = dim(im, 0.45)
rows = ROWS[:5] + [("Hand over host", None)] + ROWS[5:]
menu(d, 3, rows, voting=True)
panel(d, (470, 140, 1030, 470), focus=True)
text(d, (494, 152), "Revive the %s?" % FOE, 24, True)
wrap(d, (494, 194), "It comes back one tier stronger, with one tier better drops (revival 1 of 3). Losing to it counts as a wipe.", 510, 16)
text(d, (494, 262), "Everyone must agree", 16, True, DIM)
for i, (n, v) in enumerate([("You (host)", "Yes"), ("Kestrel", "Yes"), ("Dune", "…")]):
    y = 292 + i * 40
    text(d, (494, y), n, 18, True)
    text(d, (1006, y), v, 18, True, GOOD if v == "Yes" else DIM, anchor="ra")
text(d, (494, 420), "2 of 3 said yes", 18, True, CYAN)
footer(d, [("A", "Yes"), ("X", "No"), ("B", "Back")])
save(im, OUT, "3_revive_vote.png")

# ---- 4: extract confirm (the shared Yes / No box look, D-286). Pays half; finishing pays in full.
im, d = canvas("world")
im, d = dim(im, 0.45)
menu(d, 5)
im, d = dim(im, 0.5)
panel(d, (340, 150, 940, 540), focus=True)
text(d, (364, 164), "Extract?", 28, True)
wrap(d, (364, 210), "You keep half of what you earned. Full rewards only for finishing the trial; falling in battle keeps a quarter.", 552, 17)
text(d, (364, 290), "Earned", 16, True, DIM)
text(d, (720, 290), "You get", 16, True, DIM)
for i, (lab, a, b, col) in enumerate([("Gold", "2,180", "1,090", GOLD), ("Dormant Essence", "64", "32", STEEL)]):
    y = 320 + i * 34
    d.regular_polygon((372, y + 11, 8), 4, rotation=45, fill=col)
    text(d, (388, y), lab, 17)
    text(d, (640, y), a, 17, True, DIM, anchor="ra")
    text(d, (790, y), b, 17, True, anchor="ra")
for i, lab in enumerate(["Yes", "No"]):
    x = 364 + i * 150
    cut(d, (x, 470, x + 136, 514), TEAL if i == 1 else PLATE, CYAN if i == 1 else STEEL, 8)
    text(d, (x + 68, 492), lab, 18, True, anchor="mm")
footer(d, [("A", "Answer"), ("B", "Stay")])
save(im, OUT, "4_extract_confirm.png")
print("ok")
