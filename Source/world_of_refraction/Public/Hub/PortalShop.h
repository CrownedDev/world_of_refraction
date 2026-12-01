// D-289: the portal shop, by the hub's trial portal. Sells pillar points and starter-list gear for the next run only, for Gold.

#pragma once

#include "CoreMinimal.h"
#include "Character/EWorldPillar.h"
#include "Currency/CurrencyTypes.h"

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
	/** The member's next portal point: rises per point bought for this run (WoRLevelDrops::GetPointPriceAfter). */
	WORLD_OF_REFRACTION_API int32 GetPointPrice(const UTrialRunSubsystem &Run, FName CharacterKey);

	/** Empty when bought; otherwise why not. All or nothing: nothing is paid on a refusal. */
	WORLD_OF_REFRACTION_API FText TryBuyPoint(UTrialRunSubsystem &Run, const FPartyMember &Member, EWorldPillar Pillar, UCurrencyComponent *Wallet);
	WORLD_OF_REFRACTION_API FText TryBuyGear(UTrialRunSubsystem &Run, const FPartyMember &Member, UEquipmentDataBase *Piece, UCurrencyComponent *Wallet);

	/** The starter list's weapons and rings (D-288), in list order. */
	WORLD_OF_REFRACTION_API TArray<UEquipmentDataBase *> GetGearForSale(const UTrialRunSubsystem &Run);

	WORLD_OF_REFRACTION_API FString GetPortalShopString(const UTrialRunSubsystem &Run);
}
