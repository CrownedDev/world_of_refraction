
#pragma once

#include "CoreMinimal.h"
#include "Inventory/ItemTier.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "FEvolutionAttachment.generated.h"

class UEvolutionItemData;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FEvolutionAttachment
{
    GENERATED_BODY()

    /** Evolution item asset. Retargets to UEvolutionItemData* in commit 3. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    UEvolutionItemData *Item = nullptr;

    /** Per-instance (leveled) TIER — copied from the owning FEvolutionInventoryEntry at slot time (primary slot, in FCombatLoadout inflation), or seeded from the asset for the weapon/ring- attached form (no owned-instance source until the gear-attach op exists). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    EItemTier Tier = EItemTier::F_Tier;

    /** Link to the owned FEvolutionInventoryEntry this attachment references (the gear-side mirror of FCombatLoadout::PrimaryEvolutionInstance, iii-b). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    FGuid InstanceID;

    /** Per-instance durability. Only meaningful when the item's Breakability allows wear. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    int32 CurrentDurability = 0;

    // ==================== PER-INSTANCE ROLL STATE ==================== Carried from FEvolutionInventoryEntry when slotted (U3) — the slotted crystal keeps its instance roll.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    FEquipmentStatBonus GeneratedStatBonus;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    FResistanceBonus GeneratedResistance;

    // Roll pools — stats + resistance, two independent economies. STORAGE ONLY (U0);
    // default 0 = inert. Seeded/carried in U3.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    int32 StatPool = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    int32 StatMaxPool = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    int32 ResistancePool = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Evolution")
    int32 ResistanceMaxPool = 0;

    bool IsBroken() const;

    bool ApplyWear(int32 Amount, bool bForceWear = false);

    int32 RepairBetweenCombats(int32 Amount);
};
