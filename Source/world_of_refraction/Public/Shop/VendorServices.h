// VendorServices.h
// B-445 (D-177, D-193; changes D-131): selling and dismantling are done at a vendor, not from the inventory.
//   Sell       every vendor with a shop screen (Blacksmith, Jeweler, Spiritualist) buys a member's weapons, adapters and
//              pouch crystals / stones for half the tier's buy price (Q-445, the duplicate convert's rule), in the
//              place's currency.
//   Dismantle  the Blacksmith takes apart gear and crystals; the Spiritualist evolutions. Hub only, never during a run;
//              what is dismantled is gone until it is found again.
// Plain functions, so the placeholder (wor.UI.Vendor, UVendorServiceWidget), the vendor screen to come (B-456) and the
// specs route through the same code. They act through UEconomyService on the member's spawned actor.
// Service names: WoRGameNames::GetVendorServiceName (D-062). Debug: GetRowsString, wor.Vendor.PrintServices.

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
