// D-097, D-117

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Inventory/ItemTier.h"
#include "CrystalInventoryComponent.generated.h"

class UPoolSubsystem;

UCLASS(ClassGroup = (Inventory), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UCrystalInventoryComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UCrystalInventoryComponent();

    /** DUAL-PURPOSE gem-family crystals (throwable AND slottable), counted per (Type, Tier). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory|Crystals")
    TMap<FCrystalId, int32> Crystals;

    /** AUGMENT STONES (slot-only; attach directly, no refined form), counted per (Type, Tier). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory|Crystals")
    TMap<FCrystalId, int32> Stones;

    /** Add Count crystals at Id — routed to Crystals or Stones by IsGemType(Id.Type).
     *  Returns false on cap exhaustion or non-positive Count — no partial writes. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Crystals")
    bool AddCount(FCrystalId Id, int32 Count = 1);

    /** Remove up to Count crystals at Id (routed by IsGemType). */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Crystals")
    int32 RemoveCount(FCrystalId Id, int32 Count = 1);

    /** Count at exact Id in its routed pool (Crystals or Stones). 0 when absent. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Crystals")
    int32 GetCount(FCrystalId Id) const;

    /** Combined Crystals + Stones count across all Types at the given Tier (display total).
     *  Per-pool cap checks use SumAtTier on a single pool, not this sum. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Crystals")
    int32 GetCountForTier(EItemTier Tier) const;

    /** Sum of counts across both pools (Crystals + Stones). Convenience for summary / debug. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Crystals")
    int32 GetTotalCount() const;

    /** Number of distinct (Type, Tier) STACKS across both pools — the combined TMap
     *  entry count, not the summed quantity. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Crystals")
    int32 GetStackCount() const;

    /** Empty both pools (Crystals / Stones). Used by re-init so a reload doesn't accumulate. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Crystals")
    void ClearAll();

    TMap<FCrystalId, int32> GetHeldStacks() const;

    /** True iff AddCount(Id, Count) would not exceed Id's pool's per-tier cap. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Crystals")
    bool CanAddCount(FCrystalId Id, int32 Count = 1) const;

    void BindSharedItems(UPoolSubsystem *Pool, FName CharacterKey);

    bool IsSharingItems() const { return SharedPool.IsValid(); }
    FName GetPouchCharacterKey() const { return PouchKey; }
    UPoolSubsystem *GetPouchPool() const { return SharedPool.Get(); }

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void UnbindSharedItems();

    const TMap<FCrystalId, int32> *GetPouchStacks() const;

    TWeakObjectPtr<UPoolSubsystem> SharedPool;
    FName PouchKey;

    TMap<FCrystalId, int32> &PoolFor(ECrystalType Type);
    const TMap<FCrystalId, int32> &PoolFor(ECrystalType Type) const;

    static int32 SumAtTier(const TMap<FCrystalId, int32> &Pool, EItemTier Tier);
};
