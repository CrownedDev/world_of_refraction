
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Loadout/FSavedLoadout.h"
#include "Loadout/ClassDefaultLoadoutData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "InventoryData.generated.h"

class UWeaponData;
class URingData;
class UEvolutionItemData;
class USpellData;
class UAbilityData;

/**
 * UInventoryData
 *
 * Per-character inventory + loadouts asset. Designer authors what a
 * character owns and the saved loadout configurations they can switch
 * between in combat.
 */
UCLASS(BlueprintType)
class WORLD_OF_REFRACTION_API UInventoryData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    // D-223

    /** The gear the character first wears: minted into the store once (a new game, a new recruit), each piece with its
     *  Crystal socketed, and worn. Empty: the old SavedLoadouts seed it (OBSOLETE, asset overhaul stage 6). A piece here
     *  is not listed again in Weapons / Rings (those are spares). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "0. Starting Gear")
    FClassDefaultLoadout StartingGear;

    /** The character's own evolution, minted with the StartingGear and put in its seat. Null: none. Not listed again in
     *  EvolutionEquipment (that would own it twice). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "0. Starting Gear")
    TObjectPtr<UEvolutionItemData> StartingEvolution = nullptr;

    /** Weapons the character owns. Every loadout's PrimaryWeapon /
     *  SecondaryWeapon must come from this list. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1. Inventory|Equipment")
    TArray<UWeaponData *> Weapons;

    /** Rings the character owns. Every loadout's PrimaryRing /
     *  Resonator EquippedRings entry must come from this list. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1. Inventory|Equipment")
    TArray<URingData *> Rings;

    /** Authored crystal stock — the character's starting crystals (gems AND stones, MIXED; the bulk-load splits them to the runtime Crystals / Stones pools by IsGemType). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1.5. Inventory|Crystals (New)",
              meta = (DisplayName = "Crystal Stock (counts)"))
    TMap<FCrystalId, int32> CrystalStock;

    // TODO: remove the two deprecated crystal maps below after one save cycle. The gem-merge
    // PostLoad folds them into CrystalStock; they are kept (still serialized) ONLY so legacy
    // .uasset files migrate losslessly. Do not author into them.
    UPROPERTY(meta = (DeprecatedProperty, DeprecationMessage = "Folded into CrystalStock by the gem-merge — do not author."))
    TMap<FCrystalId, int32> ItemCrystals;

    UPROPERTY(meta = (DeprecatedProperty, DeprecationMessage = "Folded into CrystalStock by the gem-merge — do not author."))
    TMap<FCrystalId, int32> RefinedCrystals;

    /** Evolution items the character owns (unslotted). Each entry becomes a
     *  runtime FEvolutionInventoryEntry with its own FGuid in
     *  UEvolutionInventoryComponent. Hard cap MAX_EVOLUTION_ITEMS (5). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1.5. Inventory|Crystals (New)",
              meta = (DisplayName = "Evolution Equipment"))
    TArray<UEvolutionItemData *> EvolutionEquipment;

    /** Spells the character knows. Every loadout's InnateSpells /
     *  EvolutionSpells / per-ring assigned spells must come from this list. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2. Inventory|Knowledge")
    TArray<USpellData *> Spells;

    /** Abilities the character knows. Every loadout's
     *  PrimaryWeaponAbilities / SecondaryWeaponAbilities must come from
     *  this list. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "2. Inventory|Knowledge")
    TArray<UAbilityData *> Abilities;

    /** Saved loadout configurations the character can switch between at
     *  combat start. Index 0 is the default active loadout (preset by
     *  convention — no bIsPreset flag). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4. Loadouts",
              meta = (TitleProperty = "LoadoutName"))
    TArray<FSavedLoadout> SavedLoadouts;

    /** Which entry in SavedLoadouts[] is active at spawn. Out-of-range
     *  values are clamped at runtime to 0. Editor renders as a dropdown of
     *  loadout names; storage stays as int32 so renames don't break refs. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "4. Loadouts",
              meta = (GetOptions = "GetActiveLoadoutOptions"))
    int32 DefaultActiveLoadoutIndex = 0;

    /** Supplies dropdown labels for DefaultActiveLoadoutIndex. */
    UFUNCTION()
    TArray<FString> GetActiveLoadoutOptions() const;

    // D-080, Q-161
    TArray<FString> GetValidationErrors(TOptional<bool> bCharacterIsBrokenDarkness = TOptional<bool>(), int32 SpellDiscount = 0,
                                        bool bCheckSpellBudget = true) const;

    // Q-161, D-080
    void GetStandaloneValidation(TArray<FString> &OutErrors, TArray<FString> &OutWarnings) const;

    // Q-161
    bool HasValidationErrors() const;

    FString GetInventoryDataString() const;

    UFUNCTION(CallInEditor, Category = "Debug")
    void PrintInventoryData() const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(FDataValidationContext &Context) const override;
    virtual void PostEditChangeProperty(FPropertyChangedEvent &PropertyChangedEvent) override;
#endif

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

    virtual void PostLoad() override;
};
