
#pragma once

#include "CoreMinimal.h"
#include "CrystalType.generated.h"

/**
 * Enum representing the crystal and augment-stone types in World of Refraction
 * Each crystal has a unique effect and color theme
 * Raw crystals = consumable items
 * Refined crystals = slot into weapons/rings
 */
UENUM(BlueprintType)
enum class ECrystalType : uint8
{
    None = 0 UMETA(Hidden),
    Garnet UMETA(DisplayName = "Garnet (Fire - Damage)"),
    Sapphire UMETA(DisplayName = "Sapphire (Water - Healing)"),
    Citrine UMETA(DisplayName = "Citrine (Lightning - Energy)"),
    Emerald UMETA(DisplayName = "Emerald (Wind - Bonus Turn)"),
    Amber UMETA(DisplayName = "Amber (Earth - Defense)"),
    Opal UMETA(DisplayName = "Opal (Light - Crit/Info)"),
    Onyx UMETA(DisplayName = "Onyx (Darkness - Silence)"),
    Amethyst UMETA(DisplayName = "Amethyst (Void - Gambling)"),
    Iolite UMETA(DisplayName = "Iolite (Reality - Cleanse)"),
    Quartz UMETA(DisplayName = "Quartz (None - Status Clear)"),
    DamageStone UMETA(DisplayName = "Damage Stone"),
    // The Ability Stone sat here and is removed, so every value below moved down one; the save version rose with it (Q-437: older saves wiped) and assets store the name, not the number. (D-175)
    DefenseStone UMETA(DisplayName = "Defense Stone"),
    // Appended after DefenseStone; stat-stone sub-types (Crit, TurnSpeed, Status,
    // Efficiency). Same append-only serialized-identity rule — do NOT reorder/insert above.
    CritStone UMETA(DisplayName = "Crit Stone"),
    TurnSpeedStone UMETA(DisplayName = "Turn Speed Stone"),
    StatusStone UMETA(DisplayName = "Status Stone"),
    EfficiencyStone UMETA(DisplayName = "Efficiency Stone"),
    // Appended after EfficiencyStone; pool stones (MaxHP, MaxEP) — raise the MaxHP/MaxEP ceiling via RecomputeMaxPools (Option B; not ESubStat-backed).
    MaxHPStone UMETA(DisplayName = "Max HP Stone"),
    MaxEPStone UMETA(DisplayName = "Max EP Stone"),
    // Appended after MaxEPStone; stat-stone sub-type — the magical-damage mirror of DamageStone (DamageStone = physical via RawDamage; SpellDamageStone = magical via SpellDamage).
    SpellDamageStone UMETA(DisplayName = "Spell Damage Stone"),
    // Appended after SpellDamageStone; stat-stone sub-type — defender-side status resistance.
    ResistanceStone UMETA(DisplayName = "Resistance Stone"),
    // Appended after ResistanceStone; the final two stat-stones — SpellSpeed and ActionSpeed.
    SpellSpeedStone UMETA(DisplayName = "Spell Speed Stone"),
    ActionSpeedStone UMETA(DisplayName = "Action Speed Stone"),
    // Appended after ActionSpeedStone; a no-substat, attach-only stone.
    DurabilityStone UMETA(DisplayName = "Durability Stone"),
    // Appended after DurabilityStone; stat-stone sub-type -> ESubStat::Luck (cluster 5f-B).
    LuckStone UMETA(DisplayName = "Luck Stone"),
    // Appended after LuckStone; stat-stone sub-type -> ESubStat::Reflex (Cluster B-3).
    ReflexStone UMETA(DisplayName = "Reflex Stone"),
    // Appended after ReflexStone; a CONSUME-ONLY effect stone: a Healing Boost on a living target, no HP on use (D-252; it was an instant heal before).
    HealingStone UMETA(DisplayName = "Healing Stone"),
    // The one stat stone; FCrystalId::StoneStat says which sub-stat it amplifies. (D-142, Q-353)
    StatStone UMETA(DisplayName = "Stat Stone"),
    // The two potions. (D-253)
    HealthPotion UMETA(DisplayName = "Health Potion"),
    EnergyPotion UMETA(DisplayName = "Energy Potion"),
    // The Action Stone. (D-282)
    ActionStone UMETA(DisplayName = "Action Stone")
};