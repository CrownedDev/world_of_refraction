"""The Gate's Starting kit page (D-288), 2026-12-01, in the loadout v5 look. Replaces the plain text page
UGateKitWidget (Public/UI/Trial/GateKitWidget.h). Same behaviour as the code: Q / E member, Up / Down row,
Left / Right changes the row and saves at once (UGateKitWidget::ChangeRow, WoRGateKit::StepRow). Rows by class
(GateKitModel.cpp:36-64): Generic weapon + 2 skills + items; Resonator 2 rings + items; Caster 3 spells, no items.
Item rows: one per pick plus "+ Add item" (STARTER_ITEM_COUNT 2 each). Piece names are stand-ins.
Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("lv4", os.path.join(HERE, "..", "..", "..", "menus", "loadout", "v4", "make.py"))
lv4 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(lv4)
from wor_ui import *  # noqa: E402,F401,F403  (the kit, on the path after v4's import)

art, tile, empty_tile, check_corner, lock = lv4.art, lv4.tile, lv4.empty_tile, lv4.check_corner, lv4.lock

TOP, BOTTOM = 134, 660
LX0, LX1 = 48, 448      # left: the kit's rows
MX0, MX1 = 466, 878     # middle: the lit row's choices
RX0, RX1 = 896, 1232    # right: the focused choice's details
MEMBERS = ["You", "Broken Darkness Lord", "Water Lord"]


def top(d, member, saved=True):
    x = tabs(d, 48, 30, MEMBERS, member, lead="Q")
    text(d, (x + 4, 37), "E", 16, True, CYAN)
    d.text((48, 84), "Starting kit", font=T(30), fill=TXT)
    if saved:
        text(d, (RX1, 50), "Saved", 18, True, GOOD, anchor="ra")
        text(d, (RX1, 76), "Every trial starts with this.", 15, fill=DIM, anchor="ra")
    else:
        text(d, (RX1, 50), "Not set", 18, True, WARN, anchor="ra")
        text(d, (RX1, 76), "Trials start on the class kit.", 15, fill=DIM, anchor="ra")


def kit_rows(d, cls, rows, lit):
    panel(d, (LX0, TOP, LX1, BOTTOM))
    text(d, (LX0 + 18, TOP + 14), "Kit", 17, True)
    text(d, (LX1 - 16, TOP + 16), cls, 14, True, DIM, anchor="ra")
    y = TOP + 50
    for i, (slot, name, kind, col, extra) in enumerate(rows):
        f = i == lit
        cut(d, (LX0 + 16, y, LX1 - 16, y + 56), TEAL if f else PLATE, CYAN if f else STEEL, 8)
        ib = (LX0 + 24, y + 6, LX0 + 68, y + 50)
        if kind:
            cut(d, ib, BG, STEEL, 5)
            art(d, (ib[0] + 5, ib[1] + 5, ib[2] - 5, ib[3] - 5), kind, col)
        else:
            cut(d, ib, BG, OFF, 5)
            text(d, ((ib[0] + ib[2]) / 2, (ib[1] + ib[3]) / 2), "+", 22, True, OFF, anchor="mm")
        text(d, (LX0 + 82, y + 8), slot, 13, fill=TXT if f else DIM)
        text(d, (LX0 + 82, y + 26), name, 18, True, TXT if kind else OFF)
        if extra:
            text(d, (LX1 - 30, y + 28), extra, 16, True, TXT if f else DIM, anchor="rm")
        if f:
            text(d, (LX0 + 4, y + 28), "‹", 22, True, CYAN, anchor="lm")
            text(d, (LX1 - 4, y + 28), "›", 22, True, CYAN, anchor="rm")
        y += 64


def choices(d, title_l, title_r, items, focus_i, note):
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), title_l, 17, True)
    text(d, (MX1 - 16, TOP + 16), title_r, 13, True, DIM, anchor="ra")
    cell, gap, cols = 66, 10, 5
    ty, tx = TOP + 52, MX0 + 22
    for i in range(cols * 4):
        r, c = divmod(i, cols)
        b = (tx + c * (cell + gap), ty + r * (cell + gap), tx + c * (cell + gap) + cell, ty + r * (cell + gap) + cell)
        if i >= len(items):
            empty_tile(d, b)
            continue
        it = items[i]
        if it.get("none"):
            cut(d, b, (40, 34, 58) if i == focus_i else (26, 28, 34), CYAN if i == focus_i else STEEL, 6)
            text(d, ((b[0] + b[2]) / 2, (b[1] + b[3]) / 2), "None", 14, True, DIM, anchor="mm")
            continue
        tile(d, b, it["kind"], it.get("tier"), it.get("count", 1), it.get("col"), it.get("worn", False),
             it.get("locked", False), i == focus_i)
    ly = BOTTOM - 46
    wrap(d, (MX0 + 18, ly - 22), note, MX1 - MX0 - 36, 14, DIM, gap=4)
    ly = BOTTOM - 18
    check_corner(d, MX0 + 18, ly - 9, 14)
    text(d, (MX0 + 38, ly), "in the kit", 13, fill=OFF, anchor="lm")
    lock(d, MX0 + 128, ly - 3)
    text(d, (MX0 + 140, ly), "already in another row", 13, fill=OFF, anchor="lm")


def details(d, name, tier, type_line, kind, col, stats, blurb):
    panel(d, (RX0, TOP, RX1, BOTTOM), focus=True)
    text(d, (RX0 + 18, TOP + 14), name, 21, True)
    if tier:
        tier_badge(d, RX0 + 34 + d.textlength(name, font=F(21, True)), TOP + 26, tier, 11)
    text(d, (RX0 + 18, TOP + 44), type_line, 14, fill=DIM)
    pic = (RX0 + 18, TOP + 70, RX1 - 18, TOP + 200)
    cut(d, pic, BG, STEEL, 10)
    cx = (pic[0] + pic[2]) / 2
    art(d, (cx - 58, pic[1] + 6, cx + 58, pic[3] - 6), kind, col)
    y = TOP + 218
    for label, value in stats:
        text(d, (RX0 + 18, y), label, 15, fill=DIM)
        text(d, (RX1 - 18, y), value, 15, True, anchor="ra")
        y += 26
    y += 6
    d.line((RX0 + 18, y, RX1 - 18, y), fill=(52, 54, 62))
    wrap(d, (RX0 + 18, y + 10), blurb, RX1 - RX0 - 36, 15, DIM, gap=5)


KEYS = [("Q / E", "Member"), ("↑↓", "Row"), ("←→", "Change"), ("B", "Back")]
SW, AX, BW = "Sword", "Axe", "Bow"
GENERIC_ROWS = [("Weapon", "Arming Sword", SW, None, None), ("Skill 1", "Quick Strike", SW, None, None),
                ("Skill 2", "Heavy Attack", SW, None, None), ("Item 1", "Healing Draught", "Potion", ELEMENT["Water"], "x2"),
                ("Item 2", "Add item", None, None, None)]


# ---- 1: Generic, Weapon row lit. The grid is the starter list's weapons; Left / Right walks it and saves.
def screen_weapon():
    im, d = canvas()
    top(d, 0)
    kit_rows(d, "Generic", GENERIC_ROWS, 0)
    items = [dict(kind=SW, tier="F", worn=True), dict(kind=AX, tier="F"), dict(kind=BW, tier="F"), dict(kind="Shield", tier="F")]
    choices(d, "Weapon", "4 in the starter list", items, 0, "Changing the weapon refills the skills with ones it can use.")
    details(d, "Arming Sword", "F", "Sword · one hand", SW, None,
            [("Power", "24"), ("Scaling", "Body D"), ("Speed", "Normal"), ("Skill slots", "2")],
            "A plain soldier's blade. Takes sword skills.")
    footer(d, KEYS)
    return im


# ---- 1b: Generic, Skill 1 lit. Skills that fit the weapon; the one in Skill 2 is locked here.
def screen_skill():
    im, d = canvas()
    top(d, 0)
    kit_rows(d, "Generic", GENERIC_ROWS, 1)
    items = [dict(kind=SW, tier="F", worn=True), dict(kind=SW, tier="F", locked=True), dict(kind=SW, tier="E"), dict(kind=SW, tier="E")]
    choices(d, "Skill 1", "Sword skills · 4", items, 0, "Only skills the Arming Sword can use.")
    details(d, "Quick Strike", "F", "Sword skill · one target", SW, None,
            [("EP", "8"), ("Power", "30"), ("Targets", "One"), ("Hits", "1")],
            "A fast cut that opens a fight.")
    footer(d, KEYS)
    return im


# ---- 2: Caster (Broken Darkness Lord), three spell rows, no items.
def screen_spells():
    im, d = canvas()
    top(d, 1, saved=False)
    dk = ELEMENT["Darkness"]
    rows = [("Spell 1", "Shade Bolt", "Crystal", dk, None), ("Spell 2", "Gloom Ward", "Crystal", dk, None),
            ("Spell 3", "Night Veil", "Crystal", dk, None)]
    kit_rows(d, "Caster", rows, 1)
    items = [dict(kind="Crystal", col=dk, tier="F", locked=True), dict(kind="Crystal", col=dk, tier="F", worn=True),
             dict(kind="Crystal", col=dk, tier="F", locked=True), dict(kind="Crystal", col=dk, tier="E")]
    choices(d, "Spell 2", "Spells · 4", items, 1, "Casters carry no items.")
    details(d, "Gloom Ward", "F", "Darkness spell · one ally", "Crystal", dk,
            [("EP", "10"), ("Effect", "Shield 20"), ("Targets", "One ally"), ("Lasts", "2 turns")],
            "A veil of shadow that takes the next blows.")
    footer(d, KEYS)
    return im


# ---- 3: Generic, the "+ Add item" row: the starter items no other row holds, then None.
def screen_item():
    im, d = canvas()
    top(d, 0)
    kit_rows(d, "Generic", GENERIC_ROWS, 4)
    items = [dict(kind="Potion", col=ELEMENT["Water"], locked=True), dict(kind="Potion", col=ELEMENT["Fire"]),
             dict(kind="Potion", col=ELEMENT["Earth"]), dict(none=True)]
    choices(d, "Item 2", "Starter items · 3", items, 1, "Each item comes as 2. None removes the row.")
    details(d, "Ember Tonic", None, "Item · x2 in the kit", "Potion", ELEMENT["Fire"],
            [("Effect", "Fire Amp +2"), ("Lasts", "3 turns")],
            "Warms the blood before a fight.")
    footer(d, KEYS)
    return im


if __name__ == "__main__":
    save(screen_weapon(), HERE, "1_kit_weapon.png")
    save(screen_skill(), HERE, "1b_kit_skill.png")
    save(screen_spells(), HERE, "2_kit_caster_spells.png")
    save(screen_item(), HERE, "3_kit_add_item.png")
    print("ok")
