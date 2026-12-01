"""The Gate's Starting kit, v5 (Crown, 2026-12-01): everything sits under "Gear" (Crown) as on the Loadout screen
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
SW, AX, BW, WATER, FIRE, EARTH, VOID = kv4.SW, kv4.AX, kv4.BW, kv4.WATER, kv4.FIRE, kv4.EARTH, kv4.VOID


def entry(d, y, name, kind=None, col=None, sub=None, focus=False, locked=None, sockets=2, opened=False):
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
    if focus:
        d.polygon([(LX1 + 2, y + 18), (LX1 + 12, y + 26), (LX1 + 2, y + 34)], fill=CYAN)
    return y + 58


def opened_set(d, y, lit_slot, picks):
    """The opened entry: loadout v4's open set, a frame with its slots."""
    rows = [("Main hand", "Arming Sword", SW, None, "Sword · 2 skill slots", None),
            ("Off hand", None, None, None, None, VOID),
            ("Augment socket", None, None, None, None, "Found in the trial")]
    h = 40 + 52 + 20 * len(picks) + 4 + 52 + 52 + 6
    cut(d, (LX0 - 6, y, LX1 + 6, y + h), PANEL, CYAN, 10)
    text(d, (LX0 + 8, y + 10), "Arming Sword", 16, True)
    text(d, (LX1 - 4, y + 12), "set 1", 13, fill=DIM, anchor="ra")
    y += 40
    for i, (label, piece, kind, col, sub, locked) in enumerate(rows):
        y = slot(d, y, label, piece, kind, col, sub=sub, focus=i == lit_slot, locked=locked, picks=list(picks) if i == 0 else None)
    return y + 12


def generic_list(d, focus):
    y = section(d, TOP, "Gear", "1 of 2 · adapter locked")
    y = entry(d, y, "Arming Sword", SW, sub="Sword · 1 Quick Strike · 2 Heavy Attack", focus=focus == 0)
    y = entry(d, y, "Weapon set 2", locked=VOID, focus=focus == 1)
    y = entry(d, y, "Adapter", locked="Found in the trial", focus=focus == 2)
    y = section(d, y + 6, "Items", "1 of 10")
    y = entry(d, y, "Healing Draught", "Potion", WATER, sub="x2 · for this run", sockets=0, focus=focus == 3)
    cut(d, (LX0, y, LX1, y + 36), BG, OFF, 8)
    text(d, (LX0 + 16, y + 18), "+  Add item", 15, True, DIM, anchor="lm")


# ---- 1: the list. Set 1 lit; the middle shows what is in it (read only); A opens it.
def screen_list():
    im, d = canvas()
    top(d, 0, "Generic", 1)
    generic_list(d, 0)
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "In this set", 17, True)
    y = TOP + 50
    for label, val, kind in (("Main hand", "Arming Sword", SW), ("Off hand", "locked", None), ("Augment socket", "locked", None)):
        cut(d, (MX0 + 18, y, MX0 + 62, y + 44), BG, STEEL if kind else OFF, 5)
        if kind:
            art(d, (MX0 + 23, y + 5, MX0 + 57, y + 39), kind)
        else:
            lock(d, MX0 + 38, y + 22)
        text(d, (MX0 + 74, y + 4), label, 13, fill=DIM)
        text(d, (MX0 + 74, y + 22), val, 16, True, TXT if kind else OFF)
        y += 54
    text(d, (MX0 + 18, y + 8), "Skills  2 / 2", 15, True, DIM)
    y += 36
    for n, s in ((1, "Quick Strike"), (2, "Heavy Attack")):
        cut(d, (MX0 + 18, y, MX0 + 40, y + 22), TEAL, CYAN, 4)
        text(d, (MX0 + 29, y + 11), str(n), 13, True, anchor="mm")
        text(d, (MX0 + 52, y + 11), s, 16, True, anchor="lm")
        y += 30
    details(d, "Arming Sword", "E", "Weapon set 1 · Sword", SW, None,
            [("Power", "28"), ("Skill slots", "2"), ("Cells", "1")], "A plain soldier's blade.")
    footer(d, [("Q / E", "Member"), ("↑↓", "Entry"), ("A", "Open"), ("Y", "Skills"), ("B", "Back")])
    return im


