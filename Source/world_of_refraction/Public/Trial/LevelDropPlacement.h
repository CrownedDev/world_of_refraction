// D-102, D-156, D-214, D-150, Q-360c

#pragma once

#include "CoreMinimal.h"
#include "Character/EWorldPillar.h"

class UCharacterDataComponent;
class UCurrencyComponent;
struct FPartyMember;
class UWorld;

namespace WoRLevelDrops
{
	WORLD_OF_REFRACTION_API FText GetPillarName(EWorldPillar Pillar);

	WORLD_OF_REFRACTION_API UCharacterDataComponent *FindSpawnedMember(const UWorld *World, const FPartyMember &Member);

	struct FShownPools
	{
		int32 HP = 0;
		int32 MaxHP = 0;
		int32 EP = 0;
		int32 MaxEP = 0;
	};

	/** S-24: a member's pools as every screen shows them. Max: its body's live pools when it has one in World (RecomputeMaxPools:
	 *  world levels, gear, stones), as its fight reads them; the asset's formula only for a member with no body (benched).
	 *  Current: the carried vitals, clamped to that max; full with no carry. */
	WORLD_OF_REFRACTION_API FShownPools GetShownPools(const UWorld *World, const FPartyMember &Member);

	WORLD_OF_REFRACTION_API int32 GetLiveLevel(const UWorld *World, const FPartyMember &Member, EWorldPillar Pillar);

	WORLD_OF_REFRACTION_API int32 GetOverCap(const UWorld *World, const FPartyMember &Member, EWorldPillar Pillar);

	WORLD_OF_REFRACTION_API bool IsPillarFull(const UWorld *World, const FPartyMember &Member, EWorldPillar Pillar);

	// D-157, D-156
	WORLD_OF_REFRACTION_API FText TryPlaceLevel(UWorld *World, const FPartyMember &Member, EWorldPillar Pillar);

	/** Q-156, ER-24: the price of the next point after Bought were bought (it rises per point; the portal shop's too, D-289). */
	WORLD_OF_REFRACTION_API int32 GetPointPriceAfter(int32 Bought);

	// Q-156, ER-24; PriceScale: D-289's found rest spots charge more.
	WORLD_OF_REFRACTION_API int32 GetPointPrice(const UWorld *World, const FPartyMember &Member, int32 PriceScale = 1);

	// D-156, Q-156, D-214; FixedPrice above 0 replaces the rising price (S-19: the starting rest area's point).
	WORLD_OF_REFRACTION_API FText TryBuyPoint(UWorld *World, const FPartyMember &Member, UCurrencyComponent *Wallet = nullptr, int32 PriceScale = 1,
											  int32 FixedPrice = 0);

	WORLD_OF_REFRACTION_API FString GetLevelDropString(const UWorld *World);
}
