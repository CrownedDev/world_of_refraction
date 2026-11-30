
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
	WORLD_OF_REFRACTION_API UObject *FindAsset(const UClass *Class, FName AssetName);

	WORLD_OF_REFRACTION_API TArray<FString> FindUnresolvedNames(const UWoRTestSet &Set);

	WORLD_OF_REFRACTION_API TArray<FMerchantStockEntry> GetStock(const UWoRTestSet &Set, EMerchantType Vendor);

	WORLD_OF_REFRACTION_API bool WearGenericKit(FCombatLoadout &Loadout, const FEvolutionInventoryEntry &Evolution, const FWeaponInventoryEntry &Weapon,
												const FWeaponInventoryEntry &OffHand, const FRingInventoryEntry &Adapter, FText &OutRefusal);

	WORLD_OF_REFRACTION_API bool IsLoose(const FRuntimeAttachedItem &Socket, const FRuntimeAttachedItem &StoneSocket);

	WORLD_OF_REFRACTION_API TArray<FCrystalId> GetLooseSocketCrystals(const UWoRTestSet &Set);

	// D-116
	WORLD_OF_REFRACTION_API bool TakeOffAll(FCombatLoadout &Loadout, ECharacterClass Class, const FWeaponInventoryEntry &KitWeapon, FText &OutRefusal);

	WORLD_OF_REFRACTION_API FString Apply(UWorld *World);

	WORLD_OF_REFRACTION_API FString GetFingerprint(const UWoRTestSet &Set);

	WORLD_OF_REFRACTION_API bool ApplyIfChanged(UWorld *World);

	WORLD_OF_REFRACTION_API FString GetTestSetString(const UWoRTestSet &Set);
}
