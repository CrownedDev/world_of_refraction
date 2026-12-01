"""The Gate's Starting kit, v5 (Crown, 2026-12-01): everything sits under "Gear" (Crown) as on the Loadout screen; one locked "+ Add gear" row for any extra gear (Crown)
(rings are adapter entries, as in loadout v4), one closed line per entry; A opens an entry to change its slots
(the slot's grid in the middle); B closes it. Y on an entry or a weapon slot shows its skills / spells, numbered as
picked. A Refractor's Innate entry always sits at the top of Gear. Locked entries and slots say how they open. Builds on v4's helpers. Names are stand-ins. Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("kv4", os.path.join(HERE, "..", "v4", "make.py"))
kv4 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(kv4)
from wor_ui import *  # noqa: E402,F401,F403

art, lock, slot, section, top = kv4.art, kv4.lock, kv4.slot, kv4.section, kv4.top
middle_grid, middle_picks, details = kv4.middle_grid, kv4.middle_picks, kv4.details
LX0, LX1, MX0, MX1, TOP, BOTTOM = kv4.LX0, kv4.LX1, kv4.MX0, kv4.MX1, kv4.TOP, kv4.BOTTOM
RX0, RX1 = kv4.RX0, kv4.RX1
SW, AX, BW, WATER, FIRE, EARTH, VOID = kv4.SW, kv4.AX, kv4.BW, kv4.WATER, kv4.FIRE, kv4.EARTH, kv4.VOID


def entry(d, y, name, kind=None, col=None, sub=None, focus=False, locked=None, sockets=0, opened=False, count=None):
    """A closed entry line (loadout v4's closed set): icon, name, type, its sockets as small boxes on the right."""
    box = (LX0, y, LX1, y + 52)
    cut(d, box, TEAL if focus else ((22, 24, 30) if locked else PLATE), CYAN if focus else ((52, 54, 62) if locked else STEEL), 8)
    ib = (LX0 + 8, y + 6, LX0 + 48, y + 46)
    cut(d, ib, BG, OFF if locked else STEEL, 5)
    if locked:
        lock(d, (ib[0] + ib[2]) / 2 - 2, y + 22)
        text(d, (LX0 + 58, y + 8), name, 15, True, OFF)
        text(d, (LX0 + 58, y + 29), locked, 13, fill=OFF)
    else:
        art(d, (ib[0] + 3, ib[1] + 3, ib[2] - 3, ib[3] - 3), kind, col)
        text(d, (LX0 + 58, y + 8), name, 15, True)
        text(d, (LX0 + 58, y + 29), sub, 13, fill=TXT if focus else DIM)
        for k in range(sockets):
            sb = (LX1 - 64 + k * 28, y + 14, LX1 - 40 + k * 28, y + 38)
            cut(d, sb, BG, OFF, 4)
            lock(d, (sb[0] + sb[2]) / 2 - 2, y + 27)
        if count:  # skill count (picked / slots), Crown: no lock icons on the entry
            cut(d, (LX1 - 88, y + 26, LX1 - 10, y + 46), BG, CYAN if focus else STEEL, 4)
            text(d, (LX1 - 49, y + 36), count, 12, True, anchor="mm")
    if focus:
        d.polygon([(LX1 + 2, y + 18), (LX1 + 12, y + 26), (LX1 + 2, y + 34)], fill=CYAN)
    return y + 58


SET_ROWS = [("Main hand", "Arming Sword", SW, None, "Sword", None),
            ("Off hand", "Plain Shield", "Shield", None, "Shield", None),
            ("Augment socket", "Ember Crystal", "Crystal", FIRE, "Crystal · Fire", None),
            ("Augment socket", None, None, None, "Stone", None)]
PICKED = ["Quick Strike", "Shield Bash", "Flame Arc"]


def opened_set(d, y, lit_slot):
    """A on an entry: its drop-down (loadout v4's open set), a frame with its slots."""
    h = 40 + 52 * len(SET_ROWS) + 6
    cut(d, (LX0 - 6, y, LX1 + 6, y + h), PANEL, CYAN, 10)
    text(d, (LX0 + 8, y + 10), "Arming Sword + Plain Shield", 16, True)
    text(d, (LX1 - 4, y + 12), "set 1", 13, fill=DIM, anchor="ra")
    y += 40
    for i, (label, piece, kind, col, sub, locked) in enumerate(SET_ROWS):
        y = slot(d, y, label, piece, kind, col, sub=sub, focus=i == lit_slot, locked=locked)
    return y + 12


def set_entry(d, y, focus):
    return entry(d, y, "Arming Sword + Plain Shield", SW, sub="Sword and shield · Fire", focus=focus, count="Skills 3/4")


def generic_list(d, focus):
    y = section(d, TOP, "Gear", "1 in the kit")
    y = set_entry(d, y, focus == 0)
    y = entry(d, y, "+ Add gear", locked=VOID, focus=focus == 1)
    y = section(d, y + 6, "Items", "1 of 10")
    y = entry(d, y, "Healing Draught", "Potion", WATER, sub="x2 · for this run", sockets=0, focus=focus == 3)
    cut(d, (LX0, y, LX1, y + 36), BG, OFF, 8)
    text(d, (LX0 + 16, y + 18), "+  Add item", 15, True, DIM, anchor="lm")


PICKS = (("Quick Strike", "Sword", "8 EP"), ("Shield Bash", "Shield", "9 EP"), ("Flame Arc", "Fire", "6 EP"))


def skill_lines(d, x0, x1, y):
    for n, (sname, src, ep) in enumerate(PICKS, 1):
        cut(d, (x0, y, x1, y + 40), PLATE, STEEL, 6)
        cut(d, (x0 + 10, y + 9, x0 + 32, y + 31), TEAL, CYAN, 4)
        text(d, (x0 + 21, y + 20), str(n), 13, True, anchor="mm")
        text(d, (x0 + 44, y + 20), sname, 16, True, anchor="lm")
        text(d, (x0 + 56 + d.textlength(sname, font=F(16, True)), y + 20), src, 13, fill=DIM, anchor="lm")
        text(d, (x1 - 12, y + 20), ep, 14, True, anchor="rm")
        y += 48
    return y


DETAILS = {"Quick Strike": ("Sword · one target", "Power 30 · 1 hit", "A fast cut that opens a fight."),
           "Shield Bash": ("Shield · one target", "Power 22 · Stagger 15", "A shove with the rim of the shield."),
           "Flame Arc": ("Fire · a row", "Power 120% · Burn 20", "A sweep of flame across the front row.")}


# ---- 1: the list (entries closed; B from inside comes back here). Middle: the set's picked skills. Right: their details.
def screen_list():
    im, d = canvas()
    top(d, 0, "Generic", 2)
    generic_list(d, 0)
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "In this set", 17, True)
    text(d, (MX1 - 16, TOP + 16), "3 / 4 picked", 13, True, DIM, anchor="ra")
    set_skills = [dict(kind=SW, tier="F", n=1), dict(kind="Shield", tier="F", n=2), dict(kind="Crystal", col=FIRE, tier="F", n=3)]
    kv4.grid_tiles(d, MX0 + 22, TOP + 52, set_skills, -1, rows=2)
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)
    text(d, (RX0 + 18, TOP + 14), "Skill details", 17, True)
    y = TOP + 50
    for n, (sname, src, ep) in enumerate(PICKS, 1):
        kind_line, nums, blurb = DETAILS[sname]
        cut(d, (RX0 + 14, y + 2, RX0 + 34, y + 22), TEAL, CYAN, 4)
        text(d, (RX0 + 24, y + 12), str(n), 12, True, anchor="mm")
        text(d, (RX0 + 44, y + 12), sname, 16, True, anchor="lm")
        text(d, (RX1 - 18, y + 12), ep, 14, True, anchor="rm")
        text(d, (RX0 + 44, y + 30), kind_line, 13, fill=DIM)
        text(d, (RX0 + 44, y + 50), nums, 14, True)
        y = wrap(d, (RX0 + 44, y + 72), blurb, RX1 - RX0 - 64, 13, DIM, gap=4)
        d.line((RX0 + 18, y + 6, RX1 - 18, y + 6), fill=(52, 54, 62))
        y += 18
    footer(d, [("Q / E", "Member"), ("↑↓", "Entry"), ("A", "Open"), ("Y", "Skills"), ("B", "Back")])
    return im


