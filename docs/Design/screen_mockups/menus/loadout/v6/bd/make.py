"""Loadout v6 skills view (draft, 2026-12-02): a Refractor and a Broken Darkness member, side by side with
v6's 3_skills.png. Refractor: its Innate entry's schools (v2's 7_skills_refractor, 6 schools x 6 slots, budget 24)
become the LB / RB tabs, the school's spells the grid. Broken Darkness: no schools; each pool is an entry like a
weapon (Innate, Darkness pool, then the element pools), up to 6 spells of any type (SpellPoolConstants.h:9).
D-301: the starting picks are copied free into every pool, marked "copy". Stand-in names. Run: python make.py"""
import importlib.util
import os

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("v6", os.path.join(HERE, "..", "make.py"))
v6 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(v6)
from wor_ui import *  # noqa: E402,F401,F403

k5, kv4 = v6.k5, v6.kv4
entry, gear_head, add_gear, mid_tabs, details, art = v6.entry, v6.gear_head, v6.add_gear, v6.mid_tabs, v6.details, v6.art
LX0, LX1, MX0, MX1, RX0, RX1, TOP, BOTTOM = v6.LX0, v6.LX1, v6.MX0, v6.MX1, v6.RX0, v6.RX1, v6.TOP, v6.BOTTOM
FIRE, DARK = k5.FIRE, ELEMENT["Darkness"]


def header(d, lit, cls):
    x = tabs(d, 48, 30, ["Sera", "Garrick", "Bram"], lit, lead="LT")
    text(d, (x + 4, 37), "RT", 16, True, CYAN)
    x = tabs(d, 48, 78, ["Equipment", "Apparel"], 0, lead="LB")
    w = int(d.textlength("Cosmetics", font=F(18, True))) + 28
    cut(d, (x, 78, x + w, 112), BG, OFF, 8)
    text(d, (x + 14, 85), "Cosmetics", 18, True, OFF)
    text(d, (x + w + 6, 82), "later", 11, fill=OFF)
    text(d, (x + w + 44, 85), "RB", 16, True, CYAN)
    text(d, (RX1, 36), cls, 20, True, anchor="ra")


def middle(d, title, right, labels, lit, filled, items, focus_i, note, rows=4):
    panel(d, (MX0, TOP, MX1, BOTTOM))
    text(d, (MX0 + 18, TOP + 14), title, 17, True)
    text(d, (MX1 - 16, TOP + 16), right, 13, True, DIM, anchor="ra")
    if labels:
        mid_tabs(d, labels, lit, filled)
    kv4.grid_tiles(d, MX0 + 22, TOP + 96, items, focus_i, rows=rows)
    wrap(d, (MX0 + 18, BOTTOM - 40), note, MX1 - MX0 - 36, 14, DIM, gap=4)


def items_block(d, y):
    y = k5.section(d, y + 6, "Items", "1 of 10")
    y = entry(d, y, "Healing Draught", "Potion", k5.WATER, sub="x3")
    cut(d, (LX0, y, LX1, y + 36), BG, OFF, 8)
    text(d, (LX0 + 16, y + 18), "+  Add item", 15, True, DIM, anchor="lm")


# ---- Refractor: the Innate entry (its Refractions) sits first; LB / RB cycle its 6 schools, each with 6 slots,
#      all under the innate budget (INNATE_SPELL_BUDGET 24, SpellPoolConstants.h:13). v2 drew this as a stacked
#      list (7_skills_refractor.png); here it uses the weapon skills view.
SCHOOLS = ["Destruction", "Conjuration", "Enhancement", "Restoration", "Impairment", "Manipulation"]
SCHOOL_FILLED = [True, False, True, True, True, False]
DESTRUCTION = [dict(kind="Crystal", col=FIRE, tier="E", n=1), dict(kind="Crystal", col=FIRE, tier="F", n=2),
               dict(kind="Crystal", col=FIRE, tier="D", n=3), dict(kind="Crystal", col=FIRE, tier="F"),
               dict(kind="Crystal", col=FIRE, tier="C")]


def school_tabs(d, lit, counts):
    """Six school names don't fit as v6 tabs: the lit school's name and count, then one pip per school."""
    y = TOP + 46
    text(d, (MX0 + 18, y + 6), "LB", 15, True, CYAN)
    cut(d, (MX0 + 48, y, MX0 + 220, y + 30), TEAL, CYAN, 5)
    text(d, (MX0 + 60, y + 15), SCHOOLS[lit], 14, True, anchor="lm")
    text(d, (MX0 + 208, y + 15), "%d/6" % counts[lit], 12, True, anchor="rm")
    for i, n in enumerate(counts):
        cx = MX0 + 238 + i * 22
        if i == lit:
            d.ellipse((cx - 7, y + 8, cx + 7, y + 22), fill=CYAN)
        else:
            d.ellipse((cx - 6, y + 9, cx + 6, y + 21), fill=STEEL if n else None, outline=STEEL if n else OFF)
    text(d, (MX1 - 18, y + 6), "RB", 15, True, CYAN, anchor="ra")


