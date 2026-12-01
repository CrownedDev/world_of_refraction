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

art, lock, slot, section = kv4.art, kv4.lock, kv4.slot, kv4.section
middle_grid, middle_picks, details = kv4.middle_grid, kv4.middle_picks, kv4.details
LX0, LX1, MX0, MX1, TOP, BOTTOM = kv4.LX0, kv4.LX1, kv4.MX0, kv4.MX1, kv4.TOP, kv4.BOTTOM
RX0, RX1 = kv4.RX0, kv4.RX1
SW, AX, BW, WATER, FIRE, EARTH = kv4.SW, kv4.AX, kv4.BW, kv4.WATER, kv4.FIRE, kv4.EARTH
CELLS = 5  # starting budget (D-287); the Void Market buff adds cells (Crown, 2026-12-01)


def top(d, member, cls, cells=None, saved=True):
    """v4's top without the cells strip: cells now sit on the Gear line (Crown)."""
    x = tabs(d, 48, 30, kv4.MEMBERS, member, lead="Q")
    text(d, (x + 4, 37), "E", 16, True, CYAN)
    d.text((48, 84), "Starting equipment", font=T(30), fill=TXT)
    text(d, (48 + d.textlength("Starting equipment", font=T(30)) + 16, 100), cls, 17, True, DIM)
    text(d, (RX1, 34), "Saved: every trial starts with this." if saved else "Not set: trials start on the class equipment.",
         15, True, GOOD if saved else WARN, anchor="ra")


def gear_head(d, y, cells):
    text(d, (LX0, y), "Gear", 15, True, DIM)
    px = LX1 - CELLS * 18 + 4
    text(d, (px - 10, y + 8), "Cells", 13, True, DIM, anchor="rm")
    for i in range(CELLS):
        c = CYAN if i < cells else None
        d.regular_polygon((px + 6 + i * 18, y + 8, 6), 4, rotation=45, fill=c, outline=None if c else STEEL)
    return y + 22


def add_gear(d, y, sub=None, focus=False):
    """Open while cells are left: any gear (weapon, adapter...) costs its cells."""
    cut(d, (LX0, y, LX1, y + 44), TEAL if focus else BG, CYAN if focus else OFF, 8)
    text(d, (LX0 + 16, y + 12), "+  Add gear", 15, True, DIM)
    if sub:
        text(d, (LX1 - 14, y + 14), sub, 13, fill=DIM, anchor="ra")
    return y + 52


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
    y = gear_head(d, TOP, 2)
    y = set_entry(d, y, focus == 0)
    y = add_gear(d, y, focus=focus == 1)
    y = section(d, y + 6, "Items", "1 of 2 slots")
    y = entry(d, y, "Healing Draught", "Potion", WATER, sub="x2 of max 3 · from your inventory", sockets=0, focus=focus == 3)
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


# Every skill the set gives (sword, shield, the crystal's element); picked ones carry their skill-slot number.
SET_SKILLS = [dict(kind=SW, tier="F", n=1), dict(kind=SW, tier="F"), dict(kind=SW, tier="E"),
              dict(kind="Shield", tier="F", n=2), dict(kind="Shield", tier="F"),
              dict(kind="Crystal", col=FIRE, tier="F", n=3), dict(kind="Crystal", col=FIRE, tier="F")]


def mid_tabs(d, labels, lit, filled):
    """LB / RB cycle the set's slots (gear view) or its skill slots (skills view). Empty ones are dim."""
    text(d, (MX0 + 18, TOP + 63), "LB", 14, True, CYAN, anchor="lm")
    text(d, (MX1 - 18, TOP + 63), "RB", 14, True, CYAN, anchor="rm")
    x, w = MX0 + 48, (MX1 - MX0 - 96 - 6 * (len(labels) - 1)) / len(labels)
    for i, lab in enumerate(labels):
        f = i == lit
        cut(d, (x, TOP + 48, x + w, TOP + 78), TEAL if f else (PLATE if filled[i] else BG), CYAN if f else (STEEL if filled[i] else OFF), 5)
        text(d, (x + w / 2, TOP + 63), lab, 12, True, TXT if f or filled[i] else OFF, anchor="mm")
        x += w + 6


