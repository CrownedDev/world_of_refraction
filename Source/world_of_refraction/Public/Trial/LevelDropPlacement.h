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

	WORLD_OF_REFRACTION_API int32 GetLiveLevel(const UWorld *World, const FPartyMember &Member, EWorldPillar Pillar);

	WORLD_OF_REFRACTION_API int32 GetOverCap(const UWorld *World, const FPartyMember &Member, EWorldPillar Pillar);

	WORLD_OF_REFRACTION_API bool IsPillarFull(const UWorld *World, const FPartyMember &Member, EWorldPillar Pillar);

	// D-157, D-156
	WORLD_OF_REFRACTION_API FText TryPlaceLevel(UWorld *World, const FPartyMember &Member, EWorldPillar Pillar);

	// Q-156, ER-24
	WORLD_OF_REFRACTION_API int32 GetPointPrice(const UWorld *World, const FPartyMember &Member);

	// D-156, Q-156, D-214
	WORLD_OF_REFRACTION_API FText TryBuyPoint(UWorld *World, const FPartyMember &Member, UCurrencyComponent *Wallet = nullptr);

	WORLD_OF_REFRACTION_API FString GetLevelDropString(const UWorld *World);
}
