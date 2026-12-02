// D-131, D-115, D-062

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"

class UWorld;

enum class EInventoryVerb : uint8
{
	Give,
	Store,
	Take,
	Dismantle,
	Convert,
	// S-35 (D-293.7): a copy dropped in this run becomes Dormant Essence (Gear essence), in the inventory (replaces the duplicate prompt)
	ConvertToEssence
};

namespace WoRInventoryVerbs
{
	WORLD_OF_REFRACTION_API const TArray<EInventoryVerb> &GetAllVerbs();

	// D-250
	// OBSOLETE: Store, Take and the chest rows stay in GetAllVerbs / GatherRows / Run, hidden, until Crown's PIE pass; then they are deleted.
	WORLD_OF_REFRACTION_API const TArray<EInventoryVerb> &GetShownVerbs();

	WORLD_OF_REFRACTION_API FText GetVerbName(const UObject *WorldContext, EInventoryVerb Verb);

	struct WORLD_OF_REFRACTION_API FInventoryRow
	{
		FGuid GearID;
		FCrystalId Item;
		int32 Count = 0;
		bool bInChest = false;
		FText Label;

		bool IsGear() const { return GearID.IsValid(); }
	};

	WORLD_OF_REFRACTION_API TArray<FInventoryRow> GatherRows(const UWorld *World, FName Member);
	WORLD_OF_REFRACTION_API TArray<FInventoryRow> GatherShownRows(const UWorld *World, FName Member);

	// D-116, Q-321, Q-314b
	WORLD_OF_REFRACTION_API FText GetRefusal(UWorld *World, EInventoryVerb Verb, FName Member, FName Receiver, const FInventoryRow &Row);

	WORLD_OF_REFRACTION_API TArray<EInventoryVerb> GetVerbsFor(UWorld *World, FName Member, FName Receiver, const FInventoryRow &Row);

	/** S-35: the Dormant Essence ConvertToEssence gives for the row's piece (the dismantle yield for its tier, D-225); 0 for a stack. */
	WORLD_OF_REFRACTION_API int32 GetConvertEssence(const UWorld *World, const FInventoryRow &Row);

	// D-016
	WORLD_OF_REFRACTION_API FText GetConfirmText(UWorld *World, EInventoryVerb Verb, FName Member, const FInventoryRow &Row);

	WORLD_OF_REFRACTION_API FText Run(UWorld *World, EInventoryVerb Verb, FName Member, FName Receiver, const FInventoryRow &Row,
									  int32 Count);

	WORLD_OF_REFRACTION_API FString GetRowsString(UWorld *World, FName Member, FName Receiver);
}
