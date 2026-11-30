
#pragma once

#include "CoreMinimal.h"
#include "Equipment/EquipmentDataBase.h"
#include "Equipment/Weapons/EWeaponType.h"
#include "Equipment/Weapons/EWeaponWieldMode.h"
#include "Equipment/Weapons/EWeaponHandling.h"
#include "Combat/Damage/EPhysicalDamageType.h"
#include "Infusion/EInfusionMode.h"
#include "Animation/AnimMontage.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "Equipment/Weapons/WeaponPower.h"
#include "WeaponData.generated.h"

class UAbilityData;
class UStanceData;
class USkillDataBase;
class UMaterialInterface;
class UNiagaraSystem;

/**
 * Weapon Data Asset
 * Defines weapon properties, attack, abilities, stance, and infusion visuals
 */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UWeaponData : public UEquipmentDataBase
{
    GENERATED_BODY()

public:

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
    EWeaponType WeaponType = EWeaponType::Sword;

    /** Drives mesh-spawn behaviour AND ability dual-gating. See EWeaponWieldMode. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
    EWeaponWieldMode WieldMode = EWeaponWieldMode::Single;

    /** How an infused action delivered through this weapon (raw / weapon-crystal) splits its charge bonus. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    EInfusionMode InfusionMode = EInfusionMode::Balanced;

    // Attack used when this weapon is equipped (replaces base attack). Base type (attack/ability merge)
    // holding a UAbilityData with bIsAttack=true; IsAttack() distinguishes it from a slottable ability.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
    USkillDataBase *WeaponAttack = nullptr;

    // OBSOLETE (B-518, D-224: no skills on gear): nothing reads this for play; deleted in stage 6.
    // Was: default abilities for this weapon (can be customized unless locked).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (TitleProperty = "Name"))
    TArray<UAbilityData *> PresetAbilities;

    // OBSOLETE (B-518, D-224: no skills on gear): nothing reads this for play; deleted in stage 6. A conjured weapon is an ordinary one (Q7).
    // Was: if true, abilities cannot be customized (used for conjured weapons).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
    bool bAbilitiesLocked = false;

    // Idle stance when this weapon is equipped
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
    UStanceData *WeaponStance = nullptr;

    /** How this weapon may be held in a weapon set: alone, only as a same-type pair, or either. (D-209) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Weapon Set")
    EWeaponHandling Handling = EWeaponHandling::SingleOnly;

    /** The stance a same-type pair stands in when this weapon is the main hand (the first chosen). Soft (D-057: a stance carries animations). Unset falls back to WeaponStance. (D-209) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Weapon Set",
              meta = (EditCondition = "Handling != EWeaponHandling::SingleOnly", EditConditionHides))
    TSoftObjectPtr<UStanceData> DualWieldStance;

    // D-101

    /** The weapon's own damage at its asset Tier, added to the skill's part of every attack and ability
     *  through it (WoRWeaponPower). A levelled copy scales it by tier power. 0 = no weapon part.
     *  Reference by tier (BaselineNumbers.md): F 40, E 52, D 68, C 88, B 114, A 148, S 192. TODO: tune per weapon. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Damage", meta = (ClampMin = 0))
    int32 Power = 0;

    /** How the wielder's Mind / Body / Spirit add to Power (S steepest .. F). A pillar not listed doesn't. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Damage")
    TArray<FPillarScaling> StatScaling;

    /** Animation when drawing this weapon */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animations")
    UAnimMontage *DrawMontage = nullptr;

    /** Animation when sheathing this weapon */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animations")
    UAnimMontage *SheatheMontage = nullptr;

    /** The weapon guard, this weapon type's own Guard animation (not customisable). (D-170) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animations")
    UAnimMontage *ParryMontage = nullptr;

    // D-170

    /** The cast flash this weapon's attacks, abilities and weapon-crystal spells play at the caster (D-170: fixed per
     *  weapon; CastVisuals.h). Empty: the skill's own Muzzle VFX plays, as before. TODO: art. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visuals")
    TSoftObjectPtr<UNiagaraSystem> CastVFX;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    UStaticMesh *WeaponStaticMesh = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    USkeletalMesh *WeaponSkeletalMesh = nullptr;

    /** Rotation applied to the right-hand mesh. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    FRotator MeshRotation = FRotator::ZeroRotator;

    /** Where the right-hand mesh's own origin sits from the hand socket, in cm, along the SOCKET's axes (the mesh's relative location on the socket; Mesh Rotation does not turn it). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    FVector MeshOffset = FVector::ZeroVector;

    /** Distinct left-hand static mesh for any non-Single WieldMode (Dual / OffHandShield). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh",
              meta = (EditCondition = "WieldMode != EWeaponWieldMode::Single", EditConditionHides))
    UStaticMesh *LeftHandStaticMesh = nullptr;

    /** Distinct left-hand skeletal mesh for any non-Single WieldMode (Dual / OffHandShield). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh",
              meta = (EditCondition = "WieldMode != EWeaponWieldMode::Single", EditConditionHides))
    USkeletalMesh *LeftHandSkeletalMesh = nullptr;

    /** Rotation applied to this weapon's mesh in the LEFT hand: a Dual / OffHandShield weapon's left mesh, or this piece held as an off hand (a shield, a second weapon; UWeaponMeshComponent::SpawnOffHandMesh). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh",
              meta = (EditCondition = "WieldMode != EWeaponWieldMode::Single || Handling != EWeaponHandling::SingleOnly", EditConditionHides))
    FRotator LeftMeshRotation = FRotator::ZeroRotator;

    /** As Mesh Offset, for this weapon's mesh in the LEFT hand: a Dual weapon's left mesh, or this piece held as an off hand (a shield, a second weapon). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    FVector LeftMeshOffset = FVector::ZeroVector;

    /** Optional material override applied to slot 0 of the spawned right-hand weapon mesh.
     *  Null = use the mesh asset's default materials. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    TObjectPtr<UMaterialInterface> WeaponMaterialOverride;

    /** Left-hand counterpart, same semantics. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    TObjectPtr<UMaterialInterface> LeftHandMaterialOverride;

    UFUNCTION(BlueprintPure, Category = "Weapon")
    FString GetWeaponTypeName() const;

    UFUNCTION(BlueprintPure, Category = "Weapon")
    int32 GetAbilityCount() const { return PresetAbilities.Num(); }

    UFUNCTION(BlueprintPure, Category = "Weapon")
    bool IsConjuredWeapon() const { return bAbilitiesLocked; }

    /** True if this weapon spawns a left-hand mesh — i.e. WieldMode is Dual or OffHandShield. */
    UFUNCTION(BlueprintPure, Category = "Weapon")
    bool IsDualWielded() const { return WieldMode != EWeaponWieldMode::Single; }

    UFUNCTION(BlueprintPure, Category = "Weapon")
    bool HasAttack() const { return WeaponAttack != nullptr; }

    UFUNCTION(BlueprintPure, Category = "Weapon")
    bool HasStance() const { return WeaponStance != nullptr; }

    /** False for a DualOnly weapon (it is only equipped as a pair). (D-209) */
    UFUNCTION(BlueprintPure, Category = "Weapon|Weapon Set")
    bool CanBeHeldAlone() const { return Handling != EWeaponHandling::DualOnly; }

    /** True for a DualOnly or SingleOrDual weapon. (D-209) */
    UFUNCTION(BlueprintPure, Category = "Weapon|Weapon Set")
    bool CanBePaired() const { return Handling != EWeaponHandling::SingleOnly; }

    virtual int32 GetMaxSpells() const override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};
