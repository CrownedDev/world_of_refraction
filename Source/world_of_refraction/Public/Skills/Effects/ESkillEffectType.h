
#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Combat/Elements/ElementTable.h"
#include "ESkillEffectType.generated.h"

/**
 * Unified status effect types - ELEMENT AGNOSTIC
 * Effects are generic mechanics, elements provide display names
 * Example: DOT + Fire = "Fire DoT", DOT + Lightning = "Lightning DoT" (Q-064a2)
 *
 * MIGRATION NOTE: Replaces both old ESkillEffectType (13 values) and ESkillEffectType (55+ values)
 */
UENUM(BlueprintType)
enum class ESkillEffectType : uint8
{
    None UMETA(DisplayName = "None"),

    /** Damage over time - display varies by element */
    DOT UMETA(DisplayName = "Damage Over Time"),

    /** RETIRED (D-056): reads nothing; turn order reads the Turn Speed family. Kept (append-only), hidden,
     *  and refused by EffectDefinition validation. */
    SpeedDebuff UMETA(Hidden, DisplayName = "Speed Debuff"),

    /** Defense reduction - display varies by element */
    DefenseDebuff UMETA(DisplayName = "Defense Debuff"),

    /** LEGACY (B-268): stored as CritChanceDebuff (ResolveLegacyAlias). Hidden; author CritChanceDebuff. */
    CritDebuff UMETA(Hidden, DisplayName = "Crit Chance Debuff"),

    /** LEGACY (B-268): read by nothing. Not aliased: EnergyDrain is a per-turn payout, a different effect
     *  (Q-268). Hidden; validation warns. */
    EnergyDebuff UMETA(Hidden, DisplayName = "Energy Debuff"),

    /** Skip turn / stun - display varies by element */
    SkipTurn UMETA(DisplayName = "Skip Turn"),

    /** LEGACY bar-cap trigger (superseded by RandomSkill); read by nothing when authored. Hidden; validation warns. */
    RandomDebuff UMETA(Hidden, DisplayName = "Random Stat Debuff"),

    /** Burst damage (Reality/Raw mode) */
    BurstDamage UMETA(DisplayName = "Burst Damage"),

    MindBuff UMETA(DisplayName = "Mind Buff (All Mind Sub-Stats)"),
    MindDebuff UMETA(DisplayName = "Mind Debuff (All Mind Sub-Stats)"),
    BodyBuff UMETA(DisplayName = "Body Buff (All Body Sub-Stats)"),
    BodyDebuff UMETA(DisplayName = "Body Debuff (All Body Sub-Stats)"),
    SpiritBuff UMETA(DisplayName = "Spirit Buff (All Spirit Sub-Stats)"),
    SpiritDebuff UMETA(DisplayName = "Spirit Debuff (All Spirit Sub-Stats)"),

    SpellCostBuff UMETA(DisplayName = "Spell Cost Buff"),
    SpellCostDebuff UMETA(DisplayName = "Spell Cost Debuff"),
    SpellDamageBuff UMETA(DisplayName = "Spell Damage Buff"),
    SpellDamageDebuff UMETA(DisplayName = "Spell Damage Debuff"),
    StatusMultiplierBuff UMETA(DisplayName = "Status Multiplier Buff"),
    StatusMultiplierDebuff UMETA(DisplayName = "Status Multiplier Debuff"),
    CritChanceBuff UMETA(DisplayName = "Crit Chance Buff"),
    CritChanceDebuff UMETA(DisplayName = "Crit Chance Debuff"),
    SpellSpeedBuff UMETA(DisplayName = "Spell Speed Buff"),
    SpellSpeedDebuff UMETA(DisplayName = "Spell Speed Debuff"),

    DefenseBuff UMETA(DisplayName = "Defense Buff"),
    ActionSpeedBuff UMETA(DisplayName = "Action Speed Buff"),
    ActionSpeedDebuff UMETA(DisplayName = "Action Speed Debuff"),
    // TODO: spell-only counterpart (SpellDamageBuff) pending — see forward list. DamageBuff=all,
    //       RawDamageBuff=physical, SpellDamageBuff=spell would be the symmetric trio.
    RawDamageBuff UMETA(DisplayName = "Raw Damage Buff"),
    RawDamageDebuff UMETA(DisplayName = "Raw Damage Debuff"),

