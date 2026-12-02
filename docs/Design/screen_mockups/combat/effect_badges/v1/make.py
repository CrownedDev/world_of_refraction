"""Effect badge icon options v1 (2026-12-01): one icon for each ESkillEffectType kind that shows initials today
(S-24 list, 92 kinds; DA_UIIcon_Table.EffectKinds, WoRIconTable.h:63). Same look as the deckbuilder's effect icons
(tools/ui_drafts/icons_effects.py): a PONETI UIicons/Flat/White icon, tinted, on a dark disc, with a corner mark:
green up / red down = buff / debuff, + / - = gain / lose, a small shield = immunity, x = removes.
Kinds in one family share an icon and differ by the mark. Element kinds use the element's colour.
Run: python make.py   (needs the deckbuilder clone; the icon pack is git-ignored)"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "_kit"))
from wor_ui import *  # noqa: E402,F401,F403
from PIL import Image, ImageDraw  # noqa: E402

PACK = "D:/github/wor-deckbuilder/wor.game/assets/ui/vendor/PONETI/ClassicFantasyRPG_UI/ARTWORKS/UIicons/"
UP, DOWN = (90, 200, 110), (225, 70, 60)
HEAL, HARM, GUARD, TIME, SPELL, STAT = (110, 210, 130), (226, 96, 80), (120, 170, 220), (240, 200, 110), \
    (170, 130, 240), (214, 222, 236)
E = ELEMENT

# (family, [(kind, icon, tint, mark)]). mark: up, down, plus, minus, immune, clear, None.
FAMILIES = [
    ("Pillars", [
        ("BodyBuff", "251_power", HARM, "up"), ("BodyDebuff", "251_power", HARM, "down"),
        ("MindBuff", "121_light_on", SPELL, "up"), ("MindDebuff", "121_light_on", SPELL, "down"),
        ("SpiritBuff", "87_sign_1", HEAL, "up"), ("SpiritDebuff", "87_sign_1", HEAL, "down"),
        ("LuckBuff", "110_flower", TIME, "up"), ("LuckDebuff", "110_flower", TIME, "down")]),
    ("Speed and turns", [
        ("SpeedBuff", "243_movespeed", TIME, "up"), ("SpeedDebuff", "243_movespeed", TIME, "down"),
        ("TurnSpeedBuff", "178_clock", TIME, "up"), ("TurnSpeedDebuff", "178_clock", TIME, "down"),
        ("ModifyTurnSpeed", "178_clock", TIME, "plus"),
        ("ActionSpeedBuff", "23_scrolling", TIME, "up"), ("ActionSpeedDebuff", "23_scrolling", TIME, "down"),
        ("ReflexBuff", "143_move", STAT, "up"), ("ReflexDebuff", "143_move", STAT, "down"),
        ("PullForward", "149_hand_grab", TIME, None), ("PushBack", "150_hand_push", TIME, None)]),
    ("Actions", [
        ("GainActions", "13_play", TIME, "plus"), ("LoseActions", "13_play", TIME, "minus"),
        ("MaxActionsBuff", "14_playend", TIME, "up"), ("MaxActionsDebuff", "14_playend", TIME, "down")]),
    ("Crits and hits", [
        ("CritChanceBuff", "241_accuracy", HARM, "up"), ("CritChanceDebuff", "241_accuracy", HARM, "down"),
        ("CritDebuff", "241_accuracy", HARM, "down"), ("ModifyCritChance", "241_accuracy", HARM, "plus"),
        ("CritDamageDebuff", "119_target", HARM, "down"), ("ModifyCritDamage", "119_target", HARM, "plus"),
        ("GuaranteedCrit", "241_accuracy", TIME, None),
        ("BurstDamage", "248_bomb", HARM, None), ("DoubleHit", "217_swords", HARM, None),
        ("IgnoreDefense", "237_shield_destroy", HARM, None), ("SelfDamage", "182_person", HARM, "minus")]),
    ("Guard and reflect", [
        ("AbsorbDamage", "18_inside", GUARD, None), ("DamageReflect", "69_return", GUARD, None),
        ("ReflectPhysicalDamage", "69_return", E["None"], None), ("ReflectSpellDamage", "69_return", SPELL, None),
        ("RetaliationDamage", "146_hand_attack", HARM, None)]),
    ("Health", [
        ("MaxHPBuff", "138_hp_bonus", HEAL, "up"), ("MaxHPDebuff", "138_hp_bonus", HEAL, "down"),
        ("HealingReceivedBuff", "136_heart", HEAL, "up"), ("ModifyHealing", "136_heart", HEAL, "plus"),
        ("HealBlock", "137_heart_empty", HARM, None), ("Lifesteal", "129_A_drop", HEAL, None),
        ("DrainHP", "140_hp_minus", HARM, None)]),
    ("Energy and spells", [
        ("EnergyDebuff", "@96_mana", None, "down"),
        ("MaxEnergyBuff", "108_recharge", SPELL, "up"), ("MaxEnergyDebuff", "108_recharge", SPELL, "down"),
        ("EfficiencyBuff", "106_wrench", SPELL, "up"), ("EfficiencyDebuff", "106_wrench", SPELL, "down"),
        ("ModifyEnergyCost", "105_coins", SPELL, "plus"),
        ("SpellCostBuff", "105_coins", SPELL, "down"), ("SpellCostDebuff", "105_coins", SPELL, "up"),
        ("SpellSizeBuff", "31_stretch_out", SPELL, "up"), ("SpellSizeDebuff", "31_stretch_out", SPELL, "down"),
        ("SpellSpeedBuff", "23_scrolling", SPELL, "up"), ("SpellSpeedDebuff", "23_scrolling", SPELL, "down"),
        ("RandomSkill", "249_random", SPELL, None)]),
    ("Statuses", [
        ("Stun", "66_star2", TIME, None), ("Silenced", "74_microphone_off", SPELL, None),
        ("ApplyStunToTarget", "66_star2", TIME, "plus"), ("ApplyBurnToTarget", "240_fire", E["Fire"], "plus"),
        ("ApplyChillToTarget", "203_snowflake", (169, 214, 229), "plus"),
        ("StatusIncrease", "179_activity", HARM, "plus"), ("StatusDecrease", "179_activity", HARM, "minus"),
        ("StatusMultiplierBuff", "179_activity", HARM, "up"), ("StatusMultiplierDebuff", "179_activity", HARM, "down"),
        ("RandomDebuff", "249_random", HARM, "down")]),
    ("Cleanse", [
        ("Cleanse", "171_brush", HEAL, None), ("CleanseSelf", "171_brush", HEAL, None),
        ("CleanseAllies", "171_brush", HEAL, None),
        ("RemoveDamageDebuff", "242_attack", HEAL, "clear"), ("RemoveDefenseDebuff", "224_helm", HEAL, "clear"),
        ("RemoveSpeedDebuff", "243_movespeed", HEAL, "clear")]),
    ("Immunities", [
        ("GrantAllStatusImmunity", "179_activity", GUARD, "immune"), ("GrantDOTImmunity", "129_A_drop", GUARD, "immune"),
        ("GrantStunImmunity", "66_star2", TIME, "immune"), ("GrantSilenceImmunity", "74_microphone_off", SPELL, "immune"),
        ("GrantElementImmunity", "42_rhombus", GUARD, "immune"),
        ("GrantFireImmunity", "240_fire", E["Fire"], "immune"), ("GrantWaterImmunity", "129_A_drop", E["Water"], "immune"),
        ("GrantLightningImmunity", "90_lightning", E["Lightning"], "immune"),
        ("GrantWindImmunity", "205_leaf2", E["Wind"], "immune"), ("GrantEarthImmunity", "165_land", E["Earth"], "immune"),
        ("GrantLightImmunity", "85_sun", E["Light"], "immune"), ("GrantDarknessImmunity", "86_moon", E["Darkness"], "immune"),
        ("GrantVoidImmunity", "52_sphere", E["Void"], "immune"), ("GrantRealityImmunity", "75_symbol", E["Reality"], "immune")]),
    ("Negate", [
        ("NegateElement", "96_no", E["Generic"], None), ("NegateElementTotal", "96_no", E["Generic"], "plus"),
        ("NegateElemental", "96_no", SPELL, None)]),
]


def glyph(name, colour, h):
    path = PACK + ("Colored/" + name[1:] if name.startswith("@") else "Flat/White/" + name) + ".png"
    img = Image.open(path).convert("RGBA")
    img = img.crop(img.getbbox())
    img = img.resize((max(1, round(img.width * h / img.height)), h), Image.LANCZOS)
    if colour is None:
        return img
    solid = Image.new("RGBA", img.size, colour + (255,))
    solid.putalpha(img.getchannel("A"))
    return solid


def mark(d, x, y, kind, k=1):
    d.ellipse((x - 9 * k, y - 9 * k, x + 9 * k, y + 9 * k), fill=(12, 13, 18, 245), outline=(70, 74, 86, 255), width=k)
    if kind in ("up", "down"):
        s, c = 5 * k, UP if kind == "up" else DOWN
        pts = [(x - s, y + 3 * k), (x + s, y + 3 * k), (x, y - 4 * k)] if kind == "up" else \
            [(x - s, y - 3 * k), (x + s, y - 3 * k), (x, y + 4 * k)]
        d.polygon(pts, fill=c + (255,))
    elif kind in ("plus", "minus"):
        d.text((x, y - k), "+" if kind == "plus" else "−", font=F(16 * k, True), fill=(UP if kind == "plus" else DOWN) + (255,),
               anchor="mm")
    elif kind == "immune":
        d.polygon([(x - 5 * k, y - 5 * k), (x + 5 * k, y - 5 * k), (x + 5 * k, y), (x, y + 6 * k), (x - 5 * k, y)],
                  fill=GUARD + (255,))
    elif kind == "clear":
        d.text((x, y - k), "×", font=F(16 * k, True), fill=HEAL + (255,), anchor="mm")


def pop(im, cx, cy, icon, tint, kind):
    d = ImageDraw.Draw(im)
    ring = tint or (255, 214, 160)
    d.ellipse((cx - 29, cy - 29, cx + 29, cy + 29), fill=(20, 14, 10, 235), outline=ring + (255,), width=2)
    g = glyph(icon, tint, 32)
    im.alpha_composite(g, (cx - g.width // 2, cy - g.height // 2))
    if kind:
        mark(d, cx + 21, cy - 21, kind)


def sheet():
    cols, cw, ch, fh = 8, 214, 118, 34
    rows = sum((len(k) + cols - 1) // cols for _, k in FAMILIES)
    w, h = cols * cw + 40, 120 + rows * ch + len(FAMILIES) * fh + 20
    im = Image.new("RGBA", (w, h), BG + (255,))
    d = ImageDraw.Draw(im)
    d.text((20, 18), "Effect badge icons: options", font=T(30), fill=TXT)
    d.text((20, 62), "92 effect kinds that show initials today. PONETI Flat/White icons, tinted; corner mark: green up / red down "
                     "= buff / debuff, + / − = gain / lose, shield = immunity, × = removes.", font=F(14), fill=DIM)
    d.text((20, 84), "Big = the badge on a card (58 px); small = an effect line (20 px). Element kinds wear the element colour.",
           font=F(14), fill=DIM)
    y, n = 116, 0
    for fam, kinds in FAMILIES:
        d.text((20, y + 6), fam, font=F(18, True), fill=CYAN)
        y += fh
        for i, (kind, icon, tint, mk) in enumerate(kinds):
            n += 1
            x = 20 + (i % cols) * cw
            yy = y + (i // cols) * ch
            d.rounded_rectangle((x, yy, x + cw - 10, yy + ch - 10), 8, fill=(26, 28, 36, 255), outline=(60, 64, 76, 255))
            pop(im, x + 50, yy + 42, icon, tint, mk)
            s = glyph(icon, tint, 20)
            im.alpha_composite(s, (x + 102, yy + 32))
            d.text((x + 10, yy + 80), kind, font=F(13, True) if len(kind) < 22 else F(11, True), fill=TXT)
            d.text((x + cw - 18, yy + 10), str(n), font=F(11), fill=OFF, anchor="ra")
        y += ((len(kinds) + cols - 1) // cols) * ch
    assert n == 92, n
    return im


BAKE_DIR = os.path.join(HERE, "..", "..", "..", "..", "..", "..", "SourceArt", "UI", "Deckbuilder", "icons")
BAKE_SIZE, BAKE_SCALE, MARK_SCALE = 128, 3, 2  # existing effect_* icons are 96 px tall; mark kept readable at 20 px


def snake(kind):
    return "".join("_" + c.lower() if c.isupper() and i else c.lower() for i, c in enumerate(kind))


def bake():
    """One PNG per (icon, tint, mark), named after the first kind using it; returns {kind: file stem}.
    Only the baked PNGs are committed (brain, 2026-12-02), not the pack's source icons."""
    files, by_kind = {}, {}
    for _, kinds in FAMILIES:
        for kind, icon, tint, mk in kinds:
            key = (icon, tint, mk)
            if key not in files:
                files[key] = "effect_" + snake(kind)
                im = Image.new("RGBA", (BAKE_SIZE, BAKE_SIZE), (0, 0, 0, 0))
                g = glyph(icon, tint, 32 * BAKE_SCALE)
                im.alpha_composite(g, ((BAKE_SIZE - g.width) // 2, BAKE_SIZE - g.height - 4))
                if mk:
                    r = 9 * MARK_SCALE
                    mark(ImageDraw.Draw(im), BAKE_SIZE - r - 1, r + 1, mk, MARK_SCALE)
                im.save(os.path.join(BAKE_DIR, files[key] + ".png"))
            by_kind[kind] = files[key]
    return by_kind


if __name__ == "__main__":
    if sys.argv[1:] == ["bake"]:
        for k, v in bake().items():
            print(k, v)
    else:
        sheet().convert("RGB").save(os.path.join(HERE, "effects_options.png"))
        print("ok")
