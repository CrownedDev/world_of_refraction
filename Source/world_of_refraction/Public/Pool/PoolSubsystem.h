// PoolSubsystem.h
// The persistent owned-item POOL — the account/meta layer that survives level
// transitions (hub <-> combat) WITHIN a session. A GameInstanceSubsystem (the same
// pattern as UEconomyService / UDamageCalculator): auto-registered, GI-lifetime, no
// manual wiring.
//
// PHASE 1c — ALL OWNED TYPES + INERT. The subsystem now holds every owned type, grouped
// into the three browse categories the structured-pool design defines:
//   - ARMOURY:   OwnedWeapons, OwnedRings, OwnedEvolutions
//   - KNOWLEDGE: OwnedSpells, OwnedAbilities
//   - ITEMS:     Crystals + Stones (counted stacks; mirrors the run 2-pool split)
//   - WALLET:    the currency value-block (separate from the 3 browse categories)
// Each gear/skill store reuses the SAME struct the run components use, so pool <-> run
// is a structural copy, not a translation. The Crystal/Augment 2-bucket BROWSE split is
// a later (1c-iii) view-layer concern — storage here mirrors UCrystalInventoryComponent's
// two pools verbatim.
//
// STILL INERT. The subsystem is registered, but NOTHING draws from or writes to it: the
// run components (UInventoryComponent / UCrystalInventoryComponent / UCurrencyComponent /
// UEvolutionInventoryComponent) are UNCHANGED and still own all live state. Pure additive
// foundation.
//
// Saved by explicit structs (FSavedPool, D-059; B-348 removed the SaveGame tags). In-session GI persistence
// works as-is because every UObject ref is a DATA ASSET (always-loaded); cross-session
// disk save will need soft-reference handling for those raw pointers (flagged for that
// phase). Currency is POD — it has no such caveat.
//
// See Resources_Design.md (Pool-arc plan) + Architecture/TierOnInstance.md.

#pragma once

#include "CoreMinimal.h"
#include "Loadout/Entries/FApparelEntry.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Loadout/Entries/FSpellCollection.h"   // FSpellInstance
#include "Loadout/Entries/FAbilityCollection.h" // FAbilityInstance
#include "Equipment/Crystals/FEvolutionInventoryEntry.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Currency/CurrencyTypes.h"             // ECurrencyType / EEssenceType / FCurrencyArray
#include "Loadout/FSavedLoadout.h"
#include "Loadout/ClassDefaultLoadoutData.h"     // FClassDefaultKitIDs (B-511)
#include "Loadout/WornGear.h"
#include "Pool/PoolQueryTypes.h"                // FPoolFilter + the per-category result views
#include "Inventory/InventoryConstants.h"       // ITEM_SLOTS_START
#include "Infusion/InfusionLook.h"              // EInfusionLookKind (B-638)
#include "PoolSubsystem.generated.h"

class UInventoryData;
struct FCombatLoadout;
class UInfusionLookData;
class UCharacterData;
class UCharacterDataComponent;
struct FPartyMember;
class AActor;

/** B-091: a piece of shared gear changed in the pool (added, updated or removed). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoolGearChanged, FGuid, GearID);

/** B-312 (D-117, Q-312): one owner's gear as views into the pool store: one instance per item, no copy. The pointers
 *  are valid until the pool's armoury next changes (an add or a removal): read them now, don't keep them. */
struct FPoolGearView
{
    TArray<const FWeaponInventoryEntry *> Weapons;
    TArray<const FRingInventoryEntry *> Adapters;
    TArray<const FEvolutionInventoryEntry *> Evolutions;

    int32 Num() const { return Weapons.Num() + Adapters.Num() + Evolutions.Num(); }
};

/** B-322 (D-117, Q-322), D-250: everything one character carries (crystal and stone stacks, no limit) and its
 *  fight-item pick: up to SlotCount of the carried kinds that have a use, ITEM_SLOTS_START slots to begin with. */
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

    /** D-250: the carried kinds this character takes into fights, in pick order, at most SlotCount. Saved since
     *  v45 (FSavedPouch::FightItemStacks, Q-250). */
    UPROPERTY()
    TArray<FCrystalId> FightItems;
};

/** B-314 (D-111, D-097, Q-314): where one piece of gear stands in the run layer, by its ID. Kept in the store beside
 *  the entry (as owners are until B-315), not on the entry struct, so a member's copy pushed back to the store can't
 *  wipe it. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FPoolRunMark
{
    GENERATED_BODY()

    /** Found or bought in this run: dropped at run end, its tier remembered for its definition. */
    UPROPERTY()
    bool bRunOnly = false;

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

/** B-314: what a run's end did to the store. */
struct FPoolRunEndResult
{
    /** Home pieces put back to their home state (only those the run changed). */
    int32 Restored = 0;
    /** Run-only pieces taken out of the store. */
    int32 Dropped = 0;
    /** Definitions whose remembered tier was written. */
    int32 Remembered = 0;
    /** B-509: run-only pieces kept as hub gear (worn at an extract or a boss win). */
    int32 KeptAsHubGear = 0;
};

namespace GearTierLoss
{
    constexpr int32 RANKS_LOST_ON_LOST_RUN = 3; // D-219: S to C; tuned in play (Crown: two, "maybe even 3")
}

/** B-508 (D-219, D-221 stage 1b): how a run ended, for UPoolSubsystem::CloseRun. */
enum class EPoolRunEnding : uint8
{
    Kept, // an extract or a boss win
    Lost, // out of wipes
    Quit, // a quit, or the game closed mid-run (settled at the next start)
};

/** B-203: a pouch or the storage changed. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPoolItemsChanged);

namespace PoolConstants
{
    /** B-311 (D-111): custom loadouts kept per character. */
    constexpr int32 MAX_CUSTOM_LOADOUTS = 5;
}

/** B-316b (Q-316, Q-316b): one character's learned skills, its own and kept (they used to come from its asset at
 *  every spawn). One instance per skill: a give moves it. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FPoolSkills
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FSpellInstance> Spells;

    UPROPERTY()
    TArray<FAbilityInstance> Abilities;
};

/** B-626c: one character's picked infusion looks, look key (an element, or Ice) -> the look. D-279 (B-638): one map
 *  per place. */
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

    /** Kind's map (Weapon, Ring, Aura); null for None. */
    TMap<FName, FSoftObjectPath> *ForPlace(EInfusionLookKind Kind);
    const TMap<FName, FSoftObjectPath> *ForPlace(EInfusionLookKind Kind) const;
    bool IsEmpty() const { return Weapon.IsEmpty() && Hand.IsEmpty() && Body.IsEmpty(); }
};

/** B-626c: an infusion look was given (CharacterKey None) or picked. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInfusionLooksChanged, FName, CharacterKey);

/** B-316b: a character's skills changed in the store (a give, a learn). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPoolSkillsChanged, FName, CharacterKey);

/** D-221 (B-505): a character's worn-gear record changed (its gear or its wheel pick). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWornGearChanged, FName, CharacterKey);

/** B-311 (D-111): one character's custom loadouts, pieces referenced by owned GUID. */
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

