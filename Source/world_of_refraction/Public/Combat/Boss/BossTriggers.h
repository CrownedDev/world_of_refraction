// D-100, Q-211

#pragma once

#include "CoreMinimal.h"

class AActor;
class UBossData;
struct FBossTrigger;
struct FBossRule;
struct FBossTriggerCondition;
struct FMemoryEvent;

// Q-211
struct FBossFightState
{
	int32 NetSteps = 0;
	bool bSkipped = false;
	bool bAdded = false;
};

namespace BossTriggers
{
	// OBSOLETE (B-355, B-355b: no production caller; the specs still read them).
	WORLD_OF_REFRACTION_API bool IsMet(const FBossTriggerCondition &Condition, const FMemoryEvent &Event);

	WORLD_OF_REFRACTION_API bool Fires(const FBossTrigger &Trigger, const FMemoryEvent &Event);

	WORLD_OF_REFRACTION_API bool ApplyResults(AActor *Boss, const FBossTrigger &Trigger, FBossFightState &State);

	WORLD_OF_REFRACTION_API int32 ApplyTo(AActor *Boss, const UBossData &Data, const TArray<AActor *> &Party,
										  FBossFightState *OutState = nullptr);

	WORLD_OF_REFRACTION_API bool FireMomentRule(AActor *Boss, const FBossRule &Rule, const TArray<AActor *> &Party, FBossFightState &State,
												bool &bOutSteps);

	WORLD_OF_REFRACTION_API int32 Apply(const TArray<AActor *> &Party, const TArray<AActor *> &Opposing);
}
