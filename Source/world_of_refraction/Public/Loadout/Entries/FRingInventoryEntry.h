
#pragma once

#include "CoreMinimal.h"
#include "Inventory/InventoryConstants.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemQuality.h"

#include "FRingInventoryEntry.generated.h"

class URingData;
class USpellData;

/** FRingInventoryEntry Represents a single ring INSTANCE in inventory with its attached crystal state Slot cost: Base=1 (with crystal), Evolved=2 This is RUNTIME STATE - the actual crystal attached to this specific ring instance. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FRingInventoryEntry
{
    GENERATED_BODY()

    /** The ring data asset (immutable template) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ring")
    URingData *Ring = nullptr;

    /** Stable per-entry session ID. */
    UPROPERTY(BlueprintReadOnly, Category = "Identity")
    int32 InstanceID = 0;

    /** Persistent owned-instance identity (shape-B loadout referencing). */
    UPROPERTY(BlueprintReadOnly, Category = "Identity")
    FGuid PersistentID;

    /** Per-instance TIER — seeded from the ring asset at acquisition, then MUTATED by the future leveling action (asset Tier is the starting value / fallback). */
    UPROPERTY(BlueprintReadOnly, Category = "Identity")
    EItemTier Tier = EItemTier::F_Tier;

    /** Per-instance QUALITY — rolled at drop (weighted, Luck/perk-biased) and stamped here; never
     *  mutated by leveling. Placeholder default until the weighted-roll cluster; nothing reads it yet. */
    UPROPERTY(BlueprintReadOnly, Category = "Identity")
    EItemQuality Quality = EItemQuality::F_Quality;

    /** The ELEMENT socket (B-351, D-141): a refined crystal (gem) or an evolution, discriminated by Kind. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ring")
    FRuntimeAttachedItem AttachedItem;

    /** The STONE socket (B-351, D-141): an augment stone (Kind AugmentStone) or empty. GearSockets.h. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ring")
    FRuntimeAttachedItem StoneSocket;

    /** Granted already built (a prebuilt find, or starting gear handed out with its crystal). (D-231) */
    UPROPERTY(BlueprintReadOnly, Category = "Ring")
    bool bPrebuilt = false;

    /** The prebuilt's own crystal may be taken out (its setting). The rule: GearSockets::IsCrystalFixed. (D-231) */
    UPROPERTY(BlueprintReadOnly, Category = "Ring")
    bool bCrystalRemovable = false;

    /** Spells assigned to this ring's crystal slots (lost when crystal removed) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ring")
    TArray<USpellData *> AssignedSpells;

    /** D-224 (B-517): on a loadout's copy of the piece this is the worn entry's list (FLoadoutSlot); an owned piece holds none (OBSOLETE there, deleted in stage 6). 
     *  B-351d (D-145): the player's pick per spell slot of the crystal's one list (null = the built-in there; the
     *  built-ins are the ring asset's PresetSpells). SkillSlotList.h. Lost with the crystal, like AssignedSpells. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ring")
    TArray<USpellData *> SpellPicks;

    /** B-351d (D-145): true once the player has edited this crystal's one spell list; until then the loadout reads the
     *  pre-D-145 position merge (AssignedSpells, OBSOLETE once PIE-verified). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ring")
    bool bSpellSlotsActive = false;

    /** Per-instance stat bonus state. */
    UPROPERTY(BlueprintReadWrite, Category = "Engravings")
    FEquipmentStatBonus StatBonus;

    /** Per-instance status-buildup resistance (per-category, own zero-sum pool). */
    UPROPERTY(BlueprintReadWrite, Category = "Engravings")
    FResistanceBonus ResistanceBonus;

    // ==================== ROLL POOLS (per-instance) ==================== Two independent roll economies — stats and resistance.
    UPROPERTY(BlueprintReadWrite, Category = "Engravings")
    int32 StatPool = 0;

    UPROPERTY(BlueprintReadWrite, Category = "Engravings")
    int32 StatMaxPool = 0;

    UPROPERTY(BlueprintReadWrite, Category = "Engravings")
    int32 ResistancePool = 0;

    UPROPERTY(BlueprintReadWrite, Category = "Engravings")
    int32 ResistanceMaxPool = 0;

    // D-224
    static FRingInventoryEntry CreateFromRing(URingData *InRing);

    // OBSOLETE (B-521, D-224; delete in asset overhaul stage 6 with the asset's AttachedItem): CreateFromRing plus the asset's baked crystal, for the old authored layout only (an inventory asset's Rings, an authored loadout).
    static FRingInventoryEntry CreateFromAuthoredRing(URingData *InRing);

    bool IsValid() const
    {
        return Ring != nullptr;
    }

    bool HasCrystal() const
    {
        return !AttachedItem.IsEmpty();
    }

    bool CanBeEquipped() const
    {
        return IsValid() && HasCrystal();
    }

    bool IsEvolved() const
    {
        return AttachedItem.IsEvolution();
    }

    int32 GetSlotCost() const
    {
        return InventoryConstants::GetRingSlotCost(IsEvolved());
    }

    ESpellElement GetElement() const;

    TArray<USpellData *> GetSpells() const
    {
        return AttachedItem.CanProvideSpells() ? AssignedSpells : TArray<USpellData *>();
    }

    int32 GetSpellCount() const
    {
        return AttachedItem.CanProvideSpells() ? AssignedSpells.Num() : 0;
    }

    void RemoveCrystal()
    {
        AttachedItem = FRuntimeAttachedItem();
        AssignedSpells.Empty();
        SpellPicks.Empty();
        bSpellSlotsActive = false;
    }

    FRuntimeAttachedItem &GetAttachedItem()
    {
        return AttachedItem;
    }

    const FRuntimeAttachedItem &GetAttachedItem() const
    {
        return AttachedItem;
    }

    bool HasStatModifiers() const
    {
        return AttachedItem.HasStatModifiers();
    }

    FString GetStatModifierSummary() const
    {
        return AttachedItem.GetStatModifierSummary();
    }

    bool operator==(const FRingInventoryEntry &Other) const
    {
        return Ring == Other.Ring && AttachedItem == Other.AttachedItem && StoneSocket == Other.StoneSocket;
    }

    bool operator!=(const FRingInventoryEntry &Other) const
    {
        return !(*this == Other);
    }
};
