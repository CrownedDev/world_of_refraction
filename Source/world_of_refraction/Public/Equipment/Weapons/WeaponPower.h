// D-101, D-082, Q-162

#pragma once

#include "CoreMinimal.h"
#include "Character/EWorldPillar.h"
#include "Inventory/ItemTier.h"
#include "Skills/Definitions/EScalingTier.h"
#include "WeaponPower.generated.h"

class UWeaponData;
struct FWorldPillarLevels;

/** One scaling grade on a weapon: its Power grows with <Pillar> at <Tier> steepness (D-101). */
USTRUCT(BlueprintType)
struct WORLD_OF_REFRACTION_API FPillarScaling
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaling")
	EWorldPillar Pillar = EWorldPillar::Body;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scaling")
	EScalingTier Tier = EScalingTier::C;
};

namespace WoRWeaponPower
{
	WORLD_OF_REFRACTION_API float GetPillarCurve(int32 Level);

	WORLD_OF_REFRACTION_API float GetReferencePower(EItemTier Tier);

	WORLD_OF_REFRACTION_API int32 GetReferenceRequirement(EItemTier Tier);

	WORLD_OF_REFRACTION_API float GetScaledPower(const UWeaponData &Weapon, EItemTier InstanceTier);

	WORLD_OF_REFRACTION_API float GetScalingFactor(const TArray<FPillarScaling> &Scaling, const FWorldPillarLevels &Levels);

	WORLD_OF_REFRACTION_API float GetWeaponPart(const UWeaponData &Weapon, EItemTier InstanceTier, const FWorldPillarLevels &Levels,
												float RequirementFactor);

	WORLD_OF_REFRACTION_API FString GetWeaponPartString(const UWeaponData &Weapon, EItemTier InstanceTier,
														const FWorldPillarLevels &Levels, float RequirementFactor);
}
