"""Vendor tabs v1 (draft, 2026-12-01): the two vendor tabs that still had only a plain C++ page behind them, in the
vendor screens' look (hub/vendors/v2). Spiritualist > Cleanse (was UCurseClearWidget; rows from
WoRVendorScreen::BuildCursesPage) and Jeweler > Item slots (was UItemSlotUpgradeWidget; rows from
BuildItemSlotsPage). A asks in the Yes / No box (No lit), as the vendor screen does. Stand-in values.
Run: python make.py"""
import importlib.util
import os

_HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("vend2", os.path.join(_HERE, "..", "v2", "make.py"))
v2 = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(v2)
globals().update({k: v for k, v in vars(v2).items() if not k.startswith("__")})
OUT = HERE = _HERE

DARK = ELEMENT["Darkness"]
PILLAR_C = (200, 170, 230)


UP_C, DOWN_C = (110, 210, 130), (226, 96, 80)


def screen_curses():
    """Cleanse tab. Brands (Crown 2026-12-01: was "curses") can give and take: each line is one non-zero field of
    UCurseData StatPenalty / ResistancePenalty (CurseData.h:40-44; today penalty only), added to every character the
    player owns while held (CurseSubsystem.cpp:296)."""
    im, d = canvas("world")
    vendor_top(d, "Spiritualist", "Cleanse a brand  ·  hub only", ["Buy", "Sell", "Repair", "Cleanse", "Dismantle", "Merge",
                                                                     "Release"], 3,
               [("Gold", "1,240", GOLD_C), ("Pillar Essence", "340", PILLAR_C)])
    items = [dict(kind="Evolution", tier="E", col=DARK), dict(kind="Evolution", tier="D", col=ELEMENT["Fire"]),
             dict(kind="Evolution", tier="F", col=ELEMENT["Void"], locked=True)]
    stock_left(d, "Your brands", "3 held", ["All"], items, 0, legend="can't cleanse (why: on the right)", cart=False)
    lines = [("Spell damage", "+6", UP_C), ("Max HP", "−4", DOWN_C), ("Defence", "−2", DOWN_C),
             ("Fire resistance", "−5%", DOWN_C)]
    middle_details(d, "Brittle Bones", "E", "Evolution", DARK, "Brand  ·  on every character you own",
                   [(k, "") for k, _, _ in lines] + [("Cleanse price", "40 Pillar Essence")],
                   [], "A brand gives and takes while you hold it. Cleansed, both go, and it can come back.")
    for i, (_, v, c) in enumerate(lines):
        text(d, (DX1 - 20, TOP + 250 + i * 24), v, 15, True, c, anchor="ra")
    details_right(d, "If you cleanse Brittle Bones (You)",
                  [("Brands held", "3", "2", None), ("Spell damage", "30", "24", False), ("Max HP", "116", "120", True),
                   ("Defence", "18", "20", True), ("Fire resistance", "−5%", "0%", True),
                   ("Pillar Essence", "340", "300", None)], None, "", "")
    footer(d, [("A", "Cleanse"), ("LB / RB", "Member"), ("Q / E", "Tab"), ("B", "Back")])
    return im


MEMBERS = [("You", "Generic", 12), ("Broken Darkness Lord", "Caster", 10), ("Water Lord", "Resonator", 20)]
SLOT_MAX = 20  # InventoryConstants.h:37


def member_left(d, focus):
    panel(d, (GX0, TOP, GX1, BOTTOM))
    text(d, (GX0 + 18, TOP + 14), "Party", 17, True)
    text(d, (GX1 - 16, TOP + 16), "item slots each", 13, True, DIM, anchor="ra")
    y = TOP + 50
    for i, (name, cls, slots) in enumerate(MEMBERS):
        f, full = i == focus, slots >= SLOT_MAX
        cut(d, (GX0 + 16, y, GX1 - 16, y + 56), TEAL if f else PLATE, CYAN if f else STEEL, 8)
        text(d, (GX0 + 30, y + 10), name, 15, True, OFF if full else TXT)
        text(d, (GX0 + 30, y + 32), cls, 13, fill=DIM)
        text(d, (GX1 - 30, y + 28), "Full" if full else "%d of %d" % (slots, SLOT_MAX), 14, True, OFF if full else TXT,
             anchor="rm")
        y += 64


def pouch_middle(d, name, slots):
    panel(d, (DX0, TOP, DX1, BOTTOM))
    text(d, (DX0 + 18, TOP + 14), "Your pouch" if name == "You" else name + "'s pouch", 17, True)
    text(d, (DX1 - 16, TOP + 16), "%d of %d slots" % (slots, SLOT_MAX), 13, True, DIM, anchor="ra")
    cell, gap, cols = 52, 10, 5
    x0, y0 = DX0 + (DX1 - DX0 - (cols * cell + (cols - 1) * gap)) / 2, TOP + 56
    for i in range(SLOT_MAX):
        r, c = divmod(i, cols)
        b = (x0 + c * (cell + gap), y0 + r * (cell + gap), x0 + c * (cell + gap) + cell, y0 + r * (cell + gap) + cell)
        if i < slots:
            cut(d, b, PLATE, STEEL, 5)
        elif i == slots:
            cut(d, b, TEAL, CYAN, 5)
            text(d, ((b[0] + b[2]) / 2, (b[1] + b[3]) / 2), "+1", 15, True, anchor="mm")
        else:
            cut(d, b, BG, (52, 54, 62), 5)
            lock(d, (b[0] + b[2]) / 2 - 2, (b[1] + b[3]) / 2)
    wrap(d, (DX0 + 18, BOTTOM - 62), "Each slot lets the pouch hold one more kind of item (10 to start, 20 at most).",
         DX1 - DX0 - 36, 14, DIM, gap=4)


def screen_item_slots():
    im, d = canvas("world")
    vendor_top(d, "Jeweler", "Item slots  ·  hub only", ["Buy", "Sell", "Item slots"], 2, [("Gold", "1,240", GOLD_C)])
    member_left(d, 0)
    pouch_middle(d, "You", 12)
    details_right(d, "If you buy a slot for You", [("Item slots", "12", "13", True), ("Gold", "1,240", "840", None)],
                  None, "", "")
    footer(d, [("↑↓", "Member"), ("A", "Buy a slot"), ("Q / E", "Tab"), ("B", "Back")])
    return im


if __name__ == "__main__":
    save(screen_curses(), OUT, "1_cleanse.png")
    save(screen_item_slots(), OUT, "2_item_slots.png")
    print("ok")
