// ItemEffectType.h
// Defines the different types of effects items can have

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
    // DEAD as of AI-1: no crystal maps here anymore (Sapphire → DefyDeath, Healing Stone →
    // RestoreHealth) and nothing reads it. Kept (append-only serialized-ordinal stability); do
    // NOT reuse for a new meaning — add a new appended value instead.
    Healing UMETA(DisplayName = "Healing (HP restore) [DEAD — see RestoreHealth/DefyDeath]"),
    EnergyRestore UMETA(DisplayName = "Energy Restore (Energy gain)"),
    BuffRawDamage UMETA(DisplayName = "Buff Raw Damage (increase outgoing attack/physical damage)"),
    BuffDefense UMETA(DisplayName = "Buff Defense (Reduce incoming damage)"),
    GrantBonusTurn UMETA(DisplayName = "Grant Bonus Turn (delayed extra turn — Emerald)"),
    BuffCrit UMETA(DisplayName = "Buff Crit (Increase crit chance)"),
    Silence UMETA(DisplayName = "Silence (Prevent energy gain)"),
    Cleanse UMETA(DisplayName = "Cleanse (Remove debuffs)"),
    Gamble UMETA(DisplayName = "Gamble (Random effects)"),
    // StatusClear — Quartz consumable: clears a portion of the target's status
    // bar. Renamed in place from the removed Transform value (item-system-redesign);
    // see the EItemEffectType Transform->StatusClear redirect in DefaultEngine.ini.
    StatusClear UMETA(DisplayName = "Status Clear (Quartz bar clear)"),
    Repair UMETA(DisplayName = "Weapon Repair"),
    // Appended (=12). No consumable effect — used by attach-only crystals like
    // DurabilityStone so UseItem's dispatch finds no case and falls to the default
    // "not a usable consumable" arm. Runtime-derived only (never serialized),
    // so the append needs no CoreRedirect.
    None UMETA(DisplayName = "None (no consumable effect)"),
    // Appended (=13). Directional TurnSpeedStone consumable — pure-stat turn-speed
    // buff/debuff (no turn mechanic; distinct from Emerald's GrantBonusTurn). Runtime-
    // derived only (never serialized), so the append needs no CoreRedirect.
    // OBSOLETE (B-170h): its only source, TurnSpeedStone, is retired (B-353), and Turn Speed with it (B-170g). Kept
    // (append-only); ItemExecutor's case goes with the speed timeline.
    BuffTurnSpeed UMETA(DisplayName = "Buff Turn Speed (stone turn-speed buff/debuff)"),
    // Appended (=14). Directional StatusStone consumable — transient StatusMultiplier
    // buff/debuff (Step-5b layer, separate from the attached form's base-stat getter).
    // Runtime-derived only (never serialized), so the append needs no CoreRedirect.
    BuffStatusMultiplier UMETA(DisplayName = "Buff Status Multiplier (stone status buff/debuff)"),
    // Appended (=15). Directional EfficiencyStone consumable — transient Efficiency
    // buff/debuff (folded into GetEffectiveEfficiencyMultiplier; reaches BD/EP/durability).
    // Runtime-derived only (never serialized), so the append needs no CoreRedirect.
    BuffEfficiency UMETA(DisplayName = "Buff Efficiency (stone efficiency buff/debuff)"),
    // Appended (=16/=17). Directional pool-stone consumables — transient MaxHP/MaxEnergy
    // buff/debuff (folded into RecomputeMaxPools via the P2b subscribe trigger). Runtime-
    // derived only (never serialized), so the appends need no CoreRedirect.
    BuffMaxHP UMETA(DisplayName = "Buff Max HP (stone max-HP buff/debuff)"),
    BuffMaxEP UMETA(DisplayName = "Buff Max EP (stone max-EP buff/debuff)"),
    // Appended (=18). Directional SpellDamageStone consumable — transient SpellDamage
    // buff/debuff, read SPELL-only in GetStatusEffectDamageModifier (the magical mirror
    // of BuffRawDamage). Runtime-derived only (never serialized), so the append needs
    // no CoreRedirect.
    BuffSpellDamage UMETA(DisplayName = "Buff Spell Damage (stone spell-damage buff/debuff)"),
    // Appended (=19). Directional ResistanceStone consumable — blanket ModifyStatusResist
    // (ally +mag = more status resist; enemy -mag = vulnerability/amplified buildup).
    // Runtime-derived only (never serialized), so the append needs no CoreRedirect.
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
    // Appended (Cluster B-6). Directional ReflexStone consumable — transient ReflexBuff/ReflexDebuff,
    // read by UDefenseSystem::GetEffectiveDefenseInputWindow (B-5) as (ReflexBuff - ReflexDebuff): ally
    // widens their defense window, enemy's narrows. Runtime-derived only (never serialized), so the
    // append needs no CoreRedirect.
    BuffReflex UMETA(DisplayName = "Buff Reflex (stone reflex buff/debuff)"),
    // Appended (C2c). An item that gives HP on use. It was the Healing Stone until D-252 made the stone a
    // boost (HealingBoost below); no item maps to it until the Health Potion (B-579). The AI's low-HP heal
    // looks for this. Runtime-derived only (never serialized), so the append needs no CoreRedirect.
    RestoreHealth UMETA(DisplayName = "Restore Health (gives HP on use)"),
    // Appended (AI-1). Sapphire's defy-death form — Last Stand on a living target / revive on a dead
    // one (routes to ExecuteDefyDeathEffect). Repointed off EItemEffectType::Healing so the AI can
    // tell defy-death apart from a real heal (RestoreHealth). Runtime-derived only (never
    // serialized), so the append needs no CoreRedirect.
    DefyDeath UMETA(DisplayName = "Defy Death (Sapphire Last Stand / revive)"),
    // Appended (B-577, D-252). The Healing Stone: a Healing Boost on a living target (the healing it receives is
    // raised for some turns), no HP on use. Not a heal, so the AI's low-HP heal does not pick it. Runtime-derived
    // only (never serialized), so the append needs no CoreRedirect.
    HealingBoost UMETA(DisplayName = "Healing Boost (Healing Stone)"),
    // Appended (B-645, D-282). The Action Stone's combat use: +1 action at the start of each of the user's next turns
    // (CrystalEffectTable::GetSecondWindTurns). Runtime-derived only (never serialized), so the append needs no CoreRedirect.
    SecondWind UMETA(DisplayName = "Second Wind (Action Stone)")
};