    MaxEnergyBuff UMETA(DisplayName = "Max Energy Buff"),
    MaxEnergyDebuff UMETA(DisplayName = "Max Energy Debuff"),
    ResistanceBuff UMETA(DisplayName = "Resistance Buff"),
    ResistanceDebuff UMETA(DisplayName = "Resistance Debuff"),
    SpellSizeBuff UMETA(DisplayName = "Spell Size Buff"),
    SpellSizeDebuff UMETA(DisplayName = "Spell Size Debuff"),
    // OBSOLETE (B-170h): the Turn Speed family is retired with action pips (B-170g, Q-170h). Still read by the speed
    // timeline while wor.Turns.ActionPips is 0; validation warns on new authoring. Kept (append-only).
    TurnSpeedBuff UMETA(DisplayName = "Turn Speed Buff"),
    TurnSpeedDebuff UMETA(DisplayName = "Turn Speed Debuff"),
    LuckBuff UMETA(DisplayName = "Luck Buff"),
    LuckDebuff UMETA(DisplayName = "Luck Debuff"),

    DamageBuff UMETA(DisplayName = "Damage Buff (Generic)"),
    DamageDebuff UMETA(DisplayName = "Damage Debuff (Generic)"),
    /** RETIRED (D-056): reads nothing, like SpeedDebuff. Hidden and refused by validation. */
    SpeedBuff UMETA(Hidden, DisplayName = "Speed Buff (Generic)"),

    EnergyRestore UMETA(DisplayName = "Energy Restore"),
    EnergyDrain UMETA(DisplayName = "Energy Drain"),
    HealthRestore UMETA(DisplayName = "Health Restore"),
    Heal UMETA(DisplayName = "Heal (Instant)"),

    RetaliationDamage UMETA(DisplayName = "Retaliation Damage"),
    SelfDamage UMETA(DisplayName = "Self Damage"),

    Cleanse UMETA(DisplayName = "Cleanse (Remove All Debuffs)"),
    RemoveSpeedDebuff UMETA(DisplayName = "Remove Speed Debuff"),
    RemoveDamageDebuff UMETA(DisplayName = "Remove Damage Debuff"),
    RemoveDefenseDebuff UMETA(DisplayName = "Remove Defense Debuff"),

    /** Stun - target can only Attack or Defend, blocks Ability/Spell/Item */
    Stun UMETA(DisplayName = "Stun (Attack/Defend Only)"),

    /** Block all healing - any heal source returns 0 */
    HealBlock UMETA(DisplayName = "Heal Block"),

    /** Seals SILENCE_SEALED_EP_FRACTION of max EP: every EP spend pays from the rest (D-038, D-070) */
    Silenced UMETA(DisplayName = "Silenced"),

    /** Forces target to use a random skill from their loadout on a random enemy */
    RandomSkill UMETA(DisplayName = "Random Skill (Loss of Control)"),

    // Stat Modifiers (percent-based, passive layer)
    ModifyDamageDealt UMETA(DisplayName = "Damage Up"),
    // ModifyDamageTaken was split into ReduceDamageTaken (buff) / IncreaseDamageTaken (debuff) — see item-system-redesign Phase 1.
    ReduceDamageTaken UMETA(DisplayName = "Reduce Damage Taken"),
    // DEAD — healer-side healing modifier; no live path (ApplyHealing + CalculateHealing deleted 2026-06).
    ModifyHealing UMETA(Hidden, DisplayName = "Healing Up"),
    ModifyCritChance UMETA(DisplayName = "Crit Chance Up"),
    ModifyCritDamage UMETA(DisplayName = "Crit Damage Up"),
    ModifyEnergyCost UMETA(DisplayName = "Energy Cost Down"),
    // OBSOLETE (B-170h): retired with action pips like TurnSpeedBuff / TurnSpeedDebuff (B-170g). Kept (append-only).
    ModifyTurnSpeed UMETA(DisplayName = "Turn Speed Up"),
    ModifyStatusResist UMETA(DisplayName = "Status Resist Up"),

