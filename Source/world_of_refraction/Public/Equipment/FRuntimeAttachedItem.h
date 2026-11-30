
#pragma once

#include "CoreMinimal.h"
#include "Equipment/EAttachedItemKind.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Equipment/FCrystalAttachment.h"
#include "Equipment/Crystals/FEvolutionAttachment.h"
#include "Equipment/FFusionAttachment.h"
#include "FRuntimeAttachedItem.generated.h"

class UEvolutionItemData;
struct FAttachedItem;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FRuntimeAttachedItem
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Attached Item")
    EAttachedItemKind Kind = EAttachedItemKind::None;

    // Identity carrier for Crystal AND augment stones — a augment stone stores its
    // FCrystalId{sub-type, Tier} here so consumers read Crystal.Id uniformly.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Crystal || Kind == EAttachedItemKind::AugmentStone", EditConditionHides))
    FCrystalAttachment Crystal;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Evolution", EditConditionHides))
    FEvolutionAttachment Evolution;

    // Fusion identity + whole-fusion durability. Active only when Kind == Fusion.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Attached Item",
              meta = (EditCondition = "Kind == EAttachedItemKind::Fusion", EditConditionHides))
    FFusionAttachment Fusion;

    bool IsEmpty() const { return Kind == EAttachedItemKind::None; }
    bool IsCrystal() const { return Kind == EAttachedItemKind::Crystal; }
    bool IsEvolution() const { return Kind == EAttachedItemKind::Evolution; }
    bool IsAugmentStone() const { return Kind == EAttachedItemKind::AugmentStone; }
    bool IsFusion() const { return Kind == EAttachedItemKind::Fusion; }

    bool IsBroken() const;

    // D-083
    bool IsSpellSource() const;

    bool CanProvideSpells() const;

    ESpellElement GetElement() const;

    int32 GetCurrentDurability() const;

    int32 GetMaxDurability() const;

    bool HasStatModifiers() const;

    FString GetStatModifierSummary() const;

    bool ApplyWear(int32 Amount);

    int32 RepairBetweenCombats(int32 Amount);

    bool operator==(const FRuntimeAttachedItem &Other) const;
    bool operator!=(const FRuntimeAttachedItem &Other) const { return !(*this == Other); }

    static FRuntimeAttachedItem FromAttachedItem(const FAttachedItem &Source);
};