/**
 * UPoolSubsystem
 * The persistent owned-item pool. Holds all owned types in one flat subsystem (flatter than
 * the run, which spreads them across UInventoryComponent / UCrystalInventoryComponent /
 * UEvolutionInventoryComponent). API is present but UNCALLED this phase — it defines the
 * shape the draw/return repoint (later phase) will wire into.
 */
UCLASS()
class WORLD_OF_REFRACTION_API UPoolSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // ==================== ARMOURY — weapons / rings / evolutions ====================

    /** Bank a weapon instance. INERT this phase — no caller yet. */
    UFUNCTION(BlueprintCallable, Category = "Pool|Armoury")
    void AddWeaponToPool(const FWeaponInventoryEntry &Entry);
    const TArray<FWeaponInventoryEntry> &GetOwnedWeapons() const { return OwnedWeapons; }
    /** By ID through the GUID index (B-312); an unset ID finds nothing. Never change an entry's ID through the
     *  writable pointers below: the index would go stale (remove and add it instead). */
    FWeaponInventoryEntry *FindWeaponInPool(const FGuid &PersistentID);
    const FWeaponInventoryEntry *FindWeaponInPool(const FGuid &PersistentID) const;

    /** Bank a ring instance. */
    UFUNCTION(BlueprintCallable, Category = "Pool|Armoury")
    void AddRingToPool(const FRingInventoryEntry &Entry);
    const TArray<FRingInventoryEntry> &GetOwnedRings() const { return OwnedRings; }
    FRingInventoryEntry *FindRingInPool(const FGuid &PersistentID);
    const FRingInventoryEntry *FindRingInPool(const FGuid &PersistentID) const;

    /** B-380b (D-164): bank an apparel piece; an invalid PersistentID is minted here (the piece becomes owned).
     *  Returns its id. */
    FGuid AddApparelToPool(const FApparelEntry &Entry, FName OwnerKey = NAME_None);
    const TArray<FApparelEntry> &GetOwnedApparel() const { return OwnedApparel; }
    const FApparelEntry *FindApparelInPool(const FGuid &PersistentID) const;
    /** B-380c: sets an owned piece's socket (a refined crystal, an evolution, or empty to clear it; ApparelRules::CanSocket)
     *  and fires OnPoolGearChanged so every worn copy follows. False when not owned or the attachment does not fit.
     *  B-380d: the same attachment again changes nothing; the crystal it replaces goes back to storage; an evolution must
     *  be owned, be the piece owner's, and not sit in another gear socket. The store can't see a character's own
     *  evolution seat: the caller (the gear screen) checks the wearer's UInventoryComponent::IsEvolutionInUse first. */
    bool AttachToApparel(const FGuid &PersistentID, const FRuntimeAttachedItem &Attachment);

    /** B-380d: an owned weapon, adapter or another apparel piece (not ExceptApparelID) holds this evolution in its socket. */
    bool IsEvolutionSocketedElsewhere(const FGuid &EvolutionID, const FGuid &ExceptApparelID) const;

    /** Bank an evolution instance (keyed by InstanceID, not PersistentID). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Armoury")
    void AddEvolutionToPool(const FEvolutionInventoryEntry &Entry);
    const TArray<FEvolutionInventoryEntry> &GetOwnedEvolutions() const { return OwnedEvolutions; }
    FEvolutionInventoryEntry *FindEvolutionInPool(const FGuid &InstanceID);
    const FEvolutionInventoryEntry *FindEvolutionInPool(const FGuid &InstanceID) const;

    // ==================== THE STORE: VIEWS (B-312, D-117, Q-312) ====================
    // The pool is the one store of owned gear; a member's gear is a view over it by owner (GetGearOwner). Lookups by
    // ID go through a GUID index (rebuilt lazily after an add or a removal) instead of scanning the arrays.

    /** The gear Owner owns (a character key, or GetChestKey()), in the pool's order. */
    FPoolGearView GetOwnedGearOf(FName Owner) const;

    /** Debug: each owner and the gear it owns, one line each (wor.Pool.PrintStore). */
    FString GetStoreString() const;

    // ==================== KNOWLEDGE — spells / abilities ====================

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

    // ==================== ITEMS — crystals (counted stacks) ====================
    // Two pools mirroring the run component (gem-merge): Crystals (dual-purpose) + Stones (slot-only).
    // gem/stone is auto-dispatched by IsGemType; there is no item/refined axis anymore.

    /** Add Count crystals at Id — routes to Crystals or Stones by IsGemType. INERT — no cap enforcement
     *  this phase (the run component owns caps; the pool is raw storage). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Items")
    void AddCrystalToPool(const FCrystalId &Id, int32 Count = 1);

    const TMap<FCrystalId, int32> &GetCrystals() const { return Crystals; }
    const TMap<FCrystalId, int32> &GetStones() const { return Stones; }

    // ==================== CATEGORY GETTERS (filtered browse views) ====================
    // Apply only the axes valid for each category's member types (the rest exclude — see
    // PoolAccessors). Return by value (filtered COPIES) — pools are hundreds-sized; this is
    // the UI/draw read path. INERT: uncalled until the draw/UI phases.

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

    // ==================== POPULATE (authored → pool) ====================

    /** Seed the pool from an authored UInventoryData asset, mirroring the POPULATE half of
     *  UInventoryComponent::InitializeFromInventoryAsset but targeting the POOL (account-wide, flat
     *  — no per-character keying). Weapons/Rings reuse the SAME factory primitive the run uses
     *  (FWeaponInventoryEntry::CreateFromAuthoredWeapon + a freshly-minted PersistentID, the baked crystal +
     *  DefaultSpells copied in until stage 6, B-521); Spells/Abilities mint FSpellInstance/FAbilityInstance at learn-time semantics;
     *  Crystals route through AddCrystalToPool (gem/stone dispatch); Evolutions mint
     *  an FEvolutionInventoryEntry per authored item.
     *
     *  ONE-TIME per session: the pool is a GI subsystem, so this guards on bPopulated and is a no-op
     *  on every call after the first (calling per-pawn-BeginPlay would otherwise duplicate). The run
     *  seed path (InitializeFromCharacterData) is UNTOUCHED — this is purely additive content for the
     *  pool; nothing draws FROM the pool yet (Step 2). OwnerContext is the sourcing character actor
     *  (reserved for a future Luck-biased acquisition roll; authored banking is deterministic today). */
    void PopulateFromInventoryAsset(UInventoryData *Asset, AActor *OwnerContext);

    /** B-090: a pool restored from a save counts as populated, so the authored seed can't add a second copy. */
    void MarkPopulated() { bPopulated = true; }

    /** B-234d (Q-234d): empties the whole store (gear, skills, items, pouches, custom loadouts, owners and wearers, the
     *  run layer and the upgrade memory) and marks it unpopulated, so a save can be restored into it alone
     *  (USaveSubsystem::ReturnToOwnSave after a handed-over run). Only between levels: no member holds a drawn copy. */
    void ResetStore();

    // ==================== SHARED GEAR (B-091, D-020, Q-091) ====================
    // One armoury for the party. Each party member's inventory holds a copy of every piece
    // (UInventoryComponent::DrawSharedGear); a piece is worn by one member at a time, the one whose
    // active loadout holds it. A member that changes a piece pushes it here, and the others copy it.

    /** The key the pool knows a character by (its asset path). B-360b: when two party members are copies of one
     *  character, this is the first copy's key; a caller that has the member or its pawn uses the overloads below. */
    static FName GetCharacterKey(const UCharacterData *CharacterData);

    /** B-360b: a party member's key: its asset path, or <path>#<MemberId> for a later copy of a character already in the
     *  party (FPartyMember::bKeyedByMember), so each copy's gear and pouch are its own. */
    static FName GetCharacterKey(const FPartyMember &Member);

    /** B-360b: a pawn's key: its party member's (by the PartyMemberId stamped at battle spawn, else the first member
     *  with its CharacterData), or the asset path when it is no party member (an enemy, a guest). */
    static FName GetCharacterKey(const UCharacterDataComponent *Comp);

    /** Banks a character's starting gear the first time it draws; false when it was banked before. */
    bool BankStartingGear(FName CharacterKey, const TArray<FWeaponInventoryEntry> &Weapons,
                          const TArray<FRingInventoryEntry> &Rings, const TArray<FEvolutionInventoryEntry> &Evolutions);
    bool HasBankedGear(FName CharacterKey) const { return BankedCharacters.Contains(CharacterKey); }
    const TSet<FName> &GetBankedCharacters() const { return BankedCharacters; }

    /** Adds the piece, or replaces the one with its ID, and fires OnPoolGearChanged. */
    void UpdateWeapon(const FWeaponInventoryEntry &Entry);
    void UpdateRing(const FRingInventoryEntry &Entry);
    void UpdateEvolution(const FEvolutionInventoryEntry &Entry);

    /** Takes a sold or dismantled piece out of the pool (and off its wearer). */
    void RemoveGear(const FGuid &GearID);

    /** The character wearing the piece, or NAME_None. */
    FName GetWearer(const FGuid &GearID) const;
    void SetWearer(const FGuid &GearID, FName CharacterKey);
    void ReleaseWearer(const FGuid &GearID);
    const TMap<FGuid, FName> &GetWearers() const { return Wearers; }

    /** Replaces the clashes noted for LoserKey (the party panel lists them).
     *  OBSOLETE (B-321, D-117): wearers and clashes guarded the shared armoury; owners replace them. Delete after PIE. */
    void NoteClashes(FName LoserKey, const TArray<FPoolGearClash> &NewClashes);
    const TArray<FPoolGearClash> &GetClashes() const { return Clashes; }

    /** B-090 restore of who wears what and whose starting gear is banked. */
    void RestoreSharedGear(const TMap<FGuid, FName> &InWearers, const TArray<FName> &InBanked);

    // ==================== GEAR OWNERS (B-321, D-117) ====================
    // Each piece belongs to one character; a member draws only its own (the wearers above retire, flagged obsolete).

    /** The character who owns the piece, or NAME_None (a piece from before D-117 until AssignUnownedGear). */
    FName GetGearOwner(const FGuid &GearID) const;
    void SetGearOwner(const FGuid &GearID, FName CharacterKey);
    /** Gives every unowned piece an owner: whoever wears it, else Fallback (the party leader). Logs each; returns
     *  how many it gave. */
    int32 AssignUnownedGear(FName Fallback);
    const TMap<FGuid, FName> &GetGearOwners() const { return GearOwners; }
    void RestoreGearOwners(const TMap<FGuid, FName> &InOwners) { GearOwners = InOwners; }

    /** B-323 (D-117): the piece (a weapon or adapter in the pool; evolutions wait for Q-323) becomes ToKey's, and
     *  every member hears it (OnPoolGearChanged): the giver's copy drops out of its armoury and loadouts, the
     *  receiver's draws it. The rules (D-116 primary, D-115 duplicate) are checked by WoRGive (GearGive.h), not
     *  here. False when the piece isn't a weapon or adapter in the pool, ToKey is none, or it is already ToKey's. */
    bool GiveGear(const FGuid &GearID, FName ToKey);

    /** B-324 (D-117, Q-321): the shared home chest owns the gear put in it. It is an owner key no character can
     *  have (character keys are asset paths), distinct from an unowned piece (NAME_None): every member's draw
     *  leaves chest gear alone and AssignUnownedGear never hands it out. Put = GiveGear(ID, GetChestKey()); take =
     *  GiveGear(ID, member). */
    static FName GetChestKey();
    bool IsInChest(const FGuid &GearID) const { return GetGearOwner(GearID) == GetChestKey(); }

    // ==================== CUSTOM LOADOUTS (B-311, D-111) ====================
    // The player's own loadouts per character (lore loadouts come from the character asset and are not kept).

    /** Replaces the character's custom loadouts; keeps the first MAX_CUSTOM_LOADOUTS (warns past that). */
    void SetCustomLoadouts(FName CharacterKey, const TArray<FSavedLoadout> &Loadouts);
    /** The character's custom loadouts, or null when none are kept. */
    const TArray<FSavedLoadout> *GetCustomLoadouts(FName CharacterKey) const;
    const TMap<FName, FPoolCustomLoadouts> &GetAllCustomLoadouts() const { return CustomLoadouts; }

    UPROPERTY(BlueprintAssignable, Category = "Pool|Armoury")
    FOnPoolGearChanged OnPoolGearChanged;

    // ==================== WORN GEAR (D-221 stage 1, B-505) ====================
    // What each character wears now, by character key (GetCharacterKey; a benched character keeps its own). Every
    // map's draw builds the pawn's loadout from it; the template seeds it once (UInventoryComponent::DrawSharedGear).

    /** The character's record, or null before its first draw (a new game, a new recruit). */
    const FWornGear *GetWornGear(FName CharacterKey) const { return WornGear.Find(CharacterKey); }

    /** Replaces the record's gear; its wheel pick is kept (SetWheelPick writes that). Fires OnWornGearChanged and
     *  logs when anything changed. */
    void SetWornGear(FName CharacterKey, const FWornGear &Worn);

    /** D-218: the wheel pick. False (nothing kept) for a character with no record yet. */
    bool SetWheelPick(FName CharacterKey, const FWheelPick &Pick);

    const TMap<FName, FWornGear> &GetAllWornGear() const { return WornGear; }

    /** B-507: a save's records, wheel picks included (USaveSubsystem::RestorePool). */
    void RestoreWornGear(const TMap<FName, FWornGear> &Restored) { WornGear = Restored; }

    UPROPERTY(BlueprintAssignable, Category = "Pool|Armoury")
    FOnWornGearChanged OnWornGearChanged;

    // ==================== POUCHES AND STORAGE (B-203, B-322, D-097, D-117, Q-322, D-250) ====================
    // Each character carries its own pouch: every crystal and stone stack it has, with no limit (D-250). Its
    // fight items are a pick of those (any kind with a use, CanBeFightItem; up to its item slots; ITEM_STACK_MAX
    // of each in a fight).
    // The shared storage (the Crystals / Stones above) is OBSOLETE (D-250): nothing is sent there any more, and no
    // save that loads has anything in it but what Store put there (Q-250: older saves are wiped). It goes with
    // the chest in part 3. A member's UCrystalInventoryComponent reads its own pouch. Every call takes the character key (GetCharacterKey) of the pouch it means.

    /** The character's pouch (an empty default when it has none yet). */
    const FPoolPouch &GetPouch(FName CharacterKey) const;
    const TMap<FName, FPoolPouch> &GetPouches() const { return Pouches; }
    const TMap<FCrystalId, int32> &GetCarriedItems(FName CharacterKey) const { return GetPouch(CharacterKey).Stacks; }
    int32 GetCarriedCount(FName CharacterKey, const FCrystalId &Id) const;
    int32 GetItemSlotCount(FName CharacterKey) const { return GetPouch(CharacterKey).SlotCount; }
    /** D-250: the item slots in use, which is how many fight items are picked (not how many kinds are carried). */
    int32 GetUsedItemSlots(FName CharacterKey) const { return GetPouch(CharacterKey).FightItems.Num(); }

    // ---- The fight-item pick (D-250) ----
    const TArray<FCrystalId> &GetFightItems(FName CharacterKey) const { return GetPouch(CharacterKey).FightItems; }
    bool IsFightItem(FName CharacterKey, const FCrystalId &Id) const;

    /** Id has a use in a fight (ItemIdentity::GetItemEffectType is not None): every gem, the Healing Stone and
     *  every stat stone (D-097: crystals and stones are consumables). The Durability Stone is attach-only, so it
     *  is the one kind that can't be picked. A picked stack can still be socketed instead. */
    static bool CanBeFightItem(const FCrystalId &Id);

    /** Picks or unpicks Id as one of the character's fight items. False (nothing changed) when it is already so,
     *  or to pick: Id is not carried, has no use in a fight (CanBeFightItem), or every item slot is taken. A new carried stack is picked by
     *  itself while a slot is free, and a stack that runs out is unpicked. */
    bool SetFightItem(FName CharacterKey, const FCrystalId &Id, bool bPicked);

    /** B-239 (D-097, Q-239): one more item slot in the character's pouch (bought at the hub vendor, ItemSlotUpgrade).
     *  False (nothing changed) for no key or when the pouch already has InventoryConstants::ITEM_SLOTS_MAX. Saved
     *  with the pouch (FSavedPouch::SlotCount). */
    bool AddItemSlot(FName CharacterKey);

    /** How many more of Id the character can carry: no limit (D-250, UNLIMITED_CARRY_ROOM); 0 for no character
     *  or no item. */
    int32 GetCarryRoom(FName CharacterKey, const FCrystalId &Id) const;

    /** D-250: the character carries all of it. Only a call with no character (an enemy, a debug add) still goes
     *  to storage. Returns how many went to storage (0 for a character). */
    int32 CarryOrStore(FName CharacterKey, const FCrystalId &Id, int32 Count);

    /** Takes up to Count items from the character's pouch; returns how many. */
    int32 TakeCarried(FName CharacterKey, const FCrystalId &Id, int32 Count);

    /** Storage holds Id: the count waiting there. */
    int32 GetStoredCount(const FCrystalId &Id) const;

    /** Moves Count of the character's carried items to storage. False (nothing moved) when fewer are carried. */
    bool MoveToStorage(FName CharacterKey, const FCrystalId &Id, int32 Count);

    /** A character leaves for good (a run-only member at run end): everything it carries goes to HeirKey's pouch
     *  (D-250: nothing goes to storage; D-097: items are never thrown away) and its pouch is removed. Returns how
     *  many items moved. */
    int32 ReleasePouch(FName CharacterKey, FName HeirKey);

    /** Moves Count stored items into the character's pouch. False (nothing moved) when fewer are
     *  stored or they don't fit (no free slot, or the stack is full). */
    bool MoveToCarried(FName CharacterKey, const FCrystalId &Id, int32 Count);

    /** Banks a character's starting items into its own pouch the first time it draws (the rest
     *  stored); false when banked before. */
    bool BankStartingItems(FName CharacterKey, const TMap<FCrystalId, int32> &Items);
    bool HasBankedItems(FName CharacterKey) const { return BankedItemCharacters.Contains(CharacterKey); }
    const TSet<FName> &GetBankedItemCharacters() const { return BankedItemCharacters; }

    /** B-090 restore of every pouch (its fight-item pick with it, save v45) and whose items are banked. A pick the
     *  pouch can't back (not carried, a stone, past its slots) is dropped. */
    void RestorePouches(const TMap<FName, FPoolPouch> &InPouches, const TArray<FName> &InBanked);

    /** B-323 (D-117): moves Count of FromKey's carried Id into ToKey's pouch. False (nothing moved) when FromKey
     *  carries fewer. No pouch is ever full (D-250). */
    bool GiveCarried(FName FromKey, FName ToKey, const FCrystalId &Id, int32 Count);

    /** Debug: each character's pouch (fight items picked of its slots; each stack, numbered, and whether it is
     *  picked) and storage. wor.Inventory.PrintSlots; wor.Inventory.SetFightItem changes a pick. */
    FString GetItemSlotsString() const;

    UPROPERTY(BlueprintAssignable, Category = "Pool|Items")
    FOnPoolItemsChanged OnPoolItemsChanged;

    // ==================== EACH CHARACTER'S SKILLS (B-316b, D-111, Q-316, Q-316b) ====================
    // Learned spells and abilities belong to one character (its pool key, GetCharacterKey) and persist. A member
    // banks its asset's skills on its first draw; every later draw loads them from here, and a learn or a give
    // changes them here. PoolSkills.cpp. Debug: wor.Pool.PrintSkills.

    /** Banks a character's skills once (its first draw). False when already banked (the store wins). */
    bool BankSkills(FName CharacterKey, const TArray<FSpellInstance> &Spells, const TArray<FAbilityInstance> &Abilities);
    bool HasBankedSkills(FName CharacterKey) const { return CharacterSkills.Contains(CharacterKey); }
    /** The character's skills; null when never banked. */
    const FPoolSkills *FindSkills(FName CharacterKey) const { return CharacterSkills.Find(CharacterKey); }
    /** Replaces a banked character's skills (its component learned or forgot one); fires OnPoolSkillsChanged.
     *  No-op when the character was never banked. */
    void SetSkills(FName CharacterKey, const TArray<FSpellInstance> &Spells, const TArray<FAbilityInstance> &Abilities);
    bool KnowsSpell(FName CharacterKey, const USpellData *Spell) const;
    bool KnowsAbility(FName CharacterKey, const UAbilityData *Ability) const;
    /** Moves FromKey's instance of the skill to ToKey (one copy: the giver loses it, D-111); fires OnPoolSkillsChanged
     *  for both. False when FromKey doesn't know it, ToKey already does or has no room, or either was never banked. */
    bool MoveSpell(FName FromKey, FName ToKey, const USpellData *Spell);
    bool MoveAbility(FName FromKey, FName ToKey, const UAbilityData *Ability);
    /** B-361 (D-152, Q-361c): a leaving recruit's skills go to ToKey (the host's character): every instance FromKey
     *  knows moves; one ToKey already knows, or has no room for, stays one copy (the recruit's is dropped, logged).
     *  FromKey's ledger goes. Fires OnPoolSkillsChanged for both. Returns how many moved. */
    int32 HandOverSkills(FName FromKey, FName ToKey);
    /** B-361b (D-154): ToKey learns a fresh instance of Skill (a USpellData or UAbilityData; its tier from the asset):
     *  a teach is a learn, not a move, so no one loses theirs. Fires OnPoolSkillsChanged. False when ToKey was never
     *  banked, already knows it or has no room. */
    bool LearnSkillCopy(FName ToKey, const UObject *Skill);
    const TMap<FName, FPoolSkills> &GetCharacterSkills() const { return CharacterSkills; }
    /** Save restore: replaces every character's skills; fires OnPoolSkillsChanged for each, so a member already
     *  spawned reloads. */
    void RestoreCharacterSkills(const TMap<FName, FPoolSkills> &Skills);
    /** Debug: each character's skills, one line per character. */
    FString GetCharacterSkillsString() const;

    // B-523 (D-224 (2), stage S3): a run's skills. At a trial start a kit member's hub list is kept aside and its list
    // becomes the run's: the copies it keeps (innate spells: Q6) plus the kit's StartingSkills (Q9). Purchases, chests
    // and teaches in the run learn into it as before. At the run's end the hub list comes back (CloseRun).
    /** Keeps CharacterKey's hub list aside (once per run) and makes its list the run's: its own copies of Keep, then a
     *  fresh copy of each of Starting. False when the character was never banked. Fires OnPoolSkillsChanged. */
    bool BeginRunSkills(FName CharacterKey, const TArray<const UObject *> &Keep, const TArray<const UObject *> &Starting);
    /** The hub lists kept aside by BeginRunSkills, by character. Saved with the pool (FSavedPool::RunStartSkills). */
    const TMap<FName, FPoolSkills> &GetRunStartSkills() const { return RunStartSkills; }
    /** Save restore. */
    void RestoreRunStartSkills(const TMap<FName, FPoolSkills> &Saved) { RunStartSkills = Saved; }
    /** Puts every kept hub list back (fires OnPoolSkillsChanged for each) and clears them. Returns how many. */
    int32 PutBackRunStartSkills();
    /** A fresh copy of Skill (a USpellData or UAbilityData, its tier from the asset) into To; no broadcast. False when
     *  To already knows it or has no room. */
    static bool LearnSkillInto(FPoolSkills &To, const UObject *Skill);

    UPROPERTY(BlueprintAssignable, Category = "Pool|Skills")
    FOnPoolSkillsChanged OnPoolSkillsChanged;

    // ==================== INFUSION LOOKS (B-626c, Q-626c) ====================
    // Cosmetic looks (UInfusionLookData), items for now (Crown): the party owns them, each character picks one per place
    // (D-279: weapon, hand, body) per look key (an element, or Ice). No pick shows the default
    // (UImpactVisualDefaults::DefaultInfusionLooks). Kept in PoolInfusionLooks.cpp.

    /** Owns Look from now on. False when it's null or already owned. */
    bool GiveInfusionLook(const UInfusionLookData *Look);
    bool OwnsInfusionLook(const UInfusionLookData *Look) const;
    /** The owned looks of LookKey for Place (UInfusionLookData::CoversPlace), loaded, in the order given (a look whose
     *  asset is gone is skipped). */
    TArray<const UInfusionLookData *> GetOwnedInfusionLooks(EInfusionLookKind Place, FName LookKey) const;
    /** Character wears Look in Place for its key; null puts the default back. False (nothing changes) for a look not
     *  owned, of another key or for another place. */
    bool PickInfusionLook(FName CharacterKey, EInfusionLookKind Place, FName LookKey, const UInfusionLookData *Look);
    /** Character's pick in Place for LookKey, loaded; null for the default. */
    const UInfusionLookData *GetPickedInfusionLook(FName CharacterKey, EInfusionLookKind Place, FName LookKey) const;

    const TArray<FSoftObjectPath> &GetOwnedInfusionLookPaths() const { return OwnedInfusionLooks; }
    const TMap<FName, FPoolLookPicks> &GetAllInfusionLookPicks() const { return InfusionLookPicks; }
    /** Save restore: as saved, no broadcast. */
    void RestoreInfusionLooks(const TArray<FSoftObjectPath> &Owned, const TMap<FName, FPoolLookPicks> &Picks);

    /** A look was given or picked (CharacterKey None for a give). */
    UPROPERTY(BlueprintAssignable, Category = "Pool|Infusion Looks")
    FOnInfusionLooksChanged OnInfusionLooksChanged;

    // ==================== THE RUN LAYER (B-314, D-111, D-097, Q-314) ====================
    // A run is a layer over the store, one instance per item: a home piece taken on the run is the real piece, marked
    // "on the run" with its home state kept; gear found or bought in the run is marked run-only. At run end the home
    // pieces go back to their home state (wear and attachments added in the run), run-only gear leaves the store, and
    // each run-only definition's tier is remembered so the next copy found arrives at that tier. PoolRunLayer.cpp.

    /** A run starts (UTrialRunSubsystem::EnterTrial / RestoreRun). A layer still open is discarded, not applied (the
     *  store may have been reloaded under it); EnterTrial ends the last one itself first. */
    void BeginRunLayer();
    /** Closes the layer without putting anything back or dropping anything (stale marks after a reload). */
    void DiscardRunLayer();
    /** B-314b: a resumed run reopens its saved layer (the store was loaded from the same save): replaces any open
     *  layer; a mark whose gear is no longer in the store is dropped. Returns how many marks were kept. */
    int32 RestoreRunLayer(const TMap<FGuid, FPoolRunMark> &SavedMarks);
    bool IsRunLayerActive() const { return bRunLayerActive; }

    /** The run purchase (D-111): the real home piece goes on the run as it is now. False when no run layer is open,
     *  the piece isn't in the store, or it is already on the run or run-only. */
    bool TakeOnRun(const FGuid &GearID);

    /** B-347 (D-137): the run loadout is free: the pieces the given party members wear (their active loadouts, already
     *  within the D-110 slot budget), and an evolution attached to one of them, go on the run as they are. Unworn
     *  home pieces stay home (one touched during the run is taken then, UInventoryComponent::PushGearToPool). Reads
     *  the wearers record until D-122 moves the worn loadout onto each member's component. Returns how many were
     *  taken. */
    int32 TakeHomeGearOnRun(const TSet<FName> &WearerKeys);

    /** Gear found or bought in the run. False when no run layer is open, the ID is unset, or it is a home piece. */
    bool MarkRunOnly(const FGuid &GearID);
    bool IsRunOnly(const FGuid &GearID) const;
    bool IsOnRun(const FGuid &GearID) const;
    /** B-347b (Q-347): a member's armoury during a run is what the run brought and found. Off a run every piece is in
     *  view; during one only a piece on the run or found in it. Home pieces left out stay in the store, unseen. */
    bool IsInRunView(const FGuid &GearID) const { return !bRunLayerActive || RunMarks.Contains(GearID); }
    const TMap<FGuid, FPoolRunMark> &GetRunMarks() const { return RunMarks; }

    /** The run ends (UTrialRunSubsystem::ExitTrial): home pieces back to their home state, run-only gear dropped
     *  with its tier remembered per definition (B-451, D-189: not when bKeepUpgrades is false: a run out of wipes or
     *  quit). Every change fires OnPoolGearChanged. No-op when no layer is open.
     *  B-509 (D-219): bKeepRunSockets keeps each home piece's socket and an adapter's spells as the run left them (at
     *  full wear) instead of the home state, except a found evolution that leaves; a run-only piece in KeepAsHubGear
     *  (and an evolution in its socket or a home piece's) stays as hub gear instead of leaving. */
    FPoolRunEndResult EndRunLayer(bool bKeepUpgrades = true, bool bKeepRunSockets = false,
                                  const TSet<FGuid> &KeepAsHubGear = TSet<FGuid>());

    /** B-509 (D-221): found gear kept from an extract or a boss win, "just to have in the hub": worn, changed and taken
     *  on runs like home gear, but never sold or dismantled. Saved (FSavedPool::HubGear). */
    bool IsHubGear(const FGuid &GearID) const { return HubGear.Contains(GearID); }
    const TSet<FGuid> &GetHubGear() const { return HubGear; }
    void RestoreHubGear(const TSet<FGuid> &Saved) { HubGear = Saved; }

    // ==================== GEAR SETS (B-655, Q-655) ====================
    // A pair or a sword and shield that leaves a loadout together stays one piece in the inventory: the two items stay
    // as they are, linked here (main hand -> off hand). Worn, sold, dismantled or given, a hand leaves its set.

    /** Links the two hands (either one's old set ends first). */
    void LinkGearSet(const FGuid &MainHand, const FGuid &OffHand);
    /** Ends the set EitherHand is in; true when there was one. */
    bool BreakGearSet(const FGuid &EitherHand);
    /** The other hand of EitherHand's set, or an invalid ID. */
    FGuid GetSetPartner(const FGuid &EitherHand) const;
    bool IsSetMainHand(const FGuid &GearID) const { return GearSets.Contains(GearID); }
    /** After a loadout change: a hand still worn leaves its set; a set worn in Before whose hands both left is kept. */
    void RecordLeftSets(const FCombatLoadout &Before, const FCombatLoadout &After);
    const TMap<FGuid, FGuid> &GetGearSets() const { return GearSets; }
    void RestoreGearSets(const TMap<FGuid, FGuid> &Saved) { GearSets = Saved; }

    // ==================== BONDED EVOLUTIONS (B-656, D-285) ====================
    // An evolution put in a character's primary place is bonded to that character: the loadout won't take it off or
    // swap it (ULoadoutComponent::TryChangeGear) until a Spiritualist releases it. A new run ends every bond.

    void BondEvolution(const FGuid &InstanceID);
    /** Ends InstanceID's bond; true when it had one. */
    bool ReleaseEvolutionBond(const FGuid &InstanceID) { return BondedEvolutions.Remove(InstanceID) > 0; }
    bool IsEvolutionBonded(const FGuid &InstanceID) const { return InstanceID.IsValid() && BondedEvolutions.Contains(InstanceID); }
    /** A new run (UTrialRunSubsystem::StartRunGearAndGold): every bond ends. */
    void ClearEvolutionBonds();
    const TSet<FGuid> &GetBondedEvolutions() const { return BondedEvolutions; }
    void RestoreEvolutionBonds(const TSet<FGuid> &Saved) { BondedEvolutions = Saved; }

    // ==================== CLASS DEFAULT KIT (D-221 stage 1c, B-511) ====================
    // The kit a trial starts on (UClassDefaultLoadoutData). Each character's kit pieces are minted once as its own:
    // owned, worn like any gear, but never sold, dismantled, given or put in the chest. PoolClassDefaults.cpp.

    /** Mints CharacterKey's kit pieces into the store, owned by CharacterKey. A place whose kept piece is still the
     *  same asset reuses it (its state is left as it is: B-512's trial start resets it); a changed or emptied place
     *  removes the old piece first. Returns the kit's IDs, place for place with Kit. */
    const FClassDefaultKitIDs &MintClassDefaultKit(FName CharacterKey, const FClassDefaultLoadout &Kit);
    /** B-512: mints the kit, then puts each piece back to its authored state: the asset's tier, empty sockets (a crystal
     *  or stone in one goes to the owner's pouch or storage, never lost) and the kit's skill picks. A trial start calls
     *  it before the run layer opens, so a freed crystal isn't counted as a find. */
    void ResetClassDefaultKit(FName CharacterKey, const FClassDefaultLoadout &Kit);
    /** B-512: CharacterKey's worn record becomes its minted kit (ActiveGearID the kit's ACTIVE place, the wheel pick
     *  cleared); its own evolution, innate spells and Broken Darkness pools stay. Returns the pieces now worn (empty
     *  with no minted kit). Home gear stays owned in the store. */
    TArray<FGuid> WearClassDefaultKit(FName CharacterKey, const FClassDefaultLoadout &Kit);
    /** B-522 (D-223, asset overhaul stage 4): mints a character's StartingGear into the store once, owned by
     *  CharacterKey, each piece's Crystal socketed at full durability, and Evolution as an owned evolution in the seat;
     *  then Worn (its innate spells and pools kept) wears them and becomes CharacterKey's record. Not a kit: IsClassDefault
     *  stays false for them, and a trial start doesn't reset them. Returns the pieces now worn. */
    TArray<FGuid> WearStartingGear(FName CharacterKey, const FClassDefaultLoadout &Gear, UEvolutionItemData *Evolution, FWornGear Worn);
    /** B-529: the one starting-gear seed (a pawn's first draw, a trial start): WearStartingGear with Start's StartingGear
     *  and StartingEvolution, only when CharacterKey has no worn record yet and Start authors some. True when it seeded. */
    bool SeedStartingGear(FName CharacterKey, const class UInventoryData *Start, FWornGear Innate);
    /** The character's minted kit, or null before its first mint. */
    const FClassDefaultKitIDs *GetClassDefaultKit(FName CharacterKey) const { return ClassDefaultKits.Find(CharacterKey); }
    /** A piece of any character's kit (refused for sale, dismantling, giving and the chest). */
    bool IsClassDefault(const FGuid &GearID) const;
    const TMap<FName, FClassDefaultKitIDs> &GetAllClassDefaultKits() const { return ClassDefaultKits; }
    void RestoreClassDefaultKits(const TMap<FName, FClassDefaultKitIDs> &Saved) { ClassDefaultKits = Saved; }
    /** Debug: each character's kit pieces (wor.Trial.PrintClassDefaults). */
    FString GetClassDefaultKitsString() const;

    /** B-508 (D-219): the run party's worn-gear records as the trial begins (after BeginRunLayer); a quit puts them
     *  back. A character with no record yet has none kept. Saved with the run (FSavedRun::RunStartWornGear). */
    void SnapshotRunStartGear(const TSet<FName> &CharacterKeys);
    const TMap<FName, FWornGear> &GetRunStartWornGear() const { return RunStartWornGear; }
    /** A resumed run's saved copy (after RestoreRunLayer, which clears it). */
    void RestoreRunStartWornGear(const TMap<FName, FWornGear> &Saved) { RunStartWornGear = Saved; }

    /** B-508: the run ends (UTrialRunSubsystem::FinishRun, the save's closed-run settle). Kept: the found items stay
     *  carried (D-250); Lost and Quit: they are taken back (B-439b, B-451). Then EndRunLayer (upgrades kept only on Kept), and
     *  a Quit puts the run-start records back, wheel picks included (D-219). No-op when no layer is open.
     *  B-510: Lost and Quit first lower the tier of every piece the run party wears (ApplyLostRunTierDrop). */
    void CloseRun(EPoolRunEnding Ending);

    /** B-510 (D-219): a lost run costs tier. Each piece in the character's record (equipment and off hands, its
     *  evolution, apparel; not what sits in a socket) drops GearTierLoss::RANKS_LOST_ON_LOST_RUN ranks, never below F,
     *  even below its asset's tier. Returns how many pieces dropped. */
    int32 ApplyLostRunTierDrop(FName CharacterKey);

    /** B-525 (D-224, D-219): settles each run skill list into its kept-aside hub list, before the hub lists come back
     *  (CloseRun, then EndRunLayer). Slotted means a pick in a slot of a worn entry at the end. A slotted found skill
     *  (one the hub doesn't know) joins the hub list on every ending but a quit; on a lost run or a quit the hub's
     *  copy of every slotted skill drops GearTierLoss::RANKS_LOST_ON_LOST_RUN, never below F. Unslotted run skills go
     *  back. Returns how many found skills were kept. */
    int32 SettleRunSkills(EPoolRunEnding Ending);

    /** B-439b (Q-439 point 2, D-176): how many of each item the party held (every pouch and storage) when the run
     *  began. Starting items banked during the run count as held from the start (D-097). Saved with the run. */
    const TMap<FCrystalId, int32> &GetRunStartItems() const { return RunStartItems; }
    /** A resumed run's saved counts (RestoreRunLayer counts what is held now until this is called). */
    void RestoreRunStartItems(const TMap<FCrystalId, int32> &Saved) { RunStartItems = Saved; }
    /** A quit run (UTrialRunSubsystem::ExitTrial, before EndRunLayer): of each item, what is held above the run's start
     *  count leaves, from the pouches first, then storage. Returns how many left. No-op when no layer is open. */
    int32 TakeRunFoundItems();
    /** OBSOLETE (D-250): a kept run's finds stay carried, so CloseRun no longer calls this. Delete after Crown's
     *  checkpoint 6. Was (B-238b, D-097, Q-238b): of each item, what is held above the run's start count and sits in
     *  a pouch moves to storage. Returns how many moved. No-op when no layer is open. */
    int32 StoreRunFoundItems();

    /** The key upgrade memory knows a gear definition by (its asset path), as GetCharacterKey does for characters. */
    static FName GetDefinitionKey(const UObject *Definition);
    /** The tier Definition reached in an earlier run; false when none is remembered. */
    bool FindRememberedTier(const UObject *Definition, EItemTier &OutTier) const;
    /** Raises a newly found piece to its definition's remembered tier. True when it changed. */
    bool ApplyUpgradeMemory(FWeaponInventoryEntry &Entry) const;
    bool ApplyUpgradeMemory(FRingInventoryEntry &Entry) const;
    bool ApplyUpgradeMemory(FEvolutionInventoryEntry &Entry) const;
    const TMap<FName, EItemTier> &GetUpgradeMemory() const { return UpgradeMemory; }
    /** B-314b: the memory as saved (FSavedPool::UpgradeMemory); the open layer is saved with the run (FSavedRun). */
    void RestoreUpgradeMemory(const TMap<FName, EItemTier> &InMemory) { UpgradeMemory = InMemory; }

    /** Debug: the open layer (each marked piece) and the upgrade memory. wor.Run.PrintKept. */
    FString GetRunLayerString() const;

    // ==================== DEBUG ====================

    /** Dump the whole pool to log + screen: per-category counts, crystal stacks, and the
     *  wallet. Inspect without PIE-triggering a draw (per the debug-tools rule). */
    UFUNCTION(BlueprintCallable, Category = "Pool|Debug")
    void PrintPoolState() const;

    /** Formatted multi-section snapshot of the pool for inspection. */
    UFUNCTION(BlueprintCallable, Category = "Pool|Debug")
    FString GetPoolString() const;

