// D-111

#pragma once

#include "CoreMinimal.h"

class UInventoryComponent;
class ULoadoutComponent;
class UWorld;
struct FLoadoutScreenMember;

struct WORLD_OF_REFRACTION_API FLoadoutSavedRow
{
	int32 LoadoutIndex = INDEX_NONE;
	FText Name;
	FText Note;
	bool bActive = false;
	bool bLore = false;

	bool IsNewLine() const { return LoadoutIndex == INDEX_NONE; }
};

struct WORLD_OF_REFRACTION_API FLoadoutSavedList
{
	TArray<FLoadoutSavedRow> Rows;
	int32 CustomCount = 0;
	int32 MaxCustom = 0;
	FText Refusal;
};

namespace WoRLoadoutSaved
{
	constexpr int32 MAX_LOADOUT_NAME_LENGTH = 24;

	WORLD_OF_REFRACTION_API FLoadoutSavedList BuildList(const UInventoryComponent &Inventory);

	WORLD_OF_REFRACTION_API FText SetActive(ULoadoutComponent &Loadout, UInventoryComponent &Inventory, int32 LoadoutIndex);

	WORLD_OF_REFRACTION_API FText CreateNew(ULoadoutComponent &Loadout, UInventoryComponent &Inventory, int32 &OutIndex);

	WORLD_OF_REFRACTION_API FText Duplicate(ULoadoutComponent &Loadout, UInventoryComponent &Inventory, int32 SourceIndex, int32 &OutIndex);

	// D-111
	WORLD_OF_REFRACTION_API FText Rename(ULoadoutComponent &Loadout, UInventoryComponent &Inventory, int32 LoadoutIndex, const FText &NewName);

	WORLD_OF_REFRACTION_API FString MakeNewName(const UInventoryComponent &Inventory);

	WORLD_OF_REFRACTION_API bool FindComponents(UWorld *World, const FLoadoutScreenMember &Member, ULoadoutComponent *&OutLoadout,
												UInventoryComponent *&OutInventory);

	WORLD_OF_REFRACTION_API FString GetSavedListString(const UInventoryComponent &Inventory);
}