# ---- 2: inside the set (A): its drop-down on the left, a slot lit. Middle: that piece's stats. Right: the skills that
#         piece gives (picked ones keep their number), so the right side matches the lit gear.
def screen_inside():
    im, d = canvas()
    top(d, 0, "Generic", 2)
    y = section(d, TOP, "Gear", "1 in the kit")
    y = opened_set(d, y, 0)
    entry(d, y, "+ Add gear", locked=VOID)
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "Arming Sword", 21, True)
    tier_badge(d, MX0 + 34 + d.textlength("Arming Sword", font=F(21, True)), TOP + 26, "E", 11)
    text(d, (MX0 + 18, TOP + 44), "Main hand · Sword · one hand", 14, fill=DIM)
    pic = (MX0 + 18, TOP + 70, MX1 - 18, TOP + 210)
    cut(d, pic, BG, STEEL, 10)
    art(d, ((pic[0] + pic[2]) / 2 - 60, pic[1] + 6, (pic[0] + pic[2]) / 2 + 60, pic[3] - 6), SW)
    y = TOP + 228
    for k, v in (("Power", "28"), ("Scaling", "Body D"), ("Speed", "Normal"), ("Cells", "1")):
        text(d, (MX0 + 18, y), k, 15, fill=DIM)
        text(d, (MX1 - 18, y), v, 15, True, anchor="ra")
        y += 26
    d.line((MX0 + 18, y + 4, MX1 - 18, y + 4), fill=(52, 54, 62))
    wrap(d, (MX0 + 18, y + 16), "A plain soldier's blade. A: change it.", MX1 - MX0 - 36, 15, DIM, gap=5)
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)
    text(d, (RX0 + 18, TOP + 14), "Skills this sword gives", 17, True)
    kv4.grid_tiles(d, RX0 + 22, TOP + 52, [dict(kind=SW, tier="F", n=1), dict(kind=SW, tier="F"), dict(kind=SW, tier="E")],
                   -1, rows=2, cols=4)
    y = TOP + 52 + 2 * 76
    text(d, (RX0 + 18, y + 6), "Numbered: picked. Y: change skills.", 14, fill=DIM)
    footer(d, [("↑↓", "Slot"), ("A", "Change"), ("Y", "Skills"), ("B", "Back to the list")])
    return im


