// D-289: the portal shop, by the hub's trial portal. Sells pillar points and starter-list gear for the next run only, for Gold.
// S-31 (D-293.3): moved into the run, on the entrance rest spot's menu: starter-list goods for the run's Prisms, into the inventory (GetRunStock).

#pragma once

#include "CoreMinimal.h"
#include "Character/EWorldPillar.h"
#include "Currency/CurrencyTypes.h"
#include "Merchant/MerchantData.h"

class UCurrencyComponent;
class UEquipmentDataBase;
class UTrialRunSubsystem;
struct FPartyMember;

namespace PortalShopRules
{
	// D-159: what the player sees as Gold is ECurrencyType::Prisms in code.
	constexpr ECurrencyType PRICE_CURRENCY = ECurrencyType::Prisms;
	// TODO: tune. One starter weapon or ring for one run.
	constexpr int32 GEAR_PRICE = 100;
	// D-289 (refined): one general point per hero, its pillar picked by the player.
	constexpr int32 POINTS_PER_HERO = 1;
}

namespace WoRPortalShop
{
	// OBSOLETE (S-31, D-293.3): the shop sells no points now and sells inside the run (GetRunStock); the hub's pre-run buys stay until Crown's PIE pass, then go.
	/** The member's next portal point: rises per point bought for this run (WoRLevelDrops::GetPointPriceAfter). */
	WORLD_OF_REFRACTION_API int32 GetPointPrice(const UTrialRunSubsystem &Run, FName CharacterKey);

	// OBSOLETE (S-31, D-293.3): see GetPointPrice.
	/** Empty when bought; otherwise why not. All or nothing: nothing is paid on a refusal. */
	WORLD_OF_REFRACTION_API FText TryBuyPoint(UTrialRunSubsystem &Run, const FPartyMember &Member, EWorldPillar Pillar, UCurrencyComponent *Wallet);
	// OBSOLETE (S-31, D-293.3): a run buy goes to the inventory through UEconomyService::Purchase (no member, no pre-run list).
	WORLD_OF_REFRACTION_API FText TryBuyGear(UTrialRunSubsystem &Run, const FPartyMember &Member, UEquipmentDataBase *Piece, UCurrencyComponent *Wallet);

	/** The starter list's weapons and rings (D-288), in list order. */
	WORLD_OF_REFRACTION_API TArray<UEquipmentDataBase *> GetGearForSale(const UTrialRunSubsystem &Run);

	/** S-31 (D-293.3, Q-S31): the entrance rest spot's stock this run: the starter list's weapons, adapters and items, one of each,
	 *  priced by the economy (tier prices, the run's Prisms). */
	WORLD_OF_REFRACTION_API TArray<FMerchantStockEntry> GetRunStock(const UTrialRunSubsystem &Run);

	/** S-31: empty when the shop may sell (a run is on); otherwise why not. */
	WORLD_OF_REFRACTION_API FText GetRunRefusal(const UTrialRunSubsystem *Run);

	WORLD_OF_REFRACTION_API FString GetPortalShopString(const UTrialRunSubsystem &Run);
}