    // Resource Changes
    RestoreHPPercent UMETA(DisplayName = "Restore HP %"),
    RestoreEnergyPercent UMETA(DisplayName = "Restore Energy %"),
    DrainHP UMETA(DisplayName = "Drain HP"),
    DrainEnergy UMETA(DisplayName = "Drain Energy"),

    // Defensive
    DamageReflect UMETA(DisplayName = "Reflect"),
    ReflectPhysicalDamage UMETA(DisplayName = "Reflect Physical"),
    ReflectSpellDamage UMETA(DisplayName = "Reflect Spell"),
    Lifesteal UMETA(DisplayName = "Lifesteal"),
    AbsorbDamage UMETA(DisplayName = "Absorb"),

    // Trigger-type immunities — block buildup when the resolved bar-cap trigger matches.
    GrantDOTImmunity UMETA(DisplayName = "DOT Immunity"),
    GrantStunImmunity UMETA(DisplayName = "Stun Immunity"),
    GrantSilenceImmunity UMETA(DisplayName = "Silence Immunity"),
    GrantAllStatusImmunity UMETA(DisplayName = "All-Status Immunity"),

    // Per-element immunities — block buildup when the incoming Element matches.
    GrantFireImmunity UMETA(DisplayName = "Fire Immunity"),
    GrantWaterImmunity UMETA(DisplayName = "Water Immunity"),
    GrantEarthImmunity UMETA(DisplayName = "Earth Immunity"),
    GrantWindImmunity UMETA(DisplayName = "Wind Immunity"),
    GrantLightImmunity UMETA(DisplayName = "Light Immunity"),
    GrantDarknessImmunity UMETA(DisplayName = "Darkness Immunity"),
    GrantLightningImmunity UMETA(DisplayName = "Lightning Immunity"),
    GrantVoidImmunity UMETA(DisplayName = "Void Immunity"),
    GrantRealityImmunity UMETA(DisplayName = "Reality Immunity"),

    // Status Application on Trigger
    ApplyBurnToTarget UMETA(DisplayName = "Apply Burn"),
    ApplyChillToTarget UMETA(DisplayName = "Apply Chill"),
    ApplyStunToTarget UMETA(DisplayName = "Apply Stun"),
    CleanseSelf UMETA(DisplayName = "Cleanse Self"),
    CleanseAllies UMETA(DisplayName = "Cleanse Allies"),

    // Special Mechanics
    // B-170d (Q-170f): shown as Extra Turn (a whole bonus turn, as built); the member keeps its serialized name.
    ExtraAction UMETA(DisplayName = "Extra Turn"),
    GuaranteedCrit UMETA(DisplayName = "Guaranteed Crit"),
    IgnoreDefense UMETA(DisplayName = "Ignore Defense"),
    DoubleHit UMETA(DisplayName = "Double Hit"),
    // LastStand: a death-DENIAL effect (intercepts a lethal HP<=0 blow and restores HP), NOT a resurrection.
    LastStand UMETA(DisplayName = "Last Stand"),

    // ==================== ITEM SYSTEM REDESIGN (Phase 1) ==================== Appended (not mid-inserted) to preserve .uasset enum-by-value stamping.
    IncreaseDamageTaken UMETA(DisplayName = "Increase Damage Taken"),

    /** Builds up the target's status-bar gauge in the resolved cast element. */
    StatusIncrease UMETA(DisplayName = "Status Increase (Build Gauge)"),

    /** Reduces the target's status-bar gauge by a flat amount. */
    StatusDecrease UMETA(DisplayName = "Status Decrease (Reduce Gauge)"),

    // ==================== EFFICIENCY (transient — H0) ==================== Appended (not mid-inserted) to preserve enum-by-value stamping.
    EfficiencyBuff UMETA(DisplayName = "Efficiency Buff"),
    EfficiencyDebuff UMETA(DisplayName = "Efficiency Debuff"),

