// D-225, Q-566

#pragma once

#include "CoreMinimal.h"
#include "Equipment/Crystals/FCrystalId.h"
#include "GameplayTagContainer.h"

class UTrialData;
class UWorld;
struct FEncounterZoneInfo;
enum class ESpellElement : uint8;

struct FTrialTierRange
{
	EItemTier Min;
	EItemTier Max;
	bool Contains(EItemTier Tier) const { return Tier >= Min && Tier <= Max; }
};

namespace TrialPool
{
	// TODO: tunables (TrialPoolDesign §2: "the two weights are named tunables").
	inline constexpr float OWN_ELEMENT_WEIGHT = 3.0f;
	inline constexpr float OTHER_ELEMENT_WEIGHT = 1.0f;
	inline constexpr float OWN_ELEMENT_TIER_STEP = 1.0f;
	inline constexpr int32 ZONE_TIER_SPAN = 1;

	WORLD_OF_REFRACTION_API FTrialTierRange GetZoneTierRange(int32 ZoneTier);
	WORLD_OF_REFRACTION_API FGameplayTag GetPoolTag(const UTrialData *Trial, const FEncounterZoneInfo &Zone);

	// Q-566
	WORLD_OF_REFRACTION_API const TArray<ECrystalType> &GetPoolCrystals();
	WORLD_OF_REFRACTION_API float GetCrystalWeight(ECrystalType Type, ESpellElement TrialElement);
	WORLD_OF_REFRACTION_API float GetCrystalTierWeight(EItemTier Tier, const FTrialTierRange &Range, bool bOwnElement);
	WORLD_OF_REFRACTION_API FCrystalId PickCrystal(ESpellElement TrialElement, const FTrialTierRange &Range, FRandomStream &Roll);
	WORLD_OF_REFRACTION_API FCrystalId PickCrystal(ESpellElement TrialElement, const FTrialTierRange &Range, FRandomStream &Roll,
												   TFunctionRef<bool(ECrystalType)> Allowed);

	WORLD_OF_REFRACTION_API FString GetTrialPoolString(const UTrialData *Trial, const UWorld *World);
}
