
#pragma once

#include "CoreMinimal.h"
#include "Skills/Definitions/SkillDataBase.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Field/FieldSkillTypes.h"
#include "Combat/Resistance/EWoRDamageType.h"
#include "Skills/Effects/ESkillEffectType.h"
#include "Skills/Definitions/SpellSchool.h"
#include "Equipment/Weapons/WeaponData.h"
#include "Combat/CombatConstants.h"
#include "NiagaraSystem.h"
#include "Combat/Defense/EDefenseType.h"
#include "Combat/Actions/ActionStatModifiers.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "SpellData.generated.h"

class UCharacterData;
class UEvolutionItemData;

/** Spell Data Asset - Element-locked magical abilities Supports mode toggle system (Elemental vs Raw/Construct). */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API USpellData : public USkillDataBase
{
    GENERATED_BODY()

public:
    USpellData() { ExecutionType = EAbilityExecutionType::Ranged; }

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    ESpellElement Element = ESpellElement::Fire;

    /** A Water spell that deals Ice. (D-029, Q-145b) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    bool bDealsIce = false;

    bool IsIceKeyValid() const { return !bDealsIce || Element == ESpellElement::Water || Element == ESpellElement::Generic; }

    EWoRDamageType GetDealtTypeOverride(ESpellElement CastElement) const
    {
        return bDealsIce && CastElement == ESpellElement::Water ? EWoRDamageType::Ice
                                                                                                    : EWoRDamageType::None;
    }

    /** B-214b (FieldAbilities "Movement -> aura"): the aura this spell is, if any. An elemental variant (Element a real
     *  element) unlocks the movement types of its aura for its element once any character ranks it high enough
     *  (UFieldSkillUnlockSubsystem). None for every other spell. TODO: Crown marks the aura spells (Crown's table). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EFieldAura FieldAura = EFieldAura::None;

    /** Authored school (D-163: one of six). Read GetSchool(). The default stays Conjuration: changing it would
     *  silently re-tag every asset saved at the default (B-374). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    ESpellSchool School = ESpellSchool::Conjuration;

    // D-163
    ESpellSchool GetSchool() const { return SpellSchools::ToCurrent(School); }

    /** Required evolution crystal to use this spell (nullptr = no requirement, only for evolution spells) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements")
    UEvolutionItemData *RequiredEvolutionCrystal = nullptr;

    // Q-520
    virtual FSkillGearRequirement GetGearRequirement() const override
    {
        if (GearRequirement.Kind != ESkillGearKind::None || !RequiredEvolutionCrystal)
        {
            return GearRequirement;
        }
        FSkillGearRequirement FromOldFields = GearRequirement;
        FromOldFields.Kind = ESkillGearKind::Evolution;
        FromOldFields.Evolution = RequiredEvolutionCrystal;
        return FromOldFields;
    }

    /** DEPRECATED (D2, meta'd Stage 12 SC7): load-only — readers use
     *  SkillMontage; only the PostLoad mirror still reads this. Hard-delete
     *  at the post-SC8 resave bake. */
    UPROPERTY(BlueprintReadOnly, Category = "Visuals", meta = (DeprecatedProperty))
    UAnimMontage *CastAnimation = nullptr;

    /** DEPRECATED (D6, meta'd Stage 12 SC7): load-only — became the Cast
     *  entry's Trail; readers use the entry (empty-CastArray fallback + the
     *  PostLoad migration still read this). Hard-delete post-SC8. */
    UPROPERTY(BlueprintReadOnly, Category = "Visuals", meta = (DeprecatedProperty))
    UNiagaraSystem *SpellVFX = nullptr;

    /** DEPRECATED (D5, meta'd Stage 12 SC7): load-only — readers use the
     *  VFXArray Impact-role entry (per-role fallback + PostLoad migration
     *  still read this). Hard-delete post-SC8. */
    UPROPERTY(BlueprintReadOnly, Category = "Visuals", meta = (DeprecatedProperty))
    UNiagaraSystem *ImpactVFX = nullptr;

    /** DEPRECATED (D5, meta'd Stage 12 SC7): load-only — readers use the
     *  VFXArray Muzzle-role entry (per-role fallback + PostLoad migration
     *  still read this). Hard-delete post-SC8. */
    UPROPERTY(BlueprintReadOnly, Category = "Visuals", meta = (DeprecatedProperty))
    UNiagaraSystem *MuzzleVFX = nullptr;

    /** DEPRECATED (D6 Stage 12 SC6): load-only — migrated to CastArray (VisualScale = BaseSize, Size = BaseSize × HitboxRatio) and all production readers re-pointed; only the PostLoad migration and the empty-CastArray loose fallback still read it. */
    UPROPERTY(BlueprintReadOnly, Category = "Size", meta = (DeprecatedProperty))
    float BaseSize = 1.0f;

    /** DEPRECATED (D6 Stage 12 SC6): load-only — folded into the CastArray entry's Size (= BaseSize × HitboxRatio) and all production readers re-pointed; only the PostLoad migration and the empty-CastArray loose fallback still read it. */
    UPROPERTY(BlueprintReadOnly, Category = "Size", meta = (DeprecatedProperty))
    float HitboxRatio = 0.8f;

    UFUNCTION(BlueprintPure, Category = "Delivery|Defense")
    bool CanBeBlocked() const;

    UFUNCTION(BlueprintPure, Category = "Delivery|Defense")
    bool CanBeParried() const;

    UFUNCTION(BlueprintPure, Category = "Delivery|Defense")
    bool CanBeDodgedByMoving() const;

    UFUNCTION(BlueprintPure, Category = "Delivery|Defense")
    bool CanBeDodgedByTiming() const;

    UFUNCTION(BlueprintPure, Category = "Delivery|Defense")
    TArray<EDefenseType> GetAvailableDefenses() const;

    int32 CalculateDamage(UCharacterData *Character, const FActionStatModifiers &ActionMods = FActionStatModifiers()) const;

    UFUNCTION(BlueprintPure, Category = "Spell|Energy")
    int32 CalculateEnergyCost(UCharacterData *Character) const;

    int32 CalculateStatusBuildup(UCharacterData *Character, const FActionStatModifiers &ActionMods = FActionStatModifiers()) const;

    UFUNCTION(BlueprintPure, Category = "Spell|Helpers")
    bool CanCharacterCast(UCharacterData *Character) const;

    UFUNCTION(BlueprintPure, Category = "Spell|Display")
    FString GetDisplayName(UCharacterData *Caster) const;

    FString GetDisplayName(ESpellElement ResolvedElement, bool bIsBrokenDarkness) const;

    UFUNCTION(BlueprintPure, Category = "Spell")
    FString GetElementName() const
    {
        const UEnum *EnumPtr = StaticEnum<ESpellElement>();
        if (EnumPtr)
        {
            FString ElementName = EnumPtr->GetNameStringByValue(static_cast<int64>(Element));
            ElementName.RemoveFromStart(TEXT("ESpellElement::"));
            return ElementName;
        }
        return TEXT("Unknown");
    }

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construct")
    bool bIsConstruct = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construct", meta = (EditCondition = "bIsConstruct"))
    UWeaponData *ConstructedWeapon = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Construct", meta = (EditCondition = "bIsConstruct"))
    bool bSealsSpells = true;

    virtual void PostLoad() override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};