    // ==================== POOL — MAX HP (transient — P2a) ==================== Appended (not mid-inserted) to preserve enum-by-value stamping.
    MaxHPBuff UMETA(DisplayName = "Max HP Buff"),
    MaxHPDebuff UMETA(DisplayName = "Max HP Debuff"),

    // ==================== CRIT DAMAGE DEBUFF (transient — 5f-C) ==================== Appended (not mid-inserted) to preserve enum-by-value stamping.
    CritDamageDebuff UMETA(DisplayName = "Crit Damage Debuff"),

    // ==================== REFLEX (transient — Cluster B-4) ==================== Appended (not mid-inserted) to preserve enum-by-value stamping.
    ReflexBuff UMETA(DisplayName = "Reflex Buff"),
    ReflexDebuff UMETA(DisplayName = "Reflex Debuff"),

    // ==================== HEALING RECEIVED (recipient-side — HealBlock mirror) ==================== Appended (not mid-inserted) to preserve enum-by-value stamping.
    HealingReceivedBuff UMETA(DisplayName = "Healing Boost"),

    // ==================== ROW MOVES (D-096, B-180) ==================== Appended (not mid-inserted) to preserve enum-by-value stamping.
    PushBack UMETA(DisplayName = "Push Back (one row)"),
    PullForward UMETA(DisplayName = "Pull Forward (one row)"),

    // Element-keyed forms; the effect's Element picks the element.
    GrantElementImmunity UMETA(DisplayName = "Element Immunity (by element)"),
    ApplyDOTOnHit UMETA(DisplayName = "Apply DoT on Hit (by element)"),

    // The absorbing family as authored payloads. (D-092)
    NegateDamage UMETA(DisplayName = "Negate Damage (Barrier)"),
    NegatePhysical UMETA(DisplayName = "Negate Physical Damage (Shield)"),
    NegateElement UMETA(DisplayName = "Negate Element Damage (Ward, by element)"),
    NegateElemental UMETA(DisplayName = "Negate Elemental Damage (Ward, every element)"),
    NegateDamageTotal UMETA(DisplayName = "Negate Damage in Total (Barrier pool)"),
    NegateElementTotal UMETA(DisplayName = "Negate Element Damage in Total (Ward pool, by element)"),

    // What a full Ice bar fires (ElementTable's Ice row). (D-029, D-090)
    IceBreak UMETA(DisplayName = "Ice Break (slow + damage)"),

    // Effects that give or take banked actions (wor.Turns.ActionPips). (Q-170g, D-051)
    GainActions UMETA(DisplayName = "Gain Action"),
    LoseActions UMETA(DisplayName = "Lose Action"),
    MaxActionsBuff UMETA(DisplayName = "Max Actions Up"),
    MaxActionsDebuff UMETA(DisplayName = "Max Actions Down")
};

namespace SkillEffectClassification
{
    // S-14: every payload that gives HP back (a flat or a % restore), for the heal target and the AI's heal pick
    inline bool IsHealthRestore(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::Heal || Type == ESkillEffectType::HealthRestore || Type == ESkillEffectType::RestoreHPPercent;
    }

    inline bool IsEnergyRestore(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::EnergyRestore || Type == ESkillEffectType::RestoreEnergyPercent;
    }

    // D-092
    inline bool IsReflect(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::DamageReflect || Type == ESkillEffectType::ReflectPhysicalDamage
               || Type == ESkillEffectType::ReflectSpellDamage;
    }

    inline bool IsNegate(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::NegateDamage || Type == ESkillEffectType::NegatePhysical
               || Type == ESkillEffectType::NegateElement || Type == ESkillEffectType::NegateElemental
               || Type == ESkillEffectType::NegateDamageTotal || Type == ESkillEffectType::NegateElementTotal;
    }

    inline bool IsNegatePool(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::NegateDamageTotal || Type == ESkillEffectType::NegateElementTotal;
    }

    inline bool IsActionChange(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::GainActions || Type == ESkillEffectType::LoseActions;
    }

