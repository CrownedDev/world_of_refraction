
#pragma once

#include "CoreMinimal.h"
#include "Combat/Resistance/EWoRDamageType.h"
#include "Combat/Damage/WoRHitKind.h"

class AActor;
struct FWoRStatLayers;

namespace WoRResistance
{
	struct FTypeResistanceSources
	{
		float Effect = 0.0f;
		float Class = 0.0f;
		float Gear = 0.0f;

		float Sum() const { return Effect + Class + Gear; }
	};

	struct FStatusResistBonusSources
	{
		float Effect = 0.0f;
		float Boss = 0.0f;

		float Sum() const { return Effect + Boss; }
	};

	WORLD_OF_REFRACTION_API FTypeResistanceSources GetTypeResistanceSources(AActor *Target, EWoRDamageType DamageType);
	WORLD_OF_REFRACTION_API FStatusResistBonusSources GetStatusResistBonusSources(AActor *Target);

	WORLD_OF_REFRACTION_API bool GetGeneralStatusResistanceLayers(AActor *Target, FWoRStatLayers &OutLayers);

	WORLD_OF_REFRACTION_API float GetTypeResistance(AActor *Target, EWoRDamageType DamageType);

	// D-036, Q-145b, Q-145
	WORLD_OF_REFRACTION_API float GetElementDamageResistance(AActor *Target, ESpellElement Element);

	// D-168, Q-389
	WORLD_OF_REFRACTION_API float GetScopeLineResistance(AActor *Target, bool bHitIsSpell);

	// Q-145b
	WORLD_OF_REFRACTION_API float GetHitDamageResistance(AActor *Target, const FWoRHitKind &Hit);

	WORLD_OF_REFRACTION_API float GetHitTypeResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType);

	WORLD_OF_REFRACTION_API float GetHitTypeResistance(AActor *Target, const FWoRHitKind &Hit);

	WORLD_OF_REFRACTION_API float GetGeneralStatusResistance(AActor *Target);

	WORLD_OF_REFRACTION_API float GetStatusResistBonus(AActor *Target);

	WORLD_OF_REFRACTION_API float GetTotalStatusResistance(AActor *Target, ESpellElement Element, EPhysicalDamageType PhysicalType);

	WORLD_OF_REFRACTION_API float GetTotalStatusResistance(AActor *Target, const FWoRHitKind &Hit);
}
