
#pragma once

#include "CoreMinimal.h"
#include "Inventory/InventoryConstants.h"
#include "Inventory/ItemTier.h"
#include "Inventory/ItemQuality.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Equipment/FEquipmentStatBonus.h"
#include "Equipment/FResistanceBonus.h"
#include "FWeaponInventoryEntry.generated.h"

class UWeaponData;
class USpellData;
class UAbilityData;

/** FWeaponInventoryEntry Represents a single weapon INSTANCE in inventory with its attached crystal state Slot cost varies based on crystal: Base=1, Crystal=2, Evolution=3 This is RUNTIME STATE - the actual crystal attached to this specific weapon instance. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FWeaponInventoryEntry
{
    GENERATED_BODY()

    /** The weapon data asset (immutable template) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    UWeaponData *Weapon = nullptr;

    /** Stable per-entry session ID. */
    UPROPERTY(BlueprintReadOnly, Category = "Identity")
    int32 InstanceID = 0;

    /** Persistent owned-instance identity (shape-B loadout referencing). */
    UPROPERTY(BlueprintReadOnly, Category = "Identity")
    FGuid PersistentID;

    /** Per-instance TIER — seeded from the weapon asset at acquisition, then MUTATED by the future leveling action (the asset Tier is the starting value / fallback). */
    UPROPERTY(BlueprintReadOnly, Category = "Identity")
    EItemTier Tier = EItemTier::F_Tier;

    /** Per-instance QUALITY — rolled at drop (weighted, Luck/perk-biased) and stamped here; never
     *  mutated by leveling. Placeholder default until the weighted-roll cluster lands; nothing
     *  reads it yet. */
    UPROPERTY(BlueprintReadOnly, Category = "Identity")
    EItemQuality Quality = EItemQuality::F_Quality;

    /** The ELEMENT socket (B-351, D-141): a refined crystal (gem) or an evolution, discriminated by Kind. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FRuntimeAttachedItem AttachedItem;

    /** The STONE socket (B-351, D-141): an augment stone (Kind AugmentStone) or empty. GearSockets.h. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    FRuntimeAttachedItem StoneSocket;

    /** Granted already built (a prebuilt find, or starting gear handed out with its crystal). (D-231) */
    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    bool bPrebuilt = false;

    /** The prebuilt's own crystal may be taken out (its setting). The rule: GearSockets::IsCrystalFixed. (D-231) */
    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    bool bCrystalRemovable = false;

    /** A Gate starting set's weapon (a class default kit piece, D-221): its set has at least
     *  WeaponSetRules::STARTER_SET_MIN_SKILL_SLOTS skill places (D-305, WeaponSetRules::GetSetTierSlots). */
    UPROPERTY(BlueprintReadOnly, Category = "Weapon")
    bool bGateStarter = false;

    /** Spells assigned to this weapon's crystal slots (lost when crystal removed) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    TArray<USpellData *> AssignedSpells;

    /** D-224 (B-517): on a loadout's copy of the piece this is the worn entry's list (FLoadoutSlot); an owned piece holds none (OBSOLETE there, deleted in stage 6). 
     *  B-351d (D-145): the player's pick per spell slot of the crystal's one list (null = the built-in there; the
     *  built-ins are the crystal's spells on this item (AssignedSpells)). SkillSlotList.h. Lost with the crystal, like AssignedSpells. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    TArray<USpellData *> SpellPicks;

    /** B-351d (D-145): true once the player has edited this crystal's one spell list; until then the loadout reads the
     *  pre-D-145 position merge (AssignedSpells, OBSOLETE once PIE-verified). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    bool bSpellSlotsActive = false;

    /** D-224 (B-517): on a loadout's copy of the piece this is the worn entry's list (FLoadoutSlot); an owned piece holds none (OBSOLETE there, deleted in stage 6). 
     *  B-351 (D-145): the player's pick per skill slot (null = the built-in there). SkillSlotList.h. The replaced
     *  built-ins stay on the weapon asset (PresetAbilities), so a cleared pick restores them. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    TArray<UAbilityData *> SkillPicks;

    /** B-351 (D-145): true once the player has edited this weapon's one skill-slot list; until then the loadout reads
     *  the pre-D-145 lists (AssignedAbilities and the stone list, OBSOLETE). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
    bool bSkillSlotsActive = false;

    /** Per-instance stat bonus state. */
    UPROPERTY(BlueprintReadWrite, Category = "Mastery")
    FEquipmentStatBonus StatBonus;

    /** Per-instance status-buildup resistance (per-category, own zero-sum pool). */
    UPROPERTY(BlueprintReadWrite, Category = "Mastery")
    FResistanceBonus ResistanceBonus;

    // ==================== ROLL POOLS (per-instance) ==================== Two independent roll economies — stats and resistance.
    UPROPERTY(BlueprintReadWrite, Category = "Mastery")
    int32 StatPool = 0;

    UPROPERTY(BlueprintReadWrite, Category = "Mastery")
    int32 StatMaxPool = 0;

    UPROPERTY(BlueprintReadWrite, Category = "Mastery")
    int32 ResistancePool = 0;

    UPROPERTY(BlueprintReadWrite, Category = "Mastery")
    int32 ResistanceMaxPool = 0;

    // D-224
    static FWeaponInventoryEntry CreateFromWeapon(UWeaponData *InWeapon);

    // OBSOLETE (B-521, D-224; delete in asset overhaul stage 6 with the asset's AttachedItem): CreateFromWeapon plus the asset's baked crystal, for the old authored layout only (an inventory asset's Weapons, an authored loadout).
    static FWeaponInventoryEntry CreateFromAuthoredWeapon(UWeaponData *InWeapon);

    bool IsValid() const
    {
        return Weapon != nullptr;
    }

    bool HasCrystal() const
    {
        return !AttachedItem.IsEmpty();
    }

    bool IsEvolved() const
    {
        return AttachedItem.IsEvolution();
    }

    int32 GetSlotCost() const
    {
        if (!HasCrystal())
        {
            return InventoryConstants::WEAPON_BASE_SLOT_COST;
        }
        return InventoryConstants::GetWeaponSlotCost(true, IsEvolved());
    }

    ESpellElement GetElement() const
    {
        return AttachedItem.GetElement();
    }

    bool CanCastSpells() const
    {
        return !AttachedItem.IsEmpty();
    }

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

    // D-141
    const FRuntimeAttachedItem &GetStoneAttachment() const
    {
        return StoneSocket.IsEmpty() ? AttachedItem : StoneSocket;
    }

    bool HasStatModifiers() const
    {
        return AttachedItem.HasStatModifiers();
    }

    FString GetStatModifierSummary() const
    {
        return AttachedItem.GetStatModifierSummary();
    }

    bool operator==(const FWeaponInventoryEntry &Other) const
    {
        return Weapon == Other.Weapon && AttachedItem == Other.AttachedItem && StoneSocket == Other.StoneSocket;
    }

    bool operator!=(const FWeaponInventoryEntry &Other) const
    {
        return !(*this == Other);
    }
};
