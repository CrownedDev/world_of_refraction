
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Skills/Definitions/WorldStatRequirements.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "Equipment/FAttachedItem.h"
#include "Equipment/Crystals/FFusionId.h"
#include "Equipment/IEquipmentGenerator.h"
#include "Conditions/WoRCondition.h"
#include "Memory/BoundQuest.h"
#include "GameplayTagContainer.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "EquipmentDataBase.generated.h"

class UEvolutionItemData;
class USpellData;
class UAbilityData;
class UEffectDefinition;
class UCharacterData;
class UMemoryData;
class UTexture2D;

/** A memory a bound item carries. (D-100, D-130) */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FBoundMemory
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
    TObjectPtr<UMemoryData> Memory = nullptr;

    /** When set, these are the memory's conditions and the old fields below are ignored. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
    FWoRConditionSet Conditions;

    /** OBSOLETE (B-337c: author Conditions; read across while Conditions is empty). Tiers above the item's authored tier it must be levelled to (0: no upgrade needed). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound", meta = (ClampMin = 0))
    int32 UpgradeLevel = 0;

    /** OBSOLETE (B-337c). Trigger: its owner (BoundOwner) wears it into a fight. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
    bool bNeedsOwnerWearing = false;

    /** OBSOLETE (B-337c). Trigger: worn into a fight against this character. TODO: hidden conditions (pillar 10). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
    TObjectPtr<UCharacterData> FacingCharacter = nullptr;

    // OBSOLETE (B-337c: the read-across gives these GearEquipped a FightStart trigger instead).
    bool HasTrigger() const { return bNeedsOwnerWearing || FacingCharacter != nullptr; }
};

/** UEquipmentDataBase Common base for weapon and ring data assets. */
UCLASS(Abstract, BlueprintType)
class WORLD_OF_REFRACTION_API UEquipmentDataBase : public UPrimaryDataAsset, public IEquipmentGenerator
{
    GENERATED_BODY()

public:

