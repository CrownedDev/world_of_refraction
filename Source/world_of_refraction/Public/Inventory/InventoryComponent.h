
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Inventory/InventoryConstants.h"
#include "Inventory/EInventoryChangeType.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Equipment/Crystals/FFusionId.h"
#include "Loadout/Entries/FSpellCollection.h"
#include "Loadout/Entries/FAbilityCollection.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Loadout/FCombatLoadout.h"
#include "InventoryComponent.generated.h"

class USpellData;
class UAbilityData;
class USkillDataBase;
class UWeaponData;
class UEquipmentDataBase;
class UApparelData;
class URingData;
class UEvolutionItemData;
class UInventoryData;
class UCharacterData;
class UCrystalInventoryComponent;
class UEvolutionInventoryComponent;
class UPoolSubsystem;
struct FRolledEnemyKit;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInventoryChanged, EInventoryChangeType, ChangeType);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGearSocketChanged, FGuid, GearID);
// D-115
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDuplicateGearReceived, FGuid, NewID, FGuid, OwnedID);

/** Two owned copies of one weapon or ring; the weaker goes to Gold or is dismantled. (D-115) */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FDuplicateGearPair
{
    GENERATED_BODY()

    /** The copy that stays: higher instance tier, then quality; on a tie the one owned first. */
    UPROPERTY(BlueprintReadOnly, Category = "Inventory|Duplicates")
    FGuid KeptID;

    UPROPERTY(BlueprintReadOnly, Category = "Inventory|Duplicates")
    FGuid WeakerID;

    UPROPERTY(BlueprintReadOnly, Category = "Inventory|Duplicates")
    bool bRing = false;
};

