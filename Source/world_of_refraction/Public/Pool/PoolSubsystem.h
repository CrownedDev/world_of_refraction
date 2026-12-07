// D-059

#pragma once

#include "CoreMinimal.h"
#include "Loadout/Entries/FApparelEntry.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Loadout/Entries/FSpellCollection.h"
#include "Loadout/Entries/FAbilityCollection.h"
#include "Equipment/Crystals/FEvolutionInventoryEntry.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Currency/CurrencyTypes.h"
#include "Loadout/FSavedLoadout.h"
#include "Loadout/ClassDefaultLoadoutData.h"
#include "Loadout/WornGear.h"
#include "Pool/PoolQueryTypes.h"
#include "Inventory/InventoryConstants.h"
#include "Infusion/InfusionLook.h"
#include "PoolSubsystem.generated.h"

class UInventoryData;
struct FCombatLoadout;
class UInfusionLookData;
class UCharacterData;
class UCharacterDataComponent;
struct FPartyMember;
class AActor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoolGearChanged, FGuid, GearID);

// D-117, Q-312
struct FPoolGearView
{
    TArray<const FWeaponInventoryEntry *> Weapons;
    TArray<const FRingInventoryEntry *> Adapters;
    TArray<const FEvolutionInventoryEntry *> Evolutions;

    int32 Num() const { return Weapons.Num() + Adapters.Num() + Evolutions.Num(); }
};

/** Everything one character carries (crystal and stone stacks, no limit) and its fight-item pick: up to SlotCount of the carried kinds that have a use, ITEM_SLOTS_START slots to begin with. (D-117, Q-322, D-250) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FPoolPouch
{
    GENERATED_BODY()

    /** Crystal and stone stacks carried: any number of kinds, any count (D-250). */
    UPROPERTY()
    TMap<FCrystalId, int32> Stacks;

    /** The fight-item slots (D-250): how many kinds FightItems can hold. */
    UPROPERTY()
    int32 SlotCount = InventoryConstants::ITEM_SLOTS_START;

    /** The carried kinds this character takes into fights, in pick order, at most SlotCount. Saved since v45 (FSavedPouch::FightItemStacks, Q-250). (D-250) */
    UPROPERTY()
    TArray<FCrystalId> FightItems;
};

/** Where one piece of gear stands in the run layer, by its ID. (D-111, D-097, Q-314) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FPoolRunMark
{
    GENERATED_BODY()

    /** Found or bought in this run: dropped at run end, its tier remembered for its definition. */
    UPROPERTY()
    bool bRunOnly = false;

    /** S-19: bought, not found: never kept as hub gear (D-221 keeps only worn finds). */
    UPROPERTY()
    bool bBought = false;

    /** A home piece taken on the run: at run end it goes back to the home state below (D-093 wear, D-111 attachments). */
    UPROPERTY()
    bool bOnRun = false;

    /** A weapon's or adapter's attachment (with its wear) as it left home. */
    UPROPERTY()
    FRuntimeAttachedItem HomeAttached;

    /** The spells on that attachment as it left home. */
    UPROPERTY()
    TArray<USpellData *> HomeSpells;

    /** An evolution's durability as it left home. */
    UPROPERTY()
    int32 HomeDurability = 0;
};

struct FPoolRunEndResult
{
    int32 Restored = 0;
    int32 Dropped = 0;
    int32 Remembered = 0;
    int32 KeptAsHubGear = 0;
};

namespace GearTierLoss
{
    constexpr int32 RANKS_LOST_ON_LOST_RUN = 3;  // D-219
}

// D-219, D-221
enum class EPoolRunEnding : uint8
{
    Kept,
    Lost,
    Quit,
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPoolItemsChanged);

namespace PoolConstants
{
    // D-111
    constexpr int32 MAX_CUSTOM_LOADOUTS = 5;
}

/** One character's learned skills, its own and kept (they used to come from its asset at every spawn). One instance per skill: a give moves it. (Q-316, Q-316b) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FPoolSkills
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FSpellInstance> Spells;

    UPROPERTY()
    TArray<FAbilityInstance> Abilities;
};

/** One character's picked infusion looks, look key (an element, or Ice) -> the look. D-279 (B-638): one map per place. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FPoolLookPicks
{
    GENERATED_BODY()

    UPROPERTY()
    TMap<FName, FSoftObjectPath> Weapon;

    /** The adapter's: a ring, on the hand. */
    UPROPERTY()
    TMap<FName, FSoftObjectPath> Hand;

    /** Innate's and Evolution's. */
    UPROPERTY()
    TMap<FName, FSoftObjectPath> Body;

    TMap<FName, FSoftObjectPath> *ForPlace(EInfusionLookKind Kind);
    const TMap<FName, FSoftObjectPath> *ForPlace(EInfusionLookKind Kind) const;
    bool IsEmpty() const { return Weapon.IsEmpty() && Hand.IsEmpty() && Body.IsEmpty(); }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInfusionLooksChanged, FName, CharacterKey);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoolSkillsChanged, FName, CharacterKey);

