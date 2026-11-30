// D-230

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FEvolutionInventoryEntry.h"
#include "Equipment/FRuntimeAttachedItem.h"
#include "Inventory/ItemTier.h"
#include "Loadout/Entries/FRingInventoryEntry.h"
#include "Loadout/Entries/FWeaponInventoryEntry.h"
#include "UI/WoRIcon.h"

struct FCombatLoadout;
struct FCrystalId;

enum class ELoadoutV2InventoryRowKind : uint8
{
	Header,
	Weapon,
	Adapter,
	Evolution,
	Crystal
};

struct FLoadoutV2InventoryRow
{
	ELoadoutV2InventoryRowKind Kind = ELoadoutV2InventoryRowKind::Header;
	FText Name;
	int32 Count = 1;
	FWoRIcon Icon;
	bool bHasTier = false;
	EItemTier Tier = EItemTier::F_Tier;
	FWeaponInventoryEntry Weapon;
	FRingInventoryEntry Adapter;
	FEvolutionInventoryEntry Evolution;
	FRuntimeAttachedItem Crystal;

	bool IsPiece() const { return Kind != ELoadoutV2InventoryRowKind::Header; }
};

struct FLoadoutV2InventoryPage
{
	TArray<FLoadoutV2InventoryRow> Rows;
};

// D-230
struct FLoadoutV2Stack
{
	int32 First = INDEX_NONE;
	int32 Count = 0;
};

namespace WoRLoadoutV2
{
	// D-230
	WORLD_OF_REFRACTION_API FString GetStackKey(const FWeaponInventoryEntry &Weapon);
	WORLD_OF_REFRACTION_API FString GetStackKey(const FRingInventoryEntry &Adapter);

	// D-230
	WORLD_OF_REFRACTION_API TArray<FLoadoutV2Stack> GroupStacks(const TArray<FString> &Keys);

	// D-230
	WORLD_OF_REFRACTION_API FText GetStackedName(const FText &Name, int32 Count);

	// D-230
	WORLD_OF_REFRACTION_API FLoadoutV2InventoryPage BuildInventoryPage(const FCombatLoadout &Worn, const TArray<FWeaponInventoryEntry> &Weapons,
																	   const TArray<FRingInventoryEntry> &Adapters, const TArray<FEvolutionInventoryEntry> &Evolutions,
																	   const TSet<FGuid> &EvolutionsInUse, const TMap<FCrystalId, int32> &Pouch);

	WORLD_OF_REFRACTION_API FString GetInventoryPageString(const FLoadoutV2InventoryPage &Page);
}
