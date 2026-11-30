// D-177, D-193, D-131, Q-445, D-062

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "Inventory/ItemTier.h"
#include "Merchant/MerchantData.h"

class UWorld;

enum class EVendorService : uint8
{
	Sell,
	Dismantle
};

namespace WoRVendorServices
{
	struct WORLD_OF_REFRACTION_API FVendorRow
	{
		FGuid GearID;
		FGuid EvolutionID;
		FCrystalId Item;
		int32 Count = 0;
		EItemTier Tier = EItemTier::F_Tier;
		FText Label;

		bool IsGear() const { return GearID.IsValid(); }
		bool IsEvolution() const { return EvolutionID.IsValid(); }
	};

	// D-193
	WORLD_OF_REFRACTION_API bool IsInRun(const UWorld *World);

	// D-193
	WORLD_OF_REFRACTION_API bool Offers(EMerchantType Vendor, EVendorService Service);

	WORLD_OF_REFRACTION_API TArray<FVendorRow> GatherRows(UWorld *World, EMerchantType Vendor, EVendorService Service, FName Member);

	WORLD_OF_REFRACTION_API FText GetRefusal(UWorld *World, EMerchantType Vendor, EVendorService Service, FName Member, const FVendorRow &Row);

	WORLD_OF_REFRACTION_API FText GetPayText(UWorld *World, EVendorService Service, const FVendorRow &Row);

	// D-016
	WORLD_OF_REFRACTION_API FText GetConfirmText(UWorld *World, EVendorService Service, FName Member, const FVendorRow &Row);

	WORLD_OF_REFRACTION_API FText Run(UWorld *World, EMerchantType Vendor, EVendorService Service, FName Member, const FVendorRow &Row, int32 Count);

	WORLD_OF_REFRACTION_API FString GetRowsString(UWorld *World, EMerchantType Vendor, FName Member);
}