// D-221
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWornGearChanged, FName, CharacterKey);

/** One character's custom loadouts, pieces referenced by owned GUID. (D-111) */
USTRUCT()
struct WORLD_OF_REFRACTION_API FPoolCustomLoadouts
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FSavedLoadout> Loadouts;
};

/** B-091 (Q-091): a piece another member wears, taken out of a member's active loadout.
 *  OBSOLETE (B-321, D-117): members no longer share gear, so nothing clashes; delete after Crown's PIE pass. */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FPoolGearClash
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Pool|Armoury")
    FGuid GearID;

    UPROPERTY(BlueprintReadOnly, Category = "Pool|Armoury")
    FText ItemName;

    UPROPERTY(BlueprintReadOnly, Category = "Pool|Armoury")
    FText WearerName;

    UPROPERTY(BlueprintReadOnly, Category = "Pool|Armoury")
    FName LoserKey;

    UPROPERTY(BlueprintReadOnly, Category = "Pool|Armoury")
    FText LoserName;
};

/** UPoolSubsystem The persistent owned-item pool. */
UCLASS()
class WORLD_OF_REFRACTION_API UPoolSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    /** Bank a weapon instance. INERT this phase — no caller yet. */
    UFUNCTION(BlueprintCallable, Category = "Pool|Armoury")
    void AddWeaponToPool(const FWeaponInventoryEntry &Entry);
    const TArray<FWeaponInventoryEntry> &GetOwnedWeapons() const { return OwnedWeapons; }
    // Never change an entry's ID through the writable pointers below: the index would go stale (remove and add it instead).
    FWeaponInventoryEntry *FindWeaponInPool(const FGuid &PersistentID);
    const FWeaponInventoryEntry *FindWeaponInPool(const FGuid &PersistentID) const;

    /** Bank a ring instance. */
    UFUNCTION(BlueprintCallable, Category = "Pool|Armoury")
    void AddRingToPool(const FRingInventoryEntry &Entry);
    const TArray<FRingInventoryEntry> &GetOwnedRings() const { return OwnedRings; }
    FRingInventoryEntry *FindRingInPool(const FGuid &PersistentID);
    const FRingInventoryEntry *FindRingInPool(const FGuid &PersistentID) const;

    // D-164
    FGuid AddApparelToPool(const FApparelEntry &Entry, FName OwnerKey = NAME_None);
    const TArray<FApparelEntry> &GetOwnedApparel() const { return OwnedApparel; }
    const FApparelEntry *FindApparelInPool(const FGuid &PersistentID) const;
    // S-33i: writes an owned piece back (tier up, run-start reset); never adds one, AddApparelToPool rolls its bonus line
    bool UpdateApparel(const FApparelEntry &Entry);
    bool AttachToApparel(const FGuid &PersistentID, const FRuntimeAttachedItem &Attachment);

    bool IsEvolutionSocketedElsewhere(const FGuid &EvolutionID, const FGuid &ExceptApparelID) const;

    /** Bank an evolution instance (keyed by InstanceID, not PersistentID). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Armoury")
    void AddEvolutionToPool(const FEvolutionInventoryEntry &Entry);
    const TArray<FEvolutionInventoryEntry> &GetOwnedEvolutions() const { return OwnedEvolutions; }
    FEvolutionInventoryEntry *FindEvolutionInPool(const FGuid &InstanceID);
    const FEvolutionInventoryEntry *FindEvolutionInPool(const FGuid &InstanceID) const;

    // D-117, Q-312

    FPoolGearView GetOwnedGearOf(FName Owner) const;

    FString GetStoreString() const;

    /** Bank a learned-spell instance (keyed by InstanceID). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Knowledge")
    void AddSpellToPool(const FSpellInstance &Instance);
    const TArray<FSpellInstance> &GetOwnedSpells() const { return OwnedSpells; }
    FSpellInstance *FindSpellInPool(const FGuid &InstanceID);
    const FSpellInstance *FindSpellInPool(const FGuid &InstanceID) const;

    /** Bank a learned-ability instance (keyed by InstanceID). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Knowledge")
    void AddAbilityToPool(const FAbilityInstance &Instance);
    const TArray<FAbilityInstance> &GetOwnedAbilities() const { return OwnedAbilities; }
    FAbilityInstance *FindAbilityInPool(const FGuid &InstanceID);
    const FAbilityInstance *FindAbilityInPool(const FGuid &InstanceID) const;

    /** Add Count crystals at Id — routes to Crystals or Stones by IsGemType. INERT — no cap enforcement
     *  this phase (the run component owns caps; the pool is raw storage). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Items")
    void AddCrystalToPool(const FCrystalId &Id, int32 Count = 1);

    const TMap<FCrystalId, int32> &GetCrystals() const { return Crystals; }
    const TMap<FCrystalId, int32> &GetStones() const { return Stones; }

    /** KNOWLEDGE — spells (element/school/tier/quality) + abilities (weapon-type/tier/quality). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Query")
    FPoolKnowledgeView GetKnowledge(const FPoolFilter &Filter) const;

    /** ARMOURY — weapons (element-via-crystal/weapon-type/tier/quality) + rings + evolutions. */
    UFUNCTION(BlueprintCallable, Category = "Pool|Query")
    FPoolArmouryView GetArmoury(const FPoolFilter &Filter) const;

    /** ITEMS — crystal stacks (element-via-key/tier; NO quality), both pools, tagged bRefined. */
    UFUNCTION(BlueprintCallable, Category = "Pool|Query")
    TArray<FPoolItemStack> GetItems(const FPoolFilter &Filter) const;

    /** Cross-category — all three at once (element is the natural cross-axis). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Query")
    FPoolQueryResult QueryAll(const FPoolFilter &Filter) const;

    void PopulateFromInventoryAsset(UInventoryData *Asset, AActor *OwnerContext);

    void MarkPopulated() { bPopulated = true; }

    // Q-234d
    void ResetStore();

    // D-020, Q-091

    static FName GetCharacterKey(const UCharacterData *CharacterData);

    static FName GetCharacterKey(const FPartyMember &Member);

    static FName GetCharacterKey(const UCharacterDataComponent *Comp);

    bool BankStartingGear(FName CharacterKey, const TArray<FWeaponInventoryEntry> &Weapons,
                          const TArray<FRingInventoryEntry> &Rings, const TArray<FEvolutionInventoryEntry> &Evolutions);
    bool HasBankedGear(FName CharacterKey) const { return BankedCharacters.Contains(CharacterKey); }
    const TSet<FName> &GetBankedCharacters() const { return BankedCharacters; }

    void UpdateWeapon(const FWeaponInventoryEntry &Entry);
    void UpdateRing(const FRingInventoryEntry &Entry);
    void UpdateEvolution(const FEvolutionInventoryEntry &Entry);

    void RemoveGear(const FGuid &GearID);

    FName GetWearer(const FGuid &GearID) const;
    void SetWearer(const FGuid &GearID, FName CharacterKey);
    void ReleaseWearer(const FGuid &GearID);
    const TMap<FGuid, FName> &GetWearers() const { return Wearers; }

    // OBSOLETE (B-321, D-117): wearers and clashes guarded the shared armoury; owners replace them.
    void NoteClashes(FName LoserKey, const TArray<FPoolGearClash> &NewClashes);
    const TArray<FPoolGearClash> &GetClashes() const { return Clashes; }

    void RestoreSharedGear(const TMap<FGuid, FName> &InWearers, const TArray<FName> &InBanked);

    // D-117
    // obsolete).

    // D-117
    FName GetGearOwner(const FGuid &GearID) const;
    void SetGearOwner(const FGuid &GearID, FName CharacterKey);
    int32 AssignUnownedGear(FName Fallback);
    const TMap<FGuid, FName> &GetGearOwners() const { return GearOwners; }
    void RestoreGearOwners(const TMap<FGuid, FName> &InOwners) { GearOwners = InOwners; }

    // D-117, Q-323, D-116, D-115
    bool GiveGear(const FGuid &GearID, FName ToKey);

    // D-117, Q-321
    static FName GetChestKey();
    bool IsInChest(const FGuid &GearID) const { return GetGearOwner(GearID) == GetChestKey(); }

    // D-111

    void SetCustomLoadouts(FName CharacterKey, const TArray<FSavedLoadout> &Loadouts);
    const TArray<FSavedLoadout> *GetCustomLoadouts(FName CharacterKey) const;
    const TMap<FName, FPoolCustomLoadouts> &GetAllCustomLoadouts() const { return CustomLoadouts; }

    UPROPERTY(BlueprintAssignable, Category = "Pool|Armoury")
    FOnPoolGearChanged OnPoolGearChanged;

    // D-221

    const FWornGear *GetWornGear(FName CharacterKey) const { return WornGear.Find(CharacterKey); }

    void SetWornGear(FName CharacterKey, const FWornGear &Worn);

    // D-218
    bool SetWheelPick(FName CharacterKey, const FWheelPick &Pick);

    const TMap<FName, FWornGear> &GetAllWornGear() const { return WornGear; }

    void RestoreWornGear(const TMap<FName, FWornGear> &Restored) { WornGear = Restored; }

    UPROPERTY(BlueprintAssignable, Category = "Pool|Armoury")
    FOnWornGearChanged OnWornGearChanged;

    // D-097, D-117, Q-322
    // OBSOLETE (D-250): nothing is sent there any more, and no save that loads has anything in it but what Store put there (Q-250: older saves are wiped).

    const FPoolPouch &GetPouch(FName CharacterKey) const;
    const TMap<FName, FPoolPouch> &GetPouches() const { return Pouches; }
    const TMap<FCrystalId, int32> &GetCarriedItems(FName CharacterKey) const { return GetPouch(CharacterKey).Stacks; }
    int32 GetCarriedCount(FName CharacterKey, const FCrystalId &Id) const;
    int32 GetItemSlotCount(FName CharacterKey) const { return GetPouch(CharacterKey).SlotCount; }
    // D-250
    int32 GetUsedItemSlots(FName CharacterKey) const { return GetPouch(CharacterKey).FightItems.Num(); }

    // D-250
    const TArray<FCrystalId> &GetFightItems(FName CharacterKey) const { return GetPouch(CharacterKey).FightItems; }
    bool IsFightItem(FName CharacterKey, const FCrystalId &Id) const;

    // D-097
    static bool CanBeFightItem(const FCrystalId &Id);

    bool SetFightItem(FName CharacterKey, const FCrystalId &Id, bool bPicked);

    // D-097, Q-239
    bool AddItemSlot(FName CharacterKey);

    // D-250
    int32 GetCarryRoom(FName CharacterKey, const FCrystalId &Id) const;

    // D-250
    int32 CarryOrStore(FName CharacterKey, const FCrystalId &Id, int32 Count);

    int32 TakeCarried(FName CharacterKey, const FCrystalId &Id, int32 Count);

    int32 GetStoredCount(const FCrystalId &Id) const;

    bool MoveToStorage(FName CharacterKey, const FCrystalId &Id, int32 Count);

    // D-250, D-097
    int32 ReleasePouch(FName CharacterKey, FName HeirKey);

    bool MoveToCarried(FName CharacterKey, const FCrystalId &Id, int32 Count);

    bool BankStartingItems(FName CharacterKey, const TMap<FCrystalId, int32> &Items);
    bool HasBankedItems(FName CharacterKey) const { return BankedItemCharacters.Contains(CharacterKey); }
    const TSet<FName> &GetBankedItemCharacters() const { return BankedItemCharacters; }

    void RestorePouches(const TMap<FName, FPoolPouch> &InPouches, const TArray<FName> &InBanked);

    // D-117, D-250
    bool GiveCarried(FName FromKey, FName ToKey, const FCrystalId &Id, int32 Count);

    FString GetItemSlotsString() const;

    UPROPERTY(BlueprintAssignable, Category = "Pool|Items")
    FOnPoolItemsChanged OnPoolItemsChanged;

    // D-111, Q-316, Q-316b

    bool BankSkills(FName CharacterKey, const TArray<FSpellInstance> &Spells, const TArray<FAbilityInstance> &Abilities);
    bool HasBankedSkills(FName CharacterKey) const { return CharacterSkills.Contains(CharacterKey); }
    const FPoolSkills *FindSkills(FName CharacterKey) const { return CharacterSkills.Find(CharacterKey); }
    void SetSkills(FName CharacterKey, const TArray<FSpellInstance> &Spells, const TArray<FAbilityInstance> &Abilities);
    bool KnowsSpell(FName CharacterKey, const USpellData *Spell) const;
    bool KnowsAbility(FName CharacterKey, const UAbilityData *Ability) const;
    // D-111
    bool MoveSpell(FName FromKey, FName ToKey, const USpellData *Spell);
    bool MoveAbility(FName FromKey, FName ToKey, const UAbilityData *Ability);
    // D-152, Q-361c
    int32 HandOverSkills(FName FromKey, FName ToKey, const TArray<const UObject *> &RunOnly = {});
    /** S-83b (D-152, Q-361c): at the run's end, before the hub lists are put back (Q-523), the skills a run member learned or found
     *  in the run (not in its hub list, not RunOnly, new to the host) join the host's hub list by the host's own rule (ER-65h, Q-525):
     *  slotted only, none on a quit, 3 tiers off out of wipes. Returns how many. Lives beside SettleRunSkills (PoolRunLayer.cpp). */
    int32 HandOverRunLearnedSkills(FName FromKey, FName ToKey, const TArray<const UObject *> &RunOnly, EPoolRunEnding Ending);
    // D-154
    bool LearnSkillCopy(FName ToKey, const UObject *Skill);
    const TMap<FName, FPoolSkills> &GetCharacterSkills() const { return CharacterSkills; }
    void RestoreCharacterSkills(const TMap<FName, FPoolSkills> &Skills);
    FString GetCharacterSkillsString() const;

    // D-224
    bool BeginRunSkills(FName CharacterKey, const TArray<const UObject *> &Keep, const TArray<const UObject *> &Starting);
    const TMap<FName, FPoolSkills> &GetRunStartSkills() const { return RunStartSkills; }
    void RestoreRunStartSkills(const TMap<FName, FPoolSkills> &Saved) { RunStartSkills = Saved; }
    int32 PutBackRunStartSkills();
    /** S-92 (Q-S83): one character's hub list back now, so the run's settle never adds its slotted run skills (a run-only recruit's kit) to it. */
    bool PutBackRunStartSkillsFor(FName CharacterKey);
    static bool LearnSkillInto(FPoolSkills &To, const UObject *Skill);

    UPROPERTY(BlueprintAssignable, Category = "Pool|Skills")
    FOnPoolSkillsChanged OnPoolSkillsChanged;

    // Q-626c, D-279

    bool GiveInfusionLook(const UInfusionLookData *Look);
    bool OwnsInfusionLook(const UInfusionLookData *Look) const;
    TArray<const UInfusionLookData *> GetOwnedInfusionLooks(EInfusionLookKind Place, FName LookKey) const;
    bool PickInfusionLook(FName CharacterKey, EInfusionLookKind Place, FName LookKey, const UInfusionLookData *Look);
    const UInfusionLookData *GetPickedInfusionLook(FName CharacterKey, EInfusionLookKind Place, FName LookKey) const;

    const TArray<FSoftObjectPath> &GetOwnedInfusionLookPaths() const { return OwnedInfusionLooks; }
    const TMap<FName, FPoolLookPicks> &GetAllInfusionLookPicks() const { return InfusionLookPicks; }
    void RestoreInfusionLooks(const TArray<FSoftObjectPath> &Owned, const TMap<FName, FPoolLookPicks> &Picks);

    /** A look was given or picked (CharacterKey None for a give). */
    UPROPERTY(BlueprintAssignable, Category = "Pool|Infusion Looks")
    FOnInfusionLooksChanged OnInfusionLooksChanged;

    // D-111, D-097, Q-314

    void BeginRunLayer();
    void DiscardRunLayer();
    int32 RestoreRunLayer(const TMap<FGuid, FPoolRunMark> &SavedMarks);
    bool IsRunLayerActive() const { return bRunLayerActive; }

    // D-111
    bool TakeOnRun(const FGuid &GearID);

    // D-137, D-110, D-122
    int32 TakeHomeGearOnRun(const TSet<FName> &WearerKeys);

    bool MarkRunOnly(const FGuid &GearID);
    /** S-19: a run-only piece that was bought (portal shop, a shop in the run): it goes at any run end, even worn. */
    bool MarkRunBought(const FGuid &GearID);
    bool IsRunOnly(const FGuid &GearID) const;
    bool IsOnRun(const FGuid &GearID) const;
    // Q-347
    bool IsInRunView(const FGuid &GearID) const { return !bRunLayerActive || RunMarks.Contains(GearID); }
    const TMap<FGuid, FPoolRunMark> &GetRunMarks() const { return RunMarks; }

    // D-189, D-219
    FPoolRunEndResult EndRunLayer(bool bKeepUpgrades = true, bool bKeepRunSockets = false,
                                  const TSet<FGuid> &KeepAsHubGear = TSet<FGuid>());

    // D-221
    bool IsHubGear(const FGuid &GearID) const { return HubGear.Contains(GearID); }
    const TSet<FGuid> &GetHubGear() const { return HubGear; }
    void RestoreHubGear(const TSet<FGuid> &Saved) { HubGear = Saved; }

    // Q-655

    void LinkGearSet(const FGuid &MainHand, const FGuid &OffHand);
    bool BreakGearSet(const FGuid &EitherHand);
    FGuid GetSetPartner(const FGuid &EitherHand) const;
    bool IsSetMainHand(const FGuid &GearID) const { return GearSets.Contains(GearID); }
    void RecordLeftSets(const FCombatLoadout &Before, const FCombatLoadout &After);
    const TMap<FGuid, FGuid> &GetGearSets() const { return GearSets; }
    void RestoreGearSets(const TMap<FGuid, FGuid> &Saved) { GearSets = Saved; }

    // D-285

    void BondEvolution(const FGuid &InstanceID);
    bool ReleaseEvolutionBond(const FGuid &InstanceID) { return BondedEvolutions.Remove(InstanceID) > 0; }
    bool IsEvolutionBonded(const FGuid &InstanceID) const { return InstanceID.IsValid() && BondedEvolutions.Contains(InstanceID); }
    void ClearEvolutionBonds();
    const TSet<FGuid> &GetBondedEvolutions() const { return BondedEvolutions; }
    void RestoreEvolutionBonds(const TSet<FGuid> &Saved) { BondedEvolutions = Saved; }

    // D-221

    const FClassDefaultKitIDs &MintClassDefaultKit(FName CharacterKey, const FClassDefaultLoadout &Kit);
    void ResetClassDefaultKit(FName CharacterKey, const FClassDefaultLoadout &Kit);
    /** Q-S33 point 10: at the run's end, the run's kit pieces give their socketed gem or stone back to the owner, so a member's own gem is home between runs. */
    int32 FreeClassDefaultKitSockets(const TSet<FGuid> &RunPieces);
    TArray<FGuid> WearClassDefaultKit(FName CharacterKey, const FClassDefaultLoadout &Kit);
    // D-223
    TArray<FGuid> WearStartingGear(FName CharacterKey, const FClassDefaultLoadout &Gear, UEvolutionItemData *Evolution, FWornGear Worn);
    bool SeedStartingGear(FName CharacterKey, const class UInventoryData *Start, FWornGear Innate);
    const FClassDefaultKitIDs *GetClassDefaultKit(FName CharacterKey) const { return ClassDefaultKits.Find(CharacterKey); }
    bool IsClassDefault(const FGuid &GearID) const;
    const TMap<FName, FClassDefaultKitIDs> &GetAllClassDefaultKits() const { return ClassDefaultKits; }
    void RestoreClassDefaultKits(const TMap<FName, FClassDefaultKitIDs> &Saved) { ClassDefaultKits = Saved; }
    FString GetClassDefaultKitsString() const;

    // D-219
    void SnapshotRunStartGear(const TSet<FName> &CharacterKeys);
    const TMap<FName, FWornGear> &GetRunStartWornGear() const { return RunStartWornGear; }
    void RestoreRunStartWornGear(const TMap<FName, FWornGear> &Saved) { RunStartWornGear = Saved; }
    const TSet<FName> &GetRunInnatePicks() const { return RunInnatePicks; }
    void RestoreRunInnatePicks(const TSet<FName> &Saved) { RunInnatePicks = Saved; }

    // D-250, D-219
    void CloseRun(EPoolRunEnding Ending);

    // D-219
    int32 ApplyLostRunTierDrop(FName CharacterKey);

    // D-224, D-219
    int32 SettleRunSkills(EPoolRunEnding Ending);

    /** S-25: after the run layer drops its run-only and bought pieces (Dropped), a worn place still naming one gets back
     *  the piece worn there at the run's start (RunStart) if it was not dropped and nobody else wears it, else it is emptied.
     *  Returns the number of places changed. */
    int32 PutBackDroppedWornPieces(const TMap<FName, FWornGear> &RunStart, const TSet<FGuid> &Dropped);

    // Q-439, D-176, D-097
    const TMap<FCrystalId, int32> &GetRunStartItems() const { return RunStartItems; }
    void RestoreRunStartItems(const TMap<FCrystalId, int32> &Saved) { RunStartItems = Saved; }
    int32 TakeRunFoundItems();

    /** D-297.1, D-297.2: at run start a member's pouch keeps only the picked kinds (each up to StartKitRules::GetStartItemCap plus the
     *  Void Market's extra supply) and the rest waits in home storage; EndRunLayer puts it back in that pouch. A run-only member
     *  fighting from another's pouch holds nothing (that pouch's owner does). */
    void HoldHomeItems(FName CharacterKey, TConstArrayView<FCrystalId> Picks);
    int32 ReturnHomeHold();
    const TMap<FName, TMap<FCrystalId, int32>> &GetRunHomeHold() const { return RunHomeHold; }
    void RestoreRunHomeHold(const TMap<FName, TMap<FCrystalId, int32>> &Saved) { RunHomeHold = Saved; }
    // S-73 (Q-S73): what HoldHomeItems took from home storage for each pouch; the run's end puts what is left of it back in storage
    const TMap<FName, TMap<FCrystalId, int32>> &GetRunStoragePull() const { return RunStoragePull; }
    void RestoreRunStoragePull(const TMap<FName, TMap<FCrystalId, int32>> &Saved) { RunStoragePull = Saved; }
    /** S-73: home storage less what the run holds there for the pouches (RunHomeHold): what storage lists show during a run. */
    TMap<FCrystalId, int32> GetFreeStoredCrystals() const;
    /** S-77: the same for stones and potions (held pouch potions wait in the Stones map). */
    TMap<FCrystalId, int32> GetFreeStoredStones() const;
    int32 GetRunHeldCount(const FCrystalId &Id) const;

    /** OBSOLETE (D-297): starting items come from the inventory (HoldHomeItems); nothing gives run supply now. Q-S6d: gives a run-only supply of an item kind and picks it as a fight item; EndRunLayer takes back what is left. */
    void GiveRunSupply(FName CharacterKey, const FCrystalId &Id, int32 Count);
    /** A carried item was used (a fight, a socket): the supply of that kind is used first. */
    // shortcut: anything taken through a character's crystal inventory counts as use (a mid-run sale too); track the reason if that matters.
    void UseRunSupply(const FCrystalId &Id, int32 Count);
    int32 TakeBackRunSupply();
    const TMap<FCrystalId, int32> &GetRunSupplyItems() const { return RunSupplyItems; }
    void RestoreRunSupplyItems(const TMap<FCrystalId, int32> &Saved) { RunSupplyItems = Saved; }
    // D-097, Q-238b
    // OBSOLETE (D-250): a kept run's finds stay carried, so CloseRun no longer calls this.
    int32 StoreRunFoundItems();

    static FName GetDefinitionKey(const UObject *Definition);
    bool FindRememberedTier(const UObject *Definition, EItemTier &OutTier) const;
    bool ApplyUpgradeMemory(FWeaponInventoryEntry &Entry) const;
    bool ApplyUpgradeMemory(FRingInventoryEntry &Entry) const;
    bool ApplyUpgradeMemory(FEvolutionInventoryEntry &Entry) const;
    const TMap<FName, EItemTier> &GetUpgradeMemory() const { return UpgradeMemory; }
    void RestoreUpgradeMemory(const TMap<FName, EItemTier> &InMemory) { UpgradeMemory = InMemory; }

    FString GetRunLayerString() const;

    /** Dump the whole pool to log + screen: per-category counts, crystal stacks, and the
     *  wallet. Inspect without PIE-triggering a draw (per the debug-tools rule). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Debug")
    void PrintPoolState() const;

    /** Formatted multi-section snapshot of the pool for inspection. */
    UFUNCTION(BlueprintCallable, Category = "Pool|Debug")
    FString GetPoolString() const;

