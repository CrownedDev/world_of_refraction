
#pragma once

#include "CoreMinimal.h"
#include "Inventory/InventoryConstants.h"
#include "Loadout/LoadoutConstants.h"
#include "Character/ECharacterClass.h"
#include "Equipment/Weapons/EWeaponSlotType.h"
#include "Skills/Definitions/SpellSchool.h"
#include "Skills/Definitions/ESpellElement.h"
#include "Equipment/Crystals/FEvolutionAttachment.h"
#include "Loadout/Entries/FWeaponLoadoutEntry.h"
#include "Loadout/Entries/FRingLoadoutEntry.h"
#include "Loadout/Entries/FItemLoadoutSlot.h"
#include "Loadout/FLoadoutSlot.h"
#include "Loadout/Entries/FApparelEntry.h"
#include "FCombatLoadout.generated.h"

class USpellData;
class UAbilityData;
class UInventoryComponent;
class UEvolutionItemData;
class UStanceData;
class UInfusionDisplayData;
struct FSavedLoadout;
struct FWornGear;

/** FBDElementSpellPool One Broken Darkness element spell pool. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FBDElementSpellPool
{
    GENERATED_BODY()

    /** Element this pool channels (Fire/Water/Earth/Wind/Light/Lightning/Void) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spells")
    ESpellElement Element = ESpellElement::Generic;

    /** Spells in this pool (max 6, every entry must match Element) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spells")
    TArray<USpellData *> Spells;
};

/**
 * FCombatLoadout
 * Complete loadout configuration for combat
 *
 * Class-specific rules:
 * - Generic: Primary (Weapon/Ring/Evolution) + Secondary (Weapon only)
 * - Caster: Primary (Weapon/Ring/Evolution) + 24 innate spells
 * - Resonator: Primary (Weapon/Evolution) + ring loadout
 */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FCombatLoadout
{
    GENERATED_BODY()

    /** Loadout name for UI */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Identity")
    FString LoadoutName = TEXT("Default Loadout");

    static FCombatLoadout CreateFromSavedLoadout(const FSavedLoadout &SavedLoadout);

    static FCombatLoadout CreateFromSavedLoadout(const FSavedLoadout &SavedLoadout,
                                                 const class UInventoryComponent *OwnedInventory,
                                                 const class UEvolutionInventoryComponent *OwnedEvolutions);

    // OBSOLETE (B-313, Q-155): no longer called for a member with a pouch (fights use the pouch as it is); a rest-spot refill of the pouch replaces it.
    static void ApplyAutoEquip(FCombatLoadout &Loadout, AActor *OwningActor);

    // D-111
    FSavedLoadout ToSavedLoadout(ECharacterClass CharacterClass) const;

    // D-221
    FWornGear ToWornGear(ECharacterClass CharacterClass) const;

    // D-224
    void ApplyEntryPicks(const TArray<FLoadoutSlot> &Entries);

    // Q-518
    // TODO: remove in stage 5.
    void FillEmptyPicksFromKnown(const TArray<UAbilityData *> &KnownAbilities, const TArray<USpellData *> &KnownSpells);

    // D-221
    static FCombatLoadout CreateFromWornGear(const FWornGear &Worn, ECharacterClass CharacterClass,
                                             const class UInventoryComponent *OwnedInventory,
                                             const class UEvolutionInventoryComponent *OwnedEvolutions,
                                             bool bFallbackShowPrimary = true);

    /** A lore loadout (the character asset's own) is rebuilt from the asset each spawn and never kept; a custom one (the player's) is kept per character. (D-111) */
    UPROPERTY(Transient, BlueprintReadOnly, Category = "1. Identity")
    bool bLore = false;

    // Q-347
    TSharedPtr<const FSavedLoadout> HeldHomeLoadout;

    // ==================== PRIMARY EQUIPMENT ====================
    /** Does this character start combat with weapon drawn? */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "1. Identity")
    bool bShowPrimary = true;

    /** Primary slot type (Weapon/Ring/Evolution) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Primary")
    EPrimarySlotType PrimarySlotType = EPrimarySlotType::None;

    /** Primary weapon (when PrimarySlotType == Weapon) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Primary")
    FWeaponLoadoutEntry PrimaryWeapon;

    /** Primary ring (Generic/Caster only, when PrimarySlotType == Ring) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Primary")
    FRingLoadoutEntry PrimaryRing;

    /** Active evolution item slotted in the primary loadout slot (when PrimarySlotType == Evolution). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Primary")
    FEvolutionAttachment PrimaryEvolution;

    /** InstanceID of the owned FEvolutionInventoryEntry this primary slot was inflated from (retained from FSavedLoadout::PrimaryEvolutionInstance — previously read once and dropped). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Primary")
    FGuid PrimaryEvolutionInstance;

    /** Spells selected from evolution (max 6) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Primary")
    TArray<USpellData *> EvolutionSpells;

    /** Secondary slot type (None or Weapon - Ring removed) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Secondary")
    ESecondarySlotType SecondarySlotType = ESecondarySlotType::None;

    /** Secondary weapon (Generic only) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Secondary")
    FWeaponLoadoutEntry SecondaryWeapon;

    /** Ring loadout (Resonator only - 5 normal, 3 if evolved) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Rings")
    TArray<FRingLoadoutEntry> RingLoadout;

    /** Innate spells (Caster only - max 24).
     *  For Broken Darkness this is the always-available Darkness pool (max 6). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spells")
    TArray<USpellData *> InnateSpells;

    /** Broken Darkness per-element spell pools (Fire/Water/Earth/Wind/Light/
     *  Lightning/Void). Each pool is locked until its element is absorbed.
     *  Empty / unused for non-BD characters. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spells")
    TArray<FBDElementSpellPool> BDSpellPools;

    /** Item slots (max 6, max 3 Quantity per slot, unique by ECrystalType)
     *  OBSOLETE (B-313, D-111, D-117): a party member's fight items are its own pouch (ULoadoutComponent::
     *  GetUsableItems / UseCarriedItem); these slots are read only for an actor with no pouch (enemies) and for
     *  the preset rules / picks still on them (B-313b). Delete after Crown's PIE pass. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Items")
    TArray<FItemLoadoutSlot> ItemSlots;

    /** Propagated from FSavedLoadout at CreateFromSavedLoadout. When true,
     *  ApplyAutoEquip refills item slots from UCrystalInventoryComponent at
     *  combat start (called by ULoadoutComponent::PrepareForBattle). */
    UPROPERTY(BlueprintReadWrite, Category = "Items")
    bool bAutoEquipItemsOnCombatStart = false;

    /** Active ring index for Resonator */
    UPROPERTY(BlueprintReadWrite, Category = "Runtime")
    int32 ActiveRingIndex = 0;

    // D-164

    /** Apparel worn with this loadout: outside the budget, up to ApparelRules::MAX_APPAREL_SLOTS (add through ApparelRules::AddApparel). */
    UPROPERTY(BlueprintReadWrite, Category = "Apparel")
    TArray<FApparelEntry> Apparel;

    // D-110

    /** Order: the primary weapon or adapter, the secondary weapon, then the Resonator's adapters. */
    UPROPERTY(BlueprintReadOnly, Category = "Runtime|Slots")
    TArray<FLoadoutSlot> Slots;

    /** The weapon in hand, INDEX_NONE for none (mirrors ULoadoutComponent::GetActiveWeapon). */
    UPROPERTY(BlueprintReadOnly, Category = "Runtime|Slots")
    int32 ActiveWeaponSlot = INDEX_NONE;

    /** The adapter in use, INDEX_NONE for none (the Resonator's active ring, or a primary ring). */
    UPROPERTY(BlueprintReadOnly, Category = "Runtime|Slots")
    int32 ActiveAdapterSlot = INDEX_NONE;

    // TODO: goes once B-309c (the save stores the slots) is merged and B-309f moves the authored presets.
    void BuildSlotsFromOldFields(ECharacterClass CharacterClass);

    void RefreshActiveSlots(ECharacterClass CharacterClass);

    // TODO: goes with BuildSlotsFromOldFields; until then a loadout authored in the old fields (91 spec cases, the presets) reads right (B-309d4 measured).
    void EnsureSlotsInStep(ECharacterClass CharacterClass);

    void RebuildLegacyFromSlots(ECharacterClass CharacterClass);

    void EditSlots(ECharacterClass CharacterClass, TFunctionRef<void(FCombatLoadout &)> Edit);

    void EditGearEntries(ECharacterClass CharacterClass, TFunctionRef<void(int32 Place, FWeaponLoadoutEntry *, FRingLoadoutEntry *)> Edit);

    FLoadoutSlot *FindSlotAt(int32 Place);
    const FLoadoutSlot *FindSlotAt(int32 Place) const;

    FLoadoutSlot &PutSlotAt(int32 Place, const FLoadoutSlot &Slot);

    bool ClearSlotAt(int32 Place);

    const FWeaponLoadoutEntry *GetLegacyWeaponEntry(int32 SlotIndex) const;
    const FRingLoadoutEntry *GetLegacyRingEntry(int32 SlotIndex) const;

    static TArray<FString> ValidateBDSpellLoadout(
        const TArray<USpellData *> &InnateSpells,
        const TArray<FBDElementSpellPool> &BDSpellPools,
        int32 Discount = 0,
        bool bCheckWeight = false,
        int32 Budget = INDEX_NONE);  // INDEX_NONE: the full BD_SPELL_BUDGET

    TArray<UAbilityData *> GetAllAbilities() const;

    TArray<USpellData *> GetAllSpells() const;

    /**
     * S-55: the pool a Broken Darkness caster casts from with Active as its active (last absorbed) element:
     * that element's pool plus a copy of each Generic spell in the Darkness pool (D-301), or the Darkness pool
     * (InnateSpells) when Active is Darkness or that list is empty.
     */
    TArray<USpellData *> GetBDCastPool(ESpellElement Active, ESpellElement &OutPoolElement) const;

    /** D-301 point 3: everything a Broken Darkness caster can cast now, its Darkness pool then the GetBDCastPool list (no repeats). */
    TArray<USpellData *> GetBDCastableSpells(ESpellElement Active) const;

    TArray<FItemLoadoutSlot> GetUsableItemSlots() const;

    int32 GetTotalItemUses() const;

    bool HasDuplicateItemTypes() const;

    int32 GetInnateSpellCountForSchool(ESpellSchool School) const;

    /** D-240: the spell points its innate spells (and, for Broken Darkness, its pools) use, after Discount. */
    int32 GetSpellPointsUsed(int32 Discount, bool bBrokenDarkness) const;

    /** S-59 (Q-S59): the equipped innate (and Broken Darkness pool) spells past Budget, counted in equip order
     *  (innate first, then each pool); a spell that also sits within the budget elsewhere is not over. */
    TArray<USpellData *> GetSpellsOverBudget(int32 Discount, int32 Budget, bool bBrokenDarkness) const;

    bool IsEvolutionLoadout() const { return PrimarySlotType == EPrimarySlotType::Evolution; }

    bool HasPrimaryWeapon() const
    {
        return (PrimarySlotType == EPrimarySlotType::Weapon || PrimarySlotType == EPrimarySlotType::None) && PrimaryWeapon.IsValid();
    }

    bool HasPrimaryRing() const { return PrimarySlotType == EPrimarySlotType::Ring && PrimaryRing.IsValid(); }

    bool HasSecondaryWeapon() const { return SecondarySlotType == ESecondarySlotType::Weapon && SecondaryWeapon.IsValid(); }

    void Clear();

    void InitializeForClass(ECharacterClass CharClass);
};