def screen_refractor():
    im, d = canvas()
    header(d, 0, "Pyre  ·  1 of 5")
    y = gear_head(d, TOP, 3)
    y = entry(d, y, "Innate: Fire", "Crystal", FIRE, sub="Refractions · budget 18 / 24", focus=True, count="Skills 7/36")
    y = entry(d, y, "Ember Ring", "Adapter", FIRE, sub="Adapter · active", count="Skills 2/4")
    y = add_gear(d, y)
    items_block(d, y)
    middle(d, "Innate: Fire", "Budget 18 / 24", [], 0, [], DESTRUCTION, 3,
           "Destruction 4 – 6 are empty. A puts the spell in the first empty one; on a numbered one, A swaps it.",
           rows=3)
    school_tabs(d, 0, [3, 0, 1, 2, 1, 0])
    details(d, "Cinder Rain", "F", "Destruction spell · cost 1", "Crystal", FIRE,
            [("EP", "9"), ("Power", "60% x 3"), ("Targets", "All foes"), ("Builds", "Fire 10")],
            "Embers fall on every foe.", note="A: put in as Destruction 4")
    footer(d, [("LB / RB", "School"), ("←→↑↓", "Spell"), ("A", "Put in"), ("B", "Back")])
    return im


# ---- Broken Darkness: no schools. Pools are entries like weapons: Innate, Darkness pool, then the element pools
#      (Fire, Water, Earth, Wind, Light, Lightning, Void; BrokenDarkness.md:386-407), 6 slots each
#      (MAX_EQUIPPED_SLOT_POOL). D-301: the 3 starting picks are copied free into every pool ("copy" badge;
#      can't be dismantled or traded; removing the original removes every copy).
POOLS = [("Darkness", 3), ("Fire", 1), ("Water", 0), ("Earth", 0), ("Wind", 0), ("Light", 0), ("Lightning", 0),
         ("Void", 0)]


def pool_row(d, y, el, n, focus=False):
    """A compact pool entry: element mark, "<El> pool", its Skills n/6 chip (copies not counted)."""
    cut(d, (LX0, y, LX1, y + 38), TEAL if focus else PLATE, CYAN if focus else STEEL, 6)
    d.regular_polygon((LX0 + 24, y + 19, 9), 6, fill=ELEMENT[el])
    text(d, (LX0 + 44, y + 19), el + " pool", 15, True, anchor="lm")
    cut(d, (LX1 - 88, y + 9, LX1 - 10, y + 29), BG, CYAN if focus else STEEL, 4)
    text(d, (LX1 - 49, y + 19), "Skills %d/6" % n, 12, True, TXT if n else DIM, anchor="mm")
    if focus:
        d.polygon([(LX1 + 2, y + 11), (LX1 + 12, y + 19), (LX1 + 2, y + 27)], fill=CYAN)
    return y + 42


def copy_badge(d, box):
    cut(d, (box[2] - 40, box[3] - 18, box[2] - 2, box[3] - 2), BG, GOLD, 3)
    text(d, (box[2] - 21, box[3] - 10), "copy", 10, True, GOLD, anchor="mm")


# The pool's own spells (any type; one placed as Skill 1), then the owned spells it could take.
FIRE_POOL = [dict(kind="Crystal", col=FIRE, tier="E", n=1), dict(kind="Crystal", col=FIRE, tier="F"),
             dict(kind="Crystal", col=FIRE, tier="D"), dict(kind="Crystal", col=ELEMENT["Water"], tier="F"),
             dict(kind="Crystal", col=ELEMENT["Earth"], tier="E")]
COPIES = [dict(kind="Crystal", col=DARK, tier="F"), dict(kind="Crystal", col=DARK, tier="F"),
          dict(kind="Crystal", col=DARK, tier="E")]


def copies_strip(d, focus_i):
    """D-301 copies: shown under the grid, outside the pool's 6 slots (they cost no budget and no slot)."""
    y = TOP + 268
    text(d, (MX0 + 18, y), "Starting picks", 15, True, DIM)
    text(d, (MX1 - 16, y + 2), "copied free · 3", 13, True, DIM, anchor="ra")
    for i, it in enumerate(COPIES):
        b = (MX0 + 22 + i * 76, y + 26, MX0 + 88 + i * 76, y + 92)
        kv4.tile(d, b, it["kind"], it["tier"], 1, it["col"], False, False, i == focus_i)
        copy_badge(d, b)


def screen_broken_darkness():
    im, d = canvas()
    header(d, 1, "Broken Darkness  ·  2 of 5")
    text(d, (LX0, TOP), "Skill pools", 15, True, DIM)
    text(d, (LX1, TOP + 2), "Budget 18 / 48", 13, True, DIM, anchor="ra")
    y = entry(d, TOP + 22, "Innate: Darkness", "Crystal", DARK, sub="Refractions", count="Skills 3/3")
    for i, (el, n) in enumerate(POOLS):
        y = pool_row(d, y, el, n, focus=i == 1)
    middle(d, "Fire pool", "1 / 6 skills", [str(i) for i in range(1, 7)], 1, [True] + [False] * 5, FIRE_POOL, -1,
           "Starting picks: copied free into every pool, cast as its element. "
           "Removing the original removes every copy.", rows=2)
    copies_strip(d, 0)
    details(d, "Shade Bolt", "F", "Spell · copy of your starting pick", "Crystal", DARK,
            [("EP", "8"), ("Power", "90%"), ("Targets", "One foe"), ("Builds", "Fire 15")],
            "A bolt of the dark you hold, cast as the element you took in.",
            note="A copy: can't be dismantled or traded.")
    footer(d, [("↑↓", "Pool"), ("LB / RB", "Skill slot"), ("←→", "Skill"), ("A", "Put in"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_refractor(), HERE, "1_skills_refractor.png")
    save(screen_broken_darkness(), HERE, "2_skills_broken_darkness.png")
    print("ok")