def set_middle(d, title_r, labels, lit, filled, items, focus_i, note):
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "Arming Sword + Plain Shield", 17, True)
    text(d, (MX1 - 16, TOP + 16), title_r, 13, True, DIM, anchor="ra")
    mid_tabs(d, labels, lit, filled)
    kv4.grid_tiles(d, MX0 + 22, TOP + 96, items, focus_i, rows=4)
    wrap(d, (MX0 + 18, BOTTOM - 40), note, MX1 - MX0 - 36, 14, DIM, gap=4)


GEAR_TABS = ["Main hand", "Off hand", "Augment", "Augment"]
SKILL_TABS = ["Skill 1", "Skill 2", "Skill 3", "Skill 4"]


def mini_row(d, x0, x1, y, lead, name, kind=None, col=None, right=None, empty=False):
    cut(d, (x0, y, x1, y + 34), BG if empty else PLATE, OFF if empty else STEEL, 5)
    if kind:
        cut(d, (x0 + 6, y + 4, x0 + 32, y + 30), BG, STEEL, 3)
        art(d, (x0 + 8, y + 6, x0 + 30, y + 28), kind, col)
    else:
        cut(d, (x0 + 6, y + 6, x0 + 28, y + 28), TEAL if lead.isdigit() and not empty else BG, CYAN if not empty else OFF, 3)
        text(d, (x0 + 17, y + 17), lead, 12, True, TXT if not empty else OFF, anchor="mm")
    nx = x0 + 42
    if kind:
        text(d, (nx, y + 17), lead, 12, fill=DIM, anchor="lm")
        nx += 88
    text(d, (nx, y + 17), name, 14, True, OFF if empty else TXT, anchor="lm")
    if right:
        text(d, (x1 - 10, y + 17), right, 13, True, OFF if empty else DIM, anchor="rm")
    return y + 40


# ---- 0: the entries overview (B from the gear or skills view lands here). The cursor is on the left; the middle shows
#         what the lit entry holds (pieces, then skill slots), the right the whole set's numbers.
def screen_overview():
    im, d = canvas()
    top(d, 0, "Generic")
    generic_list(d, 0)
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "In this set", 17, True)
    x0, x1, y = MX0 + 18, MX1 - 18, TOP + 46
    for lead, name, kind, col in (("Main hand", "Arming Sword", SW, None), ("Off hand", "Plain Shield", "Shield", None),
                                  ("Augment", "Ember Crystal", "Crystal", FIRE)):
        y = mini_row(d, x0, x1, y, lead, name, kind, col)
    y = mini_row(d, x0, x1, y, "+", "Augment socket empty", empty=True)
    text(d, (x0, y + 8), "Skills", 15, True, DIM)
    text(d, (x1, y + 10), "3 / 4", 13, True, DIM, anchor="ra")
    y += 32
    for n, (sname, src, ep) in enumerate(PICKS, 1):
        y = mini_row(d, x0, x1, y, str(n), sname + "   " + src, right=ep)
    mini_row(d, x0, x1, y, "4", "Empty skill slot", empty=True)
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)
    text(d, (RX0 + 18, TOP + 14), "Arming Sword + Plain Shield", 17, True)
    text(d, (RX0 + 18, TOP + 40), "Sword and shield · Fire", 14, fill=DIM)
    y = TOP + 76
    for k, v in (("Power", "28"), ("Guard", "12"), ("Scaling", "Body D"), ("Element", "Fire"), ("Cells", "2 of 5"),
                 ("Skills", "3 of 4")):
        text(d, (RX0 + 18, y), k, 15, fill=DIM)
        text(d, (RX1 - 18, y), v, 15, True, anchor="ra")
        y += 28
    d.line((RX0 + 18, y + 4, RX1 - 18, y + 4), fill=(52, 54, 62))
    wrap(d, (RX0 + 18, y + 16), "A: select it to change its pieces and skills.", RX1 - RX0 - 36, 14, DIM, gap=4)
    footer(d, [("Q / E", "Member"), ("↑↓", "Entry"), ("A", "Select")])
    return im