# ---- 2: set 1 opened (A): its slots; Main hand lit, the weapon grid in the middle.
def screen_open():
    im, d = canvas()
    top(d, 0, "Generic", 1)
    y = section(d, TOP, "Gear", "1 of 2 · adapter locked")
    y = opened_set(d, y, 0, ["Quick Strike", "Heavy Attack"])
    y = entry(d, y, "Weapon set 2", locked=VOID)
    middle_grid(d, "Main hand", "4 in the starter list", kv4.WEAPONS, 0, "A picks. Y: this weapon's skills.")
    details(d, "Arming Sword", "E", "Sword · one hand", SW, None,
            [("Power", "28"), ("Scaling", "Body D"), ("Speed", "Normal"), ("Skill slots", "2"), ("Cells", "1")],
            "A new weapon keeps only the skills it can use.")
    footer(d, [("↑↓", "Slot"), ("A", "Pick"), ("Y", "Skills"), ("B", "Close set")])
    return im


# ---- 3: Y: the set's skills, numbered.
def screen_skills():
    im, d = canvas()
    top(d, 0, "Generic", 1)
    y = section(d, TOP, "Gear", "1 of 2 · adapter locked")
    y = opened_set(d, y, 0, ["Quick Strike", None])
    entry(d, y, "Weapon set 2", locked=VOID)
    items = [dict(kind=SW, tier="F", n=1), dict(kind=SW, tier="F"), dict(kind=SW, tier="E"), dict(kind=SW, tier="E")]
    middle_picks(d, "Skills", "Arming Sword", SW, None, items, 1, 1, 2, "Pick in the order you want them; A on a numbered one takes it out.")
    details(d, "Heavy Attack", "F", "Sword skill · one target", SW, None,
            [("EP", "14"), ("Power", "55"), ("Targets", "One")], "A slow, two-handed blow.", note="A: put in as 2")
    footer(d, [("A", "Pick"), ("B", "Back to weapons")])
    return im


# ---- 4: Resonator: rings are entries under Weapon sets (adapters), as on the Loadout screen.
def screen_resonator():
    im, d = canvas()
    top(d, 2, "Resonator", 2, saved=False)
    y = section(d, TOP, "Gear", "weapon locked · 2 of 5 adapters")
    y = entry(d, y, "Weapon", locked="Found in the trial")
    y = entry(d, y, "Tide Band", "Adapter", WATER, sub="Ring · Water · 1 Splash", focus=True)
    y = entry(d, y, "Plain Band", "Adapter", None, sub="Ring · spell slot empty")
    y = entry(d, y, "Adapters 3 to 5", locked=VOID)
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
    y = section(d, TOP, "Gear", "innate · gear locked")
    y = entry(d, y, "Innate", "Crystal", dk, sub="Darkness · 1 Shade Bolt · 2 Gloom Ward", focus=True, sockets=0)
    y = entry(d, y, "Weapon or adapter", locked="Casters cast innate: no gear needed")
    items = [dict(kind="Crystal", col=dk, tier="F", n=1), dict(kind="Crystal", col=dk, tier="F", n=2),
             dict(kind="Crystal", col=dk, tier="F"), dict(kind="Crystal", col=dk, tier="E")]
    middle_picks(d, "Innate spells", "Darkness", "Crystal", dk, items, 2, 2, 3, "Pick in the order you want them. Casters carry no items.")
    details(d, "Night Veil", "F", "Darkness spell · all foes", "Crystal", dk,
            [("EP", "12"), ("Effect", "Blind 1 turn")], "Shadow falls over the field.", note="A: put in as 3")
    footer(d, [("Q / E", "Member"), ("↑↓", "Entry"), ("A", "Pick"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_list(), HERE, "1_list.png")
    save(screen_open(), HERE, "2_set_opened.png")
    save(screen_skills(), HERE, "3_skills.png")
    save(screen_resonator(), HERE, "4_resonator.png")
    save(screen_refractor(), HERE, "5_refractor.png")
    print("ok")
