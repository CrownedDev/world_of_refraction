# Effect badge icons v1: build note

Approved by Crown 2026-12-01 (`effects_options.png`; `make.py` redraws it). Gives an icon to the 92
`ESkillEffectType` kinds that show initials today (S-24 note in the shared notes; its reader `BattleHUDView::GetEffectKindsWithoutIcon` is not on `dev` or this branch, likely on the slice branch).
Look: the deckbuilder's effect icons (`wor-deckbuilder/tools/ui_drafts/icons_effects.py`): a PONETI icon tinted one
colour, on a dark disc, with a corner mark.

## How to build
- **Where:** `DA_UIIcon_Table.EffectKinds` (`UWoRIconTable::EffectKinds`, `Public/UI/WoRIconTable.h:63`): one
  `FWoREffectIcons.Default` per kind below. No code change.
- **Bake each badge** (icon + tint + mark) into one PNG, as the existing `effect_*` icons are
  (`SourceArt/UI/Deckbuilder/icons/`); name them `effect_<kind_snake>.png`; import as `T_Icon_Effect_<Kind>`
  (`docs/Conventions/ContentNaming.md`). Kinds sharing icon, tint and mark share one texture.
- **Licence:** copy **only the 49 icons below** from the pack
  (`wor-deckbuilder/wor.game/assets/ui/vendor/PONETI/ClassicFantasyRPG_UI/ARTWORKS/UIicons/`) into
  `SourceArt/UI/Deckbuilder/icons/source/`, and add them to `SourceArt/UI/Deckbuilder/CREDITS.md`. Never the whole pack.
- **Marks:** ▲ green / ▼ red = buff / debuff; + / − = gain / lose; a small blue shield = immunity; × = removes.
  Drawn on a dark 18 px disc at the badge's top right (`mark()` in `make.py`).