private:
    // ==================== SESSION STATE ====================
    // One-time populate guard. The pool is GI-scoped (one instance per session), so
    // PopulateFromInventoryAsset must run ONCE — a bPopulated flag (not an is-empty check) so a
    // legitimately-empty authored asset can't re-trigger. NOT SaveGame: session-derived, re-seeded
    // per session (disk-save is a later dormant phase).
    UPROPERTY(Transient)
    bool bPopulated = false;

    // ==================== STORAGE ====================
    // Saved by FSavedPool (D-059), not property tags. UPROPERTY so the nested
    // data-asset UObject refs stay GC-reachable at subsystem scope. Each mirrors the run
    // component's storage type exactly.

    // ARMOURY
    UPROPERTY()
    TArray<FWeaponInventoryEntry> OwnedWeapons;

    UPROPERTY()
    TArray<FRingInventoryEntry> OwnedRings;

    UPROPERTY()
    TArray<FEvolutionInventoryEntry> OwnedEvolutions;

    /** B-380b: owned apparel (a handful at most: found by a scan, no GUID index). */
    UPROPERTY()
    TArray<FApparelEntry> OwnedApparel;

    // B-312: GUID -> array index for each armoury array. Rebuilt on demand; a stale hit (an entry moved) rebuilds too.
    mutable TMap<FGuid, int32> WeaponIndex;
    mutable TMap<FGuid, int32> AdapterIndex;
    mutable TMap<FGuid, int32> EvolutionIndex;
    mutable bool bGearIndexDirty = true;

    void MarkGearIndexDirty() { bGearIndexDirty = true; }
    void RebuildGearIndex() const;
    /** Index of the entry with ID in Entries through Index (rebuilding once on a miss or a stale hit), or INDEX_NONE. */
    template <class TEntry, class FIdOf>
    int32 FindIndexed(const TArray<TEntry> &Entries, const TMap<FGuid, int32> &Index, const FGuid &ID, FIdOf IdOf) const;

    // KNOWLEDGE
    UPROPERTY()
    TArray<FSpellInstance> OwnedSpells;

    UPROPERTY()
    TArray<FAbilityInstance> OwnedAbilities;

    // ITEMS — counted stacks keyed by (Type, Tier); fungible, no per-instance identity.
    // Mirrors the run UCrystalInventoryComponent's 2-pool gem/stone split EXACTLY (so draw/
    // return is a direct structural copy, not a translation). Crystals are dual-purpose (one bucket,
    // no item/refined split); Stones are slot-only.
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

    // 14 typed-essence balances. FCurrencyArray reused for structural parity; at pool scope
    // its OwnerComponent back-ref stays null (its only job is client replication callbacks,
    // dormant here) and it functions as a pure serializable balance store.
    UPROPERTY()
    FCurrencyArray PoolEssence;

    // ==================== SHARED GEAR (B-091) ====================
    // Saved by explicit structs (FSavedPool, D-059), not these tags.

    /** Gear PersistentID / evolution InstanceID -> the character key wearing it. */
    UPROPERTY()
    TMap<FGuid, FName> Wearers;

    /** Characters whose starting gear is already in the pool. */
    UPROPERTY()
    TSet<FName> BankedCharacters;

    /** B-321: gear PersistentID / evolution InstanceID -> the owning character key. */
    UPROPERTY()
    TMap<FGuid, FName> GearOwners;

    /** B-311: character key -> its custom loadouts. */
    UPROPERTY()
    TMap<FName, FPoolCustomLoadouts> CustomLoadouts;

    /** D-221 (B-505): character key -> what it wears now. */
    UPROPERTY()
    TMap<FName, FWornGear> WornGear;

    /** B-316b: character key -> its learned skills (present once banked, even when empty). */
    UPROPERTY()
    TMap<FName, FPoolSkills> CharacterSkills;

    /** B-626c: the owned infusion looks. */
    UPROPERTY()
    TArray<FSoftObjectPath> OwnedInfusionLooks;

    /** B-626c: character key -> its picked looks. */
    UPROPERTY()
    TMap<FName, FPoolLookPicks> InfusionLookPicks;

    /** The latest pieces taken out of a member's loadout because another member wears them. */
    UPROPERTY(Transient)
    TArray<FPoolGearClash> Clashes;

    // ==================== POUCHES (B-203, B-322) ====================
    // Saved by explicit structs (FSavedPool, D-059), not these tags.

    /** Each character's pouch, by character key. */
    UPROPERTY()
    TMap<FName, FPoolPouch> Pouches;

    /** Characters whose starting items are already carried or stored. */
    UPROPERTY()
    TSet<FName> BankedItemCharacters;

    FPoolPouch &FindOrAddPouch(FName CharacterKey);

    /** D-250: adds to a stack; a new stack is picked as a fight item while a slot is free. No broadcast. */
    void AddCarried(FName CharacterKey, const FCrystalId &Id, int32 Count);

    /** D-250: takes up to Count from a stack; a stack that runs out is removed and unpicked. No broadcast. */
    int32 RemoveCarried(FName CharacterKey, const FCrystalId &Id, int32 Count);

    // ==================== THE RUN LAYER (B-314) ====================
    // Saved since B-314b: the open layer with the run (FSavedRun), the upgrade memory with the pool (FSavedPool).

    /** A run is open (between BeginRunLayer and EndRunLayer). */
    bool bRunLayerActive = false;

    /** Gear ID -> its run mark, while a run is open. */
    UPROPERTY()
    TMap<FGuid, FPoolRunMark> RunMarks;

    /** B-439b: item -> how many were held when the run began (GetRunStartItems). */
    TMap<FCrystalId, int32> RunStartItems;

    /** B-509: GearIDs of hub gear (IsHubGear). */
    UPROPERTY()
    TSet<FGuid> HubGear;

    /** B-655: main hand -> off hand of each set kept in the inventory (LinkGearSet). Saved (FSavedPool::GearSets). */
    UPROPERTY()
    TMap<FGuid, FGuid> GearSets;

    /** B-656 (D-285): the evolutions bonded to the character whose primary place holds them. Saved
     *  (FSavedPool::BondedEvolutions). */
    UPROPERTY()
    TSet<FGuid> BondedEvolutions;

    /** B-511: character key -> its minted class default kit (MintClassDefaultKit). Saved (FSavedPool::ClassDefaultKits). */
    UPROPERTY()
    TMap<FName, FClassDefaultKitIDs> ClassDefaultKits;

    /** B-508: character key -> its worn-gear record as the run began (SnapshotRunStartGear). */
    UPROPERTY()
    TMap<FName, FWornGear> RunStartWornGear;

    /** B-523: character key -> its hub skill list while a run uses its run list (BeginRunSkills). */
    UPROPERTY()
    TMap<FName, FPoolSkills> RunStartSkills;

    /** Every item held now, by kind: storage and every pouch. */
    TMap<FCrystalId, int32> CountHeldItems() const;

    /** Gear definition key (GetDefinitionKey) -> the highest tier a run-only copy of it reached (D-097). */
    UPROPERTY()
    TMap<FName, EItemTier> UpgradeMemory;

    /** Remembers Tier for Definition (the higher of it and what is remembered). True when it changed. */
    bool RememberTier(const UObject *Definition, EItemTier Tier);
    /** Remembers the tier of the run-only piece GearID (still in the store). True when it changed. */
    bool RememberRunOnlyTier(const FGuid &GearID);
    /** RemoveGear, before the piece goes: a run-only piece's tier is remembered (Q-314c) and its mark dropped. */
    void NoteRunGearRemoved(const FGuid &GearID);

    /** Takes up to Count stored items; returns how many. */
    int32 TakeStored(const FCrystalId &Id, int32 Count);
};
