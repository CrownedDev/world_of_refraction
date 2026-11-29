// TestSetDebug.h
// B-634 (Crown, 2026-11-25: "i need the save to reflect everything that i need rather than everything as a whole"): the
// current test set, the pieces being worked on, in one list (Config/DefaultGame.ini, [/Script/world_of_refraction.WoRTestSet]).
// - The home shops stock their slice of it (UTrialRunSubsystem::GetMerchantStock): Blacksmith the weapons, Jeweler the
//   adapters, Combat Master the abilities, Spell Shop the spells, Spiritualist the evolutions and gems, Stone Smith the
//   stones. A slice left empty keeps the vendor's own stock; a trial vendor still rolls its own.
// - wor.Debug.TestSet (typed by Crown, never run by an agent on Crown's save) makes the played character's bag, worn gear
//   and learned skills exactly the set, tops every currency to 9999, saves, and logs what it replaced. Gear and items
//   stay in the pool (replaced gear to the home chest, items to storage, owned set pieces used again); learned skills
//   outside the set are overwritten (their names logged). The set's gear is at GearTier (S), crystals and stones at the
//   tier the list gives (S), the skills at F.
// - B-642 (Crown, 2026-11-29: "its not an accurate test if we are bypassing things"): every piece is given loose, its
//   sockets empty, and nothing is worn or slotted; the crystals and stone the Generic's sockets held go in the pouch.
//   Crown builds the three infusion sources on the Loadout screens: the evolution as the primary (Wind), the Arming
//   Sword and Round Shield with a crystal as the second weapon (Fire), and the adapter with a crystal (Water).
// Names are asset names, found anywhere in the asset registry, so a moved asset still resolves. wor.Debug.PrintTestSet
// lists the set and any name that doesn't resolve (TestSetSpec checks every name).

#pragma once

#include "CoreMinimal.h"
#include "Character/ECharacterClass.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Inventory/ItemTier.h"
#include "Merchant/MerchantData.h"
#include "UObject/Object.h"
#include "TestSetDebug.generated.h"

struct FCombatLoadout;
struct FEvolutionInventoryEntry;
struct FRuntimeAttachedItem;
struct FRingInventoryEntry;
struct FWeaponInventoryEntry;
class UWorld;

/** One pouch stack of the set. */
USTRUCT()
struct WORLD_OF_REFRACTION_API FWoRTestSetItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Config, Category = "Test set")
	FCrystalId Crystal;

	UPROPERTY(EditAnywhere, Config, Category = "Test set", meta = (ClampMin = 1))
	int32 Count = 1;
};

UCLASS(Config = Game)
class WORLD_OF_REFRACTION_API UWoRTestSet : public UObject
{
	GENERATED_BODY()

public:
	/** Blacksmith stock and the bag's weapons. */
	UPROPERTY(EditAnywhere, Config, Category = "Test set")
	TArray<FName> Weapons;

	/** Jeweler stock and the bag's spare adapters. */
	UPROPERTY(EditAnywhere, Config, Category = "Test set")
	TArray<FName> Adapters;

	/** Spiritualist stock and the bag's spare evolutions. */
	UPROPERTY(EditAnywhere, Config, Category = "Test set")
	TArray<FName> Evolutions;

	/** Combat Master stock and the learned abilities. */
	UPROPERTY(EditAnywhere, Config, Category = "Test set")
	TArray<FName> Abilities;

	/** Spell Shop stock and the learned spells. */
	UPROPERTY(EditAnywhere, Config, Category = "Test set")
	TArray<FName> Spells;

	/** The pouch; gems also stock the Spiritualist, stones the Stone Smith. */
	UPROPERTY(EditAnywhere, Config, Category = "Test set")
	TArray<FWoRTestSetItem> Items;

	/** The tier every weapon, adapter and evolution of the set is set to (Crown: "weapons crystals at S"). Skills stay at
	 *  F (Crown, 2026-11-25). */
	UPROPERTY(EditAnywhere, Config, Category = "Test set")
	EItemTier GearTier = EItemTier::S_Tier;

	// A Generic's three infusion sources, each a different element (B-642: built by hand; the crystals go in the pouch).
	UPROPERTY(EditAnywhere, Config, Category = "Generic")
	FName GenericEvolution;

