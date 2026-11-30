
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Equipment/Crystals/CrystalType.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemEffectType.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Equipment/Durability/DurabilityConstants.h"
#include "Skills/Effects/FSkillEffect.h"
#include "Skills/Effects/FGatheredEffect.h"
#include "NiagaraSystem.h"
#include "Equipment/Crystals/EEvolutionType.h"
#include "Equipment/Crystals/EBreakability.h"
#include "Infusion/EInfusionMode.h"
#include "Combat/Actions/ActionStatModifiers.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Combat/TargetType.h"
#include "GameplayTagContainer.h"
#include "Memory/BoundQuest.h"
#include "Field/FieldSkillTypes.h"
#include "EvolutionItemData.generated.h"

class USpellData;
class UEffectDefinition;

namespace CrystalSpellConstants
{
        constexpr int32 MAX_SPELL_SLOTS = 6;
        constexpr int32 DEFAULT_LOCKED_SPELLS = 2;
}

/**
 * Primary data asset for evolution crystals. Identity is (CrystalType, Tier).
 * Every evolution crystal is slottable — it attaches directly with no
 * refinement step.
 */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UEvolutionItemData : public UPrimaryDataAsset
{
        GENERATED_BODY()

public:
        /** Hidden quests this evolution carries; each starts while it is equipped and its conditions hold. (D-165) */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bound")
        TArray<FBoundQuest> BoundQuests;

        /** While this evolution is worn (any place, not broken) the run-end payout grows by this many percent; the party's bonuses add up, capped by RunRewards::MAX_PAYOUT_MULTIPLIER. 0 = none. (Q-096) */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards", meta = (ClampMin = "0"))
        float RunPayoutBonusPercent = 0.0f;

        /** GameplayTag sources this evolution can drop from (e.g. Source.Floor.2, Source.Vendor.X).
         *  Authored per-asset in the editor. B-566 (D-225): read by TrialLoot::GatherPool, so a trial's pool holds it. */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Source")
        FGameplayTagContainer SourceTags;

        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
        ECrystalType CrystalType = ECrystalType::Garnet;

        UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Identity")
        ESpellElement DisplayElement;

        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
        EItemTier Tier = EItemTier::F_Tier;

        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
        FString ItemName;

        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (MultiLine = true))
        FString Description;

        /** Authored description shown when the crystal is revealed (slotting / Mind).
         *  Distinct from auto-generated Description. Reveal logic not yet implemented. */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
                  meta = (MultiLine = true))
        FString RevealedDescription;

        /** Evolution type */
        UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crystal System")
        EEvolutionType EvolutionType = EEvolutionType::Balanced;

        /** How an infused action via this evolution (when primary-slotted) splits its charge bonus. Balanced
         *  (default) = the middle to both; Physical leans damage; Status leans status. */
        UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crystal System")
        EInfusionMode InfusionMode = EInfusionMode::Balanced;

        /** Always-on: the sprint is this much faster (+10-20%, Crown 2026-10-27). */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field", meta = (ClampMin = 0.0, ClampMax = 100.0))
        float FieldSprintBonusPercent = FieldSkillRules::EVOLUTION_SPRINT_BONUS_PERCENT;

        /** The augment of the field skill: its EP costs this much less (each cost at least 1). */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field", meta = (ClampMin = 0.0, ClampMax = 100.0))
        float FieldSkillEPDiscountPercent = FieldSkillRules::EVOLUTION_FIELD_EP_DISCOUNT_PERCENT;

        /** The augment of flight: limits it lifts (e.g. unlimited flight), on top of other effects'. */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field")
        FFieldFlightLimits FieldFlightLimits;

        /** Maximum durability. If left at 0, auto-computed from Tier in PostInitProperties.
         *  Per-tier defaults: F=30 E=40 D=50 C=60 B=70 A=80 S=100 */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability",
                  meta = (ClampMin = "0"))
        int32 MaxDurability = 0;

        /** Who can break this evolution crystal. */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability")
        EBreakability Breakability = EBreakability::Breakable;

        // ==================== STAT BONUS (Evolution only) ====================
        // Authoring surface for evolution crystal stat modifiers. Replaces the
        // legacy MindModifierPercent / BodyModifierPercent / SpiritModifierPercent
        // pillar percent fields and the entire SubStats authoring mode.
        //
        // READ PATHS:
        //  - Pillar percent (BonusMindModifierPercent etc.): consumed directly by
        //    UCharacterDataComponent::ApplyEvolutionPillarModifier — NOT aggregated
        //    by ULoadoutComponent::GetActiveStatBonus.
        //  - Int substat fields (BonusRawDamage etc.): consumed by
        //    UEvolutionItemData::GetInfusionStatModifiers when the crystal is infusing,
        //    scaled by the infusion magnitude (L1=0.5, L2=1.0).
        //
        // CLAMP NOTE: The struct's int fields have UPROPERTY meta ClampMin=0
        // (designed for weapons/rings). Crystals support negative values down
        // to CombatConstants::CRYSTAL_BONUS_MIN; the UI clamp can't be
        // overridden at the embedding site, so out-of-range values are caught
        // by UEvolutionItemData::IsDataValid warnings rather than UI enforcement.
        // BaseStatBonus (Category = "Stats|Evolution") is referred to as "Traits"
        // in design docs for evolution crystals — the in-editor category cannot
        // vary per subclass, so the header label stays generic.
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Evolution")
        FEquipmentStatBonus BaseStatBonus;

        /** Designer-authored baseline resistance. */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Evolution")
        FResistanceBonus BaseResistance;

        /** OBSOLETE (B-335, D-127; delete in the D-124 sweep): the preview roll layer.
         *  DESIGNER PREVIEW (simulated sample) — written by the Roll Resistance button
         *  so designers can eyeball a roll. From U3 on, the REAL roll is per-instance
         *  (on FEvolutionInventoryEntry/FEvolutionAttachment) at acquisition; this asset
         *  layer is NOT the gameplay source for rolled instances. */
        UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Preview Roll",
                  meta = (DisplayName = "Resistance"))
        FResistanceBonus GeneratedResistance;

        /** Roll a fresh GeneratedResistance from this crystal's Tier budget (own
         *  zero-sum pool). Standalone CallInEditor button — UEvolutionItemData does
         *  NOT implement IEquipmentGenerator (it has no stat roll), so this avoids
         *  the full interface burden while giving the same one-click roll.
         *  PREVIEW only (writes the preview layer above), per U0's reframe.
         *  OBSOLETE (B-335, D-127; delete in the D-124 sweep). */
        UFUNCTION(CallInEditor, Category = "Preview Roll")
        void RollResistance();

        // Q-335
        // OBSOLETE (B-335, D-127; delete in the D-124 sweep): the per-instance stat / resistance roll at acquisition (U3).

        /** When true, a fresh owned instance ROLLS its Generated stat/resistance at
         *  acquisition (AddInstance). When false, the instance ships authored Base
         *  only. Default false = migration-safe; designers opt in. */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generation")
        bool bRandomGenerateOnPickup = false;

        /** Per-asset MaxPool override for the stat roll. 0 = use the tier budget. */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generation", meta = (ClampMin = "0"))
        int32 StatMaxPoolOverride = 0;

        /** Per-asset MaxPool override for the resistance roll. 0 = use the tier budget. */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generation", meta = (ClampMin = "0"))
        int32 ResistanceMaxPoolOverride = 0;

        UPROPERTY(meta = (DeprecatedProperty, DeprecationMessage = "Use BaseStatBonus.BonusMindModifierPercent instead — PostLoad migrates legacy values."))
        float MindModifierPercent = 0.0f;

        UPROPERTY(meta = (DeprecatedProperty, DeprecationMessage = "Use BaseStatBonus.BonusBodyModifierPercent instead — PostLoad migrates legacy values."))
        float BodyModifierPercent = 0.0f;

        UPROPERTY(meta = (DeprecatedProperty, DeprecationMessage = "Use BaseStatBonus.BonusSpiritModifierPercent instead — PostLoad migrates legacy values."))
        float SpiritModifierPercent = 0.0f;

        /** Referenced shared effects (author once as a UEffectDefinition, point several items at the same asset). */
        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects|Evolution")
        TArray<TObjectPtr<UEffectDefinition>> ReferencedEffects;

        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
        UTexture2D *Icon;

        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
        FLinearColor TierColor;

        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
        UNiagaraSystem *UseEffect;

        UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
        USoundBase *UseSound;

        /** Evolution crystals are always slottable (refinement removed). Kept for
         *  Blueprint compatibility — now unconditionally true. */
        UFUNCTION(BlueprintPure, Category = "Item|Category")
        bool CanBeSlotted() const { return true; }

        /** Evolution crystals can always have spells. Kept for Blueprint
         *  compatibility — now unconditionally true. */
        UFUNCTION(BlueprintPure, Category = "Item|Category")
        bool CanHaveSpells() const { return true; }

        /** Retained for Blueprint compatibility — refinement was removed, so every
         *  evolution crystal is effectively refined (always true). */
        UFUNCTION(BlueprintPure, Category = "Item|Category")
        bool IsRefined() const { return true; }

        /** Check if crystal has any stat modifiers */
        UFUNCTION(BlueprintPure, Category = "Item|Stats")
        bool HasStatModifiers() const;

        /** Get stat modifier summary string */
        UFUNCTION(BlueprintPure, Category = "Item|Stats")
        FString GetStatModifierSummary() const;

        /** Get Mind modifier */
        UFUNCTION(BlueprintPure, Category = "Item|Stats")
        float GetMindModifierPercent() const;

        /** Get Body modifier */
        UFUNCTION(BlueprintPure, Category = "Item|Stats")
        float GetBodyModifierPercent() const;

        /** Get Spirit modifier */
        UFUNCTION(BlueprintPure, Category = "Item|Stats")
        float GetSpiritModifierPercent() const;

        /** Flattened effect count across the referenced bundles (editor/UI info). */
        UFUNCTION(BlueprintPure, Category = "Item|Effects")
        int32 GetEffectCount() const;

        /** Get starting effects (no condition — applied once at combat start) */
        UFUNCTION(BlueprintPure, Category = "Item|Effects")
        TArray<FSkillEffect> GetStartingEffects() const;

        /** Get conditional effects (condition-gated — never auto-applied at start) */
        UFUNCTION(BlueprintPure, Category = "Item|Effects")
        TArray<FSkillEffect> GetConditionalEffects() const;

        TArray<FGatheredEffect> GetStartingEffectsGathered() const;
        TArray<FGatheredEffect> GetConditionalEffectsGathered() const;

        /** Get evolution type name for display */
        UFUNCTION(BlueprintPure, Category = "Item|Evolution")
        FString GetEvolutionTypeName() const;

        /** Get stat modifier summary string */
        UFUNCTION(BlueprintPure, Category = "Item|Evolution")
        FString GetEvolutionStatSummary() const;

        /** Compute per-action stat modifiers when this Evolution crystal is INFUSING.
         *  Maps BaseStatBonus int fields 1:1 onto FActionStatModifiers, scaled by
         *  InfusionMultiplier (L1 = 0.5f, L2 = 1.0f).
         *
         *  DOES NOT apply:
         *   - Pillar percent fields (BonusMind/Body/SpiritModifierPercent) — these
         *     flow through UCharacterDataComponent::ApplyEvolutionPillarModifier as
         *     character-persistent modifiers, not per-action.
         *   - Effects — character-only via a separate system. */
        UFUNCTION(BlueprintPure, Category = "Item|Evolution|Stats")
        FActionStatModifiers GetInfusionStatModifiers(float InfusionMultiplier) const;

        static FActionStatModifiers MapToInfusionModifiers(const FEquipmentStatBonus &Bonus, float InfusionMultiplier);

        UFUNCTION(BlueprintPure, Category = "Item")
        FString GetFullItemName() const;

        UFUNCTION(BlueprintPure, Category = "Item")
        FString GetTierName() const;

        UFUNCTION(BlueprintPure, Category = "Item")
        FString GetTierString() const;

        UFUNCTION(BlueprintPure, Category = "Item")
        FString GetCrystalName() const;

        UFUNCTION(BlueprintPure, Category = "Item")
        int32 GetTierValue() const;

        UFUNCTION(BlueprintPure, Category = "Item")
        ESpellElement GetAssociatedElement() const;

        /** Target type for combat targeting UI — all crystals target anyone. */
        UFUNCTION(BlueprintPure, Category = "Item|Targeting")
        ETargetType GetItemTargetType() const;

        virtual void PostInitProperties() override;

        virtual void PostLoad() override;

#if WITH_EDITOR
        FString GenerateDescription() const;
        FString GetEvolutionEffectText() const;
        virtual void PostEditChangeProperty(FPropertyChangedEvent &PropertyChangedEvent) override;
        virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
#endif
};