    inline bool CountsWholeActions(ESkillEffectType Type)
    {
        return IsActionChange(Type) || Type == ESkillEffectType::MaxActionsBuff || Type == ESkillEffectType::MaxActionsDebuff;
    }

    inline ESkillEffectType ResolveLegacyAlias(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::CritDebuff ? ESkillEffectType::CritChanceDebuff : Type;
    }

    inline ESkillEffectType GetElementImmunityType(ESpellElement Element)
    {
        return ElementTable::ForElement(Element).Immunity;
    }

    inline ESkillEffectType ResolveKeyed(ESkillEffectType Type, ESpellElement Element)
    {
        if (Type == ESkillEffectType::GrantElementImmunity)
        {
            const ESkillEffectType Old = GetElementImmunityType(Element);
            return Old != ESkillEffectType::None ? Old : Type;
        }
        if (Type == ESkillEffectType::ApplyDOTOnHit)
        {
            if (Element == ESpellElement::Fire)
            {
                return ESkillEffectType::ApplyBurnToTarget;
            }
            if (Element == ESpellElement::Water)
            {
                return ESkillEffectType::ApplyChillToTarget;
            }
        }
        return Type;
    }

    // Q-268
    inline bool HasNoReader(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::EnergyDebuff || Type == ESkillEffectType::RandomDebuff;
    }

    // D-056
    inline bool IsRetired(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::SpeedBuff || Type == ESkillEffectType::SpeedDebuff;
    }

    // Q-170h
    inline bool IsTurnSpeedFamily(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::TurnSpeedBuff || Type == ESkillEffectType::TurnSpeedDebuff
               || Type == ESkillEffectType::ModifyTurnSpeed;
    }

    // D-054, Q-267
    inline bool IsSignAware(ESkillEffectType Type)
    {
        return Type == ESkillEffectType::ModifyStatusResist || Type == ESkillEffectType::ModifyTurnSpeed
               || Type == ESkillEffectType::ModifyEnergyCost;
    }

    inline bool IsBuff(ESkillEffectType Type, float Magnitude)
    {
        switch (Type)
        {
        case ESkillEffectType::MindBuff:
        case ESkillEffectType::BodyBuff:
        case ESkillEffectType::SpiritBuff:
        case ESkillEffectType::DamageBuff:
        case ESkillEffectType::DefenseBuff:
        case ESkillEffectType::SpeedBuff:
        case ESkillEffectType::CritChanceBuff:
        case ESkillEffectType::SpellSpeedBuff:
        case ESkillEffectType::ActionSpeedBuff:
        case ESkillEffectType::RawDamageBuff:
        case ESkillEffectType::SpellDamageBuff:
        case ESkillEffectType::StatusMultiplierBuff:
        case ESkillEffectType::EfficiencyBuff:
        case ESkillEffectType::SpellCostBuff:
        case ESkillEffectType::ResistanceBuff:
        case ESkillEffectType::SpellSizeBuff:
        case ESkillEffectType::MaxEnergyBuff:
        case ESkillEffectType::MaxHPBuff:
        case ESkillEffectType::TurnSpeedBuff:
        case ESkillEffectType::LuckBuff:
        case ESkillEffectType::ReflexBuff:
        case ESkillEffectType::HealthRestore:
        case ESkillEffectType::EnergyRestore:
        case ESkillEffectType::ModifyDamageDealt:
        case ESkillEffectType::ReduceDamageTaken:
        case ESkillEffectType::ModifyHealing:
        case ESkillEffectType::ModifyCritChance:
        case ESkillEffectType::ModifyCritDamage:
        case ESkillEffectType::RestoreHPPercent:
        case ESkillEffectType::RestoreEnergyPercent:
        case ESkillEffectType::DamageReflect:
        case ESkillEffectType::ReflectPhysicalDamage:
        case ESkillEffectType::ReflectSpellDamage:
        case ESkillEffectType::Lifesteal:
        case ESkillEffectType::AbsorbDamage:
        case ESkillEffectType::GrantDOTImmunity:
        case ESkillEffectType::GrantStunImmunity:
        case ESkillEffectType::GrantSilenceImmunity:
        case ESkillEffectType::GrantAllStatusImmunity:
        case ESkillEffectType::GrantFireImmunity:
        case ESkillEffectType::GrantWaterImmunity:
        case ESkillEffectType::GrantEarthImmunity:
        case ESkillEffectType::GrantWindImmunity:
        case ESkillEffectType::GrantLightImmunity:
        case ESkillEffectType::GrantDarknessImmunity:
        case ESkillEffectType::GrantLightningImmunity:
        case ESkillEffectType::GrantVoidImmunity:
        case ESkillEffectType::GrantRealityImmunity:
        case ESkillEffectType::GrantElementImmunity:
        case ESkillEffectType::CleanseSelf:
        case ESkillEffectType::CleanseAllies:
        case ESkillEffectType::ExtraAction:
        case ESkillEffectType::GuaranteedCrit:
        case ESkillEffectType::IgnoreDefense:
        case ESkillEffectType::DoubleHit:
        case ESkillEffectType::LastStand:
        case ESkillEffectType::StatusDecrease:
        case ESkillEffectType::HealingReceivedBuff:
        case ESkillEffectType::NegateDamage:
        case ESkillEffectType::NegatePhysical:
        case ESkillEffectType::NegateElement:
        case ESkillEffectType::NegateElemental:
        case ESkillEffectType::NegateDamageTotal:
        case ESkillEffectType::NegateElementTotal:
        case ESkillEffectType::GainActions:
        case ESkillEffectType::MaxActionsBuff:
            return true;
        default:
            return IsSignAware(Type) && Magnitude > 0.0f;
        }
    }

