// S-29 (run/rest_spot/v2 BUILD.md §2), D-214, D-289

#pragma once

#include "CoreMinimal.h"

class UWorld;
struct FPartyMember;

/** What A does on the lit Level up row. */
enum class ELevelUpAction : uint8
{
	None,
	Place,
	// S-29 (new): with no points to place, one press buys a point here and places it on the lit pillar.
	BuyAndPlace,
	Buy
};

struct FLevelUpInput
{
	int32 Points = 0;
	// Points still sold here: WoRLevelUpScreen::UNLIMITED_FOR_SALE at a found spot, 0 where none are.
	int32 ForSale = 0;
	int32 Price = 0;
	int32 Wallet = 0;
	// WoRRestSpot::TryBuyPointHere is host-only.
	bool bCanBuy = true;
	bool bPillarFull = false;
	bool bRestPointRow = false;
};

namespace WoRLevelUpScreen
{
	inline constexpr int32 UNLIMITED_FOR_SALE = -1;

	ELevelUpAction GetAction(const FLevelUpInput &Input);

	bool IsSoldHere(const FLevelUpInput &Input);

	bool CanAfford(const FLevelUpInput &Input);

	/** "N available" at the starting rest area, "Available" at a found spot (no limit), "None" where none are sold. */
	FText GetForSaleLine(int32 ForSale);

	/** "5 / 7", or "7 / 7  +1 extra" past the cap. */
	FText GetLevelText(int32 Live, int32 OverCap);

	/** What one more point makes the pillar: "6", or "+2 extra" past the cap. */
	FText GetNextLevelText(int32 Live, int32 OverCap);

	/** D-289: the starting rest area's points left for this member; UNLIMITED_FOR_SALE at a found spot; 0 where none are sold. */
	WORLD_OF_REFRACTION_API int32 GetForSaleHere(const UWorld *World, const FPartyMember &Member);

	FString GetLevelUpInputString(const FLevelUpInput &Input);
}
