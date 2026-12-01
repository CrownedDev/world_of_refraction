"""The Gate's Starting kit, v2 (Crown, 2026-12-01): pages instead of rows. Weapon page: pick the weapon from a grid.
Y switches page (Weapon -> Skills -> Items). Skills page: A picks skills in order, each tile shows its number (1, 2);
A on a picked one removes it and the later numbers move up. Caster: one Spells page (numbered the same way), no items.
Resonator: Rings -> Items. Limits: GENERIC_SKILLS 2, RESONATOR_ADAPTERS 2, REFRACTOR_SPELLS 3, items 2 each
(ClassDefaultLoadoutData.h:35-41). Layout: loadout v5 (grid left, details middle, the kit right). Names are stand-ins.
Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("lv4", os.path.join(HERE, "..", "..", "..", "..", "menus", "loadout", "v4", "make.py"))
lv4 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(lv4)
from wor_ui import *  # noqa: E402,F401,F403

art, tile, empty_tile, check_corner, lock = lv4.art, lv4.tile, lv4.empty_tile, lv4.check_corner, lv4.lock

TOP, BOTTOM = 134, 660
GX0, GX1 = 48, 448      # left: the page's grid
DX0, DX1 = 466, 878     # middle: the focused tile's details
KX0, KX1 = 896, 1232    # right: the kit so far
MEMBERS = ["You", "Broken Darkness Lord", "Water Lord"]
SW, AX, BW = "Sword", "Axe", "Bow"
DK = ELEMENT["Darkness"]


def number_badge(d, box, n):
    x1, y0 = box[2], box[1]
    cut(d, (x1 - 24, y0 + 2, x1 - 2, y0 + 24), TEAL, CYAN, 4)
    text(d, (x1 - 13, y0 + 13), str(n), 14, True, anchor="mm")


def top(d, member, pages, page, saved=True):
    x = tabs(d, 48, 30, MEMBERS, member, lead="Q")
    text(d, (x + 4, 37), "E", 16, True, CYAN)
    d.text((48, 84), "Starting kit", font=T(30), fill=TXT)
    x = tabs(d, 300, 88, pages, page, h=30, size=16)
    glyph(d, x + 18, 103, "Y", 12)
    if saved:
        text(d, (KX1, 50), "Saved", 18, True, GOOD, anchor="ra")
        text(d, (KX1, 76), "Every trial starts with this.", 15, fill=DIM, anchor="ra")
    else:
        text(d, (KX1, 50), "Not set", 18, True, WARN, anchor="ra")
        text(d, (KX1, 76), "Trials start on the class kit.", 15, fill=DIM, anchor="ra")


def grid(d, title_l, title_r, items, focus_i, note=None):
    panel(d, (GX0, TOP, GX1, BOTTOM))
    text(d, (GX0 + 18, TOP + 14), title_l, 17, True)
    text(d, (GX1 - 16, TOP + 16), title_r, 13, True, DIM, anchor="ra")
    cell, gap, cols = 62, 10, 5
    ty, tx = TOP + 50, GX0 + 20
    for i in range(cols * 5):
        r, c = divmod(i, cols)
        b = (tx + c * (cell + gap), ty + r * (cell + gap), tx + c * (cell + gap) + cell, ty + r * (cell + gap) + cell)
        if b[3] > BOTTOM - 60:
            break
        if i >= len(items):
            empty_tile(d, b)
            continue
        it = items[i]
        tile(d, b, it["kind"], it.get("tier"), it.get("count", 1), it.get("col"), it.get("worn", False),
             it.get("locked", False), i == focus_i)
        if it.get("n"):
            number_badge(d, b, it["n"])
    if note:
        wrap(d, (GX0 + 18, BOTTOM - 52), note, GX1 - GX0 - 36, 14, DIM, gap=4)


def details(d, name, tier, type_line, kind, col, stats, blurb, note=None, note_col=WARN):
    panel(d, (DX0, TOP, DX1, BOTTOM))
    text(d, (DX0 + 20, TOP + 14), name, 22, True)
    if tier:
        tier_badge(d, DX0 + 38 + d.textlength(name, font=F(22, True)), TOP + 27, tier, 11)
    text(d, (DX0 + 20, TOP + 46), type_line, 14, fill=DIM)
    pic = (DX0 + 20, TOP + 74, DX1 - 20, TOP + 234)
    cut(d, pic, BG, STEEL, 10)
    cx = (pic[0] + pic[2]) / 2
    art(d, (cx - 75, pic[1] + 5, cx + 75, pic[3] - 5), kind, col)
    y = TOP + 250
    for label, value in stats:
        text(d, (DX0 + 20, y), label, 15, fill=DIM)
        text(d, (DX1 - 20, y), value, 15, True, anchor="ra")
        y += 24
    y += 8
    d.line((DX0 + 20, y, DX1 - 20, y), fill=(52, 54, 62))
    y = wrap(d, (DX0 + 20, y + 10), blurb, DX1 - DX0 - 40, 15, DIM, gap=5)
    if note:
        wrap(d, (DX0 + 20, y + 6), note, DX1 - DX0 - 40, 15, note_col, gap=4, bold=True)


def kit(d, cls, sections, lit_section):
    """The kit so far, by page: each section a heading and its numbered lines."""
    panel(d, (KX0, TOP, KX1, BOTTOM), focus=True)
    text(d, (KX0 + 18, TOP + 14), "Kit", 17, True)
    text(d, (KX1 - 16, TOP + 16), cls, 14, True, DIM, anchor="ra")
    y = TOP + 52
    for si, (head, count, lines) in enumerate(sections):
        lit = si == lit_section
        text(d, (KX0 + 18, y), head, 15, True, CYAN if lit else DIM)
        if count:
            text(d, (KX1 - 18, y), count, 15, True, CYAN if lit else DIM, anchor="ra")
        y += 28
        for n, name, extra in lines:
            if name:
                if n:
                    cut(d, (KX0 + 18, y - 2, KX0 + 40, y + 20), TEAL if lit else PLATE, CYAN if lit else STEEL, 4)
                    text(d, (KX0 + 29, y + 9), str(n), 13, True, anchor="mm")
                text(d, (KX0 + (52 if n else 18), y + 9), name, 16, True, anchor="lm")
                if extra:
                    text(d, (KX1 - 18, y + 9), extra, 15, True, DIM, anchor="rm")
            else:
                cut(d, (KX0 + 18, y - 2, KX0 + 40, y + 20), BG, OFF, 4)
                text(d, (KX0 + 29, y + 9), str(n), 13, True, OFF, anchor="mm")
                text(d, (KX0 + 52, y + 9), "empty", 15, fill=OFF, anchor="lm")
            y += 30
        y += 14


def generic_kit(skills, items=(("Healing Draught", "x2"),)):
    lines = [(i + 1, s, None) for i, s in enumerate(skills)] + [(len(skills) + i + 1, None, None) for i in range(2 - len(skills))]
    return [("Weapon", None, [(None, "Arming Sword", None)]),
            ("Skills", "%d / 2" % len(skills), lines),
            ("Items", "%d" % len(items), [(None, n, c) for n, c in items])]


PAGES_G = ["Weapon", "Skills", "Items"]


# ---- 1: Weapon page.
def screen_weapon():
    im, d = canvas()
    top(d, 0, PAGES_G, 0)
    items = [dict(kind=SW, tier="F", worn=True), dict(kind=AX, tier="F"), dict(kind=BW, tier="F"), dict(kind="Shield", tier="F")]
    grid(d, "Weapon", "4 in the starter list", items, 0, "A new weapon keeps only the skills it can use.")
    details(d, "Arming Sword", "F", "Sword · one hand", SW, None,
            [("Power", "24"), ("Scaling", "Body D"), ("Speed", "Normal"), ("Skill slots", "2")],
            "A plain soldier's blade. Takes sword skills.")
    kit(d, "Generic", generic_kit(["Quick Strike", "Heavy Attack"]), 0)
    footer(d, [("Q / E", "Member"), ("A", "Pick"), ("Y", "Skills"), ("B", "Back")])
    return im


# ---- 2: Skills page, one picked: A on the next adds it as 2.
def screen_skills():
    im, d = canvas()
    top(d, 0, PAGES_G, 1)
    items = [dict(kind=SW, tier="F", n=1), dict(kind=SW, tier="F"), dict(kind=SW, tier="E"), dict(kind=SW, tier="E")]
    grid(d, "Skills", "Sword skills · 4", items, 1, "Pick in the order you want them. A on a numbered one takes it out.")
    details(d, "Heavy Attack", "F", "Sword skill · one target", SW, None,
            [("EP", "14"), ("Power", "55"), ("Targets", "One"), ("Hits", "1")],
            "A slow, two-handed blow.", note="A: put in as 2", note_col=CYAN)
    kit(d, "Generic", generic_kit(["Quick Strike"]), 1)
    footer(d, [("Q / E", "Member"), ("A", "Pick"), ("Y", "Items"), ("B", "Back")])
    return im


# ---- 2b: Skills page full (2 / 2): an unpicked skill can't go in until one comes out.
def screen_skills_full():
    im, d = canvas()
    top(d, 0, PAGES_G, 1)
    items = [dict(kind=SW, tier="F", n=1), dict(kind=SW, tier="F", n=2), dict(kind=SW, tier="E"), dict(kind=SW, tier="E")]
    grid(d, "Skills", "Sword skills · 4", items, 2, "Pick in the order you want them. A on a numbered one takes it out.")
    details(d, "Over Under", "E", "Sword skill · one target · 2 hits", SW, None,
            [("EP", "18"), ("Power", "40 + 60"), ("Targets", "One"), ("Hits", "2")],
            "A rising cut, then a falling one.", note="Full: take one out first.")
    kit(d, "Generic", generic_kit(["Quick Strike", "Heavy Attack"]), 1)
    footer(d, [("Q / E", "Member"), ("Y", "Items"), ("B", "Back")])
    return im


# ---- 3: Items page. A adds or removes; each comes as 2.
def screen_items():
    im, d = canvas()
    top(d, 0, PAGES_G, 2)
    items = [dict(kind="Potion", col=ELEMENT["Water"], count=2, n=1), dict(kind="Potion", col=ELEMENT["Fire"], count=2),
             dict(kind="Potion", col=ELEMENT["Earth"], count=2)]
    grid(d, "Items", "Starter items · 3", items, 1, "Each comes as 2.")
    details(d, "Ember Tonic", None, "Item · x2 in the kit", "Potion", ELEMENT["Fire"],
            [("Effect", "Fire Amp +2"), ("Lasts", "3 turns")],
            "Warms the blood before a fight.", note="A: put in", note_col=CYAN)
    kit(d, "Generic", generic_kit(["Quick Strike", "Heavy Attack"]), 2)
    footer(d, [("Q / E", "Member"), ("A", "Pick"), ("Y", "Weapon"), ("B", "Back")])
    return im


# ---- 4: Caster: one Spells page, numbered 1 to 3, no items.
def screen_caster():
    im, d = canvas()
    top(d, 1, ["Spells"], 0, saved=False)
    items = [dict(kind="Crystal", col=DK, tier="F", n=1), dict(kind="Crystal", col=DK, tier="F", n=2),
             dict(kind="Crystal", col=DK, tier="F"), dict(kind="Crystal", col=DK, tier="E")]
    grid(d, "Spells", "4 in the starter list", items, 2, "Casters carry no items.")
    details(d, "Night Veil", "F", "Darkness spell · all foes", "Crystal", DK,
            [("EP", "12"), ("Effect", "Blind 1 turn"), ("Targets", "All foes")],
            "Shadow falls over the field.", note="A: put in as 3", note_col=CYAN)
    kit(d, "Caster", [("Spells", "2 / 3", [(1, "Shade Bolt", None), (2, "Gloom Ward", None), (3, None, None)])], 0)
    footer(d, [("Q / E", "Member"), ("A", "Pick"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_weapon(), HERE, "1_weapon.png")
    save(screen_skills(), HERE, "2_skills.png")
    save(screen_skills_full(), HERE, "2b_skills_full.png")
    save(screen_items(), HERE, "3_items.png")
    save(screen_caster(), HERE, "4_caster_spells.png")
    print("ok")
