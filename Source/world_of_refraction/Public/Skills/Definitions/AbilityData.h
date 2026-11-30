
#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Equipment/Weapons/EWeaponWieldMode.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Combat/CombatConstants.h"
#include "Combat/Actions/EAbilityExecutionType.h"
#include "Skills/Definitions/ESpellElement.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "AbilityData.generated.h"

class UCharacterData;

/** Ability Data Asset - Universal skills usable by all characters Can be infused with character's innate element for status effects. */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UAbilityData : public USkillDataBase
{
    GENERATED_BODY()

public:

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EWeaponType RequiredWeaponType = EWeaponType::Sword;

    /** Off-hand wield-mode requirement for slotting this ability. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EWeaponWieldMode RequiredWieldMode = EWeaponWieldMode::Single;

    /** The element the ability is for, read by the ability slots a weapon's gem / evolution adds. (Q-098) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    ESpellElement Element = ESpellElement::Generic;

    /** True if this ability may be slotted on a weapon with the given wield mode.
     *  A Single requirement allows any mode; otherwise the modes must match. */
    UFUNCTION(BlueprintPure, Category = "Identity")
    bool AllowsWieldMode(EWeaponWieldMode WeaponWieldMode) const
    {
        return RequiredWieldMode == EWeaponWieldMode::Single || WeaponWieldMode == RequiredWieldMode;
    }

    virtual FSkillGearRequirement GetGearRequirement() const override
    {
        if (GearRequirement.Kind != ESkillGearKind::None)
        {
            return GearRequirement;
        }
        FSkillGearRequirement FromOldFields = GearRequirement;
        FromOldFields.Kind = ESkillGearKind::Weapon;
        FromOldFields.bNeedsWeaponType = true;
        FromOldFields.WeaponType = RequiredWeaponType;
        return FromOldFields;
    }

    /** Marks a basic weapon attack (vs a slottable ability). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
    bool bIsAttack = false;

    /** Physical damage type this ability delivers — the SOLE source since the weapon-side field was removed (Cluster C): the same swing delivers the same physical type on any weapon. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    EPhysicalDamageType PhysicalDamageType = EPhysicalDamageType::None;

    /** DEPRECATED (D2, meta'd Stage 12 SC7): load-only — readers use
     *  SkillMontage; only the PostLoad mirror still reads this. Hard-delete
     *  at the post-SC8 resave bake. */
    UPROPERTY(BlueprintReadOnly, Category = "Visuals", meta = (DeprecatedProperty))
    UAnimMontage *ExecutionMontage = nullptr;

    /** Attacker-side ability damage: BaseDamage (no requirement penalty any more). */
    UFUNCTION(BlueprintPure, Category = "Ability|Damage")
    int32 CalculateDamage(UCharacterData *Character, bool bIsInfused) const;

    /** @deprecated Use CalculateDamage(Character, false). Kept as a Blueprint
     *  forwarder so existing BP graphs continue to resolve; remove once those
     *  graphs are repointed. */
    UFUNCTION(BlueprintPure, Category = "Ability|Damage", meta=(DeprecatedFunction, DeprecationMessage="Use CalculateDamage(Character, false) instead."))
    int32 CalculateNormalDamage(UCharacterData *Character) const;

    /** @deprecated Use CalculateDamage(Character, true). Kept as a Blueprint
     *  forwarder so existing BP graphs continue to resolve; remove once those
     *  graphs are repointed. */
    UFUNCTION(BlueprintPure, Category = "Ability|Damage", meta=(DeprecatedFunction, DeprecationMessage="Use CalculateDamage(Character, true) instead."))
    int32 CalculateInfusedDamage(UCharacterData *Character) const;

    UFUNCTION(BlueprintPure, Category = "Ability|Energy")
    int32 CalculateEnergyCost(UCharacterData *Character, bool bIsInfused) const;

    UFUNCTION(BlueprintPure, Category = "Ability|Energy")
    int32 CalculateNormalEnergyCost(UCharacterData *Character) const;

    UFUNCTION(BlueprintPure, Category = "Ability|Energy")
    int32 CalculateInfusedEnergyCost(UCharacterData *Character) const;

    UFUNCTION(BlueprintPure, Category = "Ability|Status")
    int32 CalculateStatusBuildup(UCharacterData *Character) const;

    /** Is this a ranged ability? */
    UFUNCTION(BlueprintPure, Category = "Ability|Execution")
    bool IsRanged() const { return ExecutionType == EAbilityExecutionType::Ranged; }

    /** Is this a melee ability? */
    UFUNCTION(BlueprintPure, Category = "Ability|Execution")
    bool IsMelee() const { return ExecutionType == EAbilityExecutionType::Melee; }

    /** Is this a support ability (no damage, has buff effects)? */
    UFUNCTION(BlueprintPure, Category = "Ability|Execution")
    bool IsSupportAbility() const { return BaseDamage == 0 && HasBuffEffects(); }

    virtual bool IsAttack() const override { return bIsAttack; }

    virtual void PostLoad() override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};