# ---- 1: A on the set: its pieces sit in the middle. LB / RB cycle Main hand, Off hand, the augment sockets; the grid
#         holds that slot's choices (ticked: in the set). Right: the piece under the cursor.
def screen_gear():
    im, d = canvas()
    top(d, 0, "Generic")
    generic_list(d, 0)
    set_middle(d, "2 cells", GEAR_TABS, 0, [True, True, True, False], kv4.WEAPONS, 0,
               "A puts the piece in this slot. Y: the set's skills.")
    details(d, "Arming Sword", "E", "Main hand · Sword · one hand", SW, None,
            [("Power", "28"), ("Scaling", "Body D"), ("Speed", "Normal"), ("Cells", "1")], "A plain soldier's blade.")
    footer(d, [("LB / RB", "Slot"), ("←→↑↓", "Piece"), ("A", "Put in"), ("Y", "Skills"), ("B", "Back")])
    return im


# ---- 2: Y: the set's skill slots. LB / RB cycle Skill 1, 2, 3...; empty slots show dim. The grid holds every skill the
#         whole set gives; numbered ones already sit in that slot. Right: the skill under the cursor.
def screen_skills():
    im, d = canvas()
    top(d, 0, "Generic")
    generic_list(d, 0)
    set_middle(d, "3 / 4 skills", SKILL_TABS, 3, [True, True, True, False], SET_SKILLS, 6,
               "Skill 4 is empty. A puts the skill here; on a numbered one, A swaps it in.")
    details(d, "Cinder Guard", "F", "Fire skill · from Ember Crystal", "Crystal", FIRE,
            [("EP", "10"), ("Effect", "Fire Ward 15"), ("Targets", "Self")], "A burst of heat that turns the next blow.",
            note="A: put in as Skill 4")
    footer(d, [("LB / RB", "Skill slot"), ("←→↑↓", "Skill"), ("A", "Put in"), ("Y", "Gear"), ("B", "Back")])
    return im


def overview_panels(d, title, sub, pieces, picks, slots, stats, word="Skills", hint="A: select it to change its pieces and skills."):
    """The overview's middle (what the lit entry holds, then its numbered slots) and right (its numbers).
    No pieces (the Caster): the middle is just the numbered slots, headed by the word."""
    panel(d, (MX0, TOP, MX1, BOTTOM))
    x0, x1, y = MX0 + 18, MX1 - 18, TOP + 46
    if pieces:
        text(d, (MX0 + 18, TOP + 14), "In this set", 17, True)
        for lead, name, kind, col in pieces:
            y = mini_row(d, x0, x1, y, lead, name, kind, col) if kind else mini_row(d, x0, x1, y, "+", name, empty=True)
        text(d, (x0, y + 8), word, 15, True, DIM)
        text(d, (x1, y + 10), "%d / %d" % (len(picks), slots), 13, True, DIM, anchor="ra")
        y += 32
    else:
        text(d, (MX0 + 18, TOP + 14), word, 17, True)
        text(d, (x1, TOP + 16), "%d / %d" % (len(picks), slots), 13, True, DIM, anchor="ra")
    for n, (sname, src, ep) in enumerate(picks, 1):
        y = mini_row(d, x0, x1, y, str(n), sname + ("   " + src if src else ""), right=ep)
    for n in range(len(picks) + 1, slots + 1):
        y = mini_row(d, x0, x1, y, str(n), "Empty %s slot" % word.lower()[:-1], empty=True)
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)
    text(d, (RX0 + 18, TOP + 14), title, 17, True)
    text(d, (RX0 + 18, TOP + 40), sub, 14, fill=DIM)
    y = TOP + 76
    for k, v in stats:
        text(d, (RX0 + 18, y), k, 15, fill=DIM)
        text(d, (RX1 - 18, y), v, 15, True, anchor="ra")
        y += 28
    d.line((RX0 + 18, y + 4, RX1 - 18, y + 4), fill=(52, 54, 62))
    wrap(d, (RX0 + 18, y + 16), hint, RX1 - RX0 - 36, 14, DIM, gap=4)