private:
    // ==================== SESSION STATE ==================== One-time populate guard.
    UPROPERTY(Transient)
    bool bPopulated = false;

    // D-059

    // ARMOURY
    UPROPERTY()
    TArray<FWeaponInventoryEntry> OwnedWeapons;

    UPROPERTY()
    TArray<FRingInventoryEntry> OwnedRings;

    UPROPERTY()
    TArray<FEvolutionInventoryEntry> OwnedEvolutions;

    /** Owned apparel (a handful at most: found by a scan, no GUID index). */
    UPROPERTY()
    TArray<FApparelEntry> OwnedApparel;

    mutable TMap<FGuid, int32> WeaponIndex;
    mutable TMap<FGuid, int32> AdapterIndex;
    mutable TMap<FGuid, int32> EvolutionIndex;
    mutable bool bGearIndexDirty = true;

    void MarkGearIndexDirty() { bGearIndexDirty = true; }
    void RebuildGearIndex() const;
    template <class TEntry, class FIdOf>
    int32 FindIndexed(const TArray<TEntry> &Entries, const TMap<FGuid, int32> &Index, const FGuid &ID, FIdOf IdOf) const;

    // KNOWLEDGE
    UPROPERTY()
    TArray<FSpellInstance> OwnedSpells;

    UPROPERTY()
    TArray<FAbilityInstance> OwnedAbilities;

    // ITEMS — counted stacks keyed by (Type, Tier); fungible, no per-instance identity.
    UPROPERTY()
    TMap<FCrystalId, int32> Crystals;

    UPROPERTY()
    TMap<FCrystalId, int32> Stones;

    // ==================== WALLET (currency value-block) ====================
    // Mirrors UCurrencyComponent's VALUES (not the component — can't hold a UActorComponent
    // in a GI subsystem). All POD, so no asset-ref/soft-pointer caveat. Separate from the 3
    // browse categories.
    //
    // Gold is RUN-VOLATILE (never banked) — the run component tags it Replicated-only, NOT
    // SaveGame; mirrored faithfully here (NO SaveGame tag), so it will not persist into the
    // pool.
    // OBSOLETE (B-348): PoolGold .. PoolEssence are dead scaffolding: nothing writes them and nothing saves them
    // (the wallet is banked from the player's UCurrencyComponent by FSavedWallet, D-059). Delete with B-317.
    UPROPERTY()
    int32 PoolGold = 0;

    UPROPERTY()
    int32 PoolPrisms = 0;

    UPROPERTY()
    int32 PoolDiamond = 0;

    UPROPERTY()
    int32 PoolGearEssence = 0;

    UPROPERTY()
    int32 PoolSkillEssence = 0;

    // 14 typed-essence balances.
    UPROPERTY()
    FCurrencyArray PoolEssence;

    // D-059

    /** Gear PersistentID / evolution InstanceID -> the character key wearing it. */
    UPROPERTY()
    TMap<FGuid, FName> Wearers;

    /** Characters whose starting gear is already in the pool. */
    UPROPERTY()
    TSet<FName> BankedCharacters;

    /** Gear PersistentID / evolution InstanceID -> the owning character key. */
    UPROPERTY()
    TMap<FGuid, FName> GearOwners;

    /** Character key -> its custom loadouts. */
    UPROPERTY()
    TMap<FName, FPoolCustomLoadouts> CustomLoadouts;

    /** Character key -> what it wears now. (D-221) */
    UPROPERTY()
    TMap<FName, FWornGear> WornGear;

    /** Character key -> its learned skills (present once banked, even when empty). */
    UPROPERTY()
    TMap<FName, FPoolSkills> CharacterSkills;

    /** The owned infusion looks. */
    UPROPERTY()
    TArray<FSoftObjectPath> OwnedInfusionLooks;

    /** Character key -> its picked looks. */
    UPROPERTY()
    TMap<FName, FPoolLookPicks> InfusionLookPicks;

    /** The latest pieces taken out of a member's loadout because another member wears them. */
    UPROPERTY(Transient)
    TArray<FPoolGearClash> Clashes;

    // D-059

    /** Each character's pouch, by character key. */
    UPROPERTY()
    TMap<FName, FPoolPouch> Pouches;

    /** Characters whose starting items are already carried or stored. */
    UPROPERTY()
    TSet<FName> BankedItemCharacters;

    FPoolPouch &FindOrAddPouch(FName CharacterKey);

    // D-250
    void AddCarried(FName CharacterKey, const FCrystalId &Id, int32 Count);

    // D-250
    int32 RemoveCarried(FName CharacterKey, const FCrystalId &Id, int32 Count);

    bool bRunLayerActive = false;

    /** Gear ID -> its run mark, while a run is open. */
    UPROPERTY()
    TMap<FGuid, FPoolRunMark> RunMarks;

    TMap<FCrystalId, int32> RunStartItems;

    /** GearIDs of hub gear (IsHubGear). */
    UPROPERTY()
    TSet<FGuid> HubGear;

    /** Main hand -> off hand of each set kept in the inventory (LinkGearSet). Saved (FSavedPool::GearSets). */
    UPROPERTY()
    TMap<FGuid, FGuid> GearSets;

    /** The evolutions bonded to the character whose primary place holds them. Saved (FSavedPool::BondedEvolutions). (D-285) */
    UPROPERTY()
    TSet<FGuid> BondedEvolutions;

    /** Character key -> its minted class default kit (MintClassDefaultKit). Saved (FSavedPool::ClassDefaultKits). */
    UPROPERTY()
    TMap<FName, FClassDefaultKitIDs> ClassDefaultKits;

    /** Character key -> its worn-gear record as the run began (SnapshotRunStartGear). */
    UPROPERTY()
    TMap<FName, FWornGear> RunStartWornGear;

    /** Character keys whose innate places hold the Gate's spells this run; their own come back when it ends (D-288). */
    TSet<FName> RunInnatePicks;

    /** Item kind -> how many the run gave as supply (Q-S6d), for the whole party. */
    TMap<FCrystalId, int32> RunSupplyItems;

    /** Pouch key -> the item kinds and counts waiting in home storage this run (D-297.2).
     *  TODO: per-run state on a game-instance subsystem (D-064); moves with the rest of the run layer in the co-op plumbing. */
    TMap<FName, TMap<FCrystalId, int32>> RunHomeHold;

    /** Pouch key -> the item kinds and counts HoldHomeItems moved from home storage into it this run (S-73). Same TODO as RunHomeHold. */
    TMap<FName, TMap<FCrystalId, int32>> RunStoragePull;

    /** Character key -> its hub skill list while a run uses its run list (BeginRunSkills). */
    UPROPERTY()
    TMap<FName, FPoolSkills> RunStartSkills;

    TMap<FCrystalId, int32> CountHeldItems() const;

    /** Gear definition key (GetDefinitionKey) -> the highest tier a run-only copy of it reached (D-097). */
    UPROPERTY()
    TMap<FName, EItemTier> UpgradeMemory;

    bool RememberTier(const UObject *Definition, EItemTier Tier);
    bool RememberRunOnlyTier(const FGuid &GearID);
    // Q-314c
    void NoteRunGearRemoved(const FGuid &GearID);

    int32 TakeStored(const FCrystalId &Id, int32 Count);
};