    inline bool IsDebuff(ESkillEffectType Type, float Magnitude)
    {
        switch (Type)
        {
        case ESkillEffectType::MindDebuff:
        case ESkillEffectType::BodyDebuff:
        case ESkillEffectType::SpiritDebuff:
        case ESkillEffectType::DamageDebuff:
        case ESkillEffectType::DefenseDebuff:
        case ESkillEffectType::SpeedDebuff:
        case ESkillEffectType::CritDebuff:
        case ESkillEffectType::CritChanceDebuff:
        case ESkillEffectType::SpellSpeedDebuff:
        case ESkillEffectType::EnergyDebuff:
        case ESkillEffectType::ActionSpeedDebuff:
        case ESkillEffectType::RawDamageDebuff:
        case ESkillEffectType::SpellDamageDebuff:
        case ESkillEffectType::StatusMultiplierDebuff:
        case ESkillEffectType::EfficiencyDebuff:
        case ESkillEffectType::SpellCostDebuff:
        case ESkillEffectType::ResistanceDebuff:
        case ESkillEffectType::SpellSizeDebuff:
        case ESkillEffectType::MaxEnergyDebuff:
        case ESkillEffectType::MaxHPDebuff:
        case ESkillEffectType::TurnSpeedDebuff:
        case ESkillEffectType::LuckDebuff:
        case ESkillEffectType::ReflexDebuff:
        case ESkillEffectType::CritDamageDebuff:
        case ESkillEffectType::DOT:
        case ESkillEffectType::SkipTurn:
        case ESkillEffectType::RandomDebuff:
        case ESkillEffectType::Stun:
        case ESkillEffectType::HealBlock:
        case ESkillEffectType::Silenced:
        case ESkillEffectType::RandomSkill:
        case ESkillEffectType::IceBreak:
        case ESkillEffectType::SelfDamage:
        case ESkillEffectType::IncreaseDamageTaken:
        case ESkillEffectType::DrainHP:
        case ESkillEffectType::DrainEnergy:
        case ESkillEffectType::ApplyBurnToTarget:
        case ESkillEffectType::ApplyChillToTarget:
        case ESkillEffectType::ApplyStunToTarget:
        case ESkillEffectType::ApplyDOTOnHit:
        case ESkillEffectType::StatusIncrease:
        case ESkillEffectType::LoseActions:
        case ESkillEffectType::MaxActionsDebuff:
            return true;
        default:
            return IsSignAware(Type) && Magnitude < 0.0f;
        }
    }
}