# ---- 2b: A on a slot inside the set: the slot's picker (the weapon grid in the middle).
def screen_open():
    im, d = canvas()
    top(d, 0, "Generic", 2)
    y = section(d, TOP, "Gear", "1 in the kit")
    y = opened_set(d, y, 0)
    entry(d, y, "+ Add gear", locked=VOID)
    middle_grid(d, "Main hand", "4 in the starter list", kv4.WEAPONS, 0, "A picks. Y: the whole set's skills.")
    details(d, "Arming Sword", "E", "Sword · one hand", SW, None,
            [("Power", "28"), ("Scaling", "Body D"), ("Speed", "Normal"), ("Cells", "1")],
            "Changing a piece keeps only the skills the set can still use.")
    footer(d, [("↑↓", "Slot"), ("A", "Pick"), ("Y", "Skills"), ("B", "Close set")])
    return im


# ---- 3: Y: every skill the whole set gives (sword, shield, the crystal's element), filtered by source; no fixed limit
#         on this screen. Picks are numbered in order.
def screen_skills():
    im, d = canvas()
    top(d, 0, "Generic", 2)
    y = section(d, TOP, "Gear", "1 in the kit")
    y = opened_set(d, y, -1)
    entry(d, y, "+ Add gear", locked=VOID)
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "Skills for this set", 17, True)
    text(d, (MX1 - 16, TOP + 16), "3 picked", 13, True, DIM, anchor="ra")
    x = MX0 + 18
    for i, (lab, kind, col) in enumerate((("All", None, None), ("Sword", SW, None), ("Shield", "Shield", None), ("Fire", "Crystal", FIRE))):
        w = 88 if kind else 50
        cut(d, (x, TOP + 46, x + w, TOP + 80), TEAL if i == 0 else PLATE, CYAN if i == 0 else STEEL, 5)
        if kind:
            art(d, (x + 4, TOP + 50, x + 30, TOP + 76), kind, col)
            text(d, (x + 34, TOP + 63), lab, 12, True, TXT if i == 0 else DIM, anchor="lm")
        else:
            text(d, (x + w / 2, TOP + 63), lab, 14, True, anchor="mm")
        x += w + 6
    items = [dict(kind=SW, tier="F", n=1), dict(kind=SW, tier="F"), dict(kind=SW, tier="E"),
             dict(kind="Shield", tier="F", n=2), dict(kind="Shield", tier="F"),
             dict(kind="Crystal", col=FIRE, tier="F", n=3), dict(kind="Crystal", col=FIRE, tier="F")]
    kv4.grid_tiles(d, MX0 + 22, TOP + 98, items, 6, rows=4)
    kv4.legend(d, "Everything the set gives. A on a numbered one takes it out.")
    details(d, "Cinder Guard", "F", "Fire skill · from Ember Crystal", "Crystal", FIRE,
            [("EP", "10"), ("Effect", "Fire Ward 15"), ("Targets", "Self")], "A burst of heat that turns the next blow.",
            note="A: put in as 4")
    footer(d, [("A", "Pick"), ("B", "Back to the set")])
    return im