    /** GameplayTag sources this definition can drop from (e.g. Source.Floor.2, Source.Vendor.X). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Source")
    FGameplayTagContainer SourceTags;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FString Name = TEXT("Unnamed Equipment");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    EItemTier Tier = EItemTier::E_Tier;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
    FString Description = TEXT("");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    UTexture2D *Icon = nullptr;

    /** Design-time attachment slot. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attached Item",
              meta = (ShowOnlyInnerProperties))
    FAttachedItem AttachedItem;

    /** D-231 point 5 (B-540): the one crystal type this weapon or adapter accepts ("only an Emerald"); None (the default) takes any. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attached Item")
    ECrystalType AcceptedCrystalType = ECrystalType::None;

    /** OBSOLETE (B-518, D-224: no skills on gear): nothing reads this for play; deleted in stage 6.
     *  Was: default spells for this equipment — copied to inventory entry when obtained.
     *  Lost if crystal is removed; spell vendor reassigns them. Hidden in the
     *  editor when the attachment is a augment stone (augment stones carry abilities,
     *  not spells); the hidden value is inert and never read for a augment stone. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attached Item",
              meta = (TitleProperty = "Name", EditCondition = "!IsAugmentStoneAttached", EditConditionHides))
    TArray<USpellData *> DefaultSpells;

    /** OBSOLETE (B-437, D-175): nothing reads this since no stone grants abilities; delete in the D-124 sweep,
     *  after the editor step clears any authored values.
     *  Default abilities seeded onto a augment-stone-attached weapon's ability slots.
     *  Parallels DefaultSpells; only meaningful when the attachment is a augment stone,
     *  so the editor shows it only then. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attached Item",
              meta = (DisplayName = "Extra Abilities", EditCondition = "IsAugmentStoneAttached", EditConditionHides))
    TArray<UAbilityData *> DefaultAbilities;

    /** When true, this equipment cannot serve as an infusion source and
     *  any action wielded through it is rejected if infusion is requested.
     *  ORed with the action-level immunity at the infusion gate. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion")
    bool bImmuneToInfusion = false;

    /** Generic lock for the attachment's provided skills (spells for crystals, abilities for augment stones). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attached Item")
    bool bLockSkills = false;

    /** Status buildup multiplier when this equipment is the infusion source
     *  (higher = faster status). Applied at the infusion DOT gate. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Infusion",
              meta = (EditCondition = "!bImmuneToInfusion", ClampMin = "0.0", ClampMax = "2.0"))
    float InfusionStatusMultiplier = 1.0f;

    /** Designer-authored baseline. Never touched by the generator.
     *  Positive or negative; per-field clamp -21..21 (substats) /
     *  -15..15 (pillar percent) inherited from FEquipmentStatBonus. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bonuses")
    FEquipmentStatBonus BaseStatBonus;

    /** OBSOLETE (B-335, D-127; delete in the D-124 sweep): the preview roll layer.
     *  DESIGNER PREVIEW (simulated sample) — a rollable example so designers can
     *  eyeball the spread. From U2 on, the REAL roll happens per-instance at
     *  acquisition (into the inventory entry); this asset layer is NOT the gameplay
     *  source for rolled instances. Read-only in editor (Roll/Reroll buttons). */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview Roll",
              meta = (DisplayName = "Bonuses"))
    FEquipmentStatBonus GeneratedStatBonus;

    FEquipmentStatBonus GetCombinedStatBonus() const;

    /** Designer-authored baseline resistance. Permanent per-category +resist/-weak. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resistance")
    FResistanceBonus BaseResistance;

    /** OBSOLETE (B-335, D-127; delete in the D-124 sweep): the preview roll layer.
     *  DESIGNER PREVIEW (simulated sample) — written by the Roll Resistance button
     *  so designers can eyeball a roll. From U2 on, the REAL roll is per-instance at
     *  acquisition; this asset layer is NOT the gameplay source for rolled instances. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview Roll",
              meta = (DisplayName = "Resistance"))
    FResistanceBonus GeneratedResistance;

    FResistanceBonus GetCombinedResistance() const;

    // OBSOLETE (B-335, D-127; delete in the D-124 sweep): the per-instance stat / resistance roll at acquisition (U2).

    /** When true, a fresh instance of this item ROLLS its StatBonus/ResistanceBonus at acquisition (from the tier budget or the overrides below). (Q-335, D-127) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generation")
    bool bRandomGenerateOnPickup = false;

    /** Per-asset MaxPool override for the stat roll. 0 = use the tier-derived budget
     *  (the sentinel; named constant added where consumed in U2). >0 overrides it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generation", meta = (ClampMin = "0"))
    int32 StatMaxPoolOverride = 0;

    /** Per-asset MaxPool override for the resistance roll. 0 = use the tier budget. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generation", meta = (ClampMin = "0"))
    int32 ResistanceMaxPoolOverride = 0;

    /** Referenced effect bundles (author once as a UEffectDefinition, point several items at the same asset). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
    TArray<TObjectPtr<UEffectDefinition>> ReferencedEffects;

    /** Flattened effect count across the referenced bundles (editor/UI info). */
    UFUNCTION(BlueprintPure, Category = "Effects")
    int32 GetEffectCount() const;

    /** Non-conditional effects — applied once at combat start. */
    UFUNCTION(BlueprintPure, Category = "Effects")
    TArray<FSkillEffect> GetStartingEffects() const;

    /** Condition-gated effects — never auto-applied at combat start. */
    UFUNCTION(BlueprintPure, Category = "Effects")
    TArray<FSkillEffect> GetConditionalEffects() const;

    TArray<FGatheredEffect> GetStartingEffectsGathered(const UCharacterData *Wearer = nullptr, const UCharacterData *WornSkin = nullptr) const;
    TArray<FGatheredEffect> GetConditionalEffectsGathered(const UCharacterData *Wearer = nullptr, const UCharacterData *WornSkin = nullptr) const;

    // D-033

    /** The lord this item belongs to. Anyone can wear it; only they get BoundEffects. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
    TObjectPtr<UCharacterData> BoundOwner = nullptr;

    /** The bound bonus: gathered with the item's effects only when BoundOwner wears it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
    TArray<TObjectPtr<UEffectDefinition>> BoundEffects;

    /** Memories this item carries, each unlocked by its upgrade level and/or its trigger conditions (MemoryUnlock). (D-100) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
    TArray<FBoundMemory> BoundMemories;

    /** Hidden quests this item carries; each starts while it is worn and its conditions hold. (D-165) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
    TArray<FBoundQuest> BoundQuests;

    // Never for an unbound item.
    bool IsBoundBonusActive(const UCharacterData *Wearer, const UCharacterData *WornSkin = nullptr) const;

    // D-033
    FText GetBoundBonusText(const UCharacterData *Wearer) const;

    FString GetBoundGearString() const;

    UFUNCTION(CallInEditor, Category = "Debug")
    void PrintBoundGear() const;

    // ShowOnlyInnerProperties: inline the struct's fields under the category
    // header — without it the panel shows "Requirements" twice (category +
    // identically-named member row).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Requirements",
              meta = (ShowOnlyInnerProperties))
    FWorldStatRequirements Requirements;

    /** Something sits in the authored element socket. B-352 (D-141): a retired fusion counts as nothing. */
    UFUNCTION(BlueprintPure, Category = "Equipment|Crystal")
    bool HasCrystal() const
    {
        return AttachedItem.Kind != EAttachedItemKind::None && !(FusionRules::RETIRED && AttachedItem.Kind == EAttachedItemKind::Fusion);
    }

    /** Editor-only discriminator for the contextual EditConditions on
     *  DefaultSpells / DefaultAbilities. EditCondition cannot reach the nested
     *  AttachedItem.Kind path, so it resolves this UFUNCTION instead. */
    UFUNCTION()
    bool IsAugmentStoneAttached() const { return AttachedItem.Kind == EAttachedItemKind::AugmentStone; }

    /** Supplies the dropdown grey-out set for AttachedItem.CrystalType via meta=(GetRestrictedEnumValues). */
    UFUNCTION()
    TArray<FString> GetRestrictedCrystalTypes() const;

    /** Grey-out set for AttachedItem.FusionHalfAType. */
    UFUNCTION()
    TArray<FString> GetRestrictedFusionHalfATypes() const;

    /** Grey-out set for AttachedItem.FusionHalfBType. */
    UFUNCTION()
    TArray<FString> GetRestrictedFusionHalfBTypes() const;

    /** Grey-out set for AttachedItem.FusionBonusStat. */
    UFUNCTION()
    TArray<FString> GetRestrictedFusionBonusStats() const;

    UFUNCTION(BlueprintPure, Category = "Equipment|Crystal")
    bool IsEvolved() const;

    UFUNCTION(BlueprintPure, Category = "Equipment|Crystal")
    ESpellElement GetCrystalElement() const;

    UFUNCTION(BlueprintPure, Category = "Equipment")
    bool MeetsRequirements(const UCharacterData *Character) const
    {
        return Requirements.MeetsRequirements(Character);
    }

    UFUNCTION(BlueprintPure, Category = "Equipment")
    FString GetRequirementsSummary(const UCharacterData *Character) const
    {
        return Requirements.GetRequirementsSummary(Character);
    }

    UFUNCTION(BlueprintPure, Category = "Equipment")
    FString GetDisplayName() const { return Name; }

    /** Cap on DefaultSpells, used by IsDataValid warning. Subclasses override. */
    UFUNCTION(BlueprintPure, Category = "Equipment|Spells")
    virtual int32 GetMaxSpells() const { return TNumericLimits<int32>::Max(); }

    // OBSOLETE (B-335, D-127; delete in the D-124 sweep): the preview roll buttons, their pending points and the IEquipmentGenerator overrides below.

    UPROPERTY(EditAnywhere, Category = "Preview Roll",
        meta=(ClampMin="0"))
    int32 SubstatPoints = 0;

    UPROPERTY(EditAnywhere, Category = "Preview Roll",
        meta=(ClampMin="0.0"))
    float PillarPoints = 0.0f;

    UFUNCTION(CallInEditor, Category = "Preview Roll")
    virtual void RollSubstatPoints() override;

    UFUNCTION(CallInEditor, Category = "Preview Roll")
    virtual void RollPillarPoints() override;

    UFUNCTION(CallInEditor, Category = "Preview Roll")
    virtual void ClearAllBonuses() override;

    // Roll a fresh GeneratedResistance from the tier budget (own zero-sum pool).
    // No point-gate — resistance has no pending-pool surface; one click = one roll.
    UFUNCTION(CallInEditor, Category = "Preview Roll")
    virtual void RollResistance() override;

    virtual FEquipmentStatBonus& GetEditableStatBonus() override { return GeneratedStatBonus; }
    virtual FResistanceBonus& GetEditableResistance() override { return GeneratedResistance; }
    virtual EItemTier GetGeneratorTier() const override { return Tier; }

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};
