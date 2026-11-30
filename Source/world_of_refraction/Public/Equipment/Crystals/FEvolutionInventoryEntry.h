
#pragma once

#include "CoreMinimal.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemQuality.h"
#include "FEvolutionInventoryEntry.generated.h"

class UEvolutionItemData;

USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FEvolutionInventoryEntry
{
    GENERATED_BODY()

    /** Stable per-instance identity. Generated when added to inventory.
     *  Does NOT transfer to FEvolutionAttachment when the item is slotted. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    FGuid InstanceID;

    /** Evolution item asset. Null in default-constructed entries. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    UEvolutionItemData *Item = nullptr;

    /** Per-instance TIER — seeded from the evolution asset at acquisition; the LevelUp/Downgrade target (asset Tier is the starting value / fallback). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    EItemTier Tier = EItemTier::F_Tier;

    /** Per-instance QUALITY — rolled at drop (weighted, Luck/perk-biased) and stamped here; never
     *  mutated by leveling. Placeholder default until the weighted-roll cluster; nothing reads it yet. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    EItemQuality Quality = EItemQuality::F_Quality;

    /** Per-instance PERSISTED durability (matches FEvolutionAttachment::CurrentDurability's int32 so they copy cleanly). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    int32 CurrentDurability = 0;

    // ==================== PER-INSTANCE ROLL STATE ==================== The rolled stat/resistance layers live HERE on the instance (not the asset — the asset's Generated* is preview-only).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    FEquipmentStatBonus GeneratedStatBonus;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    FResistanceBonus GeneratedResistance;

    // Roll pools — stats + resistance, two independent economies.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    int32 StatPool = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    int32 StatMaxPool = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    int32 ResistancePool = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Evolution")
    int32 ResistanceMaxPool = 0;

    FEvolutionInventoryEntry() = default;

    explicit FEvolutionInventoryEntry(UEvolutionItemData *InItem)
        : InstanceID(FGuid::NewGuid()), Item(InItem) {}
};
