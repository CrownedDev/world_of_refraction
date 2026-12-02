
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Equipment/Crystals/FEvolutionInventoryEntry.h"
#include "EvolutionInventoryComponent.generated.h"

class UEvolutionItemData;

UCLASS(ClassGroup = (Inventory), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UEvolutionInventoryComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UEvolutionInventoryComponent();

    /** Owned, unslotted evolution items. Order is insertion order. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory|Evolution")
    TArray<FEvolutionInventoryEntry> Entries;

    /** Append Item as a new entry with a freshly-generated InstanceID.
     *  Returns false when Item is null or the hard cap is reached. bPastCap: debug kits only (wor.Debug.GiveTestKit, S-58 5b PIE). */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Evolution")
    bool AddInstance(UEvolutionItemData *Item, bool bPastCap = false);

    /** True iff an owned (unslotted) entry references Item (pointer identity). */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Evolution")
    bool HasInstance(UEvolutionItemData *Item) const;

    /** Remove the owned instance with this InstanceID. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Evolution")
    bool RemoveInstance(FGuid InstanceID);

    /** Current entry count. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Evolution")
    int32 Num() const { return Entries.Num(); }

    /** Total evolutions in the run for the 5/run cap (§ Pool/Run): owned entries (bag + primary-slotted + player-gear-attached — all persist in Entries via attach-by-reference, so counted once here) PLUS authored/LOCKED evolutions baked into run gear (the weapon/ring AttachedItem — not owned entries). */
    UFUNCTION(BlueprintPure, Category = "Inventory|Evolution")
    int32 CountRunEvolutions() const;
};
