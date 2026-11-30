#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Inventory/ItemTier.h"
#include "Equipment/Crystals/FBrokenCrystalPayload.h"
#include "CrystalManager.generated.h"

class UEvolutionItemData;
class ULoadoutComponent;
struct FRuntimeAttachedItem;

/**
 * UCrystalManager
 *
 * Unified crystal lifecycle and event broker. Owns:
 *  - Post-cast durability wear (replaces UWeaponManager::ProcessPostCastWear
 *    and URingManager::ProcessPostCastWear)
 *  - Unified broadcasts: OnCrystalBroken, OnCrystalDurabilityChanged
 *
 * Per-instance durability state lives on FRuntimeAttachedItem; this
 * manager operates on the attachment provided by the caller directly
 * and broadcasts breaks via the discriminated FBrokenCrystalPayload.
 */
UCLASS()
class WORLD_OF_REFRACTION_API UCrystalManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase &Collection) override;
    virtual void Deinitialize() override;

    // D-224
    void ProcessPostCastWear(
        AActor *Actor,
        UObject *Holder,
        FRuntimeAttachedItem &Attachment,
        EItemTier ActionTier,
        int32 InfusionLevel,
        bool bIsSpell,
        TOptional<EItemTier> GapTier = TOptional<EItemTier>(),
        float InfusionWearMultiplier = 1.0f);

    // D-224
    static int32 ComputeCastWear(const AActor *Actor, EItemTier WearTier, EItemTier ActionTier, int32 InfusionLevel, bool bIsSpell,
                                 TOptional<EItemTier> GapTier = TOptional<EItemTier>(), float InfusionWearMultiplier = 1.0f);

    void ProcessPostCastEvolutionWear(
        AActor *Actor,
        ULoadoutComponent *LC,
        EItemTier ActionTier,
        int32 InfusionLevel,
        bool bIsSpell,
        float InfusionWearMultiplier = 1.0f);

    void ProcessPostCastGearEvolutionWear(
        AActor *Actor,
        FRuntimeAttachedItem &Attachment,
        EItemTier ActionTier,
        int32 InfusionLevel,
        bool bIsSpell,
        float InfusionWearMultiplier = 1.0f);

    DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
        FOnCrystalBroken,
        AActor *, Actor,
        UObject *, Holder,
        FBrokenCrystalPayload, Payload);

    /** Fires when any tracked attachment's durability hits 0. */
    UPROPERTY(BlueprintAssignable, Category = "Crystal Manager|Events")
    FOnCrystalBroken OnCrystalBroken;

    void NotifyCrystalBroken(AActor *Actor, UObject *Holder, const FBrokenCrystalPayload &Payload);

    DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
        FOnCrystalDurabilityChanged,
        AActor *, Actor,
        UObject *, Holder,
        int32, NewDurability,
        int32, MaxDurability);

    /** Fires whenever a tracked crystal's durability changes (per-cast wear).
     *  Use for real-time UI durability bar updates. */
    UPROPERTY(BlueprintAssignable, Category = "Crystal Manager|Events")
    FOnCrystalDurabilityChanged OnCrystalDurabilityChanged;

    void DebugBreakActiveCrystal();

    void DebugForceWearActiveCrystal(int32 Amount = 10);

    void WOR_WearTable();

    void WOR_SimCast(int32 ActionTier, int32 InfusionLevel);

    void WOR_CrystalState();

private:

    ULoadoutComponent *GetLoadoutComponent(AActor *Actor) const;
};
