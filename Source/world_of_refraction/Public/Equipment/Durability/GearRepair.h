// D-093, Q-159c, Q-178, D-231, Q-534

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Inventory/ItemTier.h"

struct FRuntimeAttachedItem;
struct FEvolutionAttachment;
class UParty;
class UCurrencyComponent;
class UCrystalInventoryComponent;

namespace GearRepair
{
	struct FRestorePlan
	{
		TArray<FCrystalId> Uses;
		int32 NewDurability = 0;
		int32 MaxDurability = 0;
	};

	// D-231, Q-159
	WORLD_OF_REFRACTION_API bool CanRestore(const FRuntimeAttachedItem &Gem, bool bLocked);

	// D-231, Q-534
	WORLD_OF_REFRACTION_API FRestorePlan PlanRestore(const FRuntimeAttachedItem &Gem, const UCrystalInventoryComponent &Pouch);

	WORLD_OF_REFRACTION_API FString GetRestorePlanString(const FRuntimeAttachedItem &Gem, const FRestorePlan &Plan);

	// Q-178
	// TODO: tune.
	constexpr int32 GOLD_BY_TIER[] = {5, 10, 15, 25, 40, 60, 90};
	static_assert(UE_ARRAY_COUNT(GOLD_BY_TIER) == static_cast<int32>(EItemTier::S_Tier) + 1, "One price per tier");

	WORLD_OF_REFRACTION_API int32 GetGoldForTier(EItemTier Tier);

	WORLD_OF_REFRACTION_API int32 GetRepairGold(EItemTier Tier, int32 Current, int32 Max);

	WORLD_OF_REFRACTION_API int32 GetRepairCost(const FRuntimeAttachedItem &Item);
	WORLD_OF_REFRACTION_API int32 GetRepairCost(const FEvolutionAttachment &Evolution);

	struct FWornPiece
	{
		int32 MemberIndex = INDEX_NONE;
		int32 AttachmentIndex = INDEX_NONE;
		int32 Cost = 0;
	};

	WORLD_OF_REFRACTION_API TArray<FWornPiece> GatherWornPieces(const UParty &Party);

	WORLD_OF_REFRACTION_API int32 GetPartyRepairCost(const UParty &Party);

	WORLD_OF_REFRACTION_API FText GetRefusal(const UCurrencyComponent *Wallet, int32 Cost);

	WORLD_OF_REFRACTION_API FString GetRepairQuoteString(const UParty &Party);

	// Q-366
	WORLD_OF_REFRACTION_API bool RepairParty(UParty &Party, UCurrencyComponent &Wallet, int32 &OutGoldSpent);

	WORLD_OF_REFRACTION_API bool RepairPiece(UParty &Party, const FWornPiece &Piece, UCurrencyComponent &Wallet, int32 &OutGoldSpent);
}