/**
 * UInventoryComponent
 * Manages all character inventory (what they OWN)
 *
 * Attach to any actor that needs inventory (player characters, party members)
 * Provides validation, capacity management, and Blueprint access
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class WORLD_OF_REFRACTION_API UInventoryComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UInventoryComponent();

    /** Initialize inventory from CharacterData template */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Setup")
    void InitializeFromCharacterData(UCharacterData *CharacterData);

    // D-225
    void SetRolledKit(const FRolledEnemyKit &Kit);
    /** S-133b: true on the battle stage once an enemy's kit is rolled, and after the kit is worn (RolledKit is consumed then); a map pawn has none. */
    bool HasRolledKit() const { return bKitRolled; }

    /** DRAW the run inventory FROM the account pool instead of the authored asset (Pool Draw step 2). */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Setup")
    void InitializeFromPool(UPoolSubsystem *Pool);

    // D-111
    void PushCustomLoadoutsToPool();

    /** Learned spells (max 50) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory|Spells")
    FSpellCollection Spells;

    /** Learned abilities (max 50) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory|Abilities")
    FAbilityCollection Abilities;

    /** Owned weapons with crystal/evolution state */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory|Weapons")
    TArray<FWeaponInventoryEntry> Weapons;

    /** Owned rings with crystal/evolution state */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory|Rings")
    TArray<FRingInventoryEntry> Rings;

    /** Configured maximum number of saved loadouts. OBSOLETE (B-311): creating and copying loadouts now caps custom
     *  loadouts at PoolConstants::MAX_CUSTOM_LOADOUTS (D-111); remove after Crown's PIE. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout|Config")
    int32 MaxSavedLoadouts = 5;

    /** Array of saved loadout configurations for this character. Per-instance
     *  runtime state — populated from UInventoryData at character spawn. */
    UPROPERTY()
    TArray<FCombatLoadout> SavedLoadouts;

    /** Index of the currently active loadout within SavedLoadouts. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loadout|Saved")
    int32 ActiveLoadoutIndex = 0;

    TArray<int32> GetLoadoutsUsing(const FGuid &PersistentID) const;

    // D-016
    int32 RemoveFromSavedLoadouts(const FGuid &PersistentID);

    static bool StripFromLoadout(FCombatLoadout &Loadout, const FGuid &PersistentID, ECharacterClass Class = ECharacterClass::Generic);

    static bool LoadoutHasGear(const FCombatLoadout &Loadout);

    // D-116
    static bool LoadoutHasPrimary(const FCombatLoadout &Loadout);

    /** Is the weapon, ring or evolution instance the primary of any saved loadout? Such a piece can't be dismantled until another primary is swapped in. (D-116) */
    UFUNCTION(BlueprintPure, Category = "Loadout|Saved")
    bool IsPrimaryInAnyLoadout(FGuid PersistentID) const;

    // D-116, Q-320
    bool RefillActivePrimary(const FGuid &Excluded = FGuid());

    // Q-085

    int32 LinkLoadoutsToOwned();

    int32 RefreshLoadoutsFromOwned(const FGuid &GearID);

    int32 RefreshEvolutionInLoadouts(const FGuid &EvoInstanceID);

    int32 DetachEvolutionFromOwnedGear(const FGuid &EvoInstanceID);

    int32 WriteLoadoutToOwned(int32 LoadoutIndex);

    FString GetOwnedGearSyncString() const;

    // D-020, Q-091

    bool DrawSharedGear();

    // D-221
    void WriteWornGear();

    // D-221
    bool WearWornGear(FCombatLoadout &Active);

    // D-221
    bool WoreRecordAtDraw() const { return bWoreRecord; }

    // OBSOLETE (B-321, D-117): a member draws only its own gear, so nothing is claimed away; delete after PIE.
    TArray<FText> ClaimActiveSharedGear();

    bool DrawsSharedGear() const { return SharedPool.IsValid(); }

    // Q-312
    FString CompareWithStore() const;

    // Q-312
    bool OwnsWeaponAsset(const UWeaponData *Weapon) const;
    bool OwnsRingAsset(const URingData *Ring) const;

    /** Learn a new spell */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Spells")
    bool LearnSpell(USpellData *Spell);

    /** Unlearn a spell */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Spells")
    bool UnlearnSpell(USpellData *Spell);

    /** Check if spell is known */
    UFUNCTION(BlueprintPure, Category = "Inventory|Spells")
    bool HasSpell(USpellData *Spell) const;

    /** Get spells by element */
    UFUNCTION(BlueprintPure, Category = "Inventory|Spells")
    TArray<USpellData *> GetSpellsByElement(ESpellElement Element) const;

    /** Learn a new ability */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Abilities")
    bool LearnAbility(UAbilityData *Ability);

    /** Unlearn an ability */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Abilities")
    bool UnlearnAbility(UAbilityData *Ability);

    /** Check if ability is known */
    UFUNCTION(BlueprintPure, Category = "Inventory|Abilities")
    bool HasAbility(UAbilityData *Ability) const;

    /** Get abilities for weapon type */
    UFUNCTION(BlueprintPure, Category = "Inventory|Abilities")
    TArray<UAbilityData *> GetAbilitiesForWeaponType(EWeaponType WeaponType) const;

    static EItemTier ResolveSpellTier(const AActor *Caster, const USpellData *Spell);

    static EItemTier ResolveAbilityTier(const AActor *Caster, const USkillDataBase *Skill);

    /** Add a weapon to inventory */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Weapons")
    bool AddWeapon(UWeaponData *Weapon);

    // D-225, ER-38
    bool AddDroppedGear(UEquipmentDataBase *Piece, EItemTier Tier);

    // S-78 (roadmap G5): a found apparel piece goes straight to the shared pool (apparel has no inventory copy), owned as a found
    // weapon is, its D-208 bonus line rolled; in a run it is a run find (ER-65f: hub gear only if worn at an extract or a boss win)
    bool AddDroppedApparel(UApparelData *Apparel, EItemTier Tier);

    /** Remove a weapon from inventory */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Weapons")
    bool RemoveWeapon(int32 WeaponIndex);

    /** Remove the owned weapon instance whose PersistentID matches — resolves the GUID to its array index, then removes by index. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Weapons")
    bool RemoveWeaponByPersistentID(FGuid PersistentID);

    /** Get weapon count */
    UFUNCTION(BlueprintPure, Category = "Inventory|Weapons")
    int32 GetWeaponCount() const { return Weapons.Num(); }

    /** Get weapon at index */
    UFUNCTION(BlueprintPure, Category = "Inventory|Weapons")
    FWeaponInventoryEntry GetWeaponAt(int32 Index) const;

    FWeaponInventoryEntry *FindOwnedWeapon(const FGuid &PersistentID);
    const FWeaponInventoryEntry *FindOwnedWeapon(const FGuid &PersistentID) const;
    FRingInventoryEntry *FindOwnedRing(const FGuid &PersistentID);
    const FRingInventoryEntry *FindOwnedRing(const FGuid &PersistentID) const;

    /** B-221 (Q-091, Crown): a piece another party member wears is on them, not in the shared inventory.
     *  OBSOLETE (B-321, D-117), with GetSelectableWeapons/Rings and IsWornByOtherMemberOf: delete after PIE. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Shared")
    bool IsWornByOtherMember(const FGuid &PersistentID) const;

    /** The weapons this member can pick: the inventory minus what other members wear. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Weapons")
    TArray<FWeaponInventoryEntry> GetSelectableWeapons() const;

    /** Get total weapon slot cost */
    UFUNCTION(BlueprintPure, Category = "Inventory|Weapons")
    int32 GetWeaponSlotCostTotal() const;

    /** Get remaining weapon capacity */
    UFUNCTION(BlueprintPure, Category = "Inventory|Weapons")
    int32 GetRemainingWeaponCapacity() const;

    /** Can add weapon (checks capacity) */
    UFUNCTION(BlueprintPure, Category = "Inventory|Weapons")
    bool CanAddWeapon(UWeaponData *Weapon) const;

    /** Remove crystal from weapon (its element socket only; B-533: the stone socket keeps its stone). (D-231) */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Weapons")
    bool RemoveCrystalFromWeapon(int32 WeaponIndex);

    /** Takes the stone out of the weapon's stone socket, destroyed; the element socket keeps its crystal. False if there was none or the index was invalid. (D-231) */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Weapons")
    bool RemoveStoneFromWeapon(int32 WeaponIndex);

    /** Attach an OWNED evolution (by EvoInstanceID) onto the owned weapon (by PersistentID), Spiritualist-gated. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Weapons")
    bool AttachEvolutionToWeapon(FGuid WeaponPersistentID, FGuid EvoInstanceID);

    /** Socket a crystal (refined gem) or augment stone onto the owned weapon (by PersistentID). (D-141) */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Weapons")
    bool AttachCrystalToWeapon(FGuid WeaponPersistentID, FCrystalId Id);

    /** Fuse two crystal halves directly onto the owned weapon (by PersistentID). */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Weapons")
    bool AttachFusionToWeapon(FGuid WeaponPersistentID, FFusionId FusionId);

    /** Remove a PLAYER-ATTACHED evolution from the owned weapon (by PersistentID), Spiritualist-gated. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Weapons")
    bool RemoveEvolutionFromWeapon(FGuid WeaponPersistentID);

    // D-285
    bool ApplyEvolutionRemovalWear(const FGuid &InstanceID, int32 WornDurability);

    /** Add a ring to inventory */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Rings")
    bool AddRing(URingData *Ring);

    /** Remove a ring from inventory */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Rings")
    bool RemoveRing(int32 RingIndex);

    /** Remove the owned ring instance whose PersistentID matches — resolves the GUID to its array index, then removes by index. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Rings")
    bool RemoveRingByPersistentID(FGuid PersistentID);

    /** Attach an OWNED evolution (by EvoInstanceID) onto the owned ring (by PersistentID). Ring
     *  counterpart of AttachEvolutionToWeapon — same reference model + one-evo-one-slot enforcement. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Rings")
    bool AttachEvolutionToRing(FGuid RingPersistentID, FGuid EvoInstanceID);

    bool IsEvolutionInUse(const FGuid &EvoInstanceID) const;

    /** Socket a refined gem or an augment stone onto the owned ring (by PersistentID). (D-141) */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Rings")
    bool AttachCrystalToRing(FGuid RingPersistentID, FCrystalId Id);

    /** Fuse two crystal halves directly onto the owned ring (by PersistentID). */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Rings")
    bool AttachFusionToRing(FGuid RingPersistentID, FFusionId FusionId);

    /** Remove a PLAYER-ATTACHED evolution from the owned ring (by PersistentID). Ring counterpart of
     *  RemoveEvolutionFromWeapon — same copy-back + 10% wear + break-on-zero + un-reference flow. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Rings")
    bool RemoveEvolutionFromRing(FGuid RingPersistentID);

    /** Get ring count */
    UFUNCTION(BlueprintPure, Category = "Inventory|Rings")
    int32 GetRingCount() const { return Rings.Num(); }

    /** Get ring at index */
    UFUNCTION(BlueprintPure, Category = "Inventory|Rings")
    FRingInventoryEntry GetRingAt(int32 Index) const;

    /** The rings this member can pick: the inventory minus what other members wear. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Rings")
    TArray<FRingInventoryEntry> GetSelectableRings() const;

    /** Get total ring slot cost */
    UFUNCTION(BlueprintPure, Category = "Inventory|Rings")
    int32 GetRingSlotCostTotal() const;

    /** Get remaining ring capacity */
    UFUNCTION(BlueprintPure, Category = "Inventory|Rings")
    int32 GetRemainingRingCapacity() const;

    /** Can add ring (checks capacity) */
    UFUNCTION(BlueprintPure, Category = "Inventory|Rings")
    bool CanAddRing(URingData *Ring) const;

    /** Remove crystal from ring (its element socket only; B-533: the stone socket keeps its stone). (D-231) */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Rings")
    bool RemoveCrystalFromRing(int32 RingIndex);

    /** Takes the stone out of the ring's stone socket, destroyed; the element socket keeps its crystal. (D-231) */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Rings")
    bool RemoveStoneFromRing(int32 RingIndex);

    // D-231
    bool IsCrystalFixedOn(const FGuid &GearID) const;

    // D-231, Q-534
    bool RestoreCrystal(const FGuid &GearID);

    int32 DebugBreakFixedCrystals();

    /** wor.Crystal.Wear out of a fight (S-58 5b PIE): wears the active loadout's main weapon's socketed piece on its owned entry, as a fight's
     *  wear would, so the loadout screens see it. Returns the durability after, or INDEX_NONE when there is nothing to wear. */
    int32 DebugWearPrimaryCrystal(int32 Amount);

    /** Get all evolution crystals owned by this character.
     *  Reads UEvolutionInventoryComponent on the owner. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Evolution")
    TArray<UEvolutionItemData *> GetEvolutionCrystals() const;

    /** Add Count crystals at Id via the sibling pool (gem/stone dispatched inside the component).
     *  Broadcasts Added on success. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Crystals")
    bool AddCrystal(FCrystalId Id, int32 Count = 1);

    /** Remove up to Count crystals at Id (gem/stone dispatched inside the component). Returns the
     *  number actually removed; broadcasts Removed when that is > 0. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Crystals")
    int32 RemoveCrystal(FCrystalId Id, int32 Count = 1);

    /** Atomic multi-remove primitive: remove the WHOLE set of crystals in one verify-then-commit, firing a SINGLE Removed (not one per item). */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Crystals")
    bool RemoveCrystals(const TArray<FCrystalId> &Ids);

    /** Atomic multi-ADD primitive: add the WHOLE set in one verify-then-commit, firing a SINGLE Added. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Crystals")
    bool AddCrystals(const TArray<FCrystalId> &Ids);

    /** Add an evolution instance via the sibling component. Broadcasts Added on success. bPastCap: debug kits only (UEvolutionInventoryComponent::AddInstance). */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Evolution")
    bool AddEvolutionInstance(UEvolutionItemData *Item, bool bPastCap = false);

    /** Remove the owned evolution instance with this InstanceID. Broadcasts Removed on success. */
    UFUNCTION(BlueprintCallable, Category = "Inventory|Evolution")
    bool RemoveEvolutionInstance(FGuid InstanceID);

    /** Get inventory summary for debug */
    UFUNCTION(BlueprintPure, Category = "Inventory|Debug")
    FString GetInventorySummary() const;

    /** Per-INSTANCE state dump (the diff tool for the pool draw — counts alone can't
     *  prove instance state survived). Lists, per owned item, the identity + leveled/
     *  rolled axes that the whole-entry draw must preserve:
     *   - weapons / rings : PersistentID (short), Tier, Quality, attached crystal (Type/Tier or none)
     *   - spells / abilities : InstanceID (short), Tier, Quality, asset name
     *   - evolutions : InstanceID (short), Tier, Quality, durability
     *   - crystals : per-pool stacks (Type Tier xN) — same shape as PrintPoolState for direct diff
     *  Read-only; resolves the sibling Crystal/Evolution components off the owner. After
     *  wor.Pool.Populate + wor.Pool.Draw, this should MATCH wor.Pool.Print's tiers/crystals. */
    UFUNCTION(BlueprintPure, Category = "Inventory|Debug")
    FString GetInventoryInstanceString() const;

    /** Fired on every inventory mutation — grant, removal, equip, or bulk-load. */
    UPROPERTY(BlueprintAssignable, Category = "Inventory|Events")
    FOnInventoryChanged OnInventoryChanged;

    /** Fired after an owned weapon's or ring's socket changed and the loadouts holding it were refreshed; the loadout component drops the parts the change broke. (D-081) */
    UPROPERTY(BlueprintAssignable, Category = "Inventory|Events")
    FOnGearSocketChanged OnGearSocketChanged;

    /** Fired when a weapon or ring added is a copy of one already owned. (D-115) */
    UPROPERTY(BlueprintAssignable, Category = "Inventory|Events")
    FOnDuplicateGearReceived OnDuplicateGearReceived;

    bool bSuppressDuplicateNotice = false;

    bool bPassingGearThrough = false;

    /** Every weaker copy of an owned weapon or ring, each paired with the copy that stays. (D-115) */
    UFUNCTION(BlueprintPure, Category = "Inventory|Duplicates")
    TArray<FDuplicateGearPair> FindDuplicateGear() const;

    int32 MoveLoadoutSlots(const FGuid &From, const FGuid &To);

