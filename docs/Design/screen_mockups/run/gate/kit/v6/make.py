"""The Gate's Starting kit, v6 (Crown, 2026-12-01): handled like the Loadout screen (menus/loadout/v2, built as
ULoadoutV2ScreenWidget): the gear list on the left, one box on the right. Extra gear shows as "+ Add" rows, locked
until the Void Market opens them. A on a row changes it (opens the Loadout's equipment picker, menus/loadout/v5,
showing only the starter list). Y flips the right box to the skills (no gear name or element repeated: the left shows them, Crown); was: Y flips the right box to the lit gear's skills (numbered rows, A changes one).
No grid in the middle. A Refractor's Innate entry is always first. Names are stand-ins. Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("lv4", os.path.join(HERE, "..", "..", "..", "..", "menus", "loadout", "v4", "make.py"))
lv4 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(lv4)
from wor_ui import *  # noqa: E402,F401,F403

art, lock = lv4.art, lv4.lock
LX0, LX1, RX0, RX1, TOP, BOTTOM = 48, 620, 650, 1232, 134, 655
MEMBERS = ["You", "Broken Darkness Lord", "Water Lord"]
SW = "Sword"
WATER, FIRE, EARTH, DK = ELEMENT["Water"], ELEMENT["Fire"], ELEMENT["Earth"], ELEMENT["Darkness"]
VOID = "locked · Void Market"


def top(d, member, cls, saved=True):
    x = tabs(d, 48, 30, MEMBERS, member, lead="Q")
    text(d, (x + 4, 37), "E", 16, True, CYAN)
    d.text((48, 80), "Starting kit", font=T(30), fill=TXT)
    text(d, (300, 96), cls, 17, True, DIM)
    text(d, (RX1, 40), "Saved: every trial starts with this." if saved else "Not set: trials start on the class kit.",
         15, True, GOOD if saved else WARN, anchor="ra")


def head(d, y, left, right=None):
    text(d, (LX0, y), left, 17, True, DIM)
    if right:
        text(d, (LX1, y + 2), right, 14, fill=DIM, anchor="ra")
    return y + 28


def gear_row(d, y, name, kind, col=None, focus=False, sockets=2, tag=None):
    cut(d, (LX0, y, LX1, y + 54), TEAL if focus else PLATE, CYAN if focus else STEEL, 8)
    ib = (LX0 + 8, y + 7, LX0 + 48, y + 47)
    cut(d, ib, BG, STEEL, 5)
    art(d, (ib[0] + 3, ib[1] + 3, ib[2] - 3, ib[3] - 3), kind, col)
    text(d, (LX0 + 60, y + 27), name, 17, True, anchor="lm")
    if tag:
        tw = d.textlength(name, font=F(17, True))
        text(d, (LX0 + 72 + tw, y + 27), tag, 14, fill=TXT if focus else DIM, anchor="lm")
    for k in range(sockets):  # sockets: empty and locked in a kit (filled in the run)
        sb = (LX1 - 94 + k * 44, y + 9, LX1 - 58 + k * 44, y + 45)
        cut(d, sb, BG, (70, 72, 80), 4)
        lock(d, (sb[0] + sb[2]) / 2 - 2, y + 27)
    return y + 62


def add_row(d, y, label, right, locked=False, focus=False):
    cut(d, (LX0, y, LX1, y + 44), TEAL if focus else ((22, 24, 30) if locked else BG), CYAN if focus else ((60, 62, 70) if locked else OFF), 8)
    if locked:
        lock(d, LX0 + 22, y + 22)
    else:
        text(d, (LX0 + 18, y + 22), "+", 18, True, DIM, anchor="lm")
    text(d, (LX0 + 42, y + 22), label, 16, True, OFF if locked else DIM, anchor="lm")
    text(d, (LX1 - 16, y + 22), right, 14, True, OFF if locked else CYAN, anchor="rm")
    return y + 52


def box(d):
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)


def gear_box(d, name, tier, sub, kind, col, stats, sockets, slots_line):
    box(d)
    text(d, (RX0 + 18, TOP + 14), name, 21, True)
    text(d, (RX0 + 18, TOP + 44), sub, 14, fill=DIM)
    y = TOP + 72
    cut(d, (RX0 + 12, y, RX1 - 12, y + 76), PLATE, STEEL, 8)
    cut(d, (RX0 + 22, y + 10, RX0 + 52, y + 40), BG, STEEL, 4)
    art(d, (RX0 + 24, y + 12, RX0 + 50, y + 38), kind, col)
    text(d, (RX0 + 62, y + 14), name, 16, True)
    tier_badge(d, RX0 + 78 + d.textlength(name, font=F(16, True)), y + 23, tier, 9)
    for i, (k, v) in enumerate(stats):
        cx = RX0 + 22 + (i % 2) * 290
        cy = y + 46 + (i // 2) * 0
        text(d, (cx, cy), k, 14, fill=DIM)
        text(d, (cx + 100, cy), v, 14, True)
    y += 86
    for s in sockets:
        cut(d, (RX0 + 12, y, RX1 - 12, y + 48), (22, 24, 30), (60, 62, 70), 8)
        lock(d, RX0 + 36, y + 24)
        text(d, (RX0 + 60, y + 8), "Augment socket", 15, True, OFF)
        text(d, (RX0 + 60, y + 28), s, 13, fill=OFF)
        y += 56
    text(d, (RX0 + 18, y + 6), slots_line, 16, True)


def skills_box(d, title, rows, lit, open_lines, empty="Empty skill slot"):
    """Y view: the lit gear's skills, numbered; the lit row open (as the Loadout's Skills tab)."""
    box(d)
    text(d, (RX0 + 18, TOP + 16), title, 17, True, DIM)
    y = TOP + 46
    for i, (name, sub, ep) in enumerate(rows):
        f = i == lit
        h = 44 + (len(open_lines) * 22 + 10 if f and name else 0)
        if name:
            cut(d, (RX0 + 12, y, RX1 - 12, y + h), TEAL if f else PLATE, CYAN if f else STEEL, 8)
        else:
            cut(d, (RX0 + 12, y, RX1 - 12, y + h), TEAL if f else BG, CYAN if f else (70, 72, 80), 8)
        cut(d, (RX0 + 22, y + 11, RX0 + 44, y + 33), TEAL if name and not f else (PLATE if f else BG), CYAN if name or f else OFF, 4)
        text(d, (RX0 + 33, y + 22), str(i + 1), 13, True, TXT if name or f else OFF, anchor="mm")
        if name:
            text(d, (RX0 + 56, y + 22), name, 17, True, anchor="lm")
            text(d, (RX0 + 70 + d.textlength(name, font=F(17, True)), y + 22), sub, 13, fill=TXT if f else DIM, anchor="lm")
            text(d, (RX1 - 26, y + 22), ep, 15, True, anchor="rm")
        else:
            text(d, (RX0 + 56, y + 22), empty, 16, fill=TXT if f else OFF, anchor="lm")
        if f and name:
            ly = y + 48
            for k, v in open_lines:
                text(d, (RX0 + 56, ly), k, 14, fill=DIM)
                text(d, (RX0 + 170, ly), v, 14, True)
                ly += 22
        y += h + 8


def generic_list(d, focus):
    y = head(d, TOP, "Cells used  1 of 5", "1 of 2 weapon entries · 0 of 1 adapter")
    y = gear_row(d, y, "Arming Sword", SW, focus=focus == 0)
    y = add_row(d, y, "Add weapon", VOID, locked=True, focus=focus == 1)
    y = add_row(d, y, "Add adapter", VOID, locked=True)
    y = head(d, y + 12, "Items", "1 of 10")
    y = gear_row(d, y, "Healing Draught", "Potion", WATER, sockets=0, tag="x2 · for this run", focus=focus == 2)
    add_row(d, y, "Add item", "starter items", focus=focus == 3)


SWORD = dict(name="Arming Sword", tier="E", sub="Sword stance", kind=SW, col=None,
             stats=[("Type", "Sword"), ("Power", "28")], sockets=["Opens in the run"], slots_line="Skill slots  2")


def screen_gear():
    im, d = canvas()
    top(d, 0, "Generic")
    generic_list(d, 0)
    gear_box(d, **SWORD)
    footer(d, [("Q / E", "Member"), ("A", "Change"), ("Y", "Skills"), ("B", "Back")])
    return im


def screen_skills():
    im, d = canvas()
    top(d, 0, "Generic")
    generic_list(d, 0)
    skills_box(d, "Skills  ·  1/2", [("Quick Strike", "one target", "8 EP"), (None, None, None)], 1, [])
    footer(d, [("Q / E", "Member"), ("A", "Pick skill 2"), ("Y", "Gear"), ("B", "Back")])
    return im


def screen_locked():
    im, d = canvas()
    top(d, 0, "Generic")
    generic_list(d, 1)
    box(d)
    text(d, (RX0 + 18, TOP + 14), "Add weapon", 21, True)
    text(d, (RX0 + 18, TOP + 44), "A second weapon entry", 14, fill=DIM)
    lock(d, (RX0 + RX1) / 2 - 4, 330, STEEL)
    text(d, ((RX0 + RX1) / 2, 372), "Not in the starting kit yet", 17, True, DIM, anchor="mm")
    text(d, ((RX0 + RX1) / 2, 400), "Opens with a Void Market upgrade.", 15, fill=DIM, anchor="mm")
    footer(d, [("Q / E", "Member"), ("B", "Back")])
    return im


def screen_resonator():
    im, d = canvas()
    top(d, 2, "Resonator", saved=False)
    y = head(d, TOP, "Cells used  2 of 5", "0 of 1 weapon entry · 2 of 5 adapters")
    y = gear_row(d, y, "Tide Band", "Adapter", WATER, focus=True)
    y = gear_row(d, y, "Plain Band", "Adapter")
    y = add_row(d, y, "Add adapter", "3 more · Void Market", locked=True)
    y = add_row(d, y, "Add weapon", VOID, locked=True)
    y = head(d, y + 12, "Items", "1 of 10")
    gear_row(d, y, "Ember Shard", "Crystal", FIRE, sockets=0, tag="x2 · for this run")
    gear_box(d, "Tide Band", "F", "Ring · Water", "Adapter", WATER, [("Type", "Ring"), ("Water Amp", "+1")],
             ["Opens in the run"], "Spell slots  1")
    footer(d, [("Q / E", "Member"), ("A", "Change"), ("Y", "Spells"), ("B", "Back")])
    return im


def screen_refractor():
    im, d = canvas()
    top(d, 1, "Caster")
    y = head(d, TOP, "Cells used  0 of 5", "innate · no gear needed")
    y = gear_row(d, y, "Innate", "Crystal", DK, focus=True, sockets=0, tag="Darkness")
    y = add_row(d, y, "Add weapon or adapter", VOID, locked=True)
    skills_box(d, "Spells  ·  2/3", [("Shade Bolt", "one foe", "8 EP"),
                                                ("Gloom Ward", "one ally", "10 EP"), (None, None, None)], 0,
               [("Power", "35"), ("Targets", "One foe"), ("Buildup", "Darkness 15")], "Empty spell slot")
    footer(d, [("Q / E", "Member"), ("A", "Change"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_gear(), HERE, "1_gear.png")
    save(screen_skills(), HERE, "2_skills_y.png")
    save(screen_locked(), HERE, "3_locked_add.png")
    save(screen_resonator(), HERE, "4_resonator.png")
    save(screen_refractor(), HERE, "5_refractor_innate.png")
    print("ok")
