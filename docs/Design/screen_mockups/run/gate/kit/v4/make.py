"""The Gate's Starting kit, v4 (Crown, 2026-12-01: "mirror loadout"). The left list is the class's real loadout slots
(as the Loadout screen, menus/loadout/v4): slots the kit fills are open, the rest are shown locked with how they open.
Cells as on the Loadout screen (D-287 costs, LOADOUT_TOTAL_BUDGET 5). v3's flow stays: a weapon or ring slot lit, the
middle is its grid; Y flips the middle to that piece's skills / spells (piece on top, numbered picks); B back.
What the kit fills (D-288): Generic 1 weapon + 2 skills + items; Resonator 2 rings + items (ring spells: default
below, Crown to confirm); Caster 3 innate spells. Names are stand-ins. Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("lv4", os.path.join(HERE, "..", "..", "..", "..", "menus", "loadout", "v4", "make.py"))
lv4 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(lv4)
from wor_ui import *  # noqa: E402,F401,F403

art, tile, empty_tile, check_corner, lock = lv4.art, lv4.tile, lv4.empty_tile, lv4.check_corner, lv4.lock

TOP, BOTTOM = 134, 660
LX0, LX1 = 48, 448
MX0, MX1 = 466, 878
RX0, RX1 = 896, 1232
MEMBERS = ["You", "Broken Darkness Lord", "Water Lord"]
SW, AX, BW = "Sword", "Axe", "Bow"
WATER, FIRE, EARTH, DK = ELEMENT["Water"], ELEMENT["Fire"], ELEMENT["Earth"], ELEMENT["Darkness"]
VOID = "Unlock at the Void Market"


def top(d, member, cls, cells, saved=True):
    x = tabs(d, 48, 30, MEMBERS, member, lead="Q")
    text(d, (x + 4, 37), "E", 16, True, CYAN)
    d.text((48, 84), "Starting kit", font=T(30), fill=TXT)
    text(d, (290, 100), cls, 17, True, DIM)
    text(d, (RX1, 34), "Saved: every trial starts with this." if saved else "Not set: trials start on the class kit.",
         15, True, GOOD if saved else WARN, anchor="ra")
    px = RX1 - 5 * 22
    text(d, (px - 12, 92), "Cells", 15, True, DIM, anchor="rm")
    for i in range(5):
        c = CYAN if i < cells else None
        d.regular_polygon((px + 10 + i * 22, 92, 8), 4, rotation=45, fill=c, outline=None if c else STEEL)


def section(d, y, head, right=None):
    text(d, (LX0, y), head, 15, True, DIM)
    if right:
        text(d, (LX1, y), right, 13, fill=OFF, anchor="ra")
    return y + 22


def slot(d, y, label, piece=None, kind=None, col=None, sub=None, focus=False, locked=None, picks=None):
    """One loadout slot. piece: filled; locked: greyed with how it opens; picks: numbered skills under it."""
    h = 46 + (20 * len(picks) + 4 if picks else 0)
    box = (LX0, y, LX1, y + h)
    if focus:
        cut(d, box, TEAL, CYAN, 6)
    elif locked:
        cut(d, box, (22, 24, 30), (52, 54, 62), 6)
    else:
        cut(d, box, PLATE if piece else BG, STEEL if piece else (70, 72, 80), 6)
    ib = (LX0 + 6, y + 4, LX0 + 44, y + 42)
    cut(d, ib, BG, OFF if (locked or not piece) else STEEL, 5)
    if piece:
        art(d, (ib[0] + 3, ib[1] + 3, ib[2] - 3, ib[3] - 3), kind, col)
        text(d, (ib[2] + 10, y + 5), piece, 16, True)
        text(d, (ib[2] + 10, y + 25), sub or label, 13, fill=TXT if focus else DIM)
    elif locked:
        lock(d, (ib[0] + ib[2]) / 2 - 2, y + 20)
        text(d, (ib[2] + 10, y + 5), label, 16, True, OFF)
        text(d, (ib[2] + 10, y + 25), locked, 13, fill=OFF)
    else:
        text(d, ((ib[0] + ib[2]) / 2, y + 23), "+", 20, True, OFF, anchor="mm")
        text(d, (ib[2] + 10, y + 5), label, 16, True, TXT if focus else DIM)
        text(d, (ib[2] + 10, y + 25), sub or "", 13, fill=TXT if focus else OFF)
    sy = y + 46
    for n, s in enumerate(picks or [], 1):
        cut(d, (ib[2] + 10, sy, ib[2] + 28, sy + 18), TEAL if s else BG, CYAN if s else OFF, 3)
        text(d, (ib[2] + 19, sy + 9), str(n), 12, True, TXT if s else OFF, anchor="mm")
        text(d, (ib[2] + 36, sy + 9), s or "empty", 14, bool(s), (TXT if focus else DIM) if s else OFF, anchor="lm")
        sy += 20
    if focus:
        d.polygon([(LX1 + 2, y + 15), (LX1 + 12, y + 23), (LX1 + 2, y + 31)], fill=CYAN)
    return y + h + 6


def number_badge(d, box, n):
    cut(d, (box[2] - 24, box[1] + 2, box[2] - 2, box[1] + 24), TEAL, CYAN, 4)
    text(d, (box[2] - 13, box[1] + 13), str(n), 14, True, anchor="mm")


def grid_tiles(d, x, y, items, focus_i, rows=4, cols=5, cell=66, gap=10):
    for i in range(cols * rows):
        r, c = divmod(i, cols)
        b = (x + c * (cell + gap), y + r * (cell + gap), x + c * (cell + gap) + cell, y + r * (cell + gap) + cell)
        if i >= len(items):
            empty_tile(d, b)
            continue
        it = items[i]
        tile(d, b, it["kind"], it.get("tier"), it.get("count", 1), it.get("col"), it.get("worn", False), it.get("locked", False), i == focus_i)
        if it.get("n"):
            number_badge(d, b, it["n"])


def legend(d, note):
    wrap(d, (MX0 + 18, BOTTOM - 72), note, MX1 - MX0 - 36, 14, DIM, gap=4)
    ly = BOTTOM - 18
    check_corner(d, MX0 + 18, ly - 9, 14)
    text(d, (MX0 + 38, ly), "in the kit", 13, fill=OFF, anchor="lm")
    lock(d, MX0 + 128, ly - 3)
    text(d, (MX0 + 140, ly), "already picked elsewhere", 13, fill=OFF, anchor="lm")


def middle_grid(d, title_l, title_r, items, focus_i, note):
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), title_l, 17, True)
    text(d, (MX1 - 16, TOP + 16), title_r, 13, True, DIM, anchor="ra")
    grid_tiles(d, MX0 + 22, TOP + 52, items, focus_i)
    legend(d, note)


def middle_picks(d, title_l, piece, kind, col, items, focus_i, picked, slots, note):
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), title_l, 17, True)
    text(d, (MX1 - 16, TOP + 16), "%d / %d picked" % (picked, slots), 13, True, DIM, anchor="ra")
    cut(d, (MX0 + 18, TOP + 46, MX1 - 18, TOP + 100), TEAL, CYAN, 8)
    cut(d, (MX0 + 24, TOP + 51, MX0 + 68, TOP + 95), BG, STEEL, 5)
    art(d, (MX0 + 29, TOP + 56, MX0 + 63, TOP + 90), kind, col)
    text(d, (MX0 + 80, TOP + 73), piece, 16, True, anchor="lm")
    grid_tiles(d, MX0 + 22, TOP + 118, items, focus_i, rows=3)
    legend(d, note)


def details(d, name, tier, type_line, kind, col, stats, blurb, note=None, note_col=CYAN):
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)
    text(d, (RX0 + 18, TOP + 14), name, 21, True)
    if tier:
        tier_badge(d, RX0 + 34 + d.textlength(name, font=F(21, True)), TOP + 26, tier, 11)
    text(d, (RX0 + 18, TOP + 44), type_line, 14, fill=DIM)
    pic = (RX0 + 18, TOP + 70, RX1 - 18, TOP + 200)
    cut(d, pic, BG, STEEL, 10)
    cx = (pic[0] + pic[2]) / 2
    if kind:
        art(d, (cx - 58, pic[1] + 6, cx + 58, pic[3] - 6), kind, col)
    else:
        lock(d, cx - 4, (pic[1] + pic[3]) / 2, STEEL)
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


def generic_left(d, focus, picks=("Quick Strike", "Heavy Attack")):
    y = section(d, TOP, "Weapon set", "1 of 2")
    y = slot(d, y, "Main hand", "Arming Sword", SW, sub="Sword · 2 skill slots", focus=focus == 0, picks=list(picks))
    y = slot(d, y, "Off hand", locked=VOID, focus=focus == 1)
    y = slot(d, y, "Augment socket", locked="Found in the trial")
    y = section(d, y + 6, "Adapter")
    y = slot(d, y, "Adapter", locked="Found in the trial")
    y = section(d, y + 6, "Items", "1 of 10")
    y = slot(d, y, "Item", "Healing Draught", "Potion", WATER, sub="x2 · for this run", focus=focus == 2)
    slot(d, y, "Add item", sub="Starter items", focus=focus == 3)


WEAPONS = [dict(kind=SW, tier="E", worn=True), dict(kind=AX, tier="E"), dict(kind=BW, tier="E"), dict(kind="Shield", tier="E")]


def screen_generic_weapon():
    im, d = canvas()
    top(d, 0, "Generic", 1)
    generic_left(d, 0)
    middle_grid(d, "Main hand", "4 in the starter list", WEAPONS, 0, "Y: this weapon's skills.")
    details(d, "Arming Sword", "E", "Sword · one hand", SW, None,
            [("Power", "28"), ("Scaling", "Body D"), ("Speed", "Normal"), ("Skill slots", "2"), ("Cells", "1")],
            "A plain soldier's blade. A new weapon keeps only the skills it can use.")
    footer(d, [("Q / E", "Member"), ("↑↓", "Slot"), ("A", "Pick"), ("Y", "Skills"), ("B", "Back")])
    return im


def screen_generic_skills():
    im, d = canvas()
    top(d, 0, "Generic", 1)
    generic_left(d, 0, ("Quick Strike", None))
    items = [dict(kind=SW, tier="F", n=1), dict(kind=SW, tier="F"), dict(kind=SW, tier="E"), dict(kind=SW, tier="E")]
    middle_picks(d, "Skills", "Arming Sword", SW, None, items, 1, 1, 2, "Pick in the order you want them; A on a numbered one takes it out.")
    details(d, "Heavy Attack", "F", "Sword skill · one target", SW, None,
            [("EP", "14"), ("Power", "55"), ("Targets", "One")], "A slow, two-handed blow.", note="A: put in as 2")
    footer(d, [("Q / E", "Member"), ("A", "Pick"), ("B", "Weapons")])
    return im


def screen_generic_locked():
    im, d = canvas()
    top(d, 0, "Generic", 1)
    generic_left(d, 1)
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), "Off hand", 17, True)
    lock(d, (MX0 + MX1) / 2 - 4, 330, STEEL)
    text(d, ((MX0 + MX1) / 2, 370), "Not in the starting kit yet", 17, True, DIM, anchor="mm")
    text(d, ((MX0 + MX1) / 2, 398), VOID + ".", 15, fill=DIM, anchor="mm")
    details(d, "Off hand", None, "Locked slot", None, None, [("Opens with", "a Void Market upgrade")],
            "A second weapon of the same type. The run can still find gear for this slot.")
    footer(d, [("Q / E", "Member"), ("↑↓", "Slot"), ("B", "Back")])
    return im


def screen_resonator():
    im, d = canvas()
    top(d, 2, "Resonator", 2, saved=False)
    y = section(d, TOP, "Weapon")
    y = slot(d, y, "Weapon", locked="Found in the trial")
    y = section(d, y + 6, "Rings", "2 of 5")
    y = slot(d, y, "Ring 1", "Tide Band", "Adapter", WATER, sub="Ring · Water · 1 spell slot", focus=True, picks=["Splash"])
    y = slot(d, y, "Ring 2", "Plain Band", "Adapter", None, sub="Ring · 1 spell slot", picks=[None])
    y = slot(d, y, "Ring 3 to 5", locked=VOID)
    y = section(d, y + 6, "Items", "1 of 10")
    slot(d, y, "Item", "Ember Shard", "Crystal", FIRE, sub="Crystal · x2 · for this run")
    rings = [dict(kind="Adapter", col=WATER, tier="F", worn=True), dict(kind="Adapter", tier="F", worn=True), dict(kind="Adapter", col=EARTH, tier="F")]
    middle_grid(d, "Ring 1", "3 in the starter list", rings, 0, "Y: this ring's spells.")
    details(d, "Tide Band", "F", "Ring · Water", "Adapter", WATER,
            [("Spell slots", "1"), ("Water Amp", "+1"), ("Cells", "1")], "A cold band that hums near water.")
    footer(d, [("Q / E", "Member"), ("↑↓", "Slot"), ("A", "Pick"), ("Y", "Spells"), ("B", "Back")])
    return im


def screen_caster():
    im, d = canvas()
    top(d, 1, "Caster", 0)
    y = section(d, TOP, "Gear")
    y = slot(d, y, "Weapon or adapter", locked="Casters cast innate: no gear needed")
    y = section(d, y + 6, "Innate spells", "2 of 3")
    slot(d, y, "Innate spells", "Darkness", "Crystal", DK, sub="Innate · 3 places", focus=True, picks=["Shade Bolt", "Gloom Ward", None])
    items = [dict(kind="Crystal", col=DK, tier="F", n=1), dict(kind="Crystal", col=DK, tier="F", n=2),
             dict(kind="Crystal", col=DK, tier="F"), dict(kind="Crystal", col=DK, tier="E")]
    middle_picks(d, "Innate spells", "Darkness", "Crystal", DK, items, 2, 2, 3, "Casters carry no items.")
    details(d, "Night Veil", "F", "Darkness spell · all foes", "Crystal", DK,
            [("EP", "12"), ("Effect", "Blind 1 turn")], "Shadow falls over the field.", note="A: put in as 3")
    footer(d, [("Q / E", "Member"), ("A", "Pick"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_generic_weapon(), HERE, "1_generic_weapon.png")
    save(screen_generic_skills(), HERE, "2_generic_skills.png")
    save(screen_generic_locked(), HERE, "3_generic_locked_slot.png")
    save(screen_resonator(), HERE, "4_resonator_rings.png")
    save(screen_caster(), HERE, "5_caster_spells.png")
    print("ok")