- **Tints** (RGB, `make.py`): Heal green (110,210,130), Harm red (226,96,80), Guard blue (120,170,220), Time gold
  (240,200,110), Spell violet (170,130,240), Plain white (214,222,236); element kinds use `wor_ui.ELEMENT`
  (match the game's element colours); Ice (169,214,229).
- **Known look-alikes (accepted):** the three Cleanse kinds are one badge; `CritDebuff` = `CritChanceDebuff`;
  `GrantWaterImmunity` and `GrantDOTImmunity` share the drop, told apart by colour.
- **Check:** after import, no effect line or card shows initials (and `GetEffectKindsWithoutIcon`, where it exists, returns none).

## Icons used
- `Colored/96_mana.png`
- `Flat/White/105_coins.png`
- `Flat/White/106_wrench.png`
- `Flat/White/108_recharge.png`
- `Flat/White/110_flower.png`
- `Flat/White/119_target.png`
- `Flat/White/121_light_on.png`
- `Flat/White/129_A_drop.png`
- `Flat/White/136_heart.png`
- `Flat/White/137_heart_empty.png`
- `Flat/White/138_hp_bonus.png`
- `Flat/White/13_play.png`
- `Flat/White/140_hp_minus.png`
- `Flat/White/143_move.png`
- `Flat/White/146_hand_attack.png`
- `Flat/White/149_hand_grab.png`
- `Flat/White/14_playend.png`
- `Flat/White/150_hand_push.png`
- `Flat/White/165_land.png`
- `Flat/White/171_brush.png`
- `Flat/White/178_clock.png`
- `Flat/White/179_activity.png`
- `Flat/White/182_person.png`
- `Flat/White/18_inside.png`
- `Flat/White/203_snowflake.png`
- `Flat/White/205_leaf2.png`
- `Flat/White/217_swords.png`
- `Flat/White/224_helm.png`
- `Flat/White/237_shield_destroy.png`
- `Flat/White/23_scrolling.png`
- `Flat/White/240_fire.png`
- `Flat/White/241_accuracy.png`
- `Flat/White/242_attack.png`
- `Flat/White/243_movespeed.png`
- `Flat/White/248_bomb.png`
- `Flat/White/249_random.png`
- `Flat/White/251_power.png`
- `Flat/White/31_stretch_out.png`
- `Flat/White/42_rhombus.png`
- `Flat/White/52_sphere.png`
- `Flat/White/66_star2.png`
- `Flat/White/69_return.png`
- `Flat/White/74_microphone_off.png`
- `Flat/White/75_symbol.png`
- `Flat/White/85_sun.png`
- `Flat/White/86_moon.png`
- `Flat/White/87_sign_1.png`
- `Flat/White/90_lightning.png`
- `Flat/White/96_no.png`

## Kind → icon

### Pillars

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `BodyBuff` | `Flat/White/251_power.png` | Harm red | ▲ green (buff) |
| `BodyDebuff` | `Flat/White/251_power.png` | Harm red | ▼ red (debuff) |
| `MindBuff` | `Flat/White/121_light_on.png` | Spell violet | ▲ green (buff) |
| `MindDebuff` | `Flat/White/121_light_on.png` | Spell violet | ▼ red (debuff) |
| `SpiritBuff` | `Flat/White/87_sign_1.png` | Heal green | ▲ green (buff) |
| `SpiritDebuff` | `Flat/White/87_sign_1.png` | Heal green | ▼ red (debuff) |
| `LuckBuff` | `Flat/White/110_flower.png` | Time gold | ▲ green (buff) |
| `LuckDebuff` | `Flat/White/110_flower.png` | Time gold | ▼ red (debuff) |

### Speed and turns

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `SpeedBuff` | `Flat/White/243_movespeed.png` | Time gold | ▲ green (buff) |
| `SpeedDebuff` | `Flat/White/243_movespeed.png` | Time gold | ▼ red (debuff) |
| `TurnSpeedBuff` | `Flat/White/178_clock.png` | Time gold | ▲ green (buff) |
| `TurnSpeedDebuff` | `Flat/White/178_clock.png` | Time gold | ▼ red (debuff) |
| `ModifyTurnSpeed` | `Flat/White/178_clock.png` | Time gold | + |
| `ActionSpeedBuff` | `Flat/White/23_scrolling.png` | Time gold | ▲ green (buff) |
| `ActionSpeedDebuff` | `Flat/White/23_scrolling.png` | Time gold | ▼ red (debuff) |
| `ReflexBuff` | `Flat/White/143_move.png` | Plain white | ▲ green (buff) |
| `ReflexDebuff` | `Flat/White/143_move.png` | Plain white | ▼ red (debuff) |
| `PullForward` | `Flat/White/149_hand_grab.png` | Time gold | — |
| `PushBack` | `Flat/White/150_hand_push.png` | Time gold | — |

### Actions

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `GainActions` | `Flat/White/13_play.png` | Time gold | + |
| `LoseActions` | `Flat/White/13_play.png` | Time gold | − |
| `MaxActionsBuff` | `Flat/White/14_playend.png` | Time gold | ▲ green (buff) |
| `MaxActionsDebuff` | `Flat/White/14_playend.png` | Time gold | ▼ red (debuff) |

### Crits and hits

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `CritChanceBuff` | `Flat/White/241_accuracy.png` | Harm red | ▲ green (buff) |
| `CritChanceDebuff` | `Flat/White/241_accuracy.png` | Harm red | ▼ red (debuff) |
| `CritDebuff` | `Flat/White/241_accuracy.png` | Harm red | ▼ red (debuff) |
| `ModifyCritChance` | `Flat/White/241_accuracy.png` | Harm red | + |
| `CritDamageDebuff` | `Flat/White/119_target.png` | Harm red | ▼ red (debuff) |
| `ModifyCritDamage` | `Flat/White/119_target.png` | Harm red | + |
| `GuaranteedCrit` | `Flat/White/241_accuracy.png` | Time gold | — |
| `BurstDamage` | `Flat/White/248_bomb.png` | Harm red | — |
| `DoubleHit` | `Flat/White/217_swords.png` | Harm red | — |
| `IgnoreDefense` | `Flat/White/237_shield_destroy.png` | Harm red | — |
| `SelfDamage` | `Flat/White/182_person.png` | Harm red | − |

### Guard and reflect

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `AbsorbDamage` | `Flat/White/18_inside.png` | Guard blue | — |
| `DamageReflect` | `Flat/White/69_return.png` | Guard blue | — |
| `ReflectPhysicalDamage` | `Flat/White/69_return.png` | None | — |
| `ReflectSpellDamage` | `Flat/White/69_return.png` | Spell violet | — |
| `RetaliationDamage` | `Flat/White/146_hand_attack.png` | Harm red | — |

### Health

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `MaxHPBuff` | `Flat/White/138_hp_bonus.png` | Heal green | ▲ green (buff) |
| `MaxHPDebuff` | `Flat/White/138_hp_bonus.png` | Heal green | ▼ red (debuff) |
| `HealingReceivedBuff` | `Flat/White/136_heart.png` | Heal green | ▲ green (buff) |
| `ModifyHealing` | `Flat/White/136_heart.png` | Heal green | + |
| `HealBlock` | `Flat/White/137_heart_empty.png` | Harm red | — |
| `Lifesteal` | `Flat/White/129_A_drop.png` | Heal green | — |
| `DrainHP` | `Flat/White/140_hp_minus.png` | Harm red | — |

### Energy and spells

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `EnergyDebuff` | `Colored/96_mana.png` | own colours | ▼ red (debuff) |
| `MaxEnergyBuff` | `Flat/White/108_recharge.png` | Spell violet | ▲ green (buff) |
| `MaxEnergyDebuff` | `Flat/White/108_recharge.png` | Spell violet | ▼ red (debuff) |
| `EfficiencyBuff` | `Flat/White/106_wrench.png` | Spell violet | ▲ green (buff) |
| `EfficiencyDebuff` | `Flat/White/106_wrench.png` | Spell violet | ▼ red (debuff) |
| `ModifyEnergyCost` | `Flat/White/105_coins.png` | Spell violet | + |
| `SpellCostBuff` | `Flat/White/105_coins.png` | Spell violet | ▼ red (debuff) |
| `SpellCostDebuff` | `Flat/White/105_coins.png` | Spell violet | ▲ green (buff) |
| `SpellSizeBuff` | `Flat/White/31_stretch_out.png` | Spell violet | ▲ green (buff) |
| `SpellSizeDebuff` | `Flat/White/31_stretch_out.png` | Spell violet | ▼ red (debuff) |
| `SpellSpeedBuff` | `Flat/White/23_scrolling.png` | Spell violet | ▲ green (buff) |
| `SpellSpeedDebuff` | `Flat/White/23_scrolling.png` | Spell violet | ▼ red (debuff) |
| `RandomSkill` | `Flat/White/249_random.png` | Spell violet | — |

### Statuses

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `Stun` | `Flat/White/66_star2.png` | Time gold | — |
| `Silenced` | `Flat/White/74_microphone_off.png` | Spell violet | — |
| `ApplyStunToTarget` | `Flat/White/66_star2.png` | Time gold | + |
| `ApplyBurnToTarget` | `Flat/White/240_fire.png` | Fire | + |
| `ApplyChillToTarget` | `Flat/White/203_snowflake.png` | Ice | + |
| `StatusIncrease` | `Flat/White/179_activity.png` | Harm red | + |
| `StatusDecrease` | `Flat/White/179_activity.png` | Harm red | − |
| `StatusMultiplierBuff` | `Flat/White/179_activity.png` | Harm red | ▲ green (buff) |
| `StatusMultiplierDebuff` | `Flat/White/179_activity.png` | Harm red | ▼ red (debuff) |
| `RandomDebuff` | `Flat/White/249_random.png` | Harm red | ▼ red (debuff) |

### Cleanse

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `Cleanse` | `Flat/White/171_brush.png` | Heal green | — |
| `CleanseSelf` | `Flat/White/171_brush.png` | Heal green | — |
| `CleanseAllies` | `Flat/White/171_brush.png` | Heal green | — |
| `RemoveDamageDebuff` | `Flat/White/242_attack.png` | Heal green | × |
| `RemoveDefenseDebuff` | `Flat/White/224_helm.png` | Heal green | × |
| `RemoveSpeedDebuff` | `Flat/White/243_movespeed.png` | Heal green | × |

### Immunities

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `GrantAllStatusImmunity` | `Flat/White/179_activity.png` | Guard blue | shield |
| `GrantDOTImmunity` | `Flat/White/129_A_drop.png` | Guard blue | shield |
| `GrantStunImmunity` | `Flat/White/66_star2.png` | Time gold | shield |
| `GrantSilenceImmunity` | `Flat/White/74_microphone_off.png` | Spell violet | shield |
| `GrantElementImmunity` | `Flat/White/42_rhombus.png` | Guard blue | shield |
| `GrantFireImmunity` | `Flat/White/240_fire.png` | Fire | shield |
| `GrantWaterImmunity` | `Flat/White/129_A_drop.png` | Water | shield |
| `GrantLightningImmunity` | `Flat/White/90_lightning.png` | Lightning | shield |
| `GrantWindImmunity` | `Flat/White/205_leaf2.png` | Wind | shield |
| `GrantEarthImmunity` | `Flat/White/165_land.png` | Earth | shield |
| `GrantLightImmunity` | `Flat/White/85_sun.png` | Light | shield |
| `GrantDarknessImmunity` | `Flat/White/86_moon.png` | Darkness | shield |
| `GrantVoidImmunity` | `Flat/White/52_sphere.png` | Void | shield |
| `GrantRealityImmunity` | `Flat/White/75_symbol.png` | Reality | shield |

### Negate

| Kind | Icon | Tint | Mark |
|---|---|---|---|
| `NegateElement` | `Flat/White/96_no.png` | Generic | — |
| `NegateElementTotal` | `Flat/White/96_no.png` | Generic | + |
| `NegateElemental` | `Flat/White/96_no.png` | Spell violet | — |