# ---- 4: Resonator, redrawn to the approved overview (2026-12-01): each ring is a set; its spells are the set's
#         numbered slots (Y in the set flips to them, as 2_skills). Same keys as the Generic.
def screen_resonator():
    im, d = canvas()
    top(d, 2, "Resonator", saved=False)
    y = gear_head(d, TOP, 2)
    y = entry(d, y, "Tide Band", "Adapter", WATER, sub="Ring · Water", focus=True, count="Spells 1/2")
    y = entry(d, y, "Plain Band", "Adapter", None, sub="Ring · no crystal", count="Spells 0/1")
    y = add_gear(d, y)
    y = section(d, y + 6, "Items", "1 of 2 slots")
    entry(d, y, "Ember Shard", "Crystal", FIRE, sub="x2 of max 3 · from your inventory")
    overview_panels(d, "Tide Band", "Ring · Water",
                    [("Ring", "Tide Band", "Adapter", WATER), ("Crystal", "Tide Crystal", "Crystal", WATER)],
                    [("Splash", "Water", "8 EP")], 2,
                    [("Water Amp", "+1"), ("Element", "Water"), ("Cells", "2 of 5"), ("Spells", "1 of 2")], "Spells",
                    "A: select it to change its crystal and spells.")
    footer(d, [("Q / E", "Member"), ("↑↓", "Entry"), ("A", "Select")])
    return im


# ---- 5: Refractor (Caster), redrawn to the approved overview: Innate always sits at the top of Gear (Crown); its
#         spells are the numbered slots. Casters bring no gear or items (the rows say why).
def screen_refractor():
    im, d = canvas()
    dk = ELEMENT["Darkness"]
    top(d, 1, "Caster")
    y = gear_head(d, TOP, 0)
    y = entry(d, y, "Innate: Darkness", "Crystal", dk, sub="Cast from within", focus=True, count="Skills 2/3")
    y = entry(d, y, "+ Add gear", locked="Casters cast innate: no gear needed")
    y = section(d, y + 6, "Items", "none")
    entry(d, y, "Items", locked="Casters carry no items")
    overview_panels(d, "Innate", "Darkness · the Caster's own element",
                    [],
                    [("Shade Bolt", "", "8 EP"), ("Gloom Ward", "", "10 EP")], 3,
                    [("Element", "Darkness"), ("Cells", "0 of 5"), ("Skills", "2 of 3")], "Skills",
                    "A: select it to pick its skills (the skills view, as the Generic's).")
    footer(d, [("Q / E", "Member"), ("↑↓", "Entry"), ("A", "Select")])
    return im


# ---- 6: Broken Darkness (draft, 2026-12-01): a Darkness pool (Innate, the base) plus one pool per element it can
#         absorb (Fire, Water, Earth, Wind, Light, Lightning, Void; not Reality), up to 6 skills each, all sharing one
#         skill budget of 48 (BrokenDarkness.md:386-407, BD_SPELL_BUDGET, MAX_EQUIPPED_SLOT_POOL). No gear, no items.
BD_POOLS = [("Darkness", 2), ("Fire", 1), ("Water", 0), ("Earth", 0), ("Wind", 0), ("Light", 0), ("Lightning", 0), ("Void", 0)]
BD_SKILLS = {"Fire": [("Ember Lash", "6 EP")]}


def chevron(d, cx, cy, up, col):
    w = 8
    pts = [(cx - w, cy + 4), (cx + w, cy + 4), (cx, cy - 5)] if up else [(cx - w, cy - 4), (cx + w, cy - 4), (cx, cy + 5)]
    d.polygon(pts, fill=col)