private:
    void HandleGearSocketChanged(const FGuid &GearID);

    void PushGearToPool(const FGuid &GearID);

    /** Another member changed a piece; copy it (or drop it) and refresh the loadouts. */
    UFUNCTION()
    void HandlePoolGearChanged(FGuid GearID);

    /** This member's skills changed in the store (a give); reload them. */
    UFUNCTION()
    void HandlePoolSkillsChanged(FName CharacterKey);

    /** S-28: this member's worn record changed elsewhere (a Gate kit, a run's end); wear it, so the pawn and the record agree. */
    UFUNCTION()
    void HandleWornGearChanged(FName CharacterKey);

    void PullSkillsFromPool();
    void PushSkillsToPool();

    int32 AdoptPresetOnlyGear(const UPoolSubsystem &Pool);

    int32 StripUnownedGear();

    TMap<FName, const UCharacterData *> GetPartyMembersByKey() const;

    bool IsWornByOtherMemberOf(const FGuid &PersistentID, const TMap<FName, const UCharacterData *> &Party) const;

    TWeakObjectPtr<UPoolSubsystem> SharedPool;
    FName SharedGearKey;
    // Q-316, Q-316b
    bool bSkillsInStore = false;
    bool bPushingSkills = false;
    bool bKeepsCustomLoadouts = false;
    // S-83c: a run-only member with a worn record (a recruit's kit, PA-15) wears and writes it like a hub member
    bool bWearsRunRecord = false;
    bool bDrawsWholeArmoury = false;
    // D-221
    bool bWornGearHeld = false;
    bool bWoreRecord = false;
    /** The record as this pawn last wore or wrote it; a different stored one was changed elsewhere (S-6b) and this pawn
     *  stops writing it: the next pawn (a new map or fight) wears the new one. */
    TSharedPtr<const FWornGear> KnownWornGear;
    bool IsMineInStore(const UPoolSubsystem &Pool, const FGuid &GearID) const;
    bool bSyncingWithPool = false;

    void BroadcastInventoryChanged(EInventoryChangeType ChangeType) const;

    bool CommitRemoveCrystals(const TArray<FCrystalId> &Ids);

    bool CommitAddCrystals(const TArray<FCrystalId> &Ids);

    template <class TEntry>
    bool AttachEvolutionToGear(TArray<TEntry> &Gear, FGuid GearID, FGuid EvoInstanceID, const TCHAR *Op);
    template <class TEntry>
    bool AttachCrystalToGear(TArray<TEntry> &Gear, FGuid GearID, FCrystalId Id, const TCHAR *Op);
    template <class TEntry>
    bool AttachFusionToGear(TArray<TEntry> &Gear, FGuid GearID, FFusionId FusionId, const TCHAR *Op);
    template <class TEntry>
    bool RemoveEvolutionFromGear(TArray<TEntry> &Gear, FGuid GearID, const TCHAR *Op);
    template <class TEntry>
    bool RemoveCrystalFromGear(TArray<TEntry> &Gear, int32 Index, bool bStoneSocket);
    template <class TEntry>
    bool AddGearEntry(TArray<TEntry> &Gear, TEntry Entry, const UEquipmentDataBase &Asset, bool bPickupRoll = true);
    template <class TEntry>
    bool RemoveGearAt(TArray<TEntry> &Gear, int32 Index);

    void InitializeFromInventoryAsset(UCharacterData *CharacterData);

    void ApplyRolledKit(const UCharacterData &CharacterData, const FRolledEnemyKit &Kit);

    TSharedPtr<FRolledEnemyKit> RolledKit;
    bool bKitRolled = false;  // S-133b

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#if WITH_EDITOR
    /** Context menu debug */
    UFUNCTION(CallInEditor, Category = "Debug")
    void DebugLogInventory();
#endif
};
