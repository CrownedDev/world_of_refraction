// CharacterFormData.h
// B-279 (Design/CharacterForms.md): an authored character the player can unlock as a skin. Its
// character asset's inventory is the reference loadout the loadout-match meter compares against.
// Skins, outfits and the mini-boss use are B-279b to B-279d.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Inventory/ItemTier.h"
#include "Character/Outfit/OutfitPieceData.h"
#include "CharacterFormData.generated.h"

class UCharacterData;
class USkeletalMesh;
class USkeletalMeshComponent;
class UMaterialInterface;

struct FCharacterFormPiece
{
    const UObject *Asset = nullptr;
    EItemTier Tier = EItemTier::E_Tier;
    bool bHasTier = false;
};

namespace CharacterFormMeter
{
    // TODO: tune
    constexpr float FULL_SET_FILL_PER_FIGHT = 0.25f;
    // TODO: tune
    constexpr float OTHER_TIER_CREDIT = 0.5f;
    constexpr float FULL = 1.0f;

    WORLD_OF_REFRACTION_API float GetFightFill(const TArray<FCharacterFormPiece> &Reference, const TArray<FCharacterFormPiece> &Equipped);
}

/** B-279b: the player's own body when no skin is worn (Design/CharacterForms.md §1: Manny or Quinn). */
UENUM(BlueprintType)
enum class EPlayerBaseForm : uint8
{
    Manny,
    Quinn
};

/** B-279b: why a skin switch was refused (None: it was allowed). */
UENUM(BlueprintType)
enum class EFormSwitchRefusal : uint8
{
    None,
    Locked,
    InFight,
    NotAtSwitchSpot
};

namespace CharacterFormSwitch
{
    WORLD_OF_REFRACTION_API EFormSwitchRefusal CanSwitch(bool bUnlocked, bool bInFight, bool bAtSwitchSpot);

    WORLD_OF_REFRACTION_API FText GetRefusalText(EFormSwitchRefusal Refusal);
}

UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UCharacterFormData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    static const FPrimaryAssetType FormAssetType;

    /** The player-facing name of the form (the character's). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form")
    FText FormName;

    /** The authored character: its Inventory is the reference loadout (weapons, adapters, spells,
     *  abilities) the meter matches against. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form")
    TObjectPtr<UCharacterData> Character = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form|Look")
    TSoftObjectPtr<USkeletalMesh> FormMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form|Look")
    TArray<TSoftObjectPtr<UMaterialInterface>> FormMaterials;

    /** B-279c: the character's authored outfit (CharacterCustomisation.md §2): worn when the skin is put on. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form|Look")
    FOutfitSet AuthoredOutfit;

    /** Memory / lore ids tied to the character (D-100). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Form|Lore")
    TArray<FName> LoreIds;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

    TArray<FCharacterFormPiece> GetReferencePieces() const;

    FText GetRevealedLoadoutText() const;

    bool DressMesh(USkeletalMeshComponent &Mesh) const;

    FString GetFormString() const;

    UFUNCTION(CallInEditor, Category = "Debug")
    void PrintForm() const;
};