def element_dropdown(d, x0, x1, y, lit, opened):
    """The middle's element picker, drawn as a real drop-down: a small "Element" label, a sunken field with the
    chosen pool, and a separate chevron button on its right (with the X prompt). Open, a list hangs from the field,
    with a shadow, over the skill rows."""
    el = BD_POOLS[lit][0]
    text(d, (x0, y), "Element", 13, True, DIM)
    fy = y + 20
    field = (x0, fy, x1, fy + 42)
    d.rectangle(field, fill=(8, 9, 13), outline=CYAN if opened else STEEL, width=2)
    d.regular_polygon((x0 + 22, fy + 21, 8), 6, fill=ELEMENT[el])
    text(d, (x0 + 40, fy + 21), el, 17, True, anchor="lm")
    text(d, (x1 - 60, fy + 21), "%d / 6" % BD_POOLS[lit][1], 13, True, DIM, anchor="rm")
    btn = (x1 - 44, fy + 2, x1 - 2, fy + 40)
    d.rectangle(btn, fill=TEAL if opened else STEEL)
    chevron(d, (btn[0] + btn[2]) / 2, (btn[1] + btn[3]) / 2, opened, TXT)
    d.ellipse((x1 - 56, fy - 9, x1 - 36, fy + 11), fill=(70, 110, 220), outline=(20, 22, 30))
    text(d, (x1 - 46, fy + 1), "X", 11, True, anchor="mm")
    y = field[3] + 8
    if not opened:
        return y, None
    lb = (x0, field[3], x1, field[3] + len(BD_POOLS) * 34 + 8)
    d.rectangle((lb[0] + 6, lb[1] + 6, lb[2] + 6, lb[3] + 6), fill=(4, 4, 6))
    d.rectangle(lb, fill=(20, 22, 30), outline=CYAN, width=2)
    ry = lb[1] + 4
    for i, (e, n) in enumerate(BD_POOLS):
        if i == lit:
            d.rectangle((x0 + 4, ry, x1 - 4, ry + 30), fill=TEAL)
            text(d, (x0 + 14, ry + 15), "▸", 14, True, anchor="lm")
        d.regular_polygon((x0 + 34, ry + 15, 6), 6, fill=ELEMENT[e])
        text(d, (x0 + 50, ry + 15), e + ("  (base)" if i == 0 else ""), 14, True, anchor="lm")
        text(d, (x1 - 16, ry + 15), "%d / 6" % n, 13, True, DIM if n == 0 else TXT, anchor="rm")
        ry += 34
    return y, lb


def screen_broken_darkness(opened=False):
    im, d = canvas()
    dk = ELEMENT["Darkness"]
    top(d, 1, "Caster · Broken Darkness")
    text(d, (LX0, TOP), "Gear", 15, True, DIM)
    text(d, (LX1, TOP + 2), "Budget 18 / 48", 13, True, DIM, anchor="ra")
    y = entry(d, TOP + 22, "Innate: Darkness", "Crystal", dk, sub="Broken Darkness · 8 skill pools", focus=True,
              count="Skills 3")
    y = entry(d, y, "+ Add gear", locked="Casters cast innate: no gear needed")
    y = section(d, y + 6, "Items", "none")
    entry(d, y, "Items", locked="Casters carry no items")
    panel(d, (MX0, TOP, MX1, BOTTOM))
    x0, x1 = MX0 + 18, MX1 - 18
    text(d, (x0, TOP + 14), "Skills", 17, True)
    y = TOP + 44
    picks = BD_SKILLS["Fire"]
    sy = y + 70
    for n in range(1, 7):
        if n <= len(picks):
            sy = mini_row(d, x0, x1, sy, str(n), picks[n - 1][0], right=picks[n - 1][1])
        else:
            sy = mini_row(d, x0, x1, sy, str(n), "Empty skill slot", empty=True)
    element_dropdown(d, x0, x1, y, 1, opened)  # drawn last so the open list sits over the skill rows
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)
    text(d, (RX0 + 18, TOP + 14), "Fire pool", 17, True)
    text(d, (RX0 + 18, TOP + 40), "Castable while Fire is absorbed", 14, fill=DIM)
    yy = TOP + 76
    for k, v in (("Element", "Fire"), ("Skills", "1 of 6"), ("Budget used", "4 of 48")):
        text(d, (RX0 + 18, yy), k, 15, fill=DIM)
        text(d, (RX1 - 18, yy), v, 15, True, anchor="ra")
        yy += 28
    d.line((RX0 + 18, yy + 4, RX1 - 18, yy + 4), fill=(52, 54, 62))
    wrap(d, (RX0 + 18, yy + 16), "Parry or block a Fire hit to absorb it: this pool becomes the one you cast from.",
         RX1 - RX0 - 36, 14, DIM, gap=4)
    footer(d, [("↑↓", "Element"), ("A", "Choose"), ("B", "Close")] if opened else
           [("X", "Element"), ("↑↓", "Skill"), ("A", "Put in"), ("B", "Back")])
    return im

if __name__ == "__main__":
    save(screen_overview(), HERE, "0_overview.png")
    save(screen_broken_darkness(), HERE, "6_broken_darkness.png")
    save(screen_broken_darkness(True), HERE, "6b_broken_darkness_elements.png")
    save(screen_gear(), HERE, "1_gear.png")
    save(screen_skills(), HERE, "2_skills.png")
    save(screen_resonator(), HERE, "4_resonator.png")
    save(screen_refractor(), HERE, "5_refractor.png")
    print("ok")
