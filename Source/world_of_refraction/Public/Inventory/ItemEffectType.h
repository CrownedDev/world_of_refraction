
#pragma once

#include "CoreMinimal.h"
#include "ItemEffectType.generated.h"

/**
 * Enum representing the different types of effects an item can produce
 * Used for categorization and effect application
 */
UENUM(BlueprintType)
enum class EItemEffectType : uint8
{
    Damage UMETA(DisplayName = "Damage (Direct HP damage)"),
    // DEAD as of AI-1: no crystal maps here anymore (Sapphire → DefyDeath, Healing Stone → RestoreHealth) and nothing reads it.
    Healing UMETA(DisplayName = "Healing (HP restore) [DEAD — see RestoreHealth/DefyDeath]"),
    EnergyRestore UMETA(DisplayName = "Energy Restore (Energy gain)"),
    BuffRawDamage UMETA(DisplayName = "Buff Raw Damage (increase outgoing attack/physical damage)"),
    BuffDefense UMETA(DisplayName = "Buff Defense (Reduce incoming damage)"),
    GrantBonusTurn UMETA(DisplayName = "Grant Bonus Turn (delayed extra turn — Emerald)"),
    BuffCrit UMETA(DisplayName = "Buff Crit (Increase crit chance)"),
    Silence UMETA(DisplayName = "Silence (Prevent energy gain)"),
    Cleanse UMETA(DisplayName = "Cleanse (Remove debuffs)"),
    Gamble UMETA(DisplayName = "Gamble (Random effects)"),
    // StatusClear — Quartz consumable: clears a portion of the target's status bar.
    StatusClear UMETA(DisplayName = "Status Clear (Quartz bar clear)"),
    Repair UMETA(DisplayName = "Weapon Repair"),
    // Appended (=12).
    None UMETA(DisplayName = "None (no consumable effect)"),
    // Appended (=13). Directional TurnSpeedStone consumable — pure-stat turn-speed
    // buff/debuff (no turn mechanic; distinct from Emerald's GrantBonusTurn). Runtime-
    // derived only (never serialized), so the append needs no CoreRedirect.
    // OBSOLETE (B-170h): its only source, TurnSpeedStone, is retired (B-353), and Turn Speed with it (B-170g). Kept
    // (append-only); ItemExecutor's case goes with the speed timeline.
    BuffTurnSpeed UMETA(DisplayName = "Buff Turn Speed (stone turn-speed buff/debuff)"),
    // Appended (=14).
    BuffStatusMultiplier UMETA(DisplayName = "Buff Status Multiplier (stone status buff/debuff)"),
    // Appended (=15).
    BuffEfficiency UMETA(DisplayName = "Buff Efficiency (stone efficiency buff/debuff)"),
    // Appended (=16/=17).
    BuffMaxHP UMETA(DisplayName = "Buff Max HP (stone max-HP buff/debuff)"),
    BuffMaxEP UMETA(DisplayName = "Buff Max EP (stone max-EP buff/debuff)"),
    // Appended (=18).
    BuffSpellDamage UMETA(DisplayName = "Buff Spell Damage (stone spell-damage buff/debuff)"),
    // Appended (=19).
    BuffResistance UMETA(DisplayName = "Buff Resistance (stone status-resist buff/debuff)"),
    // Appended. Directional SpellSpeedStone / ActionSpeedStone consumables —
    // SpellSpeedBuff/Debuff (cast montage) and ActionSpeedBuff/Debuff (ability/attack
    // montage) PlayRate. Runtime-derived only, so the appends need no CoreRedirect.
    BuffSpellSpeed UMETA(DisplayName = "Buff Spell Speed (stone cast-speed buff/debuff)"),
    BuffActionSpeed UMETA(DisplayName = "Buff Action Speed (stone action-speed buff/debuff)"),
    // Appended (5f-C). Directional stone consumables for the crit split:
    //  - BuffCritDamage: directional crit-DAMAGE — ally ModifyCritDamage (buff) / enemy CritDamageDebuff
    //    (the paired debuff GetCritDamageMultiplier subtracts, floored at x1.0). Matches the attached CritStone.
    //  - BuffLuck: directional LuckBuff/LuckDebuff (LuckStone) — lifts ALL luck consumers via
    //    GetEquipmentModifiedLuck. Runtime-derived only (never serialized), so the appends need no CoreRedirect.
    BuffCritDamage UMETA(DisplayName = "Buff Crit Damage (stone crit-damage buff)"),
    BuffLuck UMETA(DisplayName = "Buff Luck (stone luck buff/debuff)"),
    // Appended (Cluster B-6).
    BuffReflex UMETA(DisplayName = "Buff Reflex (stone reflex buff/debuff)"),
    // Appended (C2c). (D-252)
    RestoreHealth UMETA(DisplayName = "Restore Health (gives HP on use)"),
    // Appended (AI-1).
    DefyDeath UMETA(DisplayName = "Defy Death (Sapphire Last Stand / revive)"),
    // Appended (B-577, D-252).
    HealingBoost UMETA(DisplayName = "Healing Boost (Healing Stone)"),
    // Appended (B-645, D-282).
    SecondWind UMETA(DisplayName = "Second Wind (Action Stone)")
};