# ---- 4: Resonator: rings are entries under Weapon sets (adapters), as on the Loadout screen.
def screen_resonator():
    im, d = canvas()
    top(d, 2, "Resonator", 2, saved=False)
    y = section(d, TOP, "Gear", "2 in the kit")
    y = entry(d, y, "Tide Band", "Adapter", WATER, sub="Ring · Water · 1 Splash", focus=True)
    y = entry(d, y, "Plain Band", "Adapter", None, sub="Ring · spell slot empty")
    y = entry(d, y, "+ Add gear", locked=VOID)
    y = section(d, y + 6, "Items", "1 of 10")
    entry(d, y, "Ember Shard", "Crystal", FIRE, sub="Crystal · x2 · for this run", sockets=0)
    rings = [dict(kind="Adapter", col=WATER, tier="F", worn=True), dict(kind="Adapter", tier="F", worn=True), dict(kind="Adapter", col=EARTH, tier="F")]
    middle_grid(d, "Adapter", "3 in the starter list", rings, 0, "A opens this ring. Y: its spells.")
    details(d, "Tide Band", "F", "Ring · Water", "Adapter", WATER,
            [("Spell slots", "1"), ("Water Amp", "+1"), ("Cells", "1")], "A cold band that hums near water.")
    footer(d, [("Q / E", "Member"), ("↑↓", "Entry"), ("A", "Open"), ("Y", "Spells"), ("B", "Back")])
    return im


# ---- 5: Refractor (Caster): Innate always sits at the top of Weapon sets (Crown); the gear entries under it.
def screen_refractor():
    im, d = canvas()
    dk = ELEMENT["Darkness"]
    top(d, 1, "Caster", 0)
    y = section(d, TOP, "Gear", "innate")
    y = entry(d, y, "Innate", "Crystal", dk, sub="Darkness · 1 Shade Bolt · 2 Gloom Ward", focus=True, sockets=0)
    y = entry(d, y, "+ Add gear", locked="Casters cast innate: no gear needed")
    items = [dict(kind="Crystal", col=dk, tier="F", n=1), dict(kind="Crystal", col=dk, tier="F", n=2),
             dict(kind="Crystal", col=dk, tier="F"), dict(kind="Crystal", col=dk, tier="E")]
    middle_picks(d, "Innate spells", "Darkness", "Crystal", dk, items, 2, 2, 3, "Pick in the order you want them. Casters carry no items.")
    details(d, "Night Veil", "F", "Darkness spell · all foes", "Crystal", dk,
            [("EP", "12"), ("Effect", "Blind 1 turn")], "Shadow falls over the field.", note="A: put in as 3")
    footer(d, [("Q / E", "Member"), ("↑↓", "Entry"), ("A", "Pick"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_list(), HERE, "1_list.png")
    save(screen_inside(), HERE, "2_inside_set.png")
    save(screen_open(), HERE, "2b_slot_picker.png")
    save(screen_skills(), HERE, "3_skills.png")
    save(screen_resonator(), HERE, "4_resonator.png")
    save(screen_refractor(), HERE, "5_refractor.png")
    print("ok")