	UPROPERTY(EditAnywhere, Config, Category = "Generic")
	FName GenericWeapon;

	UPROPERTY(EditAnywhere, Config, Category = "Generic")
	FName GenericOffHand;

	UPROPERTY(EditAnywhere, Config, Category = "Generic")
	FCrystalId GenericWeaponCrystal;

	/** The sword's stone socket (the adapter's stays empty: 2 + 2 + 1 fills the Generic's budget of 5). */
	UPROPERTY(EditAnywhere, Config, Category = "Generic")
	FCrystalId GenericWeaponStone;

	UPROPERTY(EditAnywhere, Config, Category = "Generic")
	FName GenericAdapter;

	UPROPERTY(EditAnywhere, Config, Category = "Generic")
	FCrystalId GenericAdapterCrystal;
};

namespace WoRTestSet
{
	/** The asset of Class named AssetName, or null (logged) when none is, or more than one is. */
	WORLD_OF_REFRACTION_API UObject *FindAsset(const UClass *Class, FName AssetName);

	/** Every name of the set that doesn't resolve to one asset of its kind ("Weapons: DA_X"). */
	WORLD_OF_REFRACTION_API TArray<FString> FindUnresolvedNames(const UWoRTestSet &Set);

	/** The home shop's slice; empty for a vendor the set doesn't stock. */
	WORLD_OF_REFRACTION_API TArray<FMerchantStockEntry> GetStock(const UWoRTestSet &Set, EMerchantType Vendor);

	/** A Generic's three sources through the loadout screen's own drafts and checks: every entry out, the evolution as
	 *  the primary, Weapon (with OffHand, its own sockets) as the second weapon, Adapter in the adapter list. False with
	 *  the rule's reason at the first refusal (Loadout part-changed: call it on a copy, or inside TryChangeGear).
	 *  B-642: Apply no longer wears it; TestSetSpec keeps it to prove the set's pieces fit the rules together. */
	WORLD_OF_REFRACTION_API bool WearGenericKit(FCombatLoadout &Loadout, const FEvolutionInventoryEntry &Evolution, const FWeaponInventoryEntry &Weapon,
												const FWeaponInventoryEntry &OffHand, const FRingInventoryEntry &Adapter, FText &OutRefusal);

	/** B-642: an owned piece the set may use again: both its sockets empty. */
	WORLD_OF_REFRACTION_API bool IsLoose(const FRuntimeAttachedItem &Socket, const FRuntimeAttachedItem &StoneSocket);

	/** B-642: what the Generic's sockets held (the sword's crystal and stone, the adapter's crystal), given loose to the
	 *  pouch; a None entry is left out. */
	WORLD_OF_REFRACTION_API TArray<FCrystalId> GetLooseSocketCrystals(const UWoRTestSet &Set);

	/** B-642: everything off Loadout but the first entry (D-116: it never empties), which takes KitWeapon (the class
	 *  kit's own weapon) when it is valid, so no set piece stays worn. False with the reason on a refusal (Loadout as it was). */
	WORLD_OF_REFRACTION_API bool TakeOffAll(FCombatLoadout &Loadout, ECharacterClass Class, const FWeaponInventoryEntry &KitWeapon, FText &OutRefusal);

	/** wor.Debug.TestSet: the played character becomes the set. Returns the report (what it replaced, what it gave).
	 *  B-639: a set applied is recorded in the save (its fingerprint) before the save is written. */
	WORLD_OF_REFRACTION_API FString Apply(UWorld *World);

	/** B-639: the set's every config value, hashed; any edit to the list gives another. */
	WORLD_OF_REFRACTION_API FString GetFingerprint(const UWoRTestSet &Set);

	/** B-639: Apply, once, when the set's fingerprint differs from the one the loaded save last had. The hub only, never
	 *  in a run; Crown's own swaps then stay until the list changes. True when it applied. */
	WORLD_OF_REFRACTION_API bool ApplyIfChanged(UWorld *World);

	/** wor.Debug.PrintTestSet. */
	WORLD_OF_REFRACTION_API FString GetTestSetString(const UWoRTestSet &Set);
}
